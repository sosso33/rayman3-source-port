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

/* Fin de cinématique d'un acteur : bloc de 12 octets (+0x110) */
typedef struct CINE_tdstEndInfo_ {
    ubiU32 ulUnknown00;
    ubiU32 ulUnknown04;                       /* +0x04 remis à 0 quand l'acteur a fini (supposé) */
} CINE_tdstEndInfo_;

typedef struct CINE_tdstCineActor_ {
    ubiU8 aUnknown000[0x08];
    void *hSubAnimInUse;                      /* +0x008 animation secondaire jouée (tdstSubAnimInUse ; supposé) */
    ubiU8 aUnknown00c[0x10c - 0x0c];
    tdstEngineObject *p_stEngineObject;       /* +0x10c (objet moteur : h_StandardGame lu à +4) */
    tdstState *hEndState;                     /* +0x110 état imposé en fin de cinématique (supposé) */
    CINE_tdstEndInfo_ *p_stEndInfo;           /* +0x114 (supposé) */
    ubiU8 aUnknown118[0x11c - 0x118];
    ubiU8 bResetCustomBit16;                  /* +0x11c effacer le bit 0x10000 de ulCustomBits en fin (supposé) */
    ubiU8 bResetCustomBit15;                  /* +0x11d effacer le bit 0x8000 en fin (supposé) */
    ubiU8 bKeepCustomBit16;                   /* +0x11e non nul : ne pas toucher au bit 0x10000 (supposé) */
    ubiU8 bKeepCustomBit15;                   /* +0x11f non nul : ne pas toucher au bit 0x8000 (supposé) */
    ubiU8 aUnknown120[0x128 - 0x120];
    ubiU8 bSnapToChannel;                     /* +0x128 recaler le perso sur un canal en fin (supposé) */
    ubiU8 ucPad129;
    ubiU16 uwChannel;                         /* +0x12a canal de recalage */
    ubiU8 bPlaying;                           /* +0x12c acteur en cours de lecture (supposé) */
    ubiU8 bSubAnimMode;                       /* +0x12d l'acteur joue une animation secondaire (supposé) */
    ubiU8 aUnknown12e[0x138 - 0x12e];
    void *p_vUnknown138;                      /* +0x138 testé avant le changement de réflexe (sic ? voir
                                                 CINE_CheckEndCineActor) */
    ubiU8 bChangeIntelComport;                /* +0x13c */
    ubiU8 aPad13d[3];
    tdstComport *p_stIntelComport;            /* +0x140 comportement d'intelligence imposé en fin */
    ubiU8 bChangeReflexComport;               /* +0x144 */
    ubiU8 aPad145[3];
    tdstComport *p_stReflexComport;           /* +0x148 comportement de réflexe imposé en fin */
    ubiU8 a_bBeginSound[CINE_C_lNbSoundChannels];  /* +0x14c voix, bruitage, ambiance, musique */
    ubiS32 a_lBeginSoundEvent[CINE_C_lNbSoundChannels]; /* +0x150 */
    ubiU8 a_bEndSound[CINE_C_lNbSoundChannels];    /* +0x160 */
    ubiS32 a_lEndSoundEvent[CINE_C_lNbSoundChannels];   /* +0x164 */
    ubiU8 aUnknown174[0x184 - 0x174];
    struct CINE_tdstCineActor_ *p_stNext;     /* +0x184 */
} CINE_tdstCineActor_;
R3_CHECK_OFFSET(CINE_tdstCineActor_, p_stEngineObject, 0x10c);
R3_CHECK_OFFSET(CINE_tdstCineActor_, bPlaying, 0x12c);
R3_CHECK_OFFSET(CINE_tdstCineActor_, uwChannel, 0x12a);
R3_CHECK_OFFSET(CINE_tdstCineActor_, p_stIntelComport, 0x140);
R3_CHECK_OFFSET(CINE_tdstCineActor_, p_stReflexComport, 0x148);
R3_CHECK_OFFSET(CINE_tdstCineActor_, a_lBeginSoundEvent, 0x150);
R3_CHECK_OFFSET(CINE_tdstCineActor_, a_lEndSoundEvent, 0x164);
R3_CHECK_OFFSET(CINE_tdstCineActor_, p_stNext, 0x184);

typedef struct CINE_tdstCine_ {
    CINE_tdstCineActor_ *p_stFirstActor;      /* +0x00 */
    ubiU8 aUnknown04[8];
    struct CINE_tdstCine_ *p_stNext;          /* +0x0c */
    ubiU8 aUnknown10[0x20 - 0x10];
    char szName[32];                          /* +0x20 nom (longueur supposée) */
} CINE_tdstCine_;
R3_CHECK_OFFSET(CINE_tdstCine_, p_stNext, 0x0c);

typedef struct CINE_tdstCineList_ {
    CINE_tdstCine_ *p_stFirst;                /* +0x00 */
    ubiU8 aUnknown04[0x60 - 0x04];
    HIE_tdstSuperObject *hUnknown60;          /* +0x60 super-objet oublié quand son acteur finit (supposé :
                                                 acteur suivi par la caméra) */
} CINE_tdstCineList_;
R3_CHECK_OFFSET(CINE_tdstCineList_, hUnknown60, 0x60);

CINE_tdstCine_ *CINE_fn_hGetCineAtIndex(ubiS32 lIndex);
ubiS32 CINE_SendRequestsBeginSounds(CINE_tdstCineActor_ *p_stActor);
ubiS32 CINE_SendRequestsEndSounds(CINE_tdstCineActor_ *p_stActor);
void *CINE_fn_pResetCineList(void);
ACP_tdxBool CINE_fn_bIsCinePlaying(CINE_tdstCine_ *p_stCine);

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
ubiS32 SND_fn_s32SendRequestSound(ubiS32 lObject, ubiS32 lVoice, ubiS32 lType, ubiS32 uEvent, ubiS32 lPriority,
                                  void (*p_fnCallback)(ubiS32));

#endif
