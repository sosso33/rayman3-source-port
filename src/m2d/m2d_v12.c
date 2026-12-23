/*
 * m2d_v12.c — module M2D (menu 2D), vague 12 (lot menus_barres) : fonctions qui appellent les classes C++ du
 * portage Mac (src/platform/r3_port.h) : création des pages du menu, sous-menus (liste des résolutions de
 * l'écran), page des options vidéo, informations générales (score, cages, aide, version du jeu).
 * Globales : src/ai_engine/globals.tsv, src/m2d/globals.tsv.
 *
 * EN: m2d_v12.c — M2D module (2D menu), wave 12 (menus_barres batch): functions that call the C++ classes of
 * the
 * Mac port (src/platform/r3_port.h): creation of the menu pages, submenus (list of screen
 * resolutions), video options page, general information (score, cages, help, game version).
 * Globals: src/ai_engine/globals.tsv, src/m2d/globals.tsv.
 */
#include "../platform/r3_port.h"
#include "../main/cstring_v11.h"
#include "m2d_pages.h"

/* Types de page (tdstMenuPage.lPageType ; ceux de m2d_display.c, plus ceux que seule l'initialisation nomme)
 * EN: Page types (tdstMenuPage.lPageType; those of m2d_display.c, plus those only the initialization names) */
#define M2D_C_lPageTypeSave 0
#define M2D_C_lPageTypeLoad 1
#define M2D_C_lPageTypeLevel 2
#define M2D_C_lPageTypeInGame 3               /* menu en jeu (supposé) | EN: in-game menu (assumed) */
#define M2D_C_lPageTypeMain 4                 /* menu principal (supposé) | EN: main menu (assumed) */
#define M2D_C_lPageTypeKeys 5
#define M2D_C_lPageTypeOnOff 6
#define M2D_C_lPageTypeControls 7
#define M2D_C_lPageTypeAudio 8
#define M2D_C_lPageTypeVideo 9
#define M2D_C_lPageTypeList 10
#define M2D_C_lPageTypeBonusMenu 11           /* menu des bonus (supposé) | EN: bonus menu (assumed) */
#define M2D_C_lPageTypeArcade 12
#define M2D_C_lPageTypeCinematics 13
#define M2D_C_lPageTypeBonus 14
#define M2D_C_lPageTypeAlbum 15
#define M2D_C_lPageTypeEndCode 16
#define M2D_C_lPageTypeStart 17               /* menu de démarrage (supposé) | EN: startup menu (assumed) */
#define M2D_C_lPageTypeMessage 18
#define M2D_C_lPageTypeRecap 25

/* Pages créées par fn_vInitMenuPages (rangs fixes) | EN: Pages created by fn_vInitMenuPages (fixed indices) */
#define M2D_C_lNbLevelPages 9                 /* pages 0 à 8 : environnements | EN: pages 0 to 8: environments */
#define M2D_C_lPageBonus 9
#define M2D_C_lPageInGame 10
#define M2D_C_lPageMain 11
#define M2D_C_lPageLoad 12
#define M2D_C_lPagePhoto 13
#define M2D_C_lPageKeyRedef 14
#define M2D_C_lPageControls 15
#define M2D_C_lPageLockedEntry 16
#define M2D_C_lPageAudioOptions 17
#define M2D_C_lPageVideoOptions 18
#define M2D_C_lPageResolutions 19
#define M2D_C_lPageArcade 20
#define M2D_C_lPageCinematics 21
#define M2D_C_lPageVideos 22
#define M2D_C_lPageSpecial2 23
#define M2D_C_lPageSpecial3 24
#define M2D_C_lPageStart 25
#define M2D_C_lPageMessage 26
#define M2D_C_lPageEndOfGameRecap 27
#define M2D_C_lFirstCineText 9
#define M2D_C_lFirstArcadeText 18
#define M2D_C_lPageAnimBegin 3

/* Textes localisés du portage (CTextUtilities::GetLocalisedIndString, ressource 1004)
 * EN: Localized texts of the port (CTextUtilities::GetLocalisedIndString, resource 1004) */
#define M2D_C_wMacTextTable 1004
#define M2D_C_wMacTextResolution 32           /* « %d x %d » (STR# 1004 de l'application)
                                               * EN: "%d x %d" (STR# 1004 of the application) */
#define M2D_C_wMacTextOptionsChanged 38       /* « These changes require the application to be restarted »
                                               * EN: "These changes require the application to be restarted" */
#define M2D_C_wMacTextAntiAliasing 39        /* « FSAA » | EN: "FSAA" */
#define M2D_C_wMacTextBitDepth 40            /* « Colour Depth » | EN: "Colour Depth" */
#define M2D_C_wMacText16Bits 41              /* « Low » (16 bits) | EN: "Low" (16 bits) */
#define M2D_C_wMacText32Bits 45              /* « High » (32 bits) | EN: "High" (32 bits) */
#define M2D_C_wMacTextResolutionLine 55      /* « Resolution » | EN: "Resolution" */

/* Sons du menu (fn_vPlaySoundInGameMenu2D) | EN: Menu sounds (fn_vPlaySoundInGameMenu2D) */
#define M2D_C_ulSoundEnterSubMenu 4
#define M2D_C_lMaxSubMenuDepth 4

/* Couleurs (0xAARRGGBB) | EN: Colors (0xAARRGGBB) */
#define M2D_C_ulColorInfo 0xFF7A7777u
#define M2D_C_ulColorHelp 0xFFED9E4Fu
#define M2D_C_ulColorVersion 0xFF8C4E1Au
#define M2D_C_ulColorUnselected 0xFF003264u   /* choix d'une ligne autre que le choix courant
                                               * EN: choice of a line other than the current choice */

/* Mise en page (millièmes de l'écran ; tailles de texte de 0 à 250)
 * EN: Layout (thousandths of the screen; text sizes from 0 to 250) */
#define M2D_C_lTextSize 250
#define M2D_C_xNoSize 0.0f
#define M2D_C_xPercent 100.0f
#define M2D_C_xThousandthsPerPercent 10.0f
#define M2D_C_dSpriteScale 0.1
#define M2D_C_dSpriteMarginLeft 2.0
#define M2D_C_dSpriteMarginTop 7.0
#define M2D_C_dSpriteMarginRight 1.0
#define M2D_C_xSelectionU1 0.3f
#define M2D_C_xSelectionU2 0.64f
#define M2D_C_xSelectionV1 0.42f
#define M2D_C_xSelectionV2 0.56f
#define M2D_C_lVideoLineLeft 100              /* lignes de la page vidéo : à gauche de la position de la page
                                               * EN: lines of the video page: left of the page position */
#define M2D_C_lVideoChoiceLeft 50             /* choix : à droite | EN: choices: on the right */
#define M2D_C_lVideoFirstLineY 400
#define M2D_C_lVideoLineSpacing 120
#define M2D_C_lVideoMessageSpacing 110
#define M2D_C_lVideoSplitLength 17            /* au-delà, la ligne est coupée en deux au premier espace
                                               * EN: beyond this, the line is cut in two at the first space */
#define M2D_C_lVideoSplitShift (-30)          /* et remontée | EN: and moved up */
#define M2D_C_cAntiAliasingOff 0
#define M2D_C_cAntiAliasing2x 2
#define M2D_C_cAntiAliasing4x 4
#define M2D_C_cBitDepth16 16
#define M2D_C_cBitDepth32 32
#define M2D_C_lNbScoreDigits 6

/* Textes du menu (indices de M2D_g_a_lTextHandles) | EN: Menu texts (indices of M2D_g_a_lTextHandles) */
#define M2D_C_lTextOff 69
#define M2D_C_lTextScore 61
#define M2D_C_lTextCages 42
#define M2D_C_lTextHelpSubMenu 35
#define M2D_C_lTextHelpBack 34
#define M2D_C_lTextHelpSelect 36
#define M2D_C_lTextHelpStart284 43
#define M2D_C_lTextHelpStart280 55

extern ubiS32 M2D_g_lSubMenuDepth;
extern ubiS32 M2D_g_a_lSubMenuStack[];
extern ubiS32 M2D_g_lNextPage;
extern ubiS32 M2D_g_bPageFromRight;
extern ubiS32 M2D_g_lPageAnimState;
extern ubiS32 M2D_g_bForbidNextEnvironment;
extern ubiS32 M2D_g_bForbidPreviousEnvironment;
extern ubiS32 M2D_g_bForbidBonusPage;
extern ubiS32 M2D_g_bForbidInGamePage;
extern ubiS32 M2D_g_bSpecialPageOpen;
extern ubiS32 M2D_g_lPageNoSaveCheck;
extern ubiS32 M2D_g_lPageSpecial1;
extern ubiS32 M2D_g_lPageSpecial2;
extern ubiS32 M2D_g_lPageSpecial3;
extern ubiS32 M2D_g_lPageCinematics;
extern ubiU8 M2D_g_ucNbCineOpen;
extern ubiS32 M2D_g_lMenuContext;
extern ubiS32 M2D_g_lPageStart;
extern ubiU32 M2D_g_bForbidExitFromMenu;
extern ubiU8 M2D_g_bVideoOptionsChanged;
extern ubiU8 M2D_g_bGameVersionRead;
extern R3_CString M2D_g_stGameVersion;
extern ubiU8 M2D_g_a12_ucGameVersionRecord[12];
extern struct GLI_tdstMaterial_ *M2D_g_p_stRectangleMaterial;
extern ubiU32 M2D_g_a_stEnvScore[20];         /* tdstR3EnvScore[10] (src/ai_engine/r3score.c), vu en mots
                                               * EN: tdstR3EnvScore[10] (src/ai_engine/r3score.c), seen as words */
extern ubiU32 M2D_g_ulRevisitScore;
extern ubiU32 M2D_g_ulStoredTotalScore;
extern ubiU32 M2D_g_ulCurrentEnvScore;
extern ubiU32 M2D_g_ulInitTotalScore;
extern ubiU32 M2D_g_ulInitRevisitScore;
extern ubiU32 M2D_g_ulEndOfGame;
extern ubiS32 M2D_g_lLastEnvNumber;
extern ubiS32 M2D_g_lFirstCineText;
extern ubiS32 M2D_g_lFirstArcadeText;
extern ubiS32 M2D_g_lPageBonus;
extern ubiS32 M2D_g_lPageInGame;
extern ubiS32 M2D_g_lPageMain;
extern ubiS32 M2D_g_lNbEnvPages;
extern ubiS32 M2D_g_lPageLoad;
extern ubiS32 M2D_g_lPagePhoto;
extern ubiS32 M2D_g_lPageEndOfGame;
extern ubiS32 M2D_g_lPageKeyRedef;
extern ubiS32 M2D_g_lPageControls;
extern ubiS32 M2D_g_lPageLockedEntry;
extern ubiS32 M2D_g_lPageAudioOptions;
extern ubiS32 M2D_g_lPageArcade;
extern ubiS32 M2D_g_lPageVideos;
extern ubiS32 M2D_g_lPageMessage;
extern ubiS32 M2D_g_lPageEndOfGameRecap;

void GLI_xCreateMaterial(struct GLI_tdstMaterial_ **p_hMat);
void GLI_xSetMaterialAmbientCoef(struct GLI_tdstMaterial_ *p_stMat, GEO_tdstColor *p_stColor);
void GLI_xSetMaterialDiffuseCoef(struct GLI_tdstMaterial_ *p_stMat, GEO_tdstColor *p_stColor);
ubiS32 GLI_Material_fn_lSetTextureOp(struct GLI_tdstMaterial_ *p_stMat, ubiS32 lStage, ubiS32 lOp);

/* ==== Sous-menus ========================================================================================
 * EN: ==== Submenus ========================================================================================== */

/* 0x1c0770 — entre dans le sous-menu lPage (quatre niveaux au plus) : son, animation de sortie vers la droite,
 * page courante empilée ; page particulière notée. Pour la page des résolutions, ses lignes sont refaites d'après
 * les résolutions du portage (doublons consécutifs écartés), la résolution courante sélectionnée et visible.
 * Lignes grisées de la page suivante remises.
 * EN: enters submenu lPage (four levels at most): sound, exit animation to the right,
 * current page pushed; special page noted. For the resolutions page, its lines are rebuilt from
 * the port's resolutions (consecutive duplicates discarded), the current resolution selected and visible.
 * Grayed lines of the next page restored. */
void fn_vGotoSubMenu(int iPage)
{
    R3_tdstVideoOptions stOptions;
    R3_tdstResInfo stResInfo;
    R3_CString stFormat;
    R3_CMacGame *p_stGame;
    tdstMenuPage *p_stPage;
    const char *szFormat;
    ubiS32 lDepth, lNbResolutions, lResolution;
    ubiU32 ulLastWidth, ulLastHeight, ulNbLines, ulFirst;

    fn_vPlaySoundInGameMenu2D(M2D_C_ulSoundEnterSubMenu);
    lDepth = M2D_g_lSubMenuDepth;
    if (lDepth >= M2D_C_lMaxSubMenuDepth)
        return;
    M2D_g_lNextPage = iPage;
    M2D_g_bPageFromRight = 1;
    M2D_g_lPageAnimState = 2;
    M2D_g_lSubMenuDepth = lDepth + 1;
    M2D_g_a_lSubMenuStack[lDepth + 1] = M2D_g_lCurrentPage;
    M2D_g_bForbidNextEnvironment = 1;
    M2D_g_bForbidPreviousEnvironment = 1;
    M2D_g_bForbidBonusPage = 1;
    M2D_g_bForbidInGamePage = 1;
    if (iPage == M2D_g_lPageSpecial1 || iPage == M2D_g_lPageSpecial2 || iPage == M2D_g_lPageSpecial3
        || (iPage == M2D_g_lPageCinematics && M2D_g_ucNbCineOpen == 0))
        M2D_g_bSpecialPageOpen = 1;

    if (iPage == M2D_g_lPageNoSaveCheck) {
        lNbResolutions = R3_GetResolutionCount();
        M2D_g_bSpecialPageOpen = 0;
        ulLastWidth = 0xFFFFFFFFu;
        ulLastHeight = 0xFFFFFFFFu;
        ulNbLines = 0;
        p_stGame = R3_GetMacGame();
        p_stGame->p_stVTable->p_fnLoadDisplayOptions(p_stGame, &stOptions);
        M2D_g_ulCurrentGrad = 0;
        for (lResolution = 0; lResolution < lNbResolutions; lResolution++) {
            if (!R3_GetResolution((ubiU32)lResolution, &stResInfo))
                continue;
            if (ulLastWidth == stResInfo.ulWidth && ulLastHeight == stResInfo.ulHeight)
                continue;
            R3_GetLocalisedIndString(&stFormat, M2D_C_wMacTextTable, M2D_C_wMacTextResolution);
            szFormat = R3_CString_GetISO_8859_1(&stFormat);
            sprintf(M2D_g_a_stPages[M2D_g_lPageNoSaveCheck].a_szEntries[ulNbLines], szFormat, stResInfo.ulWidth,
                    stResInfo.ulHeight);
            ulLastWidth = stResInfo.ulWidth;
            ulLastHeight = stResInfo.ulHeight;
            if (stOptions.ulWidth == ulLastWidth && stOptions.ulHeight == ulLastHeight)
                M2D_g_ulCurrentGrad = ulNbLines;
            M2D_g_a_stPages[M2D_g_lPageNoSaveCheck].a_cValues[ulNbLines] = (signed char)lResolution;
            ulNbLines++;
            MAIN_fn_vDestroyCString(&stFormat);
        }
        p_stPage = &M2D_g_a_stPages[M2D_g_lPageNoSaveCheck];
        p_stPage->ulNbEntries = ulNbLines;
        if (ulNbLines < p_stPage->ulNbLines)
            p_stPage->ulNbLines = ulNbLines;
        /* première ligne affichée : la ligne choisie doit être visible
         * EN: first displayed line: the chosen line must be visible */
        ulFirst = M2D_g_ulCurrentGrad - p_stPage->ulNbLines + 1;
        if ((ubiS32)ulFirst < 0)
            ulFirst = 0;
        p_stPage->ulFirstEntry = ulFirst;
        M2D_g_ulCurrentGrad = M2D_g_ulCurrentGrad - ulFirst;
    }
    fn_vReinitGrayedEntries(M2D_g_lNextPage);
}

/* ==== Création des pages ================================================================================
 * EN: ==== Page creation ===================================================================================== */

/* Texte n° lText du menu recopié en szDst | EN: Text no. lText of the menu copied into szDst */
static void M2D_fn_vCopyMenuText(char *szDst, ubiS32 lText)
{
    strcpy(szDst, FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[lText]));
}

/* Nombre de lignes affichées et de lignes de la page lPage
 * EN: Number of displayed lines and of lines of page lPage */
static void M2D_fn_vSetPageLines(ubiS32 lPage, ubiU32 ulNbLines, ubiU32 ulNbEntries)
{
    M2D_g_a_stPages[lPage].ulNbLines = ulNbLines;
    M2D_g_a_stPages[lPage].ulNbEntries = ulNbEntries;
}

/* 0x1c1540 — création des pages du menu : générateur aléatoire, matériau des rectangles, scores remis à zéro,
 * puis type, titre et lignes de chaque page (rangs retenus dans les globales M2D_g_lPage…) ; la page des options
 * vidéo prend ses choix dans les options du portage
 * EN: creation of the menu pages: random generator, rectangle material, scores reset,
 * then type, title and lines of each page (indices retained in the globals M2D_g_lPage…); the video options
 * page takes its choices from the port's options */
void fn_vInitMenuPages(void)
{
    R3_tdstVideoOptions stOptions;
    R3_CString stAntiAliasing, stBitDepth, stResolution;
    R3_CMacGame *p_stGame;
    GEO_tdstColor stColor;
    tdstMenuPage *p_stPage;
    ubiS32 lPage;
    ubiU32 i;

    srand((unsigned int)time(NULL));
    M2D_g_lFirstCineText = M2D_C_lFirstCineText;
    M2D_g_lFirstArcadeText = M2D_C_lFirstArcadeText;
    stColor.xR = 0.1f;
    stColor.xG = 0.7f;
    stColor.xB = 0.7f;
    stColor.xA = 0.5f;
    GLI_xCreateMaterial(&M2D_g_p_stRectangleMaterial);
    GLI_xSetMaterialAmbientCoef(M2D_g_p_stRectangleMaterial, &stColor);
    GLI_xSetMaterialDiffuseCoef(M2D_g_p_stRectangleMaterial, &stColor);
    GLI_Material_fn_lSetTextureOp(M2D_g_p_stRectangleMaterial, 0, 3);

    for (i = 0; i < 20; i++)
        M2D_g_a_stEnvScore[i] = 0;
    M2D_g_ulRevisitScore = 0;
    M2D_g_ulStoredTotalScore = 0;
    M2D_g_ulCurrentEnvScore = 0;
    M2D_g_ulInitTotalScore = 0;
    M2D_g_ulInitRevisitScore = 0;
    M2D_g_ulEndOfGame = 0;
    M2D_g_lLastEnvNumber = 1;

    /* pages des environnements : titre seul | EN: environment pages: title only */
    for (lPage = 0; lPage < M2D_C_lNbLevelPages; lPage++) {
        M2D_g_a_stPages[lPage].lPageType = M2D_C_lPageTypeLevel;
        M2D_fn_vCopyMenuText(M2D_g_a_stPages[lPage].szTitle, lPage);
        M2D_fn_vSetPageLines(lPage, 0, 0);
    }

    /* menu des bonus (quatrième ligne grisée avant la fin du jeu)
     * EN: bonus menu (fourth line grayed before the end of the game) */
    M2D_g_lPageBonus = M2D_C_lPageBonus;
    M2D_g_a_stPages[M2D_C_lPageBonus].lPageType = M2D_C_lPageTypeBonusMenu;
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageBonus].szTitle, 43);
    M2D_fn_vSetPageLines(M2D_g_lPageBonus, 4, 4);
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageBonus].a_szEntries[0], 44);
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageBonus].a_szEntries[1], 45);
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageBonus].a_szEntries[2], 47);
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageBonus].a_szEntries[3], 49);
    if (M2D_g_ulEndOfGame == 0)
        M2D_g_a_stPages[M2D_g_lPageBonus].a_cGrayed[3] = 1;

    /* menu en jeu | EN: in-game menu */
    p_stPage = &M2D_g_a_stPages[M2D_C_lPageInGame];
    p_stPage->lPageType = M2D_C_lPageTypeInGame;
    M2D_g_lPageInGame = M2D_C_lPageInGame;
    M2D_fn_vCopyMenuText(p_stPage->szTitle, 55);
    M2D_fn_vCopyMenuText(p_stPage->a_szEntries[0], 51);
    M2D_fn_vCopyMenuText(p_stPage->a_szEntries[1], 37);
    M2D_fn_vCopyMenuText(p_stPage->a_szEntries[2], 56);
    M2D_fn_vCopyMenuText(p_stPage->a_szEntries[3], 130);
    p_stPage->ulNbLines = 4;
    p_stPage->ulNbEntries = 4;

    /* menu principal | EN: main menu */
    M2D_g_lPageMain = M2D_C_lPageMain;
    M2D_g_lNbEnvPages = M2D_C_lPageMain;
    M2D_g_lPageAnimState = M2D_C_lPageAnimBegin;
    M2D_g_a_stPages[M2D_C_lPageMain].lPageType = M2D_C_lPageTypeMain;
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageMain].szTitle, 51);
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageMain].a_szEntries[0], 52);
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageMain].a_szEntries[1], 53);
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageMain].a_szEntries[2], 105);
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageMain].a_szEntries[3], 54);

    /* chargement, photo (et fin de partie) | EN: loading, photo (and end of game) */
    M2D_g_lPageLoad = M2D_C_lPageLoad;
    M2D_fn_vSetPageLines(M2D_g_lPageMain, 4, 4);
    M2D_g_a_stPages[M2D_C_lPageLoad].lPageType = M2D_C_lPageTypeLoad;
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageLoad].szTitle, 37);
    M2D_g_lPagePhoto = M2D_C_lPagePhoto;
    M2D_g_lPageEndOfGame = M2D_C_lPagePhoto;
    M2D_g_a_stPages[M2D_C_lPagePhoto].lPageType = M2D_C_lPageTypeSave;
    strcpy(M2D_g_a_stPages[M2D_C_lPagePhoto].szTitle, "");

    /* touches, commandes | EN: keys, controls */
    M2D_g_lPageKeyRedef = M2D_C_lPageKeyRedef;
    M2D_g_a_stPages[M2D_C_lPageKeyRedef].lPageType = M2D_C_lPageTypeKeys;
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageKeyRedef].szTitle, 124);
    M2D_g_lPageControls = M2D_C_lPageControls;
    M2D_fn_vSetPageLines(M2D_g_lPageKeyRedef, 4, M2D_C_lNbKeyRedef);
    M2D_g_a_stPages[M2D_C_lPageControls].lPageType = M2D_C_lPageTypeControls;
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageControls].szTitle, 52);
    M2D_fn_vSetPageLines(M2D_g_lPageControls, 3, 3);
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageControls].a_szEntries[0], 124);
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageControls].a_szEntries[1], 125);
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageControls].a_szEntries[2], 126);

    /* choix marche / arrêt | EN: on / off choice */
    M2D_g_lPageLockedEntry = M2D_C_lPageLockedEntry;
    M2D_g_a_stPages[M2D_C_lPageLockedEntry].lPageType = M2D_C_lPageTypeOnOff;
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageLockedEntry].szTitle, 52);
    M2D_fn_vSetPageLines(M2D_g_lPageLockedEntry, 3, 3);
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageLockedEntry].a_szEntries[0], 65);
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageLockedEntry].a_szEntries[1], 66);
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageLockedEntry].a_szEntries[2], 67);

    /* options audio | EN: audio options */
    M2D_g_lPageAudioOptions = M2D_C_lPageAudioOptions;
    M2D_g_a_stPages[M2D_C_lPageAudioOptions].lPageType = M2D_C_lPageTypeAudio;
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageAudioOptions].szTitle, 53);
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageAudioOptions].a_szEntries[0], 62);
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageAudioOptions].a_szEntries[1], 63);
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageAudioOptions].a_szEntries[2], 64);

    /* options vidéo du portage : anticrénelage, profondeur de couleur, résolution
     * EN: port video options: antialiasing, color depth, resolution */
    M2D_g_lPageSpecial1 = M2D_C_lPageVideoOptions;
    M2D_fn_vSetPageLines(M2D_g_lPageAudioOptions, 3, 3);
    M2D_g_a_stPages[M2D_C_lPageVideoOptions].lPageType = M2D_C_lPageTypeVideo;
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageSpecial1].szTitle, 54);
    p_stGame = R3_GetMacGame();
    p_stGame->p_stVTable->p_fnLoadDisplayOptions(p_stGame, &stOptions);
    R3_GetLocalisedIndString(&stAntiAliasing, M2D_C_wMacTextTable, M2D_C_wMacTextAntiAliasing);
    M2D_g_a_stPages[M2D_g_lPageSpecial1].a_cValues[0] = (signed char)stOptions.ulVideoMode;
    strcpy(M2D_g_a_stPages[M2D_g_lPageSpecial1].a_szEntries[0], R3_CString_GetISO_8859_1(&stAntiAliasing));
    R3_GetLocalisedIndString(&stBitDepth, M2D_C_wMacTextTable, M2D_C_wMacTextBitDepth);
    M2D_g_a_stPages[M2D_g_lPageSpecial1].a_cValues[1] = (signed char)stOptions.ulBitDepth;
    strcpy(M2D_g_a_stPages[M2D_g_lPageSpecial1].a_szEntries[1], R3_CString_GetISO_8859_1(&stBitDepth));
    R3_GetLocalisedIndString(&stResolution, M2D_C_wMacTextTable, M2D_C_wMacTextResolutionLine);
    /* valeur de la ligne des résolutions : la profondeur de couleur, comme l'original (sans usage connu)
     * EN: value of the resolutions line: the color depth, like the original (no known use) */
    M2D_g_a_stPages[M2D_g_lPageSpecial1].a_cValues[2] = (signed char)stOptions.ulBitDepth;
    strcpy(M2D_g_a_stPages[M2D_g_lPageSpecial1].a_szEntries[2], R3_CString_GetISO_8859_1(&stResolution));

    /* liste des résolutions (remplie par fn_vGotoSubMenu) | EN: list of resolutions (filled by fn_vGotoSubMenu) */
    M2D_g_lPageNoSaveCheck = M2D_C_lPageResolutions;
    M2D_fn_vSetPageLines(M2D_g_lPageSpecial1, 3, 3);
    M2D_g_a_stPages[M2D_C_lPageResolutions].lPageType = M2D_C_lPageTypeList;
    strcpy(M2D_g_a_stPages[M2D_g_lPageNoSaveCheck].szTitle, R3_CString_GetISO_8859_1(&stResolution));

    /* arcade, cinématiques, vidéos, pages particulières | EN: arcade, cinematics, videos, special pages */
    M2D_g_lPageArcade = M2D_C_lPageArcade;
    M2D_fn_vSetPageLines(M2D_g_lPageNoSaveCheck, 4, 0);
    M2D_g_a_stPages[M2D_C_lPageArcade].lPageType = M2D_C_lPageTypeArcade;
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageArcade].szTitle, 44);
    M2D_g_lPageCinematics = M2D_C_lPageCinematics;
    M2D_fn_vSetPageLines(M2D_g_lPageArcade, 4, 9);
    M2D_g_a_stPages[M2D_C_lPageCinematics].lPageType = M2D_C_lPageTypeCinematics;
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageCinematics].szTitle, 45);
    M2D_g_lPageVideos = M2D_C_lPageVideos;
    M2D_g_a_stPages[M2D_C_lPageVideos].lPageType = M2D_C_lPageTypeBonus;
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageVideos].szTitle, 47);
    M2D_g_lPageSpecial2 = M2D_C_lPageSpecial2;
    M2D_fn_vSetPageLines(M2D_g_lPageVideos, 4, 9);
    M2D_g_a_stPages[M2D_C_lPageSpecial2].lPageType = M2D_C_lPageTypeAlbum;
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageSpecial2].szTitle, 46);
    M2D_g_lPageSpecial3 = M2D_C_lPageSpecial3;
    M2D_g_a_stPages[M2D_C_lPageSpecial3].lPageType = M2D_C_lPageTypeEndCode;
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageSpecial3].szTitle, 49);

    /* menu de démarrage | EN: startup menu */
    M2D_g_lPageStart = M2D_C_lPageStart;
    M2D_g_a_stPages[M2D_C_lPageStart].lPageType = M2D_C_lPageTypeStart;
    strcpy(M2D_g_a_stPages[M2D_C_lPageStart].szTitle, "");
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageStart].a_szEntries[0], 71);
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageStart].a_szEntries[1], 31);
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageStart].a_szEntries[2], 51);
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageStart].a_szEntries[3], 46);
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageStart].a_szEntries[4], 56);

    /* message, récapitulatif de fin de partie | EN: message, end-of-game summary */
    M2D_g_lPageMessage = M2D_C_lPageMessage;
    M2D_fn_vSetPageLines(M2D_g_lPageStart, 5, 5);
    M2D_g_a_stPages[M2D_C_lPageMessage].lPageType = M2D_C_lPageTypeMessage;
    strcpy(M2D_g_a_stPages[M2D_C_lPageMessage].szTitle, "");
    M2D_fn_vSetPageLines(M2D_g_lPageMessage, 0, 0);
    M2D_fn_vCopyMenuText(M2D_g_a_stPages[M2D_g_lPageMessage].a_szEntries[0], 89);
    M2D_g_lPageEndOfGameRecap = M2D_C_lPageEndOfGameRecap;
    strcpy(M2D_g_a_stPages[M2D_C_lPageEndOfGameRecap].szTitle, "");
    M2D_g_a_stPages[M2D_g_lPageEndOfGameRecap].lPageType = M2D_C_lPageTypeRecap;
    /* sic : lignes affichées de la page du message remises à 0 une seconde fois, celles du récapitulatif jamais
     * (sans doute voulu : M2D_g_a_stPages[M2D_g_lPageEndOfGameRecap].ulNbLines = 0)
     * EN: sic: displayed lines of the message page reset to 0 a second time, those of the summary never
     * (probably intended: M2D_g_a_stPages[M2D_g_lPageEndOfGameRecap].ulNbLines = 0) */
    M2D_g_a_stPages[M2D_g_lPageMessage].ulNbLines = 0;
    M2D_g_a_stPages[M2D_g_lPageEndOfGameRecap].ulNbEntries = 0;

    MAIN_fn_vDestroyCString(&stResolution);
    MAIN_fn_vDestroyCString(&stBitDepth);
    MAIN_fn_vDestroyCString(&stAntiAliasing);
}

/* ==== Informations générales ============================================================================
 * EN: ==== General information =============================================================================== */

/* 0x1c5d40 — score (six chiffres) et cages de l'environnement 0 (total), aides des touches selon la page et le
 * contexte, version du jeu (lue une fois dans un objet CString statique)
 * EN: score (six digits) and cages of environment 0 (total), key help according to the page and
 * context, game version (read once into a static CString object) */
void fn_vDrawGlobalInfo(void)
{
    static const ubiU32 a5_ulDivisors[M2D_C_lNbScoreDigits - 1] = { 100000, 10000, 1000, 100, 10 };
    char szDigit[52];
    char szVersion[100];
    ubiU32 ulScore, ulDigit, ulNbCages, ulTens;
    MTH_tdxReal xX;
    ubiU32 i;

    TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport,
                                 FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[M2D_C_lTextScore]), 750.0f,
                                 220.0f, M2D_C_xNoSize, M2D_C_ulColorInfo);
    ulScore = fn_ulR3GetEnvScore(0);
    xX = 755.0f;
    for (i = 0; i < M2D_C_lNbScoreDigits - 1; i++) {
        ulDigit = ulScore / a5_ulDivisors[i];
        sprintf(szDigit, "\\jc\\z%d:%d", M2D_C_lTextSize, ulDigit);
        TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szDigit, xX, 334.0f, M2D_C_xNoSize,
                                     M2D_C_ulColorInfo);
        ulScore = ulScore - ulDigit * a5_ulDivisors[i];
        xX = xX + 29.0f;
    }
    sprintf(szDigit, "\\jc\\z%d:%d", M2D_C_lTextSize, ulScore);
    TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szDigit, xX, 334.0f, M2D_C_xNoSize, M2D_C_ulColorInfo);

    ulNbCages = fn_ulR3GetEnvNbCage(0);
    TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport,
                                 FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[M2D_C_lTextCages]), 782.0f,
                                 420.0f, M2D_C_xNoSize, M2D_C_ulColorInfo);
    ulTens = ulNbCages / 10;
    sprintf(szDigit, "\\jc\\z%d:%d", M2D_C_lTextSize, ulTens);
    TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szDigit, 861.0f, 422.0f, M2D_C_xNoSize, M2D_C_ulColorInfo);
    sprintf(szDigit, "\\jc\\z%d:%d", M2D_C_lTextSize, ulNbCages - ulTens * 10);
    TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szDigit, 890.0f, 422.0f, M2D_C_xNoSize, M2D_C_ulColorInfo);

    /* aides des touches | EN: key help */
    if (M2D_g_lSubMenuDepth > -1) {
        TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport,
                                     FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[M2D_C_lTextHelpSubMenu]),
                                     830.0f, 658.0f, M2D_C_xNoSize, M2D_C_ulColorHelp);
    } else if (M2D_g_lCurrentPage != M2D_g_lPageStart && M2D_g_lMenuContext != 1
               && M2D_g_bForbidExitFromMenu == 0) {
        TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport,
                                     FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[M2D_C_lTextHelpBack]),
                                     830.0f, 634.0f, M2D_C_xNoSize, M2D_C_ulColorHelp);
    }
    if (M2D_g_bSpecialPageOpen == 0)
        TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport,
                                     FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[M2D_C_lTextHelpSelect]),
                                     830.0f, 737.0f, M2D_C_xNoSize, M2D_C_ulColorHelp);
    if (M2D_g_lMenuContext != 1) {
        if (M2D_g_bForbidBonusPage == 0)
            TXT_vAfficheSimpleWithShadow(
                TXT_g_p_stCurrentViewport,
                FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[M2D_C_lTextHelpStart284]), 830.0f, 818.0f,
                M2D_C_xNoSize, M2D_C_ulColorHelp);
        if (M2D_g_bForbidInGamePage == 0)
            TXT_vAfficheSimpleWithShadow(
                TXT_g_p_stCurrentViewport,
                FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[M2D_C_lTextHelpStart280]), 830.0f, 899.0f,
                M2D_C_xNoSize, M2D_C_ulColorHelp);
    }

    /* version du jeu | EN: game version */
    if (M2D_g_bGameVersionRead == 0) {
        R3_GetGameVersion(&M2D_g_stGameVersion);
        R3_RegisterGlobalObject(&M2D_g_stGameVersion, R3_g_p_fnCStringDestructor, M2D_g_a12_ucGameVersionRecord);
        M2D_g_bGameVersionRead = 1;
    }
    sprintf(szVersion, "\\z120:%s", R3_CString_GetNarrow(&M2D_g_stGameVersion, *R3_g_p_ulCStringDefaultTextEncoding));
    TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szVersion, 4.0f, 992.0f, M2D_C_xNoSize,
                                 M2D_C_ulColorVersion);
}

/* ==== Page des options vidéo ============================================================================
 * EN: ==== Video options page ================================================================================ */

/* Largeur et hauteur du texte en pour cent de la fenêtre de rendu courante
 * EN: Width and height of the text in percent of the current render window */
static void M2D_fn_vVideoTextSize(char *szText, MTH_tdxReal *p_xWidth, MTH_tdxReal *p_xHeight)
{
    GLD_tdstViewportAttributes *p_stVpt;

    TXT_fn_fComputePixelLengthOfString(szText, p_xWidth, p_xHeight);
    p_stVpt = TXT_g_p_stCurrentViewport;
    *p_xWidth = M2D_C_xPercent * (*p_xWidth / (MTH_tdxReal)p_stVpt->ulWidth);
    *p_xHeight = M2D_C_xPercent * (*p_xHeight / (MTH_tdxReal)p_stVpt->ulHeight);
}

/* Choix d'une ligne affiché en *p_xX (couleur du choix courant ou non)
 * EN: Choice of a line displayed at *p_xX (color of the current choice or not) */
static void M2D_fn_vDrawVideoChoice(const char *szText, MTH_tdxReal xX, MTH_tdxReal xY, ACP_tdxBool bCurrent)
{
    TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, (char *)szText, xX, xY, M2D_C_xNoSize,
                                 bCurrent ? M2D_C_ulColorTextSelected : M2D_C_ulColorUnselected);
}

/* Avance de l'abscisse de la largeur du texte (pour cent → millièmes)
 * EN: Advances the abscissa by the text width (percent → thousandths) */
static MTH_tdxReal M2D_fn_xAdvanceVideoChoice(char *szText, MTH_tdxReal xX, MTH_tdxReal *p_xWidth,
                                              MTH_tdxReal *p_xHeight)
{
    M2D_fn_vVideoTextSize(szText, p_xWidth, p_xHeight);
    return R3_FMA(M2D_C_xThousandthsPerPercent, *p_xWidth, xX);
}

/* 0x1c9c20 — page des options vidéo : chaque ligne (coupée en deux au premier espace si elle est longue), la
 * ligne sélectionnée sur le fond de sélection ; à droite, les choix de l'anticrénelage (arrêt, 2x, 4x) et de la
 * profondeur de couleur (16, 32 bits), le choix courant en couleur ; message si les options ont changé
 * EN: video options page: each line (cut in two at the first space if long), the
 * selected line on the selection background; on the right, the choices of antialiasing (off, 2x, 4x) and of
 * color depth (16, 32 bits), the current choice in color; message if the options have changed */
void fn_vDrawVideoOptionPage(void)
{
    char szLine[200];
    char szText[200];
    char szSelected[104];
    R3_CString stFirst, stSecond, stMessage;
    MTH_tdxReal xWidth, xHeight, xChoiceW, xChoiceH, xX, xLineX;
    double dX, dY;
    char *p_cSpace, *p_cEnd;
    ubiS32 lX, lShift;
    ubiU32 ulY, ulChoiceY, i;
    signed char cValue;

    lX = R3_FloatToS32(M2D_C_xThousandthsPerPercent * M2D_g_xPagePos);
    for (i = 0; i < M2D_g_a_stPages[M2D_g_lCurrentPage].ulNbLines; i++) {
        strcpy(szLine, M2D_g_a_stPages[M2D_g_lCurrentPage].a_szEntries[i]);
        lShift = 0;
        if (strlen(szLine) > M2D_C_lVideoSplitLength) {
            p_cSpace = strstr(szLine, " ");
            if (p_cSpace != NULL) {
                /* l'espace devient « \l » (retour à la ligne) : la fin de la ligne recule d'un caractère
                 * EN: the space becomes "\l" (line break): the end of the line moves back one character */
                for (p_cEnd = szLine + strlen(szLine) + 1; p_cEnd > p_cSpace + 1; p_cEnd--)
                    p_cEnd[0] = p_cEnd[-1];
                p_cSpace[0] = '\\';
                p_cSpace[1] = 'l';
                lShift = M2D_C_lVideoSplitShift;
            }
        }
        ulY = (ubiU32)(lShift + (ubiS32)i * M2D_C_lVideoLineSpacing + M2D_C_lVideoFirstLineY);
        if (i == M2D_g_ulCurrentGrad) {
            sprintf(szText, "%s", szLine);
            M2D_fn_vVideoTextSize(szText, &xWidth, &xHeight);
            (void)strstr(szText, "\\l");      /* résultat inutilisé, comme dans l'original
                                               * EN: result unused, as in the original */
            xLineX = (MTH_tdxReal)(lX - M2D_C_lVideoLineLeft);
            dX = M2D_C_dSpriteScale * xLineX;
            dY = M2D_C_dSpriteScale * (MTH_tdxReal)ulY;
            GLI_vDraw2DSpriteWithPercentAndUVs(TXT_g_p_stCurrentViewport, (float)(dX - xWidth - M2D_C_dSpriteMarginLeft),
                                               (float)(dY - M2D_C_dSpriteMarginTop),
                                               (float)(M2D_C_dSpriteMarginRight + (dX + xWidth)), (float)(dY + xHeight),
                                               M2D_C_xSelectionU1, M2D_C_xSelectionU2, M2D_C_xSelectionV1,
                                               M2D_C_xSelectionV2, M2D_g_p_stSelectionMaterial);
            /* alignement en tête de la ligne retiré : la ligne sélectionnée est toujours centrée
             * EN: alignment at the head of the line removed: the selected line is always centered */
            sprintf(szSelected, "\\jc\\z%d:%s", M2D_g_lSelectedTextSize,
                    szText + ((szText[0] == '\\' && szText[1] == 'j') ? 3 : 0));
            TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szSelected, xLineX, (MTH_tdxReal)ulY, M2D_C_xNoSize,
                                         M2D_C_ulColorTextSelected);
        } else {
            sprintf(szText, "\\jc\\z250:%s", szLine);
            TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szText, (MTH_tdxReal)(lX - M2D_C_lVideoLineLeft),
                                         (MTH_tdxReal)ulY, M2D_C_xNoSize, M2D_C_ulColorText);
        }

        /* choix, à droite de la ligne (sans le décalage d'une ligne coupée)
         * EN: choices, to the right of the line (without the offset of a cut line) */
        ulChoiceY = (ubiU32)((ubiS32)i * M2D_C_lVideoLineSpacing + M2D_C_lVideoFirstLineY);
        if (i == 0) {
            xX = (MTH_tdxReal)(lX + M2D_C_lVideoChoiceLeft);
            cValue = M2D_g_a_stPages[M2D_g_lCurrentPage].a_cValues[i];
            M2D_fn_vDrawVideoChoice(FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[M2D_C_lTextOff]), xX,
                                    (MTH_tdxReal)ulChoiceY, cValue == M2D_C_cAntiAliasingOff);
            xX = M2D_fn_xAdvanceVideoChoice(FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[M2D_C_lTextOff]), xX,
                                            &xChoiceW, &xChoiceH);
            TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, " - ", xX, (MTH_tdxReal)ulChoiceY, M2D_C_xNoSize,
                                         M2D_C_ulColorText);
            xX = M2D_fn_xAdvanceVideoChoice(" - ", xX, &xChoiceW, &xChoiceH);
            M2D_fn_vDrawVideoChoice("2x", xX, (MTH_tdxReal)ulChoiceY, cValue == M2D_C_cAntiAliasing2x);
            xX = M2D_fn_xAdvanceVideoChoice("2x", xX, &xChoiceW, &xChoiceH);
            TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, " - ", xX, (MTH_tdxReal)ulChoiceY, M2D_C_xNoSize,
                                         M2D_C_ulColorText);
            xX = M2D_fn_xAdvanceVideoChoice(" - ", xX, &xChoiceW, &xChoiceH);
            M2D_fn_vDrawVideoChoice("4x", xX, (MTH_tdxReal)ulChoiceY, cValue == M2D_C_cAntiAliasing4x);
        } else if (i == 1) {
            xX = (MTH_tdxReal)(lX + M2D_C_lVideoChoiceLeft);
            cValue = M2D_g_a_stPages[M2D_g_lCurrentPage].a_cValues[i];
            R3_GetLocalisedIndString(&stFirst, M2D_C_wMacTextTable, M2D_C_wMacText16Bits);
            M2D_fn_vDrawVideoChoice(R3_CString_GetISO_8859_1(&stFirst), xX, (MTH_tdxReal)ulChoiceY,
                                    cValue == M2D_C_cBitDepth16);
            xX = M2D_fn_xAdvanceVideoChoice((char *)R3_CString_GetISO_8859_1(&stFirst), xX, &xChoiceW, &xChoiceH);
            TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, " - ", xX, (MTH_tdxReal)ulChoiceY, M2D_C_xNoSize,
                                         M2D_C_ulColorText);
            xX = M2D_fn_xAdvanceVideoChoice(" - ", xX, &xChoiceW, &xChoiceH);
            R3_GetLocalisedIndString(&stSecond, M2D_C_wMacTextTable, M2D_C_wMacText32Bits);
            M2D_fn_vDrawVideoChoice(R3_CString_GetISO_8859_1(&stSecond), xX, (MTH_tdxReal)ulChoiceY,
                                    cValue == M2D_C_cBitDepth32);
            MAIN_fn_vDestroyCString(&stSecond);
            MAIN_fn_vDestroyCString(&stFirst);
        }
    }
    if (M2D_g_bVideoOptionsChanged != 0) {
        R3_GetLocalisedIndString(&stMessage, M2D_C_wMacTextTable, M2D_C_wMacTextOptionsChanged);
        sprintf(szText, "\\jc\\z120:%s", R3_CString_GetISO_8859_1(&stMessage));
        TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szText, (MTH_tdxReal)lX,
                                     (MTH_tdxReal)(ubiU32)((ubiS32)i * M2D_C_lVideoMessageSpacing
                                                           + M2D_C_lVideoFirstLineY),
                                     M2D_C_xNoSize, M2D_C_ulColorText);
        MAIN_fn_vDestroyCString(&stMessage);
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
ubiU8 M2D_g_a12_ucGameVersionRecord[12];   /* données+0x26f998 */
ubiU8 M2D_g_bGameVersionRead;   /* données+0x458c */
ubiS32 M2D_g_lPageMessage;   /* données+0x258c00 */
R3_CString M2D_g_stGameVersion;   /* données+0x26f988 */
#endif /* R3_NATIVE */
