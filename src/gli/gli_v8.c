/*
 * gli_v8.c — module GLI, vague 8 (lot gli) : échange des tampons synchronisé, fondu coloré, sprites, états de rendu.
 * Comportement Direct3D 8 exact (macros IDirect3DDevice8_… de gli_dx8.h) : code de référence, la future couche
 * d'abstraction du rendu reprendra ces appels.
 * Globales : src/gli/globals.tsv.
 *
 * EN: gli_v8.c — GLI module, wave 8 (gli batch): synchronized buffer swap, color fade, sprites, render states.
 * Exact Direct3D 8 behavior (IDirect3DDevice8_… macros of gli_dx8.h): reference code, the future rendering
 * abstraction layer will take over these calls.
 * Globals: src/gli/globals.tsv.
 */
#include "gli.h"
#include "gli_dx8.h"
#include "../tmr/tmr.h"
#include "../gam/gam_engine_struct.h"
#include "../platform/r3_port.h"
#include <stdint.h>

extern IDirect3DDevice8 *GLI_DX8_g_p_stDevice;
extern IDirect3DIndexBuffer8 *GLI_g_p_stQuadIndexBuffer;
extern IDirect3DVertexBuffer8 *GLI_g_p_stSpriteVertexBuffer;
extern GLI_tdstSpriteVertex *GLI_g_p_vSpriteVertices;
extern ubiU32 GLI_g_ulNbSpriteVertices;
extern ubiU32 GLI_g_bTextureTransformUsed;
extern ubiS32 M2D_g_bInGameMenuActive;

void AGO3_DisplayTransitionMessage(GLD_tdstViewportAttributes *p_stVpt);

/* ==== États mémorisés du pilote ==========================================================================
 * EN: ==== Cached driver states =============================================================================== */

/* État de rendu mémorisé, rangé en entier : transmis seulement s'il change
 * EN: Cached render state, stored as integer: sent only if it changes */
static void GLI_fn_vSetRS(ubiU32 eState, ubiU32 *p_ulCached, ubiU32 ulValue)
{
    if (*p_ulCached != ulValue) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, eState, ulValue);
        *p_ulCached = ulValue;
    }
}

/* État d'étage de texture mémorisé, rangé en entier | EN: Cached texture stage state, stored as integer */
static void GLI_fn_vSetTSS(ubiU32 ulStage, ubiU32 *p_ulCached, ubiU32 eType, ubiU32 ulValue)
{
    if (*p_ulCached != ulValue) {
        IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, ulStage, eType, ulValue);
        *p_ulCached = ulValue;
    }
}

/* ==== Échange des tampons ================================================================================
 * EN: ==== Buffer swap ======================================================================================= */

#define GLI_C_xDefaultRefreshRate 60.0f         /* fréquence supposée si le mode d'affichage n'en donne pas
                                                 * EN: frequency assumed if the display mode does not give one */
#define GLI_C_lNbFrameRates 60                  /* cases de la table des fréquences d'image mesurées
                                                 * EN: slots of the table of measured frame rates */
#define GLI_C_lNbFrameRatesUsed 59              /* cases initialisées et lues pour le minimum (sic : la dernière case
                                                   est écrite par la mesure mais jamais lue)
                                                   EN: slots initialized and read for the minimum (sic: the last slot
                                                   is written by the measurement but never read) */
#define GLI_C_xFrameRateMargin 0.2f             /* marge sur la fréquence minimale mesurée
                                                 * EN: margin on the minimum measured frequency */
#define GLI_C_xHalf 0.5f
#define GLI_C_xMinValidRateRatio 0.1f           /* mesure retenue si elle dépasse 10 % de la fréquence d'affichage
                                                 * EN: measurement kept if it exceeds 10% of the display frequency */
#define GLI_C_wTimerTypeFlip 1                  /* type de la minuterie de synchronisation (TMR_fn_wCreateTimer)
                                                 * EN: type of the synchronization timer (TMR_fn_wCreateTimer) */
#define GLI_C_ucEngineModePlaying 9             /* GAM_g_stEngineStructure.eEngineMode : partie en cours (supposé)
                                                 * EN: GAM_g_stEngineStructure.eEngineMode: game in progress
                                                 * (assumed) */

/* D3DDISPLAYMODE */
typedef struct GLI_tdstDX8DisplayModeV8 {
    ubiU32 ulWidth;
    ubiU32 ulHeight;
    ubiU32 ulRefreshRate;                    /* 0 : inconnue | EN: 0: unknown */
    ubiU32 eFormat;
} GLI_tdstDX8DisplayModeV8;

extern ubiU8 GLI_g_bFirstFlip;
extern float GLI_g_xRefreshRate;
extern ubiS32 GLI_g_lFrameRateIndex;
extern ubiS16 GLI_g_wFlipTimer;
extern ubiU8 GLI_g_bFlipWaited;
extern ubiU32 GLI_g_ulFlipTimerFrequency;
extern float GLI_g_a60_xFrameRates[GLI_C_lNbFrameRates];
extern _stTimerCount GLI_g_stFlipCurrentCount;
extern _stTimerCount GLI_g_stFlipLastCount;

/* Durée en secondes depuis le dernier échange (partie basse du compteur seulement)
 * EN: Duration in seconds since the last swap (low part of the counter only) */
static float GLI_fn_xReadFlipDuration(void)
{
    TMR_fn_wReadTimer(GLI_g_wFlipTimer, &GLI_g_stFlipCurrentCount);
    return (float)(GLI_g_stFlipCurrentCount.ulLowPart - GLI_g_stFlipLastCount.ulLowPart)
           / (float)GLI_g_ulFlipTimerFrequency;
}

/* 0x1008d0 : échange des tampons. Premier appel : fréquence d'affichage lue, table des fréquences mesurées remplie,
 * minuterie créée. Ensuite, en partie : fréquence d'image mesurée rangée dans la table, et attente active tant que
 * la trame est plus rapide que la plus petite fréquence mesurée (+20 %, bornée). Puis fin de scène, présentation de
 * l'image, nouvelle scène.
 * EN: buffer swap. First call: display frequency read, table of measured frequencies filled,
 * timer created. Then, in game: measured frame rate stored in the table, and busy wait while the
 * frame is faster than the smallest measured frequency (+20%, clamped). Then end of scene, presentation of
 * the image, new scene. */
#ifdef R3_NATIVE
int R3_bAdaptiveSync(void);                   /* port/glue/d3d8.c : réglage AdaptiveSync de Rayman3Port.ini
                                               * EN: port/glue/d3d8.c: AdaptiveSync setting of Rayman3Port.ini */
#endif

void GLI_DRV_vFlipDeviceWithSyncro(void)
{
    float xMinRate = GLI_C_xDefaultRefreshRate;
    float xDuration;
    ubiS32 i;

    if (GLI_xIsGliInit() == 0)
        return;
    if (GLI_g_bFirstFlip != 0) {
        GLI_tdstDX8DisplayModeV8 stMode;
        float xRate;

        GLI_g_bFirstFlip = 0;
        GLI_DX8_g_p_stDevice->lpVtbl->GetDisplayMode(GLI_DX8_g_p_stDevice, &stMode);
        if (stMode.ulRefreshRate == 0)
            xRate = GLI_C_xDefaultRefreshRate;
        else
            xRate = (float)stMode.ulRefreshRate;
        GLI_g_xRefreshRate = xRate;
        for (i = 0; i < GLI_C_lNbFrameRatesUsed; i++)
            GLI_g_a60_xFrameRates[i] = xRate;
        GLI_g_wFlipTimer = TMR_fn_wCreateTimer(GLI_C_wTimerTypeFlip);
        TMR_fn_wGetTimerFrequency(GLI_g_wFlipTimer, &GLI_g_ulFlipTimerFrequency);
        TMR_fn_wResetTimer(GLI_g_wFlipTimer);
        TMR_fn_wStartTimer(GLI_g_wFlipTimer);
        TMR_fn_wReadTimer(GLI_g_wFlipTimer, &GLI_g_stFlipCurrentCount);
        GLI_g_stFlipLastCount = GLI_g_stFlipCurrentCount;
    } else {
        xDuration = GLI_fn_xReadFlipDuration();
        GLI_g_bFlipWaited = 0;
        if (GAM_g_stEngineStructure.eEngineMode == GLI_C_ucEngineModePlaying) {
            float xRefresh = GLI_g_xRefreshRate, xHalf;

            /* plus petite fréquence mesurée, +20 % ; ramenée à 60 % de l'affichage si elle est sous l'affichage
             * EN: smallest measured frequency, +20%; brought back to 60% of the display if it is below the display */
            xMinRate = xRefresh;
            for (i = 0; i < GLI_C_lNbFrameRatesUsed; i++)
                if (xMinRate - GLI_g_a60_xFrameRates[i] >= 0.0f)
                    xMinRate = GLI_g_a60_xFrameRates[i];
            xMinRate = R3_FMA(GLI_C_xFrameRateMargin, xMinRate, xMinRate);
            xHalf = GLI_C_xHalf * xRefresh;
            if (xMinRate < xHalf)
                xMinRate = R3_FMA(GLI_C_xFrameRateMargin, xHalf, xHalf);
            if (xMinRate > xHalf && xMinRate < xRefresh)
                xMinRate = R3_FMA(GLI_C_xFrameRateMargin, xHalf, xHalf);
            if (xDuration != 0.0f) {
                float xRate = 1.0f / xDuration;

                if (xRate > GLI_C_xMinValidRateRatio * xRefresh) {
                    i = GLI_g_lFrameRateIndex;
                    GLI_g_a60_xFrameRates[i] = xRate;
                    GLI_g_lFrameRateIndex = i + 1;
                    if (i + 1 > GLI_C_lNbFrameRatesUsed)
                        GLI_g_lFrameRateIndex = 0;
                }
            }
        }
        R3_PROF_BEGIN(SYNC_JEU);
        /* attente active tant que la trame est trop rapide. Portage natif : seulement avec le réglage AdaptiveSync=1
         * (R3_bAdaptiveSync, port/glue/d3d8.c) ; sinon la cadence est tenue par la limite MaxFPS du portage et la
         * synchronisation verticale. Une seule image lente (moins de 50 images/s, charge de la machine) bride ici le
         * jeu à 36 images/s pendant les 59 images suivantes (docs/portage_natif.md, « Synchronisation adaptative »).
         * EN: busy wait while the frame is too fast. Native port: only with the AdaptiveSync=1 setting
         * (R3_bAdaptiveSync, port/glue/d3d8.c); otherwise the pace is held by the port's MaxFPS limit and
         * vertical sync. A single slow image (less than 50 frames/s, machine load) here caps the
         * game at 36 frames/s for the next 59 frames (docs/portage_natif.md, "Synchronisation adaptative"). */
        while (1.0f / xDuration > xMinRate && GAM_g_stEngineStructure.eEngineMode == GLI_C_ucEngineModePlaying
#ifdef R3_NATIVE
               && R3_bAdaptiveSync()
#endif
               ) {
            xDuration = GLI_fn_xReadFlipDuration();
            GLI_g_bFlipWaited = 1;
        }
        R3_PROF_END(SYNC_JEU);
        GLI_g_stFlipLastCount = GLI_g_stFlipCurrentCount;
    }
    GLI_BIG_GLOBALS->lDrawMirrorMode = 0;
    GLI_BIG_GLOBALS->bSinusEffectOn = 0;
    IDirect3DDevice8_EndScene(GLI_DX8_g_p_stDevice);
    GLI_DX8_g_p_stDevice->lpVtbl->Present(GLI_DX8_g_p_stDevice, NULL, NULL, NULL, NULL);
    IDirect3DDevice8_BeginScene(GLI_DX8_g_p_stDevice);
}

/* ==== Fondu coloré =======================================================================================
 * EN: ==== Color fade ========================================================================================= */

#define GLI_C_xColorScale 255.0f
#define GLI_C_xSpriteZ 0.0f
#define GLI_C_xSpriteRHW 0.99999f
#define GLI_C_xFadeOff -1.0f                    /* GLI_g_xFadeValue : pas de fondu en cours
                                                 * EN: GLI_g_xFadeValue: no fade in progress */
#define GLI_C_ulFirstFrames 3                   /* trames du début : fondu forcé à fond (écran couvert)
                                                 * EN: first frames: fade forced fully on (screen covered) */
#define D3DTOP_SELECTARG2_V8 3
#define D3DTTFF_DISABLE 0

/* Verrouille le tampon des sprites (comme gli_2d.c) : à la suite si ulNbNeeded sommets y tiennent, sinon tampon
 * vidé et profondeur des sommets remise. Faux (sommets à NULL) si le verrouillage échoue
 * EN: Lock the sprite buffer (like gli_2d.c): appending if ulNbNeeded vertices fit, otherwise buffer
 * discarded and vertex depth set again. False (vertices NULL) if the lock fails */
static ACP_tdxBool GLI_fn_bLockSpriteVerticesV8(ubiU32 ulNbNeeded)
{
    ubiU32 i;

    if (ulNbNeeded <= GLI_C_ulMaxSpriteVertices) {
        if (IDirect3DVertexBuffer8_Lock(GLI_g_p_stSpriteVertexBuffer, 0, 0, (ubiU8 **)&GLI_g_p_vSpriteVertices,
                                        D3DLOCK_NOOVERWRITE) < 0) {
            GLI_g_p_vSpriteVertices = NULL;
            return 0;
        }
        return 1;
    }
    if (IDirect3DVertexBuffer8_Lock(GLI_g_p_stSpriteVertexBuffer, 0, 0, (ubiU8 **)&GLI_g_p_vSpriteVertices,
                                    D3DLOCK_DISCARD) < 0) {
        GLI_g_p_vSpriteVertices = NULL;
        return 0;
    }
    for (i = 0; i < GLI_C_ulMaxSpriteVertices; i++) {
        GLI_g_p_vSpriteVertices[i].fZ = GLI_C_xSpriteZ;
        GLI_g_p_vSpriteVertices[i].fRHW = GLI_C_xSpriteRHW;
    }
    GLI_g_ulNbSpriteVertices = 0;
    return 1;
}

/* États du quad coloré plein écran : sans texture ni faces cachées ni test alpha, mélange par l'alpha de la couleur
 * des sommets, sans transformation des coordonnées de texture
 * EN: States of the full-screen colored quad: without texture, face culling or alpha test, blending by the alpha
 * of the vertex color, without texture coordinate transform */
static void GLI_fn_vSetColoredQuadStates(void)
{
    GLI_tdstDX8StageState *p_stStage = &GLI_DX8_g_stTextureStages.a_stStages[0];

    if (p_stStage->p_stTexture != NULL) {
        IDirect3DDevice8_SetTexture(GLI_DX8_g_p_stDevice, 0, NULL);
        p_stStage->p_stTexture = NULL;
    }
    if ((float)D3DCULL_NONE != GLI_DX8_g_stRenderStates.xCullMode) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_CULLMODE, D3DCULL_NONE);
        GLI_DX8_g_stRenderStates.xCullMode = (float)D3DCULL_NONE;
    }
    GLI_fn_vSetRS(D3DRS_ALPHATESTENABLE, &GLI_DX8_g_stRenderStates.ulAlphaTestEnable, 0);
    GLI_fn_vSetRS(D3DRS_ALPHABLENDENABLE, &GLI_DX8_g_stRenderStates.ulAlphaBlendEnable, 1);
    GLI_fn_vSetTSS(0, &p_stStage->ulColorOp, D3DTSS_COLOROP, D3DTOP_SELECTARG2_V8);
    GLI_fn_vSetTSS(0, &p_stStage->ulColorArg1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    GLI_fn_vSetTSS(0, &p_stStage->ulColorArg2, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    GLI_fn_vSetTSS(0, &p_stStage->ulAlphaOp, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2_V8);
    GLI_fn_vSetTSS(0, &p_stStage->ulAlphaArg1, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    GLI_fn_vSetTSS(0, &p_stStage->ulAlphaArg2, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    GLI_fn_vSetRS(D3DRS_SRCBLEND, &GLI_DX8_g_stRenderStates.ulSrcBlend, D3DBLEND_SRCALPHA);
    GLI_fn_vSetRS(D3DRS_DESTBLEND, &GLI_DX8_g_stRenderStates.ulDestBlend, D3DBLEND_INVSRCALPHA);
    if (GLI_g_bTextureTransformUsed != 0) {
        if ((float)D3DTTFF_DISABLE != p_stStage->xTextureTransformFlags) {
            IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 0, D3DTSS_TEXTURETRANSFORMFLAGS,
                                                  D3DTTFF_DISABLE);
            p_stStage->xTextureTransformFlags = (float)D3DTTFF_DISABLE;
        }
        GLI_g_bTextureTransformUsed = 0;
    }
}

/* 0x103660 : fondu coloré de l'écran (hors menu 2D) : valeur du fondu avancée avec le temps (forcée à 1 pendant les
 * premières trames), quad plein écran de la couleur du fondu (alpha = valeur) dessiné si elle est dans ]0, 1] ;
 * sinon le fondu s'arrête (-1). Puis message de transition.
 * EN: color fade of the screen (outside 2D menu): fade value advanced with time (forced to 1 during the
 * first frames), full-screen quad of the fade color (alpha = value) drawn if it is in ]0, 1];
 * otherwise the fade stops (-1). Then transition message. */
void GLI_vProcessColoredFade(GLD_tdstViewportAttributes *p_stVpt)
{
    GLI_tdstSpriteVertex *p_stV;
    ubiS32 bFirstFrames;
    float xValue;

    if (M2D_g_bInGameMenuActive != 0)
        return;
    bFirstFrames = GAM_g_stEngineStructure.ulTrameNumber < GLI_C_ulFirstFrames;
    if (GLI_g_xFadeValue < 0.0f && !bFirstFrames) {
        AGO3_DisplayTransitionMessage(p_stVpt);
        return;
    }
    xValue = GLI_g_xCurrentTime;
    if (GLI_g_xFadeStartTime > xValue)
        GLI_g_xFadeStartTime = xValue;
    if (bFirstFrames)
        xValue = 1.0f;
    else
        xValue = R3_FMA(GLI_g_xFadeSpeed, xValue - GLI_g_xFadeStartTime, GLI_g_xFadeStartValue);
    GLI_g_xFadeValue = xValue;
    if (xValue > 1.0f && GLI_g_xFadeSpeed > 0.0f)
        GLI_g_xFadeValue = 1.0f;
    xValue = GLI_g_xFadeValue;
    if (!(xValue > 1.0f) && xValue > 0.0f) {
        ubiU32 ulNbVertices = GLI_g_ulNbSpriteVertices;

        GLI_g_ulFadeColor = ((ubiU32)R3_FloatToS32(GLI_C_xColorScale * xValue) << 24)
                            | (GLI_g_ulFadeColor & 0x00FFFFFFu);
        if (!GLI_fn_bLockSpriteVerticesV8(ulNbVertices + 4))
            return;
        /* quad (0, H) (0, 0) (W, 0) (W, H) */
        p_stV = &GLI_g_p_vSpriteVertices[GLI_g_ulNbSpriteVertices];
        p_stV[0].fX = 0.0f;
        p_stV[0].fY = (float)p_stVpt->ulHeight;
        p_stV[0].fZ = 0.0f;
        p_stV[0].ulColor = GLI_g_ulFadeColor;
        p_stV[1].fX = 0.0f;
        p_stV[1].fY = 0.0f;
        p_stV[1].fZ = 0.0f;
        p_stV[1].ulColor = GLI_g_ulFadeColor;
        p_stV[2].fX = (float)p_stVpt->ulWidth;
        p_stV[2].fY = 0.0f;
        p_stV[2].fZ = 0.0f;
        p_stV[2].ulColor = GLI_g_ulFadeColor;
        p_stV[3].fX = (float)p_stVpt->ulWidth;
        p_stV[3].fY = (float)p_stVpt->ulHeight;
        p_stV[3].fZ = 0.0f;
        p_stV[3].ulColor = GLI_g_ulFadeColor;
        IDirect3DVertexBuffer8_Unlock(GLI_g_p_stSpriteVertexBuffer);
        IDirect3DDevice8_SetIndices(GLI_DX8_g_p_stDevice, GLI_g_p_stQuadIndexBuffer, GLI_g_ulNbSpriteVertices);
        IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, GLI_g_p_stSpriteVertexBuffer,
                                         sizeof(GLI_tdstSpriteVertex));
        IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, GLI_C_ulSpriteVertexFVF);
        GLI_vFogOff();
        GLI_fn_vSetColoredQuadStates();
        IDirect3DDevice8_DrawIndexedPrimitive(GLI_DX8_g_p_stDevice, D3DPT_TRIANGLELIST, 0, 4, 0, 2);
        GLI_g_ulNbSpriteVertices += 4;
    } else if (0.0f != xValue) {
        GLI_g_xFadeValue = GLI_C_xFadeOff;
    }
    if (bFirstFrames)
        GLI_g_xFadeValue = GLI_C_xFadeOff;
    AGO3_DisplayTransitionMessage(p_stVpt);
}

/* ==== Sprites 2D =========================================================================================
 * EN: ==== 2D sprites ========================================================================================= */

/* Sommet k du quad en cours (relu à chaque accès, comme l'original)
 * EN: Vertex k of the current quad (reread at each access, like the original) */
#define GLI_M_stQuadVertexV8(k) (GLI_g_p_vSpriteVertices[GLI_g_ulNbSpriteVertices + (k)])
#define GLI_C_xBackgroundZ 1.0f                 /* profondeur du sprite de fond (au fond du tampon de profondeur)
                                                 * EN: depth of the background sprite (at the back of the depth
                                                 * buffer) */
#define GLI_C_ulWhite 0xFFFFFFFFu

/* 0x1077d0 : sprite de fond opaque (blanc, au fond, sans écriture de profondeur) : quatre sommets transformés
 * (a4_stVertex) et leurs coordonnées de texture (a8_xUV : sommets 2, 3, 0, 1). Après le dessin, la profondeur des
 * sommets est remise à 0. Sic : le compteur a déjà avancé, ce sont donc les quatre sommets SUIVANTS qui sont remis à
 * 0 (et quand le compteur vaut 1000, les sommets 1000 à 1003, au-delà du tampon) ; c'étaient sans doute ceux du
 * sprite qu'on voulait remettre.
 *
 * EN: opaque background sprite (white, at the back, without depth write): four transformed vertices
 * (a4_stVertex) and their texture coordinates (a8_xUV: vertices 2, 3, 0, 1). After drawing, the depth of the
 * vertices is reset to 0. Sic: the counter has already advanced, so it is the NEXT four vertices that are reset
 * to 0 (and when the counter is 1000, vertices 1000 to 1003, past the buffer); the intent was probably to reset
 * those of the sprite. */
void GLI_DRV_vSendBackgroundOpaqueSpriteWithUV(GLI_tdstAligned2DVector *a4_stVertex, float *a8_xUV)
{
    if (!GLI_fn_bLockSpriteVerticesV8(GLI_g_ulNbSpriteVertices + 4))
        return;
    GLI_BIG_GLOBALS->p_stCurrentObject = NULL;
    GLI_M_stQuadVertexV8(3).ulColor = GLI_C_ulWhite;
    GLI_M_stQuadVertexV8(2).ulColor = GLI_C_ulWhite;
    GLI_M_stQuadVertexV8(1).ulColor = GLI_C_ulWhite;
    GLI_M_stQuadVertexV8(0).ulColor = GLI_C_ulWhite;
    GLI_M_stQuadVertexV8(0).fX = a4_stVertex[0].xX;
    GLI_M_stQuadVertexV8(0).fY = a4_stVertex[0].xY;
    GLI_M_stQuadVertexV8(1).fX = a4_stVertex[1].xX;
    GLI_M_stQuadVertexV8(1).fY = a4_stVertex[1].xY;
    GLI_M_stQuadVertexV8(2).fX = a4_stVertex[2].xX;
    GLI_M_stQuadVertexV8(2).fY = a4_stVertex[2].xY;
    GLI_M_stQuadVertexV8(3).fX = a4_stVertex[3].xX;
    GLI_M_stQuadVertexV8(3).fY = a4_stVertex[3].xY;
    GLI_M_stQuadVertexV8(3).fZ = GLI_C_xBackgroundZ;
    GLI_M_stQuadVertexV8(2).fZ = GLI_C_xBackgroundZ;
    GLI_M_stQuadVertexV8(1).fZ = GLI_C_xBackgroundZ;
    GLI_M_stQuadVertexV8(0).fZ = GLI_C_xBackgroundZ;
    GLI_M_stQuadVertexV8(2).fU = a8_xUV[0];
    GLI_M_stQuadVertexV8(2).fV = a8_xUV[1];
    GLI_M_stQuadVertexV8(3).fU = a8_xUV[2];
    GLI_M_stQuadVertexV8(3).fV = a8_xUV[3];
    GLI_M_stQuadVertexV8(0).fU = a8_xUV[4];
    GLI_M_stQuadVertexV8(0).fV = a8_xUV[5];
    GLI_M_stQuadVertexV8(1).fU = a8_xUV[6];
    GLI_M_stQuadVertexV8(1).fV = a8_xUV[7];
    IDirect3DVertexBuffer8_Unlock(GLI_g_p_stSpriteVertexBuffer);
    GLI_fn_vSetRS(D3DRS_ZWRITEENABLE, &GLI_DX8_g_stRenderStates.ulZWriteEnable, 0);
    IDirect3DDevice8_SetIndices(GLI_DX8_g_p_stDevice, GLI_g_p_stQuadIndexBuffer, GLI_g_ulNbSpriteVertices);
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, GLI_g_p_stSpriteVertexBuffer,
                                     sizeof(GLI_tdstSpriteVertex));
    IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, GLI_C_ulSpriteVertexFVF);
    IDirect3DDevice8_DrawIndexedPrimitive(GLI_DX8_g_p_stDevice, D3DPT_TRIANGLELIST, 0, 4, 0, 2);
    GLI_g_ulNbSpriteVertices += 4;
    GLI_fn_vSetRS(D3DRS_ZWRITEENABLE, &GLI_DX8_g_stRenderStates.ulZWriteEnable, 1);
    if (!GLI_fn_bLockSpriteVerticesV8(GLI_g_ulNbSpriteVertices))
        return;
    GLI_M_stQuadVertexV8(3).fZ = GLI_C_xSpriteZ;
    GLI_M_stQuadVertexV8(2).fZ = GLI_C_xSpriteZ;
    GLI_M_stQuadVertexV8(1).fZ = GLI_C_xSpriteZ;
    GLI_M_stQuadVertexV8(0).fZ = GLI_C_xSpriteZ;
    IDirect3DVertexBuffer8_Unlock(GLI_g_p_stSpriteVertexBuffer);
}

/* ==== Sprites du monde ===================================================================================
 * EN: ==== World sprites ====================================================================================== */

extern IDirect3DVertexBuffer8 *GLI_g_p_stVB3DVertexBuffer;
extern ubiS32 GLI_g_lFirstUndrawnVertexInVB3D;
extern ubiU32 GLI_g_ulCurrentVB3D;
extern GLI_tdstD3DMatrix GLI_DX8_g_stIdentityMatrix;
extern MTH3D_tdstVector GLI_g_stSpriteGenUp;
extern MTH3D_tdstVector GLI_g_stSpriteGenSide;

void GLI_vEndWorldSprites(void);
void GLI_fn_vSetRenderParametersBeforeTransparencyFace(void);
void GLI_v_CalculateVectorsFor3DRain(MAT_tdstTransformation *p_stMatrix, float *p_xDirection, float xSizeX,
                                     float xSizeY, float xUnused);

#define GLI_C_ulMaxWorldQuadsV8 1000
#define GLI_C_ulVertex3DFVFV8 0x142u            /* D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1 */
#define GLI_C_ulDrawMaskWorldSprite 0xFFFFFBF7u /* -1033 : masque de dessin des sprites (comme les sprites 2D)
                                                 * EN: -1033: sprite draw mask (like 2D sprites) */
#define GLI_C_ulRenderFlagTransparentV8 0x8000u /* BIG->ulRenderFlags : rendu transparent
                                                 * EN: BIG->ulRenderFlags: transparent rendering */

/* Sommet k du quad du monde en cours (relu à chaque accès, comme l'original)
 * EN: Vertex k of the current world quad (reread at each access, like the original) */
#define GLI_M_stWorldVertexV8(k) (GLI_g_d_stVB3D[GLI_g_lNbVerticesInVB3D + (k)])

/* Verrouille le tampon 3D pour ulNbNew sommets de plus (comme gli_2d.c) : à la suite s'il reste de la place (compte
 * en quads), sinon tampon alterné et vidé. Faux (sommets à NULL) si le verrouillage échoue
 * EN: Lock the 3D buffer for ulNbNew more vertices (like gli_2d.c): appending if there is room left (count
 * in quads), otherwise buffer alternated and emptied. False (vertices NULL) if the lock fails */
static ACP_tdxBool GLI_fn_bLockWorldVerticesV8(ubiU32 ulNbNew)
{
    if ((ubiU32)(GLI_g_lNbVerticesInVB3D + ulNbNew) >> 2 <= GLI_C_ulMaxWorldQuadsV8) {
        if (IDirect3DVertexBuffer8_Lock(GLI_g_p_stVB3DVertexBuffer, 0, 0, (ubiU8 **)&GLI_g_d_stVB3D,
                                        D3DLOCK_NOOVERWRITE) < 0) {
            GLI_g_d_stVB3D = NULL;
            return 0;
        }
        return 1;
    }
    GLI_g_ulCurrentVB3D = 1 - GLI_g_ulCurrentVB3D;
    if (IDirect3DVertexBuffer8_Lock(GLI_g_p_stVB3DVertexBuffer, 0, 0, (ubiU8 **)&GLI_g_d_stVB3D,
                                    D3DLOCK_DISCARD) < 0) {
        GLI_g_d_stVB3D = NULL;
        return 0;
    }
    GLI_g_lNbVerticesInVB3D = 0;
    GLI_g_lFirstUndrawnVertexInVB3D = 0;
    return 1;
}

/* Sommet k du quad du monde en cours : position, coordonnées de texture, blanc
 * EN: Vertex k of the current world quad: position, texture coordinates, white */
static void GLI_fn_vSetWorldVertexV8(ubiS32 k, float xX, float xY, float xZ, float xU, float xV)
{
    GLI_M_stWorldVertexV8(k).fX = xX;
    GLI_M_stWorldVertexV8(k).fY = xY;
    GLI_M_stWorldVertexV8(k).fZ = xZ;
    GLI_M_stWorldVertexV8(k).fU = xU;
    GLI_M_stWorldVertexV8(k).fV = xV;
    GLI_M_stWorldVertexV8(k).ulColor = GLI_C_ulWhite;
}

/* 0x109630 : sprite du monde « semi-orienté » du point p_xP1 au point p_xP2 : son axe suit le segment, sa largeur
 * (xSizeX) fait face à la caméra de la fenêtre ; deux triangles blancs (coordonnées de texture xU1, xV1 – xU2, xV2)
 * dessinés tout de suite dans le tampon 3D, matrice monde identité, matériau p_vMaterial (masque des sprites)
 * EN: "semi-oriented" world sprite from point p_xP1 to point p_xP2: its axis follows the segment, its width
 * (xSizeX) faces the window camera; two white triangles (texture coordinates xU1, xV1 – xU2, xV2)
 * drawn immediately in the 3D buffer, identity world matrix, material p_vMaterial (sprite mask) */
void GLI_vDrawWorldSemiLookatSpriteWithUVs(float *p_xP1, float *p_xP2, void *p_vMaterial, float xSizeX,
                                           GLD_tdstViewportAttributes *p_stVpt, float xU1, float xV1, float xU2,
                                           float xV2)
{
    MAT_tdstTransformation stInvCamera;
    MTH3D_tdstVector stDir;
    float xLength, xCX, xCY, xCZ;
    float xSX, xSY, xSZ, xUX, xUY, xUZ;
    float xMX, xMY, xMZ, xPX, xPY, xPZ;
    ubiU32 ulSavedDrawMask;

    GLI_BIG_GLOBALS->p_stCurrentObject = NULL;
    GLI_g_bDrawingWorldSprite = 1;
    GLI_g_xWorldSpriteParam = 1.0f;
    GLI_g_bWorldSpriteFlag = 1;
    GLI_g_ucWorldSpriteResult = 0;
    GLI_vEndWorldSprites();
    if ((ubiU32)(GLI_g_lNbVerticesInVB3D + 12) >> 2 >= GLI_C_ulMaxWorldQuadsV8) {
        GLI_g_lNbVerticesInVB3D = 0;
        GLI_g_lFirstUndrawnVertexInVB3D = 0;
    }
    MAT_fn_vInvert(&stInvCamera, &p_stVpt->p_vSpecificToXD->p_stCam->stMatrix);
    /* centre du segment, axes du sprite | EN: center of the segment, sprite axes */
    stDir.xX = p_xP2[0] - p_xP1[0];
    stDir.xY = p_xP2[1] - p_xP1[1];
    stDir.xZ = p_xP2[2] - p_xP1[2];
    xLength = (float)sqrt(stDir.xZ * stDir.xZ + (stDir.xX * stDir.xX + stDir.xY * stDir.xY));
    xCX = R3_FMA(GLI_C_xHalf, stDir.xX, p_xP1[0]);
    xCY = R3_FMA(GLI_C_xHalf, stDir.xY, p_xP1[1]);
    xCZ = R3_FMA(GLI_C_xHalf, stDir.xZ, p_xP1[2]);
    /* troisième réel ignoré par l'appelée (l'original y laisse la composante Z de la direction)
     * EN: third float ignored by the callee (the original leaves the Z component of the direction there) */
    GLI_v_CalculateVectorsFor3DRain(&stInvCamera, &stDir.xX, xSizeX, GLI_C_xHalf * xLength, stDir.xZ);
    xSX = GLI_g_stSpriteGenSide.xX;
    xSY = GLI_g_stSpriteGenSide.xY;
    xSZ = GLI_g_stSpriteGenSide.xZ;
    xUX = GLI_g_stSpriteGenUp.xX;
    xUY = GLI_g_stSpriteGenUp.xY;
    xUZ = GLI_g_stSpriteGenUp.xZ;
    /* matériau et masque de dessin des sprites | EN: sprite material and draw mask */
    GLI_g_bWorldSpriteFlag = 1;
    GLI_g_xWorldSpriteParam = 1.0f;
    GLI_g_bDrawingWorldSprite = 1;
    GLI_g_ucWorldSpriteResult = 0;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = (GLI_tdstMaterial *)p_vMaterial;
    ulSavedDrawMask = GLI_BIG_GLOBALS->ulDrawMask;
    GLI_BIG_GLOBALS->ulDrawMask = GLI_C_ulDrawMaskWorldSprite;
    GLI_BIG_GLOBALS->ulCurrentDrawMask = GLI_C_ulDrawMaskWorldSprite;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = (GLI_tdstMaterial *)p_vMaterial;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->xMaterialType = GLI_BIG_GLOBALS->ulCurrentDrawMask;
    GLI_DRV_vBeginNewLightSet();
    GLI_BIG_GLOBALS->p_stCurrentObject = NULL;
    GLI_vDoMaterialSelection();
    if (GLI_BIG_GLOBALS->ulRenderFlags & GLI_C_ulRenderFlagTransparentV8) {
        GLI_fn_vSetRenderParametersBeforeTransparencyFace();
        GLI_vDoTransparentTextureSelection();
    }
    IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_WORLD, &GLI_DX8_g_stIdentityMatrix);
    if (!GLI_fn_bLockWorldVerticesV8(6))
        return;
    /* coins : centre -/+ largeur -/+ hauteur | EN: corners: center -/+ width -/+ height */
    xMX = xCX - xSX;
    xPX = xCX + xSX;
    xPY = xCY + xSY;
    xPZ = xCZ + xSZ;
    xMY = xCY - xSY;
    xMZ = xCZ - xSZ;
    GLI_fn_vSetWorldVertexV8(0, xMX - xUX, xMY - xUY, xMZ - xUZ, xU1, xV1);
    GLI_fn_vSetWorldVertexV8(1, xPX - xUX, xPY - xUY, xPZ - xUZ, xU2, xV1);
    GLI_fn_vSetWorldVertexV8(2, xUX + xPX, xUY + xPY, xUZ + xPZ, xU2, xV2);
    GLI_fn_vSetWorldVertexV8(3, xMX - xUX, xMY - xUY, xMZ - xUZ, xU1, xV1);
    GLI_fn_vSetWorldVertexV8(4, xUX + xPX, xUY + xPY, xUZ + xPZ, xU2, xV2);
    GLI_fn_vSetWorldVertexV8(5, xUX + xMX, xUY + xMY, xUZ + xMZ, xU1, xV2);
    IDirect3DVertexBuffer8_Unlock(GLI_g_p_stVB3DVertexBuffer);
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, GLI_g_p_stVB3DVertexBuffer, sizeof(GLI_tdstVertex3D));
    IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, GLI_C_ulVertex3DFVFV8);
    IDirect3DDevice8_DrawPrimitive(GLI_DX8_g_p_stDevice, D3DPT_TRIANGLELIST, (ubiU32)GLI_g_lNbVerticesInVB3D, 2);
    {
        ubiS32 lNb = GLI_g_lNbVerticesInVB3D + 6;
        ubiS32 lFirst = GLI_g_lFirstUndrawnVertexInVB3D + 6;

        GLI_g_lNbVerticesInVB3D = lNb;
        GLI_g_lFirstUndrawnVertexInVB3D = lFirst;
    }
    GLI_BIG_GLOBALS->ulDrawMask = ulSavedDrawMask;
    GLI_g_bWorldSpriteFlag = 0;
    GLI_g_bDrawingWorldSprite = 0;
}

/* Coupe la transformation des coordonnées de texture de l'étage 0 si elle a été posée (comme gli_2d.c)
 * EN: Turn off the stage 0 texture coordinate transform if it has been set (like gli_2d.c) */
static void GLI_fn_vResetTextureTransformV8(void)
{
    GLI_tdstDX8StageState *p_stStage0;

    if (GLI_g_bTextureTransformUsed != 0) {
        p_stStage0 = &GLI_DX8_g_stTextureStages.a_stStages[0];
        if ((float)D3DTTFF_DISABLE != p_stStage0->xTextureTransformFlags) {
            IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 0, D3DTSS_TEXTURETRANSFORMFLAGS,
                                                  D3DTTFF_DISABLE);
            p_stStage0->xTextureTransformFlags = (float)D3DTTFF_DISABLE;
        }
        GLI_g_bTextureTransformUsed = 0;
    }
}

/* ==== Vague 12 : sprite semi-orienté à dégradé d'alpha, deux triangles du monde ==========================
 * EN: ==== Wave 12: semi-oriented sprite with alpha gradient, two world triangles ============================= */

#define GLI_C_ulWhiteTransparent 0x00FFFFFFu    /* blanc d'alpha nul (bords du sprite semi-orienté double)
                                                 * EN: white of zero alpha (edges of the double semi-oriented sprite) */
#define GLI_C_xByteToUnit (1.0f / 255.0f)
#define GLI_C_ulDrawMaskTwoTriangles 0xFFFFFBFFu /* -1025 : masque de dessin (comme les quads du monde)
                                                  * EN: -1025: draw mask (like world quads) */

/* Sommet k du quad du monde en cours : position, coordonnées de texture, couleur (ordre des écritures de l'original)
 * EN: Vertex k of the current world quad: position, texture coordinates, color (write order of the original) */
static void GLI_fn_vSetWorldVertexColorV8(ubiS32 k, float xX, float xY, float xZ, float xU, float xV,
                                          ubiU32 ulColor)
{
    GLI_M_stWorldVertexV8(k).fX = xX;
    GLI_M_stWorldVertexV8(k).fY = xY;
    GLI_M_stWorldVertexV8(k).fZ = xZ;
    GLI_M_stWorldVertexV8(k).fU = xU;
    GLI_M_stWorldVertexV8(k).fV = xV;
    GLI_M_stWorldVertexV8(k).ulColor = ulColor;
}

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature (comme gli.c)
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation (like gli.c) */
static ubiU32 GLI_fn_ulFloatToU32V8(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* Dessine les lNbVertices sommets écrits (lNbVertices / 3 triangles) et les compte dans le tampon 3D
 * EN: Draw the lNbVertices vertices written (lNbVertices / 3 triangles) and count them in the 3D buffer */
static void GLI_fn_vDrawWorldTrianglesV8(ubiS32 lNbVertices)
{
    IDirect3DVertexBuffer8_Unlock(GLI_g_p_stVB3DVertexBuffer);
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, GLI_g_p_stVB3DVertexBuffer, sizeof(GLI_tdstVertex3D));
    IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, GLI_C_ulVertex3DFVFV8);
    IDirect3DDevice8_DrawPrimitive(GLI_DX8_g_p_stDevice, D3DPT_TRIANGLELIST, (ubiU32)GLI_g_lNbVerticesInVB3D,
                                   (ubiU32)lNbVertices / 3);
    {
        ubiS32 lNb = GLI_g_lNbVerticesInVB3D + lNbVertices;
        ubiS32 lFirst = GLI_g_lFirstUndrawnVertexInVB3D + lNbVertices;

        GLI_g_lNbVerticesInVB3D = lNb;
        GLI_g_lFirstUndrawnVertexInVB3D = lFirst;
    }
}

/* 0x109d10 : sprite du monde « semi-orienté » de p_fStart à p_fEnd (comme GLI_vDrawWorldSemiLookatSpriteWithUVs :
 * axe le long du segment, largeur fSize face à la caméra), dessiné tout de suite. Avec lDoubleQuad, deux quads
 * (12 sommets) : bords d'alpha nul, milieu (V = 0,5) blanc opaque ; sinon un quad dont l'alpha passe de xStartAlpha
 * (côté p_fStart) à xEndAlpha (côté p_fEnd), sur 0 … 255. fParam va dans GLI_g_xWorldSpriteParam.
 * EN: "semi-oriented" world sprite from p_fStart to p_fEnd (like GLI_vDrawWorldSemiLookatSpriteWithUVs:
 * axis along the segment, width fSize facing the camera), drawn immediately. With lDoubleQuad, two quads
 * (12 vertices): edges of zero alpha, middle (V = 0.5) opaque white; otherwise one quad whose alpha goes from
 * xStartAlpha (p_fStart side) to xEndAlpha (p_fEnd side), on 0 … 255. fParam goes into GLI_g_xWorldSpriteParam. */
void GLI_vDrawWorldSemiLookatSprite(float *p_fStart, float *p_fEnd, void *p_vMaterial, float fSize,
                                    GLD_tdstViewportAttributes *p_stVpt, float fParam, ubiS32 lDoubleQuad,
                                    float xStartAlpha, float xEndAlpha)
{
    MAT_tdstTransformation stInvCamera;
    MTH3D_tdstVector stDir;
    float xLength, xCX, xCY, xCZ;
    float xSX, xSY, xSZ, xUX, xUY, xUZ;
    float xMX, xMY, xMZ, xPX, xPY, xPZ;
    ubiU32 ulSavedDrawMask, ulStartColor, ulEndColor;

    GLI_BIG_GLOBALS->p_stCurrentObject = NULL;
    GLI_g_bWorldSpriteFlag = 1;
    GLI_g_xWorldSpriteParam = fParam;
    GLI_g_bDrawingWorldSprite = 1;
    GLI_g_ucWorldSpriteResult = 0;
    GLI_vEndWorldSprites();
    if ((ubiU32)(GLI_g_lNbVerticesInVB3D + 12) >> 2 >= GLI_C_ulMaxWorldQuadsV8) {
        GLI_g_lNbVerticesInVB3D = 0;
        GLI_g_lFirstUndrawnVertexInVB3D = 0;
    }
    MAT_fn_vInvert(&stInvCamera, &p_stVpt->p_vSpecificToXD->p_stCam->stMatrix);
    /* centre du segment, axes du sprite | EN: center of the segment, sprite axes */
    stDir.xX = p_fEnd[0] - p_fStart[0];
    stDir.xY = p_fEnd[1] - p_fStart[1];
    stDir.xZ = p_fEnd[2] - p_fStart[2];
    xLength = (float)sqrt(stDir.xZ * stDir.xZ + (stDir.xX * stDir.xX + stDir.xY * stDir.xY));
    xCX = R3_FMA(GLI_C_xHalf, stDir.xX, p_fStart[0]);
    xCY = R3_FMA(GLI_C_xHalf, stDir.xY, p_fStart[1]);
    xCZ = R3_FMA(GLI_C_xHalf, stDir.xZ, p_fStart[2]);
    /* troisième réel ignoré par l'appelée (l'original y laisse la composante Z de la direction)
     * EN: third float ignored by the callee (the original leaves the Z component of the direction there) */
    GLI_v_CalculateVectorsFor3DRain(&stInvCamera, &stDir.xX, fSize, GLI_C_xHalf * xLength, stDir.xZ);
    xSX = GLI_g_stSpriteGenSide.xX;
    xSY = GLI_g_stSpriteGenSide.xY;
    xSZ = GLI_g_stSpriteGenSide.xZ;
    xUX = GLI_g_stSpriteGenUp.xX;
    xUY = GLI_g_stSpriteGenUp.xY;
    xUZ = GLI_g_stSpriteGenUp.xZ;
    /* matériau et masque de dessin des sprites | EN: sprite material and draw mask */
    GLI_g_bWorldSpriteFlag = 1;
    GLI_g_xWorldSpriteParam = fParam;
    GLI_g_bDrawingWorldSprite = 1;
    GLI_g_ucWorldSpriteResult = 0;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = (GLI_tdstMaterial *)p_vMaterial;
    ulSavedDrawMask = GLI_BIG_GLOBALS->ulDrawMask;
    GLI_BIG_GLOBALS->ulDrawMask = GLI_C_ulDrawMaskWorldSprite;
    GLI_BIG_GLOBALS->ulCurrentDrawMask = GLI_C_ulDrawMaskWorldSprite;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = (GLI_tdstMaterial *)p_vMaterial;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->xMaterialType = GLI_BIG_GLOBALS->ulCurrentDrawMask;
    GLI_DRV_vBeginNewLightSet();
    GLI_BIG_GLOBALS->p_stCurrentObject = NULL;
    GLI_vDoMaterialSelection();
    if (GLI_BIG_GLOBALS->ulRenderFlags & GLI_C_ulRenderFlagTransparentV8) {
        GLI_fn_vSetRenderParametersBeforeTransparencyFace();
        GLI_vDoTransparentTextureSelection();
    }
    IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_WORLD, &GLI_DX8_g_stIdentityMatrix);
    if (lDoubleQuad != 0) {
        if (!GLI_fn_bLockWorldVerticesV8(12))
            return;
        xMX = xCX - xSX;
        xMY = xCY - xSY;
        xMZ = xCZ - xSZ;
        xPX = xCX + xSX;
        xPY = xCY + xSY;
        xPZ = xCZ + xSZ;
        /* quad du bas (p_fStart) : bord transparent, milieu opaque
         * EN: bottom quad (p_fStart): transparent edge, opaque middle */
        GLI_fn_vSetWorldVertexColorV8(0, xMX - xUX, xMY - xUY, xMZ - xUZ, 0.0f, 0.0f, GLI_C_ulWhiteTransparent);
        GLI_fn_vSetWorldVertexColorV8(1, xPX - xUX, xPY - xUY, xPZ - xUZ, 1.0f, 0.0f, GLI_C_ulWhiteTransparent);
        GLI_fn_vSetWorldVertexColorV8(2, xPX, xPY, xPZ, 1.0f, GLI_C_xHalf, GLI_C_ulWhite);
        GLI_fn_vSetWorldVertexColorV8(3, xMX - xUX, xMY - xUY, xMZ - xUZ, 0.0f, 0.0f, GLI_C_ulWhiteTransparent);
        GLI_fn_vSetWorldVertexColorV8(4, xPX, xPY, xPZ, 1.0f, GLI_C_xHalf, GLI_C_ulWhite);
        GLI_fn_vSetWorldVertexColorV8(5, xMX, xMY, xMZ, 0.0f, GLI_C_xHalf, GLI_C_ulWhite);
        /* quad du haut (p_fEnd) : milieu opaque, bord transparent
         * EN: top quad (p_fEnd): opaque middle, transparent edge */
        GLI_fn_vSetWorldVertexColorV8(6, xMX, xMY, xMZ, 0.0f, GLI_C_xHalf, GLI_C_ulWhite);
        GLI_fn_vSetWorldVertexColorV8(7, xPX, xPY, xPZ, 1.0f, GLI_C_xHalf, GLI_C_ulWhite);
        GLI_fn_vSetWorldVertexColorV8(8, xUX + xPX, xUY + xPY, xUZ + xPZ, 1.0f, 1.0f, GLI_C_ulWhiteTransparent);
        GLI_fn_vSetWorldVertexColorV8(9, xMX, xMY, xMZ, 0.0f, GLI_C_xHalf, GLI_C_ulWhite);
        GLI_fn_vSetWorldVertexColorV8(10, xUX + xPX, xUY + xPY, xUZ + xPZ, 1.0f, 1.0f, GLI_C_ulWhiteTransparent);
        GLI_fn_vSetWorldVertexColorV8(11, xUX + xMX, xUY + xMY, xUZ + xMZ, 0.0f, 1.0f, GLI_C_ulWhiteTransparent);
        GLI_fn_vDrawWorldTrianglesV8(12);
    } else {
        xStartAlpha = xStartAlpha * GLI_C_xByteToUnit;
        xEndAlpha = xEndAlpha * GLI_C_xByteToUnit;
        if (!GLI_fn_bLockWorldVerticesV8(6))
            return;
        xMX = xCX - xSX;
        xMY = xCY - xSY;
        xMZ = xCZ - xSZ;
        xPX = xCX + xSX;
        xPY = xCY + xSY;
        xPZ = xCZ + xSZ;
        ulStartColor = ((ubiU32)R3_FloatToS32(GLI_C_xColorScale * xStartAlpha) << 24) | 0x00FFFFFFu;
        ulEndColor = ((ubiU32)R3_FloatToS32(GLI_C_xColorScale * xEndAlpha) << 24) | 0x00FFFFFFu;
        GLI_fn_vSetWorldVertexColorV8(0, xMX - xUX, xMY - xUY, xMZ - xUZ, 0.0f, 0.0f, ulStartColor);
        GLI_fn_vSetWorldVertexColorV8(1, xPX - xUX, xPY - xUY, xPZ - xUZ, 1.0f, 0.0f, ulStartColor);
        GLI_fn_vSetWorldVertexColorV8(2, xUX + xPX, xUY + xPY, xUZ + xPZ, 1.0f, 1.0f, ulEndColor);
        GLI_fn_vSetWorldVertexColorV8(3, xMX - xUX, xMY - xUY, xMZ - xUZ, 0.0f, 0.0f, ulStartColor);
        GLI_fn_vSetWorldVertexColorV8(4, xUX + xPX, xUY + xPY, xUZ + xPZ, 1.0f, 1.0f, ulEndColor);
        GLI_fn_vSetWorldVertexColorV8(5, xUX + xMX, xUY + xMY, xUZ + xMZ, 0.0f, 1.0f, ulEndColor);
        GLI_fn_vDrawWorldTrianglesV8(6);
    }
    GLI_BIG_GLOBALS->ulDrawMask = ulSavedDrawMask;
    GLI_g_bWorldSpriteFlag = 0;
    GLI_g_bDrawingWorldSprite = 0;
}

/* 0x10b170 : deux triangles du monde (p_fA1, p_fB1, p_fC1) et (p_fA2, p_fB2, p_fC2), positions recopiées telles
 * quelles, blancs à l'alpha global, coordonnées de texture (xU1, xV1) (xU2, xV1) (xU2, xV2) puis (xU3, xV3)
 * (xU4, xV3) (xU4, xV4) ; matériau p_vMaterial (son type mis au masque -1025), matrice monde identité, dessinés tout
 * de suite. Le masque de dessin n'est pas rétabli. p_stVpt n'est pas lu.
 * EN: two world triangles (p_fA1, p_fB1, p_fC1) and (p_fA2, p_fB2, p_fC2), positions copied as
 * is, white at global alpha, texture coordinates (xU1, xV1) (xU2, xV1) (xU2, xV2) then (xU3, xV3)
 * (xU4, xV3) (xU4, xV4); material p_vMaterial (its type set to mask -1025), identity world matrix, drawn
 * immediately. The draw mask is not restored. p_stVpt is not read. */
void GLI_vDrawWorldTwoTrianglesWithUVs(GLD_tdstViewportAttributes *p_stVpt, float *p_fA1, float *p_fB1,
                                       float *p_fC1, float xU1, float xV1, float xU2, float xV2, float *p_fA2,
                                       float *p_fB2, float *p_fC2, float xU3, float xV3, float xU4, float xV4,
                                       void *p_vMaterial)
{
    ubiU32 ulColor;

    (void)p_stVpt;
    GLI_vEndWorldSprites();
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = (GLI_tdstMaterial *)p_vMaterial;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->xMaterialType = GLI_C_ulDrawMaskTwoTriangles;
    GLI_BIG_GLOBALS->ulDrawMask = GLI_C_ulDrawMaskTwoTriangles;
    GLI_BIG_GLOBALS->ulCurrentDrawMask = GLI_C_ulDrawMaskTwoTriangles;
    GLI_DRV_vBeginNewLightSet();
    GLI_vDoMaterialSelection();
    GLI_BIG_GLOBALS->bTextureWithAlpha = 1;
    if (GLI_BIG_GLOBALS->ulRenderFlags & GLI_C_ulRenderFlagTransparentV8) {
        GLI_fn_vSetRenderParametersBeforeTransparencyFace();
        GLI_vDoTransparentTextureSelection();
    }
    if ((ubiU32)(GLI_g_lNbVerticesInVB3D + 12) >> 2 >= GLI_C_ulMaxWorldQuadsV8) {
        GLI_g_lNbVerticesInVB3D = 0;
        GLI_g_lFirstUndrawnVertexInVB3D = 0;
    }
    if (IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_WORLD, &GLI_DX8_g_stIdentityMatrix) < 0)
        return;
    GLI_BIG_GLOBALS->p_stCurrentObject = NULL;
    if (!GLI_fn_bLockWorldVerticesV8(6))
        return;
    R3_MemMove(&GLI_M_stWorldVertexV8(0).fX, p_fA1, sizeof(MTH3D_tdstVector));
    R3_MemMove(&GLI_M_stWorldVertexV8(1).fX, p_fB1, sizeof(MTH3D_tdstVector));
    R3_MemMove(&GLI_M_stWorldVertexV8(2).fX, p_fC1, sizeof(MTH3D_tdstVector));
    R3_MemMove(&GLI_M_stWorldVertexV8(3).fX, p_fA2, sizeof(MTH3D_tdstVector));
    R3_MemMove(&GLI_M_stWorldVertexV8(4).fX, p_fB2, sizeof(MTH3D_tdstVector));
    R3_MemMove(&GLI_M_stWorldVertexV8(5).fX, p_fC2, sizeof(MTH3D_tdstVector));
    ulColor = (GLI_fn_ulFloatToU32V8(GLI_C_xColorScale * GLI_BIG_GLOBALS->xGlobalAlpha) << 24) | 0x00FFFFFFu;
    GLI_M_stWorldVertexV8(5).ulColor = ulColor;
    GLI_M_stWorldVertexV8(4).ulColor = ulColor;
    GLI_M_stWorldVertexV8(3).ulColor = ulColor;
    GLI_M_stWorldVertexV8(2).ulColor = ulColor;
    GLI_M_stWorldVertexV8(1).ulColor = ulColor;
    GLI_M_stWorldVertexV8(0).ulColor = ulColor;
    GLI_M_stWorldVertexV8(0).fU = xU1;
    GLI_M_stWorldVertexV8(1).fU = xU2;
    GLI_M_stWorldVertexV8(2).fU = xU2;
    GLI_M_stWorldVertexV8(3).fU = xU3;
    GLI_M_stWorldVertexV8(4).fU = xU4;
    GLI_M_stWorldVertexV8(5).fU = xU4;
    GLI_M_stWorldVertexV8(0).fV = xV1;
    GLI_M_stWorldVertexV8(1).fV = xV1;
    GLI_M_stWorldVertexV8(2).fV = xV2;
    GLI_M_stWorldVertexV8(3).fV = xV3;
    GLI_M_stWorldVertexV8(4).fV = xV3;
    GLI_M_stWorldVertexV8(5).fV = xV4;
    IDirect3DVertexBuffer8_Unlock(GLI_g_p_stVB3DVertexBuffer);
    GLI_fn_vResetTextureTransformV8();
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, GLI_g_p_stVB3DVertexBuffer, sizeof(GLI_tdstVertex3D));
    IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, GLI_C_ulVertex3DFVFV8);
    IDirect3DDevice8_DrawPrimitive(GLI_DX8_g_p_stDevice, D3DPT_TRIANGLELIST, (ubiU32)GLI_g_lNbVerticesInVB3D, 2);
    {
        ubiS32 lNb = GLI_g_lNbVerticesInVB3D + 6;
        ubiS32 lFirst = GLI_g_lFirstUndrawnVertexInVB3D + 6;

        GLI_g_lNbVerticesInVB3D = lNb;
        GLI_g_lFirstUndrawnVertexInVB3D = lFirst;
    }
}

/* 0x103e90 : sprite du monde à plat dans le plan (p_stAxis1, p_stAxis2), centré en p_stPos et tourné de xAngle dans
 * ce plan (demi-tailles xSizeX, xSizeY) ; blanc à l'alpha global, matériau p_stMaterial en rendu transparent,
 * dessiné tout de suite dans le tampon 3D. La matrice monde (axes, leur produit vectoriel, position) est rangée dans
 * BIG->stSpriteMatrix. p_stVpt n'est pas utilisé.
 * EN: world sprite lying flat in the plane (p_stAxis1, p_stAxis2), centered at p_stPos and rotated by xAngle in
 * this plane (half-sizes xSizeX, xSizeY); white at global alpha, material p_stMaterial in transparent
 * rendering, drawn immediately in the 3D buffer. The world matrix (axes, their cross product, position) is
 * stored in BIG->stSpriteMatrix. p_stVpt is not used. */
void GLI_vDrawWorldOrthoPlanarOrientedSprite(MTH3D_tdstVector *p_stPos, GLI_tdstMaterial *p_stMaterial, float xSizeX,
                                             float xSizeY, GLD_tdstViewportAttributes *p_stVpt,
                                             MTH3D_tdstVector *p_stAxis1, MTH3D_tdstVector *p_stAxis2, float xAngle)
{
    GLI_tdstD3DMatrix *p_stM;
    ubiU32 ulSavedDrawMask = GLI_BIG_GLOBALS->ulDrawMask;
    float a1x, a1y, a1z, a2x, a2y, a2z, xNX, xNY, xNZ, xCos, xSin, xX, xY;
    ubiU32 ulColor;

    (void)p_stVpt;
    GLI_g_bWorldSpriteFlag = 1;
    GLI_g_xWorldSpriteParam = 1.0f;
    GLI_g_bDrawingWorldSprite = 1;
    GLI_g_ucWorldSpriteResult = 0;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = p_stMaterial;
    {
        ubiU32 ulType = GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->xMaterialType;

        GLI_BIG_GLOBALS->ulCurrentDrawMask = ulType;
        GLI_BIG_GLOBALS->ulDrawMask = ulType;
    }
    GLI_vDoMaterialSelection();
    GLI_BIG_GLOBALS->bTextureWithAlpha = 1;
    GLI_BIG_GLOBALS->ulUnknown5a650 = 1;
    GLI_DRV_vBeginNewLightSet();
    GLI_fn_vSetRenderParametersBeforeTransparencyFace();
    GLI_vDoTransparentTextureSelection();
    GLI_BIG_GLOBALS->ulUnknown5a650 = 0;
    GLI_BIG_GLOBALS->p_stCurrentObject = NULL;
    p_stM = &GLI_BIG_GLOBALS->stSpriteMatrix;
    GLI_vEndWorldSprites();
    GLI_vDoTransparentTextureSelection();
    if ((ubiU32)(GLI_g_lNbVerticesInVB3D + 4) >> 2 >= GLI_C_ulMaxWorldQuadsV8) {
        GLI_g_lNbVerticesInVB3D = 0;
        GLI_g_lFirstUndrawnVertexInVB3D = 0;
    }
    GLI_fn_vResetTextureTransformV8();
    /* matrice monde : lignes axe 1, axe 2, axe 1 ^ axe 2, position (axes relus après la première écriture)
     * EN: world matrix: rows axis 1, axis 2, axis 1 ^ axis 2, position (axes reread after the first write) */
    a1x = p_stAxis1->xX;
    a2z = p_stAxis2->xZ;
    a1y = p_stAxis1->xY;
    a2x = p_stAxis2->xX;
    a1z = p_stAxis1->xZ;
    a2y = p_stAxis2->xY;
    p_stM->m[0][0] = a1x;
    xNY = R3_FMS(a1z, a2x, a1x * a2z);
    xNZ = R3_FMS(a1x, a2y, a1y * a2x);
    xNX = R3_FMS(a1y, a2z, a1z * a2y);
    p_stM->m[0][1] = p_stAxis1->xY;
    p_stM->m[0][2] = p_stAxis1->xZ;
    p_stM->m[1][0] = p_stAxis2->xX;
    p_stM->m[1][1] = p_stAxis2->xY;
    p_stM->m[1][2] = p_stAxis2->xZ;
    p_stM->m[2][0] = xNX;
    p_stM->m[2][1] = xNY;
    p_stM->m[2][2] = xNZ;
    p_stM->m[2][3] = 0.0f;
    p_stM->m[1][3] = 0.0f;
    p_stM->m[0][3] = 0.0f;
    p_stM->m[3][0] = p_stPos->xX;
    p_stM->m[3][1] = p_stPos->xY;
    p_stM->m[3][2] = p_stPos->xZ;
    p_stM->m[3][3] = 1.0f;
    if (IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_WORLD, p_stM) < 0)
        return;
    xCos = (float)cos(xAngle);
    xSin = (float)sin(xAngle);
    xX = xCos * xSizeX;
    xY = xSin * xSizeY;
    if (!GLI_fn_bLockWorldVerticesV8(4))
        return;
    /* quad tourné : (-Y, X) (-X, -Y) (Y, -X) (X, Y), dans le plan Z = 0
     * EN: rotated quad: (-Y, X) (-X, -Y) (Y, -X) (X, Y), in the Z = 0 plane */
    GLI_M_stWorldVertexV8(3).fX = xX;
    GLI_M_stWorldVertexV8(0).fY = xX;
    GLI_M_stWorldVertexV8(2).fY = -xX;
    GLI_M_stWorldVertexV8(1).fX = -xX;
    GLI_M_stWorldVertexV8(3).fY = xY;
    GLI_M_stWorldVertexV8(2).fX = xY;
    GLI_M_stWorldVertexV8(1).fY = -xY;
    GLI_M_stWorldVertexV8(0).fX = -xY;
    GLI_M_stWorldVertexV8(1).fZ = 0.0f;
    GLI_M_stWorldVertexV8(0).fZ = 0.0f;
    GLI_M_stWorldVertexV8(3).fZ = 0.0f;
    GLI_M_stWorldVertexV8(2).fZ = 0.0f;
    ulColor = ((ubiU32)R3_FloatToS32(GLI_C_xColorScale * GLI_BIG_GLOBALS->xGlobalAlpha) << 24) | 0x00FFFFFFu;
    GLI_M_stWorldVertexV8(3).ulColor = ulColor;
    GLI_M_stWorldVertexV8(2).ulColor = ulColor;
    GLI_M_stWorldVertexV8(1).ulColor = ulColor;
    GLI_M_stWorldVertexV8(0).ulColor = ulColor;
    GLI_M_stWorldVertexV8(0).fU = 1.0f;
    GLI_M_stWorldVertexV8(1).fU = 0.0f;
    GLI_M_stWorldVertexV8(2).fU = 0.0f;
    GLI_M_stWorldVertexV8(3).fU = 1.0f;
    GLI_M_stWorldVertexV8(0).fV = 0.0f;
    GLI_M_stWorldVertexV8(1).fV = 0.0f;
    GLI_M_stWorldVertexV8(2).fV = 1.0f;
    GLI_M_stWorldVertexV8(3).fV = 1.0f;
    IDirect3DVertexBuffer8_Unlock(GLI_g_p_stVB3DVertexBuffer);
    GLI_fn_vResetTextureTransformV8();
    IDirect3DDevice8_SetIndices(GLI_DX8_g_p_stDevice, GLI_g_p_stQuadIndexBuffer, (ubiU32)GLI_g_lNbVerticesInVB3D);
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, GLI_g_p_stVB3DVertexBuffer, sizeof(GLI_tdstVertex3D));
    IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, GLI_C_ulVertex3DFVFV8);
    IDirect3DDevice8_DrawIndexedPrimitive(GLI_DX8_g_p_stDevice, D3DPT_TRIANGLELIST, 0, 4, 0, 2);
    {
        ubiS32 lNb = GLI_g_lNbVerticesInVB3D + 4;
        ubiS32 lFirst = GLI_g_lFirstUndrawnVertexInVB3D + 4;

        GLI_g_lNbVerticesInVB3D = lNb;
        GLI_g_lFirstUndrawnVertexInVB3D = lFirst;
    }
    GLI_BIG_GLOBALS->ulDrawMask = ulSavedDrawMask;
    GLI_g_bWorldSpriteFlag = 0;
    GLI_g_bDrawingWorldSprite = 0;
}

/* ==== Étage suivant d'un matériau multitexture (rendu en plusieurs passes) ===============================
 * EN: ==== Next stage of a multitexture material (multi-pass rendering) ======================================= */

/* Valeurs spéciales d'un élément de triangles indexés pour le pilote : ses données Direct3D (GLI_tdstDX8ElementData,
 * pointées par GEO_tdstElementIndexedTriangles.p_stDX8Data ; DoCopyLM0 y lit le même champ)
 * EN: Special values of an indexed triangles element for the driver: its Direct3D data (GLI_tdstDX8ElementData,
 * pointed to by GEO_tdstElementIndexedTriangles.p_stDX8Data; DoCopyLM0 reads the same field there) */
typedef GLI_tdstDX8ElementData GLI_DX8_tdstSpecialValueForIndexedTrianglesElement;

extern GLI_tdstMultiTextureMaterial *GLI_g_p_stCurrentMultiMaterial;
extern GLI_tdstD3DMatrix GLI_DX8_g_stTextureMatrix;
extern ubiS8 GLI_g_bZFuncEqual;

ubiU32 GrassFX_bInProgress(void);
void WAT_vRenderTextures(void);

#define GLI_C_ucMultiStageNext 0x40             /* c_Flags : un étage suit (sinon : carte d'éclairage, supposé)
                                                 * EN: c_Flags: a stage follows (otherwise: lightmap, assumed) */
#define GLI_C_ucTexOpNoneV8 255                 /* étage inutilisé : passer au suivant
                                                 * EN: unused stage: move to the next */
#define GLI_C_ucTexOpReflectionV8 9             /* étage de reflet : passer au suivant (supposé)
                                                 * EN: reflection stage: move to the next (assumed) */
#define GLI_C_ucTexOpWater 10                   /* étage de l'eau (WAT_vRenderTextures, supposé)
                                                 * EN: water stage (WAT_vRenderTextures, assumed) */
#define GLI_C_ucColorOpModulate 2               /* c_ColorOperator : couleur de la texture × couleur des sommets
                                                 * EN: c_ColorOperator: texture color × vertex color */
#define GLI_C_ulTexPropTileMask 3u              /* ulTextureProperties : répétition en U (1), en V (2)
                                                 * EN: ulTextureProperties: repeat in U (1), in V (2) */
#define GLI_C_ulSFXWaterV8 2u                   /* ulSFXOptions / ulSFXCaps : eau
                                                 * EN: ulSFXOptions / ulSFXCaps: water */
#define GLI_C_ulNoLightMapUVSet 0xFFFFFFFFu
#define GLI_C_ulPrepareModeNoLightMap 6         /* ulMode : pas de passe de carte d'éclairage (supposé)
                                                 * EN: ulMode: no lightmap pass (assumed) */
#define GLI_C_ulPrepareModeCharacter 7          /* ulMode : passe permise pendant l'envoi d'un personnage (supposé)
                                                 * EN: ulMode: pass allowed while a character is being sent (assumed) */
#define GLI_C_ucUVSourceEnvV8 4                 /* c_UVSource : coordonnées calculées depuis les normales
                                                 * EN: c_UVSource: coordinates computed from the normals */
#define GLI_C_xEnvMapScaleV8 0.5f
#define D3DTOP_SELECTARG1_V8 2
#define D3DTOP_MODULATE_V8 4
#define D3DBLEND_SRCCOLOR 3
#define D3DBLEND_DESTCOLOR 9
#define D3DCMP_EQUAL_V8 3
#define D3DCMP_LESSEQUAL_V8 4
#define D3DTADDRESS_WRAP_V8 1
#define D3DTADDRESS_CLAMP_V8 3
#define D3DTTFF_COUNT2_V8 2
#define D3DTSS_TCI_CAMERASPACENORMAL_V8 0x10000u
#define D3DTS_TEXTURE0_V8 16

/* Opérateurs de l'étage 0 (texture puis couleur des sommets pour les deux arguments)
 * EN: Stage 0 operators (texture then vertex color for both arguments) */
static void GLI_fn_vSetStage0Ops(ubiU32 ulColorOp, ubiU32 ulAlphaOp)
{
    GLI_tdstDX8StageState *p_stStage = &GLI_DX8_g_stTextureStages.a_stStages[0];

    GLI_fn_vSetTSS(0, &p_stStage->ulColorOp, D3DTSS_COLOROP, ulColorOp);
    GLI_fn_vSetTSS(0, &p_stStage->ulColorArg1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    GLI_fn_vSetTSS(0, &p_stStage->ulColorArg2, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    GLI_fn_vSetTSS(0, &p_stStage->ulAlphaOp, D3DTSS_ALPHAOP, ulAlphaOp);
    GLI_fn_vSetTSS(0, &p_stStage->ulAlphaArg1, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    GLI_fn_vSetTSS(0, &p_stStage->ulAlphaArg2, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
}

/* Passe : test alpha, mélange, opérateurs de l'étage 0, facteurs de mélange
 * EN: Pass: alpha test, blending, stage 0 operators, blend factors */
static void GLI_fn_vSetPassStates(ubiU32 ulAlphaTest, ubiU32 ulAlphaBlend, ubiU32 ulColorOp, ubiU32 ulAlphaOp,
                                  ubiU32 ulSrcBlend, ubiU32 ulDestBlend)
{
    GLI_fn_vSetRS(D3DRS_ALPHATESTENABLE, &GLI_DX8_g_stRenderStates.ulAlphaTestEnable, ulAlphaTest);
    GLI_fn_vSetRS(D3DRS_ALPHABLENDENABLE, &GLI_DX8_g_stRenderStates.ulAlphaBlendEnable, ulAlphaBlend);
    GLI_fn_vSetStage0Ops(ulColorOp, ulAlphaOp);
    GLI_fn_vSetRS(D3DRS_SRCBLEND, &GLI_DX8_g_stRenderStates.ulSrcBlend, ulSrcBlend);
    GLI_fn_vSetRS(D3DRS_DESTBLEND, &GLI_DX8_g_stRenderStates.ulDestBlend, ulDestBlend);
}

/* Répétition de la texture sur l'étage 0 | EN: Texture repeat on stage 0 */
static void GLI_fn_vSetStage0Addressing(ubiU32 ulAddressU, ubiU32 ulAddressV)
{
    GLI_tdstDX8StageState *p_stStage = &GLI_DX8_g_stTextureStages.a_stStages[0];

    GLI_fn_vSetTSS(0, &p_stStage->ulAddressU, D3DTSS_ADDRESSU, ulAddressU);
    GLI_fn_vSetTSS(0, &p_stStage->ulAddressV, D3DTSS_ADDRESSV, ulAddressV);
}

/* Transformation des coordonnées de texture de l'étage ulStage, rangée en flottant
 * EN: Texture coordinate transform of stage ulStage, stored as float */
static void GLI_fn_vSetStageTextureTransform(ubiU32 ulStage, ubiU32 ulFlags)
{
    GLI_tdstDX8StageState *p_stStage = &GLI_DX8_g_stTextureStages.a_stStages[ulStage];

    if ((float)ulFlags != p_stStage->xTextureTransformFlags) {
        IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, ulStage, D3DTSS_TEXTURETRANSFORMFLAGS, ulFlags);
        p_stStage->xTextureTransformFlags = (float)ulFlags;
    }
}
#define GLI_fn_vSetStage0TextureTransform(ulFlags) GLI_fn_vSetStageTextureTransform(0, (ulFlags))

/* Matrice de la carte d'éclairage sur l'étage ulStage : identité (2 x 2, sans défilement) ; la transformation des
 * coordonnées n'est coupée que si GLI_g_bTextureTransformUsed est nul (qui passe alors à 1) ; sans répétition
 * EN: Lightmap matrix on stage ulStage: identity (2 x 2, without scrolling); the coordinate transform
 * is only turned off if GLI_g_bTextureTransformUsed is zero (which then becomes 1); without repeat */
static void GLI_fn_vSetLightMapMatrix(ubiU32 ulStage)
{
    GLI_tdstDX8StageState *p_stStage = &GLI_DX8_g_stTextureStages.a_stStages[ulStage];
    GLI_tdstD3DMatrix *p_stM = &GLI_DX8_g_stTextureMatrix;
    ubiU32 ulUsed = GLI_g_bTextureTransformUsed;

    p_stM->m[2][0] = 0.0f;
    p_stM->m[0][0] = 1.0f;
    p_stM->m[1][1] = 1.0f;
    p_stM->m[2][1] = 0.0f;
    p_stM->m[0][1] = 0.0f;
    p_stM->m[1][0] = 0.0f;
    if (ulUsed == 0) {
        GLI_fn_vSetStageTextureTransform(ulStage, D3DTTFF_DISABLE);
        GLI_g_bTextureTransformUsed = 1;
    }
    IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_TEXTURE0_V8 + ulStage, p_stM);
    GLI_fn_vSetTSS(ulStage, &p_stStage->ulAddressU, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP_V8);
    GLI_fn_vSetTSS(ulStage, &p_stStage->ulAddressV, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP_V8);
}

/* Passe de l'étage courant (GLI_g_p_stCurrentMultiMaterial) selon son opérateur ; faux : pas de mélange par les
 * sommets à régler (fin directe), vrai : suite commune (coordonnées, matrice, texture)
 * EN: Pass of the current stage (GLI_g_p_stCurrentMultiMaterial) according to its operator; false: no blending by
 * the vertices to set up (direct end), true: common continuation (coordinates, matrix, texture) */
static void GLI_fn_vPrepareStagePass(ubiU32 ulMode)
{
    GLI_tdstMultiTextureMaterial *p_stMM = GLI_g_p_stCurrentMultiMaterial;
    GEO_tdstGeometricObject *p_stObj;
    ACP_tdxBool bModulate = p_stMM->c_ColorOperator == GLI_C_ucColorOpModulate;

    switch (p_stMM->c_Operator) {
    case GLI_C_ucTexOpModulate:
        /* passe opaque, puis transparence des sommets si l'objet en a pour cet étage
         * EN: opaque pass, then vertex transparency if the object has any for this stage */
        GLI_fn_vSetPassStates(0, 0, bModulate ? D3DTOP_MODULATE_V8 : D3DTOP_SELECTARG1_V8,
                              bModulate ? D3DTOP_MODULATE_V8 : D3DTOP_SELECTARG1_V8, D3DBLEND_ONE, D3DBLEND_ZERO);
        p_stObj = GLI_BIG_GLOBALS->p_stCurrentObject;
        if (p_stObj == NULL || p_stObj->d_dfVertexTransparency == NULL || p_stObj->bVT_Used_As_Sinus_Percent != 0
            || ((void **)p_stObj->d_dfVertexTransparency)[GLI_g_p_stCurrentMultiMaterial->ulVTSource] == NULL)
            break;
        GLI_fn_vSetPassStates(0, 1, ulMode != 0 ? D3DTOP_SELECTARG1_V8 : D3DTOP_MODULATE_V8, D3DTOP_MODULATE_V8,
                              D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA);
        break;
    case GLI_C_ucTexOpModulateAlpha:
        GLI_fn_vSetPassStates(0, 1, bModulate ? D3DTOP_MODULATE_V8 : D3DTOP_SELECTARG1_V8, D3DTOP_MODULATE_V8,
                              D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA);
        GLI_fn_vSetRS(D3DRS_ZWRITEENABLE, &GLI_DX8_g_stRenderStates.ulZWriteEnable, 0);
        break;
    case GLI_C_ucTexOpSelect:
        GLI_fn_vSetPassStates(0, 1, D3DTOP_SELECTARG1_V8, D3DTOP_MODULATE_V8, D3DBLEND_SRCALPHA, D3DBLEND_ONE);
        GLI_fn_vSetRS(D3DRS_FOGENABLE, &GLI_DX8_g_stRenderStates.ulFogEnable, 0);
        break;
    case GLI_C_ucTexOpAddColor:
        GLI_fn_vSetPassStates(0, 1, D3DTOP_MODULATE_V8, D3DTOP_MODULATE_V8, D3DBLEND_SRCALPHA, D3DBLEND_ONE);
        GLI_fn_vSetRS(D3DRS_FOGENABLE, &GLI_DX8_g_stRenderStates.ulFogEnable, 0);
        break;
    case GLI_C_ucTexOpDisable:
        GLI_fn_vSetPassStates(0, 1, D3DTOP_SELECTARG1_V8, D3DTOP_SELECTARG1_V8, D3DBLEND_DESTCOLOR, D3DBLEND_ZERO);
        break;
    case GLI_C_ucTexOpBlend:
        GLI_fn_vSetPassStates(0, 1, D3DTOP_SELECTARG1_V8, D3DTOP_SELECTARG1_V8, D3DBLEND_DESTCOLOR,
                              D3DBLEND_SRCCOLOR);
        break;
    case GLI_C_ucTexOpEnvironmentMap:
        GLI_fn_vSetPassStates(1, 0, bModulate ? D3DTOP_MODULATE_V8 : D3DTOP_SELECTARG1_V8,
                              bModulate ? D3DTOP_MODULATE_V8 : D3DTOP_SELECTARG1_V8, D3DBLEND_ONE, D3DBLEND_ZERO);
        break;
    case GLI_C_ucTexOpWater:
        if ((GLI_BIG_GLOBALS->ulSFXOptions & GLI_C_ulSFXWaterV8) == GLI_C_ulSFXWaterV8
            && (GLI_BIG_GLOBALS->ulSFXCaps & GLI_C_ulSFXWaterV8) == GLI_C_ulSFXWaterV8)
            WAT_vRenderTextures();
        break;
    default:
        break;
    }
}

/* Texture de l'étage 0 : celle de l'étage courant | EN: Stage 0 texture: that of the current stage */
static void GLI_fn_vSetStage0Texture(void)
{
    GLI_tdstDX8StageState *p_stStage = &GLI_DX8_g_stTextureStages.a_stStages[0];

    if (p_stStage->p_stTexture != GLI_g_p_stCurrentMultiMaterial->pst_Texture->p_stSpecParam) {
        IDirect3DDevice8_SetTexture(GLI_DX8_g_p_stDevice, 0, GLI_g_p_stCurrentMultiMaterial->pst_Texture->p_stSpecParam);
        p_stStage->p_stTexture = GLI_g_p_stCurrentMultiMaterial->pst_Texture->p_stSpecParam;
    }
}

/* Coordonnées et matrice de texture de l'étage 0 d'après l'étage courant
 * EN: Stage 0 texture coordinates and matrix according to the current stage */
static void GLI_fn_vSetStage0Coordinates(void)
{
    GLI_tdstMultiTextureMaterial *p_stMM = GLI_g_p_stCurrentMultiMaterial;
    GLI_tdstDX8StageState *p_stStage = &GLI_DX8_g_stTextureStages.a_stStages[0];
    GLI_tdstD3DMatrix *p_stM = &GLI_DX8_g_stTextureMatrix;
    ubiU8 ucSource = p_stMM->c_UVSource;

    if (ucSource < GLI_C_ucUVSourceEnvV8) {
        if ((float)ucSource != p_stStage->xTexCoordIndex) {
            IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 0, D3DTSS_TEXCOORDINDEX, ucSource);
            p_stStage->xTexCoordIndex = (float)p_stMM->c_UVSource;
        }
    } else if (ucSource == GLI_C_ucUVSourceEnvV8) {
        if ((float)D3DTSS_TCI_CAMERASPACENORMAL_V8 != p_stStage->xTexCoordIndex) {
            IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 0, D3DTSS_TEXCOORDINDEX,
                                                  D3DTSS_TCI_CAMERASPACENORMAL_V8);
            p_stStage->xTexCoordIndex = (float)D3DTSS_TCI_CAMERASPACENORMAL_V8;
        }
    }
    if (p_stMM->c_UVSource == GLI_C_ucUVSourceEnvV8) {
        /* environnement : normale de [-1, 1] vers [0, 1] | EN: environment: normal from [-1, 1] to [0, 1] */
        p_stM->m[0][0] = GLI_C_xEnvMapScaleV8;
        p_stM->m[1][0] = 0.0f;
        p_stM->m[0][1] = 0.0f;
        p_stM->m[1][1] = GLI_C_xEnvMapScaleV8;
        p_stM->m[2][0] = 0.0f;
        p_stM->m[2][1] = 0.0f;
        p_stM->m[3][0] = GLI_C_xEnvMapScaleV8;
        p_stM->m[3][1] = GLI_C_xEnvMapScaleV8;
    } else {
        /* rotation, échelle et défilement de l'étage | EN: rotation, scale and scrolling of the stage */
        float xCos = p_stMM->xCurrentCosAngle, xScaleU = p_stMM->xScaleU, xSin, xScaleV;

        p_stM->m[0][0] = xCos * xScaleU;
        xSin = p_stMM->xCurrentSinAngle;
        p_stM->m[1][0] = xSin * xScaleU;
        xScaleV = p_stMM->xScaleV;
        p_stM->m[0][1] = -xSin * xScaleV;
        p_stM->m[1][1] = xCos * xScaleV;
        p_stM->m[2][0] = p_stMM->xCurrentPosU;
        p_stM->m[2][1] = p_stMM->xCurrentPosV;
    }
    GLI_fn_vSetStage0TextureTransform(D3DTTFF_COUNT2_V8);
    IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_TEXTURE0_V8, p_stM);
}

/* Passe de la carte d'éclairage : couleur de la carte × image (mélange DESTCOLOR, SRCCOLOR), coordonnées du jeu de
 * l'élément, matrice identité, sans répétition. Marque la carte comme envoyée (BIG->bLightMapSent).
 * EN: Lightmap pass: lightmap color × image (DESTCOLOR, SRCCOLOR blending), coordinates of the element's
 * set, identity matrix, without repeat. Marks the map as sent (BIG->bLightMapSent). */
static void GLI_fn_vPrepareLightMapPass(GLI_tdstMultiTextureMaterial *p_stMM,
                                        GLI_DX8_tdstSpecialValueForIndexedTrianglesElement *p_stSpecial)
{
    GLI_tdstDX8StageState *p_stStage = &GLI_DX8_g_stTextureStages.a_stStages[0];
    void *p_vTexture;

    if (p_stMM->c_Operator == GLI_C_ucTexOpEnvironmentMap && GLI_g_bZFuncEqual == 0) {
        if (GrassFX_bInProgress() != 0) {
            GLI_fn_vSetRS(D3DRS_ZFUNC, &GLI_DX8_g_stRenderStates.ulZFunc, D3DCMP_LESSEQUAL_V8);
            GLI_g_bZFuncEqual = 0;
        } else {
            GLI_fn_vSetRS(D3DRS_ZFUNC, &GLI_DX8_g_stRenderStates.ulZFunc, D3DCMP_EQUAL_V8);
            GLI_g_bZFuncEqual = 1;
        }
    }
    GLI_fn_vSetPassStates(0, 1, D3DTOP_MODULATE_V8, D3DTOP_MODULATE_V8, D3DBLEND_DESTCOLOR, D3DBLEND_SRCCOLOR);
    p_vTexture = GLI_BIG_GLOBALS->p_stLightMap->p_stSpecParam;
    if (p_stStage->p_stTexture != p_vTexture) {
        IDirect3DDevice8_SetTexture(GLI_DX8_g_p_stDevice, 0, p_vTexture);
        p_stStage->p_stTexture = GLI_BIG_GLOBALS->p_stLightMap->p_stSpecParam;
    }
    if (p_stStage->xTexCoordIndex != (float)p_stSpecial->ulLightMapUVSet) {
        IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 0, D3DTSS_TEXCOORDINDEX,
                                              p_stSpecial->ulLightMapUVSet);
        p_stStage->xTexCoordIndex = (float)p_stSpecial->ulLightMapUVSet;
    }
    GLI_fn_vSetLightMapMatrix(0);
    GLI_BIG_GLOBALS->bLightMapSent = 1;
}

/* 0xef020 : prépare la passe suivante d'un matériau multitexture. Si un étage suit, GLI_g_p_stCurrentMultiMaterial
 * y passe et l'étage 0 du pilote en reçoit les états (mélange selon l'opérateur, répétition, coordonnées, matrice
 * et texture) : vrai ; les étages inutilisés ou de reflet sont sautés (*p_ulIndex avance). Sinon, passe de la carte
 * d'éclairage de l'objet s'il en a une et qu'elle n'a pas encore été envoyée (vrai) ; à défaut, étage 0 remis en
 * texture × sommets et test de profondeur rétabli : faux (pendant l'envoi d'un personnage, faux sans rien régler
 * tant que la carte n'a pas été envoyée, sauf en mode 7).
 *
 * EN: prepare the next pass of a multitexture material. If a stage follows, GLI_g_p_stCurrentMultiMaterial
 * moves to it and stage 0 of the driver receives its states (blending according to the operator, repeat,
 * coordinates, matrix and texture): true; unused or reflection stages are skipped (*p_ulIndex advances).
 * Otherwise, lightmap pass of the object if it has one and it has not yet been sent (true); failing that, stage 0
 * reset to texture × vertex and depth test restored: false (while a character is being sent, false without
 * setting anything as long as the map has not been sent, except in mode 7). */
ACP_tdxBool GLI_DX8_bPrepareNextRenderState(ubiU32 *p_ulIndex,
                                            GLI_DX8_tdstSpecialValueForIndexedTrianglesElement *p_stSpecial,
                                            ubiU32 ulMode)
{
    GLI_tdstMultiTextureMaterial *p_stMM = GLI_g_p_stCurrentMultiMaterial;

    if (p_stMM->c_Flags & GLI_C_ucMultiStageNext) {
        /* étage suivant | EN: next stage */
        if (p_stMM->c_Operator == GLI_C_ucTexOpEnvironmentMap && GLI_g_bZFuncEqual == 0) {
            GLI_fn_vSetRS(D3DRS_ZFUNC, &GLI_DX8_g_stRenderStates.ulZFunc, D3DCMP_EQUAL_V8);
            GLI_g_bZFuncEqual = 1;
        }
        p_stMM = ++GLI_g_p_stCurrentMultiMaterial;
        if (p_stMM->c_Operator != GLI_C_ucTexOpNoneV8) {
            switch (p_stMM->ulTextureProperties & GLI_C_ulTexPropTileMask) {
            case 0: GLI_fn_vSetStage0Addressing(D3DTADDRESS_CLAMP_V8, D3DTADDRESS_CLAMP_V8); break;
            case 1: GLI_fn_vSetStage0Addressing(D3DTADDRESS_WRAP_V8, D3DTADDRESS_CLAMP_V8); break;
            case 2: GLI_fn_vSetStage0Addressing(D3DTADDRESS_CLAMP_V8, D3DTADDRESS_WRAP_V8); break;
            default: GLI_fn_vSetStage0Addressing(D3DTADDRESS_WRAP_V8, D3DTADDRESS_WRAP_V8); break;
            }
        }
        if (GLI_BIG_GLOBALS->bFogIsOn != 0)
            GLI_fn_vSetRS(D3DRS_FOGENABLE, &GLI_DX8_g_stRenderStates.ulFogEnable, 1);
        p_stMM = GLI_g_p_stCurrentMultiMaterial;
        if (p_stMM->c_Operator == GLI_C_ucTexOpReflectionV8 || p_stMM->c_Operator == GLI_C_ucTexOpNoneV8) {
            (*p_ulIndex)++;
            return GLI_DX8_bPrepareNextRenderState(p_ulIndex, p_stSpecial, ulMode);
        }
        GLI_fn_vPrepareStagePass(ulMode);
        GLI_fn_vSetStage0Coordinates();
        GLI_fn_vSetStage0Texture();
        return 1;
    }
    /* plus d'étage : carte d'éclairage | EN: no more stages: lightmap */
    if (GLI_BIG_GLOBALS->d_xRLILightMapU != NULL && GLI_BIG_GLOBALS->bLightMapSent == 0 && p_stMM->pst_Texture != NULL
        && GLI_BIG_GLOBALS->p_stLightMap != NULL && p_stSpecial->ulLightMapUVSet != GLI_C_ulNoLightMapUVSet
        && ulMode != GLI_C_ulPrepareModeNoLightMap) {
        GLI_fn_vPrepareLightMapPass(p_stMM, p_stSpecial);
        return 1;
    }
    if (GLI_GetSendingACharacter() != 0 && GLI_BIG_GLOBALS->bLightMapSent == 0
        && ulMode != GLI_C_ulPrepareModeCharacter)
        return 0;
    GLI_fn_vSetStage0Ops(D3DTOP_MODULATE_V8, D3DTOP_MODULATE_V8);
    if (GLI_g_bZFuncEqual != 0) {
        GLI_fn_vSetRS(D3DRS_ZFUNC, &GLI_DX8_g_stRenderStates.ulZFunc, D3DCMP_LESSEQUAL_V8);
        GLI_g_bZFuncEqual = 0;
    }
    return 0;
}

/* ==== Copie d'étages : texture et carte d'éclairage ======================================================
 * EN: ==== Stage copy: texture and lightmap =================================================================== */

#define GLI_C_ulReflectionNoLightMap 0x40u      /* ulReflectionType : pas de carte d'éclairage sur l'étage 1 (supposé)
                                                 * EN: ulReflectionType: no lightmap on stage 1 (assumed) */
#define D3DTOP_MODULATE2X_V8 5
#define D3DTA_CURRENT_V8 1

/* Répétition de la texture de l'étage courant sur l'étage 0 (bits de répétition en U et en V)
 * EN: Repeat of the current stage texture on stage 0 (repeat bits in U and V) */
static void GLI_fn_vSetStage0AddressingFromMaterial(void)
{
    switch (GLI_g_p_stCurrentMultiMaterial->ulTextureProperties & GLI_C_ulTexPropTileMask) {
    case 0: GLI_fn_vSetStage0Addressing(D3DTADDRESS_CLAMP_V8, D3DTADDRESS_CLAMP_V8); break;
    case 1: GLI_fn_vSetStage0Addressing(D3DTADDRESS_WRAP_V8, D3DTADDRESS_CLAMP_V8); break;
    case 2: GLI_fn_vSetStage0Addressing(D3DTADDRESS_CLAMP_V8, D3DTADDRESS_WRAP_V8); break;
    default: GLI_fn_vSetStage0Addressing(D3DTADDRESS_WRAP_V8, D3DTADDRESS_WRAP_V8); break;
    }
}

/* 0xf2530 : étages de la carte d'éclairage, sans mélange ni test alpha, profondeur écrite. Étage 0 : texture du
 * matériau × couleur des sommets, ses coordonnées et sa matrice ; étage 1 (sauf objet marqué sans carte, où l'alpha
 * vient seul de la texture) : résultat × carte d'éclairage × 2, coordonnées du jeu de la carte de l'élément en
 * cours. Matrice identité et sans répétition sur l'étage 1 dans les deux cas.
 * EN: lightmap stages, without blending or alpha test, depth written. Stage 0: material texture
 * × vertex color, its coordinates and matrix; stage 1 (except object marked without a map, where the alpha
 * comes from the texture alone): result × lightmap × 2, coordinates of the map set of the current
 * element. Identity matrix and no repeat on stage 1 in both cases. */
void GLI_DRV_vDoCopyLM0(void)
{
    GEO_tdstGeometricObject *p_stObj = GLI_BIG_GLOBALS->p_stCurrentObject;
    GLI_tdstDX8ElementData *p_stData =
        ((GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[GLI_BIG_GLOBALS->xCurrentElementIndex])
            ->p_stDX8Data;
    GLI_tdstDX8StageState *p_stStage1 = &GLI_DX8_g_stTextureStages.a_stStages[1];

    GLI_fn_vSetRS(D3DRS_ALPHATESTENABLE, &GLI_DX8_g_stRenderStates.ulAlphaTestEnable, 0);
    GLI_fn_vSetRS(D3DRS_ALPHABLENDENABLE, &GLI_DX8_g_stRenderStates.ulAlphaBlendEnable, 0);
    GLI_fn_vSetRS(D3DRS_ZWRITEENABLE, &GLI_DX8_g_stRenderStates.ulZWriteEnable, 1);
    GLI_fn_vSetStage0AddressingFromMaterial();
    if (GLI_BIG_GLOBALS->p_stCurrentObject->ulReflectionType & GLI_C_ulReflectionNoLightMap) {
        GLI_fn_vSetStage0Ops(D3DTOP_MODULATE_V8, D3DTOP_SELECTARG1_V8);
        GLI_fn_vSetStage0Texture();
        GLI_fn_vSetStage0Coordinates();
    } else {
        GLI_fn_vSetStage0Ops(D3DTOP_MODULATE_V8, D3DTOP_MODULATE_V8);
        GLI_fn_vSetStage0Texture();
        GLI_fn_vSetStage0Coordinates();
        GLI_fn_vSetTSS(1, &p_stStage1->ulColorOp, D3DTSS_COLOROP, D3DTOP_MODULATE2X_V8);
        GLI_fn_vSetTSS(1, &p_stStage1->ulColorArg1, D3DTSS_COLORARG1, D3DTA_CURRENT_V8);
        GLI_fn_vSetTSS(1, &p_stStage1->ulColorArg2, D3DTSS_COLORARG2, D3DTA_TEXTURE);
        GLI_fn_vSetTSS(1, &p_stStage1->ulAlphaOp, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1_V8);
        GLI_fn_vSetTSS(1, &p_stStage1->ulAlphaArg1, D3DTSS_ALPHAARG1, D3DTA_CURRENT_V8);
        GLI_fn_vSetTSS(1, &p_stStage1->ulAlphaArg2, D3DTSS_ALPHAARG2, D3DTA_TEXTURE);
        if (p_stStage1->p_stTexture != GLI_BIG_GLOBALS->p_stLightMap->p_stSpecParam) {
            IDirect3DDevice8_SetTexture(GLI_DX8_g_p_stDevice, 1, GLI_BIG_GLOBALS->p_stLightMap->p_stSpecParam);
            p_stStage1->p_stTexture = GLI_BIG_GLOBALS->p_stLightMap->p_stSpecParam;
        }
        if (p_stStage1->xTexCoordIndex != (float)p_stData->ulLightMapUVSet) {
            IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 1, D3DTSS_TEXCOORDINDEX,
                                                  p_stData->ulLightMapUVSet);
            p_stStage1->xTexCoordIndex = (float)p_stData->ulLightMapUVSet;
        }
    }
    GLI_fn_vSetLightMapMatrix(1);
}

/* ==== Choix des textures : rendu transparent =============================================================
 * EN: ==== Texture selection: transparent rendering =========================================================== */

void GLI_DX8_vUseCurrentLightSet(void);

#define D3DTOP_DISABLE_V8 1

/* Paramètres de brouillard demandés transmis au pilote. Sic : l'original teste « (appliqués != demandés ||
 * demandés != NULL) && demandés != NULL », toujours vrai pour des paramètres non nuls : ils sont retransmis à chaque
 * fois (le test « ont changé » voulu est sans effet).
 * EN: Requested fog parameters sent to the driver. Sic: the original tests "(applied != requested ||
 * requested != NULL) && requested != NULL", always true for non-null parameters: they are resent every
 * time (the intended "have changed" test has no effect). */
static void GLI_fn_vSendFogParams(void)
{
    tdstFogParams *p_stFog = GLI_BIG_GLOBALS->p_stFogParams;

    if (p_stFog != NULL) {
        GLI_vSetFogParams(p_stFog);
        GLI_BIG_GLOBALS->p_stAppliedFogParams = GLI_BIG_GLOBALS->p_stFogParams;
    }
}

/* Brouillard selon BIG->bFogIsOn : coupé, ou paramètres transmis et brouillard posé (rien sans paramètres)
 * EN: Fog according to BIG->bFogIsOn: off, or parameters sent and fog set (nothing without parameters) */
static void GLI_fn_vApplyFog(void)
{
    if (GLI_BIG_GLOBALS->bFogIsOn == 0) {
        GLI_fn_vSetRS(D3DRS_FOGENABLE, &GLI_DX8_g_stRenderStates.ulFogEnable, 0);
        return;
    }
    if (GLI_BIG_GLOBALS->p_stFogParams == NULL)
        return;
    GLI_fn_vSendFogParams();
    GLI_fn_vSetRS(D3DRS_FOGENABLE, &GLI_DX8_g_stRenderStates.ulFogEnable, 1);
}

/* La transparence par sommet de l'objet en cours s'applique-t-elle à l'étage courant ?
 * EN: Does the per-vertex transparency of the current object apply to the current stage? */
static ACP_tdxBool GLI_fn_bObjectHasVertexTransparency(void)
{
    GEO_tdstGeometricObject *p_stObj = GLI_BIG_GLOBALS->p_stCurrentObject;

    return p_stObj != NULL && p_stObj->d_dfVertexTransparency != NULL && p_stObj->bVT_Used_As_Sinus_Percent == 0
           && ((void **)p_stObj->d_dfVertexTransparency)[GLI_g_p_stCurrentMultiMaterial->ulVTSource] != NULL;
}

/* Étage 1 coupé (couleur et alpha) | EN: Stage 1 off (color and alpha) */
static void GLI_fn_vDisableStage1(void)
{
    GLI_tdstDX8StageState *p_stStage1 = &GLI_DX8_g_stTextureStages.a_stStages[1];

    GLI_fn_vSetTSS(1, &p_stStage1->ulColorOp, D3DTSS_COLOROP, D3DTOP_DISABLE_V8);
    GLI_fn_vSetTSS(1, &p_stStage1->ulColorArg1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    GLI_fn_vSetTSS(1, &p_stStage1->ulColorArg2, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    GLI_fn_vSetTSS(1, &p_stStage1->ulAlphaOp, D3DTSS_ALPHAOP, D3DTOP_DISABLE_V8);
    GLI_fn_vSetTSS(1, &p_stStage1->ulAlphaArg1, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    GLI_fn_vSetTSS(1, &p_stStage1->ulAlphaArg2, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
}

/* Faces cachées coupées (mode rangé en flottant) | EN: Face culling off (mode stored as float) */
static void GLI_fn_vSetCullNone(void)
{
    if ((float)D3DCULL_NONE != GLI_DX8_g_stRenderStates.xCullMode) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_CULLMODE, D3DCULL_NONE);
        GLI_DX8_g_stRenderStates.xCullMode = (float)D3DCULL_NONE;
    }
}

/* Mélange du premier étage texturé selon son opérateur ; vrai si la transparence par sommet peut s'y ajouter
 * EN: Blending of the first textured stage according to its operator; true if per-vertex transparency can be added */
static ACP_tdxBool GLI_fn_bSetTransparentPass(void)
{
    GLI_tdstMultiTextureMaterial *p_stMM = GLI_g_p_stCurrentMultiMaterial;

    switch (p_stMM->c_Operator) {
    case GLI_C_ucTexOpModulateAlpha:
        GLI_fn_vApplyFog();
        GLI_fn_vSetPassStates(0, 1, p_stMM->c_ColorOperator == GLI_C_ucColorOpModulate ? D3DTOP_MODULATE_V8
                                                                                     : D3DTOP_SELECTARG1_V8,
                              D3DTOP_MODULATE_V8, D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA);
        return 0;
    case GLI_C_ucTexOpEnvironmentMap:
        if (p_stMM->c_ColorOperator == GLI_C_ucColorOpModulate)
            GLI_fn_vSetPassStates(1, 0, D3DTOP_MODULATE_V8, D3DTOP_MODULATE_V8, D3DBLEND_ONE, D3DBLEND_ZERO);
        else
            GLI_fn_vSetPassStates(1, 0, D3DTOP_SELECTARG1_V8, D3DTOP_SELECTARG1_V8, D3DBLEND_ONE, D3DBLEND_ZERO);
        return 0;
    case GLI_C_ucTexOpDisable:
        GLI_fn_vSetPassStates(0, 1, D3DTOP_SELECTARG1_V8, D3DTOP_SELECTARG1_V8, D3DBLEND_DESTCOLOR, D3DBLEND_ZERO);
        return 1;
    case GLI_C_ucTexOpBlend:
        GLI_fn_vSetPassStates(0, 1, D3DTOP_SELECTARG1_V8, D3DTOP_SELECTARG1_V8, D3DBLEND_DESTCOLOR,
                              D3DBLEND_SRCCOLOR);
        return 1;
    case GLI_C_ucTexOpSelect:
        GLI_fn_vSetPassStates(0, 1, D3DTOP_SELECTARG1_V8, D3DTOP_MODULATE_V8, D3DBLEND_SRCALPHA, D3DBLEND_ONE);
        GLI_fn_vSendFogParams();
        GLI_fn_vSetRS(D3DRS_FOGENABLE, &GLI_DX8_g_stRenderStates.ulFogEnable, 0);
        return 0;
    case GLI_C_ucTexOpAddColor:
        GLI_fn_vSetPassStates(0, 1, D3DTOP_MODULATE_V8, D3DTOP_MODULATE_V8, D3DBLEND_SRCALPHA, D3DBLEND_ONE);
        GLI_fn_vSendFogParams();
        GLI_fn_vSetRS(D3DRS_FOGENABLE, &GLI_DX8_g_stRenderStates.ulFogEnable, 0);
        return 0;
    default:
        GLI_fn_vApplyFog();
        GLI_fn_vSetPassStates(0, 1, D3DTOP_MODULATE_V8, D3DTOP_MODULATE_V8, D3DBLEND_SRCALPHA,
                              D3DBLEND_INVSRCALPHA);
        return 0;
    }
}

/* 0xf6d70 : états du rendu transparent du matériau en cours (BIG->p_stCurrentAnimatedMaterial, premier étage) :
 * étage 1 coupé, lumières, sans faces cachées ; selon l'opérateur, mélange et brouillard, puis répétition, texture,
 * coordonnées et matrice de l'étage 0 ; transparence par sommet ajoutée pour les opérateurs 0 et 5. Sans texture :
 * couleur des sommets seule, mélangée par son alpha. Étage inutilisé (255) : rien après les lumières.
 * EN: states of the transparent rendering of the current material (BIG->p_stCurrentAnimatedMaterial, first stage):
 * stage 1 off, lights, without face culling; according to the operator, blending and fog, then repeat, texture,
 * coordinates and matrix of stage 0; per-vertex transparency added for operators 0 and 5. Without texture:
 * vertex color only, blended by its alpha. Unused stage (255): nothing after the lights. */
void GLI_vDoTransparentTextureSelection(void)
{
    GLI_tdstMultiTextureMaterial *p_stMM;
    ACP_tdxBool bVertexTransparency;

    GLI_g_p_stCurrentMultiMaterial = GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->a_stMultiMaterial;
    GLI_fn_vDisableStage1();
    GLI_BIG_GLOBALS->bLightMapSent = 0;
    GLI_DX8_vUseCurrentLightSet();
    GLI_fn_vSetCullNone();
    p_stMM = GLI_g_p_stCurrentMultiMaterial;
    if (p_stMM->c_Operator == GLI_C_ucTexOpNoneV8)
        return;
    if (p_stMM->pst_Texture == NULL || p_stMM->pst_Texture->bIsAvailable == 0) {
        GLI_fn_vApplyFog();
        GLI_fn_vSetPassStates(0, 1, D3DTOP_SELECTARG2_V8, D3DTOP_SELECTARG2_V8, D3DBLEND_SRCALPHA,
                              D3DBLEND_INVSRCALPHA);
        return;
    }
    bVertexTransparency = GLI_fn_bSetTransparentPass();
    GLI_fn_vSetStage0AddressingFromMaterial();
    GLI_fn_vSetStage0Texture();
    GLI_fn_vSetStage0Coordinates();
    if (bVertexTransparency && GLI_fn_bObjectHasVertexTransparency())
        GLI_fn_vSetPassStates(0, 1, D3DTOP_MODULATE_V8, D3DTOP_MODULATE_V8, D3DBLEND_SRCALPHA,
                              D3DBLEND_INVSRCALPHA);
}

/* 0xf5600 : états du rendu des sprites générés (matériau en cours, premier étage) : sans faces cachées, répétition,
 * brouillard, lumières ; mélange et écriture de profondeur selon l'opérateur ; puis coordonnées, matrice et texture
 * de l'étage 0. Sans texture : couleur des sommets mélangée par son alpha, profondeur écrite, étage 0 sans texture.
 * EN: render states of generated sprites (current material, first stage): without face culling, repeat,
 * fog, lights; blending and depth write according to the operator; then coordinates, matrix and texture
 * of stage 0. Without texture: vertex color blended by its alpha, depth written, stage 0 without texture. */
void GLI_vDoTransparentTextureSelectionForSpritegen(void)
{
    GLI_tdstDX8StageState *p_stStage = &GLI_DX8_g_stTextureStages.a_stStages[0];

    GLI_g_p_stCurrentMultiMaterial = GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->a_stMultiMaterial;
    GLI_fn_vSetCullNone();
    if (GLI_g_p_stCurrentMultiMaterial->pst_Texture == NULL) {
        GLI_fn_vSetRS(D3DRS_ZWRITEENABLE, &GLI_DX8_g_stRenderStates.ulZWriteEnable, 1);
        GLI_fn_vSetPassStates(0, 1, D3DTOP_SELECTARG2_V8, D3DTOP_SELECTARG2_V8, D3DBLEND_SRCALPHA,
                              D3DBLEND_INVSRCALPHA);
        if (p_stStage->p_stTexture != NULL) {
            IDirect3DDevice8_SetTexture(GLI_DX8_g_p_stDevice, 0, NULL);
            p_stStage->p_stTexture = NULL;
        }
        return;
    }
    GLI_fn_vSetStage0AddressingFromMaterial();
    GLI_fn_vApplyFog();
    GLI_DX8_vUseCurrentLightSet();
    switch (GLI_g_p_stCurrentMultiMaterial->c_Operator) {
    case GLI_C_ucTexOpModulate:
        GLI_fn_vSetPassStates(0, 0, D3DTOP_MODULATE_V8, D3DTOP_MODULATE_V8, D3DBLEND_ONE, D3DBLEND_ZERO);
        GLI_fn_vSetRS(D3DRS_ZWRITEENABLE, &GLI_DX8_g_stRenderStates.ulZWriteEnable, 1);
        break;
    case GLI_C_ucTexOpModulateAlpha:
        GLI_fn_vSetPassStates(0, 1, D3DTOP_MODULATE_V8, D3DTOP_MODULATE_V8, D3DBLEND_SRCALPHA,
                              D3DBLEND_INVSRCALPHA);
        GLI_fn_vSetRS(D3DRS_ZWRITEENABLE, &GLI_DX8_g_stRenderStates.ulZWriteEnable, 0);
        break;
    case GLI_C_ucTexOpSelect:
        GLI_fn_vSetPassStates(0, 1, D3DTOP_SELECTARG1_V8, D3DTOP_MODULATE_V8, D3DBLEND_SRCALPHA, D3DBLEND_ONE);
        GLI_fn_vSetRS(D3DRS_ZWRITEENABLE, &GLI_DX8_g_stRenderStates.ulZWriteEnable, 0);
        GLI_fn_vSetRS(D3DRS_FOGENABLE, &GLI_DX8_g_stRenderStates.ulFogEnable, 0);
        break;
    case GLI_C_ucTexOpAddColor:
        GLI_fn_vSetPassStates(0, 1, D3DTOP_MODULATE_V8, D3DTOP_MODULATE_V8, D3DBLEND_SRCALPHA, D3DBLEND_ONE);
        GLI_fn_vSetRS(D3DRS_ZWRITEENABLE, &GLI_DX8_g_stRenderStates.ulZWriteEnable, 0);
        GLI_fn_vSetRS(D3DRS_FOGENABLE, &GLI_DX8_g_stRenderStates.ulFogEnable, 0);
        break;
    case GLI_C_ucTexOpDisable:
        GLI_fn_vSetPassStates(0, 1, D3DTOP_SELECTARG1_V8, D3DTOP_SELECTARG1_V8, D3DBLEND_DESTCOLOR, D3DBLEND_ZERO);
        break;
    case GLI_C_ucTexOpBlend:
        GLI_fn_vSetPassStates(0, 1, D3DTOP_SELECTARG1_V8, D3DTOP_SELECTARG1_V8, D3DBLEND_DESTCOLOR,
                              D3DBLEND_SRCCOLOR);
        break;
    case GLI_C_ucTexOpEnvironmentMap:
        GLI_fn_vSetPassStates(1, 0, D3DTOP_MODULATE_V8, D3DTOP_MODULATE_V8, D3DBLEND_ONE, D3DBLEND_ZERO);
        GLI_fn_vSetRS(D3DRS_ZWRITEENABLE, &GLI_DX8_g_stRenderStates.ulZWriteEnable, 1);
        break;
    default:
        break;
    }
    GLI_fn_vSetStage0Coordinates();
    GLI_fn_vSetStage0Texture();
}

/* ==== Choix des textures : rendu opaque ==================================================================
 * EN: ==== Texture selection: opaque rendering ================================================================ */

extern MAT_tdstTransformation *GLI_g_p_stCurrentStackMatrix;

#define GLI_C_ulDrawMaskNoTransparencyV8 0x00000008u /* ulCurrentDrawMask : alpha global ignoré
                                                      * EN: ulCurrentDrawMask: global alpha ignored */
#define GLI_C_ulDrawMaskCullingV8 0x00000400u   /* ulCurrentDrawMask : faces arrière cachées
                                                 * EN: ulCurrentDrawMask: back faces culled */
#define GLI_C_ulDrawMaskBackSideV8 0x00080000u  /* ulCurrentDrawMask : sens des faces inversé (supposé)
                                                 * EN: ulCurrentDrawMask: face winding inverted (assumed) */
#define GLI_C_ulDrawMaskFlipSideV8 0x02000000u  /* ulDrawMask : choix du sens des faces inversé (supposé)
                                                 * EN: ulDrawMask: choice of the face winding inverted (assumed) */
#define GLI_C_ulRenderFlagTransparentV8b 0x8000u
#define GLI_C_xOpaqueAlphaV8 0.98f              /* alpha global en dessous duquel le rendu est transparent
                                                 * EN: global alpha below which rendering is transparent */

/* Mode de faces cachées mémorisé (rangé en flottant) | EN: Cached face culling mode (stored as float) */
static void GLI_fn_vSetCullModeV8(ubiU32 ulCull)
{
    if ((float)ulCull != GLI_DX8_g_stRenderStates.xCullMode) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_CULLMODE, ulCull);
        GLI_DX8_g_stRenderStates.xCullMode = (float)ulCull;
    }
}

/* Faces cachées d'après le masque de dessin, sens inversé pour une caméra miroir (comme gli_v7.c)
 * EN: Faces culled according to the draw mask, winding inverted for a mirror camera (like gli_v7.c) */
static void GLI_fn_vApplyCullingV8(void)
{
    GLI_tdstCamera *p_stCam = GLI_BIG_GLOBALS->p_stCurrentCamera;
    ubiU32 ulMask = GLI_BIG_GLOBALS->ulCurrentDrawMask;
    ubiS32 bBack;

    if (!(ulMask & GLI_C_ulDrawMaskCullingV8)) {
        GLI_fn_vSetCullModeV8(D3DCULL_NONE);
        return;
    }
    if (GLI_BIG_GLOBALS->ulDrawMask & GLI_C_ulDrawMaskFlipSideV8)
        bBack = (ulMask & GLI_C_ulDrawMaskBackSideV8) != 0;
    else
        bBack = (ulMask & GLI_C_ulDrawMaskBackSideV8) == 0;
    if (p_stCam == NULL || p_stCam->bCameraIsMirrored == 0)
        GLI_fn_vSetCullModeV8(bBack ? D3DCULL_CW : D3DCULL_CCW);
    else
        GLI_fn_vSetCullModeV8(bBack ? D3DCULL_CCW : D3DCULL_CW);
}

/* Rendu transparent demandé : drapeau posé, texture à alpha si elle n'a pas de couleur de transparence
 * EN: Transparent rendering requested: flag set, texture with alpha if it has no transparency color */
static void GLI_fn_vSetTransparentRenderingV8(ACP_tdxBool bTextured)
{
    GLI_BIG_GLOBALS->ulRenderFlags |= GLI_C_ulRenderFlagTransparentV8b;
    if (bTextured && !(GLI_g_p_stCurrentMultiMaterial->pst_Texture->lTextureCaps & TEX_C_ulCapsChromakey))
        GLI_BIG_GLOBALS->bTextureWithAlpha = 1;
}

/* Mélange et écriture de profondeur du rendu opaque selon l'opérateur du premier étage (texturé)
 * EN: Blending and depth write of opaque rendering according to the operator of the first (textured) stage */
static void GLI_fn_vSetOpaquePass(void)
{
    GLI_tdstMultiTextureMaterial *p_stMM = GLI_g_p_stCurrentMultiMaterial;

    switch (p_stMM->c_Operator) {
    case GLI_C_ucTexOpEnvironmentMap:
        GLI_fn_vSetRS(D3DRS_ZWRITEENABLE, &GLI_DX8_g_stRenderStates.ulZWriteEnable, 1);
        if (GLI_g_p_stCurrentMultiMaterial->c_ColorOperator == GLI_C_ucColorOpModulate)
            GLI_fn_vSetPassStates(1, 0, D3DTOP_MODULATE_V8, D3DTOP_MODULATE_V8, D3DBLEND_ONE, D3DBLEND_ZERO);
        else
            GLI_fn_vSetPassStates(1, 0, D3DTOP_SELECTARG1_V8, D3DTOP_SELECTARG1_V8, D3DBLEND_ONE, D3DBLEND_ZERO);
        GLI_fn_vSetCullModeV8(D3DCULL_NONE);
        break;
    case GLI_C_ucTexOpModulate:
        GLI_fn_vSetRS(D3DRS_ZWRITEENABLE, &GLI_DX8_g_stRenderStates.ulZWriteEnable, 1);
        if (GLI_g_p_stCurrentMultiMaterial->c_ColorOperator == GLI_C_ucColorOpModulate)
            GLI_fn_vSetPassStates(0, 0, D3DTOP_MODULATE_V8, D3DTOP_MODULATE_V8, D3DBLEND_ONE, D3DBLEND_ZERO);
        else
            GLI_fn_vSetPassStates(0, 0, D3DTOP_SELECTARG1_V8, D3DTOP_SELECTARG1_V8, D3DBLEND_ONE, D3DBLEND_ZERO);
        break;
    case GLI_C_ucTexOpDisable:
        GLI_fn_vSetRS(D3DRS_ZWRITEENABLE, &GLI_DX8_g_stRenderStates.ulZWriteEnable, 1);
        GLI_fn_vSetPassStates(0, 1, D3DTOP_SELECTARG1_V8, D3DTOP_SELECTARG1_V8, D3DBLEND_DESTCOLOR, D3DBLEND_ZERO);
        break;
    case GLI_C_ucTexOpBlend:
        GLI_fn_vSetRS(D3DRS_ZWRITEENABLE, &GLI_DX8_g_stRenderStates.ulZWriteEnable, 1);
        GLI_fn_vSetPassStates(0, 1, D3DTOP_SELECTARG1_V8, D3DTOP_SELECTARG1_V8, D3DBLEND_DESTCOLOR,
                              D3DBLEND_SRCCOLOR);
        break;
    case GLI_C_ucTexOpSelect:
        GLI_fn_vSetPassStates(0, 1, D3DTOP_SELECTARG1_V8, D3DTOP_MODULATE_V8, D3DBLEND_SRCALPHA, D3DBLEND_ONE);
        GLI_fn_vSetRS(D3DRS_FOGENABLE, &GLI_DX8_g_stRenderStates.ulFogEnable, 0);
        break;
    case GLI_C_ucTexOpAddColor:
        GLI_fn_vSetPassStates(0, 1, D3DTOP_SELECTARG1_V8, D3DTOP_MODULATE_V8, D3DBLEND_SRCALPHA, D3DBLEND_ONE);
        GLI_fn_vSetRS(D3DRS_FOGENABLE, &GLI_DX8_g_stRenderStates.ulFogEnable, 0);
        GLI_fn_vSetRS(D3DRS_ZWRITEENABLE, &GLI_DX8_g_stRenderStates.ulZWriteEnable, 0);
        break;
    case GLI_C_ucTexOpReflectionV8:
    case GLI_C_ucTexOpNoneV8:
        break;
    default:
        GLI_fn_vSetRS(D3DRS_ZWRITEENABLE, &GLI_DX8_g_stRenderStates.ulZWriteEnable, 1);
        break;
    }
}

/* 0xf8e00 : états du rendu du matériau en cours (BIG->p_stCurrentAnimatedMaterial, premier étage). Normales
 * renormalisées si la matrice courante a une échelle ; étage 1 coupé. Rendu transparent (opérateur transparent,
 * alpha global sous 0.98, transparence par sommet d'un objet de triangles) : drapeau posé, et sauf transparence par
 * sommet, coordonnées et matrice de l'étage 0. Sinon : lumières, brouillard, faces cachées, mélange selon
 * l'opérateur (transparence par sommet en plus), répétition, texture, coordonnées et matrice ; sans texture :
 * couleur des sommets seule.
 *
 * EN: render states of the current material (BIG->p_stCurrentAnimatedMaterial, first stage). Normals
 * renormalized if the current matrix has a scale; stage 1 off. Transparent rendering (transparent operator,
 * global alpha under 0.98, per-vertex transparency of a triangle object): flag set, and unless per-vertex
 * transparency, coordinates and matrix of stage 0. Otherwise: lights, fog, face culling, blending according to
 * the operator (per-vertex transparency in addition), repeat, texture, coordinates and matrix; without texture:
 * vertex color only. */
void GLI_DRV_vDoOpaqueTextureSelection(void)
{
    GEO_tdstGeometricObject *p_stObj;
    GLI_tdstTexture *p_stTexture;
    ACP_tdxBool bTextured = 0;
    ubiS32 eType = GLI_g_p_stCurrentStackMatrix->eType;
    ubiU8 ucOp;

    /* types de matrice avec échelle | EN: matrix types with scale */
    if (eType == MAT_C_ucRotation || eType >= MAT_C_ucNbTypes || eType < MAT_C_ucZoom)
        GLI_fn_vSetRS(D3DRS_NORMALIZENORMALS, &GLI_DX8_g_stRenderStates.ulNormalizeNormals, 0);
    else
        GLI_fn_vSetRS(D3DRS_NORMALIZENORMALS, &GLI_DX8_g_stRenderStates.ulNormalizeNormals, 1);
    GLI_g_p_stCurrentMultiMaterial = GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->a_stMultiMaterial;
    GLI_BIG_GLOBALS->bLightMapSent = 0;
    p_stTexture = GLI_g_p_stCurrentMultiMaterial->pst_Texture;
    if (p_stTexture != NULL && p_stTexture->bIsAvailable != 0)
        bTextured = 1;
    GLI_BIG_GLOBALS->bTextureWithAlpha = 0;
    GLI_fn_vDisableStage1();
    if (GLI_BIG_GLOBALS->lDrawMirrorMode != 0)
        GLI_BIG_GLOBALS->lDrawMirrorMode = GLI_C_lDrawMirrorOn;
    /* rendu transparent ? | EN: transparent rendering? */
    if (bTextured) {
        ucOp = GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->a_stMultiMaterial[0].c_Operator;
        if (ucOp == GLI_C_ucTexOpModulateAlpha || ucOp <= GLI_C_ucTexOpSelect || ucOp == GLI_C_ucTexOpBlend) {
            GLI_fn_vSetTransparentRenderingV8(bTextured);
            GLI_fn_vSetStage0Coordinates();
            return;
        }
    }
    if (!(GLI_BIG_GLOBALS->ulCurrentDrawMask & GLI_C_ulDrawMaskNoTransparencyV8)
        && GLI_BIG_GLOBALS->xGlobalAlpha < GLI_C_xOpaqueAlphaV8) {
        GLI_fn_vSetTransparentRenderingV8(bTextured);
        GLI_fn_vSetStage0Coordinates();
        return;
    }
    p_stObj = GLI_BIG_GLOBALS->p_stCurrentObject;
    if (p_stObj != NULL && p_stObj->d_dfVertexTransparency != NULL && p_stObj->bVT_Used_As_Sinus_Percent == 0
        && ((void **)p_stObj->d_dfVertexTransparency)[GLI_g_p_stCurrentMultiMaterial->ulVTSource] != NULL
        && p_stObj->d_xListOfElementsTypes[0] == GEO_C_xElementIndexedTriangles) {
        GLI_fn_vSetTransparentRenderingV8(bTextured);
        return;
    }
    /* rendu opaque | EN: opaque rendering */
    GLI_DX8_vUseCurrentLightSet();
    GLI_BIG_GLOBALS->ulRenderFlags &= ~GLI_C_ulRenderFlagTransparentV8b;
    GLI_fn_vApplyFog();
    GLI_fn_vApplyCullingV8();
    if (!bTextured) {
        GLI_fn_vSetRS(D3DRS_ZWRITEENABLE, &GLI_DX8_g_stRenderStates.ulZWriteEnable, 1);
        GLI_fn_vSetPassStates(0, 0, D3DTOP_SELECTARG2_V8, D3DTOP_SELECTARG2_V8, D3DBLEND_ONE, D3DBLEND_ZERO);
        GLI_fn_vApplyFog();
        if (GLI_DX8_g_stTextureStages.a_stStages[0].p_stTexture != NULL) {
            IDirect3DDevice8_SetTexture(GLI_DX8_g_p_stDevice, 0, NULL);
            GLI_DX8_g_stTextureStages.a_stStages[0].p_stTexture = NULL;
        }
        return;
    }
    GLI_fn_vSetOpaquePass();
    if (GLI_fn_bObjectHasVertexTransparency()) {
        GLI_fn_vSetRS(D3DRS_ZWRITEENABLE, &GLI_DX8_g_stRenderStates.ulZWriteEnable, 0);
        GLI_fn_vSetPassStates(0, 1, D3DTOP_MODULATE_V8, D3DTOP_MODULATE_V8, D3DBLEND_SRCALPHA,
                              D3DBLEND_INVSRCALPHA);
    }
    GLI_fn_vSetStage0AddressingFromMaterial();
    GLI_fn_vSetStage0Texture();
    GLI_fn_vSetStage0Coordinates();
}

/* ==== Vague 9 : envoi des listes de tri au viewport =====================================================
 * EN: ==== Wave 9: sending the sort lists to the viewport ==================================================== */

void GLI_vSendEITToSpriteGenerator(GEO_tdstElementIndexedTriangles *p_stElement);
void HEA_SpreadHeat(void);
void HEA_vSetTexture(void);

#define GLI_C_ulZNodeTriangles 1                /* GLI_tdstZNode.ulZ : nature de l'élément (triangles indexés)
                                                 * EN: GLI_tdstZNode.ulZ: kind of the element (indexed triangles) */
#define GLI_C_ulZNodeSprites 3                  /* éléments sprites (matrice monde des sprites recopiée)
                                                 * EN: sprite elements (world matrix of the sprites copied) */
#define GLI_C_ulZNodeWorldSprites 128           /* sprites du monde transparents | EN: transparent world sprites */
#define GLI_C_xFogOffBelow -9000.0f             /* xFogFar en dessous : élément sans brouillard (-10001)
                                                 * EN: xFogFar below this: element without fog (-10001) */
#define GLI_C_ulReflectionHeatV9 0x08u          /* ulReflectionType : effet de chaleur
                                                 * EN: ulReflectionType: heat effect */
#define GLI_C_lNbReflectionStages 4             /* étages examinés pour le reflet
                                                 * EN: stages examined for the reflection */
#define D3DCOLORWRITEENABLE_ALPHA 8u
#define D3DCOLORWRITEENABLE_RGB 7u
#define D3DBLEND_DESTALPHA 7
#define D3DTA_DIFFUSE_V9 0
#define D3DTA_TEXTURE_V9 2

/* Valeur de départ de la dernière matrice monde et du jeu de lumières courant : aucune matrice réelle (supposé)
 * EN: Starting value of the last world matrix and of the current light set: no real matrix (assumed) */
#define GLI_M_p_vNoneYet ((void *)(uintptr_t)1)

/* Contexte de dessin de l'élément en attente : objet physique, éclairage précalculé, texture animée figée
 * EN: Drawing context of the queued element: physical object, precomputed lighting, frozen animated texture */
static void GLI_fn_vRestoreNodeContext(GLI_tdstZNode *p_stNode)
{
    GLI_g_p_stCurrentIPO = p_stNode->p_stIPO;
    GLI_g_p_stRLIForNextObject = (ISI_tdstColor_GLI *)p_stNode->p_stRLI;
    if (p_stNode->lFakeInstanceMaterial != 0) {
        /* les deux mots des fausses instances : matériau à texture animée (rangé en entier) et n° de texture
         * EN: the two words of the fake instances: material with animated texture (stored as integer) and texture
         * number */
        GLI_vSetCurrentAnimatedTextureNumber((GLI_tdstMaterial *)(uintptr_t)(ubiU32)p_stNode->lFakeInstanceMaterial,
                                             p_stNode->lFakeInstanceTexture);
        GLI_vLockAnimatedTexture((GLI_tdstMaterial *)(uintptr_t)(ubiU32)p_stNode->lFakeInstanceMaterial);
    }
}

/* Jeu de lumières de l'élément : repris s'il change | EN: Light set of the element: taken again if it changes */
static void GLI_fn_vSelectNodeLightSet(GLI_tdstZListe *p_stList, GLI_tdstZNode *p_stNode)
{
    if (p_stNode->p_stLightSet != p_stList->p_stCurrentLightSet) {
        p_stList->ulLightSetFlags = 0;
        p_stList->p_stCurrentLightSet = p_stNode->p_stLightSet;
    }
}

/* Matrice monde de l'élément, transmise si elle diffère de la dernière (*p_p_stLast)
 * EN: World matrix of the element, sent if it differs from the last one (*p_p_stLast) */
static void GLI_fn_vSetNodeWorldMatrix(GLI_tdstZNode *p_stNode, GLI_tdstD3DMatrix **p_p_stLast)
{
    GLI_tdstD3DMatrix *p_stMatrix = p_stNode->p_stWorldMatrix;

    if (p_stMatrix != *p_p_stLast && p_stMatrix != NULL) {
        *p_p_stLast = p_stMatrix;
        IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_WORLD, p_stMatrix);
    }
}

/* Envoi d'un élément transparent selon sa nature | EN: Sending of a transparent element according to its kind */
static void GLI_fn_vSendTransparentNode(GLI_tdstZNode *p_stNode, void *p_vElement)
{
    switch ((ubiS32)p_stNode->ulZ) {
    case GLI_C_ulZNodeSprites:
        R3_MemMove(&GLI_BIG_GLOBALS->stSpriteMatrix, p_stNode->p_stWorldMatrix, sizeof(GLI_tdstD3DMatrix));
        GLI_fn_vSendTransparentSpriteElement((GLI_tdstElementSpriteView *)p_stNode->p_vObject);
        break;
    case GLI_C_ulZNodeTriangles:
        GLI_DRV_xSendElementTIToClip_TRIANGLES(p_vElement);
        break;
    case GLI_C_ulZNodeWorldSprites:
        GLI_vDrawTransparentWorldSprites((GLI_tdstTransparentWorldSprite *)p_stNode->p_vObject);
        break;
    default:
        break;
    }
}

/* Coordonnées (n° de jeu ou normales) et matrice de texture de l'étage ulStage du pilote, d'après p_stMM (même
 * calcul que GLI_fn_vSetStage0Coordinates)
 * EN: Coordinates (set number or normals) and texture matrix of driver stage ulStage, according to p_stMM (same
 * computation as GLI_fn_vSetStage0Coordinates) */
static void GLI_fn_vSetStageCoordinates(ubiU32 ulStage, GLI_tdstMultiTextureMaterial *p_stMM)
{
    GLI_tdstDX8StageState *p_stStage = &GLI_DX8_g_stTextureStages.a_stStages[ulStage];
    GLI_tdstD3DMatrix *p_stM = &GLI_DX8_g_stTextureMatrix;
    ubiU8 ucSource = p_stMM->c_UVSource;

    if (ucSource < GLI_C_ucUVSourceEnvV8) {
        if ((float)ucSource != p_stStage->xTexCoordIndex) {
            IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, ulStage, D3DTSS_TEXCOORDINDEX, ucSource);
            p_stStage->xTexCoordIndex = (float)p_stMM->c_UVSource;
        }
    } else if (ucSource == GLI_C_ucUVSourceEnvV8) {
        if ((float)D3DTSS_TCI_CAMERASPACENORMAL_V8 != p_stStage->xTexCoordIndex) {
            IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, ulStage, D3DTSS_TEXCOORDINDEX,
                                                  D3DTSS_TCI_CAMERASPACENORMAL_V8);
            p_stStage->xTexCoordIndex = (float)D3DTSS_TCI_CAMERASPACENORMAL_V8;
        }
    }
    if (p_stMM->c_UVSource == GLI_C_ucUVSourceEnvV8) {
        p_stM->m[0][0] = GLI_C_xEnvMapScaleV8;
        p_stM->m[1][0] = 0.0f;
        p_stM->m[0][1] = 0.0f;
        p_stM->m[1][1] = GLI_C_xEnvMapScaleV8;
        p_stM->m[2][0] = 0.0f;
        p_stM->m[2][1] = 0.0f;
        p_stM->m[3][0] = GLI_C_xEnvMapScaleV8;
        p_stM->m[3][1] = GLI_C_xEnvMapScaleV8;
    } else {
        float xCos = p_stMM->xCurrentCosAngle, xScaleU = p_stMM->xScaleU, xSin, xScaleV;

        p_stM->m[0][0] = xCos * xScaleU;
        xSin = p_stMM->xCurrentSinAngle;
        p_stM->m[1][0] = xSin * xScaleU;
        xScaleV = p_stMM->xScaleV;
        p_stM->m[0][1] = -xSin * xScaleV;
        p_stM->m[1][1] = xCos * xScaleV;
        p_stM->m[2][0] = p_stMM->xCurrentPosU;
        p_stM->m[2][1] = p_stMM->xCurrentPosV;
    }
    GLI_fn_vSetStageTextureTransform(ulStage, D3DTTFF_COUNT2_V8);
    IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_TEXTURE0_V8 + ulStage, p_stM);
}

/* Répétition de la texture sur l'étage ulStage d'après l'étage courant (GLI_g_p_stCurrentMultiMaterial)
 * EN: Texture repeat on stage ulStage according to the current stage (GLI_g_p_stCurrentMultiMaterial) */
static void GLI_fn_vSetStageAddressingFromMaterial(ubiU32 ulStage)
{
    GLI_tdstDX8StageState *p_stStage = &GLI_DX8_g_stTextureStages.a_stStages[ulStage];
    ubiU32 ulU, ulV;

    switch (GLI_g_p_stCurrentMultiMaterial->ulTextureProperties & GLI_C_ulTexPropTileMask) {
    case 0: ulU = D3DTADDRESS_CLAMP_V8; ulV = D3DTADDRESS_CLAMP_V8; break;
    case 1: ulU = D3DTADDRESS_WRAP_V8; ulV = D3DTADDRESS_CLAMP_V8; break;
    case 2: ulU = D3DTADDRESS_CLAMP_V8; ulV = D3DTADDRESS_WRAP_V8; break;
    default: ulU = D3DTADDRESS_WRAP_V8; ulV = D3DTADDRESS_WRAP_V8; break;
    }
    GLI_fn_vSetTSS(ulStage, &p_stStage->ulAddressU, D3DTSS_ADDRESSU, ulU);
    GLI_fn_vSetTSS(ulStage, &p_stStage->ulAddressV, D3DTSS_ADDRESSV, ulV);
}

/* Liste des reflets (seconde liste) : pour chaque élément, son premier étage de reflet est dessiné seul. Vrai si un
 * objet porte l'effet de chaleur.
 * EN: Reflection list (second list): for each element, its first reflection stage is drawn alone. True if an
 * object carries the heat effect. */
static ubiS32 GLI_fn_bSendReflectionList(GLI_tdstZListe *p_stList, GLI_tdstZNode *p_stNode,
                                         GLI_tdstD3DMatrix **p_p_stLastMatrix)
{
    GEO_tdstElementIndexedTriangles *p_stElement;
    GLI_DX8_tdstSpecialValueForIndexedTrianglesElement *p_stSpecial;
    GLI_tdstMaterial *p_stMat;
    GLI_tdstMultiTextureMaterial *p_stMM0;
    ubiU32 ulIndex, ulStage;
    ubiS32 bHeat = 0;

    p_stList->p_stCurrentLightSet = GLI_M_p_vNoneYet;
    GLI_fn_vSetRS(D3DRS_COLORWRITEENABLE, &GLI_DX8_g_stRenderStates.ulColorWriteEnable, D3DCOLORWRITEENABLE_ALPHA);
    for (; p_stNode != NULL; p_stNode = p_stNode->p_stNextSorted) {
        GLI_BIG_GLOBALS->ulCurrentDrawMask = p_stNode->ulDrawMask;
        p_stList->ulLightSetFlags = 0;
        p_stList->p_stCurrentLightSet = p_stNode->p_stLightSet;
        GLI_BIG_GLOBALS->p_stZList->p_stCurrentLightSet = p_stNode->p_stLightSet;
        GLI_BIG_GLOBALS->p_stCurrentObject = p_stNode->p_stGeometricObject;
        GLI_fn_vRestoreNodeContext(p_stNode);
        GLI_vFogOff();
        GLI_fn_vSetRS(D3DRS_FOGENABLE, &GLI_DX8_g_stRenderStates.ulFogEnable, 0);
        GLI_BIG_GLOBALS->p_stFogParams = NULL;
        GLI_fn_vSetNodeWorldMatrix(p_stNode, p_p_stLastMatrix);
        GLI_BIG_GLOBALS->ulCurrentDrawMask = p_stNode->ulDrawMask;
        p_stElement = (GEO_tdstElementIndexedTriangles *)p_stNode->p_vObject;
        /* Sic : le mot +0x2c de l'ÉLÉMENT EN ATTENTE (dans sa copie de matrice) est pris pour les données Direct3D ;
         * p_stElement->p_stDX8Data (+0x2c de l'élément) était sans doute voulu.
         * EN: Sic: the word +0x2c of the QUEUED ELEMENT (in its matrix copy) is taken for the Direct3D data;
         * p_stElement->p_stDX8Data (+0x2c of the element) was probably intended. */
        p_stSpecial = *(GLI_DX8_tdstSpecialValueForIndexedTrianglesElement **)
                          &p_stNode->stMatrix.stTransformMatrix.stCol_1.xY;
        p_stMat = p_stElement->hMaterial;
        GLI_DRV_vDoOpaqueTextureSelection();
        p_stMM0 = &p_stMat->a_stMultiMaterial[0];
        for (ulStage = 0; ulStage < GLI_C_lNbReflectionStages; ulStage++) {
            /* Sic : l'étage courant reste l'étage 0 (ses coordonnées, sa matrice et sa texture servent pour l'étage
             * de reflet ulStage)
             * EN: Sic: the current stage remains stage 0 (its coordinates, matrix and texture are used for
             * reflection
             * stage ulStage) */
            GLI_g_p_stCurrentMultiMaterial = p_stMM0;
            if (p_stMat->a_stMultiMaterial[ulStage].c_Operator != GLI_C_ucTexOpReflectionV8)
                continue;
            ulIndex = 0;
            GLI_fn_vSetStageCoordinates(ulStage, p_stMM0);
            GLI_fn_vSetStage0Texture();
            if (ulStage != 0) {
                GLI_g_p_stCurrentMultiMaterial[ulStage].c_Operator = GLI_C_ucTexOpModulate;
                GLI_g_p_stCurrentMultiMaterial->c_ColorOperator = 0;
                GLI_DX8_bPrepareNextRenderState(&ulIndex, p_stSpecial, p_stMat->ulMultiTextureType);
                GLI_g_p_stCurrentMultiMaterial->c_ColorOperator = GLI_C_ucColorOpModulate;
            } else {
                GLI_fn_vSetPassStates(0, 0, D3DTOP_SELECTARG1_V8, D3DTOP_SELECTARG1_V8, D3DBLEND_ONE,
                                      D3DBLEND_ZERO);
            }
            GLI_fn_vSetStageAddressingFromMaterial(ulStage);
            p_stElement->lValue4c = (ubiS32)ulStage;
            GLI_DRV_xSendElementTIToClip_TRIANGLES(p_stElement);
            p_stElement->lValue4c = -1;
            p_stMat->a_stMultiMaterial[ulStage].c_Operator = GLI_C_ucTexOpReflectionV8;
            if (((GEO_tdstGeometricObject *)p_stNode->p_stGeometricObject)->ulReflectionType & GLI_C_ulReflectionHeatV9)
                bHeat = 1;
            break;
        }
    }
    GLI_fn_vSetRS(D3DRS_COLORWRITEENABLE, &GLI_DX8_g_stRenderStates.ulColorWriteEnable, D3DCOLORWRITEENABLE_RGB);
    return bHeat;
}

/* Liste principale : éléments transparents, avec leur brouillard
 * EN: Main list: transparent elements, with their fog */
static void GLI_fn_vSendTransparentList(GLI_tdstZListe *p_stList, GLI_tdstD3DMatrix **p_p_stLastMatrix)
{
    GLI_tdstZNode *p_stNode;

    p_stList->p_stCurrentLightSet = GLI_M_p_vNoneYet;
    *p_p_stLastMatrix = GLI_M_p_vNoneYet;
    for (p_stNode = p_stList->p_stFirstSortedNode; p_stNode != NULL; p_stNode = p_stNode->p_stNextSorted) {
        GLI_BIG_GLOBALS->ulCurrentDrawMask = p_stNode->ulDrawMask;
        GLI_fn_vSetRenderParametersBeforeTransparencyFace();
        GLI_fn_vSelectNodeLightSet(p_stList, p_stNode);
        GLI_BIG_GLOBALS->p_stCurrentObject = p_stNode->p_stGeometricObject;
        if (p_stNode->lType != 0)
            GLI_vApplyChangesToObjectVertices(GLI_BIG_GLOBALS->p_stCurrentObject, 0);
        GLI_fn_vRestoreNodeContext(p_stNode);
        if (p_stNode->xFogFar < GLI_C_xFogOffBelow) {
            GLI_vFogOff();
            GLI_BIG_GLOBALS->p_stFogParams = NULL;
        } else {
            GLI_vFogOn();
            GLI_BIG_GLOBALS->p_stFogParams = (tdstFogParams *)p_stNode->a20_ucFogParams;
        }
        if ((ubiS32)p_stNode->ulZ == GLI_C_ulZNodeTriangles) {
            GEO_tdstElementIndexedTriangles *p_stElement = (GEO_tdstElementIndexedTriangles *)p_stNode->p_vObject;

            GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = p_stElement->hMaterial;
            GLI_BIG_GLOBALS->d_xRLILightMapU = NULL;
            GLI_vDoTransparentTextureSelection();
            GLI_fn_vSetNodeWorldMatrix(p_stNode, p_p_stLastMatrix);
            GLI_BIG_GLOBALS->p_stCurrentMatrix = &p_stNode->stMatrix;
            if (GLI_Material_IsSpriteGenerator(GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial))
                GLI_vSendEITToSpriteGenerator((GEO_tdstElementIndexedTriangles *)p_stNode->p_vObject);
            else
                GLI_DRV_xSendElementTIToClip_TRIANGLES(p_stNode->p_vObject);
        } else {
            GLI_fn_vSendTransparentNode(p_stNode, p_stNode->p_vObject);
        }
    }
}

/* Troisième liste : éléments transparents dessinés sans test ni écriture de profondeur, mélangés par l'alpha de
 * l'image (DESTALPHA, ONE), étage 1 coupé ; la chaleur est d'abord répandue si un reflet l'a demandé
 * EN: Third list: transparent elements drawn without depth test or write, blended by the image's alpha
 * (DESTALPHA, ONE), stage 1 off; the heat is first spread if a reflection requested it */
static void GLI_fn_vSendThirdList(GLI_tdstZListe *p_stList, GLI_tdstZNode *p_stNode,
                                  GLI_tdstD3DMatrix **p_p_stLastMatrix, ubiS32 bHeat)
{
    GLI_tdstDX8StageState *p_stStage0 = &GLI_DX8_g_stTextureStages.a_stStages[0];
    GLI_tdstDX8StageState *p_stStage1 = &GLI_DX8_g_stTextureStages.a_stStages[1];
    GEO_tdstElementIndexedTriangles *p_stElement;

    GLI_BIG_GLOBALS->p_stZList->p_stCurrentLightSet = NULL;
    GLI_fn_vSetRS(D3DRS_COLORWRITEENABLE, &GLI_DX8_g_stRenderStates.ulColorWriteEnable, D3DCOLORWRITEENABLE_RGB);
    GLI_fn_vSetRS(D3DRS_ZENABLE, &GLI_DX8_g_stRenderStates.ulZEnable, 0);
    GLI_fn_vSetRS(D3DRS_ZWRITEENABLE, &GLI_DX8_g_stRenderStates.ulZWriteEnable, 0);
    /* test alpha coupé seulement s'il vaut 1 | EN: alpha test turned off only if it is 1 */
    if (GLI_DX8_g_stRenderStates.ulAlphaTestEnable == 1) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ALPHATESTENABLE, 0);
        GLI_DX8_g_stRenderStates.ulAlphaTestEnable = 0;
    }
    GLI_fn_vSetRS(D3DRS_ALPHABLENDENABLE, &GLI_DX8_g_stRenderStates.ulAlphaBlendEnable, 1);
    GLI_fn_vSetTSS(0, &p_stStage0->ulAlphaOp, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1_V8);
    GLI_fn_vSetTSS(0, &p_stStage0->ulAlphaArg1, D3DTSS_ALPHAARG1, D3DTA_TEXTURE_V9);
    GLI_fn_vSetTSS(0, &p_stStage0->ulAlphaArg2, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE_V9);
    GLI_fn_vSetTSS(0, &p_stStage0->ulColorOp, D3DTSS_COLOROP, D3DTOP_SELECTARG1_V8);
    GLI_fn_vSetTSS(0, &p_stStage0->ulColorArg1, D3DTSS_COLORARG1, D3DTA_TEXTURE_V9);
    GLI_fn_vSetTSS(0, &p_stStage0->ulColorArg2, D3DTSS_COLORARG2, D3DTA_DIFFUSE_V9);
    GLI_fn_vSetTSS(1, &p_stStage1->ulAlphaOp, D3DTSS_ALPHAOP, D3DTOP_DISABLE_V8);
    GLI_fn_vSetTSS(1, &p_stStage1->ulAlphaArg1, D3DTSS_ALPHAARG1, D3DTA_TEXTURE_V9);
    GLI_fn_vSetTSS(1, &p_stStage1->ulAlphaArg2, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE_V9);
    GLI_fn_vSetTSS(1, &p_stStage1->ulColorOp, D3DTSS_COLOROP, D3DTOP_DISABLE_V8);
    GLI_fn_vSetTSS(1, &p_stStage1->ulColorArg1, D3DTSS_COLORARG1, D3DTA_TEXTURE_V9);
    GLI_fn_vSetTSS(1, &p_stStage1->ulColorArg2, D3DTSS_COLORARG2, D3DTA_DIFFUSE_V9);
    GLI_fn_vSetRS(D3DRS_SRCBLEND, &GLI_DX8_g_stRenderStates.ulSrcBlend, D3DBLEND_DESTALPHA);
    GLI_fn_vSetRS(D3DRS_DESTBLEND, &GLI_DX8_g_stRenderStates.ulDestBlend, D3DBLEND_ONE);
    if (bHeat != 0)
        HEA_SpreadHeat();
    for (; p_stNode != NULL; p_stNode = p_stNode->p_stNextSorted) {
        GLI_BIG_GLOBALS->ulCurrentDrawMask = p_stNode->ulDrawMask;
        GLI_fn_vSelectNodeLightSet(p_stList, p_stNode);
        GLI_BIG_GLOBALS->p_stCurrentObject = p_stNode->p_stGeometricObject;
        GLI_fn_vRestoreNodeContext(p_stNode);
        GLI_vFogOff();
        GLI_fn_vSetRS(D3DRS_FOGENABLE, &GLI_DX8_g_stRenderStates.ulFogEnable, 0);
        GLI_fn_vSetNodeWorldMatrix(p_stNode, p_p_stLastMatrix);
        GLI_BIG_GLOBALS->ulCurrentDrawMask = p_stNode->ulDrawMask;
        p_stElement = (GEO_tdstElementIndexedTriangles *)p_stNode->p_vObject;
        GLI_g_p_stCurrentMultiMaterial = &p_stElement->hMaterial->a_stMultiMaterial[0];
        GLI_fn_vSetStageCoordinates(0, GLI_g_p_stCurrentMultiMaterial);
        if (((GEO_tdstGeometricObject *)p_stNode->p_stGeometricObject)->ulReflectionType & GLI_C_ulReflectionHeatV9)
            HEA_vSetTexture();
        else
            GLI_fn_vSetStage0Texture();
        GLI_fn_vSetStageAddressingFromMaterial(0);
        GLI_fn_vSendTransparentNode(p_stNode, p_stElement);
    }
    GLI_fn_vSetRS(D3DRS_ZENABLE, &GLI_DX8_g_stRenderStates.ulZEnable, 1);
    GLI_fn_vSetRS(D3DRS_ZWRITEENABLE, &GLI_DX8_g_stRenderStates.ulZWriteEnable, 1);
}

/* 0x1176a0 : dessine les éléments mis en attente : liste des reflets (seconde liste, alpha seul écrit), liste
 * principale (éléments transparents triés), troisième liste (sans profondeur), puis vide les listes.
 * EN: draw the queued elements: reflection list (second list, only alpha written), main
 * list (sorted transparent elements), third list (without depth), then empty the lists. */
void GLI_xSendListToViewport(GLD_tdstViewportAttributes *p_stVpt)
{
    GLI_tdstD3DMatrix *p_stLastMatrix = GLI_M_p_vNoneYet;
    GLI_tdstZListe *p_stList;
    GLI_tdstZNode *p_stNode;
    ubiS32 bHeat = 0;

    (void)p_stVpt;
    p_stList = GLI_BIG_GLOBALS->p_stZList2;
    if (p_stList != NULL && (p_stNode = p_stList->p_stFirstSortedNode) != NULL)
        bHeat = GLI_fn_bSendReflectionList(p_stList, p_stNode, &p_stLastMatrix);
    p_stList = GLI_BIG_GLOBALS->p_stZList;
    if (p_stList != NULL)
        GLI_fn_vSendTransparentList(p_stList, &p_stLastMatrix);
    p_stList = GLI_BIG_GLOBALS->p_stZList3;
    if (p_stList != NULL && (p_stNode = p_stList->p_stFirstSortedNode) != NULL)
        GLI_fn_vSendThirdList(p_stList, p_stNode, &p_stLastMatrix, bHeat);
    GLI_xClearViewingList();
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
float GLI_g_a60_xFrameRates[GLI_C_lNbFrameRates];   /* données+0x18b138 */
ubiU8 GLI_g_bFirstFlip = 0x1u;   /* données+0x4478 */
ubiU8 GLI_g_bFlipWaited;   /* données+0x4486 */
ubiS8 GLI_g_bZFuncEqual;   /* données+0x446d */
ubiS32 GLI_g_lFrameRateIndex;   /* données+0x4480 */
MAT_tdstTransformation *GLI_g_p_stCurrentStackMatrix;   /* données+0x1fd5c */
_stTimerCount GLI_g_stFlipCurrentCount;   /* données+0x18b228 */
_stTimerCount GLI_g_stFlipLastCount;   /* données+0x18b230 */
ubiU32 GLI_g_ulFlipTimerFrequency;   /* données+0x4488 */
ubiS16 GLI_g_wFlipTimer;   /* données+0x4484 */
float GLI_g_xRefreshRate;   /* données+0x447c */
#endif /* R3_NATIVE */
