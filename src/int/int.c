/*
 * int.c — module INT : tests d'intersection (feuilles).
 * Globales : src/int/globals.tsv.
 * Commentaire avant chaque fonction : décalages des copies d'origine dans la section de code du fragment Mac.
 * Comparaisons flottantes écrites comme dans l'original : avec un NaN, chaque test « > » ou « < » est faux, d'où
 * des conditions parfois écrites !(a > b) plutôt que a <= b.
 *
 * EN: int.c — INT module: intersection tests (leaf functions).
 * Globals: src/int/globals.tsv.
 * Comment before each function: offsets of the original copies in the code section of the Mac fragment.
 * Float comparisons written as in the original: with a NaN, each ">" or "<" test is false, hence
 * conditions sometimes written !(a > b) rather than a <= b.
 */
#include "int.h"
#include "../platform/r3_port.h"
#include "../col/col.h"
#include "../geo/geo.h"
#include "../gmt/gmt.h"
#include "../mat/mat.h"

/* Sur un axe, le segment [début, fin] (distances au centre xStart, xEnd ; sens donné par xDir) est-il
 * entièrement d'un côté de [-rayon, +rayon] ?
 * EN: On one axis, is the segment [start, end] (distances to the center xStart, xEnd; direction given by xDir)
 * entirely on one side of [-radius, +radius]? */
static ACP_tdxBool INT_fn_bSegmentAxisOutsideRadius(MTH_tdxReal xDir, MTH_tdxReal xStart, MTH_tdxReal xEnd,
                                                    MTH_tdxReal xRadius, MTH_tdxReal xMinusRadius)
{
    if (xDir > 0.0f)
        return xStart > xRadius || xEnd < xMinusRadius;
    return xStart < xMinusRadius || xEnd > xRadius;
}

/* 0x9a620 : le segment [start, start + vector] touche-t-il la sphère ? Vrai si une extrémité est dans la sphère ;
 * sinon rejet par axes, par le sens du segment, puis distance du centre à la droite (|d ^ v|² < r²|v|²).
 * EN: does segment [start, start + vector] touch the sphere? True if an end is inside the sphere;
 * otherwise rejection by axes, by the segment direction, then distance from the center to the line
 * (|d ^ v|² < r²|v|²). */
ubiU8 INT_fn_bDetectIntersectSegmentWithSphere(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                              MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius)
{
    MTH_tdxReal xRadius2 = xRadius * xRadius;
    MTH_tdxReal xMinusRadius = INT_fn_xNegateBySignBit(xRadius);
    /* début et fin du segment relativement au centre | EN: start and end of the segment relative to the center */
    MTH_tdxReal xDX = p_stStart->xX - p_stCenter->xX;
    MTH_tdxReal xDY = p_stStart->xY - p_stCenter->xY;
    MTH_tdxReal xDZ = p_stStart->xZ - p_stCenter->xZ;
    MTH_tdxReal xEX = xDX + p_stVector->xX;
    MTH_tdxReal xEY = xDY + p_stVector->xY;
    MTH_tdxReal xEZ = xDZ + p_stVector->xZ;
    MTH_tdxReal xVX, xVY, xVZ, xDot, xVector2, xLimit, xCross, xSum;

    if (!(xEZ * xEZ + (xEX * xEX + xEY * xEY) > xRadius2))
        return 1;
    if (!(xDZ * xDZ + (xDX * xDX + xDY * xDY) > xRadius2))
        return 1;

    xVX = p_stVector->xX;
    xVY = p_stVector->xY;
    xVZ = p_stVector->xZ;
    if (INT_fn_bSegmentAxisOutsideRadius(xVX, xDX, xEX, xRadius, xMinusRadius))
        return 0;
    if (INT_fn_bSegmentAxisOutsideRadius(xVY, xDY, xEY, xRadius, xMinusRadius))
        return 0;
    if (INT_fn_bSegmentAxisOutsideRadius(xVZ, xDZ, xEZ, xRadius, xMinusRadius))
        return 0;

    /* le segment doit aller vers le centre et l'atteindre | EN: the segment must go toward the center and reach it */
    xDot = R3_FMA(xDZ, xVZ, R3_FMA(xDX, xVX, xDY * xVY));
    if (xDot > 0.0f)
        return 0;
    xVector2 = xVZ * xVZ + (xVX * xVX + xVY * xVY);
    if (INT_fn_xNegateBySignBit(xDot) > xVector2)
        return 0;

    /* distance du centre à la droite : |d ^ v|² comparé à r²|v|², composante par composante
     * EN: distance from the center to the line: |d ^ v|² compared with r²|v|², component by component */
    xLimit = xRadius2 * xVector2;
    xCross = R3_FMS(xDX, xVY, xDY * xVX);
    xSum = xCross * xCross;
    if (!(xSum < xLimit))
        return 0;
    xCross = R3_FMS(xDX, xVZ, xDZ * xVX);
    xSum = xSum + xCross * xCross;
    if (!(xSum < xLimit))
        return 0;
    xCross = R3_FMS(xDY, xVZ, xDZ * xVY);
    xSum = xSum + xCross * xCross;
    return xSum < xLimit;
}

/* 0x9abd0 : rejet rapide segment / sphère par les trois axes (0 : pas d'intersection possible)
 * EN: quick segment / sphere rejection by the three axes (0: no intersection possible) */
ubiU8 INT_fn_bFastRejectIntersectSegmentWithSphere(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                                  MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius)
{
    MTH_tdxReal xMinusRadius = INT_fn_xNegateBySignBit(xRadius);
    MTH_tdxReal xDX = p_stStart->xX - p_stCenter->xX;
    MTH_tdxReal xDY = p_stStart->xY - p_stCenter->xY;
    MTH_tdxReal xDZ = p_stStart->xZ - p_stCenter->xZ;
    MTH_tdxReal xEX = xDX + p_stVector->xX;
    MTH_tdxReal xEY = xDY + p_stVector->xY;
    MTH_tdxReal xEZ = xDZ + p_stVector->xZ;

    if (INT_fn_bSegmentAxisOutsideRadius(p_stVector->xX, xDX, xEX, xRadius, xMinusRadius))
        return 0;
    if (INT_fn_bSegmentAxisOutsideRadius(p_stVector->xY, xDY, xEY, xRadius, xMinusRadius))
        return 0;
    if (INT_fn_bSegmentAxisOutsideRadius(p_stVector->xZ, xDZ, xEZ, xRadius, xMinusRadius))
        return 0;
    return 1;
}

/* Sur un axe : les intervalles du segment (début xStart, fin xEnd, sens xDir) et du triangle (sommets xA, xB,
 * xC) sont-ils disjoints ? Les extrêmes du triangle sont pris comme l'original (A s'il domine strictement les
 * deux autres, sinon fsel entre B et C).
 * EN: On one axis: are the intervals of the segment (start xStart, end xEnd, direction xDir) and of the
 * triangle
 * (vertices xA, xB, xC) disjoint? The triangle extremes are taken like the original (A if it strictly
 * dominates the other two, otherwise fsel between B and C). */
static ACP_tdxBool INT_fn_bTriangleAxisDisjoint(MTH_tdxReal xDir, MTH_tdxReal xStart, MTH_tdxReal xEnd,
                                                MTH_tdxReal xA, MTH_tdxReal xB, MTH_tdxReal xC)
{
    ACP_tdxBool bForward = xDir > 0.0f;
    MTH_tdxReal xSegMin = bForward ? xStart : xEnd;
    MTH_tdxReal xSegMax = bForward ? xEnd : xStart;
    MTH_tdxReal xTriMax, xTriMin;

    if (xA > xB && xA > xC)
        xTriMax = xA;
    else
        xTriMax = INT_fn_xSelect(xC - xB, xC, xB);
    if (xTriMax < xSegMin)
        return 1;
    if (xA < xB && xA < xC)
        xTriMin = xA;
    else
        xTriMin = INT_fn_xSelect(xB - xC, xC, xB);
    return xSegMax < xTriMin;
}

/* 0x9b4d0 : rejet rapide segment / triangle par les intervalles sur les trois axes (0 : pas d'intersection)
 * EN: quick segment / triangle rejection by the intervals on the three axes (0: no intersection) */
ubiU8 INT_fn_bFastRejectIntersectSegmentWithTriangle(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                                    MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB,
                                                    MTH3D_tdstVector *p_stC)
{
    MTH_tdxReal xEndX = p_stStart->xX + p_stVector->xX;
    MTH_tdxReal xEndY = p_stStart->xY + p_stVector->xY;
    MTH_tdxReal xEndZ = p_stStart->xZ + p_stVector->xZ;

    if (INT_fn_bTriangleAxisDisjoint(p_stVector->xX, p_stStart->xX, xEndX, p_stA->xX, p_stB->xX, p_stC->xX))
        return 0;
    if (INT_fn_bTriangleAxisDisjoint(p_stVector->xY, p_stStart->xY, xEndY, p_stA->xY, p_stB->xY, p_stC->xY))
        return 0;
    if (INT_fn_bTriangleAxisDisjoint(p_stVector->xZ, p_stStart->xZ, xEndZ, p_stA->xZ, p_stB->xZ, p_stC->xZ))
        return 0;
    return 1;
}

/* Sur un axe : la demi-droite partant de xStart dans le sens xDir manque-t-elle [centre - r, centre + r] ?
 * EN: On one axis: does the ray from xStart in direction xDir miss [center - r, center + r]? */
static ACP_tdxBool INT_fn_bSemiaxeAxisMisses(MTH_tdxReal xDir, MTH_tdxReal xStart, MTH_tdxReal xCenter,
                                             MTH_tdxReal xRadius)
{
    if (xDir > 0.0f)
        return xCenter + xRadius < xStart;
    return xStart < xCenter - xRadius;
}

/* 0x9d2d0 : rejet rapide demi-droite / sphère par les trois axes (0 : pas d'intersection possible)
 * EN: quick ray / sphere rejection by the three axes (0: no intersection possible) */
ubiU8 INT_fn_bFastRejectIntersectSemiaxeWithSphere(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                                  MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius)
{
    if (INT_fn_bSemiaxeAxisMisses(p_stVector->xX, p_stStart->xX, p_stCenter->xX, xRadius))
        return 0;
    if (INT_fn_bSemiaxeAxisMisses(p_stVector->xY, p_stStart->xY, p_stCenter->xY, xRadius))
        return 0;
    if (INT_fn_bSemiaxeAxisMisses(p_stVector->xZ, p_stStart->xZ, p_stCenter->xZ, xRadius))
        return 0;
    return 1;
}

/* 0x9c810 : point dans la boîte [min, max] (bords compris) | EN: point in the box [min, max] (edges included) */
ubiU8 INT_fn_bGetInclusionPointInBox(MTH3D_tdstVector *p_stPoint, MTH3D_tdstVector *p_stMin,
                                     MTH3D_tdstVector *p_stMax)
{
    if (p_stPoint->xX < p_stMin->xX || p_stPoint->xX > p_stMax->xX)
        return 0;
    if (p_stPoint->xY < p_stMin->xY || p_stPoint->xY > p_stMax->xY)
        return 0;
    if (p_stPoint->xZ < p_stMin->xZ)
        return 0;
    return !(p_stPoint->xZ > p_stMax->xZ);
}

/* 0x9ada0 : point dans la sphère (bord compris) | EN: point in the sphere (surface included) */
ubiU8 INT_fn_bGetInclusionPointInSphere(MTH3D_tdstVector *p_stPoint, MTH3D_tdstVector *p_stCenter,
                                        MTH_tdxReal xRadius)
{
    MTH_tdxReal xDX = p_stPoint->xX - p_stCenter->xX;
    MTH_tdxReal xDY = p_stPoint->xY - p_stCenter->xY;
    MTH_tdxReal xDZ = p_stPoint->xZ - p_stCenter->xZ;

    return !(xDZ * xDZ + (xDX * xDX + xDY * xDY) > xRadius * xRadius);
}

/* Signe d'un produit vectoriel pour INT_fn_bGetPointInTriangle : « pas négatif » (NaN compris), comme l'original
 * EN: Sign of a cross product for INT_fn_bGetPointInTriangle: "not negative" (NaN included), like the original */
static ACP_tdxBool INT_fn_bNotNegative(MTH_tdxReal x)
{
    return !(x < 0.0f);
}

/* 0x9b800 : le point (supposé dans le plan du triangle) est-il dans le triangle ABC de normale N ? Projection
 * sur le plan de la plus grande composante de N (Z, sinon X, sinon Y) ; les trois produits vectoriels doivent
 * avoir le signe de cette composante.
 * EN: is the point (assumed in the triangle's plane) inside triangle ABC of normal N? Projection
 * onto the plane of the largest component of N (Z, else X, else Y); the three cross products must
 * have the sign of that component. */
ubiU8 INT_fn_bGetPointInTriangle(MTH3D_tdstVector *p_stPoint, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB,
                                 MTH3D_tdstVector *p_stC, MTH3D_tdstVector *p_stNormal)
{
    MTH_tdxReal xNZ = p_stNormal->xZ;
    MTH_tdxReal xNX;
    /* sommets relativement au point | EN: vertices relative to the point */
    MTH_tdxReal xAX = p_stA->xX - p_stPoint->xX, xAY = p_stA->xY - p_stPoint->xY, xAZ = p_stA->xZ - p_stPoint->xZ;
    MTH_tdxReal xBX = p_stB->xX - p_stPoint->xX, xBY = p_stB->xY - p_stPoint->xY, xBZ = p_stB->xZ - p_stPoint->xZ;
    MTH_tdxReal xCX = p_stC->xX - p_stPoint->xX, xCY = p_stC->xY - p_stPoint->xY, xCZ = p_stC->xZ - p_stPoint->xZ;
    ACP_tdxBool bSign;

    if (!(INT_fn_xAbsBySignBit(xNZ) < INT_C_xInvSqrt3)) {
        /* plan XY | EN: XY plane */
        bSign = INT_fn_bNotNegative(xNZ);
        if (INT_fn_bNotNegative(R3_FMS(xAX, xBY, xAY * xBX)) != bSign)
            return 0;
        if (INT_fn_bNotNegative(R3_FMS(xBX, xCY, xBY * xCX)) != bSign)
            return 0;
        return INT_fn_bNotNegative(R3_FMS(xCX, xAY, xCY * xAX)) == bSign;
    }
    xNX = p_stNormal->xX;
    if (!(INT_fn_xAbsBySignBit(xNX) < INT_C_xInvSqrt3)) {
        /* plan YZ | EN: YZ plane */
        bSign = INT_fn_bNotNegative(xNX);
        if (INT_fn_bNotNegative(R3_FMS(xAY, xBZ, xAZ * xBY)) != bSign)
            return 0;
        if (INT_fn_bNotNegative(R3_FMS(xBY, xCZ, xBZ * xCY)) != bSign)
            return 0;
        return INT_fn_bNotNegative(R3_FMS(xCY, xAZ, xCZ * xAY)) == bSign;
    }
    /* plan ZX | EN: ZX plane */
    bSign = INT_fn_bNotNegative(p_stNormal->xY);
    if (INT_fn_bNotNegative(R3_FMS(xAZ, xBX, xAX * xBZ)) != bSign)
        return 0;
    if (INT_fn_bNotNegative(R3_FMS(xBZ, xCX, xBX * xCZ)) != bSign)
        return 0;
    return INT_fn_bNotNegative(R3_FMS(xCZ, xAX, xCX * xAZ)) == bSign;
}

/* Sur un axe : les intervalles [min1, max1] et [min2, max2] se recouvrent-ils ? (bornes par fsel, comme
 * l'original)
 * EN: On one axis: do the intervals [min1, max1] and [min2, max2] overlap? (bounds by fsel, like
 * the original) */
static ACP_tdxBool INT_fn_bIntervalsOverlap(MTH_tdxReal xMin1, MTH_tdxReal xMax1, MTH_tdxReal xMin2,
                                            MTH_tdxReal xMax2)
{
    MTH_tdxReal xMaxOfMins = INT_fn_xSelect(xMin2 - xMin1, xMin2, xMin1);
    MTH_tdxReal xMinOfMaxs = INT_fn_xSelect(xMax1 - xMax2, xMax2, xMax1);

    return !(xMaxOfMins > xMinOfMaxs);
}

/* 0x9cc10 : deux boîtes alignées sur les axes se recouvrent-elles ? | EN: do two axis-aligned boxes overlap? */
ubiU8 INT_fn_bIntersectBoxWithBox(MTH3D_tdstVector *p_stMin1, MTH3D_tdstVector *p_stMax1,
                                  MTH3D_tdstVector *p_stMin2, MTH3D_tdstVector *p_stMax2)
{
    return INT_fn_bIntervalsOverlap(p_stMin1->xX, p_stMax1->xX, p_stMin2->xX, p_stMax2->xX)
        && INT_fn_bIntervalsOverlap(p_stMin1->xY, p_stMax1->xY, p_stMin2->xY, p_stMax2->xY)
        && INT_fn_bIntervalsOverlap(p_stMin1->xZ, p_stMax1->xZ, p_stMin2->xZ, p_stMax2->xZ);
}

/* Carré de la distance du centre à l'intervalle [min, max] sur un axe, ajouté à xDistance2
 * EN: Square of the distance from the center to the interval [min, max] on one axis, added to xDistance2 */
static MTH_tdxReal INT_fn_xAddAxisDistance2(MTH_tdxReal xDistance2, MTH_tdxReal xCenter, MTH_tdxReal xMin,
                                            const MTH_tdxReal *p_xMax)
{
    MTH_tdxReal xDelta;

    if (xCenter < xMin) {
        xDelta = xCenter - xMin;
        return xDistance2 + xDelta * xDelta;
    }
    if (xCenter > *p_xMax) {
        xDelta = xCenter - *p_xMax;
        return xDistance2 + xDelta * xDelta;
    }
    return xDistance2;
}

/* 0x9cad0 : la sphère touche-t-elle la boîte ? (distance du centre à la boîte strictement inférieure au rayon)
 * EN: does the sphere touch the box? (distance from the center to the box strictly less than the radius) */
ubiU8 INT_fn_bIntersectSphereWithBox(MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius, MTH3D_tdstVector *p_stMin,
                                     MTH3D_tdstVector *p_stMax)
{
    MTH_tdxReal xDistance2 = 0.0f;

    xDistance2 = INT_fn_xAddAxisDistance2(xDistance2, p_stCenter->xX, p_stMin->xX, &p_stMax->xX);
    xDistance2 = INT_fn_xAddAxisDistance2(xDistance2, p_stCenter->xY, p_stMin->xY, &p_stMax->xY);
    xDistance2 = INT_fn_xAddAxisDistance2(xDistance2, p_stCenter->xZ, p_stMin->xZ, &p_stMax->xZ);
    return xDistance2 < xRadius * xRadius;
}

/* 0x9ca10 : deux sphères se touchent-elles ? (contact compris) | EN: do two spheres touch? (contact included) */
ubiU8 INT_fn_bIntersectSphereWithSphere(MTH3D_tdstVector *p_stCenter1, MTH_tdxReal xRadius1,
                                        MTH3D_tdstVector *p_stCenter2, MTH_tdxReal xRadius2)
{
    MTH_tdxReal xSumOfRadii = xRadius1 + xRadius2;
    MTH_tdxReal xDX = p_stCenter1->xX - p_stCenter2->xX;
    MTH_tdxReal xDY = p_stCenter1->xY - p_stCenter2->xY;
    MTH_tdxReal xDZ = p_stCenter1->xZ - p_stCenter2->xZ;

    return !(xDZ * xDZ + (xDX * xDX + xDY * xDY) > xSumOfRadii * xSumOfRadii);
}

/* 0x9c910 : position du point par rapport à la boîte, axe par axe (bits INT_C_ul…) ; 0 si le point est dedans
 * EN: position of the point relative to the box, axis by axis (INT_C_ul… bits); 0 if the point is inside */
ubiU32 INT_fn_ulGetPositionPointWithBox(MTH3D_tdstVector *p_stPoint, MTH3D_tdstVector *p_stMin,
                                        MTH3D_tdstVector *p_stMax)
{
    ubiU32 ulPosition = 0;

    if (p_stPoint->xX < p_stMin->xX)
        ulPosition |= INT_C_ulXBelowMin;
    else if (p_stPoint->xX > p_stMax->xX)
        ulPosition |= INT_C_ulXAboveMax;
    if (p_stPoint->xY < p_stMin->xY)
        ulPosition |= INT_C_ulYBelowMin;
    else if (p_stPoint->xY > p_stMax->xY)
        ulPosition |= INT_C_ulYAboveMax;
    if (p_stPoint->xZ < p_stMin->xZ)
        ulPosition |= INT_C_ulZBelowMin;
    else if (p_stPoint->xZ > p_stMax->xZ)
        ulPosition |= INT_C_ulZAboveMax;
    return ulPosition;
}

/* ======== Intersections avec paramètre et point d'impact ========
 * Le segment est [start, start + vector] ; le paramètre t va de 0 (début) à 1 (fin).
 * (Un seul fichier : le banc ne relie pas les appels entre fichiers d'un même module.)
 * EN: ======== Intersections with parameter and hit point ========
 * The segment is [start, start + vector]; parameter t goes from 0 (start) to 1 (end).
 * (A single file: the test bench does not link calls between files of the same module.) */

#define INT_C_xEpsilon 0.001f              /* tolérance « point dans le plan » | EN: "point in the plane" tolerance */

/* Normales sortantes des six faces d'une boîte alignée : -X, +X, -Y, +Y, -Z, +Z (zone du TOC)
 * EN: Outward normals of the six faces of an aligned box: -X, +X, -Y, +Y, -Z, +Z (TOC area) */
extern MTH3D_tdstVector INT_g_a6_stBoxFaceNormals[6];

/* Accès par index aux composantes d'un vecteur (0 : X, 1 : Y, 2 : Z)
 * EN: Indexed access to the components of a vector (0: X, 1: Y, 2: Z) */
#define INT_M_a3_xCoords(p_stVector) (&(p_stVector)->xX)

/* N . P (ordre des opérations de l'original) | EN: N . P (operation order of the original) */
static MTH_tdxReal INT_fn_xDotProduct(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB)
{
    return R3_FMA(p_stA->xZ, p_stB->xZ, R3_FMA(p_stA->xX, p_stB->xX, p_stA->xY * p_stB->xY));
}

/* Point du segment de paramètre *p_xT, relu avant chaque composante (le point peut recouvrir le paramètre) ;
 * début et direction sont lus avant la première écriture.
 * EN: Segment point at parameter *p_xT, reread before each component (the point may overlap the parameter);
 * start and direction are read before the first write. */
static void INT_fn_vPointOfSegmentFromParam(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stStart,
                                            MTH3D_tdstVector *p_stVector, MTH_tdxReal *p_xT)
{
    MTH_tdxReal xT = *p_xT;
    MTH_tdxReal xVX = p_stVector->xX, xVY = p_stVector->xY, xVZ = p_stVector->xZ;
    MTH_tdxReal xSX = p_stStart->xX, xSY = p_stStart->xY, xSZ = p_stStart->xZ;

    p_stDst->xX = R3_FMA(xT, xVX, xSX);
    p_stDst->xY = R3_FMA(*p_xT, xVY, xSY);
    p_stDst->xZ = R3_FMA(*p_xT, xVZ, xSZ);
}

/* Point du segment de paramètre xT (valeur déjà en registre)
 * EN: Segment point at parameter xT (value already in a register) */
static void INT_fn_vPointOfSegment(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stStart,
                                   MTH3D_tdstVector *p_stVector, MTH_tdxReal xT)
{
    MTH_tdxReal xX = R3_FMA(xT, p_stVector->xX, p_stStart->xX);
    MTH_tdxReal xY = R3_FMA(xT, p_stVector->xY, p_stStart->xY);
    MTH_tdxReal xZ = R3_FMA(xT, p_stVector->xZ, p_stStart->xZ);

    p_stDst->xX = xX;
    p_stDst->xY = xY;
    p_stDst->xZ = xZ;
}

/* Normale à la sphère au point d'impact : (impact - centre) / rayon (centre lu après l'écriture de l'impact)
 * EN: Normal to the sphere at the hit point: (hit - center) / radius (center read after writing the hit) */
static void INT_fn_vSphereNormal(MTH3D_tdstVector *p_stNormal, MTH3D_tdstVector *p_stHit,
                                 MTH3D_tdstVector *p_stCenter, MTH_tdxReal xInvRadius)
{
    MTH_tdxReal xX = p_stHit->xX - p_stCenter->xX;
    MTH_tdxReal xY = p_stHit->xY - p_stCenter->xY;
    MTH_tdxReal xZ = p_stHit->xZ - p_stCenter->xZ;

    p_stNormal->xX = xInvRadius * xX;
    p_stNormal->xY = xInvRadius * xY;
    p_stNormal->xZ = xInvRadius * xZ;
}

/* Équation du second degré |start + t.vector - centre|² = r² : coefficients a t² + b t + c
 * EN: Quadratic equation |start + t.vector - center|² = r²: coefficients a t² + b t + c */
static ubiS16 INT_fn_wSolveSegmentSphere(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                         MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius,
                                         MTH_tdxReal *p_xT1, MTH_tdxReal *p_xT2)
{
    MTH_tdxReal xRadius2 = xRadius * xRadius;
    MTH_tdxReal xDY = p_stStart->xY - p_stCenter->xY;
    MTH_tdxReal xDX = p_stStart->xX - p_stCenter->xX;
    MTH_tdxReal xDZ = p_stStart->xZ - p_stCenter->xZ;
    MTH_tdxReal xVX = p_stVector->xX, xVY = p_stVector->xY, xVZ = p_stVector->xZ;
    MTH_tdxReal xA = xVZ * xVZ + (xVX * xVX + xVY * xVY);
    MTH_tdxReal xHalfB = R3_FMA(xVZ, xDZ, R3_FMA(xVX, xDX, xVY * xDY));
    MTH_tdxReal xC = (xDZ * xDZ + (xDX * xDX + xDY * xDY)) - xRadius2;

    return INT_fn_xTrinomeResolution(xA, xHalfB + xHalfB, xC, p_xT1, p_xT2);
}

/* 0x9ae60 : le segment traverse-t-il le triangle ABC (plan N.P + xD = 0) en venant du côté de la normale ?
 * EN: does the segment cross triangle ABC (plane N.P + xD = 0) coming from the side of the normal? */
ubiU8 INT_fn_bDetectIntersectSegmentWithTriangle(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                                MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB,
                                                MTH3D_tdstVector *p_stC, MTH3D_tdstVector *p_stNormal,
                                                MTH_tdxReal xD)
{
    MTH_tdxReal xDot, xT;
    MTH3D_tdstVector stHit;

    if (!INT_fn_bFastRejectIntersectSegmentWithTriangle(p_stStart, p_stVector, p_stA, p_stB, p_stC))
        return 0;
    xDot = INT_fn_xDotProduct(p_stNormal, p_stVector);
    if (!(xDot < 0.0f))
        return 0;
    xT = INT_fn_xNegateBySignBit((xD + INT_fn_xDotProduct(p_stNormal, p_stStart)) / xDot);
    if (xT < 0.0f || xT > 1.0f)
        return 0;
    INT_fn_vPointOfSegment(&stHit, p_stStart, p_stVector, xT);
    return INT_fn_bGetPointInTriangle(&stHit, p_stA, p_stB, p_stC, p_stNormal);
}

/* 0x9b040 : comme INT_fn_bIntersectSegmentWithTriangle, mais le produit N.vector est fourni (xDot) et un début de
 * segment dans le plan (à 0,001 près) compte comme impact en t = 0 si le segment rentre franchement.
 * EN: like INT_fn_bIntersectSegmentWithTriangle, but the product N.vector is given (xDot) and a segment start
 * in the plane (within 0.001) counts as a hit at t = 0 if the segment clearly goes in. */
ubiU8 INT_fn_bIntersectSegmentWithTriangle2(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                           MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB,
                                           MTH3D_tdstVector *p_stC, MTH3D_tdstVector *p_stNormal, MTH_tdxReal xD,
                                           MTH_tdxReal xDot, MTH_tdxReal *p_xT, MTH3D_tdstVector *p_stHit)
{
    MTH_tdxReal xDistance, xT;

    if (!INT_fn_bFastRejectIntersectSegmentWithTriangle(p_stStart, p_stVector, p_stA, p_stB, p_stC))
        return 0;
    xDistance = xD + INT_fn_xDotProduct(p_stNormal, p_stStart);
    if (INT_fn_xAbsBySignBit(xDistance) < INT_C_xEpsilon && xDot < -INT_C_xEpsilon) {
        *p_xT = 0.0f;
        p_stHit->xX = p_stStart->xX;
        p_stHit->xY = p_stStart->xY;
        p_stHit->xZ = p_stStart->xZ;
        return 1;
    }
    if (xDistance < 0.0f)
        return 0;
    if (!(xDistance < INT_fn_xNegateBySignBit(xDot)))
        return 0;
    xT = INT_fn_xNegateBySignBit(xDistance / xDot);
    INT_fn_vPointOfSegment(p_stHit, p_stStart, p_stVector, xT);
    if (!INT_fn_bGetPointInTriangle(p_stHit, p_stA, p_stB, p_stC, p_stNormal))
        return 0;
    *p_xT = xT;
    return 1;
}

/* 0x9b2b0 : impact du segment sur le triangle ABC (plan N.P + xD = 0), venant du côté de la normale :
 * paramètre et point d'impact
 * EN: hit of the segment on triangle ABC (plane N.P + xD = 0), coming from the side of the normal:
 * parameter and hit point */
ubiU8 INT_fn_bIntersectSegmentWithTriangle(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                          MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB,
                                          MTH3D_tdstVector *p_stC, MTH3D_tdstVector *p_stNormal, MTH_tdxReal xD,
                                          MTH_tdxReal *p_xT, MTH3D_tdstVector *p_stHit)
{
    MTH_tdxReal xDot, xDistance, xT;

    if (!INT_fn_bFastRejectIntersectSegmentWithTriangle(p_stStart, p_stVector, p_stA, p_stB, p_stC))
        return 0;
    xDot = INT_fn_xDotProduct(p_stNormal, p_stVector);
    if (!(xDot < 0.0f))
        return 0;
    xDistance = xD + INT_fn_xDotProduct(p_stNormal, p_stStart);
    if (!(xDistance > 0.0f))
        return 0;
    if (!(xDistance < INT_fn_xNegateBySignBit(xDot)))
        return 0;
    xT = INT_fn_xNegateBySignBit(xDistance / xDot);
    INT_fn_vPointOfSegment(p_stHit, p_stStart, p_stVector, xT);
    if (!INT_fn_bGetPointInTriangle(p_stHit, p_stA, p_stB, p_stC, p_stNormal))
        return 0;
    *p_xT = xT;
    return 1;
}

/* Paramètre du plan d'une face (coordonnée xPlane sur l'axe lAxis) : écrit d'abord la différence, puis le
 * quotient (comme l'original)
 * EN: Plane parameter of a face (coordinate xPlane on axis lAxis): writes the difference first, then the
 * quotient (like the original) */
static MTH_tdxReal INT_fn_xParamOfBoxPlane(MTH_tdxReal *p_xT, MTH3D_tdstVector *p_stStart,
                                           MTH3D_tdstVector *p_stVector, MTH_tdxReal *p_xPlane, int lAxis)
{
    MTH_tdxReal xT = *p_xPlane - INT_M_a3_xCoords(p_stStart)[lAxis];

    *p_xT = xT;
    xT = xT / INT_M_a3_xCoords(p_stVector)[lAxis];
    *p_xT = xT;
    return xT;
}

/* Le segment ne sort de la boîte que par un axe : paramètre (relu) du plan franchi, choisi d'après la position du
 * début
 * EN: The segment leaves the box along only one axis: parameter (reread) of the plane crossed, chosen from the
 * position of the start */
static void INT_fn_vParamOfSingleAxisCrossing(MTH_tdxReal *p_xT, MTH3D_tdstVector *p_stStart,
                                              MTH3D_tdstVector *p_stVector, MTH3D_tdstVector *p_stMin,
                                              MTH3D_tdstVector *p_stMax, ubiU32 ulStartPosition,
                                              ubiU32 ulBelowMinBit, int lAxis)
{
    MTH3D_tdstVector *p_stPlane = (ulStartPosition & ulBelowMinBit) ? p_stMin : p_stMax;

    *p_xT = INT_M_a3_xCoords(p_stPlane)[lAxis] - INT_M_a3_xCoords(p_stStart)[lAxis];
    *p_xT = *p_xT / INT_M_a3_xCoords(p_stVector)[lAxis];
}

/* 0x9bb80 : le segment touche-t-il la boîte [min, max] ? Paramètre d'entrée dans *p_xT (facultatif). Quand les
 * deux extrémités sont dehors sur plusieurs axes, chaque face visible depuis le début est essayée par
 * ucPlaneCrossingdetect (qui rend 0 ou 1 pour trancher, 2 pour « essayer la suivante »).
 * EN: does the segment touch the box [min, max]? Entry parameter in *p_xT (optional). When both
 * ends are outside on several axes, each face visible from the start is tried by
 * ucPlaneCrossingdetect (which returns 0 or 1 to decide, 2 for "try the next one"). */
ubiU8 INT_fn_bDetectIntersectSegmentWithBox(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                           MTH3D_tdstVector *p_stMin, MTH3D_tdstVector *p_stMax,
                                           MTH_tdxReal *p_xT)
{
    static const struct {
        ubiU32 ulBit;           /* bit de position du début | EN: position bit of the start */
        int bMax;               /* face max (sinon min) | EN: max face (else min) */
        int lAxis;
        char cAxisName;
    } a6_stFaces[6] = {
        { INT_C_ulXBelowMin, 0, 0, 'X' }, { INT_C_ulXAboveMax, 1, 0, 'X' },
        { INT_C_ulYBelowMin, 0, 1, 'Y' }, { INT_C_ulYAboveMax, 1, 1, 'Y' },
        { INT_C_ulZBelowMin, 0, 2, 'Z' }, { INT_C_ulZAboveMax, 1, 2, 'Z' },
    };
    MTH_tdxReal xLocalT;
    ACP_tdxBool bWantParam;
    ubiU32 ulStart, ulEnd, ulBoth;
    MTH3D_tdstVector stEnd;
    int i;

    if (p_xT == NULL) {
        p_xT = &xLocalT;
        bWantParam = 0;
    } else {
        bWantParam = 1;
    }

    ulStart = INT_fn_ulGetPositionPointWithBox(p_stStart, p_stMin, p_stMax);
    if (ulStart == 0) {
        *p_xT = 0.0f;
        return 1;
    }
    stEnd.xY = p_stStart->xY + p_stVector->xY;
    stEnd.xZ = p_stStart->xZ + p_stVector->xZ;
    stEnd.xX = p_stStart->xX + p_stVector->xX;
    ulEnd = INT_fn_ulGetPositionPointWithBox(&stEnd, p_stMin, p_stMax);
    if (ulEnd == 0) {
        *p_xT = 1.0f;
        return 1;
    }
    if (ulStart & ulEnd)
        return 0;

    ulBoth = ulStart | ulEnd;
    if ((ulBoth & (INT_C_ulXBelowMin | INT_C_ulXAboveMax | INT_C_ulYBelowMin | INT_C_ulYAboveMax)) == 0) {
        if (bWantParam)
            INT_fn_vParamOfSingleAxisCrossing(p_xT, p_stStart, p_stVector, p_stMin, p_stMax, ulStart,
                                              INT_C_ulZBelowMin, 2);
        return 1;
    }
    if ((ulBoth & (INT_C_ulXBelowMin | INT_C_ulXAboveMax | INT_C_ulZBelowMin | INT_C_ulZAboveMax)) == 0) {
        if (bWantParam)
            INT_fn_vParamOfSingleAxisCrossing(p_xT, p_stStart, p_stVector, p_stMin, p_stMax, ulStart,
                                              INT_C_ulYBelowMin, 1);
        return 1;
    }
    if ((ulBoth & (INT_C_ulYBelowMin | INT_C_ulYAboveMax | INT_C_ulZBelowMin | INT_C_ulZAboveMax)) == 0) {
        if (bWantParam)
            INT_fn_vParamOfSingleAxisCrossing(p_xT, p_stStart, p_stVector, p_stMin, p_stMax, ulStart,
                                              INT_C_ulXBelowMin, 0);
        return 1;
    }

    for (i = 0; i < 6; i++) {
        MTH_tdxReal xT;
        ubiU8 ucResult;

        if (!(ulStart & a6_stFaces[i].ulBit))
            continue;
        xT = INT_fn_xParamOfBoxPlane(p_xT, p_stStart, p_stVector,
                                     &INT_M_a3_xCoords(a6_stFaces[i].bMax ? p_stMax : p_stMin)[a6_stFaces[i].lAxis],
                                     a6_stFaces[i].lAxis);
        ucResult = ucPlaneCrossingdetect(p_stStart, p_stVector, p_stMin, p_stMax, xT, a6_stFaces[i].cAxisName);
        if (ucResult < 2)
            return ucResult;
    }
    return 0;
}

/* 0x9c1f0 : impact du segment [start, end] (direction vector) sur la boîte, le début étant dehors : face d'entrée
 * cherchée dans l'ordre -X, +X, -Y, +Y, -Z, +Z parmi celles que voit le début ; paramètre, point d'impact et
 * normale de la face.
 * EN: hit of segment [start, end] (direction vector) on the box, the start being outside: entry face
 * searched in the order -X, +X, -Y, +Y, -Z, +Z among those the start sees; parameter, hit point and
 * face normal. */
ubiU8 INT_fn_bIntersectSegmentWithBox(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stEnd,
                                      MTH3D_tdstVector *p_stVector, MTH3D_tdstVector *p_stMin,
                                      MTH3D_tdstVector *p_stMax, MTH_tdxReal *p_xT, MTH3D_tdstVector *p_stHit,
                                      MTH3D_tdstVector *p_stNormal)
{
    ubiU32 ulStart = INT_fn_ulGetPositionPointWithBox(p_stStart, p_stMin, p_stMax);
    ubiU32 ulFace;

    if (ulStart == 0)
        return 0;
    if (ulStart & INT_fn_ulGetPositionPointWithBox(p_stEnd, p_stMin, p_stMax))
        return 0;

    for (ulFace = 0; ulFace < 6; ulFace++) {
        int lAxis = (int)(ulFace >> 1);
        MTH3D_tdstVector *p_stPlane = (ulFace & 1) ? p_stMax : p_stMin;
        MTH_tdxReal *a3_xHit = INT_M_a3_xCoords(p_stHit);
        MTH_tdxReal xT, xFirst = 0.0f;
        int lOther, lFirst = -1;
        ACP_tdxBool bInside = 1;

        if (!(ulStart & (1u << ulFace)))
            continue;
        xT = (INT_M_a3_xCoords(p_stPlane)[lAxis] - INT_M_a3_xCoords(p_stStart)[lAxis])
            / INT_M_a3_xCoords(p_stVector)[lAxis];
        *p_xT = xT;
        /* point d'impact : la première composante calculée avant toute écriture du point prend le paramètre en
         * registre, les suivantes le relisent
         * EN: hit point: the first component computed before any write of the point takes the parameter from the
         * register, the following ones reread it */
        for (lOther = 0; lOther < 3; lOther++) {
            if (lOther == lAxis) {
                a3_xHit[lOther] = INT_M_a3_xCoords(p_stPlane)[lAxis];
            } else {
                MTH_tdxReal xValue = R3_FMA(INT_M_a3_xCoords(p_stVector)[lOther], lOther == 0 ? xT : *p_xT,
                                            INT_M_a3_xCoords(p_stStart)[lOther]);
                a3_xHit[lOther] = xValue;
                if (lFirst < 0) {
                    lFirst = lOther;
                    xFirst = xValue;
                }
            }
        }
        /* l'impact doit être dans la face (bords compris) | EN: the hit must be within the face (edges included) */
        for (lOther = 0; lOther < 3 && bInside; lOther++) {
            MTH_tdxReal xValue;

            if (lOther == lAxis)
                continue;
            xValue = lOther == lFirst ? xFirst : a3_xHit[lOther];
            if (xValue < INT_M_a3_xCoords(p_stMin)[lOther] || xValue > INT_M_a3_xCoords(p_stMax)[lOther])
                bInside = 0;
        }
        if (bInside) {
            R3_CopyWord(&p_stNormal->xX, &INT_g_a6_stBoxFaceNormals[ulFace].xX);
            R3_CopyWord(&p_stNormal->xY, &INT_g_a6_stBoxFaceNormals[ulFace].xY);
            R3_CopyWord(&p_stNormal->xZ, &INT_g_a6_stBoxFaceNormals[ulFace].xZ);
            return 1;
        }
    }
    return 0;
}

/* 0x9a8f0 : premier impact du segment sur la sphère (t dans [0, 1]) : paramètre, point et normale
 * EN: first hit of the segment on the sphere (t in [0, 1]): parameter, point and normal */
ubiU8 INT_fn_bIntersectSegmentWithSphere(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                        MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius, MTH_tdxReal *p_xT,
                                        MTH3D_tdstVector *p_stHit, MTH3D_tdstVector *p_stNormal)
{
    MTH_tdxReal xT1, xT2, xT;
    ubiS16 wNbSolutions;

    if (!INT_fn_bFastRejectIntersectSegmentWithSphere(p_stStart, p_stVector, p_stCenter, xRadius))
        return 0;
    wNbSolutions = INT_fn_wSolveSegmentSphere(p_stStart, p_stVector, p_stCenter, xRadius, &xT1, &xT2);
    if (wNbSolutions == 2)
        xT = INT_fn_xSelect(xT1 - xT2, xT2, xT1);   /* la plus petite | EN: the smallest */
    else if (wNbSolutions == 1)
        xT = xT1;
    else
        return 0;
    if (xT < 0.0f || xT > 1.0f)
        return 0;
    *p_xT = xT;
    INT_fn_vPointOfSegment(p_stHit, p_stStart, p_stVector, xT);
    INT_fn_vSphereNormal(p_stNormal, p_stHit, p_stCenter, 1.0f / xRadius);
    return 1;
}

/* 0x9cf40 : impact de la demi-droite (t >= 0) sur la sphère : paramètre, point, normale ; *p_bFromInside vaut 1
 * si le début est dans la sphère (impact en sortie) ou s'il n'y a qu'une solution.
 * EN: hit of the ray (t >= 0) on the sphere: parameter, point, normal; *p_bFromInside is 1
 * if the start is inside the sphere (hit on exit) or if there is only one solution. */
ubiU8 INT_fn_bIntersectSemiAxeWithSphere(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                        MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius, ubiU8 *p_bFromInside,
                                        MTH_tdxReal *p_xT, MTH3D_tdstVector *p_stHit, MTH3D_tdstVector *p_stNormal)
{
    MTH_tdxReal xT1, xT2, xT;
    ubiS16 wNbSolutions;

    if (!INT_fn_bFastRejectIntersectSemiaxeWithSphere(p_stStart, p_stVector, p_stCenter, xRadius))
        return 0;
    wNbSolutions = INT_fn_wSolveSegmentSphere(p_stStart, p_stVector, p_stCenter, xRadius, &xT1, &xT2);
    if (wNbSolutions == 2) {
        xT = INT_fn_xSelect(xT1 - xT2, xT2, xT1);   /* entrée | EN: entry */
        *p_xT = xT;
        if (!(0.0f > xT)) {
            *p_bFromInside = 0;
        } else {
            xT = INT_fn_xSelect(xT2 - xT1, xT2, xT1); /* sortie | EN: exit */
            *p_xT = xT;
            if (0.0f > xT)
                return 0;
            *p_bFromInside = 1;
        }
    } else if (wNbSolutions == 1) {
        if (0.0f > xT1)
            return 0;
        *p_bFromInside = 1;
        *p_xT = xT1;
    } else {
        return 0;
    }
    INT_fn_vPointOfSegmentFromParam(p_stHit, p_stStart, p_stVector, p_xT);
    INT_fn_vSphereNormal(p_stNormal, p_stHit, p_stCenter, 1.0f / xRadius);
    return 1;
}

/* Sur un axe : les intervalles du segment et du cylindre (élargi du rayon) sont-ils disjoints ?
 * EN: On one axis: are the intervals of the segment and of the cylinder (widened by the radius) disjoint? */
static ACP_tdxBool INT_fn_bCylinderAxisDisjoint(MTH_tdxReal xStart, MTH_tdxReal xDir, MTH_tdxReal xBase,
                                                MTH_tdxReal xAxis, MTH_tdxReal xRadius)
{
    MTH_tdxReal xEnd = xStart + xDir;
    MTH_tdxReal xTop = xBase + xAxis;
    ACP_tdxBool bSegForward = xDir > 0.0f;
    ACP_tdxBool bAxisForward = xAxis > 0.0f;
    MTH_tdxReal xSegMin = bSegForward ? xStart : xEnd;
    MTH_tdxReal xSegMax = bSegForward ? xEnd : xStart;
    MTH_tdxReal xCylMax = bAxisForward ? xTop : xBase;
    MTH_tdxReal xCylMin = bAxisForward ? xBase : xTop;

    if (xCylMax + xRadius < xSegMin)
        return 1;
    return xSegMax < xCylMin - xRadius;
}

/* 0x9a0f0 : impact du segment sur le cylindre d'axe [base, base + axis] et de rayon r (surface latérale) :
 * paramètre, point d'impact, et projection de l'impact sur l'axe
 * EN: hit of the segment on the cylinder of axis [base, base + axis] and radius r (lateral surface):
 * parameter, hit point, and projection of the hit onto the axis */
ubiU8 INT_fn_bIntersectSegmentWithCylinder(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                          MTH3D_tdstVector *p_stBase, MTH3D_tdstVector *p_stAxis,
                                          MTH_tdxReal xRadius, MTH_tdxReal *p_xT, MTH3D_tdstVector *p_stHit,
                                          MTH3D_tdstVector *p_stPointOnAxis)
{
    MTH_tdxReal xPX, xPY, xPZ, xAxis2, xInvAxis2, xDotVA, xDotPA, xK;
    MTH_tdxReal xProjVX, xProjVY, xProjVZ;
    MTH_tdxReal xVX, xVY, xVZ, xQX, xQY, xQZ;
    MTH_tdxReal xT1, xT2, xU;
    ubiS16 wNbSolutions;

    if (INT_fn_bCylinderAxisDisjoint(p_stStart->xX, p_stVector->xX, p_stBase->xX, p_stAxis->xX, xRadius))
        return 0;
    if (INT_fn_bCylinderAxisDisjoint(p_stStart->xY, p_stVector->xY, p_stBase->xY, p_stAxis->xY, xRadius))
        return 0;
    if (INT_fn_bCylinderAxisDisjoint(p_stStart->xZ, p_stVector->xZ, p_stBase->xZ, p_stAxis->xZ, xRadius))
        return 0;

    /* début relativement à la base ; axe nul : pas de cylindre
     * EN: start relative to the base; zero axis: no cylinder */
    xPX = p_stStart->xX - p_stBase->xX;
    xPY = p_stStart->xY - p_stBase->xY;
    xPZ = p_stStart->xZ - p_stBase->xZ;
    xAxis2 = p_stAxis->xZ * p_stAxis->xZ + (p_stAxis->xX * p_stAxis->xX + p_stAxis->xY * p_stAxis->xY);
    if ((R3_FloatBits(xAxis2) & ~INT_C_ulSignBit) == 0)   /* ±0, testé sur les bits | EN: ±0, tested on the bits */
        return 0;
    xInvAxis2 = 1.0f / xAxis2;
    xDotVA = INT_fn_xDotProduct(p_stAxis, p_stVector);
    xDotPA = R3_FMA(p_stAxis->xZ, xPZ, R3_FMA(p_stAxis->xX, xPX, p_stAxis->xY * xPY));

    /* direction parallèle à l'axe : pas d'impact latéral | EN: direction parallel to the axis: no lateral hit */
    xK = xDotVA * xInvAxis2;
    xProjVX = xK * p_stAxis->xX;
    xProjVY = xK * p_stAxis->xY;
    xProjVZ = xK * p_stAxis->xZ;
    if (xProjVX == p_stVector->xX && xProjVY == p_stVector->xY && xProjVZ == p_stVector->xZ)
        return 0;

    /* composantes perpendiculaires à l'axe de la direction (V) et du début (Q)
     * EN: components perpendicular to the axis of the direction (V) and of the start (Q) */
    xK = xDotPA * xInvAxis2;
    xVY = xProjVY - p_stVector->xY;
    xVX = xProjVX - p_stVector->xX;
    xVZ = xProjVZ - p_stVector->xZ;
    xQY = xK * p_stAxis->xY - xPY;
    xQX = xK * p_stAxis->xX - xPX;
    xQZ = xK * p_stAxis->xZ - xPZ;
    {
        MTH_tdxReal xHalfB = R3_FMA(xVZ, xQZ, R3_FMA(xVX, xQX, xVY * xQY));
        MTH_tdxReal xC = (xQZ * xQZ + (xQX * xQX + xQY * xQY)) - xRadius * xRadius;
        MTH_tdxReal xA = xVZ * xVZ + (xVX * xVX + xVY * xVY);

        wNbSolutions = INT_fn_xTrinomeResolution(xA, xHalfB + xHalfB, xC, &xT1, &xT2);
    }
    if (wNbSolutions == 1) {
        if (xT1 < 0.0f || xT1 > 1.0f)
            return 0;
        *p_xT = xT1;
    } else if (wNbSolutions == 2) {
        MTH_tdxReal xT = INT_fn_xSelect(xT1 - xT2, xT2, xT1);

        *p_xT = xT;
        if (xT < 0.0f || xT > 1.0f)
            return 0;
    } else if (wNbSolutions == 0) {
        return 0;
    }
    /* nombre négatif de solutions ou au moins 3 : *p_xT est gardé tel quel (comme l'original)
     * EN: negative number of solutions or at least 3: *p_xT is kept as is (like the original) */

    INT_fn_vPointOfSegmentFromParam(p_stHit, p_stStart, p_stVector, p_xT);
    xU = xInvAxis2 * R3_FMA(xDotVA, *p_xT, xDotPA);
    if (xU < 0.0f || xU > 1.0f)
        return 0;
    INT_fn_vPointOfSegment(p_stPointOnAxis, p_stBase, p_stAxis, xU);
    return 1;
}

/* ======== Intersections avec les objets de collision (COL) et géométriques (GEO) ========
 * EN: ======== Intersections with collision (COL) and geometric (GEO) objects ======== */

/* Identifiants de collision qui excluent une face des tests de segment (bits 14 et 15, rôle supposé)
 * EN: Collision identifiers that exclude a face from segment tests (bits 14 and 15, assumed role) */
#define INT_C_xIdentifierIgnoredBySegments 0xC000
/* Direction du rayon de INT_fn_bGetInclusionPointInCollideObject (constante de la section de code)
 * EN: Ray direction of INT_fn_bGetInclusionPointInCollideObject (constant in the code section) */
#define INT_C_xRayDirectionZ 1.0f

/* Masque d'identifiants de collision des faces triangulaires retenues (0 : toutes)
 * EN: Mask of collision identifiers of the triangle faces retained (0: all) */
extern ubiU32 INT_g_ulFaceIdentifierMask;
/* Marqueurs « déjà testée » par face de l'octree (index : base de l'élément + face) et marqueur courant
 * EN: "Already tested" markers per octree face (index: element base + face) and current marker */
extern ubiS32 *COL_g_d_lOctreeFaceStamp;           /* src/col/globals.tsv */
extern ubiS32 COL_g_lOctreeFaceStamp;
/* Les douze arêtes d'une boîte : paires d'index dans les huit sommets de COL_fn_vMinMaxBox2VerticesBox
 * EN: The twelve edges of a box: index pairs into the eight vertices of COL_fn_vMinMaxBox2VerticesBox */
extern INT_tdstBoxEdge INT_g_a12_stBoxEdges[12];

/* Les trois sommets et la normale de la face xFace d'un élément « triangles indexés » d'un objet de collision,
 * et la constante du plan N.P + xD = 0
 * EN: The three vertices and the normal of face xFace of an "indexed triangles" element of a collision object,
 * and the constant of the plane N.P + xD = 0 */
typedef struct INT_tdstFace_ {
    MTH3D_tdstVector *p_stA, *p_stB, *p_stC, *p_stNormal;
    MTH_tdxReal xD;
} INT_tdstFace_;

static void INT_fn_vGetFace(INT_tdstFace_ *p_stFace, MTH3D_tdstVector *d_stPoints, COL_tdstTripledIndex *p_stTripled,
                            MTH3D_tdstVector *p_stNormal)
{
    p_stFace->p_stNormal = p_stNormal;
    p_stFace->p_stA = &d_stPoints[p_stTripled->a3_xIndex[0]];
    p_stFace->p_stB = &d_stPoints[p_stTripled->a3_xIndex[1]];
    p_stFace->p_stC = &d_stPoints[p_stTripled->a3_xIndex[2]];
    p_stFace->xD = INT_fn_xNegateBySignBit(INT_fn_xDotProduct(p_stNormal, p_stFace->p_stA));
}

static void INT_fn_vGetColFace(INT_tdstFace_ *p_stFace, COL_tdstCollideObject *p_stObj,
                               COL_tdstElementIndexedTriangles *p_stElem, ubiS16 xFace)
{
    COL_tdstTripledIndex *p_stTripled = (COL_tdstTripledIndex *)p_stElem->d_stListOfFacesTripled + xFace;
    MTH3D_tdstVector *p_stNormal = &p_stElem->d_stListOfFacesNormals[xFace];

    INT_fn_vGetFace(p_stFace, p_stObj->d_stListOfPoints, p_stTripled, p_stNormal);
}

/* Index d'élément ou de face dans la liste compacte d'une feuille d'octree : un octet (< 0x80), sinon deux
 * octets (poids fort sans le bit 7)
 * EN: Element or face index in the compact list of an octree leaf: one byte (< 0x80), otherwise two
 * bytes (high byte without bit 7) */
static ubiS16 INT_fn_xReadOctreeIndex(ubiU8 **p_p_ucList)
{
    ubiU8 *p_ucList = *p_p_ucList;
    ubiU8 ucFirst = p_ucList[0];

    if (ucFirst < 0x80) {
        *p_p_ucList = p_ucList + 1;
        return ucFirst;
    }
    *p_p_ucList = p_ucList + 2;
    return (ubiS16)(((ucFirst & 0x7F) << 8) | p_ucList[1]);
}

/* Case du marqueur « déjà testée » d'une face de l'octree
 * EN: Slot of the "already tested" marker of an octree face */
static ubiS32 *INT_fn_p_lOctreeFaceStamp(COL_tdstCollideObject *p_stObj, ubiS16 xElement, ubiS16 xFace)
{
    ubiU16 *d_uwElementBases = (ubiU16 *)((COL_tdstOctree *)p_stObj->p_stOctree)->d_xElementBasesTable;

    return &COL_g_d_lOctreeFaceStamp[xFace + d_uwElementBases[xElement]];
}

/* Faut-il ignorer ce matériau dans les tests de segment ? (identifiant de collision à bits exclus)
 * EN: Should this material be ignored in segment tests? (collision identifier with excluded bits) */
static ACP_tdxBool INT_fn_bMaterialIgnoredBySegments(GMT_tdstGameMaterial *hMaterial)
{
    GMT_tdstCollideMaterial *hCollide = GMT_fn_hGetCollideMaterial(hMaterial);

    if (hCollide == GMT_C_InvalidCollideMaterial)
        return 0;
    return (GMT_fn_hGetCollideMaterialIdentifier(hCollide) & INT_C_xIdentifierIgnoredBySegments) != 0;
}

/* Filtre des faces triangulaires de INT_fn_bIntersectSegmentWithFaceOfCollideObject : avec un masque global non
 * nul, l'élément doit avoir un matériau de collision dont l'identifiant y figure
 * EN: Filter of the triangle faces of INT_fn_bIntersectSegmentWithFaceOfCollideObject: with a non-zero global
 * mask, the element must have a collision material whose identifier is in it */
static ACP_tdxBool INT_fn_bTrianglesPassMask(COL_tdstCollideObject *p_stObj, ubiS16 xElement,
                                             GMT_tdstGameMaterial **p_hMaterial)
{
    GMT_tdstCollideMaterial *hCollide;
    GMT_tdxMask xIdentifier;

    if (INT_g_ulFaceIdentifierMask == 0)
        return 1;
    COL_vGetGameMaterialOfIndexedTriangles(p_stObj, xElement, p_hMaterial);
    if (*p_hMaterial == NULL)
        return 0;
    hCollide = GMT_fn_hGetCollideMaterial(*p_hMaterial);
    if (hCollide == GMT_C_InvalidCollideMaterial)
        return 0;
    xIdentifier = GMT_fn_hGetCollideMaterialIdentifier(hCollide);
    return (INT_g_ulFaceIdentifierMask & xIdentifier) != 0;
}

/* 0x9dc50 : le point est-il dans l'objet de collision ? Dans une sphère ou une boîte, ou à l'intérieur d'un
 * élément de triangles (nombre impair de faces traversées par la demi-droite verticale vers +Z… limitée à 1)
 * EN: is the point inside the collision object? Inside a sphere or a box, or inside a
 * triangle element (odd number of faces crossed by the vertical ray toward +Z… limited to 1) */
ubiU8 INT_fn_bGetInclusionPointInCollideObject(MTH3D_tdstVector *p_stPoint, COL_tdstCollideObject *p_stObj)
{
    MTH3D_tdstVector stRay = { 0.0f, 0.0f, INT_C_xRayDirectionZ };
    MTH3D_tdstVector stHit;
    MTH_tdxReal xT;
    ubiS16 xElement, xIndex;

    for (xElement = 0; xElement < p_stObj->xNbElements; xElement++) {
        switch (p_stObj->d_xListOfElementsTypes[xElement]) {
        case COL_C_xElementIndexedTriangles: {
            COL_tdstElementIndexedTriangles *p_stElem = p_stObj->d_stListOfElements[xElement];
            ubiS16 xNbCrossed = 0;

            for (xIndex = 0; xIndex < p_stElem->xNbFaces; xIndex++) {
                INT_tdstFace_ stFace;

                INT_fn_vGetColFace(&stFace, p_stObj, p_stElem, xIndex);
                if (INT_fn_bIntersectSegmentWithTriangle(p_stPoint, &stRay, stFace.p_stA, stFace.p_stB, stFace.p_stC,
                                                         stFace.p_stNormal, stFace.xD, &xT, &stHit))
                    xNbCrossed++;
            }
            if (xNbCrossed % 2 != 0)
                return 1;
            break;
        }
        case COL_C_xElementSpheres: {
            COL_tdstElementSpheres *p_stElem = p_stObj->d_stListOfElements[xElement];

            for (xIndex = 0; xIndex < p_stElem->xNbSpheres; xIndex++) {
                COL_tdstIndexedSphere *p_stSphere = &p_stElem->d_stListOfSpheres[xIndex];

                if (INT_fn_bGetInclusionPointInSphere(p_stPoint, &p_stObj->d_stListOfPoints[p_stSphere->xCenterPoint],
                                                      p_stSphere->xRadius))
                    return 1;
            }
            break;
        }
        case COL_C_xElementAlignedBoxes: {
            COL_tdstElementAlignedBoxes *p_stElem = p_stObj->d_stListOfElements[xElement];

            for (xIndex = 0; xIndex < p_stElem->xNbAlignedBoxes; xIndex++) {
                COL_tdstIndexedAlignedBox *p_stBox = &p_stElem->d_stListOfAlignedBoxes[xIndex];
                MTH3D_tdstVector *d_stPoints = p_stObj->d_stListOfPoints;

                if (INT_fn_bGetInclusionPointInBox(p_stPoint, &d_stPoints[p_stBox->xMinPoint],
                                                   &d_stPoints[p_stBox->xMaxPoint]))
                    return 1;
            }
            break;
        }
        default:
            break;
        }
    }
    return 0;
}

/* Une face (élément, face) d'un objet de collision touche-t-elle le segment ? (sans calcul d'impact)
 * EN: Does a face (element, face) of a collision object touch the segment? (without computing the hit) */
static ubiU8 INT_fn_bDetectSegmentWithColFace(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                              COL_tdstCollideObject *p_stObj, ubiS16 xElement, ubiS16 xFace)
{
    switch (p_stObj->d_xListOfElementsTypes[xElement]) {
    case COL_C_xElementIndexedTriangles: {
        COL_tdstElementIndexedTriangles *p_stElem = p_stObj->d_stListOfElements[xElement];
        INT_tdstFace_ stFace;

        if (INT_fn_bMaterialIgnoredBySegments(p_stElem->hMaterial))
            return 0;
        INT_fn_vGetColFace(&stFace, p_stObj, p_stElem, xFace);
        return INT_fn_bDetectIntersectSegmentWithTriangle(p_stStart, p_stVector, stFace.p_stA, stFace.p_stB,
                                                          stFace.p_stC, stFace.p_stNormal, stFace.xD);
    }
    case COL_C_xElementSpheres: {
        COL_tdstElementSpheres *p_stElem = p_stObj->d_stListOfElements[xElement];
        COL_tdstIndexedSphere *p_stSphere = &p_stElem->d_stListOfSpheres[xFace];

        if (INT_fn_bMaterialIgnoredBySegments(p_stSphere->hMaterial))
            return 0;
        return INT_fn_bDetectIntersectSegmentWithSphere(p_stStart, p_stVector,
                                                        &p_stObj->d_stListOfPoints[p_stSphere->xCenterPoint],
                                                        p_stSphere->xRadius);
    }
    case COL_C_xElementAlignedBoxes: {
        COL_tdstElementAlignedBoxes *p_stElem = p_stObj->d_stListOfElements[xElement];
        COL_tdstIndexedAlignedBox *p_stBox = &p_stElem->d_stListOfAlignedBoxes[xFace];
        MTH3D_tdstVector *d_stPoints;

        if (INT_fn_bMaterialIgnoredBySegments(p_stBox->hMaterial))
            return 0;
        d_stPoints = p_stObj->d_stListOfPoints;
        return INT_fn_bDetectIntersectSegmentWithBox(p_stStart, p_stVector, &d_stPoints[p_stBox->xMinPoint],
                                                     &d_stPoints[p_stBox->xMaxPoint], NULL);
    }
    default:
        return 0;
    }
}

/* 0x9df20 : le segment touche-t-il une face de l'objet de collision ? Sans octree : tous les éléments ; avec
 * octree : faces des feuilles traversées, chacune testée une seule fois (marqueurs)
 * EN: does the segment touch a face of the collision object? Without octree: all elements; with
 * octree: faces of the leaves crossed, each tested only once (markers) */
ubiU8 INT_fn_bDetectIntersectSegmentWithFaceOfCollideObject(MTH3D_tdstVector *p_stStart,
                                                            MTH3D_tdstVector *p_stVector,
                                                            COL_tdstCollideObject *p_stObj)
{
    COL_tdstOctreeNode *a_p_stNodes[COL_C_xOctreeMaxSelectedNodes];
    MTH_tdxReal a_xDistances[COL_C_xOctreeMaxSelectedNodes];
    ubiS16 xNbNodes, xNode, xElement, xIndex;

    if (p_stObj->p_stOctree == NULL) {
        for (xElement = 0; xElement < p_stObj->xNbElements; xElement++) {
            switch (p_stObj->d_xListOfElementsTypes[xElement]) {
            case COL_C_xElementIndexedTriangles: {
                COL_tdstElementIndexedTriangles *p_stElem = p_stObj->d_stListOfElements[xElement];

                /* matériau testé une fois pour tout l'élément | EN: material tested once for the whole element */
                if (INT_fn_bMaterialIgnoredBySegments(p_stElem->hMaterial))
                    break;
                for (xIndex = 0; xIndex < p_stElem->xNbFaces; xIndex++) {
                    INT_tdstFace_ stFace;

                    INT_fn_vGetColFace(&stFace, p_stObj, p_stElem, xIndex);
                    if (INT_fn_bDetectIntersectSegmentWithTriangle(p_stStart, p_stVector, stFace.p_stA, stFace.p_stB,
                                                                   stFace.p_stC, stFace.p_stNormal, stFace.xD))
                        return 1;
                }
                break;
            }
            case COL_C_xElementSpheres: {
                COL_tdstElementSpheres *p_stElem = p_stObj->d_stListOfElements[xElement];

                for (xIndex = 0; xIndex < p_stElem->xNbSpheres; xIndex++)
                    if (INT_fn_bDetectSegmentWithColFace(p_stStart, p_stVector, p_stObj, xElement, xIndex))
                        return 1;
                break;
            }
            case COL_C_xElementAlignedBoxes: {
                COL_tdstElementAlignedBoxes *p_stElem = p_stObj->d_stListOfElements[xElement];

                for (xIndex = 0; xIndex < p_stElem->xNbAlignedBoxes; xIndex++)
                    if (INT_fn_bDetectSegmentWithColFace(p_stStart, p_stVector, p_stObj, xElement, xIndex))
                        return 1;
                break;
            }
            default:
                break;
            }
        }
        return 0;
    }

    COL_fn_vExploreOctreeWithSegment(p_stObj->p_stOctree, p_stStart, p_stVector, a_p_stNodes, a_xDistances,
                                     &xNbNodes);
    COL_g_lOctreeFaceStamp++;
    for (xNode = 0; xNode < xNbNodes; xNode++) {
        ubiU8 *p_ucList = a_p_stNodes[xNode]->d_xFaceIndexList;
        ubiS16 xNbFaces = COL_M_xOctreeNbFaces(p_ucList);
        ubiU8 ucFace;   /* compteur sur 8 bits, comme l'original | EN: 8-bit counter, like the original */

        p_ucList += 2;
        for (ucFace = 0; ucFace < xNbFaces; ucFace++) {
            ubiS16 xFace;

            xElement = INT_fn_xReadOctreeIndex(&p_ucList);
            xFace = INT_fn_xReadOctreeIndex(&p_ucList);
            if (COL_g_lOctreeFaceStamp == *INT_fn_p_lOctreeFaceStamp(p_stObj, xElement, xFace))
                continue;
            if (INT_fn_bDetectSegmentWithColFace(p_stStart, p_stVector, p_stObj, xElement, xFace))
                return 1;
            *INT_fn_p_lOctreeFaceStamp(p_stObj, xElement, xFace) = COL_g_lOctreeFaceStamp;
        }
    }
    return 0;
}

/* Impact du segment sur la face (élément, face) d'un objet de collision ; s'il y en a un, il est ajouté à la
 * liste par INT_fn_vViewAndAddFaceElementInList (faces triangulaires filtrées par le masque). Tout est relu à
 * chaque face, comme dans le parcours de l'octree de l'original.
 * EN: Hit of the segment on face (element, face) of a collision object; if there is one, it is added to the
 * list by INT_fn_vViewAndAddFaceElementInList (triangle faces filtered by the mask). Everything is reread
 * at
 * each face, as in the original's octree traversal. */
static void INT_fn_vIntersectSegmentWithColFace(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stEnd,
                                                MTH3D_tdstVector *p_stVector, COL_tdstCollideObject *p_stObj,
                                                ubiS16 xElement, ubiS16 xFace, GMT_tdstGameMaterial **p_hMaterial,
                                                ubiS16 xMaxNb, ubiS16 *p_xNb, GLI_tdstDataOfElement *p_stData)
{
    MTH3D_tdstVector stHit, stNormal;
    MTH_tdxReal xT;
    ubiU8 bHit;

    switch (p_stObj->d_xListOfElementsTypes[xElement]) {
    case COL_C_xElementIndexedTriangles: {
        COL_tdstElementIndexedTriangles *p_stElem;
        INT_tdstFace_ stFace;

        if (!INT_fn_bTrianglesPassMask(p_stObj, xElement, p_hMaterial))
            return;
        p_stElem = p_stObj->d_stListOfElements[xElement];
        INT_fn_vGetColFace(&stFace, p_stObj, p_stElem, xFace);
        bHit = INT_fn_bIntersectSegmentWithTriangle(p_stStart, p_stVector, stFace.p_stA, stFace.p_stB, stFace.p_stC,
                                                    stFace.p_stNormal, stFace.xD, &xT, &stHit);
        break;
    }
    case COL_C_xElementSpheres: {
        COL_tdstElementSpheres *p_stElem = p_stObj->d_stListOfElements[xElement];
        COL_tdstIndexedSphere *p_stSphere = &p_stElem->d_stListOfSpheres[xFace];

        bHit = INT_fn_bIntersectSegmentWithSphere(p_stStart, p_stVector,
                                                  &p_stObj->d_stListOfPoints[p_stSphere->xCenterPoint],
                                                  p_stSphere->xRadius, &xT, &stHit, &stNormal);
        break;
    }
    case COL_C_xElementAlignedBoxes: {
        COL_tdstElementAlignedBoxes *p_stElem = p_stObj->d_stListOfElements[xElement];
        COL_tdstIndexedAlignedBox *p_stBox = &p_stElem->d_stListOfAlignedBoxes[xFace];
        MTH3D_tdstVector *d_stPoints = p_stObj->d_stListOfPoints;

        bHit = INT_fn_bIntersectSegmentWithBox(p_stStart, p_stEnd, p_stVector, &d_stPoints[p_stBox->xMinPoint],
                                               &d_stPoints[p_stBox->xMaxPoint], &xT, &stHit, &stNormal);
        break;
    }
    default:
        return;
    }
    if (bHit)
        INT_fn_vViewAndAddFaceElementInList(xMaxNb, p_xNb, p_stData, p_stStart, 0, &stHit, xElement, xFace);
}

/* 0x9e8d0 : impacts du segment [start, end] (direction vector) sur les faces de l'objet de collision, ajoutés à
 * la liste (au plus xMaxNb, nombre dans *p_xNb) ; vrai s'il y en a. Avec octree : faces des feuilles traversées,
 * chacune une seule fois.
 * EN: hits of segment [start, end] (direction vector) on the faces of the collision object, added to
 * the list (at most xMaxNb, count in *p_xNb); true if there are any. With octree: faces of the leaves
 * crossed, each only once. */
ubiU8 INT_fn_bIntersectSegmentWithFaceOfCollideObject(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stEnd,
                                                      MTH3D_tdstVector *p_stVector, COL_tdstCollideObject *p_stObj,
                                                      ubiS16 xMaxNb, ubiS16 *p_xNb,
                                                      GLI_tdstDataOfElement *p_stData)
{
    COL_tdstOctreeNode *a_p_stNodes[COL_C_xOctreeMaxSelectedNodes];
    MTH_tdxReal a_xDistances[COL_C_xOctreeMaxSelectedNodes];
    GMT_tdstGameMaterial *hMaterial = NULL;
    ubiS16 xNbNodes, xNode, xElement, xIndex;

    *p_xNb = 0;
    if (p_stObj->p_stOctree == NULL) {
        /* sans octree : l'élément est lu une fois, ses listes à chaque face
         * EN: without octree: the element is read once, its lists at each face */
        for (xElement = 0; xElement < p_stObj->xNbElements; xElement++) {
            MTH3D_tdstVector stHit, stNormal;
            MTH_tdxReal xT;

            switch (p_stObj->d_xListOfElementsTypes[xElement]) {
            case COL_C_xElementIndexedTriangles: {
                COL_tdstElementIndexedTriangles *p_stElem;

                if (!INT_fn_bTrianglesPassMask(p_stObj, xElement, &hMaterial))
                    break;
                p_stElem = p_stObj->d_stListOfElements[xElement];
                for (xIndex = 0; xIndex < p_stElem->xNbFaces; xIndex++) {
                    INT_tdstFace_ stFace;

                    INT_fn_vGetColFace(&stFace, p_stObj, p_stElem, xIndex);
                    if (INT_fn_bIntersectSegmentWithTriangle(p_stStart, p_stVector, stFace.p_stA, stFace.p_stB,
                                                             stFace.p_stC, stFace.p_stNormal, stFace.xD, &xT, &stHit))
                        INT_fn_vViewAndAddFaceElementInList(xMaxNb, p_xNb, p_stData, p_stStart, 0, &stHit, xElement,
                                                            xIndex);
                }
                break;
            }
            case COL_C_xElementSpheres: {
                COL_tdstElementSpheres *p_stElem = p_stObj->d_stListOfElements[xElement];

                for (xIndex = 0; xIndex < p_stElem->xNbSpheres; xIndex++) {
                    COL_tdstIndexedSphere *p_stSphere = &p_stElem->d_stListOfSpheres[xIndex];

                    if (INT_fn_bIntersectSegmentWithSphere(p_stStart, p_stVector,
                                                           &p_stObj->d_stListOfPoints[p_stSphere->xCenterPoint],
                                                           p_stSphere->xRadius, &xT, &stHit, &stNormal))
                        INT_fn_vViewAndAddFaceElementInList(xMaxNb, p_xNb, p_stData, p_stStart, 0, &stHit, xElement,
                                                            xIndex);
                }
                break;
            }
            case COL_C_xElementAlignedBoxes: {
                COL_tdstElementAlignedBoxes *p_stElem = p_stObj->d_stListOfElements[xElement];

                for (xIndex = 0; xIndex < p_stElem->xNbAlignedBoxes; xIndex++) {
                    COL_tdstIndexedAlignedBox *p_stBox = &p_stElem->d_stListOfAlignedBoxes[xIndex];
                    MTH3D_tdstVector *d_stPoints = p_stObj->d_stListOfPoints;

                    if (INT_fn_bIntersectSegmentWithBox(p_stStart, p_stEnd, p_stVector, &d_stPoints[p_stBox->xMinPoint],
                                                        &d_stPoints[p_stBox->xMaxPoint], &xT, &stHit, &stNormal))
                        INT_fn_vViewAndAddFaceElementInList(xMaxNb, p_xNb, p_stData, p_stStart, 0, &stHit, xElement,
                                                            xIndex);
                }
                break;
            }
            default:
                break;
            }
        }
        return *p_xNb > 0;
    }

    COL_fn_vExploreOctreeWithSegment(p_stObj->p_stOctree, p_stStart, p_stVector, a_p_stNodes, a_xDistances,
                                     &xNbNodes);
    COL_g_lOctreeFaceStamp++;
    for (xNode = 0; xNode < xNbNodes; xNode++) {
        ubiU8 *p_ucList = a_p_stNodes[xNode]->d_xFaceIndexList;
        ubiS16 xNbFaces = COL_M_xOctreeNbFaces(p_ucList);

        p_ucList += 2;
        for (xIndex = 0; xIndex < xNbFaces; xIndex++) {
            ubiS16 xFace;

            xElement = INT_fn_xReadOctreeIndex(&p_ucList);
            xFace = INT_fn_xReadOctreeIndex(&p_ucList);
            if (COL_g_lOctreeFaceStamp == *INT_fn_p_lOctreeFaceStamp(p_stObj, xElement, xFace))
                continue;
            INT_fn_vIntersectSegmentWithColFace(p_stStart, p_stEnd, p_stVector, p_stObj, xElement, xFace, &hMaterial,
                                                xMaxNb, p_xNb, p_stData);
            *INT_fn_p_lOctreeFaceStamp(p_stObj, xElement, xFace) = COL_g_lOctreeFaceStamp;
        }
    }
    return *p_xNb > 0;
}

/* 0x9e550 : impacts du segment [start, end] (direction vector) sur les faces de l'objet géométrique, ajoutés à la
 * liste (au plus xMaxNb, nombre dans *p_xNb) ; vrai s'il y en a
 * EN: hits of segment [start, end] (direction vector) on the faces of the geometric object, added to the
 * list (at most xMaxNb, count in *p_xNb); true if there are any */
ubiU8 INT_fn_bIntersectSegmentWithFaceOfGeometricObject(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stEnd,
                                                        MTH3D_tdstVector *p_stVector, GEO_tdstGeometricObject *p_stObj,
                                                        ubiS16 xMaxNb, ubiS16 *p_xNb, GLI_tdstDataOfElement *p_stData)
{
    MTH3D_tdstVector stHit, stNormal;
    MTH_tdxReal xT;
    ubiS16 xElement, xIndex;

    *p_xNb = 0;
    for (xElement = 0; xElement < p_stObj->xNbElements; xElement++) {
        switch (p_stObj->d_xListOfElementsTypes[xElement]) {
        case GEO_C_xElementIndexedTriangles: {
            GEO_tdstElementIndexedTriangles *p_stElem = p_stObj->d_stListOfElements[xElement];

            for (xIndex = 0; xIndex < p_stElem->xNbFaces; xIndex++) {
                INT_tdstFace_ stFace;

                INT_fn_vGetFace(&stFace, p_stObj->d_stListOfPoints,
                                (COL_tdstTripledIndex *)&p_stElem->d_stListOfFacesTripled[xIndex],
                                &p_stElem->d_stListOfFacesNormals[xIndex]);
                if (INT_fn_bIntersectSegmentWithTriangle(p_stStart, p_stVector, stFace.p_stA, stFace.p_stB,
                                                         stFace.p_stC, stFace.p_stNormal, stFace.xD, &xT, &stHit))
                    INT_fn_vViewAndAddFaceElementInList(xMaxNb, p_xNb, p_stData, p_stStart, 0, &stHit, xElement,
                                                        xIndex);
            }
            break;
        }
        case INT_C_xGeoElementSpheres: {
            INT_tdstGeoElementSpheres *p_stElem = p_stObj->d_stListOfElements[xElement];

            for (xIndex = 0; xIndex < p_stElem->xNbSpheres; xIndex++) {
                GEO_tdstIndexedSphere *p_stSphere = &p_stElem->d_stListOfSpheres[xIndex];

                if (INT_fn_bIntersectSegmentWithSphere(p_stStart, p_stVector,
                                                       &p_stObj->d_stListOfPoints[p_stSphere->xCenterPoint],
                                                       p_stSphere->xRadius, &xT, &stHit, &stNormal))
                    INT_fn_vViewAndAddFaceElementInList(xMaxNb, p_xNb, p_stData, p_stStart, 0, &stHit, xElement,
                                                        xIndex);
            }
            break;
        }
        case INT_C_xGeoElementAlignedBoxes: {
            INT_tdstGeoElementAlignedBoxes *p_stElem = p_stObj->d_stListOfElements[xElement];

            for (xIndex = 0; xIndex < p_stElem->xNbAlignedBoxes; xIndex++) {
                INT_tdstGeoIndexedAlignedBox *p_stBox = &p_stElem->d_stListOfAlignedBoxes[xIndex];
                MTH3D_tdstVector *d_stPoints = p_stObj->d_stListOfPoints;

                if (INT_fn_bIntersectSegmentWithBox(p_stStart, p_stEnd, p_stVector, &d_stPoints[p_stBox->xMinPoint],
                                                    &d_stPoints[p_stBox->xMaxPoint], &xT, &stHit, &stNormal))
                    INT_fn_vViewAndAddFaceElementInList(xMaxNb, p_xNb, p_stData, p_stStart, 0, &stHit, xElement,
                                                        xIndex);
            }
            break;
        }
        default:
            break;
        }
    }
    return *p_xNb > 0;
}

/* Une arête de la boîte [min2, max2] (sommets a8_stCorners, déjà dans le repère de la boîte 1) traverse-t-elle
 * la boîte [min1, max1] ? Les douze arêtes sont essayées.
 * EN: Does an edge of box [min2, max2] (vertices a8_stCorners, already in box 1's frame) cross
 * box [min1, max1]? All twelve edges are tried. */
static ACP_tdxBool INT_fn_bBoxEdgesCrossBox(MTH3D_tdstVector *a8_stCorners, MTH3D_tdstVector *p_stMin,
                                            MTH3D_tdstVector *p_stMax)
{
    ubiS16 xEdge;

    for (xEdge = 0; xEdge < 12; xEdge++) {
        MTH3D_tdstVector *p_stFrom = &a8_stCorners[INT_g_a12_stBoxEdges[xEdge].xFrom];
        MTH3D_tdstVector *p_stTo = &a8_stCorners[INT_g_a12_stBoxEdges[xEdge].xTo];
        MTH3D_tdstVector stEdge;

        stEdge.xX = p_stTo->xX - p_stFrom->xX;
        stEdge.xY = p_stTo->xY - p_stFrom->xY;
        stEdge.xZ = p_stTo->xZ - p_stFrom->xZ;
        if (INT_fn_bDetectIntersectSegmentWithBox(p_stFrom, &stEdge, p_stMin, p_stMax, NULL))
            return 1;
    }
    return 0;
}

/* Les huit sommets de la boîte [min, max], passés dans un autre repère
 * EN: The eight vertices of box [min, max], transformed into another reference frame */
static void INT_fn_vTransformBoxCorners(MTH3D_tdstVector *a8_stDst, MAT_tdstTransformation *p_stTransform,
                                        MTH3D_tdstVector *p_stMin, MTH3D_tdstVector *p_stMax)
{
    MTH3D_tdstVector a8_stCorners[8];
    ubiS16 xCorner;

    COL_fn_vMinMaxBox2VerticesBox(a8_stCorners, p_stMin, p_stMax);
    for (xCorner = 0; xCorner < 8; xCorner++)
        MAT_fn_vApplyOnVertex(&a8_stDst[xCorner], p_stTransform, &a8_stCorners[xCorner]);
}

/* 0x9d490 : deux objets de collision (placés par leurs transformations) se touchent-ils par leurs sphères et
 * boîtes alignées ? Matériaux des deux primitives en contact dans *p_hMaterial1 et *p_hMaterial2. Les rayons
 * sont multipliés par la plus grande échelle de chaque transformation.
 * EN: do two collision objects (placed by their transforms) touch by their spheres and
 * aligned boxes? Materials of the two primitives in contact in *p_hMaterial1 and *p_hMaterial2. Radii
 * are multiplied by the largest scale of each transform. */
ubiU8 INT_fn_bDetectIntersectGeomObjWithGeomObj(COL_tdstCollideObject *p_stObj1, MAT_tdstTransformation *p_stMatrix1,
                                               COL_tdstCollideObject *p_stObj2, MAT_tdstTransformation *p_stMatrix2,
                                               GMT_tdstGameMaterial **p_hMaterial1,
                                               GMT_tdstGameMaterial **p_hMaterial2)
{
    MAT_tdstTransformation stInvMatrix2, stObj1InObj2, stObj2InObj1;
    MTH_tdxReal xScale1 = MAT_fn_xGetMaxScale(p_stMatrix1);
    MTH_tdxReal xScale2 = MAT_fn_xGetMaxScale(p_stMatrix2);
    ubiS16 xElement1, xIndex1, xElement2, xIndex2;

    for (xElement1 = 0; xElement1 < p_stObj1->xNbElements; xElement1++) {
        switch (p_stObj1->d_xListOfElementsTypes[xElement1]) {
        case COL_C_xElementSpheres: {
            COL_tdstElementSpheres *p_stElem1 = p_stObj1->d_stListOfElements[xElement1];

            for (xIndex1 = 0; xIndex1 < p_stElem1->xNbSpheres; xIndex1++) {
                COL_tdstIndexedSphere *p_stSphere1 = &p_stElem1->d_stListOfSpheres[xIndex1];
                MTH3D_tdstVector stCenter1;

                MAT_fn_vApplyOnVertex(&stCenter1, p_stMatrix1, &p_stObj1->d_stListOfPoints[p_stSphere1->xCenterPoint]);
                for (xElement2 = 0; xElement2 < p_stObj2->xNbElements; xElement2++) {
                    switch (p_stObj2->d_xListOfElementsTypes[xElement2]) {
                    case COL_C_xElementSpheres: {
                        /* sphère contre sphère, dans le monde | EN: sphere against sphere, in the world */
                        COL_tdstElementSpheres *p_stElem2 = p_stObj2->d_stListOfElements[xElement2];

                        for (xIndex2 = 0; xIndex2 < p_stElem2->xNbSpheres; xIndex2++) {
                            COL_tdstIndexedSphere *p_stSphere2 = &p_stElem2->d_stListOfSpheres[xIndex2];
                            MTH3D_tdstVector stCenter2;

                            MAT_fn_vApplyOnVertex(&stCenter2, p_stMatrix2,
                                                  &p_stObj2->d_stListOfPoints[p_stSphere2->xCenterPoint]);
                            if (INT_fn_bIntersectSphereWithSphere(&stCenter1, p_stSphere1->xRadius * xScale1, &stCenter2,
                                                                  p_stSphere2->xRadius * xScale2)) {
                                *p_hMaterial1 = p_stSphere1->hMaterial;
                                *p_hMaterial2 = p_stSphere2->hMaterial;
                                return 1;
                            }
                        }
                        break;
                    }
                    case COL_C_xElementAlignedBoxes: {
                        /* sphère contre boîte, dans le repère de l'objet 2
                         * EN: sphere against box, in object 2's frame */
                        COL_tdstElementAlignedBoxes *p_stElem2;
                        MTH3D_tdstVector stCenter1In2;

                        MAT_fn_vInvert(&stInvMatrix2, p_stMatrix2);
                        MAT_fn_vCompose(&stObj1InObj2, &stInvMatrix2, p_stMatrix1);
                        MAT_fn_vApplyOnVertex(&stCenter1In2, &stObj1InObj2,
                                              &p_stObj1->d_stListOfPoints[p_stSphere1->xCenterPoint]);
                        p_stElem2 = p_stObj2->d_stListOfElements[xElement2];
                        for (xIndex2 = 0; xIndex2 < p_stElem2->xNbAlignedBoxes; xIndex2++) {
                            MTH_tdxReal xRadius = p_stSphere1->xRadius * xScale1 / xScale2;
                            COL_tdstIndexedAlignedBox *p_stBox2 = &p_stElem2->d_stListOfAlignedBoxes[xIndex2];
                            MTH3D_tdstVector *d_stPoints2 = p_stObj2->d_stListOfPoints;

                            if (INT_fn_bIntersectSphereWithBox(&stCenter1In2, xRadius, &d_stPoints2[p_stBox2->xMinPoint],
                                                               &d_stPoints2[p_stBox2->xMaxPoint])) {
                                *p_hMaterial1 = p_stSphere1->hMaterial;
                                *p_hMaterial2 = p_stBox2->hMaterial;
                                return 1;
                            }
                        }
                        break;
                    }
                    default:
                        break;
                    }
                }
            }
            break;
        }
        case COL_C_xElementAlignedBoxes: {
            COL_tdstElementAlignedBoxes *p_stElem1;

            MAT_fn_vInvert(&stInvMatrix2, p_stMatrix2);
            MAT_fn_vCompose(&stObj1InObj2, &stInvMatrix2, p_stMatrix1);
            MAT_fn_vInvert(&stObj2InObj1, &stObj1InObj2);
            p_stElem1 = p_stObj1->d_stListOfElements[xElement1];
            for (xIndex1 = 0; xIndex1 < p_stElem1->xNbAlignedBoxes; xIndex1++) {
                COL_tdstIndexedAlignedBox *p_stBox1 = &p_stElem1->d_stListOfAlignedBoxes[xIndex1];

                for (xElement2 = 0; xElement2 < p_stObj2->xNbElements; xElement2++) {
                    switch (p_stObj2->d_xListOfElementsTypes[xElement2]) {
                    case COL_C_xElementSpheres: {
                        /* boîte contre sphère, dans le repère de l'objet 1
                         * EN: box against sphere, in object 1's frame */
                        COL_tdstElementSpheres *p_stElem2 = p_stObj2->d_stListOfElements[xElement2];

                        for (xIndex2 = 0; xIndex2 < p_stElem2->xNbSpheres; xIndex2++) {
                            COL_tdstIndexedSphere *p_stSphere2 = &p_stElem2->d_stListOfSpheres[xIndex2];
                            MTH3D_tdstVector stCenter2In1, *d_stPoints1;
                            MTH_tdxReal xRadius;

                            MAT_fn_vApplyOnVertex(&stCenter2In1, &stObj2InObj1,
                                                  &p_stObj2->d_stListOfPoints[p_stSphere2->xCenterPoint]);
                            xRadius = p_stSphere2->xRadius * xScale2 / xScale1;
                            d_stPoints1 = p_stObj1->d_stListOfPoints;
                            if (INT_fn_bIntersectSphereWithBox(&stCenter2In1, xRadius, &d_stPoints1[p_stBox1->xMinPoint],
                                                               &d_stPoints1[p_stBox1->xMaxPoint])) {
                                *p_hMaterial1 = p_stBox1->hMaterial;
                                *p_hMaterial2 = p_stSphere2->hMaterial;
                                return 1;
                            }
                        }
                        break;
                    }
                    case COL_C_xElementAlignedBoxes: {
                        /* boîte contre boîte : les arêtes de chacune contre l'autre, chacune dans son repère
                         * EN: box against box: the edges of each against the other, each in its own frame */
                        COL_tdstElementAlignedBoxes *p_stElem2 = p_stObj2->d_stListOfElements[xElement2];

                        for (xIndex2 = 0; xIndex2 < p_stElem2->xNbAlignedBoxes; xIndex2++) {
                            COL_tdstIndexedAlignedBox *p_stBox2 = &p_stElem2->d_stListOfAlignedBoxes[xIndex2];
                            MTH3D_tdstVector a8_stCorners[8];

                            INT_fn_vTransformBoxCorners(a8_stCorners, &stObj2InObj1,
                                                        &p_stObj2->d_stListOfPoints[p_stBox2->xMinPoint],
                                                        &p_stObj2->d_stListOfPoints[p_stBox2->xMaxPoint]);
                            if (INT_fn_bBoxEdgesCrossBox(a8_stCorners, &p_stObj1->d_stListOfPoints[p_stBox1->xMinPoint],
                                                         &p_stObj1->d_stListOfPoints[p_stBox1->xMaxPoint])) {
                                *p_hMaterial1 = p_stBox1->hMaterial;
                                *p_hMaterial2 = p_stBox2->hMaterial;
                                return 1;
                            }
                            INT_fn_vTransformBoxCorners(a8_stCorners, &stObj1InObj2,
                                                        &p_stObj1->d_stListOfPoints[p_stBox1->xMinPoint],
                                                        &p_stObj1->d_stListOfPoints[p_stBox1->xMaxPoint]);
                            if (INT_fn_bBoxEdgesCrossBox(a8_stCorners, &p_stObj2->d_stListOfPoints[p_stBox2->xMinPoint],
                                                         &p_stObj2->d_stListOfPoints[p_stBox2->xMaxPoint])) {
                                *p_hMaterial1 = p_stBox1->hMaterial;
                                *p_hMaterial2 = p_stBox2->hMaterial;
                                return 1;
                            }
                        }
                        break;
                    }
                    default:
                        break;
                    }
                }
            }
            break;
        }
        default:
            break;
        }
    }
    return 0;
}

/* ---- vague 4 ---- | EN: ---- wave 4 ---- */

#define INT_C_xFour 4.0f

/* Entrée d'une liste d'intersections triée par distance (le type GLI_tdstDataOfElement des noms décorés
 * désigne en fait ce tableau ; disposition d'après INT_fn_vViewAndAddFaceElementInList)
 * EN: Entry of an intersection list sorted by distance (the type GLI_tdstDataOfElement of the decorated names
 * actually designates this array; layout from INT_fn_vViewAndAddFaceElementInList) */
typedef struct INT_tdstIntersection {
    MTH3D_tdstVector stPoint;     /* +0x00 point d'intersection | EN: +0x00 intersection point */
    MTH_tdxReal xDistance;        /* +0x0c distance au point de départ (clé du tri)
                                   * EN: +0x0c distance to the start point (sort key) */
    ubiS16 xElement;              /* +0x10 élément (supposé) | EN: +0x10 element (assumed) */
    ubiS16 xFace;                 /* +0x12 face (supposé) | EN: +0x12 face (assumed) */
    ubiU8 aUnknown14[4];
} INT_tdstIntersection;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(INT_tdstIntersection) == 24, "INT_tdstIntersection");
#endif

/* 0x99f10 : distance du point *p_stPoint à la droite (origine *p_stOrigin, direction *p_stDir) ; *p_xT reçoit
 * le paramètre de la projection et *p_stProj la projection. Direction nulle : projection = origine.
 * EN: distance from point *p_stPoint to the line (origin *p_stOrigin, direction *p_stDir); *p_xT receives
 * the projection parameter and *p_stProj the projection. Zero direction: projection = origin. */
MTH_tdxReal INT_fn_xDistancePointToLine(MTH3D_tdstVector *p_stPoint, MTH3D_tdstVector *p_stOrigin,
                                        MTH3D_tdstVector *p_stDir, MTH_tdxReal *p_xT, MTH3D_tdstVector *p_stProj)
{
    MTH_tdxReal xT, xDX, xDY, xDZ, xOX, xOY, xOZ;

    if (p_stDir->xX == 0.0f && p_stDir->xY == 0.0f && p_stDir->xZ == 0.0f) {
        *p_xT = 0.0f;
        R3_CopyWord(&p_stProj->xX, &p_stOrigin->xX);
        R3_CopyWord(&p_stProj->xY, &p_stOrigin->xY);
        R3_CopyWord(&p_stProj->xZ, &p_stOrigin->xZ);
    } else {
        xT = R3_FMA(p_stDir->xZ, p_stPoint->xZ - p_stOrigin->xZ,
                    R3_FMA(p_stDir->xX, p_stPoint->xX - p_stOrigin->xX,
                           p_stDir->xY * (p_stPoint->xY - p_stOrigin->xY)))
             / (p_stDir->xZ * p_stDir->xZ + (p_stDir->xX * p_stDir->xX + p_stDir->xY * p_stDir->xY));
        *p_xT = xT;
        /* relu après chaque écriture, comme l'original | EN: reread after each write, like the original */
        xDX = p_stDir->xX, xOX = p_stOrigin->xX, xDY = p_stDir->xY, xDZ = p_stDir->xZ;
        xOY = p_stOrigin->xY, xOZ = p_stOrigin->xZ;
        p_stProj->xX = R3_FMA(xT, xDX, xOX);
        p_stProj->xY = R3_FMA(*p_xT, xDY, xOY);
        p_stProj->xZ = R3_FMA(*p_xT, xDZ, xOZ);
    }
    xDY = p_stProj->xY - p_stPoint->xY;
    xDX = p_stProj->xX - p_stPoint->xX;
    xDZ = p_stProj->xZ - p_stPoint->xZ;
    return (MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY)));
}

/* 0x9cd30 : racines réelles de a x² + b x + c ; renvoie leur nombre (0, 1 ou 2). a nul : -c / b (si b non
 * nul). Discriminant nul : racine double -b / 2a ; NaN : 0.
 * EN: real roots of a x² + b x + c; returns their number (0, 1 or 2). a zero: -c / b (if b
 * non-zero). Zero discriminant: double root -b / 2a; NaN: 0. */
ubiS16 INT_fn_xTrinomeResolution(MTH_tdxReal xA, MTH_tdxReal xB, MTH_tdxReal xC, MTH_tdxReal *p_xRoot1,
                                 MTH_tdxReal *p_xRoot2)
{
    MTH_tdxReal xDelta, xRoot, xInv;

    if (xA == 0.0f) {
        if (xB == 0.0f)
            return 0;
        *p_xRoot1 = -(xC / xB);
        return 1;
    }
    xDelta = -R3_FMS(INT_C_xFour, xA * xC, xB * xB);
    if (xDelta > 0.0f) {
        xRoot = (MTH_tdxReal)sqrt((double)xDelta);
        xInv = 1.0f / (xA + xA);
        *p_xRoot1 = xInv * (-xB + xRoot);
        *p_xRoot2 = xInv * (-xB - xRoot);
        return 2;
    }
    if (xDelta < 0.0f || !(xDelta == 0.0f))
        return 0;
    *p_xRoot1 = -(xB / (xA + xA));
    return 1;
}

/* 0x9f020 : insère le point *p_stPoint dans la liste d'intersections triée par distance croissante à
 * *p_stStart (au plus xMaxNb entrées ; les plus lointaines sont perdues). Rien si bAlreadyFound.
 * EN: inserts point *p_stPoint into the intersection list sorted by increasing distance from
 * *p_stStart (at most xMaxNb entries; the farthest ones are lost). Nothing if bAlreadyFound. */
void INT_fn_vViewAndAddFaceElementInList(ubiS16 xMaxNb, ubiS16 *p_xNb, GLI_tdstDataOfElement *p_stData,
                                         MTH3D_tdstVector *p_stStart, ubiU8 bAlreadyFound,
                                         MTH3D_tdstVector *p_stPoint, ubiS16 xElement, ubiS16 xFace)
{
    INT_tdstIntersection *a_stList = (INT_tdstIntersection *)p_stData;
    MTH_tdxReal xDX, xDY, xDZ, xDist;
    ubiS16 i;

    if (bAlreadyFound)
        return;
    xDY = p_stPoint->xY - p_stStart->xY;
    xDX = p_stPoint->xX - p_stStart->xX;
    xDZ = p_stPoint->xZ - p_stStart->xZ;
    xDist = (MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY)));
    for (i = *p_xNb; i > 0 && xDist < a_stList[i - 1].xDistance; i--) {
        if (i < xMaxNb)
            R3_MemMove(&a_stList[i], &a_stList[i - 1], sizeof(INT_tdstIntersection));
    }
    if (i < xMaxNb) {
        R3_CopyWord(&a_stList[i].stPoint.xX, &p_stPoint->xX);
        R3_CopyWord(&a_stList[i].stPoint.xY, &p_stPoint->xY);
        R3_CopyWord(&a_stList[i].stPoint.xZ, &p_stPoint->xZ);
        a_stList[i].xDistance = xDist;
        a_stList[i].xElement = xElement;
        a_stList[i].xFace = xFace;
        if (*p_xNb < xMaxNb)
            (*p_xNb)++;
    }
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
INT_tdstBoxEdge INT_g_a12_stBoxEdges[12] = {{0, 4}, {1, 5}, {2, 6}, {3, 7}, {0, 2}, {1, 3}, {4, 6}, {5, 7}, {0, 1}, {2, 3}, {4, 5}, {6, 7}};   /* données+0xf900 */
MTH3D_tdstVector INT_g_a6_stBoxFaceNormals[6] = {{-0x1.0000000000000p+0f}, {0x1.0000000000000p+0f}, {0, -0x1.0000000000000p+0f}, {0, 0x1.0000000000000p+0f}, {0, 0, -0x1.0000000000000p+0f}, {0, 0, 0x1.0000000000000p+0f}};   /* données+0xf8b8 */
ubiU32 INT_g_ulFaceIdentifierMask;   /* données+0x185d94 */
#endif /* R3_NATIVE */
