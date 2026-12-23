/*
 * cine.h — module CINE (cinématiques : acteurs animés et sons de début et de fin).
 * Dispositions d'après les accès du code.
 * EN: cine.h — CINE module (cinematics: animated actors and start and end sounds).
 * Layouts from the code's accesses.
 */
#ifndef R3_CINE_H
#define R3_CINE_H

#include "../platform/r3_base.h"
#include "../gam/gam.h"

/* Sons d'un acteur de cinématique : quatre canaux (supposés : voix, bruitage, ambiance, musique)
 * EN: Sounds of a cinematic actor: four channels (assumed: voice, sound effects, ambience, music) */
#define CINE_C_lNbSoundChannels 4

/* Objet attaché à un canal d'un acteur de cinématique : sa matrice globale suit celle du canal (supposé)
 * EN: Object attached to a channel of a cinematic actor: its global matrix follows that of the channel (assumed) */
/* Ancienne vue de l'état de cinématique (+0x114), plus lue : ulUnknown04 est tdstState.p_stAnim. À retirer
 * avec les tables de port/loader/.
 * EN: Old view of the cinematic state (+0x114), no longer read: ulUnknown04 is tdstState.p_stAnim. To be
 * removed along with the tables of port/loader/. */
typedef struct CINE_tdstEndInfo_ {
    ubiU32 ulUnknown00;
    ubiU32 ulUnknown04;                       /* +0x04 tdstState.p_stAnim */
} CINE_tdstEndInfo_;

struct CINE_tdstChannelLinkAnchor_;
typedef struct CINE_tdstChannelLink_ {
    HIE_tdstSuperObject *hSuperObject;        /* +0x00 objet attaché (ignoré si nul)
                                               * EN: +0x00 attached object (ignored if null) */
    ubiS32 lChannel;                          /* +0x04 canal du perso | EN: +0x04 character channel */
    struct CINE_tdstChannelLink_ *p_stNext;   /* +0x08 maillon LST2 : suivant, | EN: +0x08 LST2 link: next, */
    struct CINE_tdstChannelLink_ *p_stPrev;   /* +0x0c précédent (relevé dans les zones, non lu par le code),
                                               * EN: +0x0c previous (found in the zones, not read by the code), */
    struct CINE_tdstChannelLinkAnchor_ *p_stFather; /* +0x10 ancre (CINE_tdstCineActor_.p_stFirstChannelLink)
                                                     * EN: +0x10 anchor (CINE_tdstCineActor_.p_stFirstChannelLink) */
} CINE_tdstChannelLink_;

/* Ancre LST2 des objets attachés, incluse dans CINE_tdstCineActor_ à +0x178 (p_stFirstChannelLink…) : cible des
 * p_stFather. Type décrit pour le chargeur natif (tools/loader/schema), non utilisé par le code.
 * EN: LST2 anchor of the attached objects, included in CINE_tdstCineActor_ at +0x178 (p_stFirstChannelLink…):
 * target of the p_stFather. Type described for the native loader (tools/loader/schema), not used by the code. */
typedef struct CINE_tdstChannelLinkAnchor_ {
    CINE_tdstChannelLink_ *p_stFirst;         /* +0x00 */
    CINE_tdstChannelLink_ *p_stLast;          /* +0x04 */
    ubiS32 lNumber;                           /* +0x08 */
} CINE_tdstChannelLinkAnchor_;
R3_CHECK_OFFSET(CINE_tdstChannelLink_, p_stNext, 0x08);
R3_CHECK_OFFSET(CINE_tdstChannelLink_, p_stFather, 0x10);

typedef struct CINE_tdstCineActor_ {
    ubiU32 ulUnknown000;                      /* +0x000 (lu comme hNextBrother quand l'acteur sert d'animation
                                                 secondaire : voir fn_vLaunchEngineCinematics)
                                                 EN: +0x000 (read as hNextBrother when the actor serves as a
                                                 secondary
                                                 animation: see fn_vLaunchEngineCinematics) */
    tdstAnim3d *p_stAnim;                     /* +0x004 animation jouée par l'acteur
                                               * EN: +0x004 animation played by the actor */
    void *hSubAnimInUse;                      /* +0x008 animation secondaire jouée (tdstSubAnimInUse ; mode
                                                 bSubAnimMode)
                                                 EN: +0x008 secondary animation played (tdstSubAnimInUse; mode
                                                 bSubAnimMode) */
    ubiU8 aUnknown00c[0x10c - 0x0c];
    tdstEngineObject *p_stEngineObject;       /* +0x10c (objet moteur : h_StandardGame lu à +4)
                                               * EN: +0x10c (engine object: h_StandardGame read at +4) */
    tdstState *hEndState;                     /* +0x110 état imposé en fin de cinématique (supposé)
                                               * EN: +0x110 state forced at the end of the cinematic (assumed) */
    union {
        tdstState *hCineState;                /* +0x114 état qui porte l'animation de la cinématique (son
                                                 animation est remise à nul à la fin)
                                                 EN: +0x114 state carrying the cinematic's animation (its
                                                 animation is reset to null at the end) */
        struct CINE_tdstEndInfo_ *p_stEndInfo; /* ancien nom, plus lu : à retirer avec les tables de port/loader/
                                                * EN: old name, no longer read: to be removed along with the
                                                * tables of port/loader/ */
    };
    ubiU8 aUnknown118[0x11c - 0x118];
    ubiU8 bResetCustomBit16;                  /* +0x11c effacer le bit 0x10000 de ulCustomBits en fin (supposé)
                                               * EN: +0x11c clear bit 0x10000 of ulCustomBits at the end (assumed) */
    ubiU8 bResetCustomBit15;                  /* +0x11d effacer le bit 0x8000 en fin (supposé)
                                               * EN: +0x11d clear bit 0x8000 at the end (assumed) */
    ubiU8 bKeepCustomBit16;                   /* +0x11e non nul : ne pas toucher au bit 0x10000 (supposé)
                                               * EN: +0x11e nonzero: do not touch bit 0x10000 (assumed) */
    ubiU8 bKeepCustomBit15;                   /* +0x11f non nul : ne pas toucher au bit 0x8000 (supposé)
                                               * EN: +0x11f nonzero: do not touch bit 0x8000 (assumed) */
    ubiU8 ucRepeatAnimation;                  /* +0x120 répétitions de l'animation | EN: +0x120 animation repetitions */
    signed char scSpeed;                      /* +0x121 vitesse de l'animation | EN: +0x121 animation speed */
    ubiU8 bSnapAtBegin;                       /* +0x122 placer le perso sur hSnapSuperObject au lancement
                                               * EN: +0x122 place the character on hSnapSuperObject at launch */
    ubiU8 ucPad123;
    HIE_tdstSuperObject *hSnapSuperObject;    /* +0x124 */
    ubiU8 bSnapToChannel;                     /* +0x128 recaler le perso sur un canal en fin (supposé)
                                               * EN: +0x128 snap the character back onto a channel at the end
                                               * (assumed) */
    ubiU8 ucPad129;
    ubiU16 uwChannel;                         /* +0x12a canal de recalage | EN: +0x12a snap channel */
    ubiU8 bPlaying;                           /* +0x12c acteur en cours de lecture (supposé)
                                               * EN: +0x12c actor being played (assumed) */
    ubiU8 bSubAnimMode;                       /* +0x12d l'acteur joue une animation secondaire (supposé)
                                               * EN: +0x12d the actor plays a secondary animation (assumed) */
    ubiU8 bChangeIntelBegin;                  /* +0x12e */
    ubiU8 ucPad12f;
    tdstComport *p_stIntelBegin;              /* +0x130 comportement d'intelligence imposé au lancement
                                               * EN: +0x130 intelligence behavior forced at launch */
    ubiU8 bChangeReflexBegin;                 /* +0x134 */
    ubiU8 aPad135[3];
    union {
        tdstComport *p_stReflexBegin;         /* +0x138 comportement de réflexe imposé au lancement (testé aussi,
                                                 sic, avant le changement de réflexe de fin : voir
                                                 CINE_CheckEndCineActor)
                                                 EN: +0x138 reflex behavior forced at launch (also tested,
                                                 sic, before the end reflex change: see
                                                 CINE_CheckEndCineActor) */
        void *p_vUnknown138;                  /* ancien nom, plus lu : à retirer avec les tables de port/loader/
                                               * EN: old name, no longer read: to be removed along with the
                                               * tables of port/loader/ */
    };
    ubiU8 bChangeIntelComport;                /* +0x13c */
    ubiU8 aPad13d[3];
    tdstComport *p_stIntelComport;            /* +0x140 comportement d'intelligence imposé en fin
                                               * EN: +0x140 intelligence behavior forced at the end */
    ubiU8 bChangeReflexComport;               /* +0x144 */
    ubiU8 aPad145[3];
    tdstComport *p_stReflexComport;           /* +0x148 comportement de réflexe imposé en fin
                                               * EN: +0x148 reflex behavior forced at the end */
    ubiU8 a_bBeginSound[CINE_C_lNbSoundChannels];  /* +0x14c voix, bruitage, ambiance, musique
                                                    * EN: +0x14c voice, sound effects, ambience, music */
    union {                                   /* +0x150 événements sonores : identifiant dans le fichier, adresse
                                                 après la retouche du chargement (SND_fn_pstGetBlockEventFromId,
                                                 décalages d_ulSoundEventOffsets)
                                                 EN: +0x150 sound events: identifier in the file, address
                                                 after the load-time fixup (SND_fn_pstGetBlockEventFromId,
                                                 offsets d_ulSoundEventOffsets) */
        ubiS32 a_lBeginSoundEvent[CINE_C_lNbSoundChannels];
        void *a_hBeginSoundEvent[CINE_C_lNbSoundChannels];
    };
    ubiU8 a_bEndSound[CINE_C_lNbSoundChannels];    /* +0x160 */
    union {                                   /* +0x164 (idem) | EN: +0x164 (same) */
        ubiS32 a_lEndSoundEvent[CINE_C_lNbSoundChannels];
        void *a_hEndSoundEvent[CINE_C_lNbSoundChannels];
    };
    struct CINE_tdstCine_ *p_stCine;          /* +0x174 cinématique de l'acteur (relevé dans les zones : la même que
                                                 p_stFather) : reçoit les événements de cinématique des animations
                                                 (fn_vPlayEvent)
                                                 EN: +0x174 the actor's cinematic (found in the zones: the same as
                                                 p_stFather): receives the cinematic events of the animations
                                                 (fn_vPlayEvent) */
    struct CINE_tdstChannelLink_ *p_stFirstChannelLink; /* +0x178 objets attachés aux canaux du perso (ancre LST2 :
                                                 premier,
                                                 EN: +0x178 objects attached to the character's channels (LST2
                                                 anchor:
                                                 first, */
    struct CINE_tdstChannelLink_ *p_stLastChannelLink; /* +0x17c dernier (relevé), | EN: +0x17c last (found), */
    ubiS32 lNbChannelLinks;                   /* +0x180 nombre (supposé)) | EN: +0x180 count (assumed)) */
    struct CINE_tdstCineActor_ *p_stNext;     /* +0x184 maillon LST2 : suivant, | EN: +0x184 LST2 link: next, */
    struct CINE_tdstCineActor_ *p_stPrev;     /* +0x188 précédent (relevé dans les zones, non lu par le code),
                                               * EN: +0x188 previous (found in the zones, not read by the code), */
    struct CINE_tdstCine_ *p_stFather;        /* +0x18c cinématique (relevé) | EN: +0x18c cinematic (found) */
} CINE_tdstCineActor_;
R3_CHECK_OFFSET(CINE_tdstCineActor_, hSubAnimInUse, 0x008);
R3_CHECK_OFFSET(CINE_tdstCineActor_, p_stEngineObject, 0x10c);
R3_CHECK_OFFSET(CINE_tdstCineActor_, hCineState, 0x114);
R3_CHECK_OFFSET(CINE_tdstCineActor_, hSnapSuperObject, 0x124);
R3_CHECK_OFFSET(CINE_tdstCineActor_, p_stIntelBegin, 0x130);
R3_CHECK_OFFSET(CINE_tdstCineActor_, p_stReflexBegin, 0x138);
R3_CHECK_OFFSET(CINE_tdstCineActor_, bPlaying, 0x12c);
R3_CHECK_OFFSET(CINE_tdstCineActor_, uwChannel, 0x12a);
R3_CHECK_OFFSET(CINE_tdstCineActor_, p_stIntelComport, 0x140);
R3_CHECK_OFFSET(CINE_tdstCineActor_, p_stReflexComport, 0x148);
R3_CHECK_OFFSET(CINE_tdstCineActor_, a_lBeginSoundEvent, 0x150);
R3_CHECK_OFFSET(CINE_tdstCineActor_, a_lEndSoundEvent, 0x164);
R3_CHECK_OFFSET(CINE_tdstCineActor_, p_stCine, 0x174);
R3_CHECK_OFFSET(CINE_tdstCineActor_, lNbChannelLinks, 0x180);
R3_CHECK_OFFSET(CINE_tdstCineActor_, p_stFather, 0x18c);
R3_CHECK_OFFSET(CINE_tdstCineActor_, p_stFirstChannelLink, 0x178);
R3_CHECK_OFFSET(CINE_tdstCineActor_, p_stNext, 0x184);

typedef struct CINE_tdstCine_ {
    CINE_tdstCineActor_ *p_stFirstActor;      /* +0x00 ancre LST2 des acteurs : premier,
                                               * EN: +0x00 LST2 anchor of the actors: first, */
    CINE_tdstCineActor_ *p_stLastActor;       /* +0x04 dernier (relevé dans les zones, non lu par le code),
                                               * EN: +0x04 last (found in the zones, not read by the code), */
    ubiS32 lNbActors;                         /* +0x08 nombre (supposé) | EN: +0x08 count (assumed) */
    struct CINE_tdstCine_ *p_stNext;          /* +0x0c maillon LST2 : suivant, | EN: +0x0c LST2 link: next, */
    struct CINE_tdstCine_ *p_stPrev;          /* +0x10 précédent (relevé), | EN: +0x10 previous (found), */
    struct CINE_tdstCineList_ *p_stFather;    /* +0x14 liste (relevé) | EN: +0x14 list (found) */
    ubiU8 bLaunched;                          /* +0x18 mis à 1 par fn_vLaunchEngineCinematics (supposé : lancée)
                                               * EN: +0x18 set to 1 by fn_vLaunchEngineCinematics (assumed: launched) */
    ubiU8 aPad19[3];
    ubiU32 ulLastEvent;                       /* +0x1c dernier événement de cinématique d'une animation (fn_vPlayEvent),
                                                 lu et remis à 0 par l'IA (fonction 239) ; remis à 0 au lancement
                                                 EN: +0x1c last cinematic event of an animation (fn_vPlayEvent),
                                                 read and reset to 0 by the AI (function 239); reset to 0 at launch */
    char szName[32];                          /* +0x20 nom (longueur supposée) | EN: +0x20 name (assumed length) */
} CINE_tdstCine_;
R3_CHECK_OFFSET(CINE_tdstCine_, p_stNext, 0x0c);
R3_CHECK_OFFSET(CINE_tdstCine_, ulLastEvent, 0x1c);
R3_CHECK_OFFSET(CINE_tdstCine_, p_stFather, 0x14);

typedef struct CINE_tdstCineList_ {
    CINE_tdstCine_ *p_stFirst;                /* +0x00 ancre LST2 : premier, | EN: +0x00 LST2 anchor: first, */
    CINE_tdstCine_ *p_stLast;                 /* +0x04 dernier (relevé dans les zones, non lu par le code),
                                               * EN: +0x04 last (found in the zones, not read by the code), */
    ubiS32 lNbCines;                          /* +0x08 nombre (supposé) | EN: +0x08 count (assumed) */
    MAT_tdstTransformation stChannelMatrix;   /* +0x0c matrice globale du canal d'élément de type 6 (PLA_fn_vDoFrame),
                                                 première colonne divisée par l'échelle X ; rôle supposé : caméra
                                                 EN: +0x0c global matrix of the channel of element of type 6
                                                 (PLA_fn_vDoFrame),
                                                 first column divided by the X scale; assumed role: camera */
    HIE_tdstSuperObject *hCameraActor;        /* +0x60 acteur dont le canal de caméra est imposé
                                               * (stChannelMatrix) ; NULL quand il finit
                                               * EN: +0x60 actor whose camera channel is forced
                                               * (stChannelMatrix); NULL when it finishes */
} CINE_tdstCineList_;
R3_CHECK_OFFSET(CINE_tdstCineList_, lNbCines, 0x08);
R3_CHECK_OFFSET(CINE_tdstCineList_, stChannelMatrix, 0x0c);
R3_CHECK_OFFSET(CINE_tdstCineList_, hCameraActor, 0x60);

CINE_tdstCine_ *CINE_fn_hGetCineAtIndex(ubiS32 lIndex);
ubiS32 CINE_SendRequestsBeginSounds(CINE_tdstCineActor_ *p_stActor);
ubiS32 CINE_SendRequestsEndSounds(CINE_tdstCineActor_ *p_stActor);
void *CINE_fn_pResetCineList(void);
ACP_tdxBool CINE_fn_bIsCinePlaying(CINE_tdstCine_ *p_stCine);
void fn_vLaunchEngineCinematics(CINE_tdstCine_ *p_stCine);

CINE_tdstCine_ *CINE_fn_pFindCine(char *szName);
/* Fonctions du module pas encore recompilées | EN: Functions of the module not yet rewritten */
void CINE_CheckEndCineActor(CINE_tdstCineActor_ *p_stActor);

/* Fonctions d'autres modules pas encore recompilées | EN: Functions of other modules not yet rewritten */
ubiU32 PLA_fn_bSetNewState(HIE_tdstSuperObject *hSO, tdstState *p_stState, ubiU8 ucA, ubiU8 ucB, ubiU8 ucC,
                           ubiU32 ulD, MTH_tdxReal xE, ubiU8 ucF);
ubiU8 fn_ucChangeComportIntell(tdstIntelligence *p_stIntell, tdstComport *p_stComport);
DNM_stDynamics *fn_p_stDynamGetDynamics(tdstDynam *p_stDynam);
void MEC_vImposeRotationMatrix(DNM_stDynamics *p_stDyn, MAT_tdstTransformation *p_stT);
ubiS32 SND_fn_vSetPan(ubiS32 lPan);   /* ne renvoie rien : r3 laissé par la fonction
                                       * EN: returns nothing: r3 left by the function */
HIE_tdstSuperObject *fn_h_StandardGameGetSuperObject(tdstStandardGame *p_stStandardGame);
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucBlockId);
void fn_vInitAllSubEvents(HIE_tdstSuperObject *hSO, tdstSubAnimInUse *p_stSubAnim);
void fn_vSetAnimInState(tdstState *h_State, tdstAnim3d *p_stAnim);
void fn_vSetNextStateInState(tdstState *h_State, tdstState *h_NextState);
void fn_vSetRepeatAnimationInState(tdstState *h_State, ubiU8 ucRepeat);
void fn_vSetSpeedInState(tdstState *h_State, signed char scSpeed);
void fn_vInternalChangeComportProcedure(tdstIntelligence *p_stIntell, tdstComport *p_stComport, ubiU8 bKeepGoing);
ubiS32 SND_fn_s32SendRequestSound(R3_intptr_t lObject, R3_intptr_t lVoice, ubiS32 lType, void *hEvent, ubiS32 lPriority,
                                  void (*p_fnCallback)(ubiS32));

#endif
