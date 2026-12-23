/*
 * port/render/vulkan/r3_render_vulkan.c — dorsal Vulkan de la couche de rendu (port/render/r3_render.h).
 *
 * Vulkan 1.1, sans dépendance à une plate-forme : l'instance reçoit de l'hôte (port/host/r3_host.h) les extensions
 * de surface, et l'hôte crée la surface de sa fenêtre. Sous macOS, MoltenVK (extension de portabilité activée quand
 * le pilote l'annonce). Sans fenêtre utilisable, rendu hors écran (captures).
 *
 * Organisation :
 *   - le jeu dessine dans un tampon arrière hors écran (B8G8R8A8 + profondeur et gabarit) à sa résolution ; à la
 *     présentation, l'image est copiée (mise à l'échelle, proportions gardées) dans la chaîne d'échange ;
 *   - un seul couple de nuanceurs (r3_fixed.vert/.frag, SPIR-V compilé à la construction) émule le pipeline fixe de
 *     Direct3D 8 d'après un bloc d'uniformes écrit à chaque dessin ; les pipelines Vulkan (fusion, profondeur,
 *     gabarit, faces, disposition des sommets, primitive) sont gardés dans un cache par clé ;
 *   - sommets, index et uniformes : tampons circulaires par image en vol (2 images) ; envois de textures par un
 *     tampon de transit et un tampon de commandes exécuté avant celui de l'image.
 * Variables : R3_VK_VALIDATION=1 (couches de validation), R3_VK_NOVSYNC=1, R3_RENDER_STATS=1 (images par seconde).
 *
 * EN: port/render/vulkan/r3_render_vulkan.c — Vulkan backend of the render layer (port/render/r3_render.h).
 *
 * Vulkan 1.1, with no platform dependency: the instance receives the surface extensions from the host
 * (port/host/r3_host.h), and the host creates its window's surface. On macOS, MoltenVK (portability extension
 * enabled when the driver advertises it). Without a usable window, offscreen rendering (captures).
 *
 * Organization:
 *   - the game draws into an offscreen back buffer (B8G8R8A8 + depth and stencil) at its resolution; at
 *     presentation, the image is copied (scaled, proportions kept) into the swapchain;
 *   - a single pair of shaders (r3_fixed.vert/.frag, SPIR-V compiled at build time) emulates the Direct3D 8
 *     fixed pipeline from a uniform block written at each draw; the Vulkan pipelines (blending, depth, stencil,
 *     faces, vertex layout, primitive) are kept in a cache by key;
 *   - vertices, indices and uniforms: ring buffers per frame in flight (2 frames); texture uploads through a
 *     staging buffer and a command buffer executed before that of the frame.
 * Variables: R3_VK_VALIDATION=1 (validation layers), R3_VK_NOVSYNC=1, R3_RENDER_STATS=1 (frames per second).
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <vulkan/vulkan.h>

#include "../r3_render.h"
#include "../../host/r3_host.h"
#include "../../r3_prof.h"

#if defined(__GNUC__)
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"   /* {VK_STRUCTURE_TYPE_…} : le reste à zéro
                                                                 * EN: {VK_STRUCTURE_TYPE_…}: the rest zeroed */
#endif

static const uint32_t r3v_a_ulVertSpv[] = {
#include "r3_fixed_vert.inc"
};
static const uint32_t r3v_a_ulFragSpv[] = {
#include "r3_fixed_frag.inc"
};
static const uint32_t r3v_a_ulFragNoDiscardSpv[] = {   /* même nuanceur sans discard (R3_NO_DISCARD)
                                                        * EN: same shader without discard (R3_NO_DISCARD) */
#include "r3_fixed_frag_nodiscard.inc"
};

#define R3V_C_lFrames 2
/* Anneaux de chaque image en vol, à leur taille de départ : mesuré au plus haut (onze niveaux, 2026-12-11) 3,2 Mo
 * de sommets, 0,2 Mo d'index, 0,8 Mo de constantes, 7 Mo de transit (chargements). Un anneau plein est agrandi
 * (r3v_ulAllocGrow : taille doublée, l'ancien tampon libéré quand l'image est finie) ; le transit est d'abord vidé.
 * Tailles de départ ramenées de 19 à 9,5 Mo par image en vol le 2026-12-13 (profileur : tampons du GPU 38 Mo).
 * EN: Rings of each frame in flight, at their initial size: measured at peak (eleven levels, 2026-12-11) 3.2 MB of
 * vertices, 0.2 MB of indices, 0.8 MB of constants, 7 MB of staging (loading). A full ring is grown
 * (r3v_ulAllocGrow: size doubled, the old buffer freed when the frame is done); staging is flushed first.
 * Initial sizes lowered from 19 to 9.5 MB per frame in flight on 2026-12-13 (profiler: GPU buffers 38 MB). */
#define R3V_C_ulVertexRing (4u << 20)
#define R3V_C_ulIndexRing (512u << 10)
#define R3V_C_ulUniformRing (1u << 20)
#define R3V_C_ulStagingRing (4u << 20)          /* plein : vidé avant tout agrandissement (chargements)
                                                 * EN: full: flushed before any growth (loading) */
#define R3V_C_lMaxUniformSets 32                /* jeux de constantes : un par image en vol, plus les agrandissements
                                                 * EN: constant sets: one per frame in flight, plus the growths */
#define R3V_C_lPipelineSlots 4096
#define R3V_C_lSamplerSlots 256
#define R3V_C_lMaxGarbage 4096

#define R3V_M_CHECK(x) r3v_vCheck((x), #x, __LINE__)

/* ---- Bloc d'uniformes (std140, voir r3_fixed.glsl) ---- | EN: ---- Uniform block (std140, see r3_fixed.glsl) ---- */
typedef struct r3v_tdstLightU {
    float a4_fDiffuse[4], a4_fSpecular[4], a4_fAmbient[4], a4_fPosition[4], a4_fDirection[4], a4_fAtten[4], a4_fSpot[4];
} r3v_tdstLightU;
typedef struct r3v_tdstUniforms {
    float a16_fWorld[16], a16_fView[16], a16_fProj[16];
    float a4_16_fTex[4][16];
    float a4_fViewport[4], a4_fTarget[4], a4_fAmbient[4];
    float a4_fMatDiffuse[4], a4_fMatAmbient[4], a4_fMatSpecular[4], a4_fMatEmissive[4];
    float a4_fFog[4], a4_fFogColor[4], a4_fTFactor[4], a4_fAlphaRef[4];
    int32_t a4_lFlags[4], a4_lMatSrc[4], a4_lTexDims[4];
    int32_t a4_4_lStageColor[4][4], a4_4_lStageAlpha[4][4], a4_4_lStageTex[4][4];
    r3v_tdstLightU a8_stLight[8];
} r3v_tdstUniforms;

#define R3F_PRETRANSFORMED 1
#define R3F_LIGHTING 2
#define R3F_COLORVERTEX 4
#define R3F_NORMALIZE 8
#define R3F_SPECULAR 16
#define R3F_FOG 32
#define R3F_HAS_DIFFUSE 64
#define R3F_HAS_SPECULAR 128
#define R3F_HAS_NORMAL 256
#define R3F_LOCALVIEWER 512
#define R3F_TABLEFOG 1024
#define R3F_RANGEFOG 2048

/* ---- Ressources ---- | EN: ---- Resources ---- */
typedef struct r3v_tdstBuffer {
    VkBuffer hBuffer;
    VkDeviceMemory hMemory;
    uint8_t *p_ucMapped;
    VkDeviceSize ulSize, ulUsed, ulPeak;       /* ulPeak : plus haut remplissage d'une image (statistiques)
                                                * EN: ulPeak: highest fill of a frame (statistics) */
    VkDeviceSize ulAllocated;                  /* mémoire réservée (statistiques, profileur)
                                                * EN: reserved memory (statistics, profiler) */
} r3v_tdstBuffer;

typedef struct r3v_tdstImage {
    VkImage hImage;
    VkDeviceMemory hMemory;
    VkImageView hView;
    VkDeviceSize ulBytes;                      /* mémoire réservée (statistiques) | EN: reserved memory (statistics) */
} r3v_tdstImage;

typedef struct r3v_tdstTexture {
    int bAlive;
    uint32_t ulWidth, ulHeight, ulLevels, ulFlags;
    r3v_tdstImage stColor, stDepth;            /* profondeur : cibles de rendu seulement
                                                * EN: depth: render targets only */
    VkFramebuffer hFramebuffer;
    int bAttachmentLayout;                     /* cible de rendu en cours d'usage comme attache
                                                * EN: render target currently in use as an attachment */
} r3v_tdstTexture;

typedef struct r3v_tdstGarbage {
    int eKind;                                 /* 1 texture (images, vue, mémoire), 2 tampon
                                                * EN: 1 texture (images, view, memory), 2 buffer */
    r3v_tdstImage a2_stImage[2];
    VkFramebuffer hFramebuffer;
    r3v_tdstBuffer stBuffer;
} r3v_tdstGarbage;

typedef struct r3v_tdstFrame {
    VkCommandBuffer hCmd, hUploadCmd;
    VkFence hFence;
    VkSemaphore hAcquire;
    r3v_tdstBuffer stVertex, stIndex, stUniform, stStaging;
    VkDescriptorSet hUniformSet;
    VkDescriptorPool a_hPools[16];
    int iNbPools, iCurPool;
    r3v_tdstGarbage *a_stGarbage;
    int iNbGarbage;
    int bUploadUsed, bSubmitted, bTimed;    /* bTimed : horodatages GPU écrits (R3_RENDER_STATS)
                                             * EN: bTimed: GPU timestamps written (R3_RENDER_STATS) */
} r3v_tdstFrame;

/* Clé de pipeline (octets significatifs seulement : comparée et hachée en entier)
 * EN: Pipeline key (significant bytes only: compared and hashed in full) */
#define R3V_C_lFragSpec 14                     /* constantes de spécialisation du nuanceur de points (r3_fixed.frag)
                                                * EN: specialization constants of the pixel shader (r3_fixed.frag) */
typedef struct r3v_tdstPipeKey {
    uint32_t a_ulFragSpec[R3V_C_lFragSpec];    /* SC_SPEC, SC_C0..3, SC_A0..3, SC_T0..3, SC_F ; tout à 0 : non spécialisé
                                                * EN: SC_SPEC, SC_C0..3, SC_A0..3, SC_T0..3, SC_F; all 0: not
                                                * specialized */
    R3REN_Attrib a_stAttrib[R3REN_ATTR_COUNT];
    uint16_t a2_uwStride[2];
    uint8_t ucNbStreams, eTopology, bBlend, eSrcBlend, eDestBlend, eBlendOp, ucColorMask, bZTest;
    uint8_t bZWrite, eZFunc, eCull, bStencil, eStencilFunc, eStencilFail, eStencilZFail, eStencilPass;
    uint8_t bDiscard;                          /* test alpha pouvant rejeter un point : nuanceur avec discard
                                                * EN: alpha test able to reject a pixel: shader with discard */
} r3v_tdstPipeKey;

typedef struct r3v_tdstPipeSlot {
    int bUsed;
    r3v_tdstPipeKey stKey;
    VkPipeline hPipeline;
} r3v_tdstPipeSlot;

typedef struct r3v_tdstSamplerSlot {
    uint32_t ulKey;
    VkSampler hSampler;
} r3v_tdstSamplerSlot;

/* ---- État global ---- | EN: ---- Global state ---- */
static struct {
    int bReady;
    VkInstance hInstance;
    VkDebugUtilsMessengerEXT hMessenger;
    VkPhysicalDevice hPhys;
    VkPhysicalDeviceProperties stProps;
    VkPhysicalDeviceMemoryProperties stMemProps;
    VkDevice hDevice;
    VkQueue hQueue;
    uint32_t ulQueueFamily;
    VkCommandPool hCmdPool;
    VkSurfaceKHR hSurface;
    VkSwapchainKHR hSwapchain;
    VkFormat eSwapFormat;
    VkExtent2D stSwapExtent;
    uint32_t ulNbSwapImages;
    VkImage a_hSwapImages[8];
    VkSemaphore a_hSwapDone[8];
    int bSwapchainStale;
    VkFormat eDepthFormat;
    VkRenderPass hRenderPass;
    /* variantes compatibles de la passe (mêmes formats) : bit 0 couleur, 1 profondeur, 2 gabarit effacés au
     * chargement (loadOp CLEAR) ; [0] = hRenderPass (tout chargé)
     * EN: compatible variants of the pass (same formats): bit 0 color, 1 depth, 2 stencil cleared on load (loadOp
     * CLEAR); [0] = hRenderPass (everything loaded) */
    VkRenderPass a8_hPass[8];
    int bNoLoadClear;                          /* R3_VK_NOLOADCLEAR : effacements toujours par vkCmdClearAttachments
                                                * EN: R3_VK_NOLOADCLEAR: clears always through vkCmdClearAttachments */
    int bNoSpec;                               /* R3_VK_NOSPEC : nuanceur de points non spécialisé (étages lus par point)
                                                * EN: R3_VK_NOSPEC: unspecialized pixel shader (stages read per
                                                * pixel) */
    VkDescriptorSetLayout hUniformLayout, hTextureLayout;
    VkPipelineLayout hPipelineLayout;
    VkShaderModule hVert, hFrag, hFragNoDiscard;
    VkDescriptorPool hUniformPool;
    /* tampon arrière | EN: back buffer */
    uint32_t ulWidth, ulHeight;
    r3v_tdstImage stBackColor, stBackDepth;
    VkFramebuffer hBackFramebuffer;
    /* images en vol | EN: frames in flight */
    r3v_tdstFrame a_stFrame[R3V_C_lFrames];
    int iFrame, bRecording, bInPass, bFirstFrame;
    /* ressources | EN: resources */
    r3v_tdstTexture *a_stTex;
    uint32_t ulNbTex, ulMaxTex;
    R3REN_Texture hWhite;
    r3v_tdstBuffer stDefaults;                 /* valeurs des attributs absents | EN: values of absent attributes */
    r3v_tdstPipeSlot a_stPipe[R3V_C_lPipelineSlots];
    r3v_tdstSamplerSlot a_stSampler[R3V_C_lSamplerSlots];
    /* état du jeu | EN: game state */
    R3REN_Texture hTarget;
    R3REN_State stState;
    float a_16_fXform[R3REN_XF_COUNT][16];
    R3REN_Viewport stViewport;
    float fScissorXScale;                    /* 2D recadrée sur écran large (fScreenXScale < 1) : découpe à la bande
                                              * centrale, comme le bord de l'écran 4:3 ; 0 ou 1 : aucune
                                              * EN: reframed 2D on widescreen (fScreenXScale < 1): clipping to the
                                              * central
                                              * band, like the edge of the 4:3 screen; 0 or 1: none */
    R3REN_Light a_stLight[R3REN_C_lMaxLights];
    int a_bLightOn[R3REN_C_lMaxLights];
    R3REN_Material stMaterial;
    /* liaisons courantes de l'image en cours | EN: current bindings of the current frame */
    VkPipeline hBoundPipeline;
    VkDescriptorSet hBoundTexSet;
    VkImageView a4_hBoundViews[4];
    VkSampler a4_hBoundSamplers[4];
    /* relecture | EN: readback */
    VkCommandBuffer hReadCmd;
    VkFence hReadFence;
    r3v_tdstBuffer stRead;
    /* statistiques | EN: statistics */
    R3REN_Stats stStats;
    int bStatsOn;
    double dLastStatTime, dSubmitTime, dPresentTime;
    VkQueryPool hTimeQueries;                  /* deux horodatages par image en vol : début et fin du travail GPU
                                                * EN: two timestamps per frame in flight: start and end of GPU work */
    double dGpuTime;
    uint64_t ullGpuFrames, ullPasses, ullLoadClears;
    double dPipeTime, dPipeMax;                /* création des pipelines : cumul et plus longue (ms, depuis le début)
                                                * EN: pipeline creation: cumulative and longest (ms, since the start) */
    uint64_t ullImageBytes, ullImagePeak, ullBufferBytes;      /* mémoire des images (textures, cibles), actuelle et au plus haut | EN: image memory (textures, targets), current and peak */          /* passes de rendu ouvertes (statistiques)
                                                                                                                                               * EN: render passes opened (statistics) */
    uint64_t ullLastStatFrames;
    uint32_t ulDebugMessages;
} g;

/* ---- Utilitaires ---- | EN: ---- Utilities ---- */
static void r3v_vCheck(VkResult eRes, const char *szWhat, int iLine)
{
    if (eRes != VK_SUCCESS)
        fprintf(stderr, "[vulkan] %s → %d (ligne %d)\n", szWhat, (int)eRes, iLine);
}

static double r3v_dNow(void)
{
    struct timespec t;
    timespec_get(&t, TIME_UTC);
    return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}

static uint32_t r3v_ulMemType(uint32_t ulBits, VkMemoryPropertyFlags ulWanted)
{
    for (uint32_t i = 0; i < g.stMemProps.memoryTypeCount; i++)
        if ((ulBits & (1u << i)) && (g.stMemProps.memoryTypes[i].propertyFlags & ulWanted) == ulWanted)
            return i;
    return UINT32_MAX;
}

static int r3v_bCreateBuffer(r3v_tdstBuffer *b, VkDeviceSize ulSize, VkBufferUsageFlags ulUsage)
{
    VkBufferCreateInfo stInfo = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    VkMemoryRequirements stReq;
    VkMemoryAllocateInfo stAlloc = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    memset(b, 0, sizeof *b);
    stInfo.size = ulSize;
    stInfo.usage = ulUsage;
    stInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (vkCreateBuffer(g.hDevice, &stInfo, NULL, &b->hBuffer) != VK_SUCCESS)
        return 0;
    vkGetBufferMemoryRequirements(g.hDevice, b->hBuffer, &stReq);
    stAlloc.allocationSize = stReq.size;
    stAlloc.memoryTypeIndex = r3v_ulMemType(stReq.memoryTypeBits,
                                            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    if (stAlloc.memoryTypeIndex == UINT32_MAX || vkAllocateMemory(g.hDevice, &stAlloc, NULL, &b->hMemory) != VK_SUCCESS)
        return 0;
    vkBindBufferMemory(g.hDevice, b->hBuffer, b->hMemory, 0);
    vkMapMemory(g.hDevice, b->hMemory, 0, VK_WHOLE_SIZE, 0, (void **)&b->p_ucMapped);
    b->ulSize = ulSize;
    b->ulAllocated = stReq.size;
    g.ullBufferBytes += stReq.size;
    return 1;
}

static void r3v_vDestroyBuffer(r3v_tdstBuffer *b)
{
    if (b->hBuffer)
        vkDestroyBuffer(g.hDevice, b->hBuffer, NULL);
    if (b->hMemory)
        vkFreeMemory(g.hDevice, b->hMemory, NULL);
    g.ullBufferBytes -= b->ulAllocated;
    memset(b, 0, sizeof *b);
}

/* Réserve ulSize octets alignés sur ulAlign dans un tampon circulaire ; UINT64_MAX si plein
 * EN: Reserves ulSize bytes aligned on ulAlign in a ring buffer; UINT64_MAX if full */
static VkDeviceSize r3v_ulAlloc(r3v_tdstBuffer *b, VkDeviceSize ulSize, VkDeviceSize ulAlign)
{
    VkDeviceSize o = (b->ulUsed + ulAlign - 1) / ulAlign * ulAlign;
    if (o + ulSize > b->ulSize)
        return UINT64_MAX;
    b->ulUsed = o + ulSize;
    if (b->ulUsed > b->ulPeak)
        b->ulPeak = b->ulUsed;
    return o;
}

static int r3v_bCreateImage(r3v_tdstImage *p_stImg, uint32_t w, uint32_t h, uint32_t ulLevels, VkFormat eFormat,
                            VkImageUsageFlags ulUsage, VkImageAspectFlags ulAspect)
{
    VkImageCreateInfo stInfo = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    VkMemoryRequirements stReq;
    VkMemoryAllocateInfo stAlloc = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    VkImageViewCreateInfo stView = {VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    memset(p_stImg, 0, sizeof *p_stImg);
    stInfo.imageType = VK_IMAGE_TYPE_2D;
    stInfo.format = eFormat;
    stInfo.extent.width = w;
    stInfo.extent.height = h;
    stInfo.extent.depth = 1;
    stInfo.mipLevels = ulLevels;
    stInfo.arrayLayers = 1;
    stInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    stInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    stInfo.usage = ulUsage;
    stInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (vkCreateImage(g.hDevice, &stInfo, NULL, &p_stImg->hImage) != VK_SUCCESS)
        return 0;
    vkGetImageMemoryRequirements(g.hDevice, p_stImg->hImage, &stReq);
    stAlloc.allocationSize = stReq.size;
    stAlloc.memoryTypeIndex = r3v_ulMemType(stReq.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (stAlloc.memoryTypeIndex == UINT32_MAX)
        stAlloc.memoryTypeIndex = r3v_ulMemType(stReq.memoryTypeBits, 0);
    if (vkAllocateMemory(g.hDevice, &stAlloc, NULL, &p_stImg->hMemory) != VK_SUCCESS)
        return 0;
    vkBindImageMemory(g.hDevice, p_stImg->hImage, p_stImg->hMemory, 0);
    p_stImg->ulBytes = stReq.size;
    g.ullImageBytes += stReq.size;
    stView.image = p_stImg->hImage;
    stView.viewType = VK_IMAGE_VIEW_TYPE_2D;
    stView.format = eFormat;
    stView.subresourceRange.aspectMask = ulAspect;
    stView.subresourceRange.levelCount = ulLevels;
    stView.subresourceRange.layerCount = 1;
    return vkCreateImageView(g.hDevice, &stView, NULL, &p_stImg->hView) == VK_SUCCESS;
}

static void r3v_vDestroyImage(r3v_tdstImage *p_stImg)
{
    if (p_stImg->hView)
        vkDestroyImageView(g.hDevice, p_stImg->hView, NULL);
    if (p_stImg->hImage)
        vkDestroyImage(g.hDevice, p_stImg->hImage, NULL);
    if (p_stImg->hMemory)
        vkFreeMemory(g.hDevice, p_stImg->hMemory, NULL);
    g.ullImageBytes -= p_stImg->ulBytes;
    memset(p_stImg, 0, sizeof *p_stImg);
}

static void r3v_vBarrier(VkCommandBuffer hCmd, VkImage hImage, VkImageAspectFlags ulAspect, uint32_t ulBaseLevel,
                         uint32_t ulLevels, VkImageLayout eOld, VkImageLayout eNew)
{
    VkImageMemoryBarrier b = {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    b.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT | VK_ACCESS_MEMORY_READ_BIT;
    b.dstAccessMask = VK_ACCESS_MEMORY_WRITE_BIT | VK_ACCESS_MEMORY_READ_BIT;
    b.oldLayout = eOld;
    b.newLayout = eNew;
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = hImage;
    b.subresourceRange.aspectMask = ulAspect;
    b.subresourceRange.baseMipLevel = ulBaseLevel;
    b.subresourceRange.levelCount = ulLevels;
    b.subresourceRange.layerCount = 1;
    vkCmdPipelineBarrier(hCmd, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, NULL, 0,
                         NULL, 1, &b);
}

static VkFramebuffer r3v_hFramebuffer(VkImageView hColor, VkImageView hDepth, uint32_t w, uint32_t h)
{
    VkImageView a2_hViews[2] = {hColor, hDepth};
    VkFramebufferCreateInfo stInfo = {VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
    VkFramebuffer hFb = VK_NULL_HANDLE;
    stInfo.renderPass = g.hRenderPass;
    stInfo.attachmentCount = 2;
    stInfo.pAttachments = a2_hViews;
    stInfo.width = w;
    stInfo.height = h;
    stInfo.layers = 1;
    R3V_M_CHECK(vkCreateFramebuffer(g.hDevice, &stInfo, NULL, &hFb));
    return hFb;
}

static VkImageAspectFlags r3v_ulDepthAspect(void)
{
    return VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
}

/* ---- Images en vol ---- | EN: ---- Frames in flight ---- */
static void r3v_vFreeGarbage(r3v_tdstFrame *f)
{
    for (int i = 0; i < f->iNbGarbage; i++) {
        r3v_tdstGarbage *k = &f->a_stGarbage[i];
        if (k->hFramebuffer)
            vkDestroyFramebuffer(g.hDevice, k->hFramebuffer, NULL);
        r3v_vDestroyImage(&k->a2_stImage[0]);
        r3v_vDestroyImage(&k->a2_stImage[1]);
        r3v_vDestroyBuffer(&k->stBuffer);
    }
    f->iNbGarbage = 0;
}

static r3v_tdstGarbage *r3v_p_stGarbage(void)
{
    r3v_tdstFrame *f = &g.a_stFrame[g.iFrame];
    if (f->iNbGarbage == R3V_C_lMaxGarbage) {  /* rare : attente complète puis libération
                                                * EN: rare: full wait then freeing */
        vkDeviceWaitIdle(g.hDevice);
        r3v_vFreeGarbage(f);
    }
    memset(&f->a_stGarbage[f->iNbGarbage], 0, sizeof f->a_stGarbage[0]);
    return &f->a_stGarbage[f->iNbGarbage++];
}

/* Réserve dans un anneau de l'image courante ; s'il est plein, le remplace par un tampon deux fois plus grand (au
 * moins assez pour la demande). L'ancien va aux déchets de l'image : les dessins déjà enregistrés s'en servent
 * jusqu'à la fin de l'image. Pour les constantes, un nouveau jeu de descripteurs désigne le nouveau tampon.
 * EN: Reserves in a ring of the current frame; if it is full, replaces it with a buffer twice as large (at least
 * enough for the request). The old one goes to the frame's trash: the draws already recorded use it until the
 * end of the frame. For constants, a new descriptor set designates the new buffer. */
static VkDeviceSize r3v_ulAllocGrow(r3v_tdstBuffer *b, VkDeviceSize ulSize, VkDeviceSize ulAlign,
                                    VkBufferUsageFlags ulUsage, const char *szName)
{
    r3v_tdstFrame *f = &g.a_stFrame[g.iFrame];
    VkDeviceSize o = r3v_ulAlloc(b, ulSize, ulAlign), ulNew, ulPeak;
    r3v_tdstBuffer stNew;
    VkDescriptorSet hSet = VK_NULL_HANDLE;
    if (o != UINT64_MAX)
        return o;
    ulNew = b->ulSize * 2;
    while (ulNew < ulSize + ulAlign)
        ulNew *= 2;
    memset(&stNew, 0, sizeof stNew);
    if (!r3v_bCreateBuffer(&stNew, ulNew, ulUsage))
        return UINT64_MAX;
    if (b == &f->stUniform) {
        VkDescriptorSetAllocateInfo stSet = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        VkDescriptorBufferInfo stBuf;
        VkWriteDescriptorSet stWrite = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        stSet.descriptorPool = g.hUniformPool;
        stSet.descriptorSetCount = 1;
        stSet.pSetLayouts = &g.hUniformLayout;
        if (vkAllocateDescriptorSets(g.hDevice, &stSet, &hSet) != VK_SUCCESS) {
            r3v_vDestroyBuffer(&stNew);
            return UINT64_MAX;
        }
        stBuf.buffer = stNew.hBuffer;
        stBuf.offset = 0;
        stBuf.range = sizeof(r3v_tdstUniforms);
        stWrite.dstSet = hSet;
        stWrite.descriptorCount = 1;
        stWrite.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
        stWrite.pBufferInfo = &stBuf;
        vkUpdateDescriptorSets(g.hDevice, 1, &stWrite, 0, NULL);
        f->hUniformSet = hSet;               /* l'ancien jeu reste dans la réserve (agrandissements rares)
                                              * EN: the old set stays in the pool (growths are rare) */
    }
    fprintf(stderr, "[vulkan] anneau %s agrandi : %llu → %llu Ko\n", szName, (unsigned long long)(b->ulSize >> 10),
            (unsigned long long)(ulNew >> 10));
    ulPeak = b->ulPeak;
    r3v_p_stGarbage()->stBuffer = *b;
    *b = stNew;
    b->ulPeak = ulPeak;
    return r3v_ulAlloc(b, ulSize, ulAlign);
}

static void r3v_vBeginCmd(VkCommandBuffer hCmd)
{
    VkCommandBufferBeginInfo stBegin = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    stBegin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    R3V_M_CHECK(vkBeginCommandBuffer(hCmd, &stBegin));
}

/* Début d'enregistrement de l'image courante (attente de son utilisation précédente)
 * EN: Start of recording of the current frame (waiting for its previous use) */
static void r3v_vBeginRecording(void)
{
    r3v_tdstFrame *f = &g.a_stFrame[g.iFrame];
    if (g.bRecording)
        return;
    if (f->bSubmitted) {
        R3V_M_CHECK(vkWaitForFences(g.hDevice, 1, &f->hFence, VK_TRUE, UINT64_MAX));
        f->bSubmitted = 0;
        if (f->bTimed) {                       /* durée GPU de l'utilisation précédente de cette image
                                                * EN: GPU duration of the previous use of this frame */
            uint64_t a2_ullTicks[2];
            if (vkGetQueryPoolResults(g.hDevice, g.hTimeQueries, (uint32_t)(2 * g.iFrame), 2, sizeof a2_ullTicks,
                                      a2_ullTicks, sizeof a2_ullTicks[0], VK_QUERY_RESULT_64_BIT) == VK_SUCCESS &&
                a2_ullTicks[1] >= a2_ullTicks[0]) {
                g.dGpuTime += (double)(a2_ullTicks[1] - a2_ullTicks[0]) * g.stProps.limits.timestampPeriod * 1e-9;
                g.ullGpuFrames++;
            }
        }
    }
    f->bTimed = 0;
    vkResetFences(g.hDevice, 1, &f->hFence);
    r3v_vFreeGarbage(f);
    for (int i = 0; i < f->iNbPools; i++)
        vkResetDescriptorPool(g.hDevice, f->a_hPools[i], 0);
    f->iCurPool = 0;
    f->stVertex.ulUsed = f->stIndex.ulUsed = f->stUniform.ulUsed = f->stStaging.ulUsed = 0;
    vkResetCommandBuffer(f->hCmd, 0);
    vkResetCommandBuffer(f->hUploadCmd, 0);
    r3v_vBeginCmd(f->hCmd);
    r3v_vBeginCmd(f->hUploadCmd);
    if (g.hTimeQueries) {
        vkCmdResetQueryPool(f->hUploadCmd, g.hTimeQueries, (uint32_t)(2 * g.iFrame), 2);
        vkCmdWriteTimestamp(f->hUploadCmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, g.hTimeQueries, (uint32_t)(2 * g.iFrame));
    }
    f->bUploadUsed = 0;
    g.bRecording = 1;
    g.bInPass = 0;
    g.hBoundPipeline = VK_NULL_HANDLE;
    g.hBoundTexSet = VK_NULL_HANDLE;
    if (g.bFirstFrame) {                       /* dispositions initiales du tampon arrière
                                                * EN: initial layouts of the back buffer */
        VkClearColorValue stBlack = {{0, 0, 0, 1}};
        VkClearDepthStencilValue stDS = {1.0f, 0};
        VkImageSubresourceRange stC = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}, stD = {r3v_ulDepthAspect(), 0, 1, 0, 1};
        r3v_vBarrier(f->hUploadCmd, g.stBackColor.hImage, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_IMAGE_LAYOUT_UNDEFINED,
                     VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        vkCmdClearColorImage(f->hUploadCmd, g.stBackColor.hImage, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &stBlack, 1, &stC);
        r3v_vBarrier(f->hUploadCmd, g.stBackColor.hImage, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1,
                     VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        r3v_vBarrier(f->hUploadCmd, g.stBackDepth.hImage, r3v_ulDepthAspect(), 0, 1, VK_IMAGE_LAYOUT_UNDEFINED,
                     VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        vkCmdClearDepthStencilImage(f->hUploadCmd, g.stBackDepth.hImage, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &stDS, 1, &stD);
        r3v_vBarrier(f->hUploadCmd, g.stBackDepth.hImage, r3v_ulDepthAspect(), 0, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                     VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
        f->bUploadUsed = 1;
        g.bFirstFrame = 0;
    }
}

/* Envoi immédiat des transferts en attente (tampon de transit plein)
 * EN: Immediate submission of pending transfers (staging buffer full) */
static void r3v_vFlushUploads(void)
{
    r3v_tdstFrame *f = &g.a_stFrame[g.iFrame];
    VkSubmitInfo stSubmit = {VK_STRUCTURE_TYPE_SUBMIT_INFO};
    vkEndCommandBuffer(f->hUploadCmd);
    stSubmit.commandBufferCount = 1;
    stSubmit.pCommandBuffers = &f->hUploadCmd;
    R3V_M_CHECK(vkQueueSubmit(g.hQueue, 1, &stSubmit, VK_NULL_HANDLE));
    vkQueueWaitIdle(g.hQueue);
    vkResetCommandBuffer(f->hUploadCmd, 0);
    r3v_vBeginCmd(f->hUploadCmd);
    f->stStaging.ulUsed = 0;
    f->bUploadUsed = 0;
}

/* ---- Textures ---- */
static r3v_tdstTexture *r3v_p_stTex(R3REN_Texture h)
{
    if (h == 0 || h > g.ulNbTex || !g.a_stTex[h - 1].bAlive)
        return NULL;
    return &g.a_stTex[h - 1];
}

/* Seul le B8G8R8A8 : l'émulation convertit les formats 16 bits
 * EN: Only B8G8R8A8: the emulation converts 16-bit formats */
int R3REN_TextureFormatSupported(uint32_t eFormat) { return eFormat == R3REN_FMT_B8G8R8A8; }
int R3REN_Supports(uint32_t eCap)
{
    return eCap == R3REN_CAP_SHAREDEPTH || eCap == R3REN_CAP_COPYBACKBUFFER || eCap == R3REN_CAP_XBOXFILTERS;
}
int R3REN_TextureSetExternal(R3REN_Texture hTex, const void *p_vData) { (void)hTex; (void)p_vData; return 0; }

R3REN_Texture R3REN_TextureCreate(uint32_t ulWidth, uint32_t ulHeight, uint32_t ulLevels, uint32_t ulFlags)
{
    r3v_tdstTexture *t = NULL;
    uint32_t i;
    r3v_tdstFrame *f;
    VkClearColorValue stZero = {{0, 0, 0, 0}};
    VkImageSubresourceRange stRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 0, 1};
    if (!g.bReady)
        return 0;
    for (i = 0; i < g.ulNbTex; i++)
        if (!g.a_stTex[i].bAlive)
            break;
    if (i == g.ulNbTex) {
        if (g.ulNbTex == g.ulMaxTex) {
            g.ulMaxTex = g.ulMaxTex ? g.ulMaxTex * 2 : 1024;
            g.a_stTex = realloc(g.a_stTex, g.ulMaxTex * sizeof *g.a_stTex);
        }
        g.ulNbTex++;
    }
    t = &g.a_stTex[i];
    memset(t, 0, sizeof *t);
    t->ulWidth = ulWidth;
    t->ulHeight = ulHeight;
    t->ulLevels = ulLevels ? ulLevels : 1;
    t->ulFlags = ulFlags;
    if (!r3v_bCreateImage(&t->stColor, ulWidth, ulHeight, t->ulLevels, VK_FORMAT_B8G8R8A8_UNORM,
                          VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                              ((ulFlags & R3REN_TEX_RENDERTARGET) ? VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT : 0),
                          VK_IMAGE_ASPECT_COLOR_BIT)) {
        fprintf(stderr, "[vulkan] texture %ux%u : création impossible\n", ulWidth, ulHeight);
        r3v_vDestroyImage(&t->stColor);
        return 0;
    }
    if ((ulFlags & R3REN_TEX_RENDERTARGET) && (ulFlags & R3REN_TEX_SHAREDEPTH) && ulWidth == g.ulWidth
        && ulHeight == g.ulHeight) {
        /* profondeur du tampon arrière (toujours en disposition d'attachement) : rien à créer ni à effacer
         * EN: back buffer depth (always in attachment layout): nothing to create or clear */
        t->hFramebuffer = r3v_hFramebuffer(t->stColor.hView, g.stBackDepth.hView, ulWidth, ulHeight);
    } else if (ulFlags & R3REN_TEX_RENDERTARGET) {
        t->ulFlags &= ~R3REN_TEX_SHAREDEPTH;
        r3v_bCreateImage(&t->stDepth, ulWidth, ulHeight, 1, g.eDepthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
                         VK_IMAGE_USAGE_TRANSFER_DST_BIT, r3v_ulDepthAspect());
        t->hFramebuffer = r3v_hFramebuffer(t->stColor.hView, t->stDepth.hView, ulWidth, ulHeight);
    }
    t->bAlive = 1;
    /* contenu initial : noir transparent, prêt à être lu | EN: initial contents: transparent black, ready to be read */
    r3v_vBeginRecording();
    f = &g.a_stFrame[g.iFrame];
    stRange.levelCount = t->ulLevels;
    r3v_vBarrier(f->hUploadCmd, t->stColor.hImage, VK_IMAGE_ASPECT_COLOR_BIT, 0, t->ulLevels, VK_IMAGE_LAYOUT_UNDEFINED,
                 VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    vkCmdClearColorImage(f->hUploadCmd, t->stColor.hImage, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &stZero, 1, &stRange);
    r3v_vBarrier(f->hUploadCmd, t->stColor.hImage, VK_IMAGE_ASPECT_COLOR_BIT, 0, t->ulLevels,
                 VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    if ((ulFlags & R3REN_TEX_RENDERTARGET) && !(t->ulFlags & R3REN_TEX_SHAREDEPTH)) {
        VkClearDepthStencilValue stDS = {1.0f, 0};
        VkImageSubresourceRange stD = {r3v_ulDepthAspect(), 0, 1, 0, 1};
        r3v_vBarrier(f->hUploadCmd, t->stDepth.hImage, r3v_ulDepthAspect(), 0, 1, VK_IMAGE_LAYOUT_UNDEFINED,
                     VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        vkCmdClearDepthStencilImage(f->hUploadCmd, t->stDepth.hImage, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &stDS, 1, &stD);
        r3v_vBarrier(f->hUploadCmd, t->stDepth.hImage, r3v_ulDepthAspect(), 0, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                     VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
    }
    f->bUploadUsed = 1;
    return i + 1;
}

void R3REN_TextureUpdate(R3REN_Texture hTex, uint32_t ulLevel, uint32_t ulX, uint32_t ulY, uint32_t ulWidth,
                         uint32_t ulHeight, const void *p_vPixels, uint32_t ulPitch)
{
    r3v_tdstTexture *t = r3v_p_stTex(hTex);
    r3v_tdstFrame *f;
    VkDeviceSize ulSize = (VkDeviceSize)ulWidth * ulHeight * 4, o;
    VkBufferImageCopy stCopy;
    if (t == NULL || ulLevel >= t->ulLevels || ulWidth == 0 || ulHeight == 0)
        return;
    r3v_vBeginRecording();
    f = &g.a_stFrame[g.iFrame];
    o = r3v_ulAlloc(&f->stStaging, ulSize, 16);
    if (o == UINT64_MAX) {
        r3v_vFlushUploads();
        o = r3v_ulAllocGrow(&f->stStaging, ulSize, 16, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, "de transit");
        if (o == UINT64_MAX)
            return;
    }
    for (uint32_t y = 0; y < ulHeight; y++)
        memcpy(f->stStaging.p_ucMapped + o + (VkDeviceSize)y * ulWidth * 4, (const uint8_t *)p_vPixels + (size_t)y * ulPitch,
               (size_t)ulWidth * 4);
    memset(&stCopy, 0, sizeof stCopy);
    stCopy.bufferOffset = o;
    stCopy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    stCopy.imageSubresource.mipLevel = ulLevel;
    stCopy.imageSubresource.layerCount = 1;
    stCopy.imageOffset.x = (int32_t)ulX;
    stCopy.imageOffset.y = (int32_t)ulY;
    stCopy.imageExtent.width = ulWidth;
    stCopy.imageExtent.height = ulHeight;
    stCopy.imageExtent.depth = 1;
    r3v_vBarrier(f->hUploadCmd, t->stColor.hImage, VK_IMAGE_ASPECT_COLOR_BIT, ulLevel, 1,
                 VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    vkCmdCopyBufferToImage(f->hUploadCmd, f->stStaging.hBuffer, t->stColor.hImage, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1,
                           &stCopy);
    r3v_vBarrier(f->hUploadCmd, t->stColor.hImage, VK_IMAGE_ASPECT_COLOR_BIT, ulLevel, 1,
                 VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    f->bUploadUsed = 1;
    g.stStats.ullTextureUploads++;
    g.stStats.ullTextureBytes += ulSize;
}

void R3REN_TextureDestroy(R3REN_Texture hTex)
{
    r3v_tdstTexture *t = r3v_p_stTex(hTex);
    r3v_tdstGarbage *k;
    if (t == NULL)
        return;
    if (g.hTarget == hTex)
        R3REN_SetRenderTarget(0);
    r3v_vBeginRecording();
    k = r3v_p_stGarbage();
    k->eKind = 1;
    k->a2_stImage[0] = t->stColor;
    k->a2_stImage[1] = t->stDepth;
    k->hFramebuffer = t->hFramebuffer;
    for (int i = 0; i < 4; i++)                /* liaison périmée | EN: stale binding */
        if (g.a4_hBoundViews[i] == t->stColor.hView)
            g.hBoundTexSet = VK_NULL_HANDLE;
    memset(t, 0, sizeof *t);
}

/* ---- Passe de rendu ---- | EN: ---- Render pass ---- */
static void r3v_vEndPass(void)
{
    if (g.bInPass) {
        vkCmdEndRenderPass(g.a_stFrame[g.iFrame].hCmd);
        g.bInPass = 0;
    }
}

static void r3v_vTargetSize(uint32_t *w, uint32_t *h)
{
    r3v_tdstTexture *t = r3v_p_stTex(g.hTarget);
    *w = t ? t->ulWidth : g.ulWidth;
    *h = t ? t->ulHeight : g.ulHeight;
}

static void r3v_vSetViewportScissor(void)
{
    VkCommandBuffer hCmd = g.a_stFrame[g.iFrame].hCmd;
    uint32_t tw, th;
    VkViewport v;
    VkRect2D r;
    r3v_vTargetSize(&tw, &th);
    v.x = (float)g.stViewport.ulX;
    v.y = (float)g.stViewport.ulY;
    v.width = (float)(g.stViewport.ulWidth ? g.stViewport.ulWidth : tw);
    v.height = (float)(g.stViewport.ulHeight ? g.stViewport.ulHeight : th);
    v.minDepth = g.stViewport.fMinZ;
    v.maxDepth = g.stViewport.fMaxZ;
    if (v.maxDepth <= v.minDepth)
        v.maxDepth = v.minDepth + 1e-6f;
    r.offset.x = (int32_t)(g.stViewport.ulX < tw ? g.stViewport.ulX : tw);
    r.offset.y = (int32_t)(g.stViewport.ulY < th ? g.stViewport.ulY : th);
    r.extent.width = (uint32_t)v.width;
    r.extent.height = (uint32_t)v.height;
    if ((uint32_t)r.offset.x + r.extent.width > tw)
        r.extent.width = tw - (uint32_t)r.offset.x;
    if ((uint32_t)r.offset.y + r.extent.height > th)
        r.extent.height = th - (uint32_t)r.offset.y;
    if (g.fScissorXScale > 0.0f && g.fScissorXScale < 1.0f) {
        int32_t lLo = (int32_t)((float)tw * (1.0f - g.fScissorXScale) * 0.5f + 0.5f), lHi = (int32_t)tw - lLo;
        int32_t lX0 = r.offset.x > lLo ? r.offset.x : lLo, lX1 = r.offset.x + (int32_t)r.extent.width;
        lX1 = lX1 < lHi ? lX1 : lHi;
        r.offset.x = lX0;
        r.extent.width = lX1 > lX0 ? (uint32_t)(lX1 - lX0) : 0;
    }
    vkCmdSetViewport(hCmd, 0, 1, &v);
    vkCmdSetScissor(hCmd, 0, 1, &r);
}

/* Ouvre la passe sur la cible courante ; iClear (bits de a8_hPass) : parties effacées au chargement, aux valeurs
 * a2_stClear (couleur, profondeur et gabarit) ; 0 : tout chargé
 * EN: Opens the pass on the current target; iClear (bits of a8_hPass): parts cleared on load, to the values
 * a2_stClear (color, depth and stencil); 0: everything loaded */
static void r3v_vBeginPassClear(int iClear, const VkClearValue *a2_stClear)
{
    r3v_tdstFrame *f;
    r3v_tdstTexture *t;
    VkRenderPassBeginInfo stBegin = {VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    r3v_vBeginRecording();
    if (g.bInPass)
        return;
    f = &g.a_stFrame[g.iFrame];
    t = r3v_p_stTex(g.hTarget);
    if (t && !t->bAttachmentLayout) {
        r3v_vBarrier(f->hCmd, t->stColor.hImage, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                     VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        t->bAttachmentLayout = 1;
    }
    stBegin.renderPass = g.a8_hPass[iClear & 7];
    stBegin.framebuffer = t ? t->hFramebuffer : g.hBackFramebuffer;
    if (iClear) {
        stBegin.clearValueCount = 2;
        stBegin.pClearValues = a2_stClear;
    }
    r3v_vTargetSize(&stBegin.renderArea.extent.width, &stBegin.renderArea.extent.height);
    vkCmdBeginRenderPass(f->hCmd, &stBegin, VK_SUBPASS_CONTENTS_INLINE);
    g.ullPasses++;
    g.bInPass = 1;
    g.hBoundPipeline = VK_NULL_HANDLE;
    g.hBoundTexSet = VK_NULL_HANDLE;
    r3v_vSetViewportScissor();
}

static void r3v_vBeginPass(void)
{
    r3v_vBeginPassClear(0, NULL);
}

/* Fin d'usage d'une cible de rendu texture : retour à la disposition de lecture
 * EN: End of use of a texture render target: back to the read layout */
static void r3v_vReleaseTarget(void)
{
    r3v_tdstTexture *t = r3v_p_stTex(g.hTarget);
    r3v_vEndPass();
    if (t && t->bAttachmentLayout) {
        r3v_vBarrier(g.a_stFrame[g.iFrame].hCmd, t->stColor.hImage, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1,
                     VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        t->bAttachmentLayout = 0;
    }
}

void R3REN_SetRenderTarget(R3REN_Texture hTex)
{
    r3v_tdstTexture *t = r3v_p_stTex(hTex);
    if (!g.bReady)
        return;
    if (t && !(t->ulFlags & R3REN_TEX_RENDERTARGET))
        hTex = 0;
    if (hTex == g.hTarget)
        return;
    if (g.bRecording)
        r3v_vReleaseTarget();
    g.hTarget = hTex;
}

/* ---- État ---- | EN: ---- State ---- */
void R3REN_SetState(const R3REN_State *p_stState) { g.stState = *p_stState; }
void R3REN_SetTransform(uint32_t eWhich, const float a16_fMatrix[16])
{
    if (eWhich < R3REN_XF_COUNT)
        memcpy(g.a_16_fXform[eWhich], a16_fMatrix, 64);
}
void R3REN_SetViewport(const R3REN_Viewport *p_stViewport)
{
    g.stViewport = *p_stViewport;
    if (g.bInPass)
        r3v_vSetViewportScissor();
}
void R3REN_SetLight(uint32_t ulIndex, const R3REN_Light *p_stLight)
{
    if (ulIndex >= R3REN_C_lMaxLights)
        return;
    g.a_bLightOn[ulIndex] = p_stLight != NULL;
    if (p_stLight)
        g.a_stLight[ulIndex] = *p_stLight;
}
void R3REN_SetMaterial(const R3REN_Material *p_stMaterial) { g.stMaterial = *p_stMaterial; }

/* ---- Pipelines ---- */
static VkBlendFactor r3v_eBlend(uint32_t e, int bSrcOfBoth)
{
    switch (e) {
    case 1: return VK_BLEND_FACTOR_ZERO;
    case 2: return VK_BLEND_FACTOR_ONE;
    case 3: return VK_BLEND_FACTOR_SRC_COLOR;
    case 4: return VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR;
    case 5: return VK_BLEND_FACTOR_SRC_ALPHA;
    case 6: return VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    case 7: return VK_BLEND_FACTOR_DST_ALPHA;
    case 8: return VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA;
    case 9: return VK_BLEND_FACTOR_DST_COLOR;
    case 10: return VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR;
    case 11: return VK_BLEND_FACTOR_SRC_ALPHA_SATURATE;
    case 12: return bSrcOfBoth ? VK_BLEND_FACTOR_SRC_ALPHA : VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;   /* BOTHSRCALPHA */
    case 13: return bSrcOfBoth ? VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA : VK_BLEND_FACTOR_SRC_ALPHA;   /* BOTHINVSRCALPHA */
    default: return VK_BLEND_FACTOR_ONE;
    }
}

static VkCompareOp r3v_eCmp(uint32_t e) { return (e >= 1 && e <= 8) ? (VkCompareOp)(e - 1) : VK_COMPARE_OP_ALWAYS; }
static VkStencilOp r3v_eStencilOp(uint32_t e) { return (e >= 1 && e <= 8) ? (VkStencilOp)(e - 1) : VK_STENCIL_OP_KEEP; }

static VkFormat r3v_eAttribFormat(uint32_t eType)
{
    switch (eType) {
    case R3REN_TYPE_FLOAT1: return VK_FORMAT_R32_SFLOAT;
    case R3REN_TYPE_FLOAT2: return VK_FORMAT_R32G32_SFLOAT;
    case R3REN_TYPE_FLOAT3: return VK_FORMAT_R32G32B32_SFLOAT;
    case R3REN_TYPE_FLOAT4: return VK_FORMAT_R32G32B32A32_SFLOAT;
    default: return VK_FORMAT_B8G8R8A8_UNORM;
    }
}

/* Décalages des valeurs par défaut dans g.stDefaults : normale, diffuse, spéculaire, coordonnées
 * EN: Offsets of the default values in g.stDefaults: normal, diffuse, specular, coordinates */
#define R3V_DEF_NORMAL 0
#define R3V_DEF_DIFFUSE 16
#define R3V_DEF_SPECULAR 20
#define R3V_DEF_TEXCOORD 32

static VkPipeline r3v_hCreatePipeline(const r3v_tdstPipeKey *k)
{
    VkVertexInputBindingDescription a3_stBind[3];
    VkVertexInputAttributeDescription a_stAttr[R3REN_ATTR_COUNT];
    uint32_t ulNbBind = 0;
    VkPipelineVertexInputStateCreateInfo stVI = {VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo stIA = {VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    VkPipelineViewportStateCreateInfo stVP = {VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    VkPipelineRasterizationStateCreateInfo stRS = {VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    VkPipelineMultisampleStateCreateInfo stMS = {VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    VkPipelineDepthStencilStateCreateInfo stDS = {VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    VkPipelineColorBlendAttachmentState stBA;
    VkPipelineColorBlendStateCreateInfo stCB = {VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    VkDynamicState a5_eDyn[5] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_STENCIL_REFERENCE,
                                 VK_DYNAMIC_STATE_STENCIL_COMPARE_MASK, VK_DYNAMIC_STATE_STENCIL_WRITE_MASK};
    VkPipelineDynamicStateCreateInfo stDyn = {VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    VkPipelineShaderStageCreateInfo a2_stStage[2];
    VkSpecializationMapEntry a_stSpecMap[R3V_C_lFragSpec];
    VkSpecializationInfo stSpec;
    VkGraphicsPipelineCreateInfo stInfo = {VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    VkStencilOpState stSO;
    VkPipeline hPipe = VK_NULL_HANDLE;

    for (uint32_t s = 0; s < k->ucNbStreams && s < 2; s++) {
        a3_stBind[ulNbBind].binding = s;
        a3_stBind[ulNbBind].stride = k->a2_uwStride[s];
        a3_stBind[ulNbBind].inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
        ulNbBind++;
    }
    a3_stBind[ulNbBind].binding = 2;           /* valeurs par défaut : une seule « instance »
                                                * EN: default values: a single "instance" */
    a3_stBind[ulNbBind].stride = 64;
    a3_stBind[ulNbBind].inputRate = VK_VERTEX_INPUT_RATE_INSTANCE;
    ulNbBind++;
    for (uint32_t i = 0; i < R3REN_ATTR_COUNT; i++) {
        const R3REN_Attrib *a = &k->a_stAttrib[i];
        a_stAttr[i].location = i;
        if (a->eType != R3REN_TYPE_NONE) {
            a_stAttr[i].binding = a->ucStream;
            a_stAttr[i].format = r3v_eAttribFormat(a->eType);
            a_stAttr[i].offset = a->uwOffset;
        } else {
            a_stAttr[i].binding = 2;
            a_stAttr[i].format = i == R3REN_ATTR_NORMAL ? VK_FORMAT_R32G32B32_SFLOAT
                               : (i == R3REN_ATTR_DIFFUSE || i == R3REN_ATTR_SPECULAR) ? VK_FORMAT_B8G8R8A8_UNORM
                               : VK_FORMAT_R32G32B32A32_SFLOAT;
            a_stAttr[i].offset = i == R3REN_ATTR_NORMAL ? R3V_DEF_NORMAL : i == R3REN_ATTR_DIFFUSE ? R3V_DEF_DIFFUSE
                               : i == R3REN_ATTR_SPECULAR ? R3V_DEF_SPECULAR : R3V_DEF_TEXCOORD;
        }
    }
    stVI.vertexBindingDescriptionCount = ulNbBind;
    stVI.pVertexBindingDescriptions = a3_stBind;
    stVI.vertexAttributeDescriptionCount = R3REN_ATTR_COUNT;
    stVI.pVertexAttributeDescriptions = a_stAttr;
    stIA.topology = (VkPrimitiveTopology)k->eTopology;
    stVP.viewportCount = stVP.scissorCount = 1;
    stRS.polygonMode = VK_POLYGON_MODE_FILL;
    stRS.cullMode = k->eCull == 2 ? VK_CULL_MODE_FRONT_BIT : k->eCull == 3 ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE;
    stRS.frontFace = VK_FRONT_FACE_CLOCKWISE;  /* Direct3D : faces avant dans le sens horaire à l'écran
                                                * EN: Direct3D: front faces clockwise on screen */
    stRS.lineWidth = 1.0f;
    stMS.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    stDS.depthTestEnable = k->bZTest;
    stDS.depthWriteEnable = k->bZWrite;
    stDS.depthCompareOp = k->bZTest ? r3v_eCmp(k->eZFunc) : VK_COMPARE_OP_ALWAYS;
    stDS.stencilTestEnable = k->bStencil;
    memset(&stSO, 0, sizeof stSO);
    stSO.failOp = r3v_eStencilOp(k->eStencilFail);
    stSO.passOp = r3v_eStencilOp(k->eStencilPass);
    stSO.depthFailOp = r3v_eStencilOp(k->eStencilZFail);
    stSO.compareOp = r3v_eCmp(k->eStencilFunc);
    stDS.front = stDS.back = stSO;
    stDS.maxDepthBounds = 1.0f;
    memset(&stBA, 0, sizeof stBA);
    stBA.blendEnable = k->bBlend;
    stBA.srcColorBlendFactor = stBA.srcAlphaBlendFactor = r3v_eBlend(k->eSrcBlend, 1);
    stBA.dstColorBlendFactor = stBA.dstAlphaBlendFactor =
        (k->eSrcBlend == 12 || k->eSrcBlend == 13) ? r3v_eBlend(k->eSrcBlend, 0) : r3v_eBlend(k->eDestBlend, 0);
    stBA.colorBlendOp = stBA.alphaBlendOp = k->eBlendOp == 2 ? VK_BLEND_OP_SUBTRACT : k->eBlendOp == 3
                                            ? VK_BLEND_OP_REVERSE_SUBTRACT : k->eBlendOp == 4 ? VK_BLEND_OP_MIN
                                            : k->eBlendOp == 5 ? VK_BLEND_OP_MAX : VK_BLEND_OP_ADD;
    stBA.colorWriteMask = k->ucColorMask;
    stCB.attachmentCount = 1;
    stCB.pAttachments = &stBA;
    stDyn.dynamicStateCount = 5;
    stDyn.pDynamicStates = a5_eDyn;
    memset(a2_stStage, 0, sizeof a2_stStage);
    a2_stStage[0].sType = a2_stStage[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    a2_stStage[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    a2_stStage[0].module = g.hVert;
    a2_stStage[0].pName = "main";
    a2_stStage[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    a2_stStage[1].module = k->bDiscard ? g.hFrag : g.hFragNoDiscard;
    a2_stStage[1].pName = "main";
    if (k->a_ulFragSpec[0]) {
        for (uint32_t i = 0; i < R3V_C_lFragSpec; i++) {
            a_stSpecMap[i].constantID = i;
            a_stSpecMap[i].offset = i * 4;
            a_stSpecMap[i].size = 4;
        }
        stSpec.mapEntryCount = R3V_C_lFragSpec;
        stSpec.pMapEntries = a_stSpecMap;
        stSpec.dataSize = sizeof k->a_ulFragSpec;
        stSpec.pData = k->a_ulFragSpec;
        a2_stStage[1].pSpecializationInfo = &stSpec;
    }
    stInfo.stageCount = 2;
    stInfo.pStages = a2_stStage;
    stInfo.pVertexInputState = &stVI;
    stInfo.pInputAssemblyState = &stIA;
    stInfo.pViewportState = &stVP;
    stInfo.pRasterizationState = &stRS;
    stInfo.pMultisampleState = &stMS;
    stInfo.pDepthStencilState = &stDS;
    stInfo.pColorBlendState = &stCB;
    stInfo.pDynamicState = &stDyn;
    stInfo.layout = g.hPipelineLayout;
    stInfo.renderPass = g.hRenderPass;
    {
        double t0 = r3v_dNow(), dMs;
        R3PROF_Begin(R3PROF_PIPELINES);
        R3V_M_CHECK(vkCreateGraphicsPipelines(g.hDevice, VK_NULL_HANDLE, 1, &stInfo, NULL, &hPipe));
        R3PROF_End(R3PROF_PIPELINES);
        dMs = 1000.0 * (r3v_dNow() - t0);      /* compilation à la première utilisation (Metal sous MoltenVK)
                                                * EN: compiled at first use (Metal under MoltenVK) */
        g.stStats.dPipelineMs += dMs;
        g.dPipeTime += dMs;
        if (dMs > g.dPipeMax)
            g.dPipeMax = dMs;
    }
    g.stStats.ullPipelines++;
    return hPipe;
}

static VkPipeline r3v_hPipeline(const r3v_tdstPipeKey *k)
{
    uint32_t h = 2166136261u;
    const uint8_t *p = (const uint8_t *)k;
    for (size_t i = 0; i < sizeof *k; i++)
        h = (h ^ p[i]) * 16777619u;
    for (uint32_t n = 0; n < R3V_C_lPipelineSlots; n++) {
        r3v_tdstPipeSlot *s = &g.a_stPipe[(h + n) & (R3V_C_lPipelineSlots - 1)];
        if (!s->bUsed) {
            s->bUsed = 1;
            s->stKey = *k;
            s->hPipeline = r3v_hCreatePipeline(k);
            return s->hPipeline;
        }
        if (memcmp(&s->stKey, k, sizeof *k) == 0)
            return s->hPipeline;
    }
    return VK_NULL_HANDLE;
}

static VkSampler r3v_hSampler(const R3REN_Stage *st)
{
    uint32_t ulKey = (uint32_t)st->eAddressU | (uint32_t)st->eAddressV << 4 | (uint32_t)st->eMagFilter << 8 |
                     (uint32_t)st->eMinFilter << 12 | (uint32_t)st->eMipFilter << 16 | 1u << 24;
    for (uint32_t n = 0; n < R3V_C_lSamplerSlots; n++) {
        r3v_tdstSamplerSlot *s = &g.a_stSampler[(ulKey * 2654435761u + n) % R3V_C_lSamplerSlots];
        if (s->ulKey == ulKey)
            return s->hSampler;
        if (s->ulKey == 0) {
            VkSamplerCreateInfo stInfo = {VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
            uint8_t a2_e[2] = {st->eAddressU, st->eAddressV};
            VkSamplerAddressMode a2_eMode[2];
            for (int i = 0; i < 2; i++)
                a2_eMode[i] = a2_e[i] == 2 ? VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT
                            : (a2_e[i] == 3 || a2_e[i] == 5) ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE
                            : a2_e[i] == 4 ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER : VK_SAMPLER_ADDRESS_MODE_REPEAT;
            stInfo.magFilter = st->eMagFilter >= 2 ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
            stInfo.minFilter = st->eMinFilter >= 2 ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
            stInfo.mipmapMode = st->eMipFilter >= 2 ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
            stInfo.addressModeU = a2_eMode[0];
            stInfo.addressModeV = a2_eMode[1];
            stInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
            stInfo.maxLod = st->eMipFilter == 0 ? 0.0f : 16.0f;
            stInfo.borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;
            R3V_M_CHECK(vkCreateSampler(g.hDevice, &stInfo, NULL, &s->hSampler));
            s->ulKey = ulKey;
            return s->hSampler;
        }
    }
    return g.a_stSampler[0].hSampler;
}

static VkDescriptorSet r3v_hAllocTextureSet(void)
{
    r3v_tdstFrame *f = &g.a_stFrame[g.iFrame];
    VkDescriptorSetAllocateInfo stAlloc = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    VkDescriptorSet hSet = VK_NULL_HANDLE;
    stAlloc.descriptorSetCount = 1;
    stAlloc.pSetLayouts = &g.hTextureLayout;
    while (f->iCurPool < 16) {
        if (f->iCurPool == f->iNbPools) {
            VkDescriptorPoolSize stSize = {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 4 * 4096};
            VkDescriptorPoolCreateInfo stInfo = {VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
            stInfo.maxSets = 4096;
            stInfo.poolSizeCount = 1;
            stInfo.pPoolSizes = &stSize;
            if (vkCreateDescriptorPool(g.hDevice, &stInfo, NULL, &f->a_hPools[f->iNbPools]) != VK_SUCCESS)
                return VK_NULL_HANDLE;
            f->iNbPools++;
        }
        stAlloc.descriptorPool = f->a_hPools[f->iCurPool];
        if (vkAllocateDescriptorSets(g.hDevice, &stAlloc, &hSet) == VK_SUCCESS)
            return hSet;
        f->iCurPool++;
    }
    return VK_NULL_HANDLE;
}

/* ---- Uniformes ---- | EN: ---- Uniforms ---- */
static void r3v_vColor(float a4[4], uint32_t c)
{
    a4[0] = (float)((c >> 16) & 255) / 255.0f;
    a4[1] = (float)((c >> 8) & 255) / 255.0f;
    a4[2] = (float)(c & 255) / 255.0f;
    a4[3] = (float)(c >> 24) / 255.0f;
}

/* Constantes de spécialisation du nuanceur de points : les mêmes valeurs que r3v_vFillUniforms met dans flags et
 * stageColor/stageAlpha/stageTex, figées dans la pipeline (r3_fixed.frag, SC_…)
 * EN: Specialization constants of the pixel shader: the same values that r3v_vFillUniforms puts in flags and
 * stageColor/stageAlpha/stageTex, frozen into the pipeline (r3_fixed.frag, SC_…) */
static void r3v_vFragSpec(uint32_t *a_ulSpec, const R3REN_VertexLayout *l)
{
    const R3REN_State *s = &g.stState;
    uint32_t ulFog = 0;
    int bOn = 1;
    if (g.bNoSpec)
        return;
    a_ulSpec[0] = 1;
    for (int i = 0; i < 4; i++) {
        const R3REN_Stage *t = &s->a_stStage[i];
        uint32_t ulOp = bOn ? t->eColorOp : 1;
        if (ulOp <= 1) {                       /* étage éteint : il arrête la boucle, le reste est sans effet
                                                * EN: disabled stage: it stops the loop, the rest has no effect */
            a_ulSpec[1 + i] = 1;
            for (int j = i + 1; j < 4; j++)
                a_ulSpec[1 + j] = 1;
            break;
        }
        a_ulSpec[1 + i] = ulOp | (uint32_t)t->eColorArg1 << 8 | (uint32_t)t->eColorArg2 << 16 |
                          (uint32_t)t->eColorArg0 << 24;
        a_ulSpec[5 + i] = (uint32_t)t->eAlphaOp | (uint32_t)t->eAlphaArg1 << 8 | (uint32_t)t->eAlphaArg2 << 16 |
                          (uint32_t)t->eAlphaArg0 << 24;
        a_ulSpec[9 + i] = (uint32_t)t->ucTransformFlags | (uint32_t)(t->eResultArg == 5 ? 5 : 1) << 8 |
                          (t->hTexture ? 1u << 16 : 0u);
        bOn = t->eColorOp > 1;
    }
    if (s->bSpecular)
        ulFog |= 1;
    if (s->bFog && (s->eFogTableMode || s->eFogVertexMode || l->bPreTransformed)) {
        ulFog |= 2;
        if (s->eFogTableMode)
            ulFog |= 4;
    }
    ulFog |= (uint32_t)(s->eFogTableMode ? s->eFogTableMode : s->eFogVertexMode) << 8;
    a_ulSpec[13] = ulFog;
}

static void r3v_vFillUniforms(r3v_tdstUniforms *u, const R3REN_VertexLayout *l)
{
    const R3REN_State *s = &g.stState;
    uint32_t tw, th;
    int f = 0, n = 0;
    memset(u, 0, sizeof *u);
    memcpy(u->a16_fWorld, g.a_16_fXform[R3REN_XF_WORLD], 64);
    memcpy(u->a16_fView, g.a_16_fXform[R3REN_XF_VIEW], 64);
    memcpy(u->a16_fProj, g.a_16_fXform[R3REN_XF_PROJECTION], 64);
    for (int i = 0; i < 4; i++)
        memcpy(u->a4_16_fTex[i], g.a_16_fXform[R3REN_XF_TEXTURE0 + i], 64);
    r3v_vTargetSize(&tw, &th);
    u->a4_fViewport[0] = (float)g.stViewport.ulX;
    u->a4_fViewport[1] = (float)g.stViewport.ulY;
    u->a4_fViewport[2] = (float)(g.stViewport.ulWidth ? g.stViewport.ulWidth : tw);
    u->a4_fViewport[3] = (float)(g.stViewport.ulHeight ? g.stViewport.ulHeight : th);
    u->a4_fTarget[0] = (float)tw;
    u->a4_fTarget[1] = (float)th;
    u->a4_fTarget[2] = s->fScreenXScale > 0.0f ? s->fScreenXScale : 1.0f;   /* r3_fixed.vert : target.z
                                                                             * EN: r3_fixed.vert: target.z */
    r3v_vColor(u->a4_fAmbient, s->ulAmbient);
    memcpy(u->a4_fMatDiffuse, &g.stMaterial.stDiffuse, 16);
    memcpy(u->a4_fMatAmbient, &g.stMaterial.stAmbient, 16);
    memcpy(u->a4_fMatSpecular, &g.stMaterial.stSpecular, 12);
    u->a4_fMatSpecular[3] = g.stMaterial.fPower;
    memcpy(u->a4_fMatEmissive, &g.stMaterial.stEmissive, 16);
    u->a4_fFog[0] = s->fFogStart;
    u->a4_fFog[1] = s->fFogEnd;
    u->a4_fFog[2] = s->fFogDensity;
    r3v_vColor(u->a4_fFogColor, s->ulFogColor);
    r3v_vColor(u->a4_fTFactor, s->ulTextureFactor);
    u->a4_fAlphaRef[0] = (float)s->ucAlphaRef;
    if (l->bPreTransformed) f |= R3F_PRETRANSFORMED;
    if (s->bLighting && !l->bPreTransformed) f |= R3F_LIGHTING;
    if (s->bColorVertex) f |= R3F_COLORVERTEX;
    if (s->bNormalizeNormals) f |= R3F_NORMALIZE;
    if (s->bSpecular) f |= R3F_SPECULAR;
    if (s->bLocalViewer) f |= R3F_LOCALVIEWER;
    if (s->bFog && (s->eFogTableMode || s->eFogVertexMode || l->bPreTransformed)) {
        f |= R3F_FOG;
        if (s->eFogTableMode) f |= R3F_TABLEFOG;
        if (s->bRangeFog) f |= R3F_RANGEFOG;
    }
    if (l->a_stAttrib[R3REN_ATTR_DIFFUSE].eType) f |= R3F_HAS_DIFFUSE;
    if (l->a_stAttrib[R3REN_ATTR_SPECULAR].eType) f |= R3F_HAS_SPECULAR;
    if (l->a_stAttrib[R3REN_ATTR_NORMAL].eType) f |= R3F_HAS_NORMAL;
    u->a4_lFlags[0] = f;
    u->a4_lFlags[2] = s->eFogTableMode ? s->eFogTableMode : s->eFogVertexMode;
    u->a4_lFlags[3] = s->bAlphaTest ? s->eAlphaFunc : 8;
    u->a4_lMatSrc[0] = s->eDiffuseSource;
    u->a4_lMatSrc[1] = s->eSpecularSource;
    u->a4_lMatSrc[2] = s->eAmbientSource;
    u->a4_lMatSrc[3] = s->eEmissiveSource;
    for (int i = 0; i < 4; i++) {
        uint8_t e = l->a_stAttrib[R3REN_ATTR_TEXCOORD0 + i].eType;
        u->a4_lTexDims[i] = (e >= R3REN_TYPE_FLOAT1 && e <= R3REN_TYPE_FLOAT4) ? e - R3REN_TYPE_FLOAT1 + 1 : 0;
    }
    for (int i = 0; i < 4; i++) {
        const R3REN_Stage *t = &s->a_stStage[i];
        int bOn = i == 0 || s->a_stStage[i - 1].eColorOp > 1;
        for (int j = 0; j < i; j++)
            if (s->a_stStage[j].eColorOp <= 1)
                bOn = 0;
        u->a4_4_lStageColor[i][0] = bOn ? t->eColorOp : 1;
        u->a4_4_lStageColor[i][1] = t->eColorArg1;
        u->a4_4_lStageColor[i][2] = t->eColorArg2;
        u->a4_4_lStageColor[i][3] = t->eColorArg0;
        u->a4_4_lStageAlpha[i][0] = t->eAlphaOp;
        u->a4_4_lStageAlpha[i][1] = t->eAlphaArg1;
        u->a4_4_lStageAlpha[i][2] = t->eAlphaArg2;
        u->a4_4_lStageAlpha[i][3] = t->eAlphaArg0;
        u->a4_4_lStageTex[i][0] = t->ucTexCoordIndex;
        u->a4_4_lStageTex[i][1] = t->eTexGen;
        u->a4_4_lStageTex[i][2] = t->ucTransformFlags;
        u->a4_4_lStageTex[i][3] = (t->eResultArg == 5 ? 5 : 1) | (t->hTexture ? 0x100 : 0);
    }
    for (int i = 0; i < R3REN_C_lMaxLights; i++) {
        const R3REN_Light *L = &g.a_stLight[i];
        r3v_tdstLightU *d;
        if (!g.a_bLightOn[i])
            continue;
        d = &u->a8_stLight[n++];
        memcpy(d->a4_fDiffuse, &L->stDiffuse, 16);
        memcpy(d->a4_fSpecular, &L->stSpecular, 16);
        memcpy(d->a4_fAmbient, &L->stAmbient, 16);
        memcpy(d->a4_fPosition, L->a3_fPosition, 12);
        d->a4_fPosition[3] = (float)L->eType;
        memcpy(d->a4_fDirection, L->a3_fDirection, 12);
        d->a4_fDirection[3] = L->fRange > 0.0f ? L->fRange : 1e30f;
        d->a4_fAtten[0] = L->fAttenuation0;
        d->a4_fAtten[1] = L->fAttenuation1;
        d->a4_fAtten[2] = L->fAttenuation2;
        d->a4_fAtten[3] = L->fFalloff;
        d->a4_fSpot[0] = cosf(L->fTheta * 0.5f);
        d->a4_fSpot[1] = cosf(L->fPhi * 0.5f);
    }
    u->a4_lFlags[1] = n;
}

/* ---- Dessin ---- | EN: ---- Drawing ---- */
static uint32_t r3v_ulVerticesOfPrim(uint32_t ePrim, uint32_t n)
{
    switch (ePrim) {
    case 1: return n;
    case 2: return 2 * n;
    case 3: return n + 1;
    case 4: return 3 * n;
    default: return n + 2;
    }
}

static void r3v_vSubmit(const R3REN_Draw *d);

void R3REN_Submit(const R3REN_Draw *d)
{
    double t0 = g.bStatsOn ? r3v_dNow() : 0.0;
    r3v_vSubmit(d);
    if (g.bStatsOn)
        g.dSubmitTime += r3v_dNow() - t0;
}

static void r3v_vSubmit(const R3REN_Draw *d)
{
    const R3REN_State *s = &g.stState;
    const R3REN_VertexLayout *l = d->p_stLayout;
    r3v_tdstFrame *f;
    r3v_tdstPipeKey k;
    VkPipeline hPipe;
    VkDeviceSize a3_ulOffsets[3], ulUni;
    VkBuffer a3_hBuffers[3];
    uint32_t ulNbIdx = d->ulIndexCount, ulDynOffset;
    int bFan = d->ePrimitive == 6;
    const uint16_t *p_uwIdx = d->p_uwIndices;
    VkCommandBuffer hCmd;
    if (!g.bReady || d->ulPrimitiveCount == 0 || d->ulVertexCount == 0 || d->ePrimitive < 1 || d->ePrimitive > 6)
        return;
    if (d->ePrimitive == 1)                    /* points : taille non émulée | EN: points: size not emulated */
        return;
    r3v_vBeginPass();
    f = &g.a_stFrame[g.iFrame];
    hCmd = f->hCmd;
    {
        float fScale = s->fScreenXScale > 0.0f && s->fScreenXScale < 1.0f ? s->fScreenXScale : 1.0f;
        if (fScale != (g.fScissorXScale > 0.0f ? g.fScissorXScale : 1.0f)) {
            g.fScissorXScale = fScale;
            r3v_vSetViewportScissor();
        }
    }

    /* pipeline */
    memset(&k, 0, sizeof k);
    memcpy(k.a_stAttrib, l->a_stAttrib, sizeof k.a_stAttrib);
    k.a2_uwStride[0] = l->a2_uwStride[0];
    k.a2_uwStride[1] = l->ucNbStreams > 1 ? l->a2_uwStride[1] : 0;
    k.ucNbStreams = l->ucNbStreams ? l->ucNbStreams : 1;
    k.eTopology = (uint8_t)(d->ePrimitive == 2 ? VK_PRIMITIVE_TOPOLOGY_LINE_LIST : d->ePrimitive == 3
                            ? VK_PRIMITIVE_TOPOLOGY_LINE_STRIP : d->ePrimitive == 5 ? VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP
                            : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST);   /* éventails : convertis en listes
                                                                       * EN: fans: converted to lists */
    k.bBlend = s->bBlend;
    if (s->bBlend) {
        k.eSrcBlend = s->eSrcBlend;
        k.eDestBlend = s->eDestBlend;
        k.eBlendOp = s->eBlendOp;
    }
    k.ucColorMask = s->ucColorWriteMask;
    k.bZTest = s->bZTest;
    k.bZWrite = s->bZTest && s->bZWrite;
    k.eZFunc = s->bZTest ? s->eZFunc : 0;
    k.eCull = s->eCullMode;
    /* D3DCMP_ALWAYS (8), ou fonction nulle (traitée comme ALWAYS par le nuanceur) : aucun point rejeté
     * EN: D3DCMP_ALWAYS (8), or null function (treated as ALWAYS by the shader): no pixel rejected */
    k.bDiscard = s->bAlphaTest && s->eAlphaFunc != 8 && s->eAlphaFunc != 0;
    r3v_vFragSpec(k.a_ulFragSpec, l);
    k.bStencil = s->bStencil;
    if (s->bStencil) {
        k.eStencilFunc = s->eStencilFunc;
        k.eStencilFail = s->eStencilFail;
        k.eStencilZFail = s->eStencilZFail;
        k.eStencilPass = s->eStencilPass;
    }
    for (uint32_t i = 0; i < k.ucNbStreams; i++)
        if (k.a2_uwStride[i] == 0) {           /* pas nul (non pris en charge par la portabilité) : dessin ignoré
                                                * EN: zero stride (not supported by portability): draw ignored */
            static int bSaid;
            if (!bSaid++)
                fprintf(stderr, "[vulkan] dessin ignoré : flux %u de pas nul (primitive %u, %u sommets)\n", i,
                        d->ePrimitive, d->ulVertexCount);
            return;
        }
    hPipe = r3v_hPipeline(&k);
    if (hPipe == VK_NULL_HANDLE)
        return;

    /* sommets : ceux de ulFirstVertex à ulFirstVertex + ulVertexCount − 1 de chaque flux
     * EN: vertices: those from ulFirstVertex to ulFirstVertex + ulVertexCount − 1 of each stream */
    for (uint32_t i = 0; i < k.ucNbStreams; i++) {
        VkDeviceSize ulBytes = (VkDeviceSize)d->ulVertexCount * l->a2_uwStride[i], o;
        if (d->a2_pvStream[i] == NULL || l->a2_uwStride[i] == 0) {
            a3_hBuffers[i] = g.stDefaults.hBuffer;
            a3_ulOffsets[i] = 0;
            continue;
        }
        o = r3v_ulAllocGrow(&f->stVertex, ulBytes, 16, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, "des sommets");
        if (o == UINT64_MAX)
            return;
        memcpy(f->stVertex.p_ucMapped + o, (const uint8_t *)d->a2_pvStream[i] + (size_t)d->ulFirstVertex * l->a2_uwStride[i],
               (size_t)ulBytes);
        a3_hBuffers[i] = f->stVertex.hBuffer;
        a3_ulOffsets[i] = o;
    }
    a3_hBuffers[2] = g.stDefaults.hBuffer;
    a3_ulOffsets[2] = 0;

    /* index (éventails : convertis en listes de triangles) | EN: indices (fans: converted to triangle lists) */
    if (bFan) {
        uint32_t n = d->ulPrimitiveCount;
        VkDeviceSize o = r3v_ulAllocGrow(&f->stIndex, (VkDeviceSize)n * 6, 4, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, "des index");
        uint16_t *w;
        if (o == UINT64_MAX)
            return;
        w = (uint16_t *)(f->stIndex.p_ucMapped + o);
        for (uint32_t t = 0; t < n; t++) {
            uint32_t a = 0, b = t + 1, c = t + 2;
            if (p_uwIdx) {
                w[3 * t] = p_uwIdx[a]; w[3 * t + 1] = p_uwIdx[b]; w[3 * t + 2] = p_uwIdx[c];
            } else {
                w[3 * t] = (uint16_t)(d->ulFirstVertex + a); w[3 * t + 1] = (uint16_t)(d->ulFirstVertex + b);
                w[3 * t + 2] = (uint16_t)(d->ulFirstVertex + c);
            }
        }
        ulNbIdx = 3 * n;
        vkCmdBindIndexBuffer(hCmd, f->stIndex.hBuffer, o, VK_INDEX_TYPE_UINT16);
    } else if (p_uwIdx) {
        VkDeviceSize o = r3v_ulAllocGrow(&f->stIndex, (VkDeviceSize)ulNbIdx * 2, 4, VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                                         "des index");
        if (o == UINT64_MAX)
            return;
        memcpy(f->stIndex.p_ucMapped + o, p_uwIdx, (size_t)ulNbIdx * 2);
        vkCmdBindIndexBuffer(hCmd, f->stIndex.hBuffer, o, VK_INDEX_TYPE_UINT16);
    }

    /* uniformes | EN: uniforms */
    ulUni = r3v_ulAllocGrow(&f->stUniform, sizeof(r3v_tdstUniforms), g.stProps.limits.minUniformBufferOffsetAlignment,
                            VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, "des constantes");
    if (ulUni == UINT64_MAX)
        return;
    r3v_vFillUniforms((r3v_tdstUniforms *)(f->stUniform.p_ucMapped + ulUni), l);
    ulDynOffset = (uint32_t)ulUni;

    /* textures */
    {
        VkImageView a4_hViews[4];
        VkSampler a4_hSamplers[4];
        r3v_tdstTexture *w = r3v_p_stTex(g.hWhite);
        for (int i = 0; i < 4; i++) {
            r3v_tdstTexture *t = r3v_p_stTex(s->a_stStage[i].hTexture);
            if (t && t->bAttachmentLayout)    /* cible en cours : non lisible | EN: current target: not readable */
                t = NULL;
            a4_hViews[i] = t ? t->stColor.hView : w->stColor.hView;
            a4_hSamplers[i] = r3v_hSampler(&s->a_stStage[i]);
        }
        if (g.hBoundTexSet == VK_NULL_HANDLE || memcmp(a4_hViews, g.a4_hBoundViews, sizeof a4_hViews) ||
            memcmp(a4_hSamplers, g.a4_hBoundSamplers, sizeof a4_hSamplers)) {
            VkDescriptorSet hSet = r3v_hAllocTextureSet();
            VkDescriptorImageInfo a4_stImg[4];
            VkWriteDescriptorSet stWrite = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            if (hSet == VK_NULL_HANDLE)
                return;
            for (int i = 0; i < 4; i++) {
                a4_stImg[i].sampler = a4_hSamplers[i];
                a4_stImg[i].imageView = a4_hViews[i];
                a4_stImg[i].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            }
            stWrite.dstSet = hSet;
            stWrite.descriptorCount = 4;
            stWrite.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            stWrite.pImageInfo = a4_stImg;
            vkUpdateDescriptorSets(g.hDevice, 1, &stWrite, 0, NULL);
            vkCmdBindDescriptorSets(hCmd, VK_PIPELINE_BIND_POINT_GRAPHICS, g.hPipelineLayout, 1, 1, &hSet, 0, NULL);
            g.hBoundTexSet = hSet;
            memcpy(g.a4_hBoundViews, a4_hViews, sizeof a4_hViews);
            memcpy(g.a4_hBoundSamplers, a4_hSamplers, sizeof a4_hSamplers);
        }
    }

    if (hPipe != g.hBoundPipeline) {
        vkCmdBindPipeline(hCmd, VK_PIPELINE_BIND_POINT_GRAPHICS, hPipe);
        g.hBoundPipeline = hPipe;
    }
    vkCmdBindDescriptorSets(hCmd, VK_PIPELINE_BIND_POINT_GRAPHICS, g.hPipelineLayout, 0, 1, &f->hUniformSet, 1, &ulDynOffset);
    if (s->bStencil) {
        vkCmdSetStencilReference(hCmd, VK_STENCIL_FACE_FRONT_AND_BACK, s->ulStencilRef);
        vkCmdSetStencilCompareMask(hCmd, VK_STENCIL_FACE_FRONT_AND_BACK, s->ulStencilMask);
        vkCmdSetStencilWriteMask(hCmd, VK_STENCIL_FACE_FRONT_AND_BACK, s->ulStencilWriteMask);
    } else {
        vkCmdSetStencilReference(hCmd, VK_STENCIL_FACE_FRONT_AND_BACK, 0);
        vkCmdSetStencilCompareMask(hCmd, VK_STENCIL_FACE_FRONT_AND_BACK, 0xFF);
        vkCmdSetStencilWriteMask(hCmd, VK_STENCIL_FACE_FRONT_AND_BACK, 0);
    }
    vkCmdBindVertexBuffers(hCmd, 0, k.ucNbStreams, a3_hBuffers, a3_ulOffsets);
    vkCmdBindVertexBuffers(hCmd, 2, 1, &a3_hBuffers[2], &a3_ulOffsets[2]);
    if (bFan)
        vkCmdDrawIndexed(hCmd, ulNbIdx, 1, 0, -(int32_t)d->ulFirstVertex, 0);
    else if (p_uwIdx)
        vkCmdDrawIndexed(hCmd, ulNbIdx, 1, 0, -(int32_t)d->ulFirstVertex, 0);
    else
        vkCmdDraw(hCmd, r3v_ulVerticesOfPrim(d->ePrimitive, d->ulPrimitiveCount), 1, 0, 0);
    g.stStats.ullDraws++;
    g.stStats.ullPrimitives += d->ulPrimitiveCount;
}

void R3REN_Clear(uint32_t ulFlags, uint32_t ulColor, float fZ, uint32_t ulStencil, uint32_t ulNbRects,
                 const int32_t *a4_lRects)
{
    VkClearAttachment a2_stAtt[2];
    uint32_t ulNbAtt = 0, tw, th;
    VkClearRect a_stRect[16];
    uint32_t ulNb = 0;
    if (!g.bReady)
        return;
    r3v_vTargetSize(&tw, &th);
    if (ulFlags & 1u) {
        a2_stAtt[ulNbAtt].aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        a2_stAtt[ulNbAtt].colorAttachment = 0;
        r3v_vColor(a2_stAtt[ulNbAtt].clearValue.color.float32, ulColor);
        ulNbAtt++;
    }
    if (ulFlags & 6u) {
        a2_stAtt[ulNbAtt].aspectMask = ((ulFlags & 2u) ? VK_IMAGE_ASPECT_DEPTH_BIT : 0) |
                                       ((ulFlags & 4u) ? VK_IMAGE_ASPECT_STENCIL_BIT : 0);
        a2_stAtt[ulNbAtt].colorAttachment = 0;
        a2_stAtt[ulNbAtt].clearValue.depthStencil.depth = fZ;
        a2_stAtt[ulNbAtt].clearValue.depthStencil.stencil = ulStencil;
        ulNbAtt++;
    }
    for (uint32_t i = 0; i < (ulNbRects ? ulNbRects : 1u) && ulNb < 16; i++) {
        /* aucun rectangle : toute la cible (contrat de r3_render.h)
         * EN: no rectangle: the whole target (contract of r3_render.h) */
        int32_t x0 = 0, y0 = 0, x1 = (int32_t)tw, y1 = (int32_t)th;
        if (ulNbRects) {
            x0 = a4_lRects[4 * i];
            y0 = a4_lRects[4 * i + 1];
            x1 = a4_lRects[4 * i + 2];
            y1 = a4_lRects[4 * i + 3];
        }
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 > (int32_t)tw) x1 = (int32_t)tw;
        if (y1 > (int32_t)th) y1 = (int32_t)th;
        if (x1 <= x0 || y1 <= y0)
            continue;
        a_stRect[ulNb].rect.offset.x = x0;
        a_stRect[ulNb].rect.offset.y = y0;
        a_stRect[ulNb].rect.extent.width = (uint32_t)(x1 - x0);
        a_stRect[ulNb].rect.extent.height = (uint32_t)(y1 - y0);
        a_stRect[ulNb].baseArrayLayer = 0;
        a_stRect[ulNb].layerCount = 1;
        ulNb++;
    }
    /* Passe pas encore ouverte et cible entière : effacement au chargement de la passe (loadOp CLEAR). Sur un GPU
     * à tuiles, la mémoire n'est pas relue ; MoltenVK traduit sinon vkCmdClearAttachments par un dessin plein
     * écran. Même résultat : rien n'a été dessiné dans cette passe.
     * EN: Pass not yet opened and whole target: clear on pass load (loadOp CLEAR). On a tile-based GPU, the memory
     * is
     * not read back; otherwise MoltenVK translates vkCmdClearAttachments into a full-screen draw. Same result:
     * nothing has been drawn in this pass. */
    if (!g.bInPass && !g.bNoLoadClear && ulNbAtt && ulNb == 1 && a_stRect[0].rect.offset.x == 0 &&
        a_stRect[0].rect.offset.y == 0 && a_stRect[0].rect.extent.width == tw && a_stRect[0].rect.extent.height == th) {
        VkClearValue a2_stValue[2];
        int iClear = (ulFlags & 1u) | (ulFlags & 6u);
        memset(a2_stValue, 0, sizeof a2_stValue);
        r3v_vColor(a2_stValue[0].color.float32, ulColor);
        a2_stValue[1].depthStencil.depth = fZ;
        a2_stValue[1].depthStencil.stencil = ulStencil;
        r3v_vBeginPassClear(iClear, a2_stValue);
        g.ullLoadClears++;
        g.stStats.ullClears++;
        return;
    }
    r3v_vBeginPass();
    if (ulNbAtt && ulNb)
        vkCmdClearAttachments(g.a_stFrame[g.iFrame].hCmd, ulNbAtt, a2_stAtt, ulNb, a_stRect);
    g.stStats.ullClears++;
}

/* ---- Chaîne d'échange ---- | EN: ---- Swapchain ---- */
static void r3v_vDestroySwapchain(void)
{
    for (uint32_t i = 0; i < g.ulNbSwapImages; i++)
        if (g.a_hSwapDone[i])
            vkDestroySemaphore(g.hDevice, g.a_hSwapDone[i], NULL);
    memset(g.a_hSwapDone, 0, sizeof g.a_hSwapDone);
    if (g.hSwapchain)
        vkDestroySwapchainKHR(g.hDevice, g.hSwapchain, NULL);
    g.hSwapchain = VK_NULL_HANDLE;
    g.ulNbSwapImages = 0;
}

static int r3v_bCreateSwapchain(void)
{
    VkSurfaceCapabilitiesKHR stCaps;
    VkSurfaceFormatKHR a_stFormats[64];
    uint32_t ulNbFormats = 64, ulNbModes = 16;
    VkPresentModeKHR a_eModes[16], eMode = VK_PRESENT_MODE_FIFO_KHR;
    VkSwapchainCreateInfoKHR stInfo = {VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    VkSwapchainKHR hOld = g.hSwapchain;
    int w = 0, h = 0;
    if (g.hSurface == VK_NULL_HANDLE)
        return 0;
    vkDeviceWaitIdle(g.hDevice);
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(g.hPhys, g.hSurface, &stCaps);
    vkGetPhysicalDeviceSurfaceFormatsKHR(g.hPhys, g.hSurface, &ulNbFormats, a_stFormats);
    vkGetPhysicalDeviceSurfacePresentModesKHR(g.hPhys, g.hSurface, &ulNbModes, a_eModes);
    g.eSwapFormat = ulNbFormats ? a_stFormats[0].format : VK_FORMAT_B8G8R8A8_UNORM;
    for (uint32_t i = 0; i < ulNbFormats; i++)
        if (a_stFormats[i].format == VK_FORMAT_B8G8R8A8_UNORM)
            g.eSwapFormat = VK_FORMAT_B8G8R8A8_UNORM;
    if (getenv("R3_VK_NOVSYNC"))
        for (uint32_t i = 0; i < ulNbModes; i++)
            if (a_eModes[i] == VK_PRESENT_MODE_IMMEDIATE_KHR || a_eModes[i] == VK_PRESENT_MODE_MAILBOX_KHR)
                eMode = a_eModes[i];
    R3HOST_WindowPixelSize(&w, &h);
    if (stCaps.currentExtent.width != UINT32_MAX)
        g.stSwapExtent = stCaps.currentExtent;
    else {
        g.stSwapExtent.width = (uint32_t)(w > 0 ? w : (int)g.ulWidth);
        g.stSwapExtent.height = (uint32_t)(h > 0 ? h : (int)g.ulHeight);
    }
    if (g.stSwapExtent.width == 0 || g.stSwapExtent.height == 0)
        return 0;
    stInfo.surface = g.hSurface;
    stInfo.minImageCount = stCaps.minImageCount + 1;
    if (stCaps.maxImageCount && stInfo.minImageCount > stCaps.maxImageCount)
        stInfo.minImageCount = stCaps.maxImageCount;
    stInfo.imageFormat = g.eSwapFormat;
    stInfo.imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    stInfo.imageExtent = g.stSwapExtent;
    stInfo.imageArrayLayers = 1;
    stInfo.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    stInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    stInfo.preTransform = stCaps.currentTransform;
    stInfo.compositeAlpha = (stCaps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR)
                            ? VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR : (VkCompositeAlphaFlagBitsKHR)stCaps.supportedCompositeAlpha;
    stInfo.presentMode = eMode;
    stInfo.clipped = VK_TRUE;
    stInfo.oldSwapchain = hOld;
    if (vkCreateSwapchainKHR(g.hDevice, &stInfo, NULL, &g.hSwapchain) != VK_SUCCESS) {
        g.hSwapchain = hOld;
        return 0;
    }
    if (hOld) {
        VkSwapchainKHR hNew = g.hSwapchain;
        g.hSwapchain = hOld;
        r3v_vDestroySwapchain();
        g.hSwapchain = hNew;
    }
    g.ulNbSwapImages = 8;
    vkGetSwapchainImagesKHR(g.hDevice, g.hSwapchain, &g.ulNbSwapImages, g.a_hSwapImages);
    for (uint32_t i = 0; i < g.ulNbSwapImages; i++) {
        VkSemaphoreCreateInfo stSem = {VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        vkCreateSemaphore(g.hDevice, &stSem, NULL, &g.a_hSwapDone[i]);
    }
    g.bSwapchainStale = 0;
    return 1;
}

/* ---- Images ---- | EN: ---- Frames ---- */
void R3REN_BeginFrame(void) {}

static void r3v_vStatsTick(void)
{
    double t;
    if (!g.bStatsOn || g.stStats.ullFrames % 300 != 0)
        return;
    t = r3v_dNow();
    if (g.ullImageBytes > g.ullImagePeak)
        g.ullImagePeak = g.ullImageBytes;
    {   /* mémoire : plus haut remplissage des anneaux d'une image depuis le début, images du GPU
         * EN: memory: highest fill of a frame's rings since the start, GPU images */
        VkDeviceSize a4_ulPeak[4] = {0, 0, 0, 0};
        for (int i = 0; i < R3V_C_lFrames; i++) {
            const r3v_tdstFrame *f = &g.a_stFrame[i];
            const r3v_tdstBuffer *a4_p[4] = {&f->stVertex, &f->stIndex, &f->stUniform, &f->stStaging};
            for (int k = 0; k < 4; k++)
                if (a4_p[k]->ulPeak > a4_ulPeak[k])
                    a4_ulPeak[k] = a4_p[k]->ulPeak;
        }
        fprintf(stderr, "[vulkan] mémoire : anneaux au plus haut sommets %llu Ko, index %llu Ko, constantes %llu Ko, "
                "transit %llu Ko ; images %.1f Mo (au plus haut %.1f Mo)\n",
                (unsigned long long)(a4_ulPeak[0] >> 10), (unsigned long long)(a4_ulPeak[1] >> 10),
                (unsigned long long)(a4_ulPeak[2] >> 10), (unsigned long long)(a4_ulPeak[3] >> 10),
                (double)g.ullImageBytes / 1048576.0, (double)g.ullImagePeak / 1048576.0);
    }
    if (g.dLastStatTime > 0.0) {
        double n = (double)(g.stStats.ullFrames - g.ullLastStatFrames);
        fprintf(stderr, "[vulkan] image %llu : %.1f images/s, dorsal %.2f ms/image (dessins %.2f, présentation %.2f), "
                "GPU %.2f ms/image, %.1f passes/image (%.1f effacées au chargement), %llu dessins, %llu pipelines (%.0f ms, au plus %.1f), %llu envois de texture\n",
                (unsigned long long)g.stStats.ullFrames, n / (t - g.dLastStatTime),
                1000.0 * (g.dSubmitTime + g.dPresentTime) / n, 1000.0 * g.dSubmitTime / n, 1000.0 * g.dPresentTime / n,
                g.ullGpuFrames ? 1000.0 * g.dGpuTime / (double)g.ullGpuFrames : 0.0, (double)g.ullPasses / n,
                (double)g.ullLoadClears / n,
                (unsigned long long)g.stStats.ullDraws, (unsigned long long)g.stStats.ullPipelines, g.dPipeTime, g.dPipeMax,
                (unsigned long long)g.stStats.ullTextureUploads);
    }
    g.dSubmitTime = g.dPresentTime = g.dGpuTime = 0.0;
    g.ullGpuFrames = g.ullPasses = g.ullLoadClears = 0;
    g.dLastStatTime = t;
    g.ullLastStatFrames = g.stStats.ullFrames;
}

static void r3v_vPresent(void);

void R3REN_Present(void)
{
    double t0 = g.bStatsOn ? r3v_dNow() : 0.0;
    r3v_vPresent();
    if (g.bStatsOn)
        g.dPresentTime += r3v_dNow() - t0;
    r3v_vStatsTick();
}

static void r3v_vPresent(void)
{
    r3v_tdstFrame *f;
    uint32_t ulImage = 0;
    int bAcquired = 0;
    VkCommandBuffer a2_hCmds[2];
    VkSubmitInfo stSubmit = {VK_STRUCTURE_TYPE_SUBMIT_INFO};
    VkPipelineStageFlags ulWait = VK_PIPELINE_STAGE_TRANSFER_BIT;
    if (!g.bReady)
        return;
    r3v_vBeginRecording();
    r3v_vReleaseTarget();
    g.hTarget = 0;
    f = &g.a_stFrame[g.iFrame];
    if (g.hSurface && g.hSwapchain != VK_NULL_HANDLE) {   /* fenêtre redimensionnée (plein écran ↔ fenêtre)
                                                           * EN: window resized (full screen ↔ window) */
        int w = 0, h = 0;
        R3HOST_WindowPixelSize(&w, &h);
        if (w > 0 && h > 0 && ((uint32_t)w != g.stSwapExtent.width || (uint32_t)h != g.stSwapExtent.height))
            g.bSwapchainStale = 1;
    }
    if (g.hSurface && (g.hSwapchain == VK_NULL_HANDLE || g.bSwapchainStale))
        r3v_bCreateSwapchain();
    if (g.hSwapchain) {
        VkResult eRes = vkAcquireNextImageKHR(g.hDevice, g.hSwapchain, UINT64_MAX, f->hAcquire, VK_NULL_HANDLE, &ulImage);
        if (eRes == VK_SUCCESS || eRes == VK_SUBOPTIMAL_KHR) {
            bAcquired = 1;
            if (eRes == VK_SUBOPTIMAL_KHR)
                g.bSwapchainStale = 1;
        } else
            g.bSwapchainStale = 1;
    }
    if (bAcquired) {
        /* copie du tampon arrière, à l'échelle, proportions gardées (bandes noires)
         * EN: copy of the back buffer, scaled, proportions kept (black bars) */
        VkImage hDst = g.a_hSwapImages[ulImage];
        VkClearColorValue stBlack = {{0, 0, 0, 1}};
        VkImageSubresourceRange stRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        VkImageBlit stBlit;
        float fScale = (float)g.stSwapExtent.width / (float)g.ulWidth;
        int32_t w, h;
        if ((float)g.stSwapExtent.height / (float)g.ulHeight < fScale)
            fScale = (float)g.stSwapExtent.height / (float)g.ulHeight;
        w = (int32_t)((float)g.ulWidth * fScale);
        h = (int32_t)((float)g.ulHeight * fScale);
        r3v_vBarrier(f->hCmd, hDst, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_IMAGE_LAYOUT_UNDEFINED,
                     VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        vkCmdClearColorImage(f->hCmd, hDst, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &stBlack, 1, &stRange);
        r3v_vBarrier(f->hCmd, g.stBackColor.hImage, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1,
                     VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        memset(&stBlit, 0, sizeof stBlit);
        stBlit.srcSubresource.aspectMask = stBlit.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        stBlit.srcSubresource.layerCount = stBlit.dstSubresource.layerCount = 1;
        stBlit.srcOffsets[1].x = (int32_t)g.ulWidth;
        stBlit.srcOffsets[1].y = (int32_t)g.ulHeight;
        stBlit.srcOffsets[1].z = 1;
        stBlit.dstOffsets[0].x = ((int32_t)g.stSwapExtent.width - w) / 2;
        stBlit.dstOffsets[0].y = ((int32_t)g.stSwapExtent.height - h) / 2;
        stBlit.dstOffsets[1].x = stBlit.dstOffsets[0].x + w;
        stBlit.dstOffsets[1].y = stBlit.dstOffsets[0].y + h;
        stBlit.dstOffsets[1].z = 1;
        vkCmdBlitImage(f->hCmd, g.stBackColor.hImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, hDst,
                       VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &stBlit, VK_FILTER_LINEAR);
        r3v_vBarrier(f->hCmd, g.stBackColor.hImage, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                     VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        r3v_vBarrier(f->hCmd, hDst, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                     VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    }
    if (g.hTimeQueries) {
        vkCmdWriteTimestamp(f->hCmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, g.hTimeQueries, (uint32_t)(2 * g.iFrame + 1));
        f->bTimed = 1;
    }
    vkEndCommandBuffer(f->hUploadCmd);
    vkEndCommandBuffer(f->hCmd);
    a2_hCmds[0] = f->hUploadCmd;
    a2_hCmds[1] = f->hCmd;
    stSubmit.commandBufferCount = 2;
    stSubmit.pCommandBuffers = a2_hCmds;
    if (bAcquired) {
        stSubmit.waitSemaphoreCount = 1;
        stSubmit.pWaitSemaphores = &f->hAcquire;
        stSubmit.pWaitDstStageMask = &ulWait;
        stSubmit.signalSemaphoreCount = 1;
        stSubmit.pSignalSemaphores = &g.a_hSwapDone[ulImage];
    }
    R3V_M_CHECK(vkQueueSubmit(g.hQueue, 1, &stSubmit, f->hFence));
    f->bSubmitted = 1;
    if (bAcquired) {
        VkPresentInfoKHR stPresent = {VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
        VkResult eRes;
        stPresent.waitSemaphoreCount = 1;
        stPresent.pWaitSemaphores = &g.a_hSwapDone[ulImage];
        stPresent.swapchainCount = 1;
        stPresent.pSwapchains = &g.hSwapchain;
        stPresent.pImageIndices = &ulImage;
        eRes = vkQueuePresentKHR(g.hQueue, &stPresent);
        if (eRes == VK_ERROR_OUT_OF_DATE_KHR || eRes == VK_SUBOPTIMAL_KHR)
            g.bSwapchainStale = 1;
    }
    g.bRecording = 0;
    g.bInPass = 0;
    g.iFrame = (g.iFrame + 1) % R3V_C_lFrames;
    g.stStats.ullFrames++;
}

void R3REN_CopyBackbuffer(R3REN_Texture hDst)
{
    r3v_tdstTexture *t = r3v_p_stTex(hDst);
    VkCommandBuffer hCmd;
    VkImageCopy stCopy;
    if (!g.bReady || t == NULL || t->ulWidth != g.ulWidth || t->ulHeight != g.ulHeight || hDst == g.hTarget)
        return;
    r3v_vBeginRecording();
    r3v_vEndPass();
    hCmd = g.a_stFrame[g.iFrame].hCmd;
    r3v_vBarrier(hCmd, g.stBackColor.hImage, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                 VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    r3v_vBarrier(hCmd, t->stColor.hImage, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1,
                 t->bAttachmentLayout ? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                 VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    memset(&stCopy, 0, sizeof stCopy);
    stCopy.srcSubresource.aspectMask = stCopy.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    stCopy.srcSubresource.layerCount = stCopy.dstSubresource.layerCount = 1;
    stCopy.extent.width = g.ulWidth;
    stCopy.extent.height = g.ulHeight;
    stCopy.extent.depth = 1;
    vkCmdCopyImage(hCmd, g.stBackColor.hImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, t->stColor.hImage,
                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &stCopy);
    r3v_vBarrier(hCmd, g.stBackColor.hImage, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                 VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    r3v_vBarrier(hCmd, t->stColor.hImage, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                 VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    t->bAttachmentLayout = 0;
}

int R3REN_ReadBackbuffer(void *p_vPixels, uint32_t ulPitch, uint32_t ulWidth, uint32_t ulHeight)
{
    VkBufferImageCopy stCopy;
    VkSubmitInfo stSubmit = {VK_STRUCTURE_TYPE_SUBMIT_INFO};
    if (!g.bReady || ulWidth != g.ulWidth || ulHeight != g.ulHeight || g.bRecording)
        return 0;
    vkDeviceWaitIdle(g.hDevice);
    if (g.stRead.hBuffer == VK_NULL_HANDLE &&
        !r3v_bCreateBuffer(&g.stRead, (VkDeviceSize)g.ulWidth * g.ulHeight * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT))
        return 0;
    vkResetCommandBuffer(g.hReadCmd, 0);
    r3v_vBeginCmd(g.hReadCmd);
    r3v_vBarrier(g.hReadCmd, g.stBackColor.hImage, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                 VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    memset(&stCopy, 0, sizeof stCopy);
    stCopy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    stCopy.imageSubresource.layerCount = 1;
    stCopy.imageExtent.width = g.ulWidth;
    stCopy.imageExtent.height = g.ulHeight;
    stCopy.imageExtent.depth = 1;
    vkCmdCopyImageToBuffer(g.hReadCmd, g.stBackColor.hImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, g.stRead.hBuffer, 1, &stCopy);
    r3v_vBarrier(g.hReadCmd, g.stBackColor.hImage, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                 VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    vkEndCommandBuffer(g.hReadCmd);
    stSubmit.commandBufferCount = 1;
    stSubmit.pCommandBuffers = &g.hReadCmd;
    vkResetFences(g.hDevice, 1, &g.hReadFence);
    R3V_M_CHECK(vkQueueSubmit(g.hQueue, 1, &stSubmit, g.hReadFence));
    vkWaitForFences(g.hDevice, 1, &g.hReadFence, VK_TRUE, UINT64_MAX);
    for (uint32_t y = 0; y < ulHeight; y++) {
        uint8_t *d = (uint8_t *)p_vPixels + (size_t)y * ulPitch;
        memcpy(d, g.stRead.p_ucMapped + (size_t)y * ulWidth * 4, (size_t)ulWidth * 4);
        for (uint32_t x = 0; x < ulWidth; x++)
            d[4 * x + 3] = 255;                /* tampon arrière X8R8G8B8 : opaque | EN: X8R8G8B8 back buffer: opaque */
    }
    return 1;
}

void R3REN_GetStats(R3REN_Stats *p_stStats)
{
    *p_stStats = g.stStats;
    p_stStats->ullImageBytes = g.ullImageBytes;
    p_stStats->ullBufferBytes = g.ullBufferBytes;
}

/* ---- Initialisation ---- | EN: ---- Initialization ---- */
static VKAPI_ATTR VkBool32 VKAPI_CALL r3v_bDebug(VkDebugUtilsMessageSeverityFlagBitsEXT eSev,
                                                 VkDebugUtilsMessageTypeFlagsEXT ulType,
                                                 const VkDebugUtilsMessengerCallbackDataEXT *p_stData, void *p_vUser)
{
    (void)ulType; (void)p_vUser;
    if (g.ulDebugMessages++ < 200)
        fprintf(stderr, "[vulkan:%s] %s\n", (eSev & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) ? "erreur" : "avert.",
                p_stData->pMessage);
    return VK_FALSE;
}

static int r3v_bHasExt(const VkExtensionProperties *a, uint32_t n, const char *szName)
{
    for (uint32_t i = 0; i < n; i++)
        if (strcmp(a[i].extensionName, szName) == 0)
            return 1;
    return 0;
}

static int r3v_bCreateInstance(int bValidation, int *p_bSurface)
{
    VkApplicationInfo stApp = {VK_STRUCTURE_TYPE_APPLICATION_INFO};
    VkInstanceCreateInfo stInfo = {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    const char *a_szExt[32];
    uint32_t ulNbExt = 0, ulNbHost = 0, ulNbAvail = 0;
    const char *const *a_szHost = R3HOST_VulkanInstanceExtensions(&ulNbHost);
    VkExtensionProperties *a_stAvail;
    const char *szLayer = "VK_LAYER_KHRONOS_validation";
    VkResult eRes;
    vkEnumerateInstanceExtensionProperties(NULL, &ulNbAvail, NULL);
    a_stAvail = calloc(ulNbAvail ? ulNbAvail : 1, sizeof *a_stAvail);
    vkEnumerateInstanceExtensionProperties(NULL, &ulNbAvail, a_stAvail);
    *p_bSurface = a_szHost != NULL && ulNbHost > 0;
    for (uint32_t i = 0; *p_bSurface && i < ulNbHost && ulNbExt < 24; i++) {
        if (!r3v_bHasExt(a_stAvail, ulNbAvail, a_szHost[i]))
            *p_bSurface = 0;
        a_szExt[ulNbExt++] = a_szHost[i];
    }
    if (!*p_bSurface)
        ulNbExt = 0;
    if (r3v_bHasExt(a_stAvail, ulNbAvail, VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME)) {
        a_szExt[ulNbExt++] = VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME;
        stInfo.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
    }
    if (bValidation && r3v_bHasExt(a_stAvail, ulNbAvail, VK_EXT_DEBUG_UTILS_EXTENSION_NAME))
        a_szExt[ulNbExt++] = VK_EXT_DEBUG_UTILS_EXTENSION_NAME;
    free(a_stAvail);
    stApp.pApplicationName = "Rayman 3";
    stApp.pEngineName = "r3port";
    stApp.apiVersion = VK_API_VERSION_1_1;
    stInfo.pApplicationInfo = &stApp;
    stInfo.enabledExtensionCount = ulNbExt;
    stInfo.ppEnabledExtensionNames = a_szExt;
    if (bValidation) {
        stInfo.enabledLayerCount = 1;
        stInfo.ppEnabledLayerNames = &szLayer;
    }
    eRes = vkCreateInstance(&stInfo, NULL, &g.hInstance);
    if (eRes != VK_SUCCESS && bValidation) {
        fprintf(stderr, "[vulkan] couches de validation indisponibles (%d) : sans validation\n", (int)eRes);
        stInfo.enabledLayerCount = 0;
        eRes = vkCreateInstance(&stInfo, NULL, &g.hInstance);
    }
    if (eRes != VK_SUCCESS) {
        fprintf(stderr, "[vulkan] vkCreateInstance → %d\n", (int)eRes);
        return 0;
    }
    if (bValidation) {
        PFN_vkCreateDebugUtilsMessengerEXT pfnCreate =
            (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(g.hInstance, "vkCreateDebugUtilsMessengerEXT");
        if (pfnCreate) {
            VkDebugUtilsMessengerCreateInfoEXT stDbg = {VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
            stDbg.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
            stDbg.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                                VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
            stDbg.pfnUserCallback = r3v_bDebug;
            pfnCreate(g.hInstance, &stDbg, NULL, &g.hMessenger);
        }
    }
    return 1;
}

static int r3v_bCreateDevice(void)
{
    VkPhysicalDevice a_hPhys[8];
    uint32_t ulNbPhys = 8;
    float fPrio = 1.0f;
    VkDeviceQueueCreateInfo stQueue = {VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    VkDeviceCreateInfo stInfo = {VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    const char *a_szExt[4];
    uint32_t ulNbExt = 0, ulNbAvail = 0;
    VkExtensionProperties *a_stAvail;
    g.hPhys = VK_NULL_HANDLE;
    vkEnumeratePhysicalDevices(g.hInstance, &ulNbPhys, a_hPhys);
    for (uint32_t i = 0; i < ulNbPhys && g.hPhys == VK_NULL_HANDLE; i++) {
        VkQueueFamilyProperties a_stFam[16];
        uint32_t ulNbFam = 16;
        vkGetPhysicalDeviceQueueFamilyProperties(a_hPhys[i], &ulNbFam, a_stFam);
        for (uint32_t q = 0; q < ulNbFam; q++) {
            VkBool32 bPresent = VK_TRUE;
            if (!(a_stFam[q].queueFlags & VK_QUEUE_GRAPHICS_BIT))
                continue;
            if (g.hSurface)
                vkGetPhysicalDeviceSurfaceSupportKHR(a_hPhys[i], q, g.hSurface, &bPresent);
            if (bPresent) {
                g.hPhys = a_hPhys[i];
                g.ulQueueFamily = q;
                break;
            }
        }
    }
    if (g.hPhys == VK_NULL_HANDLE) {
        fprintf(stderr, "[vulkan] aucun périphérique graphique utilisable\n");
        return 0;
    }
    vkGetPhysicalDeviceProperties(g.hPhys, &g.stProps);
    vkGetPhysicalDeviceMemoryProperties(g.hPhys, &g.stMemProps);
    vkEnumerateDeviceExtensionProperties(g.hPhys, NULL, &ulNbAvail, NULL);
    a_stAvail = calloc(ulNbAvail ? ulNbAvail : 1, sizeof *a_stAvail);
    vkEnumerateDeviceExtensionProperties(g.hPhys, NULL, &ulNbAvail, a_stAvail);
    if (g.hSurface)
        a_szExt[ulNbExt++] = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
    if (r3v_bHasExt(a_stAvail, ulNbAvail, "VK_KHR_portability_subset"))
        a_szExt[ulNbExt++] = "VK_KHR_portability_subset";
    free(a_stAvail);
    stQueue.queueFamilyIndex = g.ulQueueFamily;
    stQueue.queueCount = 1;
    stQueue.pQueuePriorities = &fPrio;
    stInfo.queueCreateInfoCount = 1;
    stInfo.pQueueCreateInfos = &stQueue;
    stInfo.enabledExtensionCount = ulNbExt;
    stInfo.ppEnabledExtensionNames = a_szExt;
    if (vkCreateDevice(g.hPhys, &stInfo, NULL, &g.hDevice) != VK_SUCCESS) {
        fprintf(stderr, "[vulkan] vkCreateDevice impossible\n");
        return 0;
    }
    vkGetDeviceQueue(g.hDevice, g.ulQueueFamily, 0, &g.hQueue);
    fprintf(stderr, "[vulkan] %s (API %u.%u.%u)%s\n", g.stProps.deviceName, VK_API_VERSION_MAJOR(g.stProps.apiVersion),
            VK_API_VERSION_MINOR(g.stProps.apiVersion), VK_API_VERSION_PATCH(g.stProps.apiVersion),
            g.hSurface ? "" : ", hors écran");
    return 1;
}

static int r3v_bCreateRenderPass(void)
{
    VkAttachmentDescription a2_stAtt[2];
    int iClear;
    VkAttachmentReference stColor = {0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkAttachmentReference stDepth = {1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription stSub;
    VkSubpassDependency a2_stDep[2];
    VkRenderPassCreateInfo stInfo = {VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    static const VkFormat a3_eDepth[3] = {VK_FORMAT_D24_UNORM_S8_UINT, VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D16_UNORM_S8_UINT};
    g.eDepthFormat = VK_FORMAT_UNDEFINED;
    for (int i = 0; i < 3 && g.eDepthFormat == VK_FORMAT_UNDEFINED; i++) {
        VkFormatProperties stFP;
        vkGetPhysicalDeviceFormatProperties(g.hPhys, a3_eDepth[i], &stFP);
        if (stFP.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT)
            g.eDepthFormat = a3_eDepth[i];
    }
    if (g.eDepthFormat == VK_FORMAT_UNDEFINED)
        return 0;
    memset(a2_stAtt, 0, sizeof a2_stAtt);
    a2_stAtt[0].format = VK_FORMAT_B8G8R8A8_UNORM;
    a2_stAtt[0].samples = VK_SAMPLE_COUNT_1_BIT;
    a2_stAtt[0].loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    a2_stAtt[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    a2_stAtt[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    a2_stAtt[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    a2_stAtt[0].initialLayout = a2_stAtt[0].finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    a2_stAtt[1] = a2_stAtt[0];
    a2_stAtt[1].format = g.eDepthFormat;
    a2_stAtt[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    a2_stAtt[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_STORE;
    a2_stAtt[1].initialLayout = a2_stAtt[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    memset(&stSub, 0, sizeof stSub);
    stSub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    stSub.colorAttachmentCount = 1;
    stSub.pColorAttachments = &stColor;
    stSub.pDepthStencilAttachment = &stDepth;
    memset(a2_stDep, 0, sizeof a2_stDep);
    a2_stDep[0].srcSubpass = VK_SUBPASS_EXTERNAL;
    a2_stDep[0].dstSubpass = 0;
    a2_stDep[0].srcStageMask = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
    a2_stDep[0].dstStageMask = VK_PIPELINE_STAGE_ALL_GRAPHICS_BIT;
    a2_stDep[0].srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
    a2_stDep[0].dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
    a2_stDep[1].srcSubpass = 0;
    a2_stDep[1].dstSubpass = VK_SUBPASS_EXTERNAL;
    a2_stDep[1].srcStageMask = VK_PIPELINE_STAGE_ALL_GRAPHICS_BIT;
    a2_stDep[1].dstStageMask = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
    a2_stDep[1].srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
    a2_stDep[1].dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
    stInfo.attachmentCount = 2;
    stInfo.pAttachments = a2_stAtt;
    stInfo.subpassCount = 1;
    stInfo.pSubpasses = &stSub;
    stInfo.dependencyCount = 2;
    stInfo.pDependencies = a2_stDep;
    for (iClear = 0; iClear < 8; iClear++) {   /* variantes : seuls les loadOp changent (passes compatibles)
                                                * EN: variants: only the loadOps change (compatible passes) */
        a2_stAtt[0].loadOp = (iClear & 1) ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;
        a2_stAtt[1].loadOp = (iClear & 2) ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;
        a2_stAtt[1].stencilLoadOp = (iClear & 4) ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;
        if (vkCreateRenderPass(g.hDevice, &stInfo, NULL, &g.a8_hPass[iClear]) != VK_SUCCESS)
            return 0;
    }
    g.hRenderPass = g.a8_hPass[0];
    return 1;
}

static int r3v_bCreateLayouts(void)
{
    VkDescriptorSetLayoutBinding stUni = {0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1,
                                          VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, NULL};
    VkDescriptorSetLayoutBinding a4_stTex[4];
    VkDescriptorSetLayoutCreateInfo stInfo = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    VkPipelineLayoutCreateInfo stPL = {VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    VkDescriptorSetLayout a2_hSets[2];
    VkShaderModuleCreateInfo stMod = {VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    stInfo.bindingCount = 1;
    stInfo.pBindings = &stUni;
    if (vkCreateDescriptorSetLayout(g.hDevice, &stInfo, NULL, &g.hUniformLayout) != VK_SUCCESS)
        return 0;
    for (uint32_t i = 0; i < 4; i++) {
        a4_stTex[i].binding = i;
        a4_stTex[i].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        a4_stTex[i].descriptorCount = 1;
        a4_stTex[i].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
        a4_stTex[i].pImmutableSamplers = NULL;
    }
    stInfo.bindingCount = 4;
    stInfo.pBindings = a4_stTex;
    if (vkCreateDescriptorSetLayout(g.hDevice, &stInfo, NULL, &g.hTextureLayout) != VK_SUCCESS)
        return 0;
    a2_hSets[0] = g.hUniformLayout;
    a2_hSets[1] = g.hTextureLayout;
    stPL.setLayoutCount = 2;
    stPL.pSetLayouts = a2_hSets;
    if (vkCreatePipelineLayout(g.hDevice, &stPL, NULL, &g.hPipelineLayout) != VK_SUCCESS)
        return 0;
    stMod.codeSize = sizeof r3v_a_ulVertSpv;
    stMod.pCode = r3v_a_ulVertSpv;
    if (vkCreateShaderModule(g.hDevice, &stMod, NULL, &g.hVert) != VK_SUCCESS)
        return 0;
    stMod.codeSize = sizeof r3v_a_ulFragSpv;
    stMod.pCode = r3v_a_ulFragSpv;
    if (vkCreateShaderModule(g.hDevice, &stMod, NULL, &g.hFrag) != VK_SUCCESS)
        return 0;
    stMod.codeSize = sizeof r3v_a_ulFragNoDiscardSpv;
    stMod.pCode = r3v_a_ulFragNoDiscardSpv;
    return vkCreateShaderModule(g.hDevice, &stMod, NULL, &g.hFragNoDiscard) == VK_SUCCESS;
}

static int r3v_bCreateFrames(void)
{
    VkCommandPoolCreateInfo stPool = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    VkCommandBufferAllocateInfo stAlloc = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    VkDescriptorPoolSize stSize = {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, R3V_C_lMaxUniformSets};
    VkDescriptorPoolCreateInfo stDP = {VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    VkFenceCreateInfo stFence = {VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkSemaphoreCreateInfo stSem = {VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    stPool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    stPool.queueFamilyIndex = g.ulQueueFamily;
    if (vkCreateCommandPool(g.hDevice, &stPool, NULL, &g.hCmdPool) != VK_SUCCESS)
        return 0;
    stDP.maxSets = R3V_C_lMaxUniformSets;
    stDP.poolSizeCount = 1;
    stDP.pPoolSizes = &stSize;
    if (vkCreateDescriptorPool(g.hDevice, &stDP, NULL, &g.hUniformPool) != VK_SUCCESS)
        return 0;
    stAlloc.commandPool = g.hCmdPool;
    stAlloc.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    stAlloc.commandBufferCount = 1;
    if (g.bStatsOn && g.stProps.limits.timestampComputeAndGraphics && g.stProps.limits.timestampPeriod > 0.0f) {
        VkQueryPoolCreateInfo stQuery = {VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
        stQuery.queryType = VK_QUERY_TYPE_TIMESTAMP;
        stQuery.queryCount = 2 * R3V_C_lFrames;
        if (vkCreateQueryPool(g.hDevice, &stQuery, NULL, &g.hTimeQueries) != VK_SUCCESS)
            g.hTimeQueries = VK_NULL_HANDLE;
    }
    for (int i = 0; i < R3V_C_lFrames; i++) {
        r3v_tdstFrame *f = &g.a_stFrame[i];
        VkDescriptorSetAllocateInfo stSet = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        VkDescriptorBufferInfo stBuf;
        VkWriteDescriptorSet stWrite = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        vkAllocateCommandBuffers(g.hDevice, &stAlloc, &f->hCmd);
        vkAllocateCommandBuffers(g.hDevice, &stAlloc, &f->hUploadCmd);
        vkCreateFence(g.hDevice, &stFence, NULL, &f->hFence);
        vkCreateSemaphore(g.hDevice, &stSem, NULL, &f->hAcquire);
        if (!r3v_bCreateBuffer(&f->stVertex, R3V_C_ulVertexRing, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT) ||
            !r3v_bCreateBuffer(&f->stIndex, R3V_C_ulIndexRing, VK_BUFFER_USAGE_INDEX_BUFFER_BIT) ||
            !r3v_bCreateBuffer(&f->stUniform, R3V_C_ulUniformRing, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT) ||
            !r3v_bCreateBuffer(&f->stStaging, R3V_C_ulStagingRing, VK_BUFFER_USAGE_TRANSFER_SRC_BIT))
            return 0;
        f->a_stGarbage = calloc(R3V_C_lMaxGarbage, sizeof *f->a_stGarbage);
        stSet.descriptorPool = g.hUniformPool;
        stSet.descriptorSetCount = 1;
        stSet.pSetLayouts = &g.hUniformLayout;
        if (vkAllocateDescriptorSets(g.hDevice, &stSet, &f->hUniformSet) != VK_SUCCESS)
            return 0;
        stBuf.buffer = f->stUniform.hBuffer;
        stBuf.offset = 0;
        stBuf.range = sizeof(r3v_tdstUniforms);
        stWrite.dstSet = f->hUniformSet;
        stWrite.descriptorCount = 1;
        stWrite.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
        stWrite.pBufferInfo = &stBuf;
        vkUpdateDescriptorSets(g.hDevice, 1, &stWrite, 0, NULL);
    }
    vkAllocateCommandBuffers(g.hDevice, &stAlloc, &g.hReadCmd);
    vkCreateFence(g.hDevice, &stFence, NULL, &g.hReadFence);
    return 1;
}

int R3REN_Init(void *p_vHostWindow, uint32_t ulWidth, uint32_t ulHeight, int bFullScreen)
{
    int bSurface = 0;
    const char *szVal = getenv("R3_VK_VALIDATION");
    (void)bFullScreen;
    if (g.bReady)
        return 1;
    memset(&g, 0, sizeof g);
    g.ulWidth = ulWidth;
    g.ulHeight = ulHeight;
    g.bStatsOn = getenv("R3_RENDER_STATS") != NULL;
    g.bNoLoadClear = getenv("R3_VK_NOLOADCLEAR") != NULL;
    g.bNoSpec = getenv("R3_VK_NOSPEC") != NULL;
    /* MoltenVK : sans tampons d'arguments Metal (nos jeux de descripteurs sont petits : 4 textures, 1 bloc de
     * constantes). Mesuré dans Wood_10 : 47 Mo de mémoire graphique en moins et un rendu un peu plus rapide. Une
     * valeur déjà posée par l'utilisateur est gardée ; Apple seulement (MoltenVK).
     * EN: MoltenVK: without Metal argument buffers (our descriptor sets are small: 4 textures, 1 constant block).
     * Measured in Wood_10: 47 MB less graphics memory and slightly faster rendering. A value already set by the
     * user is kept; Apple only (MoltenVK). */
#if defined(__APPLE__)
    setenv("MVK_CONFIG_USE_METAL_ARGUMENT_BUFFERS", "0", 0);
#endif
    if (!r3v_bCreateInstance(szVal && *szVal && *szVal != '0', &bSurface))
        return 0;
    if (bSurface && p_vHostWindow) {
        uint64_t ullSurface = 0;
        if (R3HOST_VulkanCreateSurface(g.hInstance, &ullSurface))
            g.hSurface = (VkSurfaceKHR)ullSurface;
        else
            fprintf(stderr, "[vulkan] surface de la fenêtre impossible : rendu hors écran\n");
    }
    if (!r3v_bCreateDevice() || !r3v_bCreateRenderPass() || !r3v_bCreateLayouts() || !r3v_bCreateFrames())
        return 0;
    if (!r3v_bCreateImage(&g.stBackColor, ulWidth, ulHeight, 1, VK_FORMAT_B8G8R8A8_UNORM,
                          VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                              VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT) ||
        !r3v_bCreateImage(&g.stBackDepth, ulWidth, ulHeight, 1, g.eDepthFormat,
                          VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, r3v_ulDepthAspect()))
        return 0;
    g.hBackFramebuffer = r3v_hFramebuffer(g.stBackColor.hView, g.stBackDepth.hView, ulWidth, ulHeight);
    if (!r3v_bCreateBuffer(&g.stDefaults, 64, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT))
        return 0;
    memset(g.stDefaults.p_ucMapped, 0, 64);
    memset(g.stDefaults.p_ucMapped + R3V_DEF_DIFFUSE, 0xFF, 4);   /* diffuse blanche, spéculaire noire
                                                                   * EN: white diffuse, black specular */
    g.stViewport.ulWidth = ulWidth;
    g.stViewport.ulHeight = ulHeight;
    g.stViewport.fMaxZ = 1.0f;
    for (int i = 0; i < R3REN_XF_COUNT; i++)
        for (int j = 0; j < 4; j++)
            g.a_16_fXform[i][5 * j] = 1.0f;
    g.bFirstFrame = 1;
    g.bReady = 1;
    {
        uint32_t ulWhite = 0xFFFFFFFFu;
        g.hWhite = R3REN_TextureCreate(1, 1, 1, 0);
        R3REN_TextureUpdate(g.hWhite, 0, 0, 0, 1, 1, &ulWhite, 4);
    }
    if (g.hSurface)
        r3v_bCreateSwapchain();
    return 1;
}

void R3REN_Shutdown(void)
{
    if (!g.bReady)
        return;
    if (g.bStatsOn)
        fprintf(stderr, "[vulkan] fin : %llu images, %llu dessins, %llu primitives, %llu pipelines, %llu envois de texture\n",
                (unsigned long long)g.stStats.ullFrames, (unsigned long long)g.stStats.ullDraws,
                (unsigned long long)g.stStats.ullPrimitives, (unsigned long long)g.stStats.ullPipelines,
                (unsigned long long)g.stStats.ullTextureUploads);
    vkDeviceWaitIdle(g.hDevice);
    for (int i = 0; i < R3V_C_lFrames; i++) {
        r3v_tdstFrame *f = &g.a_stFrame[i];
        r3v_vFreeGarbage(f);
        free(f->a_stGarbage);
        r3v_vDestroyBuffer(&f->stVertex);
        r3v_vDestroyBuffer(&f->stIndex);
        r3v_vDestroyBuffer(&f->stUniform);
        r3v_vDestroyBuffer(&f->stStaging);
        for (int p = 0; p < f->iNbPools; p++)
            vkDestroyDescriptorPool(g.hDevice, f->a_hPools[p], NULL);
        vkDestroyFence(g.hDevice, f->hFence, NULL);
        if (i == 0 && g.hTimeQueries)
            vkDestroyQueryPool(g.hDevice, g.hTimeQueries, NULL);
        vkDestroySemaphore(g.hDevice, f->hAcquire, NULL);
    }
    for (uint32_t i = 0; i < g.ulNbTex; i++)
        if (g.a_stTex[i].bAlive) {
            if (g.a_stTex[i].hFramebuffer)
                vkDestroyFramebuffer(g.hDevice, g.a_stTex[i].hFramebuffer, NULL);
            r3v_vDestroyImage(&g.a_stTex[i].stColor);
            r3v_vDestroyImage(&g.a_stTex[i].stDepth);
        }
    free(g.a_stTex);
    for (int i = 0; i < R3V_C_lPipelineSlots; i++)
        if (g.a_stPipe[i].bUsed && g.a_stPipe[i].hPipeline)
            vkDestroyPipeline(g.hDevice, g.a_stPipe[i].hPipeline, NULL);
    for (int i = 0; i < R3V_C_lSamplerSlots; i++)
        if (g.a_stSampler[i].hSampler)
            vkDestroySampler(g.hDevice, g.a_stSampler[i].hSampler, NULL);
    r3v_vDestroyBuffer(&g.stDefaults);
    r3v_vDestroyBuffer(&g.stRead);
    vkDestroyFence(g.hDevice, g.hReadFence, NULL);
    vkDestroyFramebuffer(g.hDevice, g.hBackFramebuffer, NULL);
    r3v_vDestroyImage(&g.stBackColor);
    r3v_vDestroyImage(&g.stBackDepth);
    r3v_vDestroySwapchain();
    vkDestroyCommandPool(g.hDevice, g.hCmdPool, NULL);
    vkDestroyDescriptorPool(g.hDevice, g.hUniformPool, NULL);
    vkDestroyShaderModule(g.hDevice, g.hVert, NULL);
    vkDestroyShaderModule(g.hDevice, g.hFrag, NULL);
    vkDestroyShaderModule(g.hDevice, g.hFragNoDiscard, NULL);
    vkDestroyPipelineLayout(g.hDevice, g.hPipelineLayout, NULL);
    vkDestroyDescriptorSetLayout(g.hDevice, g.hUniformLayout, NULL);
    vkDestroyDescriptorSetLayout(g.hDevice, g.hTextureLayout, NULL);
    for (int i = 0; i < 8; i++)
        vkDestroyRenderPass(g.hDevice, g.a8_hPass[i], NULL);
    vkDestroyDevice(g.hDevice, NULL);
    if (g.hSurface)
        vkDestroySurfaceKHR(g.hInstance, g.hSurface, NULL);
    if (g.hMessenger) {
        PFN_vkDestroyDebugUtilsMessengerEXT pfnDestroy =
            (PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(g.hInstance, "vkDestroyDebugUtilsMessengerEXT");
        if (pfnDestroy)
            pfnDestroy(g.hInstance, g.hMessenger, NULL);
    }
    vkDestroyInstance(g.hInstance, NULL);
    memset(&g, 0, sizeof g);
}
