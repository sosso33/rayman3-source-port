/*
 * orientation.c — procédure et fonction de l'IA qui tournent un perso vers une position : rotation autour de
 * l'axe Z de sa matrice, de l'écart entre sa direction -Y et la position, limitée par une vitesse ou un angle.
 * EN: orientation.c — AI procedure and function that turn a character toward a position: rotation around the Z
 * axis of its matrix, by the difference between its -Y direction and the position, limited by a speed or angle.
 */
#include "ai_fn2.h"
#include "../mat/mat.h"
#include "../platform/r3_port.h"

#define AI_C_xDegToRad 0.01745329238474369f
#define AI_C_xRadToDeg 57.295780181884766f
#define AI_C_xMilli 0.0010000000474974513f
#define AI_C_eProcTurnToPositionPerSecond 527 /* vitesse en degrés par seconde (sinon : degrés par trame)
                                               * EN: speed in degrees per second (otherwise: degrees per frame) */
#define AI_C_ulCustomBitMoved 0x2u            /* bits des « custom bits » qui demandent le rafraîchissement
                                               * EN: bits of the "custom bits" that request the refresh */
#define AI_C_ulCustomBitRefresh 0x8000u       /* de la hiérarchie (rôles supposés)
                                               * EN: of the hierarchy (assumed roles) */

ubiU8 fn_ucInternalTurn(HIE_tdstSuperObject *hSO, MTH_tdxReal xAngle);
void HIE_fn_vComputeNewRelativeMatrix(HIE_tdstSuperObject *hSO);
void HIE_fn_vRefreshHierarchy(HIE_tdstSuperObject *hSO);
ubiU32 fn_ulStandardGameGetCustomBitsSO(HIE_tdstSuperObject *hSO);

/* Inverse de la racine carrée : estimation (frsqrte) puis deux itérations de Newton, comme l'original.
 * L'estimation du 7447A n'est pas reproduite : le banc (Unicorn) rend 1 / sqrt exact (voir proc_spo.c).
 * EN: Inverse square root: estimate (frsqrte) then two Newton iterations, like the original.
 * The 7447A estimate is not reproduced: the test bench (Unicorn) returns an exact 1 / sqrt (see proc_spo.c). */
static MTH_tdxReal fn_xInvSqrt(MTH_tdxReal xSq)
{
    MTH_tdxReal xEst = (MTH_tdxReal)(1.0 / sqrt((double)xSq));
    MTH_tdxReal xT, xHalfEst;

    xT = xSq * xEst;
    xHalfEst = 0.5f * xEst;
    xT = -R3_FMS(xEst, xT, 1.0f);
    xEst = R3_FMA(xHalfEst, xT, xEst);
    xT = xSq * xEst;
    xHalfEst = 0.5f * xEst;
    xT = -R3_FMS(xEst, xT, 1.0f);
    return R3_FMA(xHalfEst, xT, xEst);
}

/* Opposé et valeur absolue par les bits du signe (l'original passe par la mémoire)
 * EN: Opposite and absolute value through the sign bits (the original goes through memory) */
static inline MTH_tdxReal AI_fn_xNeg(MTH_tdxReal x)
{
    return R3_BitsFloat(R3_FloatBits(x) ^ 0x80000000u);
}

static inline MTH_tdxReal AI_fn_xAbs(MTH_tdxReal x)
{
    return R3_BitsFloat(R3_FloatBits(x) & 0x7FFFFFFFu);
}

/* 0x58e00 — tourne le perso de l'ultra-opérateur vers la position (argument 1), d'au plus la vitesse donnée
 * (argument 2, en degrés par trame ; par seconde pour 527) ; l'action se termine quand il y fait face
 * EN: turns the ultra-operator's character toward the position (argument 1), by at most the given speed
 * (argument 2, in degrees per frame; per second for 527); the action ends when it faces it */
tdstNodeInterpret *fn_p_stTurnToPosition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = NULL;   /* non initialisé dans l'original (voir AI_fn_hGetProcedurePerso)
                                           * EN: uninitialized in the original (see AI_fn_hGetProcedurePerso) */
    tdstGetSetParam stArg = {0};          /* non initialisé dans l'original (voir fn_p_stCode4LitCentreZDx)
                                           * EN: uninitialized in the original (see fn_p_stCode4LitCentreZDx) */
    MAT_tdstTransformation stInverse;
    MTH3D_tdstVector stTarget, stLocal;
    MTH_tdxReal xSpeed, xStep, xDot, xAngle, xTurn;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetProcedureUltraOperator(eProcId), hSO, &hPerso);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    stTarget = stArg.uParam.stVector;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    xSpeed = AI_fn_xGetRealParam(&stArg);
    xStep = AI_C_xDegToRad * AI_fn_xAbs(xSpeed);
    MAT_fn_vInvert(&stInverse, (MAT_tdstTransformation *)hPerso->hGlobalMatrix);
    MAT_fn_vApplyOnVertex(&stLocal, &stInverse, &stTarget);
    if ((R3_FloatBits(stLocal.xX) & 0x7FFFFFFFu) == 0 && (R3_FloatBits(stLocal.xY) & 0x7FFFFFFFu) == 0 &&
        (R3_FloatBits(stLocal.xZ) & 0x7FFFFFFFu) == 0)
        return p_stNode;
    /* direction ramenée dans le plan XY ; angle avec -Y | EN: direction brought into the XY plane; angle with -Y */
    stLocal.xZ = 0.0f;
    xDot = R3_FMA(stLocal.xZ, 0.0f, R3_FMA(0.0f, stLocal.xX, -1.0f * stLocal.xY));
    xAngle = (MTH_tdxReal)acos(xDot / (MTH_tdxReal)sqrt(stLocal.xZ * stLocal.xZ +
                                                         (stLocal.xX * stLocal.xX + stLocal.xY * stLocal.xY)));
    if (eProcId == AI_C_eProcTurnToPositionPerSecond)
        xStep = xStep * (AI_C_xMilli * (MTH_tdxReal)GAM_g_stEngineStructure.ulUsefulDeltaTime);
    xTurn = (xAngle - xStep >= 0.0f) ? xStep : xAngle;
    if (R3_FMS(0.0f, stLocal.xY, -1.0f * stLocal.xX) < 0.0f)
        xTurn = AI_fn_xNeg(xTurn);
    if (fn_ucInternalTurn(hPerso, xTurn))
        fn_vSetProcedureActionReturn(1);
    return p_stNode;
}

/* 0x44d60 — fonction : tourne le perso de l'ultra-opérateur autour de l'axe Z de sa matrice vers la position
 * (argument 1), d'au plus l'angle donné (argument 2, en degrés), met à jour sa hiérarchie et sa mécanique, et
 * rend l'angle tourné (en degrés)
 * EN: function: turns the ultra-operator's character around the Z axis of its matrix toward the position
 * (argument 1), by at most the given angle (argument 2, in degrees), updates its hierarchy and mechanics, and
 * returns the angle turned (in degrees) */
tdstNodeInterpret *fn_p_stFunctTurnToPosition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                              tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hPerso = NULL;   /* non initialisé dans l'original (voir AI_fn_hGetProcedurePerso)
                                           * EN: uninitialized in the original (see AI_fn_hGetProcedurePerso) */
    tdstGetSetParam stArg = {0};          /* non initialisé dans l'original (voir fn_p_stCode4LitCentreZDx)
                                           * EN: uninitialized in the original (see fn_p_stCode4LitCentreZDx) */
    MAT_tdstTransformation *p_stGlobal;
    MAT_tdstTransformation stInverse;
    MTH3D_tdstVector stTarget, stDir, stPos, stI, stJ, stK;
    tdstDynam *p_stDynam;
    MTH_tdxReal xMax, xSq, xInv, xCos, xAngle, xSin;
    ubiU32 ulCustomBits;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetFunctionUltraOperator(p_stNode[-1].lParam), hSO, &hPerso);
    p_stGlobal = (MAT_tdstTransformation *)hPerso->hGlobalMatrix;
    MAT_fn_vInvertRotation(&stInverse, p_stGlobal);
    p_stDynam = M_hEngineObject(hPerso)->h_Dynam;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    stTarget = stArg.uParam.stVector;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    stK.xX = 0.0f;
    stK.xY = 0.0f;
    stK.xZ = 1.0f;
    xMax = AI_C_xDegToRad * stArg.uParam.xValue;
    R3_CopyWord(&stPos.xX, &p_stGlobal->stTransformMatrix.stCol_3.xX);
    R3_CopyWord(&stPos.xY, &p_stGlobal->stTransformMatrix.stCol_3.xY);
    R3_CopyWord(&stPos.xZ, &p_stGlobal->stTransformMatrix.stCol_3.xZ);
    stDir.xX = stTarget.xX - stPos.xX;
    stDir.xY = stTarget.xY - stPos.xY;
    stDir.xZ = stTarget.xZ - stPos.xZ;
    MAT_fn_vApplyOnVector(&stDir, &stInverse, &stDir);
    /* direction ramenée dans le plan XY et normée (0 et 1 gardés tels quels)
     * EN: direction brought into the XY plane and normalized (0 and 1 kept as is) */
    stDir.xZ = 0.0f;
    xSq = 0.0f * 0.0f + (stDir.xX * stDir.xX + stDir.xY * stDir.xY);
    xInv = (0.0f == xSq || 1.0f == xSq) ? xSq : fn_xInvSqrt(xSq);
    stDir.xY = xInv * stDir.xY;
    stDir.xX = stDir.xX * xInv;
    stDir.xZ = xInv * stDir.xZ;
    /* cosinus de l'angle avec -Y, borné à [-1, 1] | EN: cosine of the angle with -Y, clamped to [-1, 1] */
    xCos = R3_FMA(0.0f, stDir.xZ, R3_FMA(0.0f, stDir.xX, -1.0f * stDir.xY));
    if (xCos > 1.0f)
        xCos = 1.0f;
    else if (xCos < -1.0f)
        xCos = -1.0f;
    xAngle = (MTH_tdxReal)acos(xCos);
    if (R3_FMS(0.0f, stDir.xY, -1.0f * stDir.xX) < 0.0f)
        xAngle = AI_fn_xNeg(xAngle);
    if (xAngle > xMax) {
        xAngle = xMax;
        xCos = (MTH_tdxReal)cos(xMax);
    } else if (xAngle < AI_fn_xNeg(xMax)) {
        xAngle = AI_fn_xNeg(xMax);
        xCos = (MTH_tdxReal)cos(xAngle);
    }
    xSin = (MTH_tdxReal)sin(xAngle);
    /* nouvelle base : rotation de xAngle autour de Z, exprimée dans le repère du perso
     * EN: new basis: rotation by xAngle around Z, expressed in the character's frame */
    stI.xX = xCos;
    stI.xY = xSin;
    stI.xZ = 0.0f;
    stJ.xX = -xSin;
    stJ.xY = xCos;
    stJ.xZ = 0.0f;
    MAT_fn_vRotateVector(&stI, p_stGlobal, &stI);
    MAT_fn_vRotateVector(&stJ, p_stGlobal, &stJ);
    MAT_fn_vRotateVector(&stK, p_stGlobal, &stK);
    MAT_fn_vSetRotationVectors(p_stGlobal, &stI, &stJ, &stK);
    hPerso->lLastComputeFrame = HIE_g_lGlobalMatrixFrameCounter;
    HIE_fn_vComputeNewRelativeMatrix(hPerso);
    if (hPerso->ulTypeOfLinkedObject != HIE_C_ulActor) {
        HIE_fn_vRefreshHierarchy(hPerso);
    } else {
        ulCustomBits = fn_ulStandardGameGetCustomBitsSO(hPerso);
        if ((ulCustomBits & AI_C_ulCustomBitMoved) != 0 &&
            (p_stDynam == NULL || (ulCustomBits & AI_C_ulCustomBitRefresh) != 0))
            HIE_fn_vRefreshHierarchy(hPerso);
    }
    if (p_stDynam != NULL && fn_p_stDynamGetDynamics(p_stDynam) != NULL)
        MEC_vImposeRotationMatrix(fn_p_stDynamGetDynamics(p_stDynam), p_stGlobal);
    p_stParam->uParam.xValue = AI_C_xRadToDeg * xAngle;
    p_stParam->eType = AI_C_eGetSetTypeReal;
    return p_stNode;
}

/* ---- Visée horizontale imposée ---- | EN: ---- Forced horizontal aiming ---- */

void MEC_vImposeRotationVector(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ,
                               MTH3D_tdstVector *p_stK);
void fn_v_SetRotationMechanicsImmediateTeleportation(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO,
                                                     MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ,
                                                     MTH3D_tdstVector *p_stK);

#define AI_C_ulFatherTypeActorMask 0x2u       /* père acteur : matrice relative recalculée (supposé)
                                               * EN: actor parent: relative matrix recomputed (assumed) */

static inline ubiS32 AI_fn_bIsZeroBits(MTH_tdxReal x)
{
    return (R3_FloatBits(x) & 0x7FFFFFFFu) == 0;
}

/* Applique la base (I, J, K) à la matrice globale du perso, puis à sa matrice locale (ou recalcule la locale si
 * son père est un acteur), rafraîchit sa hiérarchie si ses « custom bits » le demandent et l'impose à sa
 * mécanique
 * EN: Applies the basis (I, J, K) to the character's global matrix, then to its local matrix (or recomputes the
 * local one if its parent is an actor), refreshes its hierarchy if its "custom bits" request it and imposes it
 * on its mechanics */
static void AI_fn_vApplyPersoRotation(HIE_tdstSuperObject *hPerso, MAT_tdstTransformation *p_stGlobal,
                                      MAT_tdstTransformation *p_stLocal, tdstDynam *p_stDynam,
                                      MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ, MTH3D_tdstVector *p_stK)
{
    ubiU32 ulCustomBits;

    MAT_fn_vSetRotationVectors(p_stGlobal, p_stI, p_stJ, p_stK);
    hPerso->lLastComputeFrame = HIE_g_lGlobalMatrixFrameCounter;
    if ((hPerso->hFather->ulTypeOfLinkedObject & AI_C_ulFatherTypeActorMask) != 0)
        HIE_fn_vComputeNewRelativeMatrix(hPerso);
    else
        MAT_fn_vSetRotationVectors(p_stLocal, p_stI, p_stJ, p_stK);
    ulCustomBits = fn_ulStandardGameGetCustomBitsSO(hPerso);
    if ((ulCustomBits & AI_C_ulCustomBitMoved) != 0 &&
        (p_stDynam == NULL || (ulCustomBits & AI_C_ulCustomBitRefresh) != 0))
        HIE_fn_vRefreshHierarchy(hPerso);
    if (p_stDynam != NULL && fn_p_stDynamGetDynamics(p_stDynam) != NULL) {
        MEC_vImposeRotationVector(fn_p_stDynamGetDynamics(p_stDynam), p_stI, p_stJ, p_stK);
        if ((ulCustomBits & AI_C_ulCustomBitRefresh) != 0)
            fn_v_SetRotationMechanicsImmediateTeleportation(fn_p_stDynamGetDynamics(p_stDynam), hPerso, p_stI,
                                                            p_stJ, p_stK);
    }
}

/* 0x638d0 — le perso de l'ultra-opérateur regarde horizontalement dans la direction donnée (argument 1, ramenée
 * au plan XY) : sa direction -Y devient la direction, Z vertical. Direction nulle : on garde la direction -J
 * actuelle ramenée au plan, ou à défaut l'axe K.
 * EN: the ultra-operator's character looks horizontally in the given direction (argument 1, brought into the
 * XY plane): its -Y direction becomes the direction, Z vertical. Null direction: the current -J direction
 * brought into the plane is kept, or failing that the K axis. */
tdstNodeInterpret *fn_p_stChangePersoHorizSighting(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    HIE_tdstSuperObject *hPerso = NULL;   /* non initialisé dans l'original (voir AI_fn_hGetProcedurePerso)
                                           * EN: uninitialized in the original (see AI_fn_hGetProcedurePerso) */
    tdstGetSetParam stArg = {0};          /* non initialisé dans l'original (voir fn_p_stCode4LitCentreZDx)
                                           * EN: uninitialized in the original (see fn_p_stCode4LitCentreZDx) */
    MAT_tdstTransformation *p_stGlobal, *p_stLocal;
    MTH3D_tdstVector stDir, stI, stJ, stK;
    tdstDynam *p_stDynam;
    MTH_tdxReal xInv, xX, xY;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetProcedureUltraOperator(p_stNode[-1].lParam), hSO, &hPerso);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    stDir.xX = stArg.uParam.stVector.xX;
    stDir.xY = stArg.uParam.stVector.xY;
    p_stGlobal = (MAT_tdstTransformation *)hPerso->hGlobalMatrix;
    p_stLocal = (MAT_tdstTransformation *)hPerso->hLocalMatrix;
    p_stDynam = M_hEngineObject(hPerso)->h_Dynam;
    stDir.xZ = 0.0f;
    if (AI_fn_bIsZeroBits(stDir.xX) && AI_fn_bIsZeroBits(stDir.xY) && AI_fn_bIsZeroBits(stDir.xZ)) {
        MAT_fn_vGetRotationVectorBaseJ(p_stGlobal, &stDir);
        stDir.xX = AI_fn_xNeg(stDir.xX);
        stDir.xZ = AI_fn_xNeg(stDir.xZ);
        stDir.xY = AI_fn_xNeg(stDir.xY);
        stDir.xZ = 0.0f;
        if (AI_fn_bIsZeroBits(stDir.xX) && AI_fn_bIsZeroBits(stDir.xY) && AI_fn_bIsZeroBits(stDir.xZ))
            MAT_fn_vGetRotationVectorBaseK((MAT_tdstTransformation *)hPerso->hGlobalMatrix, &stDir);
    }
    xInv = 1.0f / (MTH_tdxReal)sqrt(stDir.xZ * stDir.xZ + (stDir.xX * stDir.xX + stDir.xY * stDir.xY));
    stK.xX = 0.0f;
    stK.xY = 0.0f;
    stK.xZ = 1.0f;
    stI.xZ = 0.0f;
    xX = stDir.xX * xInv;
    xY = xInv * stDir.xY;
    stJ.xZ = xInv * stDir.xZ;
    stJ.xX = AI_fn_xNeg(xX);
    stJ.xY = AI_fn_xNeg(xY);
    stI.xX = AI_fn_xNeg(xY);
    stI.xY = xX;
    AI_fn_vApplyPersoRotation(hPerso, p_stGlobal, p_stLocal, p_stDynam, &stI, &stJ, &stK);
    return p_stNode;
}

/* ---- Visée amortie dans le temps ---- | EN: ---- Time-damped aiming ---- */

#define AI_C_xMsPerSecond 1000.0f

/* (1 - t) élevé au nombre de trames écoulées (arrondi ; 6 au-delà de 5 et en deçà de 1), produits dans l'ordre de
 * l'original
 * EN: (1 - t) raised to the number of elapsed frames (rounded; 6 above 5 and below 1), products in the
 * original's order */
static MTH_tdxReal AI_fn_xDampingFactor(MTH_tdxReal xRest)
{
    MTH_tdxReal xSq;

    if (AI_fn_bIsZeroBits(xRest))
        return xRest;
    switch (R3_FloatToS32(0.5f + (MTH_tdxReal)GAM_g_stEngineStructure.ulUsefulDeltaTime /
                                     (AI_C_xMsPerSecond * GAM_g_stEngineStructure.xFrameLength))) {
    case 1:
        return xRest;
    case 2:
        return xRest * xRest;
    case 3:
        return xRest * (xRest * xRest);
    case 4:
        xSq = xRest * xRest;
        return xSq * xSq;
    case 5:
        xSq = xRest * xRest;
        return xRest * (xSq * xSq);
    default:
        xSq = xRest * (xRest * xRest);
        return xSq * xSq;
    }
}

/* 0x5b6e0 — la direction -Y du perso de l'ultra-opérateur se rapproche de la direction donnée (argument 1, plan
 * XY) d'un coefficient t par trame (argument 2) : il reste (1 - t)^trames de l'écart ; Z devient vertical
 * EN: the -Y direction of the ultra-operator's character approaches the given direction (argument 1, XY plane)
 * by a coefficient t per frame (argument 2): (1 - t)^frames of the difference remains; Z becomes vertical */
tdstNodeInterpret *fn_p_stTemporalChangeSighting(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    HIE_tdstSuperObject *hPerso = NULL;   /* non initialisé dans l'original (voir AI_fn_hGetProcedurePerso)
                                           * EN: uninitialized in the original (see AI_fn_hGetProcedurePerso) */
    tdstGetSetParam stArg = {0};          /* non initialisé dans l'original (voir fn_p_stCode4LitCentreZDx)
                                           * EN: uninitialized in the original (see fn_p_stCode4LitCentreZDx) */
    MAT_tdstTransformation *p_stGlobal;
    MTH3D_tdstVector stCurrent, stDir, stI, stJ, stK;
    tdstDynam *p_stDynam;
    MTH_tdxReal xTargetX, xTargetY, xRate, xFactor, xSq, xInv, xX, xY;
    ubiU32 ulCustomBits;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetProcedureUltraOperator(p_stNode[-1].lParam), hSO, &hPerso);
    p_stDynam = M_hEngineObject(hPerso)->h_Dynam;
    p_stGlobal = (MAT_tdstTransformation *)hPerso->hGlobalMatrix;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    xTargetX = stArg.uParam.stVector.xX;
    xTargetY = stArg.uParam.stVector.xY;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    xRate = stArg.uParam.xValue;
    MAT_fn_vGetRotationVectorBaseJ(p_stGlobal, &stCurrent);
    stCurrent.xX = AI_fn_xNeg(stCurrent.xX);
    stCurrent.xY = AI_fn_xNeg(stCurrent.xY);
    stK.xX = 0.0f;
    stK.xY = 0.0f;
    stK.xZ = 1.0f;
    xFactor = AI_fn_xDampingFactor(1.0f - xRate);
    stDir.xZ = 0.0f;
    stDir.xX = (stCurrent.xX - xTargetX) * xFactor + xTargetX;
    stDir.xY = (stCurrent.xY - xTargetY) * xFactor + xTargetY;
    xSq = stDir.xZ * stDir.xZ + (stDir.xX * stDir.xX + stDir.xY * stDir.xY);
    xInv = (0.0f == xSq || 1.0f == xSq) ? xSq : fn_xInvSqrt(xSq);
    xY = xInv * stDir.xY;
    xX = stDir.xX * xInv;
    stI.xZ = 0.0f;
    stJ.xZ = xInv * stDir.xZ;
    stI.xY = xX;
    stJ.xY = AI_fn_xNeg(xY);
    stJ.xX = AI_fn_xNeg(xX);
    stI.xX = AI_fn_xNeg(xY);
    MAT_fn_vSetRotationVectors(p_stGlobal, &stI, &stJ, &stK);
    hPerso->lLastComputeFrame = HIE_g_lGlobalMatrixFrameCounter;
    HIE_fn_vComputeNewRelativeMatrix(hPerso);
    if (hPerso->ulTypeOfLinkedObject != HIE_C_ulActor) {
        HIE_fn_vRefreshHierarchy(hPerso);
    } else {
        ulCustomBits = fn_ulStandardGameGetCustomBitsSO(hPerso);
        if ((ulCustomBits & AI_C_ulCustomBitMoved) != 0 &&
            (p_stDynam == NULL || (ulCustomBits & AI_C_ulCustomBitRefresh) != 0))
            HIE_fn_vRefreshHierarchy(hPerso);
    }
    if (p_stDynam != NULL && fn_p_stDynamGetDynamics(p_stDynam) != NULL)
        MEC_vImposeRotationMatrix(fn_p_stDynamGetDynamics(p_stDynam), p_stGlobal);
    return p_stNode;
}

/* ---- Vecteurs de la matrice d'un perso ou d'un de ses canaux ----
 * EN: ---- Vectors of the matrix of a character or of one of its channels ---- */

#define AI_C_eFunc3DLocalScale 244            /* échelle (matrice locale) | EN: scale (local matrix) */
#define AI_C_eFunc3DGlobalI 246               /* axe I (matrice globale) | EN: I axis (global matrix) */
#define AI_C_eFunc3DGlobalUp 247              /* axe K, ou Z si la mécanique impose la verticale
                                               * EN: K axis, or Z if the mechanics imposes the vertical */
#define AI_C_eFunc3DChannelPosition 299       /* canal (argument 1) : position, matrice globale
                                               * EN: channel (argument 1): position, global matrix */
#define AI_C_eFunc3DChannelLocalPosition 300  /* … matrice locale | EN: … local matrix */
#define AI_C_eFunc3DChannelLocalScale 301     /* … échelle, matrice locale | EN: … scale, local matrix */
#define AI_C_eFunc3DChannelSight 302          /* canal, puis matrice globale ou locale (argument 2) : direction -J
                                               * EN: channel, then global or local matrix (argument 2): -J direction */
#define AI_C_eFunc3DChannelI 303              /* … axe I | EN: … I axis */
#define AI_C_eFunc3DChannelK 304              /* … axe K | EN: … K axis */
#define AI_C_ucNoChannel 255                  /* canal 255 : vecteur nul, argument suivant sauté
                                               * EN: channel 255: null vector, next argument skipped */
#define AI_C_ulDynamicsFlagVertical 0x8u      /* drapeau de la mécanique : axe vertical imposé (supposé)
                                               * EN: mechanics flag: vertical axis imposed (assumed) */
#define AI_C_uwErmFunctionNotFound3D 39       /* erreur de l'IA : identifiant de fonction inattendu (supposé)
                                               * EN: AI error: unexpected function identifier (assumed) */

/* 0x43920 — vecteur de la matrice (globale ou locale) du perso de l'ultra-opérateur, ou du super-objet d'un de
 * ses canaux : échelle, position, axes I, K, direction -J
 * EN: vector of the (global or local) matrix of the ultra-operator's character, or of the superobject of one of
 * its channels: scale, position, I and K axes, -J direction */
tdstNodeInterpret *fn_p_st3DFunc(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = NULL;   /* non initialisé dans l'original (voir AI_fn_hGetProcedurePerso)
                                           * EN: uninitialized in the original (see AI_fn_hGetProcedurePerso) */
    ubiS32 bGlobal = 1;
    MTH3D_tdstVector stResult, stI, stJ;
    MAT_tdstTransformation *p_stMatrix;
    tdstAChannel *a_stChannels;
    HIE_tdstSuperObject *hChannelSO;
    DNM_stDynamics *p_stDynamics;
    ubiU8 ucChannel;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetFunctionUltraOperator(eFuncId), hSO, &hPerso);
    stResult.xX = 0.0f;
    stResult.xY = 0.0f;
    stResult.xZ = 0.0f;
    switch (eFuncId) {
    case AI_C_eFunc3DLocalScale:
        bGlobal = 0;
        break;
    case AI_C_eFunc3DGlobalI:
    case AI_C_eFunc3DGlobalUp:
        break;
    case AI_C_eFunc3DChannelLocalPosition:
    case AI_C_eFunc3DChannelLocalScale:
        bGlobal = 0;
        /* fall through */
    case AI_C_eFunc3DChannelPosition:
    case AI_C_eFunc3DChannelSight:
    case AI_C_eFunc3DChannelI:
    case AI_C_eFunc3DChannelK:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        ucChannel = (ubiU8)p_stParam->uParam.lValue;
        if (ucChannel == AI_C_ucNoChannel) {
            p_stParam->uParam.stVector = stResult;
            p_stParam->eType = AI_C_eGetSetTypeVector;
            return fn_p_stSwapNextParameter(p_stNode);
        }
        a_stChannels = M_hEngineObject(hPerso)->h_3dData->hArrayOfChannels;
        hChannelSO = a_stChannels != NULL ? a_stChannels[ucChannel].hSuperObject : NULL;
        if (hChannelSO != NULL)
            hPerso = hChannelSO;
        if (eFuncId == AI_C_eFunc3DChannelSight || eFuncId == AI_C_eFunc3DChannelI ||
            eFuncId == AI_C_eFunc3DChannelK) {
            p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
            bGlobal = p_stParam->uParam.lValue;
        }
        break;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmFunctionNotFound3D, NULL);
        return p_stNode;
    }
    HIE_fn_vUpdateGlobalMatrix(hPerso);
    p_stMatrix = (MAT_tdstTransformation *)(bGlobal != 0 ? hPerso->hGlobalMatrix : hPerso->hLocalMatrix);
    switch (eFuncId) {
    case AI_C_eFunc3DLocalScale:
    case AI_C_eFunc3DChannelLocalScale:
        MAT_fn_vGetScale(p_stMatrix, &stResult);
        break;
    case AI_C_eFunc3DGlobalI:
    case AI_C_eFunc3DChannelI:
        MAT_fn_vGetRotationVectorBaseI(p_stMatrix, &stResult);
        break;
    case AI_C_eFunc3DGlobalUp:
        if (M_hEngineObject(hPerso)->h_Dynam != NULL &&
            (p_stDynamics = fn_p_stDynamGetDynamics(M_hEngineObject(hPerso)->h_Dynam)) != NULL &&
            (p_stDynamics->ulFlags & AI_C_ulDynamicsFlagVertical) != 0) {
            stResult.xX = 0.0f;
            stResult.xY = 0.0f;
            stResult.xZ = 1.0f;
        } else {
            MAT_fn_vGetRotationVectors(p_stMatrix, &stI, &stJ, &stResult);
        }
        break;
    case AI_C_eFunc3DChannelK:
        MAT_fn_vGetRotationVectors(p_stMatrix, &stI, &stJ, &stResult);
        break;
    case AI_C_eFunc3DChannelSight:
        MAT_fn_vGetRotationVectorBaseJ(p_stMatrix, &stResult);
        stResult.xX = AI_fn_xNeg(stResult.xX);
        stResult.xY = AI_fn_xNeg(stResult.xY);
        stResult.xZ = AI_fn_xNeg(stResult.xZ);
        break;
    case AI_C_eFunc3DChannelPosition:
    case AI_C_eFunc3DChannelLocalPosition:
        R3_CopyWord(&stResult.xX, &p_stMatrix->stTransformMatrix.stCol_3.xX);
        R3_CopyWord(&stResult.xY, &p_stMatrix->stTransformMatrix.stCol_3.xY);
        R3_CopyWord(&stResult.xZ, &p_stMatrix->stTransformMatrix.stCol_3.xZ);
        break;
    }
    R3_CopyWord(&p_stParam->uParam.stVector.xX, &stResult.xX);
    R3_CopyWord(&p_stParam->uParam.stVector.xY, &stResult.xY);
    R3_CopyWord(&p_stParam->uParam.stVector.xZ, &stResult.xZ);
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return p_stNode;
}
