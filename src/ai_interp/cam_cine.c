/*
 * cam_cine.c — méta-actions de caméra « cinématique » de l'IA (CamCine…) : chaque image, la caméra se place, vise
 * ou tourne d'après les paramètres de l'action en cours, jusqu'à la fin de sa durée.
 * Paramètres de l'action : vecteurs 0 à 2, réel 2, entiers 3 (début) à 5 (durée).
 *
 * EN: cam_cine.c — AI "cinematic" camera meta-actions (CamCine…): each frame, the camera places itself, aims or
 * rotates according to the parameters of the current action, until the end of its duration.
 * Action parameters: vectors 0 to 2, float 2, integers 3 (start) to 5 (duration).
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

/* Rotation (angle, axe) : MTH_stRotation, src/mth/mth.h | EN: Rotation (angle, axis): MTH_stRotation, src/mth/mth.h */

MTH_tdxReal CAM_fn_xComputeRotation(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, MTH3D_tdstVector *p_stAxis);
ubiU32 fn_ulDetermineUsefulDT(void);
MTH3D_tdstVector *MTH_p_stRotationMulVector(MTH_stRotation *p_stRotation, MTH3D_tdstVector *p_stSrc,
                                            MTH3D_tdstVector *p_stDst);
void fnv_MoveAToB(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB,
                  MTH3D_tdstVector *p_stCurrent, int lStart, int lDuration);

/* Résultats d'une méta-action | EN: Results of a meta-action */
#define AI_C_ucMetaActionContinue 1
#define AI_C_ucMetaActionEnd 4

/* Bits de tdstStandardGame.ulCustomBits | EN: Bits of tdstStandardGame.ulCustomBits */
#define AI_C_ulCustomBitCineCamera 0x8000u   /* caméra pilotée par une action cinématique (supposé)
                                              * EN: camera driven by a cinematic action (assumed) */

/* Indices des paramètres de l'action | EN: Indices of the action's parameters */
#define CINE_C_ucParamVertex0 0
#define CINE_C_ucParamVertex1 1
#define CINE_C_ucParamVertex2 2
#define CINE_C_ucParamAngle 2
#define CINE_C_ucParamStart 3
#define CINE_C_ucParamDuration4 4
#define CINE_C_ucParamDuration5 5

/* La durée de l'action (lValue(ucStart) + lValue(ucDuration)) est-elle écoulée ?
 * EN: Has the duration of the action (lValue(ucStart) + lValue(ucDuration)) elapsed? */
static ubiU8 fn_bCineActionEnded(HIE_tdstSuperObject *hSO, ubiU8 ucStart, ubiU8 ucDuration)
{
    ubiS32 lStart = fn_lGetActionParamlValue(ucStart, hSO);
    ubiS32 lEnd = fn_lGetActionParamlValue(ucDuration, hSO) + lStart;

    return !(GAM_g_stEngineStructure.ulCurrentTimerCount < (ubiU32)lEnd);
}

/* Fin de l'action : la caméra n'est plus pilotée | EN: End of the action: the camera is no longer driven */
static ubiU8 fn_ucEndCineAction(HIE_tdstSuperObject *hSO)
{
    M_hEngineObject(hSO)->h_StandardGame->ulCustomBits &=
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

/* Paramètre vecteur recopié composante par composante (le paramètre est recherché pour chacune)
 * EN: Vector parameter copied component by component (the parameter is looked up for each one) */
static void fn_vGetVertexParam(MTH3D_tdstVector *p_stDst, ubiU8 ucParam, HIE_tdstSuperObject *hSO)
{
    R3_CopyWord(&p_stDst->xX, &fn_p_stGetActionParamp_stVertex(ucParam, hSO)->xX);
    R3_CopyWord(&p_stDst->xY, &fn_p_stGetActionParamp_stVertex(ucParam, hSO)->xY);
    R3_CopyWord(&p_stDst->xZ, &fn_p_stGetActionParamp_stVertex(ucParam, hSO)->xZ);
}

/* Position de la caméra (translation de sa matrice globale) | EN: Camera position (translation of its global matrix) */
static MTH3D_tdstVector *fn_p_stCameraPosition(HIE_tdstSuperObject *hSO)
{
    return (MTH3D_tdstVector *)&((MAT_tdstTransformation *)hSO->hGlobalMatrix)->stTransformMatrix.stCol_3;
}

/* 0x793d0 — caméra en A visant B : rien à faire jusqu'à la fin de la durée (début : entier 2, durée : entier 3)
 * EN: camera at A aiming at B: nothing to do until the end of the duration (start: integer 2, duration:
 * integer 3) */
ubiU8 fn_ucCamCinePosATgtB(HIE_tdstSuperObject *hSO)
{
    if (!fn_bCineActionEnded(hSO, 2, 3))
        return AI_C_ucMetaActionContinue;
    return fn_ucEndCineAction(hSO);
}

/* Rotation de la cible autour de la position (TgtV / TgtH) ; bVertical : axe de rotation = premier axe de la
 * caméra (sinon le troisième)
 * EN: Rotation of the target around the position (TgtV / TgtH); bVertical: rotation axis = first axis of the
 * camera (otherwise the third) */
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

/* Rotation de la position autour de la cible (PosV / PosH)
 * EN: Rotation of the position around the target (PosV / PosH) */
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

/* 0x78a10 — la cible tourne autour de la caméra, verticalement
 * EN: the target rotates around the camera, vertically */
ubiU8 fn_ucCamCinePosATgtBTurnTgtV(HIE_tdstSuperObject *hSO)
{
    return fn_ucTurnTarget(hSO, 1);
}

/* 0x78c00 — la cible tourne autour de la caméra, horizontalement
 * EN: the target rotates around the camera, horizontally */
ubiU8 fn_ucCamCinePosATgtBTurnTgtH(HIE_tdstSuperObject *hSO)
{
    return fn_ucTurnTarget(hSO, 0);
}

/* 0x78df0 — la caméra tourne autour de la cible, verticalement
 * EN: the camera rotates around the target, vertically */
ubiU8 fn_ucCamCinePosATgtBTurnPosV(HIE_tdstSuperObject *hSO)
{
    return fn_ucTurnPosition(hSO, 1);
}

/* 0x78fe0 — la caméra tourne autour de la cible, horizontalement
 * EN: the camera rotates around the target, horizontally */
ubiU8 fn_ucCamCinePosATgtBTurnPosH(HIE_tdstSuperObject *hSO)
{
    return fn_ucTurnPosition(hSO, 0);
}

/* 0x791d0 — caméra fixe en A, cible qui se déplace de B (vecteur 1) vers C (vecteur 2)
 * EN: camera fixed at A, target moving from B (vector 1) to C (vector 2) */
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

/* 0x797e0 — caméra qui se déplace de A (vecteur 0) vers B (vecteur 1) en visant C (vecteur 2)
 * EN: camera moving from A (vector 0) to B (vector 1) while aiming at C (vector 2) */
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

/* p_stDst = p_stA - p_stB (composantes calculées y, z, x comme l'original)
 * EN: p_stDst = p_stA - p_stB (components computed y, z, x like the original) */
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
 * l'image ; C donne la direction de référence (le résultat de CAM_fn_xComputeRotation n'est pas utilisé)
 * EN: rotates A around B (axis p_stAxis) during the action: the total angle xAngle is spread over lStart ms,
 * with acceleration and deceleration ramps of lDuration ms, and multiplied by the frame duration; C gives
 * the reference direction (the result of CAM_fn_xComputeRotation is not used) */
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
    lElapsed = (ubiS32)(GAM_g_stEngineStructure.ulCurrentTimerCount - (ubiU32)fn_lGetActionParamlValue(5, hSO));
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

/* ---- Procédures d'initialisation des méta-actions de caméra cinématique ----
 * EN: ---- Initialization procedures of the cinematic camera meta-actions ---- */

void fn_vSetActionParamlValue(ubiU8 ucParam, HIE_tdstSuperObject *hSO, ubiS32 lValue);
void fn_vSetActionParamxValue(ubiU8 ucParam, HIE_tdstSuperObject *hSO, MTH_tdxReal xValue);

/* Identifiants des procédures CamCine… (correspondance avec les méta-actions supposée d'après les paramètres)
 * EN: Identifiers of the CamCine… procedures (mapping to the meta-actions assumed from the parameters) */
#define CINE_C_eProcMove_5 5                 /* 5, 6 : déplacement de A vers B en visant C (MoveAToBTgtC)
                                              * EN: 5, 6: movement from A to B while aiming at C (MoveAToBTgtC) */
#define CINE_C_eProcMove_6 6
#define CINE_C_eProcPosATgtB 7               /* position A, cible B, durée (PosATgtB)
                                              * EN: position A, target B, duration (PosATgtB) */
#define CINE_C_eProcMoveTgt 8                /* cible qui va de B vers C (PosAMoveTgtBToC) : B recopiée en vecteur 0
                                              * EN: target going from B to C (PosAMoveTgtBToC): B copied into vector
                                              * 0 */
#define CINE_C_eProcTurn_9 9                 /* 9 à 12 : rotations (angle en réel 2)
                                              * EN: 9 to 12: rotations (angle in float 2) */
#define CINE_C_eProcTurnTgt_10 10            /* 10, 12 : rotation de la cible, recopiée en vecteur 0
                                              * EN: 10, 12: rotation of the target, copied into vector 0 */
#define CINE_C_eProcTurn_11 11
#define CINE_C_eProcTurnTgt_12 12

/* Argument évalué, converti en entier s'il est réel (troncature, fctiwz)
 * EN: Evaluated argument, converted to integer if it is a float (truncation, fctiwz) */
static ubiS32 fn_lParamToLong(tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        return R3_FloatToS32(p_stParam->uParam.xValue);
    return p_stParam->uParam.lValue;
}

/* Évalue le prochain argument et le range comme vecteur ucParam de l'action
 * EN: Evaluates the next argument and stores it as vector ucParam of the action */
static tdstNodeInterpret *fn_p_stEvalVertexParam(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                 tdstGetSetParam *p_stParam, ubiU8 ucParam)
{
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    fn_vSetActionParamp_stVertex(ucParam, hSO, &p_stParam->uParam.stVector);
    return p_stNode;
}

/* Évalue le prochain argument et le range comme entier ucParam de l'action
 * EN: Evaluates the next argument and stores it as integer ucParam of the action */
static tdstNodeInterpret *fn_p_stEvalLongParam(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                               tdstGetSetParam *p_stParam, ubiU8 ucParam)
{
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    fn_vSetActionParamlValue(ucParam, hSO, fn_lParamToLong(p_stParam));
    return p_stNode;
}

/* 0x799e0 — initialise une méta-action de caméra cinématique : la caméra passe sous le contrôle de l'action,
 * les arguments sont rangés dans les paramètres de l'action (heure de début en dernier), puis la caméra est
 * placée sur sa position et sa cible de départ
 * EN: initializes a cinematic camera meta-action: the camera comes under the control of the action, the
 * arguments are stored in the action's parameters (start time last), then the camera is placed at its
 * starting position and target */
tdstNodeInterpret *fn_p_stCamCineInit(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    MTH3D_tdstVector stUp;
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;

    M_hEngineObject(hSO)->h_StandardGame->ulCustomBits |= AI_C_ulCustomBitCineCamera;
    fn_vSetUp(&stUp);
    switch (eProcId) {
    case CINE_C_eProcMove_5:
    case CINE_C_eProcMove_6:
    case CINE_C_eProcMoveTgt:
        p_stNode = fn_p_stEvalVertexParam(hSO, p_stNode, &stParam, CINE_C_ucParamVertex0);
        p_stNode = fn_p_stEvalVertexParam(hSO, p_stNode, &stParam, CINE_C_ucParamVertex1);
        p_stNode = fn_p_stEvalVertexParam(hSO, p_stNode, &stParam, CINE_C_ucParamVertex2);
        p_stNode = fn_p_stEvalLongParam(hSO, p_stNode, &stParam, 3);
        p_stNode = fn_p_stEvalLongParam(hSO, p_stNode, &stParam, 4);
        fn_vSetActionParamlValue(5, hSO, (ubiS32)GAM_g_stEngineStructure.ulCurrentTimerCount);
        CAM_fn_vForceCameraPos(hSO, fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex0, hSO));
        if (eProcId == CINE_C_eProcMoveTgt) {
            CAM_fn_vForceCameraTgt(hSO, fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex1, hSO), &stUp);
            fn_vSetActionParamp_stVertex(CINE_C_ucParamVertex0, hSO,
                                         fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex1, hSO));
        } else {
            CAM_fn_vForceCameraTgt(hSO, fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex2, hSO), &stUp);
        }
        break;
    case CINE_C_eProcPosATgtB:
        p_stNode = fn_p_stEvalVertexParam(hSO, p_stNode, &stParam, CINE_C_ucParamVertex0);
        p_stNode = fn_p_stEvalVertexParam(hSO, p_stNode, &stParam, CINE_C_ucParamVertex1);
        p_stNode = fn_p_stEvalLongParam(hSO, p_stNode, &stParam, 2);
        fn_vSetActionParamlValue(3, hSO, (ubiS32)GAM_g_stEngineStructure.ulCurrentTimerCount);
        CAM_fn_vForceCameraPos(hSO, fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex0, hSO));
        CAM_fn_vForceCameraTgt(hSO, fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex1, hSO), &stUp);
        break;
    case CINE_C_eProcTurn_9:
    case CINE_C_eProcTurnTgt_10:
    case CINE_C_eProcTurn_11:
    case CINE_C_eProcTurnTgt_12:
        p_stNode = fn_p_stEvalVertexParam(hSO, p_stNode, &stParam, CINE_C_ucParamVertex0);
        p_stNode = fn_p_stEvalVertexParam(hSO, p_stNode, &stParam, CINE_C_ucParamVertex1);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vSetActionParamxValue(CINE_C_ucParamAngle, hSO, stParam.uParam.xValue);
        p_stNode = fn_p_stEvalLongParam(hSO, p_stNode, &stParam, CINE_C_ucParamStart);
        p_stNode = fn_p_stEvalLongParam(hSO, p_stNode, &stParam, CINE_C_ucParamDuration4);
        fn_vSetActionParamlValue(CINE_C_ucParamDuration5, hSO, (ubiS32)GAM_g_stEngineStructure.ulCurrentTimerCount);
        CAM_fn_vForceCameraPos(hSO, fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex0, hSO));
        CAM_fn_vForceCameraTgt(hSO, fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex1, hSO), &stUp);
        if (eProcId == CINE_C_eProcTurnTgt_10 || eProcId == CINE_C_eProcTurnTgt_12)
            fn_vSetActionParamp_stVertex(CINE_C_ucParamVertex0, hSO,
                                         fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex1, hSO));
        break;
    }
    return p_stNode;
}
