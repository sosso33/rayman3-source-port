/*
 * geometrie.c — aides géométriques de l'IA : angles de direction, distances entre persos et points de passage,
 * rotations de vecteurs.
 * EN: geometrie.c — geometric helpers of the AI: direction angles, distances between characters and waypoints,
 * vector rotations.
 */
#include "ai_interp.h"
#include "../platform/r3_port.h"
#include "../wp/wp_types.h"

#define AI_C_xPi 3.1415927410125732f
#define AI_C_xHalfPi 1.5707963705062866f
#define AI_C_x2Pi 6.2831854820251465f
#define AI_C_xFloatMin 1.1754950514715197e-38f  /* plus petit réel normalisé | EN: smallest normalized float */

void MAT_fn_vGetRotationVectors(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stX, MTH3D_tdstVector *p_stY,
                                MTH3D_tdstVector *p_stZ);
void WP_fnv_WayPoint_ComputeLocation(WP_tdstWayPoint *p_stWayPoint, MTH3D_tdstVector *p_stLocation);

#define AI_M_p_stGlobalPosition(hSO) \
    ((MTH3D_tdstVector *)&((MAT_tdstTransformation *)(hSO)->hGlobalMatrix)->stTransformMatrix.stCol_3)

/* Norme d'une différence, calculée comme l'original : z² + (x² + y²) en simple précision, racine double
 * EN: Magnitude of a difference, computed like the original: z² + (x² + y²) in single precision, double root */
static MTH_tdxReal fn_xNorm(MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ)
{
    return (MTH_tdxReal)sqrt(xZ * xZ + (xX * xX + xY * xY));
}

/* 0x73ac0 — angle (0 à 2π) de la direction (x, y) du vecteur, décalé d'un quart de tour
 * EN: angle (0 to 2π) of the (x, y) direction of the vector, offset by a quarter turn */
MTH_tdxReal fn_xComputeDirectionAngle(MTH3D_tdstVector *p_stVector)
{
    MTH_tdxReal xX = p_stVector->xX, xY = p_stVector->xY;
    MTH_tdxReal xAngle;

    if (xX != 0.0f)
        xAngle = (MTH_tdxReal)atan(xY / xX);
    else if (xY < 0.0f)
        xAngle = -AI_C_xHalfPi;
    else
        xAngle = AI_C_xHalfPi;
    if (xX < 0.0f)
        xAngle += AI_C_xPi;
    if (xAngle < 0.0f)
        xAngle += AI_C_x2Pi;
    xAngle += AI_C_xHalfPi;
    if (xAngle > AI_C_x2Pi)
        xAngle -= AI_C_x2Pi;
    return xAngle;
}

/* 0x185460 — angle du perso autour de Z (supposé). Le test d'origine « x > ε » puis « x < ε » sur la même
 * comparaison est toujours faux : le calcul par arc tangente n'est jamais fait, et le résultat ne vaut que ±π/2
 * selon le signe de la composante y du premier axe du repère.
 * EN: angle of the character around Z (assumed). The original test "x > ε" then "x < ε" on the same comparison
 * is always false: the arctangent computation is never done, and the result is only ±π/2 depending on the
 * sign of the y component of the frame's first axis. */
MTH_tdxReal fn_xComputeAngleOfPerso(HIE_tdstSuperObject *hSO)
{
    MTH3D_tdstVector stX, stY, stZ;

    MAT_fn_vGetRotationVectors((MAT_tdstTransformation *)hSO->hLocalMatrix, &stX, &stY, &stZ);
    if (stX.xY < 0.0f)
        return -AI_C_xHalfPi;
    return AI_C_xHalfPi;
}

/* 0x73e40 — distance entre le perso et un point de passage | EN: distance between the character and a waypoint */
MTH_tdxReal fn_xDistanceBetweenPersoAndWP(HIE_tdstSuperObject *hSO, WP_tdstWayPoint *p_stWayPoint)
{
    MTH3D_tdstVector stPos = *AI_M_p_stGlobalPosition(hSO);
    MTH3D_tdstVector stLocation;

    WP_fnv_WayPoint_ComputeLocation(p_stWayPoint, &stLocation);
    return fn_xNorm(stPos.xX - stLocation.xX, stPos.xY - stLocation.xY, stPos.xZ - stLocation.xZ);
}

#define AI_C_ucDistanceUseCollideCenter 0x80   /* positions : centres des volumes de collision s'il y en a
                                                * EN: positions: centers of the collision volumes if there are any */
#define AI_C_ucDistanceAxesMask 0x07           /* axes pris en compte : X 1, Y 2, Z 4 ; 7 : distance globale
                                                * EN: axes taken into account: X 1, Y 2, Z 4; 7: overall distance */

void MAT_fn_vApplyOnVector(MTH3D_tdstVector *p_stDst, MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stSrc);

/* Position d'un perso pour fn_xExtendedDistanceBetweenPerso
 * EN: Position of a character for fn_xExtendedDistanceBetweenPerso */
static void fn_vGetDistancePosition(HIE_tdstSuperObject *hSO, ubiU8 bCollideCenter, MTH3D_tdstVector *p_stPos)
{
    if (bCollideCenter && hSO->hCollideBoundingVolume != NULL)
        MAT_fn_vApplyOnVertex(p_stPos, (MAT_tdstTransformation *)hSO->hGlobalMatrix,
                              (MTH3D_tdstVector *)hSO->hCollideBoundingVolume);
    else
        *p_stPos = *AI_M_p_stGlobalPosition(hSO);
}

/* 0x73bd0 — distance de hA à hB selon les axes choisis (1 à 6 : dans le repère de hB, composante signée pour un
 * seul axe ; 7 : distance globale ; 0 : 0)
 * EN: distance from hA to hB along the chosen axes (1 to 6: in hB's frame, signed component for a single axis;
 * 7: overall distance; 0: 0) */
MTH_tdxReal fn_xExtendedDistanceBetweenPerso(HIE_tdstSuperObject *hA, HIE_tdstSuperObject *hB, ubiU8 ucFlags)
{
    ubiU8 bCollideCenter = (ucFlags & AI_C_ucDistanceUseCollideCenter) != 0;
    MTH3D_tdstVector stA, stB;
    MAT_tdstTransformation stInvert;
    ubiU32 ulAxes;

    fn_vGetDistancePosition(hA, bCollideCenter, &stA);
    fn_vGetDistancePosition(hB, bCollideCenter, &stB);
    stA.xY = stA.xY - stB.xY;
    stA.xZ = stA.xZ - stB.xZ;
    stA.xX = stA.xX - stB.xX;
    ulAxes = ucFlags & AI_C_ucDistanceAxesMask;
    if (ulAxes != AI_C_ucDistanceAxesMask) {
        MAT_fn_vInvertRotation(&stInvert, (MAT_tdstTransformation *)hB->hGlobalMatrix);
        MAT_fn_vApplyOnVector(&stA, &stInvert, &stA);
    }
    switch (ulAxes) {
    case 1:
        return stA.xX;
    case 2:
        return stA.xY;
    case 4:
        return stA.xZ;
    case 3:
        return (MTH_tdxReal)sqrt(stA.xX * stA.xX + stA.xY * stA.xY);
    case 5:
        return (MTH_tdxReal)sqrt(stA.xX * stA.xX + stA.xZ * stA.xZ);
    case 6:
        return (MTH_tdxReal)sqrt(stA.xY * stA.xY + stA.xZ * stA.xZ);
    case 7:
        return fn_xNorm(stA.xX, stA.xY, stA.xZ);
    default:
        return 0.0f;
    }
}
