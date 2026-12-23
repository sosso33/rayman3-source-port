/*
 * maths.c — fonctions mathématiques réelles de l'IA (n° 24 à 38) : trigonométrie en degrés, carré, racine, cube,
 * hasard, minimum, maximum, conversion d'angles, bornage, signe, ramené dans un intervalle ; fonctions sur les
 * vecteurs (n° 262 à 267).
 *
 * EN: maths.c — AI float math functions (no. 24 to 38): trigonometry in degrees, square, root, cube,
 * random, minimum, maximum, angle conversion, clamping, sign, brought into an interval; functions on
 * vectors (no. 262 to 267).
 */
#include "ai_fn1.h"
#include "../platform/r3_port.h"
#include "../mat/mat.h"

#define AI_C_eFuncMathIdentity 24
#define AI_C_eFuncMathSin 25                  /* sinus d'un angle en degrés | EN: sine of an angle in degrees */
#define AI_C_eFuncMathCos 26
#define AI_C_eFuncMathSquare 27
#define AI_C_eFuncMathSqrt 28
#define AI_C_eFuncMathRandom 29               /* réel au hasard entre deux bornes
                                               * EN: random float between two bounds */
#define AI_C_eFuncMathMin 30
#define AI_C_eFuncMathMax 31
#define AI_C_eFuncMathDegToRad 32
#define AI_C_eFuncMathRadToDeg 33
#define AI_C_eFuncMathIdentity2 34
#define AI_C_eFuncMathClamp 35
#define AI_C_eFuncMathSign 36
#define AI_C_eFuncMathCube 37
#define AI_C_eFuncMathWrap 38                 /* ramené dans [bas, haut[ par pas de la largeur de l'intervalle
                                               * EN: brought into [low, high[ in steps of the width of the interval */

#define AI_C_xDegToRad 0.01745329238474369f
#define AI_C_xRadToDeg 57.295780181884766f
#define AI_C_ulRandomChannel 0

MTH_tdxReal RND_fn_xGetRealRandomValue(ubiU32 ulChannel, MTH_tdxReal xMin, MTH_tdxReal xMax);

/* Valeur réelle d'un paramètre (un entier est converti) | EN: Float value of a parameter (an integer is converted) */
static inline MTH_tdxReal AI_fn_xRealOf(tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        return p_stParam->uParam.xValue;
    return (MTH_tdxReal)p_stParam->uParam.lValue;
}

/* Copie d'un vecteur mot à mot (bits conservés) | EN: Copy of a vector word by word (bits preserved) */
static inline void AI_fn_vCopyVectorWords(MTH3D_tdstVector *p_stDst, const MTH3D_tdstVector *p_stSrc)
{
    R3_CopyWord(&p_stDst->xX, &p_stSrc->xX);
    R3_CopyWord(&p_stDst->xY, &p_stSrc->xY);
    R3_CopyWord(&p_stDst->xZ, &p_stSrc->xZ);
}

/* Racine carrée en ligne de l'original : 0 et 1 rendus tels quels, sinon x × 1/√x (estimation frsqrte puis deux
 * itérations de Newton ; l'estimation du 7447A n'est pas reproduite, le banc rend 1/√x exact : voir
 * src/ai_fn2/proc_spo.c)
 * EN: Original's inline square root: 0 and 1 returned as is, otherwise x × 1/√x (frsqrte estimate then two
 * Newton iterations; the estimate of the 7447A is not reproduced, the test bench returns exact 1/√x: see
 * src/ai_fn2/proc_spo.c) */
static MTH_tdxReal AI_fn_xInlineSqrt(MTH_tdxReal xSq)
{
    MTH_tdxReal xEst, xT, xHalfEst;

    if (0.0f == xSq || 1.0f == xSq)
        return xSq;
    xEst = (MTH_tdxReal)(1.0 / sqrt((double)xSq));
    xT = xSq * xEst;
    xHalfEst = 0.5f * xEst;
    xT = -R3_FMS(xEst, xT, 1.0f);
    xEst = R3_FMA(xHalfEst, xT, xEst);
    xT = xSq * xEst;
    xHalfEst = 0.5f * xEst;
    xT = -R3_FMS(xEst, xT, 1.0f);
    xEst = R3_FMA(xHalfEst, xT, xEst);
    return xSq * xEst;
}

/* 0x3ca20 — fonctions mathématiques sur un réel (argument 1, un entier est converti) ; un identifiant inconnu rend
 * l'argument
 * EN: math functions on a float (argument 1, an integer is converted); an unknown identifier returns
 * the argument */
tdstNodeInterpret *fn_p_stMathFunctionReal(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                           tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    MTH_tdxReal xValue, xResult, xOther, xLow, xHigh, xRange;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    xValue = AI_fn_xRealOf(p_stParam);
    xResult = xValue;
    switch (eFuncId) {
    case AI_C_eFuncMathIdentity:
        break;
    case AI_C_eFuncMathSin:
        xResult = (MTH_tdxReal)sin(AI_C_xDegToRad * xValue);
        break;
    case AI_C_eFuncMathCos:
        xResult = (MTH_tdxReal)cos(AI_C_xDegToRad * xValue);
        break;
    case AI_C_eFuncMathSquare:
        xResult = xValue * xValue;
        break;
    case AI_C_eFuncMathSqrt:
        xResult = AI_fn_xInlineSqrt(xValue);
        break;
    case AI_C_eFuncMathRandom:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        xResult = RND_fn_xGetRealRandomValue(AI_C_ulRandomChannel, xValue, AI_fn_xRealOf(p_stParam));
        break;
    case AI_C_eFuncMathMin:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        xOther = AI_fn_xRealOf(p_stParam);
        xResult = (xValue - xOther >= 0.0f) ? xOther : xValue;
        break;
    case AI_C_eFuncMathMax:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        xOther = AI_fn_xRealOf(p_stParam);
        xResult = (xOther - xValue >= 0.0f) ? xOther : xValue;
        break;
    case AI_C_eFuncMathDegToRad:
        xResult = xValue * AI_C_xDegToRad;
        break;
    case AI_C_eFuncMathRadToDeg:
        xResult = xValue * AI_C_xRadToDeg;
        break;
    case AI_C_eFuncMathClamp:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        xLow = AI_fn_xRealOf(p_stParam);
        if (xValue < xLow) {
            xResult = xLow;
            p_stNode = fn_p_stSkipThisArgument(p_stNode);
            break;
        }
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        xHigh = AI_fn_xRealOf(p_stParam);
        if (xValue > xHigh)
            xResult = xHigh;
        break;
    case AI_C_eFuncMathSign:
        if (xValue < 0.0f)
            xResult = -1.0f;
        else if (xValue > 0.0f)
            xResult = 1.0f;
        else
            xResult = 0.0f;
        break;
    case AI_C_eFuncMathCube:
        xResult = xValue * (xValue * xValue);
        break;
    case AI_C_eFuncMathWrap:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        xLow = AI_fn_xRealOf(p_stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        xHigh = AI_fn_xRealOf(p_stParam);
        if (xHigh < xLow) {
            xRange = xLow;
            xLow = xHigh;
            xHigh = xRange;
        }
        xRange = xHigh - xLow;
        while (!(xResult < xHigh))
            xResult = xResult - xRange;
        while (xResult < xLow)
            xResult = xResult + xRange;
        break;
    default:                              /* 34 et identifiants inconnus : l'argument
                                           * EN: 34 and unknown identifiers: the argument */
        break;
    }
    p_stParam->uParam.xValue = xResult;
    p_stParam->eType = AI_C_eGetSetTypeReal;
    return p_stNode;
}

/* ---- Fonctions sur les vecteurs ---- | EN: ---- Functions on vectors ---- */

#define AI_C_eFuncVectorProject 262           /* projection sur un axe | EN: projection onto an axis */
#define AI_C_eFuncVectorLerp 263              /* B + (A - B) × t */
#define AI_C_eFuncVectorLerpTime 264          /* même chose, t élevé au nombre de trames écoulées
                                               * EN: same, t raised to the number of elapsed frames */
#define AI_C_eFuncVectorScale 265
#define AI_C_eFuncVectorNorm 266
#define AI_C_eFuncVectorRotate 267            /* rotation d'un angle (degrés) autour d'un axe
                                               * EN: rotation by an angle (degrees) around an axis */
#define AI_C_xMsPerSecond 1000.0f

static inline ubiS32 AI_fn_bIsZeroBits(MTH_tdxReal x)
{
    return (R3_FloatBits(x) & 0x7FFFFFFFu) == 0;
}

/* t élevé au nombre de trames écoulées (arrondi ; 6 au-delà de 5 et en deçà de 1), produits dans l'ordre de
 * l'original
 * EN: t raised to the number of elapsed frames (rounded; 6 above 5 and below 1), products in the order of
 * the original */
static MTH_tdxReal AI_fn_xPowFrames(MTH_tdxReal xT)
{
    MTH_tdxReal xSq;

    switch (R3_FloatToS32(0.5f + (MTH_tdxReal)GAM_g_stEngineStructure.ulUsefulDeltaTime /
                                     (AI_C_xMsPerSecond * GAM_g_stEngineStructure.xFrameLength))) {
    case 1:
        return xT;
    case 2:
        return xT * xT;
    case 3:
        return xT * (xT * xT);
    case 4:
        xSq = xT * xT;
        return xSq * xSq;
    case 5:
        xSq = xT * xT;
        return xT * (xSq * xSq);
    default:
        xSq = xT * (xT * xT);
        return xSq * xSq;
    }
}

/* 0x3c0f0 — fonctions sur un vecteur (argument 1) : norme (266), produit par un réel (265), projection sur un axe
 * (262), interpolation vers un second vecteur (263, 264), rotation autour d'un axe (267)
 * EN: functions on a vector (argument 1): norm (266), product by a float (265), projection onto an axis
 * (262), interpolation toward a second vector (263, 264), rotation around an axis (267) */
tdstNodeInterpret *fn_p_stVectorFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                         tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    MTH3D_tdstVector stV, stAxis;
    MTH4D_tdstMatrix stRotation;
    MTH_tdxReal xT, xInv, xDot, xHalfAngle, xAx, xAy, xAz, xDx, xDy, xDz;
    tdstNodeInterpret *p_stNext;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    switch (eFuncId) {
    case AI_C_eFuncVectorNorm:
        stV = p_stParam->uParam.stVector;
        p_stParam->uParam.xValue = (MTH_tdxReal)sqrt(stV.xZ * stV.xZ + (stV.xX * stV.xX + stV.xY * stV.xY));
        p_stParam->eType = AI_C_eGetSetTypeReal;
        return p_stNode;
    case AI_C_eFuncVectorScale:
        stV = p_stParam->uParam.stVector;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        xT = AI_fn_xRealOf(p_stParam);
        stV.xX = stV.xX * xT;
        stV.xY = xT * stV.xY;
        stV.xZ = xT * stV.xZ;
        AI_fn_vCopyVectorWords(&p_stParam->uParam.stVector, &stV);
        p_stParam->eType = AI_C_eGetSetTypeVector;
        return p_stNode;
    case AI_C_eFuncVectorProject:
        AI_fn_vCopyVectorWords(&stV, &p_stParam->uParam.stVector);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        stAxis = p_stParam->uParam.stVector;
        if (AI_fn_bIsZeroBits(stAxis.xX) && AI_fn_bIsZeroBits(stAxis.xY) && AI_fn_bIsZeroBits(stAxis.xZ)) {
            p_stParam->uParam.stVector = stV;
            return p_stNode;
        }
        xInv = 1.0f / (MTH_tdxReal)sqrt(stAxis.xZ * stAxis.xZ + (stAxis.xX * stAxis.xX + stAxis.xY * stAxis.xY));
        xAy = xInv * stAxis.xY;
        xAx = xInv * stAxis.xX;
        xAz = xInv * stAxis.xZ;
        xDot = R3_FMA(xAz, stV.xZ, R3_FMA(xAx, stV.xX, xAy * stV.xY));
        p_stParam->uParam.stVector.xX = xDot * xAx;
        p_stParam->uParam.stVector.xY = xDot * xAy;
        p_stParam->uParam.stVector.xZ = xDot * xAz;
        return p_stNode;
    case AI_C_eFuncVectorLerp:
    case AI_C_eFuncVectorLerpTime:
        stV = p_stParam->uParam.stVector;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        xT = AI_fn_xRealOf(p_stParam);
        if (eFuncId != AI_C_eFuncVectorLerp && !AI_fn_bIsZeroBits(xT))
            xT = AI_fn_xPowFrames(xT);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        xDx = (stV.xX - p_stParam->uParam.stVector.xX) * xT;
        xDy = (stV.xY - p_stParam->uParam.stVector.xY) * xT;
        xDz = (stV.xZ - p_stParam->uParam.stVector.xZ) * xT;
        p_stParam->uParam.stVector.xX = xDx + p_stParam->uParam.stVector.xX;
        p_stParam->uParam.stVector.xY = xDy + p_stParam->uParam.stVector.xY;
        p_stParam->uParam.stVector.xZ = xDz + p_stParam->uParam.stVector.xZ;
        return p_stNode;
    case AI_C_eFuncVectorRotate:
        AI_fn_vCopyVectorWords(&stV, &p_stParam->uParam.stVector);
        p_stNext = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        xT = AI_fn_xRealOf(p_stParam);
        if (AI_fn_bIsZeroBits(xT)) {
            p_stNode = fn_p_stSkipThisArgument(p_stNext);
            AI_fn_vCopyVectorWords(&p_stParam->uParam.stVector, &stV);
            p_stParam->eType = AI_C_eGetSetTypeVector;
            return p_stNode;
        }
        p_stNode = fn_p_stEvalTree(hSO, p_stNext, p_stParam);
        /* quaternion de la rotation : axe × sin(-angle / 2), cos(-angle / 2)
         * EN: quaternion of the rotation: axis × sin(-angle / 2), cos(-angle / 2) */
        xAx = p_stParam->uParam.stVector.xX;
        xAy = p_stParam->uParam.stVector.xY;
        xAz = p_stParam->uParam.stVector.xZ;
        xHalfAngle = (AI_C_xDegToRad * xT) * -0.5f;
        p_stParam->uParam.stVector.xX = xAx * (MTH_tdxReal)sin(xHalfAngle);
        p_stParam->uParam.stVector.xY = xAy * (MTH_tdxReal)sin(xHalfAngle);
        p_stParam->uParam.stVector.xZ = xAz * (MTH_tdxReal)sin(xHalfAngle);
        MAT_fn_vQuatToMatrix(&stRotation, p_stParam->uParam.stVector.xX, p_stParam->uParam.stVector.xY,
                             p_stParam->uParam.stVector.xZ, (MTH_tdxReal)cos(xHalfAngle));
        p_stParam->uParam.stVector.xX = R3_FMA(stRotation.stCol_2.xX, stV.xZ,
                                               R3_FMA(stRotation.stCol_0.xX, stV.xX, stRotation.stCol_1.xX * stV.xY));
        p_stParam->uParam.stVector.xY = R3_FMA(stRotation.stCol_2.xY, stV.xZ,
                                               R3_FMA(stRotation.stCol_0.xY, stV.xX, stRotation.stCol_1.xY * stV.xY));
        p_stParam->uParam.stVector.xZ = R3_FMA(stRotation.stCol_2.xZ, stV.xZ,
                                               R3_FMA(stRotation.stCol_0.xZ, stV.xX, stRotation.stCol_1.xZ * stV.xY));
        return p_stNode;
    }
    return p_stNode;
}

/* ---- Vecteur d'un point vers une droite ou un segment ----
 * EN: ---- Vector from a point to a line or segment ---- */

#define AI_C_eFuncPointToLine 260             /* vers la droite passant par O de direction D
                                               * EN: to the line through O with direction D */
#define AI_C_eFuncPointToSegment 261          /* vers le segment [O, D] | EN: to segment [O, D] */
#define AI_C_xNullVectorEpsilon 9.999999747378752e-05f
#define AI_C_uwErmFunctionNotFound 39         /* erreur de l'IA : identifiant de fonction inattendu (supposé)
                                               * EN: AI error: unexpected function identifier (assumed) */

static inline MTH_tdxReal AI_fn_xAbsBits(MTH_tdxReal x)
{
    return R3_BitsFloat(R3_FloatBits(x) & 0x7FFFFFFFu);
}

static inline MTH_tdxReal AI_fn_xNegBits(MTH_tdxReal x)
{
    return R3_BitsFloat(R3_FloatBits(x) ^ 0x80000000u);
}

static inline ubiS32 AI_fn_bIsNullVector(const MTH3D_tdstVector *p_stV)
{
    return AI_fn_xAbsBits(p_stV->xX) < AI_C_xNullVectorEpsilon && AI_fn_xAbsBits(p_stV->xY) < AI_C_xNullVectorEpsilon &&
           AI_fn_xAbsBits(p_stV->xZ) < AI_C_xNullVectorEpsilon;
}

static inline MTH_tdxReal AI_fn_xNorm(const MTH3D_tdstVector *p_stV)
{
    return (MTH_tdxReal)sqrt(p_stV->xZ * p_stV->xZ + (p_stV->xX * p_stV->xX + p_stV->xY * p_stV->xY));
}

/* 0x4a580 — vecteur qui mène du point P (argument 1) au point le plus proche de la droite (260 : origine O
 * argument 2, direction D argument 3) ou du segment [O, D] (261)
 * EN: vector that leads from point P (argument 1) to the closest point of the line (260: origin O
 * argument 2, direction D argument 3) or of segment [O, D] (261) */
tdstNodeInterpret *fn_p_stCode4VecteurPointAxe(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                               tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    tdstGetSetParam stPoint = {0}, stOrigin = {0}, stAxis = {0}; /* non initialisés dans l'original (voir
                                                                   fn_p_stCode4LitCentreZDx)
                                                                   EN: uninitialized in the original (see
                                                                   fn_p_stCode4LitCentreZDx) */
    MTH3D_tdstVector stP, stO, stEnd, stA, stD, stResult;
    MTH_tdxReal xLength, xInv, xDot, xUx, xUy, xUz;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stPoint);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stOrigin);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stAxis);
    stP = stPoint.uParam.stVector;
    stO = stOrigin.uParam.stVector;
    switch (eFuncId) {
    case AI_C_eFuncPointToSegment:
        stEnd = stAxis.uParam.stVector;
        stA.xX = stP.xX - stO.xX;
        stA.xY = stP.xY - stO.xY;
        stA.xZ = stP.xZ - stO.xZ;
        stD.xX = stEnd.xX - stO.xX;
        stD.xY = stEnd.xY - stO.xY;
        stD.xZ = stEnd.xZ - stO.xZ;
        if (AI_fn_bIsNullVector(&stD)) {
            stResult.xX = AI_fn_xNegBits(stA.xX);
            stResult.xY = AI_fn_xNegBits(stA.xY);
            stResult.xZ = AI_fn_xNegBits(stA.xZ);
            break;
        }
        xLength = AI_fn_xNorm(&stD);
        xInv = 1.0f / AI_fn_xNorm(&stD);
        xUy = xInv * stD.xY;
        xUx = xInv * stD.xX;
        xUz = xInv * stD.xZ;
        xDot = R3_FMA(stA.xZ, xUz, R3_FMA(stA.xX, xUx, stA.xY * xUy));
        if (xDot < 0.0f) {
            stResult.xX = AI_fn_xNegBits(stA.xX);
            stResult.xY = AI_fn_xNegBits(stA.xY);
            stResult.xZ = AI_fn_xNegBits(stA.xZ);
        } else if (xDot > xLength) {
            stResult.xX = stEnd.xX - stP.xX;
            stResult.xY = stEnd.xY - stP.xY;
            stResult.xZ = stEnd.xZ - stP.xZ;
        } else {
            stResult.xX = xDot * xUx - stA.xX;
            stResult.xY = xDot * xUy - stA.xY;
            stResult.xZ = xDot * xUz - stA.xZ;
        }
        break;
    case AI_C_eFuncPointToLine:
        stD = stAxis.uParam.stVector;
        stA.xY = stP.xY - stO.xY;
        stA.xZ = stP.xZ - stO.xZ;
        stA.xX = stP.xX - stO.xX;
        if (AI_fn_bIsNullVector(&stD)) {
            stResult.xX = 0.0f;
            stResult.xY = 0.0f;
            stResult.xZ = 0.0f;
            break;
        }
        xInv = 1.0f / AI_fn_xNorm(&stD);
        xUy = xInv * stD.xY;
        xUx = xInv * stD.xX;
        xUz = xInv * stD.xZ;
        xDot = R3_FMA(stA.xZ, xUz, R3_FMA(stA.xX, xUx, stA.xY * xUy));
        stResult.xX = xDot * xUx - stA.xX;
        stResult.xY = xDot * xUy - stA.xY;
        stResult.xZ = xDot * xUz - stA.xZ;
        break;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmFunctionNotFound, NULL);
        return p_stNode;
    }
    AI_fn_vCopyVectorWords(&p_stParam->uParam.stVector, &stResult);
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return p_stNode;
}

/* ---- Angle entre deux vecteurs ---- | EN: ---- Angle between two vectors ---- */

#define AI_C_eFuncVectorAngle 268             /* angle (degrés) de A à B, signé autour d'un axe du repère
                                               * EN: angle (degrees) from A to B, signed around an axis of the frame */
#define AI_C_eFuncVectorCosAngle 269          /* cosinus de l'angle de A à B | EN: cosine of the angle from A to B */
#define AI_C_eFuncVectorSinAngle 270          /* sinus (norme du produit vectoriel), signé autour d'un axe
                                               * EN: sine (norm of the cross product), signed around an axis */
#define AI_C_xAngleNullEpsilon 9.999999747378752e-06f
#define AI_C_ucAxisZ 0                        /* signe pris sur la composante Z du produit vectoriel A × B
                                               * EN: sign taken from the Z component of the cross product A × B */
#define AI_C_ucAxisX 1
#define AI_C_ucAxisY 2

/* Inverse de la racine en ligne de l'original : 0 et 1 rendus tels quels, sinon estimation puis deux itérations
 * de Newton (voir AI_fn_xInlineSqrt)
 * EN: Original's inline inverse square root: 0 and 1 returned as is, otherwise estimate then two Newton
 * iterations (see AI_fn_xInlineSqrt) */
static MTH_tdxReal AI_fn_xInlineInvSqrt(MTH_tdxReal xSq)
{
    MTH_tdxReal xEst, xT, xHalfEst;

    if (0.0f == xSq || 1.0f == xSq)
        return xSq;
    xEst = (MTH_tdxReal)(1.0 / sqrt((double)xSq));
    xT = xSq * xEst;
    xHalfEst = 0.5f * xEst;
    xT = -R3_FMS(xEst, xT, 1.0f);
    xEst = R3_FMA(xHalfEst, xT, xEst);
    xT = xSq * xEst;
    xHalfEst = 0.5f * xEst;
    xT = -R3_FMS(xEst, xT, 1.0f);
    return R3_FMA(xHalfEst, xT, xEst);
}

/* Vecteur normé en place ; rend 1 s'il est nul (composantes toutes sous 1e-5 en valeur absolue), sans le toucher
 * EN: Vector normalized in place; returns 1 if it is zero (components all below 1e-5 in absolute value), without
 * touching it */
static ubiS32 AI_fn_bNormalizeOrNull(MTH3D_tdstVector *p_stV)
{
    MTH_tdxReal xInv;

    if (AI_fn_xAbsBits(p_stV->xX) < AI_C_xAngleNullEpsilon && AI_fn_xAbsBits(p_stV->xY) < AI_C_xAngleNullEpsilon &&
        AI_fn_xAbsBits(p_stV->xZ) < AI_C_xAngleNullEpsilon)
        return 1;
    xInv = AI_fn_xInlineInvSqrt(p_stV->xZ * p_stV->xZ + (p_stV->xX * p_stV->xX + p_stV->xY * p_stV->xY));
    p_stV->xX = p_stV->xX * xInv;
    p_stV->xY = p_stV->xY * xInv;
    p_stV->xZ = p_stV->xZ * xInv;
    return 0;
}

/* Cosinus A·B (vecteurs normés) borné à [-1, 1] | EN: Cosine A·B (normalized vectors) clamped to [-1, 1] */
static MTH_tdxReal AI_fn_xClampedCos(const MTH3D_tdstVector *p_stA, const MTH3D_tdstVector *p_stB)
{
    MTH_tdxReal xCos = R3_FMA(p_stA->xZ, p_stB->xZ, R3_FMA(p_stA->xX, p_stB->xX, p_stA->xY * p_stB->xY));

    if (xCos > 1.0f)
        return 1.0f;
    if (xCos < -1.0f)
        return -1.0f;
    return xCos;
}

/* 0x41be0 — angle entre deux vecteurs A (argument 1) et B (argument 2), normés d'abord : 269 cosinus, 268 angle en
 * degrés, 270 sinus (norme du produit vectoriel, bornée à [-1, 1]). Pour 268 et 270, l'argument 3 (octet bas)
 * choisit la composante de A × B dont le signe est donné au résultat (0 : Z, 1 : X, 2 : Y, autre : aucun). Si A
 * ou B est nul : cosinus 1, angle et sinus 0 (argument 3 sauté). Autres identifiants : rien (le paramètre garde B).
 * EN: angle between two vectors A (argument 1) and B (argument 2), normalized first: 269 cosine, 268 angle in
 * degrees, 270 sine (norm of the cross product, clamped to [-1, 1]). For 268 and 270, argument 3 (low byte)
 * chooses the component of A × B whose sign is given to the result (0: Z, 1: X, 2: Y, other: none). If A
 * or B is zero: cosine 1, angle and sine 0 (argument 3 skipped). Other identifiers: nothing (the parameter keeps
 * B). */
tdstNodeInterpret *fn_p_stVectorAndAngle(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                         tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    ubiS32 bNull = 0;
    MTH3D_tdstVector stA, stB;
    MTH_tdxReal xResult, xCross, xCx, xCy, xCz;
    ubiU8 ucAxis;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    stA = p_stParam->uParam.stVector;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    stB = p_stParam->uParam.stVector;
    if (AI_fn_bNormalizeOrNull(&stA))
        bNull = 1;
    if (AI_fn_bNormalizeOrNull(&stB))
        bNull = 1;

    switch (eFuncId) {
    case AI_C_eFuncVectorCosAngle:
        xResult = bNull ? 1.0f : AI_fn_xClampedCos(&stA, &stB);
        break;
    case AI_C_eFuncVectorAngle:
        if (bNull) {
            p_stNode = fn_p_stSkipThisArgument(p_stNode);
            xResult = 0.0f;
            break;
        }
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        ucAxis = (ubiU8)p_stParam->uParam.lValue;
        xResult = (MTH_tdxReal)acos((double)AI_fn_xClampedCos(&stA, &stB));
        if (ucAxis == AI_C_ucAxisZ)
            xCross = R3_FMS(stA.xX, stB.xY, stA.xY * stB.xX);
        else if (ucAxis == AI_C_ucAxisX)
            xCross = R3_FMS(stA.xY, stB.xZ, stA.xZ * stB.xY);
        else if (ucAxis == AI_C_ucAxisY)
            xCross = R3_FMS(stA.xZ, stB.xX, stA.xX * stB.xZ);
        else
            xCross = 0.0f;
        if (xCross < 0.0f)
            xResult = AI_fn_xNegBits(xResult);
        xResult = xResult * AI_C_xRadToDeg;
        break;
    case AI_C_eFuncVectorSinAngle:
        if (bNull) {
            p_stNode = fn_p_stSkipThisArgument(p_stNode);
            xResult = 0.0f;
            break;
        }
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        ucAxis = (ubiU8)p_stParam->uParam.lValue;
        xCx = R3_FMS(stA.xY, stB.xZ, stA.xZ * stB.xY);
        xCy = R3_FMS(stA.xZ, stB.xX, stA.xX * stB.xZ);
        xCz = R3_FMS(stA.xX, stB.xY, stA.xY * stB.xX);
        xResult = AI_fn_xInlineSqrt(xCz * xCz + (xCx * xCx + xCy * xCy));
        if (ucAxis == AI_C_ucAxisZ)
            xCross = xCz;
        else if (ucAxis == AI_C_ucAxisX)
            xCross = xCx;
        else if (ucAxis == AI_C_ucAxisY)
            xCross = xCy;
        else
            xCross = 0.0f;
        if (xCross < 0.0f)
            xResult = AI_fn_xNegBits(xResult);
        if (xResult > 1.0f)
            xResult = 1.0f;
        else if (xResult < -1.0f)
            xResult = -1.0f;
        break;
    default:
        return p_stNode;
    }
    p_stParam->uParam.xValue = xResult;
    p_stParam->eType = AI_C_eGetSetTypeReal;
    return p_stNode;
}
