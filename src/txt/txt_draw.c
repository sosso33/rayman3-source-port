/*
 * txt_draw.c — module TXT : dessin des textes avec les polices bitmap (caractères, lignes, chaînes numérotées),
 * mesure d'un texte, commandes de mise en forme.
 *
 * Un texte peut contenir des commandes « \x… » :
 *   \l          fin de ligne                         \jl \jc \jr  alignement (en tête de ligne)
 *   \fN:        police N                             \cR:V:B:     couleur (0 à 255 ; 0:0:0 : celle de la chaîne)
 *   \wN: \hN:   échelle horizontale / verticale (N / 204)          \zN:  les deux
 *   \sX:        facteur d'avance (réel)              \b           clignotement de la couleur
 * Le paramètre finit au séparateur TXT_g_cFieldSeparator (':') ; à défaut, au « \ » suivant. Toute autre lettre
 * après « \ » est dessinée telle quelle, barre oblique comprise.
 * Coordonnées : une chaîne numérotée est placée en millièmes de la fenêtre ; les tailles des caractères sont en
 * pixels d'une fenêtre de 640 × 480 (0,0015625 = 1/640, 0,0020833 = 1/480), corrigées par TXT_g_xRatioX/Y.
 * Globales : src/txt/globals.tsv.
 *
 * EN: txt_draw.c — TXT module: drawing texts with the bitmap fonts (characters, lines, numbered strings),
 * measuring a text, formatting commands.
 *
 * A text may contain "\x…" commands:
 *   \l          end of line                          \jl \jc \jr  alignment (at the start of a line)
 *   \fN:        font N                           \cR:V:B:     color (0 to 255; 0:0:0: that of the string)
 *   \wN: \hN:   horizontal / vertical scale (N / 204)             \zN:  both
 *   \sX:        advance factor (float)               \b           color blinking
 * The parameter ends at the separator TXT_g_cFieldSeparator (':'); failing that, at the next "\". Any other
 * letter after "\" is drawn as is, backslash included.
 * Coordinates: a numbered string is placed in thousandths of the window; character sizes are in pixels of a
 * 640 × 480 window (0.0015625 = 1/640, 0.0020833 = 1/480), corrected by TXT_g_xRatioX/Y.
 * Globals: src/txt/globals.tsv.
 */
#include "txt.h"
#include "../gli/gli.h"
#include "../tex/tex.h"
#include "../platform/r3_port.h"
#include <stdint.h>

/* fonctions d'autres modules (gli.h ne les déclare pas)
 * EN: functions of other modules (gli.h does not declare them) */
void GLI_vDraw2DSpriteWithUV(GLD_tdstViewportAttributes *p_stVpt, float xX1, float xX2, float xY1, float xY2,
                             float xU1, float xU2, float xV1, float xV2, GLI_tdstMaterial *p_stMaterial);
void GLI_DRV_fn_vSetMipMapOff(void);
void GLI_DRV_fn_vSetMipMapOn(void);
ubiS32 Erm_fn_iMessageBox(char *szText, char *szTitle, ubiU32 ulStyle);

extern MTH_tdxReal TXT_g_xRatioY;
extern MTH_tdxReal TXT_g_xRatioX;
extern MTH_tdxReal TXT_g_xAdvanceScale;
extern GLD_tdstViewportAttributes *TXT_g_p_stCurrentViewport;
extern GLI_tdstMaterial *TXT_g_p_stFontMaterial;
extern MTH_tdxReal TXT_g_xScaleY;
extern MTH_tdxReal TXT_g_xScaleX;
extern ubiU8 TXT_g_ucCurrentFont;
extern ubiU8 TXT_g_ucCurrentTexture;
extern _JFFTXT TXT_g_a_stStrings[TXT_C_lMaxStrings];
extern ubiS32 TXT_g_bMeasureOnly;
extern ubiU8 TXT_g_ucDrawState;
extern TXT_tdstFont TXT_g_a_stFonts[TXT_C_lNbFonts];
extern GLI_tdstTexture *TXT_g_a_p_stFontTextures[TXT_C_lNbFontTextures];
extern GLI_tdstTexture *TXT_g_p_stCurrentTexture;
extern MTH_tdxReal TXT_g_xInvTextureWidth;
extern MTH_tdxReal TXT_g_xInvTextureHeight;
extern ubiU8 TXT_g_ucPreviousChar;
extern MTH_tdxReal TXT_g_xLineHeight;
extern MTH_tdxReal TXT_g_a4_xBoundingBox[4];
extern GEO_tdstColor TXT_g_stTextColor;
extern ubiS32 TXT_g_bJitter;
extern MTH_tdxReal TXT_g_xBlinkTime;
extern char TXT_g_szLineBuffer[300];
extern char TXT_g_cFieldSeparator;
extern ubiS32 TXT_g_bShowBadTextMessage;
extern char TXT_g_szWorkaroundText[1000];
extern ubiU8 TXT_g_ucFrameState;
extern ubiU8 AGO_g_ucCurrentViewportId;

/* Boîte englobante (TXT_g_a4_xBoundingBox) | EN: Bounding box (TXT_g_a4_xBoundingBox) */
#define TXT_C_lBoxLeft 0
#define TXT_C_lBoxTop 1
#define TXT_C_lBoxRight 2
#define TXT_C_lBoxBottom 3

/* Alignement d'une ligne (\jl, \jr, \jc) | EN: Alignment of a line (\jl, \jr, \jc) */
#define TXT_C_ucAlignLeft 1
#define TXT_C_ucAlignRight 2
#define TXT_C_ucAlignCenter 3

#define TXT_C_ucModeJitter 0x80               /* _JFFTXT.ucMode : lettres qui tremblent
                                               * EN: _JFFTXT.ucMode: trembling letters */
#define TXT_C_ucModeNoFrameFlag 0x40          /* _JFFTXT.ucMode : voir TXT_g_ucFrameState (rôle inconnu)
                                               * EN: _JFFTXT.ucMode: see TXT_g_ucFrameState (role unknown) */

#define TXT_C_xPixelX (1.0f / 640.0f)         /* 0,0015625 : pixel de police en largeur de fenêtre
                                               * EN: 0.0015625: font pixel in window widths */
#define TXT_C_xPixelY 0.0020832999143749475f  /* ≈ 1/480 : pixel de police en hauteur de fenêtre
                                               * EN: ≈ 1/480: font pixel in window heights */
#define TXT_C_xReferenceAspect 0.75f
#define TXT_C_xScaleUnit 0.0049019609577953815f /* 1/204 : unité des commandes \w, \h, \z
                                                 * EN: 1/204: unit of the \w, \h, \z commands */
#define TXT_C_xColorUnit 0.003921568859368563f  /* 1/255 */
#define TXT_C_xMissingCharWidth 16.0f
#define TXT_C_xMissingCharHeight 66.0f
#define TXT_C_xLineSpacing 4.0f
#define TXT_C_xPerThousand 1000.0f
#define TXT_C_xBlinkStep 0.016f
#define TXT_C_xJitter 0.7f                    /* amplitude du tremblement (fraction de la taille du caractère)
                                               * EN: amplitude of the trembling (fraction of the character size) */
#define TXT_C_xRandMax 32767.0f
#define TXT_C_xFieldBufferSize 608            /* tampon d'un paramètre de commande (pile de l'original) ; dans
                                                * ComputePixelWidthAndHeightOfString, l'original n'a que 8 octets avant
                                                * le temporaire de conversion entier → réel : un paramètre de \w, \h ou
                                                * \z de 8 caractères ou plus y est écrasé (non reproduit)
                                                * EN: buffer for a command parameter (stack of the original); in
                                                * ComputePixelWidthAndHeightOfString, the original has only 8 bytes
                                                * before
                                                * the integer → float conversion temporary: a parameter of \w, \h or
                                                * \z of 8 characters or more is overwritten there (not reproduced) */

static const char TXT_C_szLineBreak[] = "\\l";

/* fsel du PowerPC : a si xTest >= 0 (y compris -0), sinon b (NaN compris)
 * EN: PowerPC fsel: a if xTest >= 0 (including -0), otherwise b (NaN included) */
static MTH_tdxReal TXT_fn_xSelect(MTH_tdxReal xTest, MTH_tdxReal xA, MTH_tdxReal xB)
{
    return (xTest >= 0.0f) ? xA : xB;
}

/* Premier caractère c de p_szText, NULL si la chaîne finit avant (boucle de l'original : pas strchr, qui
 * trouverait le zéro final si c est nul)
 * EN: First character c of p_szText, NULL if the string ends before (the original's loop: not strchr, which
 * would find the terminating zero if c is null) */
static char *TXT_fn_pszFindChar(char *p_szText, char c)
{
    while (*p_szText != 0 && *p_szText != c)
        p_szText++;
    return (*p_szText != 0) ? p_szText : NULL;
}

/* Longueur p_szEnd - p_szStart sur 32 bits, comme l'original même si p_szEnd est NULL (paramètre sans fin)
 * EN: Length p_szEnd - p_szStart on 32 bits, like the original even if p_szEnd is NULL (parameter without end) */
static ubiU32 TXT_fn_ulSpan(const char *p_szStart, const char *p_szEnd)
{
    return (ubiU32)((uintptr_t)p_szEnd - (uintptr_t)p_szStart);
}

/* Recopie le paramètre [p_szStart, p_szEnd[ dans a_cField, terminé par un zéro
 * EN: Copies parameter [p_szStart, p_szEnd[ into a_cField, zero-terminated */
static void TXT_fn_vCopyField(char *a_cField, char *p_szStart, char *p_szEnd)
{
    ubiU32 ulLength = TXT_fn_ulSpan(p_szStart, p_szEnd);

    if (ulLength != 0)
        memcpy(a_cField, p_szStart, ulLength);
    a_cField[ulLength] = 0;
}

/* Entier décimal d'un paramètre (atoi sans signe ni contrôle des chiffres, comme l'original)
 * EN: Decimal integer of a parameter (atoi without sign or digit checking, like the original) */
static ubiS32 TXT_fn_lFieldValue(const char *p_szField)
{
    ubiS32 lValue = 0;

    while (*p_szField != 0)
        lValue = (signed char)*p_szField++ + lValue * 10 - '0';
    return lValue;
}

/* Longueur du paramètre recopié, plus son séparateur | EN: Length of the copied parameter, plus its separator */
static ubiU32 TXT_fn_ulFieldSkip(const char *a_cField)
{
    ubiU32 ulLength = 0;

    while (a_cField[ulLength] != 0)
        ulLength++;
    return ulLength + 1;
}

/* Longueur d'une chaîne sur 16 bits | EN: Length of a string on 16 bits */
static ubiU16 TXT_fn_uwLength(const ubiU8 *p_szText)
{
    ubiU32 ulLength = 0;

    while (p_szText[ulLength] != 0)
        ulLength++;
    return (ubiU16)ulLength;
}

/* Largeur à l'écran d'un caractère pour la mesure (16 s'il manque)
 * EN: On-screen width of a character for measuring (16 if it is missing) */
static MTH_tdxReal TXT_fn_xMeasureCharWidth(const TXT_tdstFontChar *p_stChar, MTH_tdxReal xScaleX)
{
    if (!p_stChar->bDefined)
        return TXT_C_xMissingCharWidth;
    return xScaleX * (TXT_g_xRatioX * ((MTH_tdxReal)p_stChar->uwWidth
                                       * (TXT_C_xPixelX * (MTH_tdxReal)TXT_g_p_stCurrentViewport->ulWidth)));
}

/* 0x16a760 — largeur (la plus longue ligne) et hauteur à l'écran d'un texte avec ses commandes, sans le dessiner ;
 * renvoie (reste de f1) l'échelle horizontale atteinte à la fin du texte
 * EN: on-screen width (the longest line) and height of a text with its commands, without drawing it; returns
 * (leftover of f1) the horizontal scale reached at the end of the text */
MTH_tdxReal ComputePixelWidthAndHeightOfString(ubiU8 *p_szText, MTH_tdxReal *p_xWidth, MTH_tdxReal *p_xHeight)
{
    MTH_tdxReal xScaleX = TXT_g_xScaleX;
    MTH_tdxReal xScaleY = TXT_g_xScaleY;
    MTH_tdxReal xMaxWidth = 0.0f, xLineWidth = 0.0f, xHeight = 0.0f, xLineHeight = 0.0f;
    ubiU8 ucFont = TXT_g_ucCurrentFont;
    ubiU16 uwLength = TXT_fn_uwLength(p_szText);
    ubiU16 i;
    char a_cField[TXT_C_xFieldBufferSize];

    for (i = 0; i < uwLength; i++) {
        TXT_tdstFont *p_stFont;
        ubiU8 ucChar = p_szText[i];

        if (ucChar == '\\') {
            char *p_szCommand, *p_szStart, *p_szEnd;

            i++;
            p_szCommand = (char *)&p_szText[i];
            p_szStart = p_szCommand + 1;
            switch (*p_szCommand) {
            case 'b':
                break;
            case 'l':
                xMaxWidth = TXT_fn_xSelect(xMaxWidth - xLineWidth, xMaxWidth, xLineWidth);
                xHeight = xHeight + (TXT_C_xLineSpacing + xLineHeight); /* xLineHeight non remise à 0
                                                                         * EN: xLineHeight not reset to 0 */
                xLineWidth = 0.0f;
                break;
            case 'j':
                i++;
                break;
            case 'c':
                /* trois composantes : deux finies par ':', la dernière par le séparateur ou « \ »
                 * EN: three components: two ended by ':', the last by the separator or "\" */
                p_szEnd = TXT_fn_pszFindChar(p_szStart, ':');
                i = (ubiU16)(i + TXT_fn_ulSpan(p_szStart, p_szEnd) + 1);
                p_szStart = p_szEnd + 1;
                p_szEnd = TXT_fn_pszFindChar(p_szStart, ':');
                i = (ubiU16)(i + TXT_fn_ulSpan(p_szStart, p_szEnd) + 1);
                p_szStart = p_szEnd + 1;
                p_szEnd = TXT_fn_pszFindChar(p_szStart, TXT_g_cFieldSeparator);
                if (p_szEnd == NULL)
                    p_szEnd = TXT_fn_pszFindChar(p_szStart, '\\');
                i = (ubiU16)(i + TXT_fn_ulSpan(p_szStart, p_szEnd) + 1);
                break;
            case 'f':
            case 'z':
            case 'w':
            case 'h':
            case 's':
                p_szEnd = TXT_fn_pszFindChar(p_szStart, TXT_g_cFieldSeparator);
                if (p_szEnd == NULL)
                    p_szEnd = TXT_fn_pszFindChar(p_szStart, '\\');
                TXT_fn_vCopyField(a_cField, p_szStart, p_szEnd);
                switch (*p_szCommand) {
                case 'f':
                    ucFont = (ubiU8)TXT_fn_lFieldValue(a_cField);
                    break;
                case 'z':
                    xScaleX = TXT_C_xScaleUnit * (MTH_tdxReal)TXT_fn_lFieldValue(a_cField);
                    xScaleY = TXT_C_xScaleUnit * (MTH_tdxReal)TXT_fn_lFieldValue(a_cField);
                    break;
                case 'w':
                    xScaleX = TXT_C_xScaleUnit * (MTH_tdxReal)TXT_fn_lFieldValue(a_cField);
                    break;
                case 'h':
                    xScaleY = TXT_C_xScaleUnit * (MTH_tdxReal)TXT_fn_lFieldValue(a_cField);
                    break;
                }
                i = (ubiU16)(i + TXT_fn_ulFieldSkip(a_cField));
                break;
            default:
                /* commande inconnue : la barre oblique et la lettre sont mesurées
                 * EN: unknown command: the backslash and the letter are measured */
                p_stFont = &TXT_g_a_stFonts[ucFont];
                xLineWidth = xLineWidth + TXT_fn_xMeasureCharWidth(&p_stFont->a_stChars[p_szText[i - 1]], xScaleX);
                xLineWidth = xLineWidth + TXT_fn_xMeasureCharWidth(&p_stFont->a_stChars[(ubiU8)*p_szCommand],
                                                                   xScaleX);
                break;
            }
        } else {
            TXT_tdstFontChar *p_stChar = &TXT_g_a_stFonts[ucFont].a_stChars[ucChar];
            MTH_tdxReal xCharHeight;

            xLineWidth = xLineWidth + TXT_fn_xMeasureCharWidth(p_stChar, xScaleX);
            if (!p_stChar->bDefined) {
                xCharHeight = TXT_C_xMissingCharHeight;
            } else {
                MTH_tdxReal xVptHeight = (MTH_tdxReal)TXT_g_p_stCurrentViewport->ulHeight;
                MTH_tdxReal xBody = TXT_g_xRatioY * ((MTH_tdxReal)p_stChar->uwHeight * (TXT_C_xPixelY * xVptHeight));
                MTH_tdxReal xOffset = TXT_C_xPixelY * (xVptHeight * (MTH_tdxReal)p_stChar->wYOffset);

                xCharHeight = xScaleY * R3_FMA(TXT_g_xRatioY, xOffset, xBody);
            }
            if (xCharHeight > xLineHeight)
                xLineHeight = xCharHeight;
        }
    }
    *p_xWidth = TXT_fn_xSelect(xMaxWidth - xLineWidth, xMaxWidth, xLineWidth);
    *p_xHeight = xHeight + xLineHeight;
    return xScaleX;
}

/* Pose la texture de police ucTexture sur le matériau des polices (si ce n'est déjà fait)
 * EN: Sets font texture ucTexture on the font material (if not already done) */
static void TXT_fn_vSelectFontTexture(ubiU8 ucTexture)
{
    if (ucTexture == TXT_g_ucCurrentTexture)
        return;
    TXT_g_ucCurrentTexture = ucTexture;
    TXT_g_p_stCurrentTexture = TXT_g_a_p_stFontTextures[ucTexture];
    TEX_fn_vSetTextureCaps(TXT_g_p_stCurrentTexture, TEX_fn_lGetTextureCaps(TXT_g_p_stCurrentTexture) | 512);
    GLI_xSetMaterialAmbientCoef(TXT_g_p_stFontMaterial, &TXT_g_stTextColor);
    GLI_xSetMaterialTexture(TXT_g_p_stFontMaterial, TXT_g_p_stCurrentTexture);
    TXT_g_xInvTextureWidth = 1.0f / (MTH_tdxReal)TEX_fn_lGetTextureRealWidth(TXT_g_p_stCurrentTexture);
    TXT_g_xInvTextureHeight = 1.0f / (MTH_tdxReal)TEX_fn_lGetTextureRealHeight(TXT_g_p_stCurrentTexture);
}

/* Crénage (en pixels de police mis à l'échelle de la largeur) de ucChar après ucPrevious ; 0 sans paire
 * EN: Kerning (in font pixels scaled to the width) of ucChar after ucPrevious; 0 without a pair */
static MTH_tdxReal TXT_fn_xKerning(const TXT_tdstFont *p_stFont, const TXT_tdstFontChar *p_stChar,
                                   ubiU8 ucPrevious, ubiU8 ucChar)
{
    ubiU16 k;

    for (k = 0; k < p_stFont->uwNbKerningPairs; k++) {
        const TXT_tdstKerningPair *p_stPair = &p_stFont->a_stKerningPairs[k];

        if (p_stPair->wFirst == ucPrevious && p_stPair->wSecond == ucChar) {
            if (p_stChar->uwKerningWidth == 0)
                return 0.0f;
            return (MTH_tdxReal)p_stChar->uwWidth / (MTH_tdxReal)p_stChar->uwKerningWidth
                   * (MTH_tdxReal)p_stPair->wValue;
        }
    }
    return 0.0f;
}

/* Écart aléatoire entre xBase et 0 (tremblement) | EN: Random deviation between xBase and 0 (trembling) */
static MTH_tdxReal TXT_fn_xJitterFrom(MTH_tdxReal xBase)
{
    return xBase + (-xBase * (MTH_tdxReal)rand()) / TXT_C_xRandMax;
}

/* 0x16c4d0 — dessine un caractère de la police courante en (xX, xY) (ou l'ajoute à la boîte englobante si
 * TXT_g_bMeasureOnly) ; renvoie l'avance jusqu'au caractère suivant (16 si le caractère manque)
 * EN: draws a character of the current font at (xX, xY) (or adds it to the bounding box if
 * TXT_g_bMeasureOnly); returns the advance to the next character (16 if the character is missing) */
MTH_tdxReal fn_fDrawAChar(MTH_tdxReal xX, MTH_tdxReal xY, ubiU8 ucChar)
{
    TXT_tdstFont *p_stFont = &TXT_g_a_stFonts[TXT_g_ucCurrentFont];
    TXT_tdstFontChar *p_stChar = &p_stFont->a_stChars[ucChar];
    GLD_tdstViewportAttributes *p_stVpt;
    MTH_tdxReal xScaleX, xWidth, xHeight, xU, xV, xUWidth, xVHeight, xKerning;

    if (!p_stChar->bDefined)
        return TXT_C_xMissingCharWidth;
    TXT_fn_vSelectFontTexture(p_stChar->ucTexture);

    p_stVpt = TXT_g_p_stCurrentViewport;
    xScaleX = TXT_g_xScaleX;
    xWidth = TXT_g_xRatioX * ((xScaleX * (MTH_tdxReal)p_stChar->uwWidth)
                              * (TXT_C_xPixelX * (MTH_tdxReal)p_stVpt->ulWidth));
    xHeight = TXT_g_xRatioY * ((TXT_g_xScaleY * (MTH_tdxReal)p_stChar->uwHeight)
                               * (TXT_C_xPixelY * (MTH_tdxReal)p_stVpt->ulHeight));
    xU = (MTH_tdxReal)p_stChar->uwU * TXT_g_xInvTextureWidth;
    xV = (MTH_tdxReal)p_stChar->uwV * TXT_g_xInvTextureHeight;
    xUWidth = (MTH_tdxReal)p_stChar->uwWidth * TXT_g_xInvTextureWidth;
    xVHeight = (MTH_tdxReal)p_stChar->uwHeight * TXT_g_xInvTextureHeight;

    if (TXT_g_ucPreviousChar == 0)
        xKerning = 0.0f;
    else
        xKerning = TXT_fn_xKerning(p_stFont, p_stChar, TXT_g_ucPreviousChar, ucChar);

    xY = xY - xHeight;
    xX = R3_FMA(xScaleX, xKerning, xX);
    xY = R3_FMA(TXT_g_xRatioY,
                TXT_C_xPixelY * ((MTH_tdxReal)p_stVpt->ulHeight * (TXT_g_xScaleY * (MTH_tdxReal)p_stChar->wYOffset)),
                xY);

    if (TXT_g_bMeasureOnly == 0) {
        if (TXT_g_bJitter != 0) {
            MTH_tdxReal xX1, xX2, xY1, xY2, xSavedAlpha;

            xX1 = TXT_fn_xJitterFrom(TXT_C_xJitter * -xWidth);
            xX2 = (TXT_C_xJitter * xWidth * (MTH_tdxReal)rand()) / TXT_C_xRandMax;
            xY1 = TXT_fn_xJitterFrom(TXT_C_xJitter * -xHeight);
            xY2 = (TXT_C_xJitter * xHeight * (MTH_tdxReal)rand()) / TXT_C_xRandMax;
            xSavedAlpha = GLI_vGetGlobalAlpha();
            GLI_vSetGlobalAlpha(80.0f + (120.0f * (MTH_tdxReal)rand()) / TXT_C_xRandMax);
            GLI_vDoTransparentTextureSelection();
            GLI_vDraw2DSpriteWithUV(p_stVpt, xX + xX1, xX2 + (xX + xWidth), xY + xY1, xY2 + (xY + xHeight),
                                    xU + xUWidth, xU, 1.0f - (xV + xVHeight), 1.0f - xV, TXT_g_p_stFontMaterial);
            GLI_vSetGlobalAlpha(xSavedAlpha);
        } else {
            GLI_vDraw2DSpriteWithUV(p_stVpt, xX, xX + xWidth, xY, xY + xHeight, xU + xUWidth, xU,
                                    1.0f - (xV + xVHeight), 1.0f - xV, TXT_g_p_stFontMaterial);
        }
    } else {
        if (xX < TXT_g_a4_xBoundingBox[TXT_C_lBoxLeft])
            TXT_g_a4_xBoundingBox[TXT_C_lBoxLeft] = xX;
        if (xY < TXT_g_a4_xBoundingBox[TXT_C_lBoxTop])
            TXT_g_a4_xBoundingBox[TXT_C_lBoxTop] = xY;
        if (xX + xWidth > TXT_g_a4_xBoundingBox[TXT_C_lBoxRight])
            TXT_g_a4_xBoundingBox[TXT_C_lBoxRight] = xX + xWidth;
        if (xY + xHeight > TXT_g_a4_xBoundingBox[TXT_C_lBoxBottom])
            TXT_g_a4_xBoundingBox[TXT_C_lBoxBottom] = xY + xHeight;
    }
    if (xHeight > TXT_g_xLineHeight)
        TXT_g_xLineHeight = xHeight;
    TXT_g_ucPreviousChar = ucChar;
    return TXT_g_xAdvanceScale * R3_FMA(TXT_g_xScaleX, xKerning, xWidth);
}

/* Fin du paramètre d'une commande (séparateur, sinon « \ ») ; sans séparateur, signale une seule fois le texte
 * fautif (numéro de la chaîne)
 * EN: End of a command parameter (separator, otherwise "\"); without separator, reports the faulty text only
 * once (string number) */
static char *TXT_fn_pszFieldEndOrWarn(char *p_szStart, ubiS32 lStringIndex, _JFFTXT *p_stString)
{
    char *p_szEnd = TXT_fn_pszFindChar(p_szStart, TXT_g_cFieldSeparator);

    if (p_szEnd == NULL) {
        if (TXT_g_bShowBadTextMessage != 0) {
            char szMessage[100];

            TXT_g_bShowBadTextMessage = 0;
            sprintf(szMessage, "Num = %d, String = %s", lStringIndex, p_stString->p_szText);
            Erm_fn_iMessageBox(szMessage, "Bad Text", 0);
        }
        p_szEnd = TXT_fn_pszFindChar(p_szStart, '\\');
    }
    return p_szEnd;
}

/* Couleur du matériau des polices d'après une couleur 0x00RRGGBB
 * EN: Color of the font material from a 0x00RRGGBB color */
static void TXT_fn_vSetTextColorFromRGB(ubiU32 ulColor)
{
    TXT_g_stTextColor.xR = (MTH_tdxReal)((ulColor >> 16) & 0xff) * TXT_C_xColorUnit;
    TXT_g_stTextColor.xG = (MTH_tdxReal)((ulColor >> 8) & 0xff) * TXT_C_xColorUnit;
    TXT_g_stTextColor.xB = (MTH_tdxReal)(ulColor & 0xff) * TXT_C_xColorUnit;
}

/* 0x16b3d0 — dessine une ligne de texte à partir de (xX, xY) en appliquant ses commandes
 * EN: draws a line of text from (xX, xY) applying its commands */
void TXT_vDrawAStringOnLine(MTH_tdxReal xX, MTH_tdxReal xY, ubiU8 *p_szText, _JFFTXT *p_stString)
{
    ubiS32 lStringIndex;
    ubiU16 uwLength, i;
    char a_cField[TXT_C_xFieldBufferSize];

    if (p_stString->ucMode & TXT_C_ucModeJitter)
        TXT_g_bJitter = 1;
    uwLength = TXT_fn_uwLength(p_szText);
    /* numéro de la chaîne (division signée de la différence d'adresses, comme l'original)
     * EN: string number (signed division of the address difference, like the original) */
    lStringIndex = (ubiS32)((ubiS32)((uintptr_t)p_stString - (uintptr_t)TXT_g_a_stStrings) / (ubiS32)sizeof(_JFFTXT));

    for (i = 0; i < uwLength; i++) {
        if (p_szText[i] == '\\') {
            char *p_szCommand, *p_szStart, *p_szEnd;

            i++;
            p_szCommand = (char *)&p_szText[i];
            p_szStart = p_szCommand + 1;
            switch (*p_szCommand) {
            case 'f':
            case 'z':
            case 'w':
            case 'h':
            case 's':
                p_szEnd = TXT_fn_pszFieldEndOrWarn(p_szStart, lStringIndex, p_stString);
                TXT_fn_vCopyField(a_cField, p_szStart, p_szEnd);
                switch (*p_szCommand) {
                case 'f':
                    TXT_g_ucCurrentFont = (ubiU8)TXT_fn_lFieldValue(a_cField);
                    break;
                case 'z':
                    TXT_g_xScaleX = TXT_C_xScaleUnit * (MTH_tdxReal)TXT_fn_lFieldValue(a_cField);
                    TXT_g_xScaleY = TXT_C_xScaleUnit * (MTH_tdxReal)TXT_fn_lFieldValue(a_cField);
                    break;
                case 'w':
                    TXT_g_xScaleX = TXT_C_xScaleUnit * (MTH_tdxReal)TXT_fn_lFieldValue(a_cField);
                    break;
                case 'h':
                    TXT_g_xScaleY = TXT_C_xScaleUnit * (MTH_tdxReal)TXT_fn_lFieldValue(a_cField);
                    break;
                case 's':
                    TXT_g_xAdvanceScale = (MTH_tdxReal)atof(a_cField);
                    break;
                }
                i = (ubiU16)(i + TXT_fn_ulFieldSkip(a_cField));
                break;
            case 'b': {
                /* clignotement : rouge de 0,3 à 1, vert et bleu de 0 à 0,4
                 * EN: blinking: red from 0.3 to 1, green and blue from 0 to 0.4 */
                MTH_tdxReal xSin = (MTH_tdxReal)sin(5.0f * TXT_g_xBlinkTime);
                MTH_tdxReal xGreenBlue = 0.2f + 0.2f * xSin;

                TXT_g_stTextColor.xR = R3_FMA(0.35f, xSin, 0.65f);
                TXT_g_stTextColor.xG = xGreenBlue;
                TXT_g_stTextColor.xB = xGreenBlue;
                GLI_xSetMaterialAmbientCoef(TXT_g_p_stFontMaterial, &TXT_g_stTextColor);
                break;
            }
            case 'c':
                /* rouge et vert finis par ':', bleu par le séparateur (ou « \ »)
                 * EN: red and green ended by ':', blue by the separator (or "\") */
                p_szEnd = TXT_fn_pszFindChar(p_szStart, ':');
                TXT_fn_vCopyField(a_cField, p_szStart, p_szEnd);
                TXT_g_stTextColor.xR = TXT_C_xColorUnit * (MTH_tdxReal)TXT_fn_lFieldValue(a_cField);
                i = (ubiU16)(i + TXT_fn_ulFieldSkip(a_cField));
                p_szStart = p_szEnd + 1;
                p_szEnd = TXT_fn_pszFindChar(p_szStart, ':');
                TXT_fn_vCopyField(a_cField, p_szStart, p_szEnd);
                TXT_g_stTextColor.xG = TXT_C_xColorUnit * (MTH_tdxReal)TXT_fn_lFieldValue(a_cField);
                i = (ubiU16)(i + TXT_fn_ulFieldSkip(a_cField));
                p_szStart = p_szEnd + 1;
                p_szEnd = TXT_fn_pszFieldEndOrWarn(p_szStart, lStringIndex, p_stString);
                TXT_fn_vCopyField(a_cField, p_szStart, p_szEnd);
                TXT_g_stTextColor.xB = TXT_C_xColorUnit * (MTH_tdxReal)TXT_fn_lFieldValue(a_cField);
                i = (ubiU16)(i + TXT_fn_ulFieldSkip(a_cField));
                if (TXT_g_stTextColor.xR == 0.0f && TXT_g_stTextColor.xG == 0.0f && TXT_g_stTextColor.xB == 0.0f)
                    TXT_fn_vSetTextColorFromRGB(p_stString->ulColor);
                GLI_xSetMaterialAmbientCoef(TXT_g_p_stFontMaterial, &TXT_g_stTextColor);
                break;
            default:
                /* commande inconnue : la barre oblique et la lettre sont dessinées
                 * EN: unknown command: the backslash and the letter are drawn */
                xX = xX + fn_fDrawAChar(xX, xY, p_szText[i - 1]);
                xX = xX + fn_fDrawAChar(xX, xY, (ubiU8)*p_szCommand);
                break;
            }
        } else {
            xX = xX + fn_fDrawAChar(xX, xY, p_szText[i]);
        }
        if (TXT_g_bMeasureOnly != 0) {
            if (xX < TXT_g_a4_xBoundingBox[TXT_C_lBoxLeft])
                TXT_g_a4_xBoundingBox[TXT_C_lBoxLeft] = xX;
            if (xX > TXT_g_a4_xBoundingBox[TXT_C_lBoxRight])
                TXT_g_a4_xBoundingBox[TXT_C_lBoxRight] = xX;
        }
    }
    TXT_g_bJitter = 0;
}

/* 0x16a2a0 — dessine une chaîne (plusieurs lignes séparées par « \l », alignées par « \jl », « \jc », « \jr »)
 * EN: draws a string (several lines separated by "\l", aligned by "\jl", "\jc", "\jr") */
void TXT_vDrawString(GLD_tdstViewportAttributes *p_stVpt, _JFFTXT *p_stString)
{
    MTH_tdxReal xAspect, xX, xY;
    char *p_szText, *p_szNextLine;
    ubiU8 ucAlign;

    TXT_g_p_stCurrentViewport = p_stVpt;
    TXT_g_ucCurrentFont = 0;
    TXT_g_xScaleX = 1.0f;
    TXT_g_xScaleY = 1.0f;
    TXT_g_xBlinkTime = TXT_g_xBlinkTime + TXT_C_xBlinkStep;
    TXT_g_xAdvanceScale = 1.0f;
    TXT_g_xRatioX = 1.0f;
    TXT_g_xRatioY = 1.0f;
    xAspect = (MTH_tdxReal)p_stVpt->ulHeight / (MTH_tdxReal)p_stVpt->ulWidth;
    if (xAspect > TXT_C_xReferenceAspect)
        TXT_g_xRatioY = TXT_C_xReferenceAspect / xAspect;
    else if (xAspect < TXT_C_xReferenceAspect)
        TXT_g_xRatioX = xAspect / TXT_C_xReferenceAspect;

    TXT_g_stTextColor.xA = 1.0f;
    TXT_fn_vSetTextColorFromRGB(p_stString->ulColor);
    GLI_xSetMaterialAmbientCoef(TXT_g_p_stFontMaterial, &TXT_g_stTextColor);
    GLI_vSetGlobalAlpha((MTH_tdxReal)p_stString->ucTransparence);

    p_szText = p_stString->p_szText;
    if (p_szText == NULL)
        goto end;
    xY = (p_stString->xY * (MTH_tdxReal)p_stVpt->ulHeight) / TXT_C_xPerThousand;
    if (TXT_g_bMeasureOnly != 0) {
        if (xY < TXT_g_a4_xBoundingBox[TXT_C_lBoxTop])
            TXT_g_a4_xBoundingBox[TXT_C_lBoxTop] = xY;
        if (xY > TXT_g_a4_xBoundingBox[TXT_C_lBoxBottom])
            TXT_g_a4_xBoundingBox[TXT_C_lBoxBottom] = xY;
    }
    TXT_g_ucCurrentTexture = TXT_C_ucNoTexture;
    ucAlign = TXT_C_ucAlignLeft;
    do {
        ubiU16 uwLineLength;
        char *p_szLine;
        MTH_tdxReal xWidth, xHeight, xLetterHeight, xFromChars;

        TXT_g_xLineHeight = 0.0f;
        p_szNextLine = strstr(p_szText, TXT_C_szLineBreak);
        if (p_szNextLine != NULL) {
            uwLineLength = (ubiU16)TXT_fn_ulSpan(p_szText, p_szNextLine);
            p_szNextLine += 2;
        } else {
            uwLineLength = TXT_fn_uwLength((ubiU8 *)p_szText);
        }
        /* recopie sans contrôle de longueur (tampon de 300 octets), comme l'original
         * EN: copies without length check (300-byte buffer), like the original */
        if (uwLineLength != 0)
            memcpy(TXT_g_szLineBuffer, p_szText, uwLineLength);
        TXT_g_szLineBuffer[uwLineLength] = 0;
        p_szLine = TXT_g_szLineBuffer;
        p_szText = p_szNextLine;

        xX = (p_stString->xX * (MTH_tdxReal)p_stVpt->ulWidth) / TXT_C_xPerThousand;
        if (TXT_g_szLineBuffer[0] == '\\' && TXT_g_szLineBuffer[1] == 'j') {
            switch (TXT_g_szLineBuffer[2]) {
            case 'l':
                ucAlign = TXT_C_ucAlignLeft;
                break;
            case 'c':
                ucAlign = TXT_C_ucAlignCenter;
                break;
            case 'r':
                ucAlign = TXT_C_ucAlignRight;
                break;
            }
            p_szLine += 3;
        }
        if (ucAlign == TXT_C_ucAlignRight) {
            ComputePixelWidthAndHeightOfString((ubiU8 *)p_szLine, &xWidth, &xHeight);
            xX = xX - xWidth;
        } else if (ucAlign == TXT_C_ucAlignCenter) {
            ComputePixelWidthAndHeightOfString((ubiU8 *)p_szLine, &xWidth, &xHeight);
            xX = -R3_FMS(0.5f, xWidth, xX);           /* fnmsubs */
        }
        TXT_vDrawAStringOnLine(xX, xY, (ubiU8 *)p_szLine, p_stString);

        /* ligne suivante : la plus grande des hauteurs du « a » et de la ligne, plus 4
         * EN: next line: the greater of the heights of "a" and of the line, plus 4 */
        xFromChars = TXT_C_xLineSpacing + TXT_g_xLineHeight;
        xLetterHeight = TXT_C_xLineSpacing
                        + TXT_g_xScaleY * (MTH_tdxReal)TXT_g_a_stFonts[TXT_g_ucCurrentFont].a_stChars['a'].uwHeight;
        xY = xY + TXT_fn_xSelect(xFromChars - xLetterHeight, xFromChars, xLetterHeight);
    } while (p_szNextLine != NULL);
end:
    TXT_g_xRatioX = 1.0f;
    TXT_g_xRatioY = 1.0f;
}

/* Texte des chaînes à la position particulière (3,50390625 ; 4,26171875) : centré (« \jc »), espaces de début
 * de ligne retirés
 * EN: Text of strings at the particular position (3.50390625; 4.26171875): centered ("\jc"), leading spaces of
 * lines removed */
#define TXT_C_xWorkaroundX 3.50390625
#define TXT_C_xWorkaroundY 4.26171875
#define TXT_C_xWorkaroundDrawX 500.0f
#define TXT_C_xWorkaroundAfterX 130.0f

/* 0x16d200 — dessine les chaînes numérotées de la fenêtre de rendu courante : fondus, cadre, texte
 * EN: draws the numbered strings of the current rendering window: fades, frame, text */
void TXT_vAffiche(GLD_tdstViewportAttributes *p_stVpt, MTH_tdxReal xDeltaTime)
{
    ubiS32 lStep, lString;
    _JFFTXT *p_stString;

    GLI_DRV_fn_vSetMipMapOff();
    lStep = R3_FloatToS32(200.0f * xDeltaTime);
    for (lString = 0, p_stString = TXT_g_a_stStrings; lString < TXT_C_lMaxStrings; lString++, p_stString++) {
        ubiU8 bDraw;

        if (p_stString->ucTransparence == 0 || p_stString->p_szText == NULL)
            continue;
        if (p_stString->ucViewport != AGO_g_ucCurrentViewportId)
            continue;
        bDraw = (ubiU8)fn_bIsEngineInPause() ? p_stString->bDrawDuringPauseGame : 1;
        if (bDraw == 0)
            continue;

        /* fondus | EN: fades */
        if (p_stString->ucMode & TXT_C_ucModeFadeIn) {
            ubiS32 lValue = p_stString->ucTransparence + lStep;

            if (lValue >= 255) {
                p_stString->ucMode &= (ubiU8)~TXT_C_ucModeFadeIn;
                lValue = 255;
            }
            p_stString->ucTransparence = (ubiU8)lValue;
        } else if (p_stString->ucMode & TXT_C_ucModeFadeOut) {
            ubiS32 lValue = p_stString->ucTransparence - lStep;

            if (lValue <= 0) {
                p_stString->ucMode &= (ubiU8)~TXT_C_ucModeFadeOut;
                lValue = 0;
            }
            p_stString->ucTransparence = (ubiU8)lValue;
        }

        /* cadre : mesure de la chaîne, puis cadre autour (coordonnées de -1 à 1)
         * EN: frame: measure of the string, then frame around it (coordinates from -1 to 1) */
        if (p_stString->ucMode & TXT_C_ucModeFrame) {
            MTH_tdxReal a2_xTopLeft[2], a2_xBottomRight[2], xX0, xY0;

            TXT_g_ucDrawState = 0;
            TXT_g_ucFrameState = (p_stString->ucMode & TXT_C_ucModeNoFrameFlag) == 0;
            xX0 = 0.001f * (p_stString->xX * (MTH_tdxReal)p_stVpt->ulWidth);
            xY0 = 0.001f * (p_stString->xY * (MTH_tdxReal)p_stVpt->ulHeight);
            TXT_g_ucCurrentTexture = TXT_C_ucNoTexture;
            TXT_g_xAdvanceScale = 1.0f;
            TXT_g_xScaleX = 1.0f;
            TXT_g_a4_xBoundingBox[TXT_C_lBoxRight] = xX0;
            TXT_g_xScaleY = 1.0f;
            TXT_g_a4_xBoundingBox[TXT_C_lBoxLeft] = xX0;
            TXT_g_ucCurrentFont = 0;
            TXT_g_bMeasureOnly = 1;
            TXT_g_a4_xBoundingBox[TXT_C_lBoxBottom] = xY0;
            TXT_g_a4_xBoundingBox[TXT_C_lBoxTop] = xY0;
            TXT_vDrawString(p_stVpt, p_stString);

            TXT_g_ucCurrentTexture = TXT_C_ucNoTexture;
            TXT_g_bMeasureOnly = 0;
            TXT_g_xScaleX = 1.0f;
            TXT_g_xAdvanceScale = 1.0f;
            TXT_g_xScaleY = 1.0f;
            TXT_g_ucCurrentFont = 0;
            a2_xTopLeft[0] = 100.0f * TXT_g_a4_xBoundingBox[TXT_C_lBoxLeft] / (MTH_tdxReal)p_stVpt->ulWidth - 1.0f;
            a2_xBottomRight[0] = 1.0f + 100.0f * TXT_g_a4_xBoundingBox[TXT_C_lBoxRight] / (MTH_tdxReal)p_stVpt->ulWidth;
            a2_xTopLeft[1] = 100.0f * TXT_g_a4_xBoundingBox[TXT_C_lBoxTop] / (MTH_tdxReal)p_stVpt->ulHeight - 1.0f;
            a2_xBottomRight[1] = 1.0f + 100.0f * TXT_g_a4_xBoundingBox[TXT_C_lBoxBottom] / (MTH_tdxReal)p_stVpt->ulHeight;
            GLI_vDisplayFrame(a2_xTopLeft, a2_xBottomRight, 0.7f * (MTH_tdxReal)p_stString->ucTransparence, p_stVpt);
            TXT_g_ucDrawState = 1;
            TXT_g_ucFrameState = 1;
        }

        GLI_vSetGlobalAlpha((MTH_tdxReal)p_stString->ucTransparence);
        if (p_stString->xX == TXT_C_xWorkaroundX && p_stString->xY == TXT_C_xWorkaroundY) {
            char *p_szSaved = p_stString->p_szText;
            char *p_szSource = p_szSaved;
            char *p_szDest = TXT_g_szWorkaroundText + 3;
            ubiU8 bLineStart = 1;

            strcpy(TXT_g_szWorkaroundText, "\\jc");
            for (; *p_szSource != 0; p_szSource++) {
                if (!bLineStart || *p_szSource != ' ') {
                    *p_szDest++ = *p_szSource;
                    bLineStart = 0;
                }
                if (p_szSource[0] == '\\' && p_szSource[1] == 'l') {
                    *p_szDest++ = 'l';
                    bLineStart = 1;
                    p_szSource++;
                }
            }
            *p_szDest = 0;
            p_stString->p_szText = TXT_g_szWorkaroundText;
            p_stString->xX = TXT_C_xWorkaroundDrawX;
            TXT_vDrawString(p_stVpt, p_stString);
            p_stString->xX = TXT_C_xWorkaroundAfterX;   /* position d'origine non rétablie : le texte d'origine sera
                                                           * dessiné en x = 130 aux images suivantes
                                                           * EN: original position not restored: the original text
                                                           * will be
                                                           * drawn at x = 130 in the following frames */
            p_stString->p_szText = p_szSaved;
        } else {
            TXT_vDrawString(p_stVpt, p_stString);
        }
    }
    GLI_DRV_fn_vSetMipMapOn();
    TXT_g_ucDrawState = 0;
}

/* Valeur d'un chiffre hexadécimal (0 pour tout autre caractère)
 * EN: Value of a hexadecimal digit (0 for any other character) */
static ubiU8 fn_ucHexDigit(ubiU8 ucChar)
{
    if (ucChar >= '0' && ucChar <= '9')
        return (ubiU8)(ucChar - '0');
    if (ucChar >= 'A' && ucChar <= 'F')
        return (ubiU8)(ucChar - 'A' + 10);
    if (ucChar >= 'a' && ucChar <= 'f')
        return (ubiU8)(ucChar - 'a' + 10);
    return 0;
}

/* 0x1dfac0 — entier des 8 premiers chiffres hexadécimaux d'une chaîne (zone de la bibliothèque de son ; rangée
 * ici avec les fonctions de chaînes)
 * EN: integer of the first 8 hexadecimal digits of a string (area of the sound library; placed here with the
 * string functions) */
ubiS32 fn_s32StringHexa2Int(const char *p_szHexa)
{
    const ubiU8 *p_ucHexa = (const ubiU8 *)p_szHexa;
    ubiU32 ulValue = 0;
    ubiS32 i;

    for (i = 0; i < 8; i++)
        ulValue |= (ubiU32)fn_ucHexDigit(p_ucHexa[i]) << (28 - 4 * i);
    return (ubiS32)ulValue;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
MTH_tdxReal TXT_g_a4_xBoundingBox[4];   /* données+0x1fafd0 */
GLI_tdstTexture *TXT_g_a_p_stFontTextures[TXT_C_lNbFontTextures];   /* données+0x1faff8 */
TXT_tdstFont TXT_g_a_stFonts[TXT_C_lNbFonts];   /* données+0x1fb0c4 */
ubiS32 TXT_g_bJitter;   /* données+0x1f8b14 */
ubiS32 TXT_g_bShowBadTextMessage = 1;   /* données+0x44f4 */
char TXT_g_cFieldSeparator = 0x3au;   /* données+0x11c58 */
GLI_tdstTexture *TXT_g_p_stCurrentTexture;   /* données+0x1f8c88 */
GEO_tdstColor TXT_g_stTextColor;   /* données+0x1f8b38 */
char TXT_g_szLineBuffer[300];   /* données+0x1f8b4c */
char TXT_g_szWorkaroundText[1000];   /* données+0x1f8c98 */
ubiU8 TXT_g_ucFrameState = 0x1u;   /* données+0xae40 */
ubiU8 TXT_g_ucPreviousChar;   /* données+0x1f8b34 */
MTH_tdxReal TXT_g_xBlinkTime;   /* données+0x1f8b10 */
MTH_tdxReal TXT_g_xInvTextureHeight;   /* données+0x1f8c80 */
MTH_tdxReal TXT_g_xInvTextureWidth;   /* données+0x1f8c84 */
MTH_tdxReal TXT_g_xLineHeight;   /* données+0x1f8b48 */
#endif /* R3_NATIVE */
