/*
 * gam_textures_v11.c — module GAM (vague 11) : nom du fichier des textures, d'après la profondeur de couleur des
 * options vidéo du portage Mac. Globales : src/gam/globals.tsv.
 * EN: gam_textures_v11.c — GAM module (wave 11): name of the textures file, according to the color depth of the
 * video options of the Mac port. Globals: src/gam/globals.tsv.
 */
#include "gam.h"
#include "../platform/r3_port.h"

#define GAM_C_ulTextures32BitDepth 32

extern char GAM_g_szTexturesCntFullPath[];
extern char GAM_g_szTexturesCntName[];
extern ubiU8 GAM_g_ucTexturesBitDepth;
extern char DPT_g_a_cDataPaths[];

/* Nom du fichier des textures (« tex32.cnt » en 32 bits, sinon « tex16.cnt ») dans GAM_g_szTexturesCntName
 * EN: Name of the textures file ("tex32.cnt" in 32 bits, otherwise "tex16.cnt") in GAM_g_szTexturesCntName */
static void GAM_fn_vMakeTexturesCntName(void)
{
    R3_tdstVideoOptions stOptions;
    R3_CMacGame *p_stGame = R3_GetMacGame();

    p_stGame->p_stVTable->p_fnLoadDisplayOptions(p_stGame, &stOptions);
    GAM_g_ucTexturesBitDepth = (ubiU8)stOptions.ulBitDepth;
    sprintf(GAM_g_szTexturesCntName, "tex%s.cnt",
            stOptions.ulBitDepth == GAM_C_ulTextures32BitDepth ? "32" : "16");
}

/* 0x196980 — chemin complet du fichier des textures : « <données>BIN\tex32.cnt »
 * EN: full path of the textures file: "<data>BIN\tex32.cnt" */
char *GAM_fn_p_szGetFullPathTexturesCntNameUsed(void)
{
    GAM_fn_vMakeTexturesCntName();
    sprintf(GAM_g_szTexturesCntFullPath, "%s%s\\%s", DPT_g_a_cDataPaths, "BIN", GAM_g_szTexturesCntName);
    return GAM_g_szTexturesCntFullPath;
}

/* 0x196a70 — nom du fichier des textures | EN: name of the textures file */
char *GAM_fn_p_szGetTexturesCntNameUsed(void)
{
    GAM_fn_vMakeTexturesCntName();
    return GAM_g_szTexturesCntName;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
char GAM_g_szTexturesCntFullPath[1032];   /* données+0x24ae30 */
char GAM_g_szTexturesCntName[1024];   /* données+0x24b238 */
ubiU8 GAM_g_ucTexturesBitDepth = 0x20u;   /* données+0x11e8d */
#endif /* R3_NATIVE */
