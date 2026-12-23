/*
 * m2d_pages.h — module M2D (menu 2D), vague 8 : déclarations communes aux pages du menu (m2d_pages.c), à leur
 * affichage (m2d_display.c) et aux initialisations (m2d_init.c).
 * Types partagés (tdstMenuPage, tdstSnapShotName) : src/ai_engine/ai_engine.h.
 *
 * EN: m2d_pages.h — M2D module (2D menu), wave 8: declarations common to the menu pages (m2d_pages.c), their
 * display (m2d_display.c) and the initializations (m2d_init.c).
 * Shared types (tdstMenuPage, tdstSnapShotName): src/ai_engine/ai_engine.h.
 */
#ifndef R3_M2D_PAGES_H
#define R3_M2D_PAGES_H

#include "../ai_engine/ai_engine.h"
#include "../txt/txt.h"

/* Couleurs des textes (0xAARRGGBB) | EN: Text colors (0xAARRGGBB) */
#define M2D_C_ulColorTextSelected 0xFFFFDA00u
#define M2D_C_ulColorText 0xFFF5E9CFu
#define M2D_C_ulColorTextGrayed 0xFF003264u

/* Textes communs (indices dans M2D_g_a_lTextHandles) | EN: Common texts (indices into M2D_g_a_lTextHandles) */
#define M2D_C_lTextYes 82
#define M2D_C_lTextNo 83
#define M2D_C_lTextLocked 99                  /* entrée pas encore débloquée (supposé : « ??? »)
                                               * EN: entry not yet unlocked (assumed: "???") */

/* Commandes redéfinissables (même disposition que tdstKeyRedef de src/ai_engine/menu.c, 204 octets)
 * EN: Redefinable commands (same layout as tdstKeyRedef of src/ai_engine/menu.c, 204 bytes) */
#define M2D_C_lNbKeyRedef 13
#define M2D_C_eKeyRedefKeyOnly 1
#define M2D_C_eKeyRedefPadOnly 2
#define M2D_C_eKeyRedefBoth 3
typedef struct M2D_tdstKeyRedef {
    char szName[50];                          /* +0x00 nom affiché | EN: +0x00 displayed name */
    char szKeyAction[50];                     /* +0x32 action du clavier | EN: +0x32 keyboard action */
    char szPadAction[100];                    /* +0x64 action de la manette | EN: +0x64 gamepad action */
    ubiS32 eType;                             /* +0xc8 M2D_C_eKeyRedef… */
} M2D_tdstKeyRedef;
R3_CHECK_OFFSET(M2D_tdstKeyRedef, eType, 0xc8);
_Static_assert(sizeof(M2D_tdstKeyRedef) == 204, "M2D_tdstKeyRedef");

/* Album des photos (même vue que tdstM2DAlbum de src/ai_engine/game.c)
 * EN: Photo album (same view as tdstM2DAlbum of src/ai_engine/game.c) */
typedef struct M2D_tdstAlbum {
    MTH_tdxReal xScroll;                      /* +0x000 défilement entre les deux photos (1 : fixe)
                                               * EN: +0x000 scrolling between the two photos (1: still) */
    ubiU32 bScrollToNext;                     /* +0x004 */
    ubiU32 bScrollToPrevious;                 /* +0x008 */
    char szPath[1024];                        /* +0x00c chemin de la photo courante
                                               * EN: +0x00c path of the current photo */
    ubiS32 lScrollCounter;                    /* +0x40c */
} M2D_tdstAlbum;
R3_CHECK_OFFSET(M2D_tdstAlbum, lScrollCounter, 0x40c);

struct GLI_tdstMaterial_;

/* Globales (src/ai_engine/globals.tsv, src/m2d/globals.tsv)
 * EN: Globals (src/ai_engine/globals.tsv, src/m2d/globals.tsv) */
extern GLD_tdstViewportAttributes *TXT_g_p_stCurrentViewport;
extern ubiS32 M2D_g_a_lTextHandles[];
extern ubiS32 M2D_g_lCurrentPage;
extern ubiU32 M2D_g_ulCurrentGrad;
extern ubiS32 M2D_g_lSelectedTextSize;
extern MTH_tdxReal M2D_g_xPagePos;
extern MTH_tdxReal M2D_g_xFramePos;
extern struct GLI_tdstMaterial_ *M2D_g_p_stSelectionMaterial;
extern M2D_tdstKeyRedef M2D_g_a_stKeyRedef[M2D_C_lNbKeyRedef];

/* Fonctions d'autres modules | EN: Functions from other modules */
char *FON_fn_szGetTextPointerForHandle(ubiS32 lHandle);
void GLI_vDraw2DSpriteWithPercentAndUVs(GLD_tdstViewportAttributes *p_stVpt, float xX1, float xY1, float xX2,
                                        float xY2, float xU1, float xU2, float xV1, float xV2,
                                        struct GLI_tdstMaterial_ *p_stMaterial);
void GLI_vDraw2DRectangleWithColor(float fX1, float fX2, float fY1, float fY2, struct GLI_tdstMaterial_ *p_stMat,
                                   ubiU32 ulColor);
void GLI_vSetGlobalAlpha(float fAlpha);
ubiU32 fn_ulR3GetEnvScore(ubiU32 ulEnv);
ubiU32 fn_ulR3GetEnvNbCage(ubiU32 ulEnv);

/* Aides communes (m2d_pages.c) | EN: Common helpers (m2d_pages.c) */
void M2D_fn_vTextSizeInPercent(char *szText, MTH_tdxReal *p_xWidth, MTH_tdxReal *p_xHeight);
void M2D_fn_vDrawSelectedText(char *szText, MTH_tdxReal xX, MTH_tdxReal xY);
void M2D_fn_vDrawScrollArrows(void);
void M2D_fn_vDrawFrame(MTH_tdxReal xLeft, MTH_tdxReal xLeftInner, MTH_tdxReal xRightInner, MTH_tdxReal xRight,
                       MTH_tdxReal xTop, MTH_tdxReal xTopInner, MTH_tdxReal xBottomInner, MTH_tdxReal xBottom);

#endif
