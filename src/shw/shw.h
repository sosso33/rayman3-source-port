/*
 * shw.h — module SHW (ombres des personnages : objets géométriques d'ombre dessinés sous les personnages).
 */
#ifndef R3_SHW_H
#define R3_SHW_H

#include "../platform/r3_base.h"
#include "../gli/gli.h"
#include "../hie/hie.h"
#include "../gam/gam_object.h"

#define SHW_C_lMaxShadows 10                  /* ombres (personnages) par trame */
#define SHW_C_ulCustomBitShadow 0x00000100u   /* bit « a une ombre » des bits personnalisés (supposé) */
#define SHW_C_ulCustomBitZFarFade 0x00200000u /* transparence selon le plan lointain (supposé) */
#define SHW_C_lDrawModeTransparent 0x00000008 /* bit de lDrawModeMask : super-objet transparent (supposé) */
#define SHW_C_lDrawMaskCleared 0x00040008     /* bits retirés du masque de dessin de l'ombre */
#define SHW_C_lDrawMaskOpaqueShadow ((ubiS32)0xF7FC0000) /* bits ajoutés au masque en mode transparent */
#define SHW_C_xOpaqueAlpha 255.0f             /* alpha global de l'ombre d'un super-objet transparent */
#define SHW_C_xDynamicShadowQuality 3         /* xShadowQuality : ombre dynamique (supposé) */

void SHW_fn_vInitShadowCounter(void);
ACP_tdxBool SHW_bDidCharacterHaveAShadowLastFrame(HIE_tdstSuperObject *p_stSO);
void SHW_fn_vDesInitShadow(ubiS16 hDevice);
void SHW_fn_vDrawShadow(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *p_stSO,
                        HIE_tdstSuperObject *p_stFather, ubiS32 lDrawMask);
void SHW_fn_vSentToViewPort(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *p_stSO,
                            HIE_tdstSuperObject *p_stFather, ubiS32 lDrawMask, GEO_tdstGeometricObject *p_stObject);

/* Fonctions d'autres modules (ou de SHW) pas encore recompilées, ou dont l'en-tête ne s'inclut pas ici */
ubiU32 fn_ulStandardGameGetCustomBitsSO(HIE_tdstSuperObject *hSO);
ubiU8 fn_bIsTransitionInProgress(void);
void shw_fn_vInternalDrawShadow(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *p_stSO,
                                HIE_tdstSuperObject *p_stFather, ubiS32 lDrawMask);
void GLI_vFreeVertexBufferForRealTimeComputedGeometricObject(GEO_tdstGeometricObject *p_stObject);
void GEO_vSetVisualMaterialOfIndexedTriangles(GEO_tdstGeometricObject *p_stObject, ubiS16 xElement,
                                              GLI_tdstMaterial *p_stMaterial);
MTH_tdxReal GEO_xGetZFarTransparencyLevel(void);

#endif
