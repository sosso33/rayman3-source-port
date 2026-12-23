/*
 * txt.c — module TXT : affichage direct de textes, chaînes numérotées (couleur, fondu, cadre), boîte englobante.
 * Globales : src/txt/globals.tsv.
 * EN: txt.c — TXT module: direct display of texts, numbered strings (color, fade, frame), bounding box.
 * Globals: src/txt/globals.tsv.
 */
#include "txt.h"

extern ubiU8 TXT_g_ucDrawState;
extern MTH_tdxReal TXT_g_xRatioY;
extern MTH_tdxReal TXT_g_xRatioX;
extern MTH_tdxReal TXT_g_xAdvanceScale;
extern GLD_tdstViewportAttributes *TXT_g_p_stCurrentViewport;
extern struct GLI_tdstMaterial_ *TXT_g_p_stFontMaterial;
extern MTH_tdxReal TXT_g_xScaleY;
extern MTH_tdxReal TXT_g_xScaleX;
extern ubiU8 TXT_g_ucCurrentFont;
extern ubiU8 TXT_g_ucCurrentTexture;
extern ubiU32 TXT_g_ulDefaultColor;
extern _JFFTXT TXT_g_a_stStrings[TXT_C_lMaxStrings];
extern ubiS32 TXT_g_bMeasureOnly;
extern ubiU8 TXT_g_bNotYetInitialized;

#define TXT_C_xShadowOffset 2.0f        /* décalage de l'ombre, en unités d'écran
                                         * EN: shadow offset, in screen units */
#define TXT_C_ulShadowColor 0xff010101u
#define TXT_C_xReferenceAspect 0.75f    /* rapport largeur / hauteur de référence (supposé)
                                         * EN: reference width / height ratio (assumed) */
#define TXT_C_xScreenUnitsPerPixel 10.0f /* coordonnées des chaînes : dixièmes (supposé)
                                          * EN: string coordinates: tenths (assumed) */
#define TXT_C_ucDefaultViewport 255

/* 0x169a50 : texte avec ombre portée (ombre décalée de 2, puis texte)
 * EN: text with drop shadow (shadow offset by 2, then text) */
void TXT_vAfficheSimpleWithShadow(GLD_tdstViewportAttributes *p_stVpt, char *p_szText, MTH_tdxReal xX,
                                  MTH_tdxReal xY, MTH_tdxReal xSize, ubiU32 ulColor)
{
    TXT_vAfficheSimpleWithColor(p_stVpt, p_szText, TXT_C_xShadowOffset + xX, TXT_C_xShadowOffset + xY, xSize,
                                TXT_C_ulShadowColor);
    TXT_vAfficheSimpleWithColor(p_stVpt, p_szText, xX, xY, xSize, ulColor);
}

/* 0x169b50 : texte dans la première fenêtre de rendu, si la police est chargée
 * EN: text in the first rendering window, if the font is loaded */
ACP_tdxBool TXT_vAfficheSimple2(char *p_szText, MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xSize, ubiU32 ulColor)
{
    if (TXT_g_p_stFontMaterial == NULL)
        return 0;
    TXT_vAfficheSimpleWithColor(&GAM_g_stEngineStructure.a_stViewportAttributes[0], p_szText, xX, xY, xSize,
                                ulColor);
    return 1;
}

/* 0x169d90 : texte dans la couleur par défaut | EN: text in the default color */
void TXT_vAfficheSimple(GLD_tdstViewportAttributes *p_stVpt, char *p_szText, MTH_tdxReal xX, MTH_tdxReal xY,
                        MTH_tdxReal xSize)
{
    _JFFTXT stString;

    if (p_szText == NULL)
        return;
    /* champs que l'original laisse indéfinis : mis à 0 (pile remise à zéro par le banc)
     * EN: fields the original leaves undefined: set to 0 (stack zeroed by the test bench) */
    stString.ucUnknown19 = 0;
    stString.ulUnknown1c = 0;
    stString.ucViewport = 0;
    stString.bDrawDuringPauseGame = 0;
    stString.bDrawDuringPauseInventory = 0;
    stString.p_szText = p_szText;
    stString.ucTransparence = 255;
    stString.xX = xX;
    stString.xY = xY;
    stString.xSize = xSize;
    stString.ulColor = TXT_g_ulDefaultColor;
    stString.ucMode = 0;
    TXT_g_ucDrawState = 0;
    TXT_g_bMeasureOnly = 0;
    TXT_vDrawString(p_stVpt, &stString);
}

/* 0x169e50 */
void TXT_vReinitStates(void)
{
    TXT_g_ucCurrentTexture = 50;
    TXT_g_xScaleX = 1.0f;
    TXT_g_xScaleY = 1.0f;
    TXT_g_xAdvanceScale = 1.0f;
    TXT_g_ucCurrentFont = 0;
}

/* Abscisse de départ d'une chaîne alignée à droite de lX (ou centrée : facteur 50 au lieu de 100)
 * EN: Start abscissa of a string right-aligned at lX (or centered: factor 50 instead of 100) */
static ubiS32 TXT_fn_lAlignedStart(ubiS32 lX, MTH_tdxReal xFactor, MTH_tdxReal xWidth, ubiU32 ulScreenSize)
{
    return R3_FloatToS32((MTH_tdxReal)lX - xFactor * xWidth / (MTH_tdxReal)ulScreenSize);
}

/* 0x169fb0 : boîte englobante d'un texte affiché en (lX, lY) ; « \jc » / « \jr » en tête : centré / à droite.
 * Renvoie (reste de r3 dans l'original) le bord gauche, ou la fenêtre si le texte est absent.
 * EN: bounding box of a text displayed at (lX, lY); leading "\jc" / "\jr": centered / right.
 * Returns (leftover of r3 in the original) the left edge, or the window if the text is absent. */
ubiS32 TXT_GetBoundingBox2(GLD_tdstViewportAttributes *p_stVpt, ubiU8 *p_szText, ubiS32 *p_lLeft, ubiS32 *p_lTop,
                         ubiS32 *p_lRight, ubiS32 *p_lBottom, ubiS32 lX, ubiS32 lY)
{
    MTH_tdxReal xWidth, xHeight, xAspect;
    ubiS32 lLeft;

    if (p_szText == NULL)
        return (ubiS32)(R3_intptr_t)p_stVpt;   /* reste de r3 : tronqué en 64 bits
                                                * EN: leftover of r3: truncated to 64 bits */
    TXT_g_xRatioX = 1.0f;
    TXT_g_xRatioY = 1.0f;
    TXT_g_p_stCurrentViewport = p_stVpt;
    xAspect = (MTH_tdxReal)p_stVpt->ulHeight / (MTH_tdxReal)p_stVpt->ulWidth;
    if (xAspect > TXT_C_xReferenceAspect)
        TXT_g_xRatioY = TXT_C_xReferenceAspect / xAspect;
    else if (xAspect < TXT_C_xReferenceAspect)
        TXT_g_xRatioX = xAspect / TXT_C_xReferenceAspect;
    TXT_g_ucCurrentFont = 0;
    ComputePixelWidthAndHeightOfString(p_szText, &xWidth, &xHeight);

    *p_lLeft = lX;
    if (p_szText[0] == '\\' && p_szText[1] == 'j') {
        switch (p_szText[2]) {
        case 'c':
            *p_lLeft = TXT_fn_lAlignedStart(lX, 50.0f, xWidth, p_stVpt->ulWidth);
            break;
        case 'l':
            *p_lLeft = lX;
            break;
        case 'r':
            *p_lLeft = TXT_fn_lAlignedStart(lX, 100.0f, xWidth, p_stVpt->ulWidth);
            break;
        }
    }
    *p_lBottom = lY;
    *p_lTop = TXT_fn_lAlignedStart(lY, 100.0f, xHeight, p_stVpt->ulHeight);
    lLeft = *p_lLeft;
    *p_lRight = R3_FloatToS32((MTH_tdxReal)lLeft + 100.0f * xWidth / (MTH_tdxReal)p_stVpt->ulWidth);
    return lLeft;
}

/* 0x169ec0 : boîte englobante d'une chaîne numérotée (l'index n'est pas vérifié). Renvoie le résultat de
 * TXT_GetBoundingBox2, ou l'adresse du tableau des chaînes (reste de r3) si la chaîne est vide.
 * EN: bounding box of a numbered string (the index is not checked). Returns the result of
 * TXT_GetBoundingBox2, or the address of the string array (leftover of r3) if the string is empty. */
ubiS32 TXT_GetBoundingBox(ubiS32 lString, ubiS32 *p_lLeft, ubiS32 *p_lTop, ubiS32 *p_lRight, ubiS32 *p_lBottom)
{
    _JFFTXT *p_stString = &TXT_g_a_stStrings[lString];
    GLD_tdstViewportAttributes *p_stVpt;

    if (p_stString->p_szText == NULL)
        return (ubiS32)(R3_intptr_t)TXT_g_a_stStrings;   /* reste de r3 : tronqué en 64 bits
                                                          * EN: leftover of r3: truncated to 64 bits */
    if (p_stString->ucViewport != TXT_C_ucDefaultViewport)
        p_stVpt = &GAM_g_stEngineStructure.a_stViewportAttributes[0] + p_stString->ucViewport;
    else
        p_stVpt = &GAM_g_stEngineStructure.a_stFixViewportAttributes[0];
    return TXT_GetBoundingBox2(p_stVpt, (ubiU8 *)p_stString->p_szText, p_lLeft, p_lTop, p_lRight, p_lBottom,
                        R3_FloatToS32(p_stString->xX / TXT_C_xScreenUnitsPerPixel),
                        R3_FloatToS32(p_stString->xY / TXT_C_xScreenUnitsPerPixel));
}

/* 0x16c470 */
MTH_tdxReal TXT_fn_fComputePixelLengthOfString(char *p_szText, MTH_tdxReal *p_xWidth, MTH_tdxReal *p_xHeight)
{
    return ComputePixelWidthAndHeightOfString((ubiU8 *)p_szText, p_xWidth, p_xHeight);
}

/* 0x16cae0 : couleur par défaut à partir de composantes entre 0 et 1 (renvoie, reste de r3, rouge et vert)
 * EN: default color from components between 0 and 1 (returns, leftover of r3, red and green) */
ubiU32 TXT_ChangeDefaultColor(MTH_tdxReal xRed, MTH_tdxReal xGreen, MTH_tdxReal xBlue)
{
    ubiU32 ulRed = (ubiU32)R3_FloatToS32(255.0f * xRed);
    ubiU32 ulGreen = (ubiU32)R3_FloatToS32(255.0f * xGreen);
    ubiU32 ulBlue = (ubiU32)R3_FloatToS32(255.0f * xBlue);

    TXT_g_ulDefaultColor = (ulRed << 16) | (ulGreen << 8) | ulBlue;
    return (ulRed << 16) | (ulGreen << 8);
}

/* 0x16d070 : vide les chaînes numérotées (les deux branches de l'original, premier appel ou non, sont
 * identiques)
 * EN: empties the numbered strings (the two branches of the original, first call or not, are identical) */
void TXT_vInit(void)
{
    ubiS32 i;

    for (i = 0; i < TXT_C_lMaxStrings; i++) {
        _JFFTXT *p_stString = &TXT_g_a_stStrings[i];

        p_stString->p_szText = NULL;
        p_stString->ucTransparence = 0;
        p_stString->ucUnknown19 = 0;
        p_stString->ucMode = 0;
        p_stString->ulUnknown1c = 0;
        p_stString->bDrawDuringPauseGame = 0;
        p_stString->bDrawDuringPauseInventory = 0;
    }
    TXT_g_bNotYetInitialized = 0;
    TXT_g_ulDefaultColor = 0xffffffffu;
}

/* 0x16d880 (index négatif non refusé, comme l'original) | EN: (negative index not refused, like the original) */
void TXT_vSetFrameMode(ubiS32 lString, ubiU8 bFrame)
{
    if (lString >= TXT_C_lMaxStrings)
        return;
    if (bFrame)
        TXT_g_a_stStrings[lString].ucMode |= TXT_C_ucModeFrame;
    else
        TXT_g_a_stStrings[lString].ucMode &= (ubiU8)~TXT_C_ucModeFrame;
}

/* 0x16d8f0 */
void TXT_vDoFadeOut(ubiS32 lString)
{
    if (lString >= TXT_C_lMaxStrings)
        return;
    TXT_g_a_stStrings[lString].ucMode = TXT_C_ucModeFadeOut;
}

/* 0x16d940 : le fondu d'entrée part d'une transparence de 1 | EN: the fade-in starts from a transparency of 1 */
void TXT_vDoFadeIn(ubiS32 lString)
{
    if (lString >= TXT_C_lMaxStrings)
        return;
    TXT_g_a_stStrings[lString].ucMode = TXT_C_ucModeFadeIn;
    TXT_g_a_stStrings[lString].ucTransparence = 1;
}

/* 0x16d990 */
void TXT_vSetTransparence(ubiS32 lString, ubiU32 ulTransparence)
{
    if (lString >= TXT_C_lMaxStrings)
        return;
    TXT_g_a_stStrings[lString].ucTransparence = (ubiU8)ulTransparence;
}

/* 0x16d9e0 */
void TXT_vSetColor(ubiS32 lString, ubiU32 ulRed, ubiU32 ulGreen, ubiU32 ulBlue)
{
    if (lString >= TXT_C_lMaxStrings)
        return;
    TXT_g_a_stStrings[lString].ulColor = ulBlue | (ulRed << 16) | (ulGreen << 8);
}

/* 0x16dc60 */
ubiS32 TXT_PauseInvIWantToDrawThisStringNumber(ubiS32 lString)
{
    if (lString < 0 || lString >= TXT_C_lMaxStrings)
        return lString;
    TXT_g_a_stStrings[lString].bDrawDuringPauseInventory = 1;
    return lString * (ubiS32)sizeof(_JFFTXT);   /* reste de r3 dans l'original | EN: leftover of r3 in the original */
}

/* 0x16dcd0 */
ubiS32 TXT_PauseGameIWantToDrawThisStringNumber(ubiS32 lString)
{
    if (lString < 0 || lString >= TXT_C_lMaxStrings)
        return lString;
    TXT_g_a_stStrings[lString].bDrawDuringPauseGame = 1;
    return lString * (ubiS32)sizeof(_JFFTXT);   /* reste de r3 dans l'original | EN: leftover of r3 in the original */
}

/* 0x16f660 */
void TXT_fn_vLoadInit(void)
{
    fn_vInitFont();
}

/* ===================================================================================================== *
 * Chaînes numérotées : ajout, modification d'un caractère, réglages (lot jeu)
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Numbered strings: adding, changing a character, settings (batch jeu)
 * ===================================================================================================== */

/* Commandes de JFFTXT_vExtendText | EN: Commands of JFFTXT_vExtendText */
#define JFFTXT_C_lSetTransparence 0
#define JFFTXT_C_lNothing 1
#define JFFTXT_C_lFadeIn 2
#define JFFTXT_C_lFadeOut 3
#define JFFTXT_C_lSetSize 4
#define JFFTXT_C_lSetFrame 5
#define JFFTXT_C_lSetFrameMode 6
#define JFFTXT_C_lSetShadow 7
#define JFFTXT_C_lSetMode80 8
#define JFFTXT_C_lLastCommand 8

#define TXT_C_ucModeFrameValue 0x04         /* cadre de valeur _JFFTXT.ulUnknown1c (supposé)
                                             * EN: frame of value _JFFTXT.ulUnknown1c (assumed) */
#define TXT_C_ucModeShadow 0x10             /* (supposé) */
#define TXT_C_ucMode80 0x80                 /* (rôle inconnu) | EN: (role unknown) */
#define TXT_C_ucMode3D 0x60                 /* texte 3D (MJ_JFFTXT_vAddText3D) | EN: 3D text (MJ_JFFTXT_vAddText3D) */
#define TXT_C_ucDefaultViewport 255

/* 0x16d640 — remplace un caractère d'une chaîne numérotée | EN: replaces a character of a numbered string */
void JFFTXT_vModifyCaracter(ubiS32 lString, ubiS32 lIndex, ubiS32 lChar)
{
    char *p_szText;

    if (lString >= TXT_C_lMaxStrings)
        return;
    p_szText = TXT_g_a_stStrings[lString].p_szText;
    if (p_szText != NULL)
        p_szText[lIndex] = (char)lChar;
}

/* 0x16d6a0 — réglage d'une chaîne numérotée (transparence, fondus, taille, cadre, ombre…)
 * EN: setting of a numbered string (transparency, fades, size, frame, shadow…) */
void JFFTXT_vExtendText(ubiS32 lString, ubiS32 lCommand, MTH_tdxReal xValue)
{
    _JFFTXT *p_stString;
    ubiS32 lValue;

    if (lString >= TXT_C_lMaxStrings)
        return;
    p_stString = &TXT_g_a_stStrings[lString];
    if ((ubiU32)lCommand > JFFTXT_C_lLastCommand)
        return;
    switch (lCommand) {
    case JFFTXT_C_lSetTransparence:
        p_stString->ucTransparence = (ubiU8)R3_FloatToS32(xValue);
        break;
    case JFFTXT_C_lNothing:
        break;
    case JFFTXT_C_lFadeIn:
        p_stString->ucMode = TXT_C_ucModeFadeIn;
        if (p_stString->ucTransparence == 0)
            p_stString->ucTransparence = 1;
        break;
    case JFFTXT_C_lFadeOut:
        p_stString->ucMode = TXT_C_ucModeFadeOut;
        break;
    case JFFTXT_C_lSetSize:
        p_stString->xSize = xValue;
        break;
    case JFFTXT_C_lSetFrame:
        lValue = R3_FloatToS32(xValue);
        if (lValue == 0) {
            p_stString->ucMode &= ~TXT_C_ucModeFrameValue;
        } else {
            p_stString->ucMode |= TXT_C_ucModeFrameValue;
            p_stString->ulUnknown1c = (ubiU32)lValue;
        }
        break;
    case JFFTXT_C_lSetFrameMode:
        if (xValue == 1.0f)
            p_stString->ucMode |= TXT_C_ucModeFrame;
        else
            p_stString->ucMode &= ~TXT_C_ucModeFrame;
        break;
    case JFFTXT_C_lSetShadow:
        lValue = R3_FloatToS32(xValue);
        if (lValue == 0) {
            p_stString->ucMode &= ~TXT_C_ucModeShadow;
            p_stString->ucUnknown20 = 0;
        } else if (lValue >= 1 && lValue <= 3) {
            p_stString->ucMode |= TXT_C_ucModeShadow;
            p_stString->ucUnknown20 = (ubiU8)lValue;
        }
        break;
    case JFFTXT_C_lSetMode80:
        lValue = R3_FloatToS32(xValue);
        if (lValue == 1)
            p_stString->ucMode |= TXT_C_ucMode80;
        else if (lValue == 0)
            p_stString->ucMode &= ~TXT_C_ucMode80;
        break;
    }
}

/* 0x16da40 — place une chaîne numérotée (position x, y et taille dans p_stPosition)
 * EN: places a numbered string (x, y position and size in p_stPosition) */
void JFFTXT_vAddText(ubiS32 lString, MTH3D_tdstVector *p_stPosition, ubiU8 *p_szText, ubiU8 ucTransparence)
{
    _JFFTXT *p_stString;

    if (lString >= TXT_C_lMaxStrings)
        return;
    p_stString = &TXT_g_a_stStrings[lString];
    p_stString->p_szText = (char *)p_szText;
    p_stString->ulColor = TXT_g_ulDefaultColor;
    p_stString->ucTransparence = ucTransparence;
    p_stString->ucUnknown24 = 1;
    p_stString->ucUnknown19 = 0;
    p_stString->xX = p_stPosition->xX;
    p_stString->xY = p_stPosition->xY;
    p_stString->xSize = p_stPosition->xZ;
    p_stString->ucMode = 0;
    p_stString->ucViewport = TXT_C_ucDefaultViewport;
}

/* 0x16dae0 — idem en 3D, dans la fenêtre lViewport (0 : fenêtre par défaut, sinon numéro + 1)
 * EN: likewise in 3D, in window lViewport (0: default window, otherwise number + 1) */
void MJ_JFFTXT_vAddText3D(ubiS32 lViewport, ubiS32 lString, MTH3D_tdstVector *p_stPosition, MTH_tdxReal xSize3D,
                          ubiU8 *p_szText, ubiU8 ucTransparence, MTH3D_tdstVector *p_stUnused)
{
    _JFFTXT *p_stString;

    if (lString >= TXT_C_lMaxStrings)
        return;
    p_stString = &TXT_g_a_stStrings[lString];
    p_stString->p_szText = (char *)p_szText;
    p_stString->ulColor = TXT_g_ulDefaultColor;
    p_stString->ucTransparence = ucTransparence;
    p_stString->ucUnknown19 = 0;
    p_stString->xX = p_stPosition->xX;
    p_stString->xY = p_stPosition->xY;
    p_stString->xSize = p_stPosition->xZ;
    p_stString->xSize3D = xSize3D;
    p_stString->ucMode = TXT_C_ucMode3D;
    p_stString->ucViewport = (lViewport == 0) ? TXT_C_ucDefaultViewport : (ubiU8)(lViewport - 1);
}

/* 0x16dbb0 — JFFTXT_vAddText dans la fenêtre lViewport (0 : fenêtre par défaut, sinon numéro + 1)
 * EN: JFFTXT_vAddText in window lViewport (0: default window, otherwise number + 1) */
void MJ_JFFTXT_vAddText(ubiS32 lViewport, ubiS32 lString, MTH3D_tdstVector *p_stPosition, ubiU8 *p_szText,
                        ubiU8 ucTransparence)
{
    _JFFTXT *p_stString;

    if (lString >= TXT_C_lMaxStrings)
        return;
    p_stString = &TXT_g_a_stStrings[lString];
    p_stString->p_szText = (char *)p_szText;
    p_stString->ulColor = TXT_g_ulDefaultColor;
    p_stString->ucTransparence = ucTransparence;
    p_stString->ucUnknown19 = 0;
    p_stString->xX = p_stPosition->xX;
    p_stString->xY = p_stPosition->xY;
    p_stString->xSize = p_stPosition->xZ;
    p_stString->ucMode = 0;
    p_stString->ucViewport = (lViewport == 0) ? TXT_C_ucDefaultViewport : (ubiU8)(lViewport - 1);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
_JFFTXT TXT_g_a_stStrings[TXT_C_lMaxStrings];   /* données+0x1f9088 */
ubiS32 TXT_g_bMeasureOnly;   /* données+0x1fafc8 */
ubiU8 TXT_g_bNotYetInitialized = 0x1u;   /* données+0x44f0 */
GLD_tdstViewportAttributes *TXT_g_p_stCurrentViewport;   /* données+0x1f8c78 */
struct GLI_tdstMaterial_ *TXT_g_p_stFontMaterial;   /* données+0x1f8c7c */
ubiU8 TXT_g_ucCurrentFont;   /* données+0x1f8c94 */
ubiU8 TXT_g_ucCurrentTexture;   /* données+0x1f8c95 */
ubiU8 TXT_g_ucDrawState;   /* données+0x1de833 */
ubiU32 TXT_g_ulDefaultColor;   /* données+0x1f9080 */
MTH_tdxReal TXT_g_xAdvanceScale = 0x1.0000000000000p+0f;   /* données+0x11b68 */
MTH_tdxReal TXT_g_xRatioX = 0x1.0000000000000p+0f;   /* données+0x11b64 */
MTH_tdxReal TXT_g_xRatioY = 0x1.0000000000000p+0f;   /* données+0x11b60 */
MTH_tdxReal TXT_g_xScaleX;   /* données+0x1f8c90 */
MTH_tdxReal TXT_g_xScaleY;   /* données+0x1f8c8c */
#endif /* R3_NATIVE */
