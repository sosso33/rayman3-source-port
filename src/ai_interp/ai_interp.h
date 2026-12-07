/*
 * ai_interp.h — moteur de l'interprète de l'IA (arbres, mots-clés, listes de persos, table d'actions, erreurs
 * Erm, caméras de l'IA) et aides du moteur (animations secondaires, variables de conception, données 3D).
 * Globales : src/ai_interp/globals.tsv.
 *
 * Les structures ci-dessous sont des vues partielles d'après les accès du code ; celles marquées « à déplacer »
 * ont vocation à être partagées avec les autres modules de l'IA.
 */
#ifndef R3_AI_INTERP_H
#define R3_AI_INTERP_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../hie/hie.h"
#include "../mat/mat.h"
#include "../ai/ai.h"

/* Force le calcul (la lecture) d'une valeur à cet endroit même si elle ne sert que plus tard ou pas du tout :
 * l'original fait la lecture, et une faute de lecture doit se produire au même moment. */
#define AI_M_Materialize(x) __asm__ volatile("" : "+r"(x))

/* 1 << n comme l'instruction slw : décalage pris sur 6 bits, résultat nul de 32 à 63 */
static inline ubiU32 AI_M_ulBit(ubiU32 ulShift)
{
    return (ulShift & 0x20) ? 0 : 1u << (ulShift & 0x1f);
}

/* ---- Nœuds de l'arbre ---------------------------------------------------------------------------------- */

/* Profondeur d'un nœud dans l'arbre (octet +6 de tdstNodeInterpret, dans aUnknown04 de ai.h) */
#define AI_M_ucNodeDepth(p_stNode) ((p_stNode)->aUnknown04[2])
/* Nombre de nœuds de l'argument d'une méta-action, mémorisé au premier passage (mot de +4, 0 : pas encore
 * calculé) */
#define AI_M_uwNodeLength(p_stNode) (*(ubiU16 *)&(p_stNode)->aUnknown04[0])

/* Types de nœud (ucType) utilisés ici */
#define AI_C_ucNodeTypeKeyWord 0             /* mot-clé (supposé) */
#define AI_C_ucNodeTypeEndTree 8             /* fin de l'arbre */
#define AI_C_ucNodeTypeSubRoutine 41         /* appel de sous-programme (supposé : dernier type de la table) */

/* Arbre : pointeur vers son premier nœud — à déplacer */
typedef struct tdstTreeInterpret {
    tdstNodeInterpret *p_stNodeInterpret;  /* +0x00 */
} tdstTreeInterpret;

/* Macro (sous-programme) — à déplacer */
typedef struct tdstMacro {
    tdstTreeInterpret *p_stInitTree;       /* +0x00 */
    tdstTreeInterpret *p_stCurrentTree;    /* +0x04 */
} tdstMacro;

/* Bits du résultat d'une procédure ou d'une méta-action (AI_g_ucProcedureResult, uParam.lValue du résultat de
 * l'évaluation d'une règle ; noms supposés) */
#define AI_C_ucResultBreakRule 0x01          /* arrête les règles de numéro supérieur */
#define AI_C_ucResultStop 0x02               /* arrête l'évaluation de l'arbre */
#define AI_C_ucResultUnuseAction 0x04        /* libère l'entrée courante de la table d'actions */
#define AI_C_ucResultEndAction 0x08          /* fin de l'action en cours */
#define AI_C_ucResultChangeComport 0x10      /* changement de comportement (fin de l'arbre) */
#define AI_C_ucResultFromTable 0x20          /* drapeaux repris de l'entrée de la table d'actions */
#define AI_C_ucResultTableMask 0x1c          /* bits gardés quand on y ajoute ceux de la table */

/* ---- Table d'actions ------------------------------------------------------------------------------------ */

#define AI_C_ucNbActionParams 8

/* Paramètre d'une action : entier, réel ou vecteur (12 octets) */
typedef union AI_tduActionParam {
    ubiS32 lValue;
    MTH_tdxReal xValue;
    MTH3D_tdstVector stVertex;
} AI_tduActionParam;

/* Entrée de la table d'actions (104 octets) — à déplacer */
typedef struct tdstActionTableEntry {
    AI_tduActionParam a_uParam[AI_C_ucNbActionParams]; /* +0x00 */
    tdstNodeInterpret *p_stNode;           /* +0x60 nœud de l'action */
    ubiU8 bUsed;                           /* +0x64 */
    ubiU8 ucRule;                          /* +0x65 numéro de la règle qui l'a lancée */
    ubiU8 bNewAction;                      /* +0x66 (supposé) */
    ubiU8 ucResultFlags;                   /* +0x67 (supposé) */
} tdstActionTableEntry;
R3_CHECK_OFFSET(tdstActionTableEntry, ucResultFlags, 0x67);

/* Table d'actions — à déplacer */
typedef struct tdstActionTable {
    tdstActionTableEntry *d_stActionTableEntry; /* +0x00 */
    ubiU8 ucNbEntries;                     /* +0x04 */
    ubiU8 ucNbEntriesUsed;                 /* +0x05 */
    ubiU8 ucCurrentEntry;                  /* +0x06 */
} tdstActionTable;

/* ---- Intelligence, comportements, esprit ---------------------------------------------------------------- */

/* Comportement — à déplacer */
typedef struct tdstComport {
    tdstTreeInterpret *d_stRules;          /* +0x00 arbres des règles */
    tdstTreeInterpret *p_stSchedule;       /* +0x04 arbre de l'emploi du temps */
    ubiU8 ucNbRules;                       /* +0x08 */
} tdstComport;
R3_CHECK_OFFSET(tdstComport, ucNbRules, 8);

/* Intelligence (template tdstIntelligence) — à déplacer */
typedef struct tdstIntelligence {
    void *p_stScriptAI;                    /* +0x00 */
    tdstNodeInterpret *p_stCurrentSchedule; /* +0x04 */
    tdstComport *p_stCurrentComport;       /* +0x08 */
    tdstComport *p_stPrevComport;          /* +0x0c */
    tdstActionTable *p_stActionTable;      /* +0x10 */
    tdstComport *p_stInitComport;          /* +0x14 */
} tdstIntelligence;
R3_CHECK_OFFSET(tdstIntelligence, p_stInitComport, 0x14);

/* Variables de conception */
typedef struct tdstDsgVarInfo {
    ubiU32 ulOffsetInDsgMem;               /* +0x00 */
    ubiU32 eDsgVarTypeId;                  /* +0x04 */
    ubiU16 eSaveType;                      /* +0x08 */
    ubiU32 eInitType;                      /* +0x0c */
} tdstDsgVarInfo;
R3_CHECK_OFFSET(tdstDsgVarInfo, eInitType, 0xc);

typedef struct tdstDsgVar {
    void *p_cDsgMemDefaultInit;            /* +0x00 */
    tdstDsgVarInfo *p_stDsgVarInfo;        /* +0x04 */
    ubiU32 ulSize;                         /* +0x08 */
    ubiU8 ucNbDsgVar;                      /* +0x0c */
} tdstDsgVar;

typedef struct tdstDsgMem {
    tdstDsgVar **p_p_stDsgVar;             /* +0x00 */
    char *p_cDsgMemBufferInit;             /* +0x04 */
    char *p_cDsgMemBuffer;                 /* +0x08 */
} tdstDsgMem;

typedef struct AI_tdstAIModel {
    void *p_stScriptAIIntell;              /* +0x00 */
    void *p_stScriptAIReflex;              /* +0x04 */
    tdstDsgVar *p_stDsgVar;                /* +0x08 */
    void *p_stListOfMacro;                 /* +0x0c */
    ubiU8 ucSecondPassDone;                /* +0x10 */
} AI_tdstAIModel;

/* Esprit d'un perso (template AI_tdstMind) — à déplacer */
typedef struct AI_tdstMind {
    AI_tdstAIModel *p_stAIModel;           /* +0x00 */
    tdstIntelligence *p_stIntelligence;    /* +0x04 */
    tdstIntelligence *p_stReflex;          /* +0x08 */
    tdstDsgMem *p_stDsgMem;                /* +0x0c */
    ubiU8 bDoingIntel;                     /* +0x10 */
} AI_tdstMind;
R3_CHECK_OFFSET(AI_tdstMind, bDoingIntel, 0x10);

/* Cerveau (template struct_tdstBrain_) — à déplacer */
typedef struct tdstBrain {
    AI_tdstMind *p_stMind;                 /* +0x00 */
    void *hLastCollidedGoThroughMaterial;  /* +0x04 */
    ubiU8 bWarnMechanicsFlag;              /* +0x08 */
    ubiU8 bActiveDuringTransition;         /* +0x09 */
} tdstBrain;

/* ---- Animations secondaires (« sub-anims ») ---- */

/* Animation (vue partielle) */
typedef struct AI_tdstAnim {
    ubiU16 uwNbFrames;                     /* +0x00 */
    ubiU8 ucFrameRate;                     /* +0x02 images par seconde */
} AI_tdstAnim;

/* Animation secondaire d'une famille (élément de liste) */
typedef struct AI_tdstSubAnim {
    struct AI_tdstSubAnim *hNext;          /* +0x00 */
    AI_tdstAnim *p_stAnim;                 /* +0x04 */
} AI_tdstSubAnim;

/* Famille (template tdstFamily) — vue partielle, à déplacer */
typedef struct tdstFamilyList {
    ubiU8 aUnknown00[0x1c];
    AI_tdstSubAnim *hFirstSubAnim;         /* +0x1c liste des animations secondaires (hForSubAnimArray) */
    AI_tdstSubAnim *hLastSubAnim;          /* +0x20 */
    ubiU32 ulNbSubAnim;                    /* +0x24 */
} tdstFamilyList;
R3_CHECK_OFFSET(tdstFamilyList, ulNbSubAnim, 0x24);

/* Ancre d'une liste doublement chaînée (LST2) */
typedef struct AI_tdstSubAnimAnchor {
    struct tdstSubAnimInUse *hFirst;       /* +0x00 */
    struct tdstSubAnimInUse *hLast;        /* +0x04 */
    ubiS32 lNbElements;                    /* +0x08 */
} AI_tdstSubAnimAnchor;

/* Animation secondaire en cours sur un perso (40 octets) */
typedef struct tdstSubAnimInUse {
    struct tdstSubAnimInUse *hNext;        /* +0x00 */
    struct tdstSubAnimInUse *hPrev;        /* +0x04 */
    AI_tdstSubAnimAnchor *hFather;         /* +0x08 */
    AI_tdstSubAnim *hSubAnim;              /* +0x0c */
    ubiU32 ulUnknown10;                    /* +0x10 */
    ubiU32 ulStartTime;                    /* +0x14 */
    ubiU32 ulCustomBits;                   /* +0x18 */
    ubiU32 ulStopAtEnd;                    /* +0x1c (supposé) */
    MTH_tdxReal xFrame;                    /* +0x20 image de départ (supposé) */
    ubiU8 ucUnknown24;                     /* +0x24 */
    ubiU8 ucMode;                          /* +0x25 (supposé) */
    ubiU8 ucPriority;                      /* +0x26 (supposé) */
} tdstSubAnimInUse;
R3_CHECK_OFFSET(tdstSubAnimInUse, xFrame, 0x20);
R3_CHECK_OFFSET(tdstSubAnimInUse, ucPriority, 0x26);

/* Données 3D d'un perso (template tdst3dData ; d'après le code, les animations secondaires en cours sont une ancre de
 * liste de 12 octets à +0x188 et les champs suivants sont décalés de 8) — à déplacer */
typedef struct tdst3dData {
    void *h_InitialState;                  /* +0x000 */
    void *h_CurrentState;                  /* +0x004 */
    void *h_FirstStateOfAction;            /* +0x008 */
    void *h_InitialObjectsTable;           /* +0x00c */
    void *h_CurrentObjectsTable;           /* +0x010 */
    tdstFamilyList *h_Family;              /* +0x014 */
    MAT_tdstTransformation stGLIObjectMatrix; /* +0x018 */
    MAT_tdstTransformation *p_stGLIObjectAbsoluteMatrix; /* +0x06c */
    MTH_tdxReal xCurrentFrame;             /* +0x070 */
    ubiU8 ucRepeatAnimation;               /* +0x074 */
    ubiU8 ucNextEvent;                     /* +0x075 */
    ubiU8 aPad076[2];
    void *d_ucEventActivation;             /* +0x078 */
    void *p_stCurrentHieCouples;           /* +0x07c */
    ubiU16 wCurrentHieNbCouples;           /* +0x080 */
    ubiU16 wSizeOfArrayOfElts3d;           /* +0x082 */
    void *h_StateInLastFrame;              /* +0x084 */
    void *h_WantedState;                   /* +0x088 */
    MTH_tdxReal xForcedFrame;              /* +0x08c */
    ubiU8 ucFlagEndState;                  /* +0x090 */
    ubiU8 ucFlagEndOfAnim;                 /* +0x091 */
    ubiU8 aPad092[2];
    void *hArrayOfChannels;                /* +0x094 */
    ubiU32 ulNumberOfChannels;             /* +0x098 */
    void *hFirstActiveChannel;             /* +0x09c */
    void *p_stArrayOfElts3d;               /* +0x0a0 (début de stFrame3d) */
    ubiU8 aFrame3d[0xc4 - 0xa4];           /* +0x0a4 suite de stFrame3d */
    void *hMorphChannelList;               /* +0x0c4 */
    ubiU32 ulStartTime;                    /* +0x0c8 */
    ubiU32 ulTimeDelay;                    /* +0x0cc */
    ubiU32 ulTimePreviousFrame;            /* +0x0d0 */
    MTH_tdxReal xLastFrame;                /* +0x0d4 */
    ubiU8 bStateJustModified;              /* +0x0d8 */
    ubiU8 bSkipCurrentFrame;               /* +0x0d9 */
    ubiU8 aPad0da[2];
    void *p_stShadowVisualMaterial;        /* +0x0dc */
    void *p_stShadowTexture;               /* +0x0e0 */
    MTH_tdxReal xShadowScaleX;             /* +0x0e4 */
    MTH_tdxReal xShadowScaleY;             /* +0x0e8 */
    ubiS16 xShadowQuality;                 /* +0x0ec */
    ubiU16 uwNbEngineFrameSinceLastMechEvent; /* +0x0ee */
    ubiU8 ucFrameRate;                     /* +0x0f0 */
    ubiU8 ucFlagModifState;                /* +0x0f1 */
    ubiU8 aPad0f2[2];
    ubiS32 lDrawMaskInit;                  /* +0x0f4 */
    ubiS32 lDrawMask;                      /* +0x0f8 */
    ubiS32 lLastComputeFrame;              /* +0x0fc */
    MAT_tdstTransformation stLastEventGlobalPosition; /* +0x100 */
    ubiU8 bAnimMatrixChanged;              /* +0x154 */
    ubiU8 ucUserEventFlags;                /* +0x155 */
    ubiU8 ucBrainComputationFrequency;     /* +0x156 */
    ubiS8 cBrainCounter;                   /* +0x157 */
    ubiU16 uwBrainMainCounter;             /* +0x158 */
    ubiU8 ucTransparency;                  /* +0x15a */
    ubiU8 bDiscreetSpeed;                  /* +0x15b */
    MTH3D_tdstVector stLightDirForDynamicShadow; /* +0x15c */
    ubiU8 ucIsShadowClosed;                /* +0x168 */
    ubiU8 ucShadowRecLevel;                /* +0x169 */
    ubiU8 ucLightComputationFrequency;     /* +0x16a */
    ubiS8 cLightCounter;                   /* +0x16b */
    MTH3D_tdstVector stSHWDeformationVector; /* +0x16c */
    MTH_tdxReal xSHWHeight;                /* +0x178 */
    MTH_tdxReal xDistNoInterpol;           /* +0x17c */
    MTH_tdxReal xDistNoMorphing;           /* +0x180 */
    MTH_tdxReal xDistNoDEnv;               /* +0x184 */
    AI_tdstSubAnimAnchor stSubAnimInUse;   /* +0x188 animations secondaires en cours (hForSubAnimInUseArray) */
    void *h_CurrentCineActor;              /* +0x194 */
    void *a_hSkinMaterial[4];              /* +0x198 */
    ubiS32 NbSkinMaterials;                /* +0x1a8 */
    ubiU16 xSkinIndex[4];                  /* +0x1ac */
} tdst3dData;
R3_CHECK_OFFSET(tdst3dData, wSizeOfArrayOfElts3d, 0x82);
R3_CHECK_OFFSET(tdst3dData, p_stArrayOfElts3d, 0xa0);
R3_CHECK_OFFSET(tdst3dData, hMorphChannelList, 0xc4);
R3_CHECK_OFFSET(tdst3dData, ulStartTime, 0xc8);
R3_CHECK_OFFSET(tdst3dData, ucFrameRate, 0xf0);
R3_CHECK_OFFSET(tdst3dData, stLastEventGlobalPosition, 0x100);
R3_CHECK_OFFSET(tdst3dData, ucUserEventFlags, 0x155);
R3_CHECK_OFFSET(tdst3dData, cLightCounter, 0x16b);
R3_CHECK_OFFSET(tdst3dData, xDistNoDEnv, 0x184);
R3_CHECK_OFFSET(tdst3dData, stSubAnimInUse, 0x188);
R3_CHECK_OFFSET(tdst3dData, NbSkinMaterials, 0x1a8);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(tdst3dData) == 436, "tdst3dData");
#endif

/* Structure moteur (g_stEngineStructure) : vue des champs lus ici — à déplacer dans src/gam */
typedef struct AI_tdstEngineStructure {
    ubiU8 aUnknown00[0x6c];
    ubiU32 ulCurrentTimerCount;            /* +0x6c temps courant (ms) */
    ubiU32 ulTimerDelta;                   /* +0x70 (ajouté au temps courant ; supposé) */
} AI_tdstEngineStructure;
R3_CHECK_OFFSET(AI_tdstEngineStructure, ulTimerDelta, 0x70);
extern AI_tdstEngineStructure AI_g_stEngineStructure;

/* Objet moteur d'un perso (template tdstEngineObject) — vue partielle, à déplacer (voir src/gam) */
typedef struct AI_tdstEngineObject {
    tdst3dData *h_3dData;                  /* +0x00 */
    void *h_StandardGame;                  /* +0x04 */
    void *h_Dynam;                         /* +0x08 */
    tdstBrain *h_Brain;                    /* +0x0c */
    void *h_Cineinfo;                      /* +0x10 */
    void *h_CollSet;                       /* +0x14 */
    void *h_MSWay;                         /* +0x18 */
    void *h_MSLight;                       /* +0x1c */
    void *h_SectInfo;                      /* +0x20 */
    void *h_Micro;                         /* +0x24 */
    void *h_MSSound;                       /* +0x28 */
} AI_tdstEngineObject;
R3_CHECK_OFFSET(AI_tdstEngineObject, h_MSSound, 0x28);

#define AI_M_p_stEngineObject(hSO) ((AI_tdstEngineObject *)(hSO)->hLinkedObject)
#define AI_M_p_stMind(hSO) (AI_M_p_stEngineObject(hSO)->h_Brain->p_stMind)

/* ---- Listes de persos ----------------------------------------------------------------------------------- */

/* Liste de persos de l'IA — à déplacer */
typedef struct tdstList {
    ubiU8 ucNbElements;                    /* +0x00 */
    ubiU8 ucMaxElements;                   /* +0x01 capacité */
    ubiU8 aPad02[2];
    HIE_tdstSuperObject **d_hElements;     /* +0x04 */
} tdstList;
R3_CHECK_OFFSET(tdstList, d_hElements, 4);

#define AI_C_ucLastPositionInList 255        /* position « dernier élément » */


/* ---- Types des valeurs (tdstGetSetParam.eType ; mêmes noms que src/ai_fn2) ---- */
#define AI_C_eGetSetTypeInteger 6
#define AI_C_eGetSetTypeReal 8
#define AI_C_eGetSetTypePerso 11
#define AI_C_eGetSetTypeVector 21

/* ---- Erreurs (Erm) ---- */
#define AI_C_uwErmModuleAI 67                /* identifiant d'appelant passé à Erm_fn_v_UpdateLastError (supposé) */
#define AI_C_uwErmListFull 14                /* liste de persos pleine */
#define AI_C_uwErmBadListPosition 16         /* position hors de la liste */

void Erm_fn_v_UpdateLastError(ubiU16 uwCaller, ubiU8 ucModuleId, ubiU32 ulErrorFlag, ubiU16 uwErrorNumber,
                              ubiS32 lDebugValue, ubiU8 ucOpenInfoWindow, ubiU8 ucStopForDebug, char *szMessage);
void fn_vOnAIErm_M_UpdateLastError(ubiU16 uwErrorNumber, char *szMessage);

/* ---- Fonctions d'autres modules ---- */
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);
void HMU_fn_vFree(void **p_p_vBlock, ubiU8 ucChannel);

/* ---- Fonctions du module ---- */
HIE_tdstSuperObject *fn_p_stGetPersoInList(tdstList *p_stList, ubiU8 ucPosition);

#endif
