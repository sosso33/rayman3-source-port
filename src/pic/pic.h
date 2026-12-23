/*
 * pic.h — module PIC (« picking » : intersection d'un segment avec les objets, pour la sélection).
 * EN: pic.h — PIC module ("picking": intersection of a segment with objects, for selection).
 */
#ifndef R3_PIC_H
#define R3_PIC_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../mat/mat.h"

#define PIC_C_lMaxPickedData 3

/* Point d'intersection trouvé (24 octets ; GLI_tdstDataOfElement, rempli par INT)
 * EN: Intersection point found (24 bytes; GLI_tdstDataOfElement, filled in by INT) */
typedef struct PIC_tdstDataOfElement {
    MTH3D_tdstVector stHit;                  /* +0x00 point touché | EN: +0x00 point touched */
    MTH_tdxReal xDistance;                   /* +0x0c distance à l'origine du segment (repère monde)
                                              * EN: +0x0c distance to the segment origin (world space) */
    ubiU8 aUnknown10[0x18 - 0x10];           /* +0x10 élément et face (supposé)
                                              * EN: +0x10 element and face (assumed) */
} PIC_tdstDataOfElement;
_Static_assert(sizeof(PIC_tdstDataOfElement) == 24, "PIC_tdstDataOfElement");

/* Objet touché | EN: Object touched */
typedef struct PIC_tdstPickedObject {
    void *p_vObject;                         /* +0x00 (remis à NULL, supposé) | EN: +0x00 (reset to NULL, assumed) */
    ubiS16 xNbData;                          /* +0x04 */
    ubiU8 aPad06[2];
    PIC_tdstDataOfElement a_stData[PIC_C_lMaxPickedData]; /* +0x08 */
} PIC_tdstPickedObject;
R3_CHECK_OFFSET(PIC_tdstPickedObject, a_stData, 0x08);

struct COL_tdstCollideObject;

ACP_tdxBool PIC_bIntersectSegmentWithCollideObject(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                                   struct COL_tdstCollideObject *p_stObj,
                                                   PIC_tdstPickedObject *p_stPicked);

/* Fonctions d'autres modules | EN: Functions from other modules */
ubiU8 INT_fn_bIntersectSegmentWithFaceOfCollideObject(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stEnd,
                                                      MTH3D_tdstVector *p_stVector,
                                                      struct COL_tdstCollideObject *p_stObj, ubiS16 xMaxNb,
                                                      ubiS16 *p_xNb, PIC_tdstDataOfElement *p_stData);
void MAT_fn_vApplyOnVertex(MTH3D_tdstVector *p_stDst, MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stSrc);

#endif
