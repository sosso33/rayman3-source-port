/*
 * cine.h — module CINE (cinématiques : acteurs animés et sons de début et de fin).
 * Dispositions d'après les accès du code.
 */
#ifndef R3_CINE_H
#define R3_CINE_H

#include "../platform/r3_base.h"
#include "../gam/gam.h"

/* Sons d'un acteur de cinématique : quatre canaux (supposés : voix, bruitage, ambiance, musique) */
#define CINE_C_lNbSoundChannels 4

/* Objet attaché à un canal d'un acteur de cinématique : sa matrice globale suit celle du canal (supposé) */
/* Ancienne vue de l'état de cinématique (+0x114), gardée pour src/ai_engine/cine_v7.c : ulUnknown04 est
 * tdstState.p_stAnim. À retirer quand ce fichier lira hCineState. */
typedef struct CINE_tdstEndInfo_ {
    ubiU32 ulUnknown00;
    ubiU32 ulUnknown04;                       /* +0x04 tdstState.p_stAnim */
} CINE_tdstEndInfo_;

struct CINE_tdstChannelLinkAnchor_;
typedef struct CINE_tdstChannelLink_ {
    HIE_tdstSuperObject *hSuperObject;        /* +0x00 objet attaché (ignoré si nul) */
    ubiS32 lChannel;                          /* +0x04 canal du perso */
    struct CINE_tdstChannelLink_ *p_stNext;   /* +0x08 maillon LST2 : suivant, */
    struct CINE_tdstChannelLink_ *p_stPrev;   /* +0x0c précédent (relevé dans les zones, non lu par le code), */
    struct CINE_tdstChannelLinkAnchor_ *p_stFather; /* +0x10 ancre (CINE_tdstCineActor_.p_stFirstChannelLink) */
} CINE_tdstChannelLink_;

/* Ancre LST2 des objets attachés, incluse dans CINE_tdstCineActor_ à +0x178 (p_stFirstChannelLink…) : cible des
 * p_stFather. Type décrit pour le chargeur natif (tools/loader/schema), non utilisé par le code. */
typedef struct CINE_tdstChannelLinkAnchor_ {
    CINE_tdstChannelLink_ *p_stFirst;         /* +0x00 */
    CINE_tdstChannelLink_ *p_stLast;          /* +0x04 */
    ubiS32 lNumber;                           /* +0x08 */
} CINE_tdstChannelLinkAnchor_;
R3_CHECK_OFFSET(CINE_tdstChannelLink_, p_stNext, 0x08);
R3_CHECK_OFFSET(CINE_tdstChannelLink_, p_stFather, 0x10);

typedef struct CINE_tdstCineActor_ {
    ubiU32 ulUnknown000;                      /* +0x000 (lu comme hNextBrother quand l'acteur sert d'animation
                                                 secondaire : voir fn_vLaunchEngineCinematics) */
    tdstAnim3d *p_stAnim;                     /* +0x004 animation jouée par l'acteur */
    void *hSubAnimInUse;                      /* +0x008 animation secondaire jouée (tdstSubAnimInUse ; mode
                                                 bSubAnimMode) */
    ubiU8 aUnknown00c[0x10c - 0x0c];
    tdstEngineObject *p_stEngineObject;       /* +0x10c (objet moteur : h_StandardGame lu à +4) */
    tdstState *hEndState;                     /* +0x110 état imposé en fin de cinématique (supposé) */
    union {
        tdstState *hCineState;                /* +0x114 état qui porte l'animation de la cinématique (son
                                                 animation est remise à nul à la fin) */
        struct CINE_tdstEndInfo_ *p_stEndInfo; /* ancien nom, encore lu par src/ai_engine/cine_v7.c (à retirer) */
    };
    ubiU8 aUnknown118[0x11c - 0x118];
    ubiU8 bResetCustomBit16;                  /* +0x11c effacer le bit 0x10000 de ulCustomBits en fin (supposé) */
    ubiU8 bResetCustomBit15;                  /* +0x11d effacer le bit 0x8000 en fin (supposé) */
    ubiU8 bKeepCustomBit16;                   /* +0x11e non nul : ne pas toucher au bit 0x10000 (supposé) */
    ubiU8 bKeepCustomBit15;                   /* +0x11f non nul : ne pas toucher au bit 0x8000 (supposé) */
    ubiU8 ucRepeatAnimation;                  /* +0x120 répétitions de l'animation */
    signed char scSpeed;                      /* +0x121 vitesse de l'animation */
    ubiU8 bSnapAtBegin;                       /* +0x122 placer le perso sur hSnapSuperObject au lancement */
    ubiU8 ucPad123;
    HIE_tdstSuperObject *hSnapSuperObject;    /* +0x124 */
    ubiU8 bSnapToChannel;                     /* +0x128 recaler le perso sur un canal en fin (supposé) */
    ubiU8 ucPad129;
    ubiU16 uwChannel;                         /* +0x12a canal de recalage */
    ubiU8 bPlaying;                           /* +0x12c acteur en cours de lecture (supposé) */
    ubiU8 bSubAnimMode;                       /* +0x12d l'acteur joue une animation secondaire (supposé) */
    ubiU8 bChangeIntelBegin;                  /* +0x12e */
    ubiU8 ucPad12f;
    tdstComport *p_stIntelBegin;              /* +0x130 comportement d'intelligence imposé au lancement */
    ubiU8 bChangeReflexBegin;                 /* +0x134 */
    ubiU8 aPad135[3];
    union {
        tdstComport *p_stReflexBegin;         /* +0x138 comportement de réflexe imposé au lancement (testé aussi,
                                                 sic, avant le changement de réflexe de fin : voir
                                                 CINE_CheckEndCineActor) */
        void *p_vUnknown138;                  /* ancien nom, encore lu par src/ai_engine/cine_v7.c (à retirer) */
    };
    ubiU8 bChangeIntelComport;                /* +0x13c */
    ubiU8 aPad13d[3];
    tdstComport *p_stIntelComport;            /* +0x140 comportement d'intelligence imposé en fin */
    ubiU8 bChangeReflexComport;               /* +0x144 */
    ubiU8 aPad145[3];
    tdstComport *p_stReflexComport;           /* +0x148 comportement de réflexe imposé en fin */
    ubiU8 a_bBeginSound[CINE_C_lNbSoundChannels];  /* +0x14c voix, bruitage, ambiance, musique */
    union {                                   /* +0x150 événements sonores : identifiant dans le fichier, adresse
                                                 après la retouche du chargement (SND_fn_pstGetBlockEventFromId,
                                                 décalages d_ulSoundEventOffsets) */
        ubiS32 a_lBeginSoundEvent[CINE_C_lNbSoundChannels];
        void *a_hBeginSoundEvent[CINE_C_lNbSoundChannels];
    };
    ubiU8 a_bEndSound[CINE_C_lNbSoundChannels];    /* +0x160 */
    union {                                   /* +0x164 (idem) */
        ubiS32 a_lEndSoundEvent[CINE_C_lNbSoundChannels];
        void *a_hEndSoundEvent[CINE_C_lNbSoundChannels];
    };
    struct CINE_tdstCine_ *p_stCine;          /* +0x174 cinématique de l'acteur (relevé dans les zones : la même que
                                                 p_stFather) : reçoit les événements de cinématique des animations
                                                 (fn_vPlayEvent) */
    struct CINE_tdstChannelLink_ *p_stFirstChannelLink; /* +0x178 objets attachés aux canaux du perso (ancre LST2 :
                                                 premier, */
    struct CINE_tdstChannelLink_ *p_stLastChannelLink; /* +0x17c dernier (relevé), */
    ubiS32 lNbChannelLinks;                   /* +0x180 nombre (supposé)) */
    struct CINE_tdstCineActor_ *p_stNext;     /* +0x184 maillon LST2 : suivant, */
    struct CINE_tdstCineActor_ *p_stPrev;     /* +0x188 précédent (relevé dans les zones, non lu par le code), */
    struct CINE_tdstCine_ *p_stFather;        /* +0x18c cinématique (relevé) */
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
    CINE_tdstCineActor_ *p_stFirstActor;      /* +0x00 ancre LST2 des acteurs : premier, */
    CINE_tdstCineActor_ *p_stLastActor;       /* +0x04 dernier (relevé dans les zones, non lu par le code), */
    ubiS32 lNbActors;                         /* +0x08 nombre (supposé) */
    struct CINE_tdstCine_ *p_stNext;          /* +0x0c maillon LST2 : suivant, */
    struct CINE_tdstCine_ *p_stPrev;          /* +0x10 précédent (relevé), */
    struct CINE_tdstCineList_ *p_stFather;    /* +0x14 liste (relevé) */
    ubiU8 bLaunched;                          /* +0x18 mis à 1 par fn_vLaunchEngineCinematics (supposé : lancée) */
    ubiU8 aPad19[3];
    ubiU32 ulUnknown1c;                       /* +0x1c dernier événement de cinématique d'une animation (fn_vPlayEvent),
                                                 lu et remis à 0 par l'IA (fonction 239) ; remis à 0 au lancement */
    char szName[32];                          /* +0x20 nom (longueur supposée) */
} CINE_tdstCine_;
R3_CHECK_OFFSET(CINE_tdstCine_, p_stNext, 0x0c);
R3_CHECK_OFFSET(CINE_tdstCine_, ulUnknown1c, 0x1c);
R3_CHECK_OFFSET(CINE_tdstCine_, p_stFather, 0x14);

typedef struct CINE_tdstCineList_ {
    CINE_tdstCine_ *p_stFirst;                /* +0x00 ancre LST2 : premier, */
    CINE_tdstCine_ *p_stLast;                 /* +0x04 dernier (relevé dans les zones, non lu par le code), */
    ubiS32 lNbCines;                          /* +0x08 nombre (supposé) */
    MAT_tdstTransformation stChannelMatrix;   /* +0x0c matrice globale du canal d'élément de type 6 (PLA_fn_vDoFrame),
                                                 première colonne divisée par l'échelle X ; rôle supposé : caméra */
    HIE_tdstSuperObject *hUnknown60;          /* +0x60 super-objet oublié quand son acteur finit (supposé :
                                                 acteur suivi par la caméra) */
} CINE_tdstCineList_;
R3_CHECK_OFFSET(CINE_tdstCineList_, lNbCines, 0x08);
R3_CHECK_OFFSET(CINE_tdstCineList_, stChannelMatrix, 0x0c);
R3_CHECK_OFFSET(CINE_tdstCineList_, hUnknown60, 0x60);

CINE_tdstCine_ *CINE_fn_hGetCineAtIndex(ubiS32 lIndex);
ubiS32 CINE_SendRequestsBeginSounds(CINE_tdstCineActor_ *p_stActor);
ubiS32 CINE_SendRequestsEndSounds(CINE_tdstCineActor_ *p_stActor);
void *CINE_fn_pResetCineList(void);
ACP_tdxBool CINE_fn_bIsCinePlaying(CINE_tdstCine_ *p_stCine);
void fn_vLaunchEngineCinematics(CINE_tdstCine_ *p_stCine);

CINE_tdstCine_ *CINE_fn_pFindCine(char *szName);
/* Fonctions du module pas encore recompilées */
void CINE_CheckEndCineActor(CINE_tdstCineActor_ *p_stActor);

/* Fonctions d'autres modules pas encore recompilées */
ubiU32 PLA_fn_bSetNewState(HIE_tdstSuperObject *hSO, tdstState *p_stState, ubiU8 ucA, ubiU8 ucB, ubiU8 ucC,
                           ubiU32 ulD, MTH_tdxReal xE, ubiU8 ucF);
ubiU32 fn_ucChangeComportIntell(tdstIntelligence *p_stIntell, tdstComport *p_stComport);
DNM_stDynamics *fn_p_stDynamGetDynamics(tdstDynam *p_stDynam);
void MEC_vImposeRotationMatrix(DNM_stDynamics *p_stDyn, MAT_tdstTransformation *p_stT);
ubiS32 SND_fn_vSetPan(ubiS32 lPan);   /* ne renvoie rien : r3 laissé par la fonction */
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
