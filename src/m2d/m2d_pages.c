/*
 * m2d_pages.c — module M2D (menu 2D) : pages particulières du menu (confirmation, album des photos, cinématiques,
 * bonus, arcade, niveau…), dessinées par DrawCurrentPage selon le type de la page.
 *
 * Coordonnées : les textes sont placés en millièmes de l'écran, les sprites en pour cent (d'où les facteurs 10 et
 * 0,1). La ligne sélectionnée est dessinée sur un fond (sprite du matériau M2D_g_p_stSelectionMaterial), centrée,
 * à la taille animée M2D_g_lSelectedTextSize.
 *
 * EN: m2d_pages.c — M2D module (2D menu): special menu pages (confirmation, photo album, cinematics,
 * bonus, arcade, level…), drawn by DrawCurrentPage according to the page type.
 *
 * Coordinates: texts are placed in thousandths of the screen, sprites in percent (hence the factors 10 and
 * 0.1). The selected line is drawn on a background (sprite of material M2D_g_p_stSelectionMaterial),
 * centered,
 * at the animated size M2D_g_lSelectedTextSize.
 */
#include "../platform/r3_port.h"
#include "m2d_pages.h"

#define M2D_C_xPercent 100.0f
#define M2D_C_xThousandthsPerPercent 10.0f     /* millièmes → pour cent : × 0,1 | EN: thousandths → percent: × 0.1 */
#define M2D_C_dPercentPerThousandth 0.1

/* Fond de la ligne sélectionnée : marges autour du texte (pour cent) et coordonnées dans la texture
 * EN: Background of the selected line: margins around the text (percent) and texture coordinates */
#define M2D_C_dSelectionMarginLeft 2.0
#define M2D_C_dSelectionMarginTop 7.0
#define M2D_C_dSelectionMarginRight 1.0
#define M2D_C_xSelectionU1 0.3f
#define M2D_C_xSelectionU2 0.64f
#define M2D_C_xSelectionV1 0.42f
#define M2D_C_xSelectionV2 0.56f

/* Flèches de défilement d'une liste (pour cent ; coordonnées dans la texture du fond de sélection)
 * EN: Scroll arrows of a list (percent; coordinates in the selection background texture) */
#define M2D_C_xArrowX1 37.0f
#define M2D_C_xArrowX2 42.0f
#define M2D_C_xArrowUpY1 26.0f
#define M2D_C_xArrowUpY2 30.0f
#define M2D_C_xArrowUpU1 0.31f
#define M2D_C_xArrowDownY1 79.0f
#define M2D_C_xArrowDownY2 83.0f
#define M2D_C_xArrowDownU1 0.3f
#define M2D_C_xArrowU2 0.41f
#define M2D_C_xArrowUpV1 0.12f
#define M2D_C_xArrowUpV2 0.19f
#define M2D_C_xArrowDownV1 0.007f
#define M2D_C_xArrowDownV2 0.086f

/* Listes (bonus, arcade) : première ligne et interligne (millièmes)
 * EN: Lists (bonus, arcade): first line and line spacing (thousandths) */
#define M2D_C_ulListFirstLineY 380
#define M2D_C_ulListLineSpacing 100

/* ---- Aides communes ------------------------------------------------------------------------------------
 * EN: ---- Common helpers ------------------------------------------------------------------------------------ */

/* Largeur et hauteur d'un texte en pour cent de la fenêtre de rendu courante
 * EN: Width and height of a text in percent of the current render window */
void M2D_fn_vTextSizeInPercent(char *szText, MTH_tdxReal *p_xWidth, MTH_tdxReal *p_xHeight)
{
    GLD_tdstViewportAttributes *p_stVpt;

    TXT_fn_fComputePixelLengthOfString(szText, p_xWidth, p_xHeight);
    p_stVpt = TXT_g_p_stCurrentViewport;
    *p_xWidth = M2D_C_xPercent * (*p_xWidth / (MTH_tdxReal)p_stVpt->ulWidth);
    *p_xHeight = M2D_C_xPercent * (*p_xHeight / (MTH_tdxReal)p_stVpt->ulHeight);
}

/* Ligne sélectionnée : fond, puis le texte centré en (xX, xY) à la taille animée (un alignement « \j? » en tête
 * du texte est retiré)
 * EN: Selected line: background, then the text centered at (xX, xY) at the animated size (a "\j?" alignment at
 * the
 * head of the text is removed) */
void M2D_fn_vDrawSelectedText(char *szText, MTH_tdxReal xX, MTH_tdxReal xY)
{
    char szSelected[100];
    MTH_tdxReal xWidth, xHeight;
    double dX, dY;

    M2D_fn_vTextSizeInPercent(szText, &xWidth, &xHeight);
    (void)strstr(szText, "\\l");              /* résultat inutilisé, comme dans l'original
                                               * EN: result unused, as in the original */
    dX = M2D_C_dPercentPerThousandth * xX;
    dY = M2D_C_dPercentPerThousandth * xY;
    GLI_vDraw2DSpriteWithPercentAndUVs(TXT_g_p_stCurrentViewport, (float)(dX - xWidth - M2D_C_dSelectionMarginLeft),
                                       (float)(dY - M2D_C_dSelectionMarginTop),
                                       (float)(M2D_C_dSelectionMarginRight + (dX + xWidth)), (float)(dY + xHeight),
                                       M2D_C_xSelectionU1, M2D_C_xSelectionU2, M2D_C_xSelectionV1,
                                       M2D_C_xSelectionV2, M2D_g_p_stSelectionMaterial);
    sprintf(szSelected, "\\jc\\z%d:%s", M2D_g_lSelectedTextSize,
            szText + ((szText[0] == '\\' && szText[1] == 'j') ? 3 : 0));
    TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szSelected, xX, xY, 0.0f, M2D_C_ulColorTextSelected);
}

/* Flèches de défilement d'une page dont toutes les lignes ne tiennent pas : vers le haut si la première ligne
 * n'est pas affichée, vers le bas si la dernière ne l'est pas
 * EN: Scroll arrows of a page whose lines do not all fit: up if the first line
 * is not displayed, down if the last one is not */
void M2D_fn_vDrawScrollArrows(void)
{
    tdstMenuPage *p_stPage = &M2D_g_a_stPages[M2D_g_lCurrentPage];

    if (p_stPage->ulNbEntries < p_stPage->ulNbLines)
        return;
    if (p_stPage->ulFirstEntry != 0)
        GLI_vDraw2DSpriteWithPercentAndUVs(TXT_g_p_stCurrentViewport, M2D_C_xArrowX1, M2D_C_xArrowUpY1,
                                           M2D_C_xArrowX2, M2D_C_xArrowUpY2, M2D_C_xArrowUpU1, M2D_C_xArrowU2,
                                           M2D_C_xArrowUpV1, M2D_C_xArrowUpV2, M2D_g_p_stSelectionMaterial);
    p_stPage = &M2D_g_a_stPages[M2D_g_lCurrentPage];
    if (p_stPage->ulFirstEntry + p_stPage->ulNbLines < p_stPage->ulNbEntries)
        GLI_vDraw2DSpriteWithPercentAndUVs(TXT_g_p_stCurrentViewport, M2D_C_xArrowX1, M2D_C_xArrowDownY1,
                                           M2D_C_xArrowX2, M2D_C_xArrowDownY2, M2D_C_xArrowDownU1, M2D_C_xArrowU2,
                                           M2D_C_xArrowDownV1, M2D_C_xArrowDownV2, M2D_g_p_stSelectionMaterial);
}

/* Ligne non sélectionnée centrée en (xX, xY) | EN: Unselected line centered at (xX, xY) */
static void M2D_fn_vDrawText(char *szText, MTH_tdxReal xX, MTH_tdxReal xY)
{
    char szLine[100];

    sprintf(szLine, "\\jc%s", szText);
    TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szLine, xX, xY, 0.0f, M2D_C_ulColorText);
}

/* Texte localisé lTextIndex du menu | EN: Localized text lTextIndex of the menu */
static char *M2D_fn_szText(ubiS32 lTextIndex)
{
    return FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[lTextIndex]);
}

/* ---- Confirmation (« oui » / « non ») -------------------------------------------------------------------
 * EN: ---- Confirmation ("yes" / "no") ----------------------------------------------------------------------- */

#define M2D_C_xAreYouSureAlpha 187.0f
#define M2D_C_xOpaque 255.0f
#define M2D_C_xAreYouSureCenterX 40.0f         /* pour cent | EN: percent */
#define M2D_C_xAreYouSureHalfWidthMargin 5.0f
#define M2D_C_xAreYouSureTop 30.0f
#define M2D_C_xAreYouSureMiddle 50.0f
#define M2D_C_xAreYouSureAnswerGap 5.0f
#define M2D_C_xAreYouSureQuestionPos 400.0f    /* millièmes | EN: thousandths */
#define M2D_C_xAreYouSureYesX 350.0f
#define M2D_C_xAreYouSureNoX 450.0f
#define M2D_C_ulAreYouSureBackground 0xBB000000u

extern char *M2D_g_szAreYouSureText;
extern struct GLI_tdstMaterial_ *M2D_g_p_stRectangleMaterial;
extern int M2D_g_iAreYouSure;

/* 0x1cb1b0 — boîte de confirmation : fond semi-transparent ajusté à la question, la question, puis « oui » et
 * « non », la réponse courante sélectionnée (M2D_g_iAreYouSure non nul : oui)
 * EN: confirmation box: semi-transparent background fitted to the question, the question, then "yes" and
 * "no", the current answer selected (M2D_g_iAreYouSure non-zero: yes) */
void fn_vDrawAreYouSurePage(void)
{
    MTH_tdxReal xWidth, xHeight, xHalfWidth, xRight, xLeft, xBottom, xY;
    GLD_tdstViewportAttributes *p_stVpt;
    char szLine[52];

    TXT_fn_fComputePixelLengthOfString(M2D_g_szAreYouSureText, &xWidth, &xHeight);
    p_stVpt = TXT_g_p_stCurrentViewport;
    xWidth = M2D_C_xPercent * (xWidth / (MTH_tdxReal)p_stVpt->ulWidth);
    xHalfWidth = R3_FMA(xWidth, 0.5f, M2D_C_xAreYouSureHalfWidthMargin);
    xRight = M2D_C_xAreYouSureCenterX + xHalfWidth;
    xLeft = M2D_C_xAreYouSureCenterX - xHalfWidth;
    xHeight = M2D_C_xPercent * (xHeight / (MTH_tdxReal)p_stVpt->ulHeight);
    xBottom = M2D_C_xAreYouSureMiddle + xHeight;
    GLI_vSetGlobalAlpha(M2D_C_xAreYouSureAlpha);
    p_stVpt = TXT_g_p_stCurrentViewport;
    GLI_vDraw2DRectangleWithColor(xLeft * (MTH_tdxReal)p_stVpt->ulWidth / M2D_C_xPercent,
                                  xRight * (MTH_tdxReal)p_stVpt->ulWidth / M2D_C_xPercent,
                                  M2D_C_xAreYouSureTop * (MTH_tdxReal)p_stVpt->ulHeight / M2D_C_xPercent,
                                  xBottom * (MTH_tdxReal)p_stVpt->ulHeight / M2D_C_xPercent,
                                  M2D_g_p_stRectangleMaterial, M2D_C_ulAreYouSureBackground);
    GLI_vSetGlobalAlpha(M2D_C_xOpaque);
    xY = M2D_C_xThousandthsPerPercent * ((M2D_C_xAreYouSureMiddle + xHeight) - M2D_C_xAreYouSureAnswerGap);
    TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, M2D_g_szAreYouSureText, M2D_C_xAreYouSureQuestionPos,
                                 M2D_C_xAreYouSureQuestionPos, 0.0f, M2D_C_ulColorText);
    if (M2D_g_iAreYouSure != 0) {
        sprintf(szLine, "%s", M2D_fn_szText(M2D_C_lTextYes));
        M2D_fn_vDrawSelectedText(szLine, M2D_C_xAreYouSureYesX, xY);
        M2D_fn_vDrawText(M2D_fn_szText(M2D_C_lTextNo), M2D_C_xAreYouSureNoX, xY);
    } else {
        M2D_fn_vDrawText(M2D_fn_szText(M2D_C_lTextYes), M2D_C_xAreYouSureYesX, xY);
        sprintf(szLine, "%s", M2D_fn_szText(M2D_C_lTextNo));
        M2D_fn_vDrawSelectedText(szLine, M2D_C_xAreYouSureNoX, xY);
    }
}

/* ---- Album des photos ----------------------------------------------------------------------------------
 * EN: ---- Photo album --------------------------------------------------------------------------------------- */

#define M2D_C_xAlbumScrollSpeed 2.0f
#define M2D_C_xAlbumPhotoLeft 17.3f            /* pour cent | EN: percent */
#define M2D_C_xAlbumPhotoWidth 44.7f
#define M2D_C_xAlbumPhotoRight 62.0f
#define M2D_C_xAlbumPhotoTop 30.4f
#define M2D_C_xAlbumPhotoBottom 75.1f
#define M2D_C_xAlbumPhotoV1 0.8333333f         /* 5/6 */
#define M2D_C_xAlbumPhotoV2 0.16666667f        /* 1/6 */

extern M2D_tdstAlbum M2D_g_stAlbum;
extern struct GLI_tdstMaterial_ *M2D_g_a_hAlbumSnapShots[2];
extern ubiS32 M2D_g_bAlbumReload;
extern MTH_tdxReal AGO_g_xFrameParam;
ubiS32 fn_lFindNextSnappedPicture(char *szPath, ubiS32 bStay);
ubiS32 fn_lFindPreviousSnappedPicture(char *szPath, ubiS32 bStay);
ACP_tdxBool GLI_bLoadSnapShotTexture(char *szFileName, struct GLI_tdstMaterial_ **p_p_stMaterial);
void fn_vNextSnapShot(void);
void fn_vPreviousSnapShot(void);

/* 0x1c6300 — album : flèches, rechargement de la photo courante à l'ouverture, défilement vers la photo suivante
 * (xScroll de 1 à 0) ou précédente (de 0 à 1), puis les deux photos côte à côte selon le défilement
 * EN: album: arrows, reload of the current photo on opening, scrolling to the next photo
 * (xScroll from 1 to 0) or previous one (from 0 to 1), then the two photos side by side according to the
 * scroll */
void fn_vDrawAlbumPage(void)
{
    MTH_tdxReal xScroll, xRest;

    GLI_vDraw2DSpriteWithPercentAndUVs(TXT_g_p_stCurrentViewport, 65.0f, 29.0f, 68.0f, 34.0f, 0.89f, 0.97f, 0.75f,
                                       0.85f, M2D_g_p_stSelectionMaterial);
    GLI_vDraw2DSpriteWithPercentAndUVs(TXT_g_p_stCurrentViewport, 12.0f, 29.0f, 15.0f, 34.0f, 0.89f, 0.97f, 0.875f,
                                       0.98f, M2D_g_p_stSelectionMaterial);
    if (M2D_g_bAlbumReload != 0) {
        M2D_g_stAlbum.bScrollToNext = 0;
        M2D_g_stAlbum.bScrollToPrevious = 0;
        M2D_g_stAlbum.lScrollCounter = 0;
        M2D_g_stAlbum.xScroll = 1.0f;
        M2D_g_bAlbumReload = 0;
        if (fn_lFindPreviousSnappedPicture(M2D_g_stAlbum.szPath, 1) != -1)
            GLI_bLoadSnapShotTexture(M2D_g_stAlbum.szPath, &M2D_g_a_hAlbumSnapShots[0]);
        else
            M2D_g_a_hAlbumSnapShots[0] = NULL;
    }
    if (M2D_g_stAlbum.bScrollToNext != 0) {
        M2D_g_stAlbum.xScroll = -R3_FMS(M2D_C_xAlbumScrollSpeed, AGO_g_xFrameParam, M2D_g_stAlbum.xScroll);
        if (!(M2D_g_stAlbum.xScroll > 0.0f)) {
            /* arrivé : la photo suivante passe en première place | EN: arrived: the next photo moves to first place */
            ubiS32 lCounter = M2D_g_stAlbum.lScrollCounter;
            struct GLI_tdstMaterial_ *p_stNext = M2D_g_a_hAlbumSnapShots[1];

            M2D_g_stAlbum.bScrollToNext = 0;
            M2D_g_stAlbum.xScroll = 1.0f;
            M2D_g_a_hAlbumSnapShots[1] = M2D_g_a_hAlbumSnapShots[0];
            M2D_g_a_hAlbumSnapShots[0] = p_stNext;
            M2D_g_stAlbum.lScrollCounter = lCounter - 1;
            if (lCounter - 1 > 0) {
                /* demandes en attente : la suivante (fn_vNextSnapShot, développée dans l'original)
                 * EN: pending requests: the next one (fn_vNextSnapShot, expanded in the original) */
                fn_vNextSnapShot();
                M2D_g_stAlbum.lScrollCounter--;
            }
        }
    }
    if (M2D_g_stAlbum.bScrollToPrevious != 0) {
        M2D_g_stAlbum.xScroll = R3_FMA(M2D_C_xAlbumScrollSpeed, AGO_g_xFrameParam, M2D_g_stAlbum.xScroll);
        if (!(M2D_g_stAlbum.xScroll < 1.0f)) {
            ubiS32 lCounter = M2D_g_stAlbum.lScrollCounter;

            M2D_g_stAlbum.bScrollToPrevious = 0;
            M2D_g_stAlbum.xScroll = 1.0f;
            M2D_g_stAlbum.lScrollCounter = lCounter + 1;
            if (lCounter + 1 < 0) {
                fn_vPreviousSnapShot();
                M2D_g_stAlbum.lScrollCounter++;
            }
        }
    }
    xScroll = M2D_g_stAlbum.xScroll;
    xRest = 1.0f - xScroll;
    if (M2D_g_a_hAlbumSnapShots[0] != NULL && xScroll != 0.0f)
        GLI_vDraw2DSpriteWithPercentAndUVs(TXT_g_p_stCurrentViewport, M2D_C_xAlbumPhotoLeft, M2D_C_xAlbumPhotoTop,
                                           R3_FMA(M2D_C_xAlbumPhotoWidth, xScroll, M2D_C_xAlbumPhotoLeft),
                                           M2D_C_xAlbumPhotoBottom, xRest, 1.0f, M2D_C_xAlbumPhotoV1,
                                           M2D_C_xAlbumPhotoV2, M2D_g_a_hAlbumSnapShots[0]);
    if (M2D_g_a_hAlbumSnapShots[1] != NULL && M2D_g_stAlbum.xScroll != 1.0f)
        GLI_vDraw2DSpriteWithPercentAndUVs(TXT_g_p_stCurrentViewport,
                                           R3_FMA(M2D_C_xAlbumPhotoWidth, M2D_g_stAlbum.xScroll, M2D_C_xAlbumPhotoLeft),
                                           M2D_C_xAlbumPhotoTop, M2D_C_xAlbumPhotoRight, M2D_C_xAlbumPhotoBottom, 0.0f,
                                           xRest, M2D_C_xAlbumPhotoV1, M2D_C_xAlbumPhotoV2,
                                           M2D_g_a_hAlbumSnapShots[1]);
}

/* ---- Cinématiques --------------------------------------------------------------------------------------
 * EN: ---- Cinematics ---------------------------------------------------------------------------------------- */

/* Grille des vignettes : la sélection est celle du clavier de saisie (M2D_g_lKeyboard…)
 * EN: Thumbnail grid: the selection is that of the entry keyboard (M2D_g_lKeyboard…) */
#define M2D_C_xThumbLeft 22.0f                 /* pour cent | EN: percent */
#define M2D_C_xThumbColumnStep 11.0f
#define M2D_C_xThumbWidth 10.0f                /* gauche de la colonne suivante moins l'écart d'une colonne
                                                * EN: left of the next column minus the gap of one column */
#define M2D_C_xThumbTop 28.0f
#define M2D_C_xThumbRowStep 17.0f
#define M2D_C_xThumbHeight 16.0f
#define M2D_C_xThumbBottomGap 1.5f
#define M2D_C_xThumbUVStep 0.33f               /* vignettes de 3 × 3 dans la texture
                                                * EN: 3 × 3 thumbnails in the texture */
#define M2D_C_xCineTitleX 120.0f               /* millièmes | EN: thousandths */
#define M2D_C_xCineTitleY 825.0f

extern ubiS32 M2D_g_lKeyboardNbRows;
extern ubiS32 M2D_g_lKeyboardNbColumns;
extern ubiS32 M2D_g_lKeyboardRow;
extern ubiS32 M2D_g_lKeyboardColumn;
extern ubiU8 M2D_g_ucNbCineOpen;
extern ubiS32 M2D_g_lFirstCineText;
extern struct GLI_tdstMaterial_ *M2D_g_p_stLockedThumbMaterial;
extern struct GLI_tdstMaterial_ *M2D_g_p_stCineThumbsMaterial;

/* 0x1c6ec0 — grille des cinématiques : vignette de chaque cinématique débloquée (sinon vignette verrouillée), la
 * sélection agrandie ; titre de la cinématique sélectionnée (ou texte « verrouillé »)
 * EN: cinematics grid: thumbnail of each unlocked cinematic (otherwise locked thumbnail), the
 * selection enlarged; title of the selected cinematic (or "locked" text) */
void fn_vDrawCinematicPage(void)
{
    ubiS32 lRow, lColumn, lIndex = 0;
    ubiS32 lCell;

    for (lRow = 0; lRow < M2D_g_lKeyboardNbRows; lRow++) {
        MTH_tdxReal xV1 = M2D_C_xThumbUVStep * (MTH_tdxReal)lRow;
        MTH_tdxReal xV2 = M2D_C_xThumbUVStep + xV1;
        MTH_tdxReal xY1 = M2D_C_xThumbTop + M2D_C_xThumbRowStep * (MTH_tdxReal)lRow;
        MTH_tdxReal xY2 = ((M2D_C_xThumbTop + M2D_C_xThumbHeight * (MTH_tdxReal)(lRow + 1)) + (MTH_tdxReal)lRow)
                          - M2D_C_xThumbBottomGap;

        for (lColumn = 0; lColumn < M2D_g_lKeyboardNbColumns; lColumn++, lIndex++) {
            ACP_tdxBool bSelected = 0;
            MTH_tdxReal xX1, xX2;

            if (lColumn == M2D_g_lKeyboardColumn && lRow == M2D_g_lKeyboardRow)
                bSelected = 1;
            xX1 = R3_FMA(M2D_C_xThumbColumnStep, (MTH_tdxReal)lColumn, M2D_C_xThumbLeft);
            xX2 = R3_FMA(M2D_C_xThumbWidth, (MTH_tdxReal)(lColumn + 1), M2D_C_xThumbLeft) + (MTH_tdxReal)lColumn;
            if (lIndex < M2D_g_ucNbCineOpen) {
                MTH_tdxReal xU1 = M2D_C_xThumbUVStep * (MTH_tdxReal)lColumn;

                if (bSelected)
                    fn_vDraw2DSelectedSpriteWithPercentAndUVs(TXT_g_p_stCurrentViewport, xX1, xY1, xX2, xY2, xU1,
                                                              M2D_C_xThumbUVStep + xU1, xV1, xV2,
                                                              M2D_g_p_stCineThumbsMaterial);
                else
                    GLI_vDraw2DSpriteWithPercentAndUVs(TXT_g_p_stCurrentViewport, xX1, xY1, xX2, xY2, xU1,
                                                       M2D_C_xThumbUVStep + xU1, xV1, xV2,
                                                       M2D_g_p_stCineThumbsMaterial);
            } else {
                if (bSelected)
                    fn_vDraw2DSelectedSpriteWithPercentAndUVs(TXT_g_p_stCurrentViewport, xX1, xY1, xX2, xY2, 0.5f,
                                                              1.0f, 0.0f, 0.5f, M2D_g_p_stLockedThumbMaterial);
                else
                    GLI_vDraw2DSpriteWithPercentAndUVs(TXT_g_p_stCurrentViewport, xX1, xY1, xX2, xY2, 0.5f, 1.0f,
                                                       0.0f, 0.5f, M2D_g_p_stLockedThumbMaterial);
            }
        }
    }
    lCell = M2D_g_lKeyboardColumn + M2D_g_lKeyboardNbColumns * M2D_g_lKeyboardRow;
    if (lCell < M2D_g_ucNbCineOpen)
        TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, M2D_fn_szText(M2D_g_lFirstCineText + lCell),
                                     M2D_C_xCineTitleX, M2D_C_xCineTitleY, 0.0f, M2D_C_ulColorText);
    else
        TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, M2D_fn_szText(M2D_C_lTextLocked),
                                     M2D_C_xCineTitleX, M2D_C_xCineTitleY, 0.0f, M2D_C_ulColorText);
}

/* ---- Bonus (XTra) et arcade ----------------------------------------------------------------------------
 * EN: ---- Bonus (XTra) and arcade --------------------------------------------------------------------------- */

#define M2D_C_lTextBonus 48
#define M2D_C_ucMaxBonus 9

extern ubiU8 M2D_g_ucNbBonusOpen;
extern char M2D_g_a_szBonusNumbers[][4];
extern ubiS32 M2D_g_lFirstArcadeText;

/* 0x1c6940 — liste des bonus (9 au plus) : « bonus <numéro> » pour chaque bonus débloqué, sinon texte
 * « verrouillé » ; défilement
 * EN: list of bonuses (9 at most): "bonus <number>" for each unlocked bonus, otherwise "locked"
 * text; scrolling */
void fn_vDrawXTraPage(void)
{
    ubiU32 ulNbOpen = M2D_g_ucNbBonusOpen;
    ubiU32 ulEntry = M2D_g_a_stPages[M2D_g_lCurrentPage].ulFirstEntry;
    ubiU32 ulLine = 0, ulY = M2D_C_ulListFirstLineY;
    char szLine[52];

    if (ulNbOpen > M2D_C_ucMaxBonus)
        ulNbOpen = M2D_C_ucMaxBonus;
    for (; ulEntry < M2D_g_a_stPages[M2D_g_lCurrentPage].ulFirstEntry + M2D_g_a_stPages[M2D_g_lCurrentPage].ulNbLines;
         ulEntry++, ulLine++, ulY += M2D_C_ulListLineSpacing) {
        if (ulEntry < ulNbOpen) {
            if (ulLine == M2D_g_ulCurrentGrad) {
                sprintf(szLine, "%s%s", M2D_fn_szText(M2D_C_lTextBonus), M2D_g_a_szBonusNumbers[ulEntry]);
                M2D_fn_vDrawSelectedText(szLine, M2D_C_xThousandthsPerPercent * M2D_g_xPagePos, (MTH_tdxReal)ulY);
            } else {
                sprintf(szLine, "\\jc%s%s", M2D_fn_szText(M2D_C_lTextBonus), M2D_g_a_szBonusNumbers[ulEntry]);
                TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szLine,
                                             M2D_C_xThousandthsPerPercent * M2D_g_xPagePos, (MTH_tdxReal)ulY, 0.0f,
                                             M2D_C_ulColorText);
            }
        } else if (ulLine == M2D_g_ulCurrentGrad) {
            char *szText = M2D_fn_szText(M2D_C_lTextLocked);

            M2D_fn_vDrawSelectedText(szText, M2D_C_xThousandthsPerPercent * M2D_g_xPagePos, (MTH_tdxReal)ulY);
        } else {
            M2D_fn_vDrawText(M2D_fn_szText(M2D_C_lTextLocked), M2D_C_xThousandthsPerPercent * M2D_g_xPagePos,
                             (MTH_tdxReal)ulY);
        }
    }
    M2D_fn_vDrawScrollArrows();
}

/* 0x1c7320 — liste des jeux d'arcade : le titre de chacun (débloqué avec les bonus), sinon texte « verrouillé » ;
 * défilement
 * EN: list of arcade games: the title of each (unlocked with the bonuses), otherwise "locked" text;
 * scrolling */
void fn_vDrawArcadePage(void)
{
    ubiU32 ulEntry = M2D_g_a_stPages[M2D_g_lCurrentPage].ulFirstEntry;
    ubiU32 ulLine = 0, ulY = M2D_C_ulListFirstLineY;

    for (; ulEntry < M2D_g_a_stPages[M2D_g_lCurrentPage].ulFirstEntry + M2D_g_a_stPages[M2D_g_lCurrentPage].ulNbLines;
         ulEntry++, ulLine++, ulY += M2D_C_ulListLineSpacing) {
        char *szText;

        if (ulEntry < M2D_g_ucNbBonusOpen)
            szText = M2D_fn_szText(M2D_g_lFirstArcadeText + (ubiS32)ulEntry);
        else
            szText = M2D_fn_szText(M2D_C_lTextLocked);
        if (ulLine == M2D_g_ulCurrentGrad)
            M2D_fn_vDrawSelectedText(szText, M2D_C_xThousandthsPerPercent * M2D_g_xPagePos, (MTH_tdxReal)ulY);
        else
            M2D_fn_vDrawText(szText, M2D_C_xThousandthsPerPercent * M2D_g_xPagePos, (MTH_tdxReal)ulY);
    }
    M2D_fn_vDrawScrollArrows();
}

/* ---- Niveau (environnement) ----------------------------------------------------------------------------
 * EN: ---- Level (environment) ------------------------------------------------------------------------------- */

#define M2D_C_lTextPlayNext 32                 /* (supposé : « continuer ») | EN: (assumed: "continue") */
#define M2D_C_lTextRevisit 31                  /* (supposé : « revisiter ») | EN: (assumed: "revisit") */
#define M2D_C_lTextScore 28
#define M2D_C_lTextCages 42
#define M2D_C_lTextEnvironment 29
#define M2D_C_xLevelButtonX 280.0f             /* millièmes | EN: thousandths */
#define M2D_C_xLevelButtonY 20.0f
#define M2D_C_xLevelInfoY 450.0f

extern ubiS32 M2D_g_lMaxEnvNumber;
extern ubiU32 M2D_g_ulEndOfGame;
extern ubiS32 M2D_g_bInRevisitMode;
extern ubiU32 M2D_g_a_ulEnvMaxCages[];

/* 0x1cb7b0 — page d'un environnement (page n : environnement n + 1) : bouton (continuer, ou revisiter le dernier
 * environnement atteint), cages libérées sur le total et score
 * EN: page of an environment (page n: environment n + 1): button (continue, or revisit the last
 * environment reached), cages freed out of the total and score */
void fn_vDrawLevelPage(void)
{
    char szLine[100];
    ubiS32 lEnv;
    ubiU32 ulScore, ulNbCages;
    char *szScore, *szCages;

    if (M2D_g_lCurrentPage != M2D_g_lMaxEnvNumber - 1 || M2D_g_ulEndOfGame != 0) {
        sprintf(szLine, "%s", M2D_fn_szText(M2D_C_lTextPlayNext));
        M2D_fn_vDrawSelectedText(szLine, M2D_C_xLevelButtonX,
                                 R3_FMA(M2D_C_xThousandthsPerPercent, M2D_g_xFramePos, M2D_C_xLevelButtonY));
    } else if (M2D_g_bInRevisitMode != 0) {
        sprintf(szLine, "%s", M2D_fn_szText(M2D_C_lTextRevisit));
        M2D_fn_vDrawSelectedText(szLine, M2D_C_xLevelButtonX,
                                 R3_FMA(M2D_C_xThousandthsPerPercent, M2D_g_xFramePos, M2D_C_xLevelButtonY));
    }
    lEnv = M2D_g_lCurrentPage + 1;
    ulScore = fn_ulR3GetEnvScore((ubiU32)lEnv);
    szScore = M2D_fn_szText(M2D_C_lTextScore);
    ulNbCages = fn_ulR3GetEnvNbCage((ubiU32)lEnv);
    szCages = M2D_fn_szText(M2D_C_lTextCages);
    sprintf(szLine, "\\jc\\z250:%s\\l\\l%s %d/%d\\l\\l%s\\l%d", M2D_fn_szText(M2D_C_lTextEnvironment), szCages,
            ulNbCages, M2D_g_a_ulEnvMaxCages[lEnv], szScore, ulScore);
    TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szLine, M2D_C_xThousandthsPerPercent * M2D_g_xPagePos,
                                 M2D_C_xLevelInfoY, 0.0f, M2D_C_ulColorText);
}

/* ---- Options audio --------------------------------------------------------------------------------------
 * EN: ---- Audio options -------------------------------------------------------------------------------------- */

#define M2D_C_ucNbGradBars 10
#define M2D_C_xGradBarsLeft 13.0f              /* pour cent, à partir de M2D_g_xPagePos
                                                * EN: percent, from M2D_g_xPagePos */
#define M2D_C_xGradBarStep 2.0f
#define M2D_C_xGradBarWidth 1.5f
#define M2D_C_ulColorGradOff 0xFF9597B0u

extern ubiU8 M2D_g_a_ucGrads[];
void fn_vDrawClassicPage(void);

/* Jauge d'un réglage : 10 barres, allumées jusqu'à la graduation ucGrad, entre les ordonnées xTop et xBottom (pour
 * cent)
 * EN: Gauge of a setting: 10 bars, lit up to notch ucGrad, between ordinates xTop and xBottom (percent) */
static void M2D_fn_vDrawGradBars(ubiU8 ucGrad, MTH_tdxReal xTop, MTH_tdxReal xBottom)
{
    MTH_tdxReal xLeft = M2D_C_xGradBarsLeft + M2D_g_xPagePos;
    ubiU8 i;

    for (i = 0; i < M2D_C_ucNbGradBars; i++) {
        GLD_tdstViewportAttributes *p_stVpt;
        MTH_tdxReal xX;

        GLI_vSetGlobalAlpha(M2D_C_xOpaque);
        p_stVpt = TXT_g_p_stCurrentViewport;
        xX = xLeft + M2D_C_xGradBarStep * (MTH_tdxReal)i;
        GLI_vDraw2DRectangleWithColor(xX * (MTH_tdxReal)p_stVpt->ulWidth / M2D_C_xPercent,
                                      (M2D_C_xGradBarWidth + xX) * (MTH_tdxReal)p_stVpt->ulWidth / M2D_C_xPercent,
                                      xTop * (MTH_tdxReal)p_stVpt->ulHeight / M2D_C_xPercent,
                                      xBottom * (MTH_tdxReal)p_stVpt->ulHeight / M2D_C_xPercent,
                                      M2D_g_p_stRectangleMaterial,
                                      i < ucGrad ? M2D_C_ulColorTextSelected : M2D_C_ulColorGradOff);
        GLI_vSetGlobalAlpha(M2D_C_xOpaque);
    }
}

/* 0x1c87d0 — options audio : page classique, puis la jauge des trois premiers réglages de volume
 * EN: audio options: classic page, then the gauge of the first three volume settings */
void fn_vDrawAudioOptionPage(void)
{
    fn_vDrawClassicPage();
    GLI_vSetGlobalAlpha(M2D_C_xOpaque);
    M2D_fn_vDrawGradBars(M2D_g_a_ucGrads[0], 36.0f, 40.0f);
    M2D_fn_vDrawGradBars(M2D_g_a_ucGrads[1], 47.0f, 51.0f);
    M2D_fn_vDrawGradBars(M2D_g_a_ucGrads[2], 58.0f, 62.0f);
}

/* ---- Redéfinition des touches ----------------------------------------------------------------------------
 * EN: ---- Key redefinition ------------------------------------------------------------------------------------ */

#define M2D_C_ulCursorBlinkTime 500            /* ms entre deux caractères du message d'attente
                                                * EN: ms between two characters of the waiting message */

typedef struct IPT_tdstEntryElement IPT_tdstEntryElement;
extern ubiU32 M2D_g_bWaitForKeyToRedef;
extern char *M2D_g_szWaitForKeyText;
extern ubiU32 M2D_g_ulWaitForKeyTextLength;
extern ubiU32 M2D_g_ulWaitForKeyTextTime;
IPT_tdstEntryElement *IPT_fn_hGetEntryActionHandleForOptions(char *szName);
char *fn_szGetStringOfKey(void *hEntry);

/* « nom : touche », « nom : bouton » ou « nom : touche / bouton » selon le type de la commande ; autre type : szLine
 * inchangée
 * EN: "name: key", "name: button" or "name: key / button" according to the command type; other type: szLine
 * unchanged */
static void M2D_fn_vKeyRedefLine(char *szLine, M2D_tdstKeyRedef *p_stKey)
{
    char *szPad;

    switch (p_stKey->eType) {
    case M2D_C_eKeyRedefKeyOnly:
        sprintf(szLine, "\\jc%s : %s", p_stKey->szName,
                fn_szGetStringOfKey(IPT_fn_hGetEntryActionHandleForOptions(p_stKey->szKeyAction)));
        break;
    case M2D_C_eKeyRedefPadOnly:
        sprintf(szLine, "\\jc%s : %s", p_stKey->szName,
                fn_szGetStringOfKey(IPT_fn_hGetEntryActionHandleForOptions(p_stKey->szPadAction)));
        break;
    case M2D_C_eKeyRedefBoth:
        szPad = fn_szGetStringOfKey(IPT_fn_hGetEntryActionHandleForOptions(p_stKey->szPadAction));
        sprintf(szLine, "\\jc%s : %s / %s", p_stKey->szName,
                fn_szGetStringOfKey(IPT_fn_hGetEntryActionHandleForOptions(p_stKey->szKeyAction)), szPad);
        break;
    default:
        break;
    }
}

/* 0x1c8dc0 — liste des commandes et de leurs touches ; sur la ligne sélectionnée, pendant l'attente d'une touche,
 * le message d'attente s'écrit caractère par caractère (un toutes les 500 ms, puis recommence) ; défilement
 * EN: list of commands and their keys; on the selected line, while waiting for a key,
 * the waiting message is written character by character (one every 500 ms, then starts over); scrolling */
void fn_vDrawKeyRedefinitionPage(void)
{
    /* non initialisée dans l'original : une commande d'un autre type reprend la ligne précédente (ou le contenu de
     * la pile pour la première) ; mise à zéro ici
     * EN: not initialized in the original: a command of another type takes over the previous line (or the stack
     * content for the first); zeroed here */
    char szLine[100] = { 0 };
    ubiU32 ulEntry = M2D_g_a_stPages[M2D_g_lCurrentPage].ulFirstEntry;
    ubiU32 ulLine = 0, ulY = M2D_C_ulListFirstLineY;

    for (; ulEntry < M2D_g_a_stPages[M2D_g_lCurrentPage].ulFirstEntry + M2D_g_a_stPages[M2D_g_lCurrentPage].ulNbLines;
         ulEntry++, ulLine++, ulY += M2D_C_ulListLineSpacing) {
        M2D_tdstKeyRedef *p_stKey = &M2D_g_a_stKeyRedef[ulEntry];

        if (ulLine == M2D_g_ulCurrentGrad) {
            if (M2D_g_bWaitForKeyToRedef != 0) {
                char szWait[12];

                strncpy(szWait, M2D_g_szWaitForKeyText, M2D_g_ulWaitForKeyTextLength);
                szWait[M2D_g_ulWaitForKeyTextLength] = 0;
                if (GAM_g_stEngineStructure.ulCurrentTimerCount - M2D_g_ulWaitForKeyTextTime > M2D_C_ulCursorBlinkTime) {
                    ubiU32 ulLength = (ubiU32)strlen(M2D_g_szWaitForKeyText);

                    M2D_g_ulWaitForKeyTextLength =
                        M2D_g_ulWaitForKeyTextLength == ulLength ? 0 : M2D_g_ulWaitForKeyTextLength + 1;
                    M2D_g_ulWaitForKeyTextTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
                }
                sprintf(szLine, "\\jc%s : %s", p_stKey->szName, szWait);
            } else {
                M2D_fn_vKeyRedefLine(szLine, p_stKey);
            }
            M2D_fn_vDrawSelectedText(szLine, M2D_C_xThousandthsPerPercent * M2D_g_xPagePos, (MTH_tdxReal)ulY);
        } else {
            M2D_fn_vKeyRedefLine(szLine, p_stKey);
            TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szLine,
                                         M2D_C_xThousandthsPerPercent * M2D_g_xPagePos, (MTH_tdxReal)ulY, 0.0f,
                                         M2D_C_ulColorText);
        }
    }
    M2D_fn_vDrawScrollArrows();
}

/* ---- Saisie du nom de la sauvegarde -------------------------------------------------------------------
 * EN: ---- Entry of the save name --------------------------------------------------------------------------- */

#define M2D_C_lTextKeyboardChars 39            /* caractères du clavier, ligne après ligne
                                                * EN: characters of the keyboard, line after line */
#define M2D_C_lTextNameLabel 40
#define M2D_C_lTextValidate 58
#define M2D_C_xNameY 250.0f                    /* millièmes | EN: thousandths */
#define M2D_C_xNameCharStep 49.0f
#define M2D_C_xKeyColumnStep 4.9f              /* pour cent | EN: percent */
#define M2D_C_lKeyFirstRowY 40                 /* pour cent ; ×10 : millièmes | EN: percent; ×10: thousandths */
#define M2D_C_lKeyRowStep 8
#define M2D_C_lValidateRowOffset 3
#define M2D_C_xValidateX 390.0f
/* Cadre du nom (pour cent) | EN: Name frame (percent) */
#define M2D_C_xFrameLeftMargin 5.0f
#define M2D_C_xFrameWidth 50.0f
#define M2D_C_xFrameBorder 3.0f
#define M2D_C_xFrameTop 16.0f
#define M2D_C_xFrameTopInner 19.0f
#define M2D_C_xFrameBottomInner 25.0f
#define M2D_C_xFrameBottom 28.0f

extern char M2D_g_szNameInput[];
extern ubiU8 M2D_g_ucNameMaxLength;

static void M2D_fn_vFramePiece(MTH_tdxReal xX1, MTH_tdxReal xY1, MTH_tdxReal xX2, MTH_tdxReal xY2, MTH_tdxReal xU1,
                               MTH_tdxReal xU2, MTH_tdxReal xV1, MTH_tdxReal xV2)
{
    GLI_vDraw2DSpriteWithPercentAndUVs(TXT_g_p_stCurrentViewport, xX1, xY1, xX2, xY2, xU1, xU2, xV1, xV2,
                                       M2D_g_p_stSelectionMaterial);
}

/* Cadre de 3 × 3 morceaux de la texture du fond de sélection (coins, bords, centre), délimité par les abscisses
 * xLeft < xLeftInner < xRightInner < xRight et les ordonnées xTop < xTopInner < xBottomInner < xBottom (pour cent)
 * EN: Frame of 3 × 3 pieces of the selection background texture (corners, edges, center), delimited by
 * abscissas
 * xLeft < xLeftInner < xRightInner < xRight and ordinates xTop < xTopInner < xBottomInner < xBottom
 * (percent) */
void M2D_fn_vDrawFrame(MTH_tdxReal xLeft, MTH_tdxReal xLeftInner, MTH_tdxReal xRightInner, MTH_tdxReal xRight,
                       MTH_tdxReal xTop, MTH_tdxReal xTopInner, MTH_tdxReal xBottomInner, MTH_tdxReal xBottom)
{
    M2D_fn_vFramePiece(xLeft, xTop, xLeftInner, xTopInner, 0.54f, 0.625f, 0.02f, 0.11f);
    M2D_fn_vFramePiece(xLeftInner, xTop, xRightInner, xTopInner, 0.625f, 0.88f, 0.02f, 0.11f);
    M2D_fn_vFramePiece(xRightInner, xTop, xRight, xTopInner, 0.88f, 0.968f, 0.02f, 0.11f);
    M2D_fn_vFramePiece(xLeft, xTopInner, xLeftInner, xBottomInner, 0.54f, 0.625f, 0.11f, 0.28f);
    M2D_fn_vFramePiece(xLeft, xBottomInner, xLeftInner, xBottom, 0.54f, 0.625f, 0.28f, 0.367f);
    M2D_fn_vFramePiece(xLeftInner, xBottomInner, xRightInner, xBottom, 0.63f, 0.88f, 0.28f, 0.367f);
    M2D_fn_vFramePiece(xRightInner, xBottomInner, xRight, xBottom, 0.88f, 0.968f, 0.28f, 0.367f);
    M2D_fn_vFramePiece(xRightInner, xTopInner, xRight, xBottomInner, 0.88f, 0.968f, 0.11f, 0.28f);
    M2D_fn_vFramePiece(xLeftInner, xTopInner, xRightInner, xBottomInner, 0.625f, 0.88f, 0.11f, 0.28f);
}

/* 0x1c7890 — saisie du nom : cadre, « nom : » puis les caractères saisis et des tirets jusqu'à la longueur
 * maximale (le curseur, ou le dernier caractère quand le nom est plein, sélectionné), le clavier (grille de
 * M2D_g_lKeyboardNbColumns caractères par ligne, la touche M2D_g_lKeyboardRow / Column sélectionnée) et, sous lui,
 * « valider » (sélectionné quand la sélection est sur la dernière ligne)
 * EN: name entry: frame, "name:" then the typed characters and dashes up to the maximum
 * length (the cursor, or the last character when the name is full, selected), the keyboard (grid of
 * M2D_g_lKeyboardNbColumns characters per line, key M2D_g_lKeyboardRow / Column selected) and, below it,
 * "confirm" (selected when the selection is on the last line) */
void fn_vDrawSavePage(void)
{
    char *szChars = M2D_fn_szText(M2D_C_lTextKeyboardChars);
    ubiS32 lNbChars = (ubiS32)strlen(szChars);
    ubiS32 lChar = 0, lRow = 0, lColumn, lY;
    MTH_tdxReal xLeft = M2D_g_xPagePos - M2D_C_xFrameLeftMargin;
    MTH_tdxReal xRight = M2D_C_xFrameWidth + M2D_g_xPagePos;
    MTH_tdxReal xLeftInner = M2D_C_xFrameBorder + xLeft;
    MTH_tdxReal xLabelWidth, xHeight;
    ubiU32 ulIndex;
    char szLine[52];

    M2D_fn_vDrawFrame(xLeft, xLeftInner, xRight - M2D_C_xFrameBorder, xRight, M2D_C_xFrameTop, M2D_C_xFrameTopInner,
                      M2D_C_xFrameBottomInner, M2D_C_xFrameBottom);

    /* « nom : », puis le nom saisi à sa suite | EN: "name:", then the typed name after it */
    sprintf(szLine, "\\z300:%s  ", M2D_fn_szText(M2D_C_lTextNameLabel));
    TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szLine, M2D_C_xThousandthsPerPercent * M2D_g_xPagePos,
                                 M2D_C_xNameY, 0.0f, M2D_C_ulColorText);
    M2D_fn_vTextSizeInPercent(szLine, &xLabelWidth, &xHeight);
    xLabelWidth = xLabelWidth * M2D_C_xThousandthsPerPercent;
    for (ulIndex = 0; ulIndex < strlen(M2D_g_szNameInput); ulIndex++) {
        MTH_tdxReal xX;

        if (ulIndex == (ubiU32)(M2D_g_ucNameMaxLength - 1)) {
            sprintf(szLine, "%c", (signed char)M2D_g_szNameInput[ulIndex]);
            xX = R3_FMA(M2D_C_xNameCharStep, (MTH_tdxReal)ulIndex,
                        R3_FMA(M2D_C_xThousandthsPerPercent, M2D_g_xPagePos, xLabelWidth));
            M2D_fn_vDrawSelectedText(szLine, xX, M2D_C_xNameY);
        } else {
            sprintf(szLine, "\\jc\\z300:%c", (signed char)M2D_g_szNameInput[ulIndex]);
            xX = R3_FMA(M2D_C_xNameCharStep, (MTH_tdxReal)ulIndex,
                        R3_FMA(M2D_C_xThousandthsPerPercent, M2D_g_xPagePos, xLabelWidth));
            TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szLine, xX, M2D_C_xNameY, 0.0f,
                                         M2D_C_ulColorText);
        }
    }
    for (ulIndex = (ubiU32)strlen(M2D_g_szNameInput); ulIndex < M2D_g_ucNameMaxLength; ulIndex++) {
        MTH_tdxReal xX;

        if (ulIndex == strlen(M2D_g_szNameInput)) {
            sprintf(szLine, "-");
            xX = R3_FMA(M2D_C_xNameCharStep, (MTH_tdxReal)ulIndex,
                        R3_FMA(M2D_C_xThousandthsPerPercent, M2D_g_xPagePos, xLabelWidth));
            M2D_fn_vDrawSelectedText(szLine, xX, M2D_C_xNameY);
        } else {
            sprintf(szLine, "\\jc\\z300:-");
            xX = R3_FMA(M2D_C_xNameCharStep, (MTH_tdxReal)ulIndex,
                        R3_FMA(M2D_C_xThousandthsPerPercent, M2D_g_xPagePos, xLabelWidth));
            TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szLine, xX, M2D_C_xNameY, 0.0f,
                                         M2D_C_ulColorText);
        }
    }

    /* la sélection ne dépasse pas le dernier caractère de l'avant-dernière ligne (la dernière : « valider »)
     * EN: the selection does not go past the last character of the second to last line (the last one: "confirm") */
    if (M2D_g_lKeyboardRow < M2D_g_lKeyboardNbRows - 1) {
        ubiS32 lRowStart = M2D_g_lKeyboardRow * M2D_g_lKeyboardNbColumns;

        if (!(M2D_g_lKeyboardColumn + lRowStart < lNbChars))
            M2D_g_lKeyboardColumn = lNbChars - lRowStart - 1;
    }

    /* clavier ; une ligne commencée est finie même au-delà de la fin de szChars (sic : caractères lus après le zéro
     * final quand leur nombre n'est pas un multiple de la largeur)
     * EN: keyboard; a started line is finished even past the end of szChars (sic: characters read after the final
     * zero when their number is not a multiple of the width) */
    lY = (M2D_C_lKeyRowStep * lRow + M2D_C_lKeyFirstRowY) * 10;
    for (; lChar < lNbChars; lRow++, lY += M2D_C_lKeyRowStep * 10) {
        char *p_cChar = &szChars[lChar];

        for (lColumn = 0; lColumn < M2D_g_lKeyboardNbColumns; lColumn++) {
            if (lColumn == M2D_g_lKeyboardColumn && lRow == M2D_g_lKeyboardRow) {
                sprintf(szLine, "%c", (signed char)*p_cChar);
                lChar++;
                p_cChar++;
                M2D_fn_vDrawSelectedText(szLine, M2D_C_xThousandthsPerPercent * R3_FMA(M2D_C_xKeyColumnStep,
                                                                                        (MTH_tdxReal)lColumn,
                                                                                        M2D_g_xPagePos),
                                         (MTH_tdxReal)lY);
            } else {
                sprintf(szLine, "\\jc\\z300:%c", (signed char)*p_cChar);
                lChar++;
                p_cChar++;
                TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szLine,
                                             M2D_C_xThousandthsPerPercent * R3_FMA(M2D_C_xKeyColumnStep,
                                                                                   (MTH_tdxReal)lColumn,
                                                                                   M2D_g_xPagePos),
                                             (MTH_tdxReal)lY, 0.0f, M2D_C_ulColorText);
            }
        }
    }

    /* « valider » | EN: "confirm" */
    lY = (M2D_C_lKeyRowStep * lRow + M2D_C_lKeyFirstRowY + M2D_C_lValidateRowOffset) * 10;
    if (M2D_g_lKeyboardRow < M2D_g_lKeyboardNbRows - 1) {
        sprintf(szLine, "\\jc\\z300:%s", M2D_fn_szText(M2D_C_lTextValidate));
        TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szLine, M2D_C_xValidateX, (MTH_tdxReal)lY, 0.0f,
                                     M2D_C_ulColorText);
    } else {
        sprintf(szLine, "%s", M2D_fn_szText(M2D_C_lTextValidate));
        M2D_fn_vDrawSelectedText(szLine, M2D_C_xValidateX, (MTH_tdxReal)lY);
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
char M2D_g_a_szBonusNumbers[11][4] = {{49, 51, 52, 0, 50, 49, 57, 0, 53, 48, 50}, {0, 51, 49, 50, 0, 49, 48, 48, 0, 50, 55}, {51, 0, 51, 50, 49, 0, 52, 48, 56, 0, 48}, {54, 57, 0, 53, 48, 51, 0, 49, 54, 57, 0}};   /* données+0x12668 */
ubiU32 M2D_g_a_ulEnvMaxCages[10] = {0x3cu, 0, 0xau, 0x9u, 0x9u, 0xcu, 0, 0x3u, 0x7u, 0xau};   /* données+0x12610 */
ubiS32 M2D_g_bAlbumReload;   /* données+0x26f9a8 */
ubiS32 M2D_g_lFirstArcadeText;   /* données+0x2587a0 */
ubiS32 M2D_g_lFirstCineText;   /* données+0x2587a4 */
struct GLI_tdstMaterial_ *M2D_g_p_stCineThumbsMaterial;   /* données+0x2572e4 */
struct GLI_tdstMaterial_ *M2D_g_p_stLockedThumbMaterial;   /* données+0x2572e0 */
char *M2D_g_szWaitForKeyText = (void *)"..." /* chaîne de la section de code, code+0x29d45c */;   /* données+0x12640 */
ubiU32 M2D_g_ulWaitForKeyTextLength;   /* données+0x26fe0c */
ubiU32 M2D_g_ulWaitForKeyTextTime;   /* données+0x26fe08 */
#endif /* R3_NATIVE */
