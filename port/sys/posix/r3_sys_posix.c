/*
 * port/sys/posix/r3_sys_posix.c — dorsal POSIX de la couche système (port/sys/r3_sys.h) : pthreads, clock_gettime.
 * macOS, Linux, BSD.
 */
#include "../r3_sys.h"

#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdlib.h>
#include <time.h>
#if defined(__APPLE__)
#include <pthread.h>
#elif defined(__linux__)
#include <sys/syscall.h>
#include <unistd.h>
#endif

struct R3SYS_Thread {
    pthread_t stThread;
    void (*p_fnEntry)(void *);
    void *p_vArg;
};
struct R3SYS_Mutex {
    pthread_mutex_t stMutex;
};
struct R3SYS_Cond {
    pthread_cond_t stCond;
};

static void *r3sys_p_vThreadMain(void *p_vThread)
{
    R3SYS_Thread *p_stThread = p_vThread;
    p_stThread->p_fnEntry(p_stThread->p_vArg);
    return NULL;
}

R3SYS_Thread *R3SYS_ThreadCreate(void (*p_fnEntry)(void *), void *p_vArg, size_t ulStackSize)
{
    pthread_attr_t stAttr;
    R3SYS_Thread *p_stThread = calloc(1, sizeof *p_stThread);
    if (p_stThread == NULL)
        return NULL;
    p_stThread->p_fnEntry = p_fnEntry;
    p_stThread->p_vArg = p_vArg;
    if (ulStackSize < R3SYS_C_ulMinThreadStack)
        ulStackSize = R3SYS_C_ulMinThreadStack;
    pthread_attr_init(&stAttr);
    pthread_attr_setstacksize(&stAttr, ulStackSize);
    if (pthread_create(&p_stThread->stThread, &stAttr, r3sys_p_vThreadMain, p_stThread) != 0) {
        pthread_attr_destroy(&stAttr);
        free(p_stThread);
        return NULL;
    }
    pthread_attr_destroy(&stAttr);
    return p_stThread;
}

void R3SYS_ThreadDetach(R3SYS_Thread *p_stThread) { pthread_detach(p_stThread->stThread); }

uint32_t R3SYS_ThreadCurrentId(void)
{
#if defined(__APPLE__)
    uint64_t ullId;
    pthread_threadid_np(NULL, &ullId);
    return (uint32_t)ullId;
#elif defined(__linux__)
    return (uint32_t)syscall(SYS_gettid);
#else
    return (uint32_t)(uintptr_t)pthread_self();
#endif
}

void R3SYS_ThreadYield(void) { sched_yield(); }

R3SYS_Mutex *R3SYS_MutexCreate(int bRecursive)
{
    pthread_mutexattr_t stAttr;
    R3SYS_Mutex *p_stMutex = malloc(sizeof *p_stMutex);
    if (p_stMutex == NULL)
        return NULL;
    pthread_mutexattr_init(&stAttr);
    if (bRecursive)
        pthread_mutexattr_settype(&stAttr, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&p_stMutex->stMutex, &stAttr);
    pthread_mutexattr_destroy(&stAttr);
    return p_stMutex;
}

void R3SYS_MutexDestroy(R3SYS_Mutex *p_stMutex)
{
    pthread_mutex_destroy(&p_stMutex->stMutex);
    free(p_stMutex);
}

void R3SYS_MutexLock(R3SYS_Mutex *p_stMutex) { pthread_mutex_lock(&p_stMutex->stMutex); }
void R3SYS_MutexUnlock(R3SYS_Mutex *p_stMutex) { pthread_mutex_unlock(&p_stMutex->stMutex); }

R3SYS_Cond *R3SYS_CondCreate(void)
{
    R3SYS_Cond *p_stCond = malloc(sizeof *p_stCond);
    if (p_stCond)
        pthread_cond_init(&p_stCond->stCond, NULL);
    return p_stCond;
}

void R3SYS_CondDestroy(R3SYS_Cond *p_stCond)
{
    pthread_cond_destroy(&p_stCond->stCond);
    free(p_stCond);
}

int R3SYS_CondWaitMs(R3SYS_Cond *p_stCond, R3SYS_Mutex *p_stMutex, uint32_t ulMs)
{
    struct timespec stDeadline;
    if (ulMs == R3SYS_INFINITE)
        return pthread_cond_wait(&p_stCond->stCond, &p_stMutex->stMutex) == 0;
    clock_gettime(CLOCK_REALTIME, &stDeadline);
    stDeadline.tv_sec += ulMs / 1000;
    stDeadline.tv_nsec += (long)(ulMs % 1000) * 1000000L;
    if (stDeadline.tv_nsec >= 1000000000L) {
        stDeadline.tv_sec++;
        stDeadline.tv_nsec -= 1000000000L;
    }
    return pthread_cond_timedwait(&p_stCond->stCond, &p_stMutex->stMutex, &stDeadline) != ETIMEDOUT;
}

void R3SYS_CondBroadcast(R3SYS_Cond *p_stCond) { pthread_cond_broadcast(&p_stCond->stCond); }

void R3SYS_SleepMs(uint32_t ulMs)
{
    struct timespec st;
    if (ulMs == 0) {
        sched_yield();
        return;
    }
    st.tv_sec = ulMs / 1000;
    st.tv_nsec = (long)(ulMs % 1000) * 1000000L;
    while (nanosleep(&st, &st) != 0 && errno == EINTR) {
    }
}

uint64_t R3SYS_TimeMonotonicUs(void)
{
    struct timespec st;
    clock_gettime(CLOCK_MONOTONIC, &st);
    return (uint64_t)st.tv_sec * 1000000ull + (uint64_t)st.tv_nsec / 1000ull;
}

void R3SYS_LocalTime(R3SYS_DateTime *p_stDateTime)
{
    struct timespec st;
    struct tm stTm;
    clock_gettime(CLOCK_REALTIME, &st);
    localtime_r(&st.tv_sec, &stTm);
    p_stDateTime->uwYear = (uint16_t)(stTm.tm_year + 1900);
    p_stDateTime->uwMonth = (uint16_t)(stTm.tm_mon + 1);
    p_stDateTime->uwDayOfWeek = (uint16_t)stTm.tm_wday;
    p_stDateTime->uwDay = (uint16_t)stTm.tm_mday;
    p_stDateTime->uwHour = (uint16_t)stTm.tm_hour;
    p_stDateTime->uwMinute = (uint16_t)stTm.tm_min;
    p_stDateTime->uwSecond = (uint16_t)stTm.tm_sec;
    p_stDateTime->uwMilliseconds = (uint16_t)(st.tv_nsec / 1000000L);
}
