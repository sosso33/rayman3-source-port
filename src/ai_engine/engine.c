/*
 * engine.c — état général du moteur : mode, pause, horloge, noms de niveau, indicateurs de chargement et de
 * transition, affichage (drapeaux, vignette, format cinémascope), désinitialisations.
 * EN: engine.c — general state of the engine: mode, pause, clock, level names, loading and transition
 * indicators, display (flags, vignette, cinemascope format), deinitializations.
 */
#include "ai_engine.h"

#define C_ucEngineModeMax 12
#define C_ucEngineModePlayerDead 8          /* (supposé) */                  /* modes valides : 1 à 11
                                                                              * EN: valid modes: 1 to 11 */
#define C_uwErmCallerEngine 48
#define C_uwErmErrorEngineModeNotInit 49      /* (supposé) */
#define C_uwErmErrorBadEngineMode 19          /* (supposé) */
#define C_ulCinemascopeRatioMax 100
#define C_lCinemascopeOn 1
#define C_lCinemascopeOff (-1)

/* Drapeaux d'affichage GLI (fn_vSetGLIDisplayFlag) | EN: GLI display flags (fn_vSetGLIDisplayFlag) */
#define C_ulDisplayFlagAll 0xFFFFFFFFu
#define C_ulDisplayFlag2 0x00000001u
#define C_ulDisplayFlag1 0x00000002u
#define C_ulDisplayFlag5 0x00000004u
#define C_ulDisplayFlag4 0x00001000u
#define C_ulDisplayFlag3 0x00008000u
#define C_ulDisplayFlag6 0x00400000u

extern ubiU8 GAM_g_bLoadInProgress;
extern ubiU8 GAM_g_bTransitionInProgress;
extern ubiU8 GAM_g_bTransitionRunning;
extern ubiU8 GAM_g_bDoTransition;
extern ubiU8 GAM_g_bLevelHadTransitionMemory;
extern ubiU8 GAM_g_bTransitionMemoryAvailable;
extern ubiS32 GAM_g_lTransitionBloc;
extern ubiU32 GAM_g_ulCinemascopeRatio;
extern ubiS32 GAM_g_lCinemascopeState;
extern ubiS32 GAM_g_a_lCinemascopeSize[2];
extern ubiS32 GAM_g_a_lCinemascopeOffset[2];
extern ubiU8 GAM_g_bDisplayVignette;
extern ubiU32 GAM_g_ulDetailsValue;           /* premier champ de GAM_g_stOptions
                                               * EN: first field of GAM_g_stOptions */
extern ubiS32 HIE_g_lGlobalMatrixFrameCounter;
extern ubiS32 GAM_g_lPausedGlobalMatrixFrameCounter;
extern _stTimerCount GAM_g_stClockCount;
extern _stTimerCount GAM_g_stSavedClockCount;
extern ubiU32 GAM_g_ulFrameLengthTicks;

void SND_fn_vPauseSound(void);
void SND_fn_vKillAllObjectSound(void);
void SND_fn_vResumeSound(void);
ubiS32 SND_fn_iDesInitSound(void);
ACP_tdxBool SND_fn_bDesInitDataLoadSnd(void);
void GAM_fn_vSetEngineInFixMode(void);
void GAM_fn_vDestroyGameDeviceAndViewPorts(void);
void IPT_fn_vDesinitInput(void);
void IPT_fn_vReadInput(ubiU32 ulTime);
void VIG_fn_vCloseBigFileVignette(void);
void DEMO_fn_vDesInitGame(void);
void SAV2_fn_vDesInit(void);
void fn_vLastDesinitFamilyStructure(void);
void fn_vAnalyse3DOSSpecialInputActions(void);
ubiS16 TMR_fn_wInitLibrary(void);
ubiU32 fn_ulTimerTickPerSecond(ubiS16 wType);
ubiU32 fn_ulDetermineUsefulDT(void);
typedef struct GLI_tdstCamera_ GLI_tdstCamera;
ubiS16 GLI_xSetViewportCamera(ubiS16 hDev, ubiS16 hVpt, GLI_tdstCamera *p_stCam);

/* ---- Mode du moteur, pause ---- | EN: ---- Engine mode, pause ---- */

/* 0x1967c0 */
ubiU8 fn_eGetEngineMode(void)
{
    return GAM_g_stEngineStructure.eEngineMode;
}

/* 0x197f40 — change le mode du moteur ; erreurs si le moteur n'avait pas de mode ou si le mode est invalide
 * EN: changes the engine mode; errors if the engine had no mode or if the mode is invalid */
void fn_vChangeEngineMode(ubiU8 eMode)
{
    if (GAM_g_stEngineStructure.eEngineMode == 0)
        Erm_fn_v_UpdateLastError(C_uwErmCallerEngine, GAM_g_ucModuleId, 0, C_uwErmErrorEngineModeNotInit, -1,
                                 255, 255, NULL);
    if (eMode == 0 || eMode >= C_ucEngineModeMax) {
        Erm_fn_ClearLastError(0);
        Erm_fn_v_UpdateLastError(C_uwErmCallerEngine, GAM_g_ucModuleId, 0, C_uwErmErrorBadEngineMode, -1,
                                 255, 255, NULL);
    }
    GAM_g_stEngineStructure.eEngineMode = eMode;
}

/* 0x196800 */
ubiU8 fn_bIsEngineInPause(void)
{
    return GAM_g_stEngineStructure.bEngineIsInPaused;
}

/* 0x1a3ef0 */
ubiU8 EngineIsFrozen(void)
{
    return GAM_g_stEngineStructure.bEngineFrozen;
}

/* 0x196750 — met le moteur en pause : compteur de trames des matrices, horloge et sons mis de côté
 * EN: pauses the engine: matrix frame counter, clock and sounds set aside */
void fn_vSetEngineInPaused(void)
{
    GAM_g_stEngineStructure.bEngineIsInPaused = 1;
    GAM_g_lPausedGlobalMatrixFrameCounter = HIE_g_lGlobalMatrixFrameCounter;
    fn_vSaveEngineClock();
    SND_fn_vPauseSound();
}

/* 0x1966e0 — sort de la pause | EN: leaves the pause */
void fn_vResetEngineFromPaused(void)
{
    GAM_g_stEngineStructure.bEngineIsInPaused = 0;
    HIE_g_lGlobalMatrixFrameCounter = GAM_g_lPausedGlobalMatrixFrameCounter;
    fn_vLoadEngineClock();
    SND_fn_vResumeSound();
}

/* 0x1b3980 — mort du joueur : matrices de la structure moteur remises à l'identité, sons des objets coupés,
 * passage au mode moteur 8 (rechargement, supposé)
 * EN: player death: matrices of the engine structure reset to identity, object sounds cut,
 * switch to engine mode 8 (reload, assumed) */
void fn_vSnifThePlayerIsDead(void)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;

    MAT_fn_vSetIdentity(&p_stEngine->stMatrix620);
    MAT_fn_vSetIdentity(&p_stEngine->stMatrix674);
    p_stEngine->bRestoreSavedMatrices = 0;
    SND_fn_vKillAllObjectSound();
    fn_vChangeEngineMode(C_ucEngineModePlayerDead);
}

ubiS16 fn_hGetGLDDevice(ubiU32 ulIndex);
void *fn_hGetDrawSemaphore(void);

/* 0x1a3b50 — première initialisation de la structure moteur : périphérique d'affichage, listes vides, un seul
 * joueur
 * EN: first initialization of the engine structure: display device, empty lists, a single
 * player */
void fn_vInitEngineStruct(void)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    ubiS32 lI;

    p_stEngine->swDisplayDevice = fn_hGetGLDDevice(0);
    p_stEngine->hDrawSemaphore = fn_hGetDrawSemaphore();
    p_stEngine->bNoInputRead = 0;
    p_stEngine->ucUnknown05c = 255;
    p_stEngine->stCameraList.hFirstElement = NULL;
    p_stEngine->stCameraList.hLastElement = NULL;
    p_stEngine->stCameraList.lNumberOfElements = 0;
    p_stEngine->a_pvList604[0] = NULL;
    p_stEngine->a_pvList604[1] = NULL;
    p_stEngine->a_pvList604[2] = NULL;
    p_stEngine->hFirstAlwaysActiveCharacter = NULL;
    p_stEngine->hLastAlwaysActiveCharacter = NULL;
    p_stEngine->lNbAlwaysActiveCharacters = 0;
    p_stEngine->ucWorldMapValueA = 0;
    p_stEngine->ucWorldMapValueB = 0;
    p_stEngine->ucWorldMapFlag = 0;
    p_stEngine->ucNumberOfPlayers = 1;
    p_stEngine->ucNumberOfColumns = 1;
    p_stEngine->ucAspectRatio = 0;
    for (lI = 0; lI < 4; lI++)
        p_stEngine->a_hMainPlayer[lI] = NULL;
}

/* ---- Horloge du moteur ---- | EN: ---- Engine clock ---- */

/* 0x1aad10 — crée le chronomètre du moteur et calcule le nombre de tops par milliseconde
 * EN: creates the engine timer and computes the number of ticks per millisecond */
void fn_vFirstInitEngineClock(void)
{
    TMR_fn_wInitLibrary();
    GAM_g_stEngineStructure.wEngineTimer = TMR_fn_wCreateTimer(1);
    GAM_g_stEngineStructure.ulTicksPerMilliSecond = fn_ulTimerTickPerSecond(1) / 1000;
}

/* 0x1aac80 — durée d'une trame en secondes (supposé) | EN: duration of a frame in seconds (assumed) */
void fn_vInitFrameLenght(void)
{
    ubiU32 ulTicksPerSecond = fn_ulTimerTickPerSecond(1);

    GAM_g_stEngineStructure.xFrameLength = (MTH_tdxReal)GAM_g_ulFrameLengthTicks / (MTH_tdxReal)ulTicksPerSecond;
}

/* 0x1aa890 */
void fn_vStopEngineClock(void)
{
    TMR_fn_wStopTimer(GAM_g_stEngineStructure.wEngineTimer);
}

/* 0x1aa8f0 — remet l'horloge à zéro et la démarre ; compteurs de trames remis à zéro
 * EN: resets the clock and starts it; frame counters reset */
void fn_vStartEngineClock(void)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    _stTimerCount stCount;
    ubiS32 lI;

    TMR_fn_wResetTimer(p_stEngine->wEngineTimer);
    TMR_fn_wStartTimer(p_stEngine->wEngineTimer);
    TMR_fn_wReadTimer(p_stEngine->wEngineTimer, &stCount);
    p_stEngine->stLastCount = stCount;
    p_stEngine->ulCurrentTimerCount = stCount.ulLowPart / p_stEngine->ulTicksPerMilliSecond;
    p_stEngine->ulUsefulDeltaTime = fn_ulDetermineUsefulDT();
    p_stEngine->ulTrameNumber = 1;
    p_stEngine->lUnknown074 = 1;
    for (lI = 0; lI < C_lNbEngineClockCounters; lI++)
        p_stEngine->a_ulClockCounters[lI] = 0;
}

/* 0x1aa540 — met de côté l'heure du moteur (avant une pause) | EN: sets aside the engine time (before a pause) */
void fn_vSaveEngineClock(void)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    _stTimerCount stCount;
    ubiU32 ulElapsed;

    TMR_fn_wReadTimer(p_stEngine->wEngineTimer, &stCount);
    /* les deux branches de l'original (mot fort égal ou non) calculent la même chose
     * EN: both branches of the original (high word equal or not) compute the same thing */
    ulElapsed = stCount.ulLowPart - p_stEngine->stLastCount.ulLowPart;
    p_stEngine->stSavedCount = stCount;
    GAM_g_stSavedClockCount = GAM_g_stClockCount;
    p_stEngine->ulPauseTime = p_stEngine->ulCurrentTimerCount + ulElapsed / p_stEngine->ulTicksPerMilliSecond;
}

/* 0x1aa4c0 — reprend l'heure mise de côté et redémarre le chronomètre
 * EN: restores the time set aside and restarts the timer */
void fn_vLoadEngineClock(void)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;

    p_stEngine->stLastCount.ulLowPart = p_stEngine->stSavedCount.ulLowPart;
    p_stEngine->stLastCount.ulHighPart = p_stEngine->stSavedCount.ulHighPart;
    p_stEngine->ulCurrentTimerCount = p_stEngine->ulPauseTime;
    TMR_fn_wSetTimerValue(p_stEngine->wEngineTimer, &p_stEngine->stLastCount);
    TMR_fn_wStartTimer(p_stEngine->wEngineTimer);
}

/* 0x1af0b0 — lecture des entrées (sauf si l'octet +0x5b de la structure moteur est posé)
 * EN: reading of the inputs (unless byte +0x5b of the engine structure is set) */
void fn_vEngineReadInput(void)
{
    if (GAM_g_stEngineStructure.bNoInputRead != 0)
        return;
    IPT_fn_vReadInput(GAM_g_stEngineStructure.ulCurrentTimerCount);
    fn_vAnalyse3DOSSpecialInputActions();
}

/* 0x1af4b0 — recule le compteur de référence de l'horloge du temps écoulé depuis (mot faible ; retenue sur le
 * mot fort quand le mot faible est plus petit que l'écart)
 * EN: moves the clock reference counter back by the time elapsed since (low word; borrow from the
 * high word when the low word is smaller than the difference) */
void fnIncDeltaTime(void)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    _stTimerCount stCount;
    ubiU32 ulLow;
    ubiU32 ulDelta;

    TMR_fn_wReadTimer(p_stEngine->wEngineTimer, &stCount);
    /* les deux branches de l'original (mot fort égal ou non) calculent la même chose
     * EN: both branches of the original (high word equal or not) compute the same thing */
    ulLow = p_stEngine->stLastCount.ulLowPart;
    ulDelta = stCount.ulLowPart - ulLow;
    if (ulLow < ulDelta) {
        p_stEngine->stLastCount.ulLowPart = p_stEngine->stLastCount.ulLowPart - ulDelta;
        p_stEngine->stLastCount.ulHighPart = p_stEngine->stLastCount.ulHighPart - 1;
    } else {
        p_stEngine->stLastCount.ulLowPart = p_stEngine->stLastCount.ulLowPart - ulDelta;
    }
}

ACP_tdxBool CAM_fn_bCineInfoGetIsDebugCamera(tdstInternalStructurCineinfo *p_stInternal);

/* 0x1ba620 — caméra de la liste au rang où l'on a compté iNb caméras de mise au point (le comptage est testé
 * après chaque caméra, de mise au point ou non)
 * EN: camera of the list at the rank where iNb debug cameras have been counted (the count is tested
 * after each camera, debug or not) */
HIE_tdstSuperObject *fn_hGetDebugCamera(int iNb)
{
    tdstNodeCamera *hNode;
    int iCount = 0;

    for (hNode = GAM_g_stEngineStructure.stCameraList.hFirstElement; hNode != NULL; hNode = hNode->hNextBrother) {
        if (CAM_fn_bCineInfoGetIsDebugCamera(M_hEngineObject(hNode->hCamera)->h_Cineinfo->hCurrent))
            iCount++;
        if (iCount == iNb)
            return hNode->hCamera;
    }
    return NULL;
}

/* ---- Noms de niveau ---- | EN: ---- Level names ---- */

/* 0x197c20 */
char *fn_p_szGetLevelName(void)
{
    return GAM_g_stEngineStructure.szLevelName;
}

/* 0x197ba0 */
char *fn_p_szGetNextLevelName(void)
{
    return GAM_g_stEngineStructure.szNextLevelName;
}

/* 0x197e40 */
char *fn_p_szGetFirstLevelName(void)
{
    return GAM_g_stEngineStructure.szFirstLevelName;
}

/* 0x197b10 */
ubiU8 fn_bIsNextLevelNameValid(void)
{
    return GAM_g_stEngineStructure.szNextLevelName[0] != 0;
}

/* 0x197b60 */
void fn_vFreeNextLevelName(void)
{
    GAM_g_stEngineStructure.szNextLevelName[0] = 0;
}

/* 0x197be0 */
ubiS32 fn_lGetSubMapNumber(void)
{
    return GAM_g_stEngineStructure.lSubMapNumber;
}

/* ---- Chargement et transitions ---- | EN: ---- Loading and transitions ---- */

/* 0x1a6900 */
ubiU8 fn_bIsLoadInProgress(void)
{
    return GAM_g_bLoadInProgress;
}

/* 0x1a6940 */
void fn_vSetLoadIsInProgress(ubiU8 bInProgress)
{
    GAM_g_bLoadInProgress = bInProgress;
}

/* 0x1a68c0 */
ubiU8 fn_bIsTransitionInProgress(void)
{
    return GAM_g_bTransitionInProgress;
}

/* 0x1a69c0 */
ubiU8 fn_bIsTransitionRunning(void)
{
    return GAM_g_bTransitionRunning;
}

/* 0x1a6980 */
void fn_vStopTransition(void)
{
    GAM_g_bTransitionRunning = 0;
}

/* 0x1a6a00 */
void fn_vSetDoTransition(ubiU8 bDo)
{
    GAM_g_bDoTransition = bDo;
}

/* 0x1a6a40 */
ubiU8 fn_bDoTransition(void)
{
    return GAM_g_bDoTransition;
}

/* 0x1a67a0 */
void fn_vSetLevelHadTransitionMemory(ubiU8 bHad)
{
    GAM_g_bLevelHadTransitionMemory = bHad;
}

/* 0x1a67f0 */
ubiU8 fn_bLevelHadTransitionMemory(void)
{
    return GAM_g_bLevelHadTransitionMemory;
}

/* 0x1a6830 */
void fn_vSetLevelHasTransitionMemory(ubiU8 bHas)
{
    GAM_g_bTransitionMemoryAvailable = bHas;
}

/* 0x1a6880 */
ubiU8 fn_bLevelHasTransitionMemory(void)
{
    return GAM_g_bTransitionMemoryAvailable;
}

/* 0x1a5bf0 */
void fn_vSetTransitionBloc(ubiS32 lBloc)
{
    GAM_g_lTransitionBloc = lBloc;
}

/* 0x1a5c30 */
ubiS32 fn_lGetTransitionBloc(void)
{
    return GAM_g_lTransitionBloc;
}

/* 0x1a6750 0x17d2a0 0x1e21f0 — les désallocations des scripts de transition sont toujours permises
 * EN: deallocations by the transition scripts are always allowed */
ubiU8 fn_bScriptTransitionDeallocationCondition(void)
{
    return 1;
}

/* ---- Affichage ---- | EN: ---- Display ---- */

/* 0x197910 — pose ou retire un drapeau d'affichage de *p_ulFlags ; ulWhich 0 : tous les bits. Les drapeaux 3, 5
 * et 6 sont inversés : posés quand bSet est nul (drapeaux « sans … », supposé)
 * EN: sets or clears a display flag of *p_ulFlags; ulWhich 0: all bits. Flags 3, 5
 * and 6 are inverted: set when bSet is zero ("without …" flags, assumed) */
void fn_vSetGLIDisplayFlag(ubiU32 *p_ulFlags, ubiU32 ulWhich, ubiU8 bSet)
{
    switch (ulWhich) {
    case 0:
        if (bSet == 1)
            *p_ulFlags |= C_ulDisplayFlagAll;
        else
            *p_ulFlags = 0;
        break;
    case 2:
        if (bSet == 1)
            *p_ulFlags |= C_ulDisplayFlag2;
        else
            *p_ulFlags &= ~C_ulDisplayFlag2;
        break;
    case 1:
        if (bSet == 1)
            *p_ulFlags |= C_ulDisplayFlag1;
        else
            *p_ulFlags &= ~C_ulDisplayFlag1;
        break;
    case 3:
        if (!bSet)
            *p_ulFlags |= C_ulDisplayFlag3;
        else
            *p_ulFlags &= ~C_ulDisplayFlag3;
        break;
    case 4:
        if (bSet == 1)
            *p_ulFlags |= C_ulDisplayFlag4;
        else
            *p_ulFlags &= ~C_ulDisplayFlag4;
        break;
    case 5:
        if (!bSet)
            *p_ulFlags |= C_ulDisplayFlag5;
        else
            *p_ulFlags &= ~C_ulDisplayFlag5;
        break;
    case 6:
        if (!bSet)
            *p_ulFlags |= C_ulDisplayFlag6;
        else
            *p_ulFlags &= ~C_ulDisplayFlag6;
        break;
    }
}

/* 0x197ab0 */
void fn_vSetDisplayFlag(ubiU32 ulWhich, ubiU8 bSet)
{
    fn_vSetGLIDisplayFlag(&GAM_g_stEngineStructure.ulDisplayFlags, ulWhich, bSet);
}

/* 0x1b1cb0 — réattache la caméra de chaque joueur à sa fenêtre de rendu
 * EN: reattaches the camera of each player to its render window */
void fn_vReputGameViewportCamera(void)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    ubiU8 ucPlayer;

    for (ucPlayer = 0; ucPlayer < p_stEngine->ucNumberOfPlayers; ucPlayer++)
        GLI_xSetViewportCamera(p_stEngine->swDisplayDevice, p_stEngine->a_swViewport[ucPlayer],
                               p_stEngine->a_hViewportCamera[ucPlayer]);
}

/* 0x19e130 */
void fn_vChangeDetailsValue(ubiU32 ulValue)
{
    GAM_g_ulDetailsValue = ulValue;
}

/* 0x19d1a0 — affiche la vignette nommée (ou l'enlève si le nom est nul)
 * EN: displays the named vignette (or removes it if the name is null) */
void fn_vAskToDisplayVignette(char *p_szName)
{
    if (p_szName != NULL) {
        GAM_g_bDisplayVignette = 1;
        VIG_fn_vLoadVignetteInStructure(p_szName);
    } else {
        GAM_g_bDisplayVignette = 0;
        VIG_fn_vFreeVignette();
    }
}

/* 0x19dba0 — rapport du format cinémascope, de 1 à 100 (autres valeurs ignorées)
 * EN: ratio of the cinemascope format, from 1 to 100 (other values ignored) */
void fn_vSetCinemascopeRatio(ubiU32 ulRatio)
{
    if (ulRatio == 0 || ulRatio > C_ulCinemascopeRatioMax)
        return;
    GAM_g_ulCinemascopeRatio = ulRatio;
}

/* 0x19dbf0 — bascule le format cinémascope | EN: toggles the cinemascope format */
void fn_vToggleCinemascope(int iOn)
{
    if (iOn != 0 && GAM_g_lCinemascopeState != C_lCinemascopeOn) {
        GAM_g_lCinemascopeState = iOn;
        GAM_g_a_lCinemascopeSize[0] = 100;
        GAM_g_a_lCinemascopeSize[1] = 100;
        GAM_g_a_lCinemascopeOffset[0] = 0;
        GAM_g_a_lCinemascopeOffset[1] = 0;
        return;
    }
    if (iOn == 0 && GAM_g_lCinemascopeState == C_lCinemascopeOn)
        GAM_g_lCinemascopeState = C_lCinemascopeOff;
}

/* ---- Initialisations et désinitialisations ---- | EN: ---- Initializations and deinitializations ---- */

/* 0x197ee0 */
void fn_vInitAndRegisterAllScriptSections(void)
{
    TXT_fn_vLoadInit();
}

/* 0x1a4430 */
void fn_vDesInitDeadLoop(void)
{
    fn_vDestructAllFatherSonLinks();
    fn_vKillAllAlways();
    AGO_vInit();
}

/* 0x1a4ce0 */
void fn_vLastDesinitEngine(void)
{
    GAM_fn_vSetEngineInFixMode();
    GAM_fn_vDestroyGameDeviceAndViewPorts();
    IPT_fn_vDesinitInput();
    VIG_fn_vCloseBigFileVignette();
    SND_fn_bDesInitDataLoadSnd();
    SND_fn_iDesInitSound();
    fn_vLastDesinitFamilyStructure();
    DEMO_fn_vDesInitGame();
    SAV2_fn_vDesInit();
}

/* 0x1a8110 — surveillance de variables (outil de mise au point absent de cette version)
 * EN: variable watching (debug tool absent from this version) */
ubiS16 fn_wBbDeclareVariable2Monitor(void *p_vVariable, ubiU32 ulSize, char *p_szName, ubiU8 ucType)
{
    return -1;
}

/* 0x1a8090 0x1a80d0 */
ubiU8 fn_bBbStopMonitoring(ubiU32 ulIndex)
{
    return 0;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU8 GAM_g_bDoTransition;   /* données+0x255a43 */
ubiU8 GAM_g_bLevelHadTransitionMemory;   /* données+0x2558e4 */
ubiU8 GAM_g_bLoadInProgress;   /* données+0x255a41 */
ubiU8 GAM_g_bTransitionInProgress;   /* données+0x255a3f */
ubiU8 GAM_g_bTransitionRunning;   /* données+0x255a42 */
ubiS32 GAM_g_lPausedGlobalMatrixFrameCounter;   /* données+0x24ae2c */
ubiS32 GAM_g_lTransitionBloc = 2;   /* données+0x12110 */
_stTimerCount GAM_g_stClockCount;   /* données+0x255af8 */
_stTimerCount GAM_g_stSavedClockCount;   /* données+0x255af0 */
ubiU32 GAM_g_ulDetailsValue;   /* données+0x24c480 */
ubiU32 GAM_g_ulFrameLengthTicks;   /* données+0x1e0b68 */
#endif /* R3_NATIVE */
