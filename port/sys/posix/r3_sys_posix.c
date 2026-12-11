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

void R3SYS_SleepUs(uint32_t ulUs)
{
    struct timespec st;
    st.tv_sec = ulUs / 1000000u;
    st.tv_nsec = (long)(ulUs % 1000000u) * 1000L;
    nanosleep(&st, NULL);
}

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

/* ---- Fichiers ---- */
#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

struct R3SYS_File {
    FILE *p_stFile;
};

R3SYS_File *R3SYS_FileOpen(const char *szHostPath, const char *szMode)
{
    FILE *f = fopen(szHostPath, szMode);
    R3SYS_File *p_stFile;
    if (f == NULL)
        return NULL;
    p_stFile = malloc(sizeof *p_stFile);
    p_stFile->p_stFile = f;
    return p_stFile;
}

int R3SYS_FileClose(R3SYS_File *p_stFile)
{
    int r = fclose(p_stFile->p_stFile);
    free(p_stFile);
    return r;
}

size_t R3SYS_FileRead(R3SYS_File *p_stFile, void *p_vDst, size_t ulBytes) { return fread(p_vDst, 1, ulBytes, p_stFile->p_stFile); }
size_t R3SYS_FileWrite(R3SYS_File *p_stFile, const void *p_vSrc, size_t ulBytes) { return fwrite(p_vSrc, 1, ulBytes, p_stFile->p_stFile); }
int R3SYS_FileSeek(R3SYS_File *p_stFile, int64_t llOffset, int iOrigin)
{
    static const int a_iWhence[3] = {SEEK_SET, SEEK_CUR, SEEK_END};
    return fseeko(p_stFile->p_stFile, (off_t)llOffset, a_iWhence[iOrigin < 0 || iOrigin > 2 ? 0 : iOrigin]);
}
int64_t R3SYS_FileTell(R3SYS_File *p_stFile) { return (int64_t)ftello(p_stFile->p_stFile); }
int R3SYS_FileEof(R3SYS_File *p_stFile) { return feof(p_stFile->p_stFile); }
int R3SYS_FileFlush(R3SYS_File *p_stFile) { return fflush(p_stFile->p_stFile); }
void *R3SYS_FileNative(R3SYS_File *p_stFile) { return p_stFile->p_stFile; }
int64_t R3SYS_FileModTime(R3SYS_File *p_stFile)
{
    struct stat st;
    return fstat(fileno(p_stFile->p_stFile), &st) == 0 ? (int64_t)st.st_mtime : -1;
}

struct R3SYS_Dir {
    DIR *p_stDir;
    char szPath[PATH_MAX];
};

R3SYS_Dir *R3SYS_DirOpen(const char *szHostPath)
{
    DIR *d = opendir(szHostPath);
    R3SYS_Dir *p_stDir;
    if (d == NULL)
        return NULL;
    p_stDir = malloc(sizeof *p_stDir);
    p_stDir->p_stDir = d;
    snprintf(p_stDir->szPath, sizeof p_stDir->szPath, "%s", szHostPath);
    return p_stDir;
}

const char *R3SYS_DirNext(R3SYS_Dir *p_stDir, int *p_bIsDir)
{
    struct dirent *e;
    while ((e = readdir(p_stDir->p_stDir)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        if (p_bIsDir) {
            if (e->d_type == DT_DIR)
                *p_bIsDir = 1;
            else if (e->d_type == DT_UNKNOWN || e->d_type == DT_LNK) {
                char szFull[PATH_MAX];
                struct stat st;
                snprintf(szFull, sizeof szFull, "%s/%s", p_stDir->szPath, e->d_name);
                *p_bIsDir = stat(szFull, &st) == 0 && S_ISDIR(st.st_mode);
            } else
                *p_bIsDir = 0;
        }
        return e->d_name;
    }
    return NULL;
}

void R3SYS_DirClose(R3SYS_Dir *p_stDir)
{
    closedir(p_stDir->p_stDir);
    free(p_stDir);
}

void R3SYS_PathStat(const char *szHostPath, R3SYS_Stat *p_stStat)
{
    struct stat st;
    if (stat(szHostPath, &st) != 0) {
        p_stStat->bExists = p_stStat->bIsDir = 0;
        p_stStat->llSize = 0;
        return;
    }
    p_stStat->bExists = 1;
    p_stStat->bIsDir = S_ISDIR(st.st_mode);
    p_stStat->llSize = (int64_t)st.st_size;
}

int R3SYS_PathRemove(const char *szHostPath) { return remove(szHostPath); }
int R3SYS_PathMakeDir(const char *szHostPath)
{
    return (mkdir(szHostPath, 0755) == 0 || errno == EEXIST) ? 0 : -1;
}

static void r3sys_vDirOf(char *szPath)
{
    char *p = strrchr(szPath, '/');
    if (p)
        *p = '\0';
}

const char *R3SYS_DataDir(void)
{
    static char szDir[PATH_MAX];
    if (szDir[0] == '\0') {
        const char *e = getenv("R3_DATA_DIR");
        if (e && *e)
            snprintf(szDir, sizeof szDir, "%s", e);
        else {
#if defined(__APPLE__)
            uint32_t ulSize = sizeof szDir;
            if (_NSGetExecutablePath(szDir, &ulSize) != 0)
                snprintf(szDir, sizeof szDir, ".");
#elif defined(__linux__)
            ssize_t n = readlink("/proc/self/exe", szDir, sizeof szDir - 1);
            szDir[n > 0 ? n : 0] = '\0';
#else
            snprintf(szDir, sizeof szDir, ".");
#endif
            r3sys_vDirOf(szDir);
        }
        size_t n = strlen(szDir);
        while (n > 1 && szDir[n - 1] == '/')
            szDir[--n] = '\0';
    }
    return szDir;
}

const char *R3SYS_UserDir(void)
{
    static char szDir[PATH_MAX];
    if (szDir[0] == '\0') {
        const char *e = getenv("R3_USER_DIR"), *h = getenv("HOME");
        if (e && *e)
            snprintf(szDir, sizeof szDir, "%s", e);
#if defined(__APPLE__)
        else
            snprintf(szDir, sizeof szDir, "%s/Library/Application Support/Rayman3", h ? h : ".");
#else
        else if (getenv("XDG_DATA_HOME"))
            snprintf(szDir, sizeof szDir, "%s/rayman3", getenv("XDG_DATA_HOME"));
        else
            snprintf(szDir, sizeof szDir, "%s/.local/share/rayman3", h ? h : ".");
#endif
        /* création des dossiers intermédiaires */
        for (char *p = szDir + 1; *p; p++)
            if (*p == '/') {
                *p = '\0';
                mkdir(szDir, 0755);
                *p = '/';
            }
        mkdir(szDir, 0755);
    }
    return szDir;
}

const char *R3SYS_TempDir(void)
{
    const char *t = getenv("TMPDIR");
    return (t && *t) ? t : "/tmp";
}

char R3SYS_PathSeparator(void) { return '/'; }

/* ---- Navigateur ---- */
#include <spawn.h>
extern char **environ;

int R3SYS_OpenUrl(const char *szUrl)
{
    pid_t pid;
#if defined(__APPLE__)
    char *a_szArgs[] = {"open", (char *)szUrl, NULL};
    return posix_spawnp(&pid, "open", NULL, NULL, a_szArgs, environ) == 0;
#else
    char *a_szArgs[] = {"xdg-open", (char *)szUrl, NULL};
    return posix_spawnp(&pid, "xdg-open", NULL, NULL, a_szArgs, environ) == 0;
#endif
}

/* ---- Diagnostic de fin de programme ---- */
#include <execinfo.h>
#include <signal.h>
#include <string.h>
#include <sys/ucontext.h>
#include <unistd.h>

static void r3s_vDumpStack(const char *szWhy)
{
    void *a64_p[64];
    int n = backtrace(a64_p, 64);
    fprintf(stderr, "[fin] %s, pile :\n", szWhy);
    fflush(stderr);
    backtrace_symbols_fd(a64_p, n, 2);
}

static void r3s_vAtExit(void) { r3s_vDumpStack("exit"); }

/* Signal : adresse fautive (si_addr) et registres pc, lr, fp du contexte interrompu (arm64, x86_64) */
static void r3s_vOnSignal(int iSig, siginfo_t *p_stInfo, void *p_vContext)
{
    char sz[160];
    unsigned long long ullPc = 0, ullLr = 0, ullFp = 0;
#if defined(__APPLE__) && defined(__aarch64__)
    ucontext_t *p_stUc = (ucontext_t *)p_vContext;
    if (p_stUc && p_stUc->uc_mcontext) {
        ullPc = (unsigned long long)__darwin_arm_thread_state64_get_pc(p_stUc->uc_mcontext->__ss);
        ullLr = (unsigned long long)__darwin_arm_thread_state64_get_lr(p_stUc->uc_mcontext->__ss);
        ullFp = (unsigned long long)__darwin_arm_thread_state64_get_fp(p_stUc->uc_mcontext->__ss);
    }
#elif defined(__APPLE__) && defined(__x86_64__)
    ucontext_t *p_stUc = (ucontext_t *)p_vContext;
    if (p_stUc && p_stUc->uc_mcontext) {
        ullPc = p_stUc->uc_mcontext->__ss.__rip;
        ullFp = p_stUc->uc_mcontext->__ss.__rbp;
    }
#elif defined(__linux__) && defined(__aarch64__)
    ucontext_t *p_stUc = (ucontext_t *)p_vContext;
    if (p_stUc) {
        ullPc = p_stUc->uc_mcontext.pc;
        ullLr = p_stUc->uc_mcontext.regs[30];
        ullFp = p_stUc->uc_mcontext.regs[29];
    }
#else
    (void)p_vContext;
#endif
    snprintf(sz, sizeof sz, "signal %d, adresse %p, pc 0x%llx, lr 0x%llx, fp 0x%llx", iSig,
             p_stInfo ? p_stInfo->si_addr : NULL, ullPc, ullLr, ullFp);
    r3s_vDumpStack(sz);
    signal(iSig, SIG_DFL);
    raise(iSig);
}

void R3SYS_InstallExitTrace(void)
{
    static const int a_iSignals[] = {SIGSEGV, SIGBUS, SIGILL, SIGABRT, SIGTRAP, SIGFPE};
    if (getenv("R3_TRACE_EXIT") == NULL)
        return;
    atexit(r3s_vAtExit);
    for (unsigned i = 0; i < sizeof a_iSignals / sizeof a_iSignals[0]; i++) {
        struct sigaction stAction;
        memset(&stAction, 0, sizeof stAction);
        stAction.sa_sigaction = r3s_vOnSignal;
        stAction.sa_flags = SA_SIGINFO;
        sigemptyset(&stAction.sa_mask);
        sigaction(a_iSignals[i], &stAction, NULL);
    }
}
