/*
 * port/sys/r3_sys.h — couche système du portage : fils, verrous, conditions, attente et temps.
 *
 * Le reste du portage (émulation Win32 de port/, rendu, son…) n'appelle JAMAIS pthreads ni l'API de fils d'une
 * plate-forme : seulement cette interface. Chaque plate-forme fournit un dorsal (port/sys/<plate-forme>/) :
 *   posix/  : macOS, Linux, BSD (pthreads, clock_gettime) ;
 *   vita/   : PS Vita (SceThreadMgr, LwMutex, LwCond, sceIo) ;
 *   à venir : Windows, et les autres consoles dont la création de fils passe par une API propriétaire
 *             (Windows : CreateThread, SRWLock… ; Switch : nn::os).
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
/* Cœur préféré (0, 1, 2…) d'un fil (avant R3SYS_ThreadDetach) ou du fil appelant ; sans effet là où le système ne le
 * permet pas (macOS). PS Vita : le jeu sur le cœur 0, le fil de rendu sur le 1 (port/render/common/r3_render_mt.c). */
void R3SYS_ThreadSetCore(R3SYS_Thread *p_stThread, int iCore);
void R3SYS_ThreadSetCurrentCore(int iCore);

/* Pile minimale des fils du jeu : GLI_vSendEITToSpriteGenerator garde 426 Ko sur la pile, comme l'original.
 * PS Vita : 1 Mo, la mémoire de la console est comptée (le fil principal reçoit la sienne par
 * sceUserMainThreadStackSize, voir l'hôte Vita). */
#if defined(__vita__)
#define R3SYS_C_ulMinThreadStack (1u << 20)
#else
#define R3SYS_C_ulMinThreadStack (8u << 20)
#endif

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
void R3SYS_SleepUs(uint32_t ulUs);              /* attente courte, en microsecondes */
uint64_t R3SYS_TimeMonotonicUs(void);           /* horloge monotone, microsecondes */

typedef struct R3SYS_DateTime {
    uint16_t uwYear, uwMonth, uwDayOfWeek, uwDay, uwHour, uwMinute, uwSecond, uwMilliseconds;
} R3SYS_DateTime;
void R3SYS_LocalTime(R3SYS_DateTime *p_stDateTime);

/* ---- Fichiers (chemins de l'HÔTE, déjà traduits par port/r3_path.c) ----
 * Les fichiers ouverts sont des flux opaques ; R3SYS_FileOpen prend un mode à la fopen (« rb », « wb », « r+b »…). */
typedef struct R3SYS_File R3SYS_File;
R3SYS_File *R3SYS_FileOpen(const char *szHostPath, const char *szMode);
int R3SYS_FileClose(R3SYS_File *p_stFile);
size_t R3SYS_FileRead(R3SYS_File *p_stFile, void *p_vDst, size_t ulBytes);
size_t R3SYS_FileWrite(R3SYS_File *p_stFile, const void *p_vSrc, size_t ulBytes);
int R3SYS_FileSeek(R3SYS_File *p_stFile, int64_t llOffset, int iOrigin);   /* 0 début, 1 courant, 2 fin ; 0 si réussi */
int64_t R3SYS_FileTell(R3SYS_File *p_stFile);
int R3SYS_FileEof(R3SYS_File *p_stFile);
int R3SYS_FileFlush(R3SYS_File *p_stFile);
void *R3SYS_FileNative(R3SYS_File *p_stFile);  /* FILE* de l'hôte si le dorsal en a un (libpng, libjpeg), sinon NULL */
int64_t R3SYS_FileModTime(R3SYS_File *p_stFile);   /* date de modification (secondes depuis 1970), -1 si inconnue */

/* Cadence du fil appelant (le fil principal du jeu) : réveils à l'heure pour une boucle d'images de période
 * ulPeriodUs. macOS : politique « temps réel » (THREAD_TIME_CONSTRAINT_POLICY) ; sans elle, un sommeil de 14 ms y dure
 * ~2 ms de plus, ce qui faisait 54 images/s au lieu de 60 (mesuré le 2026-12-13). Ailleurs : rien. 1 si appliquée. */
int R3SYS_ThreadSetFramePacing(uint32_t ulPeriodUs);

/* Mémoire du processus (profileur, port/r3_prof.c) : empreinte physique (ce que montre le Moniteur d'activité de macOS,
 * mémoire du GPU attribuée au processus comprise ; ailleurs, la mémoire résidente) et octets en usage dans le tas de la
 * bibliothèque C ; 0 si inconnu. */
void R3SYS_ProcessMemory(uint64_t *p_ullFootprint, uint64_t *p_ullHeapInUse);

/* Fichier virtuel en lecture seule, fait de morceaux mis bout à bout : des octets en mémoire (szHostPath NULL :
 * p_vData, llSize octets, copiés par l'appel) ou une plage d'un fichier de l'hôte (llOffset, llSize). Il se lit, se
 * déplace et se ferme comme un autre ; R3SYS_FileNative rend NULL. Sert aux archives découpées des données PC
 * (port/r3_cnt.c). NULL si un fichier ne s'ouvre pas. */
typedef struct R3SYS_FilePart {
    const char *szHostPath;
    const void *p_vData;
    int64_t llOffset, llSize;
} R3SYS_FilePart;
R3SYS_File *R3SYS_FileOpenParts(const R3SYS_FilePart *a_stParts, int lNbParts);

/* Répertoires : énumération des noms (sans « . » ni « .. »). */
typedef struct R3SYS_Dir R3SYS_Dir;
R3SYS_Dir *R3SYS_DirOpen(const char *szHostPath);
const char *R3SYS_DirNext(R3SYS_Dir *p_stDir, int *p_bIsDir);   /* NULL à la fin ; chaîne valable jusqu'au suivant */
void R3SYS_DirClose(R3SYS_Dir *p_stDir);

typedef struct R3SYS_Stat {
    int bExists, bIsDir;
    int64_t llSize;
} R3SYS_Stat;
void R3SYS_PathStat(const char *szHostPath, R3SYS_Stat *p_stStat);
int R3SYS_PathRemove(const char *szHostPath);   /* 0 si réussi */
int R3SYS_PathMakeDir(const char *szHostPath);  /* 0 si réussi ou déjà là */

/* Emplacements de l'hôte (chemins absolus, sans séparateur final) :
 *   données du jeu : R3_DATA_DIR, sinon dossier de l'exécutable ;
 *   données de l'utilisateur (sauvegardes, options) : R3_USER_DIR, sinon le dossier usuel de la plate-forme ;
 *   temporaires. */
const char *R3SYS_DataDir(void);
const char *R3SYS_UserDir(void);
const char *R3SYS_TempDir(void);
char R3SYS_PathSeparator(void);
/* 1 si szPath est un chemin absolu de l'hôte (POSIX : « /… » ; PS Vita : périphérique en minuscules puis « : »,
 * « ux0:… », « app0:… » ; un volume Mac du jeu comme « Rayman3: » n'en est pas un) */
int R3SYS_PathIsAbsolute(const char *szPath);

/* Ouvre une adresse web dans le navigateur de l'hôte (ShellExecute du jeu : site du jeu) ; 1 si lancé */
int R3SYS_OpenUrl(const char *szUrl);

/* Diagnostic : si R3_TRACE_EXIT est défini, écrit sur la sortie d'erreur la pile d'appels à la fin du programme
 * (exit) et sur un signal fatal (SIGSEGV, SIGBUS, SIGILL, SIGABRT, SIGTRAP, SIGFPE) */
void R3SYS_InstallExitTrace(void);

#endif
