/*
 * ai_engine.h — fonctions du moteur de jeu côté personnages, appelées par l'IA (fonctions sans préfixe) :
 * ensembles de collision et zones (ZDx), persos toujours actifs (« always »), capacités, points de vie, états,
 * micros, lumières et sons des personnages, chemins (MSWay), indicateurs du moteur, scores de Rayman 3.
 *
 * Les structures ci-dessous sont des vues d'après les accès du code (templates de include/r3_templates.h quand ils
 * concordent). Plusieurs doublonnent des vues partielles d'autres modules : marquées « à déplacer » (fusion avec
 * src/gam, src/cs…). Ce module n'inclut ni gam.h ni cs.h pour pouvoir les donner complètes.
 */
#ifndef R3_AI_ENGINE_H
#define R3_AI_ENGINE_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../hie/hie.h"
#include "../mat/mat.h"
#include "../col/col.h"
#include "../wp/wp.h"
#include "../tmr/tmr.h"
#include "../sect/sect.h"

typedef struct tdstState tdstState;
typedef struct tdstEngineObject tdstEngineObject;

/* ======================================================================================================
 * Objet moteur d'un personnage et ses blocs — à déplacer dans src/gam (tdstEngineObject y est partiel)
 * ====================================================================================================== */

/* Bits de tdstStandardGame.ucMiscFlags */
#define C_ucMiscFlag_ZdeInClashTest 0x04       /* zones ZDE testées contre les autres persos (supposé) */
#define C_ucMiscFlag_AlwaysObject 0x10         /* objet « always » (généré) */
#define C_ucMiscFlag_AlwaysActive 0x40         /* dans la liste des persos toujours actifs */

/* Bloc de jeu standard (template struct_tdstStandardGame_, confirmé par le code) */
typedef struct tdstStandardGame {
    ubiS32 otObjectFamilyType;                /* +0x00 */
    ubiS32 otObjectModelType;                 /* +0x04 */
    ubiS32 otObjectPersonalType;              /* +0x08 >= 0x10000 : perso « always » (indice + 0x10000) */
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
    ubiU8 ucMiscFlags;                        /* +0x29 C_ucMiscFlag_… */
    ubiU8 ucTransparencyZoneMin;              /* +0x2a */
    ubiU8 ucTransparencyZoneMax;              /* +0x2b */
    ubiU32 ulSaveCustomBits;                  /* +0x2c */
    ubiU32 ulSaveAICustomBits;                /* +0x30 */
    ubiU8 ucSaveHitPoints;                    /* +0x34 points de vie initiaux */
    ubiU8 ucSaveHitPointsMax;                 /* +0x35 */
    ubiU8 ucSaveMiscFlags;                    /* +0x36 */
    ubiU8 ucTooFarLimit;                      /* +0x37 */
    ubiU8 ucImportance;                       /* +0x38 */
    ubiU8 ucOptional;                         /* +0x39 */
    ubiU8 aPad3a[2];
    MTH_tdxReal a_xCustomFloats[2];           /* +0x3c */
    ubiS32 a_lCustomLongs[2];                 /* +0x44 */
    MTH3D_tdstVector a_stCustomVectors[2];    /* +0x4c */
} tdstStandardGame;
R3_CHECK_OFFSET(tdstStandardGame, ulCapabilities, 0x18);
R3_CHECK_OFFSET(tdstStandardGame, ucMiscFlags, 0x29);
R3_CHECK_OFFSET(tdstStandardGame, a_stCustomVectors, 0x4c);

#define C_lNbCustomValues 2

/* Bloc de dynamique (template struct_tdstDynam_) */
typedef struct tdstDynam {
    void *p_stDynamics;                       /* +0x00 DNM_stDynamics* */
    void *p_stParsingDatas;                   /* +0x04 */
    ubiU32 eUsedMechanics;                    /* +0x08 DNM_tdeMechanicsID */
} tdstDynam;

/* Liste des tables d'objets (template tdstObjectsTablesList : décalée de 8 d'après le code) */
typedef struct tdstObjectsTablesList {
    void *hNextBrother;                       /* +0x00 (supposé) */
    void *d_stObjectsTable;                   /* +0x04 (supposé) */
    void *d_stInitObjectsTable;               /* +0x08 */
    ubiU16 wNumberOfElement;                  /* +0x0c */
    ubiU16 wZDxUsed;                          /* +0x0e bit 1 : la table contient des zones ZDE */
} tdstObjectsTablesList;
R3_CHECK_OFFSET(tdstObjectsTablesList, wZDxUsed, 0x0e);

#define C_wZDxUsed_Zde 0x0002

/* Canal d'animation (140 octets ; vue partielle) */
typedef struct tdstAChannel {
    HIE_tdstSuperObject *hSuperObjectInit;    /* +0x00 objet du canal (supposé : objet initial) */
    HIE_tdstSuperObject *hSuperObject;        /* +0x04 objet courant, nul si aucun (supposé) */
    struct tdstAChannel *hNextActiveChannel;  /* +0x08 */
    ubiU32 ulUnknown0c;                       /* +0x0c */
    ubiU8 aUnknown10[0x89 - 0x10];
    ubiU8 bControlled;                        /* +0x89 canal piloté par l'IA (fn_vTakeControlOfChannel) */
    ubiU8 bLipControlled;                     /* +0x8a canal piloté pour la synchronisation labiale */
    ubiU8 bActive;                            /* +0x8b canal actif (1 à la création) */
} tdstAChannel;
R3_CHECK_OFFSET(tdstAChannel, bLipControlled, 0x8a);
_Static_assert(sizeof(tdstAChannel) == 140, "tdstAChannel");

/* Listes de zones (ZDx) d'un ensemble de collision et ensembles de zones actives (vues d'après le code) */
typedef struct tdstZdxListNode {
    struct tdstZdxListNode *hNextBrother;     /* +0x00 */
    COL_tdstCollideObject *hGeoObj;           /* +0x04 */
} tdstZdxListNode;

typedef struct tdstZdxList {
    tdstZdxListNode *hFirstElement;           /* +0x00 */
    tdstZdxListNode *hLastElement;            /* +0x04 */
    ubiS32 lNumberOfElements;                 /* +0x08 */
} tdstZdxList;

typedef struct tdstZoneSetNode {
    struct tdstZoneSetNode *hNextBrother;     /* +0x00 */
    ubiU16 uwZdxIndex;                        /* +0x04 indice de la zone active dans la liste du type */
} tdstZoneSetNode;

typedef struct tdstZoneSet {
    tdstZoneSetNode *hFirstElement;           /* +0x00 zones actives, par indice croissant */
    tdstZoneSetNode *hLastElement;            /* +0x04 */
    ubiS32 lNumberOfElements;                 /* +0x08 */
} tdstZoneSet;

/* Données 3D d'un personnage (template tdst3dData, vue partielle) */
typedef struct tdst3dData {
    tdstState *h_InitialState;                /* +0x00 */
    tdstState *h_CurrentState;                /* +0x04 */
    void *h_FirstStateOfAction;               /* +0x08 */
    tdstObjectsTablesList *h_InitialObjectsTable; /* +0x0c */
    tdstObjectsTablesList *h_CurrentObjectsTable; /* +0x10 */
    struct tdstFamilyList *h_Family;          /* +0x14 */
    ubiU8 aUnknown18[0x6c - 0x18];            /* +0x18 MAT_tdstTransformation stGLIObjectMatrix */
    void *p_stGLIObjectAbsoluteMatrix;        /* +0x6c matrice globale du super-objet */
    MTH_tdxReal xCurrentFrame;                /* +0x70 */
    ubiU8 ucRepeatAnimation;                  /* +0x74 */
    ubiU8 ucNextEvent;                        /* +0x75 prochain événement de l'animation (0xFF : aucun) */
    ubiU8 aUnknown76[2];
    ubiU8 *d_ucEventActivation;               /* +0x78 compteur de chaque événement (0 : à jouer, 0xFF : jamais) */
    ubiU8 aUnknown7c[0x94 - 0x7c];
    tdstAChannel *hArrayOfChannels;           /* +0x94 */
    ubiU32 ulNumberOfChannels;                /* +0x98 */
    tdstAChannel *hFirstActiveChannel;        /* +0x9c */
    ubiU8 aUnknownA0[0xee - 0xa0];
    ubiU16 uwNbEngineFrameSinceLastMechEvent; /* +0xee */
    ubiU8 aUnknownF0[0x194 - 0xf0];
    struct tdstCineView *h_CineView;          /* +0x194 (vue : +0x174 → bloc dont +0x1c reçoit les événements 2) */
} tdst3dData;
R3_CHECK_OFFSET(tdst3dData, hArrayOfChannels, 0x94);
R3_CHECK_OFFSET(tdst3dData, hFirstActiveChannel, 0x9c);
R3_CHECK_OFFSET(tdst3dData, uwNbEngineFrameSinceLastMechEvent, 0xee);

/* Ensemble de collision d'un personnage (template tdstCollSet complet ; src/cs/cs.h n'en a que le début) —
 * à déplacer dans src/cs */
typedef struct tdstCollSet {
    void *hZddList;                           /* +0x00 tdstZdxList* */
    void *hZdeList;                           /* +0x04 */
    void *hZdmList;                           /* +0x08 */
    void *hZdrList;                           /* +0x0c */
    void *hZddActivationList;                 /* +0x10 */
    void *hZdeActivationList;                 /* +0x14 */
    void *hZdmActivationList;                 /* +0x18 */
    void *hZdrActivationList;                 /* +0x1c */
    tdstZoneSet *hZddCurrentActivation;              /* +0x20 */
    tdstZoneSet *hZdeCurrentActivation;              /* +0x24 */
    tdstZoneSet *hZdrCurrentActivation;              /* +0x28 */
    tdstZoneSet *hZdmCurrentActivation;              /* +0x2c */
    ubiU32 ulFBZddPriviligedZones;            /* +0x30 */
    ubiU32 ulFBZdePriviligedZones;            /* +0x34 */
    ubiU32 ulFBZdmPriviligedZones;            /* +0x38 */
    ubiU32 ulFBZdrPriviligedZones;            /* +0x3c */
    ubiU8 ucCollComputeFrequency;             /* +0x40 */
    ubiU8 ucCharacterPriority;                /* +0x41 */
    ubiU8 ucCollisionFlag;                    /* +0x42 C_ucNoCollision… */
    ubiU8 ucPad43;
    HIE_tdstSuperObject *a_hColliderActors[2]; /* +0x44 */
    MTH3D_tdstVector a_stColliderVectors[2];  /* +0x4c */
    MTH_tdxReal a_xColliderReals[2];          /* +0x64 */
    ubiU8 ucColliderType;                     /* +0x6c */
    ubiU8 ucColliderPriority;                 /* +0x6d */
    ubiU8 a2_ucUnused[2];                     /* +0x6e */
} tdstCollSet;
R3_CHECK_OFFSET(tdstCollSet, ucCollisionFlag, 0x42);
R3_CHECK_OFFSET(tdstCollSet, a_stColliderVectors, 0x4c);
R3_CHECK_OFFSET(tdstCollSet, ucColliderPriority, 0x6d);

#define C_lNbColliders 2

/* Bits de tdstCollSet.ucCollisionFlag : le personnage ne collisionne pas avec… */
#define C_ucNoCollisionWithMap 0x01
#define C_ucNoCollisionWithProjectile 0x02
#define C_ucNoCollisionWithSecondaryCharacter 0x04
#define C_ucNoCollisionWithMainCharacter 0x08
#define C_ucForceCollisionWhenNotMoving 0x10   /* (supposé, d'après fn_bGetCharacterForceCollisionWhenNotMoving) */
#define C_ucNoCollisionWithOtherSectors 0x20
#define C_ucNoCollisionZdeWithProjectile 0x40

/* Types de zone (paramètre ucType, comme C_ucType_Zdd… de src/cs/cs.h) */
#define C_ucType_Zdd 0
#define C_ucType_Zdm 1
#define C_ucType_Zde 2
#define C_ucType_Zdr 3

/* Chemin d'un personnage (template struct_tdstMSWay_) */
typedef struct tdstMSWay {
    WP_tdstGraph *m_hPath;                    /* +0x00 */
    ubiS32 m_lIndex;                          /* +0x04 point courant */
    char m_bIsCircular;                       /* +0x08 */
} tdstMSWay;

/* Lumière d'un personnage (template struct_tdstMSLight_) */
typedef struct tdstMSLight {
    ubiU8 bLocalLight;                        /* +0x00 */
    ubiU8 bOnlyLocalLight;                    /* +0x01 */
    ubiU8 bGiroPhare;                         /* +0x02 gyrophare */
    ubiU8 bPulsing;                           /* +0x03 */
    MTH3D_tdstVector stOffsetVect;            /* +0x04 */
    MTH3D_tdstVector stAngle;                 /* +0x10 */
    MTH_tdxReal xStepGiro;                    /* +0x1c */
    MTH_tdxReal xStepPulse;                   /* +0x20 */
    MTH_tdxReal xMaxRangePulse;               /* +0x24 */
    MTH_tdxReal xGiroAngle;                   /* +0x28 */
    GLI_tdstLight *p_stLight;                 /* +0x2c */
    void *p_stVisuLight;                      /* +0x30 */
    SECT_tdstListOfDNMLights *hLightInSector; /* +0x34 maillon dans la liste des lumières du secteur */
    ubiU8 ucNbRLIUse;                         /* +0x38 */
    ubiU8 ucFirstRLI;                         /* +0x39 */
    ubiU8 ucSecondRLI;                        /* +0x3a */
    ubiU8 ucPad3b;
    MTH_tdxReal xBlendPercent;                /* +0x3c */
} tdstMSLight;
R3_CHECK_OFFSET(tdstMSLight, p_stLight, 0x2c);
R3_CHECK_OFFSET(tdstMSLight, xBlendPercent, 0x3c);

/* Son d'un personnage (template struct_tdstMSSound_) */
typedef struct tdstMSSound {
    ubiS32 lSaturationDistance;               /* +0x00 (RollOffParam) */
    ubiS32 lBackGroundDistance;               /* +0x04 */
    ubiS32 lUnknown08;                        /* +0x08 */
    HIE_tdstSuperObject *hMechaCharacter;     /* +0x0c */
} tdstMSSound;

/* Micro d'un personnage (template struct_tdstMicro_) */
typedef struct tdstMicro {
    MAT_tdstTransformation *hMicroMatrix;     /* +0x00 */
    ubiU8 bIsActive;                          /* +0x04 */
} tdstMicro;

/* Informations de secteur (template struct_tdstSectInfo_ ; doublon de GAM_tdstSectInfo de src/gam) */
typedef struct tdstSectInfo {
    HIE_tdstSuperObject *hCurrentSector;      /* +0x00 */
    SECT_tdstListOfSOCharacters *hNodeInSector; /* +0x04 maillon dans la liste des personnages du secteur */
    MTH3D_tdstVector stPreviousPosition;      /* +0x08 */
    HIE_tdstSuperObject *hSectorSynchroCharacter; /* +0x14 */
} tdstSectInfo;

struct tdstEngineObject {
    tdst3dData *h_3dData;                     /* +0x00 */
    tdstStandardGame *h_StandardGame;         /* +0x04 */
    tdstDynam *h_Dynam;                       /* +0x08 */
    void *h_Brain;                            /* +0x0c */
    void *h_Cineinfo;                         /* +0x10 */
    tdstCollSet *h_CollSet;                   /* +0x14 */
    tdstMSWay *h_MSWay;                       /* +0x18 */
    tdstMSLight *h_MSLight;                   /* +0x1c */
    tdstSectInfo *h_SectInfo;                 /* +0x20 */
    tdstMicro *h_Micro;                       /* +0x24 */
    tdstMSSound *h_MSSound;                   /* +0x28 */
};
R3_CHECK_OFFSET(tdstEngineObject, h_MSSound, 0x28);

/* Objet moteur d'un super-objet personnage */
#define M_hEngineObject(hSO) ((tdstEngineObject *)(hSO)->hLinkedObject)
#define M_hStdGame(hSO) (M_hEngineObject(hSO)->h_StandardGame)

/* État d'animation (template tdstState décalé de 8 d'après le code ; vue partielle) */
struct tdstState {
    tdstState *hNextBrother;                  /* +0x00 */
    struct tdstAnim3d *p_stAnim;              /* +0x04 */
    void *hFirstTransition;                   /* +0x08 transitions (maillon : suivant, état cible…) */
    ubiU8 aUnknown0c[0x14 - 0x0c];
    void *hFirstProhibited;                   /* +0x14 états interdits (maillon : suivant, état) */
    ubiU8 aUnknown18[0x1c - 0x18];
    ubiS32 lNbProhibited;                     /* +0x1c */
    tdstState *h_NextState;                   /* +0x20 */
    void *h_LinkedMechanicsIdCard;            /* +0x24 */
    ubiU8 aUnknown28[0x30 - 0x28];
    ubiU8 ucRepeatAnimation;                  /* +0x30 */
    signed char scSpeedAnim;                  /* +0x31 */
    ubiU8 ucTransitionStatusFlag;             /* +0x32 */
    ubiU8 ucCustomBits;                       /* +0x33 */
};
R3_CHECK_OFFSET(tdstState, h_NextState, 0x20);
R3_CHECK_OFFSET(tdstState, ucCustomBits, 0x33);

/* Transition d'un état (vue partielle) */
typedef struct tdstTransition {
    ubiU8 aUnknown00[0x0c];
    ubiU8 ucLinkingType;                      /* +0x0c */
} tdstTransition;

/* Famille (template tdstFamily décalé, vue partielle) */
typedef struct tdstFamilyList {
    ubiU8 aUnknown00[0x10];
    tdstState *hFirstState;                   /* +0x10 états de la famille */
    void *hLastState;                         /* +0x14 */
    ubiS32 lNbStates;                         /* +0x18 */
    ubiU8 aUnknown1c[0x2c - 0x1c];
    void *hFirstObjectsTable;                 /* +0x2c liste des tables d'objets (chaînage à +0) */
    ubiU8 aUnknown30[0x38 - 0x30];
    void *hBoundingVolume;                    /* +0x38 */
    ubiU8 aUnknown3c[0x4f - 0x3c];
    ubiU8 ucProperties;                       /* +0x4f */
} tdstFamilyList;
R3_CHECK_OFFSET(tdstFamilyList, ucProperties, 0x4f);

/* ======================================================================================================
 * Persos « toujours actifs » et objets « always » — à déplacer dans src/gam
 * ====================================================================================================== */

/* Maillon de la liste des persos toujours actifs (template tdstAlwaysActiveCharacter) */
typedef struct tdstAlwaysActiveCharacter {
    struct tdstAlwaysActiveCharacter *hNextBrother; /* +0x00 */
    void *hPrevBrother;                       /* +0x04 */
    void *hFather;                            /* +0x08 */
    HIE_tdstSuperObject *hAlwActSuperObject;  /* +0x0c */
    ubiU8 bDynamicAlwaysActive;               /* +0x10 */
} tdstAlwaysActiveCharacter;

/* Maillon de la liste des modèles « always » (template tdstAlwaysModelList) */
typedef struct tdstAlwaysModelList {
    struct tdstAlwaysModelList *hNextBrother; /* +0x00 */
    void *hPrevBrother;                       /* +0x04 */
    void *hFather;                            /* +0x08 */
    ubiS32 otObjectModelType;                 /* +0x0c */
    tdstEngineObject *p_stAlwaysObject;       /* +0x10 objet moteur du modèle */
} tdstAlwaysModelList;

/* Table des objets « always » (template tdstAlways) — doublon de GAM_tdstAlways (src/gam) */
typedef struct tdstAlways {
    ubiU32 ulMaxNumberOfAlways;               /* +0x00 nombre d'emplacements */
    tdstAlwaysModelList *hFirstElement;       /* +0x04 modèles */
    void *hLastElement;                       /* +0x08 */
    ubiS32 lNumberOfElements;                 /* +0x0c */
    HIE_tdstSuperObject *d_stAlwaysSuperObject; /* +0x10 super-objets des emplacements (hLinkedObject nul : libre) */
    void *d_stAlwaysEngineObjectInit;         /* +0x14 */
    HIE_tdstSuperObject **d_hAlwaysGenerator; /* +0x18 générateur de chaque emplacement (nul : libre) */
} tdstAlways;

#define C_lAlwaysPersonalTypeBase 0x10000     /* otObjectPersonalType d'un objet « always » : base + indice */

/* ======================================================================================================
 * Animations 3D (tables chargées par PLA/PLD ; vues d'après le code)
 * ====================================================================================================== */

/* Animation 3D (vue partielle) */
typedef struct tdstAnim3d {
    ubiU16 uwNumberOfFrames;                  /* +0x00 */
    ubiU8 aUnknown02[0x08 - 0x02];
    void *p_vEvents;                          /* +0x08 libéré avec une animation intermédiaire (supposé) */
    ubiU16 uwA3dIndex;                        /* +0x0c indice dans la table A3D (ou des transitions) */
    ubiU8 ucNbEvents;                         /* +0x0e */
    ubiU8 bIsInterAnim;                       /* +0x0f animation intermédiaire */
} tdstAnim3d;
R3_CHECK_OFFSET(tdstAnim3d, bIsInterAnim, 0x0f);

/* Entrée de la table A3D (60 octets ; vue partielle) */
typedef struct tdstA3dGeneral {
    ubiU8 aUnknown00[0x1c];
    ubiU16 uwStartFrame;                      /* +0x1c première trame (supposé) */
    ubiU8 aUnknown1e[0x34 - 0x1e];
    ubiU16 uwFirstFrame;                      /* +0x34 indice de la première trame dans A3D_g_p_stFrames */
    ubiU8 aUnknown36[0x3c - 0x36];
} tdstA3dGeneral;
R3_CHECK_OFFSET(tdstA3dGeneral, uwFirstFrame, 0x34);
_Static_assert(sizeof(tdstA3dGeneral) == 60, "tdstA3dGeneral");

/* Entrée de la table des animations intermédiaires (16 octets ; vue partielle) */
typedef struct tdstA3dTransition {
    ubiU8 aUnknown00[6];
    ubiU16 uwFrameInNextAnim;                 /* +0x06 */
    ubiU8 aUnknown08[8];
} tdstA3dTransition;
_Static_assert(sizeof(tdstA3dTransition) == 16, "tdstA3dTransition");

/* Trame d'une animation (14 octets) */
typedef struct tdstA3dFrame {
    ubiU16 uwAngularSpeed;                    /* +0x00 quaternion de vitesse angulaire (0xFFFF : aucun) */
    ubiU16 uwLinearSpeed;                     /* +0x02 vecteur de vitesse linéaire (0xFFFF : aucun) */
    ubiU16 uwNbHierarchies;                   /* +0x04 couples de la hiérarchie */
    ubiU16 uwFirstHierarchy;                  /* +0x06 */
    ubiU8 aUnknown08[6];
} tdstA3dFrame;
_Static_assert(sizeof(tdstA3dFrame) == 14, "tdstA3dFrame");

typedef struct tdstA3dHierarchy {
    ubiU16 uwChild;
    ubiU16 uwFather;
} tdstA3dHierarchy;

typedef struct tdstA3dQuaternion {
    ubiS16 a_wValues[4];
} tdstA3dQuaternion;

/* ======================================================================================================
 * Divers
 * ====================================================================================================== */

/* Liste des éléments de morphing d'un canal (ancre LST2 ; maillons vus partiellement) */
typedef struct tdstMorphElement {
    struct tdstMorphElement *hNextBrother;    /* +0x00 */
    ubiU8 aUnknown04[0x0c - 0x04];
    ubiU16 uwChannel;                         /* +0x0c canal (liste triée par canal croissant) */
    ubiS16 wIndex;                            /* +0x0e */
} tdstMorphElement;

typedef struct tdstMorphList {
    tdstMorphElement *hFirstElement;
    tdstMorphElement *hLastElement;
    ubiS32 lNumberOfElements;
} tdstMorphList;

typedef void *(*tdfnDynamicFunction)(void *p_stDynamics, HIE_tdstSuperObject *hSO, void *p_stParsingDatas,
                                     void *p_vParam, MTH_tdxReal xParam);

/* Entrée d'une liste d'activation (12 octets) */
typedef struct tdstCsaNode {
    struct tdstCsaNode *hNextBrother;         /* +0x00 */
    tdstZoneSet *hZoneSet;                    /* +0x04 zones actives dans cet état */
    ubiU16 uwState;                           /* +0x08 numéro de l'état */
} tdstCsaNode;

/* Liste d'activation (tdstCsaList) */
typedef struct tdstCsaList {
    tdstCsaNode *hFirstElement;               /* +0x00 */
    tdstCsaNode *hLastElement;                /* +0x04 */
    ubiS32 lNumberOfElements;                 /* +0x08 */
} tdstCsaList;

/* Liens d'un super-objet plate-forme (tdstSuperObjectLinks, voir src/gam/gam.h) */
typedef struct tdstSOLinks {
    HIE_tdstSuperObject *h_SPORef;            /* +0x00 */
    MAT_tdstTransformation stPOS_SPO_Init;    /* +0x04 position initiale de la plate-forme */
    ubiU32 ulNbLinkedObjects;                 /* +0x58 */
    ubiU32 ulNbLinksAllocated;                /* +0x5c */
    void **d_hLinkedObj;                      /* +0x60 */
    ubiS32 *d_eTypeOfLinkedObj;               /* +0x64 */
    MAT_tdstTransformation *d_stPOS_InitOfLinkedObj; /* +0x68 */
} tdstSOLinks;
R3_CHECK_OFFSET(tdstSOLinks, ulNbLinkedObjects, 0x58);
R3_CHECK_OFFSET(tdstSOLinks, d_stPOS_InitOfLinkedObj, 0x68);

/* Description d'un événement (vue d'après le code ; voir aussi GAM_tdstEventDescription de src/gam) */
typedef struct tdstEventDesc {
    ubiS32 lValue;                            /* +0x00 référence du son / numéro d'événement utilisateur */
    ubiU8 ucTypeOfEvent;                      /* +0x04 */
    ubiU8 ucSoundType;                        /* +0x05 */
    ubiU8 ucFirstCall;                        /* +0x06 0xFF : joué aussi à la désinitialisation (supposé) */
    ubiU8 ucPeriod;                           /* +0x07 valeur rechargée dans le compteur après lecture */
    ubiS32 lSoundParam;                       /* +0x08 */
} tdstEventDesc;

/* Événement d'une animation (12 octets) */
typedef struct tdstAnimEvent {
    tdstEventDesc *p_stDescription;           /* +0x00 */
    ubiU8 aUnknown04[2];
    ubiU16 uwFrame;                           /* +0x06 trame de l'événement */
    ubiU16 uwChannel;                         /* +0x08 */
    ubiU16 bHasChannel;                       /* +0x0a */
} tdstAnimEvent;
_Static_assert(sizeof(tdstAnimEvent) == 12, "tdstAnimEvent");

/* Sous-animation en cours (vue partielle) */
typedef struct tdstSubAnimView {
    ubiU8 aUnknown00[4];
    tdstAnim3d *p_stAnim;                     /* +0x04 */
} tdstSubAnimView;

typedef struct tdstSubAnimInUse {
    ubiU8 aUnknown00[0x0c];
    tdstSubAnimView *p_stSubAnim;             /* +0x0c */
    ubiU8 *d_ucEventCounters;                 /* +0x10 */
    ubiU8 aUnknown14[0x20 - 0x14];
    MTH_tdxReal xCurrentFrame;                /* +0x20 */
    ubiU8 ucNextEvent;                        /* +0x24 */
} tdstSubAnimInUse;
R3_CHECK_OFFSET(tdstSubAnimInUse, ucNextEvent, 0x24);

/* ======================================================================================================
 * Structure moteur (g_stEngineStructure) : vue des champs lus ici — à déplacer dans src/gam
 * ====================================================================================================== */
#define C_lLevelNameLength 30

#define C_lNbEngineClockCounters 15

typedef struct tdstEngineStructure {
    ubiU8 eEngineMode;                        /* +0x000 */
    char szLevelName[C_lLevelNameLength];     /* +0x001 */
    char szNextLevelName[C_lLevelNameLength]; /* +0x01f */
    char szFirstLevelName[C_lLevelNameLength]; /* +0x03d */
    ubiU8 bNoInputRead;                       /* +0x05b non nul : fn_vEngineReadInput ne lit rien (supposé) */
    ubiU8 ucUnknown05c;                       /* +0x05c 255 à l'initialisation */
    ubiU8 aUnknown05d[0x60 - 0x5d];
    ubiU32 ulDisplayFlags;                    /* +0x060 drapeaux d'affichage (fn_vSetDisplayFlag) */
    ubiS32 lUnknown064;                       /* +0x064 mis à 1 au démarrage de l'horloge */
    ubiS16 wEngineTimer;                      /* +0x068 chronomètre du moteur (TMR) */
    ubiU8 aUnknown06a[2];
    ubiU32 ulCurrentTime;                     /* +0x06c heure du moteur en ms (supposé) */
    ubiU8 aUnknown070[4];
    ubiS32 lUnknown074;                       /* +0x074 mis à 1 au démarrage de l'horloge */
    ubiU32 a_ulClockCounters[C_lNbEngineClockCounters]; /* +0x078 remis à zéro au démarrage de l'horloge */
    ubiU32 ulUsefulDT;                        /* +0x0b4 */
    ubiU32 ulSavedTime;                       /* +0x0b8 heure mise de côté pendant la pause */
    MTH_tdxReal xFrameLength;                 /* +0x0bc durée d'une trame en s (supposé) */
    _stTimerCount stLastCount;                /* +0x0c0 compteur au dernier démarrage */
    _stTimerCount stSavedCount;               /* +0x0c8 compteur mis de côté pendant la pause */
    ubiU32 ulTicksPerMilliSecond;             /* +0x0d0 */
    ubiU8 ucNumberOfPlayers;                  /* +0x0d4 joueurs en multi-écran */
    ubiU8 ucNumberOfColumns;                  /* +0x0d5 */
    ubiU8 ucUnknown0d6;                       /* +0x0d6 */
    ubiU8 ucPad0d7;
    HIE_tdstSuperObject *a_hMainPlayer[4];    /* +0x0d8 joueur de chaque fenêtre */
    ubiS16 swDisplayDevice;                   /* +0x0e8 périphérique d'affichage */
    ubiS16 a_swViewport[5];                   /* +0x0ea fenêtres de rendu du jeu */
    ubiU8 aUnknown0f4[0x324 - 0xf4];          /* +0x0f4 attributs des fenêtres (GAM_tdstViewportAttributes[5]) */
    struct GLI_tdstCamera *a_hViewportCamera[4]; /* +0x324 caméra de chaque fenêtre (supposé) */
    ubiU8 aUnknown334[0x5dc - 0x334];
    struct tdstCameraNode *hFirstCameraNode;  /* +0x5dc caméras du niveau (ancre : premier, dernier, nombre) */
    void *hLastCameraNode;                    /* +0x5e0 */
    ubiS32 lNbCameraNodes;                    /* +0x5e4 */
    void *hDrawSemaphore;                     /* +0x5e8 */
    struct tdstFamilyList *hFirstFamily;      /* +0x5ec familles chargées */
    ubiU8 aUnknown5f0[0x5f8 - 0x5f0];
    tdstAlwaysActiveCharacter *hFirstAlwaysActiveCharacter; /* +0x5f8 persos toujours actifs (ancre) */
    void *hLastAlwaysActiveCharacter;         /* +0x5fc */
    ubiS32 lNbAlwaysActiveCharacters;         /* +0x600 */
    void *a_pvList604[3];                     /* +0x604 ancre d'une liste (rôle inconnu) */
    ubiU8 aUnknown610[0x620 - 0x610];
    MAT_tdstTransformation stMatrix620;       /* +0x620 remise à l'identité à la mort du joueur */
    MAT_tdstTransformation stMatrix674;       /* +0x674 idem */
    ubiS32 lSubMapNumber;                     /* +0x6c8 */
    ubiU8 bEngineIsInPaused;                  /* +0x6cc */
    ubiU8 aUnknown6cd[0x1b36 - 0x6cd];
    ubiU8 a_ucUnknown1b36[3];                 /* +0x1b36 remis à 0 à l'initialisation */
    ubiU8 aUnknown1b39[0x1b3c - 0x1b39];
    ubiU8 bEngineFrozen;                      /* +0x1b3c */
    ubiU8 ucUnknown1b3d;                      /* +0x1b3d remis à 0 à la mort du joueur */
} tdstEngineStructure;
R3_CHECK_OFFSET(tdstEngineStructure, szNextLevelName, 0x1f);
R3_CHECK_OFFSET(tdstEngineStructure, szFirstLevelName, 0x3d);
R3_CHECK_OFFSET(tdstEngineStructure, ulDisplayFlags, 0x60);
R3_CHECK_OFFSET(tdstEngineStructure, wEngineTimer, 0x68);
R3_CHECK_OFFSET(tdstEngineStructure, a_ulClockCounters, 0x78);
R3_CHECK_OFFSET(tdstEngineStructure, ulUsefulDT, 0xb4);
R3_CHECK_OFFSET(tdstEngineStructure, ulTicksPerMilliSecond, 0xd0);
R3_CHECK_OFFSET(tdstEngineStructure, a_hMainPlayer, 0xd8);
R3_CHECK_OFFSET(tdstEngineStructure, swDisplayDevice, 0xe8);
R3_CHECK_OFFSET(tdstEngineStructure, a_hViewportCamera, 0x324);
R3_CHECK_OFFSET(tdstEngineStructure, hFirstCameraNode, 0x5dc);
R3_CHECK_OFFSET(tdstEngineStructure, a_pvList604, 0x604);
R3_CHECK_OFFSET(tdstEngineStructure, stMatrix620, 0x620);
R3_CHECK_OFFSET(tdstEngineStructure, a_ucUnknown1b36, 0x1b36);
R3_CHECK_OFFSET(tdstEngineStructure, hFirstAlwaysActiveCharacter, 0x5f8);
R3_CHECK_OFFSET(tdstEngineStructure, lSubMapNumber, 0x6c8);
R3_CHECK_OFFSET(tdstEngineStructure, bEngineFrozen, 0x1b3c);

extern tdstEngineStructure GAM_g_stEngineStructure;
extern tdstAlways GAM_g_stAlways;

/* ======================================================================================================
 * Fonctions d'autres modules (recompilées ou non)
 * ====================================================================================================== */
ubiS16 GLI_xGetLightState(GLI_tdstLight *p_stLight, ubiS32 *p_lOnOff);
void GLI_xSetLightState(GLI_tdstLight *p_stLight, ubiS32 lOnOff);
void GLI_vSetLightType(GLI_tdstLight *p_stLight, ubiU16 uwType);
void GLI_vSetLightNearFar(GLI_tdstLight *p_stLight, MTH_tdxReal xNear, MTH_tdxReal xFar);
void SND_fn_vResetLastMarker(void);
void Erm_fn_ClearLastError(ubiU32 ulChannel);
extern ubiU8 CAM_g_ucErmModuleId;
void VIG_fn_vFreeVignette(void);
void VIG_fn_vLoadVignetteInStructure(char *p_szName);
void TXT_fn_vLoadInit(void);
void AGO_vInit(void);
HIE_tdstSuperObject *fn_h_SectInfoGetCurrentSector(void *hSectInfo);
void *CS_fn_hGetZdxList(ubiU8 ucType, HIE_tdstSuperObject *hCharacter); /* tdstZdxList* */
ubiU32 CS_fn_ulGetPrivilegedActivationZoneInCollSet(ubiU8 ucType, tdstCollSet *p_stCollSet);
ubiU32 CS_fn_eGetPrivilegedActivationZone(ubiU8 ucType, tdstCollSet *p_stCollSet, ubiS16 wZone);
void *PO_fn_hGetCollideSet(void *hPO);
COL_tdstCollideObject *PCS_fn_hGetZdeGeoObjOfPhysicalCollSet(void *p_stPCS);
COL_tdstCollideObject *PCS_fn_hGetZddGeoObjOfPhysicalCollSet(void *p_stPCS);
ubiU8 GMT_fn_xMultipleTestCollideIdentifierFromGameMaterial(GMT_tdstGameMaterial *hMaterial, ubiU16 uwType);
void COL_vGetGameMaterialOfIndexedTriangles(COL_tdstCollideObject *p_stObj, ubiS16 xElem,
                                            GMT_tdstGameMaterial **p_hMaterial);
ubiS32 COL_lGetIndexedSphereNbSpheres(COL_tdstCollideObject *p_stObj, ubiS16 xElem);
GMT_tdstGameMaterial *COL_hGetGameMaterialOfIndexedSphere(COL_tdstCollideObject *p_stObj, ubiS16 xElem,
                                                          ubiS16 xIndex);
GMT_tdstGameMaterial *COL_hGetGameMaterialOfIndexedAlignedBox(COL_tdstCollideObject *p_stObj, ubiS16 xElem,
                                                              ubiS16 xIndex);
COL_tdstCollideObject *ZDX_fn_hGetGeoObjOfTypeAndMatrixFromZdxInfos(HIE_tdstSuperObject *hCharacter, ubiU8 ucType,
                                                                    ubiU8 ucZdxIndex, ubiU8 ucParam,
                                                                    MAT_tdstTransformation **p_hMatrix);

/* Fonctions de ce lot pas (encore) écrites */
void fn_vDestructAllFatherSonLinks(void);
void fn_vKillAllAlways(void);
HIE_tdstSuperObject *fn_p_stAllocateAlways(ubiS32 lModel, HIE_tdstSuperObject *hFather,
                                           HIE_tdstSuperObject *hGenerator, ubiU16 uwAction,
                                           MAT_tdstTransformation *p_stMatrix);
COL_tdstCollideObject *fn_hMakeOneObjectFromManyOthers(ubiU8 ucType, HIE_tdstSuperObject *hCharacter,
                                                       COL_tdstCollideObject *p_stObject);
ubiU8 fn_bObjectTypeAnimationLink(ubiS32 lParam1, ubiS32 lParam2);
void fn_vAddMicro(tdstEngineObject *p_stObject);
void fn_vDeleteMicro(tdstEngineObject *p_stObject);

/* ======================================================================================================
 * Contrôles communs des fonctions d'allocation, d'initialisation, de désinitialisation et de libération des
 * blocs de l'objet moteur : erreur 14 sans objet moteur, 15 sans bloc, 13 si le bloc existe déjà à l'allocation
 * ====================================================================================================== */
#define C_uwErmCallerEngineObject 48
#define C_uwErmErrorAlreadyAllocated 13       /* (supposé) */
#define C_uwErmErrorNoEngineObject 14         /* (supposé) */
#define C_uwErmErrorNoBlock 15                /* (supposé) */

/* Erreur du gestionnaire Erm, précédée de l'effacement de la dernière erreur */
static inline void fn_vEngineObjectError(ubiU16 uwError)
{
    Erm_fn_ClearLastError(0);
    Erm_fn_v_UpdateLastError(C_uwErmCallerEngineObject, CAM_g_ucErmModuleId, 0, uwError, -1, 255, 255, NULL);
}

/* Contrôles communs : objet moteur présent, bloc présent (ou absent pour une allocation) */
static inline void fn_vCheckBlock(tdstEngineObject *p_stObject, void *const *p_hBlock)
{
    if (p_stObject == NULL)
        fn_vEngineObjectError(C_uwErmErrorNoEngineObject);
    if (*p_hBlock == NULL)
        fn_vEngineObjectError(C_uwErmErrorNoBlock);
}

static inline void fn_vCheckBlockForAlloc(tdstEngineObject *p_stObject, void *const *p_hBlock)
{
    if (p_stObject == NULL)
        fn_vEngineObjectError(C_uwErmErrorNoEngineObject);
    if (*p_hBlock != NULL)
        fn_vEngineObjectError(C_uwErmErrorAlreadyAllocated);
}

/* ======================================================================================================
 * Fonctions de ce module (liste régénérée d'après les définitions)
 * ====================================================================================================== */
/* <prototypes> */
ubiS32 fn_bHadToCorrectActivationList(tdstCsaList *hList, ubiS32 lNbStates);
void fn_vCorrectAllActivationLists(tdstEngineObject *p_stObject);
void fn_vUpdateCurrentActivationForCharacter(HIE_tdstSuperObject *hCharacter);
tdstAlwaysActiveCharacter *fn_hGetFirstAlwaysActiveCharNode(void);
tdstAlwaysActiveCharacter *fn_hGetNextAlwaysActiveCharNode(tdstAlwaysActiveCharacter *hNode, ubiU8 bOnlyDynamic);
ubiU8 fn_bGetIfCharacterIsInAlwaysActiveCharacterList(HIE_tdstSuperObject *hCharacter);
ubiU8 fn_bGetIfCharacterIsInAlwaysActiveCharacterListAndDynamicallyActived(HIE_tdstSuperObject *hCharacter);
void fn_vChangeDynamicAlwaysActiveState(HIE_tdstSuperObject *hCharacter, ubiU8 bActive);
void fn_vReInitAllMiscFlagForAlwaysActiveState(void);
void fn_vReInitAllDynamicAlwaysActiveState(void);
ubiU8 fn_ucIsAnAlwaysObject(tdstEngineObject *p_stObject);
ubiU8 fn_ucIsAnAlwaysModel(tdstEngineObject *p_stObject);
ubiU8 fn_ucIsAlwaysGeneratedByMe(HIE_tdstSuperObject *hAlways, HIE_tdstSuperObject *hGenerator);
ubiU32 fn_ulGetNumberOfAlwaysBelongingToMe(HIE_tdstSuperObject *hGenerator);
void fn_vClearUnusedAlwaysInDemoMode(void);
void fn_vKillAllAlwaysInNonActiveSectors(void);
void fn_vInitAlwaysModel(ubiU32 eObjectInit);
void fn_vKillAllAlwaysModel(void);
void fn_vKillAlwaysByPersonalType(ubiS32 lPersonalType);
void fn_vLastDesinitAlwaysStructure(void);
HIE_tdstSuperObject *fn_p_stDemoAllocateAlways(ubiS32 lModel, HIE_tdstSuperObject *hFather, HIE_tdstSuperObject *hGenerator, ubiU16 uwAction, MAT_tdstTransformation *p_stMatrix, ubiS16 wDemoIndex);
tdstA3dGeneral *fn_p_GetA3dGENERAL(ubiU16 uwIndex, ubiU32 ulUnused);
tdstA3dTransition *fn_p_GetA3dGENERALForTransitions(ubiU16 uwIndex);
tdstA3dTransition *fn_p_stFindFreeMergeA3dGeneral(ubiU16 *p_uwIndex);
void fn_vReleaseMergeA3dGeneral(ubiU16 uwIndex);
ubiU16 fn_uwGetFrameInNextAnimForIntermAnim(tdstAnim3d *p_stAnim);
void fn_vDeleteIntermediateAnimation(tdstAnim3d *p_stAnim);
void fn_vSetStackSize(ubiU32 ulBank, ubiU16 uwSlot, ubiU32 ulSize);
void fn_v_InitInterpol(void);
tdstA3dHierarchy *fn_p_stGetHierarchy(tdstAnim3d *p_stAnim, ubiU16 uwFrame, ubiU32 *p_ulNb);
MTH3D_tdstMatrix *fn_p_stGetAngularSpeedMatrix(tdstAnim3d *p_stAnim, ubiU16 uwFrame, MTH3D_tdstMatrix *p_stMatrix);
MTH3D_tdstVector *fn_p_stGetLinearSpeedVector(tdstAnim3d *p_stAnim, ubiU16 uwFrame);
void fn_v_ExpandQuat(MTH_tdxReal *p_xQuat, ubiS16 *p_wCompressed);
void fn_v_QuatToMatrix(MTH_tdxReal (*a_xMatrix)[3], MTH_tdxReal *p_xQuat);
MTH_tdxReal fn_xRModulus(MTH_tdxReal xValue, MTH_tdxReal xModulus);
void fn_vClearPlayanimTempGeometricObjects(void);
void fn_vPutBackOldGeometricObjects(void);
void fn_vTakeControlOfLipChannel(tdstEngineObject *p_stObject, ubiU16 uwChannel);
void fn_vLooseControlOfLipChannel(tdstEngineObject *p_stObject, ubiU16 uwChannel);
void fn_vStdGameAlloc(tdstEngineObject *p_stObject);
void fn_vStdGameDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vStdGameFree(tdstEngineObject *p_stObject);
void fn_vCollSetAlloc(tdstEngineObject *p_stObject);
void fn_vCollSetInit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vCollSetDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vCollSetFree(tdstEngineObject *p_stObject);
void fn_v_DynamicAlloc(tdstDynam *p_stDynam, ubiS32 eDynamicSize, ubiU8 bReport, ubiU8 bAlways);
void fn_vDynamAlloc(tdstEngineObject *p_stObject);
void fn_vDynamDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vDynamFree(tdstEngineObject *p_stObject);
void fn_vSectInfoAlloc(tdstEngineObject *p_stObject);
void fn_vSectInfoDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vSectInfoInitForSingleCharacter(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stPosition);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithMap(tdstCollSet *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithProjectile(tdstCollSet *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithSecondaryCharacter(tdstCollSet *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithMainCharacter(tdstCollSet *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithOtherSectors(tdstCollSet *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionZdeWithProjectile(tdstCollSet *p_stCollSet);
void fn_vCollSetSetCharacterNoCollisionWithMap(tdstCollSet *p_stCollSet, ubiU8 bNoCollision);
void fn_vCollSetSetCharacterNoCollisionWithSecondaryCharacter(tdstCollSet *p_stCollSet, ubiU8 bNoCollision);
void fn_vCollSetSetCharacterNoCollisionWithMainCharacter(tdstCollSet *p_stCollSet, ubiU8 bNoCollision);
void fn_vCollSetSetCharacterNoCollisionWithOtherSectors(tdstCollSet *p_stCollSet, ubiU8 bNoCollision);
void fn_vCollSetSetCharacterNoCollisionWithProjectile(tdstCollSet *p_stCollSet, ubiU8 bNoCollision);
void fn_vCollSetSetCharacterNoCollisionZdeWithProjectile(tdstCollSet *p_stCollSet, ubiU8 bNoCollision);
ubiU8 fn_bGetCharacterForceCollisionWhenNotMoving(HIE_tdstSuperObject *hCharacter);
ubiU8 fn_ucCollSetGetCollComputeFrequency(tdstCollSet *p_stCollSet);
ubiU8 fn_ucCollSetGetCollComputeFrequencySO(HIE_tdstSuperObject *hCharacter);
void fn_vCollSetSetCollComputeFrequency(tdstCollSet *p_stCollSet, ubiU8 ucFrequency);
ubiU8 fn_ucCollSetGetColliderPriority(tdstCollSet *p_stCollSet);
void fn_vCollSetSetColliderPriority(tdstCollSet *p_stCollSet, ubiU8 ucPriority);
ubiU8 fn_ucCollSetGetColliderType(tdstCollSet *p_stCollSet);
void fn_vCollSetSetColliderType(tdstCollSet *p_stCollSet, ubiU8 ucType);
HIE_tdstSuperObject *fn_stCollSetGetColliderActor(tdstCollSet *p_stCollSet, ubiS16 wIndex);
MTH3D_tdstVector fn_stCollSetGetColliderVector(tdstCollSet *p_stCollSet, ubiS16 wIndex);
MTH_tdxReal fn_xCollSetGetColliderReal(tdstCollSet *p_stCollSet, ubiS16 wIndex);
void fn_vCollSetSetColliderActor(tdstCollSet *p_stCollSet, ubiS16 wIndex, HIE_tdstSuperObject *hActor);
void fn_vCollSetSetColliderVector(tdstCollSet *p_stCollSet, ubiS16 wIndex, MTH3D_tdstVector *p_stVector);
void fn_vCollSetSetColliderReal(tdstCollSet *p_stCollSet, ubiS16 wIndex, MTH_tdxReal xValue);
tdstZoneSet *fn_hGetCurrentZoneSetOfType(ubiU8 ucType, tdstCollSet *p_stCollSet);
void fn_vSetCurrentZoneSetOfType(ubiU8 ucType, tdstCollSet *p_stCollSet, tdstZoneSet *hZoneSet);
tdstCollSet *fn_h_CollSetRealAlloc(void);
ubiU8 fn_eGetEngineMode(void);
void fn_vChangeEngineMode(ubiU8 eMode);
ubiU8 fn_bIsEngineInPause(void);
ubiU8 EngineIsFrozen(void);
void fn_vSetEngineInPaused(void);
void fn_vResetEngineFromPaused(void);
void fn_vSnifThePlayerIsDead(void);
void fn_vInitEngineStruct(void);
void fn_vFirstInitEngineClock(void);
void fn_vInitFrameLenght(void);
void fn_vStopEngineClock(void);
void fn_vStartEngineClock(void);
void fn_vSaveEngineClock(void);
void fn_vLoadEngineClock(void);
void fn_vEngineReadInput(void);
void fnIncDeltaTime(void);
HIE_tdstSuperObject *fn_hGetDebugCamera(int iNb);
char *fn_p_szGetLevelName(void);
char *fn_p_szGetNextLevelName(void);
char *fn_p_szGetFirstLevelName(void);
ubiU8 fn_bIsNextLevelNameValid(void);
void fn_vFreeNextLevelName(void);
ubiS32 fn_lGetSubMapNumber(void);
ubiU8 fn_bIsLoadInProgress(void);
void fn_vSetLoadIsInProgress(ubiU8 bInProgress);
ubiU8 fn_bIsTransitionInProgress(void);
ubiU8 fn_bIsTransitionRunning(void);
void fn_vStopTransition(void);
void fn_vSetDoTransition(ubiU8 bDo);
ubiU8 fn_bDoTransition(void);
void fn_vSetLevelHadTransitionMemory(ubiU8 bHad);
ubiU8 fn_bLevelHadTransitionMemory(void);
void fn_vSetLevelHasTransitionMemory(ubiU8 bHas);
ubiU8 fn_bLevelHasTransitionMemory(void);
void fn_vSetTransitionBloc(ubiS32 lBloc);
ubiS32 fn_lGetTransitionBloc(void);
ubiU8 fn_bScriptTransitionDeallocationCondition(void);
void fn_vSetGLIDisplayFlag(ubiU32 *p_ulFlags, ubiU32 ulWhich, ubiU8 bSet);
void fn_vSetDisplayFlag(ubiU32 ulWhich, ubiU8 bSet);
void fn_vReputGameViewportCamera(void);
void fn_vChangeDetailsValue(ubiU32 ulValue);
void fn_vAskToDisplayVignette(char *p_szName);
void fn_vSetCinemascopeRatio(ubiU32 ulRatio);
void fn_vToggleCinemascope(int iOn);
void fn_vInitAndRegisterAllScriptSections(void);
void fn_vDesInitDeadLoop(void);
void fn_vLastDesinitEngine(void);
ubiS16 fn_wBbDeclareVariable2Monitor(void *p_vVariable, ubiU32 ulSize, char *p_szName, ubiU8 ucType);
ubiU8 fn_bBbStopMonitoring(ubiU32 ulIndex);
HIE_tdstSuperObject *fn_h_StandardGameGetSuperObject(tdstStandardGame *p_stStdGame);
void fn_vStandardGameSetSuperObject(tdstStandardGame *p_stStdGame, HIE_tdstSuperObject *hSO);
ubiU8 fn_ucStdGameCheckValidity(HIE_tdstSuperObject *hSO);
ubiU8 fn_bStandardGameIsAPlatform(HIE_tdstSuperObject *hSO);
ubiU8 fn_ucStandardGameGetTransparencyZoneMaxSO(HIE_tdstSuperObject *hSO);
ubiU8 fn_ucStandardGameGetTransparencyZoneMinSO(HIE_tdstSuperObject *hSO);
ubiU32 fn_ulStandardGameGetCustomBitsSO(HIE_tdstSuperObject *hSO);
void fn_vStandardGameSetCustomBitsSO(HIE_tdstSuperObject *hSO, ubiU32 ulBits);
MTH_tdxReal fn_xStandardGameGetCustomFloatSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex);
void fn_vStandardGameSetCustomFloatSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex, MTH_tdxReal xValue);
ubiS32 fn_lStandardGameGetCustomLongSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex);
void fn_vStandardGameSetCustomLongSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex, ubiS32 lValue);
void fn_vStandardGameGetCustomVectorSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex, MTH3D_tdstVector *p_stVector);
ubiU32 fn_ulGetCapabilities(tdstEngineObject *p_stObject);
void fn_vSetCapabilities(tdstEngineObject *p_stObject, ubiU32 ulCapabilities);
void fn_vAddCapabilities(tdstEngineObject *p_stObject, ubiU32 ulCapabilities);
void fn_vSubCapabilities(tdstEngineObject *p_stObject, ubiU32 ulCapabilities);
ubiU8 fn_ucGetHitPoints(tdstEngineObject *p_stObject);
ubiU8 fn_ucGetHitPointsMax(tdstEngineObject *p_stObject);
void fn_vAddHitPoints(tdstEngineObject *p_stObject, ubiU8 ucHitPoints);
ubiU8 fn_ucSubHitPoints(tdstEngineObject *p_stObject, ubiU8 ucHitPoints);
void fn_vAddHitPointsMax(tdstEngineObject *p_stObject, ubiU8 ucHitPoints);
ubiU8 fn_ucSubHitPointsMax(tdstEngineObject *p_stObject, ubiU8 ucHitPoints);
void fn_vSetHitPointsMax(tdstEngineObject *p_stObject, ubiU8 ucHitPointsMax);
void fn_vSetHitPointsMaxToInitValue(tdstEngineObject *p_stObject);
void fn_vSetHitPointsMaxToMaxValue(tdstEngineObject *p_stObject);
void fn_vSetHitPoints(tdstEngineObject *p_stObject, ubiU8 ucHitPoints);
void fn_vSetHitPointsInit(tdstEngineObject *p_stObject, ubiU8 ucHitPoints);
void fn_vSetHitPointsToInitValue(tdstEngineObject *p_stObject);
void fn_vSetHitPointsToMaxValue(tdstEngineObject *p_stObject);
void *fn_p_stDynamGetDynamics(tdstDynam *p_stDynam);
void *fn_p_stDynamGetDynamicsSO(HIE_tdstSuperObject *hSO);
void fn_vDynamSetUsedMechanics(tdstDynam *p_stDynam, ubiU32 eMechanics);
ubiU16 fn_uwGetNbEngineFrameSinceLastMechEvent(HIE_tdstSuperObject *hSO);
ubiU8 fn_ucGetStateCustomBits(tdstState *h_State);
void *fn_hGetStateMechanicsIdCard(tdstState *h_State);
ubiU8 fn_scGetSpeedInState(tdstState *h_State);
void fn_vSetSpeedInState(tdstState *h_State, signed char scSpeed);
void fn_vSetRepeatAnimationInState(tdstState *h_State, ubiU8 ucRepeat);
void fn_vSetNextStateInState(tdstState *h_State, tdstState *h_NextState);
tdstState *fn_hGetNextStateInState(tdstState *h_State);
ubiU8 fn_ucGetLinkingTypeInTransition(tdstTransition *h_Transition);
ubiU8 fn_bObjectTableHasZde(tdstObjectsTablesList *p_stTable);
void *fn_d_hGetInitObjectsTable(tdstObjectsTablesList *p_stTable);
ubiU16 fn_uwGetObjectTableNumberOfelements(tdstObjectsTablesList *p_stTable);
ubiU8 fn_bGetFamilyProperty(tdstFamilyList *h_Family, ubiU8 ucProperty);
void *fn_hGetObjectsTableOfFamilyByIndex(tdstFamilyList *h_Family, ubiS16 wIndex);
void *fn_vGetBoundingVolumeOfFamily(tdstFamilyList *h_Family);
ubiU8 fn_bIsInFix(tdstEngineObject *p_stObject);
void fn_vPushAllocModeAccordingToEngineObject(tdstEngineObject *p_stObject);
void fn_vPushAllocModeAccordingToObject(void *hObject);
void fn_vChangeCapabilities(tdstEngineObject *p_stObject, ubiU32 ulCapabilities, ubiS32 lMode);
void fn_vStandardGameSetCustomVectorSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex, MTH3D_tdstVector *p_stVector);
void fn_v_DynamicFree(tdstDynam *p_stDynam);
void *fn_h_GetCurrentDNMIdCard(HIE_tdstSuperObject *hSO);
void fn_vSuperObjectSetLastCollidedCharacter(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hCharacter);
HIE_tdstSuperObject *fn_hSuperObjectGetLastCollidedCharacter(HIE_tdstSuperObject *hSO);
void fn_vReputCharacterSuperObjectAtTheWorld(HIE_tdstSuperObject *hSO);
void fn_vPlayEvent(tdstAnimEvent *p_stEvent, ubiU8 ucMode, HIE_tdstSuperObject *hSO);
void fn_vDesInitAllSubEvents(HIE_tdstSuperObject *hSO, tdstSubAnimInUse *p_stSubAnim);
void fn_vPlayLastSubEventsBeforeRestart(HIE_tdstSuperObject *hSO, tdstSubAnimInUse *p_stSubAnim);
void fn_vPlaySubEventsSinceLastOneNoLoop(HIE_tdstSuperObject *hSO, tdstSubAnimInUse *p_stSubAnim);
void fn_vPlayLastEventsBeforeRestart(HIE_tdstSuperObject *hSO);
void fn_vPlayEventsSinceLastOneNoLoop(HIE_tdstSuperObject *hSO);
void fn_vPlaySoundInGameMenu2D(ubiU32 ulSound);
void fn_vDeinitSoundInGameMenu2D(ubiU32 bResume);
void fn_vDecreaseGrad(void);
void fn_vIncreaseGrad(void);
void fn_vResetAllKeyRedef(void);
void fn_vSetRedefPadValue(int iRedef, ubiS16 swValue);
ubiS16 fn_swGetRedefPadValue(int iRedef);
void fn_vSetRedefKeyValue(int iRedef, ubiS16 swValue);
ubiS16 fn_swGetRedefKeyValue(int iRedef);
void fn_vInitInGameMenu2D(void);
void fn_vDesInitAlbumPage(void);
void fn_vChangeAreYouSureValue(void);
int fn_GetAreYouSureValue(void);
void SetAreYouSureValue(int iValue);
void fn_vReinitSpriteScale(void);
void fn_vXorEncrypt(ubiU8 *p_ucBuffer, int iLength, int iStep);
ubiS32 fn_b_ObjectAlreadyTreatedWithSPO(int iNb, void **a_pvObjects, void *p_vObject);
ubiU32 fn_uiReturnBppFromD3DFORMAT(ubiS32 eFormat);
void *fn_hGetVisualMaterialFromIndex(ubiU16 uwIndex);
ubiU32 GrassFX_bInProgress(void);
void GrassFx_vSetCurrentGrass(void *hElement);
ubiS32 MSWay_fn_lGetCurrentIndexInPath(tdstMSWay *p_stMSWay);
ubiS32 MSWay_fn_lGetFirstIndexInPath(tdstMSWay *p_stMSWay);
ubiS32 MSWay_fn_lGetLastIndexInPath(tdstMSWay *p_stMSWay);
ubiS32 MSWay_fn_lGetNumberWayPointInPath(tdstMSWay *p_stMSWay);
ubiS32 MSWay_fn_lSetCurrentIndexInPath(tdstMSWay *p_stMSWay, ubiS32 lIndex);
ubiS32 MSWay_fn_lIncrementCurrentIndexInPath(tdstMSWay *p_stMSWay, int iIncrement);
WP_tdstWayPoint *MSWay_fn_hGetWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex);
ubiS32 MSWay_fn_lLookForWPInMSWay(tdstMSWay *p_stMSWay, WP_tdstWayPoint *hWayPoint);
ubiU32 MSWay_fn_ulGetCapsForNextWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex);
ubiS32 MSWay_fn_lChangeCapsForNextWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex, ubiU32 ulCapabilities, ubiS32 lMode);
ubiS32 MSWay_fn_lGetWeightForNextWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex);
ubiS32 MSWay_fn_lChangeWeightForNextWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex, ubiS32 lWeight);
void MSWay_fn_vSetPath(tdstMSWay *p_stMSWay, WP_tdstGraph *hPath, char bIsCircular);
void MSWay_fn_vDesinitPath(tdstMSWay *p_stMSWay);
void fn_vMSWayDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vMSWayInit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vMSWayAlloc(tdstEngineObject *p_stObject);
ubiU8 fn_bMSLightGetPulse(tdstMSLight *p_stMSLight);
void fn_vMSLightSetPulse(tdstMSLight *p_stMSLight, ubiU8 bPulsing, MTH_tdxReal xStep, MTH_tdxReal xMaxRange);
ubiU8 fn_bMSLightGetGiroPhare(tdstMSLight *p_stMSLight);
void fn_vMSLightSetGiroPhare(tdstMSLight *p_stMSLight, ubiU8 bGiroPhare, MTH_tdxReal xStep);
ubiU8 fn_bMSLightGetLocalLight(tdstMSLight *p_stMSLight);
void fn_vMSLightSetLocalLight(tdstMSLight *p_stMSLight, ubiU8 bLocal);
ubiU8 fn_bMSLightGetOnlyLocalLight(tdstMSLight *p_stMSLight);
void fn_vMSLightSetOnlyLocalLight(tdstMSLight *p_stMSLight, ubiU8 bOnlyLocal);
GLI_tdstLight *fn_p_stMSLightGetLight(tdstMSLight *p_stMSLight);
SECT_tdstListOfDNMLights *fn_hMSLightGetLightNodeInSector(tdstMSLight *p_stMSLight);
ubiU8 fn_ucMSLightGetOnOff(tdstMSLight *p_stMSLight);
void fn_vMSLightSetOnOff(tdstMSLight *p_stMSLight, ubiU8 ucOnOff);
void fn_vMSLightSetNearFar(tdstMSLight *p_stMSLight, MTH_tdxReal xNear, MTH_tdxReal xFar);
void fn_vMSLightSetTypeOfLight(tdstMSLight *p_stMSLight, ubiS32 lType);
void fn_vMSLightSetColorRGBA(tdstMSLight *p_stMSLight, MTH_tdxReal xR, MTH_tdxReal xG, MTH_tdxReal xB, MTH_tdxReal xA);
void fn_vMSLightSetLittleAlpha(tdstMSLight *p_stMSLight, MTH_tdxReal xLittleAlpha);
void fn_vMSLightSetBigAlpha(tdstMSLight *p_stMSLight, MTH_tdxReal xBigAlpha);
void fn_vMSLightSetRLIParameter(tdstMSLight *p_stMSLight, ubiS32 lNbRLI, ubiS32 lFirst, ubiS32 lSecond, ubiS32 lBlendPercent);
ubiU8 fn_ucGetNumberOfRLIFromCharacter(HIE_tdstSuperObject *hSO, ubiU8 *p_ucFirst, ubiU8 *p_ucSecond, MTH_tdxReal *p_xBlend);
void fn_vLightDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vLightFree(tdstEngineObject *p_stObject);
void fn_vLightAlloc(tdstEngineObject *p_stObject);
ubiS32 fn_xMSSoundGetBackGroundDistance(tdstMSSound *p_stMSSound);
void fn_vMSSoundSetSaturationDistance(tdstMSSound *p_stMSSound, ubiS32 lDistance);
void fn_vMSSoundSetBackGroundDistance(tdstMSSound *p_stMSSound, ubiS32 lDistance);
void fn_vMSSoundSetMechaCharacter(tdstMSSound *p_stMSSound, HIE_tdstSuperObject *hCharacter);
void fn_vMSSoundDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vMSSoundInit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vMSSoundFree(tdstEngineObject *p_stObject);
void fn_vMSSoundAlloc(tdstEngineObject *p_stObject);
void fn_vAddMicro(tdstEngineObject *p_stObject);
void fn_vDeleteMicro(tdstEngineObject *p_stObject);
void fn_vRemoveAllMicros(void);
void fn_vMicroSetActivationFlag(tdstEngineObject *p_stObject, tdstMicro *p_stMicro, ubiU8 bActive);
tdstEngineObject *fn_hReturnHandleMicroFromIndex(ubiS32 lMicro);
ubiU8 fn_bGetMicroPosition(ubiS32 lMicro, MTH3D_tdstVector *p_stPosition);
ubiS32 fn_rGetMicroCoordinateX(ubiS32 lMicro);
ubiS32 fn_rGetMicroCoordinateY(ubiS32 lMicro);
ubiS32 fn_rGetMicroCoordinateZ(ubiS32 lMicro);
ubiU8 fn_bGetMicroTangent(ubiS32 lMicro, MTH3D_tdstVector *p_stTangent);
ubiU8 fn_bGetMicroNormal(ubiS32 lMicro, MTH3D_tdstVector *p_stNormal);
ubiU8 fn_bGetMicroVelocity(ubiS32 lMicro, MTH3D_tdstVector *p_stVelocity);
ubiS32 fn_rGetMicroVelocityX(ubiS32 lMicro);
ubiS32 fn_rGetMicroVelocityY(ubiS32 lMicro);
ubiS32 fn_rGetMicroVelocityZ(ubiS32 lMicro);
ubiS32 fn_rGetMicroTangentX(ubiS32 lMicro);
ubiS32 fn_rGetMicroTangentY(ubiS32 lMicro);
ubiS32 fn_rGetMicroTangentZ(ubiS32 lMicro);
ubiS32 fn_rGetMicroNormalX(ubiS32 lMicro);
ubiS32 fn_rGetMicroNormalY(ubiS32 lMicro);
ubiS32 fn_rGetMicroNormalZ(ubiS32 lMicro);
void fn_vMicroDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vMicroInit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vMicroAlloc(tdstEngineObject *p_stObject);
void fn_vRemoveObjectInSectorList(HIE_tdstSuperObject *hCharacter);
void fn_vInsertObjectInSectorList(HIE_tdstSuperObject *hSector, HIE_tdstSuperObject *hCharacter);
void fn_vInitAllObjectsWhenPlayerDead(void);
void fn_vForceReinitAllObjects(void);
void fn_vInitAllObjectsWhenMapJustLoaded(void);
void fn_vDesactiveAnObject(tdstEngineObject *p_stObject);
tdstEngineObject *fn_p_stFreeEngineObject(tdstEngineObject *p_stObject);
void fn_vInitOneObject(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vDesinitOneObject(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vKillEngineObjectOrAlwaysByPointer(tdstEngineObject *p_stObject);
HIE_tdstSuperObject *fn_p_stFreeEngineSuperObject(HIE_tdstSuperObject *hSO);
void fn_vRemoveWorldSectInfo(void);
void fn_vPlugMicroOnSO(HIE_tdstSuperObject *hSO);
void InitArrayOfDynamicFunction(tdfnDynamicFunction *a_pfnFunctions, void *p_stDynamics);
void fn_vLastDesinitFamilyStructure(void);
void fn_vFirstInitObjectTypeStructure(void);
char *fn_szFindPersonalTypeNameOfPersonalType(ubiS32 lPersonalType);
ubiU8 fn_ucFindPersonalIdOfPersonalType(ubiS32 lPersonalType);
ubiU8 fn_ucFindFamilyIdOfFamilyType(ubiS32 lFamilyType);
void fn_vCopyObjectFromObjectTabletoAnother(tdstObjectsTablesList *p_stDst, tdstObjectsTablesList *p_stSrc, ubiU16 uwDstIndex, ubiU16 uwSrcIndex);
void fn_h_TmpStateFree(tdstState *h_State);
ubiU8 fn_hIfExistProhibitedState(tdstState *h_State, tdstState *h_Target);
tdstTransition *fn_hIfExistTransitionalWithTargetState(tdstState *h_State, tdstState *h_Target);
void fn_vUpdateSPOFlagsOfChannelForActivation(HIE_tdstSuperObject *hSO, ubiU8 bActive);
void fn_vTakeControlOfChannel(tdstEngineObject *p_stObject, ubiU16 uwChannel, ubiU8 bControlled);
void fn_vActivateChannel(HIE_tdstSuperObject *hSO, ubiU16 uwChannel, ubiU8 bActive);
void fn_vFreeCSOList(tdstAChannel **p_hList);
void fn_vInitCSOList(tdstAChannel **p_hList, ubiU32 ulNb);
ubiS32 fn_hMorphListIndex(tdstMorphList *hList, ubiU16 uwChannel);
void *fn_hGetMorphedObjectInChannel(tdstMorphList *hList, ubiU16 uwChannel);
void fn_vInitMorphList(tdstMorphList **p_hList);
ubiU8 fn_bObjectTypeAnimationLinkBis(ubiS32 lParam1, ubiS32 lUnused, ubiS32 lParam2);
ubiS32 fn_s32ObjectTypeAnimationVX(ubiS32 lParam);
ubiS32 fn_s32ObjectTypeAnimationVY(ubiS32 lParam);
ubiS32 fn_s32ObjectTypeAnimationVZ(ubiS32 lParam);
void fn_vFreeTransitionAllocatedMemory(void);
void fn_vFreeLevelAllowedMemory(void);
void fn_vFreeMorphList(tdstMorphList **p_hList);
ubiU32 fn_ulR3GetEnvNbCage(ubiU32 ulEnv);
void fn_vR3SetEnvNbCage(ubiU32 ulEnv, ubiU32 ulNbCage);
ubiU32 fn_ulR3GetEnvScore(ubiU32 ulEnv);
ubiU32 fn_ulR3GetEnvScoreWithRevisit(ubiU32 ulEnv);
void fn_vR3SetEnvScoreWithRevisit(ubiU32 ulEnv, ubiU32 ulScore);
void fn_vR3SetCurrentEnvNumber(ubiS32 lEnv);
void fn_vR3ReInitScore(void);
void fn_vR3SetNbCineOpen(ubiU32 ulNb);
void fn_vR3SetNbBonusOpen(ubiU32 ulNb);
void fn_vR3SetEndOfGame(ubiU32 ulEndOfGame);
void fn_v_TranslateMechanicsImmediateTeleportation(void *p_stDynamics, MTH3D_tdstVector *p_stDelta);
void fn_v_TranslateOneSpoImmediateTeleportation(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stDelta);
void fn_v_TranslateOneCharacterWithMechanicsImmediateTeleportation(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stDelta);
void fn_v_TranslateOneCharacterImmediateTeleportation(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stDelta);
void fn_v_TranslateOneWaypointImmediateTeleportation(WP_tdstWayPoint *hWP, MTH3D_tdstVector *p_stDelta);
void fn_v_RotateOneSpoLinkedToOneSPO(HIE_tdstSuperObject *hSO, MAT_tdstTransformation *p_stRotation);
void fn_v_RotateOneCharacterLinkedToOneSPO(HIE_tdstSuperObject *hSO, MAT_tdstTransformation *p_stRotation);
void fn_v_RotateOneWayPointLinkedToOneSPO(WP_tdstWayPoint *hWP, MAT_tdstTransformation *p_stRotation);
void fn_v_SetRotationMechanicsImmediateTeleportation(void *p_stDynamics, HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ, MTH3D_tdstVector *p_stK);
void fn_v_SetRotationOneCharacterImmediateTeleportation(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ, MTH3D_tdstVector *p_stK);
void fn_vReinitSOLTranslation(tdstSOLinks *p_stLinks);
void fn_vReinitSOLRotation(tdstSOLinks *p_stLinks);
void fn_vReinitSOL(tdstSOLinks *p_stLinks);
void fn_v_TranslateSOL(tdstSOLinks *p_stLinks, MTH3D_tdstVector *p_stDelta);
ubiS32 fn_lGetZdxListNumberOfElements(ubiU8 ucType, HIE_tdstSuperObject *hCharacter);
COL_tdstCollideObject *fn_hGetCollideZdxOfTypeAtIndex(ubiU8 ucType, ubiU16 uwIndex, HIE_tdstSuperObject *hCharacter);
COL_tdstCollideObject *fn_hIsThisZoneActive(HIE_tdstSuperObject *hCharacter, ubiU8 ucType, ubiU8 ucIndex);
GMT_tdstGameMaterial *fn_hIsTypeExistsInGeoObj(COL_tdstCollideObject *p_stGeoObj, ubiU16 uwType);
ubiU8 fn_bIsThisZdeInClashWithCharacterZdeOfTypes(COL_tdstCollideObject *p_stZde, MAT_tdstTransformation *p_stMatrix, HIE_tdstSuperObject *hCharacter, ubiU16 uwType);
ubiU8 fn_bThisTypeFromOneVsThisTypeFromTwo(HIE_tdstSuperObject *hCharacter1, ubiU16 uwType1, HIE_tdstSuperObject *hCharacter2, ubiU16 uwType2);
ubiU8 fn_bThisZdeFromOneVsThisZdeFromTwo(HIE_tdstSuperObject *hCharacter1, ubiU8 ucZdx1, ubiU8 ucParam1, HIE_tdstSuperObject *hCharacter2, ubiU8 ucZdx2, ubiU8 ucParam2);
ubiU8 fn_bThisZdeFromOneVsAllZdeFromTwo(HIE_tdstSuperObject *hCharacter1, ubiU8 ucZdx1, ubiU8 ucParam1, HIE_tdstSuperObject *hCharacter2, ubiU16 uwType);
void fn_vGetAllCharacterInContactWithThisGeoObj(HIE_tdstSuperObject *hCharacter, COL_tdstCollideObject *p_stGeoObj, MAT_tdstTransformation *p_stMatrix, HIE_tdstSuperObject **a_hList, ubiU16 uwType, ubiS32 lMax, ubiS32 *p_lCount);
void fn_vGetAllCharactersInContactWithThisModuleZde(HIE_tdstSuperObject *hCharacter, ubiU8 ucChannel, HIE_tdstSuperObject **a_hList, ubiU16 uwType, ubiS32 lMax, ubiS32 *p_lCount);
void fn_vGetAllCharactersInContactWithThisZde(HIE_tdstSuperObject *hCharacter, ubiU8 bModule, ubiU8 ucZde, HIE_tdstSuperObject **a_hList, ubiU16 *p_uwNb, ubiU16 uwType);
void fn_vThisTypeVsThisType(HIE_tdstSuperObject *hCharacter, ubiU16 uwType1, ubiU16 uwType2, HIE_tdstSuperObject **a_hList, ubiU16 *p_uwNb);
ubiU8 fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(HIE_tdstSuperObject *hCharacter1, ubiU8 ucZdx, ubiU8 ucParam, HIE_tdstSuperObject *hCharacter2);
ubiU8 fn_bIsCharacterTWODetectedByCharacterOne(HIE_tdstSuperObject *hCharacter1, HIE_tdstSuperObject *hCharacter2);
void fn_vDetectAllObjectsInThisModule(HIE_tdstSuperObject *hCharacter, COL_tdstCollideObject *p_stGeoObj, MAT_tdstTransformation *p_stMatrix, HIE_tdstSuperObject **a_hList, ubiS32 lMax, ubiS32 *p_lCount);
void fn_vGetAllObjectsInZdd(HIE_tdstSuperObject *hCharacter, ubiU8 bModule, ubiU8 ucZdd, HIE_tdstSuperObject **a_hList, ubiU16 *p_uwNb);
COL_tdstCollideObject *fn_hStaticMakeOneObjectFromManyZdx(ubiU8 ucType, HIE_tdstSuperObject *hCharacter);
COL_tdstCollideObject *fn_hMakeOneObjectFromManyZdx(ubiU8 ucType, HIE_tdstSuperObject *hCharacter);
void fn_vFirstTimeInitCollisionGeometricObject(void);
/* </prototypes> */

#endif
