/*
 * activation.c — listes d'activation des zones (une entrée par état de la famille, chacune pointant l'ensemble de
 * zones actives dans cet état) : correction après chargement, choix des zones actives selon l'état courant.
 * EN: activation.c — zone activation lists (one entry per family state, each pointing to the set of zones
 * active in that state): fix-up after loading, choice of the active zones according to the current state.
 */
#include "ai_engine.h"

#define C_uwErmErrorActivationList 64         /* liste d'activation plus longue que la liste des états (supposé)
                                               * EN: activation list longer than the state list (assumed) */

void *CS_fn_hGetActivationList(ubiU8 ucType, HIE_tdstSuperObject *hCharacter);

/* Nouvelle entrée vide pour l'état uwState | EN: New empty entry for state uwState */
static tdstCsaNode *fn_hNewCsaNode(ubiU16 uwState, tdstCsaNode *hNext)
{
    tdstCsaNode *hNode = (tdstCsaNode *)HMU_fn_p_vMalloc(sizeof(tdstCsaNode), 0);

    hNode->hZoneSet = NULL;
    hNode->uwState = uwState;
    hNode->hNextBrother = hNext;
    return hNode;
}

/* Ajoute une entrée vide en fin de liste | EN: Appends an empty entry at the end of the list */
static void fn_vAppendCsaNode(tdstCsaList *hList, ubiU16 uwState)
{
    tdstCsaNode *hNode = (tdstCsaNode *)HMU_fn_p_vMalloc(sizeof(tdstCsaNode), 0);

    hNode->hZoneSet = NULL;
    hNode->uwState = uwState;
    hNode->hNextBrother = NULL;
    if (hList->hFirstElement == NULL)
        hList->hFirstElement = hNode;
    else
        hList->hLastElement->hNextBrother = hNode;
    hList->hLastElement = hNode;
    hList->lNumberOfElements++;
}

/* 0x1bd440 — complète la liste d'activation pour qu'elle ait une entrée par état (lNbStates) : entrées vides
 * ajoutées avant la première, dans les trous de numérotation et après la dernière ; une liste de la bonne longueur
 * est seulement renumérotée. Rend vrai si la liste n'avait pas la bonne longueur.
 * EN: completes the activation list so that it has one entry per state (lNbStates): empty entries
 * added before the first, in the numbering gaps and after the last; a list of the right length
 * is only renumbered. Returns true if the list did not have the right length. */
ubiS32 fn_bHadToCorrectActivationList(tdstCsaList *hList, ubiS32 lNbStates)
{
    ubiS32 bCorrected;

    if (hList->lNumberOfElements == lNbStates) {
        tdstCsaNode *hNode;
        ubiU32 ulI = 0;

        bCorrected = 0;
        for (hNode = hList->hFirstElement; hNode != NULL; hNode = hNode->hNextBrother, ulI++)
            if (hNode->uwState != (ubiU16)ulI)
                hNode->uwState = (ubiU16)ulI;
    } else {
        bCorrected = 1;
    }

    if (hList->lNumberOfElements == 0) {
        ubiU32 ulState;

        for (ulState = 0; (ubiU16)ulState < lNbStates; ulState++)
            fn_vAppendCsaNode(hList, (ubiU16)ulState);
    } else {
        tdstCsaNode *hFirst = hList->hFirstElement;
        tdstCsaNode *hPrevious;
        tdstCsaNode *hNext;
        ubiU32 ulState = hFirst->uwState;

        /* entrées des états qui précèdent la première | EN: entries of the states preceding the first */
        while ((ubiU16)ulState != 0) {
            tdstCsaNode *hNode;

            ulState--;
            hNode = fn_hNewCsaNode((ubiU16)ulState, NULL);
            hNode->hNextBrother = hList->hFirstElement;
            if (hList->hFirstElement == NULL)
                hList->hLastElement = hNode;
            hList->hFirstElement = hNode;
            hList->lNumberOfElements++;
        }

        /* trous entre deux entrées | EN: gaps between two entries */
        hPrevious = hFirst;
        for (hNext = hFirst->hNextBrother; hNext != NULL; hPrevious = hNext, hNext = hNext->hNextBrother) {
            ubiU16 uwEnd = hNext->uwState;

            for (ulState = (ubiU16)(hPrevious->uwState + 1); (ubiU16)ulState < uwEnd; ulState++) {
                tdstCsaNode *hNode = fn_hNewCsaNode((ubiU16)ulState, hNext);

                if (hNext == NULL)
                    hList->hLastElement = hNode;
                if (hPrevious == NULL)
                    hList->hFirstElement = hNode;
                else
                    hPrevious->hNextBrother = hNode;
                hPrevious = hNode;
                hList->lNumberOfElements++;
            }
        }

        /* entrées des états qui suivent la dernière | EN: entries of the states following the last */
        for (ulState = (ubiU16)(hList->hLastElement->uwState + 1); (ubiU16)ulState < lNbStates; ulState++)
            fn_vAppendCsaNode(hList, (ubiU16)ulState);
    }

    if (hList->lNumberOfElements > lNbStates) {
        Erm_fn_v_UpdateLastError(C_uwErmCallerEngineObject, GAM_g_ucModuleId, 0, C_uwErmErrorActivationList, -1,
                                 255, 255, NULL);
        Erm_fn_ClearLastError(0);
    }
    return bCorrected;
}

/* 0x181040 — corrige les quatre listes d'activation du personnage (erreur si l'une a dû l'être)
 * EN: fixes the character's four activation lists (error if any of them had to be) */
void fn_vCorrectAllActivationLists(tdstEngineObject *p_stObject)
{
    tdstCollSet *p_stCollSet = p_stObject->h_CollSet;
    ubiS32 lNbStates;
    ubiS32 bZdd = 0;
    ubiS32 bZde = 0;
    ubiS32 bZdm = 0;
    ubiS32 bZdr = 0;

    if (p_stCollSet == NULL)
        return;
    lNbStates = p_stObject->h_3dData->h_Family->lNbStates;
    if (p_stCollSet->hZddActivationList != NULL)
        bZdd = fn_bHadToCorrectActivationList((tdstCsaList *)p_stCollSet->hZddActivationList, lNbStates);
    if (p_stCollSet->hZdeActivationList != NULL)
        bZde = fn_bHadToCorrectActivationList((tdstCsaList *)p_stCollSet->hZdeActivationList, lNbStates);
    if (p_stCollSet->hZdmActivationList != NULL)
        bZdm = fn_bHadToCorrectActivationList((tdstCsaList *)p_stCollSet->hZdmActivationList, lNbStates);
    if (p_stCollSet->hZdrActivationList != NULL)
        bZdr = fn_bHadToCorrectActivationList((tdstCsaList *)p_stCollSet->hZdrActivationList, lNbStates);
    if (bZde != 0 || bZdd != 0 || bZdm != 0 || bZdr != 0) {
        Erm_fn_v_UpdateLastError(C_uwErmCallerEngineObject, GAM_g_ucModuleId, 0, C_uwErmErrorActivationList, -1,
                                 255, 255, NULL);
        Erm_fn_ClearLastError(0);
    }
}

/* Ensemble de zones de l'entrée wState de la liste d'activation du type (nul sans liste)
 * EN: Zone set of entry wState of the activation list of the type (null without a list) */
static void fn_vSetZoneSetOfState(ubiU8 ucType, HIE_tdstSuperObject *hCharacter, tdstCollSet *p_stCollSet,
                                  ubiS16 wState)
{
    tdstCsaList *hList = (tdstCsaList *)CS_fn_hGetActivationList(ucType, hCharacter);
    tdstCsaNode *hNode;
    ubiS16 wI;

    if (hList == NULL) {
        fn_vSetCurrentZoneSetOfType(ucType, p_stCollSet, NULL);
        return;
    }
    hNode = hList->hFirstElement;
    for (wI = 0; wI < wState; wI++)
        hNode = hNode->hNextBrother;
    fn_vSetCurrentZoneSetOfType(ucType, p_stCollSet, hNode->hZoneSet);
}

/* 0x1bd710 — zones actives selon l'état courant (rien pendant une animation intermédiaire)
 * EN: active zones according to the current state (nothing during an intermediate animation) */
void fn_vUpdateCurrentActivationForCharacter(HIE_tdstSuperObject *hCharacter)
{
    tdstEngineObject *p_stObject = M_hEngineObject(hCharacter);
    tdstCollSet *p_stCollSet = p_stObject->h_CollSet;
    tdst3dData *p_st3dData;
    tdstState *h_State;
    tdstState *h_Current;
    ubiS32 lState = 0;

    if (p_stCollSet == NULL)
        return;
    p_st3dData = p_stObject->h_3dData;
    h_Current = p_st3dData->h_CurrentState;
    if (h_Current->p_stAnim != NULL && h_Current->p_stAnim->bIsInterAnim == 1)
        return;
    for (h_State = p_st3dData->h_Family->hFirstState; h_State != h_Current && h_State != NULL;
         h_State = h_State->hNextBrother)
        lState++;
    fn_vSetZoneSetOfState(C_ucType_Zdd, hCharacter, p_stCollSet, (ubiS16)lState);
    fn_vSetZoneSetOfState(C_ucType_Zde, hCharacter, p_stCollSet, (ubiS16)lState);
    fn_vSetZoneSetOfState(C_ucType_Zdr, hCharacter, p_stCollSet, (ubiS16)lState);
    fn_vSetZoneSetOfState(C_ucType_Zdm, hCharacter, p_stCollSet, (ubiS16)lState);
}
