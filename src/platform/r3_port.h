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

typedef unsigned long R3_size_t;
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

/* ---- Fichiers ---- */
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

#endif
