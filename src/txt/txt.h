/*
 * txt.h — module TXT (textes affichés à l'écran : chaînes numérotées et affichage direct).
 * Dispositions d'après les accès du code.
 */
#ifndef R3_TXT_H
#define R3_TXT_H

#include "../platform/r3_base.h"
#include "../gam/gam.h"

typedef GAM_tdstViewportAttributes TXT_tdstViewportAttributes;   /* GLD_tdstViewportAttributes_ */

/* Fonctions sans préfixe de type (TXT_GetBoundingBox…, TXT_ChangeDefaultColor, TXT_Pause…) : le banc compare
 * r3 en entier ; elles renvoient donc ce que l'original y laisse, bien que leur résultat ne serve pas. */

/* Une chaîne à afficher (_JFFTXT, 40 octets) */
typedef struct _JFFTXT {
    char *p_szText;                           /* +0x00 */
    MTH_tdxReal xX;                           /* +0x04 */
    MTH_tdxReal xY;                           /* +0x08 */
    MTH_tdxReal xSize;                        /* +0x0c (supposé) */
    ubiU8 aUnknown10[4];
    ubiU32 ulColor;                           /* +0x14 0x00RRGGBB */
    ubiU8 ucTransparence;                     /* +0x18 */
    ubiU8 ucUnknown19;                        /* +0x19 */
    ubiU8 ucMode;                             /* +0x1a fondu (1 : entrée, 2 : sortie) et TXT_C_ucModeFrame */
    ubiU8 ucUnknown1b;
    ubiU32 ulUnknown1c;                       /* +0x1c */
    ubiU8 ucUnknown20;
    ubiU8 ucViewport;                         /* +0x21 fenêtre de rendu (255 : fenêtre par défaut) */
    ubiU8 bDrawDuringPauseGame;               /* +0x22 (supposé) */
    ubiU8 bDrawDuringPauseInventory;          /* +0x23 (supposé) */
    ubiU8 aUnknown24[4];
} _JFFTXT;
R3_CHECK_OFFSET(_JFFTXT, ulColor, 0x14);
R3_CHECK_OFFSET(_JFFTXT, ucMode, 0x1a);
R3_CHECK_OFFSET(_JFFTXT, ulUnknown1c, 0x1c);
R3_CHECK_OFFSET(_JFFTXT, bDrawDuringPauseInventory, 0x23);
_Static_assert(sizeof(_JFFTXT) == 40, "_JFFTXT");

#define TXT_C_lMaxStrings 200
#define TXT_C_ucModeFadeIn 1
#define TXT_C_ucModeFadeOut 2
#define TXT_C_ucModeFrame 0x08

void TXT_vAfficheSimpleWithShadow(TXT_tdstViewportAttributes *p_stVpt, char *p_szText, MTH_tdxReal xX,
                                  MTH_tdxReal xY, MTH_tdxReal xSize, ubiU32 ulColor);
ACP_tdxBool TXT_vAfficheSimple2(char *p_szText, MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xSize, ubiU32 ulColor);
void TXT_vAfficheSimple(TXT_tdstViewportAttributes *p_stVpt, char *p_szText, MTH_tdxReal xX, MTH_tdxReal xY,
                        MTH_tdxReal xSize);
void TXT_vReinitStates(void);
ubiS32 TXT_GetBoundingBox2(TXT_tdstViewportAttributes *p_stVpt, ubiU8 *p_szText, ubiS32 *p_lLeft, ubiS32 *p_lTop,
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

/* Fonctions du module pas encore recompilées */
void TXT_vAfficheSimpleWithColor(TXT_tdstViewportAttributes *p_stVpt, char *p_szText, MTH_tdxReal xX,
                                 MTH_tdxReal xY, MTH_tdxReal xSize, ubiU32 ulColor);
void TXT_vDrawString(TXT_tdstViewportAttributes *p_stVpt, _JFFTXT *p_stString);
MTH_tdxReal ComputePixelWidthAndHeightOfString(ubiU8 *p_szText, MTH_tdxReal *p_xWidth, MTH_tdxReal *p_xHeight);
void fn_vInitFont(void);

#endif
