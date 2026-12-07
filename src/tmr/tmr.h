/*
 * tmr.h — module TMR (minuteries de haute résolution de l'ACP).
 * Dispositions d'après les accès du code.
 */
#ifndef R3_TMR_H
#define R3_TMR_H

#include "../platform/r3_base.h"

/* Valeur d'un compteur de minuterie sur 64 bits (mot fort d'abord) */
typedef struct _stTimerCount {
    ubiU32 ulHighPart;                        /* +0x00 */
    ubiU32 ulLowPart;                         /* +0x04 */
} _stTimerCount;

/* États d'une minuterie (wState) */
#define TMR_C_wTimerFree 0          /* emplacement libre (minuterie non créée) */
#define TMR_C_wTimerCreated 1       /* créée, remise à zéro */
#define TMR_C_wTimerRunning 2       /* en marche */
#define TMR_C_wTimerStopped 3       /* arrêtée */
#define TMR_C_wTimerValueSet 4      /* valeur imposée par TMR_fn_wSetTimerValue */

/* Une minuterie (36 octets ; tableau de TMR_C_wMaxTimers) */
typedef struct TMR_tdstTimer {
    ubiS16 wType;                             /* +0x00 type de compteur (0 ou 1) */
    ubiS16 wState;                            /* +0x02 TMR_C_wTimer… */
    _stTimerCount stStartCount;               /* +0x04 compteur au démarrage */
    _stTimerCount stStopCount;                /* +0x0c compteur à l'arrêt */
    _stTimerCount stOffset;                   /* +0x14 valeur ajoutée à la lecture */
    ubiU8 aUnknown1c[8];                      /* +0x1c non utilisé ici */
} TMR_tdstTimer;
R3_CHECK_OFFSET(TMR_tdstTimer, stOffset, 0x14);
_Static_assert(sizeof(TMR_tdstTimer) == 36, "TMR_tdstTimer");

#define TMR_C_wMaxTimers 16

ubiS16 TMR_fn_wWait(ubiU32 ulDelay);
ubiS16 TMR_fn_wGetTimerFrequency(ubiS16 wTimer, ubiU32 *p_ulFrequency);
ubiS16 TMR_fn_wResetTimer(ubiS16 wTimer);
ubiS16 TMR_fn_wReadTimer(ubiS16 wTimer, _stTimerCount *p_stCount);
ubiS16 TMR_fn_wSetTimerValue(ubiS16 wTimer, _stTimerCount *p_stValue);
ubiS16 TMR_fn_wStopTimer(ubiS16 wTimer);
ubiS16 TMR_fn_wStartTimer(ubiS16 wTimer);
ubiS16 TMR_fn_wCreateTimer(ubiS16 wType);

/* Fonctions d'autres modules pas encore recompilées */
void Erm_fn_v_UpdateLastError(ubiU16 uwErrType, ubiU8 ucModuleId, ubiU32 ulErrNumber, ubiU16 uwMessage,
                              ubiS32 lDebugInfo, ubiU8 ucChannel, ubiU8 ucMessageType, char *p_szText);
void fn_vTimerWait(ubiU32 ulDelay);
void fn_vTimerGetCounter(ubiS16 wType, _stTimerCount *p_stCount);

#endif
