/*
 * interp.c — moteur de l'interprète : évaluation d'un arbre de règles, sous-programmes, parcours des arguments,
 * table d'actions, comportements. Globales : src/ai_interp/globals.tsv.
 */
#include "ai_interp.h"
#include "../platform/r3_port.h"

extern AI_tdfnEvalNode AI_g_a_fnEvalNode[];
extern ubiU8 AI_g_ucProcedureResult;
extern ubiU8 AI_g_bActionFromTable;
extern ubiU8 AI_g_ucActionResultFlags;
extern ubiU8 AI_g_bScheduleRunning;
extern ubiU8 AI_g_ucCurrentRule;
extern ubiU8 AI_g_ucSubRoutineDepth;
extern tdstNodeInterpret *AI_g_p_stCurrentSubRoutineNode;
extern tdstIntelligence *AI_g_p_stCurrentIntelligence;

void fn_vUnuseCurrentActionTableEntry(tdstIntelligence *p_stIntell);
void fn_vUnuseAllRulesWhichHaveGreaterNumRule(tdstIntelligence *p_stIntell, ubiU8 ucRule);
void fn_vUseCurrentActionTableEntry(tdstIntelligence *p_stIntell, ubiU8 ucRule, tdstNodeInterpret *p_stNode);
void fn_vInitActionTable(tdstIntelligence *p_stIntell);

/* 0x74ca0 — évalue les nœuds d'un arbre les uns après les autres jusqu'à une fin (fin d'arbre, arrêt,
 * changement de comportement, fin d'action) ; le résultat (drapeaux AI_C_ucResult…) va dans p_stParam */
tdstNodeInterpret *fn_p_stIntelligenceEvalTreeEngine(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                     tdstGetSetParam *p_stParam)
{
    ubiU8 ucResult, ucFlags, ucTableFlags;

    for (;;) {
        ubiU8 ucDepth = p_stNode->ucDepth;

        p_stNode = AI_g_a_fnEvalNode[p_stNode->ucType](hSO, p_stNode, p_stParam);
        ucTableFlags = AI_g_ucActionResultFlags;
        ucFlags = (ubiU8)p_stParam->uParam.lValue;
        if (!(ucTableFlags & AI_C_ucResultFromTable)) {
            if (AI_g_bActionFromTable == 0) {
                /* les drapeaux de l'entrée de la table s'ajoutent, sauf pour une libération au même niveau */
                if (!(ucFlags & AI_C_ucResultUnuseAction) || p_stNode->ucDepth != ucDepth)
                    ucFlags = (ucFlags & AI_C_ucResultTableMask) | ucTableFlags;
                AI_g_ucActionResultFlags = AI_C_ucResultFromTable;
                AI_g_bActionFromTable = 1;
            } else {
                AI_g_bActionFromTable = 0;
            }
        }
        ucResult = ucFlags;
        if ((ucFlags & AI_C_ucResultChangeComport) || (ucFlags & AI_C_ucResultEndAction))
            break;
        if (ucFlags & AI_C_ucResultUnuseAction)
            fn_vUnuseCurrentActionTableEntry(AI_g_p_stCurrentIntelligence);
        if (ucFlags & AI_C_ucResultBreakRule) {
            fn_vUnuseAllRulesWhichHaveGreaterNumRule(AI_g_p_stCurrentIntelligence, AI_g_ucCurrentRule);
            break;
        }
        if (p_stNode->ucType == AI_C_ucNodeTypeEndTree) {
            ucResult = AI_C_ucResultChangeComport;
            break;
        }
        if (ucFlags & AI_C_ucResultStop)
            break;
        if (AI_g_bScheduleRunning != 0)
            AI_g_p_stCurrentIntelligence->p_stCurrentSchedule = p_stNode;
    }
    p_stParam->uParam.lValue = ucResult;
    p_stParam->eType = AI_C_eGetSetTypeProcedure;
    return p_stNode;
}

/* 0x75290 — nœud qui suit l'argument : premier nœud moins profond que p_stNode, ou fin de l'arbre */
tdstNodeInterpret *fn_p_stSwapNextParameter(tdstNodeInterpret *p_stNode)
{
    ubiU8 ucDepth = p_stNode->ucDepth;

    for (p_stNode++; p_stNode->ucDepth >= ucDepth; p_stNode++)
        if (p_stNode->ucType == AI_C_ucNodeTypeEndTree)
            break;
    return p_stNode;
}

/* 0x75220 — saute l'argument p_stNode (profondeur prise au nœud précédent) : premier nœud de profondeur au plus
 * égale à celle du nœud précédent, ou fin de l'arbre */
tdstNodeInterpret *fn_p_stSwapNextParameter2(tdstNodeInterpret *p_stNode)
{
    ubiU8 ucDepth = p_stNode[-1].ucDepth;

    for (; p_stNode->ucDepth > ucDepth; p_stNode++)
        if (p_stNode->ucType == AI_C_ucNodeTypeEndTree)
            break;
    return p_stNode;
}

/* 0x751a0 — nœud qui suit l'argument p_stNode et tous ses fils */
tdstNodeInterpret *fn_p_stSkipThisArgument(tdstNodeInterpret *p_stNode)
{
    ubiU8 ucDepth = p_stNode->ucDepth;

    for (p_stNode++; p_stNode->ucDepth > ucDepth; p_stNode++)
        if (p_stNode->ucType == AI_C_ucNodeTypeEndTree)
            break;
    return p_stNode;
}

/* 0x78710 — nombre d'arguments directs (fils de profondeur +1) du nœud qui précède p_stNode */
ubiU8 fn_ucGetTreeNbParam(tdstNodeInterpret *p_stNode)
{
    ubiU8 ucDepth = p_stNode[-1].ucDepth;
    ubiU8 ucNbParam = 0;

    for (; p_stNode->ucDepth > ucDepth; p_stNode++) {
        if (p_stNode->ucType == AI_C_ucNodeTypeEndTree)
            break;
        if (p_stNode->ucDepth == ucDepth + 1)
            ucNbParam++;
    }
    return ucNbParam;
}

/* 0x75400 — fixe le résultat de la procédure en cours */
void fn_vSetProcedureActionReturn(ubiU8 ucResult)
{
    AI_g_ucProcedureResult = ucResult;
}

/* ---- Table d'actions ---- */

/* 0x71300 — indice de l'entrée utilisée par la règle ucRule, ou le nombre d'entrées si aucune */
ubiU8 fn_ucIsRuleInActionTable(tdstIntelligence *p_stIntell, ubiU8 ucRule)
{
    tdstActionTable *p_stTable = p_stIntell->p_stActionTable;
    ubiU8 ucNbEntries = p_stTable->ucNbEntries;
    tdstActionTableEntry *p_stEntry;
    ubiU8 i;

    if (p_stTable->ucNbEntriesUsed == 0)
        return ucNbEntries;
    p_stEntry = p_stTable->d_stActionTableEntry;
    for (i = 0; i < ucNbEntries; i++, p_stEntry++)
        if (p_stEntry->bUsed != 0 && p_stEntry->ucRule == ucRule)
            return i;
    return ucNbEntries;
}

/* 0x70ab0 — nœud de l'entrée ucEntry ; ses drapeaux deviennent ceux de l'action en cours */
tdstNodeInterpret *fn_p_stGetTableAction(tdstIntelligence *p_stIntell, ubiU8 ucEntry)
{
    AI_g_bActionFromTable = p_stIntell->p_stActionTable->d_stActionTableEntry[ucEntry].bNewAction;
    AI_g_ucActionResultFlags = p_stIntell->p_stActionTable->d_stActionTableEntry[ucEntry].ucResultFlags;
    return p_stIntell->p_stActionTable->d_stActionTableEntry[ucEntry].p_stNode;
}

/* 0x76c20 — appel d'un sous-programme (macro) : son arbre courant reprend là où l'action de la règle en cours
 * l'avait laissé, sinon au début */
tdstNodeInterpret *fn_p_stEvalSubRoutine(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                         tdstGetSetParam *p_stParam, tdstMacro *p_stMacro)
{
    tdstNodeInterpret *p_stSavedNode;
    ubiU8 ucEntry, ucFlags;

    AI_g_ucSubRoutineDepth++;
    p_stSavedNode = AI_g_p_stCurrentSubRoutineNode;
    AI_g_p_stCurrentSubRoutineNode = p_stNode;

    ucEntry = fn_ucIsRuleInActionTable(AI_g_p_stCurrentIntelligence, AI_g_ucCurrentRule);
    if (ucEntry >= AI_g_p_stCurrentIntelligence->p_stActionTable->ucNbEntries
        || fn_p_stGetTableAction(AI_g_p_stCurrentIntelligence, ucEntry) != AI_g_p_stCurrentSubRoutineNode)
        p_stMacro->p_stCurrentTree->p_stNodeInterpret = p_stMacro->p_stInitTree->p_stNodeInterpret;

    fn_p_stIntelligenceEvalTreeEngine(hSO, p_stMacro->p_stCurrentTree->p_stNodeInterpret, p_stParam);
    ucFlags = (ubiU8)p_stParam->uParam.lValue;
    AI_g_ucSubRoutineDepth--;

    if (ucFlags & AI_C_ucResultChangeComport) {
        p_stMacro->p_stCurrentTree->p_stNodeInterpret = p_stMacro->p_stInitTree->p_stNodeInterpret;
        p_stParam->uParam.lValue = 0;
        p_stParam->eType = AI_C_eGetSetTypeProcedure;
        AI_g_p_stCurrentSubRoutineNode = p_stSavedNode;
        return p_stNode + 1;
    }
    if (ucFlags & AI_C_ucResultEndAction) {
        p_stMacro->p_stCurrentTree->p_stNodeInterpret = p_stMacro->p_stInitTree->p_stNodeInterpret;
        AI_g_p_stCurrentSubRoutineNode = p_stSavedNode;
        return p_stNode + 1;
    }
    ucEntry = fn_ucIsRuleInActionTable(AI_g_p_stCurrentIntelligence, AI_g_ucCurrentRule);
    if (ucEntry >= AI_g_p_stCurrentIntelligence->p_stActionTable->ucNbEntries)
        return p_stNode;                     /* (le nœud sauvegardé n'est pas rétabli) */
    {
        tdstNodeInterpret *p_stAction = fn_p_stGetTableAction(AI_g_p_stCurrentIntelligence, ucEntry);
        if (p_stAction->ucType != AI_C_ucNodeTypeSubRoutine) {
            p_stMacro->p_stCurrentTree->p_stNodeInterpret = p_stAction;
            fn_vUnuseCurrentActionTableEntry(AI_g_p_stCurrentIntelligence);
            fn_vUseCurrentActionTableEntry(AI_g_p_stCurrentIntelligence, AI_g_ucCurrentRule,
                                           AI_g_p_stCurrentSubRoutineNode);
        }
    }
    AI_g_p_stCurrentSubRoutineNode = p_stSavedNode;
    return p_stNode;
}

/* ---- Paramètres de l'action en cours ---- */

/* Table d'actions de l'intelligence active du perso (intelligence ou réflexe) */
static tdstActionTableEntry *fn_p_stCurrentActionEntry(HIE_tdstSuperObject *hSO)
{
    AI_tdstMind *p_stMind = AI_M_p_stMind(hSO);
    tdstIntelligence *p_stIntell = p_stMind->bDoingIntel != 0 ? p_stMind->p_stIntelligence : p_stMind->p_stReflex;
    tdstActionTable *p_stTable = p_stIntell->p_stActionTable;

    return &p_stTable->d_stActionTableEntry[p_stTable->ucCurrentEntry];
}

/* 0x707f0 0x706b0 — paramètre entier de l'action en cours */
ubiS32 fn_lGetActionParamlValue(ubiU8 ucParam, HIE_tdstSuperObject *hSO)
{
    return fn_p_stCurrentActionEntry(hSO)->a_uParam[ucParam].lValue;
}

/* 0x70880 0x70750 */
void fn_vSetActionParamlValue(ubiU8 ucParam, HIE_tdstSuperObject *hSO, ubiS32 lValue)
{
    fn_p_stCurrentActionEntry(hSO)->a_uParam[ucParam].lValue = lValue;
}

#ifdef R3_NATIVE
/* 0x706b0 0x70750 (alias de l'original : même code que les deux précédentes) — paramètre « état » de l'action en
 * cours : un pointeur, rangé en natif sur 8 octets dans l'union de 12 (l'alias tronquait l'adresse) */
void *fn_xGetActionParamStateValue(ubiU8 ucParam, HIE_tdstSuperObject *hSO)
{
    void *hState;

    R3_MemMove(&hState, &fn_p_stCurrentActionEntry(hSO)->a_uParam[ucParam], sizeof hState);
    return hState;
}

void fn_vSetActionParamStateValue(ubiU8 ucParam, HIE_tdstSuperObject *hSO, void *hState)
{
    R3_MemMove(&fn_p_stCurrentActionEntry(hSO)->a_uParam[ucParam], &hState, sizeof hState);
}
#endif

/* ---- Comportements ---- */

/* 0x78860 — remet l'intelligence sur son comportement initial */
void fn_vReinitComport(tdstIntelligence *p_stIntell)
{
    tdstComport *p_stInit = p_stIntell->p_stInitComport;

    p_stIntell->p_stPrevComport = p_stIntell->p_stCurrentComport;
    p_stIntell->p_stCurrentComport = p_stInit;
    fn_vInitActionTable(p_stIntell);
    if (p_stInit->p_stSchedule != NULL)
        p_stIntell->p_stCurrentSchedule = p_stInit->p_stSchedule->p_stNodeInterpret;
    else
        p_stIntell->p_stCurrentSchedule = NULL;
    p_stIntell->p_stPrevComport = p_stIntell->p_stCurrentComport;
}

/* 0x787a0 — change de comportement ; rend toujours 1 */
ubiU8 fn_ucChangeComportIntell(tdstIntelligence *p_stIntell, tdstComport *p_stComport)
{
    p_stIntell->p_stPrevComport = p_stIntell->p_stCurrentComport;
    p_stIntell->p_stCurrentComport = p_stComport;
    fn_vInitActionTable(p_stIntell);
    if (p_stComport->p_stSchedule != NULL)
        p_stIntell->p_stCurrentSchedule = p_stComport->p_stSchedule->p_stNodeInterpret;
    else
        p_stIntell->p_stCurrentSchedule = NULL;
    return 1;
}

/* 0x70520 — emplacement du paramètre vecteur de l'action en cours */
MTH3D_tdstVector *fn_p_stGetActionParamp_stVertex(ubiU8 ucParam, HIE_tdstSuperObject *hSO)
{
    return &fn_p_stCurrentActionEntry(hSO)->a_uParam[ucParam].stVertex;
}

/* 0x705c0 — paramètre vecteur de l'action en cours (recopie mot à mot, la table relue à chaque composante) */
void fn_vSetActionParamp_stVertex(ubiU8 ucParam, HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stVertex)
{
    AI_tdstMind *p_stMind = AI_M_p_stMind(hSO);
    tdstIntelligence *p_stIntell = p_stMind->bDoingIntel != 0 ? p_stMind->p_stIntelligence : p_stMind->p_stReflex;
    tdstActionTable *p_stTable;

    p_stTable = p_stIntell->p_stActionTable;
    R3_CopyWord(&p_stTable->d_stActionTableEntry[p_stTable->ucCurrentEntry].a_uParam[ucParam].stVertex.xX,
                &p_stVertex->xX);
    p_stTable = p_stIntell->p_stActionTable;
    R3_CopyWord(&p_stTable->d_stActionTableEntry[p_stTable->ucCurrentEntry].a_uParam[ucParam].stVertex.xY,
                &p_stVertex->xY);
    p_stTable = p_stIntell->p_stActionTable;
    R3_CopyWord(&p_stTable->d_stActionTableEntry[p_stTable->ucCurrentEntry].a_uParam[ucParam].stVertex.xZ,
                &p_stVertex->xZ);
}

/* 0x70910 — paramètre réel de l'action en cours */
MTH_tdxReal fn_xGetActionParamxValue(ubiU8 ucParam, HIE_tdstSuperObject *hSO)
{
    return fn_p_stCurrentActionEntry(hSO)->a_uParam[ucParam].xValue;
}

/* 0x709a0 */
void fn_vSetActionParamxValue(ubiU8 ucParam, HIE_tdstSuperObject *hSO, MTH_tdxReal xValue)
{
    fn_p_stCurrentActionEntry(hSO)->a_uParam[ucParam].xValue = xValue;
}

/* 0x71190 — première entrée libre de la table d'actions, ou le nombre d'entrées si elle est pleine */
ubiU8 fn_ucFindPlaceInActionTable(tdstIntelligence *p_stIntell)
{
    tdstActionTable *p_stTable = p_stIntell->p_stActionTable;
    ubiU8 ucNbEntries = p_stTable->ucNbEntries;
    tdstActionTableEntry *p_stEntry;
    ubiU8 i;

    if (!(p_stTable->ucNbEntriesUsed < ucNbEntries))
        return ucNbEntries;
    p_stEntry = p_stTable->d_stActionTableEntry;
    for (i = 0; i < ucNbEntries; i++, p_stEntry++)
        if (p_stEntry->bUsed == 0)
            return i;
    return ucNbEntries;
}

/* 0x71230 — indice de l'entrée utilisée par la règle ucRule pour le nœud p_stNode, ou le nombre d'entrées */
ubiU8 fn_ucIsRuleAndNodeInActionTable(tdstIntelligence *p_stIntell, ubiU8 ucRule, tdstNodeInterpret *p_stNode)
{
    tdstActionTable *p_stTable = p_stIntell->p_stActionTable;
    ubiU8 ucNbEntries = p_stTable->ucNbEntries;
    tdstActionTableEntry *p_stEntry;
    ubiU8 i;

    if (p_stTable->ucNbEntriesUsed == 0)
        return ucNbEntries;
    p_stEntry = p_stTable->d_stActionTableEntry;
    for (i = 0; i < ucNbEntries; i++, p_stEntry++)
        if (p_stEntry->bUsed != 0 && p_stEntry->ucRule == ucRule && p_stEntry->p_stNode == p_stNode)
            return i;
    return ucNbEntries;
}

/* ---- Distances aux points de passage ---- */

extern MTH_tdxReal AI_g_xDistanceWaypointMax;
extern MTH_tdxReal AI_g_xDistanceWaypointMin;

/* 0x700e0 */
MTH_tdxReal fn_xGetDistanceWaypointMax(void)
{
    return AI_g_xDistanceWaypointMax;
}

/* 0x70120 */
MTH_tdxReal fn_xGetDistanceWaypointMin(void)
{
    return AI_g_xDistanceWaypointMin;
}

/* 0x70160 */
void fn_vSetDistanceWaypointMax(MTH_tdxReal xDistance)
{
    AI_g_xDistanceWaypointMax = xDistance;
}

/* 0x701a0 */
void fn_vSetDistanceWaypointMin(MTH_tdxReal xDistance)
{
    AI_g_xDistanceWaypointMin = xDistance;
}

/* 0x701e0 */
void fn_vInitDistanceWaypoint(void)
{
    AI_g_xDistanceWaypointMin = 0.0f;
    AI_g_xDistanceWaypointMax = 0.0f;
}

/* ---- Réinitialisation de l'esprit ---- */

void fn_vSetUltraOperatorPerso(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hOther);
void fn_vReinitDesignerVariablesWithFlags(AI_tdstMind *p_stMind, ubiU32 eObjectInit);
void ReinitDesignerVariables(AI_tdstMind *p_stMind);

/* 0x71c20 — remet l'esprit dans son état initial (comportements, variables de conception selon le type
 * d'initialisation) */
void fn_vReinitAIWithFlags(AI_tdstMind *p_stMind, ubiU32 eObjectInit)
{
    if (p_stMind == NULL)
        return;
    fn_vSetUltraOperatorPerso(NULL, NULL);
    if (p_stMind != NULL) {
        if (p_stMind->p_stIntelligence != NULL)
            fn_vReinitComport(p_stMind->p_stIntelligence);
        if (p_stMind->p_stReflex != NULL)
            fn_vReinitComport(p_stMind->p_stReflex);
    }
    fn_vReinitDesignerVariablesWithFlags(p_stMind, eObjectInit);
}

/* 0x71cf0 — remet l'esprit dans son état initial */
void fn_vReinitAI(AI_tdstMind *p_stMind)
{
    if (p_stMind == NULL)
        return;
    fn_vSetUltraOperatorPerso(NULL, NULL);
    if (p_stMind != NULL) {
        if (p_stMind->p_stIntelligence != NULL)
            fn_vReinitComport(p_stMind->p_stIntelligence);
        if (p_stMind->p_stReflex != NULL)
            fn_vReinitComport(p_stMind->p_stReflex);
    }
    ReinitDesignerVariables(p_stMind);
}

/* ---- Évaluation des nœuds ---- */

extern ubiU8 AI_g_bMetaActionRunning;

/* rend un octet (déclaré int : l'original n'étend pas forcément le registre ; l'appelant tronque) */
typedef ubiS32 (*AI_tdfnMetaAction)(HIE_tdstSuperObject *hSO);
typedef tdstNodeInterpret *(*AI_tdfnMetaActionInit)(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode);

AI_tdfnEvalNode fn_p_fn_pGetKeyWordFunctionPtr(ubiU32 eKeyWordId);
AI_tdfnMetaAction fn_p_fn_pGetMetaActionFunctionPtr(ubiU32 eMetaActionId);
AI_tdfnMetaActionInit fn_p_fn_pGetMetaActionInitFunctionPtr(ubiU32 eMetaActionId);
ubiU8 fn_ucGetDsgVar(ubiU8 ucDsgVar, ubiU8 ucIndex, AI_tdstMind *p_stMind, tdstGetSetParam *p_stParam);
ubiS32 fn_ucGetFieldValue(ubiU32 eFieldId, HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam);
ubiU8 fn_ucFindPlaceInActionTable(tdstIntelligence *p_stIntell);
ubiU8 fn_ucIsRuleAndNodeInActionTable(tdstIntelligence *p_stIntell, ubiU8 ucRule, tdstNodeInterpret *p_stNode);
void fn_vUnuseAllRulesFromSchedule(tdstIntelligence *p_stIntell);
void fn_vOnAIErm_M_UpdateLastError(ubiU16 uwErrorNumber, char *szMessage);

#define AI_C_uwErmFieldNotFound 10           /* lecture d'un champ impossible (supposé) */
#define AI_C_uwErmActionTableFull 24         /* table d'actions pleine */

/* 0x756e0 — mot-clé : sa fonction évalue les nœuds qui suivent */
tdstNodeInterpret *fn_p_stEvalKeyWord(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                      tdstGetSetParam *p_stParam)
{
    AI_tdfnEvalNode p_fnKeyWord = fn_p_fn_pGetKeyWordFunctionPtr(p_stNode->lParam);

    return p_fnKeyWord(hSO, p_stNode + 1, p_stParam);
}

/* 0x76910 — référence à une variable de conception du perso */
tdstNodeInterpret *fn_p_stEvalDsgVarRef(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                        tdstGetSetParam *p_stParam)
{
    fn_ucGetDsgVar((ubiU8)p_stNode->lParam, 0, AI_M_p_stMind(hSO), p_stParam);
    return p_stNode + 1;
}

/* 0x769d0 — champ du perso (erreur si la lecture échoue) */
tdstNodeInterpret *fn_p_stEvalField(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                    tdstGetSetParam *p_stParam)
{
    if ((ubiU8)fn_ucGetFieldValue(p_stNode->lParam, hSO, p_stParam) == 0)
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmFieldNotFound, NULL);
    return p_stNode + 1;
}

/* 0x76b90 — appel d'une macro */
tdstNodeInterpret *fn_p_stEvalMacro(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                    tdstGetSetParam *p_stParam)
{
    return fn_p_stEvalSubRoutine(hSO, p_stNode, p_stParam, (tdstMacro *)p_stNode->pParam);
}

/* Valeur réelle d'un résultat (entier converti) */
static MTH_tdxReal fn_xParamToReal(tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        return p_stParam->uParam.xValue;
    return (MTH_tdxReal)p_stParam->uParam.lValue;
}

/* 0x76300 — vecteur construit à partir de ses trois arguments */
tdstNodeInterpret *fn_p_stEvalVector(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                     tdstGetSetParam *p_stParam)
{
    MTH_tdxReal xX, xY, xZ;

    p_stNode++;
    p_stNode = AI_g_a_fnEvalNode[p_stNode->ucType](hSO, p_stNode, p_stParam);
    xX = fn_xParamToReal(p_stParam);
    p_stNode = AI_g_a_fnEvalNode[p_stNode->ucType](hSO, p_stNode, p_stParam);
    xY = fn_xParamToReal(p_stParam);
    p_stNode = AI_g_a_fnEvalNode[p_stNode->ucType](hSO, p_stNode, p_stParam);
    xZ = fn_xParamToReal(p_stParam);
    p_stParam->uParam.stVector.xX = xX;
    p_stParam->uParam.stVector.xY = xY;
    p_stParam->uParam.stVector.xZ = xZ;
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return p_stNode;
}

/* Fin de l'argument d'une méta-action ; sa longueur (en nœuds) est mémorisée dans le nœud au premier passage */
static tdstNodeInterpret *fn_p_stMetaActionEnd(tdstNodeInterpret *p_stNode)
{
    tdstNodeInterpret *p_stEnd;
    ubiU8 ucDepth;

    if (p_stNode->uwNodeToSkip != 0)
        return p_stNode + p_stNode->uwNodeToSkip;
    ucDepth = p_stNode->ucDepth;
    for (p_stEnd = p_stNode + 1; p_stEnd->ucDepth > ucDepth; p_stEnd++)
        if (p_stEnd->ucType == AI_C_ucNodeTypeEndTree)
            break;
    p_stNode->uwNodeToSkip = (ubiU16)(p_stEnd - p_stNode);
    return p_stEnd;
}

/* 0x74f50 — méta-action (action sur plusieurs images) : poursuivie si la règle en cours l'a déjà lancée, sinon
 * initialisée dans une nouvelle entrée de la table d'actions */
tdstNodeInterpret *fn_p_stEvalMetaAction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                         tdstGetSetParam *p_stParam)
{
    tdstNodeInterpret *p_stActionNode = AI_g_ucSubRoutineDepth != 0 ? AI_g_p_stCurrentSubRoutineNode : p_stNode;
    tdstIntelligence *p_stIntell = AI_g_p_stCurrentIntelligence;
    ubiU8 ucEntry = fn_ucIsRuleAndNodeInActionTable(p_stIntell, AI_g_ucCurrentRule, p_stActionNode);
    ubiU32 eMetaAction;
    tdstNodeInterpret *p_stNext;

    AI_g_p_stCurrentIntelligence->p_stActionTable->ucCurrentEntry = ucEntry;
    if (ucEntry < p_stIntell->p_stActionTable->ucNbEntries) {
        /* méta-action en cours : on la poursuit */
        eMetaAction = p_stNode->lParam;
        p_stNext = fn_p_stMetaActionEnd(p_stNode);
        p_stParam->uParam.lValue = (ubiU8)fn_p_fn_pGetMetaActionFunctionPtr(eMetaAction)(hSO);
        p_stParam->eType = AI_C_eGetSetTypeProcedure;
        AI_g_bMetaActionRunning = 1;
        return p_stNext;
    }

    fn_vUnuseAllRulesWhichHaveGreaterNumRule(p_stIntell, AI_g_ucCurrentRule);
    p_stIntell = AI_g_p_stCurrentIntelligence;
    ucEntry = fn_ucFindPlaceInActionTable(p_stIntell);
    AI_g_p_stCurrentIntelligence->p_stActionTable->ucCurrentEntry = ucEntry;
    if (!(ucEntry < p_stIntell->p_stActionTable->ucNbEntries)) {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmActionTableFull, NULL);
        p_stParam->uParam.lValue = 0;
        p_stParam->eType = AI_C_eGetSetTypeProcedure;
        return NULL;
    }
    fn_vUseCurrentActionTableEntry(p_stIntell, AI_g_ucCurrentRule, p_stNode);
    eMetaAction = p_stNode->lParam;
    AI_g_bMetaActionRunning = 1;
    p_stNext = fn_p_fn_pGetMetaActionInitFunctionPtr(eMetaAction)(hSO, p_stNode + 1);
    p_stParam->uParam.lValue = (ubiU8)fn_p_fn_pGetMetaActionFunctionPtr(eMetaAction)(hSO);
    p_stParam->eType = AI_C_eGetSetTypeProcedure;
    return p_stNext;
}

/* ---- Moteurs de l'intelligence ---- */

/* 0x74b20 — évalue les règles du comportement courant dans l'ordre ; une règle qui finit une action relance
 * l'évaluation, un changement de comportement passe à la suivante ; rend 1 si une règle arrête les suivantes */
ubiU8 fn_ucIntelligenceRulesEngine(HIE_tdstSuperObject *hSO, tdstIntelligence *p_stIntell)
{
    tdstGetSetParam stParam;

    AI_g_p_stCurrentIntelligence = p_stIntell;
    AI_g_bScheduleRunning = 0;
    for (;;) {
        ubiU8 ucNbEntries = p_stIntell->p_stActionTable->ucNbEntries;
        ubiS8 cLastRule = (ubiS8)(p_stIntell->p_stCurrentComport->ucNbRules - 1);
        ubiS8 cRule;
        ubiU8 bRestart = 0;

        for (cRule = 0; cRule <= cLastRule; cRule++) {
            tdstNodeInterpret *p_stTree;
            ubiU8 ucEntry, ucResult;

            AI_g_ucCurrentRule = (ubiU8)(cRule + 1);
            ucEntry = fn_ucIsRuleInActionTable(p_stIntell, (ubiU8)(cRule + 1));
            if (ucEntry < ucNbEntries)
                p_stTree = fn_p_stGetTableAction(p_stIntell, ucEntry);
            else
                p_stTree = p_stIntell->p_stCurrentComport->d_stRules[(ubiU8)cRule].p_stNodeInterpret;
            fn_p_stIntelligenceEvalTreeEngine(hSO, p_stTree, &stParam);
            ucResult = (ubiU8)stParam.uParam.lValue;
            if (ucResult & AI_C_ucResultBreakRule)
                return 1;
            if (ucResult & AI_C_ucResultEndAction) {
                AI_g_bMetaActionRunning = 0;
                bRestart = 1;
                break;
            }
            if (!(ucResult & AI_C_ucResultChangeComport))
                return 0;
        }
        if (!bRestart)
            return 0;
    }
}

/* 0x749d0 — évalue l'emploi du temps à partir du nœud courant (ou de l'action en cours de la règle 0) ;
 * rend les drapeaux du résultat, AI_C_ucResultChangeComport s'il n'y a pas d'emploi du temps */
ubiU8 fn_ucIntelligenceScheduleEngine(HIE_tdstSuperObject *hSO, tdstIntelligence *p_stIntell)
{
    tdstGetSetParam stParam;
    tdstNodeInterpret *p_stNode, *p_stNext;
    ubiU8 ucEntry, ucResult;

    AI_g_p_stCurrentIntelligence = p_stIntell;
    AI_g_bScheduleRunning = 1;
    p_stNode = p_stIntell->p_stCurrentSchedule;
    if (p_stNode == NULL)
        return AI_C_ucResultChangeComport;
    AI_g_ucCurrentRule = 0;
    ucEntry = fn_ucIsRuleInActionTable(p_stIntell, 0);
    if (ucEntry < p_stIntell->p_stActionTable->ucNbEntries)
        p_stNode = fn_p_stGetTableAction(p_stIntell, ucEntry);
    if (p_stNode->ucType == AI_C_ucNodeTypeEndTree)
        p_stNode = p_stIntell->p_stCurrentComport->p_stSchedule->p_stNodeInterpret;
    p_stNext = fn_p_stIntelligenceEvalTreeEngine(hSO, p_stNode, &stParam);
    ucResult = (ubiU8)stParam.uParam.lValue;
    if (!(ucResult & AI_C_ucResultEndAction) && !(ucResult & AI_C_ucResultStop))
        p_stIntell->p_stCurrentSchedule = p_stNext;
    return ucResult;
}

/* 0x74890 — une image de l'intelligence : règles puis emploi du temps ; rend 1 si une méta-action a tourné */
ubiU8 fn_bIntelligenceEngine(HIE_tdstSuperObject *hSO, tdstIntelligence *p_stIntell)
{
    ubiU8 bMetaAction = 0;
    ubiU8 ucResult;

    do {
        AI_g_bMetaActionRunning = 0;
        ucResult = fn_ucIntelligenceRulesEngine(hSO, p_stIntell);
        if (!(ucResult & AI_C_ucResultEndAction)) {
            if ((ucResult & AI_C_ucResultBreakRule) || AI_g_bMetaActionRunning != 0) {
                ubiU8 ucEntry = fn_ucIsRuleInActionTable(p_stIntell, 0);
                if (ucEntry < p_stIntell->p_stActionTable->ucNbEntries) {
                    p_stIntell->p_stCurrentSchedule = fn_p_stGetTableAction(p_stIntell, ucEntry);
                    fn_vUnuseAllRulesFromSchedule(p_stIntell);
                }
            } else {
                ucResult = fn_ucIntelligenceScheduleEngine(hSO, p_stIntell);
            }
        }
        bMetaAction |= AI_g_bMetaActionRunning;
    } while ((ucResult & AI_C_ucResultEndAction) && !(ucResult & AI_C_ucResultBreakRule));
    return bMetaAction;
}

/* 0x72390 — réflexe du perso */
ubiU8 fn_bDoReflexPerso(HIE_tdstSuperObject *hSO)
{
    AI_tdstMind *p_stMind = AI_M_p_stMind(hSO);

    p_stMind->bDoingIntel = 0;
    if (p_stMind->p_stReflex == NULL)
        return 0;
    return fn_bIntelligenceEngine(hSO, p_stMind->p_stReflex);
}

/* 0x72420 — intelligence du perso */
ubiU8 fn_bDoIntelligencePerso(HIE_tdstSuperObject *hSO)
{
    AI_tdstMind *p_stMind = AI_M_p_stMind(hSO);

    p_stMind->bDoingIntel = 1;
    if (p_stMind->p_stIntelligence == NULL)
        return 0;
    return fn_bIntelligenceEngine(hSO, p_stMind->p_stIntelligence);
}

/* 0x72520 — esprit vide */
AI_tdstMind *fn_pstAllocMind(void)
{
    AI_tdstMind *p_stMind = HMU_fn_p_vMalloc(sizeof(AI_tdstMind), 0);

    p_stMind->p_stAIModel = NULL;
    p_stMind->p_stIntelligence = NULL;
    p_stMind->p_stReflex = NULL;
    p_stMind->p_stDsgMem = NULL;
    p_stMind->bDoingIntel = 0;
    return p_stMind;
}

/* ---- Saut relatif dans l'arbre (mot-clé « goto ») ---- */

extern ubiU8 AI_g_ucErmModuleId;
char *fn_szFindPersonalTypeNameOfPersonalType(ubiS32 lPersonalType);
void Erm_fn_ClearLastError(ubiU32 ulChannel);

#define AI_C_uwErmGoto 78                     /* erreur : saut nul ou hors de l'arbre (supposé) */

/* Signale une erreur de saut, avec le nom du type personnel du perso */
static void AI_fn_vGotoError(HIE_tdstSuperObject *hSO, const char *szFormat)
{
    char szMessage[200];
    tdstEngineObject *p_stObject = hSO->ulTypeOfLinkedObject == HIE_C_ulActor ? M_hEngineObject(hSO) : NULL;

    sprintf(szMessage, szFormat,
            fn_szFindPersonalTypeNameOfPersonalType(p_stObject->h_StandardGame->otObjectPersonalType));
    Erm_fn_v_UpdateLastError(AI_C_uwErmModuleAI, AI_g_ucErmModuleId, 0, AI_C_uwErmGoto, -1, 255, 0, szMessage);
    Erm_fn_ClearLastError(0);
}

/* 0x31f80 — saut de n nœuds (argument, entier ou réel tronqué) à partir du nœud qui suit l'argument : en arrière,
 * pas avant le début de la règle en cours ; en avant, sans passer une fin d'arbre. Erreur (et pas de saut) si n
 * est nul ou si le saut sort de l'arbre. */
tdstNodeInterpret *fn_p_stEngineGotoKeyWord(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                            tdstGetSetParam *p_stParam)
{
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    tdstNodeInterpret *p_stTarget;
    ubiS32 lJump, lCount;

    lJump = p_stParam->eType == AI_C_eGetSetTypeReal ? R3_FloatToS32(p_stParam->uParam.xValue)
                                                      : p_stParam->uParam.lValue;
    p_stParam->uParam.lValue = 0;
    p_stParam->eType = AI_C_eGetSetTypeProcedure;
    if (lJump == 0) {
        AI_fn_vGotoError(hSO, "parameter zero in %s");
        return p_stNext;
    }
    if (lJump < 0) {
        p_stTarget = p_stNext + lJump;
        if (p_stTarget >= AI_g_p_stCurrentIntelligence->p_stCurrentComport->d_stRules[AI_g_ucCurrentRule]
                              .p_stNodeInterpret)
            return p_stTarget;
        AI_fn_vGotoError(hSO, "out of interpret tree (negative) in %s");
        return p_stNext;
    }
    p_stTarget = p_stNext;
    for (lCount = lJump; lCount > 0; lCount--) {
        if (p_stTarget->ucType == AI_C_ucNodeTypeEndTree) {
            AI_fn_vGotoError(hSO, "out of interpret tree (positive) in %s");
            return p_stNext;
        }
        p_stTarget++;
    }
    return p_stTarget;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU8 AI_g_bActionFromTable;   /* données+0x16fc0c */
ubiU8 AI_g_bMetaActionRunning;   /* données+0x16fcea */
ubiU8 AI_g_bScheduleRunning;   /* données+0x16fce9 */
tdstIntelligence *AI_g_p_stCurrentIntelligence;   /* données+0x16fcec */
tdstNodeInterpret *AI_g_p_stCurrentSubRoutineNode;   /* données+0x16fce4 */
ubiU8 AI_g_ucActionResultFlags;   /* données+0x16fc0d */
ubiU8 AI_g_ucCurrentRule;   /* données+0x16fceb */
ubiU8 AI_g_ucErmModuleId = 0xffu;   /* données+0x133c8 */
ubiU8 AI_g_ucSubRoutineDepth;   /* données+0x16fce8 */
MTH_tdxReal AI_g_xDistanceWaypointMax;   /* données+0x16fbec */
MTH_tdxReal AI_g_xDistanceWaypointMin;   /* données+0x16fbf0 */
#endif /* R3_NATIVE */
