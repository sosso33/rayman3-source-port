/*
 * fil.c — module FIL : images (chargement avec retournement, inversion rouge/bleu, taille des données),
 * listes de fichiers trouvés.
 * Globales : src/fil/globals.tsv.
 */
#include "fil.h"
#include "fil_list.h"

extern ubiU8 FIL_g_ucModuleId;
extern ubiU8 FIL_g_ucState275150;

#define FIL_C_ucMemoryChannel 1     /* canal mémoire de HMU (supposé) */

/* 0xa0af0 : charge un BMP et le retourne (si le chargement a réussi) */
void FIL_fn_vLoadBMPFromFileWithInvertPicture(char *p_szPath, char *p_szName, FIL_tdstPictureDesc_ *p_stPicture)
{
    FIL_fn_vLoadBMPFromFileWithoutInvertPicture(p_szPath, p_szName, p_stPicture);
    if (p_stPicture->p_ucData != NULL)
        FIL_fn_vInvertPicture(p_stPicture);
}

/* 0xa2510 */
void FIL_fn_vLoadGFFromConcatFileWithInvertPicture(FIL_tdstConcatFile_ *p_stFile, char *p_szPath, char *p_szName,
                                                   FIL_tdstPictureDesc_ *p_stPicture)
{
    FIL_fn_vLoadGFFromConcatFileWithoutInvertPicture(p_stFile, p_szPath, p_szName, p_stPicture);
    if (p_stPicture->p_ucData != NULL)
        FIL_fn_vInvertPicture(p_stPicture);
}

/* 0xa28d0 */
void FIL_fn_vLoadGFFromFileWithInvertPicture(char *p_szPath, char *p_szName, FIL_tdstPictureDesc_ *p_stPicture)
{
    FIL_fn_vLoadGFFromFileWithoutInvertPicture(p_szPath, p_szName, p_stPicture);
    if (p_stPicture->p_ucData != NULL)
        FIL_fn_vInvertPicture(p_stPicture);
}

/* 0xa6f50 */
void FIL_fn_vLoadTGAFromFileWithInvertPicture(char *p_szPath, char *p_szName, FIL_tdstPictureDesc_ *p_stPicture)
{
    FIL_fn_vLoadTGAFromFileWithoutInvertPicture(p_szPath, p_szName, p_stPicture);
    if (p_stPicture->p_ucData != NULL)
        FIL_fn_vInvertPicture(p_stPicture);
}

/* 0xa4bd0 : échange les octets 0 et 2 de chaque pixel d'une image à 3 octets par pixel */
void FIL_fn_vInvertRedAndBlue(FIL_tdstPictureDesc_ *p_stPicture)
{
    ubiU32 i;

    if (p_stPicture->ucBytesPerPixel != 3)
        return;
    for (i = 0; i < p_stPicture->ulWidth * p_stPicture->ulHeight; i++) {
        ubiU8 *p_ucPixel = p_stPicture->p_ucData + p_stPicture->ucBytesPerPixel * i;
        ubiU8 ucFirst = p_ucPixel[0];

        p_ucPixel[0] = p_ucPixel[2];
        (p_stPicture->p_ucData + p_stPicture->ucBytesPerPixel * i)[2] = ucFirst;
    }
}

/* 0xa4f30 : libère les pixels et remet la description à zéro */
void FIL_fn_vFreePicture(FIL_tdstPictureDesc_ *p_stPicture)
{
    if (p_stPicture->p_ucData != NULL)
        HMU_fn_vFree((void **)&p_stPicture->p_ucData, FIL_C_ucMemoryChannel);
    p_stPicture->p_ucData = NULL;
    p_stPicture->ucBytesPerPixel = 0;
    p_stPicture->ucNbLevels = 0;
    p_stPicture->ulUnknown10 = 0;
    p_stPicture->ulHeight = 0;
    p_stPicture->ulWidth = 0;
}

/* 0xa3570 : réduit une image de moitié dans les deux sens (par une image intermédiaire) */
void FIL_vDivideBitmapSurfaceBy2(FIL_tdstPictureDesc_ *p_stDst, FIL_tdstPictureDesc_ *p_stSrc, ubiU32 ulMode)
{
    FIL_tdstPictureDesc_ stHalfX;   /* remplie par FIL_vDivideBitmapBy2InX */

    FIL_vDivideBitmapBy2InX(&stHalfX, p_stSrc, ulMode);
    FIL_vDivideBitmapBy2InY(p_stDst, &stHalfX, ulMode);
    FIL_fn_vFreePicture(&stHalfX);
}

/* 0xa4fd0 : taille des pixels, niveaux de réduction compris (chaque dimension divisée par 2 jusqu'à 1) */
ubiU32 FIL_fn_ulComputeSizeOfData(FIL_tdstPictureDesc_ *p_stPicture)
{
    ubiU32 ulWidth = p_stPicture->ulWidth;
    ubiU32 ulHeight = p_stPicture->ulHeight;
    ubiU32 ulSize = ulWidth * ulHeight;
    ubiU32 ulLevels;

    if (ulWidth != 1)
        ulWidth >>= 1;
    if (ulHeight != 1)
        ulHeight >>= 1;
    ulLevels = p_stPicture->ucNbLevels;
    if (ulLevels > 1) {
        for (ulLevels--; ulLevels != 0; ulLevels--) {
            ulSize += ulWidth * ulHeight;
            if (ulWidth != 1)
                ulWidth >>= 1;
            if (ulHeight != 1)
                ulHeight >>= 1;
        }
    }
    return ulSize;
}

/* 0xa5770 : lecture pour libpng, depuis le fichier associé */
void FIL_fn_vPngReadFunction(png_struct_def *p_stPng, ubiU8 *p_ucBuffer, ubiU32 ulSize)
{
    FIL_fn_xReadFile(p_ucBuffer, 1, ulSize, png_get_io_ptr(p_stPng));
}

/* 0xa60d0 */
ubiU32 FIL_fn_ulGetNumberOfFiles(FIL_tdstFileNameList_ *p_stList)
{
    return FIL_M_ulGetNumberOfFiles(p_stList);
}

/* 0xa6440 : retire un élément de sa liste et le libère (nom compris) */
void FIL_fn_vDestroyOnElementInFileNameList(FIL_tdstFileNameListElement_ *p_stElement)
{
    FIL_M_vDestroyOnElementInFileNameList(p_stElement);
}

/* 0xa6580 : détruit la liste et tous ses éléments */
void FIL_fn_vDestroySearchedFile(FIL_tdstFileNameList_ *p_stList)
{
    FIL_M_vDestroySearchedFile(p_stList);
}

/* 0xa6640 : nouvelle liste des fichiers correspondant au motif */
FIL_tdstFileNameList_ *FIL_fn_hSearchFile(char *p_szPattern, ubiU32 ulFlags)
{
    FIL_tdstFileNameList_ *p_stList = HMU_fn_p_vMalloc(sizeof(FIL_tdstFileNameList_), FIL_C_ucMemoryChannel);

    p_stList->p_stFirst = NULL;
    p_stList->p_stLast = NULL;
    p_stList->ulNumberOfFiles = 0;
    FIL_fn_vSearchInFile(p_stList, p_szPattern, ulFlags);
    return p_stList;
}

/* 0xa66e0 */
void FIL_fn_vFirstInit(void)
{
    if (FIL_g_ucModuleId == 255)
        FIL_g_ucModuleId = Erm_fn_ucInitErrMsg();
    FIL_g_ucState275150 = 255;
}

extern char FIL_g_szEmptyPath[];   /* "" */
extern char FIL_g_szModeWriteBinary[];   /* "wb" */

/* 0xa3300 : enregistre une image RVB en JPEG (les composantes sont inversées le temps de l'écriture) */
void FIL_fn_vSaveJPGInFile(char *p_szName, FIL_tdstPictureDesc_ *p_stPicture)
{
    FIL_tdstFileFormat_ stFile;
    jpeg_error_mgr stErr;
    jpeg_compress_struct stInfo;
    ubiU8 *p_ucLine;
    ubiU32 ulStride;

    FIL_fn_bValidatePath(FIL_g_szEmptyPath, p_szName);
    FIL_fn_vOpenFile(&stFile, p_szName, FIL_g_szModeWriteBinary, 0);
    if (stFile.p_vHandle == NULL)
        return;
    FIL_fn_vInvertRedAndBlue(p_stPicture);
    stInfo.err = jpeg_std_error(&stErr);
    jpeg_CreateCompress(&stInfo, FIL_C_lJpegLibVersion, sizeof(jpeg_compress_struct));
    jpeg_stdio_dest(&stInfo, &stFile);
    stInfo.image_width = p_stPicture->ulWidth;
    stInfo.image_height = p_stPicture->ulHeight;
    stInfo.input_components = 3;
    stInfo.in_color_space = FIL_C_lJpegColorSpaceRGB;
    jpeg_set_defaults(&stInfo);
    jpeg_start_compress(&stInfo, 1);
    ulStride = p_stPicture->ulWidth * 3;
    while (stInfo.next_scanline < stInfo.image_height) {
        p_ucLine = p_stPicture->p_ucData + stInfo.next_scanline * ulStride;
        jpeg_write_scanlines(&stInfo, &p_ucLine, 1);
    }
    jpeg_finish_compress(&stInfo);
    jpeg_destroy_compress(&stInfo);
    FIL_fn_vCloseFile(&stFile);
    FIL_fn_vInvertRedAndBlue(p_stPicture);
}
