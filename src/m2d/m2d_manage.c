/*
 * m2d_manage.c — module M2D (menu 2D) : boucle principale du menu (fn_vManageMenu2D, appelée à chaque trame tant
 * que le menu est ouvert) : attente d'une touche à redéfinir, boîtes de confirmation et de message, saisie au
 * clavier dans la grille des caractères, retour, raccourcis vers les pages des bonus et de l'environnement,
 * déplacements (gauche, droite, haut, bas) et validation selon le type de la page courante.
 *
 * Découpage : une aide statique par bloc logique de l'original (l'ordre des accès et des appels est le sien).
 * Pages, sélection, sous-menus : src/ai_engine/menu2d.c ; affichage : m2d_display.c, m2d_pages.c ; scores :
 * m2d_score.c. Globales propres : src/m2d/globals.tsv.
 *
 * EN: m2d_manage.c — M2D module (2D menu): main loop of the menu (fn_vManageMenu2D, called every frame as long
 * as the menu is open): waiting for a key to redefine, confirmation and message boxes, keyboard entry
 * in the character grid, back, shortcuts to the bonus and environment pages,
 * movements (left, right, up, down) and validation according to the type of the current page.
 *
 * Breakdown: one static helper per logical block of the original (the order of accesses and calls is its
 * own).
 * Pages, selection, submenus: src/ai_engine/menu2d.c; display: m2d_display.c, m2d_pages.c; scores:
 * m2d_score.c. Own globals: src/m2d/globals.tsv.
 */
#include "../ai_engine/ai_engine.h"
#include "../ai_interp/msl_locale.h"
#include "../ipt/ipt.h"
#include "../ino/ino.h"
#include "../platform/r3_port.h"

/* ---- Entrées du menu (indices dans GAM_g_a_hDebugInputEntries ; rôles d'après le code) ----
 * EN: ---- Menu inputs (indices into GAM_g_a_hDebugInputEntries; roles from the code) ---- */
#define M2D_C_lEntryBack 42
#define M2D_C_lEntryValidate 43
#define M2D_C_lEntryUp 44
#define M2D_C_lEntryDown 45
#define M2D_C_lEntryLeft 46
#define M2D_C_lEntryRight 47
#define M2D_C_lEntryBonusPage 50             /* raccourci vers la page des bonus (supposé)
                                              * EN: shortcut to the bonus page (assumed) */
#define M2D_C_lEntryInGamePage 51            /* raccourci vers la page du jeu (supposé)
                                              * EN: shortcut to the game page (assumed) */
#define M2D_C_lEntryCloseBox 52              /* ferme la boîte de confirmation ou de message (supposé)
                                              * EN: closes the confirmation or message box (assumed) */

/* ---- États de l'animation des pages (M2D_g_lPageAnimState) ----
 * EN: ---- States of the page animation (M2D_g_lPageAnimState) ---- */
#define M2D_C_lPageAnimNone 0
#define M2D_C_lPageAnimFixed 1               /* après un enregistrement (supposé) | EN: after a save (assumed) */
#define M2D_C_lPageAnimChange 2              /* passage à M2D_g_lNextPage | EN: switch to M2D_g_lNextPage */
#define M2D_C_lPageAnimBegin 3               /* ouverture du menu | EN: menu opening */
#define M2D_C_lPageAnimAreYouSure 7          /* boîte de confirmation (M2D_g_szAreYouSureText)
                                              * EN: confirmation box (M2D_g_szAreYouSureText) */
#define M2D_C_lPageAnimMessage 8             /* boîte de message (M2D_g_szMessageText)
                                              * EN: message box (M2D_g_szMessageText) */

/* ---- Sons du menu (fn_vPlaySoundInGameMenu2D) ---- | EN: ---- Menu sounds (fn_vPlaySoundInGameMenu2D) ---- */
#define M2D_C_ulSoundMove 2
#define M2D_C_ulSoundValidate 3
#define M2D_C_ulSoundPage 4
#define M2D_C_ulSoundBlocked 10

/* ---- Types de page (tdstMenuPage.lPageType ; d'après fn_vInitMenuPages et les traitements ci-dessous) ----
 * EN: ---- Page types (tdstMenuPage.lPageType; from fn_vInitMenuPages and the processing below) ---- */
#define M2D_C_lPageTypeNameInput 0           /* grille de saisie du nom (partie ou photo)
                                              * EN: name entry grid (game or photo) */
#define M2D_C_lPageTypeLoad 1                /* liste des sauvegardes | EN: list of saves */
#define M2D_C_lPageTypeEnvironment 2         /* page d'un environnement (revisite)
                                              * EN: page of an environment (revisit) */
#define M2D_C_lPageTypeInGame 3              /* menu en jeu (supposé) | EN: in-game menu (assumed) */
#define M2D_C_lPageTypeOptions 4
#define M2D_C_lPageTypeKeyRedef 5
#define M2D_C_lPageTypePadOptions 6          /* inversion des axes, vibrations | EN: axis inversion, vibrations */
#define M2D_C_lPageTypeControls 7
#define M2D_C_lPageTypeAudio 8
#define M2D_C_lPageTypeVideoMode 9           /* (supposé) */
#define M2D_C_lPageTypeVideoChoice 10        /* une seule valeur retenue parmi les lignes (supposé)
                                              * EN: a single value retained among the lines (assumed) */
#define M2D_C_lPageTypeExtras 11             /* jeux d'arcade, cinématiques, vidéos, …
                                              * EN: arcade games, cinematics, videos, … */
#define M2D_C_lPageTypeArcade 12
#define M2D_C_lPageTypeCinematics 13
#define M2D_C_lPageTypeVideos 14
#define M2D_C_lPageTypeStart 17              /* menu de démarrage | EN: startup menu */
#define M2D_C_lPageTypeBack18 18             /* validation = retour (supposé) | EN: validation = back (assumed) */
#define M2D_C_lPageTypeBack25 25

/* ---- Textes (indices dans M2D_g_a_lTextHandles) ---- | EN: ---- Texts (indices into M2D_g_a_lTextHandles) ---- */
#define M2D_C_lTextKeyboardChars 39          /* caractères de la grille de saisie, dans l'ordre de la grille
                                              * EN: characters of the entry grid, in grid order */
#define M2D_C_lTextConfirmArcade 74
#define M2D_C_lTextConfirmCinematic 75
#define M2D_C_lTextConfirmVideo 76
#define M2D_C_lTextConfirmLoad 77
#define M2D_C_lTextConfirmEnvironment 78
#define M2D_C_lTextConfirmRevisitEnd 79
#define M2D_C_lTextConfirmInGame2 80
#define M2D_C_lTextNameExists 106
#define M2D_C_lTextKeysReset 107
#define M2D_C_lTextSaved 108
#define M2D_C_lTextDiskFull 128
#define M2D_C_lTextConfirmQuit 129

/* ---- Grille de saisie ---- | EN: ---- Entry grid ---- */
#define M2D_C_cBackSpace 8
#define M2D_C_lBackSpaceColumn 10            /* touche d'effacement de la grille | EN: erase key of the grid */
#define M2D_C_lBackSpaceRow 3
#define M2D_C_lNameGridColumns 10
#define M2D_C_lNameGridRows 5
#define M2D_C_lNameInputLength 10
#define M2D_C_lCineGridSize 3                /* vignettes des cinématiques : 3 × 3 | EN: cinematic thumbnails: 3 × 3 */

/* ---- Divers ---- | EN: ---- Miscellaneous ---- */
#define M2D_C_ucChangeIPTMode 3              /* mode de IPT_fn_bChangeIPTValue pour la redéfinition (supposé)
                                              * EN: mode of IPT_fn_bChangeIPTValue for redefinition (assumed) */
#define M2D_C_lMenuContextStart 1            /* M2D_g_lMenuContext : menu de démarrage
                                              * EN: M2D_g_lMenuContext: startup menu */
#define M2D_C_lMenuContextPicture 2          /* photo (saisie du nom de la photo)
                                              * EN: photo (entry of the photo name) */
#define M2D_C_lMenuContextBonus 3
#define M2D_C_lNoFFBEffect (-1)
#define M2D_C_lVolumeMax 127
#define M2D_C_lGradMax 10
#define M2D_C_lVolumeRound 6                 /* arrondi du volume (0 à 127) vers une graduation (0 à 10)
                                              * EN: rounding of the volume (0 to 127) to a notch (0 to 10) */
#define M2D_C_lLastEnvironmentPage 8         /* pages 0 à 8 : environnements 1 à 9
                                              * EN: pages 0 to 8: environments 1 to 9 */
#define M2D_C_lPageAfterEnvironments 9
#define M2D_C_ulNbEnvironments 10
#define M2D_C_ulNbEnvScoreWords 20
#define M2D_C_ulPictureDiskSpace 800000u     /* octets libres exigés pour une photo (supposé)
                                              * EN: free bytes required for a photo (assumed) */
#define M2D_C_ulSaveGameDiskSpace 2000u      /* … pour une sauvegarde (supposé) | EN: … for a save (assumed) */
#define M2D_C_lPathLength 1024
#define M2D_C_ucEngineModeQuit 2             /* fn_vChangeEngineMode : quitter le jeu (supposé)
                                              * EN: fn_vChangeEngineMode: quit the game (assumed) */

#define M2D_M_ulScore(ulEnv) M2D_g_a_stEnvScore[2 * (ulEnv) + 1]
#define M2D_M_lGradToVolume(ucGrad) ((ubiS32)(ucGrad) * M2D_C_lVolumeMax / M2D_C_lGradMax)
#define M2D_M_ucVolumeToGrad(lVolume) ((ubiU8)(((lVolume) + M2D_C_lVolumeRound) * M2D_C_lGradMax / M2D_C_lVolumeMax))

/* Options du jeu (GAM_g_stOptions ; même vue que src/gam/gam_options.c et src/ai_engine/menu2d.c)
 * EN: Game options (GAM_g_stOptions; same view as src/gam/gam_options.c and src/ai_engine/menu2d.c) */
typedef struct M2D_tdstGameOptions {
    ubiU8 aUnknown00[0x10];
    ubiS32 lSoundVolume;                     /* +0x10 */
    ubiS32 lVoiceVolume;                     /* +0x14 */
    ubiS32 lMusicVolume;                     /* +0x18 */
} M2D_tdstGameOptions;
R3_CHECK_OFFSET(M2D_tdstGameOptions, lMusicVolume, 0x18);

/* ---- Globales ---- | EN: ---- Globals ---- */
extern IPT_tdstInput IPT_g_stInput;
extern IPT_tdstEntryElement *GAM_g_a_hDebugInputEntries[];
extern IPT_tdstEntryElement *M2D_g_hRedefKeyEntry;
extern IPT_tdstEntryElement *M2D_g_hRedefPadEntry;
extern M2D_tdstGameOptions GAM_g_stOptions;
extern ubiU32 M2D_g_bWaitForKeyToRedef;
extern ubiS32 M2D_g_lPageAnimState;
extern ubiS32 M2D_g_lCurrentPage;
extern ubiS32 M2D_g_lNextPage;
extern ubiU32 M2D_g_ulCurrentGrad;
extern ubiS32 M2D_g_lMenuContext;
extern ubiS32 M2D_g_lMenuContext2;
extern ubiS32 M2D_g_lMenuState;
extern ubiS32 M2D_g_bInGameMenuActive;
extern ubiS32 M2D_g_bPageFromRight;
extern ubiS32 M2D_g_lSubMenuDepth;
extern ubiS32 M2D_g_bLockedEntryGrayed;
extern ubiU32 M2D_g_bForbidExitFromMenu;
extern ubiS32 M2D_g_bLoadRequested;
extern ubiS32 M2D_g_bForbidInGamePage;
extern ubiS32 M2D_g_bForbidBonusPage;
extern ubiS32 M2D_g_bForbidPreviousEnvironment;
extern ubiS32 M2D_g_bForbidNextEnvironment;
extern ubiS32 M2D_g_lFFBEffect;
extern char *M2D_g_szAreYouSureText;
extern char *M2D_g_szMessageText;
extern ubiS32 M2D_g_a_lTextHandles[];
extern ubiU8 M2D_g_a_ucGrads[];
extern ubiU8 M2D_g_a3_ucSavedGrads[3];
extern ubiU32 M2D_g_ulSavedStereo;
extern ubiS32 M2D_g_lSavedVibrations;
extern ubiS32 M2D_g_lSavedPadInvertAxis0;
extern ubiS32 M2D_g_lSavedPadInvertAxis1;
extern ubiS32 SAV2_g_bVibrationsEnabled;
extern ubiS32 IPT_g_lPadInvertAxis0;
extern ubiS32 IPT_g_lPadInvertAxis1;
/* Pages */
extern ubiS32 M2D_g_lNbEnvPages;
extern ubiS32 M2D_g_lPageMain;
extern ubiS32 M2D_g_lPageStart;
extern ubiS32 M2D_g_lPageInGame;
extern ubiS32 M2D_g_lPageBonus;
extern ubiS32 M2D_g_lPageLoad;
extern ubiS32 M2D_g_lPageEndOfGame;
extern ubiS32 M2D_g_lPageCinematics;
extern ubiS32 M2D_g_lPageArcade;
extern ubiS32 M2D_g_lPageVideos;
extern ubiS32 M2D_g_lPageControls;
extern ubiS32 M2D_g_lPageKeyRedef;
extern ubiS32 M2D_g_lPageLockedEntry;
extern ubiS32 M2D_g_lPageAudioOptions;
extern ubiS32 M2D_g_lPageNoSaveCheck;
extern ubiS32 M2D_g_lPageSpecial1;
extern ubiS32 M2D_g_lPageSpecial2;
extern ubiS32 M2D_g_lPageSpecial3;
/* Grille de saisie | EN: Entry grid */
extern ubiS32 M2D_g_lKeyboardRow;
extern ubiS32 M2D_g_lKeyboardColumn;
extern ubiS32 M2D_g_lKeyboardNbColumns;
extern ubiS32 M2D_g_lKeyboardNbRows;
extern ubiS32 M2D_g_lNameCursor;
extern char M2D_g_szNameInput[];
extern char M2D_g_szPlayerGameName[];
extern char M2D_g_szCurrentDirectory[M2D_C_lPathLength];
/* Bonus */
extern ubiU8 M2D_g_ucNbCineOpen;
extern ubiU8 M2D_g_ucNbBonusOpen;
extern char *M2D_g_szEndVideo[];             /* (vidéos des cinématiques débloquées, une par vignette)
                                              * EN: (videos of the unlocked cinematics, one per thumbnail) */
extern char *M2D_g_a_szArcadeLevels[];
extern char *M2D_g_a_szBonusVideos[];
extern char M2D_g_szBonusLevel[];
extern char *M2D_g_a_szMenuLevels[];
/* Scores */
extern ubiU32 M2D_g_a_stEnvScore[M2D_C_ulNbEnvScoreWords];
extern ubiU32 M2D_g_ulTotalScore;
extern ubiU32 M2D_g_ulInitTotalScore;
extern ubiU32 M2D_g_ulRevisitScore;
extern ubiU32 M2D_g_ulInitRevisitScore;
extern ubiU32 M2D_g_ulStoredTotalScore;
extern ubiU32 M2D_g_ulCurrentEnvScore;
extern ubiU32 M2D_g_ulRevisitEnvironmentNumber;
extern ubiU32 M2D_g_ulRevisitOriginEnvironment;
extern ubiU32 M2D_g_ulEndOfGame;
extern ubiS32 M2D_g_bInRevisitMode;
extern ubiS32 M2D_g_lCurrentEnvNumber;
extern ubiS32 M2D_g_lLastEnvNumber;
extern ubiS32 M2D_g_lMaxEnvNumber;
extern ubiU32 M2D_g_a4_ulEndCodeInfo[4];
extern char GAM_g_szPlayerGameName[];
extern char GAM_g_szSaveLevelName[];

/* ---- Fonctions d'autres modules ---- | EN: ---- Functions from other modules ---- */
char *FON_fn_szGetTextPointerForHandle(ubiS32 lHandle);
void fn_vSpecificManageMenu2D(void);
void ChangeWaitForPressAKeyToRedef(void);
void DesinitGameMenu2D(void);
void ReturnFromSubMenu(void);
void fn_vGotoSubMenu(int iPage);
void fn_vReinitGrayedEntries(int iPage);
void fn_vChangeCurrentValue(signed char cValue);
void fn_vChangeCurrentSelectedChar(void);
void fn_vPreviousSelection(void);
void fn_vNextSelection(void);
void fn_vPreviousSelectionNoWrap(void);
void fn_vNextSelectionNoWrap(void);
void fn_vPreviousSnapShot(void);
void fn_vNextSnapShot(void);
void fn_vInitLoadPage(void);
void fn_vSetStereoGameMenu2D(ubiU32 ulStereo);
void fn_vSaveWithTheGoodScore(void);
void fn_vR3StoreInitScore(void);
void fn_vLoadEngineClock(void);
void fn_vChangeEngineMode(ubiU8 ucMode);
void SaveMacVideoOptions(ubiU8 bSave);
ubiU32 fn_uiGetSomeBytes(ubiU32 *p_ulBuffer, ubiU32 ulSize, ubiU32 ulOffset);
ubiS32 fn_lLoadSnappedPictureFileNames(void);
char *fn_szGetSaveGameDataPath(void);
ubiU8 FIL_fn_bIsFileExist(char *szFileName);
ubiU8 GLI_IsThisPictureExist(char *szName);
void GLI_vSavePicture(char *szName);
ACP_tdxBool SAV2_fn_bEnoughDiskSpaceForSaveGame(char *p_szPath, ubiU32 ulSize);
ubiU8 SAV2_fn_bReadAllFromDisk(char *szName);
void VID_fn_vNextVideoToPlay(char *szName, ubiU8 ucParam1, ubiU8 ucParam2);
void VID_fn_vPlayVideoAfterLevel(void);
void GAM_fn_vAskToChangeLevel(char *szLevel, ubiU8 ucParam);
void GAM_fn_vSetVolumeSound(ubiS32 lVolume);
void GAM_fn_vSetVolumeVoice(ubiS32 lVolume);
void GAM_fn_vSetVolumeMusic(ubiS32 lVolume);
void GAM_fn_vSetVolumeAmbiance(ubiS32 lVolume);
void GAM_fn_vSetVolumeMenu(ubiS32 lVolume);
ubiU8 IPT_fn_bChangeIPTValue(IPT_tdstEntryElement *hEntry, ubiU8 ucMode);
char IPT_fn_cGetValidAsciiKey(char *szValidKeys);
void IPT_fn_vStopFFBEffect(ubiU32 ulTime, ubiU8 ucPad, ubiS8 cEffect);
void IPT_fn_vResumeAllConstantFFBEffectForAllDevices(ubiU32 ulTime);
void IPT_fn_vPauseAllConstantFFBEffectForAllDevices(ubiU32 ulTime);

#define M_stCurrentPage() (M2D_g_a_stPages[M2D_g_lCurrentPage])

/* Entrée du menu tout juste validée | EN: Menu input just validated */
static ACP_tdxBool M2D_fn_bJustValidated(ubiS32 lEntry)
{
    return (ubiU8)IPT_fn_bIsJustValidated(GAM_g_a_hDebugInputEntries[lEntry]) == 1;
}

/* Ferme le menu : horloge du moteur rendue, vibrations reprises selon l'option (comme fn_vCloseMenu2D de
 * src/ai_engine/menu2d.c, développé en ligne dans l'original)
 * EN: Closes the menu: engine clock given back, vibrations restored according to the option (like
 * fn_vCloseMenu2D of src/ai_engine/menu2d.c, expanded inline in the original) */
static void M2D_fn_vCloseMenu(void)
{
    ubiS32 bVibrations;

    DesinitGameMenu2D();
    if (GAM_g_stEngineStructure.bEngineFrozen != 0)
        fn_vLoadEngineClock();
    bVibrations = SAV2_g_bVibrationsEnabled;
    GAM_g_stEngineStructure.bEngineFrozen = 0;
    M2D_g_bInGameMenuActive = 0;
    if (bVibrations != 0)
        IPT_fn_vResumeAllConstantFFBEffectForAllDevices(GAM_g_stEngineStructure.ulCurrentTimerCount);
    else
        IPT_fn_vPauseAllConstantFFBEffectForAllDevices(GAM_g_stEngineStructure.ulCurrentTimerCount);
}

/* Ferme le menu puis change de niveau | EN: Closes the menu then changes level */
static void M2D_fn_vCloseMenuAndChangeLevel(char *szLevel)
{
    M2D_fn_vCloseMenu();
    GAM_fn_vAskToChangeLevel(szLevel, 0);
}

/* Lance une vidéo puis le niveau des bonus | EN: Plays a video then the bonus level */
static void M2D_fn_vPlayBonusVideo(char *szVideo)
{
    VID_fn_vNextVideoToPlay(szVideo, 1, 0);
    VID_fn_vPlayVideoAfterLevel();
    M2D_fn_vCloseMenuAndChangeLevel(M2D_g_szBonusLevel);
}

/* Ouvre la boîte de confirmation ; l'état est écrit avant la lecture du texte
 * EN: Opens the confirmation box; the state is written before the text is read */
static void M2D_fn_vAskAreYouSure(ubiS32 lText)
{
    M2D_g_lPageAnimState = M2D_C_lPageAnimAreYouSure;
    M2D_g_szAreYouSureText = FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[lText]);
    SetAreYouSureValue(0);
}

/* Même boîte, texte lu avant l'écriture de l'état | EN: Same box, text read before the state is written */
static void M2D_fn_vAskAreYouSureWithText(char *szText)
{
    M2D_g_szAreYouSureText = szText;
    M2D_g_lPageAnimState = M2D_C_lPageAnimAreYouSure;
    SetAreYouSureValue(0);
}

/* Ouvre la boîte de message | EN: Opens the message box */
static void M2D_fn_vShowMessage(ubiS32 lText)
{
    M2D_g_lPageAnimState = M2D_C_lPageAnimMessage;
    M2D_g_szMessageText = FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[lText]);
}

/* Total des environnements 1 à 9 rangé dans l'entrée 0 et dans M2D_g_ulTotalScore (développé en ligne,
 * comme dans m2d_score.c)
 * EN: Total of environments 1 to 9 stored in entry 0 and in M2D_g_ulTotalScore (expanded inline,
 * as in m2d_score.c) */
static void M2D_fn_vComputeTotalScore(void)
{
    ubiU32 ulEnv;

    M2D_M_ulScore(0) = 0;
    for (ulEnv = 1; ulEnv < M2D_C_ulNbEnvironments; ulEnv++)
        M2D_M_ulScore(0) += M2D_M_ulScore(ulEnv);
    M2D_g_ulTotalScore = M2D_M_ulScore(0);
}

/* Arrête l'effet de vibration du menu | EN: Stops the menu's vibration effect */
static void M2D_fn_vStopMenuFFBEffect(void)
{
    if (M2D_g_lFFBEffect != M2D_C_lNoFFBEffect) {
        IPT_fn_vStopFFBEffect(GAM_g_stEngineStructure.ulCurrentTimerCount, 0, (ubiS8)M2D_g_lFFBEffect);
        M2D_g_lFFBEffect = M2D_C_lNoFFBEffect;
    }
}

/* ======================================================================================================
 * Confirmation (« oui » dans la boîte de confirmation), selon le type de la page courante
 * ======================================================================================================
 * EN: ======================================================================================================
 * Confirmation ("yes" in the confirmation box), according to the type of the current page
 * ====================================================================================================== */

/* Page d'un environnement : retour de la revisite (M2D_g_lMenuState non nul) ou revisite de l'environnement de la
 * page (scores mis de côté, niveau d'origine retenu à la première revisite)
 * EN: Page of an environment: return from the revisit (M2D_g_lMenuState non-zero) or revisit of the page's
 * environment (scores set aside, origin level retained on the first revisit) */
static void M2D_fn_vConfirmEnvironment(void)
{
    ubiU32 ulEnv;
    ubiU32 ulScore;
    ubiS32 bInRevisit;
    char *szLevel;

    if (M2D_g_lMenuState != 0) {
        M2D_g_bInRevisitMode = 0;
        fn_vR3StoreInitScore();
        ulEnv = M2D_g_ulRevisitOriginEnvironment;
        M2D_g_ulRevisitEnvironmentNumber = 0;
        M2D_g_lLastEnvNumber = (ubiS32)ulEnv;
        ulScore = M2D_M_ulScore(ulEnv);     /* sans contrôle de l'indice (l'environnement d'origine, enregistré)
                                             * EN: without index check (the origin environment, saved) */
        M2D_g_ulInitRevisitScore = ulScore;
        M2D_g_ulRevisitScore = ulScore;
        M2D_g_ulCurrentEnvScore = ulScore;
        M2D_fn_vCloseMenuAndChangeLevel(GAM_g_szPlayerGameName);
        return;
    }
    if (M2D_g_bInRevisitMode != 0) {
        ulScore = M2D_g_ulInitRevisitScore;
        M2D_g_ulRevisitScore = ulScore;
        M2D_g_ulTotalScore = M2D_g_ulInitTotalScore;
    }
    /* score de l'environnement courant ramené à celui de son entrée
     * EN: score of the current environment brought back to that of its entry */
    ulEnv = (ubiU32)M2D_g_lCurrentEnvNumber;
    ulScore = M2D_g_ulCurrentEnvScore;
    M2D_fn_vComputeTotalScore();
    if (ulEnv < M2D_C_ulNbEnvironments)
        M2D_M_ulScore(ulEnv) = ulScore;
    bInRevisit = M2D_g_bInRevisitMode;
    M2D_g_lCurrentEnvNumber = M2D_g_lLastEnvNumber;
    M2D_fn_vComputeTotalScore();
    M2D_fn_vComputeTotalScore();
    if (bInRevisit == 0) {
        strcpy(GAM_g_szPlayerGameName, GAM_g_szSaveLevelName);
        M2D_g_bInRevisitMode = 1;
        M2D_g_ulRevisitOriginEnvironment = (ubiU32)M2D_g_lCurrentEnvNumber;
    }
    ulEnv = (ubiU32)(M2D_g_lCurrentPage + 1);
    M2D_g_ulInitRevisitScore = 0;
    M2D_g_ulRevisitScore = 0;
    M2D_g_ulRevisitEnvironmentNumber = ulEnv;
    M2D_fn_vComputeTotalScore();
    M2D_g_ulCurrentEnvScore = ulEnv < M2D_C_ulNbEnvironments ? M2D_M_ulScore(ulEnv) : 0;
    szLevel = M2D_g_a_szMenuLevels[M2D_g_lCurrentPage + 1];
    M2D_fn_vCloseMenuAndChangeLevel(szLevel);
}

/* Menu en jeu, ligne 2 : nouvelle partie (scores et revisite remis à zéro, premier niveau du menu)
 * EN: In-game menu, line 2: new game (scores and revisit reset, first level of the menu) */
static void M2D_fn_vConfirmNewGame(void)
{
    char *szLevel = M2D_g_a_szMenuLevels[0];
    ubiU32 i;

    for (i = 0; i < M2D_C_ulNbEnvScoreWords; i++)
        ((volatile ubiU32 *)M2D_g_a_stEnvScore)[i] = 0;   /* volatile : pas d'appel à memset
                                                           * EN: volatile: no call to memset */
    M2D_g_ulInitRevisitScore = 0;
    M2D_g_ulRevisitScore = 0;
    M2D_g_bInRevisitMode = 0;
    M2D_g_ulStoredTotalScore = 0;
    M2D_g_ulCurrentEnvScore = 0;
    M2D_g_ulInitTotalScore = 0;
    M2D_g_ulInitRevisitScore = 0;
    M2D_g_ulRevisitScore = 0;
    M2D_g_ulEndOfGame = 0;
    M2D_g_lLastEnvNumber = 1;
    M2D_g_lMaxEnvNumber = 1;
    M2D_fn_vCloseMenuAndChangeLevel(szLevel);
}

static void M2D_fn_vConfirm(void)
{
    tdstMenuPage *p_stPage = &M_stCurrentPage();
    ubiS32 lContext;

    switch ((ubiU32)p_stPage->lPageType) {
    case M2D_C_lPageTypeNameInput:
        /* nom déjà pris : on écrase (photo ou sauvegarde) | EN: name already taken: overwrite (photo or save) */
        lContext = M2D_g_lMenuContext;
        M2D_g_lMenuContext2 = 1;
        if (lContext == M2D_C_lMenuContextPicture) {
            GLI_vSavePicture(M2D_g_szNameInput);
            M2D_g_lPageAnimState = M2D_C_lPageAnimFixed;
        } else {
            fn_vSaveWithTheGoodScore();
        }
        break;
    case M2D_C_lPageTypeLoad:
        SAV2_fn_bReadAllFromDisk(GAM_g_a_stSnapShotNames[M2D_g_ulCurrentGrad + p_stPage->ulFirstEntry].szShortName);
        M2D_g_bLoadRequested = 1;
        break;
    case M2D_C_lPageTypeEnvironment:
        M2D_fn_vConfirmEnvironment();
        break;
    case M2D_C_lPageTypeInGame:
        if (M2D_g_ulCurrentGrad == 2)
            M2D_fn_vConfirmNewGame();
        else
            fn_vChangeEngineMode(M2D_C_ucEngineModeQuit);
        break;
    case M2D_C_lPageTypeArcade:
        M2D_fn_vCloseMenuAndChangeLevel(M2D_g_a_szArcadeLevels[M2D_g_ulCurrentGrad + p_stPage->ulFirstEntry]);
        break;
    case M2D_C_lPageTypeCinematics:
        M2D_fn_vPlayBonusVideo(
            M2D_g_szEndVideo[M2D_g_lKeyboardColumn + M2D_g_lKeyboardNbColumns * M2D_g_lKeyboardRow]);
        break;
    case M2D_C_lPageTypeVideos:
        M2D_fn_vPlayBonusVideo(M2D_g_a_szBonusVideos[M2D_g_ulCurrentGrad + p_stPage->ulFirstEntry]);
        break;
    case M2D_C_lPageTypeStart:
        fn_vChangeEngineMode(M2D_C_ucEngineModeQuit);
        break;
    default:
        break;
    }
}

/* Boîte de confirmation ouverte : fermeture, choix du oui ou du non, validation
 * EN: Confirmation box open: closing, choice of yes or no, validation */
static void M2D_fn_vManageAreYouSure(void)
{
    if (M2D_fn_bJustValidated(M2D_C_lEntryCloseBox)) {
        M2D_g_lPageAnimState = M2D_C_lPageAnimNone;
        return;
    }
    if (M2D_fn_bJustValidated(M2D_C_lEntryLeft) || M2D_fn_bJustValidated(M2D_C_lEntryRight)) {
        fn_vPlaySoundInGameMenu2D(M2D_C_ulSoundMove);
        fn_vChangeAreYouSureValue();
        return;
    }
    if (!M2D_fn_bJustValidated(M2D_C_lEntryValidate))
        return;
    M2D_g_lPageAnimState = M2D_C_lPageAnimNone;
    if (fn_GetAreYouSureValue() == 0) {
        fn_vPlaySoundInGameMenu2D(M2D_C_ulSoundValidate);
        return;
    }
    fn_vPlaySoundInGameMenu2D(M2D_C_ulSoundValidate);
    M2D_fn_vConfirm();
}

/* Caractère tapé au clavier : la grille de saisie se place sur lui (effacement : sur la touche d'effacement)
 * EN: Character typed on the keyboard: the entry grid moves to it (erase: to the erase key) */
static void M2D_fn_vSelectTypedChar(ubiS16 swAscii, ubiS8 cKey)
{
    char *szChars = FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[M2D_C_lTextKeyboardChars]);
    ubiU32 ulIndex = 0;
    char *p_cChar;

    if ((ubiS8)swAscii == M2D_C_cBackSpace) {
        M2D_g_lKeyboardColumn = M2D_C_lBackSpaceColumn;
        M2D_g_lKeyboardRow = M2D_C_lBackSpaceRow;
        fn_vChangeCurrentSelectedChar();
        return;
    }
    cKey = (ubiS8)MSL_M_iToUpper(MSL_g_p_stCurrentLocale->p_stCtypeComponent, cKey);
    for (p_cChar = szChars; *p_cChar != 0 && cKey != (ubiS8)*p_cChar; p_cChar++)
        ulIndex++;
    if (ulIndex < strlen(szChars)) {
        ubiS32 lRow = (ubiS32)ulIndex / M2D_g_lKeyboardNbColumns;

        M2D_g_lKeyboardRow = lRow;
        M2D_g_lKeyboardColumn = (ubiS32)ulIndex - lRow * M2D_g_lKeyboardNbColumns;
        fn_vChangeCurrentSelectedChar();
    }
}

/* ======================================================================================================
 * Retour, raccourcis, déplacements
 * ======================================================================================================
 * EN: ======================================================================================================
 * Back, shortcuts, movements
 * ====================================================================================================== */

/* Retour : les options de la manette et du son reprennent leurs valeurs d'avant la page ; page de départ : ferme
 * le menu si c'est permis ; sinon page précédente
 * EN: Back: the gamepad and sound options take back their values from before the page; start page: closes
 * the menu if allowed; otherwise previous page */
static void M2D_fn_vBack(void)
{
    if (M2D_g_lCurrentPage == M2D_g_lPageLockedEntry) {
        ubiS32 bVibrations = M2D_g_lSavedVibrations;

        SAV2_g_bVibrationsEnabled = bVibrations;
        IPT_g_lPadInvertAxis0 = M2D_g_lSavedPadInvertAxis0;
        IPT_g_lPadInvertAxis1 = M2D_g_lSavedPadInvertAxis1;
        M2D_fn_vStopMenuFFBEffect();
        if (bVibrations != 0)
            IPT_fn_vResumeAllConstantFFBEffectForAllDevices(GAM_g_stEngineStructure.ulCurrentTimerCount);
        else
            IPT_fn_vPauseAllConstantFFBEffectForAllDevices(GAM_g_stEngineStructure.ulCurrentTimerCount);
    }
    if (M2D_g_lCurrentPage == M2D_g_lPageAudioOptions) {
        M2D_g_a_ucGrads[0] = M2D_g_a3_ucSavedGrads[0];
        M2D_g_a_ucGrads[1] = M2D_g_a3_ucSavedGrads[1];
        M2D_g_a_ucGrads[2] = M2D_g_a3_ucSavedGrads[2];
        fn_vSetStereoGameMenu2D(M2D_g_ulSavedStereo);
        GAM_fn_vSetVolumeMusic(M2D_M_lGradToVolume(M2D_g_a_ucGrads[0]));
        GAM_fn_vSetVolumeSound(M2D_M_lGradToVolume(M2D_g_a_ucGrads[1]));
        GAM_fn_vSetVolumeMenu(M2D_M_lGradToVolume(M2D_g_a_ucGrads[1]));
        GAM_fn_vSetVolumeAmbiance(M2D_M_lGradToVolume(M2D_g_a_ucGrads[1]));
        GAM_fn_vSetVolumeVoice(M2D_M_lGradToVolume(M2D_g_a_ucGrads[2]));
    }
    if (M2D_g_lCurrentPage != M2D_g_lPageStart) {
        ReturnFromSubMenu();
        return;
    }
    if (M2D_g_lMenuContext == M2D_C_lMenuContextStart || M2D_g_bForbidExitFromMenu != 0)
        return;
    M2D_fn_vCloseMenu();
}

/* Raccourci vers une page (bonus ou jeu) : animation de changement de page, sous-menus oubliés
 * EN: Shortcut to a page (bonus or game): page change animation, submenus forgotten */
static void M2D_fn_vJumpToPage(ubiS32 lPage)
{
    if (M2D_g_lCurrentPage == lPage) {
        fn_vPlaySoundInGameMenu2D(M2D_C_ulSoundBlocked);
        return;
    }
    fn_vPlaySoundInGameMenu2D(M2D_C_ulSoundPage);
    M2D_g_lPageAnimState = M2D_C_lPageAnimChange;
    M2D_g_bPageFromRight = 1;
    M2D_g_lNextPage = lPage;
    M2D_g_lSubMenuDepth = -1;
    M2D_g_bForbidNextEnvironment = 0;
    M2D_g_bForbidPreviousEnvironment = 0;
    M2D_g_bForbidBonusPage = 0;
    M2D_g_bForbidInGamePage = 0;
    M2D_g_bLockedEntryGrayed = 1;
    fn_vReinitGrayedEntries(lPage);
}

/* Page des options vidéo (supposé), ligne 0 : mode suivant ou précédent (valeurs 0, 2 et 4)
 * EN: Video options page (assumed), line 0: next or previous mode (values 0, 2 and 4) */
static void M2D_fn_vChangeVideoMode(ubiS32 lPage, ACP_tdxBool bNext)
{
    signed char *p_cValue = &M2D_g_a_stPages[lPage].a_cValues[0];
    signed char cValue = *p_cValue;

    if (bNext) {
        if (cValue == 0)
            cValue = 2;
        else if (cValue == 2)
            cValue = 4;
    } else {
        if (cValue == 4)
            cValue = 2;
        else if (cValue == 2)
            cValue = 0;
    }
    *p_cValue = cValue;
}

/* Gauche | EN: Left */
static void M2D_fn_vLeft(void)
{
    ubiS32 lPage = M2D_g_lCurrentPage;
    ubiS32 lNext;
    ubiS32 lMax;

    if (lPage == M2D_g_lPageEndOfGame || lPage == M2D_g_lPageCinematics) {
        fn_vPlaySoundInGameMenu2D(M2D_C_ulSoundMove);
        if (M2D_g_lKeyboardColumn > 0)
            M2D_g_lKeyboardColumn = M2D_g_lKeyboardColumn - 1;
        else
            M2D_g_lKeyboardColumn = M2D_g_lKeyboardNbColumns - 1;
        fn_vReinitSpriteScale();
    } else if (lPage == M2D_g_lPageAudioOptions) {
        if (M2D_g_ulCurrentGrad == 3)
            fn_vChangeCurrentValue(1);
        else
            fn_vDecreaseGrad();
    } else if (lPage == M2D_g_lPageSpecial1) {
        if (M2D_g_ulCurrentGrad == 0)
            M2D_fn_vChangeVideoMode(lPage, 0);
        else if (M2D_g_ulCurrentGrad == 1)
            fn_vChangeCurrentValue(16);
        SaveMacVideoOptions(0);
    } else if (lPage == M2D_g_lPageLockedEntry) {
        fn_vChangeCurrentValue(1);
    } else if (lPage == M2D_g_lPageSpecial2) {
        fn_vPreviousSnapShot();
    } else if (M2D_g_bForbidPreviousEnvironment == 0) {
        /* environnement précédent (de la première page à la dernière)
         * EN: previous environment (from the first page to the last) */
        fn_vPlaySoundInGameMenu2D(M2D_C_ulSoundPage);
        lPage = M2D_g_lCurrentPage;
        M2D_g_lPageAnimState = M2D_C_lPageAnimChange;
        M2D_g_bPageFromRight = 1;
        lNext = lPage != 0 ? lPage - 1 : M2D_g_lNbEnvPages - 1;
        M2D_g_lNextPage = lNext;
        lMax = M2D_g_lMaxEnvNumber - 1;
        if (lNext > lMax && lNext <= M2D_C_lLastEnvironmentPage) {
            /* environnement pas encore atteint : dernier atteint (menu des bonus : page du jeu)
             * EN: environment not yet reached: last one reached (bonus menu: game page) */
            if (M2D_g_lMenuContext == M2D_C_lMenuContextBonus)
                M2D_g_lNextPage = M2D_g_lPageInGame;
            else
                M2D_g_lNextPage = lMax;
        }
        fn_vReinitGrayedEntries(M2D_g_lNextPage);
    }
}

/* Droite | EN: Right */
static void M2D_fn_vRight(void)
{
    ubiS32 lPage = M2D_g_lCurrentPage;
    ubiS32 lNext;

    if (lPage == M2D_g_lPageEndOfGame || lPage == M2D_g_lPageCinematics) {
        fn_vPlaySoundInGameMenu2D(M2D_C_ulSoundMove);
        if (M2D_g_lKeyboardColumn < M2D_g_lKeyboardNbColumns - 1)
            M2D_g_lKeyboardColumn = M2D_g_lKeyboardColumn + 1;
        else
            M2D_g_lKeyboardColumn = 0;
        fn_vReinitSpriteScale();
    } else if (lPage == M2D_g_lPageAudioOptions) {
        if (M2D_g_ulCurrentGrad == 3)
            fn_vChangeCurrentValue(0);
        else
            fn_vIncreaseGrad();
    } else if (lPage == M2D_g_lPageSpecial1) {
        if (M2D_g_ulCurrentGrad == 0)
            M2D_fn_vChangeVideoMode(lPage, 1);
        else if (M2D_g_ulCurrentGrad == 1)
            fn_vChangeCurrentValue(32);
        SaveMacVideoOptions(0);
    } else if (lPage == M2D_g_lPageLockedEntry) {
        fn_vChangeCurrentValue(0);
    } else if (lPage == M2D_g_lPageSpecial2) {
        fn_vNextSnapShot();
    } else if (M2D_g_bForbidNextEnvironment == 0) {
        /* environnement suivant (de la dernière page à la première, ou à la page des bonus)
         * EN: next environment (from the last page to the first, or to the bonus page) */
        fn_vPlaySoundInGameMenu2D(M2D_C_ulSoundPage);
        lPage = M2D_g_lCurrentPage;
        M2D_g_lPageAnimState = M2D_C_lPageAnimChange;
        M2D_g_bPageFromRight = 0;
        if (lPage == M2D_g_lNbEnvPages - 1)
            M2D_g_lNextPage = M2D_g_lMenuContext == M2D_C_lMenuContextBonus ? M2D_g_lPageBonus : 0;
        else
            M2D_g_lNextPage = lPage + 1;
        lNext = M2D_g_lNextPage;
        if (lNext > M2D_g_lMaxEnvNumber - 1 && lNext <= M2D_C_lLastEnvironmentPage)
            M2D_g_lNextPage = M2D_C_lPageAfterEnvironments;   /* environnement pas encore atteint : sauté
                                                               * EN: environment not yet reached: skipped */
        fn_vReinitGrayedEntries(M2D_g_lNextPage);
    }
}

/* Haut | EN: Up */
static void M2D_fn_vUp(void)
{
    ubiS32 lPage = M2D_g_lCurrentPage;

    if (lPage == M2D_g_lPageLoad || lPage == M2D_g_lPageArcade || lPage == M2D_g_lPageVideos) {
        fn_vPreviousSelectionNoWrap();
        return;
    }
    fn_vPreviousSelection();
    lPage = M2D_g_lCurrentPage;
    if (lPage == M2D_g_lPageEndOfGame || lPage == M2D_g_lPageCinematics) {
        fn_vPlaySoundInGameMenu2D(M2D_C_ulSoundMove);
        if (M2D_g_lKeyboardRow > 0)
            M2D_g_lKeyboardRow = M2D_g_lKeyboardRow - 1;
        else
            M2D_g_lKeyboardRow = M2D_g_lKeyboardNbRows - 1;
    }
}

/* Bas | EN: Down */
static void M2D_fn_vDown(void)
{
    ubiS32 lPage = M2D_g_lCurrentPage;

    if (lPage == M2D_g_lPageLoad || lPage == M2D_g_lPageArcade || lPage == M2D_g_lPageVideos) {
        fn_vNextSelectionNoWrap();
        return;
    }
    fn_vNextSelection();
    lPage = M2D_g_lCurrentPage;
    if (lPage == M2D_g_lPageEndOfGame || lPage == M2D_g_lPageCinematics) {
        fn_vPlaySoundInGameMenu2D(M2D_C_ulSoundMove);
        if (M2D_g_lKeyboardRow < M2D_g_lKeyboardNbRows - 1)
            M2D_g_lKeyboardRow = M2D_g_lKeyboardRow + 1;
        else
            M2D_g_lKeyboardRow = 0;
    }
}

/* ======================================================================================================
 * Validation, selon le type de la page courante
 * ======================================================================================================
 * EN: ======================================================================================================
 * Validation, according to the type of the current page
 * ====================================================================================================== */

/* Grille de saisie : caractère choisi, ou nom terminé (dernière ligne de la grille) : sauvegarde de la partie sous ce
 * nom, ou photo enregistrée sous ce nom ; nom déjà pris : confirmation
 * EN: Entry grid: character chosen, or name finished (last line of the grid): save of the game under this
 * name, or photo saved under this name; name already taken: confirmation */
static void M2D_fn_vValidateNameInput(void)
{
    char szPath[M2D_C_lPathLength];
    char *szText;
    ubiS32 lContext;

    if (M2D_g_lKeyboardRow < M2D_g_lKeyboardNbRows - 1) {
        fn_vPlaySoundInGameMenu2D(M2D_C_ulSoundValidate);
        fn_vChangeCurrentSelectedChar();
        return;
    }
    lContext = M2D_g_lMenuContext;
    if (lContext == 0 || lContext == M2D_C_lMenuContextStart) {
        strcpy(M2D_g_szPlayerGameName, M2D_g_szNameInput);
        if (strlen(M2D_g_szPlayerGameName) == 0) {
            fn_vPlaySoundInGameMenu2D(M2D_C_ulSoundBlocked);
            return;
        }
        fn_vPlaySoundInGameMenu2D(M2D_C_ulSoundValidate);
        if (M2D_g_lMenuContext == M2D_C_lMenuContextStart) {
            /* nouvelle partie : elle commencera au niveau qui suit la saisie du nom
             * EN: new game: it will start at the level that follows the name entry */
            fn_uiGetSomeBytes(M2D_g_a4_ulEndCodeInfo, 4, 0);
            strcpy(GAM_g_stEngineStructure.szLevelName, M2D_g_a_szMenuLevels[1]);
            strcpy(GAM_g_szSaveLevelName, M2D_g_a_szMenuLevels[1]);
            M2D_g_lMenuContext2 = 1;
        }
        sprintf(szPath, "%s\\%s.sav", fn_szGetSaveGameDataPath(), M2D_g_szPlayerGameName);
        szText = FIL_fn_bIsFileExist(szPath) != 0
                     ? FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[M2D_C_lTextNameExists])
                     : NULL;
        if (szText != NULL) {
            M2D_fn_vAskAreYouSureWithText(szText);
            M2D_g_lMenuContext2 = 0;
            return;
        }
        fn_vSaveWithTheGoodScore();
    } else if (lContext == M2D_C_lMenuContextPicture) {
        if (strlen(M2D_g_szNameInput) == 0) {
            fn_vPlaySoundInGameMenu2D(M2D_C_ulSoundBlocked);
            return;
        }
        fn_vPlaySoundInGameMenu2D(M2D_C_ulSoundValidate);
        getcwd(M2D_g_szCurrentDirectory, M2D_C_lPathLength);
        if (SAV2_fn_bEnoughDiskSpaceForSaveGame(M2D_g_szCurrentDirectory, M2D_C_ulPictureDiskSpace) == 0) {
            M2D_fn_vShowMessage(M2D_C_lTextDiskFull);
            return;
        }
        szText = GLI_IsThisPictureExist(M2D_g_szNameInput) != 0
                     ? FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[M2D_C_lTextNameExists])
                     : NULL;
        if (szText != NULL) {
            M2D_fn_vAskAreYouSureWithText(szText);
            return;
        }
        GLI_vSavePicture(M2D_g_szNameInput);
        M2D_g_lPageAnimState = M2D_C_lPageAnimFixed;
    }
}

/* Liste des sauvegardes : chargement (menu de démarrage) ou confirmation (la partie en cours sera perdue)
 * EN: List of saves: loading (startup menu) or confirmation (the current game will be lost) */
static void M2D_fn_vValidateLoad(tdstMenuPage *p_stPage)
{
    if (M2D_g_lMenuContext == M2D_C_lMenuContextStart) {
        SAV2_fn_bReadAllFromDisk(GAM_g_a_stSnapShotNames[M2D_g_ulCurrentGrad + p_stPage->ulFirstEntry].szShortName);
        M2D_g_bLoadRequested = 1;
    } else {
        M2D_fn_vAskAreYouSure(M2D_C_lTextConfirmLoad);
    }
    fn_vPlaySoundInGameMenu2D(M2D_C_ulSoundValidate);
}

/* Page d'un environnement : confirmation de la revisite (dernier environnement atteint : seulement après la fin du
 * jeu, ou pour sortir de la revisite)
 * EN: Page of an environment: confirmation of the revisit (last environment reached: only after the end of the
 * game, or to leave the revisit) */
static void M2D_fn_vValidateEnvironment(ubiS32 lPage)
{
    ubiS32 lMax = M2D_g_lMaxEnvNumber;
    char *szText;

    M2D_g_lMenuState = 0;
    if (lPage != lMax - 1) {
        szText = FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[M2D_C_lTextConfirmEnvironment]);
    } else if (M2D_g_ulEndOfGame != 0) {
        szText = FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[M2D_C_lTextConfirmEnvironment]);
    } else if (M2D_g_bInRevisitMode != 0) {
        M2D_g_lMenuState = 1;
        szText = FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[M2D_C_lTextConfirmRevisitEnd]);
    } else {
        return;
    }
    M2D_fn_vAskAreYouSureWithText(szText);
}

/* Menu en jeu | EN: In-game menu */
static void M2D_fn_vValidateInGame(void)
{
    switch ((ubiS32)M2D_g_ulCurrentGrad) {
    case 0:
        fn_vGotoSubMenu(M2D_g_lPageMain);
        break;
    case 1:
        fn_vInitLoadPage();
        fn_vGotoSubMenu(M2D_g_lPageLoad);
        break;
    case 2:
        M2D_fn_vAskAreYouSure(M2D_C_lTextConfirmInGame2);
        break;
    case 3:
        M2D_fn_vAskAreYouSure(M2D_C_lTextConfirmQuit);
        break;
    }
}

/* Options : commandes, son (graduations prises des volumes courants et mises de côté), enregistrement, vidéo
 * EN: Options: controls, sound (notches taken from the current volumes and set aside), save, video */
static void M2D_fn_vValidateOptions(void)
{
    switch ((ubiS32)M2D_g_ulCurrentGrad) {
    case 0:
        fn_vGotoSubMenu(M2D_g_lPageControls);
        break;
    case 1: {
        ubiS32 lPage = M2D_g_lPageAudioOptions;
        ubiU8 ucMusic = M2D_M_ucVolumeToGrad(GAM_g_stOptions.lMusicVolume);
        ubiU8 ucSound = M2D_M_ucVolumeToGrad(GAM_g_stOptions.lSoundVolume);
        ubiU8 ucVoice = M2D_M_ucVolumeToGrad(GAM_g_stOptions.lVoiceVolume);

        M2D_g_a_ucGrads[1] = ucSound;
        M2D_g_a_ucGrads[0] = ucMusic;
        M2D_g_a3_ucSavedGrads[0] = ucMusic;
        M2D_g_a_ucGrads[2] = ucVoice;
        M2D_g_a3_ucSavedGrads[1] = ucSound;
        M2D_g_a3_ucSavedGrads[2] = ucVoice;
        fn_vGotoSubMenu(lPage);
        break;
    }
    case 2:
        fn_vSaveWithTheGoodScore();
        M2D_fn_vShowMessage(M2D_C_lTextSaved);
        break;
    case 3:
        fn_vGotoSubMenu(M2D_g_lPageSpecial1);
        break;
    }
}

/* Commandes : redéfinition des touches, options de la manette (valeurs courantes mises de côté pour le retour),
 * touches par défaut
 * EN: Controls: key redefinition, gamepad options (current values set aside for going back),
 * default keys */
static void M2D_fn_vValidateControls(void)
{
    switch ((ubiS32)M2D_g_ulCurrentGrad) {
    case 0:
        fn_vGotoSubMenu(M2D_g_lPageKeyRedef);
        break;
    case 1: {
        ubiS32 bVibrations = SAV2_g_bVibrationsEnabled;
        ubiS32 lPage = M2D_g_lPageLockedEntry;
        ubiS32 lAxis0 = IPT_g_lPadInvertAxis0;
        ubiS32 lAxis1 = IPT_g_lPadInvertAxis1;
        tdstMenuPage *p_stPage = &M2D_g_a_stPages[lPage];

        p_stPage->a_cValues[0] = (signed char)lAxis0;
        M2D_g_lSavedPadInvertAxis0 = lAxis0;
        p_stPage->a_cValues[1] = (signed char)lAxis1;
        M2D_g_lSavedPadInvertAxis1 = lAxis1;
        p_stPage->a_cValues[2] = (signed char)bVibrations;
        M2D_g_lSavedVibrations = bVibrations;
        fn_vGotoSubMenu(lPage);
        break;
    }
    case 2:
        fn_vResetAllKeyRedef();
        M2D_fn_vShowMessage(M2D_C_lTextKeysReset);
        break;
    }
}

/* Choix exclusif : toutes les autres lignes de la page M2D_g_lPageNoSaveCheck passent à -1 (supposé : aucune
 * valeur), puis enregistrement des options vidéo et retour
 * EN: Exclusive choice: all the other lines of page M2D_g_lPageNoSaveCheck go to -1 (assumed: no
 * value), then video options saved and back */
static void M2D_fn_vValidateVideoChoice(void)
{
    ubiU32 ulGrad = M2D_g_ulCurrentGrad;
    tdstMenuPage *p_stPage = &M2D_g_a_stPages[M2D_g_lPageNoSaveCheck];
    ubiU32 i;

    for (i = 0; i < p_stPage->ulNbEntries; i++) {
        if (i != ulGrad + p_stPage->ulFirstEntry)
            p_stPage->a_cValues[i] = -1;
    }
    SaveMacVideoOptions(1);
    ReturnFromSubMenu();
}

/* Bonus : jeux d'arcade, cinématiques (grille de 3 × 3), vidéos, page Special3
 * EN: Bonus: arcade games, cinematics (3 × 3 grid), videos, Special3 page */
static void M2D_fn_vValidateExtras(void)
{
    switch ((ubiS32)M2D_g_ulCurrentGrad) {
    case 0:
        fn_vGotoSubMenu(M2D_g_lPageArcade);
        M2D_g_a_stPages[M2D_g_lPageArcade].ulFirstEntry = 0;
        break;
    case 1:
        fn_vGotoSubMenu(M2D_g_lPageCinematics);
        M2D_g_lKeyboardColumn = 0;
        M2D_g_lKeyboardRow = 0;
        M2D_g_lKeyboardNbColumns = M2D_C_lCineGridSize;
        M2D_g_lKeyboardNbRows = M2D_C_lCineGridSize;
        break;
    case 2:
        fn_vGotoSubMenu(M2D_g_lPageVideos);
        M2D_g_a_stPages[M2D_g_lPageVideos].ulFirstEntry = 0;
        break;
    case 3:
        fn_vGotoSubMenu(M2D_g_lPageSpecial3);
        break;
    }
}

/* Jeu d'arcade débloqué : lancé (sortie du menu interdite : on vient du menu des bonus) ou confirmation
 * EN: Unlocked arcade game: launched (leaving the menu forbidden: we come from the bonus menu) or confirmation */
static void M2D_fn_vValidateArcade(tdstMenuPage *p_stPage)
{
    ubiU32 ulIndex = M2D_g_ulCurrentGrad + p_stPage->ulFirstEntry;

    if (ulIndex >= M2D_g_ucNbBonusOpen)
        return;
    if (M2D_g_bForbidExitFromMenu == 0) {
        M2D_fn_vAskAreYouSure(M2D_C_lTextConfirmArcade);
        return;
    }
    M2D_fn_vCloseMenuAndChangeLevel(M2D_g_a_szArcadeLevels[ulIndex]);
}

/* Cinématique débloquée | EN: Unlocked cinematic */
static void M2D_fn_vValidateCinematic(void)
{
    ubiS32 lIndex = M2D_g_lKeyboardColumn + M2D_g_lKeyboardNbColumns * M2D_g_lKeyboardRow;

    if (lIndex >= M2D_g_ucNbCineOpen)
        return;
    if (M2D_g_bForbidExitFromMenu == 0) {
        M2D_fn_vAskAreYouSure(M2D_C_lTextConfirmCinematic);
        return;
    }
    M2D_fn_vPlayBonusVideo(M2D_g_szEndVideo[lIndex]);
}

/* Vidéo débloquée (le nombre comparé est celui des bonus)
 * EN: Unlocked video (the number compared is that of the bonuses) */
static void M2D_fn_vValidateVideo(tdstMenuPage *p_stPage)
{
    ubiU32 ulIndex = M2D_g_ulCurrentGrad + p_stPage->ulFirstEntry;

    if (ulIndex >= M2D_g_ucNbBonusOpen)
        return;
    if (M2D_g_bForbidExitFromMenu == 0) {
        M2D_fn_vAskAreYouSure(M2D_C_lTextConfirmVideo);
        return;
    }
    M2D_fn_vPlayBonusVideo(M2D_g_a_szBonusVideos[ulIndex]);
}

/* Menu de démarrage : nouvelle partie (grille de saisie du nom remise à zéro), chargement, options, album,
 * quitter
 * EN: Startup menu: new game (name entry grid reset), loading, options, album,
 * quit */
static void M2D_fn_vValidateStart(void)
{
    ubiS32 i;

    switch ((ubiS32)M2D_g_ulCurrentGrad) {
    case 0:
        getcwd(M2D_g_szCurrentDirectory, M2D_C_lPathLength);
        if (SAV2_fn_bEnoughDiskSpaceForSaveGame(M2D_g_szCurrentDirectory, M2D_C_ulSaveGameDiskSpace) == 0) {
            M2D_fn_vShowMessage(M2D_C_lTextDiskFull);
            return;
        }
        for (i = 0; i < M2D_C_lNameInputLength; i++)
            M2D_g_szNameInput[i] = 0;
        M2D_g_lNameCursor = 0;
        M2D_g_lKeyboardNbRows = M2D_C_lNameGridRows;
        M2D_g_lKeyboardColumn = 0;
        M2D_g_lKeyboardRow = 0;
        M2D_g_lKeyboardNbColumns = M2D_C_lNameGridColumns;
        fn_vGotoSubMenu(M2D_g_lPageEndOfGame);
        break;
    case 1:
        fn_vInitLoadPage();
        fn_vGotoSubMenu(M2D_g_lPageLoad);
        break;
    case 2:
        fn_vGotoSubMenu(M2D_g_lPageMain);
        break;
    case 3:
        fn_lLoadSnappedPictureFileNames();
        fn_vGotoSubMenu(M2D_g_lPageSpecial2);
        break;
    case 4:
        M2D_fn_vAskAreYouSure(M2D_C_lTextConfirmQuit);
        break;
    }
}

static void M2D_fn_vValidate(void)
{
    ubiS32 lPage = M2D_g_lCurrentPage;
    tdstMenuPage *p_stPage = &M2D_g_a_stPages[lPage];

    switch ((ubiU32)p_stPage->lPageType) {
    case M2D_C_lPageTypeNameInput:
        M2D_fn_vValidateNameInput();
        break;
    case M2D_C_lPageTypeLoad:
        M2D_fn_vValidateLoad(p_stPage);
        break;
    case M2D_C_lPageTypeEnvironment:
        M2D_fn_vValidateEnvironment(lPage);
        break;
    case M2D_C_lPageTypeInGame:
        M2D_fn_vValidateInGame();
        break;
    case M2D_C_lPageTypeOptions:
        M2D_fn_vValidateOptions();
        break;
    case M2D_C_lPageTypeKeyRedef:
        ChangeWaitForPressAKeyToRedef();
        break;
    case M2D_C_lPageTypePadOptions:
    case M2D_C_lPageTypeAudio:
    case M2D_C_lPageTypeBack18:
    case M2D_C_lPageTypeBack25:
        ReturnFromSubMenu();
        break;
    case M2D_C_lPageTypeControls:
        M2D_fn_vValidateControls();
        break;
    case M2D_C_lPageTypeVideoMode:
        if (M2D_g_ulCurrentGrad == 2)
            fn_vGotoSubMenu(M2D_g_lPageNoSaveCheck);
        break;
    case M2D_C_lPageTypeVideoChoice:
        M2D_fn_vValidateVideoChoice();
        break;
    case M2D_C_lPageTypeExtras:
        M2D_fn_vValidateExtras();
        break;
    case M2D_C_lPageTypeArcade:
        M2D_fn_vValidateArcade(p_stPage);
        break;
    case M2D_C_lPageTypeCinematics:
        M2D_fn_vValidateCinematic();
        break;
    case M2D_C_lPageTypeVideos:
        M2D_fn_vValidateVideo(p_stPage);
        break;
    case M2D_C_lPageTypeStart:
        M2D_fn_vValidateStart();
        break;
    default:
        break;
    }
}

/* Touches du menu hors des boîtes : retour, raccourcis, déplacements, validation
 * EN: Menu keys outside the boxes: back, shortcuts, movements, validation */
static void M2D_fn_vManageKeys(void)
{
    if (M2D_fn_bJustValidated(M2D_C_lEntryBack)) {
        M2D_fn_vBack();
    } else if (M2D_fn_bJustValidated(M2D_C_lEntryBonusPage)) {
        if (M2D_g_bForbidBonusPage == 0)
            M2D_fn_vJumpToPage(M2D_g_lPageBonus);
    } else if (M2D_fn_bJustValidated(M2D_C_lEntryInGamePage)) {
        if (M2D_g_bForbidInGamePage == 0)
            M2D_fn_vJumpToPage(M2D_g_lPageInGame);
    } else if (M2D_fn_bJustValidated(M2D_C_lEntryLeft)) {
        M2D_fn_vLeft();
    } else if (M2D_fn_bJustValidated(M2D_C_lEntryRight)) {
        M2D_fn_vRight();
    } else if (M2D_fn_bJustValidated(M2D_C_lEntryUp)) {
        M2D_fn_vUp();
    } else if (M2D_fn_bJustValidated(M2D_C_lEntryDown)) {
        M2D_fn_vDown();
    } else if (M2D_fn_bJustValidated(M2D_C_lEntryValidate)) {
        M2D_fn_vValidate();
    } else {
        IPT_fn_bIsJustValidated(GAM_g_a_hDebugInputEntries[M2D_C_lEntryCloseBox]);   /* résultat non utilisé
                                                                                      * EN: result not used */
    }
}

/* 0x1bdec0 — boucle du menu 2D (une trame) | EN: 2D menu loop (one frame) */
void fn_vManageMenu2D(void)
{
    ubiS32 lAnimState;
    ubiS16 swAscii;
    ubiS8 cKey = 0;
    ACP_tdxBool bKey;

    if (M2D_g_bWaitForKeyToRedef != 0) {
        /* redéfinition : la touche ou le bouton suivant devient celui de la commande
         * EN: redefinition: the next key or button becomes that of the command */
        if (IPT_fn_bChangeIPTValue(M2D_g_hRedefKeyEntry, M2D_C_ucChangeIPTMode) != 0 ||
            IPT_fn_bChangeIPTValue(M2D_g_hRedefPadEntry, M2D_C_ucChangeIPTMode) != 0)
            ChangeWaitForPressAKeyToRedef();
        return;
    }
    fn_vSpecificManageMenu2D();               /* l'original sort si elle rend 0 : elle rend toujours 1
                                               * EN: the original exits if it returns 0: it always returns 1 */
    lAnimState = M2D_g_lPageAnimState;
    if ((lAnimState == M2D_C_lPageAnimChange || lAnimState == M2D_C_lPageAnimBegin) &&
        !M2D_fn_bJustValidated(M2D_C_lEntryRight) && !M2D_fn_bJustValidated(M2D_C_lEntryLeft))
        return;
    if (M2D_g_lPageAnimState == M2D_C_lPageAnimMessage) {
        if (M2D_fn_bJustValidated(M2D_C_lEntryCloseBox))
            M2D_g_lPageAnimState = M2D_C_lPageAnimNone;
        else if (M2D_fn_bJustValidated(M2D_C_lEntryValidate))
            M2D_g_lPageAnimState = M2D_C_lPageAnimNone;
        return;
    }
    /* caractère tapé au clavier (ou effacement) | EN: character typed on the keyboard (or erase) */
    swAscii = INO_M_p_stKeyboardState(IPT_g_stInput.a_stSlot[IPT_C_lKeyboardSlot].hDevice)->swAscii;
    bKey = (ubiS8)swAscii == M2D_C_cBackSpace;
    if (!bKey) {
        cKey = (ubiS8)IPT_fn_cGetValidAsciiKey("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz1234567890");
        bKey = cKey != 0;
    }
    if (bKey) {
        M2D_fn_vSelectTypedChar(swAscii, cKey);
    } else if (M2D_g_lPageAnimState == M2D_C_lPageAnimAreYouSure) {
        M2D_fn_vManageAreYouSure();
        return;
    }
    M2D_fn_vManageKeys();
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
extern char r3n_R3_IMP__current_locale[] __asm__(R3_ASM_NAME("R3_IMP__current_locale"));
ubiU8 M2D_g_a3_ucSavedGrads[3];   /* données+0x257270 */
char *M2D_g_a_szArcadeLevels[8] = {(void *)"toudi_00" /* chaîne de la section de code, code+0x29d340 */, (void *)"ten_map" /* chaîne de la section de code, code+0x29d349 */, (void *)"crush" /* chaîne de la section de code, code+0x29d351 */, (void *)"raz_map" /* chaîne de la section de code, code+0x29d357 */, (void *)"sentinel" /* chaîne de la section de code, code+0x29d35f */, (void *)"snipe_00" /* chaîne de la section de code, code+0x29d368 */, (void *)"ballmap" /* chaîne de la section de code, code+0x29d371 */, (void *)"ship_map" /* chaîne de la section de code, code+0x29d379 */};   /* données+0x124d8 */
char *M2D_g_a_szBonusVideos[9] = {(void *)"Video12" /* chaîne de la section de code, code+0x29d2f8 */, (void *)"Video13" /* chaîne de la section de code, code+0x29d300 */, (void *)"Video14" /* chaîne de la section de code, code+0x29d308 */, (void *)"Video15" /* chaîne de la section de code, code+0x29d310 */, (void *)"Video16" /* chaîne de la section de code, code+0x29d318 */, (void *)"Video17" /* chaîne de la section de code, code+0x29d320 */, (void *)"Video18" /* chaîne de la section de code, code+0x29d328 */, (void *)"Video19" /* chaîne de la section de code, code+0x29d330 */, (void *)"Video20" /* chaîne de la section de code, code+0x29d338 */};   /* données+0x124b4 */
ubiS32 M2D_g_lNbEnvPages;   /* données+0x2572d0 */
ubiS32 M2D_g_lPageArcade;   /* données+0x258bf4 */
ubiS32 M2D_g_lPageControls;   /* données+0x258bd8 */
ubiS32 M2D_g_lPageKeyRedef;   /* données+0x258bdc */
ubiS32 M2D_g_lPageVideos;   /* données+0x258be8 */
ubiS32 M2D_g_lSavedPadInvertAxis0;   /* données+0x257048 */
ubiS32 M2D_g_lSavedPadInvertAxis1;   /* données+0x257044 */
ubiS32 M2D_g_lSavedVibrations;   /* données+0x257040 */
char *M2D_g_szAreYouSureText;   /* données+0x270880 */
char M2D_g_szBonusLevel[12] = {66, 111, 110, 117, 115, 84, 88, 84, 0, 0, 0, 0};   /* données+0x12504 */
char M2D_g_szCurrentDirectory[M2D_C_lPathLength];   /* données+0x2587d8 */
ubiU32 M2D_g_ulSavedStereo;   /* données+0x25726c */
ubiU32 M2D_g_ulStoredTotalScore;   /* données+0x25729c */
MSL_tdstLocale *MSL_g_p_stCurrentLocale = (void *)r3n_R3_IMP__current_locale;   /* données+0xa3c */
#endif /* R3_NATIVE */
