/*
 * hea.c — module HEA : capacités et taille de la texture de chaleur.
 * Globales : src/hea/globals.tsv.
 * Vague 4 : HEA_vSetTexture, HEA_bIsHeatMaterial, HEA_SpreadHeat, HEA_vClose (interfaces Direct3D :
 * src/gli/gli_dx8.h).
 */
#include "hea.h"
#include "../gli/gli.h"
#include "../gli/gli_dx8.h"
#include "../gam/gam_engine_struct.h"
#include "../platform/r3_port.h"

extern ubiS32 HEA_g_bCapsTested;
extern ubiU32 HEA_g_bCapsOk;
extern ubiU32 HEA_g_ulTextureSizeDiv4;        /* taille de la texture / 4 */

/* 0xfef30 : capacités du périphérique (testées une seule fois, si p_stCaps n'est pas nul) */
ACP_tdxBool HEA_bTestCaps(void *p_vCaps)
{
    if (HEA_g_bCapsTested == 0 && p_vCaps != NULL) {
        ubiU32 ulTexOpCaps = ((HEA_tdstD3DCaps8_ *)p_vCaps)->ulTextureOpCaps;

        HEA_g_bCapsTested = 1;
        HEA_g_bCapsOk = ulTexOpCaps & HEA_C_ulTexOpCapsDisable;
    }
    return (ACP_tdxBool)HEA_g_bCapsOk;
}

/* 0xfef90 */
void HEA_vSetTextureSize(ubiU32 ulSize)
{
    HEA_g_ulTextureSizeDiv4 = ulSize >> 2;
}

/* ==== Vague 4 (lot affichage) ============================================================================ */

#define HEA_C_lNbTextureStages 4                /* étages de texture d'un matériau examinés */
#define HEA_C_lBounceFactor 10                  /* un texel qui atteint 10 fois sa vitesse repart en sens inverse */
#define HEA_C_ulHeatPalette 2                   /* palette de la texture de chaleur */

extern IDirect3DDevice8 *GLI_DX8_g_p_stDevice;
extern tdstEngineStructure GAM_g_stEngineStructure;
extern IDirect3DTexture8 *HEA_g_p_stHeatTexture;
extern ubiU32 HEA_g_ulHeatTextureStage;
extern ubiU8 *HEA_g_p_ucLockedBits;
extern ubiS8 *HEA_g_d_cHeatSpeeds;
extern void *HEA_g_p_vHeatBuffer;
extern ubiU32 HEA_g_ulNextSpreadTime;
extern ubiU32 HEA_g_ulSpreadPeriod;
extern ubiU32 HEA_g_ulSpreadCounter;
extern ubiU32 HEA_g_ulUnknown18aef4;
extern ubiU32 HEA_g_ulUnknown18af00;

/* 0xfe0d0 : texture de chaleur (palettisée) sur l'étage 0 */
void HEA_vSetTexture(void)
{
    IDirect3DDevice8_SetCurrentTexturePalette(GLI_DX8_g_p_stDevice, HEA_C_ulHeatPalette);
    IDirect3DDevice8_SetTexture(GLI_DX8_g_p_stDevice, 0, HEA_g_p_stHeatTexture);
}

/* 0xfe160 : un étage de texture du matériau porte-t-il « _heatfx » (ou « _HEATFX ») ? Mémorise l'étage. */
ACP_tdxBool HEA_bIsHeatMaterial(GEO_tdstElementIndexedTriangles *p_stElement)
{
    GLI_tdstMaterial *p_stMaterial = (GLI_tdstMaterial *)p_stElement->hMaterial;
    ubiU32 ulStage;

    for (ulStage = 0; ulStage < HEA_C_lNbTextureStages; ulStage++) {
        GLI_tdstTexture *p_stTexture = p_stMaterial->a_stMultiMaterial[ulStage].pst_Texture;

        if (p_stTexture == NULL || p_stTexture->a128_cFileName[0] == 0)
            continue;
        if (strstr(p_stTexture->a128_cFileName, "_heatfx") != NULL) {
            HEA_g_ulHeatTextureStage = ulStage;
            return 1;
        }
        if (strstr(p_stTexture->a128_cFileName, "_HEATFX") != NULL) {
            HEA_g_ulHeatTextureStage = ulStage;
            return 1;
        }
    }
    return 0;
}

/* 0xfe270 : anime la texture de chaleur : chaque texel avance de sa vitesse, une fois par période écoulée depuis
 * le dernier appel ; arrivé à 10 fois sa vitesse, il repart en sens inverse */
void HEA_SpreadHeat(void)
{
    DX8_tdstLockedRect stLocked;

    if (HEA_g_p_ucLockedBits != NULL || HEA_g_p_stHeatTexture == NULL)
        return;
    IDirect3DTexture8_LockRect(HEA_g_p_stHeatTexture, 0, &stLocked, NULL, 0);
    HEA_g_p_ucLockedBits = (ubiU8 *)stLocked.p_vBits;

    if (HEA_g_ulNextSpreadTime == 0)
        HEA_g_ulNextSpreadTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
    if (HEA_g_ulNextSpreadTime > GAM_g_stEngineStructure.ulCurrentTimerCount)
        HEA_g_ulNextSpreadTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
    while (HEA_g_ulNextSpreadTime < GAM_g_stEngineStructure.ulCurrentTimerCount) {
        ubiU32 ulNb = HEA_g_ulTextureSizeDiv4 * HEA_g_ulTextureSizeDiv4;
        ubiS8 *p_cSpeed = HEA_g_d_cHeatSpeeds;
        ubiU8 *p_ucTexel = HEA_g_p_ucLockedBits;

        HEA_g_ulSpreadCounter++;
        for (; ulNb != 0; ulNb--) {
            ubiS8 cSpeed = *p_cSpeed;
            ubiU8 ucTexel = *p_ucTexel;

            if ((ubiS8)ucTexel == cSpeed * HEA_C_lBounceFactor) {
                *p_cSpeed = (ubiS8)-cSpeed;
                cSpeed = (ubiS8)-cSpeed;
            }
            *p_ucTexel = (ubiU8)(ucTexel + cSpeed);
            p_ucTexel++;
            p_cSpeed++;
        }
        HEA_g_ulNextSpreadTime += HEA_g_ulSpreadPeriod;
    }
    IDirect3DTexture8_UnlockRect(HEA_g_p_stHeatTexture, 0);
    HEA_g_p_ucLockedBits = NULL;
}

/* 0xfe400 : libère les tampons et la texture de chaleur */
void HEA_vClose(void)
{
    if (HEA_g_d_cHeatSpeeds != NULL) {
        HMU_fn_vFree((void **)&HEA_g_d_cHeatSpeeds, 1);
        HEA_g_d_cHeatSpeeds = NULL;
    }
    if (HEA_g_p_vHeatBuffer != NULL) {
        HMU_fn_vFree(&HEA_g_p_vHeatBuffer, 1);
        HEA_g_p_vHeatBuffer = NULL;
    }
    if (HEA_g_p_stHeatTexture != NULL) {
        IDirect3DTexture8_Release(HEA_g_p_stHeatTexture);
        HEA_g_p_stHeatTexture = NULL;
    }
    HEA_g_ulUnknown18aef4 = 0;
    HEA_g_ulUnknown18af00 = 0;
    HEA_g_ulNextSpreadTime = 0;
}

/* ==== Vague 7 ============================================================================================ */

#define HEA_C_xRandMax 32767.0f

/* Valeur tirée dans [xMin, xMin + xRange] : xMin + xRange * rand() / 32767 */
static MTH_tdxReal HEA_fn_xRandom(MTH_tdxReal xMin, MTH_tdxReal xRange)
{
    MTH_tdxReal xRand = (MTH_tdxReal)rand();

    return xMin + (xRange * xRand) / HEA_C_xRandMax;
}

/* 0xfe4f0 : texels de la texture de chaleur tirés entre -10 et 10, vitesse de chaque texel tirée (+1 ou -1) ;
 * tout est libéré si la texture ne se verrouille ou ne se déverrouille pas */
void HEA_vGenerateTexture(void)
{
    DX8_tdstLockedRect stLocked;
    ubiU32 ulI;

    if (IDirect3DTexture8_LockRect(HEA_g_p_stHeatTexture, 0, &stLocked, NULL, 0) < 0) {
        HEA_vClose();
        return;
    }
    HEA_g_p_ucLockedBits = (ubiU8 *)stLocked.p_vBits;
    for (ulI = 0; ulI < HEA_g_ulTextureSizeDiv4 * HEA_g_ulTextureSizeDiv4; ulI++)
        HEA_g_p_ucLockedBits[ulI] = (ubiU8)R3_FloatToS32(HEA_fn_xRandom(-10.0f, 20.0f));
    if (IDirect3DTexture8_UnlockRect(HEA_g_p_stHeatTexture, 0) < 0) {
        HEA_vClose();
        return;
    }
    HEA_g_p_ucLockedBits = NULL;
    for (ulI = 0; ulI < HEA_g_ulTextureSizeDiv4 * HEA_g_ulTextureSizeDiv4; ulI++)
        HEA_g_d_cHeatSpeeds[ulI] = HEA_fn_xRandom(-1.0f, 2.0f) > 0.0f ? 1 : -1;
}
