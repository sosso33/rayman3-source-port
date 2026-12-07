/*
 * ai_fn2.h — procédures, opérateurs et accès aux variables de l'IA (lot ai_fn2) et leurs aides.
 *
 * Une procédure de l'IA reçoit le super-objet qui exécute le script et le nœud qui suit le sien ; son
 * identifiant est le paramètre du nœud précédent (p_stNode[-1].lParam). Elle évalue ses arguments par
 * fn_p_stEvalTree et rend le nœud qui suit le dernier.
 * Globales : src/ai_fn2/globals.tsv (et celles des autres modules réutilisées).
 */
#ifndef R3_AI_FN2_H
#define R3_AI_FN2_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../hie/hie.h"
#include "../ai/ai.h"
#include "../mat/mat.h"

/* ======== Types des nœuds et des valeurs (supposés, d'après l'usage) ======== */
#define AI_C_ucNodeTypeOperator 2             /* nœud opérateur : « perso.champ », « perso.variable »… */
#define AI_C_ucNodeTypeKeyWord 4              /* mot-clé (supposé : boucles 89 / 90) */
#define AI_C_ucNodeTypeEndOfTree 8            /* fin de l'arbre (supposé) */

/* Vue d'un nœud avec ses octets +4..+6 (cf. tdstNodeInterpret de src/ai) — à déplacer dans src/ai */
typedef struct AI_tdstNodeView_ {
    ubiS32 lParam;                            /* +0x00 */
    ubiU16 uwSkip;                            /* +0x04 nombre de nœuds jusqu'à la fin de la boucle (mémorisé) */
    ubiU8 ucDepth;                            /* +0x06 profondeur */
    ubiU8 ucType;                             /* +0x07 */
} AI_tdstNodeView_;
R3_CHECK_OFFSET(AI_tdstNodeView_, ucType, 7);
#define AI_M_pstNodeView(p_stNode) ((AI_tdstNodeView_ *)(p_stNode))

#define AI_C_eGetSetTypeInteger 6             /* même valeur que AI_C_eGetSetTypeBoolean (src/ai) */
#define AI_C_eGetSetTypeReal 8                /* flottant */
#define AI_C_eGetSetTypePerso 11              /* objet moteur d'un acteur (cf. CAM_C_lGetSetTypePerso) */
#define AI_C_eGetSetTypeVector 21             /* vecteur (cf. CAM_C_lGetSetTypeVector) */

/* ======== Vues partielles des structures du moteur — à déplacer (communes à toute l'IA) ======== */
typedef struct tdstDsgVarInfo_ {
    ubiU32 ulOffsetInDsgMem;                  /* +0x00 */
    ubiU32 eDsgVarTypeId;                     /* +0x04 */
    ubiU16 eSaveType;                         /* +0x08 */
    ubiU8 aPad0a[2];
    ubiU32 eInitType;                         /* +0x0c */
} tdstDsgVarInfo_;
R3_CHECK_OFFSET(tdstDsgVarInfo_, eInitType, 0xc);

typedef struct tdstDsgVar_ {
    void *p_cDsgMemDefaultInit;               /* +0x00 */
    tdstDsgVarInfo_ *p_stDsgVarInfo;          /* +0x04 */
    ubiU32 ulSize;                            /* +0x08 */
    ubiU8 ucNbDsgVar;                         /* +0x0c */
} tdstDsgVar_;

typedef struct tdstDsgMem_ {
    tdstDsgVar_ **p_p_stDsgVar;               /* +0x00 */
    ubiU8 *p_cDsgMemBufferInit;               /* +0x04 */
    ubiU8 *p_cDsgMemBuffer;                   /* +0x08 */
} tdstDsgMem_;

typedef struct tdstMacro_ {
    tdstNodeInterpret *p_stInitTree;          /* +0x00 */
    tdstNodeInterpret *p_stCurrentTree;       /* +0x04 */
} tdstMacro_;

typedef struct tdstListOfMacro_ {
    tdstMacro_ *p_stMacro;                    /* +0x00 */
    ubiU8 ucNbMacro;                          /* +0x04 */
} tdstListOfMacro_;

typedef struct AI_tdstAIModel_ {
    void *p_stScriptAIIntell;                 /* +0x00 */
    void *p_stScriptAIReflex;                 /* +0x04 */
    tdstDsgVar_ *p_stDsgVar;                  /* +0x08 */
    tdstListOfMacro_ *p_stListOfMacro;        /* +0x0c */
    ubiU8 ucSecondPassDone;                   /* +0x10 */
} AI_tdstAIModel_;

typedef struct tdstIntelligence_ tdstIntelligence_;

/* Comportement (tdstComport) : vue partielle */
typedef struct tdstComport_ {
    ubiU8 aUnknown00[4];
    void **p_p_stScripts;                     /* +0x04 scripts du comportement (le premier sert à repartir) */
} tdstComport_;

typedef struct AI_tdstMind_ {
    void *p_stAIModel;                        /* +0x00 */
    tdstIntelligence_ *p_stIntelligence;      /* +0x04 */
    tdstIntelligence_ *p_stReflex;            /* +0x08 */
    tdstDsgMem_ *p_stDsgMem;                  /* +0x0c */
    ubiU8 bDoingIntel;                        /* +0x10 */
} AI_tdstMind_;
R3_CHECK_OFFSET(AI_tdstMind_, p_stDsgMem, 0xc);

struct tdstIntelligence_ {
    void *p_p_stScriptAI;                     /* +0x00 */
    void *p_stCurrentSchedule;                /* +0x04 */
    tdstComport_ *p_stCurrentComport;         /* +0x08 */
    tdstComport_ *p_stPrevComport;            /* +0x0c */
    void *p_stActionTable;                    /* +0x10 */
    void *ulNoComportInit;                    /* +0x14 */
};

typedef struct tdstBrain_ {
    AI_tdstMind_ *p_stMind;                   /* +0x00 */
    void *hLastCollidedGoThroughMaterial;     /* +0x04 */
    ubiU8 bWarnMechanicsFlag;                 /* +0x08 */
    ubiU8 bActiveDuringTransition;            /* +0x09 */
} tdstBrain_;

typedef struct tdstStandardGame_ {
    ubiS32 otObjectFamilyType;                /* +0x00 */
    ubiS32 otObjectModelType;                 /* +0x04 */
    ubiS32 otObjectPersonalType;              /* +0x08 */
    HIE_tdstSuperObject *h_SuperObject;       /* +0x0c */
    ubiU8 eInitFlagWhenOutOfZone;             /* +0x10 */
    ubiU8 eInitFlagWhenDeadOrTaken;           /* +0x11 */
    ubiU8 aPad12[2];
    ubiU32 ulLastTrame;                       /* +0x14 */
    ubiU32 ulCapabilities;                    /* +0x18 */
    ubiU8 ucTractionFactor;                   /* +0x1c */
    ubiU8 ucHitPoints;                        /* +0x1d */
    ubiU8 ucHitPointsMax;                     /* +0x1e */
    ubiU8 ucHitPointsMaxMax;                  /* +0x1f */
    ubiU32 ulCustomBits;                      /* +0x20 */
    ubiU32 ulAICustomBits;                    /* +0x24 */
    ubiU8 ucPlatFormType;                     /* +0x28 */
    ubiU8 ucMiscFlags;                        /* +0x29 */
    ubiU8 ucTransparencyZoneMin;              /* +0x2a */
    ubiU8 ucTransparencyZoneMax;              /* +0x2b */
    ubiU32 ulSaveCustomBits;                  /* +0x2c */
    ubiU32 ulSaveAICustomBits;                /* +0x30 */
    ubiU8 ucSaveHitPoints;                    /* +0x34 */
    ubiU8 ucSaveHitPointsMax;                 /* +0x35 */
    ubiU8 ucSaveMiscFlags;                    /* +0x36 */
    ubiU8 ucTooFarLimit;                      /* +0x37 */
    ubiU8 ucImportance;                       /* +0x38 */
    ubiU8 ucOptional;                         /* +0x39 */
    ubiU8 aPad3a[2];
    MTH_tdxReal a_xCustomFloats[2];           /* +0x3c */
    ubiU32 a_lCustomLongs[2];                 /* +0x44 */
    MTH3D_tdstVector a_stCustomVectors[2];    /* +0x4c */
} tdstStandardGame_;
R3_CHECK_OFFSET(tdstStandardGame_, a_stCustomVectors, 0x4c);

/* Couleur RVBA en flottants (même définition que src/gli/gli.h) — à déplacer dans src/geo */
typedef struct GEO_tdstColor {
    MTH_tdxReal xR, xG, xB, xA;
} GEO_tdstColor;

typedef struct GLI_tdstMaterial_ GLI_tdstMaterial;
typedef struct tdstState_ tdstState;

/* Canal d'animation (140 octets) : vue partielle */
typedef struct tdstAChannel_ {
    HIE_tdstSuperObject *hSuperObject;        /* +0x00 super-objet du canal */
    ubiU8 aUnknown04[0x88];
} tdstAChannel_;
R3_CHECK_OFFSET(tdstAChannel_, aUnknown04, 4);
_Static_assert(sizeof(tdstAChannel_) == 0x8c, "tdstAChannel_");

#define AI_C_lMaxSkinMaterials 4

/* Données 3D d'un acteur (template tdst3dData, décalé de 8 octets après +0x190 d'après le code) : vue partielle */
typedef struct tdst3dData_ {
    ubiU8 aUnknown000[0x10];
    void *h_CurrentObjectsTable;              /* +0x010 */
    void *h_Family;                           /* +0x014 */
    ubiU8 aUnknown018[0x94 - 0x18];
    tdstAChannel_ *hArrayOfChannels;          /* +0x094 */
    ubiU32 ulNumberOfChannels;                /* +0x098 */
    ubiU8 aUnknown09c[0xc4 - 0x9c];
    void *hMorphChannelList;                  /* +0x0c4 liste des canaux en morphing */
    ubiU8 aUnknown0c8[0xf8 - 0xc8];
    ubiS32 lDrawMask;                         /* +0x0f8 */
    ubiU8 aUnknown0fc[0x154 - 0xfc];
    ubiU8 bAnimMatrixChanged;                 /* +0x154 */
    ubiU8 aUnknown155[0x15b - 0x155];
    ubiU8 bDiscreetSpeed;                     /* +0x15b */
    ubiU8 aUnknown15c[0x168 - 0x15c];
    ubiU8 ucIsShadowClosed;                   /* +0x168 */
    ubiU8 ucShadowRecLevel;                   /* +0x169 */
    ubiU8 aUnknown16a[2];
    MTH3D_tdstVector stSHWDeformationVector;  /* +0x16c */
    MTH_tdxReal xSHWHeight;                   /* +0x178 */
    ubiU8 aUnknown17c[0x198 - 0x17c];
    GLI_tdstMaterial *a_hSkinMaterial[AI_C_lMaxSkinMaterials]; /* +0x198 */
    ubiU32 ulNbSkinMaterials;                 /* +0x1a8 */
    ubiS16 a_wSkinIndex[AI_C_lMaxSkinMaterials]; /* +0x1ac */
} tdst3dData_;
R3_CHECK_OFFSET(tdst3dData_, lDrawMask, 0xf8);
R3_CHECK_OFFSET(tdst3dData_, bDiscreetSpeed, 0x15b);
R3_CHECK_OFFSET(tdst3dData_, ucShadowRecLevel, 0x169);
R3_CHECK_OFFSET(tdst3dData_, ulNbSkinMaterials, 0x1a8);
R3_CHECK_OFFSET(tdst3dData_, a_wSkinIndex, 0x1ac);

/* Objet moteur d'un acteur (template tdstEngineObject) */
typedef struct tdstEngineObject_ {
    tdst3dData_ *h_3dData;                    /* +0x00 */
    tdstStandardGame_ *h_StandardGame;        /* +0x04 */
    void *h_Dynam;                            /* +0x08 */
    tdstBrain_ *h_Brain;                      /* +0x0c */
    void *h_Cineinfo;                         /* +0x10 */
    void *h_CollSet;                          /* +0x14 */
    void *h_MSWay;                            /* +0x18 */
    void *h_MSLight;                          /* +0x1c */
    void *h_SectInfo;                         /* +0x20 */
    void *h_Micro;                            /* +0x24 */
    void *h_MSSound;                          /* +0x28 */
} tdstEngineObject_;

#define AI_M_hEngineObject(hSO) ((tdstEngineObject_ *)(hSO)->hLinkedObject)
#define AI_M_hGlobalMatrix(hSO) ((MAT_tdstTransformation *)(hSO)->hGlobalMatrix)
/* translation d'une transformation (vue comme un vecteur 3D) */
#define AI_M_pstTranslation(p_stT) ((MTH3D_tdstVector *)&(p_stT)->stTransformMatrix.stCol_3)

/* Attributs d'un viewport (GLD_tdstViewportAttributes, 112 octets) : vue partielle, ordre des champs supposé
 * d'après celui de GLD (hauteur, largeur, haut, bas, gauche) */
typedef struct AIFN2_tdstViewportAttributes_ {
    ubiU8 aUnknown00[8];
    ubiU32 ulHeight;                          /* +0x08 */
    ubiU32 ulWidth;                           /* +0x0c (ramenée à 640 pour l'échelle des objets fixes) */
    ubiU32 ulTopInPix;                        /* +0x10 */
    ubiU32 ulBottomInPix;                     /* +0x14 */
    ubiU32 ulLeftInPix;                       /* +0x18 */
    ubiU8 aUnknown1c[0x70 - 0x1c];
} AIFN2_tdstViewportAttributes_;
_Static_assert(sizeof(AIFN2_tdstViewportAttributes_) == 0x70, "AIFN2_tdstViewportAttributes_");

#define AI_C_lViewportSuperImposed 4          /* viewport des objets superposés (par défaut) */

/* Structure moteur (g_stEngineStructure, 0x275558) : vue partielle */
typedef struct AIFN2_tdstEngineStructure_ {
    ubiU8 aUnknown000[0x60];
    ubiU32 ulEngineDisplayMode;               /* +0x060 drapeaux d'affichage du moteur (supposé) */
    ubiU8 aUnknown064[0x6c - 0x64];
    ubiU32 ulCurrentTime;                     /* +0x06c temps courant (supposé) */
    ubiU8 aUnknown070[0xb4 - 0x70];
    ubiU32 ulFrameDuration;                   /* +0x0b4 durée de la trame en millisecondes (supposé) */
    ubiU8 aUnknown0b8[0x344 - 0xb8];
    AIFN2_tdstViewportAttributes_ a_stViewports[5]; /* +0x344 */
    ubiU8 aUnknown574[0x610 - 0x574];
    HIE_tdstSuperObject *hMainCamera;         /* +0x610 caméra principale (supposé) */
    ubiU8 aUnknown614[0x1b36 - 0x614];
    ubiU8 ucWorldMapValueA;                   /* +0x1b36 valeurs de la carte du monde (rôle inconnu) */
    ubiU8 ucWorldMapValueB;                   /* +0x1b37 */
    ubiU8 ucWorldMapFlag;                     /* +0x1b38 */
    ubiU8 bWorldMapActive;                    /* +0x1b39 (supposé) */
} AIFN2_tdstEngineStructure_;
R3_CHECK_OFFSET(AIFN2_tdstEngineStructure_, bWorldMapActive, 0x1b39);
R3_CHECK_OFFSET(AIFN2_tdstEngineStructure_, a_stViewports[0].ulLeftInPix, 0x35c);
R3_CHECK_OFFSET(AIFN2_tdstEngineStructure_, a_stViewports[4].ulHeight, 0x50c);

/* Listes de « faux » personnages (une instance par position) : vue complète d'après le code de ce lot —
 * à fusionner avec tdstCheapCharacterList de src/hie/hie_int.h */
#define AI_C_ulMaxCheapCharacterLists 10
#define AI_C_ulMaxCheapCharacters 40

typedef struct AI_tdstCheapCharacter_ {
    MTH3D_tdstVector stPosition;              /* +0x00 */
    MTH_tdxReal xUnknown0c;                   /* +0x0c mis à 0 à l'ajout */
    MTH_tdxReal xDirY;                        /* +0x10 (supposé) */
    MTH_tdxReal xDirX;                        /* +0x14 (supposé) */
    ubiU32 ulDeactivationTime;                /* +0x18 instant de la désactivation (0 : définitive) */
    ubiS8 cActive;                            /* +0x1c */
    ubiU8 aPad1d[3];
} AI_tdstCheapCharacter_;
_Static_assert(sizeof(AI_tdstCheapCharacter_) == 0x20, "AI_tdstCheapCharacter_");

typedef struct AI_tdstCheapCharacterList_ {
    HIE_tdstSuperObject *hCharacter;          /* +0x000 personnage dessiné */
    AI_tdstCheapCharacter_ a_stInstances[AI_C_ulMaxCheapCharacters]; /* +0x004 */
    ubiU32 ulNbInstances;                     /* +0x504 */
    ubiU32 ulMaxInstances;                    /* +0x508 */
    ubiU32 ulFarthest;                        /* +0x50c instance active la plus éloignée de la référence */
    ubiU32 ulNearest;                         /* +0x510 instance active la plus proche */
    ubiU32 ulReactivated;                     /* +0x514 instance réactivée par le dernier test */
    ubiU32 ulReactivationDelay;               /* +0x518 délai de réactivation (0 : jamais) */
    MTH_tdxReal xSqNearDistance;              /* +0x51c carré de la distance « trop près » */
    MTH_tdxReal xSqFarDistance;               /* +0x520 carré de la distance « trop loin » */
    ubiU32 ulFlags;                           /* +0x524 */
    GLI_tdstMaterial *hAuraMaterial;          /* +0x528 */
    MTH3D_tdstVector stAuraColor;             /* +0x52c (supposé) */
    MTH_tdxReal xAuraA;                       /* +0x538 premier coefficient / 255 */
    MTH_tdxReal xAuraB;                       /* +0x53c second coefficient / 255 */
    ubiU32 ulUnknown540;                      /* +0x540 */
    ubiU32 ulUnknown544;                      /* +0x544 */
    ubiU32 ulUnknown548;                      /* +0x548 */
    ubiU8 aUnknown54c[4];
    ubiU8 ucMode;                             /* +0x550 bit 0 : enlever la plus proche, bit 1 : la plus éloignée */
    ubiU8 aPad551[3];
} AI_tdstCheapCharacterList_;
_Static_assert(sizeof(AI_tdstCheapCharacterList_) == 0x554, "AI_tdstCheapCharacterList_");
R3_CHECK_OFFSET(AI_tdstCheapCharacterList_, ulNbInstances, 0x504);
R3_CHECK_OFFSET(AI_tdstCheapCharacterList_, hAuraMaterial, 0x528);
R3_CHECK_OFFSET(AI_tdstCheapCharacterList_, ucMode, 0x550);

/* Lien de super-objets (SOL) : vue partielle */
typedef struct tdstSuperObjectLinks_ {
    HIE_tdstSuperObject *hSuperObject;        /* +0x00 */
    ubiU8 aUnknown04[0x34];
    MTH3D_tdstVector stInitialPosition;       /* +0x38 (supposé) */
} tdstSuperObjectLinks_;
R3_CHECK_OFFSET(tdstSuperObjectLinks_, stInitialPosition, 0x38);

/* Objet de collision (zone ZDx) : vue partielle */
#define AI_C_wZdxTypeSphere 7                 /* type d'élément : sphère indexée (supposé) */
typedef struct AI_tdstCollideObject_ {
    ubiU8 aUnknown00[0x0c];
    ubiS16 *p_wType;                          /* +0x0c type du premier élément (supposé) */
} AI_tdstCollideObject_;

/* Élément d'une liste de types de points de passage : vue partielle */
typedef struct AI_tdstTypeOfWP_ {
    struct AI_tdstTypeOfWP_ *p_stNext;        /* +0x00 */
    ubiU8 aUnknown04[8];
    ubiU32 ulType;                            /* +0x0c */
    ubiU32 ulFlags;                           /* +0x10 */
} AI_tdstTypeOfWP_;

/* Point de passage (WP_tdstWayPoint) : vue partielle */
typedef struct AI_tdstWayPoint_ {
    MTH3D_tdstVector stVertex;                /* +0x00 */
    MTH_tdxReal xRadius;                      /* +0x0c (supposé) */
    HIE_tdstSuperObject *hSuperObject;        /* +0x10 objet porteur d'un point dynamique */
} AI_tdstWayPoint_;

/* Points de magie et d'air (0x16fca0) */
typedef struct AI_tdstMagicAndAirPoints_ {
    ubiS32 lMagicPoints;                      /* +0x00 */
    ubiS32 lMagicPointsMax;                   /* +0x04 */
    MTH_tdxReal xAirPoints;                   /* +0x08 */
    MTH_tdxReal xAirPointsMax;                /* +0x0c */
} AI_tdstMagicAndAirPoints_;

typedef struct IPT_tdstEntryElement_ IPT_tdstEntryElement_;

/* Liste de personnages de l'IA (tdstList) : vue partielle */
typedef struct tdstList_ {
    ubiU8 ucNbElements;                       /* +0x00 nombre d'éléments (supposé) */
    ubiU8 ucMaxElements;                      /* +0x01 capacité (supposé) */
} tdstList_;

#define AI_C_ulDynamicsFlagLinkControl 0x40000000u /* drapeau de DNM_stDynamics (+0x08) : commande liée (supposé) */

/* Déplacement différé (« batch ») d'un personnage : table de 20 entrées de 36 octets */
#define AI_C_ucBatchModulePosition 0
#define AI_C_ucBatchOrientation 1
#define AI_C_ucBatchSynchro 2
typedef struct AI_tdstBatchEntry_ {
    HIE_tdstSuperObject *hPerso;              /* +0x00 */
    union {
        struct {
            HIE_tdstSuperObject *hTarget;     /* +0x04 */
            ubiU8 ucChannel;                  /* +0x08 255 : aucun */
            ubiU8 aPad09[3];
            MTH3D_tdstVector stPosition;      /* +0x0c */
        } stSynchro;
        struct {
            MTH3D_tdstVector stA;             /* +0x04 */
            MTH3D_tdstVector stB;             /* +0x10 */
            ubiU16 uwDuration;                /* +0x1c (supposé) */
            ubiU8 ucMode;                     /* +0x1e */
            ubiU8 aPad1f;
        } stOrientation;
    } uData;
    ubiU8 ucType;                             /* +0x20 */
    ubiU8 aPad21[3];
} AI_tdstBatchEntry_;
_Static_assert(sizeof(AI_tdstBatchEntry_) == 36, "AI_tdstBatchEntry_");
R3_CHECK_OFFSET(AI_tdstBatchEntry_, uData.stOrientation.ucMode, 0x1e);
R3_CHECK_OFFSET(AI_tdstBatchEntry_, ucType, 0x20);

/* Informations de caméra (tdstCineinfo) : vue partielle — cf. src/cam/cam.h */
typedef struct AI_tdstCineinfo_ {
    ubiU8 aUnknown00[4];
    void *p_stInternal;                       /* +0x04 tdstInternalStructurCineinfo* */
    ubiU8 aUnknown08[0x78 - 0x08];
    MTH3D_tdstVector a_stSpeed[8];            /* +0x78 (supposé) */
    MTH3D_tdstVector a_stPosition[8];         /* +0xd8 positions mémorisées (supposé) */
    MTH_tdxReal a_xCoef[8];                   /* +0x138 */
} AI_tdstCineinfo_;
R3_CHECK_OFFSET(AI_tdstCineinfo_, a_stPosition, 0xd8);
R3_CHECK_OFFSET(AI_tdstCineinfo_, a_xCoef, 0x138);

/* Entrée des tables de champs (0xf280) et de types de champs (0xf370) : type, lecture, écriture */
typedef struct AI_tdstFieldTableEntry_ {
    ubiS32 eType;                             /* +0x00 */
    void *p_fnGet;                            /* +0x04 */
    void *p_fnSet;                            /* +0x08 */
} AI_tdstFieldTableEntry_;

/* Canal en morphing (élément de hMorphChannelList) : vue partielle */
typedef struct AI_tdstMorphChannel_ {
    struct AI_tdstMorphChannel_ *p_stNext;    /* +0x00 */
    ubiU8 aUnknown04[8];
    ubiU16 uwChannel;                         /* +0x0c */
} AI_tdstMorphChannel_;

/* Entrée de la table des types de variables du concepteur (0xf3ac) */
typedef struct AI_tdstDsgVarTypeEntry_ {
    ubiS32 eGetSetType;                       /* +0x00 type de valeur (supposé) */
    void *p_fnGet;                            /* +0x04 */
    void *p_fnSet;                            /* +0x08 */
} AI_tdstDsgVarTypeEntry_;

/* Commandes de triche (0x255cc8) : vue partielle */
typedef struct AI_tdstCheatCodes_ {
    ubiU32 ulUnknown0;
    ubiU32 bCheat676;                         /* +0x04 */
    ubiU32 bCheat677;                         /* +0x08 */
    ubiU32 bCheat678;                         /* +0x0c */
} AI_tdstCheatCodes_;

/* ======== Globales ======== */
extern HIE_tdstSuperObject *AI_g_hUltraOperatorPerso;
extern AI_tdstDsgVarTypeEntry_ AI_g_a_stDsgVarTypeTable[];
extern AIFN2_tdstEngineStructure_ LNK_g_stEngineStructure;
extern AI_tdstCheatCodes_ AI_g_stCheatCodes;
extern ubiU8 SCT_g_bOnlySpecialCharacters;
extern ubiU8 AI_g_ucSavedNumberOfPlayers;
extern ubiU8 AI_g_ucSavedNumberOfColumns;
extern HIE_tdstSuperObject *AGO_g_hParticleOwner;
extern ubiS32 GAM_g_lFixClippingParam;
extern AI_tdstCheapCharacterList_ HIE_g_a_stCheapCharacterLists[];
extern ubiU32 HIE_g_ulNbCheapCharacterLists;
extern char AI_g_szTooManyCheapCharacterLists[];
extern char AI_g_szError[];
extern ubiU8 AI_g_bChangeActionFlag;
extern ubiS32 AI_g_lLoopDepth;
extern ubiS32 HIE_g_lGlobalMatrixFrameCounter;
extern ubiU32 AI_g_lSPOMoveUnknown;
extern HIE_tdstSuperObject *GAM_g_hSectorWorld;
extern HIE_tdstSuperObject *GAM_g_hDynamicWorld;
extern AI_tdstMagicAndAirPoints_ AI_g_stMagicAndAirPoints;
extern MTH_tdxReal AI_g_a_xTextRealParameters[];
extern ubiS32 AI_g_a_lTextIntegerParameters[];
extern ubiU8 AI_g_ucTextSuperImposed;
extern MTH_tdxReal MEC_g_xClimbSpeedLimit;
extern HIE_tdstSuperObject *AI_g_hLastSpoFlagPerso;
extern ubiU16 AI_g_uwNbBatchEntries;
extern ubiS32 AI_g_lMiscNo95;
extern ubiU8 AI_g_ucCurrentPadNumber;
extern ubiU8 AI_g_ucErmModuleId;
extern char AI_g_szMorphSameNbPoints[];
extern char AI_g_szMorphTwoObjectsSameNbPoints[];
extern char AI_g_szMorphMultiTargetFailed[];
extern ubiU8 AI_g_ucR3Value854;
extern AI_tdstFieldTableEntry_ AI_g_a_stFieldTable[];
extern AI_tdstFieldTableEntry_ AI_g_a_stFieldTypeTable[];
extern AI_tdstBatchEntry_ AI_g_a_stBatchEntries[];
extern tdstNodeInterpret *AI_g_a_p_stLoopStart[];
extern tdstNodeInterpret *AI_g_a_p_stLoopBody[];
extern ubiS32 AI_g_a_lLoopCount[];
extern ubiU8 GLI_g_ucSinusEffectFlag;
extern ubiU8 GLI_g_ucSinusEffectState;
extern GLI_tdstMaterial *AI_g_hCurrentSkinMaterial;

/* ======== Fonctions du lot ======== */
void fn_vGetUltraOperatorPerso(ubiU8 ucOperator, HIE_tdstSuperObject *hSO, HIE_tdstSuperObject **p_hPerso);
void fn_vSetUltraOperatorPerso(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hPerso);
tdstNodeInterpret *fn_p_stOperatorGetPerso(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                           HIE_tdstSuperObject **p_hPerso);
void *fn_p_fn_pGetDsgVarSetFunctionPtr(ubiS32 eDsgVarTypeId);
void *fn_p_fn_pGetDsgVarGetFunctionPtr(ubiS32 eDsgVarTypeId);
ubiS32 fn_GetDsgVarType(ubiS32 eDsgVarTypeId);
tdstNodeInterpret *fn_p_stSkipLoop(tdstNodeInterpret *p_stNode);
void fn_vUpdateCharacterSkinList(tdst3dData_ *p_st3dData, GLI_tdstMaterial *hMaterial, ubiS16 wIndex);
void AddCheapCharacterListAura(ubiU32 ulList, GLI_tdstMaterial *hMaterial, MTH3D_tdstVector *p_stColor,
                               MTH_tdxReal xA, MTH_tdxReal xB);
ubiU32 TestPositionOfCheapCharacter(ubiU32 ulList, HIE_tdstSuperObject *hReference);
void InitCheapCharacterList(ubiU32 ulList, ubiU32 ulMaxInstances, HIE_tdstSuperObject *hCharacter);
void ActivateCheapCharacter(ubiU32 ulList, ubiU32 ulInstance, ubiU8 bActive);
void AddCheapCharacter(ubiU32 ulList, MTH3D_tdstVector *p_stPosition);
ubiS32 lCreateCheapCharacterList(ubiU32 ulMaxInstances, HIE_tdstSuperObject *hCharacter);
void InitListOfCheapCharacterList(void);
void fn_v_TranslateSOL_FromWhere(tdstSuperObjectLinks_ *p_stSOL, MTH3D_tdstVector *p_stVector, ubiS32 eProcId);
tdstNodeInterpret *fn_v_RotateObjectsLinkedToSpos(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                  tdstGetSetParam *p_stParam, MAT_tdstTransformation *p_stRotation,
                                                  HIE_tdstSuperObject *hSPO, ubiU8 ucNbVariables);
tdstNodeInterpret *fn_v_TranslateObjectsLinkedToSpos(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                     tdstGetSetParam *p_stParam, MTH3D_tdstVector *p_stMove,
                                                     HIE_tdstSuperObject *hSPO, ubiU8 ucNbVariables);
void *fn_h3dDataGetFamily(tdst3dData_ *p_st3dData);
void fn_vFillListWithAllPersoOfAFamilly(tdstList_ *p_stList, HIE_tdstSuperObject *hSO, void *hFamily);
void fn_vFillListWithAllPersoOfAModel(tdstList_ *p_stList, HIE_tdstSuperObject *hSO, void *p_stModel);
ubiS32 fn_eGetEngineFieldType(ubiS32 eFieldId);
void *fn_p_fn_pGetFieldSetFunctionPtr(ubiS32 eFieldId);
void *fn_p_fn_pGetFieldTypeSetFunctionPtr(ubiS32 eFieldTypeId);
void *fn_p_fn_pGetFieldGetFunctionPtr(ubiS32 eFieldId);
void *fn_p_fn_pGetFieldTypeGetFunctionPtr(ubiS32 eFieldTypeId);
void fn_vInternalChangeComportProcedure(tdstIntelligence_ *p_stIntell, tdstComport_ *p_stComport, ubiU8 bKeepGoing);

/* ======== Fonctions d'autres modules (recompilées ailleurs ou non) ========
 * Celles qui rendent un octet sont déclarées rendre un mot : le code convertit. */
HIE_tdstSuperObject *fn_h_StandardGameGetSuperObject(tdstStandardGame_ *p_stStdGame);
ubiU32 fn_ucChangeComportIntell(tdstIntelligence_ *p_stIntell, tdstComport_ *p_stComport);
void fn_vSetProcedureActionReturn(ubiU8 ucReturn);
ubiU32 fn_ucGetFunctionUltraOperator(ubiS32 eFuncId);
ubiU32 fn_ucGetProcedureUltraOperator(ubiS32 eProcedureId);
char *fn_szGetStringFromTextOrStringParam(tdstGetSetParam *p_stParam);

ubiS32 TXT_GetBoundingBox(ubiS32 lString, ubiS32 *p_lLeft, ubiS32 *p_lTop, ubiS32 *p_lRight, ubiS32 *p_lBottom);
void TXT_vSetColor(ubiS32 lString, ubiU32 ulRed, ubiU32 ulGreen, ubiU32 ulBlue);
void TXT_vSetTransparence(ubiS32 lString, ubiU32 ulTransparence);
void TXT_vDoFadeIn(ubiS32 lString);
void TXT_vDoFadeOut(ubiS32 lString);
void TXT_vSetFrameMode(ubiS32 lString, ubiU8 ucMode);
ubiU32 GAM_MultiVP_fn_ucGetNumberOfPlayers(void);
ubiU32 GAM_MultiVP_fn_ucGetNumberOfColumns(void);
void GAM_MultiVP_fn_vSetNumberOfPlayers(ubiU8 ucPlayers, ubiU8 ucColumns);
void GLI_vTakePicture(void);
void GLI_vReleasePicture(void);
void AGO_vSetIcon(ubiS32 lA, ubiS32 lB, MTH_tdxReal *p_xA, MTH_tdxReal *p_xB, MTH_tdxReal xValue, void *p_vData);
void AGO_vSetGauge(ubiS32 lA, ubiS32 lB, MTH_tdxReal *p_xA, MTH_tdxReal *p_xB, MTH_tdxReal xA, MTH_tdxReal xB,
                   void *p_vA, void *p_vB);
ubiU32 GAM_fn_bLoadBitmapForAGO(ubiS32 lA, char *szName, ubiU8 ucMode, ubiS32 lB, MTH_tdxReal *p_xA,
                                MTH_tdxReal *p_xB);
void AGO_vAddParticle(ubiU32 ulType, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, void *p_vData,
                      MTH_tdxReal xValue);
void PLA_fn_vUpdateTransparencyForModules(HIE_tdstSuperObject *hSO);
ubiU32 PLA_fn_bSetNewStateWithRandom(HIE_tdstSuperObject *hSO, tdstState *p_stState);
void *fn_p_stDynamGetDynamics(void *p_stDynam);
void *fn_hGetStateMechanicsIdCard(tdstState *p_stState);
void DNM_fn_vChangeIdCard(void *p_stDynamics, void *p_stIdCard);
ubiU32 GLI_fn_SinusEffect_vGetFlag(void);
void GLI_fn_SinusEffect_vSetAmplitude(MTH3D_tdstVector *p_stAmplitude);
void GLI_fn_vSetSinusPreMultiplier(MTH_tdxReal xA, MTH_tdxReal xB, MTH_tdxReal xC);
void GLI_fn_SinusEffect_vSetFreqMesh(ubiS32 lA, ubiS32 lB, ubiS32 lC);
void GLI_fn_SinusEffect_vSetFreqRLI(ubiS32 lA, ubiS32 lB, ubiS32 lC);
void fn_vAskToDisplayVignette(char *szName);
tdstNodeInterpret *fn_p_stSwapNextParameter2(tdstNodeInterpret *p_stNode);
void fn_vConvertParamToColor(tdstGetSetParam *p_stParam, GEO_tdstColor *p_stColor);
ubiS32 GLI_xSetMaterialColor(GLI_tdstMaterial *p_stMat, GEO_tdstColor *p_stColor);
ubiS32 GLI_xSetMaterialDiffuseCoef(GLI_tdstMaterial *p_stMat, GEO_tdstColor *p_stColor);
ubiS32 GLI_xSetMaterialAmbientCoef(GLI_tdstMaterial *p_stMat, GEO_tdstColor *p_stColor);
void GLI_vSetMaterialAsChromed(GLI_tdstMaterial *p_stMat, ubiS32 lChromed);
ubiS32 GLI_xSetMaterialTextureScrollingCoef(GLI_tdstMaterial *p_stMat, ubiS32 lA, ubiS32 lB, MTH_tdxReal xU,
                                            MTH_tdxReal xV);
void GLI_vLockAnimatedTexture(GLI_tdstMaterial *p_stMat);
void GLI_vUnLockAnimatedTexture(GLI_tdstMaterial *p_stMat);
void GLI_vSetCurrentAnimatedTextureNumber(GLI_tdstMaterial *p_stMat, ubiS32 lNumber);
void fn_RemoveTextureFromMaterial(GLI_tdstMaterial *p_stMat);
ubiU32 PLA_fn_bSetNewState(HIE_tdstSuperObject *hSO, tdstState *p_stState, ubiU8 ucA, ubiU8 ucB, ubiU8 ucC,
                            ubiU32 ulD, MTH_tdxReal xE, ubiU8 ucF);
void MEC_vTurnAbsolute(void *p_stDynamics, MTH3D_tdstVector *p_stDirection);
ubiS32 Erm_fn_iMessageBox(char *szText, char *szTitle, ubiU32 uiStyle);
void fn_vSetCinemascopeRatio(ubiU32 ulRatio);
void fn_vOnAIErm_M_UpdateLastError(ubiU16 uwError, char *szMessage);
void fn_ucGetDsgVarComport(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam);
tdstNodeInterpret *fn_p_stEvalSubRoutine(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                         tdstGetSetParam *p_stParam, tdstMacro_ *p_stMacro);
void fn_vToggleCinemascope(ubiS32 bOn);
void fn_vSetCharacterMaskedForResearch(HIE_tdstSuperObject *hSO);
void fn_vAddSubAnimation(HIE_tdstSuperObject *hSO, ubiU32 ulSubAnim, ubiU8 bFlag, ubiU32 ulArg, ubiU8 ucMode,
                         MTH_tdxReal xFrame);
void fn_vRemoveSubAnimation(HIE_tdstSuperObject *hSO, ubiU32 ulSubAnim);
void fn_vStopSubAnimationAtEnd(HIE_tdstSuperObject *hSO, ubiU32 ulSubAnim);
void fn_vSetCustombitSubAnim(HIE_tdstSuperObject *hSO, ubiU32 ulSubAnim, ubiU32 ulBit, ubiS32 lValue);
double sqrt(double x);
void fn_vReinitSOL(tdstSuperObjectLinks_ *p_stSOL);
void fn_v_TranslateSOL(tdstSuperObjectLinks_ *p_stSOL, MTH3D_tdstVector *p_stMove);
tdstSuperObjectLinks_ *SOL_SearchSOLFromSPO(HIE_tdstSuperObject *hSPO);
void MAT_fn_vSetRotationVectors(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stX, MTH3D_tdstVector *p_stY,
                                MTH3D_tdstVector *p_stZ);
ubiU32 fn_ucGetDsgVar(ubiU8 ucDsgVar, ubiU8 ucIndex, AI_tdstMind_ *p_stMind, tdstGetSetParam *p_stParam);
ubiS32 fn_b_ObjectAlreadyTreatedWithSPO(ubiS32 lNb, void **a_pvTreated, void *p_vObject);
void fn_v_RotateOneSpoLinkedToOneSPO(HIE_tdstSuperObject *hSO, MAT_tdstTransformation *p_stT);
void fn_v_RotateOneWayPointLinkedToOneSPO(void *hWayPoint, MAT_tdstTransformation *p_stT);
void fn_v_RotateOneCharacterLinkedToOneSPO(HIE_tdstSuperObject *hSO, MAT_tdstTransformation *p_stT);
void fn_v_TranslateOneSpoImmediateTeleportation(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stMove);
void fn_v_TranslateOneWaypointImmediateTeleportation(void *hWayPoint, MTH3D_tdstVector *p_stMove);
void fn_v_TranslateOneCharacterImmediateTeleportation(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stMove);
ubiS32 WPG_fn_lNumberOfWaypointOfGraph(void *hGraph);
void *WPG_fn_hGetWaypointOfGraph(void *hGraph, ubiS32 lIndex, ubiS32 *p_lUnused);
void fn_vComputeRotationMatrix(ubiS32 eProcId, MTH_tdxReal xAngle, MTH3D_tdstVector *p_stAxis,
                               MAT_tdstTransformation *p_stT);
void GAM_fn_vAddMovedOneToTable(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stMove);
void GLI_vSaveSinusContext(void);
void GLI_vRestoreSinusContext(void);
void GLI_vSetSinEffetBase(MTH_tdxReal xBase);
void DEMO_fn_vSetTestInputDuringDemo(ubiS32 lTest);
void DEMO_fn_vSetMapToLoadWhenDemoFinished(char *szMap);
char *fn_p_szGetLevelName(void);
void GAM_fn_vGetRandomMapAndDemoName(char **p_szMap, char **p_szDemo);
void GAM_fn_vAskToChangeLevel(char *szLevel, ubiU8 ucMode);
void DEMO_fn_vAskToLoadDemo(char *szDemo);
void DEMO_fn_vPrepareForRead(ubiS32 lMode);
AI_tdstCollideObject_ *fn_hGetCollideZdxOfTypeAtIndex(ubiU8 ucType, ubiU16 uwIndex, HIE_tdstSuperObject *hSO);
void COL_vSetRadiusOfIndexedSphere(AI_tdstCollideObject_ *p_stZdx, ubiS16 wA, ubiS16 wB, MTH_tdxReal xRadius);
void IPT_fn_vDesactiveJoystickAndPadControl(void);
void IPT_fn_vActiveJoystickControl(void);
void HIE_fn_SO_SetSuperImposedClipping(HIE_tdstSuperObject *hSO, ubiS32 lA, ubiS32 lB, ubiS32 lC, ubiS32 lD);
void fn_vRemoveObjectInSectorList(HIE_tdstSuperObject *hSO);
void fn_vInsertObjectInSectorList(HIE_tdstSuperObject *hSector, HIE_tdstSuperObject *hSO);
void GLI_vGet3DVertexFromScreenPos(AIFN2_tdstViewportAttributes_ *p_stViewport, MTH3D_tdstVector *p_stDst,
                                   MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ);
void MAT_fn_vScale(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stScale);
void ANI_fn_vFreeze(HIE_tdstSuperObject *hSO);
void ANI_fn_vUnFreeze(HIE_tdstSuperObject *hSO);
void fn_vSetDistanceWaypointMin(MTH_tdxReal xDist);
void fn_vSetDistanceWaypointMax(MTH_tdxReal xDist);
void fn_vSetDistanceActMin(MTH_tdxReal xDist);
void fn_vSetDistanceActMax(MTH_tdxReal xDist);
ubiU32 WP_fnb_WayPoint_IsDynamic(AI_tdstWayPoint_ *hWayPoint);
void WP_fnv_WayPoint_SetVertex(AI_tdstWayPoint_ *hWayPoint, MTH3D_tdstVector *p_stVertex);
void WP_fnv_WayPoint_SetRadius(AI_tdstWayPoint_ *hWayPoint, MTH_tdxReal xRadius);
void MEC_vInitTranslation(void *p_stDynamics, HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stPos);
void *MC_fn_hGetFirstMainCharNode(void);
HIE_tdstSuperObject *MC_fn_hGetCharacterInMainCharacterNode(void *p_stNode);
HIE_tdstSuperObject *fn_h_SectInfoGetCurrentSector(void *p_stSectInfo);
void fn_vSectInfoSetCurrentSector(void *p_stSectInfo, HIE_tdstSuperObject *hSector);
void PLA_fn_vSetCurrFrame(HIE_tdstSuperObject *hSO, ubiS16 wFrame);
void fn_vMSLightSetRLIParameter(void *p_stMSLight, ubiS32 lMode, ubiS32 lA, ubiS32 lB, ubiS32 lC);
ubiS32 GLI_xSetMaterialTextureScrollingOnOff(GLI_tdstMaterial *p_stMat, ubiS32 lOnOff);
ubiS32 GLI_xSetMaterialTextureDecalage(GLI_tdstMaterial *p_stMat, ubiS32 lA, ubiS32 lB, MTH_tdxReal xU,
                                       MTH_tdxReal xV);
void WPG_fn_vReinitGraph(void *hGraph);
void fn_vSetCapabilities(tdstEngineObject_ *p_stObject, ubiU32 ulCapabilities);
void fn_vAddCapabilities(tdstEngineObject_ *p_stObject, ubiU32 ulCapabilities);
void fn_vSubCapabilities(tdstEngineObject_ *p_stObject, ubiU32 ulCapabilities);
void fn_vChangeCapabilities(tdstEngineObject_ *p_stObject, ubiU32 ulCapabilities, ubiS32 lValue);
ubiS32 GLI_xSetLightState(void *hLight, ubiS32 lState);
void GLI_vSetLightNearFar(void *hLight, MTH_tdxReal xNear, MTH_tdxReal xFar);
ubiS32 GLI_xSetLightColor(void *hLight, GEO_tdstColor *p_stColor);
void RAY_vComputeAllSector(HIE_tdstSuperObject *hSectorWorld, ubiS32 lMode);
void fn_vMSLightSetOnOff(void *p_stMSLight, ubiU8 ucOn);
void *fn_hMSLightGetLightNodeInSector(void *p_stMSLight);
void SECT_fn_vIsolateDNMLightsListNode(void *p_stNode);
void SECT_fn_vAddTailDNMLightsListNode(HIE_tdstSuperObject *hSector, void *p_stNode);
void fn_vMSLightSetLocalLight(void *p_stMSLight, ubiU8 ucLocal);
void fn_vMSLightSetOnlyLocalLight(void *p_stMSLight, ubiU8 ucOnly);
HIE_tdstSuperObject *GAM_fn_hGetCurrentSector(HIE_tdstSuperObject *hSO);
ubiU32 fn_ucSetDsgVar(ubiU8 ucDsgVar, ubiU8 ucIndex, AI_tdstMind_ *p_stMind, tdstGetSetParam *p_stParam);
void IPT_fn_vSetJoystickAxesForPadNumber2(ubiU8 ucPad, IPT_tdstEntryElement_ *p_stA, IPT_tdstEntryElement_ *p_stB,
                                          IPT_tdstEntryElement_ *p_stC, IPT_tdstEntryElement_ *p_stD);
ubiS32 GLI_fn_lRequestNewDisplayMode(ubiS32 lMode);
void TFMT_vSetDefaultValuesCharacter(MTH_tdxReal xA, MTH_tdxReal xB, MTH_tdxReal xC);
void IPT_fn_vSetGlobalVectorForPadNumber(ubiU8 ucPad, MTH3D_tdstVector *p_stVector);
void IPT_fn_vSetHAxisForPadNumber(ubiU8 ucPad, ubiS16 wValue);
void IPT_fn_vSetVAxisForPadNumber(ubiU8 ucPad, ubiS16 wValue);
void IPT_fn_vSetAnalogForceForPadNumber(ubiU8 ucPad, MTH_tdxReal xForce);
void IPT_fn_vSetTrueAnalogForceForPadNumber(ubiU8 ucPad, MTH_tdxReal xForce);
void IPT_fn_vSetRotationAngleForPadNumber(ubiU8 ucPad, MTH_tdxReal xAngle);
void IPT_fn_vSetSectorForPadNumber(ubiU8 ucPad, ubiS32 lSector);
void IPT_fn_vSetUniqueValueForHandle(IPT_tdstEntryElement_ *p_stEntry, ubiU32 ulValue);
void IPT_fn_vGetJoystickAxesForPadNumber(ubiU8 ucPad, IPT_tdstEntryElement_ **p_pstX, IPT_tdstEntryElement_ **p_pstY);
void IPT_fn_vGetMinMaxAxeXForPadNumber(ubiU8 ucPad, ubiS8 *p_cMin, ubiS8 *p_cMax);
void IPT_fn_vGetMinMaxAxeYForPadNumber(ubiU8 ucPad, ubiS8 *p_cMin, ubiS8 *p_cMax);
void IPT_fn_vGetCenterForPadNumber(ubiU8 ucPad, ubiS8 *p_cX, ubiS8 *p_cY);
MTH_tdxReal IPT_fn_xGetAnalogicValue(IPT_tdstEntryElement_ *p_stEntry);
void IPT_fn_vSetMinMaxAxeXForPadNumber(ubiU8 ucPad, ubiS8 cMin, ubiS8 cMax);
void IPT_fn_vSetMinMaxAxeYForPadNumber(ubiU8 ucPad, ubiS8 cMin, ubiS8 cMax);
void IPT_fn_vSetCenterForPadNumber(ubiU8 ucPad, ubiS8 cX, ubiS8 cY);
void IPT_fn_vSetKeyAndPadButtonForPadNumber(ubiU8 ucPad, ubiU8 ucButton, IPT_tdstEntryElement_ *p_stKey,
                                            IPT_tdstEntryElement_ *p_stPadButton);
void IPT_fn_vSetKeyboardAxesForPadNumber(ubiU8 ucPad, IPT_tdstEntryElement_ *p_stA, IPT_tdstEntryElement_ *p_stB,
                                         IPT_tdstEntryElement_ *p_stC, IPT_tdstEntryElement_ *p_stD,
                                         IPT_tdstEntryElement_ *p_stE);
void IPT_fn_vSetKeyboardCancelInertiaForPadNumber(ubiU8 ucPad, ubiU8 ucCancel);
void IPT_fn_vSetJoystickAxesForPadNumber(ubiU8 ucPad, IPT_tdstEntryElement_ *p_stX, IPT_tdstEntryElement_ *p_stY);
void fn_v3dDataSetBrainComputationFrequency(tdst3dData_ *p_st3dData, ubiU8 ucFrequency);
void fn_v3dDataSetLightComputationFrequency(tdst3dData_ *p_st3dData, ubiU8 ucFrequency);
void fn_vCollSetSetCollComputeFrequency(void *p_stCollSet, ubiU8 ucFrequency);
void fn_vCollSetSetCharacterNoCollisionWithMap(void *p_stCollSet, ubiU8 ucValue);
void fn_vCollSetSetCharacterNoCollisionWithSecondaryCharacter(void *p_stCollSet, ubiU8 ucValue);
void fn_vCollSetSetCharacterNoCollisionWithMainCharacter(void *p_stCollSet, ubiU8 ucValue);
void fn_vCollSetSetCharacterNoCollisionWithOtherSectors(void *p_stCollSet, ubiU8 ucValue);
void fn_vCollSetSetCharacterNoCollisionWithProjectile(void *p_stCollSet, ubiU8 ucValue);
void fn_vCollSetSetCharacterNoCollisionZdeWithProjectile(void *p_stCollSet, ubiU8 ucValue);
void CS_fn_vSetPrivilegedActivationZone(ubiU8 ucType, void *p_stCollSet, ubiS16 wZone, ubiU8 ucMode);
void fn_vSuperObjectSetLastCollidedCharacter(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hCollided);
void *fn_pstGetDNMReport(HIE_tdstSuperObject *hSO);
HIE_tdstSuperObject *fn_p_stGetPersoInList(tdstList_ *p_stList, ubiU8 ucIndex);
ubiU32 fn_bStandardGameIsAPlatform(HIE_tdstSuperObject *hSO);
ubiS32 DNM_fn_eIdentityCardGetType(void *p_stIdCard);
void MEC_fn_vForcePlatformLink(void *p_stDynamics, HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hPlatform);
void MEC_fn_vFreePlatformLink(void *p_stDynamics, HIE_tdstSuperObject *hSO);
void fn_vReputCharacterSuperObjectAtTheWorld(HIE_tdstSuperObject *hSO);
void fn_vPutInList(tdstList_ *p_stList, HIE_tdstSuperObject *hSO);
void fn_vMSLightSetColorRGBA(void *p_stMSLight, MTH_tdxReal xR, MTH_tdxReal xG, MTH_tdxReal xB, MTH_tdxReal xA);
void COL_vSetPointOfObject(AI_tdstCollideObject_ *p_stZdx, MTH3D_tdstVector *p_stPoint, ubiS16 wIndex);
void COL_vGetPointOfObject(AI_tdstCollideObject_ *p_stZdx, MTH3D_tdstVector *p_stPoint, ubiS16 wIndex);
void COL_vGetMinMaxPointOfIndexedAlignedBox(AI_tdstCollideObject_ *p_stZdx, ubiS16 wElement, ubiS16 wBox,
                                            ubiS16 *p_wMax, ubiS16 *p_wMin);
void fn_vChangeViewPortPercent(ubiU8 ucDevice, ubiU32 ulViewport, ubiU32 ulMode, ubiU32 ulA, ubiU32 ulB, ubiU32 ulC,
                               ubiU32 ulD, ubiU32 ulE, ubiU32 ulF, ubiS32 lG, ubiS32 lH);
void fn_vChangeViewportRatio(ubiU8 ucDevice, ubiU32 ulViewport, MTH_tdxReal xRatio);
tdstNodeInterpret *fn_p_stSwapNextParameter(tdstNodeInterpret *p_stNode);
void MEC_vImposeRotationMatrix(void *p_stDynamics, MAT_tdstTransformation *p_stT);
/* Les deux vecteurs sont passés par valeur : trois mots chacun dans les registres (ABI CFM) ; déclarés ici
 * mot par mot pour que l'appel garde cette disposition — à revoir à la fusion */
void AI_vComputeNewRotationMatrix(MAT_tdstTransformation *p_stT, ubiU32 ulAX, ubiU32 ulAY, ubiU32 ulAZ, ubiU32 ulBX,
                                  ubiU32 ulBY, ubiU32 ulBZ, ubiU16 uwMode);
void fn_vCollSetSetColliderType(void *p_stCollSet, ubiU8 ucType);
void fn_vCollSetSetColliderPriority(void *p_stCollSet, ubiU8 ucPriority);
ubiU32 fn_ucCollSetGetColliderPriority(void *p_stCollSet);
void fn_vCollSetSetColliderActor(void *p_stCollSet, ubiS16 wSlot, HIE_tdstSuperObject *hActor);
void fn_vCollSetSetColliderVector(void *p_stCollSet, ubiS16 wSlot, MTH3D_tdstVector *p_stVector);
void fn_vCollSetSetColliderReal(void *p_stCollSet, ubiS16 wSlot, MTH_tdxReal xValue);
void TXT_ChangeDefaultColor(MTH_tdxReal xRed, MTH_tdxReal xGreen, MTH_tdxReal xBlue);
void fn_vStandardGameSetCustomFloatSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex, MTH_tdxReal xValue);
void fn_vStandardGameSetCustomLongSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex, ubiS32 lValue);
void fn_vStandardGameSetCustomVectorSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex, MTH3D_tdstVector *p_stValue);
void MEC_vTurnAroundZAxis(void *p_stDynamics, MTH_tdxReal xAngle);
void IPT_fn_vActivateEntryElement(IPT_tdstEntryElement_ *p_stEntry);
void IPT_fn_vDesactivateEntryElement(IPT_tdstEntryElement_ *p_stEntry);
void fn_vMSLightSetNearFar(void *p_stMSLight, MTH_tdxReal xNear, MTH_tdxReal xFar);
void fn_vMSLightSetLittleAlpha(void *p_stMSLight, MTH_tdxReal xAlpha);
void fn_vMSLightSetBigAlpha(void *p_stMSLight, MTH_tdxReal xAlpha);
void fn_vMSLightSetGiroPhare(void *p_stMSLight, ubiU8 bOn, MTH_tdxReal xSpeed);
void fn_vMSLightSetPulse(void *p_stMSLight, ubiU8 bOn, MTH_tdxReal xA, MTH_tdxReal xB);
void fn_vMSLightSetTypeOfLight(void *p_stMSLight, ubiS32 lType);
void fn_vActivateChannel(HIE_tdstSuperObject *hSO, ubiU16 uwChannel, ubiU8 bActive);
void fn_vChangeEngineMode(ubiU8 ucMode);
void fn_vTakeControlOfChannel(tdstEngineObject_ *p_stObject, ubiU16 uwChannel, ubiU8 bTake);
void fn_vExchangeTwoObjectsInCurrentObjectsTable(HIE_tdstSuperObject *hSO, ubiU16 uwA, ubiU16 uwB);
void *fn_d_hGetInitObjectsTable(void *p_stTable);
void fn_vReInitObjectTable(void *p_stTable);
void PLA_fn_vStopCurrentMorphAnim(HIE_tdstSuperObject *hSO);
void MOR_fn_vRemoveMorph2(HIE_tdstSuperObject *hSO);
void fn_vAddList(tdstList_ *p_stA, tdstList_ *p_stB);
void fn_vUnionList(tdstList_ *p_stA, tdstList_ *p_stB, tdstList_ *p_stC);
void fn_vInterList(tdstList_ *p_stA, tdstList_ *p_stB, tdstList_ *p_stC);
void fn_vDiffList(tdstList_ *p_stA, tdstList_ *p_stB, tdstList_ *p_stC);
void fn_vInsertPersoAtPositionInList(tdstList_ *p_stList, HIE_tdstSuperObject *hSO, ubiU8 ucPosition);
void fn_vDeletePersoAtPositionInList(tdstList_ *p_stList, ubiU8 ucPosition);
ubiU32 fn_bFindPersoAndDeleteInList(tdstList_ *p_stList, HIE_tdstSuperObject *hSO);
tdstNodeInterpret *fn_p_stListSelect(tdstList_ *p_stList, ubiS8 cMode, tdstNodeInterpret *p_stNode);
tdstNodeInterpret *fn_p_stListSort(tdstList_ *p_stList, ubiU8 ucA, ubiS8 cB, tdstNodeInterpret *p_stNode);
void fn_vSortListByFamily(tdstList_ *p_stList, void *hFamily);
void fn_vSortListByModel(tdstList_ *p_stList, void *p_stModel);
void fn_vAffectTypeZdeWithTypeZdeInList(tdstList_ *p_stList, HIE_tdstSuperObject *hSO, ubiU16 uwA, ubiU16 uwB);
void fn_vAffectZddInList(tdstList_ *p_stList, HIE_tdstSuperObject *hSO, ubiU8 ucOff, ubiS16 wZone);
void fn_vAffectZdeInList(tdstList_ *p_stList, HIE_tdstSuperObject *hSO, ubiU8 ucOff, ubiS16 wZone, ubiU16 uwMask);
void GMT_fn_vResetEntireMask(ubiU16 *p_uwMask);
void fn_vSetHitPointsMax(tdstEngineObject_ *p_stObject, ubiU8 ucValue);
void fn_vSetHitPointsMaxToInitValue(tdstEngineObject_ *p_stObject);
void fn_vSetHitPointsMaxToMaxValue(tdstEngineObject_ *p_stObject);
void fn_vAddHitPointsMax(tdstEngineObject_ *p_stObject, ubiU8 ucValue);
ubiU32 fn_ucSubHitPointsMax(tdstEngineObject_ *p_stObject, ubiU8 ucValue);
void fn_vSetHitPoints(tdstEngineObject_ *p_stObject, ubiU8 ucValue);
void fn_vSetHitPointsInit(tdstEngineObject_ *p_stObject, ubiU8 ucValue);
void fn_vSetHitPointsToInitValue(tdstEngineObject_ *p_stObject);
void fn_vSetHitPointsToMaxValue(tdstEngineObject_ *p_stObject);
void fn_vAddHitPoints(tdstEngineObject_ *p_stObject, ubiU8 ucValue);
ubiU32 fn_ucSubHitPoints(tdstEngineObject_ *p_stObject, ubiU8 ucValue);
HIE_tdstSuperObject *CAM_fn_hCineInfoGetSuperObjectTargeted(void *p_stInternal);
void fn_vSnifThePlayerIsDeadWithResurrectionAt(HIE_tdstSuperObject *hPlayer, HIE_tdstSuperObject *hResurrection);
void fn_vKillEngineObjectOrAlwaysByPointer(tdstEngineObject_ *p_stObject);
void fn_vInitActionTable(tdstIntelligence_ *p_stIntell);
void *fn_h_GetCurrentDNMIdCard(HIE_tdstSuperObject *hSO);
void fn_vSnifThePlayerIsDead(void);
void CS_fn_vSetCharacterPriority(void *p_stCollSet, ubiU8 ucPriority);
void fn_v3dDataFactorFrameRate(tdst3dData_ *p_st3dData, ubiU32 ulFactor);
void fn_vChangeDynamicAlwaysActiveState(HIE_tdstSuperObject *hSO, ubiU8 ucState);
void fn_vR3SetEnvScoreWithRevisit(ubiU32 ulEnv, ubiU32 ulScore);
void fn_vR3SetEnvNbCage(ubiU32 ulEnv, ubiU32 ulNb);
void fn_vR3SetCurrentEnvNumber(ubiU32 ulEnv);
void fn_vR3SetNbCineOpen(ubiU32 ulNb);
void fn_vR3SetNbBonusOpen(ubiU32 ulNb);
void fn_vR3SetEndOfGame(ubiU32 ulValue);
ubiU32 fn_ucGetFieldValue(ubiS32 eFieldId, HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam);
tdstNodeInterpret *fn_p_stSkipThisArgument(tdstNodeInterpret *p_stNode);
ubiU32 fn_ucAreThereFloatIfYesConvertThem(tdstGetSetParam *p_stA, tdstGetSetParam *p_stB);
ubiS32 IPT_fn_xGetSectorForPadNumber(ubiU8 ucPad);
MTH_tdxReal IPT_fn_xGetRotationAngleForPadNumber(ubiU8 ucPad);
MTH_tdxReal IPT_fn_xGetTrueAnalogForceForPadNumber(ubiU8 ucPad);
MTH_tdxReal IPT_fn_xGetAnalogForceForPadNumber(ubiU8 ucPad);
ubiS32 IPT_fn_wGetVAxisForPadNumber(ubiU8 ucPad);
ubiS32 IPT_fn_vGetHAxisForPadNumber(ubiU8 ucPad);
void IPT_fn_vGetGlobalVectorForPadNumber(ubiU8 ucPad, MTH3D_tdstVector *p_stVector);
void MAT_fn_vGetRotationVectors(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stX, MTH3D_tdstVector *p_stY,
                                MTH3D_tdstVector *p_stZ);
void Erm_fn_v_UpdateLastError(ubiU16 uwModuleId, ubiU8 ucModuleId, ubiU32 ulChannel, ubiU16 uwErrorId,
                              ubiS32 lDebugLevel, ubiU8 ucOpenInfoWindow, ubiU8 ucStopForDebug, char *szMessage);
void Erm_fn_ClearLastError(ubiU32 ulChannel);
ubiS32 MOR_fn_xMorphing(HIE_tdstSuperObject *hSO, ubiS16 wChannel, ubiS16 *a_wTargets, ubiU8 ucNb,
                        MTH_tdxReal *a_xRates, ubiS16 wDuration, ubiU8 ucMode);
ubiS32 MOR_fn_xStopMorph(HIE_tdstSuperObject *hSO, ubiS16 wChannel);
ubiS32 MOR_fn_xPrepareMorph(HIE_tdstSuperObject *hSO, ubiS16 wChannel, ubiS16 *a_wTargets, ubiU8 ucNb, ubiS32 lA,
                            MTH_tdxReal *a_xStart, MTH_tdxReal *a_xRates, ubiU8 ucMode, ubiS16 wValue);
ubiU32 MOR_fn_bIsChannelMorphed(HIE_tdstSuperObject *hSO, ubiS16 wChannel);
ubiU32 PLA_bCheckDistForMorph(HIE_tdstSuperObject *hSO);
ubiU32 fn_ucGetConditionUltraOperator(ubiS32 eCondId);
void GAM_fn_vSetFixClippingCoordinates(ubiS32 lA, ubiS32 lB, ubiS32 lC, ubiS32 lD);
void AGO3_vKill(ubiS32 lId);
void AGO3_ReInit(ubiU32 ulA, ubiU32 ulB, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, void *p_stMaterial,
                 MTH_tdxReal xValue);

/* ======== Aides communes (en ligne) ======== */

/* Décalage à gauche comme slw : décalage pris sur 6 bits, 0 au-delà de 31 (en C, indéfini) */
static inline ubiU32 AI_fn_ulShiftLeft(ubiU32 ulValue, ubiU32 ulShift)
{
    return (ulShift & 0x20) ? 0 : ulValue << (ulShift & 0x1f);
}

/* Valeur réelle d'un paramètre (un entier est converti) */
static inline MTH_tdxReal AI_fn_xGetRealParam(tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        return p_stParam->uParam.xValue;
    return (MTH_tdxReal)p_stParam->uParam.lValue;
}

/* Valeur entière d'un paramètre (un réel est tronqué) */
static inline ubiS32 AI_fn_lGetIntegerParam(tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        return R3_FloatToS32(p_stParam->uParam.xValue);
    return p_stParam->uParam.lValue;
}

/* Mémoire des variables du concepteur d'un personnage */
static inline tdstDsgMem_ *AI_fn_p_stGetDsgMem(HIE_tdstSuperObject *hPerso)
{
    return AI_M_hEngineObject(hPerso)->h_Brain->p_stMind->p_stDsgMem;
}

/* Description de la variable du concepteur n° (lParam & 0xff) */
static inline tdstDsgVarInfo_ *AI_fn_p_stGetDsgVarInfo(tdstDsgMem_ *p_stDsgMem, ubiS32 lParam)
{
    return &(*p_stDsgMem->p_p_stDsgVar)->p_stDsgVarInfo[lParam & 0xff];
}

/* Adresse d'une variable du concepteur d'un personnage (index : octet de poids faible du paramètre) */
static inline void *AI_fn_p_vGetDsgVarAddress(HIE_tdstSuperObject *hPerso, ubiS32 lParam)
{
    tdstDsgMem_ *p_stDsgMem = AI_fn_p_stGetDsgMem(hPerso);

    return p_stDsgMem->p_cDsgMemBuffer + AI_fn_p_stGetDsgVarInfo(p_stDsgMem, lParam)->ulOffsetInDsgMem;
}

/* Référence à une variable du concepteur, précédée ou non d'un opérateur « perso. » : rend le nœud de la
 * variable et le personnage qui la porte (le super-objet courant sans opérateur) */
static inline tdstNodeInterpret *AI_fn_p_stGetDsgVarRefPerso(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                             HIE_tdstSuperObject **p_hPerso)
{
    ubiU8 bOperator = p_stNode->ucType == AI_C_ucNodeTypeOperator;

    if (bOperator)
        p_stNode = fn_p_stOperatorGetPerso(hSO, p_stNode + 1, p_hPerso);
    if (!bOperator)
        *p_hPerso = hSO;
    return p_stNode;
}

/* Personnage de l'ultra-opérateur d'une procédure ou d'une fonction (NULL comme la pile à zéro du banc si
 * fn_vGetUltraOperatorPerso ne l'écrit pas) */
static inline HIE_tdstSuperObject *AI_fn_hGetProcedurePerso(HIE_tdstSuperObject *hSO, ubiS32 eProcId)
{
    HIE_tdstSuperObject *hPerso = NULL;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetProcedureUltraOperator(eProcId), hSO, &hPerso);
    return hPerso;
}

static inline HIE_tdstSuperObject *AI_fn_hGetFunctionPerso(HIE_tdstSuperObject *hSO, ubiS32 eFuncId)
{
    HIE_tdstSuperObject *hPerso = NULL;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetFunctionUltraOperator(eFuncId), hSO, &hPerso);
    return hPerso;
}

/* Données 3D d'un personnage, lues tout de suite : l'original les lit avant de tester l'identifiant de la
 * procédure (une faute y est possible), le compilateur pourrait sinon déplacer la lecture */
static inline tdst3dData_ *AI_fn_p_stRead3dData(HIE_tdstSuperObject *hPerso)
{
    return *(tdst3dData_ *volatile *)&AI_M_hEngineObject(hPerso)->h_3dData;
}

/* Lecture immédiate d'un pointeur ou d'un mot (même raison : lecture faite par l'original avant un test) */
static inline void *AI_fn_p_vReadNow(void *const *pp_v)
{
    return *(void *const volatile *)pp_v;
}

static inline void AI_fn_vCopyVectorNow(MTH3D_tdstVector *p_stDst, const MTH3D_tdstVector *p_stSrc)
{
    const volatile ubiU32 *p_ulSrc = (const volatile ubiU32 *)p_stSrc;
    ubiU32 *p_ulDst = (ubiU32 *)p_stDst;

    p_ulDst[0] = p_ulSrc[0];
    p_ulDst[1] = p_ulSrc[1];
    p_ulDst[2] = p_ulSrc[2];
}

/* Super-objet d'un paramètre « objet moteur » */
static inline HIE_tdstSuperObject *AI_fn_hGetParamSuperObject(tdstGetSetParam *p_stParam)
{
    return fn_h_StandardGameGetSuperObject(((tdstEngineObject_ *)p_stParam->uParam.hSuperObject)->h_StandardGame);
}

#endif
