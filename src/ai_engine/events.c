/*
 * events.c — événements des animations (sons, événements « utilisateur » des canaux, événements de
 * cinématique) : lecture d'un événement, rattrapage des événements depuis le dernier joué, sous-animations.
 * EN: events.c — animation events (sounds, "user" events of the channels, cinematic
 * events): reading an event, catching up on the events since the last one played, sub-animations.
 */
#include "ai_engine.h"
#include "../cine/cine.h"

/* Types d'événement (ucTypeOfEvent) | EN: Event types (ucTypeOfEvent) */
#define C_ucEventSound 0
#define C_ucEventCine 2                       /* (supposé) */
#define C_ucEventUser 3                       /* événement utilisateur d'un canal (supposé)
                                               * EN: user event of a channel (assumed) */
#define C_ulUserEventFirst 6                  /* événements utilisateur : valeurs 6 à 13
                                               * EN: user events: values 6 to 13 */
#define C_ulUserEventLast 13
#define C_lSoundParamTyped (-3)               /* lSoundParam : le type sonore de l'événement est utilisé
                                               * EN: lSoundParam: the sound type of the event is used */
#define C_ucEventCounterNever 0xFF
#define C_ulCustomBit_NoRefresh 0x00000002u   /* ulCustomBits : matrices sous le personnage déjà à jour (supposé)
                                               * EN: ulCustomBits: matrices under the character already up to date
                                               * (assumed) */

/* Types sonores (ucSoundType) | EN: Sound types (ucSoundType) */
#define C_ucSoundTypeSound 0
#define C_ucSoundTypeMusic 1
#define C_ucSoundTypeVoice 2
#define C_ucSoundTypeAmbiance 3
#define C_ucSoundTypeMenu 4

/* Événement de cinématique : la valeur va dans la cinématique de l'acteur en cours du personnage
 * (CINE_tdstCineActor_.p_stCine, +0x174 ; CINE_tdstCine_.ulUnknown1c, +0x1c), que l'IA lit et remet à zéro
 * (fonction 239, fn_p_stCINEGetGenerateEvent). Vraies structures (src/cine/cine.h) : l'ancienne vue partielle
 * (0x174 octets inconnus puis le pointeur) gardait les décalages 32 bits ; en natif elle lisait le « pointeur » dans
 * les comportements de fin de l'acteur, et l'événement n'atteignait jamais la cinématique.
 *
 * EN: Cinematic event: the value goes into the cinematic of the character's current actor
 * (CINE_tdstCineActor_.p_stCine, +0x174; CINE_tdstCine_.ulUnknown1c, +0x1c), which the AI reads and resets
 * (function 239, fn_p_stCINEGetGenerateEvent). Real structures (src/cine/cine.h): the old partial view
 * (0x174 unknown bytes then the pointer) kept the 32-bit offsets; on native it read the "pointer" in the
 * end behaviors of the actor, and the event never reached the cinematic. */

extern ubiS32 SND_g_lObjectTypeSound;
extern ubiS32 SND_g_lObjectTypeMusic;
extern ubiS32 SND_g_lObjectTypeVoice;
extern ubiS32 SND_g_lObjectTypeAmbiance;
extern ubiS32 SND_g_lObjectTypeMenu;
extern ubiU16 GAM_g_uwNoEventSound;

ubiS32 SND_fn_s32SendRequestSemaphoreSound(ubiS32 lParam, HIE_tdstSuperObject *hSO, R3_intptr_t lChannelObject,
                                           ubiS32 lType, void *hEvent, ubiS32 lPriority,
                                           void (*p_fnCallback)(ubiS32));
void PLA_fn_vRefreshGlobalMatrixUnderCharacter(HIE_tdstSuperObject *hSO);
void fn_v3dDataSetUserEventFlag(tdst3dData *p_st3dData, ubiU8 ucEvent, int iValue, MAT_tdstTransformation *p_stMatrix);
tdstEvent *fn_p_GetEventsAddress(tdstAnim3d *p_stAnim, ubiU32 ulFrame, tdstObjectsTablesList *p_stTable);
tdstAnim3d *fn_p_stGetAnimInState(tdstState *h_State);

/* Objet du canal de l'événement (nul si le personnage n'a pas de canaux)
 * EN: Object of the event's channel (null if the character has no channels) */
static HIE_tdstSuperObject *fn_hEventChannelObject(HIE_tdstSuperObject *hSO, tdstEvent *p_stEvent)
{
    tdstAChannel *a_stChannels = M_hEngineObject(hSO)->h_3dData->hArrayOfChannels;

    if (a_stChannels == NULL)
        return NULL;
    return a_stChannels[p_stEvent->uwChannel].hSuperObject;
}

/* 0x195320 — joue un événement d'animation du personnage | EN: plays an animation event of the character */
void fn_vPlayEvent(tdstEvent *p_stEvent, ubiU8 ucMode, HIE_tdstSuperObject *hSO)
{
    tdstEventDescription *p_stDesc = p_stEvent->p_stDescription;

    switch (p_stDesc->ucTypeOfEvent) {
    case C_ucEventSound: {
        R3_intptr_t lChannelObject = -1;
        ubiS32 lType;

        if (p_stEvent->bHasChannel != 0) {
            HIE_tdstSuperObject *hObject = fn_hEventChannelObject(hSO, p_stEvent);

            lChannelObject = hObject != NULL ? (R3_intptr_t)hObject : -1;
        }
        /* les noms des types sont croisés (GAM_fn_bInitSoundTypes) : le bruitage va au type rangé dans
         * SND_g_lObjectTypeVoice (ligne des bruitages), la voix à SND_g_lObjectTypeSound (ligne des voix)
         * EN: the type names are crossed (GAM_fn_bInitSoundTypes): the sound effect goes to the type stored in
         * SND_g_lObjectTypeVoice (sound effects line), the voice to SND_g_lObjectTypeSound (voices line) */
        switch (p_stDesc->ucSoundType) {
        case C_ucSoundTypeSound:
            lType = SND_g_lObjectTypeVoice;
            break;
        case C_ucSoundTypeVoice:
            lType = SND_g_lObjectTypeSound;
            break;
        case C_ucSoundTypeMusic:
            lType = SND_g_lObjectTypeMusic;
            break;
        case C_ucSoundTypeAmbiance:
            lType = SND_g_lObjectTypeAmbiance;
            break;
        case C_ucSoundTypeMenu:
            lType = SND_g_lObjectTypeMenu;
            break;
        default:
            lType = SND_g_lObjectTypeVoice;
            break;
        }
        if (p_stDesc->lSoundParam != C_lSoundParamTyped)
            lType = SND_g_lObjectTypeSound;
        if (GAM_g_uwNoEventSound != 0)
            return;
        SND_fn_s32SendRequestSemaphoreSound(p_stDesc->lSoundParam, hSO, lChannelObject, lType, p_stDesc->hSoundEvent, 0,
                                            NULL);
        break;
    }
    case C_ucEventCine: {
        CINE_tdstCineActor_ *p_stActor = M_hEngineObject(hSO)->h_3dData->h_CurrentCineActor;

        if (p_stActor == NULL || p_stActor->p_stCine == NULL)
            return;
        p_stActor->p_stCine->ulUnknown1c = (ubiU32)p_stDesc->lValue;
        break;
    }
    case C_ucEventUser: {
        ubiU32 ulEvent = (ubiU8)p_stDesc->lValue;
        HIE_tdstSuperObject *hObject;
        ubiU32 ulCustomBits;

        if (ulEvent < C_ulUserEventFirst || ulEvent > C_ulUserEventLast)
            return;
        hObject = fn_hEventChannelObject(hSO, p_stEvent);
        if (hObject == NULL)
            return;
        ulCustomBits = fn_ulStandardGameGetCustomBitsSO(hSO);
        if (!(ulCustomBits & C_ulCustomBit_NoRefresh)) {
            fn_vStandardGameSetCustomBitsSO(hSO, ulCustomBits | C_ulCustomBit_NoRefresh);
            PLA_fn_vRefreshGlobalMatrixUnderCharacter(hSO);
            fn_vStandardGameSetCustomBitsSO(hSO, ulCustomBits);
        }
        fn_v3dDataSetUserEventFlag(M_hEngineObject(hSO)->h_3dData, (ubiU8)(ulEvent - C_ulUserEventFirst), 1,
                                   (MAT_tdstTransformation *)hObject->hGlobalMatrix);
        break;
    }
    }
}

/* 0x194e90 — fin d'une sous-animation : événements marqués joués, compteurs libérés
 * EN: end of a sub-animation: marked events played, counters freed */
void fn_vDesInitAllSubEvents(HIE_tdstSuperObject *hSO, tdstSubAnimInUse *p_stSubAnim)
{
    ubiU8 ucNbEvents;
    tdstEvent *p_stEvent;
    ubiU8 ucI;

    if (p_stSubAnim->d_ucEventCounters == NULL)
        return;
    ucNbEvents = p_stSubAnim->hSubAnim->p_stAnim->ucNbEvents;
    p_stEvent = fn_p_GetEventsAddress(p_stSubAnim->hSubAnim->p_stAnim, 0, NULL);
    for (ucI = 0; ucI < ucNbEvents; ucI++, p_stEvent++)
        if (p_stEvent->p_stDescription->ucFirstCall == 0xFF)
            fn_vPlayEvent(p_stEvent, 2, hSO);
    HMU_fn_vFree((void **)&p_stSubAnim->d_ucEventCounters, 1);
    p_stSubAnim->d_ucEventCounters = NULL;
    p_stSubAnim->ucNextEvent = 0;
}

/* 0x194c00 — avant de reboucler : les événements restants de la sous-animation sont joués (ou décomptés)
 * EN: before looping: the remaining events of the sub-animation are played (or counted down) */
void fn_vPlayLastSubEventsBeforeRestart(HIE_tdstSuperObject *hSO, tdstSubAnimInUse *p_stSubAnim)
{
    tdstEvent *a_stEvents = fn_p_GetEventsAddress(p_stSubAnim->hSubAnim->p_stAnim, 0, NULL);
    ubiU8 ucNbEvents;
    ubiU8 ucI;

    if (a_stEvents == NULL)
        return;
    ucI = p_stSubAnim->ucNextEvent;
    ucNbEvents = p_stSubAnim->hSubAnim->p_stAnim->ucNbEvents;
    for (; ucI < ucNbEvents; ucI++) {
        ubiU8 *d_ucCounters = p_stSubAnim->d_ucEventCounters;

        if (d_ucCounters[ucI] == 0) {
            fn_vPlayEvent(&a_stEvents[ucI], 0, hSO);
            p_stSubAnim->d_ucEventCounters[ucI] = a_stEvents[ucI].p_stDescription->ucPeriod;
        } else if (d_ucCounters[ucI] != C_ucEventCounterNever) {
            d_ucCounters[ucI] = (ubiU8)(d_ucCounters[ucI] - 1);
        }
    }
    p_stSubAnim->ucNextEvent = 0;
}

/* 0x194d30 — joue les événements de la sous-animation jusqu'à sa trame courante (sans boucler)
 * EN: plays the events of the sub-animation up to its current frame (without looping) */
void fn_vPlaySubEventsSinceLastOneNoLoop(HIE_tdstSuperObject *hSO, tdstSubAnimInUse *p_stSubAnim)
{
    tdstEvent *a_stEvents = fn_p_GetEventsAddress(p_stSubAnim->hSubAnim->p_stAnim, 0, NULL);
    ubiU8 ucNbEvents;

    if (a_stEvents == NULL)
        return;
    ucNbEvents = p_stSubAnim->hSubAnim->p_stAnim->ucNbEvents;
    for (;;) {
        ubiU8 ucI = p_stSubAnim->ucNextEvent;
        tdstEvent *p_stEvent;
        ubiU8 *d_ucCounters;
        ubiU8 ucCounter;

        if (ucI == ucNbEvents)
            return;
        p_stEvent = &a_stEvents[ucI];
        if ((MTH_tdxReal)p_stEvent->uwFrame > p_stSubAnim->xCurrentFrame)
            return;
        d_ucCounters = p_stSubAnim->d_ucEventCounters;
        ucCounter = d_ucCounters[ucI];
        if (ucCounter == 0) {
            ubiU8 ucNext;

            fn_vPlayEvent(p_stEvent, 0, hSO);
            ucNext = p_stSubAnim->ucNextEvent;
            p_stSubAnim->d_ucEventCounters[ucNext] = a_stEvents[ucNext].p_stDescription->ucPeriod;
        } else if (ucCounter != C_ucEventCounterNever) {
            d_ucCounters[ucI] = (ubiU8)(ucCounter - 1);
        }
        p_stSubAnim->ucNextEvent++;
    }
}

/* Trame courante des données 3D, entière (16 bits) | EN: Current frame of the 3D data, integer (16 bits) */
static ubiU16 fn_uwCurrentFrame(tdst3dData *p_st3dData)
{
    return (ubiU16)R3_FloatToS32(p_st3dData->xCurrentFrame);
}

/* 0x195590 — avant de reboucler : les événements restants de l'animation courante sont joués (dans le sens de
 * lecture de l'état)
 * EN: before looping: the remaining events of the current animation are played (in the playback
 * direction of the state) */
void fn_vPlayLastEventsBeforeRestart(HIE_tdstSuperObject *hSO)
{
    tdst3dData *p_st3dData = M_hEngineObject(hSO)->h_3dData;
    tdstState *h_State = p_st3dData->h_CurrentState;
    tdstAnim3d *p_stAnim;
    tdstEvent *a_stEvents;

    if (h_State == NULL)
        return;
    p_stAnim = fn_p_stGetAnimInState(h_State);
    a_stEvents = fn_p_GetEventsAddress(p_stAnim, (ubiU32)fn_uwCurrentFrame(p_st3dData) - 1,
                                       p_st3dData->h_CurrentObjectsTable);
    if (a_stEvents == NULL)
        return;
    if ((signed char)fn_scGetSpeedInState(h_State) > 0) {
        signed char cI = (signed char)p_st3dData->ucNextEvent;
        tdstEvent *p_stEvent = &a_stEvents[cI];

        for (; cI < p_stAnim->ucNbEvents; cI++, p_stEvent++) {
            ubiU8 *d_ucCounters = p_st3dData->d_ucEventActivation;

            if (d_ucCounters[cI] == 0) {
                fn_vPlayEvent(p_stEvent, 0, hSO);
                p_st3dData->d_ucEventActivation[cI] = p_stEvent->p_stDescription->ucPeriod;
            } else if (d_ucCounters[cI] != C_ucEventCounterNever) {
                d_ucCounters[cI] = (ubiU8)(d_ucCounters[cI] - 1);
            }
        }
        p_st3dData->ucNextEvent = 0;
    } else {
        if (p_st3dData->ucNextEvent != C_ucEventCounterNever) {
            signed char cI = (signed char)p_st3dData->ucNextEvent;
            tdstEvent *p_stEvent = &a_stEvents[cI];

            for (; cI >= 0; cI--, p_stEvent--) {
                ubiU8 *d_ucCounters = p_st3dData->d_ucEventActivation;

                if (d_ucCounters[cI] == 0) {
                    fn_vPlayEvent(p_stEvent, 1, hSO);
                    p_st3dData->d_ucEventActivation[cI] = p_stEvent->p_stDescription->ucPeriod;
                } else if (d_ucCounters[cI] != C_ucEventCounterNever) {
                    d_ucCounters[cI] = (ubiU8)(d_ucCounters[cI] - 1);
                }
            }
        }
        p_st3dData->ucNextEvent = (ubiU8)(p_stAnim->ucNbEvents - 1);
    }
}

/* 0x195770 — joue les événements de l'animation courante jusqu'à la trame courante (dans le sens de lecture
 * de l'état ; sans boucler)
 * EN: plays the events of the current animation up to the current frame (in the playback direction
 * of the state; without looping) */
void fn_vPlayEventsSinceLastOneNoLoop(HIE_tdstSuperObject *hSO)
{
    tdst3dData *p_st3dData = M_hEngineObject(hSO)->h_3dData;
    tdstState *h_State = p_st3dData->h_CurrentState;
    tdstAnim3d *p_stAnim;
    tdstEvent *a_stEvents;
    ubiU8 ucMode;

    if (h_State == NULL)
        return;
    p_stAnim = fn_p_stGetAnimInState(h_State);
    a_stEvents = fn_p_GetEventsAddress(p_stAnim, fn_uwCurrentFrame(p_st3dData), p_st3dData->h_CurrentObjectsTable);
    if (a_stEvents == NULL)
        return;
    ucMode = (signed char)fn_scGetSpeedInState(h_State) > 0 ? 0 : 1;
    for (;;) {
        ubiU8 ucI = p_st3dData->ucNextEvent;
        tdstEvent *p_stEvent;
        ubiU8 ucCounter;

        if (ucMode == 0) {
            if (p_stAnim->ucNbEvents == ucI)
                return;
            p_stEvent = &a_stEvents[ucI];
            if (p_stEvent->uwFrame > fn_uwCurrentFrame(p_st3dData))
                return;
        } else {
            if (ucI == C_ucEventCounterNever)
                return;
            p_stEvent = &a_stEvents[ucI];
            if (p_stEvent->uwFrame < fn_uwCurrentFrame(p_st3dData))
                return;
        }
        ucCounter = p_st3dData->d_ucEventActivation[ucI];
        if (ucCounter == 0) {
            ubiU8 ucNext;

            fn_vPlayEvent(p_stEvent, ucMode, hSO);
            ucNext = p_st3dData->ucNextEvent;
            p_st3dData->d_ucEventActivation[ucNext] = a_stEvents[ucNext].p_stDescription->ucPeriod;
        } else if (ucCounter != C_ucEventCounterNever) {
            p_st3dData->d_ucEventActivation[ucI] = (ubiU8)(ucCounter - 1);
        }
        if (ucMode == 0)
            p_st3dData->ucNextEvent++;
        else
            p_st3dData->ucNextEvent--;
    }
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU16 GAM_g_uwNoEventSound;   /* données+0x24c37e */
#endif /* R3_NATIVE */
