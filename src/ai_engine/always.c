/*
 * always.c — persos « toujours actifs » (liste de g_stEngineStructure) et objets « always » (objets générés en
 * cours de jeu, rangés dans les emplacements de GAM_g_stAlways).
 */
#include "ai_engine.h"

#define C_ucInitFlagAlwaysOutOfZone 7         /* eInitFlagWhenOutOfZone : détruit hors zone (supposé) */
#define C_ulCustomBit_KillAtEndOfAction 0x20000u /* ulCustomBits : détruit à la fin de l'action (supposé) */
#define C_lFamilyTypeNone (-1)

#define C_uwErmCallerAlways 48                /* paramètres de l'erreur « perso absent de la liste » (supposés) */
#define C_uwErmErrorNotInAlwaysActiveList 73

extern ubiS32 GAM_g_bKeepAlwaysModelsInFix;  /* non nul : les modèles du fixe ne sont pas désinitialisés (supposé) */
extern ubiS32 GAM_g_lDemoAlwaysIndex;        /* numéro d'objet « always » imposé par la démo (supposé) */

ubiU32 PLA_fn_bTestIfEndOfAction(HIE_tdstSuperObject *hSO);
void fn_vKillEngineObjectOrAlwaysByPointer(tdstEngineObject *p_stObject);
void fn_vInitOneObject(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vDesinitOneObject(tdstEngineObject *p_stObject, ubiU32 eObjectInit);

/* Fin du tableau des générateurs, adresse calculée modulo 2^32 comme l'original (et comparée non signée : sans
 * cela, clang suppose que l'arithmétique de pointeurs ne déborde pas) */
#define M_p_hAlwaysGeneratorEnd(p_hFirst) \
    ((HIE_tdstSuperObject **)((ubiU32)(p_hFirst) + (GAM_g_stAlways.ulMaxNumberOfAlways << 2)))

/* ---- Liste des persos toujours actifs ---- */

/* 0x1a6d40 */
tdstAlwaysActiveCharacter *fn_hGetFirstAlwaysActiveCharNode(void)
{
    return GAM_g_stEngineStructure.hFirstAlwaysActiveCharacter;
}

/* 0x1a6cc0 — maillon suivant ; avec bOnlyDynamic, le suivant dont l'activité dynamique est posée */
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

/* 0x1a6d90 — dans la liste et activé dynamiquement (activité égale à 1) */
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

/* 0x1a6be0 — change l'activité dynamique du perso dans la liste ; erreur s'il n'y est pas */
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
        Erm_fn_v_UpdateLastError(C_uwErmCallerAlways, CAM_g_ucErmModuleId, 0, C_uwErmErrorNotInAlwaysActiveList,
                                 -1, 0, 0, NULL);
        Erm_fn_ClearLastError(0);
    }
}

/* 0x1a6b00 — remet le drapeau « toujours actif » de tous les persos de la liste */
void fn_vReInitAllMiscFlagForAlwaysActiveState(void)
{
    tdstAlwaysActiveCharacter *hNode;

    for (hNode = GAM_g_stEngineStructure.hFirstAlwaysActiveCharacter; hNode != NULL; hNode = hNode->hNextBrother)
        M_hStdGame(hNode->hAlwActSuperObject)->ucMiscFlags |= C_ucMiscFlag_AlwaysActive;
}

/* 0x1a6b80 — réactive dynamiquement tous les persos de la liste */
void fn_vReInitAllDynamicAlwaysActiveState(void)
{
    tdstAlwaysActiveCharacter *hNode;

    for (hNode = GAM_g_stEngineStructure.hFirstAlwaysActiveCharacter; hNode != NULL; hNode = hNode->hNextBrother)
        hNode->bDynamicAlwaysActive = 1;
}

/* ---- Objets « always » ---- */

/* 0x1a7dc0 */
ubiU8 fn_ucIsAnAlwaysObject(tdstEngineObject *p_stObject)
{
    return (p_stObject->h_StandardGame->ucMiscFlags & C_ucMiscFlag_AlwaysObject) != 0;
}

/* 0x1a7d20 — vrai pour un objet « always » ou un modèle d'objet « always » (même type personnel) */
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

/* 0x1a7050 — l'objet « always » hAlways a-t-il été généré par hGenerator ? (faux si hGenerator est nul) */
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

/* 0x1a7230 — nombre d'objets « always » vivants générés par hGenerator */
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

/* 0x1a6fc0 — en démo : les emplacements sans générateur perdent leur lien (champ +0x14 du super-objet) */
void fn_vClearUnusedAlwaysInDemoMode(void)
{
    HIE_tdstSuperObject *hSO = GAM_g_stAlways.d_stAlwaysSuperObject;
    HIE_tdstSuperObject **p_hGenerator = GAM_g_stAlways.d_hAlwaysGenerator;
    HIE_tdstSuperObject **p_hEnd = M_p_hAlwaysGeneratorEnd(p_hGenerator);

    for (; (ubiU32)p_hGenerator < (ubiU32)p_hEnd; p_hGenerator++, hSO++)
        if (*p_hGenerator == NULL)
            hSO->hNextBrother = NULL;
}

/* 0x1a7110 — détruit les objets « always » qui doivent l'être hors des secteurs actifs */
void fn_vKillAllAlwaysInNonActiveSectors(void)
{
    HIE_tdstSuperObject **p_hGenerator = GAM_g_stAlways.d_hAlwaysGenerator;
    HIE_tdstSuperObject *hSO = GAM_g_stAlways.d_stAlwaysSuperObject;
    HIE_tdstSuperObject **p_hEnd = M_p_hAlwaysGeneratorEnd(p_hGenerator);

    for (; (ubiU32)p_hGenerator < (ubiU32)p_hEnd; hSO++, p_hGenerator++) {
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

/* 0x1a7e10 — initialise les objets moteur de tous les modèles « always » */
void fn_vInitAlwaysModel(ubiU32 eObjectInit)
{
    tdstAlwaysModelList *hModel;

    for (hModel = GAM_g_stAlways.hFirstElement; hModel != NULL; hModel = hModel->hNextBrother)
        fn_vInitOneObject(hModel->p_stAlwaysObject, eObjectInit);
}

/* 0x1a7eb0 — désinitialise les modèles « always » chargés avec le fixe */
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
void SND_fn_vKillObjectSound2(ubiS32 lObject, ubiS32 lType);
extern ubiS32 SND_g_lObjectTypeVoice;

/* 0x1a7450 — détruit l'objet « always » de ce type personnel : textes et sons coupés, emplacement libéré,
 * retiré du secteur et de la hiérarchie ; si c'était une plate-forme, ses acteurs reviennent au monde */
void fn_vKillAlwaysByPersonalType(ubiS32 lPersonalType)
{
    ubiS32 lSlot = lPersonalType - C_lAlwaysPersonalTypeBase;
    HIE_tdstSuperObject *hSO = &GAM_g_stAlways.d_stAlwaysSuperObject[lSlot];
    tdstEngineObject *p_stObject;

    TFMT_ucClearNumberOfCurrentTextAffiche(hSO);
    SND_fn_vKillObjectSound2((ubiS32)hSO, SND_g_lObjectTypeVoice);
    p_stObject = M_hEngineObject(hSO);
    if (p_stObject->h_StandardGame->otObjectModelType == C_lFamilyTypeNone) {
        Erm_fn_v_UpdateLastError(C_uwErmCallerAlways, CAM_g_ucErmModuleId, 0, C_uwErmErrorKillNoModel, -1, 0, 0, NULL);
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
 * GAM_g_lDemoAlwaysIndex */
HIE_tdstSuperObject *fn_p_stDemoAllocateAlways(ubiS32 lModel, HIE_tdstSuperObject *hFather,
                                               HIE_tdstSuperObject *hGenerator, ubiU16 uwAction,
                                               MAT_tdstTransformation *p_stMatrix, ubiS16 wDemoIndex)
{
    GAM_g_lDemoAlwaysIndex = wDemoIndex;
    return fn_p_stAllocateAlways(lModel, hFather, hGenerator, uwAction, p_stMatrix);
}
