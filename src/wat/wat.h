/*
 * wat.h — module WAT (effet d'eau : texture de vagues animée, rendu DirectX 8 du portage).
 */
#ifndef R3_WAT_H
#define R3_WAT_H

#include "../platform/r3_base.h"

/* Vue partielle de D3DCAPS8 (capacités du périphérique) : seul le champ testé ici */
#define WAT_C_ulTextureOpCapsOffset 0x90
typedef struct WAT_tdstD3DCaps8_ {
    ubiU8 aUnknown00[WAT_C_ulTextureOpCapsOffset];
    ubiU32 ulTextureOpCaps;                   /* +0x90 D3DCAPS8.TextureOpCaps */
} WAT_tdstD3DCaps8_;

/* Bits de TextureOpCaps (D3DTEXOPCAPS_…) nécessaires à l'effet */
#define WAT_C_ulTexOpCapsAddSigned 0x00000080u
#define WAT_C_ulTexOpCapsSubtract 0x00000200u

#endif
