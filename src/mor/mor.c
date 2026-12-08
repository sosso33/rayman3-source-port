/*
 * mor.c — module MOR : tâches de morphing (recherche, arrêt) et remplacement de l'objet morphé dans la
 * hiérarchie. Globales : src/mor/globals.tsv.
 */
#include "mor.h"
#include "../platform/r3_port.h"

/* Données 3D et table d'objets courante de l'acteur porté par le super-objet */
#define MOR_M_3dData(hSO) (M_hEngineObject(hSO)->h_3dData)
#define MOR_M_hObjectOfTable(hSO, xIndex) \
    (MOR_M_3dData(hSO)->h_CurrentObjectsTable->d_stObjectsTable[xIndex].h_Target)

/* 0x15f1a0 : libère les objets géométriques de chaque niveau de détail, les tables, puis l'objet physique */
void MOR_fn_vDeletePhysicalObject(MOR_tdstPhysicalObject_ *hPO)
{
    ubiS16 xLod;

    for (xLod = 0; xLod < hPO->hVisualSet->xNbLodDefinitions; xLod++)
        MOR_fn_vDeleteGeometricObject(&hPO->hVisualSet->d_p_stLodDefinitions[xLod]);
    HMU_fn_vFree((void **)&hPO->hVisualSet->d_xThresholdTable, 1);
    HMU_fn_vFree((void **)&hPO->hVisualSet->d_p_stLodDefinitions, 1);
    HMU_fn_vFree((void **)&hPO->hVisualSet, 1);
    HMU_fn_vFree((void **)&hPO, 1);
}

/* 0x1f44f0 : cherche dans le sous-arbre le super-objet qui porte hOld et lui donne hNew (super-objet vide si
 * hNew est nul). L'original déroule six niveaux de récursion ; le résultat est le même. */
ACP_tdxBool MOR_fn_bRemoveMorphedObjectFromHierarchy(HIE_tdstSuperObject *hSO, MOR_tdstPhysicalObject_ *hOld,
                                                    MOR_tdstPhysicalObject_ *hNew)
{
    HIE_tdstSuperObject *hChild;

    if (HIE_fn_hGetSuperObjectObject(hSO) == hOld) {
        hSO->ulTypeOfLinkedObject = (hNew == NULL) ? MOR_C_ulTypeEmpty : MOR_C_ulTypePO;
        hSO->hLinkedObject = hNew;
        return 1;
    }
    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
        if (MOR_fn_bRemoveMorphedObjectFromHierarchy(hChild, hOld, hNew))
            return 1;
    return 0;
}

/* 0x1f4320 : arrête toutes les tâches de type 2 de l'acteur et remet l'objet de départ en place */
void MOR_fn_vRemoveMorph2(HIE_tdstSuperObject *hCharacter)
{
    MOR_stMorphStruct *p_stTask = MOR_g_a_stMorphTasks;
    ubiS16 xTask;

    for (xTask = 0; xTask < MOR_C_lMaxMorphTasks; xTask++, p_stTask++) {
        if (!p_stTask->bUsed || p_stTask->hCharacter != hCharacter || p_stTask->ucMorphType != MOR_C_ucMorphType2)
            continue;
        p_stTask->bUsed = 0;
        fn_vRemoveChannelFromMorphList(MOR_M_3dData(p_stTask->hCharacter)->hMorphChannelList,
                                       (ubiU16)p_stTask->xChannel);
        MOR_fn_bRemoveMorphedObjectFromHierarchy(p_stTask->hCharacter, p_stTask->hMorphedObject,
                                                 MOR_M_hObjectOfTable(p_stTask->hCharacter,
                                                                      p_stTask->xStartObjectIndex));
    }
}

/* 0x1f4430 : une étape de la tâche */
void MOR_fn_vDoMorph(ubiS16 xTask)
{
    MOR_stMorphStruct *p_stTask = &MOR_g_a_stMorphTasks[xTask];

    if (p_stTask->ucMorphType == MOR_C_ucMorphType2)
        MOR_fn_vMorphTo2(p_stTask);
    else
        MOR_fn_vMorphTo(p_stTask);
}

/* 0x1f44a0 */
MOR_tdstPhysicalObject_ *MOR_fn_hGetMorphedObject(ubiS16 xTask)
{
    return MOR_g_a_stMorphTasks[xTask].hMorphedObject;
}

/* 0x1f4980 : index de la tâche en cours sur ce canal de l'acteur, -1 s'il n'y en a pas */
ubiS32 MOR_fn_xGetMorphTaskIndex(HIE_tdstSuperObject *hCharacter, ubiS16 xChannel)
{
    MOR_stMorphStruct *p_stTask = MOR_g_a_stMorphTasks;
    ubiS16 xTask;

    for (xTask = 0; xTask < MOR_C_lMaxMorphTasks; xTask++, p_stTask++)
        if (p_stTask->bUsed && p_stTask->hCharacter == hCharacter && p_stTask->xChannel == xChannel)
            return xTask;
    return -1;
}

/* 0x1f4a30 : une tâche au moins est-elle en cours sur l'acteur ? */
ACP_tdxBool MOR_fn_bIsCharacterMorphed(HIE_tdstSuperObject *hCharacter)
{
    MOR_stMorphStruct *p_stTask = MOR_g_a_stMorphTasks;
    ubiS16 xTask;

    for (xTask = 0; xTask < MOR_C_lMaxMorphTasks; xTask++, p_stTask++)
        if (p_stTask->bUsed && p_stTask->hCharacter == hCharacter)
            return 1;
    return 0;
}

/* 0x1f4ad0 : le canal est-il morphé ? Vrai pour une tâche de type « 3 », ou si une étape au moins n'est pas
 * finie (valeur courante encore du même côté de l'arrivée que le départ). */
ACP_tdxBool MOR_fn_bIsChannelMorphed(HIE_tdstSuperObject *hCharacter, ubiS16 xChannel)
{
    MOR_stMorphStruct *p_stTask = MOR_g_a_stMorphTasks;
    ubiS16 xTask;
    ubiU8 ucStep;
    ACP_tdxBool bAllFinished;

    for (xTask = 0; xTask < MOR_C_lMaxMorphTasks; xTask++, p_stTask++) {
        if (!p_stTask->bUsed || p_stTask->hCharacter != hCharacter || p_stTask->xChannel != xChannel)
            continue;
        bAllFinished = 1;
        for (ucStep = 0; ucStep < p_stTask->ucNbMorphVectors && bAllFinished; ucStep++) {
            MTH_tdxReal xEnd = p_stTask->a_xEnd[ucStep];

            if ((xEnd - p_stTask->a_xCurrent[ucStep]) * (xEnd - p_stTask->a_xStart[ucStep]) > 0.0f)
                bAllFinished = 0;
        }
        return p_stTask->ucMorphType == MOR_C_ucMorphTypeKeepMorphing || !bAllFinished;
    }
    return 0;
}

/* 0x1f62d0 : arrête la tâche du canal (remet l'objet d'arrivée dans la hiérarchie) ; -1 si le canal n'est pas
 * dans la liste de morphing de l'acteur, si la tâche de ce rang est libre, ou si aucune tâche ne correspond */
ubiS32 MOR_fn_xStopMorph(HIE_tdstSuperObject *hCharacter, ubiS16 xChannel)
{
    MOR_stMorphStruct *p_stTask = MOR_g_a_stMorphTasks;
    MOR_stMorphStruct *p_stFound = NULL;
    ubiS16 xIndex;
    ubiS16 xTask;

    xIndex = (ubiS16)fn_hMorphListIndex(MOR_M_3dData(hCharacter)->hMorphChannelList, (ubiU16)xChannel);
    if (xIndex == -1 || !MOR_g_a_stMorphTasks[xIndex].bUsed)
        return -1;
    for (xTask = 0; xTask < MOR_C_lMaxMorphTasks; xTask++, p_stTask++) {
        p_stFound = p_stTask;
        if (p_stTask->bUsed && p_stTask->hCharacter == hCharacter && p_stTask->xChannel == xChannel)
            break;
        p_stFound = NULL;
    }
    if (p_stFound == NULL)
        return -1;
    MOR_fn_bRemoveMorphedObjectFromHierarchy(p_stFound->hCharacter, p_stFound->hMorphedObject,
                                             MOR_M_hObjectOfTable(p_stFound->hCharacter,
                                                                  p_stFound->a_xEndObjectIndex[0]));
    p_stFound->bUsed = 0;
    fn_vPushAllocModeAccordingToObject(hCharacter);
    fn_vRemoveChannelFromMorphList(MOR_M_3dData(hCharacter)->hMorphChannelList, (ubiU16)xChannel);
    GAM_fn_vPopAllocMode();
    return 0;
}

/* Rayon le plus grand des deux volumes (un volume nul est ignoré ; aucun si les deux sont nuls) */
static void MOR_fn_vKeepLargestVolume(MOR_tdstBoundingVolume_ **p_hDst, MOR_tdstBoundingVolume_ *hA,
                                      MOR_tdstBoundingVolume_ *hB)
{
    if (hA != NULL && hB != NULL) {
        if (hA->xRadius < hB->xRadius)
            *p_hDst = hB;
        else
            *p_hDst = hA;
    } else if (hB != NULL) {
        *p_hDst = hB;
    } else if (hA != NULL) {
        *p_hDst = hA;
    }
}

/* 0x1f6450 : prépare une tâche de morphing de l'objet xStartObject (index à partir de 1) vers les objets
 * d_xEndObjects (index à partir de 1, ramenés à 0 sur place), sur le canal xChannel. Tous les objets doivent
 * avoir les mêmes niveaux de détail et le même nombre de points par niveau. Crée l'objet morphé (copie de
 * l'objet de départ) et le met dans le canal. Renvoie l'index de la tâche, -1 en cas d'échec (canal déjà
 * morphé, plus de tâche libre, objets incompatibles). */
ubiS32 MOR_fn_xPrepareMorph(HIE_tdstSuperObject *hCharacter, ubiS16 xStartObject, ubiS16 *d_xEndObjects,
                            ubiU8 ucNbSteps, ubiS32 lUnknown, MTH_tdxReal *d_xStart, MTH_tdxReal *d_xEnd,
                            ubiU8 ucMorphType, ubiS16 xChannel)
{
    ubiS32 lTask = -1;
    ubiS32 lStartIndex;
    ubiS16 xIndex;
    ubiS32 i;
    ubiU8 ucStep;
    ubiS32 lLod;
    MOR_stMorphStruct *p_stTask;
    MOR_tdstPhysicalObject_ *hStart;
    MOR_tdstPhysicalObject_ *hEnd;
    MOR_tdstPhysicalObject_ *hMorphed;
    MOR_tdstVisualSet_ *hVisualSet;

    for (ucStep = 0; ucStep < ucNbSteps; ucStep++)
        d_xEndObjects[ucStep]--;

    xIndex = (ubiS16)fn_hMorphListIndex(MOR_M_3dData(hCharacter)->hMorphChannelList, (ubiU16)xChannel);
    if (xIndex != -1 && MOR_g_a_stMorphTasks[xIndex].bUsed == 1)
        return -1;
    for (i = 0; (ubiS16)i < MOR_C_lMaxMorphTasks; i++) {
        if (!MOR_g_a_stMorphTasks[i].bUsed) {
            lTask = i;
            break;
        }
    }
    if ((ubiS16)lTask == -1)
        return -1;

    /* compatibilité des objets d'arrivée avec l'objet de départ */
    lStartIndex = xStartObject - 1;
    hStart = MOR_M_hObjectOfTable(hCharacter, (ubiS16)lStartIndex);
    for (ucStep = 0; ucStep < ucNbSteps; ucStep++) {
        ubiS32 lNbLod;

        hEnd = MOR_M_hObjectOfTable(hCharacter, d_xEndObjects[ucStep]);
        lNbLod = GLI_lGetVisualSetNumbertOfLOD(hEnd->hVisualSet);
        if (GLI_lGetVisualSetNumbertOfLOD(hStart->hVisualSet) != lNbLod)
            return -1;
        for (lLod = 0; (ubiS16)lLod < GLI_lGetVisualSetNumbertOfLOD(hStart->hVisualSet); lLod++) {
            ubiS16 xNbPoints = ((MOR_tdstGeometricObject_ *)GLI_hGetVisualSetGeometricForADistance(
                                    hEnd->hVisualSet, (MTH_tdxReal)(ubiS16)lLod))->xNbPoints;

            if (((MOR_tdstGeometricObject_ *)GLI_hGetVisualSetGeometricForADistance(
                     hStart->hVisualSet, (MTH_tdxReal)(ubiS16)lLod))->xNbPoints != xNbPoints)
                return -1;
        }
    }

    p_stTask = &MOR_g_a_stMorphTasks[(ubiS16)lTask];
    p_stTask->bUsed = 1;
    p_stTask->xChannel = xChannel;
    p_stTask->hCharacter = hCharacter;
    p_stTask->xStartObjectIndex = (ubiS16)lStartIndex;
    p_stTask->lUnknown20 = lUnknown;
    p_stTask->ucNbMorphVectors = ucNbSteps;
    for (ucStep = 0; ucStep < p_stTask->ucNbMorphVectors; ucStep++) {
        p_stTask->a_xEndObjectIndex[ucStep] = d_xEndObjects[ucStep];
        p_stTask->a_xStart[ucStep] = d_xStart[ucStep];
        p_stTask->a_xEnd[ucStep] = d_xEnd[ucStep];
        p_stTask->a_xCurrent[ucStep] = d_xStart[ucStep];
    }
    p_stTask->ucMorphType = ucMorphType;
    p_stTask->hStartObject = hStart;

    /* objet morphé : mêmes niveaux de détail que l'objet de départ */
    fn_vPushAllocModeAccordingToObject(hCharacter);
    hMorphed = HMU_fn_p_vMalloc(sizeof(MOR_tdstPhysicalObject_), 1);
    p_stTask->hMorphedObject = hMorphed;
    hVisualSet = GLI_p_stCreateTMPVisualSet(GLI_lGetVisualSetNumbertOfLOD(hStart->hVisualSet));
    hMorphed->hVisualSet = hVisualSet;
    R3_CopyWord(&hVisualSet->xLastDistance, &hStart->hVisualSet->xLastDistance);
    hMorphed->hVisualSet->xNbLodDefinitions = (ubiS16)GLI_lGetVisualSetNumbertOfLOD(hStart->hVisualSet);
    GAM_fn_vPopAllocMode();
    hMorphed->hCollideSet = hStart->hCollideSet;
    /* volumes englobants : le plus grand de l'objet de départ et du premier objet d'arrivée */
    hEnd = MOR_M_hObjectOfTable(hCharacter, d_xEndObjects[0]);
    MOR_fn_vKeepLargestVolume(&hMorphed->hCollideBoundingVolume, hEnd->hCollideBoundingVolume,
                              hStart->hCollideBoundingVolume);
    if (hEnd->hVisualBoundingVolume->xRadius < hStart->hVisualBoundingVolume->xRadius)
        hMorphed->hVisualBoundingVolume = hStart->hVisualBoundingVolume;
    else
        hMorphed->hVisualBoundingVolume = hEnd->hVisualBoundingVolume;

    fn_vPushAllocModeAccordingToObject(hCharacter);
    for (lLod = 0; (ubiS16)lLod < GLI_lGetVisualSetNumbertOfLOD(hMorphed->hVisualSet); lLod++) {
        R3_CopyWord(&hMorphed->hVisualSet->d_xThresholdTable[lLod],
                    &p_stTask->hStartObject->hVisualSet->d_xThresholdTable[lLod]);
        hMorphed->hVisualSet->d_p_stLodDefinitions[lLod] =
            MOR_fn_xCopyGeometricObjectForMorph(p_stTask->hStartObject->hVisualSet->d_p_stLodDefinitions[lLod]);
    }
    fn_vPutMorphElementInChannel(MOR_M_3dData(hCharacter)->hMorphChannelList, (ubiU16)xChannel, (ubiS16)lTask);
    GAM_fn_vPopAllocMode();
    return lTask;
}

/* Fonctions de PLA qui appellent MOR_fn_xStopMorph : placées dans ce fichier parce que le banc
 * (tools/difftest2.py) ne relie pas un appel à une fonction recompilée d'un autre fichier. */

/* 0x1946d0 : arrête le morphing de chaque canal de l'image courante */
void PLA_fn_vStopCurrentMorphAnim(HIE_tdstSuperObject *hSO)
{
    tdst3dData *h3dData = MOR_M_3dData(hSO);
    tdstAnim3d *p_stAnim = h3dData->h_CurrentState->p_stAnim;
    ubiS32 iElt;

    if (p_stAnim == NULL || p_stAnim->p_stMorphData == NULL || h3dData->p_stArrayOfElts3d == NULL)
        return;
    for (iElt = 0; iElt < p_stAnim->ucNumberOfChannels; iElt++)
        MOR_fn_xStopMorph(hSO, h3dData->p_stArrayOfElts3d[iElt].ucMorphChannel);
}

/* Taille d'un canal du tableau hArrayOfChannels (tdstAChannel) */
#define PLA_C_lSizeOfChannel 140

/* 0x191140 : défait les canaux de l'acteur (morphing arrêté, super-objets rendus au tas), ses événements,
 * son tableau d'éléments 3D et ses sous-animations */
void PLA_fn_vDesInitAllChildOfCharacter(HIE_tdstSuperObject *hSO, tdstEngineObject *p_stEngineObject)
{
    tdst3dData *h3dData;
    tdstAnim3d *p_stAnim = NULL;
    tdstAChannel *hChannel;
    tdstAChannel *hArrayOfChannels;

    if (p_stEngineObject == NULL)
        return;
    h3dData = p_stEngineObject->h_3dData;
    if (h3dData->h_CurrentState != NULL)
        p_stAnim = h3dData->h_CurrentState->p_stAnim;
    hArrayOfChannels = h3dData->hArrayOfChannels;
    hChannel = h3dData->hFirstActiveChannel;
    if (hArrayOfChannels != NULL) {
        for (; hChannel != NULL; hChannel = hChannel->hNextActiveChannel) {
            if (hSO != NULL && p_stAnim != NULL && p_stAnim->p_stMorphData != NULL)
                MOR_fn_xStopMorph(hSO, (ubiS16)((ubiS32)((ubiU8 *)hChannel - (ubiU8 *)hArrayOfChannels) /
                                                PLA_C_lSizeOfChannel));
            if (hChannel->hZoomSuperObject != NULL)
                PLA_fn_vFreeChannelSupObj(&hChannel->hZoomSuperObject);
            if (hChannel->hSuperObject != NULL)
                PLA_fn_vFreeChannelSupObj(&hChannel->hSuperObject);
        }
    }
    h3dData->bSkipCurrentFrame = 0;
    if (hSO != NULL)
        fn_vDesInitAllEvents(hSO, NULL, 1);
    fn_vFreeCSOList(&hArrayOfChannels);
    h3dData->hArrayOfChannels = NULL;
    h3dData->hFirstActiveChannel = NULL;
    fn_vFreeArrayOfElts3d(h3dData);
    h3dData->p_stFrameAnim = NULL;
    if (h3dData->p_stAngularSpeedMatrix != NULL) {
        HMU_fn_vFree(&h3dData->p_stAngularSpeedMatrix, 1);
        h3dData->p_stAngularSpeedMatrix = NULL;
    }
    h3dData->p_stCurrentHieCouples = NULL;
    h3dData->wCurrentHieNbCouples = 0;
    h3dData->ucFlagModifState = 1;
    h3dData->bSkipCurrentFrame = 0;
    if (hSO != NULL)
        fn_vRemoveAllSubAnimations(hSO);
}

/* ---- vague 4 ---- */

/* 0x1f4870 : arrête toutes les tâches de morphing : objet interpolé retiré de la hiérarchie (l'objet de
 * départ y revient) et détruit, canal retiré de la liste de morphing de l'acteur, tâche remise à zéro */
void MOR_fn_vRemoveAllMorphedObjects(void)
{
    MOR_stMorphStruct *p_stTask = MOR_g_a_stMorphTasks;
    ubiS16 i;

    for (i = 0; i < MOR_C_lMaxMorphTasks; i++, p_stTask++) {
        if (!p_stTask->bUsed)
            continue;
        MOR_fn_bRemoveMorphedObjectFromHierarchy(p_stTask->hCharacter, p_stTask->hMorphedObject,
                                                 p_stTask->hStartObject);
        fn_vPushAllocModeAccordingToObject(p_stTask->hCharacter);
        if (M_hEngineObject(p_stTask->hCharacter)->h_StandardGame != NULL)
            fn_vRemoveChannelFromMorphList(MOR_M_3dData(p_stTask->hCharacter)->hMorphChannelList,
                                           (ubiU16)p_stTask->xChannel);
        GAM_fn_vPopAllocMode();
        MOR_fn_vDeletePhysicalObject(p_stTask->hMorphedObject);
        if (p_stTask->bUsed) {
            memset(p_stTask, 0, sizeof(MOR_stMorphStruct));
            p_stTask->bUsed = 0;
        }
    }
}

#include "../geo/geo.h"

#define MOR_C_ucMemoryChannel 1
#define MOR_C_xLastElementTypeToFree 13 /* types d'élément 1 à 9, 12 et 13 : données allouées à libérer */

/* L'élément de ce type a-t-il des données allouées (types 0, 10 et 11 : non) ? */
static ACP_tdxBool MOR_fn_bElementHasData(ubiS16 xType)
{
    return (ubiU32)xType <= MOR_C_xLastElementTypeToFree && xType != 0 && xType != 10 && xType != 11;
}

/* 0x15f290 : détruit un objet géométrique créé pour le morphing (tampons de sommets, éléments, points,
 * normales, types, arêtes) ; *p_hGeometricObject := NULL */
void MOR_fn_vDeleteGeometricObject(void **p_hGeometricObject)
{
    GEO_tdstGeometricObject *hGeo = (GEO_tdstGeometricObject *)*p_hGeometricObject;
    ubiS32 i;

    hGeo->ulUnknown3c = 0;
    hGeo->xUnknown40 = 0;
    GLI_DRV_vFreeVertexBuffersForElementsInObject(hGeo, 0);
    for (i = 0; i < hGeo->xNbElements; i++) {
        if (MOR_fn_bElementHasData(hGeo->d_xListOfElementsTypes[i]))
            HMU_fn_vFree(&hGeo->d_stListOfElements[i], MOR_C_ucMemoryChannel);
    }
    HMU_fn_vFree((void **)&hGeo->d_stListOfPoints, MOR_C_ucMemoryChannel);
    HMU_fn_vFree((void **)&hGeo->d_stListOfPointsNormals, MOR_C_ucMemoryChannel);
    HMU_fn_vFree((void **)&hGeo->d_xListOfElementsTypes, MOR_C_ucMemoryChannel);
    HMU_fn_vFree((void **)&hGeo->d_stListOfElements, MOR_C_ucMemoryChannel);
    if (hGeo->xNbEdges != 0)
        HMU_fn_vFree((void **)&hGeo->d_stListOfEdges, MOR_C_ucMemoryChannel);
    HMU_fn_vFree((void **)&hGeo, MOR_C_ucMemoryChannel);
    *p_hGeometricObject = NULL;
}
