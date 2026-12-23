/*
 * gam_ago.c — module GAM (vague 7) : image chargée pour l'affichage AGO (JPG, PNG, BMP, TGA ou GF), copiée dans
 * une surface de copie rapide (« blit ») au format de l'écran.
 * EN: gam_ago.c — GAM module (wave 7): image loaded for AGO display (JPG, PNG, BMP, TGA or GF), copied into a
 * fast copy ("blit") surface in the screen format.
 */
#include "gam.h"
#include "../platform/r3_port.h"
#include "../gld/gld.h"
#include "../fil/fil.h"

#define GAM_C_ucBitmapModeClear 2             /* pas d'image : AGO_fn_vSetBitmap avec une surface nulle
                                               * EN: no image: AGO_fn_vSetBitmap with a null surface */
#define GAM_C_ucBitmapModePath 1              /* szName est un chemin complet | EN: szName is a full path */
#define GAM_C_wPixelFormat16bDefined 12       /* format 16 bits de référence (GLD_vSetDefinedPixelFormat)
                                               * EN: reference 16-bit format (GLD_vSetDefinedPixelFormat) */

void AGO_fn_vSetBitmap(int iViewport, int iIndex, float *p_xPosition, float *p_xSize, void *p_vSurface,
                       ubiU32 ulWidth, ubiU32 ulHeight);
void FIL_fn_vLoadJPGFromFileWithoutInvertPicture(char *p_szPath, char *p_szName, FIL_tdstPictureDesc_ *p_stPicture);
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);
void HMU_fn_vFree(void **p_p_vBlock, ubiU8 ucChannel);
ubiU8 GLI_fn_ucAllocSurfaceForBlit(void **p_p_vSurface, ubiU32 ulWidth, ubiU32 ulHeight, ubiU8 ucBitsPerPixel);
void *GLI_fn_p_vLockSurfaceForBlit(void *p_vSurface);
void GLI_fn_vUnLockSurfaceForBlit(void *p_vSurface, void **p_p_vBuffer);
void GLI_fn_vFreeSurfaceForBlit(void **p_p_vSurface);
void GLI_fn_vGetSurfacePixelFormat(void *p_vSurface, GLD_stPixelFormat *p_stFormat);
void GLD_vBitmapConvert24bTo16bPixelFormat(ubiU16 *p_uwDst, ubiU8 *p_ucSrc, ubiS32 lWidth, ubiS32 lHeight);
void GLD_vBitmapConvert24bTo32bPixelFormat(ubiU8 *p_ucDst, ubiU8 *p_ucSrc, ubiS32 lWidth, ubiS32 lHeight);
void GLD_vBitmapConvert16bPixelFormat(GLD_stPixelFormat *p_stDst, GLD_stPixelFormat *p_stSrc, ubiU16 *p_uwPixels,
                                      ubiS32 lNbBytes);
void GLD_vSetDefinedPixelFormat(GLD_stPixelFormat *p_stFormat, ubiS16 wIndex);

/* Copie de ulSize octets (1, 2, 4 et 8 octets directement, sinon R3_MemMove ; taille comparée signée)
 * EN: Copy of ulSize bytes (1, 2, 4 and 8 bytes directly, otherwise R3_MemMove; size compared signed) */
static void GAM_fn_vCopyBlock(void *p_vDst, const void *p_vSrc, ubiU32 ulSize)
{
    ubiU32 ulWord0, ulWord1;

    switch ((ubiS32)ulSize) {
    case 1:
        *(ubiU8 *)p_vDst = *(const ubiU8 *)p_vSrc;
        break;
    case 2:
        *(ubiU16 *)p_vDst = *(const ubiU16 *)p_vSrc;
        break;
    case 4:
        *(ubiU32 *)p_vDst = *(const ubiU32 *)p_vSrc;
        break;
    case 8:
        /* copie par un flottant double dans l'original : tout lu avant d'écrire
         * EN: copy through a double float in the original: everything read before writing */
        ulWord0 = ((const ubiU32 *)p_vSrc)[0];
        ulWord1 = ((const ubiU32 *)p_vSrc)[1];
        ((ubiU32 *)p_vDst)[0] = ulWord0;
        ((ubiU32 *)p_vDst)[1] = ulWord1;
        break;
    default:
        R3_MemMove(p_vDst, p_vSrc, ulSize);
        break;
    }
}

/* 0x196160 — charge l'image szName (JPG, puis PNG, BMP, TGA, GF) dans une surface de largeur paire, convertie au
 * format de la surface (24 → 32 ou 24 → 16 bits), et la donne à AGO (fenêtre lViewport, image lIndex). 0 si
 * l'image n'est pas trouvée ou si la conversion n'est pas prévue.
 * EN: loads image szName (JPG, then PNG, BMP, TGA, GF) into a surface of even width, converted to the surface
 * format (24 → 32 or 24 → 16 bits), and gives it to AGO (viewport lViewport, image lIndex). 0 if the image
 * is not found or if the conversion is not provided for. */
ubiU8 GAM_fn_bLoadBitmapForAGO(ubiS32 lIndex, char *szName, ubiU8 ucMode, ubiS32 lViewport, MTH_tdxReal *p_xPosition,
                               MTH_tdxReal *p_xSize)
{
    void *p_vBuffer = NULL;
    void *hSurface;
    void *p_vSurfaceData;
    FIL_tdstPictureDesc_ stPicture = {0};
    GLD_stPixelFormat stSurfaceFormat;
    GLD_stPixelFormat stDefinedFormat;
    char szFileName[1024];
    char *szPath;
    char *szFile;
    ubiU32 ulWidth;
    ubiU32 ulY;
    ubiU32 ulOffset;
    ubiU8 ucBits;
    ubiU8 ucSurfaceBits;

    if (ucMode == GAM_C_ucBitmapModeClear) {
        AGO_fn_vSetBitmap(0, lIndex, p_xPosition, p_xSize, NULL, 0, 0);
        return 1;
    }
    if (ucMode == GAM_C_ucBitmapModePath) {
        szPath = szName;
        szFile = NULL;
    } else {
        strcpy(szFileName, szName);
        szPath = NULL;
        szFile = szFileName;
    }
    FIL_fn_vLoadJPGFromFileWithoutInvertPicture(szPath, szFile, &stPicture);
    if (stPicture.p_ucData == NULL)
        FIL_fn_vLoadPNGFromFileWithoutInvertPicture(szPath, szFile, &stPicture);
    if (stPicture.p_ucData == NULL)
        FIL_fn_vLoadBMPFromFileWithInvertPicture(szPath, szFile, &stPicture);
    if (stPicture.p_ucData == NULL)
        FIL_fn_vLoadTGAFromFileWithInvertPicture(szPath, szFile, &stPicture);
    if (stPicture.p_ucData == NULL)
        FIL_fn_vLoadGFFromFileWithInvertPicture(szPath, szFile, &stPicture);
    if (stPicture.p_ucData == NULL)
        return 0;

    /* largeur rendue paire : lignes recopiées et complétées de zéros
     * EN: width made even: lines copied and padded with zeros */
    ulWidth = stPicture.ulWidth + (stPicture.ulWidth & 1);
    ucBits = (ubiU8)(stPicture.ucBytesPerPixel << 3);
    if (ulWidth != stPicture.ulWidth) {
        p_vBuffer = HMU_fn_p_vMalloc(stPicture.ucBytesPerPixel * (ulWidth * stPicture.ulHeight), 1);
        for (ulY = 0, ulOffset = 0; ulY < stPicture.ulHeight; ulY++, ulOffset += ulWidth) {
            GAM_fn_vCopyBlock((ubiU8 *)p_vBuffer + stPicture.ucBytesPerPixel * ulOffset,
                              stPicture.p_ucData + stPicture.ucBytesPerPixel * ulY * stPicture.ulWidth,
                              (stPicture.ulWidth * ucBits) >> 3);
            memset((ubiU8 *)p_vBuffer + stPicture.ucBytesPerPixel * (stPicture.ulWidth + ulOffset), 0,
                   stPicture.ucBytesPerPixel * (ulWidth - stPicture.ulWidth));
        }
    } else {
        p_vBuffer = stPicture.p_ucData;
    }

    ucSurfaceBits = GLI_fn_ucAllocSurfaceForBlit(&hSurface, ulWidth, stPicture.ulHeight, ucBits);
    p_vSurfaceData = GLI_fn_p_vLockSurfaceForBlit(hSurface);
    if (ucSurfaceBits == ucBits) {
        GAM_fn_vCopyBlock(p_vSurfaceData, p_vBuffer, (ucSurfaceBits * (ulWidth * stPicture.ulHeight)) >> 3);
    } else if (ucSurfaceBits == 32 && ucBits == 24) {
        GLD_vBitmapConvert24bTo32bPixelFormat(p_vSurfaceData, p_vBuffer, (ubiS32)ulWidth, (ubiS32)stPicture.ulHeight);
    } else if (ucSurfaceBits == 16 && ucBits == 24) {
        GLD_vBitmapConvert24bTo16bPixelFormat(p_vSurfaceData, p_vBuffer, (ubiS32)ulWidth, (ubiS32)stPicture.ulHeight);
        GLD_vSetDefinedPixelFormat(&stDefinedFormat, GAM_C_wPixelFormat16bDefined);
        GLI_fn_vGetSurfacePixelFormat(hSurface, &stSurfaceFormat);
        GLD_vBitmapConvert16bPixelFormat(&stSurfaceFormat, &stDefinedFormat, p_vSurfaceData,
                                         (ubiS32)(stPicture.ulHeight * (ulWidth << 1)));
    } else {
        if (p_vBuffer != stPicture.p_ucData && p_vBuffer != NULL)
            HMU_fn_vFree(&p_vBuffer, 1);
        FIL_fn_vFreePicture(&stPicture);
        GLI_fn_vFreeSurfaceForBlit(&hSurface);
        return 0;
    }
    GLI_fn_vUnLockSurfaceForBlit(hSurface, &p_vSurfaceData);
    AGO_fn_vSetBitmap(lViewport, lIndex, p_xPosition, p_xSize, hSurface, ulWidth, stPicture.ulHeight);
    /* sic : la copie à largeur paire (p_vBuffer) n'est pas libérée quand tout s'est bien passé
     * EN: sic: the even-width copy (p_vBuffer) is not freed when everything went well */
    FIL_fn_vFreePicture(&stPicture);
    return 1;
}
