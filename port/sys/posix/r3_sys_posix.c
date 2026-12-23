/*
 * port/sys/posix/r3_sys_posix.c — dorsal POSIX de la couche système (port/sys/r3_sys.h) : pthreads, clock_gettime.
 * macOS, Linux, BSD.
 * EN: port/sys/posix/r3_sys_posix.c — POSIX backend of the system layer (port/sys/r3_sys.h): pthreads,
 * clock_gettime. macOS, Linux, BSD.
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
void R3SYS_ThreadSetCore(R3SYS_Thread *p_stThread, int iCore) { (void)p_stThread; (void)iCore; }   /* indicatif
                                                                                                    * EN: indicative */
void R3SYS_ThreadSetCurrentCore(int iCore) { (void)iCore; }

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

/* ---- Fichiers ---- | EN: ---- Files ---- */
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

/* Morceau d'un fichier virtuel (R3SYS_FileOpenParts) : fichier de l'hôte ouvert ou octets en mémoire
 * EN: Piece of a virtual file (R3SYS_FileOpenParts): open host file or bytes in memory */
typedef struct r3sys_tdstPart {
    FILE *p_stFile;                            /* NULL : p_ucData | EN: NULL: p_ucData */
    unsigned char *p_ucData;
    int64_t llOffset, llSize, llStart;         /* llStart : position du morceau dans le fichier virtuel
                                                * EN: llStart: position of the piece in the virtual file */
} r3sys_tdstPart;

struct R3SYS_File {
    FILE *p_stFile;                            /* NULL pour un fichier virtuel | EN: NULL for a virtual file */
    r3sys_tdstPart *a_stParts;
    int lNbParts;
    int64_t llPos, llSize;
    int bEof;
};

R3SYS_File *R3SYS_FileOpenParts(const R3SYS_FilePart *a_stParts, int lNbParts)
{
    R3SYS_File *p_stFile = calloc(1, sizeof *p_stFile);
    p_stFile->a_stParts = calloc((size_t)(lNbParts > 0 ? lNbParts : 1), sizeof(r3sys_tdstPart));
    for (int i = 0; i < lNbParts; i++) {
        r3sys_tdstPart *p = &p_stFile->a_stParts[i];
        p->llOffset = a_stParts[i].llOffset;
        p->llSize = a_stParts[i].llSize;
        p->llStart = p_stFile->llSize;
        p_stFile->lNbParts = i + 1;
        if (a_stParts[i].szHostPath != NULL) {
            p->p_stFile = fopen(a_stParts[i].szHostPath, "rb");
            if (p->p_stFile == NULL) {
                R3SYS_FileClose(p_stFile);
                return NULL;
            }
        } else {
            p->p_ucData = malloc((size_t)(p->llSize > 0 ? p->llSize : 1));
            memcpy(p->p_ucData, a_stParts[i].p_vData, (size_t)p->llSize);
        }
        p_stFile->llSize += p->llSize;
    }
    return p_stFile;
}

static size_t r3sys_ulReadParts(R3SYS_File *f, void *p_vDst, size_t ulBytes)
{
    size_t ulDone = 0;
    for (int i = 0; i < f->lNbParts && ulDone < ulBytes; i++) {
        r3sys_tdstPart *p = &f->a_stParts[i];
        int64_t llIn = f->llPos - p->llStart, llTake;
        if (llIn < 0 || llIn >= p->llSize)
            continue;
        llTake = p->llSize - llIn;
        if ((uint64_t)llTake > ulBytes - ulDone)
            llTake = (int64_t)(ulBytes - ulDone);
        if (p->p_stFile != NULL) {
            size_t n;
            if (fseeko(p->p_stFile, (off_t)(p->llOffset + llIn), SEEK_SET) != 0)
                break;
            n = fread((char *)p_vDst + ulDone, 1, (size_t)llTake, p->p_stFile);
            ulDone += n;
            f->llPos += (int64_t)n;
            if ((int64_t)n < llTake)
                break;
        } else {
            memcpy((char *)p_vDst + ulDone, p->p_ucData + llIn, (size_t)llTake);
            ulDone += (size_t)llTake;
            f->llPos += llTake;
        }
    }
    if (ulDone < ulBytes)
        f->bEof = 1;
    return ulDone;
}

R3SYS_File *R3SYS_FileOpen(const char *szHostPath, const char *szMode)
{
    FILE *f = fopen(szHostPath, szMode);
    R3SYS_File *p_stFile;
    if (f == NULL)
        return NULL;
    p_stFile = calloc(1, sizeof *p_stFile);
    p_stFile->p_stFile = f;
    return p_stFile;
}

int R3SYS_FileClose(R3SYS_File *p_stFile)
{
    int r = 0;
    if (p_stFile->p_stFile != NULL)
        r = fclose(p_stFile->p_stFile);
    for (int i = 0; i < p_stFile->lNbParts; i++) {
        if (p_stFile->a_stParts[i].p_stFile != NULL)
            fclose(p_stFile->a_stParts[i].p_stFile);
        free(p_stFile->a_stParts[i].p_ucData);
    }
    free(p_stFile->a_stParts);
    free(p_stFile);
    return r;
}

size_t R3SYS_FileRead(R3SYS_File *p_stFile, void *p_vDst, size_t ulBytes)
{
    if (p_stFile->p_stFile == NULL)
        return r3sys_ulReadParts(p_stFile, p_vDst, ulBytes);
    return fread(p_vDst, 1, ulBytes, p_stFile->p_stFile);
}
size_t R3SYS_FileWrite(R3SYS_File *p_stFile, const void *p_vSrc, size_t ulBytes)
{
    if (p_stFile->p_stFile == NULL)
        return 0;                              /* fichier virtuel : lecture seule | EN: virtual file: read-only */
    return fwrite(p_vSrc, 1, ulBytes, p_stFile->p_stFile);
}
int R3SYS_FileSeek(R3SYS_File *p_stFile, int64_t llOffset, int iOrigin)
{
    static const int a_iWhence[3] = {SEEK_SET, SEEK_CUR, SEEK_END};
    if (p_stFile->p_stFile == NULL) {
        int64_t llBase = iOrigin == 1 ? p_stFile->llPos : iOrigin == 2 ? p_stFile->llSize : 0;
        if (llBase + llOffset < 0)
            return -1;
        p_stFile->llPos = llBase + llOffset;
        p_stFile->bEof = 0;
        return 0;
    }
    return fseeko(p_stFile->p_stFile, (off_t)llOffset, a_iWhence[iOrigin < 0 || iOrigin > 2 ? 0 : iOrigin]);
}
int64_t R3SYS_FileTell(R3SYS_File *p_stFile)
{
    return p_stFile->p_stFile == NULL ? p_stFile->llPos : (int64_t)ftello(p_stFile->p_stFile);
}
int R3SYS_FileEof(R3SYS_File *p_stFile)
{
    return p_stFile->p_stFile == NULL ? p_stFile->bEof : feof(p_stFile->p_stFile);
}
int R3SYS_FileFlush(R3SYS_File *p_stFile) { return p_stFile->p_stFile == NULL ? 0 : fflush(p_stFile->p_stFile); }
void *R3SYS_FileNative(R3SYS_File *p_stFile) { return p_stFile->p_stFile; }
int64_t R3SYS_FileModTime(R3SYS_File *p_stFile)
{
    struct stat st;
    FILE *f = p_stFile->p_stFile;
    for (int i = 0; f == NULL && i < p_stFile->lNbParts; i++)
        f = p_stFile->a_stParts[i].p_stFile;   /* fichier virtuel : date du premier fichier de l'hôte
                                                * EN: virtual file: date of the first host file */
    return f != NULL && fstat(fileno(f), &st) == 0 ? (int64_t)st.st_mtime : -1;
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
    struct stat st;
    if (mkdir(szHostPath, 0755) == 0)
        return 0;
    /* « déjà là » : un dossier, pas un fichier du même nom
     * EN: "already there": a directory, not a file of the same name */
    return errno == EEXIST && stat(szHostPath, &st) == 0 && S_ISDIR(st.st_mode) ? 0 : -1;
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
        /* création des dossiers intermédiaires | EN: creation of intermediate directories */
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
int R3SYS_PathIsAbsolute(const char *szPath) { return szPath != NULL && szPath[0] == '/'; }

/* ---- Navigateur ---- | EN: ---- Browser ---- */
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

/* ---- Diagnostic de fin de programme ---- | EN: ---- End-of-program diagnostics ---- */
#include <execinfo.h>
#include <signal.h>
#include <string.h>
#include <sys/ucontext.h>
#include <unistd.h>

static void r3s_vDumpStack(const char *szWhy)
{
    void *a64_p[64];
    int n = backtrace(a64_p, 64);
    fprintf(stderr, "[exit] %s, stack:\n", szWhy);
    fflush(stderr);
    backtrace_symbols_fd(a64_p, n, 2);
}

static void r3s_vAtExit(void) { r3s_vDumpStack("exit"); }

/* Signal : adresse fautive (si_addr) et registres pc, lr, fp du contexte interrompu (arm64, x86_64)
 * EN: Signal: faulting address (si_addr) and pc, lr, fp registers of the interrupted context (arm64, x86_64) */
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
    snprintf(sz, sizeof sz, "signal %d, address %p, pc 0x%llx, lr 0x%llx, fp 0x%llx", iSig,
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

/* ---- Mémoire du processus ---- | EN: ---- Process memory ---- */
#if defined(__APPLE__)
#include <mach/mach.h>
#include <malloc/malloc.h>
#elif defined(__linux__)
#include <malloc.h>
#endif

void R3SYS_ProcessMemory(uint64_t *p_ullFootprint, uint64_t *p_ullHeapInUse)
{
    *p_ullFootprint = *p_ullHeapInUse = 0;
#if defined(__APPLE__)
    {
        task_vm_info_data_t stInfo;
        mach_msg_type_number_t n = TASK_VM_INFO_COUNT;
        malloc_statistics_t stMalloc;
        if (task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&stInfo, &n) == KERN_SUCCESS)
            *p_ullFootprint = stInfo.phys_footprint;
        malloc_zone_statistics(NULL, &stMalloc);
        *p_ullHeapInUse = stMalloc.size_in_use;
    }
#elif defined(__linux__)
    {
        FILE *f = fopen("/proc/self/statm", "r");
        unsigned long ulPages = 0, ulRes = 0;
        if (f != NULL) {
            if (fscanf(f, "%lu %lu", &ulPages, &ulRes) == 2)
                *p_ullFootprint = (uint64_t)ulRes * (uint64_t)sysconf(_SC_PAGESIZE);
            fclose(f);
        }
#if defined(__GLIBC__) && (__GLIBC__ > 2 || (__GLIBC__ == 2 && __GLIBC_MINOR__ >= 33))
        *p_ullHeapInUse = (uint64_t)mallinfo2().uordblks;
#endif
    }
#endif
}

/* ---- Cadence du fil principal ---- | EN: ---- Main thread pacing ---- */
#if defined(__APPLE__)
#include <mach/mach_time.h>
#include <mach/thread_policy.h>
#endif

int R3SYS_ThreadSetFramePacing(uint32_t ulPeriodUs)
{
#if defined(__APPLE__)
    mach_timebase_info_data_t stBase;
    thread_time_constraint_policy_data_t stPolicy;
    double dTicksPerUs;
    if (ulPeriodUs == 0 || mach_timebase_info(&stBase) != KERN_SUCCESS)
        return 0;
    dTicksPerUs = 1000.0 * (double)stBase.denom / (double)stBase.numer;
    stPolicy.period = (uint32_t)(ulPeriodUs * dTicksPerUs);
    stPolicy.computation = (uint32_t)((ulPeriodUs / 3) * dTicksPerUs);   /* travail attendu : bien moins d'une image
                                                                          * EN: expected work: much less than one frame */
    stPolicy.constraint = (uint32_t)(ulPeriodUs * dTicksPerUs);
    stPolicy.preemptible = 1;
    return thread_policy_set(mach_thread_self(), THREAD_TIME_CONSTRAINT_POLICY, (thread_policy_t)&stPolicy,
                             THREAD_TIME_CONSTRAINT_POLICY_COUNT) == KERN_SUCCESS;
#else
    (void)ulPeriodUs;
    return 0;
#endif
}
