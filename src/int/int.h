/*
 * int.h — module INT (tests d'intersection et d'inclusion entre primitives : points, segments, sphères, boîtes
 * alignées sur les axes, triangles). Pas de structure propre : vecteurs MTH3D.
 * EN: int.h — INT module (intersection and inclusion tests between primitives: points, segments, spheres,
 * axis-aligned boxes, triangles). No structure of its own: MTH3D vectors.
 */
#ifndef R3_INT_H
#define R3_INT_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"

/* Aides communes aux fichiers du module | EN: Helpers common to the module's files */
#define INT_C_ulSignBit 0x80000000u
/* Seuil de choix du plan de projection dans INT_fn_bGetPointInTriangle : 1/sqrt(3), la plus grande composante
 * d'une normale unitaire l'atteint toujours.
 * EN: Threshold for choosing the projection plane in INT_fn_bGetPointInTriangle: 1/sqrt(3), the largest
 * component
 * of a unit normal always reaches it. */
#define INT_C_xInvSqrt3 0.57735025882720947265625f

/* Opposé par le bit de signe : l'original le calcule en mémoire (stfs, lwz, addis, stw, lfs).
 * EN: Negation by the sign bit: the original computes it in memory (stfs, lwz, addis, stw, lfs). */
static inline MTH_tdxReal INT_fn_xNegateBySignBit(MTH_tdxReal x)
{
    return R3_BitsFloat(R3_FloatBits(x) ^ INT_C_ulSignBit);
}

/* Valeur absolue par le bit de signe (même raison) | EN: Absolute value by the sign bit (same reason) */
static inline MTH_tdxReal INT_fn_xAbsBySignBit(MTH_tdxReal x)
{
    return R3_BitsFloat(R3_FloatBits(x) & ~INT_C_ulSignBit);
}

/* fsel du PowerPC : xTest >= 0 (NaN exclu) ? xIfPositive : xOtherwise
 * EN: PowerPC fsel: xTest >= 0 (NaN excluded) ? xIfPositive : xOtherwise */
static inline MTH_tdxReal INT_fn_xSelect(MTH_tdxReal xTest, MTH_tdxReal xIfPositive, MTH_tdxReal xOtherwise)
{
    return xTest >= 0.0f ? xIfPositive : xOtherwise;
}

/* ---- Types (structures d'autres modules : étiquettes seulement, pour ne pas inclure leurs en-têtes ; col.h
 * inclut int.h) ----
 * EN: ---- Types (structures of other modules: tags only, so as not to include their headers; col.h
 * includes int.h) ---- */
struct COL_tdstCollideObject;
struct GEO_tdstGeometricObject;
struct GEO_tdstIndexedSphere;
struct MAT_tdstTransformation;
struct GMT_tdstGameMaterial;
typedef struct GLI_tdstDataOfElement GLI_tdstDataOfElement;   /* opaque ici (module GLI)
                                                               * EN: opaque here (GLI module) */

/* Arête d'une boîte : index de ses deux sommets parmi les huit de COL_fn_vMinMaxBox2VerticesBox
 * EN: Edge of a box: indices of its two vertices among the eight of COL_fn_vMinMaxBox2VerticesBox */
typedef struct INT_tdstBoxEdge {
    ubiS16 xFrom;                                    /* +0x00 */
    ubiS16 xTo;                                      /* +0x02 */
} INT_tdstBoxEdge;

/* Éléments « sphères » et « boîtes alignées » d'un objet géométrique, d'après les accès du code (geo.h ne donne
 * pas le nombre en +0x04) — à déplacer dans src/geo
 * EN: "Spheres" and "aligned boxes" elements of a geometric object, from the code's accesses (geo.h does not
 * give
 * the count at +0x04) — to be moved to src/geo */
#define INT_C_xGeoElementSpheres 7
#define INT_C_xGeoElementAlignedBoxes 8

typedef struct INT_tdstGeoElementSpheres {
    struct GEO_tdstIndexedSphere *d_stListOfSpheres; /* +0x00 */
    ubiS16 xNbSpheres;                               /* +0x04 */
} INT_tdstGeoElementSpheres;

typedef struct INT_tdstGeoIndexedAlignedBox {
    ubiS16 xMinPoint;                                /* +0x00 */
    ubiS16 xMaxPoint;                                /* +0x02 */
    void *hMaterial;                                 /* +0x04 */
} INT_tdstGeoIndexedAlignedBox;

typedef struct INT_tdstGeoElementAlignedBoxes {
    INT_tdstGeoIndexedAlignedBox *d_stListOfAlignedBoxes; /* +0x00 */
    ubiS16 xNbAlignedBoxes;                          /* +0x04 */
} INT_tdstGeoElementAlignedBoxes;
R3_CHECK_OFFSET(INT_tdstGeoElementAlignedBoxes, xNbAlignedBoxes, 0x04);

/* Position d'un point par rapport à une boîte (INT_fn_ulGetPositionPointWithBox)
 * EN: Position of a point relative to a box (INT_fn_ulGetPositionPointWithBox) */
#define INT_C_ulXBelowMin 0x01
#define INT_C_ulXAboveMax 0x02
#define INT_C_ulYBelowMin 0x04
#define INT_C_ulYAboveMax 0x08
#define INT_C_ulZBelowMin 0x10
#define INT_C_ulZAboveMax 0x20

ubiU8 INT_fn_bDetectIntersectSegmentWithSphere(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                              MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius);
ubiU8 INT_fn_bFastRejectIntersectSegmentWithSphere(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                                  MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius);
ubiU8 INT_fn_bFastRejectIntersectSegmentWithTriangle(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                                    MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB,
                                                    MTH3D_tdstVector *p_stC);
ubiU8 INT_fn_bFastRejectIntersectSemiaxeWithSphere(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                                  MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius);
ubiU8 INT_fn_bGetInclusionPointInBox(MTH3D_tdstVector *p_stPoint, MTH3D_tdstVector *p_stMin,
                                     MTH3D_tdstVector *p_stMax);
ubiU8 INT_fn_bGetInclusionPointInSphere(MTH3D_tdstVector *p_stPoint, MTH3D_tdstVector *p_stCenter,
                                        MTH_tdxReal xRadius);
ubiU8 INT_fn_bGetPointInTriangle(MTH3D_tdstVector *p_stPoint, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB,
                                 MTH3D_tdstVector *p_stC, MTH3D_tdstVector *p_stNormal);
ubiU8 INT_fn_bIntersectBoxWithBox(MTH3D_tdstVector *p_stMin1, MTH3D_tdstVector *p_stMax1,
                                  MTH3D_tdstVector *p_stMin2, MTH3D_tdstVector *p_stMax2);
ubiU8 INT_fn_bIntersectSphereWithBox(MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius, MTH3D_tdstVector *p_stMin,
                                     MTH3D_tdstVector *p_stMax);
ubiU8 INT_fn_bIntersectSphereWithSphere(MTH3D_tdstVector *p_stCenter1, MTH_tdxReal xRadius1,
                                        MTH3D_tdstVector *p_stCenter2, MTH_tdxReal xRadius2);
ubiU32 INT_fn_ulGetPositionPointWithBox(MTH3D_tdstVector *p_stPoint, MTH3D_tdstVector *p_stMin,
                                        MTH3D_tdstVector *p_stMax);

/* ---- Intersections avec paramètre et point d'impact ----
 * EN: ---- Intersections with parameter and hit point ---- */
ubiU8 INT_fn_bDetectIntersectSegmentWithTriangle(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                                MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB,
                                                MTH3D_tdstVector *p_stC, MTH3D_tdstVector *p_stNormal,
                                                MTH_tdxReal xD);
ubiU8 INT_fn_bIntersectSegmentWithTriangle2(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                           MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB,
                                           MTH3D_tdstVector *p_stC, MTH3D_tdstVector *p_stNormal, MTH_tdxReal xD,
                                           MTH_tdxReal xDot, MTH_tdxReal *p_xT, MTH3D_tdstVector *p_stHit);
ubiU8 INT_fn_bIntersectSegmentWithTriangle(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                          MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB,
                                          MTH3D_tdstVector *p_stC, MTH3D_tdstVector *p_stNormal, MTH_tdxReal xD,
                                          MTH_tdxReal *p_xT, MTH3D_tdstVector *p_stHit);
ubiU8 INT_fn_bDetectIntersectSegmentWithBox(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                           MTH3D_tdstVector *p_stMin, MTH3D_tdstVector *p_stMax,
                                           MTH_tdxReal *p_xT);
ubiU8 INT_fn_bIntersectSegmentWithBox(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stEnd,
                                      MTH3D_tdstVector *p_stVector, MTH3D_tdstVector *p_stMin,
                                      MTH3D_tdstVector *p_stMax, MTH_tdxReal *p_xT, MTH3D_tdstVector *p_stHit,
                                      MTH3D_tdstVector *p_stNormal);
ubiU8 INT_fn_bIntersectSegmentWithSphere(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                        MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius, MTH_tdxReal *p_xT,
                                        MTH3D_tdstVector *p_stHit, MTH3D_tdstVector *p_stNormal);
ubiU8 INT_fn_bIntersectSemiAxeWithSphere(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                        MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius, ubiU8 *p_bFromInside,
                                        MTH_tdxReal *p_xT, MTH3D_tdstVector *p_stHit, MTH3D_tdstVector *p_stNormal);
ubiU8 INT_fn_bIntersectSegmentWithCylinder(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                          MTH3D_tdstVector *p_stBase, MTH3D_tdstVector *p_stAxis,
                                          MTH_tdxReal xRadius, MTH_tdxReal *p_xT, MTH3D_tdstVector *p_stHit,
                                          MTH3D_tdstVector *p_stPointOnAxis);

/* ---- Intersections avec les objets de collision et géométriques ----
 * EN: ---- Intersections with collision and geometric objects ---- */
ubiU8 INT_fn_bGetInclusionPointInCollideObject(MTH3D_tdstVector *p_stPoint, struct COL_tdstCollideObject *p_stObj);
ubiU8 INT_fn_bDetectIntersectSegmentWithFaceOfCollideObject(MTH3D_tdstVector *p_stStart,
                                                            MTH3D_tdstVector *p_stVector,
                                                            struct COL_tdstCollideObject *p_stObj);
ubiU8 INT_fn_bIntersectSegmentWithFaceOfCollideObject(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stEnd,
                                                      MTH3D_tdstVector *p_stVector,
                                                      struct COL_tdstCollideObject *p_stObj, ubiS16 xMaxNb,
                                                      ubiS16 *p_xNb, GLI_tdstDataOfElement *p_stData);
ubiU8 INT_fn_bIntersectSegmentWithFaceOfGeometricObject(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stEnd,
                                                        MTH3D_tdstVector *p_stVector,
                                                        struct GEO_tdstGeometricObject *p_stObj, ubiS16 xMaxNb,
                                                        ubiS16 *p_xNb, GLI_tdstDataOfElement *p_stData);
ubiU8 INT_fn_bDetectIntersectGeomObjWithGeomObj(struct COL_tdstCollideObject *p_stObj1,
                                               struct MAT_tdstTransformation *p_stMatrix1,
                                               struct COL_tdstCollideObject *p_stObj2,
                                               struct MAT_tdstTransformation *p_stMatrix2,
                                               struct GMT_tdstGameMaterial **p_hMaterial1,
                                               struct GMT_tdstGameMaterial **p_hMaterial2);

/* ---- fonctions d'autres modules (ou de INT) pas encore recompilées (INT_fn_xTrinomeResolution et
 * INT_fn_vViewAndAddFaceElementInList : recompilées, vague 4) ----
 * EN: ---- functions of other modules (or of INT) not yet rewritten (INT_fn_xTrinomeResolution and
 * INT_fn_vViewAndAddFaceElementInList: rewritten, wave 4) ---- */
/* Racines réelles de a t² + b t + c (nombre de racines) | EN: Real roots of a t² + b t + c (number of roots) */
ubiS16 INT_fn_xTrinomeResolution(MTH_tdxReal xA, MTH_tdxReal xB, MTH_tdxReal xC, MTH_tdxReal *p_xT1,
                                 MTH_tdxReal *p_xT2);
/* Franchissement d'un plan de face de boîte au paramètre xT (cAxis : 'X', 'Y', 'Z') : 0, 1 ou 2 (indécis)
 * EN: Crossing of a box face plane at parameter xT (cAxis: 'X', 'Y', 'Z'): 0, 1 or 2 (undecided) */
ubiU8 ucPlaneCrossingdetect(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector, MTH3D_tdstVector *p_stMin,
                            MTH3D_tdstVector *p_stMax, MTH_tdxReal xT, char cAxis);

/* Ajoute un impact (élément, face) à la liste des faces touchées (au plus xMaxNb ; rôle de ucUnknown inconnu)
 * EN: Adds a hit (element, face) to the list of touched faces (at most xMaxNb; role of ucUnknown unknown) */
void INT_fn_vViewAndAddFaceElementInList(ubiS16 xMaxNb, ubiS16 *p_xNb, GLI_tdstDataOfElement *p_stData,
                                         MTH3D_tdstVector *p_stStart, ubiU8 ucUnknown, MTH3D_tdstVector *p_stHit,
                                         ubiS16 xElement, ubiS16 xFace);
MTH_tdxReal MAT_fn_xGetMaxScale(struct MAT_tdstTransformation *p_stT);
void MAT_fn_vInvert(struct MAT_tdstTransformation *p_stDst, struct MAT_tdstTransformation *p_stSrc);

/* Fonctions recompilées (vague 4) | EN: Rewritten functions (wave 4) */
MTH_tdxReal INT_fn_xDistancePointToLine(MTH3D_tdstVector *p_stPoint, MTH3D_tdstVector *p_stOrigin,
                                        MTH3D_tdstVector *p_stDir, MTH_tdxReal *p_xT, MTH3D_tdstVector *p_stProj);

#endif
