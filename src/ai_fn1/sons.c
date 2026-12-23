/*
 * sons.c — procédures de l'IA sur la musique : emplacements de marqueurs de musique.
 * EN: sons.c — AI procedures on music: music marker slots.
 */
#include "ai_fn1.h"
#include "../platform/r3_port.h"

#define AI_C_eProcMusicMarkerSlotClear 812    /* vide le tampon d'un emplacement de marqueur
                                               * EN: empties the buffer of a marker slot */
#define AI_C_uwErmBadProcedureId 40           /* identifiant de procédure inattendu (supposé)
                                               * EN: unexpected procedure identifier (assumed) */

/* 0x4c160 — procédure 812 : vide le tampon (dernier marqueur reçu) de l'emplacement de marqueur de musique n (de 1
 * au nombre d'emplacements) ; un autre identifiant est une erreur de l'IA
 * EN: procedure 812: empties the buffer (last marker received) of music marker slot n (from 1
 * to the number of slots); another identifier is an AI error */
tdstNodeInterpret *fn_p_stMusicMarkerSlotControlProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;
    ubiS32 lSlot;

    if (p_stNode[-1].lParam != AI_C_eProcMusicMarkerSlotClear) {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmBadProcedureId, NULL);
        return p_stNode;
    }
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lSlot = stParam.uParam.lValue - 1;
    if (lSlot < SND_fn_iGetNbMusicMarkerSlots() && lSlot >= 0)
        strcpy(SND_fn_p_stGetMusicMarkerSlots()[lSlot].szMarker, "");
    return p_stNode;
}

/* ---- Requêtes et volumes des sons ---- | EN: ---- Sound requests and volumes ---- */

extern ubiS32 SND_g_lObjectTypeVoice;
extern ubiS32 SND_g_lObjectTypeSound;
extern ubiS32 SND_g_lObjectTypeAmbiance;
extern ubiS32 SND_g_lObjectTypeMusic;
extern ubiS32 SND_g_lObjectTypeMenu;
extern ubiS32 GAM_g_lSoundLineMusic;
extern ubiU8 AI_g_ucSoundRequestKind;         /* genre de la requête sonore en cours (supposé : 1 avec canal des
                                                 lèvres, 2 ambiance 759), remis à 0 après la requête
                                                 EN: kind of the sound request in progress (assumed: 1 with lip
                                                 channel,
                                                 2 ambience 759), reset to 0 after the request */

void SND_fn_vResetLastMarker(void);
void fn_vTakeControlOfLipChannel(tdstEngineObject *p_stObject, ubiU16 uwChannel);
void SND_fn_vChangeVolumeSound(R3_intptr_t lObject, ubiS32 lEvent, ubiS32 lType, ubiS32 lVolume);
ubiS32 SND_fn_s32SendRequestJingle(R3_intptr_t lObject, R3_intptr_t lChannel, ubiS32 lType, void *uRefEvt, ubiS32 lA,
                                   void (*p_fnCallback)(ubiS32), ubiS32 lLine);

/* Procédures de requêtes sonores (identifiants) | EN: Sound request procedures (identifiers) */
#define AI_C_eProcSoundVoice 754
#define AI_C_eProcSoundSound 755
#define AI_C_eProcSoundLipsChannel 756        /* canal des lèvres donné en argument
                                               * EN: lip channel given as argument */
#define AI_C_eProcSoundLipsFamily 757         /* canal des lèvres de la famille | EN: lip channel of the family */
#define AI_C_eProcSoundAmbiance 758
#define AI_C_eProcSoundAmbianceKind2 759
#define AI_C_eProcSoundMusic 760
#define AI_C_eProcSoundMenu 761
#define AI_C_eProcSoundVoiceSemaphore 762     /* 762 à 767 : mêmes requêtes avec un sémaphore en argument
                                               * EN: 762 to 767: same requests with a semaphore as argument */
#define AI_C_eProcSoundSoundSemaphore 763
#define AI_C_eProcSoundLipsSemaphore 764      /* sans argument de sémaphore | EN: without semaphore argument */
#define AI_C_eProcSoundAmbianceSemaphore 765
#define AI_C_eProcSoundMusicSemaphore 766
#define AI_C_eProcSoundMenuSemaphore 767
#define AI_C_eProcSoundJingle 815             /* musique jouée comme jingle sur la ligne de la musique
                                               * EN: music played as a jingle on the music line */

#define AI_C_eProcVolumeMusic 768
#define AI_C_eProcVolumeSound 769
#define AI_C_eProcVolumeAmbiance 770

#define AI_C_lNoSemaphore -3
#define AI_C_lNoSoundObject -1

/* Objet sonore du canal des lèvres uwChannel du perso (premier mot du canal ; -1 s'il est nul ou sans canaux)
 * EN: Sound object of lip channel uwChannel of the character (first word of the channel; -1 if null or without
 * channels) */
static R3_intptr_t AI_fn_lGetLipsSoundObject(HIE_tdstSuperObject *hPerso, ubiU16 uwChannel)
{
    tdstAChannel *a_stChannels = M_hEngineObject(hPerso)->h_3dData->hArrayOfChannels;
    R3_intptr_t lObject = a_stChannels != NULL ? (R3_intptr_t)a_stChannels[uwChannel].hSuperObject : 0;

    return lObject == 0 ? AI_C_lNoSoundObject : lObject;
}

/* 0x4d240 — requête sonore : événement (argument 1) joué pour le perso (voix, bruitages, canal des lèvres) ou
 * sans objet (ambiance, musique, menus) ; 762 à 767 prennent un sémaphore en argument 2, 815 joue un jingle
 * EN: sound request: event (argument 1) played for the character (voice, sound effects, lip channel) or
 * without object (ambience, music, menus); 762 to 767 take a semaphore as argument 2, 815 plays a jingle */
tdstNodeInterpret *fn_p_stSoundProcedureSendRequest(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = NULL;   /* non initialisé dans l'original (voir AI_fn_hGetProcedurePerso)
                                           * EN: uninitialized in the original (see AI_fn_hGetProcedurePerso) */
    tdstGetSetParam stArg = {0};          /* voir fn_p_stSetPrevMusicFadeOut | EN: see fn_p_stSetPrevMusicFadeOut */
    tdstGetSetParam stChannel = {0};
    void *uRefEvt;
    ubiS32 lSemaphore = AI_C_lNoSemaphore;
    R3_intptr_t lObject = AI_C_lNoSoundObject;
    R3_intptr_t lChannelObject = AI_C_lNoSoundObject;
    ubiS32 lType;
    tdstFamilyList *p_stFamily;

    fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcId), hSO, &hPerso);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    AI_g_ucSoundRequestKind = 0;
    uRefEvt = stArg.uParam.pValue;
    switch (eProcId) {
    case AI_C_eProcSoundVoiceSemaphore:
    case AI_C_eProcSoundSoundSemaphore:
    case AI_C_eProcSoundAmbianceSemaphore:
    case AI_C_eProcSoundMusicSemaphore:
    case AI_C_eProcSoundMenuSemaphore:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        lSemaphore = stArg.uParam.lValue;
        break;
    }
    switch (eProcId) {
    case AI_C_eProcSoundVoice:
    case AI_C_eProcSoundVoiceSemaphore:
        lObject = (R3_intptr_t)hPerso;
        lType = SND_g_lObjectTypeVoice;
        break;
    case AI_C_eProcSoundSound:
    case AI_C_eProcSoundSoundSemaphore:
        lObject = (R3_intptr_t)hPerso;
        lType = SND_g_lObjectTypeSound;
        break;
    case AI_C_eProcSoundAmbianceKind2:
        AI_g_ucSoundRequestKind = 2;
        lType = SND_g_lObjectTypeAmbiance;
        break;
    case AI_C_eProcSoundAmbiance:
    case AI_C_eProcSoundAmbianceSemaphore:
        lType = SND_g_lObjectTypeAmbiance;
        break;
    case AI_C_eProcSoundMusic:
    case AI_C_eProcSoundMusicSemaphore:
    case AI_C_eProcSoundJingle:
        lType = SND_g_lObjectTypeMusic;
        break;
    case AI_C_eProcSoundMenu:
    case AI_C_eProcSoundMenuSemaphore:
        lType = SND_g_lObjectTypeMenu;
        break;
    case AI_C_eProcSoundLipsChannel:
    case AI_C_eProcSoundLipsSemaphore:
        lObject = (R3_intptr_t)hPerso;
        AI_g_ucSoundRequestKind = 1;
        lType = SND_g_lObjectTypeSound;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stChannel);
        fn_vTakeControlOfLipChannel(M_hEngineObject(hPerso), (ubiU16)stChannel.uParam.lValue);
        lChannelObject = AI_fn_lGetLipsSoundObject(hPerso, (ubiU16)stChannel.uParam.lValue);
        SND_fn_vResetLastMarker();
        break;
    case AI_C_eProcSoundLipsFamily:
        lType = SND_g_lObjectTypeSound;
        lObject = (R3_intptr_t)hPerso;
        p_stFamily = M_hEngineObject(hPerso)->h_3dData->h_Family;
        AI_g_ucSoundRequestKind = 1;
        if (p_stFamily->lLipsChannel != -1) {
            fn_vTakeControlOfLipChannel(M_hEngineObject(hPerso), (ubiU16)p_stFamily->lLipsChannel);
            lChannelObject = AI_fn_lGetLipsSoundObject(hPerso, (ubiU16)p_stFamily->lLipsChannel);
        }
        SND_fn_vResetLastMarker();
        break;
    default:
        lType = AI_C_lNoSoundObject;
        break;
    }
    if (eProcId == AI_C_eProcSoundJingle)
        SND_fn_s32SendRequestJingle(lObject, lChannelObject, lType, uRefEvt, 0, NULL, GAM_g_lSoundLineMusic);
    else
        SND_fn_s32SendRequestSemaphoreSound(lSemaphore, lObject, lChannelObject, lType, uRefEvt, 0, NULL);
    AI_g_ucSoundRequestKind = 0;
    return p_stNode;
}

/* 0x4d0f0 — change le volume d'un événement sonore (argument 1, volume en argument 2) : bruitage du perso (769),
 * musique (768) ou ambiance (770)
 * EN: changes the volume of a sound event (argument 1, volume as argument 2): sound effect of the character (769),
 * music (768) or ambience (770) */
tdstNodeInterpret *fn_p_stSoundProcedureChangeVolumeId(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = NULL;   /* non initialisé dans l'original (voir AI_fn_hGetProcedurePerso)
                                           * EN: uninitialized in the original (see AI_fn_hGetProcedurePerso) */
    tdstGetSetParam stArg = {0};          /* voir fn_p_stSetPrevMusicFadeOut | EN: see fn_p_stSetPrevMusicFadeOut */
    R3_intptr_t lObject;
    ubiS32 lEvent, lVolume, lType;

    fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcId), hSO, &hPerso);
    lObject = (R3_intptr_t)hPerso;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    lEvent = stArg.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    lVolume = stArg.uParam.lValue;
    switch (eProcId) {
    case AI_C_eProcVolumeMusic:
        lObject = AI_C_lNoSoundObject;
        lType = SND_g_lObjectTypeMusic;
        break;
    case AI_C_eProcVolumeSound:
        lType = SND_g_lObjectTypeSound;
        break;
    case AI_C_eProcVolumeAmbiance:
        lObject = AI_C_lNoSoundObject;
        lType = SND_g_lObjectTypeAmbiance;
        break;
    default:
        lType = AI_C_lNoSoundObject;
        lObject = AI_C_lNoSoundObject;
        break;
    }
    SND_fn_vChangeVolumeSound(lObject, lEvent, lType, lVolume);
    return p_stNode;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU8 AI_g_ucSoundRequestKind;   /* données+0x16baf0 */
#endif /* R3_NATIVE */
