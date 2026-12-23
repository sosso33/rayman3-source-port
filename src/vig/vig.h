/*
 * vig.h — module VIG (vignette de chargement et sa barre de progression).
 * Dispositions d'après les accès du code.
 * EN: vig.h — VIG module (loading picture and its progress bar).
 * Layouts based on the code's accesses.
 */
#ifndef R3_VIG_H
#define R3_VIG_H

#include "../platform/r3_base.h"
#include "../gam/gam.h"
#include "../geo/geo.h"


/* Coins de la barre de progression (dégradé bilinéaire) | EN: Corners of the progress bar (bilinear gradient) */
#define VIG_C_lCornerTopLeft 0
#define VIG_C_lCornerTopRight 1
#define VIG_C_lCornerBottomLeft 2
#define VIG_C_lCornerBottomRight 3

/* La vignette (g_stVignetteStructure) | EN: The loading picture (g_stVignetteStructure) */
typedef struct VIG_tdstVignetteStructure {
    char szVignetteName[0x800];               /* +0x000 (supposé) | EN: +0x000 (assumed) */
    ubiU8 ucBitsPerPixel;                     /* +0x800 32 ou 16 | EN: +0x800 32 or 16 */
    ubiU8 aUnknown801[3];
    void *p_vSurface;                         /* +0x804 surface de blit | EN: +0x804 blit surface */
    void *p_vBuffer;                          /* +0x808 pixels (surface verrouillée)
                                               * EN: +0x808 pixels (locked surface) */
    ubiS32 lWidth;                            /* +0x80c */
    ubiS32 lHeight;                           /* +0x810 */
    ubiU8 bLoaded;                            /* +0x814 (supposé) | EN: +0x814 (assumed) */
    ubiU8 aUnknown815[3];
    ubiU32 ulBarMaxValue;                     /* +0x818 (supposé ; mis à 100 s'il est nul)
                                               * EN: +0x818 (assumed; set to 100 if it is zero) */
    ubiU32 ulBarAccumulatedValue;             /* +0x81c somme des avancées demandées
                                               * EN: +0x81c sum of the requested advances */
    ubiU32 ulBarDrawnPos;                     /* +0x820 position (en pixels) déjà dessinée
                                               * EN: +0x820 position (in pixels) already drawn */
    ubiU32 ulBarCurrentValue;                 /* +0x824 position (en pixels) à atteindre (supposé)
                                               * EN: +0x824 position (in pixels) to reach (assumed) */
    ubiU32 ulBarLeft;                         /* +0x828 */
    ubiU32 ulBarTop;                          /* +0x82c */
    ubiU32 ulBarRight;                        /* +0x830 */
    ubiU32 ulBarBottom;                       /* +0x834 */
    GEO_tdstColor stBarOutlineColor;          /* +0x838 */
    GEO_tdstColor stBarInsideColor;           /* +0x848 */
    GEO_tdstColor a_stBarCornerColor[4];      /* +0x858 */
} VIG_tdstVignetteStructure;
R3_CHECK_OFFSET(VIG_tdstVignetteStructure, ucBitsPerPixel, 0x800);
R3_CHECK_OFFSET(VIG_tdstVignetteStructure, bLoaded, 0x814);
R3_CHECK_OFFSET(VIG_tdstVignetteStructure, ulBarCurrentValue, 0x824);
R3_CHECK_OFFSET(VIG_tdstVignetteStructure, stBarOutlineColor, 0x838);
R3_CHECK_OFFSET(VIG_tdstVignetteStructure, a_stBarCornerColor, 0x858);

/* Rappel appelé après le dessin de la barre (vecteur de transition CFM)
 * EN: Callback called after drawing the bar (CFM transition vector) */
typedef struct VIG_tdstCallback {
    ubiU8 aUnknown00[4];
    ubiU32 bDisabled;                         /* +0x04 le rappel n'est fait que si ce mot est nul (supposé)
                                               * EN: +0x04 the callback is made only if this word is null (assumed) */
    ubiU8 aUnknown08[4];
    void (*p_fnCallback)(void);               /* +0x0c */
} VIG_tdstCallback;

typedef struct FIL_tdstConcatFile_ FIL_tdstConcatFile_;

void VIG_fn_vFreeVignette(void);
void VIG_fn_vLoadVignetteInStructure(char *p_szName);
void VIG_fn_vSetPointToMemoryBuffer(ubiS32 lX, ubiS32 lY, GEO_tdstColor *p_stColor);
void VIG_fn_vRefreshBarToVignette(ubiU32 ulStart, ubiU32 ulEnd);
void VIG_fn_vAddBarToVignette(void);
void VIG_fn_vCopyVignetteToBackBuffer(void);
void VIG_fn_vInitDeviceVignette(ubiS16 hDevice, ubiS16 hViewport, void *p_vParam);
void VIG_fn_vCloseBigFileVignette(void);
void VIG_fn_vFirstInit(void);

void VIG_fn_vLoadBMPVignette(char *p_szName);

/* Fonctions d'autres modules pas encore recompilées | EN: Functions of other modules not yet rewritten */
void GLI_fn_vFreeSurfaceForBlit(void **p_p_vSurface);
void *GLI_fn_p_vLockSurfaceForBlit(void *p_vSurface);
void GLI_fn_vUnLockSurfaceForBlit(void *p_vSurface, void **p_p_vBuffer);
void GLI_fn_vGetSurfacePixelFormat(void *p_vSurface, GLD_stPixelFormat *p_stFormat);
void GLI_fn_vBlitSurfaceForBlitInBackBuffer(void *p_vSurface, ubiU32 ulWidth, ubiU32 ulHeight, ubiU32 ulDstRight,
                                            ubiU32 ulDstLeft, ubiU32 ulDstBottom, ubiU32 ulDstTop, ubiU8 bFlag);
ACP_tdxBool GLD_bGetViewportAttributes(ubiS16 hDev, ubiS16 hVpt, GLD_tdstViewportAttributes *p_stVpt);
void FIL_fn_vCloseConcatFile(FIL_tdstConcatFile_ **p_p_stFile);
ubiU8 Erm_fn_ucInitErrMsg(void);
FIL_tdstConcatFile_ *FIL_fn_vOpenConcatFile(char *szName);
void GAM_fn_vEnterTransitionCriticalSection(void);
void GAM_fn_vLeaveTransitionCriticalSection(void);
ACP_tdxBool MAIN_fn_bIsAppliActiveAndReady(void);
void MAIN_fn_vCheckForEvent(void);
void MAIN_fn_vTreatWindowsMessages(void);
ACP_tdxBool GLD_bFlipDeviceWithSynchro(ubiS16 hDev, GLD_tdeSynchro eSynchro);
void GLI_fn_vDoCompleteFadeIn(ubiU32 ulParam, void *p_vSurface);

#endif
