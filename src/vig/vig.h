/*
 * vig.h — module VIG (vignette de chargement et sa barre de progression).
 * Dispositions d'après les accès du code.
 */
#ifndef R3_VIG_H
#define R3_VIG_H

#include "../platform/r3_base.h"
#include "../gam/gam.h"

/* Couleur RVBA flottante (à déplacer dans src/geo) */
typedef struct GEO_tdstColor {
    MTH_tdxReal xR;                           /* +0x00 */
    MTH_tdxReal xG;                           /* +0x04 */
    MTH_tdxReal xB;                           /* +0x08 */
    MTH_tdxReal xA;                           /* +0x0c */
} GEO_tdstColor;

/* Format de pixel d'une surface (vue de GLD_stPixelFormat — à déplacer dans src/gld) */
typedef struct VIG_tdstPixelComponent {
    ubiS32 lNbBits;                           /* +0x00 */
    ubiS32 lShift;                            /* +0x04 */
    ubiU32 ulMask;                            /* +0x08 */
} VIG_tdstPixelComponent;

typedef struct GLD_stPixelFormat {
    ubiU8 aUnknown00[0x10];
    VIG_tdstPixelComponent stRed;             /* +0x10 */
    VIG_tdstPixelComponent stGreen;           /* +0x1c */
    VIG_tdstPixelComponent stBlue;            /* +0x28 */
} GLD_stPixelFormat;
R3_CHECK_OFFSET(GLD_stPixelFormat, stBlue, 0x28);

/* Coins de la barre de progression (dégradé bilinéaire) */
#define VIG_C_lCornerTopLeft 0
#define VIG_C_lCornerTopRight 1
#define VIG_C_lCornerBottomLeft 2
#define VIG_C_lCornerBottomRight 3

/* La vignette (g_stVignetteStructure) */
typedef struct VIG_tdstVignetteStructure {
    char szVignetteName[0x800];               /* +0x000 (supposé) */
    ubiU8 ucBitsPerPixel;                     /* +0x800 32 ou 16 */
    ubiU8 aUnknown801[3];
    void *p_vSurface;                         /* +0x804 surface de blit */
    void *p_vBuffer;                          /* +0x808 pixels (surface verrouillée) */
    ubiS32 lWidth;                            /* +0x80c */
    ubiS32 lHeight;                           /* +0x810 */
    ubiU8 bLoaded;                            /* +0x814 (supposé) */
    ubiU8 aUnknown815[3];
    ubiU32 ulBarMaxValue;                     /* +0x818 (supposé ; mis à 100 s'il est nul) */
    ubiU8 aUnknown81c[8];
    ubiU32 ulBarCurrentValue;                 /* +0x824 (supposé) */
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

/* Rappel appelé après le dessin de la barre (vecteur de transition CFM) */
typedef struct VIG_tdstCallback {
    ubiU8 aUnknown00[4];
    ubiU32 bDisabled;                         /* +0x04 le rappel n'est fait que si ce mot est nul (supposé) */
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

/* Fonctions du module pas encore recompilées */
void VIG_fn_vLoadBMPVignette(char *p_szName);

/* Fonctions d'autres modules pas encore recompilées */
void GLI_fn_vFreeSurfaceForBlit(void **p_p_vSurface);
void *GLI_fn_p_vLockSurfaceForBlit(void *p_vSurface);
void GLI_fn_vUnLockSurfaceForBlit(void *p_vSurface, void **p_p_vBuffer);
void GLI_fn_vGetSurfacePixelFormat(void *p_vSurface, GLD_stPixelFormat *p_stFormat);
void GLI_fn_vBlitSurfaceForBlitInBackBuffer(void *p_vSurface, ubiU32 ulWidth, ubiU32 ulHeight, ubiU32 ulDstRight,
                                            ubiU32 ulDstLeft, ubiU32 ulDstBottom, ubiU32 ulDstTop, ubiU8 bFlag);
ACP_tdxBool GLD_bGetViewportAttributes(ubiS16 hDev, ubiS16 hVpt, GAM_tdstViewportAttributes *p_stVpt);
void FIL_fn_vCloseConcatFile(FIL_tdstConcatFile_ **p_p_stFile);
ubiU8 Erm_fn_ucInitErrMsg(void);

#endif
