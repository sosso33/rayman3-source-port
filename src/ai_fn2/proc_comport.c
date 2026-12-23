/*
 * proc_comport.c — procédures de l'IA : changements de comportement, clavier, lumière d'un personnage,
 * canaux d'animation, sauvegarde, tables d'objets, opérations sur les listes.
 * EN: proc_comport.c — AI procedures: behavior changes, keyboard, a character's light, animation channels,
 * saving, object tables, operations on lists.
 */
#include "ai_fn2.h"

#define AI_C_eProcKeyboardOff 68
#define AI_C_eProcKeyboardOn 69
#define AI_C_eProcLightFirst 119              /* 119..129 */
#define AI_C_lLightNbProcs 11
#define AI_C_eProcChannelActivate 117
#define AI_C_eProcChannelDeactivate 118
#define AI_C_eProcSaveGame 116
#define AI_C_ucEngineModeSaveGame 2           /* mode du moteur : sauvegarde (supposé)
                                               * EN: engine mode: save (assumed) */
#define AI_C_ucProcedureReturnSaveGame 3
#define AI_C_eProcTakeChannel 113
#define AI_C_eProcTakeChannels 114            /* les n premiers canaux | EN: the first n channels */
#define AI_C_eProcReleaseChannel 115
#define AI_C_eProcReleaseAllChannels 238
#define AI_C_uwAllChannels 0xffff
#define AI_C_eProcExchangeObjects 108
#define AI_C_eProcReinitObjectsTable 109
#define AI_C_eProcSetObjectsTable 110
#define AI_C_eProcListUnion 40
#define AI_C_eProcListInter 41
#define AI_C_eProcListDiff 42
#define AI_C_eProcListAdd 43

/* 0x65a90 — change les comportements d'intelligence et de réflexe du super-objet courant
 * EN: changes the intelligence and reflex behaviors of the current superobject */
tdstNodeInterpret *fn_p_stChangeMyComportIntelligenceAndReflexProcedure(HIE_tdstSuperObject *hSO,
                                                                       tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 *p_lLoopDepth = &AI_g_lLoopDepth;
    AI_tdstMind *p_stMind = M_hEngineObject(hSO)->h_Brain->p_stMind;
    tdstComport *p_stIntellComport, *p_stReflexComport;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stIntellComport = (tdstComport *)stParam.uParam.pValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stReflexComport = (tdstComport *)stParam.uParam.pValue;
    if (p_stMind->p_stIntelligence->p_stCurrentComport != p_stIntellComport &&
        (ubiU8)fn_ucChangeComportIntell(p_stMind->p_stIntelligence, p_stIntellComport) != 0) {
        *p_lLoopDepth = 0;
        fn_vSetProcedureActionReturn(8);
    }
    if (p_stMind->p_stReflex->p_stCurrentComport != p_stReflexComport &&
        (ubiU8)fn_ucChangeComportIntell(p_stMind->p_stReflex, p_stReflexComport) != 0) {
        *p_lLoopDepth = 0;
        fn_vSetProcedureActionReturn(8);
    }
    return p_stNode;
}

/* 0x65bd0 — change le comportement de réflexe du super-objet courant
 * EN: changes the reflex behavior of the current superobject */
tdstNodeInterpret *fn_p_stChangeMyComportReflexProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    AI_tdstMind *p_stMind = M_hEngineObject(hSO)->h_Brain->p_stMind;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    fn_vInternalChangeComportProcedure(p_stMind->p_stReflex, (tdstComport *)stParam.uParam.pValue,
                                       p_stMind->bDoingIntel);
    return p_stNode;
}

/* 0x65cd0 — change le comportement d'intelligence du super-objet courant
 * EN: changes the intelligence behavior of the current superobject */
tdstNodeInterpret *fn_p_stChangeMyComportIntelligenceProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    AI_tdstMind *p_stMind = M_hEngineObject(hSO)->h_Brain->p_stMind;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    fn_vInternalChangeComportProcedure(p_stMind->p_stIntelligence, (tdstComport *)stParam.uParam.pValue,
                                       p_stMind->bDoingIntel == 0);
    return p_stNode;
}

/* 0x65de0 — change le comportement de réflexe d'un acteur (arguments : acteur, comportement)
 * EN: changes the reflex behavior of an actor (arguments: actor, behavior) */
tdstNodeInterpret *fn_p_stChangeComportReflexProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    HIE_tdstSuperObject *hActor;
    AI_tdstMind *p_stMind;
    ubiU8 bKeepGoing;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hActor = AI_fn_hGetParamSuperObject(&stParam);
    p_stMind = M_hEngineObject(hActor)->h_Brain->p_stMind;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    bKeepGoing = hActor != hSO || p_stMind->bDoingIntel != 0;
    fn_vInternalChangeComportProcedure(p_stMind->p_stReflex, (tdstComport *)stParam.uParam.pValue, bKeepGoing);
    return p_stNode;
}

/* 0x65f20 — change le comportement d'intelligence d'un acteur (arguments : acteur, comportement ; acteur nul :
 * second argument évalué seulement)
 * EN: changes the intelligence behavior of an actor (arguments: actor, behavior; null actor: second argument
 * only evaluated) */
tdstNodeInterpret *fn_p_stChangeComportIntelligenceProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    HIE_tdstSuperObject *hActor;
    AI_tdstMind *p_stMind;
    ubiU8 bKeepGoing;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (stParam.uParam.hSuperObject == NULL)
        return fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hActor = AI_fn_hGetParamSuperObject(&stParam);
    p_stMind = M_hEngineObject(hActor)->h_Brain->p_stMind;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    bKeepGoing = hActor != hSO || p_stMind->bDoingIntel == 0;
    fn_vInternalChangeComportProcedure(p_stMind->p_stIntelligence, (tdstComport *)stParam.uParam.pValue,
                                       bKeepGoing);
    return p_stNode;
}

/* 0x66250 — active (69) ou désactive (68) une entrée du clavier | EN: enables (69) or disables (68) a keyboard entry */
tdstNodeInterpret *fn_p_stKeyboardProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (eProcId == AI_C_eProcKeyboardOn)
        IPT_fn_vActivateEntryElement((IPT_tdstEntryElement_ *)stParam.uParam.pValue);
    else if (eProcId == AI_C_eProcKeyboardOff)
        IPT_fn_vDesactivateEntryElement((IPT_tdstEntryElement_ *)stParam.uParam.pValue);
    return p_stNode;
}

/* 0x66320 — lumière d'un acteur (119..129) : allumée, éteinte, couleur, distances, transparences, gyrophare,
 * pulsation, type ; sans lumière : arguments sautés
 * EN: light of an actor (119..129): on, off, color, distances, transparencies, rotating beacon, pulse, type;
 * without a light: arguments skipped */
tdstNodeInterpret *fn_p_stPersoLightProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    tdstEngineObject *p_stObject = hPerso->ulTypeOfLinkedObject == HIE_C_ulActor ? M_hEngineObject(hPerso) : NULL;
    void *p_stMSLight = p_stObject->h_MSLight;   /* (objet nul : lu à l'adresse 0x1c, comme l'original)
                                                  * EN: (null object: read at address 0x1c, like the original) */
    GEO_tdstColor stColor = {0, 0, 0, 0};
    MTH_tdxReal xA;
    ubiU8 bOn;

    if (p_stMSLight == NULL)
        return fn_p_stSwapNextParameter2(p_stNode);
    switch ((ubiU32)(eProcId - AI_C_eProcLightFirst)) {
    case 0:
        fn_vMSLightSetOnOff(p_stMSLight, 1);
        break;
    case 1:
        fn_vMSLightSetOnOff(p_stMSLight, 0);
        break;
    case 2:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vConvertParamToColor(&stParam, &stColor);
        fn_vMSLightSetColorRGBA(p_stMSLight, stColor.xR, stColor.xG, stColor.xB, stColor.xA);
        break;
    case 3:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        xA = AI_fn_xGetRealParam(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vMSLightSetNearFar(p_stMSLight, xA, AI_fn_xGetRealParam(&stParam));
        break;
    case 4:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vMSLightSetLittleAlpha(p_stMSLight, AI_fn_xGetRealParam(&stParam));
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vMSLightSetBigAlpha(p_stMSLight, AI_fn_xGetRealParam(&stParam));
        break;
    case 5:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        bOn = stParam.uParam.lValue != 0;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vMSLightSetGiroPhare(p_stMSLight, bOn, AI_fn_xGetRealParam(&stParam));
        break;
    case 6:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        bOn = stParam.uParam.lValue != 0;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        xA = AI_fn_xGetRealParam(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vMSLightSetPulse(p_stMSLight, bOn, xA, AI_fn_xGetRealParam(&stParam));
        break;
    case 7:
    case 8:
    case 9:
    case 10:
        fn_vMSLightSetTypeOfLight(p_stMSLight, (ubiS32)(eProcId - AI_C_eProcLightFirst) - 6);
        break;
    }
    return p_stNode;
}

/* 0x66b40 — active (117) ou désactive (118) un canal d'animation
 * EN: activates (117) or deactivates (118) an animation channel */
tdstNodeInterpret *fn_p_stChangeActivationChannelProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (eProcId == AI_C_eProcChannelActivate)
        fn_vActivateChannel(hPerso, (ubiU16)stParam.uParam.lValue, 1);
    else if (eProcId == AI_C_eProcChannelDeactivate)
        fn_vActivateChannel(hPerso, (ubiU16)stParam.uParam.lValue, 0);
    return p_stNode;
}

/* 0x66c60 — demande une sauvegarde (116) | EN: requests a save (116) */
tdstNodeInterpret *fn_p_stSaveGameProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    (void)hSO;
    if (p_stNode[-1].lParam == AI_C_eProcSaveGame) {
        fn_vChangeEngineMode(AI_C_ucEngineModeSaveGame);
        fn_vSetProcedureActionReturn(AI_C_ucProcedureReturnSaveGame);
    }
    return p_stNode;
}

/* 0x66d10 — prise de contrôle de canaux par l'IA : un canal (113), les n premiers (114), relâche d'un canal
 * (115) ou de tous (238, sans argument)
 * EN: AI takes control of channels: one channel (113), the first n (114), release of one channel (115) or of
 * all (238, no argument) */
tdstNodeInterpret *fn_p_stModuleControlProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    ubiS32 i;

    if (eProcId != AI_C_eProcReleaseAllChannels)
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    switch (eProcId) {
    case AI_C_eProcTakeChannels:
        for (i = stParam.uParam.lValue - 1; i >= 0; i--)
            fn_vTakeControlOfChannel(M_hEngineObject(hSO), (ubiU16)i, 1);
        break;
    case AI_C_eProcTakeChannel:
        fn_vTakeControlOfChannel(M_hEngineObject(hSO), (ubiU16)stParam.uParam.lValue, 1);
        break;
    case AI_C_eProcReleaseChannel:
        fn_vTakeControlOfChannel(M_hEngineObject(hSO), (ubiU16)stParam.uParam.lValue, 0);
        break;
    case AI_C_eProcReleaseAllChannels:
        fn_vTakeControlOfChannel(M_hEngineObject(hSO), AI_C_uwAllChannels, 0);
        break;
    }
    return p_stNode;
}

/* 0x67150 — tables d'objets : échange de deux objets (108), réinitialisation (109, avec arrêt des
 * morphings), table courante (110)
 * EN: object tables: swap of two objects (108), reset (109, with morphings stopped), current table (110) */
tdstNodeInterpret *fn_p_stLinkTableProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    ubiU8 ucFirst;
    void *p_stTable;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    switch (eProcId) {
    case AI_C_eProcExchangeObjects:
        ucFirst = (ubiU8)stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vExchangeTwoObjectsInCurrentObjectsTable(hSO, ucFirst, (ubiU16)stParam.uParam.lValue);
        break;
    case AI_C_eProcReinitObjectsTable:
        p_stTable = (void *)stParam.uParam.pValue;
        if (fn_d_hGetInitObjectsTable(p_stTable) != NULL) {
            fn_vReInitObjectTable(p_stTable);
            PLA_fn_vStopCurrentMorphAnim(hSO);
            MOR_fn_vRemoveMorph2(hSO);
        }
        break;
    case AI_C_eProcSetObjectsTable:
        M_hEngineObject(hSO)->h_3dData->h_CurrentObjectsTable = (void *)stParam.uParam.pValue;
        break;
    }
    return p_stNode;
}

/* 0x672b0 — opérations sur les listes : ajout (43 : liste 1 += liste 2), union (40), intersection (41),
 * différence (42) dans une troisième liste
 * EN: operations on lists: add (43: list 1 += list 2), union (40), intersection (41), difference (42) into a
 * third list */
tdstNodeInterpret *fn_p_stListEnsembleProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstList *p_stA, *p_stB, *p_stC;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stA = (tdstList *)stParam.uParam.pValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stB = (tdstList *)stParam.uParam.pValue;
    if (eProcId == AI_C_eProcListAdd) {
        fn_vAddList(p_stA, p_stB);
        return p_stNode;
    }
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stC = (tdstList *)stParam.uParam.pValue;
    switch (eProcId) {
    case AI_C_eProcListUnion:
        fn_vUnionList(p_stA, p_stB, p_stC);
        break;
    case AI_C_eProcListInter:
        fn_vInterList(p_stA, p_stB, p_stC);
        break;
    case AI_C_eProcListDiff:
        fn_vDiffList(p_stA, p_stB, p_stC);
        break;
    }
    return p_stNode;
}

/* 0x67e00 — famille des données 3D | EN: 3D data family */
void *fn_h3dDataGetFamily(tdst3dData *p_st3dData)
{
    return p_st3dData->h_Family;
}
