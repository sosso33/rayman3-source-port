/*
 * m2d_display.c — module M2D (menu 2D) : dessin de la page courante selon son type (DrawCurrentPage).
 * Pages particulières : m2d_pages.c ; page « classique », choix marche / arrêt et oui / non : m2d_menu.c.
 * EN: m2d_display.c — M2D module (2D menu): drawing of the current page according to its type
 * (DrawCurrentPage).
 * Special pages: m2d_pages.c; "classic" page, on / off and yes / no choices: m2d_menu.c.
 */
#include "../platform/r3_port.h"
#include "m2d_pages.h"

/* Types de page (tdstMenuPage.lPageType, rôles supposés d'après le dessin)
 * EN: Page types (tdstMenuPage.lPageType, roles assumed from the drawing) */
#define M2D_C_lPageTypeSave 0                 /* saisie du nom de la sauvegarde | EN: entry of the save name */
#define M2D_C_lPageTypeLoad 1                 /* liste des sauvegardes | EN: list of saves */
#define M2D_C_lPageTypeLevel 2
#define M2D_C_lPageTypeKeys 5
#define M2D_C_lPageTypeOnOff 6                /* page classique avec un choix marche / arrêt par ligne
                                               * EN: classic page with an on / off choice per line */
#define M2D_C_lPageTypeAudio 8
#define M2D_C_lPageTypeVideo 9
#define M2D_C_lPageTypeList 10                /* liste défilante de lignes de texte
                                               * EN: scrolling list of text lines */
#define M2D_C_lPageTypeArcade 12
#define M2D_C_lPageTypeCinematics 13
#define M2D_C_lPageTypeBonus 14
#define M2D_C_lPageTypeAlbum 15
#define M2D_C_lPageTypeEndCode 16             /* code de fin de partie | EN: end-of-game code */
#define M2D_C_lPageTypeMessage 18             /* message seul (première ligne de la page)
                                               * EN: message only (first line of the page) */
#define M2D_C_lPageTypeMessage2 19
#define M2D_C_lPageTypeMessage3 20
#define M2D_C_lPageTypeQuestion 21            /* message et choix oui / non | EN: message and yes / no choice */
#define M2D_C_lPageTypeMessage4 22
#define M2D_C_lPageTypeMessage5 23
#define M2D_C_lPageTypeQuestion2 24
#define M2D_C_lPageTypeRecap 25

#define M2D_C_xThousandthsPerPercent 10.0f
#define M2D_C_xPercent 100.0f
#define M2D_C_xMessageY 400.0f
#define M2D_C_xQuestionYesNoY 510.0f
#define M2D_C_xOpaque 255.0f

extern struct GLI_tdstMaterial_ *M2D_g_p_stRectangleMaterial;
extern char M2D_g_szEndCode[];
extern ubiU32 M2D_g_a4_ulEndCodeInfo[4];
void fn_vDrawClassicPage(void);
void fn_vDrawOnOff(MTH_tdxReal xX, MTH_tdxReal xY, int bOn);
void fn_vDrawCenteredYesNo(MTH_tdxReal xX, MTH_tdxReal xY, int iChoice);
void fn_vDrawRecapPage(void);
void fn_vEncodeKey(ubiU8 *p_szCode, ubiU32 ulScore, ubiU32 ulNbCages, ubiU32 ulKey);
void fn_vDrawVideoOptionPage(void);
void fn_vDrawSavePage(void);
void fn_vDrawLevelPage(void);
void fn_vDrawKeyRedefinitionPage(void);
void fn_vDrawAudioOptionPage(void);
void fn_vDrawArcadePage(void);
void fn_vDrawCinematicPage(void);
void fn_vDrawXTraPage(void);
void fn_vDrawAlbumPage(void);

/* ---- Liste des sauvegardes ------------------------------------------------------------------------------
 * EN: ---- List of saves ------------------------------------------------------------------------------------ */

#define M2D_C_lTextSaveScore 59
#define M2D_C_lTextSaveCages 60
#define M2D_C_xSaveSelectionAlpha 128.0f
#define M2D_C_ulSaveSelectionColor 0x8000AA88u
#define M2D_C_xSaveSelectionLeft 25.0f         /* pour cent, de part et d'autre de M2D_g_xPagePos
                                                * EN: percent, on either side of M2D_g_xPagePos */
#define M2D_C_xSaveSelectionRight 23.0f
#define M2D_C_ulSaveFirstTop 31                /* pour cent | EN: percent */
#define M2D_C_ulSaveHeight 11
#define M2D_C_ulSaveStep 18
#define M2D_C_ulSaveFirstLineY 360             /* millièmes | EN: thousandths */
#define M2D_C_ulSaveSecondLineGap 50
#define M2D_C_ulSaveLineStep 180

/* Sauvegardes affichées (GAM_g_a_stSnapShotNames, fn_vInitLoadPage) : nom et date, puis score et cages ; la
 * sélectionnée sur un rectangle semi-transparent ; défilement
 * EN: Displayed saves (GAM_g_a_stSnapShotNames, fn_vInitLoadPage): name and date, then score and cages; the
 * selected one on a semi-transparent rectangle; scrolling */
static void M2D_fn_vDrawLoadPage(void)
{
    ubiU32 ulEntry = M2D_g_a_stPages[M2D_g_lCurrentPage].ulFirstEntry;
    tdstSnapShotName *p_stSave = &GAM_g_a_stSnapShotNames[ulEntry];
    ubiU32 ulLine = 0, ulTop = M2D_C_ulSaveFirstTop, ulY = M2D_C_ulSaveFirstLineY;
    char szLine[100];

    for (; ulEntry < M2D_g_a_stPages[M2D_g_lCurrentPage].ulFirstEntry + M2D_g_a_stPages[M2D_g_lCurrentPage].ulNbLines;
         ulEntry++, p_stSave++, ulLine++, ulTop += M2D_C_ulSaveStep, ulY += M2D_C_ulSaveLineStep) {
        ubiU32 ulBottom = ulTop + M2D_C_ulSaveHeight;
        char *szCages, *szScore;

        if (ulLine == M2D_g_ulCurrentGrad) {
            MTH_tdxReal xRight = M2D_C_xSaveSelectionRight + M2D_g_xPagePos;
            MTH_tdxReal xLeft = M2D_g_xPagePos - M2D_C_xSaveSelectionLeft;
            GLD_tdstViewportAttributes *p_stVpt;

            GLI_vSetGlobalAlpha(M2D_C_xSaveSelectionAlpha);
            p_stVpt = TXT_g_p_stCurrentViewport;
            GLI_vDraw2DRectangleWithColor(xLeft * (MTH_tdxReal)p_stVpt->ulWidth / M2D_C_xPercent,
                                          xRight * (MTH_tdxReal)p_stVpt->ulWidth / M2D_C_xPercent,
                                          (MTH_tdxReal)ulTop * (MTH_tdxReal)p_stVpt->ulHeight / M2D_C_xPercent,
                                          (MTH_tdxReal)ulBottom * (MTH_tdxReal)p_stVpt->ulHeight / M2D_C_xPercent,
                                          M2D_g_p_stRectangleMaterial, M2D_C_ulSaveSelectionColor);
            GLI_vSetGlobalAlpha(M2D_C_xOpaque);
        }
        sprintf(szLine, "\\jc%s - %s", p_stSave->szShortName, p_stSave->szFileName);
        TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szLine, M2D_C_xThousandthsPerPercent * M2D_g_xPagePos,
                                     (MTH_tdxReal)ulY, 0.0f, M2D_C_ulColorText);
        szCages = FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[M2D_C_lTextSaveCages]);
        szScore = FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[M2D_C_lTextSaveScore]);
        sprintf(szLine, "\\jc%s : %d - %s : %d", szScore, p_stSave->ulScore, szCages, p_stSave->ulNbCages);
        TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szLine, M2D_C_xThousandthsPerPercent * M2D_g_xPagePos,
                                     (MTH_tdxReal)(ulY + M2D_C_ulSaveSecondLineGap), 0.0f, M2D_C_ulColorText);
    }
    M2D_fn_vDrawScrollArrows();
}

/* ---- Code de fin de partie ------------------------------------------------------------------------------
 * EN: ---- End-of-game code --------------------------------------------------------------------------------- */

#define M2D_C_lTextEndCode 50
#define M2D_C_xEndCodeX 400.0f                 /* millièmes | EN: thousandths */
#define M2D_C_xEndCodeY 650.0f
#define M2D_C_xEndCodeAlpha 187.0f
#define M2D_C_ulEndCodeBackground 0xBB000000u

/* Code de fin de partie (calculé d'après le score total et les cages ; les « - » remplacés par « | ») sur un
 * rectangle semi-transparent, sous son titre
 * EN: End-of-game code (computed from the total score and the cages; "-" replaced by "|") on a
 * semi-transparent rectangle, under its title */
static void M2D_fn_vDrawEndCodePage(void)
{
    ubiU32 ulNbCages = fn_ulR3GetEnvNbCage(0);
    ubiU32 ulScore = fn_ulR3GetEnvScore(0);
    GLD_tdstViewportAttributes *p_stVpt;
    char szCode[40];                          /* 20 octets dans l'original : un code de plus de 16 caractères y déborde
                                               * EN: 20 bytes in the original: a code of more than 16 characters
                                               * overflows it */
    ubiU32 i;

    fn_vEncodeKey((ubiU8 *)M2D_g_szEndCode, ulScore, ulNbCages, M2D_g_a4_ulEndCodeInfo[3]);
    for (i = 0; i < strlen(M2D_g_szEndCode); i++)
        if (M2D_g_szEndCode[i] == '-')
            M2D_g_szEndCode[i] = '|';
    sprintf(szCode, "\\jc%s", M2D_g_szEndCode);
    TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport,
                                 FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[M2D_C_lTextEndCode]),
                                 M2D_C_xEndCodeX, M2D_C_xEndCodeX, 0.0f, M2D_C_ulColorText);
    GLI_vSetGlobalAlpha(M2D_C_xEndCodeAlpha);
    p_stVpt = TXT_g_p_stCurrentViewport;
    GLI_vDraw2DRectangleWithColor(25.0f * (MTH_tdxReal)p_stVpt->ulWidth / M2D_C_xPercent,
                                  55.0f * (MTH_tdxReal)p_stVpt->ulWidth / M2D_C_xPercent,
                                  60.0f * (MTH_tdxReal)p_stVpt->ulHeight / M2D_C_xPercent,
                                  66.0f * (MTH_tdxReal)p_stVpt->ulHeight / M2D_C_xPercent, M2D_g_p_stRectangleMaterial,
                                  M2D_C_ulEndCodeBackground);
    GLI_vSetGlobalAlpha(M2D_C_xOpaque);
    TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szCode, M2D_C_xEndCodeX, M2D_C_xEndCodeY, 0.0f,
                                 M2D_C_ulColorText);
}

/* ---- Autres pages --------------------------------------------------------------------------------------
 * EN: ---- Other pages --------------------------------------------------------------------------------------- */

#define M2D_C_xOnOffX 230.0f                   /* millièmes, à partir de 10 × M2D_g_xPagePos
                                                * EN: thousandths, from 10 × M2D_g_xPagePos */
#define M2D_C_xFirstLineYTitle 400.0f          /* comme fn_vDrawClassicPage | EN: like fn_vDrawClassicPage */
#define M2D_C_xLineSpacing 110.0f
#define M2D_C_xDoubleLineSpacing 140.0f

/* Page classique, et en face de chaque ligne le choix marche / arrêt de sa valeur
 * EN: Classic page, and facing each line the on / off choice of its value */
static void M2D_fn_vDrawOnOffPage(void)
{
    MTH_tdxReal xY = M2D_C_xFirstLineYTitle;
    ubiU32 i;

    fn_vDrawClassicPage();
    for (i = 0; i < M2D_g_a_stPages[M2D_g_lCurrentPage].ulNbLines; i++) {
        fn_vDrawOnOff(R3_FMA(M2D_C_xThousandthsPerPercent, M2D_g_xPagePos, M2D_C_xOnOffX), xY,
                      M2D_g_a_stPages[M2D_g_lCurrentPage].a_cValues[i]);
        if (strstr(M2D_g_a_stPages[M2D_g_lCurrentPage].a_szEntries[i], "\\l") != NULL)
            xY = xY + M2D_C_xDoubleLineSpacing;
        else
            xY = xY + M2D_C_xLineSpacing;
    }
}

/* Message : la première ligne de la page, centrée | EN: Message: the first line of the page, centered */
static void M2D_fn_vDrawMessage(void)
{
    char szLine[512];

    sprintf(szLine, "\\jc\\z200:%s", M2D_g_a_stPages[M2D_g_lCurrentPage].a_szEntries[0]);
    TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szLine, M2D_C_xThousandthsPerPercent * M2D_g_xPagePos,
                                 M2D_C_xMessageY, 0.0f, M2D_C_ulColorText);
}

#define M2D_C_ulListFirstLineY 400             /* millièmes | EN: thousandths */
#define M2D_C_ulListLineSpacing 110

/* Liste défilante : les lignes affichées de la page, la sélectionnée sur son fond ; abscisse arrondie à
 * l'entier
 * EN: Scrolling list: the displayed lines of the page, the selected one on its background; abscissa rounded to
 * an integer */
static void M2D_fn_vDrawListPage(void)
{
    tdstMenuPage *p_stPage = &M2D_g_a_stPages[M2D_g_lCurrentPage];
    ubiU32 ulEntry = p_stPage->ulFirstEntry;
    ubiU32 ulLine, ulY = M2D_C_ulListFirstLineY;
    char szLine[52];

    for (ulLine = 0; ulLine < M2D_g_a_stPages[M2D_g_lCurrentPage].ulNbLines; ulLine++, ulEntry++,
        ulY += M2D_C_ulListLineSpacing) {
        ubiS32 lX = R3_FloatToS32(M2D_C_xThousandthsPerPercent * M2D_g_xPagePos);

        p_stPage = &M2D_g_a_stPages[M2D_g_lCurrentPage];
        if (ulLine == M2D_g_ulCurrentGrad) {
            sprintf(szLine, "%s", p_stPage->a_szEntries[ulEntry]);
            M2D_fn_vDrawSelectedText(szLine, (MTH_tdxReal)lX, (MTH_tdxReal)ulY);
        } else {
            sprintf(szLine, "\\jc\\z250:%s", p_stPage->a_szEntries[ulEntry]);
            TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szLine, (MTH_tdxReal)lX, (MTH_tdxReal)ulY, 0.0f,
                                         M2D_C_ulColorText);
        }
    }
    M2D_fn_vDrawScrollArrows();
}

/* 0x1c5390 — dessine la page courante selon son type (page classique par défaut)
 * EN: draws the current page according to its type (classic page by default) */
void DrawCurrentPage(void)
{
    switch ((ubiU32)M2D_g_a_stPages[M2D_g_lCurrentPage].lPageType) {
    case M2D_C_lPageTypeSave:
        fn_vDrawSavePage();
        break;
    case M2D_C_lPageTypeLoad:
        M2D_fn_vDrawLoadPage();
        break;
    case M2D_C_lPageTypeLevel:
        fn_vDrawLevelPage();
        break;
    case M2D_C_lPageTypeKeys:
        fn_vDrawKeyRedefinitionPage();
        break;
    case M2D_C_lPageTypeOnOff:
        M2D_fn_vDrawOnOffPage();
        break;
    case M2D_C_lPageTypeAudio:
        fn_vDrawAudioOptionPage();
        break;
    case M2D_C_lPageTypeVideo:
        fn_vDrawVideoOptionPage();
        break;
    case M2D_C_lPageTypeList:
        M2D_fn_vDrawListPage();
        break;
    case M2D_C_lPageTypeArcade:
        fn_vDrawArcadePage();
        break;
    case M2D_C_lPageTypeCinematics:
        fn_vDrawCinematicPage();
        break;
    case M2D_C_lPageTypeBonus:
        fn_vDrawXTraPage();
        break;
    case M2D_C_lPageTypeAlbum:
        fn_vDrawAlbumPage();
        break;
    case M2D_C_lPageTypeEndCode:
        M2D_fn_vDrawEndCodePage();
        break;
    case M2D_C_lPageTypeMessage:
    case M2D_C_lPageTypeMessage2:
    case M2D_C_lPageTypeMessage3:
    case M2D_C_lPageTypeMessage4:
    case M2D_C_lPageTypeMessage5:
        M2D_fn_vDrawMessage();
        break;
    case M2D_C_lPageTypeQuestion:
    case M2D_C_lPageTypeQuestion2:
        M2D_fn_vDrawMessage();
        fn_vDrawCenteredYesNo(M2D_C_xThousandthsPerPercent * M2D_g_xPagePos, M2D_C_xQuestionYesNoY,
                              (int)M2D_g_ulCurrentGrad - 1);
        break;
    case M2D_C_lPageTypeRecap:
        fn_vDrawRecapPage();
        break;
    default:                                  /* 3, 4, 7, 11, 17 et au-delà de 25 | EN: 3, 4, 7, 11, 17 and above 25 */
        fn_vDrawClassicPage();
        break;
    }
}

/* ---- Titre de la page ----------------------------------------------------------------------------------
 * EN: ---- Page title ---------------------------------------------------------------------------------------- */

#define M2D_C_ulColorTitle 0xFFF8E0ACu
#define M2D_C_xTitleBorder 3.0f                /* pour cent | EN: percent */
#define M2D_C_xTitleTextY 100.0f               /* millièmes, à partir de 10 × M2D_g_xTitlePos
                                                * EN: thousandths, from 10 × M2D_g_xTitlePos */
#define M2D_C_xTitleLine2Y 160.0f
#define M2D_C_lTitleBoxX 35                    /* pour cent ; titre de deux lignes | EN: percent; two-line title */
#define M2D_C_lTitleBoxLine2X 40
#define M2D_C_lTitleBoxX1Line 37               /* titre d'une ligne | EN: one-line title */
#define M2D_C_xTitleBoxY 10.0f
#define M2D_C_xTitleBoxLine2Y 16.0f
#define M2D_C_lTitleMargin 13                  /* largeur ajoutée avant la moitié | EN: width added before halving */
#define M2D_C_lTitleFrameCenterLeft 35         /* le cadre va de 35 - moitié à 43 + moitié
                                                * EN: the frame goes from 35 - half to 43 + half */
#define M2D_C_lTitleFrameCenterRight 43
#define M2D_C_lTitleBottomMargin 4
#define M2D_C_lTitleTextX 390                  /* millièmes, moins dix fois la moitié
                                                * EN: thousandths, minus ten times the half */
#define M2D_C_lTitleLine2X 490
#define M2D_C_lTitleIconLeft 29                /* icône : de 29 + moitié à 39 + moitié
                                                * EN: icon: from 29 + half to 39 + half */
#define M2D_C_lTitleIconRight 39
#define M2D_C_xTitleIconHeight 13.0f

extern MTH_tdxReal M2D_g_xTitlePos;

/* Cadre du titre : de 35 - lHalfWidth à 43 + lHalfWidth, du haut M2D_g_xTitlePos au bas lBottom + 4
 * EN: Title frame: from 35 - lHalfWidth to 43 + lHalfWidth, from top M2D_g_xTitlePos to bottom lBottom + 4 */
static void M2D_fn_vDrawTitleFrame(ubiS32 lHalfWidth, ubiS32 lBottom)
{
    MTH_tdxReal xTop = M2D_g_xTitlePos;
    MTH_tdxReal xLeft = (MTH_tdxReal)(M2D_C_lTitleFrameCenterLeft - lHalfWidth);
    MTH_tdxReal xRight = (MTH_tdxReal)(lHalfWidth + M2D_C_lTitleFrameCenterRight);
    MTH_tdxReal xBottom = (MTH_tdxReal)(lBottom + M2D_C_lTitleBottomMargin);

    M2D_fn_vDrawFrame(xLeft, M2D_C_xTitleBorder + xLeft, xRight - M2D_C_xTitleBorder, xRight, xTop,
                      M2D_C_xTitleBorder + xTop, xBottom - M2D_C_xTitleBorder, xBottom);
}

/* 0x1c4a00 — titre de la page courante (une ligne, ou deux séparées par « \l ») dans un cadre ajusté à sa
 * largeur, et l'icône de la page à sa droite
 * EN: title of the current page (one line, or two separated by "\l") in a frame fitted to its
 * width, and the page icon to its right */
void DrawTitle(void)
{
    char szLine1[52], szLine2[52];
    ubiS32 lLeft1, lTop1, lRight1, lBottom1, lLeft2, lTop2, lRight2, lBottom2;
    ubiS32 lHalfWidth;
    char *p_szSecondLine;
    struct GLI_tdstMaterial_ *p_stIcon;

    if (strlen(M2D_g_a_stPages[M2D_g_lCurrentPage].szTitle) == 0)
        return;
    p_szSecondLine = strstr(M2D_g_a_stPages[M2D_g_lCurrentPage].szTitle, "\\l");
    if (p_szSecondLine != NULL) {
        strncpy(szLine2, M2D_g_a_stPages[M2D_g_lCurrentPage].szTitle,
                (R3_size_t)(p_szSecondLine - M2D_g_a_stPages[M2D_g_lCurrentPage].szTitle));
        szLine2[p_szSecondLine - M2D_g_a_stPages[M2D_g_lCurrentPage].szTitle] = 0;
        sprintf(szLine1, "\\jc\\z300:%s", szLine2);
        sprintf(szLine2, "\\jc\\z300:%s", p_szSecondLine + 2);
        TXT_GetBoundingBox2(TXT_g_p_stCurrentViewport, (ubiU8 *)szLine1, &lLeft1, &lTop1, &lRight1, &lBottom1,
                            M2D_C_lTitleBoxX, R3_FloatToS32(M2D_C_xTitleBoxY + M2D_g_xTitlePos));
        TXT_GetBoundingBox2(TXT_g_p_stCurrentViewport, (ubiU8 *)szLine2, &lLeft2, &lTop2, &lRight2, &lBottom2,
                            M2D_C_lTitleBoxLine2X, R3_FloatToS32(M2D_C_xTitleBoxLine2Y + M2D_g_xTitlePos));
        if (lRight1 - lLeft1 > lRight2 - lLeft2)
            lHalfWidth = (lRight1 - lLeft1 + M2D_C_lTitleMargin) / 2;
        else
            lHalfWidth = (lRight2 - lLeft2 + M2D_C_lTitleMargin) / 2;
        if (lLeft1 > lLeft2)
            lLeft1 = lLeft2;                  /* sans effet (sic) | EN: no effect (sic) */
        M2D_fn_vDrawTitleFrame(lHalfWidth, lBottom2);
        szLine1[2] = 'l';                     /* « \jc » devient « \jl » : aligné à gauche
                                               * EN: "\jc" becomes "\jl": left-aligned */
        szLine2[2] = 'l';
        TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szLine1,
                                     (MTH_tdxReal)(M2D_C_lTitleTextX - lHalfWidth * 10),
                                     R3_FMA(M2D_C_xThousandthsPerPercent, M2D_g_xTitlePos, M2D_C_xTitleTextY), 0.0f,
                                     M2D_C_ulColorTitle);
        TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szLine2,
                                     (MTH_tdxReal)(M2D_C_lTitleLine2X - lHalfWidth * 10),
                                     R3_FMA(M2D_C_xThousandthsPerPercent, M2D_g_xTitlePos, M2D_C_xTitleLine2Y), 0.0f,
                                     M2D_C_ulColorTitle);
    } else {
        sprintf(szLine2, "\\z300:%s", M2D_g_a_stPages[M2D_g_lCurrentPage].szTitle);
        TXT_GetBoundingBox2(TXT_g_p_stCurrentViewport, (ubiU8 *)szLine2, &lLeft1, &lTop1, &lRight1, &lBottom1,
                            M2D_C_lTitleBoxX1Line, R3_FloatToS32(M2D_C_xTitleBoxY + M2D_g_xTitlePos));
        lHalfWidth = (lRight1 - lLeft1 + M2D_C_lTitleMargin) / 2;
        M2D_fn_vDrawTitleFrame(lHalfWidth, lBottom1);
        TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szLine2,
                                     (MTH_tdxReal)(M2D_C_lTitleTextX - lHalfWidth * 10),
                                     R3_FMA(M2D_C_xThousandthsPerPercent, M2D_g_xTitlePos, M2D_C_xTitleTextY), 0.0f,
                                     M2D_C_ulColorTitle);
    }
    p_stIcon = M2D_g_a_stPages[M2D_g_lCurrentPage].p_stTitleIcon;
    if (p_stIcon != NULL)
        GLI_vDraw2DSpriteWithPercentAndUVs(TXT_g_p_stCurrentViewport, (MTH_tdxReal)(lHalfWidth + M2D_C_lTitleIconLeft),
                                           M2D_g_xTitlePos, (MTH_tdxReal)(lHalfWidth + M2D_C_lTitleIconRight),
                                           M2D_C_xTitleIconHeight + M2D_g_xTitlePos, 0.0f, 1.0f, 0.0f, 1.0f, p_stIcon);
}

/* ---- Affichage du menu (chaque trame) --------------------------------------------------------------------
 * EN: ---- Menu display (every frame) ------------------------------------------------------------------------ */

/* États de l'animation des pages (M2D_g_lPageAnimState) | EN: States of the page animation (M2D_g_lPageAnimState) */
#define M2D_C_lPageAnimNone 0
#define M2D_C_lPageAnimEnd 2                   /* sortie de la page (fn_vAnimeEndPage)
                                                * EN: page exit (fn_vAnimeEndPage) */
#define M2D_C_lPageAnimBegin 3                 /* entrée de la page (fn_vAnimeBeginPage)
                                                * EN: page entry (fn_vAnimeBeginPage) */
#define M2D_C_lPageAnimZoom 4                  /* agrandissement de la médaille (supposé)
                                                * EN: medal enlargement (assumed) */
#define M2D_C_lPageAnimShake 5                 /* tremblement de l'écran | EN: screen shake */
#define M2D_C_lPageAnimQuit 6                  /* confirmation de la sortie (texte anglais en dur)
                                                * EN: exit confirmation (hard-coded English text) */
#define M2D_C_lPageAnimAreYouSure 7
#define M2D_C_lPageAnimMessage 8               /* message et « valider » | EN: message and "confirm" */

#define M2D_C_lTextOk 58
#define M2D_C_lTextScrollFirst 119             /* textes défilants, un par fond tiré au hasard
                                                * EN: scrolling texts, one per randomly drawn background */
#define M2D_C_ulColorBlack 0xFF000000u
#define M2D_C_lZoomSteps 5
#define M2D_C_xShakeAmplitudeStart 5.0f
#define M2D_C_xShakeAmplitudeMin 0.5f
#define M2D_C_xShakeDamping 0.5f
#define M2D_C_lTextureOpBackground 2           /* GLI_Material_fn_lSetTextureOp (supposé)
                                                * EN: GLI_Material_fn_lSetTextureOp (assumed) */
#define M2D_C_lTextureOpForeground 3

extern struct GLI_tdstMaterial_ *M2D_g_p_stBackgroundMaterial;
extern char *M2D_g_szMessageText;
extern ubiS32 M2D_g_lPageAnimState;
extern ubiS32 M2D_g_lAlbumAnimStep;
extern MTH_tdxReal M2D_g_a3_xAlbumAnim[3];
extern MTH_tdxReal M2D_g_xShakeAmplitude;
extern signed char M2D_g_cShakeSign;
extern ubiU32 M2D_g_a_ulEnvMedalScore[];
extern ubiS32 M2D_g_lRandomBackground;
extern MTH_tdxReal M2D_g_xBackgroundScrollU;
extern MTH_tdxReal M2D_g_xBackgroundScrollV;
extern ubiS32 M2D_g_bForbidInGamePage;
extern ubiS32 M2D_g_bForbidBonusPage;
extern ubiS32 M2D_g_bForbidPreviousEnvironment;
extern ubiS32 M2D_g_bForbidNextEnvironment;
extern ubiS32 M2D_g_lPageStart;
extern ubiU32 M2D_g_bForbidExitFromMenu;
extern ubiS32 M2D_g_lSubMenuDepth;
extern ubiS32 M2D_g_bSpecialPageOpen;
void fn_vUpdateSelectedTextSize(void);
void fn_vManageMenu2D(void);
void fn_vAnimeBeginPage(void);
void fn_vAnimeEndPage(void);
void fn_vDrawAreYouSurePage(void);
void fn_vDrawGlobalInfo(void);
void fn_vDisplayScrollTextMenu2D(MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xWidth, char *szText, ubiU32 ulColor);
ubiS32 GLI_Material_fn_lSetTextureOp(struct GLI_tdstMaterial_ *p_stMat, ubiS32 lStage, ubiS32 lOp);
void GLI_vDraw2DSpriteAndRotateWithPercentAndUVs(GLD_tdstViewportAttributes *p_stVpt, float xX1, float xY1,
                                                 float xX2, float xY2, float xU1, float xU2, float xV1, float xV2,
                                                 float xAngle, struct GLI_tdstMaterial_ *p_stMaterial);

/* Sprite d'une page de niveau, de demi-taille 6 × M2D_g_a3_xAlbumAnim[2] autour de (M2D_g_a3_xAlbumAnim[0], [1]) :
 * médaille si le score de l'environnement dépasse son seuil, sinon son emplacement vide (supposé)
 * EN: Sprite of a level page, of half-size 6 × M2D_g_a3_xAlbumAnim[2] around (M2D_g_a3_xAlbumAnim[0], [1]):
 * medal if the environment's score exceeds its threshold, otherwise its empty slot (assumed) */
static void M2D_fn_vDrawLevelMedal(void)
{
    MTH_tdxReal xHalf;

    if (fn_ulR3GetEnvScore((ubiU32)(M2D_g_lCurrentPage + 1)) > M2D_g_a_ulEnvMedalScore[M2D_g_lCurrentPage]) {
        xHalf = 6.0f * M2D_g_a3_xAlbumAnim[2];
        GLI_vDraw2DSpriteWithPercentAndUVs(TXT_g_p_stCurrentViewport, M2D_g_a3_xAlbumAnim[0] - xHalf,
                                           M2D_g_a3_xAlbumAnim[1] - xHalf, M2D_g_a3_xAlbumAnim[0] + xHalf,
                                           M2D_g_a3_xAlbumAnim[1] + xHalf, 0.0f, 0.28f, 0.28f, 0.56f,
                                           M2D_g_p_stSelectionMaterial);
    } else {
        xHalf = 6.0f * M2D_g_a3_xAlbumAnim[2];
        GLI_vDraw2DSpriteWithPercentAndUVs(TXT_g_p_stCurrentViewport, M2D_g_a3_xAlbumAnim[0] - xHalf,
                                           M2D_g_a3_xAlbumAnim[1] - xHalf, M2D_g_a3_xAlbumAnim[0] + xHalf,
                                           M2D_g_a3_xAlbumAnim[1] + xHalf, 0.0f, 0.28f, 0.0f, 0.28f,
                                           M2D_g_p_stSelectionMaterial);
    }
}

/* Fond (ou premier plan) plein écran du menu | EN: Full-screen background (or foreground) of the menu */
static void M2D_fn_vDrawBackground(ubiS32 lTextureOp)
{
    GLI_Material_fn_lSetTextureOp(M2D_g_p_stBackgroundMaterial, 0, lTextureOp);
    GLI_vSetGlobalAlpha(M2D_C_xOpaque);
    GLI_vDraw2DSpriteWithPercentAndUVs(TXT_g_p_stCurrentViewport, 0.0f, 0.0f, M2D_C_xPercent, M2D_C_xPercent, 0.0f,
                                       1.0f, 0.0f, 1.0f, M2D_g_p_stBackgroundMaterial);
}

/* Animation de la page : entrée, sortie, agrandissement de la médaille puis tremblement de l'écran (décalage de la
 * fenêtre de rendu, amplitude divisée par deux et sens inversé à chaque trame)
 * EN: Page animation: entry, exit, medal enlargement then screen shake (offset of the
 * render window, amplitude halved and direction reversed every frame) */
static void M2D_fn_vAnimatePage(void)
{
    switch (M2D_g_lPageAnimState) {
    case M2D_C_lPageAnimBegin:
        fn_vAnimeBeginPage();
        break;
    case M2D_C_lPageAnimEnd:
        fn_vAnimeEndPage();
        break;
    case M2D_C_lPageAnimZoom: {
        ubiS32 lStep = M2D_g_lAlbumAnimStep;

        if ((MTH_tdxReal)lStep < (MTH_tdxReal)M2D_C_lZoomSteps) {
            M2D_g_lAlbumAnimStep = lStep + 1;
            M2D_g_a3_xAlbumAnim[0] = M2D_g_a3_xAlbumAnim[0] + 0.6f;
            M2D_g_a3_xAlbumAnim[1] = M2D_g_a3_xAlbumAnim[1] + 4.6f;
            M2D_g_a3_xAlbumAnim[2] = M2D_g_a3_xAlbumAnim[2] - 1.0f;
        } else {
            M2D_g_xShakeAmplitude = M2D_C_xShakeAmplitudeStart;
            M2D_g_lPageAnimState = M2D_C_lPageAnimShake;
            fn_vPlaySoundInGameMenu2D(0);
        }
        break;
    }
    case M2D_C_lPageAnimShake:
        TXT_g_p_stCurrentViewport->lLeft = R3_FloatToS32((MTH_tdxReal)M2D_g_cShakeSign * M2D_g_xShakeAmplitude);
        TXT_g_p_stCurrentViewport->lTop = R3_FloatToS32((MTH_tdxReal)M2D_g_cShakeSign * M2D_g_xShakeAmplitude);
        if (M2D_g_xShakeAmplitude < M2D_C_xShakeAmplitudeMin) {
            TXT_g_p_stCurrentViewport->lLeft = 0;
            TXT_g_p_stCurrentViewport->lTop = 0;
            M2D_g_lPageAnimState = M2D_C_lPageAnimNone;
        }
        {
            MTH_tdxReal xAmplitude = M2D_g_xShakeAmplitude;

            M2D_g_cShakeSign = (signed char)(M2D_g_cShakeSign - 2 * M2D_g_cShakeSign);
            M2D_g_xShakeAmplitude = -R3_FMS(xAmplitude, M2D_C_xShakeDamping, xAmplitude);
        }
        break;
    default:
        break;
    }
}

/* Message (M2D_g_szMessageText) sur un fond semi-transparent ajusté, et « valider » sélectionné ; même mise en page
 * que fn_vDrawAreYouSurePage
 * EN: Message (M2D_g_szMessageText) on a fitted semi-transparent background, and "confirm" selected; same
 * layout
 * as fn_vDrawAreYouSurePage */
static void M2D_fn_vDrawMessageBox(void)
{
    MTH_tdxReal xWidth, xHeight, xHalfWidth, xRight, xLeft, xBottom, xY;
    GLD_tdstViewportAttributes *p_stVpt;
    char szLine[52];

    TXT_fn_fComputePixelLengthOfString(M2D_g_szMessageText, &xWidth, &xHeight);
    p_stVpt = TXT_g_p_stCurrentViewport;
    xWidth = M2D_C_xPercent * (xWidth / (MTH_tdxReal)p_stVpt->ulWidth);
    xHalfWidth = R3_FMA(xWidth, 0.5f, 5.0f);
    xRight = 40.0f + xHalfWidth;
    xLeft = 40.0f - xHalfWidth;
    xHeight = M2D_C_xPercent * (xHeight / (MTH_tdxReal)p_stVpt->ulHeight);
    xBottom = 50.0f + xHeight;
    GLI_vSetGlobalAlpha(187.0f);
    p_stVpt = TXT_g_p_stCurrentViewport;
    GLI_vDraw2DRectangleWithColor(xLeft * (MTH_tdxReal)p_stVpt->ulWidth / M2D_C_xPercent,
                                  xRight * (MTH_tdxReal)p_stVpt->ulWidth / M2D_C_xPercent,
                                  30.0f * (MTH_tdxReal)p_stVpt->ulHeight / M2D_C_xPercent,
                                  xBottom * (MTH_tdxReal)p_stVpt->ulHeight / M2D_C_xPercent,
                                  M2D_g_p_stRectangleMaterial, 0xBB000000u);
    GLI_vSetGlobalAlpha(M2D_C_xOpaque);
    xY = M2D_C_xThousandthsPerPercent * ((50.0f + xHeight) - 5.0f);
    TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, M2D_g_szMessageText, 400.0f, 400.0f, 0.0f,
                                 M2D_C_ulColorText);
    sprintf(szLine, "%s", FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[M2D_C_lTextOk]));
    M2D_fn_vDrawSelectedText(szLine, 400.0f, xY);
}

/* Voyants du menu (sprites du fond de sélection) | EN: Menu indicator lights (sprites of the selection background) */
static void M2D_fn_vDrawIndicator(MTH_tdxReal xX1, MTH_tdxReal xY1, MTH_tdxReal xX2, MTH_tdxReal xY2, MTH_tdxReal xU1,
                                  MTH_tdxReal xU2, MTH_tdxReal xV1, MTH_tdxReal xV2)
{
    GLI_vDraw2DSpriteWithPercentAndUVs(TXT_g_p_stCurrentViewport, xX1, xY1, xX2, xY2, xU1, xU2, xV1, xV2,
                                       M2D_g_p_stSelectionMaterial);
}

/* 0x1c3ea0 — une trame du menu 2D dans la fenêtre p_stVpt : entrées (fn_vManageMenu2D), fond, animation, page
 * courante, boîtes de confirmation ou de message, médaille d'une page de niveau, titre, texte défilant, premier
 * plan, voyants, informations générales et décors tournants ; la page du récapitulatif est sur fond noir, sans le
 * reste
 * EN: one frame of the 2D menu in window p_stVpt: inputs (fn_vManageMenu2D), background, animation, current
 * page, confirmation or message boxes, medal of a level page, title, scrolling text, foreground,
 * indicator lights, general information and rotating decorations; the summary page is on a black
 * background,
 * without the rest */
void fn_vDisplayInGameMenu2D(GLD_tdstViewportAttributes *p_stVpt)
{
    TXT_g_p_stCurrentViewport = p_stVpt;
    fn_vUpdateSelectedTextSize();
    fn_vManageMenu2D();
    if (M2D_g_a_stPages[M2D_g_lCurrentPage].lPageType == M2D_C_lPageTypeRecap) {
        M2D_g_lPageAnimState = M2D_C_lPageAnimNone;
        GLI_vSetGlobalAlpha(M2D_C_xOpaque);
        GLI_vDraw2DRectangleWithColor(0.0f, (MTH_tdxReal)TXT_g_p_stCurrentViewport->ulWidth, 0.0f,
                                      (MTH_tdxReal)TXT_g_p_stCurrentViewport->ulHeight, NULL, M2D_C_ulColorBlack);
    } else {
        M2D_fn_vDrawBackground(M2D_C_lTextureOpBackground);
        M2D_fn_vAnimatePage();
    }
    DrawCurrentPage();
    if (M2D_g_a_stPages[M2D_g_lCurrentPage].lPageType != M2D_C_lPageTypeRecap) {
        if (M2D_g_lPageAnimState == M2D_C_lPageAnimAreYouSure)
            fn_vDrawAreYouSurePage();
        if (M2D_g_lPageAnimState == M2D_C_lPageAnimMessage)
            M2D_fn_vDrawMessageBox();
        if ((M2D_g_lPageAnimState == M2D_C_lPageAnimNone || M2D_g_lPageAnimState == M2D_C_lPageAnimShake) &&
            M2D_g_a_stPages[M2D_g_lCurrentPage].lPageType == M2D_C_lPageTypeLevel && M2D_g_p_stSelectionMaterial != NULL)
            M2D_fn_vDrawLevelMedal();
        DrawTitle();
        fn_vDisplayScrollTextMenu2D(744.0f, 159.0f, 180.0f,
                                    FON_fn_szGetTextPointerForHandle(
                                        M2D_g_a_lTextHandles[M2D_C_lTextScrollFirst + M2D_g_lRandomBackground]),
                                    M2D_C_ulColorBlack);
        M2D_fn_vDrawBackground(M2D_C_lTextureOpForeground);
        if (M2D_g_lPageAnimState == M2D_C_lPageAnimZoom && M2D_g_p_stSelectionMaterial != NULL)
            M2D_fn_vDrawLevelMedal();
        if (M2D_g_bForbidPreviousEnvironment != 0)
            M2D_fn_vDrawIndicator(6.64f, 46.09f, 13.47f, 53.51f, 0.83f, 0.98f, 0.43f, 0.53f);
        if (M2D_g_bForbidNextEnvironment != 0)
            M2D_fn_vDrawIndicator(65.0f, 49.7f, 72.85f, 58.2f, 0.68f, 0.8f, 0.44f, 0.54f);
        if (M2D_g_lCurrentPage == M2D_g_lPageStart || (M2D_g_bForbidExitFromMenu != 0 && M2D_g_lSubMenuDepth == -1))
            M2D_fn_vDrawIndicator(73.63f, 61.71f, 81.0f, 66.6f, 0.867f, 0.976f, 0.586f, 0.687f);
        if (M2D_g_bSpecialPageOpen != 0)
            M2D_fn_vDrawIndicator(73.04f, 69.92f, 82.0f, 74.6f, 0.867f, 0.976f, 0.586f, 0.687f);
        if (M2D_g_bForbidBonusPage != 0)
            M2D_fn_vDrawIndicator(73.82f, 78.12f, 77.34f, 82.81f, 0.867f, 0.976f, 0.586f, 0.687f);
        if (M2D_g_bForbidInGamePage != 0)
            M2D_fn_vDrawIndicator(73.43f, 85.93f, 76.95f, 90.62f, 0.867f, 0.976f, 0.586f, 0.687f);
        fn_vDrawGlobalInfo();
        if (M2D_g_p_stSelectionMaterial != NULL) {
            GLI_vDraw2DSpriteAndRotateWithPercentAndUVs(TXT_g_p_stCurrentViewport, 48.5f, 84.0f, 63.0f, 103.5f, 0.5f,
                                                        0.83f, 0.63f, 0.98f, M2D_g_xBackgroundScrollU,
                                                        M2D_g_p_stSelectionMaterial);
            GLI_vDraw2DSpriteAndRotateWithPercentAndUVs(TXT_g_p_stCurrentViewport, 37.9f, 84.6f, 49.4f, 98.4f, 0.22f,
                                                        0.49f, 0.75f, 0.99f, M2D_g_xBackgroundScrollV,
                                                        M2D_g_p_stSelectionMaterial);
            GLI_vDraw2DSpriteAndRotateWithPercentAndUVs(TXT_g_p_stCurrentViewport, 24.41f, 94.33f, 35.91f, 108.13f,
                                                        0.22f, 0.49f, 0.75f, 0.99f, M2D_g_xBackgroundScrollV,
                                                        M2D_g_p_stSelectionMaterial);
        }
    }
    if (M2D_g_lPageAnimState == M2D_C_lPageAnimQuit) {
        if (M2D_g_p_stSelectionMaterial != NULL)
            M2D_fn_vDrawIndicator(8.0f, 20.0f, 60.0f, 60.0f, 0.0f, 1.0f, 0.05f, 0.625f);
        TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, "\\jcDo you really want", 400.0f, 380.0f, 0.0f,
                                     M2D_C_ulColorText);
        TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, "\\jcto quit", 400.0f, 460.0f, 0.0f,
                                     M2D_C_ulColorText);
        if (M2D_g_a_stPages[M2D_g_lCurrentPage].lPageType == M2D_C_lPageTypeSave)
            TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, "\\jcand load a new game ?", 400.0f, 540.0f,
                                         0.0f, M2D_C_ulColorText);
        else if (M2D_g_a_stPages[M2D_g_lCurrentPage].lPageType == M2D_C_lPageTypeLevel)
            TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, "\\jcand revisit ?", 400.0f, 540.0f, 0.0f,
                                         M2D_C_ulColorText);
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
ubiU32 M2D_g_a_ulEnvMedalScore[9] = {0x5154u, 0xadd4u, 0x652cu, 0xe290u, 0xd8ccu, 0x6908u, 0x684cu, 0xaab4u, 0xbb80u};   /* données+0x126a8 */
signed char M2D_g_cShakeSign = 1;   /* données+0x12698 */
struct GLI_tdstMaterial_ *M2D_g_p_stBackgroundMaterial;   /* données+0x2572f0 */
struct GLI_tdstMaterial_ *M2D_g_p_stRectangleMaterial;   /* données+0x2572e8 */
char *M2D_g_szMessageText;   /* données+0x27087c */
MTH_tdxReal M2D_g_xShakeAmplitude = 0x1.4000000000000p+2f;   /* données+0x12694 */
#endif /* R3_NATIVE */
