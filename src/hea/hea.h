/*
 * hea.h — module HEA (effet de chaleur : texture de distorsion animée, rendu DirectX 8 du portage).
 */
#ifndef R3_HEA_H
#define R3_HEA_H

#include "../platform/r3_base.h"

/* Vue partielle de D3DCAPS8 (capacités du périphérique) : seul le champ testé ici */
#define HEA_C_ulTextureOpCapsOffset 0x90
typedef struct HEA_tdstD3DCaps8_ {
    ubiU8 aUnknown00[HEA_C_ulTextureOpCapsOffset];
    ubiU32 ulTextureOpCaps;                   /* +0x90 D3DCAPS8.TextureOpCaps */
} HEA_tdstD3DCaps8_;

/* Bits de TextureOpCaps (D3DTEXOPCAPS_…) */
#define HEA_C_ulTexOpCapsDisable 0x00000001u

#endif
