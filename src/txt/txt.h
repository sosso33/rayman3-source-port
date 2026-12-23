/*
 * txt.h — module TXT (textes affichés à l'écran : chaînes numérotées et affichage direct).
 * Dispositions d'après les accès du code.
 * EN: txt.h — TXT module (texts displayed on screen: numbered strings and direct display).
 * Layouts based on the code's accesses.
 */
#ifndef R3_TXT_H
#define R3_TXT_H

#include "../platform/r3_base.h"
#include "../gam/gam.h"


/* Fonctions sans préfixe de type (TXT_GetBoundingBox…, TXT_ChangeDefaultColor, TXT_Pause…) : le banc compare
 * r3 en entier ; elles renvoient donc ce que l'original y laisse, bien que leur résultat ne serve pas.
 * EN: Functions without a type prefix (TXT_GetBoundingBox…, TXT_ChangeDefaultColor, TXT_Pause…): the test bench
 * compares the whole of r3; they therefore return what the original leaves there, although their result is
 * unused. */

/* Une chaîne à afficher (_JFFTXT, 40 octets) | EN: A string to display (_JFFTXT, 40 bytes) */
typedef struct _JFFTXT {
    char *p_szText;                           /* +0x00 */
    MTH_tdxReal xX;                           /* +0x04 */
    MTH_tdxReal xY;                           /* +0x08 */
    MTH_tdxReal xSize;                        /* +0x0c (supposé ; z de la position donnée à JFFTXT_vAddText)
                                               * EN: +0x0c (assumed; z of the position given to JFFTXT_vAddText) */
    MTH_tdxReal xSize3D;                      /* +0x10 taille d'un texte 3D (MJ_JFFTXT_vAddText3D, supposé)
                                               * EN: +0x10 size of a 3D text (MJ_JFFTXT_vAddText3D, assumed) */
    ubiU32 ulColor;                           /* +0x14 0x00RRGGBB */
    ubiU8 ucTransparence;                     /* +0x18 */
    ubiU8 ucUnknown19;                        /* +0x19 */
    ubiU8 ucMode;                             /* +0x1a fondu (1 : entrée, 2 : sortie) et TXT_C_ucModeFrame
                                               * EN: +0x1a fade (1: in, 2: out) and TXT_C_ucModeFrame */
    ubiU8 ucUnknown1b;
    ubiU32 ulFrameValue;                      /* +0x1c valeur du cadre (JFFTXT_C_lSetFrame ; non relue)
                                               * EN: +0x1c frame value (JFFTXT_C_lSetFrame; not reread) */
    ubiU8 ucShadow;                           /* +0x20 ombre, 0 à 3 (JFFTXT_C_lSetShadow ; non relue)
                                               * EN: +0x20 shadow, 0 to 3 (JFFTXT_C_lSetShadow; not reread) */
    ubiU8 ucViewport;                         /* +0x21 fenêtre de rendu (255 : fenêtre par défaut)
                                               * EN: +0x21 rendering window (255: default window) */
    ubiU8 bDrawDuringPauseGame;               /* +0x22 (supposé) | EN: +0x22 (assumed) */
    ubiU8 bDrawDuringPauseInventory;          /* +0x23 (supposé) | EN: +0x23 (assumed) */
    ubiU8 ucUnknown24;                        /* +0x24 mis à 1 par JFFTXT_vAddText
                                               * EN: +0x24 set to 1 by JFFTXT_vAddText */
    ubiU8 aUnknown25[3];
} _JFFTXT;
R3_CHECK_OFFSET(_JFFTXT, ulColor, 0x14);
R3_CHECK_OFFSET(_JFFTXT, ucMode, 0x1a);
R3_CHECK_OFFSET(_JFFTXT, ulFrameValue, 0x1c);
R3_CHECK_OFFSET(_JFFTXT, bDrawDuringPauseInventory, 0x23);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(_JFFTXT) == 40, "_JFFTXT");
#endif

#define TXT_C_lMaxStrings 200
#define TXT_C_ucModeFadeIn 1
#define TXT_C_ucModeFadeOut 2
#define TXT_C_ucModeFrame 0x08

void TXT_vAfficheSimpleWithShadow(GLD_tdstViewportAttributes *p_stVpt, char *p_szText, MTH_tdxReal xX,
                                  MTH_tdxReal xY, MTH_tdxReal xSize, ubiU32 ulColor);
ACP_tdxBool TXT_vAfficheSimple2(char *p_szText, MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xSize, ubiU32 ulColor);
void TXT_vAfficheSimple(GLD_tdstViewportAttributes *p_stVpt, char *p_szText, MTH_tdxReal xX, MTH_tdxReal xY,
                        MTH_tdxReal xSize);
void TXT_vReinitStates(void);
ubiS32 TXT_GetBoundingBox2(GLD_tdstViewportAttributes *p_stVpt, ubiU8 *p_szText, ubiS32 *p_lLeft, ubiS32 *p_lTop,
                         ubiS32 *p_lRight, ubiS32 *p_lBottom, ubiS32 lX, ubiS32 lY);
ubiS32 TXT_GetBoundingBox(ubiS32 lString, ubiS32 *p_lLeft, ubiS32 *p_lTop, ubiS32 *p_lRight, ubiS32 *p_lBottom);
MTH_tdxReal TXT_fn_fComputePixelLengthOfString(char *p_szText, MTH_tdxReal *p_xWidth, MTH_tdxReal *p_xHeight);
ubiU32 TXT_ChangeDefaultColor(MTH_tdxReal xRed, MTH_tdxReal xGreen, MTH_tdxReal xBlue);
void TXT_vInit(void);
void TXT_vSetFrameMode(ubiS32 lString, ubiU8 bFrame);
void TXT_vDoFadeOut(ubiS32 lString);
void TXT_vDoFadeIn(ubiS32 lString);
void TXT_vSetTransparence(ubiS32 lString, ubiU32 ulTransparence);
void TXT_vSetColor(ubiS32 lString, ubiU32 ulRed, ubiU32 ulGreen, ubiU32 ulBlue);
ubiS32 TXT_PauseInvIWantToDrawThisStringNumber(ubiS32 lString);
ubiS32 TXT_PauseGameIWantToDrawThisStringNumber(ubiS32 lString);
void TXT_fn_vLoadInit(void);
void JFFTXT_vModifyCaracter(ubiS32 lString, ubiS32 lIndex, ubiS32 lChar);
void JFFTXT_vExtendText(ubiS32 lString, ubiS32 lCommand, MTH_tdxReal xValue);
void JFFTXT_vAddText(ubiS32 lString, MTH3D_tdstVector *p_stPosition, ubiU8 *p_szText, ubiU8 ucTransparence);
void MJ_JFFTXT_vAddText3D(ubiS32 lViewport, ubiS32 lString, MTH3D_tdstVector *p_stPosition, MTH_tdxReal xSize3D,
                          ubiU8 *p_szText, ubiU8 ucTransparence, MTH3D_tdstVector *p_stUnused);
void MJ_JFFTXT_vAddText(ubiS32 lViewport, ubiS32 lString, MTH3D_tdstVector *p_stPosition, ubiU8 *p_szText,
                        ubiU8 ucTransparence);

/* ---- Polices (TXT_g_a_stFonts) ---- | EN: ---- Fonts (TXT_g_a_stFonts) ---- */
#define TXT_C_lNbFonts 10
#define TXT_C_lNbFontChars 256
#define TXT_C_lNbKerningPairs 200
#define TXT_C_lNbFontTextures 50
#define TXT_C_ucNoTexture 50                  /* TXT_g_ucCurrentTexture : aucune texture posée
                                               * EN: TXT_g_ucCurrentTexture: no texture set */

/* Un caractère d'une police (14 octets) : rectangle dans la texture, en pixels
 * EN: A character of a font (14 bytes): rectangle in the texture, in pixels */
typedef struct TXT_tdstFontChar {
    ubiU16 uwU;                               /* +0x00 abscisse dans la texture | EN: +0x00 abscissa in the texture */
    ubiU16 uwV;                               /* +0x02 ordonnée dans la texture | EN: +0x02 ordinate in the texture */
    ubiU16 uwHeight;                          /* +0x04 */
    ubiU16 uwWidth;                           /* +0x06 */
    ubiU16 uwKerningWidth;                    /* +0x08 largeur de référence du crénage (0 : pas de crénage)
                                               * EN: +0x08 reference width of the kerning (0: no kerning) */
    ubiS16 wYOffset;                          /* +0x0a décalage vertical | EN: +0x0a vertical offset */
    ubiU8 ucTexture;                          /* +0x0c indice dans TXT_g_a_p_stFontTextures
                                               * EN: +0x0c index in TXT_g_a_p_stFontTextures */
    ubiU8 bDefined;                           /* +0x0d caractère présent dans la police (0 : absent)
                                               * EN: +0x0d character present in the font (0: absent) */
} TXT_tdstFontChar;
_Static_assert(sizeof(TXT_tdstFontChar) == 14, "TXT_tdstFontChar");

/* Paire de crénage (6 octets) : décalage de wSecond quand il suit wFirst
 * EN: Kerning pair (6 bytes): offset of wSecond when it follows wFirst */
typedef struct TXT_tdstKerningPair {
    ubiS16 wFirst;
    ubiS16 wSecond;
    ubiS16 wValue;                            /* en pixels de la police, pour uwKerningWidth
                                               * EN: in font pixels, for uwKerningWidth */
} TXT_tdstKerningPair;

typedef struct TXT_tdstFont {
    TXT_tdstFontChar a_stChars[TXT_C_lNbFontChars];           /* +0x000 */
    TXT_tdstKerningPair a_stKerningPairs[TXT_C_lNbKerningPairs]; /* +0xe00 */
    ubiU16 uwNbKerningPairs;                                  /* +0x12b0 */
} TXT_tdstFont;
R3_CHECK_OFFSET(TXT_tdstFont, a_stKerningPairs, 0xe00);
R3_CHECK_OFFSET(TXT_tdstFont, uwNbKerningPairs, 0x12b0);
_Static_assert(sizeof(TXT_tdstFont) == 4786, "TXT_tdstFont");

/* Affichage (txt_draw.c) | EN: Display (txt_draw.c) */
void TXT_vDrawString(GLD_tdstViewportAttributes *p_stVpt, _JFFTXT *p_stString);
MTH_tdxReal ComputePixelWidthAndHeightOfString(ubiU8 *p_szText, MTH_tdxReal *p_xWidth, MTH_tdxReal *p_xHeight);
MTH_tdxReal fn_fDrawAChar(MTH_tdxReal xX, MTH_tdxReal xY, ubiU8 ucChar);
void TXT_vDrawAStringOnLine(MTH_tdxReal xX, MTH_tdxReal xY, ubiU8 *p_szText, _JFFTXT *p_stString);
void TXT_vAffiche(GLD_tdstViewportAttributes *p_stVpt, MTH_tdxReal xDeltaTime);
ubiS32 fn_s32StringHexa2Int(const char *p_szHexa);

/* Fonctions du module pas encore recompilées | EN: Functions of the module not yet rewritten */
void TXT_vAfficheSimpleWithColor(GLD_tdstViewportAttributes *p_stVpt, char *p_szText, MTH_tdxReal xX,
                                 MTH_tdxReal xY, MTH_tdxReal xSize, ubiU32 ulColor);
void fn_vInitFont(void);


#endif
