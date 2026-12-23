/*
 * port/cpp_files.c — suite des classes du portage Mac en C (vague 14 : vidéos, affichage, curseur) :
 * CFile et CMacFilePath (chemins), CString::Format, std::wstring (constructeurs, concaténation, assign),
 * CQuickTimeUtilities::PlayMovie, méthodes statiques de CMacGame, MacDoze, services Mac (Toolbox) et Win32 du
 * curseur. Spécification : src/platform/r3_port.h, section « lot derniers, vague 14 ».
 *
 * Objets du jeu : R3_CFile (80 octets) et R3_CMacFilePath (16 octets) ne contiennent ici qu'un pointeur vers le
 * chemin (chaîne allouée), suffisant pour les méthodes que le jeu appelle.
 *
 * EN: port/cpp_files.c — more of the Mac port's classes in C (wave 14: videos, display, cursor):
 * CFile and CMacFilePath (paths), CString::Format, std::wstring (constructors, concatenation, assign),
 * CQuickTimeUtilities::PlayMovie, static methods of CMacGame, MacDoze, Mac (Toolbox) and Win32 cursor
 * services. Specification: src/platform/r3_port.h, section "lot derniers, vague 14".
 *
 * Game objects: R3_CFile (80 bytes) and R3_CMacFilePath (16 bytes) here only contain a pointer to the path
 * (allocated string), enough for the methods the game calls.
 */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host/r3_host.h"
#include "r3_path.h"
#include "sys/r3_sys.h"
#include "video/r3_video.h"

void *R3_New(size_t ulSize);
void R3_Delete(void *p_vBlock);

/* CString et sa représentation std::wstring (port/cpp_classes.c)
 * EN: CString and its std::wstring representation (port/cpp_classes.c) */
typedef struct r3_tdstWStringRep {
    uint32_t ulSize, ulUnknown04, ulRefCount;
    const uint16_t *p_wData;
} r3_tdstWStringRep;
typedef struct r3_tdstCString {
    r3_tdstWStringRep *p_stRep;
    const void *p_vVTable;
    char *szNarrow;
} r3_tdstCString;
void R3_vCStringSetText(r3_tdstCString *p_stThis, const char *szText, int32_t lLength);
const char *R3_CString_GetNarrow(const r3_tdstCString *p_stThis, uint32_t ulEncoding);
extern const void *const R3_g_stCStringVTable[2];

/* ---- std::wstring : représentation propre (le jeu la libère par R3_Delete, voir src/main/cstring_v11.h) ----
 * EN: ---- std::wstring: own representation (the game frees it with R3_Delete, see src/main/cstring_v11.h) ---- */
static void r3_vWSet(r3_tdstCString *p_stThis, const uint16_t *p_wText, uint32_t n)
{
    r3_tdstWStringRep *p_stRep = R3_New(sizeof *p_stRep);
    uint16_t *p_wData = R3_New((n + 1) * sizeof(uint16_t));
    if (n)
        memcpy(p_wData, p_wText, n * sizeof(uint16_t));
    p_wData[n] = 0;
    p_stRep->ulSize = n;
    p_stRep->ulUnknown04 = n;
    p_stRep->ulRefCount = 1;
    p_stRep->p_wData = p_wData;
    p_stThis->p_stRep = p_stRep;
}

void R3_WString_Construct(r3_tdstCString *p_stThis, const uint16_t *p_wText)
{
    uint32_t n = 0;
    while (p_wText && p_wText[n])
        n++;
    r3_vWSet(p_stThis, p_wText, n);
}
void R3_WString_ConstructEmpty(r3_tdstCString *p_stThis) { r3_vWSet(p_stThis, NULL, 0); }
void R3_WString_ConstructCopy(r3_tdstCString *p_stThis, const r3_tdstCString *p_stOther)
{
    r3_vWSet(p_stThis, p_stOther->p_stRep->p_wData, p_stOther->p_stRep->ulSize);
}
void R3_WString_Concat(r3_tdstCString *p_stResult, const r3_tdstCString *p_stLeft, const r3_tdstCString *p_stRight)
{
    uint32_t a = p_stLeft->p_stRep->ulSize, b = p_stRight->p_stRep->ulSize;
    uint16_t *p_wTmp = malloc((size_t)(a + b + 1) * sizeof(uint16_t));
    memcpy(p_wTmp, p_stLeft->p_stRep->p_wData, a * sizeof(uint16_t));
    memcpy(p_wTmp + a, p_stRight->p_stRep->p_wData, b * sizeof(uint16_t));
    r3_vWSet(p_stResult, p_wTmp, a + b);
    free(p_wTmp);
}
/* assign(chaîne, pos, n) : remplace le contenu (l'ancienne représentation est rendue)
 * EN: assign(string, pos, n): replaces the contents (the old representation is released) */
void R3_WString_Assign(r3_tdstCString *p_stThis, const r3_tdstCString *p_stOther, uint32_t ulPos, uint32_t ulCount)
{
    r3_tdstWStringRep *p_stOld = p_stThis->p_stRep;
    uint32_t ulSize = p_stOther->p_stRep->ulSize;
    if (ulPos > ulSize)
        ulPos = ulSize;
    if (ulCount > ulSize - ulPos)
        ulCount = ulSize - ulPos;
    r3_vWSet(p_stThis, p_stOther->p_stRep->p_wData + ulPos, ulCount);
    if (p_stOld && (p_stOld->ulRefCount <= 1)) {
        R3_Delete((void *)p_stOld->p_wData);
        R3_Delete(p_stOld);
    } else if (p_stOld)
        p_stOld->ulRefCount--;
}

/* CString::Format : remplace le texte (formatage C ordinaire)
 * EN: CString::Format: replaces the text (ordinary C formatting) */
void R3_CString_Format(r3_tdstCString *p_stThis, const char *szFormat, ...)
{
    char sz[1024];
    va_list stArgs;
    va_start(stArgs, szFormat);
    vsnprintf(sz, sizeof sz, szFormat, stArgs);
    va_end(stArgs);
    if (p_stThis->p_stRep && p_stThis->p_stRep->ulRefCount <= 1) {
        R3_Delete((void *)p_stThis->p_stRep->p_wData);
        R3_Delete(p_stThis->p_stRep);
    }
    free(p_stThis->szNarrow);
    R3_vCStringSetText(p_stThis, sz, -1);
}

/* ---- CFile : un chemin du jeu (à la Windows) ---- | EN: ---- CFile: a game path (Windows style) ---- */
typedef struct r3_tdstCFile {
    char *szPath;
} r3_tdstCFile;

static void r3_vFileSet(r3_tdstCFile *f, const char *szPath)
{
    char *s = strdup(szPath ? szPath : "");
    free(f->szPath);
    f->szPath = s;
}

void R3_CFile_Construct(r3_tdstCFile *f) { f->szPath = strdup(""); }
void R3_CFile_ConstructFromPath(r3_tdstCFile *f, const r3_tdstCString *p_stPath)
{
    f->szPath = NULL;
    r3_vFileSet(f, R3_CString_GetNarrow(p_stPath, 0));
}
void R3_CFile_ConstructCopy(r3_tdstCFile *f, const r3_tdstCFile *g) { f->szPath = strdup(g->szPath ? g->szPath : ""); }
void R3_CFile_Destroy(r3_tdstCFile *f, int16_t wFlags)
{
    (void)wFlags;
    free(f->szPath);
    f->szPath = NULL;
}
r3_tdstCFile *R3_CFile_Assign(r3_tdstCFile *f, const r3_tdstCFile *g)
{
    if (f != g)
        r3_vFileSet(f, g->szPath);
    return f;
}
void R3_CFile_Reset(r3_tdstCFile *f) { r3_vFileSet(f, ""); }

static char *r3_szLastSep(char *s)
{
    char *a = strrchr(s, '\\'), *b = strrchr(s, '/');
    return a > b ? a : b;
}

void R3_CFile_StripExtension(r3_tdstCFile *f)
{
    char *d = strrchr(f->szPath, '.'), *sep = r3_szLastSep(f->szPath);
    if (d && (!sep || d > sep))
        *d = '\0';
}

void R3_CFile_SetExtension(r3_tdstCFile *f, const r3_tdstCString *p_stExt)
{
    const char *szExt = R3_CString_GetNarrow(p_stExt, 0);
    size_t n;
    char *s;
    R3_CFile_StripExtension(f);
    n = strlen(f->szPath) + strlen(szExt) + 2;
    s = malloc(n);
    snprintf(s, n, "%s%s%s", f->szPath, szExt[0] == '.' ? "" : ".", szExt);
    free(f->szPath);
    f->szPath = s;
}

/* Le fichier devient son dossier ; comme un chemin HFS de dossier (« …:Videos: »), le chemin garde son séparateur
 * final : le jeu y colle directement un nom (VIDSPE_fn_vMakeSmilFile)
 * EN: The file becomes its directory; like an HFS directory path ("…:Videos:"), the path keeps its trailing
 * separator: the game appends a name directly to it (VIDSPE_fn_vMakeSmilFile) */
void R3_CFile_SpecifyAsParent(r3_tdstCFile *f)
{
    char *sep = r3_szLastSep(f->szPath);
    if (sep)
        sep[1] = '\0';
}

void R3_CFile_GetFullPath(r3_tdstCString *p_stResult, const r3_tdstCFile *f, uint32_t ePathStyle)
{
    (void)ePathStyle;
    R3_vCStringSetText(p_stResult, f->szPath, -1);
}
void R3_CFile_SetFullPath(r3_tdstCFile *f, const r3_tdstCString *p_stPath) { r3_vFileSet(f, R3_CString_GetNarrow(p_stPath, 0)); }

void R3_CFile_GetFilename(r3_tdstCString *p_stResult, const r3_tdstCFile *f, uint8_t bWithExtension)
{
    char *sep = r3_szLastSep(f->szPath), *s = strdup(sep ? sep + 1 : f->szPath), *d;
    if (!bWithExtension && (d = strrchr(s, '.')) != NULL)
        *d = '\0';
    R3_vCStringSetText(p_stResult, s, -1);
    free(s);
}

uint8_t R3_CFile_FileExists(const r3_tdstCFile *f)
{
    char szHost[R3_C_ulMaxPath];
    R3SYS_Stat st;
    /* chemin déjà traduit pour l'hôte (les CFile des vidéos viennent de CMacFilePath::GetMacPath)
     * EN: path already translated for the host (the video CFiles come from CMacFilePath::GetMacPath) */
    if (R3SYS_PathIsAbsolute(f->szPath)) {
        R3SYS_PathStat(f->szPath, &st);
        if (st.bExists)
            return !st.bIsDir;
    }
    if (!R3_bHostPath(f->szPath, szHost, sizeof szHost))
        return 0;
    R3SYS_PathStat(szHost, &st);
    if (st.bExists)
        return !st.bIsDir;
    /* film Mac absent (données PC) : le .bik de même nom en tient lieu (VIDSPE_fn_vPlayVideoNow cherche .smil, .mov,
     * .mp4 avant d'appeler PlayMovie)
     * EN: Mac movie missing (PC data): the .bik of the same name stands in for it (VIDSPE_fn_vPlayVideoNow looks for
     * .smil, .mov, .mp4 before calling PlayMovie) */
    return R3MOV_bPcStandIn(R3SYS_PathIsAbsolute(f->szPath) ? f->szPath : szHost) != 0;
}

/* ---- CMacFilePath : chemin du jeu → chemin « Mac » (ici : chemin de l'hôte) ----
 * EN: ---- CMacFilePath: game path → "Mac" path (here: host path) ---- */
typedef struct r3_tdstCMacFilePath {
    char *szHostPath;
} r3_tdstCMacFilePath;

void R3_CMacFilePath_Construct(r3_tdstCMacFilePath *p, const char *szPath, uint32_t eConvertMode)
{
    char szHost[R3_C_ulMaxPath];
    (void)eConvertMode;
    p->szHostPath = strdup(R3_bHostPath(szPath, szHost, sizeof szHost) ? szHost : "");
}
void R3_CMacFilePath_Destroy(r3_tdstCMacFilePath *p, int16_t wFlags)
{
    (void)wFlags;
    free(p->szHostPath);
    p->szHostPath = NULL;
}
const char *R3_CMacFilePath_GetMacPath(const r3_tdstCMacFilePath *p) { return p->szHostPath; }

/* ---- Vidéos : lecteur du portage (port/video/r3_video.h) ; un film illisible est tenu pour joué ----
 * Le booléen (vrai pour zonic.mov seul au démarrage, faux pour Ubi et feral) n'a pas de rôle connu : PlayMovie est
 * dans ZonicLib, hors de l'exécutable. Le jeu passe toujours p_fnStop et, dans l'original, tous les films se passent
 * d'une touche ou d'un clic : le portage fait de même et n'en tient pas compte.
 * EN: ---- Videos: the port's player (port/video/r3_video.h); an unreadable movie is considered played ----
 * The boolean (true for zonic.mov alone at startup, false for Ubi and feral) has no known role: PlayMovie is
 * in ZonicLib, outside the executable. The game always passes p_fnStop and, in the original, every movie can be
 * skipped with a key or a click: the port does the same and ignores it. */
uint8_t R3_CQuickTimeUtilities_PlayMovie(const r3_tdstCFile *p_stMovie, void *p_stWindow, const void *p_stRect,
                                         uint8_t bUnknown, uint8_t (*p_fnStop)(void))
{
    const int bSkippable = 1;
    (void)p_stWindow; (void)p_stRect; (void)bUnknown;
    if (getenv("R3_TRACE_VIDEO"))
        fprintf(stderr, "[vidéo] demandée : %s\n", p_stMovie->szPath);
    if (getenv("R3_NO_VIDEO") != NULL)
        return 1;
    {   /* mise au point : R3_VIDEO_OVERRIDE=<chemin de l'hôte> joue ce film à la place du premier demandé
         * EN: debugging: R3_VIDEO_OVERRIDE=<host path> plays this movie instead of the first one requested */
        static int bOverridden;
        const char *szOverride = getenv("R3_VIDEO_OVERRIDE");
        if (szOverride != NULL && !bOverridden) {
            bOverridden = 1;
            R3MOV_Play(szOverride, bSkippable, p_fnStop);
            return 1;
        }
    }
    R3MOV_Play(p_stMovie->szPath, bSkippable, p_fnStop);
    return 1;
}
uint8_t R3_CQuickTimeUtilities_StopMovieOnMouseOrKeyboard(void)
{
    uint8_t a256_ucKeys[256];
    R3HOST_PumpEvents();
    R3HOST_KeyboardState(a256_ucKeys);
    for (int i = 0; i < 256; i++)
        if (a256_ucKeys[i])
            return 1;
    return R3HOST_MouseButtons() != 0;
}

/* ---- CMacGame (méthodes statiques et non virtuelles) ----
 * EN: ---- CMacGame (static and non-virtual methods) ---- */
uint8_t R3_CMacGame_GetFullScreen(void *p_stThis)
{
    uint32_t GetPrivateProfileIntA(const char *, const char *, int32_t, const char *);
    (void)p_stThis;
    return (uint8_t)GetPrivateProfileIntA("Rayman3", "FullScreen", 0, "\\Preferences\\Rayman3Port.ini");
}
void R3_CMacGame_PositionGameWindow(void) {}
void R3_CMacGame_DoErrorDialog(void *p_stThis, uint32_t ulCode, const r3_tdstCString *p_stText1,
                               const r3_tdstCString *p_stText2)
{
    (void)p_stThis;
    fprintf(stderr, "[erreur %u] %s\n%s\n", ulCode, p_stText1 ? R3_CString_GetNarrow(p_stText1, 0) : "",
            p_stText2 ? R3_CString_GetNarrow(p_stText2, 0) : "");
}
void *R3_CMacGame_GetGameWindow(void) { return R3HOST_WindowNative(); }

/* ---- MacDoze (HWND = fenêtre de l'hôte) ---- | EN: ---- MacDoze (HWND = host window) ---- */
int32_t R3_MacDoze_ShowWindow(void *hWnd, int32_t lCmdShow) { (void)hWnd; (void)lCmdShow; return 1; }
void *R3_MacDoze_GetWindowRef(void *hWnd) { return hWnd; }
static void *r3_p_vCursor;
void *R3_MacDoze_SetCursor(void *hCursor)
{
    void *p = r3_p_vCursor;
    r3_p_vCursor = hCursor;
    return p;
}
static int32_t r3_lCursorCount;
int32_t R3_MacDoze_ShowCursor(int32_t bShow) { return bShow ? ++r3_lCursorCount : --r3_lCursorCount; }

/* ---- Toolbox Mac ---- | EN: ---- Mac Toolbox ---- */
void SelectWindow(void *p_stWindow) { (void)p_stWindow; R3HOST_WindowRaise(); }
void ExitToShell(void)
{
    R3HOST_Quit();
    exit(0);
}
void *GetWindowPort(void *p_stWindow) { return p_stWindow; }
/* Rect Mac : haut, gauche, bas, droite (16 bits) | EN: Mac Rect: top, left, bottom, right (16 bits) */
void *GetPortBounds(void *p_stPort, void *p_stRect)
{
    int16_t *r = p_stRect;
    int w, h;
    (void)p_stPort;
    R3HOST_WindowGetSize(&w, &h);
    r[0] = 0;
    r[1] = 0;
    r[2] = (int16_t)h;
    r[3] = (int16_t)w;
    return p_stRect;
}

/* ---- Win32 : curseur, focus, réglages ---- | EN: ---- Win32: cursor, focus, settings ---- */
typedef struct r3_tdstRect {
    int32_t lLeft, lTop, lRight, lBottom;
} r3_tdstRect;
int32_t ClipCursor(const r3_tdstRect *p_stRect)
{
    R3HOST_MouseSetCaptured(p_stRect != NULL);
    return 1;
}
void *LoadCursorA(void *hInstance, uint32_t ulCursorName)
{
    (void)hInstance;
    return (void *)(uintptr_t)(ulCursorName ? ulCursorName : 1);
}
void *SetFocus(void *hWnd)
{
    R3HOST_WindowRaise();
    return hWnd;
}
int32_t SystemParametersInfoA(uint32_t ulAction, uint32_t ulParam, void *p_vParam, uint32_t ulWinIni)
{
    (void)ulAction; (void)ulParam; (void)p_vParam; (void)ulWinIni;
    return 1;
}

/* CMacGame::SetGameWindow (statique) : fenêtre Mac du jeu ; la fenêtre de l'hôte est déjà connue
 * EN: CMacGame::SetGameWindow (static): the game's Mac window; the host window is already known */
void R3_CMacGame_SetGameWindow(void *p_stWindow, uint8_t bUnknown) { (void)p_stWindow; (void)bUnknown; }

/* CDisplayManager::GetCurrentResolution : résolution courante (ResInfo : +0x04 hauteur, +0x08 largeur)
 * EN: CDisplayManager::GetCurrentResolution: current resolution (ResInfo: +0x04 height, +0x08 width) */
void R3_CDisplayManager_GetCurrentResolution(void *p_stResInfo)
{
    uint32_t *a_ul = p_stResInfo;
    int w, h;
    R3HOST_WindowGetSize(&w, &h);
    memset(p_stResInfo, 0, 56);
    a_ul[1] = (uint32_t)h;
    a_ul[2] = (uint32_t)w;
}
