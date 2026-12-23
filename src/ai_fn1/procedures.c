/*
 * procedures.c — méta-actions (actions bloquantes des scripts) et procédures de l'IA : son.
 * Une procédure fn_p_stXxx(hSO, p_stNode) rend le nœud qui suit ses arguments.
 * EN: procedures.c — AI meta-actions (blocking script actions) and procedures: sound.
 * A procedure fn_p_stXxx(hSO, p_stNode) returns the node that follows its arguments.
 */
#include "ai_fn1.h"

#define M_ProcId(p_stNode) ((p_stNode)[-1].lParam)

/* Résultats d'une méta-action (supposés) | EN: Results of a meta-action (assumed) */
#define AI_C_ucMetaActionContinue 1
#define AI_C_ucMetaActionEnd 4

extern AI_tdstFunctionTableEntry AI_g_a_stProcedureTable[];
extern AI_tdstMetaActionEntry AI_g_a_stMetaActionTable[];
extern ubiS32 SND_g_lObjectTypeAmbiance;
extern ubiS32 GAM_g_lSoundLineVoice;
extern ubiS32 GAM_g_lSoundLineSound;
extern ubiS32 GAM_g_lSoundLineMusic;
extern ubiS32 GAM_g_lSoundLineAmbiance;
extern ubiS32 GAM_g_lSoundLineMenu;

/* Valeur réelle d'un paramètre : un entier est converti | EN: Float value of a parameter: an integer is converted */
static MTH_tdxReal fn_xGetParamAsReal(tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        return p_stParam->uParam.xValue;
    return (MTH_tdxReal)p_stParam->uParam.lValue;
}

/* 0x4b8f0 — attente figée : jusqu'à l'instant rangé dans le paramètre 0 de l'action
 * EN: frozen wait: until the instant stored in parameter 0 of the action */
ubiU8 fn_ucFrozenWait(HIE_tdstSuperObject *hSO)
{
    ubiS32 lEnd = fn_lGetActionParamlValue(0, hSO);

    return GAM_g_stEngineStructure.ulCurrentTimerCount < (ubiU32)lEnd ? AI_C_ucMetaActionContinue
                                                                       : AI_C_ucMetaActionEnd;
}

/* 0x4b970 — début de l'attente figée : le paramètre 0 (durée) devient l'instant de fin
 * EN: start of the frozen wait: parameter 0 (duration) becomes the end instant */
tdstNodeInterpret *fn_p_stFrozenWaitInit(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstNodeInterpret *p_stNext = fn_p_stDefaultActionInit(hSO, p_stNode);
    ubiS32 lDuration = fn_lGetActionParamlValue(0, hSO);

    fn_vSetActionParamlValue(0, hSO, GAM_g_stEngineStructure.ulCurrentTimerCount + lDuration);
    return p_stNext;
}

/* 0x4ba30 */
ubiU8 fn_ucWaitEndOfAnim(HIE_tdstSuperObject *hSO)
{
    return PLA_fn_bTestIfEndOfAnim(hSO) == 0 ? AI_C_ucMetaActionContinue : AI_C_ucMetaActionEnd;
}

/* 0x4baa0 */
ubiU8 fn_ucWaitEndOfAction(HIE_tdstSuperObject *hSO)
{
    return PLA_fn_bTestIfEndOfAction(hSO) == 0 ? AI_C_ucMetaActionContinue : AI_C_ucMetaActionEnd;
}

/* 0x4bb20 — exécution d'une action : finie si l'état n'a pas pu être posé (paramètre 0 nul), si l'action
 * courante n'est plus celle demandée (paramètre 1), ou à la fin de l'action
 * EN: execution of an action: finished if the state could not be set (parameter 0 zero), if the current
 * action is no longer the requested one (parameter 1), or at the end of the action */
ubiU8 fn_ucExecuteAction(HIE_tdstSuperObject *hSO)
{
    void *hState = fn_xGetActionParamStateValue(1, hSO);

    if (fn_lGetActionParamlValue(0, hSO) == 0)
        return AI_C_ucMetaActionEnd;
    if (PLA_fn_bTestCurrentAction(hSO, hState) == 0)
        return AI_C_ucMetaActionEnd;
    return PLA_fn_bTestIfEndOfAction(hSO) == 0 ? AI_C_ucMetaActionContinue : AI_C_ucMetaActionEnd;
}

/* 0x4bbf0 — début de l'exécution d'une action (1 ; 2 : avec le paramètre 1 de l'action) : l'état du paramètre 0
 * est posé, le succès rangé dans le paramètre 0, l'état dans le paramètre 1
 * EN: start of the execution of an action (1; 2: with parameter 1 of the action): the state of parameter 0
 * is set, success stored in parameter 0, the state in parameter 1 */
tdstNodeInterpret *fn_p_stExecuteActionInit(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eMetaActionId = p_stNode[-1].lParam;
    tdstNodeInterpret *p_stNext = fn_p_stDefaultActionInit(hSO, p_stNode);
    void *hState = fn_xGetActionParamStateValue(0, hSO);
    ubiU8 bSet;

    M_hEngineObject(hSO)->h_3dData->h_FirstStateOfAction = NULL;
    if (eMetaActionId == 1) {
        bSet = PLA_fn_bSetNewState(hSO, hState, 0, 0, 0, 0, 0.0f, 0);
        fn_vSetActionParamlValue(0, hSO, bSet);
    } else if (eMetaActionId == 2) {
        bSet = PLA_fn_bSetNewState(hSO, hState, 0, 0, 0, fn_lGetActionParamlValue(1, hSO), 0.0f, 0);
        fn_vSetActionParamlValue(0, hSO, bSet);
    }
    fn_vSetActionParamStateValue(1, hSO, hState);
    return p_stNext;
}

/* 0x4bdd0 */
void *fn_p_fn_pGetMetaActionFunctionPtr(ubiS32 eMetaActionId)
{
    return AI_g_a_stMetaActionTable[eMetaActionId].p_fnFunction;
}

/* 0x4be30 */
void *fn_p_fn_pGetMetaActionInitFunctionPtr(ubiS32 eMetaActionId)
{
    return AI_g_a_stMetaActionTable[eMetaActionId].p_fnInit;
}

/* 0x4be90 */
char *szGetMetaActionTypeInParamFromId(ubiS32 eMetaActionId)
{
    return AI_g_a_stMetaActionTable[eMetaActionId].szTypeInParam;
}

/* 0x4bf70 — réverbération PS2 (814) : sans objet ici, les arguments sont évalués
 * EN: PS2 reverb (814): not applicable here, the arguments are evaluated */
tdstNodeInterpret *fn_p_stSoundProcedurePS2SetReverbOn(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = M_ProcId(p_stNode);
    tdstGetSetParam stParam;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (eProcId != 814)
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownProcedureId, NULL);
    return p_stNode;
}

/* 0x4c050 — changement de réverbération PS2 (813) : sans objet ici, les arguments sont évalués
 * EN: PS2 reverb change (813): not applicable here, the arguments are evaluated */
tdstNodeInterpret *fn_p_stSoundProcedurePS2ChangeReverb(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = M_ProcId(p_stNode);
    tdstGetSetParam stParam;
    ubiS32 i;

    for (i = 0; i < 5; i++)
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (eProcId != 813)
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownProcedureId, NULL);
    return p_stNode;
}

/* 0x4d620 — « ultra-opérateur » de la procédure | EN: "ultra-operator" of the procedure */
ubiU8 fn_ucGetProcedureUltraOperator(ubiS32 eProcId)
{
    return AI_g_a_stProcedureTable[eProcId].ucFlags;
}

/* 0x4c260 — canal des lèvres : libère le canal donné (777) ou celui de la famille du perso (778, sauf -1)
 * EN: lip channel: releases the given channel (777) or that of the character's family (778, unless -1) */
tdstNodeInterpret *fn_p_stLipsChannelControl(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = M_ProcId(p_stNode);
    tdstGetSetParam stParam = {{0}, 0};
    HIE_tdstSuperObject *hPerso;
    ubiS32 lChannel;

    fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcId), hSO, &hPerso);
    switch (eProcId) {
    case 777:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vLooseControlOfLipChannel(M_hEngineObject(hPerso), (ubiU16)stParam.uParam.lValue);
        break;
    case 778:
        lChannel = M_hEngineObject(hPerso)->h_3dData->h_Family->lLipsChannel;
        if (lChannel != -1)
            fn_vLooseControlOfLipChannel(M_hEngineObject(hPerso), (ubiU16)lChannel);
        break;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownFunctionId, NULL);
        break;
    }
    return p_stNode;
}

/* 0x4c3b0 — mémorise le dernier événement sonore d'ambiance dans l'emplacement donné (810), ou le rejoue
 * (811)
 * EN: memorizes the last ambience sound event in the given slot (810), or replays it
 * (811) */
tdstNodeInterpret *fn_p_stSaveCurrentSoundRequest(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = M_ProcId(p_stNode);
    tdstGetSetParam stParam;
    ubiS32 lSlot;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lSlot = stParam.uParam.lValue;
    switch (eProcId) {
    case 810:
        GAM_fn_vSaveBlockEventSlotMemory(SND_fn_pstGetLastEventForObjectTypeSound(SND_g_lObjectTypeAmbiance), lSlot);
        break;
    case 811:
        SND_fn_s32SendRequestSemaphoreSound(-3, -1, -1, SND_g_lObjectTypeAmbiance,
                                            GAM_p_stGetBlockEventSlotMemory(lSlot), 0, NULL);
        break;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownProcedureId, NULL);
        break;
    }
    return p_stNode;
}

/* 0x4c4d0 — distances d'atténuation (saturation, fond ; réels convertis en virgule fixe 16.16) : du son du perso
 * (808) ou par défaut (809)
 * EN: attenuation distances (saturation, background; floats converted to 16.16 fixed point): of the character's
 * sound (808) or the default ones (809) */
tdstNodeInterpret *fn_p_stSetRollOffDistances(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = M_ProcId(p_stNode);
    tdstGetSetParam stParam;
    AI_tdstRollOffParam stRollOff;
    HIE_tdstSuperObject *hPerso;
    MTH_tdxReal xSaturation, xBackGround;
    void *p_stMSSound;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xSaturation = fn_xGetParamAsReal(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xBackGround = fn_xGetParamAsReal(&stParam);
    stRollOff.lSaturationDistance = R3_FloatToS32(65536.0f * xSaturation);
    stRollOff.lBackGroundDistance = R3_FloatToS32(65536.0f * xBackGround);
    switch (eProcId) {
    case 808:
        fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcId), hSO, &hPerso);
        p_stMSSound = M_hEngineObject(hPerso)->h_MSSound;
        if (p_stMSSound != NULL) {
            fn_vMSSoundSetSaturationDistance(p_stMSSound, stRollOff.lSaturationDistance);
            fn_vMSSoundSetBackGroundDistance(p_stMSSound, stRollOff.lBackGroundDistance);
        }
        break;
    case 809:
        SND_fn_vSetDefaultRollOff(&stRollOff);
        break;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownFunctionId, NULL);
        break;
    }
    return p_stNode;
}

/* 0x4c8a0 — volume des options : bruitages (783), voix (784), musique (785), ambiance (786), menus (787)
 * EN: option volume: sound effects (783), voices (784), music (785), ambience (786), menus (787) */
tdstNodeInterpret *fn_p_stSoundProcedureSetVolume(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = M_ProcId(p_stNode);
    tdstGetSetParam stParam;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    switch (eProcId) {
    case 783: GAM_fn_vSetVolumeSound(stParam.uParam.lValue); break;
    case 784: GAM_fn_vSetVolumeVoice(stParam.uParam.lValue); break;
    case 785: GAM_fn_vSetVolumeMusic(stParam.uParam.lValue); break;
    case 786: GAM_fn_vSetVolumeAmbiance(stParam.uParam.lValue); break;
    case 787: GAM_fn_vSetVolumeMenu(stParam.uParam.lValue); break;
    default: fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownFunctionId, NULL); break;
    }
    return p_stNode;
}

/* 0x4c9c0 — volume d'une ligne de son : bruitages (788), voix (789), musique (790), ambiance (791),
 * menus (792), sinon ligne -1
 * EN: volume of a sound line: sound effects (788), voices (789), music (790), ambience (791),
 * menus (792), otherwise line -1 */
tdstNodeInterpret *fn_p_stSoundProcedureChangeVolume(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = M_ProcId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    tdstGetSetParam stParam;
    ubiS32 lLine;

    fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcId), hSO, &hPerso);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    switch (eProcId) {
    case 788: lLine = GAM_g_lSoundLineSound; break;
    case 789: lLine = GAM_g_lSoundLineVoice; break;
    case 790: lLine = GAM_g_lSoundLineMusic; break;
    case 791: lLine = GAM_g_lSoundLineAmbiance; break;
    case 792: lLine = GAM_g_lSoundLineMenu; break;
    default: lLine = -1; break;
    }
    SND_fn_vSetVolumeLineSound(lLine, stParam.uParam.lValue);
    return p_stNode;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
extern char r3n_fn_p_stCamCineInit[] __asm__(R3_ASM_NAME("fn_p_stCamCineInit"));
extern char r3n_fn_p_stDefaultActionInit[] __asm__(R3_ASM_NAME("fn_p_stDefaultActionInit"));
extern char r3n_fn_p_stExecuteActionInit[] __asm__(R3_ASM_NAME("fn_p_stExecuteActionInit"));
extern char r3n_fn_p_stFrozenWaitInit[] __asm__(R3_ASM_NAME("fn_p_stFrozenWaitInit"));
extern char r3n_fn_ucCamCineMoveAToBTgtAC[] __asm__(R3_ASM_NAME("fn_ucCamCineMoveAToBTgtAC"));
extern char r3n_fn_ucCamCineMoveAToBTgtC[] __asm__(R3_ASM_NAME("fn_ucCamCineMoveAToBTgtC"));
extern char r3n_fn_ucCamCinePosAMoveTgtBToC[] __asm__(R3_ASM_NAME("fn_ucCamCinePosAMoveTgtBToC"));
extern char r3n_fn_ucCamCinePosATgtB[] __asm__(R3_ASM_NAME("fn_ucCamCinePosATgtB"));
extern char r3n_fn_ucCamCinePosATgtBTurnPosH[] __asm__(R3_ASM_NAME("fn_ucCamCinePosATgtBTurnPosH"));
extern char r3n_fn_ucExecuteAction[] __asm__(R3_ASM_NAME("fn_ucExecuteAction"));
extern char r3n_fn_ucFrozenWait[] __asm__(R3_ASM_NAME("fn_ucFrozenWait"));
extern char r3n_fn_ucWaitEndOfAction[] __asm__(R3_ASM_NAME("fn_ucWaitEndOfAction"));
extern char r3n_fn_ucWaitEndOfAnim[] __asm__(R3_ASM_NAME("fn_ucWaitEndOfAnim"));
AI_tdstMetaActionEntry AI_g_a_stMetaActionTable[10] = {{(void *)r3n_fn_p_stFrozenWaitInit, (void *)r3n_fn_ucFrozenWait, {76, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}}, {(void *)r3n_fn_p_stExecuteActionInit, (void *)r3n_fn_ucExecuteAction, {65, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}}, {(void *)r3n_fn_p_stExecuteActionInit, (void *)r3n_fn_ucExecuteAction, {65, 76, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}}, {(void *)r3n_fn_p_stDefaultActionInit, (void *)r3n_fn_ucWaitEndOfAction}, {(void *)r3n_fn_p_stDefaultActionInit, (void *)r3n_fn_ucWaitEndOfAnim}, {(void *)r3n_fn_p_stCamCineInit, (void *)r3n_fn_ucCamCineMoveAToBTgtC, {86, 86, 86, 76, 76, 76, 0, 0, 0, 0, 0, 0}}, {(void *)r3n_fn_p_stCamCineInit, (void *)r3n_fn_ucCamCineMoveAToBTgtAC, {86, 86, 86, 76, 76, 76, 0, 0, 0, 0, 0, 0}}, {(void *)r3n_fn_p_stCamCineInit, (void *)r3n_fn_ucCamCinePosATgtB, {86, 86, 76, 76, 0, 0, 0, 0, 0, 0, 0, 0}}, {(void *)r3n_fn_p_stCamCineInit, (void *)r3n_fn_ucCamCinePosAMoveTgtBToC, {86, 86, 86, 76, 76, 76, 0, 0, 0, 0, 0, 0}}, {(void *)r3n_fn_p_stCamCineInit, (void *)r3n_fn_ucCamCinePosATgtBTurnPosH, {86, 86, 88, 76, 76, 76, 0, 0, 0, 0, 0, 0}}};   /* données+0xccf8 */
#endif /* R3_NATIVE */
