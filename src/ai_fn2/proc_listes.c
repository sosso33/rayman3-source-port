/*
 * proc_listes.c — procédures de l'IA sur les listes de personnages (remplissage par famille ou modèle,
 * ajout, tri, sélection), zones ZDD / ZDE des personnages d'une liste, points de vie, caméra.
 * EN: proc_listes.c — AI procedures on character lists (filling by family or model, adding, sorting,
 * selection), ZDD / ZDE zones of the characters of a list, hit points, camera.
 */
#include "ai_fn2.h"

#define AI_C_eProcListPut 27
#define AI_C_eProcListInsertAt 28
#define AI_C_eProcListDeleteAt 29
#define AI_C_eProcListFindAndDelete 30
#define AI_C_eProcListSelect0 31
#define AI_C_eProcListSelect1 32
#define AI_C_eProcListSort 33
#define AI_C_eProcListSortByFamily 34
#define AI_C_eProcListSortByModel 35
#define AI_C_eProcListFillFamily 36
#define AI_C_eProcListFillModel 37
#define AI_C_eProcListRemoveFamily 38
#define AI_C_eProcListRemoveModel 39
#define AI_C_eProcZddOn 20
#define AI_C_eProcZddOff 21
#define AI_C_eProcZdeOnAllTypes 22
#define AI_C_eProcZdeOffAllTypes 23
#define AI_C_eProcZdeOn 24
#define AI_C_eProcZdeOff 25
#define AI_C_eProcZdeTypeToType 26
#define AI_C_eProcHitPointsMaxSet 6
#define AI_C_eProcHitPointsMaxInit 7
#define AI_C_eProcHitPointsMaxMax 8
#define AI_C_eProcHitPointsMaxAdd 9
#define AI_C_eProcHitPointsMaxSub 10
#define AI_C_eProcHitPointsSet 0
#define AI_C_eProcHitPointsSetInit 1
#define AI_C_eProcHitPointsInit 2
#define AI_C_eProcHitPointsMax 3
#define AI_C_eProcHitPointsAdd 4
#define AI_C_eProcHitPointsSub 5
#define AI_C_eProcCameraResetOnPerso 173
#define AI_C_lNbCameraPositions 8
#define AI_C_xCameraDefaultCoef 0.03f
#define AI_C_eProcResurrection 107

/* Famille d'un acteur (données 3D) | EN: Family of an actor (3D data) */
static void *fn_hGetActorFamily(HIE_tdstSuperObject *hSO)
{
    return M_hEngineObject(hSO)->h_3dData->h_Family;
}

/* 0x67b70 — ajoute à la liste (tant qu'elle n'est pas pleine) les acteurs de la famille donnée parmi hSO et
 * ses descendants (parcours en profondeur ; l'original déroule cinq niveaux avant de s'appeler lui-même)
 * EN: adds to the list (as long as it is not full) the actors of the given family among hSO and its descendants
 * (depth-first traversal; the original unrolls five levels before calling itself) */
void fn_vFillListWithAllPersoOfAFamilly(tdstList *p_stList, HIE_tdstSuperObject *hSO, void *hFamily)
{
    HIE_tdstSuperObject *hChild;

    if (!(p_stList->ucNbElements < p_stList->ucMaxElements))
        return;
    if (hSO->ulTypeOfLinkedObject == HIE_C_ulActor && fn_hGetActorFamily(hSO) == hFamily)
        fn_vPutInList(p_stList, hSO);
    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
        fn_vFillListWithAllPersoOfAFamilly(p_stList, hChild, hFamily);
}

/* Modèle d'IA d'un acteur, NULL s'il n'a pas de cerveau | EN: AI model of an actor, NULL if it has no brain */
static void *fn_p_stGetActorModel(HIE_tdstSuperObject *hSO, ubiU8 *p_bHasBrain)
{
    tdstBrain *p_stBrain = M_hEngineObject(hSO)->h_Brain;

    *p_bHasBrain = p_stBrain != NULL;
    return p_stBrain != NULL ? p_stBrain->p_stMind->p_stAIModel : NULL;
}

/* 0x677a0 — même chose pour les acteurs du modèle d'IA donné | EN: same thing for the actors of the given AI model */
void fn_vFillListWithAllPersoOfAModel(tdstList *p_stList, HIE_tdstSuperObject *hSO, void *p_stModel)
{
    HIE_tdstSuperObject *hChild;
    ubiU8 bHasBrain;

    if (!(p_stList->ucNbElements < p_stList->ucMaxElements))
        return;
    if (hSO->ulTypeOfLinkedObject == HIE_C_ulActor) {
        void *p_stActorModel = fn_p_stGetActorModel(hSO, &bHasBrain);

        if (bHasBrain && p_stActorModel == p_stModel)
            fn_vPutInList(p_stList, hSO);
    }
    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
        fn_vFillListWithAllPersoOfAModel(p_stList, hChild, p_stModel);
}

/* 0x67400 — opérations sur une liste (premier argument) : ajout, insertion, suppression, sélection, tri,
 * remplissage par famille ou modèle (depuis le monde dynamique), retrait d'une famille ou d'un modèle
 * EN: operations on a list (first argument): add, insert, remove, select, sort, fill by family or model (from
 * the dynamic world), removal of a family or model */
tdstNodeInterpret *fn_p_stListProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    tdstGetSetParam stParam2 = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject **p_hDynamicWorld = &GAM_g_hDynamicWorld;
    tdstList *p_stList;
    HIE_tdstSuperObject *hPerso;
    ubiU32 ulIndex;
    void *p_vValue;
    ubiU8 bHasBrain;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stList = (tdstList *)stParam.uParam.pValue;
    switch (eProcId) {
    case AI_C_eProcListPut:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vPutInList(p_stList, AI_fn_hGetParamSuperObject(&stParam));
        break;
    case AI_C_eProcListInsertAt:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam2);
        fn_vInsertPersoAtPositionInList(p_stList, AI_fn_hGetParamSuperObject(&stParam), (ubiU8)stParam2.uParam.lValue);
        break;
    case AI_C_eProcListDeleteAt:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vDeletePersoAtPositionInList(p_stList, (ubiU8)stParam.uParam.lValue);
        break;
    case AI_C_eProcListFindAndDelete:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_bFindPersoAndDeleteInList(p_stList, AI_fn_hGetParamSuperObject(&stParam));
        break;
    case AI_C_eProcListSelect0:
        return fn_p_stListSelect(p_stList, 0, p_stNode);
    case AI_C_eProcListSelect1:
        return fn_p_stListSelect(p_stList, 1, p_stNode);
    case AI_C_eProcListSort:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam2);
        return fn_p_stListSort(p_stList, (ubiU8)stParam.uParam.lValue, (ubiS8)stParam2.uParam.lValue, p_stNode);
    case AI_C_eProcListSortByFamily:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vSortListByFamily(p_stList, (void *)stParam.uParam.pValue);
        break;
    case AI_C_eProcListSortByModel:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vSortListByModel(p_stList, (void *)stParam.uParam.pValue);
        break;
    case AI_C_eProcListFillFamily:
        p_stList->ucNbElements = 0;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam2);
        fn_vFillListWithAllPersoOfAFamilly(p_stList, *p_hDynamicWorld, (void *)stParam2.uParam.pValue);
        break;
    case AI_C_eProcListFillModel:
        p_stList->ucNbElements = 0;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam2);
        fn_vFillListWithAllPersoOfAModel(p_stList, *p_hDynamicWorld, (void *)stParam2.uParam.pValue);
        break;
    case AI_C_eProcListRemoveFamily:
        /* retire de la liste les personnages de la famille donnée
         * EN: removes from the list the characters of the given family */
        ulIndex = 0;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam2);
        p_vValue = (void *)stParam2.uParam.pValue;
        for (hPerso = fn_p_stGetPersoInList(p_stList, 0); hPerso != NULL;
             hPerso = fn_p_stGetPersoInList(p_stList, (ubiU8)ulIndex)) {
            if (fn_hGetActorFamily(hPerso) == p_vValue)
                fn_vDeletePersoAtPositionInList(p_stList, (ubiU8)ulIndex);
            else
                ulIndex++;
        }
        break;
    case AI_C_eProcListRemoveModel:
        ulIndex = 0;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam2);
        p_vValue = (void *)stParam2.uParam.pValue;
        for (hPerso = fn_p_stGetPersoInList(p_stList, 0); hPerso != NULL;
             hPerso = fn_p_stGetPersoInList(p_stList, (ubiU8)ulIndex)) {
            void *p_stModel = fn_p_stGetActorModel(hPerso, &bHasBrain);

            if (bHasBrain && p_stModel == p_vValue)
                fn_vDeletePersoAtPositionInList(p_stList, (ubiU8)ulIndex);
            else
                ulIndex++;
        }
        break;
    }
    return p_stNode;
}

/* 0x67e40 — zones des personnages d'une liste (premier argument) : ZDD actives (20) ou non (21), ZDE de tous
 * types (22, 23) ou d'un masque de types (24, 25), changement de type de ZDE (26)
 * EN: zones of the characters of a list (first argument): ZDD active (20) or not (21), ZDE of all types (22,
 * 23) or of a type mask (24, 25), change of ZDE type (26) */
tdstNodeInterpret *fn_p_stListZDDZDEProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstList *p_stList;
    ubiU16 uwType, uwMask = 0;
    ubiS16 wZone;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stList = (tdstList *)stParam.uParam.pValue;
    if (eProcId == AI_C_eProcZdeTypeToType) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        uwType = (ubiU16)stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vAffectTypeZdeWithTypeZdeInList(p_stList, hSO, uwType, (ubiU16)stParam.uParam.lValue);
        return p_stNode;
    }
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    wZone = (ubiS16)stParam.uParam.lValue;
    if (eProcId == AI_C_eProcZddOn) {
        fn_vAffectZddInList(p_stList, hSO, 0, wZone);
        return p_stNode;
    }
    if (eProcId == AI_C_eProcZddOff) {
        fn_vAffectZddInList(p_stList, hSO, 1, wZone);
        return p_stNode;
    }
    if (eProcId == AI_C_eProcZdeOnAllTypes || eProcId == AI_C_eProcZdeOffAllTypes) {
        GMT_fn_vResetEntireMask(&uwMask);
    } else {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        uwMask = (ubiU16)stParam.uParam.lValue;
    }
    if (eProcId == AI_C_eProcZdeOnAllTypes || eProcId == AI_C_eProcZdeOn)
        fn_vAffectZdeInList(p_stList, hSO, 0, wZone, uwMask);
    else if (eProcId == AI_C_eProcZdeOffAllTypes || eProcId == AI_C_eProcZdeOff)
        fn_vAffectZdeInList(p_stList, hSO, 1, wZone, uwMask);
    return p_stNode;
}

/* 0x68010 — points de vie maximaux d'un acteur (premier argument) : valeur (6), initiale (7), maximale (8),
 * ajout (9), retrait (10)
 * EN: maximum hit points of an actor (first argument): value (6), initial (7), maximum (8), add (9), remove
 * (10) */
tdstNodeInterpret *fn_p_stHitPointsMaxProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    tdstGetSetParam stValue = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstEngineObject *p_stObject;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stObject = (tdstEngineObject *)stParam.uParam.hSuperObject;
    switch (eProcId) {
    case AI_C_eProcHitPointsMaxSet:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stValue);
        fn_vSetHitPointsMax(p_stObject, (ubiU8)AI_fn_lGetIntegerParam(&stValue));
        break;
    case AI_C_eProcHitPointsMaxInit:
        fn_vSetHitPointsMaxToInitValue(p_stObject);
        break;
    case AI_C_eProcHitPointsMaxMax:
        fn_vSetHitPointsMaxToMaxValue(p_stObject);
        break;
    case AI_C_eProcHitPointsMaxAdd:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stValue);
        fn_vAddHitPointsMax(p_stObject, (ubiU8)AI_fn_lGetIntegerParam(&stValue));
        break;
    case AI_C_eProcHitPointsMaxSub:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stValue);
        fn_ucSubHitPointsMax(p_stObject, (ubiU8)AI_fn_lGetIntegerParam(&stValue));
        break;
    }
    return p_stNode;
}

/* 0x68200 — points de vie d'un acteur (premier argument) : valeur (0), valeur initiale (1, entier sans
 * conversion), initiale (2), maximale (3), ajout (4), retrait (5)
 * EN: hit points of an actor (first argument): value (0), initial value (1, integer without conversion),
 * initial (2), maximum (3), add (4), remove (5) */
tdstNodeInterpret *fn_p_stHitPointsProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    tdstGetSetParam stValue = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstEngineObject *p_stObject;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stObject = (tdstEngineObject *)stParam.uParam.hSuperObject;
    switch (eProcId) {
    case AI_C_eProcHitPointsSet:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stValue);
        fn_vSetHitPoints(p_stObject, (ubiU8)AI_fn_lGetIntegerParam(&stValue));
        break;
    case AI_C_eProcHitPointsSetInit:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vSetHitPointsInit(p_stObject, (ubiU8)stParam.uParam.lValue);
        break;
    case AI_C_eProcHitPointsInit:
        fn_vSetHitPointsToInitValue(p_stObject);
        break;
    case AI_C_eProcHitPointsMax:
        fn_vSetHitPointsToMaxValue(p_stObject);
        break;
    case AI_C_eProcHitPointsAdd:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stValue);
        fn_vAddHitPoints(p_stObject, (ubiU8)AI_fn_lGetIntegerParam(&stValue));
        break;
    case AI_C_eProcHitPointsSub:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stValue);
        fn_ucSubHitPoints(p_stObject, (ubiU8)AI_fn_lGetIntegerParam(&stValue));
        break;
    }
    return p_stNode;
}

/* 0x684b0 — si la caméra principale vise le personnage (173) : ses huit positions mémorisées sont remises
 * sur lui (coefficient 0.03, vitesse nulle)
 * EN: if the main camera targets the character (173): its eight stored positions are reset onto it
 * (coefficient 0.03, zero speed) */
tdstNodeInterpret *fn_p_stDynamProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    HIE_tdstSuperObject *hCamera;
    tdstCineinfo *p_stCineinfo;
    MAT_tdstTransformation *p_stMatrix;
    ubiS32 i;

    if (eProcId != AI_C_eProcCameraResetOnPerso)
        return p_stNode;
    hCamera = GAM_g_stEngineStructure.hDebugCamera;
    if (hCamera == NULL)
        return p_stNode;
    p_stCineinfo = M_hEngineObject(hCamera)->h_Cineinfo;
    if (CAM_fn_hCineInfoGetSuperObjectTargeted(p_stCineinfo->hCurrent) != hPerso)
        return p_stNode;
    p_stMatrix = AI_M_hGlobalMatrix(hPerso);
    for (i = 0; i < AI_C_lNbCameraPositions; i++) {
        p_stCineinfo->AveragePosition.a_CheckedTime[i] = AI_C_xCameraDefaultCoef;
        p_stCineinfo->AveragePosition.a_CheckedSpeed[i].xX = 0.0f;
        p_stCineinfo->AveragePosition.a_CheckedSpeed[i].xY = 0.0f;
        p_stCineinfo->AveragePosition.a_CheckedSpeed[i].xZ = 0.0f;
        R3_CopyWord(&p_stCineinfo->AveragePosition.a_CheckedPos[i].xX, &p_stMatrix->stTransformMatrix.stCol_3.xX);
        R3_CopyWord(&p_stCineinfo->AveragePosition.a_CheckedPos[i].xY, &p_stMatrix->stTransformMatrix.stCol_3.xY);
        R3_CopyWord(&p_stCineinfo->AveragePosition.a_CheckedPos[i].xZ, &p_stMatrix->stTransformMatrix.stCol_3.xZ);
    }
    return p_stNode;
}

/* 0x68680 — résurrection du joueur mort (107 ; arguments : joueur, point de résurrection)
 * EN: resurrection of the dead player (107; arguments: player, resurrection point) */
tdstNodeInterpret *fn_p_stMiscMoreProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    tdstGetSetParam stParam2 = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPlayer, *hResurrection;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam2);
    if (eProcId != AI_C_eProcResurrection)
        return p_stNode;
    hResurrection = stParam2.uParam.hSuperObject != NULL ? AI_fn_hGetParamSuperObject(&stParam2) : NULL;
    hPlayer = stParam.uParam.hSuperObject != NULL ? AI_fn_hGetParamSuperObject(&stParam) : NULL;
    fn_vSnifThePlayerIsDeadWithResurrectionAt(hPlayer, hResurrection);
    return p_stNode;
}
