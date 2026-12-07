/*
 * wat.c — module WAT : paramètres et capacités de l'effet d'eau.
 * Globales : src/wat/globals.tsv.
 * Non recompilées (appels indirects aux interfaces Direct3D par __ptr_glue) : WAT_vRenderTextures, WAT_vClose.
 */
#include "wat.h"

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
