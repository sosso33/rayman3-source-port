/*
 * hea.h — module HEA (effet de chaleur : texture de distorsion animée, rendu DirectX 8 du portage).
 * EN: hea.h — HEA module (heat effect: animated distortion texture, DirectX 8 rendering of the port).
 */
#ifndef R3_HEA_H
#define R3_HEA_H

#include "../platform/r3_base.h"

/* Vue partielle de D3DCAPS8 (capacités du périphérique) : seul le champ testé ici
 * EN: Partial view of D3DCAPS8 (device capabilities): only the field tested here */
#define HEA_C_ulTextureOpCapsOffset 0x90
typedef struct HEA_tdstD3DCaps8_ {
    ubiU8 aUnknown00[HEA_C_ulTextureOpCapsOffset];
    ubiU32 ulTextureOpCaps;                   /* +0x90 D3DCAPS8.TextureOpCaps */
} HEA_tdstD3DCaps8_;

/* Bits de TextureOpCaps (D3DTEXOPCAPS_…) | EN: TextureOpCaps bits (D3DTEXOPCAPS_…) */
#define HEA_C_ulTexOpCapsDisable 0x00000001u

#endif
