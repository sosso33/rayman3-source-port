/*
 * cam_shooter.c — caméra « shooter » (CSH) pilotée par l'IA : paramètres communs, modes (Mario, dos, visée
 * latérale), acteurs principaux, obstacles ; accès des procédures de caméra aux informations de caméra.
 * Globales : src/ai_interp/globals.tsv.
 *
 * EN: cam_shooter.c — "shooter" camera (CSH) driven by the AI: common parameters, modes (Mario, back, strafe
 * aiming), main actors, obstacles; access of the camera procedures to the camera information.
 * Globals: src/ai_interp/globals.tsv.
 */
#include "ai_interp.h"
#include "../cam/cam.h"
#include "../platform/r3_port.h"

#include "cam_shooter.h"


ubiS32 fn_StrafeLockMode(CAM_Shooter *p_stShooter);
ubiS32 fn_MarioMode(CAM_Shooter *p_stShooter);
ubiS32 fn_BackMode(CAM_Shooter *p_stShooter);
MTH_tdxReal fn_xAngleVectorVertical(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB);
MTH_tdxReal fn_xAngleVectorXOY(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB);
ubiU8 GAM_MultiVP_fn_ucGetNumberOfPlayers(void);
void CAM_fn_vSetResetInternalFlag(tdstCineinfo *p_stCineinfo, ubiU16 *p_uwCurrent, ubiU16 *p_uwVisibility,
                                  ubiU16 *p_uwWork, ubiS32 lMode, ubiS32 lSet, ubiU16 uwFlags);

/* Constantes (table de constantes de la section de code de ces fonctions)
 * EN: Constants (constant table of the code section of these functions) */
#define CSH_C_xDefaultHeight (-0.8f)
#define CSH_C_xDefaultHeightFactor 1.2f
#define CSH_C_xMarioHeight (-0.6f)
#define CSH_C_xMarioHeightFactor 1.3f
#define CSH_C_xQuarterPi 0.7853981852531433f
#define CSH_C_x3QuarterPi 2.356194496154785f
#define CSH_C_xGCubeDistanceOn 500.0f
#define CSH_C_xGCubeDistanceOff 2000.0f

/* Caméra shooter de l'informations de caméra (indexée par le type de fenêtre de rendu)
 * EN: Shooter camera of the camera information (indexed by the render window type) */
static CAM_Shooter *fn_p_stShooterOfCineInfo(tdstCineinfo *p_stCineInfo)
{
    return &CSH_g_a_stShooter[p_stCineInfo->hCurrent->eTypeOfViewport];
}

/* La caméra du perso devient la caméra en cours | EN: The character's camera becomes the current camera */
static CAM_Shooter *fn_p_stSelectShooter(HIE_tdstSuperObject *hSO)
{
    CSH_g_p_stCurrentCineInfo = M_hEngineObject(hSO)->h_Cineinfo;
    return fn_p_stShooterOfCineInfo(CSH_g_p_stCurrentCineInfo);
}

/* 0x896c0 — procédure : mode de visée latérale bloquée ; résultat booléen
 * EN: procedure: strafe lock mode; boolean result */
tdstNodeInterpret *fn_p_StrafeLockMode(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                       tdstGetSetParam *p_stParam)
{
    p_stParam->uParam.lValue = (ubiU8)fn_StrafeLockMode(fn_p_stSelectShooter(hSO));
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode;
}

/* 0x89ca0 — procédure : mode « Mario » | EN: procedure: "Mario" mode */
tdstNodeInterpret *fn_p_MarioMode(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                  tdstGetSetParam *p_stParam)
{
    p_stParam->uParam.lValue = (ubiU8)fn_MarioMode(fn_p_stSelectShooter(hSO));
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode;
}

/* 0x8a180 — procédure : mode « de dos » | EN: procedure: "back" mode */
tdstNodeInterpret *fn_p_BackMode(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                 tdstGetSetParam *p_stParam)
{
    p_stParam->uParam.lValue = (ubiU8)fn_BackMode(fn_p_stSelectShooter(hSO));
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode;
}

/* 0x88420 — acteur principal dont hSkin est l'apparence, NULL si aucun
 * EN: main actor whose appearance is hSkin, NULL if none */
HIE_tdstSuperObject *fn_pGetMainActorFromSkin(CAM_Shooter *p_stShooter, HIE_tdstSuperObject *hSkin)
{
    ubiS32 i;

    for (i = 0; i < p_stShooter->wNbMainActors; i++)
        if (p_stShooter->a_hSkin[i] == hSkin)
            return p_stShooter->a_hMainActor[i];
    return NULL;
}

/* 0x885e0 — remet à zéro les drapeaux de la caméra | EN: resets the camera flags to zero */
void fn_ResetAllFlags(CAM_Shooter *p_stShooter)
{
    int i;

    for (i = 0; i < 13; i++)
        p_stShooter->a_ulFlags228[i] = 0;
    p_stShooter->bInComport1fc = 0;
}

/* 0x89c30 — valeurs par défaut (mode normal) | EN: default values (normal mode) */
void fn_SetDefaultValues(CAM_Shooter *p_stShooter)
{
    p_stShooter->xDefaultTheta = CSH_g_stParams.xDefaultDistance;
    p_stShooter->xMinTheta = CSH_C_xDefaultHeight;
    p_stShooter->xMaxTheta = CSH_C_xDefaultHeightFactor;
    p_stShooter->xWantedDistance = CSH_g_stParams.xDefaultSpeed;
    p_stShooter->xRetainedDistance = CSH_g_stParams.xDefaultSpeed;
}

/* 0x8a110 — valeurs par défaut (mode Mario) | EN: default values (Mario mode) */
void fn_SetDefaultValues_mario(CAM_Shooter *p_stShooter)
{
    p_stShooter->xDefaultTheta = CSH_g_stParams.xMarioDistance;
    p_stShooter->xMinTheta = CSH_C_xMarioHeight;
    p_stShooter->xMaxTheta = CSH_C_xMarioHeightFactor;
    p_stShooter->xWantedDistance = CSH_g_stParams.xMarioSpeed;
    p_stShooter->xRetainedDistance = CSH_g_stParams.xMarioSpeed;
}

/* 0x85d90 — décalage de la cible dans le repère absolu : direction × (−décalage Y de la caméra en cours)
 * EN: target offset in the absolute frame: direction × (−Y offset of the current camera) */
void fn_GetAbsoluteShiftTarget(CAM_Shooter *p_stShooter, MTH3D_tdstVector *p_stShift)
{
    MTH_tdxReal xX = p_stShooter->stShiftDirection.xX;
    MTH_tdxReal xY = p_stShooter->stShiftDirection.xY;
    MTH_tdxReal xZ = p_stShooter->stShiftDirection.xZ;
    MTH_tdxReal xScale = -CSH_g_p_stCurrentCineInfo->hWork->stShiftTarget.xY;

    p_stShift->xX = xScale * xX;
    p_stShift->xY = xScale * xY;
    p_stShift->xZ = xScale * xZ;
}

/* Valeur absolue par le bit de signe (comme l'original)
 * EN: Absolute value through the sign bit (like the original) */
static MTH_tdxReal fn_xAbsBits(MTH_tdxReal x)
{
    return R3_BitsFloat(R3_FloatBits(x) & 0x7fffffffu);
}

/* 0x85af0 — la normale de l'obstacle est-elle celle d'un mur vertical ?
 * EN: is the obstacle's normal that of a vertical wall? */
ubiU8 fn_IsVerticalWall(CAM_Shooter *p_stShooter)
{
    MTH_tdxReal xVertical =
        fn_xAbsBits(fn_xAngleVectorVertical(&p_stShooter->stLastObstacleNormal, &CSH_g_stObstacleNormal));
    MTH_tdxReal xHorizontal =
        fn_xAbsBits(fn_xAngleVectorXOY(&p_stShooter->stLastObstacleNormal, &CSH_g_stObstacleNormal));

    if ((xVertical < CSH_C_xQuarterPi || xVertical > CSH_C_x3QuarterPi) && xHorizontal < CSH_C_x3QuarterPi)
        return 1;
    return 0;
}

/* Le réel est-il ±0 ? | EN: Is the float ±0? */
static ubiU8 fn_bIsZeroBits(MTH_tdxReal x)
{
    return (R3_FloatBits(x) & 0x7fffffffu) == 0;
}

/* 0x85be0 — y a-t-il un nouvel obstacle (normale non nulle et différente de la dernière) ?
 * EN: is there a new obstacle (normal non-null and different from the last one)? */
ubiU8 fn_bIsObstacle(CAM_Shooter *p_stShooter)
{
    MTH3D_tdstVector *p_stNormal = &CSH_g_stObstacleNormal;

    if (fn_bIsZeroBits(p_stNormal->xX) && fn_bIsZeroBits(p_stNormal->xY) && fn_bIsZeroBits(p_stNormal->xZ))
        return 0;
    if (p_stShooter->stLastObstacleNormal.xX == p_stNormal->xX
        && p_stShooter->stLastObstacleNormal.xY == p_stNormal->xY
        && p_stShooter->stLastObstacleNormal.xZ == p_stNormal->xZ)
        return 0;
    return 1;
}

/* 0x88b80 — paramètres communs des caméras shooter (selon le nombre de joueurs)
 * EN: common parameters of the shooter cameras (according to the number of players) */
void fn_InitCSH_Common(void)
{
    if ((ubiU8)GAM_MultiVP_fn_ucGetNumberOfPlayers() == 2) {
        CSH_M_xParam(0) = 0.4f;
        CSH_M_xParam(2) = 0.4f;
        CSH_M_xParam(4) = 0.6f;
        CSH_M_xParam(1) = 6.0f;
        CSH_M_xParam(3) = 7.0f;
        CSH_M_xParam(5) = 8.0f;
        CSH_M_xParam(7) = 6.0f;
    } else {
        CSH_M_xParam(0) = 0.2f;
        CSH_M_xParam(2) = 0.27000001072883606f;
        CSH_M_xParam(4) = 0.6f;
        CSH_M_xParam(1) = 8.300000190734863f;
        CSH_M_xParam(3) = 9.0f;
        CSH_M_xParam(5) = 12.0f;
        CSH_M_xParam(7) = 8.300000190734863f;
    }
    CSH_M_xParam(9) = CSH_g_a_xSquareDistances[1];
    CSH_M_xParam(8) = CSH_g_a_xSquareDistances[1];
    CSH_M_xParam(18) = 0.6269999742507935f;
    CSH_M_xParam(19) = 0.0f;
    CSH_M_xParam(20) = 0.0f;
    CSH_M_xParam(21) = 0.75f;
    CSH_M_xParam(22) = 0.125f;
    CSH_M_xParam(23) = 0.0f;
    CSH_M_xParam(12) = 0.5019999742507935f;
    CSH_M_xParam(13) = 0.0f;
    CSH_M_xParam(14) = 0.0f;
    CSH_M_xParam(15) = 0.625f;
    CSH_M_xParam(16) = 0.125f;
    CSH_M_xParam(17) = 0.0f;
}

/* 0x88cb0 — procédure : version GameCube (distance de visibilité réduite)
 * EN: procedure: GameCube version (reduced visibility distance) */
tdstNodeInterpret *fn_p_SetGCubeVersion(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, &stParam);

    CSH_g_lGCubeVersion = stParam.uParam.lValue;
    CSH_g_xGCubeDistance = stParam.uParam.lValue != 0 ? CSH_C_xGCubeDistanceOn : CSH_C_xGCubeDistanceOff;
    return p_stNext;
}

/* 0x89340 — procédure : paramètres du viseur (deux valeurs) | EN: procedure: viewfinder parameters (two values) */
tdstNodeInterpret *fn_p_GetViewFinderVMT(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    CSH_M_p_vViewFinderVMT = stParam.uParam.pValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    *(ubiS32 *)&CSH_M_xParam(11) = stParam.uParam.lValue;
    return p_stNode;
}

/* ---- Informations de caméra ---- | EN: ---- Camera information ---- */

/* 0x884c0 — la caméra vise un autre perso | EN: the camera aims at another character */
void fn_ChangeTargetPerso(tdstCineinfo *p_stCineInfo, HIE_tdstSuperObject *hTarget)
{
    p_stCineInfo->hCurrent->hSuperObjectTargeted = hTarget;
    p_stCineInfo->hVisibility->hSuperObjectTargeted = hTarget;
    p_stCineInfo->hWork->hSuperObjectTargeted = hTarget;
    CAM_fn_vUpdateTargetPosition(p_stCineInfo);
}

/* 0x88660 — impose (lSet 1 : les axes donnés) ou libère les axes de référence de la caméra
 * EN: imposes (lSet 1: the given axes) or releases the reference axes of the camera */
void fn_ForceRefAxis(tdstCineinfo *p_stCineInfo, ubiS32 lMode, ubiS32 lSet, MTH3D_tdstVector *p_stAxisY,
                     MTH3D_tdstVector *p_stAxisZ)
{
    if (lSet == 1) {
        R3_CopyWord(&p_stCineInfo->stForceRefAxisY.xX, &p_stAxisY->xX);
        R3_CopyWord(&p_stCineInfo->stForceRefAxisY.xY, &p_stAxisY->xY);
        R3_CopyWord(&p_stCineInfo->stForceRefAxisY.xZ, &p_stAxisY->xZ);
        R3_CopyWord(&p_stCineInfo->stForceRefAxisZ.xX, &p_stAxisZ->xX);
        R3_CopyWord(&p_stCineInfo->stForceRefAxisZ.xY, &p_stAxisZ->xY);
        R3_CopyWord(&p_stCineInfo->stForceRefAxisZ.xZ, &p_stAxisZ->xZ);
    }
    CAM_fn_vSetResetInternalFlag(p_stCineInfo, &p_stCineInfo->hCurrent->uwIAFlags,
                                 &p_stCineInfo->hVisibility->uwIAFlags, &p_stCineInfo->hWork->uwIAFlags, lMode,
                                 lSet, CAM_C_uwIAFlag_ForceAxis);
}

/* Procédures de l'IA qui changent un vecteur de la caméra | EN: AI procedures that change a vector of the camera */
#define CAM_C_eProcChangeShiftTarget 570
#define CAM_C_eProcChangeShiftPos 571

/* 0x88a80 — change le décalage de la cible (570) ou de la position (571) de la caméra
 * EN: changes the offset of the camera's target (570) or position (571) */
void fn_ChangeCameraVectorParameter(tdstCineinfo *p_stCineInfo, ubiU32 eProcedure, ubiS32 lFlags, ubiS32 lMode,
                                    MTH3D_tdstVector *p_stValue)
{
    MTH3D_tdstVector *p_stInit = NULL, *p_stCurrent = NULL, *p_stVisibility = NULL, *p_stWork = NULL;

    if ((ubiS32)eProcedure == CAM_C_eProcChangeShiftPos) {
        p_stInit = &p_stCineInfo->hInit->stShiftPos;
        p_stCurrent = &p_stCineInfo->hCurrent->stShiftPos;
        p_stVisibility = &p_stCineInfo->hVisibility->stShiftPos;
        p_stWork = &p_stCineInfo->hWork->stShiftPos;
    } else if ((ubiS32)eProcedure == CAM_C_eProcChangeShiftTarget) {
        p_stInit = &p_stCineInfo->hInit->stShiftTarget;
        p_stCurrent = &p_stCineInfo->hCurrent->stShiftTarget;
        p_stVisibility = &p_stCineInfo->hVisibility->stShiftTarget;
        p_stWork = &p_stCineInfo->hWork->stShiftTarget;
    }
    CAM_fn_vChangeAVectorParameter(p_stCineInfo, p_stInit, p_stCurrent, p_stVisibility, p_stWork, lFlags, lMode,
                                   p_stValue);
}

/* 0x82ea0 */
void fn_vGetViewportCoordAntibug(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc,
                                 GLD_tdstViewportAttributes_ *p_stViewport)
{
    fn_vGetViewportCoordinates(p_stDst, p_stSrc, p_stViewport);
}

/* 0x88550 — l'intelligence du perso est-elle dans ce comportement ?
 * EN: is the character's intelligence in this behavior? */
ubiU8 fn_ACT_IsInComport(HIE_tdstSuperObject *hSO, tdstComport *p_stComport)
{
    tdstIntelligence *p_stIntell = AI_M_p_stMind(hSO)->p_stIntelligence;

    if (p_stIntell == NULL)
        return 0;
    return p_stIntell->p_stCurrentComport == p_stComport;
}

/* 0x17f670 — repère de visée du perso suivi par la caméra (recopie mot à mot)
 * EN: aiming frame of the character followed by the camera (copied word by word) */
void fn_vGetPersoSightAxisSystem(tdstCineinfo *p_stCineInfo, MTH3D_tdstVector *p_stSight,
                                 MTH3D_tdstVector *p_stFirstComplementary, MTH3D_tdstVector *p_stSecondComplementary)
{
    tdstSightAxisSystem *p_stAxis = &p_stCineInfo->stSightAxisSystem;

    R3_CopyWord(&p_stSight->xX, &p_stAxis->SightAxis.xX);
    R3_CopyWord(&p_stSight->xY, &p_stAxis->SightAxis.xY);
    R3_CopyWord(&p_stSight->xZ, &p_stAxis->SightAxis.xZ);
    R3_CopyWord(&p_stFirstComplementary->xX, &p_stAxis->FirstComplementaryAxis.xX);
    R3_CopyWord(&p_stFirstComplementary->xY, &p_stAxis->FirstComplementaryAxis.xY);
    R3_CopyWord(&p_stFirstComplementary->xZ, &p_stAxis->FirstComplementaryAxis.xZ);
    R3_CopyWord(&p_stSecondComplementary->xX, &p_stAxis->SecondComplementaryAxis.xX);
    R3_CopyWord(&p_stSecondComplementary->xY, &p_stAxis->SecondComplementaryAxis.xY);
    R3_CopyWord(&p_stSecondComplementary->xZ, &p_stAxis->SecondComplementaryAxis.xZ);
}

#define CAM_C_xAveragePositionInitTime 0.03f

/* 0x17f4b0 — si aucune mesure n'a encore été prise (instants tous nuls), remplit l'historique des positions avec
 * la position actuelle de la cible, vitesses nulles
 * EN: if no measurement has been taken yet (times all zero), fills the position history with the current
 * position of the target, zero speeds */
void fn_vInitAveragePositionDatasIfNecessary(tdstCineinfo *p_stCineInfo)
{
    tdstAveragePosition *p_stAverage = &p_stCineInfo->AveragePosition;
    MAT_tdstTransformation *p_stTargetMatrix;
    int i;

    for (i = 0; i < CAM_C_lNbAveragePositions; i++)
        if (p_stAverage->a_CheckedTime[i] != 0.0f)
            return;
    p_stTargetMatrix = p_stCineInfo->hWork->hSuperObjectTargeted->hGlobalMatrix;
    for (i = 0; i < CAM_C_lNbAveragePositions; i++) {
        p_stAverage->a_CheckedTime[i] = CAM_C_xAveragePositionInitTime;
        p_stAverage->a_CheckedSpeed[i].xX = 0.0f;
        p_stAverage->a_CheckedSpeed[i].xY = 0.0f;
        p_stAverage->a_CheckedSpeed[i].xZ = 0.0f;
        R3_CopyWord(&p_stAverage->a_CheckedPos[i].xX, &p_stTargetMatrix->stTransformMatrix.stCol_3.xX);
        R3_CopyWord(&p_stAverage->a_CheckedPos[i].xY, &p_stTargetMatrix->stTransformMatrix.stCol_3.xY);
        R3_CopyWord(&p_stAverage->a_CheckedPos[i].xZ, &p_stTargetMatrix->stTransformMatrix.stCol_3.xZ);
    }
}

/* ---- Projection et plans ---- | EN: ---- Projection and planes ---- */

/* Attributs d'une fenêtre de rendu : champs lus ici (GLD_tdstViewportAttributes_)
 * EN: Attributes of a render window: fields read here (GLD_tdstViewportAttributes_) */
typedef struct AI_tdstViewportView {
    ubiU8 aUnknown00[8];
    ubiU32 ulHeight;                       /* +0x08 diviseur vertical | EN: +0x08 vertical divisor */
    ubiU32 ulWidth;                        /* +0x0c diviseur horizontal | EN: +0x0c horizontal divisor */
    ubiU8 aUnknown10[0x20 - 0x10];
    ubiU32 ulTop;                          /* +0x20 origine verticale | EN: +0x20 vertical origin */
    ubiU8 aUnknown24[4];
    ubiU32 ulLeft;                         /* +0x28 origine horizontale | EN: +0x28 horizontal origin */
    ubiU8 aUnknown2c[4];
    ubiU32 ulRatioDivisor;                 /* +0x30 (supposé) | EN: +0x30 (assumed) */
    ubiU32 ulRatioDividend;                /* +0x34 (supposé) | EN: +0x34 (assumed) */
    ubiU8 aUnknown38[0x68 - 0x38];
    void **p_hCamera;                      /* +0x68 caméra GLI (via un pointeur)
                                            * EN: +0x68 GLI camera (through a pointer) */
} AI_tdstViewportView;
R3_CHECK_OFFSET(AI_tdstViewportView, p_hCamera, 0x68);

/* Point projeté (GLI_tdstAligned2DVector) | EN: Projected point (GLI_tdstAligned2DVector) */
typedef struct AI_tdstAligned2DVector {
    MTH_tdxReal xX, xY, xOoZ;
} AI_tdstAligned2DVector;

MTH_tdxReal GLI_xSerialLinearOp(ubiS32 lNb, MTH3D_tdstVector *p_stIn, MTH4D_tdstVector *p_stOut,
                                MAT_tdstTransformation *p_stMatrix);
MTH_tdxReal GLI_xSerialProjection(void *p_stCam, ubiS32 lNb, MTH4D_tdstVector *p_stIn,
                                  AI_tdstAligned2DVector *p_stOut);

#define AI_C_xPercent 100.0f

/* 0x7d690 — coordonnées d'un point dans la fenêtre de rendu, en pourcentage de ses dimensions (corrigées par le
 * rapport largeur / hauteur), et profondeur projetée
 * EN: coordinates of a point in the render window, as percentages of its dimensions (corrected by the width /
 * height ratio), and projected depth */
void fn_vGetViewportCoordinates(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc,
                                GLD_tdstViewportAttributes_ *p_stViewport)
{
    AI_tdstViewportView *p_stVp = (AI_tdstViewportView *)p_stViewport;
    void *p_stCamera = *p_stVp->p_hCamera;
    MTH4D_tdstVector stCameraPoint;
    AI_tdstAligned2DVector stScreenPoint;
    MTH_tdxReal xRatioY, xRatioX;

    GLI_xSerialLinearOp(1, p_stSrc, &stCameraPoint, (MAT_tdstTransformation *)((char *)p_stCamera + 4));
    GLI_xSerialProjection(p_stCamera, 1, &stCameraPoint, &stScreenPoint);
    if (p_stVp->ulRatioDividend != 0 && p_stVp->ulRatioDivisor != 0) {
        xRatioY = (MTH_tdxReal)(p_stVp->ulRatioDividend / p_stVp->ulRatioDivisor);
        xRatioX = 1.0f / xRatioY;
        if (xRatioY < 1.0f)
            xRatioY = 1.0f;
        if (xRatioX < 1.0f)
            xRatioX = 1.0f;
    } else {
        xRatioY = 1.0f;
        xRatioX = 1.0f;
    }
    p_stDst->xX = xRatioX * (AI_C_xPercent * ((stScreenPoint.xX - (MTH_tdxReal)p_stVp->ulLeft)
                                              / (MTH_tdxReal)p_stVp->ulWidth));
    p_stDst->xY = xRatioY * (AI_C_xPercent * ((stScreenPoint.xY - (MTH_tdxReal)p_stVp->ulTop)
                                              / (MTH_tdxReal)p_stVp->ulHeight));
    p_stDst->xZ = stScreenPoint.xOoZ;
}

/* Position d'une coordonnée par rapport à [xMin, xMax] dans le sens du déplacement xDir : 0 déjà sortie,
 * 2 pas encore entrée, 1 dedans
 * EN: Position of a coordinate relative to [xMin, xMax] in the direction of movement xDir: 0 already out,
 * 2 not yet in, 1 inside */
static ubiU8 fn_ucCheckCrossing(MTH_tdxReal xValue, MTH_tdxReal xDir, MTH_tdxReal *p_xMin, MTH_tdxReal *p_xMax)
{
    /* bornes lues seulement quand elles servent, dans l'ordre de l'original
     * EN: bounds read only when they are used, in the original's order */
    if (xDir > 0.0f) {
        if (xValue > *p_xMax)
            return 0;
        if (xValue < *p_xMin)
            return 2;
    } else {
        if (xValue < *p_xMin)
            return 0;
        if (xValue > *p_xMax)
            return 2;
    }
    return 1;
}

/* 0x9bfe0 — le point p_stOrigin + xT·p_stDir, sur le plan perpendiculaire à l'axe cAxis ('X', 'Y' ou 'Z'), est-il
 * dans le rectangle [p_stMin, p_stMax] des deux autres axes ? (0, 1 ou 2 : voir fn_ucCheckCrossing)
 * EN: is point p_stOrigin + xT·p_stDir, on the plane perpendicular to axis cAxis ('X', 'Y' or 'Z'), inside the
 * rectangle [p_stMin, p_stMax] of the other two axes? (0, 1 or 2: see fn_ucCheckCrossing) */
ubiU8 ucPlaneCrossingdetect(MTH3D_tdstVector *p_stOrigin, MTH3D_tdstVector *p_stDir, MTH3D_tdstVector *p_stMin,
                            MTH3D_tdstVector *p_stMax, MTH_tdxReal xT, char cAxis)
{
    MTH_tdxReal *a_xOrigin = &p_stOrigin->xX, *a_xDir = &p_stDir->xX;
    MTH_tdxReal *a_xMin = &p_stMin->xX, *a_xMax = &p_stMax->xX;
    int i = 0, j = 0;
    ubiU8 ucResult;

    switch ((ubiS8)cAxis) {
    case 'X': i = 1; j = 2; break;
    case 'Y': i = 0; j = 2; break;
    case 'Z': i = 0; j = 1; break;
    default: break;
    }
    ucResult = fn_ucCheckCrossing(R3_FMA(xT, a_xDir[i], a_xOrigin[i]), a_xDir[i], &a_xMin[i], &a_xMax[i]);
    if (ucResult != 1)
        return ucResult;
    return fn_ucCheckCrossing(R3_FMA(xT, a_xDir[j], a_xOrigin[j]), a_xDir[j], &a_xMin[j], &a_xMax[j]);
}

/* ---- Procédures de l'IA : acteurs principaux ---- | EN: ---- AI procedures: main actors ---- */

/* (fn_h_StandardGameGetSuperObject, fn_ucGetProcedureUltraOperator, fn_vGetUltraOperatorPerso : cam.h)
 * EN: (fn_h_StandardGameGetSuperObject, fn_ucGetProcedureUltraOperator, fn_vGetUltraOperatorPerso: cam.h) */
ubiU8 fn_bIsValidObject(HIE_tdstSuperObject *hSO);

/* Super-objet du perso rendu par l'évaluation (valeur : objet moteur)
 * EN: Superobject of the character returned by the evaluation (value: engine object) */
static HIE_tdstSuperObject *fn_hPersoOfParam(tdstGetSetParam *p_stParam)
{
    return fn_h_StandardGameGetSuperObject(
        ((tdstEngineObject *)p_stParam->uParam.pValue)->h_StandardGame);
}

/* 0x88d70 — procédure : apparence (perso) de l'acteur principal numéro n
 * EN: procedure: appearance (character) of main actor number n */
tdstNodeInterpret *fn_p_SetSkin(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;
    HIE_tdstSuperObject *hSkin;
    CAM_Shooter *p_stShooter;
    ubiS32 lIndex;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hSkin = fn_hPersoOfParam(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lIndex = stParam.uParam.lValue;
    p_stShooter = fn_p_stSelectShooter(hSO);
    if (fn_bIsValidObject(hSkin) != 0 && lIndex < p_stShooter->wNbMainActors && lIndex >= 0)
        p_stShooter->a_hSkin[lIndex] = hSkin;
    return p_stNode;
}

/* 0x88e90 — procédure : retire un acteur principal (les suivants avancent d'une place ; les apparences avancent
 * toutes, même avant l'acteur retiré, comme dans l'original)
 * EN: procedure: removes a main actor (the following ones move up one place; the appearances all move, even
 * before the removed actor, as in the original) */
tdstNodeInterpret *fn_p_RemoveMainActor(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;
    HIE_tdstSuperObject *hActor, **p_hSkin;
    CAM_Shooter *p_stShooter;
    ubiS32 bFound = 0, i;
    ubiS16 wNb;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hActor = fn_hPersoOfParam(&stParam);
    p_stShooter = fn_p_stSelectShooter(hSO);
    p_hSkin = p_stShooter->a_hSkin;
    for (i = 0; i < (wNb = p_stShooter->wNbMainActors); i++) {
        if (p_stShooter->a_hMainActor[i] == hActor)
            bFound = 1;
        if (bFound != 0 && i < CSH_C_lMaxMainActors - 1)
            p_stShooter->a_hMainActor[i] = p_stShooter->a_hMainActor[i + 1];
        p_hSkin[i] = p_hSkin[i + 1];        /* (le dernier reçoit le mot qui suit le tableau)
                                             * EN: (the last one receives the word that follows the array) */
    }
    if (bFound != 0)
        p_stShooter->wNbMainActors = (ubiS16)(wNb - 1);
    return p_stNode;
}

/* 0x88fd0 — procédure : ajoute un acteur principal (4 au plus) | EN: procedure: adds a main actor (4 at most) */
tdstNodeInterpret *fn_p_AddMainActor(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;
    HIE_tdstSuperObject *hActor;
    CAM_Shooter *p_stShooter;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hActor = fn_hPersoOfParam(&stParam);
    p_stShooter = fn_p_stSelectShooter(hSO);
    if (fn_bIsValidObject(hActor) != 0 && p_stShooter->wNbMainActors < CSH_C_lMaxMainActors) {
        p_stShooter->a_hMainActor[p_stShooter->wNbMainActors] = hActor;
        p_stShooter->wNbMainActors++;
    }
    return p_stNode;
}

/* 0x89550 — procédure : comportements de l'acteur principal reconnus par la caméra de l'ultra-opérateur (six
 * arguments)
 * EN: procedure: behaviors of the main actor recognized by the ultra-operator's camera (six arguments) */
tdstNodeInterpret *fn_p_GetMainActorComports(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;
    HIE_tdstSuperObject *hPerso;
    CAM_Shooter *p_stShooter;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetProcedureUltraOperator(p_stNode[-1].lParam), hSO, &hPerso);
    p_stShooter = fn_p_stSelectShooter(hPerso);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stShooter->hComport210 = (tdstComport *)stParam.uParam.pValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stShooter->hComport218 = (tdstComport *)stParam.uParam.pValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stShooter->hComport20c = (tdstComport *)stParam.uParam.pValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stShooter->hComport1fc = (tdstComport *)stParam.uParam.pValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stShooter->hComport204 = (tdstComport *)stParam.uParam.pValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stShooter->hComport200 = (tdstComport *)stParam.uParam.pValue;
    return p_stNode;
}

tdstNodeInterpret *fn_p_stOperatorGetPerso(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                           HIE_tdstSuperObject **p_hPerso);

/* Procédures d'inscription des variables de conception (une rangée de a_a_pDsgVar chacune)
 * EN: Registration procedures for design variables (one row of a_a_pDsgVar each) */
#define CSH_C_eProcRegisterDsgVar0 630
#define CSH_C_eProcRegisterDsgVar1 631
#define CSH_C_eProcRegisterDsgVar4 632
#define CSH_C_eProcRegisterDsgVar2 633
#define CSH_C_eProcRegisterDsgVar3 634

/* 0x890d0 — procédure : la caméra de l'ultra-opérateur retient l'adresse d'une variable de conception d'un perso
 * (le perso du nœud opérateur s'il y en a un, sinon hSO) à la place n de la rangée propre à la procédure
 * EN: procedure: the ultra-operator's camera keeps the address of a design variable of a character (the
 * operator node's character if there is one, otherwise hSO) at place n of the procedure's own row */
tdstNodeInterpret *fn_p_RegisterDesignVar(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcedure = p_stNode[-1].lParam;
    tdstGetSetParam stParam;
    HIE_tdstSuperObject *hPerso, *hOwner;
    CAM_Shooter *p_stShooter;
    ubiU8 ucIndex, bOperator, ucDsgVar;
    AI_tdstMind *p_stMind;
    int iKind;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetProcedureUltraOperator(eProcedure), hSO, &hPerso);
    p_stShooter = fn_p_stSelectShooter(hPerso);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ucIndex = (ubiU8)stParam.uParam.lValue;
    bOperator = p_stNode->ucType == AI_C_ucNodeTypeOperator;
    if (bOperator)
        p_stNode = fn_p_stOperatorGetPerso(hSO, p_stNode + 1, &hOwner);
    if (!bOperator)
        hOwner = hSO;
    ucDsgVar = (ubiU8)p_stNode->lParam;
    p_stMind = AI_M_p_stMind(hOwner);
    AI_M_Materialize(p_stMind);              /* lu même si la procédure n'est pas reconnue
                                              * EN: read even if the procedure is not recognized */
    AI_M_Materialize(ucDsgVar);
    switch (eProcedure) {
    case CSH_C_eProcRegisterDsgVar0: iKind = 0; break;
    case CSH_C_eProcRegisterDsgVar1: iKind = 1; break;
    case CSH_C_eProcRegisterDsgVar2: iKind = 2; break;
    case CSH_C_eProcRegisterDsgVar3: iKind = 3; break;
    case CSH_C_eProcRegisterDsgVar4: iKind = 4; break;
    default: iKind = -1; break;
    }
    if (iKind >= 0 && ucIndex < CSH_C_lNbDsgVarsPerKind) {
        tdstDsgMem *p_stDsgMem = p_stMind->p_stDsgMem;
        p_stShooter->a_a_pDsgVar[iKind][ucIndex] =
            p_stDsgMem->p_cDsgMemBuffer + (*p_stDsgMem->p_p_stDsgVar)->p_stDsgVarInfo[ucDsgVar].ulOffsetInDsgMem;
    }
    return p_stNode + 1;
}

/* ---- Paramètres réels de la caméra ---- | EN: ---- Float parameters of the camera ---- */

void CAM_fn_vChangeARealParameter(tdstCineinfo *p_stCineinfo, MTH_tdxReal *p_xInit, MTH_tdxReal *p_xCurrent,
                                  MTH_tdxReal *p_xVisibility, MTH_tdxReal *p_xWork, ubiS32 lMode, ubiS32 lHow,
                                  MTH_tdxReal xValue);

/* Procédures de l'IA 572 à 589 : un réel chacune, de xDistMin (+0x18) à xFocal (+0x5c)
 * EN: AI procedures 572 to 589: one float each, from xDistMin (+0x18) to xFocal (+0x5c) */
#define CAM_C_eProcChangeFirstReal 572
#define CAM_C_lNbRealParameters 18
#define CAM_M_p_xRealParameter(p_stInternal, k) (&(&(p_stInternal)->xDistMin)[k])

/* 0x88740 — change un paramètre réel de la caméra (dans ses quatre jeux de paramètres)
 * EN: changes a float parameter of the camera (in its four parameter sets) */
void fn_ChangeCameraRealParameter(tdstCineinfo *p_stCineInfo, ubiU32 eProcedure, ubiS32 lMode, ubiS32 lHow,
                                  MTH_tdxReal xValue)
{
    ubiU32 ulParam = eProcedure - CAM_C_eProcChangeFirstReal;
    MTH_tdxReal *p_xInit = NULL, *p_xCurrent = NULL, *p_xVisibility = NULL, *p_xWork = NULL;

    if (ulParam < CAM_C_lNbRealParameters) {
        p_xInit = CAM_M_p_xRealParameter(p_stCineInfo->hInit, ulParam);
        p_xCurrent = CAM_M_p_xRealParameter(p_stCineInfo->hCurrent, ulParam);
        p_xVisibility = CAM_M_p_xRealParameter(p_stCineInfo->hVisibility, ulParam);
        p_xWork = CAM_M_p_xRealParameter(p_stCineInfo->hWork, ulParam);
    }
    CAM_fn_vChangeARealParameter(p_stCineInfo, p_xInit, p_xCurrent, p_xVisibility, p_xWork, lMode, lHow, xValue);
}

/* ---- Position théorique ---- | EN: ---- Theoretical position ---- */

extern MTH3D_tdstVector CSH_g_stUpAxis;
void fn_RotateVectorByAngle(MTH3D_tdstVector *p_stVector, MTH_tdxReal xAngle, MTH3D_tdstVector *p_stAxis);

#define CSH_C_xMinusHalfPi (-1.5707963705062866f)

/* 0x86310 — position théorique de la caméra : cible + décalage de position (paramètres de travail si ulWork,
 * courants sinon) + direction × distance tournée de xAngle autour de l'horizontale de la direction
 * EN: theoretical position of the camera: target + position offset (working parameters if ulWork, current ones
 * otherwise) + direction × distance rotated by xAngle around the horizontal of the direction */
void fn_GetTheoreticalPosition(MTH3D_tdstVector *p_stPosition, CAM_Shooter *p_stShooter, ubiU32 ulWork)
{
    MTH3D_tdstVector *p_stTarget = p_stShooter->p_stTargetPosition;
    MTH_tdxReal xTargetX = p_stTarget->xX, xTargetY = p_stTarget->xY, xTargetZ = p_stTarget->xZ;
    tdstInternalStructurCineinfo *p_stParams =
        ulWork != 0 ? CSH_g_p_stCurrentCineInfo->hWork : CSH_g_p_stCurrentCineInfo->hCurrent;
    MTH_tdxReal xShiftX = p_stParams->stShiftPos.xX, xShiftY = p_stParams->stShiftPos.xY;
    MTH_tdxReal xZ = xTargetZ + p_stParams->stShiftPos.xZ;
    MTH_tdxReal xDistance = p_stShooter->xRetainedDistance;
    MTH3D_tdstVector stOffset, stAxis;

    stOffset.xX = xDistance * p_stShooter->stDirection.xX;
    stOffset.xY = xDistance * p_stShooter->stDirection.xY;
    stOffset.xZ = xDistance * p_stShooter->stDirection.xZ;
    R3_CopyWord(&stAxis.xX, &p_stShooter->stDirection.xX);
    R3_CopyWord(&stAxis.xY, &p_stShooter->stDirection.xY);
    R3_CopyWord(&stAxis.xZ, &p_stShooter->stDirection.xZ);
    fn_RotateVectorByAngle(&stAxis, CSH_C_xMinusHalfPi, &CSH_g_stUpAxis);
    fn_RotateVectorByAngle(&stOffset, p_stShooter->xAngle, &stAxis);
    p_stPosition->xX = (xTargetX + xShiftX) + stOffset.xX;
    p_stPosition->xY = (xTargetY + xShiftY) + stOffset.xY;
    p_stPosition->xZ = xZ + stOffset.xZ;
}

/* 0x89400 — fonction : distance entre la caméra shooter de l'ultra-opérateur et la position qu'elle suit
 * (distance du viseur, supposé)
 * EN: function: distance between the ultra-operator's shooter camera and the position it follows (viewfinder
 * distance, assumed) */
tdstNodeInterpret *fn_p_GetViewFinderDistance(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                              tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hPerso = NULL;    /* pile à zéro du banc si l'ultra-opérateur ne l'écrit pas
                                            * EN: test bench's zeroed stack if the ultra-operator does not write it */
    CAM_Shooter *p_stShooter;
    MTH_tdxReal xX, xY, xZ;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetProcedureUltraOperator(p_stNode[-1].lParam), hSO, &hPerso);
    p_stShooter = fn_p_stSelectShooter(hPerso);
    xX = p_stShooter->stCameraPosition.xX - p_stShooter->p_stTargetPosition->xX;
    xY = p_stShooter->stCameraPosition.xY - p_stShooter->p_stTargetPosition->xY;
    xZ = p_stShooter->stCameraPosition.xZ - p_stShooter->p_stTargetPosition->xZ;
    p_stParam->uParam.xValue = (MTH_tdxReal)sqrt(xZ * xZ + (xX * xX + xY * xY));
    p_stParam->eType = AI_C_eGetSetTypeReal;
    return p_stNode;
}

/* =====================================================================================================
 * Vague 6 : initialisation des modes, aides géométriques des modes
 * =====================================================================================================
 * EN: =====================================================================================================
 * Wave 6: mode initialization, geometric helpers of the modes
 * ===================================================================================================== */

void fn_GetPersoNegativeSighting(MTH3D_tdstVector *p_stSighting, HIE_tdstSuperObject *hSO);
void fn_CollisionRayCast(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stOrigin, MTH3D_tdstVector *p_stDirection,
                         ubiU32 ulFlags);
extern MTH3D_tdstVector AI_g_stCollideRayNormal;
extern MTH_tdxReal CSH_g_xWallDistanceFactor;

/* Paramètres réels des caméras (procédures de l'IA 572 + rang du champ, de xDistMin à xFocal)
 * EN: Float parameters of the cameras (AI procedures 572 + field rank, from xDistMin to xFocal) */
#define CAM_C_eProcAngleAlpha 576
#define CAM_C_eProcAngleTheta 578
#define CAM_C_eProcLinearSpeed 580
#define CAM_C_eProcLinearIncreaseSpeed 581
#define CAM_C_eProcLinearDecreaseSpeed 582
#define CAM_C_eProcAngularSpeed 583
#define CAM_C_eProcAngularIncreaseSpeed 584
#define CAM_C_eProcAngularDecreaseSpeed 585
#define CAM_C_eProcTargetSpeed 586

/* Réglages des modes (table de constantes code+0x296a08 et doubles de code+0x296b10)
 * EN: Mode settings (constant table code+0x296a08 and doubles at code+0x296b10) */
#define CSH_C_xShiftPosZ 2.5f                   /* décalage vertical de la position (dos, visée)
                                                 * EN: vertical offset of the position (back, aiming) */
#define CSH_C_xBackAngularSpeed 35.7f
#define CSH_C_xBackLinearSpeed 56.0f
#define CSH_C_xMarioAngularIncDecSpeed 0.5f
#define CSH_C_xMarioLinearIncreaseSpeed 5.0f
#define CSH_C_xMarioLinearSpeed 24.0f
#define CSH_C_xMarioShiftPosZ2Players 4.5f
#define CSH_C_xMarioShiftPosZ 3.0f
#define CSH_C_dGCubeSpeed 60.0                  /* vitesses de la version GameCube
                                                 * EN: speeds of the GameCube version */
#define CSH_C_dStrafeAngularSpeed 5.7
#define CSH_C_dStrafeLinearSpeed2Players 26.0
#define CSH_C_dStrafeLinearSpeed 36.0
#define CSH_C_xWallMargin 0.6f                  /* marge ajoutée à xWantedDistance contre les murs
                                                 * EN: margin added to xWantedDistance against walls */
#define CSH_C_xQuarterPiWall 0.7853981852531433f
#define CSH_C_x3QuarterPiWall 2.356194496154785f
#define CSH_C_xUnknown0acX (-0.5f)
#define CSH_C_xUnknown0acZ 1.4f
#define CSH_C_xIconHalfWidth1Player 4.0f        /* demi-largeur du viseur à un joueur
                                                 * EN: half-width of the crosshair with one player */
#define CSH_C_xIconHalfWidthNPlayers 6.0f
#define CSH_C_xAspectRatio 1.3333333730697632f  /* 4/3 */

/* Drapeaux de la caméra shooter en cours (CAM_fn_vSetResetInternalFlag sur ses trois jeux de paramètres)
 * EN: Flags of the current shooter camera (CAM_fn_vSetResetInternalFlag on its three parameter sets) */
static void fn_vSetDNMFlag(ubiS32 lSet, ubiU16 uwFlag)
{
    tdstCineinfo *p_stCI = CSH_g_p_stCurrentCineInfo;

    CAM_fn_vSetResetInternalFlag(p_stCI, &p_stCI->hCurrent->uwDNMFlags, &p_stCI->hVisibility->uwDNMFlags,
                                 &p_stCI->hWork->uwDNMFlags, 0, lSet, uwFlag);
}

static void fn_vSetIAFlag(ubiS32 lSet, ubiU16 uwFlag)
{
    tdstCineinfo *p_stCI = CSH_g_p_stCurrentCineInfo;

    CAM_fn_vSetResetInternalFlag(p_stCI, &p_stCI->hCurrent->uwIAFlags, &p_stCI->hVisibility->uwIAFlags,
                                 &p_stCI->hWork->uwIAFlags, 0, lSet, uwFlag);
}

/* Paramètre réel de la caméra en cours (mode 0, valeur absolue)
 * EN: Float parameter of the current camera (mode 0, absolute value) */
static void fn_vSetRealParam(ubiU32 eProcedure, MTH_tdxReal xValue)
{
    fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, eProcedure, 0, 1, xValue);
}

/* Décalage de position de la caméra en cours | EN: Position offset of the current camera */
static void fn_vSetShiftPos(MTH3D_tdstVector *p_stShift)
{
    fn_ChangeCameraVectorParameter(CSH_g_p_stCurrentCineInfo, CAM_C_eProcChangeShiftPos, 0, 1, p_stShift);
}

/* Translation de la matrice globale d'un super-objet | EN: Translation of a superobject's global matrix */
static MTH3D_tdstVector *fn_p_stPositionOf(HIE_tdstSuperObject *hSO)
{
    return (MTH3D_tdstVector *)&((MAT_tdstTransformation *)hSO->hGlobalMatrix)->stTransformMatrix.stCol_3;
}

/* Norme comme l'écrit l'original : z² + (x² + y²), racine en double
 * EN: Magnitude as the original writes it: z² + (x² + y²), square root in double */
static MTH_tdxReal fn_xNorm(MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ)
{
    return (MTH_tdxReal)sqrt(xZ * xZ + (xX * xX + xY * xY));
}

/* Inverse de la racine carrée en ligne : estimation (frsqrte) puis deux itérations de Newton. L'estimation du
 * 7447A n'est pas reproduite : le banc (Unicorn) rend 1 / sqrt exact (voir ai_fn2).
 * EN: Inline inverse square root: estimate (frsqrte) then two Newton iterations. The 7447A estimate is not
 * reproduced: the test bench (Unicorn) returns an exact 1 / sqrt (see ai_fn2). */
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

/* Normalisation en ligne (MTH3D_M_vNormalizeVector) : carré de la norme 0 ou 1 gardé tel quel comme facteur
 * EN: Inline normalization (MTH3D_M_vNormalizeVector): squared norm 0 or 1 kept as is as the factor */
static void fn_vNormalize(MTH3D_tdstVector *p_stV)
{
    MTH_tdxReal xSq = p_stV->xZ * p_stV->xZ + (p_stV->xX * p_stV->xX + p_stV->xY * p_stV->xY);
    MTH_tdxReal xScale = xSq;

    if (xSq != 0.0f && xSq != 1.0f)
        xScale = fn_xInvSqrt(xSq);
    p_stV->xY = xScale * p_stV->xY;
    p_stV->xX = p_stV->xX * xScale;
    p_stV->xZ = xScale * p_stV->xZ;
}

/* Le réel est-il ±0 (test des bits) ? | EN: Is the float ±0 (bit test)? */
#define CSH_M_bIsZero(x) fn_bIsZeroBits(x)

/* Réglages communs des modes « de dos » et « visée latérale » : drapeaux de la caméra et vitesse angulaire
 * EN: Settings common to the "back" and "strafe" modes: camera flags and angular speed */
static void fn_vInitBackFlags(MTH_tdxReal xAngularSpeed)
{
    fn_vSetIAFlag(1, CAM_C_uwIAFlag_NoDynSpeed);
    fn_vSetDNMFlag(0, CAM_C_uwDNMFlag_04);
    fn_vSetRealParam(CAM_C_eProcAngularSpeed, xAngularSpeed);
    fn_vSetDNMFlag(0, CAM_C_uwDNMFlag_01);
    fn_vSetDNMFlag(1, CAM_C_uwDNMFlag_10);
    fn_vSetDNMFlag(0, CAM_C_uwDNMFlag_08);
    fn_vSetDNMFlag(1, CAM_C_uwDNMFlag_02);
    fn_vSetDNMFlag(1, CAM_C_uwDNMFlag_20);
    fn_vSetDNMFlag(1, CAM_C_uwDNMFlag_TargetSector);
    fn_vSetIAFlag(1, CAM_C_uwIAFlag_NoVisibility);
}

/* 0x833c0 — passe la caméra en mode « de dos » | EN: switches the camera to "back" mode */
void fn_InitBackMode(CAM_Shooter *p_stShooter)
{
    MTH3D_tdstVector stShift;

    fn_ResetAllFlags(p_stShooter);
    stShift.xX = 0.0f;
    stShift.xY = 0.0f;
    stShift.xZ = CSH_C_xShiftPosZ;
    fn_vInitBackFlags(CSH_C_xBackAngularSpeed);
    fn_vSetShiftPos(&stShift);
    fn_vSetRealParam(CAM_C_eProcAngleAlpha, 0.0f);
    fn_vSetRealParam(CAM_C_eProcLinearSpeed, CSH_C_xBackLinearSpeed);
    fn_SetDefaultValues(p_stShooter);
    p_stShooter->xTheta = p_stShooter->xDefaultTheta;
    p_stShooter->xAngle = p_stShooter->xDefaultTheta;
    p_stShooter->xThetaOffset = 0.0f;
    fn_vSetRealParam(CAM_C_eProcAngleTheta, p_stShooter->xDefaultTheta);
    p_stShooter->p_vViewFinderVMT = CSH_M_p_vViewFinderVMT;
}

/* Décalage de position du mode Mario (plus haut à deux joueurs)
 * EN: Position offset of Mario mode (higher with two players) */
static void fn_vMarioShift(MTH3D_tdstVector *p_stShift)
{
    p_stShift->xX = 0.0f;
    p_stShift->xY = 0.0f;
    p_stShift->xZ = (ubiU8)GAM_MultiVP_fn_ucGetNumberOfPlayers() == 2 ? CSH_C_xMarioShiftPosZ2Players
                                                                       : CSH_C_xMarioShiftPosZ;
}

/* 0x836d0 — passe la caméra en mode « Mario » | EN: switches the camera to "Mario" mode */
void fn_InitMarioMode(CAM_Shooter *p_stShooter)
{
    MTH3D_tdstVector stShift;

    fn_ResetAllFlags(p_stShooter);
    fn_vSetIAFlag(0, CAM_C_uwIAFlag_NoDynSpeed);
    fn_vSetDNMFlag(0, CAM_C_uwDNMFlag_04);
    fn_vSetDNMFlag(0, CAM_C_uwDNMFlag_01);
    fn_vSetDNMFlag(0, CAM_C_uwDNMFlag_10);
    fn_vSetDNMFlag(0, CAM_C_uwDNMFlag_08);
    fn_vSetDNMFlag(0, CAM_C_uwDNMFlag_02);
    fn_vSetDNMFlag(0, CAM_C_uwDNMFlag_20);
    fn_vSetRealParam(CAM_C_eProcAngularIncreaseSpeed, CSH_C_xMarioAngularIncDecSpeed);
    fn_vSetRealParam(CAM_C_eProcAngularDecreaseSpeed, CSH_C_xMarioAngularIncDecSpeed);
    fn_vSetRealParam(CAM_C_eProcLinearIncreaseSpeed, CSH_C_xMarioLinearIncreaseSpeed);
    fn_vSetRealParam(CAM_C_eProcLinearDecreaseSpeed, 0.0f);
    fn_vSetRealParam(CAM_C_eProcLinearSpeed, CSH_C_xMarioLinearSpeed);
    fn_vSetRealParam(CAM_C_eProcTargetSpeed, CSH_C_xMarioLinearSpeed);
    fn_vSetDNMFlag(1, CAM_C_uwDNMFlag_TargetSector);
    fn_vSetIAFlag(1, CAM_C_uwIAFlag_NoVisibility);
    fn_vSetRealParam(CAM_C_eProcAngleAlpha, 0.0f);
    fn_vMarioShift(&stShift);
    fn_vSetShiftPos(&stShift);
    fn_SetDefaultValues_mario(p_stShooter);
    p_stShooter->xTheta = p_stShooter->xDefaultTheta;
    p_stShooter->xAngle = p_stShooter->xDefaultTheta;
    fn_vSetRealParam(CAM_C_eProcAngleTheta, p_stShooter->xDefaultTheta);
    p_stShooter->a_ulFlags228[CSH_C_lFlag11] = (ubiS32)*(ubiS8 *)p_stShooter->a_a_pDsgVar[3][4];
}

/* Direction initiale du mode « visée latérale » : horizontale, du perso visé (variable de conception [2][0], si
 * la variable [3][1] le demande et qu'il est valide) vers la cible ; sinon arrière de hTarget
 * EN: Initial direction of "strafe" mode: horizontal, from the aimed character (design variable [2][0], if
 * variable [3][1] requests it and it is valid) toward the target; otherwise the back of hTarget */
static void fn_vInitStrafeDirection(CAM_Shooter *p_stShooter)
{
    MTH_tdxReal xDX, xDY, xInvNorm;
    MTH3D_tdstVector *p_stAimed;

    if (*(ubiS8 *)p_stShooter->a_a_pDsgVar[3][1] != 0) {
        p_stShooter->hAimedPerso = *(HIE_tdstSuperObject **)p_stShooter->a_a_pDsgVar[2][0];
        if (fn_bIsValidObject(p_stShooter->hAimedPerso) != 0) {
            p_stAimed = fn_p_stPositionOf(p_stShooter->hAimedPerso);
            xDX = p_stShooter->p_stTargetPosition->xX - p_stAimed->xX;
            xDY = p_stShooter->p_stTargetPosition->xY - p_stAimed->xY;
            if (!(CSH_M_bIsZero(xDX) && CSH_M_bIsZero(xDY) && CSH_M_bIsZero(0.0f))) {
                xInvNorm = 1.0f / (MTH_tdxReal)sqrt(0.0f + (xDX * xDX + xDY * xDY));
                p_stShooter->stDirection.xX = xInvNorm * xDX;
                p_stShooter->stDirection.xY = xInvNorm * xDY;
                p_stShooter->stDirection.xZ = xInvNorm * 0.0f;
                return;
            }
        }
    }
    fn_GetPersoNegativeSighting(&p_stShooter->stDirection, p_stShooter->hTarget);
}

/* 0x82f80 — passe la caméra en mode « visée latérale bloquée » | EN: switches the camera to "strafe lock" mode */
void fn_InitStrafeLockMode(CAM_Shooter *p_stShooter)
{
    MTH3D_tdstVector stShift;
    ubiS32 bGCube;

    stShift.xX = 0.0f;
    stShift.xY = 0.0f;
    stShift.xZ = CSH_C_xShiftPosZ;
    fn_vInitBackFlags((MTH_tdxReal)(CSH_g_lGCubeVersion != 0 ? CSH_C_dGCubeSpeed : CSH_C_dStrafeAngularSpeed));
    fn_vSetShiftPos(&stShift);
    fn_vSetRealParam(CAM_C_eProcAngleAlpha, 0.0f);
    if ((ubiU8)GAM_MultiVP_fn_ucGetNumberOfPlayers() == 2) {
        bGCube = CSH_g_lGCubeVersion;
        fn_vSetRealParam(CAM_C_eProcLinearSpeed,
                         (MTH_tdxReal)(bGCube != 0 ? CSH_C_dGCubeSpeed : CSH_C_dStrafeLinearSpeed2Players));
    } else {
        bGCube = CSH_g_lGCubeVersion;
        fn_vSetRealParam(CAM_C_eProcLinearSpeed,
                         (MTH_tdxReal)(bGCube != 0 ? CSH_C_dGCubeSpeed : CSH_C_dStrafeLinearSpeed));
    }
    fn_SetDefaultValues(p_stShooter);
    p_stShooter->xTheta = p_stShooter->xDefaultTheta;
    p_stShooter->xAngle = p_stShooter->xDefaultTheta;
    fn_vInitStrafeDirection(p_stShooter);
    p_stShooter->xTurnStartDistance = p_stShooter->xRetainedDistance;
    p_stShooter->a_ulFlags228[CSH_C_lFlag9] = 1;
}

/* 0x89d80 — procédure : mode « Mario » pour la caméra du perso (l'original en recopie le code en ligne)
 * EN: procedure: "Mario" mode for the character's camera (the original copies its code inline) */
tdstNodeInterpret *fn_p_InitMarioMode(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    CAM_Shooter *p_stShooter = fn_p_stSelectShooter(hSO);

    fn_InitMarioMode(p_stShooter);
    p_stShooter->ucMode = CSH_C_ucModeMario;
    return p_stNode;
}

/* 0x8a260 — procédure : mode « de dos » (code de fn_InitBackMode recopié en ligne)
 * EN: procedure: "back" mode (code of fn_InitBackMode copied inline) */
tdstNodeInterpret *fn_p_InitBackMode(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    CAM_Shooter *p_stShooter = fn_p_stSelectShooter(hSO);

    fn_InitBackMode(p_stShooter);
    p_stShooter->ucMode = CSH_C_ucModeBack;
    return p_stNode;
}

/* 0x897a0 — procédure : mode « visée latérale bloquée » (code de fn_InitStrafeLockMode recopié en ligne ; les
 * tests de nullité et carrés y passent par MTH_M_bEqualZeroOpt / MTH_M_xSqrOpt, même résultat)
 * EN: procedure: "strafe lock" mode (code of fn_InitStrafeLockMode copied inline; the zero tests and squares
 * there go through MTH_M_bEqualZeroOpt / MTH_M_xSqrOpt, same result) */
tdstNodeInterpret *fn_p_InitStrafeLockMode(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    CAM_Shooter *p_stShooter = fn_p_stSelectShooter(hSO);

    fn_InitStrafeLockMode(p_stShooter);
    p_stShooter->ucMode = CSH_C_ucModeStrafeLock;
    return p_stNode;
}

/* 0x8a5a0 — procédure : initialise la caméra shooter du perso de l'ultra-opérateur (la caméra) ; arguments :
 * perso suivi, second perso, trois entiers
 * EN: procedure: initializes the shooter camera of the ultra-operator's character (the camera); arguments:
 * followed character, second character, three integers */
tdstNodeInterpret *fn_p_InitCamShooter(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    HIE_tdstSuperObject *hCamera = NULL;   /* pile à zéro du banc si l'ultra-opérateur ne l'écrit pas
                                            * EN: test bench's zeroed stack if the ultra-operator does not write it */
    tdstGetSetParam stParam;
    CAM_Shooter *p_stShooter;
    tdstCineinfo *p_stCI;
    tdstDynam *p_stDynam;
    DNM_stDynamics *p_stDynamics;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetProcedureUltraOperator(p_stNode[-1].lParam), hSO, &hCamera);
    p_stShooter = fn_p_stSelectShooter(hCamera);
    p_stShooter->hCamera = hCamera;
    p_stShooter->p_stCineInfo = CSH_g_p_stCurrentCineInfo;
    p_stShooter->p_stCameraRealPosition = fn_p_stPositionOf(hCamera);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stShooter->hTarget = fn_hPersoOfParam(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stShooter->hSecondTarget = fn_hPersoOfParam(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stShooter->lIconIndex = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stShooter->bCurvedJoystick = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stShooter->bAimRayHitsCharacters = stParam.uParam.lValue;
    p_stShooter->p_stTargetPosition = fn_p_stPositionOf(p_stShooter->hTarget);

    /* vitesse du perso suivi. sic : sans dynamique, l'original écrit trois zéros à travers l'ancien pointeur
     * p_stTargetSpeed (vitesse de l'ancien perso suivi, ou adresse quelconque) au lieu de le faire pointer sur
     * un vecteur nul
     * EN: speed of the followed character. sic: without dynamics, the original writes three zeros through the old
     * pointer p_stTargetSpeed (speed of the old followed character, or an arbitrary address) instead of making
     * it point to a null vector */
    p_stDynam = M_hEngineObject(p_stShooter->hTarget)->h_Dynam;
    p_stDynamics = p_stDynam != NULL ? fn_p_stDynamGetDynamics(p_stDynam) : NULL;
    if (p_stDynamics != NULL) {
        p_stShooter->p_stTargetSpeed = &p_stDynamics->m_stPreviousSpeed;
    } else {
        p_stShooter->p_stTargetSpeed->xX = 0.0f;
        p_stShooter->p_stTargetSpeed->xY = 0.0f;
        p_stShooter->p_stTargetSpeed->xZ = 0.0f;
    }

    p_stShooter->stUnknown0ac.xX = CSH_C_xUnknown0acX;
    p_stShooter->stUnknown0ac.xY = 0.0f;
    p_stShooter->stUnknown0ac.xZ = CSH_C_xUnknown0acZ;
    p_stShooter->lLastJoy2Y = 0;
    p_stShooter->lUnknown298 = 0;
    p_stShooter->xAlpha = 0.0f;
    p_stShooter->wNbMainActors = 0;
    p_stShooter->xUnknown170 = 0.0f;
    p_stShooter->xUnknown16c = 0.0f;
    p_stShooter->xUnknown180 = 0.0f;
    p_stCI = CSH_g_p_stCurrentCineInfo;     /* relu : les évaluations ont pu changer de caméra
                                             * EN: re-read: the evaluations may have changed the camera */
    p_stShooter->p_stViewport =
        &GAM_g_stEngineStructure.a_stViewportAttributes[p_stCI->hCurrent->eTypeOfViewport];
    if ((ubiU8)GAM_MultiVP_fn_ucGetNumberOfPlayers() == 1) {
        p_stShooter->xIconHalfWidth = CSH_C_xIconHalfWidth1Player;
        p_stShooter->xIconHalfHeight = CSH_C_xAspectRatio * CSH_C_xIconHalfWidth1Player;
        p_stShooter->lIconViewport = 0;
    } else {
        p_stShooter->xIconHalfWidth = CSH_C_xIconHalfWidthNPlayers;
        p_stShooter->xIconHalfHeight = CSH_C_xAspectRatio * CSH_C_xIconHalfWidthNPlayers;
        p_stShooter->lIconViewport = CSH_g_p_stCurrentCineInfo->hCurrent->eTypeOfViewport + 1;
    }
    fn_InitCSH_Common();
    fn_ResetAllFlags(p_stShooter);
    return p_stNode;
}

/* 0x85e20 — direction du rayon de visibilité : p_stSrc allongé de xWantedDistance + marge (si p_stSrc est nul :
 * arrière de la caméra à cette longueur). p_stUnused n'est pas lu.
 * EN: direction of the visibility ray: p_stSrc extended by xWantedDistance + margin (if p_stSrc is null: back of the
 * camera at this length). p_stUnused is not read. */
void fn_CreateRaycastDirection(CAM_Shooter *p_stShooter, MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc,
                               MTH3D_tdstVector *p_stUnused)
{
    MTH3D_tdstVector stBack;
    MTH_tdxReal xNorm, xScale;

    (void)p_stUnused;
    R3_CopyWord(&p_stDst->xX, &p_stSrc->xX);
    R3_CopyWord(&p_stDst->xY, &p_stSrc->xY);
    R3_CopyWord(&p_stDst->xZ, &p_stSrc->xZ);
    xNorm = fn_xNorm(p_stDst->xX, p_stDst->xY, p_stDst->xZ);
    if (xNorm != 0.0f) {
        xScale = CSH_C_xWallMargin + p_stShooter->xWantedDistance / xNorm;
        p_stDst->xX = xScale * p_stDst->xX;
        p_stDst->xY = xScale * p_stDst->xY;
        p_stDst->xZ = xScale * p_stDst->xZ;
    } else {
        fn_GetPersoNegativeSighting(&stBack, p_stShooter->hCamera);
        p_stDst->xX = (CSH_C_xWallMargin + p_stShooter->xWantedDistance) * stBack.xX;
        p_stDst->xY = (CSH_C_xWallMargin + p_stShooter->xWantedDistance) * stBack.xY;
        p_stDst->xZ = (CSH_C_xWallMargin + p_stShooter->xWantedDistance) * stBack.xZ;
    }
}

/* 0x85fb0 — rapproche la caméra d'un mur : si le dernier obstacle n'est pas un mur vertical, distance xDistance
 * imposée ; sinon angle de levée d'après la distance au mur, rayon lancé de stRayOrigin et distance
 * (xRetainedDistance) ramenée au point touché. p_stUnused n'est pas lu.
 * EN: brings the camera closer to a wall: if the last obstacle is not a vertical wall, distance xDistance
 * imposed; otherwise lift angle according to the distance to the wall, ray cast from stRayOrigin and
 * distance (xRetainedDistance) brought back to the hit point. p_stUnused is not read. */
void fn_PutCameraAgainstWall(CAM_Shooter *p_stShooter, MTH3D_tdstVector *p_stUnused, MTH_tdxReal xDistance)
{
    MTH3D_tdstVector stRay, stAxis;
    MTH_tdxReal xVertical, xRange, xRatio, xFactor, xWallAngle, xX0, xY0, xZ0, xNorm, xHit;

    (void)p_stUnused;
    xVertical = fn_xAbsBits(fn_xAngleVectorVertical(&p_stShooter->stLastObstacleNormal, &CSH_g_stUpAxis));
    if (xVertical < CSH_C_xQuarterPiWall || xVertical > CSH_C_x3QuarterPiWall) {
        p_stShooter->xRetainedDistance = xDistance;
        p_stShooter->xWallAngle = p_stShooter->xAngle;
        return;
    }
    xRange = CSH_C_xWallMargin + p_stShooter->xWantedDistance;
    xRatio = (xRange - xDistance) / xRange;
    if (xRatio < 0.0f)
        xFactor = 0.0f;
    else
        xFactor = xRatio * CSH_g_xWallDistanceFactor;
    xWallAngle = R3_FMA(1.0f - p_stShooter->xDefaultTheta, xFactor, p_stShooter->xDefaultTheta);
    if (xWallAngle > 1.0f)
        xWallAngle = 1.0f;
    p_stShooter->xWallAngle = xWallAngle;

    /* direction horizontale du rayon : stRayDirection sans sa composante verticale (arrière de hTarget si nulle),
     * ramenée à la longueur xRange coordonnée par coordonnée
     * EN: horizontal direction of the ray: stRayDirection without its vertical component (back of hTarget if null),
     * brought to length xRange coordinate by coordinate */
    R3_CopyWord(&stRay.xX, &p_stShooter->stRayDirection.xX);
    R3_CopyWord(&stRay.xY, &p_stShooter->stRayDirection.xY);
    stRay.xZ = 0.0f;
    if (CSH_M_bIsZero(stRay.xX) && CSH_M_bIsZero(stRay.xY) && CSH_M_bIsZero(stRay.xZ))
        fn_GetPersoNegativeSighting(&stRay, p_stShooter->hTarget);
    xX0 = stRay.xX;
    xY0 = stRay.xY;
    xZ0 = stRay.xZ;
    stRay.xX = xX0 * (xRange / fn_xNorm(xX0, xY0, xZ0));
    stRay.xY = xY0 * (xRange / fn_xNorm(stRay.xX, stRay.xY, stRay.xZ));
    stRay.xZ = xZ0 * (xRange / fn_xNorm(stRay.xX, stRay.xY, stRay.xZ));

    /* levée de xWallAngle autour de l'horizontale de la direction de la caméra
     * EN: lift of xWallAngle around the horizontal of the camera's direction */
    R3_CopyWord(&stAxis.xX, &p_stShooter->stDirection.xX);
    R3_CopyWord(&stAxis.xY, &p_stShooter->stDirection.xY);
    R3_CopyWord(&stAxis.xZ, &p_stShooter->stDirection.xZ);
    fn_RotateVectorByAngle(&stAxis, CSH_C_xMinusHalfPi, &CSH_g_stUpAxis);
    fn_RotateVectorByAngle(&stRay, xWallAngle, &stAxis);
    fn_CollisionRayCast(p_stShooter->hCamera, &p_stShooter->stRayOrigin, &stRay, 0);

    if (CSH_M_bIsZero(AI_g_stCollideRayNormal.xX) && CSH_M_bIsZero(AI_g_stCollideRayNormal.xY)
        && CSH_M_bIsZero(AI_g_stCollideRayNormal.xZ)) {
        p_stShooter->xRetainedDistance = p_stShooter->xWantedDistance;
        return;
    }
    /* (la globale est lue ici comme le point touché) | EN: (the global is read here as the hit point) */
    xNorm = fn_xNorm(AI_g_stCollideRayNormal.xX - p_stShooter->stRayOrigin.xX,
                     AI_g_stCollideRayNormal.xY - p_stShooter->stRayOrigin.xY,
                     AI_g_stCollideRayNormal.xZ - p_stShooter->stRayOrigin.xZ);
    xHit = xNorm - CSH_C_xWallMargin;
    p_stShooter->xRetainedDistance = xHit;
    if (xHit < p_stShooter->xWantedDistance) {
        p_stShooter->a_ulFlags228[CSH_C_lFlagAgainstWall] = 1;
        if (p_stShooter->xRetainedDistance < 1.0f)
            p_stShooter->xRetainedDistance = 1.0f;
    } else {
        p_stShooter->xRetainedDistance = p_stShooter->xWantedDistance;
    }
}

/* 0x864b0 — position théorique de la caméra d'après sa position réelle : cible + décalage de position, puis
 * vers la caméra (horizontalement) à la distance xRetainedDistance, levée de l'angle xWallAngle (contre un mur) ou
 * xAngle ; sur la cible même, position réelle recopiée
 * EN: theoretical position of the camera from its real position: target + position offset, then toward the
 * camera (horizontally) at distance xRetainedDistance, lifted by angle xWallAngle (against a wall) or xAngle; on the
 * target itself, real position copied */
void fn_GetTheoreticalPosition_UsingRealPosition(MTH3D_tdstVector *p_stPosition, CAM_Shooter *p_stShooter,
                                                 ubiU32 ulWork)
{
    MTH3D_tdstVector *p_stTarget = p_stShooter->p_stTargetPosition;
    MTH_tdxReal xTargetX = p_stTarget->xX, xTargetY = p_stTarget->xY, xTargetZ = p_stTarget->xZ;
    tdstInternalStructurCineinfo *p_stParams =
        ulWork != 0 ? CSH_g_p_stCurrentCineInfo->hWork : CSH_g_p_stCurrentCineInfo->hCurrent;
    MTH_tdxReal xBaseX = xTargetX + p_stParams->stShiftPos.xX;
    MTH_tdxReal xBaseY = xTargetY + p_stParams->stShiftPos.xY;
    MTH_tdxReal xBaseZ = xTargetZ + p_stParams->stShiftPos.xZ;
    MTH3D_tdstVector *p_stReal = p_stShooter->p_stCameraRealPosition;
    MTH3D_tdstVector stOffset, stAxis;
    MTH_tdxReal xNorm, xScale;

    stOffset.xX = p_stReal->xX - xBaseX;
    stOffset.xY = p_stReal->xY - xBaseY;
    stOffset.xZ = 0.0f;
    xNorm = fn_xNorm(stOffset.xX, stOffset.xY, stOffset.xZ);
    if (xNorm == 0.0f) {
        R3_CopyWord(&p_stPosition->xX, &p_stShooter->p_stCameraRealPosition->xX);
        R3_CopyWord(&p_stPosition->xY, &p_stShooter->p_stCameraRealPosition->xY);
        R3_CopyWord(&p_stPosition->xZ, &p_stShooter->p_stCameraRealPosition->xZ);
        return;
    }
    xScale = p_stShooter->xRetainedDistance / xNorm;
    stOffset.xX = stOffset.xX * xScale;
    stOffset.xY = stOffset.xY * xScale;
    stOffset.xZ = stOffset.xZ * xScale;
    fn_GetPersoNegativeSighting(&stAxis, p_stShooter->hCamera);
    stAxis.xZ = 0.0f;
    fn_RotateVectorByAngle(&stAxis, CSH_C_xMinusHalfPi, &CSH_g_stUpAxis);
    fn_vNormalize(&stAxis);
    fn_RotateVectorByAngle(&stOffset,
                           p_stShooter->a_ulFlags228[CSH_C_lFlagAgainstWall] != 0 ? p_stShooter->xWallAngle
                                                                                   : p_stShooter->xAngle,
                           &stAxis);
    p_stPosition->xX = xBaseX + stOffset.xX;
    p_stPosition->xY = xBaseY + stOffset.xY;
    p_stPosition->xZ = xBaseZ + stOffset.xZ;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
MTH3D_tdstVector AI_g_stCollideRayNormal;   /* données+0x16ba84 */
CAM_Shooter CSH_g_a_stShooter[4];   /* données+0x170250 */
MTH_tdxReal CSH_g_a_xSquareDistances[4] = {0x1.3880000000000p+17f, 0x1.5f90000000000p+16f, 0x1.86a0000000000p+15f, 0x1.d4c0000000000p+14f};   /* données+0xf838 */
ubiS32 CSH_g_lGCubeVersion;   /* données+0x1701d8 */
tdstCineinfo *CSH_g_p_stCurrentCineInfo;   /* données+0x1701b4 */
CSH_tdstParams CSH_g_stParams;   /* données+0x1701dc */
MTH3D_tdstVector CSH_g_stUpAxis = {0, 0, 0x1.0000000000000p+0f};   /* données+0xf618 */
MTH_tdxReal CSH_g_xGCubeDistance = 0x1.f400000000000p+10f;   /* données+0xf848 */
MTH_tdxReal CSH_g_xWallDistanceFactor = 0x1.0000000000000p+0f;   /* données+0x445c */
#endif /* R3_NATIVE */
