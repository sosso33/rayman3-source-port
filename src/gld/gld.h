/*
 * gld.h — module GLD (périphériques d'affichage et fenêtres de rendu, « viewports »).
 * Dispositions d'après les accès du code (pas de template pour ces structures).
 * EN: gld.h — GLD module (display devices and rendering viewports).
 * Layouts from the code's accesses (no template for these structures).
 */
#ifndef R3_GLD_H
#define R3_GLD_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"

#define GLD_C_lMaxDevices 16
#define GLD_C_lMaxViewportsPerDevice 16

typedef struct GLI_tdstCamera_ GLD_tdstCamera_;        /* GLI_tdstCamera, vu de GLD
                                                        * EN: GLI_tdstCamera, as seen by GLD */

/* Partie propre au pilote d'une fenêtre de rendu (+0x68 des attributs)
 * EN: Driver-specific part of a rendering viewport (+0x68 of the attributes) */
typedef struct GLD_tdstSpecificAttributes {
    GLD_tdstCamera_ *p_stCam;                           /* +0x00 caméra de la fenêtre
                                                         * EN: +0x00 camera of the viewport */
    MTH_tdxReal xUnknown04;                             /* +0x04 mis à 0 à la création des fenêtres du jeu
                                                         * EN: +0x04 set to 0 at creation of the game viewports */
} GLD_tdstSpecificAttributes;

/* Attributs d'une fenêtre de rendu (112 octets ; vue partielle d'après le code de GAM, GLI, AGO et de l'IA).
 * Hauteur en +0x08 et largeur en +0x0c : la hauteur multiplie les ordonnées (AGO, IA), comme dans GLD de Rayman 2.
 * EN: Attributes of a rendering viewport (112 bytes; partial view from the code of GAM, GLI, AGO and the AI).
 * Height at +0x08 and width at +0x0c: the height multiplies the ordinates (AGO, AI), as in Rayman 2's GLD. */
typedef struct GLD_tdstViewportAttributes_ {
    ubiU32 ulUnknown00;                                 /* +0x00 (lu comme une hauteur par GLI, supposé)
                                                         * EN: +0x00 (read as a height by GLI, assumed) */
    ubiU32 ulUnknown04;                                 /* +0x04 copie de ulWidth à la création (supposé)
                                                         * EN: +0x04 copy of ulWidth at creation (assumed) */
    ubiU32 ulHeight;                                    /* +0x08 hauteur en pixels | EN: +0x08 height in pixels */
    ubiU32 ulWidth;                                     /* +0x0c largeur en pixels | EN: +0x0c width in pixels */
    ubiU32 ulTopInPix;                                  /* +0x10 */
    ubiU32 ulBottomInPix;                               /* +0x14 */
    ubiU32 ulLeftInPix;                                 /* +0x18 */
    ubiU32 ulRightInPix;                                /* +0x1c (supposé, d'après Rayman 2)
                                                         * EN: +0x1c (assumed, after Rayman 2) */
    ubiU32 ulTopInPixForClip;                           /* +0x20 zone de dessin (D3DVIEWPORT8.Y)
                                                         * EN: +0x20 drawing area (D3DVIEWPORT8.Y) */
    ubiU32 ulBottomInPixForClip;                        /* +0x24 */
    ubiU32 ulLeftInPixForClip;                          /* +0x28 (D3DVIEWPORT8.X) */
    ubiU32 ulRightInPixForClip;                         /* +0x2c */
    ubiU32 ulWidthPercent;                              /* +0x30 largeur en % du périphérique (100 à la création ;
                                                           fn_vUpdateViewportSizesInPixels)
                                                           EN: +0x30 width in % of the device (100 at creation;
                                                           fn_vUpdateViewportSizesInPixels) */
    ubiU32 ulHeightPercent;                             /* +0x34 hauteur en % | EN: +0x34 height in % */
    ubiU32 ulClipLeftInPix;                             /* +0x38 rectangle de découpe (supposé)
                                                         * EN: +0x38 clipping rectangle (assumed) */
    ubiU32 ulClipTopInPix;                              /* +0x3c */
    ubiU32 ulClipRightInPix;                            /* +0x40 */
    ubiU32 ulClipBottomInPix;                           /* +0x44 */
    ubiU32 ulTopPerMille;                               /* +0x48 bords du rectangle de découpe en millièmes de la
                                                           fenêtre (0, 1000, 0, 1000 à la création)
                                                           EN: +0x48 edges of the clipping rectangle in thousandths
                                                           of the
                                                           viewport (0, 1000, 0, 1000 at creation) */
    ubiU32 ulBottomPerMille;                            /* +0x4c */
    ubiU32 ulLeftPerMille;                              /* +0x50 */
    ubiU32 ulRightPerMille;                             /* +0x54 */
    ubiS32 lLeft;                                       /* +0x58 décalage horizontal (supposé)
                                                         * EN: +0x58 horizontal offset (assumed) */
    ubiS32 lTop;                                        /* +0x5c décalage vertical (supposé)
                                                         * EN: +0x5c vertical offset (assumed) */
    void *p_cVirtualScreen;                             /* +0x60 (supposé, d'après Rayman 2 ; remis à NULL)
                                                         * EN: +0x60 (assumed, after Rayman 2; reset to NULL) */
    ubiS32 lPitch;                                      /* +0x64 (supposé ; remis à -1)
                                                         * EN: +0x64 (assumed; reset to -1) */
    GLD_tdstSpecificAttributes *p_vSpecificToXD;        /* +0x68 */
    ubiU8 aUnknown6c[0x70 - 0x6c];
} GLD_tdstViewportAttributes_;
typedef struct GLD_tdstViewportAttributes_ GLD_tdstViewportAttributes;
R3_CHECK_OFFSET(GLD_tdstViewportAttributes_, ulHeight, 0x08);
R3_CHECK_OFFSET(GLD_tdstViewportAttributes_, ulLeftInPix, 0x18);
R3_CHECK_OFFSET(GLD_tdstViewportAttributes_, ulRightInPixForClip, 0x2c);
R3_CHECK_OFFSET(GLD_tdstViewportAttributes_, ulClipBottomInPix, 0x44);
R3_CHECK_OFFSET(GLD_tdstViewportAttributes_, lPitch, 0x64);
R3_CHECK_OFFSET(GLD_tdstViewportAttributes_, lTop, 0x5c);
R3_CHECK_OFFSET(GLD_tdstViewportAttributes_, p_vSpecificToXD, 0x68);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(GLD_tdstViewportAttributes) == 0x70, "GLD_tdstViewportAttributes");
#endif

/* Fenêtre de rendu telle que la range le périphérique : attributs suivis d'un mot (116 octets alloués en 32 bits ;
 * en natif, les attributs contiennent deux pointeurs et font 128 octets)
 * EN: Rendering viewport as stored by the device: attributes followed by a word (116 bytes allocated in 32-bit;
 * in the native port, the attributes contain two pointers and are 128 bytes) */
#define GLD_C_ulViewportAllocSize (sizeof(GLD_tdstViewportAttributes) + sizeof(ubiU32))

/* Attributs d'un périphérique d'affichage (96 octets, opaques ici ; copiés par GLD_bGetDeviceAttributes)
 * EN: Attributes of a display device (96 bytes, opaque here; copied by GLD_bGetDeviceAttributes) */
typedef struct GLD_tdstDeviceAttributes_ {
    ubiU32 ulWidth;                                     /* +0x00 (supposé, lu par INO pour la souris)
                                                         * EN: +0x00 (assumed, read by INO for the mouse) */
    ubiU32 ulHeight;                                    /* +0x04 (supposé) | EN: +0x04 (assumed) */
    MTH_tdxReal xPixelRatioX;                           /* +0x08 multiplie la largeur pour le rapport de la caméra
                                                           (supposé : dimension d'un pixel)
                                                           EN: +0x08 multiplies the width for the camera ratio
                                                           (assumed: dimension of a pixel) */
    MTH_tdxReal xPixelRatioY;                           /* +0x0c idem pour la hauteur (supposé)
                                                         * EN: +0x0c same for the height (assumed) */
    ubiU32 ulUnknown10;                                 /* +0x10 mis à 0 à la création
                                                         * EN: +0x10 set to 0 at creation */
    ubiS32 lUnknown14;                                  /* +0x14 mis à -1 à la création
                                                         * EN: +0x14 set to -1 at creation */
    ubiU8 aUnknown18[0x1c - 0x18];
    ubiU32 ulRequestedHeight;                           /* +0x1c recopié dans ulHeight à la création (supposé)
                                                         * EN: +0x1c copied into ulHeight at creation (assumed) */
    ubiU32 ulRequestedWidth;                            /* +0x20 recopié dans ulWidth (supposé)
                                                         * EN: +0x20 copied into ulWidth (assumed) */
    ubiU32 ulBitsPerPixel;                              /* +0x24 16 (fn_b_WinMain_CreateEngineView ; supposé)
                                                         * EN: +0x24 16 (fn_b_WinMain_CreateEngineView; assumed) */
    void *ulUnknown28;                                  /* +0x28 } fenêtre (HWND) du périphérique ; nul : prend
                                                         * EN: +0x28 } window (HWND) of the device; null: takes */
    void *ulUnknown2c;                                  /* +0x2c } la valeur de l'autre
                                                         * EN: +0x2c } the value of the other */
    ubiS32 bExclusive;                                  /* +0x30 un seul périphérique peut l'avoir (supposé)
                                                         * EN: +0x30 only one device can have it (assumed) */
    ubiU32 ulUnknown34;                                 /* +0x34 10 (fn_b_WinMain_CreateEngineView) */
    ubiU8 aUnknown38[0x40 - 0x38];
    ubiS32 lWindowLeft;                                 /* +0x40 position de la fenêtre à l'écran (supposé)
                                                         * EN: +0x40 position of the window on screen (assumed) */
    ubiS32 lWindowTop;                                  /* +0x44 (supposé) | EN: +0x44 (assumed) */
    ubiU8 aUnknown48[0x60 - 0x48];
} GLD_tdstDeviceAttributes;
R3_CHECK_OFFSET(GLD_tdstDeviceAttributes, lWindowTop, 0x44);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(GLD_tdstDeviceAttributes) == 0x60, "GLD_tdstDeviceAttributes");
#endif

/* Périphérique d'affichage (vue partielle) | EN: Display device (partial view) */
typedef struct GLD_tdstDevice {
    GLD_tdstDeviceAttributes stAttributes;              /* +0x00 */
    GLD_tdstViewportAttributes *a_p_stViewports[GLD_C_lMaxViewportsPerDevice]; /* +0x60 */
    ubiS32 bWritingToViewport;                          /* +0xa0 écriture en cours (supposé)
                                                         * EN: +0xa0 writing in progress (assumed) */
    ubiU8 aUnknownA4[0xbc - 0xa4];
    ubiU32 ulUnknownBc;                                 /* +0xbc mis à 0 à la création
                                                         * EN: +0xbc set to 0 at creation */
} GLD_tdstDevice;
R3_CHECK_OFFSET(GLD_tdstDevice, bWritingToViewport, 0xa0);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(GLD_tdstDevice) == 192, "GLD_tdstDevice (taille allouée par GLD_bCreateDevice)");
#endif

/* Format de pixel 16 bits : pour chaque composante, nombre de bits, décalage et masque
 * EN: 16-bit pixel format: for each component, number of bits, shift and mask */
typedef struct GLD_tdstPixelComponent {
    ubiS32 lNbBits;                                     /* +0x00 */
    ubiS32 lShift;                                      /* +0x04 */
    ubiU32 ulMask;                                      /* +0x08 */
} GLD_tdstPixelComponent;

typedef struct GLD_stPixelFormat {
    ubiS16 wFormat;                                     /* +0x00 identifiant du format | EN: +0x00 format identifier */
    ubiU8 bHasAlpha;                                    /* +0x02 (supposé) | EN: +0x02 (assumed) */
    ubiU8 aUnknown03[1];
    ubiS32 lBitsPerPixel;                               /* +0x04 */
    ubiU32 ulPixelMask;                                 /* +0x08 (supposé : 0xFFFF en 16 bits, -1 en 32)
                                                         * EN: +0x08 (assumed: 0xFFFF in 16-bit, -1 in 32) */
    ubiS32 lBytesPerPixel;                              /* +0x0c */
    GLD_tdstPixelComponent stRed;                       /* +0x10 */
    GLD_tdstPixelComponent stGreen;                     /* +0x1c */
    GLD_tdstPixelComponent stBlue;                      /* +0x28 */
    GLD_tdstPixelComponent stAlpha;                     /* +0x34 */
} GLD_stPixelFormat;
_Static_assert(sizeof(GLD_stPixelFormat) == 0x40, "GLD_stPixelFormat : 64 octets (table des formats)");
R3_CHECK_OFFSET(GLD_stPixelFormat, stRed, 0x10);
R3_CHECK_OFFSET(GLD_stPixelFormat, stBlue, 0x28);

typedef ubiS32 GLD_tdeSynchro;

ACP_tdxBool GLD_bIsDeviceHandleValid(ubiS16 hDev);
ACP_tdxBool GLD_bGetViewportAttributes(ubiS16 hDev, ubiS16 hVp, GLD_tdstViewportAttributes *p_stVpt);
ACP_tdxBool GLD_bGetDeviceAttributes(ubiS16 hDev, GLD_tdstDeviceAttributes *p_stAttributes);
void fn_vUpdateViewportSizesInPixels(GLD_tdstDevice *p_stDevice, GLD_tdstViewportAttributes *p_stViewport);

/* ---- fonctions d'autres modules pas encore recompilées (ou d'autres lots) ----
 * EN: ---- functions of other modules not yet rewritten (or of other batches) ---- */
void GLI_DRV_fn_vSetClipping(GLD_tdstViewportAttributes *p_stVpt);
ACP_tdxBool GLI_DX8_bSetD3DViewMatrixFromCamera(GLD_tdstCamera_ *p_stCam);
void GLI_DRV_vFlipDeviceWithSyncro(void);
ACP_tdxBool GLI_DRV_bEndScene(void);
ACP_tdxBool GLI_DRV_bBeginScene(void);
void GLI_DRV_vClearDevice(ubiS32 bZBuffer, ubiS32 bColor, ubiU32 ulColor);
ACP_tdxBool GLI_DRV_bGetBackBufferInStretched24BppFormat(ubiU32 ulWidth, ubiU32 ulHeight, ubiU8 *p_ucBuffer);
ACP_tdxBool GLI_DRV_bGetFrontBufferIn24BppFormat(ubiU32 ulWidth, ubiU32 ulHeight, ubiU8 *p_ucBuffer);

#endif
