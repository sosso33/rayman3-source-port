/*
 * wat.c — module WAT : paramètres et capacités de l'effet d'eau.
 * Globales : src/wat/globals.tsv.
 * Vague 4 : WAT_bIsWaterMaterial, WAT_vClose (interfaces Direct3D : src/gli/gli_dx8.h).
 */
#include "wat.h"
#include "../gli/gli.h"
#include "../gli/gli_dx8.h"
#include "../platform/r3_port.h"

extern ubiS32 WAT_g_bRandomImpulseGeneration;
extern ubiU32 WAT_g_ulRandomImpulsePeriod;    /* supposé */
extern ubiS32 WAT_g_bCapsTested;
extern ubiU32 WAT_g_bCapsOk;
extern ubiU32 WAT_g_ulTextureSize;
extern ubiU32 WAT_g_ulTextureHalfSizeMinus1;

/* 0x121390 */
void WAT_vSetRandomImpulseGeneration(ubiS32 bActive, ubiU32 ulPeriod)
{
    WAT_g_bRandomImpulseGeneration = bActive;
    WAT_g_ulRandomImpulsePeriod = ulPeriod;
}

/* 0x121f60 : capacités du périphérique (testées une seule fois) : ADDSIGNED et SUBTRACT sont nécessaires */
ACP_tdxBool WAT_bTestCaps(void *p_vCaps)
{
    const ubiU32 ulNeeded = WAT_C_ulTexOpCapsAddSigned | WAT_C_ulTexOpCapsSubtract;

    if (WAT_g_bCapsTested == 0 && p_vCaps != NULL) {
        ubiU32 ulTexOpCaps = ((WAT_tdstD3DCaps8_ *)p_vCaps)->ulTextureOpCaps;

        WAT_g_bCapsTested = 1;
        WAT_g_bCapsOk = (ulTexOpCaps & ulNeeded) == ulNeeded;
    }
    return (ACP_tdxBool)WAT_g_bCapsOk;
}

/* 0x121fd0 */
void WAT_vSetTextureSize(ubiU32 ulSize)
{
    WAT_g_ulTextureSize = ulSize;
    WAT_g_ulTextureHalfSizeMinus1 = (ulSize >> 1) - 1;
}

/* ==== Vague 4 (lot affichage) ============================================================================ */

#define WAT_C_lNbTextureStages 4                /* étages de texture d'un matériau examinés */

extern ubiU32 WAT_g_ulWaterTextureStage;
extern IDirect3DTexture8 *WAT_g_a2_p_stWaveTextures[2];
extern IDirect3DTexture8 *WAT_g_p_stWaterTexture;
extern void *WAT_g_p_vHeightBuffer;
extern void *WAT_g_p_vHeightBuffer2;
extern ubiU32 WAT_g_ulUnknown19aef0;
extern ubiU32 WAT_g_ulUnknown19aefc;
extern const char WAT_g_szWaterEffect[];

/* 0x1201f0 : un étage de texture du matériau porte-t-il « watereffect » ? Mémorise le dernier étage trouvé. */
ACP_tdxBool WAT_bIsWaterMaterial(GEO_tdstElementIndexedTriangles *p_stElement)
{
    GLI_tdstMaterial *p_stMaterial = (GLI_tdstMaterial *)p_stElement->hMaterial;
    ACP_tdxBool bFound = 0;
    ubiU32 ulStage;

    for (ulStage = 0; ulStage < WAT_C_lNbTextureStages; ulStage++) {
        GLI_tdstTexture *p_stTexture = p_stMaterial->a_stMultiMaterial[ulStage].pst_Texture;

        if (p_stTexture == NULL || p_stTexture->a128_cFileName[0] == 0)
            continue;
        if (strstr(p_stTexture->a128_cFileName, WAT_g_szWaterEffect) != NULL) {
            bFound = 1;
            WAT_g_ulWaterTextureStage = ulStage;
        }
    }
    return bFound;
}

/* 0x1219e0 : libère les textures et les tampons de l'effet d'eau */
void WAT_vClose(void)
{
    if (WAT_g_a2_p_stWaveTextures[0] != NULL) {
        IDirect3DTexture8_Release(WAT_g_a2_p_stWaveTextures[0]);
        WAT_g_a2_p_stWaveTextures[0] = NULL;
    }
    if (WAT_g_a2_p_stWaveTextures[1] != NULL) {
        IDirect3DTexture8_Release(WAT_g_a2_p_stWaveTextures[1]);
        WAT_g_a2_p_stWaveTextures[1] = NULL;
    }
    if (WAT_g_p_vHeightBuffer2 != NULL) {
        HMU_fn_vFree(&WAT_g_p_vHeightBuffer2, 1);
        WAT_g_p_vHeightBuffer2 = NULL;
    }
    if (WAT_g_p_vHeightBuffer != NULL) {
        HMU_fn_vFree(&WAT_g_p_vHeightBuffer, 1);
        WAT_g_p_vHeightBuffer = NULL;
    }
    if (WAT_g_p_stWaterTexture != NULL) {
        IDirect3DTexture8_Release(WAT_g_p_stWaterTexture);
        WAT_g_p_stWaterTexture = NULL;
    }
    WAT_g_bRandomImpulseGeneration = 0;
    WAT_g_ulRandomImpulsePeriod = 0;
    WAT_g_ulUnknown19aef0 = 0;
    WAT_g_ulUnknown19aefc = 0;
}
