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

typedef struct CINE_tdstCineActor_ {
    ubiU8 aUnknown000[0x10c];
    tdstEngineObject *p_stEngineObject;       /* +0x10c (objet moteur : h_StandardGame lu à +4) */
    ubiU8 aUnknown110[0x12c - 0x110];
    ubiU8 bPlaying;                           /* +0x12c acteur en cours de lecture (supposé) */
    ubiU8 aUnknown12d[0x14c - 0x12d];
    ubiU8 a_bBeginSound[CINE_C_lNbSoundChannels];  /* +0x14c voix, bruitage, ambiance, musique */
    ubiS32 a_lBeginSoundEvent[CINE_C_lNbSoundChannels]; /* +0x150 */
    ubiU8 a_bEndSound[CINE_C_lNbSoundChannels];    /* +0x160 */
    ubiS32 a_lEndSoundEvent[CINE_C_lNbSoundChannels];   /* +0x164 */
    ubiU8 aUnknown174[0x184 - 0x174];
    struct CINE_tdstCineActor_ *p_stNext;     /* +0x184 */
} CINE_tdstCineActor_;
R3_CHECK_OFFSET(CINE_tdstCineActor_, p_stEngineObject, 0x10c);
R3_CHECK_OFFSET(CINE_tdstCineActor_, bPlaying, 0x12c);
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
} CINE_tdstCineList_;

CINE_tdstCine_ *CINE_fn_hGetCineAtIndex(ubiS32 lIndex);
ubiS32 CINE_SendRequestsBeginSounds(CINE_tdstCineActor_ *p_stActor);
ubiS32 CINE_SendRequestsEndSounds(CINE_tdstCineActor_ *p_stActor);
void *CINE_fn_pResetCineList(void);
ACP_tdxBool CINE_fn_bIsCinePlaying(CINE_tdstCine_ *p_stCine);

CINE_tdstCine_ *CINE_fn_pFindCine(char *szName);
/* Fonctions du module pas encore recompilées */
void CINE_CheckEndCineActor(CINE_tdstCineActor_ *p_stActor);

/* Fonctions d'autres modules pas encore recompilées */
ubiS32 SND_fn_vSetPan(ubiS32 lPan);   /* ne renvoie rien : r3 laissé par la fonction */
HIE_tdstSuperObject *fn_h_StandardGameGetSuperObject(tdstStandardGame *p_stStandardGame);
ubiS32 SND_fn_s32SendRequestSound(ubiS32 lObject, ubiS32 lVoice, ubiS32 lType, ubiS32 uEvent, ubiS32 lPriority,
                                  void (*p_fnCallback)(ubiS32));

#endif
