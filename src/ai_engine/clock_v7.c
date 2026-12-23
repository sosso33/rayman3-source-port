/*
 * clock_v7.c — horloge du moteur (avance d'une trame : heure en millisecondes, compteurs cycliques, heure locale
 * relue toutes les 60 trames).
 * EN: clock_v7.c — engine clock (advance by one frame: time in milliseconds, cyclic counters, local time
 * reread every 60 frames).
 */
#include "ai_engine.h"
#include "../platform/r3_port.h"
#include "../ai/ai.h"

#define C_lLocalTimeRefreshTrames 60          /* l'heure locale est relue toutes les 60 trames
                                               * EN: the local time is reread every 60 frames */
#define C_lFirstCyclicCounter 1               /* a_ulClockCounters[i] compte de 0 à i (i = 1 à 14)
                                               * EN: a_ulClockCounters[i] counts from 0 to i (i = 1 to 14) */
#define C_ulClockMixFactor 5
#define C_lCheatIncDeltaTime 1                /* AI_g_a_p_fnCheatFunctions[1] : fnIncDeltaTime
                                               * EN: AI_g_a_p_fnCheatFunctions[1]: fnIncDeltaTime */

typedef void (*tdfnCheatFunction)(void);
ubiU32 fn_ulDetermineUsefulDT(void);

extern ubiS32 GAM_g_lLocalTimeTrameCounter;
extern R3_SYSTEMTIME GAM_g_stLocalTime;
extern ubiU32 GAM_g_ulClockTickRemainder;
extern ubiU32 GAM_g_ulClockMix;
extern tdfnCheatFunction AI_g_a_p_fnCheatFunctions[];



/* 0x1aa620 — avance l'horloge du moteur d'une trame : numéro de trame, heure en ms d'après le chronomètre (reste
 * des tics gardé pour la trame suivante), durée utile de la trame, compteurs cycliques
 * EN: advances the engine clock by one frame: frame number, time in ms from the timer (remainder
 * of the ticks kept for the next frame), useful duration of the frame, cyclic counters */
void fn_vActualizeEngineClock(void)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    ubiU32 *p_ulClockMix = &GAM_g_ulClockMix;
    _stTimerCount stCount;
    ubiU32 ulTicks;
    ubiU32 ulMilliSeconds;
    ubiU32 bCheat;
    ubiS32 lI;

    GAM_g_lLocalTimeTrameCounter++;
    if (GAM_g_lLocalTimeTrameCounter >= C_lLocalTimeRefreshTrames) {
        GetLocalTime(&GAM_g_stLocalTime);
        GAM_g_lLocalTimeTrameCounter = 0;
    }

    bCheat = AI_g_stCheatCodes.bCheat676;
    p_stEngine->ulTrameNumber++;
    if (bCheat != 0)
        AI_g_a_p_fnCheatFunctions[C_lCheatIncDeltaTime]();

    TMR_fn_wReadTimer(p_stEngine->wEngineTimer, &stCount);
    /* les deux branches de l'original (mot fort égal ou non) calculent la même chose
     * EN: both branches of the original (high word equal or not) compute the same thing */
    ulTicks = stCount.ulLowPart - p_stEngine->stLastCount.ulLowPart + GAM_g_ulClockTickRemainder;
    ulMilliSeconds = ulTicks / p_stEngine->ulTicksPerMilliSecond;
    p_stEngine->stLastCount.ulHighPart = stCount.ulHighPart;
    p_stEngine->stLastCount.ulLowPart = stCount.ulLowPart;
    p_stEngine->ulDeltaTimerCount = ulMilliSeconds;
    p_stEngine->ulCurrentTimerCount += ulMilliSeconds;
    GAM_g_ulClockTickRemainder = ulTicks - ulMilliSeconds * p_stEngine->ulTicksPerMilliSecond;

    p_stEngine->ulUsefulDeltaTime = fn_ulDetermineUsefulDT();
    *p_ulClockMix = (*p_ulClockMix + p_stEngine->ulCurrentTimerCount) * C_ulClockMixFactor;

    for (lI = C_lFirstCyclicCounter; lI < C_lNbEngineClockCounters; lI++) {
        if (p_stEngine->a_ulClockCounters[lI] == (ubiU32)lI)
            p_stEngine->a_ulClockCounters[lI] = 0;
        else
            p_stEngine->a_ulClockCounters[lI]++;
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
extern char r3n_fnIncDeltaTime[] __asm__(R3_ASM_NAME("fnIncDeltaTime"));
extern char r3n_fnInvertPad[] __asm__(R3_ASM_NAME("fnInvertPad"));
tdfnCheatFunction AI_g_a_p_fnCheatFunctions[3] = {0, (void *)r3n_fnIncDeltaTime, (void *)r3n_fnInvertPad};   /* données+0x12120 */
ubiS32 GAM_g_lLocalTimeTrameCounter;   /* données+0x4570 */
R3_SYSTEMTIME GAM_g_stLocalTime;   /* données+0x24b688 */
ubiU32 GAM_g_ulClockMix;   /* données+0x2708d8 */
ubiU32 GAM_g_ulClockTickRemainder;   /* données+0x4574 */
#endif /* R3_NATIVE */
