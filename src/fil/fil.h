/*
 * fil.h — module FIL (fichiers : images, listes de fichiers trouvés).
 * Dispositions d'après les accès du code.
 */
#ifndef R3_FIL_H
#define R3_FIL_H

#include "../platform/r3_base.h"

/* Image en mémoire */
typedef struct FIL_tdstPictureDesc_ {
    ubiU8 *p_ucData;                          /* +0x00 pixels */
    ubiU8 ucNbLevels;                         /* +0x04 nombre de niveaux de réduction (mipmaps) */
    ubiU8 ucBytesPerPixel;                    /* +0x05 */
    ubiU8 aUnknown06[2];
    ubiU32 ulWidth;                           /* +0x08 */
    ubiU32 ulHeight;                          /* +0x0c */
    ubiU32 ulUnknown10;                       /* +0x10 */
} FIL_tdstPictureDesc_;
R3_CHECK_OFFSET(FIL_tdstPictureDesc_, ulHeight, 0x0c);

/* Liste de fichiers trouvés (liste doublement chaînée avec père) */
typedef struct FIL_tdstFileNameListElement_ {
    struct FIL_tdstFileNameListElement_ *p_stNext;  /* +0x00 */
    struct FIL_tdstFileNameListElement_ *p_stPrev;  /* +0x04 */
    struct FIL_tdstFileNameList_ *p_stFather;       /* +0x08 */
    char *p_szFileName;                             /* +0x0c */
} FIL_tdstFileNameListElement_;

typedef struct FIL_tdstFileNameList_ {
    FIL_tdstFileNameListElement_ *p_stFirst;  /* +0x00 */
    FIL_tdstFileNameListElement_ *p_stLast;   /* +0x04 */
    ubiU32 ulNumberOfFiles;                   /* +0x08 */
} FIL_tdstFileNameList_;

typedef struct FIL_tdstConcatFile_ FIL_tdstConcatFile_;
typedef struct FIL_tdstFileFormat_ FIL_tdstFileFormat_;
typedef struct png_struct_def png_struct_def;

/* Fichier ouvert (FIL_tdstFileFormat, 12 octets ; vue partielle) */
struct FIL_tdstFileFormat_ {
    ubiU8 aUnknown00[4];
    void *p_vHandle;                          /* +0x04 nul si l'ouverture a échoué (supposé) */
    ubiU8 aUnknown08[4];
};

/* Structures de la libjpeg utilisées par FIL_fn_vSaveJPGInFile (vues partielles) */
typedef struct jpeg_error_mgr {
    ubiU8 aData[0x348];                       /* taille d'après la pile de l'original */
} jpeg_error_mgr;

typedef struct jpeg_compress_struct {
    jpeg_error_mgr *err;                      /* +0x00 */
    ubiU8 aUnknown04[0x18];
    ubiU32 image_width;                       /* +0x1c */
    ubiU32 image_height;                      /* +0x20 */
    ubiS32 input_components;                  /* +0x24 */
    ubiS32 in_color_space;                    /* +0x28 */
    ubiU8 aUnknown2c[0xcc - 0x2c];
    ubiU32 next_scanline;                     /* +0xcc */
    ubiU8 aUnknownd0[0x164 - 0xd0];
} jpeg_compress_struct;
R3_CHECK_OFFSET(jpeg_compress_struct, image_width, 0x1c);
R3_CHECK_OFFSET(jpeg_compress_struct, next_scanline, 0xcc);
_Static_assert(sizeof(jpeg_compress_struct) == 356, "jpeg_compress_struct");

#define FIL_C_lJpegLibVersion 62
#define FIL_C_lJpegColorSpaceRGB 2

void FIL_fn_vLoadBMPFromFileWithInvertPicture(char *p_szPath, char *p_szName, FIL_tdstPictureDesc_ *p_stPicture);
void FIL_fn_vLoadGFFromConcatFileWithInvertPicture(FIL_tdstConcatFile_ *p_stFile, char *p_szPath, char *p_szName,
                                                   FIL_tdstPictureDesc_ *p_stPicture);
void FIL_fn_vLoadGFFromFileWithInvertPicture(char *p_szPath, char *p_szName, FIL_tdstPictureDesc_ *p_stPicture);
void FIL_fn_vLoadTGAFromFileWithInvertPicture(char *p_szPath, char *p_szName, FIL_tdstPictureDesc_ *p_stPicture);
void FIL_fn_vInvertRedAndBlue(FIL_tdstPictureDesc_ *p_stPicture);
void FIL_vDivideBitmapSurfaceBy2(FIL_tdstPictureDesc_ *p_stDst, FIL_tdstPictureDesc_ *p_stSrc, ubiU32 ulMode);
void FIL_fn_vFreePicture(FIL_tdstPictureDesc_ *p_stPicture);
ubiU32 FIL_fn_ulComputeSizeOfData(FIL_tdstPictureDesc_ *p_stPicture);
void FIL_fn_vPngReadFunction(png_struct_def *p_stPng, ubiU8 *p_ucBuffer, ubiU32 ulSize);
ubiU32 FIL_fn_ulGetNumberOfFiles(FIL_tdstFileNameList_ *p_stList);
void FIL_fn_vDestroyOnElementInFileNameList(FIL_tdstFileNameListElement_ *p_stElement);
void FIL_fn_vDestroySearchedFile(FIL_tdstFileNameList_ *p_stList);
FIL_tdstFileNameList_ *FIL_fn_hSearchFile(char *p_szPattern, ubiU32 ulFlags);
void FIL_fn_vFirstInit(void);
void FIL_fn_vSaveJPGInFile(char *p_szName, FIL_tdstPictureDesc_ *p_stPicture);

/* Fonctions du module pas encore recompilées */
void FIL_fn_vLoadBMPFromFileWithoutInvertPicture(char *p_szPath, char *p_szName, FIL_tdstPictureDesc_ *p_stPicture);
void FIL_fn_vLoadGFFromConcatFileWithoutInvertPicture(FIL_tdstConcatFile_ *p_stFile, char *p_szPath, char *p_szName,
                                                      FIL_tdstPictureDesc_ *p_stPicture);
void FIL_fn_vLoadGFFromFileWithoutInvertPicture(char *p_szPath, char *p_szName, FIL_tdstPictureDesc_ *p_stPicture);
void FIL_fn_vLoadTGAFromFileWithoutInvertPicture(char *p_szPath, char *p_szName, FIL_tdstPictureDesc_ *p_stPicture);
void FIL_fn_vInvertPicture(FIL_tdstPictureDesc_ *p_stPicture);
void FIL_vDivideBitmapBy2InX(FIL_tdstPictureDesc_ *p_stDst, FIL_tdstPictureDesc_ *p_stSrc, ubiU32 ulMode);
void FIL_vDivideBitmapBy2InY(FIL_tdstPictureDesc_ *p_stDst, FIL_tdstPictureDesc_ *p_stSrc, ubiU32 ulMode);
ubiU32 FIL_fn_xReadFile(void *p_vBuffer, ubiU32 ulSize, ubiU32 ulCount, FIL_tdstFileFormat_ *p_stFile);
void FIL_fn_vSearchInFile(FIL_tdstFileNameList_ *p_stList, char *p_szPattern, ubiU32 ulFlags);
ubiU8 FIL_fn_bValidatePath(char *p_szPath, char *p_szName);
void FIL_fn_vOpenFile(FIL_tdstFileFormat_ *p_stFile, char *p_szName, char *p_szMode, ubiU8 ucFlags);
void FIL_fn_vCloseFile(FIL_tdstFileFormat_ *p_stFile);

/* Fonctions d'autres modules pas encore recompilées */
void HMU_fn_vFree(void **p_p_vBlock, ubiU8 ucChannel);
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);
FIL_tdstFileFormat_ *png_get_io_ptr(png_struct_def *p_stPng);
ubiU8 Erm_fn_ucInitErrMsg(void);
jpeg_error_mgr *jpeg_std_error(jpeg_error_mgr *p_stErr);
void jpeg_CreateCompress(jpeg_compress_struct *p_stInfo, ubiS32 lVersion, ubiU32 ulSize);
void jpeg_stdio_dest(jpeg_compress_struct *p_stInfo, FIL_tdstFileFormat_ *p_stFile);
void jpeg_set_defaults(jpeg_compress_struct *p_stInfo);
void jpeg_start_compress(jpeg_compress_struct *p_stInfo, ubiU8 bWriteAllTables);
ubiU32 jpeg_write_scanlines(jpeg_compress_struct *p_stInfo, ubiU8 **p_p_ucLines, ubiU32 ulNbLines);
void jpeg_finish_compress(jpeg_compress_struct *p_stInfo);
void jpeg_destroy_compress(jpeg_compress_struct *p_stInfo);

#endif
