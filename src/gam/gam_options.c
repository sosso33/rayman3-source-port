/*
 * gam_options.c — module GAM : options du jeu (volumes, Ubi.ini), découpe des objets fixes, démos aléatoires,
 * caméra de mise au point, acteur suivi par le micro.
 * Globales : src/gam/globals.tsv.
 *
 * EN: gam_options.c — GAM module: game options (volumes, Ubi.ini), clipping of fixed objects, random demos,
 * debug camera, actor followed by the microphone.
 * Globals: src/gam/globals.tsv.
 */
#include "gam.h"

/* Volumes sonores des options (vue partielle de la structure d'options, supposée)
 * EN: Sound volumes of the options (partial view of the options structure, assumed) */
typedef struct GAM_tdstOptions {
    ubiU8 aUnknown00[0x10];
    ubiS32 lSoundVolume;                      /* +0x10 */
    ubiS32 lVoiceVolume;                      /* +0x14 */
    ubiS32 lMusicVolume;                      /* +0x18 */
    ubiS32 lAmbianceVolume;                   /* +0x1c */
    ubiS32 lMenuVolume;                       /* +0x20 */
} GAM_tdstOptions;
R3_CHECK_OFFSET(GAM_tdstOptions, lMenuVolume, 0x20);

/* Informations du micro (vue partielle, supposée) | EN: Microphone information (partial view, assumed) */
typedef struct GAM_tdstMicroInfo {
    ubiU8 aUnknown00[0x10];
    void *hCharacterObject;                   /* +0x10 objet moteur de l'acteur suivi
                                               * EN: +0x10 engine object of the followed actor */
} GAM_tdstMicroInfo;

extern GAM_tdstOptions GAM_g_stOptions;
extern ubiS32 GAM_g_lSoundLineSound;
extern ubiS32 GAM_g_lSoundLineVoice;
extern ubiS32 GAM_g_lSoundLineMusic;
extern ubiS32 GAM_g_lSoundLineAmbiance;
extern ubiS32 GAM_g_lSoundLineMenu;
extern GAM_tdstMicroInfo *GAM_g_p_stMicroInfo;
extern ubiU8 GAM_g_bDebugCameraActive;
extern ubiU32 GAM_g_ulFixClipSavedBottom;
extern ubiU32 GAM_g_ulFixClipSavedTop;
extern ubiU32 GAM_g_ulFixClipSavedRight;
extern ubiU32 GAM_g_ulFixClipSavedLeft;
extern ubiU32 GAM_g_ulFixClipBottom;
extern ubiU32 GAM_g_ulFixClipTop;
extern ubiU32 GAM_g_ulFixClipRight;
extern ubiU32 GAM_g_ulFixClipLeft;
extern ubiS32 GAM_g_lIniOption24b6ac;
extern ubiS32 GAM_g_lIniOption24b6a8;
extern ubiU8 GAM_g_ucIniOption24b638;
extern ubiS32 GAM_g_lIniOption10ba4;
extern ubiS32 GAM_g_lIniOption10ba8;

#define GAM_C_lMaxVolume 127

void SND_fn_vSetVolumeLineSound(ubiS32 lLine, ubiS32 lVolume);
void VID_fn_vSetVideoSoundVolume(ubiU32 ulVolume);
void GLI_DRV_fn_vSetClipping(GLD_tdstViewportAttributes *p_stVpt);
ubiS32 RND_fn_lGetLongRandomValue(ubiU32 ulChannel, ubiS32 lMin, ubiS32 lMax);
void GLI_fnv_SetModeByString(char *p_szMode);
void GLI_fn_vSetAdapter(ubiS32 lAdapter);
void GLI_fn_vSetAdapterIdentifierByName(char *p_szName);
void GLI_fn_vSetCompressTexture(ubiS32 lCompress);
void GLI_fn_vSetTnLWanted(ubiU8 bWanted);
void GLI_fn_vSetTriLinearWanted(ubiU8 bWanted);
void GLI_vSetTextureMode(char *p_szMode);
void fn_vSetGameDataPath(char *p_szPath);

/* Volume ramené entre 0 et 127 | EN: Volume clamped between 0 and 127 */
static ubiS32 GAM_fn_lClampVolume(ubiS32 lVolume)
{
    if (lVolume < 0)
        return 0;
    return lVolume > GAM_C_lMaxVolume ? GAM_C_lMaxVolume : lVolume;
}

/* 0x19de50 */
void GAM_fn_vSetVolumeMenu(ubiS32 lVolume)
{
    GAM_g_stOptions.lMenuVolume = GAM_fn_lClampVolume(lVolume);
    SND_fn_vSetVolumeLineSound(GAM_g_lSoundLineMenu, GAM_g_stOptions.lMenuVolume);
}

/* 0x19dee0 */
void GAM_fn_vSetVolumeAmbiance(ubiS32 lVolume)
{
    GAM_g_stOptions.lAmbianceVolume = GAM_fn_lClampVolume(lVolume);
    SND_fn_vSetVolumeLineSound(GAM_g_lSoundLineAmbiance, GAM_g_stOptions.lAmbianceVolume);
}

/* 0x19df70 */
void GAM_fn_vSetVolumeVoice(ubiS32 lVolume)
{
    GAM_g_stOptions.lVoiceVolume = GAM_fn_lClampVolume(lVolume);
    SND_fn_vSetVolumeLineSound(GAM_g_lSoundLineVoice, GAM_g_stOptions.lVoiceVolume);
}

/* 0x19e000 : le volume des bruitages vaut aussi pour le son des vidéos
 * EN: the sound effects volume also applies to the video sound */
void GAM_fn_vSetVolumeSound(ubiS32 lVolume)
{
    GAM_g_stOptions.lSoundVolume = GAM_fn_lClampVolume(lVolume);
    SND_fn_vSetVolumeLineSound(GAM_g_lSoundLineSound, GAM_g_stOptions.lSoundVolume);
    VID_fn_vSetVideoSoundVolume((ubiU32)GAM_g_stOptions.lSoundVolume);
}

/* 0x19e0a0 */
void GAM_fn_vSetVolumeMusic(ubiS32 lVolume)
{
    GAM_g_stOptions.lMusicVolume = GAM_fn_lClampVolume(lVolume);
    SND_fn_vSetVolumeLineSound(GAM_g_lSoundLineMusic, GAM_g_stOptions.lMusicVolume);
}

/* 0x183200 : le micro suit désormais cet acteur | EN: the microphone now follows this actor */
void GAM_fn_vChangeCharacterForMicro(HIE_tdstSuperObject *hCharacter)
{
    GAM_g_p_stMicroInfo->hCharacterObject = hCharacter->hLinkedObject;
}

/* 0x19db30 : remplace la caméra par celle de mise au point quand elle est active
 * EN: replaces the camera with the debug one when it is active */
void GAM_fn_vCheckIfDebugCamera(HIE_tdstSuperObject **p_hCamera)
{
    if (GAM_g_bDebugCameraActive == 0)
        return;
    *p_hCamera = GAM_g_stEngineStructure.hDebugCamera;
}

/* 0x19cfd0 : rétablit la découpe sauvegardée par GAM_fn_vClipFixObject. L'original appelle ensuite une
 * fonction vide (0x115a70 : blr seul), omise ici.
 * EN: restores the clipping saved by GAM_fn_vClipFixObject. The original then calls an empty function
 * (0x115a70: blr only), omitted here. */
void GAM_fn_vResetClipFixObject(GLD_tdstViewportAttributes *p_stVpt)
{
    p_stVpt->ulClipLeftInPix = GAM_g_ulFixClipSavedLeft;
    p_stVpt->ulClipRightInPix = GAM_g_ulFixClipSavedRight;
    p_stVpt->ulClipTopInPix = GAM_g_ulFixClipSavedTop;
    p_stVpt->ulClipBottomInPix = GAM_g_ulFixClipSavedBottom;
}

/* 0x19d070 : sauvegarde la découpe de la fenêtre et impose celle des objets fixes
 * EN: saves the clipping of the window and imposes that of the fixed objects */
void GAM_fn_vClipFixObject(GLD_tdstViewportAttributes *p_stVpt)
{
    GAM_g_ulFixClipSavedLeft = p_stVpt->ulClipLeftInPix;
    GAM_g_ulFixClipSavedRight = p_stVpt->ulClipRightInPix;
    GAM_g_ulFixClipSavedTop = p_stVpt->ulClipTopInPix;
    GAM_g_ulFixClipSavedBottom = p_stVpt->ulClipBottomInPix;
    p_stVpt->ulClipLeftInPix = GAM_g_ulFixClipLeft;
    p_stVpt->ulClipRightInPix = GAM_g_ulFixClipRight;
    p_stVpt->ulClipTopInPix = GAM_g_ulFixClipTop;
    p_stVpt->ulClipBottomInPix = GAM_g_ulFixClipBottom;
    GLI_DRV_fn_vSetClipping(p_stVpt);
}

/* 0x19d140 */
void GAM_fn_vSetFixClippingCoordinates(ubiU32 ulLeft, ubiU32 ulRight, ubiU32 ulTop, ubiU32 ulBottom)
{
    GAM_g_ulFixClipLeft = ulLeft;
    GAM_g_ulFixClipRight = ulRight;
    GAM_g_ulFixClipTop = ulTop;
    GAM_g_ulFixClipBottom = ulBottom;
}

/* 0x196620 : tire une démo au hasard (noms NULL s'il n'y en a pas)
 * EN: picks a demo at random (NULL names if there is none) */
void GAM_fn_vGetRandomMapAndDemoName(char **p_szMapName, char **p_szDemoName)
{
    ubiS32 lDemo;

    *p_szMapName = NULL;
    *p_szDemoName = NULL;
    if (GAM_g_stEngineStructure.ucNumberOfDemos == 0)
        return;
    lDemo = RND_fn_lGetLongRandomValue(0, 0, GAM_g_stEngineStructure.ucNumberOfDemos - 1);
    *p_szMapName = GAM_g_stEngineStructure.a_szDemoLevelName[lDemo];
    *p_szDemoName = GAM_g_stEngineStructure.a_szDemoName[lDemo];
}

/* 0x196840 : réglages qui viendraient d'Ubi.ini, imposés sur Mac. Les deux fonctions vides appelées par
 * l'original (0x129250 et 0x129210 : blr seul) sont omises.
 * EN: settings that would come from Ubi.ini, forced on Mac. The two empty functions called by the original
 * (0x129250 and 0x129210: blr only) are omitted. */
void GAM_fn_vReadUbiIniFileForGame(void)
{
    GLI_fnv_SetModeByString("");
    GLI_fn_vSetAdapter(0);
    GLI_fn_vSetAdapterIdentifierByName("");
    GLI_fn_vSetCompressTexture(0);
    GLI_fn_vSetTnLWanted(1);
    GLI_fn_vSetTriLinearWanted(1);
    GLI_vSetTextureMode("Agp");
    GAM_g_lIniOption24b6ac = 0;
    GAM_g_lIniOption24b6a8 = 1;
    GAM_g_ucIniOption24b638 = 0;
    GAM_g_lIniOption10ba4 = 2;
    GAM_g_lIniOption10ba8 = 5;
    fn_vSetGameDataPath("Gamedata");
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiS32 GAM_g_lIniOption10ba4 = 2;   /* données+0x10ba4 */
ubiS32 GAM_g_lIniOption10ba8 = 5;   /* données+0x10ba8 */
ubiS32 GAM_g_lIniOption24b6a8;   /* données+0x24b6a8 */
ubiS32 GAM_g_lIniOption24b6ac;   /* données+0x24b6ac */
ubiS32 GAM_g_lSoundLineAmbiance = -1;   /* données+0x12150 */
ubiS32 GAM_g_lSoundLineMenu = -1;   /* données+0x12154 */
ubiS32 GAM_g_lSoundLineMusic = -1;   /* données+0x1214c */
ubiS32 GAM_g_lSoundLineSound = -1;   /* données+0x12148 */
ubiS32 GAM_g_lSoundLineVoice = -1;   /* données+0x12144 */
GAM_tdstMicroInfo *GAM_g_p_stMicroInfo;   /* données+0x278bb4 */
GAM_tdstOptions GAM_g_stOptions;   /* données+0x24c480 */
ubiU8 GAM_g_ucIniOption24b638;   /* données+0x24b638 */
ubiU32 GAM_g_ulFixClipBottom;   /* données+0x24c428 */
ubiU32 GAM_g_ulFixClipLeft;   /* données+0x24c434 */
ubiU32 GAM_g_ulFixClipRight;   /* données+0x24c430 */
ubiU32 GAM_g_ulFixClipSavedBottom;   /* données+0x24c418 */
ubiU32 GAM_g_ulFixClipSavedLeft;   /* données+0x24c424 */
ubiU32 GAM_g_ulFixClipSavedRight;   /* données+0x24c420 */
ubiU32 GAM_g_ulFixClipSavedTop;   /* données+0x24c41c */
ubiU32 GAM_g_ulFixClipTop;   /* données+0x24c42c */
#endif /* R3_NATIVE */
