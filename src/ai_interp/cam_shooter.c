/*
 * cam_shooter.c — caméra « shooter » (CSH) pilotée par l'IA : paramètres communs, modes (Mario, dos, visée
 * latérale), acteurs principaux, obstacles ; accès des procédures de caméra aux informations de caméra.
 * Globales : src/ai_interp/globals.tsv.
 */
#include "ai_interp.h"
#include "../cam/cam.h"
#include "../platform/r3_port.h"

/* Caméra shooter (684 octets ; une par fenêtre de rendu) — vue partielle */
#define CSH_C_lMaxMainActors 4
#define CSH_C_lNbDsgVarKinds 5
#define CSH_C_lNbDsgVarsPerKind 5
typedef struct CAM_Shooter {
    char *a_a_pDsgVar[CSH_C_lNbDsgVarKinds][CSH_C_lNbDsgVarsPerKind]; /* +0x000 variables de conception
                                                                         inscrites (fn_p_RegisterDesignVar) */
    ubiU8 aUnknown064[0x74 - 0x64];
    HIE_tdstSuperObject *a_hMainActor[CSH_C_lMaxMainActors]; /* +0x074 */
    HIE_tdstSuperObject *a_hSkin[CSH_C_lMaxMainActors];      /* +0x084 apparence de chaque acteur */
    ubiS16 wNbMainActors;                  /* +0x094 */
    ubiU8 aUnknown096[0xa4 - 0x96];
    MTH3D_tdstVector *p_stTargetPosition;  /* +0x0a4 position suivie (supposé) */
    ubiU8 aUnknown0a8[0xb8 - 0xa8];
    MTH3D_tdstVector stCameraPosition;     /* +0x0b8 position de la caméra (supposé) */
    ubiU8 aUnknown0c4[0xd0 - 0xc4];
    MTH3D_tdstVector stDirection;          /* +0x0d0 direction de la caméra vers la cible (supposé) */
    ubiU8 aUnknown0dc[0xe8 - 0xdc];
    MTH3D_tdstVector stLastObstacleNormal; /* +0x0e8 (supposé) */
    ubiU8 aUnknown0f4[0x19c - 0xf4];
    MTH3D_tdstVector stShiftDirection;     /* +0x19c (supposé) */
    ubiU8 aUnknown1a8[0x1bc - 0x1a8];
    MTH_tdxReal xDistance;                 /* +0x1bc */
    MTH_tdxReal xHeight;                   /* +0x1c0 */
    MTH_tdxReal xHeightFactor;             /* +0x1c4 */
    ubiU8 aUnknown1c8[0x1cc - 0x1c8];
    MTH_tdxReal xAngle;                    /* +0x1cc angle autour de l'axe horizontal (supposé) */
    ubiU8 aUnknown1d0[0x1dc - 0x1d0];
    MTH_tdxReal xSpeed;                    /* +0x1dc */
    MTH_tdxReal xSpeed2;                   /* +0x1e0 */
    ubiU8 aUnknown1e4[0x1fc - 0x1e4];
    tdstComport *hComport1fc;              /* +0x1fc comportements de l'acteur principal (rôles inconnus) */
    tdstComport *hComport200;              /* +0x200 */
    tdstComport *hComport204;              /* +0x204 */
    ubiU8 aUnknown208[4];
    tdstComport *hComport20c;              /* +0x20c */
    tdstComport *hComport210;              /* +0x210 */
    ubiU8 aUnknown214[4];
    tdstComport *hComport218;              /* +0x218 */
    ubiU32 ulFlag21c;                      /* +0x21c */
    ubiU8 aUnknown220[0x228 - 0x220];
    ubiU32 a_ulFlags228[13];               /* +0x228 … +0x258 */
    ubiU8 aUnknown25c[684 - 0x25c];
} CAM_Shooter;
R3_CHECK_OFFSET(CAM_Shooter, wNbMainActors, 0x94);
R3_CHECK_OFFSET(CAM_Shooter, stLastObstacleNormal, 0xe8);
R3_CHECK_OFFSET(CAM_Shooter, stShiftDirection, 0x19c);
R3_CHECK_OFFSET(CAM_Shooter, xSpeed2, 0x1e0);
R3_CHECK_OFFSET(CAM_Shooter, a_ulFlags228, 0x228);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(CAM_Shooter) == 684, "CAM_Shooter");
#endif

/* Paramètres communs des caméras shooter */
typedef struct CSH_tdstParams {
    MTH_tdxReal xDefaultDistance;          /* +0x00 */
    MTH_tdxReal xDefaultSpeed;             /* +0x04 */
    MTH_tdxReal xMarioDistance;            /* +0x08 */
    MTH_tdxReal xMarioSpeed;               /* +0x0c */
    MTH_tdxReal a_xValues[20];             /* +0x10 (indices 4 à 23) */
} CSH_tdstParams;
#define CSH_M_xParam(i) (((MTH_tdxReal *)&CSH_g_stParams)[i])

extern tdstCineinfo *CSH_g_p_stCurrentCineInfo;
extern CAM_Shooter CSH_g_a_stShooter[];
extern CSH_tdstParams CSH_g_stParams;
extern ubiS32 CSH_g_lGCubeVersion;
extern MTH_tdxReal CSH_g_a_xSquareDistances[4];
extern MTH_tdxReal CSH_g_xGCubeDistance;
extern MTH3D_tdstVector CSH_g_stObstacleNormal;

ubiS32 fn_StrafeLockMode(CAM_Shooter *p_stShooter);
ubiS32 fn_MarioMode(CAM_Shooter *p_stShooter);
ubiS32 fn_BackMode(CAM_Shooter *p_stShooter);
MTH_tdxReal fn_xAngleVectorVertical(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB);
MTH_tdxReal fn_xAngleVectorXOY(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB);
ubiS32 GAM_MultiVP_fn_ucGetNumberOfPlayers(void);
void CAM_fn_vSetResetInternalFlag(tdstCineinfo *p_stCineinfo, ubiU16 *p_uwCurrent, ubiU16 *p_uwVisibility,
                                  ubiU16 *p_uwWork, ubiS32 lMode, ubiS32 lSet, ubiU16 uwFlags);

/* Constantes (table de constantes de la section de code de ces fonctions) */
#define CSH_C_xDefaultHeight (-0.8f)
#define CSH_C_xDefaultHeightFactor 1.2f
#define CSH_C_xMarioHeight (-0.6f)
#define CSH_C_xMarioHeightFactor 1.3f
#define CSH_C_xQuarterPi 0.7853981852531433f
#define CSH_C_x3QuarterPi 2.356194496154785f
#define CSH_C_xGCubeDistanceOn 500.0f
#define CSH_C_xGCubeDistanceOff 2000.0f

/* Caméra shooter de l'informations de caméra (indexée par le type de fenêtre de rendu) */
static CAM_Shooter *fn_p_stShooterOfCineInfo(tdstCineinfo *p_stCineInfo)
{
    return &CSH_g_a_stShooter[p_stCineInfo->hCurrent->eTypeOfViewport];
}

/* La caméra du perso devient la caméra en cours */
static CAM_Shooter *fn_p_stSelectShooter(HIE_tdstSuperObject *hSO)
{
    CSH_g_p_stCurrentCineInfo = M_hEngineObject(hSO)->h_Cineinfo;
    return fn_p_stShooterOfCineInfo(CSH_g_p_stCurrentCineInfo);
}

/* 0x896c0 — procédure : mode de visée latérale bloquée ; résultat booléen */
tdstNodeInterpret *fn_p_StrafeLockMode(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                       tdstGetSetParam *p_stParam)
{
    p_stParam->uParam.lValue = (ubiU8)fn_StrafeLockMode(fn_p_stSelectShooter(hSO));
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode;
}

/* 0x89ca0 — procédure : mode « Mario » */
tdstNodeInterpret *fn_p_MarioMode(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                  tdstGetSetParam *p_stParam)
{
    p_stParam->uParam.lValue = (ubiU8)fn_MarioMode(fn_p_stSelectShooter(hSO));
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode;
}

/* 0x8a180 — procédure : mode « de dos » */
tdstNodeInterpret *fn_p_BackMode(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                 tdstGetSetParam *p_stParam)
{
    p_stParam->uParam.lValue = (ubiU8)fn_BackMode(fn_p_stSelectShooter(hSO));
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode;
}

/* 0x88420 — acteur principal dont hSkin est l'apparence, NULL si aucun */
HIE_tdstSuperObject *fn_pGetMainActorFromSkin(CAM_Shooter *p_stShooter, HIE_tdstSuperObject *hSkin)
{
    ubiS32 i;

    for (i = 0; i < p_stShooter->wNbMainActors; i++)
        if (p_stShooter->a_hSkin[i] == hSkin)
            return p_stShooter->a_hMainActor[i];
    return NULL;
}

/* 0x885e0 — remet à zéro les drapeaux de la caméra */
void fn_ResetAllFlags(CAM_Shooter *p_stShooter)
{
    int i;

    for (i = 0; i < 13; i++)
        p_stShooter->a_ulFlags228[i] = 0;
    p_stShooter->ulFlag21c = 0;
}

/* 0x89c30 — valeurs par défaut (mode normal) */
void fn_SetDefaultValues(CAM_Shooter *p_stShooter)
{
    p_stShooter->xDistance = CSH_g_stParams.xDefaultDistance;
    p_stShooter->xHeight = CSH_C_xDefaultHeight;
    p_stShooter->xHeightFactor = CSH_C_xDefaultHeightFactor;
    p_stShooter->xSpeed = CSH_g_stParams.xDefaultSpeed;
    p_stShooter->xSpeed2 = CSH_g_stParams.xDefaultSpeed;
}

/* 0x8a110 — valeurs par défaut (mode Mario) */
void fn_SetDefaultValues_mario(CAM_Shooter *p_stShooter)
{
    p_stShooter->xDistance = CSH_g_stParams.xMarioDistance;
    p_stShooter->xHeight = CSH_C_xMarioHeight;
    p_stShooter->xHeightFactor = CSH_C_xMarioHeightFactor;
    p_stShooter->xSpeed = CSH_g_stParams.xMarioSpeed;
    p_stShooter->xSpeed2 = CSH_g_stParams.xMarioSpeed;
}

/* 0x85d90 — décalage de la cible dans le repère absolu : direction × (−décalage Y de la caméra en cours) */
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

/* Valeur absolue par le bit de signe (comme l'original) */
static MTH_tdxReal fn_xAbsBits(MTH_tdxReal x)
{
    return R3_BitsFloat(R3_FloatBits(x) & 0x7fffffffu);
}

/* 0x85af0 — la normale de l'obstacle est-elle celle d'un mur vertical ? */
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

/* Le réel est-il ±0 ? */
static ubiU8 fn_bIsZeroBits(MTH_tdxReal x)
{
    return (R3_FloatBits(x) & 0x7fffffffu) == 0;
}

/* 0x85be0 — y a-t-il un nouvel obstacle (normale non nulle et différente de la dernière) ? */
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

/* 0x88b80 — paramètres communs des caméras shooter (selon le nombre de joueurs) */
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

/* 0x88cb0 — procédure : version GameCube (distance de visibilité réduite) */
tdstNodeInterpret *fn_p_SetGCubeVersion(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, &stParam);

    CSH_g_lGCubeVersion = stParam.uParam.lValue;
    CSH_g_xGCubeDistance = stParam.uParam.lValue != 0 ? CSH_C_xGCubeDistanceOn : CSH_C_xGCubeDistanceOff;
    return p_stNext;
}

/* 0x89340 — procédure : paramètres du viseur (deux valeurs) */
tdstNodeInterpret *fn_p_GetViewFinderVMT(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    *(ubiS32 *)&CSH_M_xParam(10) = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    *(ubiS32 *)&CSH_M_xParam(11) = stParam.uParam.lValue;
    return p_stNode;
}

/* ---- Informations de caméra ---- */

/* 0x884c0 — la caméra vise un autre perso */
void fn_ChangeTargetPerso(tdstCineinfo *p_stCineInfo, HIE_tdstSuperObject *hTarget)
{
    p_stCineInfo->hCurrent->hSuperObjectTargeted = hTarget;
    p_stCineInfo->hVisibility->hSuperObjectTargeted = hTarget;
    p_stCineInfo->hWork->hSuperObjectTargeted = hTarget;
    CAM_fn_vUpdateTargetPosition(p_stCineInfo);
}

/* 0x88660 — impose (lSet 1 : les axes donnés) ou libère les axes de référence de la caméra */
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

/* Procédures de l'IA qui changent un vecteur de la caméra */
#define CAM_C_eProcChangeShiftTarget 570
#define CAM_C_eProcChangeShiftPos 571

/* 0x88a80 — change le décalage de la cible (570) ou de la position (571) de la caméra */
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

/* 0x88550 — l'intelligence du perso est-elle dans ce comportement ? */
ubiU8 fn_ACT_IsInComport(HIE_tdstSuperObject *hSO, tdstComport *p_stComport)
{
    tdstIntelligence *p_stIntell = AI_M_p_stMind(hSO)->p_stIntelligence;

    if (p_stIntell == NULL)
        return 0;
    return p_stIntell->p_stCurrentComport == p_stComport;
}

/* 0x17f670 — repère de visée du perso suivi par la caméra (recopie mot à mot) */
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
 * la position actuelle de la cible, vitesses nulles */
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

/* ---- Projection et plans ---- */

/* Attributs d'une fenêtre de rendu : champs lus ici (GLD_tdstViewportAttributes_) */
typedef struct AI_tdstViewportView {
    ubiU8 aUnknown00[8];
    ubiU32 ulHeight;                       /* +0x08 diviseur vertical */
    ubiU32 ulWidth;                        /* +0x0c diviseur horizontal */
    ubiU8 aUnknown10[0x20 - 0x10];
    ubiU32 ulTop;                          /* +0x20 origine verticale */
    ubiU8 aUnknown24[4];
    ubiU32 ulLeft;                         /* +0x28 origine horizontale */
    ubiU8 aUnknown2c[4];
    ubiU32 ulRatioDivisor;                 /* +0x30 (supposé) */
    ubiU32 ulRatioDividend;                /* +0x34 (supposé) */
    ubiU8 aUnknown38[0x68 - 0x38];
    void **p_hCamera;                      /* +0x68 caméra GLI (via un pointeur) */
} AI_tdstViewportView;
R3_CHECK_OFFSET(AI_tdstViewportView, p_hCamera, 0x68);

/* Point projeté (GLI_tdstAligned2DVector) */
typedef struct AI_tdstAligned2DVector {
    MTH_tdxReal xX, xY, xOoZ;
} AI_tdstAligned2DVector;

MTH_tdxReal GLI_xSerialLinearOp(ubiS32 lNb, MTH3D_tdstVector *p_stIn, MTH4D_tdstVector *p_stOut,
                                MAT_tdstTransformation *p_stMatrix);
MTH_tdxReal GLI_xSerialProjection(void *p_stCam, ubiS32 lNb, MTH4D_tdstVector *p_stIn,
                                  AI_tdstAligned2DVector *p_stOut);

#define AI_C_xPercent 100.0f

/* 0x7d690 — coordonnées d'un point dans la fenêtre de rendu, en pourcentage de ses dimensions (corrigées par le
 * rapport largeur / hauteur), et profondeur projetée */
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
 * 2 pas encore entrée, 1 dedans */
static ubiU8 fn_ucCheckCrossing(MTH_tdxReal xValue, MTH_tdxReal xDir, MTH_tdxReal *p_xMin, MTH_tdxReal *p_xMax)
{
    /* bornes lues seulement quand elles servent, dans l'ordre de l'original */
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
 * dans le rectangle [p_stMin, p_stMax] des deux autres axes ? (0, 1 ou 2 : voir fn_ucCheckCrossing) */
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

/* ---- Procédures de l'IA : acteurs principaux ---- */

/* (fn_h_StandardGameGetSuperObject, fn_ucGetProcedureUltraOperator, fn_vGetUltraOperatorPerso : cam.h) */
ubiU8 fn_bIsValidObject(HIE_tdstSuperObject *hSO);

/* Super-objet du perso rendu par l'évaluation (valeur : objet moteur) */
static HIE_tdstSuperObject *fn_hPersoOfParam(tdstGetSetParam *p_stParam)
{
    return fn_h_StandardGameGetSuperObject(
        ((tdstEngineObject *)p_stParam->uParam.lValue)->h_StandardGame);
}

/* 0x88d70 — procédure : apparence (perso) de l'acteur principal numéro n */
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
 * toutes, même avant l'acteur retiré, comme dans l'original) */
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
        p_hSkin[i] = p_hSkin[i + 1];        /* (le dernier reçoit le mot qui suit le tableau) */
    }
    if (bFound != 0)
        p_stShooter->wNbMainActors = (ubiS16)(wNb - 1);
    return p_stNode;
}

/* 0x88fd0 — procédure : ajoute un acteur principal (4 au plus) */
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
 * arguments) */
tdstNodeInterpret *fn_p_GetMainActorComports(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;
    HIE_tdstSuperObject *hPerso;
    CAM_Shooter *p_stShooter;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetProcedureUltraOperator(p_stNode[-1].lParam), hSO, &hPerso);
    p_stShooter = fn_p_stSelectShooter(hPerso);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stShooter->hComport210 = (tdstComport *)stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stShooter->hComport218 = (tdstComport *)stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stShooter->hComport20c = (tdstComport *)stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stShooter->hComport1fc = (tdstComport *)stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stShooter->hComport204 = (tdstComport *)stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stShooter->hComport200 = (tdstComport *)stParam.uParam.lValue;
    return p_stNode;
}

tdstNodeInterpret *fn_p_stOperatorGetPerso(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                           HIE_tdstSuperObject **p_hPerso);

/* Procédures d'inscription des variables de conception (une rangée de a_a_pDsgVar chacune) */
#define CSH_C_eProcRegisterDsgVar0 630
#define CSH_C_eProcRegisterDsgVar1 631
#define CSH_C_eProcRegisterDsgVar4 632
#define CSH_C_eProcRegisterDsgVar2 633
#define CSH_C_eProcRegisterDsgVar3 634

/* 0x890d0 — procédure : la caméra de l'ultra-opérateur retient l'adresse d'une variable de conception d'un perso
 * (le perso du nœud opérateur s'il y en a un, sinon hSO) à la place n de la rangée propre à la procédure */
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
    AI_M_Materialize(p_stMind);              /* lu même si la procédure n'est pas reconnue */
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

/* ---- Paramètres réels de la caméra ---- */

void CAM_fn_vChangeARealParameter(tdstCineinfo *p_stCineinfo, MTH_tdxReal *p_xInit, MTH_tdxReal *p_xCurrent,
                                  MTH_tdxReal *p_xVisibility, MTH_tdxReal *p_xWork, ubiS32 lMode, ubiS32 lHow,
                                  MTH_tdxReal xValue);

/* Procédures de l'IA 572 à 589 : un réel chacune, de xDistMin (+0x18) à xFocal (+0x5c) */
#define CAM_C_eProcChangeFirstReal 572
#define CAM_C_lNbRealParameters 18
#define CAM_M_p_xRealParameter(p_stInternal, k) (&(&(p_stInternal)->xDistMin)[k])

/* 0x88740 — change un paramètre réel de la caméra (dans ses quatre jeux de paramètres) */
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

/* ---- Position théorique ---- */

extern MTH3D_tdstVector CSH_g_stUpAxis;
void fn_RotateVectorByAngle(MTH3D_tdstVector *p_stVector, MTH_tdxReal xAngle, MTH3D_tdstVector *p_stAxis);

#define CSH_C_xMinusHalfPi (-1.5707963705062866f)

/* 0x86310 — position théorique de la caméra : cible + décalage de position (paramètres de travail si ulWork,
 * courants sinon) + direction × distance tournée de xAngle autour de l'horizontale de la direction */
void fn_GetTheoreticalPosition(MTH3D_tdstVector *p_stPosition, CAM_Shooter *p_stShooter, ubiU32 ulWork)
{
    MTH3D_tdstVector *p_stTarget = p_stShooter->p_stTargetPosition;
    MTH_tdxReal xTargetX = p_stTarget->xX, xTargetY = p_stTarget->xY, xTargetZ = p_stTarget->xZ;
    tdstInternalStructurCineinfo *p_stParams =
        ulWork != 0 ? CSH_g_p_stCurrentCineInfo->hWork : CSH_g_p_stCurrentCineInfo->hCurrent;
    MTH_tdxReal xShiftX = p_stParams->stShiftPos.xX, xShiftY = p_stParams->stShiftPos.xY;
    MTH_tdxReal xZ = xTargetZ + p_stParams->stShiftPos.xZ;
    MTH_tdxReal xDistance = p_stShooter->xSpeed2;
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
 * (distance du viseur, supposé) */
tdstNodeInterpret *fn_p_GetViewFinderDistance(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                              tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hPerso = NULL;    /* pile à zéro du banc si l'ultra-opérateur ne l'écrit pas */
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
