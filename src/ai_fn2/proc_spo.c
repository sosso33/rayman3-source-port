/*
 * proc_spo.c — procédures de l'IA sur les super-objets (SPO) et leurs liens (SOL) : déplacement, rotation,
 * et entraînement des objets rangés dans des variables du concepteur (super-objets, points de passage,
 * graphes, personnages). Aussi : contexte de l'effet sinusoïdal, zone de transparence.
 */
#include "ai_fn2.h"

#define AI_C_uwErmProcedureNotFound 39        /* erreur de l'IA : identifiant de procédure inattendu (supposé) */

#define AI_C_eProcSOLFirst 477                /* 477..486 : deux séries de cinq (déplacement du lien) */
#define AI_C_lSOLNbProcs 10
#define AI_C_eProcSPOCoordFirst 467           /* 467..476 : position, puis 0 à 4 variables d'objets entraînés */
#define AI_C_lSPOCoordNbProcs 10
#define AI_C_eProcSPORotateFirst 494          /* 494..513 : rotation, puis 0 à 4 variables d'objets entraînés */
#define AI_C_lSPORotateNbProcs 20
#define AI_C_eProcSPORotateAxisFirst 509      /* 509..513 : axe de rotation en argument */
#define AI_C_eProcSPORotateAxisLast 513
#define AI_C_lProcsPerSeries 5                /* rang dans la série : nombre de variables qui suivent */
#define AI_C_ucMaxLinkedVariables 4
#define AI_C_eProcSaveSinusContext 547        /* 547 : sauver ; autre : restaurer */

#define AI_C_lMaxTreatedObjects 1000          /* objets déjà traités (tableau de la pile de l'original) */

/* Types des variables du concepteur parcourues (supposés) */
#define AI_C_ulDsgVarTypePerso 18
#define AI_C_ulDsgVarTypeWayPoint 19
#define AI_C_ulDsgVarTypeGraph 20
#define AI_C_ulDsgVarTypeSuperObject 22

#define AI_C_xDegToRad 0.01745329238474369f
#define AI_C_xHalf 0.5f

/* Inverse de la racine carrée : estimation (frsqrte) puis deux itérations de Newton, comme l'original.
 * L'estimation du 7447A n'est pas reproduite : le banc (Unicorn) rend 1 / sqrt exact, arrondi en simple. */
static MTH_tdxReal fn_xInvSqrt(MTH_tdxReal xSq)
{
    MTH_tdxReal xEst = (MTH_tdxReal)(1.0 / sqrt((double)xSq));
    MTH_tdxReal xT, xHalfEst;

    xT = xSq * xEst;
    xHalfEst = AI_C_xHalf * xEst;
    xT = -R3_FMS(xEst, xT, 1.0f);
    xEst = R3_FMA(xHalfEst, xT, xEst);
    xT = xSq * xEst;
    xHalfEst = AI_C_xHalf * xEst;
    xT = -R3_FMS(xEst, xT, 1.0f);
    return R3_FMA(xHalfEst, xT, xEst);
}

/* 0x562a0 — déplace un lien de super-objets : vers la position donnée (477, 482), vers sa position
 * initiale décalée (478, 483), d'un vecteur (479, 484), vers sa position initiale (480, 485), ou le
 * réinitialise (481, 486) */
void fn_v_TranslateSOL_FromWhere(tdstSuperObjectLinks *p_stSOL, MTH3D_tdstVector *p_stVector, ubiS32 eProcId)
{
    ubiU32 ulCase = (ubiU32)(eProcId - AI_C_eProcSOLFirst);
    HIE_tdstSuperObject *hSO = AI_fn_p_vReadNow((void *const *)&p_stSOL->h_SPORef);
    MAT_tdstTransformation *p_stMatrix = AI_fn_p_vReadNow(&hSO->hGlobalMatrix);
    MTH3D_tdstVector stPos, stDelta;

    AI_fn_vCopyVectorNow(&stPos, AI_M_pstTranslation(p_stMatrix));   /* lue avant le test, comme l'original */
    if (ulCase >= AI_C_lSOLNbProcs)
        return;
    switch (ulCase % AI_C_lProcsPerSeries) {
    case 0:   /* vers la position donnée */
        stDelta.xY = p_stVector->xY - stPos.xY;
        stDelta.xZ = p_stVector->xZ - stPos.xZ;
        stDelta.xX = p_stVector->xX - stPos.xX;
        break;
    case 1:   /* vers la position initiale + vecteur */
        stDelta.xY = (p_stSOL->stPOS_SPO_Init.stTransformMatrix.stCol_3.xY + p_stVector->xY) - stPos.xY;
        stDelta.xX = (p_stSOL->stPOS_SPO_Init.stTransformMatrix.stCol_3.xX + p_stVector->xX) - stPos.xX;
        stDelta.xZ = (p_stSOL->stPOS_SPO_Init.stTransformMatrix.stCol_3.xZ + p_stVector->xZ) - stPos.xZ;
        break;
    case 2:   /* déplacement relatif */
        R3_CopyWord(&stDelta.xX, &p_stVector->xX);
        R3_CopyWord(&stDelta.xY, &p_stVector->xY);
        R3_CopyWord(&stDelta.xZ, &p_stVector->xZ);
        break;
    case 3:   /* vers la position initiale */
        stDelta.xX = p_stSOL->stPOS_SPO_Init.stTransformMatrix.stCol_3.xX - stPos.xX;
        stDelta.xY = p_stSOL->stPOS_SPO_Init.stTransformMatrix.stCol_3.xY - stPos.xY;
        stDelta.xZ = p_stSOL->stPOS_SPO_Init.stTransformMatrix.stCol_3.xZ - stPos.xZ;
        break;
    default:
        fn_vReinitSOL(p_stSOL);
        return;
    }
    fn_v_TranslateSOL(p_stSOL, &stDelta);
}

/* 0x560c0 — déplacement d'un lien donné en argument */
tdstNodeInterpret *fn_p_stSetSOLCoordinates_SOLParam(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstSuperObjectLinks *p_stSOL;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stSOL = (tdstSuperObjectLinks *)stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (p_stSOL != NULL)
        fn_v_TranslateSOL_FromWhere(p_stSOL, &stParam.uParam.stVector, eProcId);
    return p_stNode;
}

/* 0x561b0 — déplacement du lien d'un super-objet donné en argument */
tdstNodeInterpret *fn_p_stSetSOLCoordinates_SPOParam(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hSPO;
    tdstSuperObjectLinks *p_stSOL;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hSPO = stParam.uParam.hSuperObject;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stSOL = SOL_SearchSOLFromSPO(hSPO);
    if (p_stSOL != NULL)
        fn_v_TranslateSOL_FromWhere(p_stSOL, &stParam.uParam.stVector, eProcId);
    return p_stNode;
}

/* 0x56d70 — remet la rotation du super-objet à l'identité */
tdstNodeInterpret *fn_p_stSPORotateToIdentity(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    HIE_tdstSuperObject *hSPO;
    MTH3D_tdstVector stX = {1.0f, 0.0f, 0.0f}, stY = {0.0f, 1.0f, 0.0f}, stZ = {0.0f, 0.0f, 1.0f};

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hSPO = stParam.uParam.hSuperObject;
    if (hSPO != NULL) {
        MAT_fn_vSetRotationVectors(AI_M_hGlobalMatrix(hSPO), &stX, &stY, &stZ);
        hSPO->lLastComputeFrame = HIE_g_lGlobalMatrixFrameCounter;
        HIE_fn_vComputeNewRelativeMatrix(hSPO);
    }
    return p_stNode;
}

/* Objets rangés dans ucNbVariables variables du concepteur (nœuds suivants) : chacun est traité une fois,
 * tourné (bRotate, p_vMove : transformation) ou déplacé (p_vMove : vecteur). a_pvTreated[0] est le
 * super-objet qui entraîne les autres. Rend le nœud qui suit les variables. */
static void fn_vTreatOneSpo(ubiU8 bRotate, HIE_tdstSuperObject *hObject, void *p_vMove)
{
    if (bRotate)
        fn_v_RotateOneSpoLinkedToOneSPO(hObject, (MAT_tdstTransformation *)p_vMove);
    else
        fn_v_TranslateOneSpoImmediateTeleportation(hObject, (MTH3D_tdstVector *)p_vMove);
}

static void fn_vTreatOneWayPoint(ubiU8 bRotate, void *hWayPoint, void *p_vMove)
{
    if (bRotate)
        fn_v_RotateOneWayPointLinkedToOneSPO(hWayPoint, (MAT_tdstTransformation *)p_vMove);
    else
        fn_v_TranslateOneWaypointImmediateTeleportation(hWayPoint, (MTH3D_tdstVector *)p_vMove);
}

static void fn_vTreatOneCharacter(ubiU8 bRotate, HIE_tdstSuperObject *hObject, void *p_vMove)
{
    if (bRotate)
        fn_v_RotateOneCharacterLinkedToOneSPO(hObject, (MAT_tdstTransformation *)p_vMove);
    else
        fn_v_TranslateOneCharacterImmediateTeleportation(hObject, (MTH3D_tdstVector *)p_vMove);
}

static tdstNodeInterpret *fn_p_stTreatObjectsLinkedToSpo(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                         tdstGetSetParam *p_stParam, HIE_tdstSuperObject *hSPO,
                                                         ubiU8 ucNbVariables, ubiU8 bRotate, void *p_vMove)
{
    void *a_pvTreated[AI_C_lMaxTreatedObjects];
    ubiS32 lNbTreated = 0;
    ubiU8 i;

    a_pvTreated[lNbTreated++] = hSPO;
    for (i = 0; i < ucNbVariables; i++) {
        ubiS32 lParam = p_stNode->lParam;
        ubiU8 *p_ucVar;
        ubiU32 ulType, j;
        ubiU8 ucNbElements;

        p_stNode++;
        p_ucVar = (ubiU8 *)AI_fn_p_vGetDsgVarAddress(hSO, lParam);
        ucNbElements = p_ucVar[4];            /* tableau : type des éléments (+0), nombre (+4) */
        ulType = *(ubiU32 *)p_ucVar;
        for (j = 0; j < ucNbElements; j++) {
            void *p_vObject;

            if ((ubiU8)fn_ucGetDsgVar((ubiU8)lParam, (ubiU8)j, M_hEngineObject(hSO)->h_Brain->p_stMind,
                                      p_stParam) != 1)
                continue;
            switch (ulType) {
            case AI_C_ulDsgVarTypeSuperObject:
                p_vObject = (void *)p_stParam->uParam.lValue;
                if (p_vObject == NULL || fn_b_ObjectAlreadyTreatedWithSPO(lNbTreated, a_pvTreated, p_vObject) != 0)
                    break;
                a_pvTreated[lNbTreated++] = p_vObject;
                fn_vTreatOneSpo(bRotate, p_vObject, p_vMove);
                break;
            case AI_C_ulDsgVarTypeWayPoint:
                p_vObject = (void *)p_stParam->uParam.lValue;
                if (p_vObject == NULL || fn_b_ObjectAlreadyTreatedWithSPO(lNbTreated, a_pvTreated, p_vObject) != 0)
                    break;
                a_pvTreated[lNbTreated++] = p_vObject;
                fn_vTreatOneWayPoint(bRotate, p_vObject, p_vMove);
                break;
            case AI_C_ulDsgVarTypeGraph: {
                ubiS32 k, lNbWayPoints;
                ubiS32 lUnused;

                p_vObject = (void *)p_stParam->uParam.lValue;
                if (p_vObject == NULL || fn_b_ObjectAlreadyTreatedWithSPO(lNbTreated, a_pvTreated, p_vObject) != 0)
                    break;
                a_pvTreated[lNbTreated++] = p_vObject;
                lNbWayPoints = WPG_fn_lNumberOfWaypointOfGraph(p_vObject);
                for (k = 0; k < lNbWayPoints; k++) {
                    void *hWayPoint = WPG_fn_hGetWaypointOfGraph(p_vObject, k, &lUnused);

                    if (hWayPoint != NULL)
                        fn_vTreatOneWayPoint(bRotate, hWayPoint, p_vMove);
                }
                break;
            }
            case AI_C_ulDsgVarTypePerso:
                p_vObject = AI_fn_hGetParamSuperObject(p_stParam);
                if (p_vObject == NULL || fn_b_ObjectAlreadyTreatedWithSPO(lNbTreated, a_pvTreated, p_vObject) != 0)
                    break;
                a_pvTreated[lNbTreated++] = p_vObject;
                fn_vTreatOneCharacter(bRotate, p_vObject, p_vMove);
                break;
            }
        }
    }
    return p_stNode;
}

/* 0x57750 — fait tourner, comme le super-objet hSPO, les objets rangés dans les variables qui suivent : la
 * rotation p_stRotation (exprimée dans le repère de hSPO) est ramenée dans le repère du monde */
tdstNodeInterpret *fn_v_RotateObjectsLinkedToSpos(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                  tdstGetSetParam *p_stParam, MAT_tdstTransformation *p_stRotation,
                                                  HIE_tdstSuperObject *hSPO, ubiU8 ucNbVariables)
{
    MAT_tdstTransformation *p_stSPOMatrix = AI_M_hGlobalMatrix(hSPO);
    MAT_tdstTransformation stWorldRotation;

    MAT_fn_vNormalize(p_stSPOMatrix);
    MAT_fn_vInvert(&stWorldRotation, p_stSPOMatrix);
    MAT_fn_vCompose(&stWorldRotation, p_stRotation, &stWorldRotation);
    MAT_fn_vCompose(&stWorldRotation, p_stSPOMatrix, &stWorldRotation);
    MAT_fn_vNormalize(&stWorldRotation);
    return fn_p_stTreatObjectsLinkedToSpo(hSO, p_stNode, p_stParam, hSPO, ucNbVariables, 1, &stWorldRotation);
}

/* 0x57aa0 — déplace d'un vecteur (téléportation) les objets rangés dans les variables qui suivent */
tdstNodeInterpret *fn_v_TranslateObjectsLinkedToSpos(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                     tdstGetSetParam *p_stParam, MTH3D_tdstVector *p_stMove,
                                                     HIE_tdstSuperObject *hSPO, ubiU8 ucNbVariables)
{
    return fn_p_stTreatObjectsLinkedToSpo(hSO, p_stNode, p_stParam, hSPO, ucNbVariables, 0, p_stMove);
}

/* 0x56e80 — fait tourner le super-objet d'un angle (en degrés) autour d'un axe fixe ou donné (509..513),
 * puis entraîne les objets des variables qui suivent (0 à 4 selon le rang dans la série de cinq) */
tdstNodeInterpret *fn_p_stSPORotate(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hSPO;
    MAT_tdstTransformation *p_stMatrix;
    MAT_tdstTransformation stRotation;
    MTH3D_tdstVector stAxis = {0.0f, 0.0f, 0.0f};
    MTH_tdxReal xAngle, xSqNorm, xScale;
    ubiU32 ulCase;
    ubiU8 ucNbVariables;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hSPO = stParam.uParam.hSuperObject;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xAngle = AI_fn_xGetRealParam(&stParam) * AI_C_xDegToRad;
    HIE_fn_vUpdateGlobalMatrix(hSPO);
    p_stMatrix = AI_M_hGlobalMatrix(hSPO);
    if (eProcId >= AI_C_eProcSPORotateAxisFirst && eProcId <= AI_C_eProcSPORotateAxisLast) {
        /* axe normé (inchangé s'il est déjà unitaire ; nul si sa norme est nulle) */
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        stAxis = stParam.uParam.stVector;
        xSqNorm = stAxis.xZ * stAxis.xZ + (stAxis.xX * stAxis.xX + stAxis.xY * stAxis.xY);
        xScale = xSqNorm;
        if (!(0.0f == xSqNorm) && !(1.0f == xSqNorm))
            xScale = fn_xInvSqrt(xSqNorm);
        stAxis.xY = xScale * stAxis.xY;
        stAxis.xZ = xScale * stAxis.xZ;
        stAxis.xX = stAxis.xX * xScale;
    }
    fn_vComputeRotationMatrix(eProcId, xAngle, &stAxis, &stRotation);
    MAT_fn_vCompose(p_stMatrix, p_stMatrix, &stRotation);
    MAT_fn_vNormalize(p_stMatrix);
    hSPO->lLastComputeFrame = HIE_g_lGlobalMatrixFrameCounter;
    HIE_fn_vComputeNewRelativeMatrix(hSPO);
    ulCase = (ubiU32)(eProcId - AI_C_eProcSPORotateFirst);
    if (ulCase >= AI_C_lSPORotateNbProcs) {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmProcedureNotFound, NULL);
        return p_stNode;
    }
    ucNbVariables = (ubiU8)(ulCase % AI_C_lProcsPerSeries);
    if (ucNbVariables == 0)
        return p_stNode;
    if (ucNbVariables > AI_C_ucMaxLinkedVariables)
        ucNbVariables = AI_C_ucMaxLinkedVariables;
    return fn_v_RotateObjectsLinkedToSpos(hSO, p_stNode, &stParam, &stRotation, hSPO, ucNbVariables);
}

/* 0x57550 — place le super-objet à la position donnée, puis entraîne les objets des variables qui suivent
 * (0 à 4 selon le rang dans la série de cinq) */
tdstNodeInterpret *fn_p_stSetSPOCoordinates(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hSPO;
    MAT_tdstTransformation *p_stMatrix;
    MTH3D_tdstVector stOldPos, stMove;
    ubiU32 ulCase;
    ubiU8 ucNbVariables;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hSPO = stParam.uParam.hSuperObject;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stMatrix = AI_M_hGlobalMatrix(hSPO);
    R3_CopyWord(&stOldPos.xX, &p_stMatrix->stTransformMatrix.stCol_3.xX);
    R3_CopyWord(&stOldPos.xY, &p_stMatrix->stTransformMatrix.stCol_3.xY);
    R3_CopyWord(&stOldPos.xZ, &p_stMatrix->stTransformMatrix.stCol_3.xZ);
    stMove.xX = stParam.uParam.stVector.xX - stOldPos.xX;
    stMove.xY = stParam.uParam.stVector.xY - stOldPos.xY;
    stMove.xZ = stParam.uParam.stVector.xZ - stOldPos.xZ;
    if (p_stMatrix->eType == MAT_C_ucIdentityMatrix)
        p_stMatrix->eType = MAT_C_ucTranslation;
    R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xX, &stParam.uParam.stVector.xX);
    R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xY, &stParam.uParam.stVector.xY);
    R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xZ, &stParam.uParam.stVector.xZ);
    p_stMatrix->stTransformMatrix.stCol_3.xW = 1.0f;
    hSPO->lLastComputeFrame = HIE_g_lGlobalMatrixFrameCounter;
    HIE_fn_vComputeNewRelativeMatrix(hSPO);
    GAM_fn_vAddMovedOneToTable(hSPO, &stMove);
    ulCase = (ubiU32)(eProcId - AI_C_eProcSPOCoordFirst);
    if (ulCase >= AI_C_lSPOCoordNbProcs) {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmProcedureNotFound, NULL);
        return p_stNode;
    }
    ucNbVariables = (ubiU8)(ulCase % AI_C_lProcsPerSeries);
    if (ucNbVariables == 0)
        return p_stNode;
    if (ucNbVariables > AI_C_ucMaxLinkedVariables)
        ucNbVariables = AI_C_ucMaxLinkedVariables;
    p_stNode = fn_v_TranslateObjectsLinkedToSpos(hSO, p_stNode, &stParam, &stMove, hSPO, ucNbVariables);
    AI_g_lSPOMoveUnknown = 0;
    return p_stNode;
}

/* 0x57da0 — sauve (547) ou restaure le contexte de l'effet sinusoïdal */
tdstNodeInterpret *fn_p_stSaveSinusEffectContext(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    (void)hSO;
    if (p_stNode[-1].lParam == AI_C_eProcSaveSinusContext)
        GLI_vSaveSinusContext();
    else
        GLI_vRestoreSinusContext();
    return p_stNode;
}

/* 0x57e50 — base de l'effet sinusoïdal des menus (réel) */
tdstNodeInterpret *fn_p_stBaseFrequenceForMenu(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    GLI_vSetSinEffetBase(stParam.uParam.xValue);
    return p_stNode;
}

/* 0x57ef0 — zone de transparence (minimum, maximum) d'un acteur */
tdstNodeInterpret *fn_p_stSetTransparencyZone(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, p_stNode[-1].lParam);
    tdstEngineObject *p_stObject = hPerso->ulTypeOfLinkedObject == HIE_C_ulActor ? M_hEngineObject(hPerso) : NULL;
    ubiU8 ucMin;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ucMin = (ubiU8)stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (p_stObject != NULL && p_stObject->h_StandardGame != NULL) {
        p_stObject->h_StandardGame->ucTransparencyZoneMin = ucMin;
        p_stObject->h_StandardGame->ucTransparencyZoneMax = (ubiU8)stParam.uParam.lValue;
    }
    return p_stNode;
}

/* ---- Édition des liens d'une plate-forme (SOL) ---- */

#define AI_C_eProcSOLAddPerso 487             /* ajoute un perso (position locale actuelle) */
#define AI_C_eProcSOLAddWayPoint 488          /* ajoute un point de passage (à sa position) */
#define AI_C_eProcSOLAddSuperObject 489       /* ajoute un super-objet (position locale actuelle) */
#define AI_C_eProcSOLRemovePerso 490
#define AI_C_eProcSOLRemoveObjectA 491
#define AI_C_eProcSOLRemoveObjectB 492
#define AI_C_eSOLObjSuperObject 1             /* types d'objets liés (tdeSOL_ObjType, supposés) */
#define AI_C_eSOLObjPerso 2
#define AI_C_eSOLObjWayPoint 3
#define AI_C_eSOLPersistenceScript 2          /* persistance des liens posés par l'IA (seuls retirables par l'IA) */

void GAM_fn_vAddObjetToSOLinks(tdstSuperObjectLinks *p_stLinks, void *hObject, ubiS32 eType,
                               MAT_tdstTransformation *p_stMatrix, ubiS32 ePersistence);
ubiS32 GAM_AlreadyReferencedInSOLinks(tdstSuperObjectLinks *p_stLinks, void *hObject);
void GAM_fn_vDeleteObjetFromSOLinks(tdstSuperObjectLinks *p_stLinks, ubiU32 ulIndex);
void MAT_fn_vSetIdentity(MAT_tdstTransformation *p_stT);

/* Retire l'objet des liens s'il y est et s'il a été posé par l'IA */
static void AI_fn_vRemoveFromSOLinks(tdstSuperObjectLinks *p_stSOL, void *hObject)
{
    ubiS32 lIndex = GAM_AlreadyReferencedInSOLinks(p_stSOL, hObject);

    if (lIndex != 0 && ((ubiS32 *)p_stSOL->d_ePersistenceOfLinkedObj)[lIndex - 1] == AI_C_eSOLPersistenceScript)
        GAM_fn_vDeleteObjetFromSOLinks(p_stSOL, (ubiU32)lIndex);
}

/* 0x55ac0 — ajoute à la liste de liens d'une plate-forme (argument 1) un perso, un point de passage ou un
 * super-objet (argument 2) avec sa position (487 à 489), ou l'en retire (490 à 492) */
tdstNodeInterpret *fn_p_stSOLEdit(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstGetSetParam stArg = {0};          /* non initialisé dans l'original (voir fn_p_stCode4LitCentreZDx) */
    tdstSuperObjectLinks *p_stSOL;
    MAT_tdstTransformation stMatrix;
    MTH3D_tdstVector stPosition;
    HIE_tdstSuperObject *hObject;
    MTH3D_tdstVector *p_stWayPoint;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    p_stSOL = (tdstSuperObjectLinks *)stArg.uParam.pValue;
    switch (eProcId) {
    case AI_C_eProcSOLAddPerso:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        hObject = AI_fn_hGetParamSuperObject(&stArg);
        R3_MemMove(&stMatrix, hObject->hLocalMatrix, sizeof(MAT_tdstTransformation));
        GAM_fn_vAddObjetToSOLinks(p_stSOL, hObject->hLinkedObject, AI_C_eSOLObjPerso, &stMatrix,
                                  AI_C_eSOLPersistenceScript);
        break;
    case AI_C_eProcSOLAddWayPoint:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        p_stWayPoint = (MTH3D_tdstVector *)stArg.uParam.pValue;   /* le point de passage commence par sa position */
        stPosition = *p_stWayPoint;
        MAT_fn_vSetIdentity(&stMatrix);
        if (stMatrix.eType == MAT_C_ucIdentityMatrix)
            stMatrix.eType = MAT_C_ucTranslation;
        stMatrix.stTransformMatrix.stCol_3.xX = stPosition.xX;
        stMatrix.stTransformMatrix.stCol_3.xY = stPosition.xY;
        stMatrix.stTransformMatrix.stCol_3.xZ = stPosition.xZ;
        stMatrix.stTransformMatrix.stCol_3.xW = 1.0f;
        GAM_fn_vAddObjetToSOLinks(p_stSOL, p_stWayPoint, AI_C_eSOLObjWayPoint, &stMatrix,
                                  AI_C_eSOLPersistenceScript);
        break;
    case AI_C_eProcSOLAddSuperObject:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        hObject = stArg.uParam.hSuperObject;
        R3_MemMove(&stMatrix, hObject->hLocalMatrix, sizeof(MAT_tdstTransformation));
        GAM_fn_vAddObjetToSOLinks(p_stSOL, hObject, AI_C_eSOLObjSuperObject, &stMatrix,
                                  AI_C_eSOLPersistenceScript);
        break;
    case AI_C_eProcSOLRemovePerso:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        AI_fn_vRemoveFromSOLinks(p_stSOL, AI_fn_hGetParamSuperObject(&stArg)->hLinkedObject);
        break;
    case AI_C_eProcSOLRemoveObjectA:
    case AI_C_eProcSOLRemoveObjectB:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        AI_fn_vRemoveFromSOLinks(p_stSOL, stArg.uParam.pValue);
        break;
    }
    return p_stNode;
}

/* ---- Changement de visée d'un super-objet ---- */

#define AI_C_eProcSPOSightingFirst 515        /* 515..519 : visée horizontale, puis 0 à 4 variables entraînées */
#define AI_C_eProcSPOSighting3DFirst 520      /* 520..524 : visée dans l'espace, puis 0 à 4 variables entraînées */
#define AI_C_lSPOSightingNbProcs 10
#define AI_C_xSightingVerticalLimit 0.0010000000474974513f /* direction presque verticale (composantes x et y) */

/* Valeur nulle (+0 ou -0) : test sur les bits, comme l'original */
static ubiU8 fn_bIsNullBits(const MTH_tdxReal *p_xValue)
{
    return (*(const ubiU32 *)p_xValue & 0x7FFFFFFFu) == 0;
}

/* Valeur absolue par les bits (bit de signe effacé en mémoire, comme l'original) */
static MTH_tdxReal fn_xAbsBits(MTH_tdxReal xValue)
{
    return R3_BitsFloat(R3_FloatBits(xValue) & 0x7FFFFFFFu);
}

/* Copie de l'opposé d'un vecteur (changement du bit de signe, sans calcul) */
static void fn_vCopyOppositeBits(MTH3D_tdstVector *p_stDst, const MTH3D_tdstVector *p_stSrc)
{
    ubiU32 ulX = *(const ubiU32 *)&p_stSrc->xX ^ 0x80000000u;
    ubiU32 ulY = *(const ubiU32 *)&p_stSrc->xY ^ 0x80000000u;
    ubiU32 ulZ = *(const ubiU32 *)&p_stSrc->xZ ^ 0x80000000u;

    *(ubiU32 *)&p_stDst->xX = ulX;
    *(ubiU32 *)&p_stDst->xY = ulY;
    *(ubiU32 *)&p_stDst->xZ = ulZ;
}

static void fn_vCopyVectorBits(MTH3D_tdstVector *p_stDst, const MTH3D_tdstVector *p_stSrc)
{
    R3_CopyWord(&p_stDst->xX, &p_stSrc->xX);
    R3_CopyWord(&p_stDst->xY, &p_stSrc->xY);
    R3_CopyWord(&p_stDst->xZ, &p_stSrc->xZ);
}

/* Facteur de normalisation : 1 / norme, sauf pour un carré de norme nul ou unitaire (rendu tel quel) */
static MTH_tdxReal fn_xNormalizeFactor(const MTH3D_tdstVector *p_stV)
{
    MTH_tdxReal xSq = p_stV->xZ * p_stV->xZ + (p_stV->xX * p_stV->xX + p_stV->xY * p_stV->xY);

    if (!(0.0f == xSq) && !(1.0f == xSq))
        return fn_xInvSqrt(xSq);
    return xSq;
}

static void fn_vNormalizeVector(MTH3D_tdstVector *p_stV)
{
    MTH_tdxReal xScale = fn_xNormalizeFactor(p_stV);

    p_stV->xX = p_stV->xX * xScale;
    p_stV->xY = xScale * p_stV->xY;
    p_stV->xZ = xScale * p_stV->xZ;
}

/* Visée horizontale (515..519) : le super-objet garde son axe K vertical et tourne pour que -J pointe vers la
 * direction donnée, projetée à l'horizontale (direction nulle : -J actuel, puis K actuel) */
static void fn_vSightHorizontally(MAT_tdstTransformation *p_stMatrix, MTH3D_tdstVector *p_stDir,
                                  MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ, MTH3D_tdstVector *p_stK)
{
    MTH_tdxReal xScale, xX, xY;

    p_stDir->xZ = 0.0f;
    if (fn_bIsNullBits(&p_stDir->xX) && fn_bIsNullBits(&p_stDir->xY) && fn_bIsNullBits(&p_stDir->xZ)) {
        fn_vCopyOppositeBits(p_stDir, p_stJ);
        p_stDir->xZ = 0.0f;
        if (fn_bIsNullBits(&p_stDir->xX) && fn_bIsNullBits(&p_stDir->xY) && fn_bIsNullBits(&p_stDir->xZ))
            fn_vCopyVectorBits(p_stDir, p_stK);
    }
    xScale = fn_xNormalizeFactor(p_stDir);
    xY = xScale * p_stDir->xY;
    xX = p_stDir->xX * xScale;
    p_stDir->xX = xX;
    p_stDir->xY = xY;
    p_stDir->xZ = xScale * p_stDir->xZ;
    p_stI->xX = -xY;                         /* I = K ^ dir */
    p_stI->xY = xX;
    p_stI->xZ = 0.0f;
    p_stJ->xX = -xX;                         /* J = -dir */
    p_stJ->xY = -xY;
    p_stJ->xZ = 0.0f;
    p_stK->xX = 0.0f;
    p_stK->xY = 0.0f;
    p_stK->xZ = 1.0f;
    MAT_fn_vSetRotationVectors(p_stMatrix, p_stI, p_stJ, p_stK);
}

/* Visée dans l'espace (520..524) : -J vers la direction donnée (nulle : -J actuel), I horizontal ; la
 * verticale de référence est Z, ou -J puis K actuels si la direction est presque verticale. K = dir ^ I,
 * retourné (ainsi que I) s'il pointe vers le bas de l'ancien K */
static void fn_vSightIn3D(MAT_tdstTransformation *p_stMatrix, MTH3D_tdstVector *p_stDir, MTH3D_tdstVector *p_stI,
                          MTH3D_tdstVector *p_stJ, MTH3D_tdstVector *p_stK)
{
    MTH3D_tdstVector stUp, stA, stB;
    MTH_tdxReal xScale, xZero = 0.0f, xDot;

    if (fn_bIsNullBits(&p_stDir->xX) && fn_bIsNullBits(&p_stDir->xY) && fn_bIsNullBits(&p_stDir->xZ))
        fn_vCopyOppositeBits(p_stDir, p_stJ);
    xScale = fn_xNormalizeFactor(p_stDir);
    p_stDir->xX = p_stDir->xX * xScale;
    p_stDir->xY = xScale * p_stDir->xY;
    p_stDir->xZ = xScale * p_stDir->xZ;
    if (fn_xAbsBits(p_stDir->xX) < AI_C_xSightingVerticalLimit && fn_xAbsBits(p_stDir->xY) < AI_C_xSightingVerticalLimit) {
        fn_vCopyOppositeBits(&stUp, p_stJ);
        if (fn_xAbsBits(stUp.xX) < AI_C_xSightingVerticalLimit && fn_xAbsBits(stUp.xY) < AI_C_xSightingVerticalLimit)
            fn_vCopyVectorBits(&stUp, p_stK);
    } else {
        stUp.xX = 0.0f;
        stUp.xY = 0.0f;
        stUp.xZ = 1.0f;
    }
    /* A = up ^ dir, sans sa composante z (posée à 0) ; B = dir ^ A */
    stA.xX = R3_FMS(stUp.xY, p_stDir->xZ, stUp.xZ * p_stDir->xY);
    stA.xY = R3_FMS(stUp.xZ, p_stDir->xX, stUp.xX * p_stDir->xZ);
    stA.xZ = xZero;
    stB.xY = R3_FMS(p_stDir->xZ, stA.xX, p_stDir->xX * xZero);
    stB.xX = R3_FMS(p_stDir->xY, xZero, p_stDir->xZ * stA.xY);
    stB.xZ = R3_FMS(p_stDir->xX, stA.xY, p_stDir->xY * stA.xX);
    xDot = R3_FMA(p_stK->xZ, stB.xZ, R3_FMA(p_stK->xX, stB.xX, p_stK->xY * stB.xY));
    if (xDot < xZero) {
        fn_vCopyOppositeBits(p_stI, &stA);
        fn_vCopyOppositeBits(p_stJ, p_stDir);
        fn_vCopyOppositeBits(p_stK, &stB);
    } else {
        fn_vCopyVectorBits(p_stI, &stA);
        fn_vCopyOppositeBits(p_stJ, p_stDir);
        fn_vCopyVectorBits(p_stK, &stB);
    }
    fn_vNormalizeVector(p_stI);
    fn_vNormalizeVector(p_stJ);
    fn_vNormalizeVector(p_stK);
    MAT_fn_vSetRotationVectors(p_stMatrix, p_stI, p_stJ, p_stK);
    MAT_fn_vNormalize(p_stMatrix);
}

/* 0x56480 — oriente un super-objet (argument 1) vers une direction (argument 2), horizontalement (515..519) ou
 * dans l'espace (520..524), puis entraîne dans la même rotation les objets des variables qui suivent (0 à 4
 * selon le rang dans la série de cinq). Hors de ces identifiants, la matrice ne change pas mais les objets d'une
 * liste vide sont « entraînés » quand même. */
tdstNodeInterpret *fn_p_stSPOChangeSighting(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hSPO;
    MAT_tdstTransformation *p_stMatrix;
    MAT_tdstTransformation stOldMatrix, stRotation;
    MTH3D_tdstVector stDir, stI, stJ, stK;
    ubiU32 ulCase;
    ubiU8 ucNbVariables;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hSPO = stParam.uParam.hSuperObject;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    fn_vCopyVectorBits(&stDir, &stParam.uParam.stVector);
    p_stMatrix = AI_M_hGlobalMatrix(hSPO);
    MAT_fn_vGetRotationVectorBaseI(p_stMatrix, &stI);
    MAT_fn_vGetRotationVectorBaseJ(p_stMatrix, &stJ);
    MAT_fn_vGetRotationVectorBaseK(p_stMatrix, &stK);
    R3_MemMove(&stOldMatrix, p_stMatrix, sizeof(MAT_tdstTransformation));
    if (eProcId >= AI_C_eProcSPOSightingFirst && eProcId < AI_C_eProcSPOSighting3DFirst) {
        fn_vSightHorizontally(p_stMatrix, &stDir, &stI, &stJ, &stK);
        hSPO->lLastComputeFrame = HIE_g_lGlobalMatrixFrameCounter;
        HIE_fn_vComputeNewRelativeMatrix(hSPO);
    } else if (eProcId >= AI_C_eProcSPOSighting3DFirst
               && eProcId < AI_C_eProcSPOSightingFirst + AI_C_lSPOSightingNbProcs) {
        fn_vSightIn3D(p_stMatrix, &stDir, &stI, &stJ, &stK);
        hSPO->lLastComputeFrame = HIE_g_lGlobalMatrixFrameCounter;
        HIE_fn_vComputeNewRelativeMatrix(hSPO);
    }
    /* rotation appliquée : ancienne matrice inversée composée avec la nouvelle */
    MAT_fn_vInvert(&stOldMatrix, &stOldMatrix);
    MAT_fn_vCompose(&stOldMatrix, &stOldMatrix, p_stMatrix);
    MAT_fn_vNormalize(&stOldMatrix);
    MAT_fn_vGetRotationVectorBaseI(&stOldMatrix, &stI);
    MAT_fn_vGetRotationVectorBaseJ(&stOldMatrix, &stJ);
    MAT_fn_vGetRotationVectorBaseK(&stOldMatrix, &stK);
    MAT_fn_vSetIdentity(&stRotation);
    MAT_fn_vSetRotationVectors(&stRotation, &stI, &stJ, &stK);
    ucNbVariables = 0;
    ulCase = (ubiU32)(eProcId - AI_C_eProcSPOSightingFirst);
    if (ulCase < AI_C_lSPOSightingNbProcs) {
        ucNbVariables = (ubiU8)(ulCase % AI_C_lProcsPerSeries);
        if (ucNbVariables == 0)
            return p_stNode;
    }
    if (ucNbVariables > AI_C_ucMaxLinkedVariables)
        ucNbVariables = AI_C_ucMaxLinkedVariables;
    return fn_v_RotateObjectsLinkedToSpos(hSO, p_stNode, &stParam, &stRotation, hSPO, ucNbVariables);
}
