/*
 * cam_cine.c — méta-actions de caméra « cinématique » de l'IA (CamCine…) : chaque image, la caméra se place, vise
 * ou tourne d'après les paramètres de l'action en cours, jusqu'à la fin de sa durée.
 * Paramètres de l'action : vecteurs 0 à 2, réel 2, entiers 3 (début) à 5 (durée).
 */
#include "ai_interp.h"
#include "../cam/cam.h"

ubiS32 fn_lGetActionParamlValue(ubiU8 ucParam, HIE_tdstSuperObject *hSO);
MTH_tdxReal fn_xGetActionParamxValue(ubiU8 ucParam, HIE_tdstSuperObject *hSO);
MTH3D_tdstVector *fn_p_stGetActionParamp_stVertex(ubiU8 ucParam, HIE_tdstSuperObject *hSO);
void fn_vSetActionParamp_stVertex(ubiU8 ucParam, HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stVertex);
void fnv_TurnAWithB(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB,
                    MTH3D_tdstVector *p_stAxis, MTH3D_tdstVector *p_stC, MTH_tdxReal xAngle, int lStart,
                    int lDuration);

/* Rotation (angle, axe) */
typedef struct MTH_stRotation {
    MTH_tdxReal xAngle;                    /* +0x00 */
    MTH3D_tdstVector stAxis;               /* +0x04 */
} MTH_stRotation;

MTH_tdxReal CAM_fn_xComputeRotation(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, MTH3D_tdstVector *p_stAxis);
ubiU32 fn_ulDetermineUsefulDT(void);
MTH3D_tdstVector *MTH_p_stRotationMulVector(MTH_stRotation *p_stRotation, MTH3D_tdstVector *p_stSrc,
                                            MTH3D_tdstVector *p_stDst);
void fnv_MoveAToB(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB,
                  MTH3D_tdstVector *p_stCurrent, int lStart, int lDuration);

/* Résultats d'une méta-action */
#define AI_C_ucMetaActionContinue 1
#define AI_C_ucMetaActionEnd 4

/* Bits du jeu standard (vue partielle) */
typedef struct AI_tdstStandardGameView {
    ubiU8 aUnknown00[0x20];
    ubiU32 ulCustomBits;                   /* +0x20 */
} AI_tdstStandardGameView;
#define AI_C_ulCustomBitCineCamera 0x8000u   /* caméra pilotée par une action cinématique (supposé) */

/* Indices des paramètres de l'action */
#define CINE_C_ucParamVertex0 0
#define CINE_C_ucParamVertex1 1
#define CINE_C_ucParamVertex2 2
#define CINE_C_ucParamAngle 2
#define CINE_C_ucParamStart 3
#define CINE_C_ucParamDuration4 4
#define CINE_C_ucParamDuration5 5

/* La durée de l'action (lValue(ucStart) + lValue(ucDuration)) est-elle écoulée ? */
static ubiU8 fn_bCineActionEnded(HIE_tdstSuperObject *hSO, ubiU8 ucStart, ubiU8 ucDuration)
{
    ubiS32 lStart = fn_lGetActionParamlValue(ucStart, hSO);
    ubiS32 lEnd = fn_lGetActionParamlValue(ucDuration, hSO) + lStart;

    return !(AI_g_stEngineStructure.ulCurrentTimerCount < (ubiU32)lEnd);
}

/* Fin de l'action : la caméra n'est plus pilotée */
static ubiU8 fn_ucEndCineAction(HIE_tdstSuperObject *hSO)
{
    ((AI_tdstStandardGameView *)AI_M_p_stEngineObject(hSO)->h_StandardGame)->ulCustomBits &=
        ~AI_C_ulCustomBitCineCamera;
    return AI_C_ucMetaActionEnd;
}

static void fn_vSetUp(MTH3D_tdstVector *p_stUp)
{
    p_stUp->xX = 0.0f;
    p_stUp->xY = 0.0f;
    p_stUp->xZ = 1.0f;
}

static void fn_vCopyVector(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc)
{
    R3_CopyWord(&p_stDst->xX, &p_stSrc->xX);
    R3_CopyWord(&p_stDst->xY, &p_stSrc->xY);
    R3_CopyWord(&p_stDst->xZ, &p_stSrc->xZ);
}

/* Paramètre vecteur recopié composante par composante (le paramètre est recherché pour chacune) */
static void fn_vGetVertexParam(MTH3D_tdstVector *p_stDst, ubiU8 ucParam, HIE_tdstSuperObject *hSO)
{
    R3_CopyWord(&p_stDst->xX, &fn_p_stGetActionParamp_stVertex(ucParam, hSO)->xX);
    R3_CopyWord(&p_stDst->xY, &fn_p_stGetActionParamp_stVertex(ucParam, hSO)->xY);
    R3_CopyWord(&p_stDst->xZ, &fn_p_stGetActionParamp_stVertex(ucParam, hSO)->xZ);
}

/* Position de la caméra (translation de sa matrice globale) */
static MTH3D_tdstVector *fn_p_stCameraPosition(HIE_tdstSuperObject *hSO)
{
    return (MTH3D_tdstVector *)&((MAT_tdstTransformation *)hSO->hGlobalMatrix)->stTransformMatrix.stCol_3;
}

/* 0x793d0 — caméra en A visant B : rien à faire jusqu'à la fin de la durée (début : entier 2, durée : entier 3) */
ubiU8 fn_ucCamCinePosATgtB(HIE_tdstSuperObject *hSO)
{
    if (!fn_bCineActionEnded(hSO, 2, 3))
        return AI_C_ucMetaActionContinue;
    return fn_ucEndCineAction(hSO);
}

/* Rotation de la cible autour de la position (TgtV / TgtH) ; bVertical : axe de rotation = premier axe de la
 * caméra (sinon le troisième) */
static ubiU8 fn_ucTurnTarget(HIE_tdstSuperObject *hSO, ubiU8 bVertical)
{
    MTH3D_tdstVector stPos, stTarget, stAxis, stUp;
    ubiS32 lDuration, lStart;
    MTH_tdxReal xAngle;

    if (fn_bCineActionEnded(hSO, CINE_C_ucParamStart, CINE_C_ucParamDuration5))
        return fn_ucEndCineAction(hSO);
    fn_vCopyVector(&stPos, fn_p_stCameraPosition(hSO));
    if (bVertical)
        MAT_fn_vGetRotationVectors(hSO->hGlobalMatrix, &stAxis, &stTarget, &stTarget);
    else
        MAT_fn_vGetRotationVectors(hSO->hGlobalMatrix, &stTarget, &stTarget, &stAxis);
    fn_vGetVertexParam(&stTarget, CINE_C_ucParamVertex1, hSO);
    lDuration = fn_lGetActionParamlValue(CINE_C_ucParamDuration4, hSO);
    lStart = fn_lGetActionParamlValue(CINE_C_ucParamStart, hSO);
    xAngle = fn_xGetActionParamxValue(CINE_C_ucParamAngle, hSO);
    fnv_TurnAWithB(hSO, &stTarget, &stPos, &stAxis, fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex0, hSO),
                   xAngle, lStart, lDuration);
    fn_vSetUp(&stUp);
    CAM_fn_vForceCameraTgt(hSO, &stTarget, &stUp);
    fn_vSetActionParamp_stVertex(CINE_C_ucParamVertex0, hSO, &stTarget);
    return AI_C_ucMetaActionContinue;
}

/* Rotation de la position autour de la cible (PosV / PosH) */
static ubiU8 fn_ucTurnPosition(HIE_tdstSuperObject *hSO, ubiU8 bVertical)
{
    MTH3D_tdstVector stPos, stCamera, stAxis;
    ubiS32 lDuration, lStart;
    MTH_tdxReal xAngle;

    if (fn_bCineActionEnded(hSO, CINE_C_ucParamStart, CINE_C_ucParamDuration5))
        return fn_ucEndCineAction(hSO);
    fn_vCopyVector(&stPos, fn_p_stCameraPosition(hSO));
    if (bVertical)
        MAT_fn_vGetRotationVectors(hSO->hGlobalMatrix, &stAxis, &stCamera, &stCamera);
    else
        MAT_fn_vGetRotationVectors(hSO->hGlobalMatrix, &stCamera, &stCamera, &stAxis);
    fn_vGetVertexParam(&stCamera, CINE_C_ucParamVertex0, hSO);
    lDuration = fn_lGetActionParamlValue(CINE_C_ucParamDuration4, hSO);
    lStart = fn_lGetActionParamlValue(CINE_C_ucParamStart, hSO);
    xAngle = fn_xGetActionParamxValue(CINE_C_ucParamAngle, hSO);
    fnv_TurnAWithB(hSO, &stCamera, fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex1, hSO), &stAxis, &stPos,
                   xAngle, lStart, lDuration);
    CAM_fn_vForceCameraPos(hSO, &stCamera);
    fn_vSetUp(&stCamera);
    CAM_fn_vForceCameraTgt(hSO, fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex1, hSO), &stCamera);
    return AI_C_ucMetaActionContinue;
}

/* 0x78a10 — la cible tourne autour de la caméra, verticalement */
ubiU8 fn_ucCamCinePosATgtBTurnTgtV(HIE_tdstSuperObject *hSO)
{
    return fn_ucTurnTarget(hSO, 1);
}

/* 0x78c00 — la cible tourne autour de la caméra, horizontalement */
ubiU8 fn_ucCamCinePosATgtBTurnTgtH(HIE_tdstSuperObject *hSO)
{
    return fn_ucTurnTarget(hSO, 0);
}

/* 0x78df0 — la caméra tourne autour de la cible, verticalement */
ubiU8 fn_ucCamCinePosATgtBTurnPosV(HIE_tdstSuperObject *hSO)
{
    return fn_ucTurnPosition(hSO, 1);
}

/* 0x78fe0 — la caméra tourne autour de la cible, horizontalement */
ubiU8 fn_ucCamCinePosATgtBTurnPosH(HIE_tdstSuperObject *hSO)
{
    return fn_ucTurnPosition(hSO, 0);
}

/* 0x791d0 — caméra fixe en A, cible qui se déplace de B (vecteur 1) vers C (vecteur 2) */
ubiU8 fn_ucCamCinePosAMoveTgtBToC(HIE_tdstSuperObject *hSO)
{
    MTH3D_tdstVector stTarget, stCurrent, stUp;
    ubiS32 lDuration, lStart;

    if (fn_bCineActionEnded(hSO, CINE_C_ucParamStart, CINE_C_ucParamDuration5)) {
        fn_vSetUp(&stUp);
        CAM_fn_vForceCameraTgt(hSO, fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex2, hSO), &stUp);
        return fn_ucEndCineAction(hSO);
    }
    fn_vGetVertexParam(&stCurrent, CINE_C_ucParamVertex0, hSO);
    fn_vGetVertexParam(&stTarget, CINE_C_ucParamVertex2, hSO);
    lDuration = fn_lGetActionParamlValue(CINE_C_ucParamDuration4, hSO);
    lStart = fn_lGetActionParamlValue(CINE_C_ucParamStart, hSO);
    fnv_MoveAToB(hSO, fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex1, hSO), &stTarget, &stCurrent, lStart,
                 lDuration);
    fn_vSetUp(&stUp);
    CAM_fn_vForceCameraTgt(hSO, &stTarget, &stUp);
    fn_vSetActionParamp_stVertex(CINE_C_ucParamVertex0, hSO, &stTarget);
    return AI_C_ucMetaActionContinue;
}

/* 0x797e0 — caméra qui se déplace de A (vecteur 0) vers B (vecteur 1) en visant C (vecteur 2) */
ubiU8 fn_ucCamCineMoveAToBTgtC(HIE_tdstSuperObject *hSO)
{
    MTH3D_tdstVector stPos, stCamera;
    ubiS32 lDuration, lStart;

    if (fn_bCineActionEnded(hSO, CINE_C_ucParamStart, CINE_C_ucParamDuration5)) {
        CAM_fn_vForceCameraPos(hSO, fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex1, hSO));
        fn_vSetUp(&stCamera);
        CAM_fn_vForceCameraTgt(hSO, fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex2, hSO), &stCamera);
        return fn_ucEndCineAction(hSO);
    }
    fn_vCopyVector(&stPos, fn_p_stCameraPosition(hSO));
    fn_vGetVertexParam(&stCamera, CINE_C_ucParamVertex1, hSO);
    lDuration = fn_lGetActionParamlValue(CINE_C_ucParamDuration4, hSO);
    lStart = fn_lGetActionParamlValue(CINE_C_ucParamStart, hSO);
    fnv_MoveAToB(hSO, fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex0, hSO), &stCamera, &stPos, lStart,
                 lDuration);
    CAM_fn_vForceCameraPos(hSO, &stCamera);
    fn_vSetUp(&stCamera);
    CAM_fn_vForceCameraTgt(hSO, fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex2, hSO), &stCamera);
    return AI_C_ucMetaActionContinue;
}

/* p_stDst = p_stA - p_stB (composantes calculées y, z, x comme l'original) */
static void fn_vSubVector(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB)
{
    MTH_tdxReal xY = p_stA->xY - p_stB->xY;
    MTH_tdxReal xZ = p_stA->xZ - p_stB->xZ;
    MTH_tdxReal xX = p_stA->xX - p_stB->xX;

    p_stDst->xY = xY;
    p_stDst->xZ = xZ;
    p_stDst->xX = xX;
}

/* 0x79e90 — fait tourner A autour de B (axe p_stAxis) pendant l'action : l'angle total xAngle est réparti sur
 * lStart ms, avec rampes d'accélération et de décélération de lDuration ms, et multiplié par la durée de
 * l'image ; C donne la direction de référence (le résultat de CAM_fn_xComputeRotation n'est pas utilisé) */
void fnv_TurnAWithB(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB,
                    MTH3D_tdstVector *p_stAxis, MTH3D_tdstVector *p_stC, MTH_tdxReal xAngle, int lStart,
                    int lDuration)
{
    MTH3D_tdstVector stCB, stAB;
    MTH_stRotation stRotation;
    MTH_tdxReal xSpeed;
    ubiS32 lElapsed;

    fn_vSubVector(&stCB, p_stC, p_stB);
    CAM_fn_vComputeProjection(&stCB, &stCB, p_stAxis);
    fn_vSubVector(&stAB, p_stA, p_stB);
    CAM_fn_vComputeProjection(&stAB, &stAB, p_stAxis);
    CAM_fn_xComputeRotation(&stAB, &stCB, NULL);
    xSpeed = xAngle / (MTH_tdxReal)lStart;
    lElapsed = (ubiS32)(AI_g_stEngineStructure.ulCurrentTimerCount - (ubiU32)fn_lGetActionParamlValue(5, hSO));
    if (lElapsed < lDuration)
        xSpeed = (MTH_tdxReal)lElapsed * (xSpeed / (MTH_tdxReal)lDuration);
    if (lElapsed > lStart - lDuration)
        xSpeed = (MTH_tdxReal)lElapsed * -(xSpeed / (MTH_tdxReal)lDuration)
                 + ((MTH_tdxReal)lStart * xSpeed) / (MTH_tdxReal)lDuration;
    R3_CopyWord(&stRotation.stAxis.xX, &p_stAxis->xX);
    R3_CopyWord(&stRotation.stAxis.xY, &p_stAxis->xY);
    R3_CopyWord(&stRotation.stAxis.xZ, &p_stAxis->xZ);
    stRotation.xAngle = xSpeed * (MTH_tdxReal)fn_ulDetermineUsefulDT();
    fn_vSubVector(&stCB, p_stC, p_stB);
    MTH_p_stRotationMulVector(&stRotation, &stCB, p_stA);
    {
        MTH_tdxReal xX = p_stA->xX + p_stB->xX, xY = p_stA->xY + p_stB->xY, xZ = p_stA->xZ + p_stB->xZ;
        p_stA->xX = xX;
        p_stA->xY = xY;
        p_stA->xZ = xZ;
    }
}
