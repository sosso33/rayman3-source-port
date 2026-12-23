/*
 * main.c — module MAIN (EngMain) : état d'activation de l'application, perte et reprise du focus, boucle des
 * messages de fenêtre, taille du périphérique d'affichage.
 * EN: main.c — MAIN module (EngMain): activation state of the application, loss and recovery of focus, window
 * message loop, display device size.
 */
#include "main.h"
#include "cstring_v11.h"

#define MAIN_C_ulPeekRemove 1               /* PM_REMOVE */

/* 0x17ad40 — application active et avec le focus | EN: application active and with focus */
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

/* 0x17a800 — suit l'activation de la fenêtre : perte (pause, curseur rendu) ou reprise du focus
 * EN: follows window activation: loss (pause, cursor given back) or recovery of focus */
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

/* 0x17b6e0 — traite les messages en attente ; cède la main (Sleep(0)) tant que l'application est inactive
 * EN: processes pending messages; yields (Sleep(0)) while the application is inactive */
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

/* ---- Boucle principale ---- | EN: ---- Main loop ---- */

#include "../gam/gam_engine_struct.h"

#define MAIN_C_ucEngineModeQuit 2           /* fn_vChangeEngineMode quand la sortie est demandée (supposé)
                                             * EN: fn_vChangeEngineMode when exit is requested (assumed) */
#define MAIN_C_ucNoModuleId 255
#define MAIN_C_ucMmgMaxChannels 10
#define MAIN_C_ulPathSize 256

extern ubiU8 EngMain_g_ucModuleId;
extern ubiU8 Mmg_g_ucModuleId;

ubiS16 fn_hGetGLDDevice(ubiU32 ulIndex);
void *fn_hGetDrawSemaphore(void);

/* 0x17a6a0 — boucle principale : une initialisation (fn_vChooseTheGoodInit), puis des trames jusqu'à la fin de
 * l'étape (ou la sortie demandée), une désinitialisation ; recommence jusqu'à la fin du jeu
 * EN: main loop: one initialization (fn_vChooseTheGoodInit), then frames until the end of
 * the stage (or the requested exit), one deinitialization; starts over until the end of the game */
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
            MAIN_fn_vCheckForEvent(); /* en ligne dans l'original | EN: inline in the original */
            if (GAM_g_stEngineStructure.bEngineIsInPaused == 0)
                fn_vOneTrame();
        }
        GLI_fn_vNonOptimizedWindowedMode();
        fn_vChooseTheGoodDesInit();
    }
}

/* 0x17a990 — initialisations d'avant la fenêtre : identifiants Erm, Mmg, répertoire courant = celui de
 * l'application (chemin jusqu'au dernier « : »), puis initialisation du moteur
 * EN: initializations before the window: Erm identifiers, Mmg, current directory = that of the
 * application (path up to the last ":"), then engine initialization */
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

/* ---- Focus de la fenêtre et vue du moteur (couche MFC/Win32 imitée par le portage) ----
 * EN: ---- Window focus and engine view (MFC/Win32 layer imitated by the port) ---- */

#define MAIN_C_ulRestoreWaitMs 500          /* attente du sémaphore de dessin avant de tout recharger
                                             * EN: wait for the drawing semaphore before reloading everything */
#define MAIN_C_ulWaitTimeout 258            /* WAIT_TIMEOUT */
#define MAIN_C_ulRestoreTextColor 0x0000ff  /* rouge (COLORREF 0x00bbggrr) | EN: red (COLORREF 0x00bbggrr) */
#define MAIN_C_ulDrawTextCenter 1           /* DT_CENTER */
#define MAIN_C_ulSrcCopy 0x00cc0020         /* SRCCOPY */
#define MAIN_C_lRestoreBitmapHalfWidth 160  /* image « restauration » centrée : 320 × 240 (supposé)
                                             * EN: centered "restore" image: 320 × 240 (assumed) */
#define MAIN_C_lRestoreBitmapHalfHeight 120
#define MAIN_C_ucModeInitApplication 1      /* modes du moteur où la vignette est affichée (supposé :
                                             * EN: engine modes where the thumbnail is displayed (assumed: */
#define MAIN_C_ucModeEnterGame 3            /* écrans de chargement) | EN: loading screens) */
#define MAIN_C_ucModeChangeLevel 5
#define MAIN_C_ulDeviceBitsPerPixel 16
#define MAIN_C_ulDeviceUnknown34 10
#define MAIN_C_ulPercentFull 100
#define MAIN_C_ulPerMilleFull 1000

extern void *MAIN_g_hRestoringDataBitmap;
extern ubiU32 VID_g_bPlayingVideoAfterLevel;
extern void (*GAM_g_p_fnDisplayLoop)(ubiU8 ucParam);
extern void (*GAM_g_p_fnReadInputLoop)(void);
extern char GAM_g_szLocalizedText1[];

void fn_vEmptyFunction(void);
void fn_vEmptyFunction2(ubiU8 ucParam);
void fn_vDisplayAll(ubiU8 ucParam);
void fn_vEngineReadInput(void);
void IPT_fn_vActivateAllEntryElements(void);
void IPT_fn_vDesactivateAllEntryElements(void);
void IPT_fn_vResetInputEntry(void);
ubiS32 GLI_fn_lIsFullScreenMode(void);
ubiS32 GLI_fn_lDisplayModeWidth(void);
ubiS32 GLI_fn_lDisplayModeHeight(void);
ubiS32 GLI_fn_vLoadDisplayMode(void);       /* rend 1 malgré son préfixe (li r3,1)
                                             * EN: returns 1 despite its prefix (li r3,1) */
ubiS32 GLI_fn_lChooseDisplayMode(void);
void GLI_DX8_DesInitSpriteEngine(void);
void GLI_fn_vHandleArrayOfGeometricBeforeEnding(void);
void GLI_fn_vHandleArrayOfGeometricAfterLoading(void);
void GLI_fn_vResetBigGlobalCamera(void);
void SHW_fn_vDesInitShadow(ubiS16 hDevice);
void SHW_fn_vInitShadow(ubiS16 hDevice, ubiS32 bCreate);
void MOR_fn_vRemoveAllMorphedObjects(void);
void fn_vLastDeinitMorphTaskList(void);
void VIG_fn_vFreeVignette(void);
void VIG_fn_vRefreshActualVignette(void);
void GLI_DRV_vUnLoadTextures(void);
void GLI_vCloseGli(void);
void GLI_xInitGli(void);
void GAM_fn_vSetEngineInFixMode(void);
void GAM_fn_vSetEngineInLevelMode(void);
void fn_vInitArrayOfGeometricsForAllFamilies(ubiS32 bTransition);
void fn_vInitArrayOfGeometricsForAllSectors(ubiS32 bTransition);
void GLI_vReloadTextures(void);
ubiU8 fn_eGetEngineMode(void);
void GLI_fn_vCloseBigFileTextures(void);
void VIDSPE_fn_vVideoGainFocus(void);
void VIDSPE_fn_vVideoLoseFocus(void);
void SND_fn_vResumeSound(void);
void SND_fn_vPauseSound(void);
void GAMITF_fn_vClipCursorInWindowIfNeeded(void);
ACP_tdxBool GLD_bCreateDevice(GLD_tdstDeviceAttributes *p_stAttributes, ubiS16 *p_hDevice);
ACP_tdxBool GLD_bCreateViewport(ubiS16 hDev, GLD_tdstViewportAttributes *p_stVpt, ubiS16 *p_hVp);
ACP_tdxBool GLD_bGiveSpecificAttributesToViewport(ubiS16 hDev, ubiS16 hVp, void *p_vSpecific);
ubiS16 GLI_xAdjustCameraToViewport(ubiS16 hDev, ubiS16 hVpt, GLD_tdstCamera_ *p_stCam);

/* 0x17b7d0 — dessine l'image « restauration des données » au centre de l'écran et le texte localisé n° 1 en
 * rouge, centré en haut (pendant le rechargement qui suit la reprise du focus en plein écran)
 * EN: draws the "restoring data" image at the center of the screen and localized text no. 1 in
 * red, centered at the top (during the reload that follows recovery of focus in full screen) */
void fn_vDisplayRestoringDataBitmap(void *hWnd)
{
    void *hBitmap = MAIN_g_hRestoringDataBitmap;
    R3_PAINTSTRUCT stPaint;
    R3_BITMAP stBitmap;
    R3_RECT stRect;
    void *hDC;
    void *hMemDC;
    void *hOldObject;
    ubiS32 lHalfHeight;

    hDC = BeginPaint(hWnd, &stPaint);
    hMemDC = CreateCompatibleDC(NULL);
    hOldObject = SelectObject(hMemDC, hBitmap);
    GetObjectA(hBitmap, (ubiS32)sizeof(R3_BITMAP), &stBitmap);
    stRect.lLeft = 0;
    stRect.lRight = GLI_fn_lDisplayModeWidth();
    stRect.lTop = 0;
    stRect.lBottom = GLI_fn_lDisplayModeHeight();
    lHalfHeight = GLI_fn_lDisplayModeHeight() / 2;
    BitBlt(hDC, GLI_fn_lDisplayModeWidth() / 2 - MAIN_C_lRestoreBitmapHalfWidth,
           lHalfHeight - MAIN_C_lRestoreBitmapHalfHeight, stBitmap.lWidth, stBitmap.lHeight, hMemDC, 0, 0,
           MAIN_C_ulSrcCopy);
    SetTextColor(hDC, MAIN_C_ulRestoreTextColor);
    DrawTextA(hDC, GAM_g_szLocalizedText1, -1, &stRect, MAIN_C_ulDrawTextCenter);
    SelectObject(hMemDC, hOldObject);
    DeleteDC(hMemDC);
    EndPaint(hWnd, &stPaint);
}

/* 0x17b150 — reprise du focus : titre « restauration », boucles d'affichage et de lecture des entrées rétablies ;
 * en plein écran, tout l'affichage est réinitialisé et les textures rechargées (sous le sémaphore de dessin ; rien
 * de plus si on ne l'obtient pas en 500 ms) ; puis titre normal, vidéo, son, curseur. Rend toujours 0
 * EN: focus recovery: "restore" title, display and input read loops reestablished;
 * in full screen, the whole display is reinitialized and the textures reloaded (under the drawing
 * semaphore;
 * nothing more if it is not obtained within 500 ms); then normal title, video, sound, cursor. Always
 * returns 0 */
ubiS32 fn_b_MFCWinCm_GainFocus(ubiS32 lParam)
{
    EngMain_tdstMainInfo *p_stInfo = &EngMain_g_stMainInfo;
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    void *hWnd;

    (void)lParam;
    if (p_stInfo->bAppliReady != 0)
        return 0;
    hWnd = p_stInfo->hApplicationWindow;
    if (hWnd == NULL)
        return 0;
    SetWindowTextA(hWnd, p_stInfo->szWindowTitleRestoring);
    UpdateWindow(hWnd);
    SetForegroundWindow(hWnd);
    if (GAM_g_p_fnDisplayLoop == fn_vEmptyFunction2)
        GAM_g_p_fnDisplayLoop = fn_vDisplayAll;
    if (GAM_g_p_fnReadInputLoop == fn_vEmptyFunction) {
        GAM_g_p_fnReadInputLoop = fn_vEngineReadInput;
        IPT_fn_vActivateAllEntryElements();
    }
    if (GLI_fn_lIsFullScreenMode() != 0) {
        ubiU8 ucMode;

        if (WaitForSingleObject(p_stInfo->hDrawSemaphore, MAIN_C_ulRestoreWaitMs) == MAIN_C_ulWaitTimeout)
            return 0;
        GLI_DX8_DesInitSpriteEngine();
        if (VID_g_bPlayingVideoAfterLevel == 0)
            GLI_fn_vHandleArrayOfGeometricBeforeEnding();
        SHW_fn_vDesInitShadow(p_stEngine->swDisplayDevice);
        MOR_fn_vRemoveAllMorphedObjects();
        fn_vLastDeinitMorphTaskList();
        VIG_fn_vFreeVignette();
        GLI_DRV_vUnLoadTextures();
        GLI_vCloseGli();
        GAM_fn_vSetEngineInFixMode();
        GLI_xInitGli();
        GAM_fn_vSetEngineInLevelMode();
        fn_vDisplayRestoringDataBitmap(hWnd);
        SHW_fn_vInitShadow(p_stEngine->swDisplayDevice, 0);
        if (VID_g_bPlayingVideoAfterLevel == 0) {
            fn_vInitArrayOfGeometricsForAllFamilies(0);
            fn_vInitArrayOfGeometricsForAllSectors(0);
            fn_vInitArrayOfGeometricsForAllFamilies(1);
            fn_vInitArrayOfGeometricsForAllSectors(1);
            GLI_fn_vHandleArrayOfGeometricAfterLoading();
        }
        if (VID_g_bPlayingVideoAfterLevel != 0)
            GAM_fn_vSetEngineInFixMode();
        GLI_vReloadTextures();
        ucMode = fn_eGetEngineMode();
        if (ucMode == MAIN_C_ucModeEnterGame || ucMode == MAIN_C_ucModeInitApplication
            || ucMode == MAIN_C_ucModeChangeLevel)
            VIG_fn_vRefreshActualVignette();
        GLI_fn_vCloseBigFileTextures();
        ReleaseSemaphore(p_stInfo->hDrawSemaphore, 1, NULL);
    }
    p_stEngine->bNoInputRead = 0;
    SetWindowTextA(hWnd, p_stInfo->szWindowTitle);
    UpdateWindow(hWnd);
    SetForegroundWindow(hWnd);
    VIDSPE_fn_vVideoGainFocus();
    SND_fn_vResumeSound();
    GAMITF_fn_vClipCursorInWindowIfNeeded();
    return 0;
}

/* 0x17b380 — perte du focus : plus d'affichage ni de lecture des entrées, entrées désactivées, titre « pause »,
 * vidéo et son en pause, curseur rendu. Rend toujours 0
 * EN: focus loss: no more display or input reading, inputs deactivated, "pause" title,
 * video and sound paused, cursor given back. Always returns 0 */
ubiS32 fn_b_MFCWinCm_LooseFocus(ubiS32 lParam)
{
    EngMain_tdstMainInfo *p_stInfo = &EngMain_g_stMainInfo;
    void *hWnd;

    (void)lParam;
    if (p_stInfo->bAppliReady == 0)
        return 0;
    GLI_fn_vResetBigGlobalCamera();
    GAM_g_p_fnDisplayLoop = fn_vEmptyFunction2;
    GAM_g_p_fnReadInputLoop = fn_vEmptyFunction;
    IPT_fn_vResetInputEntry();
    IPT_fn_vDesactivateAllEntryElements();
    hWnd = p_stInfo->hApplicationWindow;
    p_stInfo->lSavedFocusParam = p_stInfo->lFocusParam;
    GAM_g_stEngineStructure.bNoInputRead = 1;
    if (hWnd != NULL) {
        SetWindowTextA(hWnd, p_stInfo->szWindowTitlePaused);
        UpdateWindow(hWnd);
    }
    VIDSPE_fn_vVideoLoseFocus();
    SND_fn_vPauseSound();
    GAMITF_fn_vReleaseCursorFromWindow();
    return 0;
}

/* 0x17b960 — crée le périphérique d'affichage (taille du mode d'affichage, fenêtre de l'application, 16 bits),
 * une fenêtre de rendu sur tout le périphérique et lui donne sa partie propre au pilote ; ajuste la caméra s'il y
 * en a une. Quitte le programme si aucun mode d'affichage n'est disponible. Rend 0 en cas d'échec
 * EN: creates the display device (display mode size, application window, 16 bits),
 * a render window over the whole device and gives it its driver-specific part; adjusts the camera if there
 * is
 * one. Quits the program if no display mode is available. Returns 0 on failure */
ACP_tdxBool fn_b_WinMain_CreateEngineView(void)
{
    EngMain_tdstMainInfo *p_stInfo = &EngMain_g_stMainInfo;
    GLD_tdstDeviceAttributes stDevice;
    GLD_tdstViewportAttributes stViewport;
    R3_RECT stClientRect;
    ubiS32 lHeight;

    /* champs non écrits ici, laissés non initialisés par l'original et lus par GLD : mis à zéro
     * EN: fields not written here, left uninitialized by the original and read by GLD: zeroed */
    memset(&stDevice, 0, sizeof(stDevice));
    memset(&stViewport, 0, sizeof(stViewport));
    if (GLI_fn_vLoadDisplayMode() == 0)
        exit(-1);
    if (GLI_fn_lChooseDisplayMode() == 0)
        exit(-1);
    lHeight = GLI_fn_lDisplayModeHeight();
    MAIN_fn_vSetDeviceWidthAndHeight((ubiU32)GLI_fn_lDisplayModeWidth(), (ubiU32)lHeight);
    GetClientRect(p_stInfo->hApplicationWindow, &stClientRect); /* résultat non utilisé | EN: result not used */
    stDevice.bExclusive = 1;
    stDevice.ulRequestedHeight = MAIN_fn_ulGetDeviceWidth(); /* sic : nom du champ supposé (gld.h)
                                                              * EN: sic: field name assumed (gld.h) */
    stDevice.ulRequestedWidth = MAIN_fn_ulGetDeviceHeight();
    stDevice.ulBitsPerPixel = MAIN_C_ulDeviceBitsPerPixel;
    stDevice.ulUnknown28 = p_stInfo->hApplicationWindow;
    stDevice.ulUnknown2c = p_stInfo->hApplicationWindow;
    stDevice.ulUnknown34 = MAIN_C_ulDeviceUnknown34;
    if (!GLD_bCreateDevice(&stDevice, &p_stInfo->wGLDDevice))
        return 0;
    stViewport.ulLeftPerMille = 0;
    stViewport.ulTopPerMille = 0;
    stViewport.ulRightPerMille = MAIN_C_ulPerMilleFull;
    stViewport.ulBottomPerMille = MAIN_C_ulPerMilleFull;
    stViewport.ulWidthPercent = MAIN_C_ulPercentFull;
    stViewport.ulHeightPercent = MAIN_C_ulPercentFull;
    stViewport.lLeft = 0;
    stViewport.lTop = 0;
    if (!GLD_bCreateViewport(p_stInfo->wGLDDevice, &stViewport, &p_stInfo->wGLDViewport))
        return 0;
    if (!GLD_bGiveSpecificAttributesToViewport(p_stInfo->wGLDDevice, p_stInfo->wGLDViewport,
                                               &p_stInfo->stViewportSpecific))
        return 0;
    if (p_stInfo->stViewportSpecific.p_stCam != NULL)
        GLI_xAdjustCameraToViewport(p_stInfo->wGLDDevice, p_stInfo->wGLDViewport,
                                    p_stInfo->stViewportSpecific.p_stCam);
    return 1;
}

/* 0x15f0f0 — boucle de lecture des entrées pendant la perte du focus : ne fait rien
 * EN: input read loop during focus loss: does nothing */
void fn_vEmptyFunction(void)
{
}

/* ===================================================================================================== *
 * Trame du moteur (vague 11)
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Engine frame (wave 11)
 * ===================================================================================================== */

#define MAIN_C_ucEngineModeStopped 2          /* mode du moteur sans trame : arrêt (même valeur que
                                               * MAIN_C_ucEngineModeQuit, posée quand la sortie est demandée)
                                               * EN: engine mode without a frame: stop (same value as
                                               * MAIN_C_ucEngineModeQuit, set when exit is requested) */
#define MAIN_C_ucEngineModePlayerDead 8       /* (supposé, comme src/ai_engine/engine.c)
                                               * EN: (assumed, like src/ai_engine/engine.c) */
#define MAIN_C_ucEngineModePlaying 9          /* en jeu : posé à la fin de chaque initialisation
                                               * (fn_vChooseTheGoodInit, gam_level.c)
                                               * EN: in game: set at the end of each initialization
                                               * (fn_vChooseTheGoodInit, gam_level.c) */
#define MAIN_C_ulFrameRateLimitUnread 0xFFFFFFFFu
#define MAIN_C_ulMicroSecondsPerSecond 1000000u
#define MAIN_C_ulMaxFrameTime 50000u          /* µs */
#define MAIN_C_lFixViewport 4                 /* fenêtre des objets superposés | EN: viewport of the overlaid objects */
#define MAIN_C_lNbViewportsInOrder 4
#define MAIN_C_ucNoViewport 255
#define MAIN_C_uwErmCallerEngine 48
#define MAIN_C_uwErmErrorFlip 44              /* échec de l'échange des tampons (supposé)
                                               * EN: failure of the buffer swap (assumed) */
#define MAIN_C_eSynchroFlip ((GLD_tdeSynchro)254)
#define MAIN_C_eIdxModeSlowFrame 1            /* mode IndirectX posé quand une trame de changement de niveau est
                                                 trop longue (supposé)
                                                 EN: IndirectX mode set when a level change frame is
                                                 too long (assumed) */
#define MAIN_C_eIdxModeNone 0

extern void (*GAM_g_p_fnEngineLoop)(ubiU8 ucParam);
extern ubiU8 AGO_g_ucCurrentViewportId;
extern ubiU8 GAM_g_ucModuleId;
extern ubiU32 GAM_g_ulFrameRateLimit;
extern unsigned long long GAM_g_ullMaxFrameTime;
extern unsigned long long GAM_g_ullMinFrameTime;
extern ubiU8 GAM_g_a_ucViewportDisplayOrder[MAIN_C_lNbViewportsInOrder];
extern ubiU8 GAM_g_bUseViewportDisplayOrder;

void AI_vBatchProccessOrder(void);
void GLI_fn_vDoInstantFadeIn(void);
ACP_tdxBool GLD_bFlipDeviceWithSynchro(ubiS16 hDev, GLD_tdeSynchro eSynchro);
void Erm_fn_ClearLastError(ubiU32 ulChannel);
void Erm_fn_v_UpdateLastError(ubiU16 uwModuleId, ubiU8 ucChannel, ubiU32 ulErrorNumber, ubiU16 uwSeverity,
                              ubiS32 lDebugLevel, ubiU8 ucTypeOfError, ubiU8 ucMode, char *szMessage);
void fn_vActualizeEngineClock(void);
void SHW_fn_vGlobalInitShadowCounter(void);
ACP_tdxBool GLD_bClearViewportWithChoice(ubiS16 hDev, ubiS16 hVp, ubiS16 wChoice);
void CAM_fn_vActualizeAViewport(ubiS32 lViewport);
void HIE_fn_vInitMatrixStack(void);
ACP_tdxBool HIE_fn_bInitCameraMatrixStack(GLD_tdstViewportAttributes *p_stVpt);
void fn_vDisplayFix(ubiU8 ucPlayer);
void fn_vClearPlayanimTempGeometricObjects(void);
void DEMO_fn_vCloseFirstInit(void);

/* Limite de trames par seconde du portage (réglage « FrameRateLimit »), lue une fois
 * EN: Frames per second limit of the port ("FrameRateLimit" setting), read once */
static void MAIN_fn_vReadFrameRateLimit(void)
{
    R3_CString stName;

    MAIN_fn_vConstructCString(&stName, "FrameRateLimit");
    GAM_g_ulFrameRateLimit = (ubiU32)R3_GetGameFlag(&stName);
    MAIN_fn_vDestroyCString(&stName);
    GAM_g_ullMaxFrameTime = MAIN_C_ulMaxFrameTime;
    /* divwu : une limite nulle donne une division par zéro (résultat non défini sur PowerPC, 0 sur le G4 émulé ;
     * gardée ici pour un hôte où elle ferait une exception)
     * EN: divwu: a zero limit gives a division by zero (undefined result on PowerPC, 0 on the emulated G4;
     * kept here for a host where it would raise an exception) */
    GAM_g_ullMinFrameTime = GAM_g_ulFrameRateLimit != 0 ? MAIN_C_ulMicroSecondsPerSecond / GAM_g_ulFrameRateLimit
                                                        : 0;
}

/* 0x15e950 — une trame du moteur : boucle du moteur, ordres de l'IA, échange des tampons, horloge, affichage de
 * chaque fenêtre de joueur puis des objets superposés, lecture des entrées ; attend ensuite le reste de la durée
 * minimale d'une trame, et signale au portage les trames trop longues d'un changement de niveau
 * EN: one engine frame: engine loop, AI commands, buffer swap, clock, display of
 * each player window then of the overlaid objects, input reading; then waits out the rest of the minimum
 * duration of a frame, and reports to the port the too-long frames of a level change */
void fn_vOneTrame(void)
{
    unsigned long long ullStart, ullElapsed;
    ubiU8 ucViewport;
    ubiU8 eMode;
    ubiS32 l;

    if (GAM_g_ulFrameRateLimit == MAIN_C_ulFrameRateLimitUnread)
        MAIN_fn_vReadFrameRateLimit();
    ullStart = R3_GetTimeInUS();
    GAM_g_stEngineStructure.swDisplayDevice = fn_hGetGLDDevice(0);
    GAM_g_stEngineStructure.hDrawSemaphore = fn_hGetDrawSemaphore();
    if (GAM_g_stEngineStructure.eEngineMode == MAIN_C_ucEngineModeStopped)
        return;
    R3_PROF_BEGIN(MOTEUR);
    GAM_g_p_fnEngineLoop(0);
    R3_PROF_BEGIN(ORDRES);
    AI_vBatchProccessOrder();
    R3_PROF_END(ORDRES);
    R3_PROF_END(MOTEUR);
    eMode = GAM_g_stEngineStructure.eEngineMode;
    if (eMode == MAIN_C_ucEngineModeStopped)
        return;
    if (eMode != MAIN_C_ucEngineModePlayerDead) {
        GLI_fn_vDoInstantFadeIn();
        R3_PROF_BEGIN(ECHANGE);
        if (!GLD_bFlipDeviceWithSynchro(GAM_g_stEngineStructure.swDisplayDevice, MAIN_C_eSynchroFlip)) {
            Erm_fn_ClearLastError(0);
            Erm_fn_v_UpdateLastError(MAIN_C_uwErmCallerEngine, GAM_g_ucModuleId, 0, MAIN_C_uwErmErrorFlip, -1, 255,
                                     255, NULL);
        }
        R3_PROF_END(ECHANGE);
    }
    fn_vActualizeEngineClock();
    SHW_fn_vGlobalInitShadowCounter();
    GLD_bClearViewportWithChoice(GAM_g_stEngineStructure.swDisplayDevice, 0, 3);

    /* fenêtres des joueurs | EN: player windows */
    R3_PROF_BEGIN(AFFICHAGE);
    if (GAM_g_bUseViewportDisplayOrder) {
        for (l = 0; l < MAIN_C_lNbViewportsInOrder; l++) {
            ucViewport = GAM_g_a_ucViewportDisplayOrder[l];
            if (ucViewport < GAM_g_stEngineStructure.ucNumberOfPlayers) {
                AGO_g_ucCurrentViewportId = ucViewport;
                GAM_g_p_fnDisplayLoop(ucViewport);
            }
        }
    } else {
        for (ucViewport = 0; ucViewport < GAM_g_stEngineStructure.ucNumberOfPlayers; ucViewport++) {
            AGO_g_ucCurrentViewportId = ucViewport;
            GAM_g_p_fnDisplayLoop(ucViewport);
        }
    }
    AGO_g_ucCurrentViewportId = MAIN_C_ucNoViewport;

    /* objets superposés, entrées | EN: overlaid objects, inputs */
    CAM_fn_vActualizeAViewport(MAIN_C_lFixViewport);
    HIE_fn_vInitMatrixStack();
    HIE_fn_bInitCameraMatrixStack(&GAM_g_stEngineStructure.a_stViewportAttributes[MAIN_C_lFixViewport]);
    R3_FIX2D_BEGIN();                  /* portage natif : 2D et objets superposés non étirés sur écran large
                                        * EN: native port: 2D and overlaid objects not stretched on widescreen */
    R3_PROF_BEGIN(FIXE);
    fn_vDisplayFix(MAIN_C_lFixViewport);
    R3_PROF_END(FIXE);
    R3_FIX2D_END();
    fn_vClearPlayanimTempGeometricObjects();
    R3_PROF_END(AFFICHAGE);
    R3_PROF_BEGIN(ENTREES);
    GAM_g_p_fnReadInputLoop();
    R3_PROF_END(ENTREES);
    DEMO_fn_vCloseFirstInit();

    /* durée de la trame | EN: frame duration */
    ullElapsed = R3_GetTimeInUS() - ullStart;
    if (GAM_g_ulFrameRateLimit != 0 && ullElapsed < GAM_g_ullMinFrameTime)
        Sleep((ubiU32)((GAM_g_ullMinFrameTime - ullElapsed) / 1000));
    if (GAM_g_ullMaxFrameTime < ullElapsed) {
        if (GAM_g_stEngineStructure.eEngineMode == MAIN_C_ucEngineModePlaying)
            R3_IdxSetMode(MAIN_C_eIdxModeSlowFrame, MAIN_C_eIdxModeNone);
    } else if (R3_IdxIsInMode(MAIN_C_eIdxModeSlowFrame)) {
        R3_IdxSetMode(MAIN_C_eIdxModeNone, MAIN_C_eIdxModeSlowFrame);
    }
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
extern char r3n_fn_vEngineReadInput[] __asm__(R3_ASM_NAME("fn_vEngineReadInput"));
ubiU8 EngMain_g_ucModuleId = 0xffu;   /* données+0x12b78 */
ubiU8 GAM_g_a_ucViewportDisplayOrder[MAIN_C_lNbViewportsInOrder];   /* données+0x1f0960 */
ubiU8 GAM_g_bUseViewportDisplayOrder;   /* données+0x1f0964 */
void (*GAM_g_p_fnReadInputLoop)(void) = (void *)r3n_fn_vEngineReadInput;   /* données+0x10ef8 */
ubiU32 GAM_g_ulFrameRateLimit = 0xffffffffu;   /* données+0x44d8 */
unsigned long long GAM_g_ullMaxFrameTime;   /* données+0x1f0950 */
unsigned long long GAM_g_ullMinFrameTime;   /* données+0x1f0958 */
void *MAIN_g_hRestoringDataBitmap;   /* données+0x20a8b0 */
#endif /* R3_NATIVE */
