/*
 * ago3_v11.c — AGO3, vague 11 (lot effets) : méthodes d'affichage des objets C++ AGO3_Transition (message de
 * chargement) et AGO3_DigitalScoreDisplay (compteur à chiffres), écrites en C avec « this » en premier
 * paramètre. Globales : src/ago/globals.tsv.
 *
 * Les appelants recompilés (ago2.c : AGO3_DisplayTransitionMessage, AGO3_DisplayDigitalScore) appellent ces noms
 * lisibles (vague 12) ; prototypes dans ago.h.
 *
 * EN: ago3_v11.c — AGO3, wave 11 (effects batch): display methods of the C++ objects AGO3_Transition (loading
 * message) and AGO3_DigitalScoreDisplay (digit counter), written in C with "this" as first
 * parameter. Globals: src/ago/globals.tsv.
 *
 * The rewritten callers (ago2.c: AGO3_DisplayTransitionMessage, AGO3_DisplayDigitalScore) call these readable
 * names (wave 12); prototypes in ago.h.
 */
#include "ago.h"
#include "../platform/r3_port.h"

/* ---- fonctions d'autres modules ---- | EN: ---- functions of other modules ---- */
char *FON_fn_szGetTextPointerForHandle(ubiS32 lHandle);
void TXT_vReinitStates(void);
MTH_tdxReal TXT_fn_fComputePixelLengthOfString(char *p_szText, MTH_tdxReal *p_xWidth, MTH_tdxReal *p_xHeight);
void TXT_vAfficheSimpleWithColor(GLD_tdstViewportAttributes *p_stVpt, char *p_szText, MTH_tdxReal xX,
                                 MTH_tdxReal xY, MTH_tdxReal xSize, ubiU32 ulColor);
void GLI_vDraw2DSpriteWithPercentAndUVs(GLD_tdstViewportAttributes *p_stVpt, float xX1, float xY1, float xX2,
                                        float xY2, float xU1, float xU2, float xV1, float xV2,
                                        AGO_tdstMaterial_ *p_stMaterial);

extern ubiS32 M2D_g_a_lTextHandles[];

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature.
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation. */
static ubiU32 AGO3_fn_ulFloatToU32(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}
extern GLD_tdstViewportAttributes *TXT_g_p_stCurrentViewport;

/* ==== AGO3_Transition ==================================================================================== */

#define AGO3_C_lLoadingTextIndex 100          /* indice du texte « Chargement » dans M2D_g_a_lTextHandles
                                               * EN: index of the "Loading" text in M2D_g_a_lTextHandles */
#define AGO3_C_xPercent 100.0f
#define AGO3_C_xLoadingWidthScale 10.0f       /* largeurs mesurées multipliées par 10 (supposé : unité du texte)
                                               * EN: measured widths multiplied by 10 (assumed: unit of the text) */
#define AGO3_C_xLoadingRight 900.0f           /* bord droit et ordonnée du message (millièmes d'écran)
                                               * EN: right edge and y coordinate of the message (thousandths of the
                                               * screen) */
#define AGO3_C_ulLoadingColor 0xFFFFFFFFu

/* Objet C++ AGO3_Transition (vue : champs utilisés ici) | EN: AGO3_Transition C++ object (view: fields used here) */
typedef struct AGO3_tdstTransition {
    AGO3_tdstObject stPart;                   /* base (0x30 octets en natif : champs suivants par leur nom)
                                               * EN: base (0x30 bytes on native: following fields by name) */
    MTH_tdxReal xUnknown20;                   /* +0x20 */
    MTH_tdxReal xMessageDelay;                /* +0x24 le message n'apparaît qu'une fois xElapsed atteint (supposé)
                                               * EN: +0x24 the message appears only once xElapsed is reached
                                               * (assumed) */
    MTH_tdxReal xElapsed;                     /* +0x28 (supposé) | EN: +0x28 (assumed) */
    ubiU8 aUnknown2c[0x30 - 0x2c];
    MTH_tdxReal xMessageX;                    /* +0x30 abscisse du message | EN: +0x30 x coordinate of the message */
    MTH_tdxReal xMessageY;                    /* +0x34 */
    MTH_tdxReal xDotsX;                       /* +0x38 abscisse des points de suspension (second texte)
                                               * EN: +0x38 x coordinate of the ellipsis (second text) */
    MTH_tdxReal xDotsY;                       /* +0x3c */
    char szMessage[0x5c - 0x40];              /* +0x40 « \z306:<texte> » | EN: +0x40 "\z306:<text>" */
    char szDots[4];                           /* +0x5c second texte affiché à droite (taille inconnue)
                                               * EN: +0x5c second text displayed on the right (size unknown) */
} AGO3_tdstTransition;
R3_CHECK_OFFSET(AGO3_tdstTransition, szMessage, 0x40);
R3_CHECK_OFFSET(AGO3_tdstTransition, szDots, 0x5c);

/* 0x25120 DisplayLoadingMessage__15AGO3_TransitionFP27GLD_tdstViewportAttributes_ : message de chargement
 * (texte localisé n° 100, précédé du code de style « \z306: ») aligné à droite en 900 avec les points de
 * suspension ; rien tant que le délai du message n'est pas écoulé.
 * EN: DisplayLoadingMessage__15AGO3_TransitionFP27GLD_tdstViewportAttributes_: loading message
 * (localized text no. 100, preceded by the style code "\z306:") right-aligned at 900 with the
 * ellipsis; nothing until the message delay has elapsed. */
void AGO3_Transition_vDisplayLoadingMessage(AGO3_tdstTransition *p_stThis, GLD_tdstViewportAttributes *p_stVpt)
{
    char *szText;
    MTH_tdxReal xTextWidth, xHeight, xDotsWidth;

    if (p_stThis->xElapsed < p_stThis->xMessageDelay)
        return;
    szText = FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[AGO3_C_lLoadingTextIndex]);
    sprintf(p_stThis->szMessage, "\\z306:%s", szText);
    if (szText == NULL)
        return;
    TXT_g_p_stCurrentViewport = p_stVpt;
    TXT_vReinitStates();

    TXT_fn_fComputePixelLengthOfString(p_stThis->szMessage, &xTextWidth, &xHeight);
    xTextWidth = AGO3_C_xPercent * (xTextWidth / (MTH_tdxReal)p_stVpt->ulWidth);
    xTextWidth = xTextWidth * AGO3_C_xLoadingWidthScale;
    xHeight = AGO3_C_xPercent * (xHeight / (MTH_tdxReal)p_stVpt->ulHeight);

    TXT_fn_fComputePixelLengthOfString("...", &xDotsWidth, &xHeight);
    xDotsWidth = AGO3_C_xPercent * (xDotsWidth / (MTH_tdxReal)p_stVpt->ulWidth);
    xDotsWidth = xDotsWidth * AGO3_C_xLoadingWidthScale;
    xHeight = AGO3_C_xPercent * (xHeight / (MTH_tdxReal)p_stVpt->ulHeight);   /* calculée, inutilisée
                                                                               * EN: computed, unused */
    (void)xHeight;
    TXT_g_p_stCurrentViewport = NULL;

    p_stThis->xMessageX = (AGO3_C_xLoadingRight - xTextWidth) - xDotsWidth;
    p_stThis->xDotsX = AGO3_C_xLoadingRight - xDotsWidth;
    p_stThis->xDotsY = AGO3_C_xLoadingRight;
    p_stThis->xMessageY = AGO3_C_xLoadingRight;
    TXT_vAfficheSimpleWithColor(p_stVpt, p_stThis->szMessage, p_stThis->xMessageX, AGO3_C_xLoadingRight, 0.0f,
                                AGO3_C_ulLoadingColor);
    TXT_vAfficheSimpleWithColor(p_stVpt, p_stThis->szDots, p_stThis->xDotsX, p_stThis->xDotsY, 0.0f,
                                AGO3_C_ulLoadingColor);
}

/* ==== AGO3_DigitalScoreDisplay =========================================================================== */

#define AGO3_C_ulScoreNbRows 2                /* deux rangées de chiffres (1 puis 0)
                                               * EN: two rows of digits (1 then 0) */
#define AGO3_C_ulScoreMaxDigits 5
#define AGO3_C_ulScoreMinDigitsForBackground 3
#define AGO3_C_xScoreAlpha 255.0f
#define AGO3_C_xScoreDigitRoll 0.09375f       /* hauteur (V) d'un chiffre sur la planche
                                               * EN: height (V) of a digit on the sheet */
#define AGO3_C_xScoreDigits 10.0f
#define AGO3_C_ulScoreLastDigit 9             /* 9 -> 0 : le chiffre déroulant est fait de deux morceaux
                                               * EN: 9 -> 0: the rolling digit is made of two pieces */

typedef struct AGO3_tdstScoreUV {
    MTH_tdxReal xU, xV;
} AGO3_tdstScoreUV;

typedef struct AGO3_tdstScoreIconUV {
    MTH_tdxReal xU1, xV1, xU2, xV2;
} AGO3_tdstScoreIconUV;

/* Planche des chiffres (code+0x295f78) : coin de chaque chiffre 0..9
 * EN: Digit sheet (code+0x295f78): corner of each digit 0..9 */
static const AGO3_tdstScoreUV AGO3_a10_stScoreDigitUV[10] = {
    { 0.9140625f, 0.84375f }, { 0.9140625f, 0.75f },     { 0.9140625f, 0.65625f }, { 0.9140625f, 0.5625f },
    { 0.9140625f, 0.46875f }, { 0.9140625f, 0.375f },    { 0.9140625f, 0.28125f }, { 0.9140625f, 0.1875f },
    { 0.9140625f, 0.09375f }, { 0.9140625f, 0.0f },
};
/* Taille d'un chiffre sur la planche (code+0x296048) | EN: Size of a digit on the sheet (code+0x296048) */
static const AGO3_tdstScoreUV AGO3_stScoreDigitCell = { 0.0859375f, 0.0859375f };
/* Nombre de chiffres de chaque rangée (code+0x296060) | EN: Number of digits in each row (code+0x296060) */
static const ubiU32 AGO3_a2_ulScoreNbDigits[AGO3_C_ulScoreNbRows] = { 5, 4 };
/* Icônes (code+0x295fc8) : 0 = étiquette du score, 1 et 2 = icône de la rangée 1 (choisie par
 * AGO3_g_ulScoreIconIndex). Au-delà de 2, ce sont les données suivantes du fragment (gardées : l'indice n'est pas
 * borné dans l'original).
 * EN: Icons (code+0x295fc8): 0 = score label, 1 and 2 = icon of row 1 (chosen by
 * AGO3_g_ulScoreIconIndex). Beyond 2, it is the following data of the fragment (kept: the index is not
 * bounded in the original). */
static const AGO3_tdstScoreIconUV AGO3_a8_stScoreIconUV[8] = {
    { 0.0f, 0.0f, 0.890625f, 0.3203125f },          { 0.0f, 0.3359375f, 0.875f, 0.4921875f },
    { 0.0f, 0.515625f, 0.875f, 0.671875f },          { 0.625f, 0.0703125f, 0.484375f, 0.0703125f },
    { 0.3515625f, 0.0703125f, 0.2109375f, 0.0703125f }, { 0.0703125f, 0.0703125f, 0.7109375f, 0.0234375f },
    { 0.6015625f, 0.0234375f, 0.5f, 0.0234375f },    { 0.390625f, 0.0234375f, 0.0f, 0.0f },
};

typedef struct AGO3_tdstScoreSize {
    MTH_tdxReal xWidth, xHeight;
} AGO3_tdstScoreSize;

typedef struct AGO3_tdstScorePos {
    MTH_tdxReal xX, xY;
} AGO3_tdstScorePos;

extern ubiU32 AGO3_g_bDigitalScoreVisible;
extern ubiU32 AGO3_g_ulScoreIconIndex;
extern MTH_tdxReal AGO3_g_a4_xScoreBackgroundUV[4];
extern MTH_tdxReal AGO3_g_a4_xScoreBackgroundRect[4];
extern MTH_tdxReal AGO3_g_a2_xScoreRowY[AGO3_C_ulScoreNbRows];
extern MTH_tdxReal AGO3_g_a2_xScoreRowRolling[AGO3_C_ulScoreNbRows];
extern MTH_tdxReal AGO3_g_a2_a5_xScoreRollingDigits[AGO3_C_ulScoreNbRows][AGO3_C_ulScoreMaxDigits];
extern AGO3_tdstScoreSize AGO3_g_a2_stScoreDigitSize[AGO3_C_ulScoreNbRows];
extern MTH_tdxReal AGO3_g_a6_xScoreIconOffset[6];
extern MTH_tdxReal AGO3_g_a4_xScoreIconSize[4];
extern AGO3_tdstScorePos AGO3_g_a2_a5_stScoreDigitPos[AGO3_C_ulScoreNbRows][AGO3_C_ulScoreMaxDigits];
extern MTH_tdxReal AGO3_g_xScoreRollOffset;
extern ubiU32 AGO3_g_a2_a5_ulScoreDigits[AGO3_C_ulScoreNbRows][AGO3_C_ulScoreMaxDigits];

/* Objet C++ AGO3_DigitalScoreDisplay (vue : champs utilisés ici)
 * EN: AGO3_DigitalScoreDisplay C++ object (view: fields used here) */
typedef struct AGO3_tdstDigitalScoreDisplay {
    AGO3_tdstObject stPart;                   /* base : position (+0x04, X et Y : coin du compteur en pourcentage de
                                                 l'écran) et matériau (+0x14 : planche des chiffres et icônes) ; 0x30
                                                 octets en natif, champs suivants par leur nom
                                                 EN: base: position (+0x04, X and Y: corner of the counter as a
                                                 percentage of
                                                 the screen) and material (+0x14: digit sheet and icons); 0x30
                                                 bytes on native, following fields by name */
    ubiU8 aUnknown20[0x48 - 0x20];
    ubiU32 ulNbDigits;                        /* +0x48 fond dessiné à partir de 3 (supposé : nombre de chiffres)
                                               * EN: +0x48 background drawn from 3 up (assumed: number of digits) */
    ubiU8 aUnknown4c[0x58 - 0x4c];
    ubiU32 ulState;                           /* +0x58 affiché seulement dans l'état 1
                                               * EN: +0x58 displayed only in state 1 */
} AGO3_tdstDigitalScoreDisplay;
R3_CHECK_OFFSET(AGO3_tdstDigitalScoreDisplay, stPart.p_stMaterial, 0x14);
R3_CHECK_OFFSET(AGO3_tdstDigitalScoreDisplay, ulState, 0x58);

#define AGO3_C_ulScoreStateDisplayed 1

/* Sprite 2D d'un chiffre (rectangle à partir de (xX, xY), taille de la rangée)
 * EN: 2D sprite of a digit (rectangle starting at (xX, xY), size of the row) */
static void AGO3_fn_vDrawScoreSprite(AGO3_tdstDigitalScoreDisplay *p_stThis, GLD_tdstViewportAttributes *p_stVpt,
                                     MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xX2, MTH_tdxReal xY2,
                                     MTH_tdxReal xU1, MTH_tdxReal xU2, MTH_tdxReal xV1, MTH_tdxReal xV2)
{
    GLI_vDraw2DSpriteWithPercentAndUVs(p_stVpt, xX, xY, xX2, xY2, xU1, xU2, xV1, xV2, p_stThis->stPart.p_stMaterial);
}

/* 0x273c0 DisplayScore__24AGO3_DigitalScoreDisplayFP27GLD_tdstViewportAttributes_ : fond (à partir de 3 chiffres),
 * deux rangées de chiffres (rangée 1 puis 0 ; chiffres fixes, ou déroulants quand la rangée a une valeur de
 * défilement non nulle), icône de la rangée 1, étiquette.
 * EN: DisplayScore__24AGO3_DigitalScoreDisplayFP27GLD_tdstViewportAttributes_: background (from 3 digits up),
 * two rows of digits (row 1 then 0; fixed digits, or rolling ones when the row has a nonzero
 * scroll value), icon of row 1, label. */
void AGO3_DigitalScoreDisplay_vDisplayScore(AGO3_tdstDigitalScoreDisplay *p_stThis,
                                            GLD_tdstViewportAttributes *p_stVpt)
{
    MTH_tdxReal xX, xY;
    ubiS32 lRow;

    if (p_stThis->ulState != AGO3_C_ulScoreStateDisplayed || AGO3_g_bDigitalScoreVisible == 0)
        return;
    xX = p_stThis->stPart.stPosition.xX;
    xY = p_stThis->stPart.stPosition.xY;
    GLI_vSetGlobalAlpha(AGO3_C_xScoreAlpha);
    if (p_stThis->ulNbDigits >= AGO3_C_ulScoreMinDigitsForBackground)
        AGO3_fn_vDrawScoreSprite(p_stThis, p_stVpt, AGO3_g_a4_xScoreBackgroundRect[0],
                                 AGO3_g_a4_xScoreBackgroundRect[1], AGO3_g_a4_xScoreBackgroundRect[2],
                                 AGO3_g_a4_xScoreBackgroundRect[3], AGO3_g_a4_xScoreBackgroundUV[0],
                                 AGO3_g_a4_xScoreBackgroundUV[2], AGO3_g_a4_xScoreBackgroundUV[1],
                                 AGO3_g_a4_xScoreBackgroundUV[3]);

    for (lRow = AGO3_C_ulScoreNbRows - 1; lRow >= 0; lRow--) {
        const AGO3_tdstScoreSize *p_stSize = &AGO3_g_a2_stScoreDigitSize[lRow];
        MTH_tdxReal xRowY = (lRow == 1) ? xY + AGO3_g_a6_xScoreIconOffset[5] : xY;
        ubiU32 i;

        xRowY = xRowY + AGO3_g_a2_xScoreRowY[lRow];
        if (AGO3_g_a2_xScoreRowRolling[lRow] == 0.0f) {
            /* chiffres fixes | EN: fixed digits */
            for (i = 0; i < AGO3_a2_ulScoreNbDigits[lRow]; i++) {
                const AGO3_tdstScorePos *p_stPos = &AGO3_g_a2_a5_stScoreDigitPos[lRow][i];
                const AGO3_tdstScoreUV *p_stUV = &AGO3_a10_stScoreDigitUV[AGO3_g_a2_a5_ulScoreDigits[lRow][i]];
                MTH_tdxReal xDX = xX + p_stPos->xX, xDY = xRowY + p_stPos->xY;

                AGO3_fn_vDrawScoreSprite(p_stThis, p_stVpt, xDX, xDY, xDX + p_stSize->xWidth,
                                         xDY + p_stSize->xHeight, p_stUV->xU, AGO3_stScoreDigitCell.xU + p_stUV->xU,
                                         p_stUV->xV, AGO3_stScoreDigitCell.xV + p_stUV->xV);
            }
        } else {
            /* chiffres déroulants : valeur réelle, la partie fractionnaire fait glisser la planche
             * EN: rolling digits: float value, the fractional part slides the sheet */
            for (i = 0; i < AGO3_a2_ulScoreNbDigits[lRow]; i++) {
                const AGO3_tdstScorePos *p_stPos = &AGO3_g_a2_a5_stScoreDigitPos[lRow][i];
                MTH_tdxReal xValue = AGO3_g_a2_a5_xScoreRollingDigits[lRow][i];
                MTH_tdxReal xFrac;
                ubiU32 ulDigit;

                if (xValue < 0.0f)
                    xValue = xValue + AGO3_C_xScoreDigits;
                ulDigit = AGO3_fn_ulFloatToU32(xValue);
                xFrac = xValue - (MTH_tdxReal)ulDigit;
                if (ulDigit != AGO3_C_ulScoreLastDigit) {
                    const AGO3_tdstScoreUV *p_stUV = &AGO3_a10_stScoreDigitUV[ulDigit];
                    MTH_tdxReal xDX = xX + p_stPos->xX, xDY = xRowY + p_stPos->xY;
                    MTH_tdxReal xRoll = AGO3_C_xScoreDigitRoll * xFrac;

                    AGO3_fn_vDrawScoreSprite(p_stThis, p_stVpt, xDX, xDY, xDX + p_stSize->xWidth,
                                             xDY + p_stSize->xHeight, p_stUV->xU,
                                             AGO3_stScoreDigitCell.xU + p_stUV->xU, p_stUV->xV - xRoll,
                                             (AGO3_stScoreDigitCell.xV + p_stUV->xV) - xRoll);
                } else {
                    /* 9 -> 0 : haut du sprite = début du 0, bas = fin du 9
                     * EN: 9 -> 0: top of the sprite = start of the 0, bottom = end of the 9 */
                    MTH_tdxReal xSplit = xFrac * p_stSize->xHeight;
                    MTH_tdxReal xRoll = AGO3_C_xScoreDigitRoll * (1.0f - xFrac);
                    MTH_tdxReal xDX = xX + p_stPos->xX, xDY = xRowY + p_stPos->xY;
                    const AGO3_tdstScoreUV *p_stZero = &AGO3_a10_stScoreDigitUV[0];
                    const AGO3_tdstScoreUV *p_stNine = &AGO3_a10_stScoreDigitUV[AGO3_C_ulScoreLastDigit];

                    AGO3_fn_vDrawScoreSprite(p_stThis, p_stVpt, xDX, xDY, xDX + p_stSize->xWidth, xSplit + xDY,
                                             p_stZero->xU, p_stZero->xU + AGO3_stScoreDigitCell.xU,
                                             p_stZero->xV + xRoll,
                                             (p_stZero->xV + AGO3_stScoreDigitCell.xV) - AGO3_g_xScoreRollOffset);
                    xDX = xX + p_stPos->xX;
                    xDY = xRowY + p_stPos->xY;
                    AGO3_fn_vDrawScoreSprite(p_stThis, p_stVpt, xDX, xSplit + xDY, xDX + p_stSize->xWidth,
                                             xDY + p_stSize->xHeight, p_stNine->xU,
                                             p_stNine->xU + AGO3_stScoreDigitCell.xU, p_stNine->xV,
                                             AGO3_g_xScoreRollOffset + (p_stNine->xV + xRoll));
                }
            }
        }
        if (lRow == 1) {
            const AGO3_tdstScoreIconUV *p_stIcon = &AGO3_a8_stScoreIconUV[AGO3_g_ulScoreIconIndex];
            MTH_tdxReal xIX = xX + AGO3_g_a6_xScoreIconOffset[0];
            MTH_tdxReal xIY = AGO3_g_a2_xScoreRowY[lRow] + (xY + AGO3_g_a6_xScoreIconOffset[5]);

            AGO3_fn_vDrawScoreSprite(p_stThis, p_stVpt, xIX, xIY, xIX + AGO3_g_a4_xScoreIconSize[2],
                                     xIY + AGO3_g_a4_xScoreIconSize[3], p_stIcon->xU1, p_stIcon->xU2,
                                     p_stIcon->xV1, p_stIcon->xV2);
        }
    }

    /* étiquette | EN: label */
    xY = xY + AGO3_g_a2_xScoreRowY[0];
    AGO3_fn_vDrawScoreSprite(p_stThis, p_stVpt, xX, xY, xX + AGO3_g_a4_xScoreIconSize[0],
                             xY + AGO3_g_a4_xScoreIconSize[1], AGO3_a8_stScoreIconUV[0].xU1,
                             AGO3_a8_stScoreIconUV[0].xU2, AGO3_a8_stScoreIconUV[0].xV1,
                             AGO3_a8_stScoreIconUV[0].xV2);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
MTH_tdxReal AGO3_g_a4_xScoreBackgroundUV[4] = {0, 0x1.7000000000000p-1f, 0x1.c800000000000p-1f, 0x1.fc00000000000p-1f};   /* données+0xaff0 */
MTH_tdxReal AGO3_g_xScoreRollOffset;   /* données+0x16949c */
#endif /* R3_NATIVE */
