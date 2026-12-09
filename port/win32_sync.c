/*
 * port/win32_sync.c — fils, synchronisation, temps et chaînes Win32 imités par le portage Mac (MacDoze), servis en
 * natif par pthreads et la bibliothèque C de l'hôte. Déclarations côté jeu : src/platform/r3_port.h.
 *
 * Poignées (« HANDLE ») : un objet du portage, `r3_tdstHandle`, de type fil ou sémaphore. WaitForSingleObject attend
 * la fin d'un fil ou prend un sémaphore. Le sémaphore de dessin (EngMain_g_stMainInfo.hDrawSemaphore) est créé par le
 * démarrage du portage (R3_hCreateSemaphore), comme le faisait CMacGame.
 */
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>

#define R3_INFINITE 0xFFFFFFFFu
#define R3_WAIT_OBJECT_0 0u
#define R3_WAIT_TIMEOUT 0x102u
#define R3_CREATE_SUSPENDED 0x4u

/* ---- Sections critiques : la structure du jeu (opaque, src/platform/r3_port.h) ne contient qu'un pointeur vers
 * le verrou de l'hôte, créé au premier usage (les globales du jeu sont initialisées à zéro). ---- */
struct R3_CRITICAL_SECTION_ {
    pthread_mutex_t *p_stMutex;
};

static pthread_mutex_t r3_stCsCreate = PTHREAD_MUTEX_INITIALIZER;

static pthread_mutex_t *r3_p_stCsMutex(struct R3_CRITICAL_SECTION_ *p_stSection)
{
    pthread_mutex_lock(&r3_stCsCreate);
    if (p_stSection->p_stMutex == NULL) {
        pthread_mutexattr_t stAttr;
        p_stSection->p_stMutex = malloc(sizeof *p_stSection->p_stMutex);
        pthread_mutexattr_init(&stAttr);
        pthread_mutexattr_settype(&stAttr, PTHREAD_MUTEX_RECURSIVE);   /* réentrante, comme sous Win32 */
        pthread_mutex_init(p_stSection->p_stMutex, &stAttr);
        pthread_mutexattr_destroy(&stAttr);
    }
    pthread_mutex_unlock(&r3_stCsCreate);
    return p_stSection->p_stMutex;
}

void InitializeCriticalSection(struct R3_CRITICAL_SECTION_ *p_stSection) { (void)r3_p_stCsMutex(p_stSection); }
void EnterCriticalSection(struct R3_CRITICAL_SECTION_ *p_stSection) { pthread_mutex_lock(r3_p_stCsMutex(p_stSection)); }
void LeaveCriticalSection(struct R3_CRITICAL_SECTION_ *p_stSection) { pthread_mutex_unlock(r3_p_stCsMutex(p_stSection)); }

/* ---- Poignées : fils et sémaphores ---- */
typedef enum { R3_eHandleThread = 1, R3_eHandleSemaphore = 2 } r3_tdeHandleKind;

typedef struct r3_tdstHandle {
    r3_tdeHandleKind eKind;
    pthread_mutex_t stLock;
    pthread_cond_t stCond;
    /* fil */
    pthread_t stThread;
    void (*p_fnStart)(void *);
    void *p_vParameter;
    int bStarted, bFinished, lSuspendCount;
    uint32_t ulId;
    /* sémaphore */
    int32_t lCount, lMax;
} r3_tdstHandle;

static r3_tdstHandle *r3_p_stNewHandle(r3_tdeHandleKind eKind)
{
    r3_tdstHandle *h = calloc(1, sizeof *h);
    h->eKind = eKind;
    pthread_mutex_init(&h->stLock, NULL);
    pthread_cond_init(&h->stCond, NULL);
    return h;
}

/* Pile des fils du jeu : GLI_vSendEITToSpriteGenerator garde 426 Ko sur la pile (comme l'original), au-delà de la
 * pile par défaut d'un fil secondaire sous macOS (512 Ko) : 8 Mo, comme le fil principal. */
#define R3_C_ulThreadStack (8u << 20)

static void *r3_p_vThreadMain(void *p_vHandle)
{
    r3_tdstHandle *h = p_vHandle;
    pthread_mutex_lock(&h->stLock);
    while (h->lSuspendCount > 0)                 /* créé suspendu : attend ResumeThread */
        pthread_cond_wait(&h->stCond, &h->stLock);
    pthread_mutex_unlock(&h->stLock);
    h->p_fnStart(h->p_vParameter);
    pthread_mutex_lock(&h->stLock);
    h->bFinished = 1;
    pthread_cond_broadcast(&h->stCond);
    pthread_mutex_unlock(&h->stLock);
    return NULL;
}

static uint32_t r3_ulNextThreadId = 2;          /* 1 : fil principal */

void *CreateThread(void *p_stAttributes, uint32_t ulStackSize, void (*p_fnStart)(void *), void *p_vParameter,
                   uint32_t ulFlags, uint32_t *p_ulThreadId)
{
    pthread_attr_t stAttr;
    r3_tdstHandle *h = r3_p_stNewHandle(R3_eHandleThread);
    (void)p_stAttributes;
    h->p_fnStart = p_fnStart;
    h->p_vParameter = p_vParameter;
    h->lSuspendCount = (ulFlags & R3_CREATE_SUSPENDED) ? 1 : 0;
    h->ulId = __atomic_fetch_add(&r3_ulNextThreadId, 1, __ATOMIC_SEQ_CST);
    pthread_attr_init(&stAttr);
    pthread_attr_setstacksize(&stAttr, ulStackSize > R3_C_ulThreadStack ? ulStackSize : R3_C_ulThreadStack);
    if (pthread_create(&h->stThread, &stAttr, r3_p_vThreadMain, h) != 0) {
        pthread_attr_destroy(&stAttr);
        free(h);
        return NULL;
    }
    pthread_attr_destroy(&stAttr);
    h->bStarted = 1;
    if (p_ulThreadId)
        *p_ulThreadId = h->ulId;
    return h;
}

/* Un fil ne peut pas être suspendu de l'extérieur sous POSIX. Le jeu ne suspend que le fil de transition qu'il a
 * créé suspendu (src/ai_engine/game.c) : le compteur n'agit qu'avant le premier ResumeThread. */
uint32_t SuspendThread(void *hThread)
{
    r3_tdstHandle *h = hThread;
    uint32_t ulPrev;
    pthread_mutex_lock(&h->stLock);
    ulPrev = (uint32_t)h->lSuspendCount++;
    pthread_mutex_unlock(&h->stLock);
    return ulPrev;
}

uint32_t ResumeThread(void *hThread)
{
    r3_tdstHandle *h = hThread;
    uint32_t ulPrev;
    pthread_mutex_lock(&h->stLock);
    ulPrev = (uint32_t)h->lSuspendCount;
    if (h->lSuspendCount > 0)
        h->lSuspendCount--;
    pthread_cond_broadcast(&h->stCond);
    pthread_mutex_unlock(&h->stLock);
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
    pthread_mutex_lock(&h->stLock);
    if (p_lPreviousCount)
        *p_lPreviousCount = h->lCount;
    if (h->lCount + lReleaseCount > h->lMax)
        bOk = 0;
    else
        h->lCount += lReleaseCount;
    pthread_cond_broadcast(&h->stCond);
    pthread_mutex_unlock(&h->stLock);
    return bOk;
}

static int r3_bWaitUntil(r3_tdstHandle *h, const struct timespec *p_stDeadline)
{
    if (p_stDeadline == NULL)
        return pthread_cond_wait(&h->stCond, &h->stLock) == 0;
    return pthread_cond_timedwait(&h->stCond, &h->stLock, p_stDeadline) != ETIMEDOUT;
}

uint32_t WaitForSingleObject(void *hHandle, uint32_t ulMilliseconds)
{
    r3_tdstHandle *h = hHandle;
    struct timespec stDeadline, *p_stDeadline = NULL;
    uint32_t ulResult = R3_WAIT_OBJECT_0;
    if (h == NULL)
        return R3_WAIT_OBJECT_0;
    if (ulMilliseconds != R3_INFINITE) {
        clock_gettime(CLOCK_REALTIME, &stDeadline);
        stDeadline.tv_sec += ulMilliseconds / 1000;
        stDeadline.tv_nsec += (long)(ulMilliseconds % 1000) * 1000000L;
        if (stDeadline.tv_nsec >= 1000000000L) {
            stDeadline.tv_sec++;
            stDeadline.tv_nsec -= 1000000000L;
        }
        p_stDeadline = &stDeadline;
    }
    pthread_mutex_lock(&h->stLock);
    for (;;) {
        if (h->eKind == R3_eHandleSemaphore && h->lCount > 0) {
            h->lCount--;
            break;
        }
        if (h->eKind == R3_eHandleThread && h->bFinished)
            break;
        if (ulMilliseconds == 0 || !r3_bWaitUntil(h, p_stDeadline)) {
            ulResult = R3_WAIT_TIMEOUT;
            break;
        }
    }
    pthread_mutex_unlock(&h->stLock);
    return ulResult;
}

int32_t CloseHandle(void *hObject)
{
    r3_tdstHandle *h = hObject;
    if (h == NULL)
        return 0;
    if (h->eKind == R3_eHandleThread && h->bStarted)
        pthread_detach(h->stThread);
    /* l'objet est gardé : un fil détaché peut encore y écrire sa fin */
    return 1;
}

uint32_t GetCurrentThreadId(void)
{
    uint64_t ullId;
    pthread_threadid_np(NULL, &ullId);
    return (uint32_t)ullId;
}

void Sleep(uint32_t ulMilliseconds)
{
    if (ulMilliseconds == 0) {
        sched_yield();
        return;
    }
    struct timespec st = {ulMilliseconds / 1000, (long)(ulMilliseconds % 1000) * 1000000L};
    nanosleep(&st, NULL);
}

/* ---- Temps ---- */
static uint64_t r3_ullNowNs(void)
{
    struct timespec st;
    clock_gettime(CLOCK_MONOTONIC, &st);
    return (uint64_t)st.tv_sec * 1000000000ull + (uint64_t)st.tv_nsec;
}

uint32_t timeGetTime(void) { return (uint32_t)(r3_ullNowNs() / 1000000ull); }

/* Le portage Mac range le compteur de 64 bits mot fort d'abord (_stTimerCount : ulHighPart, ulLowPart ;
 * src/tmr/tmr.h) : on garde cet ordre de mots quel que soit l'hôte. Fréquence : la microseconde. */
int32_t QueryPerformanceCounter(void *p_stCount)
{
    uint64_t ullUs = r3_ullNowNs() / 1000ull;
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
    struct timespec st;
    struct tm stTm;
    clock_gettime(CLOCK_REALTIME, &st);
    localtime_r(&st.tv_sec, &stTm);
    p_stTime->wYear = (uint16_t)(stTm.tm_year + 1900);
    p_stTime->wMonth = (uint16_t)(stTm.tm_mon + 1);
    p_stTime->wDayOfWeek = (uint16_t)stTm.tm_wday;
    p_stTime->wDay = (uint16_t)stTm.tm_mday;
    p_stTime->wHour = (uint16_t)stTm.tm_hour;
    p_stTime->wMinute = (uint16_t)stTm.tm_min;
    p_stTime->wSecond = (uint16_t)stTm.tm_sec;
    p_stTime->wMilliseconds = (uint16_t)(st.tv_nsec / 1000000L);
}

/* ---- Chaînes ---- */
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

/* GlobalAlloc : bloc mémoire (le jeu ne s'en sert que pour des tampons ; GMEM_ZEROINIT 0x40 respecté) */
void *GlobalAlloc(uint32_t ulFlags, uint32_t ulBytes) { return (ulFlags & 0x40) ? calloc(1, ulBytes ? ulBytes : 1) : malloc(ulBytes ? ulBytes : 1); }
void *GlobalFree(void *hMem) { free(hMem); return NULL; }
