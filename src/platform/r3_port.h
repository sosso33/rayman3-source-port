/*
 * r3_port.h — bibliothèques du système appelées par le jeu (imports du fragment Mac) : bibliothèque C (MSL de
 * CodeWarrior), opérateurs C++ et services Win32 imités par le portage (couche « Macdoze » de Zonic).
 *
 * Le code de référence est compilé sans les en-têtes du système (-ffreestanding) : les prototypes sont ici, une
 * seule fois. Au banc (tools/imports.py), chaque appel va à la vraie fonction de la version Mac présente dans
 * l'instantané (banc sur états réels) ou au même code que l'original (banc aléatoire). Une version native du code
 * de référence fournira ces fonctions par la bibliothèque C de l'hôte et une petite couche de portage.
 *
 * Conventions :
 *  - bibliothèque C : noms et prototypes standard ;
 *  - BlockMoveData (Mac : source, destination, taille) : écrit R3_MemMove (destination, source, taille), dans
 *    r3_base.h ;
 *  - opérateurs C++ new / delete (`__nw__FUl`…, pas des identifiants lisibles) : R3_New, R3_Delete… ;
 *  - services Win32 du portage : leur nom d'origine.
 */
#ifndef R3_PORT_H
#define R3_PORT_H

#include "r3_base.h"

#if defined(R3_NATIVE) && defined(__SIZE_TYPE__)
typedef __SIZE_TYPE__ R3_size_t;            /* natif : le size_t de la cible (unsigned int sur ARM 32 bits, Vita) */
#else
typedef unsigned long R3_size_t;
#endif
typedef struct R3_FILE_ R3_FILE;            /* FILE de la MSL (contenu non utilisé par le jeu) */

/* ---- Mémoire et chaînes ---- */
void *memset(void *p_vDst, int iValue, R3_size_t ulSize);
void *memcpy(void *p_vDst, const void *p_vSrc, R3_size_t ulSize);
void *memmove(void *p_vDst, const void *p_vSrc, R3_size_t ulSize);
int memcmp(const void *p_vA, const void *p_vB, R3_size_t ulSize);
R3_size_t strlen(const char *szString);
char *strcpy(char *szDst, const char *szSrc);
char *strncpy(char *szDst, const char *szSrc, R3_size_t ulSize);
char *strcat(char *szDst, const char *szSrc);
char *strncat(char *szDst, const char *szSrc, R3_size_t ulSize);
int strcmp(const char *szA, const char *szB);
int strncmp(const char *szA, const char *szB, R3_size_t ulSize);
int stricmp(const char *szA, const char *szB);             /* comparaison sans casse (MSL) */
int strcmpi(const char *szA, const char *szB);             /* autre nom de la même comparaison (import distinct) */
char *strchr(const char *szString, int iChar);
char *strrchr(const char *szString, int iChar);
char *strstr(const char *szString, const char *szSearched);
int atoi(const char *szString);
long atol(const char *szString);
void *malloc(R3_size_t ulSize);
void free(void *p_vBlock);
void *realloc(void *p_vBlock, R3_size_t ulSize);
void qsort(void *p_vBase, R3_size_t ulCount, R3_size_t ulSize, int (*p_fnCompare)(const void *, const void *));
void *bsearch(const void *p_vKey, const void *p_vBase, R3_size_t ulCount, R3_size_t ulSize,
              int (*p_fnCompare)(const void *, const void *));

/* ---- Formatage (nombre variable d'arguments : voir tools/imports.py) ---- */
int sprintf(char *szDst, const char *szFormat, ...);
int printf(const char *szFormat, ...);
int sscanf(const char *szSrc, const char *szFormat, ...);

/* ---- Profileur du portage (port/r3_prof.h) : zones de la trame du jeu, en natif seulement (rien pour le banc :
 * assembleur PowerPC inchangé) ---- */
#ifdef R3_NATIVE
#include "../../port/r3_prof.h"
#define R3_PROF_BEGIN(zone) R3PROF_Begin(R3PROF_##zone)
#define R3_PROF_END(zone) R3PROF_End(R3PROF_##zone)
#else
#define R3_PROF_BEGIN(zone) ((void)0)
#define R3_PROF_END(zone) ((void)0)
#endif

/* ---- 2D sur écran large (port/glue/d3d8.c) : passe des objets superposés, en natif seulement (rien pour le banc) ---- */
#ifdef R3_NATIVE
void R3_vFix2DBegin(void);
void R3_vFix2DEnd(void);
#define R3_FIX2D_BEGIN() R3_vFix2DBegin()
#define R3_FIX2D_END() R3_vFix2DEnd()
#else
#define R3_FIX2D_BEGIN() ((void)0)
#define R3_FIX2D_END() ((void)0)
#endif

/* ---- Fichiers ---- */
#ifdef R3_NATIVE
/* portage natif : fichiers servis par port/win32_files.c (chemins à la Windows, dossier courant virtuel) ; la
 * bibliothèque C de l'hôte reste intacte pour libpng et les autres. <stdio.h> d'abord : un en-tête de l'hôte qui
 * l'inclut ensuite (<jpeglib.h>) ne voit pas les renommages. */
#include <stdio.h>
#define fopen R3_fopen
#define fclose R3_fclose
#define fread R3_fread
#define fwrite R3_fwrite
#define fseek R3_fseek
#define ftell R3_ftell
#define rewind R3_rewind
#define fileno R3_fileno
#define fstat R3_fstat
#define _access R3_access
#define mkdir R3_mkdir
#define chdir R3_chdir
#define getcwd R3_getcwd
#endif
R3_FILE *fopen(const char *szName, const char *szMode);
int fclose(R3_FILE *p_stFile);
R3_size_t fread(void *p_vDst, R3_size_t ulSize, R3_size_t ulCount, R3_FILE *p_stFile);
R3_size_t fwrite(const void *p_vSrc, R3_size_t ulSize, R3_size_t ulCount, R3_FILE *p_stFile);
int fseek(R3_FILE *p_stFile, long lOffset, int iOrigin);
long ftell(R3_FILE *p_stFile);
void rewind(R3_FILE *p_stFile);

/* ---- Hasard (MSL : générateur linéaire, graine initiale 1) ---- */
int rand(void);
void srand(unsigned int uiSeed);

/* ---- Mathématiques (double précision, MSL) ---- */
double sqrt(double x);
#if defined(R3_NATIVE) && defined(__arm__)
/* Portage ARM 32 bits (compilé avec -fno-builtin) : racine en ligne (vsqrt.f64) plutôt que l'appel à la
 * bibliothèque, même résultat */
#define sqrt(x) __builtin_sqrt(x)
#endif
double sin(double x);
double cos(double x);
double tan(double x);
double asin(double x);
double acos(double x);
double atan(double x);
double atan2(double y, double x);
double exp(double x);
double log(double x);
double pow(double x, double y);
double fmod(double x, double y);
double floor(double x);
double ceil(double x);
double fabs(double x);

/* ---- Opérateurs C++ (le moteur est compilé en C++ par CodeWarrior) ---- */
void *R3_New(R3_size_t ulSize);             /* operator new        (__nw__FUl)  */
void *R3_NewArray(R3_size_t ulSize);        /* operator new[]      (__nwa__FUl) */
void R3_Delete(void *p_vBlock);             /* operator delete     (__dl__FPv)  */
void R3_DeleteArray(void *p_vBlock);        /* operator delete[]   (__dla__FPv) */

/* ---- Services Win32 imités par le portage (Macdoze) ---- */
typedef struct R3_CRITICAL_SECTION_ R3_CRITICAL_SECTION;
#ifdef R3_NATIVE
/* portage natif : pointeur vers le verrou de l'hôte, créé au premier usage (port/win32_sync.c) */
struct R3_CRITICAL_SECTION_ {
    void *p_vImpl;
};
#endif
void InitializeCriticalSection(R3_CRITICAL_SECTION *p_stSection);
void EnterCriticalSection(R3_CRITICAL_SECTION *p_stSection);
void LeaveCriticalSection(R3_CRITICAL_SECTION *p_stSection);
void Sleep(ubiU32 ulMilliseconds);
ubiU32 timeGetTime(void);
ubiU32 GetCurrentThreadId(void);
void OutputDebugStringA(const char *szMessage);

/* Ajouts du lot ia1 (heure, chemins, compteurs) */
typedef struct R3_SYSTEMTIME {
    ubiU16 wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds;
} R3_SYSTEMTIME;
void GetLocalTime(R3_SYSTEMTIME *p_stTime);
ubiU32 GetTempPathA(ubiU32 ulSize, char *szBuffer);
ubiU32 GetWindowsDirectoryA(char *szBuffer, ubiU32 ulSize);
ubiU32 GetPrivateProfileStringA(const char *szSection, const char *szKey, const char *szDefault, char *szResult,
                                ubiU32 ulSize, const char *szFileName);
void *GetModuleHandleA(const char *szModule);
ubiS32 QueryPerformanceCounter(void *p_stCount);
ubiS32 QueryPerformanceFrequency(void *p_stFrequency);
char *strupr(char *szString);
char *itoa(int iValue, char *szDst, int iRadix);
void *ShellExecuteA(void *hWnd, const char *szOperation, const char *szFile, const char *szParameters,
                    const char *szDirectory, ubiS32 lShowCmd);
/* (lot ia, vague 6) base de registres, chaînes Win32, lancement d'un programme */
ubiS32 RegOpenKeyExA(void *hKey, const char *szSubKey, ubiU32 ulOptions, ubiU32 ulSamDesired, void **p_hResult);
ubiS32 RegQueryValueA(void *hKey, const char *szSubKey, char *szValue, ubiS32 *p_lSize);
ubiS32 RegCloseKey(void *hKey);
char *lstrcpyA(char *szDst, const char *szSrc);
char *lstrcatA(char *szDst, const char *szSrc);
ubiS32 lstrlenA(const char *szString);
ubiU32 WinExec(const char *szCommandLine, ubiU32 ulShowCmd);

/* Ajouts du lot jeu (messages de fenêtre) */
typedef struct R3_MSG {
    void *hWnd;
    ubiU32 uiMessage;
    ubiU32 wParam;
    ubiS32 lParam;
    ubiU32 ulTime;
    ubiS32 a_lPoint[2];
} R3_MSG;
ubiS32 PeekMessageA(R3_MSG *p_stMsg, void *hWnd, ubiU32 uiFilterMin, ubiU32 uiFilterMax, ubiU32 uiRemove);
ubiS32 TranslateMessage(const R3_MSG *p_stMsg);
ubiS32 DispatchMessageA(const R3_MSG *p_stMsg);
/* (lot jeu) entrées-sorties de bas niveau de la MSL, fin du programme, priorité des fils */
ubiS32 _open(const char *szName, ubiS32 lMode, ...);   /* troisième argument : droits (facultatif) */
ubiS32 _read(ubiS32 hFile, void *p_vDst, ubiU32 ulSize);
ubiS32 _close(ubiS32 hFile);
ubiS32 __msl_filelength(ubiS32 hFile);
ubiS32 _filelength(ubiS32 hFile);
char *strtok(char *szString, const char *szSeparators);
char *getcwd(char *szBuffer, R3_size_t ulSize);
void exit(int iStatus);
ubiS32 SetThreadPriority(void *hThread, ubiS32 lPriority);
void *CreateThread(void *p_stAttributes, ubiU32 ulStackSize, void (*p_fnStart)(void *), void *p_vParameter,
                   ubiU32 ulFlags, ubiU32 *p_ulThreadId);
ubiU32 ResumeThread(void *hThread);
ubiU32 SuspendThread(void *hThread);           /* (lot divers, vague 7) */
ubiS32 CloseHandle(void *hObject);             /* (lot divers, vague 7 : procédure de la fenêtre) */
void PostQuitMessage(ubiS32 lExitCode);
ubiS32 DefWindowProcA(void *hWnd, ubiU32 uiMessage, ubiU32 wParam, ubiS32 lParam);
ubiU32 GetModuleFileNameA(void *hModule, char *szFileName, ubiU32 ulSize);
ubiS32 SetCurrentDirectoryA(const char *szPath);
ubiS32 GetCursorPos(ubiS32 *a2_lPoint);            /* POINT : x, y */
ubiS32 SetCursorPos(ubiS32 lX, ubiS32 lY);
typedef struct R3_WIN32_FIND_DATAA {          /* WIN32_FIND_DATAA (320 octets) */
    ubiU32 ulFileAttributes;                  /* +0x00 */
    ubiU8 aUnknown04[0x2c - 0x04];
    char szFileName[260];                     /* +0x2c */
    char szAlternateFileName[14];             /* +0x130 */
    ubiU8 aPad13e[2];
} R3_WIN32_FIND_DATAA;
void *FindFirstFileA(const char *szPattern, R3_WIN32_FIND_DATAA *p_stData);
ubiS32 FindNextFileA(void *hFind, R3_WIN32_FIND_DATAA *p_stData);
ubiS32 FindClose(void *hFind);
ubiS32 GetVolumeInformationA(const char *szRootPath, char *szVolumeName, ubiU32 ulVolumeNameSize,
                             ubiU32 *p_ulSerialNumber, ubiU32 *p_ulMaxComponentLength, ubiU32 *p_ulFlags,
                             char *szFileSystemName, ubiU32 ulFileSystemNameSize);
ubiU32 GetPrivateProfileIntA(const char *szSection, const char *szKey, ubiS32 lDefault, const char *szFileName);
ubiS32 WritePrivateProfileStringA(const char *szSection, const char *szKey, const char *szValue,
                                  const char *szFileName);

/* Ajouts du lot affichage (synchronisation, D3DX et OpenGL du portage IndirectX) */
ubiU32 WaitForSingleObject(void *hHandle, ubiU32 ulMilliseconds);
ubiS32 ReleaseSemaphore(void *hSemaphore, ubiS32 lReleaseCount, ubiS32 *p_lPreviousCount);
ubiS32 D3DXGetErrorStringA(ubiS32 hResult, char *szBuffer, ubiU32 ulSize);
ubiS32 GetWindowRect(void *hWnd, ubiS32 *a4_lRect);     /* RECT : gauche, haut, droite, bas */
void glPixelStorei(ubiU32 ePName, ubiS32 lParam);
ubiS32 gluScaleImage(ubiU32 eFormat, ubiS32 lWidthIn, ubiS32 lHeightIn, ubiU32 eTypeIn, const void *p_vDataIn,
                     ubiS32 lWidthOut, ubiS32 lHeightOut, ubiU32 eTypeOut, void *p_vDataOut);
ubiS32 D3DXCreateTexture(void *p_stDevice, ubiU32 ulWidth, ubiU32 ulHeight, ubiU32 ulMipLevels, ubiU32 ulUsage,
                         ubiU32 eFormat, ubiU32 ePool, void *p_p_stTexture);
ubiS32 D3DXCreateTextureFromFileA(void *p_stDevice, const char *szFileName, void *p_p_stTexture);
ubiS32 D3DXLoadSurfaceFromMemory(void *p_stDstSurface, const void *p_stDstPalette, const void *p_stDstRect,
                                 const void *p_vSrcMemory, ubiU32 eSrcFormat, ubiU32 ulSrcPitch,
                                 const void *p_stSrcPalette, const void *p_stSrcRect, ubiU32 ulFilter,
                                 ubiU32 ulColorKey);

/* Ajouts du lot systeme (mémoire globale, boîte de message, clavier, DirectInput, fichiers, conversions) */
void *GlobalAlloc(ubiU32 ulFlags, ubiU32 ulBytes);
void *GlobalFree(void *hMem);
ubiS32 MessageBoxA(void *hWnd, const char *szText, const char *szCaption, ubiU32 ulType);
ubiS16 GetAsyncKeyState(ubiS32 lVirtualKey);
ubiS16 GetKeyState(ubiS32 lVirtualKey);
ubiU32 MapVirtualKeyExA(ubiU32 ulCode, ubiU32 ulMapType, void *hKeyboardLayout);
ubiS32 ToAsciiEx(ubiU32 ulVirtualKey, ubiU32 ulScanCode, const ubiU8 *p_ucKeyState, ubiU16 *p_uwChar,
                 ubiU32 ulFlags, void *hKeyboardLayout);
ubiS32 GetKeyboardLayoutNameA(char *szLayoutName);
void *LoadKeyboardLayoutA(const char *szLayoutName, ubiU32 ulFlags);
ubiS32 DirectInput8Create(void *hInstance, ubiU32 ulVersion, const void *p_stRefIID, void **p_p_vOut,
                          void *p_vOuter);
ubiS32 time(ubiS32 *p_lTime);
char *ctime(const ubiS32 *p_lTime);           /* lot menus, vague 8 (time_t de la MSL : 32 bits) */
double difftime(ubiS32 lTime1, ubiS32 lTime0);
ubiU32 strtoul(const char *szString, char **p_szEnd, int iBase);
double atof(const char *szString);
int mkdir(const char *szPath, ...);
int chdir(const char *szPath);
int _access(const char *szPath, int iMode);

/* Ajouts du lot sav (fichiers de sauvegarde). Méthodes STATIQUES de classes C++ des bibliothèques du portage
 * (noms d'import décorés : voir ALIASES de tools/imports.py), écrites ici comme des fonctions C.
 * CByteSwap (ZonicLib) convertit entre l'ordre des octets de l'hôte et le PETIT-BOUTISTE des fichiers du PC : sur
 * Mac (gros-boutiste) elle retourne les octets, sur un hôte petit-boutiste elle ne ferait rien. */
/* CByteSwap::ByteSwapDataBlock : lCount éléments de lSize octets à partir de p_vData, chacun retourné sur place si
 * lSize vaut 2, 3, 4 ou 8 (autres tailles, dont 1 : inchangés ; ZonicLib 0x93ee0) */
void R3_ByteSwapDataBlock(void *p_vData, ubiS32 lSize, ubiS32 lCount);
/* CByteSwap::ApplyTemplate : retourne les champs de lCount structures consécutives d'après un gabarit (suite de
 * mots décrivant chaque champ : type, taille, nombre ; voir tools/templates.py) ; lDepth : profondeur d'appel pour
 * le journal de la bibliothèque (0 ; ZonicLib 0x94130) */
void R3_ByteSwapApplyTemplate(void *p_vData, const ubiS32 *p_lTemplate, ubiS32 lCount, ubiS32 lDepth);
/* CByteSwap::fread : fread, puis R3_ByteSwapDataBlock(p_vDst, ulSize, ulCount) ; rend le résultat de fread
 * (ZonicLib 0x94090) */
R3_size_t R3_ByteSwapFread(void *p_vDst, R3_size_t ulSize, R3_size_t ulCount, R3_FILE *p_stFile);
/* MacDoze::_unlink : efface un fichier (chemin à la Windows, converti par le portage) ; 0 si réussi */
int R3_Unlink(const char *szPath);
int fileno(R3_FILE *p_stFile);
int fstat(int iFile, void *p_stStat);       /* struct stat de la MSL (contenu non lu par le jeu) */

/* Ajouts du lot moteur, vague 7 (texte dessiné sur la fenêtre par fn_vFirstInitEngine) */
typedef struct R3_RECT {
    ubiS32 lLeft, lTop, lRight, lBottom;
} R3_RECT;
void *GetDC(void *hWnd);
ubiS32 ReleaseDC(void *hWnd, void *hDC);
ubiU32 SetTextColor(void *hDC, ubiU32 ulColor);
ubiS32 DrawTextA(void *hDC, const char *szText, ubiS32 lCount, R3_RECT *p_stRect, ubiU32 ulFormat);

/* Ajouts du lot mec_divers, vague 8 (fenêtre principale : titre, focus, image « restauration des données ») */
typedef struct R3_PAINTSTRUCT {
    void *hDC;
    ubiS32 bErase;
    R3_RECT stPaint;
    ubiS32 bRestore;
    ubiS32 bIncUpdate;
    ubiU8 a32_ucReserved[32];
} R3_PAINTSTRUCT;
typedef struct R3_BITMAP {
    ubiS32 lType;
    ubiS32 lWidth;
    ubiS32 lHeight;
    ubiS32 lWidthBytes;
    ubiU16 uwPlanes;
    ubiU16 uwBitsPixel;
    void *p_vBits;
} R3_BITMAP;
void *BeginPaint(void *hWnd, R3_PAINTSTRUCT *p_stPaint);
ubiS32 EndPaint(void *hWnd, const R3_PAINTSTRUCT *p_stPaint);
void *CreateCompatibleDC(void *hDC);
ubiS32 DeleteDC(void *hDC);
void *SelectObject(void *hDC, void *hObject);
ubiS32 GetObjectA(void *hObject, ubiS32 lSize, void *p_vObject);
ubiS32 BitBlt(void *hDstDC, ubiS32 lX, ubiS32 lY, ubiS32 lWidth, ubiS32 lHeight, void *hSrcDC, ubiS32 lSrcX,
              ubiS32 lSrcY, ubiU32 ulRop);
ubiS32 SetWindowTextA(void *hWnd, const char *szText);
ubiS32 UpdateWindow(void *hWnd);
ubiS32 SetForegroundWindow(void *hWnd);
ubiS32 GetClientRect(void *hWnd, R3_RECT *p_stRect);

/* Ajouts du lot moteur, vague 11 : classes C++ des bibliothèques du portage Mac (ZonicLib, MacDoze, IndirectX).
 * tools/imports.py n'a pas d'alias pour elles : chaque nom lisible ci-dessous est une macro vers le nom d'import
 * décoré (identifiant C valide), que le banc sert comme les autres imports. Méthodes statiques : appel C ordinaire ;
 * méthodes d'instance : « this » en premier paramètre (méthode const qui rend un objet : adresse du résultat, puis
 * this). Une version native fournira ces services par sa couche de portage. */
/* Données importées des bibliothèques : le code les lit par leur entrée du TOC (pointeur relogé au chargement vers
 * la variable de la bibliothèque), enregistrée comme globale du jeu. MSL (Mac) : type et créateur des fichiers créés
 * par fopen (src/fil/globals.tsv) ; CString::smDefaultTextEncoding (src/main/globals.tsv). */
extern ubiU32 *const R3_g_p_ulFileType;              /* _ftype */
extern ubiU32 *const R3_g_p_ulFileCreator;           /* _fcreator */
extern const ubiU32 *const R3_g_p_ulCStringDefaultTextEncoding;
/* MacDoze::_findfirst / _findnext / _findclose : recherche de fichiers à la Windows (-1 : aucun / fin ; p_stFindData :
 * _finddata_t, src/fil/fil.h) */
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_FindFirst _findfirst__7MacDozeFPCcP11_finddata_t
#endif
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_FindNext _findnext__7MacDozeFlP11_finddata_t
#endif
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_FindClose _findclose__7MacDozeFl
#endif
ubiS32 R3_FindFirst(const char *szPattern, void *p_stFindData);
ubiS32 R3_FindNext(ubiS32 lHandle, void *p_stFindData);
ubiS32 R3_FindClose(ubiS32 lHandle);

/* CTimeUtilities::GetTimeInUS : heure en microsecondes (64 bits) */
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_GetTimeInUS GetTimeInUS__14CTimeUtilitiesFv
#endif
unsigned long long R3_GetTimeInUS(void);

/* IndirectX::IdxSystem::SetMode / IsInMode : modes du système d'affichage du portage (valeurs : voir appelants) */
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_IdxSetMode SetMode__Q29IndirectX9IdxSystemFQ29IndirectX7IdxModeQ29IndirectX7IdxMode
#endif
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_IdxIsInMode IsInMode__Q29IndirectX9IdxSystemFQ29IndirectX7IdxMode
#endif
void R3_IdxSetMode(ubiU32 eModeToSet, ubiU32 eModeToClear);
ubiU8 R3_IdxIsInMode(ubiU32 eMode);

/* Options vidéo du portage (VideoOptions, 24 octets d'après la pile des appelants ; champs lus seulement) */
typedef struct R3_tdstVideoOptions {
    ubiU32 ulUnknown00;
    ubiU32 ulWidth;                           /* +0x04 (supposé) recopié de R3_tdstResInfo.ulUnknown08 */
    ubiU32 ulHeight;                          /* +0x08 (supposé) recopié de R3_tdstResInfo.ulUnknown04 */
    ubiU32 ulBitDepth;                        /* +0x0c 32 ou 16 */
    ubiU32 ulUnknown10;
    ubiU32 ulUnknown14;                       /* +0x14 première valeur de la page des options vidéo */
} R3_tdstVideoOptions;
/* Résolution (ResInfo ; taille inconnue, au plus 72 octets d'après la pile de SaveMacVideoOptions) */
typedef struct R3_tdstResInfo {
    ubiU32 ulUnknown00;
    ubiU32 ulUnknown04;                       /* recopié dans R3_tdstVideoOptions.ulHeight */
    ubiU32 ulUnknown08;                       /* recopié dans R3_tdstVideoOptions.ulWidth */
    ubiU8 aUnknown0c[72 - 0x0c];
} R3_tdstResInfo;
/* CDisplayManager::GetResolution : résolution n° ulIndex */
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_GetResolution GetResolution__15CDisplayManagerFUlR7ResInfo
#endif
ubiU8 R3_GetResolution(ubiU32 ulIndex, R3_tdstResInfo *p_stResInfo);    /* faux : pas de telle résolution */

/* CMacGame : objet de l'application ; table de méthodes virtuelles (entrées 12, 15 et 16 seulement utilisées) */
typedef struct R3_CMacGame R3_CMacGame;
typedef struct R3_tdstCMacGameVTable {
    void *a_pvUnknown[12];
    /* +0x30 chemin d'un dossier désigné par un code de type (« cdpt » : dossier des vidéos ; supposé) ;
     * VIDSPE_fn_vPlayVideoNow (vague 14) */
    const char *(*p_fnGetFolderPath)(R3_CMacGame *p_stThis, ubiU32 ulFolderType);
    void *a_pvUnknown34[2];
    void (*p_fnLoadDisplayOptions)(R3_CMacGame *p_stThis, R3_tdstVideoOptions *p_stOptions);  /* +0x3c (supposé) */
    void (*p_fnSaveDisplayOptions)(R3_CMacGame *p_stThis, R3_tdstVideoOptions *p_stOptions);  /* +0x40 (supposé) */
} R3_tdstCMacGameVTable;
R3_CHECK_OFFSET(R3_tdstCMacGameVTable, p_fnLoadDisplayOptions, 0x3c);
struct R3_CMacGame {
    const R3_tdstCMacGameVTable *p_stVTable;
};
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_GetMacGame GetMacGame__8CMacGameFv
#endif
R3_CMacGame *R3_GetMacGame(void);

/* CString (ZonicLib) : chaîne large (std::wstring) et table de méthodes ; 16 octets d'après la pile des appelants.
 * Les appelants construisent des CString temporaires et les détruisent en ligne : table de méthodes de la classe
 * de base (R3_g_stCStringVTable, dans les données du jeu), ReleaseBuffer, puis destructeur de std::wstring
 * (code de la bibliothèque standard lié au jeu). */
typedef struct R3_tdstWStringRep {
    ubiU32 ulSize;                            /* +0x00 nombre de caractères */
    ubiU32 ulUnknown04;
    ubiU32 ulRefCount;                        /* +0x08 références (0 compté comme 1) */
    const ubiU16 *p_wData;                    /* +0x0c caractères */
} R3_tdstWStringRep;
typedef struct R3_CString {
    R3_tdstWStringRep *p_stRep;               /* +0x00 std::wstring */
    const void *p_vVTable;                    /* +0x04 */
    ubiU8 aUnknown08[8];
} R3_CString;
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_CString_Construct __ct__7CStringFPCclUl
#endif
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_CString_ReleaseBuffer ReleaseBuffer__7CStringCFv
#endif
void R3_CString_Construct(R3_CString *p_stThis, const char *szText, ubiS32 lLength, ubiU32 ulEncoding);
void R3_CString_ReleaseBuffer(R3_CString *p_stThis);
extern const void *const R3_g_stCStringVTable[2];       /* dans les données du jeu (src/main/globals.tsv) */
/* std::wstring::compare(pos, n1, s, n2) const (0x163cb0) : fonction du fragment, au nom tronqué par la table de
 * traceback (« CFUlUlPCwUl ») ; le destructeur de std::wstring (0x2660, nom « Fv » partagé par 265 fonctions) est
 * écrit en C par ses appelants (src/main/cstring_v11.h) */
#ifndef R3_NATIVE /* banc : nom (tronqué) de la fonction du fragment ; en natif, port/cpp_classes.c */
#define R3_WString_Compare CFUlUlPCwUl
#endif
ubiS32 R3_WString_Compare(const R3_CString *p_stThis, ubiU32 ulPos, ubiU32 ulCount, const ubiU16 *p_wText,
                          ubiU32 ulTextCount);
/* CMacGame::GetGameFlag : valeur d'un réglage du jeu (Rayman 3 Preferences) ; CMacGame::GetLanguageCode : code de
 * la langue choisie (« 00 » anglais, « 01 » français…) */
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_GetGameFlag GetGameFlag__8CMacGameFRC7CString
#endif
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_GetLanguageCode GetLanguageCode__8CMacGameCFv
#endif
ubiS32 R3_GetGameFlag(const R3_CString *p_stName);
void R3_GetLanguageCode(R3_CString *p_stResult, const R3_CMacGame *p_stThis);

/* Ajouts du lot menus_barres, vague 12. CMemBuffer (ZonicLib) : tampon mémoire extensible (12 octets d'après les
 * données du jeu) ; GrowBufferToSize rend faux si l'allocation échoue. Objet statique d'une fonction : construit
 * au premier appel, destructeur inscrit par __register_global_object (MSL) avec l'entrée du TOC du destructeur
 * importé (R3_g_p_fnCMemBufferDestructor, src/sct/globals.tsv). */
#ifndef R3_NATIVE
typedef struct R3_CMemBuffer {
    ubiU8 aUnknown00[12];
} R3_CMemBuffer;
#else
/* portage natif : port/cpp_classes.c (pointeur 8 octets) */
typedef struct R3_CMemBuffer {
    void *p_vData;
    ubiU32 ulSize, ulGrowBy;
} R3_CMemBuffer;
#endif
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_CMemBuffer_Construct __ct__10CMemBufferFUlUl
#endif
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_CMemBuffer_GrowBufferToSize GrowBufferToSize__10CMemBufferFUlb
#endif
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_CMemBuffer_GetBufferData GetBufferData__10CMemBufferCFUl
#endif
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_RegisterGlobalObject __register_global_object
#endif
void R3_CMemBuffer_Construct(R3_CMemBuffer *p_stThis, ubiU32 ulSize, ubiU32 ulGrowBy);
ubiU8 R3_CMemBuffer_GrowBufferToSize(R3_CMemBuffer *p_stThis, ubiU32 ulSize, ubiU8 bKeepData);
void *R3_CMemBuffer_GetBufferData(const R3_CMemBuffer *p_stThis, ubiU32 ulOffset);
void R3_RegisterGlobalObject(void *p_vObject, void *p_fnDestructor, void *p_vRecord);
extern void *const R3_g_p_fnCMemBufferDestructor;
/* CDisplayManager::GetResolutionCount : nombre de résolutions (rangs de R3_GetResolution) ; CTextUtilities::
 * GetLocalisedIndString (statique) : chaîne n° wIndex de la ressource de textes wTable, rendue par valeur (adresse du
 * résultat en premier) ; CString::GetISO_8859_1 / GetNarrow : texte 8 bits de la chaîne (tampon interne) ;
 * CMacGame::GetGameVersion (statique) : version du jeu. Destructeur de CString du jeu (0xa10, vecteur de transition
 * dans les données) : entrée du TOC R3_g_p_fnCStringDestructor (src/m2d/globals.tsv). */
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_GetResolutionCount GetResolutionCount__15CDisplayManagerFv
#endif
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_GetLocalisedIndString GetLocalisedIndString__14CTextUtilitiesFss
#endif
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_CString_GetISO_8859_1 GetISO_8859_1__7CStringCFv
#endif
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_CString_GetNarrow GetNarrow__7CStringCFUl
#endif
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_GetGameVersion GetGameVersion__8CMacGameFv
#endif
ubiS32 R3_GetResolutionCount(void);
void R3_GetLocalisedIndString(R3_CString *p_stResult, ubiS16 wTable, ubiS16 wIndex);
const char *R3_CString_GetISO_8859_1(const R3_CString *p_stThis);
const char *R3_CString_GetNarrow(const R3_CString *p_stThis, ubiU32 ulEncoding);
void R3_GetGameVersion(R3_CString *p_stResult);
extern void *const R3_g_p_fnCStringDestructor;
/* Ajout du lot ago_fx, vague 12. __construct_array (bibliothèque C++ de CodeWarrior) : construit ulCount éléments de
 * ulSize octets à p_vArray avec le constructeur p_fnConstruct (vecteurs de transition des constructeur et destructeur
 * de l'élément, le destructeur servant au nettoyage d'une exception). */
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_ConstructArray __construct_array
#endif
void R3_ConstructArray(void *p_vArray, void *p_fnConstruct, void *p_fnDestruct, R3_size_t ulSize, R3_size_t ulCount);
/* Ajout du lot ago3_a, vague 13. __destroy_arr : détruit ulCount éléments de ulSize octets à p_vArray (du dernier au
 * premier) avec le destructeur p_fnDestruct (vecteur de transition). */
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_DestroyArray __destroy_arr
#endif
void R3_DestroyArray(void *p_vArray, void *p_fnDestruct, R3_size_t ulSize, R3_size_t ulCount);

/* Ajouts du lot derniers, vague 14 : création de l'affichage (GLI_fn_hInitialize3DEnvironment, GLI_DRV_xInitDriver,
 * GLI_fnv_SetModeByString), curseur (GAMITF), vidéos (VIDSPE_fn_vPlayVideoNow).
 * CMacGame::GetFullScreen : vrai si le jeu est réglé en plein écran ; CMacGame::PositionGameWindow (statique : appelée
 * sans objet) : place la fenêtre du jeu ; CMacGame::DoErrorDialog : boîte d'erreur n° ulCode avec deux textes (le jeu
 * appelle ensuite ExitToShell) ; CMacGame::GetGameWindow (statique) : fenêtre Mac du jeu (WindowRef, NULL : aucune).
 * MacDoze::ShowWindow / GetWindowRef / SetCursor / ShowCursor : équivalents Win32 du portage (HWND, HCURSOR) ;
 * GetWindowRef rend la fenêtre Mac (WindowRef) d'un HWND. */
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_CMacGame_GetFullScreen GetFullScreen__8CMacGameFv
#endif
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_CMacGame_PositionGameWindow PositionGameWindow__8CMacGameFv
#endif
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_CMacGame_DoErrorDialog DoErrorDialog__8CMacGameFUlRC7CStringRC7CString
#endif
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_CMacGame_GetGameWindow GetGameWindow__8CMacGameFv
#endif
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_MacDoze_ShowWindow ShowWindow__7MacDozeFPQ27MacDoze6HWND__i
#endif
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_MacDoze_GetWindowRef GetWindowRef__7MacDozeFPQ27MacDoze6HWND__
#endif
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_MacDoze_SetCursor SetCursor__7MacDozeFPQ27MacDoze9HCURSOR__
#endif
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_MacDoze_ShowCursor ShowCursor__7MacDozeFi
#endif
ubiU8 R3_CMacGame_GetFullScreen(R3_CMacGame *p_stThis);
void R3_CMacGame_PositionGameWindow(void);
void R3_CMacGame_DoErrorDialog(R3_CMacGame *p_stThis, ubiU32 ulCode, const R3_CString *p_stText1,
                               const R3_CString *p_stText2);
void *R3_CMacGame_GetGameWindow(void);
ubiS32 R3_MacDoze_ShowWindow(void *hWnd, ubiS32 lCmdShow);
void *R3_MacDoze_GetWindowRef(void *hWnd);
void *R3_MacDoze_SetCursor(void *hCursor);
ubiS32 R3_MacDoze_ShowCursor(ubiS32 bShow);
/* Services Mac (Toolbox) : SelectWindow (fenêtre au premier plan), ExitToShell (quitte le jeu, ne revient pas),
 * GetWindowPort / GetPortBounds (rectangle de la fenêtre, Rect Mac : haut, gauche, bas, droite en 16 bits) */
void SelectWindow(void *p_stWindow);
void ExitToShell(void);
void *GetWindowPort(void *p_stWindow);
void *GetPortBounds(void *p_stPort, void *p_stRect);
/* Services Win32 et Direct3D du portage */
ubiS32 ClipCursor(const R3_RECT *p_stRect);      /* NULL : curseur libre */
void *LoadCursorA(void *hInstance, ubiU32 ulCursorName);
void *SetFocus(void *hWnd);
ubiS32 SystemParametersInfoA(ubiU32 ulAction, ubiU32 ulParam, void *p_vParam, ubiU32 ulWinIni);
void *Direct3DCreate8(ubiU32 ulSDKVersion);      /* IDirect3D8* (src/gli/gli_dx8.h), NULL si échec */
ubiS32 D3DXLoadSurfaceFromSurface(void *p_stDstSurface, const void *p_stDstPalette, const void *p_stDstRect,
                                  void *p_stSrcSurface, const void *p_stSrcPalette, const void *p_stSrcRect,
                                  ubiU32 ulFilter, ubiU32 ulColorKey);
/* Vidéos (VIDSPE_fn_vPlayVideoNow, src/vid/vid_play_v14.c, natif seulement). CFile (ZonicLib, 80 octets d'après la
 * pile) : fichier désigné par un chemin ; CMacFilePath (16 octets) : chemin à la Windows converti en chemin Mac.
 * Méthodes qui rendent une CString : adresse du résultat, puis this. Destructeurs : drapeau -1 (ne libère pas
 * l'objet). CQuickTimeUtilities::PlayMovie (statique) : joue la vidéo dans la fenêtre, sur le rectangle, booléen
 * de rôle inconnu (supposé d'abord : lecture interruptible ; démenti : Ubi et feral, à faux, se passent dans
 * l'original), p_fnStop l'interrompt (StopMovieOnMouseOrKeyboard : souris ou clavier) ; rend quand elle est finie. */
typedef struct R3_CFile {
    ubiU8 aUnknown00[80];
} R3_CFile;
typedef struct R3_CMacFilePath {
    ubiU8 aUnknown00[16];
} R3_CMacFilePath;
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_CFile_Construct __ct__5CFileFv
#define R3_CFile_ConstructFromPath __ct__5CFileFRC7CString
#define R3_CFile_ConstructCopy __ct__5CFileFRC5CFile
#define R3_CFile_Destroy __dt__5CFileFv
#define R3_CFile_Assign __as__5CFileFRC5CFile
#define R3_CFile_Reset Reset__5CFileFv
#define R3_CFile_StripExtension StripExtension__5CFileFv
#define R3_CFile_SetExtension SetExtension__5CFileFRC7CString
#define R3_CFile_SpecifyAsParent SpecifyAsParent__5CFileFv
#define R3_CFile_GetFullPath GetFullPath__5CFileCF14CFURLPathStyle
#define R3_CFile_SetFullPath SetFullPath__5CFileFRC7CString
#define R3_CFile_GetFilename GetFilename__5CFileCFb
#define R3_CFile_FileExists FileExists__5CFileCFv
#define R3_CMacFilePath_Construct __ct__12CMacFilePathFPCcQ212CMacFilePath15ConvertPathMode
#define R3_CMacFilePath_Destroy __dt__12CMacFilePathFv
#define R3_CMacFilePath_GetMacPath GetMacPath__12CMacFilePathCFv
#define R3_CString_Format Format__7CStringFPCce
#define R3_CQuickTimeUtilities_PlayMovie PlayMovie__19CQuickTimeUtilitiesFRC5CFileP15OpaqueWindowPtrRC4RectbPFv_b
#define R3_CQuickTimeUtilities_StopMovieOnMouseOrKeyboard StopMovieOnMouseOrKeyboard__19CQuickTimeUtilitiesFv
#endif
void R3_CFile_Construct(R3_CFile *p_stThis);
void R3_CFile_ConstructFromPath(R3_CFile *p_stThis, const R3_CString *p_stPath);
void R3_CFile_ConstructCopy(R3_CFile *p_stThis, const R3_CFile *p_stOther);
void R3_CFile_Destroy(R3_CFile *p_stThis, ubiS16 wFlags);
R3_CFile *R3_CFile_Assign(R3_CFile *p_stThis, const R3_CFile *p_stOther);
void R3_CFile_Reset(R3_CFile *p_stThis);
void R3_CFile_StripExtension(R3_CFile *p_stThis);
void R3_CFile_SetExtension(R3_CFile *p_stThis, const R3_CString *p_stExtension);
void R3_CFile_SpecifyAsParent(R3_CFile *p_stThis);               /* le fichier désigne son dossier parent */
void R3_CFile_GetFullPath(R3_CString *p_stResult, const R3_CFile *p_stThis, ubiU32 ePathStyle);
void R3_CFile_SetFullPath(R3_CFile *p_stThis, const R3_CString *p_stPath);
void R3_CFile_GetFilename(R3_CString *p_stResult, const R3_CFile *p_stThis, ubiU8 bWithExtension);
ubiU8 R3_CFile_FileExists(const R3_CFile *p_stThis);
void R3_CMacFilePath_Construct(R3_CMacFilePath *p_stThis, const char *szPath, ubiU32 eConvertMode);
void R3_CMacFilePath_Destroy(R3_CMacFilePath *p_stThis, ubiS16 wFlags);
const char *R3_CMacFilePath_GetMacPath(const R3_CMacFilePath *p_stThis);
void R3_CString_Format(R3_CString *p_stThis, const char *szFormat, ...);
ubiU8 R3_CQuickTimeUtilities_PlayMovie(const R3_CFile *p_stMovie, void *p_stWindow, const void *p_stRect,
                                        ubiU8 bUnknown, ubiU8 (*p_fnStop)(void));
ubiU8 R3_CQuickTimeUtilities_StopMovieOnMouseOrKeyboard(void);
/* std::wstring de la bibliothèque standard de CodeWarrior liée au jeu (code du fragment, noms de gabarits sans
 * identifiant C : pas de raccord au banc ; en natif, port/cpp_classes.c) ; la std::wstring est le premier champ de
 * R3_CString (p_stRep) : constructeurs depuis un texte large (0x170b30) et vide (0x170e70), copie (0x170c90),
 * concaténation (operator+, 0x170290 : résultat en premier) et assign(chaîne, pos, n) (0x1705f0). */
void R3_WString_Construct(R3_CString *p_stThis, const ubiU16 *p_wText);
void R3_WString_ConstructEmpty(R3_CString *p_stThis);
void R3_WString_ConstructCopy(R3_CString *p_stThis, const R3_CString *p_stOther);
void R3_WString_Concat(R3_CString *p_stResult, const R3_CString *p_stLeft, const R3_CString *p_stRight);
void R3_WString_Assign(R3_CString *p_stThis, const R3_CString *p_stOther, ubiU32 ulPos, ubiU32 ulCount);

/* Ajouts du lot demarrage, vague 16 : points d'entrée du jeu (WinMain, fn_b_WinMain_CreateMainWindow, src/main/
 * main_v16.c). Services Win32 du portage : répertoire courant, sémaphore et mutex nommés (instance unique : erreur
 * ERROR_ALREADY_EXISTS), mode d'erreur, icône, classe et création de la fenêtre (WNDCLASSA, 40 octets sur PowerPC).
 * CMacGame::SetGameWindow (statique) : fenêtre Mac (WindowRef) du jeu ; CDisplayManager::GetCurrentResolution
 * (statique) : remplit la résolution courante (ResInfo : 56 octets au plus d'après la pile de WinMain). */
typedef struct R3_WNDCLASSA {
    ubiU32 ulStyle;
    ubiS32 (*p_fnWndProc)(void *hWnd, ubiU32 ulMessage, ubiU32 ulWParam, ubiS32 lLParam);
    ubiS32 lClassExtra;
    ubiS32 lWindowExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hBackground;                        /* HBRUSH ou couleur système + 1 */
    const char *szMenuName;
    const char *szClassName;
} R3_WNDCLASSA;
ubiU32 GetCurrentDirectoryA(ubiU32 ulBufferSize, char *szBuffer);
void *CreateSemaphoreA(void *p_stAttributes, ubiS32 lInitialCount, ubiS32 lMaximumCount, const char *szName);
void *CreateMutexA(void *p_stAttributes, ubiS32 bInitialOwner, const char *szName);
ubiU32 GetLastError(void);
ubiU32 SetErrorMode(ubiU32 ulMode);
void *LoadIconA(void *hInstance, ubiU32 ulIconName);
ubiU16 RegisterClassA(const R3_WNDCLASSA *p_stClass);   /* ATOM, 0 si échec */
void *CreateWindowExA(ubiU32 ulExStyle, const char *szClassName, const char *szWindowName, ubiU32 ulStyle,
                      ubiS32 lX, ubiS32 lY, ubiS32 lWidth, ubiS32 lHeight, void *hParent, void *hMenu,
                      void *hInstance, void *p_vParam);
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_CMacGame_SetGameWindow SetGameWindow__8CMacGameFP15OpaqueWindowPtrb
#endif
#ifndef R3_NATIVE /* banc : nom décoré de l'import ; en natif, port/ définit le nom lisible */
#define R3_CDisplayManager_GetCurrentResolution GetCurrentResolution__15CDisplayManagerFR7ResInfo
#endif
void R3_CMacGame_SetGameWindow(void *p_stWindow, ubiU8 bUnknown);
void R3_CDisplayManager_GetCurrentResolution(R3_tdstResInfo *p_stResInfo);

#endif
