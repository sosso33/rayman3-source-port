/*
 * shw.c — module SHW : compteur d'ombres de la trame, dessin et envoi à l'affichage des ombres des personnages.
 * Globales : src/shw/globals.tsv.
 * Non recompilée : SHW_fn_vInitShadow (appelle une fonction sans nom, 0x178520, de GLI : matériau).
 */
#include "shw.h"

extern ubiS16 SHW_g_wNbShadows;
extern HIE_tdstSuperObject *SHW_g_a_p_stShadowCharacters[SHW_C_lMaxShadows];
extern ubiS16 SHW_g_a_xShadowElements[SHW_C_lMaxShadows];
extern GEO_tdstGeometricObject *SHW_g_a_p_stShadowObjects[SHW_C_lMaxShadows];
extern GLI_tdstMaterial *SHW_g_p_stShadowMaterial;

/* 0x1694b0 0x1694f0 (SHW_fn_vGlobalInitShadowCounter, même code) : aucune ombre dans la trame */
void SHW_fn_vInitShadowCounter(void)
{
    SHW_g_wNbShadows = 0;
}

/* 0x169240 : le personnage figure-t-il parmi les ombres de la trame précédente ? */
ACP_tdxBool SHW_bDidCharacterHaveAShadowLastFrame(HIE_tdstSuperObject *p_stSO)
{
    ubiS32 lNb = SHW_g_wNbShadows, i;

    for (i = 0; i < lNb; i++)
        if (SHW_g_a_p_stShadowCharacters[i] == p_stSO)
            return 1;
    return 0;
}

/* 0x169540 : libère les tampons de sommets des objets d'ombre */
void SHW_fn_vDesInitShadow(ubiS16 hDevice)
{
    ubiS16 i;

    (void)hDevice;
    for (i = 0; i < SHW_C_lMaxShadows; i++)
        if (SHW_g_a_p_stShadowObjects[i] != NULL)
            GLI_vFreeVertexBufferForRealTimeComputedGeometricObject(SHW_g_a_p_stShadowObjects[i]);
    GLI_fn_vDeleteVertexBufferForShadowVol();
}

/* 0x169110 : ombre d'un personnage qui en a une, hors transition. Avec le tampon stencil, les ombres de qualité
 * supérieure à 2 (volumes) ne passent pas par ici ; la qualité 3 est dessinée comme la 2. */
void SHW_fn_vDrawShadow(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *p_stSO,
                        HIE_tdstSuperObject *p_stFather, ubiS32 lDrawMask)
{
    ubiU32 ulCustomBits = fn_ulStandardGameGetCustomBitsSO(p_stSO);
    ubiU8 bTransition = fn_bIsTransitionInProgress();
    tdst3dData *p_st3dData;
    ubiS16 xQuality;

    if ((ulCustomBits & SHW_C_ulCustomBitShadow) == 0 || bTransition != 0)
        return;
    p_st3dData = M_hEngineObject(p_stSO)->h_3dData;
    xQuality = p_st3dData->xShadowQuality;
    if (GLI_g_bStencilAvailable != 0 && xQuality > 2)
        return;
    if (xQuality == SHW_C_xDynamicShadowQuality)
        p_st3dData->xShadowQuality = (ubiS16)(xQuality - 1);
    shw_fn_vInternalDrawShadow(p_stVpt, p_stSO, p_stFather, lDrawMask);
    M_hEngineObject(p_stSO)->h_3dData->xShadowQuality = xQuality;
}

/* 0x1692e0 : envoie l'objet d'ombre de la trame à l'affichage, avec le matériau d'ombre du personnage et un alpha
 * global adapté (plan lointain, transparence du super-objet ou opaque) */
void SHW_fn_vSentToViewPort(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *p_stSO,
                            HIE_tdstSuperObject *p_stFather, ubiS32 lDrawMask, GEO_tdstGeometricObject *p_stObject)
{
    ubiS32 lAddedMask = 0;
    MTH_tdxReal xSavedAlpha;

    (void)p_stFather;
    SHW_g_p_stShadowMaterial = (GLI_tdstMaterial *)M_hEngineObject(p_stSO)->h_3dData->p_stShadowVisualMaterial;
    GEO_vSetVisualMaterialOfIndexedTriangles(p_stObject, SHW_g_a_xShadowElements[SHW_g_wNbShadows],
                                             SHW_g_p_stShadowMaterial);
    HIE_fn_bLoadIdentity();
    if (fn_ulStandardGameGetCustomBitsSO(p_stSO) & SHW_C_ulCustomBitZFarFade) {
        MTH_tdxReal xTransparency;

        xSavedAlpha = GLI_vGetGlobalAlpha();
        xTransparency = p_stSO->fTransparenceLevel;
        GLI_vSetGlobalAlpha(GEO_xGetZFarTransparencyLevel() * xTransparency);
        lDrawMask &= ~SHW_C_lDrawMaskCleared;
    } else if ((p_stSO->lDrawModeMask & SHW_C_lDrawModeTransparent) == 0) {
        lDrawMask &= ~SHW_C_lDrawMaskCleared;
        xSavedAlpha = GLI_vGetGlobalAlpha();
        GLI_vSetGlobalAlpha(p_stSO->fTransparenceLevel);
    } else {
        xSavedAlpha = GLI_vGetGlobalAlpha();
        GLI_vSetGlobalAlpha(SHW_C_xOpaqueAlpha);
        lAddedMask = SHW_C_lDrawMaskOpaqueShadow;
    }
    GLI_fn_vApplyChangesToObjectVerticesAndUvs(p_stObject);
    GLI_fn_vResetGliBigGlobalCurrentElementIndex();
    GLI_xSendObjectToViewportWithLights(p_stVpt, p_stObject, lDrawMask | lAddedMask);
    GLI_vSetGlobalAlpha(xSavedAlpha);
    HIE_fn_bPopMatrix();
}

/* ==== Lot affsys ===================================================================================== */

extern GLI_tdstMaterial *SHW_g_p_stSavedShadowMaterial;
extern GLD_tdstDeviceAttributes SHW_g_stDeviceAttributes;
extern GLI_tdstTexture *SHW_g_p_stShadowTexture;

ubiU8 HMU_fn_ucGetActualNormalMemoryBlockUsed(void);
ubiU8 HMU_fn_ucGetActualTempMemoryBlockUsed(void);
void HMU_fn_vSetMemoriesInFixMode(void);
void HMU_fn_vSetActualNormalMemoryBlock(ubiU8 ucBlock);
void HMU_fn_vSetActualTempMemoryBlock(ubiU8 ucBlock);
void GLI_xSetMaterialSpecularCoef(GLI_tdstMaterial *p_stMat, ubiS32 lExponent, GEO_tdstColor *p_stColor);
void GEO_vCreateGeometricObject(GEO_tdstGeometricObject **p_hObj, ubiS16 xNbPoints, ubiS16 xNbElements);
void GEO_vCreateElementIndexedTriangles(GEO_tdstGeometricObject *p_stObj, ubiS16 *p_xElem, ubiS16 xNbFaces,
                                        ubiS16 xNbElementUV, ubiS16 xNbUVSets);

#define SHW_C_xNbShadowPoints 100             /* points d'un objet d'ombre */
#define SHW_C_xNbShadowFaces 48               /* faces de l'élément d'ombre */
#define SHW_C_lShadowSpecularExponent 2
#define SHW_C_ulShadowMaterialType 0xFFFFFFFFu

/* 0x1695d0 : matériau d'ombre (créé une fois, noir, texture des ombres) et objets d'ombre (créés avec bCreate,
 * en mémoire fixe), tampons de sommets recalculés à chaque trame. Sans bCreate, seulement si le matériau existe
 * déjà (réinitialisation) */
void SHW_fn_vInitShadow(ubiS16 hDevice, ubiS32 bCreate)
{
    GEO_tdstColor stBlack;
    ubiU8 ucNormalBlock, ucTempBlock;
    ubiS16 i;

    if (bCreate == 0 && SHW_g_p_stShadowMaterial == NULL)
        return;
    ucNormalBlock = HMU_fn_ucGetActualNormalMemoryBlockUsed();
    ucTempBlock = HMU_fn_ucGetActualTempMemoryBlockUsed();
    HMU_fn_vSetMemoriesInFixMode();
    if (SHW_g_p_stShadowMaterial == NULL) {
        GLI_xCreateMaterial(&SHW_g_p_stShadowMaterial);
        SHW_g_p_stSavedShadowMaterial = SHW_g_p_stShadowMaterial;
    } else {
        SHW_g_p_stShadowMaterial = SHW_g_p_stSavedShadowMaterial;
    }
    stBlack.xR = 0.0f;
    stBlack.xG = 0.0f;
    stBlack.xB = 0.0f;
    stBlack.xA = 0.0f;
    GLI_xSetMaterialAmbientCoef(SHW_g_p_stShadowMaterial, &stBlack);
    GLI_xSetMaterialDiffuseCoef(SHW_g_p_stShadowMaterial, &stBlack);
    GLI_xSetMaterialSpecularCoef(SHW_g_p_stShadowMaterial, SHW_C_lShadowSpecularExponent, &stBlack);
    GLI_xSetMaterialType(SHW_g_p_stShadowMaterial, SHW_C_ulShadowMaterialType);
    GLD_bGetDeviceAttributes(hDevice, &SHW_g_stDeviceAttributes);
    GLI_xSetMaterialTexture(SHW_g_p_stShadowMaterial, SHW_g_p_stShadowTexture);
    for (i = 0; i < SHW_C_lMaxShadows; i++) {
        if (bCreate != 0 && SHW_g_a_p_stShadowObjects[i] == NULL) {
            GEO_vCreateGeometricObject(&SHW_g_a_p_stShadowObjects[i], SHW_C_xNbShadowPoints, 1);
            GEO_vCreateElementIndexedTriangles(SHW_g_a_p_stShadowObjects[i], &SHW_g_a_xShadowElements[i],
                                               SHW_C_xNbShadowFaces, SHW_C_xNbShadowPoints, 1);
        }
        GEO_vSetVisualMaterialOfIndexedTriangles(SHW_g_a_p_stShadowObjects[i], SHW_g_a_xShadowElements[i],
                                                 SHW_g_p_stShadowMaterial);
        GLI_vCreateVertexBufferForRealTimeComputedGeometricObject(SHW_g_a_p_stShadowObjects[i]);
    }
    HMU_fn_vSetActualNormalMemoryBlock(ucNormalBlock);
    HMU_fn_vSetActualTempMemoryBlock(ucTempBlock);
}
