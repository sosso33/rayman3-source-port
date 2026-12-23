/*
 * ai.c — module AI : interprète des arbres de comportement. Globales : src/ai/globals.tsv.
 * EN: ai.c — AI module: behavior tree interpreter. Globals: src/ai/globals.tsv.
 */
#include "ai.h"

extern AI_tdstFunctionTableEntry AI_g_a_stConditionTable[];
extern AI_tdstFunctionTableEntry AI_g_a_stFunctionTable[];
extern AI_tdstFunctionTableEntry AI_g_a_stProcedureTable[];
extern AI_tdfnEvalNode AI_g_a_fnOperatorTable[];
extern AI_tdfnEvalNode AI_g_a_fnEvalNode[];
extern ubiU8 AI_g_ucProcedureResult;

/* 0x381e0 */
void *fn_p_fn_pGetConditionFunctionPtr(ubiS32 eCondId)
{
    return AI_g_a_stConditionTable[eCondId].p_fnFunction;
}

/* 0x38910 */
void *fn_p_fn_pGetFunctionFunctionPtr(ubiS32 eFuncId)
{
    return AI_g_a_stFunctionTable[eFuncId].p_fnFunction;
}

/* 0x4d5c0 */
void *fn_p_fn_pGetProcedureFunctionPtr(ubiS32 eProcedureId)
{
    return AI_g_a_stProcedureTable[eProcedureId].p_fnFunction;
}

/* 0x693b0 */
void *fn_p_fn_pGetOperatorFunctionPtr(ubiS32 eOperatorId)
{
    return (void *)AI_g_a_fnOperatorTable[eOperatorId];
}

/* 0x74eb0 — évalue le nœud selon son type ; rend le nœud qui suit l'expression évaluée
 * EN: evaluates the node according to its type; returns the node that follows the evaluated expression */
#ifdef R3_NATIVE
/* Natif : entrée de table encore nulle (fonction du jeu non écrite) : signalée une fois par (genre, identifiant),
 * puis ses arguments sont sautés (nœuds plus profonds) ; le résultat vaut 0.
 * EN: Native: table entry still null (game function not written): reported once per (kind, identifier),
 * then its arguments are skipped (deeper nodes); the result is 0. */
void *R3N_fn_pvMissingAIEntry(const char *szKind, ubiS32 lId);
static tdstNodeInterpret *AI_fn_p_stSkipMissing(const char *szKind, tdstNodeInterpret *p_stNode,
                                                tdstGetSetParam *p_stParam)
{
    tdstNodeInterpret *p_stNext = p_stNode + 1;

    R3N_fn_pvMissingAIEntry(szKind, p_stNode->lParam);
    while (p_stNext->ucDepth > p_stNode->ucDepth)
        p_stNext++;
    if (p_stParam != NULL) {
        p_stParam->uParam.lValue = 0;
        p_stParam->eType = AI_C_eGetSetTypeInteger;
    }
    return p_stNext;
}
#define AI_M_NATIVE_MISSING(p_fn, szKind) \
    if ((void *)(p_fn) == NULL) \
        return AI_fn_p_stSkipMissing(szKind, p_stNode, p_stParam)
#else
#define AI_M_NATIVE_MISSING(p_fn, szKind)
#endif

tdstNodeInterpret *fn_p_stEvalTree(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    return AI_g_a_fnEvalNode[p_stNode->ucType](hSO, p_stNode, p_stParam);
}

/* 0x755e0 — condition : ses arguments suivent le nœud ; résultat booléen
 * EN: condition: its arguments follow the node; boolean result */
tdstNodeInterpret *fn_p_stEvalCondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                        tdstGetSetParam *p_stParam)
{
    ubiS32 lResult = 0;
    AI_tdfnCondition p_fnCondition = (AI_tdfnCondition)fn_p_fn_pGetConditionFunctionPtr(p_stNode->lParam);
    tdstNodeInterpret *p_stNext;

    AI_M_NATIVE_MISSING(p_fnCondition, "condition");
    p_stNext = p_fnCondition(hSO, p_stNode + 1, &lResult);

    p_stParam->uParam.lValue = lResult != 0;
    p_stParam->eType = AI_C_eGetSetTypeBoolean;
    return p_stNext;
}

/* 0x75440 */
tdstNodeInterpret *fn_p_stEvalOperator(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                       tdstGetSetParam *p_stParam)
{
    AI_tdfnEvalNode p_fnOperator = (AI_tdfnEvalNode)fn_p_fn_pGetOperatorFunctionPtr(p_stNode->lParam);
    AI_M_NATIVE_MISSING(p_fnOperator, "opérateur");
    return p_fnOperator(hSO, p_stNode + 1, p_stParam);
}

/* 0x75510 */
tdstNodeInterpret *fn_p_stEvalFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                       tdstGetSetParam *p_stParam)
{
    AI_tdfnEvalNode p_fnFunction = (AI_tdfnEvalNode)fn_p_fn_pGetFunctionFunctionPtr(p_stNode->lParam);
    AI_M_NATIVE_MISSING(p_fnFunction, "fonction");
    return p_fnFunction(hSO, p_stNode + 1, p_stParam);
}

/* 0x75310 — procédure : AI_g_ucProcedureResult est remis à zéro avant l'appel, et sa valeur après l'appel (bit 2
 * retiré) devient le résultat
 * EN: procedure: AI_g_ucProcedureResult is reset to zero before the call, and its value after the call (bit 2
 * removed) becomes the result */
tdstNodeInterpret *fn_p_stEvalProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                        tdstGetSetParam *p_stParam)
{
    AI_tdfnProcedure p_fnProcedure = (AI_tdfnProcedure)fn_p_fn_pGetProcedureFunctionPtr(p_stNode->lParam);
    tdstNodeInterpret *p_stNext;

    AI_M_NATIVE_MISSING(p_fnProcedure, "procédure");
    AI_g_ucProcedureResult = 0;
    p_stNext = p_fnProcedure(hSO, p_stNode + 1);
    p_stParam->uParam.lValue = AI_g_ucProcedureResult & ~4u;
    p_stParam->eType = AI_C_eGetSetTypeProcedure;
    return p_stNext;
}

/* ---- lot jeu ---- | EN: ---- game batch ---- */
extern ubiU8 AI_g_ucErmModuleId;
ubiU8 Erm_fn_ucInitErrMsg(void);

/* 0x724b0 — identifiant du module auprès du gestionnaire d'erreurs, au premier appel
 * EN: module identifier with the error manager, on the first call */
void AI_fn_vFirstInit(void)
{
    if (AI_g_ucErmModuleId == 255)
        AI_g_ucErmModuleId = Erm_fn_ucInitErrMsg();
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
extern char r3n_CAM_fn_p_GetViewportCoordinates[] __asm__(R3_ASM_NAME("CAM_fn_p_GetViewportCoordinates"));
extern char r3n_CAM_fn_p_stActivate[] __asm__(R3_ASM_NAME("CAM_fn_p_stActivate"));
extern char r3n_CAM_fn_p_stAssociateViewport[] __asm__(R3_ASM_NAME("CAM_fn_p_stAssociateViewport"));
extern char r3n_CAM_fn_p_stCameraMode[] __asm__(R3_ASM_NAME("CAM_fn_p_stCameraMode"));
extern char r3n_CAM_fn_p_stCameraSetTransparencyFlag[] __asm__(R3_ASM_NAME("CAM_fn_p_stCameraSetTransparencyFlag"));
extern char r3n_CAM_fn_p_stChangeChannel[] __asm__(R3_ASM_NAME("CAM_fn_p_stChangeChannel"));
extern char r3n_CAM_fn_p_stChangeConstants[] __asm__(R3_ASM_NAME("CAM_fn_p_stChangeConstants"));
extern char r3n_CAM_fn_p_stChangeRealParameter[] __asm__(R3_ASM_NAME("CAM_fn_p_stChangeRealParameter"));
extern char r3n_CAM_fn_p_stChangeSecondTgtPerso[] __asm__(R3_ASM_NAME("CAM_fn_p_stChangeSecondTgtPerso"));
extern char r3n_CAM_fn_p_stChangeTgtPerso[] __asm__(R3_ASM_NAME("CAM_fn_p_stChangeTgtPerso"));
extern char r3n_CAM_fn_p_stChangeVectorParameter[] __asm__(R3_ASM_NAME("CAM_fn_p_stChangeVectorParameter"));
extern char r3n_CAM_fn_p_stComputeCurrentTarget[] __asm__(R3_ASM_NAME("CAM_fn_p_stComputeCurrentTarget"));
extern char r3n_CAM_fn_p_stComputeTargetWithTgtPerso[] __asm__(R3_ASM_NAME("CAM_fn_p_stComputeTargetWithTgtPerso"));
extern char r3n_CAM_fn_p_stConstants[] __asm__(R3_ASM_NAME("CAM_fn_p_stConstants"));
extern char r3n_CAM_fn_p_stForceBestPos[] __asm__(R3_ASM_NAME("CAM_fn_p_stForceBestPos"));
extern char r3n_CAM_fn_p_stForceMovingOnRail[] __asm__(R3_ASM_NAME("CAM_fn_p_stForceMovingOnRail"));
extern char r3n_CAM_fn_p_stForceNormalState[] __asm__(R3_ASM_NAME("CAM_fn_p_stForceNormalState"));
extern char r3n_CAM_fn_p_stGetBestPos[] __asm__(R3_ASM_NAME("CAM_fn_p_stGetBestPos"));
extern char r3n_CAM_fn_p_stGetCameraOfViewport[] __asm__(R3_ASM_NAME("CAM_fn_p_stGetCameraOfViewport"));
extern char r3n_CAM_fn_p_stGetRealParameter[] __asm__(R3_ASM_NAME("CAM_fn_p_stGetRealParameter"));
extern char r3n_CAM_fn_p_stGetSectorCameraType[] __asm__(R3_ASM_NAME("CAM_fn_p_stGetSectorCameraType"));
extern char r3n_CAM_fn_p_stGetSetMirrorFlag[] __asm__(R3_ASM_NAME("CAM_fn_p_stGetSetMirrorFlag"));
extern char r3n_CAM_fn_p_stGetSetTransparencyFlag[] __asm__(R3_ASM_NAME("CAM_fn_p_stGetSetTransparencyFlag"));
extern char r3n_CAM_fn_p_stGetTargetedSuperObject[] __asm__(R3_ASM_NAME("CAM_fn_p_stGetTargetedSuperObject"));
extern char r3n_CAM_fn_p_stGetTypeOfViewport[] __asm__(R3_ASM_NAME("CAM_fn_p_stGetTypeOfViewport"));
extern char r3n_CAM_fn_p_stGetVectorParameter[] __asm__(R3_ASM_NAME("CAM_fn_p_stGetVectorParameter"));
extern char r3n_CAM_fn_p_stIs[] __asm__(R3_ASM_NAME("CAM_fn_p_stIs"));
extern char r3n_CAM_fn_p_stReset[] __asm__(R3_ASM_NAME("CAM_fn_p_stReset"));
extern char r3n_CAM_fn_p_stSetDNMFlags[] __asm__(R3_ASM_NAME("CAM_fn_p_stSetDNMFlags"));
extern char r3n_CAM_fn_p_stSetForce[] __asm__(R3_ASM_NAME("CAM_fn_p_stSetForce"));
extern char r3n_CAM_fn_p_stSetIAFlags[] __asm__(R3_ASM_NAME("CAM_fn_p_stSetIAFlags"));
extern char r3n_CAM_fn_p_stShowInfo[] __asm__(R3_ASM_NAME("CAM_fn_p_stShowInfo"));
extern char r3n_CAM_fn_p_stUpdatePosition[] __asm__(R3_ASM_NAME("CAM_fn_p_stUpdatePosition"));
extern char r3n_CAM_fn_p_stUpdatePosition2[] __asm__(R3_ASM_NAME("CAM_fn_p_stUpdatePosition2"));
extern char r3n_LNK_fn_SetFlagStraight[] __asm__(R3_ASM_NAME("LNK_fn_SetFlagStraight"));
extern char r3n_LNK_fn_SetLaunchSpeed[] __asm__(R3_ASM_NAME("LNK_fn_SetLaunchSpeed"));
extern char r3n_LNK_fn_SetSendDataRate[] __asm__(R3_ASM_NAME("LNK_fn_SetSendDataRate"));
extern char r3n_LNK_fn_SetSendStatusPeriod[] __asm__(R3_ASM_NAME("LNK_fn_SetSendStatusPeriod"));
extern char r3n_LNK_fn_SetUnlaunch[] __asm__(R3_ASM_NAME("LNK_fn_SetUnlaunch"));
extern char r3n_LNK_fn_p_DoBehaviour[] __asm__(R3_ASM_NAME("LNK_fn_p_DoBehaviour"));
extern char r3n_LNK_fn_p_FollowLinkDirection[] __asm__(R3_ASM_NAME("LNK_fn_p_FollowLinkDirection"));
extern char r3n_LNK_fn_p_GetCutPoint[] __asm__(R3_ASM_NAME("LNK_fn_p_GetCutPoint"));
extern char r3n_LNK_fn_p_GetNoCutPoints[] __asm__(R3_ASM_NAME("LNK_fn_p_GetNoCutPoints"));
extern char r3n_LNK_fn_p_Init[] __asm__(R3_ASM_NAME("LNK_fn_p_Init"));
extern char r3n_LNK_fn_p_InitAll[] __asm__(R3_ASM_NAME("LNK_fn_p_InitAll"));
extern char r3n_LNK_fn_p_Kill[] __asm__(R3_ASM_NAME("LNK_fn_p_Kill"));
extern char r3n_LNK_fn_p_SetAgo[] __asm__(R3_ASM_NAME("LNK_fn_p_SetAgo"));
extern char r3n_LNK_fn_p_SetGaugeSpeed[] __asm__(R3_ASM_NAME("LNK_fn_p_SetGaugeSpeed"));
extern char r3n_LNK_fn_p_SetLag[] __asm__(R3_ASM_NAME("LNK_fn_p_SetLag"));
extern char r3n_fn_SPO_p_stChangeFlag[] __asm__(R3_ASM_NAME("fn_SPO_p_stChangeFlag"));
extern char r3n_fn_p_AddMainActor[] __asm__(R3_ASM_NAME("fn_p_AddMainActor"));
extern char r3n_fn_p_BackMode[] __asm__(R3_ASM_NAME("fn_p_BackMode"));
extern char r3n_fn_p_ComputeJumpImpulsion[] __asm__(R3_ASM_NAME("fn_p_ComputeJumpImpulsion"));
extern char r3n_fn_p_ExecuteVariable[] __asm__(R3_ASM_NAME("fn_p_ExecuteVariable"));
extern char r3n_fn_p_GetBooleanInArray[] __asm__(R3_ASM_NAME("fn_p_GetBooleanInArray"));
extern char r3n_fn_p_GetCollidedSPO[] __asm__(R3_ASM_NAME("fn_p_GetCollidedSPO"));
extern char r3n_fn_p_GetComputationFrequency[] __asm__(R3_ASM_NAME("fn_p_GetComputationFrequency"));
extern char r3n_fn_p_GetCustomValuesFunc[] __asm__(R3_ASM_NAME("fn_p_GetCustomValuesFunc"));
extern char r3n_fn_p_GetHierarchyLink[] __asm__(R3_ASM_NAME("fn_p_GetHierarchyLink"));
extern char r3n_fn_p_GetMainActorComports[] __asm__(R3_ASM_NAME("fn_p_GetMainActorComports"));
extern char r3n_fn_p_GetMechanicParameter[] __asm__(R3_ASM_NAME("fn_p_GetMechanicParameter"));
extern char r3n_fn_p_GetPriviligedActivationZdx[] __asm__(R3_ASM_NAME("fn_p_GetPriviligedActivationZdx"));
extern char r3n_fn_p_GetViewFinderDistance[] __asm__(R3_ASM_NAME("fn_p_GetViewFinderDistance"));
extern char r3n_fn_p_GetViewFinderVMT[] __asm__(R3_ASM_NAME("fn_p_GetViewFinderVMT"));
extern char r3n_fn_p_HierFatherLink[] __asm__(R3_ASM_NAME("fn_p_HierFatherLink"));
extern char r3n_fn_p_InitBackMode[] __asm__(R3_ASM_NAME("fn_p_InitBackMode"));
extern char r3n_fn_p_InitCamShooter[] __asm__(R3_ASM_NAME("fn_p_InitCamShooter"));
extern char r3n_fn_p_InitMarioMode[] __asm__(R3_ASM_NAME("fn_p_InitMarioMode"));
extern char r3n_fn_p_InitStrafeLockMode[] __asm__(R3_ASM_NAME("fn_p_InitStrafeLockMode"));
extern char r3n_fn_p_LinkControl[] __asm__(R3_ASM_NAME("fn_p_LinkControl"));
extern char r3n_fn_p_MarioMode[] __asm__(R3_ASM_NAME("fn_p_MarioMode"));
extern char r3n_fn_p_PlatformLink[] __asm__(R3_ASM_NAME("fn_p_PlatformLink"));
extern char r3n_fn_p_RegisterDesignVar[] __asm__(R3_ASM_NAME("fn_p_RegisterDesignVar"));
extern char r3n_fn_p_RemoveMainActor[] __asm__(R3_ASM_NAME("fn_p_RemoveMainActor"));
extern char r3n_fn_p_SetGCubeVersion[] __asm__(R3_ASM_NAME("fn_p_SetGCubeVersion"));
extern char r3n_fn_p_SetMechanic3Real[] __asm__(R3_ASM_NAME("fn_p_SetMechanic3Real"));
extern char r3n_fn_p_SetMechanic3RealParameter[] __asm__(R3_ASM_NAME("fn_p_SetMechanic3RealParameter"));
extern char r3n_fn_p_SetMechanicClimbSpeedLimit[] __asm__(R3_ASM_NAME("fn_p_SetMechanicClimbSpeedLimit"));
extern char r3n_fn_p_SetMechanicListParameter[] __asm__(R3_ASM_NAME("fn_p_SetMechanicListParameter"));
extern char r3n_fn_p_SetMechanicOption[] __asm__(R3_ASM_NAME("fn_p_SetMechanicOption"));
extern char r3n_fn_p_SetMechanicRealParameter[] __asm__(R3_ASM_NAME("fn_p_SetMechanicRealParameter"));
extern char r3n_fn_p_SetMechanicSpeedReal[] __asm__(R3_ASM_NAME("fn_p_SetMechanicSpeedReal"));
extern char r3n_fn_p_SetMechanicSpeedVector[] __asm__(R3_ASM_NAME("fn_p_SetMechanicSpeedVector"));
extern char r3n_fn_p_SetMechanicVectorParameter[] __asm__(R3_ASM_NAME("fn_p_SetMechanicVectorParameter"));
extern char r3n_fn_p_SetSkin[] __asm__(R3_ASM_NAME("fn_p_SetSkin"));
extern char r3n_fn_p_StrafeLockMode[] __asm__(R3_ASM_NAME("fn_p_StrafeLockMode"));
extern char r3n_fn_p_st2DMenuProcedure[] __asm__(R3_ASM_NAME("fn_p_st2DMenuProcedure"));
extern char r3n_fn_p_st3DFunc[] __asm__(R3_ASM_NAME("fn_p_st3DFunc"));
extern char r3n_fn_p_st3DProc[] __asm__(R3_ASM_NAME("fn_p_st3DProc"));
extern char r3n_fn_p_st3DProc_ForReorientation[] __asm__(R3_ASM_NAME("fn_p_st3DProc_ForReorientation"));
extern char r3n_fn_p_stAButtonPadJustPressed[] __asm__(R3_ASM_NAME("fn_p_stAButtonPadJustPressed"));
extern char r3n_fn_p_stACTSetRangeValue[] __asm__(R3_ASM_NAME("fn_p_stACTSetRangeValue"));
extern char r3n_fn_p_stAGOProcedure[] __asm__(R3_ASM_NAME("fn_p_stAGOProcedure"));
extern char r3n_fn_p_stAJoypadIsConnected[] __asm__(R3_ASM_NAME("fn_p_stAJoypadIsConnected"));
extern char r3n_fn_p_stAKeyJustPressed[] __asm__(R3_ASM_NAME("fn_p_stAKeyJustPressed"));
extern char r3n_fn_p_stActivateCheapCharacter[] __asm__(R3_ASM_NAME("fn_p_stActivateCheapCharacter"));
extern char r3n_fn_p_stActivationZDR[] __asm__(R3_ASM_NAME("fn_p_stActivationZDR"));
extern char r3n_fn_p_stActiveJoystickAnal[] __asm__(R3_ASM_NAME("fn_p_stActiveJoystickAnal"));
extern char r3n_fn_p_stAddCheapCharacter[] __asm__(R3_ASM_NAME("fn_p_stAddCheapCharacter"));
extern char r3n_fn_p_stAddMemoryCardString[] __asm__(R3_ASM_NAME("fn_p_stAddMemoryCardString"));
extern char r3n_fn_p_stAddSegmentToToby[] __asm__(R3_ASM_NAME("fn_p_stAddSegmentToToby"));
extern char r3n_fn_p_stAffectOperator[] __asm__(R3_ASM_NAME("fn_p_stAffectOperator"));
extern char r3n_fn_p_stAllowNormalsRecomputing[] __asm__(R3_ASM_NAME("fn_p_stAllowNormalsRecomputing"));
extern char r3n_fn_p_stAlw_IsMine[] __asm__(R3_ASM_NAME("fn_p_stAlw_IsMine"));
extern char r3n_fn_p_stAlwaysActiveCond[] __asm__(R3_ASM_NAME("fn_p_stAlwaysActiveCond"));
extern char r3n_fn_p_stArrayOperator[] __asm__(R3_ASM_NAME("fn_p_stArrayOperator"));
extern char r3n_fn_p_stBaseFrequenceForMenu[] __asm__(R3_ASM_NAME("fn_p_stBaseFrequenceForMenu"));
extern char r3n_fn_p_stBatchSetPersoAtModulePosition[] __asm__(R3_ASM_NAME("fn_p_stBatchSetPersoAtModulePosition"));
extern char r3n_fn_p_stBatchSetPersoOrientation[] __asm__(R3_ASM_NAME("fn_p_stBatchSetPersoOrientation"));
extern char r3n_fn_p_stBatchSynchroPersoWithPerso[] __asm__(R3_ASM_NAME("fn_p_stBatchSynchroPersoWithPerso"));
extern char r3n_fn_p_stBooleanCondition[] __asm__(R3_ASM_NAME("fn_p_stBooleanCondition"));
extern char r3n_fn_p_stBrainActivationProcedure[] __asm__(R3_ASM_NAME("fn_p_stBrainActivationProcedure"));
extern char r3n_fn_p_stBreakKeyword[] __asm__(R3_ASM_NAME("fn_p_stBreakKeyword"));
extern char r3n_fn_p_stBuildObjectTableFromTableAndStringProcedure[] __asm__(R3_ASM_NAME("fn_p_stBuildObjectTableFromTableAndStringProcedure"));
extern char r3n_fn_p_stBulletTimeProc[] __asm__(R3_ASM_NAME("fn_p_stBulletTimeProc"));
extern char r3n_fn_p_stButtonCondition[] __asm__(R3_ASM_NAME("fn_p_stButtonCondition"));
extern char r3n_fn_p_stCINEGetGenerateEvent[] __asm__(R3_ASM_NAME("fn_p_stCINEGetGenerateEvent"));
extern char r3n_fn_p_stCallSubRoutine[] __asm__(R3_ASM_NAME("fn_p_stCallSubRoutine"));
extern char r3n_fn_p_stCapabilityFunction[] __asm__(R3_ASM_NAME("fn_p_stCapabilityFunction"));
extern char r3n_fn_p_stCapabilityProcedure[] __asm__(R3_ASM_NAME("fn_p_stCapabilityProcedure"));
extern char r3n_fn_p_stChangeActionProcedure[] __asm__(R3_ASM_NAME("fn_p_stChangeActionProcedure"));
extern char r3n_fn_p_stChangeActionRandomProcedure[] __asm__(R3_ASM_NAME("fn_p_stChangeActionRandomProcedure"));
extern char r3n_fn_p_stChangeActivationChannelProcedure[] __asm__(R3_ASM_NAME("fn_p_stChangeActivationChannelProcedure"));
extern char r3n_fn_p_stChangeActorSpoFlag[] __asm__(R3_ASM_NAME("fn_p_stChangeActorSpoFlag"));
extern char r3n_fn_p_stChangeBrightness[] __asm__(R3_ASM_NAME("fn_p_stChangeBrightness"));
extern char r3n_fn_p_stChangeComportIntelligenceProcedure[] __asm__(R3_ASM_NAME("fn_p_stChangeComportIntelligenceProcedure"));
extern char r3n_fn_p_stChangeComportReflexProcedure[] __asm__(R3_ASM_NAME("fn_p_stChangeComportReflexProcedure"));
extern char r3n_fn_p_stChangeGameMaterialZDx[] __asm__(R3_ASM_NAME("fn_p_stChangeGameMaterialZDx"));
extern char r3n_fn_p_stChangeLigthIntensity[] __asm__(R3_ASM_NAME("fn_p_stChangeLigthIntensity"));
extern char r3n_fn_p_stChangeMyComportIntelligenceAndReflexProcedure[] __asm__(R3_ASM_NAME("fn_p_stChangeMyComportIntelligenceAndReflexProcedure"));
extern char r3n_fn_p_stChangeMyComportIntelligenceProcedure[] __asm__(R3_ASM_NAME("fn_p_stChangeMyComportIntelligenceProcedure"));
extern char r3n_fn_p_stChangeMyComportReflexProcedure[] __asm__(R3_ASM_NAME("fn_p_stChangeMyComportReflexProcedure"));
extern char r3n_fn_p_stChangePersoHorizSighting[] __asm__(R3_ASM_NAME("fn_p_stChangePersoHorizSighting"));
extern char r3n_fn_p_stChangeScreen[] __asm__(R3_ASM_NAME("fn_p_stChangeScreen"));
extern char r3n_fn_p_stChangeTextDefaultColor[] __asm__(R3_ASM_NAME("fn_p_stChangeTextDefaultColor"));
extern char r3n_fn_p_stCheatCodeProcedure[] __asm__(R3_ASM_NAME("fn_p_stCheatCodeProcedure"));
extern char r3n_fn_p_stCheckAnimEnd[] __asm__(R3_ASM_NAME("fn_p_stCheckAnimEnd"));
extern char r3n_fn_p_stCheckAnimSmooth[] __asm__(R3_ASM_NAME("fn_p_stCheckAnimSmooth"));
extern char r3n_fn_p_stCheckCapabilities[] __asm__(R3_ASM_NAME("fn_p_stCheckCapabilities"));
extern char r3n_fn_p_stCheckCustomBitSubAnim[] __asm__(R3_ASM_NAME("fn_p_stCheckCustomBitSubAnim"));
extern char r3n_fn_p_stCheckMCStatus[] __asm__(R3_ASM_NAME("fn_p_stCheckMCStatus"));
extern char r3n_fn_p_stCheckSAV2LastError[] __asm__(R3_ASM_NAME("fn_p_stCheckSAV2LastError"));
extern char r3n_fn_p_stCheckSubAnim[] __asm__(R3_ASM_NAME("fn_p_stCheckSubAnim"));
extern char r3n_fn_p_stCineIsPlaying[] __asm__(R3_ASM_NAME("fn_p_stCineIsPlaying"));
extern char r3n_fn_p_stCloserAndCollisionWPInGraph[] __asm__(R3_ASM_NAME("fn_p_stCloserAndCollisionWPInGraph"));
extern char r3n_fn_p_stCloserWPInGraph[] __asm__(R3_ASM_NAME("fn_p_stCloserWPInGraph"));
extern char r3n_fn_p_stCode4AirPointsProcedures[] __asm__(R3_ASM_NAME("fn_p_stCode4AirPointsProcedures"));
extern char r3n_fn_p_stCode4ChangeCaractere[] __asm__(R3_ASM_NAME("fn_p_stCode4ChangeCaractere"));
extern char r3n_fn_p_stCode4FormateTexte[] __asm__(R3_ASM_NAME("fn_p_stCode4FormateTexte"));
extern char r3n_fn_p_stCode4InternalLights[] __asm__(R3_ASM_NAME("fn_p_stCode4InternalLights"));
extern char r3n_fn_p_stCode4LitAxeZDx[] __asm__(R3_ASM_NAME("fn_p_stCode4LitAxeZDx"));
extern char r3n_fn_p_stCode4LitCentreZDx[] __asm__(R3_ASM_NAME("fn_p_stCode4LitCentreZDx"));
extern char r3n_fn_p_stCode4LitDimensionZDx[] __asm__(R3_ASM_NAME("fn_p_stCode4LitDimensionZDx"));
extern char r3n_fn_p_stCode4LitPositionZDx[] __asm__(R3_ASM_NAME("fn_p_stCode4LitPositionZDx"));
extern char r3n_fn_p_stCode4MagicPointsProcedures[] __asm__(R3_ASM_NAME("fn_p_stCode4MagicPointsProcedures"));
extern char r3n_fn_p_stCode4PersoLePlusProche[] __asm__(R3_ASM_NAME("fn_p_stCode4PersoLePlusProche"));
extern char r3n_fn_p_stCode4PointsDair[] __asm__(R3_ASM_NAME("fn_p_stCode4PointsDair"));
extern char r3n_fn_p_stCode4PointsDeMagie[] __asm__(R3_ASM_NAME("fn_p_stCode4PointsDeMagie"));
extern char r3n_fn_p_stCode4TextAffiche[] __asm__(R3_ASM_NAME("fn_p_stCode4TextAffiche"));
extern char r3n_fn_p_stCode4VecteurPointAxe[] __asm__(R3_ASM_NAME("fn_p_stCode4VecteurPointAxe"));
extern char r3n_fn_p_stCode4VitesseHorizontaleDuPerso[] __asm__(R3_ASM_NAME("fn_p_stCode4VitesseHorizontaleDuPerso"));
extern char r3n_fn_p_stCode4VitessePadAnalogique[] __asm__(R3_ASM_NAME("fn_p_stCode4VitessePadAnalogique"));
extern char r3n_fn_p_stCollideCommunicationFunc[] __asm__(R3_ASM_NAME("fn_p_stCollideCommunicationFunc"));
extern char r3n_fn_p_stCollideCommunicationProc[] __asm__(R3_ASM_NAME("fn_p_stCollideCommunicationProc"));
extern char r3n_fn_p_stCollideReinitCommunicationProc[] __asm__(R3_ASM_NAME("fn_p_stCollideReinitCommunicationProc"));
extern char r3n_fn_p_stCollisionWP[] __asm__(R3_ASM_NAME("fn_p_stCollisionWP"));
extern char r3n_fn_p_stColorFunction[] __asm__(R3_ASM_NAME("fn_p_stColorFunction"));
extern char r3n_fn_p_stComparisonCondition[] __asm__(R3_ASM_NAME("fn_p_stComparisonCondition"));
extern char r3n_fn_p_stComparisonOfObjectsCondition[] __asm__(R3_ASM_NAME("fn_p_stComparisonOfObjectsCondition"));
extern char r3n_fn_p_stComputeNot[] __asm__(R3_ASM_NAME("fn_p_stComputeNot"));
extern char r3n_fn_p_stComputeProtectKey[] __asm__(R3_ASM_NAME("fn_p_stComputeProtectKey"));
extern char r3n_fn_p_stComputeRebondVector[] __asm__(R3_ASM_NAME("fn_p_stComputeRebondVector"));
extern char r3n_fn_p_stComputeXor[] __asm__(R3_ASM_NAME("fn_p_stComputeXor"));
extern char r3n_fn_p_stCreateCheapCharacterList[] __asm__(R3_ASM_NAME("fn_p_stCreateCheapCharacterList"));
extern char r3n_fn_p_stCreateTextWithFormat[] __asm__(R3_ASM_NAME("fn_p_stCreateTextWithFormat"));
extern char r3n_fn_p_stCreateToby[] __asm__(R3_ASM_NAME("fn_p_stCreateToby"));
extern char r3n_fn_p_stCreditsManagementFunctions[] __asm__(R3_ASM_NAME("fn_p_stCreditsManagementFunctions"));
extern char r3n_fn_p_stCustomBitsCond[] __asm__(R3_ASM_NAME("fn_p_stCustomBitsCond"));
extern char r3n_fn_p_stCustomBitsProc[] __asm__(R3_ASM_NAME("fn_p_stCustomBitsProc"));
extern char r3n_fn_p_stCustomValuesProc[] __asm__(R3_ASM_NAME("fn_p_stCustomValuesProc"));
extern char r3n_fn_p_stDataPath[] __asm__(R3_ASM_NAME("fn_p_stDataPath"));
extern char r3n_fn_p_stDemoCondition[] __asm__(R3_ASM_NAME("fn_p_stDemoCondition"));
extern char r3n_fn_p_stDemoProc[] __asm__(R3_ASM_NAME("fn_p_stDemoProc"));
extern char r3n_fn_p_stDisplayProcedure[] __asm__(R3_ASM_NAME("fn_p_stDisplayProcedure"));
extern char r3n_fn_p_stDisplaySegment[] __asm__(R3_ASM_NAME("fn_p_stDisplaySegment"));
extern char r3n_fn_p_stDistanceFunction[] __asm__(R3_ASM_NAME("fn_p_stDistanceFunction"));
extern char r3n_fn_p_stDistanceToPerso[] __asm__(R3_ASM_NAME("fn_p_stDistanceToPerso"));
extern char r3n_fn_p_stDistanceToPersoCenter[] __asm__(R3_ASM_NAME("fn_p_stDistanceToPersoCenter"));
extern char r3n_fn_p_stDoNotLoadTextures[] __asm__(R3_ASM_NAME("fn_p_stDoNotLoadTextures"));
extern char r3n_fn_p_stDotOperator[] __asm__(R3_ASM_NAME("fn_p_stDotOperator"));
extern char r3n_fn_p_stDotProduct[] __asm__(R3_ASM_NAME("fn_p_stDotProduct"));
extern char r3n_fn_p_stDummyCondition[] __asm__(R3_ASM_NAME("fn_p_stDummyCondition"));
extern char r3n_fn_p_stDynamProcedure[] __asm__(R3_ASM_NAME("fn_p_stDynamProcedure"));
extern char r3n_fn_p_stEmptyText[] __asm__(R3_ASM_NAME("fn_p_stEmptyText"));
extern char r3n_fn_p_stEndLoopKeyWord[] __asm__(R3_ASM_NAME("fn_p_stEndLoopKeyWord"));
extern char r3n_fn_p_stEndTransitionProcedure[] __asm__(R3_ASM_NAME("fn_p_stEndTransitionProcedure"));
extern char r3n_fn_p_stEvalActionRef[] __asm__(R3_ASM_NAME("fn_p_stEvalActionRef"));
extern char r3n_fn_p_stEvalBeginMacro[] __asm__(R3_ASM_NAME("fn_p_stEvalBeginMacro"));
extern char r3n_fn_p_stEvalButton[] __asm__(R3_ASM_NAME("fn_p_stEvalButton"));
extern char r3n_fn_p_stEvalCaps[] __asm__(R3_ASM_NAME("fn_p_stEvalCaps"));
extern char r3n_fn_p_stEvalColor[] __asm__(R3_ASM_NAME("fn_p_stEvalColor"));
extern char r3n_fn_p_stEvalComportRef[] __asm__(R3_ASM_NAME("fn_p_stEvalComportRef"));
extern char r3n_fn_p_stEvalCondition[] __asm__(R3_ASM_NAME("fn_p_stEvalCondition"));
extern char r3n_fn_p_stEvalConstant[] __asm__(R3_ASM_NAME("fn_p_stEvalConstant"));
extern char r3n_fn_p_stEvalConstantVector[] __asm__(R3_ASM_NAME("fn_p_stEvalConstantVector"));
extern char r3n_fn_p_stEvalDsgVarId[] __asm__(R3_ASM_NAME("fn_p_stEvalDsgVarId"));
extern char r3n_fn_p_stEvalDsgVarRef[] __asm__(R3_ASM_NAME("fn_p_stEvalDsgVarRef"));
extern char r3n_fn_p_stEvalEndMacro[] __asm__(R3_ASM_NAME("fn_p_stEvalEndMacro"));
extern char r3n_fn_p_stEvalEndOfTree[] __asm__(R3_ASM_NAME("fn_p_stEvalEndOfTree"));
extern char r3n_fn_p_stEvalFamilyRef[] __asm__(R3_ASM_NAME("fn_p_stEvalFamilyRef"));
extern char r3n_fn_p_stEvalField[] __asm__(R3_ASM_NAME("fn_p_stEvalField"));
extern char r3n_fn_p_stEvalFunction[] __asm__(R3_ASM_NAME("fn_p_stEvalFunction"));
extern char r3n_fn_p_stEvalGameMaterialRef[] __asm__(R3_ASM_NAME("fn_p_stEvalGameMaterialRef"));
extern char r3n_fn_p_stEvalGraph[] __asm__(R3_ASM_NAME("fn_p_stEvalGraph"));
extern char r3n_fn_p_stEvalKeyWord[] __asm__(R3_ASM_NAME("fn_p_stEvalKeyWord"));
extern char r3n_fn_p_stEvalLight[] __asm__(R3_ASM_NAME("fn_p_stEvalLight"));
extern char r3n_fn_p_stEvalLipsSynchroRef[] __asm__(R3_ASM_NAME("fn_p_stEvalLipsSynchroRef"));
extern char r3n_fn_p_stEvalMacro[] __asm__(R3_ASM_NAME("fn_p_stEvalMacro"));
extern char r3n_fn_p_stEvalMask[] __asm__(R3_ASM_NAME("fn_p_stEvalMask"));
extern char r3n_fn_p_stEvalMetaAction[] __asm__(R3_ASM_NAME("fn_p_stEvalMetaAction"));
extern char r3n_fn_p_stEvalModelRef[] __asm__(R3_ASM_NAME("fn_p_stEvalModelRef"));
extern char r3n_fn_p_stEvalModuleRef[] __asm__(R3_ASM_NAME("fn_p_stEvalModuleRef"));
extern char r3n_fn_p_stEvalObjectTableRef[] __asm__(R3_ASM_NAME("fn_p_stEvalObjectTableRef"));
extern char r3n_fn_p_stEvalOperator[] __asm__(R3_ASM_NAME("fn_p_stEvalOperator"));
extern char r3n_fn_p_stEvalParticleGenerator[] __asm__(R3_ASM_NAME("fn_p_stEvalParticleGenerator"));
extern char r3n_fn_p_stEvalPersoRef[] __asm__(R3_ASM_NAME("fn_p_stEvalPersoRef"));
extern char r3n_fn_p_stEvalProcedure[] __asm__(R3_ASM_NAME("fn_p_stEvalProcedure"));
extern char r3n_fn_p_stEvalReal[] __asm__(R3_ASM_NAME("fn_p_stEvalReal"));
extern char r3n_fn_p_stEvalSOLinksRef[] __asm__(R3_ASM_NAME("fn_p_stEvalSOLinksRef"));
extern char r3n_fn_p_stEvalSoundEventRef[] __asm__(R3_ASM_NAME("fn_p_stEvalSoundEventRef"));
extern char r3n_fn_p_stEvalString[] __asm__(R3_ASM_NAME("fn_p_stEvalString"));
extern char r3n_fn_p_stEvalSuperObjectRef[] __asm__(R3_ASM_NAME("fn_p_stEvalSuperObjectRef"));
extern char r3n_fn_p_stEvalTextRef[] __asm__(R3_ASM_NAME("fn_p_stEvalTextRef"));
extern char r3n_fn_p_stEvalVector[] __asm__(R3_ASM_NAME("fn_p_stEvalVector"));
extern char r3n_fn_p_stEvalVisualMaterialRef[] __asm__(R3_ASM_NAME("fn_p_stEvalVisualMaterialRef"));
extern char r3n_fn_p_stEvalWayPointRef[] __asm__(R3_ASM_NAME("fn_p_stEvalWayPointRef"));
extern char r3n_fn_p_stFFBFunctions[] __asm__(R3_ASM_NAME("fn_p_stFFBFunctions"));
extern char r3n_fn_p_stFFBProcedures[] __asm__(R3_ASM_NAME("fn_p_stFFBProcedures"));
extern char r3n_fn_p_stFixePositionFade[] __asm__(R3_ASM_NAME("fn_p_stFixePositionFade"));
extern char r3n_fn_p_stFixePositionPerso[] __asm__(R3_ASM_NAME("fn_p_stFixePositionPerso"));
extern char r3n_fn_p_stFixePositionZDx[] __asm__(R3_ASM_NAME("fn_p_stFixePositionZDx"));
extern char r3n_fn_p_stFogProcedure[] __asm__(R3_ASM_NAME("fn_p_stFogProcedure"));
extern char r3n_fn_p_stFreezeAnim[] __asm__(R3_ASM_NAME("fn_p_stFreezeAnim"));
extern char r3n_fn_p_stFunctPS2[] __asm__(R3_ASM_NAME("fn_p_stFunctPS2"));
extern char r3n_fn_p_stFunctTurnToPosition[] __asm__(R3_ASM_NAME("fn_p_stFunctTurnToPosition"));
extern char r3n_fn_p_stGameMaterialFunction[] __asm__(R3_ASM_NAME("fn_p_stGameMaterialFunction"));
extern char r3n_fn_p_stGcSetActiveMcSlot[] __asm__(R3_ASM_NAME("fn_p_stGcSetActiveMcSlot"));
extern char r3n_fn_p_stGetBrightness[] __asm__(R3_ASM_NAME("fn_p_stGetBrightness"));
extern char r3n_fn_p_stGetButtonName[] __asm__(R3_ASM_NAME("fn_p_stGetButtonName"));
extern char r3n_fn_p_stGetCheapCharacter[] __asm__(R3_ASM_NAME("fn_p_stGetCheapCharacter"));
extern char r3n_fn_p_stGetCloserNetwork[] __asm__(R3_ASM_NAME("fn_p_stGetCloserNetwork"));
extern char r3n_fn_p_stGetCollidePoint[] __asm__(R3_ASM_NAME("fn_p_stGetCollidePoint"));
extern char r3n_fn_p_stGetCollision[] __asm__(R3_ASM_NAME("fn_p_stGetCollision"));
extern char r3n_fn_p_stGetCollisionWithCollideMaterial[] __asm__(R3_ASM_NAME("fn_p_stGetCollisionWithCollideMaterial"));
extern char r3n_fn_p_stGetCurrentFrame[] __asm__(R3_ASM_NAME("fn_p_stGetCurrentFrame"));
extern char r3n_fn_p_stGetCurrentLanguageId[] __asm__(R3_ASM_NAME("fn_p_stGetCurrentLanguageId"));
extern char r3n_fn_p_stGetCurrentResolution[] __asm__(R3_ASM_NAME("fn_p_stGetCurrentResolution"));
extern char r3n_fn_p_stGetDTFunction[] __asm__(R3_ASM_NAME("fn_p_stGetDTFunction"));
extern char r3n_fn_p_stGetDriversAvailable[] __asm__(R3_ASM_NAME("fn_p_stGetDriversAvailable"));
extern char r3n_fn_p_stGetFirstCollisionInfo[] __asm__(R3_ASM_NAME("fn_p_stGetFirstCollisionInfo"));
extern char r3n_fn_p_stGetFrameLength[] __asm__(R3_ASM_NAME("fn_p_stGetFrameLength"));
extern char r3n_fn_p_stGetLanguageText[] __asm__(R3_ASM_NAME("fn_p_stGetLanguageText"));
extern char r3n_fn_p_stGetLastCollisionActor[] __asm__(R3_ASM_NAME("fn_p_stGetLastCollisionActor"));
extern char r3n_fn_p_stGetMSSoundValues[] __asm__(R3_ASM_NAME("fn_p_stGetMSSoundValues"));
extern char r3n_fn_p_stGetMyAbsolutePosition[] __asm__(R3_ASM_NAME("fn_p_stGetMyAbsolutePosition"));
extern char r3n_fn_p_stGetNameResolution[] __asm__(R3_ASM_NAME("fn_p_stGetNameResolution"));
extern char r3n_fn_p_stGetNbActivePerso[] __asm__(R3_ASM_NAME("fn_p_stGetNbActivePerso"));
extern char r3n_fn_p_stGetNbAvailableResolution[] __asm__(R3_ASM_NAME("fn_p_stGetNbAvailableResolution"));
extern char r3n_fn_p_stGetNbFrame[] __asm__(R3_ASM_NAME("fn_p_stGetNbFrame"));
extern char r3n_fn_p_stGetNbLanguages[] __asm__(R3_ASM_NAME("fn_p_stGetNbLanguages"));
extern char r3n_fn_p_stGetNearestActorInCurrentSector[] __asm__(R3_ASM_NAME("fn_p_stGetNearestActorInCurrentSector"));
extern char r3n_fn_p_stGetNormalCollideVector[] __asm__(R3_ASM_NAME("fn_p_stGetNormalCollideVector"));
extern char r3n_fn_p_stGetPersoAbsolutePosition[] __asm__(R3_ASM_NAME("fn_p_stGetPersoAbsolutePosition"));
extern char r3n_fn_p_stGetPersoSighting[] __asm__(R3_ASM_NAME("fn_p_stGetPersoSighting"));
extern char r3n_fn_p_stGetRadiusWP[] __asm__(R3_ASM_NAME("fn_p_stGetRadiusWP"));
extern char r3n_fn_p_stGetSPOCoordinates[] __asm__(R3_ASM_NAME("fn_p_stGetSPOCoordinates"));
extern char r3n_fn_p_stGetScrollSpeed[] __asm__(R3_ASM_NAME("fn_p_stGetScrollSpeed"));
extern char r3n_fn_p_stGetSituationOnRail[] __asm__(R3_ASM_NAME("fn_p_stGetSituationOnRail"));
extern char r3n_fn_p_stGetStdGameLimit[] __asm__(R3_ASM_NAME("fn_p_stGetStdGameLimit"));
extern char r3n_fn_p_stGetTransitionSectorIDFunction[] __asm__(R3_ASM_NAME("fn_p_stGetTransitionSectorIDFunction"));
extern char r3n_fn_p_stGetVideoOptions[] __asm__(R3_ASM_NAME("fn_p_stGetVideoOptions"));
extern char r3n_fn_p_stGetWpAbsolutePosition[] __asm__(R3_ASM_NAME("fn_p_stGetWpAbsolutePosition"));
extern char r3n_fn_p_stGetZDxCenter[] __asm__(R3_ASM_NAME("fn_p_stGetZDxCenter"));
extern char r3n_fn_p_stGlobalToLocal[] __asm__(R3_ASM_NAME("fn_p_stGlobalToLocal"));
extern char r3n_fn_p_stGraphFunction[] __asm__(R3_ASM_NAME("fn_p_stGraphFunction"));
extern char r3n_fn_p_stGraphToWayFunction[] __asm__(R3_ASM_NAME("fn_p_stGraphToWayFunction"));
extern char r3n_fn_p_stHandleActorDynamicLoad[] __asm__(R3_ASM_NAME("fn_p_stHandleActorDynamicLoad"));
extern char r3n_fn_p_stHandleFamilyDynamicLoad[] __asm__(R3_ASM_NAME("fn_p_stHandleFamilyDynamicLoad"));
extern char r3n_fn_p_stHierarchySon[] __asm__(R3_ASM_NAME("fn_p_stHierarchySon"));
extern char r3n_fn_p_stHitPointsAndHitPointsMaxFunction[] __asm__(R3_ASM_NAME("fn_p_stHitPointsAndHitPointsMaxFunction"));
extern char r3n_fn_p_stHitPointsMaxProcedure[] __asm__(R3_ASM_NAME("fn_p_stHitPointsMaxProcedure"));
extern char r3n_fn_p_stHitPointsProcedure[] __asm__(R3_ASM_NAME("fn_p_stHitPointsProcedure"));
extern char r3n_fn_p_stInGameMenuProcedure[] __asm__(R3_ASM_NAME("fn_p_stInGameMenuProcedure"));
extern char r3n_fn_p_stInitKeyBoardDirections[] __asm__(R3_ASM_NAME("fn_p_stInitKeyBoardDirections"));
extern char r3n_fn_p_stInitKeyBoardPadButton[] __asm__(R3_ASM_NAME("fn_p_stInitKeyBoardPadButton"));
extern char r3n_fn_p_stInputCondition[] __asm__(R3_ASM_NAME("fn_p_stInputCondition"));
extern char r3n_fn_p_stInputFunction[] __asm__(R3_ASM_NAME("fn_p_stInputFunction"));
extern char r3n_fn_p_stIntToText[] __asm__(R3_ASM_NAME("fn_p_stIntToText"));
extern char r3n_fn_p_stIsCollisionFlag[] __asm__(R3_ASM_NAME("fn_p_stIsCollisionFlag"));
extern char r3n_fn_p_stIsDisplayModeAvailable[] __asm__(R3_ASM_NAME("fn_p_stIsDisplayModeAvailable"));
extern char r3n_fn_p_stIsEventValid[] __asm__(R3_ASM_NAME("fn_p_stIsEventValid"));
extern char r3n_fn_p_stIsInStereoMode[] __asm__(R3_ASM_NAME("fn_p_stIsInStereoMode"));
extern char r3n_fn_p_stIsMcValid[] __asm__(R3_ASM_NAME("fn_p_stIsMcValid"));
extern char r3n_fn_p_stIsMorphing[] __asm__(R3_ASM_NAME("fn_p_stIsMorphing"));
extern char r3n_fn_p_stIsOf[] __asm__(R3_ASM_NAME("fn_p_stIsOf"));
extern char r3n_fn_p_stIsPersoActive[] __asm__(R3_ASM_NAME("fn_p_stIsPersoActive"));
extern char r3n_fn_p_stIsSoundPlaying[] __asm__(R3_ASM_NAME("fn_p_stIsSoundPlaying"));
extern char r3n_fn_p_stIsTypePlaying[] __asm__(R3_ASM_NAME("fn_p_stIsTypePlaying"));
extern char r3n_fn_p_stJFFTXTGetBdBox[] __asm__(R3_ASM_NAME("fn_p_stJFFTXTGetBdBox"));
extern char r3n_fn_p_stJFFTXTProcedure[] __asm__(R3_ASM_NAME("fn_p_stJFFTXTProcedure"));
extern char r3n_fn_p_stJFFTXTSettings[] __asm__(R3_ASM_NAME("fn_p_stJFFTXTSettings"));
extern char r3n_fn_p_stKeyboardProcedure[] __asm__(R3_ASM_NAME("fn_p_stKeyboardProcedure"));
extern char r3n_fn_p_stKillPersoAndClearVariableProcedure[] __asm__(R3_ASM_NAME("fn_p_stKillPersoAndClearVariableProcedure"));
extern char r3n_fn_p_stLightCondition[] __asm__(R3_ASM_NAME("fn_p_stLightCondition"));
extern char r3n_fn_p_stLinkTableProcedure[] __asm__(R3_ASM_NAME("fn_p_stLinkTableProcedure"));
extern char r3n_fn_p_stLipsChannelControl[] __asm__(R3_ASM_NAME("fn_p_stLipsChannelControl"));
extern char r3n_fn_p_stListCondition[] __asm__(R3_ASM_NAME("fn_p_stListCondition"));
extern char r3n_fn_p_stListEnsembleProcedure[] __asm__(R3_ASM_NAME("fn_p_stListEnsembleProcedure"));
extern char r3n_fn_p_stListFunction[] __asm__(R3_ASM_NAME("fn_p_stListFunction"));
extern char r3n_fn_p_stListProcedure[] __asm__(R3_ASM_NAME("fn_p_stListProcedure"));
extern char r3n_fn_p_stListZDDZDEProcedure[] __asm__(R3_ASM_NAME("fn_p_stListZDDZDEProcedure"));
extern char r3n_fn_p_stLoadInProgress[] __asm__(R3_ASM_NAME("fn_p_stLoadInProgress"));
extern char r3n_fn_p_stLoadingLevel[] __asm__(R3_ASM_NAME("fn_p_stLoadingLevel"));
extern char r3n_fn_p_stLocalToGlobal[] __asm__(R3_ASM_NAME("fn_p_stLocalToGlobal"));
extern char r3n_fn_p_stLoopKeyWord[] __asm__(R3_ASM_NAME("fn_p_stLoopKeyWord"));
extern char r3n_fn_p_stMCFunc[] __asm__(R3_ASM_NAME("fn_p_stMCFunc"));
extern char r3n_fn_p_stMCProc[] __asm__(R3_ASM_NAME("fn_p_stMCProc"));
extern char r3n_fn_p_stMTGetScrollSpeed[] __asm__(R3_ASM_NAME("fn_p_stMTGetScrollSpeed"));
extern char r3n_fn_p_stManageFrame[] __asm__(R3_ASM_NAME("fn_p_stManageFrame"));
extern char r3n_fn_p_stMathAbsoluteValue[] __asm__(R3_ASM_NAME("fn_p_stMathAbsoluteValue"));
extern char r3n_fn_p_stMathFunctionInt[] __asm__(R3_ASM_NAME("fn_p_stMathFunctionInt"));
extern char r3n_fn_p_stMathFunctionReal[] __asm__(R3_ASM_NAME("fn_p_stMathFunctionReal"));
extern char r3n_fn_p_stMathTernarReal[] __asm__(R3_ASM_NAME("fn_p_stMathTernarReal"));
extern char r3n_fn_p_stMechanicOption[] __asm__(R3_ASM_NAME("fn_p_stMechanicOption"));
extern char r3n_fn_p_stMenuAndVignetteProcedure[] __asm__(R3_ASM_NAME("fn_p_stMenuAndVignetteProcedure"));
extern char r3n_fn_p_stMiscCondition[] __asm__(R3_ASM_NAME("fn_p_stMiscCondition"));
extern char r3n_fn_p_stMiscFuncOnTypeOfWP[] __asm__(R3_ASM_NAME("fn_p_stMiscFuncOnTypeOfWP"));
extern char r3n_fn_p_stMiscFunction[] __asm__(R3_ASM_NAME("fn_p_stMiscFunction"));
extern char r3n_fn_p_stMiscMoreProcedure[] __asm__(R3_ASM_NAME("fn_p_stMiscMoreProcedure"));
extern char r3n_fn_p_stMiscNoProcedure[] __asm__(R3_ASM_NAME("fn_p_stMiscNoProcedure"));
extern char r3n_fn_p_stMiscProcOnTypeOfWP[] __asm__(R3_ASM_NAME("fn_p_stMiscProcOnTypeOfWP"));
extern char r3n_fn_p_stMiscProcedure[] __asm__(R3_ASM_NAME("fn_p_stMiscProcedure"));
extern char r3n_fn_p_stMiscProtectProcedure[] __asm__(R3_ASM_NAME("fn_p_stMiscProtectProcedure"));
extern char r3n_fn_p_stMiscUltraProcedure[] __asm__(R3_ASM_NAME("fn_p_stMiscUltraProcedure"));
extern char r3n_fn_p_stModelCastOperator[] __asm__(R3_ASM_NAME("fn_p_stModelCastOperator"));
extern char r3n_fn_p_stModuleControlProcedure[] __asm__(R3_ASM_NAME("fn_p_stModuleControlProcedure"));
extern char r3n_fn_p_stMonitoringSetVariable[] __asm__(R3_ASM_NAME("fn_p_stMonitoringSetVariable"));
extern char r3n_fn_p_stMonitoringStart[] __asm__(R3_ASM_NAME("fn_p_stMonitoringStart"));
extern char r3n_fn_p_stMonitoringStop[] __asm__(R3_ASM_NAME("fn_p_stMonitoringStop"));
extern char r3n_fn_p_stMorphing[] __asm__(R3_ASM_NAME("fn_p_stMorphing"));
extern char r3n_fn_p_stMorphingMT[] __asm__(R3_ASM_NAME("fn_p_stMorphingMT"));
extern char r3n_fn_p_stMultiPlayerProcedure[] __asm__(R3_ASM_NAME("fn_p_stMultiPlayerProcedure"));
extern char r3n_fn_p_stMusicMarkerSlotControlFunction[] __asm__(R3_ASM_NAME("fn_p_stMusicMarkerSlotControlFunction"));
extern char r3n_fn_p_stMusicMarkerSlotControlProcedure[] __asm__(R3_ASM_NAME("fn_p_stMusicMarkerSlotControlProcedure"));
extern char r3n_fn_p_stNullVector[] __asm__(R3_ASM_NAME("fn_p_stNullVector"));
extern char r3n_fn_p_stOptionChangerProc[] __asm__(R3_ASM_NAME("fn_p_stOptionChangerProc"));
extern char r3n_fn_p_stOptionGetHandle[] __asm__(R3_ASM_NAME("fn_p_stOptionGetHandle"));
extern char r3n_fn_p_stOptionGetHandleState[] __asm__(R3_ASM_NAME("fn_p_stOptionGetHandleState"));
extern char r3n_fn_p_stOptionGetTypeVolume[] __asm__(R3_ASM_NAME("fn_p_stOptionGetTypeVolume"));
extern char r3n_fn_p_stPS2SetLanguageProc[] __asm__(R3_ASM_NAME("fn_p_stPS2SetLanguageProc"));
extern char r3n_fn_p_stPersoCapabilityFunction[] __asm__(R3_ASM_NAME("fn_p_stPersoCapabilityFunction"));
extern char r3n_fn_p_stPersoLightProcedure[] __asm__(R3_ASM_NAME("fn_p_stPersoLightProcedure"));
extern char r3n_fn_p_stPlayAutoDemo[] __asm__(R3_ASM_NAME("fn_p_stPlayAutoDemo"));
extern char r3n_fn_p_stPlayDemo[] __asm__(R3_ASM_NAME("fn_p_stPlayDemo"));
extern char r3n_fn_p_stPortalActivationProcedure[] __asm__(R3_ASM_NAME("fn_p_stPortalActivationProcedure"));
extern char r3n_fn_p_stPrepareMorph[] __asm__(R3_ASM_NAME("fn_p_stPrepareMorph"));
extern char r3n_fn_p_stPrepareMorphMT[] __asm__(R3_ASM_NAME("fn_p_stPrepareMorphMT"));
extern char r3n_fn_p_stProtFunction_3[] __asm__(R3_ASM_NAME("fn_p_stProtFunction_3"));
extern char r3n_fn_p_stR3GetValue[] __asm__(R3_ASM_NAME("fn_p_stR3GetValue"));
extern char r3n_fn_p_stR3SetValue[] __asm__(R3_ASM_NAME("fn_p_stR3SetValue"));
extern char r3n_fn_p_stRLIProcedure[] __asm__(R3_ASM_NAME("fn_p_stRLIProcedure"));
extern char r3n_fn_p_stRLIProcedure2[] __asm__(R3_ASM_NAME("fn_p_stRLIProcedure2"));
extern char r3n_fn_p_stRLITransitionCondition[] __asm__(R3_ASM_NAME("fn_p_stRLITransitionCondition"));
extern char r3n_fn_p_stReadAnalogJoystickMario[] __asm__(R3_ASM_NAME("fn_p_stReadAnalogJoystickMario"));
extern char r3n_fn_p_stRealFunction[] __asm__(R3_ASM_NAME("fn_p_stRealFunction"));
extern char r3n_fn_p_stRealToText[] __asm__(R3_ASM_NAME("fn_p_stRealToText"));
extern char r3n_fn_p_stReinitGraphProcedure[] __asm__(R3_ASM_NAME("fn_p_stReinitGraphProcedure"));
extern char r3n_fn_p_stReportOnSurfaceCondition[] __asm__(R3_ASM_NAME("fn_p_stReportOnSurfaceCondition"));
extern char r3n_fn_p_stReportOnZDMSurfaceCondition[] __asm__(R3_ASM_NAME("fn_p_stReportOnZDMSurfaceCondition"));
extern char r3n_fn_p_stReportThisPerso[] __asm__(R3_ASM_NAME("fn_p_stReportThisPerso"));
extern char r3n_fn_p_stResetCheapCharacterList[] __asm__(R3_ASM_NAME("fn_p_stResetCheapCharacterList"));
extern char r3n_fn_p_stResetLastCollisionActor[] __asm__(R3_ASM_NAME("fn_p_stResetLastCollisionActor"));
extern char r3n_fn_p_stSAV2Condition[] __asm__(R3_ASM_NAME("fn_p_stSAV2Condition"));
extern char r3n_fn_p_stSAV2SaveFunction[] __asm__(R3_ASM_NAME("fn_p_stSAV2SaveFunction"));
extern char r3n_fn_p_stSAV2SaveProcedure[] __asm__(R3_ASM_NAME("fn_p_stSAV2SaveProcedure"));
extern char r3n_fn_p_stSAV2_DoVarsNeedToBeSet[] __asm__(R3_ASM_NAME("fn_p_stSAV2_DoVarsNeedToBeSet"));
extern char r3n_fn_p_stSCT_UltraProcedure[] __asm__(R3_ASM_NAME("fn_p_stSCT_UltraProcedure"));
extern char r3n_fn_p_stSFX_ActivateLightReflection[] __asm__(R3_ASM_NAME("fn_p_stSFX_ActivateLightReflection"));
extern char r3n_fn_p_stSFX_ActivateWaterCircles[] __asm__(R3_ASM_NAME("fn_p_stSFX_ActivateWaterCircles"));
extern char r3n_fn_p_stSHWSetDynShadow[] __asm__(R3_ASM_NAME("fn_p_stSHWSetDynShadow"));
extern char r3n_fn_p_stSHWSetShadowMode[] __asm__(R3_ASM_NAME("fn_p_stSHWSetShadowMode"));
extern char r3n_fn_p_stSOLEdit[] __asm__(R3_ASM_NAME("fn_p_stSOLEdit"));
extern char r3n_fn_p_stSPOChangeSighting[] __asm__(R3_ASM_NAME("fn_p_stSPOChangeSighting"));
extern char r3n_fn_p_stSPORotate[] __asm__(R3_ASM_NAME("fn_p_stSPORotate"));
extern char r3n_fn_p_stSPORotateToIdentity[] __asm__(R3_ASM_NAME("fn_p_stSPORotateToIdentity"));
extern char r3n_fn_p_stSPOSuperimpoed[] __asm__(R3_ASM_NAME("fn_p_stSPOSuperimpoed"));
extern char r3n_fn_p_stSaveCurrentResolution[] __asm__(R3_ASM_NAME("fn_p_stSaveCurrentResolution"));
extern char r3n_fn_p_stSaveCurrentSoundRequest[] __asm__(R3_ASM_NAME("fn_p_stSaveCurrentSoundRequest"));
extern char r3n_fn_p_stSaveGameProcedure[] __asm__(R3_ASM_NAME("fn_p_stSaveGameProcedure"));
extern char r3n_fn_p_stSaveSinusEffectContext[] __asm__(R3_ASM_NAME("fn_p_stSaveSinusEffectContext"));
extern char r3n_fn_p_stScalarOperator[] __asm__(R3_ASM_NAME("fn_p_stScalarOperator"));
extern char r3n_fn_p_stScreenCondition[] __asm__(R3_ASM_NAME("fn_p_stScreenCondition"));
extern char r3n_fn_p_stScreenFunctions[] __asm__(R3_ASM_NAME("fn_p_stScreenFunctions"));
extern char r3n_fn_p_stScreenProc[] __asm__(R3_ASM_NAME("fn_p_stScreenProc"));
extern char r3n_fn_p_stSectorCondition[] __asm__(R3_ASM_NAME("fn_p_stSectorCondition"));
extern char r3n_fn_p_stSelectResolution[] __asm__(R3_ASM_NAME("fn_p_stSelectResolution"));
extern char r3n_fn_p_stSetAnalogJoystickAxes[] __asm__(R3_ASM_NAME("fn_p_stSetAnalogJoystickAxes"));
extern char r3n_fn_p_stSetAnalogJoystickAxes2[] __asm__(R3_ASM_NAME("fn_p_stSetAnalogJoystickAxes2"));
extern char r3n_fn_p_stSetBooleanInArray[] __asm__(R3_ASM_NAME("fn_p_stSetBooleanInArray"));
extern char r3n_fn_p_stSetCenterPosition[] __asm__(R3_ASM_NAME("fn_p_stSetCenterPosition"));
extern char r3n_fn_p_stSetCharacterMaskedForResearch[] __asm__(R3_ASM_NAME("fn_p_stSetCharacterMaskedForResearch"));
extern char r3n_fn_p_stSetCheapCharacterDistance[] __asm__(R3_ASM_NAME("fn_p_stSetCheapCharacterDistance"));
extern char r3n_fn_p_stSetCheapCharacterListAura[] __asm__(R3_ASM_NAME("fn_p_stSetCheapCharacterListAura"));
extern char r3n_fn_p_stSetCheapCharacterMode[] __asm__(R3_ASM_NAME("fn_p_stSetCheapCharacterMode"));
extern char r3n_fn_p_stSetCheapCharacterOptions[] __asm__(R3_ASM_NAME("fn_p_stSetCheapCharacterOptions"));
extern char r3n_fn_p_stSetCheapCharacterPos[] __asm__(R3_ASM_NAME("fn_p_stSetCheapCharacterPos"));
extern char r3n_fn_p_stSetCheapCharacterRefObj[] __asm__(R3_ASM_NAME("fn_p_stSetCheapCharacterRefObj"));
extern char r3n_fn_p_stSetCheapCharacterTimer[] __asm__(R3_ASM_NAME("fn_p_stSetCheapCharacterTimer"));
extern char r3n_fn_p_stSetCinemascopeRatio[] __asm__(R3_ASM_NAME("fn_p_stSetCinemascopeRatio"));
extern char r3n_fn_p_stSetCollSetCollisionFlag[] __asm__(R3_ASM_NAME("fn_p_stSetCollSetCollisionFlag"));
extern char r3n_fn_p_stSetComputationFrequency[] __asm__(R3_ASM_NAME("fn_p_stSetComputationFrequency"));
extern char r3n_fn_p_stSetCoordWP[] __asm__(R3_ASM_NAME("fn_p_stSetCoordWP"));
extern char r3n_fn_p_stSetCurrentValueAsInit[] __asm__(R3_ASM_NAME("fn_p_stSetCurrentValueAsInit"));
extern char r3n_fn_p_stSetDefaultFormatCharacter[] __asm__(R3_ASM_NAME("fn_p_stSetDefaultFormatCharacter"));
extern char r3n_fn_p_stSetDiscreetSpeed[] __asm__(R3_ASM_NAME("fn_p_stSetDiscreetSpeed"));
extern char r3n_fn_p_stSetDopplerEffect[] __asm__(R3_ASM_NAME("fn_p_stSetDopplerEffect"));
extern char r3n_fn_p_stSetGameMode[] __asm__(R3_ASM_NAME("fn_p_stSetGameMode"));
extern char r3n_fn_p_stSetInStereoMode[] __asm__(R3_ASM_NAME("fn_p_stSetInStereoMode"));
extern char r3n_fn_p_stSetLight[] __asm__(R3_ASM_NAME("fn_p_stSetLight"));
extern char r3n_fn_p_stSetLocalLight[] __asm__(R3_ASM_NAME("fn_p_stSetLocalLight"));
extern char r3n_fn_p_stSetLocalLightOnOff[] __asm__(R3_ASM_NAME("fn_p_stSetLocalLightOnOff"));
extern char r3n_fn_p_stSetMaximalValues[] __asm__(R3_ASM_NAME("fn_p_stSetMaximalValues"));
extern char r3n_fn_p_stSetOutlineMode[] __asm__(R3_ASM_NAME("fn_p_stSetOutlineMode"));
extern char r3n_fn_p_stSetPrevMusicFadeOut[] __asm__(R3_ASM_NAME("fn_p_stSetPrevMusicFadeOut"));
extern char r3n_fn_p_stSetPrivilegeActivationZDx[] __asm__(R3_ASM_NAME("fn_p_stSetPrivilegeActivationZDx"));
extern char r3n_fn_p_stSetRadiusWP[] __asm__(R3_ASM_NAME("fn_p_stSetRadiusWP"));
extern char r3n_fn_p_stSetRollOffDistances[] __asm__(R3_ASM_NAME("fn_p_stSetRollOffDistances"));
extern char r3n_fn_p_stSetSOLCoordinates_SOLParam[] __asm__(R3_ASM_NAME("fn_p_stSetSOLCoordinates_SOLParam"));
extern char r3n_fn_p_stSetSOLCoordinates_SPOParam[] __asm__(R3_ASM_NAME("fn_p_stSetSOLCoordinates_SPOParam"));
extern char r3n_fn_p_stSetSPOCoordinates[] __asm__(R3_ASM_NAME("fn_p_stSetSPOCoordinates"));
extern char r3n_fn_p_stSetScrollSpeed[] __asm__(R3_ASM_NAME("fn_p_stSetScrollSpeed"));
extern char r3n_fn_p_stSetTooFarLimit[] __asm__(R3_ASM_NAME("fn_p_stSetTooFarLimit"));
extern char r3n_fn_p_stSetTransparencyZone[] __asm__(R3_ASM_NAME("fn_p_stSetTransparencyZone"));
extern char r3n_fn_p_stSetVSyncWait[] __asm__(R3_ASM_NAME("fn_p_stSetVSyncWait"));
extern char r3n_fn_p_stSetZDxSize[] __asm__(R3_ASM_NAME("fn_p_stSetZDxSize"));
extern char r3n_fn_p_stShadow[] __asm__(R3_ASM_NAME("fn_p_stShadow"));
extern char r3n_fn_p_stShellExecuteProcedure[] __asm__(R3_ASM_NAME("fn_p_stShellExecuteProcedure"));
extern char r3n_fn_p_stSkinMaterialProcedure[] __asm__(R3_ASM_NAME("fn_p_stSkinMaterialProcedure"));
extern char r3n_fn_p_stSortArray[] __asm__(R3_ASM_NAME("fn_p_stSortArray"));
extern char r3n_fn_p_stSoundProcedure[] __asm__(R3_ASM_NAME("fn_p_stSoundProcedure"));
extern char r3n_fn_p_stSoundProcedureChangeVolume[] __asm__(R3_ASM_NAME("fn_p_stSoundProcedureChangeVolume"));
extern char r3n_fn_p_stSoundProcedureChangeVolumeId[] __asm__(R3_ASM_NAME("fn_p_stSoundProcedureChangeVolumeId"));
extern char r3n_fn_p_stSoundProcedurePS2ChangeReverb[] __asm__(R3_ASM_NAME("fn_p_stSoundProcedurePS2ChangeReverb"));
extern char r3n_fn_p_stSoundProcedurePS2SetReverbOn[] __asm__(R3_ASM_NAME("fn_p_stSoundProcedurePS2SetReverbOn"));
extern char r3n_fn_p_stSoundProcedurePause[] __asm__(R3_ASM_NAME("fn_p_stSoundProcedurePause"));
extern char r3n_fn_p_stSoundProcedureResume[] __asm__(R3_ASM_NAME("fn_p_stSoundProcedureResume"));
extern char r3n_fn_p_stSoundProcedureSendRequest[] __asm__(R3_ASM_NAME("fn_p_stSoundProcedureSendRequest"));
extern char r3n_fn_p_stSoundProcedureSetVolume[] __asm__(R3_ASM_NAME("fn_p_stSoundProcedureSetVolume"));
extern char r3n_fn_p_stSoundProcedureStopRequest[] __asm__(R3_ASM_NAME("fn_p_stSoundProcedureStopRequest"));
extern char r3n_fn_p_stStartCine[] __asm__(R3_ASM_NAME("fn_p_stStartCine"));
extern char r3n_fn_p_stStopMorph[] __asm__(R3_ASM_NAME("fn_p_stStopMorph"));
extern char r3n_fn_p_stStringProc[] __asm__(R3_ASM_NAME("fn_p_stStringProc"));
extern char r3n_fn_p_stSubAnimProc[] __asm__(R3_ASM_NAME("fn_p_stSubAnimProc"));
extern char r3n_fn_p_stTakePictureProcedure[] __asm__(R3_ASM_NAME("fn_p_stTakePictureProcedure"));
extern char r3n_fn_p_stTemporalChangeSighting[] __asm__(R3_ASM_NAME("fn_p_stTemporalChangeSighting"));
extern char r3n_fn_p_stTestCheapCharacterList[] __asm__(R3_ASM_NAME("fn_p_stTestCheapCharacterList"));
extern char r3n_fn_p_stTextComparison[] __asm__(R3_ASM_NAME("fn_p_stTextComparison"));
extern char r3n_fn_p_stTextIntegerParameter[] __asm__(R3_ASM_NAME("fn_p_stTextIntegerParameter"));
extern char r3n_fn_p_stTextRealParameter[] __asm__(R3_ASM_NAME("fn_p_stTextRealParameter"));
extern char r3n_fn_p_stTextSuperImposed[] __asm__(R3_ASM_NAME("fn_p_stTextSuperImposed"));
extern char r3n_fn_p_stTextToInt[] __asm__(R3_ASM_NAME("fn_p_stTextToInt"));
extern char r3n_fn_p_stTimeCondition[] __asm__(R3_ASM_NAME("fn_p_stTimeCondition"));
extern char r3n_fn_p_stTimeFunction[] __asm__(R3_ASM_NAME("fn_p_stTimeFunction"));
extern char r3n_fn_p_stTobyDestroy[] __asm__(R3_ASM_NAME("fn_p_stTobyDestroy"));
extern char r3n_fn_p_stTobySetMaterial[] __asm__(R3_ASM_NAME("fn_p_stTobySetMaterial"));
extern char r3n_fn_p_stTobySetTransparency[] __asm__(R3_ASM_NAME("fn_p_stTobySetTransparency"));
extern char r3n_fn_p_stToggleCinemascope[] __asm__(R3_ASM_NAME("fn_p_stToggleCinemascope"));
extern char r3n_fn_p_stTooFarCondition[] __asm__(R3_ASM_NAME("fn_p_stTooFarCondition"));
extern char r3n_fn_p_stTraceProcedure[] __asm__(R3_ASM_NAME("fn_p_stTraceProcedure"));
extern char r3n_fn_p_stNoneProcedure[] __asm__(R3_ASM_NAME("fn_p_stNoneProcedure"));
extern char r3n_fn_p_stTractionFactorFunction[] __asm__(R3_ASM_NAME("fn_p_stTractionFactorFunction"));
extern char r3n_fn_p_stTractionFactorProcedure[] __asm__(R3_ASM_NAME("fn_p_stTractionFactorProcedure"));
extern char r3n_fn_p_stTransparenceProcedure[] __asm__(R3_ASM_NAME("fn_p_stTransparenceProcedure"));
extern char r3n_fn_p_stTravelOnAGraph[] __asm__(R3_ASM_NAME("fn_p_stTravelOnAGraph"));
extern char r3n_fn_p_stTurnPersoProcedure[] __asm__(R3_ASM_NAME("fn_p_stTurnPersoProcedure"));
extern char r3n_fn_p_stTurnProcedure[] __asm__(R3_ASM_NAME("fn_p_stTurnProcedure"));
extern char r3n_fn_p_stTurnToPosition[] __asm__(R3_ASM_NAME("fn_p_stTurnToPosition"));
extern char r3n_fn_p_stUltraOperator[] __asm__(R3_ASM_NAME("fn_p_stUltraOperator"));
extern char r3n_fn_p_stValidityCondition[] __asm__(R3_ASM_NAME("fn_p_stValidityCondition"));
extern char r3n_fn_p_stVectorDotOperator[] __asm__(R3_ASM_NAME("fn_p_stVectorDotOperator"));
extern char r3n_fn_p_stVectorFunction[] __asm__(R3_ASM_NAME("fn_p_stVectorFunction"));
extern char r3n_fn_p_stVectorAndAngle[] __asm__(R3_ASM_NAME("fn_p_stVectorAndAngle"));
extern char r3n_fn_p_stVectorOperations[] __asm__(R3_ASM_NAME("fn_p_stVectorOperations"));
extern char r3n_fn_p_stVectorOperator[] __asm__(R3_ASM_NAME("fn_p_stVectorOperator"));
extern char r3n_fn_p_stVectorScalarOperator[] __asm__(R3_ASM_NAME("fn_p_stVectorScalarOperator"));
extern char r3n_fn_p_stVideoProcedure[] __asm__(R3_ASM_NAME("fn_p_stVideoProcedure"));
extern char r3n_fn_p_stVisualMaterialFunction[] __asm__(R3_ASM_NAME("fn_p_stVisualMaterialFunction"));
extern char r3n_fn_p_stVisualMaterialProcedure[] __asm__(R3_ASM_NAME("fn_p_stVisualMaterialProcedure"));
extern char r3n_fn_p_stWPSetRangeValue[] __asm__(R3_ASM_NAME("fn_p_stWPSetRangeValue"));
extern char r3n_fn_p_stWaterEffect_GenerateImpulse[] __asm__(R3_ASM_NAME("fn_p_stWaterEffect_GenerateImpulse"));
extern char r3n_fn_p_stWaterEffect_GenerateSplash[] __asm__(R3_ASM_NAME("fn_p_stWaterEffect_GenerateSplash"));
extern char r3n_fn_p_stWaterEffect_SetRandomPerturbationGeneration[] __asm__(R3_ASM_NAME("fn_p_stWaterEffect_SetRandomPerturbationGeneration"));
extern char r3n_fn_p_stWayFunction[] __asm__(R3_ASM_NAME("fn_p_stWayFunction"));
extern char r3n_fn_p_stWorldMapProc[] __asm__(R3_ASM_NAME("fn_p_stWorldMapProc"));
extern char r3n_fn_p_stZDDCondition[] __asm__(R3_ASM_NAME("fn_p_stZDDCondition"));
extern char r3n_fn_p_stZDECondition[] __asm__(R3_ASM_NAME("fn_p_stZDECondition"));
extern char r3n_fn_p_stZDMCollideWithObstacle[] __asm__(R3_ASM_NAME("fn_p_stZDMCollideWithObstacle"));
extern char r3n_fn_p_st_ACT_SetDrawFlag[] __asm__(R3_ASM_NAME("fn_p_st_ACT_SetDrawFlag"));
extern char r3n_fn_p_st_AGO_GetHandle[] __asm__(R3_ASM_NAME("fn_p_st_AGO_GetHandle"));
extern char r3n_fn_p_st_ActivationCondition[] __asm__(R3_ASM_NAME("fn_p_st_ActivationCondition"));
extern char r3n_fn_p_st_FormatMC[] __asm__(R3_ASM_NAME("fn_p_st_FormatMC"));
extern char r3n_fn_p_st_GetActiveMainActors[] __asm__(R3_ASM_NAME("fn_p_st_GetActiveMainActors"));
extern char r3n_fn_p_st_GetPadInversions[] __asm__(R3_ASM_NAME("fn_p_st_GetPadInversions"));
extern char r3n_fn_p_st_HandledCondition[] __asm__(R3_ASM_NAME("fn_p_st_HandledCondition"));
extern char r3n_fn_p_st_InputProcedure[] __asm__(R3_ASM_NAME("fn_p_st_InputProcedure"));
extern char r3n_fn_p_st_MultiPlayerFunction[] __asm__(R3_ASM_NAME("fn_p_st_MultiPlayerFunction"));
extern char r3n_fn_p_st_PAD2_Function[] __asm__(R3_ASM_NAME("fn_p_st_PAD2_Function"));
extern char r3n_fn_p_st_PAD2_Procedure[] __asm__(R3_ASM_NAME("fn_p_st_PAD2_Procedure"));
extern char r3n_fn_p_st_RLIFunction[] __asm__(R3_ASM_NAME("fn_p_st_RLIFunction"));
extern char r3n_fn_p_st_SFX_GetLightReflectionStatus[] __asm__(R3_ASM_NAME("fn_p_st_SFX_GetLightReflectionStatus"));
extern char r3n_fn_p_st_SFX_GetWaterCirclesStatus[] __asm__(R3_ASM_NAME("fn_p_st_SFX_GetWaterCirclesStatus"));
extern char r3n_fn_p_st_SFX_IsLightReflectionPossible[] __asm__(R3_ASM_NAME("fn_p_st_SFX_IsLightReflectionPossible"));
extern char r3n_fn_p_st_SFX_IsWaterCirclesPossible[] __asm__(R3_ASM_NAME("fn_p_st_SFX_IsWaterCirclesPossible"));
extern char r3n_fn_p_st_SPO_GetDrawFlag[] __asm__(R3_ASM_NAME("fn_p_st_SPO_GetDrawFlag"));
extern char r3n_fn_p_st_SPO_SetDrawFlag[] __asm__(R3_ASM_NAME("fn_p_st_SPO_SetDrawFlag"));
extern char r3n_fn_p_st_SPO_SetEngineDisplayModeFlag[] __asm__(R3_ASM_NAME("fn_p_st_SPO_SetEngineDisplayModeFlag"));
extern char r3n_fn_p_st_SinusEffect_GetPosition[] __asm__(R3_ASM_NAME("fn_p_st_SinusEffect_GetPosition"));
extern char r3n_fn_p_st_SinusEffect_SetAmplitude[] __asm__(R3_ASM_NAME("fn_p_st_SinusEffect_SetAmplitude"));
extern char r3n_fn_p_st_SinusEffect_SetFreq[] __asm__(R3_ASM_NAME("fn_p_st_SinusEffect_SetFreq"));
extern char r3n_fn_p_st_SinusEffect_SetPreMultiplier[] __asm__(R3_ASM_NAME("fn_p_st_SinusEffect_SetPreMultiplier"));
extern char r3n_fn_p_st_SinusEffect_SetRLIParams[] __asm__(R3_ASM_NAME("fn_p_st_SinusEffect_SetRLIParams"));
extern char r3n_fn_p_st_SinusEffect_SetState[] __asm__(R3_ASM_NAME("fn_p_st_SinusEffect_SetState"));
extern char r3n_fn_p_st_TXT_Function[] __asm__(R3_ASM_NAME("fn_p_st_TXT_Function"));
extern char r3n_fn_p_st_UserEvent_IsSet[] __asm__(R3_ASM_NAME("fn_p_st_UserEvent_IsSet"));
extern char r3n_fn_ucGetDsgVar0To255[] __asm__(R3_ASM_NAME("fn_ucGetDsgVar0To255"));
extern char r3n_fn_ucGetDsgVar0To65535[] __asm__(R3_ASM_NAME("fn_ucGetDsgVar0To65535"));
extern char r3n_fn_ucGetDsgVarAction[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarAction"));
extern char r3n_fn_ucGetDsgVarArray[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarArray"));
extern char r3n_fn_ucGetDsgVarCaps[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarCaps"));
extern char r3n_fn_ucGetDsgVarComport[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarComport"));
extern char r3n_fn_ucGetDsgVarFloat[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarFloat"));
extern char r3n_fn_ucGetDsgVarGameMaterial[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarGameMaterial"));
extern char r3n_fn_ucGetDsgVarGraph[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarGraph"));
extern char r3n_fn_ucGetDsgVarInput[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarInput"));
extern char r3n_fn_ucGetDsgVarInteger[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarInteger"));
extern char r3n_fn_ucGetDsgVarLight[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarLight"));
extern char r3n_fn_ucGetDsgVarList[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarList"));
extern char r3n_fn_ucGetDsgVarPerso[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarPerso"));
extern char r3n_fn_ucGetDsgVarSOLinks[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarSOLinks"));
extern char r3n_fn_ucGetDsgVarSoundEvent[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarSoundEvent"));
extern char r3n_fn_ucGetDsgVarSuperObject[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarSuperObject"));
extern char r3n_fn_ucGetDsgVarText[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarText"));
extern char r3n_fn_ucGetDsgVarVector[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarVector"));
extern char r3n_fn_ucGetDsgVarVisualMaterial[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarVisualMaterial"));
extern char r3n_fn_ucGetDsgVarWayPoint[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarWayPoint"));
extern char r3n_fn_ucGetDsgVar_128To127[] __asm__(R3_ASM_NAME("fn_ucGetDsgVar_128To127"));
extern char r3n_fn_ucGetDsgVar_32768To32767[] __asm__(R3_ASM_NAME("fn_ucGetDsgVar_32768To32767"));
extern char r3n_fn_ucGetFieldAbsoluteAxisZ[] __asm__(R3_ASM_NAME("fn_ucGetFieldAbsoluteAxisZ"));
extern char r3n_fn_ucGetFieldNormSpeed[] __asm__(R3_ASM_NAME("fn_ucGetFieldNormSpeed"));
extern char r3n_fn_ucGetFieldOrientation[] __asm__(R3_ASM_NAME("fn_ucGetFieldOrientation"));
extern char r3n_fn_ucGetFieldPadAnalogForce[] __asm__(R3_ASM_NAME("fn_ucGetFieldPadAnalogForce"));
extern char r3n_fn_ucGetFieldPadGlobalVector[] __asm__(R3_ASM_NAME("fn_ucGetFieldPadGlobalVector"));
extern char r3n_fn_ucGetFieldPadHorizontalAxis[] __asm__(R3_ASM_NAME("fn_ucGetFieldPadHorizontalAxis"));
extern char r3n_fn_ucGetFieldPadRotationAngle[] __asm__(R3_ASM_NAME("fn_ucGetFieldPadRotationAngle"));
extern char r3n_fn_ucGetFieldPadSector[] __asm__(R3_ASM_NAME("fn_ucGetFieldPadSector"));
extern char r3n_fn_ucGetFieldPadTrueAnalogForce[] __asm__(R3_ASM_NAME("fn_ucGetFieldPadTrueAnalogForce"));
extern char r3n_fn_ucGetFieldPadVerticalAxis[] __asm__(R3_ASM_NAME("fn_ucGetFieldPadVerticalAxis"));
extern char r3n_fn_ucGetFieldPosition[] __asm__(R3_ASM_NAME("fn_ucGetFieldPosition"));
extern char r3n_fn_ucGetFieldPrevComportIntell[] __asm__(R3_ASM_NAME("fn_ucGetFieldPrevComportIntell"));
extern char r3n_fn_ucGetFieldPrevComportReflex[] __asm__(R3_ASM_NAME("fn_ucGetFieldPrevComportReflex"));
extern char r3n_fn_ucGetFieldShadowScaleX[] __asm__(R3_ASM_NAME("fn_ucGetFieldShadowScaleX"));
extern char r3n_fn_ucGetFieldShadowScaleY[] __asm__(R3_ASM_NAME("fn_ucGetFieldShadowScaleY"));
extern char r3n_fn_ucGetFieldSpeed[] __asm__(R3_ASM_NAME("fn_ucGetFieldSpeed"));
extern char r3n_fn_ucGetFieldSystemDate[] __asm__(R3_ASM_NAME("fn_ucGetFieldSystemDate"));
extern char r3n_fn_ucGetFieldSystemTime[] __asm__(R3_ASM_NAME("fn_ucGetFieldSystemTime"));
extern char r3n_fn_ucSetDsgVar0To255[] __asm__(R3_ASM_NAME("fn_ucSetDsgVar0To255"));
extern char r3n_fn_ucSetDsgVar0To65535[] __asm__(R3_ASM_NAME("fn_ucSetDsgVar0To65535"));
extern char r3n_fn_ucSetDsgVarAction[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarAction"));
extern char r3n_fn_ucSetDsgVarArray[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarArray"));
extern char r3n_fn_ucSetDsgVarCaps[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarCaps"));
extern char r3n_fn_ucSetDsgVarComport[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarComport"));
extern char r3n_fn_ucSetDsgVarFloat[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarFloat"));
extern char r3n_fn_ucSetDsgVarList[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarList"));
extern char r3n_fn_ucSetDsgVarPerso[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarPerso"));
extern char r3n_fn_ucSetDsgVarPositiveInteger[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarPositiveInteger"));
extern char r3n_fn_ucSetDsgVarSuperObject[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarSuperObject"));
extern char r3n_fn_ucSetDsgVarVector[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarVector"));
extern char r3n_fn_ucSetFieldDefaultFunction[] __asm__(R3_ASM_NAME("fn_ucSetFieldDefaultFunction"));
extern char r3n_fn_ucSetFieldPadAnalogForce[] __asm__(R3_ASM_NAME("fn_ucSetFieldPadAnalogForce"));
extern char r3n_fn_ucSetFieldPadGlobalVector[] __asm__(R3_ASM_NAME("fn_ucSetFieldPadGlobalVector"));
extern char r3n_fn_ucSetFieldPadHorizontalAxis[] __asm__(R3_ASM_NAME("fn_ucSetFieldPadHorizontalAxis"));
extern char r3n_fn_ucSetFieldPadRotationAngle[] __asm__(R3_ASM_NAME("fn_ucSetFieldPadRotationAngle"));
extern char r3n_fn_ucSetFieldPadSector[] __asm__(R3_ASM_NAME("fn_ucSetFieldPadSector"));
extern char r3n_fn_ucSetFieldPadTrueAnalogForce[] __asm__(R3_ASM_NAME("fn_ucSetFieldPadTrueAnalogForce"));
extern char r3n_fn_ucSetFieldPadVerticalAxis[] __asm__(R3_ASM_NAME("fn_ucSetFieldPadVerticalAxis"));
extern char r3n_fn_ucSetFieldShadowScaleX[] __asm__(R3_ASM_NAME("fn_ucSetFieldShadowScaleX"));
extern char r3n_fn_ucSetFieldShadowScaleY[] __asm__(R3_ASM_NAME("fn_ucSetFieldShadowScaleY"));
extern char r3n_fn_vGetFieldTypeFloat[] __asm__(R3_ASM_NAME("fn_vGetFieldTypeFloat"));
extern char r3n_fn_vGetFieldTypeInteger[] __asm__(R3_ASM_NAME("fn_vGetFieldTypeInteger"));
extern char r3n_fn_vGetFieldTypeVector[] __asm__(R3_ASM_NAME("fn_vGetFieldTypeVector"));
extern char r3n_fn_vSetFieldType0To255[] __asm__(R3_ASM_NAME("fn_vSetFieldType0To255"));
AI_tdfnEvalNode AI_g_a_fnEvalNode[42] = {(void *)r3n_fn_p_stEvalKeyWord, (void *)r3n_fn_p_stEvalCondition, (void *)r3n_fn_p_stEvalOperator, (void *)r3n_fn_p_stEvalFunction, (void *)r3n_fn_p_stEvalProcedure, (void *)r3n_fn_p_stEvalMetaAction, (void *)r3n_fn_p_stEvalBeginMacro, (void *)r3n_fn_p_stEvalEndMacro, (void *)r3n_fn_p_stEvalEndOfTree, (void *)r3n_fn_p_stEvalField, (void *)r3n_fn_p_stEvalDsgVarRef, (void *)r3n_fn_p_stEvalDsgVarRef, (void *)r3n_fn_p_stEvalConstant, (void *)r3n_fn_p_stEvalReal, (void *)r3n_fn_p_stEvalButton, (void *)r3n_fn_p_stEvalConstantVector, (void *)r3n_fn_p_stEvalVector, (void *)r3n_fn_p_stEvalMask, (void *)r3n_fn_p_stEvalModuleRef, (void *)r3n_fn_p_stEvalDsgVarId, (void *)r3n_fn_p_stEvalString, (void *)r3n_fn_p_stEvalLipsSynchroRef, (void *)r3n_fn_p_stEvalFamilyRef, (void *)r3n_fn_p_stEvalPersoRef, (void *)r3n_fn_p_stEvalActionRef, (void *)r3n_fn_p_stEvalSuperObjectRef, (void *)r3n_fn_p_stEvalSOLinksRef, (void *)r3n_fn_p_stEvalWayPointRef, (void *)r3n_fn_p_stEvalTextRef, (void *)r3n_fn_p_stEvalComportRef, (void *)r3n_fn_p_stEvalModuleRef, (void *)r3n_fn_p_stEvalSoundEventRef, (void *)r3n_fn_p_stEvalObjectTableRef, (void *)r3n_fn_p_stEvalGameMaterialRef, (void *)r3n_fn_p_stEvalVisualMaterialRef, (void *)r3n_fn_p_stEvalParticleGenerator, (void *)r3n_fn_p_stEvalColor, (void *)r3n_fn_p_stEvalModelRef, (void *)r3n_fn_p_stEvalLight, (void *)r3n_fn_p_stEvalCaps, (void *)r3n_fn_p_stEvalGraph, (void *)r3n_fn_p_stEvalMacro};   /* données+0xf648 */
AI_tdfnEvalNode AI_g_a_fnOperatorTable[291] = {(void *)r3n_fn_p_stScalarOperator, (void *)r3n_fn_p_stScalarOperator, (void *)r3n_fn_p_stScalarOperator, (void *)r3n_fn_p_stScalarOperator, (void *)r3n_fn_p_stScalarOperator, (void *)r3n_fn_p_stScalarOperator, (void *)r3n_fn_p_stAffectOperator, (void *)r3n_fn_p_stAffectOperator, (void *)r3n_fn_p_stAffectOperator, (void *)r3n_fn_p_stAffectOperator, (void *)r3n_fn_p_stAffectOperator, (void *)r3n_fn_p_stAffectOperator, (void *)r3n_fn_p_stAffectOperator, (void *)r3n_fn_p_stDotOperator, (void *)r3n_fn_p_stVectorDotOperator, (void *)r3n_fn_p_stVectorDotOperator, (void *)r3n_fn_p_stVectorDotOperator, (void *)r3n_fn_p_stVectorOperator, (void *)r3n_fn_p_stVectorOperator, (void *)r3n_fn_p_stVectorOperator, (void *)r3n_fn_p_stVectorScalarOperator, (void *)r3n_fn_p_stVectorScalarOperator, (void *)r3n_fn_p_stAffectOperator, (void *)r3n_fn_p_stAffectOperator, (void *)r3n_fn_p_stAffectOperator, (void *)r3n_fn_p_stUltraOperator, (void *)r3n_fn_p_stModelCastOperator, (void *)r3n_fn_p_stArrayOperator, (void *)r3n_fn_p_stAffectOperator, 0 /* code+0x69eec ? : pas en C */, 0 /* code+0x69f20 ? : pas en C */, 0 /* code+0x69d9c ? : pas en C */, 0 /* code+0x69e44 ? : pas en C */, 0 /* code+0x69eec ? : pas en C */, 0 /* code+0x69f20 ? : pas en C */, 0 /* code+0x69f54 ? : pas en C */, 0 /* code+0x69f54 ? : pas en C */, 0 /* code+0x69f54 ? : pas en C */, 0 /* code+0x69f54 ? : pas en C */, 0 /* code+0x69f54 ? : pas en C */, 0 /* code+0x69f54 ? : pas en C */, 0 /* code+0x69f54 ? : pas en C */, 0 /* code+0x69f54 ? : pas en C */, 0 /* code+0x69f54 ? : pas en C */, 0 /* code+0x69f54 ? : pas en C */, 0 /* code+0x69d84 ? : pas en C */, 0 /* code+0x69d8c ? : pas en C */, 0 /* code+0x69d94 ? : pas en C */, 0, (void *)0x2u /* mot non relogé */, (void *)r3n_fn_ucGetFieldPosition, (void *)r3n_fn_ucSetFieldDefaultFunction, (void *)0x2u /* mot non relogé */, (void *)r3n_fn_ucGetFieldOrientation, 0 /* code+0x6c0e0 fn_ucSetFieldOrientation : pas en C */, (void *)0x2u /* mot non relogé */, (void *)r3n_fn_ucGetFieldSpeed, (void *)r3n_fn_ucSetFieldDefaultFunction, (void *)0x1u /* mot non relogé */, (void *)r3n_fn_ucGetFieldNormSpeed, (void *)r3n_fn_ucSetFieldDefaultFunction, (void *)0x2u /* mot non relogé */, (void *)r3n_fn_ucGetFieldAbsoluteAxisZ /* fn_ucGetFieldAbsoluteAxisX : même code */, (void *)r3n_fn_ucSetFieldDefaultFunction, (void *)0x2u /* mot non relogé */, (void *)r3n_fn_ucGetFieldAbsoluteAxisZ /* fn_ucGetFieldAbsoluteAxisY : même code */, (void *)r3n_fn_ucSetFieldDefaultFunction, (void *)0x2u /* mot non relogé */, (void *)r3n_fn_ucGetFieldAbsoluteAxisZ, (void *)r3n_fn_ucSetFieldDefaultFunction, (void *)0x3u /* mot non relogé */, (void *)r3n_fn_ucGetFieldPrevComportIntell, (void *)r3n_fn_ucSetFieldDefaultFunction, (void *)0x3u /* mot non relogé */, (void *)r3n_fn_ucGetFieldPrevComportReflex, (void *)r3n_fn_ucSetFieldDefaultFunction, (void *)0x1u /* mot non relogé */, (void *)r3n_fn_ucGetFieldShadowScaleX, (void *)r3n_fn_ucSetFieldShadowScaleX, (void *)0x1u /* mot non relogé */, (void *)r3n_fn_ucGetFieldShadowScaleY, (void *)r3n_fn_ucSetFieldShadowScaleY, (void *)0x2u /* mot non relogé */, (void *)r3n_fn_ucGetFieldPadGlobalVector, (void *)r3n_fn_ucSetFieldPadGlobalVector, 0, (void *)r3n_fn_ucGetFieldPadHorizontalAxis, (void *)r3n_fn_ucSetFieldPadHorizontalAxis, 0, (void *)r3n_fn_ucGetFieldPadVerticalAxis, (void *)r3n_fn_ucSetFieldPadVerticalAxis, (void *)0x1u /* mot non relogé */, (void *)r3n_fn_ucGetFieldPadAnalogForce, (void *)r3n_fn_ucSetFieldPadAnalogForce, (void *)0x1u /* mot non relogé */, (void *)r3n_fn_ucGetFieldPadTrueAnalogForce, (void *)r3n_fn_ucSetFieldPadTrueAnalogForce, (void *)0x1u /* mot non relogé */, (void *)r3n_fn_ucGetFieldPadRotationAngle, (void *)r3n_fn_ucSetFieldPadRotationAngle, 0, (void *)r3n_fn_ucGetFieldPadSector, (void *)r3n_fn_ucSetFieldPadSector, 0, (void *)r3n_fn_ucGetFieldSystemDate, 0 /* code+0x6b170 fn_ucSetFieldSystemDate : pas en C */, 0, (void *)r3n_fn_ucGetFieldSystemTime, 0 /* code+0x6b030 fn_ucSetFieldSystemTime : pas en C */, (void *)0x6u /* mot non relogé */, (void *)r3n_fn_vGetFieldTypeInteger, (void *)r3n_fn_vSetFieldType0To255 /* fn_vSetFieldTypeInteger : même code */, (void *)0x8u /* mot non relogé */, (void *)r3n_fn_vGetFieldTypeFloat, (void *)r3n_fn_vGetFieldTypeFloat /* fn_vSetFieldTypeFloat : même code */, (void *)0x15u /* mot non relogé */, (void *)r3n_fn_vGetFieldTypeVector, (void *)r3n_fn_vGetFieldTypeVector /* fn_vSetFieldTypeVector : même code */, (void *)0x22u /* mot non relogé */, (void *)r3n_fn_vGetFieldTypeVector /* fn_vGetFieldTypeComport : même code */, (void *)r3n_fn_vGetFieldTypeVector /* fn_vSetFieldTypeComport : même code */, (void *)0x3u /* mot non relogé */, (void *)r3n_fn_vGetFieldTypeInteger /* fn_vGetFieldType0To255 : même code */, (void *)r3n_fn_vSetFieldType0To255, (void *)0x1u /* mot non relogé */, (void *)r3n_fn_ucGetDsgVar_128To127 /* fn_ucGetDsgVarBoolean : même code */, (void *)r3n_fn_ucSetDsgVar0To255 /* fn_ucSetDsgVarBoolean : même code */, (void *)0x2u /* mot non relogé */, (void *)r3n_fn_ucGetDsgVar_128To127, (void *)r3n_fn_ucSetDsgVar0To255 /* fn_ucSetDsgVar_128To127 : même code */, (void *)0x3u /* mot non relogé */, (void *)r3n_fn_ucGetDsgVar0To255, (void *)r3n_fn_ucSetDsgVar0To255, (void *)0x4u /* mot non relogé */, (void *)r3n_fn_ucGetDsgVar_32768To32767, (void *)r3n_fn_ucSetDsgVar0To65535 /* fn_ucSetDsgVar_32768To32767 : même code */, (void *)0x5u /* mot non relogé */, (void *)r3n_fn_ucGetDsgVar0To65535, (void *)r3n_fn_ucSetDsgVar0To65535, (void *)0x6u /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarInteger, (void *)r3n_fn_ucSetDsgVarPositiveInteger /* fn_ucSetDsgVarInteger : même code */, (void *)0x7u /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarInteger /* fn_ucGetDsgVarPositiveInteger : même code */, (void *)r3n_fn_ucSetDsgVarPositiveInteger, (void *)0x8u /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarFloat, (void *)r3n_fn_ucSetDsgVarFloat, (void *)0x15u /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarVector, (void *)r3n_fn_ucSetDsgVarVector, (void *)0xcu /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarList, (void *)r3n_fn_ucSetDsgVarList, (void *)0x22u /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarComport, (void *)r3n_fn_ucSetDsgVarComport, (void *)0x18u /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarAction, (void *)r3n_fn_ucSetDsgVarAction, (void *)0x2cu /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarCaps, (void *)r3n_fn_ucSetDsgVarCaps, (void *)0x19u /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarInput, (void *)r3n_fn_ucSetDsgVarAction /* fn_ucSetDsgVarInput : même code */, (void *)0x21u /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarSoundEvent, (void *)r3n_fn_ucSetDsgVarAction /* fn_ucSetDsgVarSoundEvent : même code */, (void *)0x2bu /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarLight, (void *)r3n_fn_ucSetDsgVarAction /* fn_ucSetDsgVarLight : même code */, (void *)0x26u /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarGameMaterial, (void *)r3n_fn_ucSetDsgVarComport /* fn_ucSetDsgVarGameMaterial : même code */, (void *)0x27u /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarVisualMaterial, (void *)r3n_fn_ucSetDsgVarComport /* fn_ucSetDsgVarVisualMaterial : même code */, (void *)0xbu /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarPerso, (void *)r3n_fn_ucSetDsgVarPerso, (void *)0xau /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarWayPoint, (void *)r3n_fn_ucSetDsgVarAction /* fn_ucSetDsgVarWayPoint : même code */, (void *)0x2du /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarGraph, (void *)r3n_fn_ucSetDsgVarAction /* fn_ucSetDsgVarGraph : même code */, (void *)0x24u /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarText, (void *)r3n_fn_ucSetDsgVarCaps /* fn_ucSetDsgVarText : même code */, (void *)0x1eu /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarSuperObject, (void *)r3n_fn_ucSetDsgVarSuperObject, (void *)0x2eu /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarSOLinks, (void *)r3n_fn_ucSetDsgVarSuperObject /* fn_ucSetDsgVarSOLinks : même code */, (void *)0x2au /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray, (void *)0x2au /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray, (void *)0x2au /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray, (void *)0x2au /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray, (void *)0x2au /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray, (void *)0x2au /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray, (void *)0x2au /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray, (void *)0x2au /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray, (void *)0x2au /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray, (void *)0x2au /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray, (void *)0x2au /* mot non relogé */, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray, 0 /* code+0x71f54 ? : pas en C */, 0 /* code+0x71f28 ? : pas en C */, 0 /* code+0x71f28 ? : pas en C */, 0 /* code+0x71f38 ? : pas en C */, 0 /* code+0x71f38 ? : pas en C */, 0 /* code+0x71f38 ? : pas en C */, 0 /* code+0x71f38 ? : pas en C */, 0 /* code+0x71f28 ? : pas en C */, 0 /* code+0x71f28 ? : pas en C */, 0 /* code+0x71f28 ? : pas en C */, 0 /* code+0x71f28 ? : pas en C */, 0 /* code+0x71f38 ? : pas en C */, 0 /* code+0x71f38 ? : pas en C */, 0 /* code+0x71f38 ? : pas en C */, 0 /* code+0x71f38 ? : pas en C */, 0 /* code+0x71f54 ? : pas en C */, 0 /* code+0x71f54 ? : pas en C */, 0 /* code+0x71f54 ? : pas en C */, 0 /* code+0x71f54 ? : pas en C */, 0 /* code+0x71f54 ? : pas en C */, 0 /* code+0x71f54 ? : pas en C */, 0 /* code+0x71f54 ? : pas en C */, 0 /* code+0x71f38 ? : pas en C */, 0 /* code+0x71f38 ? : pas en C */, 0 /* code+0x71f54 ? : pas en C */, (void *)";9" /* chaîne de la section de code, code+0x71ef0 */, 0 /* code+0x71ec4 ? : pas en C */, 0 /* code+0x71ec4 ? : pas en C */, 0 /* code+0x71ed4 ? : pas en C */, 0 /* code+0x71ed4 ? : pas en C */, 0 /* code+0x71ed4 ? : pas en C */, 0 /* code+0x71ed4 ? : pas en C */, 0 /* code+0x71ec4 ? : pas en C */, 0 /* code+0x71ec4 ? : pas en C */, 0 /* code+0x71ec4 ? : pas en C */, 0 /* code+0x71ec4 ? : pas en C */, 0 /* code+0x71ed4 ? : pas en C */, 0 /* code+0x71ed4 ? : pas en C */, 0 /* code+0x71ed4 ? : pas en C */, 0 /* code+0x71ed4 ? : pas en C */, (void *)";9" /* chaîne de la section de code, code+0x71ef0 */, (void *)";9" /* chaîne de la section de code, code+0x71ef0 */, (void *)";9" /* chaîne de la section de code, code+0x71ef0 */, (void *)";9" /* chaîne de la section de code, code+0x71ef0 */, (void *)";9" /* chaîne de la section de code, code+0x71ef0 */, (void *)";9" /* chaîne de la section de code, code+0x71ef0 */, (void *)";9" /* chaîne de la section de code, code+0x71ef0 */, 0 /* code+0x71ed4 ? : pas en C */, 0 /* code+0x71ed4 ? : pas en C */, (void *)";9" /* chaîne de la section de code, code+0x71ef0 */, 0, 0, (void *)0x3f800000u /* mot non relogé */, 0 /* code+0x73d88 ? : pas en C */, (void *)"H" /* chaîne de la section de code, code+0x73d20 */, 0 /* code+0x73d24 ? : pas en C */, 0 /* code+0x73d34 ? : pas en C */, 0 /* code+0x73d2c ? : pas en C */, 0 /* code+0x73d50 ? : pas en C */, 0 /* code+0x73d6c ? : pas en C */, 0 /* code+0x73d94 ? : pas en C */};   /* données+0xf1bc */
AI_tdstFunctionTableEntry AI_g_a_stConditionTable[178] = {{(void *)r3n_fn_p_stBooleanCondition}, {(void *)r3n_fn_p_stBooleanCondition}, {(void *)r3n_fn_p_stBooleanCondition}, {(void *)r3n_fn_p_stBooleanCondition}, {(void *)r3n_fn_p_stComparisonCondition}, {(void *)r3n_fn_p_stComparisonCondition}, {(void *)r3n_fn_p_stComparisonCondition}, {(void *)r3n_fn_p_stComparisonCondition}, {(void *)r3n_fn_p_stComparisonCondition}, {(void *)r3n_fn_p_stComparisonCondition}, {(void *)r3n_fn_p_stZDDCondition}, {(void *)r3n_fn_p_stZDDCondition}, {(void *)r3n_fn_p_stZDDCondition}, {(void *)r3n_fn_p_stZDDCondition}, {(void *)r3n_fn_p_stZDDCondition}, {(void *)r3n_fn_p_stZDECondition}, {(void *)r3n_fn_p_stZDECondition}, {(void *)r3n_fn_p_stZDECondition}, {(void *)r3n_fn_p_stZDECondition}, {(void *)r3n_fn_p_stZDECondition}, {(void *)r3n_fn_p_stZDECondition}, {(void *)r3n_fn_p_stZDECondition}, {(void *)r3n_fn_p_stZDECondition}, {(void *)r3n_fn_p_stZDECondition}, {(void *)r3n_fn_p_stZDECondition}, {(void *)r3n_fn_p_stZDECondition}, {(void *)r3n_fn_p_stZDECondition}, {(void *)r3n_fn_p_stReportOnSurfaceCondition, 0x1u}, {(void *)r3n_fn_p_stReportOnSurfaceCondition, 0x1u}, {(void *)r3n_fn_p_stReportOnSurfaceCondition, 0x1u}, {(void *)r3n_fn_p_stReportOnSurfaceCondition, 0x1u}, {(void *)r3n_fn_p_stReportOnSurfaceCondition, 0x1u}, {(void *)r3n_fn_p_stReportOnSurfaceCondition, 0x1u}, {(void *)r3n_fn_p_stReportThisPerso, 0x1u}, {(void *)r3n_fn_p_stReportOnZDMSurfaceCondition, 0x1u}, {(void *)r3n_fn_p_stReportOnZDMSurfaceCondition, 0x1u}, {(void *)r3n_fn_p_stReportOnZDMSurfaceCondition, 0x1u}, {(void *)r3n_fn_p_stReportOnZDMSurfaceCondition, 0x1u}, {(void *)r3n_fn_p_stListCondition}, {(void *)r3n_fn_p_stListCondition}, {(void *)r3n_fn_p_stListCondition}, {(void *)r3n_fn_p_stListCondition}, {(void *)r3n_fn_p_st_UserEvent_IsSet}, {(void *)r3n_fn_p_st_UserEvent_IsSet}, {(void *)r3n_fn_p_st_UserEvent_IsSet}, {(void *)r3n_fn_p_stButtonCondition}, {(void *)r3n_fn_p_stButtonCondition}, {(void *)r3n_fn_p_stButtonCondition}, {(void *)r3n_fn_p_stButtonCondition}, {(void *)r3n_fn_p_stTimeCondition}, {(void *)r3n_fn_p_stValidityCondition}, {(void *)r3n_fn_p_stValidityCondition}, {(void *)r3n_fn_p_stValidityCondition}, {(void *)r3n_fn_p_stValidityCondition}, {(void *)r3n_fn_p_stValidityCondition}, {(void *)r3n_fn_p_stValidityCondition}, {(void *)r3n_fn_p_stValidityCondition}, {(void *)r3n_fn_p_stValidityCondition}, {(void *)r3n_fn_p_stSectorCondition, 0x1u}, {(void *)r3n_fn_p_st_ActivationCondition, 0x1u}, {(void *)r3n_fn_p_st_HandledCondition}, {(void *)r3n_fn_p_stAlw_IsMine, 0x1u}, {(void *)r3n_fn_p_stLightCondition, 0x1u}, {(void *)r3n_fn_p_stLightCondition, 0x1u}, {(void *)r3n_fn_p_stLightCondition, 0x1u}, {(void *)r3n_fn_p_stRLITransitionCondition}, {(void *)r3n_fn_p_stAlwaysActiveCond, 0x1u}, {(void *)r3n_fn_p_stAlwaysActiveCond, 0x1u}, {(void *)r3n_fn_p_stInputCondition}, {(void *)r3n_fn_p_stInputCondition}, {(void *)r3n_fn_p_stSAV2Condition}, {(void *)r3n_fn_p_stScreenCondition}, {(void *)r3n_fn_p_stScreenCondition}, {(void *)r3n_fn_p_stZDMCollideWithObstacle, 0x1u}, {(void *)r3n_fn_p_stZDMCollideWithObstacle, 0x1u}, {(void *)r3n_fn_p_stZDMCollideWithObstacle, 0x1u}, {(void *)r3n_fn_p_stZDMCollideWithObstacle, 0x1u}, {(void *)r3n_fn_p_stMiscCondition}, {(void *)r3n_fn_p_stMiscCondition}, {(void *)r3n_fn_p_stMiscCondition}, {(void *)r3n_fn_p_stMiscCondition}, {(void *)r3n_fn_p_stMiscCondition}, {(void *)r3n_fn_p_stCheckAnimEnd, 0x1u}, {(void *)r3n_fn_p_stMiscCondition}, {(void *)r3n_fn_p_stMiscCondition}, {(void *)r3n_fn_p_stMiscCondition}, {(void *)r3n_fn_p_stCollisionWP}, {(void *)r3n_fn_p_stCustomBitsCond, 0x1u}, {(void *)r3n_fn_p_stIsPersoActive}, {(void *)r3n_fn_p_stCheckAnimEnd, 0x1u}, {(void *)r3n_fn_p_stCustomBitsCond, 0x1u}, {(void *)r3n_fn_p_stMechanicOption, 0x1u}, {(void *)r3n_fn_p_stMechanicOption, 0x1u}, {(void *)r3n_fn_p_stMechanicOption, 0x1u}, {(void *)r3n_fn_p_stMechanicOption, 0x1u}, {(void *)r3n_fn_p_stMechanicOption, 0x1u}, {(void *)r3n_fn_p_stMechanicOption, 0x1u}, {(void *)r3n_fn_p_stMechanicOption, 0x1u}, {(void *)r3n_fn_p_stMechanicOption, 0x1u}, {(void *)r3n_fn_p_stMechanicOption, 0x1u}, {(void *)r3n_fn_p_stMechanicOption, 0x1u}, {(void *)r3n_fn_p_stMechanicOption, 0x1u}, {(void *)r3n_fn_p_stMechanicOption, 0x1u}, {(void *)r3n_fn_p_stMechanicOption, 0x1u}, {(void *)r3n_fn_p_stMechanicOption, 0x1u}, {(void *)r3n_fn_p_stMechanicOption, 0x1u}, {(void *)r3n_fn_p_stMechanicOption, 0x1u}, {(void *)r3n_fn_p_stMechanicOption, 0x1u}, {(void *)r3n_fn_p_stMechanicOption, 0x1u}, {(void *)r3n_fn_p_stMechanicOption, 0x1u}, {(void *)r3n_fn_p_stMechanicOption, 0x1u}, {(void *)r3n_fn_p_stMechanicOption, 0x1u}, {(void *)r3n_fn_p_stMechanicOption, 0x1u}, {(void *)r3n_fn_p_stMechanicOption, 0x1u}, {(void *)r3n_fn_p_stMechanicOption, 0x1u}, {(void *)r3n_fn_p_stNullVector}, {(void *)r3n_fn_p_stHierarchySon, 0x1u}, {(void *)r3n_fn_p_stIsMorphing, 0x1u}, {(void *)r3n_fn_p_stCheckAnimEnd, 0x1u}, {(void *)r3n_fn_p_stCheckAnimSmooth, 0x1u}, {(void *)r3n_fn_p_stCheckCapabilities, 0x1u}, {(void *)r3n_fn_p_stCheckCapabilities, 0x1u}, {(void *)r3n_fn_p_stCheckCapabilities, 0x1u}, {(void *)r3n_fn_p_stCheckCapabilities, 0x1u}, {(void *)r3n_fn_p_stCheckCapabilities, 0x1u}, {(void *)r3n_fn_p_stCheckCapabilities, 0x1u}, {(void *)r3n_fn_p_stDummyCondition, 0x1u}, {(void *)r3n_fn_p_stIsCollisionFlag, 0x1u}, {(void *)r3n_fn_p_stIsCollisionFlag, 0x1u}, {(void *)r3n_fn_p_stIsCollisionFlag, 0x1u}, {(void *)r3n_fn_p_stIsCollisionFlag, 0x1u}, {(void *)r3n_fn_p_stIsCollisionFlag, 0x1u}, {(void *)r3n_fn_p_stIsOf, 0x1u}, {(void *)r3n_fn_p_stIsOf, 0x1u}, {(void *)r3n_fn_p_stAJoypadIsConnected, 0x1u}, {(void *)r3n_fn_p_stAKeyJustPressed}, {(void *)r3n_fn_p_stAButtonPadJustPressed}, {(void *)r3n_fn_p_stDemoCondition, 0x1u}, {(void *)r3n_fn_p_stDummyCondition}, {(void *)r3n_fn_p_stTooFarCondition, 0x1u}, {(void *)r3n_fn_p_stCheckSubAnim, 0x1u}, {(void *)r3n_fn_p_stCheckCustomBitSubAnim, 0x1u}, {(void *)r3n_fn_p_stCheckSubAnim, 0x1u}, {(void *)r3n_fn_p_stCheckSubAnim, 0x1u}, {(void *)r3n_fn_p_stComparisonOfObjectsCondition}, {(void *)r3n_fn_p_stButtonCondition}, {(void *)r3n_fn_p_stButtonCondition}, {(void *)r3n_fn_p_stButtonCondition}, {(void *)r3n_fn_p_stButtonCondition}, {(void *)r3n_fn_p_stCineIsPlaying}, {(void *)r3n_fn_p_stLoadInProgress}, {(void *)r3n_fn_p_stCheckSAV2LastError}, {(void *)r3n_fn_p_stCheckMCStatus}, {(void *)r3n_CAM_fn_p_stIs, 0x1u}, {(void *)r3n_CAM_fn_p_stIs, 0x1u}, {(void *)r3n_CAM_fn_p_stIs, 0x1u}, {(void *)r3n_CAM_fn_p_stIs, 0x1u}, {(void *)r3n_CAM_fn_p_stIs, 0x1u}, {(void *)r3n_CAM_fn_p_stIs, 0x1u}, {(void *)r3n_CAM_fn_p_stIs, 0x1u}, {(void *)r3n_CAM_fn_p_stIs, 0x1u}, {(void *)r3n_CAM_fn_p_stIs, 0x1u}, {(void *)r3n_CAM_fn_p_stIs, 0x1u}, {(void *)r3n_CAM_fn_p_stIs, 0x1u}, {(void *)r3n_CAM_fn_p_stIs, 0x1u}, {(void *)r3n_CAM_fn_p_stIs, 0x1u}, {(void *)r3n_CAM_fn_p_stIs, 0x1u}, {(void *)r3n_CAM_fn_p_stIs, 0x1u}, {(void *)r3n_CAM_fn_p_stIs, 0x1u}, {(void *)r3n_CAM_fn_p_stIs, 0x1u}, {(void *)r3n_CAM_fn_p_stIs, 0x1u}, {(void *)r3n_CAM_fn_p_stIs, 0x1u}, {(void *)r3n_CAM_fn_p_stIs, 0x1u}, {(void *)r3n_CAM_fn_p_stIs, 0x1u}, {(void *)r3n_fn_p_stIsInStereoMode}, {(void *)r3n_fn_p_stIsTypePlaying}, {(void *)r3n_fn_p_stIsTypePlaying}, {(void *)r3n_fn_p_stIsEventValid}};   /* données+0xb700 */
AI_tdstFunctionTableEntry AI_g_a_stFunctionTable[452] = {{(void *)r3n_fn_p_stGetPersoAbsolutePosition, 0x1u}, {(void *)r3n_fn_p_stGetMyAbsolutePosition}, {(void *)r3n_fn_p_stDistanceFunction, 0x1u}, {(void *)r3n_fn_p_stDistanceToPerso, 0x1u}, {(void *)r3n_fn_p_stDistanceFunction, 0x1u}, {(void *)r3n_fn_p_stDistanceFunction, 0x1u}, {(void *)r3n_fn_p_stDistanceFunction, 0x1u}, {(void *)r3n_fn_p_stDistanceFunction, 0x1u}, {(void *)r3n_fn_p_stDistanceFunction, 0x1u}, {(void *)r3n_fn_p_stDistanceFunction, 0x1u}, {(void *)r3n_fn_p_stDistanceToPersoCenter, 0x1u}, {(void *)r3n_fn_p_stDistanceFunction, 0x1u}, {(void *)r3n_fn_p_stDistanceFunction, 0x1u}, {(void *)r3n_fn_p_stDistanceFunction, 0x1u}, {(void *)r3n_fn_p_stDistanceFunction, 0x1u}, {(void *)r3n_fn_p_stDistanceFunction, 0x1u}, {(void *)r3n_fn_p_stDistanceFunction, 0x1u}, {(void *)r3n_fn_p_stGetRadiusWP}, {0 /* code+0x3d830 fn_p_stInterpolationBt3WP : pas en C */, 0x1u}, {0 /* code+0x3e380 fn_p_stBezierBt3WP : pas en C */, 0x1u}, {(void *)r3n_fn_p_stDistanceFunction, 0x1u}, {(void *)r3n_fn_p_stGetWpAbsolutePosition}, {(void *)r3n_fn_p_stMathFunctionInt}, {(void *)r3n_fn_p_stMathFunctionInt}, {(void *)r3n_fn_p_stMathFunctionReal}, {(void *)r3n_fn_p_stMathFunctionReal}, {(void *)r3n_fn_p_stMathFunctionReal}, {(void *)r3n_fn_p_stMathFunctionReal}, {(void *)r3n_fn_p_stMathFunctionReal}, {(void *)r3n_fn_p_stMathFunctionReal}, {(void *)r3n_fn_p_stMathFunctionReal}, {(void *)r3n_fn_p_stMathFunctionReal}, {(void *)r3n_fn_p_stMathFunctionReal}, {(void *)r3n_fn_p_stMathFunctionReal}, {(void *)r3n_fn_p_stMathAbsoluteValue}, {(void *)r3n_fn_p_stMathFunctionReal}, {(void *)r3n_fn_p_stMathFunctionReal}, {(void *)r3n_fn_p_stMathFunctionReal}, {(void *)r3n_fn_p_stMathFunctionReal}, {(void *)r3n_fn_p_stMathTernarReal}, {(void *)r3n_fn_p_stMathTernarReal}, {(void *)r3n_fn_p_stMathTernarReal}, {(void *)r3n_fn_p_stMathTernarReal}, {(void *)r3n_fn_p_stMathTernarReal}, {(void *)r3n_fn_p_stMathTernarReal}, {(void *)r3n_fn_p_stRealFunction}, {(void *)r3n_fn_p_stHitPointsAndHitPointsMaxFunction}, {(void *)r3n_fn_p_stHitPointsAndHitPointsMaxFunction}, {(void *)r3n_fn_p_stHitPointsAndHitPointsMaxFunction}, {(void *)r3n_fn_p_stHitPointsAndHitPointsMaxFunction}, {(void *)r3n_fn_p_stHitPointsAndHitPointsMaxFunction}, {(void *)r3n_fn_p_stHitPointsAndHitPointsMaxFunction}, {(void *)r3n_fn_p_stListFunction}, {(void *)r3n_fn_p_stListFunction}, {(void *)r3n_fn_p_stLocalToGlobal, 0x1u}, {(void *)r3n_fn_p_stGlobalToLocal, 0x1u}, {(void *)r3n_fn_p_stLocalToGlobal, 0x1u}, {(void *)r3n_fn_p_stGlobalToLocal, 0x1u}, {0 /* code+0x3c8b0 fn_p_stDummyFunction : pas en C */, 0x1u}, {0 /* code+0x3c8b0 fn_p_stDummyFunction : pas en C */, 0x1u}, {0 /* code+0x3c8b0 fn_p_stDummyFunction : pas en C */, 0x1u}, {0 /* code+0x3c8b0 fn_p_stDummyFunction : pas en C */, 0x1u}, {(void *)r3n_fn_p_st_SPO_GetDrawFlag}, {(void *)r3n_fn_p_GetCollidedSPO, 0x1u}, {(void *)r3n_fn_p_GetCollidedSPO, 0x1u}, {(void *)r3n_fn_p_GetCollidedSPO, 0x1u}, {(void *)r3n_fn_p_stTimeFunction}, {(void *)r3n_fn_p_stTimeFunction}, {(void *)r3n_fn_p_stGetDTFunction}, {(void *)r3n_fn_p_stGetFrameLength}, {(void *)r3n_fn_p_stInputFunction}, {(void *)r3n_fn_p_stInputFunction}, {(void *)r3n_fn_p_stInputFunction}, {(void *)r3n_fn_p_stInputFunction}, {(void *)r3n_fn_p_stInputFunction}, {(void *)r3n_fn_p_stInputFunction}, {(void *)r3n_fn_p_stInputFunction}, {(void *)r3n_fn_p_stCode4VitessePadAnalogique, 0x1u}, {(void *)r3n_fn_p_stMiscFunction}, {(void *)r3n_fn_p_stMiscFunction}, {(void *)r3n_fn_p_stMiscFunction}, {(void *)r3n_fn_p_stMiscFunction}, {0 /* code+0x3b280 fn_p_stProtFunction_1 : pas en C */}, {0 /* code+0x3b1f0 fn_p_stProtFunction_2 : pas en C */}, {(void *)r3n_fn_p_stProtFunction_3}, {0 /* code+0x3b0d0 fn_p_stProtFunction_4 : pas en C */}, {0 /* code+0x3b040 fn_p_stProtFunction_5 : pas en C */}, {(void *)r3n_fn_p_stColorFunction}, {(void *)r3n_fn_p_stColorFunction}, {(void *)r3n_fn_p_stColorFunction}, {(void *)r3n_fn_p_stColorFunction}, {(void *)r3n_fn_p_stColorFunction}, {(void *)r3n_fn_p_stColorFunction}, {(void *)r3n_fn_p_stColorFunction}, {(void *)r3n_fn_p_stColorFunction}, {(void *)r3n_fn_p_stColorFunction}, {(void *)r3n_fn_p_stColorFunction}, {(void *)r3n_fn_p_stColorFunction}, {(void *)r3n_fn_p_stVisualMaterialFunction}, {(void *)r3n_fn_p_stVisualMaterialFunction}, {(void *)r3n_fn_p_stVisualMaterialFunction}, {(void *)r3n_fn_p_stVisualMaterialFunction}, {(void *)r3n_fn_p_stVisualMaterialFunction}, {(void *)r3n_fn_p_stVisualMaterialFunction}, {(void *)r3n_fn_p_stVisualMaterialFunction}, {(void *)r3n_fn_p_stVisualMaterialFunction}, {(void *)r3n_fn_p_stVisualMaterialFunction}, {(void *)r3n_fn_p_st_MultiPlayerFunction}, {(void *)r3n_fn_p_st_MultiPlayerFunction}, {(void *)r3n_fn_p_st_MultiPlayerFunction}, {(void *)r3n_fn_p_st_GetActiveMainActors}, {(void *)r3n_fn_p_st_GetPadInversions}, {(void *)r3n_fn_p_st_GetPadInversions}, {(void *)r3n_fn_p_st_RLIFunction}, {(void *)r3n_fn_p_st_PAD2_Function}, {(void *)r3n_fn_p_st_PAD2_Function}, {(void *)r3n_fn_p_st_PAD2_Function}, {(void *)r3n_fn_p_st_PAD2_Function}, {(void *)r3n_fn_p_st_PAD2_Function}, {(void *)r3n_fn_p_st_PAD2_Function}, {(void *)r3n_fn_p_st_PAD2_Function}, {(void *)r3n_fn_p_stInputFunction}, {(void *)r3n_fn_p_st_TXT_Function}, {(void *)r3n_fn_p_stInputFunction}, {(void *)r3n_fn_p_stInputFunction}, {(void *)r3n_fn_p_stInputFunction}, {(void *)r3n_fn_p_stInputFunction}, {(void *)r3n_fn_p_stInputFunction}, {(void *)r3n_fn_p_stSAV2SaveFunction}, {(void *)r3n_fn_p_stSAV2SaveFunction}, {(void *)r3n_fn_p_stSAV2SaveFunction}, {(void *)r3n_fn_p_stSAV2SaveFunction}, {(void *)r3n_fn_p_stSAV2SaveFunction}, {(void *)r3n_fn_p_stGetTransitionSectorIDFunction}, {(void *)r3n_fn_p_stFFBFunctions}, {(void *)r3n_fn_p_stFFBFunctions}, {(void *)r3n_fn_p_stFFBFunctions}, {(void *)r3n_fn_p_stCreateCheapCharacterList, 0x1u}, {(void *)r3n_fn_p_stTestCheapCharacterList}, {(void *)r3n_fn_p_stGetCheapCharacter}, {(void *)r3n_fn_p_stGetCheapCharacter}, {(void *)r3n_fn_p_stGetCheapCharacter}, {(void *)r3n_fn_p_stCode4PointsDeMagie}, {(void *)r3n_fn_p_stCode4PointsDeMagie}, {(void *)r3n_fn_p_stCode4PointsDeMagie}, {(void *)r3n_fn_p_stCode4PointsDeMagie}, {(void *)r3n_fn_p_stCode4PointsDeMagie}, {(void *)r3n_fn_p_stCode4PointsDeMagie}, {(void *)r3n_fn_p_stCode4PointsDair}, {(void *)r3n_fn_p_stCode4PointsDair}, {(void *)r3n_fn_p_stCode4PointsDair}, {(void *)r3n_fn_p_stCode4PointsDair}, {(void *)r3n_fn_p_stCode4PointsDair}, {(void *)r3n_fn_p_stCode4PointsDair}, {(void *)r3n_fn_p_stCode4PersoLePlusProche, 0x1u}, {(void *)r3n_fn_p_stCode4PersoLePlusProche, 0x1u}, {(void *)r3n_fn_p_stGetNearestActorInCurrentSector, 0x1u}, {(void *)r3n_fn_p_stGetNearestActorInCurrentSector, 0x1u}, {(void *)r3n_fn_p_stCode4PersoLePlusProche, 0x1u}, {(void *)r3n_fn_p_stCode4PersoLePlusProche, 0x1u}, {(void *)r3n_fn_p_stCode4PersoLePlusProche, 0x1u}, {(void *)r3n_fn_p_stCode4PersoLePlusProche, 0x1u}, {(void *)r3n_fn_p_stCode4PersoLePlusProche, 0x1u}, {(void *)r3n_fn_p_stCode4PersoLePlusProche, 0x1u}, {(void *)r3n_fn_p_stCode4PersoLePlusProche, 0x1u}, {(void *)r3n_fn_p_stCode4PersoLePlusProche, 0x1u}, {(void *)r3n_fn_p_stGetNbActivePerso}, {(void *)r3n_fn_p_stCode4PersoLePlusProche, 0x1u}, {(void *)r3n_fn_p_stCode4PersoLePlusProche, 0x1u}, {(void *)r3n_fn_p_stCode4PersoLePlusProche, 0x1u}, {(void *)r3n_fn_p_stCode4PersoLePlusProche, 0x1u}, {(void *)r3n_fn_p_stGetCloserNetwork}, {(void *)r3n_fn_p_stCloserAndCollisionWPInGraph}, {(void *)r3n_fn_p_stCloserWPInGraph, 0x1u}, {(void *)r3n_fn_p_stCloserWPInGraph, 0x1u}, {(void *)r3n_fn_p_stCloserWPInGraph, 0x1u}, {(void *)r3n_fn_p_stCloserWPInGraph, 0x1u}, {(void *)r3n_fn_p_stCloserWPInGraph, 0x1u}, {(void *)r3n_fn_p_stCloserWPInGraph, 0x1u}, {(void *)r3n_fn_p_stCloserWPInGraph, 0x1u}, {(void *)r3n_fn_p_stCloserWPInGraph, 0x1u}, {(void *)r3n_fn_p_stTravelOnAGraph}, {(void *)r3n_fn_p_stTravelOnAGraph}, {(void *)r3n_fn_p_stTravelOnAGraph}, {(void *)r3n_fn_p_stTravelOnAGraph}, {(void *)r3n_fn_p_stTravelOnAGraph}, {(void *)r3n_fn_p_stTravelOnAGraph}, {(void *)r3n_fn_p_stTravelOnAGraph}, {(void *)r3n_fn_p_stGraphToWayFunction, 0x1u}, {(void *)r3n_fn_p_stGraphToWayFunction, 0x1u}, {(void *)r3n_fn_p_stGraphToWayFunction, 0x1u}, {(void *)r3n_fn_p_stGraphToWayFunction, 0x1u}, {(void *)r3n_fn_p_stGraphToWayFunction, 0x1u}, {(void *)r3n_fn_p_stGraphToWayFunction, 0x1u}, {(void *)r3n_fn_p_stGraphToWayFunction, 0x1u}, {(void *)r3n_fn_p_stWayFunction, 0x1u}, {(void *)r3n_fn_p_stWayFunction, 0x1u}, {(void *)r3n_fn_p_stWayFunction, 0x1u}, {(void *)r3n_fn_p_stWayFunction, 0x1u}, {(void *)r3n_fn_p_stWayFunction, 0x1u}, {(void *)r3n_fn_p_stWayFunction, 0x1u}, {(void *)r3n_fn_p_stWayFunction, 0x1u}, {(void *)r3n_fn_p_stWayFunction, 0x1u}, {(void *)r3n_fn_p_stWayFunction, 0x1u}, {(void *)r3n_fn_p_stWayFunction, 0x1u}, {(void *)r3n_fn_p_stWayFunction, 0x1u}, {(void *)r3n_fn_p_stWayFunction, 0x1u}, {(void *)r3n_fn_p_stWayFunction, 0x1u}, {(void *)r3n_fn_p_stGetSituationOnRail, 0x1u}, {(void *)r3n_fn_p_stGraphFunction}, {(void *)r3n_fn_p_stGraphFunction}, {(void *)r3n_fn_p_stGraphFunction}, {(void *)r3n_fn_p_stGraphFunction}, {(void *)r3n_fn_p_stMiscFuncOnTypeOfWP}, {(void *)r3n_fn_p_stPersoCapabilityFunction, 0x1u}, {(void *)r3n_fn_p_stCapabilityFunction}, {(void *)r3n_fn_p_stGetScrollSpeed, 0x1u}, {(void *)r3n_fn_p_stMTGetScrollSpeed}, {(void *)r3n_fn_p_stGetNbFrame, 0x1u}, {(void *)r3n_fn_p_stDotProduct}, {(void *)r3n_fn_p_stVectorOperations}, {(void *)r3n_fn_p_stVectorOperations}, {(void *)r3n_fn_p_stGetSPOCoordinates}, {(void *)r3n_fn_p_stGetSPOCoordinates}, {(void *)r3n_fn_p_stGetSPOCoordinates}, {(void *)r3n_fn_p_stGetSPOCoordinates}, {(void *)r3n_fn_p_stTractionFactorFunction, 0x1u}, {(void *)r3n_fn_p_stGetZDxCenter}, {(void *)r3n_fn_p_stGetZDxCenter}, {(void *)r3n_fn_p_stGetZDxCenter}, {(void *)r3n_fn_p_stGetZDxCenter}, {(void *)r3n_fn_p_stCode4TextAffiche}, {(void *)r3n_fn_p_stCode4TextAffiche}, {0 /* code+0x45160 fn_p_stGetCPUCounter : pas en C */}, {(void *)r3n_fn_p_stFunctTurnToPosition, 0x1u}, {(void *)r3n_fn_p_stFunctPS2}, {(void *)r3n_fn_p_stFunctPS2}, {(void *)r3n_fn_p_stFunctPS2}, {(void *)r3n_fn_p_stSAV2_DoVarsNeedToBeSet}, {(void *)r3n_fn_p_stCINEGetGenerateEvent}, {(void *)r3n_fn_p_stTextComparison}, {(void *)r3n_fn_p_stEmptyText}, {(void *)r3n_fn_p_stCode4VitesseHorizontaleDuPerso, 0x1u}, {(void *)r3n_fn_p_stCode4VitesseHorizontaleDuPerso, 0x1u}, {(void *)r3n_fn_p_st3DFunc, 0x1u}, {(void *)r3n_fn_p_stGetPersoSighting, 0x1u}, {(void *)r3n_fn_p_st3DFunc, 0x1u}, {(void *)r3n_fn_p_st3DFunc, 0x1u}, {(void *)r3n_fn_p_stCode4LitPositionZDx, 0x1u}, {(void *)r3n_fn_p_stCode4LitPositionZDx, 0x1u}, {(void *)r3n_fn_p_stCode4LitPositionZDx, 0x1u}, {(void *)r3n_fn_p_stCode4LitCentreZDx, 0x1u}, {(void *)r3n_fn_p_stCode4LitCentreZDx, 0x1u}, {(void *)r3n_fn_p_stCode4LitCentreZDx, 0x1u}, {(void *)r3n_fn_p_stCode4LitAxeZDx, 0x1u}, {(void *)r3n_fn_p_stCode4LitAxeZDx, 0x1u}, {(void *)r3n_fn_p_stCode4LitAxeZDx, 0x1u}, {(void *)r3n_fn_p_stCode4LitDimensionZDx, 0x1u}, {(void *)r3n_fn_p_stCode4LitDimensionZDx, 0x1u}, {(void *)r3n_fn_p_stCode4LitDimensionZDx, 0x1u}, {(void *)r3n_fn_p_stCode4VecteurPointAxe}, {(void *)r3n_fn_p_stCode4VecteurPointAxe}, {(void *)r3n_fn_p_stVectorFunction}, {(void *)r3n_fn_p_stVectorFunction}, {(void *)r3n_fn_p_stVectorFunction}, {(void *)r3n_fn_p_stVectorFunction}, {(void *)r3n_fn_p_stVectorFunction}, {(void *)r3n_fn_p_stVectorFunction}, {(void *)r3n_fn_p_stVectorAndAngle}, {(void *)r3n_fn_p_stVectorAndAngle}, {(void *)r3n_fn_p_stVectorAndAngle}, {(void *)r3n_fn_p_stGetNormalCollideVector, 0x1u}, {(void *)r3n_fn_p_stGetNormalCollideVector, 0x1u}, {(void *)r3n_fn_p_stGetNormalCollideVector, 0x1u}, {(void *)r3n_fn_p_stGetNormalCollideVector, 0x1u}, {(void *)r3n_fn_p_stGetCollidePoint, 0x1u}, {(void *)r3n_fn_p_stGetCollidePoint, 0x1u}, {(void *)r3n_fn_p_stGetCollidePoint, 0x1u}, {(void *)r3n_fn_p_stGetCollidePoint, 0x1u}, {(void *)r3n_fn_p_stGetCollidePoint, 0x1u}, {(void *)r3n_fn_p_stGetCollidePoint, 0x1u}, {(void *)r3n_fn_p_stGetCollidePoint, 0x1u}, {(void *)r3n_fn_p_stGetCollidePoint, 0x1u}, {(void *)r3n_fn_p_stGetCollidePoint, 0x1u}, {(void *)r3n_fn_p_stGetCollidePoint, 0x1u}, {(void *)r3n_fn_p_stGetCollision}, {(void *)r3n_fn_p_stGetCollision}, {(void *)r3n_fn_p_stGetCollision}, {(void *)r3n_fn_p_stGetCollisionWithCollideMaterial}, {(void *)r3n_fn_p_stGetFirstCollisionInfo}, {(void *)r3n_fn_p_stGameMaterialFunction, 0x1u}, {(void *)r3n_fn_p_stGameMaterialFunction, 0x1u}, {(void *)r3n_fn_p_stGameMaterialFunction, 0x1u}, {(void *)r3n_fn_p_stCollideCommunicationFunc, 0x1u}, {(void *)r3n_fn_p_stCollideCommunicationFunc, 0x1u}, {(void *)r3n_fn_p_stCollideCommunicationFunc, 0x1u}, {(void *)r3n_fn_p_stCollideCommunicationFunc, 0x1u}, {(void *)r3n_fn_p_stGetLastCollisionActor}, {(void *)r3n_fn_p_stComputeRebondVector}, {(void *)r3n_fn_p_st3DFunc, 0x1u}, {(void *)r3n_fn_p_st3DFunc, 0x1u}, {(void *)r3n_fn_p_st3DFunc, 0x1u}, {(void *)r3n_fn_p_st3DFunc, 0x1u}, {(void *)r3n_fn_p_st3DFunc, 0x1u}, {(void *)r3n_fn_p_st3DFunc, 0x1u}, {(void *)r3n_fn_p_stMiscFunction}, {0 /* code+0x43530 fn_p_stNamesFunc : pas en C */}, {0 /* code+0x43530 fn_p_stNamesFunc : pas en C */}, {0 /* code+0x43530 fn_p_stNamesFunc : pas en C */}, {0 /* code+0x43530 fn_p_stNamesFunc : pas en C */}, {0 /* code+0x43530 fn_p_stNamesFunc : pas en C */}, {0 /* code+0x43530 fn_p_stNamesFunc : pas en C */}, {0 /* code+0x43530 fn_p_stNamesFunc : pas en C */}, {(void *)r3n_fn_p_GetMechanicParameter, 0x1u}, {(void *)r3n_fn_p_GetMechanicParameter, 0x1u}, {(void *)r3n_fn_p_GetMechanicParameter, 0x1u}, {(void *)r3n_fn_p_GetMechanicParameter, 0x1u}, {(void *)r3n_fn_p_GetMechanicParameter, 0x1u}, {(void *)r3n_fn_p_GetMechanicParameter, 0x1u}, {(void *)r3n_fn_p_GetMechanicParameter, 0x1u}, {(void *)r3n_fn_p_GetMechanicParameter, 0x1u}, {(void *)r3n_fn_p_GetMechanicParameter, 0x1u}, {(void *)r3n_fn_p_GetMechanicParameter, 0x1u}, {(void *)r3n_fn_p_GetMechanicParameter, 0x1u}, {(void *)r3n_fn_p_GetMechanicParameter, 0x1u}, {(void *)r3n_fn_p_GetMechanicParameter, 0x1u}, {(void *)r3n_fn_p_GetMechanicParameter, 0x1u}, {(void *)r3n_fn_p_GetMechanicParameter, 0x1u}, {(void *)r3n_fn_p_GetMechanicParameter, 0x1u}, {(void *)r3n_fn_p_GetMechanicParameter, 0x1u}, {(void *)r3n_fn_p_ComputeJumpImpulsion, 0x1u}, {(void *)r3n_fn_p_GetMechanicParameter, 0x1u}, {(void *)r3n_fn_p_GetHierarchyLink, 0x1u}, {(void *)r3n_fn_p_GetPriviligedActivationZdx, 0x1u}, {(void *)r3n_fn_p_GetPriviligedActivationZdx, 0x1u}, {(void *)r3n_fn_p_GetPriviligedActivationZdx, 0x1u}, {(void *)r3n_fn_p_GetPriviligedActivationZdx, 0x1u}, {(void *)r3n_fn_p_GetComputationFrequency, 0x1u}, {(void *)r3n_fn_p_GetComputationFrequency, 0x1u}, {(void *)r3n_fn_p_GetComputationFrequency, 0x1u}, {(void *)r3n_fn_p_GetBooleanInArray}, {(void *)r3n_fn_p_GetBooleanInArray}, {(void *)r3n_fn_p_stGetButtonName}, {(void *)r3n_fn_p_GetCustomValuesFunc, 0x1u}, {(void *)r3n_fn_p_GetCustomValuesFunc, 0x1u}, {(void *)r3n_fn_p_GetCustomValuesFunc, 0x1u}, {(void *)r3n_fn_p_stGetDriversAvailable}, {(void *)r3n_fn_p_stGetCurrentLanguageId}, {(void *)r3n_fn_p_stGetNbLanguages}, {(void *)r3n_fn_p_stGetLanguageText}, {(void *)r3n_fn_p_stTextToInt}, {(void *)r3n_fn_p_stGetNbAvailableResolution}, {(void *)r3n_fn_p_stGetCurrentResolution}, {(void *)r3n_fn_p_stSaveCurrentResolution}, {(void *)r3n_fn_p_stIsDisplayModeAvailable}, {(void *)r3n_fn_p_stGetBrightness}, {(void *)r3n_fn_p_stGetNameResolution}, {(void *)r3n_fn_p_stGetVideoOptions}, {(void *)r3n_fn_p_stGetVideoOptions}, {(void *)r3n_fn_p_stGetMSSoundValues, 0x1u}, {(void *)r3n_fn_p_stGetMSSoundValues, 0x1u}, {(void *)r3n_fn_p_stGetStdGameLimit, 0x1u}, {(void *)r3n_fn_p_stGetStdGameLimit, 0x1u}, {(void *)r3n_fn_p_stGetStdGameLimit, 0x1u}, {(void *)r3n_fn_p_stGetCurrentFrame, 0x1u}, {(void *)r3n_fn_p_ExecuteVariable}, {(void *)r3n_fn_p_stComputeProtectKey, 0x1u}, {(void *)r3n_fn_p_stComputeXor}, {(void *)r3n_fn_p_stComputeXor}, {(void *)r3n_fn_p_stComputeXor}, {(void *)r3n_fn_p_stComputeNot}, {(void *)r3n_fn_p_stComputeXor}, {(void *)r3n_fn_p_stComputeXor}, {(void *)r3n_fn_p_stComputeXor}, {(void *)r3n_fn_p_stComputeXor}, {(void *)r3n_fn_p_stComputeXor}, {0 /* code+0x3f820 fn_p_stGetXBoxRegion : pas en C */, 0x1u}, {(void *)r3n_fn_p_stCreditsManagementFunctions}, {(void *)r3n_fn_p_stCreditsManagementFunctions}, {(void *)r3n_fn_p_stCreditsManagementFunctions}, {(void *)r3n_CAM_fn_p_stGetVectorParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stGetVectorParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stGetRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stGetRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stGetRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stGetRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stGetRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stGetRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stGetRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stGetRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stGetRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stGetRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stGetRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stGetRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stGetRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stGetRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stGetRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stGetRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stGetRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stGetRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stGetRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stGetRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stGetTargetedSuperObject, 0x1u}, {(void *)r3n_CAM_fn_p_stGetTypeOfViewport, 0x1u}, {(void *)r3n_CAM_fn_p_stGetCameraOfViewport}, {(void *)r3n_CAM_fn_p_stGetCameraOfViewport}, {(void *)r3n_CAM_fn_p_stComputeTargetWithTgtPerso, 0x1u}, {(void *)r3n_CAM_fn_p_stComputeCurrentTarget, 0x1u}, {(void *)r3n_CAM_fn_p_stGetSectorCameraType, 0x1u}, {(void *)r3n_CAM_fn_p_stGetBestPos, 0x1u}, {(void *)r3n_CAM_fn_p_stGetSetTransparencyFlag, 0x1u}, {(void *)r3n_CAM_fn_p_stGetSetMirrorFlag, 0x1u}, {(void *)r3n_CAM_fn_p_stGetSetMirrorFlag, 0x1u}, {(void *)r3n_CAM_fn_p_GetViewportCoordinates, 0x1u}, {(void *)r3n_fn_p_BackMode}, {(void *)r3n_fn_p_MarioMode}, {(void *)r3n_fn_p_StrafeLockMode}, {(void *)r3n_fn_p_GetViewFinderDistance, 0x1u}, {(void *)r3n_LNK_fn_p_Init}, {(void *)r3n_LNK_fn_p_DoBehaviour}, {(void *)r3n_LNK_fn_p_Kill, 0x1u}, {(void *)r3n_LNK_fn_p_GetNoCutPoints, 0x1u}, {(void *)r3n_LNK_fn_p_GetCutPoint, 0x1u}, {(void *)r3n_LNK_fn_p_FollowLinkDirection, 0x1u}, {(void *)r3n_fn_p_stOptionGetHandle}, {(void *)r3n_fn_p_stOptionGetHandleState}, {(void *)r3n_fn_p_stOptionGetHandleState}, {(void *)r3n_fn_p_stOptionGetHandleState}, {(void *)r3n_fn_p_stOptionGetHandleState}, {(void *)r3n_fn_p_stOptionGetHandleState}, {(void *)r3n_fn_p_stOptionGetTypeVolume}, {(void *)r3n_fn_p_stOptionGetTypeVolume}, {(void *)r3n_fn_p_stOptionGetTypeVolume}, {(void *)r3n_fn_p_stOptionGetTypeVolume}, {(void *)r3n_fn_p_stOptionGetTypeVolume}, {(void *)r3n_fn_p_stIsSoundPlaying}, {(void *)r3n_fn_p_stMusicMarkerSlotControlFunction}, {(void *)r3n_fn_p_stMonitoringSetVariable}, {(void *)r3n_fn_p_stR3GetValue}, {(void *)r3n_fn_p_stR3GetValue}, {(void *)r3n_fn_p_stFunctPS2}, {(void *)r3n_fn_p_stScreenFunctions}, {(void *)r3n_fn_p_stMCFunc}, {(void *)r3n_fn_p_st_SinusEffect_GetPosition}, {(void *)r3n_fn_p_st_SFX_GetLightReflectionStatus}, {(void *)r3n_fn_p_st_SFX_GetWaterCirclesStatus}, {(void *)r3n_fn_p_st_SFX_IsLightReflectionPossible}, {(void *)r3n_fn_p_st_SFX_IsWaterCirclesPossible}, {(void *)r3n_fn_p_st_AGO_GetHandle}, {(void *)r3n_fn_p_stIsMcValid}, {(void *)r3n_fn_p_st_FormatMC}, {(void *)0xffffffffu /* mot non relogé */, 0, {0, 0, 64}}};   /* données+0xbc90 */
AI_tdstFunctionTableEntry AI_g_a_stProcedureTable[876] = {{(void *)r3n_fn_p_stHitPointsProcedure}, {(void *)r3n_fn_p_stHitPointsProcedure}, {(void *)r3n_fn_p_stHitPointsProcedure}, {(void *)r3n_fn_p_stHitPointsProcedure}, {(void *)r3n_fn_p_stHitPointsProcedure}, {(void *)r3n_fn_p_stHitPointsProcedure}, {(void *)r3n_fn_p_stHitPointsMaxProcedure}, {(void *)r3n_fn_p_stHitPointsMaxProcedure}, {(void *)r3n_fn_p_stHitPointsMaxProcedure}, {(void *)r3n_fn_p_stHitPointsMaxProcedure}, {(void *)r3n_fn_p_stHitPointsMaxProcedure}, {(void *)r3n_fn_p_stTransparenceProcedure, 0x1u}, {(void *)r3n_fn_p_stTransparenceProcedure, 0x1u}, {(void *)r3n_fn_p_st_ACT_SetDrawFlag}, {(void *)r3n_fn_p_stSkinMaterialProcedure, 0x1u}, {(void *)r3n_fn_p_stSkinMaterialProcedure, 0x1u}, {(void *)r3n_fn_p_stTransparenceProcedure, 0x1u}, {(void *)r3n_fn_p_stTransparenceProcedure, 0x1u}, {(void *)r3n_fn_p_stTransparenceProcedure, 0x1u}, {(void *)r3n_fn_p_stTransparenceProcedure, 0x1u}, {(void *)r3n_fn_p_stListZDDZDEProcedure}, {(void *)r3n_fn_p_stListZDDZDEProcedure}, {(void *)r3n_fn_p_stListZDDZDEProcedure}, {(void *)r3n_fn_p_stListZDDZDEProcedure}, {(void *)r3n_fn_p_stListZDDZDEProcedure}, {(void *)r3n_fn_p_stListZDDZDEProcedure}, {(void *)r3n_fn_p_stListZDDZDEProcedure}, {(void *)r3n_fn_p_stListProcedure}, {(void *)r3n_fn_p_stListProcedure}, {(void *)r3n_fn_p_stListProcedure}, {(void *)r3n_fn_p_stListProcedure}, {(void *)r3n_fn_p_stListProcedure}, {(void *)r3n_fn_p_stListProcedure}, {(void *)r3n_fn_p_stListProcedure}, {(void *)r3n_fn_p_stListProcedure}, {(void *)r3n_fn_p_stListProcedure}, {(void *)r3n_fn_p_stListProcedure}, {(void *)r3n_fn_p_stListProcedure}, {(void *)r3n_fn_p_stListProcedure}, {(void *)r3n_fn_p_stListProcedure}, {(void *)r3n_fn_p_stListEnsembleProcedure}, {(void *)r3n_fn_p_stListEnsembleProcedure}, {(void *)r3n_fn_p_stListEnsembleProcedure}, {(void *)r3n_fn_p_stListEnsembleProcedure}, {(void *)r3n_fn_p_stFogProcedure}, {(void *)r3n_fn_p_stFogProcedure}, {(void *)r3n_fn_p_stFogProcedure}, {(void *)r3n_fn_p_stFogProcedure}, {(void *)r3n_fn_p_stFogProcedure}, {(void *)r3n_fn_p_stFogProcedure}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */, 0x1u}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */, 0x1u}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */, 0x1u}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */, 0x1u}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */, 0x1u}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */, 0x1u}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */}, {(void *)r3n_fn_p_st_SinusEffect_SetFreq}, {(void *)r3n_fn_p_st_SinusEffect_SetAmplitude}, {(void *)r3n_fn_p_st_SinusEffect_SetState}, {(void *)r3n_fn_p_st_SinusEffect_SetFreq}, {(void *)r3n_fn_p_st_SinusEffect_SetFreq}, {(void *)r3n_fn_p_st_SinusEffect_SetFreq}, {(void *)r3n_fn_p_st_SinusEffect_SetRLIParams}, {(void *)r3n_fn_p_st_SinusEffect_SetRLIParams}, {(void *)r3n_fn_p_st_SPO_SetDrawFlag}, {(void *)r3n_fn_p_st_SPO_SetEngineDisplayModeFlag}, {(void *)r3n_fn_p_stKeyboardProcedure}, {(void *)r3n_fn_p_stKeyboardProcedure}, {(void *)r3n_fn_p_stNoneProcedure}, {(void *)r3n_fn_p_stTraceProcedure}, {(void *)r3n_fn_p_stChangeComportIntelligenceProcedure}, {(void *)r3n_fn_p_stChangeComportReflexProcedure}, {(void *)r3n_fn_p_stChangeMyComportIntelligenceProcedure}, {(void *)r3n_fn_p_stChangeMyComportReflexProcedure}, {(void *)r3n_fn_p_stChangeMyComportIntelligenceAndReflexProcedure}, {(void *)r3n_fn_p_stChangeActionProcedure, 0x1u}, {(void *)r3n_fn_p_stChangeActionProcedure, 0x1u}, {(void *)r3n_fn_p_stChangeActionRandomProcedure}, {(void *)r3n_fn_p_stChangeActionProcedure, 0x1u}, {(void *)r3n_fn_p_stChangeActionProcedure, 0x1u}, {(void *)r3n_fn_p_stChangeActionProcedure, 0x1u}, {(void *)r3n_fn_p_stChangeActionRandomProcedure}, {(void *)r3n_fn_p_stChangeActionProcedure, 0x1u}, {(void *)r3n_fn_p_stChangeActionProcedure, 0x1u}, {(void *)r3n_fn_p_stChangeActionProcedure, 0x1u}, {(void *)r3n_fn_p_stChangeActionRandomProcedure}, {(void *)r3n_fn_p_stChangeActionProcedure, 0x1u}, {(void *)r3n_fn_p_stLoopKeyWord}, {(void *)r3n_fn_p_stEndLoopKeyWord}, {(void *)r3n_fn_p_stBreakKeyword}, {(void *)r3n_fn_p_stMiscNoProcedure}, {(void *)r3n_fn_p_stMiscNoProcedure}, {(void *)r3n_fn_p_stMiscNoProcedure}, {(void *)r3n_fn_p_stMiscNoProcedure}, {(void *)r3n_fn_p_stMiscProcedure}, {(void *)r3n_fn_p_stMiscProcedure}, {(void *)r3n_fn_p_stMiscProcedure}, {(void *)r3n_fn_p_stMiscProcedure}, {(void *)r3n_fn_p_stMiscProcedure}, {(void *)r3n_fn_p_stMiscProcedure}, {(void *)r3n_fn_p_stMiscProcedure}, {(void *)r3n_fn_p_stMiscUltraProcedure, 0x1u}, {(void *)r3n_fn_p_stMiscUltraProcedure, 0x1u}, {(void *)r3n_fn_p_stMiscProcedure}, {(void *)r3n_fn_p_stMiscUltraProcedure, 0x1u}, {(void *)r3n_fn_p_stMiscMoreProcedure}, {(void *)r3n_fn_p_stLinkTableProcedure}, {(void *)r3n_fn_p_stLinkTableProcedure}, {(void *)r3n_fn_p_stLinkTableProcedure}, {(void *)r3n_fn_p_stBuildObjectTableFromTableAndStringProcedure}, {(void *)r3n_fn_p_stBuildObjectTableFromTableAndStringProcedure}, {(void *)r3n_fn_p_stModuleControlProcedure}, {(void *)r3n_fn_p_stModuleControlProcedure}, {(void *)r3n_fn_p_stModuleControlProcedure}, {(void *)r3n_fn_p_stSaveGameProcedure}, {(void *)r3n_fn_p_stChangeActivationChannelProcedure, 0x1u}, {(void *)r3n_fn_p_stChangeActivationChannelProcedure, 0x1u}, {(void *)r3n_fn_p_stPersoLightProcedure, 0x1u}, {(void *)r3n_fn_p_stPersoLightProcedure, 0x1u}, {(void *)r3n_fn_p_stPersoLightProcedure, 0x1u}, {(void *)r3n_fn_p_stPersoLightProcedure, 0x1u}, {(void *)r3n_fn_p_stPersoLightProcedure, 0x1u}, {(void *)r3n_fn_p_stPersoLightProcedure, 0x1u}, {(void *)r3n_fn_p_stPersoLightProcedure, 0x1u}, {(void *)r3n_fn_p_stPersoLightProcedure, 0x1u}, {(void *)r3n_fn_p_stPersoLightProcedure, 0x1u}, {(void *)r3n_fn_p_stPersoLightProcedure, 0x1u}, {(void *)r3n_fn_p_stPersoLightProcedure, 0x1u}, {(void *)r3n_fn_p_stDisplayProcedure, 0x1u}, {(void *)r3n_fn_p_stMenuAndVignetteProcedure, 0x1u}, {(void *)r3n_fn_p_stMenuAndVignetteProcedure, 0x1u}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */, 0x1u}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */, 0x1u}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */, 0x1u}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */, 0x1u}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */, 0x1u}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */, 0x1u}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */, 0x1u}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */, 0x1u}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */, 0x1u}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */, 0x1u}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */, 0x1u}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */, 0x1u}, {(void *)r3n_fn_p_stTurnProcedure, 0x1u}, {(void *)r3n_fn_p_stTurnProcedure, 0x1u}, {(void *)r3n_fn_p_stTurnPersoProcedure, 0x1u}, {(void *)r3n_fn_p_stTurnPersoProcedure, 0x1u}, {(void *)r3n_fn_p_stKillPersoAndClearVariableProcedure}, {(void *)r3n_fn_p_stKillPersoAndClearVariableProcedure}, {0 /* code+0x68dd0 fn_p_stDeletePersoFromGameProcedure : pas en C */}, {(void *)r3n_fn_p_stVisualMaterialProcedure}, {(void *)r3n_fn_p_stVisualMaterialProcedure}, {(void *)r3n_fn_p_stVisualMaterialProcedure}, {(void *)r3n_fn_p_stVisualMaterialProcedure}, {(void *)r3n_fn_p_stVisualMaterialProcedure}, {(void *)r3n_fn_p_stVisualMaterialProcedure}, {(void *)r3n_fn_p_stVisualMaterialProcedure}, {(void *)r3n_fn_p_stVisualMaterialProcedure}, {(void *)r3n_fn_p_stVisualMaterialProcedure}, {(void *)r3n_fn_p_stVisualMaterialProcedure}, {(void *)r3n_fn_p_stOptionChangerProc}, {(void *)r3n_fn_p_stOptionChangerProc}, {(void *)r3n_fn_p_stOptionChangerProc}, {(void *)r3n_fn_p_stOptionChangerProc}, {(void *)r3n_fn_p_stOptionChangerProc}, {(void *)r3n_fn_p_stOptionChangerProc}, {(void *)r3n_fn_p_stBatchSetPersoAtModulePosition, 0x1u}, {(void *)r3n_fn_p_stBatchSetPersoOrientation, 0x1u}, {(void *)r3n_fn_p_stBatchSynchroPersoWithPerso, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_stDynamProcedure, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_st3DProc_ForReorientation, 0x1u}, {(void *)r3n_fn_p_st3DProc_ForReorientation, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_stCustomBitsProc, 0x1u}, {(void *)r3n_fn_p_stCustomBitsProc, 0x1u}, {(void *)r3n_fn_p_stCustomBitsProc, 0x1u}, {(void *)r3n_fn_p_stCustomValuesProc, 0x1u}, {(void *)r3n_fn_p_stCustomValuesProc, 0x1u}, {(void *)r3n_fn_p_stCustomValuesProc, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedVector, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedVector, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedVector, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedVector, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_stFixePositionPerso}, {(void *)r3n_fn_p_stFixePositionPerso}, {(void *)r3n_fn_p_SetMechanicSpeedVector, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedVector, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_stPrepareMorph, 0x1u}, {(void *)r3n_fn_p_stPrepareMorphMT, 0x1u}, {(void *)r3n_fn_p_stStopMorph, 0x1u}, {(void *)r3n_fn_p_stStopMorph, 0x1u}, {(void *)r3n_fn_p_stMorphing, 0x1u}, {(void *)r3n_fn_p_stMorphingMT, 0x1u}, {(void *)r3n_fn_p_stModuleControlProcedure}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_st3DProc_ForReorientation, 0x1u}, {(void *)r3n_fn_p_st3DProc_ForReorientation, 0x1u}, {(void *)r3n_fn_p_st3DProc, 0x1u}, {(void *)r3n_fn_p_stCollideCommunicationProc, 0x1u}, {(void *)r3n_fn_p_stCollideCommunicationProc, 0x1u}, {(void *)r3n_fn_p_stCollideCommunicationProc, 0x1u}, {(void *)r3n_fn_p_stCollideCommunicationProc, 0x1u}, {(void *)r3n_fn_p_stCollideReinitCommunicationProc, 0x1u}, {(void *)r3n_fn_p_stResetLastCollisionActor, 0x1u}, {(void *)r3n_fn_p_stResetLastCollisionActor, 0x1u}, {(void *)r3n_fn_p_stMiscUltraProcedure, 0x1u}, {(void *)r3n_fn_p_stMiscUltraProcedure, 0x1u}, {(void *)r3n_fn_p_stChangeTextDefaultColor}, {(void *)r3n_fn_p_stCreateTextWithFormat}, {(void *)r3n_fn_p_stCreateTextWithFormat}, {(void *)r3n_fn_p_stStringProc}, {(void *)r3n_fn_p_stStringProc}, {(void *)r3n_fn_p_stStringProc}, {(void *)r3n_fn_p_stStringProc}, {(void *)r3n_fn_p_stIntToText}, {(void *)r3n_fn_p_stRealToText}, {(void *)r3n_fn_p_SetMechanicOption, 0x1u}, {(void *)r3n_fn_p_SetMechanicOption, 0x1u}, {(void *)r3n_fn_p_SetMechanicOption, 0x1u}, {(void *)r3n_fn_p_SetMechanicOption, 0x1u}, {(void *)r3n_fn_p_SetMechanicOption, 0x1u}, {(void *)r3n_fn_p_SetMechanicOption, 0x1u}, {(void *)r3n_fn_p_SetMechanicOption, 0x1u}, {(void *)r3n_fn_p_SetMechanicOption, 0x1u}, {(void *)r3n_fn_p_SetMechanicOption, 0x1u}, {(void *)r3n_fn_p_SetMechanicOption, 0x1u}, {(void *)r3n_fn_p_SetMechanicOption, 0x1u}, {(void *)r3n_fn_p_SetMechanicOption, 0x1u}, {(void *)r3n_fn_p_SetMechanicOption, 0x1u}, {(void *)r3n_fn_p_SetMechanicOption, 0x1u}, {(void *)r3n_fn_p_SetMechanicOption, 0x1u}, {(void *)r3n_fn_p_SetMechanicOption, 0x1u}, {(void *)r3n_fn_p_SetMechanicOption, 0x1u}, {(void *)r3n_fn_p_SetMechanicOption, 0x1u}, {(void *)r3n_fn_p_SetMechanicOption, 0x1u}, {(void *)r3n_fn_p_SetMechanicRealParameter, 0x1u}, {(void *)r3n_fn_p_SetMechanicRealParameter, 0x1u}, {(void *)r3n_fn_p_SetMechanicRealParameter, 0x1u}, {(void *)r3n_fn_p_SetMechanicRealParameter, 0x1u}, {(void *)r3n_fn_p_SetMechanicRealParameter, 0x1u}, {(void *)r3n_fn_p_SetMechanicRealParameter, 0x1u}, {(void *)r3n_fn_p_SetMechanicRealParameter, 0x1u}, {(void *)r3n_fn_p_SetMechanic3RealParameter, 0x1u}, {(void *)r3n_fn_p_SetMechanicRealParameter, 0x1u}, {(void *)r3n_fn_p_SetMechanicRealParameter, 0x1u}, {(void *)r3n_fn_p_SetMechanicRealParameter, 0x1u}, {(void *)r3n_fn_p_SetMechanicVectorParameter, 0x1u}, {(void *)r3n_fn_p_SetMechanicRealParameter, 0x1u}, {(void *)r3n_fn_p_SetMechanicVectorParameter, 0x1u}, {(void *)r3n_fn_p_SetMechanicRealParameter, 0x1u}, {(void *)r3n_fn_p_SetMechanicVectorParameter, 0x1u}, {(void *)r3n_fn_p_SetMechanicListParameter}, {(void *)r3n_fn_p_SetMechanicSpeedVector, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_PlatformLink, 0x1u}, {(void *)r3n_fn_p_PlatformLink, 0x1u}, {(void *)r3n_fn_p_SetMechanic3Real, 0x1u}, {(void *)r3n_fn_p_SetMechanic3Real, 0x1u}, {(void *)r3n_fn_p_SetMechanicRealParameter, 0x1u}, {(void *)r3n_fn_p_SetMechanicRealParameter, 0x1u}, {(void *)r3n_fn_p_SetMechanicRealParameter, 0x1u}, {(void *)r3n_fn_p_SetMechanicClimbSpeedLimit, 0x1u}, {(void *)r3n_fn_p_SetMechanicRealParameter, 0x1u}, {(void *)r3n_fn_p_SetMechanicSpeedReal, 0x1u}, {(void *)r3n_fn_p_SetMechanicRealParameter, 0x1u}, {(void *)r3n_fn_p_SetMechanicRealParameter, 0x1u}, {(void *)r3n_fn_p_HierFatherLink, 0x1u}, {(void *)r3n_fn_p_HierFatherLink, 0x1u}, {(void *)r3n_fn_p_HierFatherLink, 0x1u}, {(void *)r3n_fn_p_stMiscProcedure}, {(void *)r3n_fn_p_LinkControl, 0x1u}, {(void *)r3n_fn_p_stMiscProcedure}, {(void *)r3n_fn_p_stFixePositionZDx}, {(void *)r3n_fn_p_stFixePositionZDx}, {(void *)r3n_fn_p_stFixePositionZDx}, {(void *)r3n_fn_p_stChangeGameMaterialZDx}, {(void *)r3n_fn_p_stChangeLigthIntensity}, {(void *)r3n_fn_SPO_p_stChangeFlag}, {(void *)r3n_fn_SPO_p_stChangeFlag}, {(void *)r3n_fn_p_stChangeActorSpoFlag, 0x1u}, {(void *)r3n_fn_p_stChangeScreen}, {(void *)r3n_fn_p_stChangeScreen}, {(void *)r3n_fn_p_stChangeScreen}, {(void *)r3n_fn_p_stChangeScreen}, {(void *)r3n_fn_p_stChangeScreen}, {(void *)r3n_fn_p_stChangeScreen}, {(void *)r3n_fn_p_stShadow, 0x1u}, {(void *)r3n_fn_p_stShadow, 0x1u}, {(void *)r3n_fn_p_stShadow, 0x1u}, {(void *)r3n_fn_p_stSetPrivilegeActivationZDx, 0x1u}, {(void *)r3n_fn_p_stSetPrivilegeActivationZDx, 0x1u}, {(void *)r3n_fn_p_stSetPrivilegeActivationZDx, 0x1u}, {(void *)r3n_fn_p_stSetPrivilegeActivationZDx, 0x1u}, {(void *)r3n_fn_p_stSetPrivilegeActivationZDx, 0x1u}, {(void *)r3n_fn_p_stSetPrivilegeActivationZDx, 0x1u}, {(void *)r3n_fn_p_stSetPrivilegeActivationZDx, 0x1u}, {(void *)r3n_fn_p_stSetPrivilegeActivationZDx, 0x1u}, {(void *)r3n_fn_p_stSetPrivilegeActivationZDx, 0x1u}, {(void *)r3n_fn_p_stSetPrivilegeActivationZDx, 0x1u}, {(void *)r3n_fn_p_stSetPrivilegeActivationZDx, 0x1u}, {(void *)r3n_fn_p_stSetPrivilegeActivationZDx, 0x1u}, {(void *)r3n_fn_p_stActivationZDR, 0x1u}, {(void *)r3n_fn_p_stSetCollSetCollisionFlag, 0x1u}, {(void *)r3n_fn_p_stSetCollSetCollisionFlag, 0x1u}, {(void *)r3n_fn_p_stSetCollSetCollisionFlag, 0x1u}, {(void *)r3n_fn_p_stSetCollSetCollisionFlag, 0x1u}, {(void *)r3n_fn_p_stSetCollSetCollisionFlag, 0x1u}, {(void *)r3n_fn_p_stSetCollSetCollisionFlag, 0x1u}, {(void *)r3n_fn_p_stSetComputationFrequency, 0x1u}, {(void *)r3n_fn_p_stSetComputationFrequency, 0x1u}, {(void *)r3n_fn_p_stSetComputationFrequency, 0x1u}, {(void *)r3n_fn_p_stWorldMapProc}, {(void *)r3n_fn_p_stWorldMapProc}, {(void *)r3n_fn_p_stWorldMapProc}, {(void *)r3n_fn_p_stReadAnalogJoystickMario, 0x1u}, {(void *)r3n_fn_p_stSetAnalogJoystickAxes}, {(void *)r3n_fn_p_stSetAnalogJoystickAxes}, {(void *)r3n_fn_p_stSetAnalogJoystickAxes}, {(void *)r3n_fn_p_stSetAnalogJoystickAxes}, {(void *)r3n_fn_p_stSetAnalogJoystickAxes2}, {(void *)r3n_fn_p_stGcSetActiveMcSlot /* fn_p_stReleaseAnalogJoystick : même code */}, {(void *)r3n_fn_p_stSetBooleanInArray}, {(void *)r3n_fn_p_stSetDefaultFormatCharacter}, {(void *)r3n_fn_p_stGcSetActiveMcSlot /* fn_p_stSelectDriver : même code */}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */}, {(void *)r3n_fn_p_stSelectResolution}, {(void *)r3n_fn_p_stChangeBrightness}, {(void *)r3n_fn_p_stTextIntegerParameter}, {(void *)r3n_fn_p_stTextRealParameter}, {(void *)r3n_fn_p_stGcSetActiveMcSlot /* fn_p_stSetVideoOptions : même code */}, {(void *)r3n_fn_p_stGcSetActiveMcSlot /* fn_p_stSetVideoOptions : même code */}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */}, {(void *)r3n_fn_p_stMiscProtectProcedure, 0x1u}, {(void *)r3n_fn_p_stShellExecuteProcedure}, {(void *)r3n_fn_p_stTemporalChangeSighting, 0x1u}, {(void *)r3n_fn_p_st_PAD2_Procedure}, {(void *)r3n_fn_p_st_PAD2_Procedure}, {(void *)r3n_fn_p_st_PAD2_Procedure}, {(void *)r3n_fn_p_st_PAD2_Procedure}, {(void *)r3n_fn_p_st_PAD2_Procedure}, {(void *)r3n_fn_p_st_PAD2_Procedure}, {(void *)r3n_fn_p_st_PAD2_Procedure}, {(void *)r3n_fn_p_st_InputProcedure}, {(void *)r3n_fn_p_stSHWSetShadowMode}, {(void *)r3n_fn_p_stSHWSetShadowMode}, {(void *)r3n_fn_p_stSHWSetShadowMode}, {(void *)r3n_fn_p_stGcSetActiveMcSlot /* fn_p_stValidateMemoryCard : même code */}, {(void *)r3n_fn_p_stAddMemoryCardString}, {(void *)r3n_fn_p_stMiscProcedure}, {(void *)r3n_fn_p_stCode4MagicPointsProcedures}, {(void *)r3n_fn_p_stCode4MagicPointsProcedures}, {(void *)r3n_fn_p_stCode4MagicPointsProcedures}, {(void *)r3n_fn_p_stCode4MagicPointsProcedures}, {(void *)r3n_fn_p_stCode4MagicPointsProcedures}, {(void *)r3n_fn_p_stCode4MagicPointsProcedures}, {(void *)r3n_fn_p_stCode4MagicPointsProcedures}, {(void *)r3n_fn_p_stCode4MagicPointsProcedures}, {(void *)r3n_fn_p_stCode4AirPointsProcedures}, {(void *)r3n_fn_p_stCode4AirPointsProcedures}, {(void *)r3n_fn_p_stCode4AirPointsProcedures}, {(void *)r3n_fn_p_stCode4AirPointsProcedures}, {(void *)r3n_fn_p_stCode4AirPointsProcedures}, {(void *)r3n_fn_p_stCode4AirPointsProcedures}, {(void *)r3n_fn_p_stCode4AirPointsProcedures}, {(void *)r3n_fn_p_stCode4AirPointsProcedures}, {(void *)r3n_fn_p_stFixePositionFade}, {(void *)r3n_fn_p_stSetLocalLight}, {(void *)r3n_fn_p_stSetLocalLightOnOff}, {(void *)r3n_fn_p_stSetLight}, {(void *)r3n_fn_p_stSetLight}, {(void *)r3n_fn_p_stSetLight}, {(void *)r3n_fn_p_stSetLight}, {(void *)r3n_fn_p_stSetLight}, {(void *)r3n_fn_p_stRLIProcedure, 0x1u}, {(void *)r3n_fn_p_stRLIProcedure, 0x1u}, {(void *)r3n_fn_p_stRLIProcedure, 0x1u}, {(void *)r3n_fn_p_stSetRadiusWP}, {(void *)r3n_fn_p_stSetCoordWP}, {(void *)r3n_fn_p_stSetCoordWP}, {(void *)r3n_fn_p_stMiscProcOnTypeOfWP}, {(void *)r3n_fn_p_stCapabilityProcedure, 0x1u}, {(void *)r3n_fn_p_stCapabilityProcedure, 0x1u}, {(void *)r3n_fn_p_stCapabilityProcedure, 0x1u}, {(void *)r3n_fn_p_stCapabilityProcedure, 0x1u}, {(void *)r3n_fn_p_stWPSetRangeValue}, {(void *)r3n_fn_p_stReinitGraphProcedure}, {(void *)r3n_fn_p_stSetScrollSpeed}, {(void *)r3n_fn_p_stSetScrollSpeed}, {(void *)r3n_fn_p_stSetScrollSpeed}, {(void *)r3n_fn_p_stSetScrollSpeed}, {(void *)r3n_fn_p_stManageFrame, 0x1u}, {(void *)r3n_fn_p_stManageFrame, 0x1u}, {(void *)r3n_fn_p_stFreezeAnim, 0x1u}, {(void *)r3n_fn_p_stFreezeAnim, 0x1u}, {(void *)r3n_fn_p_stSetDiscreetSpeed, 0x1u}, {(void *)r3n_fn_p_stSPOSuperimpoed, 0x1u}, {(void *)r3n_fn_p_stSPOSuperimpoed, 0x1u}, {(void *)r3n_fn_p_stSPOSuperimpoed, 0x1u}, {(void *)r3n_fn_p_stSPOSuperimpoed, 0x1u}, {(void *)r3n_fn_p_stSPOSuperimpoed, 0x1u}, {(void *)r3n_fn_p_stSPOSuperimpoed, 0x1u}, {(void *)r3n_fn_p_stSetOutlineMode, 0x1u}, {(void *)r3n_fn_p_stSetOutlineMode}, {(void *)r3n_fn_p_stSetSPOCoordinates}, {(void *)r3n_fn_p_stSetSPOCoordinates}, {(void *)r3n_fn_p_stSetSPOCoordinates}, {(void *)r3n_fn_p_stSetSPOCoordinates}, {(void *)r3n_fn_p_stSetSPOCoordinates}, {(void *)r3n_fn_p_stSetSPOCoordinates}, {(void *)r3n_fn_p_stSetSPOCoordinates}, {(void *)r3n_fn_p_stSetSPOCoordinates}, {(void *)r3n_fn_p_stSetSPOCoordinates}, {(void *)r3n_fn_p_stSetSPOCoordinates}, {(void *)r3n_fn_p_stSetSOLCoordinates_SPOParam}, {(void *)r3n_fn_p_stSetSOLCoordinates_SPOParam}, {(void *)r3n_fn_p_stSetSOLCoordinates_SPOParam}, {(void *)r3n_fn_p_stSetSOLCoordinates_SPOParam}, {(void *)r3n_fn_p_stSetSOLCoordinates_SPOParam}, {(void *)r3n_fn_p_stSetSOLCoordinates_SOLParam}, {(void *)r3n_fn_p_stSetSOLCoordinates_SOLParam}, {(void *)r3n_fn_p_stSetSOLCoordinates_SOLParam}, {(void *)r3n_fn_p_stSetSOLCoordinates_SOLParam}, {(void *)r3n_fn_p_stSetSOLCoordinates_SOLParam}, {(void *)r3n_fn_p_stSOLEdit}, {(void *)r3n_fn_p_stSOLEdit}, {(void *)r3n_fn_p_stSOLEdit}, {(void *)r3n_fn_p_stSOLEdit}, {(void *)r3n_fn_p_stSOLEdit}, {(void *)r3n_fn_p_stSOLEdit}, {(void *)r3n_fn_p_stSPOSuperimpoed}, {(void *)r3n_fn_p_stSPORotate}, {(void *)r3n_fn_p_stSPORotate}, {(void *)r3n_fn_p_stSPORotate}, {(void *)r3n_fn_p_stSPORotate}, {(void *)r3n_fn_p_stSPORotate}, {(void *)r3n_fn_p_stSPORotate}, {(void *)r3n_fn_p_stSPORotate}, {(void *)r3n_fn_p_stSPORotate}, {(void *)r3n_fn_p_stSPORotate}, {(void *)r3n_fn_p_stSPORotate}, {(void *)r3n_fn_p_stSPORotate}, {(void *)r3n_fn_p_stSPORotate}, {(void *)r3n_fn_p_stSPORotate}, {(void *)r3n_fn_p_stSPORotate}, {(void *)r3n_fn_p_stSPORotate}, {(void *)r3n_fn_p_stSPORotate}, {(void *)r3n_fn_p_stSPORotate}, {(void *)r3n_fn_p_stSPORotate}, {(void *)r3n_fn_p_stSPORotate}, {(void *)r3n_fn_p_stSPORotate}, {(void *)r3n_fn_p_stSPORotateToIdentity}, {(void *)r3n_fn_p_stSPOChangeSighting}, {(void *)r3n_fn_p_stSPOChangeSighting}, {(void *)r3n_fn_p_stSPOChangeSighting}, {(void *)r3n_fn_p_stSPOChangeSighting}, {(void *)r3n_fn_p_stSPOChangeSighting}, {(void *)r3n_fn_p_stSPOChangeSighting}, {(void *)r3n_fn_p_stSPOChangeSighting}, {(void *)r3n_fn_p_stSPOChangeSighting}, {(void *)r3n_fn_p_stSPOChangeSighting}, {(void *)r3n_fn_p_stSPOChangeSighting}, {(void *)r3n_fn_p_stTractionFactorProcedure, 0x1u}, {(void *)r3n_fn_p_stTurnToPosition, 0x1u}, {(void *)r3n_fn_p_stTurnToPosition, 0x1u}, {(void *)r3n_fn_p_stSortArray}, {(void *)r3n_fn_p_stActiveJoystickAnal}, {(void *)r3n_fn_p_stActiveJoystickAnal}, {(void *)r3n_fn_p_stSetZDxSize, 0x1u}, {(void *)r3n_fn_p_stSetZDxSize, 0x1u}, {(void *)r3n_fn_p_stCode4ChangeCaractere}, {(void *)r3n_fn_p_stCode4FormateTexte}, {(void *)r3n_fn_p_stCode4FormateTexte}, {(void *)r3n_fn_p_stChangePersoHorizSighting, 0x1u}, {(void *)r3n_fn_p_stPlayDemo}, {(void *)r3n_fn_p_stPlayAutoDemo}, {(void *)r3n_fn_p_stSetCharacterMaskedForResearch}, {(void *)r3n_fn_p_stInitKeyBoardDirections}, {(void *)r3n_fn_p_stInitKeyBoardPadButton}, {(void *)r3n_fn_p_stSetCenterPosition}, {(void *)r3n_fn_p_stSetMaximalValues}, {(void *)r3n_fn_p_stSetTooFarLimit, 0x1u}, {(void *)r3n_fn_p_stSetTransparencyZone, 0x1u}, {(void *)r3n_fn_p_stBaseFrequenceForMenu}, {(void *)r3n_fn_p_stSaveSinusEffectContext}, {(void *)r3n_fn_p_stSaveSinusEffectContext}, {(void *)r3n_fn_p_stTextSuperImposed}, {(void *)r3n_fn_p_stSubAnimProc, 0x1u}, {(void *)r3n_fn_p_stSubAnimProc, 0x1u}, {(void *)r3n_fn_p_stSubAnimProc, 0x1u}, {(void *)r3n_fn_p_stSubAnimProc, 0x1u}, {(void *)r3n_fn_p_stSubAnimProc, 0x1u}, {(void *)r3n_fn_p_stSubAnimProc, 0x1u}, {(void *)r3n_fn_p_stSubAnimProc, 0x1u}, {(void *)r3n_fn_p_stSHWSetDynShadow, 0x1u}, {(void *)r3n_fn_p_stSHWSetDynShadow, 0x1u}, {(void *)r3n_fn_p_stSHWSetDynShadow, 0x1u}, {(void *)r3n_fn_p_stPS2SetLanguageProc}, {(void *)r3n_fn_p_stCallSubRoutine}, {(void *)r3n_fn_p_stACTSetRangeValue}, {(void *)r3n_fn_p_stCode4InternalLights, 0x1u}, {(void *)r3n_fn_p_stCode4InternalLights, 0x1u}, {(void *)r3n_fn_p_stToggleCinemascope}, {(void *)r3n_fn_p_stToggleCinemascope}, {(void *)r3n_fn_p_stSetCinemascopeRatio}, {(void *)r3n_CAM_fn_p_stUpdatePosition, 0x1u}, {(void *)r3n_CAM_fn_p_stUpdatePosition2}, {(void *)r3n_CAM_fn_p_stChangeVectorParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeVectorParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeRealParameter, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeTgtPerso, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeSecondTgtPerso, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeChannel, 0x1u}, {(void *)r3n_CAM_fn_p_stActivate, 0x1u}, {(void *)r3n_CAM_fn_p_stAssociateViewport}, {(void *)r3n_CAM_fn_p_stSetIAFlags, 0x1u}, {(void *)r3n_CAM_fn_p_stSetIAFlags, 0x1u}, {(void *)r3n_CAM_fn_p_stSetIAFlags, 0x1u}, {(void *)r3n_CAM_fn_p_stSetIAFlags, 0x1u}, {(void *)r3n_CAM_fn_p_stSetIAFlags, 0x1u}, {(void *)r3n_CAM_fn_p_stSetIAFlags, 0x1u}, {(void *)r3n_CAM_fn_p_stSetIAFlags, 0x1u}, {(void *)r3n_CAM_fn_p_stSetIAFlags, 0x1u}, {(void *)r3n_CAM_fn_p_stSetIAFlags, 0x1u}, {(void *)r3n_CAM_fn_p_stSetDNMFlags, 0x1u}, {(void *)r3n_CAM_fn_p_stSetDNMFlags, 0x1u}, {(void *)r3n_CAM_fn_p_stSetDNMFlags, 0x1u}, {(void *)r3n_CAM_fn_p_stSetDNMFlags, 0x1u}, {(void *)r3n_CAM_fn_p_stSetDNMFlags, 0x1u}, {(void *)r3n_CAM_fn_p_stSetDNMFlags, 0x1u}, {(void *)r3n_CAM_fn_p_stSetDNMFlags, 0x1u}, {(void *)r3n_CAM_fn_p_stSetDNMFlags, 0x1u}, {(void *)r3n_CAM_fn_p_stSetDNMFlags, 0x1u}, {(void *)r3n_CAM_fn_p_stSetDNMFlags, 0x1u}, {(void *)r3n_CAM_fn_p_stChangeConstants, 0x1u}, {(void *)r3n_CAM_fn_p_stConstants}, {(void *)r3n_CAM_fn_p_stConstants}, {(void *)r3n_CAM_fn_p_stShowInfo, 0x1u}, {(void *)r3n_CAM_fn_p_stSetForce, 0x1u}, {(void *)r3n_CAM_fn_p_stSetForce, 0x1u}, {(void *)r3n_CAM_fn_p_stSetForce, 0x1u}, {(void *)r3n_CAM_fn_p_stReset, 0x1u}, {(void *)r3n_CAM_fn_p_stForceBestPos, 0x1u}, {(void *)r3n_CAM_fn_p_stForceNormalState, 0x1u}, {(void *)r3n_CAM_fn_p_stForceMovingOnRail, 0x1u}, {(void *)r3n_CAM_fn_p_stCameraMode}, {(void *)r3n_CAM_fn_p_stCameraSetTransparencyFlag, 0x1u}, {(void *)r3n_fn_p_InitCamShooter, 0x1u}, {(void *)r3n_fn_p_RegisterDesignVar, 0x1u}, {(void *)r3n_fn_p_RegisterDesignVar, 0x1u}, {(void *)r3n_fn_p_RegisterDesignVar, 0x1u}, {(void *)r3n_fn_p_RegisterDesignVar, 0x1u}, {(void *)r3n_fn_p_RegisterDesignVar, 0x1u}, {(void *)r3n_fn_p_GetViewFinderVMT}, {(void *)r3n_fn_p_GetMainActorComports, 0x1u}, {(void *)r3n_fn_p_InitBackMode}, {(void *)r3n_fn_p_InitMarioMode}, {(void *)r3n_fn_p_InitStrafeLockMode}, {(void *)r3n_fn_p_AddMainActor}, {(void *)r3n_fn_p_RemoveMainActor}, {(void *)r3n_fn_p_SetSkin}, {(void *)r3n_fn_p_SetGCubeVersion}, {(void *)r3n_LNK_fn_p_InitAll}, {(void *)r3n_LNK_fn_p_SetAgo}, {(void *)r3n_LNK_fn_p_SetLag, 0x1u}, {(void *)r3n_LNK_fn_p_SetGaugeSpeed, 0x1u}, {(void *)r3n_LNK_fn_SetSendDataRate, 0x1u}, {(void *)r3n_LNK_fn_SetSendStatusPeriod, 0x1u}, {(void *)r3n_LNK_fn_SetLaunchSpeed, 0x1u}, {(void *)r3n_LNK_fn_SetFlagStraight, 0x1u}, {(void *)r3n_LNK_fn_SetUnlaunch, 0x1u}, {(void *)r3n_fn_p_stAGOProcedure}, {(void *)r3n_fn_p_stAGOProcedure}, {(void *)r3n_fn_p_stInGameMenuProcedure}, {(void *)r3n_fn_p_stJFFTXTProcedure}, {(void *)r3n_fn_p_stJFFTXTProcedure}, {(void *)r3n_fn_p_stJFFTXTProcedure}, {(void *)r3n_fn_p_stJFFTXTProcedure}, {(void *)r3n_fn_p_stJFFTXTProcedure}, {(void *)r3n_fn_p_stJFFTXTProcedure}, {(void *)r3n_fn_p_stJFFTXTProcedure}, {(void *)r3n_fn_p_stJFFTXTProcedure}, {(void *)r3n_fn_p_stJFFTXTProcedure}, {(void *)r3n_fn_p_stJFFTXTProcedure}, {(void *)r3n_fn_p_stJFFTXTProcedure}, {(void *)r3n_fn_p_stJFFTXTProcedure}, {(void *)r3n_fn_p_stJFFTXTSettings}, {(void *)r3n_fn_p_stJFFTXTSettings}, {(void *)r3n_fn_p_stJFFTXTSettings}, {(void *)r3n_fn_p_stJFFTXTSettings}, {(void *)r3n_fn_p_stJFFTXTSettings}, {(void *)r3n_fn_p_stJFFTXTGetBdBox}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */, 0x1u}, {0 /* code+0x51d70 fn_p_stDummy : pas en C */, 0x1u}, {(void *)r3n_fn_p_stCheatCodeProcedure}, {(void *)r3n_fn_p_stCheatCodeProcedure}, {(void *)r3n_fn_p_stCheatCodeProcedure}, {(void *)r3n_fn_p_stCheatCodeProcedure}, {(void *)r3n_fn_p_stMultiPlayerProcedure}, {(void *)r3n_fn_p_stMultiPlayerProcedure}, {(void *)r3n_fn_p_stMultiPlayerProcedure}, {(void *)r3n_fn_p_stMultiPlayerProcedure}, {(void *)r3n_fn_p_stAGOProcedure}, {(void *)r3n_fn_p_stAGOProcedure}, {(void *)r3n_fn_p_stAGOProcedure}, {(void *)r3n_fn_p_stAGOProcedure}, {(void *)r3n_fn_p_stJFFTXTProcedure}, {(void *)r3n_fn_p_stJFFTXTProcedure}, {(void *)r3n_fn_p_stJFFTXTProcedure}, {(void *)r3n_fn_p_stMultiPlayerProcedure}, {(void *)r3n_fn_p_stMultiPlayerProcedure}, {(void *)r3n_fn_p_st_SinusEffect_SetPreMultiplier}, {(void *)r3n_fn_p_stAGOProcedure}, {(void *)r3n_fn_p_stAGOProcedure}, {(void *)r3n_fn_p_stAGOProcedure}, {(void *)r3n_fn_p_stGcSetActiveMcSlot /* fn_p_stLogWindowProcedure : même code */}, {(void *)r3n_fn_p_stRLIProcedure2}, {(void *)r3n_fn_p_stRLIProcedure2}, {(void *)r3n_fn_p_stRLIProcedure2}, {(void *)r3n_fn_p_stVideoProcedure}, {(void *)r3n_fn_p_stVideoProcedure}, {(void *)r3n_fn_p_stVideoProcedure}, {(void *)r3n_fn_p_stVideoProcedure}, {(void *)r3n_fn_p_stSetVSyncWait}, {(void *)r3n_fn_p_stBrainActivationProcedure}, {(void *)r3n_fn_p_stBrainActivationProcedure}, {(void *)r3n_fn_p_stDisplaySegment}, {(void *)r3n_fn_p_stEndTransitionProcedure}, {(void *)r3n_fn_p_stStartCine}, {(void *)r3n_fn_p_stStartCine}, {(void *)r3n_fn_p_stLoadingLevel}, {(void *)r3n_fn_p_stDataPath}, {(void *)r3n_fn_p_stSAV2SaveProcedure}, {(void *)r3n_fn_p_stSAV2SaveProcedure}, {(void *)r3n_fn_p_stSAV2SaveProcedure}, {(void *)r3n_fn_p_stSAV2SaveProcedure}, {(void *)r3n_fn_p_stSAV2SaveProcedure}, {(void *)r3n_fn_p_stSAV2SaveProcedure}, {(void *)r3n_fn_p_stSAV2SaveProcedure}, {(void *)r3n_fn_p_stSAV2SaveProcedure}, {(void *)r3n_fn_p_stSAV2SaveProcedure}, {(void *)r3n_fn_p_stSAV2SaveProcedure}, {(void *)r3n_fn_p_stSAV2SaveProcedure}, {(void *)r3n_fn_p_stSAV2SaveProcedure}, {(void *)r3n_fn_p_stSAV2SaveProcedure}, {(void *)r3n_fn_p_stSAV2SaveProcedure}, {(void *)r3n_fn_p_stSAV2SaveProcedure}, {(void *)r3n_fn_p_stSAV2SaveProcedure}, {(void *)r3n_fn_p_stSAV2SaveProcedure}, {(void *)r3n_fn_p_stSAV2SaveProcedure}, {(void *)r3n_fn_p_stSAV2SaveProcedure}, {(void *)r3n_fn_p_stSCT_UltraProcedure, 0x1u}, {(void *)r3n_fn_p_stSCT_UltraProcedure, 0x1u}, {(void *)r3n_fn_p_stPortalActivationProcedure}, {(void *)r3n_fn_p_stPortalActivationProcedure}, {0 /* code+0x4ec80 fn_p_stLogFileProcedure : pas en C */}, {0 /* code+0x4ec80 fn_p_stLogFileProcedure : pas en C */}, {0 /* code+0x4ec80 fn_p_stLogFileProcedure : pas en C */}, {(void *)r3n_fn_p_stFFBProcedures}, {(void *)r3n_fn_p_stFFBProcedures}, {(void *)r3n_fn_p_stFFBProcedures}, {(void *)r3n_fn_p_stFFBProcedures}, {(void *)r3n_fn_p_stFFBProcedures}, {(void *)r3n_fn_p_stFFBProcedures}, {(void *)r3n_fn_p_stFFBProcedures}, {(void *)r3n_fn_p_stFFBProcedures}, {(void *)r3n_fn_p_stFFBProcedures}, {(void *)r3n_fn_p_stFFBProcedures}, {(void *)r3n_fn_p_stSoundProcedure, 0x1u}, {(void *)r3n_fn_p_stSoundProcedure, 0x1u}, {(void *)r3n_fn_p_stSoundProcedure}, {(void *)r3n_fn_p_stSoundProcedure}, {(void *)r3n_fn_p_stSoundProcedureSendRequest, 0x1u}, {(void *)r3n_fn_p_stSoundProcedureSendRequest, 0x1u}, {(void *)r3n_fn_p_stSoundProcedureSendRequest, 0x1u}, {(void *)r3n_fn_p_stSoundProcedureSendRequest, 0x1u}, {(void *)r3n_fn_p_stSoundProcedureSendRequest}, {(void *)r3n_fn_p_stSoundProcedureSendRequest}, {(void *)r3n_fn_p_stSoundProcedureSendRequest}, {(void *)r3n_fn_p_stSoundProcedureSendRequest}, {(void *)r3n_fn_p_stSoundProcedureSendRequest, 0x1u}, {(void *)r3n_fn_p_stSoundProcedureSendRequest, 0x1u}, {(void *)r3n_fn_p_stSoundProcedureSendRequest, 0x1u}, {(void *)r3n_fn_p_stSoundProcedureSendRequest}, {(void *)r3n_fn_p_stSoundProcedureSendRequest}, {(void *)r3n_fn_p_stSoundProcedureSendRequest}, {(void *)r3n_fn_p_stSoundProcedureChangeVolumeId, 0x1u}, {(void *)r3n_fn_p_stSoundProcedureChangeVolumeId, 0x1u}, {(void *)r3n_fn_p_stSoundProcedureChangeVolumeId, 0x1u}, {(void *)r3n_fn_p_stSoundProcedureStopRequest}, {(void *)r3n_fn_p_stSoundProcedureStopRequest}, {(void *)r3n_fn_p_stSoundProcedureStopRequest}, {(void *)r3n_fn_p_stSoundProcedureStopRequest}, {(void *)r3n_fn_p_stSoundProcedureStopRequest}, {(void *)r3n_fn_p_stSoundProcedureStopRequest}, {(void *)r3n_fn_p_stLipsChannelControl, 0x1u}, {(void *)r3n_fn_p_stLipsChannelControl, 0x1u}, {(void *)r3n_fn_p_stSoundProcedure}, {(void *)r3n_fn_p_stSoundProcedure}, {(void *)r3n_fn_p_stSoundProcedure}, {(void *)r3n_fn_p_stSoundProcedure}, {(void *)r3n_fn_p_stSoundProcedureSetVolume}, {(void *)r3n_fn_p_stSoundProcedureSetVolume}, {(void *)r3n_fn_p_stSoundProcedureSetVolume}, {(void *)r3n_fn_p_stSoundProcedureSetVolume}, {(void *)r3n_fn_p_stSoundProcedureSetVolume}, {(void *)r3n_fn_p_stSoundProcedureChangeVolume}, {(void *)r3n_fn_p_stSoundProcedureChangeVolume}, {(void *)r3n_fn_p_stSoundProcedureChangeVolume}, {(void *)r3n_fn_p_stSoundProcedureChangeVolume}, {(void *)r3n_fn_p_stSoundProcedureChangeVolume}, {(void *)r3n_fn_p_stSoundProcedurePause}, {(void *)r3n_fn_p_stSoundProcedurePause}, {(void *)r3n_fn_p_stSoundProcedurePause}, {(void *)r3n_fn_p_stSoundProcedurePause}, {(void *)r3n_fn_p_stSoundProcedurePause}, {(void *)r3n_fn_p_stSoundProcedurePause}, {(void *)r3n_fn_p_stSoundProcedureResume}, {(void *)r3n_fn_p_stSoundProcedureResume}, {(void *)r3n_fn_p_stSoundProcedureResume}, {(void *)r3n_fn_p_stSoundProcedureResume}, {(void *)r3n_fn_p_stSoundProcedureResume}, {(void *)r3n_fn_p_stSoundProcedureResume}, {(void *)r3n_fn_p_stSetDopplerEffect}, {(void *)r3n_fn_p_stSetInStereoMode}, {(void *)r3n_fn_p_stSetPrevMusicFadeOut}, {(void *)r3n_fn_p_stSetRollOffDistances, 0x1u}, {(void *)r3n_fn_p_stSetRollOffDistances}, {(void *)r3n_fn_p_stSaveCurrentSoundRequest}, {(void *)r3n_fn_p_stSaveCurrentSoundRequest}, {(void *)r3n_fn_p_stMusicMarkerSlotControlProcedure}, {(void *)r3n_fn_p_stSoundProcedurePS2ChangeReverb}, {(void *)r3n_fn_p_stSoundProcedurePS2SetReverbOn}, {(void *)r3n_fn_p_stSoundProcedureSendRequest}, {(void *)r3n_fn_p_stSetGameMode}, {(void *)r3n_fn_p_stSetGameMode}, {(void *)r3n_fn_p_stDoNotLoadTextures}, {(void *)r3n_fn_p_stVisualMaterialProcedure}, {(void *)r3n_fn_p_stHandleFamilyDynamicLoad}, {(void *)r3n_fn_p_stHandleActorDynamicLoad}, {(void *)r3n_fn_p_stMonitoringStart}, {(void *)r3n_fn_p_stMonitoringStop}, {(void *)r3n_fn_p_stCreateToby}, {(void *)r3n_fn_p_stAddSegmentToToby}, {(void *)r3n_fn_p_stTobySetTransparency}, {(void *)r3n_fn_p_stTobyDestroy}, {(void *)r3n_fn_p_stTobySetMaterial}, {(void *)r3n_fn_p_stScreenProc}, {(void *)r3n_fn_p_stScreenProc}, {(void *)r3n_fn_p_stScreenProc}, {(void *)r3n_fn_p_stMCProc}, {(void *)r3n_fn_p_stBulletTimeProc}, {(void *)r3n_fn_p_stDemoProc}, {(void *)r3n_fn_p_stSetCurrentValueAsInit, 0x1u}, {(void *)r3n_fn_p_stSetCheapCharacterDistance}, {(void *)r3n_fn_p_stSetCheapCharacterDistance}, {(void *)r3n_fn_p_stSetCheapCharacterTimer}, {(void *)r3n_fn_p_stSetCheapCharacterRefObj}, {(void *)r3n_fn_p_stSetCheapCharacterMode}, {(void *)r3n_fn_p_stSetCheapCharacterListAura}, {(void *)r3n_fn_p_stSetCheapCharacterPos}, {(void *)r3n_fn_p_stSetCheapCharacterPos}, {(void *)r3n_fn_p_stAddCheapCharacter}, {(void *)r3n_fn_p_stResetCheapCharacterList}, {(void *)r3n_fn_p_stActivateCheapCharacter}, {(void *)r3n_fn_p_stActivateCheapCharacter}, {(void *)r3n_fn_p_stSetCheapCharacterOptions}, {(void *)r3n_fn_p_stR3SetValue}, {(void *)r3n_fn_p_stR3SetValue}, {(void *)r3n_fn_p_stR3SetValue}, {(void *)r3n_fn_p_stR3SetValue}, {(void *)r3n_fn_p_stR3SetValue}, {(void *)r3n_fn_p_stR3SetValue}, {(void *)r3n_fn_p_stR3SetValue}, {(void *)r3n_fn_p_stWaterEffect_SetRandomPerturbationGeneration}, {(void *)r3n_fn_p_stWaterEffect_GenerateImpulse}, {(void *)r3n_fn_p_stWaterEffect_GenerateSplash}, {(void *)r3n_fn_p_stAGOProcedure}, {(void *)r3n_fn_p_stAGOProcedure}, {(void *)r3n_fn_p_stTakePictureProcedure}, {(void *)r3n_fn_p_stTakePictureProcedure}, {(void *)r3n_fn_p_stSFX_ActivateLightReflection}, {(void *)r3n_fn_p_stSFX_ActivateWaterCircles}, {(void *)r3n_fn_p_stGcSetActiveMcSlot}, {0 /* code+0x4d8c0 fn_p_stGcResetToIpl : pas en C */}, {(void *)r3n_fn_p_stChangeActionProcedure, 0x1u}, {(void *)r3n_fn_p_stChangeActionProcedure, 0x1u}, {(void *)r3n_fn_p_stChangeActionProcedure, 0x1u}, {(void *)r3n_fn_p_st2DMenuProcedure}, {(void *)r3n_fn_p_st2DMenuProcedure}, {(void *)r3n_fn_p_st2DMenuProcedure}, {(void *)r3n_fn_p_st2DMenuProcedure}, {(void *)r3n_fn_p_st2DMenuProcedure}, {(void *)r3n_fn_p_stAllowNormalsRecomputing, 0x1u}};   /* données+0xcef8 */
AI_tdstCheatCodes_ AI_g_stCheatCodes;   /* données+0x255cc8 */
ubiU8 AI_g_ucProcedureResult;   /* données+0x16fce0 */
#endif /* R3_NATIVE */
