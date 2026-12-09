/*
 * vid.h — modules VID et VIDSPE : vidéos (liste des vidéos du jeu, vidéo à jouer après un niveau, qualité,
 * volume, perte du focus).
 */
#ifndef R3_VID_H
#define R3_VID_H

#include "../platform/r3_base.h"
#include "../platform/r3_port.h"

/* Vidéo de la liste (8 octets) */
typedef struct VID_tdstVideo {
    char *szName;                             /* +0x00 */
    char *szFileName;                         /* +0x04 fichier joué (chemin sous « Videos/ », VIDSPE_fn_vPlayVideoNow) */
} VID_tdstVideo;

/* Liste des vidéos et vidéo demandée (VID_g_stVideoList, vue partielle) */
typedef struct VID_tdstVideoList {
    ubiU32 ulNbVideos;                        /* +0x00 */
    ubiU8 aUnknown04[0x0c - 0x04];
    VID_tdstVideo *d_stVideos;                /* +0x0c */
    ubiU8 aUnknown10[0x14 - 0x10];
    ubiU8 ucNextVideo;                        /* +0x14 vidéo demandée (indice dans d_stVideos) */
    ubiU8 ucNextVideoParam1;                  /* +0x15 (rôle inconnu) */
    ubiU8 ucNextVideoParam2;                  /* +0x16 (rôle inconnu) */
    ubiU8 bPlayAfterLevel;                    /* +0x17 jouer la vidéo à la fin du niveau */
} VID_tdstVideoList;
R3_CHECK_OFFSET(VID_tdstVideoList, bPlayAfterLevel, 0x17);

/* Lecteur de vidéo du portage (VIDSPE_g_stPlayer, vue partielle) */
typedef struct VIDSPE_tdstPlayer {
    void *hMovie;                             /* +0x00 non nul : vidéo ouverte (supposé) */
    ubiU8 aUnknown04[0x30 - 0x04];
    void *p_vBlitTexture;                     /* +0x30 texture de recopie à l'écran */
    ubiU8 aUnknown34[0x38 - 0x34];
    ubiU32 ulSoundVolume;                     /* +0x38 volume du son (volume demandé × 206) */
} VIDSPE_tdstPlayer;
R3_CHECK_OFFSET(VIDSPE_tdstPlayer, ulSoundVolume, 0x38);

/* Qualité des vidéos (lue dans Ubi.ini) */
typedef struct VIDSPE_tdstQuality {
    ubiU8 ucBitsPerPixel;                     /* +0x00 */
    ubiU8 ucUnknown01;
    ubiU8 ucWantedQuality;                    /* +0x02 */
    ubiU8 ucRealQuality;                      /* +0x03 */
    ubiU8 bAutoAdjustQuality;                 /* +0x04 */
} VIDSPE_tdstQuality;

void VIDSPE_fn_vVideoLoseFocus(void);
void VIDSPE_fn_vSetVideoSoundVolume(ubiU32 ulVolume);
void VIDSPE_fn_vDefaultVideoQuality(void);
void VID_fn_vPlayVideoDirect(char *szName, ubiU8 ucParam1, ubiU8 ucParam2, ubiU8 ucParam3, ubiS32 lParam4,
                             ubiS32 iParam5);
void VID_fn_vPlayVideoIfAskedAfterLevel(void);
void VID_fn_vPlayVideoAfterLevel(void);
void VID_fn_vNextVideoToPlay(char *szName, ubiU8 ucParam1, ubiU8 ucParam2);
void VID_fn_vSetVideoSoundVolume(ubiU32 ulVolume);

void VID_fn_vSetVideoQuality(ubiU8 ucQuality, ubiU8 ucAutoAdjust);
void VID_fn_vFirstInit(void);

/* --- fonctions d'autres modules --- */
void VIDSPE_fn_vSetVideoQuality(ubiU8 ucQuality, ubiU8 ucAutoAdjust);   /* paramètres supposés */
void VIDSPE_fn_vFirstInitVideoDriver(void);
ubiU8 Erm_fn_ucInitErrMsg(void);
void VIDSPE_fn_vPlayVideoNow(char *szName, ubiU8 ucParam, ubiS32 lParam, ubiS32 iParam);
void GLI_fn_vFreeTextureForBlit(void **p_p_vTexture);

#endif
