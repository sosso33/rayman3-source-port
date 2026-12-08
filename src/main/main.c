/*
 * main.c — module MAIN (EngMain) : état d'activation de l'application, perte et reprise du focus, boucle des
 * messages de fenêtre, taille du périphérique d'affichage.
 */
#include "main.h"

#define MAIN_C_ulPeekRemove 1               /* PM_REMOVE */

/* 0x17ad40 — application active et avec le focus */
ACP_tdxBool MAIN_fn_bIsAppliActiveAndReady(void)
{
    ACP_tdxBool bResult = 0;

    if (EngMain_g_stMainInfo.bAppliActive != 0 && EngMain_g_stMainInfo.bAppliReady != 0)
        bResult = 1;
    return bResult;
}

/* 0x17adb0 */
ubiU32 MAIN_fn_ulGetDeviceHeight(void)
{
    return EngMain_g_stMainInfo.ulDeviceHeight;
}

/* 0x17adf0 */
ubiU32 MAIN_fn_ulGetDeviceWidth(void)
{
    return EngMain_g_stMainInfo.ulDeviceWidth;
}

/* 0x17ae30 */
void MAIN_fn_vSetDeviceWidthAndHeight(ubiU32 ulWidth, ubiU32 ulHeight)
{
    EngMain_g_stMainInfo.ulDeviceWidth = ulWidth;
    EngMain_g_stMainInfo.ulDeviceHeight = ulHeight;
}

/* 0x17a800 — suit l'activation de la fenêtre : perte (pause, curseur rendu) ou reprise du focus */
void MAIN_fn_vCheckForEvent(void)
{
    if (EngMain_g_stMainInfo.bAppliActive == 0) {
        if (EngMain_g_stMainInfo.bAppliReady != 0) {
            fn_vSetEngineInPaused();
            fn_b_MFCWinCm_LooseFocus(1);
            GAMITF_fn_vReleaseCursorFromWindow();
            EngMain_g_stMainInfo.bAppliReady = 0;
        }
    } else if (EngMain_g_stMainInfo.bAppliReady == 0) {
        fn_b_MFCWinCm_GainFocus(EngMain_g_stMainInfo.lFocusParam);
        fn_vResetEngineFromPaused();
        EngMain_g_stMainInfo.bAppliReady = 1;
    }
}

/* 0x17b6e0 — traite les messages en attente ; cède la main (Sleep(0)) tant que l'application est inactive */
void MAIN_fn_vTreatWindowsMessages(void)
{
    R3_MSG stMsg;
    ubiS32 bMessage;

    bMessage = PeekMessageA(&stMsg, NULL, 0, 0, MAIN_C_ulPeekRemove);
    while (bMessage != 0) {
        TranslateMessage(&stMsg);
        DispatchMessageA(&stMsg);
        bMessage = PeekMessageA(&stMsg, NULL, 0, 0, MAIN_C_ulPeekRemove);
        if (EngMain_g_stMainInfo.bAppliActive == 0 && EngMain_g_stMainInfo.bAppliReady == 0)
            Sleep(0);
    }
}
