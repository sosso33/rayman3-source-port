/*
 * proc_ecran.c — procédures de l'IA : zones de collision placées, position imposée, viewports (écran partagé),
 * carte du monde, déplacements différés (« batch »), réorientation 3D d'un personnage ou d'un de ses canaux.
 * EN: proc_ecran.c — AI procedures: placed collision zones, forced position, viewports (split screen), world
 * map, deferred ("batch") moves, 3D reorientation of a character or one of its channels.
 */
#include "ai_fn2.h"

#define AI_C_uwErmProcedureNotFound2 40       /* erreur de l'IA : identifiant de procédure inattendu (supposé)
                                               * EN: AI error: unexpected procedure identifier (assumed) */

#define AI_C_eProcZdxPosZdm 335               /* type de zone 1 | EN: zone type 1 */
#define AI_C_eProcZdxPosZdd 336               /* type de zone 0 | EN: zone type 0 */
#define AI_C_eProcZdxPosZde 337               /* type de zone 2 | EN: zone type 2 */
#define AI_C_eProcZdxGameMaterial 338
#define AI_C_wZdxTypeAlignedBox 8             /* type d'élément : boîte alignée indexée (supposé)
                                               * EN: element type: indexed aligned box (assumed) */
#define AI_C_eProcFixePositionFirst 218       /* 218, 219 */
#define AI_C_eProcFixePositionLast 219
#define AI_C_eProcViewportSize 343            /* largeur et hauteur en pour cent | EN: width and height in percent */
#define AI_C_eProcViewportRect 344            /* quatre valeurs | EN: four values */
#define AI_C_eProcViewportMove 345            /* 345, 346 : deux valeurs × 10, mode 3 ou 4
                                               * EN: 345, 346: two values × 10, mode 3 or 4 */
#define AI_C_eProcViewportMoveB 346
#define AI_C_eProcViewportPos 347
#define AI_C_eProcViewportRatio 348
#define AI_C_eProcWorldMapSet 374
#define AI_C_eProcWorldMapGet 375
#define AI_C_eProcWorldMapFlag 376
#define AI_C_lMaxBatchEntries 20
#define AI_C_ucBatchNoChannel 255
#define AI_C_eProcReorient 185                /* 185, 186 : personnage ; 251, 252 : canal du personnage
                                               * EN: 185, 186: character; 251, 252: channel of the character */
#define AI_C_eProcReorientAroundPoint 186     /* rotation autour d'un point (argument de plus)
                                               * EN: rotation around a point (one more argument) */
#define AI_C_eProcReorientChannel 251
#define AI_C_eProcReorientChannelAroundPoint 252

/* 0x611f0 — place une zone de collision (arguments : acteur, numéro à partir de 1, position) : sphère placée à
 * la position, boîte alignée déplacée pour que son premier coin y soit
 * EN: places a collision zone (arguments: actor, number from 1, position): sphere placed at the position,
 * aligned box moved so that its first corner is there */
tdstNodeInterpret *fn_p_stFixePositionZDx(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hActor;
    ubiS32 lIndex;
    AI_tdstCollideObject_ *p_stZdx;
    ubiS16 wMin = 0, wMax = 0;
    MTH3D_tdstVector stA, stB;
    MTH_tdxReal xDX, xDY, xDZ;
    ubiU8 ucType;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hActor = AI_fn_hGetParamSuperObject(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lIndex = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    switch (eProcId) {
    case AI_C_eProcZdxPosZdm: ucType = 1; break;
    case AI_C_eProcZdxPosZdd: ucType = 0; break;
    case AI_C_eProcZdxPosZde: ucType = 2; break;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmProcedureNotFound2, NULL);
        return p_stNode;
    }
    p_stZdx = fn_hGetCollideZdxOfTypeAtIndex(ucType, (ubiU16)(lIndex - 1), hActor);
    if (p_stZdx == NULL)
        return p_stNode;
    if (*p_stZdx->p_wType == AI_C_wZdxTypeSphere) {
        COL_vSetPointOfObject(p_stZdx, &stParam.uParam.stVector, 0);
    } else if (*p_stZdx->p_wType == AI_C_wZdxTypeAlignedBox) {
        COL_vGetMinMaxPointOfIndexedAlignedBox(p_stZdx, 0, 0, &wMax, &wMin);
        COL_vGetPointOfObject(p_stZdx, &stA, wMax);
        COL_vGetPointOfObject(p_stZdx, &stB, wMin);
        xDX = stParam.uParam.stVector.xX - stA.xX;
        xDY = stParam.uParam.stVector.xY - stA.xY;
        xDZ = stParam.uParam.stVector.xZ - stA.xZ;
        stA.xX = stA.xX + xDX;
        stA.xY = stA.xY + xDY;
        stA.xZ = stA.xZ + xDZ;
        stB.xX = stB.xX + xDX;
        stB.xY = stB.xY + xDY;
        stB.xZ = stB.xZ + xDZ;
        COL_vSetPointOfObject(p_stZdx, &stA, wMax);
        COL_vSetPointOfObject(p_stZdx, &stB, wMin);
    }
    return p_stNode;
}

/* 0x61450 — matériau de jeu d'une zone (338) : la zone est cherchée, rien d'autre n'est fait
 * EN: game material of a zone (338): the zone is looked up, nothing else is done */
tdstNodeInterpret *fn_p_stChangeGameMaterialZDx(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hActor;
    ubiS32 lIndex;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hActor = AI_fn_hGetParamSuperObject(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lIndex = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (eProcId == AI_C_eProcZdxGameMaterial)
        fn_hGetCollideZdxOfTypeAtIndex(2, (ubiU16)(lIndex - 1), hActor);
    else
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmProcedureNotFound2, NULL);
    return p_stNode;
}

/* 0x61580 — position imposée d'un acteur (218, 219) : par la mécanique s'il en a une, sinon sur sa matrice
 * EN: forced position of an actor (218, 219): through the mechanics if it has one, otherwise on its matrix */
tdstNodeInterpret *fn_p_stFixePositionPerso(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hActor;
    void *p_stDynam;
    MAT_tdstTransformation *p_stMatrix;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hActor = AI_fn_hGetParamSuperObject(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (eProcId < AI_C_eProcFixePositionFirst || eProcId > AI_C_eProcFixePositionLast) {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmProcedureNotFound2, NULL);
        return p_stNode;
    }
    p_stDynam = M_hEngineObject(hActor)->h_Dynam;
    if (p_stDynam != NULL && fn_p_stDynamGetDynamics(p_stDynam) != NULL) {
        MEC_vInitTranslation(fn_p_stDynamGetDynamics(p_stDynam), hActor, &stParam.uParam.stVector);
        return p_stNode;
    }
    p_stMatrix = AI_M_hGlobalMatrix(hActor);
    if (p_stMatrix->eType == MAT_C_ucIdentityMatrix)
        p_stMatrix->eType = MAT_C_ucTranslation;
    R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xX, &stParam.uParam.stVector.xX);
    R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xY, &stParam.uParam.stVector.xY);
    R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xZ, &stParam.uParam.stVector.xZ);
    p_stMatrix->stTransformMatrix.stCol_3.xW = 1.0f;
    HIE_fn_vComputeNewRelativeMatrix(hActor);
    return p_stNode;
}

/* 0x61700 — viewports (écran partagé ; premier argument : viewport) : taille en pour cent (343, bornée à
 * [0, 100]), rectangle (344), déplacement (345, 346 : valeurs × 10), position (347), rapport (348)
 * EN: viewports (split screen; first argument: viewport): size in percent (343, clamped to [0, 100]),
 * rectangle (344), move (345, 346: values × 10), position (347), ratio (348) */
tdstNodeInterpret *fn_p_stChangeScreen(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    ubiU32 ulViewport;
    ubiS32 lA, lB, lC;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulViewport = stParam.uParam.lValue;
    switch (eProcId) {
    case AI_C_eProcViewportRect:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lA = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lB = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lC = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vChangeViewPortPercent(0, ulViewport, 2, 0, 0, lA, lB, lC, stParam.uParam.lValue, 0, 0);
        break;
    case AI_C_eProcViewportSize:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lA = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lB = stParam.uParam.lValue;
        if (lA < 0)
            lA = 0;
        if (lA > 100)
            lA = 100;
        if (lB < 0)
            lB = 0;
        if (lB > 100)
            lB = 100;
        fn_vChangeViewPortPercent(0, ulViewport, 1, lA, lB, 0, 0, 0, 0, 0, 0);
        break;
    case AI_C_eProcViewportMove:
    case AI_C_eProcViewportMoveB:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lA = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vChangeViewPortPercent(0, ulViewport, eProcId == AI_C_eProcViewportMoveB ? 4 : 3, 0, 0, 0, 0, 0, 0,
                                  lA * 10, stParam.uParam.lValue * 10);
        break;
    case AI_C_eProcViewportPos:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lA = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vChangeViewPortPercent(0, ulViewport, 3, 0, 0, 0, 0, 0, 0, lA, stParam.uParam.lValue);
        break;
    case AI_C_eProcViewportRatio:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vChangeViewportRatio(0, ulViewport, AI_fn_xGetRealParam(&stParam));
        break;
    }
    return p_stNode;
}

/* Valeur entière (élément 0) dans la variable du concepteur n° de la référence du nœud
 * EN: Integer value (element 0) into designer variable no. of the node's reference */
static void fn_vSetWorldMapDsgVar(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiU8 *p_ucValue,
                                  ubiU8 bReset)
{
    tdstGetSetParam stParam;
    ubiU8 ucDsgVar = (ubiU8)p_stNode->lParam;

    if (bReset) {
        *p_ucValue = 0;
        stParam.uParam.lValue = 0;
    } else {
        stParam.uParam.lValue = *p_ucValue;
    }
    stParam.eType = AI_C_eGetSetTypeInteger;
    fn_ucSetDsgVar(ucDsgVar, 0, M_hEngineObject(hSO)->h_Brain->p_stMind, &stParam);
}

/* 0x61bf0 — carte du monde : deux valeurs (374, mémorisées si la carte est inactive), lues dans deux variables
 * du concepteur (375, remises à zéro si la carte est active), drapeau (376)
 * EN: world map: two values (374, stored if the map is inactive), read into two designer variables (375, reset
 * to zero if the map is active), flag (376) */
tdstNodeInterpret *fn_p_stWorldMapProc(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;

    switch (p_stNode[-1].lParam) {
    case AI_C_eProcWorldMapFlag:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_stEngine->ucWorldMapFlag = (ubiU8)stParam.uParam.lValue;
        break;
    case AI_C_eProcWorldMapGet:
        fn_vSetWorldMapDsgVar(hSO, &p_stNode[0], &p_stEngine->ucWorldMapValueA, p_stEngine->bWorldMapActive != 0);
        fn_vSetWorldMapDsgVar(hSO, &p_stNode[1], &p_stEngine->ucWorldMapValueB, p_stEngine->bWorldMapActive != 0);
        p_stNode += 2;
        break;
    case AI_C_eProcWorldMapSet:
        /* vague 10 : condition inversée corrigée (greffe sur Wood_11) : valeurs mémorisées carte INACTIVE
         * EN: wave 10: inverted condition fixed (grafted onto Wood_11): values stored with the map INACTIVE */
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        if (p_stEngine->bWorldMapActive == 0)
            p_stEngine->ucWorldMapValueA = (ubiU8)stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        if (p_stEngine->bWorldMapActive == 0)
            p_stEngine->ucWorldMapValueB = (ubiU8)stParam.uParam.lValue;
        break;
    }
    return p_stNode;
}

/* Nouvelle entrée de la table des déplacements différés pour le personnage de l'ultra-opérateur (le
 * super-objet courant s'il n'est pas écrit) ; NULL si la table est pleine
 * EN: New entry of the deferred moves table for the ultra-operator's character (the current superobject if it
 * is not written); NULL if the table is full */
static AI_tdstBatchEntry_ *fn_p_stNewBatchEntry(HIE_tdstSuperObject *hSO, ubiS32 eProcId)
{
    HIE_tdstSuperObject *hPerso = hSO;
    AI_tdstBatchEntry_ *p_stEntry;

    if (AI_g_uwNbBatchEntries >= AI_C_lMaxBatchEntries)
        return NULL;
    p_stEntry = &AI_g_a_stBatchEntries[AI_g_uwNbBatchEntries];
    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetProcedureUltraOperator(eProcId), hSO, &hPerso);
    p_stEntry->hPerso = hPerso;
    return p_stEntry;
}

/* 0x63490 — déplacement différé : synchroniser le personnage avec un acteur
 * EN: deferred move: synchronize the character with an actor */
tdstNodeInterpret *fn_p_stBatchSynchroPersoWithPerso(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    AI_tdstBatchEntry_ *p_stEntry = fn_p_stNewBatchEntry(hSO, p_stNode[-1].lParam);

    if (p_stEntry == NULL)
        return fn_p_stSwapNextParameter(p_stNode);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stEntry->uData.stSynchro.hTarget = AI_fn_hGetParamSuperObject(&stParam);
    p_stEntry->uData.stSynchro.ucChannel = AI_C_ucBatchNoChannel;
    AI_g_uwNbBatchEntries++;
    p_stEntry->ucType = AI_C_ucBatchSynchro;
    return p_stNode;
}

/* 0x635c0 — déplacement différé : orientation (arguments : mode, deux vecteurs, durée)
 * EN: deferred move: orientation (arguments: mode, two vectors, duration) */
tdstNodeInterpret *fn_p_stBatchSetPersoOrientation(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    AI_tdstBatchEntry_ *p_stEntry = fn_p_stNewBatchEntry(hSO, p_stNode[-1].lParam);

    if (p_stEntry == NULL)
        return fn_p_stSwapNextParameter(p_stNode);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stEntry->uData.stOrientation.ucMode = (ubiU8)stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stEntry->uData.stOrientation.stA.xX = stParam.uParam.stVector.xX;
    p_stEntry->uData.stOrientation.stA.xY = stParam.uParam.stVector.xY;
    p_stEntry->uData.stOrientation.stA.xZ = stParam.uParam.stVector.xZ;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stEntry->uData.stOrientation.stB.xX = stParam.uParam.stVector.xX;
    p_stEntry->uData.stOrientation.stB.xY = stParam.uParam.stVector.xY;
    p_stEntry->uData.stOrientation.stB.xZ = stParam.uParam.stVector.xZ;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stEntry->uData.stOrientation.uwDuration = (ubiU16)stParam.uParam.lValue;
    AI_g_uwNbBatchEntries++;
    p_stEntry->ucType = AI_C_ucBatchOrientation;
    return p_stNode;
}

/* 0x63740 — déplacement différé : le personnage à une position (arguments : acteur qui doit être lui-même,
 * canal qui doit valoir 255, position) ; sinon les arguments restants sont sautés
 * EN: deferred move: the character at a position (arguments: actor which must be itself, channel which must be
 * 255, position); otherwise the remaining arguments are skipped */
tdstNodeInterpret *fn_p_stBatchSetPersoAtModulePosition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    AI_tdstBatchEntry_ *p_stEntry = fn_p_stNewBatchEntry(hSO, p_stNode[-1].lParam);

    if (p_stEntry == NULL)
        return fn_p_stSwapNextParameter(p_stNode);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stEntry->uData.stSynchro.hTarget = AI_fn_hGetParamSuperObject(&stParam);
    if (p_stEntry->uData.stSynchro.hTarget == p_stEntry->hPerso)
        return fn_p_stSwapNextParameter(p_stNode);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stEntry->uData.stSynchro.ucChannel = (ubiU8)stParam.uParam.lValue;
    if ((ubiU8)stParam.uParam.lValue == AI_C_ucBatchNoChannel)
        return fn_p_stSwapNextParameter(p_stNode);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stEntry->uData.stSynchro.stPosition.xX = stParam.uParam.stVector.xX;
    p_stEntry->uData.stSynchro.stPosition.xY = stParam.uParam.stVector.xY;
    p_stEntry->uData.stSynchro.stPosition.xZ = stParam.uParam.stVector.xZ;
    p_stEntry->ucType = AI_C_ucBatchModulePosition;
    AI_g_uwNbBatchEntries++;
    return p_stNode;
}

/* Copie d'un vecteur reçu d'un paramètre (lfs / stfs) | EN: Copy of a vector received from a parameter (lfs / stfs) */
static void fn_vCopyVector(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc)
{
    p_stDst->xX = p_stSrc->xX;
    p_stDst->xY = p_stSrc->xY;
    p_stDst->xZ = p_stSrc->xZ;
}

/* 0x63bf0 — réoriente le personnage (185, 186) ou un de ses canaux (251, 252 ; arguments de plus : canal,
 * vecteurs déjà dans le repère du personnage) selon deux vecteurs ; 186 et 252 tournent autour d'un point
 * EN: reorients the character (185, 186) or one of its channels (251, 252; extra arguments: channel, vectors
 * already in the character's frame) according to two vectors; 186 and 252 rotate around a point */
tdstNodeInterpret *fn_p_st3DProc_ForReorientation(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = hSO, *hOriginalPerso, *hChannelSO = NULL, *hChild;
    ubiU8 ucChannel = AI_C_ucBatchNoChannel, bAroundPoint = 0, bLocalAxes = 1, ucMode;
    MTH3D_tdstVector stA, stB, stPoint = {0, 0, 0}, stOld = {0, 0, 0}, stNew, stPos;
    MAT_tdstTransformation *p_stMatrix;
    tdst3dData *p_st3dData;
    void *p_stDynam;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetProcedureUltraOperator(eProcId), hSO, &hPerso);
    hOriginalPerso = hPerso;
    if (eProcId == AI_C_eProcReorientChannel || eProcId == AI_C_eProcReorientChannelAroundPoint) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucChannel = (ubiU8)stParam.uParam.lValue;
        if (ucChannel == AI_C_ucBatchNoChannel)
            return fn_p_stSwapNextParameter(p_stNode);
        p_st3dData = M_hEngineObject(hPerso)->h_3dData;
        if (ucChannel > p_st3dData->ulNumberOfChannels)
            hChannelSO = NULL;
        else if (p_st3dData->hArrayOfChannels != NULL)
            hChannelSO = p_st3dData->hArrayOfChannels[ucChannel].hSuperObject;
        else
            hChannelSO = NULL;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        bAroundPoint = eProcId == AI_C_eProcReorientChannelAroundPoint;
        bLocalAxes = (ubiU8)stParam.uParam.lValue;
    } else if (eProcId != AI_C_eProcReorient && eProcId != AI_C_eProcReorientAroundPoint) {
        return p_stNode;
    }
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    fn_vCopyVector(&stA, &stParam.uParam.stVector);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    fn_vCopyVector(&stB, &stParam.uParam.stVector);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    bAroundPoint |= eProcId == AI_C_eProcReorientAroundPoint;
    ucMode = (ubiU8)stParam.uParam.lValue;
    if (bAroundPoint) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vCopyVector(&stPoint, &stParam.uParam.stVector);
    }
    HIE_fn_vUpdateGlobalMatrix(hPerso);
    if (ucChannel != AI_C_ucBatchNoChannel) {
        if (bLocalAxes == 0) {
            p_stMatrix = AI_M_hGlobalMatrix(hPerso);
            MAT_fn_vApplyOnVector(&stA, p_stMatrix, &stA);
            MAT_fn_vApplyOnVector(&stB, p_stMatrix, &stB);
        }
        if (hChannelSO != NULL)
            hPerso = hChannelSO;
    }
    p_stMatrix = AI_M_hGlobalMatrix(hPerso);
    if (bAroundPoint)
        MAT_fn_vApplyOnVector(&stOld, p_stMatrix, &stPoint);
    AI_vComputeNewRotationMatrix(p_stMatrix, R3_FloatBits(stA.xX), R3_FloatBits(stA.xY), R3_FloatBits(stA.xZ),
                                 R3_FloatBits(stB.xX), R3_FloatBits(stB.xY), R3_FloatBits(stB.xZ), ucMode);
    if (bAroundPoint) {
        /* le point garde sa position : translation += ancienne image - nouvelle image
         * EN: the point keeps its position: translation += old image - new image */
        MAT_fn_vApplyOnVector(&stNew, p_stMatrix, &stPoint);
        stOld.xY = stOld.xY - stNew.xY;
        stOld.xZ = stOld.xZ - stNew.xZ;
        stOld.xX = stOld.xX - stNew.xX;
        R3_CopyWord(&stPos.xX, &p_stMatrix->stTransformMatrix.stCol_3.xX);
        R3_CopyWord(&stPos.xY, &p_stMatrix->stTransformMatrix.stCol_3.xY);
        R3_CopyWord(&stPos.xZ, &p_stMatrix->stTransformMatrix.stCol_3.xZ);
        stPos.xX = stPos.xX + stOld.xX;
        stPos.xY = stPos.xY + stOld.xY;
        stPos.xZ = stPos.xZ + stOld.xZ;
        if (p_stMatrix->eType == MAT_C_ucIdentityMatrix)
            p_stMatrix->eType = MAT_C_ucTranslation;
        R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xX, &stPos.xX);
        R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xY, &stPos.xY);
        R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xZ, &stPos.xZ);
        p_stMatrix->stTransformMatrix.stCol_3.xW = 1.0f;
    }
    HIE_fn_vComputeNewRelativeMatrix(hPerso);
    if (ucChannel == AI_C_ucBatchNoChannel && p_stMatrix != NULL) {
        p_stDynam = M_hEngineObject(hPerso)->h_Dynam;
        if (p_stDynam != NULL && fn_p_stDynamGetDynamics(p_stDynam) != NULL)
            MEC_vImposeRotationMatrix(fn_p_stDynamGetDynamics(M_hEngineObject(hPerso)->h_Dynam), p_stMatrix);
    }
    for (hChild = hPerso->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
        HIE_fn_vInvalidateHierarchy(hChild);
    if (ucChannel != AI_C_ucBatchNoChannel)
        M_hEngineObject(hOriginalPerso)->h_3dData->bAnimMatrixChanged = 1;
    return p_stNode;
}
