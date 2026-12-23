/*
 * display_v7.c — affichage des objets fixes (superposés, jauges, images, menu 2D en jeu, fondus) dans la fenêtre
 * des objets fixes d'un joueur.
 * EN: display_v7.c — display of the fixed objects (overlays, gauges, images, in-game 2D menu, fades) in the
 * fixed objects window of a player.
 */
#include "ai_engine.h"

#define C_uwErmCallerEngine 48
#define C_uwErmErrorRequestWrite 42           /* écriture dans la fenêtre refusée (supposé)
                                               * EN: writing to the window refused (assumed) */
#define C_uwErmErrorWriteFinished 43          /* fin d'écriture refusée (supposé)
                                               * EN: end of writing refused (assumed) */

extern ubiU8 GAM_g_bDisplayVignette;
extern ubiS32 GAM_g_lCinemascopeState;
extern ubiS32 GAM_g_a_lCinemascopeSize[2];
extern ubiS32 GAM_g_a_lCinemascopeOffset[2];
extern ubiS32 M2D_g_bInGameMenuActive;

void Erm_fn_v_UpdateLastError(ubiU16 uwModuleId, ubiU8 ucModuleId, ubiU32 ulChannel, ubiU16 uwErrorId,
                              ubiS32 lUnknown, ubiU8 ucA, ubiU8 ucB, char *szMessage);
ACP_tdxBool MAIN_fn_bIsAppliActiveAndReady(void);
void VIG_fn_vCopyVignetteToBackBuffer(void);
void GLI_xClearViewingList(void);
void GEO_fn_vComputeCameraParametersForCulling(GLD_tdstViewportAttributes *p_stVpt, MTH_tdxReal xZFar);
ACP_tdxBool GLD_bRequestWriteToViewport(ubiS16 hDev, ubiS16 hVp, GLD_tdstViewportAttributes *p_stVpt,
                                        ubiS32 *p_bCanWrite);
ACP_tdxBool HIE_fn_bSendSPOToFixViewport(GLD_tdstViewportAttributes *p_stVpt, ubiS32 lDrawMask);
void GLI_fn_vDrawCinemascopeBorders(GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulTopPercent, ubiU32 ulBottomPercent);
void AGO_vDisplayGAUGES(GLD_tdstViewportAttributes *p_stVpt);
void AGO_fn_vDisplayBitmaps(GLD_tdstViewportAttributes *p_stVpt);
void fn_vDisplayInGameMenu2D(GLD_tdstViewportAttributes *p_stVpt);
void GLI_xSendListToViewport(GLD_tdstViewportAttributes *p_stVpt);
ACP_tdxBool GLD_bWriteToViewportFinished(ubiS16 hDev, ubiS16 hVp);
void GLI_vProcessColoredFade(GLD_tdstViewportAttributes *p_stVpt);

/* 0x19d220 — affiche les objets fixes du joueur ucPlayer (si l'application est active)
 * EN: displays the fixed objects of player ucPlayer (if the application is active) */
void fn_vDisplayFix(ubiU8 ucPlayer)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    GLD_tdstViewportAttributes *p_stVpt;
    ubiS32 bCanWrite;

    if (!MAIN_fn_bIsAppliActiveAndReady())
        return;
    if (GAM_g_bDisplayVignette)
        VIG_fn_vCopyVignetteToBackBuffer();
    GLI_xClearViewingList();
    p_stVpt = &p_stEngine->a_stFixViewportAttributes[ucPlayer];
    GEO_fn_vComputeCameraParametersForCulling(p_stVpt, 0.0f);
    if (!GLD_bRequestWriteToViewport(p_stEngine->swDisplayDevice, p_stEngine->a_swFixViewport[ucPlayer], p_stVpt,
                                     &bCanWrite)) {
        Erm_fn_ClearLastError(0);
        Erm_fn_v_UpdateLastError(C_uwErmCallerEngine, GAM_g_ucModuleId, 0, C_uwErmErrorRequestWrite, -1, 255, 255,
                                 NULL);
    }
    HIE_fn_bSendSPOToFixViewport(p_stVpt, (ubiS32)p_stEngine->ulDisplayFlags);
    if (GAM_g_lCinemascopeState != 0)
        GLI_fn_vDrawCinemascopeBorders(p_stVpt, (ubiU32)GAM_g_a_lCinemascopeOffset[1],
                                       (ubiU32)GAM_g_a_lCinemascopeSize[1]);
    AGO_vDisplayGAUGES(&p_stEngine->a_stFixViewportAttributes[ucPlayer]);
    AGO_fn_vDisplayBitmaps(&p_stEngine->a_stFixViewportAttributes[ucPlayer]);
    if (M2D_g_bInGameMenuActive != 0)
        fn_vDisplayInGameMenu2D(&p_stEngine->a_stViewportAttributes[ucPlayer]); /* fenêtre du jeu, pas des fixes
                                                                                 * EN: game window, not the fixed objects one */
    GLI_xSendListToViewport(p_stVpt);
    if (!GLD_bWriteToViewportFinished(p_stEngine->swDisplayDevice, p_stEngine->a_swFixViewport[ucPlayer])) {
        Erm_fn_ClearLastError(0);
        Erm_fn_v_UpdateLastError(C_uwErmCallerEngine, GAM_g_ucModuleId, 0, C_uwErmErrorWriteFinished, -1, 255, 255,
                                 NULL);
    }
    GLI_vProcessColoredFade(p_stVpt);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU8 GAM_g_bDisplayVignette;   /* données+0x275154 */
#endif /* R3_NATIVE */
