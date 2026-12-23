/*
 * snapshot_v7.c — copie d'écran enregistrée dans SnapShot\SnapNNNN.ext (format choisi dans le fichier .ini :
 * Bmp, Jpg, Png ou Gf).
 * EN: snapshot_v7.c — screen copy saved to SnapShot\SnapNNNN.ext (format chosen in the .ini file:
 * Bmp, Jpg, Png or Gf).
 */
#include "ai_engine.h"
#include "../platform/r3_port.h"
#include "../fil/fil.h"

#define C_ulMaxSnapShots 10000
#define C_ucSnapViewport 4                    /* fenêtre copiée (supposé : fenêtre principale)
                                               * EN: window copied (assumed: main window) */
#define C_ucSnapBytesPerPixel 3
#define C_ulSnapFormat 888                    /* FIL_tdstPictureDesc_.ulFormat : 8 bits par composante
                                               * EN: FIL_tdstPictureDesc_.ulFormat: 8 bits per component */
#define C_lSnapFormatSize 4
#define C_ucSnapBlock 1

extern ubiU32 GAM_g_ulSnapShotNumber;

void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucBlockId);
void HMU_fn_vFree(void **p_p_vBlock, ubiU8 ucBlockId);
void GLD_vGetFrontBufferIn24BitsAA(ubiS16 hDev, ubiS16 hVp, ubiU32 ulWidth, ubiU32 ulHeight, ubiU8 *p_ucBuffer);
ACP_tdxBool FIL_fn_bIsFileExist(char *szName);
void GAM_fn_vReadStringInUbiIniFile(char *szSection, char *szKey, ubiS32 lSize, char *szResult);
void FIL_fn_vSaveBMPInFile(char *szName, FIL_tdstPictureDesc_ *p_stDesc);
void FIL_fn_vSaveJPGInFile(char *szName, FIL_tdstPictureDesc_ *p_stDesc);
void FIL_fn_vSavePNGInFile(char *szName, FIL_tdstPictureDesc_ *p_stDesc);
void FIL_fn_vSaveGFInFile(char *szName, FIL_tdstPictureDesc_ *p_stDesc);

/* 0x1a5670 — copie l'écran (24 bits) et l'enregistre sous le premier numéro libre (aucun des quatre formats)
 * EN: copies the screen (24 bits) and saves it under the first free number (none of the four formats) */
void fn_vGetAndSaveSnapShotOfScreenAsBMP(void)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    char szFormat[C_lSnapFormatSize];
    FIL_tdstPictureDesc_ stDesc;
    char szName[1024];
    ACP_tdxBool bFree;

    stDesc.ucBytesPerPixel = C_ucSnapBytesPerPixel;
    stDesc.ulHeight = p_stEngine->a_stViewportAttributes[C_ucSnapViewport].ulHeight;
    stDesc.ulFormat = C_ulSnapFormat;
    stDesc.ucNbLevels = 0;
    stDesc.ulWidth = p_stEngine->a_stViewportAttributes[C_ucSnapViewport].ulWidth;
    stDesc.p_ucData = (ubiU8 *)HMU_fn_p_vMalloc(stDesc.ulWidth * (stDesc.ulHeight * C_ucSnapBytesPerPixel),
                                                C_ucSnapBlock);
    GLD_vGetFrontBufferIn24BitsAA(p_stEngine->swDisplayDevice, p_stEngine->a_swViewport[C_ucSnapViewport],
                                  stDesc.ulWidth, stDesc.ulHeight, stDesc.p_ucData);

    /* premier numéro qui n'existe dans aucun format (le compteur est laissé sur ce numéro)
     * EN: first number that exists in none of the formats (the counter is left on this number) */
    bFree = 0;
    while (!bFree && GAM_g_ulSnapShotNumber < C_ulMaxSnapShots) {
        bFree = 1;
        sprintf(szName, "SnapShot\\Snap%04d.bmp", GAM_g_ulSnapShotNumber);
        if (FIL_fn_bIsFileExist(szName))
            bFree = 0;
        sprintf(szName, "SnapShot\\Snap%04d.jpg", GAM_g_ulSnapShotNumber);
        if (FIL_fn_bIsFileExist(szName))
            bFree = 0;
        sprintf(szName, "SnapShot\\Snap%04d.png", GAM_g_ulSnapShotNumber);
        if (FIL_fn_bIsFileExist(szName))
            bFree = 0;
        sprintf(szName, "SnapShot\\Snap%04d.gf", GAM_g_ulSnapShotNumber);
        if (FIL_fn_bIsFileExist(szName))
            bFree = 0;
        GAM_g_ulSnapShotNumber++;
    }
    GAM_g_ulSnapShotNumber--;

    strcpy(szFormat, "Bmp");
    GAM_fn_vReadStringInUbiIniFile("Rayman3", "SnapShotFormat", C_lSnapFormatSize, szFormat);
    sprintf(szName, "SnapShot\\Snap%04d.%s", GAM_g_ulSnapShotNumber, szFormat);
    if (stricmp(szFormat, "Bmp") == 0)
        FIL_fn_vSaveBMPInFile(szName, &stDesc);
    else if (stricmp(szFormat, "Jpg") == 0)
        FIL_fn_vSaveJPGInFile(szName, &stDesc);
    else if (stricmp(szFormat, "Png") == 0)
        FIL_fn_vSavePNGInFile(szName, &stDesc);
    else if (stricmp(szFormat, "Gf") == 0)
        FIL_fn_vSaveGFInFile(szName, &stDesc);
    HMU_fn_vFree((void **)&stDesc.p_ucData, C_ucSnapBlock);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU32 GAM_g_ulSnapShotNumber;   /* données+0x255768 */
#endif /* R3_NATIVE */
