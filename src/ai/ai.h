/*
 * ai.h — module AI : interprète des arbres de comportement (scripts compilés des personnages), et types de l'IA
 * partagés par tous les modules (nœuds, valeurs, esprit, intelligence, comportements, variables de conception).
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

/* ---- Nœuds et valeurs ------------------------------------------------------------------------------------ */

/* Nœud de l'arbre de l'IA (8 octets). Une fonction ou procédure reçoit le nœud qui suit le sien : son
 * identifiant est le paramètre du nœud précédent. */
typedef struct tdstNodeInterpret {
    union {                               /* +0x00 identifiant, constante, ou référence selon le type */
        ubiS32 lParam;                    /* identifiant, constante entière (ou bits d'un réel) */
        void *pParam;                     /* référence (vecteur constant, macro, comportement, perso…) : la
                                             disposition 64 bits diffère de celle du fichier (traduite au chargement) */
    };
    ubiU16 uwNodeToSkip;                  /* +0x04 nombre de nœuds jusqu'à la fin de l'argument ou de la boucle,
                                             mémorisé au premier saut (0 : pas encore calculé) */
    ubiU8 ucDepth;                        /* +0x06 profondeur du nœud dans l'arbre */
    ubiU8 ucType;                         /* +0x07 type du nœud : indice dans AI_g_a_fnEvalNode */
} tdstNodeInterpret;
R3_CHECK_OFFSET(tdstNodeInterpret, uwNodeToSkip, 4);
R3_CHECK_OFFSET(tdstNodeInterpret, ucDepth, 6);
R3_CHECK_OFFSET(tdstNodeInterpret, ucType, 7);

/* Types de nœud (ucType), d'après la table AI_g_a_fnEvalNode (fn_p_stEvalKeyWord, …Condition, …Operator,
 * …Function, …Procedure, …MetaAction, …Field, …DsgVarRef aux indices 0 à 5, 9, 10 et 11) */
#define AI_C_ucNodeTypeKeyWord 0
#define AI_C_ucNodeTypeCondition 1
#define AI_C_ucNodeTypeOperator 2             /* « perso.champ », « perso.variable »… */
#define AI_C_ucNodeTypeFunction 3
#define AI_C_ucNodeTypeProcedure 4
#define AI_C_ucNodeTypeMetaAction 5
#define AI_C_ucNodeTypeEndTree 8              /* fin de l'arbre */
#define AI_C_ucNodeTypeField 9                /* champ du moteur */
#define AI_C_ucNodeTypeDsgVarRef 11           /* référence à une variable de conception (10 : même fonction) */
#define AI_C_ucNodeTypeSubRoutine 41          /* appel de sous-programme (supposé : dernier type de la table) */

/* Valeur rendue par l'évaluation d'un nœud */
typedef struct tdstGetSetParam {
    union {
        ubiS32 lValue;
        MTH_tdxReal xValue;
        HIE_tdstSuperObject *hSuperObject;
        void *pValue;
        R3_intptr_t lAddress;             /* pointeur lu comme entier de la taille d'un pointeur : à la place de
                                             (T *)lValue quand l'accès par pValue changerait l'assembleur PowerPC */
        MTH3D_tdstVector stVector;
    } uParam;                             /* +0x00 */
    ubiS32 eType;                         /* +0x0c type de la valeur (AI_C_eGetSetType…) */
} tdstGetSetParam;
R3_CHECK_OFFSET(tdstGetSetParam, eType, 0xc);
/* Valeur nulle d'un paramètre de type référence (perso, super-objet, action…) : en natif, le pointeur entier
 * (8 octets ; écrire lValue laisserait les 4 octets hauts d'une valeur précédente) ; sur la cible d'origine, le mot
 * (assembleur inchangé) */
#ifdef R3_NATIVE
#define AI_M_vSetNullRefParam(p_stParam) ((p_stParam)->uParam.pValue = NULL)
#else
#define AI_M_vSetNullRefParam(p_stParam) ((p_stParam)->uParam.lValue = 0)
#endif

/* Types des valeurs (tdstGetSetParam.eType ; noms supposés d'après l'usage) */
#define AI_C_eGetSetTypeFrequency 3           /* (supposé) */
#define AI_C_eGetSetTypeInteger 6             /* entier */
#define AI_C_eGetSetTypeBoolean AI_C_eGetSetTypeInteger /* résultat d'une condition : même type */
#define AI_C_eGetSetTypeTime 7
#define AI_C_eGetSetTypeReal 8
#define AI_C_eGetSetTypeString 9              /* chaîne (ou marqueur de musique : même type, supposé) */
#define AI_C_eGetSetTypePerso 11              /* objet moteur d'un perso */
#define AI_C_eGetSetTypeProcedure 20          /* « résultat » d'une procédure (supposé) */
#define AI_C_eGetSetTypeVector 21
#define AI_C_eGetSetTypeCollideMask 26
#define AI_C_eGetSetTypeSuperObject 30        /* (supposé) */
#define AI_C_eGetSetTypeComport 34
#define AI_C_eGetSetTypeText 36
#define AI_C_eGetSetTypeGameMaterial 38
#define AI_C_eGetSetTypeColor 40
#define AI_C_eGetSetTypeCapability 44         /* (supposé) */
#define AI_C_eGetSetTypeGraph 45              /* (supposé) */
/* Types rendus par les nœuds de référence (fn_p_stEval…Ref, mots-clés « nul ») */
#define AI_C_eGetSetTypeWayPointRef 10        /* point de passage (fn_p_stEvalWayPointRef) */
#define AI_C_eGetSetTypeModule 22
#define AI_C_eGetSetTypeDsgVarId 23
#define AI_C_eGetSetTypeAction 24
#define AI_C_eGetSetTypeButton 25             /* entrée (touche) */
#define AI_C_eGetSetTypeLipsSynchro 28
#define AI_C_eGetSetTypeObjectTable 29
#define AI_C_eGetSetTypeFamily 32
#define AI_C_eGetSetTypeSoundEvent 33
#define AI_C_eGetSetTypeParticleGenerator 37
#define AI_C_eGetSetTypeVisualMaterial 39
#define AI_C_eGetSetTypeModel 41
#define AI_C_eGetSetTypeLight 43
#define AI_C_eGetSetTypeSOLinks 46

/* Couleur des scripts : 4 composantes d'un octet (0 à 100), dans l'ordre de la mémoire */
typedef struct AI_tdstColor {
    ubiU8 a4_ucComponent[4];
} AI_tdstColor;

/* ---- Arbres, macros, comportements, table d'actions ------------------------------------------------------ */

/* Arbre : pointeur vers son premier nœud */
typedef struct tdstTreeInterpret {
    tdstNodeInterpret *p_stNodeInterpret; /* +0x00 */
} tdstTreeInterpret;

/* Macro (sous-programme, template tdstMacro) */
typedef struct tdstMacro {
    tdstTreeInterpret *p_stInitTree;      /* +0x00 */
    tdstTreeInterpret *p_stCurrentTree;   /* +0x04 */
} tdstMacro;

/* Macros d'un modèle (template tdstListOfMacro) */
typedef struct tdstListOfMacro {
    tdstMacro *p_stMacro;                 /* +0x00 tableau de ucNbMacro macros */
    ubiU8 ucNbMacro;                      /* +0x04 */
} tdstListOfMacro;

/* Comportement */
typedef struct tdstComport {
    tdstTreeInterpret *d_stRules;         /* +0x00 arbres des règles */
    tdstTreeInterpret *p_stSchedule;      /* +0x04 arbre de l'emploi du temps (le premier nœud sert à repartir) */
    ubiU8 ucNbRules;                      /* +0x08 */
} tdstComport;
R3_CHECK_OFFSET(tdstComport, ucNbRules, 8);

#define AI_C_ucNbActionParams 8

/* Paramètre d'une action : entier, réel ou vecteur (12 octets) */
typedef union AI_tduActionParam {
    ubiS32 lValue;
    MTH_tdxReal xValue;
    MTH3D_tdstVector stVertex;
} AI_tduActionParam;

/* Entrée de la table d'actions (104 octets) */
typedef struct tdstActionTableEntry {
    AI_tduActionParam a_uParam[AI_C_ucNbActionParams]; /* +0x00 */
    tdstNodeInterpret *p_stNode;          /* +0x60 nœud de l'action */
    ubiU8 bUsed;                          /* +0x64 */
    ubiU8 ucRule;                         /* +0x65 numéro de la règle qui l'a lancée */
    ubiU8 bNewAction;                     /* +0x66 (supposé) */
    ubiU8 ucResultFlags;                  /* +0x67 (supposé) */
} tdstActionTableEntry;
R3_CHECK_OFFSET(tdstActionTableEntry, ucResultFlags, 0x67);

/* Table d'actions */
typedef struct tdstActionTable {
    tdstActionTableEntry *d_stActionTableEntry; /* +0x00 */
    ubiU8 ucNbEntries;                    /* +0x04 */
    ubiU8 ucNbEntriesUsed;                /* +0x05 */
    ubiU8 ucCurrentEntry;                 /* +0x06 */
} tdstActionTable;

/* ---- Intelligence, variables de conception, esprit, cerveau ---------------------------------------------- */

/* Intelligence ou réflexe (template tdstIntelligence) */
typedef struct tdstIntelligence {
    void *p_stScriptAI;                   /* +0x00 (template p_p_stScriptAI) */
    tdstNodeInterpret *p_stCurrentSchedule; /* +0x04 */
    tdstComport *p_stCurrentComport;      /* +0x08 comportement en cours */
    tdstComport *p_stPrevComport;         /* +0x0c */
    tdstActionTable *p_stActionTable;     /* +0x10 */
    tdstComport *p_stInitComport;         /* +0x14 (template ulNoComportInit) */
} tdstIntelligence;
R3_CHECK_OFFSET(tdstIntelligence, p_stInitComport, 0x14);

/* Description d'une variable de conception (template tdstDsgVarInfo) */
typedef struct tdstDsgVarInfo {
    ubiU32 ulOffsetInDsgMem;              /* +0x00 */
    ubiU32 eDsgVarTypeId;                 /* +0x04 */
    ubiU16 eSaveType;                     /* +0x08 */
    ubiU32 eInitType;                     /* +0x0c */
} tdstDsgVarInfo;
R3_CHECK_OFFSET(tdstDsgVarInfo, eInitType, 0xc);

/* Variables de conception d'un modèle (template tdstDsgVar) */
typedef struct tdstDsgVar {
    void *p_cDsgMemDefaultInit;           /* +0x00 */
    tdstDsgVarInfo *p_stDsgVarInfo;       /* +0x04 tableau de ucNbDsgVar descriptions */
    ubiU32 ulSize;                        /* +0x08 */
    ubiU8 ucNbDsgVar;                     /* +0x0c */
} tdstDsgVar;
R3_CHECK_OFFSET(tdstDsgVar, ucNbDsgVar, 0xc);

/* Mémoire des variables de conception d'un perso (template tdstDsgMem) */
typedef struct tdstDsgMem {
    tdstDsgVar **p_p_stDsgVar;            /* +0x00 */
    char *p_cDsgMemBufferInit;            /* +0x04 valeurs initiales */
    char *p_cDsgMemBuffer;                /* +0x08 valeurs courantes */
} tdstDsgMem;

/* Mot d'un élément de tableau en variable de conception : 4 octets dans les données (PowerPC), taille d'un
 * pointeur en natif, car un élément peut être un pointeur (perso, super-objet… lus par *(void **)). Un scalaire
 * de 4 octets occupe le début du mot (accès *(ubiS32 *) à l'adresse de l'élément). */
typedef R3_uintptr_t AI_tdxDsgVarWord;

/* Variable de conception de type tableau (dans la mémoire des variables) : type des éléments, nombre (octet),
 * puis les éléments (un mot AI_tdxDsgVarWord, 3 mots pour un vecteur) */
typedef struct AI_tdstDsgVarArray {
    ubiU32 eElementType;                  /* +0x00 */
    ubiU8 ucNbElements;                   /* +0x04 (lu en octet : fn_p_stSortArray, fn_ulSizeOfMindDsgVar) */
    ubiU8 aPad05[3];
    AI_tdxDsgVarWord a_ulData[];          /* +0x08 */
} AI_tdstDsgVarArray;
R3_CHECK_OFFSET(AI_tdstDsgVarArray, a_ulData, 8);

/* Script d'intelligence ou de réflexe d'un modèle (template tdstScriptAI) */
typedef struct tdstScriptAI {
    tdstComport *d_stComport;             /* +0x00 */
    ubiU32 ulNbComport;                   /* +0x04 */
    tdstComport *p_stComportInitDefault;  /* +0x08 comportement initial par défaut */
    ubiU8 ucActionTableNbEntry;           /* +0x0c */
} tdstScriptAI;
R3_CHECK_OFFSET(tdstScriptAI, ucActionTableNbEntry, 0xc);

/* Modèle d'IA (template AI_tdstAIModel) */
typedef struct AI_tdstAIModel {
    void *p_stScriptAIIntell;             /* +0x00 */
    void *p_stScriptAIReflex;             /* +0x04 */
    tdstDsgVar *p_stDsgVar;               /* +0x08 */
    tdstListOfMacro *p_stListOfMacro;     /* +0x0c */
    ubiU8 ucSecondPassDone;               /* +0x10 */
} AI_tdstAIModel;
R3_CHECK_OFFSET(AI_tdstAIModel, ucSecondPassDone, 0x10);

/* Esprit d'un perso (template AI_tdstMind) */
typedef struct AI_tdstMind {
    AI_tdstAIModel *p_stAIModel;          /* +0x00 */
    tdstIntelligence *p_stIntelligence;   /* +0x04 */
    tdstIntelligence *p_stReflex;         /* +0x08 */
    tdstDsgMem *p_stDsgMem;               /* +0x0c */
    ubiU8 bDoingIntel;                    /* +0x10 */
} AI_tdstMind;
R3_CHECK_OFFSET(AI_tdstMind, p_stDsgMem, 0xc);
R3_CHECK_OFFSET(AI_tdstMind, bDoingIntel, 0x10);

/* Cerveau, bloc de l'objet moteur (template struct_tdstBrain_) */
typedef struct GMT_tdstGameMaterial GMT_tdstGameMaterial;
typedef struct tdstBrain {
    AI_tdstMind *p_stMind;                /* +0x00 */
    GMT_tdstGameMaterial *hLastCollidedGoThroughMaterial; /* +0x04 */
    ubiU8 bWarnMechanicsFlag;             /* +0x08 */
    ubiU8 bActiveDuringTransition;        /* +0x09 */
} tdstBrain;
R3_CHECK_OFFSET(tdstBrain, bActiveDuringTransition, 9);

/* ---- Listes de persos ------------------------------------------------------------------------------------ */

/* Liste de persos de l'IA */
typedef struct tdstList {
    ubiU8 ucNbElements;                   /* +0x00 */
    ubiU8 ucMaxElements;                  /* +0x01 capacité */
    ubiU8 aPad02[2];
    HIE_tdstSuperObject **d_hElements;    /* +0x04 */
} tdstList;
R3_CHECK_OFFSET(tdstList, d_hElements, 4);

/* ---- Interprète ------------------------------------------------------------------------------------------ */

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

/* Commandes de triche (0x255cc8) : vue partielle ; bCheat676 non nul : fnIncDeltaTime appelée à chaque trame */
typedef struct AI_tdstCheatCodes_ {
    ubiU32 ulUnknown0;
    ubiU32 bCheat676;                         /* +0x04 */
    ubiU32 bCheat677;                         /* +0x08 */
    ubiU32 bCheat678;                         /* +0x0c */
} AI_tdstCheatCodes_;
extern AI_tdstCheatCodes_ AI_g_stCheatCodes;

#endif
