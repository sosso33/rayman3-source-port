/*
 * tex.c — module TEX : accesseurs des textures (feuilles).
 * Commentaire avant chaque fonction : décalages des copies d'origine dans la section de code du fragment Mac.
 * EN: tex.c — TEX module: texture accessors (leaves).
 * Comment before each function: offsets of the original copies in the code section of the Mac fragment.
 */
#include "tex.h"

/* 0x17a520 */
ubiS32 TEX_fn_lGetTextureCaps(GLI_tdstTexture *p_stTexture)
{
    return (ubiS32)p_stTexture->lTextureCaps;
}

/* 0x17a4d0 */
void TEX_fn_vSetTextureCaps(GLI_tdstTexture *p_stTexture, ubiS32 lCaps)
{
    p_stTexture->lTextureCaps = (ubiU32)lCaps;
}

/* 0x17a5c0 */
ubiS32 TEX_fn_lGetTextureRealHeight(GLI_tdstTexture *p_stTexture)
{
    return p_stTexture->lRealHeight;
}

/* 0x17a570 */
ubiS32 TEX_fn_lGetTextureRealWidth(GLI_tdstTexture *p_stTexture)
{
    return p_stTexture->lRealWidth;
}

/* 0x17a340 */
ubiU8 TEX_ucGetTextureQualityLevel(GLI_tdstTexture *p_stTexture)
{
    return p_stTexture->ucTextureQuality;
}

/* 0x17a390 */
void TEX_vSetTextureQualityLevel(GLI_tdstTexture *p_stTexture, char cQuality)
{
    p_stTexture->ucTextureQuality = (ubiU8)cQuality;
}

/* 0x17a2f0 */
void TEX_vSetDepthQualityLevel(GLI_tdstTexture *p_stTexture, char cQuality)
{
    p_stTexture->ucDepthQuality = (ubiU8)cQuality;
}

/* 0x17a3e0 */
void TEX_vSetTextureCyclingMode(GLI_tdstTexture *p_stTexture, ubiU8 ucMode)
{
    p_stTexture->ucCyclingMode = ucMode;
}

/* 0x17a430 : choisit la répétition en U et en V ; les autres bits du mode sont conservés
 * EN: chooses the tiling in U and V; the other bits of the mode are kept */
void TEX_vSetTextureTilingMode(GLI_tdstTexture *p_stTexture, int bTileU, int bTileV)
{
    p_stTexture->ucCyclingMode &= (ubiU8)~TEX_C_ucTilingMask;
    if (bTileU) {
        if (bTileV)
            p_stTexture->ucCyclingMode |= TEX_C_ucTilingU | TEX_C_ucTilingV;
        else
            p_stTexture->ucCyclingMode |= TEX_C_ucTilingU;
    } else if (bTileV) {
        p_stTexture->ucCyclingMode |= TEX_C_ucTilingV;
    }
}
