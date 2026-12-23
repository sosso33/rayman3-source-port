/*
 * gam_load.c — module GAM : section critique du fil de transition, niveaux de chargement (simple, multijoueur),
 * fichier Ubi.ini, étiquette du CD, paramètres de la ligne de commande.
 * Globales : src/gam/globals.tsv.
 *
 * EN: gam_load.c — GAM module: critical section of the transition thread, loading levels (single player,
 * multiplayer), Ubi.ini file, CD label, command line parameters.
 * Globals: src/gam/globals.tsv.
 */
#include "gam.h"
#include "../platform/r3_port.h"

#define GAM_C_lNbLoadingLevels 2

/* Niveau de chargement : drapeaux de GAM_g_uwLoadingLevelFlags et nom (« S » : simple, « M » : multijoueur)
 * EN: Loading level: flags of GAM_g_uwLoadingLevelFlags and name ("S": single player, "M": multiplayer) */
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
#define GAM_C_lThreadPriorityNormal 0
#define GAM_C_lThreadPriorityAboveNormal 1
#define GAM_C_ulSetupErrorStyle 0x40010
#define GAM_C_ulCDLabelSize 128
#define GAM_C_ulIniPathSize 1024

/* 0x1a6410 — fil principal en priorité normale, fil de transition au-dessus, puis entrée en section critique
 * EN: main thread at normal priority, transition thread above, then enter the critical section */
void GAM_fn_vEnterTransitionCriticalSection(void)
{
    SetThreadPriority(fn_hGetMainThreadHandle(), GAM_C_lThreadPriorityNormal);
    SetThreadPriority(GAM_g_hTransitionThread, GAM_C_lThreadPriorityAboveNormal);
    EnterCriticalSection(&GAM_g_stTransitionCriticalSection);
}

/* 0x1a6390 — sort de la section critique et cède la main | EN: leaves the critical section and yields */
void GAM_fn_vLeaveTransitionCriticalSection(void)
{
    LeaveCriticalSection(&GAM_g_stTransitionCriticalSection);
    Sleep(0);
}

/* 0x196e80 — choisit le niveau de chargement d'après son nom (aucun si le nom est inconnu ou absent)
 * EN: chooses the loading level from its name (none if the name is unknown or absent) */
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
    strcpy(GAM_g_a_stLoadingLevel[0].szName, "S");
    GAM_g_a_stLoadingLevel[1].uwFlags = 2;
    strcpy(GAM_g_a_stLoadingLevel[1].szName, "M");
}

/* 0x196590 — nom du volume du CD (vide si absent) | EN: CD volume name (empty if absent) */
char *GAM_GetCDLabel(void)
{
    strcpy(GAM_g_szCDLabel, "");
    GetVolumeInformationA(GAM_g_szCDRootPath, GAM_g_szCDLabel, GAM_C_ulCDLabelSize, NULL, NULL, NULL, NULL, 0);
    return GAM_g_szCDLabel;
}

/* 0x196b30 — écrit une valeur dans <répertoire du système>/UbiSoft/Ubi.ini
 * EN: writes a value in <system directory>/UbiSoft/Ubi.ini */
void GAM_fn_vWriteStringInUbiIniFile(char *szSection, char *szKey, char *szValue)
{
    char szIniFile[GAM_C_ulIniPathSize];

    GetWindowsDirectoryA(szIniFile, GAM_C_ulIniPathSize);
    strcat(szIniFile, "/UbiSoft/Ubi.ini");
    WritePrivateProfileStringA(szSection, szKey, szValue, szIniFile);
}

/* 0x196bf0 — lit une valeur de Ubi.ini dans szResult (son contenu sert de valeur par défaut)
 * EN: reads a value of Ubi.ini into szResult (its content serves as the default value) */
void GAM_fn_vReadStringInUbiIniFile(char *szSection, char *szKey, ubiS32 lSize, char *szResult)
{
    char szIniFile[GAM_C_ulIniPathSize];

    GetWindowsDirectoryA(szIniFile, GAM_C_ulIniPathSize);
    strcat(szIniFile, "/UbiSoft/Ubi.ini");
    GetPrivateProfileStringA(szSection, szKey, szResult, szResult, (ubiU32)lSize, szIniFile);
}

/* 0x196cc0 — « -level:<nom> » impose le premier niveau ; quitte si le pilote graphique manque ; données dans
 * « GameData »
 * EN: "-level:<nom>" forces the first level; quits if the graphics driver is missing; data in "GameData" */
void GAM_fn_vTreatExeParameters(void)
{
    char szGameData[9];
    char szLevel[40] = " ";

    GAM_g_bFirstLevelFromCommandLine = 0;
    if (strstr(fn_szGetExeCommandLine(), "-level:") != NULL) {
        sscanf(strstr(fn_szGetExeCommandLine(), "-level:") + 7, "%s", szLevel);
        strcpy(GAM_g_stEngineStructure.szFirstLevelName, szLevel);
        GAM_g_bFirstLevelFromCommandLine = 1;
    }
    if (GLI_fnl_InitDll() == 0) {
        Erm_fn_iMessageBox("Graphics Dll not found, run install", "Setup problem", GAM_C_ulSetupErrorStyle);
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

/* ---- photos d'écran ---- | EN: ---- screenshots ---- */

#define GAM_C_ulMaxSnapShots 100

ACP_tdxBool FIL_fn_bIsFileExist(char *szName);
ACP_tdxBool GAM_fn_bGetSnapShotName(char *szBase, char *szName);

/* 0x1a5540 — premier nom libre « szBase00.bmp » à « szBase99.bmp » dans SnapShot\ ; faux si tous sont pris
 * EN: first free name "szBase00.bmp" to "szBase99.bmp" in SnapShot\ ; false if all are taken */
ACP_tdxBool GAM_fn_bGetSnapShotName(char *szBase, char *szName)
{
    char szPath[72];
    char *p_cNumber;
    ubiU32 ulNumber = 0;

    sprintf(szPath, "%s%s%02d.bmp", "SnapShot\\", szBase, 0);
    p_cNumber = szPath + (strlen(szBase) + strlen("SnapShot\\"));
    while (FIL_fn_bIsFileExist(szPath) && ulNumber < GAM_C_ulMaxSnapShots) {
        ulNumber++;
        sprintf(p_cNumber, "%02d.bmp", ulNumber);
    }
    if (ulNumber >= GAM_C_ulMaxSnapShots)
        return 0;
    strncpy(szName, szPath + strlen("SnapShot\\"), strlen(szBase) + 2);
    return 1;
}

/* ======================================================================================================
 * Liste des niveaux (lot systeme)
 * ======================================================================================================
 * EN: ======================================================================================================
 * List of levels (systeme batch)
 * ====================================================================================================== */

#include "../fil/fil.h"

#define GAM_C_ulSearchDirectories 16         /* FIL_fn_hSearchFile : répertoires seulement (supposé)
                                              * EN: FIL_fn_hSearchFile: directories only (assumed) */
#define GAM_C_lNoSubMap 0x00ff00ff

/* Chaîne à 0x24beb8 (nommée d'après un autre usage par le lot ia) : répertoire de base des niveaux quand
 * fn_szGetLevelsDataPath n'en contient aucun (supposé)
 * EN: String at 0x24beb8 (named after another use by the ia batch): base directory of the levels when
 * fn_szGetLevelsDataPath contains none (assumed) */
extern char GAM_g_szRootDirectory[];   /* répertoire racine du jeu ou du CD (chaîne ; supposé)
                                        * EN: root directory of the game or CD (string; assumed) */
char *fn_szGetLevelsDataPath(void);

/* Retire de la liste les répertoires sans fichier de description « <nom>/<nom>.dsc » ; szBaseDir : préfixe
 * (NULL : aucun)
 * EN: Removes from the list the directories without description file "<nom>/<nom>.dsc"; szBaseDir: prefix
 * (NULL: none) */
static void GAM_fn_vKeepLevelsWithDescription(FIL_tdstFileNameList_ *p_stList, char *szBaseDir)
{
    char szPath[256];
    FIL_tdstFileNameListElement_ *p_stElement = p_stList->p_stFirst;
    FIL_tdstFileNameListElement_ *p_stNext = p_stElement != NULL ? p_stElement->p_stNext : NULL;

    while (p_stElement != NULL) {
        char *szName = p_stElement->p_szFileName;

        if (szBaseDir == NULL)
            sprintf(szPath, "%s/%s/%s.%s", fn_szGetLevelsDataPath(), szName, szName, "dsc");
        else
            sprintf(szPath, "%s\\%s/%s/%s.%s", szBaseDir, fn_szGetLevelsDataPath(), szName, szName, "dsc");
        if (!FIL_fn_bIsFileExist(szPath))
            FIL_fn_vDestroyOnElementInFileNameList(p_stElement);
        p_stElement = p_stNext;
        p_stNext = p_stNext != NULL ? p_stNext->p_stNext : NULL;
    }
}

/* 0x198020 — liste des niveaux : répertoires du chemin des niveaux qui ont une description (sinon, ceux de
 * <GAM_g_szRootDirectory>\<chemin>) ; pas de sous-carte
 * EN: list of levels: directories of the levels path that have a description (otherwise, those of
 * <GAM_g_szRootDirectory>\<path>); no submap */
void GAM_fn_vCreateListOfLevel(void)
{
    char szPattern[256];
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    FIL_tdstFileNameList_ *p_stList;

    sprintf(szPattern, "%s/*", fn_szGetLevelsDataPath());
    p_stList = FIL_fn_hSearchFile(szPattern, GAM_C_ulSearchDirectories);
    p_stEngine->p_stLevelList = p_stList;
    if (p_stList->ulNumberOfFiles != 0) {
        GAM_fn_vKeepLevelsWithDescription(p_stList, NULL);
    } else {
        sprintf(szPattern, "%s\\%s/*", GAM_g_szRootDirectory, fn_szGetLevelsDataPath());
        p_stList = FIL_fn_hSearchFile(szPattern, GAM_C_ulSearchDirectories);
        p_stEngine->p_stLevelList = p_stList;
        GAM_fn_vKeepLevelsWithDescription(p_stList, GAM_g_szRootDirectory);
    }
    p_stEngine->lSubMapNumber = GAM_C_lNoSubMap;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
GAM_tdstLoadingLevel GAM_g_a_stLoadingLevel[GAM_C_lNbLoadingLevels];   /* données+0x24b6a0 */
void *GAM_g_hTransitionThread;   /* données+0x2558c4 */
R3_CRITICAL_SECTION GAM_g_stTransitionCriticalSection;   /* données+0x2558a8 */
char GAM_g_szCDLabel[128];   /* données+0x24bab8 */
char GAM_g_szCDRootPath[8];   /* données+0x24bab0 */
char GAM_g_szRootDirectory[1];   /* données+0x24beb8 */
#endif /* R3_NATIVE */
