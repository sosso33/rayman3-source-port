/*
 * m2d_menu.c — module M2D (menu 2D) : ouvertures particulières du menu (photo, récapitulatif de fin de partie),
 * choix « oui / non » et « marche / arrêt », texte défilant.
 * Types et globales partagés avec src/ai_engine (menu2d.c, menu2d_anim.c) ; globales propres : src/m2d/globals.tsv.
 *
 * EN: m2d_menu.c — M2D module (2D menu): special menu openings (photo, end-of-game summary),
 * "yes / no" and "on / off" choices, scrolling text.
 * Types and globals shared with src/ai_engine (menu2d.c, menu2d_anim.c); own globals: src/m2d/globals.tsv.
 */
#include "../ai_engine/ai_engine.h"
#include "../txt/txt.h"
#include "../tmr/tmr.h"
#include "../platform/r3_port.h"

/* Contextes du menu (M2D_g_lMenuContext) | EN: Menu contexts (M2D_g_lMenuContext) */
#define M2D_C_lMenuContextPicture 2           /* image de fond chargée (photo) | EN: loaded background image (photo) */
#define M2D_C_lMenuContextEndOfGame 4         /* récapitulatif de fin de partie (supposé)
                                               * EN: end-of-game summary (assumed) */
#define M2D_C_lPageAnimBegin 3
#define M2D_C_ulLineInGame2 2                 /* ligne dégrisée à chaque ouverture
                                               * EN: line un-grayed on each opening */
#define M2D_C_lRandMax 32767
#define M2D_C_lNbBackgrounds 5
#define M2D_C_xPageTargetPosPhoto 18.0f
#define M2D_C_xPageTargetPosRecap 39.0f

/* Clavier de saisie du nom de la photo | EN: Keyboard for entering the photo name */
#define M2D_C_lPhotoKeyboardColumns 10
#define M2D_C_lPhotoKeyboardRows 5
#define M2D_C_lPhotoKeyboardColumn 6
#define M2D_C_lPhotoKeyboardRow 4
#define M2D_C_ucPhotoNameMaxLength 7
#define M2D_C_lNameInputSize 10

/* Textes (indices dans M2D_g_a_lTextHandles) | EN: Texts (indices into M2D_g_a_lTextHandles) */
#define M2D_C_lTextOn 68
#define M2D_C_lTextOff 69
#define M2D_C_lTextYes 82
#define M2D_C_lTextNo 83

/* Couleurs des choix (0xAARRGGBB) | EN: Colors of the choices (0xAARRGGBB) */
#define M2D_C_ulColorSelected 0xFFFFDA00u
#define M2D_C_ulColorSeparator 0xFFF5E9CFu
#define M2D_C_ulColorUnselected 0xFF003264u

#define M2D_C_xPercent 100.0f
#define M2D_C_xChoiceSpacing 10.0f            /* largeurs en pour cent, positions en millièmes (supposé)
                                               * EN: widths in percent, positions in thousandths (assumed) */
#define M2D_C_xYesNoGap 3.0f
#define M2D_C_xYesNoMargin 6.0f
#define M2D_C_xYesNoHalf 5.0f

/* Texte défilant | EN: Scrolling text */
#define M2D_C_xScrollMaxStep 1.0
#define M2D_C_dScrollTimeFactor 100.0
#define M2D_C_dMicroseconds 1000000.0
#define M2D_C_xScrollThreshold 20.0f          /* au-delà, le premier caractère sort du cadre
                                               * EN: beyond this, the first character leaves the frame */

extern ubiS32 M2D_g_lCurrentPage;
extern ubiU32 M2D_g_ulCurrentGrad;
extern ubiS32 M2D_g_lMenuContext;
extern ubiS32 M2D_g_lPageInGame;
extern ubiS32 M2D_g_lPagePhoto;
extern ubiS32 M2D_g_lPageEndOfGameRecap;
extern ubiS32 M2D_g_bForbidInGamePage;
extern ubiS32 M2D_g_bForbidBonusPage;
extern ubiS32 M2D_g_bForbidPreviousEnvironment;
extern ubiS32 M2D_g_bForbidNextEnvironment;
extern ubiS32 M2D_g_bInGameMenuActive;
extern ubiS32 M2D_g_lPageAnimState;
extern ubiS32 M2D_g_lSubMenuDepth;
extern ubiU32 M2D_g_bWaitForKeyToRedef;
extern ubiS32 M2D_g_lRandomBackground;
extern ubiS32 M2D_g_lNameCursor;
extern ubiS32 M2D_g_lKeyboardRow;
extern ubiS32 M2D_g_lKeyboardColumn;
extern ubiS32 M2D_g_lKeyboardNbColumns;
extern ubiS32 M2D_g_lKeyboardNbRows;
extern ubiU8 M2D_g_ucNameMaxLength;
extern char M2D_g_szNameInput[];
extern char M2D_g_szPlayerGameName[];
extern MTH_tdxReal M2D_g_xPageTargetPos;
extern MTH_tdxReal M2D_g_xPagePos;
extern ubiS32 M2D_g_a_lTextHandles[];
extern MTH_tdxReal M2D_g_xScrollTextPos;
extern ubiU32 M2D_g_ulScrollTextOffset;
extern _stTimerCount M2D_g_stScrollTextLastCount;
extern ubiS16 M2D_g_wScrollTextTimer;
extern MTH_tdxReal M2D_g_xScrollTextSpeed;
extern GLD_tdstViewportAttributes *TXT_g_p_stCurrentViewport;
extern ubiS32 M2D_g_lSelectedTextSize;
extern struct GLI_tdstMaterial_ *M2D_g_p_stSelectionMaterial;

/* Fonctions d'autres modules | EN: Functions from other modules */
void IPT_fn_vReadInput(ubiU32 ulTime);
ACP_tdxBool GAM_fn_bGetSnapShotName(char *szBase, char *szName);
char *FON_fn_szGetTextPointerForHandle(ubiS32 hText);
void GLI_vDraw2DSpriteWithPercentAndUVs(GLD_tdstViewportAttributes *p_stVpt, float xX1, float xY1, float xX2,
                                        float xY2, float xU1, float xU2, float xV1, float xV2,
                                        struct GLI_tdstMaterial_ *p_stMaterial);

/* Début commun des ouvertures du menu (comme fn_vOpenMenuCommon de src/ai_engine/menu2d.c) : drapeaux de
 * démarrage, contexte, page, ligne dégrisée, horloge du moteur mise de côté, deux lectures des entrées, fond tiré au
 * hasard, sons du menu sans pause du jeu
 * EN: Common start of the menu openings (like fn_vOpenMenuCommon of src/ai_engine/menu2d.c): startup
 * flags, context, page, grayed line, engine clock set aside, two input reads, randomly drawn
 * background, menu sounds without pausing the game */
static void M2D_fn_vOpenSpecialMenu(ubiS32 lContext, ubiS32 lPage)
{
    M2D_g_bForbidNextEnvironment = 1;
    M2D_g_bForbidPreviousEnvironment = 1;
    M2D_g_bForbidBonusPage = 1;
    M2D_g_bForbidInGamePage = 1;
    M2D_g_lMenuContext = lContext;
    M2D_g_lCurrentPage = lPage;
    M2D_g_a_stPages[M2D_g_lPageInGame].a_cGrayed[M2D_C_ulLineInGame2] = 0;
    if (GAM_g_stEngineStructure.bEngineFrozen == 0) {
        fn_vSaveEngineClock();
        GAM_g_stEngineStructure.bEngineFrozen = 1;
    }
    M2D_g_bInGameMenuActive = 1;
    M2D_g_lPageAnimState = M2D_C_lPageAnimBegin;
    M2D_g_lSubMenuDepth = -1;
    GAM_g_stEngineStructure.ulCurrentTimerCount++;
    IPT_fn_vReadInput(GAM_g_stEngineStructure.ulCurrentTimerCount);
    GAM_g_stEngineStructure.ulCurrentTimerCount++;
    IPT_fn_vReadInput(GAM_g_stEngineStructure.ulCurrentTimerCount);
    M2D_g_ulCurrentGrad = 0;
    M2D_g_bWaitForKeyToRedef = 0;
    M2D_g_lRandomBackground = rand() * M2D_C_lNbBackgrounds / M2D_C_lRandMax;
    fn_vInitSoundInGameMenu2D(0);
}

/* 0x1c2820 — ouvre le menu de la photo : saisie de son nom, proposé d'après le nom de la partie
 * EN: opens the photo menu: entry of its name, suggested from the game's name */
void ActivateInGameMenu2DPhoto(void)
{
    ubiS32 i;

    M2D_fn_vOpenSpecialMenu(M2D_C_lMenuContextPicture, M2D_g_lPagePhoto);
    for (i = 0; i < M2D_C_lNameInputSize; i++)
        M2D_g_szNameInput[i] = 0;
    M2D_g_lKeyboardNbColumns = M2D_C_lPhotoKeyboardColumns;
    M2D_g_xPagePos = M2D_C_xPageTargetPosPhoto;
    M2D_g_lKeyboardNbRows = M2D_C_lPhotoKeyboardRows;
    M2D_g_lKeyboardColumn = M2D_C_lPhotoKeyboardColumn;
    M2D_g_lKeyboardRow = M2D_C_lPhotoKeyboardRow;
    M2D_g_lNameCursor = 0;
    M2D_g_ucNameMaxLength = M2D_C_ucPhotoNameMaxLength;
    M2D_g_xPageTargetPos = M2D_C_xPageTargetPosPhoto;
    if (GAM_fn_bGetSnapShotName(M2D_g_szPlayerGameName, M2D_g_szNameInput) == 0)
        strcpy(M2D_g_szNameInput, "");
    M2D_g_lNameCursor = (ubiS32)strlen(M2D_g_szNameInput);
}

/* 0x1c2a40 — ouvre le menu sur la page du récapitulatif de fin de partie
 * EN: opens the menu on the end-of-game summary page */
void M2D_fn_vDisplayEndOfGameRecapPage(void)
{
    M2D_fn_vOpenSpecialMenu(M2D_C_lMenuContextEndOfGame, M2D_g_lPageEndOfGameRecap);
    M2D_g_lNameCursor = 0;
    M2D_g_xPageTargetPos = M2D_C_xPageTargetPosRecap;
    M2D_g_xPagePos = M2D_C_xPageTargetPosRecap;
}

/* Largeur d'un texte en pour cent de la largeur de la fenêtre de rendu courante
 * EN: Width of a text in percent of the current render window width */
static MTH_tdxReal M2D_fn_xTextWidth(char *szText)
{
    MTH_tdxReal xWidth, xHeight;

    TXT_fn_fComputePixelLengthOfString(szText, &xWidth, &xHeight);
    return M2D_C_xPercent * (xWidth / (MTH_tdxReal)TXT_g_p_stCurrentViewport->ulWidth);
}

/* Dessine « premier - second » à partir de xX, le choix courant en couleur (bFirst : le premier) ; bGap : écart de
 * 3 après chaque élément
 * EN: Draws "first - second" from xX, the current choice in color (bFirst: the first); bGap: gap of
 * 3 after each element */
static void M2D_fn_vDrawChoice(MTH_tdxReal xX, MTH_tdxReal xY, ubiS32 lFirstText, char *szSeparator,
                               ubiS32 lSecondText, ubiS32 bFirst, ubiS32 bGap)
{
    ubiU32 ulFirstColor = bFirst ? M2D_C_ulColorSelected : M2D_C_ulColorUnselected;
    ubiU32 ulSecondColor = bFirst ? M2D_C_ulColorUnselected : M2D_C_ulColorSelected;

    TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, FON_fn_szGetTextPointerForHandle(
                                     M2D_g_a_lTextHandles[lFirstText]), xX, xY, 0.0f, ulFirstColor);
    xX = R3_FMA(M2D_C_xChoiceSpacing,
                M2D_fn_xTextWidth(FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[lFirstText])), xX);
    if (bGap)
        xX = xX + M2D_C_xYesNoGap;
    TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szSeparator, xX, xY, 0.0f, M2D_C_ulColorSeparator);
    xX = R3_FMA(M2D_C_xChoiceSpacing, M2D_fn_xTextWidth(szSeparator), xX);
    if (bGap)
        xX = xX + M2D_C_xYesNoGap;
    TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, FON_fn_szGetTextPointerForHandle(
                                     M2D_g_a_lTextHandles[lSecondText]), xX, xY, 0.0f, ulSecondColor);
}

/* 0x1cab50 — « marche - arrêt » à partir de (xX, xY), le choix courant en couleur
 * EN: "on - off" from (xX, xY), the current choice in color */
void fn_vDrawOnOff(MTH_tdxReal xX, MTH_tdxReal xY, int bOn)
{
    M2D_fn_vDrawChoice(xX, xY, M2D_C_lTextOn, " - ", M2D_C_lTextOff, bOn, 0);
}

/* 0x1ca680 — « oui - non » centré en xX, le choix courant en couleur (iChoice : 0 oui, sinon non)
 * EN: "yes - no" centered at xX, the current choice in color (iChoice: 0 yes, otherwise no) */
void fn_vDrawCenteredYesNo(MTH_tdxReal xX, MTH_tdxReal xY, int iChoice)
{
    MTH_tdxReal xWidth;

    xWidth = M2D_fn_xTextWidth(FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[M2D_C_lTextYes]));
    xWidth = xWidth + M2D_fn_xTextWidth(FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[M2D_C_lTextNo]));
    xWidth = xWidth + M2D_fn_xTextWidth("-");
    xX = -R3_FMS(M2D_C_xYesNoHalf, xWidth + M2D_C_xYesNoMargin, xX);     /* fnmsubs */
    M2D_fn_vDrawChoice(xX, xY, M2D_C_lTextYes, "-", M2D_C_lTextNo, iChoice == 0, 1);
}

/* Longueur de la commande de mise en forme en tête de p_szText (« \f…: », « \c…:…:…: ») et des suivantes ;
 * les autres commandes ne sont pas sautées
 * EN: Length of the formatting command at the head of p_szText ("\f…:", "\c…:…:…:") and of the following ones;
 * other commands are not skipped */
static ubiU32 M2D_fn_ulSkipCommands(const char *p_szText)
{
    ubiU32 ulLength = 0;
    ubiS32 lFields;

    while (p_szText[ulLength] == '\\') {
        ulLength++;
        if (p_szText[ulLength] == 'f')
            lFields = 1;
        else if (p_szText[ulLength] == 'c')
            lFields = 3;
        else
            continue;
        ulLength++;
        while (lFields-- > 0) {
            while (p_szText[ulLength] != ':')
                ulLength++;
            ulLength++;
        }
    }
    return ulLength;
}

/* 0x1cc5f0 — texte défilant de droite à gauche dans un cadre de largeur xWidth : le texte est dessiné à partir du
 * premier caractère visible ; quand il a avancé de plus de 20, ce caractère (et les commandes qui le précèdent) est
 * retiré ; à la fin du texte, le défilement reprend au bord droit du cadre
 * EN: text scrolling from right to left in a frame of width xWidth: the text is drawn from the
 * first visible character; when it has advanced by more than 20, that character (and the commands preceding
 * it)
 * is removed; at the end of the text, scrolling resumes at the right edge of the frame */
void fn_vDisplayScrollTextMenu2D(MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xWidth, char *szText, ubiU32 ulColor)
{
    MTH_tdxReal xStep = 0.0f;

    TXT_vAfficheSimpleWithColor(TXT_g_p_stCurrentViewport, szText + M2D_g_ulScrollTextOffset,
                                xX - M2D_g_xScrollTextPos, xY, 0.0f, ulColor);
    if (M2D_g_wScrollTextTimer == 0) {
        M2D_g_wScrollTextTimer = TMR_fn_wCreateTimer(1);
        TMR_fn_wResetTimer(M2D_g_wScrollTextTimer);
        TMR_fn_wStartTimer(M2D_g_wScrollTextTimer);
    } else {
        _stTimerCount stCount;
        double dElapsed;

        stCount.ulHighPart = 0;
        stCount.ulLowPart = 0;
        TMR_fn_wReadTimer(M2D_g_wScrollTextTimer, &stCount);
        dElapsed = M2D_C_dScrollTimeFactor * (double)(stCount.ulLowPart - M2D_g_stScrollTextLastCount.ulLowPart)
                   / M2D_C_dMicroseconds;
        xStep = (MTH_tdxReal)(M2D_C_xScrollMaxStep < dElapsed ? M2D_C_xScrollMaxStep : dElapsed);
        M2D_g_stScrollTextLastCount = stCount;
    }
    M2D_g_xScrollTextPos = R3_FMA(M2D_g_xScrollTextSpeed, xStep, M2D_g_xScrollTextPos);
    if (M2D_g_xScrollTextPos > M2D_C_xScrollThreshold) {
        char *p_szVisible = szText + M2D_g_ulScrollTextOffset;
        ubiU32 ulLength = M2D_fn_ulSkipCommands(p_szVisible);
        char a_cFirst[64];

        strncpy(a_cFirst, p_szVisible, ulLength + 1);
        a_cFirst[ulLength + 1] = 0;
        M2D_g_xScrollTextPos = -R3_FMS(M2D_C_xChoiceSpacing, M2D_fn_xTextWidth(a_cFirst), M2D_g_xScrollTextPos);
        M2D_g_ulScrollTextOffset = M2D_g_ulScrollTextOffset + ulLength + 1;
        if (M2D_g_ulScrollTextOffset > strlen(szText)) {
            M2D_g_ulScrollTextOffset = 0;
            M2D_g_xScrollTextPos = -xWidth;
        }
    }
}

/* Page « classique » : une ligne par entrée, la ligne sélectionnée sur un fond (sprite), en couleur et à la taille
 * animée M2D_g_lSelectedTextSize ; les lignes grisées en bleu
 * EN: "Classic" page: one line per entry, the selected line on a background (sprite), in color and at the
 * animated
 * size M2D_g_lSelectedTextSize; grayed lines in blue */
#define M2D_C_xFirstLineY 300.0f              /* ordonnée de la première ligne sans titre
                                               * EN: ordinate of the first line without a title */
#define M2D_C_xFirstLineYTitle 400.0f         /* avec un titre | EN: with a title */
#define M2D_C_xLineSpacing 110.0f
#define M2D_C_xDoubleLineSpacing 140.0f       /* ligne de deux lignes (« \l ») | EN: two-line line ("\l") */
#define M2D_C_dSpriteScale 0.1                /* millièmes de l'écran → pour cent
                                               * EN: thousandths of the screen → percent */
#define M2D_C_dSpriteMarginLeft 2.0
#define M2D_C_dSpriteMarginTop 7.0
#define M2D_C_dSpriteMarginRight 1.0
#define M2D_C_xSelectionU1 0.3f
#define M2D_C_xSelectionU2 0.64f
#define M2D_C_xSelectionV1 0.42f
#define M2D_C_xSelectionV2 0.56f
#define M2D_C_ulColorGrayed 0xFF003264u

/* Hauteur d'un texte en pour cent de la hauteur de la fenêtre de rendu courante, et sa largeur
 * EN: Height of a text in percent of the current render window height, and its width */
static void M2D_fn_vTextSize(char *szText, MTH_tdxReal *p_xWidth, MTH_tdxReal *p_xHeight)
{
    GLD_tdstViewportAttributes *p_stVpt;

    TXT_fn_fComputePixelLengthOfString(szText, p_xWidth, p_xHeight);
    p_stVpt = TXT_g_p_stCurrentViewport;
    *p_xWidth = M2D_C_xPercent * (*p_xWidth / (MTH_tdxReal)p_stVpt->ulWidth);
    *p_xHeight = M2D_C_xPercent * (*p_xHeight / (MTH_tdxReal)p_stVpt->ulHeight);
}

/* 0x1cae90 */
void fn_vDrawClassicPage(void)
{
    MTH_tdxReal xY;
    ubiU32 i;

    xY = strlen(M2D_g_a_stPages[M2D_g_lCurrentPage].szTitle) != 0 ? M2D_C_xFirstLineYTitle : M2D_C_xFirstLineY;
    for (i = 0; i < M2D_g_a_stPages[M2D_g_lCurrentPage].ulNbLines; i++) {
        tdstMenuPage *p_stPage = &M2D_g_a_stPages[M2D_g_lCurrentPage];
        char szLine[160];                     /* 52 octets dans l original, que dépasse une ligne trop longue
                                               * EN: 52 bytes in the original, which a too-long line exceeds */

        if (i == M2D_g_ulCurrentGrad) {
            char szSelected[100];
            MTH_tdxReal xX, xWidth, xHeight;
            double dX, dY;

            sprintf(szLine, "%s", p_stPage->a_szEntries[i]);
            xX = M2D_C_xChoiceSpacing * M2D_g_xPagePos;
            M2D_fn_vTextSize(szLine, &xWidth, &xHeight);
            (void)strstr(szLine, "\\l");      /* résultat inutilisé, comme dans l'original
                                               * EN: result unused, as in the original */
            dX = M2D_C_dSpriteScale * xX;
            dY = M2D_C_dSpriteScale * xY;
            GLI_vDraw2DSpriteWithPercentAndUVs(TXT_g_p_stCurrentViewport, (float)(dX - xWidth - M2D_C_dSpriteMarginLeft),
                                               (float)(dY - M2D_C_dSpriteMarginTop),
                                               (float)(M2D_C_dSpriteMarginRight + (dX + xWidth)), (float)(dY + xHeight),
                                               M2D_C_xSelectionU1, M2D_C_xSelectionU2, M2D_C_xSelectionV1,
                                               M2D_C_xSelectionV2, M2D_g_p_stSelectionMaterial);
            /* alignement en tête de la ligne retiré : la ligne sélectionnée est toujours centrée
             * EN: alignment at the head of the line removed: the selected line is always centered */
            sprintf(szSelected, "\\jc\\z%d:%s", M2D_g_lSelectedTextSize,
                    szLine + ((szLine[0] == '\\' && szLine[1] == 'j') ? 3 : 0));
            TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szSelected, xX, xY, 0.0f, M2D_C_ulColorSelected);
        } else {
            sprintf(szLine, "\\jc\\z250:%s", p_stPage->a_szEntries[i]);
            TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szLine, M2D_C_xChoiceSpacing * M2D_g_xPagePos, xY,
                                         0.0f, p_stPage->a_cGrayed[i] != 0 ? M2D_C_ulColorGrayed
                                                                         : M2D_C_ulColorSeparator);
        }
        if (strstr(M2D_g_a_stPages[M2D_g_lCurrentPage].a_szEntries[i], "\\l") != NULL)
            xY = xY + M2D_C_xDoubleLineSpacing;
        else
            xY = xY + M2D_C_xLineSpacing;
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
ubiS32 M2D_g_lPageEndOfGameRecap;   /* données+0x2587bc */
ubiS32 M2D_g_lPagePhoto;   /* données+0x2587c0 */
struct GLI_tdstMaterial_ *M2D_g_p_stSelectionMaterial;   /* données+0x2572ec */
_stTimerCount M2D_g_stScrollTextLastCount;   /* données+0x2708b0 */
ubiU32 M2D_g_ulScrollTextOffset;   /* données+0x2708bc */
ubiS16 M2D_g_wScrollTextTimer;   /* données+0x4594 */
MTH_tdxReal M2D_g_xScrollTextPos;   /* données+0x2708b8 */
MTH_tdxReal M2D_g_xScrollTextSpeed = 0x1.8000000000000p+0f;   /* données+0x125e8 */
#endif /* R3_NATIVE */
