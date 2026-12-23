/*
 * port/win32_sync.c — fils, synchronisation, temps et chaînes Win32 imités par le portage Mac (MacDoze).
 * Déclarations côté jeu : src/platform/r3_port.h.
 *
 * Ce fichier ne dépend d'AUCUNE API de plate-forme : fils, verrous, attente et horloge passent par la couche système
 * port/sys/r3_sys.h, dont chaque plate-forme fournit un dorsal (POSIX aujourd'hui ; Windows ou PS Vita, où les fils
 * se créent par une API propriétaire, plus tard).
 *
 * Poignées (« HANDLE ») : un objet `r3_tdstHandle`, de type fil ou sémaphore. WaitForSingleObject attend la fin
 * d'un fil ou prend un sémaphore. Le sémaphore de dessin (EngMain_g_stMainInfo.hDrawSemaphore) est créé par le
 * démarrage du portage (R3_hCreateSemaphore), comme le faisait CMacGame.
 *
 * EN: port/win32_sync.c — Win32 threads, synchronization, time and strings imitated by the Mac port (MacDoze).
 * Game-side declarations: src/platform/r3_port.h.
 *
 * This file depends on NO platform API: threads, locks, waiting and clock go through the system layer
 * port/sys/r3_sys.h, for which each platform provides a backend (POSIX today; Windows or PS Vita, where threads
 * are created through a proprietary API, later).
 *
 * Handles ("HANDLE"): an `r3_tdstHandle` object, of thread or semaphore type. WaitForSingleObject waits for the
 * end of a thread or takes a semaphore. The draw semaphore (EngMain_g_stMainInfo.hDrawSemaphore) is created by
 * the port's startup (R3_hCreateSemaphore), as CMacGame did.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "sys/r3_sys.h"
#include "r3_prof.h"

#define R3_INFINITE 0xFFFFFFFFu
#define R3_WAIT_OBJECT_0 0u
#define R3_WAIT_TIMEOUT 0x102u
#define R3_CREATE_SUSPENDED 0x4u

/* ---- Sections critiques : la structure du jeu (src/platform/r3_port.h, R3_NATIVE) ne contient qu'un pointeur
 * vers le verrou, créé au premier usage (les globales du jeu sont à zéro au départ). Création sans verrou global :
 * le premier fil qui pose son verrou par comparaison-échange gagne, les autres détruisent le leur. ----
 * EN: ---- Critical sections: the game's structure (src/platform/r3_port.h, R3_NATIVE) only contains a pointer
 * to the lock, created on first use (the game's globals are zero at start). Creation without a global lock:
 * the first thread that sets its lock by compare-and-swap wins, the others destroy theirs. ---- */
struct R3_CRITICAL_SECTION_ {
    void *p_vImpl;
};

static R3SYS_Mutex *r3_p_stCsMutex(struct R3_CRITICAL_SECTION_ *p_stSection)
{
    R3SYS_Mutex *p_stMutex = __atomic_load_n((R3SYS_Mutex **)&p_stSection->p_vImpl, __ATOMIC_ACQUIRE);
    if (p_stMutex == NULL) {
        R3SYS_Mutex *p_stNew = R3SYS_MutexCreate(1);    /* réentrant, comme sous Win32
                                                         * EN: reentrant, as under Win32 */
        R3SYS_Mutex *p_stExpected = NULL;
        if (__atomic_compare_exchange_n((R3SYS_Mutex **)&p_stSection->p_vImpl, &p_stExpected, p_stNew, 0,
                                        __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
            p_stMutex = p_stNew;
        else {
            R3SYS_MutexDestroy(p_stNew);
            p_stMutex = p_stExpected;
        }
    }
    return p_stMutex;
}

void InitializeCriticalSection(struct R3_CRITICAL_SECTION_ *p_stSection) { (void)r3_p_stCsMutex(p_stSection); }
void EnterCriticalSection(struct R3_CRITICAL_SECTION_ *p_stSection) { R3SYS_MutexLock(r3_p_stCsMutex(p_stSection)); }
void LeaveCriticalSection(struct R3_CRITICAL_SECTION_ *p_stSection) { R3SYS_MutexUnlock(r3_p_stCsMutex(p_stSection)); }

/* ---- Poignées : fils et sémaphores ---- | EN: ---- Handles: threads and semaphores ---- */
typedef enum { R3_eHandleThread = 1, R3_eHandleSemaphore = 2 } r3_tdeHandleKind;

typedef struct r3_tdstHandle {
    r3_tdeHandleKind eKind;
    R3SYS_Mutex *p_stLock;
    R3SYS_Cond *p_stCond;
    /* fil | EN: thread */
    R3SYS_Thread *p_stThread;
    void (*p_fnStart)(void *);
    void *p_vParameter;
    int bFinished, lSuspendCount;
    uint32_t ulId;
    /* sémaphore | EN: semaphore */
    int32_t lCount, lMax;
} r3_tdstHandle;

static r3_tdstHandle *r3_p_stNewHandle(r3_tdeHandleKind eKind)
{
    r3_tdstHandle *h = calloc(1, sizeof *h);
    h->eKind = eKind;
    h->p_stLock = R3SYS_MutexCreate(0);
    h->p_stCond = R3SYS_CondCreate();
    return h;
}

static void r3_vThreadMain(void *p_vHandle)
{
    r3_tdstHandle *h = p_vHandle;
    R3SYS_MutexLock(h->p_stLock);
    while (h->lSuspendCount > 0)                 /* créé suspendu : attend ResumeThread
                                                  * EN: created suspended: waits for ResumeThread */
        R3SYS_CondWaitMs(h->p_stCond, h->p_stLock, R3SYS_INFINITE);
    R3SYS_MutexUnlock(h->p_stLock);
    h->p_fnStart(h->p_vParameter);
    R3SYS_MutexLock(h->p_stLock);
    h->bFinished = 1;
    R3SYS_CondBroadcast(h->p_stCond);
    R3SYS_MutexUnlock(h->p_stLock);
}

static uint32_t r3_ulNextThreadId = 2;          /* 1 : fil principal | EN: 1: main thread */

void *CreateThread(void *p_stAttributes, uint32_t ulStackSize, void (*p_fnStart)(void *), void *p_vParameter,
                   uint32_t ulFlags, uint32_t *p_ulThreadId)
{
    r3_tdstHandle *h = r3_p_stNewHandle(R3_eHandleThread);
    (void)p_stAttributes;
    h->p_fnStart = p_fnStart;
    h->p_vParameter = p_vParameter;
    h->lSuspendCount = (ulFlags & R3_CREATE_SUSPENDED) ? 1 : 0;
    h->ulId = __atomic_fetch_add(&r3_ulNextThreadId, 1, __ATOMIC_SEQ_CST);
    h->p_stThread = R3SYS_ThreadCreate(r3_vThreadMain, h, ulStackSize);
    if (h->p_stThread == NULL)
        return NULL;                             /* la poignée est perdue, comme un échec de CreateThread
                                                  * EN: the handle is lost, like a CreateThread failure */
    if (p_ulThreadId)
        *p_ulThreadId = h->ulId;
    return h;
}

/* Un fil ne peut pas être suspendu de l'extérieur sur toutes les plates-formes. Le jeu ne suspend que le fil de
 * transition qu'il a créé suspendu (src/ai_engine/game.c) : le compteur n'agit qu'avant le premier ResumeThread.
 * EN: A thread cannot be suspended from outside on all platforms. The game only suspends the transition thread
 * that it created suspended (src/ai_engine/game.c): the counter only acts before the first ResumeThread. */
uint32_t SuspendThread(void *hThread)
{
    r3_tdstHandle *h = hThread;
    uint32_t ulPrev;
    R3SYS_MutexLock(h->p_stLock);
    ulPrev = (uint32_t)h->lSuspendCount++;
    R3SYS_MutexUnlock(h->p_stLock);
    return ulPrev;
}

uint32_t ResumeThread(void *hThread)
{
    r3_tdstHandle *h = hThread;
    uint32_t ulPrev;
    R3SYS_MutexLock(h->p_stLock);
    ulPrev = (uint32_t)h->lSuspendCount;
    if (h->lSuspendCount > 0)
        h->lSuspendCount--;
    R3SYS_CondBroadcast(h->p_stCond);
    R3SYS_MutexUnlock(h->p_stLock);
    return ulPrev;
}

int32_t SetThreadPriority(void *hThread, int32_t lPriority) { (void)hThread; (void)lPriority; return 1; }

void *R3_hCreateSemaphore(int32_t lInitial, int32_t lMax)
{
    r3_tdstHandle *h = r3_p_stNewHandle(R3_eHandleSemaphore);
    h->lCount = lInitial;
    h->lMax = lMax;
    return h;
}

int32_t ReleaseSemaphore(void *hSemaphore, int32_t lReleaseCount, int32_t *p_lPreviousCount)
{
    r3_tdstHandle *h = hSemaphore;
    int32_t bOk = 1;
    /* poignée nulle (le jeu remet le sémaphore de dessin à NULL à la fermeture, puis le relâche encore une fois) :
     * échec, comme sous Windows
     * EN: null handle (the game resets the draw semaphore to NULL at shutdown, then releases it once more):
     * failure, as under Windows */
    if (h == NULL)
        return 0;
    R3SYS_MutexLock(h->p_stLock);
    if (p_lPreviousCount)
        *p_lPreviousCount = h->lCount;
    if (h->lCount + lReleaseCount > h->lMax)
        bOk = 0;
    else
        h->lCount += lReleaseCount;
    R3SYS_CondBroadcast(h->p_stCond);
    R3SYS_MutexUnlock(h->p_stLock);
    return bOk;
}

uint32_t WaitForSingleObject(void *hHandle, uint32_t ulMilliseconds)
{
    r3_tdstHandle *h = hHandle;
    uint32_t ulResult = R3_WAIT_OBJECT_0;
    uint64_t ullDeadline = 0;
    if (h == NULL)
        return R3_WAIT_OBJECT_0;
    if (ulMilliseconds != R3_INFINITE)
        ullDeadline = R3SYS_TimeMonotonicUs() + (uint64_t)ulMilliseconds * 1000u;
    R3SYS_MutexLock(h->p_stLock);
    for (;;) {
        if (h->eKind == R3_eHandleSemaphore && h->lCount > 0) {
            h->lCount--;
            break;
        }
        if (h->eKind == R3_eHandleThread && h->bFinished)
            break;
        if (ulMilliseconds == R3_INFINITE) {
            R3SYS_CondWaitMs(h->p_stCond, h->p_stLock, R3SYS_INFINITE);
            continue;
        }
        uint64_t ullNow = R3SYS_TimeMonotonicUs();
        if (ullNow >= ullDeadline) {
            ulResult = R3_WAIT_TIMEOUT;
            break;
        }
        R3SYS_CondWaitMs(h->p_stCond, h->p_stLock, (uint32_t)((ullDeadline - ullNow + 999u) / 1000u));
    }
    R3SYS_MutexUnlock(h->p_stLock);
    return ulResult;
}

int32_t CloseHandle(void *hObject)
{
    r3_tdstHandle *h = hObject;
    if (h == NULL)
        return 0;
    if (h->eKind == R3_eHandleThread && h->p_stThread)
        R3SYS_ThreadDetach(h->p_stThread);
    /* l'objet est gardé : un fil détaché peut encore y écrire sa fin
     * EN: the object is kept: a detached thread may still write its end into it */
    return 1;
}

uint32_t GetCurrentThreadId(void) { return R3SYS_ThreadCurrentId(); }
void Sleep(uint32_t ulMilliseconds)
{
    R3PROF_Begin(R3PROF_SOMMEIL_JEU);
    R3SYS_SleepMs(ulMilliseconds);
    R3PROF_End(R3PROF_SOMMEIL_JEU);
}

/* ---- Temps ---- | EN: ---- Time ---- */
uint32_t timeGetTime(void) { return (uint32_t)(R3SYS_TimeMonotonicUs() / 1000u); }

/* Le portage Mac range le compteur de 64 bits mot fort d'abord (_stTimerCount : ulHighPart, ulLowPart ;
 * src/tmr/tmr.h) : on garde cet ordre de mots quel que soit l'hôte. Fréquence : la microseconde.
 * EN: The Mac port stores the 64-bit counter high word first (_stTimerCount: ulHighPart, ulLowPart;
 * src/tmr/tmr.h): this word order is kept whatever the host. Frequency: the microsecond. */
/* Attente passive : le jeu attend en relisant ce compteur en boucle (GLI_DRV_vFlipDeviceWithSyncro, src/gli/gli_v8.c,
 * jusqu'à la durée d'image visée), ce qui occupait un cœur à 100 %. Une série de lectures rapprochées (moins de
 * R3_C_ulPollGapUs entre deux, R3_C_ulPollStreak d'affilée, sur le même fil) est une telle attente : chaque lecture
 * suivante dort d'abord R3_C_ulPollSleepUs. L'attente dépasse son terme d'au plus ~0,3 ms ; une lecture isolée
 * n'est jamais retardée. R3_BUSY_WAIT=1 rend l'attente active de l'original.
 *
 * EN: Passive wait: the game waits by rereading this counter in a loop (GLI_DRV_vFlipDeviceWithSyncro,
 * src/gli/gli_v8.c, until the targeted frame duration), which kept a core at 100%. A series of closely spaced
 * reads (less than R3_C_ulPollGapUs between two, R3_C_ulPollStreak in a row, on the same thread) is such a wait:
 * each following read first sleeps R3_C_ulPollSleepUs. The wait overruns its term by at most ~0.3 ms; an
 * isolated read is never delayed. R3_BUSY_WAIT=1 restores the original's busy wait. */
#define R3_C_ulPollGapUs 50u
#define R3_C_ulPollStreak 16u
#define R3_C_ulPollSleepUs 250u
static void r3_vThrottlePolling(void)
{
    static _Thread_local uint64_t ullLast;
    static _Thread_local uint32_t ulStreak;
    static int iBusy = -1;
    uint64_t ullNow = R3SYS_TimeMonotonicUs();
    if (iBusy < 0) {
        const char *sz = getenv("R3_BUSY_WAIT");
        iBusy = sz != NULL && *sz != '\0' && *sz != '0';
    }
    if (iBusy)
        return;
    ulStreak = (ullNow - ullLast < R3_C_ulPollGapUs) ? ulStreak + 1 : 0;
    if (ulStreak >= R3_C_ulPollStreak) {
        R3PROF_Begin(R3PROF_ATTENTE_PASSIVE);
        R3SYS_SleepUs(R3_C_ulPollSleepUs);
        R3PROF_End(R3PROF_ATTENTE_PASSIVE);
        ullNow = R3SYS_TimeMonotonicUs();
    }
    ullLast = ullNow;
}

int32_t QueryPerformanceCounter(void *p_stCount)
{
    uint64_t ullUs;
    r3_vThrottlePolling();
    ullUs = R3SYS_TimeMonotonicUs();
    ((uint32_t *)p_stCount)[0] = (uint32_t)(ullUs >> 32);
    ((uint32_t *)p_stCount)[1] = (uint32_t)ullUs;
    return 1;
}

int32_t QueryPerformanceFrequency(void *p_stFrequency)
{
    ((uint32_t *)p_stFrequency)[0] = 0;
    ((uint32_t *)p_stFrequency)[1] = 1000000u;
    return 1;
}

typedef struct R3_SYSTEMTIME {
    uint16_t wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds;
} R3_SYSTEMTIME;

void GetLocalTime(R3_SYSTEMTIME *p_stTime)
{
    R3SYS_DateTime st;
    R3SYS_LocalTime(&st);
    p_stTime->wYear = st.uwYear;
    p_stTime->wMonth = st.uwMonth;
    p_stTime->wDayOfWeek = st.uwDayOfWeek;
    p_stTime->wDay = st.uwDay;
    p_stTime->wHour = st.uwHour;
    p_stTime->wMinute = st.uwMinute;
    p_stTime->wSecond = st.uwSecond;
    p_stTime->wMilliseconds = st.uwMilliseconds;
}

/* ---- Chaînes ---- | EN: ---- Strings ---- */
char *lstrcatA(char *szDst, const char *szSrc) { return strcat(szDst, szSrc); }
char *lstrcpyA(char *szDst, const char *szSrc) { return strcpy(szDst, szSrc); }
int32_t lstrlenA(const char *szString) { return szString ? (int32_t)strlen(szString) : 0; }
int stricmp(const char *szA, const char *szB) { return strcasecmp(szA, szB); }
int strcmpi(const char *szA, const char *szB) { return strcasecmp(szA, szB); }

char *strupr(char *szString)
{
    for (char *p = szString; *p; p++)
        if (*p >= 'a' && *p <= 'z')
            *p = (char)(*p - 'a' + 'A');
    return szString;
}

char *itoa(int iValue, char *szDst, int iRadix)
{
    char szTmp[40];
    unsigned int uiValue = (iRadix == 10 && iValue < 0) ? (unsigned int)(-(long long)iValue) : (unsigned int)iValue;
    int i = 0, j = 0;
    if (iRadix < 2 || iRadix > 36) {
        szDst[0] = '\0';
        return szDst;
    }
    do {
        unsigned int d = uiValue % (unsigned int)iRadix;
        szTmp[i++] = (char)(d < 10 ? '0' + d : 'a' + d - 10);
        uiValue /= (unsigned int)iRadix;
    } while (uiValue);
    if (iRadix == 10 && iValue < 0)
        szDst[j++] = '-';
    while (i)
        szDst[j++] = szTmp[--i];
    szDst[j] = '\0';
    return szDst;
}

void OutputDebugStringA(const char *szMessage) { fputs(szMessage, stderr); }

/* GlobalAlloc : bloc mémoire (le jeu ne s'en sert que pour des tampons ; GMEM_ZEROINIT 0x40 respecté)
 * EN: GlobalAlloc: memory block (the game only uses it for buffers; GMEM_ZEROINIT 0x40 honored) */
void *GlobalAlloc(uint32_t ulFlags, uint32_t ulBytes)
{
    void *p = (ulFlags & 0x40) ? calloc(1, ulBytes ? ulBytes : 1) : malloc(ulBytes ? ulBytes : 1);
    R3PROF_TrackAlloc(p, ulBytes);          /* blocs du jeu, pour le profileur (port/r3_prof.c)
                                             * EN: game blocks, for the profiler (port/r3_prof.c) */
    return p;
}
void *GlobalFree(void *hMem)
{
    R3PROF_TrackFree(hMem);
    free(hMem);
    return NULL;
}

/* ---- Objets nommés (WinMain) : sémaphore de dessin, mutex d'instance unique ----
 * EN: ---- Named objects (WinMain): draw semaphore, single-instance mutex ---- */
static uint32_t r3_ulLastError;
#define R3_ERROR_ALREADY_EXISTS 183u

void *CreateSemaphoreA(void *p_stAttributes, int32_t lInitialCount, int32_t lMaximumCount, const char *szName)
{
    (void)p_stAttributes; (void)szName;
    r3_ulLastError = 0;
    return R3_hCreateSemaphore(lInitialCount, lMaximumCount);
}

/* Mutex nommé : une seule instance du jeu par processus (l'exclusion entre processus n'est pas reprise)
 * EN: Named mutex: only one instance of the game per process (exclusion between processes is not reproduced) */
void *CreateMutexA(void *p_stAttributes, int32_t bInitialOwner, const char *szName)
{
    static char a8_64_szNames[8][64];
    static int iNbNames;
    (void)p_stAttributes; (void)bInitialOwner;
    r3_ulLastError = 0;
    for (int i = 0; szName && i < iNbNames; i++)
        if (strcmp(a8_64_szNames[i], szName) == 0) {
            r3_ulLastError = R3_ERROR_ALREADY_EXISTS;
            return (void *)(uintptr_t)(i + 1);
        }
    if (szName && iNbNames < 8)
        snprintf(a8_64_szNames[iNbNames++], 64, "%s", szName);
    return (void *)(uintptr_t)(iNbNames ? iNbNames : 1);
}

uint32_t GetLastError(void) { return r3_ulLastError; }
uint32_t SetErrorMode(uint32_t ulMode) { (void)ulMode; return 0; }
