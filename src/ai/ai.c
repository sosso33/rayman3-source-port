/*
 * ai.c — module AI : interprète des arbres de comportement. Globales : src/ai/globals.tsv.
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

/* 0x74eb0 — évalue le nœud selon son type ; rend le nœud qui suit l'expression évaluée */
tdstNodeInterpret *fn_p_stEvalTree(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    return AI_g_a_fnEvalNode[p_stNode->ucType](hSO, p_stNode, p_stParam);
}

/* 0x755e0 — condition : ses arguments suivent le nœud ; résultat booléen */
tdstNodeInterpret *fn_p_stEvalCondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                        tdstGetSetParam *p_stParam)
{
    ubiS32 lResult = 0;
    AI_tdfnCondition p_fnCondition = (AI_tdfnCondition)fn_p_fn_pGetConditionFunctionPtr(p_stNode->lParam);
    tdstNodeInterpret *p_stNext = p_fnCondition(hSO, p_stNode + 1, &lResult);

    p_stParam->uParam.lValue = lResult != 0;
    p_stParam->eType = AI_C_eGetSetTypeBoolean;
    return p_stNext;
}

/* 0x75440 */
tdstNodeInterpret *fn_p_stEvalOperator(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                       tdstGetSetParam *p_stParam)
{
    AI_tdfnEvalNode p_fnOperator = (AI_tdfnEvalNode)fn_p_fn_pGetOperatorFunctionPtr(p_stNode->lParam);
    return p_fnOperator(hSO, p_stNode + 1, p_stParam);
}

/* 0x75510 */
tdstNodeInterpret *fn_p_stEvalFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                       tdstGetSetParam *p_stParam)
{
    AI_tdfnEvalNode p_fnFunction = (AI_tdfnEvalNode)fn_p_fn_pGetFunctionFunctionPtr(p_stNode->lParam);
    return p_fnFunction(hSO, p_stNode + 1, p_stParam);
}

/* 0x75310 — procédure : AI_g_ucProcedureResult est remis à zéro avant l'appel, et sa valeur après l'appel (bit 2
 * retiré) devient le résultat */
tdstNodeInterpret *fn_p_stEvalProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                        tdstGetSetParam *p_stParam)
{
    AI_tdfnProcedure p_fnProcedure = (AI_tdfnProcedure)fn_p_fn_pGetProcedureFunctionPtr(p_stNode->lParam);
    tdstNodeInterpret *p_stNext;

    AI_g_ucProcedureResult = 0;
    p_stNext = p_fnProcedure(hSO, p_stNode + 1);
    p_stParam->uParam.lValue = AI_g_ucProcedureResult & ~4u;
    p_stParam->eType = AI_C_eGetSetTypeProcedure;
    return p_stNext;
}

/* ---- lot jeu ---- */
extern ubiU8 AI_g_ucErmModuleId;
ubiU8 Erm_fn_ucInitErrMsg(void);

/* 0x724b0 — identifiant du module auprès du gestionnaire d'erreurs, au premier appel */
void AI_fn_vFirstInit(void)
{
    if (AI_g_ucErmModuleId == 255)
        AI_g_ucErmModuleId = Erm_fn_ucInitErrMsg();
}
