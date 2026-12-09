/*
 * gam_object.h — module GAM : objet moteur d'un personnage (tdstEngineObject) et ses blocs : jeu standard,
 * données 3D (états, familles, tables d'objets, canaux, animations), dynamique, chemin, lumière, son, micro,
 * secteur ; objets « always » ; liens de plates-formes ; événements d'animation.
 *
 * Seulement des types (aucune fonction) : inclus par tous les modules qui lisent un objet moteur. Le cerveau
 * (tdstBrain) est dans src/ai/ai.h, l'ensemble de collision (tdstCollSet) dans src/cs/cs_types.h, les
 * informations de caméra (tdstCineinfo) dans src/cam/cam_types.h, la mécanique (DNM_stDynamics) dans
 * src/dnm/dnm_types.h.
 * Dispositions d'après le code (les templates de include/r3_templates.h sont signalés quand ils diffèrent) ;
 * champs nommés d'après les templates, sinon « supposé ».
 */
#ifndef R3_GAM_OBJECT_H
#define R3_GAM_OBJECT_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../hie/hie.h"
#include "../mat/mat.h"
#include "../ai/ai.h"

typedef struct tdstEngineObject tdstEngineObject;
typedef struct tdstState tdstState;
typedef struct tdstFamilyList tdstFamilyList;
typedef struct tdstAChannel tdstAChannel;
typedef struct tdstCollSet tdstCollSet;                 /* src/cs/cs_types.h */
typedef struct tdstCineinfo tdstCineinfo;               /* src/cam/cam_types.h */
typedef struct DNM_stDynamics DNM_stDynamics;           /* src/dnm/dnm_types.h */
typedef struct WP_tdstGraph WP_tdstGraph;               /* src/wp/wp_types.h */
struct GLI_tdstLight;                                   /* src/gli (opaque ici) */
typedef struct SECT_tdstListOfSOCharacters SECT_tdstListOfSOCharacters; /* src/sect/sect.h */
typedef struct SECT_tdstListOfDNMLights SECT_tdstListOfDNMLights;       /* src/sect/sect.h */
struct GLI_tdstMaterial_;                               /* src/gli/gli.h */
struct CINE_tdstCineActor_;                             /* src/cine/cine.h */

/* =====================================================================================================
 * Jeu standard (template struct_tdstStandardGame_, confirmé par le code)
 * ===================================================================================================== */
typedef struct tdstStandardGame {
    ubiS32 otObjectFamilyType;                /* +0x00 (-1 : perso non valide, supposé) */
    ubiS32 otObjectModelType;                 /* +0x04 */
    ubiS32 otObjectPersonalType;              /* +0x08 >= 0x10000 : perso « always » (indice + 0x10000) */
    HIE_tdstSuperObject *h_SuperObject;       /* +0x0c */
    ubiU8 eInitFlagWhenOutOfZone;             /* +0x10 */
    ubiU8 eInitFlagWhenDeadOrTaken;           /* +0x11 */
    ubiU8 aPad12[2];
    ubiU32 ulLastTrame;                       /* +0x14 dernière trame traitée (comparée à
                                                 tdstEngineStructure.ulTrameNumber) */
    ubiU32 ulCapabilities;                    /* +0x18 */
    ubiU8 ucTractionFactor;                   /* +0x1c */
    ubiU8 ucHitPoints;                        /* +0x1d */
    ubiU8 ucHitPointsMax;                     /* +0x1e */
    ubiU8 ucHitPointsMaxMax;                  /* +0x1f */
    ubiU32 ulCustomBits;                      /* +0x20 */
    ubiU32 ulAICustomBits;                    /* +0x24 bits 32 à 63 (supposé) */
    ubiU8 ucPlatFormType;                     /* +0x28 non nul : le perso a un père à empiler avant lui, et il
                                                 est inséré en tête des listes (supposé) */
    ubiU8 ucMiscFlags;                        /* +0x29 C_ucMiscFlag… (src/ai_engine), GAM_C_ucFlag… */
    ubiU8 ucTransparencyZoneMin;              /* +0x2a */
    ubiU8 ucTransparencyZoneMax;              /* +0x2b */
    ubiU32 ulSaveCustomBits;                  /* +0x2c */
    ubiU32 ulSaveAICustomBits;                /* +0x30 */
    ubiU8 ucSaveHitPoints;                    /* +0x34 points de vie initiaux */
    ubiU8 ucSaveHitPointsMax;                 /* +0x35 */
    ubiU8 ucSaveMiscFlags;                    /* +0x36 */
    ubiU8 ucTooFarLimit;                      /* +0x37 distance au-delà de laquelle le perso est trop loin */
    ubiU8 ucImportance;                       /* +0x38 */
    ubiU8 ucOptional;                         /* +0x39 */
    ubiU8 aPad3a[2];
    MTH_tdxReal a_xCustomFloats[2];           /* +0x3c */
    ubiS32 a_lCustomLongs[2];                 /* +0x44 */
    MTH3D_tdstVector a_stCustomVectors[2];    /* +0x4c */
} tdstStandardGame;
R3_CHECK_OFFSET(tdstStandardGame, h_SuperObject, 0x0c);
R3_CHECK_OFFSET(tdstStandardGame, ulLastTrame, 0x14);
R3_CHECK_OFFSET(tdstStandardGame, ulCapabilities, 0x18);
R3_CHECK_OFFSET(tdstStandardGame, ulCustomBits, 0x20);
R3_CHECK_OFFSET(tdstStandardGame, ucMiscFlags, 0x29);
R3_CHECK_OFFSET(tdstStandardGame, ucTooFarLimit, 0x37);
R3_CHECK_OFFSET(tdstStandardGame, a_stCustomVectors, 0x4c);

/* =====================================================================================================
 * Animations (tables chargées par PLA/PLD)
 * ===================================================================================================== */

/* Animation 3D (16 octets ; vue partielle) */
typedef struct tdstAnim3d {
    ubiU16 uwNumberOfFrames;                  /* +0x00 */
    ubiU8 ucFrameRate;                        /* +0x02 images par seconde (supposé) */
    ubiU8 ucNumberOfChannels;                 /* +0x03 nombre de canaux (taille du tableau d'éléments 3D) */
    void *p_stEvents;                         /* +0x04 (supposé) */
    void *p_stMorphData;                      /* +0x08 données de morphing, nul si aucune ; libéré avec une
                                                 animation intermédiaire (supposé) */
    ubiU16 uwA3dIndex;                        /* +0x0c indice dans la table A3D (ou des transitions) */
    ubiU8 ucNbEvents;                         /* +0x0e */
    ubiU8 bIsInterAnim;                       /* +0x0f animation intermédiaire, lissée (interpolée) */
} tdstAnim3d;
R3_CHECK_OFFSET(tdstAnim3d, p_stMorphData, 0x08);
R3_CHECK_OFFSET(tdstAnim3d, bIsInterAnim, 0x0f);

/* Élément 3D d'une image (6 octets ; seul le canal de morphing est connu) */
typedef struct tdstElement3d {
    ubiU16 uwObjectAndFlag;                   /* +0x00 bits 15-1 : objet de la trame (NTTO, 0x7FFF : aucun) ;
                                                 bit 0 : mis à 1 par fn_vUpdateFrame (supposé : élément à jour) */
    ubiU8 ucMorphChannel;                     /* +0x02 canal (numéro de tâche de morphing, supposé) */
    ubiU8 ucObjectType;                       /* +0x03 type de l'objet (octet bas des drapeaux NTTO ; 2 : aucun) */
    ubiU8 ucObjectByte4;                      /* +0x04 octet +4 de l'entrée NTTO (rôle inconnu) */
    ubiU8 ucSubAnimParam;                     /* +0x05 0 (animation), 255 (aucun objet) ou paramètre d'animation
                                                 secondaire (supposé) */
} tdstElement3d;

/* Animation secondaire d'une famille (maillon de tdstFamilyList.hFirstSubAnim) */
typedef struct tdstSubAnim {
    struct tdstSubAnim *hNextBrother;         /* +0x00 */
    tdstAnim3d *p_stAnim;                     /* +0x04 */
} tdstSubAnim;

typedef struct tdstSubAnimInUse tdstSubAnimInUse;

/* Ancre de la liste des animations secondaires en cours (LST2 : premier, dernier, nombre) */
typedef struct tdstSubAnimInUseList {
    tdstSubAnimInUse *hFirstElement;          /* +0x00 */
    tdstSubAnimInUse *hLastElement;           /* +0x04 */
    ubiS32 lNumberOfElements;                 /* +0x08 */
} tdstSubAnimInUseList;

/* Animation secondaire en cours sur un perso (40 octets) */
struct tdstSubAnimInUse {
    tdstSubAnimInUse *hNextBrother;           /* +0x00 */
    tdstSubAnimInUse *hPrevBrother;           /* +0x04 */
    tdstSubAnimInUseList *hFather;            /* +0x08 */
    tdstSubAnim *hSubAnim;                    /* +0x0c */
    ubiU8 *d_ucEventCounters;                 /* +0x10 compteur de chaque événement */
    ubiU32 ulStartTime;                       /* +0x14 */
    ubiU32 ulCustomBits;                      /* +0x18 */
    ubiU32 ulStopAtEnd;                       /* +0x1c (supposé) */
    MTH_tdxReal xCurrentFrame;                /* +0x20 image courante (au départ : image de départ, supposé) */
    ubiU8 ucNextEvent;                        /* +0x24 */
    ubiU8 ucMode;                             /* +0x25 (supposé) */
    ubiU8 ucPriority;                         /* +0x26 (supposé) */
};
R3_CHECK_OFFSET(tdstSubAnimInUse, d_ucEventCounters, 0x10);
R3_CHECK_OFFSET(tdstSubAnimInUse, xCurrentFrame, 0x20);
R3_CHECK_OFFSET(tdstSubAnimInUse, ucPriority, 0x26);

/* =====================================================================================================
 * États, transitions, familles, tables d'objets
 * ===================================================================================================== */

/* État d'animation d'une famille. Le template tdstState met hPrevBrother et hFather en +0x04 et +0x08 ; d'après le
 * code la liste des états n'a qu'un lien (suivant) et p_stAnim suit directement : tout est décalé de -8. */
struct tdstState {
    tdstState *hNextBrother;                  /* +0x00 */
    tdstAnim3d *p_stAnim;                     /* +0x04 nul pour un état sans animation */
    void *hFirstTransition;                   /* +0x08 transitions (ancre : premier, dernier, nombre) */
    void *hLastTransition;                    /* +0x0c */
    ubiS32 lNbTransitions;                    /* +0x10 */
    void *hFirstProhibited;                   /* +0x14 états interdits (ancre ; maillon : suivant, état) */
    void *hLastProhibited;                    /* +0x18 */
    ubiS32 lNbProhibited;                     /* +0x1c */
    tdstState *h_NextState;                   /* +0x20 */
    void *h_LinkedMechanicsIdCard;            /* +0x24 */
    void *szLevelList;                        /* +0x28 */
    void *szAnimationSectionName;             /* +0x2c */
    ubiU8 ucRepeatAnimation;                  /* +0x30 */
    signed char scSpeedAnim;                  /* +0x31 */
    ubiU8 ucTransitionStatusFlag;             /* +0x32 */
    ubiU8 ucCustomBits;                       /* +0x33 */
};
R3_CHECK_OFFSET(tdstState, hFirstProhibited, 0x14);
R3_CHECK_OFFSET(tdstState, lNbProhibited, 0x1c);
R3_CHECK_OFFSET(tdstState, h_NextState, 0x20);
R3_CHECK_OFFSET(tdstState, ucTransitionStatusFlag, 0x32);
R3_CHECK_OFFSET(tdstState, ucCustomBits, 0x33);

/* Transition d'un état (16 octets). Le template tdstTransition met hPrevBrother et hFather en +0x04 et +0x08 ;
 * d'après le code, comme pour les états, tout ce qui suit hNextBrother est décalé de -8 : maillon (suivant, cible)
 * lu par fn_hIfExistTransitionalWithTargetState, état d'arrivée lu par fn_hGetStateToGoInTransition (lwz 8(r3)). */
typedef struct tdstTransition {
    struct tdstTransition *hNextBrother;      /* +0x00 */
    tdstState *h_TargetState;                 /* +0x04 */
    tdstState *h_StateToGo;                   /* +0x08 */
    ubiU8 ucLinkingType;                      /* +0x0c */
} tdstTransition;
R3_CHECK_OFFSET(tdstTransition, h_StateToGo, 0x08);
R3_CHECK_OFFSET(tdstTransition, ucLinkingType, 0x0c);

/* Élément d'une table d'objets (20 octets) */
typedef struct tdstObjectsTableElement {
    MTH3D_tdstVector *p_stCustomZoom;         /* +0x00 */
    void *h_Target;                           /* +0x04 objet physique (peut être nul) */
    ubiU32 ulChannelNumber;                   /* +0x08 */
    ubiU16 wTypeOfTarget;                     /* +0x0c (0 ou 4 : objet visuel, supposé) */
    ubiU8 ucPhoneme;                          /* +0x0e */
    ubiU8 ucIntensity;                        /* +0x0f */
    ubiU8 ucExpression;                       /* +0x10 */
    ubiU8 aPad11[3];
} tdstObjectsTableElement;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(tdstObjectsTableElement) == 20, "tdstObjectsTableElement");
#endif

/* Table d'objets (maillon de la liste des tables d'une famille). Le template tdstObjectsTablesList met
 * hPrevBrother et hFather en +0x04 et +0x08 ; d'après le code, tout ce qui suit hNextBrother est décalé de -8. */
typedef struct tdstObjectsTablesList {
    struct tdstObjectsTablesList *hNextBrother; /* +0x00 */
    tdstObjectsTableElement *d_stObjectsTable; /* +0x04 */
    tdstObjectsTableElement *d_stInitObjectsTable; /* +0x08 */
    ubiU16 wNumberOfElement;                  /* +0x0c */
    ubiU16 wZDxUsed;                          /* +0x0e bit 1 : la table contient des zones ZDE */
} tdstObjectsTablesList;
R3_CHECK_OFFSET(tdstObjectsTablesList, d_stObjectsTable, 0x04);
R3_CHECK_OFFSET(tdstObjectsTablesList, wZDxUsed, 0x0e);

#define C_wZDxUsed_Zde 0x0002

/* Famille de persos (template tdstFamily, confirmé par le code) */
struct tdstFamilyList {
    tdstFamilyList *hNextBrother;             /* +0x00 */
    void *hPrevBrother;                       /* +0x04 */
    void *hFather;                            /* +0x08 */
    ubiS32 otObjectFamilyType;                /* +0x0c */
    tdstState *hFirstState;                   /* +0x10 états de la famille (hForStateArray : premier, dernier, */
    tdstState *hLastState;                    /* +0x14 nombre) */
    ubiS32 lNbStates;                         /* +0x18 */
    tdstSubAnim *hFirstSubAnim;               /* +0x1c animations secondaires (hForSubAnimArray) */
    tdstSubAnim *hLastSubAnim;                /* +0x20 */
    ubiU32 ulNbSubAnim;                       /* +0x24 */
    tdstObjectsTablesList *h_DefaultObjectsTable; /* +0x28 */
    tdstObjectsTablesList *hFirstObjectsTable; /* +0x2c tables d'objets (ancre : premier, dernier, nombre) */
    tdstObjectsTablesList *hLastObjectsTable; /* +0x30 */
    ubiS32 lNbObjectsTables;                  /* +0x34 */
    void *hBoundingVolume;                    /* +0x38 */
    void *ax_stLipsSynchValues;               /* +0x3c */
    ubiU32 ulNumberLipSynchValues;            /* +0x40 */
    ubiS32 lLipsChannel;                      /* +0x44 canal des lèvres (-1 : aucun, supposé) */
    ubiU32 ulNumberOfChannels;                /* +0x48 */
    ubiU8 ucPriority;                         /* +0x4c */
    ubiU8 ucOptimized;                        /* +0x4d */
    ubiU8 ucStorageBank;                      /* +0x4e */
    ubiU8 ucProperties;                       /* +0x4f */
};
R3_CHECK_OFFSET(tdstFamilyList, hFirstState, 0x10);
R3_CHECK_OFFSET(tdstFamilyList, lNbStates, 0x18);
R3_CHECK_OFFSET(tdstFamilyList, ulNbSubAnim, 0x24);
R3_CHECK_OFFSET(tdstFamilyList, hFirstObjectsTable, 0x2c);
R3_CHECK_OFFSET(tdstFamilyList, hBoundingVolume, 0x38);
R3_CHECK_OFFSET(tdstFamilyList, lLipsChannel, 0x44);
R3_CHECK_OFFSET(tdstFamilyList, ucProperties, 0x4f);

/* =====================================================================================================
 * Canaux d'animation et liste de morphing
 * ===================================================================================================== */

/* Canal d'animation (template tdstAChannel, 140 octets) */
struct tdstAChannel {
    HIE_tdstSuperObject *hSuperObject;        /* +0x00 super-objet animé par le canal (template hSupObject) */
    HIE_tdstSuperObject *hZoomSuperObject;    /* +0x04 nul si aucun (template hZoomSupObject) */
    tdstAChannel *hNextActiveChannel;         /* +0x08 */
    tdstAChannel *hFatherChannel;             /* +0x0c */
    ubiU8 a_stInterpolatedPositions[0x88 - 0x10]; /* +0x10 deux positions interpolées */
    ubiU8 ucNbInterpolatedPositions;          /* +0x88 */
    ubiU8 bControlled;                        /* +0x89 canal piloté par l'IA (fn_vTakeControlOfChannel) */
    ubiU8 bLipControlled;                     /* +0x8a canal piloté pour la synchronisation labiale */
    ubiU8 bActive;                            /* +0x8b canal actif (1 à la création) */
};
R3_CHECK_OFFSET(tdstAChannel, hNextActiveChannel, 0x08);
R3_CHECK_OFFSET(tdstAChannel, bLipControlled, 0x8a);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(tdstAChannel) == 140, "tdstAChannel");
#endif

/* Élément de la liste de morphing d'un perso (vue partielle) */
typedef struct tdstMorphElement {
    struct tdstMorphElement *hNextBrother;    /* +0x00 */
    struct tdstMorphElement *hPrevBrother;    /* +0x04 */
    struct tdstMorphList *hFather;            /* +0x08 */
    ubiU16 uwChannel;                        /* +0x0c canal (liste triée par canal croissant) */
    ubiS16 wIndex;                            /* +0x0e */
} tdstMorphElement;

/* Liste de morphing (ancre LST2 : son premier mot fait office de hNextBrother d'un maillon) */
typedef struct tdstMorphList {
    tdstMorphElement *hFirstElement;          /* +0x00 */
    tdstMorphElement *hLastElement;           /* +0x04 */
    ubiS32 lNumberOfElements;                 /* +0x08 */
} tdstMorphList;

/* =====================================================================================================
 * Données 3D (template tdst3dData). Écarts avec le template, d'après le code : stGLIObjectMatrix
 * (MAT_tdstTransformation, +0x18) et stLastEventGlobalPosition font 0x54 octets et non 0x50 (voir src/mat/mat.h),
 * d'où un décalage de +4 puis +8 ; les animations secondaires en cours sont une ancre de 12 octets à +0x188.
 * Taille 436 octets.
 * ===================================================================================================== */
#define C_lMaxSkinMaterials 4

typedef struct tdst3dData {
    tdstState *h_InitialState;                /* +0x000 */
    tdstState *h_CurrentState;                /* +0x004 */
    tdstState *h_FirstStateOfAction;          /* +0x008 premier état de l'action en cours (remis à 0 au début
                                                 d'une action) */
    tdstObjectsTablesList *h_InitialObjectsTable; /* +0x00c */
    tdstObjectsTablesList *h_CurrentObjectsTable; /* +0x010 */
    tdstFamilyList *h_Family;                 /* +0x014 */
    MAT_tdstTransformation stGLIObjectMatrix; /* +0x018 */
    MAT_tdstTransformation *p_stGLIObjectAbsoluteMatrix; /* +0x06c matrice globale du super-objet */
    MTH_tdxReal xCurrentFrame;                /* +0x070 image courante de l'animation */
    ubiU8 ucRepeatAnimation;                  /* +0x074 */
    ubiU8 ucNextEvent;                        /* +0x075 prochain événement de l'animation (0xFF : aucun) */
    ubiU8 aPad076[2];
    ubiU8 *d_ucEventActivation;               /* +0x078 compteur de chaque événement (0 : à jouer, 0xFF : jamais) */
    void *p_stCurrentHieCouples;              /* +0x07c */
    ubiU16 wCurrentHieNbCouples;              /* +0x080 */
    ubiU16 wSizeOfArrayOfElts3d;              /* +0x082 */
    tdstState *h_StateInLastFrame;            /* +0x084 */
    tdstState *h_WantedState;                 /* +0x088 */
    MTH_tdxReal xForcedFrame;                 /* +0x08c */
    ubiU8 ucFlagEndState;                     /* +0x090 */
    ubiU8 ucFlagEndOfAnim;                    /* +0x091 */
    ubiU8 aPad092[2];
    tdstAChannel *hArrayOfChannels;           /* +0x094 */
    ubiU32 ulNumberOfChannels;                /* +0x098 */
    tdstAChannel *hFirstActiveChannel;        /* +0x09c canaux actifs (chaînés par hNextActiveChannel) */
    /* stFrame3d (+0x0a0) */
    tdstElement3d *p_stArrayOfElts3d;         /* +0x0a0 */
    void *p_stAngularSpeedMatrix;             /* +0x0a4 */
    void *p_stLinearSpeedVector;              /* +0x0a8 */
    void *a2_stHierarchy[2];                  /* +0x0ac */
    void *a2_stDeformation[2];                /* +0x0b4 */
    tdstAnim3d *p_stFrameAnim;                /* +0x0bc stFrame3d.p_stAnim */
    ubiU16 uwFrameNumber;                     /* +0x0c0 */
    ubiU8 ucMatrixUpdated;                    /* +0x0c2 */
    ubiU8 ucCacheEntry;                       /* +0x0c3 */
    tdstMorphList *hMorphChannelList;         /* +0x0c4 canaux en morphing */
    ubiU32 ulStartTime;                       /* +0x0c8 */
    ubiS32 ulTimeDelay;                       /* +0x0cc */
    ubiU32 ulTimePreviousFrame;               /* +0x0d0 */
    MTH_tdxReal xLastFrame;                   /* +0x0d4 */
    ubiU8 bStateJustModified;                 /* +0x0d8 */
    ubiU8 bSkipCurrentFrame;                  /* +0x0d9 */
    ubiU8 aPad0da[2];
    void *p_stShadowVisualMaterial;           /* +0x0dc */
    void *p_stShadowTexture;                  /* +0x0e0 */
    MTH_tdxReal xShadowScaleX;                /* +0x0e4 */
    MTH_tdxReal xShadowScaleY;                /* +0x0e8 */
    ubiS16 xShadowQuality;                    /* +0x0ec type d'ombre (3 : ombre dynamique, supposé) */
    ubiU16 uwNbEngineFrameSinceLastMechEvent; /* +0x0ee */
    ubiU8 ucFrameRate;                        /* +0x0f0 images par seconde (0 : animation figée) */
    ubiU8 ucFlagModifState;                   /* +0x0f1 */
    ubiU8 aPad0f2[2];
    ubiS32 lDrawMaskInit;                     /* +0x0f4 */
    ubiS32 lDrawMask;                         /* +0x0f8 */
    ubiS32 lLastComputeFrame;                 /* +0x0fc */
    MAT_tdstTransformation stLastEventGlobalPosition; /* +0x100 */
    ubiU8 bAnimMatrixChanged;                 /* +0x154 */
    ubiU8 ucUserEventFlags;                   /* +0x155 */
    ubiU8 ucBrainComputationFrequency;        /* +0x156 */
    ubiS8 cBrainCounter;                      /* +0x157 */
    ubiU16 uwBrainMainCounter;                /* +0x158 */
    ubiU8 ucTransparency;                     /* +0x15a */
    ubiU8 bDiscreetSpeed;                     /* +0x15b */
    MTH3D_tdstVector stLightDirForDynamicShadow; /* +0x15c */
    ubiU8 ucIsShadowClosed;                   /* +0x168 */
    ubiU8 ucShadowRecLevel;                   /* +0x169 */
    ubiU8 ucLightComputationFrequency;        /* +0x16a */
    ubiS8 cLightCounter;                      /* +0x16b */
    MTH3D_tdstVector stSHWDeformationVector;  /* +0x16c */
    MTH_tdxReal xSHWHeight;                   /* +0x178 taille de l'ombre (supposé) */
    MTH_tdxReal xDistNoInterpol;              /* +0x17c */
    MTH_tdxReal xDistNoMorphing;              /* +0x180 */
    MTH_tdxReal xDistNoDEnv;                  /* +0x184 */
    tdstSubAnimInUseList stSubAnimInUse;      /* +0x188 animations secondaires en cours (hForSubAnimInUseArray) */
    struct CINE_tdstCineActor_ *h_CurrentCineActor; /* +0x194 acteur de cinématique en cours (non nul : forcer
                                                 l'envoi à l'affichage, supposé) */
    struct GLI_tdstMaterial_ *a_hSkinMaterial[C_lMaxSkinMaterials]; /* +0x198 matériaux à texture animée */
    ubiU32 ulNbSkinMaterials;                 /* +0x1a8 */
    ubiS16 a_wSkinIndex[C_lMaxSkinMaterials]; /* +0x1ac image de la texture animée de chaque matériau */
} tdst3dData;
R3_CHECK_OFFSET(tdst3dData, h_Family, 0x14);
R3_CHECK_OFFSET(tdst3dData, p_stGLIObjectAbsoluteMatrix, 0x6c);
R3_CHECK_OFFSET(tdst3dData, xCurrentFrame, 0x70);
R3_CHECK_OFFSET(tdst3dData, wSizeOfArrayOfElts3d, 0x82);
R3_CHECK_OFFSET(tdst3dData, h_WantedState, 0x88);
R3_CHECK_OFFSET(tdst3dData, ucFlagEndState, 0x90);
R3_CHECK_OFFSET(tdst3dData, ucFlagEndOfAnim, 0x91);
R3_CHECK_OFFSET(tdst3dData, hArrayOfChannels, 0x94);
R3_CHECK_OFFSET(tdst3dData, hFirstActiveChannel, 0x9c);
R3_CHECK_OFFSET(tdst3dData, p_stArrayOfElts3d, 0xa0);
R3_CHECK_OFFSET(tdst3dData, a2_stDeformation, 0xb4);
R3_CHECK_OFFSET(tdst3dData, hMorphChannelList, 0xc4);
R3_CHECK_OFFSET(tdst3dData, ulStartTime, 0xc8);
R3_CHECK_OFFSET(tdst3dData, xShadowQuality, 0xec);
R3_CHECK_OFFSET(tdst3dData, uwNbEngineFrameSinceLastMechEvent, 0xee);
R3_CHECK_OFFSET(tdst3dData, ucFrameRate, 0xf0);
R3_CHECK_OFFSET(tdst3dData, lDrawMask, 0xf8);
R3_CHECK_OFFSET(tdst3dData, lLastComputeFrame, 0xfc);
R3_CHECK_OFFSET(tdst3dData, stLastEventGlobalPosition, 0x100);
R3_CHECK_OFFSET(tdst3dData, ucUserEventFlags, 0x155);
R3_CHECK_OFFSET(tdst3dData, bDiscreetSpeed, 0x15b);
R3_CHECK_OFFSET(tdst3dData, ucShadowRecLevel, 0x169);
R3_CHECK_OFFSET(tdst3dData, cLightCounter, 0x16b);
R3_CHECK_OFFSET(tdst3dData, xSHWHeight, 0x178);
R3_CHECK_OFFSET(tdst3dData, xDistNoDEnv, 0x184);
R3_CHECK_OFFSET(tdst3dData, stSubAnimInUse, 0x188);
R3_CHECK_OFFSET(tdst3dData, h_CurrentCineActor, 0x194);
R3_CHECK_OFFSET(tdst3dData, a_hSkinMaterial, 0x198);
R3_CHECK_OFFSET(tdst3dData, ulNbSkinMaterials, 0x1a8);
R3_CHECK_OFFSET(tdst3dData, a_wSkinIndex, 0x1ac);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(tdst3dData) == 436, "tdst3dData");
#endif

/* =====================================================================================================
 * Autres blocs de l'objet moteur
 * ===================================================================================================== */

/* Dynamique (template struct_tdstDynam_) */
typedef struct tdstDynam {
    DNM_stDynamics *p_stDynamics;             /* +0x00 */
    void *p_stParsingDatas;                   /* +0x04 */
    ubiU32 eUsedMechanics;                    /* +0x08 DNM_tdeMechanicsID */
} tdstDynam;

/* Chemin d'un perso (template struct_tdstMSWay_) */
typedef struct tdstMSWay {
    WP_tdstGraph *m_hPath;                    /* +0x00 */
    ubiS32 m_lIndex;                          /* +0x04 point courant */
    char m_bIsCircular;                       /* +0x08 */
} tdstMSWay;

/* Lumière d'un perso (template struct_tdstMSLight_) */
typedef struct tdstMSLight {
    ubiU8 bLocalLight;                        /* +0x00 lumière allumée */
    ubiU8 bOnlyLocalLight;                    /* +0x01 */
    ubiU8 bGiroPhare;                         /* +0x02 gyrophare */
    ubiU8 bPulsing;                           /* +0x03 */
    MTH3D_tdstVector stOffsetVect;            /* +0x04 */
    MTH3D_tdstVector stAngle;                 /* +0x10 */
    MTH_tdxReal xStepGiro;                    /* +0x1c */
    MTH_tdxReal xStepPulse;                   /* +0x20 */
    MTH_tdxReal xMaxRangePulse;               /* +0x24 */
    MTH_tdxReal xGiroAngle;                   /* +0x28 */
    struct GLI_tdstLight *p_stLight;          /* +0x2c */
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

/* Son d'un perso (template struct_tdstMSSound_) */
typedef struct tdstMSSound {
    ubiS32 lSaturationDistance;               /* +0x00 (RollOffParam) */
    ubiS32 lBackGroundDistance;               /* +0x04 */
    ubiU8 ucRollOffFlag;                      /* +0x08 (octet de _RollOffParam ; sauvegardé comme un char) */
    ubiU8 aUnknown09[3];
    HIE_tdstSuperObject *hMechaCharacter;     /* +0x0c */
} tdstMSSound;

/* Micro d'un perso (template struct_tdstMicro_) */
typedef struct tdstMicro {
    MAT_tdstTransformation *hMicroMatrix;     /* +0x00 */
    ubiU8 bIsActive;                          /* +0x04 */
} tdstMicro;

/* Informations de secteur d'un perso (template struct_tdstSectInfo_, confirmé par le code) */
typedef struct tdstSectInfo {
    HIE_tdstSuperObject *hCurrentSector;      /* +0x00 secteur où se trouve le perso */
    SECT_tdstListOfSOCharacters *hNodeInSector; /* +0x04 maillon dans la liste des persos du secteur */
    MTH3D_tdstVector stPreviousPosition;      /* +0x08 */
    HIE_tdstSuperObject *hSectorSynchroCharacter; /* +0x14 */
} tdstSectInfo;
R3_CHECK_OFFSET(tdstSectInfo, hSectorSynchroCharacter, 0x14);

/* =====================================================================================================
 * Objet moteur (template tdstEngineObject, confirmé par le code) : rangé dans hLinkedObject du super-objet
 * ===================================================================================================== */
struct tdstEngineObject {
    tdst3dData *h_3dData;                     /* +0x00 */
    tdstStandardGame *h_StandardGame;         /* +0x04 */
    tdstDynam *h_Dynam;                       /* +0x08 */
    tdstBrain *h_Brain;                       /* +0x0c */
    tdstCineinfo *h_Cineinfo;                 /* +0x10 non nul pour une caméra */
    tdstCollSet *h_CollSet;                   /* +0x14 */
    tdstMSWay *h_MSWay;                       /* +0x18 */
    tdstMSLight *h_MSLight;                   /* +0x1c */
    tdstSectInfo *h_SectInfo;                 /* +0x20 */
    tdstMicro *h_Micro;                       /* +0x24 */
    tdstMSSound *h_MSSound;                   /* +0x28 */
};
R3_CHECK_OFFSET(tdstEngineObject, h_Brain, 0x0c);
R3_CHECK_OFFSET(tdstEngineObject, h_CollSet, 0x14);
R3_CHECK_OFFSET(tdstEngineObject, h_SectInfo, 0x20);
R3_CHECK_OFFSET(tdstEngineObject, h_MSSound, 0x28);

/* Objet moteur d'un super-objet perso */
#define M_hEngineObject(hSO) ((tdstEngineObject *)(hSO)->hLinkedObject)
#define M_hStdGame(hSO) (M_hEngineObject(hSO)->h_StandardGame)

/* =====================================================================================================
 * Objets « always » (persos générés) et persos toujours actifs
 * ===================================================================================================== */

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

/* Table des objets « always » (template tdstAlways ; GAM_g_stAlways) */
typedef struct tdstAlways {
    ubiU32 ulMaxNumberOfAlways;               /* +0x00 nombre d'emplacements */
    tdstAlwaysModelList *hFirstElement;       /* +0x04 modèles */
    void *hLastElement;                       /* +0x08 */
    ubiS32 lNumberOfElements;                 /* +0x0c */
    HIE_tdstSuperObject *d_stAlwaysSuperObject; /* +0x10 super-objets des emplacements (hLinkedObject nul : libre) */
    void *d_stAlwaysEngineObjectInit;         /* +0x14 */
    HIE_tdstSuperObject **d_hAlwaysGenerator; /* +0x18 générateur de chaque emplacement (nul : libre) */
} tdstAlways;
R3_CHECK_OFFSET(tdstAlways, d_stAlwaysSuperObject, 0x10);
R3_CHECK_OFFSET(tdstAlways, d_hAlwaysGenerator, 0x18);

#define C_lAlwaysPersonalTypeBase 0x10000     /* otObjectPersonalType d'un objet « always » : base + indice */

/* Ancres LST2 (premier, dernier, nombre) désignées par le hFather des maillons. Dans le code, ces ancres sont des
 * champs consécutifs d'une structure plus grande (tdstEngineStructure.hFirstFamily…, tdstAlways.hFirstElement…) ;
 * dans les zones, le hFather d'un maillon désigne une telle ancre (templates struct_LST2_tdstAnchorTo…). Types
 * décrits pour le chargeur natif (tools/loader/schema/objets.py), non utilisés par le code. */
typedef struct tdstAnchorToFamilyList {
    tdstFamilyList *hFirstElement;            /* +0x00 */
    tdstFamilyList *hLastElement;             /* +0x04 */
    ubiS32 lNumberOfElements;                 /* +0x08 */
} tdstAnchorToFamilyList;

typedef struct tdstAnchorToAlwaysActiveCharacter {
    tdstAlwaysActiveCharacter *hFirstElement; /* +0x00 */
    tdstAlwaysActiveCharacter *hLastElement;  /* +0x04 */
    ubiS32 lNumberOfElements;                 /* +0x08 */
} tdstAnchorToAlwaysActiveCharacter;

typedef struct tdstAnchorToAlwaysModelList {
    tdstAlwaysModelList *hFirstElement;       /* +0x00 */
    tdstAlwaysModelList *hLastElement;        /* +0x04 */
    ubiS32 lNumberOfElements;                 /* +0x08 */
} tdstAnchorToAlwaysModelList;

/* =====================================================================================================
 * Liens d'un super-objet plate-forme (template tdstSuperObjectLinks : MAT_tdstTransformation y fait 0x50 octets ;
 * d'après le code (nombre lu à +0x58, tableau à +0x60) elle en fait 0x54 et tout ce qui suit est décalé de +4)
 * ===================================================================================================== */
typedef struct tdstSuperObjectLinks {
    HIE_tdstSuperObject *h_SPORef;            /* +0x00 */
    MAT_tdstTransformation stPOS_SPO_Init;    /* +0x04 position initiale de la plate-forme */
    ubiU32 ulNbLinkedObjects;                 /* +0x58 */
    ubiU32 ulNbLinksAllocated;                /* +0x5c */
    void **d_hLinkedObj;                      /* +0x60 objets liés */
    ubiS32 *d_eTypeOfLinkedObj;               /* +0x64 */
    MAT_tdstTransformation *d_stPOS_InitOfLinkedObj; /* +0x68 */
    void *d_ePersistenceOfLinkedObj;          /* +0x6c */
} tdstSuperObjectLinks;
R3_CHECK_OFFSET(tdstSuperObjectLinks, ulNbLinkedObjects, 0x58);
R3_CHECK_OFFSET(tdstSuperObjectLinks, d_hLinkedObj, 0x60);
R3_CHECK_OFFSET(tdstSuperObjectLinks, d_stPOS_InitOfLinkedObj, 0x68);

/* =====================================================================================================
 * Événements d'animation
 * ===================================================================================================== */

/* Description d'un événement (pas de template ; champs d'après le code) */
typedef struct tdstEventDescription {
    union {                                   /* +0x00 */
        ubiS32 lValue;                        /* numéro d'événement de cinématique ou utilisateur ; pour un son,
                                                 identifiant dans le fichier (avant la retouche du chargement) */
        void *hSoundEvent;                    /* son (ucTypeOfEvent 0) : adresse de l'événement sonore, écrite au
                                                 chargement (SND_fn_pstGetBlockEventFromId, PLD_fn_vLoadFix /
                                                 PLD_fn_vLoadLevel, décalages d_ulSoundEventOffsets) */
    };
    ubiU8 ucTypeOfEvent;                      /* +0x04 */
    ubiU8 ucSoundType;                        /* +0x05 */
    ubiU8 ucFirstCall;                        /* +0x06 0xFF : joué aussi à la désinitialisation (supposé) */
    ubiU8 ucPeriod;                           /* +0x07 valeur rechargée dans le compteur après lecture */
    ubiS32 lSoundParam;                       /* +0x08 */
} tdstEventDescription;
R3_CHECK_OFFSET(tdstEventDescription, ucFirstCall, 0x06);

/* Événement d'une animation (12 octets) */
typedef struct tdstEvent {
    tdstEventDescription *p_stDescription;    /* +0x00 */
    ubiU8 aUnknown04[2];
    ubiU16 uwFrame;                           /* +0x06 image de l'événement */
    ubiU16 uwChannel;                         /* +0x08 */
    ubiU16 bHasChannel;                       /* +0x0a */
} tdstEvent;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(tdstEvent) == 12, "tdstEvent");
#endif

#endif
