/*
 * hea.c — module HEA : capacités et taille de la texture de chaleur.
 * Globales : src/hea/globals.tsv.
 * Non recompilées (appels indirects aux interfaces Direct3D par __ptr_glue) : HEA_vSetTexture, HEA_SpreadHeat,
 * HEA_vClose, HEA_bInit.
 */
#include "hea.h"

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
