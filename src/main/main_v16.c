/*
 * main_v16.c — module MAIN (EngMain) : points d'entrée du jeu (vague 16). Le portage Mac (CMacGame) appelle
 * WinMain, qui prépare les textes de la fenêtre, s'assure d'être la seule instance, crée la fenêtre et l'affichage,
 * lance la boucle principale puis libère le tout.
 * Globales : src/main/globals.tsv (WinMain_g_hMainWindow : src/erm/erm.c).
 */
#include "main.h"

#define MAIN_C_ulCurrentDirectorySize 256
#define MAIN_C_ulClassStyle 0x3003            /* CS_VREDRAW | CS_HREDRAW | CS_BYTEALIGNCLIENT | CS_BYTEALIGNWINDOW */
#define MAIN_C_ulIconId 101                   /* icône de l'application (ressource n° 101) */
#define MAIN_C_ulIdcArrow 32512               /* IDC_ARROW */
#define MAIN_C_ulBackgroundBrush 6            /* COLOR_WINDOWFRAME (HBRUSH = couleur système + 1 ; supposé) */
#define MAIN_C_ulExStyleTopMost 0x00000008    /* WS_EX_TOPMOST */
#define MAIN_C_ulOverlappedWindow 0x00cf0000  /* WS_OVERLAPPEDWINDOW */
#define MAIN_C_lUseDefault ((ubiS32)0x80000000) /* CW_USEDEFAULT */
#define MAIN_C_ulErrorAlreadyExists 183       /* ERROR_ALREADY_EXISTS : une autre instance tourne */
#define MAIN_C_ulSemFailCriticalErrors 1      /* SEM_FAILCRITICALERRORS */
#define MAIN_C_ulSpiGetScreenSaveActive 16    /* SPI_GETSCREENSAVEACTIVE */
#define MAIN_C_ulSpiSetScreenSaveActive 17    /* SPI_SETSCREENSAVEACTIVE */
#define MAIN_C_ulSpiScreenSaverRunning 97     /* SPI_SCREENSAVERRUNNING (bloque les touches du système) */
#define MAIN_C_szApplicationName "Rayman III"
#define MAIN_C_szMutexName "Rayman3"

extern void *WinMain_g_hMainWindow;
extern void *MAIN_g_hRestoringDataBitmap;
extern ubiS32 WinMain_g_lUnknown24b230;
extern char GAM_g_szLocalizedText1[];
extern char Erm_g_szMessageBoxLine2[];
extern char Erm_g_szMessageBoxLine3[];

ubiS32 fn_l_WinMain_WndProc(void *hWnd, ubiU32 uiMessage, ubiU32 wParam, ubiS32 lParam);
void Erm_fn_vSetWndHdl4Request(void *hWnd);
ACP_tdxBool fn_b_WinMain_CreateEngineView(void);
void fn_v_EngMain_GlobalInitBeforeCreateFrame(void);
void fn_v_EngMain_GlobalInitAfterCreateFrame(void);
void fn_v_EngMain_MainLoop(void);
void GAMITF_fn_vAskToClipCursorInWindow(void);
void GAMITF_fn_vClipCursorInWindowIfNeeded(void);
void fn_vCreateTransitionThread(void);
void GLI_xInitGli(void);
void GLI_DX8_DesInitSpriteEngine(void);
void MOR_fn_vRemoveAllMorphedObjects(void);
void fn_vLastDeinitMorphTaskList(void);
void VIG_fn_vFreeVignette(void);
void GLI_DRV_vUnLoadTextures(void);
void GLI_vCloseGli(void);

ubiS32 fn_b_WinMain_CreateMainWindow(void *hInstance, ubiS32 lCmdShow, ubiS32 bTopMost);
void fn_v_EngMain_MainInit(void);
ubiS32 WinMain(void *hInstance, void *hPrevInstance, char *szCmdLine, ubiS32 lCmdShow);

/* 0x17a8c0 — initialisation principale : vide dans cette version */
void fn_v_EngMain_MainInit(void)
{
}

/* 0x17bb00 — fn_b_WinMain_CreateMainWindow__FPQ27MacDoze11HINSTANCE__ii : inscrit la classe de fenêtre (nommée
 * d'après le titre), crée la fenêtre à la taille des options vidéo du portage (au premier plan si bTopMost) et la
 * donne au portage, puis crée la vue du moteur (fn_b_WinMain_CreateEngineView). lCmdShow n'est pas lu. Rend 0 en
 * cas d'échec. */
ubiS32 fn_b_WinMain_CreateMainWindow(void *hInstance, ubiS32 lCmdShow, ubiS32 bTopMost)
{
    EngMain_tdstMainInfo *p_stInfo = &EngMain_g_stMainInfo;
    R3_WNDCLASSA stClass;
    R3_tdstVideoOptions stOptions;
    R3_CMacGame *p_stGame;
    void *hWnd;

    (void)lCmdShow;
    stClass.ulStyle = MAIN_C_ulClassStyle;
    stClass.p_fnWndProc = fn_l_WinMain_WndProc;
    p_stInfo->lUnknown004 = 1;
    stClass.lClassExtra = 0;
    stClass.lWindowExtra = 0;
    stClass.hInstance = hInstance;
    stClass.hIcon = LoadIconA(hInstance, MAIN_C_ulIconId);
    stClass.hCursor = LoadCursorA(NULL, MAIN_C_ulIdcArrow);
    stClass.hBackground = (void *)(R3_uintptr_t)MAIN_C_ulBackgroundBrush;
    stClass.szMenuName = NULL;
    stClass.szClassName = p_stInfo->szWindowTitle;
    if (RegisterClassA(&stClass) == 0)
        return 0;
    p_stGame = R3_GetMacGame();
    p_stGame->p_stVTable->p_fnLoadDisplayOptions(p_stGame, &stOptions);
    hWnd = CreateWindowExA(bTopMost != 0 ? MAIN_C_ulExStyleTopMost : 0, p_stInfo->szWindowTitle,
                           p_stInfo->szWindowTitle, MAIN_C_ulOverlappedWindow, MAIN_C_lUseDefault, MAIN_C_lUseDefault,
                           (ubiS32)stOptions.ulWidth, (ubiS32)stOptions.ulHeight, NULL, NULL, hInstance, NULL);
    R3_CMacGame_SetGameWindow(R3_MacDoze_GetWindowRef(hWnd), 0);
    WinMain_g_hMainWindow = hWnd;
    if (hWnd == NULL)
        return 0;
    p_stInfo->hApplicationWindow = hWnd;
    SetWindowTextA(hWnd, MAIN_C_szApplicationName);
    p_stInfo->bAppliActive = 1;
    Erm_fn_vSetWndHdl4Request(hWnd);
    /* sic : remet à NULL l'image « restauration des données » seulement si elle l'est déjà (sans effet) ; sans
     * doute voulu : la libérer si elle existe, puis la remettre à NULL */
    if (MAIN_g_hRestoringDataBitmap == NULL)
        MAIN_g_hRestoringDataBitmap = NULL;
    p_stInfo->lUnknown004 = 1;
    return fn_b_WinMain_CreateEngineView();
}

/* Textes de la fenêtre et des messages pour une langue : titre pendant la restauration des données (format),
 * lignes 2 et 3 des boîtes de message d'Erm, titre en pause (format), texte localisé n° 1 */
static void MAIN_fn_vSetLanguageTexts(EngMain_tdstMainInfo *p_stInfo, const char *szRestoringFormat,
                                      const char *szLine2, const char *szLine3, const char *szPausedFormat,
                                      const char *szRestoring)
{
    sprintf(p_stInfo->szWindowTitleRestoring, szRestoringFormat, MAIN_C_szApplicationName);
    strcpy(Erm_g_szMessageBoxLine2, szLine2);
    strcpy(Erm_g_szMessageBoxLine3, szLine3);
    sprintf(p_stInfo->szWindowTitlePaused, szPausedFormat, MAIN_C_szApplicationName);
    strcpy(GAM_g_szLocalizedText1, szRestoring);
}

/* 0x17bce0 — WinMain__FPQ27MacDoze11HINSTANCE__PQ27MacDoze11HINSTANCE__Pci : point d'entrée appelé par le portage.
 * Textes de la fenêtre selon la langue (fixée à « English » dans cette version : les autres branches sont mortes),
 * sémaphore de dessin, instance unique (hPrevInstance ou mutex existant : -1), option « -cc » (quitte : 0), puis
 * initialisations, fenêtre, boucle principale et libérations ; économiseur d'écran coupé et curseur caché pendant
 * le jeu. Rend 0, ou -1 en cas d'échec. */
ubiS32 WinMain(void *hInstance, void *hPrevInstance, char *szCmdLine, ubiS32 lCmdShow)
{
    EngMain_tdstMainInfo *p_stInfo = &EngMain_g_stMainInfo;
    char szCurrentDirectory[MAIN_C_ulCurrentDirectorySize];
    char szLanguage[MAIN_C_ulCurrentDirectorySize];
    R3_tdstResInfo stResolution;
    ubiS32 lScreenSaveActive;
    ubiS32 lOldValue;

    GetCurrentDirectoryA(MAIN_C_ulCurrentDirectorySize, szCurrentDirectory); /* résultat non utilisé */
    WinMain_g_lUnknown24b230 = 1;
    strcpy(szLanguage, "English");
    sprintf(p_stInfo->szMutexName, "%s", MAIN_C_szMutexName);
    sprintf(p_stInfo->szWindowTitle, "%s", MAIN_C_szApplicationName);
    /* textes dans le codage de la version PC (ISO 8859-1) */
    if (stricmp(szLanguage, "French") == 0)
        MAIN_fn_vSetLanguageTexts(p_stInfo, "%s - Restauration des donn\xe9" "es...",
                                  "ou appuyez sur Echap pour quitter Rayman 3.", "QUITTER", "%s - Pause",
                                  "Restauration des donn\xe9" "es...");
    else if (stricmp(szLanguage, "Spanish") == 0)
        MAIN_fn_vSetLanguageTexts(p_stInfo, "%s - Restablecer datos...", "Pulsa ESC para salir Rayman 3.", "SALIR",
                                  "%s - Rotura", "Restablecer datos...");
    else if (stricmp(szLanguage, "Italian") == 0)
        MAIN_fn_vSetLanguageTexts(p_stInfo, "%s - Ripristino dati...", "Premi ESC per uscire da Rayman 3.",
                                  "USCIRE", "%s - Pausa", "Ripristino dati...");
    else if (stricmp(szLanguage, "German") == 0)
        MAIN_fn_vSetLanguageTexts(p_stInfo, "%s - Daten-Reparatur...", "ESC dr\xfc" "cken, um Rayman 3 zu beendigen.",
                                  "BEENDIGEN", "%s - Pause", "Daten-Reparatur...");
    else
        MAIN_fn_vSetLanguageTexts(p_stInfo, "%s - Restoring data...", "or press ESC to quit Rayman 3.", "QUIT",
                                  "%s - Pause", "Restoring data ...");

    p_stInfo->hDrawSemaphore = CreateSemaphoreA(NULL, 1, 1, "DRAWSEM");
    if (hPrevInstance != NULL)
        return -1;
    CreateMutexA(NULL, 1, p_stInfo->szMutexName);
    if (GetLastError() == MAIN_C_ulErrorAlreadyExists)
        return -1;
    strcpy(p_stInfo->szCommandLine, szCmdLine);
    SetErrorMode(MAIN_C_ulSemFailCriticalErrors);
    if (strstr(szCmdLine, "-cc") != NULL)
        return 0;

    fn_v_EngMain_GlobalInitBeforeCreateFrame();
    if (fn_b_WinMain_CreateMainWindow(hInstance, lCmdShow, p_stInfo->lFocusParam) == 0)
        return -1;
    GAMITF_fn_vAskToClipCursorInWindow();
    GAMITF_fn_vClipCursorInWindowIfNeeded();
    fn_vCreateTransitionThread();
    fn_v_EngMain_MainInit();
    GLI_xInitGli();
    R3_CDisplayManager_GetCurrentResolution(&stResolution); /* résultat non utilisé */
    fn_v_EngMain_GlobalInitAfterCreateFrame();
    SystemParametersInfoA(MAIN_C_ulSpiGetScreenSaveActive, 0, &lScreenSaveActive, 0);
    SystemParametersInfoA(MAIN_C_ulSpiSetScreenSaveActive, 0, NULL, 0);
    R3_MacDoze_ShowCursor(0);
    lOldValue = 0;
    SystemParametersInfoA(MAIN_C_ulSpiScreenSaverRunning, 1, &lOldValue, 0);
    p_stInfo->bAppliReady = 1;

    fn_v_EngMain_MainLoop();

    GLI_DX8_DesInitSpriteEngine();
    MOR_fn_vRemoveAllMorphedObjects();
    fn_vLastDeinitMorphTaskList();
    VIG_fn_vFreeVignette();
    GLI_DRV_vUnLoadTextures();
    GLI_vCloseGli();
    lOldValue = 0;
    SystemParametersInfoA(MAIN_C_ulSpiScreenSaverRunning, 0, &lOldValue, 0);
    R3_MacDoze_ShowCursor(1);
    SystemParametersInfoA(MAIN_C_ulSpiSetScreenSaveActive, (ubiU32)lScreenSaveActive, NULL, 0);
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
ubiS32 WinMain_g_lUnknown24b230;   /* données+0x24b230 */
#endif /* R3_NATIVE */
