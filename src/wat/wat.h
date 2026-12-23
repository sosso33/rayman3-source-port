/*
 * wat.h — module WAT (effet d'eau : texture de vagues animée, rendu DirectX 8 du portage).
 * EN: wat.h — WAT module (water effect: animated wave texture, DirectX 8 rendering of the port).
 */
#ifndef R3_WAT_H
#define R3_WAT_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"

/* Vue partielle de D3DCAPS8 (capacités du périphérique) : seul le champ testé ici
 * EN: Partial view of D3DCAPS8 (device capabilities): only the field tested here */
#define WAT_C_ulTextureOpCapsOffset 0x90
typedef struct WAT_tdstD3DCaps8_ {
    ubiU8 aUnknown00[WAT_C_ulTextureOpCapsOffset];
    ubiU32 ulTextureOpCaps;                   /* +0x90 D3DCAPS8.TextureOpCaps */
} WAT_tdstD3DCaps8_;

/* Bits de TextureOpCaps (D3DTEXOPCAPS_…) nécessaires à l'effet
 * EN: Bits of TextureOpCaps (D3DTEXOPCAPS_…) required by the effect */
#define WAT_C_ulTexOpCapsAddSigned 0x00000080u
#define WAT_C_ulTexOpCapsSubtract 0x00000200u

/* Sommet de l'eau (24 octets, FVF XYZ | DIFFUSE | TEX1) | EN: Water vertex (24 bytes, FVF XYZ | DIFFUSE | TEX1) */
typedef struct WAT_tdstVertex {
    MTH_tdxReal xX, xY, xZ;                   /* +0x00 */
    ubiU32 ulColor;                           /* +0x0c */
    MTH_tdxReal xU, xV;                       /* +0x10 coordonnées de l'étage « watereffect »
                                               * EN: +0x10 coordinates of the "watereffect" stage */
} WAT_tdstVertex;
_Static_assert(sizeof(WAT_tdstVertex) == 24, "WAT_tdstVertex");

/* X et Y extrêmes des sommets de l'eau (WAT_g_stBounds) | EN: Extreme X and Y of the water vertices (WAT_g_stBounds) */
typedef struct WAT_tdstBounds {
    MTH_tdxReal xMinX;                        /* +0x00 */
    MTH_tdxReal xMinY;                        /* +0x04 */
    ubiU8 aUnknown08[0x18 - 0x08];
    MTH_tdxReal xMaxX;                        /* +0x18 */
    MTH_tdxReal xMaxY;                        /* +0x1c */
} WAT_tdstBounds;
R3_CHECK_OFFSET(WAT_tdstBounds, xMaxX, 0x18);

#endif
