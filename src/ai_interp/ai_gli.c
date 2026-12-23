/*
 * ai_gli.c — fonctions de l'IA qui lisent l'état de l'affichage (GLI) : effets spéciaux demandés et disponibles,
 * propriétés d'un matériau visuel.
 * EN: ai_gli.c — AI functions that read the display state (GLI): requested and available special effects,
 * properties of a visual material.
 */
#include "ai_interp.h"
#include "../gli/gli.h"

#define GLI_C_ulSFXLightReflection 0x1u       /* bits de ulSFXOptions / ulSFXCaps (supposés)
                                               * EN: bits of ulSFXOptions / ulSFXCaps (assumed) */
#define GLI_C_ulSFXWaterCircles 0x2u

/* 0x38ee0 — ronds dans l'eau demandés et disponibles | EN: ripples in water requested and available */
tdstNodeInterpret *fn_p_st_SFX_GetWaterCirclesStatus(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                     tdstGetSetParam *p_stParam)
{
    GLI_tdstInternalGlobalValues *p_stGlobals = GLI_BIG_GLOBALS;
    ubiU8 bOn = 0;

    (void)hSO;
    if ((p_stGlobals->ulSFXOptions & GLI_C_ulSFXWaterCircles) == GLI_C_ulSFXWaterCircles &&
        (p_stGlobals->ulSFXCaps & GLI_C_ulSFXWaterCircles) == GLI_C_ulSFXWaterCircles)
        bOn = 1;
    p_stParam->uParam.lValue = bOn;
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode;
}

/* 0x38fb0 — reflets de lumière demandés et disponibles | EN: light reflections requested and available */
tdstNodeInterpret *fn_p_st_SFX_GetLightReflectionStatus(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                        tdstGetSetParam *p_stParam)
{
    GLI_tdstInternalGlobalValues *p_stGlobals = GLI_BIG_GLOBALS;
    ubiU8 bOn = 0;

    (void)hSO;
    if ((p_stGlobals->ulSFXOptions & GLI_C_ulSFXLightReflection) == GLI_C_ulSFXLightReflection &&
        (p_stGlobals->ulSFXCaps & GLI_C_ulSFXLightReflection) == GLI_C_ulSFXLightReflection)
        bOn = 1;
    p_stParam->uParam.lValue = bOn;
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode;
}

/* ---- Matériau visuel ---- | EN: ---- Visual material ---- */

#define AI_C_eFuncMatColor 98
#define AI_C_eFuncMatSpecularColor 99
#define AI_C_eFuncMatSpecularExponent 100
#define AI_C_eFuncMatDiffuse 101
#define AI_C_eFuncMatAmbient 102
#define AI_C_eFuncMatScrollU 103
#define AI_C_eFuncMatScrollV 104
#define AI_C_eFuncMatCurrentAnimatedTexture 105
#define AI_C_eFuncMatNbAnimatedTextures 106

void fn_vConvertColorToParam(GEO_tdstColor *p_stColor, tdstGetSetParam *p_stParam);
/* vide dans cette version (blr seul) : la couleur et l'exposant ne sont pas écrits
 * EN: empty in this version (blr only): the color and exponent are not written */
void GLI_xGetMaterialSpecularCoef(GLI_tdstMaterial *p_stMat, ubiS32 *p_lExponent, GEO_tdstColor *p_stColor);

/* 0x3ac80 — propriété du matériau visuel donné en argument (couleurs, défilement de la texture, textures animées) ;
 * 0 pour un matériau nul ou un identifiant inconnu
 * EN: property of the visual material given as argument (colors, texture scrolling, animated textures); 0 for a
 * null material or an unknown identifier */
tdstNodeInterpret *fn_p_stVisualMaterialFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                 tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    GLI_tdstMaterial *hMaterial;
    /* non initialisés dans l'original : GLI_xGetMaterialSpecularCoef ne les écrit pas (pile à zéro du banc)
     * EN: uninitialized in the original: GLI_xGetMaterialSpecularCoef does not write them (test bench's zeroed
     * stack) */
    GEO_tdstColor stColor = {0};
    ubiS32 lExponent = 0, lMode = 0;
    MTH_tdxReal xU = 0.0f, xV = 0.0f;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    hMaterial = (GLI_tdstMaterial *)p_stParam->uParam.pValue;
    if (hMaterial != NULL) {
        switch (eFuncId) {
        case AI_C_eFuncMatColor:
            GLI_xGetMaterialColor(hMaterial, &stColor);
            fn_vConvertColorToParam(&stColor, p_stParam);
            return p_stNode;
        case AI_C_eFuncMatSpecularColor:
            GLI_xGetMaterialSpecularCoef(hMaterial, &lExponent, &stColor);
            fn_vConvertColorToParam(&stColor, p_stParam);
            return p_stNode;
        case AI_C_eFuncMatSpecularExponent:
            GLI_xGetMaterialSpecularCoef(hMaterial, &lExponent, &stColor);
            p_stParam->uParam.lValue = lExponent;
            p_stParam->eType = AI_C_eGetSetTypeInteger;
            return p_stNode;
        case AI_C_eFuncMatDiffuse:
            GLI_xGetMaterialDiffuseCoef(hMaterial, &stColor);
            fn_vConvertColorToParam(&stColor, p_stParam);
            return p_stNode;
        case AI_C_eFuncMatAmbient:
            GLI_xGetMaterialAmbientCoef(hMaterial, &stColor);
            fn_vConvertColorToParam(&stColor, p_stParam);
            return p_stNode;
        case AI_C_eFuncMatScrollU:
            GLI_xGetMaterialTextureScrollingCoef(hMaterial, 0, &lMode, &xU, &xV);
            p_stParam->uParam.xValue = xU;
            p_stParam->eType = AI_C_eGetSetTypeReal;
            return p_stNode;
        case AI_C_eFuncMatScrollV:
            GLI_xGetMaterialTextureScrollingCoef(hMaterial, 0, &lMode, &xU, &xV);
            p_stParam->uParam.xValue = xV;
            p_stParam->eType = AI_C_eGetSetTypeReal;
            return p_stNode;
        case AI_C_eFuncMatCurrentAnimatedTexture:
            p_stParam->uParam.lValue = GLI_lGetCurrentAnimatedTextureNumber(hMaterial);
            p_stParam->eType = AI_C_eGetSetTypeInteger;
            return p_stNode;
        case AI_C_eFuncMatNbAnimatedTextures:
            p_stParam->uParam.lValue = GLI_lGetMaterialNumberOfAnimatedTexture(hMaterial);
            p_stParam->eType = AI_C_eGetSetTypeInteger;
            return p_stNode;
        }
    }
    p_stParam->uParam.lValue = 0;
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode;
}
