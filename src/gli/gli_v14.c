/*
 * gli_v14.c — vague 14 (lot derniers) : création de l'affichage Direct3D (IndirectX) et du périphérique, réglages
 * initiaux des états de rendu, mode d'affichage pris dans les préférences du portage Mac, copie de l'image affichée
 * (vignette des sauvegardes).
 * Services du portage : src/platform/r3_port.h (section « lot derniers, vague 14 »). Globales : src/gli/globals.tsv.
 *
 * EN: gli_v14.c — wave 14 (derniers batch): creation of the Direct3D display (IndirectX) and device, initial
 * settings of the render states, display mode taken from the Mac port preferences, copy of the displayed image
 * (save thumbnail).
 * Port services: src/platform/r3_port.h (section "lot derniers, vague 14"). Globals: src/gli/globals.tsv.
 */
#include "gli.h"
#include "gli_dx8.h"
#include "../main/cstring_v11.h"
#include "../platform/r3_port.h"

extern IDirect3D8 *GLI_DX8_g_p_stD3D;
extern IDirect3DDevice8 *GLI_DX8_g_p_stDevice;
extern IDirect3DSurface8 *GLI_DX8_g_p_stBackBuffer;
extern ubiS32 GLI_DX8_g_bFullScreen;
extern ubiS32 GLI_DX8_g_lBitsPerPixel;
extern ubiS32 GLI_DX8_g_lScreenWidth;
extern ubiS32 GLI_DX8_g_lScreenHeight;
extern void *GLI_DX8_g_hWnd;

void GAM_fn_vPushAllocMode(ubiS32 eMode);
void GAM_fn_vPopAllocMode(void);
void *GLI_DX8_fn_hGetDriverCaps(void);
void GLI_DX8_InitSpriteEngine(void);
ubiU32 fn_uiReturnBppFromD3DFORMAT(ubiS32 eFormat);

void GLI_fnv_SetModeByString(char *p_szMode);
ACP_tdxBool GLI_DRV_bGetBackBufferInStretched24BppFormat(ubiU32 ulWidth, ubiU32 ulHeight, ubiU8 *p_ucBuffer);
ubiS32 GLI_fn_hInitialize3DEnvironment(void *hWnd, ubiS32 bFullScreen, ubiS32 lWidth, ubiS32 lHeight, ubiS32 lBPP);
void GLI_DRV_xInitDriver(void *hWnd, ubiS32 bFullScreen, ubiS32 lWidth, ubiS32 lHeight, ubiS32 lBPP);

/* D3DMATERIAL8 (même disposition que dans src/gli/gli_v11.c)
 * EN: D3DMATERIAL8 (same layout as in src/gli/gli_v11.c) */
typedef struct GLI_tdstD3DMaterial_ {
    GEO_tdstColor stDiffuse;                 /* +0x00 */
    GEO_tdstColor stAmbient;                 /* +0x10 */
    GEO_tdstColor stSpecular;                /* +0x20 */
    GEO_tdstColor stEmissive;                /* +0x30 */
    MTH_tdxReal xPower;                      /* +0x40 */
} GLI_tdstD3DMaterial;
extern GLI_tdstD3DMaterial GLI_DX8_g_stMaterial;

/* D3DDISPLAYMODE */
typedef struct DX8_tdstDisplayMode {
    ubiU32 ulWidth;
    ubiU32 ulHeight;
    ubiU32 ulRefreshRate;
    ubiU32 eFormat;
} DX8_tdstDisplayMode;

/* D3DPRESENT_PARAMETERS (52 octets) | EN: D3DPRESENT_PARAMETERS (52 bytes) */
typedef struct DX8_tdstPresentParameters {
    ubiU32 ulBackBufferWidth;                /* +0x00 */
    ubiU32 ulBackBufferHeight;               /* +0x04 */
    ubiU32 eBackBufferFormat;                /* +0x08 */
    ubiU32 ulBackBufferCount;                /* +0x0c */
    ubiU32 eMultiSampleType;                 /* +0x10 */
    ubiU32 eSwapEffect;                      /* +0x14 */
    void *hDeviceWindow;                     /* +0x18 */
    ubiS32 bWindowed;                        /* +0x1c */
    ubiS32 bEnableAutoDepthStencil;          /* +0x20 */
    ubiU32 eAutoDepthStencilFormat;          /* +0x24 */
    ubiU32 ulFlags;                          /* +0x28 */
    ubiU32 ulFullScreenRefreshRateInHz;      /* +0x2c */
    ubiU32 ulFullScreenPresentationInterval; /* +0x30 */
} DX8_tdstPresentParameters;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(DX8_tdstPresentParameters) == 52, "D3DPRESENT_PARAMETERS");
#endif

/* Constantes de d3d8.h / d3d8types.h propres à ce fichier
 * EN: Constants of d3d8.h / d3d8types.h specific to this file */
#define D3D_SDK_VERSION 220
#define D3DADAPTER_DEFAULT 0
#define D3DFMT_D32 71
#define D3DFMT_D24S8 75
#define D3DFMT_D16 80
#define D3DUSAGE_DEPTHSTENCIL 0x00000002u
#define D3DRTYPE_SURFACE 1
#define D3DSWAPEFFECT_FLIP 2
#define D3DSWAPEFFECT_COPY_VSYNC 4
#define D3DPRESENTFLAG_LOCKABLE_BACKBUFFER 0x00000001u
#define D3DPRESENT_INTERVAL_DEFAULT 0
#define D3DPRESENT_INTERVAL_ONE 1
#define D3DCREATE_MULTITHREADED 0x00000004u
#define D3DCREATE_SOFTWARE_VERTEXPROCESSING 0x00000020u
#define D3DCREATE_HARDWARE_VERTEXPROCESSING 0x00000040u
#define D3DBACKBUFFER_TYPE_MONO 0
#define D3DX_DEFAULT 0xFFFFFFFFu
#define D3DLOCK_READONLY 0x00000010u
#define D3DRS_CLIPPING 136
#define D3DRS_FOGVERTEXMODE 140
#define D3DFOG_LINEAR 3
#define D3DCMP_GREATEREQUAL 7
#define D3DTOP_MODULATE 4

#define GLI_C_lAlphaTestRef 192                  /* seuil du test alpha posé à l'initialisation
                                                  * EN: alpha test threshold set at initialization */
#define GLI_C_lLowBitsPerPixel 16
#define GLI_C_ulInitErrorDialog 20               /* n° de la boîte d'erreur « Direct3D impossible » du portage
                                                  * EN: number of the port's "Direct3D unavailable" error box */
#define SPI_SETSCREENSAVERRUNNING 97             /* écran de veille désactivé pendant le jeu
                                                  * EN: screen saver disabled during the game */
#define GLI_C_xTexCoordIndexNone (-1.0f)         /* xTexCoordIndex des étages : inconnu (force le premier envoi)
                                                  * EN: xTexCoordIndex of the stages: unknown (forces the first send) */

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature (même code que GLI_fn_ulFloatToU32, gli_v11.c).
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation (same code as GLI_fn_ulFloatToU32,
 * gli_v11.c). */
static ubiU32 GLI_fn_ulFloatToU32V14(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* 0xffff0 — mode d'affichage pris dans les préférences du portage (plein écran, puis largeur, hauteur et
 * profondeur des options vidéo), recopié dans le mode voulu et dans le mode courant. Le texte n'est pas lu.
 * EN: display mode taken from the port preferences (full screen, then width, height and
 * depth of the video options), copied into the wanted mode and the current mode. The text is not read. */
void GLI_fnv_SetModeByString(char *p_szMode)
{
    R3_CMacGame *p_stGame;
    R3_tdstVideoOptions stOptions;
    ubiU8 bFullScreen;

    (void)p_szMode;
    bFullScreen = R3_CMacGame_GetFullScreen(R3_GetMacGame());
    GLI_g_stDisplayModeConfig.bWantedFullScreen = bFullScreen;
    GLI_g_stDisplayModeConfig.bFullScreen = bFullScreen;
    p_stGame = R3_GetMacGame();
    p_stGame->p_stVTable->p_fnLoadDisplayOptions(p_stGame, &stOptions);
    GLI_g_stDisplayModeConfig.lWantedWidth = (ubiS32)stOptions.ulWidth;
    GLI_g_stDisplayModeConfig.lWidth = (ubiS32)stOptions.ulWidth;
    GLI_g_stDisplayModeConfig.lWantedHeight = (ubiS32)stOptions.ulHeight;
    GLI_g_stDisplayModeConfig.lHeight = (ubiS32)stOptions.ulHeight;
    GLI_g_stDisplayModeConfig.lWantedBPP = (ubiS32)stOptions.ulBitDepth;
    GLI_g_stDisplayModeConfig.lBPP = (ubiS32)stOptions.ulBitDepth;
}

/* 0xff480 — copie l'image affichée (tampon d'image du périphérique) dans p_ucBuffer, ulWidth × ulHeight pixels de
 * 3 octets (R, V, B), réduite par D3DX dans une surface ARGB de cette taille. L'image est centrée verticalement
 * entre deux bandes de hauteur totale H − H × (hauteur / largeur de l'affichage) (sic : H et non la largeur
 * demandée ; identique pour une vignette carrée) ; la colonne de droite n'est pas couverte (droite = W − 1, bord
 * exclu). Le tampon d'image obtenu par GetBackBuffer n'est jamais rendu (Release). Faux si p_ucBuffer est nul ou si
 * une surface manque.
 *
 * EN: copy the displayed image (device frame buffer) into p_ucBuffer, ulWidth × ulHeight pixels of
 * 3 bytes (R, G, B), reduced by D3DX into an ARGB surface of this size. The image is centered vertically
 * between two bands of total height H − H × (display height / width) (sic: H and not the requested
 * width; identical for a square thumbnail); the right column is not covered (right = W − 1, edge
 * excluded). The frame buffer obtained by GetBackBuffer is never returned (Release). False if p_ucBuffer is null
 * or if a surface is missing. */
ACP_tdxBool GLI_DRV_bGetBackBufferInStretched24BppFormat(ubiU32 ulWidth, ubiU32 ulHeight, ubiU8 *p_ucBuffer)
{
    IDirect3DSurface8 *p_stSurface;
    IDirect3DSurface8 *p_stBackBuffer;
    DX8_tdstLockedRect stLocked;
    R3_RECT stDstRect;
    MTH_tdxReal xRatio, xHeight;
    ubiU32 ulBand, ulNbPixels, i;
    const ubiU8 *p_ucSrc;
    ubiU8 *p_ucDst;

    if (p_ucBuffer == NULL)
        return 0;
    if (IDirect3DDevice8_CreateImageSurface(GLI_DX8_g_p_stDevice, ulWidth, ulHeight, D3DFMT_A8R8G8B8, &p_stSurface)
        < 0)
        return 0;
    if (IDirect3DDevice8_GetBackBuffer(GLI_DX8_g_p_stDevice, 0, D3DBACKBUFFER_TYPE_MONO, &p_stBackBuffer) < 0) {
        IDirect3DSurface8_Release(p_stSurface);
        return 0;
    }
    xRatio = (MTH_tdxReal)GLI_DX8_g_lScreenHeight / (MTH_tdxReal)GLI_DX8_g_lScreenWidth;
    xHeight = (MTH_tdxReal)ulHeight;
    /* fnmsubs : H − H × rapport, un seul arrondi | EN: fnmsubs: H − H × ratio, a single rounding */
    ulBand = GLI_fn_ulFloatToU32V14(-R3_FMS(xHeight, xRatio, (MTH_tdxReal)ulHeight));
    stDstRect.lLeft = 0;
    stDstRect.lTop = (ubiS32)(ulBand >> 1);
    stDstRect.lRight = (ubiS32)ulWidth - 1;
    stDstRect.lBottom = (ubiS32)((ulBand >> 1) + (ulHeight - ulBand));
    D3DXLoadSurfaceFromSurface(p_stSurface, NULL, &stDstRect, p_stBackBuffer, NULL, NULL, D3DX_DEFAULT, 0);
    if (IDirect3DSurface8_LockRect(p_stSurface, &stLocked, NULL, D3DLOCK_READONLY) == D3D_OK) {
        /* pixels A, R, V, B (ordre des octets en mémoire) : l'alpha est sauté ; le pas des lignes n'est pas lu
         * EN: A, R, G, B pixels (byte order in memory): the alpha is skipped; the line pitch is not read */
        ulNbPixels = ulWidth * ulHeight;
        p_ucSrc = (const ubiU8 *)stLocked.p_vBits;
        p_ucDst = p_ucBuffer;
        for (i = 0; i < ulNbPixels; i++) {
            p_ucDst[0] = p_ucSrc[1];
            p_ucDst[1] = p_ucSrc[2];
            p_ucDst[2] = p_ucSrc[3];
            p_ucSrc += 4;
            p_ucDst += 3;
        }
        IDirect3DSurface8_UnlockRect(p_stSurface);
    }
    IDirect3DSurface8_Release(p_stSurface);
    return 1;
}

/* Format du tampon de profondeur : D24S8 (avec stencil), sinon D32, sinon D16 sans vérification
 * EN: Depth buffer format: D24S8 (with stencil), otherwise D32, otherwise D16 without checking */
static ubiU32 GLI_fn_ulChooseDepthFormat(ubiU32 eAdapterFormat)
{
    if (IDirect3D8_CheckDeviceFormat(GLI_DX8_g_p_stD3D, (ubiU32)GLI_g_stDisplayModeConfig.lAdapter, D3DDEVTYPE_HAL,
                                     eAdapterFormat, D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE, D3DFMT_D24S8)
        == D3D_OK) {
        GLI_g_bStencilAvailable = 1;
        return D3DFMT_D24S8;
    }
    if (IDirect3D8_CheckDeviceFormat(GLI_DX8_g_p_stD3D, (ubiU32)GLI_g_stDisplayModeConfig.lAdapter, D3DDEVTYPE_HAL,
                                     eAdapterFormat, D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE, D3DFMT_D32)
        == D3D_OK) {
        GLI_g_bStencilAvailable = 0;
        return D3DFMT_D32;
    }
    GLI_g_bStencilAvailable = 0;
    IDirect3D8_CheckDeviceFormat(GLI_DX8_g_p_stD3D, (ubiU32)GLI_g_stDisplayModeConfig.lAdapter, D3DDEVTYPE_HAL,
                                 eAdapterFormat, D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE, D3DFMT_D16);
    return D3DFMT_D16;
}

/* 0x1013a0 — crée l'objet Direct3D et le périphérique pour la fenêtre hWnd, puis pose les états de rendu initiaux
 * (et leur copie GLI_DX8_g_stRenderStates / GLI_DX8_g_stTextureStages), le matériau blanc, le tampon d'image et la
 * fréquence de l'affichage. Plein écran : taille et profondeur demandées ; en fenêtre : le mode voulu des
 * préférences (globales de l'affichage), et pour le périphérique les paramètres, ceux qui sont nuls remplacés par le
 * mode voulu (la profondeur est ensuite celle de l'écran). Rend 0 si réussi, 1 si Direct3D, le mode de l'écran ou le périphérique manque. Un échec de GetBackBuffer rend 0
 * sans lire la fréquence ni les capacités (sic : sans doute 1 voulu).
 *
 * EN: create the Direct3D object and the device for window hWnd, then set the initial render states
 * (and their copy GLI_DX8_g_stRenderStates / GLI_DX8_g_stTextureStages), the white material, the frame buffer and
 * the display frequency. Full screen: requested size and depth; windowed: the wanted mode from the
 * preferences (display globals), and for the device the parameters, those that are zero replaced by the
 * wanted mode (the depth is then that of the screen). Returns 0 on success, 1 if Direct3D, the screen mode or
 * the device is missing. A GetBackBuffer failure returns 0 without reading the frequency or the capabilities
 * (sic: 1 probably intended). */
ubiS32 GLI_fn_hInitialize3DEnvironment(void *hWnd, ubiS32 bFullScreen, ubiS32 lWidth, ubiS32 lHeight, ubiS32 lBPP)
{
    DX8_tdstDisplayMode stAdapterMode;
    DX8_tdstDisplayMode stDeviceMode;
    DX8_tdstPresentParameters stParams;
    ubiU32 eAdapterFormat;
    ubiS32 i;

    memset(&GLI_DX8_g_stRenderStates, 0, sizeof(GLI_DX8_g_stRenderStates));
    memset(&GLI_DX8_g_stTextureStages, 0, sizeof(GLI_DX8_g_stTextureStages));
    GLI_DX8_g_bFullScreen = bFullScreen;
    for (i = GLI_C_lDX8NbStages - 1; i >= 0; i--)
        GLI_DX8_g_stTextureStages.a_stStages[i].xTexCoordIndex = GLI_C_xTexCoordIndexNone;
    if (bFullScreen != 0) {
        GLI_DX8_g_lScreenWidth = lWidth;
        GLI_DX8_g_lScreenHeight = lHeight;
        GLI_DX8_g_lBitsPerPixel = lBPP;
    } else {
        GLI_DX8_g_lScreenWidth = GLI_g_stDisplayModeConfig.lWantedWidth;
        GLI_DX8_g_lScreenHeight = GLI_g_stDisplayModeConfig.lWantedHeight;
        GLI_DX8_g_lBitsPerPixel = GLI_g_stDisplayModeConfig.lWantedBPP;
        if (lWidth == 0)
            lWidth = GLI_g_stDisplayModeConfig.lWantedWidth;
        if (lHeight == 0)
            lHeight = GLI_DX8_g_lScreenHeight;
        if (lBPP == 0)
            lBPP = GLI_DX8_g_lBitsPerPixel;
    }
    GLI_DX8_g_p_stD3D = (IDirect3D8 *)Direct3DCreate8(D3D_SDK_VERSION);
    if (GLI_DX8_g_p_stD3D == NULL)
        return 1;
    if (GLI_DX8_g_p_stD3D->lpVtbl->GetAdapterDisplayMode(GLI_DX8_g_p_stD3D, D3DADAPTER_DEFAULT, &stAdapterMode) < 0)
        return 1;
    memset(&stParams, 0, sizeof(stParams));
    stParams.bWindowed = GLI_DX8_g_bFullScreen == 0;
    if (GLI_DX8_g_bFullScreen != 0) {
        stParams.eSwapEffect = D3DSWAPEFFECT_FLIP;
        if (lBPP == GLI_C_lLowBitsPerPixel) {
            stParams.eBackBufferFormat = D3DFMT_R5G6B5;
            eAdapterFormat = D3DFMT_R5G6B5;
        } else {
            stParams.eBackBufferFormat = D3DFMT_A8R8G8B8;
            eAdapterFormat = D3DFMT_X8R8G8B8;
        }
    } else {
        stParams.eSwapEffect = D3DSWAPEFFECT_COPY_VSYNC;
        stParams.eBackBufferFormat = stAdapterMode.eFormat;
        eAdapterFormat = stAdapterMode.eFormat;
        GLI_DX8_g_lBitsPerPixel = (ubiS32)fn_uiReturnBppFromD3DFORMAT((ubiS32)stAdapterMode.eFormat);
        lBPP = GLI_DX8_g_lBitsPerPixel;
    }
    stParams.ulBackBufferWidth = (ubiU32)lWidth;
    stParams.ulBackBufferHeight = (ubiU32)lHeight;
    stParams.ulBackBufferCount = 1;
    stParams.bEnableAutoDepthStencil = 1;
    stParams.ulFullScreenRefreshRateInHz = 0;
    stParams.ulFullScreenPresentationInterval =
        GLI_DX8_g_bFullScreen != 0 ? D3DPRESENT_INTERVAL_ONE : D3DPRESENT_INTERVAL_DEFAULT;
    if (lBPP > GLI_C_lLowBitsPerPixel) {
        stParams.eAutoDepthStencilFormat = GLI_fn_ulChooseDepthFormat(eAdapterFormat);
    } else {
        GLI_g_bStencilAvailable = 0;
        stParams.eAutoDepthStencilFormat = D3DFMT_D16;
        IDirect3D8_CheckDeviceFormat(GLI_DX8_g_p_stD3D, (ubiU32)GLI_g_stDisplayModeConfig.lAdapter, D3DDEVTYPE_HAL,
                                     eAdapterFormat, D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE, D3DFMT_D16);
    }
    stParams.ulFlags = D3DPRESENTFLAG_LOCKABLE_BACKBUFFER;
    /* transformation des sommets par la carte si voulue (et possible), sinon par le logiciel
     * EN: vertex transformation by the card if wanted (and possible), otherwise by software */
    if (GLI_g_stDisplayModeConfig.bTnLWanted != 0) {
        if (GLI_DX8_g_p_stD3D->lpVtbl->CreateDevice(GLI_DX8_g_p_stD3D, (ubiU32)GLI_g_stDisplayModeConfig.lAdapter,
                                                    D3DDEVTYPE_HAL, hWnd,
                                                    D3DCREATE_HARDWARE_VERTEXPROCESSING | D3DCREATE_MULTITHREADED,
                                                    &stParams, &GLI_DX8_g_p_stDevice)
                < 0
            && GLI_DX8_g_p_stD3D->lpVtbl->CreateDevice(GLI_DX8_g_p_stD3D, (ubiU32)GLI_g_stDisplayModeConfig.lAdapter,
                                                       D3DDEVTYPE_HAL, hWnd,
                                                       D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_MULTITHREADED,
                                                       &stParams, &GLI_DX8_g_p_stDevice)
                   < 0)
            return 1;
    } else if (GLI_DX8_g_p_stD3D->lpVtbl->CreateDevice(GLI_DX8_g_p_stD3D, (ubiU32)GLI_g_stDisplayModeConfig.lAdapter,
                                                       D3DDEVTYPE_HAL, hWnd,
                                                       D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_MULTITHREADED,
                                                       &stParams, &GLI_DX8_g_p_stDevice)
               < 0) {
        return 1;
    }
    R3_CMacGame_PositionGameWindow();
    R3_MacDoze_ShowWindow(hWnd, 5 /* SW_SHOW */);
    SelectWindow(R3_MacDoze_GetWindowRef(hWnd));

    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_NORMALIZENORMALS, 0);
    GLI_DX8_g_stRenderStates.ulNormalizeNormals = 0;
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ZENABLE, 1);
    GLI_DX8_g_stRenderStates.ulZEnable = 1;
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
    GLI_DX8_g_stRenderStates.ulZFunc = D3DCMP_LESSEQUAL;
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_DITHERENABLE, 1);
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_SPECULARENABLE, 0);
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_CULLMODE, D3DCULL_NONE);
    IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
    IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
    IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 1, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
    IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
    /* filtrage trilinéaire voulu : réductions interpolées, sinon la plus proche
     * EN: trilinear filtering wanted: interpolated reductions, otherwise the nearest */
    if (GLI_g_stDisplayModeConfig.bTriLinearWanted == 0)
        IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 0, D3DTSS_MIPFILTER, D3DTEXF_POINT);
    else
        IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ALPHATESTENABLE, 0);
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ALPHAREF, GLI_C_lAlphaTestRef);
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_CLIPPING, 1);
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_LIGHTING, 0);

    /* matériau blanc : diffuse et ambiante 1, émission noire opaque, spéculaire inchangée, puissance 0
     * EN: white material: diffuse and ambient 1, opaque black emission, specular unchanged, power 0 */
    GLI_DX8_g_stMaterial.stDiffuse.xR = 1.0f;
    GLI_DX8_g_stMaterial.stDiffuse.xG = 1.0f;
    GLI_DX8_g_stMaterial.stDiffuse.xB = 1.0f;
    GLI_DX8_g_stMaterial.stDiffuse.xA = 1.0f;
    GLI_DX8_g_stMaterial.stAmbient.xR = 1.0f;
    GLI_DX8_g_stMaterial.stAmbient.xG = 1.0f;
    GLI_DX8_g_stMaterial.stAmbient.xB = 1.0f;
    GLI_DX8_g_stMaterial.stAmbient.xA = 1.0f;
    GLI_DX8_g_stMaterial.stEmissive.xR = 0.0f;
    GLI_DX8_g_stMaterial.stEmissive.xG = 0.0f;
    GLI_DX8_g_stMaterial.stEmissive.xB = 0.0f;
    GLI_DX8_g_stMaterial.stEmissive.xA = 1.0f;
    GLI_DX8_g_stMaterial.xPower = 0.0f;
    IDirect3DDevice8_SetMaterial(GLI_DX8_g_p_stDevice, &GLI_DX8_g_stMaterial);
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_FOGVERTEXMODE, D3DFOG_LINEAR);

    if (GLI_DX8_g_p_stBackBuffer == NULL
        && IDirect3DDevice8_GetBackBuffer(GLI_DX8_g_p_stDevice, 0, D3DBACKBUFFER_TYPE_MONO, &GLI_DX8_g_p_stBackBuffer)
               != D3D_OK)
        return 0;   /* sic */
    GLI_DX8_g_p_stDevice->lpVtbl->GetDisplayMode(GLI_DX8_g_p_stDevice, &stDeviceMode);
    GLI_DX8_g_stDriverInfo.xRefreshRate = (MTH_tdxReal)stDeviceMode.ulRefreshRate;
    GLI_DX8_fn_hGetDriverCaps();
    return 0;
}

/* 0x100f90 — initialisation du pilote d'affichage : alloue (une fois) et vide les trois listes de tri en Z, crée
 * l'affichage (en cas d'échec : boîte d'erreur du portage, puis fin du programme), donne le focus à la fenêtre,
 * désactive l'écran de veille, prépare les sprites, pose la fenêtre d'affichage lWidth × lHeight (profondeur 0 à 1)
 * et ouvre la première scène.
 * EN: display driver initialization: allocate (once) and empty the three Z sort lists, create
 * the display (on failure: port error box, then end of the program), give the window focus,
 * disable the screen saver, prepare the sprites, set the display window lWidth × lHeight (depth 0 to 1)
 * and open the first scene. */
void GLI_DRV_xInitDriver(void *hWnd, ubiS32 bFullScreen, ubiS32 lWidth, ubiS32 lHeight, ubiS32 lBPP)
{
    DX8_tdstViewport stViewport;
    ubiU32 ulScreenSaverParam;

    GAM_fn_vPushAllocMode(0);
    if (GLI_BIG_GLOBALS->p_stZList == NULL)
        GLI_BIG_GLOBALS->p_stZList = (GLI_tdstZListe *)HMU_fn_p_vMalloc(sizeof(GLI_tdstZListe), 1);
    if (GLI_BIG_GLOBALS->p_stZList2 == NULL)
        GLI_BIG_GLOBALS->p_stZList2 = (GLI_tdstZListe *)HMU_fn_p_vMalloc(sizeof(GLI_tdstZListe), 1);
    memset(GLI_BIG_GLOBALS->p_stZList2, 0, sizeof(GLI_tdstZListe));
    if (GLI_BIG_GLOBALS->p_stZList3 == NULL)
        GLI_BIG_GLOBALS->p_stZList3 = (GLI_tdstZListe *)HMU_fn_p_vMalloc(sizeof(GLI_tdstZListe), 1);
    memset(GLI_BIG_GLOBALS->p_stZList3, 0, sizeof(GLI_tdstZListe));
    GAM_fn_vPopAllocMode();
    memset(GLI_BIG_GLOBALS->p_stZList, 0, sizeof(GLI_tdstZListe));
    GLI_xClearViewingList();
    GLI_DX8_g_hWnd = hWnd;
    if (GLI_fn_hInitialize3DEnvironment(hWnd, bFullScreen, lWidth, lHeight, lBPP) != 0) {
        R3_CMacGame *p_stGame = R3_GetMacGame();
        R3_CString stText1, stText2;

        MAIN_fn_vConstructCString(&stText1, "");
        MAIN_fn_vConstructCString(&stText2, "");
        R3_CMacGame_DoErrorDialog(p_stGame, GLI_C_ulInitErrorDialog, &stText1, &stText2);
        MAIN_fn_vDestroyCString(&stText2);
        MAIN_fn_vDestroyCString(&stText1);
        ExitToShell();
    }
    SetFocus(GLI_DX8_g_hWnd);
    ulScreenSaverParam = 0;
    SystemParametersInfoA(SPI_SETSCREENSAVERRUNNING, 1, &ulScreenSaverParam, 0);
    GLI_DX8_InitSpriteEngine();
    stViewport.ulX = 0;
    stViewport.ulY = 0;
    stViewport.ulWidth = (ubiU32)lWidth;
    stViewport.ulHeight = (ubiU32)lHeight;
    stViewport.fMinZ = 0.0f;
    stViewport.fMaxZ = 1.0f;
    IDirect3DDevice8_SetViewport(GLI_DX8_g_p_stDevice, &stViewport);
    IDirect3DDevice8_BeginScene(GLI_DX8_g_p_stDevice);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiS32 GLI_DX8_g_bFullScreen = 1;   /* données+0x10128 */
void *GLI_DX8_g_hWnd;   /* données+0x18b284 */
ubiS32 GLI_DX8_g_lBitsPerPixel;   /* données+0x18b288 */
ubiS32 GLI_DX8_g_lScreenHeight;   /* données+0x18b28c */
ubiS32 GLI_DX8_g_lScreenWidth;   /* données+0x18b290 */
#endif /* R3_NATIVE */
