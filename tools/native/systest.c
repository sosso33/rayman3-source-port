/*
 * tools/native/systest.c — banc de la couche système (port/sys/r3_sys.h), le même pour tous les dorsaux.
 *
 * Vérifie le contrat de l'interface : temps et attente, verrous (récursifs), fils et conditions (réveil, délai),
 * fichiers (écriture, relecture par petits et grands morceaux, déplacements, ajout, r+b, fin de fichier, date),
 * fichiers virtuels en morceaux, répertoires et chemins, mémoire. Tout se passe dans R3SYS_TempDir()/r3systest, effacé
 * à la fin. Une ligne par vérification ; « TERMINÉ : n échec(s) » à la fin.
 *
 *   macOS / Linux : cc -O2 -Iport tools/native/systest.c port/sys/posix/r3_sys_posix.c -o build/systest
 *   PS Vita      : tools/native/build_systest_vita.sh puis tools/native/vita3k_systest.sh (journal :
 *                  ux0:data/r3/systest.log)
 *
 * EN: tools/native/systest.c — test bench of the system layer (port/sys/r3_sys.h), the same for all backends.
 *
 * Checks the contract of the interface: time and waiting, locks (recursive), threads and conditions (wakeup,
 * timeout), files (writing, rereading by small and large chunks, seeks, appending, r+b, end of file, date),
 * virtual files in pieces, directories and paths, memory. Everything happens in R3SYS_TempDir()/r3systest,
 * erased at the end. One line per check; "TERMINÉ : n échec(s)" at the end.
 *
 *   macOS / Linux: cc -O2 -Iport tools/native/systest.c port/sys/posix/r3_sys_posix.c -o build/systest
 *   PS Vita      : tools/native/build_systest_vita.sh then tools/native/vita3k_systest.sh (log:
 *                  ux0:data/r3/systest.log)
 */
#include "sys/r3_sys.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __vita__
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
int _newlib_heap_size_user = 64 * 1024 * 1024;
#endif

static FILE *g_p_stLog;
static int g_lFailures, g_lChecks;

static void st_vLog(const char *szFormat, ...)
{
    va_list v;
    va_start(v, szFormat);
    vfprintf(g_p_stLog, szFormat, v);
    va_end(v);
    fflush(g_p_stLog);
}

#define CHECK(cond, ...)                                                                                               \
    do {                                                                                                               \
        g_lChecks++;                                                                                                   \
        if (!(cond)) {                                                                                                 \
            g_lFailures++;                                                                                             \
            st_vLog("ÉCHEC  %s:%d  %s  ", __FILE__, __LINE__, #cond);                                                  \
            st_vLog(__VA_ARGS__);                                                                                      \
            st_vLog("\n");                                                                                             \
        }                                                                                                              \
    } while (0)

static unsigned char st_ucPattern(int64_t i) { return (unsigned char)((i * 2654435761u) >> 13); }

/* ---- temps ---- | EN: ---- time ---- */
static void st_vTime(void)
{
    uint64_t t0 = R3SYS_TimeMonotonicUs(), t1, t2;
    R3SYS_DateTime d;
    R3SYS_SleepMs(20);
    t1 = R3SYS_TimeMonotonicUs();
    CHECK(t1 - t0 >= 19000 && t1 - t0 < 200000, "SleepMs(20) a duré %llu µs", (unsigned long long)(t1 - t0));
    R3SYS_SleepUs(500);
    t2 = R3SYS_TimeMonotonicUs();
    CHECK(t2 - t1 >= 450 && t2 - t1 < 100000, "SleepUs(500) a duré %llu µs", (unsigned long long)(t2 - t1));
    R3SYS_SleepMs(0);
    R3SYS_ThreadYield();
    R3SYS_LocalTime(&d);
    CHECK(d.uwYear >= 2020 && d.uwMonth >= 1 && d.uwMonth <= 12 && d.uwDay >= 1 && d.uwDay <= 31 && d.uwHour < 24 &&
              d.uwMinute < 60 && d.uwSecond < 61 && d.uwDayOfWeek < 7 && d.uwMilliseconds < 1000,
          "date %u-%u-%u (%u) %u:%u:%u.%u", d.uwYear, d.uwMonth, d.uwDay, d.uwDayOfWeek, d.uwHour, d.uwMinute, d.uwSecond,
          d.uwMilliseconds);
    st_vLog("temps : sommeil 20 ms = %.2f ms, 0,5 ms = %.3f ms ; %04u-%02u-%02u %02u:%02u:%02u (jour %u)\n",
            (t1 - t0) / 1000.0, (t2 - t1) / 1000.0, d.uwYear, d.uwMonth, d.uwDay, d.uwHour, d.uwMinute, d.uwSecond,
            d.uwDayOfWeek);
}

/* ---- fils, verrous, conditions ---- | EN: ---- threads, locks, conditions ---- */
#define ST_NB_THREADS 4
#define ST_NB_INCREMENTS 20000
typedef struct {
    R3SYS_Mutex *p_stLock;
    R3SYS_Cond *p_stCond;
    int lCounter, lDone, bGo;
    uint32_t a_ulIds[ST_NB_THREADS];
} st_tdstShared;
typedef struct {
    st_tdstShared *p_stShared;
    int lIndex;
} st_tdstWorker;

static void st_vWorker(void *p_v)
{
    st_tdstWorker *w = p_v;
    st_tdstShared *s = w->p_stShared;
    R3SYS_MutexLock(s->p_stLock);
    while (!s->bGo)                          /* départ commun : attente sans délai
                                              * EN: common start: wait without timeout */
        R3SYS_CondWaitMs(s->p_stCond, s->p_stLock, R3SYS_INFINITE);
    s->a_ulIds[w->lIndex] = R3SYS_ThreadCurrentId();
    R3SYS_MutexUnlock(s->p_stLock);
    for (int i = 0; i < ST_NB_INCREMENTS; i++) {
        R3SYS_MutexLock(s->p_stLock);
        s->lCounter++;
        R3SYS_MutexUnlock(s->p_stLock);
        if ((i & 1023) == 0)
            R3SYS_ThreadYield();
    }
    R3SYS_MutexLock(s->p_stLock);
    s->lDone++;
    R3SYS_CondBroadcast(s->p_stCond);
    R3SYS_MutexUnlock(s->p_stLock);
}

static void st_vThreads(void)
{
    st_tdstShared s;
    st_tdstWorker a_stWorkers[ST_NB_THREADS];
    R3SYS_Mutex *p_stRec = R3SYS_MutexCreate(1);
    uint64_t t0, t1;
    int r;
    memset(&s, 0, sizeof s);
    /* verrou récursif | EN: recursive lock */
    CHECK(p_stRec != NULL, "MutexCreate(1)");
    R3SYS_MutexLock(p_stRec);
    R3SYS_MutexLock(p_stRec);
    R3SYS_MutexUnlock(p_stRec);
    R3SYS_MutexUnlock(p_stRec);
    R3SYS_MutexDestroy(p_stRec);

    s.p_stLock = R3SYS_MutexCreate(0);
    s.p_stCond = R3SYS_CondCreate();
    CHECK(s.p_stLock != NULL && s.p_stCond != NULL, "verrou ou condition");
    /* réveil avant toute attente : sans effet | EN: wakeup before any wait: no effect */
    R3SYS_MutexLock(s.p_stLock);
    R3SYS_CondBroadcast(s.p_stCond);
    R3SYS_MutexUnlock(s.p_stLock);
    /* délai : personne ne réveille | EN: timeout: nobody wakes */
    R3SYS_MutexLock(s.p_stLock);
    t0 = R3SYS_TimeMonotonicUs();
    r = R3SYS_CondWaitMs(s.p_stCond, s.p_stLock, 50);
    t1 = R3SYS_TimeMonotonicUs();
    R3SYS_MutexUnlock(s.p_stLock);
    CHECK(r == 0, "CondWaitMs(50) sans réveil a rendu %d", r);
    CHECK(t1 - t0 >= 45000 && t1 - t0 < 500000, "CondWaitMs(50) a duré %llu µs", (unsigned long long)(t1 - t0));

    for (int i = 0; i < ST_NB_THREADS; i++) {
        R3SYS_Thread *p_stThread;
        a_stWorkers[i].p_stShared = &s;
        a_stWorkers[i].lIndex = i;
        p_stThread = R3SYS_ThreadCreate(st_vWorker, &a_stWorkers[i], 64 << 10);
        CHECK(p_stThread != NULL, "ThreadCreate %d", i);
        if (p_stThread)
            R3SYS_ThreadDetach(p_stThread);
    }
    R3SYS_SleepMs(10);
    t0 = R3SYS_TimeMonotonicUs();
    R3SYS_MutexLock(s.p_stLock);
    s.bGo = 1;
    R3SYS_CondBroadcast(s.p_stCond);
    while (s.lDone < ST_NB_THREADS && R3SYS_TimeMonotonicUs() - t0 < 20000000u)
        R3SYS_CondWaitMs(s.p_stCond, s.p_stLock, 1000);
    R3SYS_MutexUnlock(s.p_stLock);
    t1 = R3SYS_TimeMonotonicUs();
    CHECK(s.lDone == ST_NB_THREADS, "%d fils sur %d ont fini", s.lDone, ST_NB_THREADS);
    CHECK(s.lCounter == ST_NB_THREADS * ST_NB_INCREMENTS, "compteur %d au lieu de %d", s.lCounter,
          ST_NB_THREADS * ST_NB_INCREMENTS);
    for (int i = 0; i < ST_NB_THREADS; i++) {
        CHECK(s.a_ulIds[i] != 0 && s.a_ulIds[i] != R3SYS_ThreadCurrentId(), "identifiant du fil %d : %u", i,
              s.a_ulIds[i]);
        for (int j = 0; j < i; j++)
            CHECK(s.a_ulIds[i] != s.a_ulIds[j], "fils %d et %d : même identifiant", i, j);
    }
    st_vLog("fils : %d × %d prises de verrou en %.1f ms\n", ST_NB_THREADS, ST_NB_INCREMENTS, (t1 - t0) / 1000.0);
    R3SYS_SleepMs(20);                       /* les fils sortent de leur dernier déverrouillage
                                              * EN: the threads leave their last unlock */
    R3SYS_CondDestroy(s.p_stCond);
    R3SYS_MutexDestroy(s.p_stLock);
}

/* ---- fichiers ---- | EN: ---- files ---- */
#define ST_FILE_SIZE (300 * 1024 + 123)

static int st_bSame(const unsigned char *p, int64_t llAt, size_t n)
{
    for (size_t i = 0; i < n; i++)
        if (p[i] != st_ucPattern(llAt + (int64_t)i))
            return 0;
    return 1;
}

static void st_vFiles(const char *szDir)
{
    char szPath[600], szPath2[600];
    static unsigned char a_ucData[ST_FILE_SIZE], a_ucRead[ST_FILE_SIZE + 16];
    R3SYS_File *f;
    R3SYS_Stat st;
    size_t n;
    uint64_t t0;
    static const int a_lChunks[] = {1, 7, 1000, 4096, 65535, 65536, 70000, 3};

    for (int64_t i = 0; i < ST_FILE_SIZE; i++)
        a_ucData[i] = st_ucPattern(i);
    snprintf(szPath, sizeof szPath, "%s%cdonnees.bin", szDir, R3SYS_PathSeparator());

    /* écriture en trois morceaux | EN: writing in three pieces */
    f = R3SYS_FileOpen(szPath, "wb");
    CHECK(f != NULL, "ouverture en écriture de %s", szPath);
    if (f == NULL)
        return;
    n = R3SYS_FileWrite(f, a_ucData, 10);
    n += R3SYS_FileWrite(f, a_ucData + 10, 100000);
    n += R3SYS_FileWrite(f, a_ucData + 100010, ST_FILE_SIZE - 100010);
    CHECK(n == ST_FILE_SIZE, "écrit %zu octets", n);
    CHECK(R3SYS_FileTell(f) == ST_FILE_SIZE, "Tell après écriture : %lld", (long long)R3SYS_FileTell(f));
    CHECK(R3SYS_FileFlush(f) == 0, "Flush");
    CHECK(R3SYS_FileClose(f) == 0, "Close");
    R3SYS_PathStat(szPath, &st);
    CHECK(st.bExists && !st.bIsDir && st.llSize == ST_FILE_SIZE, "stat : %d %d %lld", st.bExists, st.bIsDir,
          (long long)st.llSize);

    /* relecture par morceaux de tailles variées | EN: rereading by pieces of various sizes */
    f = R3SYS_FileOpen(szPath, "rb");
    CHECK(f != NULL, "ouverture en lecture");
    if (f == NULL)
        return;
    t0 = R3SYS_TimeMonotonicUs();
    {
        int64_t llAt = 0;
        int k = 0, bOk = 1;
        while (llAt < ST_FILE_SIZE) {
            size_t ulWant = (size_t)a_lChunks[k++ % (int)(sizeof a_lChunks / sizeof a_lChunks[0])];
            size_t ulGot = R3SYS_FileRead(f, a_ucRead, ulWant);
            size_t ulExpect = (size_t)(ST_FILE_SIZE - llAt) < ulWant ? (size_t)(ST_FILE_SIZE - llAt) : ulWant;
            if (ulGot != ulExpect || !st_bSame(a_ucRead, llAt, ulGot)) {
                bOk = 0;
                st_vLog("  lecture à %lld de %zu : %zu octets\n", (long long)llAt, ulWant, ulGot);
                break;
            }
            llAt += (int64_t)ulGot;
        }
        CHECK(bOk, "lecture par morceaux");
        CHECK(R3SYS_FileEof(f), "fin de fichier après la dernière lecture courte");
    }
    st_vLog("fichiers : relecture de %d octets par morceaux en %.2f ms\n", ST_FILE_SIZE,
            (R3SYS_TimeMonotonicUs() - t0) / 1000.0);
    /* déplacements | EN: seeks */
    CHECK(R3SYS_FileSeek(f, 0, 2) == 0 && R3SYS_FileTell(f) == ST_FILE_SIZE, "Seek fin : %lld",
          (long long)R3SYS_FileTell(f));
    CHECK(R3SYS_FileRead(f, a_ucRead, 1) == 0 && R3SYS_FileEof(f), "lecture à la fin");
    CHECK(R3SYS_FileSeek(f, 123457, 0) == 0 && !R3SYS_FileEof(f), "Seek début efface la fin de fichier");
    n = R3SYS_FileRead(f, a_ucRead, 5000);
    CHECK(n == 5000 && st_bSame(a_ucRead, 123457, n), "lecture après Seek début");
    CHECK(R3SYS_FileSeek(f, -10000, 1) == 0 && R3SYS_FileTell(f) == 123457 + 5000 - 10000, "Seek courant : %lld",
          (long long)R3SYS_FileTell(f));
    n = R3SYS_FileRead(f, a_ucRead, 20);
    CHECK(n == 20 && st_bSame(a_ucRead, 123457 + 5000 - 10000, n), "lecture après Seek arrière");
    CHECK(R3SYS_FileSeek(f, -7, 2) == 0, "Seek -7 depuis la fin");
    n = R3SYS_FileRead(f, a_ucRead, 100);
    CHECK(n == 7 && st_bSame(a_ucRead, ST_FILE_SIZE - 7, n) && R3SYS_FileEof(f), "lecture des 7 derniers : %zu", n);
    CHECK(R3SYS_FileSeek(f, -1, 0) != 0, "Seek avant le début refusé");
    CHECK(R3SYS_FileSeek(f, 0, 0) == 0, "Seek 0");
    n = R3SYS_FileRead(f, a_ucRead, ST_FILE_SIZE + 16);
    CHECK(n == ST_FILE_SIZE && st_bSame(a_ucRead, 0, n), "lecture d'un bloc : %zu", n);
    {
        int64_t llTime = R3SYS_FileModTime(f);
        R3SYS_DateTime d;
        R3SYS_LocalTime(&d);
        /* année de la date du fichier, à un an près de l'heure locale
         * EN: year of the file date, within one year of the local time */
        CHECK(llTime > 0 && (int)(1970 + llTime / 31556952) >= d.uwYear - 1 && (int)(1970 + llTime / 31556952) <= d.uwYear,
              "date du fichier %lld", (long long)llTime);
    }
    R3SYS_FileClose(f);

    /* r+b : écrasement au milieu, puis relecture dans le même flux
     * EN: r+b: overwrite in the middle, then reread in the same stream */
    f = R3SYS_FileOpen(szPath, "r+b");
    CHECK(f != NULL, "ouverture r+b");
    if (f != NULL) {
        static const unsigned char a_ucNew[4] = {0xDE, 0xAD, 0xBE, 0xEF};
        n = R3SYS_FileRead(f, a_ucRead, 64);   /* remplit le tampon de lecture | EN: fills the read buffer */
        CHECK(R3SYS_FileSeek(f, 32, 0) == 0 && R3SYS_FileWrite(f, a_ucNew, 4) == 4, "écriture r+b");
        CHECK(R3SYS_FileTell(f) == 36, "Tell après écriture r+b : %lld", (long long)R3SYS_FileTell(f));
        R3SYS_FileSeek(f, 30, 0);
        n = R3SYS_FileRead(f, a_ucRead, 8);
        CHECK(n == 8 && a_ucRead[2] == 0xDE && a_ucRead[5] == 0xEF && st_bSame(a_ucRead, 30, 2) &&
                  st_bSame(a_ucRead + 6, 36, 2),
              "relecture après écriture r+b");
        R3SYS_FileClose(f);
    }
    /* ajout | EN: appending */
    f = R3SYS_FileOpen(szPath, "ab");
    CHECK(f != NULL, "ouverture ab");
    if (f != NULL) {
        CHECK(R3SYS_FileWrite(f, "fin", 3) == 3, "écriture ab");
        CHECK(R3SYS_FileTell(f) == ST_FILE_SIZE + 3, "Tell après ajout : %lld", (long long)R3SYS_FileTell(f));
        R3SYS_FileClose(f);
    }
    R3SYS_PathStat(szPath, &st);
    CHECK(st.llSize == ST_FILE_SIZE + 3, "taille après ajout : %lld", (long long)st.llSize);
    /* ouverture d'un fichier absent | EN: opening a missing file */
    snprintf(szPath2, sizeof szPath2, "%s%cabsent.bin", szDir, R3SYS_PathSeparator());
    CHECK(R3SYS_FileOpen(szPath2, "rb") == NULL, "ouverture d'un fichier absent");

    /* fichier virtuel : [100..50099] du fichier, 3 octets en mémoire, [200000..fin)
     * EN: virtual file: [100..50099] of the file, 3 bytes in memory, [200000..end) */
    {
        static const unsigned char a_ucMem[3] = {1, 2, 3};
        R3SYS_FilePart a_stParts[3];
        int64_t llTail = ST_FILE_SIZE - 200000, llVirtual = 50000 + 3 + llTail;
        memset(a_stParts, 0, sizeof a_stParts);
        a_stParts[0].szHostPath = szPath;
        a_stParts[0].llOffset = 100;
        a_stParts[0].llSize = 50000;
        a_stParts[1].p_vData = a_ucMem;
        a_stParts[1].llSize = 3;
        a_stParts[2].szHostPath = szPath;
        a_stParts[2].llOffset = 200000;
        a_stParts[2].llSize = llTail;
        f = R3SYS_FileOpenParts(a_stParts, 3);
        CHECK(f != NULL, "FileOpenParts");
        if (f != NULL) {
            int64_t llAt = 0;
            int k = 0, bOk = 1;
            while (llAt < llVirtual) {
                size_t ulWant = (size_t)a_lChunks[k++ % (int)(sizeof a_lChunks / sizeof a_lChunks[0])], i;
                size_t ulGot = R3SYS_FileRead(f, a_ucRead, ulWant);
                size_t ulExpect = (size_t)(llVirtual - llAt) < ulWant ? (size_t)(llVirtual - llAt) : ulWant;
                if (ulGot != ulExpect)
                    bOk = 0;
                for (i = 0; bOk && i < ulGot; i++) {
                    int64_t v = llAt + (int64_t)i;
                    unsigned char c = v < 50000 ? st_ucPattern(100 + v)
                                    : v < 50003 ? a_ucMem[v - 50000]
                                                : st_ucPattern(200000 + v - 50003);
                    if (a_ucRead[i] != c)
                        bOk = 0;
                }
                if (!bOk) {
                    st_vLog("  virtuel : lecture à %lld de %zu : %zu octets\n", (long long)llAt, ulWant, ulGot);
                    break;
                }
                llAt += (int64_t)ulGot;
            }
            CHECK(bOk, "lecture du fichier virtuel par morceaux");
            CHECK(R3SYS_FileSeek(f, 0, 2) == 0 && R3SYS_FileTell(f) == llVirtual, "taille du fichier virtuel %lld",
                  (long long)R3SYS_FileTell(f));
            CHECK(R3SYS_FileSeek(f, 49999, 0) == 0 && R3SYS_FileRead(f, a_ucRead, 5) == 5 &&
                      a_ucRead[0] == st_ucPattern(100 + 49999) && a_ucRead[1] == 1 && a_ucRead[3] == 3 &&
                      a_ucRead[4] == st_ucPattern(200000),
                  "lecture à cheval sur les morceaux");
            CHECK(R3SYS_FileWrite(f, "x", 1) == 0, "fichier virtuel en lecture seule");
            CHECK(R3SYS_FileModTime(f) > 0, "date du fichier virtuel");
            R3SYS_FileClose(f);
        }
        a_stParts[0].szHostPath = szPath2;   /* absent */
        CHECK(R3SYS_FileOpenParts(a_stParts, 3) == NULL, "FileOpenParts avec un fichier absent");
    }
    CHECK(R3SYS_PathRemove(szPath) == 0, "suppression du fichier");
    R3SYS_PathStat(szPath, &st);
    CHECK(!st.bExists, "fichier supprimé encore là");
}

/* ---- répertoires ---- | EN: ---- directories ---- */
static void st_vDirs(const char *szDir)
{
    char szSub[600], szFile[600];
    R3SYS_Dir *d;
    R3SYS_Stat st;
    const char *szName;
    int bSeenSub = 0, bSeenFile = 0, lOthers = 0, bIsDir;
    snprintf(szSub, sizeof szSub, "%s%csous", szDir, R3SYS_PathSeparator());
    snprintf(szFile, sizeof szFile, "%s%cfichier.txt", szDir, R3SYS_PathSeparator());
    CHECK(R3SYS_PathMakeDir(szSub) == 0, "MakeDir");
    CHECK(R3SYS_PathMakeDir(szSub) == 0, "MakeDir d'un dossier déjà là");
    {
        R3SYS_File *f = R3SYS_FileOpen(szFile, "wb");
        CHECK(f != NULL, "création de %s", szFile);
        if (f) {
            R3SYS_FileWrite(f, "abc", 3);
            R3SYS_FileClose(f);
        }
    }
    CHECK(R3SYS_PathMakeDir(szFile) != 0, "MakeDir sur un fichier refusé");
    R3SYS_PathStat(szSub, &st);
    CHECK(st.bExists && st.bIsDir, "stat du dossier : %d %d", st.bExists, st.bIsDir);
    d = R3SYS_DirOpen(szDir);
    CHECK(d != NULL, "DirOpen");
    if (d != NULL) {
        while ((szName = R3SYS_DirNext(d, &bIsDir)) != NULL) {
            if (strcmp(szName, "sous") == 0)
                bSeenSub = bIsDir ? 1 : -1;
            else if (strcmp(szName, "fichier.txt") == 0)
                bSeenFile = bIsDir ? -1 : 1;
            else
                lOthers++;
        }
        R3SYS_DirClose(d);
    }
    CHECK(bSeenSub == 1 && bSeenFile == 1 && lOthers == 0, "énumération : dossier %d, fichier %d, autres %d", bSeenSub,
          bSeenFile, lOthers);
    CHECK(R3SYS_DirOpen(szFile) == NULL || 1, "DirOpen sur un fichier");   /* non spécifié, seulement sans plantage
                                                                            * EN: unspecified, only without crashing */
    CHECK(R3SYS_PathRemove(szFile) == 0, "suppression du fichier");
    CHECK(R3SYS_PathRemove(szSub) == 0, "suppression du dossier vide");
    R3SYS_PathStat(szSub, &st);
    CHECK(!st.bExists, "dossier supprimé encore là");
}

static int st_lRun(void)
{
    char szDir[400];
    R3SYS_Stat st;
    uint64_t ullFoot, ullHeap;
    st_vLog("couche système : données %s, utilisateur %s, temporaires %s\n", R3SYS_DataDir(), R3SYS_UserDir(),
            R3SYS_TempDir());
    R3SYS_PathStat(R3SYS_UserDir(), &st);
    CHECK(st.bExists && st.bIsDir, "dossier utilisateur créé");
    snprintf(szDir, sizeof szDir, "%s%cr3systest", R3SYS_TempDir(), R3SYS_PathSeparator());
    CHECK(R3SYS_PathMakeDir(szDir) == 0, "dossier de travail %s", szDir);
    st_vTime();
    st_vThreads();
    st_vFiles(szDir);
    st_vDirs(szDir);
    CHECK(R3SYS_PathRemove(szDir) == 0, "suppression du dossier de travail");
    R3SYS_ProcessMemory(&ullFoot, &ullHeap);
    CHECK(ullHeap > 0, "tas en usage");
    st_vLog("mémoire : empreinte %.1f Mo, tas en usage %.1f Mo\n", ullFoot / 1048576.0, ullHeap / 1048576.0);
    st_vLog("TERMINÉ : %d vérifications, %d échec(s)\n", g_lChecks, g_lFailures);
    return g_lFailures != 0;
}

#ifdef __vita__
int main(void)
{
    int r;
    sceIoMkdir("ux0:data/r3", 0777);
    g_p_stLog = fopen("ux0:data/r3/systest.log", "w");
    if (g_p_stLog == NULL)
        sceKernelExitProcess(1);
    r = st_lRun();
    fclose(g_p_stLog);
    sceKernelExitProcess(r);
    return r;
}
#else
int main(void)
{
    g_p_stLog = stdout;
    return st_lRun();
}
#endif
