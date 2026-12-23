/*
 * geo_normals_v7.c — normales des sommets déplacés d'un objet géométrique (code+0x18f4c0, vague 7).
 * EN: geo_normals_v7.c — normals of the moved vertices of a geometric object (code+0x18f4c0, wave 7).
 */
#include "geo_int.h"
#include "../platform/r3_port.h"

MTH_tdxReal GEO_xComputeNormalWeightedBySurf(MTH3D_tdstVector *p_stNormal, MTH3D_tdstVector *p_stA,
                                             MTH3D_tdstVector *p_stB, MTH3D_tdstVector *p_stC);

#define GEO_C_xZero 0.0f
#define GEO_C_xOne 1.0f
#define GEO_C_xHalf 0.5f
#define GEO_C_lMaxMovedPoints 5000   /* taille du tableau de marques de l'original (pile)
                                      * EN: size of the original's mark array (stack) */

/* x vaut-il ±0 ? (test sur les bits) | EN: is x ±0? (test on the bits) */
static inline ACP_tdxBool GEO_M_bIsZeroBits(MTH_tdxReal x)
{
    return (R3_FloatBits(x) & 0x7FFFFFFFu) == 0;
}

/* Facteur de normalisation en ligne de CodeWarrior : 1/racine(x) (estimation et deux itérations de Newton),
 * sauf pour 0 et 1 où le facteur vaut x. L'estimation du 7447A n'est pas reproduite (voir mat.c).
 * EN: CodeWarrior inline normalization factor: 1/sqrt(x) (estimate and two Newton iterations), except for 0 and
 * 1 where the factor is x. The 7447A estimate is not reproduced (see mat.c). */
static MTH_tdxReal GEO_fn_xInvNormFactor(MTH_tdxReal xSq)
{
    MTH_tdxReal xEst, xT, xHalfEst;

    if (xSq == GEO_C_xZero || xSq == GEO_C_xOne)
        return xSq;
    xEst = (MTH_tdxReal)(1.0 / sqrt((double)xSq));
    xT = xSq * xEst;
    xHalfEst = GEO_C_xHalf * xEst;
    xT = -R3_FMS(xEst, xT, GEO_C_xOne);
    xEst = R3_FMA(xHalfEst, xT, xEst);
    xT = xSq * xEst;
    xHalfEst = GEO_C_xHalf * xEst;
    xT = -R3_FMS(xEst, xT, GEO_C_xOne);
    return R3_FMA(xHalfEst, xT, xEst);
}

/* La face touche-t-elle un sommet déplacé ? | EN: Does the face touch a moved vertex? */
static inline ACP_tdxBool GEO_M_bFaceMoved(const char *a_cMoved, GEO_tdstTripledIndex *p_stFace)
{
    return a_cMoved[p_stFace->a3_xIndex[0]] != 0 || a_cMoved[p_stFace->a3_xIndex[1]] != 0
           || a_cMoved[p_stFace->a3_xIndex[2]] != 0;
}

/* 0x18f4c0 : recalcule les normales des sommets des faces (éléments à triangles indexés) qui touchent un sommet
 * déplacé (a_cMoved[sommet] non nul) : normales de ces sommets remises à zéro, somme des normales des faces
 * (pondérées par leur surface), puis normalisation ; une somme nulle donne (0, 0, 1).
 * EN: recomputes the normals of the vertices of faces (indexed-triangle elements) that touch a moved vertex
 * (a_cMoved[vertex] nonzero): normals of these vertices reset to zero, sum of the face normals (weighted by
 * their area), then normalization; a zero sum gives (0, 0, 1). */
void fn_vComputeMovedPointsObjectNormals(GEO_tdstGeometricObject *p_stObj, char *a_cMoved)
{
    MTH3D_tdstVector *d_stNormals = p_stObj->d_stListOfPointsNormals;
    char a_cReset[GEO_C_lMaxMovedPoints];   /* sommets dont la normale est recalculée
                                             * EN: vertices whose normal is recomputed */
    GEO_tdstElementIndexedTriangles *p_stElement;
    GEO_tdstTripledIndex *p_stFace, *p_stEnd;
    MTH3D_tdstVector stNormal, *p_stN, *p_stNEnd;
    ubiS16 xElem;
    ubiS32 i, lA, lB, lC;
    char *p_cReset;
    MTH_tdxReal xInv;

    if (p_stObj->xNbPoints == 0)
        return;
    memset(a_cReset, 0, (ubiU32)(ubiS32)p_stObj->xNbPoints);

    /* normales des sommets concernés remises à zéro (indices relus à chaque écriture)
     * EN: normals of the concerned vertices reset to zero (indices reread at each write) */
    for (xElem = 0; xElem < p_stObj->xNbElements; xElem++) {
        if (p_stObj->d_xListOfElementsTypes[xElem] != GEO_C_xElementIndexedTriangles)
            continue;
        p_stElement = (GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[xElem];
        p_stFace = p_stElement->d_stListOfFacesTripled;
        p_stEnd = p_stFace + p_stElement->xNbFaces;
        for (; p_stFace < p_stEnd; p_stFace++) {
            if (!GEO_M_bFaceMoved(a_cMoved, p_stFace))
                continue;
            for (i = 0; i < 3; i++) {
                if (a_cReset[p_stFace->a3_xIndex[i]] != 0)
                    continue;
                d_stNormals[p_stFace->a3_xIndex[i]].xX = GEO_C_xZero;
                d_stNormals[p_stFace->a3_xIndex[i]].xY = GEO_C_xZero;
                d_stNormals[p_stFace->a3_xIndex[i]].xZ = GEO_C_xZero;
                a_cReset[p_stFace->a3_xIndex[i]] = 1;
            }
        }
    }

    /* somme des normales des faces | EN: sum of the face normals */
    for (xElem = 0; xElem < p_stObj->xNbElements; xElem++) {
        if (p_stObj->d_xListOfElementsTypes[xElem] != GEO_C_xElementIndexedTriangles)
            continue;
        p_stElement = (GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[xElem];
        p_stFace = p_stElement->d_stListOfFacesTripled;
        p_stEnd = p_stFace + p_stElement->xNbFaces;
        for (; p_stFace < p_stEnd; p_stFace++) {
            lA = p_stFace->a3_xIndex[0];
            lB = p_stFace->a3_xIndex[1];
            lC = p_stFace->a3_xIndex[2];
            if (a_cMoved[lA] == 0 && a_cMoved[lB] == 0 && a_cMoved[lC] == 0)
                continue;
            GEO_xComputeNormalWeightedBySurf(&stNormal, &p_stObj->d_stListOfPoints[lA], &p_stObj->d_stListOfPoints[lB],
                                             &p_stObj->d_stListOfPoints[lC]);
            if (GEO_M_bIsZeroBits(stNormal.xX) && GEO_M_bIsZeroBits(stNormal.xY) && GEO_M_bIsZeroBits(stNormal.xZ))
                continue;
            d_stNormals[lA].xX = d_stNormals[lA].xX + stNormal.xX;
            d_stNormals[lA].xY = d_stNormals[lA].xY + stNormal.xY;
            d_stNormals[lA].xZ = d_stNormals[lA].xZ + stNormal.xZ;
            d_stNormals[lB].xX = d_stNormals[lB].xX + stNormal.xX;
            d_stNormals[lB].xY = d_stNormals[lB].xY + stNormal.xY;
            d_stNormals[lB].xZ = d_stNormals[lB].xZ + stNormal.xZ;
            d_stNormals[lC].xX = d_stNormals[lC].xX + stNormal.xX;
            d_stNormals[lC].xY = d_stNormals[lC].xY + stNormal.xY;
            d_stNormals[lC].xZ = d_stNormals[lC].xZ + stNormal.xZ;
        }
    }

    /* normalisation (pointeur de normales relu, comme l'original)
     * EN: normalization (normals pointer reread, like the original) */
    p_stN = p_stObj->d_stListOfPointsNormals;
    p_stNEnd = p_stN + p_stObj->xNbPoints;
    for (p_cReset = a_cReset; p_stN < p_stNEnd; p_stN++, p_cReset++) {
        if (*p_cReset == 0)
            continue;
        if (GEO_M_bIsZeroBits(p_stN->xX) && GEO_M_bIsZeroBits(p_stN->xY) && GEO_M_bIsZeroBits(p_stN->xZ)) {
            p_stN->xX = GEO_C_xZero;
            p_stN->xY = GEO_C_xZero;
            p_stN->xZ = GEO_C_xOne;
            continue;
        }
        xInv = GEO_fn_xInvNormFactor(p_stN->xZ * p_stN->xZ + (p_stN->xX * p_stN->xX + p_stN->xY * p_stN->xY));
        p_stN->xX = xInv * p_stN->xX;
        p_stN->xY = xInv * p_stN->xY;
        p_stN->xZ = xInv * p_stN->xZ;
    }
}
