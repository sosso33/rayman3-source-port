/*
 * pla_events.c — module PLA (vague 7) : compteurs des événements d'animation à l'entrée dans un état ou une
 * animation secondaire, événements joués à la sortie d'un état.
 * Les compteurs (un octet par événement : 0 à jouer, 0xFF jamais) sont alloués dans la mémoire « fixe » si
 * l'acteur appartient à la partie fixe, puis le mode mémoire précédent est rétabli.
 *
 * EN: pla_events.c — PLA module (wave 7): counters of animation events on entering a state or a secondary
 * animation, events played on leaving a state.
 * The counters (one byte per event: 0 to be played, 0xFF never) are allocated in the "fix" memory if the
 * actor belongs to the fix part, then the previous memory mode is restored.
 */
#include "pla.h"

#define PLA_C_ucEventPlayedAtDesInit 0xFF     /* ucFirstCall : événement joué aussi à la sortie (supposé)
                                               * EN: ucFirstCall: event also played on exit (assumed) */
#define PLA_C_ucPlayEventDesInit 2            /* mode de fn_vPlayEvent à la sortie d'un état (supposé)
                                               * EN: fn_vPlayEvent mode on leaving a state (assumed) */

tdstEvent *fn_p_GetEventsAddress(tdstAnim3d *p_stAnim, ubiU32 ulFrame, tdstObjectsTablesList *p_stTable);
tdstAnim3d *fn_p_stGetAnimInState(tdstState *hState);
void fn_vPlayEvent(tdstEvent *p_stEvent, ubiU8 ucMode, HIE_tdstSuperObject *hSO);
ubiU8 HMU_fn_ucGetActualNormalMemoryBlockUsed(void);
ubiU8 HMU_fn_ucGetLevelNormalMemoryBlock(void);
void HMU_fn_vSetMemoriesInFixMode(void);
void HMU_fn_vSetMemoriesInLevelMode(void);
void HMU_fn_vSetMemoriesInTransition1Mode(void);
void HMU_fn_vSetMemoriesInTransition2Mode(void);
ubiS32 fn_lGetTransitionBloc(void);

/* Passe en mémoire « fixe » si l'acteur est de la partie fixe et que le moteur n'y est pas ; rend 1 dans ce
 * cas, avec le bloc mémoire courant dans *p_ucSavedBlock
 * EN: Switches to "fix" memory if the actor is from the fix part and the engine is not in it; returns 1 in that
 * case, with the current memory block in *p_ucSavedBlock */
static ubiU8 PLA_fn_bEnterFixMemoryIfNeeded(HIE_tdstSuperObject *hSO, ubiU8 *p_ucSavedBlock)
{
    if ((ubiU8)fn_bIsInFix(hSO->ulTypeOfLinkedObject == HIE_C_ulActor ? hSO->hLinkedObject : NULL) &&
        !(ubiU8)GAM_fn_bIsEngineInFixMode()) {
        *p_ucSavedBlock = HMU_fn_ucGetActualNormalMemoryBlockUsed();
        HMU_fn_vSetMemoriesInFixMode();
        return 1;
    }
    return 0;
}

/* Rétablit le mode mémoire du bloc ucSavedBlock (niveau, sinon transition courante)
 * EN: Restores the memory mode of block ucSavedBlock (level, otherwise current transition) */
static void PLA_fn_vRestoreMemoryMode(ubiU8 ucSavedBlock)
{
    if (ucSavedBlock == HMU_fn_ucGetLevelNormalMemoryBlock())
        HMU_fn_vSetMemoriesInLevelMode();
    else if (fn_lGetTransitionBloc() == 1)
        HMU_fn_vSetMemoriesInTransition2Mode();
    else
        HMU_fn_vSetMemoriesInTransition1Mode();
}

/* 0x194fa0 — compteurs des événements d'une animation secondaire qui démarre
 * EN: event counters of a secondary animation that starts */
void fn_vInitAllSubEvents(HIE_tdstSuperObject *hSO, tdstSubAnimInUse *p_stSubAnim)
{
    ubiU8 ucSavedBlock = 0;
    ubiU8 bFixMode = PLA_fn_bEnterFixMemoryIfNeeded(hSO, &ucSavedBlock);
    tdstEvent *p_stEvent = fn_p_GetEventsAddress(p_stSubAnim->hSubAnim->p_stAnim, 0, NULL);
    ubiU8 ucNbEvents;
    ubiU8 ucI;

    if (p_stEvent != NULL) {
        ucNbEvents = p_stSubAnim->hSubAnim->p_stAnim->ucNbEvents;
        p_stSubAnim->d_ucEventCounters = HMU_fn_p_vMalloc(ucNbEvents, 1);
        p_stSubAnim->ucNextEvent = 0;
        for (ucI = 0; ucI < ucNbEvents; ucI++, p_stEvent++)
            p_stSubAnim->d_ucEventCounters[ucI] = p_stEvent->p_stDescription->ucFirstCall;
    } else {
        p_stSubAnim->d_ucEventCounters = NULL;
        p_stSubAnim->ucNextEvent = 0;
    }
    if (bFixMode)
        PLA_fn_vRestoreMemoryMode(ucSavedBlock);
}

/* Joue (mode « sortie ») les événements de l'animation marqués à jouer aussi à la sortie
 * EN: Plays ("exit" mode) the animation events marked to be also played on exit */
static void PLA_fn_vPlayDesInitEvents(HIE_tdstSuperObject *hSO, tdstAnim3d *p_stAnim,
                                      tdstObjectsTablesList *p_stTable)
{
    tdstEvent *p_stEvent = fn_p_GetEventsAddress(p_stAnim, 0, p_stTable);
    ubiS32 lI;

    for (lI = 0; lI < p_stAnim->ucNbEvents; lI++, p_stEvent++)
        if (p_stEvent->p_stDescription->ucFirstCall == PLA_C_ucEventPlayedAtDesInit)
            fn_vPlayEvent(p_stEvent, PLA_C_ucPlayEventDesInit, hSO);
}

/* 0x195960 — sortie de l'état courant vers hNextState : joue les événements « de sortie » de l'animation
 * courante (si iMode, sauf ceux que l'animation suivante possède aussi), puis libère les compteurs
 * EN: leaving the current state toward hNextState: plays the "exit" events of the current animation (if iMode,
 * except those the next animation also has), then frees the counters */
void fn_vDesInitAllEvents(HIE_tdstSuperObject *hSO, tdstState *hNextState, ubiS32 iMode)
{
    tdst3dData *h3dData = M_hEngineObject(hSO)->h_3dData;
    tdstAnim3d *p_stAnim;
    tdstAnim3d *p_stNextAnim;
    tdstEvent *p_stEvent;
    tdstEvent *a_stNextEvents;
    tdstEvent *p_stNext;
    ubiU16 uwFrame;
    ubiS32 lI, lJ;
    ubiU8 bInNextAnim;

    if (h3dData->h_CurrentState == NULL)
        return;
    p_stAnim = fn_p_stGetAnimInState(h3dData->h_CurrentState);
    if (p_stAnim != NULL && p_stAnim->ucNbEvents != 0) {
        uwFrame = (ubiU16)R3_FloatToS32(h3dData->xCurrentFrame);
        if (uwFrame >= p_stAnim->uwNumberOfFrames)
            uwFrame = (ubiU16)(p_stAnim->uwNumberOfFrames - 1);
        if (fn_p_GetEventsAddress(p_stAnim, uwFrame, h3dData->h_CurrentObjectsTable) != NULL && iMode != 0 &&
            hNextState != NULL) {
            p_stNextAnim = fn_p_stGetAnimInState(hNextState);
            if (p_stNextAnim == NULL || p_stNextAnim->ucNbEvents == 0) {
                PLA_fn_vPlayDesInitEvents(hSO, p_stAnim, h3dData->h_CurrentObjectsTable);
            } else {
                a_stNextEvents = fn_p_GetEventsAddress(p_stNextAnim, 0, h3dData->h_CurrentObjectsTable);
                if (a_stNextEvents == NULL) {
                    PLA_fn_vPlayDesInitEvents(hSO, p_stAnim, h3dData->h_CurrentObjectsTable);
                } else {
                    p_stEvent = fn_p_GetEventsAddress(p_stAnim, uwFrame, h3dData->h_CurrentObjectsTable);
                    /* les événements « de sortie » sont en tête : arrêt au premier qui n'en est pas un
                     * EN: the "exit" events come first: stop at the first one that is not one */
                    for (lI = 0; lI < p_stAnim->ucNbEvents; lI++, p_stEvent++) {
                        if (p_stEvent->p_stDescription->ucFirstCall != PLA_C_ucEventPlayedAtDesInit)
                            break;
                        bInNextAnim = 0;
                        p_stNext = a_stNextEvents;
                        for (lJ = p_stNextAnim->ucNbEvents; lJ > 0; lJ--, p_stNext++) {
                            if (p_stNext->p_stDescription->ucFirstCall != PLA_C_ucEventPlayedAtDesInit)
                                break;
                            if (p_stEvent->p_stDescription->lValue == p_stNext->p_stDescription->lValue) {
                                bInNextAnim = 1;
                                break;
                            }
                        }
                        if (!bInNextAnim)
                            fn_vPlayEvent(p_stEvent, PLA_C_ucPlayEventDesInit, hSO);
                    }
                }
            }
        }
    }
    h3dData->ucNextEvent = 0;
    if (h3dData->d_ucEventActivation != NULL) {
        HMU_fn_vFree((void **)&h3dData->d_ucEventActivation, 1);
        h3dData->d_ucEventActivation = NULL;
    }
}

/* 0x195c10 — compteurs des événements de l'état courant, à partir de l'image uwFrame
 * EN: event counters of the current state, starting from frame uwFrame */
void fn_vInitAllEvents(HIE_tdstSuperObject *hSO, ubiU16 uwFrame)
{
    ubiU8 ucSavedBlock = 0;
    ubiU8 bFixMode = PLA_fn_bEnterFixMemoryIfNeeded(hSO, &ucSavedBlock);
    tdst3dData *h3dData = M_hEngineObject(hSO)->h_3dData;
    tdstState *hState = h3dData->h_CurrentState;
    tdstAnim3d *p_stAnim;
    tdstEvent *p_stEvent;
    ubiU8 ucNbEvents;
    ubiU8 ucI;

    /* sic : sans état courant, l'original sort sans rétablir le mode mémoire qu'il vient peut-être de changer
     * EN: sic: with no current state, the original returns without restoring the memory mode it may have just
     * changed */
    if (hState == NULL)
        return;
    p_stAnim = fn_p_stGetAnimInState(hState);
    p_stEvent = fn_p_GetEventsAddress(p_stAnim, uwFrame, h3dData->h_CurrentObjectsTable);
    if (p_stEvent != NULL) {
        h3dData->d_ucEventActivation = HMU_fn_p_vMalloc(p_stAnim->ucNbEvents, 1);
        if (uwFrame != 0) {
            /* premier événement à partir de l'image de départ | EN: first event from the start frame */
            ucNbEvents = p_stAnim->ucNbEvents;
            for (ucI = 0; ucI < ucNbEvents && p_stEvent[ucI].uwFrame < uwFrame; ucI++)
                ;
            h3dData->ucNextEvent = ucI;
        } else if ((ubiS8)fn_scGetSpeedInState(hState) > 0) {
            h3dData->ucNextEvent = 0;
        } else {
            /* lecture à l'envers : dernier événement | EN: reverse playback: last event */
            h3dData->ucNextEvent = (ubiU8)(p_stAnim->ucNbEvents - 1);
        }
        for (ucI = 0; ucI < p_stAnim->ucNbEvents; ucI++, p_stEvent++)
            h3dData->d_ucEventActivation[ucI] = p_stEvent->p_stDescription->ucFirstCall;
    }
    if (bFixMode)
        PLA_fn_vRestoreMemoryMode(ucSavedBlock);
}
