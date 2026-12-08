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

/* ---- Boucle principale ---- */

#include "../gam/gam_engine_struct.h"

#define MAIN_C_ucEngineModeQuit 2           /* fn_vChangeEngineMode quand la sortie est demandée (supposé) */
#define MAIN_C_ucNoModuleId 255
#define MAIN_C_ucMmgMaxChannels 10
#define MAIN_C_ulPathSize 256

extern ubiU8 EngMain_g_ucModuleId;
extern ubiU8 Mmg_g_ucModuleId;

ubiS16 fn_hGetGLDDevice(ubiU32 ulIndex);
void *fn_hGetDrawSemaphore(void);

/* 0x17a6a0 — boucle principale : une initialisation (fn_vChooseTheGoodInit), puis des trames jusqu'à la fin de
 * l'étape (ou la sortie demandée), une désinitialisation ; recommence jusqu'à la fin du jeu */
void fn_v_EngMain_MainLoop(void)
{
    GLI_fn_vNonOptimizedWindowedMode();
    while (EngMain_g_stMainInfo.bExitRequested == 0 && !fn_bEndOfGame()) {
        fn_vChooseTheGoodInit();
        GLI_fn_vOptimizedWindowedMode();
        for (;;) {
            ubiU8 bEnd;

            if (EngMain_g_stMainInfo.bExitRequested != 0) {
                fn_vChangeEngineMode(MAIN_C_ucEngineModeQuit);
                bEnd = 1;
            } else {
                bEnd = fn_bEndOfOneStep();
            }
            if (bEnd != 0)
                break;
            GAM_g_stEngineStructure.swDisplayDevice = fn_hGetGLDDevice(0);
            GAM_g_stEngineStructure.hDrawSemaphore = fn_hGetDrawSemaphore();
            MAIN_fn_vTreatWindowsMessages();
            MAIN_fn_vCheckForEvent(); /* en ligne dans l'original */
            if (GAM_g_stEngineStructure.bEngineIsInPaused == 0)
                fn_vOneTrame();
        }
        GLI_fn_vNonOptimizedWindowedMode();
        fn_vChooseTheGoodDesInit();
    }
}

/* 0x17a990 — initialisations d'avant la fenêtre : identifiants Erm, Mmg, répertoire courant = celui de
 * l'application (chemin jusqu'au dernier « : »), puis initialisation du moteur */
void fn_v_EngMain_GlobalInitBeforeCreateFrame(void)
{
    char szModule[MAIN_C_ulPathSize];
    char szDirectory[MAIN_C_ulPathSize];
    char *p_cChar;
    ubiS32 lLength;

    if (EngMain_g_ucModuleId == MAIN_C_ucNoModuleId)
        EngMain_g_ucModuleId = Erm_fn_ucInitErrMsg();
    if (Mmg_g_ucModuleId == MAIN_C_ucNoModuleId)
        Mmg_g_ucModuleId = Erm_fn_ucInitErrMsg();
    Mmg_fn_vFirstInitMmgModule(MAIN_C_ucMmgMaxChannels);
    GetModuleFileNameA(NULL, szModule, MAIN_C_ulPathSize - 1);
    lLength = (ubiS32)strlen(szModule);
    for (p_cChar = szModule + lLength; lLength >= 0 && *p_cChar != ':'; p_cChar--)
        lLength--;
    strncpy(szDirectory, szModule, (R3_size_t)lLength);
    szDirectory[lLength] = 0;
    SetCurrentDirectoryA(szDirectory);
    GMT_fn_vInitFor3DOS();
    fn_vInitEngineWhenInitApplication();
}
