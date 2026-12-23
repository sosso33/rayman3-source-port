/*
 * proc_morph.c — procédures et condition de l'IA pour le morphing (passage d'un objet à un autre) d'un
 * canal d'animation, à une ou plusieurs cibles.
 * EN: proc_morph.c — AI procedures and condition for morphing (transition from one object to another) of an
 * animation channel, to one or several targets.
 */
#include "ai_fn2.h"

#define AI_C_lMaxMorphTargets 10
#define AI_C_xPercentToUnit 0.01f
#define AI_C_xPercent 100.0f
#define AI_C_uwErmMorphModule 67              /* paramètres de l'erreur Erm signalée en cas d'échec (supposés)
                                               * EN: parameters of the Erm error reported on failure (assumed) */
#define AI_C_uwErmMorphError 77
#define AI_C_eProcStopMorph 234               /* un canal | EN: one channel */
#define AI_C_eProcStopAllMorphs 235           /* tous les canaux en morphing | EN: all channels being morphed */

/* Échec d'un morphing : erreur signalée au gestionnaire Erm puis effacée
 * EN: Failure of a morphing: error reported to the Erm manager then cleared */
static void fn_vMorphError(char *szMessage)
{
    Erm_fn_v_UpdateLastError(AI_C_uwErmMorphModule, AI_g_ucErmModuleId, 0, AI_C_uwErmMorphError, -1, 255, 0,
                             szMessage);
    Erm_fn_ClearLastError(0);
}

/* Nombre d'éléments de la variable tableau n° ucDsgVar (octet +4 de la variable), au plus 10
 * EN: Number of elements of array variable no. ucDsgVar (byte +4 of the variable), at most 10 */
static ubiU8 fn_ucGetArraySize(AI_tdstMind *p_stMind, ubiU8 ucDsgVar)
{
    ubiU8 ucNb = ((ubiU8 *)p_stMind->p_stDsgMem->p_cDsgMemBuffer +
                  AI_fn_p_stGetDsgVarInfo(p_stMind->p_stDsgMem, ucDsgVar)->ulOffsetInDsgMem)[4];

    return ucNb > AI_C_lMaxMorphTargets ? AI_C_lMaxMorphTargets : ucNb;
}

/* 0x6c770 — morphing vers plusieurs cibles (arguments : canal, tableau des cibles, tableau des taux en
 * pour cent, durée)
 * EN: morphing toward several targets (arguments: channel, array of targets, array of rates in percent,
 * duration) */
tdstNodeInterpret *fn_p_stMorphingMT(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stChannel = {{0}, 0};
    tdstGetSetParam stDuration = {{0}, 0};
    tdstGetSetParam stValue = {{0}, 0};
    HIE_tdstSuperObject *hPersoA, *hPersoB;
    AI_tdstMind *p_stMindA, *p_stMindB;
    ubiU8 ucDsgVarA, ucDsgVarB, ucNb, k;
    ubiS16 a_wTargets[AI_C_lMaxMorphTargets] = {0};
    MTH_tdxReal a_xRates[AI_C_lMaxMorphTargets] = {0};
    ubiS16 wChannel, wDuration;

    (void)AI_fn_hGetProcedurePerso(hSO, p_stNode[-1].lParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stChannel);
    p_stNode = AI_fn_p_stGetDsgVarRefPerso(hSO, p_stNode, &hPersoA);
    ucDsgVarA = (ubiU8)p_stNode->lParam;
    p_stMindA = M_hEngineObject(hPersoA)->h_Brain->p_stMind;
    p_stNode = AI_fn_p_stGetDsgVarRefPerso(hSO, p_stNode + 1, &hPersoB);
    ucDsgVarB = (ubiU8)p_stNode->lParam;
    p_stMindB = M_hEngineObject(hPersoB)->h_Brain->p_stMind;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode + 1, &stDuration);
    wChannel = (ubiS16)(stChannel.uParam.lValue - 1);
    wDuration = (ubiS16)stDuration.uParam.lValue;
    ucNb = fn_ucGetArraySize(p_stMindA, ucDsgVarA);
    for (k = 0; k < ucNb; k++) {
        if ((ubiU8)fn_ucGetDsgVar(ucDsgVarA, k, p_stMindA, &stValue) == 1)
            a_wTargets[k] = (ubiS16)(stValue.uParam.lValue - 1);
        if ((ubiU8)fn_ucGetDsgVar(ucDsgVarB, k, p_stMindB, &stValue) == 1)
            a_xRates[k] = AI_C_xPercentToUnit * (MTH_tdxReal)stValue.uParam.lValue;
    }
    if ((ubiS16)MOR_fn_xMorphing(hSO, wChannel, a_wTargets, ucNb, a_xRates, wDuration, 2) == -1)
        fn_vMorphError("Morphing requires objects with the same number of points");
    return p_stNode;
}

/* 0x6ca30 — morphing vers une cible (arguments : canal, cible, taux en pour cent, durée) ; le morphing en
 * cours est arrêté si le personnage est trop loin (supposé)
 * EN: morphing toward one target (arguments: channel, target, rate in percent, duration); the current morphing
 * is stopped if the character is too far (assumed) */
tdstNodeInterpret *fn_p_stMorphing(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stA = {{0}, 0}, stB = {{0}, 0}, stC = {{0}, 0}, stD = {{0}, 0};
    ubiS16 wTarget, wChannel, wDuration;
    MTH_tdxReal xRate;

    (void)AI_fn_hGetProcedurePerso(hSO, p_stNode[-1].lParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stA);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stB);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stC);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stD);
    wTarget = (ubiS16)((ubiS16)stB.uParam.lValue - 1);
    xRate = (MTH_tdxReal)stC.uParam.lValue / AI_C_xPercent;
    wChannel = (ubiS16)stA.uParam.lValue;
    wDuration = (ubiS16)stD.uParam.lValue;
    if ((ubiU8)PLA_bCheckDistForMorph(hSO) == 0)
        MOR_fn_xStopMorph(hSO, wDuration);
    if ((ubiS16)MOR_fn_xMorphing(hSO, (ubiS16)(wChannel - 1), &wTarget, 1, &xRate, wDuration, 2) == -1)
        fn_vMorphError("Morphing requires two objects with the same number of points");
    return p_stNode;
}

/* 0x6cc00 — condition : le canal (argument) est-il en morphing ?
 * EN: condition: is the channel (argument) being morphed? */
tdstNodeInterpret *fn_p_stIsMorphing(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    tdstGetSetParam stParam = {{0}, 0};
    HIE_tdstSuperObject *hPerso = NULL;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetConditionUltraOperator(p_stNode[-1].lParam), hSO, &hPerso);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    *p_lResult = (ubiU8)MOR_fn_bIsChannelMorphed(hSO, (ubiS16)stParam.uParam.lValue);
    return p_stNode;
}

/* 0x6cce0 — arrête le morphing d'un canal (234) ou de tous ceux en cours (235)
 * EN: stops the morphing of one channel (234) or of all those in progress (235) */
tdstNodeInterpret *fn_p_stStopMorph(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstMorphElement *p_stChannel, *p_stNext;

    (void)AI_fn_hGetProcedurePerso(hSO, eProcId);
    if (eProcId == AI_C_eProcStopMorph) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        MOR_fn_xStopMorph(hSO, (ubiS16)stParam.uParam.lValue);
    } else if (eProcId == AI_C_eProcStopAllMorphs) {
        /* le suivant est lu avant l'arrêt (qui peut retirer l'élément de la liste)
         * EN: the next one is read before the stop (which can remove the element from the list) */
        p_stChannel = M_hEngineObject(hSO)->h_3dData->hMorphChannelList->hFirstElement;
        p_stNext = p_stChannel != NULL ? p_stChannel->hNextBrother : NULL;
        while (p_stChannel != NULL) {
            MOR_fn_xStopMorph(hSO, (ubiS16)p_stChannel->uwChannel);
            p_stChannel = p_stNext;
            p_stNext = p_stNext != NULL ? p_stNext->hNextBrother : NULL;
        }
    }
    return p_stNode;
}

/* 0x6ce30 — prépare un morphing à plusieurs cibles (arguments : canal, tableau des cibles, tableau des taux,
 * durée, mode, valeur). Les deux tableaux sont lus avec le « mind » du second personnage (sic).
 * EN: prepares a morphing with several targets (arguments: channel, array of targets, array of rates, duration,
 * mode, value). Both arrays are read with the "mind" of the second character (sic). */
tdstNodeInterpret *fn_p_stPrepareMorphMT(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stChannel = {{0}, 0}, stB = {{0}, 0}, stC = {{0}, 0}, stD = {{0}, 0};
    tdstGetSetParam stValue = {{0}, 0};
    HIE_tdstSuperObject *hPersoA, *hPersoB;
    AI_tdstMind *p_stMind;
    ubiU8 ucDsgVarA, ucDsgVarB, ucNb;
    ubiS16 a_wTargets[AI_C_lMaxMorphTargets] = {0};
    MTH_tdxReal a_xStart[AI_C_lMaxMorphTargets] = {0};
    MTH_tdxReal a_xRates[AI_C_lMaxMorphTargets] = {0};
    ubiS16 k;

    (void)AI_fn_hGetProcedurePerso(hSO, p_stNode[-1].lParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stChannel);
    p_stNode = AI_fn_p_stGetDsgVarRefPerso(hSO, p_stNode, &hPersoA);
    ucDsgVarA = (ubiU8)p_stNode->lParam;
    p_stNode = AI_fn_p_stGetDsgVarRefPerso(hSO, p_stNode + 1, &hPersoB);
    ucDsgVarB = (ubiU8)p_stNode->lParam;
    p_stMind = M_hEngineObject(hPersoB)->h_Brain->p_stMind;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode + 1, &stB);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stC);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stD);
    ucNb = fn_ucGetArraySize(p_stMind, ucDsgVarA);
    for (k = 0; k < ucNb; k++) {
        a_xStart[k] = 0.0f;
        if ((ubiU8)fn_ucGetDsgVar(ucDsgVarA, (ubiU8)k, p_stMind, &stValue) == 1)
            a_wTargets[k] = (ubiS16)stValue.uParam.lValue;
        if ((ubiU8)fn_ucGetDsgVar(ucDsgVarB, (ubiU8)k, p_stMind, &stValue) == 1)
            a_xRates[k] = AI_C_xPercentToUnit * (MTH_tdxReal)stValue.uParam.lValue;
    }
    if ((ubiS16)MOR_fn_xPrepareMorph(hSO, (ubiS16)stChannel.uParam.lValue, a_wTargets, ucNb, stB.uParam.lValue,
                                     a_xStart, a_xRates, (ubiU8)stC.uParam.lValue,
                                     (ubiS16)stD.uParam.lValue) == -1)
        fn_vMorphError("Multi target Morphing failed");
    return p_stNode;
}

/* 0x6d120 — prépare un morphing vers une cible (arguments : canal, cible, durée, mode, valeur)
 * EN: prepares a morphing toward one target (arguments: channel, target, duration, mode, value) */
tdstNodeInterpret *fn_p_stPrepareMorph(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stA = {{0}, 0}, stB = {{0}, 0}, stC = {{0}, 0}, stD = {{0}, 0}, stE = {{0}, 0};
    ubiS16 wTarget;
    MTH_tdxReal xStart = 0.0f, xRate = 1.0f;

    (void)AI_fn_hGetProcedurePerso(hSO, p_stNode[-1].lParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stA);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stB);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stC);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stD);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stE);
    wTarget = (ubiS16)stB.uParam.lValue;
    if ((ubiS16)MOR_fn_xPrepareMorph(hSO, (ubiS16)stA.uParam.lValue, &wTarget, 1, stC.uParam.lValue, &xStart, &xRate,
                                     (ubiU8)stD.uParam.lValue, (ubiS16)stE.uParam.lValue) == -1)
        fn_vMorphError("Morphing requires two objects with the same number of points");
    return p_stNode;
}
