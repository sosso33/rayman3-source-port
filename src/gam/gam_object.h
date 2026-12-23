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
 *
 * EN: gam_object.h — GAM module: engine object of a character (tdstEngineObject) and its blocks: standard game,
 * 3D data (states, families, object tables, channels, animations), dynamics, path, light, sound, microphone,
 * sector; "always" objects; platform links; animation events.
 *
 * Types only (no functions): included by all modules that read an engine object. The brain (tdstBrain) is in
 * src/ai/ai.h, the collision set (tdstCollSet) in src/cs/cs_types.h, the camera information (tdstCineinfo)
 * in src/cam/cam_types.h, the mechanics (DNM_stDynamics) in src/dnm/dnm_types.h.
 * Layouts from the code (the templates of include/r3_templates.h are pointed out when they differ); fields
 * named after the templates, otherwise "assumed".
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
struct GLI_tdstLight;                                   /* src/gli (opaque ici) | EN: src/gli (opaque here) */
typedef struct SECT_tdstListOfSOCharacters SECT_tdstListOfSOCharacters; /* src/sect/sect.h */
typedef struct SECT_tdstListOfDNMLights SECT_tdstListOfDNMLights;       /* src/sect/sect.h */
struct GLI_tdstMaterial_;                               /* src/gli/gli.h */
struct CINE_tdstCineActor_;                             /* src/cine/cine.h */

/* =====================================================================================================
 * Jeu standard (template struct_tdstStandardGame_, confirmé par le code)
 * =====================================================================================================
 * EN: =====================================================================================================
 * Standard game (template struct_tdstStandardGame_, confirmed by the code)
 * ===================================================================================================== */
typedef struct tdstStandardGame {
    ubiS32 otObjectFamilyType;                /* +0x00 (-1 : perso non valide, supposé)
                                               * EN: +0x00 (-1: character not valid, assumed) */
    ubiS32 otObjectModelType;                 /* +0x04 */
    ubiS32 otObjectPersonalType;              /* +0x08 >= 0x10000 : perso « always » (indice + 0x10000)
                                               * EN: +0x08 >= 0x10000: "always" character (index + 0x10000) */
    HIE_tdstSuperObject *h_SuperObject;       /* +0x0c */
    ubiU8 eInitFlagWhenOutOfZone;             /* +0x10 */
    ubiU8 eInitFlagWhenDeadOrTaken;           /* +0x11 */
    ubiU8 aPad12[2];
    ubiU32 ulLastTrame;                       /* +0x14 dernière trame traitée (comparée à
                                                 tdstEngineStructure.ulTrameNumber)
                                                 EN: +0x14 last frame processed (compared to
                                                 tdstEngineStructure.ulTrameNumber) */
    ubiU32 ulCapabilities;                    /* +0x18 */
    ubiU8 ucTractionFactor;                   /* +0x1c */
    ubiU8 ucHitPoints;                        /* +0x1d */
    ubiU8 ucHitPointsMax;                     /* +0x1e */
    ubiU8 ucHitPointsMaxMax;                  /* +0x1f */
    ubiU32 ulCustomBits;                      /* +0x20 */
    ubiU32 ulAICustomBits;                    /* +0x24 bits 32 à 63 (supposé) | EN: +0x24 bits 32 to 63 (assumed) */
    ubiU8 ucPlatFormType;                     /* +0x28 non nul : le perso a un père à empiler avant lui, et il
                                                 est inséré en tête des listes (supposé)
                                                 EN: +0x28 nonzero: the character has a father to stack before it,
                                                 and it
                                                 is inserted at the head of the lists (assumed) */
    ubiU8 ucMiscFlags;                        /* +0x29 C_ucMiscFlag… (src/ai_engine), GAM_C_ucFlag… */
    ubiU8 ucTransparencyZoneMin;              /* +0x2a */
    ubiU8 ucTransparencyZoneMax;              /* +0x2b */
    ubiU32 ulSaveCustomBits;                  /* +0x2c */
    ubiU32 ulSaveAICustomBits;                /* +0x30 */
    ubiU8 ucSaveHitPoints;                    /* +0x34 points de vie initiaux | EN: +0x34 initial hit points */
    ubiU8 ucSaveHitPointsMax;                 /* +0x35 */
    ubiU8 ucSaveMiscFlags;                    /* +0x36 */
    ubiU8 ucTooFarLimit;                      /* +0x37 distance au-delà de laquelle le perso est trop loin
                                               * EN: +0x37 distance beyond which the character is too far */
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
 * =====================================================================================================
 * EN: =====================================================================================================
 * Animations (tables loaded by PLA/PLD)
 * ===================================================================================================== */

/* Animation 3D (16 octets ; vue partielle) | EN: 3D animation (16 bytes; partial view) */
typedef struct tdstAnim3d {
    ubiU16 uwNumberOfFrames;                  /* +0x00 */
    ubiU8 ucFrameRate;                        /* +0x02 images par seconde (supposé)
                                               * EN: +0x02 frames per second (assumed) */
    ubiU8 ucNumberOfChannels;                 /* +0x03 nombre de canaux (taille du tableau d'éléments 3D)
                                               * EN: +0x03 number of channels (size of the 3D element array) */
    void *p_stEvents;                         /* +0x04 (supposé) | EN: +0x04 (assumed) */
    void *p_stMorphData;                      /* +0x08 données de morphing, nul si aucune ; libéré avec une
                                                 animation intermédiaire (supposé)
                                                 EN: +0x08 morphing data, null if none; freed with an
                                                 intermediate animation (assumed) */
    ubiU16 uwA3dIndex;                        /* +0x0c indice dans la table A3D (ou des transitions)
                                               * EN: +0x0c index in the A3D table (or of transitions) */
    ubiU8 ucNbEvents;                         /* +0x0e */
    ubiU8 bIsInterAnim;                       /* +0x0f animation intermédiaire, lissée (interpolée)
                                               * EN: +0x0f intermediate animation, smoothed (interpolated) */
} tdstAnim3d;
R3_CHECK_OFFSET(tdstAnim3d, p_stMorphData, 0x08);
R3_CHECK_OFFSET(tdstAnim3d, bIsInterAnim, 0x0f);

/* Élément 3D d'une image (6 octets ; seul le canal de morphing est connu)
 * EN: 3D element of a frame (6 bytes; only the morphing channel is known) */
typedef struct tdstElement3d {
    ubiU16 uwObjectAndFlag;                   /* +0x00 bits 15-1 : objet de la trame (NTTO, 0x7FFF : aucun) ;
                                                 bit 0 : mis à 1 par fn_vUpdateFrame (supposé : élément à jour)
                                                 EN: +0x00 bits 15-1: object of the frame (NTTO, 0x7FFF: none);
                                                 bit 0: set to 1 by fn_vUpdateFrame (assumed: element up to date) */
    ubiU8 ucMorphChannel;                     /* +0x02 canal (numéro de tâche de morphing, supposé)
                                               * EN: +0x02 channel (morphing task number, assumed) */
    ubiU8 ucObjectType;                       /* +0x03 type de l'objet (octet bas des drapeaux NTTO ; 2 : aucun)
                                               * EN: +0x03 object type (low byte of the NTTO flags; 2: none) */
    ubiU8 ucObjectByte4;                      /* +0x04 octet +4 de l'entrée NTTO (rôle inconnu)
                                               * EN: +0x04 byte +4 of the NTTO entry (unknown role) */
    ubiU8 ucSubAnimParam;                     /* +0x05 0 (animation), 255 (aucun objet) ou paramètre d'animation
                                                 secondaire (supposé)
                                                 EN: +0x05 0 (animation), 255 (no object) or secondary animation
                                                 parameter (assumed) */
} tdstElement3d;

/* Animation secondaire d'une famille (maillon de tdstFamilyList.hFirstSubAnim)
 * EN: Secondary animation of a family (link of tdstFamilyList.hFirstSubAnim) */
typedef struct tdstSubAnim {
    struct tdstSubAnim *hNextBrother;         /* +0x00 */
    tdstAnim3d *p_stAnim;                     /* +0x04 */
} tdstSubAnim;

typedef struct tdstSubAnimInUse tdstSubAnimInUse;

/* Ancre de la liste des animations secondaires en cours (LST2 : premier, dernier, nombre)
 * EN: Anchor of the list of running secondary animations (LST2: first, last, count) */
typedef struct tdstSubAnimInUseList {
    tdstSubAnimInUse *hFirstElement;          /* +0x00 */
    tdstSubAnimInUse *hLastElement;           /* +0x04 */
    ubiS32 lNumberOfElements;                 /* +0x08 */
} tdstSubAnimInUseList;

/* Animation secondaire en cours sur un perso (40 octets) | EN: Secondary animation running on a character (40 bytes) */
struct tdstSubAnimInUse {
    tdstSubAnimInUse *hNextBrother;           /* +0x00 */
    tdstSubAnimInUse *hPrevBrother;           /* +0x04 */
    tdstSubAnimInUseList *hFather;            /* +0x08 */
    tdstSubAnim *hSubAnim;                    /* +0x0c */
    ubiU8 *d_ucEventCounters;                 /* +0x10 compteur de chaque événement | EN: +0x10 counter of each event */
    ubiU32 ulStartTime;                       /* +0x14 */
    ubiU32 ulCustomBits;                      /* +0x18 */
    ubiU32 ulStopAtEnd;                       /* +0x1c (supposé) | EN: +0x1c (assumed) */
    MTH_tdxReal xCurrentFrame;                /* +0x20 image courante (au départ : image de départ, supposé)
                                               * EN: +0x20 current frame (at start: start frame, assumed) */
    ubiU8 ucNextEvent;                        /* +0x24 */
    ubiU8 ucMode;                             /* +0x25 (supposé) | EN: +0x25 (assumed) */
    ubiU8 ucPriority;                         /* +0x26 (supposé) | EN: +0x26 (assumed) */
};
R3_CHECK_OFFSET(tdstSubAnimInUse, d_ucEventCounters, 0x10);
R3_CHECK_OFFSET(tdstSubAnimInUse, xCurrentFrame, 0x20);
R3_CHECK_OFFSET(tdstSubAnimInUse, ucPriority, 0x26);

/* =====================================================================================================
 * États, transitions, familles, tables d'objets
 * =====================================================================================================
 * EN: =====================================================================================================
 * States, transitions, families, object tables
 * ===================================================================================================== */

/* État d'animation d'une famille. Le template tdstState met hPrevBrother et hFather en +0x04 et +0x08 ; d'après le
 * code la liste des états n'a qu'un lien (suivant) et p_stAnim suit directement : tout est décalé de -8.
 * EN: Animation state of a family. The tdstState template puts hPrevBrother and hFather at +0x04 and +0x08;
 * according to the code the state list has only one link (next) and p_stAnim follows directly: everything is
 * shifted by -8. */
struct tdstState {
    tdstState *hNextBrother;                  /* +0x00 */
    tdstAnim3d *p_stAnim;                     /* +0x04 nul pour un état sans animation
                                               * EN: +0x04 null for a state without animation */
    void *hFirstTransition;                   /* +0x08 transitions (ancre : premier, dernier, nombre)
                                               * EN: +0x08 transitions (anchor: first, last, count) */
    void *hLastTransition;                    /* +0x0c */
    ubiS32 lNbTransitions;                    /* +0x10 */
    void *hFirstProhibited;                   /* +0x14 états interdits (ancre ; maillon : suivant, état)
                                               * EN: +0x14 forbidden states (anchor; link: next, state) */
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
 * lu par fn_hIfExistTransitionalWithTargetState, état d'arrivée lu par fn_hGetStateToGoInTransition (lwz 8(r3)).
 * EN: Transition of a state (16 bytes). The tdstTransition template puts hPrevBrother and hFather at +0x04 and
 * +0x08; according to the code, as for states, everything after hNextBrother is shifted by -8: link (next,
 * target) read by fn_hIfExistTransitionalWithTargetState, arrival state read by
 * fn_hGetStateToGoInTransition (lwz 8(r3)). */
typedef struct tdstTransition {
    struct tdstTransition *hNextBrother;      /* +0x00 */
    tdstState *h_TargetState;                 /* +0x04 */
    tdstState *h_StateToGo;                   /* +0x08 */
    ubiU8 ucLinkingType;                      /* +0x0c */
} tdstTransition;
R3_CHECK_OFFSET(tdstTransition, h_StateToGo, 0x08);
R3_CHECK_OFFSET(tdstTransition, ucLinkingType, 0x0c);

/* Élément d'une table d'objets (20 octets) | EN: Element of an object table (20 bytes) */
typedef struct tdstObjectsTableElement {
    MTH3D_tdstVector *p_stCustomZoom;         /* +0x00 */
    void *h_Target;                           /* +0x04 objet physique (peut être nul)
                                               * EN: +0x04 physical object (may be null) */
    ubiU32 ulChannelNumber;                   /* +0x08 */
    ubiU16 wTypeOfTarget;                     /* +0x0c (0 ou 4 : objet visuel, supposé)
                                               * EN: +0x0c (0 or 4: visual object, assumed) */
    ubiU8 ucPhoneme;                          /* +0x0e */
    ubiU8 ucIntensity;                        /* +0x0f */
    ubiU8 ucExpression;                       /* +0x10 */
    ubiU8 aPad11[3];
} tdstObjectsTableElement;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(tdstObjectsTableElement) == 20, "tdstObjectsTableElement");
#endif

/* Table d'objets (maillon de la liste des tables d'une famille). Le template tdstObjectsTablesList met
 * hPrevBrother et hFather en +0x04 et +0x08 ; d'après le code, tout ce qui suit hNextBrother est décalé de -8.
 * EN: Object table (link of the list of tables of a family). The tdstObjectsTablesList template puts
 * hPrevBrother and hFather at +0x04 and +0x08; according to the code, everything after hNextBrother is
 * shifted by -8. */
typedef struct tdstObjectsTablesList {
    struct tdstObjectsTablesList *hNextBrother; /* +0x00 */
    tdstObjectsTableElement *d_stObjectsTable; /* +0x04 */
    tdstObjectsTableElement *d_stInitObjectsTable; /* +0x08 */
    ubiU16 wNumberOfElement;                  /* +0x0c */
    ubiU16 wZDxUsed;                          /* +0x0e bit 1 : la table contient des zones ZDE
                                               * EN: +0x0e bit 1: the table contains ZDE zones */
} tdstObjectsTablesList;
R3_CHECK_OFFSET(tdstObjectsTablesList, d_stObjectsTable, 0x04);
R3_CHECK_OFFSET(tdstObjectsTablesList, wZDxUsed, 0x0e);

#define C_wZDxUsed_Zde 0x0002

/* Famille de persos (template tdstFamily, confirmé par le code)
 * EN: Family of characters (template tdstFamily, confirmed by the code) */
struct tdstFamilyList {
    tdstFamilyList *hNextBrother;             /* +0x00 */
    void *hPrevBrother;                       /* +0x04 */
    void *hFather;                            /* +0x08 */
    ubiS32 otObjectFamilyType;                /* +0x0c */
    tdstState *hFirstState;                   /* +0x10 états de la famille (hForStateArray : premier, dernier,
                                               * EN: +0x10 states of the family (hForStateArray: first, last, */
    tdstState *hLastState;                    /* +0x14 nombre) | EN: +0x14 count) */
    ubiS32 lNbStates;                         /* +0x18 */
    tdstSubAnim *hFirstSubAnim;               /* +0x1c animations secondaires (hForSubAnimArray)
                                               * EN: +0x1c secondary animations (hForSubAnimArray) */
    tdstSubAnim *hLastSubAnim;                /* +0x20 */
    ubiU32 ulNbSubAnim;                       /* +0x24 */
    tdstObjectsTablesList *h_DefaultObjectsTable; /* +0x28 */
    tdstObjectsTablesList *hFirstObjectsTable; /* +0x2c tables d'objets (ancre : premier, dernier, nombre)
                                                * EN: +0x2c object tables (anchor: first, last, count) */
    tdstObjectsTablesList *hLastObjectsTable; /* +0x30 */
    ubiS32 lNbObjectsTables;                  /* +0x34 */
    void *hBoundingVolume;                    /* +0x38 */
    void *ax_stLipsSynchValues;               /* +0x3c */
    ubiU32 ulNumberLipSynchValues;            /* +0x40 */
    ubiS32 lLipsChannel;                      /* +0x44 canal des lèvres (-1 : aucun, supposé)
                                               * EN: +0x44 lips channel (-1: none, assumed) */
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
 * =====================================================================================================
 * EN: =====================================================================================================
 * Animation channels and morphing list
 * ===================================================================================================== */

/* Canal d'animation (template tdstAChannel, 140 octets) | EN: Animation channel (template tdstAChannel, 140 bytes) */
struct tdstAChannel {
    HIE_tdstSuperObject *hSuperObject;        /* +0x00 super-objet animé par le canal (template hSupObject)
                                               * EN: +0x00 superobject animated by the channel (template hSupObject) */
    HIE_tdstSuperObject *hZoomSuperObject;    /* +0x04 nul si aucun (template hZoomSupObject)
                                               * EN: +0x04 null if none (template hZoomSupObject) */
    tdstAChannel *hNextActiveChannel;         /* +0x08 */
    tdstAChannel *hFatherChannel;             /* +0x0c */
    ubiU8 a_stInterpolatedPositions[0x88 - 0x10]; /* +0x10 deux positions interpolées
                                                   * EN: +0x10 two interpolated positions */
    ubiU8 ucNbInterpolatedPositions;          /* +0x88 */
    ubiU8 bControlled;                        /* +0x89 canal piloté par l'IA (fn_vTakeControlOfChannel)
                                               * EN: +0x89 channel driven by the AI (fn_vTakeControlOfChannel) */
    ubiU8 bLipControlled;                     /* +0x8a canal piloté pour la synchronisation labiale
                                               * EN: +0x8a channel driven for lip synchronization */
    ubiU8 bActive;                            /* +0x8b canal actif (1 à la création)
                                               * EN: +0x8b active channel (1 at creation) */
};
R3_CHECK_OFFSET(tdstAChannel, hNextActiveChannel, 0x08);
R3_CHECK_OFFSET(tdstAChannel, bLipControlled, 0x8a);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(tdstAChannel) == 140, "tdstAChannel");
#endif

/* Élément de la liste de morphing d'un perso (vue partielle)
 * EN: Element of the morphing list of a character (partial view) */
typedef struct tdstMorphElement {
    struct tdstMorphElement *hNextBrother;    /* +0x00 */
    struct tdstMorphElement *hPrevBrother;    /* +0x04 */
    struct tdstMorphList *hFather;            /* +0x08 */
    ubiU16 uwChannel;                        /* +0x0c canal (liste triée par canal croissant)
                                              * EN: +0x0c channel (list sorted by increasing channel) */
    ubiS16 wIndex;                            /* +0x0e */
} tdstMorphElement;

/* Liste de morphing (ancre LST2 : son premier mot fait office de hNextBrother d'un maillon)
 * EN: Morphing list (LST2 anchor: its first word serves as the hNextBrother of a link) */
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
 * =====================================================================================================
 *
 * EN: =====================================================================================================
 * 3D data (template tdst3dData). Differences from the template, according to the code: stGLIObjectMatrix
 * (MAT_tdstTransformation, +0x18) and stLastEventGlobalPosition are 0x54 bytes and not 0x50 (see
 * src/mat/mat.h), hence a shift of +4 then +8; the running secondary animations are a 12-byte anchor at
 * +0x188. Size 436 bytes.
 * ===================================================================================================== */
#define C_lMaxSkinMaterials 4

typedef struct tdst3dData {
    tdstState *h_InitialState;                /* +0x000 */
    tdstState *h_CurrentState;                /* +0x004 */
    tdstState *h_FirstStateOfAction;          /* +0x008 premier état de l'action en cours (remis à 0 au début
                                                 d'une action)
                                                 EN: +0x008 first state of the current action (reset to 0 at the
                                                 start
                                                 of an action) */
    tdstObjectsTablesList *h_InitialObjectsTable; /* +0x00c */
    tdstObjectsTablesList *h_CurrentObjectsTable; /* +0x010 */
    tdstFamilyList *h_Family;                 /* +0x014 */
    MAT_tdstTransformation stGLIObjectMatrix; /* +0x018 */
    MAT_tdstTransformation *p_stGLIObjectAbsoluteMatrix; /* +0x06c matrice globale du super-objet
                                                          * EN: +0x06c global matrix of the superobject */
    MTH_tdxReal xCurrentFrame;                /* +0x070 image courante de l'animation
                                               * EN: +0x070 current frame of the animation */
    ubiU8 ucRepeatAnimation;                  /* +0x074 */
    ubiU8 ucNextEvent;                        /* +0x075 prochain événement de l'animation (0xFF : aucun)
                                               * EN: +0x075 next event of the animation (0xFF: none) */
    ubiU8 aPad076[2];
    ubiU8 *d_ucEventActivation;               /* +0x078 compteur de chaque événement (0 : à jouer, 0xFF : jamais)
                                               * EN: +0x078 counter of each event (0: to play, 0xFF: never) */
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
    tdstAChannel *hFirstActiveChannel;        /* +0x09c canaux actifs (chaînés par hNextActiveChannel)
                                               * EN: +0x09c active channels (chained by hNextActiveChannel) */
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
    tdstMorphList *hMorphChannelList;         /* +0x0c4 canaux en morphing | EN: +0x0c4 channels being morphed */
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
    ubiS16 xShadowQuality;                    /* +0x0ec type d'ombre (3 : ombre dynamique, supposé)
                                               * EN: +0x0ec shadow type (3: dynamic shadow, assumed) */
    ubiU16 uwNbEngineFrameSinceLastMechEvent; /* +0x0ee */
    ubiU8 ucFrameRate;                        /* +0x0f0 images par seconde (0 : animation figée)
                                               * EN: +0x0f0 frames per second (0: frozen animation) */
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
    MTH_tdxReal xSHWHeight;                   /* +0x178 taille de l'ombre (supposé)
                                               * EN: +0x178 shadow size (assumed) */
    MTH_tdxReal xDistNoInterpol;              /* +0x17c */
    MTH_tdxReal xDistNoMorphing;              /* +0x180 */
    MTH_tdxReal xDistNoDEnv;                  /* +0x184 */
    tdstSubAnimInUseList stSubAnimInUse;      /* +0x188 animations secondaires en cours (hForSubAnimInUseArray)
                                               * EN: +0x188 running secondary animations (hForSubAnimInUseArray) */
    struct CINE_tdstCineActor_ *h_CurrentCineActor; /* +0x194 acteur de cinématique en cours (non nul : forcer
                                                 l'envoi à l'affichage, supposé)
                                                 EN: +0x194 current cinematic actor (non-null: force
                                                 sending to display, assumed) */
    struct GLI_tdstMaterial_ *a_hSkinMaterial[C_lMaxSkinMaterials]; /* +0x198 matériaux à texture animée
                                                                     * EN: +0x198 materials with animated texture */
    ubiU32 ulNbSkinMaterials;                 /* +0x1a8 */
    ubiS16 a_wSkinIndex[C_lMaxSkinMaterials]; /* +0x1ac image de la texture animée de chaque matériau
                                               * EN: +0x1ac frame of the animated texture of each material */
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
 * =====================================================================================================
 * EN: =====================================================================================================
 * Other blocks of the engine object
 * ===================================================================================================== */

/* Dynamique (template struct_tdstDynam_) | EN: Dynamics (template struct_tdstDynam_) */
typedef struct tdstDynam {
    DNM_stDynamics *p_stDynamics;             /* +0x00 */
    void *p_stParsingDatas;                   /* +0x04 */
    ubiU32 eUsedMechanics;                    /* +0x08 DNM_tdeMechanicsID */
} tdstDynam;

/* Chemin d'un perso (template struct_tdstMSWay_) | EN: Path of a character (template struct_tdstMSWay_) */
typedef struct tdstMSWay {
    WP_tdstGraph *m_hPath;                    /* +0x00 */
    ubiS32 m_lIndex;                          /* +0x04 point courant | EN: +0x04 current point */
    char m_bIsCircular;                       /* +0x08 */
} tdstMSWay;

/* Lumière d'un perso (template struct_tdstMSLight_) | EN: Light of a character (template struct_tdstMSLight_) */
typedef struct tdstMSLight {
    ubiU8 bLocalLight;                        /* +0x00 lumière allumée | EN: +0x00 lit light */
    ubiU8 bOnlyLocalLight;                    /* +0x01 */
    ubiU8 bGiroPhare;                         /* +0x02 gyrophare | EN: +0x02 rotating beacon */
    ubiU8 bPulsing;                           /* +0x03 */
    MTH3D_tdstVector stOffsetVect;            /* +0x04 */
    MTH3D_tdstVector stAngle;                 /* +0x10 */
    MTH_tdxReal xStepGiro;                    /* +0x1c */
    MTH_tdxReal xStepPulse;                   /* +0x20 */
    MTH_tdxReal xMaxRangePulse;               /* +0x24 */
    MTH_tdxReal xGiroAngle;                   /* +0x28 */
    struct GLI_tdstLight *p_stLight;          /* +0x2c */
    void *p_stVisuLight;                      /* +0x30 */
    SECT_tdstListOfDNMLights *hLightInSector; /* +0x34 maillon dans la liste des lumières du secteur
                                               * EN: +0x34 link in the list of lights of the sector */
    ubiU8 ucNbRLIUse;                         /* +0x38 */
    ubiU8 ucFirstRLI;                         /* +0x39 */
    ubiU8 ucSecondRLI;                        /* +0x3a */
    ubiU8 ucPad3b;
    MTH_tdxReal xBlendPercent;                /* +0x3c */
} tdstMSLight;
R3_CHECK_OFFSET(tdstMSLight, p_stLight, 0x2c);
R3_CHECK_OFFSET(tdstMSLight, xBlendPercent, 0x3c);

/* Son d'un perso (template struct_tdstMSSound_) | EN: Sound of a character (template struct_tdstMSSound_) */
typedef struct tdstMSSound {
    ubiS32 lSaturationDistance;               /* +0x00 (RollOffParam) */
    ubiS32 lBackGroundDistance;               /* +0x04 */
    ubiU8 ucRollOffFlag;                      /* +0x08 (octet de _RollOffParam ; sauvegardé comme un char)
                                               * EN: +0x08 (byte of _RollOffParam; saved as a char) */
    ubiU8 aUnknown09[3];
    HIE_tdstSuperObject *hMechaCharacter;     /* +0x0c */
} tdstMSSound;

/* Micro d'un perso (template struct_tdstMicro_) | EN: Microphone of a character (template struct_tdstMicro_) */
typedef struct tdstMicro {
    MAT_tdstTransformation *hMicroMatrix;     /* +0x00 */
    ubiU8 bIsActive;                          /* +0x04 */
} tdstMicro;

/* Informations de secteur d'un perso (template struct_tdstSectInfo_, confirmé par le code)
 * EN: Sector information of a character (template struct_tdstSectInfo_, confirmed by the code) */
typedef struct tdstSectInfo {
    HIE_tdstSuperObject *hCurrentSector;      /* +0x00 secteur où se trouve le perso
                                               * EN: +0x00 sector where the character is */
    SECT_tdstListOfSOCharacters *hNodeInSector; /* +0x04 maillon dans la liste des persos du secteur
                                                 * EN: +0x04 link in the list of characters of the sector */
    MTH3D_tdstVector stPreviousPosition;      /* +0x08 */
    HIE_tdstSuperObject *hSectorSynchroCharacter; /* +0x14 */
} tdstSectInfo;
R3_CHECK_OFFSET(tdstSectInfo, hSectorSynchroCharacter, 0x14);

/* =====================================================================================================
 * Objet moteur (template tdstEngineObject, confirmé par le code) : rangé dans hLinkedObject du super-objet
 * =====================================================================================================
 * EN: =====================================================================================================
 * Engine object (template tdstEngineObject, confirmed by the code): stored in hLinkedObject of the superobject
 * ===================================================================================================== */
struct tdstEngineObject {
    tdst3dData *h_3dData;                     /* +0x00 */
    tdstStandardGame *h_StandardGame;         /* +0x04 */
    tdstDynam *h_Dynam;                       /* +0x08 */
    tdstBrain *h_Brain;                       /* +0x0c */
    tdstCineinfo *h_Cineinfo;                 /* +0x10 non nul pour une caméra | EN: +0x10 nonzero for a camera */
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

/* Objet moteur d'un super-objet perso | EN: Engine object of a character superobject */
#define M_hEngineObject(hSO) ((tdstEngineObject *)(hSO)->hLinkedObject)
#define M_hStdGame(hSO) (M_hEngineObject(hSO)->h_StandardGame)

/* =====================================================================================================
 * Objets « always » (persos générés) et persos toujours actifs
 * =====================================================================================================
 * EN: =====================================================================================================
 * "Always" objects (generated characters) and always-active characters
 * ===================================================================================================== */

/* Maillon de la liste des persos toujours actifs (template tdstAlwaysActiveCharacter)
 * EN: Link of the list of always-active characters (template tdstAlwaysActiveCharacter) */
typedef struct tdstAlwaysActiveCharacter {
    struct tdstAlwaysActiveCharacter *hNextBrother; /* +0x00 */
    void *hPrevBrother;                       /* +0x04 */
    void *hFather;                            /* +0x08 */
    HIE_tdstSuperObject *hAlwActSuperObject;  /* +0x0c */
    ubiU8 bDynamicAlwaysActive;               /* +0x10 */
} tdstAlwaysActiveCharacter;

/* Maillon de la liste des modèles « always » (template tdstAlwaysModelList)
 * EN: Link of the list of "always" models (template tdstAlwaysModelList) */
typedef struct tdstAlwaysModelList {
    struct tdstAlwaysModelList *hNextBrother; /* +0x00 */
    void *hPrevBrother;                       /* +0x04 */
    void *hFather;                            /* +0x08 */
    ubiS32 otObjectModelType;                 /* +0x0c */
    tdstEngineObject *p_stAlwaysObject;       /* +0x10 objet moteur du modèle | EN: +0x10 engine object of the model */
} tdstAlwaysModelList;

/* Table des objets « always » (template tdstAlways ; GAM_g_stAlways)
 * EN: Table of "always" objects (template tdstAlways; GAM_g_stAlways) */
typedef struct tdstAlways {
    ubiU32 ulMaxNumberOfAlways;               /* +0x00 nombre d'emplacements | EN: +0x00 number of slots */
    tdstAlwaysModelList *hFirstElement;       /* +0x04 modèles | EN: +0x04 models */
    void *hLastElement;                       /* +0x08 */
    ubiS32 lNumberOfElements;                 /* +0x0c */
    HIE_tdstSuperObject *d_stAlwaysSuperObject; /* +0x10 super-objets des emplacements (hLinkedObject nul : libre)
                                                 * EN: +0x10 superobjects of the slots (hLinkedObject null: free) */
    void *d_stAlwaysEngineObjectInit;         /* +0x14 */
    HIE_tdstSuperObject **d_hAlwaysGenerator; /* +0x18 générateur de chaque emplacement (nul : libre)
                                               * EN: +0x18 generator of each slot (null: free) */
} tdstAlways;
R3_CHECK_OFFSET(tdstAlways, d_stAlwaysSuperObject, 0x10);
R3_CHECK_OFFSET(tdstAlways, d_hAlwaysGenerator, 0x18);

#define C_lAlwaysPersonalTypeBase 0x10000     /* otObjectPersonalType d'un objet « always » : base + indice
                                               * EN: otObjectPersonalType of an "always" object: base + index */

/* Ancres LST2 (premier, dernier, nombre) désignées par le hFather des maillons. Dans le code, ces ancres sont des
 * champs consécutifs d'une structure plus grande (tdstEngineStructure.hFirstFamily…, tdstAlways.hFirstElement…) ;
 * dans les zones, le hFather d'un maillon désigne une telle ancre (templates struct_LST2_tdstAnchorTo…). Types
 * décrits pour le chargeur natif (tools/loader/schema/objets.py), non utilisés par le code.
 * EN: LST2 anchors (first, last, count) designated by the hFather of the links. In the code, these anchors are
 * consecutive fields of a larger structure (tdstEngineStructure.hFirstFamily…, tdstAlways.hFirstElement…);
 * in the zones, the hFather of a link designates such an anchor (templates struct_LST2_tdstAnchorTo…). Types
 * described for the native loader (tools/loader/schema/objets.py), not used by the code. */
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
 * =====================================================================================================
 * EN: =====================================================================================================
 * Links of a platform superobject (template tdstSuperObjectLinks: MAT_tdstTransformation is 0x50 bytes there;
 * according to the code (count read at +0x58, array at +0x60) it is 0x54 and everything after is shifted by +4)
 * ===================================================================================================== */
typedef struct tdstSuperObjectLinks {
    HIE_tdstSuperObject *h_SPORef;            /* +0x00 */
    MAT_tdstTransformation stPOS_SPO_Init;    /* +0x04 position initiale de la plate-forme
                                               * EN: +0x04 initial position of the platform */
    ubiU32 ulNbLinkedObjects;                 /* +0x58 */
    ubiU32 ulNbLinksAllocated;                /* +0x5c */
    void **d_hLinkedObj;                      /* +0x60 objets liés | EN: +0x60 linked objects */
    ubiS32 *d_eTypeOfLinkedObj;               /* +0x64 */
    MAT_tdstTransformation *d_stPOS_InitOfLinkedObj; /* +0x68 */
    void *d_ePersistenceOfLinkedObj;          /* +0x6c */
} tdstSuperObjectLinks;
R3_CHECK_OFFSET(tdstSuperObjectLinks, ulNbLinkedObjects, 0x58);
R3_CHECK_OFFSET(tdstSuperObjectLinks, d_hLinkedObj, 0x60);
R3_CHECK_OFFSET(tdstSuperObjectLinks, d_stPOS_InitOfLinkedObj, 0x68);

/* =====================================================================================================
 * Événements d'animation
 * =====================================================================================================
 * EN: =====================================================================================================
 * Animation events
 * ===================================================================================================== */

/* Description d'un événement (pas de template ; champs d'après le code)
 * EN: Description of an event (no template; fields from the code) */
typedef struct tdstEventDescription {
    union {                                   /* +0x00 */
        ubiS32 lValue;                        /* numéro d'événement de cinématique ou utilisateur ; pour un son,
                                                 identifiant dans le fichier (avant la retouche du chargement)
                                                 EN: cinematic or user event number; for a sound, identifier in the
                                                 file (before the load-time fixup) */
        void *hSoundEvent;                    /* son (ucTypeOfEvent 0) : adresse de l'événement sonore, écrite au
                                                 chargement (SND_fn_pstGetBlockEventFromId, PLD_fn_vLoadFix /
                                                 PLD_fn_vLoadLevel, décalages d_ulSoundEventOffsets)
                                                 EN: sound (ucTypeOfEvent 0): address of the sound event, written at
                                                 loading (SND_fn_pstGetBlockEventFromId, PLD_fn_vLoadFix /
                                                 PLD_fn_vLoadLevel, offsets d_ulSoundEventOffsets) */
    };
    ubiU8 ucTypeOfEvent;                      /* +0x04 */
    ubiU8 ucSoundType;                        /* +0x05 */
    ubiU8 ucFirstCall;                        /* +0x06 0xFF : joué aussi à la désinitialisation (supposé)
                                               * EN: +0x06 0xFF: also played at deinitialization (assumed) */
    ubiU8 ucPeriod;                           /* +0x07 valeur rechargée dans le compteur après lecture
                                               * EN: +0x07 value reloaded into the counter after reading */
    ubiS32 lSoundParam;                       /* +0x08 */
} tdstEventDescription;
R3_CHECK_OFFSET(tdstEventDescription, ucFirstCall, 0x06);

/* Événement d'une animation (12 octets) | EN: Event of an animation (12 bytes) */
typedef struct tdstEvent {
    tdstEventDescription *p_stDescription;    /* +0x00 */
    ubiU8 aUnknown04[2];
    ubiU16 uwFrame;                           /* +0x06 image de l'événement | EN: +0x06 frame of the event */
    ubiU16 uwChannel;                         /* +0x08 */
    ubiU16 bHasChannel;                       /* +0x0a */
} tdstEvent;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(tdstEvent) == 12, "tdstEvent");
#endif

#endif
