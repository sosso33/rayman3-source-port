/*
 * ai.h — module AI : interprète des arbres de comportement (scripts compilés des personnages).
 *
 * Un comportement est une suite de nœuds de 8 octets. Le type du nœud (octet +7) choisit la fonction
 * d'évaluation dans une table (mot-clé, condition, opérateur, fonction, procédure, champ, variable…) ; les
 * conditions, opérateurs, fonctions et procédures sont eux-mêmes rangés dans des tables par identifiant.
 * Toutes ces tables contiennent des pointeurs de fonction : chaque appel est un appel indirect.
 */
#ifndef R3_AI_H
#define R3_AI_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../hie/hie.h"

/* Nœud de l'arbre de l'IA (8 octets). Une fonction ou procédure reçoit le nœud qui suit le sien : son
 * identifiant est le paramètre du nœud précédent. */
typedef struct tdstNodeInterpret {
    ubiS32 lParam;                        /* +0x00 identifiant, constante, ou référence selon le type */
    ubiU8 aUnknown04[3];                  /* +0x04 (profondeur…) */
    ubiU8 ucType;                         /* +0x07 type du nœud : indice dans AI_g_a_fnEvalNode */
} tdstNodeInterpret;
R3_CHECK_OFFSET(tdstNodeInterpret, ucType, 7);

/* Valeur rendue par l'évaluation d'un nœud */
typedef struct tdstGetSetParam {
    union {
        ubiS32 lValue;
        MTH_tdxReal xValue;
        HIE_tdstSuperObject *hSuperObject;
        MTH3D_tdstVector stVector;
    } uParam;                             /* +0x00 */
    ubiS32 eType;                         /* +0x0c type de la valeur (AI_C_eGetSetType…) */
} tdstGetSetParam;
R3_CHECK_OFFSET(tdstGetSetParam, eType, 0xc);

#define AI_C_eGetSetTypeBoolean 6         /* résultat d'une condition (supposé booléen / entier) */
#define AI_C_eGetSetTypeProcedure 20      /* « résultat » d'une procédure (supposé) */

/* Évaluation d'un nœud, d'un opérateur, d'une fonction : rend le nœud suivant */
typedef tdstNodeInterpret *(*AI_tdfnEvalNode)(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                              tdstGetSetParam *p_stParam);
/* Procédure : pas de valeur rendue */
typedef tdstNodeInterpret *(*AI_tdfnProcedure)(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode);
/* Condition : vrai si *p_lResult est non nul au retour */
typedef tdstNodeInterpret *(*AI_tdfnCondition)(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                               ubiS32 *p_lResult);

/* Entrée des tables de conditions, fonctions et procédures (8 octets ; la table des opérateurs n'a que les
 * pointeurs) */
typedef struct AI_tdstFunctionTableEntry {
    void *p_fnFunction;                   /* +0x00 AI_tdfnEvalNode, AI_tdfnProcedure ou AI_tdfnCondition */
    ubiU8 ucFlags;                        /* +0x04 (rôle inconnu : 0 ou 1) */
    ubiU8 aPad05[3];
} AI_tdstFunctionTableEntry;

void *fn_p_fn_pGetConditionFunctionPtr(ubiS32 eCondId);
void *fn_p_fn_pGetFunctionFunctionPtr(ubiS32 eFuncId);
void *fn_p_fn_pGetProcedureFunctionPtr(ubiS32 eProcedureId);
void *fn_p_fn_pGetOperatorFunctionPtr(ubiS32 eOperatorId);

tdstNodeInterpret *fn_p_stEvalTree(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam);
tdstNodeInterpret *fn_p_stEvalCondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                        tdstGetSetParam *p_stParam);
tdstNodeInterpret *fn_p_stEvalOperator(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                       tdstGetSetParam *p_stParam);
tdstNodeInterpret *fn_p_stEvalFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                       tdstGetSetParam *p_stParam);
tdstNodeInterpret *fn_p_stEvalProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                        tdstGetSetParam *p_stParam);

#endif
