/*
 * menu_v11.c — menu 2D (vague 11) : liste des photos de l'album, options vidéo du portage Mac.
 * Globales : src/ai_engine/globals.tsv.
 * EN: menu_v11.c — 2D menu (wave 11): list of the album photos, video options of the Mac port.
 * Globals: src/ai_engine/globals.tsv.
 */
#include "ai_engine.h"
#include "../fil/fil.h"

#define GAM_C_lMaxSnapShots 100
#define GAM_C_lSnapShotNameLength 25
#define M2D_C_lVideoModeValue 0               /* page des options vidéo : ligne du mode (a_cValues)
                                               * EN: video options page: mode line (a_cValues) */
#define M2D_C_lBitDepthValue 1                /* ligne de la profondeur de couleur (16 ou 32)
                                               * EN: color depth line (16 or 32) */

extern ubiS32 GAM_g_lCurrentSnapShot;
extern ubiS32 GAM_g_lLastSnapShot;
extern tdstSnapShotName GAM_g_a_stSnapShotNames[GAM_C_lMaxSnapShots];
extern ubiS32 M2D_g_bAlbumReload;
extern char GAM_g_szSnapShotPattern[];
extern ubiS32 M2D_g_lPageSpecial1;
extern ubiS32 M2D_g_lPageNoSaveCheck;
extern ubiU8 M2D_g_bVideoOptionsChanged;

/* 0x1a5400 — liste les photos (« SnapShot\*.Bmp ») dans GAM_g_a_stSnapShotNames ; rend le rang de la dernière
 * (-1 : aucune), qui devient la photo courante s'il n'y en avait pas. La recherche n'est pas refermée.
 * EN: lists the photos ("SnapShot\*.Bmp") into GAM_g_a_stSnapShotNames; returns the rank of the last one
 * (-1: none), which becomes the current photo if there was none. The search is not closed. */
ubiS32 fn_lLoadSnappedPictureFileNames(void)
{
    _finddata_t stFound;
    tdstSnapShotName *p_stName;
    ubiS32 lHandle;
    ubiS32 lLast = -1;

    M2D_g_bAlbumReload = 1;
    GAM_g_lLastSnapShot = -1;
    lHandle = R3_FindFirst(GAM_g_szSnapShotPattern, &stFound);
    if (lHandle != -1) {
        p_stName = GAM_g_a_stSnapShotNames;
        lLast = 0;
        for (;;) {
            strncpy(p_stName->szFileName, stFound.szName, GAM_C_lSnapShotNameLength);
            GAM_g_lLastSnapShot++;
            if (R3_FindNext(lHandle, &stFound) != 0)
                break;
            lLast++;
            /* sic : retour au début du tableau quand la photo COURANTE vaut 100, et non quand le tableau est
             * plein (sans doute voulu : lLast == 100) ; au-delà de 100 photos, écriture hors du tableau
             * EN: sic: back to the start of the array when the CURRENT photo is 100, and not when the array is
             * full (probably intended: lLast == 100); beyond 100 photos, writes outside the array */
            if (GAM_g_lCurrentSnapShot == GAM_C_lMaxSnapShots) {
                p_stName = GAM_g_a_stSnapShotNames;
                lLast = 0;
            } else {
                p_stName++;
            }
        }
        if (GAM_g_lLastSnapShot > GAM_C_lMaxSnapShots)
            GAM_g_lLastSnapShot = GAM_C_lMaxSnapShots - 1;
        else
            GAM_g_lLastSnapShot = lLast;
    }
    if (GAM_g_lCurrentSnapShot == -1)
        GAM_g_lCurrentSnapShot = lLast;
    return lLast;
}

/* 0x1bfb90 — reporte les choix de la page des options vidéo (mode, profondeur de couleur ; avec bSave, la
 * résolution de la première ligne choisie de la page M2D_g_lPageNoSaveCheck) dans les options vidéo du portage,
 * note s'ils diffèrent des options courantes, et les enregistre
 * EN: carries over the choices of the video options page (mode, color depth; with bSave, the
 * resolution of the first chosen line of page M2D_g_lPageNoSaveCheck) into the video options of the port,
 * notes whether they differ from the current options, and saves them */
void SaveMacVideoOptions(ubiU8 bSave)
{
    R3_tdstVideoOptions stOptions;
    R3_tdstResInfo stResInfo;
    R3_CMacGame *p_stGame;
    tdstMenuPage *p_stPage;
    signed char cMode;
    ubiU8 bChanged;
    ubiU32 i;

    p_stGame = R3_GetMacGame();
    p_stGame->p_stVTable->p_fnLoadDisplayOptions(p_stGame, &stOptions);
    p_stPage = &M2D_g_a_stPages[M2D_g_lPageSpecial1];
    cMode = p_stPage->a_cValues[M2D_C_lVideoModeValue];
    bChanged = 1;
    if (stOptions.ulUnknown14 == (ubiU32)(ubiS32)cMode &&
        stOptions.ulBitDepth == (ubiU32)(ubiS32)p_stPage->a_cValues[M2D_C_lBitDepthValue])
        bChanged = 0;
    stOptions.ulUnknown14 = (ubiU32)(ubiS32)cMode;
    stOptions.ulBitDepth = (ubiU32)(ubiS32)p_stPage->a_cValues[M2D_C_lBitDepthValue];
    M2D_g_bVideoOptionsChanged = (M2D_g_bVideoOptionsChanged | bChanged) != 0;
    if (bSave) {
        p_stPage = &M2D_g_a_stPages[M2D_g_lPageNoSaveCheck];
        for (i = 0; i < p_stPage->ulNbEntries; i++) {
            if (p_stPage->a_cValues[i] < 0)
                continue;
            R3_GetResolution((ubiU32)(ubiS32)p_stPage->a_cValues[i], &stResInfo);
            bChanged = 1;
            if (stOptions.ulWidth == stResInfo.ulUnknown08 && stOptions.ulHeight == stResInfo.ulUnknown04)
                bChanged = 0;
            stOptions.ulWidth = stResInfo.ulUnknown08;
            stOptions.ulHeight = stResInfo.ulUnknown04;
            M2D_g_bVideoOptionsChanged = (M2D_g_bVideoOptionsChanged | bChanged) != 0;
            break;
        }
    }
    p_stGame = R3_GetMacGame();
    p_stGame->p_stVTable->p_fnSaveDisplayOptions(p_stGame, &stOptions);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
tdstSnapShotName GAM_g_a_stSnapShotNames[GAM_C_lMaxSnapShots];   /* données+0x257348 */
char GAM_g_szSnapShotPattern[16] = {83, 110, 97, 112, 83, 104, 111, 116, 92, 42, 46, 66, 109, 112, 0, 0};   /* données+0x12100 */
ubiU8 M2D_g_bVideoOptionsChanged;   /* données+0x270878 */
#endif /* R3_NATIVE */
