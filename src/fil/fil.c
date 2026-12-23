/*
 * fil.c — module FIL : images (chargement avec retournement, inversion rouge/bleu, taille des données),
 * listes de fichiers trouvés.
 * Globales : src/fil/globals.tsv.
 *
 * EN: fil.c — FIL module: images (loading with flipping, red/blue inversion, data size), lists of found files.
 * Globals: src/fil/globals.tsv.
 */
#include "fil.h"
#include "fil_list.h"

extern ubiU8 FIL_g_ucModuleId;
extern ubiU8 FIL_g_ucState275150;

#define FIL_C_ucMemoryChannel 1     /* canal mémoire de HMU (supposé) | EN: HMU memory channel (assumed) */

/* 0xa0af0 : charge un BMP et le retourne (si le chargement a réussi)
 * EN: loads a BMP and flips it (if loading succeeded) */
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

/* 0xa4bd0 : échange les octets 0 et 2 de chaque pixel d'une image à 3 octets par pixel
 * EN: swaps bytes 0 and 2 of each pixel of an image with 3 bytes per pixel */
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

/* 0xa4f30 : libère les pixels et remet la description à zéro
 * EN: frees the pixels and resets the description to zero */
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

/* 0xa3570 : réduit une image de moitié dans les deux sens (par une image intermédiaire)
 * EN: reduces an image by half in both directions (through an intermediate image) */
void FIL_vDivideBitmapSurfaceBy2(FIL_tdstPictureDesc_ *p_stDst, FIL_tdstPictureDesc_ *p_stSrc, ubiU32 ulMode)
{
    FIL_tdstPictureDesc_ stHalfX;   /* remplie par FIL_vDivideBitmapBy2InX | EN: filled by FIL_vDivideBitmapBy2InX */

    FIL_vDivideBitmapBy2InX(&stHalfX, p_stSrc, ulMode);
    FIL_vDivideBitmapBy2InY(p_stDst, &stHalfX, ulMode);
    FIL_fn_vFreePicture(&stHalfX);
}

/* 0xa4fd0 : taille des pixels, niveaux de réduction compris (chaque dimension divisée par 2 jusqu'à 1)
 * EN: size of the pixels, mipmap levels included (each dimension divided by 2 down to 1) */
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

/* 0xa5770 : lecture pour libpng, depuis le fichier associé | EN: read callback for libpng, from the associated file */
void FIL_fn_vPngReadFunction(png_struct_def *p_stPng, ubiU8 *p_ucBuffer, ubiU32 ulSize)
{
    FIL_fn_xReadFile(p_ucBuffer, 1, ulSize, png_get_io_ptr(p_stPng));
}

/* 0xa60d0 */
ubiU32 FIL_fn_ulGetNumberOfFiles(FIL_tdstFileNameList_ *p_stList)
{
    return FIL_M_ulGetNumberOfFiles(p_stList);
}

/* 0xa6440 : retire un élément de sa liste et le libère (nom compris)
 * EN: removes an element from its list and frees it (name included) */
void FIL_fn_vDestroyOnElementInFileNameList(FIL_tdstFileNameListElement_ *p_stElement)
{
    FIL_M_vDestroyOnElementInFileNameList(p_stElement);
}

/* 0xa6580 : détruit la liste et tous ses éléments | EN: destroys the list and all its elements */
void FIL_fn_vDestroySearchedFile(FIL_tdstFileNameList_ *p_stList)
{
    FIL_M_vDestroySearchedFile(p_stList);
}

/* 0xa6640 : nouvelle liste des fichiers correspondant au motif | EN: new list of the files matching the pattern */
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


/* 0xa3300 : enregistre une image RVB en JPEG (les composantes sont inversées le temps de l'écriture)
 * EN: saves an RGB image as JPEG (the components are swapped for the duration of the write) */
void FIL_fn_vSaveJPGInFile(char *p_szName, FIL_tdstPictureDesc_ *p_stPicture)
{
    FIL_tdstFileFormat_ stFile;
    jpeg_error_mgr stErr;
    jpeg_compress_struct stInfo;
    ubiU8 *p_ucLine;
    ubiU32 ulStride;

    FIL_fn_bValidatePath("", p_szName);
    FIL_fn_vOpenFile(&stFile, p_szName, "wb", 0);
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

/* ===================================================================================================== *
 * Fichiers (bibliothèque C ou tampon en mémoire), fichiers concaténés, listes (lot jeu)
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Files (C library or memory buffer), concatenated files, lists (game batch)
 * ===================================================================================================== */

#define FIL_C_lOpenMode 0x8002              /* mode de _open : binaire, lecture et écriture
                                             * EN: _open mode: binary, read and write */
#define FIL_C_lOpenRights 2048              /* droits passés à _open (supposé)
                                             * EN: permissions passed to _open (assumed) */
#define FIL_C_ulErrConcatFileReadIncomplete 5

/* Copie à la façon de CodeWarrior : tailles 1, 2, 4 et 8 en une lecture, les autres par BlockMoveData
 * EN: CodeWarrior-style copy: sizes 1, 2, 4 and 8 in a single read, the others through BlockMoveData */
static void FIL_fn_vCopyBlock(void *p_vDst, const void *p_vSrc, ubiS32 lSize)
{
    switch (lSize) {
    case 1: *(ubiU8 *)p_vDst = *(const ubiU8 *)p_vSrc; break;
    case 2: *(ubiU16 *)p_vDst = *(const ubiU16 *)p_vSrc; break;
    case 4: *(ubiU32 *)p_vDst = *(const ubiU32 *)p_vSrc; break;
    case 8:
        ((ubiU32 *)p_vDst)[0] = ((const ubiU32 *)p_vSrc)[0];
        ((ubiU32 *)p_vDst)[1] = ((const ubiU32 *)p_vSrc)[1];
        break;
    default: R3_MemMove(p_vDst, p_vSrc, (R3_size_t)lSize); break;
    }
}

/* 0xa5bd0 — ouvre un fichier (fopen), ou prend szName comme tampon en mémoire
 * EN: opens a file (fopen), or takes szName as a memory buffer */
void FIL_fn_vOpenFile(FIL_tdstFileFormat_ *p_stFile, char *p_szName, char *p_szMode, ubiU8 bInMemory)
{
    if (bInMemory == 0) {
        p_stFile->bInMemory = 0;
        p_stFile->p_vHandle = fopen(p_szName, p_szMode);
        p_stFile->p_ucBegin = NULL;
    } else {
        p_stFile->bInMemory = 1;
        p_stFile->p_vHandle = p_szName;
        p_stFile->p_ucBegin = (ubiU8 *)p_szName;
    }
}

/* 0xa5a30 — lit ulCount éléments de ulSize octets ; rend le nombre d'éléments (fichier) ou d'octets (tampon)
 * EN: reads ulCount elements of ulSize bytes; returns the number of elements (file) or of bytes (buffer) */
ubiU32 FIL_fn_xReadFile(void *p_vBuffer, ubiU32 ulSize, ubiU32 ulCount, FIL_tdstFileFormat_ *p_stFile)
{
    ubiU32 ulRead;

    if (p_stFile->bInMemory == 0)
        return (ubiU32)fread(p_vBuffer, ulSize, ulCount, (R3_FILE *)p_stFile->p_vHandle);
    ulRead = ulSize * ulCount;
    FIL_fn_vCopyBlock(p_vBuffer, p_stFile->p_vHandle, (ubiS32)ulRead);
    p_stFile->p_vHandle = (ubiU8 *)p_stFile->p_vHandle + ulRead;
    return ulRead;
}

/* 0xa5910 — écrit ulCount éléments de ulSize octets (même convention que FIL_fn_xReadFile)
 * EN: writes ulCount elements of ulSize bytes (same convention as FIL_fn_xReadFile) */
ubiU32 FIL_fn_xWriteFile(void *p_vBuffer, ubiU32 ulSize, ubiU32 ulCount, FIL_tdstFileFormat_ *p_stFile)
{
    ubiU32 ulWritten;

    if (p_stFile->bInMemory == 0)
        return (ubiU32)fwrite(p_vBuffer, ulSize, ulCount, (R3_FILE *)p_stFile->p_vHandle);
    ulWritten = ulSize * ulCount;
    FIL_fn_vCopyBlock(p_stFile->p_vHandle, p_vBuffer, (ubiS32)ulWritten);
    p_stFile->p_vHandle = (ubiU8 *)p_stFile->p_vHandle + ulWritten;
    return ulWritten;
}

/* 0xa5b50 */
void FIL_fn_vCloseFile(FIL_tdstFileFormat_ *p_stFile)
{
    if (p_stFile->bInMemory == 0)
        fclose((R3_FILE *)p_stFile->p_vHandle);
}

/* 0xa5880 — position absolue | EN: absolute position */
void FIL_fn_vSeekSet(FIL_tdstFileFormat_ *p_stFile, ubiU32 ulPosition)
{
    if (p_stFile->bInMemory == 0)
        fseek((R3_FILE *)p_stFile->p_vHandle, (long)ulPosition, 0);
    else
        p_stFile->p_vHandle = p_stFile->p_ucBegin + ulPosition;
}

/* 0xa6030 — taille du fichier (0 s'il ne s'ouvre pas) | EN: file size (0 if it does not open) */
ubiU32 FIL_fn_ulGetFileSize(char *szName)
{
    ubiU32 ulSize = 0;
    ubiS32 hFile;

    hFile = _open(szName, FIL_C_lOpenMode, FIL_C_lOpenRights);
    if (hFile != -1) {
        ulSize = (ubiU32)_filelength(hFile);
        _close(hFile);
    }
    return ulSize;
}

/* 0xa63c0 */
ACP_tdxBool FIL_fn_bIsFileExist(char *szName)
{
    ACP_tdxBool bExist = 0;
    R3_FILE *p_stFile;

    p_stFile = fopen(szName, "rb");
    if (p_stFile != NULL) {
        fclose(p_stFile);
        bExist = 1;
    }
    return bExist;
}

/* 0xa56d0 — écriture pour libpng, dans le fichier associé | EN: write callback for libpng, into the associated file */
void FIL_fn_vPngWriteFunction(png_struct_def *p_stPng, ubiU8 *p_ucBuffer, ubiU32 ulSize)
{
    fwrite(p_ucBuffer, 1, ulSize, (R3_FILE *)png_get_io_ptr(p_stPng));
}

/* 0xa5d80 — ajoute en fin de liste le fichier trouvé (« chemin\nom », ou le nom seul sans chemin) s'il a tous
 * les attributs demandés et n'est ni « . » ni « .. »
 * EN: appends the found file to the end of the list ("path\name", or the name alone without path) if it has all
 * the requested attributes and is neither "." nor ".." */
void FIL_TryToInsertFileNameInList(FIL_tdstFileNameList_ *p_stList, char *szPath, _finddata_t *p_stFound,
                                   ubiU32 ulAttributes)
{
    FIL_tdstFileNameListElement_ *p_stElement;
    ubiU32 ulLength;

    if (ulAttributes != (ulAttributes & p_stFound->ulAttributes))
        return;
    if (strcmp(p_stFound->szName, ".") == 0)
        return;
    if (strcmp(p_stFound->szName, "..") == 0)
        return;
    p_stElement = HMU_fn_p_vMalloc(sizeof(FIL_tdstFileNameListElement_), FIL_C_ucMemoryChannel);
    p_stElement->p_stNext = NULL;
    p_stElement->p_stPrev = NULL;
    p_stElement->p_stFather = NULL;
    if (*szPath != '\0') {
        ulLength = (ubiU32)strlen(p_stFound->szName);
        p_stElement->p_szFileName = HMU_fn_p_vMalloc((ubiU32)(strlen(szPath) + (ulLength + 2)), FIL_C_ucMemoryChannel);
        sprintf(p_stElement->p_szFileName, "%s\\%s", szPath, p_stFound->szName);
    } else {
        p_stElement->p_szFileName = HMU_fn_p_vMalloc((ubiU32)(strlen(p_stFound->szName) + 1), FIL_C_ucMemoryChannel);
        sprintf(p_stElement->p_szFileName, "%s", p_stFound->szName);
    }
    /* retrait d'une liste éventuelle (macro de liste : sans effet sur un élément neuf)
     * EN: removal from a possible list (list macro: no effect on a new element) */
    if (p_stElement->p_stNext != NULL)
        p_stElement->p_stNext->p_stPrev = p_stElement->p_stPrev;
    if (p_stElement->p_stPrev != NULL)
        p_stElement->p_stPrev->p_stNext = p_stElement->p_stNext;
    if (p_stElement->p_stFather != NULL) {
        p_stElement->p_stFather->ulNumberOfFiles--;
        if (p_stElement->p_stFather->p_stFirst == p_stElement)
            p_stElement->p_stFather->p_stFirst = p_stElement->p_stNext;
        if (p_stElement->p_stFather->p_stLast == p_stElement)
            p_stElement->p_stFather->p_stLast = p_stElement->p_stPrev;
    }
    p_stElement->p_stPrev = NULL;
    p_stElement->p_stFather = NULL;
    p_stElement->p_stNext = NULL;
    /* ajout en fin | EN: append at the end */
    p_stElement->p_stPrev = p_stList->p_stLast;
    p_stElement->p_stFather = p_stList;
    if (p_stList->p_stFirst == NULL)
        p_stList->p_stFirst = p_stElement;
    else
        p_stList->p_stLast->p_stNext = p_stElement;
    p_stList->p_stLast = p_stElement;
    p_stList->ulNumberOfFiles++;
}

/* 0xa1700 */
void FIL_fn_vCloseConcatFile(FIL_tdstConcatFile_ **p_p_stFile)
{
    if (*p_p_stFile == NULL)
        return;
    fclose((R3_FILE *)(*p_p_stFile)->p_stFile);
    fn_vDestroyConcatFileHandle(*p_p_stFile);
    *p_p_stFile = NULL;
}

/* 0xa10a0 — ferme un fichier lu dans un fichier concaténé (erreur signalée si la lecture n'est pas allée au
 * bout, supposé) et libère son tampon
 * EN: closes a file read from a concatenated file (error reported if reading did not reach the end, assumed)
 * and frees its buffer */
void FIL_fn_vCloseFileInConcatFile(FIL_tdstFileInConcatFile_ **p_p_stFile)
{
    FIL_tdstFileInConcatFile_ *p_stFile = *p_p_stFile;

    if (p_stFile->ucUnknown01 != 0 && p_stFile->ulUnknown18 == p_stFile->ulUnknown14 && p_stFile->ulUnknown20 != 0
        && p_stFile->ulUnknown2c != p_stFile->ulUnknown20) {
        Erm_fn_ClearLastError(0);
        Erm_fn_v_UpdateLastError(6, FIL_g_ucModuleId, 0, FIL_C_ulErrConcatFileReadIncomplete, -1, 255, 255, NULL);
    }
    if ((*p_p_stFile)->bInMemory == 0)
        fclose((R3_FILE *)(*p_p_stFile)->p_vHandle);
    if (p_p_stFile != NULL) {
        if ((*p_p_stFile)->p_vCache != NULL)
            HMU_fn_vFree(&(*p_p_stFile)->p_vCache, 1);
        HMU_fn_vFree((void **)p_p_stFile, 1);
        *p_p_stFile = NULL;
    }
}

/* ======================================================================================================
 * Lecture dans un fichier concaténé (lot systeme)
 * ======================================================================================================
 * EN: ======================================================================================================
 * Reading in a concatenated file (systeme batch)
 * ====================================================================================================== */

/* Copie de ulSize octets ; 1, 2, 4 et 8 octets par une seule lecture (8 : lfd / stfd, copie des bits)
 * EN: Copy of ulSize bytes; 1, 2, 4 and 8 bytes by a single read (8: lfd / stfd, bit copy) */
static void FIL_fn_vCopyBytes(void *p_vDst, void *p_vSrc, ubiS32 lSize)
{
    switch (lSize) {
    case 1:
        *(ubiU8 *)p_vDst = *(ubiU8 *)p_vSrc;
        break;
    case 2:
        *(ubiU16 *)p_vDst = *(ubiU16 *)p_vSrc;
        break;
    case 4:
        *(ubiU32 *)p_vDst = *(ubiU32 *)p_vSrc;
        break;
    case 8:
        *(double *)p_vDst = *(double *)p_vSrc;
        break;
    default:
        R3_MemMove(p_vDst, p_vSrc, lSize);
        break;
    }
}

/* 0xa11d0 — remplit le tampon depuis la position courante ramenée à un multiple de 4 depuis le début du fichier ;
 * déchiffre les mots (clé ulXorKey) et cumule la somme de contrôle (mots lus en petit-boutiste). Rend le nombre
 * d'octets lus
 * EN: fills the buffer from the current position rounded to a multiple of 4 from the start of the file;
 * decrypts the words (key ulXorKey) and accumulates the checksum (words read as little-endian). Returns the
 * number of bytes read */
ubiU32 FIL_fn_ulReadFromFileToCacheInConcatFile(FIL_tdstFileInConcatFile_ *p_stFile)
{
    ubiU32 ulMisalignment = 0;
    ubiU32 ulRead, ulNbWords, i;
    ubiU32 ulPadding = (p_stFile->ulUnknown14 - p_stFile->ulBeginPos) & 3;

    if (ulPadding != 0) {
        p_stFile->ulUnknown14 -= ulPadding;
        ulMisalignment = ulPadding;
    }
    fseek((R3_FILE *)p_stFile->p_vHandle, p_stFile->ulUnknown14, 0);
    if (p_stFile->ulUnknown14 + p_stFile->ulCacheSize > p_stFile->ulUnknown18)
        ulRead = (ubiU32)fread(p_stFile->p_vCache, 1, p_stFile->ulUnknown18 - p_stFile->ulUnknown14,
                               (R3_FILE *)p_stFile->p_vHandle);
    else
        ulRead = (ubiU32)fread(p_stFile->p_vCache, 1, p_stFile->ulCacheSize, (R3_FILE *)p_stFile->p_vHandle);
    p_stFile->ulUnknown14 += ulRead;
    p_stFile->ulCachePos = ulMisalignment;
    p_stFile->ulCacheSize = ulRead;
    p_stFile->bCacheToFill = 0;
    if (p_stFile->ulXorKey != 0 || p_stFile->ulUnknown20 != 0) {
        ulNbWords = ulRead >> 2;
        for (i = 0; i < ulNbWords; i++) {
            if (p_stFile->ulXorKey != 0)
                ((ubiU32 *)p_stFile->p_vCache)[i] ^= p_stFile->ulXorKey;
            if (p_stFile->ulUnknown20 != 0) {
                ubiU8 *p_ucWord = (ubiU8 *)p_stFile->p_vCache + 4 * i;

                p_stFile->ulUnknown2c += (ubiU32)p_ucWord[0] | ((ubiU32)p_ucWord[1] << 8)
                                         | ((ubiU32)p_ucWord[2] << 16) | ((ubiU32)p_ucWord[3] << 24);
            }
        }
    }
    return ulRead;
}

/* 0xa0e30 — lit lCount éléments de lSize octets (au plus ce qui reste du fichier) par le tampon ; rend le nombre
 * d'éléments lus. ulCurrentPos avance mal quand la lecture déborde du tampon (comme l'original : il reçoit ce
 * qui reste à lire, pas ce qui a été lu)
 * EN: reads lCount elements of lSize bytes (at most what remains of the file) through the buffer; returns the
 * number of elements read. ulCurrentPos advances wrongly when the read overflows the buffer (like the
 * original: it receives what remains to be read, not what was read) */
ubiS32 FIL_fn_lReadFileInConcatFile(void *p_vDst, ubiS32 lSize, ubiS32 lCount, FIL_tdstFileInConcatFile_ *p_stFile)
{
    ubiS32 lNbRead = 0;
    ubiU32 ulTotal, ulAvailable, ulPart;
    ubiS32 lRemaining;
    ubiU8 *p_ucDst;

    if (p_stFile == NULL)
        return 0;
    ulTotal = lSize * lCount;
    if ((ubiS32)ulTotal <= 0)
        return 0;
    ulAvailable = (p_stFile->ulCacheSize - p_stFile->ulCachePos) + (p_stFile->ulUnknown18 - p_stFile->ulUnknown14);
    if (ulTotal > ulAvailable)
        ulTotal = ulAvailable;
    lNbRead = (ubiS32)ulTotal / lSize;
    lRemaining = (ubiS32)ulTotal;
    p_ucDst = (ubiU8 *)p_vDst;
    while (lRemaining != 0) {
        if (p_stFile->bCacheToFill == 0 && !(p_stFile->ulCachePos + lRemaining > p_stFile->ulCacheSize)) {
            FIL_fn_vCopyBytes(p_ucDst, (ubiU8 *)p_stFile->p_vCache + p_stFile->ulCachePos, lRemaining);
            p_ucDst += lRemaining;
            p_stFile->ulCachePos += lRemaining;
            p_stFile->ulCurrentPos += lRemaining;
            lRemaining = 0;
        } else if (p_stFile->bCacheToFill == 0 && p_stFile->ulCachePos < p_stFile->ulCacheSize) {
            ulPart = p_stFile->ulCacheSize - p_stFile->ulCachePos;
            FIL_fn_vCopyBytes(p_ucDst, (ubiU8 *)p_stFile->p_vCache + p_stFile->ulCachePos, (ubiS32)ulPart);
            ulPart = p_stFile->ulCacheSize - p_stFile->ulCachePos;
            p_ucDst += ulPart;
            p_stFile->ulCachePos = p_stFile->ulCacheSize;
            lRemaining -= ulPart;
            p_stFile->ulCurrentPos += lRemaining;
        } else {
            FIL_fn_ulReadFromFileToCacheInConcatFile(p_stFile);
        }
    }
    return lNbRead;
}

/* ======================================================================================================
 * Lot affsys : chemins, retournement d'image, fichiers dans un fichier concaténé, images GF et PNG
 * ======================================================================================================
 * EN: ======================================================================================================
 * affsys batch: paths, image flipping, files in a concatenated file, GF and PNG images
 * ====================================================================================================== */

#define FIL_C_ulPaletteSize 1024            /* palette (256 couleurs RVBA) devant les pixels à 1 octet
                                             * EN: palette (256 RGBA colors) in front of the 1-byte pixels */
#define FIL_C_ulConcatCacheSize 0x40000     /* tampon de lecture d'un fichier dans un fichier concaténé
                                             * EN: read buffer of a file in a concatenated file */
#define FIL_C_ulPathSize 1024
#define FIL_C_ulGFHeaderSize 15
#define FIL_C_lPngSigSize 8
#define FIL_C_lPngColorTypePalette 3
#define FIL_C_lPngColorTypeRGB 2
#define FIL_C_lPngColorTypeRGBA 6
#define FIL_C_ulPngInfoTRNS 0x10            /* PNG_INFO_tRNS */
#define FIL_C_dPngScreenGamma 2.2

/* En-tête d'une image GF (15 octets dans le fichier) | EN: Header of a GF image (15 bytes in the file) */
typedef struct FIL_tdstGFHeader_ {
    ubiU32 ulFormat;                          /* +0x00 888, 8888, 565, 1555, 4444, 88 ou 1888
                                               * EN: +0x00 888, 8888, 565, 1555, 4444, 88 or 1888 */
    ubiU32 ulWidth;                           /* +0x04 */
    ubiU32 ulHeight;                          /* +0x08 */
    ubiU8 ucBytesPerPixel;                    /* +0x0c */
    ubiU8 ucNbLevels;                         /* +0x0d */
    ubiU8 ucRepeatMarker;                     /* +0x0e octet qui annonce une répétition (valeur, nombre)
                                               * EN: +0x0e byte that announces a repetition (value, count) */
} FIL_tdstGFHeader_;

/* Taille de la palette qui précède les pixels : 1024 octets pour une image à 1 octet par pixel
 * EN: Size of the palette preceding the pixels: 1024 bytes for an image with 1 byte per pixel */
static ubiU32 FIL_fn_ulPaletteSize(ubiU8 ucBytesPerPixel)
{
    return ucBytesPerPixel == 1 ? FIL_C_ulPaletteSize : 0;
}

/* 0xa6120 : remplace « / » par « \ » dans le chemin et le nom ; si le répertoire de « chemin\nom » n'existe pas,
 * le crée niveau par niveau (chdir, sinon mkdir), puis revient au répertoire courant. Rend 0 si un niveau n'a pas
 * pu être atteint
 * EN: replaces "/" with "\" in the path and name; if the directory of "path\name" does not exist, creates it
 * level by level (chdir, otherwise mkdir), then returns to the current directory. Returns 0 if a level could
 * not be reached */
ubiU8 FIL_fn_bValidatePath(char *p_szPath, char *p_szName)
{
    char szFullName[FIL_C_ulPathSize];
    char szCurrentDir[FIL_C_ulPathSize];
    ubiU8 bOk = 1;
    char *p_cSeparator;
    char *p_cLevel;

    while (strchr(p_szPath, '/') != NULL)       /* strchr appelé deux fois par caractère, comme l'original
                                                 * EN: strchr called twice per character, like the original */
        *strchr(p_szPath, '/') = '\\';
    while (strchr(p_szName, '/') != NULL)
        *strchr(p_szName, '/') = '\\';
    if (p_szPath[strlen(p_szPath) - 1] == '\\' || p_szPath[0] == 0)
        sprintf(szFullName, "%s%s", p_szPath, p_szName);
    else
        sprintf(szFullName, "%s\\%s", p_szPath, p_szName);
    p_cSeparator = strrchr(szFullName, '\\');
    if (p_cSeparator == NULL)
        return 1;
    *p_cSeparator = 0;
    if (_access(szFullName, 0) != -1)
        return bOk;
    *p_cSeparator = '\\';
    p_cLevel = szFullName;
    getcwd(szCurrentDir, FIL_C_ulPathSize);
    if (szFullName[0] != 0 && szFullName[1] == ':') {
        /* lecteur : « X:\ » | EN: drive: "X:\" */
        char cSaved2 = szFullName[2];
        char cSaved3 = szFullName[3];

        szFullName[2] = '\\';
        szFullName[3] = 0;
        if (chdir(szFullName) == -1)
            bOk = 0;
        szFullName[2] = cSaved2;
        szFullName[3] = cSaved3;
    }
    while (bOk && (p_cSeparator = strchr(p_cLevel, '\\')) != NULL) {
        *p_cSeparator = 0;
        if (*p_cLevel != 0) {
            if (chdir(p_cLevel) == -1) {
                mkdir(p_cLevel);
                if (chdir(p_cLevel) == -1)
                    bOk = 0;
            }
            p_cLevel += strlen(p_cLevel);
            *p_cSeparator = '\\';
            p_cLevel++;
        } else {
            /* niveau vide (chemin qui commence par « \ ») : racine. Le séparateur n'est pas rétabli ni le niveau
             * avancé : la recherche suivante part d'une chaîne vide et la boucle s'arrête (sic : les niveaux
             * suivants ne sont ni visités ni créés)
             * EN: empty level (path starting with "\"): root. The separator is not restored nor the level advanced:
             * the next
             * search starts from an empty string and the loop stops (sic: the following levels are neither visited
             * nor
             * created) */
            chdir("\\");
        }
    }
    if (chdir(szCurrentDir) == -1)
        bOk = 0;
    return bOk;
}

/* 0xa4c80 : retourne l'image de haut en bas, chaque niveau de réduction séparément (palette sautée)
 * EN: flips the image top to bottom, each mipmap level separately (palette skipped) */
void FIL_fn_vInvertPicture(FIL_tdstPictureDesc_ *p_stPicture)
{
    ubiU32 ulWidth = p_stPicture->ulWidth;
    ubiU32 ulHeight = p_stPicture->ulHeight;
    void *p_vLine = HMU_fn_p_vMalloc(ulWidth * p_stPicture->ucBytesPerPixel, FIL_C_ucMemoryChannel);
    ubiU8 *p_ucLevel = p_stPicture->p_ucData;
    ubiU32 ulNbLevels, ulLevel, ulLine, ulTop, ulBottom;

    if (p_stPicture->ucBytesPerPixel == 1)
        p_ucLevel += FIL_C_ulPaletteSize;
    ulNbLevels = p_stPicture->ucNbLevels != 0 ? p_stPicture->ucNbLevels : 1;
    for (ulLevel = 0; ulLevel < ulNbLevels; ulLevel++) {
        ubiU32 ulHalf = ulHeight >> 1;

        for (ulLine = 0, ulTop = 0; ulLine < ulHalf; ulLine++, ulTop += ulWidth) {
            FIL_fn_vCopyBytes(p_vLine, p_ucLevel + p_stPicture->ucBytesPerPixel * ulTop,
                              (ubiS32)(ulWidth * p_stPicture->ucBytesPerPixel));
            ulBottom = ulWidth * (ulHeight - 1 - ulLine);
            FIL_fn_vCopyBytes(p_ucLevel + p_stPicture->ucBytesPerPixel * ulTop,
                              p_ucLevel + p_stPicture->ucBytesPerPixel * ulBottom,
                              (ubiS32)(ulWidth * p_stPicture->ucBytesPerPixel));
            FIL_fn_vCopyBytes(p_ucLevel + p_stPicture->ucBytesPerPixel * ulBottom, p_vLine,
                              (ubiS32)(ulWidth * p_stPicture->ucBytesPerPixel));
        }
        p_ucLevel += p_stPicture->ucBytesPerPixel * (ulWidth * ulHeight);
        if (ulWidth != 1)
            ulWidth >>= 1;
        if (ulHeight != 1)
            ulHeight >>= 1;
    }
    HMU_fn_vFree(&p_vLine, FIL_C_ucMemoryChannel);
}

/* Tampon de lecture d'un fichier ouvert dans un fichier concaténé : au plus 256 Ko, vide au départ
 * EN: Read buffer of a file opened in a concatenated file: at most 256 KB, empty at start */
static void FIL_fn_vAllocConcatCache(FIL_tdstFileInConcatFile_ *p_stFile, ubiU32 ulSize)
{
    if (ulSize > FIL_C_ulConcatCacheSize) {
        p_stFile->p_vCache = HMU_fn_p_vMalloc(FIL_C_ulConcatCacheSize, FIL_C_ucMemoryChannel);
        p_stFile->ulCacheSize = FIL_C_ulConcatCacheSize;
    } else {
        p_stFile->p_vCache = HMU_fn_p_vMalloc(ulSize, FIL_C_ucMemoryChannel);
        p_stFile->ulCacheSize = ulSize;
    }
    p_stFile->ulCachePos = p_stFile->ulCacheSize;
}

/* 0xa1380 : ouvre « chemin\nom » : dans le fichier concaténé si un de ses fichiers porte ce nom (chemin compris,
 * sans casse), sinon sur le disque. NULL si le fichier n'est trouvé nulle part
 * EN: opens "path\name": in the concatenated file if one of its files bears this name (path included, case
 * ignored), otherwise on disk. NULL if the file is found nowhere */
FIL_tdstFileInConcatFile_ *FIL_fn_hOpenFileInConcatFile(FIL_tdstConcatFile_ *p_stConcatFile, char *p_szPath,
                                                        char *p_szName)
{
    FIL_tdstFileInConcatFile_ *p_stFile = NULL;
    ubiU8 bFound = 0;
    char szFullName[FIL_C_ulPathSize];
    char *p_cSeparator;
    char *p_szShortName;
    ubiU32 i;

    while ((p_cSeparator = strchr(p_szName, '/')) != NULL)
        *p_cSeparator = '\\';
    p_cSeparator = strrchr(p_szName, '\\');
    p_szShortName = p_cSeparator == NULL ? p_szName : p_cSeparator + 1;
    if (p_stConcatFile != NULL) {
        for (i = 0; i < p_stConcatFile->ulNbEntries && !bFound; i++) {
            FIL_tdstConcatFileEntry_ *p_stEntry;

            if (stricmp(p_szShortName, p_stConcatFile->d_stEntries[i].szName) != 0)
                continue;
            p_stEntry = &p_stConcatFile->d_stEntries[i];
            if (p_stEntry->lPathIndex == -1)
                strcpy(szFullName, p_stEntry->szName);
            else
                sprintf(szFullName, "%s\\%s", p_stConcatFile->d_szPaths[p_stEntry->lPathIndex], p_stEntry->szName);
            if (stricmp(p_szName, szFullName) != 0)
                continue;
            bFound = 1;
            p_stFile = (FIL_tdstFileInConcatFile_ *)HMU_fn_p_vMalloc(sizeof(FIL_tdstFileInConcatFile_),
                                                                     FIL_C_ucMemoryChannel);
            p_stFile->bInMemory = 1;
            p_stFile->ucUnknown01 = 1;
            p_stFile->bCacheToFill = 1;
            p_stFile->p_vHandle = p_stConcatFile->p_stFile;
            p_stFile->ulSize = p_stConcatFile->d_stEntries[i].ulSize;
            p_stFile->ulBeginPos = p_stConcatFile->d_stEntries[i].ulBeginPos;
            p_stFile->ulCurrentPos = p_stConcatFile->d_stEntries[i].ulBeginPos;
            p_stFile->ulUnknown14 = p_stConcatFile->d_stEntries[i].ulBeginPos;
            p_stFile->ulUnknown18 = p_stConcatFile->d_stEntries[i].ulBeginPos + p_stConcatFile->d_stEntries[i].ulSize;
            if (p_stConcatFile->bXorEncoded == 0 && p_stConcatFile->bChecksum == 0) {
                p_stFile->ulXorKey = 0;
                p_stFile->ulUnknown20 = 0;
            } else {
                p_stFile->ulXorKey = p_stConcatFile->d_stEntries[i].ulXorKey;
                p_stFile->ulUnknown20 = p_stConcatFile->d_stEntries[i].ulChecksum;
            }
            p_stFile->ulUnknown2c = 0;
            FIL_fn_vAllocConcatCache(p_stFile, p_stConcatFile->d_stEntries[i].ulSize);
        }
    }
    if (!bFound) {
        ubiU32 ulSize;
        R3_FILE *p_stDiskFile;

        sprintf(szFullName, "%s\\%s", p_szPath, p_szName);
        ulSize = FIL_fn_ulGetFileSize(szFullName);
        p_stDiskFile = fopen(szFullName, "rb");
        if (p_stDiskFile != NULL) {
            p_stFile = (FIL_tdstFileInConcatFile_ *)HMU_fn_p_vMalloc(sizeof(FIL_tdstFileInConcatFile_),
                                                                     FIL_C_ucMemoryChannel);
            p_stFile->bInMemory = 0;
            p_stFile->ucUnknown01 = 1;
            p_stFile->bCacheToFill = 1;
            p_stFile->p_vHandle = p_stDiskFile;
            p_stFile->ulBeginPos = 0;
            p_stFile->ulCurrentPos = 0;
            p_stFile->ulUnknown14 = 0;
            p_stFile->ulUnknown18 = ulSize;
            p_stFile->ulXorKey = 0;
            p_stFile->ulUnknown20 = 0;
            p_stFile->ulUnknown2c = 0;
            FIL_fn_vAllocConcatCache(p_stFile, ulSize);
        }
    }
    return p_stFile;
}

/* Ouvre « chemin\nom » (« nom » sans chemin) en lecture ; sans nom, p_szPath est l'image en mémoire
 * EN: Opens "path\name" ("name" without path) for reading; without name, p_szPath is the in-memory image */
static void FIL_fn_vOpenPictureFile(FIL_tdstFileFormat_ *p_stFile, char *p_szPath, char *p_szName,
                                    char *szFullName)
{
    if (p_szName == NULL) {
        FIL_fn_vOpenFile(p_stFile, p_szPath, "", 1);
        return;
    }
    if (p_szPath != NULL && p_szPath[0] != 0)
        sprintf(szFullName, "%s\\%s", p_szPath, p_szName);
    else
        sprintf(szFullName, "%s", p_szName);
    FIL_fn_vOpenFile(p_stFile, szFullName, "rb", 0);
}

static void FIL_fn_vClearPicture(FIL_tdstPictureDesc_ *p_stPicture)
{
    p_stPicture->p_ucData = NULL;
    p_stPicture->ucNbLevels = 0;
    p_stPicture->ucBytesPerPixel = 0;
    p_stPicture->ulWidth = 0;
    p_stPicture->ulHeight = 0;
    p_stPicture->ulUnknown10 = 0;
}

/* 0xa25d0 : charge une image GF (en-tête, palette éventuelle, puis chaque composante compressée par répétitions :
 * l'octet marqueur est suivi de la valeur et du nombre) ; image vide si le fichier manque ou si le format est
 * inconnu
 * EN: loads a GF image (header, optional palette, then each component compressed by repetitions: the marker
 * byte is followed by the value and the count); empty image if the file is missing or the format is unknown */
void FIL_fn_vLoadGFFromFileWithoutInvertPicture(char *p_szPath, char *p_szName, FIL_tdstPictureDesc_ *p_stPicture)
{
    FIL_tdstFileFormat_ stFile;
    FIL_tdstGFHeader_ stHeader;
    char szFullName[FIL_C_ulPathSize];
    ubiU8 a3_ucRead[3];                       /* octet lu, valeur répétée, nombre
                                               * EN: byte read, repeated value, count */
    ubiU32 ulSize, ulPalette, ulComponent, ulPixel, k;
    ubiU8 *p_ucData;

    FIL_fn_vOpenPictureFile(&stFile, p_szPath, p_szName, szFullName);
    FIL_fn_vClearPicture(p_stPicture);
    if (stFile.p_vHandle == NULL)
        return;
    FIL_fn_xReadFile(&stHeader, FIL_C_ulGFHeaderSize, 1, &stFile);
    if (stHeader.ulFormat != 1555 && stHeader.ulFormat != 565 && stHeader.ulFormat != 4444 && stHeader.ulFormat != 88
        && stHeader.ulFormat != 888 && stHeader.ulFormat != 8888 && stHeader.ulFormat != 1888) {
        FIL_fn_vCloseFile(&stFile);
        return;
    }
    p_stPicture->ucNbLevels = stHeader.ucNbLevels;
    p_stPicture->ucBytesPerPixel = stHeader.ucBytesPerPixel;
    p_stPicture->ulWidth = stHeader.ulWidth;
    p_stPicture->ulHeight = stHeader.ulHeight;
    p_stPicture->ulUnknown10 = stHeader.ulFormat;
    ulSize = FIL_fn_ulComputeSizeOfData(p_stPicture);
    ulPalette = FIL_fn_ulPaletteSize(p_stPicture->ucBytesPerPixel);
    p_ucData = (ubiU8 *)HMU_fn_p_vMalloc(ulPalette + ulSize * p_stPicture->ucBytesPerPixel, FIL_C_ucMemoryChannel);
    p_stPicture->p_ucData = p_ucData;
    if (p_stPicture->ucBytesPerPixel == 1) {
        FIL_fn_xReadFile(p_ucData, 1, ulPalette, &stFile);
        p_ucData += ulPalette;
    }
    for (ulComponent = 0; ulComponent < stHeader.ucBytesPerPixel; ulComponent++) {
        ulPixel = 0;
        while (ulPixel < ulSize) {
            FIL_fn_xReadFile(&a3_ucRead[0], 1, 1, &stFile);
            if (a3_ucRead[0] == stHeader.ucRepeatMarker) {
                FIL_fn_xReadFile(&a3_ucRead[1], 1, 1, &stFile);
                FIL_fn_xReadFile(&a3_ucRead[2], 1, 1, &stFile);
                for (k = 0; k < a3_ucRead[2]; k++)
                    p_ucData[ulComponent + p_stPicture->ucBytesPerPixel * (ulPixel + k)] = a3_ucRead[1];
                ulPixel += a3_ucRead[2];
            } else {
                p_ucData[ulComponent + p_stPicture->ucBytesPerPixel * ulPixel] = a3_ucRead[0];
                ulPixel++;
            }
        }
    }
    FIL_fn_vCloseFile(&stFile);
}

/* ---- JPEG (lot mec_divers, vague 12) ---- | EN: ---- JPEG (mec_divers batch, wave 12) ---- */

/* setjmp / longjmp : en natif, ceux de l'hôte ; au banc, ceux de la MSL liés dans le fragment sans nom
 * (sub_290030 = __setjmp, sub_2900B0 = longjmp ; tampon de 248 octets : LR, CR, r1, r2, r13-r31, f14-f31, FPSCR).
 * Le retour par longjmp (erreur de la libjpeg) n'est vérifiable qu'en natif.
 * EN: setjmp / longjmp: in the native port, the host's; on the test bench, those of the MSL linked into the
 * unnamed fragment (sub_290030 = __setjmp, sub_2900B0 = longjmp; 248-byte buffer: LR, CR, r1, r2, r13-r31,
 * f14-f31, FPSCR). The longjmp return (libjpeg error) can only be verified in the native port. */
#ifdef R3_NATIVE
#include <setjmp.h>
#else
typedef ubiU32 jmp_buf[62];
__attribute__((returns_twice)) int sub_290030(jmp_buf a_ulEnv);
void sub_2900B0(jmp_buf a_ulEnv, int iValue);
#define setjmp sub_290030
#define longjmp sub_2900B0
#endif

#define FIL_C_lJpegPoolImage 1              /* JPOOL_IMAGE : mémoire libérée avec l'image
                                             * EN: JPOOL_IMAGE: memory freed with the image */
#define FIL_C_ulFormat888 888               /* ulUnknown10 : format des pixels (voir FIL_fn_vLoadGFFromFile…)
                                             * EN: ulUnknown10: pixel format (see FIL_fn_vLoadGFFromFile…) */

/* Gestionnaire d'erreur passé à la libjpeg : sa structure, suivie du point de reprise
 * EN: Error manager passed to libjpeg: its structure, followed by the recovery point */
typedef struct FIL_tdstJpegErrorManager {
    jpeg_error_mgr stPub;                     /* +0x00 */
    jmp_buf a_ulSetJmpBuffer;                 /* +0x84 */
} FIL_tdstJpegErrorManager;

/* 0xa3480 : sortie sur erreur de la libjpeg : reprise au point posé par FIL_fn_vLoadJPGFromFileWithoutInvertPicture
 * EN: libjpeg error exit: resumes at the point set by FIL_fn_vLoadJPGFromFileWithoutInvertPicture */
void FIL_fn_vJpegErrorExit(jpeg_common_struct *p_stInfo)
{
    longjmp(((FIL_tdstJpegErrorManager *)p_stInfo->err)->a_ulSetJmpBuffer, 1);
}

/* Copie d'une ligne : l'original (memcpy en ligne de CodeWarrior) copie 1, 2, 4 ou 8 octets d'un coup, et appelle
 * BlockMoveData pour les autres tailles
 * EN: Copy of a line: the original (CodeWarrior inline memcpy) copies 1, 2, 4 or 8 bytes at once, and calls
 * BlockMoveData for other sizes */
static void FIL_fn_vCopyLine(ubiU8 *p_ucDst, ubiU8 *p_ucSrc, ubiS32 lSize)
{
    switch (lSize) {
    case 1:
        *p_ucDst = *p_ucSrc;
        break;
    case 2:
        *(ubiU16 *)p_ucDst = *(ubiU16 *)p_ucSrc;
        break;
    case 4:
        *(ubiU32 *)p_ucDst = *(ubiU32 *)p_ucSrc;
        break;
    case 8:
        *(unsigned long long *)p_ucDst = *(unsigned long long *)p_ucSrc;
        break;
    default:
        R3_MemMove(p_ucDst, p_ucSrc, lSize);
        break;
    }
}

/* 0xa2fd0 : charge une image JPEG (« chemin\nom », ou en mémoire sans nom) sans la retourner ; rouge et bleu sont
 * inversés. Image vide si le fichier manque, si l'en-tête est illisible ou si la libjpeg a signalé un
 * avertissement. Après une erreur de la libjpeg (reprise par longjmp), le décompresseur n'est pas détruit et les
 * pixels déjà lus sont gardés (sic : la libjpeg conseille jpeg_destroy_decompress dans ce cas).
 * EN: loads a JPEG image ("path\name", or in memory without name) without flipping it; red and blue are swapped.
 * Empty image if the file is missing, if the header is unreadable or if libjpeg reported a warning. After a
 * libjpeg error (recovery by longjmp), the decompressor is not destroyed and the pixels already read are
 * kept (sic: libjpeg advises jpeg_destroy_decompress in this case). */
void FIL_fn_vLoadJPGFromFileWithoutInvertPicture(char *p_szPath, char *p_szName, FIL_tdstPictureDesc_ *p_stPicture)
{
    FIL_tdstFileFormat_ stFile;
    FIL_tdstJpegErrorManager stErr;
    jpeg_decompress_struct stInfo;
    char szFullName[FIL_C_ulPathSize];
    ubiU8 *volatile p_ucData;                 /* relu après un longjmp | EN: reread after a longjmp */
    ubiU8 **p_p_ucBuffer;
    ubiS32 lStride;

    FIL_fn_vOpenPictureFile(&stFile, p_szPath, p_szName, szFullName);
    FIL_fn_vClearPicture(p_stPicture);
    p_ucData = NULL;
    if (stFile.p_vHandle == NULL)
        return;
    stInfo.err = jpeg_std_error(&stErr.stPub);
    stErr.stPub.error_exit = FIL_fn_vJpegErrorExit;
    if (setjmp(stErr.a_ulSetJmpBuffer) == 0) {
        jpeg_CreateDecompress(&stInfo, FIL_C_lJpegLibVersion, sizeof(jpeg_decompress_struct));
        jpeg_stdio_src(&stInfo, &stFile);
        if (jpeg_read_header(&stInfo, 1) != 0) {
            if (stErr.stPub.num_warnings != 0) {
                jpeg_destroy_decompress(&stInfo);
                FIL_fn_vCloseFile(&stFile);
                return;
            }
            jpeg_start_decompress(&stInfo);
            p_stPicture->ucBytesPerPixel = (ubiU8)stInfo.output_components;
            p_stPicture->ulWidth = stInfo.image_width;
            p_stPicture->ulHeight = stInfo.image_height;
            p_stPicture->ulUnknown10 = FIL_C_ulFormat888;
            p_ucData = (ubiU8 *)HMU_fn_p_vMalloc(stInfo.output_components * (stInfo.image_width * stInfo.image_height),
                                                 FIL_C_ucMemoryChannel);
            lStride = (ubiS32)(stInfo.output_width * stInfo.output_components);
            p_p_ucBuffer = stInfo.mem->alloc_sarray((jpeg_common_struct *)&stInfo, FIL_C_lJpegPoolImage,
                                                    (ubiU32)lStride, 1);
            if (p_ucData != NULL && p_p_ucBuffer != NULL) {
                while (stInfo.output_scanline < stInfo.output_height) {
                    jpeg_read_scanlines(&stInfo, p_p_ucBuffer, 1);
                    FIL_fn_vCopyLine(p_ucData + (stInfo.output_scanline - 1) * lStride, p_p_ucBuffer[0], lStride);
                }
            }
        }
        jpeg_destroy_decompress(&stInfo);
    }
    FIL_fn_vCloseFile(&stFile);
    p_stPicture->p_ucData = p_ucData;
    if (p_ucData != NULL)
        FIL_fn_vInvertRedAndBlue(p_stPicture);
}

/* Écrit une répétition : marqueur, octet de la composante, nombre
 * EN: Writes a repetition: marker, component byte, count */
static void FIL_fn_vWriteGFRepeat(ubiU8 *p_ucMarker, ubiU8 *p_ucValue, ubiU8 *p_ucCount, R3_FILE *p_stFile)
{
    fwrite(p_ucMarker, 1, 1, p_stFile);
    fwrite(p_ucValue, 1, 1, p_stFile);
    fwrite(p_ucCount, 1, 1, p_stFile);
}

/* 0xa2970 : enregistre l'image en GF : copie retournée, marqueur de répétition = octet le moins fréquent, chaque
 * composante compressée (répétitions de 256 au plus ; une suite d'au moins 4 octets égaux, ou tout octet égal au
 * marqueur, est écrite en répétition)
 * EN: saves the image as GF: flipped copy, repetition marker = least frequent byte, each component compressed
 * (repetitions of 256 at most; a run of at least 4 equal bytes, or any byte equal to the marker, is written
 * as a repetition) */
void FIL_fn_vSaveGFInFile(char *p_szName, FIL_tdstPictureDesc_ *p_stPicture)
{
    FIL_tdstGFHeader_ stHeader;
    ubiU32 a256_ulHistogram[256];
    ubiU8 ucCount;
    ubiU8 *p_ucSavedData;
    ubiU8 *p_ucData;
    ubiU32 ulSize, ulPalette, ulPixel, ulRun, i;
    ubiS32 lComponent;
    R3_FILE *p_stFile;

    stHeader.ucRepeatMarker = 0;
    stHeader.ulWidth = p_stPicture->ulWidth;
    stHeader.ulHeight = p_stPicture->ulHeight;
    stHeader.ucBytesPerPixel = p_stPicture->ucBytesPerPixel;
    stHeader.ulFormat = p_stPicture->ulUnknown10;
    stHeader.ucNbLevels = p_stPicture->ucNbLevels;
    ulSize = FIL_fn_ulComputeSizeOfData(p_stPicture);
    p_ucSavedData = p_stPicture->p_ucData;
    ulPalette = FIL_fn_ulPaletteSize(p_stPicture->ucBytesPerPixel);
    p_ucData = (ubiU8 *)HMU_fn_p_vMalloc(ulPalette + ulSize * p_stPicture->ucBytesPerPixel, FIL_C_ucMemoryChannel);
    FIL_fn_vCopyBytes(p_ucData, p_stPicture->p_ucData, (ubiS32)(ulPalette + ulSize * p_stPicture->ucBytesPerPixel));
    p_stPicture->p_ucData = p_ucData;
    FIL_fn_vInvertPicture(p_stPicture);

    /* marqueur : l'octet le moins fréquent (le premier en cas d'égalité)
     * EN: marker: the least frequent byte (the first in case of a tie) */
    memset(a256_ulHistogram, 0, sizeof(a256_ulHistogram));
    for (i = ulPalette; i < ulPalette + ulSize * p_stPicture->ucBytesPerPixel; i++)
        a256_ulHistogram[p_ucData[i]]++;
    for (i = 0; i < 256; i++)
        if (a256_ulHistogram[i] < a256_ulHistogram[stHeader.ucRepeatMarker])
            stHeader.ucRepeatMarker = (ubiU8)i;

    FIL_fn_bValidatePath("", p_szName);
    p_stFile = fopen(p_szName, "wb");
    if (p_stFile != NULL) {
        fwrite(&stHeader, FIL_C_ulGFHeaderSize, 1, p_stFile);
        if (p_stPicture->ucBytesPerPixel == 1) {
            fwrite(p_ucData, 1, ulPalette, p_stFile);
            p_ucData += ulPalette;
        }
        for (lComponent = 0; lComponent < p_stPicture->ucBytesPerPixel; lComponent++) {
            ulPixel = 0;
            while (ulPixel < ulSize) {
                ubiU32 ulBpp = p_stPicture->ucBytesPerPixel;
                ubiU8 *p_ucComp = p_ucData + lComponent;
                ubiU8 ucValue = p_ucComp[ulPixel * ulBpp];

                if (stHeader.ucRepeatMarker == ucValue) {
                    /* octet égal au marqueur : toujours écrit en répétition
                     * EN: byte equal to the marker: always written as a repetition */
                    if (ulPixel < ulSize - 1) {
                        ulRun = 1;
                        while (ulRun < 256 && ulPixel + ulRun < ulSize
                               && p_ucComp[ulBpp * (ulPixel + ulRun)] == p_ucComp[ulBpp * (ulPixel + ulRun - 1)])
                            ulRun++;
                        if (ulRun == 256 || ulPixel + ulRun == ulSize)
                            ulRun--;      /* sic : la dernière suite de l'image perd un octet
                                           * EN: sic: the last run of the image loses one byte */
                        ucCount = (ubiU8)ulRun;
                    } else {
                        ucCount = 1;
                    }
                    FIL_fn_vWriteGFRepeat(&stHeader.ucRepeatMarker,
                                          p_ucData + lComponent + ulPixel * p_stPicture->ucBytesPerPixel, &ucCount,
                                          p_stFile);
                    ulPixel += ucCount;
                } else if (ulPixel < ulSize - 4 && ucValue == p_ucComp[(ulPixel + 1) * ulBpp]
                           && ucValue == p_ucComp[(ulPixel + 2) * ulBpp]
                           && ucValue == p_ucComp[(ulPixel + 3) * ulBpp]) {
                    /* au moins 4 octets égaux : répétition | EN: at least 4 equal bytes: repetition */
                    ulRun = 1;
                    while (p_ucComp[ulBpp * (ulPixel + ulRun)] == p_ucComp[ulBpp * (ulPixel + ulRun - 1)]
                           && ulRun < 256 && ulPixel + ulRun < ulSize)
                        ulRun++;
                    if (ulRun == 256)
                        ulRun--;
                    if (ulSize == ulPixel + ulRun)
                        ulRun--;          /* sic, comme plus haut | EN: sic, as above */
                    ucCount = (ubiU8)ulRun;
                    FIL_fn_vWriteGFRepeat(&stHeader.ucRepeatMarker,
                                          p_ucData + lComponent + ulPixel * p_stPicture->ucBytesPerPixel, &ucCount,
                                          p_stFile);
                    ulPixel += ucCount;
                } else {
                    fwrite(p_ucData + (lComponent + ulPixel * ulBpp), 1, 1, p_stFile);
                    ulPixel++;
                }
            }
        }
        fclose(p_stFile);
        if (p_stPicture->ucBytesPerPixel == 1)
            p_ucData -= ulPalette;
    }
    HMU_fn_vFree((void **)&p_ucData, FIL_C_ucMemoryChannel);
    p_stPicture->p_ucData = p_ucSavedData;
}

/* 0xa5120 : charge une image PNG (16 bits ramenés à 8, palette et niveaux de gris développés, gamma de l'écran
 * 2,2) en RVB ou RVBA, rouge et bleu échangés ; image vide si le fichier manque ou n'est pas un PNG
 * EN: loads a PNG image (16 bits reduced to 8, palette and grayscale expanded, screen gamma 2.2) as RGB or RGBA,
 * red and blue swapped; empty image if the file is missing or is not a PNG */
void FIL_fn_vLoadPNGFromFileWithoutInvertPicture(char *p_szPath, char *p_szName, FIL_tdstPictureDesc_ *p_stPicture)
{
    FIL_tdstFileFormat_ stFile;
    char szFullName[FIL_C_ulPathSize];
    ubiU8 a8_ucSignature[FIL_C_lPngSigSize];
    png_struct_def *p_stPng;
    png_info_struct *p_stInfo;
    ubiU32 ulWidth, ulHeight, ulChannels, ulRowBytes, i;
    ubiS32 lBitDepth, lColorType;
    double dGamma;
    ubiU8 **d_p_ucRows;
    ubiU8 *p_ucImage;

    FIL_fn_vOpenPictureFile(&stFile, p_szPath, p_szName, szFullName);
    FIL_fn_vClearPicture(p_stPicture);
    if (stFile.p_vHandle == NULL)
        return;
    p_stPng = png_create_read_struct("1.0.9", NULL, NULL, NULL);
    png_set_read_fn(p_stPng, &stFile, FIL_fn_vPngReadFunction);
    p_stInfo = png_create_info_struct(p_stPng);
    FIL_fn_xReadFile(a8_ucSignature, FIL_C_lPngSigSize, 1, &stFile);
    if (png_check_sig(a8_ucSignature, FIL_C_lPngSigSize) != 0) {
        png_set_sig_bytes(p_stPng, FIL_C_lPngSigSize);
        png_read_info(p_stPng, p_stInfo);
        png_get_IHDR(p_stPng, p_stInfo, &ulWidth, &ulHeight, &lBitDepth, &lColorType, NULL, NULL, NULL);
        if (lBitDepth == 16)
            png_set_strip_16(p_stPng);
        if (lColorType == FIL_C_lPngColorTypePalette || lBitDepth < 8
            || png_get_valid(p_stPng, p_stInfo, FIL_C_ulPngInfoTRNS) != 0)
            png_set_expand(p_stPng);
        if (png_get_gAMA(p_stPng, p_stInfo, &dGamma) != 0)
            png_set_gamma(p_stPng, FIL_C_dPngScreenGamma, dGamma);
        png_read_update_info(p_stPng, p_stInfo);
        png_get_IHDR(p_stPng, p_stInfo, &ulWidth, &ulHeight, &lBitDepth, &lColorType, NULL, NULL, NULL);
        ulRowBytes = png_get_rowbytes(p_stPng, p_stInfo);
        ulChannels = png_get_channels(p_stPng, p_stInfo);
        p_ucImage = (ubiU8 *)HMU_fn_p_vMalloc(ulRowBytes * ulHeight, FIL_C_ucMemoryChannel);
        d_p_ucRows = (ubiU8 **)HMU_fn_p_vMalloc(ulHeight * sizeof(ubiU8 *), FIL_C_ucMemoryChannel);
        for (i = 0; i < ulHeight; i++)
            d_p_ucRows[i] = p_ucImage + i * ulRowBytes;
        png_read_image(p_stPng, d_p_ucRows);
        png_read_end(p_stPng, NULL);
        HMU_fn_vFree((void **)&d_p_ucRows, FIL_C_ucMemoryChannel);
        p_stPicture->p_ucData = p_ucImage;
        p_stPicture->ucBytesPerPixel = (ubiU8)ulChannels;
        p_stPicture->ulWidth = ulWidth;
        p_stPicture->ulHeight = ulHeight;
        if (ulChannels == 3)
            p_stPicture->ulUnknown10 = 888;
        else if (ulChannels == 4)
            p_stPicture->ulUnknown10 = 8888;
        FIL_fn_vInvertRedAndBlue(p_stPicture);
    }
    png_destroy_read_struct(&p_stPng, &p_stInfo, NULL);
    FIL_fn_vCloseFile(&stFile);
}

/* 0xa54c0 : enregistre l'image (3 ou 4 octets par pixel) en PNG ; rouge et bleu échangés le temps de l'écriture
 * EN: saves the image (3 or 4 bytes per pixel) as PNG; red and blue swapped for the duration of the write */
void FIL_fn_vSavePNGInFile(char *p_szName, FIL_tdstPictureDesc_ *p_stPicture)
{
    R3_FILE *p_stFile;
    png_struct_def *p_stPng;
    png_info_struct *p_stInfo;
    ubiU8 *p_ucImage;
    ubiU8 **d_p_ucRows;
    ubiU32 ulRowBytes, i;

    FIL_fn_bValidatePath("", p_szName);
    p_stFile = fopen(p_szName, "wb");
    if (p_stFile == NULL)
        return;
    FIL_fn_vInvertRedAndBlue(p_stPicture);
    p_stPng = png_create_write_struct("1.0.9", NULL, NULL, NULL);
    png_set_write_fn(p_stPng, p_stFile, FIL_fn_vPngWriteFunction, NULL);
    p_stInfo = png_create_info_struct(p_stPng);
    if (p_stPicture->ucBytesPerPixel == 3)
        png_set_IHDR(p_stPng, p_stInfo, p_stPicture->ulWidth, p_stPicture->ulHeight, 8, FIL_C_lPngColorTypeRGB, 0, 0,
                     0);
    else if (p_stPicture->ucBytesPerPixel == 4)
        png_set_IHDR(p_stPng, p_stInfo, p_stPicture->ulWidth, p_stPicture->ulHeight, 8, FIL_C_lPngColorTypeRGBA, 0,
                     0, 0);
    png_write_info(p_stPng, p_stInfo);
    p_ucImage = p_stPicture->p_ucData;
    ulRowBytes = png_get_rowbytes(p_stPng, p_stInfo);
    d_p_ucRows = (ubiU8 **)HMU_fn_p_vMalloc(p_stPicture->ulHeight * sizeof(ubiU8 *), FIL_C_ucMemoryChannel);
    for (i = 0; i < p_stPicture->ulHeight; i++)
        d_p_ucRows[i] = p_ucImage + i * ulRowBytes;
    png_write_image(p_stPng, d_p_ucRows);
    png_write_end(p_stPng, p_stInfo);
    fclose(p_stFile);
    HMU_fn_vFree((void **)&d_p_ucRows, FIL_C_ucMemoryChannel);
    png_destroy_write_struct(&p_stPng, &p_stInfo);
    FIL_fn_vInvertRedAndBlue(p_stPicture);
}

/* ---- Vague 7 : GF dans un fichier concaténé, BMP ---- | EN: ---- Wave 7: GF in a concatenated file, BMP ---- */

extern const ubiS32 *FIL_g_p_lGFHeaderTemplate;
extern const ubiS32 *FIL_g_p_lBMPFileHeaderTemplate;
extern const ubiS32 *FIL_g_p_lBMPInfoHeaderTemplate;
extern ubiU8 FIL_g_bReopeningBigFileTextures;
extern FIL_tdstConcatFile_ *GLI_g_p_stBigFileTextures;

void GLI_fn_vCloseBigFileTextures(void);
void GLI_fn_vOpenBigFileTextures(char *szName);
char *GAM_fn_p_szGetFullPathTexturesCntNameUsed(void);

#define FIL_C_uwBMPType 0x4D42                /* « BM » | EN: "BM" */
#define FIL_C_ulBMPFileHeaderSize 14
#define FIL_C_ulBMPInfoHeaderSize 40
#define FIL_C_ulFormat8 8                     /* ulUnknown10 d'une image à palette
                                               * EN: ulUnknown10 of a paletted image */
#define FIL_C_ulFormat888 888

/* En-têtes d'un BMP, tels qu'ils sont dans le fichier (champs non alignés)
 * EN: Headers of a BMP, as they are in the file (unaligned fields) */
typedef struct __attribute__((packed)) FIL_tdstBMPHeaders_ {
    /* BITMAPFILEHEADER (14 octets) | EN: BITMAPFILEHEADER (14 bytes) */
    ubiU16 uwType;                            /* +0x00 « BM » | EN: +0x00 "BM" */
    ubiU32 ulFileSize;                        /* +0x02 */
    ubiU16 a_uwReserved[2];                   /* +0x06 */
    ubiU32 ulOffBits;                         /* +0x0a */
    /* BITMAPINFOHEADER (40 octets) | EN: BITMAPINFOHEADER (40 bytes) */
    ubiU32 ulInfoSize;                        /* +0x0e */
    ubiU32 ulWidth;                           /* +0x12 */
    ubiU32 ulHeight;                          /* +0x16 */
    ubiU16 uwPlanes;                          /* +0x1a */
    ubiU16 uwBitCount;                        /* +0x1c */
    ubiU32 ulCompression;                     /* +0x1e */
    ubiU32 a_ulOther[5];                      /* +0x22 */
} FIL_tdstBMPHeaders_;
_Static_assert(sizeof(FIL_tdstBMPHeaders_) == FIL_C_ulBMPFileHeaderSize + FIL_C_ulBMPInfoHeaderSize, "BMP");

/* 0xa2240 : charge une image GF depuis un fichier concaténé (composantes de la dernière à la première) ; si elle
 * n'y est pas, rouvre une fois le fichier concaténé des textures et recommence dedans
 * EN: loads a GF image from a concatenated file (components from last to first); if it is not there, reopens the
 * textures concatenated file once and retries in it */
void FIL_fn_vLoadGFFromConcatFileWithoutInvertPicture(FIL_tdstConcatFile_ *p_stConcatFile, char *p_szPath,
                                                      char *p_szName, FIL_tdstPictureDesc_ *p_stPicture)
{
    FIL_tdstFileInConcatFile_ *hFile;
    FIL_tdstGFHeader_ stHeader;
    ubiU8 a3_ucRead[3];                       /* octet lu, valeur répétée, nombre
                                               * EN: byte read, repeated value, count */
    ubiU8 *p_ucData;
    ubiU32 ulSize, ulPalette, ulComponent, ulPixel, k;

    FIL_fn_vClearPicture(p_stPicture);
    hFile = FIL_fn_hOpenFileInConcatFile(p_stConcatFile, p_szPath, p_szName);
    if (hFile != NULL) {
        FIL_fn_lReadFileInConcatFile(&stHeader, FIL_C_ulGFHeaderSize, 1, hFile);
        R3_ByteSwapApplyTemplate(&stHeader, FIL_g_p_lGFHeaderTemplate, 1, 0);
        p_stPicture->ucNbLevels = stHeader.ucNbLevels;
        p_stPicture->ucBytesPerPixel = stHeader.ucBytesPerPixel;
        p_stPicture->ulWidth = stHeader.ulWidth;
        p_stPicture->ulHeight = stHeader.ulHeight;
        p_stPicture->ulUnknown10 = stHeader.ulFormat;
        ulSize = FIL_fn_ulComputeSizeOfData(p_stPicture);
        ulPalette = FIL_fn_ulPaletteSize(p_stPicture->ucBytesPerPixel);
        p_ucData = (ubiU8 *)HMU_fn_p_vMalloc(ulPalette + ulSize * p_stPicture->ucBytesPerPixel, FIL_C_ucMemoryChannel);
        p_stPicture->p_ucData = p_ucData;
        if (p_stPicture->ucBytesPerPixel == 1) {
            FIL_fn_lReadFileInConcatFile(p_ucData, 1, (ubiS32)ulPalette, hFile);
            p_ucData += ulPalette;
        }
        for (ulComponent = stHeader.ucBytesPerPixel; ulComponent-- != 0;) {
            ulPixel = 0;
            while (ulPixel < ulSize) {
                FIL_fn_lReadFileInConcatFile(&a3_ucRead[0], 1, 1, hFile);
                if (a3_ucRead[0] == stHeader.ucRepeatMarker) {
                    FIL_fn_lReadFileInConcatFile(&a3_ucRead[1], 1, 1, hFile);
                    FIL_fn_lReadFileInConcatFile(&a3_ucRead[2], 1, 1, hFile);
                    for (k = 0; k < a3_ucRead[2]; k++)
                        p_ucData[ulComponent + p_stPicture->ucBytesPerPixel * (ulPixel + k)] = a3_ucRead[1];
                    ulPixel += a3_ucRead[2];
                } else {
                    p_ucData[ulComponent + p_stPicture->ucBytesPerPixel * ulPixel] = a3_ucRead[0];
                    ulPixel++;
                }
            }
        }
        FIL_fn_vCloseFileInConcatFile(&hFile);
    } else if (!FIL_g_bReopeningBigFileTextures) {
        FIL_g_bReopeningBigFileTextures = 1;
        GLI_fn_vCloseBigFileTextures();
        GLI_fn_vOpenBigFileTextures(GAM_fn_p_szGetFullPathTexturesCntNameUsed());
        FIL_fn_vLoadGFFromConcatFileWithoutInvertPicture(GLI_g_p_stBigFileTextures, p_szPath, p_szName, p_stPicture);
    }
    FIL_g_bReopeningBigFileTextures = 0;
}

/* 0xa0860 : charge un BMP non compressé à 8 (palette de 1024 octets en tête) ou 24 bits par pixel, lignes dans
 * l'ordre du fichier ; image vide si le fichier manque ou si le format n'est pas pris en charge
 * EN: loads an uncompressed BMP at 8 (1024-byte palette at the head) or 24 bits per pixel, lines in file order;
 * empty image if the file is missing or the format is not supported */
void FIL_fn_vLoadBMPFromFileWithoutInvertPicture(char *p_szPath, char *p_szName, FIL_tdstPictureDesc_ *p_stPicture)
{
    FIL_tdstFileFormat_ stFile;
    FIL_tdstBMPHeaders_ stHeaders;
    char szFullName[FIL_C_ulPathSize];
    ubiU32 ulPalette;
    ubiU8 *p_ucData;

    FIL_fn_vOpenPictureFile(&stFile, p_szPath, p_szName, szFullName);
    FIL_fn_vClearPicture(p_stPicture);
    if (stFile.p_vHandle == NULL)
        return;
    FIL_fn_xReadFile(&stHeaders.uwType, FIL_C_ulBMPFileHeaderSize, 1, &stFile);
    FIL_fn_xReadFile(&stHeaders.ulInfoSize, FIL_C_ulBMPInfoHeaderSize, 1, &stFile);
    R3_ByteSwapApplyTemplate(&stHeaders.uwType, FIL_g_p_lBMPFileHeaderTemplate, 1, 0);
    R3_ByteSwapApplyTemplate(&stHeaders.ulInfoSize, FIL_g_p_lBMPInfoHeaderTemplate, 1, 0);
    if (stHeaders.uwType != FIL_C_uwBMPType || stHeaders.uwPlanes != 1 ||
        (stHeaders.uwBitCount != 24 && stHeaders.uwBitCount != 8) || stHeaders.ulCompression != 0) {
        FIL_fn_vCloseFile(&stFile);
        return;
    }
    p_stPicture->ucBytesPerPixel = (ubiU8)(stHeaders.uwBitCount >> 3);
    p_stPicture->ulWidth = stHeaders.ulWidth;
    p_stPicture->ulHeight = stHeaders.ulHeight;
    if (stHeaders.uwBitCount == 8)
        p_stPicture->ulUnknown10 = FIL_C_ulFormat8;
    else if (stHeaders.uwBitCount == 24)
        p_stPicture->ulUnknown10 = FIL_C_ulFormat888;
    ulPalette = stHeaders.uwBitCount == 8 ? FIL_C_ulPaletteSize : 0;
    p_ucData = (ubiU8 *)HMU_fn_p_vMalloc(ulPalette + p_stPicture->ucBytesPerPixel *
                                                         (p_stPicture->ulWidth * p_stPicture->ulHeight),
                                         FIL_C_ucMemoryChannel);
    p_stPicture->p_ucData = p_ucData;
    FIL_fn_xReadFile(p_ucData, 1,
                     ulPalette + p_stPicture->ulHeight * (p_stPicture->ucBytesPerPixel * p_stPicture->ulWidth),
                     &stFile);
    FIL_fn_vCloseFile(&stFile);
}

/* ---- Vague 11 : écriture d'un BMP, recherche de fichiers ---- | EN: ---- Wave 11: writing a BMP, file search ---- */

#define FIL_C_ulMacTypeUnknown 0x3f3f3f3fu      /* « ???? » : type et créateur Mac des fichiers créés
                                                 * EN: "????": Mac type and creator of the created files */
#define FIL_C_ulBMPHeadersSize (FIL_C_ulBMPFileHeaderSize + FIL_C_ulBMPInfoHeaderSize)

/* 0xa0b90 : écrit l'image en BMP non compressé (lignes de la dernière à la première) ; les composantes 0 et 2 de
 * chaque pixel sont échangées dans l'image elle-même avant d'être écrites (sic : l'image de l'appelant reste
 * inversée) ; le type et le créateur Mac du fichier sont « ???? » le temps de sa création
 * EN: writes the image as an uncompressed BMP (lines from last to first); components 0 and 2 of each pixel are
 * swapped in the image itself before being written (sic: the caller's image stays swapped); the Mac type and
 * creator of the file are "????" for the duration of its creation */
void FIL_fn_vSaveBMPInFile(char *szFileName, FIL_tdstPictureDesc_ *p_stPicture)
{
    FIL_tdstBMPHeaders_ stHeaders;
    ubiU32 ulWidth = p_stPicture->ulWidth;
    ubiU32 ulHeight = p_stPicture->ulHeight;
    ubiU32 ulImageSize = ulWidth * (p_stPicture->ucBytesPerPixel * ulHeight);
    ubiU8 *p_ucData;
    ubiU8 *p_ucPixel;
    ubiU8 ucFirst;
    ubiU32 ulSavedCreator, ulSavedType;
    R3_FILE *p_stFile;
    ubiS32 lLine, lColumn;

    stHeaders.uwType = FIL_C_uwBMPType;
    stHeaders.uwBitCount = (ubiU16)(p_stPicture->ucBytesPerPixel << 3);
    stHeaders.a_uwReserved[0] = 0;
    stHeaders.a_uwReserved[1] = 0;
    stHeaders.ulOffBits = FIL_C_ulBMPHeadersSize;
    stHeaders.ulInfoSize = FIL_C_ulBMPInfoHeaderSize;
    stHeaders.ulWidth = ulWidth;
    stHeaders.ulHeight = ulHeight;
    stHeaders.uwPlanes = 1;
    stHeaders.ulCompression = 0;
    stHeaders.ulFileSize = ulImageSize + FIL_C_ulBMPHeadersSize;
    stHeaders.a_ulOther[0] = ulImageSize;      /* biSizeImage */
    stHeaders.a_ulOther[1] = 0;
    stHeaders.a_ulOther[2] = 0;
    stHeaders.a_ulOther[3] = 0;
    stHeaders.a_ulOther[4] = 0;
    R3_ByteSwapApplyTemplate(&stHeaders.uwType, FIL_g_p_lBMPFileHeaderTemplate, 1, 0);
    R3_ByteSwapApplyTemplate(&stHeaders.ulInfoSize, FIL_g_p_lBMPInfoHeaderTemplate, 1, 0);
    p_ucData = p_stPicture->p_ucData;
    FIL_fn_bValidatePath("", szFileName);
    ulSavedCreator = *R3_g_p_ulFileCreator;
    ulSavedType = *R3_g_p_ulFileType;
    *R3_g_p_ulFileCreator = FIL_C_ulMacTypeUnknown;
    *R3_g_p_ulFileType = FIL_C_ulMacTypeUnknown;
    p_stFile = fopen(szFileName, "wb");
    if (p_stFile != NULL) {
        fwrite(&stHeaders.uwType, FIL_C_ulBMPFileHeaderSize, 1, p_stFile);
        fwrite(&stHeaders.ulInfoSize, FIL_C_ulBMPInfoHeaderSize, 1, p_stFile);
        for (lLine = (ubiS32)p_stPicture->ulHeight - 1; lLine >= 0; lLine--) {
            for (lColumn = 0; lColumn < (ubiS32)p_stPicture->ulWidth; lColumn++) {
                p_ucPixel = p_ucData + p_stPicture->ucBytesPerPixel *
                                           (lColumn + lLine * (ubiS32)p_stPicture->ulWidth);
                ucFirst = p_ucPixel[2];
                p_ucPixel[2] = p_ucPixel[0];
                p_ucPixel[0] = ucFirst;
                fwrite(p_ucPixel, 1, p_stPicture->ucBytesPerPixel, p_stFile);
            }
        }
        fclose(p_stFile);
    }
    *R3_g_p_ulFileCreator = ulSavedCreator;
    *R3_g_p_ulFileType = ulSavedType;
}

/* 0xa5c80 : ajoute à la liste les fichiers qui correspondent au motif et ont les attributs ulFlags
 * EN: adds to the list the files that match the pattern and have the ulFlags attributes */
void FIL_fn_vSearchInFile(FIL_tdstFileNameList_ *p_stList, char *p_szPattern, ubiU32 ulFlags)
{
    _finddata_t stFound;
    ubiS32 lHandle = R3_FindFirst(p_szPattern, &stFound);

    if (lHandle == -1)
        return;
    do {
        FIL_TryToInsertFileNameInList(p_stList, "", &stFound, ulFlags);
    } while (R3_FindNext(lHandle, &stFound) != -1);
    R3_FindClose(lHandle);
}

#define FIL_C_ulErrConcatPathsChecksum 4      /* somme de contrôle des chemins fausse (supposé)
                                               * EN: wrong path checksum (assumed) */
#define FIL_C_uwErmCallerFil 6

#ifndef R3_NATIVE
R3_FILE *fn_p_stExtendedFopenForCNTinAVI(char *szName, ubiS32 *p_lOffset);
#else
R3_FILE *fn_p_stExtendedFopenForCNTinAVI(char *szName, long *p_lOffset);   /* src/aviaux : long, 8 octets en natif
                                                                            * EN: src/aviaux: long, 8 bytes in the native port */
#endif

/* Nom lu dans le fichier concaténé : longueur, puis octets (terminés ici par un zéro)
 * EN: Name read from the concatenated file: length, then bytes (terminated here by a zero) */
static ubiU32 FIL_fn_ulReadConcatName(char *szBuffer, R3_FILE *p_stFile)
{
    ubiU32 ulLength;

    R3_ByteSwapFread(&ulLength, 4, 1, p_stFile);
    fread(szBuffer, 1, ulLength, p_stFile);
    szBuffer[ulLength] = 0;
    return ulLength;
}

/* Copie allouée d'une chaîne | EN: Allocated copy of a string */
static char *FIL_fn_szDuplicate(char *szString)
{
    char *szCopy = HMU_fn_p_vMalloc((ubiU32)(strlen(szString) + 1), FIL_C_ucMemoryChannel);

    strcpy(szCopy, szString);
    return szCopy;
}

/* 0xa17a0 : ouvre un fichier concaténé (.cnt, éventuellement dans un AVI) et lit sa table : chemins (chiffrés par
 * un octet et contrôlés par une somme), puis fichiers (chemin, nom, clé, somme, position, taille) ; NULL si le
 * fichier ne s'ouvre pas
 * EN: opens a concatenated file (.cnt, possibly inside an AVI) and reads its table: paths (encrypted with one
 * byte and checked by a checksum), then files (path, name, key, checksum, position, size); NULL if the file
 * does not open */
FIL_tdstConcatFile_ *FIL_fn_vOpenConcatFile(char *szName)
{
#ifndef R3_NATIVE
    ubiS32 lOffset = 0;
#else
    long lOffset = 0;                          /* rempli par fn_p_stExtendedFopenForCNTinAVI (long *)
                                                * EN: filled by fn_p_stExtendedFopenForCNTinAVI (long *) */
#endif
    R3_FILE *p_stFile = fn_p_stExtendedFopenForCNTinAVI(szName, &lOffset);
    FIL_tdstConcatFile_ *p_stConcat;
    ubiU32 ulNbPaths, ulNbEntries, ulLength, ulI, ulK;
    char szBuffer[1024];
    char *p_cChar;
    ubiU8 ucChecksum = 0;

    if (p_stFile == NULL)
        return NULL;
    R3_ByteSwapFread(&ulNbPaths, 4, 1, p_stFile);
    R3_ByteSwapFread(&ulNbEntries, 4, 1, p_stFile);
    p_stConcat = HMU_fn_p_vMalloc(sizeof(FIL_tdstConcatFile_), FIL_C_ucMemoryChannel);
    p_stConcat->ulNbPaths = ulNbPaths;
    p_stConcat->ulNbEntries = ulNbEntries;
    p_stConcat->d_szPaths = ulNbPaths != 0 ? HMU_fn_p_vMalloc(ulNbPaths * sizeof(char *), FIL_C_ucMemoryChannel)
                                           : NULL;
    p_stConcat->d_stEntries = HMU_fn_p_vMalloc(ulNbEntries * sizeof(FIL_tdstConcatFileEntry_), FIL_C_ucMemoryChannel);
    fread(&p_stConcat->bXorEncoded, 1, 1, p_stFile);
    fread(&p_stConcat->bChecksum, 1, 1, p_stFile);
    p_stConcat->p_stFile = p_stFile;
    fread(&p_stConcat->ucXorKey, 1, 1, p_stFile);

    for (ulI = 0; ulI < p_stConcat->ulNbPaths; ulI++) {
        ulLength = FIL_fn_ulReadConcatName(szBuffer, p_stFile);
        if (p_stConcat->bXorEncoded || p_stConcat->bChecksum) {
            for (ulK = ulLength, p_cChar = szBuffer; ulK != 0; ulK--, p_cChar++) {
                if (p_stConcat->bXorEncoded)
                    *p_cChar ^= p_stConcat->ucXorKey;
                if (p_stConcat->bChecksum)
                    ucChecksum = (ubiU8)(ucChecksum + (ubiU8)*p_cChar);
            }
        }
        if (ulI < p_stConcat->ulNbPaths)      /* toujours vrai | EN: always true */
            p_stConcat->d_szPaths[ulI] = FIL_fn_szDuplicate(szBuffer);
    }
    fread(&p_stConcat->ucChecksum, 1, 1, p_stFile);
    if (p_stConcat->ucChecksum != ucChecksum) {
        Erm_fn_ClearLastError(0);
        Erm_fn_v_UpdateLastError(FIL_C_uwErmCallerFil, FIL_g_ucModuleId, 0, FIL_C_ulErrConcatPathsChecksum, -1, 255,
                                 255, szName);
    }

    for (ulI = 0; ulI < p_stConcat->ulNbEntries; ulI++) {
        R3_ByteSwapFread(&p_stConcat->d_stEntries[ulI].lPathIndex, 4, 1, p_stFile);
        ulLength = FIL_fn_ulReadConcatName(szBuffer, p_stFile);
        if (p_stConcat->bXorEncoded)
            for (ulK = 0; ulK < ulLength; ulK++)
                szBuffer[ulK] ^= p_stConcat->ucXorKey;
        if (ulI < p_stConcat->ulNbEntries)    /* toujours vrai | EN: always true */
            p_stConcat->d_stEntries[ulI].szName = FIL_fn_szDuplicate(szBuffer);
        /* la clé est lue telle quelle (sans retournement des octets), le reste retourné
         * EN: the key is read as is (without byte swapping), the rest swapped */
        fread(&p_stConcat->d_stEntries[ulI].ulXorKey, 4, 1, p_stFile);
        R3_ByteSwapFread(&p_stConcat->d_stEntries[ulI].ulChecksum, 4, 1, p_stFile);
        R3_ByteSwapFread(&p_stConcat->d_stEntries[ulI].ulBeginPos, 4, 1, p_stFile);
        R3_ByteSwapFread(&p_stConcat->d_stEntries[ulI].ulSize, 4, 1, p_stFile);
        p_stConcat->d_stEntries[ulI].ulBeginPos += lOffset;
    }
    return p_stConcat;
}

/* ---- Vague 7 : TGA ---- | EN: ---- Wave 7: TGA ---- */

extern const ubiS32 *FIL_g_p_lTGAHeaderTemplate;

#define FIL_C_ulTGAHeaderSize 18
#define FIL_C_ucTGAColorMapped 1
#define FIL_C_ucTGATrueColor 2
#define FIL_C_ucTGAGrey 3
#define FIL_C_ucTGATrueColorRLE 10
#define FIL_C_ucTGARLEPacket 0x80
#define FIL_C_ulFormat8888 8888
#define FIL_C_ulErrTGAPalette 9               /* palette non prise en charge (supposé)
                                               * EN: unsupported palette (assumed) */

/* En-tête d'un TGA, tel qu'il est dans le fichier (18 octets, champs non alignés)
 * EN: Header of a TGA, as it is in the file (18 bytes, unaligned fields) */
typedef struct __attribute__((packed)) FIL_tdstTGAHeader_ {
    ubiU8 ucIdLength;                         /* +0x00 */
    ubiU8 ucColorMapType;                     /* +0x01 */
    ubiU8 ucImageType;                        /* +0x02 */
    ubiU16 uwColorMapFirst;                   /* +0x03 */
    ubiU16 uwColorMapLength;                  /* +0x05 */
    ubiU8 ucColorMapEntrySize;                /* +0x07 bits par entrée | EN: +0x07 bits per entry */
    ubiU16 uwXOrigin;                         /* +0x08 */
    ubiU16 uwYOrigin;                         /* +0x0a */
    ubiU16 uwWidth;                           /* +0x0c */
    ubiU16 uwHeight;                          /* +0x0e */
    ubiU8 ucBitsPerPixel;                     /* +0x10 */
    ubiU8 ucDescriptor;                       /* +0x11 */
} FIL_tdstTGAHeader_;
_Static_assert(sizeof(FIL_tdstTGAHeader_) == FIL_C_ulTGAHeaderSize, "TGA");

/* 0xa67d0 : charge un TGA (palette 8 bits sur 24, couleurs vraies 24 ou 32 bits, gris, couleurs vraies
 * compressées par répétitions), lignes dans l'ordre du fichier, rouge et bleu échangés
 * EN: loads a TGA (8-bit palette over 24, true color 24 or 32 bits, grayscale, run-length compressed true
 * color), lines in file order, red and blue swapped */
void FIL_fn_vLoadTGAFromFileWithoutInvertPicture(char *p_szPath, char *p_szName, FIL_tdstPictureDesc_ *p_stPicture)
{
    FIL_tdstFileFormat_ stFile;
    FIL_tdstTGAHeader_ stHeader;
    char szFullName[FIL_C_ulPathSize];
    ubiU8 *p_ucData = NULL;
    ubiU8 *p_ucColorMap;
    ubiU8 *p_ucPixel;
    ubiU8 a8_ucPixel[8];                      /* pixel lu (4 octets au plus pour un TGA)
                                               * EN: pixel read (4 bytes at most for a TGA) */
    ubiU8 ucPacket;
    ubiU8 ucTemp;
    ubiU32 ulI, ulJ, ulPixel, ulK;
    ubiU8 ucBits, ucDescriptor;

    FIL_fn_vOpenPictureFile(&stFile, p_szPath, p_szName, szFullName);
    FIL_fn_vClearPicture(p_stPicture);
    if (stFile.p_vHandle == NULL)
        return;
    FIL_fn_xReadFile(&stHeader, FIL_C_ulTGAHeaderSize, 1, &stFile);
    R3_ByteSwapApplyTemplate(&stHeader, FIL_g_p_lTGAHeaderTemplate, 1, 0);
    ucBits = stHeader.ucBitsPerPixel;
    ucDescriptor = stHeader.ucDescriptor;
    /* sic : en cas de format refusé, le fichier n'est pas refermé
     * EN: sic: if the format is rejected, the file is not closed */
    if (!((ucBits == 24 && ucDescriptor == 0) || (ucBits == 32 && (ucDescriptor == 0 || ucDescriptor == 8)) ||
          (ucBits == 8 && (ucDescriptor == 0 || ucDescriptor == 8))))
        return;
    if (stHeader.ucImageType != FIL_C_ucTGAColorMapped && stHeader.ucImageType != FIL_C_ucTGATrueColor &&
        stHeader.ucImageType != FIL_C_ucTGAGrey && stHeader.ucImageType != FIL_C_ucTGATrueColorRLE)
        return;
    p_stPicture->ucBytesPerPixel = (ubiU8)((ucBits >> 3) & 0x1f);
    p_stPicture->ulWidth = stHeader.uwWidth;
    p_stPicture->ulHeight = stHeader.uwHeight;
    if (stHeader.ucBitsPerPixel == 8)
        p_stPicture->ulUnknown10 = FIL_C_ulFormat8;
    else if (stHeader.ucBitsPerPixel == 24)
        p_stPicture->ulUnknown10 = FIL_C_ulFormat888;
    else if (stHeader.ucBitsPerPixel == 32)
        p_stPicture->ulUnknown10 = FIL_C_ulFormat8888;

    if (stHeader.ucImageType == FIL_C_ucTGAColorMapped) {
        if (stHeader.ucBitsPerPixel != 8 || stHeader.ucColorMapEntrySize != 24) {
            /* sic : pour une image en mémoire, le nom passé au message n'a jamais été écrit
             * EN: sic: for an in-memory image, the name passed to the message was never written */
            Erm_fn_v_UpdateLastError(FIL_C_uwErmCallerFil, FIL_g_ucModuleId, 0, FIL_C_ulErrTGAPalette, -1,
                                     FIL_g_ucState275150, 0, szFullName);
            Erm_fn_ClearLastError(0);
            FIL_fn_vClearPicture(p_stPicture);
            p_ucData = NULL;
        } else {
            /* palette développée en RVB0 (1024 octets) devant les index
             * EN: palette expanded to RGB0 (1024 bytes) in front of the indices */
            p_ucData = HMU_fn_p_vMalloc(stHeader.uwColorMapLength * 4 +
                                            p_stPicture->ucBytesPerPixel * (p_stPicture->ulWidth * p_stPicture->ulHeight),
                                        FIL_C_ucMemoryChannel);
            FIL_fn_vSeekSet(&stFile, stHeader.ucIdLength + FIL_C_ulTGAHeaderSize);
            p_ucColorMap = HMU_fn_p_vMalloc((ubiU32)((ubiS32)(stHeader.uwColorMapLength * stHeader.ucColorMapEntrySize) / 8),
                                            FIL_C_ucMemoryChannel);
            FIL_fn_xReadFile(p_ucColorMap, stHeader.ucColorMapEntrySize >> 3, stHeader.uwColorMapLength, &stFile);
            for (ulI = 0, ulJ = 0; ulI < stHeader.uwColorMapLength; ulI++, ulJ += 4) {
                p_ucData[ulJ] = p_ucColorMap[(ulI * stHeader.ucColorMapEntrySize) >> 3];
                p_ucData[ulJ + 1] = p_ucColorMap[((ulI * stHeader.ucColorMapEntrySize) >> 3) + 1];
                p_ucData[ulJ + 2] = p_ucColorMap[((ulI * stHeader.ucColorMapEntrySize) >> 3) + 2];
                p_ucData[ulJ + 3] = 0;
            }
            FIL_fn_xReadFile(p_ucData + stHeader.uwColorMapLength * 4, p_stPicture->ucBytesPerPixel,
                             p_stPicture->ulWidth * p_stPicture->ulHeight, &stFile);
            HMU_fn_vFree((void **)&p_ucColorMap, FIL_C_ucMemoryChannel);
        }
    } else if (stHeader.ucImageType == FIL_C_ucTGATrueColor) {
        p_ucData = HMU_fn_p_vMalloc(p_stPicture->ucBytesPerPixel * (p_stPicture->ulWidth * p_stPicture->ulHeight),
                                    FIL_C_ucMemoryChannel);
        /* sic : la longueur de la palette est comptée en entrées et non en octets (sans effet sans palette)
         * EN: sic: the palette length is counted in entries and not in bytes (no effect without a palette) */
        FIL_fn_vSeekSet(&stFile, stHeader.ucIdLength + stHeader.uwColorMapLength + FIL_C_ulTGAHeaderSize);
        FIL_fn_xReadFile(p_ucData, p_stPicture->ucBytesPerPixel, p_stPicture->ulWidth * p_stPicture->ulHeight,
                         &stFile);
        if (p_stPicture->ulUnknown10 == FIL_C_ulFormat8888) {
            /* BGRA → ARGB : octets de chaque pixel retournés | EN: BGRA → ARGB: bytes of each pixel reversed */
            for (ulI = 0, p_ucPixel = p_ucData; ulI < p_stPicture->ulWidth * p_stPicture->ulHeight;
                 ulI++, p_ucPixel += 4) {
                ucTemp = p_ucPixel[0];
                p_ucPixel[0] = p_ucPixel[3];
                p_ucPixel[3] = ucTemp;
                ucTemp = p_ucPixel[1];
                p_ucPixel[1] = p_ucPixel[2];
                p_ucPixel[2] = ucTemp;
            }
        } else if (p_stPicture->ulUnknown10 == FIL_C_ulFormat888) {
            for (ulI = 0; ulI < p_stPicture->ulWidth * p_stPicture->ulHeight * 3; ulI += 3) {
                ucTemp = p_ucData[ulI];
                p_ucData[ulI] = p_ucData[ulI + 2];
                p_ucData[ulI + 2] = ucTemp;
            }
        }
    } else if (stHeader.ucImageType == FIL_C_ucTGAGrey) {
        /* niveaux de gris développés sur 3 octets | EN: grayscale expanded to 3 bytes */
        p_stPicture->ucBytesPerPixel = 3;
        p_ucData = HMU_fn_p_vMalloc(3 * (p_stPicture->ulWidth * p_stPicture->ulHeight), FIL_C_ucMemoryChannel);
        FIL_fn_vSeekSet(&stFile, stHeader.ucIdLength + stHeader.uwColorMapLength + FIL_C_ulTGAHeaderSize);
        for (ulI = 0; ulI < p_stPicture->ulWidth * p_stPicture->ulHeight; ulI++) {
            FIL_fn_xReadFile(&ucPacket, 1, 1, &stFile);
            memset(p_ucData + ulI * p_stPicture->ucBytesPerPixel, ucPacket, p_stPicture->ucBytesPerPixel);
        }
    } else if (stHeader.ucImageType == FIL_C_ucTGATrueColorRLE) {
        p_ucData = HMU_fn_p_vMalloc(p_stPicture->ucBytesPerPixel * (p_stPicture->ulWidth * p_stPicture->ulHeight),
                                    FIL_C_ucMemoryChannel);
        FIL_fn_vSeekSet(&stFile, stHeader.ucIdLength + stHeader.uwColorMapLength + FIL_C_ulTGAHeaderSize);
        ulPixel = 0;
        while (ulPixel < p_stPicture->ulWidth * p_stPicture->ulHeight) {
            FIL_fn_xReadFile(&ucPacket, 1, 1, &stFile);
            if (ucPacket & FIL_C_ucTGARLEPacket) {
                /* répétition : un pixel, (n & 0x7f) + 1 fois | EN: repetition: one pixel, (n & 0x7f) + 1 times */
                ucPacket = (ubiU8)((ucPacket & 0x7f) + 1);
                FIL_fn_xReadFile(a8_ucPixel, 1, p_stPicture->ucBytesPerPixel, &stFile);
                for (ulK = 0; ulK < ucPacket; ulK++, ulPixel++)
                    FIL_fn_vCopyBlock(p_ucData + ulPixel * p_stPicture->ucBytesPerPixel, a8_ucPixel,
                                      p_stPicture->ucBytesPerPixel);
            } else {
                /* suite de (n & 0x7f) + 1 pixels | EN: run of (n & 0x7f) + 1 pixels */
                ucPacket = (ubiU8)((ucPacket & 0x7f) + 1);
                for (ulK = 0; ulK < ucPacket; ulK++, ulPixel++) {
                    FIL_fn_xReadFile(a8_ucPixel, 1, p_stPicture->ucBytesPerPixel, &stFile);
                    FIL_fn_vCopyBlock(p_ucData + ulPixel * p_stPicture->ucBytesPerPixel, a8_ucPixel,
                                      p_stPicture->ucBytesPerPixel);
                }
            }
        }
    }
    FIL_fn_vCloseFile(&stFile);
    p_stPicture->p_ucData = p_ucData;
}

/* ---- Vague 11 : réduction de moitié d'une image (niveaux de réduction des textures) ----
 * EN: ---- Wave 11: halving an image (mipmap levels of textures) ---- */

#define FIL_C_ulFormat8888 8888
#define FIL_C_ulFormat565 565
#define FIL_C_ulFormat4444 4444
#define FIL_C_ulFormat1555 1555
#define FIL_C_ulMode1555 1555                 /* ulMode : alpha d'un bit (pixel 8888 opaque ou transparent)
                                               * EN: ulMode: 1-bit alpha (8888 pixel opaque or transparent) */
#define FIL_C_ulMask888 0x00fefefeu           /* bits conservés avant la moitié : couleurs d'un pixel 8888
                                               * EN: bits kept before halving: colors of an 8888 pixel */
#define FIL_C_ulMask8888 0xfefefefeu          /* ... couleurs et alpha | EN: ... colors and alpha */
#define FIL_C_ulAlphaOpaque 0xff000000u
#define FIL_C_uwMask565 0xf7de
#define FIL_C_uwMask4444 0xeeee
#define FIL_C_uwMask1555 0x7bde
#define FIL_C_uwAlpha1555 0x8000

/* Moyenne de deux pixels 8888 : les quatre composantes ; en mode FIL_C_ulMode1555 (alpha d'un bit), les couleurs,
 * et un alpha opaque seulement si les deux pixels le sont (transparent sinon)
 * EN: Average of two 8888 pixels: the four components; in mode FIL_C_ulMode1555 (1-bit alpha), the colors, and
 * an opaque alpha only if both pixels are (transparent otherwise) */
static ubiU32 FIL_fn_ulAverage8888(ubiU32 ulA, ubiU32 ulB, ubiU32 ulMode)
{
    ubiU32 ulAlpha;

    if (ulMode != FIL_C_ulMode1555)
        return ((ulA & FIL_C_ulMask8888) >> 1) + ((ulB & FIL_C_ulMask8888) >> 1);
    ulAlpha = ((ulA & FIL_C_ulAlphaOpaque) == FIL_C_ulAlphaOpaque && (ulB & FIL_C_ulAlphaOpaque) == FIL_C_ulAlphaOpaque)
                  ? FIL_C_ulAlphaOpaque : 0;
    return (((ulA & FIL_C_ulMask888) >> 1) + ((ulB & FIL_C_ulMask888) >> 1)) | ulAlpha;
}

/* Moyenne de deux pixels de 16 bits (565 ou 4444 : uwMask garde les bits de chaque canal sauf le plus faible)
 * EN: Average of two 16-bit pixels (565 or 4444: uwMask keeps the bits of each channel except the lowest) */
static ubiU16 FIL_fn_uwAverage16(ubiU16 uwA, ubiU16 uwB, ubiU16 uwMask)
{
    return (ubiU16)(((uwA & uwMask) >> 1) + ((uwB & uwMask) >> 1));
}

/* Moyenne de deux pixels 1555 : couleurs moyennées, alpha seulement si les deux pixels l'ont
 * EN: Average of two 1555 pixels: colors averaged, alpha only if both pixels have it */
static ubiU16 FIL_fn_uwAverage1555(ubiU16 uwA, ubiU16 uwB)
{
    return (ubiU16)((((uwA & FIL_C_uwMask1555) >> 1) + ((uwB & FIL_C_uwMask1555) >> 1)) |
                    (uwA & uwB & FIL_C_uwAlpha1555));
}

/* Moyenne de deux composantes de 8 bits. L'original passe par un accumulateur générique (entier ou réel) : somme
 * entière, multipliée par 0,5 en flottant puis tronquée ; même résultat que la division entière par 2.
 * EN: Average of two 8-bit components. The original goes through a generic accumulator (integer or float):
 * integer sum, multiplied by 0.5 in floating point then truncated; same result as integer division by 2. */
static ubiU8 FIL_fn_ucAverage8(ubiU8 ucA, ubiU8 ucB)
{
    return (ubiU8)(((ubiU32)ucA + ucB) >> 1);
}

/* Image d'une seule ligne ou colonne : copie conforme | EN: Image of a single line or column: exact copy */
static void FIL_fn_vCopyPicture(FIL_tdstPictureDesc_ *p_stDst, FIL_tdstPictureDesc_ *p_stSrc)
{
    p_stDst->ucBytesPerPixel = p_stSrc->ucBytesPerPixel;
    p_stDst->ulUnknown10 = p_stSrc->ulUnknown10;
    p_stDst->ulHeight = p_stSrc->ulHeight;
    p_stDst->ulWidth = p_stSrc->ulWidth;
    p_stDst->p_ucData = HMU_fn_p_vMalloc(p_stSrc->ucBytesPerPixel * (p_stSrc->ulWidth * p_stSrc->ulHeight),
                                         FIL_C_ucMemoryChannel);
    FIL_fn_vCopyBlock(p_stDst->p_ucData, p_stSrc->p_ucData,
                      (ubiS32)(p_stSrc->ucBytesPerPixel * (p_stSrc->ulHeight * p_stSrc->ulWidth)));
}

/* 0xa3660 : image de hauteur moitié (moyenne de chaque paire de lignes) dans une nouvelle image p_stDst ; formats
 * 888, 8888, 565, 4444 et 1555 (autres : pixels non remplis) ; une image d'une ligne est copiée
 * EN: half-height image (average of each pair of lines) into a new image p_stDst; formats 888, 8888, 565, 4444
 * and 1555 (others: pixels not filled); a one-line image is copied */
void FIL_vDivideBitmapBy2InY(FIL_tdstPictureDesc_ *p_stDst, FIL_tdstPictureDesc_ *p_stSrc, ubiU32 ulMode)
{
    ubiU32 ulHeight = p_stSrc->ulHeight;
    ubiS32 lWidth = (ubiS32)p_stSrc->ulWidth;
    ubiS32 lNbLines = (ubiS32)(ulHeight >> 1);
    ubiU8 *p_ucSrc;
    ubiU8 *p_ucDst;
    ubiU32 ulFormat;
    ubiS32 lLine, lColumn;

    if (ulHeight <= 1) {
        FIL_fn_vCopyPicture(p_stDst, p_stSrc);
        return;
    }
    p_stDst->ucBytesPerPixel = p_stSrc->ucBytesPerPixel;
    p_stDst->ulUnknown10 = p_stSrc->ulUnknown10;
    p_stDst->ulHeight = p_stSrc->ulHeight >> 1;
    p_stDst->ulWidth = p_stSrc->ulWidth;
    p_stDst->p_ucData = HMU_fn_p_vMalloc(p_stSrc->ucBytesPerPixel * (p_stSrc->ulWidth * (p_stSrc->ulHeight >> 1)),
                                         FIL_C_ucMemoryChannel);
    p_ucDst = p_stDst->p_ucData;
    p_ucSrc = p_stSrc->p_ucData;
    ulFormat = p_stSrc->ulUnknown10;
    /* chaque pixel est moyenné avec celui de la ligne suivante (largeur relue), puis la ligne suivante est sautée
     * EN: each pixel is averaged with that of the next line (width reread), then the next line is skipped */
    if (ulFormat == FIL_C_ulFormat888) {
        for (lLine = 0; lLine < lNbLines; lLine++) {
            for (lColumn = 0; lColumn < lWidth; lColumn++) {
                ubiU8 *p_ucBelow = p_ucSrc + p_stSrc->ulWidth * 3;

                p_ucDst[0] = FIL_fn_ucAverage8(p_ucSrc[0], p_ucBelow[0]);
                p_ucDst[1] = FIL_fn_ucAverage8(p_ucSrc[1], p_ucBelow[1]);
                p_ucDst[2] = FIL_fn_ucAverage8(p_ucSrc[2], p_ucBelow[2]);
                p_ucSrc += 3;
                p_ucDst += 3;
            }
            p_ucSrc += p_stSrc->ulWidth * 3;
        }
    } else if (ulFormat == FIL_C_ulFormat8888) {
        for (lLine = 0; lLine < lNbLines; lLine++) {
            for (lColumn = 0; lColumn < lWidth; lColumn++) {
                *(ubiU32 *)p_ucDst = FIL_fn_ulAverage8888(*(ubiU32 *)p_ucSrc,
                                                          ((ubiU32 *)p_ucSrc)[p_stSrc->ulWidth], ulMode);
                p_ucDst += 4;
                p_ucSrc += 4;
            }
            p_ucSrc += p_stSrc->ulWidth * 4;
        }
    } else if (ulFormat == FIL_C_ulFormat565 || ulFormat == FIL_C_ulFormat4444 || ulFormat == FIL_C_ulFormat1555) {
        for (lLine = 0; lLine < lNbLines; lLine++) {
            for (lColumn = 0; lColumn < lWidth; lColumn++) {
                ubiU16 uwA = *(ubiU16 *)p_ucSrc;
                ubiU16 uwB = ((ubiU16 *)p_ucSrc)[p_stSrc->ulWidth];

                if (ulFormat == FIL_C_ulFormat565)
                    *(ubiU16 *)p_ucDst = FIL_fn_uwAverage16(uwA, uwB, FIL_C_uwMask565);
                else if (ulFormat == FIL_C_ulFormat4444)
                    *(ubiU16 *)p_ucDst = FIL_fn_uwAverage16(uwA, uwB, FIL_C_uwMask4444);
                else
                    *(ubiU16 *)p_ucDst = FIL_fn_uwAverage1555(uwA, uwB);
                p_ucDst += 2;
                p_ucSrc += 2;
            }
            p_ucSrc += p_stSrc->ulWidth * 2;
        }
    }
}

/* 0xa41f0 : image de largeur moitié (moyenne de chaque paire de pixels voisins) dans une nouvelle image p_stDst ;
 * mêmes formats ; une image d'une colonne est copiée
 * EN: half-width image (average of each pair of neighboring pixels) into a new image p_stDst; same formats; a
 * one-column image is copied */
void FIL_vDivideBitmapBy2InX(FIL_tdstPictureDesc_ *p_stDst, FIL_tdstPictureDesc_ *p_stSrc, ubiU32 ulMode)
{
    ubiU32 ulWidth = p_stSrc->ulWidth;
    ubiU32 ulHeight = p_stSrc->ulHeight;
    ubiU32 ulNbPixels = (ulWidth >> 1) * ulHeight;
    ubiU8 *p_ucSrc;
    ubiU8 *p_ucDst;
    ubiU8 *p_ucEnd;
    ubiU32 ulFormat;

    if (ulWidth <= 1) {
        FIL_fn_vCopyPicture(p_stDst, p_stSrc);
        return;
    }
    p_stDst->ucBytesPerPixel = p_stSrc->ucBytesPerPixel;
    p_stDst->ulUnknown10 = p_stSrc->ulUnknown10;
    p_stDst->ulHeight = p_stSrc->ulHeight;
    p_stDst->ulWidth = p_stSrc->ulWidth >> 1;
    p_stDst->p_ucData = HMU_fn_p_vMalloc(p_stSrc->ucBytesPerPixel * ((p_stSrc->ulWidth >> 1) * p_stSrc->ulHeight),
                                         FIL_C_ucMemoryChannel);
    p_ucDst = p_stDst->p_ucData;
    p_ucSrc = p_stSrc->p_ucData;
    ulFormat = p_stSrc->ulUnknown10;
    if (ulFormat == FIL_C_ulFormat888) {
        for (p_ucEnd = p_ucDst + p_stSrc->ucBytesPerPixel * ulNbPixels; p_ucDst < p_ucEnd; p_ucDst += 3) {
            p_ucDst[0] = FIL_fn_ucAverage8(p_ucSrc[0], p_ucSrc[3]);
            p_ucDst[1] = FIL_fn_ucAverage8(p_ucSrc[1], p_ucSrc[4]);
            p_ucDst[2] = FIL_fn_ucAverage8(p_ucSrc[2], p_ucSrc[5]);
            p_ucSrc += 6;
        }
    } else if (ulFormat == FIL_C_ulFormat8888) {
        for (p_ucEnd = p_ucDst + 4 * ulNbPixels; p_ucDst < p_ucEnd; p_ucDst += 4) {
            *(ubiU32 *)p_ucDst = FIL_fn_ulAverage8888(((ubiU32 *)p_ucSrc)[0], ((ubiU32 *)p_ucSrc)[1], ulMode);
            p_ucSrc += 8;
        }
    } else if (ulFormat == FIL_C_ulFormat565 || ulFormat == FIL_C_ulFormat4444 || ulFormat == FIL_C_ulFormat1555) {
        for (p_ucEnd = p_ucDst + 2 * ulNbPixels; p_ucDst < p_ucEnd; p_ucDst += 2) {
            ubiU16 uwA = ((ubiU16 *)p_ucSrc)[0];
            ubiU16 uwB = ((ubiU16 *)p_ucSrc)[1];

            if (ulFormat == FIL_C_ulFormat565)
                *(ubiU16 *)p_ucDst = FIL_fn_uwAverage16(uwA, uwB, FIL_C_uwMask565);
            else if (ulFormat == FIL_C_ulFormat4444)
                *(ubiU16 *)p_ucDst = FIL_fn_uwAverage16(uwA, uwB, FIL_C_uwMask4444);
            else
                *(ubiU16 *)p_ucDst = FIL_fn_uwAverage1555(uwA, uwB);
            p_ucSrc += 4;
        }
    }
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
static const int r3d_18740[1] = {1};   /* données+0x18740, sans nom (taille supposée) */
static const int r3d_187a4[1] = {1};   /* données+0x187a4, sans nom (taille supposée) */
static const int r3d_187f0[1] = {1};   /* données+0x187f0, sans nom (taille supposée) */
static const int r3d_1888c[1] = {1};   /* données+0x1888c, sans nom (taille supposée) */
ubiU8 FIL_g_bReopeningBigFileTextures;   /* données+0x189aec */
const ubiS32 *FIL_g_p_lBMPFileHeaderTemplate = r3d_187a4;   /* données+0x187e8 */
const ubiS32 *FIL_g_p_lBMPInfoHeaderTemplate = r3d_187f0;   /* données+0x18888 */
const ubiS32 *FIL_g_p_lGFHeaderTemplate = r3d_18740;   /* données+0x18768 */
const ubiS32 *FIL_g_p_lTGAHeaderTemplate = r3d_1888c;   /* données+0x18930 */
ubiU8 FIL_g_ucModuleId = 0xffu;   /* données+0x133c1 */
ubiU8 FIL_g_ucState275150;   /* données+0x275150 */
FIL_tdstConcatFile_ *GLI_g_p_stBigFileTextures;   /* données+0x1deb08 */
#endif /* R3_NATIVE */
