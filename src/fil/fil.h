/*
 * fil.h — module FIL (fichiers : images, listes de fichiers trouvés).
 * Dispositions d'après les accès du code.
 * EN: fil.h — FIL module (files: images, lists of found files).
 * Layouts from the code's accesses.
 */
#ifndef R3_FIL_H
#define R3_FIL_H

#include "../platform/r3_base.h"
#include "../platform/r3_port.h"

/* Image en mémoire | EN: In-memory image */
typedef struct FIL_tdstPictureDesc_ {
    ubiU8 *p_ucData;                          /* +0x00 pixels */
    ubiU8 ucNbLevels;                         /* +0x04 nombre de niveaux de réduction (mipmaps)
                                               * EN: +0x04 number of mipmap levels */
    ubiU8 ucBytesPerPixel;                    /* +0x05 */
    ubiU8 aUnknown06[2];
    ubiU32 ulWidth;                           /* +0x08 */
    ubiU32 ulHeight;                          /* +0x0c */
    ubiU32 ulFormat;                          /* +0x10 format des pixels en décimal (888, 8888, 565, 8…)
                                               * EN: +0x10 pixel format in decimal (888, 8888, 565, 8…) */
} FIL_tdstPictureDesc_;
R3_CHECK_OFFSET(FIL_tdstPictureDesc_, ulHeight, 0x0c);

/* Liste de fichiers trouvés (liste doublement chaînée avec père)
 * EN: List of found files (doubly linked list with father) */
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

/* Fichier ouvert (FIL_tdstFileFormat, 12 octets) : fichier de la bibliothèque C, ou tampon en mémoire lu ou
 * écrit comme un fichier
 * EN: Open file (FIL_tdstFileFormat, 12 bytes): C library file, or memory buffer read or written like a file */
struct FIL_tdstFileFormat_ {
    ubiU8 bInMemory;                          /* +0x00 non nul : p_vHandle est la position dans un tampon
                                               * EN: +0x00 nonzero: p_vHandle is the position in a buffer */
    ubiU8 aUnknown01[3];
    void *p_vHandle;                          /* +0x04 FILE* (nul si l'ouverture a échoué), ou position courante
                                               * EN: +0x04 FILE* (null if opening failed), or current position */
    ubiU8 *p_ucBegin;                         /* +0x08 début du tampon (nul pour un fichier)
                                               * EN: +0x08 start of the buffer (null for a file) */
};
R3_CHECK_OFFSET(FIL_tdstFileFormat_, p_ucBegin, 0x08);

/* Fichier contenu dans un fichier concaténé (24 octets, lu par FIL_fn_vOpenConcatFile)
 * EN: File contained in a concatenated file (24 bytes, read by FIL_fn_vOpenConcatFile) */
typedef struct FIL_tdstConcatFileEntry_ {
    char *szName;                             /* +0x00 nom du fichier | EN: +0x00 file name */
    ubiS32 lPathIndex;                        /* +0x04 rang du chemin dans d_szPaths (-1 : aucun)
                                               * EN: +0x04 rank of the path in d_szPaths (-1: none) */
    ubiU32 ulBeginPos;                        /* +0x08 position dans le fichier concaténé
                                               * EN: +0x08 position in the concatenated file */
    ubiU32 ulSize;                            /* +0x0c */
    ubiU32 ulXorKey;                          /* +0x10 clé de chiffrement des mots | EN: +0x10 word encryption key */
    ubiU32 ulChecksum;                        /* +0x14 somme de contrôle attendue | EN: +0x14 expected checksum */
} FIL_tdstConcatFileEntry_;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(FIL_tdstConcatFileEntry_) == 24, "FIL_tdstConcatFileEntry_");
#endif

/* Fichier concaténé (vue partielle ; src/ai_interp/misc.c en a une vue locale)
 * EN: Concatenated file (partial view; src/ai_interp/misc.c has a local view of it) */
struct FIL_tdstConcatFile_ {
    void *p_stFile;                           /* +0x00 FILE* du fichier concaténé
                                               * EN: +0x00 FILE* of the concatenated file */
    ubiU32 ulNbPaths;                         /* +0x04 */
    ubiU32 ulNbEntries;                       /* +0x08 */
    ubiU8 bXorEncoded;                        /* +0x0c noms et fichiers chiffrés (supposé)
                                               * EN: +0x0c names and files encrypted (assumed) */
    ubiU8 bChecksum;                          /* +0x0d sommes de contrôle présentes (supposé)
                                               * EN: +0x0d checksums present (assumed) */
    ubiU8 ucXorKey;                           /* +0x0e clé de chiffrement des noms | EN: +0x0e name encryption key */
    ubiU8 ucChecksum;                         /* +0x0f somme de contrôle des chemins | EN: +0x0f path checksum */
    char **d_szPaths;                         /* +0x10 */
    FIL_tdstConcatFileEntry_ *d_stEntries;    /* +0x14 */
};
R3_CHECK_OFFSET(FIL_tdstConcatFile_, d_stEntries, 0x14);

/* Fichier ouvert dans un fichier concaténé (positions en octets dans le fichier concaténé)
 * EN: File opened in a concatenated file (positions in bytes in the concatenated file) */
typedef struct FIL_tdstFileInConcatFile_ {
    ubiU8 bInMemory;                          /* +0x00 comme FIL_tdstFileFormat_ | EN: +0x00 like FIL_tdstFileFormat_ */
    ubiU8 bCheckOnClose;                      /* +0x01 non nul : contrôle de fin de lecture (supposé)
                                               * EN: +0x01 nonzero: end-of-read check (assumed) */
    ubiU8 bCacheToFill;                       /* +0x02 non nul : tampon à remplir avant de lire (supposé)
                                               * EN: +0x02 nonzero: buffer to fill before reading (assumed) */
    ubiU8 ucUnknown03;
    void *p_vHandle;                          /* +0x04 FILE* (supposé) | EN: +0x04 FILE* (assumed) */
    ubiU32 ulSize;                            /* +0x08 taille du fichier (non écrite hors fichier concaténé)
                                               * EN: +0x08 file size (not written outside a concatenated file) */
    ubiU32 ulBeginPos;                        /* +0x0c début du fichier | EN: +0x0c start of the file */
    ubiU32 ulCurrentPos;                      /* +0x10 position de lecture (relative ; voir FIL_fn_lReadFileInConcatFile)
                                               * EN: +0x10 read position (relative; see FIL_fn_lReadFileInConcatFile) */
    ubiU32 ulReadPos;                         /* +0x14 position de la prochaine lecture vers le tampon
                                               * EN: +0x14 position of the next read into the buffer */
    ubiU32 ulEndPos;                          /* +0x18 fin du fichier | EN: +0x18 end of the file */
    ubiU32 ulXorKey;                          /* +0x1c clé de chiffrement des mots (0 : aucune)
                                               * EN: +0x1c word encryption key (0: none) */
    ubiU32 ulExpectedChecksum;                /* +0x20 somme de contrôle attendue (0 : pas de contrôle)
                                               * EN: +0x20 expected checksum (0: no check) */
    ubiU32 ulCachePos;                        /* +0x24 position de lecture dans le tampon
                                               * EN: +0x24 read position in the buffer */
    ubiU32 ulCacheSize;                       /* +0x28 octets valides dans le tampon (taille du tampon avant)
                                               * EN: +0x28 valid bytes in the buffer (buffer size before) */
    ubiU32 ulChecksum;                        /* +0x2c somme de contrôle des mots lus
                                               * EN: +0x2c checksum of the words read */
    void *p_vCache;                           /* +0x30 tampon de lecture | EN: +0x30 read buffer */
} FIL_tdstFileInConcatFile_;
R3_CHECK_OFFSET(FIL_tdstFileInConcatFile_, p_vCache, 0x30);

/* Fichier trouvé (_finddata_t, vue partielle) | EN: Found file (_finddata_t, partial view) */
typedef struct _finddata_t {
    ubiU32 ulAttributes;                      /* +0x00 */
    ubiU8 aUnknown04[0x14 - 0x04];
    char szName[260];                         /* +0x14 */
} _finddata_t;

/* Structures de la libjpeg 6b de l'original (vues partielles ; « boolean » sur un octet). En natif : celles de la
 * libjpeg de l'hôte (<jpeglib.h>, mêmes noms de champs) ; jpeg_stdio_src / jpeg_stdio_dest de l'original prennent un
 * fichier du jeu (FIL_tdstFileFormat_), ils deviennent R3_jpeg_file_src / R3_jpeg_file_dest (port/glue/jpeg.c).
 * EN: Structures of the original's libjpeg 6b (partial views; "boolean" on one byte). In the native port: those
 * of the host's libjpeg (<jpeglib.h>, same field names); the original's jpeg_stdio_src / jpeg_stdio_dest take
 * a game file (FIL_tdstFileFormat_), they become R3_jpeg_file_src / R3_jpeg_file_dest (port/glue/jpeg.c). */
#ifdef R3_NATIVE
#include <stdio.h>
#include <jpeglib.h>
typedef struct jpeg_error_mgr jpeg_error_mgr;
typedef struct jpeg_common_struct jpeg_common_struct;
typedef struct jpeg_memory_mgr jpeg_memory_mgr;
typedef struct jpeg_decompress_struct jpeg_decompress_struct;
typedef struct jpeg_compress_struct jpeg_compress_struct;
#define FIL_C_lJpegLibVersion JPEG_LIB_VERSION
#define FIL_C_lJpegColorSpaceRGB JCS_RGB
void R3_jpeg_file_src(jpeg_decompress_struct *p_stInfo, FIL_tdstFileFormat_ *p_stFile);
void R3_jpeg_file_dest(jpeg_compress_struct *p_stInfo, FIL_tdstFileFormat_ *p_stFile);
#define jpeg_stdio_src(i, f) R3_jpeg_file_src((i), (f))
#define jpeg_stdio_dest(i, f) R3_jpeg_file_dest((i), (f))
#else
struct jpeg_common_struct;
typedef struct jpeg_error_mgr {
    void (*error_exit)(struct jpeg_common_struct *p_stInfo); /* +0x00 sortie sur erreur | EN: +0x00 error exit */
    ubiU8 aUnknown04[0x6c - 0x04];
    ubiS32 num_warnings;                      /* +0x6c avertissements (données corrompues)
                                               * EN: +0x6c warnings (corrupt data) */
    ubiU8 aUnknown70[0x84 - 0x70];
} jpeg_error_mgr;
R3_CHECK_OFFSET(jpeg_error_mgr, num_warnings, 0x6c);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(jpeg_error_mgr) == 0x84, "jpeg_error_mgr");
#endif

/* Début commun des structures de compression et de décompression
 * EN: Common start of the compression and decompression structures */
typedef struct jpeg_common_struct {
    jpeg_error_mgr *err;                      /* +0x00 */
} jpeg_common_struct;

/* Gestionnaire de mémoire de la libjpeg (vue partielle) | EN: libjpeg memory manager (partial view) */
typedef struct jpeg_memory_mgr {
    void *p_fnAllocSmall;                     /* +0x00 */
    void *p_fnAllocLarge;                     /* +0x04 */
    ubiU8 **(*alloc_sarray)(jpeg_common_struct *p_stInfo, ubiS32 lPoolId, ubiU32 ulSamplesPerRow,
                            ubiU32 ulNbRows); /* +0x08 tableau de lignes | EN: +0x08 array of lines */
} jpeg_memory_mgr;

typedef struct jpeg_decompress_struct {
    jpeg_error_mgr *err;                      /* +0x00 */
    jpeg_memory_mgr *mem;                     /* +0x04 */
    ubiU8 aUnknown08[0x1c - 0x08];
    ubiU32 image_width;                       /* +0x1c */
    ubiU32 image_height;                      /* +0x20 */
    ubiU8 aUnknown24[0x5c - 0x24];
    ubiU32 output_width;                      /* +0x5c */
    ubiU32 output_height;                     /* +0x60 */
    ubiS32 out_color_components;              /* +0x64 */
    ubiS32 output_components;                 /* +0x68 octets par pixel en sortie | EN: +0x68 bytes per output pixel */
    ubiU8 aUnknown6c[0x78 - 0x6c];
    ubiU32 output_scanline;                   /* +0x78 lignes déjà lues | EN: +0x78 lines already read */
    ubiU8 aUnknown7c[0x1ac - 0x7c];
} jpeg_decompress_struct;
R3_CHECK_OFFSET(jpeg_decompress_struct, output_width, 0x5c);
R3_CHECK_OFFSET(jpeg_decompress_struct, output_scanline, 0x78);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(jpeg_decompress_struct) == 428, "jpeg_decompress_struct");
#endif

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
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(jpeg_compress_struct) == 356, "jpeg_compress_struct");
#endif

#define FIL_C_lJpegLibVersion 62
#define FIL_C_lJpegColorSpaceRGB 2
#endif /* R3_NATIVE */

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
void FIL_fn_vLoadJPGFromFileWithoutInvertPicture(char *p_szPath, char *p_szName, FIL_tdstPictureDesc_ *p_stPicture);
void FIL_fn_vJpegErrorExit(jpeg_common_struct *p_stInfo);

/* Fonctions du module pas encore recompilées | EN: Functions of the module not yet rewritten */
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
void FIL_fn_vOpenFile(FIL_tdstFileFormat_ *p_stFile, char *p_szName, char *p_szMode, ubiU8 bInMemory);
void FIL_fn_vCloseFile(FIL_tdstFileFormat_ *p_stFile);
ubiU32 FIL_fn_xWriteFile(void *p_vBuffer, ubiU32 ulSize, ubiU32 ulCount, FIL_tdstFileFormat_ *p_stFile);
void FIL_fn_vSeekSet(FIL_tdstFileFormat_ *p_stFile, ubiU32 ulPosition);
ubiU32 FIL_fn_ulGetFileSize(char *szName);
ACP_tdxBool FIL_fn_bIsFileExist(char *szName);
void FIL_fn_vPngWriteFunction(png_struct_def *p_stPng, ubiU8 *p_ucBuffer, ubiU32 ulSize);
void FIL_TryToInsertFileNameInList(FIL_tdstFileNameList_ *p_stList, char *szPath, _finddata_t *p_stFound,
                                   ubiU32 ulAttributes);
void FIL_fn_vCloseConcatFile(FIL_tdstConcatFile_ **p_p_stFile);
void FIL_fn_vCloseFileInConcatFile(FIL_tdstFileInConcatFile_ **p_p_stFile);
void fn_vDestroyConcatFileHandle(FIL_tdstConcatFile_ *p_stFile);
void Erm_fn_ClearLastError(ubiU32 ulChannel);
void Erm_fn_v_UpdateLastError(ubiU16 uwModuleId, ubiU8 ucChannel, ubiU32 ulErrorNumber, ubiU16 uwSeverity,
                              ubiS32 lDebugLevel, ubiU8 ucTypeOfError, ubiU8 ucMode, char *szMessage);

/* Lot affsys : fichiers dans un fichier concaténé, images GF et PNG
 * EN: affsys batch: files in a concatenated file, GF and PNG images */
FIL_tdstFileInConcatFile_ *FIL_fn_hOpenFileInConcatFile(FIL_tdstConcatFile_ *p_stConcatFile, char *p_szPath,
                                                        char *p_szName);
void FIL_fn_vLoadPNGFromFileWithoutInvertPicture(char *p_szPath, char *p_szName, FIL_tdstPictureDesc_ *p_stPicture);
void FIL_fn_vSavePNGInFile(char *p_szName, FIL_tdstPictureDesc_ *p_stPicture);
void FIL_fn_vSaveGFInFile(char *p_szName, FIL_tdstPictureDesc_ *p_stPicture);

/* libpng 1.0.9 (liée au jeu, noms décorés en C++) | EN: libpng 1.0.9 (linked into the game, C++ mangled names) */
typedef struct png_info_struct png_info_struct;
typedef void (*FIL_tdfnPngError)(png_struct_def *p_stPng, const char *szMessage);
typedef void (*FIL_tdfnPngRW)(png_struct_def *p_stPng, ubiU8 *p_ucBuffer, ubiU32 ulSize);
typedef void (*FIL_tdfnPngFlush)(png_struct_def *p_stPng);
png_struct_def *png_create_read_struct(const char *szVersion, void *p_vErrorPtr, FIL_tdfnPngError p_fnError,
                                       FIL_tdfnPngError p_fnWarning);
png_struct_def *png_create_write_struct(const char *szVersion, void *p_vErrorPtr, FIL_tdfnPngError p_fnError,
                                        FIL_tdfnPngError p_fnWarning);
void png_set_read_fn(png_struct_def *p_stPng, void *p_vIo, FIL_tdfnPngRW p_fnRead);
void png_set_write_fn(png_struct_def *p_stPng, void *p_vIo, FIL_tdfnPngRW p_fnWrite, FIL_tdfnPngFlush p_fnFlush);
png_info_struct *png_create_info_struct(png_struct_def *p_stPng);
ubiS32 png_check_sig(ubiU8 *p_ucSig, ubiS32 lNb);
void png_set_sig_bytes(png_struct_def *p_stPng, ubiS32 lNb);
void png_read_info(png_struct_def *p_stPng, png_info_struct *p_stInfo);
ubiU32 png_get_IHDR(png_struct_def *p_stPng, png_info_struct *p_stInfo, ubiU32 *p_ulWidth, ubiU32 *p_ulHeight,
                    ubiS32 *p_lBitDepth, ubiS32 *p_lColorType, ubiS32 *p_lInterlace, ubiS32 *p_lCompression,
                    ubiS32 *p_lFilter);
void png_set_strip_16(png_struct_def *p_stPng);
ubiU32 png_get_valid(png_struct_def *p_stPng, png_info_struct *p_stInfo, ubiU32 ulFlag);
void png_set_expand(png_struct_def *p_stPng);
ubiU32 png_get_gAMA(png_struct_def *p_stPng, png_info_struct *p_stInfo, double *p_dGamma);
void png_set_gamma(png_struct_def *p_stPng, double dScreenGamma, double dFileGamma);
void png_read_update_info(png_struct_def *p_stPng, png_info_struct *p_stInfo);
ubiU32 png_get_rowbytes(png_struct_def *p_stPng, png_info_struct *p_stInfo);
ubiU8 png_get_channels(png_struct_def *p_stPng, png_info_struct *p_stInfo);
void png_read_image(png_struct_def *p_stPng, ubiU8 **p_p_ucRows);
void png_read_end(png_struct_def *p_stPng, png_info_struct *p_stInfo);
void png_destroy_read_struct(png_struct_def **p_p_stPng, png_info_struct **p_p_stInfo,
                             png_info_struct **p_p_stEndInfo);
void png_set_IHDR(png_struct_def *p_stPng, png_info_struct *p_stInfo, ubiU32 ulWidth, ubiU32 ulHeight,
                  ubiS32 lBitDepth, ubiS32 lColorType, ubiS32 lInterlace, ubiS32 lCompression, ubiS32 lFilter);
void png_write_info(png_struct_def *p_stPng, png_info_struct *p_stInfo);
void png_write_image(png_struct_def *p_stPng, ubiU8 **p_p_ucRows);
void png_write_end(png_struct_def *p_stPng, png_info_struct *p_stInfo);
void png_destroy_write_struct(png_struct_def **p_p_stPng, png_info_struct **p_p_stInfo);

/* Fonctions d'autres modules pas encore recompilées | EN: Functions of other modules not yet rewritten */
void HMU_fn_vFree(void **p_p_vBlock, ubiU8 ucChannel);
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);
FIL_tdstFileFormat_ *png_get_io_ptr(png_struct_def *p_stPng);
ubiU8 Erm_fn_ucInitErrMsg(void);
#ifndef R3_NATIVE   /* libjpeg de l'original (en natif : <jpeglib.h>)
                     * EN: the original's libjpeg (in the native port: <jpeglib.h>) */
jpeg_error_mgr *jpeg_std_error(jpeg_error_mgr *p_stErr);
void jpeg_CreateCompress(jpeg_compress_struct *p_stInfo, ubiS32 lVersion, ubiU32 ulSize);
void jpeg_stdio_dest(jpeg_compress_struct *p_stInfo, FIL_tdstFileFormat_ *p_stFile);
void jpeg_set_defaults(jpeg_compress_struct *p_stInfo);
void jpeg_start_compress(jpeg_compress_struct *p_stInfo, ubiU8 bWriteAllTables);
ubiU32 jpeg_write_scanlines(jpeg_compress_struct *p_stInfo, ubiU8 **p_p_ucLines, ubiU32 ulNbLines);
void jpeg_finish_compress(jpeg_compress_struct *p_stInfo);
void jpeg_destroy_compress(jpeg_compress_struct *p_stInfo);
void jpeg_CreateDecompress(jpeg_decompress_struct *p_stInfo, ubiS32 lVersion, ubiU32 ulSize);
void jpeg_stdio_src(jpeg_decompress_struct *p_stInfo, FIL_tdstFileFormat_ *p_stFile);
ubiS32 jpeg_read_header(jpeg_decompress_struct *p_stInfo, ubiU8 bRequireImage);
ubiU8 jpeg_start_decompress(jpeg_decompress_struct *p_stInfo);
ubiU32 jpeg_read_scanlines(jpeg_decompress_struct *p_stInfo, ubiU8 **p_p_ucLines, ubiU32 ulMaxLines);
void jpeg_destroy_decompress(jpeg_decompress_struct *p_stInfo);
#endif

#endif
