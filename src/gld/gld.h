/*
 * gld.h — module GLD (périphériques d'affichage et fenêtres de rendu, « viewports »).
 * Dispositions d'après les accès du code (pas de template pour ces structures).
 */
#ifndef R3_GLD_H
#define R3_GLD_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"

#define GLD_C_lMaxDevices 16
#define GLD_C_lMaxViewportsPerDevice 16

typedef struct GLI_tdstCamera_ GLD_tdstCamera_;        /* GLI_tdstCamera, vu de GLD */

/* Partie propre au pilote d'une fenêtre de rendu (+0x68 des attributs) */
typedef struct GLD_tdstSpecificAttributes {
    GLD_tdstCamera_ *p_stCam;                           /* +0x00 caméra de la fenêtre */
} GLD_tdstSpecificAttributes;

/* Attributs d'une fenêtre de rendu (vue partielle) */
typedef struct GLD_tdstViewportAttributes_ {
    ubiU8 aUnknown00[0x68];
    GLD_tdstSpecificAttributes *p_vSpecificToXD;        /* +0x68 */
} GLD_tdstViewportAttributes_;
typedef struct GLD_tdstViewportAttributes_ GLD_tdstViewportAttributes;
R3_CHECK_OFFSET(GLD_tdstViewportAttributes_, p_vSpecificToXD, 0x68);

/* Périphérique d'affichage (vue partielle) */
typedef struct GLD_tdstDevice {
    ubiU8 aUnknown00[0x60];
    GLD_tdstViewportAttributes *a_p_stViewports[GLD_C_lMaxViewportsPerDevice]; /* +0x60 */
    ubiS32 bWritingToViewport;                          /* +0xa0 écriture en cours (supposé) */
} GLD_tdstDevice;
R3_CHECK_OFFSET(GLD_tdstDevice, bWritingToViewport, 0xa0);

/* Format de pixel 16 bits : pour chaque composante, nombre de bits, décalage et masque */
typedef struct GLD_tdstPixelComponent {
    ubiS32 lNbBits;                                     /* +0x00 */
    ubiS32 lShift;                                      /* +0x04 */
    ubiU32 ulMask;                                      /* +0x08 */
} GLD_tdstPixelComponent;

typedef struct GLD_stPixelFormat {
    ubiS16 wFormat;                                     /* +0x00 identifiant du format */
    ubiU8 aUnknown02[0x0e];
    GLD_tdstPixelComponent stRed;                       /* +0x10 */
    GLD_tdstPixelComponent stGreen;                     /* +0x1c */
    GLD_tdstPixelComponent stBlue;                      /* +0x28 */
} GLD_stPixelFormat;
R3_CHECK_OFFSET(GLD_stPixelFormat, stRed, 0x10);
R3_CHECK_OFFSET(GLD_stPixelFormat, stBlue, 0x28);

typedef ubiS32 GLD_tdeSynchro;

ACP_tdxBool GLD_bIsDeviceHandleValid(ubiS16 hDev);

/* ---- fonctions d'autres modules pas encore recompilées (ou d'autres lots) ---- */
void GLI_DRV_fn_vSetClipping(GLD_tdstViewportAttributes *p_stVpt);
ACP_tdxBool GLI_DX8_bSetD3DViewMatrixFromCamera(GLD_tdstCamera_ *p_stCam);
void GLI_DRV_vFlipDeviceWithSyncro(void);
ACP_tdxBool GLI_DRV_bEndScene(void);
ACP_tdxBool GLI_DRV_bBeginScene(void);
void GLI_DRV_vClearDevice(ubiS32 bZBuffer, ubiS32 bColor, ubiU32 ulColor);
ACP_tdxBool GLI_DRV_bGetBackBufferInStretched24BppFormat(ubiU32 ulWidth, ubiU32 ulHeight, ubiU8 *p_ucBuffer);
ACP_tdxBool GLI_DRV_bGetFrontBufferIn24BppFormat(ubiU32 ulWidth, ubiU32 ulHeight, ubiU8 *p_ucBuffer);

#endif
