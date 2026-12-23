/*
 * ai.h — module AI : interprète des arbres de comportement (scripts compilés des personnages), et types de l'IA
 * partagés par tous les modules (nœuds, valeurs, esprit, intelligence, comportements, variables de conception).
 *
 * Un comportement est une suite de nœuds de 8 octets. Le type du nœud (octet +7) choisit la fonction
 * d'évaluation dans une table (mot-clé, condition, opérateur, fonction, procédure, champ, variable…) ; les
 * conditions, opérateurs, fonctions et procédures sont eux-mêmes rangés dans des tables par identifiant.
 * Toutes ces tables contiennent des pointeurs de fonction : chaque appel est un appel indirect.
 *
 * EN: ai.h — AI module: behavior tree interpreter (compiled character scripts), and AI types shared by all
 * modules (nodes, values, mind, intelligence, behaviors, design variables).
 *
 * A behavior is a sequence of 8-byte nodes. The node type (byte +7) selects the evaluation function in a
 * table (keyword, condition, operator, function, procedure, field, variable…); the conditions, operators,
 * functions and procedures are themselves stored in tables by identifier.
 * All these tables contain function pointers: every call is an indirect call.
 */
#ifndef R3_AI_H
#define R3_AI_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../hie/hie.h"

/* ---- Nœuds et valeurs ------------------------------------------------------------------------------------
 * EN: ---- Nodes and values ------------------------------------------------------------------------------------ */

/* Nœud de l'arbre de l'IA (8 octets). Une fonction ou procédure reçoit le nœud qui suit le sien : son
 * identifiant est le paramètre du nœud précédent.
 * EN: AI tree node (8 bytes). A function or procedure receives the node that follows its own: its
 * identifier is the parameter of the preceding node. */
typedef struct tdstNodeInterpret {
    union {                               /* +0x00 identifiant, constante, ou référence selon le type
                                           * EN: +0x00 identifier, constant, or reference depending on the type */
        ubiS32 lParam;                    /* identifiant, constante entière (ou bits d'un réel)
                                           * EN: identifier, integer constant (or bits of a float) */
        void *pParam;                     /* référence (vecteur constant, macro, comportement, perso…) : la
                                             disposition 64 bits diffère de celle du fichier (traduite au chargement)
                                             EN: reference (constant vector, macro, behavior, character…): the
                                             64-bit layout differs from that of the file (translated at load time) */
    };
    ubiU16 uwNodeToSkip;                  /* +0x04 nombre de nœuds jusqu'à la fin de l'argument ou de la boucle,
                                             mémorisé au premier saut (0 : pas encore calculé)
                                             EN: +0x04 number of nodes up to the end of the argument or of the loop,
                                             memorized on the first skip (0: not computed yet) */
    ubiU8 ucDepth;                        /* +0x06 profondeur du nœud dans l'arbre
                                           * EN: +0x06 depth of the node in the tree */
    ubiU8 ucType;                         /* +0x07 type du nœud : indice dans AI_g_a_fnEvalNode
                                           * EN: +0x07 node type: index into AI_g_a_fnEvalNode */
} tdstNodeInterpret;
R3_CHECK_OFFSET(tdstNodeInterpret, uwNodeToSkip, 4);
R3_CHECK_OFFSET(tdstNodeInterpret, ucDepth, 6);
R3_CHECK_OFFSET(tdstNodeInterpret, ucType, 7);

/* Types de nœud (ucType), d'après la table AI_g_a_fnEvalNode (fn_p_stEvalKeyWord, …Condition, …Operator,
 * …Function, …Procedure, …MetaAction, …Field, …DsgVarRef aux indices 0 à 5, 9, 10 et 11)
 * EN: Node types (ucType), according to the AI_g_a_fnEvalNode table (fn_p_stEvalKeyWord, …Condition, …Operator,
 * …Function, …Procedure, …MetaAction, …Field, …DsgVarRef at indices 0 to 5, 9, 10 and 11) */
#define AI_C_ucNodeTypeKeyWord 0
#define AI_C_ucNodeTypeCondition 1
#define AI_C_ucNodeTypeOperator 2             /* « perso.champ », « perso.variable »…
                                               * EN: "character.field", "character.variable"… */
#define AI_C_ucNodeTypeFunction 3
#define AI_C_ucNodeTypeProcedure 4
#define AI_C_ucNodeTypeMetaAction 5
#define AI_C_ucNodeTypeEndTree 8              /* fin de l'arbre | EN: end of the tree */
#define AI_C_ucNodeTypeField 9                /* champ du moteur | EN: engine field */
#define AI_C_ucNodeTypeDsgVarRef 11           /* référence à une variable de conception (10 : même fonction)
                                               * EN: reference to a design variable (10: same function) */
#define AI_C_ucNodeTypeSubRoutine 41          /* appel de sous-programme (supposé : dernier type de la table)
                                               * EN: subroutine call (assumed: last type in the table) */

/* Valeur rendue par l'évaluation d'un nœud | EN: Value returned by the evaluation of a node */
typedef struct tdstGetSetParam {
    union {
        ubiS32 lValue;
        MTH_tdxReal xValue;
        HIE_tdstSuperObject *hSuperObject;
        void *pValue;
        R3_intptr_t lAddress;             /* pointeur lu comme entier de la taille d'un pointeur : à la place de
                                             (T *)lValue quand l'accès par pValue changerait l'assembleur PowerPC
                                             EN: pointer read as a pointer-sized integer: to be used instead of
                                             (T *)lValue when access through pValue would change the PowerPC assembly */
        MTH3D_tdstVector stVector;
    } uParam;                             /* +0x00 */
    ubiS32 eType;                         /* +0x0c type de la valeur (AI_C_eGetSetType…)
                                           * EN: +0x0c type of the value (AI_C_eGetSetType…) */
} tdstGetSetParam;
R3_CHECK_OFFSET(tdstGetSetParam, eType, 0xc);
/* Valeur nulle d'un paramètre de type référence (perso, super-objet, action…) : en natif, le pointeur entier
 * (8 octets ; écrire lValue laisserait les 4 octets hauts d'une valeur précédente) ; sur la cible d'origine, le mot
 * (assembleur inchangé)
 * EN: Null value of a reference-type parameter (character, superobject, action…): on native, the pointer-sized
 * integer (8 bytes; writing lValue would leave the 4 high bytes of a previous value); on the original target,
 * the word (assembly unchanged) */
#ifdef R3_NATIVE
#define AI_M_vSetNullRefParam(p_stParam) ((p_stParam)->uParam.pValue = NULL)
#else
#define AI_M_vSetNullRefParam(p_stParam) ((p_stParam)->uParam.lValue = 0)
#endif

/* Types des valeurs (tdstGetSetParam.eType ; noms supposés d'après l'usage)
 * EN: Value types (tdstGetSetParam.eType; names assumed from usage) */
#define AI_C_eGetSetTypeFrequency 3           /* (supposé) */
#define AI_C_eGetSetTypeInteger 6             /* entier | EN: integer */
#define AI_C_eGetSetTypeBoolean AI_C_eGetSetTypeInteger /* résultat d'une condition : même type
                                                         * EN: result of a condition: same type */
#define AI_C_eGetSetTypeTime 7
#define AI_C_eGetSetTypeReal 8
#define AI_C_eGetSetTypeString 9              /* chaîne (ou marqueur de musique : même type, supposé)
                                               * EN: string (or music marker: same type, assumed) */
#define AI_C_eGetSetTypePerso 11              /* objet moteur d'un perso | EN: engine object of a character */
#define AI_C_eGetSetTypeProcedure 20          /* « résultat » d'une procédure (supposé)
                                               * EN: "result" of a procedure (assumed) */
#define AI_C_eGetSetTypeVector 21
#define AI_C_eGetSetTypeCollideMask 26
#define AI_C_eGetSetTypeSuperObject 30        /* (supposé) */
#define AI_C_eGetSetTypeComport 34
#define AI_C_eGetSetTypeText 36
#define AI_C_eGetSetTypeGameMaterial 38
#define AI_C_eGetSetTypeColor 40
#define AI_C_eGetSetTypeCapability 44         /* (supposé) */
#define AI_C_eGetSetTypeGraph 45              /* (supposé) */
/* Types rendus par les nœuds de référence (fn_p_stEval…Ref, mots-clés « nul »)
 * EN: Types returned by the reference nodes (fn_p_stEval…Ref, "null" keywords) */
#define AI_C_eGetSetTypeWayPointRef 10        /* point de passage (fn_p_stEvalWayPointRef)
                                               * EN: waypoint (fn_p_stEvalWayPointRef) */
#define AI_C_eGetSetTypeModule 22
#define AI_C_eGetSetTypeDsgVarId 23
#define AI_C_eGetSetTypeAction 24
#define AI_C_eGetSetTypeButton 25             /* entrée (touche) | EN: input (key) */
#define AI_C_eGetSetTypeLipsSynchro 28
#define AI_C_eGetSetTypeObjectTable 29
#define AI_C_eGetSetTypeFamily 32
#define AI_C_eGetSetTypeSoundEvent 33
#define AI_C_eGetSetTypeParticleGenerator 37
#define AI_C_eGetSetTypeVisualMaterial 39
#define AI_C_eGetSetTypeModel 41
#define AI_C_eGetSetTypeLight 43
#define AI_C_eGetSetTypeSOLinks 46

/* Couleur des scripts : 4 composantes d'un octet (0 à 100), dans l'ordre de la mémoire
 * EN: Script color: 4 one-byte components (0 to 100), in memory order */
typedef struct AI_tdstColor {
    ubiU8 a4_ucComponent[4];
} AI_tdstColor;

/* ---- Arbres, macros, comportements, table d'actions ------------------------------------------------------
 * EN: ---- Trees, macros, behaviors, action table -------------------------------------------------------------- */

/* Arbre : pointeur vers son premier nœud | EN: Tree: pointer to its first node */
typedef struct tdstTreeInterpret {
    tdstNodeInterpret *p_stNodeInterpret; /* +0x00 */
} tdstTreeInterpret;

/* Macro (sous-programme, template tdstMacro) | EN: Macro (subroutine, template tdstMacro) */
typedef struct tdstMacro {
    tdstTreeInterpret *p_stInitTree;      /* +0x00 */
    tdstTreeInterpret *p_stCurrentTree;   /* +0x04 */
} tdstMacro;

/* Macros d'un modèle (template tdstListOfMacro) | EN: Macros of a model (template tdstListOfMacro) */
typedef struct tdstListOfMacro {
    tdstMacro *p_stMacro;                 /* +0x00 tableau de ucNbMacro macros | EN: +0x00 array of ucNbMacro macros */
    ubiU8 ucNbMacro;                      /* +0x04 */
} tdstListOfMacro;

/* Comportement | EN: Behavior */
typedef struct tdstComport {
    tdstTreeInterpret *d_stRules;         /* +0x00 arbres des règles | EN: +0x00 rule trees */
    tdstTreeInterpret *p_stSchedule;      /* +0x04 arbre de l'emploi du temps (le premier nœud sert à repartir)
                                           * EN: +0x04 schedule tree (the first node is used to start over) */
    ubiU8 ucNbRules;                      /* +0x08 */
} tdstComport;
R3_CHECK_OFFSET(tdstComport, ucNbRules, 8);

#define AI_C_ucNbActionParams 8

/* Paramètre d'une action : entier, réel ou vecteur (12 octets)
 * EN: Parameter of an action: integer, float or vector (12 bytes) */
typedef union AI_tduActionParam {
    ubiS32 lValue;
    MTH_tdxReal xValue;
    MTH3D_tdstVector stVertex;
} AI_tduActionParam;

/* Entrée de la table d'actions (104 octets) | EN: Action table entry (104 bytes) */
typedef struct tdstActionTableEntry {
    AI_tduActionParam a_uParam[AI_C_ucNbActionParams]; /* +0x00 */
    tdstNodeInterpret *p_stNode;          /* +0x60 nœud de l'action | EN: +0x60 node of the action */
    ubiU8 bUsed;                          /* +0x64 */
    ubiU8 ucRule;                         /* +0x65 numéro de la règle qui l'a lancée
                                           * EN: +0x65 number of the rule that launched it */
    ubiU8 bNewAction;                     /* +0x66 (supposé) | EN: +0x66 (assumed) */
    ubiU8 ucResultFlags;                  /* +0x67 (supposé) | EN: +0x67 (assumed) */
} tdstActionTableEntry;
R3_CHECK_OFFSET(tdstActionTableEntry, ucResultFlags, 0x67);

/* Table d'actions | EN: Action table */
typedef struct tdstActionTable {
    tdstActionTableEntry *d_stActionTableEntry; /* +0x00 */
    ubiU8 ucNbEntries;                    /* +0x04 */
    ubiU8 ucNbEntriesUsed;                /* +0x05 */
    ubiU8 ucCurrentEntry;                 /* +0x06 */
} tdstActionTable;

/* ---- Intelligence, variables de conception, esprit, cerveau ----------------------------------------------
 * EN: ---- Intelligence, design variables, mind, brain --------------------------------------------------------- */

/* Intelligence ou réflexe (template tdstIntelligence) | EN: Intelligence or reflex (template tdstIntelligence) */
typedef struct tdstIntelligence {
    void *p_stScriptAI;                   /* +0x00 (template p_p_stScriptAI) */
    tdstNodeInterpret *p_stCurrentSchedule; /* +0x04 */
    tdstComport *p_stCurrentComport;      /* +0x08 comportement en cours | EN: +0x08 current behavior */
    tdstComport *p_stPrevComport;         /* +0x0c */
    tdstActionTable *p_stActionTable;     /* +0x10 */
    tdstComport *p_stInitComport;         /* +0x14 (template ulNoComportInit) */
} tdstIntelligence;
R3_CHECK_OFFSET(tdstIntelligence, p_stInitComport, 0x14);

/* Description d'une variable de conception (template tdstDsgVarInfo)
 * EN: Description of a design variable (template tdstDsgVarInfo) */
typedef struct tdstDsgVarInfo {
    ubiU32 ulOffsetInDsgMem;              /* +0x00 */
    ubiU32 eDsgVarTypeId;                 /* +0x04 */
    ubiU16 eSaveType;                     /* +0x08 */
    ubiU32 eInitType;                     /* +0x0c */
} tdstDsgVarInfo;
R3_CHECK_OFFSET(tdstDsgVarInfo, eInitType, 0xc);

/* Variables de conception d'un modèle (template tdstDsgVar) | EN: Design variables of a model (template tdstDsgVar) */
typedef struct tdstDsgVar {
    void *p_cDsgMemDefaultInit;           /* +0x00 */
    tdstDsgVarInfo *p_stDsgVarInfo;       /* +0x04 tableau de ucNbDsgVar descriptions
                                           * EN: +0x04 array of ucNbDsgVar descriptions */
    ubiU32 ulSize;                        /* +0x08 */
    ubiU8 ucNbDsgVar;                     /* +0x0c */
} tdstDsgVar;
R3_CHECK_OFFSET(tdstDsgVar, ucNbDsgVar, 0xc);

/* Mémoire des variables de conception d'un perso (template tdstDsgMem)
 * EN: Design variable memory of a character (template tdstDsgMem) */
typedef struct tdstDsgMem {
    tdstDsgVar **p_p_stDsgVar;            /* +0x00 */
    char *p_cDsgMemBufferInit;            /* +0x04 valeurs initiales | EN: +0x04 initial values */
    char *p_cDsgMemBuffer;                /* +0x08 valeurs courantes | EN: +0x08 current values */
} tdstDsgMem;

/* Mot d'un élément de tableau en variable de conception : 4 octets dans les données (PowerPC), taille d'un
 * pointeur en natif, car un élément peut être un pointeur (perso, super-objet… lus par *(void **)). Un scalaire
 * de 4 octets occupe le début du mot (accès *(ubiS32 *) à l'adresse de l'élément).
 * EN: Word of an array element in a design variable: 4 bytes in the data (PowerPC), size of a pointer on
 * native, since an element can be a pointer (character, superobject… read through *(void **)). A 4-byte
 * scalar occupies the start of the word (access *(ubiS32 *) at the element's address). */
typedef R3_uintptr_t AI_tdxDsgVarWord;

/* Variable de conception de type tableau (dans la mémoire des variables) : type des éléments, nombre (octet),
 * puis les éléments (un mot AI_tdxDsgVarWord, 3 mots pour un vecteur)
 * EN: Array-type design variable (in the variable memory): element type, count (byte),
 * then the elements (one AI_tdxDsgVarWord word, 3 words for a vector) */
typedef struct AI_tdstDsgVarArray {
    ubiU32 eElementType;                  /* +0x00 */
    ubiU8 ucNbElements;                   /* +0x04 (lu en octet : fn_p_stSortArray, fn_ulSizeOfMindDsgVar)
                                           * EN: +0x04 (read as a byte: fn_p_stSortArray, fn_ulSizeOfMindDsgVar) */
    ubiU8 aPad05[3];
    AI_tdxDsgVarWord a_ulData[];          /* +0x08 */
} AI_tdstDsgVarArray;
R3_CHECK_OFFSET(AI_tdstDsgVarArray, a_ulData, 8);

/* Script d'intelligence ou de réflexe d'un modèle (template tdstScriptAI)
 * EN: Intelligence or reflex script of a model (template tdstScriptAI) */
typedef struct tdstScriptAI {
    tdstComport *d_stComport;             /* +0x00 */
    ubiU32 ulNbComport;                   /* +0x04 */
    tdstComport *p_stComportInitDefault;  /* +0x08 comportement initial par défaut
                                           * EN: +0x08 default initial behavior */
    ubiU8 ucActionTableNbEntry;           /* +0x0c */
} tdstScriptAI;
R3_CHECK_OFFSET(tdstScriptAI, ucActionTableNbEntry, 0xc);

/* Modèle d'IA (template AI_tdstAIModel) | EN: AI model (template AI_tdstAIModel) */
typedef struct AI_tdstAIModel {
    void *p_stScriptAIIntell;             /* +0x00 */
    void *p_stScriptAIReflex;             /* +0x04 */
    tdstDsgVar *p_stDsgVar;               /* +0x08 */
    tdstListOfMacro *p_stListOfMacro;     /* +0x0c */
    ubiU8 ucSecondPassDone;               /* +0x10 */
} AI_tdstAIModel;
R3_CHECK_OFFSET(AI_tdstAIModel, ucSecondPassDone, 0x10);

/* Esprit d'un perso (template AI_tdstMind) | EN: Mind of a character (template AI_tdstMind) */
typedef struct AI_tdstMind {
    AI_tdstAIModel *p_stAIModel;          /* +0x00 */
    tdstIntelligence *p_stIntelligence;   /* +0x04 */
    tdstIntelligence *p_stReflex;         /* +0x08 */
    tdstDsgMem *p_stDsgMem;               /* +0x0c */
    ubiU8 bDoingIntel;                    /* +0x10 */
} AI_tdstMind;
R3_CHECK_OFFSET(AI_tdstMind, p_stDsgMem, 0xc);
R3_CHECK_OFFSET(AI_tdstMind, bDoingIntel, 0x10);

/* Cerveau, bloc de l'objet moteur (template struct_tdstBrain_)
 * EN: Brain, engine object block (template struct_tdstBrain_) */
typedef struct GMT_tdstGameMaterial GMT_tdstGameMaterial;
typedef struct tdstBrain {
    AI_tdstMind *p_stMind;                /* +0x00 */
    GMT_tdstGameMaterial *hLastCollidedGoThroughMaterial; /* +0x04 */
    ubiU8 bWarnMechanicsFlag;             /* +0x08 */
    ubiU8 bActiveDuringTransition;        /* +0x09 */
} tdstBrain;
R3_CHECK_OFFSET(tdstBrain, bActiveDuringTransition, 9);

/* ---- Listes de persos ------------------------------------------------------------------------------------
 * EN: ---- Character lists ------------------------------------------------------------------------------------- */

/* Liste de persos de l'IA | EN: AI character list */
typedef struct tdstList {
    ubiU8 ucNbElements;                   /* +0x00 */
    ubiU8 ucMaxElements;                  /* +0x01 capacité | EN: +0x01 capacity */
    ubiU8 aPad02[2];
    HIE_tdstSuperObject **d_hElements;    /* +0x04 */
} tdstList;
R3_CHECK_OFFSET(tdstList, d_hElements, 4);

/* ---- Interprète ------------------------------------------------------------------------------------------
 * EN: ---- Interpreter ----------------------------------------------------------------------------------------- */

/* Évaluation d'un nœud, d'un opérateur, d'une fonction : rend le nœud suivant
 * EN: Evaluation of a node, an operator, a function: returns the next node */
typedef tdstNodeInterpret *(*AI_tdfnEvalNode)(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                              tdstGetSetParam *p_stParam);
/* Procédure : pas de valeur rendue | EN: Procedure: no value returned */
typedef tdstNodeInterpret *(*AI_tdfnProcedure)(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode);
/* Condition : vrai si *p_lResult est non nul au retour | EN: Condition: true if *p_lResult is nonzero on return */
typedef tdstNodeInterpret *(*AI_tdfnCondition)(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                               ubiS32 *p_lResult);

/* Entrée des tables de conditions, fonctions et procédures (8 octets ; la table des opérateurs n'a que les
 * pointeurs)
 * EN: Entry of the condition, function and procedure tables (8 bytes; the operator table has only the
 * pointers) */
typedef struct AI_tdstFunctionTableEntry {
    void *p_fnFunction;                   /* +0x00 AI_tdfnEvalNode, AI_tdfnProcedure ou AI_tdfnCondition
                                           * EN: +0x00 AI_tdfnEvalNode, AI_tdfnProcedure or AI_tdfnCondition */
    ubiU8 ucFlags;                        /* +0x04 (rôle inconnu : 0 ou 1) | EN: +0x04 (role unknown: 0 or 1) */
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

/* Commandes de triche (0x255cc8) : vue partielle ; bCheat676 non nul : fnIncDeltaTime appelée à chaque trame
 * EN: Cheat commands (0x255cc8): partial view; bCheat676 nonzero: fnIncDeltaTime called every frame */
typedef struct AI_tdstCheatCodes_ {
    ubiU32 ulUnknown0;
    ubiU32 bCheat676;                         /* +0x04 */
    ubiU32 bCheat677;                         /* +0x08 */
    ubiU32 bCheat678;                         /* +0x0c */
} AI_tdstCheatCodes_;
extern AI_tdstCheatCodes_ AI_g_stCheatCodes;

#endif
