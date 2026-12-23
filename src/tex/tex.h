/*
 * tex.h — module TEX (textures).
 * Disposition : template GLI_tdstTexture, confirmée par les accès du code (+0x05, +0x06, +0x14, +0x1c, +0x1e,
 * +0x49).
 *
 * EN: tex.h — TEX module (textures).
 * Layout: GLI_tdstTexture template, confirmed by the code's accesses (+0x05, +0x06, +0x14, +0x1c, +0x1e,
 * +0x49).
 */
#ifndef R3_TEX_H
#define R3_TEX_H

#include "../platform/r3_base.h"

typedef struct GLI_tdstTexture_ GLI_tdstTexture;

struct GLI_tdstTexture_ {
    ubiU32 ulLoadedTextureFormat;              /* +0x00 */
    ubiU8 bIsAvailable;                        /* +0x04 */
    ubiU8 ucTextureQuality;                    /* +0x05 */
    ubiU8 ucDepthQuality;                      /* +0x06 */
    ubiU8 ucAlign07;                           /* +0x07 alignement | EN: +0x07 alignment */
    void *p_vBitMap;                           /* +0x08 */
    void *p_vColorTable;                       /* +0x0c */
    void *p_stSpecParam;                       /* +0x10 */
    ubiU32 lTextureCaps;                       /* +0x14 drapeaux TEX_C_ulCaps… | EN: +0x14 TEX_C_ulCaps… flags */
    ubiU16 lHeight;                            /* +0x18 */
    ubiU16 lWidth;                             /* +0x1a */
    ubiU16 lRealHeight;                        /* +0x1c */
    ubiU16 lRealWidth;                         /* +0x1e */
    float fAddU;                               /* +0x20 */
    float fAddV;                               /* +0x24 */
    ubiS32 lIncrementIsEnable;                 /* +0x28 */
    ubiU32 lChromakeyColorRGBA;                /* +0x2c */
    ubiU32 ulBlendColorRGBA;                   /* +0x30 */
    ubiS32 lNumberOfLod;                       /* +0x34 */
    ubiU32 lCompressionCounter;                /* +0x38 */
    ubiU32 lTypeOfCompression;                 /* +0x3c */
    ubiU32 lTypeOfMipMapping;                  /* +0x40 */
    GLI_tdstTexture *p_TextureOfSubstitution;  /* +0x44 */
    ubiU8 ucBilinearMode;                      /* +0x48 */
    ubiU8 ucCyclingMode;                       /* +0x49 répétition en U / V (TEX_C_ucTiling…)
                                                * EN: +0x49 tiling in U / V (TEX_C_ucTiling…) */
    char a128_cFileName[128];                  /* +0x4a */
};
R3_CHECK_OFFSET(GLI_tdstTexture, ucTextureQuality, 0x05);
R3_CHECK_OFFSET(GLI_tdstTexture, lTextureCaps, 0x14);
R3_CHECK_OFFSET(GLI_tdstTexture, lRealWidth, 0x1e);
R3_CHECK_OFFSET(GLI_tdstTexture, ucCyclingMode, 0x49);

/* Bits de lTextureCaps (valeurs relevées dans le code GLI, noms supposés)
 * EN: Bits of lTextureCaps (values found in the GLI code, names assumed) */
#define TEX_C_ulCapsChromakey 0x00000008u     /* couleur de transparence : opérateur « alpha » imposé
                                               * EN: transparency color: "alpha" operator imposed */
#define TEX_C_ulCapsAddColor 0x00000040u      /* retiré par GLI_fn_vApplyAddColorToMaterial
                                               * EN: removed by GLI_fn_vApplyAddColorToMaterial */
#define TEX_C_ulCapsNoMultiTexture 0x00000100u /* interdit l'optimisation multitexture
                                                * EN: forbids the multitexture optimization */
#define TEX_C_ulCapsAlpha 0x00000200u         /* canal alpha : opérateur « alpha » imposé
                                               * EN: alpha channel: "alpha" operator imposed */

/* Bits de ucCyclingMode : répétition (tiling) de la texture | EN: Bits of ucCyclingMode: tiling of the texture */
#define TEX_C_ucTilingU 0x01
#define TEX_C_ucTilingV 0x02
#define TEX_C_ucTilingMask (TEX_C_ucTilingU | TEX_C_ucTilingV)

ubiS32 TEX_fn_lGetTextureCaps(GLI_tdstTexture *p_stTexture);
void TEX_fn_vSetTextureCaps(GLI_tdstTexture *p_stTexture, ubiS32 lCaps);
ubiS32 TEX_fn_lGetTextureRealHeight(GLI_tdstTexture *p_stTexture);
ubiS32 TEX_fn_lGetTextureRealWidth(GLI_tdstTexture *p_stTexture);
ubiU8 TEX_ucGetTextureQualityLevel(GLI_tdstTexture *p_stTexture);
void TEX_vSetTextureQualityLevel(GLI_tdstTexture *p_stTexture, char cQuality);
void TEX_vSetDepthQualityLevel(GLI_tdstTexture *p_stTexture, char cQuality);
void TEX_vSetTextureCyclingMode(GLI_tdstTexture *p_stTexture, ubiU8 ucMode);
void TEX_vSetTextureTilingMode(GLI_tdstTexture *p_stTexture, int bTileU, int bTileV);

#endif
