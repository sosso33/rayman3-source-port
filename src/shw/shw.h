/*
 * shw.h — module SHW (ombres des personnages : objets géométriques d'ombre dessinés sous les personnages).
 * EN: shw.h — SHW module (character shadows: geometric shadow objects drawn under the characters).
 */
#ifndef R3_SHW_H
#define R3_SHW_H

#include "../platform/r3_base.h"
#include "../gli/gli.h"
#include "../hie/hie.h"
#include "../gam/gam_object.h"

#define SHW_C_lMaxShadows 10                  /* ombres (personnages) par trame | EN: shadows (characters) per frame */
#define SHW_C_ulCustomBitShadow 0x00000100u   /* bit « a une ombre » des bits personnalisés (supposé)
                                               * EN: "has a shadow" bit of the custom bits (assumed) */
#define SHW_C_ulCustomBitZFarFade 0x00200000u /* transparence selon le plan lointain (supposé)
                                               * EN: transparency depending on the far plane (assumed) */
#define SHW_C_lDrawModeTransparent 0x00000008 /* bit de lDrawModeMask : super-objet transparent (supposé)
                                               * EN: bit of lDrawModeMask: transparent superobject (assumed) */
#define SHW_C_lDrawMaskCleared 0x00040008     /* bits retirés du masque de dessin de l'ombre
                                               * EN: bits removed from the shadow's draw mask */
#define SHW_C_lDrawMaskOpaqueShadow ((ubiS32)0xF7FC0000) /* bits ajoutés au masque en mode transparent
                                                          * EN: bits added to the mask in transparent mode */
#define SHW_C_xOpaqueAlpha 255.0f             /* alpha global de l'ombre d'un super-objet transparent
                                               * EN: global alpha of the shadow of a transparent superobject */
#define SHW_C_xDynamicShadowQuality 3         /* xShadowQuality : ombre dynamique (supposé)
                                               * EN: xShadowQuality: dynamic shadow (assumed) */

void SHW_fn_vInitShadowCounter(void);
ACP_tdxBool SHW_bDidCharacterHaveAShadowLastFrame(HIE_tdstSuperObject *p_stSO);
void SHW_fn_vDesInitShadow(ubiS16 hDevice);
void SHW_fn_vDrawShadow(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *p_stSO,
                        HIE_tdstSuperObject *p_stFather, ubiS32 lDrawMask);
void SHW_fn_vSentToViewPort(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *p_stSO,
                            HIE_tdstSuperObject *p_stFather, ubiS32 lDrawMask, GEO_tdstGeometricObject *p_stObject);

/* Fonctions d'autres modules (ou de SHW) pas encore recompilées, ou dont l'en-tête ne s'inclut pas ici
 * EN: Functions of other modules (or of SHW) not yet rewritten, or whose header cannot be included here */
ubiU32 fn_ulStandardGameGetCustomBitsSO(HIE_tdstSuperObject *hSO);
ubiU8 fn_bIsTransitionInProgress(void);
void shw_fn_vInternalDrawShadow(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *p_stSO,
                                HIE_tdstSuperObject *p_stFather, ubiS32 lDrawMask);
void GLI_vFreeVertexBufferForRealTimeComputedGeometricObject(GEO_tdstGeometricObject *p_stObject);
void GEO_vSetVisualMaterialOfIndexedTriangles(GEO_tdstGeometricObject *p_stObject, ubiS16 xElement,
                                              GLI_tdstMaterial *p_stMaterial);
MTH_tdxReal GEO_xGetZFarTransparencyLevel(void);
void GEO_vSetPointOfObject(GEO_tdstGeometricObject *p_stObj, MTH3D_tdstVector *p_stPoint, ubiS16 xIndex);
void GEO_vSetUVOfIndexedTriangles(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xIndex,
                                  ACP_tdst2DUVValues *p_stUV);
void GEO_vSetFaceOfIndexedTriangles(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xFace, ubiS16 xA,
                                    ubiS16 xB, ubiS16 xC);
void GEO_vSetIndexedUVOfFaceOfIndexedTriangles(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xFace,
                                               ubiS16 xA, ubiS16 xB, ubiS16 xC);
typedef struct GMT_tdstCollideMaterial GMT_tdstCollideMaterial;
ACP_tdxBool HIE_bIntersectSegmentWithFirstSuperObject(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                                      HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stPoint,
                                                      MTH3D_tdstVector *p_stNormal, HIE_tdstSuperObject **p_hSO,
                                                      GMT_tdstCollideMaterial **p_hMaterial);
ubiU8 INT_fn_bDetectIntersectSegmentWithBox(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                            MTH3D_tdstVector *p_stMin, MTH3D_tdstVector *p_stMax, MTH_tdxReal *p_xDist);

#endif
