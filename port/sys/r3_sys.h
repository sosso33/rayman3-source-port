/*
 * port/sys/r3_sys.h — couche système du portage : fils, verrous, conditions, attente et temps.
 *
 * Le reste du portage (émulation Win32 de port/, rendu, son…) n'appelle JAMAIS pthreads ni l'API de fils d'une
 * plate-forme : seulement cette interface. Chaque plate-forme fournit un dorsal (port/sys/<plate-forme>/) :
 *   posix/  : macOS, Linux, BSD (pthreads, clock_gettime) ;
 *   à venir : Windows, et les consoles dont la création de fils passe par une API propriétaire (PS Vita :
 *             sceKernelCreateThread, sceKernelCreateMutex, sceKernelCreateCond…).
 * Le dorsal est choisi à la construction (tools/native/build.sh, variable R3_SYS).
 *
 * Contrat :
 *   - les objets sont opaques et alloués par le dorsal ;
 *   - un verrou créé avec bRecursive peut être repris par le fil qui le détient ;
 *   - R3SYS_CondWaitMs attend au plus ulMs millisecondes (R3SYS_INFINITE : sans limite) et rend 1 si réveillé,
 *     0 au bout du délai ; les réveils intempestifs sont permis (l'appelant reteste sa condition) ;
 *   - un fil ne peut pas être suspendu de l'extérieur : seuls création, détachement et identifiant sont requis.
 */
#ifndef R3_SYS_H
#define R3_SYS_H

#include <stddef.h>
#include <stdint.h>

#define R3SYS_INFINITE 0xFFFFFFFFu

typedef struct R3SYS_Thread R3SYS_Thread;
typedef struct R3SYS_Mutex R3SYS_Mutex;
typedef struct R3SYS_Cond R3SYS_Cond;

/* ---- Fils ---- */
/* ulStackSize : taille de pile voulue en octets (0 : défaut du dorsal, au moins 8 Mo ; voir plus bas). NULL si échec. */
R3SYS_Thread *R3SYS_ThreadCreate(void (*p_fnEntry)(void *), void *p_vArg, size_t ulStackSize);
void R3SYS_ThreadDetach(R3SYS_Thread *p_stThread);
uint32_t R3SYS_ThreadCurrentId(void);
void R3SYS_ThreadYield(void);

/* Pile minimale des fils du jeu : GLI_vSendEITToSpriteGenerator garde 426 Ko sur la pile, comme l'original. */
#define R3SYS_C_ulMinThreadStack (8u << 20)

/* ---- Verrous et conditions ---- */
R3SYS_Mutex *R3SYS_MutexCreate(int bRecursive);
void R3SYS_MutexDestroy(R3SYS_Mutex *p_stMutex);
void R3SYS_MutexLock(R3SYS_Mutex *p_stMutex);
void R3SYS_MutexUnlock(R3SYS_Mutex *p_stMutex);

R3SYS_Cond *R3SYS_CondCreate(void);
void R3SYS_CondDestroy(R3SYS_Cond *p_stCond);
int R3SYS_CondWaitMs(R3SYS_Cond *p_stCond, R3SYS_Mutex *p_stMutex, uint32_t ulMs);
void R3SYS_CondBroadcast(R3SYS_Cond *p_stCond);

/* ---- Attente et temps ---- */
void R3SYS_SleepMs(uint32_t ulMs);              /* 0 : rend la main aux autres fils */
uint64_t R3SYS_TimeMonotonicUs(void);           /* horloge monotone, microsecondes */

typedef struct R3SYS_DateTime {
    uint16_t uwYear, uwMonth, uwDayOfWeek, uwDay, uwHour, uwMinute, uwSecond, uwMilliseconds;
} R3SYS_DateTime;
void R3SYS_LocalTime(R3SYS_DateTime *p_stDateTime);

#endif
