/*
 * vid.c — modules VID et VIDSPE : vidéo demandée et jouée en fin de niveau, volume, qualité (Ubi.ini), perte du
 * focus. Globales : src/vid/globals.tsv.
 * EN: vid.c — VID and VIDSPE modules: movie requested and played at the end of a level, volume, quality
 * (Ubi.ini), loss of focus. Globals: src/vid/globals.tsv.
 */
#include "vid.h"

extern VIDSPE_tdstPlayer VIDSPE_g_stPlayer;
extern VIDSPE_tdstQuality VIDSPE_g_stQuality;
extern VID_tdstVideoList VID_g_stVideoList;
extern ubiU32 VID_g_bPlayingVideoAfterLevel;
#define VIDSPE_C_ulVolumeScale 206
#define VIDSPE_C_ulIniPathSize 1024

/* 0x16f770 — libère la texture de recopie quand la fenêtre perd le focus
 * EN: frees the copy texture when the window loses focus */
void VIDSPE_fn_vVideoLoseFocus(void)
{
    if (VIDSPE_g_stPlayer.hMovie != NULL && VIDSPE_g_stPlayer.p_vBlitTexture != NULL) {
        GLI_fn_vFreeTextureForBlit(&VIDSPE_g_stPlayer.p_vBlitTexture);
        VIDSPE_g_stPlayer.p_vBlitTexture = NULL;
    }
}

/* 0x170420 */
void VIDSPE_fn_vSetVideoSoundVolume(ubiU32 ulVolume)
{
    VIDSPE_g_stPlayer.ulSoundVolume = ulVolume * VIDSPE_C_ulVolumeScale;
}

/* 0x1704b0 — qualité des vidéos d'après Ubi.ini (section « Rayman3 »)
 * EN: movie quality from Ubi.ini ("Rayman3" section) */
void VIDSPE_fn_vDefaultVideoQuality(void)
{
    char szIniFile[VIDSPE_C_ulIniPathSize];

    GetWindowsDirectoryA(szIniFile, VIDSPE_C_ulIniPathSize);
    strcat(szIniFile, "/UbiSoft/Ubi.ini");
    VIDSPE_g_stQuality.ucWantedQuality =
        (ubiU8)GetPrivateProfileIntA("Rayman3", "Video_WantedQuality", 0, szIniFile);
    VIDSPE_g_stQuality.ucRealQuality =
        (ubiU8)GetPrivateProfileIntA("Rayman3", "Video_RealQuality", 0, szIniFile);
    VIDSPE_g_stQuality.ucBitsPerPixel =
        (ubiU8)GetPrivateProfileIntA("Rayman3", "Video_BPP", 32, szIniFile);
    VIDSPE_g_stQuality.bAutoAdjustQuality =
        (ubiU8)GetPrivateProfileIntA("Rayman3", "Video_AutoAdjustQuality", 1, szIniFile);
}

/* 0x171ac0 — joue la vidéo tout de suite (ucParam1 et ucParam2 ignorés)
 * EN: plays the movie right away (ucParam1 and ucParam2 ignored) */
void VID_fn_vPlayVideoDirect(char *szName, ubiU8 ucParam1, ubiU8 ucParam2, ubiU8 ucParam3, ubiS32 lParam4,
                             ubiS32 iParam5)
{
    VIDSPE_fn_vPlayVideoNow(szName, ucParam3, lParam4, iParam5);
}

/* 0x171b60 — joue la vidéo demandée pour la fin du niveau, s'il y en a une
 * EN: plays the movie requested for the end of the level, if there is one */
void VID_fn_vPlayVideoIfAskedAfterLevel(void)
{
    if (VID_g_stVideoList.bPlayAfterLevel == 0)
        return;
    VID_g_bPlayingVideoAfterLevel = 1;
    VIDSPE_fn_vPlayVideoNow(NULL, 1, -1, 1);
    VID_g_bPlayingVideoAfterLevel = 0;
    VID_g_stVideoList.bPlayAfterLevel = 0;
}

/* 0x171c10 */
void VID_fn_vPlayVideoAfterLevel(void)
{
    VID_g_stVideoList.bPlayAfterLevel = 1;
}

/* 0x171c60 — retient la vidéo de nom szName (la dernière de ce nom dans la liste)
 * EN: remembers the movie named szName (the last of that name in the list) */
void VID_fn_vNextVideoToPlay(char *szName, ubiU8 ucParam1, ubiU8 ucParam2)
{
    ubiU32 i;

    VID_g_stVideoList.ucNextVideoParam1 = ucParam1;
    VID_g_stVideoList.ucNextVideoParam2 = ucParam2;
    VID_g_stVideoList.bPlayAfterLevel = 0;
    for (i = 0; i < VID_g_stVideoList.ulNbVideos; i++)
        if (stricmp(VID_g_stVideoList.d_stVideos[i].szName, szName) == 0)
            VID_g_stVideoList.ucNextVideo = (ubiU8)i;
}

/* 0x171d30 */
void VID_fn_vSetVideoSoundVolume(ubiU32 ulVolume)
{
    VIDSPE_fn_vSetVideoSoundVolume(ulVolume);
}

/* ==== Vague 7 (lot fx) ==================================================================================
 * EN: ==== Wave 7 (fx batch) ================================================================================== */

extern ubiU8 VID_g_ucErmModuleId;
#define VID_C_ucErmModuleNotInit 255

/* 0x171d90 */
void VID_fn_vSetVideoQuality(ubiU8 ucQuality, ubiU8 ucAutoAdjust)
{
    VIDSPE_fn_vSetVideoQuality(ucQuality, ucAutoAdjust);
}

/* 0x171df0 — première initialisation : canal d'erreurs, qualité lue dans Ubi.ini, pilote vidéo
 * EN: first initialization: error channel, quality read in Ubi.ini, video driver */
void VID_fn_vFirstInit(void)
{
    if (VID_g_ucErmModuleId == VID_C_ucErmModuleNotInit)
        VID_g_ucErmModuleId = Erm_fn_ucInitErrMsg();
    VIDSPE_fn_vDefaultVideoQuality();
    VIDSPE_fn_vFirstInitVideoDriver();
}

/* 0x171b30 — lecture immédiate d'une vidéo (procédure de l'IA) : vide dans cette version
 * EN: immediate playback of a movie (AI procedure): empty in this version */
void VID_fn_vPlayVideoNow(void)
{
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
VIDSPE_tdstPlayer VIDSPE_g_stPlayer;   /* données+0x206c08 */
VIDSPE_tdstQuality VIDSPE_g_stQuality;   /* données+0x206c60 */
ubiU32 VID_g_bPlayingVideoAfterLevel;   /* données+0x206c90 */
VID_tdstVideoList VID_g_stVideoList;   /* données+0x275050 */
ubiU8 VID_g_ucErmModuleId = 0xffu;   /* données+0x133cc */
#endif /* R3_NATIVE */
