/*
 * refs.c — évaluation des nœuds de valeur immédiate des arbres de l'IA (constantes, réels, vecteurs constants,
 * références vers des objets du jeu) : la valeur est le paramètre du nœud, typée selon le nœud ; rend le nœud
 * suivant. Globales : src/ai_interp/globals.tsv.
 *
 * EN: refs.c — evaluation of the immediate value nodes of the AI trees (constants, floats, constant vectors,
 * references to game objects): the value is the node's parameter, typed according to the node; returns the
 * next node. Globals: src/ai_interp/globals.tsv.
 */
#include "ai_interp.h"

/* Copie du paramètre du nœud (mot entier : bits conservés, entier ou référence ; copié sur la largeur d'un pointeur)
 * avec le type eType ; rend le nœud suivant
 * EN: Copy of the node's parameter (whole word: bits preserved, integer or reference; copied on the width of a
 * pointer) with type eType; returns the next node */
static inline tdstNodeInterpret *AI_fn_p_stEvalWord(tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam,
                                                    ubiS32 eType)
{
    p_stParam->uParam.pValue = p_stNode->pParam;
    p_stParam->eType = eType;
    return p_stNode + 1;
}

/* 0x75820 — graphe | EN: graph */
tdstNodeInterpret *fn_p_stEvalGraph(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypeGraph);
}

/* 0x758a0 — capacités | EN: capabilities */
tdstNodeInterpret *fn_p_stEvalCaps(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypeCapability);
}

/* 0x75920 — lumière | EN: light */
tdstNodeInterpret *fn_p_stEvalLight(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypeLight);
}

/* 0x759a0 — matériau visuel | EN: visual material */
tdstNodeInterpret *fn_p_stEvalVisualMaterialRef(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypeVisualMaterial);
}

/* 0x75a30 — matériau de jeu | EN: game material */
tdstNodeInterpret *fn_p_stEvalGameMaterialRef(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypeGameMaterial);
}

/* 0x75ac0 — générateur de particules | EN: particle generator */
tdstNodeInterpret *fn_p_stEvalParticleGenerator(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypeParticleGenerator);
}

/* 0x75b50 — texte | EN: text */
tdstNodeInterpret *fn_p_stEvalTextRef(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypeText);
}

/* 0x75bd0 — comportement | EN: behavior */
tdstNodeInterpret *fn_p_stEvalComportRef(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypeComport);
}

/* 0x75e00 — famille | EN: family */
tdstNodeInterpret *fn_p_stEvalFamilyRef(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypeFamily);
}

/* 0x75e90 — événement sonore | EN: sound event */
tdstNodeInterpret *fn_p_stEvalSoundEventRef(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypeSoundEvent);
}

/* 0x75f20 — synchronisation labiale | EN: lip sync */
tdstNodeInterpret *fn_p_stEvalLipsSynchroRef(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypeLipsSynchro);
}

/* 0x75fb0 — chaîne | EN: string */
tdstNodeInterpret *fn_p_stEvalString(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypeString);
}

/* 0x76030 — masque | EN: mask */
tdstNodeInterpret *fn_p_stEvalMask(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypeCollideMask);
}

/* 0x760b0 — identifiant de variable de conception | EN: design variable identifier */
tdstNodeInterpret *fn_p_stEvalDsgVarId(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypeDsgVarId);
}

/* 0x76130 — module */
tdstNodeInterpret *fn_p_stEvalModuleRef(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypeModule);
}

/* 0x761c0 — point de passage | EN: waypoint */
tdstNodeInterpret *fn_p_stEvalWayPointRef(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypeWayPointRef);
}

/* 0x76550 — action */
tdstNodeInterpret *fn_p_stEvalActionRef(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypeAction);
}

/* 0x765e0 — perso | EN: character */
tdstNodeInterpret *fn_p_stEvalPersoRef(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypePerso);
}

/* 0x76660 — table d'objets | EN: object table */
tdstNodeInterpret *fn_p_stEvalObjectTableRef(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypeObjectTable);
}

/* 0x766f0 — liens de super-objets | EN: superobject links */
tdstNodeInterpret *fn_p_stEvalSOLinksRef(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypeSOLinks);
}

/* 0x76780 — super-objet | EN: superobject */
tdstNodeInterpret *fn_p_stEvalSuperObjectRef(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypeSuperObject);
}

/* 0x76810 — entrée | EN: entry */
tdstNodeInterpret *fn_p_stEvalButton(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypeButton);
}

/* 0x76890 — constante entière | EN: integer constant */
tdstNodeInterpret *fn_p_stEvalConstant(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypeInteger);
}

/* 0x76a90 — modèle | EN: model */
tdstNodeInterpret *fn_p_stEvalModelRef(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypeModel);
}

/* 0x76b10 — couleur | EN: color */
tdstNodeInterpret *fn_p_stEvalColor(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    return AI_fn_p_stEvalWord(p_stNode, p_stParam, AI_C_eGetSetTypeColor);
}

/* 0x764d0 — réel (copié par lfs/stfs) | EN: float (copied by lfs/stfs) */
tdstNodeInterpret *fn_p_stEvalReal(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    p_stParam->uParam.xValue = *(MTH_tdxReal *)&p_stNode->lParam;
    p_stParam->eType = AI_C_eGetSetTypeReal;
    return p_stNode + 1;
}

/* 0x76250 — vecteur constant : le nœud pointe sur le vecteur (pointeur relu à chaque composante, copie mot à mot)
 * EN: constant vector: the node points to the vector (pointer re-read for each component, copied word by word) */
tdstNodeInterpret *fn_p_stEvalConstantVector(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                             tdstGetSetParam *p_stParam)
{
    (void)hSO;
    R3_CopyWord(&p_stParam->uParam.stVector.xX, &((MTH3D_tdstVector *)p_stNode->pParam)->xX);
    R3_CopyWord(&p_stParam->uParam.stVector.xY, &((MTH3D_tdstVector *)p_stNode->pParam)->xY);
    R3_CopyWord(&p_stParam->uParam.stVector.xZ, &((MTH3D_tdstVector *)p_stNode->pParam)->xZ);
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return p_stNode + 1;
}

/* 0x75c60 — fin de macro : résultat vide de procédure ; nœud suivant (fn_p_stEvalBeginMacro est en 0x75ce0)
 * EN: end of macro: empty procedure result; next node (fn_p_stEvalBeginMacro is at 0x75ce0) */
tdstNodeInterpret *fn_p_stEvalEndMacro(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                       tdstGetSetParam *p_stParam)
{
    (void)hSO;
    p_stParam->uParam.lValue = 0;
    p_stParam->eType = AI_C_eGetSetTypeProcedure;
    return p_stNode + 1;
}

/* 0x75ce0 — début de macro : résultat vide de procédure ; nœud suivant
 * EN: start of macro: empty procedure result; next node */
tdstNodeInterpret *fn_p_stEvalBeginMacro(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                         tdstGetSetParam *p_stParam)
{
    (void)hSO;
    p_stParam->uParam.lValue = 0;
    p_stParam->eType = AI_C_eGetSetTypeProcedure;
    return p_stNode + 1;
}

#define AI_C_lEndOfTreeResult 16              /* valeur rendue par la fin d'arbre (supposé : marqueur de fin)
                                               * EN: value returned by the end of tree (assumed: end marker) */

/* 0x75d70 — fin de l'arbre : on reste sur ce nœud | EN: end of the tree: we stay on this node */
tdstNodeInterpret *fn_p_stEvalEndOfTree(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                        tdstGetSetParam *p_stParam)
{
    (void)hSO;
    p_stParam->uParam.lValue = AI_C_lEndOfTreeResult;
    p_stParam->eType = AI_C_eGetSetTypeProcedure;
    return p_stNode;
}
