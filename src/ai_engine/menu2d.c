/*
 * menu2d.c — menu 2D de Rayman 3 : déplacement de la sélection dans une page (avec défilement), lignes grisées,
 * valeur de la ligne courante (inversion des axes, vibrations, stéréo), sortie du menu, validation des options.
 *
 * Une page affiche ulNbLines lignes de ses ulNbEntries lignes à partir de ulFirstEntry ; M2D_g_ulCurrentGrad est
 * l'indice de la ligne sélectionnée parmi les lignes affichées. Une ligne grisée est sautée (appel récursif).
 */
#include "ai_engine.h"
#include "../platform/r3_port.h"

/* Sons du menu (fn_vPlaySoundInGameMenu2D) */
#define C_ulMenuSoundMove 2                   /* déplacement de la sélection */
#define C_ulMenuSoundChange 3                 /* changement de valeur */
#define C_ulMenuSoundBlocked 10               /* déplacement impossible (supposé) */

/* Types de page (tdstMenuPage.lPageType) */
#define C_lMenuPageControls 6                 /* manette : inversion des axes, vibrations (supposé) */
#define C_lMenuPageAudio 8

/* Lignes de la page des commandes */
#define C_ulLineInvertAxis0 0
#define C_ulLineInvertAxis1 1
#define C_ulLineVibrations 2

/* Contextes du menu (M2D_g_lMenuContext, supposés) */
#define C_lMenuContextA 1
#define C_lMenuContextPicture 2               /* une image de fond est chargée */
#define C_lMenuContextB 3

#define C_lNoFFBEffect (-1)
#define C_lVolumeMax 127
#define C_lGradMax 10

extern ubiS32 M2D_g_lCurrentPage;
extern ubiU32 M2D_g_ulCurrentGrad;
extern ubiU8 M2D_g_a_ucGrads[];
extern ubiU32 M2D_g_ulEndOfGame;
extern ubiU32 M2D_g_bForbidExitFromMenu;
extern ubiS32 M2D_g_lMenuContext;
extern ubiS32 M2D_g_lPageMain;
extern ubiS32 M2D_g_lPageStart;
extern ubiS32 M2D_g_lPageNoSaveCheck;
extern ubiS32 M2D_g_lPageBonus;
extern ubiS32 M2D_g_lPageLockedEntry;
extern ubiS32 M2D_g_lPageAudioOptions;
extern ubiS32 M2D_g_bLockedEntryGrayed;
extern ubiS32 M2D_g_lMenuState;
extern ubiS32 M2D_g_lFFBEffect;
extern ubiS32 M2D_g_lAlbumValueA;
extern ubiS32 M2D_g_lAlbumValueB;
extern ubiS32 M2D_g_lAlbumValueC;
extern char M2D_g_szPlayerGameName[];
extern ubiS32 IPT_g_lPadInvertAxis0;
extern ubiS32 IPT_g_lPadInvertAxis1;
extern ubiS32 SAV2_g_bVibrationsEnabled;
extern ubiS32 GAM_g_lRandomPadX;
extern ubiS32 GAM_g_lRandomPadY;
extern ubiS32 GAM_g_lSoundLineSound;
extern ubiS32 GAM_g_lSoundLineMusic;
extern ubiS32 GAM_g_lSoundLineAmbiance;
extern ubiS32 GAM_g_lSoundLineMenu;

/* Options du jeu (GAM_g_stOptions ; même vue que src/gam/gam_options.c) */
typedef struct GAM_tdstOptions {
    ubiU8 aUnknown00[0x10];
    ubiS32 lSoundVolume;                      /* +0x10 */
    ubiS32 lVoiceVolume;                      /* +0x14 */
    ubiS32 lMusicVolume;                      /* +0x18 */
    ubiS32 lAmbianceVolume;                   /* +0x1c */
    ubiS32 lMenuVolume;                       /* +0x20 */
} GAM_tdstOptions;
extern GAM_tdstOptions GAM_g_stOptions;

void SND_fn_vSetStereoSound(ubiS32 bStereo);
void SND_fn_vSetVolumeLineSound(ubiS32 lLine, ubiS32 lVolume);
void VID_fn_vSetVideoSoundVolume(ubiU32 ulVolume);
void IPT_fn_vStopFFBEffect(ubiU32 ulTime, ubiU8 ucPad, ubiS8 cEffect);
void IPT_fn_vResumeAllConstantFFBEffectForAllDevices(ubiU32 ulTime);
void IPT_fn_vPauseAllConstantFFBEffectForAllDevices(ubiU32 ulTime);
char IPT_fn_cCreateAndLaunchConstantFFBEffect(ubiU32 ulTime, ubiU8 ucPad, MTH_tdxReal x1, MTH_tdxReal x2,
                                              MTH_tdxReal x3, MTH_tdxReal x4, MTH_tdxReal x5, MTH_tdxReal x6);
ubiU8 SAV2_fn_ucGetNumberOfExistingSave(void);
ACP_tdxBool SAV2_fn_bActualizeExistingSave(void);
void GLI_vReleasePicture(void);
void GAM_fn_vSetVolumeSound(ubiS32 lVolume);
void GAM_fn_vSetVolumeVoice(ubiS32 lVolume);
void GAM_fn_vSetVolumeMusic(ubiS32 lVolume);
void GAM_fn_vSetVolumeAmbiance(ubiS32 lVolume);
void GAM_fn_vSetVolumeMenu(ubiS32 lVolume);

void fn_vPreviousSelection(void);
void fn_vNextSelection(void);
void fn_vSetStereoGameMenu2D(ubiU32 ulStereo);

#define M_stCurrentPage() (M2D_g_a_stPages[M2D_g_lCurrentPage])

/* 0x1c0a40 — ligne précédente (en boucle : de la première ligne à la dernière, avec défilement) */
void fn_vPreviousSelection(void)
{
    tdstMenuPage *p_stPage;

    if (M2D_g_ulCurrentGrad == 0) {
        p_stPage = &M_stCurrentPage();
        if (p_stPage->ulNbLines == p_stPage->ulNbEntries) {
            M2D_g_ulCurrentGrad = p_stPage->ulNbLines - 1;
        } else if (p_stPage->ulFirstEntry != 0) {
            p_stPage->ulFirstEntry--;
        } else {
            p_stPage->ulFirstEntry = p_stPage->ulNbEntries - p_stPage->ulNbLines;
            M2D_g_ulCurrentGrad = p_stPage->ulNbLines - 1;
        }
    } else {
        M2D_g_ulCurrentGrad--;
    }
    if (M_stCurrentPage().ulNbLines != 0)
        fn_vPlaySoundInGameMenu2D(C_ulMenuSoundMove);
    if (M_stCurrentPage().a_cGrayed[M2D_g_ulCurrentGrad] != 0)
        fn_vPreviousSelection();
}

/* 0x1c0b70 — ligne suivante (en boucle) */
void fn_vNextSelection(void)
{
    tdstMenuPage *p_stPage = &M_stCurrentPage();
    ubiU32 ulNbLines = p_stPage->ulNbLines;

    if (M2D_g_ulCurrentGrad == ulNbLines - 1) {
        if (ulNbLines == p_stPage->ulNbEntries) {
            M2D_g_ulCurrentGrad = 0;
        } else if (p_stPage->ulFirstEntry == p_stPage->ulNbEntries - ulNbLines) {
            p_stPage->ulFirstEntry = 0;
            M2D_g_ulCurrentGrad = 0;
        } else {
            p_stPage->ulFirstEntry++;
        }
    } else {
        M2D_g_ulCurrentGrad++;
    }
    if (p_stPage->ulNbLines != 0)
        fn_vPlaySoundInGameMenu2D(C_ulMenuSoundMove);
    if (M_stCurrentPage().a_cGrayed[M2D_g_ulCurrentGrad] != 0)
        fn_vNextSelection();
}

/* 0x1c0c90 — ligne précédente sans boucler (son de blocage en haut de la page) */
void fn_vPreviousSelectionNoWrap(void)
{
    tdstMenuPage *p_stPage;
    ubiU32 ulSound = C_ulMenuSoundMove;

    if (M2D_g_ulCurrentGrad == 0) {
        p_stPage = &M_stCurrentPage();
        if (p_stPage->ulNbLines == p_stPage->ulNbEntries)
            ulSound = C_ulMenuSoundBlocked;
        else if (p_stPage->ulFirstEntry != 0)
            p_stPage->ulFirstEntry--;
        else
            ulSound = C_ulMenuSoundBlocked;
    } else {
        M2D_g_ulCurrentGrad--;
    }
    fn_vPlaySoundInGameMenu2D(ulSound);
    if (M_stCurrentPage().a_cGrayed[M2D_g_ulCurrentGrad] != 0)
        fn_vPreviousSelectionNoWrap();
}

/* 0x1c0fe0 — ligne suivante sans boucler */
void fn_vNextSelectionNoWrap(void)
{
    tdstMenuPage *p_stPage;
    ubiU32 ulSound = C_ulMenuSoundMove;
    ubiU32 ulNbLines = M_stCurrentPage().ulNbLines;

    if (M2D_g_ulCurrentGrad == ulNbLines - 1) {
        p_stPage = &M_stCurrentPage();
        if (ulNbLines == p_stPage->ulNbEntries)
            ulSound = C_ulMenuSoundBlocked;
        else if (p_stPage->ulFirstEntry == p_stPage->ulNbEntries - ulNbLines)
            ulSound = C_ulMenuSoundBlocked;
        else
            p_stPage->ulFirstEntry++;
    } else {
        M2D_g_ulCurrentGrad++;
    }
    fn_vPlaySoundInGameMenu2D(ulSound);
    if (M_stCurrentPage().a_cGrayed[M2D_g_ulCurrentGrad] != 0)
        fn_vNextSelectionNoWrap();
}

/* 0x1c12d0 — recalcule les lignes grisées de la page lPage et des pages qui dépendent de l'état du jeu
 * (sauvegardes existantes, fin du jeu…) */
void fn_vReinitGrayedEntries(int iPage)
{
    tdstMenuPage *p_stPage = &M2D_g_a_stPages[iPage];
    ubiS32 i;

    for (i = M2D_C_lNbEntriesMax - 1; i >= 0; i--)
        ((volatile signed char *)p_stPage->a_cGrayed)[i] = 0; /* volatile : pas d'appel à memset */
    if (M2D_g_lMenuContext == C_lMenuContextB || M2D_g_lMenuContext == C_lMenuContextA)
        M2D_g_a_stPages[M2D_g_lPageMain].a_cGrayed[2] = 1;
    SAV2_fn_bActualizeExistingSave();
    if (SAV2_fn_ucGetNumberOfExistingSave() == 0 && iPage != M2D_g_lPageNoSaveCheck) {
        M2D_g_a_stPages[M2D_g_lPageStart].a_cGrayed[1] = 1;
        if (M2D_g_ulCurrentGrad == 1)
            fn_vPreviousSelection();
    }
    if (M2D_g_ulEndOfGame == 0)
        M2D_g_a_stPages[M2D_g_lPageBonus].a_cGrayed[3] = 1;
    M2D_g_bLockedEntryGrayed = 1;
    M2D_g_a_stPages[M2D_g_lPageLockedEntry].a_cGrayed[2] = 1;
    M2D_g_a_stPages[M2D_g_lPageLockedEntry].a_cValues[2] = 0;
}

/* 0x1c0250 — change la valeur de la ligne courante et l'applique (inversion des axes, vibrations, stéréo) */
void fn_vChangeCurrentValue(signed char cValue)
{
    ubiS32 lPage = M2D_g_lCurrentPage;
    ubiU32 ulGrad = M2D_g_ulCurrentGrad;

    if (cValue != M2D_g_a_stPages[lPage].a_cValues[ulGrad]) {
        fn_vPlaySoundInGameMenu2D(C_ulMenuSoundChange);
        lPage = M2D_g_lCurrentPage;
        ulGrad = M2D_g_ulCurrentGrad;
        M2D_g_a_stPages[lPage].a_cValues[ulGrad] = cValue;
    }
    switch (M2D_g_a_stPages[lPage].lPageType) {
    case C_lMenuPageAudio:
        fn_vSetStereoGameMenu2D((ubiU32)(ubiS32)cValue);
        break;
    case C_lMenuPageControls:
        switch ((ubiS32)ulGrad) {
        case C_ulLineInvertAxis0:
            IPT_g_lPadInvertAxis0 = cValue;
            break;
        case C_ulLineInvertAxis1:
            IPT_g_lPadInvertAxis1 = cValue;
            break;
        case C_ulLineVibrations:
            if (SAV2_g_bVibrationsEnabled == cValue)
                break;
            SAV2_g_bVibrationsEnabled = cValue;
            if (cValue != 0) {
                if (M2D_g_lFFBEffect != C_lNoFFBEffect) {
                    IPT_fn_vStopFFBEffect(GAM_g_stEngineStructure.ulCurrentTimerCount, 0, (ubiS8)M2D_g_lFFBEffect);
                    M2D_g_lFFBEffect = C_lNoFFBEffect;
                }
                IPT_fn_vResumeAllConstantFFBEffectForAllDevices(GAM_g_stEngineStructure.ulCurrentTimerCount);
                M2D_g_lFFBEffect = (ubiS8)IPT_fn_cCreateAndLaunchConstantFFBEffect(
                    GAM_g_stEngineStructure.ulCurrentTimerCount, 0, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f);
            } else {
                IPT_fn_vPauseAllConstantFFBEffectForAllDevices(GAM_g_stEngineStructure.ulCurrentTimerCount);
            }
            break;
        }
        break;
    }
}

/* Volume (0 à 127) d'une graduation (0 à 10) */
#define M_lGradToVolume(ucGrad) ((ubiS32)(ucGrad) * C_lVolumeMax / C_lGradMax)

/* 0x1c2300 — sortie du menu : sons, image de fond, volumes (rétablis d'après les graduations hors de la page
 * des options audio), album, horloge du moteur, vibrations */
void DesinitGameMenu2D(void)
{
    ubiS32 lContext = M2D_g_lMenuContext;

    M2D_g_ulCurrentGrad = 0;
    M2D_g_lMenuState = 0;
    M2D_g_bForbidExitFromMenu = 0;
    fn_vDeinitSoundInGameMenu2D(lContext != C_lMenuContextPicture);
    if (M2D_g_lMenuContext == C_lMenuContextPicture)
        GLI_vReleasePicture();
    if (M2D_g_lCurrentPage != M2D_g_lPageAudioOptions) {
        GAM_fn_vSetVolumeMusic(M_lGradToVolume(M2D_g_a_ucGrads[0]));
        GAM_fn_vSetVolumeSound(M_lGradToVolume(M2D_g_a_ucGrads[1]));
        GAM_fn_vSetVolumeMenu(M_lGradToVolume(M2D_g_a_ucGrads[1]));
        GAM_fn_vSetVolumeAmbiance(M_lGradToVolume(M2D_g_a_ucGrads[1]));
        GAM_fn_vSetVolumeVoice(M_lGradToVolume(M2D_g_a_ucGrads[2]));
    }
    fn_vDesInitAlbumPage();
    {
        ubiU8 bFrozen = GAM_g_stEngineStructure.bEngineFrozen;

        M2D_g_lAlbumValueA = 0;
        M2D_g_lAlbumValueC = 0;
        M2D_g_lAlbumValueB = 0;
        if (bFrozen != 0)
            fn_vLoadEngineClock();
    }
    if (M2D_g_lFFBEffect != C_lNoFFBEffect) {
        IPT_fn_vStopFFBEffect(GAM_g_stEngineStructure.ulCurrentTimerCount, 0, (ubiS8)M2D_g_lFFBEffect);
        M2D_g_lFFBEffect = C_lNoFFBEffect;
    }
}

/* 0x1cd760 */
void fn_vSetStereoGameMenu2D(ubiU32 ulStereo)
{
    SND_fn_vSetStereoSound(ulStereo == 1);
}

/* 0x1c2e90 — le nom de la partie choisie devient le nom du joueur */
void fn_vUpdatePlayerGameName(void)
{
    strcpy(M2D_g_szPlayerGameName,
           GAM_g_a_stSnapShotNames[M2D_g_ulCurrentGrad + M_stCurrentPage().ulFirstEntry].szShortName);
}

/* Volume borné à 0..127 */
static ubiS32 fn_lClampVolume(ubiS32 lVolume)
{
    ubiS32 lMax = lVolume > C_lVolumeMax ? C_lVolumeMax : lVolume;

    if (lMax < 0)
        return 0;
    return lVolume > C_lVolumeMax ? C_lVolumeMax : lVolume;
}

/* 0x19e170 — applique toutes les options de volume (bornées) aux lignes de son et à la vidéo */
void fn_vValidateAllOption(void)
{
    GAM_g_stOptions.lSoundVolume = fn_lClampVolume(GAM_g_stOptions.lSoundVolume);
    SND_fn_vSetVolumeLineSound(GAM_g_lSoundLineSound, GAM_g_stOptions.lSoundVolume);
    VID_fn_vSetVideoSoundVolume(GAM_g_stOptions.lSoundVolume);
    GAM_g_stOptions.lMusicVolume = fn_lClampVolume(GAM_g_stOptions.lMusicVolume);
    SND_fn_vSetVolumeLineSound(GAM_g_lSoundLineMusic, GAM_g_stOptions.lMusicVolume);
    GAM_g_stOptions.lAmbianceVolume = fn_lClampVolume(GAM_g_stOptions.lAmbianceVolume);
    SND_fn_vSetVolumeLineSound(GAM_g_lSoundLineAmbiance, GAM_g_stOptions.lAmbianceVolume);
    GAM_g_stOptions.lMenuVolume = fn_lClampVolume(GAM_g_stOptions.lMenuVolume);
    SND_fn_vSetVolumeLineSound(GAM_g_lSoundLineMenu, GAM_g_stOptions.lMenuVolume);
}

/* 0x1af660 — inverse la position de la manette simulée */
void fnInvertPad(void)
{
    GAM_g_lRandomPadY = -GAM_g_lRandomPadY;
    GAM_g_lRandomPadX = -GAM_g_lRandomPadX;
}

/* ---- Saisie du nom du joueur (clavier à l'écran) ---- */

#define C_lTextKeyboardChars 39               /* M2D_g_a_lTextHandles : caractères du clavier (le dernier efface) */

extern ubiS32 M2D_g_a_lTextHandles[];
extern ubiS32 M2D_g_lNameCursor;
extern ubiS32 M2D_g_lKeyboardRow;
extern ubiS32 M2D_g_lKeyboardColumn;
extern char M2D_g_szNameInput[];
extern ubiS32 M2D_g_lKeyboardNbColumns;
extern ubiS32 M2D_g_lKeyboardNbRows;
extern ubiU8 M2D_g_ucNameMaxLength;

char *FON_fn_szGetTextPointerForHandle(ubiS32 hText);

/* 0x1c8530 — valide la touche sélectionnée du clavier : la dernière touche efface le dernier caractère, les
 * autres ajoutent leur caractère (le nom plein, la sélection passe sur la dernière ligne). La colonne est d'abord
 * ramenée sur la dernière touche si elle dépasse. */
void fn_vChangeCurrentSelectedChar(void)
{
    char *szChars = FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[C_lTextKeyboardChars]);
    ubiU32 ulRowStart = (ubiU32)(M2D_g_lKeyboardRow * M2D_g_lKeyboardNbColumns);
    ubiU32 ulIndex;

    if (!((ubiU32)M2D_g_lKeyboardColumn + ulRowStart < strlen(szChars))) {
        ulRowStart = (ubiU32)(M2D_g_lKeyboardRow * M2D_g_lKeyboardNbColumns);
        M2D_g_lKeyboardColumn = (ubiS32)(strlen(szChars) - ulRowStart - 1);
    }
    ulIndex = (ubiU32)M2D_g_lKeyboardColumn + ulRowStart;
    if (ulIndex == strlen(szChars) - 1) {
        /* effacement : le dernier caractère du nom plein reste sous le curseur */
        if (M2D_g_lNameCursor > 0 &&
            (M2D_g_lNameCursor != M2D_g_ucNameMaxLength - 1 || M2D_g_szNameInput[M2D_g_lNameCursor] == 0))
            M2D_g_lNameCursor--;
        M2D_g_szNameInput[M2D_g_lNameCursor] = 0;
        return;
    }
    M2D_g_szNameInput[M2D_g_lNameCursor] = szChars[ulIndex];
    if (M2D_g_lNameCursor < M2D_g_ucNameMaxLength - 1)
        M2D_g_lNameCursor++;
    else
        M2D_g_lKeyboardRow = M2D_g_lKeyboardNbRows - 1;
}

/* ---- Ouverture du menu ---- */

#define C_lMenuContextNone 0
#define C_lMenuContextStart 1
#define C_lMenuContextBonus 3
#define C_lPageAnimBegin 3
#define C_ulLineLoad 1                        /* ligne « charger » du menu de démarrage (supposé) */
#define C_ulLineInGame2 2
#define C_xPageTargetPosOnOpen 39.0f
#define C_lRandMax 32767

extern ubiS32 M2D_g_lPageInGame;
extern ubiS32 M2D_g_bStartFlag280;
extern ubiS32 M2D_g_bStartFlag284;
extern ubiS32 M2D_g_bStartFlag288;
extern ubiS32 M2D_g_bStartFlag28c;
extern ubiS32 M2D_g_lMenuContext2;
extern ubiS32 M2D_g_bInGameMenuActive;
extern ubiS32 M2D_g_lSubMenuDepth;
extern ubiS32 M2D_g_lRandomBackground;
extern ubiS32 M2D_g_lBonusType;
extern ubiS32 M2D_g_lPageAnimState;
extern ubiU32 M2D_g_bWaitForKeyToRedef;
extern ubiS32 M2D_g_lCurrentEnvNumber;
extern ubiS32 M2D_g_lMaxEnvNumber;
extern MTH_tdxReal M2D_g_xPageTargetPos;

void IPT_fn_vReadInput(ubiU32 ulTime);

/* Début commun des ouvertures du menu : horloge du moteur mise de côté, animation d'entrée, deux lectures des
 * entrées (pour vider les touches), sélection remise à zéro, fond tiré au hasard */
static void fn_vOpenMenuCommon(void)
{
    if (GAM_g_stEngineStructure.bEngineFrozen == 0) {
        fn_vSaveEngineClock();
        GAM_g_stEngineStructure.bEngineFrozen = 1;
    }
    M2D_g_bInGameMenuActive = 1;
    M2D_g_lPageAnimState = C_lPageAnimBegin;
    M2D_g_lSubMenuDepth = -1;
    GAM_g_stEngineStructure.ulCurrentTimerCount++;
    IPT_fn_vReadInput(GAM_g_stEngineStructure.ulCurrentTimerCount);
    GAM_g_stEngineStructure.ulCurrentTimerCount++;
    IPT_fn_vReadInput(GAM_g_stEngineStructure.ulCurrentTimerCount);
    M2D_g_ulCurrentGrad = 0;
    M2D_g_bWaitForKeyToRedef = 0;
}

static void fn_vSetStartFlags(ubiS32 lValue)
{
    M2D_g_bStartFlag28c = lValue;
    M2D_g_bStartFlag288 = lValue;
    M2D_g_bStartFlag284 = lValue;
    M2D_g_bStartFlag280 = lValue;
}

/* 0x1c24e0 — ouvre le menu en jeu, sur la page de l'environnement courant */
void ActivateInGameMenu2D(void)
{
    ubiS32 lRandom;

    fn_vSetStartFlags(0);
    M2D_g_lMenuContext = C_lMenuContextNone;
    M2D_g_a_stPages[M2D_g_lPageInGame].a_cGrayed[C_ulLineInGame2] = 0;
    fn_vOpenMenuCommon();
    lRandom = rand() * 5 / C_lRandMax;
    M2D_g_lRandomBackground = lRandom;
    M2D_g_lCurrentPage = M2D_g_lCurrentEnvNumber > 0 ? M2D_g_lCurrentEnvNumber - 1 : 0;
    fn_vInitSoundInGameMenu2D(1);
    M2D_g_xPageTargetPos = C_xPageTargetPosOnOpen;
}

/* 0x1c2660 — ouvre le menu de démarrage ; sans sauvegarde, la ligne « charger » est grisée */
void ActivateInGameMenu2DStart(void)
{
    fn_vSetStartFlags(1);
    M2D_g_lMenuContext2 = 0;
    M2D_g_lCurrentPage = M2D_g_lPageStart;
    M2D_g_a_stPages[M2D_g_lPageInGame].a_cGrayed[C_ulLineInGame2] = 0;
    fn_vOpenMenuCommon();
    M2D_g_lRandomBackground = rand() * 5 / C_lRandMax;
    fn_vInitSoundInGameMenu2D(1);
    M2D_g_lMenuContext = C_lMenuContextStart;
    M2D_g_xPageTargetPos = C_xPageTargetPosOnOpen;
    SAV2_fn_bActualizeExistingSave();
    if (SAV2_fn_ucGetNumberOfExistingSave() == 0) {
        M2D_g_a_stPages[M2D_g_lPageStart].a_cGrayed[C_ulLineLoad] = 1;
        if (M2D_g_ulCurrentGrad == C_ulLineLoad)
            fn_vPreviousSelection();
    }
}

/* 0x1c2bd0 — ouvre le menu des bonus (iBonusType nul : sortie interdite) */
void ActivateInGameMenu2DBonus(int iBonusType)
{
    fn_vSetStartFlags(0);
    M2D_g_lMenuContext2 = 0;
    M2D_g_lCurrentPage = M2D_g_lPageBonus;
    M2D_g_a_stPages[M2D_g_lPageInGame].a_cGrayed[C_ulLineInGame2] = 0;
    fn_vOpenMenuCommon();
    M2D_g_lRandomBackground = rand() * 5 / C_lRandMax;
    fn_vInitSoundInGameMenu2D(1);
    M2D_g_lMenuContext = C_lMenuContextBonus;
    M2D_g_xPageTargetPos = C_xPageTargetPosOnOpen;
    M2D_g_lCurrentEnvNumber = -1;
    M2D_g_lMaxEnvNumber = 1;
    M2D_g_lBonusType = iBonusType;
    M2D_g_bForbidExitFromMenu = iBonusType == 0;
}

/* ---- Retour d'un sous-menu ---- */

#define C_ulMenuSoundBack 4
#define C_lPageAnimBack 2                     /* animation de sortie vers la page précédente (supposé) */
#define C_lBonusTypeExitAllowed 1

extern ubiS32 M2D_g_a_lSubMenuStack[];
extern ubiS32 M2D_g_bSpecialPageOpen;
extern ubiS32 M2D_g_lPageSpecial1;
extern ubiS32 M2D_g_lPageSpecial2;
extern ubiS32 M2D_g_lPageSpecial3;
extern ubiS32 M2D_g_lPageCinematics;
extern ubiS32 M2D_g_lPageEndOfGame;
extern char *M2D_g_szEndVideo;
extern char *M2D_g_a_szMenuLevels[];
extern ubiS32 M2D_g_lNextPage;
extern ubiS32 M2D_g_bPageFromRight;
extern ubiU8 M2D_g_ucNbCineOpen;

void VID_fn_vNextVideoToPlay(char *szName, ubiU8 ucParam1, ubiU8 ucParam2);
void VID_fn_vPlayVideoAfterLevel(void);
void GAM_fn_vAskToChangeLevel(char *szLevel, ubiU8 ucParam);

/* Ferme le menu : horloge du moteur rendue, vibrations reprises selon l'option */
static void fn_vCloseMenu2D(void)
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

/* Volume réglé par une graduation (0 à 10) */
#define M_lGradToVolume(ucGrad) ((ubiS32)(ucGrad) * C_lVolumeMax / C_lGradMax)

/* 0x1c0400 — retour à la page d'où l'on était entré dans le sous-menu courant (animation de sortie) ; à la page de
 * départ, ferme le menu si la sortie est permise. Quitter les options audio rétablit les volumes ; quitter la page
 * de fin de jeu (contexte 1) lance la vidéo de fin et change de niveau. */
void ReturnFromSubMenu(void)
{
    ubiS32 lPage;
    ubiS32 lDepth;

    fn_vPlaySoundInGameMenu2D(C_ulMenuSoundBack);
    lPage = M2D_g_lCurrentPage;
    if (lPage == M2D_g_lPageLockedEntry || lPage == M2D_g_lPageAudioOptions || lPage == M2D_g_lPageSpecial1 ||
        lPage == M2D_g_lPageSpecial2 || lPage == M2D_g_lPageSpecial3 ||
        (lPage == M2D_g_lPageCinematics && M2D_g_ucNbCineOpen == 0))
        M2D_g_bSpecialPageOpen = 0;
    if (lPage == M2D_g_lPageAudioOptions) {
        GAM_fn_vSetVolumeMusic(M_lGradToVolume(M2D_g_a_ucGrads[0]));
        GAM_fn_vSetVolumeSound(M_lGradToVolume(M2D_g_a_ucGrads[1]));
        GAM_fn_vSetVolumeMenu(M_lGradToVolume(M2D_g_a_ucGrads[1]));
        GAM_fn_vSetVolumeAmbiance(M_lGradToVolume(M2D_g_a_ucGrads[1]));
        GAM_fn_vSetVolumeVoice(M_lGradToVolume(M2D_g_a_ucGrads[2]));
    }
    if (M2D_g_lMenuContext == C_lMenuContextStart && M2D_g_lCurrentPage == M2D_g_lPageEndOfGame &&
        (ubiU8)M2D_g_lMenuContext2 != 0) {
        char *szLevel;

        M2D_g_lMenuContext2 = 0;
        VID_fn_vNextVideoToPlay(M2D_g_szEndVideo, 1, 0);
        VID_fn_vPlayVideoAfterLevel();
        szLevel = M2D_g_a_szMenuLevels[1];
        fn_vCloseMenu2D();
        GAM_fn_vAskToChangeLevel(szLevel, 0);
    }
    lDepth = M2D_g_lSubMenuDepth;
    if (lDepth > -1) {
        ubiS32 lPrevPage = M2D_g_a_lSubMenuStack[lDepth];

        M2D_g_lSubMenuDepth = lDepth - 1;
        M2D_g_bPageFromRight = 1;
        M2D_g_lNextPage = lPrevPage;
        M2D_g_lPageAnimState = C_lPageAnimBack;
        if (lDepth - 1 == -1 && (M2D_g_lMenuContext == C_lMenuContextNone || M2D_g_lMenuContext == C_lMenuContextBonus))
            fn_vSetStartFlags(0);
        M2D_g_bLockedEntryGrayed = 1;
        fn_vReinitGrayedEntries(M2D_g_lNextPage);
    } else if (M2D_g_lMenuContext != C_lMenuContextStart && M2D_g_bForbidExitFromMenu == 0 &&
               (M2D_g_lMenuContext != C_lMenuContextBonus || M2D_g_lBonusType == C_lBonusTypeExitAllowed)) {
        fn_vCloseMenu2D();
    }
    if (M2D_g_lNextPage == M2D_g_lPageSpecial1)
        M2D_g_bSpecialPageOpen = 1;
}

/* ---- Traitements particuliers de la boucle du menu ---- */

#include "../sav2/sav2.h"

#define C_lPageAnimFixed1 1                   /* M2D_g_lPageAnimState (supposé : page affichée, sans animation) */
#define C_ulSavedScoreWords 20                /* scores des environnements dans l'en-tête de la sauvegarde ;
                                                 SAV2_tdstFixedData +0xc0 : nom du niveau (supposé) */

extern ubiS32 M2D_g_lPageLoad;
extern ubiS32 M2D_g_bLoadRequested;
extern ubiU32 M2D_g_a_stEnvScore[];          /* tdstR3EnvScore[10] (src/ai_engine/r3score.c), vu en mots */
extern SAV2_tdstList SAV2_g_stList;

void fn_vR3StoreInitScore(void);

/* 0x1c3ab0 — page de fin de jeu affichée : retour ; partie choisie sur la page de chargement : scores repris de
 * la sauvegarde, menu fermé et niveau de la sauvegarde chargé. (L'original rend toujours 1 dans r3.) */
void fn_vSpecificManageMenu2D(void)
{
    ubiS32 lPage = M2D_g_lCurrentPage;
    ubiU32 ulI;

    if (lPage == M2D_g_lPageEndOfGame && M2D_g_lPageAnimState == C_lPageAnimFixed1) {
        ReturnFromSubMenu();
        return;
    }
    if (lPage != M2D_g_lPageLoad || M2D_g_bLoadRequested == 0)
        return;
    for (ulI = 0; ulI < C_ulSavedScoreWords; ulI++)
        M2D_g_a_stEnvScore[ulI] = SAV2_g_stList.stFixed.a20_ulEnvScore[ulI];
    M2D_g_bLoadRequested = 0;
    fn_vR3StoreInitScore();
    fn_vCloseMenu2D();
    GAM_fn_vAskToChangeLevel((char *)SAV2_g_stList.stFixed.aUnknownC0, 0);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiS32 M2D_g_a_lSubMenuStack[5];   /* données+0x2587a8 */
ubiS32 M2D_g_a_lTextHandles[133];   /* données+0x257060 */
ubiU32 M2D_g_a_stEnvScore[20];   /* données+0x2572f8 */
char *M2D_g_a_szMenuLevels[10] = {(void *)"MenuMap" /* chaîne de la section de code, code+0x29d39c */, (void *)"Intro_10" /* chaîne de la section de code, code+0x29d3a4 */, (void *)"Wood_11" /* chaîne de la section de code, code+0x29d3ad */, (void *)"Swamp_60" /* chaîne de la section de code, code+0x29d3b5 */, (void *)"Moor_00" /* chaîne de la section de code, code+0x29d3be */, (void *)"Knaar_10" /* chaîne de la section de code, code+0x29d3c6 */, (void *)"Flash_20" /* chaîne de la section de code, code+0x29d3cf */, (void *)"Sea_10" /* chaîne de la section de code, code+0x29d3d8 */, (void *)"Fact_40" /* chaîne de la section de code, code+0x29d3df */, (void *)"Tower_10" /* chaîne de la section de code, code+0x29d3e7 */};   /* données+0x12510 */
ubiS32 M2D_g_bLoadRequested;   /* données+0x2587b8 */
ubiS32 M2D_g_bLockedEntryGrayed = 1;   /* données+0x12478 */
ubiS32 M2D_g_bPageFromRight;   /* données+0x258c0c */
ubiS32 M2D_g_bSpecialPageOpen;   /* données+0x25727c */
ubiS32 M2D_g_bStartFlag280;   /* données+0x257280 */
ubiS32 M2D_g_bStartFlag284;   /* données+0x257284 */
ubiS32 M2D_g_bStartFlag288;   /* données+0x257288 */
ubiS32 M2D_g_bStartFlag28c;   /* données+0x25728c */
ubiS32 M2D_g_lAlbumValueA;   /* données+0x26f9ac */
ubiS32 M2D_g_lAlbumValueB;   /* données+0x26f9b0 */
ubiS32 M2D_g_lAlbumValueC;   /* données+0x26f9b4 */
ubiS32 M2D_g_lBonusType = 1;   /* données+0x12488 */
ubiS32 M2D_g_lCurrentEnvNumber = 1;   /* données+0x1247c */
ubiS32 M2D_g_lFFBEffect = -1;   /* données+0x12474 */
ubiS32 M2D_g_lKeyboardColumn;   /* données+0x26fdf0 */
ubiS32 M2D_g_lKeyboardNbColumns = 1;   /* données+0x12468 */
ubiS32 M2D_g_lKeyboardNbRows = 1;   /* données+0x1246c */
ubiS32 M2D_g_lKeyboardRow;   /* données+0x26fdec */
ubiS32 M2D_g_lMaxEnvNumber = 1;   /* données+0x12480 */
ubiS32 M2D_g_lMenuContext;   /* données+0x258798 */
ubiS32 M2D_g_lMenuContext2;   /* données+0x25879c */
ubiS32 M2D_g_lMenuState;   /* données+0x2572c4 */
ubiS32 M2D_g_lNameCursor;   /* données+0x26fde8 */
ubiS32 M2D_g_lNextPage;   /* données+0x2572c8 */
ubiS32 M2D_g_lPageAnimState;   /* données+0x2572c0 */
ubiS32 M2D_g_lPageAudioOptions;   /* données+0x2587d0 */
ubiS32 M2D_g_lPageBonus;   /* données+0x258bf0 */
ubiS32 M2D_g_lPageCinematics;   /* données+0x258bec */
ubiS32 M2D_g_lPageEndOfGame;   /* données+0x258c04 */
ubiS32 M2D_g_lPageInGame;   /* données+0x258bf8 */
ubiS32 M2D_g_lPageLoad;   /* données+0x258c08 */
ubiS32 M2D_g_lPageLockedEntry;   /* données+0x2587d4 */
ubiS32 M2D_g_lPageMain;   /* données+0x258bfc */
ubiS32 M2D_g_lPageNoSaveCheck;   /* données+0x2587c8 */
ubiS32 M2D_g_lPageSpecial1;   /* données+0x2587cc */
ubiS32 M2D_g_lPageSpecial2;   /* données+0x258be4 */
ubiS32 M2D_g_lPageSpecial3;   /* données+0x258be0 */
ubiS32 M2D_g_lPageStart;   /* données+0x2587c4 */
ubiS32 M2D_g_lRandomBackground;   /* données+0x26f9a4 */
ubiS32 M2D_g_lSubMenuDepth = -1;   /* données+0x12464 */
char *M2D_g_szEndVideo = (void *)"Video1" /* chaîne de la section de code, code+0x29d2b8 */;   /* données+0x12490 */
char M2D_g_szNameInput[12];   /* données+0x26fdf4 */
char M2D_g_szPlayerGameName[28];   /* données+0x26fe00 */
ubiU8 M2D_g_ucNameMaxLength = 0x5u;   /* données+0x12470 */
ubiU8 M2D_g_ucNbCineOpen;   /* données+0x26fde4 */
ubiU32 M2D_g_ulEndOfGame;   /* données+0x257290 */
MTH_tdxReal M2D_g_xPageTargetPos = 0x1.3800000000000p+5f;   /* données+0x12600 */
#endif /* R3_NATIVE */
