/*
 * maths_v7.c — outils géométriques de l'IA : rotation d'un vecteur autour d'un axe, déplacement d'un point vers
 * un autre avec accélération et freinage.
 * EN: maths_v7.c — AI geometry tools: rotation of a vector around an axis, moving a point toward
 * another with acceleration and braking.
 */
#include "ai_fn1.h"
#include "../platform/r3_port.h"
#include "../mat/mat.h"

#define AI_C_ucActionParamStartTime 5         /* paramètre d'action : heure de départ du déplacement (supposé)
                                               * EN: action parameter: start time of the move (assumed) */

ubiS32 fn_lGetActionParamlValue(ubiU8 ucIndex, HIE_tdstSuperObject *hSO);
ubiU32 fn_ulDetermineUsefulDT(void);

/* Norme d'un vecteur (sqrt de la MSL, somme z² + (x² + y²) en simple précision)
 * EN: Norm of a vector (MSL sqrt, sum z² + (x² + y²) in single precision) */
static double fn_dNorm(MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ)
{
    return sqrt(xZ * xZ + (xX * xX + xY * xY));
}

/* 0x72740 — tourne le vecteur d'un angle xAngle (radians) autour de l'axe p_stAxis (quaternion d'angle -xAngle/2,
 * axe supposé normé) ; rien pour un angle nul
 * EN: rotates the vector by angle xAngle (radians) around axis p_stAxis (quaternion of angle -xAngle/2,
 * axis assumed normalized); nothing for a zero angle */
void fn_RotateVectorByAngle(MTH3D_tdstVector *p_stVector, MTH_tdxReal xAngle, MTH3D_tdstVector *p_stAxis)
{
    MTH3D_tdstVector stQuat;
    MTH4D_tdstMatrix stMatrix;
    MTH3D_tdstVector stResult;
    MTH_tdxReal xHalf;
    MTH_tdxReal xX, xY, xZ;

    R3_CopyWord(&stQuat.xX, &p_stAxis->xX);
    R3_CopyWord(&stQuat.xY, &p_stAxis->xY);
    R3_CopyWord(&stQuat.xZ, &p_stAxis->xZ);
    if ((R3_FloatBits(xAngle) & 0x7fffffffu) == 0)
        return;
    xHalf = xAngle * -0.5f;
    stQuat.xX = stQuat.xX * (MTH_tdxReal)sin(xHalf);
    stQuat.xY = stQuat.xY * (MTH_tdxReal)sin(xHalf);
    stQuat.xZ = stQuat.xZ * (MTH_tdxReal)sin(xHalf);
    MAT_fn_vQuatToMatrix(&stMatrix, stQuat.xX, stQuat.xY, stQuat.xZ, (MTH_tdxReal)cos(xHalf));
    /* produit matrice × vecteur (l'original recopie d'abord le vecteur s'il est le quaternion local, ce qui
     * n'arrive jamais)
     * EN: matrix × vector product (the original first copies the vector if it is the local quaternion, which
     * never happens) */
    xX = p_stVector->xX;
    xY = p_stVector->xY;
    xZ = p_stVector->xZ;
    stResult.xX = R3_FMA(stMatrix.stCol_2.xX, xZ, R3_FMA(stMatrix.stCol_0.xX, xX, stMatrix.stCol_1.xX * xY));
    stResult.xY = R3_FMA(stMatrix.stCol_2.xY, xZ, R3_FMA(stMatrix.stCol_0.xY, xX, stMatrix.stCol_1.xY * xY));
    stResult.xZ = R3_FMA(stMatrix.stCol_2.xZ, xZ, R3_FMA(stMatrix.stCol_0.xZ, xX, stMatrix.stCol_1.xZ * xY));
    R3_CopyWord(&p_stVector->xX, &stResult.xX);
    R3_CopyWord(&p_stVector->xY, &stResult.xY);
    R3_CopyWord(&p_stVector->xZ, &stResult.xZ);
}

/* 0x7a1b0 — déplacement accéléré puis freiné (rôles des points supposés) : vitesse moyenne |B - A| / lTime,
 * accélération pendant les lAccel premières ms et freinage pendant les lAccel dernières (heure de départ : paramètre
 * d'action 5) ; B devient C + direction(B - A) × vitesse × durée de la trame
 * EN: accelerated then braked move (roles of the points assumed): average speed |B - A| / lTime,
 * acceleration during the first lAccel ms and braking during the last lAccel (start time: action
 * parameter 5); B becomes C + direction(B - A) × speed × frame duration */
void fnv_MoveAToB(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB,
                  MTH3D_tdstVector *p_stC, ubiS32 lTime, ubiS32 lAccel)
{
    MTH_tdxReal xDistance = (MTH_tdxReal)fn_dNorm(p_stB->xX - p_stA->xX, p_stB->xY - p_stA->xY,
                                                  p_stB->xZ - p_stA->xZ);
    MTH_tdxReal xSpeed;
    MTH_tdxReal xInvLength;
    MTH_tdxReal xDx, xDy, xDz;
    ubiS32 lElapsed;

    /* longueur de C - A calculée puis ignorée (variable inutilisée dans la source, sans doute ; l'appel à sqrt
     * reste)
     * EN: length of C - A computed then ignored (probably an unused variable in the source; the call to sqrt
     * remains) */
    fn_dNorm(p_stC->xX - p_stA->xX, p_stC->xY - p_stA->xY, p_stC->xZ - p_stA->xZ);
    xSpeed = xDistance / (MTH_tdxReal)lTime;
    lElapsed = (ubiS32)GAM_g_stEngineStructure.ulCurrentTimerCount
               - fn_lGetActionParamlValue(AI_C_ucActionParamStartTime, hSO);
    if (lElapsed < lAccel)
        xSpeed = (MTH_tdxReal)lElapsed * (xSpeed / (MTH_tdxReal)lAccel);
    if (lElapsed > lTime - lAccel)
        xSpeed = (MTH_tdxReal)lElapsed * -(xSpeed / (MTH_tdxReal)lAccel)
                 + (MTH_tdxReal)lTime * xSpeed / (MTH_tdxReal)lAccel;

    xDx = p_stB->xX - p_stA->xX;
    xDy = p_stB->xY - p_stA->xY;
    xDz = p_stB->xZ - p_stA->xZ;
    xInvLength = 1.0f / (MTH_tdxReal)fn_dNorm(xDx, xDy, xDz);
    xDx *= xInvLength;
    xDy *= xInvLength;
    xDz *= xInvLength;
    xSpeed *= (MTH_tdxReal)fn_ulDetermineUsefulDT();
    xDx *= xSpeed;
    xDy *= xSpeed;
    xDz *= xSpeed;
    p_stB->xX = xDx + p_stC->xX;
    p_stB->xY = xDy + p_stC->xY;
    p_stB->xZ = xDz + p_stC->xZ;
}
