/*
 * display_v11.c — affichage d'une trame dans la fenêtre d'un joueur (fn_vDisplayAll, boucle d'affichage du
 * moteur : GAM_g_p_fnDisplayLoop), avec l'ouverture et la fermeture progressives du format cinémascope.
 * Vague 11 (lot mec_menus).
 *
 * EN: display_v11.c — display of a frame in a player's window (fn_vDisplayAll, engine display loop:
 * GAM_g_p_fnDisplayLoop), with the gradual opening and closing of the cinemascope format.
 * Wave 11 (mec_menus batch).
 */
#include "ai_engine.h"
#include "../platform/r3_port.h"

extern ubiS32 GAM_g_lCinemascopeState;
extern ubiS32 GAM_g_a_lCinemascopeSize[2];
extern ubiS32 GAM_g_a_lCinemascopeOffset[2];
extern ubiU32 GAM_g_ulCinemascopeRatio;
extern ubiU8 GAM_g_bDebugCameraActive;
extern ubiS32 M2D_g_bInGameMenuActive;
extern ubiS32 WAT_g_bSpreadRequested;

void fn_vDisplayAll(ubiU8 ucViewport);
void GAM_MultiVP_fn_vChangeOneVPSizeAndPositionPercent(ubiU8 ucViewport, ubiU32 *a2_ulSize, ubiU32 *a2_ulPosition);
ubiS8 GAM_MultiVP_fn_bWriteFrameToViewPort(ubiU8 ucViewport);
void GAM_MultiVP_fn_vDisplayAllInOneViewPort(ubiU8 ucViewport);
ACP_tdxBool GLD_bEndWriteToDevice(ubiS16 hDev, GLD_tdstViewportAttributes *p_stVpt);
void GLI_vUpdateEffectData(ubiU32 ulDT);
void CAM_fn_vActualizeAViewport(ubiS32 lViewport);
ACP_tdxBool CAM_fn_bCineInfoGetIsDebugCamera(tdstInternalStructurCineinfo *p_stInternal);
void GLI_ClearZBufferRegion(ubiS32 lLeft, ubiS32 lTop, ubiS32 lRight, ubiS32 lBottom);

#define C_ulInfinite 0xFFFFFFFFu
#define C_ulCinemascopeFull 100u              /* taille de la fenêtre (%) sans bandes
                                               * EN: window size (%) without bars */
#define C_lCinemascopeClosing (-1)            /* format cinémascope en fermeture | EN: cinemascope format closing */
#define C_dCinemascopeSpeed 0.1               /* % par milliseconde de trame (double)
                                               * EN: % per millisecond of frame (double) */

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature (même code que AGO_fn_ulFloatToU32, src/ago)
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation (same code as AGO_fn_ulFloatToU32, src/ago) */
static ubiU32 fn_ulDoubleToU32(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* Avance du format cinémascope : la hauteur de la fenêtre (en %) va vers GAM_g_ulCinemascopeRatio (ouverture,
 * état 1) ou vers 100 (fermeture, état -1 : remis à 0 une fois la fenêtre pleine), à 0,1 % par milliseconde
 * EN: Advance of the cinemascope format: the window height (in %) goes toward GAM_g_ulCinemascopeRatio (opening,
 * state 1) or toward 100 (closing, state -1: reset to 0 once the window is full), at 0.1% per millisecond */
static void fn_vUpdateCinemascope(tdstEngineStructure *p_stEngine)
{
    ubiU32 *a2_ulSize = (ubiU32 *)GAM_g_a_lCinemascopeSize;
    ubiU32 *a2_ulOffset = (ubiU32 *)GAM_g_a_lCinemascopeOffset;
    ubiU32 ulRatio, ulMinOffset;
    double dStep;

    /* taille - 0,1 × durée de trame × état, en double (fnmsub : un seul arrondi)
     * EN: size - 0.1 × frame duration × state, in double (fnmsub: a single rounding) */
    dStep = C_dCinemascopeSpeed * (double)p_stEngine->ulUsefulDeltaTime;
    a2_ulSize[1] = fn_ulDoubleToU32(-__builtin_fma(dStep, (double)GAM_g_lCinemascopeState, -(double)a2_ulSize[1]));
    ulRatio = GAM_g_ulCinemascopeRatio;
    if (a2_ulSize[1] < ulRatio)
        a2_ulSize[1] = ulRatio;
    if (a2_ulSize[1] > C_ulCinemascopeFull)
        a2_ulSize[1] = C_ulCinemascopeFull;
    a2_ulOffset[1] = (C_ulCinemascopeFull - a2_ulSize[1]) >> 1;
    ulMinOffset = (C_ulCinemascopeFull - ulRatio) >> 1;
    if (a2_ulOffset[1] > ulMinOffset)
        a2_ulOffset[1] = ulMinOffset;
    GAM_MultiVP_fn_vChangeOneVPSizeAndPositionPercent(0, a2_ulSize, a2_ulOffset);
    if (GAM_g_lCinemascopeState == C_lCinemascopeClosing && a2_ulSize[1] == C_ulCinemascopeFull)
        GAM_g_lCinemascopeState = 0;
}

/* 0x19d880 — affiche la trame dans la fenêtre ucViewport : format cinémascope, effets, caméra, objets, puis fin
 * d'écriture, sous le sémaphore de dessin. Menu 2D en jeu ouvert : fin d'écriture seule.
 * EN: displays the frame in window ucViewport: cinemascope format, effects, camera, objects, then end of
 * writing, under the drawing semaphore. In-game 2D menu open: end of writing only. */
void fn_vDisplayAll(ubiU8 ucViewport)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    tdstNodeCamera *p_stNode;
    tdstCineinfo *p_stCineinfo;
    ubiS32 lNbDebug;

    if (GAM_g_lCinemascopeState != 0)
        fn_vUpdateCinemascope(p_stEngine);
    WaitForSingleObject(p_stEngine->hDrawSemaphore, C_ulInfinite);
    /* sic : même joueur dans toutes les fenêtres, hors caméra de mise au point : rien à afficher dans les
     * autres fenêtres, mais le sémaphore de dessin n'est pas rendu
     * EN: sic: same player in all windows, except the debug camera: nothing to display in the
     * other windows, but the drawing semaphore is not released */
    if (p_stEngine->bSamePlayerInAllViewports != 0 && GAM_g_bDebugCameraActive == 0 && ucViewport != 0)
        return;
    if (M2D_g_bInGameMenuActive != 0) {
        GLD_bEndWriteToDevice(p_stEngine->swDisplayDevice, &p_stEngine->a_stViewportAttributes[ucViewport]);
        ReleaseSemaphore(p_stEngine->hDrawSemaphore, 1, NULL);
        return;
    }
    GLI_vUpdateEffectData(p_stEngine->bEngineFrozen != 0 ? 0 : p_stEngine->ulUsefulDeltaTime);
    CAM_fn_vActualizeAViewport(ucViewport);
    WAT_g_bSpreadRequested = 1;
    R3_PROF_BEGIN(MONDE);
    GAM_MultiVP_fn_bWriteFrameToViewPort(ucViewport);
    R3_PROF_END(MONDE);
    GAM_MultiVP_fn_vDisplayAllInOneViewPort(ucViewport);
    if (GAM_g_bDebugCameraActive != 0 && ucViewport == 0) {
        /* reste d'un code de mise au point : les caméras de mise au point sont comptées, sans effet
         * EN: leftover of debug code: the debug cameras are counted, with no effect */
        lNbDebug = 0;
        for (p_stNode = p_stEngine->stCameraList.hFirstElement; p_stNode != NULL; p_stNode = p_stNode->hNextBrother) {
            p_stCineinfo = M_hEngineObject(p_stNode->hCamera)->h_Cineinfo;
            if (CAM_fn_bCineInfoGetIsDebugCamera(p_stCineinfo->hCurrent))
                lNbDebug++;
            if (lNbDebug == GAM_g_bDebugCameraActive)
                CAM_fn_bCineInfoGetIsDebugCamera(p_stCineinfo->hCurrent);
        }
    }
    if (GAM_g_bDebugCameraActive != 0)
        GLI_ClearZBufferRegion(0, 0, 0, 0);
    GLD_bEndWriteToDevice(p_stEngine->swDisplayDevice, &p_stEngine->a_stViewportAttributes[ucViewport]);
    ReleaseSemaphore(p_stEngine->hDrawSemaphore, 1, NULL);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiS32 GAM_g_a_lCinemascopeOffset[2];   /* données+0x24c450 */
ubiS32 GAM_g_a_lCinemascopeSize[2];   /* données+0x24c458 */
ubiS32 GAM_g_lCinemascopeState;   /* données+0x24c460 */
ubiU32 GAM_g_ulCinemascopeRatio = 0x4cu;   /* données+0x11f68 */
ubiS32 M2D_g_bInGameMenuActive;   /* données+0x258c10 */
#endif /* R3_NATIVE */
