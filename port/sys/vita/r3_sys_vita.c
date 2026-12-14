/*
 * port/sys/vita/r3_sys_vita.c — dorsal PS Vita de la couche système (port/sys/r3_sys.h).
 *
 * Fils, verrous et conditions du noyau (SceThreadMgr : fils, LwMutex, LwCond), temps (sceKernelGetProcessTimeWide,
 * SceRtc), fichiers par sceIo avec un tampon de lecture à nous.
 *
 * Pourquoi pas les flux de la bibliothèque C : newlib passe aussi par sceIo, mais avec un tampon de 1 Ko ; chaque
 * appel système coûte plusieurs microsecondes sur la console, et le jeu lit ses fichiers par petits morceaux
 * (en-têtes des archives de textures, entrées des fichiers de niveau). Ici, un tampon de 64 Ko par fichier, et les
 * grandes lectures vont directement dans la mémoire de l'appelant.
 *
 * Emplacements par défaut (R3_DATA_DIR et R3_USER_DIR restent lus s'ils existent, mais il n'y a pas
 * d'environnement sur la console) :
 *   données du jeu   ux0:data/rayman3
 *   utilisateur      ux0:data/rayman3/user
 *   temporaires      ux0:data/rayman3/tmp
 */
#include "../r3_sys.h"

#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <psp2/io/dirent.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/error.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/cpu.h>
#include <psp2/rtc.h>

#define R3SYS_VITA_C_szDataDir "ux0:data/rayman3"
#define R3SYS_VITA_C_lPathMax 512
#define R3SYS_VITA_C_ulReadBuffer (64u << 10)
#define R3SYS_VITA_C_lPriority 0x10000100   /* priorité par défaut des fils d'application */

/* ---- Fils ---- */

/* Ce que le nouveau fil reçoit : sceKernelStartThread en copie les octets sur sa pile, si bien que le fil n'a plus
 * besoin de la structure R3SYS_Thread (que R3SYS_ThreadDetach peut libérer aussitôt). */
typedef struct r3sys_tdstStart {
    void (*p_fnEntry)(void *);
    void *p_vArg;
} r3sys_tdstStart;

struct R3SYS_Thread {
    SceUID uidThread;
};

static int r3sys_iThreadMain(SceSize ulArgs, void *p_vArgs)
{
    r3sys_tdstStart stStart;
    if (ulArgs != sizeof stStart)
        return sceKernelExitDeleteThread(0);
    memcpy(&stStart, p_vArgs, sizeof stStart);
    stStart.p_fnEntry(stStart.p_vArg);
    return sceKernelExitDeleteThread(0);   /* fil détaché : le noyau le détruit en sortant */
}

R3SYS_Thread *R3SYS_ThreadCreate(void (*p_fnEntry)(void *), void *p_vArg, size_t ulStackSize)
{
    r3sys_tdstStart stStart;
    R3SYS_Thread *p_stThread = calloc(1, sizeof *p_stThread);
    if (p_stThread == NULL)
        return NULL;
    if (ulStackSize < R3SYS_C_ulMinThreadStack)
        ulStackSize = R3SYS_C_ulMinThreadStack;
    ulStackSize = (ulStackSize + 0xFFFu) & ~(size_t)0xFFFu;
    p_stThread->uidThread = sceKernelCreateThread("r3", r3sys_iThreadMain, R3SYS_VITA_C_lPriority, (SceSize)ulStackSize,
                                                  0, SCE_KERNEL_THREAD_CPU_AFFINITY_MASK_DEFAULT, NULL);
    if (p_stThread->uidThread < 0) {
        free(p_stThread);
        return NULL;
    }
    stStart.p_fnEntry = p_fnEntry;
    stStart.p_vArg = p_vArg;
    if (sceKernelStartThread(p_stThread->uidThread, sizeof stStart, &stStart) < 0) {
        sceKernelDeleteThread(p_stThread->uidThread);
        free(p_stThread);
        return NULL;
    }
    return p_stThread;
}

void R3SYS_ThreadDetach(R3SYS_Thread *p_stThread) { free(p_stThread); }
uint32_t R3SYS_ThreadCurrentId(void) { return (uint32_t)sceKernelGetThreadId(); }
void R3SYS_ThreadYield(void) { sceKernelDelayThread(0); }
void R3SYS_ThreadSetCore(R3SYS_Thread *p_stThread, int iCore)
{
    if (p_stThread != NULL && iCore >= 0 && iCore <= 2)
        sceKernelChangeThreadCpuAffinityMask(p_stThread->uidThread, SCE_KERNEL_CPU_MASK_USER_0 << iCore);
}
void R3SYS_ThreadSetCurrentCore(int iCore)
{
    SceUID uid = sceKernelGetThreadId();
    int iOld = sceKernelGetThreadCpuAffinityMask(uid);
    int iMask = iCore >= 0 && iCore <= 2 ? SCE_KERNEL_CPU_MASK_USER_0 << iCore : SCE_KERNEL_CPU_MASK_USER_ALL;
    int iRet = sceKernelChangeThreadCpuAffinityMask(uid, iMask);
    fprintf(stderr, "[sys] fil %08x : cœurs %08x -> %08x (%08x)\n", (unsigned)uid, (unsigned)iOld, (unsigned)iMask,
            (unsigned)iRet);
}

/* ---- Verrous et conditions ----
 * Une condition LwCond est liée à son verrou dès sa création, alors que l'interface crée la condition seule : elle
 * est donc créée au premier R3SYS_CondWaitMs, avec le verrou reçu. Contrat (respecté par port/win32_sync.c, le seul
 * utilisateur) : une condition sert toujours avec le même verrou, et on la réveille verrou tenu. Avant toute attente,
 * personne n'attend : un réveil ne fait rien. */
struct R3SYS_Mutex {
    SceKernelLwMutexWork stWork;   /* 32 octets alignés sur 8, exigés par le noyau */
};
struct R3SYS_Cond {
    SceKernelLwCondWork stWork;
    R3SYS_Mutex *p_stMutex;        /* NULL tant que personne n'a attendu */
};

R3SYS_Mutex *R3SYS_MutexCreate(int bRecursive)
{
    R3SYS_Mutex *p_stMutex = memalign(8, sizeof *p_stMutex);
    if (p_stMutex == NULL)
        return NULL;
    if (sceKernelCreateLwMutex(&p_stMutex->stWork, "r3", bRecursive ? SCE_KERNEL_MUTEX_ATTR_RECURSIVE : 0, 0, NULL) < 0) {
        free(p_stMutex);
        return NULL;
    }
    return p_stMutex;
}

void R3SYS_MutexDestroy(R3SYS_Mutex *p_stMutex)
{
    sceKernelDeleteLwMutex(&p_stMutex->stWork);
    free(p_stMutex);
}

void R3SYS_MutexLock(R3SYS_Mutex *p_stMutex) { sceKernelLockLwMutex(&p_stMutex->stWork, 1, NULL); }
void R3SYS_MutexUnlock(R3SYS_Mutex *p_stMutex) { sceKernelUnlockLwMutex(&p_stMutex->stWork, 1); }

R3SYS_Cond *R3SYS_CondCreate(void)
{
    R3SYS_Cond *p_stCond = memalign(8, sizeof *p_stCond);
    if (p_stCond != NULL)
        p_stCond->p_stMutex = NULL;
    return p_stCond;
}

void R3SYS_CondDestroy(R3SYS_Cond *p_stCond)
{
    if (p_stCond->p_stMutex != NULL)
        sceKernelDeleteLwCond(&p_stCond->stWork);
    free(p_stCond);
}

int R3SYS_CondWaitMs(R3SYS_Cond *p_stCond, R3SYS_Mutex *p_stMutex, uint32_t ulMs)
{
    unsigned int ulTimeoutUs;
    if (p_stCond->p_stMutex == NULL) {
        if (sceKernelCreateLwCond(&p_stCond->stWork, "r3", 0, &p_stMutex->stWork, NULL) < 0) {
            /* sans condition, on attend en relâchant le verrou : l'appelant reteste sa condition */
            R3SYS_MutexUnlock(p_stMutex);
            sceKernelDelayThread(1000);
            R3SYS_MutexLock(p_stMutex);
            return 1;
        }
        p_stCond->p_stMutex = p_stMutex;
    }
    if (ulMs == R3SYS_INFINITE)
        return sceKernelWaitLwCond(&p_stCond->stWork, NULL) == 0;
    ulTimeoutUs = ulMs >= 4000000u ? 0xFFFFFFFFu : ulMs * 1000u;
    return sceKernelWaitLwCond(&p_stCond->stWork, &ulTimeoutUs) != (int)SCE_KERNEL_ERROR_WAIT_TIMEOUT;
}

void R3SYS_CondBroadcast(R3SYS_Cond *p_stCond)
{
    if (p_stCond->p_stMutex != NULL)
        sceKernelSignalLwCondAll(&p_stCond->stWork);
}

/* ---- Attente et temps ---- */
void R3SYS_SleepUs(uint32_t ulUs) { sceKernelDelayThread(ulUs); }
void R3SYS_SleepMs(uint32_t ulMs) { sceKernelDelayThread(ulMs * 1000u); }   /* 0 : rend la main */
uint64_t R3SYS_TimeMonotonicUs(void) { return (uint64_t)sceKernelGetProcessTimeWide(); }

void R3SYS_LocalTime(R3SYS_DateTime *p_stDateTime)
{
    SceDateTime st;
    memset(&st, 0, sizeof st);
    sceRtcGetCurrentClockLocalTime(&st);
    p_stDateTime->uwYear = st.year;
    p_stDateTime->uwMonth = st.month;
    p_stDateTime->uwDayOfWeek = (uint16_t)sceRtcGetDayOfWeek(st.year, st.month, st.day);
    p_stDateTime->uwDay = st.day;
    p_stDateTime->uwHour = st.hour;
    p_stDateTime->uwMinute = st.minute;
    p_stDateTime->uwSecond = st.second;
    p_stDateTime->uwMilliseconds = (uint16_t)(st.microsecond / 1000u);
}

/* ---- Fichiers ----
 * Un fichier est soit un descripteur sceIo, soit un fichier virtuel fait de morceaux (R3SYS_FileOpenParts). Les deux
 * se lisent par r3sys_lRawRead (lecture à une position donnée, sans état) ; le tampon de lecture est au-dessus, commun.
 * Les écritures (sauvegardes, options) vont directement au descripteur et vident le tampon. */
typedef struct r3sys_tdstPart {
    SceUID fd;                                 /* < 0 : p_ucData */
    unsigned char *p_ucData;
    int64_t llOffset, llSize, llStart;         /* llStart : position du morceau dans le fichier virtuel */
} r3sys_tdstPart;

struct R3SYS_File {
    SceUID fd;                                 /* < 0 pour un fichier virtuel */
    int bAppend;
    r3sys_tdstPart *a_stParts;
    int lNbParts;
    int64_t llPos;                             /* position logique */
    int64_t llVirtualSize;
    int bEof;
    unsigned char *p_ucBuffer;                 /* tampon de lecture, alloué à la première lecture */
    int64_t llBufferStart;
    uint32_t ulBufferLen;
};

static int64_t r3sys_lRawRead(R3SYS_File *f, int64_t llAt, void *p_vDst, uint32_t ulBytes)
{
    int64_t llDone = 0;
    if (f->fd >= 0) {
        while ((uint32_t)llDone < ulBytes) {
            int n = sceIoPread(f->fd, (char *)p_vDst + llDone, ulBytes - (uint32_t)llDone, llAt + llDone);
            if (n <= 0)
                break;
            llDone += n;
        }
        return llDone;
    }
    for (int i = 0; i < f->lNbParts && (uint32_t)llDone < ulBytes; i++) {
        r3sys_tdstPart *p = &f->a_stParts[i];
        int64_t llIn = llAt + llDone - p->llStart, llTake;
        if (llIn < 0 || llIn >= p->llSize)
            continue;
        llTake = p->llSize - llIn;
        if (llTake > (int64_t)(ulBytes - (uint32_t)llDone))
            llTake = (int64_t)(ulBytes - (uint32_t)llDone);
        if (p->fd >= 0) {
            int n = sceIoPread(p->fd, (char *)p_vDst + llDone, (SceSize)llTake, p->llOffset + llIn);
            if (n <= 0)
                break;
            llDone += n;
            if (n < llTake)
                break;
        } else {
            memcpy((char *)p_vDst + llDone, p->p_ucData + llIn, (size_t)llTake);
            llDone += llTake;
        }
    }
    return llDone;
}

static int r3sys_iOpenFlags(const char *szMode, int *p_bAppend)
{
    int bPlus = strchr(szMode, '+') != NULL;
    *p_bAppend = 0;
    switch (szMode[0]) {
    case 'w':
        return (bPlus ? SCE_O_RDWR : SCE_O_WRONLY) | SCE_O_CREAT | SCE_O_TRUNC;
    case 'a':
        *p_bAppend = 1;
        return (bPlus ? SCE_O_RDWR : SCE_O_WRONLY) | SCE_O_CREAT | SCE_O_APPEND;
    default:
        return bPlus ? SCE_O_RDWR : SCE_O_RDONLY;
    }
}

R3SYS_File *R3SYS_FileOpen(const char *szHostPath, const char *szMode)
{
    int bAppend;
    SceUID fd = sceIoOpen(szHostPath, r3sys_iOpenFlags(szMode, &bAppend), 0777);
    R3SYS_File *p_stFile;
    if (fd < 0)
        return NULL;
    p_stFile = calloc(1, sizeof *p_stFile);
    if (p_stFile == NULL) {
        sceIoClose(fd);
        return NULL;
    }
    p_stFile->fd = fd;
    p_stFile->bAppend = bAppend;
    if (bAppend)
        p_stFile->llPos = sceIoLseek(fd, 0, SCE_SEEK_END);
    return p_stFile;
}

R3SYS_File *R3SYS_FileOpenParts(const R3SYS_FilePart *a_stParts, int lNbParts)
{
    R3SYS_File *p_stFile = calloc(1, sizeof *p_stFile);
    if (p_stFile == NULL)
        return NULL;
    p_stFile->fd = -1;
    p_stFile->a_stParts = calloc((size_t)(lNbParts > 0 ? lNbParts : 1), sizeof(r3sys_tdstPart));
    if (p_stFile->a_stParts == NULL) {
        free(p_stFile);
        return NULL;
    }
    for (int i = 0; i < lNbParts; i++) {
        r3sys_tdstPart *p = &p_stFile->a_stParts[i];
        p->fd = -1;
        p->llOffset = a_stParts[i].llOffset;
        p->llSize = a_stParts[i].llSize;
        p->llStart = p_stFile->llVirtualSize;
        p_stFile->lNbParts = i + 1;
        if (a_stParts[i].szHostPath != NULL) {
            p->fd = sceIoOpen(a_stParts[i].szHostPath, SCE_O_RDONLY, 0);
            if (p->fd < 0) {
                R3SYS_FileClose(p_stFile);
                return NULL;
            }
        } else {
            p->p_ucData = malloc((size_t)(p->llSize > 0 ? p->llSize : 1));
            if (p->p_ucData == NULL) {
                R3SYS_FileClose(p_stFile);
                return NULL;
            }
            memcpy(p->p_ucData, a_stParts[i].p_vData, (size_t)p->llSize);
        }
        p_stFile->llVirtualSize += p->llSize;
    }
    return p_stFile;
}

int R3SYS_FileClose(R3SYS_File *p_stFile)
{
    int r = 0;
    if (p_stFile->fd >= 0)
        r = sceIoClose(p_stFile->fd) < 0 ? -1 : 0;
    for (int i = 0; i < p_stFile->lNbParts; i++) {
        if (p_stFile->a_stParts[i].fd >= 0)
            sceIoClose(p_stFile->a_stParts[i].fd);
        free(p_stFile->a_stParts[i].p_ucData);
    }
    free(p_stFile->a_stParts);
    free(p_stFile->p_ucBuffer);
    free(p_stFile);
    return r;
}

size_t R3SYS_FileRead(R3SYS_File *f, void *p_vDst, size_t ulBytes)
{
    size_t ulDone = 0;
    while (ulDone < ulBytes) {
        int64_t llIn = f->llPos - f->llBufferStart;
        size_t ulLeft = ulBytes - ulDone;
        if (f->ulBufferLen > 0 && llIn >= 0 && llIn < (int64_t)f->ulBufferLen) {
            size_t n = f->ulBufferLen - (size_t)llIn;
            if (n > ulLeft)
                n = ulLeft;
            memcpy((char *)p_vDst + ulDone, f->p_ucBuffer + llIn, n);
            ulDone += n;
            f->llPos += (int64_t)n;
            continue;
        }
        if (ulLeft >= R3SYS_VITA_C_ulReadBuffer) {  /* grande lecture : directement chez l'appelant */
            int64_t n = r3sys_lRawRead(f, f->llPos, (char *)p_vDst + ulDone, (uint32_t)ulLeft);
            ulDone += (size_t)n;
            f->llPos += n;
            if ((size_t)n < ulLeft)
                break;
            continue;
        }
        if (f->p_ucBuffer == NULL && (f->p_ucBuffer = malloc(R3SYS_VITA_C_ulReadBuffer)) == NULL) {
            int64_t n = r3sys_lRawRead(f, f->llPos, (char *)p_vDst + ulDone, (uint32_t)ulLeft);
            ulDone += (size_t)n;
            f->llPos += n;
            break;
        }
        f->llBufferStart = f->llPos;
        f->ulBufferLen = (uint32_t)r3sys_lRawRead(f, f->llPos, f->p_ucBuffer, R3SYS_VITA_C_ulReadBuffer);
        if (f->ulBufferLen == 0)
            break;
    }
    if (ulDone < ulBytes)
        f->bEof = 1;
    return ulDone;
}

size_t R3SYS_FileWrite(R3SYS_File *f, const void *p_vSrc, size_t ulBytes)
{
    int n;
    if (f->fd < 0)
        return 0;                              /* fichier virtuel : lecture seule */
    f->ulBufferLen = 0;
    if (f->bAppend) {
        n = sceIoWrite(f->fd, p_vSrc, (SceSize)ulBytes);
        f->llPos = sceIoLseek(f->fd, 0, SCE_SEEK_END);
    } else {
        n = sceIoPwrite(f->fd, p_vSrc, (SceSize)ulBytes, f->llPos);
        if (n > 0)
            f->llPos += n;
    }
    return n > 0 ? (size_t)n : 0;
}

static int64_t r3sys_llSize(R3SYS_File *f)
{
    SceIoStat st;
    if (f->fd < 0)
        return f->llVirtualSize;
    return sceIoGetstatByFd(f->fd, &st) >= 0 ? (int64_t)st.st_size : sceIoLseek(f->fd, 0, SCE_SEEK_END);
}

int R3SYS_FileSeek(R3SYS_File *f, int64_t llOffset, int iOrigin)
{
    int64_t llBase = iOrigin == 1 ? f->llPos : iOrigin == 2 ? r3sys_llSize(f) : 0;
    if (llBase + llOffset < 0)
        return -1;
    f->llPos = llBase + llOffset;
    f->bEof = 0;
    return 0;
}

int64_t R3SYS_FileTell(R3SYS_File *f) { return f->llPos; }
int R3SYS_FileEof(R3SYS_File *f) { return f->bEof; }
int R3SYS_FileFlush(R3SYS_File *f) { (void)f; return 0; }   /* les écritures ne sont pas retenues */
void *R3SYS_FileNative(R3SYS_File *f) { (void)f; return NULL; }

/* Date SceRtc (UTC) en secondes depuis 1970 */
static int64_t r3sys_llUnixTime(const SceDateTime *d)
{
    /* jours depuis le 1970-01-01 (algorithme « days from civil » de H. Hinnant) */
    int y = (int)d->year - (d->month <= 2), m = (int)d->month;
    int era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (unsigned)((153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + (int)d->day - 1);
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    int64_t llDays = (int64_t)era * 146097 + (int64_t)doe - 719468;
    return llDays * 86400 + d->hour * 3600 + d->minute * 60 + d->second;
}

int64_t R3SYS_FileModTime(R3SYS_File *f)
{
    SceIoStat st;
    SceUID fd = f->fd;
    for (int i = 0; fd < 0 && i < f->lNbParts; i++)
        fd = f->a_stParts[i].fd;               /* fichier virtuel : date du premier fichier de la console */
    return fd >= 0 && sceIoGetstatByFd(fd, &st) >= 0 ? r3sys_llUnixTime(&st.st_mtime) : -1;
}

/* ---- Répertoires et chemins ---- */
struct R3SYS_Dir {
    SceUID fd;
    SceIoDirent stEntry;
};

R3SYS_Dir *R3SYS_DirOpen(const char *szHostPath)
{
    SceUID fd = sceIoDopen(szHostPath);
    R3SYS_Dir *p_stDir;
    if (fd < 0)
        return NULL;
    p_stDir = calloc(1, sizeof *p_stDir);
    if (p_stDir == NULL) {
        sceIoDclose(fd);
        return NULL;
    }
    p_stDir->fd = fd;
    return p_stDir;
}

const char *R3SYS_DirNext(R3SYS_Dir *p_stDir, int *p_bIsDir)
{
    while (sceIoDread(p_stDir->fd, &p_stDir->stEntry) > 0) {
        const char *sz = p_stDir->stEntry.d_name;
        if (strcmp(sz, ".") == 0 || strcmp(sz, "..") == 0)
            continue;
        if (p_bIsDir)
            *p_bIsDir = SCE_S_ISDIR(p_stDir->stEntry.d_stat.st_mode);
        return sz;
    }
    return NULL;
}

void R3SYS_DirClose(R3SYS_Dir *p_stDir)
{
    sceIoDclose(p_stDir->fd);
    free(p_stDir);
}

void R3SYS_PathStat(const char *szHostPath, R3SYS_Stat *p_stStat)
{
    SceIoStat st;
    if (sceIoGetstat(szHostPath, &st) < 0) {
        p_stStat->bExists = p_stStat->bIsDir = 0;
        p_stStat->llSize = 0;
        return;
    }
    p_stStat->bExists = 1;
    p_stStat->bIsDir = SCE_S_ISDIR(st.st_mode);
    p_stStat->llSize = (int64_t)st.st_size;
}

int R3SYS_PathRemove(const char *szHostPath)
{
    if (sceIoRemove(szHostPath) >= 0)
        return 0;
    return sceIoRmdir(szHostPath) >= 0 ? 0 : -1;   /* remove() de la bibliothèque C : fichier ou dossier vide */
}

int R3SYS_PathMakeDir(const char *szHostPath)
{
    R3SYS_Stat st;
    if (sceIoMkdir(szHostPath, 0777) >= 0)
        return 0;
    R3SYS_PathStat(szHostPath, &st);
    return st.bIsDir ? 0 : -1;
}

/* Crée les dossiers intermédiaires de szPath (« ux0:a/b/c ») puis szPath lui-même */
static void r3sys_vMakeDirs(char *szPath)
{
    char *p = strchr(szPath, ':');
    for (p = p ? p + 2 : szPath + 1; *p; p++)
        if (*p == '/') {
            *p = '\0';
            R3SYS_PathMakeDir(szPath);
            *p = '/';
        }
    R3SYS_PathMakeDir(szPath);
}

static const char *r3sys_szDir(char *szDir, const char *szEnv, const char *szDefault)
{
    if (szDir[0] == '\0') {
        const char *e = getenv(szEnv);
        size_t n;
        snprintf(szDir, R3SYS_VITA_C_lPathMax, "%s", e && *e ? e : szDefault);
        n = strlen(szDir);
        while (n > 1 && szDir[n - 1] == '/')
            szDir[--n] = '\0';
        r3sys_vMakeDirs(szDir);
    }
    return szDir;
}

const char *R3SYS_DataDir(void)
{
    static char szDir[R3SYS_VITA_C_lPathMax];
    return r3sys_szDir(szDir, "R3_DATA_DIR", R3SYS_VITA_C_szDataDir);
}

const char *R3SYS_UserDir(void)
{
    static char szDir[R3SYS_VITA_C_lPathMax];
    return r3sys_szDir(szDir, "R3_USER_DIR", R3SYS_VITA_C_szDataDir "/user");
}

const char *R3SYS_TempDir(void)
{
    static char szDir[R3SYS_VITA_C_lPathMax];
    return r3sys_szDir(szDir, "TMPDIR", R3SYS_VITA_C_szDataDir "/tmp");
}

char R3SYS_PathSeparator(void) { return '/'; }
int R3SYS_PathIsAbsolute(const char *szPath)
{
    const char *p = szPath;
    if (p == NULL || !(*p >= 'a' && *p <= 'z'))
        return 0;
    while (*p >= 'a' && *p <= 'z')
        p++;
    while (*p >= '0' && *p <= '9')
        p++;
    return *p == ':';
}

/* Pas de navigateur lancé depuis le jeu (le lien du menu vers le site du jeu ne fait rien) */
int R3SYS_OpenUrl(const char *szUrl)
{
    (void)szUrl;
    return 0;
}

/* Les plantages se lisent dans les rapports de la console (fichiers .psp2dmp), pas sur une sortie d'erreur */
void R3SYS_InstallExitTrace(void) {}

/* Pas de politique « temps réel » à choisir : la console n'a pas d'autres applications au premier plan */
int R3SYS_ThreadSetFramePacing(uint32_t ulPeriodUs)
{
    (void)ulPeriodUs;
    return 0;
}

/* Empreinte : tout le tas de newlib (réservé d'un bloc au démarrage, _newlib_heap_size_user) n'est pas une mesure
 * utile ; on rend la part du tas déjà découpée (arena) et la part en usage (uordblks). La mémoire du GPU est comptée
 * à part par le dorsal de rendu. */
void R3SYS_ProcessMemory(uint64_t *p_ullFootprint, uint64_t *p_ullHeapInUse)
{
    struct mallinfo st = mallinfo();
    *p_ullFootprint = (uint64_t)(uint32_t)st.arena;
    *p_ullHeapInUse = (uint64_t)(uint32_t)st.uordblks;
}
