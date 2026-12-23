/*
 * port/render/common/r3_render_mt.c — fil de rendu : la couche de rendu (r3_render.h) devant un dorsal renommé en
 * R3RENB_… (r3_render_backend.h). Construite seulement avec R3_RENDER_MT_BUILD=1 (PS Vita).
 *
 * Mode multifil (par défaut ; R3_RENDER_MT=0 l'arrête, R3RENMT_vSetEnabled) : le fil du jeu enregistre ses appels dans un tampon de
 * commandes ; à R3REN_Present, le tampon passe au fil de rendu, qui l'exécute sur le dorsal pendant que le jeu
 * prépare l'image suivante (une image d'avance au plus). Sur la Vita, le jeu n'occupe qu'un cœur sur trois : la
 * traduction des dessins et libgxm (~7 ms par image au banc Wood_10) passent sur un autre.
 * Mode direct (R3_RENDER_MT=0) : chaque appel est exécuté tout de suite, comme sans cette couche.
 *
 * Données : tout ce que le jeu peut réécrire avant l'exécution est copié dans le tampon de commandes (état, matrices,
 * disposition des sommets, rectangles, points des textures, sommets et index transitoires ou de tampons réécrits
 * depuis moins de 2 images) ; les tampons stables sont lus sur place (R3REN_Finish avant de libérer leur mémoire).
 * Poignées de texture : attribuées ici, traduites à l'exécution en poignées du dorsal.
 * Appels synchrones (R3REN_ReadBackbuffer, R3REN_Finish, R3REN_Shutdown, changement de mode) : le fil de rendu
 * termine d'abord tout ce qui est enregistré.
 *
 * EN: port/render/common/r3_render_mt.c — render thread: the render layer (r3_render.h) in front of a backend
 * renamed to R3RENB_… (r3_render_backend.h). Built only with R3_RENDER_MT_BUILD=1 (PS Vita).
 *
 * Multithreaded mode (default; R3_RENDER_MT=0 stops it, R3RENMT_vSetEnabled): the game thread records its calls
 * into a command buffer; at R3REN_Present, the buffer goes to the render thread, which executes it on the
 * backend while the game prepares the next frame (at most one frame ahead). On the Vita, the game only occupies
 * one core out of three: draw translation and libgxm (~7 ms per frame on the Wood_10 bench) move to another.
 * Direct mode (R3_RENDER_MT=0): each call is executed right away, as without this layer.
 *
 * Data: everything the game may rewrite before execution is copied into the command buffer (state, matrices,
 * vertex layout, rectangles, texture pixels, transient vertices and indices or those of buffers rewritten less
 * than 2 frames ago); stable buffers are read in place (R3REN_Finish before freeing their memory).
 * Texture handles: assigned here, translated at execution into backend handles.
 * Synchronous calls (R3REN_ReadBackbuffer, R3REN_Finish, R3REN_Shutdown, mode change): the render thread first
 * finishes everything recorded.
 */
#ifdef R3_RENDER_MT_BUILD
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../r3_render.h"
#include "../../sys/r3_sys.h"
#define R3_RENDER_BACKEND_PROTOTYPES
#include "r3_render_backend.h"

/* ---- Poignées ---- | EN: ---- Handles ---- */
#define R3RM_C_ulMaxHandles 65536u              /* table fixe : lue par le fil de rendu pendant que le jeu attribue
                                                 * EN: fixed table: read by the render thread while the game assigns */
static R3REN_Texture r3rm_a_hBackend[R3RM_C_ulMaxHandles];   /* poignée de la couche → poignée du dorsal
                                                              * EN: layer handle → backend handle */
static uint8_t r3rm_a_ucBpp[R3RM_C_ulMaxHandles];            /* octets par point (copie des mises à jour)
                                                              * EN: bytes per pixel (copy of updates) */
static uint32_t r3rm_a_ulFree[R3RM_C_ulMaxHandles];
static uint32_t r3rm_ulNbFree, r3rm_ulNextHandle = 1;

static uint32_t r3rm_ulNewHandle(void)
{
    if (r3rm_ulNbFree > 0)
        return r3rm_a_ulFree[--r3rm_ulNbFree];
    return r3rm_ulNextHandle < R3RM_C_ulMaxHandles ? r3rm_ulNextHandle++ : 0;
}
static R3REN_Texture r3rm_hB(R3REN_Texture h) { return h < R3RM_C_ulMaxHandles ? r3rm_a_hBackend[h] : 0; }

/* ---- Tampons de commandes ---- | EN: ---- Command buffers ---- */
enum {
    R3RM_SETSTATE = 1, R3RM_SETXFORM, R3RM_SETVP, R3RM_SETLIGHT, R3RM_SETMAT, R3RM_SETRT, R3RM_CLEAR, R3RM_SUBMIT,
    R3RM_TEXCREATE, R3RM_TEXUPDATE, R3RM_TEXDESTROY, R3RM_TEXEXT, R3RM_BEGINFRAME, R3RM_PRESENT
};
typedef struct r3rm_tdstCmd { uint32_t ulTag, ulSize; } r3rm_tdstCmd;   /* suivi de ulSize octets
                                                                         * EN: followed by ulSize bytes */
typedef struct r3rm_tdstArena { uint8_t *p; size_t ulUsed, ulCap; } r3rm_tdstArena;

static r3rm_tdstArena r3rm_a2_stArena[2];
static int r3rm_iRec;                            /* tampon en cours d'enregistrement | EN: buffer being recorded */
static int r3rm_bEnabled, r3rm_bStarted;
static R3SYS_Mutex *r3rm_p_stLock;
static R3SYS_Cond *r3rm_p_stCond;
static volatile int r3rm_iPending = -1;          /* tampon confié au fil de rendu (-1 : aucun)
                                                  * EN: buffer handed to the render thread (-1: none) */
static volatile int r3rm_bStop, r3rm_bStopped;
static volatile uint32_t r3rm_ulBusyTag;          /* commande en cours dans le fil de rendu (mise au point)
                                                   * EN: command in progress in the render thread (debugging) */
static volatile int r3rm_iPinWanted, r3rm_iPinDone;        /* cœurs fixés (jeu 0, rendu 1) : voulu, appliqué au fil de rendu
                                                            * EN: pinned cores (game 0, render 1): wanted, applied to
                                                            * the render thread */

static void *r3rm_p_vAlloc(size_t ulSize)
{
    r3rm_tdstArena *a = &r3rm_a2_stArena[r3rm_iRec];
    size_t ulNeed = (a->ulUsed + ulSize + 7u) & ~(size_t)7u;
    void *p;
    if (ulNeed > a->ulCap) {
        size_t ulCap = a->ulCap ? a->ulCap : (1u << 20);
        uint8_t *p_ucNew;
        while (ulCap < ulNeed)
            ulCap *= 2;
        p_ucNew = realloc(a->p, ulCap);
        if (p_ucNew == NULL) {
            fprintf(stderr, "[render mt] %u KB command buffer refused\n", (unsigned)(ulCap >> 10));
            abort();
        }
        a->p = p_ucNew;
        a->ulCap = ulCap;
    }
    p = a->p + a->ulUsed;
    a->ulUsed = ulNeed;
    return p;
}

/* Commande de ulSize octets de données, réservée d'un seul bloc (en-tête de 8 octets, puis les données) : rend
 * l'adresse des données, valable jusqu'à la réservation suivante (le tampon peut être réalloué)
 * EN: Command with ulSize bytes of data, reserved as a single block (8-byte header, then the data): returns the
 * address of the data, valid until the next reservation (the buffer may be reallocated) */
static void *r3rm_p_vCmd(uint32_t ulTag, size_t ulSize)
{
    r3rm_tdstCmd *c = r3rm_p_vAlloc(sizeof *c + ulSize);
    c->ulTag = ulTag;
    c->ulSize = (uint32_t)ulSize;
    return c + 1;
}

/* ---- Exécution (fil de rendu, ou fil du jeu en mode direct) ----
 * EN: ---- Execution (render thread, or game thread in direct mode) ---- */
typedef struct r3rm_tdstTexUpdate { R3REN_Texture h; uint32_t ulLevel, ulX, ulY, ulW, ulH, ulPitch; } r3rm_tdstTexUpdate;
typedef struct r3rm_tdstTexCreate { R3REN_Texture h; uint32_t ulW, ulH, ulLevels, ulFlags; } r3rm_tdstTexCreate;
typedef struct r3rm_tdstClear { uint32_t ulFlags, ulColor, ulStencil, ulNbRects; float fZ; } r3rm_tdstClear;
/* Dessin : données copiées à la suite de la commande, repérées par leur décalage (0 : lues sur place)
 * EN: Draw: data copied after the command, located by their offset (0: read in place) */
typedef struct r3rm_tdstSubmit {
    R3REN_Draw stDraw;
    R3REN_VertexLayout stLayout;
    uint32_t a2_ulStreamOff[2], ulIndexOff;
} r3rm_tdstSubmit;

static void r3rm_vState(const R3REN_State *p_stIn)
{
    R3REN_State st = *p_stIn;
    for (int i = 0; i < R3REN_C_lMaxStages; i++)
        st.a_stStage[i].hTexture = r3rm_hB(st.a_stStage[i].hTexture);
    R3RENB_SetState(&st);
}

static void r3rm_vReplay(r3rm_tdstArena *a)
{
    size_t o = 0;
    while (o < a->ulUsed) {
        r3rm_tdstCmd *c = (r3rm_tdstCmd *)(a->p + o);
        uint8_t *d = (uint8_t *)(c + 1);
        r3rm_ulBusyTag = c->ulTag;
        switch (c->ulTag) {
        case R3RM_SETSTATE: r3rm_vState((const R3REN_State *)d); break;
        case R3RM_SETXFORM: R3RENB_SetTransform(*(const uint32_t *)d, (const float *)(d + 8)); break;
        case R3RM_SETVP: R3RENB_SetViewport((const R3REN_Viewport *)d); break;
        case R3RM_SETLIGHT: {
            uint32_t ulIndex = ((const uint32_t *)d)[0], bOn = ((const uint32_t *)d)[1];
            R3RENB_SetLight(ulIndex, bOn ? (const R3REN_Light *)(d + 8) : NULL);
            break;
        }
        case R3RM_SETMAT: R3RENB_SetMaterial((const R3REN_Material *)d); break;
        case R3RM_SETRT: R3RENB_SetRenderTarget(r3rm_hB(*(const R3REN_Texture *)d)); break;
        case R3RM_CLEAR: {
            const r3rm_tdstClear *k = (const r3rm_tdstClear *)d;
            R3RENB_Clear(k->ulFlags, k->ulColor, k->fZ, k->ulStencil, k->ulNbRects,
                         k->ulNbRects ? (const int32_t *)(k + 1) : NULL);
            break;
        }
        case R3RM_SUBMIT: {
            r3rm_tdstSubmit *k = (r3rm_tdstSubmit *)d;
            k->stDraw.p_stLayout = &k->stLayout;
            for (int i = 0; i < 2; i++)
                if (k->a2_ulStreamOff[i])   /* place qu'aurait le sommet 0 | EN: where vertex 0 would be */
                    k->stDraw.a2_pvStream[i] = d + k->a2_ulStreamOff[i] -
                                               (size_t)k->stDraw.ulFirstVertex * k->stLayout.a2_uwStride[i];
            if (k->ulIndexOff)
                k->stDraw.p_uwIndices = (const uint16_t *)(d + k->ulIndexOff);
            R3RENB_Submit(&k->stDraw);
            break;
        }
        case R3RM_TEXCREATE: {
            const r3rm_tdstTexCreate *k = (const r3rm_tdstTexCreate *)d;
            r3rm_a_hBackend[k->h] = R3RENB_TextureCreate(k->ulW, k->ulH, k->ulLevels, k->ulFlags);
            break;
        }
        case R3RM_TEXUPDATE: {
            const r3rm_tdstTexUpdate *k = (const r3rm_tdstTexUpdate *)d;
            R3RENB_TextureUpdate(r3rm_hB(k->h), k->ulLevel, k->ulX, k->ulY, k->ulW, k->ulH, k + 1, k->ulPitch);
            break;
        }
        case R3RM_TEXDESTROY: {
            R3REN_Texture h = *(const R3REN_Texture *)d;
            R3RENB_TextureDestroy(r3rm_hB(h));
            r3rm_a_hBackend[h] = 0;
            break;
        }
        case R3RM_TEXEXT: R3RENB_TextureSetExternal(r3rm_hB(*(const R3REN_Texture *)d), *(const void *const *)(d + 8)); break;
        case R3RM_BEGINFRAME: R3RENB_BeginFrame(); break;
        case R3RM_PRESENT: R3RENB_Present(); break;
        default: break;
        }
        o += (sizeof *c + c->ulSize + 7u) & ~(size_t)7u;
    }
    a->ulUsed = 0;
}

/* ---- Fil de rendu ---- | EN: ---- Render thread ---- */
static void r3rm_vThread(void *p_vUnused)
{
    (void)p_vUnused;
    R3SYS_MutexLock(r3rm_p_stLock);
    for (;;) {
        int i;
        while (r3rm_iPending < 0 && !r3rm_bStop)
            R3SYS_CondWaitMs(r3rm_p_stCond, r3rm_p_stLock, 100);
        if (r3rm_iPending < 0 && r3rm_bStop)
            break;
        i = r3rm_iPending;
        R3SYS_MutexUnlock(r3rm_p_stLock);
        if (r3rm_iPinDone != r3rm_iPinWanted) {   /* le fil de rendu fixe son propre cœur (R3RENMT_vSetPinning)
                                                   * EN: the render thread pins its own core (R3RENMT_vSetPinning) */
            r3rm_iPinDone = r3rm_iPinWanted;
            R3SYS_ThreadSetCurrentCore(r3rm_iPinDone ? 1 : -1);
        }
        r3rm_vReplay(&r3rm_a2_stArena[i]);
        R3SYS_MutexLock(r3rm_p_stLock);
        r3rm_iPending = -1;
        R3SYS_CondBroadcast(r3rm_p_stCond);
    }
    r3rm_bStopped = 1;
    R3SYS_CondBroadcast(r3rm_p_stCond);
    R3SYS_MutexUnlock(r3rm_p_stLock);
}

/* Attend que le fil de rendu ait fini le tampon qu'il exécute
 * EN: Waits for the render thread to finish the buffer it is executing */
static void r3rm_vWaitIdle(void)
{
    int iWaits = 0;
    R3SYS_MutexLock(r3rm_p_stLock);
    while (r3rm_iPending >= 0) {
        R3SYS_CondWaitMs(r3rm_p_stCond, r3rm_p_stLock, 100);
        if (++iWaits == 20)
            fprintf(stderr, "[render mt] waiting for the render thread for 2 s (command %u)\n", (unsigned)r3rm_ulBusyTag);
    }
    R3SYS_MutexUnlock(r3rm_p_stLock);
}

/* Confie le tampon enregistré au fil de rendu (après la fin du précédent) et enregistre dans l'autre
 * EN: Hands the recorded buffer to the render thread (after the previous one ends) and records into the other */
static void r3rm_vHandOff(void)
{
    int iWaits = 0;
    if (r3rm_a2_stArena[r3rm_iRec].ulUsed == 0)
        return;
    R3SYS_MutexLock(r3rm_p_stLock);
    while (r3rm_iPending >= 0) {
        R3SYS_CondWaitMs(r3rm_p_stCond, r3rm_p_stLock, 100);
        if (++iWaits == 20)
            fprintf(stderr, "[render mt] the render thread has not finished its frame for 2 s (command %u)\n",
                    (unsigned)r3rm_ulBusyTag);
    }
    r3rm_iPending = r3rm_iRec;
    R3SYS_CondBroadcast(r3rm_p_stCond);
    R3SYS_MutexUnlock(r3rm_p_stLock);
    r3rm_iRec ^= 1;
}

void R3REN_Finish(void)
{
    if (!r3rm_bEnabled)
        return;
    r3rm_vHandOff();
    r3rm_vWaitIdle();
}

/* Change de mode (bancs d'essai : R3_BENCH_PHASES) ; tout ce qui est enregistré est exécuté d'abord
 * EN: Changes mode (benchmarks: R3_BENCH_PHASES); everything recorded is executed first */
void R3RENMT_vSetEnabled(int bEnabled)
{
    bEnabled = bEnabled && r3rm_bStarted;
    if (bEnabled == r3rm_bEnabled)
        return;
    R3REN_Finish();
    r3rm_bEnabled = bEnabled;
    fprintf(stderr, "[render mt] render thread %s\n", bEnabled ? "active" : "stopped (direct calls)");
}

/* Cœurs fixés : jeu sur le cœur 0 et fil de rendu sur le 1 (bPin), ou laissés au système. Banc Wood_10 sur la
 * console (test9) : fixés, 32,0 ms par image en direct et 21,4 en multifil, contre 23,1 et 18,8 sans ; donc non fixés
 * par défaut (R3_RENDER_PIN=1 pour comparer).
 * EN: Pinned cores: game on core 0 and render thread on 1 (bPin), or left to the system. Wood_10 bench on the
 * console (test9): pinned, 32.0 ms per frame in direct mode and 21.4 multithreaded, versus 23.1 and 18.8
 * without; so not pinned by default (R3_RENDER_PIN=1 to compare). */
void R3RENMT_vSetPinning(int bPin)
{
    bPin = bPin != 0;
    if (!r3rm_bStarted || bPin == r3rm_iPinWanted)
        return;
    r3rm_iPinWanted = bPin;
    R3SYS_ThreadSetCurrentCore(bPin ? 0 : -1);
    fprintf(stderr, "[render mt] cores %s\n", bPin ? "pinned (game 0, render 1)" : "left to the system");
}

/* ---- Interface ---- */
int R3REN_Init(void *p_vHostWindow, uint32_t ulWidth, uint32_t ulHeight, int bFullScreen)
{
    const char *s = getenv("R3_RENDER_MT");
    R3SYS_Thread *p_stThread;
    if (!R3RENB_Init(p_vHostWindow, ulWidth, ulHeight, bFullScreen))
        return 0;
    r3rm_p_stLock = R3SYS_MutexCreate(0);
    r3rm_p_stCond = R3SYS_CondCreate();
    p_stThread = r3rm_p_stLock && r3rm_p_stCond ? R3SYS_ThreadCreate(r3rm_vThread, NULL, 1u << 20) : NULL;
    if (p_stThread != NULL) {
        extern void (*R3PROF_p_fnSetRenderMT)(int bEnabled);   /* port/r3_prof.c : phases du banc d'essai
                                                                * EN: port/r3_prof.c: benchmark phases */
        extern void (*R3PROF_p_fnSetRenderPin)(int bPin);
        const char *szPin = getenv("R3_RENDER_PIN");
        R3SYS_ThreadDetach(p_stThread);
        R3PROF_p_fnSetRenderMT = R3RENMT_vSetEnabled;
        R3PROF_p_fnSetRenderPin = R3RENMT_vSetPinning;
        r3rm_bStarted = 1;
        R3RENMT_vSetPinning(szPin != NULL && szPin[0] == '1');
        /* actif par défaut (banc Wood_10 sur la console, cœurs non fixés : 23,1 → 18,8 ms par image) ; R3_RENDER_MT=0 : appels directs
         * EN: on by default (Wood_10 bench on the console, cores not pinned: 23.1 → 18.8 ms per frame);
         * R3_RENDER_MT=0: direct calls */
        R3RENMT_vSetEnabled(s == NULL || s[0] != '0');
    } else
        fprintf(stderr, "[render mt] render thread not created: direct calls\n");
    return 1;
}

void R3REN_Shutdown(void)
{
    R3REN_Finish();
    if (r3rm_bStarted) {
        R3SYS_MutexLock(r3rm_p_stLock);
        r3rm_bStop = 1;
        R3SYS_CondBroadcast(r3rm_p_stCond);
        while (!r3rm_bStopped)
            R3SYS_CondWaitMs(r3rm_p_stCond, r3rm_p_stLock, 100);
        R3SYS_MutexUnlock(r3rm_p_stLock);
        r3rm_bStarted = r3rm_bEnabled = 0;
    }
    R3RENB_Shutdown();
}

int R3REN_TextureFormatSupported(uint32_t eFormat) { return R3RENB_TextureFormatSupported(eFormat); }
int R3REN_Supports(uint32_t eCap) { return R3RENB_Supports(eCap); }
/* recopie du tampon arrière : après l'exécution des appels déjà enregistrés (ordre des dessins gardé)
 * EN: copy of the back buffer: after executing the calls already recorded (draw order preserved) */
void R3REN_CopyBackbuffer(R3REN_Texture hDst)
{
    if (!R3RENB_Supports(R3REN_CAP_COPYBACKBUFFER) || hDst == 0)
        return;
    R3REN_Finish();
    R3RENB_CopyBackbuffer(r3rm_hB(hDst));
}

R3REN_Texture R3REN_TextureCreate(uint32_t ulWidth, uint32_t ulHeight, uint32_t ulLevels, uint32_t ulFlags)
{
    uint32_t h = r3rm_ulNewHandle(), ulFmt = (ulFlags & R3REN_TEX_FMT_MASK) >> R3REN_TEX_FMT_SHIFT;
    if (h == 0)
        return 0;
    /* octets par point des mises à jour : B8G8R8A8 (cibles et formats refusés compris), 16 bits gardés
     * EN: bytes per pixel of the updates: B8G8R8A8 (targets and refused formats included), kept 16-bit */
    r3rm_a_ucBpp[h] = (uint8_t)((ulFmt >= R3REN_FMT_R5G6B5 && ulFmt <= R3REN_FMT_A4R4G4B4 && !(ulFlags & R3REN_TEX_RENDERTARGET)
                                 && R3RENB_TextureFormatSupported(ulFmt)) ? 2 : 4);
    if (r3rm_bEnabled) {
        r3rm_tdstTexCreate *k = r3rm_p_vCmd(R3RM_TEXCREATE, sizeof *k);
        k->h = h;
        k->ulW = ulWidth;
        k->ulH = ulHeight;
        k->ulLevels = ulLevels;
        k->ulFlags = ulFlags;
    } else {
        r3rm_a_hBackend[h] = R3RENB_TextureCreate(ulWidth, ulHeight, ulLevels, ulFlags);
        if (r3rm_a_hBackend[h] == 0) {
            r3rm_a_ulFree[r3rm_ulNbFree++] = h;
            return 0;
        }
    }
    return h;
}

void R3REN_TextureUpdate(R3REN_Texture hTex, uint32_t ulLevel, uint32_t ulX, uint32_t ulY, uint32_t ulWidth,
                         uint32_t ulHeight, const void *p_vPixels, uint32_t ulPitch)
{
    if (hTex == 0 || hTex >= R3RM_C_ulMaxHandles || p_vPixels == NULL)
        return;
    if (r3rm_bEnabled) {
        uint32_t ulRow = ulWidth * r3rm_a_ucBpp[hTex];
        r3rm_tdstTexUpdate *k = r3rm_p_vCmd(R3RM_TEXUPDATE, sizeof *k + (size_t)ulRow * ulHeight);
        k->h = hTex;
        k->ulLevel = ulLevel;
        k->ulX = ulX;
        k->ulY = ulY;
        k->ulW = ulWidth;
        k->ulH = ulHeight;
        k->ulPitch = ulRow;
        for (uint32_t y = 0; y < ulHeight; y++)
            memcpy((uint8_t *)(k + 1) + (size_t)y * ulRow, (const uint8_t *)p_vPixels + (size_t)y * ulPitch, ulRow);
    } else
        R3RENB_TextureUpdate(r3rm_hB(hTex), ulLevel, ulX, ulY, ulWidth, ulHeight, p_vPixels, ulPitch);
}

void R3REN_TextureDestroy(R3REN_Texture hTex)
{
    if (hTex == 0 || hTex >= R3RM_C_ulMaxHandles)
        return;
    if (r3rm_bEnabled)
        *(R3REN_Texture *)r3rm_p_vCmd(R3RM_TEXDESTROY, sizeof(R3REN_Texture)) = hTex;
    else {
        R3RENB_TextureDestroy(r3rm_hB(hTex));
        r3rm_a_hBackend[hTex] = 0;
    }
    r3rm_a_ulFree[r3rm_ulNbFree++] = hTex;   /* réattribuée après la destruction enregistrée : ordre gardé
                                              * EN: reassigned after the recorded destruction: order preserved */
}

int R3REN_TextureSetExternal(R3REN_Texture hTex, const void *p_vData)
{
    if (r3rm_bEnabled) {
        uint8_t *d = r3rm_p_vCmd(R3RM_TEXEXT, 16);
        *(R3REN_Texture *)d = hTex;
        *(const void **)(d + 8) = p_vData;
        return 1;
    }
    return R3RENB_TextureSetExternal(r3rm_hB(hTex), p_vData);
}

void R3REN_SetRenderTarget(R3REN_Texture hTex)
{
    if (r3rm_bEnabled)
        *(R3REN_Texture *)r3rm_p_vCmd(R3RM_SETRT, sizeof(R3REN_Texture)) = hTex;
    else
        R3RENB_SetRenderTarget(r3rm_hB(hTex));
}

void R3REN_SetState(const R3REN_State *p_stState)
{
    if (r3rm_bEnabled)
        memcpy(r3rm_p_vCmd(R3RM_SETSTATE, sizeof *p_stState), p_stState, sizeof *p_stState);
    else
        r3rm_vState(p_stState);
}

void R3REN_SetTransform(uint32_t eWhich, const float a16_fMatrix[16])
{
    if (r3rm_bEnabled) {
        uint8_t *d = r3rm_p_vCmd(R3RM_SETXFORM, 8 + 64);
        *(uint32_t *)d = eWhich;
        memcpy(d + 8, a16_fMatrix, 64);
    } else
        R3RENB_SetTransform(eWhich, a16_fMatrix);
}

void R3REN_SetViewport(const R3REN_Viewport *p_stViewport)
{
    if (r3rm_bEnabled)
        memcpy(r3rm_p_vCmd(R3RM_SETVP, sizeof *p_stViewport), p_stViewport, sizeof *p_stViewport);
    else
        R3RENB_SetViewport(p_stViewport);
}

void R3REN_SetLight(uint32_t ulIndex, const R3REN_Light *p_stLight)
{
    if (r3rm_bEnabled) {
        uint8_t *d = r3rm_p_vCmd(R3RM_SETLIGHT, 8 + sizeof *p_stLight);
        ((uint32_t *)d)[0] = ulIndex;
        ((uint32_t *)d)[1] = p_stLight != NULL;
        if (p_stLight != NULL)
            memcpy(d + 8, p_stLight, sizeof *p_stLight);
    } else
        R3RENB_SetLight(ulIndex, p_stLight);
}

void R3REN_SetMaterial(const R3REN_Material *p_stMaterial)
{
    if (r3rm_bEnabled)
        memcpy(r3rm_p_vCmd(R3RM_SETMAT, sizeof *p_stMaterial), p_stMaterial, sizeof *p_stMaterial);
    else
        R3RENB_SetMaterial(p_stMaterial);
}

/* Tampons du jeu : version vue au dernier dessin et image de son dernier changement (fil du jeu)
 * EN: Game buffers: version seen at the last draw and frame of its last change (game thread) */
#define R3RM_C_ulBufSlots 8192u
typedef struct r3rm_tdstBuf { uint32_t ulId, ulVersion; uint64_t ullChanged; } r3rm_tdstBuf;
static r3rm_tdstBuf r3rm_a_stBuf[R3RM_C_ulBufSlots];
static uint64_t r3rm_ullFrame;

/* Vrai si le tampon ulId n'a pas changé de version depuis au moins 2 images : lu sur place par le fil de rendu
 * EN: True if buffer ulId has not changed version for at least 2 frames: read in place by the render thread */
static int r3rm_bStable(uint32_t ulId, uint32_t ulVersion)
{
    r3rm_tdstBuf *b = &r3rm_a_stBuf[(ulId * 2654435761u) & (R3RM_C_ulBufSlots - 1)];
    if (ulId == 0)
        return 0;
    if (b->ulId != ulId || b->ulVersion != ulVersion) {
        b->ulId = ulId;
        b->ulVersion = ulVersion;
        b->ullChanged = r3rm_ullFrame;
        return 0;
    }
    return r3rm_ullFrame - b->ullChanged >= 2;
}

void R3REN_Submit(const R3REN_Draw *p_stDraw)
{
    const R3REN_VertexLayout *l = p_stDraw->p_stLayout;
    r3rm_tdstSubmit *k;
    uint32_t ulNbStreams, a2_bCopy[2] = {0, 0}, bCopyIdx = 0;
    size_t a2_ulBytes[2] = {0, 0}, ulTotal = (sizeof *k + 7u) & ~(size_t)7u, a2_ulOff[2] = {0, 0}, ulIdxOff = 0;
    uint8_t *d;
    if (!r3rm_bEnabled) {
        R3RENB_Submit(p_stDraw);
        return;
    }
    if (l == NULL)
        return;
    ulNbStreams = l->ucNbStreams ? l->ucNbStreams : 1;
    for (uint32_t i = 0; i < ulNbStreams && i < 2; i++) {
        a2_ulBytes[i] = (size_t)p_stDraw->ulVertexCount * l->a2_uwStride[i];
        if (p_stDraw->a2_pvStream[i] != NULL && a2_ulBytes[i] > 0 &&
            !r3rm_bStable(p_stDraw->a2_ulBufferId[i], p_stDraw->a2_ulBufferVersion[i])) {
            a2_bCopy[i] = 1;
            a2_ulOff[i] = ulTotal;
            ulTotal += (a2_ulBytes[i] + 7u) & ~(size_t)7u;
        }
    }
    if (p_stDraw->p_uwIndices != NULL && p_stDraw->ulIndexCount > 0 &&
        !r3rm_bStable(p_stDraw->ulIndexBufferId, p_stDraw->ulIndexBufferVersion)) {
        bCopyIdx = 1;
        ulIdxOff = ulTotal;
        ulTotal += ((size_t)p_stDraw->ulIndexCount * 2 + 7u) & ~(size_t)7u;
    }
    d = r3rm_p_vCmd(R3RM_SUBMIT, ulTotal);
    k = (r3rm_tdstSubmit *)d;
    k->stDraw = *p_stDraw;
    k->stLayout = *l;
    k->a2_ulStreamOff[0] = k->a2_ulStreamOff[1] = 0;
    k->ulIndexOff = 0;
    for (int i = 0; i < 2; i++)
        if (a2_bCopy[i]) {
            memcpy(d + a2_ulOff[i], (const uint8_t *)p_stDraw->a2_pvStream[i] +
                                        (size_t)p_stDraw->ulFirstVertex * l->a2_uwStride[i], a2_ulBytes[i]);
            k->a2_ulStreamOff[i] = (uint32_t)a2_ulOff[i];
            /* copie transitoire : plus le tampon ulId pour le dorsal. Avec l'identifiant, le cache de tampons du GPU
             * (gxm) gardait sous ulId/version une plage d'adresses du tampon de commandes ; lu ensuite sur place, le
             * même tampon tombait hors de cette plage, la copie « élargie » dépassait la taille permise et chaque
             * dessin repassait par un anneau (banc test9/test10 : dessins 7,3 → 13,9 ms en direct).
             * EN: transient copy: no longer buffer ulId for the backend. With the identifier, the GPU buffer cache
             * (gxm) kept
             * under ulId/version a range of command buffer addresses; then read in place, the same buffer fell
             * outside this
             * range, the "widened" copy exceeded the allowed size and every draw went through a ring again
             * (test9/test10
             * bench: draws 7.3 → 13.9 ms in direct mode). */
            k->stDraw.a2_ulBufferId[i] = 0;
        }
    if (bCopyIdx) {
        memcpy(d + ulIdxOff, p_stDraw->p_uwIndices, (size_t)p_stDraw->ulIndexCount * 2);
        k->ulIndexOff = (uint32_t)ulIdxOff;
        k->stDraw.ulIndexBufferId = 0;
    }
}

void R3REN_Clear(uint32_t ulFlags, uint32_t ulColor, float fZ, uint32_t ulStencil, uint32_t ulNbRects,
                 const int32_t *a4_lRects)
{
    if (r3rm_bEnabled) {
        r3rm_tdstClear *k = r3rm_p_vCmd(R3RM_CLEAR, sizeof *k + (size_t)ulNbRects * 16);
        k->ulFlags = ulFlags;
        k->ulColor = ulColor;
        k->fZ = fZ;
        k->ulStencil = ulStencil;
        k->ulNbRects = a4_lRects ? ulNbRects : 0;
        if (k->ulNbRects)
            memcpy(k + 1, a4_lRects, (size_t)ulNbRects * 16);
    } else
        R3RENB_Clear(ulFlags, ulColor, fZ, ulStencil, ulNbRects, a4_lRects);
}

void R3REN_BeginFrame(void)
{
    if (r3rm_bEnabled)
        r3rm_p_vCmd(R3RM_BEGINFRAME, 0);
    else
        R3RENB_BeginFrame();
}

void R3REN_Present(void)
{
    r3rm_ullFrame++;
    if (r3rm_bEnabled) {
        r3rm_p_vCmd(R3RM_PRESENT, 0);
        r3rm_vHandOff();
    } else
        R3RENB_Present();
}

int R3REN_ReadBackbuffer(void *p_vPixels, uint32_t ulPitch, uint32_t ulWidth, uint32_t ulHeight)
{
    R3REN_Finish();
    return R3RENB_ReadBackbuffer(p_vPixels, ulPitch, ulWidth, ulHeight);
}

void R3REN_GetStats(R3REN_Stats *p_stStats)
{
    R3RENB_GetStats(p_stStats);   /* lecture sans attente : compteurs indicatifs
                                   * EN: read without waiting: indicative counters */
}

#endif /* R3_RENDER_MT_BUILD */
