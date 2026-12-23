/*
 * pla_doanim_v11.c — module PLA, vague 11 : avancée de l'animation d'un acteur d'une trame
 * (PLA_fn_bDoAnimPlayerForCharacter) : fin d'animation (répétition, état suivant, animation intermédiaire
 * libérée), animations secondaires, calcul de l'image et événements.
 * Comme pla_anim.c, inclut ai_engine.h (tdstA3dGeneral) et non pla.h ; prototypes de PLA repris ci-dessous.
 *
 * EN: pla_doanim_v11.c — PLA module, wave 11: advancing an actor's animation by one frame
 * (PLA_fn_bDoAnimPlayerForCharacter): end of animation (repeat, next state, intermediate animation freed),
 * secondary animations, frame computation and events.
 * Like pla_anim.c, includes ai_engine.h (tdstA3dGeneral) and not pla.h; PLA prototypes repeated below.
 */
#include "../ai_engine/ai_engine.h"
#include "../cine/cine.h"
#include "../gam/gam.h"
#include "../platform/r3_port.h"

extern ubiS32 PLA_g_lFrameByFrame;
extern MTH_tdxReal AI_g_xGlobalAccelerationFactor;
extern void *A3D_g_p_vTable384;

ACP_tdxBool PLA_fn_bDoAnimPlayerForCharacter(HIE_tdstSuperObject *hSO, ubiU8 ucNoFrame, ubiU8 ucNoEvent);
void PLA_fn_vComputeNextFrame(HIE_tdstSuperObject *hSO);
void PLA_fn_vInitAllChildInHeapNewAnim(HIE_tdstSuperObject *hSO, tdstAnim3d *p_stAnim, ubiU16 uwFrame);
void PLA_fn_vDoFrame(tdstAnim3d *p_stAnim, MTH_tdxReal xFrame, HIE_tdstSuperObject *hSO);
void fn_vChangeStorageBank(ubiU8 ucBank);
void fn_vAllocArrayOfElts3d(tdst3dData *h3dData, ubiU16 uwNbElts);
void fn_v3dDataSetFrameRate(tdst3dData *h3dData, ubiU8 ucFrameRate);
void fn_vInitAllEvents(HIE_tdstSuperObject *hSO, ubiU16 uwFrame);
void fn_vDesInitAllEvents(HIE_tdstSuperObject *hSO, tdstState *hState, ubiS32 iMode);
void fn_vTransferSpeedInformationPLA_DNM(HIE_tdstSuperObject *hSO, MTH_tdxReal xLastFrame);
void HMU_fn_vFree(void **p_p_vPointer, ubiU8 ucBlockId);
void GAM_fn_vSetEngineInFixMode(void);
void GAM_fn_vSetEngineInLevelMode(void);
void GAM_fn_vSetEngineInTransitionMode(void);
ACP_tdxBool GAM_fn_bIsEngineInFixMode(void);
ACP_tdxBool GAM_fn_bIsEngineInTransitionMode(void);
void MOR_fn_vRemoveMorph2(HIE_tdstSuperObject *hCharacter);
tdstEvent *fn_p_GetEventsAddress(tdstAnim3d *p_stAnim, ubiU32 ulFrame, tdstObjectsTablesList *p_stTable);

#define PLA_C_ulMorphDataSize 38           /* taille d'une entrée de A3D_g_p_vTable384 (données de morphing)
                                            * EN: size of an entry of A3D_g_p_vTable384 (morph data) */
#define PLA_C_xMilliseconds 1000.0f
#define PLA_C_xMsToSeconds 0.0010000000474974513f /* 0.001 */
#define PLA_C_xNoLastFrame -1.0f
#define PLA_C_ucEventTypeNormal 0          /* GAM_fn_ucGetTypeOfEvent : événement ordinaire (supposé)
                                            * EN: GAM_fn_ucGetTypeOfEvent: ordinary event (assumed) */
#define PLA_C_ucHmuBlockAnims 1            /* bloc mémoire des animations secondaires en cours (supposé)
                                            * EN: memory block of the running secondary animations (assumed) */
/* Mode mémoire à rétablir après une libération faite en mode « fixe »
 * EN: Memory mode to restore after a free done in "fix" mode */
#define PLA_C_ucRestoreNone 0
#define PLA_C_ucRestoreLevel 1
#define PLA_C_ucRestoreTransition 2

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature (même code que AGO_fn_ulFloatToU32, src/ago)
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation (same code as AGO_fn_ulFloatToU32, src/ago) */
static ubiU32 PLA_fn_ulFloatToU32(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* Objet moteur de l'acteur si le super-objet en est un, sinon NULL (argument de fn_bIsInFix)
 * EN: Engine object of the actor if the superobject is one, otherwise NULL (argument of fn_bIsInFix) */
static tdstEngineObject *PLA_fn_p_stActorObject(HIE_tdstSuperObject *hSO)
{
    return hSO->ulTypeOfLinkedObject == HIE_C_ulActor ? M_hEngineObject(hSO) : NULL;
}

/* Passe en mode mémoire « fixe » si l'acteur appartient au fixe et que le moteur n'y est pas ; rend 1 s'il a
 * fallu le faire
 * EN: Switches to "fix" memory mode if the actor belongs to the fix and the engine is not in it; returns 1 if
 * it had to */
static ubiU8 PLA_fn_bEnterFixModeIfNeeded(HIE_tdstSuperObject *hSO)
{
    if (fn_bIsInFix(PLA_fn_p_stActorObject(hSO)) && !GAM_fn_bIsEngineInFixMode()) {
        GAM_fn_vSetEngineInFixMode();
        return 1;
    }
    return 0;
}

/* Retire l'animation secondaire *p_hSub de sa liste (liens relus par le pointeur, comme l'original)
 * EN: Removes secondary animation *p_hSub from its list (links reread through the pointer, like the original) */
static void PLA_fn_vUnlinkSubAnim(tdstSubAnimInUse **p_hSub)
{
    if ((*p_hSub)->hNextBrother != NULL)
        (*p_hSub)->hNextBrother->hPrevBrother = (*p_hSub)->hPrevBrother;
    if ((*p_hSub)->hPrevBrother != NULL)
        (*p_hSub)->hPrevBrother->hNextBrother = (*p_hSub)->hNextBrother;
    if ((*p_hSub)->hFather != NULL) {
        (*p_hSub)->hFather->lNumberOfElements--;
        if ((*p_hSub)->hFather->hFirstElement == *p_hSub)
            (*p_hSub)->hFather->hFirstElement = (*p_hSub)->hNextBrother;
        if ((*p_hSub)->hFather->hLastElement == *p_hSub)
            (*p_hSub)->hFather->hLastElement = (*p_hSub)->hPrevBrother;
    }
    (*p_hSub)->hNextBrother = NULL;
    (*p_hSub)->hPrevBrother = NULL;
    (*p_hSub)->hFather = NULL;
}

/* Image xFrame ramenée dans [0, uwNbFrames) en gardant sa partie fractionnaire (le dépassement est pris
 * modulo le nombre d'images, sur la partie entière non signée)
 * EN: Frame xFrame brought back into [0, uwNbFrames) keeping its fractional part (the overshoot is taken
 * modulo the number of frames, on the unsigned integer part) */
static MTH_tdxReal PLA_fn_xWrapFrame(MTH_tdxReal xFrame, ubiU16 uwNbFrames)
{
    ubiU32 ulFrame = PLA_fn_ulFloatToU32(xFrame);
    ubiU32 ulWrapped = ulFrame - (ulFrame / uwNbFrames) * uwNbFrames;

    return ((MTH_tdxReal)ulWrapped + xFrame) - (MTH_tdxReal)ulFrame;
}

/* Durée (ms) d'un tour de l'animation secondaire, à sa cadence et au facteur global d'accélération
 * EN: Duration (ms) of one cycle of the secondary animation, at its rate and the global speed-up factor */
static ubiS32 PLA_fn_lSubAnimLoopDuration(tdstAnim3d *p_stAnim)
{
    return R3_FloatToS32(PLA_C_xMilliseconds * ((MTH_tdxReal)p_stAnim->uwNumberOfFrames /
                                                ((MTH_tdxReal)p_stAnim->ucFrameRate * AI_g_xGlobalAccelerationFactor)));
}

/* Avance des animations secondaires en cours : image d'après leur heure de départ ; en fin d'animation, la
 * répétition reprend au début (heure de départ avancée d'autant de tours), le dernier tour la retire
 * EN: Advance of the running secondary animations: frame based on their start time; at the end of animation,
 * the repeat restarts at the beginning (start time advanced by as many cycles), the last cycle removes it */
static void PLA_fn_vUpdateSubAnims(HIE_tdstSuperObject *hSO, tdst3dData *h3dData)
{
    tdstSubAnimInUse *p_stSub = h3dData->stSubAnimInUse.hFirstElement;
    tdstSubAnimInUse *p_stNext = p_stSub != NULL ? p_stSub->hNextBrother : NULL;
    tdstAnim3d *p_stAnim;
    ubiS32 lLoop;
    ubiU8 ucRestore;

    for (; p_stSub != NULL; p_stSub = p_stNext, p_stNext = p_stNext != NULL ? p_stNext->hNextBrother : NULL) {
        p_stAnim = p_stSub->hSubAnim->p_stAnim;
        p_stSub->xCurrentFrame =
            ((MTH_tdxReal)(GAM_g_stEngineStructure.ulCurrentTimerCount - p_stSub->ulStartTime) / PLA_C_xMilliseconds) *
            ((MTH_tdxReal)p_stAnim->ucFrameRate * AI_g_xGlobalAccelerationFactor);
        if (p_stSub->xCurrentFrame < (MTH_tdxReal)p_stSub->hSubAnim->p_stAnim->uwNumberOfFrames)
            continue;
        if (p_stSub->ulStopAtEnd != 0) {
            p_stSub->ulStopAtEnd--;
            fn_vPlayLastSubEventsBeforeRestart(hSO, p_stSub);
            if (p_stSub->ulStopAtEnd == 0) {
                /* dernier tour : retirée et libérée (en mode fixe si l'acteur en fait partie)
                 * EN: last cycle: removed and freed (in fix mode if the actor is part of it) */
                PLA_fn_vUnlinkSubAnim(&p_stSub);
                ucRestore = PLA_C_ucRestoreNone;
                if (fn_bIsInFix(PLA_fn_p_stActorObject(hSO)) && !GAM_fn_bIsEngineInFixMode()) {
                    ucRestore = GAM_fn_bIsEngineInTransitionMode() ? PLA_C_ucRestoreTransition : PLA_C_ucRestoreLevel;
                    GAM_fn_vSetEngineInFixMode();
                }
                HMU_fn_vFree((void **)&p_stSub, PLA_C_ucHmuBlockAnims);
                if (ucRestore == PLA_C_ucRestoreLevel)
                    GAM_fn_vSetEngineInLevelMode();
                else if (ucRestore == PLA_C_ucRestoreTransition)
                    GAM_fn_vSetEngineInTransitionMode();
                continue;
            }
        }
        p_stAnim = p_stSub->hSubAnim->p_stAnim;
        p_stSub->xCurrentFrame = fn_xRModulus(p_stSub->xCurrentFrame, (MTH_tdxReal)p_stAnim->uwNumberOfFrames);
        lLoop = PLA_fn_lSubAnimLoopDuration(p_stSub->hSubAnim->p_stAnim);
        while (!(p_stSub->ulStartTime + (ubiU32)lLoop > GAM_g_stEngineStructure.ulCurrentTimerCount))
            p_stSub->ulStartTime = p_stSub->ulStartTime + (ubiU32)lLoop;
    }
}

/* Changement d'état : libère les animations secondaires qui se jouent (si l'état a été imposé), refait le
 * tableau d'éléments 3D si le nombre de canaux change, libère l'animation intermédiaire quittée, entre dans
 * le nouvel état (événements, cadence). Rend la cadence (vitesse de l'état) ; *p_xNextFrame reçoit l'image
 * d'arrivée d'une animation intermédiaire quittée.
 * EN: State change: frees the playing secondary animations (if the state was forced), rebuilds the 3D element
 * array if the number of channels changes, frees the intermediate animation being left, enters the new
 * state (events, rate). Returns the rate (state speed); *p_xNextFrame receives the arrival frame of an
 * intermediate animation being left. */
static ubiU8 PLA_fn_ucEnterNewState(HIE_tdstSuperObject *hSO, tdst3dData *h3dData, tdstState *hOldState,
                                    tdstState *hNewState, ubiU8 ucNoEvent, MTH_tdxReal *p_xNextFrame)
{
    tdstState *hState;
    tdstAnim3d *p_stAnim;
    tdstEvent *p_stEvent;
    ubiU8 ucSpeed, ucActivation, bForcedFix;
    ubiS32 lI;

    if (hOldState->p_stAnim->ucNumberOfChannels != hNewState->p_stAnim->ucNumberOfChannels
        || h3dData->p_stArrayOfElts3d == NULL
        || hNewState->p_stAnim->ucNumberOfChannels != h3dData->wSizeOfArrayOfElts3d) {
        bForcedFix = PLA_fn_bEnterFixModeIfNeeded(hSO);
        fn_vAllocArrayOfElts3d(h3dData, hNewState->p_stAnim->ucNumberOfChannels);
        if (bForcedFix)
            GAM_fn_vSetEngineInLevelMode();
    }
    h3dData->p_stFrameAnim = NULL;
    if (hOldState->p_stAnim->bIsInterAnim == 1 && hNewState != hOldState) {
        /* fin d'une animation intermédiaire : image d'arrivée gardée, animation et état temporaires libérés
         * EN: end of an intermediate animation: arrival frame kept, temporary animation and state freed */
        bForcedFix = PLA_fn_bEnterFixModeIfNeeded(hSO);
        *p_xNextFrame = (MTH_tdxReal)(ubiU32)fn_uwGetFrameInNextAnimForIntermAnim(hOldState->p_stAnim);
        fn_vDeleteIntermediateAnimation(hOldState->p_stAnim);
        fn_h_TmpStateFree(hOldState);
        if (bForcedFix)
            GAM_fn_vSetEngineInLevelMode();
    }
    MOR_fn_vRemoveMorph2(hSO);
    h3dData->h_CurrentState = hNewState;
    fn_vUpdateCurrentActivationForCharacter(hSO);
    hState = h3dData->h_CurrentState;
    p_stAnim = hState->p_stAnim;
    ucSpeed = (ubiU8)fn_scGetSpeedInState(hState);
    if (ucNoEvent != 0) {
        /* événements ordinaires jusqu'à l'image imposée : compteurs à leur premier appel (1 au moins)
         * EN: ordinary events up to the forced frame: counters on their first call (at least 1) */
        fn_vInitAllEvents(hSO, 0);
        p_stEvent = fn_p_GetEventsAddress(p_stAnim, 0, h3dData->h_CurrentObjectsTable);
        if (p_stEvent != NULL) {
            for (lI = 0; lI < p_stAnim->ucNbEvents && !(p_stEvent->uwFrame > R3_FloatToS32(h3dData->xForcedFrame));
                 lI++, p_stEvent++) {
                if (GAM_fn_ucGetTypeOfEvent(p_stEvent) != PLA_C_ucEventTypeNormal)
                    continue;
                ucActivation = GAM_fn_ucGetFirstCallOfEvent(p_stEvent);
                h3dData->d_ucEventActivation[lI] = ucActivation != 0 ? ucActivation : 1;
            }
        }
    } else {
        fn_vInitAllEvents(hSO, (ubiU16)R3_FloatToS32(h3dData->xForcedFrame));
    }
    fn_v3dDataSetFrameRate(h3dData, ucSpeed);
    return ucSpeed;
}

/* Fin de l'animation courante (ou état modifié) : répétition, ou passage à l'état voulu
 * EN: End of the current animation (or modified state): repeat, or move to the wanted state */
static void PLA_fn_vEndOfAnim(HIE_tdstSuperObject *hSO, tdst3dData *h3dData, tdstState **p_hState,
                              tdstAnim3d **p_stAnim, ubiU8 ucNoEvent)
{
    tdstSubAnimInUse *p_stSub, *p_stNext;
    tdstState *hWanted;
    MTH_tdxReal xFrame, xNextFrame = 0.0f;
    ubiS32 lStart;
    ubiU32 ulPrevious;
    ubiU8 ucFrameRate, bChanged;

    if (h3dData->ucFlagModifState == 0)
        fn_vPlayLastEventsBeforeRestart(hSO);
    else
        fn_vDesInitAllEvents(hSO, h3dData->h_WantedState, 1);

    if (h3dData->ucRepeatAnimation != 0 && h3dData->ucFlagModifState == 0) {
        /* répétition : l'animation reprend au début, à l'avance gardée dans le tour
         * EN: repeat: the animation restarts at the beginning, at the lead kept within the cycle */
        if (PLA_g_lFrameByFrame != 0)
            xNextFrame = 1.0f + h3dData->xCurrentFrame;
        else
            xNextFrame = PLA_C_xMsToSeconds * (MTH_tdxReal)((ubiU32)h3dData->ucFrameRate * (ubiU32)h3dData->ulTimeDelay);
        xFrame = PLA_fn_xWrapFrame(xNextFrame, (*p_stAnim)->uwNumberOfFrames);
        lStart = (ubiS32)GAM_g_stEngineStructure.ulCurrentTimerCount
                 - R3_FloatToS32(PLA_C_xMilliseconds * xFrame / (MTH_tdxReal)h3dData->ucFrameRate);
        if (lStart < 0)
            lStart = 0;
        h3dData->ulStartTime = (ubiU32)lStart;
        h3dData->xCurrentFrame = xFrame;
        h3dData->xLastFrame = PLA_C_xNoLastFrame;
        h3dData->ucRepeatAnimation--;
        return;
    }

    if (h3dData->ucFlagModifState == 0)
        h3dData->h_WantedState = fn_hGetNextStateInState(h3dData->h_CurrentState);
    hWanted = h3dData->h_WantedState;
    if (h3dData->h_CurrentState != hWanted && h3dData->ucFlagModifState == 0)
        fn_vDesInitAllEvents(hSO, NULL, 0);
    if (GAM_g_stEngineStructure.p_stCineList != NULL && GAM_g_stEngineStructure.p_stCineList->hCameraActor == hSO)
        GAM_g_stEngineStructure.p_stCineList->hCameraActor = NULL;
    if (h3dData->ucFlagModifState != 0) {
        /* état imposé : les animations secondaires qui se jouent sont arrêtées et libérées
         * EN: forced state: the playing secondary animations are stopped and freed */
        p_stSub = h3dData->stSubAnimInUse.hFirstElement;
        p_stNext = p_stSub != NULL ? p_stSub->hNextBrother : NULL;
        while (p_stSub != NULL) {
            if (p_stSub->ucMode != 0) {
                fn_vPlayLastSubEventsBeforeRestart(hSO, p_stSub);
                PLA_fn_vUnlinkSubAnim(&p_stSub);
                HMU_fn_vFree((void **)&p_stSub, PLA_C_ucHmuBlockAnims);
            }
            p_stSub = p_stNext;
            p_stNext = p_stNext != NULL ? p_stNext->hNextBrother : NULL;
        }
    }

    bChanged = *p_hState != hWanted || h3dData->ucFlagModifState == 1;
    if (bChanged) {
        ucFrameRate = PLA_fn_ucEnterNewState(hSO, h3dData, *p_hState, hWanted, ucNoEvent, &xNextFrame);
        *p_hState = h3dData->h_CurrentState;
        *p_stAnim = (*p_hState)->p_stAnim;
    } else {
        ucFrameRate = h3dData->ucFrameRate;
    }

    /* image de départ dans l'animation (avance gardée), bornée à la dernière image
     * EN: start frame in the animation (lead kept), clamped to the last frame */
    if (PLA_g_lFrameByFrame != 0)
        xFrame = 1.0f + h3dData->xCurrentFrame;
    else
        xFrame = R3_FMA(PLA_C_xMsToSeconds, (MTH_tdxReal)((ubiU32)ucFrameRate * (ubiU32)h3dData->ulTimeDelay),
                        xNextFrame);
    if ((*p_hState)->h_NextState != NULL && xFrame > 0.0f)
        xFrame = PLA_fn_xWrapFrame(xFrame, (*p_stAnim)->uwNumberOfFrames);
    if (!(xFrame < (MTH_tdxReal)(*p_stAnim)->uwNumberOfFrames))
        xFrame = (MTH_tdxReal)(ubiS32)((*p_stAnim)->uwNumberOfFrames - 1);
    if (bChanged)
        h3dData->bStateJustModified = 1;
    if (h3dData->xForcedFrame != 0.0f) {
        h3dData->xCurrentFrame = h3dData->xForcedFrame;
        h3dData->xForcedFrame = 0.0f;
    } else {
        ulPrevious = PLA_fn_ulFloatToU32(PLA_C_xMilliseconds * xNextFrame / (MTH_tdxReal)h3dData->ucFrameRate);
        lStart = (ubiS32)(h3dData->ulTimePreviousFrame - (ubiU32)h3dData->ulTimeDelay - ulPrevious);
        if (!(lStart > 0))
            lStart = 0;
        h3dData->ulStartTime = (ubiU32)lStart;
        h3dData->xCurrentFrame = xFrame;
        h3dData->xLastFrame = PLA_C_xNoLastFrame;
    }
    h3dData->ucRepeatAnimation = (*p_hState)->ucRepeatAnimation;
    h3dData->ucFlagEndState = 0;
    h3dData->ucFlagModifState = 0;
    h3dData->h_WantedState = *p_hState;
}

/* 0x192590 : une trame de l'animation de l'acteur : fin d'animation (répétition ou état suivant), animations
 * secondaires, image calculée (sauf ucNoFrame) et événements joués (sauf ucNoEvent), vitesses transmises à la
 * dynamique. 0 si l'acteur n'a pas d'état courant.
 * EN: one frame of the actor's animation: end of animation (repeat or next state), secondary animations,
 * computed frame (unless ucNoFrame) and played events (unless ucNoEvent), speeds passed to the dynamics.
 * 0 if the actor has no current state. */
ACP_tdxBool PLA_fn_bDoAnimPlayerForCharacter(HIE_tdstSuperObject *hSO, ubiU8 ucNoFrame, ubiU8 ucNoEvent)
{
    tdst3dData *h3dData = M_hEngineObject(hSO)->h_3dData;
    tdstState *hState = h3dData->h_CurrentState;
    tdstAnim3d *p_stAnim;
    tdstA3dGeneral *p_stGeneral;
    tdstSubAnimInUse *p_stSub;

    if (hState == NULL)
        return 0;
    fn_vChangeStorageBank(h3dData->h_Family->ucStorageBank);
    p_stAnim = hState->p_stAnim;
    if (p_stAnim == NULL) {
        /* état sans animation : l'état voulu devient courant
         * EN: state without animation: the wanted state becomes current */
        PLA_fn_vComputeNextFrame(hSO);
        if (h3dData->h_CurrentState != h3dData->h_WantedState) {
            h3dData->h_CurrentState = h3dData->h_WantedState;
            fn_vUpdateCurrentActivationForCharacter(hSO);
        }
        return 1;
    }
    if (p_stAnim->bIsInterAnim == 0) {
        p_stGeneral = fn_p_GetA3dGENERAL(p_stAnim->uwA3dIndex, 0);
        if (p_stGeneral->uwNbMorphData != 0)
            p_stAnim->p_stMorphData =
                (ubiU8 *)A3D_g_p_vTable384 + (ubiU32)p_stGeneral->uwFirstMorphData * PLA_C_ulMorphDataSize;
        else
            p_stAnim->p_stMorphData = NULL;
    }
    if (p_stAnim->uwNumberOfFrames == (ubiU16)R3_FloatToS32(h3dData->xCurrentFrame) || h3dData->ucFlagModifState == 1)
        PLA_fn_vEndOfAnim(hSO, h3dData, &hState, &p_stAnim, ucNoEvent);

    PLA_fn_vUpdateSubAnims(hSO, h3dData);
    if (ucNoFrame == 0) {
        PLA_fn_vInitAllChildInHeapNewAnim(hSO, p_stAnim, (ubiU16)R3_FloatToS32(h3dData->xCurrentFrame));
        PLA_fn_vDoFrame(p_stAnim, h3dData->xCurrentFrame, hSO);
    }
    if (ucNoEvent == 0)
        fn_vPlayEventsSinceLastOneNoLoop(hSO);
    for (p_stSub = h3dData->stSubAnimInUse.hFirstElement; p_stSub != NULL; p_stSub = p_stSub->hNextBrother)
        fn_vPlaySubEventsSinceLastOneNoLoop(hSO, p_stSub);
    fn_vTransferSpeedInformationPLA_DNM(hSO, h3dData->xLastFrame);
    PLA_fn_vComputeNextFrame(hSO);
    return 1;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiS32 PLA_g_lFrameByFrame;   /* données+0x24a5a0 */
#endif /* R3_NATIVE */
