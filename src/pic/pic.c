/*
 * pic.c — module PIC : intersection d'un segment avec un objet de collision (sélection).
 * EN: pic.c — PIC module: intersection of a segment with a collision object (selection).
 */
#include "pic.h"
#include "../platform/r3_port.h"

extern MAT_tdstTransformation *GLI_g_p_stCurrentStackMatrix;

/* 0x160450 : points où le segment [p_stStart, p_stStart + p_stVector] (repère de l'objet) touche les faces de
 * l'objet (trois au plus) ; ils passent en repère monde par la matrice courante, avec leur distance à l'origine
 * EN: points where segment [p_stStart, p_stStart + p_stVector] (object space) touches the object's faces
 * (three at most); they are moved to world space by the current matrix, with their distance to the origin */
ACP_tdxBool PIC_bIntersectSegmentWithCollideObject(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                                   struct COL_tdstCollideObject *p_stObj,
                                                   PIC_tdstPickedObject *p_stPicked)
{
    MTH3D_tdstVector stEnd, stOrigin;
    ubiS16 xNb, i;

    stEnd.xY = p_stStart->xY + p_stVector->xY;
    stEnd.xZ = p_stStart->xZ + p_stVector->xZ;
    stEnd.xX = p_stStart->xX + p_stVector->xX;
    if (!INT_fn_bIntersectSegmentWithFaceOfCollideObject(p_stStart, &stEnd, p_stVector, p_stObj,
                                                         PIC_C_lMaxPickedData, &xNb, p_stPicked->a_stData))
        return 0;
    MAT_fn_vApplyOnVertex(&stOrigin, GLI_g_p_stCurrentStackMatrix, p_stStart);
    for (i = 0; i < xNb; i++) {
        PIC_tdstDataOfElement *p_stData = &p_stPicked->a_stData[i];
        MTH_tdxReal xDY, xDX, xDZ;

        MAT_fn_vApplyOnVertex(&p_stData->stHit, GLI_g_p_stCurrentStackMatrix, &p_stData->stHit);
        xDY = stOrigin.xY - p_stData->stHit.xY;
        xDX = stOrigin.xX - p_stData->stHit.xX;
        xDZ = stOrigin.xZ - p_stData->stHit.xZ;
        p_stData->xDistance = (MTH_tdxReal)sqrt(xDZ * xDZ + (xDX * xDX + xDY * xDY));
    }
    p_stPicked->xNbData = xNb;
    p_stPicked->p_vObject = NULL;
    return 1;
}
