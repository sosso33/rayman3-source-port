/*
 * port/r3_prof.c — profileur intégré (port/r3_prof.h).
 *
 * Temps : horloge monotone (R3SYS_TimeMonotonicUs) ; chaque zone cumule, sur l'image en cours, le temps passé entre
 * son entrée et sa sortie de plus haut niveau. Mémoire : toutes les 30 images, empreinte physique et tas de la
 * bibliothèque C (R3SYS_ProcessMemory), blocs du jeu (GlobalAlloc, suivis ici), images et tampons du GPU
 * (R3REN_GetStats) ; pointes de l'empreinte et du tas relevées toutes les 5 ms par un fil. Fichiers : voir l'en-tête.
 *
 * EN: port/r3_prof.c — built-in profiler (port/r3_prof.h).
 *
 * Time: monotonic clock (R3SYS_TimeMonotonicUs); each zone accumulates, over the current frame, the time spent
 * between its outermost entry and exit. Memory: every 30 frames, physical footprint and C library heap
 * (R3SYS_ProcessMemory), game blocks (GlobalAlloc, tracked here), GPU images and buffers (R3REN_GetStats);
 * footprint and heap peaks sampled every 5 ms by a thread. Files: see the header.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "r3_prof.h"
#include "render/r3_render.h"
#include "sys/r3_sys.h"

static const char *const r3p_a_szZone[R3PROF_C_lNbZones] = {
    "moteur", "ia", "mecanique", "echange", "sync_jeu", "presentation", "limiteur", "affichage", "dessins",
    "textures", "pipelines", "entrees", "sommeil_jeu", "attente_passive", "fichiers", "profileur", "monde", "listes",
    "particules", "fixe", "statique", "dynamique", "objets", "lumieres", "elements", "clip", "ombres", "personnages", "ombres_simples", "fausses", "hierarchie",
    "deformations", "modules", "skinning", "normales", "morphing", "sommets",
    "son", "hier_dyn", "acteurs", "animation", "cameras", "ordres", "son_acteurs", "son_dorsal", "son_verrou"};
static const unsigned char r3p_a_bTop[R3PROF_C_lNbZones] = {
    [R3PROF_MOTEUR] = 1, [R3PROF_ECHANGE] = 1, [R3PROF_AFFICHAGE] = 1, [R3PROF_ENTREES] = 1,
    [R3PROF_SOMMEIL_JEU] = 1, [R3PROF_PROFILEUR] = 1};

#define R3P_C_lMemEvery 30          /* images entre deux échantillons de mémoire
                                     * EN: frames between two memory samples */
#define R3P_C_lSummaryEvery 600     /* images entre deux bilans | EN: frames between two summaries */
#define R3P_C_lSlowest 20           /* images les plus lentes gardées pour le bilan
                                     * EN: slowest frames kept for the summary */

typedef struct r3p_tdstMem {
    uint64_t ullFootprint, ullHeap, ullBlocks, ullGpuImages, ullGpuBuffers;
} r3p_tdstMem;

typedef struct r3p_tdstSlow {
    uint32_t ulFrame;
    float fFrameMs, a_fZoneMs[R3PROF_C_lNbZones];
} r3p_tdstSlow;

static int r3p_iOn = -1;
static _Thread_local int r3p_bMainThread;
static int r3p_bMainKnown;
static FILE *r3p_p_stCsv;
static char r3p_szSummary[1024];
static uint64_t r3p_a_ullStart[R3PROF_C_lNbZones];
static int r3p_a_iDepth[R3PROF_C_lNbZones];
static uint64_t r3p_a_ullAccum[R3PROF_C_lNbZones];
/* Temps propre : temps d'une zone hors des zones ouvertes pendant elle (pile des zones ouvertes du fil principal)
 * EN: Self time: time of a zone outside the zones opened during it (stack of the main thread's open zones) */
static uint64_t r3p_a_ullSelfRun[R3PROF_C_lNbZones], r3p_ullSelfMark;
static int r3p_a_iOpen[32], r3p_iNbOpen;
static int r3p_bDetail = -1;
static uint64_t r3p_ullFrameStart, r3p_ullRunStart;
static uint32_t r3p_ulFrames;
static float *r3p_a_fFrameMs, *r3p_a_fZoneMs[R3PROF_C_lNbZones];   /* une valeur par image | EN: one value per frame */
static uint32_t r3p_ulCapacity;
static r3p_tdstSlow r3p_a_stSlow[R3P_C_lSlowest];
static uint32_t r3p_ulNbSlow;
static r3p_tdstMem r3p_stMem, r3p_stPeak;
static uint32_t r3p_ulPeakFrame;

/* ---- Blocs du jeu (GlobalAlloc) : table ouverte adresse → taille ----
 * EN: ---- Game blocks (GlobalAlloc): open table address → size ---- */
#define R3P_C_lTrack 65536
static void *r3p_a_pvTrack[R3P_C_lTrack];
static size_t r3p_a_ulTrack[R3P_C_lTrack];
static uint64_t r3p_ullBlocks;

static uint32_t r3p_ulHash(void *p) { return (uint32_t)(((uintptr_t)p >> 4) * 2654435761u) & (R3P_C_lTrack - 1); }

void R3PROF_TrackAlloc(void *p_vBlock, size_t ulBytes)
{
    if (!R3PROF_bOn() || p_vBlock == NULL)
        return;
    for (uint32_t i = 0, h = r3p_ulHash(p_vBlock); i < R3P_C_lTrack; i++, h = (h + 1) & (R3P_C_lTrack - 1))
        if (r3p_a_pvTrack[h] == NULL || r3p_a_pvTrack[h] == (void *)1) {
            r3p_a_pvTrack[h] = p_vBlock;
            r3p_a_ulTrack[h] = ulBytes;
            r3p_ullBlocks += ulBytes;
            return;
        }
}

void R3PROF_TrackFree(void *p_vBlock)
{
    if (!R3PROF_bOn() || p_vBlock == NULL)
        return;
    for (uint32_t i = 0, h = r3p_ulHash(p_vBlock); i < R3P_C_lTrack && r3p_a_pvTrack[h] != NULL;
         i++, h = (h + 1) & (R3P_C_lTrack - 1))
        if (r3p_a_pvTrack[h] == p_vBlock) {
            r3p_ullBlocks -= r3p_a_ulTrack[h];
            r3p_a_pvTrack[h] = (void *)1;   /* place libérée, la chaîne continue
                                             * EN: freed slot, the chain continues */
            return;
        }
}

/* ---- Pointes de mémoire ----
 * Un chargement de niveau tient dans une seule « image » : l'échantillon toutes les 30 images le rate. Un fil relève
 * donc l'empreinte et le tas toutes les 5 ms et garde les maximums (sans verrou : seul ce fil les écrit).
 * EN: ---- Memory peaks ----
 * A level load fits in a single "frame": sampling every 30 frames misses it. A thread therefore reads the
 * footprint and the heap every 5 ms and keeps the maximums (no lock: only this thread writes them). */
static volatile uint64_t r3p_ullMaxFootprint, r3p_ullMaxHeap;

/* Arrêt du fil des pointes à la sortie : il appelait encore mallinfo pendant qu'exit() démontait le processus
 * (PS Vita : arrêt sur accès aux données dans __malloc_update_mallinfo, en quittant le jeu par son menu)
 * EN: Stopping the peak thread at exit: it was still calling mallinfo while exit() was tearing down the process
 * (PS Vita: data abort in __malloc_update_mallinfo, when quitting the game through its menu) */
static volatile int r3p_bPeakStop, r3p_bPeakStopped;

static void r3p_vStopPeakThread(void)
{
    r3p_bPeakStop = 1;
    for (int i = 0; i < 100 && !r3p_bPeakStopped; i++)
        R3SYS_SleepMs(1);
}

static void r3p_vPeakThread(void *p_vUnused)
{
    (void)p_vUnused;
    while (!r3p_bPeakStop) {
        uint64_t ullFootprint, ullHeap;
        R3SYS_ProcessMemory(&ullFootprint, &ullHeap);
        if (ullFootprint > r3p_ullMaxFootprint)
            r3p_ullMaxFootprint = ullFootprint;
        if (ullHeap > r3p_ullMaxHeap)
            r3p_ullMaxHeap = ullHeap;
        R3SYS_SleepMs(5);
    }
    r3p_bPeakStopped = 1;
}

/* ---- Zones ---- */
static void r3p_vWriteSummary(void);

/* Fichier des images (une ligne par image) et nom du bilan (même nom + .txt)
 * EN: Frame file (one line per frame) and name of the summary (same name + .txt) */
static int r3p_bOpenCsv(const char *szPath)
{
    r3p_p_stCsv = fopen(szPath, "w");
    if (r3p_p_stCsv == NULL)
        return 0;
    snprintf(r3p_szSummary, sizeof r3p_szSummary, "%s.txt", szPath);
    fprintf(r3p_p_stCsv, "image,t_s,image_ms");
    for (int z = 0; z < R3PROF_C_lNbZones; z++)
        fprintf(r3p_p_stCsv, ",%s_ms", r3p_a_szZone[z]);
    fprintf(r3p_p_stCsv, ",autre_ms,empreinte_mo,tas_mo,blocs_jeu_mo,gpu_images_mo,gpu_tampons_mo\n");
    return 1;
}

/* Nouvelle mesure (phases du banc d'essai) : bilan de la mesure en cours écrit, compteurs remis à zéro, images et
 * bilan dans szPath (et szPath.txt)
 * EN: New measurement (benchmark phases): summary of the current measurement written, counters reset, frames and
 * summary in szPath (and szPath.txt) */
static void r3p_vRestart(const char *szPath)
{
    if (r3p_iOn <= 0)
        return;
    fflush(r3p_p_stCsv);
    r3p_vWriteSummary();
    fclose(r3p_p_stCsv);
    if (!r3p_bOpenCsv(szPath)) {
        r3p_iOn = 0;
        return;
    }
    r3p_ulFrames = 0;
    r3p_ulNbSlow = 0;
    memset(r3p_a_ullAccum, 0, sizeof r3p_a_ullAccum);
    memset(r3p_a_ullSelfRun, 0, sizeof r3p_a_ullSelfRun);
    r3p_ullRunStart = r3p_ullFrameStart = R3SYS_TimeMonotonicUs();
}

int R3PROF_bOn(void)
{
    if (r3p_iOn < 0) {
        const char *sz = getenv("R3_PROF");
        static char szBench[600];
        r3p_iOn = 0;
#ifndef R3_BUILD_TAG
#define R3_BUILD_TAG "jeu"
#endif
        if ((sz == NULL || *sz == '\0') && getenv("R3_BENCH") != NULL) {   /* banc d'essai : bilan par variante
                                                                            * EN: benchmark: summary per variant */
            snprintf(szBench, sizeof szBench, "%s%cbench_%s.csv", R3SYS_UserDir(), R3SYS_PathSeparator(), R3_BUILD_TAG);
            sz = szBench;
        }
        if (sz != NULL && *sz != '\0') {
            if (!r3p_bOpenCsv(sz))
                fprintf(stderr, "[profileur] %s : ouverture impossible\n", sz);
            else {
                r3p_iOn = 1;
                atexit(r3p_vWriteSummary);
                {
                    R3SYS_Thread *p_stPeak = R3SYS_ThreadCreate(r3p_vPeakThread, NULL, 64 << 10);
                    if (p_stPeak != NULL) {
                        R3SYS_ThreadDetach(p_stPeak);
                        atexit(r3p_vStopPeakThread);   /* inscrit après le bilan : appelé avant lui
                                                        * EN: registered after the summary: called before it */
                    }
                }
                fprintf(stderr, "[profileur] images dans %s, bilan dans %s\n", sz, r3p_szSummary);
            }
        }
    }
    return r3p_iOn;
}

void R3PROF_SetDetail(int bOn) { r3p_bDetail = bOn != 0; }

void R3PROF_Begin(int iZone)
{
    uint64_t t;
    if (r3p_iOn <= 0 || !r3p_bMainThread)
        return;
    if (iZone >= R3PROF_STATIQUE) {
        if (r3p_bDetail < 0)
            r3p_bDetail = getenv("R3_PROF_DETAIL") != NULL && getenv("R3_PROF_DETAIL")[0] == '1';
        if (!r3p_bDetail)
            return;
    }
    if (r3p_a_iDepth[iZone]++ != 0)
        return;
    r3p_a_ullStart[iZone] = t = R3SYS_TimeMonotonicUs();
    if (r3p_iNbOpen > 0)
        r3p_a_ullSelfRun[r3p_a_iOpen[r3p_iNbOpen - 1]] += t - r3p_ullSelfMark;
    if (r3p_iNbOpen < 32)
        r3p_a_iOpen[r3p_iNbOpen++] = iZone;
    r3p_ullSelfMark = t;
}

void R3PROF_End(int iZone)
{
    uint64_t t;
    if (r3p_iOn <= 0 || !r3p_bMainThread || r3p_a_iDepth[iZone] == 0)
        return;
    if (--r3p_a_iDepth[iZone] != 0)
        return;
    t = R3SYS_TimeMonotonicUs();
    r3p_a_ullAccum[iZone] += t - r3p_a_ullStart[iZone];
    if (r3p_iNbOpen > 0 && r3p_a_iOpen[r3p_iNbOpen - 1] == iZone) {
        r3p_a_ullSelfRun[iZone] += t - r3p_ullSelfMark;
        r3p_iNbOpen--;
        r3p_ullSelfMark = t;
    } else                                      /* fermée hors d'ordre : retirée de la pile, sans temps propre
                                                 * EN: closed out of order: removed from the stack, without self time */
        for (int i = r3p_iNbOpen - 1; i >= 0; i--)
            if (r3p_a_iOpen[i] == iZone) {
                memmove(&r3p_a_iOpen[i], &r3p_a_iOpen[i + 1], (size_t)(r3p_iNbOpen - 1 - i) * sizeof(int));
                r3p_iNbOpen--;
                break;
            }
}

static void r3p_vSampleMemory(void)
{
    R3REN_Stats st;
    R3PROF_Begin(R3PROF_PROFILEUR);
    R3SYS_ProcessMemory(&r3p_stMem.ullFootprint, &r3p_stMem.ullHeap);
    R3REN_GetStats(&st);
    r3p_stMem.ullBlocks = r3p_ullBlocks;
    r3p_stMem.ullGpuImages = st.ullImageBytes;
    r3p_stMem.ullGpuBuffers = st.ullBufferBytes;
    if (r3p_stMem.ullFootprint > r3p_stPeak.ullFootprint) {
        r3p_stPeak = r3p_stMem;
        r3p_ulPeakFrame = r3p_ulFrames;
    }
    R3PROF_End(R3PROF_PROFILEUR);
}

void R3PROF_FrameEnd(void)
{
    uint64_t ullNow;
    float fFrame, fTop = 0.0f;
    double dMo = 1.0 / (1024.0 * 1024.0);
    if (!R3PROF_bOn())
        return;
    if (!r3p_bMainKnown) {                     /* premier appel : ce fil est le fil principal
                                                * EN: first call: this thread is the main thread */
        r3p_bMainKnown = 1;
        r3p_bMainThread = 1;
        r3p_ullFrameStart = r3p_ullRunStart = R3SYS_TimeMonotonicUs();
        return;
    }
    if (!r3p_bMainThread)
        return;
    if (r3p_ulFrames % R3P_C_lMemEvery == 0)
        r3p_vSampleMemory();
    ullNow = R3SYS_TimeMonotonicUs();
    fFrame = (float)(ullNow - r3p_ullFrameStart) / 1000.0f;
    if (r3p_ulFrames >= r3p_ulCapacity) {
        r3p_ulCapacity = r3p_ulCapacity ? r3p_ulCapacity * 2 : 4096;
        r3p_a_fFrameMs = realloc(r3p_a_fFrameMs, r3p_ulCapacity * sizeof(float));
        for (int z = 0; z < R3PROF_C_lNbZones; z++)
            r3p_a_fZoneMs[z] = realloc(r3p_a_fZoneMs[z], r3p_ulCapacity * sizeof(float));
    }
    r3p_a_fFrameMs[r3p_ulFrames] = fFrame;
    fprintf(r3p_p_stCsv, "%u,%.3f,%.3f", r3p_ulFrames, (double)(ullNow - r3p_ullRunStart) / 1e6, fFrame);
    for (int z = 0; z < R3PROF_C_lNbZones; z++) {
        float f = (float)r3p_a_ullAccum[z] / 1000.0f;
        r3p_a_fZoneMs[z][r3p_ulFrames] = f;
        if (r3p_a_bTop[z])
            fTop += f;
        fprintf(r3p_p_stCsv, ",%.3f", f);
    }
    fprintf(r3p_p_stCsv, ",%.3f", fFrame - fTop > 0.0f ? fFrame - fTop : 0.0f);
    if (r3p_ulFrames % R3P_C_lMemEvery == 0)
        fprintf(r3p_p_stCsv, ",%.1f,%.1f,%.1f,%.1f,%.1f\n", r3p_stMem.ullFootprint * dMo, r3p_stMem.ullHeap * dMo,
                r3p_stMem.ullBlocks * dMo, r3p_stMem.ullGpuImages * dMo, r3p_stMem.ullGpuBuffers * dMo);
    else
        fprintf(r3p_p_stCsv, ",,,,,\n");

    /* images les plus lentes | EN: slowest frames */
    {
        uint32_t k = r3p_ulNbSlow < R3P_C_lSlowest ? r3p_ulNbSlow++ : R3P_C_lSlowest;
        if (k == R3P_C_lSlowest) {             /* plein : remplace la plus rapide des lentes si celle-ci est pire
                                                * EN: full: replaces the fastest of the slow ones if this one is
                                                * worse */
            uint32_t iMin = 0;
            for (uint32_t i = 1; i < R3P_C_lSlowest; i++)
                if (r3p_a_stSlow[i].fFrameMs < r3p_a_stSlow[iMin].fFrameMs)
                    iMin = i;
            k = fFrame > r3p_a_stSlow[iMin].fFrameMs ? iMin : R3P_C_lSlowest;
        }
        if (k < R3P_C_lSlowest) {
            r3p_a_stSlow[k].ulFrame = r3p_ulFrames;
            r3p_a_stSlow[k].fFrameMs = fFrame;
            for (int z = 0; z < R3PROF_C_lNbZones; z++)
                r3p_a_stSlow[k].a_fZoneMs[z] = r3p_a_fZoneMs[z][r3p_ulFrames];
        }
    }

    memset(r3p_a_ullAccum, 0, sizeof r3p_a_ullAccum);
    r3p_ulFrames++;
    if (r3p_ulFrames % R3P_C_lSummaryEvery == 0) {
        fflush(r3p_p_stCsv);
        r3p_vWriteSummary();
    }
    r3p_ullFrameStart = R3SYS_TimeMonotonicUs();
}

/* ---- Bilan ---- | EN: ---- Summary ---- */
static int r3p_iCmp(const void *a, const void *b)
{
    float x = *(const float *)a, y = *(const float *)b;
    return x < y ? -1 : x > y;
}

static int r3p_iCmpSlow(const void *a, const void *b)
{
    float x = ((const r3p_tdstSlow *)a)->fFrameMs, y = ((const r3p_tdstSlow *)b)->fFrameMs;
    return x > y ? -1 : x < y;
}

static void r3p_vStats(FILE *f, const char *szName, const float *a_fValues, uint32_t n, float *a_fTmp)
{
    double dSum = 0.0;
    if (n == 0)
        return;
    memcpy(a_fTmp, a_fValues, n * sizeof(float));
    qsort(a_fTmp, n, sizeof(float), r3p_iCmp);
    for (uint32_t i = 0; i < n; i++)
        dSum += a_fTmp[i];
    if (a_fTmp[n - 1] <= 0.0f)
        return;                                /* zone jamais traversée | EN: zone never entered */
    fprintf(f, "  %-16s %8.3f %8.3f %8.3f %8.3f %9.2f\n", szName, dSum / n, a_fTmp[n / 2], a_fTmp[(n * 95) / 100],
            a_fTmp[(n * 99) / 100], a_fTmp[n - 1]);
}

void R3GLUE_vMmgReport(FILE *f);             /* port/glue/r3_glue.c : blocs du jeu
                                              * EN: port/glue/r3_glue.c: game blocks */

static void r3p_vWriteSummary(void)
{
    FILE *f;
    float *a_fTmp;
    uint32_t n = r3p_ulFrames, a5_ulHist[5] = {0};
    double dMo = 1.0 / (1024.0 * 1024.0);
    r3p_tdstSlow a_stSlow[R3P_C_lSlowest];
    if (r3p_iOn <= 0 || n == 0 || (f = fopen(r3p_szSummary, "w")) == NULL)
        return;
    a_fTmp = malloc(n * sizeof(float));
    fprintf(f, "Profileur du portage : %u images en %.1f s (%.1f images/s en moyenne)\n\n", n,
            (double)(R3SYS_TimeMonotonicUs() - r3p_ullRunStart) / 1e6,
            n / ((double)(R3SYS_TimeMonotonicUs() - r3p_ullRunStart) / 1e6));
    fprintf(f, "Temps par image, en ms (zones en retrait : incluses dans celle du dessus)\n");
    fprintf(f, "  %-16s %8s %8s %8s %8s %9s\n", "zone", "moyenne", "médiane", "95 %", "99 %", "maximum");
    r3p_vStats(f, "IMAGE", r3p_a_fFrameMs, n, a_fTmp);
    for (int z = 0; z < R3PROF_C_lNbZones; z++) {
        char sz[32];
        snprintf(sz, sizeof sz, "%s%s", r3p_a_bTop[z] ? "" : "  ", r3p_a_szZone[z]);
        r3p_vStats(f, sz, r3p_a_fZoneMs[z], n, a_fTmp);
    }
    for (uint32_t i = 0; i < n; i++) {
        float t = r3p_a_fFrameMs[i];
        a5_ulHist[t < 17.5f ? 0 : t < 20.0f ? 1 : t < 25.0f ? 2 : t < 34.0f ? 3 : 4]++;
    }
    fprintf(f, "\nRépartition des images : < 17,5 ms %u ; 17,5 à 20 ms %u ; 20 à 25 ms %u ; 25 à 34 ms %u ; ≥ 34 ms %u\n",
            a5_ulHist[0], a5_ulHist[1], a5_ulHist[2], a5_ulHist[3], a5_ulHist[4]);

    fprintf(f, "\nTemps propre par image, en ms (moyenne ; hors zones ouvertes pendant la zone)\n");
    for (int z = 0; z < R3PROF_C_lNbZones; z++)
        if (r3p_a_ullSelfRun[z] != 0)
            fprintf(f, "  %-16s %8.3f\n", r3p_a_szZone[z], (double)r3p_a_ullSelfRun[z] / 1000.0 / n);

    memcpy(a_stSlow, r3p_a_stSlow, sizeof a_stSlow);
    qsort(a_stSlow, r3p_ulNbSlow, sizeof a_stSlow[0], r3p_iCmpSlow);
    fprintf(f, "\nImages les plus lentes (ms ; zones non nulles)\n");
    for (uint32_t i = 0; i < r3p_ulNbSlow; i++) {
        fprintf(f, "  image %6u : %8.2f :", a_stSlow[i].ulFrame, a_stSlow[i].fFrameMs);
        for (int z = 0; z < R3PROF_C_lNbZones; z++)
            if (a_stSlow[i].a_fZoneMs[z] >= 0.05f)
                fprintf(f, " %s %.2f", r3p_a_szZone[z], a_stSlow[i].a_fZoneMs[z]);
        fprintf(f, "\n");
    }

    fprintf(f, "\nMémoire (Mo), échantillonnée toutes les %d images ; « au pic » : répartition au moment de la plus\n"
               "haute empreinte\n", R3P_C_lMemEvery);
    fprintf(f, "  %-22s %10s %10s\n", "", "actuelle", "au pic");
    fprintf(f, "  %-22s %10.1f %10.1f   (image %u)\n", "empreinte du processus", r3p_stMem.ullFootprint * dMo,
            r3p_stPeak.ullFootprint * dMo, r3p_ulPeakFrame);
    fprintf(f, "  %-22s %10.1f %10.1f\n", "tas de la bibl. C", r3p_stMem.ullHeap * dMo, r3p_stPeak.ullHeap * dMo);
    fprintf(f, "  %-22s %10.1f   (relevé toutes les 5 ms, chargements compris)\n", "  tas au plus haut",
            r3p_ullMaxHeap * dMo);
    fprintf(f, "  %-22s %10.1f   (idem)\n", "  empreinte au plus haut", r3p_ullMaxFootprint * dMo);
    fprintf(f, "  %-22s %10.1f %10.1f\n", "  dont blocs du jeu", r3p_stMem.ullBlocks * dMo, r3p_stPeak.ullBlocks * dMo);
    fprintf(f, "  %-22s %10.1f %10.1f\n", "images du GPU", r3p_stMem.ullGpuImages * dMo, r3p_stPeak.ullGpuImages * dMo);
    fprintf(f, "  %-22s %10.1f %10.1f\n", "tampons du GPU", r3p_stMem.ullGpuBuffers * dMo, r3p_stPeak.ullGpuBuffers * dMo);
    fprintf(f, "  %-22s %10.1f %10.1f\n", "reste (code, pilotes…)",
            (double)(int64_t)(r3p_stMem.ullFootprint - r3p_stMem.ullHeap - r3p_stMem.ullGpuImages -
                              r3p_stMem.ullGpuBuffers) * dMo,
            (double)(int64_t)(r3p_stPeak.ullFootprint - r3p_stPeak.ullHeap - r3p_stPeak.ullGpuImages -
                              r3p_stPeak.ullGpuBuffers) * dMo);
    R3GLUE_vMmgReport(f);
    free(a_fTmp);
    fclose(f);
}

/* Banc d'essai (R3_BENCH=N) : le jeu quitte après N images ; le bilan du profileur (bench_<variante>.csv.txt dans le
 * dossier de l'utilisateur, sans R3_PROF) est écrit à la sortie.
 * Phases (R3_BENCH_PHASES=direct,mt…) : après R3_BENCH_WARMUP images (600 par défaut : chargement), chaque phase dure
 * N images, avec sa configuration et son bilan (bench_<variante>_<phase>.csv.txt) ; le jeu quitte après la dernière.
 * Phases connues, réglages joints par « + » (ex. mt+pin) : direct ou mt (appels de rendu directs ou fil de rendu,
 * r3_render_mt.c), pin ou nopin (cœurs fixés ou non), skip ou noskip (état de rendu identique non renvoyé ou toujours,
 * glue/d3d8.c), detail ou nodetail (zones détaillées du parcours du monde, R3_PROF_DETAIL). Un réglage absent garde sa valeur courante.
 *
 * EN: Benchmark (R3_BENCH=N): the game quits after N frames; the profiler summary (bench_<variante>.csv.txt in the
 * user directory, without R3_PROF) is written at exit.
 * Phases (R3_BENCH_PHASES=direct,mt…): after R3_BENCH_WARMUP frames (600 by default: loading), each phase lasts
 * N frames, with its configuration and its summary (bench_<variante>_<phase>.csv.txt); the game quits after the
 * last one. Known phases, settings joined by "+" (e.g. mt+pin): direct or mt (direct render calls or render
 * thread, r3_render_mt.c), pin or nopin (cores pinned or not), skip or noskip (identical render state not resent
 * or always, glue/d3d8.c), detail or nodetail (detailed zones of the world walk, R3_PROF_DETAIL). A setting not
 * given keeps its current value. */
void (*R3PROF_p_fnSetRenderMT)(int bEnabled);   /* renseigné par le fil de rendu (r3_render_mt.c), s'il existe
                                                 * EN: filled in by the render thread (r3_render_mt.c), if it exists */
void (*R3PROF_p_fnSetRenderPin)(int bPin);
void (*R3PROF_p_fnSetSoundBlock)(int lFrames);   /* dorsal SDL3 : images mixées par prise du verrou
                                                  * EN: SDL3 backend: frames mixed per lock acquisition */
extern int R3GLUE_bSkipSameState;               /* port/glue/d3d8.c */

static void r3p_vApplyPhase(const char *szPhase)
{
    while (*szPhase != '\0') {
        size_t n = strcspn(szPhase, "+");
        if (n == 2 && strncmp(szPhase, "mt", n) == 0 && R3PROF_p_fnSetRenderMT != NULL)
            R3PROF_p_fnSetRenderMT(1);
        else if (n == 6 && strncmp(szPhase, "direct", n) == 0 && R3PROF_p_fnSetRenderMT != NULL)
            R3PROF_p_fnSetRenderMT(0);
        else if (n == 3 && strncmp(szPhase, "pin", n) == 0 && R3PROF_p_fnSetRenderPin != NULL)
            R3PROF_p_fnSetRenderPin(1);
        else if (n == 5 && strncmp(szPhase, "nopin", n) == 0 && R3PROF_p_fnSetRenderPin != NULL)
            R3PROF_p_fnSetRenderPin(0);
        else if (n == 6 && strncmp(szPhase, "detail", n) == 0)
            R3PROF_SetDetail(1);
        else if (n == 8 && strncmp(szPhase, "nodetail", n) == 0)
            R3PROF_SetDetail(0);
        else if (n == 4 && strncmp(szPhase, "skip", n) == 0)
            R3GLUE_bSkipSameState = 1;
        else if (n == 6 && strncmp(szPhase, "noskip", n) == 0)
            R3GLUE_bSkipSameState = 0;
        else if (n > 4 && n < 9 && strncmp(szPhase, "bloc", 4) == 0 && R3PROF_p_fnSetSoundBlock != NULL)
            R3PROF_p_fnSetSoundBlock(atoi(szPhase + 4));      /* bloc128 : mixage par 128 images
                                                               * EN: bloc128: mixing by 128 frames */
        else if (n > 0)
            fprintf(stderr, "[banc] réglage inconnu : %.*s\n", (int)n, szPhase);
        szPhase += n;
        if (*szPhase == '+')
            szPhase++;
    }
}

void R3PROF_vBenchFrame(unsigned long ulFrame)
{
    static long lBench = -2, lWarmup;
    static char a8_32_szPhase[8][32];
    static int iNbPhases, iPhase = -1;
    if (lBench == -2) {
        const char *s = getenv("R3_BENCH_PHASES");
        lBench = getenv("R3_BENCH") != NULL ? atol(getenv("R3_BENCH")) : -1;
        lWarmup = getenv("R3_BENCH_WARMUP") != NULL ? atol(getenv("R3_BENCH_WARMUP")) : 600;
        while (s != NULL && *s != '\0' && iNbPhases < 8) {
            size_t n = strcspn(s, ",");
            snprintf(a8_32_szPhase[iNbPhases], sizeof a8_32_szPhase[0], "%.*s", (int)(n < 31 ? n : 31), s);
            if (n > 0)
                iNbPhases++;
            s += n;
            if (*s == ',')
                s++;
        }
    }
    if (lBench <= 0)
        return;
    if (iNbPhases > 0) {
        long lAt = (long)ulFrame - lWarmup;
        int iWanted = lAt < 0 ? -1 : (int)(lAt / lBench);
        if (iWanted != iPhase && iWanted >= 0) {
            if (iWanted >= iNbPhases) {
                printf("[banc] %d phases : fin\n", iNbPhases);
                fflush(stdout);
                exit(0);
            }
            {
                char szPath[700];
                snprintf(szPath, sizeof szPath, "%s%cbench_%s_%s.csv", R3SYS_UserDir(), R3SYS_PathSeparator(),
                         R3_BUILD_TAG, a8_32_szPhase[iWanted]);
                r3p_vApplyPhase(a8_32_szPhase[iWanted]);
                r3p_vRestart(szPath);
                printf("[banc] phase %s, image %lu\n", a8_32_szPhase[iWanted], ulFrame);
                fflush(stdout);
            }
            iPhase = iWanted;
        }
        return;
    }
    if (ulFrame >= (unsigned long)lBench) {
        printf("[banc] %lu images : fin\n", ulFrame);
        fflush(stdout);
        exit(0);
    }
}
