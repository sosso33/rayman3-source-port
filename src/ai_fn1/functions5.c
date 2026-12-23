/*
 * functions5.c — fonctions de l'IA (suite) : distances, angles, positions des persos et des points de passage.
 * EN: functions5.c — AI functions (continued): distances, angles, positions of characters and waypoints.
 */
#include "ai_fn1.h"

#define M_FuncId(p_stNode) ((p_stNode)[-1].lParam)
#define M_SuperObjectOfPerso(lValue) \
    fn_h_StandardGameGetSuperObject(((tdstEngineObject *)(lValue))->h_StandardGame)
#define M_GlobalMatrix(hSO) ((MAT_tdstTransformation *)(hSO)->hGlobalMatrix)
#define M_GlobalPosition(hSO) ((MTH3D_tdstVector *)&M_GlobalMatrix(hSO)->stTransformMatrix.stCol_3)

#define AI_C_xRadToDeg 57.295780181884766f
#define AI_C_x2Pi 6.2831854820251465f
#define AI_C_xMaxDistance 3.4028220466166163e+38f   /* 0x7f7ffff8 : distance rendue pour un perso nul
                                                     * EN: distance returned for a null character */

extern double sqrt(double x);

static void fn_vSetReal(tdstGetSetParam *p_stParam, MTH_tdxReal xValue)
{
    p_stParam->uParam.xValue = xValue;
    p_stParam->eType = AI_C_eGetSetTypeReal;
}

/* Inverse de la racine carrée : estimation (frsqrte, rendue exacte par le banc ; voir ai_fn2) puis deux
 * itérations de Newton, comme l'original
 * EN: Inverse square root: estimate (frsqrte, made exact by the test bench; see ai_fn2) then two
 * Newton iterations, like the original */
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

/* Racine carrée en ligne de l'original : 0 et 1 rendus tels quels
 * EN: Original's inline square root: 0 and 1 returned as is */
static MTH_tdxReal fn_xSqrt(MTH_tdxReal xSq)
{
    if (0.0f == xSq || 1.0f == xSq)
        return xSq;
    return xSq * fn_xInvSqrt(xSq);
}

/* Distance entre deux points (dz² ajouté en dernier) | EN: Distance between two points (dz² added last) */
static MTH_tdxReal fn_xDistance(MTH3D_tdstVector *p_stTo, MTH3D_tdstVector *p_stFrom)
{
    MTH_tdxReal xDX = p_stTo->xX - p_stFrom->xX;
    MTH_tdxReal xDY = p_stTo->xY - p_stFrom->xY;
    MTH_tdxReal xDZ = p_stTo->xZ - p_stFrom->xZ;

    return fn_xSqrt(xDZ * xDZ + (xDX * xDX + xDY * xDY));
}

/* 0x3d3d0 — position du perso (0) ; écart d'angle (en degrés) entre la direction -Y du perso et la direction du
 * perso donné (2) ; distance au point de passage donné (20) ; distances étendues au perso donné (4 à 16, mode
 * selon l'identifiant)
 * EN: position of the character (0); angle difference (in degrees) between the -Y direction of the character and the
 * direction of the given character (2); distance to the given waypoint (20); extended distances to the given
 * character (4 to 16, mode according to the identifier) */
tdstNodeInterpret *fn_p_stDistanceFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                           tdstGetSetParam *p_stParam)
{
    static const ubiU8 a13_ucDistanceMode[13] = { 1, 2, 4, 3, 5, 6, 0, 129, 130, 132, 131, 133, 134 };
    ubiS32 eFuncId = M_FuncId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    HIE_tdstSuperObject *hOther;
    MTH3D_tdstVector stVector;
    MTH3D_tdstVector stDirection;
    MTH_tdxReal xAngle1, xAngle2;
    ubiU8 ucMode;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId), hSO, &hPerso);
    switch (eFuncId) {
    case 0:
        R3_CopyWord(&p_stParam->uParam.stVector.xX, &M_GlobalPosition(hPerso)->xX);
        R3_CopyWord(&p_stParam->uParam.stVector.xY, &M_GlobalPosition(hPerso)->xY);
        R3_CopyWord(&p_stParam->uParam.stVector.xZ, &M_GlobalPosition(hPerso)->xZ);
        p_stParam->eType = AI_C_eGetSetTypeVector;
        return p_stNode;
    case 2:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        hOther = M_SuperObjectOfPerso(p_stParam->uParam.pValue);
        stVector.xX = 0.0f;
        stVector.xY = -1.0f;
        stVector.xZ = 0.0f;
        MAT_fn_vApplyOnVector(&stVector, M_GlobalMatrix(hPerso), &stVector);
        xAngle1 = fn_xRealModuloAround(0.0f, AI_C_x2Pi, fn_xComputeDirectionAngle(&stVector));
        R3_CopyWord(&stVector.xX, &M_GlobalPosition(hPerso)->xX);
        R3_CopyWord(&stVector.xY, &M_GlobalPosition(hPerso)->xY);
        R3_CopyWord(&stVector.xZ, &M_GlobalPosition(hPerso)->xZ);
        R3_CopyWord(&stDirection.xX, &M_GlobalPosition(hOther)->xX);
        R3_CopyWord(&stDirection.xY, &M_GlobalPosition(hOther)->xY);
        R3_CopyWord(&stDirection.xZ, &M_GlobalPosition(hOther)->xZ);
        stDirection.xX = stDirection.xX - stVector.xX;
        stDirection.xY = stDirection.xY - stVector.xY;
        stDirection.xZ = stDirection.xZ - stVector.xZ;
        xAngle2 = fn_xRealModuloAround(0.0f, AI_C_x2Pi, fn_xComputeDirectionAngle(&stDirection));
        fn_vSetReal(p_stParam, AI_C_xRadToDeg * fn_xComputeBestEcartDirectionAngle(xAngle1, xAngle2));
        return p_stNode;
    case 20:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        fn_vSetReal(p_stParam, fn_xDistanceBetweenPersoAndWP(hPerso, (void *)p_stParam->uParam.pValue));
        return p_stNode;
    }
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    hOther = M_SuperObjectOfPerso(p_stParam->uParam.pValue);
    ucMode = (ubiU32)(eFuncId - 4) <= 12 ? a13_ucDistanceMode[eFuncId - 4] : 0;
    fn_vSetReal(p_stParam, fn_xExtendedDistanceBetweenPerso(hPerso, hOther, ucMode));
    return p_stNode;
}

/* 0x3d700 — position absolue d'un point de passage (calculée s'il est attaché à un super-objet ; nulle si pas
 * de point de passage)
 * EN: absolute position of a waypoint (computed if it is attached to a superobject; zero if no
 * waypoint) */
tdstNodeInterpret *fn_p_stGetWpAbsolutePosition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                tdstGetSetParam *p_stParam)
{
    WP_tdstWayPoint *p_stWayPoint;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    p_stWayPoint = (WP_tdstWayPoint *)p_stParam->uParam.pValue;
    if (p_stWayPoint == NULL) {
        p_stParam->uParam.stVector.xX = 0.0f;
        p_stParam->uParam.stVector.xY = 0.0f;
        p_stParam->uParam.stVector.xZ = 0.0f;
    } else if (p_stWayPoint->m_hSuperObject != NULL) {
        WP_fnv_WayPoint_ComputeLocation(p_stWayPoint, &p_stParam->uParam.stVector);
    } else {
        R3_CopyWord(&p_stParam->uParam.stVector.xX, &p_stWayPoint->m_stVertex.xX);
        R3_CopyWord(&p_stParam->uParam.stVector.xY, &p_stWayPoint->m_stVertex.xY);
        R3_CopyWord(&p_stParam->uParam.stVector.xZ, &p_stWayPoint->m_stVertex.xZ);
    }
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return p_stNode;
}

/* 0x3e7c0 */
tdstNodeInterpret *fn_p_stGetRadiusWP(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                      tdstGetSetParam *p_stParam)
{
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    fn_vSetReal(p_stParam, WP_fnx_WayPoint_GetRadius((void *)p_stParam->uParam.pValue));
    return p_stNode;
}

/* 0x3e930 — position absolue du perso (translation de sa matrice globale)
 * EN: absolute position of the character (translation of its global matrix) */
tdstNodeInterpret *fn_p_stGetPersoAbsolutePosition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                   tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hPerso;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(M_FuncId(p_stNode)), hSO, &hPerso);
    R3_CopyWord(&p_stParam->uParam.stVector.xX, &M_GlobalPosition(hPerso)->xX);
    R3_CopyWord(&p_stParam->uParam.stVector.xY, &M_GlobalPosition(hPerso)->xY);
    R3_CopyWord(&p_stParam->uParam.stVector.xZ, &M_GlobalPosition(hPerso)->xZ);
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return p_stNode;
}

/* 0x3ea40 — distance entre le perso et le perso donné (perso nul, lu comme réel nul : distance maximale)
 * EN: distance between the character and the given character (null character, read as null float: maximum distance) */
tdstNodeInterpret *fn_p_stDistanceToPerso(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                          tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hPerso;
    HIE_tdstSuperObject *hOther;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(M_FuncId(p_stNode)), hSO, &hPerso);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    if (0.0f == p_stParam->uParam.xValue) {
        fn_vSetReal(p_stParam, AI_C_xMaxDistance);
        return p_stNode;
    }
    hOther = M_SuperObjectOfPerso(p_stParam->uParam.pValue);
    fn_vSetReal(p_stParam, fn_xDistance(M_GlobalPosition(hOther), M_GlobalPosition(hPerso)));
    return p_stNode;
}

/* 0x3ec00 — distance entre les centres des volumes de collision des deux persos (à défaut, leurs positions)
 * EN: distance between the centers of the collision volumes of the two characters (failing that, their positions) */
tdstNodeInterpret *fn_p_stDistanceToPersoCenter(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hPerso;
    HIE_tdstSuperObject *hOther;
    MTH3D_tdstVector stCenterOther;
    MTH3D_tdstVector stCenterPerso;
    MTH3D_tdstVector *p_stOther;
    MTH3D_tdstVector *p_stPerso;
    MTH3D_tdstVector *p_stVolumePerso;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(M_FuncId(p_stNode)), hSO, &hPerso);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    hOther = M_SuperObjectOfPerso(p_stParam->uParam.pValue);
    p_stVolumePerso = (MTH3D_tdstVector *)hPerso->hCollideBoundingVolume;
    if (hOther->hCollideBoundingVolume != NULL) {
        p_stOther = &stCenterOther;
        MAT_fn_vApplyOnVertex(p_stOther, M_GlobalMatrix(hOther), (MTH3D_tdstVector *)hOther->hCollideBoundingVolume);
    } else {
        p_stOther = M_GlobalPosition(hOther);
    }
    if (p_stVolumePerso != NULL) {
        p_stPerso = &stCenterPerso;
        MAT_fn_vApplyOnVertex(p_stPerso, M_GlobalMatrix(hPerso), p_stVolumePerso);
    } else {
        p_stPerso = M_GlobalPosition(hPerso);
    }
    fn_vSetReal(p_stParam, fn_xDistance(p_stOther, p_stPerso));
    return p_stNode;
}

/* 0x3ede0 — valeurs propres à Rayman 3 : score avec revisite (438), nombre de cages (439) de l'environnement
 * donné
 * EN: values specific to Rayman 3: score with revisit (438), number of cages (439) of the given
 * environment */
tdstNodeInterpret *fn_p_stR3GetValue(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                     tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    tdstGetSetParam stEnv;
    ubiU32 ulValue = 0;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stEnv);
    if (eFuncId == 439)
        ulValue = fn_ulR3GetEnvNbCage(stEnv.uParam.lValue);
    else if (eFuncId == 438)
        ulValue = fn_ulR3GetEnvScoreWithRevisit(stEnv.uParam.lValue);
    p_stParam->uParam.lValue = ulValue;
    p_stParam->eType = AI_C_eGetSetTypeBoolean;
    return p_stNode;
}
