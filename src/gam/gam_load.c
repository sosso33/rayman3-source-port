/*
 * gam_load.c — module GAM : section critique du fil de transition, niveaux de chargement (simple, multijoueur),
 * fichier Ubi.ini, étiquette du CD, paramètres de la ligne de commande.
 * Globales : src/gam/globals.tsv.
 */
#include "gam.h"
#include "../platform/r3_port.h"

#define GAM_C_lNbLoadingLevels 2

/* Niveau de chargement : drapeaux de GAM_g_uwLoadingLevelFlags et nom (« S » : simple, « M » : multijoueur) */
typedef struct GAM_tdstLoadingLevel {
    ubiU16 uwFlags;                           /* +0x00 */
    char szName[2];                           /* +0x02 */
} GAM_tdstLoadingLevel;

extern tdstEngineStructure GAM_g_stEngineStructure;
extern ubiU16 GAM_g_uwLoadingLevelFlags;
extern GAM_tdstLoadingLevel GAM_g_a_stLoadingLevel[GAM_C_lNbLoadingLevels];
extern void *GAM_g_hTransitionThread;
extern R3_CRITICAL_SECTION GAM_g_stTransitionCriticalSection;
extern char GAM_g_szCDLabel[];
extern char GAM_g_szCDRootPath[];
extern ubiU8 GAM_g_bFirstLevelFromCommandLine;
/* Chaînes de la section de code */
extern char GAM_g_szEmptyString[];          /* "" */
extern char GAM_g_szLoadingLevelSimple[];   /* "S" */
extern char GAM_g_szLoadingLevelMulti[];    /* "M" */
extern char GAM_g_szUbiIniFile[];           /* "/UbiSoft/Ubi.ini" */
extern char GAM_g_szLevelParameter[];       /* "-level:" */
extern char GAM_g_szFmtString[];            /* "%s" */
extern char GAM_g_szNoGraphicsDll[];        /* "Graphics Dll not found, run install" */
extern char GAM_g_szSetupProblem[];         /* "Setup problem" */

#define GAM_C_lThreadPriorityNormal 0
#define GAM_C_lThreadPriorityAboveNormal 1
#define GAM_C_ulSetupErrorStyle 0x40010
#define GAM_C_ulCDLabelSize 128
#define GAM_C_ulIniPathSize 1024

/* 0x1a6410 — fil principal en priorité normale, fil de transition au-dessus, puis entrée en section critique */
void GAM_fn_vEnterTransitionCriticalSection(void)
{
    SetThreadPriority(fn_hGetMainThreadHandle(), GAM_C_lThreadPriorityNormal);
    SetThreadPriority(GAM_g_hTransitionThread, GAM_C_lThreadPriorityAboveNormal);
    EnterCriticalSection(&GAM_g_stTransitionCriticalSection);
}

/* 0x1a6390 — sort de la section critique et cède la main */
void GAM_fn_vLeaveTransitionCriticalSection(void)
{
    LeaveCriticalSection(&GAM_g_stTransitionCriticalSection);
    Sleep(0);
}

/* 0x196e80 — choisit le niveau de chargement d'après son nom (aucun si le nom est inconnu ou absent) */
void GAM_fn_vSetLoadingLevel(char *szName)
{
    ubiS8 i;

    GAM_g_uwLoadingLevelFlags = 0;
    if (szName == NULL)
        return;
    for (i = 0; i < GAM_C_lNbLoadingLevels; i++) {
        if (stricmp(GAM_g_a_stLoadingLevel[i].szName, szName) == 0) {
            GAM_g_uwLoadingLevelFlags = GAM_g_a_stLoadingLevel[i].uwFlags;
            return;
        }
    }
}

/* 0x1a5110 */
void GAM_fn_vInitLoadingLevels(void)
{
    GAM_g_a_stLoadingLevel[0].uwFlags = 1;
    strcpy(GAM_g_a_stLoadingLevel[0].szName, GAM_g_szLoadingLevelSimple);
    GAM_g_a_stLoadingLevel[1].uwFlags = 2;
    strcpy(GAM_g_a_stLoadingLevel[1].szName, GAM_g_szLoadingLevelMulti);
}

/* 0x196590 — nom du volume du CD (vide si absent) */
char *GAM_GetCDLabel(void)
{
    strcpy(GAM_g_szCDLabel, GAM_g_szEmptyString);
    GetVolumeInformationA(GAM_g_szCDRootPath, GAM_g_szCDLabel, GAM_C_ulCDLabelSize, NULL, NULL, NULL, NULL, 0);
    return GAM_g_szCDLabel;
}

/* 0x196b30 — écrit une valeur dans <répertoire du système>/UbiSoft/Ubi.ini */
void GAM_fn_vWriteStringInUbiIniFile(char *szSection, char *szKey, char *szValue)
{
    char szIniFile[GAM_C_ulIniPathSize];

    GetWindowsDirectoryA(szIniFile, GAM_C_ulIniPathSize);
    strcat(szIniFile, GAM_g_szUbiIniFile);
    WritePrivateProfileStringA(szSection, szKey, szValue, szIniFile);
}

/* 0x196bf0 — lit une valeur de Ubi.ini dans szResult (son contenu sert de valeur par défaut) */
void GAM_fn_vReadStringInUbiIniFile(char *szSection, char *szKey, ubiS32 lSize, char *szResult)
{
    char szIniFile[GAM_C_ulIniPathSize];

    GetWindowsDirectoryA(szIniFile, GAM_C_ulIniPathSize);
    strcat(szIniFile, GAM_g_szUbiIniFile);
    GetPrivateProfileStringA(szSection, szKey, szResult, szResult, (ubiU32)lSize, szIniFile);
}

/* 0x196cc0 — « -level:<nom> » impose le premier niveau ; quitte si le pilote graphique manque ; données dans
 * « GameData » */
void GAM_fn_vTreatExeParameters(void)
{
    char szGameData[9];
    char szLevel[40] = " ";

    GAM_g_bFirstLevelFromCommandLine = 0;
    if (strstr(fn_szGetExeCommandLine(), GAM_g_szLevelParameter) != NULL) {
        sscanf(strstr(fn_szGetExeCommandLine(), GAM_g_szLevelParameter) + 7, GAM_g_szFmtString, szLevel);
        strcpy(GAM_g_stEngineStructure.szFirstLevelName, szLevel);
        GAM_g_bFirstLevelFromCommandLine = 1;
    }
    if (GLI_fnl_InitDll() == 0) {
        Erm_fn_iMessageBox(GAM_g_szNoGraphicsDll, GAM_g_szSetupProblem, GAM_C_ulSetupErrorStyle);
        exit(-1);
    }
    szGameData[0] = 'G';
    szGameData[1] = 'a';
    szGameData[2] = 'm';
    szGameData[3] = 'e';
    szGameData[4] = 'D';
    szGameData[5] = 'a';
    szGameData[6] = 't';
    szGameData[7] = 'a';
    szGameData[8] = '\0';
    fn_vSetGameDataPath(szGameData);
}

/* ---- photos d'écran ---- */
extern char GAM_g_szSnapShotDirectory[];     /* "SnapShot\\" (section de code) */
extern char GAM_g_szFmtSnapShotFile[];       /* "%s%s%02d.bmp" */
extern char GAM_g_szFmtSnapShotNumber[];     /* "%02d.bmp" */

#define GAM_C_ulMaxSnapShots 100

ACP_tdxBool FIL_fn_bIsFileExist(char *szName);
ACP_tdxBool GAM_fn_bGetSnapShotName(char *szBase, char *szName);

/* 0x1a5540 — premier nom libre « szBase00.bmp » à « szBase99.bmp » dans SnapShot\ ; faux si tous sont pris */
ACP_tdxBool GAM_fn_bGetSnapShotName(char *szBase, char *szName)
{
    char szPath[72];
    char *p_cNumber;
    ubiU32 ulNumber = 0;

    sprintf(szPath, GAM_g_szFmtSnapShotFile, GAM_g_szSnapShotDirectory, szBase, 0);
    p_cNumber = szPath + (strlen(szBase) + strlen(GAM_g_szSnapShotDirectory));
    while (FIL_fn_bIsFileExist(szPath) && ulNumber < GAM_C_ulMaxSnapShots) {
        ulNumber++;
        sprintf(p_cNumber, GAM_g_szFmtSnapShotNumber, ulNumber);
    }
    if (ulNumber >= GAM_C_ulMaxSnapShots)
        return 0;
    strncpy(szName, szPath + strlen(GAM_g_szSnapShotDirectory), strlen(szBase) + 2);
    return 1;
}
