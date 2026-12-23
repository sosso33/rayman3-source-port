/*
 * mor.c — module MOR : tâches de morphing (recherche, arrêt) et remplacement de l'objet morphé dans la
 * hiérarchie. Globales : src/mor/globals.tsv.
 * EN: mor.c — MOR module: morphing tasks (search, stop) and replacement of the morphed object in the
 * hierarchy. Globals: src/mor/globals.tsv.
 */
#include "mor.h"
#include "../platform/r3_port.h"

/* Données 3D et table d'objets courante de l'acteur porté par le super-objet
 * EN: 3D data and current object table of the actor carried by the superobject */
#define MOR_M_3dData(hSO) (M_hEngineObject(hSO)->h_3dData)
#define MOR_M_hObjectOfTable(hSO, xIndex) \
    (MOR_M_3dData(hSO)->h_CurrentObjectsTable->d_stObjectsTable[xIndex].h_Target)

/* 0x15f1a0 : libère les objets géométriques de chaque niveau de détail, les tables, puis l'objet physique
 * EN: frees the geometric objects of each level of detail, the tables, then the physical object */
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
 * hNew est nul). L'original déroule six niveaux de récursion ; le résultat est le même.
 * EN: searches the subtree for the superobject that carries hOld and gives it hNew (empty superobject if
 * hNew is null). The original unrolls six levels of recursion; the result is the same. */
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

/* 0x1f4320 : arrête toutes les tâches de type 2 de l'acteur et remet l'objet de départ en place
 * EN: stops all type 2 tasks of the actor and puts the start object back in place */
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

/* 0x1f4430 : une étape de la tâche | EN: one step of the task */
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

/* 0x1f4980 : index de la tâche en cours sur ce canal de l'acteur, -1 s'il n'y en a pas
 * EN: index of the task running on this channel of the actor, -1 if there is none */
ubiS32 MOR_fn_xGetMorphTaskIndex(HIE_tdstSuperObject *hCharacter, ubiS16 xChannel)
{
    MOR_stMorphStruct *p_stTask = MOR_g_a_stMorphTasks;
    ubiS16 xTask;

    for (xTask = 0; xTask < MOR_C_lMaxMorphTasks; xTask++, p_stTask++)
        if (p_stTask->bUsed && p_stTask->hCharacter == hCharacter && p_stTask->xChannel == xChannel)
            return xTask;
    return -1;
}

/* 0x1f4a30 : une tâche au moins est-elle en cours sur l'acteur ? | EN: is at least one task running on the actor? */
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
 * finie (valeur courante encore du même côté de l'arrivée que le départ).
 * EN: is the channel morphed? True for a type "3" task, or if at least one step is not finished (current
 * value still on the same side of the end value as the start). */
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
 * dans la liste de morphing de l'acteur, si la tâche de ce rang est libre, ou si aucune tâche ne correspond
 * EN: stops the channel's task (puts the end object back in the hierarchy); -1 if the channel is not in the
 * actor's morph list, if the task of this rank is free, or if no task matches */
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

/* Rayon le plus grand des deux volumes (un volume nul est ignoré ; aucun si les deux sont nuls)
 * EN: Larger radius of the two volumes (a null volume is ignored; none if both are null) */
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
 * morphé, plus de tâche libre, objets incompatibles).
 *
 * EN: prepares a task morphing object xStartObject (1-based index) toward objects d_xEndObjects (1-based
 * indices, brought to 0-based in place), on channel xChannel. All objects must have the same levels of
 * detail and the same number of points per level. Creates the morphed object (copy of the start object)
 * and puts it in the channel. Returns the task index, -1 on failure (channel already morphed, no free
 * task, incompatible objects). */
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

    /* compatibilité des objets d'arrivée avec l'objet de départ
     * EN: compatibility of the end objects with the start object */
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

    /* objet morphé : mêmes niveaux de détail que l'objet de départ
     * EN: morphed object: same levels of detail as the start object */
    fn_vPushAllocModeAccordingToObject(hCharacter);
    hMorphed = HMU_fn_p_vMalloc(sizeof(MOR_tdstPhysicalObject_), 1);
    p_stTask->hMorphedObject = hMorphed;
    hVisualSet = GLI_p_stCreateTMPVisualSet(GLI_lGetVisualSetNumbertOfLOD(hStart->hVisualSet));
    hMorphed->hVisualSet = hVisualSet;
    R3_CopyWord(&hVisualSet->xLastDistance, &hStart->hVisualSet->xLastDistance);
    hMorphed->hVisualSet->xNbLodDefinitions = (ubiS16)GLI_lGetVisualSetNumbertOfLOD(hStart->hVisualSet);
    GAM_fn_vPopAllocMode();
    hMorphed->hCollideSet = hStart->hCollideSet;
    /* volumes englobants : le plus grand de l'objet de départ et du premier objet d'arrivée
     * EN: bounding volumes: the larger of the start object and the first end object */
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
 * (tools/difftest2.py) ne relie pas un appel à une fonction recompilée d'un autre fichier.
 * EN: PLA functions that call MOR_fn_xStopMorph: placed in this file because the test bench
 * (tools/difftest2.py) does not link a call to a rewritten function of another file. */

/* 0x1946d0 : arrête le morphing de chaque canal de l'image courante
 * EN: stops the morphing of each channel of the current frame */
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

/* Taille d'un canal du tableau hArrayOfChannels (tdstAChannel)
 * EN: Size of a channel of the hArrayOfChannels array (tdstAChannel) */
#define PLA_C_lSizeOfChannel 140

/* 0x191140 : défait les canaux de l'acteur (morphing arrêté, super-objets rendus au tas), ses événements,
 * son tableau d'éléments 3D et ses sous-animations
 * EN: tears down the actor's channels (morphing stopped, superobjects returned to the heap), its events,
 * its 3D element array and its sub-animations */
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

/* ---- vague 4 ---- | EN: ---- wave 4 ---- */

/* 0x1f4870 : arrête toutes les tâches de morphing : objet interpolé retiré de la hiérarchie (l'objet de
 * départ y revient) et détruit, canal retiré de la liste de morphing de l'acteur, tâche remise à zéro
 * EN: stops all morph tasks: interpolated object removed from the hierarchy (the start object comes back
 * there) and destroyed, channel removed from the actor's morph list, task reset */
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
#define MOR_C_xLastElementTypeToFree 13 /* types d'élément 1 à 9, 12 et 13 : données allouées à libérer
                                         * EN: element types 1 to 9, 12 and 13: allocated data to free */

/* L'élément de ce type a-t-il des données allouées (types 0, 10 et 11 : non) ?
 * EN: Does an element of this type have allocated data (types 0, 10 and 11: no)? */
static ACP_tdxBool MOR_fn_bElementHasData(ubiS16 xType)
{
    return (ubiU32)xType <= MOR_C_xLastElementTypeToFree && xType != 0 && xType != 10 && xType != 11;
}

/* 0x15f290 : détruit un objet géométrique créé pour le morphing (tampons de sommets, éléments, points,
 * normales, types, arêtes) ; *p_hGeometricObject := NULL
 * EN: destroys a geometric object created for morphing (vertex buffers, elements, points, normals, types,
 * edges); *p_hGeometricObject := NULL */
void MOR_fn_vDeleteGeometricObject(void **p_hGeometricObject)
{
    GEO_tdstGeometricObject *hGeo = (GEO_tdstGeometricObject *)*p_hGeometricObject;
    ubiS32 i;

    hGeo->p_vOutlineEdges = NULL;
    hGeo->xNbOutlineEdges = 0;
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

/* ---- vague 6 ---- | EN: ---- wave 6 ---- */

#define MOR_C_ucMemoryChannelElements 1

/* Copie mémoire en ligne de CodeWarrior (tailles 1, 2, 4 et 8 copiées directement, sinon BlockMoveData)
 * EN: CodeWarrior's inline memory copy (sizes 1, 2, 4 and 8 copied directly, otherwise BlockMoveData) */
static void MOR_fn_vCopyBlock(void *p_vDst, void *p_vSrc, ubiS32 lSize)
{
    switch (lSize) {
    case 1:
        *(ubiU8 *)p_vDst = *(ubiU8 *)p_vSrc;
        break;
    case 2:
        *(ubiU16 *)p_vDst = *(ubiU16 *)p_vSrc;
        break;
    case 4:
        R3_CopyWord(p_vDst, p_vSrc);
        break;
    case 8:
        R3_CopyWord(p_vDst, p_vSrc);
        R3_CopyWord((ubiU32 *)p_vDst + 1, (ubiU32 *)p_vSrc + 1);
        break;
    default:
        R3_MemMove(p_vDst, p_vSrc, (unsigned long)lSize);
        break;
    }
}

/* Taille des éléments copiés par type (0 : non copié, liste inchangée ; -1 : élément mis à NULL)
 * EN: Size of the elements copied per type (0: not copied, list unchanged; -1: element set to NULL) */
static ubiS32 MOR_fn_lElementSize(ubiS16 xType)
{
#ifndef R3_NATIVE
    static const ubiS32 a_lSizes[14] = { 0, 80, 16, 16, 28, 16, 20, 8, 8, 12, -1, -1, 28, 12 };
#else
    /* natif : tailles natives des éléments (les tailles 32 bits laisseraient la fin de l'élément copié indéfinie :
     * ulMultiTextureMode, lValue4c des triangles indexés…) ; sprites : 16 octets natifs + le pointeur que
     * l'original range en +0x0c ; types 4 et 12 sans pointeur connu : taille 32 bits arrondie ; 13 : ensemble de
     * déformation (src/ai_engine/anim_geo.h, 24 octets natifs)
     * EN: native: native sizes of the elements (the 32-bit sizes would leave the end of the copied element
     * undefined: ulMultiTextureMode, lValue4c of indexed triangles…); sprites: 16 native bytes + the pointer
     * that the original stores at +0x0c; types 4 and 12 with no known pointer: 32-bit size rounded up; 13:
     * deformation set (src/ai_engine/anim_geo.h, 24 native bytes) */
    static const ubiS32 a_lSizes[14] = { 0, (ubiS32)sizeof(GEO_tdstElementIndexedTriangles),
                                         (ubiS32)sizeof(GEO_tdstElementFaceMaps), 24, 32,
                                         (ubiS32)sizeof(GEO_tdstElementPoints), (ubiS32)sizeof(GEO_tdstElementLines),
                                         (ubiS32)sizeof(GEO_tdstElementSpheres),
                                         (ubiS32)sizeof(GEO_tdstElementAlignedBoxes),
                                         (ubiS32)sizeof(GEO_tdstElementCones), -1, -1, 32, 24 };
#endif

    if ((ubiU16)xType > 13)
        return -1;
    return a_lSizes[xType];
}

/* 0x15f4e0 : copie temporaire d'un objet géométrique pour le morphing : points, normales, types, arêtes et une
 * copie de chaque élément (types connus ; les triangles indexés perdent leurs tampons DX8, dupliqués à la fin).
 * NULL si une allocation échoue.
 * EN: temporary copy of a geometric object for morphing: points, normals, types, edges and a copy of each
 * element (known types; indexed triangles lose their DX8 buffers, duplicated at the end). NULL if an
 * allocation fails. */
GEO_tdstGeometricObject *MOR_fn_xCopyGeometricObjectForMorph(GEO_tdstGeometricObject *hGeometricObject)
{
    GEO_tdstGeometricObject *hNew;
    ubiS16 xNbEdges = hGeometricObject->xNbEdges;
    ubiS16 xNbPoints = hGeometricObject->xNbPoints;
    ubiS16 xNbElements = hGeometricObject->xNbElements;
    ubiS16 xElem;
    ubiS32 lSize;

    if (xNbEdges == 0)
        GEO_vCreateTMPGeometricObject(&hNew, xNbPoints, xNbElements);
    else
        GEO_vCreateTMPGeometricObjectWithEdges(&hNew, xNbPoints, xNbElements, xNbEdges);
    if (hNew == NULL)
        return NULL;
    R3_CopyWord(&hNew->xBoundingSphereRadius, &hGeometricObject->xBoundingSphereRadius);
    R3_CopyWord(&hNew->stBoundingSphereCenter.xX, &hGeometricObject->stBoundingSphereCenter.xX);
    R3_CopyWord(&hNew->stBoundingSphereCenter.xY, &hGeometricObject->stBoundingSphereCenter.xY);
    R3_CopyWord(&hNew->stBoundingSphereCenter.xZ, &hGeometricObject->stBoundingSphereCenter.xZ);
    MOR_fn_vCopyBlock(hNew->d_stListOfPoints, hGeometricObject->d_stListOfPoints, xNbPoints * 12);
    MOR_fn_vCopyBlock(hNew->d_stListOfPointsNormals, hGeometricObject->d_stListOfPointsNormals, xNbPoints * 12);
    MOR_fn_vCopyBlock(hNew->d_xListOfElementsTypes, hGeometricObject->d_xListOfElementsTypes, xNbElements * 2);
    hNew->p_vOutlineEdges = hGeometricObject->p_vOutlineEdges;
    hNew->xNbOutlineEdges = hGeometricObject->xNbOutlineEdges;
    if (xNbEdges != 0)
        MOR_fn_vCopyBlock(hNew->d_stListOfEdges, hGeometricObject->d_stListOfEdges, xNbEdges * 28);

    for (xElem = 0; xElem < xNbElements; xElem++) {
        lSize = MOR_fn_lElementSize(hGeometricObject->d_xListOfElementsTypes[xElem]);
        if (lSize < 0) {
            hNew->d_stListOfElements[xElem] = NULL;
        } else if (lSize > 0) {
            hNew->d_stListOfElements[xElem] = HMU_fn_p_vMalloc((ubiU32)lSize, MOR_C_ucMemoryChannelElements);
            if (hNew->d_stListOfElements[xElem] == NULL)
                return NULL;
            hNew->d_xListOfElementsTypes[xElem] = hGeometricObject->d_xListOfElementsTypes[xElem];
            if (lSize == 8) {
                /* copie en ligne de 8 octets (lfd / stfd) | EN: inline 8-byte copy (lfd / stfd) */
                ubiU32 *p_ulSrc = (ubiU32 *)hGeometricObject->d_stListOfElements[xElem];
                ubiU32 *p_ulDst = (ubiU32 *)hNew->d_stListOfElements[xElem];

                R3_CopyWord(&p_ulDst[0], &p_ulSrc[0]);
                R3_CopyWord(&p_ulDst[1], &p_ulSrc[1]);
            } else {
                R3_MemMove(hNew->d_stListOfElements[xElem], hGeometricObject->d_stListOfElements[xElem],
                           (unsigned long)lSize);
            }
        }
        if (hGeometricObject->d_xListOfElementsTypes[xElem] == GEO_C_xElementIndexedTriangles) {
            /* tampons DX8 propres à la copie ; deux mots (+0x1c, +0x20) relus dans l'original
             * EN: DX8 buffers belonging to the copy; two words (+0x1c, +0x20) reread in the original */
            ((GEO_tdstElementIndexedTriangles *)hNew->d_stListOfElements[xElem])->p_stDX8Data = NULL;
            R3_CopyWord(&((GEO_tdstElementIndexedTriangles *)hNew->d_stListOfElements[xElem])->aPad1c[0],
                        &((GEO_tdstElementIndexedTriangles *)hGeometricObject->d_stListOfElements[xElem])->aPad1c[0]);
            R3_CopyWord(&((GEO_tdstElementIndexedTriangles *)hNew->d_stListOfElements[xElem])->aPad1c[4],
                        &((GEO_tdstElementIndexedTriangles *)hGeometricObject->d_stListOfElements[xElem])->aPad1c[4]);
        }
    }
    GLI_DX8_bDuplicateVertexBuffersForElementsInObject(hNew, hGeometricObject);
    return hNew;
}

#define MOR_C_xMaxMorphValue 1.0f
#define MOR_C_lNoTask (-1)

/* Tâche libre pour l'objet de départ hStart : d'abord une tâche libre qui portait déjà cet objet (son objet morphé
 * est réutilisé), sinon la première tâche libre, vidée (*p_bNewObject = 1 : objet morphé à recréer). -1 si aucune.
 * EN: Free task for start object hStart: first a free task that already carried this object (its morphed
 * object is reused), otherwise the first free task, emptied (*p_bNewObject = 1: morphed object to be
 * recreated). -1 if none. */
static ubiS32 MOR_fn_lFindFreeTask(MOR_tdstPhysicalObject_ *hStart, ACP_tdxBool *p_bNewObject)
{
    ubiS32 i;

    for (i = 0; (ubiS16)i < MOR_C_lMaxMorphTasks; i++) {
        if (!MOR_g_a_stMorphTasks[i].bUsed && MOR_g_a_stMorphTasks[i].hStartObject == hStart) {
            *p_bNewObject = 0;
            return i;
        }
    }
    for (i = 0; (ubiS16)i < MOR_C_lMaxMorphTasks; i++) {
        if (!MOR_g_a_stMorphTasks[(ubiS16)i].bUsed) {
            *p_bNewObject = 1;
            if (MOR_g_a_stMorphTasks[(ubiS16)i].hMorphedObject != NULL)
                MOR_fn_vDeletePhysicalObject(MOR_g_a_stMorphTasks[(ubiS16)i].hMorphedObject);
            memset(&MOR_g_a_stMorphTasks[(ubiS16)i], 0, sizeof(MOR_stMorphStruct));
            return i;
        }
    }
    return MOR_C_lNoTask;
}

/* Remplit la tâche lTask (étapes : objets d'arrivée et valeurs bornées à 1, départ = arrivée = courante), crée si
 * besoin l'objet morphé (copie des niveaux de détail de l'objet de départ ; volumes englobants : le plus grand de
 * l'objet de départ et de chaque objet d'arrivée, le dernier l'emporte) et met la tâche dans le canal si besoin
 * EN: Fills task lTask (steps: end objects and values clamped to 1, start = end = current), creates the morphed
 * object if needed (copy of the start object's levels of detail; bounding volumes: the larger of the start
 * object and each end object, the last one wins) and puts the task in the channel if needed */
static void MOR_fn_vFillMorphTask(ubiS32 lTask, HIE_tdstSuperObject *hCharacter, ubiS16 xStartObject,
                                  ubiS16 *d_xEndObjects, ubiU8 ucNbSteps, MTH_tdxReal *d_xValues, ubiS16 xChannel,
                                  ubiU8 ucMorphType, MOR_tdstPhysicalObject_ *hStart, ACP_tdxBool bNewObject,
                                  ACP_tdxBool bPutInChannel)
{
    MOR_stMorphStruct *p_stTask = &MOR_g_a_stMorphTasks[(ubiS16)lTask];
    MOR_tdstPhysicalObject_ *hMorphed, *hEnd;
    MOR_tdstVisualSet_ *hVisualSet;
    MTH_tdxReal xValue;
    ubiU8 ucStep;
    ubiS16 xLod;

    p_stTask->bUsed = 1;
    p_stTask->xChannel = xChannel;
    p_stTask->hCharacter = hCharacter;
    p_stTask->xStartObjectIndex = xStartObject;
    p_stTask->lUnknown20 = (ubiS32)GAM_g_stEngineStructure.ulUsefulDeltaTime;
    p_stTask->ucNbMorphVectors = ucNbSteps;
    for (ucStep = 0; ucStep < ucNbSteps; ucStep++) {
        p_stTask->a_xEndObjectIndex[ucStep] = d_xEndObjects[ucStep];
        xValue = d_xValues[ucStep];
        if (xValue > MOR_C_xMaxMorphValue)
            xValue = MOR_C_xMaxMorphValue;
        p_stTask->a_xEnd[ucStep] = xValue;
        p_stTask->a_xStart[ucStep] = xValue;
        p_stTask->a_xCurrent[ucStep] = xValue;
    }
    p_stTask->ucMorphType = ucMorphType;
    p_stTask->hStartObject = hStart;

    if (bNewObject) {
        fn_vPushAllocModeAccordingToObject(hCharacter);
        hMorphed = HMU_fn_p_vMalloc(sizeof(MOR_tdstPhysicalObject_), 1);
        p_stTask->hMorphedObject = hMorphed;
        hVisualSet = GLI_p_stCreateTMPVisualSet(GLI_lGetVisualSetNumbertOfLOD(hStart->hVisualSet));
        hMorphed->hVisualSet = hVisualSet;
        R3_CopyWord(&hVisualSet->xLastDistance, &hStart->hVisualSet->xLastDistance);
        hMorphed->hVisualSet->xNbLodDefinitions = (ubiS16)GLI_lGetVisualSetNumbertOfLOD(hStart->hVisualSet);
        GAM_fn_vPopAllocMode();
        hMorphed->hCollideSet = hStart->hCollideSet;
        for (ucStep = 0; ucStep < ucNbSteps; ucStep++) {
            hEnd = MOR_M_hObjectOfTable(hCharacter, d_xEndObjects[ucStep]);
            if (hEnd->hCollideBoundingVolume != NULL && hStart->hCollideBoundingVolume != NULL)
                hMorphed->hCollideBoundingVolume =
                    (hEnd->hCollideBoundingVolume->xRadius < hStart->hCollideBoundingVolume->xRadius)
                        ? hStart->hCollideBoundingVolume
                        : hEnd->hCollideBoundingVolume;
            else
                hMorphed->hCollideBoundingVolume = hStart->hCollideBoundingVolume;
            if (hEnd->hVisualBoundingVolume != NULL && hStart->hVisualBoundingVolume != NULL)
                hMorphed->hVisualBoundingVolume =
                    (hEnd->hVisualBoundingVolume->xRadius < hStart->hVisualBoundingVolume->xRadius)
                        ? hStart->hVisualBoundingVolume
                        : hEnd->hVisualBoundingVolume;
            else
                hMorphed->hVisualBoundingVolume = hStart->hVisualBoundingVolume;
        }
        fn_vPushAllocModeAccordingToObject(hCharacter);
        for (xLod = 0; xLod < GLI_lGetVisualSetNumbertOfLOD(hMorphed->hVisualSet); xLod++) {
            void *hCopy;

            R3_CopyWord(&hMorphed->hVisualSet->d_xThresholdTable[xLod],
                        &p_stTask->hStartObject->hVisualSet->d_xThresholdTable[xLod]);
            hCopy = MOR_fn_xCopyGeometricObjectForMorph(p_stTask->hStartObject->hVisualSet->d_p_stLodDefinitions[xLod]);
            hMorphed->hVisualSet->d_p_stLodDefinitions[xLod] = hCopy;
        }
        GAM_fn_vPopAllocMode();
    }
    if (bPutInChannel) {
        fn_vPushAllocModeAccordingToObject(hCharacter);
        fn_vPutMorphElementInChannel(MOR_M_3dData(hCharacter)->hMorphChannelList, (ubiU16)xChannel, (ubiS16)lTask);
        GAM_fn_vPopAllocMode();
    }
}

/* 0x1f5de0 : morphing de l'objet xStartObject vers les objets d_xEndObjects (index de la table d'objets, sans
 * décalage) avec les valeurs d_xValues (bornées à 1), sur le canal xChannel. Tous les objets doivent avoir les
 * mêmes niveaux de détail et le même nombre de points par niveau. La tâche déjà liée au canal est reprise si elle
 * est en cours, sinon une tâche libre est prise. Renvoie l'index de la tâche, -1 en cas d'échec.
 * EN: morphing of object xStartObject toward objects d_xEndObjects (object table indices, without offset)
 * with values d_xValues (clamped to 1), on channel xChannel. All objects must have the same levels of
 * detail and the same number of points per level. The task already bound to the channel is reused if it
 * is running, otherwise a free task is taken. Returns the task index, -1 on failure. */
ubiS32 MOR_fn_xMorphing(HIE_tdstSuperObject *hCharacter, ubiS16 xStartObject, ubiS16 *d_xEndObjects,
                        ubiU8 ucNbSteps, MTH_tdxReal *d_xValues, ubiS16 xChannel, ubiU8 ucMorphType)
{
    MOR_tdstPhysicalObject_ *hStart = MOR_M_hObjectOfTable(hCharacter, xStartObject), *hEnd;
    ACP_tdxBool bNewObject = 0, bPutInChannel;
    ubiS32 lTask;
    ubiU8 ucStep;
    ubiS16 xLod;

    for (ucStep = 0; ucStep < ucNbSteps; ucStep++) {
        ubiS32 lNbLod;

        hEnd = MOR_M_hObjectOfTable(hCharacter, d_xEndObjects[ucStep]);
        lNbLod = GLI_lGetVisualSetNumbertOfLOD(hEnd->hVisualSet);
        if (GLI_lGetVisualSetNumbertOfLOD(hStart->hVisualSet) != lNbLod)
            return -1;
        for (xLod = 0; xLod < GLI_lGetVisualSetNumbertOfLOD(hStart->hVisualSet); xLod++) {
            if (((MOR_tdstGeometricObject_ *)hStart->hVisualSet->d_p_stLodDefinitions[xLod])->xNbPoints
                != ((MOR_tdstGeometricObject_ *)hEnd->hVisualSet->d_p_stLodDefinitions[xLod])->xNbPoints)
                return -1;
        }
    }
    lTask = fn_hMorphListIndex(MOR_M_3dData(hCharacter)->hMorphChannelList, (ubiU16)xChannel);
    if ((ubiS16)lTask != MOR_C_lNoTask && MOR_g_a_stMorphTasks[(ubiS16)lTask].bUsed) {
        bPutInChannel = 0;
    } else {
        bPutInChannel = 1;
        lTask = MOR_fn_lFindFreeTask(hStart, &bNewObject);
        if ((ubiS16)lTask == MOR_C_lNoTask)
            return -1;
    }
    MOR_fn_vFillMorphTask(lTask, hCharacter, xStartObject, d_xEndObjects, ucNbSteps, d_xValues, xChannel,
                          ucMorphType, hStart, bNewObject, bPutInChannel);
    return lTask;
}

/* 0x1f59a0 : comme MOR_fn_xMorphing, sans contrôle des objets ; la tâche du canal n'est reprise que si elle est
 * en cours sur le même objet de départ
 * EN: like MOR_fn_xMorphing, without checking the objects; the channel's task is reused only if it is
 * running on the same start object */
ubiS32 MOR_fn_xMorphing2(HIE_tdstSuperObject *hCharacter, ubiS16 xStartObject, ubiS16 *d_xEndObjects,
                         ubiU8 ucNbSteps, MTH_tdxReal *d_xValues, ubiS16 xChannel, ubiU8 ucMorphType)
{
    MOR_tdstPhysicalObject_ *hStart = MOR_M_hObjectOfTable(hCharacter, xStartObject);
    ACP_tdxBool bNewObject = 0, bPutInChannel;
    ubiS32 lTask;

    lTask = fn_hMorphListIndex(MOR_M_3dData(hCharacter)->hMorphChannelList, (ubiU16)xChannel);
    if ((ubiS16)lTask != MOR_C_lNoTask && MOR_g_a_stMorphTasks[(ubiS16)lTask].bUsed
        && MOR_g_a_stMorphTasks[(ubiS16)lTask].hStartObject == hStart) {
        bPutInChannel = 0;
    } else {
        bPutInChannel = 1;
        lTask = MOR_fn_lFindFreeTask(hStart, &bNewObject);
        if ((ubiS16)lTask == MOR_C_lNoTask)
            return -1;
    }
    MOR_fn_vFillMorphTask(lTask, hCharacter, xStartObject, d_xEndObjects, ucNbSteps, d_xValues, xChannel,
                          ucMorphType, hStart, bNewObject, bPutInChannel);
    return lTask;
}

/* Objet physique de la table d'objets courante | EN: Physical object of the current object table */
#define MOR_M_hPOOfTable(hSO, xIndex) ((MOR_tdstPhysicalObject_ *)MOR_M_hObjectOfTable(hSO, xIndex))
/* Objet géométrique du niveau de détail xLod d'un objet physique
 * EN: Geometric object of level of detail xLod of a physical object */
#define MOR_M_hLodObject(hPO, xLod) ((GEO_tdstGeometricObject *)(hPO)->hVisualSet->d_p_stLodDefinitions[(xLod)])

/* Copie les points de l'objet source dans l'objet morphé (autant de points que celui-ci)
 * EN: Copies the points of the source object into the morphed object (as many points as the latter) */
static void MOR_fn_vCopyPoints(GEO_tdstGeometricObject *p_stDst, GEO_tdstGeometricObject *p_stSrc)
{
    MOR_fn_vCopyBlock(p_stDst->d_stListOfPoints, p_stSrc->d_stListOfPoints, p_stDst->xNbPoints * 12);
}

/* Sphère englobante de l'objet morphé = celle de l'objet source
 * EN: Bounding sphere of the morphed object = that of the source object */
static void MOR_fn_vCopyBoundingSphere(GEO_tdstGeometricObject *p_stDst, GEO_tdstGeometricObject *p_stSrc)
{
    R3_CopyWord(&p_stDst->xBoundingSphereRadius, &p_stSrc->xBoundingSphereRadius);
    R3_CopyWord(&p_stDst->stBoundingSphereCenter.xX, &p_stSrc->stBoundingSphereCenter.xX);
    R3_CopyWord(&p_stDst->stBoundingSphereCenter.xY, &p_stSrc->stBoundingSphereCenter.xY);
    R3_CopyWord(&p_stDst->stBoundingSphereCenter.xZ, &p_stSrc->stBoundingSphereCenter.xZ);
}

/* 0x1f54c0 : calcule l'objet morphé de la tâche : objet d'arrivée tel quel pour une seule étape à 1, objet de
 * départ tel quel si toutes les étapes sont à 0, sinon départ + somme des (arrivée - départ) × valeur (points et
 * sphère englobante), pour chaque niveau de détail
 * EN: computes the task's morphed object: end object as is for a single step at 1, start object as is if all
 * steps are at 0, otherwise start + sum of the (end - start) × value (points and bounding sphere), for each
 * level of detail */
void MOR_fn_vMorphTo(MOR_stMorphStruct *p_stTask)
{
    MOR_tdstPhysicalObject_ *hStart = MOR_M_hObjectOfTable(p_stTask->hCharacter, p_stTask->xStartObjectIndex);
    MOR_tdstPhysicalObject_ *hMorphed = p_stTask->hMorphedObject;
    GEO_tdstGeometricObject *p_stDst, *p_stSrc, *p_stEnd;
    MTH_tdxReal xValue;
    ubiS16 xLod, xStep, i;

    if (p_stTask->ucNbMorphVectors == 1 && 1.0f == p_stTask->a_xCurrent[0]) {
        for (xLod = 0; xLod < GLI_lGetVisualSetNumbertOfLOD(hStart->hVisualSet); xLod++)
            MOR_fn_vCopyPoints(MOR_M_hLodObject(hMorphed, xLod),
                               MOR_M_hLodObject(MOR_M_hPOOfTable(p_stTask->hCharacter,
                                                                     p_stTask->a_xEndObjectIndex[0]),
                                                xLod));
        return;
    }
    for (xStep = 0; xStep < p_stTask->ucNbMorphVectors; xStep++)
        if (!(0.0f == p_stTask->a_xCurrent[xStep]))
            break;
    if (xStep != 0 && xStep == p_stTask->ucNbMorphVectors) {
        for (xLod = 0; xLod < GLI_lGetVisualSetNumbertOfLOD(hStart->hVisualSet); xLod++)
            MOR_fn_vCopyPoints(MOR_M_hLodObject(hMorphed, xLod), MOR_M_hLodObject(hStart, xLod));
        return;
    }
    for (xLod = 0; xLod < GLI_lGetVisualSetNumbertOfLOD(hStart->hVisualSet); xLod++) {
        p_stDst = MOR_M_hLodObject(hMorphed, xLod);
        p_stSrc = MOR_M_hLodObject(hStart, xLod);
        MOR_fn_vCopyPoints(p_stDst, p_stSrc);
        MOR_fn_vCopyBoundingSphere(p_stDst, p_stSrc);
        for (xStep = 0; xStep < p_stTask->ucNbMorphVectors; xStep++) {
            p_stEnd = MOR_M_hLodObject(MOR_M_hPOOfTable(p_stTask->hCharacter, p_stTask->a_xEndObjectIndex[xStep]),
                                       xLod);
            xValue = p_stTask->a_xCurrent[xStep];
            if (0.0f == xValue)
                continue;
            p_stDst->xBoundingSphereRadius = R3_FMA(xValue, p_stEnd->xBoundingSphereRadius - p_stSrc->xBoundingSphereRadius,
                                                    p_stDst->xBoundingSphereRadius);
            {
                MTH_tdxReal xDX = (p_stEnd->stBoundingSphereCenter.xX - p_stSrc->stBoundingSphereCenter.xX) * xValue;
                MTH_tdxReal xDY = (p_stEnd->stBoundingSphereCenter.xY - p_stSrc->stBoundingSphereCenter.xY) * xValue;
                MTH_tdxReal xDZ = (p_stEnd->stBoundingSphereCenter.xZ - p_stSrc->stBoundingSphereCenter.xZ) * xValue;
                MTH_tdxReal xX = p_stDst->stBoundingSphereCenter.xX + xDX;
                MTH_tdxReal xY = p_stDst->stBoundingSphereCenter.xY + xDY;
                MTH_tdxReal xZ = p_stDst->stBoundingSphereCenter.xZ + xDZ;

                p_stDst->stBoundingSphereCenter.xX = xX;
                p_stDst->stBoundingSphereCenter.xY = xY;
                p_stDst->stBoundingSphereCenter.xZ = xZ;
            }
            for (i = 0; i < p_stDst->xNbPoints; i++) {
                p_stDst->d_stListOfPoints[i].xX = R3_FMA(xValue, p_stEnd->d_stListOfPoints[i].xX - p_stSrc->d_stListOfPoints[i].xX,
                                                         p_stDst->d_stListOfPoints[i].xX);
                p_stDst->d_stListOfPoints[i].xY = R3_FMA(xValue, p_stEnd->d_stListOfPoints[i].xY - p_stSrc->d_stListOfPoints[i].xY,
                                                         p_stDst->d_stListOfPoints[i].xY);
                p_stDst->d_stListOfPoints[i].xZ = R3_FMA(xValue, p_stEnd->d_stListOfPoints[i].xZ - p_stSrc->d_stListOfPoints[i].xZ,
                                                         p_stDst->d_stListOfPoints[i].xZ);
            }
        }
    }
}

/* 0x1f5280 : calcule l'objet morphé de la tâche par déplacements : départ (points et sphère englobante), puis
 * pour chaque étape, chaque point listé par l'objet d'arrivée avance de son déplacement × valeur
 * EN: computes the task's morphed object by displacements: start (points and bounding sphere), then for each
 * step, each point listed by the end object advances by its displacement × value */
void MOR_fn_vMorphTo2(MOR_stMorphStruct *p_stTask)
{
    MOR_tdstPhysicalObject_ *hMorphed = p_stTask->hMorphedObject;
    MOR_tdstPhysicalObject_ *hStart = p_stTask->hStartObject;
    GEO_tdstGeometricObject *p_stDst, *p_stSrc;
    MOR_tdstDeltaObject *p_stDeltas;
    MTH_tdxReal xValue;
    ubiS16 xLod, xStep;
    ubiU32 j;

    for (xLod = 0; xLod < GLI_lGetVisualSetNumbertOfLOD(hStart->hVisualSet); xLod++) {
        p_stDst = MOR_M_hLodObject(hMorphed, xLod);
        p_stSrc = MOR_M_hLodObject(hStart, xLod);
        MOR_fn_vCopyPoints(p_stDst, p_stSrc);
        MOR_fn_vCopyBoundingSphere(p_stDst, p_stSrc);
        for (xStep = 0; xStep < p_stTask->ucNbMorphVectors; xStep++) {
            xValue = p_stTask->a_xCurrent[xStep];
            p_stDeltas = (MOR_tdstDeltaObject *)MOR_M_hPOOfTable(p_stTask->hCharacter,
                                                                      p_stTask->a_xEndObjectIndex[xStep])
                             ->hVisualSet->d_p_stLodDefinitions[xLod];
            for (j = 0; j < p_stDeltas->ulNbDeltas; j++) {
                MOR_tdstPointDelta *p_stDelta = &p_stDeltas->d_stDeltas[j];
                MTH3D_tdstVector *p_stPoint = &p_stDst->d_stListOfPoints[p_stDelta->xPointIndex];
                MTH_tdxReal xX = R3_FMA(xValue, p_stDelta->stDelta.xX, p_stPoint->xX);
                MTH_tdxReal xY = R3_FMA(xValue, p_stDelta->stDelta.xY, p_stPoint->xY);
                MTH_tdxReal xZ = R3_FMA(xValue, p_stDelta->stDelta.xZ, p_stPoint->xZ);

                p_stPoint->xX = xX;
                p_stDst->d_stListOfPoints[p_stDeltas->d_stDeltas[j].xPointIndex].xY = xY;
                p_stDst->d_stListOfPoints[p_stDeltas->d_stDeltas[j].xPointIndex].xZ = xZ;
            }
        }
    }
}

/* Types de morphing animés par GEO_fn_vMorphAddInMainLoop (noms supposés d'après l'effet)
 * EN: Morph types animated by GEO_fn_vMorphAddInMainLoop (names assumed from the effect) */
#define MOR_C_ucMorphTypeOnce 1       /* aller simple : la tâche est détruite à l'arrivée
                                       * EN: one way: the task is destroyed on arrival */
#define MOR_C_ucMorphTypeHold 2       /* aller simple : la valeur reste à l'arrivée
                                       * EN: one way: the value stays at the end value */
#define MOR_C_ucMorphTypeBackAndHold 3 /* aller puis retour (devient le type 2 à l'arrivée)
                                        * EN: there and back (becomes type 2 on arrival) */
#define MOR_C_ucMorphTypeStatic 4     /* pas d'animation | EN: no animation */

/* Applique l'objet morphé (MOR_fn_vMorphTo) et signale ses sommets modifiés
 * EN: Applies the morphed object (MOR_fn_vMorphTo) and flags its vertices as modified */
static void MOR_fn_vMorphAndApply(MOR_stMorphStruct *p_stTask)
{
    ubiS32 lLod;

    MOR_fn_vMorphTo(p_stTask);
    for (lLod = 0; lLod < GLI_lGetVisualSetNumbertOfLOD(p_stTask->hMorphedObject->hVisualSet); lLod++)
        GLI_vApplyChangesToObjectVertices(MOR_M_hLodObject(p_stTask->hMorphedObject, lLod), 0);
}

/* 0x1f4d30 : avance d'une trame toutes les tâches de morphing animées (durée lUnknown20 en ms, non nulle) :
 * chaque valeur courante avance de (arrivée - départ) × durée de trame / durée. À l'arrivée de la première étape,
 * selon le type : tâche détruite (1), valeurs fixées à l'arrivée et animation arrêtée (2), départ et arrivée
 * échangés pour le retour (3).
 * EN: advances all animated morph tasks by one frame (duration lUnknown20 in ms, nonzero): each current value
 * advances by (end - start) × frame time / duration. When the first step arrives, depending on the type:
 * task destroyed (1), values fixed at the end value and animation stopped (2), start and end swapped for
 * the return (3). */
void GEO_fn_vMorphAddInMainLoop(void)
{
    MOR_stMorphStruct *p_stTask = MOR_g_a_stMorphTasks;
    MTH_tdxReal a_xSpeed[MOR_C_lMaxMorphVectors] = { 0 }; /* a_xSpeed[0] lu non initialisé si aucune étape
                                                           * EN: a_xSpeed[0] read uninitialized if there is no step */
    MTH_tdxReal a_xSaved[MOR_C_lMaxMorphVectors];
    ubiS32 i, lSize;
    ubiS16 xStep;
    ubiU8 ucNbSteps;

    for (i = 0; (ubiS16)i < MOR_C_lMaxMorphTasks; i++, p_stTask++) {
        if (!p_stTask->bUsed || p_stTask->lUnknown20 == 0 || p_stTask->ucMorphType == MOR_C_ucMorphTypeStatic)
            continue;
        ucNbSteps = 0;
        for (xStep = 0; xStep < (ucNbSteps = p_stTask->ucNbMorphVectors); xStep++) {
            MTH_tdxReal xDuration = (MTH_tdxReal)(double)p_stTask->lUnknown20;
            MTH_tdxReal xDeltaTime = (MTH_tdxReal)(double)GAM_g_stEngineStructure.ulUsefulDeltaTime;

            a_xSpeed[xStep] = (p_stTask->a_xEnd[xStep] - p_stTask->a_xStart[xStep]) / xDuration;
            p_stTask->a_xCurrent[xStep] = R3_FMA(xDeltaTime, a_xSpeed[xStep], p_stTask->a_xCurrent[xStep]);
        }
        lSize = ucNbSteps * 4;
        switch (p_stTask->ucMorphType) {
        case MOR_C_ucMorphTypeOnce:
            if (p_stTask->a_xCurrent[0] * a_xSpeed[0] > p_stTask->a_xEnd[0] * a_xSpeed[0]) {
                fn_vPushAllocModeAccordingToObject(p_stTask->hCharacter);
                fn_vRemoveChannelFromMorphList(MOR_M_3dData(p_stTask->hCharacter)->hMorphChannelList,
                                               (ubiU16)p_stTask->xChannel);
                GAM_fn_vPopAllocMode();
                MOR_fn_vDeletePhysicalObject(p_stTask->hMorphedObject);
                if (p_stTask->bUsed) {
                    memset(p_stTask, 0, sizeof(MOR_stMorphStruct));
                    p_stTask->bUsed = 0;
                }
            } else {
                MOR_fn_vMorphAndApply(p_stTask);
            }
            break;
        case MOR_C_ucMorphTypeHold:
            if (p_stTask->a_xCurrent[0] * a_xSpeed[0] > p_stTask->a_xEnd[0] * a_xSpeed[0]) {
                MOR_fn_vCopyBlock(p_stTask->a_xCurrent, p_stTask->a_xEnd, lSize);
                p_stTask->lUnknown20 = 0;
            }
            MOR_fn_vMorphAndApply(p_stTask);
            break;
        case MOR_C_ucMorphTypeBackAndHold:
            if (p_stTask->a_xCurrent[0] * a_xSpeed[0] > p_stTask->a_xEnd[0] * a_xSpeed[0]) {
                MOR_fn_vCopyBlock(a_xSaved, p_stTask->a_xStart, lSize);
                MOR_fn_vCopyBlock(p_stTask->a_xStart, p_stTask->a_xEnd, p_stTask->ucNbMorphVectors * 4);
                MOR_fn_vCopyBlock(p_stTask->a_xCurrent, p_stTask->a_xEnd, p_stTask->ucNbMorphVectors * 4);
                MOR_fn_vCopyBlock(p_stTask->a_xEnd, a_xSaved, p_stTask->ucNbMorphVectors * 4);
                p_stTask->ucMorphType = MOR_C_ucMorphTypeHold;
            }
            MOR_fn_vMorphAndApply(p_stTask);
            break;
        default:
            break;
        }
    }
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
MOR_stMorphStruct MOR_g_a_stMorphTasks[MOR_C_lMaxMorphTasks];   /* données+0x2729f0 */
#endif /* R3_NATIVE */
