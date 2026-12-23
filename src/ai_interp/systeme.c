/*
 * systeme.c — services du système vus du moteur : chemins de données (module DPT : écriture, dossier temporaire,
 * dossier des sauvegardes), chronomètres, heure et date, et quelques aides (strchr du portage Mac, « plantage »
 * volontaire). Globales : src/ai_interp/globals.tsv.
 *
 * EN: systeme.c — system services as seen by the engine: data paths (DPT module: writing, temporary folder, save
 * folder), timers, time and date, and a few helpers (strchr of the Mac port, deliberate "crash").
 * Globals: src/ai_interp/globals.tsv.
 */
#include "ai_interp.h"
#include "../platform/r3_port.h"
#include "../tmr/tmr.h"

/* ---- Chemins de données (module DPT) ---- | EN: ---- Data paths (DPT module) ---- */

/* Chemins rangés dans un même tampon de 1 Ko par chemin (voir aussi misc.c)
 * EN: Paths stored in one 1 KB buffer per path (see also misc.c) */
#define DPT_C_lGameDataPath 0
#define DPT_C_lEngineDLLPath 1024
#define DPT_C_lSaveGameDataPath 2048
#define DPT_C_lWorldDataPath 3072
#define DPT_C_lLevelsDataPath 4096
#define DPT_C_lSoundDataPath 5120
#define DPT_C_lVignettesDataPath 8192
#define DPT_C_lOptionsDataPath 9216
#define DPT_C_lTempDataPath 10240
#define DPT_C_lVideoDataPath 13312
#define DPT_C_ulPathSize 1024

extern char DPT_g_a_cDataPaths[];
extern char DPT_g_szSaveGameDataPath[];

/* 0x9f990 — dossier temporaire du système, sans séparateur final
 * EN: temporary folder of the system, without a trailing separator */
void fn_vComputeTempDataPath(void)
{
    char *szPath = &DPT_g_a_cDataPaths[DPT_C_lTempDataPath];

    GetTempPathA(DPT_C_ulPathSize, szPath);
    if (szPath[strlen(szPath) - 1] == '\\' || szPath[strlen(szPath) - 1] == '/')
        szPath[strlen(szPath) - 1] = 0;
}

/* 0x9fa60 */
void fn_vSetOptionsDataPath(char *szPath)
{
    strcpy(&DPT_g_a_cDataPaths[DPT_C_lOptionsDataPath], szPath);
}

/* 0x9fb00 */
void fn_vSetVignettesDataPath(char *szPath)
{
    strcpy(&DPT_g_a_cDataPaths[DPT_C_lVignettesDataPath], szPath);
}

/* 0x9fb60 */
void fn_vSetSoundDataPath(char *szPath)
{
    strcpy(&DPT_g_a_cDataPaths[DPT_C_lSoundDataPath], szPath);
}

/* 0x9fc00 */
void fn_vSetLevelsDataPath(char *szPath)
{
    strcpy(&DPT_g_a_cDataPaths[DPT_C_lLevelsDataPath], szPath);
}

/* 0x9fc60 */
void fn_vSetWorldDataPath(char *szPath)
{
    strcpy(&DPT_g_a_cDataPaths[DPT_C_lWorldDataPath], szPath);
}

/* 0x9fcc0 */
void fn_vSetVideoDataPath(char *szPath)
{
    strcpy(&DPT_g_a_cDataPaths[DPT_C_lVideoDataPath], szPath);
}

/* 0x9fd20 — dossier des sauvegardes : entrée « SaveDir » de la section « Rayman3 » de Ubi.ini (dans le dossier
 * Windows), par défaut le chemin déjà connu (« SaveGame » s'il est vide)
 * EN: save folder: "SaveDir" entry of the "Rayman3" section of Ubi.ini (in the Windows folder), by default the
 * already known path ("SaveGame" if it is empty) */
char *fn_szGetSaveGameDataPath(void)
{
    char szIniFile[DPT_C_ulPathSize];
    char *szDefault = &DPT_g_a_cDataPaths[DPT_C_lSaveGameDataPath];

    if (*szDefault == 0)
        strcpy(szDefault, "SaveGame");
    GetWindowsDirectoryA(szIniFile, DPT_C_ulPathSize);
    strcat(szIniFile, "/UbiSoft/Ubi.ini");
    GetPrivateProfileStringA("Rayman3", "SaveDir", szDefault, DPT_g_szSaveGameDataPath, DPT_C_ulPathSize,
                             szIniFile);
    return DPT_g_szSaveGameDataPath;
}

/* 0x9fdf0 */
void fn_vSetSaveGameDataPath(char *szPath)
{
    strcpy(&DPT_g_a_cDataPaths[DPT_C_lSaveGameDataPath], szPath);
}

/* 0x9fe90 — chemin du jeu, mis en majuscules | EN: game path, uppercased */
void fn_vSetGameDataPath(char *szPath)
{
    char *szGamePath = &DPT_g_a_cDataPaths[DPT_C_lGameDataPath];

    strcpy(szGamePath, szPath);
    strupr(szGamePath);
}

/* 0x9ff40 */
void fn_vSetEngineDLLPath(char *szPath)
{
    strcpy(&DPT_g_a_cDataPaths[DPT_C_lEngineDLLPath], szPath);
}

/* ---- Chronomètres ---- | EN: ---- Timers ---- */

#define TMR_C_wHighResolutionTimer 1        /* seul chronomètre géré : compteur de performance
                                             * EN: only timer handled: performance counter */

/* 0x1697f0 — attente active de ulMilliseconds | EN: busy wait of ulMilliseconds */
void fn_vTimerWait(ubiU32 ulMilliseconds)
{
    ubiU32 ulStart = timeGetTime();

    while (timeGetTime() - ulStart < ulMilliseconds) {
    }
}

/* 0x169870 */
void fn_vTimerGetCounter(ubiS16 wTimer, _stTimerCount *p_stCount)
{
    if (wTimer == TMR_C_wHighResolutionTimer)
        QueryPerformanceCounter(p_stCount);
}

/* 0x169950 — fréquence du compteur (mot faible du compteur de 64 bits), 0 si indisponible
 * EN: counter frequency (low word of the 64-bit counter), 0 if unavailable */
ubiU32 fn_ulTimerTickPerSecond(ubiS16 wTimer)
{
    _stTimerCount stFrequency;

    if (wTimer == TMR_C_wHighResolutionTimer && QueryPerformanceFrequency(&stFrequency) == 1)
        return stFrequency.ulLowPart;
    return 0;
}

/* ---- Divers ---- | EN: ---- Miscellaneous ---- */

/* 0x714b0 */
char *mac_strchr(char *szString, int iChar)
{
    return strchr(szString, iChar);
}

#define AI_C_ulCustomBitNoCrash 0x00010000u   /* bit personnalisé : perso épargné (supposé)
                                               * EN: custom bit: character spared (assumed) */

extern HIE_tdstSuperObject *GAM_g_hDynamicWorld;

/* 0x71500 — « plante » le jeu : décale les pointeurs d'intelligence et de variables de conception du n-ième perso
 * (n tiré au hasard) du monde dynamique qui ne porte pas le bit 16 ; reboucle sur les fils jusqu'à le trouver
 * EN: "crashes" the game: shifts the intelligence and design variable pointers of the n-th character (n drawn at
 * random) of the dynamic world that does not carry bit 16; loops back over the children until it is found */
void fn_vCrashTheGame(void)
{
    ubiS32 lCount = rand();
    HIE_tdstSuperObject *hFirst = GAM_g_hDynamicWorld->hFirstElement;
    HIE_tdstSuperObject *hChild;
    tdstEngineObject *p_stPerso;
    AI_tdstMind *p_stMind;

    for (;;) {
        for (hChild = hFirst; hChild != NULL; hChild = hChild->hNextBrother) {
            p_stPerso = M_hEngineObject(hChild);
            if (p_stPerso->h_StandardGame == NULL ||
                (p_stPerso->h_StandardGame->ulCustomBits & AI_C_ulCustomBitNoCrash) ||
                p_stPerso->h_Brain == NULL || (p_stMind = p_stPerso->h_Brain->p_stMind) == NULL)
                continue;
            if (lCount == 0) {
                p_stMind->p_stIntelligence = (tdstIntelligence *)((char *)p_stMind->p_stIntelligence + 96);
                p_stMind->p_stDsgMem = (tdstDsgMem *)((char *)p_stMind->p_stDsgMem + 120);
                return;
            }
            lCount--;
        }
    }
}

/* ---- Heure et date (champs « SystemTime » et « SystemDate » de l'IA) ----
 * EN: ---- Time and date (AI "SystemTime" and "SystemDate" fields) ---- */

#define AI_C_ucFieldDone 1

/* 0x6b090 — heure locale en millisecondes depuis minuit | EN: local time in milliseconds since midnight */
ubiU8 fn_ucGetFieldSystemTime(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    R3_SYSTEMTIME stTime;

    (void)hSO;
    GetLocalTime(&stTime);
    p_stParam->uParam.lValue = stTime.wMinute * 60000 + stTime.wHour * 3600000 + stTime.wSecond * 1000 +
                               stTime.wMilliseconds;
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return AI_C_ucFieldDone;
}

/* 0x6b1d0 — date locale en jours (mois de 31 jours, années de 372)
 * EN: local date in days (31-day months, 372-day years) */
ubiU8 fn_ucGetFieldSystemDate(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    R3_SYSTEMTIME stTime;

    (void)hSO;
    GetLocalTime(&stTime);
    p_stParam->uParam.lValue = stTime.wMonth * 31 + stTime.wYear * 372 + stTime.wDay;
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return AI_C_ucFieldDone;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
char DPT_g_szSaveGameDataPath[1024];   /* données+0x185dd8 */
#endif /* R3_NATIVE */
