/*
 * paths_v7.c — chemins des données en mode binaire (DLL, données du jeu, monde, niveaux, sauvegardes, vignettes,
 * vidéos, options, sons) et réouverture des gros fichiers de vignettes et de textures.
 */
#include "ai_engine.h"
#include "../platform/r3_port.h"

#define C_lPathBufferSize 256

extern char DPT_g_a_cDataPaths[];

void fn_vSetEngineDLLPath(char *szPath);
void fn_vSetGameDataPath(char *szPath);
char *fn_szGetGameDataPath(void);
void fn_vSetWorldDataPath(char *szPath);
void fn_vSetLevelsDataPath(char *szPath);
void fn_vInitSoundDirectories(void);
void fn_vSetSaveGameDataPath(char *szPath);
void fn_vSetVignettesDataPath(char *szPath);
void fn_vSetVideoDataPath(char *szPath);
void fn_vSetOptionsDataPath(char *szPath);
void fn_vSetSoundDataPath(char *szPath);
void VIG_fn_vCloseBigFileVignette(void);
void VIG_fn_vOpenBigFileVignette(char *szName);
char *GAM_fn_p_szGetVignettesCntNameUsed(void);
char *GAM_fn_p_szGetTexturesCntNameUsed(void);
void GLI_fn_vCloseBigFileTextures(void);
void GLI_fn_vOpenBigFileTextures(char *szName);

/* Chemin = répertoire des données du jeu + suffixe */
static void fn_vMakeGameDataPath(char *szPath, const char *szSuffix)
{
    strcpy(szPath, fn_szGetGameDataPath());
    strcat(szPath, szSuffix);
}

/* 0x1a3c20 — fixe les chemins des données pour le chargement binaire */
void fn_vSetDataPathsInBinaryMode(void)
{
    char szPath[C_lPathBufferSize];
    char *p_cDataPaths = DPT_g_a_cDataPaths;

    fn_vSetEngineDLLPath("DLL");
    /* sic : l'adresse du tableau DPT_g_a_cDataPaths est comparée à NULL (jamais nulle) : le répertoire des données
     * n'est jamais remis à « GameData » ici (sans doute le premier chemin, DPT_g_a_cDataPaths[0] == 0, voulu) */
    if (p_cDataPaths == NULL)
        fn_vSetGameDataPath("GameData");
    fn_vMakeGameDataPath(szPath, "\\World");
    fn_vSetWorldDataPath(szPath);
    fn_vMakeGameDataPath(szPath, "\\World\\Levels");
    fn_vSetLevelsDataPath(szPath);
    fn_vInitSoundDirectories();
    fn_vMakeGameDataPath(szPath, "\\SaveGame");
    fn_vSetSaveGameDataPath(szPath);

    VIG_fn_vCloseBigFileVignette();
    sprintf(szPath, "%sBIN\\%s", p_cDataPaths, GAM_fn_p_szGetVignettesCntNameUsed());
    VIG_fn_vOpenBigFileVignette(szPath);
    GLI_fn_vCloseBigFileTextures();
    sprintf(szPath, "%sBIN\\%s", p_cDataPaths, GAM_fn_p_szGetTexturesCntNameUsed());
    GLI_fn_vOpenBigFileTextures(szPath);

    fn_vMakeGameDataPath(szPath, "\\Vignette");
    fn_vSetVignettesDataPath(szPath);
    strcpy(szPath, "Videos");
    fn_vSetVideoDataPath(szPath);
    fn_vMakeGameDataPath(szPath, "\\Options");
    fn_vSetOptionsDataPath(szPath);
    fn_vMakeGameDataPath(szPath, "\\World\\Sound");
    fn_vSetSoundDataPath(szPath);
}
