/*
 * port/render/gxm/r3_render_gxm.c — dorsal de rendu PS Vita (libgxm) de port/render/r3_render.h.
 *
 * Mémoire du GPU : un bassin en mémoire vidéo (CDRAM) pour les textures, les cibles et leurs profondeurs ; un bassin
 * en mémoire principale non cachée pour les anneaux de sommets et d'index (un segment par image en vol, trois images)
 * et les textures qui ne tiennent plus en mémoire vidéo. Chaque bassin est découpé par une liste de trous (premier qui
 * convient, fusion des voisins) ; une libération attend que le GPU ait fini les images qui ont pu s'en servir.
 * Affichage : trois tampons de 960 × 544 (A8B8G8R8), file d'affichage de libgxm, attente de la synchro verticale.
 * Scènes : une par cible ; changer de cible ferme la scène. La profondeur est chargée et rangée à chaque scène
 * (force load/store) : une cible reprise dans la même image, ou une scène coupée quand un anneau déborde, la retrouve.
 * Nuanceurs : écrits selon l'état et compilés sur la console (r3_gxm_shaders.c) ; programmes « patchés » par le
 * shader patcher selon la disposition des sommets (sommets) et la fusion (points), gardés dans des tables.
 * Effacements : quadrilatères dessinés avec un nuanceur d'effacement (libgxm n'a pas de commande d'effacement).
 *
 * Variables : R3_GXM_NOMIPS=1 (textures sans niveaux réduits), R3_GXM_CULL_SWAP=1 (sens des faces inversé),
 * R3_GXM_NOVSYNC=1, R3_RENDER_STATS=1 (bilan toutes les 300 images).
 *
 * EN: port/render/gxm/r3_render_gxm.c — PS Vita render backend (libgxm) of port/render/r3_render.h.
 *
 * GPU memory: a pool in video memory (CDRAM) for textures, targets and their depths; a pool in uncached main
 * memory for the vertex and index rings (one segment per frame in flight, three frames) and the textures that no
 * longer fit in video memory. Each pool is carved up through a list of holes (first fit, merging of neighbors);
 * a free waits until the GPU has finished the frames that may have used it.
 * Display: three 960 × 544 buffers (A8B8G8R8), libgxm display queue, wait for vertical sync.
 * Scenes: one per target; changing target closes the scene. Depth is loaded and stored at each scene (force
 * load/store): a target resumed in the same frame, or a scene cut when a ring overflows, finds it again.
 * Shaders: written according to the state and compiled on the console (r3_gxm_shaders.c); programs "patched" by
 * the shader patcher according to the vertex layout (vertices) and blending (pixels), kept in tables.
 * Clears: quadrilaterals drawn with a clear shader (libgxm has no clear command).
 *
 * Variables: R3_GXM_NOMIPS=1 (textures without mipmaps), R3_GXM_CULL_SWAP=1 (face winding reversed),
 * R3_GXM_NOVSYNC=1, R3_RENDER_STATS=1 (summary every 300 frames).
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <psp2/display.h>
#include <psp2/gxm.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/processmgr.h>

#include "../r3_render.h"
#include "../../r3_prof.h"
#include "../../sys/r3_sys.h"
#include "r3_gxm.h"

#define R3G_C_lDisplayW 960
#define R3G_C_lDisplayH 544
#define R3G_C_lDisplayStride 960
#define R3G_C_lBuffers 3                       /* tampons d'affichage, et images en vol
                                                * EN: display buffers, and frames in flight */
#define R3G_C_ulVertexSeg (6u << 20)           /* anneau de sommets : un segment par image en vol
                                                * EN: vertex ring: one segment per frame in flight */
#define R3G_C_ulIndexSeg (1u << 20)
#define R3G_C_ulCdramPool (64u << 20)
#define R3G_C_ulMainPool (16u << 20)
#define R3G_C_lMaxSeqIndex 64000               /* index 16 bits : valeurs inférieures à 64000
                                                * EN: 16-bit indices: values below 64000 */
#define R3G_ALIGN(x, a) (((x) + ((a) - 1)) & ~((a) - 1))

/* ---- Bassins de mémoire du GPU ---- | EN: ---- GPU memory pools ---- */
typedef struct r3g_tdstHole { uint32_t ulOff, ulSize; } r3g_tdstHole;
typedef struct r3g_tdstPool {
    SceUID uid;
    uint8_t *p_ucBase;
    uint32_t ulSize, ulUsed, ulPeak;
    r3g_tdstHole *a_stHole;
    uint32_t ulNbHoles, ulCapHoles;
} r3g_tdstPool;
enum { R3G_POOL_CDRAM, R3G_POOL_MAIN, R3G_NB_POOLS };

/* Bloc d'un bassin | EN: Block of a pool */
typedef struct r3g_tdstBlock { int8_t iPool; uint32_t ulOff, ulSize; } r3g_tdstBlock;

static void *r3g_p_vMemBlock(SceKernelMemBlockType eType, uint32_t ulSize, int iGpuAttr, SceUID *p_uid)
{
    void *p = NULL;
    ulSize = eType == SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW ? R3G_ALIGN(ulSize, 256u << 10) : R3G_ALIGN(ulSize, 4u << 10);
    *p_uid = sceKernelAllocMemBlock("r3gpu", eType, ulSize, NULL);
    if (*p_uid < 0) {
        fprintf(stderr, "[gxm] bloc de %u Ko (type 0x%08x) refusé : 0x%08x\n", (unsigned)(ulSize >> 10), (unsigned)eType,
                (unsigned)*p_uid);
        return NULL;
    }
    sceKernelGetMemBlockBase(*p_uid, &p);
    if (iGpuAttr && sceGxmMapMemory(p, ulSize, (SceGxmMemoryAttribFlags)iGpuAttr) < 0) {
        sceKernelFreeMemBlock(*p_uid);
        *p_uid = -1;
        return NULL;
    }
    return p;
}

static int r3g_bPoolInit(r3g_tdstPool *p, SceKernelMemBlockType eType, uint32_t ulSize)
{
    memset(p, 0, sizeof *p);
    p->p_ucBase = r3g_p_vMemBlock(eType, ulSize, SCE_GXM_MEMORY_ATTRIB_RW, &p->uid);
    if (p->p_ucBase == NULL)
        return 0;
    p->ulSize = ulSize;
    p->ulCapHoles = 64;
    p->a_stHole = malloc(p->ulCapHoles * sizeof *p->a_stHole);
    p->a_stHole[0].ulOff = 0;
    p->a_stHole[0].ulSize = ulSize;
    p->ulNbHoles = 1;
    return 1;
}

static uint32_t r3g_ulPoolAlloc(r3g_tdstPool *p, uint32_t ulSize, uint32_t ulAlign)
{
    for (uint32_t i = 0; i < p->ulNbHoles; i++) {
        r3g_tdstHole *h = &p->a_stHole[i];
        uint32_t ulStart = R3G_ALIGN(h->ulOff, ulAlign), ulPad = ulStart - h->ulOff;
        if (h->ulSize < ulPad + ulSize)
            continue;
        if (ulPad == 0) {                      /* le trou raccourcit par le début
                                                * EN: the hole shrinks from the start */
            h->ulOff += ulSize;
            h->ulSize -= ulSize;
            if (h->ulSize == 0) {
                memmove(h, h + 1, (p->ulNbHoles - i - 1) * sizeof *h);
                p->ulNbHoles--;
            }
        } else {                               /* le trou se coupe en deux : avant l'alignement, après le bloc
                                                * EN: the hole splits in two: before the alignment, after the block */
            uint32_t ulAfter = h->ulSize - ulPad - ulSize;
            h->ulSize = ulPad;
            if (ulAfter) {
                if (p->ulNbHoles == p->ulCapHoles) {
                    p->ulCapHoles *= 2;
                    p->a_stHole = realloc(p->a_stHole, p->ulCapHoles * sizeof *p->a_stHole);
                    h = &p->a_stHole[i];
                }
                memmove(h + 2, h + 1, (p->ulNbHoles - i - 1) * sizeof *h);
                h[1].ulOff = ulStart + ulSize;
                h[1].ulSize = ulAfter;
                p->ulNbHoles++;
            }
        }
        p->ulUsed += ulSize;
        if (p->ulUsed > p->ulPeak)
            p->ulPeak = p->ulUsed;
        return ulStart;
    }
    return UINT32_MAX;
}

static void r3g_vPoolFree(r3g_tdstPool *p, uint32_t ulOff, uint32_t ulSize)
{
    uint32_t i = 0;
    while (i < p->ulNbHoles && p->a_stHole[i].ulOff < ulOff)
        i++;
    p->ulUsed -= ulSize;
    /* fusion avec le trou d'avant et celui d'après | EN: merge with the hole before and the one after */
    if (i > 0 && p->a_stHole[i - 1].ulOff + p->a_stHole[i - 1].ulSize == ulOff) {
        p->a_stHole[i - 1].ulSize += ulSize;
        if (i < p->ulNbHoles && ulOff + ulSize == p->a_stHole[i].ulOff) {
            p->a_stHole[i - 1].ulSize += p->a_stHole[i].ulSize;
            memmove(&p->a_stHole[i], &p->a_stHole[i + 1], (p->ulNbHoles - i - 1) * sizeof *p->a_stHole);
            p->ulNbHoles--;
        }
        return;
    }
    if (i < p->ulNbHoles && ulOff + ulSize == p->a_stHole[i].ulOff) {
        p->a_stHole[i].ulOff = ulOff;
        p->a_stHole[i].ulSize += ulSize;
        return;
    }
    if (p->ulNbHoles == p->ulCapHoles) {
        p->ulCapHoles *= 2;
        p->a_stHole = realloc(p->a_stHole, p->ulCapHoles * sizeof *p->a_stHole);
    }
    memmove(&p->a_stHole[i + 1], &p->a_stHole[i], (p->ulNbHoles - i) * sizeof *p->a_stHole);
    p->a_stHole[i].ulOff = ulOff;
    p->a_stHole[i].ulSize = ulSize;
    p->ulNbHoles++;
}

/* ---- Tables (clé d'octets → valeur) ---- | EN: ---- Tables (byte key → value) ---- */
typedef struct r3g_tdstSlot { uint64_t ullHash; void *p_vKey; uint32_t ulLen; void *p_vVal; } r3g_tdstSlot;
typedef struct r3g_tdstMap { r3g_tdstSlot *a_stSlot; uint32_t ulCap, ulCount; } r3g_tdstMap;

/* Hachage par mots de 32 bits (une multiplication 32 bits par mot : le processeur de la Vita est 32 bits ; l'ancien
 * FNV-1a 64 bits octet par octet coûtait des microsecondes par dessin pour les quatre clés)
 * EN: Hashing by 32-bit words (one 32-bit multiply per word: the Vita CPU is 32-bit; the old byte-by-byte 64-bit
 * FNV-1a cost microseconds per draw for the four keys) */
static uint64_t r3g_ullHashBytes(const void *p, uint32_t n)
{
    uint32_t h1 = 0x811c9dc5u, h2 = 0x9e3779b9u, w;
    uint32_t i = 0;
    for (; i + 4 <= n; i += 4) {
        memcpy(&w, (const uint8_t *)p + i, 4);
        h1 = (h1 ^ w) * 0x01000193u;
        h2 = (h2 + w) * 0x85ebca6bu;
        h2 ^= h2 >> 13;
    }
    for (; i < n; i++) {
        h1 = (h1 ^ ((const uint8_t *)p)[i]) * 0x01000193u;
        h2 = (h2 + ((const uint8_t *)p)[i]) * 0x85ebca6bu;
    }
    return ((uint64_t)h2 << 32 | h1) | 1;
}

/* Dernière clé cherchée dans une table, et sa valeur : des dessins consécutifs partagent souvent leur état
 * EN: Last key looked up in a table, and its value: consecutive draws often share their state */
typedef struct r3g_tdstMemo { uint8_t a64_ucKey[64]; uint32_t ulLen; void *p_vVal; const void *p_vMap; } r3g_tdstMemo;
static r3g_tdstMemo r3g_a4_stMemo[4];

static void *r3g_p_vMapGet(const r3g_tdstMap *m, const void *p_vKey, uint32_t ulLen)
{
    uint64_t h;
    r3g_tdstMemo *o = NULL;
    for (int k = 0; k < 4; k++)
        if (r3g_a4_stMemo[k].p_vMap == m) {
            o = &r3g_a4_stMemo[k];
            break;
        }
    if (o != NULL && o->ulLen == ulLen && o->p_vVal != NULL && memcmp(o->a64_ucKey, p_vKey, ulLen) == 0)
        return o->p_vVal;
    h = r3g_ullHashBytes(p_vKey, ulLen);
    if (m->ulCap == 0)
        return NULL;
    for (uint32_t i = (uint32_t)h & (m->ulCap - 1);; i = (i + 1) & (m->ulCap - 1)) {
        const r3g_tdstSlot *s = &m->a_stSlot[i];
        if (s->ullHash == 0)
            return NULL;
        if (s->ullHash == h && s->ulLen == ulLen && memcmp(s->p_vKey, p_vKey, ulLen) == 0) {
            if (ulLen <= 64) {                 /* retenue pour l'appel suivant | EN: remembered for the next call */
                if (o == NULL)
                    for (int k = 0; k < 4 && o == NULL; k++)
                        if (r3g_a4_stMemo[k].p_vMap == NULL)
                            o = &r3g_a4_stMemo[k];
                if (o != NULL) {
                    o->p_vMap = m;
                    o->ulLen = ulLen;
                    memcpy(o->a64_ucKey, p_vKey, ulLen);
                    o->p_vVal = s->p_vVal;
                }
            }
            return s->p_vVal;
        }
    }
}

static void r3g_vMapPut(r3g_tdstMap *m, const void *p_vKey, uint32_t ulLen, void *p_vVal)
{
    if (2 * (m->ulCount + 1) > m->ulCap) {
        r3g_tdstMap n = {calloc(m->ulCap ? 2 * m->ulCap : 64, sizeof(r3g_tdstSlot)), m->ulCap ? 2 * m->ulCap : 64, 0};
        for (uint32_t i = 0; i < m->ulCap; i++)
            if (m->a_stSlot[i].ullHash) {
                uint32_t j = (uint32_t)m->a_stSlot[i].ullHash & (n.ulCap - 1);
                while (n.a_stSlot[j].ullHash)
                    j = (j + 1) & (n.ulCap - 1);
                n.a_stSlot[j] = m->a_stSlot[i];
                n.ulCount++;
            }
        free(m->a_stSlot);
        *m = n;
    }
    {
        uint64_t h = r3g_ullHashBytes(p_vKey, ulLen);
        uint32_t i = (uint32_t)h & (m->ulCap - 1);
        while (m->a_stSlot[i].ullHash)
            i = (i + 1) & (m->ulCap - 1);
        m->a_stSlot[i].ullHash = h;
        m->a_stSlot[i].p_vKey = malloc(ulLen);
        memcpy(m->a_stSlot[i].p_vKey, p_vKey, ulLen);
        m->a_stSlot[i].ulLen = ulLen;
        m->a_stSlot[i].p_vVal = p_vVal;
        m->ulCount++;
    }
}

/* ---- Nuanceurs ---- | EN: ---- Shaders ---- */
typedef struct r3g_tdstVs {
    SceGxmShaderPatcherId id;
    const SceGxmProgram *p_stProgram;
    const SceGxmProgramParameter *a8_pAttr[8];
    const SceGxmProgramParameter *pWVP, *pWV, *pNrm, *pPix, *pVp, *pMat, *pFog, *pL, *a4_pTM[4];
} r3g_tdstVs;
typedef struct r3g_tdstFs {
    SceGxmShaderPatcherId id;
    const SceGxmProgram *p_stProgram;
    const SceGxmProgramParameter *pTF, *pFogC, *pFogP, *pClip;
} r3g_tdstFs;
typedef struct r3g_tdstVpKey {
    const r3g_tdstVs *p_stVs;
    R3REN_Attrib a_stAttrib[R3REN_ATTR_COUNT];
    uint16_t a2_uwStride[2];
    uint8_t ucNbStreams, a3_ucPad[3];
} r3g_tdstVpKey;
typedef struct r3g_tdstFpKey {
    const r3g_tdstFs *p_stFs;
    const SceGxmProgram *p_stVsProgram;
    SceGxmBlendInfo stBlend;
    uint8_t ucPad;
} r3g_tdstFpKey;

/* ---- Textures ---- */
typedef struct r3g_tdstRenderTarget { uint32_t w, h; SceGxmRenderTarget *p_stRt; } r3g_tdstRenderTarget;
typedef struct r3g_tdstTexture {
    uint8_t bUsed, eFormat, bTarget, ucLevels, bExternal;   /* bExternal : NV12 sur la mémoire du décodeur
                                                             * EN: bExternal: NV12 on the decoder's memory */
    uint8_t bSharedDepth;                    /* cible : profondeur du tampon arrière (R3REN_TEX_SHAREDEPTH)
                                              * EN: target: back buffer depth (R3REN_TEX_SHAREDEPTH) */
    uint32_t ulWidth, ulHeight, ulBpp;
    r3g_tdstBlock stData;
    uint8_t *p_ucData;
    uint32_t a16_ulLevelOff[16], a16_ulStride[16];
    SceGxmTexture stTex;
    /* cible | EN: target */
    SceGxmColorSurface stColor;
    SceGxmDepthStencilSurface stDepth;
    r3g_tdstBlock stDepthData;
    SceGxmRenderTarget *p_stRt;
} r3g_tdstTexture;

typedef struct r3g_tdstGarbage { uint64_t ullFrame; r3g_tdstBlock stBlock; } r3g_tdstGarbage;
typedef struct r3g_tdstDisplayData { void *p_vAddr; } r3g_tdstDisplayData;

/* État appliqué au contexte (évite les commandes redondantes)
 * EN: State applied to the context (avoids redundant commands) */
typedef struct r3g_tdstApplied {
    uint32_t a4_ulViewport[4];
    float fMinZ, fMaxZ, fXScale;
    uint8_t eDepthFunc, bDepthWrite, eCull, ePolygon;
    uint8_t eStencilFunc, eStencilFail, eStencilZFail, eStencilPass;
    uint8_t ucStencilMask, ucStencilWrite, ucStencilRef, bValid;
} r3g_tdstApplied;

static struct {
    int bReady, bVsync, bNoMips, bCullSwap, bStatsOn;
    uint32_t ulWidth, ulHeight;                /* tampon arrière (au plus 960 × 544)
                                                * EN: back buffer (at most 960 × 544) */
    SceGxmContext *p_stContext;
    SceGxmShaderPatcher *p_stPatcher;
    SceGxmRenderTarget *p_stMainRt;
    /* affichage | EN: display */
    SceUID a3_uidDisplay[R3G_C_lBuffers];
    void *a3_p_vDisplay[R3G_C_lBuffers];
    SceGxmColorSurface a3_stDisplaySurface[R3G_C_lBuffers];
    SceGxmSyncObject *a3_p_stSync[R3G_C_lBuffers];
    uint32_t ulBack, ulFront;
    SceGxmDepthStencilSurface stDepth;
    r3g_tdstBlock stDepthData;
    /* bassins et anneaux | EN: pools and rings */
    r3g_tdstPool a_stPool[R3G_NB_POOLS];
    r3g_tdstBlock stVertexRing, stIndexRing, stSeqIndex;
    uint32_t ulVertexUsed, ulIndexUsed, ulVertexPeak, ulIndexPeak;
    volatile unsigned int *p_ulNotify;
    uint64_t ullFrame;
    r3g_tdstGarbage *a_stGarbage;
    uint32_t ulNbGarbage, ulCapGarbage;
    /* cibles | EN: targets */
    r3g_tdstRenderTarget a8_stRt[8];
    uint32_t ulNbRt;
    R3REN_Texture hTarget;
    int bInScene;
    /* textures */
    r3g_tdstTexture *a_stTex;
    uint32_t ulNbTex, ulCapTex;
    R3REN_Texture hWhite;
    /* nuanceurs | EN: shaders */
    r3g_tdstMap stVsMap, stFsMap, stVpMap, stFpMap;
    r3g_tdstVs *p_stClearVs;
    r3g_tdstFs *p_stClearFs;
    SceGxmVertexProgram *p_stClearVp;
    SceGxmFragmentProgram *a2_p_stClearFp[2];
    const SceGxmVertexProgram *p_stBoundVp;
    const SceGxmFragmentProgram *p_stBoundFp;
    /* état du jeu | EN: game state */
    R3REN_State stState;
    float a_16_fXform[R3REN_XF_COUNT][16];
    R3REN_Viewport stViewport;
    R3REN_Light a_stLight[R3REN_C_lMaxLights];
    int a_bLightOn[R3REN_C_lMaxLights];
    R3REN_Material stMaterial;
    r3g_tdstApplied stApplied;
    /* statistiques | EN: statistics */
    R3REN_Stats stStats;
    uint64_t ullTexBytes;
    uint32_t ulScenes, ulOverflows, ulGxmErrors;
    uint64_t ullCopiedBytes, ullCachedBytes;   /* sommets et index : recopiés dans les anneaux, lus dans le cache
                                                * EN: vertices and indices: copied into the rings, read from the
                                                * cache */
    double dLastStatTime;
    uint64_t ullLastStatFrames;
} g;

static void r3g_vEndScene(const SceGxmNotification *p_stNotify);

/* ---- Blocs : allocation et libération différée ---- | EN: ---- Blocks: allocation and deferred freeing ---- */
static int r3g_bAlloc(r3g_tdstBlock *b, uint32_t ulSize, uint32_t ulAlign, int bPreferCdram)
{
    for (int i = bPreferCdram ? 0 : 1; i < R3G_NB_POOLS; i++) {
        uint32_t o = r3g_ulPoolAlloc(&g.a_stPool[i], ulSize, ulAlign);
        if (o != UINT32_MAX) {
            b->iPool = (int8_t)i;
            b->ulOff = o;
            b->ulSize = ulSize;
            return 1;
        }
    }
    b->iPool = -1;
    return 0;
}

static uint8_t *r3g_p_ucBlock(const r3g_tdstBlock *b) { return g.a_stPool[b->iPool].p_ucBase + b->ulOff; }

/* Appels de libgxm en échec : comptés, les 32 premiers au journal (code, image)
 * EN: Failing libgxm calls: counted, the first 32 logged (code, frame) */
static int r3g_lCheck(int lErr, const char *szWhat)
{
    static uint32_t ulLogged;
    if (lErr < 0) {
        g.ulGxmErrors++;
        if (ulLogged < 32) {
            ulLogged++;
            fprintf(stderr, "[gxm] %s : échec 0x%08x (image %llu)\n", szWhat, (unsigned)lErr, (unsigned long long)g.ullFrame);
        }
    }
    return lErr;
}

/* Libéré quand le GPU a fini l'image en cours | EN: Freed when the GPU has finished the current frame */
static void r3g_vFreeLater(r3g_tdstBlock *b)
{
    if (b->iPool < 0)
        return;
    if (g.ulNbGarbage == g.ulCapGarbage) {
        g.ulCapGarbage = g.ulCapGarbage ? 2 * g.ulCapGarbage : 64;
        g.a_stGarbage = realloc(g.a_stGarbage, g.ulCapGarbage * sizeof *g.a_stGarbage);
    }
    g.a_stGarbage[g.ulNbGarbage].ullFrame = g.ullFrame;
    g.a_stGarbage[g.ulNbGarbage].stBlock = *b;
    g.ulNbGarbage++;
    b->iPool = -1;
}

/* Images terminées par le GPU : toutes celles d'avant ullDone
 * EN: Frames completed by the GPU: all those before ullDone */
static void r3g_vCollect(uint64_t ullDone)
{
    uint32_t j = 0;
    for (uint32_t i = 0; i < g.ulNbGarbage; i++) {
        r3g_tdstGarbage *p = &g.a_stGarbage[i];
        if (p->ullFrame < ullDone)
            r3g_vPoolFree(&g.a_stPool[p->stBlock.iPool], p->stBlock.ulOff, p->stBlock.ulSize);
        else
            g.a_stGarbage[j++] = *p;
    }
    g.ulNbGarbage = j;
}

/* ---- Cache des tampons du jeu ----
 * Les tampons de sommets et d'index du jeu ne changent pas d'une image à l'autre pour la plupart (Wood_10 : 93 % des
 * octets de sommets d'une image viennent d'un tampon de version déjà vue). Chaque tampon (identité de R3REN_Draw)
 * garde une copie en mémoire du GPU, de la partie déjà lue par les dessins ; elle est élargie si un dessin lit
 * au-delà, refaite si la version change (verrou en écriture du jeu), et rendue (après les images en vol) quand la
 * place manque, en commençant par les copies les moins récemment servies. Recopier tout dans les anneaux à chaque
 * image coûtait ~2,8 Mo d'écriture en mémoire non cachée par image.
 *
 * EN: ---- Game buffer cache ----
 * The game's vertex and index buffers mostly do not change from one frame to the next (Wood_10: 93% of a frame's
 * vertex bytes come from a buffer of an already seen version). Each buffer (identity from R3REN_Draw) keeps a
 * copy in GPU memory of the part already read by draws; it is widened if a draw reads beyond, redone if the
 * version changes (write lock by the game), and released (after the frames in flight) when room runs out,
 * starting with the least recently used copies. Copying everything into the rings at each frame cost ~2.8 MB of
 * writes to uncached memory per frame. */
#define R3G_C_ulCacheSlots 8192u                 /* puissance de 2 | EN: power of 2 */
#define R3G_C_ulCacheMaxBuffer (4u << 20)        /* au-delà : anneau | EN: beyond: ring */
typedef struct r3g_tdstCached {
    uint32_t ulId, ulVersion;
    const uint8_t *p_ucLo, *p_ucHi;              /* octets du jeu copiés | EN: game bytes copied */
    r3g_tdstBlock stBlk;
    uint64_t ullLastUse;
    uint64_t ullVersionFrame;                    /* image du dernier changement de version
                                                  * EN: frame of the last version change */
    uint8_t bDynamic;                            /* réécrit d'image en image : laissé aux anneaux
                                                  * EN: rewritten frame after frame: left to the rings */
} r3g_tdstCached;
static r3g_tdstCached *r3g_a_stCache;
static uint32_t r3g_ulCacheUsed;

static void r3g_vCacheDrop(r3g_tdstCached *c)
{
    if (c->stBlk.iPool >= 0)
        r3g_vFreeLater(&c->stBlk);
    c->p_ucLo = c->p_ucHi = NULL;
}

/* Rend de la place : copies non servies depuis 2 images, les plus anciennes d'abord (au plus la moitié)
 * EN: Makes room: copies not used for 2 frames, oldest first (at most half) */
static int r3g_bCacheEvict(void)
{
    uint32_t n = 0;
    for (uint64_t ullAge = 600; ullAge >= 2 && n == 0; ullAge /= 4)
        for (uint32_t i = 0; i < R3G_C_ulCacheSlots; i++) {
            r3g_tdstCached *c = &r3g_a_stCache[i];
            if (c->stBlk.iPool >= 0 && c->p_ucLo != NULL && c->ullLastUse + ullAge < g.ullFrame) {
                r3g_vCacheDrop(c);
                n++;
            }
        }
    return n > 0;
}

/* Adresse dans le GPU des octets [p_ucLo, p_ucHi) du tampon ulId (version ulVersion) ; NULL : à recopier dans un
 * anneau (tampon trop grand, plus de place)
 * EN: GPU address of the bytes [p_ucLo, p_ucHi) of buffer ulId (version ulVersion); NULL: to be copied into a ring
 * (buffer too large, no more room) */
static const uint8_t *r3g_p_ucCached(uint32_t ulId, uint32_t ulVersion, const uint8_t *p_ucLo, const uint8_t *p_ucHi)
{
    r3g_tdstCached *c = NULL;
    const uint8_t *p_ucNewLo, *p_ucNewHi;
    r3g_tdstBlock stNew;
    uint32_t i;
    if (ulId == 0 || p_ucHi <= p_ucLo)
        return NULL;
    if (r3g_a_stCache == NULL) {
        r3g_a_stCache = calloc(R3G_C_ulCacheSlots, sizeof *r3g_a_stCache);
        if (r3g_a_stCache == NULL)
            return NULL;
        for (i = 0; i < R3G_C_ulCacheSlots; i++)
            r3g_a_stCache[i].stBlk.iPool = -1;
    }
    for (i = (ulId * 2654435761u) & (R3G_C_ulCacheSlots - 1);; i = (i + 1) & (R3G_C_ulCacheSlots - 1)) {
        c = &r3g_a_stCache[i];
        if (c->ulId == ulId || c->ulId == 0)
            break;
    }
    if (c->ulId == 0) {
        if (4 * (r3g_ulCacheUsed + 1) > 3 * R3G_C_ulCacheSlots) {   /* table pleine : tout est rendu
                                                                     * EN: table full: everything is released */
            for (i = 0; i < R3G_C_ulCacheSlots; i++) {
                r3g_vCacheDrop(&r3g_a_stCache[i]);
                memset(&r3g_a_stCache[i], 0, sizeof r3g_a_stCache[i]);
                r3g_a_stCache[i].stBlk.iPool = -1;
            }
            r3g_ulCacheUsed = 0;
            return NULL;
        }
        c->ulId = ulId;
        c->stBlk.iPool = -1;
        r3g_ulCacheUsed++;
    }
    c->ullLastUse = g.ullFrame;
    /* tampon réécrit d'image en image (version changée moins de 4 images après la précédente) : chaque dessin en
     * copie sa seule partie dans un anneau ; une copie élargie à chaque morceau dessiné coûtait le carré du nombre
     * de morceaux. Redevient candidat après 120 images sans changement.
     * EN: buffer rewritten frame after frame (version changed less than 4 frames after the previous one): each draw
     * copies only its own part into a ring; a copy widened at each drawn chunk cost the square of the number of
     * chunks. Becomes a candidate again after 120 frames without change. */
    if (c->ulVersion != ulVersion || c->p_ucLo == NULL) {
        if (c->p_ucLo != NULL || c->bDynamic) {
            if (g.ullFrame - c->ullVersionFrame < 4)
                c->bDynamic = 1;
            if (c->ulVersion != ulVersion)
                c->ullVersionFrame = g.ullFrame;
        }
        if (c->bDynamic) {
            r3g_vCacheDrop(c);
            c->ulVersion = ulVersion;
        }
    } else if (c->bDynamic && g.ullFrame - c->ullVersionFrame > 120)
        c->bDynamic = 0;
    if (c->bDynamic) {
        if (g.ullFrame - c->ullVersionFrame > 120)
            c->bDynamic = 0;
        else
            return NULL;
    }
    if (c->p_ucLo != NULL && c->ulVersion == ulVersion && p_ucLo >= c->p_ucLo && p_ucHi <= c->p_ucHi) {
        g.ullCachedBytes += (uint64_t)(p_ucHi - p_ucLo);
        return r3g_p_ucBlock(&c->stBlk) + (p_ucLo - c->p_ucLo);
    }
    p_ucNewLo = p_ucLo;
    p_ucNewHi = p_ucHi;
    if (c->p_ucLo != NULL && c->ulVersion == ulVersion) {   /* même version : la copie est élargie
                                                             * EN: same version: the copy is widened */
        if (c->p_ucLo < p_ucNewLo)
            p_ucNewLo = c->p_ucLo;
        if (c->p_ucHi > p_ucNewHi)
            p_ucNewHi = c->p_ucHi;
    }
    if ((uint32_t)(p_ucNewHi - p_ucNewLo) > R3G_C_ulCacheMaxBuffer)
        return NULL;
    if (!r3g_bAlloc(&stNew, (uint32_t)(p_ucNewHi - p_ucNewLo), 16, 1) &&
        !(r3g_bCacheEvict() && r3g_bAlloc(&stNew, (uint32_t)(p_ucNewHi - p_ucNewLo), 16, 1)))
        return NULL;
    memcpy(r3g_p_ucBlock(&stNew), p_ucNewLo, (size_t)(p_ucNewHi - p_ucNewLo));
    r3g_vCacheDrop(c);
    c->stBlk = stNew;
    c->ulVersion = ulVersion;
    c->p_ucLo = p_ucNewLo;
    c->p_ucHi = p_ucNewHi;
    g.ullCopiedBytes += (uint64_t)(p_ucNewHi - p_ucNewLo);
    return r3g_p_ucBlock(&stNew) + (p_ucLo - p_ucNewLo);
}

/* ---- Anneaux de l'image en cours ---- | EN: ---- Rings of the current frame ---- */
static uint8_t *r3g_p_ucRing(int bIndex, uint32_t ulSize, uint32_t ulAlign)
{
    uint32_t ulSeg = bIndex ? R3G_C_ulIndexSeg : R3G_C_ulVertexSeg;
    uint32_t *p_ulUsed = bIndex ? &g.ulIndexUsed : &g.ulVertexUsed;
    uint32_t ulStart = R3G_ALIGN(*p_ulUsed, ulAlign);
    const r3g_tdstBlock *b = bIndex ? &g.stIndexRing : &g.stVertexRing;
    if (ulSize > ulSeg)
        return NULL;
    if (ulStart + ulSize > ulSeg) {
        /* segment plein : la scène est rendue et attendue, puis le segment repart de zéro (la profondeur est
         * rangée ; les couleurs sont rechargées au début de la scène suivante)
         * EN: segment full: the scene is rendered and waited for, then the segment restarts from zero (depth is
         * stored;
         * colors are reloaded at the start of the next scene) */
        if (g.bInScene)
            r3g_vEndScene(NULL);
        sceGxmFinish(g.p_stContext);
        g.ulVertexUsed = g.ulIndexUsed = 0;
        g.ulOverflows++;
        ulStart = 0;
    }
    *p_ulUsed = ulStart + ulSize;
    if (bIndex && *p_ulUsed > g.ulIndexPeak)
        g.ulIndexPeak = *p_ulUsed;
    if (!bIndex && *p_ulUsed > g.ulVertexPeak)
        g.ulVertexPeak = *p_ulUsed;
    return r3g_p_ucBlock(b) + (g.ullFrame % R3G_C_lBuffers) * ulSeg + ulStart;
}

/* ---- Textures ---- */
static r3g_tdstTexture *r3g_p_stTex(R3REN_Texture h)
{
    return (h != 0 && h <= g.ulNbTex && g.a_stTex[h - 1].bUsed) ? &g.a_stTex[h - 1] : NULL;
}

/* capacités facultatives : aucune pour l'instant (cibles à profondeur propre)
 * EN: optional capabilities: none for now (targets with their own depth) */
int R3REN_Supports(uint32_t eCap)
{
    return eCap == R3REN_CAP_SHAREDEPTH || eCap == R3REN_CAP_COPYBACKBUFFER || eCap == R3REN_CAP_XBOXFILTERS;
}

static SceGxmRenderTarget *r3g_p_stRenderTarget(uint32_t w, uint32_t h);
static void r3g_vEndScene(const SceGxmNotification *p_stNotify);
static int r3g_bRegister(const char *szSource, size_t n, int bFragment, SceGxmShaderPatcherId *p_id,
                         const SceGxmProgram **p_p_stProgram);

/* Programmes de recopie de l'image (créés au premier usage) : sommet de 4 flottants (position, texture)
 * EN: Image copy programs (created at first use): vertex of 4 floats (position, texture) */
static SceGxmVertexProgram *r3g_p_stCopyVp;
static SceGxmFragmentProgram *r3g_p_stCopyFp;
static int r3g_bInitCopy(void)
{
    static int iState;                         /* 0 à faire, 1 prêt, -1 impossible
                                                * EN: 0 to do, 1 ready, -1 impossible */
    SceGxmShaderPatcherId idV, idF;
    const SceGxmProgram *p_stV, *p_stF;
    SceGxmVertexAttribute a2_stAttr[2];
    SceGxmVertexStream stStream;
    SceGxmBlendInfo stBlend;
    if (iState != 0)
        return iState > 0;
    iState = -1;
    if (!r3g_bRegister(R3G_szCopyVertex, strlen(R3G_szCopyVertex), 0, &idV, &p_stV) ||
        !r3g_bRegister(R3G_szCopyFragment, strlen(R3G_szCopyFragment), 1, &idF, &p_stF))
        return 0;
    for (int i = 0; i < 2; i++) {
        a2_stAttr[i].streamIndex = 0;
        a2_stAttr[i].offset = (uint16_t)(8 * i);
        a2_stAttr[i].format = SCE_GXM_ATTRIBUTE_FORMAT_F32;
        a2_stAttr[i].componentCount = 2;
        a2_stAttr[i].regIndex = (uint16_t)sceGxmProgramParameterGetResourceIndex(
            sceGxmProgramFindParameterByName(p_stV, i ? "aTex" : "aPos"));
    }
    stStream.stride = 16;
    stStream.indexSource = SCE_GXM_INDEX_SOURCE_INDEX_16BIT;
    memset(&stBlend, 0, sizeof stBlend);
    stBlend.colorFunc = stBlend.alphaFunc = SCE_GXM_BLEND_FUNC_NONE;
    stBlend.colorSrc = stBlend.alphaSrc = SCE_GXM_BLEND_FACTOR_ONE;
    stBlend.colorDst = stBlend.alphaDst = SCE_GXM_BLEND_FACTOR_ZERO;
    stBlend.colorMask = SCE_GXM_COLOR_MASK_ALL;
    if (sceGxmShaderPatcherCreateVertexProgram(g.p_stPatcher, idV, a2_stAttr, 2, &stStream, 1, &r3g_p_stCopyVp) < 0 ||
        sceGxmShaderPatcherCreateFragmentProgram(g.p_stPatcher, idF, SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4,
                                                 SCE_GXM_MULTISAMPLE_NONE, &stBlend, p_stV, &r3g_p_stCopyFp) < 0)
        return 0;
    iState = 1;
    return 1;
}

/* Recopie du tampon arrière : scène à part qui dessine l'image affichée (lue comme texture A8B8G8R8) dans la
 * texture, au point près. Un dessin plutôt qu'un transfert de libgxm : Vita3K suit le rendu vers une texture, pas
 * la mémoire lue par un transfert (image noire).
 * EN: Copy of the back buffer: a separate scene that draws the displayed image (read as an A8B8G8R8 texture) into
 * the texture, pixel-exact. A draw rather than a libgxm transfer: Vita3K tracks rendering to a texture, not the
 * memory read by a transfer (black image). */
void R3REN_CopyBackbuffer(R3REN_Texture hDst)
{
    r3g_tdstTexture *t = r3g_p_stTex(hDst);
    SceGxmColorSurface stColor;
    SceGxmRenderTarget *p_stRt;
    SceGxmTexture stTex;
    uint32_t w, h;
    float *p, u1, v1;
    if (!g.bReady || t == NULL || t->bExternal || t->ulBpp != 4 || t->p_ucData == NULL || !r3g_bInitCopy())
        return;
    if (g.hTarget != 0)
        R3REN_SetRenderTarget(0);
    w = t->ulWidth < g.ulWidth ? t->ulWidth : g.ulWidth;
    h = t->ulHeight < g.ulHeight ? t->ulHeight : g.ulHeight;
    p_stRt = r3g_p_stRenderTarget(t->ulWidth, t->ulHeight);
    if (p_stRt == NULL)
        return;
    r3g_vEndScene(NULL);                       /* la scène de l'image en cours, avant d'être lue
                                                * EN: the scene of the current frame, before being read */
    sceGxmColorSurfaceInit(&stColor, SCE_GXM_COLOR_FORMAT_A8R8G8B8, SCE_GXM_COLOR_SURFACE_LINEAR,
                           SCE_GXM_COLOR_SURFACE_SCALE_NONE, SCE_GXM_OUTPUT_REGISTER_SIZE_32BIT, t->ulWidth, t->ulHeight,
                           t->a16_ulStride[0] / 4, t->p_ucData);
    if (r3g_lCheck(sceGxmBeginScene(g.p_stContext, 0, p_stRt, NULL, NULL, NULL, &stColor, NULL), "scène de copie") < 0)
        return;
    g.ulScenes++;
    g.stApplied.bValid = 0;
    sceGxmSetViewport(g.p_stContext, 0.5f * (float)t->ulWidth, 0.5f * (float)t->ulWidth, 0.5f * (float)t->ulHeight,
                      -0.5f * (float)t->ulHeight, 0.0f, 1.0f);
    sceGxmSetRegionClip(g.p_stContext, SCE_GXM_REGION_CLIP_OUTSIDE, 0, 0, t->ulWidth - 1, t->ulHeight - 1);
    sceGxmSetFrontDepthFunc(g.p_stContext, SCE_GXM_DEPTH_FUNC_ALWAYS);
    sceGxmSetFrontDepthWriteEnable(g.p_stContext, SCE_GXM_DEPTH_WRITE_DISABLED);
    sceGxmSetCullMode(g.p_stContext, SCE_GXM_CULL_NONE);
    sceGxmSetFrontPolygonMode(g.p_stContext, SCE_GXM_POLYGON_MODE_TRIANGLE_FILL);
    sceGxmSetFrontStencilFunc(g.p_stContext, SCE_GXM_STENCIL_FUNC_ALWAYS, SCE_GXM_STENCIL_OP_KEEP,
                              SCE_GXM_STENCIL_OP_KEEP, SCE_GXM_STENCIL_OP_KEEP, 0xFF, 0);
    sceGxmSetVertexProgram(g.p_stContext, r3g_p_stCopyVp);
    sceGxmSetFragmentProgram(g.p_stContext, r3g_p_stCopyFp);
    sceGxmTextureInitLinear(&stTex, g.a3_p_vDisplay[g.ulBack], SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR, R3G_C_lDisplayW,
                            R3G_C_lDisplayH, 0);
    sceGxmTextureSetMinFilter(&stTex, SCE_GXM_TEXTURE_FILTER_POINT);
    sceGxmTextureSetMagFilter(&stTex, SCE_GXM_TEXTURE_FILTER_POINT);
    sceGxmTextureSetUAddrMode(&stTex, SCE_GXM_TEXTURE_ADDR_CLAMP);
    sceGxmTextureSetVAddrMode(&stTex, SCE_GXM_TEXTURE_ADDR_CLAMP);
    sceGxmSetFragmentTexture(g.p_stContext, 0, &stTex);
    p = (float *)r3g_p_ucRing(0, 64, 16);
    if (p != NULL) {
        /* le rectangle copié (w × h) en haut à gauche de la texture
         * EN: the copied rectangle (w × h) at the top left of the texture */
        float x1 = 2.0f * (float)w / (float)t->ulWidth - 1.0f, y1 = 1.0f - 2.0f * (float)h / (float)t->ulHeight;
        u1 = (float)w / (float)R3G_C_lDisplayW;
        v1 = (float)h / (float)R3G_C_lDisplayH;
        p[0] = -1.0f; p[1] = 1.0f;  p[2] = 0.0f;  p[3] = 0.0f;
        p[4] = x1;    p[5] = 1.0f;  p[6] = u1;    p[7] = 0.0f;
        p[8] = -1.0f; p[9] = y1;    p[10] = 0.0f; p[11] = v1;
        p[12] = x1;   p[13] = y1;   p[14] = u1;   p[15] = v1;
        sceGxmSetVertexStream(g.p_stContext, 0, p);
        r3g_lCheck(sceGxmDraw(g.p_stContext, SCE_GXM_PRIMITIVE_TRIANGLE_STRIP, SCE_GXM_INDEX_FORMAT_U16,
                              r3g_p_ucBlock(&g.stSeqIndex), 4), "copie de l'image");
    }
    sceGxmEndScene(g.p_stContext, NULL, NULL);
}

int R3REN_TextureFormatSupported(uint32_t eFormat)
{
    static int iTex32 = -1;                    /* R3_GXM_TEX32=1 : formats 16 bits convertis en 32 (mise au point)
                                                * EN: R3_GXM_TEX32=1: 16-bit formats converted to 32 (debugging) */
    if (iTex32 < 0)
        iTex32 = getenv("R3_GXM_TEX32") != NULL && getenv("R3_GXM_TEX32")[0] == '1';
    return eFormat == R3REN_FMT_NV12 || (iTex32 ? eFormat == R3REN_FMT_B8G8R8A8 : eFormat <= R3REN_FMT_A4R4G4B4);
}

static SceGxmTextureFormat r3g_eTexFormat(uint32_t e)
{
    switch (e) {
    case R3REN_FMT_R5G6B5: return SCE_GXM_TEXTURE_FORMAT_U5U6U5_RGB;
    case R3REN_FMT_X1R5G5B5: return SCE_GXM_TEXTURE_FORMAT_X1U5U5U5_1RGB;
    case R3REN_FMT_A1R5G5B5: return SCE_GXM_TEXTURE_FORMAT_U1U5U5U5_ARGB;
    case R3REN_FMT_A4R4G4B4: return SCE_GXM_TEXTURE_FORMAT_U4U4U4U4_ARGB;
    case R3REN_FMT_NV12:
        /* plan Y, puis U et V entrelacés (NV12, U d'abord en mémoire) : YVU420P2 pour libgxm, qui nomme les composantes
         * du poids fort au poids faible (comme ARGB) ; YUV420P2 échangeait rouge et bleu sur la console.
         * R3_GXM_YUV_SWAP=1 : l'autre ordre (mise au point).
         * EN: Y plane, then interleaved U and V (NV12, U first in memory): YVU420P2 for libgxm, which names
         * components from
         * the most significant to the least significant (like ARGB); YUV420P2 swapped red and blue on the console.
         * R3_GXM_YUV_SWAP=1: the other order (debugging). */
        return getenv("R3_GXM_YUV_SWAP") != NULL && getenv("R3_GXM_YUV_SWAP")[0] == '1'
                   ? SCE_GXM_TEXTURE_FORMAT_YUV420P2_CSC0 : SCE_GXM_TEXTURE_FORMAT_YVU420P2_CSC0;
    default: return SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ARGB;   /* mot 0xAARRGGBB : octets B, G, R, A
                                                             * EN: word 0xAARRGGBB: bytes B, G, R, A */
    }
}

static SceGxmRenderTarget *r3g_p_stRenderTarget(uint32_t w, uint32_t h)
{
    SceGxmRenderTargetParams stParams;
    SceGxmRenderTarget *p = NULL;
    for (uint32_t i = 0; i < g.ulNbRt; i++)
        if (g.a8_stRt[i].w == w && g.a8_stRt[i].h == h)
            return g.a8_stRt[i].p_stRt;
    memset(&stParams, 0, sizeof stParams);
    stParams.width = (uint16_t)w;
    stParams.height = (uint16_t)h;
    stParams.scenesPerFrame = 4;
    stParams.multisampleMode = SCE_GXM_MULTISAMPLE_NONE;
    stParams.driverMemBlock = -1;
    if (sceGxmCreateRenderTarget(&stParams, &p) < 0)
        return NULL;
    if (g.ulNbRt < 8) {
        g.a8_stRt[g.ulNbRt].w = w;
        g.a8_stRt[g.ulNbRt].h = h;
        g.a8_stRt[g.ulNbRt].p_stRt = p;
        g.ulNbRt++;
    }
    return p;
}

/* Profondeur et gabarit d'une cible de w × h (S8D24, tuiles)
 * EN: Depth and stencil of a w × h target (S8D24, tiles) */
static int r3g_bDepthSurface(SceGxmDepthStencilSurface *p_stDs, r3g_tdstBlock *b, uint32_t w, uint32_t h)
{
    uint32_t aw = R3G_ALIGN(w, SCE_GXM_TILE_SIZEX), ah = R3G_ALIGN(h, SCE_GXM_TILE_SIZEY);
    if (!r3g_bAlloc(b, aw * ah * 4, SCE_GXM_DEPTHSTENCIL_SURFACE_ALIGNMENT, 1))
        return 0;
    sceGxmDepthStencilSurfaceInit(p_stDs, SCE_GXM_DEPTH_STENCIL_FORMAT_S8D24, SCE_GXM_DEPTH_STENCIL_SURFACE_TILED, aw,
                                  r3g_p_ucBlock(b), NULL);
    sceGxmDepthStencilSurfaceSetForceLoadMode(p_stDs, SCE_GXM_DEPTH_STENCIL_FORCE_LOAD_ENABLED);
    sceGxmDepthStencilSurfaceSetForceStoreMode(p_stDs, SCE_GXM_DEPTH_STENCIL_FORCE_STORE_ENABLED);
    return 1;
}

R3REN_Texture R3REN_TextureCreate(uint32_t ulWidth, uint32_t ulHeight, uint32_t ulLevels, uint32_t ulFlags)
{
    r3g_tdstTexture *t = NULL;
    uint32_t h = 0, ulTotal = 0, w, hh, ulFmt = (ulFlags & R3REN_TEX_FMT_MASK) >> R3REN_TEX_FMT_SHIFT;
    int bTarget = (ulFlags & R3REN_TEX_RENDERTARGET) != 0;
    if (!g.bReady || ulWidth == 0 || ulHeight == 0 || ulWidth > 4096 || ulHeight > 4096)
        return 0;
    for (uint32_t i = 0; i < g.ulNbTex; i++)
        if (!g.a_stTex[i].bUsed) {
            t = &g.a_stTex[i];
            h = i + 1;
            break;
        }
    if (t == NULL) {
        if (g.ulNbTex == g.ulCapTex) {
            g.ulCapTex = g.ulCapTex ? 2 * g.ulCapTex : 256;
            g.a_stTex = realloc(g.a_stTex, g.ulCapTex * sizeof *g.a_stTex);
        }
        t = &g.a_stTex[g.ulNbTex++];
        h = g.ulNbTex;
    }
    memset(t, 0, sizeof *t);
    if (ulFmt == R3REN_FMT_NV12 && !bTarget) {   /* externe : aucun point gardé (R3REN_TextureSetExternal)
                                                  * EN: external: no pixel kept (R3REN_TextureSetExternal) */
        t->eFormat = R3REN_FMT_NV12;
        t->bExternal = 1;
        t->ulWidth = ulWidth;
        t->ulHeight = ulHeight;
        t->ucLevels = 1;
        t->stData.iPool = -1;
        t->bUsed = 1;
        t->p_ucData = NULL;
        return h;
    }
    if (bTarget || ulFmt > R3REN_FMT_A4R4G4B4)
        ulFmt = R3REN_FMT_B8G8R8A8;
    t->eFormat = (uint8_t)ulFmt;
    t->ulBpp = ulFmt == R3REN_FMT_B8G8R8A8 ? 4 : 2;
    t->ulWidth = ulWidth;
    t->ulHeight = ulHeight;
    /* niveaux réduits : textures de côtés en puissances de 2 seulement (disposition linéaire de libgxm : chaque
     * niveau à la suite du précédent, lignes de largeur alignée sur 8 points)
     * EN: mipmaps: only for textures with power-of-2 sides (libgxm linear layout: each level following the previous
     * one,
     * lines of width aligned to 8 pixels) */
    if (ulLevels == 0 || bTarget || g.bNoMips || (ulWidth & (ulWidth - 1)) || (ulHeight & (ulHeight - 1)))
        ulLevels = 1;
    if (ulLevels > 13)
        ulLevels = 13;
    w = ulWidth;
    hh = ulHeight;
    for (uint32_t l = 0; l < ulLevels; l++) {
        t->a16_ulLevelOff[l] = ulTotal;
        t->a16_ulStride[l] = R3G_ALIGN(w, 8) * t->ulBpp;
        ulTotal += t->a16_ulStride[l] * hh;
        w = w > 1 ? w / 2 : 1;
        hh = hh > 1 ? hh / 2 : 1;
    }
    t->ucLevels = (uint8_t)ulLevels;
    if (!r3g_bAlloc(&t->stData, ulTotal, 256, 1)) {
        fprintf(stderr, "[gxm] mémoire du GPU épuisée : texture %ux%u refusée\n", ulWidth, ulHeight);
        return 0;
    }
    t->p_ucData = r3g_p_ucBlock(&t->stData);
    memset(t->p_ucData, 0, ulTotal);
    sceGxmTextureInitLinear(&t->stTex, t->p_ucData, r3g_eTexFormat(ulFmt), ulWidth, ulHeight, ulLevels > 1 ? ulLevels : 0);
    if (bTarget) {
        t->bTarget = 1;
        t->p_stRt = r3g_p_stRenderTarget(ulWidth, ulHeight);
        sceGxmColorSurfaceInit(&t->stColor, SCE_GXM_COLOR_FORMAT_A8R8G8B8, SCE_GXM_COLOR_SURFACE_LINEAR,
                               SCE_GXM_COLOR_SURFACE_SCALE_NONE, SCE_GXM_OUTPUT_REGISTER_SIZE_32BIT, ulWidth, ulHeight,
                               R3G_ALIGN(ulWidth, 8), t->p_ucData);
        /* R3REN_TEX_SHAREDEPTH à la taille de l'image : la surface de profondeur du tampon arrière (chargée et rangée
         * à chaque scène, r3g_bDepthSurface), donc les dessins y sont cachés par la scène déjà dessinée
         * EN: R3REN_TEX_SHAREDEPTH at the image size: the depth surface of the back buffer (loaded and stored at
         * each scene,
         * r3g_bDepthSurface), so draws there are hidden by the scene already drawn */
        if ((ulFlags & R3REN_TEX_SHAREDEPTH) && ulWidth == g.ulWidth && ulHeight == g.ulHeight) {
            t->stDepth = g.stDepth;
            t->bSharedDepth = 1;
        }
        if (t->p_stRt == NULL ||
            (!t->bSharedDepth && !r3g_bDepthSurface(&t->stDepth, &t->stDepthData, ulWidth, ulHeight))) {
            r3g_vFreeLater(&t->stData);
            fprintf(stderr, "[gxm] cible %ux%u impossible\n", ulWidth, ulHeight);
            return 0;
        }
    }
    t->bUsed = 1;
    g.ullTexBytes += ulTotal + (bTarget ? t->stDepthData.ulSize : 0);
    return h;
}

void R3REN_TextureUpdate(R3REN_Texture hTex, uint32_t ulLevel, uint32_t ulX, uint32_t ulY, uint32_t ulWidth,
                         uint32_t ulHeight, const void *p_vPixels, uint32_t ulPitch)
{
    r3g_tdstTexture *t = r3g_p_stTex(hTex);
    uint32_t w, h, ulRow;
    if (t == NULL || t->bExternal || ulLevel >= t->ucLevels || p_vPixels == NULL)
        return;
    w = t->ulWidth >> ulLevel ? t->ulWidth >> ulLevel : 1;
    h = t->ulHeight >> ulLevel ? t->ulHeight >> ulLevel : 1;
    if (ulX >= w || ulY >= h)
        return;
    if (ulX + ulWidth > w)
        ulWidth = w - ulX;
    if (ulY + ulHeight > h)
        ulHeight = h - ulY;
    ulRow = ulWidth * t->ulBpp;
    for (uint32_t y = 0; y < ulHeight; y++)
        memcpy(t->p_ucData + t->a16_ulLevelOff[ulLevel] + (ulY + y) * t->a16_ulStride[ulLevel] + ulX * t->ulBpp,
               (const uint8_t *)p_vPixels + (size_t)y * ulPitch, ulRow);
    g.stStats.ullTextureUploads++;
    g.stStats.ullTextureBytes += (uint64_t)ulRow * ulHeight;
}

int R3REN_TextureSetExternal(R3REN_Texture hTex, const void *p_vData)
{
    r3g_tdstTexture *t = r3g_p_stTex(hTex);
    if (t == NULL || !t->bExternal || p_vData == NULL)
        return 0;
    if (sceGxmTextureInitLinear(&t->stTex, p_vData, r3g_eTexFormat(R3REN_FMT_NV12), t->ulWidth, t->ulHeight, 0) < 0)
        return 0;
    t->p_ucData = (uint8_t *)p_vData;
    return 1;
}

void R3REN_TextureDestroy(R3REN_Texture hTex)
{
    r3g_tdstTexture *t = r3g_p_stTex(hTex);
    if (t == NULL)
        return;
    if (hTex == g.hTarget)
        R3REN_SetRenderTarget(0);
    g.ullTexBytes -= t->stData.ulSize + (t->bTarget ? t->stDepthData.ulSize : 0);
    r3g_vFreeLater(&t->stData);
    if (t->bTarget && !t->bSharedDepth)
        r3g_vFreeLater(&t->stDepthData);
    t->bUsed = 0;
}

/* ---- Scènes et cibles ---- | EN: ---- Scenes and targets ---- */
static void r3g_vTargetSize(uint32_t *w, uint32_t *h)
{
    r3g_tdstTexture *t = r3g_p_stTex(g.hTarget);
    *w = t ? t->ulWidth : g.ulWidth;
    *h = t ? t->ulHeight : g.ulHeight;
}

/* Dernière texture liée à chaque unité, et ses réglages : un étage inchangé n'est pas relié (oubliées au début de
 * chaque scène)
 * EN: Last texture bound to each unit, and its settings: an unchanged stage is not rebound (forgotten at the start
 * of each scene) */
typedef struct r3g_tdstBound {
    const void *p_vTex, *p_vData;
    SceGxmTexture stDesc;                      /* descripteur de la texture (une place réutilisée change)
                                                * EN: texture descriptor (a reused slot changes) */
    uint8_t a6_uc[6];
} r3g_tdstBound;
static r3g_tdstBound r3g_a4_stBound[4];

static void r3g_vBeginScene(void)
{
    r3g_tdstTexture *t = r3g_p_stTex(g.hTarget);
    if (g.bInScene)
        return;
    if (t != NULL)
        sceGxmBeginScene(g.p_stContext, 0, t->p_stRt, NULL, NULL, NULL, &t->stColor, &t->stDepth);
    else
        sceGxmBeginScene(g.p_stContext, 0, g.p_stMainRt, NULL, NULL, g.a3_p_stSync[g.ulBack],
                         &g.a3_stDisplaySurface[g.ulBack], &g.stDepth);
    g.bInScene = 1;
    g.ulScenes++;
    g.stApplied.bValid = 0;
    memset(r3g_a4_stBound, 0, sizeof r3g_a4_stBound);
    g.p_stBoundVp = NULL;
    g.p_stBoundFp = NULL;
    sceGxmSetWClampEnable(g.p_stContext, SCE_GXM_WCLAMP_MODE_ENABLED);
    sceGxmSetWClampValue(g.p_stContext, 1e-5f);
    sceGxmSetTwoSidedEnable(g.p_stContext, SCE_GXM_TWO_SIDED_DISABLED);
}

static void r3g_vEndScene(const SceGxmNotification *p_stNotify)
{
    if (!g.bInScene)
        return;
    sceGxmEndScene(g.p_stContext, NULL, p_stNotify);
    g.bInScene = 0;
}

void R3REN_SetRenderTarget(R3REN_Texture hTex)
{
    r3g_tdstTexture *t = r3g_p_stTex(hTex);
    if (!g.bReady)
        return;
    if (t && !t->bTarget)
        hTex = 0;
    if (hTex == g.hTarget)
        return;
    r3g_vEndScene(NULL);
    g.hTarget = hTex;
}

/* ---- État ---- | EN: ---- State ---- */
void R3REN_SetState(const R3REN_State *p_stState) { g.stState = *p_stState; }
/* Matrices dérivées (monde × vue, × projection, normales) : recalculées seulement si monde, vue ou projection ont
 * changé depuis (r3g_bXformDirty) ; le jeu repose ses matrices bien plus souvent qu'il ne les change
 * EN: Derived matrices (world × view, × projection, normals): recomputed only if world, view or projection have
 * changed since (r3g_bXformDirty); the game sets its matrices again far more often than it changes them */
static int r3g_bXformDirty = 1;
static float r3g_a16_fWV[16], r3g_a16_fWVP[16], r3g_a12_fNrm[12];

void R3REN_SetTransform(uint32_t eWhich, const float a16_fMatrix[16])
{
    if (eWhich < R3REN_XF_COUNT && memcmp(g.a_16_fXform[eWhich], a16_fMatrix, 64) != 0) {
        memcpy(g.a_16_fXform[eWhich], a16_fMatrix, 64);
        if (eWhich == R3REN_XF_WORLD || eWhich == R3REN_XF_VIEW || eWhich == R3REN_XF_PROJECTION)
            r3g_bXformDirty = 1;
    }
}
void R3REN_SetViewport(const R3REN_Viewport *p_stViewport) { g.stViewport = *p_stViewport; }
void R3REN_SetLight(uint32_t ulIndex, const R3REN_Light *p_stLight)
{
    if (ulIndex >= R3REN_C_lMaxLights)
        return;
    g.a_bLightOn[ulIndex] = p_stLight != NULL;
    if (p_stLight)
        g.a_stLight[ulIndex] = *p_stLight;
}
void R3REN_SetMaterial(const R3REN_Material *p_stMaterial) { g.stMaterial = *p_stMaterial; }

/* Fenêtre d'affichage du jeu, bornée à la cible | EN: Game viewport, clamped to the target */
static void r3g_vViewportRect(uint32_t a4_ul[4])
{
    uint32_t tw, th;
    r3g_vTargetSize(&tw, &th);
    a4_ul[0] = g.stViewport.ulX < tw ? g.stViewport.ulX : tw;
    a4_ul[1] = g.stViewport.ulY < th ? g.stViewport.ulY : th;
    a4_ul[2] = g.stViewport.ulWidth ? g.stViewport.ulWidth : tw;
    a4_ul[3] = g.stViewport.ulHeight ? g.stViewport.ulHeight : th;
}

static void r3g_vApplyViewport(const uint32_t a4_ul[4], float fMinZ, float fMaxZ)
{
    uint32_t tw, th, x1, y1;
    if (g.stApplied.bValid && !memcmp(g.stApplied.a4_ulViewport, a4_ul, 16) && g.stApplied.fMinZ == fMinZ &&
        g.stApplied.fMaxZ == fMaxZ)
        return;
    r3g_vTargetSize(&tw, &th);
    /* Direct3D : y vers le haut en coordonnées normalisées, origine des points en haut à gauche
     * EN: Direct3D: y upward in normalized coordinates, pixel origin at the top left */
    sceGxmSetViewport(g.p_stContext, (float)a4_ul[0] + 0.5f * (float)a4_ul[2], 0.5f * (float)a4_ul[2],
                      (float)a4_ul[1] + 0.5f * (float)a4_ul[3], -0.5f * (float)a4_ul[3], fMinZ,
                      fMaxZ > fMinZ ? fMaxZ - fMinZ : 1e-6f);
    x1 = a4_ul[0] + a4_ul[2] < tw ? a4_ul[0] + a4_ul[2] : tw;
    y1 = a4_ul[1] + a4_ul[3] < th ? a4_ul[1] + a4_ul[3] : th;
    if (x1 > a4_ul[0] && y1 > a4_ul[1])
        sceGxmSetRegionClip(g.p_stContext, SCE_GXM_REGION_CLIP_OUTSIDE, a4_ul[0], a4_ul[1], x1 - 1, y1 - 1);
    memcpy(g.stApplied.a4_ulViewport, a4_ul, 16);
    g.stApplied.fMinZ = fMinZ;
    g.stApplied.fMaxZ = fMaxZ;
}

static SceGxmDepthFunc r3g_eDepthFunc(uint32_t e)
{
    static const SceGxmDepthFunc a9_e[9] = {SCE_GXM_DEPTH_FUNC_ALWAYS, SCE_GXM_DEPTH_FUNC_NEVER, SCE_GXM_DEPTH_FUNC_LESS,
                                            SCE_GXM_DEPTH_FUNC_EQUAL, SCE_GXM_DEPTH_FUNC_LESS_EQUAL,
                                            SCE_GXM_DEPTH_FUNC_GREATER, SCE_GXM_DEPTH_FUNC_NOT_EQUAL,
                                            SCE_GXM_DEPTH_FUNC_GREATER_EQUAL, SCE_GXM_DEPTH_FUNC_ALWAYS};
    return a9_e[e <= 8 ? e : 0];
}
static SceGxmStencilFunc r3g_eStencilFunc(uint32_t e)
{
    static const SceGxmStencilFunc a9_e[9] = {SCE_GXM_STENCIL_FUNC_ALWAYS, SCE_GXM_STENCIL_FUNC_NEVER,
                                              SCE_GXM_STENCIL_FUNC_LESS, SCE_GXM_STENCIL_FUNC_EQUAL,
                                              SCE_GXM_STENCIL_FUNC_LESS_EQUAL, SCE_GXM_STENCIL_FUNC_GREATER,
                                              SCE_GXM_STENCIL_FUNC_NOT_EQUAL, SCE_GXM_STENCIL_FUNC_GREATER_EQUAL,
                                              SCE_GXM_STENCIL_FUNC_ALWAYS};
    return a9_e[e <= 8 ? e : 0];
}
static SceGxmStencilOp r3g_eStencilOp(uint32_t e)
{
    static const SceGxmStencilOp a9_e[9] = {SCE_GXM_STENCIL_OP_KEEP, SCE_GXM_STENCIL_OP_KEEP, SCE_GXM_STENCIL_OP_ZERO,
                                            SCE_GXM_STENCIL_OP_REPLACE, SCE_GXM_STENCIL_OP_INCR, SCE_GXM_STENCIL_OP_DECR,
                                            SCE_GXM_STENCIL_OP_INVERT, SCE_GXM_STENCIL_OP_INCR_WRAP,
                                            SCE_GXM_STENCIL_OP_DECR_WRAP};
    return a9_e[e <= 8 ? e : 0];
}

/* Profondeur, gabarit, faces, remplissage : valeurs Direct3D déjà résolues
 * EN: Depth, stencil, faces, fill: Direct3D values already resolved */
static void r3g_vApplyFixed(uint8_t eDepthFunc, uint8_t bDepthWrite, uint8_t eCull, uint8_t ePolygon, uint8_t eSFunc,
                            uint8_t eSFail, uint8_t eSZFail, uint8_t eSPass, uint8_t ucMask, uint8_t ucWrite,
                            uint8_t ucRef)
{
    r3g_tdstApplied *a = &g.stApplied;
    if (!a->bValid || a->eDepthFunc != eDepthFunc)
        sceGxmSetFrontDepthFunc(g.p_stContext, r3g_eDepthFunc(eDepthFunc));
    if (!a->bValid || a->bDepthWrite != bDepthWrite)
        sceGxmSetFrontDepthWriteEnable(g.p_stContext, bDepthWrite ? SCE_GXM_DEPTH_WRITE_ENABLED : SCE_GXM_DEPTH_WRITE_DISABLED);
    if (!a->bValid || a->eCull != eCull) {
        int bCw = eCull == 2, bCcw = eCull == 3;
        if (g.bCullSwap) {
            int b = bCw;
            bCw = bCcw;
            bCcw = b;
        }
        sceGxmSetCullMode(g.p_stContext, bCw ? SCE_GXM_CULL_CW : bCcw ? SCE_GXM_CULL_CCW : SCE_GXM_CULL_NONE);
    }
    if (!a->bValid || a->ePolygon != ePolygon)
        sceGxmSetFrontPolygonMode(g.p_stContext, ePolygon == 2 ? SCE_GXM_POLYGON_MODE_TRIANGLE_LINE
                                                 : ePolygon == 1 ? SCE_GXM_POLYGON_MODE_TRIANGLE_POINT
                                                                 : SCE_GXM_POLYGON_MODE_TRIANGLE_FILL);
    if (!a->bValid || a->eStencilFunc != eSFunc || a->eStencilFail != eSFail || a->eStencilZFail != eSZFail ||
        a->eStencilPass != eSPass || a->ucStencilMask != ucMask || a->ucStencilWrite != ucWrite)
        sceGxmSetFrontStencilFunc(g.p_stContext, r3g_eStencilFunc(eSFunc), r3g_eStencilOp(eSFail),
                                  r3g_eStencilOp(eSZFail), r3g_eStencilOp(eSPass), ucMask, ucWrite);
    if (!a->bValid || a->ucStencilRef != ucRef)
        sceGxmSetFrontStencilRef(g.p_stContext, ucRef);
    a->eDepthFunc = eDepthFunc;
    a->bDepthWrite = bDepthWrite;
    a->eCull = eCull;
    a->ePolygon = ePolygon;
    a->eStencilFunc = eSFunc;
    a->eStencilFail = eSFail;
    a->eStencilZFail = eSZFail;
    a->eStencilPass = eSPass;
    a->ucStencilMask = ucMask;
    a->ucStencilWrite = ucWrite;
    a->ucStencilRef = ucRef;
}

/* ---- Programmes ---- | EN: ---- Programs ---- */
static int r3g_bRegister(const char *szSource, size_t n, int bFragment, SceGxmShaderPatcherId *p_id,
                         const SceGxmProgram **p_p_stProgram)
{
    void *p_vData;
    uint64_t t0 = R3SYS_TimeMonotonicUs();
    R3PROF_Begin(R3PROF_PIPELINES);
    p_vData = R3G_p_vCompile(szSource, n, bFragment);
    R3PROF_End(R3PROF_PIPELINES);
    g.stStats.dPipelineMs += (double)(R3SYS_TimeMonotonicUs() - t0) / 1000.0;
    if (p_vData == NULL)
        return 0;
    if (sceGxmProgramCheck(p_vData) < 0 || sceGxmShaderPatcherRegisterProgram(g.p_stPatcher, p_vData, p_id) < 0) {
        free(p_vData);   /* programme invalide : un fichier du cache abîmé ; supprimé pour être refait
                          * EN: invalid program: a damaged cache file; deleted to be rebuilt */
        fprintf(stderr, "[gxm] programme rejeté par libgxm\n");
        return 0;
    }
    *p_p_stProgram = sceGxmShaderPatcherGetProgramFromId(*p_id);   /* p_vData reste à libgxm
                                                                    * EN: p_vData stays with libgxm */
    return 1;
}

static r3g_tdstVs *r3g_p_stVs(const R3G_VsKey *k)
{
    static const char *const a8_szName[8] = {"aPos", "aNrm", "aDif", "aSpe", "aTex0", "aTex1", "aTex2", "aTex3"};
    static char szSource[16384];
    r3g_tdstVs *v = r3g_p_vMapGet(&g.stVsMap, k, sizeof *k);
    size_t n;
    if (v != NULL)
        return v->p_stProgram ? v : NULL;
    v = calloc(1, sizeof *v);
    n = R3G_ulWriteVertexSource(k, szSource, sizeof szSource);
    if (r3g_bRegister(szSource, n, 0, &v->id, &v->p_stProgram)) {
        const SceGxmProgram *p = v->p_stProgram;
        char szTM[8];
        for (int i = 0; i < 8; i++)
            v->a8_pAttr[i] = sceGxmProgramFindParameterByName(p, a8_szName[i]);
        v->pWVP = sceGxmProgramFindParameterByName(p, "uWVP");
        v->pWV = sceGxmProgramFindParameterByName(p, "uWV");
        v->pNrm = sceGxmProgramFindParameterByName(p, "uNrm");
        v->pPix = sceGxmProgramFindParameterByName(p, "uPix");
        v->pVp = sceGxmProgramFindParameterByName(p, "uVp");
        v->pMat = sceGxmProgramFindParameterByName(p, "uMat");
        v->pFog = sceGxmProgramFindParameterByName(p, "uFog");
        v->pL = sceGxmProgramFindParameterByName(p, "uL");
        for (int s = 0; s < 4; s++) {
            snprintf(szTM, sizeof szTM, "uTM%d", s);
            v->a4_pTM[s] = sceGxmProgramFindParameterByName(p, szTM);
        }
    }
    r3g_vMapPut(&g.stVsMap, k, sizeof *k, v);   /* un échec est gardé aussi : pas de nouvelle tentative
                                                 * EN: a failure is kept too: no new attempt */
    return v->p_stProgram ? v : NULL;
}

static r3g_tdstFs *r3g_p_stFs(const R3G_FsKey *k)
{
    static char szSource[16384];
    r3g_tdstFs *f = r3g_p_vMapGet(&g.stFsMap, k, sizeof *k);
    size_t n;
    if (f != NULL)
        return f->p_stProgram ? f : NULL;
    f = calloc(1, sizeof *f);
    n = R3G_ulWriteFragmentSource(k, szSource, sizeof szSource);
    if (r3g_bRegister(szSource, n, 1, &f->id, &f->p_stProgram)) {
        f->pTF = sceGxmProgramFindParameterByName(f->p_stProgram, "uTF");
        f->pFogC = sceGxmProgramFindParameterByName(f->p_stProgram, "uFogC");
        f->pFogP = sceGxmProgramFindParameterByName(f->p_stProgram, "uFogP");
        f->pClip = sceGxmProgramFindParameterByName(f->p_stProgram, "uClip");
    }
    r3g_vMapPut(&g.stFsMap, k, sizeof *k, f);
    return f->p_stProgram ? f : NULL;
}

static SceGxmVertexProgram *r3g_p_stVp(const r3g_tdstVs *v, const R3REN_VertexLayout *l)
{
    r3g_tdstVpKey k;
    SceGxmVertexProgram *p;
    SceGxmVertexAttribute a8_stAttr[8];
    SceGxmVertexStream a2_stStream[2];
    unsigned n = 0, ulNbStreams;
    memset(&k, 0, sizeof k);
    k.p_stVs = v;
    memcpy(k.a_stAttrib, l->a_stAttrib, sizeof k.a_stAttrib);
    k.ucNbStreams = l->ucNbStreams ? l->ucNbStreams : 1;
    k.a2_uwStride[0] = l->a2_uwStride[0];
    k.a2_uwStride[1] = k.ucNbStreams > 1 ? l->a2_uwStride[1] : 0;
    p = r3g_p_vMapGet(&g.stVpMap, &k, sizeof k);
    if (p != NULL)
        return p;
    ulNbStreams = k.ucNbStreams;
    for (int i = 0; i < 8; i++) {
        const R3REN_Attrib *a = &l->a_stAttrib[i];
        if (a->eType == R3REN_TYPE_NONE || v->a8_pAttr[i] == NULL)
            continue;
        a8_stAttr[n].streamIndex = a->ucStream;
        a8_stAttr[n].offset = a->uwOffset;
        a8_stAttr[n].format = a->eType == R3REN_TYPE_COLOR ? SCE_GXM_ATTRIBUTE_FORMAT_U8N : SCE_GXM_ATTRIBUTE_FORMAT_F32;
        a8_stAttr[n].componentCount = a->eType == R3REN_TYPE_COLOR ? 4 : (uint8_t)(a->eType - R3REN_TYPE_FLOAT1 + 1);
        a8_stAttr[n].regIndex = (uint16_t)sceGxmProgramParameterGetResourceIndex(v->a8_pAttr[i]);
        n++;
    }
    for (unsigned i = 0; i < ulNbStreams; i++) {
        a2_stStream[i].stride = k.a2_uwStride[i];
        a2_stStream[i].indexSource = SCE_GXM_INDEX_SOURCE_INDEX_16BIT;
    }
    if (sceGxmShaderPatcherCreateVertexProgram(g.p_stPatcher, v->id, a8_stAttr, n, a2_stStream, ulNbStreams, &p) < 0)
        p = NULL;
    if (p != NULL) {
        r3g_vMapPut(&g.stVpMap, &k, sizeof k, p);
        g.stStats.ullPipelines++;
    }
    return p;
}

static SceGxmBlendFactor r3g_eBlend(uint32_t e, int bSrcOfBoth)
{
    switch (e) {
    case 1: return SCE_GXM_BLEND_FACTOR_ZERO;
    case 2: return SCE_GXM_BLEND_FACTOR_ONE;
    case 3: return SCE_GXM_BLEND_FACTOR_SRC_COLOR;
    case 4: return SCE_GXM_BLEND_FACTOR_ONE_MINUS_SRC_COLOR;
    case 5: return SCE_GXM_BLEND_FACTOR_SRC_ALPHA;
    case 6: return SCE_GXM_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    case 7: return SCE_GXM_BLEND_FACTOR_DST_ALPHA;
    case 8: return SCE_GXM_BLEND_FACTOR_ONE_MINUS_DST_ALPHA;
    case 9: return SCE_GXM_BLEND_FACTOR_DST_COLOR;
    case 10: return SCE_GXM_BLEND_FACTOR_ONE_MINUS_DST_COLOR;
    case 11: return SCE_GXM_BLEND_FACTOR_SRC_ALPHA_SATURATE;
    case 12: return bSrcOfBoth ? SCE_GXM_BLEND_FACTOR_SRC_ALPHA : SCE_GXM_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    case 13: return bSrcOfBoth ? SCE_GXM_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA : SCE_GXM_BLEND_FACTOR_SRC_ALPHA;
    default: return SCE_GXM_BLEND_FACTOR_ONE;
    }
}

static SceGxmFragmentProgram *r3g_p_stFp(const r3g_tdstFs *f, const r3g_tdstVs *v, const SceGxmBlendInfo *p_stBlend)
{
    r3g_tdstFpKey k;
    SceGxmFragmentProgram *p;
    memset(&k, 0, sizeof k);
    k.p_stFs = f;
    k.p_stVsProgram = v->p_stProgram;
    k.stBlend = *p_stBlend;
    p = r3g_p_vMapGet(&g.stFpMap, &k, sizeof k);
    if (p != NULL)
        return p;
    if (sceGxmShaderPatcherCreateFragmentProgram(g.p_stPatcher, f->id, SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4,
                                                 SCE_GXM_MULTISAMPLE_NONE, p_stBlend, v->p_stProgram, &p) < 0)
        return NULL;
    r3g_vMapPut(&g.stFpMap, &k, sizeof k, p);
    g.stStats.ullPipelines++;
    return p;
}

static void r3g_vBind(const SceGxmVertexProgram *p_stVp, const SceGxmFragmentProgram *p_stFp)
{
    if (p_stVp != g.p_stBoundVp) {
        sceGxmSetVertexProgram(g.p_stContext, p_stVp);
        g.p_stBoundVp = p_stVp;
    }
    if (p_stFp != g.p_stBoundFp) {
        sceGxmSetFragmentProgram(g.p_stContext, p_stFp);
        g.p_stBoundFp = p_stFp;
    }
}

/* ---- Clés selon l'état ---- | EN: ---- Keys from the state ---- */
static int r3g_bStageOn(const R3REN_State *s, int i)
{
    for (int j = 0; j <= i; j++)
        if (s->a_stStage[j].eColorOp <= 1)
            return 0;
    return 1;
}

static void r3g_vKeys(const R3REN_VertexLayout *l, R3G_VsKey *vk, R3G_FsKey *fk)
{
    const R3REN_State *s = &g.stState;
    int bPre = l->bPreTransformed != 0, bFog, bTable;
    memset(vk, 0, sizeof *vk);
    memset(fk, 0, sizeof *fk);
    vk->bPre = (uint8_t)bPre;
    for (int i = 0; i < 8; i++)
        vk->a8_ucAttr[i] = l->a_stAttrib[i].eType;
    if (s->bLighting && !bPre) {
        vk->bLight = 1;
        for (int i = 0; i < R3REN_C_lMaxLights; i++)
            if (g.a_bLightOn[i]) {
                uint32_t t = g.a_stLight[i].eType;
                vk->uwLightTypes |= (uint16_t)((t >= 1 && t <= 3 ? t : 1) << (2 * vk->ucNbLights));
                vk->ucNbLights++;
            }
        if (s->bColorVertex)
            vk->ucFlags |= R3G_VS_COLORVERTEX;
        if (s->bSpecular)
            vk->ucFlags |= R3G_VS_SPECULAR;
        if (s->bSpecular && s->bLocalViewer)
            vk->ucFlags |= R3G_VS_LOCALVIEWER;
        vk->a4_ucMatSrc[0] = s->eDiffuseSource;
        vk->a4_ucMatSrc[1] = s->eSpecularSource;
        vk->a4_ucMatSrc[2] = s->eAmbientSource;
        vk->a4_ucMatSrc[3] = s->eEmissiveSource;
    }
    if (s->bNormalizeNormals && !bPre)
        vk->ucFlags |= R3G_VS_NORMALIZE;
    /* brouillard (r3_fixed.vert, r3_fixed.frag) | EN: fog (r3_fixed.vert, r3_fixed.frag) */
    bFog = s->bFog && (s->eFogTableMode || s->eFogVertexMode || bPre);
    bTable = bFog && s->eFogTableMode;
    if (bFog) {
        if (bPre)
            vk->eFog = bTable ? R3G_VFOG_ONE : (l->a_stAttrib[R3REN_ATTR_SPECULAR].eType ? R3G_VFOG_SPECALPHA : R3G_VFOG_ONE);
        else if (bTable)
            vk->eFog = R3G_VFOG_DISTANCE;
        else
            vk->eFog = s->eFogVertexMode == 1 ? R3G_VFOG_EXP : s->eFogVertexMode == 2 ? R3G_VFOG_EXP2
                     : s->eFogVertexMode == 3 ? R3G_VFOG_LINEAR : R3G_VFOG_ONE;
        if (s->bRangeFog && !bPre)
            vk->ucFlags |= R3G_VS_RANGEFOG;
        fk->eFog = bTable ? 2 : 1;
        fk->eFogMode = s->eFogTableMode;
    }
    fk->bSpecular = s->bSpecular ? 1 : 0;
    fk->eAlphaFunc = (s->bAlphaTest && s->eAlphaFunc != 8) ? s->eAlphaFunc : 0;
    fk->bClipX = s->fScreenXScale > 0.0f && s->fScreenXScale < 1.0f;   /* 2D recadrée : découpe à la bande 4:3
                                                                        * EN: reframed 2D: clipping to the 4:3 band */
    for (int i = 0; i < 4; i++) {
        const R3REN_Stage *t = &s->a_stStage[i];
        int n;
        if (!r3g_bStageOn(s, i))
            break;
        fk->ucNbStages = (uint8_t)(i + 1);
        memcpy(fk->a4_4_ucColor[i], &t->eColorOp, 4);   /* opération, arguments 1, 2, 0
                                                         * EN: operation, arguments 1, 2, 0 */
        memcpy(fk->a4_4_ucAlpha[i], &t->eAlphaOp, 4);
        fk->a4_ucResult[i] = t->eResultArg == 5 ? 5 : 1;
        if (t->hTexture == 0)
            continue;
        n = t->ucTransformFlags & 0x7f;
        fk->ucTexOut |= (uint8_t)(1 << i);
        if ((t->ucTransformFlags & 0x80) && n > 1) {
            fk->a4_ucProjN[i] = (uint8_t)n;
            fk->ucTexOut |= (uint8_t)(16 << i);
        }
        vk->a4_ucTexGen[i] = bPre ? 0 : t->eTexGen;
        vk->a4_ucTexIdx[i] = t->ucTexCoordIndex & 3;
        vk->a4_ucTexXf[i] = (uint8_t)n;
    }
    vk->ucTexOut = fk->ucTexOut;
}

/* ---- Uniformes ---- | EN: ---- Uniforms ---- */
static void r3g_vMul(float r[16], const float a[16], const float b[16])
{
    float t[16];
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            t[4 * i + j] = a[4 * i] * b[j] + a[4 * i + 1] * b[4 + j] + a[4 * i + 2] * b[8 + j] + a[4 * i + 3] * b[12 + j];
    memcpy(r, t, sizeof t);
}

static void r3g_vColor(float a4[4], uint32_t c)
{
    a4[0] = (float)((c >> 16) & 255) / 255.0f;
    a4[1] = (float)((c >> 8) & 255) / 255.0f;
    a4[2] = (float)(c & 255) / 255.0f;
    a4[3] = (float)(c >> 24) / 255.0f;
}

/* Écriture d'un uniforme : directe (mot de 32 bits à l'indice de ressource du paramètre) une fois vérifiée. Au
 * premier usage d'un paramètre, sceGxmSetUniformDataF écrit, puis les mots à cet indice sont comparés à la source :
 * identiques, le paramètre passe en écriture directe ; sinon (demi-flottants…) il garde l'appel de la bibliothèque.
 * Une dizaine d'appels de bibliothèque par dessin coûtaient ~3,6 µs sur la console.
 * EN: Writing a uniform: direct (32-bit word at the parameter's resource index) once verified. At the first use of
 * a parameter, sceGxmSetUniformDataF writes, then the words at that index are compared with the source: if
 * identical, the parameter switches to direct writing; otherwise (half floats…) it keeps the library call. A
 * dozen library calls per draw cost ~3.6 µs on the console. */
#define R3G_C_ulUniSlots 1024u
typedef struct r3g_tdstUniSlot { const SceGxmProgramParameter *p; int32_t lWord; } r3g_tdstUniSlot;   /* -1 : bibliothèque
                                                                                                       * EN: -1: library */
static r3g_tdstUniSlot r3g_a_stUni[R3G_C_ulUniSlots];

static void r3g_vSetU(void *p_vBuf, const SceGxmProgramParameter *p, const float *a_f, unsigned n)
{
    r3g_tdstUniSlot *u;
    if (p == NULL)
        return;
    u = &r3g_a_stUni[((uintptr_t)p >> 2) & (R3G_C_ulUniSlots - 1)];
    if (u->p == p && u->lWord >= 0) {
        memcpy((uint32_t *)p_vBuf + u->lWord, a_f, n * sizeof(float));
        return;
    }
    sceGxmSetUniformDataF(p_vBuf, p, 0, n, a_f);
    if (u->p != p) {
        int32_t lWord = (int32_t)sceGxmProgramParameterGetResourceIndex(p);
        u->p = p;
        u->lWord = lWord >= 0 && memcmp((uint32_t *)p_vBuf + lWord, a_f, n * sizeof(float)) == 0 ? lWord : -1;
        if (u->lWord < 0)
            fprintf(stderr, "[gxm] uniforme %s : écriture par la bibliothèque (indice %d)\n",
                    sceGxmProgramParameterGetName(p), (int)lWord);
    }
}

static void r3g_vVertexUniforms(const r3g_tdstVs *v, const R3G_VsKey *k)
{
    const R3REN_State *s = &g.stState;
    void *p_vBuf;
    float a4_f[4], a20_fMat[20];
    uint32_t a4_ulVp[4];
    if (r3g_lCheck(sceGxmReserveVertexDefaultUniformBuffer(g.p_stContext, &p_vBuf), "uniformes de sommets") < 0)
        return;
    r3g_vViewportRect(a4_ulVp);
    a4_f[0] = (float)a4_ulVp[0];
    a4_f[1] = (float)a4_ulVp[1];
    a4_f[2] = (float)a4_ulVp[2];
    a4_f[3] = (float)a4_ulVp[3];
    r3g_vSetU(p_vBuf, v->pVp, a4_f, 4);
    a4_f[0] = 1.0f / (float)a4_ulVp[2];
    a4_f[1] = -1.0f / (float)a4_ulVp[3];
    a4_f[2] = s->fScreenXScale > 0.0f ? s->fScreenXScale : 1.0f;
    a4_f[3] = 0.0f;
    r3g_vSetU(p_vBuf, v->pPix, a4_f, 4);
    /* matrices de texture et brouillard : aussi pour les sommets transformés (la 2D du jeu garde parfois une
     * transformation de texture posée plus tôt) ; non écrites, le nuanceur lisait les restes d'un autre dessin dans
     * l'anneau des uniformes : textes, menus et barre de vie en morceaux qui clignotaient
     * EN: texture matrices and fog: also for transformed vertices (the game's 2D sometimes keeps a texture transform
     * set
     * earlier); unwritten, the shader read the leftovers of another draw in the uniform ring: text, menus and health
     * bar in flickering pieces */
    for (int i = 0; i < 4; i++)
        r3g_vSetU(p_vBuf, v->a4_pTM[i], g.a_16_fXform[R3REN_XF_TEXTURE0 + i], 16);
    if (v->pFog != NULL) {
        float a4_fFog[4] = {s->fFogStart, s->fFogEnd, s->fFogDensity, 0.0f};
        r3g_vSetU(p_vBuf, v->pFog, a4_fFog, 4);
    }
    if (k->bPre)
        return;
    if (r3g_bXformDirty) {
        /* monde × vue, × projection ; normales : lignes de l'inverse transposée de la partie 3 × 3 de monde × vue
         * (vecteur ligne)
         * EN: world × view, × projection; normals: rows of the inverse transpose of the 3 × 3 part of world × view
         * (row
         * vector) */
        const float *m = r3g_a16_fWV;
        float c00, c01, c02, c10, c11, c12, c20, c21, c22, det, r;
        r3g_vMul(r3g_a16_fWV, g.a_16_fXform[R3REN_XF_WORLD], g.a_16_fXform[R3REN_XF_VIEW]);
        r3g_vMul(r3g_a16_fWVP, r3g_a16_fWV, g.a_16_fXform[R3REN_XF_PROJECTION]);
        c00 = m[5] * m[10] - m[6] * m[9]; c01 = m[6] * m[8] - m[4] * m[10]; c02 = m[4] * m[9] - m[5] * m[8];
        c10 = m[2] * m[9] - m[1] * m[10]; c11 = m[0] * m[10] - m[2] * m[8]; c12 = m[1] * m[8] - m[0] * m[9];
        c20 = m[1] * m[6] - m[2] * m[5]; c21 = m[2] * m[4] - m[0] * m[6]; c22 = m[0] * m[5] - m[1] * m[4];
        det = m[0] * c00 + m[1] * c01 + m[2] * c02;
        r = det != 0.0f ? 1.0f / det : 0.0f;
        {
            /* inverse(M)[i][j] = cofacteur[j][i] / det ; transposée : cofacteur[i][j] / det
             * EN: inverse(M)[i][j] = cofactor[j][i] / det; transpose: cofactor[i][j] / det */
            float a9[9] = {c00 * r, c01 * r, c02 * r, c10 * r, c11 * r, c12 * r, c20 * r, c21 * r, c22 * r};
            for (int i = 0; i < 3; i++) {
                r3g_a12_fNrm[4 * i] = a9[3 * i];
                r3g_a12_fNrm[4 * i + 1] = a9[3 * i + 1];
                r3g_a12_fNrm[4 * i + 2] = a9[3 * i + 2];
                r3g_a12_fNrm[4 * i + 3] = 0.0f;
            }
        }
        r3g_bXformDirty = 0;
    }
    r3g_vSetU(p_vBuf, v->pWVP, r3g_a16_fWVP, 16);
    r3g_vSetU(p_vBuf, v->pWV, r3g_a16_fWV, 16);
    r3g_vSetU(p_vBuf, v->pNrm, r3g_a12_fNrm, 12);
    if (k->bLight) {
        memcpy(a20_fMat, &g.stMaterial.stDiffuse, 16);
        memcpy(a20_fMat + 4, &g.stMaterial.stAmbient, 16);
        memcpy(a20_fMat + 8, &g.stMaterial.stSpecular, 12);
        a20_fMat[11] = g.stMaterial.fPower;
        memcpy(a20_fMat + 12, &g.stMaterial.stEmissive, 16);
        r3g_vColor(a20_fMat + 16, s->ulAmbient);
        r3g_vSetU(p_vBuf, v->pMat, a20_fMat, 20);
        if (v->pL != NULL && k->ucNbLights) {
            float a56_fL[8 * 28];
            const float *V = g.a_16_fXform[R3REN_XF_VIEW];
            int n = 0;
            for (int i = 0; i < R3REN_C_lMaxLights && n < k->ucNbLights; i++) {
                const R3REN_Light *L = &g.a_stLight[i];
                float *d = a56_fL + 28 * n, x, y, z, len;
                if (!g.a_bLightOn[i])
                    continue;
                memcpy(d, &L->stDiffuse, 16);
                memcpy(d + 4, &L->stSpecular, 16);
                memcpy(d + 8, &L->stAmbient, 16);
                for (int j = 0; j < 3; j++)    /* position dans l'espace caméra : (p, 1) × vue
                                                * EN: position in camera space: (p, 1) × view */
                    d[12 + j] = L->a3_fPosition[0] * V[j] + L->a3_fPosition[1] * V[4 + j] + L->a3_fPosition[2] * V[8 + j] + V[12 + j];
                d[15] = 1.0f;
                x = L->a3_fDirection[0] * V[0] + L->a3_fDirection[1] * V[4] + L->a3_fDirection[2] * V[8];
                y = L->a3_fDirection[0] * V[1] + L->a3_fDirection[1] * V[5] + L->a3_fDirection[2] * V[9];
                z = L->a3_fDirection[0] * V[2] + L->a3_fDirection[1] * V[6] + L->a3_fDirection[2] * V[10];
                len = sqrtf(x * x + y * y + z * z);
                len = len > 1e-12f ? 1.0f / len : 0.0f;
                if (L->eType == 3)             /* directionnelle : vers la lumière
                                                * EN: directional: toward the light */
                    len = -len;
                d[16] = x * len;
                d[17] = y * len;
                d[18] = z * len;
                d[19] = L->fRange > 0.0f ? L->fRange : 1e30f;
                d[20] = L->fAttenuation0;
                d[21] = L->fAttenuation1;
                d[22] = L->fAttenuation2;
                d[23] = 0.0f;
                d[24] = cosf(L->fTheta * 0.5f);
                d[25] = cosf(L->fPhi * 0.5f);
                d[26] = L->fFalloff;
                d[27] = 0.0f;
                n++;
            }
            r3g_vSetU(p_vBuf, v->pL, a56_fL, (unsigned)(28 * n));
        }
    }
}

static void r3g_vFragmentUniforms(const r3g_tdstFs *f)
{
    const R3REN_State *s = &g.stState;
    void *p_vBuf;
    float a4_f[4];
    if (f->pTF == NULL && f->pFogC == NULL && f->pFogP == NULL && f->pClip == NULL)
        return;
    if (r3g_lCheck(sceGxmReserveFragmentDefaultUniformBuffer(g.p_stContext, &p_vBuf), "uniformes de points") < 0)
        return;
    r3g_vColor(a4_f, s->ulTextureFactor);
    r3g_vSetU(p_vBuf, f->pTF, a4_f, 4);
    r3g_vColor(a4_f, s->ulFogColor);
    r3g_vSetU(p_vBuf, f->pFogC, a4_f, 4);
    a4_f[0] = s->fFogStart;
    a4_f[1] = s->fFogEnd;
    a4_f[2] = s->fFogDensity;
    a4_f[3] = (float)s->ucAlphaRef;
    r3g_vSetU(p_vBuf, f->pFogP, a4_f, 4);
    if (f->pClip != NULL) {   /* bande centrale gardée, comme le bord de l'écran 4:3 (dorsal Vulkan : découpe)
                               * EN: central band kept, like the edge of the 4:3 screen (Vulkan backend: clipping) */
        uint32_t tw, th;
        r3g_vTargetSize(&tw, &th);
        a4_f[0] = (float)(uint32_t)((float)tw * (1.0f - s->fScreenXScale) * 0.5f + 0.5f);
        a4_f[1] = (float)tw - a4_f[0];
        a4_f[2] = a4_f[3] = 0.0f;
        r3g_vSetU(p_vBuf, f->pClip, a4_f, 4);
    }
}


/* Texture de l'étage s, avec le filtrage et l'adressage de l'état
 * EN: Texture of stage s, with the filtering and addressing of the state */
static void r3g_vBindTexture(int s)
{
    const R3REN_Stage *st = &g.stState.a_stStage[s];
    r3g_tdstTexture *t = r3g_p_stTex(st->hTexture);
    SceGxmTexture stTex;
    SceGxmTextureAddrMode a2_e[2];
    r3g_tdstBound stNow;
    if (t == NULL || (t->bTarget && st->hTexture == g.hTarget) || (t->bExternal && t->p_ucData == NULL))
        t = r3g_p_stTex(g.hWhite);   /* cible en cours, ou image externe pas encore donnée : non lisible
                                      * EN: current target, or external image not yet given: not readable */
    memset(&stNow, 0, sizeof stNow);
    stNow.p_vTex = t;
    stNow.p_vData = t->p_ucData;
    stNow.stDesc = t->stTex;
    stNow.a6_uc[0] = st->eAddressU;
    stNow.a6_uc[1] = st->eAddressV;
    stNow.a6_uc[2] = st->eMagFilter;
    stNow.a6_uc[3] = st->eMinFilter;
    stNow.a6_uc[4] = st->eMipFilter;
    stNow.a6_uc[5] = t->ucLevels;
    if (memcmp(&stNow, &r3g_a4_stBound[s], sizeof stNow) == 0)
        return;
    r3g_a4_stBound[s] = stNow;
    stTex = t->stTex;
    if (t->ucLevels > 1 && st->eMipFilter == 0)
        /* D3DTEXF_NONE : niveau 0 seulement (le jeu ne remplit parfois que lui : textes en 2D). Le nombre de niveaux
         * de libgxm compte le niveau 0 : sceGxmTextureSetMipmapCount(0) ne le bornait pas, et une lettre un peu
         * réduite (960 × 544) lisait le niveau 1, vide ; même descripteur que les textures à un niveau.
         * EN: D3DTEXF_NONE: level 0 only (the game sometimes fills only that one: 2D text). libgxm's level count
         * includes
         * level 0: sceGxmTextureSetMipmapCount(0) did not limit it, and a slightly reduced letter (960 × 544) read
         * level 1, empty; same descriptor as single-level textures. */
        sceGxmTextureInitLinear(&stTex, t->p_ucData, r3g_eTexFormat(t->eFormat), t->ulWidth, t->ulHeight, 0);
    for (int i = 0; i < 2; i++) {
        uint8_t e = i ? st->eAddressV : st->eAddressU;
        a2_e[i] = e == 2 ? SCE_GXM_TEXTURE_ADDR_MIRROR : (e == 3 || e == 4) ? SCE_GXM_TEXTURE_ADDR_CLAMP
                : e == 5 ? SCE_GXM_TEXTURE_ADDR_MIRROR_CLAMP : SCE_GXM_TEXTURE_ADDR_REPEAT;
    }
    sceGxmTextureSetUAddrMode(&stTex, a2_e[0]);
    sceGxmTextureSetVAddrMode(&stTex, a2_e[1]);
    sceGxmTextureSetMagFilter(&stTex, st->eMagFilter >= 2 ? SCE_GXM_TEXTURE_FILTER_LINEAR : SCE_GXM_TEXTURE_FILTER_POINT);
    sceGxmTextureSetMinFilter(&stTex, st->eMinFilter >= 2 ? SCE_GXM_TEXTURE_FILTER_LINEAR : SCE_GXM_TEXTURE_FILTER_POINT);
    if (t->ucLevels > 1 && st->eMipFilter != 0)
        sceGxmTextureSetMipFilter(&stTex, st->eMipFilter >= 2 ? SCE_GXM_TEXTURE_MIP_FILTER_ENABLED
                                                               : SCE_GXM_TEXTURE_MIP_FILTER_DISABLED);
    r3g_lCheck(sceGxmSetFragmentTexture(g.p_stContext, (unsigned)s, &stTex), "texture");
}

/* ---- Dessin ---- | EN: ---- Drawing ---- */
static SceGxmPrimitiveType r3g_ePrim(uint32_t e)
{
    switch (e) {
    case 2: case 3: return SCE_GXM_PRIMITIVE_LINES;   /* bandes de lignes : converties en listes
                                                       * EN: line strips: converted to lists */
    case 5: return SCE_GXM_PRIMITIVE_TRIANGLE_STRIP;
    case 6: return SCE_GXM_PRIMITIVE_TRIANGLE_FAN;
    default: return SCE_GXM_PRIMITIVE_TRIANGLES;
    }
}

static uint32_t r3g_ulIndicesOfPrim(uint32_t ePrim, uint32_t n)
{
    switch (ePrim) {
    case 2: return 2 * n;
    case 3: return 2 * n;
    case 4: return 3 * n;
    default: return n + 2;
    }
}

/* Chronométrage des étapes d'un dessin (R3_GXM_TIMING=1, un dessin sur quatre ; microsecondes de
 * sceKernelGetProcessTimeLow, moyennées sur les dessins mesurés et rendues par la ligne de R3_RENDER_STATS)
 * EN: Timing of the steps of a draw (R3_GXM_TIMING=1, one draw in four; microseconds from
 * sceKernelGetProcessTimeLow, averaged over the measured draws and reported by the R3_RENDER_STATS line) */
enum { R3G_T_CLES, R3G_T_NUANCEURS, R3G_T_PROGRAMMES, R3G_T_SOMMETS, R3G_T_INDEX, R3G_T_ETAT, R3G_T_UNIFS_S, R3G_T_UNIFS_P, R3G_T_TEXTURES,
       R3G_T_DESSIN, R3G_T_NB };
static int r3g_iTiming = -1, r3g_bTimeThis;
static uint32_t r3g_ulTimeLast, r3g_ulTimedDraws, r3g_ulDrawCount;
static uint64_t r3g_a_ullTime[R3G_T_NB];
#define R3G_TICK(e)                                                                                                    \
    do {                                                                                                               \
        if (r3g_bTimeThis) {                                                                                           \
            uint32_t ulNow = sceKernelGetProcessTimeLow();                                                             \
            r3g_a_ullTime[e] += ulNow - r3g_ulTimeLast;                                                                \
            r3g_ulTimeLast = ulNow;                                                                                    \
        }                                                                                                              \
    } while (0)

static void r3g_vSubmitDraw(const R3REN_Draw *d);
void R3REN_Submit(const R3REN_Draw *d)
{
    if (r3g_iTiming < 0)
        r3g_iTiming = getenv("R3_GXM_TIMING") != NULL;
    r3g_bTimeThis = r3g_iTiming && (r3g_ulDrawCount++ & 3) == 0;
    if (r3g_bTimeThis) {
        r3g_ulTimedDraws++;
        r3g_ulTimeLast = sceKernelGetProcessTimeLow();
    }
    r3g_vSubmitDraw(d);
    r3g_bTimeThis = 0;
}

static void r3g_vSubmitDraw(const R3REN_Draw *d)
{
    const R3REN_State *s = &g.stState;
    const R3REN_VertexLayout *l = d->p_stLayout;
    R3G_VsKey vk;
    R3G_FsKey fk;
    r3g_tdstVs *v;
    r3g_tdstFs *f;
    SceGxmVertexProgram *p_stVp;
    SceGxmFragmentProgram *p_stFp;
    SceGxmBlendInfo stBlend;
    uint32_t ulNbStreams, ulNbIdx, a4_ulVp[4];
    const uint16_t *p_uwIdx;
    if (!g.bReady || d->ulPrimitiveCount == 0 || d->ulVertexCount == 0 || d->ePrimitive < 2 || d->ePrimitive > 6)
        return;                                /* points : taille non émulée (comme le dorsal Vulkan)
                                                * EN: points: size not emulated (like the Vulkan backend) */
    ulNbStreams = l->ucNbStreams ? l->ucNbStreams : 1;
    for (uint32_t i = 0; i < ulNbStreams; i++)
        if (l->a2_uwStride[i] == 0 || d->a2_pvStream[i] == NULL)
            return;
    if (d->p_uwIndices == NULL && d->ulFirstVertex + d->ulVertexCount > R3G_C_lMaxSeqIndex)
        return;
    r3g_vBeginScene();

    /* programmes | EN: programs */
    r3g_vKeys(l, &vk, &fk);
    R3G_TICK(R3G_T_CLES);
    v = r3g_p_stVs(&vk);
    f = v ? r3g_p_stFs(&fk) : NULL;
    if (f == NULL)
        return;
    R3G_TICK(R3G_T_NUANCEURS);
    memset(&stBlend, 0, sizeof stBlend);
    stBlend.colorMask = (uint8_t)(((s->ucColorWriteMask & 1) ? SCE_GXM_COLOR_MASK_R : 0) |
                                  ((s->ucColorWriteMask & 2) ? SCE_GXM_COLOR_MASK_G : 0) |
                                  ((s->ucColorWriteMask & 4) ? SCE_GXM_COLOR_MASK_B : 0) |
                                  ((s->ucColorWriteMask & 8) ? SCE_GXM_COLOR_MASK_A : 0));
    if (s->bBlend) {
        SceGxmBlendFunc eFunc = s->eBlendOp == 2 ? SCE_GXM_BLEND_FUNC_SUBTRACT : s->eBlendOp == 3
                              ? SCE_GXM_BLEND_FUNC_REVERSE_SUBTRACT : s->eBlendOp == 4 ? SCE_GXM_BLEND_FUNC_MIN
                              : s->eBlendOp == 5 ? SCE_GXM_BLEND_FUNC_MAX : SCE_GXM_BLEND_FUNC_ADD;
        stBlend.colorFunc = stBlend.alphaFunc = eFunc;
        stBlend.colorSrc = stBlend.alphaSrc = r3g_eBlend(s->eSrcBlend, 1);
        stBlend.colorDst = stBlend.alphaDst = r3g_eBlend(s->eSrcBlend >= 12 ? s->eSrcBlend : s->eDestBlend, 0);
    } else {
        stBlend.colorFunc = stBlend.alphaFunc = SCE_GXM_BLEND_FUNC_NONE;
        stBlend.colorSrc = stBlend.alphaSrc = SCE_GXM_BLEND_FACTOR_ONE;
        stBlend.colorDst = stBlend.alphaDst = SCE_GXM_BLEND_FACTOR_ZERO;
    }
    p_stVp = r3g_p_stVp(v, l);
    p_stFp = p_stVp ? r3g_p_stFp(f, v, &stBlend) : NULL;
    if (p_stFp == NULL)
        return;
    R3G_TICK(R3G_T_PROGRAMMES);

    /* sommets : ceux de ulFirstVertex à ulFirstVertex + ulVertexCount − 1, recopiés ; le flux pointe sur la place
     * qu'aurait le sommet 0, les index restent ceux du jeu
     * EN: vertices: those from ulFirstVertex to ulFirstVertex + ulVertexCount − 1, copied; the stream points to
     * where
     * vertex 0 would be, the indices remain those of the game */
    for (uint32_t i = 0; i < ulNbStreams; i++) {
        uint32_t ulStride = l->a2_uwStride[i], ulBytes = d->ulVertexCount * ulStride;
        const uint8_t *p_ucSrc = (const uint8_t *)d->a2_pvStream[i] + (size_t)d->ulFirstVertex * ulStride;
        const uint8_t *p = r3g_p_ucCached(d->a2_ulBufferId[i], d->a2_ulBufferVersion[i], p_ucSrc, p_ucSrc + ulBytes);
        if (p == NULL) {                       /* données passagères (ou hors cache) : anneau de l'image
                                                * EN: transient data (or outside the cache): frame ring */
            uint8_t *w = r3g_p_ucRing(0, ulBytes, 16);
            if (w == NULL)
                return;
            memcpy(w, p_ucSrc, ulBytes);
            g.ullCopiedBytes += ulBytes;
            p = w;
        }
        r3g_lCheck(sceGxmSetVertexStream(g.p_stContext, i, p - (size_t)d->ulFirstVertex * ulStride), "flux de sommets");
    }
    if (!g.bInScene) {                         /* un anneau a débordé : nouvelle scène, flux à reposer
                                                * EN: a ring overflowed: new scene, streams to set again */
        r3g_vSubmitDraw(d);
        return;
    }
    R3G_TICK(R3G_T_SOMMETS);

    /* index | EN: indices */
    ulNbIdx = d->p_uwIndices ? d->ulIndexCount : r3g_ulIndicesOfPrim(d->ePrimitive, d->ulPrimitiveCount);
    if (d->ePrimitive == 3) {                  /* bande de lignes → liste | EN: line strip → list */
        uint16_t *w = (uint16_t *)r3g_p_ucRing(1, 4 * d->ulPrimitiveCount, 4);
        if (w == NULL)
            return;
        for (uint32_t i = 0; i < d->ulPrimitiveCount; i++) {
            w[2 * i] = d->p_uwIndices ? d->p_uwIndices[i] : (uint16_t)(d->ulFirstVertex + i);
            w[2 * i + 1] = d->p_uwIndices ? d->p_uwIndices[i + 1] : (uint16_t)(d->ulFirstVertex + i + 1);
        }
        p_uwIdx = w;
        ulNbIdx = 2 * d->ulPrimitiveCount;
    } else if (d->p_uwIndices) {
        p_uwIdx = (const uint16_t *)r3g_p_ucCached(d->ulIndexBufferId, d->ulIndexBufferVersion,
                                                   (const uint8_t *)d->p_uwIndices,
                                                   (const uint8_t *)(d->p_uwIndices + ulNbIdx));
        if (p_uwIdx == NULL) {
            uint16_t *w = (uint16_t *)r3g_p_ucRing(1, 2 * ulNbIdx, 4);
            if (w == NULL)
                return;
            memcpy(w, d->p_uwIndices, 2 * ulNbIdx);
            g.ullCopiedBytes += 2u * ulNbIdx;
            p_uwIdx = w;
        }
    } else
        p_uwIdx = (const uint16_t *)r3g_p_ucBlock(&g.stSeqIndex) + d->ulFirstVertex;
    if (!g.bInScene) {
        r3g_vSubmitDraw(d);
        return;
    }
    R3G_TICK(R3G_T_INDEX);

    /* état fixe | EN: fixed state */
    r3g_vViewportRect(a4_ulVp);
    r3g_vApplyViewport(a4_ulVp, g.stViewport.fMinZ, g.stViewport.fMaxZ);
    r3g_vApplyFixed(s->bZTest ? s->eZFunc : 8, s->bZTest && s->bZWrite, s->eCullMode, s->eFillMode == 1 ? 1 : s->eFillMode == 2 ? 2 : 0,
                    s->bStencil ? s->eStencilFunc : 8, s->bStencil ? s->eStencilFail : 1, s->bStencil ? s->eStencilZFail : 1,
                    s->bStencil ? s->eStencilPass : 1, s->bStencil ? (uint8_t)s->ulStencilMask : 0xFF,
                    s->bStencil ? (uint8_t)s->ulStencilWriteMask : 0, s->bStencil ? (uint8_t)s->ulStencilRef : 0);
    g.stApplied.bValid = 1;
    r3g_vBind(p_stVp, p_stFp);
    R3G_TICK(R3G_T_ETAT);
    r3g_vVertexUniforms(v, &vk);
    R3G_TICK(R3G_T_UNIFS_S);
    r3g_vFragmentUniforms(f);
    R3G_TICK(R3G_T_UNIFS_P);
    for (int i = 0; i < 4; i++)
        if (fk.ucTexOut & (1 << i))
            r3g_vBindTexture(i);
    R3G_TICK(R3G_T_TEXTURES);
    r3g_lCheck(sceGxmDraw(g.p_stContext, r3g_ePrim(d->ePrimitive), SCE_GXM_INDEX_FORMAT_U16, p_uwIdx, ulNbIdx), "dessin");
    R3G_TICK(R3G_T_DESSIN);
    g.stStats.ullDraws++;
    g.stStats.ullPrimitives += d->ulPrimitiveCount;
}

void R3REN_Clear(uint32_t ulFlags, uint32_t ulColor, float fZ, uint32_t ulStencil, uint32_t ulNbRects,
                 const int32_t *a4_lRects)
{
    uint32_t tw, th, a4_ulFull[4];
    float a4_f[4];
    void *p_vBuf;
    if (!g.bReady || !(ulFlags & 7u) || g.p_stClearVp == NULL)
        return;
    r3g_vBeginScene();
    r3g_vTargetSize(&tw, &th);
    a4_ulFull[0] = a4_ulFull[1] = 0;
    a4_ulFull[2] = tw;
    a4_ulFull[3] = th;
    r3g_vApplyViewport(a4_ulFull, 0.0f, 1.0f);
    r3g_vApplyFixed((ulFlags & 2u) ? 8 : 8, (ulFlags & 2u) ? 1 : 0, 1, 0, 8, 1, 1, (ulFlags & 4u) ? 3 : 1, 0xFF,
                    (ulFlags & 4u) ? 0xFF : 0, (uint8_t)ulStencil);
    g.stApplied.bValid = 1;
    r3g_vBind(g.p_stClearVp, g.a2_p_stClearFp[(ulFlags & 1u) ? 1 : 0]);
    for (uint32_t i = 0; i < (ulNbRects ? ulNbRects : 1u); i++) {
        int32_t x0 = 0, y0 = 0, x1 = (int32_t)tw, y1 = (int32_t)th;
        float *p;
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
        p = (float *)r3g_p_ucRing(0, 32, 16);
        if (p == NULL || !g.bInScene)
            return;
        /* coordonnées normalisées (y vers le haut) des coins du rectangle
         * EN: normalized coordinates (y upward) of the rectangle corners */
        p[0] = 2.0f * x0 / tw - 1.0f; p[1] = 1.0f - 2.0f * y0 / th;
        p[2] = 2.0f * x1 / tw - 1.0f; p[3] = p[1];
        p[4] = p[0];                  p[5] = 1.0f - 2.0f * y1 / th;
        p[6] = p[2];                  p[7] = p[5];
        sceGxmSetVertexStream(g.p_stContext, 0, p);
        if (sceGxmReserveVertexDefaultUniformBuffer(g.p_stContext, &p_vBuf) >= 0) {
            a4_f[0] = fZ;
            a4_f[1] = a4_f[2] = a4_f[3] = 0.0f;
            sceGxmSetUniformDataF(p_vBuf, sceGxmProgramFindParameterByName(g.p_stClearVs->p_stProgram, "uClear"), 0, 4, a4_f);
        }
        if ((ulFlags & 1u) && sceGxmReserveFragmentDefaultUniformBuffer(g.p_stContext, &p_vBuf) >= 0) {
            r3g_vColor(a4_f, ulColor);
            sceGxmSetUniformDataF(p_vBuf, sceGxmProgramFindParameterByName(g.p_stClearFs->p_stProgram, "uColor"), 0, 4, a4_f);
        }
        sceGxmDraw(g.p_stContext, SCE_GXM_PRIMITIVE_TRIANGLE_STRIP, SCE_GXM_INDEX_FORMAT_U16, r3g_p_ucBlock(&g.stSeqIndex), 4);
    }
    g.stStats.ullClears++;
}

/* ---- Images ---- | EN: ---- Frames ---- */
static void r3g_vDisplayCallback(const void *p_vData)
{
    const r3g_tdstDisplayData *p = p_vData;
    SceDisplayFrameBuf stFb;
    memset(&stFb, 0, sizeof stFb);
    stFb.size = sizeof stFb;
    stFb.base = p->p_vAddr;
    stFb.pitch = R3G_C_lDisplayStride;
    stFb.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
    stFb.width = R3G_C_lDisplayW;
    stFb.height = R3G_C_lDisplayH;
    sceDisplaySetFrameBuf(&stFb, SCE_DISPLAY_SETBUF_NEXTFRAME);
    if (g.bVsync)
        sceDisplayWaitVblankStart();
}

void R3REN_BeginFrame(void) {}

static void r3g_vStatsTick(void)
{
    double t;
    uint32_t ulCompiled, ulCached;
    double dMs;
    if (!g.bStatsOn || g.stStats.ullFrames % 300 != 0)
        return;
    t = (double)R3SYS_TimeMonotonicUs() / 1e6;
    R3G_vCompileStats(&ulCompiled, &ulCached, &dMs);
    if (g.dLastStatTime > 0.0)
        fprintf(stderr, "[gxm] image %llu : %.1f images/s, %.1f scènes/image, %llu dessins, %llu programmes ; "
                        "nuanceurs %u compilés (%.0f ms), %u du cache ; anneaux au plus haut sommets %u Ko, index %u Ko, "
                        "%u débordements, %u échecs de libgxm ; sommets et index par image : %.0f Ko copiés, %.0f Ko du cache ; mémoire vidéo %.1f / %.1f Mo, principale %.1f / %.1f Mo\n",
                (unsigned long long)g.stStats.ullFrames,
                (double)(g.stStats.ullFrames - g.ullLastStatFrames) / (t - g.dLastStatTime),
                (double)g.ulScenes / (double)(g.stStats.ullFrames - g.ullLastStatFrames),
                (unsigned long long)g.stStats.ullDraws, (unsigned long long)g.stStats.ullPipelines, ulCompiled, dMs,
                ulCached, g.ulVertexPeak >> 10, g.ulIndexPeak >> 10, g.ulOverflows, g.ulGxmErrors,
                (double)g.ullCopiedBytes / 1024.0 / (double)(g.stStats.ullFrames - g.ullLastStatFrames),
                (double)g.ullCachedBytes / 1024.0 / (double)(g.stStats.ullFrames - g.ullLastStatFrames),
                g.a_stPool[0].ulUsed / 1048576.0, g.a_stPool[0].ulSize / 1048576.0,
                g.a_stPool[1].ulUsed / 1048576.0, g.a_stPool[1].ulSize / 1048576.0);
    g.ulScenes = 0;
    g.dLastStatTime = t;
    g.ullLastStatFrames = g.stStats.ullFrames;
    g.ullCopiedBytes = g.ullCachedBytes = 0;
    if (r3g_iTiming > 0 && r3g_ulTimedDraws > 0) {
        double n = (double)r3g_ulTimedDraws;
        fprintf(stderr, "[gxm] µs par dessin (%u mesurés) : clés %.1f, nuanceurs %.1f, programmes %.1f, sommets %.1f, "
                        "index %.1f, état %.1f, uniformes sommets %.1f, points %.1f, textures %.1f, dessin %.1f\n",
                (unsigned)r3g_ulTimedDraws, r3g_a_ullTime[0] / n, r3g_a_ullTime[1] / n, r3g_a_ullTime[2] / n,
                r3g_a_ullTime[3] / n, r3g_a_ullTime[4] / n, r3g_a_ullTime[5] / n, r3g_a_ullTime[6] / n,
                r3g_a_ullTime[7] / n, r3g_a_ullTime[8] / n, r3g_a_ullTime[9] / n);
        memset(r3g_a_ullTime, 0, sizeof r3g_a_ullTime);
        r3g_ulTimedDraws = 0;
    }
}

void R3REN_Present(void)
{
    SceGxmNotification stNotify;
    r3g_tdstDisplayData stData;
    uint32_t ulSlot;
    if (!g.bReady)
        return;
    R3PROF_Begin(R3PROF_PRESENTATION);
    if (g.hTarget != 0)
        R3REN_SetRenderTarget(0);
    r3g_vBeginScene();                         /* une image sans dessin s'affiche aussi
                                                * EN: a frame without draws is displayed too */
    ulSlot = (uint32_t)(g.ullFrame % R3G_C_lBuffers);
    stNotify.address = &g.p_ulNotify[ulSlot];
    stNotify.value = (unsigned)(g.ullFrame + 1);
    r3g_vEndScene(&stNotify);
    sceGxmPadHeartbeat(&g.a3_stDisplaySurface[g.ulBack], g.a3_p_stSync[g.ulBack]);
    stData.p_vAddr = g.a3_p_vDisplay[g.ulBack];
    sceGxmDisplayQueueAddEntry(g.a3_p_stSync[g.ulFront], g.a3_p_stSync[g.ulBack], &stData);
    g.ulFront = g.ulBack;
    g.ulBack = (g.ulBack + 1) % R3G_C_lBuffers;
    g.ullFrame++;
    g.stStats.ullFrames++;
    /* le segment des anneaux de l'image qui commence a servi trois images plus tôt : attendre que le GPU l'ait fini
     * EN: the ring segment of the frame that begins was used three frames earlier: wait for the GPU to be done with
     * it */
    if (g.ullFrame >= R3G_C_lBuffers) {
        SceGxmNotification stWait;
        ulSlot = (uint32_t)(g.ullFrame % R3G_C_lBuffers);
        stWait.address = &g.p_ulNotify[ulSlot];
        stWait.value = (unsigned)(g.ullFrame - R3G_C_lBuffers + 1);
        sceGxmNotificationWait(&stWait);
        r3g_vCollect(g.ullFrame - R3G_C_lBuffers + 1);
    }
    g.ulVertexUsed = g.ulIndexUsed = 0;
    R3PROF_End(R3PROF_PRESENTATION);
    r3g_vStatsTick();
}

int R3REN_ReadBackbuffer(void *p_vPixels, uint32_t ulPitch, uint32_t ulWidth, uint32_t ulHeight)
{
    const uint8_t *p_ucSrc;
    if (!g.bReady || ulWidth != g.ulWidth || ulHeight != g.ulHeight)
        return 0;
    r3g_vEndScene(NULL);
    sceGxmFinish(g.p_stContext);
    p_ucSrc = g.a3_p_vDisplay[g.ulFront];
    for (uint32_t y = 0; y < ulHeight; y++) {
        const uint8_t *s = p_ucSrc + (size_t)y * R3G_C_lDisplayStride * 4;
        uint8_t *d = (uint8_t *)p_vPixels + (size_t)y * ulPitch;
        for (uint32_t x = 0; x < ulWidth; x++) {   /* R, G, B, A → B, G, R, A */
            d[4 * x] = s[4 * x + 2];
            d[4 * x + 1] = s[4 * x + 1];
            d[4 * x + 2] = s[4 * x];
            d[4 * x + 3] = s[4 * x + 3];
        }
    }
    return 1;
}

void R3REN_GetStats(R3REN_Stats *p_stStats)
{
    *p_stStats = g.stStats;
    p_stStats->ullImageBytes = g.ullTexBytes + R3G_C_lBuffers * (uint64_t)R3G_C_lDisplayStride * R3G_C_lDisplayH * 4 +
                               g.stDepthData.ulSize;
    p_stStats->ullBufferBytes = g.stVertexRing.ulSize + g.stIndexRing.ulSize + g.stSeqIndex.ulSize;
}

/* ---- Démarrage ---- | EN: ---- Startup ---- */
static void *r3g_p_vPatcherHostAlloc(void *p_vUser, SceSize ulSize)
{
    (void)p_vUser;
    return malloc(ulSize);
}
static void r3g_vPatcherHostFree(void *p_vUser, void *p_vMem)
{
    (void)p_vUser;
    free(p_vMem);
}

static int r3g_bInitContext(void)
{
    SceGxmInitializeParams stInit;
    SceGxmContextParams stCtx;
    int lErr;
    SceUID uid;
    unsigned ulUsseOffset;
    void *p_vVdm, *p_vVertex, *p_vFragment, *p_vUsse;
    memset(&stInit, 0, sizeof stInit);
    stInit.flags = 0;
    stInit.displayQueueMaxPendingCount = R3G_C_lBuffers - 1;
    stInit.displayQueueCallback = r3g_vDisplayCallback;
    stInit.displayQueueCallbackDataSize = sizeof(r3g_tdstDisplayData);
    stInit.parameterBufferSize = SCE_GXM_DEFAULT_PARAMETER_BUFFER_SIZE;
    if ((lErr = sceGxmInitialize(&stInit)) < 0) {
        SceKernelFreeMemorySizeInfo stFree;

        stFree.size = sizeof stFree;
        sceKernelGetFreeMemorySize(&stFree);
        fprintf(stderr, "[gxm] sceGxmInitialize a échoué (0x%08x) ; libre : principale %d Ko, cdram %d Ko, phycont %d Ko\n",
                (unsigned)lErr, stFree.size_user >> 10, stFree.size_cdram >> 10, stFree.size_phycont >> 10);
        return 0;
    }
    p_vVdm = r3g_p_vMemBlock(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, SCE_GXM_DEFAULT_VDM_RING_BUFFER_SIZE,
                             SCE_GXM_MEMORY_ATTRIB_READ, &uid);
    p_vVertex = r3g_p_vMemBlock(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 4u << 20, SCE_GXM_MEMORY_ATTRIB_READ, &uid);
    p_vFragment = r3g_p_vMemBlock(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 1u << 20, SCE_GXM_MEMORY_ATTRIB_READ, &uid);
    p_vUsse = r3g_p_vMemBlock(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, SCE_GXM_DEFAULT_FRAGMENT_USSE_RING_BUFFER_SIZE, 0, &uid);
    if (!p_vVdm || !p_vVertex || !p_vFragment || !p_vUsse ||
        sceGxmMapFragmentUsseMemory(p_vUsse, SCE_GXM_DEFAULT_FRAGMENT_USSE_RING_BUFFER_SIZE, &ulUsseOffset) < 0)
        return 0;
    memset(&stCtx, 0, sizeof stCtx);
    stCtx.hostMem = malloc(SCE_GXM_MINIMUM_CONTEXT_HOST_MEM_SIZE);
    stCtx.hostMemSize = SCE_GXM_MINIMUM_CONTEXT_HOST_MEM_SIZE;
    stCtx.vdmRingBufferMem = p_vVdm;
    stCtx.vdmRingBufferMemSize = SCE_GXM_DEFAULT_VDM_RING_BUFFER_SIZE;
    stCtx.vertexRingBufferMem = p_vVertex;
    stCtx.vertexRingBufferMemSize = 4u << 20;
    stCtx.fragmentRingBufferMem = p_vFragment;
    stCtx.fragmentRingBufferMemSize = 1u << 20;
    stCtx.fragmentUsseRingBufferMem = p_vUsse;
    stCtx.fragmentUsseRingBufferMemSize = SCE_GXM_DEFAULT_FRAGMENT_USSE_RING_BUFFER_SIZE;
    stCtx.fragmentUsseRingBufferOffset = ulUsseOffset;
    if (sceGxmCreateContext(&stCtx, &g.p_stContext) < 0) {
        fprintf(stderr, "[gxm] sceGxmCreateContext a échoué\n");
        return 0;
    }
    return 1;
}

static int r3g_bInitPatcher(void)
{
    SceGxmShaderPatcherParams stParams;
    SceUID uid;
    unsigned ulVOff, ulFOff;
    const uint32_t ulBuf = 1u << 20, ulUsse = 1u << 20;
    void *p_vBuf = r3g_p_vMemBlock(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, ulBuf, SCE_GXM_MEMORY_ATTRIB_READ, &uid);
    void *p_vVUsse = r3g_p_vMemBlock(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, ulUsse, 0, &uid);
    void *p_vFUsse = r3g_p_vMemBlock(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, ulUsse, 0, &uid);
    if (!p_vBuf || !p_vVUsse || !p_vFUsse || sceGxmMapVertexUsseMemory(p_vVUsse, ulUsse, &ulVOff) < 0 ||
        sceGxmMapFragmentUsseMemory(p_vFUsse, ulUsse, &ulFOff) < 0)
        return 0;
    memset(&stParams, 0, sizeof stParams);
    stParams.hostAllocCallback = r3g_p_vPatcherHostAlloc;
    stParams.hostFreeCallback = r3g_vPatcherHostFree;
    stParams.bufferMem = p_vBuf;
    stParams.bufferMemSize = ulBuf;
    stParams.vertexUsseMem = p_vVUsse;
    stParams.vertexUsseMemSize = ulUsse;
    stParams.vertexUsseOffset = ulVOff;
    stParams.fragmentUsseMem = p_vFUsse;
    stParams.fragmentUsseMemSize = ulUsse;
    stParams.fragmentUsseOffset = ulFOff;
    return sceGxmShaderPatcherCreate(&stParams, &g.p_stPatcher) >= 0;
}

/* Nuanceurs d'effacement : un sommet de 2 flottants, couleur écrite ou non
 * EN: Clear shaders: a vertex of 2 floats, color written or not */
static int r3g_bInitClear(void)
{
    SceGxmVertexAttribute stAttr;
    SceGxmVertexStream stStream;
    SceGxmBlendInfo stBlend;
    static r3g_tdstVs stVs;
    static r3g_tdstFs stFs;
    if (!r3g_bRegister(R3G_szClearVertex, strlen(R3G_szClearVertex), 0, &stVs.id, &stVs.p_stProgram) ||
        !r3g_bRegister(R3G_szClearFragment, strlen(R3G_szClearFragment), 1, &stFs.id, &stFs.p_stProgram))
        return 0;
    g.p_stClearVs = &stVs;
    g.p_stClearFs = &stFs;
    stAttr.streamIndex = 0;
    stAttr.offset = 0;
    stAttr.format = SCE_GXM_ATTRIBUTE_FORMAT_F32;
    stAttr.componentCount = 2;
    stAttr.regIndex = (uint16_t)sceGxmProgramParameterGetResourceIndex(sceGxmProgramFindParameterByName(stVs.p_stProgram, "aPos"));
    stStream.stride = 8;
    stStream.indexSource = SCE_GXM_INDEX_SOURCE_INDEX_16BIT;
    if (sceGxmShaderPatcherCreateVertexProgram(g.p_stPatcher, stVs.id, &stAttr, 1, &stStream, 1, &g.p_stClearVp) < 0)
        return 0;
    memset(&stBlend, 0, sizeof stBlend);
    stBlend.colorFunc = stBlend.alphaFunc = SCE_GXM_BLEND_FUNC_NONE;
    stBlend.colorSrc = stBlend.alphaSrc = SCE_GXM_BLEND_FACTOR_ONE;
    stBlend.colorDst = stBlend.alphaDst = SCE_GXM_BLEND_FACTOR_ZERO;
    for (int i = 0; i < 2; i++) {
        stBlend.colorMask = i ? SCE_GXM_COLOR_MASK_ALL : SCE_GXM_COLOR_MASK_NONE;
        if (sceGxmShaderPatcherCreateFragmentProgram(g.p_stPatcher, stFs.id, SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4,
                                                     SCE_GXM_MULTISAMPLE_NONE, &stBlend, stVs.p_stProgram,
                                                     &g.a2_p_stClearFp[i]) < 0)
            return 0;
    }
    return 1;
}

int R3REN_Init(void *p_vHostWindow, uint32_t ulWidth, uint32_t ulHeight, int bFullScreen)
{
    (void)p_vHostWindow;
    (void)bFullScreen;
    memset(&g, 0, sizeof g);
    g.bVsync = getenv("R3_GXM_NOVSYNC") == NULL;
    g.bNoMips = getenv("R3_GXM_NOMIPS") != NULL;
    g.bCullSwap = getenv("R3_GXM_CULL_SWAP") != NULL;
    g.bStatsOn = getenv("R3_RENDER_STATS") != NULL;
    if (ulWidth != R3G_C_lDisplayW || ulHeight != R3G_C_lDisplayH)
        fprintf(stderr, "[gxm] tampon arrière %ux%u : l'écran est de 960x544, l'image est posée en haut à gauche\n",
                ulWidth, ulHeight);
    g.ulWidth = ulWidth < R3G_C_lDisplayW ? ulWidth : R3G_C_lDisplayW;
    g.ulHeight = ulHeight < R3G_C_lDisplayH ? ulHeight : R3G_C_lDisplayH;
    if (!r3g_bInitContext() || !r3g_bInitPatcher())
        return 0;
    if (!r3g_bPoolInit(&g.a_stPool[R3G_POOL_CDRAM], SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, R3G_C_ulCdramPool) ||
        !r3g_bPoolInit(&g.a_stPool[R3G_POOL_MAIN], SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE,
                       R3G_C_ulMainPool + R3G_C_lBuffers * (R3G_C_ulVertexSeg + R3G_C_ulIndexSeg) + (256u << 10))) {
        fprintf(stderr, "[gxm] mémoire du GPU insuffisante\n");
        return 0;
    }
    /* anneaux (mémoire principale) et index 0, 1, 2… pour les dessins sans index
     * EN: rings (main memory) and indices 0, 1, 2… for draws without indices */
    if (!r3g_bAlloc(&g.stVertexRing, R3G_C_lBuffers * R3G_C_ulVertexSeg, 256, 0) ||
        !r3g_bAlloc(&g.stIndexRing, R3G_C_lBuffers * R3G_C_ulIndexSeg, 256, 0) ||
        !r3g_bAlloc(&g.stSeqIndex, 2 * R3G_C_lMaxSeqIndex, 256, 0))
        return 0;
    for (uint32_t i = 0; i < R3G_C_lMaxSeqIndex; i++)
        ((uint16_t *)r3g_p_ucBlock(&g.stSeqIndex))[i] = (uint16_t)i;
    /* affichage | EN: display */
    g.p_stMainRt = r3g_p_stRenderTarget(g.ulWidth, g.ulHeight);
    for (int i = 0; i < R3G_C_lBuffers; i++) {
        g.a3_p_vDisplay[i] = r3g_p_vMemBlock(SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,
                                             R3G_C_lDisplayStride * R3G_C_lDisplayH * 4, SCE_GXM_MEMORY_ATTRIB_RW,
                                             &g.a3_uidDisplay[i]);
        if (g.a3_p_vDisplay[i] == NULL || sceGxmSyncObjectCreate(&g.a3_p_stSync[i]) < 0)
            return 0;
        memset(g.a3_p_vDisplay[i], 0, R3G_C_lDisplayStride * R3G_C_lDisplayH * 4);
        sceGxmColorSurfaceInit(&g.a3_stDisplaySurface[i], SCE_GXM_COLOR_FORMAT_A8B8G8R8, SCE_GXM_COLOR_SURFACE_LINEAR,
                               SCE_GXM_COLOR_SURFACE_SCALE_NONE, SCE_GXM_OUTPUT_REGISTER_SIZE_32BIT, g.ulWidth,
                               g.ulHeight, R3G_C_lDisplayStride, g.a3_p_vDisplay[i]);
    }
    if (g.p_stMainRt == NULL || !r3g_bDepthSurface(&g.stDepth, &g.stDepthData, g.ulWidth, g.ulHeight))
        return 0;
    g.ulFront = R3G_C_lBuffers - 1;
    g.ulBack = 0;
    g.p_ulNotify = sceGxmGetNotificationRegion();
    for (int i = 0; i < R3G_C_lBuffers; i++)
        g.p_ulNotify[i] = 0;
    g.bReady = 1;
    if (!r3g_bInitClear())
        fprintf(stderr, "[gxm] nuanceurs d'effacement indisponibles : les effacements seront sautés\n");
    {
        static const uint32_t ulWhite = 0xFFFFFFFFu;
        g.hWhite = R3REN_TextureCreate(1, 1, 1, 0);
        R3REN_TextureUpdate(g.hWhite, 0, 0, 0, 1, 1, &ulWhite, 4);
    }
    fprintf(stderr, "[gxm] prêt : %ux%u, mémoire vidéo %u Mo, principale %u Mo\n", g.ulWidth, g.ulHeight,
            R3G_C_ulCdramPool >> 20, g.a_stPool[1].ulSize >> 20);
    return 1;
}

void R3REN_Shutdown(void)
{
    if (!g.bReady)
        return;
    r3g_vEndScene(NULL);
    sceGxmFinish(g.p_stContext);
    sceGxmDisplayQueueFinish();
    g.bReady = 0;
    /* le reste (mémoire, contexte) est rendu au système à la fin du processus
     * EN: the rest (memory, context) is returned to the system at the end of the process */
}
