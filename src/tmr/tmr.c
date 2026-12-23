/*
 * tmr.c — module TMR : minuteries de haute résolution (création, marche, arrêt, lecture).
 * Globales : src/tmr/globals.tsv.
 * EN: tmr.c — TMR module: high-resolution timers (creation, start, stop, reading).
 * Globals: src/tmr/globals.tsv.
 */
#include "tmr.h"
#include "../platform/r3_port.h"

extern ubiU8 TMR_g_ucModuleId;
extern ubiS16 TMR_g_wInitialized;
extern ubiS16 TMR_g_wNbTimers;
extern TMR_tdstTimer TMR_g_a_stTimers[TMR_C_wMaxTimers];
extern ubiU32 TMR_g_a_ulHighResFrequency[];
extern ubiU32 TMR_g_a_ulFrequency[];

/* Codes d'erreur transmis au gestionnaire d'erreurs | EN: Error codes passed to the error handler */
#define TMR_C_ErrNotInitialized 2
#define TMR_C_ErrBadType 3
#define TMR_C_ErrUnknownFrequency 4
#define TMR_C_ErrBadTimer 5
#define TMR_C_ErrBadTimerType 6
#define TMR_C_ErrNoMoreTimer 7

/* Valeur renvoyée en cas d'erreur | EN: Value returned on error */
#define TMR_C_wError 0x7fff

#define TMR_C_wLastCounterType 1

/* Signale une erreur du module et renvoie le code d'échec | EN: Signals a module error and returns the failure code */
static ubiS16 TMR_fn_wError(ubiU16 uwError)
{
    Erm_fn_v_UpdateLastError(1, TMR_g_ucModuleId, 0, uwError, -1, 255, 255, NULL);
    return TMR_C_wError;
}

/* Compteur -= départ (sur 64 bits). Si les mots forts sont égaux, le mot fort du résultat est mis à 0 sans
 * tenir compte de la retenue (comme l'original).
 * EN: Counter -= start (on 64 bits). If the high words are equal, the high word of the result is set to 0
 * without taking the borrow into account (like the original). */
static void TMR_fn_vSubtractStart(_stTimerCount *p_stCount, ubiU32 ulStartHigh, ubiU32 ulStartLow)
{
    if (p_stCount->ulHighPart == ulStartHigh) {
        p_stCount->ulLowPart -= ulStartLow;
        p_stCount->ulHighPart = 0;
        return;
    }
    if (p_stCount->ulLowPart >= ulStartLow) {
        p_stCount->ulLowPart -= ulStartLow;
    } else {
        p_stCount->ulLowPart -= ulStartLow;
        p_stCount->ulHighPart -= 1;
    }
    p_stCount->ulHighPart -= ulStartHigh;
}

/* 0x9c80 : attente active | EN: busy wait */
ubiS16 TMR_fn_wWait(ubiU32 ulDelay)
{
    if (TMR_g_wInitialized == 0)
        return TMR_fn_wError(TMR_C_ErrNotInitialized);
    fn_vTimerWait(ulDelay);
    return 0;
}

/* 0x9d10 : fréquence du compteur d'une minuterie (l'index n'est pas vérifié)
 * EN: frequency of the counter of a timer (the index is not checked) */
ubiS16 TMR_fn_wGetTimerFrequency(ubiS16 wTimer, ubiU32 *p_ulFrequency)
{
    TMR_tdstTimer *p_stTimer;
    ubiS16 wType;

    if (TMR_g_wInitialized == 0)
        return TMR_fn_wError(TMR_C_ErrNotInitialized);
    p_stTimer = &TMR_g_a_stTimers[wTimer];
    if (p_stTimer->wState == TMR_C_wTimerFree)
        return TMR_fn_wError(TMR_C_ErrBadTimer);
    wType = p_stTimer->wType;
    if (wType <= TMR_C_wLastCounterType)
        *p_ulFrequency = TMR_g_a_ulFrequency[wType];
    else
        *p_ulFrequency = TMR_g_a_ulHighResFrequency[wType - 5];
    return 0;
}

/* 0x9e60 : remet une minuterie à zéro (état « créée ») | EN: resets a timer to zero ("created" state) */
ubiS16 TMR_fn_wResetTimer(ubiS16 wTimer)
{
    TMR_tdstTimer *p_stTimer;

    if (TMR_g_wInitialized == 0)
        return TMR_fn_wError(TMR_C_ErrNotInitialized);
    if (wTimer >= TMR_C_wMaxTimers)
        return TMR_fn_wError(TMR_C_ErrBadTimer);
    p_stTimer = &TMR_g_a_stTimers[wTimer];
    if (p_stTimer->wState == TMR_C_wTimerFree)
        return TMR_fn_wError(TMR_C_ErrBadTimer);
    if (p_stTimer->wType > TMR_C_wLastCounterType)
        return TMR_fn_wError(TMR_C_ErrBadTimerType);
    p_stTimer->wState = TMR_C_wTimerCreated;
    p_stTimer->stStartCount.ulLowPart = 0;
    p_stTimer->stStartCount.ulHighPart = 0;
    p_stTimer->stStopCount.ulLowPart = 0;
    p_stTimer->stStopCount.ulHighPart = 0;
    p_stTimer->stOffset.ulLowPart = 0;
    p_stTimer->stOffset.ulHighPart = 0;
    return 0;
}

/* 0x9fd0 : temps écoulé = (compteur courant ou d'arrêt) - départ + décalage
 * EN: elapsed time = (current or stop counter) - start + offset */
ubiS16 TMR_fn_wReadTimer(ubiS16 wTimer, _stTimerCount *p_stCount)
{
    TMR_tdstTimer *p_stTimer;
    ubiS16 wState;
    ubiU32 ulLow, ulNewLow;

    if (TMR_g_wInitialized == 0)
        return TMR_fn_wError(TMR_C_ErrNotInitialized);
    if (wTimer >= TMR_C_wMaxTimers)
        return TMR_fn_wError(TMR_C_ErrBadTimer);
    p_stTimer = &TMR_g_a_stTimers[wTimer];
    wState = p_stTimer->wState;
    if (wState == TMR_C_wTimerFree)
        return TMR_fn_wError(TMR_C_ErrBadTimer);
    if (p_stTimer->wType > TMR_C_wLastCounterType)
        return TMR_fn_wError(TMR_C_ErrBadTimerType);

    switch (wState) {
    case TMR_C_wTimerRunning:
        fn_vTimerGetCounter(p_stTimer->wType, p_stCount);
        TMR_fn_vSubtractStart(p_stCount, p_stTimer->stStartCount.ulHighPart, p_stTimer->stStartCount.ulLowPart);
        break;
    case TMR_C_wTimerStopped:
        p_stCount->ulLowPart = p_stTimer->stStopCount.ulLowPart;
        p_stCount->ulHighPart = p_stTimer->stStopCount.ulHighPart;
        TMR_fn_vSubtractStart(p_stCount, p_stTimer->stStartCount.ulHighPart, p_stTimer->stStartCount.ulLowPart);
        break;
    case TMR_C_wTimerCreated:
    case TMR_C_wTimerValueSet:
        p_stCount->ulHighPart = 0;
        p_stCount->ulLowPart = 0;
        break;
    default:
        break;
    }

    /* ajout du décalage sur 64 bits | EN: addition of the offset on 64 bits */
    ulLow = p_stCount->ulLowPart;
    ulNewLow = ulLow + p_stTimer->stOffset.ulLowPart;
    if (ulNewLow < ulLow)
        p_stCount->ulHighPart += 1;
    p_stCount->ulLowPart = ulNewLow;
    p_stCount->ulHighPart += p_stTimer->stOffset.ulHighPart;
    return 0;
}

/* 0xa290 : impose la valeur d'une minuterie (l'état n'est pas vérifié)
 * EN: imposes the value of a timer (the state is not checked) */
ubiS16 TMR_fn_wSetTimerValue(ubiS16 wTimer, _stTimerCount *p_stValue)
{
    TMR_tdstTimer *p_stTimer;

    if (TMR_g_wInitialized == 0)
        return TMR_fn_wError(TMR_C_ErrNotInitialized);
    if (wTimer >= TMR_C_wMaxTimers)
        return TMR_fn_wError(TMR_C_ErrBadTimer);
    p_stTimer = &TMR_g_a_stTimers[wTimer];
    if (p_stTimer->wType > TMR_C_wLastCounterType)
        return TMR_fn_wError(TMR_C_ErrBadTimerType);
    p_stTimer->stOffset.ulLowPart = p_stValue->ulLowPart;
    p_stTimer->stOffset.ulHighPart = p_stValue->ulHighPart;
    p_stTimer->wState = TMR_C_wTimerValueSet;
    return 0;
}

/* 0xa3c0 : arrête une minuterie (mémorise le compteur d'arrêt) | EN: stops a timer (stores the stop counter) */
ubiS16 TMR_fn_wStopTimer(ubiS16 wTimer)
{
    TMR_tdstTimer *p_stTimer;
    _stTimerCount stNow;

    if (TMR_g_wInitialized == 0)
        return TMR_fn_wError(TMR_C_ErrNotInitialized);
    if (wTimer >= TMR_C_wMaxTimers)
        return TMR_fn_wError(TMR_C_ErrBadTimer);
    p_stTimer = &TMR_g_a_stTimers[wTimer];
    if (p_stTimer->wState == TMR_C_wTimerFree)
        return TMR_fn_wError(TMR_C_ErrBadTimer);
    if (p_stTimer->wType > TMR_C_wLastCounterType)
        return TMR_fn_wError(TMR_C_ErrBadTimerType);
    if (p_stTimer->wState == TMR_C_wTimerRunning) {
        fn_vTimerGetCounter(p_stTimer->wType, &stNow);
        p_stTimer->stStopCount.ulLowPart = stNow.ulLowPart;
        p_stTimer->stStopCount.ulHighPart = stNow.ulHighPart;
    }
    if (p_stTimer->wState == TMR_C_wTimerValueSet) {
        /* la valeur imposée devient le temps d'arrêt, compté depuis 0
         * EN: the imposed value becomes the stop time, counted from 0 */
        p_stTimer->stStopCount.ulLowPart = p_stTimer->stOffset.ulLowPart;
        p_stTimer->stStopCount.ulHighPart = p_stTimer->stOffset.ulHighPart;
        p_stTimer->stOffset.ulLowPart = 0;
        p_stTimer->stOffset.ulHighPart = 0;
        p_stTimer->stStartCount.ulLowPart = 0;
        p_stTimer->stStartCount.ulHighPart = 0;
    }
    p_stTimer->wState = TMR_C_wTimerStopped;
    return 0;
}

/* 0xa580 : démarre une minuterie (le décalage est gardé si une valeur a été imposée)
 * EN: starts a timer (the offset is kept if a value was imposed) */
ubiS16 TMR_fn_wStartTimer(ubiS16 wTimer)
{
    TMR_tdstTimer *p_stTimer;
    _stTimerCount stNow;

    if (TMR_g_wInitialized == 0)
        return TMR_fn_wError(TMR_C_ErrNotInitialized);
    if (wTimer >= TMR_C_wMaxTimers)
        return TMR_fn_wError(TMR_C_ErrBadTimer);
    p_stTimer = &TMR_g_a_stTimers[wTimer];
    if (p_stTimer->wState == TMR_C_wTimerFree)
        return TMR_fn_wError(TMR_C_ErrBadTimer);
    if (p_stTimer->wType > TMR_C_wLastCounterType)
        return TMR_fn_wError(TMR_C_ErrBadTimerType);
    fn_vTimerGetCounter(p_stTimer->wType, &stNow);
    p_stTimer->stStartCount.ulLowPart = stNow.ulLowPart;
    p_stTimer->stStartCount.ulHighPart = stNow.ulHighPart;
    if (p_stTimer->wState != TMR_C_wTimerValueSet) {
        p_stTimer->stOffset.ulLowPart = 0;
        p_stTimer->stOffset.ulHighPart = 0;
    }
    p_stTimer->wState = TMR_C_wTimerRunning;
    return 0;
}

/* 0xa720 : crée une minuterie du type demandé ; renvoie son index
 * EN: creates a timer of the requested type; returns its index */
ubiS16 TMR_fn_wCreateTimer(ubiS16 wType)
{
    ubiS16 wTimer;

    if (TMR_g_wInitialized == 0)
        return TMR_fn_wError(TMR_C_ErrNotInitialized);
    if (TMR_g_wNbTimers == TMR_C_wMaxTimers)
        return TMR_fn_wError(TMR_C_ErrNoMoreTimer);
    if (wType > TMR_C_wLastCounterType)
        return TMR_fn_wError(TMR_C_ErrBadType);
    if (TMR_g_a_ulFrequency[wType] == 0)
        return TMR_fn_wError(TMR_C_ErrUnknownFrequency);
    for (wTimer = 0; wTimer < TMR_C_wMaxTimers; wTimer++) {
        if (TMR_g_a_stTimers[wTimer].wState == TMR_C_wTimerFree)
            break;
    }
    if (wTimer == TMR_C_wMaxTimers)
        return TMR_fn_wError(TMR_C_ErrNoMoreTimer);
    TMR_g_a_stTimers[wTimer].wType = wType;
    TMR_g_wNbTimers++;
    TMR_g_a_stTimers[wTimer].wState = TMR_C_wTimerCreated;
    return wTimer;
}

/* ---- lot jeu ---- | EN: ---- game batch ---- */
extern ubiS16 TMR_g_wErmInitDone;

ubiU8 Erm_fn_ucInitErrMsg(void);
ubiU32 fn_ulTimerTickPerSecond(ubiS16 wType);
ubiU32 fn_ulTimerEventTickPerSecond(ubiS16 wType);

/* 0xa8f0 — initialise le module au premier appel (minuteries vides, fréquences des compteurs) ; compte les
 * appels. Rend toujours 0.
 * EN: initializes the module on the first call (empty timers, counter frequencies); counts the calls. Always
 * returns 0. */
ubiS16 TMR_fn_wInitLibrary(void)
{
    ubiU32 ulEventFrequency;

    if (TMR_g_wInitialized != 0)
        return 0;
    memset(TMR_g_a_stTimers, 0, sizeof(TMR_tdstTimer) * TMR_C_wMaxTimers);
    TMR_g_wNbTimers = 0;
    TMR_g_a_ulFrequency[1] = fn_ulTimerTickPerSecond(1);
    ulEventFrequency = fn_ulTimerEventTickPerSecond(1);
    TMR_g_a_ulHighResFrequency[1] = ulEventFrequency;
    if (TMR_g_wErmInitDone == 0) {
        if (TMR_g_ucModuleId == 255)
            TMR_g_ucModuleId = Erm_fn_ucInitErrMsg();
        TMR_g_wErmInitDone = 1;
    }
    TMR_g_wInitialized++;
    return 0;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
TMR_tdstTimer TMR_g_a_stTimers[TMR_C_wMaxTimers];   /* données+0x1fda0 */
ubiU32 TMR_g_a_ulFrequency[2];   /* données+0x1ffec */
ubiU32 TMR_g_a_ulHighResFrequency[3];   /* données+0x1ffe0 */
ubiU8 TMR_g_ucModuleId = 0xffu;   /* données+0x133c0 */
ubiS16 TMR_g_wErmInitDone;   /* données+0x1fd94 */
ubiS16 TMR_g_wInitialized;   /* données+0x1fd96 */
ubiS16 TMR_g_wNbTimers;   /* données+0x1fd98 */
#endif /* R3_NATIVE */
