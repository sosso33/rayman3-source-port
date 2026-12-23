/*
 * always.c — persos « toujours actifs » (liste de g_stEngineStructure) et objets « always » (objets générés en
 * cours de jeu, rangés dans les emplacements de GAM_g_stAlways).
 * EN: always.c — "always active" characters (list of g_stEngineStructure) and "always" objects (objects generated
 * during the game, stored in the slots of GAM_g_stAlways).
 */
#include "ai_engine.h"

#define C_ucInitFlagAlwaysOutOfZone 7         /* eInitFlagWhenOutOfZone : détruit hors zone (supposé)
                                               * EN: eInitFlagWhenOutOfZone: destroyed out of zone (assumed) */
#define C_ulCustomBit_KillAtEndOfAction 0x20000u /* ulCustomBits : détruit à la fin de l'action (supposé)
                                                  * EN: ulCustomBits: destroyed at the end of the action (assumed) */
#define C_lFamilyTypeNone (-1)

#define C_uwErmCallerAlways 48                /* paramètres de l'erreur « perso absent de la liste » (supposés)
                                               * EN: parameters of the "character missing from the list" error
                                               * (assumed) */
#define C_uwErmErrorNotInAlwaysActiveList 73

extern ubiS32 GAM_g_bKeepAlwaysModelsInFix;  /* non nul : les modèles du fixe ne sont pas désinitialisés (supposé)
                                              * EN: nonzero: the models of the fix are not deinitialized (assumed) */
extern ubiS32 GAM_g_lDemoAlwaysIndex;        /* numéro d'objet « always » imposé par la démo (supposé)
                                              * EN: "always" object number forced by the demo (assumed) */

ACP_tdxBool PLA_fn_bTestIfEndOfAction(HIE_tdstSuperObject *hSO);
void fn_vKillEngineObjectOrAlwaysByPointer(tdstEngineObject *p_stObject);
void fn_vInitOneObject(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vDesinitOneObject(tdstEngineObject *p_stObject, ubiU32 eObjectInit);

/* Fin du tableau des générateurs, adresse calculée en entier comme l'original (modulo 2^32 sur la cible 32 bits ;
 * et comparée non signée : sans cela, clang suppose que l'arithmétique de pointeurs ne déborde pas)
 * EN: End of the generator array, address computed as an integer like the original (modulo 2^32 on the 32-bit
 * target; and compared unsigned: without this, clang assumes pointer arithmetic does not overflow) */
#define M_p_hAlwaysGeneratorEnd(p_hFirst) \
    ((HIE_tdstSuperObject **)((R3_uintptr_t)(p_hFirst) + \
                              GAM_g_stAlways.ulMaxNumberOfAlways * sizeof(HIE_tdstSuperObject *)))

/* ---- Liste des persos toujours actifs ---- | EN: ---- List of always-active characters ---- */

/* 0x1a6d40 */
tdstAlwaysActiveCharacter *fn_hGetFirstAlwaysActiveCharNode(void)
{
    return GAM_g_stEngineStructure.hFirstAlwaysActiveCharacter;
}

/* 0x1a6cc0 — maillon suivant ; avec bOnlyDynamic, le suivant dont l'activité dynamique est posée
 * EN: next link; with bOnlyDynamic, the next one whose dynamic activity is set */
tdstAlwaysActiveCharacter *fn_hGetNextAlwaysActiveCharNode(tdstAlwaysActiveCharacter *hNode, ubiU8 bOnlyDynamic)
{
    tdstAlwaysActiveCharacter *hNext = hNode->hNextBrother;

    if (!bOnlyDynamic)
        return hNext;
    while (hNext != NULL && !hNext->bDynamicAlwaysActive)
        hNext = hNext->hNextBrother;
    return hNext;
}

/* 0x1a6e60 */
ubiU8 fn_bGetIfCharacterIsInAlwaysActiveCharacterList(HIE_tdstSuperObject *hCharacter)
{
    return (M_hStdGame(hCharacter)->ucMiscFlags & C_ucMiscFlag_AlwaysActive) != 0;
}

/* 0x1a6d90 — dans la liste et activé dynamiquement (activité égale à 1)
 * EN: in the list and dynamically activated (activity equal to 1) */
ubiU8 fn_bGetIfCharacterIsInAlwaysActiveCharacterListAndDynamicallyActived(HIE_tdstSuperObject *hCharacter)
{
    tdstAlwaysActiveCharacter *hNode;
    ubiU8 bResult = 0;

    if (!(M_hStdGame(hCharacter)->ucMiscFlags & C_ucMiscFlag_AlwaysActive))
        return 0;
    for (hNode = GAM_g_stEngineStructure.hFirstAlwaysActiveCharacter; hNode != NULL; hNode = hNode->hNextBrother)
        if (hNode->hAlwActSuperObject == hCharacter && hNode->bDynamicAlwaysActive == 1)
            bResult = 1;
    return bResult;
}

/* 0x1a6be0 — change l'activité dynamique du perso dans la liste ; erreur s'il n'y est pas
 * EN: changes the dynamic activity of the character in the list; error if it is not in it */
void fn_vChangeDynamicAlwaysActiveState(HIE_tdstSuperObject *hCharacter, ubiU8 bActive)
{
    tdstAlwaysActiveCharacter *hNode;
    ubiU8 bFound = 0;

    for (hNode = GAM_g_stEngineStructure.hFirstAlwaysActiveCharacter; hNode != NULL; hNode = hNode->hNextBrother) {
        if (hNode->hAlwActSuperObject == hCharacter) {
            bFound = 1;
            hNode->bDynamicAlwaysActive = bActive;
        }
    }
    if (!bFound) {
        Erm_fn_v_UpdateLastError(C_uwErmCallerAlways, GAM_g_ucModuleId, 0, C_uwErmErrorNotInAlwaysActiveList,
                                 -1, 0, 0, NULL);
        Erm_fn_ClearLastError(0);
    }
}

/* 0x1a6b00 — remet le drapeau « toujours actif » de tous les persos de la liste
 * EN: restores the "always active" flag of all the characters in the list */
void fn_vReInitAllMiscFlagForAlwaysActiveState(void)
{
    tdstAlwaysActiveCharacter *hNode;

    for (hNode = GAM_g_stEngineStructure.hFirstAlwaysActiveCharacter; hNode != NULL; hNode = hNode->hNextBrother)
        M_hStdGame(hNode->hAlwActSuperObject)->ucMiscFlags |= C_ucMiscFlag_AlwaysActive;
}

/* 0x1a6b80 — réactive dynamiquement tous les persos de la liste
 * EN: dynamically reactivates all the characters in the list */
void fn_vReInitAllDynamicAlwaysActiveState(void)
{
    tdstAlwaysActiveCharacter *hNode;

    for (hNode = GAM_g_stEngineStructure.hFirstAlwaysActiveCharacter; hNode != NULL; hNode = hNode->hNextBrother)
        hNode->bDynamicAlwaysActive = 1;
}

/* ---- Objets « always » ---- | EN: ---- "Always" objects ---- */

/* 0x1a7dc0 */
ubiU8 fn_ucIsAnAlwaysObject(tdstEngineObject *p_stObject)
{
    return (p_stObject->h_StandardGame->ucMiscFlags & C_ucMiscFlag_AlwaysObject) != 0;
}

/* 0x1a7d20 — vrai pour un objet « always » ou un modèle d'objet « always » (même type personnel)
 * EN: true for an "always" object or an "always" object model (same personal type) */
ubiU8 fn_ucIsAnAlwaysModel(tdstEngineObject *p_stObject)
{
    ubiS32 lPersonalType = p_stObject->h_StandardGame->otObjectPersonalType;
    tdstAlwaysModelList *hModel;

    if (lPersonalType >= C_lAlwaysPersonalTypeBase)
        return 1;
    for (hModel = GAM_g_stAlways.hFirstElement; hModel != NULL; hModel = hModel->hNextBrother)
        if (lPersonalType == hModel->p_stAlwaysObject->h_StandardGame->otObjectPersonalType)
            return 1;
    return 0;
}

/* 0x1a7050 — l'objet « always » hAlways a-t-il été généré par hGenerator ? (faux si hGenerator est nul)
 * EN: was the "always" object hAlways generated by hGenerator? (false if hGenerator is null) */
ubiU8 fn_ucIsAlwaysGeneratedByMe(HIE_tdstSuperObject *hAlways, HIE_tdstSuperObject *hGenerator)
{
    tdstEngineObject *p_stObject;
    HIE_tdstSuperObject *hRealGenerator;

    if (hGenerator == NULL)
        return 0;
    if (hAlways == NULL || (p_stObject = M_hEngineObject(hAlways)) == NULL || p_stObject->h_StandardGame == NULL)
        hRealGenerator = NULL;
    else
        hRealGenerator = GAM_g_stAlways.d_hAlwaysGenerator[p_stObject->h_StandardGame->otObjectPersonalType -
                                                            C_lAlwaysPersonalTypeBase];
    return hGenerator == hRealGenerator;
}

/* 0x1a7230 — nombre d'objets « always » vivants générés par hGenerator
 * EN: number of live "always" objects generated by hGenerator */
ubiU32 fn_ulGetNumberOfAlwaysBelongingToMe(HIE_tdstSuperObject *hGenerator)
{
    ubiU32 ulCount = 0;
    ubiU32 ulI;

    for (ulI = 0; ulI < GAM_g_stAlways.ulMaxNumberOfAlways; ulI++) {
        tdstEngineObject *p_stObject = M_hEngineObject(&GAM_g_stAlways.d_stAlwaysSuperObject[ulI]);

        if (p_stObject != NULL && p_stObject->h_3dData != NULL &&
            GAM_g_stAlways.d_hAlwaysGenerator[ulI] == hGenerator)
            ulCount++;
    }
    return ulCount;
}

/* 0x1a6fc0 — en démo : les emplacements sans générateur perdent leur lien (champ +0x14 du super-objet)
 * EN: in demo: slots without a generator lose their link (field +0x14 of the superobject) */
void fn_vClearUnusedAlwaysInDemoMode(void)
{
    HIE_tdstSuperObject *hSO = GAM_g_stAlways.d_stAlwaysSuperObject;
    HIE_tdstSuperObject **p_hGenerator = GAM_g_stAlways.d_hAlwaysGenerator;
    HIE_tdstSuperObject **p_hEnd = M_p_hAlwaysGeneratorEnd(p_hGenerator);

    for (; (R3_uintptr_t)p_hGenerator < (R3_uintptr_t)p_hEnd; p_hGenerator++, hSO++)
        if (*p_hGenerator == NULL)
            hSO->hNextBrother = NULL;
}

/* 0x1a7110 — détruit les objets « always » qui doivent l'être hors des secteurs actifs
 * EN: destroys the "always" objects that must be when outside the active sectors */
void fn_vKillAllAlwaysInNonActiveSectors(void)
{
    HIE_tdstSuperObject **p_hGenerator = GAM_g_stAlways.d_hAlwaysGenerator;
    HIE_tdstSuperObject *hSO = GAM_g_stAlways.d_stAlwaysSuperObject;
    HIE_tdstSuperObject **p_hEnd = M_p_hAlwaysGeneratorEnd(p_hGenerator);

    for (; (R3_uintptr_t)p_hGenerator < (R3_uintptr_t)p_hEnd; hSO++, p_hGenerator++) {
        tdstEngineObject *p_stObject = M_hEngineObject(hSO);
        tdstStandardGame *p_stStdGame = p_stObject->h_StandardGame;

        if (p_stStdGame != NULL && p_stStdGame->otObjectFamilyType != C_lFamilyTypeNone) {
            ubiU8 bKill;

            if (p_stStdGame->eInitFlagWhenOutOfZone == C_ucInitFlagAlwaysOutOfZone &&
                !(M_hStdGame(*p_hGenerator)->ucMiscFlags & C_ucMiscFlag_ZdeInClashTest))
                bKill = 1;
            else
                bKill = (p_stStdGame->ulCustomBits & C_ulCustomBit_KillAtEndOfAction) &&
                        PLA_fn_bTestIfEndOfAction(hSO) != 0;
            if (bKill)
                fn_vKillEngineObjectOrAlwaysByPointer(p_stObject);
        }
        if (*p_hGenerator == NULL)
            hSO->hNextBrother = NULL;
    }
}

/* 0x1a7e10 — initialise les objets moteur de tous les modèles « always »
 * EN: initializes the engine objects of all the "always" models */
void fn_vInitAlwaysModel(ubiU32 eObjectInit)
{
    tdstAlwaysModelList *hModel;

    for (hModel = GAM_g_stAlways.hFirstElement; hModel != NULL; hModel = hModel->hNextBrother)
        fn_vInitOneObject(hModel->p_stAlwaysObject, eObjectInit);
}

/* 0x1a7eb0 — désinitialise les modèles « always » chargés avec le fixe
 * EN: deinitializes the "always" models loaded with the fix */
void fn_vKillAllAlwaysModel(void)
{
    tdstAlwaysModelList *hModel = GAM_g_stAlways.hFirstElement;
    tdstAlwaysModelList *hNext = hModel != NULL ? hModel->hNextBrother : NULL;

    while (hModel != NULL) {
        if (GAM_g_bKeepAlwaysModelsInFix == 0 && fn_bIsInFix(hModel->p_stAlwaysObject))
            fn_vDesinitOneObject(hModel->p_stAlwaysObject, 1);
        hModel = hNext;
        hNext = hNext != NULL ? hNext->hNextBrother : NULL;
    }
}

#define C_uwErmErrorKillNoModel 72             /* (supposé) */

ubiU8 TFMT_ucClearNumberOfCurrentTextAffiche(HIE_tdstSuperObject *hSO);
void SND_fn_vKillObjectSound2(R3_intptr_t lObject, ubiS32 lType);
extern ubiS32 SND_g_lObjectTypeVoice;

/* 0x1a7450 — détruit l'objet « always » de ce type personnel : textes et sons coupés, emplacement libéré,
 * retiré du secteur et de la hiérarchie ; si c'était une plate-forme, ses acteurs reviennent au monde
 * EN: destroys the "always" object of this personal type: texts and sounds cut, slot freed,
 * removed from the sector and the hierarchy; if it was a platform, its actors return to the world */
void fn_vKillAlwaysByPersonalType(ubiS32 lPersonalType)
{
    ubiS32 lSlot = lPersonalType - C_lAlwaysPersonalTypeBase;
    HIE_tdstSuperObject *hSO = &GAM_g_stAlways.d_stAlwaysSuperObject[lSlot];
    tdstEngineObject *p_stObject;

    TFMT_ucClearNumberOfCurrentTextAffiche(hSO);
    SND_fn_vKillObjectSound2((R3_intptr_t)hSO, SND_g_lObjectTypeVoice);
    p_stObject = M_hEngineObject(hSO);
    if (p_stObject->h_StandardGame->otObjectModelType == C_lFamilyTypeNone) {
        Erm_fn_v_UpdateLastError(C_uwErmCallerAlways, GAM_g_ucModuleId, 0, C_uwErmErrorKillNoModel, -1, 0, 0, NULL);
        Erm_fn_ClearLastError(0);
    }
    GAM_g_stAlways.d_hAlwaysGenerator[lSlot] = NULL;
    fn_vRemoveObjectInSectorList(hSO);
    p_stObject->h_StandardGame->otObjectFamilyType = C_lFamilyTypeNone;
    p_stObject->h_StandardGame->otObjectModelType = C_lFamilyTypeNone;
    p_stObject->h_StandardGame->ucMiscFlags &= (ubiU8)~C_ucMiscFlag_ZdeInClashTest;
    if (p_stObject->h_Dynam != NULL)
        fn_v_DynamicFree(p_stObject->h_Dynam);
    HIE_fn_vIsolate(hSO);
    if (M_hStdGame(hSO)->ucPlatFormType != 0) {
        HIE_tdstSuperObject *hChild = hSO->hFirstElement;
        HIE_tdstSuperObject *hNext = HIE_fn_hForceGetSuperObjectNextBrother(hChild);

        while (hChild != NULL) {
            if (hChild->ulTypeOfLinkedObject == HIE_C_ulActor)
                fn_vReputCharacterSuperObjectAtTheWorld(hChild);
            hChild = hNext;
            hNext = HIE_fn_hForceGetSuperObjectNextBrother(hNext);
        }
    }
    if (hSO->ulFlags & HIE_C_Flag_SuperImposed)
        HIE_fn_SO_vClearSuperimposedFlag(hSO);
}

/* 0x1a7f90 */
void fn_vLastDesinitAlwaysStructure(void)
{
    fn_vKillAllAlways();
    if (GAM_g_stAlways.ulMaxNumberOfAlways != 0) {
        GAM_g_stAlways.d_stAlwaysEngineObjectInit = NULL;
        GAM_g_stAlways.d_stAlwaysSuperObject = NULL;
        GAM_g_stAlways.d_hAlwaysGenerator = NULL;
    }
}

/* 0x1a7c70 — allocation d'un objet « always » en démo : le numéro voulu est d'abord rangé dans
 * GAM_g_lDemoAlwaysIndex
 * EN: allocation of an "always" object in demo: the wanted number is first stored in
 * GAM_g_lDemoAlwaysIndex */
HIE_tdstSuperObject *fn_p_stDemoAllocateAlways(ubiS32 lModel, HIE_tdstSuperObject *hFather,
                                               HIE_tdstSuperObject *hGenerator, ubiU16 uwAction,
                                               MAT_tdstTransformation *p_stMatrix, ubiS16 wDemoIndex)
{
    GAM_g_lDemoAlwaysIndex = wDemoIndex;
    return fn_p_stAllocateAlways(lModel, hFather, hGenerator, uwAction, p_stMatrix);
}

/* ---- Création et destruction de tous les objets « always » ----
 * EN: ---- Creation and destruction of all the "always" objects ---- */

#include "../mc/mc.h"
#include "../sect/sect.h"

#define C_lNbEngineObjectBlocks 11            /* blocs de tdstEngineObject (h_3dData … h_MSSound)
                                               * EN: blocks of tdstEngineObject (h_3dData … h_MSSound) */
#define C_eObjectInitAlwaysCreated 5          /* tdeObjectTreeInit passé à l'initialisation des blocs (supposé)
                                               * EN: tdeObjectTreeInit passed to the block initialization (assumed) */
#define C_uwErmErrorNoAlwaysModel 54          /* (supposé) */
#define C_ucMiscFlag_02 0x02                  /* (rôle inconnu) | EN: (role unknown) */
#define C_ucMiscFlag_04 0x04                  /* (rôle inconnu) | EN: (role unknown) */

/* Fonctions de gestion d'un bloc de l'objet moteur (24 octets par bloc ; même table que src/ai_engine/objects.c)
 * EN: Management functions of an engine object block (24 bytes per block; same table as src/ai_engine/objects.c) */
typedef struct tdstAlwaysBlockFunctions {
    void (*p_fnCopy)(tdstEngineObject *p_stObject, tdstEngineObject *p_stModel); /* +0x00 (supposé)
                                                                                  * EN: +0x00 (assumed) */
    void *p_vUnknown04;                       /* +0x04 */
    void (*p_fnAlloc)(tdstEngineObject *p_stObject); /* +0x08 */
    void *p_vFree;                            /* +0x0c */
    void (*p_fnInit)(tdstEngineObject *p_stObject, ubiU32 eObjectInit); /* +0x10 */
    void *p_vDesinit;                         /* +0x14 */
} tdstAlwaysBlockFunctions;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(tdstAlwaysBlockFunctions) == 24, "tdstAlwaysBlockFunctions");
#endif

extern tdstAlwaysBlockFunctions GAM_g_a_stEngineObjectBlockFunctions[C_lNbEngineObjectBlocks];
extern HIE_tdstSuperObject *GAM_g_hSectorWorld;
extern ubiS32 HIE_g_lGlobalMatrixFrameCounter;

void PLA_fn_vDesInitAllChildOfCharacter(HIE_tdstSuperObject *hSO, tdstEngineObject *p_stObject);
void PLA_fn_vCleanMorphTargets(tdstEngineObject *p_stObject);
void fn_vFreeMorphList(tdstMorphList **p_hMorphList);
void fn_vSectInfoSetCurrentSector(void *p_stSectInfo, HIE_tdstSuperObject *hSector);
HIE_tdstSuperObject *MC_fn_hGetCharacterInMainCharacterNode(tdstNodeMainCharacter *hNode);
HIE_tdstSuperObject *GAM_fn_hGetCurrentSector(HIE_tdstSuperObject *hCharacter);
HIE_tdstSuperObject *SECT_fn_hResearchInWhatSectorIAm(HIE_tdstSuperObject *hFatherSector, MTH3D_tdstVector *p_stPoint);
tdstAnim3d *fn_p_stGetAnimInState(tdstState *h_State);
void fn_vAllocArrayOfElts3d(tdst3dData *h3dData, ubiU16 uwNbElts);

/* Blocs de l'objet moteur vus comme un tableau (11 pointeurs, h_3dData … h_MSSound)
 * EN: Engine object blocks seen as an array (11 pointers, h_3dData … h_MSSound) */
#define M_a_pvBlocks(p_stObject) ((void **)(p_stObject))

/* Vide l'objet moteur d'un emplacement réutilisé : fils désinitialisés, morphing libéré, blocs oubliés
 * EN: Empties the engine object of a reused slot: children deinitialized, morphing freed, blocks forgotten */
static void fn_vClearAlwaysEngineObject(HIE_tdstSuperObject *hSO, tdstEngineObject *p_stObject)
{
    if (p_stObject->h_3dData != NULL) {
        PLA_fn_vDesInitAllChildOfCharacter(hSO, p_stObject);
        fn_vFreeMorphList(&p_stObject->h_3dData->hMorphChannelList);
        PLA_fn_vCleanMorphTargets(p_stObject);
    }
    memset(p_stObject, 0, sizeof(tdstEngineObject));
}

/* 0x1a72f0 — détruit tous les objets « always » : ceux affichés en surimpression reviennent dans le secteur du
 * personnage principal ; les emplacements occupés sont vidés
 * EN: destroys all the "always" objects: those displayed as overlays return to the sector of the
 * main character; the occupied slots are emptied */
void fn_vKillAllAlways(void)
{
    ubiU32 ulI;

    for (ulI = 0; ulI < GAM_g_stAlways.ulMaxNumberOfAlways; ulI++) {
        HIE_tdstSuperObject *hSO = &GAM_g_stAlways.d_stAlwaysSuperObject[ulI];
        tdstEngineObject *p_stObject;

        if (hSO->ulFlags & HIE_C_Flag_SuperImposed) {
            HIE_tdstSuperObject *hMain;
            tdstEngineObject *p_stMainObject;

            HIE_fn_SO_vClearSuperimposedFlag(hSO);
            hMain = MC_fn_hGetCharacterInMainCharacterNode(MC_fn_hGetFirstMainCharNode());
            p_stMainObject = M_hEngineObject(hMain);
            p_stObject = M_hEngineObject(hSO);
            fn_vSectInfoSetCurrentSector(p_stObject->h_SectInfo, fn_h_SectInfoGetCurrentSector(p_stMainObject->h_SectInfo));
            fn_vInsertObjectInSectorList(fn_h_SectInfoGetCurrentSector(M_hEngineObject(hSO)->h_SectInfo), hSO);
        }
        p_stObject = M_hEngineObject(hSO);
        if (p_stObject->h_StandardGame != NULL) {
            HIE_tdstSuperObject *hSlot;
            tdstEngineObject *p_stSlotObject;

            if (GAM_g_stAlways.d_hAlwaysGenerator[ulI] != NULL || hSO->hNextBrother != NULL)
                fn_vKillAlwaysByPersonalType(p_stObject->h_StandardGame->otObjectPersonalType);
            /* emplacement désigné par le type personnel (le même, normalement)
             * EN: slot designated by the personal type (the same one, normally) */
            hSlot = &GAM_g_stAlways.d_stAlwaysSuperObject[p_stObject->h_StandardGame->otObjectPersonalType -
                                                           C_lAlwaysPersonalTypeBase];
            p_stSlotObject = M_hEngineObject(hSlot);
            p_stSlotObject->h_StandardGame->otObjectPersonalType = C_lAlwaysPersonalTypeBase;
            PLA_fn_vDesInitAllChildOfCharacter(hSlot, M_hEngineObject(hSlot));
            fn_vFreeMorphList(&p_stSlotObject->h_3dData->hMorphChannelList);
            PLA_fn_vCleanMorphTargets(p_stSlotObject);
            memset(p_stSlotObject, 0, sizeof(tdstEngineObject));
        }
    }
}

/* 0x1a75f0 — crée un objet « always » du modèle lModel, fils de hFather, généré par hGenerator, à la position
 * p_stMatrix (relative au père) : emplacement libre (de préférence un emplacement qui a déjà servi pour la même
 * famille, sinon vidé ; en démo, l'emplacement GAM_g_lDemoAlwaysIndex), blocs copiés du modèle puis initialisés,
 * secteur, hiérarchie. NULL sans emplacement ni secteur ; erreur si le modèle n'existe pas. uwAction n'est pas lu.
 * EN: creates an "always" object of model lModel, child of hFather, generated by hGenerator, at position
 * p_stMatrix (relative to the parent): free slot (preferably a slot already used for the same
 * family, otherwise emptied; in demo, the slot GAM_g_lDemoAlwaysIndex), blocks copied from the model then
 * initialized, sector, hierarchy. NULL without a slot or sector; error if the model does not exist. uwAction
 * is not read. */
HIE_tdstSuperObject *fn_p_stAllocateAlways(ubiS32 lModel, HIE_tdstSuperObject *hFather,
                                           HIE_tdstSuperObject *hGenerator, ubiU16 uwAction,
                                           MAT_tdstTransformation *p_stMatrix)
{
    tdstAlwaysModelList *hModel;
    ubiU8 bClearSlot = 1;

    (void)uwAction;
    for (hModel = GAM_g_stAlways.hFirstElement; hModel != NULL; hModel = hModel->hNextBrother) {
        HIE_tdstSuperObject *hSO;
        tdstEngineObject *p_stObject;
        tdst3dData *p_st3dData;
        HIE_tdstSuperObject *hSector;
        MTH3D_tdstVector *p_stPosition;
        ubiU32 ulSlot;
        ubiU32 ulK;

        if (hModel->otObjectModelType != lModel)
            continue;

        if (GAM_g_lDemoAlwaysIndex >= 0) {
            ulSlot = (ubiU32)GAM_g_lDemoAlwaysIndex;
            GAM_g_lDemoAlwaysIndex = -1;
            hSO = &GAM_g_stAlways.d_stAlwaysSuperObject[ulSlot];
        } else {
            HIE_tdstSuperObject *a_stSO = GAM_g_stAlways.d_stAlwaysSuperObject;
            HIE_tdstSuperObject **a_hGenerators = GAM_g_stAlways.d_hAlwaysGenerator;
            ubiU32 ulMax = GAM_g_stAlways.ulMaxNumberOfAlways;
            tdst3dData *p_stModel3d;

            /* premier emplacement libre | EN: first free slot */
            for (ulSlot = 0, hSO = a_stSO; ulSlot < ulMax; ulSlot++, hSO++)
                if (a_hGenerators[ulSlot] == NULL && hSO->hNextBrother == NULL)
                    break;
            if (ulSlot >= ulMax)
                return NULL;
            /* de préférence, un emplacement libre qui a déjà servi pour la même famille (rien à vider)
             * EN: preferably, a free slot already used for the same family (nothing to empty) */
            p_stModel3d = hModel->p_stAlwaysObject->h_3dData;
            if (p_stModel3d != NULL && ulMax > 0) {
                ubiU32 ulJ;

                for (ulJ = 0; ulJ < ulMax; ulJ++) {
                    tdstEngineObject *p_stOld;

                    if (a_hGenerators[ulJ] != NULL || a_stSO[ulJ].hNextBrother != NULL)
                        continue;
                    p_stOld = M_hEngineObject(&a_stSO[ulJ]);
                    if (p_stOld == NULL || p_stOld->h_3dData == NULL)
                        continue;
                    if (p_stOld->h_3dData->h_Family != p_stModel3d->h_Family)
                        continue;
                    ulSlot = ulJ;
                    hSO = &a_stSO[ulJ];
                    bClearSlot = 0;
                    break;
                }
            }
        }

        GAM_g_stAlways.d_hAlwaysGenerator[ulSlot] = hGenerator;
        p_stObject = M_hEngineObject(hSO);
        if (bClearSlot && p_stObject != NULL)
            fn_vClearAlwaysEngineObject(hSO, p_stObject);
        hSO->ulFlags = 0;
        hSO->lDrawModeMask = -1;
        if (hSO != NULL) {
            p_st3dData = M_hEngineObject(hSO)->h_3dData;
            if (p_st3dData != NULL && p_st3dData->d_ucEventActivation != NULL) {
                HMU_fn_vFree((void **)&p_st3dData->d_ucEventActivation, 1);
                p_st3dData->d_ucEventActivation = NULL;
            }
        }

        /* blocs : ceux du modèle, pris dans l'objet d'initialisation de l'emplacement (alloués à la demande),
         * puis copiés du modèle
         * EN: blocks: those of the model, taken from the initialization object of the slot (allocated on demand),
         * then copied from the model */
        for (ulK = 0; ulK < C_lNbEngineObjectBlocks; ulK++) {
            tdstEngineObject *p_stInit;

            if (M_a_pvBlocks(hModel->p_stAlwaysObject)[ulK] == NULL)
                continue;
            p_stInit = (tdstEngineObject *)GAM_g_stAlways.d_stAlwaysEngineObjectInit + ulSlot;
            if (M_a_pvBlocks(p_stInit)[ulK] == NULL)
                GAM_g_a_stEngineObjectBlockFunctions[ulK].p_fnAlloc(p_stInit);
            p_stInit = (tdstEngineObject *)GAM_g_stAlways.d_stAlwaysEngineObjectInit + ulSlot;
            M_a_pvBlocks(p_stObject)[ulK] = M_a_pvBlocks(p_stInit)[ulK];
            GAM_g_a_stEngineObjectBlockFunctions[ulK].p_fnCopy(p_stObject, hModel->p_stAlwaysObject);
        }
        p_stObject->h_StandardGame->otObjectPersonalType = (ubiS32)ulSlot + C_lAlwaysPersonalTypeBase;
        fn_vStandardGameSetSuperObject(p_stObject->h_StandardGame, hSO);
        if (p_stObject->h_3dData != NULL)
            R3_MemMove(&p_stObject->h_3dData->stGLIObjectMatrix, p_stMatrix, sizeof(MAT_tdstTransformation));
        MAT_fn_vCompose((MAT_tdstTransformation *)hSO->hGlobalMatrix, (MAT_tdstTransformation *)hFather->hGlobalMatrix,
                        (MAT_tdstTransformation *)hSO->hLocalMatrix);
        hSO->lLastComputeFrame = HIE_g_lGlobalMatrixFrameCounter;

        /* secteur : celui du générateur s'il contient la position, sinon recherché dans le monde
         * EN: sector: that of the generator if it contains the position, otherwise searched in the world */
        p_stPosition = (MTH3D_tdstVector *)&((MAT_tdstTransformation *)hSO->hGlobalMatrix)->stTransformMatrix.stCol_3;
        hSector = GAM_fn_hGetCurrentSector(hGenerator);
        if (!SECT_fn_bIsInBorderBox(p_stPosition, (SECT_tdstSector *)hSector->hLinkedObject))
            hSector = SECT_fn_hResearchInWhatSectorIAm(GAM_g_hSectorWorld, p_stPosition);
        if (hSector == NULL) {
            GAM_g_stAlways.d_hAlwaysGenerator[ulSlot] = NULL;
            return NULL;
        }
        fn_vSectInfoSetCurrentSector(p_stObject->h_SectInfo, hSector);
        for (ulK = 0; ulK < C_lNbEngineObjectBlocks; ulK++)
            if (M_a_pvBlocks(p_stObject)[ulK] != NULL)
                GAM_g_a_stEngineObjectBlockFunctions[ulK].p_fnInit(p_stObject, C_eObjectInitAlwaysCreated);

        /* hiérarchie : isolé (HIE_fn_vIsolate en ligne), puis premier fils du père pour une plate-forme, dernier
         * sinon
         * EN: hierarchy: isolated (inline HIE_fn_vIsolate), then first child of the parent for a platform, last
         * otherwise */
        if (M_hStdGame(hSO)->ucPlatFormType != 0) {
            if (hSO->hNextBrother != NULL)
                hSO->hNextBrother->hPrevBrother = hSO->hPrevBrother;
            if (hSO->hPrevBrother != NULL)
                hSO->hPrevBrother->hNextBrother = hSO->hNextBrother;
            if (hSO->hFather != NULL) {
                hSO->hFather->lNumberOfElements--;
                if (hSO->hFather->hFirstElement == hSO)
                    hSO->hFather->hFirstElement = hSO->hNextBrother;
                if (hSO->hFather->hLastElement == hSO)
                    hSO->hFather->hLastElement = hSO->hPrevBrother;
            }
            hSO->hNextBrother = NULL;
            hSO->hFather = NULL;
            hSO->hPrevBrother = NULL;
            hSO->hNextBrother = hFather->hFirstElement;
            hSO->hFather = hFather;
            if (hFather->hLastElement == NULL)
                hFather->hLastElement = hSO;
            else
                hFather->hFirstElement->hPrevBrother = hSO;
            hFather->hFirstElement = hSO;
        } else {
            if (hSO->hNextBrother != NULL)
                hSO->hNextBrother->hPrevBrother = hSO->hPrevBrother;
            if (hSO->hPrevBrother != NULL)
                hSO->hPrevBrother->hNextBrother = hSO->hNextBrother;
            if (hSO->hFather != NULL) {
                hSO->hFather->lNumberOfElements--;
                if (hSO->hFather->hFirstElement == hSO)
                    hSO->hFather->hFirstElement = hSO->hNextBrother;
                if (hSO->hFather->hLastElement == hSO)
                    hSO->hFather->hLastElement = hSO->hPrevBrother;
            }
            hSO->hPrevBrother = NULL;
            hSO->hFather = NULL;
            hSO->hNextBrother = NULL;
            hSO->hPrevBrother = hFather->hLastElement;
            hSO->hFather = hFather;
            if (hFather->hFirstElement == NULL)
                hFather->hFirstElement = hSO;
            else
                hFather->hLastElement->hNextBrother = hSO;
            hFather->hLastElement = hSO;
        }
        hFather->lNumberOfElements++;

        p_stObject->h_StandardGame->ucMiscFlags |= C_ucMiscFlag_02;
        hSO->hVisualBoundingVolume = fn_vGetBoundingVolumeOfFamily(p_stObject->h_3dData->h_Family);
        hSO->hCollideBoundingVolume = fn_vGetBoundingVolumeOfFamily(p_stObject->h_3dData->h_Family);
        p_stObject->h_StandardGame->ucMiscFlags |= C_ucMiscFlag_04;
        p_stObject->h_3dData->ulStartTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
        p_stObject->h_3dData->ulTimePreviousFrame = GAM_g_stEngineStructure.ulCurrentTimerCount;
        if (p_stObject->h_3dData->p_stArrayOfElts3d == NULL) {
            p_st3dData = p_stObject->h_3dData;
            if (p_st3dData->h_CurrentState != NULL) {
                tdstAnim3d *p_stAnim = fn_p_stGetAnimInState(p_st3dData->h_CurrentState);

                if (p_stAnim != NULL) {
                    fn_vAllocArrayOfElts3d(p_stObject->h_3dData, p_stAnim->ucNumberOfChannels);
                    p_stObject->h_3dData->p_stFrameAnim = NULL;
                }
            }
            p_stObject->h_3dData->p_stFrameAnim = NULL;
        }
        return hSO;
    }
    Erm_fn_v_UpdateLastError(C_uwErmCallerAlways, GAM_g_ucModuleId, 0, C_uwErmErrorNoAlwaysModel, -1, 255, 255, NULL);
    Erm_fn_ClearLastError(0);
    return NULL;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
extern char r3n_CAM_fn_ulCineinfoSizeOf[] __asm__(R3_ASM_NAME("CAM_fn_ulCineinfoSizeOf"));
extern char r3n_CAM_fn_vCineinfoAlloc[] __asm__(R3_ASM_NAME("CAM_fn_vCineinfoAlloc"));
extern char r3n_CAM_fn_vCineinfoCopyClone[] __asm__(R3_ASM_NAME("CAM_fn_vCineinfoCopyClone"));
extern char r3n_CAM_fn_vCineinfoDesinit[] __asm__(R3_ASM_NAME("CAM_fn_vCineinfoDesinit"));
extern char r3n_CAM_fn_vCineinfoFree[] __asm__(R3_ASM_NAME("CAM_fn_vCineinfoFree"));
extern char r3n_CAM_fn_vCineinfoInit[] __asm__(R3_ASM_NAME("CAM_fn_vCineinfoInit"));
extern char r3n_fn_ul3dDataSizeOf[] __asm__(R3_ASM_NAME("fn_ul3dDataSizeOf"));
extern char r3n_fn_ulCollSetSizeOf[] __asm__(R3_ASM_NAME("fn_ulCollSetSizeOf"));
extern char r3n_fn_ulLightSizeOf[] __asm__(R3_ASM_NAME("fn_ulLightSizeOf"));
extern char r3n_fn_ulMSSoundSizeOf[] __asm__(R3_ASM_NAME("fn_ulMSSoundSizeOf"));
extern char r3n_fn_ulMicroSizeOf[] __asm__(R3_ASM_NAME("fn_ulMicroSizeOf"));
extern char r3n_fn_ulSectInfoSizeOf[] __asm__(R3_ASM_NAME("fn_ulSectInfoSizeOf"));
extern char r3n_fn_ulStdGameSizeOf[] __asm__(R3_ASM_NAME("fn_ulStdGameSizeOf"));
extern char r3n_fn_v3dDataAlloc[] __asm__(R3_ASM_NAME("fn_v3dDataAlloc"));
extern char r3n_fn_v3dDataCopyClone[] __asm__(R3_ASM_NAME("fn_v3dDataCopyClone"));
extern char r3n_fn_v3dDataDesinit[] __asm__(R3_ASM_NAME("fn_v3dDataDesinit"));
extern char r3n_fn_v3dDataFree[] __asm__(R3_ASM_NAME("fn_v3dDataFree"));
extern char r3n_fn_v3dDataInit[] __asm__(R3_ASM_NAME("fn_v3dDataInit"));
extern char r3n_fn_vBrainAlloc[] __asm__(R3_ASM_NAME("fn_vBrainAlloc"));
extern char r3n_fn_vBrainCopyClone[] __asm__(R3_ASM_NAME("fn_vBrainCopyClone"));
extern char r3n_fn_vBrainDesinit[] __asm__(R3_ASM_NAME("fn_vBrainDesinit"));
extern char r3n_fn_vBrainFree[] __asm__(R3_ASM_NAME("fn_vBrainFree"));
extern char r3n_fn_vBrainInit[] __asm__(R3_ASM_NAME("fn_vBrainInit"));
extern char r3n_fn_vCollSetAlloc[] __asm__(R3_ASM_NAME("fn_vCollSetAlloc"));
extern char r3n_fn_vCollSetCopyClone[] __asm__(R3_ASM_NAME("fn_vCollSetCopyClone"));
extern char r3n_fn_vCollSetDesinit[] __asm__(R3_ASM_NAME("fn_vCollSetDesinit"));
extern char r3n_fn_vCollSetFree[] __asm__(R3_ASM_NAME("fn_vCollSetFree"));
extern char r3n_fn_vCollSetInit[] __asm__(R3_ASM_NAME("fn_vCollSetInit"));
extern char r3n_fn_vDynamAlloc[] __asm__(R3_ASM_NAME("fn_vDynamAlloc"));
extern char r3n_fn_vDynamCopyClone[] __asm__(R3_ASM_NAME("fn_vDynamCopyClone"));
extern char r3n_fn_vDynamDesinit[] __asm__(R3_ASM_NAME("fn_vDynamDesinit"));
extern char r3n_fn_vDynamFree[] __asm__(R3_ASM_NAME("fn_vDynamFree"));
extern char r3n_fn_vDynamInit[] __asm__(R3_ASM_NAME("fn_vDynamInit"));
extern char r3n_fn_vLightAlloc[] __asm__(R3_ASM_NAME("fn_vLightAlloc"));
extern char r3n_fn_vLightCopyClone[] __asm__(R3_ASM_NAME("fn_vLightCopyClone"));
extern char r3n_fn_vLightDesinit[] __asm__(R3_ASM_NAME("fn_vLightDesinit"));
extern char r3n_fn_vLightFree[] __asm__(R3_ASM_NAME("fn_vLightFree"));
extern char r3n_fn_vLightInit[] __asm__(R3_ASM_NAME("fn_vLightInit"));
extern char r3n_fn_vMSSoundAlloc[] __asm__(R3_ASM_NAME("fn_vMSSoundAlloc"));
extern char r3n_fn_vMSSoundCopyClone[] __asm__(R3_ASM_NAME("fn_vMSSoundCopyClone"));
extern char r3n_fn_vMSSoundDesinit[] __asm__(R3_ASM_NAME("fn_vMSSoundDesinit"));
extern char r3n_fn_vMSSoundFree[] __asm__(R3_ASM_NAME("fn_vMSSoundFree"));
extern char r3n_fn_vMSSoundInit[] __asm__(R3_ASM_NAME("fn_vMSSoundInit"));
extern char r3n_fn_vMSWayAlloc[] __asm__(R3_ASM_NAME("fn_vMSWayAlloc"));
extern char r3n_fn_vMSWayCopyClone[] __asm__(R3_ASM_NAME("fn_vMSWayCopyClone"));
extern char r3n_fn_vMSWayDesinit[] __asm__(R3_ASM_NAME("fn_vMSWayDesinit"));
extern char r3n_fn_vMSWayInit[] __asm__(R3_ASM_NAME("fn_vMSWayInit"));
extern char r3n_fn_vMicroAlloc[] __asm__(R3_ASM_NAME("fn_vMicroAlloc"));
extern char r3n_fn_vMicroCopyClone[] __asm__(R3_ASM_NAME("fn_vMicroCopyClone"));
extern char r3n_fn_vMicroDesinit[] __asm__(R3_ASM_NAME("fn_vMicroDesinit"));
extern char r3n_fn_vMicroInit[] __asm__(R3_ASM_NAME("fn_vMicroInit"));
extern char r3n_fn_vSectInfoAlloc[] __asm__(R3_ASM_NAME("fn_vSectInfoAlloc"));
extern char r3n_fn_vSectInfoDesinit[] __asm__(R3_ASM_NAME("fn_vSectInfoDesinit"));
extern char r3n_fn_vSectInfoFree[] __asm__(R3_ASM_NAME("fn_vSectInfoFree"));
extern char r3n_fn_vSectInfoCopyClone[] __asm__(R3_ASM_NAME("fn_vSectInfoCopyClone"));
extern char r3n_fn_vSectInfoInit[] __asm__(R3_ASM_NAME("fn_vSectInfoInit"));
extern char r3n_fn_vStdGameAlloc[] __asm__(R3_ASM_NAME("fn_vStdGameAlloc"));
extern char r3n_fn_vStdGameCopyClone[] __asm__(R3_ASM_NAME("fn_vStdGameCopyClone"));
extern char r3n_fn_vStdGameDesinit[] __asm__(R3_ASM_NAME("fn_vStdGameDesinit"));
extern char r3n_fn_vStdGameFree[] __asm__(R3_ASM_NAME("fn_vStdGameFree"));
extern char r3n_fn_vStdGameInit[] __asm__(R3_ASM_NAME("fn_vStdGameInit"));
tdstAlwaysBlockFunctions GAM_g_a_stEngineObjectBlockFunctions[C_lNbEngineObjectBlocks] = {{(void *)r3n_fn_v3dDataCopyClone, (void *)r3n_fn_ul3dDataSizeOf, (void *)r3n_fn_v3dDataAlloc, (void *)r3n_fn_v3dDataFree, (void *)r3n_fn_v3dDataInit, (void *)r3n_fn_v3dDataDesinit}, {(void *)r3n_fn_vStdGameCopyClone, (void *)r3n_fn_ulStdGameSizeOf, (void *)r3n_fn_vStdGameAlloc, (void *)r3n_fn_vStdGameFree, (void *)r3n_fn_vStdGameInit, (void *)r3n_fn_vStdGameDesinit}, {(void *)r3n_fn_vDynamCopyClone, 0 /* code+0x183150 fn_ulDynamSizeOf : pas en C */, (void *)r3n_fn_vDynamAlloc, (void *)r3n_fn_vDynamFree, (void *)r3n_fn_vDynamInit, (void *)r3n_fn_vDynamDesinit}, {(void *)r3n_fn_vBrainCopyClone, 0 /* code+0x17e970 fn_ulBrainSizeOf : pas en C */, (void *)r3n_fn_vBrainAlloc, (void *)r3n_fn_vBrainFree, (void *)r3n_fn_vBrainInit, (void *)r3n_fn_vBrainDesinit}, {(void *)r3n_CAM_fn_vCineinfoCopyClone, (void *)r3n_CAM_fn_ulCineinfoSizeOf, (void *)r3n_CAM_fn_vCineinfoAlloc, (void *)r3n_CAM_fn_vCineinfoFree, (void *)r3n_CAM_fn_vCineinfoInit, (void *)r3n_CAM_fn_vCineinfoDesinit}, {(void *)r3n_fn_vCollSetCopyClone, (void *)r3n_fn_ulCollSetSizeOf, (void *)r3n_fn_vCollSetAlloc, (void *)r3n_fn_vCollSetFree, (void *)r3n_fn_vCollSetInit, (void *)r3n_fn_vCollSetDesinit}, {(void *)r3n_fn_vMSWayCopyClone, 0 /* code+0x187f20 fn_ulMSWaySizeOf : pas en C */, (void *)r3n_fn_vMSWayAlloc, (void *)r3n_fn_vMSWayDesinit /* fn_vMSWayFree : même code */, (void *)r3n_fn_vMSWayInit, (void *)r3n_fn_vMSWayDesinit}, {(void *)r3n_fn_vLightCopyClone, (void *)r3n_fn_ulLightSizeOf, (void *)r3n_fn_vLightAlloc, (void *)r3n_fn_vLightFree, (void *)r3n_fn_vLightInit, (void *)r3n_fn_vLightDesinit}, {(void *)r3n_fn_vSectInfoCopyClone, (void *)r3n_fn_ulSectInfoSizeOf, (void *)r3n_fn_vSectInfoAlloc, (void *)r3n_fn_vSectInfoFree, (void *)r3n_fn_vSectInfoInit, (void *)r3n_fn_vSectInfoDesinit}, {(void *)r3n_fn_vMicroCopyClone, (void *)r3n_fn_ulMicroSizeOf, (void *)r3n_fn_vMicroAlloc, (void *)r3n_fn_vMicroDesinit /* fn_vMicroFree : même code */, (void *)r3n_fn_vMicroInit, (void *)r3n_fn_vMicroDesinit}, {(void *)r3n_fn_vMSSoundCopyClone, (void *)r3n_fn_ulMSSoundSizeOf, (void *)r3n_fn_vMSSoundAlloc, (void *)r3n_fn_vMSSoundFree, (void *)r3n_fn_vMSSoundInit, (void *)r3n_fn_vMSSoundDesinit}};   /* données+0x12b80 */
ubiS32 GAM_g_bKeepAlwaysModelsInFix;   /* données+0x24d7b0 */
ubiS32 GAM_g_lDemoAlwaysIndex = -1;   /* données+0x4568 */
ubiS32 HIE_g_lGlobalMatrixFrameCounter;   /* données+0x27514c */
#endif /* R3_NATIVE */
