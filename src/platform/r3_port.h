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
char *strchr(const char *szString, int iChar);
char *strrchr(const char *szString, int iChar);
char *strstr(const char *szString, const char *szSearched);
int atoi(const char *szString);
long atol(const char *szString);
void *malloc(R3_size_t ulSize);
void free(void *p_vBlock);
void qsort(void *p_vBase, R3_size_t ulCount, R3_size_t ulSize, int (*p_fnCompare)(const void *, const void *));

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

#endif
