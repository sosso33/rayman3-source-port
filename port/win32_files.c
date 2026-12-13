/*
 * port/win32_files.c — fichiers, recherche et dossiers vus par le jeu (bibliothèque C de la MSL, MacDoze, Win32).
 *
 * Le code du jeu (src/) appelle fopen, fread… ; en natif, src/platform/r3_port.h les renomme R3_fopen… (section
 * R3_NATIVE), de sorte que la bibliothèque C de l'hôte reste intacte pour libpng et les autres. Tous les chemins
 * passent par port/r3_path.c (chemins à la Windows, dossier courant virtuel, casse) et toutes les entrées-sorties
 * par la couche système (port/sys/r3_sys.h).
 */
#include <ctype.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "r3_path.h"
#include "sys/r3_sys.h"
#include "r3_prof.h"

typedef R3SYS_File R3_FILE;     /* le FILE du jeu est opaque (src/platform/r3_port.h) */
R3SYS_File *R3_p_stOpenSplitConcatFile(const char *szHost);   /* port/r3_cnt.c */

/* ---- Flux (fopen…) ---- */
/* R3_TRACE_FILES=1 : chaque ouverture (chemin du jeu → chemin de l'hôte, réussite) sur la sortie d'erreur */
static void r3_vTraceOpen(const char *szWhat, const char *szGame, const char *szHost, int bOk)
{
    static int iTrace = -1;
    if (iTrace < 0)
        iTrace = getenv("R3_TRACE_FILES") != NULL;
    if (iTrace)
        fprintf(stderr, "[fichier] %s %s « %s » → « %s »\n", szWhat, bOk ? "ok " : "ÉCHEC", szGame, szHost);
}

/* Crée les dossiers qui mènent à szHost s'il est dans le dossier de l'utilisateur (jamais dans les données). Le jeu
 * prépare ses dossiers d'écriture par FIL_fn_bValidatePath (chdir, sinon mkdir, niveau par niveau), mais le dossier
 * courant est virtuel (chdir réussit toujours) et un niveau intermédiaire peut correspondre aux données
 * (« GAMEDATA\SaveGame » : GAMEDATA est dans les données, SaveGame dans le dossier de l'utilisateur). */
static void r3_vMakeUserParents(const char *szHost)
{
    const char *szUser = R3SYS_UserDir();
    size_t ulUser = szUser ? strlen(szUser) : 0;
    char szDir[R3_C_ulMaxPath];
    if (ulUser == 0 || strncmp(szHost, szUser, ulUser) != 0 || szHost[ulUser] != R3SYS_PathSeparator())
        return;
    snprintf(szDir, sizeof szDir, "%s", szHost);
    for (char *p = szDir + ulUser + 1; *p; p++)
        if (*p == R3SYS_PathSeparator()) {
            *p = '\0';
            R3SYS_PathMakeDir(szDir);
            *p = R3SYS_PathSeparator();
        }
}

R3_FILE *R3_fopen(const char *szName, const char *szMode)
{
    char szHost[R3_C_ulMaxPath];
    R3SYS_File *f;
    if (!R3_bHostPath(szName, szHost, sizeof szHost))
        return NULL;
    f = R3SYS_FileOpen(szHost, szMode);
    if (f == NULL && (strchr(szMode, 'w') || strchr(szMode, 'a'))) {
        r3_vMakeUserParents(szHost);
        f = R3SYS_FileOpen(szHost, szMode);
    }
    if (f == NULL && strchr(szMode, 'r') && !strchr(szMode, '+'))
        f = R3_p_stOpenSplitConcatFile(szHost);   /* données PC : X.cnt absent, X_1.cnt et X_2.cnt fusionnés */
    r3_vTraceOpen("fopen", szName, szHost, f != NULL);
    return f;
}

static void r3_vForgetFd(R3SYS_File *p_stFile);

int R3_fclose(R3_FILE *p_stFile)
{
    if (p_stFile == NULL)
        return -1;
    r3_vForgetFd(p_stFile);     /* descripteur donné par fileno : libéré avec le flux */
    return R3SYS_FileClose(p_stFile);
}

size_t R3_fread(void *p_vDst, size_t ulSize, size_t ulCount, R3_FILE *p_stFile)
{
    size_t n;
    if (ulSize == 0 || ulCount == 0)
        return 0;
    R3PROF_Begin(R3PROF_FICHIERS);
    n = R3SYS_FileRead(p_stFile, p_vDst, ulSize * ulCount) / ulSize;
    R3PROF_End(R3PROF_FICHIERS);
    return n;
}

size_t R3_fwrite(const void *p_vSrc, size_t ulSize, size_t ulCount, R3_FILE *p_stFile)
{
    if (ulSize == 0 || ulCount == 0)
        return 0;
    return R3SYS_FileWrite(p_stFile, p_vSrc, ulSize * ulCount) / ulSize;
}

int R3_fseek(R3_FILE *p_stFile, long lOffset, int iOrigin) { return R3SYS_FileSeek(p_stFile, lOffset, iOrigin) ? -1 : 0; }
long R3_ftell(R3_FILE *p_stFile) { return (long)R3SYS_FileTell(p_stFile); }
void R3_rewind(R3_FILE *p_stFile) { R3SYS_FileSeek(p_stFile, 0, 0); }

/* fileno / fstat : le jeu ne s'en sert que pour connaître la taille d'un fichier ouvert (contenu de la struct stat
 * de la MSL non lu). fileno rend un descripteur de la table ci-dessous. */
#define R3_C_lMaxFiles 64
static R3SYS_File *r3_a_p_stFiles[R3_C_lMaxFiles];
static R3SYS_Mutex *r3_p_stFilesLock;

static int r3_lNewFd(R3SYS_File *p_stFile)
{
    int fd = -1;
    if (r3_p_stFilesLock == NULL)
        r3_p_stFilesLock = R3SYS_MutexCreate(0);   /* premier appel : fil principal, au démarrage */
    R3SYS_MutexLock(r3_p_stFilesLock);
    for (int i = 3; i < R3_C_lMaxFiles; i++)
        if (r3_a_p_stFiles[i] == NULL) {
            r3_a_p_stFiles[i] = p_stFile;
            fd = i;
            break;
        }
    R3SYS_MutexUnlock(r3_p_stFilesLock);
    return fd;
}

static R3SYS_File *r3_p_stFd(int fd) { return (fd >= 0 && fd < R3_C_lMaxFiles) ? r3_a_p_stFiles[fd] : NULL; }

static void r3_vForgetFd(R3SYS_File *p_stFile)
{
    if (r3_p_stFilesLock == NULL)
        return;
    R3SYS_MutexLock(r3_p_stFilesLock);
    for (int i = 3; i < R3_C_lMaxFiles; i++)
        if (r3_a_p_stFiles[i] == p_stFile)
            r3_a_p_stFiles[i] = NULL;
    R3SYS_MutexUnlock(r3_p_stFilesLock);
}

int R3_fileno(R3_FILE *p_stFile)
{
    for (int i = 3; i < R3_C_lMaxFiles; i++)
        if (r3_a_p_stFiles[i] == p_stFile)
            return i;
    return r3_lNewFd(p_stFile);
}

/* struct stat de la MSL : seule la date (st_mtime, mot de 32 bits à +0x24 : vue M2D_tdstFileStat de
 * src/m2d/m2d_init.c) est lue, par la page de chargement (date affichée avec ctime, tri des sauvegardes) ; le reste
 * n'est pas touché (taille de la structure du jeu inconnue au-delà). Le temps est celui de l'hôte (depuis 1970),
 * cohérent avec ctime et difftime de l'hôte. */
#define R3_C_ulMslStatMTime 0x24
int R3_fstat(int iFile, void *p_stStat)
{
    R3SYS_File *f = r3_p_stFd(iFile);
    int64_t llTime;
    int32_t lTime;
    if (f == NULL)
        return -1;
    llTime = R3SYS_FileModTime(f);
    lTime = llTime < 0 ? 0 : (int32_t)llTime;
    if (p_stStat != NULL)
        memcpy((char *)p_stStat + R3_C_ulMslStatMTime, &lTime, sizeof lTime);
    return 0;
}

/* ---- Descripteurs (_open, _read…) ---- */
#define R3_O_WRONLY 0x0001
#define R3_O_RDWR 0x0002
#define R3_O_CREAT 0x0100
#define R3_O_TRUNC 0x0200

int32_t _open(const char *szName, int32_t lMode, ...)
{
    char szHost[R3_C_ulMaxPath];
    const char *szFMode = "rb";
    R3SYS_File *f;
    if (lMode & R3_O_RDWR)
        szFMode = (lMode & R3_O_TRUNC) ? "w+b" : "r+b";
    else if (lMode & R3_O_WRONLY)
        szFMode = "wb";
    if (!R3_bHostPath(szName, szHost, sizeof szHost))
        return -1;
    f = R3SYS_FileOpen(szHost, szFMode);
    /* données sur un support en lecture seule (CD, installation protégée) : le jeu ouvre ses niveaux en lecture et
     * écriture (MNC, 0x8002) mais ne fait que les lire ; repli en lecture seule pour un fichier existant */
    if (f == NULL && (lMode & R3_O_RDWR) && !(lMode & (R3_O_CREAT | R3_O_TRUNC)))
        f = R3SYS_FileOpen(szHost, "rb");
    if (f == NULL && (lMode & R3_O_CREAT))
        f = R3SYS_FileOpen(szHost, "w+b");
    r3_vTraceOpen("_open", szName, szHost, f != NULL);
    if (f == NULL)
        return -1;
    return r3_lNewFd(f);
}

int32_t _read(int32_t hFile, void *p_vDst, uint32_t ulSize)
{
    R3SYS_File *f = r3_p_stFd(hFile);
    return f ? (int32_t)R3SYS_FileRead(f, p_vDst, ulSize) : -1;
}

int32_t _close(int32_t hFile)
{
    R3SYS_File *f = r3_p_stFd(hFile);
    if (f == NULL)
        return -1;
    R3SYS_MutexLock(r3_p_stFilesLock);
    r3_a_p_stFiles[hFile] = NULL;
    R3SYS_MutexUnlock(r3_p_stFilesLock);
    return R3SYS_FileClose(f);
}

int32_t _filelength(int32_t hFile)
{
    R3SYS_File *f = r3_p_stFd(hFile);
    int64_t llPos, llEnd;
    if (f == NULL)
        return -1;
    llPos = R3SYS_FileTell(f);
    R3SYS_FileSeek(f, 0, 2);
    llEnd = R3SYS_FileTell(f);
    R3SYS_FileSeek(f, llPos, 0);
    return (int32_t)llEnd;
}

int32_t __msl_filelength(int32_t hFile) { return _filelength(hFile); }

/* ---- Chemins ---- */
int R3_access(const char *szPath, int iMode)
{
    char szHost[R3_C_ulMaxPath];
    R3SYS_Stat st;
    (void)iMode;
    if (!R3_bHostPath(szPath, szHost, sizeof szHost))
        return -1;
    R3SYS_PathStat(szHost, &st);
    return st.bExists ? 0 : -1;
}

int R3_mkdir(const char *szPath, ...)
{
    char szHost[R3_C_ulMaxPath];
    return R3_bHostPath(szPath, szHost, sizeof szHost) ? R3SYS_PathMakeDir(szHost) : -1;
}

int R3_chdir(const char *szPath)
{
    R3_vSetCwd(szPath);
    return 0;
}

char *R3_getcwd(char *szBuffer, size_t ulSize)
{
    snprintf(szBuffer, ulSize, "%s", R3_szGetCwd());
    return szBuffer;
}

int R3_Unlink(const char *szPath)
{
    char szHost[R3_C_ulMaxPath];
    return R3_bHostPath(szPath, szHost, sizeof szHost) ? R3SYS_PathRemove(szHost) : -1;
}

int32_t SetCurrentDirectoryA(const char *szPath)
{
    R3_vSetCwd(szPath);
    return 1;
}

uint32_t GetModuleFileNameA(void *hModule, char *szFileName, uint32_t ulSize)
{
    (void)hModule;
    /* chemin Mac : le jeu (fn_v_EngMain_GlobalInitBeforeCreateFrame) prend le dossier jusqu'au dernier « : » */
    int n = snprintf(szFileName, ulSize, "%s:Rayman 3", R3_C_szVolume);
    return (uint32_t)(n < 0 ? 0 : n);
}

/* Dossiers Windows : virtuels, hors du dossier du jeu (donc dans le dossier de l'utilisateur, voir r3_path.c) */
uint32_t GetTempPathA(uint32_t ulSize, char *szBuffer) { return (uint32_t)snprintf(szBuffer, ulSize, "C:\\Temp\\"); }
uint32_t GetWindowsDirectoryA(char *szBuffer, uint32_t ulSize) { return (uint32_t)snprintf(szBuffer, ulSize, "C:\\Windows"); }

int32_t GetVolumeInformationA(const char *szRootPath, char *szVolumeName, uint32_t ulVolumeNameSize,
                              uint32_t *p_ulSerial, uint32_t *p_ulMaxComponent, uint32_t *p_ulFlags,
                              char *szFileSystem, uint32_t ulFileSystemSize)
{
    (void)szRootPath;
    if (szVolumeName && ulVolumeNameSize)
        snprintf(szVolumeName, ulVolumeNameSize, "RAYMAN3");
    if (p_ulSerial)
        *p_ulSerial = 0x52334E54u;
    if (p_ulMaxComponent)
        *p_ulMaxComponent = 255;
    if (p_ulFlags)
        *p_ulFlags = 0;
    if (szFileSystem && ulFileSystemSize)
        snprintf(szFileSystem, ulFileSystemSize, "NTFS");
    return 1;
}

/* ---- Recherche de fichiers (FindFirstFileA, MacDoze::_findfirst) ---- */
static int r3_bWildMatch(const char *p, const char *s)
{
    for (; *p; p++, s++) {
        if (*p == '*') {
            while (p[1] == '*')
                p++;
            if (p[1] == '\0')
                return 1;
            for (; *s; s++)
                if (r3_bWildMatch(p + 1, s))
                    return 1;
            return 0;
        }
        if (*s == '\0')
            return 0;
        if (*p != '?' && tolower((unsigned char)*p) != tolower((unsigned char)*s))
            return 0;
    }
    return *s == '\0';
}

typedef struct r3_tdstFind {
    R3SYS_Dir *p_stDir;
    char szPattern[256];
} r3_tdstFind;

/* Ouvre le dossier du motif ; rend la recherche, ou NULL. */
static r3_tdstFind *r3_p_stFindOpen(const char *szPattern)
{
    char szDirGame[R3_C_ulMaxPath], szHost[R3_C_ulMaxPath];
    const char *p1 = strrchr(szPattern, '\\'), *p2 = strrchr(szPattern, '/');
    const char *pSep = p1 > p2 ? p1 : p2;
    r3_tdstFind *f;
    if (pSep) {
        snprintf(szDirGame, sizeof szDirGame, "%.*s", (int)(pSep - szPattern), szPattern);
        pSep++;
    } else {
        snprintf(szDirGame, sizeof szDirGame, ".");
        pSep = szPattern;
    }
    if (!R3_bHostPath(szDirGame, szHost, sizeof szHost))
        return NULL;
    f = calloc(1, sizeof *f);
    f->p_stDir = R3SYS_DirOpen(szHost);
    if (f->p_stDir == NULL) {
        free(f);
        return NULL;
    }
    snprintf(f->szPattern, sizeof f->szPattern, "%s", strcmp(pSep, "*.*") == 0 ? "*" : pSep);
    return f;
}

static const char *r3_szFindNext(r3_tdstFind *f, int *p_bIsDir)
{
    const char *e;
    while ((e = R3SYS_DirNext(f->p_stDir, p_bIsDir)) != NULL)
        if (r3_bWildMatch(f->szPattern, e))
            return e;
    return NULL;
}

static void r3_vFindClose(r3_tdstFind *f)
{
    R3SYS_DirClose(f->p_stDir);
    free(f);
}

#define R3_FILE_ATTRIBUTE_DIRECTORY 0x10u
#define R3_FILE_ATTRIBUTE_NORMAL 0x80u

typedef struct R3_WIN32_FIND_DATAA {   /* même disposition que src/platform/r3_port.h */
    uint32_t ulFileAttributes;
    uint8_t aUnknown04[0x2c - 0x04];
    char szFileName[260];
    char szAlternateFileName[14];
    uint8_t aPad13e[2];
} R3_WIN32_FIND_DATAA;

static void r3_vFillFindData(R3_WIN32_FIND_DATAA *p_stData, const char *szName, int bIsDir)
{
    memset(p_stData, 0, sizeof *p_stData);
    p_stData->ulFileAttributes = bIsDir ? R3_FILE_ATTRIBUTE_DIRECTORY : R3_FILE_ATTRIBUTE_NORMAL;
    snprintf(p_stData->szFileName, sizeof p_stData->szFileName, "%s", szName);
}

void *FindFirstFileA(const char *szPattern, R3_WIN32_FIND_DATAA *p_stData)
{
    r3_tdstFind *f = r3_p_stFindOpen(szPattern);
    const char *e;
    int bIsDir = 0;
    if (f == NULL)
        return (void *)(intptr_t)-1;              /* INVALID_HANDLE_VALUE */
    e = r3_szFindNext(f, &bIsDir);
    if (e == NULL) {
        r3_vFindClose(f);
        return (void *)(intptr_t)-1;
    }
    r3_vFillFindData(p_stData, e, bIsDir);
    return f;
}

int32_t FindNextFileA(void *hFind, R3_WIN32_FIND_DATAA *p_stData)
{
    int bIsDir = 0;
    const char *e = r3_szFindNext(hFind, &bIsDir);
    if (e == NULL)
        return 0;
    r3_vFillFindData(p_stData, e, bIsDir);
    return 1;
}

int32_t FindClose(void *hFind)
{
    if (hFind == (void *)(intptr_t)-1 || hFind == NULL)
        return 0;
    r3_vFindClose(hFind);
    return 1;
}

/* MacDoze : poignées entières ; _finddata_t du jeu (src/fil/fil.h) : attributs +0x00, nom +0x14 */
typedef struct r3_tdstFindData {
    uint32_t ulAttributes;
    uint8_t aUnknown04[0x14 - 0x04];
    char szName[260];
} r3_tdstFindData;

#define R3_C_lMaxFinds 16
static r3_tdstFind *r3_a_p_stFinds[R3_C_lMaxFinds];

static void r3_vFillFindData2(r3_tdstFindData *p_stData, const char *szName, int bIsDir)
{
    memset(p_stData, 0, sizeof *p_stData);
    p_stData->ulAttributes = bIsDir ? R3_FILE_ATTRIBUTE_DIRECTORY : 0x20u;   /* _A_SUBDIR / _A_ARCH */
    snprintf(p_stData->szName, sizeof p_stData->szName, "%s", szName);
}

int32_t R3_FindFirst(const char *szPattern, void *p_stFindData)
{
    r3_tdstFind *f = r3_p_stFindOpen(szPattern);
    const char *e;
    int bIsDir = 0;
    if (f == NULL)
        return -1;
    e = r3_szFindNext(f, &bIsDir);
    if (e == NULL) {
        r3_vFindClose(f);
        return -1;
    }
    for (int i = 0; i < R3_C_lMaxFinds; i++)
        if (r3_a_p_stFinds[i] == NULL) {
            r3_a_p_stFinds[i] = f;
            r3_vFillFindData2(p_stFindData, e, bIsDir);
            return i;
        }
    r3_vFindClose(f);
    return -1;
}

int32_t R3_FindNext(int32_t lHandle, void *p_stFindData)
{
    int bIsDir = 0;
    const char *e;
    if (lHandle < 0 || lHandle >= R3_C_lMaxFinds || r3_a_p_stFinds[lHandle] == NULL)
        return -1;
    e = r3_szFindNext(r3_a_p_stFinds[lHandle], &bIsDir);
    if (e == NULL)
        return -1;
    r3_vFillFindData2(p_stFindData, e, bIsDir);
    return 0;
}

int32_t R3_FindClose(int32_t lHandle)
{
    if (lHandle < 0 || lHandle >= R3_C_lMaxFinds || r3_a_p_stFinds[lHandle] == NULL)
        return -1;
    r3_vFindClose(r3_a_p_stFinds[lHandle]);
    r3_a_p_stFinds[lHandle] = NULL;
    return 0;
}

uint32_t GetCurrentDirectoryA(uint32_t ulBufferSize, char *szBuffer)
{
    int n = snprintf(szBuffer, ulBufferSize, "%s", R3_szGetCwd());
    return (uint32_t)(n < 0 ? 0 : n);
}
