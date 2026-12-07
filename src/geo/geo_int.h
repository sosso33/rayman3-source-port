/*
 * geo_int.h — module GEO : déclarations internes (vague 2). Séparé de geo.h parce que geo.h est inclus par
 * src/gli/gli.h, qui a sa propre définition de MAT_tdstTransformation (étiquette différente de mat.h).
 */
#ifndef R3_GEO_INT_H
#define R3_GEO_INT_H

#include "geo.h"
#include "../mat/mat.h"
#include "../hie/hie.h"

/* ---- Vues partielles d'autres modules ---- */

/* à déplacer dans src/gld (déclaration identique à celle de src/gli/gli.h) */
typedef struct GLD_tdstViewportAttributes_ GLD_tdstViewportAttributes;

/* Plan de découpage de la caméra : normale (repère caméra) et distance. À déplacer dans src/gli. */
typedef struct GEO_tdstCullingPlane {
    MTH3D_tdstVector stNormal;
    MTH_tdxReal xDistance;
} GEO_tdstCullingPlane;

/* Caméra GLI (GLI_tdstCamera, vue partielle) : à déplacer dans src/gli */
typedef struct GEO_tdstCullingCamera {
    ubiU32 ulCameraMode;                             /* +0x00 */
    MAT_tdstTransformation stMatrix;                 /* +0x04 */
    ubiU8 aPad58[0x60 - 0x58];
    MTH_tdxReal xNear;                               /* +0x60 */
    ubiU8 aPad64[0x8c - 0x64];
    GEO_tdstCullingPlane a_stPlanes[4];              /* +0x8c gauche/droite/haut/bas (ordre supposé) */
} GEO_tdstCullingCamera;
R3_CHECK_OFFSET(GEO_tdstCullingCamera, xNear, 0x60);
R3_CHECK_OFFSET(GEO_tdstCullingCamera, a_stPlanes, 0x8c);

/* Attributs spécifiques du viewport : la caméra en tête. À déplacer dans src/gld. */
typedef struct GEO_tdstSpecificViewport {
    GEO_tdstCullingCamera *p_stCam;                  /* +0x00 */
} GEO_tdstSpecificViewport;

/* GLD_tdstViewportAttributes (vue partielle) : à déplacer dans src/gld */
typedef struct GEO_tdstViewportView {
    ubiU8 aPad00[0x68];
    GEO_tdstSpecificViewport *p_vSpecificToXD;       /* +0x68 */
} GEO_tdstViewportView;
#define GEO_M_Camera(p_stVpt) (((GEO_tdstViewportView *)(p_stVpt))->p_vSpecificToXD->p_stCam)

/* Liste de familles (tdstFamilyList, vue partielle) : à déplacer dans src/gam */
typedef struct GEO_tdstObjectsTableElement {
    ubiU8 aPad00[4];
    void *hPhysicalObject;                           /* +0x04 PO_tdstPhysicalObject */
    ubiU8 aPad08[4];
    ubiU16 uwKind;                                   /* +0x0c 0 ou 4 : objet visuel (supposé) */
    ubiU8 aPad0e[6];
} GEO_tdstObjectsTableElement;
_Static_assert(sizeof(GEO_tdstObjectsTableElement) == 20, "GEO_tdstObjectsTableElement");

typedef struct GEO_tdstObjectsTable GEO_tdstObjectsTable;
struct GEO_tdstObjectsTable {
    GEO_tdstObjectsTable *hNext;                     /* +0x00 */
    GEO_tdstObjectsTableElement *d_stElements;       /* +0x04 */
    ubiU8 aPad08[4];
    ubiU16 uwNbElements;                             /* +0x0c */
};

typedef struct GEO_tdstFamilyList {
    ubiU8 aPad00[0x2c];
    GEO_tdstObjectsTable *hFirstObjectsTable;        /* +0x2c */
} GEO_tdstFamilyList;

/* Face d'un élément « face maps » (12 octets) : le descripteur en +0x08 */
typedef struct GEO_tdstFaceMapFace {
    ubiU8 aPad00[8];
    GEO_tdstFaceMapDescriptor *hDescriptor;          /* +0x08 */
} GEO_tdstFaceMapFace;

/* ---- Fonctions d'autres modules pas encore recompilées (ou d'en-tête incompatible) ---- */
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);
void Erm_fn_ClearLastError(ubiU32 ulChannel);
void Erm_fn_v_UpdateLastError(ubiU16 uwModuleId, ubiU8 ucChannel, ubiU32 ulErrorNumber, ubiU16 uwSeverity,
                              ubiS32 lDebugLevel, ubiU8 ucTypeOfError, ubiU8 ucMode, char *szMessage);
ubiU8 Erm_fn_ucInitErrMsg(void);
void GLI_vSignalCurrentMemoryChannel(ubiU8 ucChannel);
ubiS32 GLI_fn_bIsObjectInTransitionBloc(GEO_tdstGeometricObject *p_stObj);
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
void GEO_xComputeIndexUsedByElements(GEO_tdstGeometricObject *p_stObj);
void GEO_vComputeObjectParallelBox(GEO_tdstGeometricObject *p_stObj, ubiS16 xIndex);
void GEO_fn_vAddObjectToSphere(GEO_tdstGeometricObject *p_stObj, MTH3D_tdstVector *p_stCenter,
                               MTH_tdxReal *p_xRadius);

/* ---- GEO (vague 2) ---- */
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
void GEO_vGetGeometricObjectsFromFamily(GEO_tdstFamilyList *p_stFamily, char *szUnused,
                                        GEO_tdstGeometricObject **a_hObjects, ubiS32 *a_bInTransition,
                                        ubiS32 *p_lNbObjects, ubiS32 lUnused);
void GEO_fn_vInitBoundingVolumeMaterial(void);
GLI_tdhMaterial GEO_hGetVisualMaterialOfGeometricObjectElement(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem,
                                                               ubiS16 xIndex);
MAT_tdstTransformation *GEO_fn_hCreateMatrix(void);

#endif
