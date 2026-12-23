/*
 * port/sys/win32/r3_sys_win32.c — dorsal Windows de la couche système (port/sys/r3_sys.h) : fils et verrous de
 * kernel32, fichiers de la bibliothèque C.
 *
 * Les chemins de l'hôte gardent « / » comme séparateur (Windows l'accepte), comme le reste de port/ l'attend : ceux qui
 * viennent du système sont convertis ici. Un chemin de l'hôte absolu commence donc par « X:/ » ou « // », un chemin du
 * jeu par « X:\ ». Le manifeste (r3.manifest) met le programme en UTF-8.
 *
 * Seul fichier du portage qui inclut windows.h : src/ et port/ définissent eux-mêmes des fonctions qui portent les noms
 * de Win32 (CreateWindowExA, Sleep…), renommées dans les objets par tools/native/build_windows.sh.
 *
 * EN: port/sys/win32/r3_sys_win32.c — Windows backend of the system layer (port/sys/r3_sys.h): kernel32 threads and
 * locks, C library files.
 *
 * Host paths keep "/" as separator (Windows accepts it), as the rest of port/ expects: those coming from the system are
 * converted here. An absolute host path therefore starts with "X:/" or "//", a game path with "X:\". The manifest
 * (r3.manifest) puts the program in UTF-8.
 *
 * The only file of the port that includes windows.h: src/ and port/ define functions of their own with Win32 names
 * (CreateWindowExA, Sleep…), renamed in the objects by tools/native/build_windows.sh.
 */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <psapi.h>
#include <shellapi.h>

#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "../r3_sys.h"

#define R3SYS_C_lMaxPath 1024

struct R3SYS_Thread {
    HANDLE hThread;
    void (*p_fnEntry)(void *);
    void *p_vArg;
};
struct R3SYS_Mutex {
    CRITICAL_SECTION stSection;                /* toujours récursif | EN: always recursive */
};
struct R3SYS_Cond {
    CONDITION_VARIABLE stCond;
};

/* ---- Fils ---- | EN: ---- Threads ---- */
static DWORD WINAPI r3sys_ulThreadMain(void *p_vThread)
{
    R3SYS_Thread *p_stThread = p_vThread;
    p_stThread->p_fnEntry(p_stThread->p_vArg);
    return 0;
}

R3SYS_Thread *R3SYS_ThreadCreate(void (*p_fnEntry)(void *), void *p_vArg, size_t ulStackSize)
{
    R3SYS_Thread *p_stThread = calloc(1, sizeof *p_stThread);
    if (p_stThread == NULL)
        return NULL;
    p_stThread->p_fnEntry = p_fnEntry;
    p_stThread->p_vArg = p_vArg;
    if (ulStackSize < R3SYS_C_ulMinThreadStack)
        ulStackSize = R3SYS_C_ulMinThreadStack;
    p_stThread->hThread = CreateThread(NULL, ulStackSize, r3sys_ulThreadMain, p_stThread,
                                       STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    if (p_stThread->hThread == NULL) {
        free(p_stThread);
        return NULL;
    }
    return p_stThread;
}

/* La structure reste allouée : le fil la lit encore à son départ (quelques octets par fil)
 * EN: The structure stays allocated: the thread still reads it when starting (a few bytes per thread) */
void R3SYS_ThreadDetach(R3SYS_Thread *p_stThread)
{
    CloseHandle(p_stThread->hThread);
    p_stThread->hThread = NULL;
}

uint32_t R3SYS_ThreadCurrentId(void) { return GetCurrentThreadId(); }
void R3SYS_ThreadYield(void) { SwitchToThread(); }
void R3SYS_ThreadSetCore(R3SYS_Thread *p_stThread, int iCore) { (void)p_stThread; (void)iCore; }   /* indicatif
                                                                                                    * EN: indicative */
void R3SYS_ThreadSetCurrentCore(int iCore) { (void)iCore; }

int R3SYS_ThreadSetFramePacing(uint32_t ulPeriodUs)
{
    (void)ulPeriodUs;
    return 0;
}

R3SYS_Mutex *R3SYS_MutexCreate(int bRecursive)
{
    R3SYS_Mutex *p_stMutex = malloc(sizeof *p_stMutex);
    (void)bRecursive;
    if (p_stMutex != NULL)
        InitializeCriticalSection(&p_stMutex->stSection);
    return p_stMutex;
}

void R3SYS_MutexDestroy(R3SYS_Mutex *p_stMutex)
{
    DeleteCriticalSection(&p_stMutex->stSection);
    free(p_stMutex);
}

void R3SYS_MutexLock(R3SYS_Mutex *p_stMutex) { EnterCriticalSection(&p_stMutex->stSection); }
void R3SYS_MutexUnlock(R3SYS_Mutex *p_stMutex) { LeaveCriticalSection(&p_stMutex->stSection); }

R3SYS_Cond *R3SYS_CondCreate(void)
{
    R3SYS_Cond *p_stCond = malloc(sizeof *p_stCond);
    if (p_stCond != NULL)
        InitializeConditionVariable(&p_stCond->stCond);
    return p_stCond;
}

void R3SYS_CondDestroy(R3SYS_Cond *p_stCond) { free(p_stCond); }

int R3SYS_CondWaitMs(R3SYS_Cond *p_stCond, R3SYS_Mutex *p_stMutex, uint32_t ulMs)
{
    /* R3SYS_INFINITE == INFINITE */
    return SleepConditionVariableCS(&p_stCond->stCond, &p_stMutex->stSection, ulMs) != 0;
}

void R3SYS_CondBroadcast(R3SYS_Cond *p_stCond) { WakeAllConditionVariable(&p_stCond->stCond); }

/* ---- Temps ---- | EN: ---- Time ---- */
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

/* Minuterie à haute résolution (Windows 10 1803), une par fil : Sleep seul arrondit à 15,6 ms
 * EN: High-resolution timer (Windows 10 1803), one per thread: Sleep alone rounds to 15.6 ms */
void R3SYS_SleepUs(uint32_t ulUs)
{
    static __thread HANDLE hTimer;
    LARGE_INTEGER stDue;
    if (hTimer == NULL)
        hTimer = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    stDue.QuadPart = -(LONGLONG)ulUs * 10;     /* relatif, en 100 ns | EN: relative, in 100 ns units */
    if (hTimer != NULL && SetWaitableTimer(hTimer, &stDue, 0, NULL, NULL, FALSE))
        WaitForSingleObject(hTimer, INFINITE);
    else
        Sleep((ulUs + 999u) / 1000u);
}

void R3SYS_SleepMs(uint32_t ulMs)
{
    if (ulMs == 0)
        SwitchToThread();
    else if (ulMs < 1000u)
        R3SYS_SleepUs(ulMs * 1000u);
    else
        Sleep(ulMs);
}

uint64_t R3SYS_TimeMonotonicUs(void)
{
    static LARGE_INTEGER stFrequency;
    LARGE_INTEGER stNow;
    uint64_t f;
    if (stFrequency.QuadPart == 0)
        QueryPerformanceFrequency(&stFrequency);
    QueryPerformanceCounter(&stNow);
    f = (uint64_t)stFrequency.QuadPart;
    return (uint64_t)stNow.QuadPart / f * 1000000ull + (uint64_t)stNow.QuadPart % f * 1000000ull / f;
}

void R3SYS_LocalTime(R3SYS_DateTime *p_stDateTime)
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    p_stDateTime->uwYear = st.wYear;
    p_stDateTime->uwMonth = st.wMonth;
    p_stDateTime->uwDayOfWeek = st.wDayOfWeek;
    p_stDateTime->uwDay = st.wDay;
    p_stDateTime->uwHour = st.wHour;
    p_stDateTime->uwMinute = st.wMinute;
    p_stDateTime->uwSecond = st.wSecond;
    p_stDateTime->uwMilliseconds = st.wMilliseconds;
}

/* ---- Fichiers ---- | EN: ---- Files ---- */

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

/* fopen toujours en binaire : le mode texte de Windows changerait les fins de ligne et les positions
 * EN: fopen always in binary: the Windows text mode would change line endings and positions */
static FILE *r3sys_p_stOpen(const char *szPath, const char *szMode)
{
    char szBinary[16];
    if (strchr(szMode, 'b') != NULL)
        return fopen(szPath, szMode);
    snprintf(szBinary, sizeof szBinary, "%.12sb", szMode);
    return fopen(szPath, szBinary);
}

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
            if (_fseeki64(p->p_stFile, p->llOffset + llIn, SEEK_SET) != 0)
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
    FILE *f = r3sys_p_stOpen(szHostPath, szMode);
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
    return _fseeki64(p_stFile->p_stFile, llOffset, a_iWhence[iOrigin < 0 || iOrigin > 2 ? 0 : iOrigin]);
}

int64_t R3SYS_FileTell(R3SYS_File *p_stFile)
{
    return p_stFile->p_stFile == NULL ? p_stFile->llPos : _ftelli64(p_stFile->p_stFile);
}

int R3SYS_FileEof(R3SYS_File *p_stFile)
{
    return p_stFile->p_stFile == NULL ? p_stFile->bEof : feof(p_stFile->p_stFile);
}

int R3SYS_FileFlush(R3SYS_File *p_stFile) { return p_stFile->p_stFile == NULL ? 0 : fflush(p_stFile->p_stFile); }
void *R3SYS_FileNative(R3SYS_File *p_stFile) { return p_stFile->p_stFile; }

int64_t R3SYS_FileModTime(R3SYS_File *p_stFile)
{
    struct _stat64 st;
    FILE *f = p_stFile->p_stFile;
    for (int i = 0; f == NULL && i < p_stFile->lNbParts; i++)
        f = p_stFile->a_stParts[i].p_stFile;   /* fichier virtuel : date du premier fichier de l'hôte
                                                * EN: virtual file: date of the first host file */
    return f != NULL && _fstat64(_fileno(f), &st) == 0 ? (int64_t)st.st_mtime : -1;
}

/* ---- Dossiers et chemins ---- | EN: ---- Directories and paths ---- */
struct R3SYS_Dir {
    HANDLE hFind;
    WIN32_FIND_DATAA stData;
    int bPending;                              /* stData pas encore rendue | EN: stData not returned yet */
    char szName[sizeof ((WIN32_FIND_DATAA *)0)->cFileName];
};

R3SYS_Dir *R3SYS_DirOpen(const char *szHostPath)
{
    char szPattern[R3SYS_C_lMaxPath + 4];
    R3SYS_Dir *p_stDir;
    if ((size_t)snprintf(szPattern, sizeof szPattern, "%s/*", szHostPath) >= sizeof szPattern)
        return NULL;
    p_stDir = calloc(1, sizeof *p_stDir);
    if (p_stDir == NULL)
        return NULL;
    p_stDir->hFind = FindFirstFileA(szPattern, &p_stDir->stData);
    if (p_stDir->hFind == INVALID_HANDLE_VALUE) {
        free(p_stDir);
        return NULL;
    }
    p_stDir->bPending = 1;
    return p_stDir;
}

const char *R3SYS_DirNext(R3SYS_Dir *p_stDir, int *p_bIsDir)
{
    while (p_stDir->bPending || FindNextFileA(p_stDir->hFind, &p_stDir->stData)) {
        p_stDir->bPending = 0;
        if (strcmp(p_stDir->stData.cFileName, ".") == 0 || strcmp(p_stDir->stData.cFileName, "..") == 0)
            continue;
        if (p_bIsDir)
            *p_bIsDir = (p_stDir->stData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        memcpy(p_stDir->szName, p_stDir->stData.cFileName, sizeof p_stDir->szName);
        return p_stDir->szName;
    }
    return NULL;
}

void R3SYS_DirClose(R3SYS_Dir *p_stDir)
{
    FindClose(p_stDir->hFind);
    free(p_stDir);
}

void R3SYS_PathStat(const char *szHostPath, R3SYS_Stat *p_stStat)
{
    WIN32_FILE_ATTRIBUTE_DATA st;
    if (!GetFileAttributesExA(szHostPath, GetFileExInfoStandard, &st)) {
        p_stStat->bExists = p_stStat->bIsDir = 0;
        p_stStat->llSize = 0;
        return;
    }
    p_stStat->bExists = 1;
    p_stStat->bIsDir = (st.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    p_stStat->llSize = (int64_t)(((uint64_t)st.nFileSizeHigh << 32) | st.nFileSizeLow);
}

int R3SYS_PathRemove(const char *szHostPath)
{
    R3SYS_Stat st;
    R3SYS_PathStat(szHostPath, &st);
    return (st.bIsDir ? RemoveDirectoryA(szHostPath) : DeleteFileA(szHostPath)) ? 0 : -1;
}

int R3SYS_PathMakeDir(const char *szHostPath)
{
    R3SYS_Stat st;
    if (CreateDirectoryA(szHostPath, NULL))
        return 0;
    /* « déjà là » : un dossier, pas un fichier du même nom
     * EN: "already there": a directory, not a file of the same name */
    R3SYS_PathStat(szHostPath, &st);
    return st.bIsDir ? 0 : -1;
}

/* « \ » en « / », sans « / » final (sauf racine « X:/ »)
 * EN: "\" to "/", without a trailing "/" (except for a root "X:/") */
static void r3sys_vNormalize(char *szPath)
{
    size_t n;
    for (char *p = szPath; *p; p++)
        if (*p == '\\')
            *p = '/';
    n = strlen(szPath);
    while (n > 1 && szPath[n - 1] == '/' && szPath[n - 2] != ':')
        szPath[--n] = '\0';
}

const char *R3SYS_DataDir(void)
{
    static char szDir[R3SYS_C_lMaxPath];
    if (szDir[0] == '\0') {
        const char *e = getenv("R3_DATA_DIR");
        if (e && *e) {
            snprintf(szDir, sizeof szDir, "%s", e);
            r3sys_vNormalize(szDir);
        } else {
            DWORD n = GetModuleFileNameA(NULL, szDir, sizeof szDir);
            char *p;
            if (n == 0 || n >= sizeof szDir)
                snprintf(szDir, sizeof szDir, "./r3.exe");
            r3sys_vNormalize(szDir);
            if ((p = strrchr(szDir, '/')) != NULL)
                *p = '\0';
        }
    }
    return szDir;
}

const char *R3SYS_UserDir(void)
{
    static char szDir[R3SYS_C_lMaxPath];
    if (szDir[0] == '\0') {
        const char *e = getenv("R3_USER_DIR"), *a = getenv("APPDATA");
        if (e && *e)
            snprintf(szDir, sizeof szDir, "%s", e);
        else
            snprintf(szDir, sizeof szDir, "%s/Rayman3", a && *a ? a : ".");
        r3sys_vNormalize(szDir);
        /* création des dossiers intermédiaires | EN: creation of intermediate directories */
        for (char *p = szDir + 1; *p; p++)
            if (*p == '/' && p[-1] != ':') {
                *p = '\0';
                CreateDirectoryA(szDir, NULL);
                *p = '/';
            }
        CreateDirectoryA(szDir, NULL);
    }
    return szDir;
}

const char *R3SYS_TempDir(void)
{
    static char szDir[R3SYS_C_lMaxPath];
    if (szDir[0] == '\0') {
        DWORD n = GetTempPathA(sizeof szDir, szDir);
        if (n == 0 || n >= sizeof szDir)
            snprintf(szDir, sizeof szDir, ".");
        r3sys_vNormalize(szDir);
    }
    return szDir;
}

char R3SYS_PathSeparator(void) { return '/'; }

int R3SYS_PathIsAbsolute(const char *szPath)
{
    if (szPath == NULL || szPath[0] == '\0')
        return 0;
    return szPath[0] == '/' || (szPath[1] == ':' && szPath[2] == '/');
}

/* ---- Navigateur ---- | EN: ---- Browser ---- */
int R3SYS_OpenUrl(const char *szUrl)
{
    return (INT_PTR)ShellExecuteA(NULL, "open", szUrl, NULL, NULL, SW_SHOWNORMAL) > 32;
}

/* ---- Diagnostic de fin de programme ---- | EN: ---- End-of-program diagnostics ---- */

/* Adresses relatives au début du module : à passer à addr2line (base 0x140000000)
 * EN: Addresses relative to the start of the module: feed them to addr2line (base 0x140000000) */
static void r3s_vDumpStack(const char *szWhy)
{
    void *a62_p[62];
    const char *p_cBase = (const char *)GetModuleHandleA(NULL);
    USHORT n = CaptureStackBackTrace(0, 62, a62_p, NULL);
    fprintf(stderr, "[exit] %s, stack:\n", szWhy);
    for (USHORT i = 0; i < n; i++)
        fprintf(stderr, "  %p (r3+0x%llx)\n", a62_p[i], (unsigned long long)((const char *)a62_p[i] - p_cBase));
    fflush(stderr);
}

static void r3s_vAtExit(void) { r3s_vDumpStack("exit"); }

static LONG WINAPI r3s_lOnException(EXCEPTION_POINTERS *p_stInfo)
{
    char sz[160];
    const EXCEPTION_RECORD *r = p_stInfo->ExceptionRecord;
    snprintf(sz, sizeof sz, "exception 0x%08lx, pc %p (r3+0x%llx), address 0x%llx", r->ExceptionCode, r->ExceptionAddress,
             (unsigned long long)((const char *)r->ExceptionAddress - (const char *)GetModuleHandleA(NULL)),
             r->NumberParameters > 1 ? (unsigned long long)r->ExceptionInformation[1] : 0ull);
    r3s_vDumpStack(sz);
    return EXCEPTION_CONTINUE_SEARCH;
}

void R3SYS_InstallExitTrace(void)
{
    if (getenv("R3_TRACE_EXIT") == NULL)
        return;
    atexit(r3s_vAtExit);
    SetUnhandledExceptionFilter(r3s_lOnException);
}

/* ---- Mémoire du processus ---- | EN: ---- Process memory ---- */
void R3SYS_ProcessMemory(uint64_t *p_ullFootprint, uint64_t *p_ullHeapInUse)
{
    PROCESS_MEMORY_COUNTERS_EX st;
    PROCESS_HEAP_ENTRY stEntry;
    HANDLE hHeap = GetProcessHeap();           /* celui de malloc (UCRT) | EN: the one used by malloc (UCRT) */
    *p_ullFootprint = *p_ullHeapInUse = 0;
    if (GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&st, sizeof st))
        *p_ullFootprint = st.PrivateUsage;
    if (HeapLock(hHeap)) {
        stEntry.lpData = NULL;
        while (HeapWalk(hHeap, &stEntry))
            if (stEntry.wFlags & PROCESS_HEAP_ENTRY_BUSY)
                *p_ullHeapInUse += stEntry.cbData;
        HeapUnlock(hHeap);
    }
}
