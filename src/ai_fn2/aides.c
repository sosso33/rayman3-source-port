/*
 * aides.c — aides communes aux procédures et opérateurs de l'IA : personnage désigné par l'ultra-opérateur,
 * table des types de variables du concepteur, changement de comportement.
 */
#include "ai_fn2.h"

#define AI_C_ucProcedureReturnChangeComport 8 /* valeur rendue par la procédure après un changement de comportement (supposé) */

/* 0x69690 — personnage visé par l'ultra-opérateur : celui qu'un opérateur « perso. » a mémorisé, sinon le
 * super-objet courant. Le personnage mémorisé n'est consommé que si ucOperator est non nul (sinon *p_hPerso
 * n'est pas écrit). */
void fn_vGetUltraOperatorPerso(ubiU8 ucOperator, HIE_tdstSuperObject *hSO, HIE_tdstSuperObject **p_hPerso)
{
    HIE_tdstSuperObject **p_hUltraPerso = &AI_g_hUltraOperatorPerso;

    if (*p_hUltraPerso == NULL) {
        *p_hPerso = hSO;
        return;
    }
    if (ucOperator == 0)
        return;
    *p_hPerso = *p_hUltraPerso;
    *p_hUltraPerso = NULL;
}

/* 0x69720 — mémorise le personnage de l'ultra-opérateur (rien si c'est le super-objet courant) */
void fn_vSetUltraOperatorPerso(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hPerso)
{
    if (hSO == hPerso)
        hPerso = NULL;
    AI_g_hUltraOperatorPerso = hPerso;
}

/* 0x6a590 — évalue le personnage d'un opérateur « perso. » (valeur : objet moteur) ; rend le nœud suivant */
tdstNodeInterpret *fn_p_stOperatorGetPerso(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                           HIE_tdstSuperObject **p_hPerso)
{
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas */
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    tdstEngineObject_ *p_stObject = (tdstEngineObject_ *)stParam.uParam.hSuperObject;

    *p_hPerso = fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame);
    return p_stNext;
}

/* 0x6c630 — fonction d'écriture d'une variable du concepteur selon son type */
void *fn_p_fn_pGetDsgVarSetFunctionPtr(ubiS32 eDsgVarTypeId)
{
    return AI_g_a_stDsgVarTypeTable[eDsgVarTypeId].p_fnSet;
}

/* 0x6c690 — fonction de lecture d'une variable du concepteur selon son type */
void *fn_p_fn_pGetDsgVarGetFunctionPtr(ubiS32 eDsgVarTypeId)
{
    return AI_g_a_stDsgVarTypeTable[eDsgVarTypeId].p_fnGet;
}

/* 0x66080 — change le comportement de l'intelligence s'il diffère du comportement courant ; si le changement a
 * eu lieu et que bKeepGoing est nul, la procédure en cours rend « comportement changé » (supposé : arrêt du
 * script courant) */
void fn_vInternalChangeComportProcedure(tdstIntelligence_ *p_stIntell, tdstComport_ *p_stComport, ubiU8 bKeepGoing)
{
    if (p_stIntell->p_stCurrentComport == p_stComport)
        return;
    if ((ubiU8)fn_ucChangeComportIntell(p_stIntell, p_stComport) == 0)
        return;
    if (bKeepGoing != 0)
        return;
    AI_g_lLoopDepth = 0;   /* plus aucune boucle en cours */
    fn_vSetProcedureActionReturn(AI_C_ucProcedureReturnChangeComport);
}
