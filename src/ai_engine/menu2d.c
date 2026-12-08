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
