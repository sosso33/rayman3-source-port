/*
 * geo_int.h — module GEO : déclarations internes (vague 2). Séparé de geo.h parce que geo.h est inclus par
 * src/gli/gli.h, qui a sa propre définition de MAT_tdstTransformation (étiquette différente de mat.h).
 * EN: geo_int.h — GEO module: internal declarations (wave 2). Separated from geo.h because geo.h is included by
 * src/gli/gli.h, which has its own definition of MAT_tdstTransformation (tag different from mat.h).
 */
#ifndef R3_GEO_INT_H
#define R3_GEO_INT_H

#include "geo.h"
#include "../mat/mat.h"
#include "../hie/hie.h"
#include "../gam/gam_object.h"

/* ---- Vues partielles d'autres modules ---- | EN: ---- Partial views of other modules ---- */

/* à déplacer dans src/gld (déclaration identique à celle de src/gli/gli.h)
 * EN: to be moved to src/gld (declaration identical to that of src/gli/gli.h) */
typedef struct GLD_tdstViewportAttributes_ GLD_tdstViewportAttributes;

/* Plan de découpage de la caméra : normale (repère caméra) et distance. À déplacer dans src/gli.
 * EN: Camera clipping plane: normal (camera frame) and distance. To be moved to src/gli. */
typedef struct GEO_tdstCullingPlane {
    MTH3D_tdstVector stNormal;
    MTH_tdxReal xDistance;
} GEO_tdstCullingPlane;

/* Caméra GLI (GLI_tdstCamera, vue partielle) : à déplacer dans src/gli
 * EN: GLI camera (GLI_tdstCamera, partial view): to be moved to src/gli */
typedef struct GEO_tdstCullingCamera {
    ubiU32 ulCameraMode;                             /* +0x00 */
    MAT_tdstTransformation stMatrix;                 /* +0x04 */
    ubiU8 aPad58[0x60 - 0x58];
    MTH_tdxReal xNear;                               /* +0x60 */
    ubiU8 aPad64[0x8c - 0x64];
    GEO_tdstCullingPlane a_stPlanes[4];              /* +0x8c gauche/droite/haut/bas (ordre supposé)
                                                      * EN: +0x8c left/right/top/bottom (assumed order) */
} GEO_tdstCullingCamera;
R3_CHECK_OFFSET(GEO_tdstCullingCamera, xNear, 0x60);
R3_CHECK_OFFSET(GEO_tdstCullingCamera, a_stPlanes, 0x8c);

/* Attributs spécifiques du viewport : la caméra en tête. À déplacer dans src/gld.
 * EN: Specific attributes of the viewport: the camera at the head. To be moved to src/gld. */
typedef struct GEO_tdstSpecificViewport {
    GEO_tdstCullingCamera *p_stCam;                  /* +0x00 */
} GEO_tdstSpecificViewport;

/* GLD_tdstViewportAttributes (vue partielle) : à déplacer dans src/gld
 * EN: GLD_tdstViewportAttributes (partial view): to be moved to src/gld */
#ifdef R3_NATIVE /* vue partielle de GLD_tdstViewportAttributes : décalage natif du champ
                  * EN: partial view of GLD_tdstViewportAttributes: native offset of the field */
#include "../gld/gld.h"
#define GEO_C_lViewportSpecificOffset __builtin_offsetof(GLD_tdstViewportAttributes_, p_vSpecificToXD)
#else
#define GEO_C_lViewportSpecificOffset 0x68
#endif
typedef struct GEO_tdstViewportView {
    ubiU8 aPad00[GEO_C_lViewportSpecificOffset];
    GEO_tdstSpecificViewport *p_vSpecificToXD;       /* +0x68 */
} GEO_tdstViewportView;
#define GEO_M_Camera(p_stVpt) (((GEO_tdstViewportView *)(p_stVpt))->p_vSpecificToXD->p_stCam)


/* Face d'un élément « face maps » (12 octets) : trois index de points, le descripteur en +0x08
 * EN: Face of a "face maps" element (12 bytes): three point indices, the descriptor at +0x08 */
typedef struct GEO_tdstFaceMapFace {
    GEO_tdstTripledIndex stFaceIndex;                /* +0x00 */
    ubiU8 aPad06[2];
    GEO_tdstFaceMapDescriptor *hDescriptor;          /* +0x08 */
} GEO_tdstFaceMapFace;

/* Sprite indexé d'un élément « sprites » (44 octets ; GLI_tdstIndexedSpriteView en est une autre vue)
 * EN: Indexed sprite of a "sprites" element (44 bytes; GLI_tdstIndexedSpriteView is another view of it) */
typedef struct GEO_tdstIndexedSprite {
    struct GLI_tdstSpriteDescView *p_stSprite;       /* +0x00 description (GLI_tdstIndexedSpriteView.p_stSprite,
                                                        GEO_tdstIndexedSpriteForBV.p_stShape de geo.c)
                                                        EN: +0x00 description (GLI_tdstIndexedSpriteView.p_stSprite,
                                                        GEO_tdstIndexedSpriteForBV.p_stShape of geo.c) */
    MTH_tdxReal xSizeX;                              /* +0x04 (GEO_tdstIndexedSpriteForBV) */
    MTH_tdxReal xSizeY;                              /* +0x08 */
    ubiU8 aUnknown0c[0x28 - 0x0c];
    ubiS16 xCenterPoint;                             /* +0x28 point où le sprite est placé
                                                      * EN: +0x28 point where the sprite is placed */
    ubiU8 aPad2a[2];
} GEO_tdstIndexedSprite;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(GEO_tdstIndexedSprite) == 0x2c, "GEO_tdstIndexedSprite");
#endif

/* ---- Fonctions d'autres modules pas encore recompilées (ou d'en-tête incompatible) ----
 * EN: ---- Functions of other modules not yet rewritten (or with incompatible header) ---- */
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);
void Erm_fn_ClearLastError(ubiU32 ulChannel);
void Erm_fn_v_UpdateLastError(ubiU16 uwModuleId, ubiU8 ucChannel, ubiU32 ulErrorNumber, ubiU16 uwSeverity,
                              ubiS32 lDebugLevel, ubiU8 ucTypeOfError, ubiU8 ucMode, char *szMessage);
ubiU8 Erm_fn_ucInitErrMsg(void);
void GLI_vSignalCurrentMemoryChannel(ubiU8 ucChannel);
ACP_tdxBool GLI_fn_bIsObjectInTransitionBloc(GEO_tdstGeometricObject *p_stObj);
void GLI_xCreateMaterial(GLI_tdhMaterial *p_hMaterial);
ubiS16 GLI_xGetMaterialTextureScrollingCoef(GLI_tdhMaterial hMat, ubiS32 lStage, ubiS32 *p_lMode,
                                            MTH_tdxReal *p_xU, MTH_tdxReal *p_xV);
ubiU32 GLI_Material_fn_ulGetMaterialScrollingSpeed(GLI_tdhMaterial hMat, ubiU32 ulStage, MTH_tdxReal *p_xU,
                                                    MTH_tdxReal *p_xV);
GEO_tdstGeometricObject *GLI_hGetVisualSetGeometricForADistance(void *hVisualSet, MTH_tdxReal xDistance);
void *PO_fn_hGetVisualSet(void *hPhysicalObject);
void *IPO_fn_hGetPhysicalObject(void *hIPO);
void *IPO_fn_hGetRadiosity(void *hIPO);
void *HIE_hRetrieveCurrentMatrix(void);
void MAT_fn_vInvertRotation(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc);
void MAT_fn_vCompose(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stA, MAT_tdstTransformation *p_stB);
MTH_tdxReal MAT_fn_xGetMaxScale(MAT_tdstTransformation *p_stT);
void GEO_xComputeObjectNormals(GEO_tdstGeometricObject *p_stObj);
ubiS32 GEO_xComputeIndexUsedByElements(GEO_tdstGeometricObject *p_stObj);
void GEO_vComputeObjectParallelBox(GEO_tdstGeometricObject *p_stObj, ubiS16 xIndex);
void GEO_fn_vAddObjectToSphere(GEO_tdstGeometricObject *p_stObj, MTH3D_tdstVector *p_stCenter,
                               MTH_tdxReal *p_xRadius);

/* ---- GEO (vague 2) ---- | EN: ---- GEO (wave 2) ---- */
void GEO_xGetFaceMapDescriptorVisualMaterial(GEO_tdstFaceMapDescriptor *p_stFMD, GLI_tdhMaterial *p_hMaterial);
ubiS32 GEO_lCullingBox(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stMin, MTH3D_tdstVector *p_stMax,
                       ubiS32 lMask);
ubiS32 GEO_lMainCullingSphere(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stCenter,
                              MTH_tdxReal xRadius, MAT_tdstTransformation *p_stMatrix,
                              MAT_tdstTransformation *p_stUnused, ubiS32 lMask);
ubiS32 GEO_lCullingSphereNoMMM(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stCenter,
                               MTH_tdxReal xRadius, MAT_tdstTransformation *p_stMatrix, ubiS32 lMask);
ubiS32 GEO_lCullingSphere(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius,
                          MAT_tdstTransformation *p_stMatrix, ubiS32 lMask);
void GEO_fn_vComputeCameraParametersForCulling(GLD_tdstViewportAttributes *p_stVpt, MTH_tdxReal xZFar);
void GEO_vCreateElementCones(GEO_tdstGeometricObject *p_stObj, ubiS16 *p_xElem, ubiS16 xNbCones);
void GEO_vCreateElementSpheres(GEO_tdstGeometricObject *p_stObj, ubiS16 *p_xElem, ubiS16 xNbSpheres);
GEO_tdstElementIndexedTriangles *GEO_p_stAllocElementIndexedTriangles(ubiS16 xNbFaces, ubiS16 xNbElementUV,
                                                                      ubiS16 xNbUVSets);
void GEO_vCreateElementIndexedTriangles(GEO_tdstGeometricObject *p_stObj, ubiS16 *p_xElem, ubiS16 xNbFaces,
                                        ubiS16 xNbElementUV, ubiS16 xNbUVSets);
void GEO_xInitGEOError(void);
void GEO_vCreateObjectListOfParallelBox(GEO_tdstGeometricObject *p_stObj, ubiS16 xNbBoxes);
ubiS32 GEO_vGetFaceSurfaceSpeed(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xFace,
                                MTH3D_tdstVector *p_stSpeed, ubiS32 lStage);
void GEO_vEndModifyObject(GEO_tdstGeometricObject *p_stObj);
void GEO_vCreateGeometricObject(GEO_tdstGeometricObject **p_hObj, ubiS16 xNbPoints, ubiS16 xNbElements);
void GEO_vAddObjectToArray(GEO_tdstGeometricObject *p_stObj, char *szUnused, GEO_tdstGeometricObject **a_hObjects,
                           ubiS32 *a_bInTransition, ubiS32 *p_lNbObjects, ubiS32 lUnused);
void GEO_vGetGeometricObjectsFromSector(HIE_tdstSuperObject *hSector, GEO_tdstGeometricObject **a_hObjects,
                                        void **a_hRLI, ubiS32 *a_bInTransition, ubiS32 *p_lNbObjects,
                                        ubiS32 lUnused);
void GEO_vGetGeometricObjectsFromFamily(tdstFamilyList *p_stFamily, char *szUnused,
                                        GEO_tdstGeometricObject **a_hObjects, ubiS32 *a_bInTransition,
                                        ubiS32 *p_lNbObjects, ubiS32 lUnused);
void GEO_fn_vInitBoundingVolumeMaterial(void);
GLI_tdhMaterial GEO_hGetVisualMaterialOfGeometricObjectElement(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem,
                                                               ubiS16 xIndex);
MAT_tdstTransformation *GEO_fn_hCreateMatrix(void);

#endif
