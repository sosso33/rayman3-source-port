/*
 * tex_compress.c — module TEX, vague 7 (lot gli) : réduction des textures d'un canal mémoire pour qu'elles tiennent
 * dans la mémoire de textures permise par le pilote.
 * Globales : src/gli/globals.tsv (tables des textures, informations du pilote).
 *
 * EN: tex_compress.c — TEX module, wave 7 (batch gli): shrinking the textures of a memory channel so that they
 * fit in the texture memory allowed by the driver.
 * Globals: src/gli/globals.tsv (texture tables, driver information).
 */
#include "../gli/gli.h"
#include "../gli/gli_dx8.h"

ubiU8 HMU_fn_ucGetFixNormalMemoryBlock(void);
ubiU8 HMU_fn_ucGetLevelNormalMemoryBlock(void);
ubiU8 HMU_fn_ucGetTransition1NormalMemoryBlock(void);

#define TEX_C_ulDriverCapsNonSquareTextures 0x00000002u /* ulCapsFlags : textures non carrées acceptées (supposé)
                                                         * EN: ulCapsFlags: non-square textures accepted (assumed) */
#define TEX_C_ulDriverFlagLessTextureMemory 0x00000080u /* ulFlags : 32 Ko de moins pour les textures (supposé)
                                                         * EN: ulFlags: 32 KB less for textures (assumed) */
#define TEX_C_lTextureMemoryMargin 32768
#define TEX_C_lNoTextureMemoryLimit -1          /* mémoire permise : pas de limite | EN: allowed memory: no limit */
#define TEX_C_lNbCompressionPasses 10
#define TEX_C_ucQualityHigh 10                  /* niveaux de qualité (TEX_ucGetTextureQualityLevel), noms supposés
                                                 * EN: quality levels (TEX_ucGetTextureQualityLevel), names assumed */
#define TEX_C_ucQualityLow 30
#define TEX_C_uwMinReducedSize 4                /* pas de réduction en dessous de 4 + 1 texels
                                                 * EN: no shrinking below 4 + 1 texels */

/* Divise la largeur de la texture par 2 ; rend la place gagnée
 * EN: Divides the texture width by 2; returns the space gained */
static ubiS32 TEX_fn_lHalveWidth(GLI_tdstTexture *p_stTexture)
{
    ubiU32 ulFormat = p_stTexture->ulLoadedTextureFormat;
    ubiS32 lBefore = GLI_DRV_lGetTextureSize(p_stTexture, ulFormat);

    p_stTexture->lWidth = (ubiU16)((ubiS32)p_stTexture->lWidth >> 1);
    return lBefore - GLI_DRV_lGetTextureSize(p_stTexture, ulFormat);
}

/* Divise la hauteur de la texture par 2 ; rend la place gagnée
 * EN: Divides the texture height by 2; returns the space gained */
static ubiS32 TEX_fn_lHalveHeight(GLI_tdstTexture *p_stTexture)
{
    ubiU32 ulFormat = p_stTexture->ulLoadedTextureFormat;
    ubiS32 lBefore = GLI_DRV_lGetTextureSize(p_stTexture, ulFormat);

    p_stTexture->lHeight = (ubiU16)((ubiS32)p_stTexture->lHeight >> 1);
    return lBefore - GLI_DRV_lGetTextureSize(p_stTexture, ulFormat);
}

/* Divise les deux côtés par 2 s'ils dépassent tous deux 4 texels ; rend la place gagnée (0 sinon)
 * EN: Divides both sides by 2 if both exceed 4 texels; returns the space gained (0 otherwise) */
static ubiS32 TEX_fn_lHalveTexture(GLI_tdstTexture *p_stTexture)
{
    ubiU32 ulFormat = p_stTexture->ulLoadedTextureFormat;
    ubiS32 lBefore;

    if (!(p_stTexture->lHeight > TEX_C_uwMinReducedSize && p_stTexture->lWidth > TEX_C_uwMinReducedSize))
        return 0;
    lBefore = GLI_DRV_lGetTextureSize(p_stTexture, ulFormat);
    p_stTexture->lHeight = (ubiU16)((ubiS32)p_stTexture->lHeight >> 1);
    p_stTexture->lWidth = (ubiU16)((ubiS32)p_stTexture->lWidth >> 1);
    return lBefore - GLI_DRV_lGetTextureSize(p_stTexture, ulFormat);
}

/* 0x1f85b0 : réduit les textures du canal : d'abord aux dimensions permises par le pilote (carrées sauf si le
 * pilote accepte les autres, côté maximal), puis, tant que leur taille dépasse la mémoire permise au canal (10 passes
 * au plus), divise par 2 les textures de qualité haute (dernières d'abord, deux fois chacune), puis les autres, puis
 * celles de qualité basse. Rend toujours 0.
 * EN: shrinks the textures of the channel: first to the dimensions allowed by the driver (square unless the
 * driver accepts others, maximum side), then, as long as their size exceeds the memory allowed to the
 * channel (10 passes at most), divides by 2 the high-quality textures (last ones first, twice each), then
 * the others, then the low-quality ones. Always returns 0. */
ubiS32 TEX_lComputeCompressionInChannel(ubiU8 ucChannel)
{
    ubiS32 lSize = GLI_lComputeTexturesSizeInChannel(ucChannel);
    ubiS32 lBudget, lPasses, bHighQualityLeft, i;
    ubiU32 ulMaxSize;

    if (ucChannel == HMU_fn_ucGetLevelNormalMemoryBlock())
        lBudget = GLI_DX8_g_stDriverInfo.lLevelTextureMemory;
    else if ((ubiS32)ucChannel == HMU_fn_ucGetFixNormalMemoryBlock() + 1)
        lBudget = GLI_DX8_g_stDriverInfo.lFixTextureMemory;
    else if (ucChannel == HMU_fn_ucGetTransition1NormalMemoryBlock())
        lBudget = GLI_DX8_g_stDriverInfo.lTransitionTextureMemory;
    else
        lBudget = GLI_DX8_g_stDriverInfo.lOtherTextureMemory;
    if (GLI_DX8_g_stDriverInfo.ulFlags & TEX_C_ulDriverFlagLessTextureMemory)
        lBudget -= TEX_C_lTextureMemoryMargin;
    ulMaxSize = GLI_DX8_g_stDriverInfo.ulMaxTextureSize;
    if (!(GLI_DX8_g_stDriverInfo.ulCapsFlags & TEX_C_ulDriverCapsNonSquareTextures)) {
        /* textures rendues carrées (côté le plus petit), puis ramenées au côté maximal
         * EN: textures made square (smallest side), then brought down to the maximum side */
        for (i = 0; i < GLI_C_lMaxTextures; i++) {
            if ((ubiS32)ucChannel != (ubiS32)GLI_g_a_ulTextureChannel[i])
                continue;
            while (GLI_g_a_p_stTextures[i]->lWidth > GLI_g_a_p_stTextures[i]->lHeight)
                lSize -= TEX_fn_lHalveWidth(GLI_g_a_p_stTextures[i]);
            while (GLI_g_a_p_stTextures[i]->lWidth < GLI_g_a_p_stTextures[i]->lHeight)
                lSize -= TEX_fn_lHalveHeight(GLI_g_a_p_stTextures[i]);
            while (GLI_g_a_p_stTextures[i]->lWidth > ulMaxSize) {
                lSize -= TEX_fn_lHalveWidth(GLI_g_a_p_stTextures[i]);
                lSize -= TEX_fn_lHalveHeight(GLI_g_a_p_stTextures[i]);
            }
        }
    } else {
        for (i = 0; i < GLI_C_lMaxTextures; i++) {
            if ((ubiS32)ucChannel != (ubiS32)GLI_g_a_ulTextureChannel[i])
                continue;
            while (GLI_g_a_p_stTextures[i]->lWidth > ulMaxSize)
                lSize -= TEX_fn_lHalveWidth(GLI_g_a_p_stTextures[i]);
        }
        for (i = 0; i < GLI_C_lMaxTextures; i++) {
            if ((ubiS32)ucChannel != (ubiS32)GLI_g_a_ulTextureChannel[i])
                continue;
            while (GLI_g_a_p_stTextures[i]->lHeight > ulMaxSize)
                lSize -= TEX_fn_lHalveHeight(GLI_g_a_p_stTextures[i]);
        }
    }
    if (lBudget == TEX_C_lNoTextureMemoryLimit)
        return 0;
    lPasses = TEX_C_lNbCompressionPasses;
    bHighQualityLeft = 1;
    while (lSize > lBudget && lPasses-- > 0) {
        if (bHighQualityLeft) {
            bHighQualityLeft--;
            for (i = GLI_C_lMaxTextures - 1; i >= 0 && lSize > lBudget; i--) {
                if ((ubiS32)ucChannel != (ubiS32)GLI_g_a_ulTextureChannel[i]
                    || TEX_ucGetTextureQualityLevel(GLI_g_a_p_stTextures[i]) != TEX_C_ucQualityHigh)
                    continue;
                bHighQualityLeft++;
                lSize -= TEX_fn_lHalveTexture(GLI_g_a_p_stTextures[i]);
                if (lSize < lBudget)
                    continue;
                lSize -= TEX_fn_lHalveTexture(GLI_g_a_p_stTextures[i]);
            }
        }
        for (i = 0; i < GLI_C_lMaxTextures && lSize > lBudget; i++) {
            if ((ubiS32)ucChannel != (ubiS32)GLI_g_a_ulTextureChannel[i]
                || TEX_ucGetTextureQualityLevel(GLI_g_a_p_stTextures[i]) == TEX_C_ucQualityHigh
                || TEX_ucGetTextureQualityLevel(GLI_g_a_p_stTextures[i]) == TEX_C_ucQualityLow)
                continue;
            lSize -= TEX_fn_lHalveTexture(GLI_g_a_p_stTextures[i]);
        }
        for (i = 0; i < GLI_C_lMaxTextures && lSize > lBudget; i++) {
            if ((ubiS32)ucChannel != (ubiS32)GLI_g_a_ulTextureChannel[i]
                || TEX_ucGetTextureQualityLevel(GLI_g_a_p_stTextures[i]) != TEX_C_ucQualityLow)
                continue;
            lSize -= TEX_fn_lHalveTexture(GLI_g_a_p_stTextures[i]);
        }
    }
    return 0;
}
