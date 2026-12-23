/*
 * gli_tex.c — module GLI, vague 7 (lot gli) : chargement des textures (images GF du grand fichier des textures),
 * réductions (mipmaps), table de la carte d'éclairage des faces transparentes.
 * Globales : src/gli/globals.tsv.
 *
 * EN: gli_tex.c — GLI module, wave 7 (gli batch): texture loading (GF images from the big textures file),
 * reductions (mipmaps), lightmap table of transparent faces.
 * Globals: src/gli/globals.tsv.
 */
#include "gli.h"
#include "../fil/fil.h"
#include "../erm/erm.h"
#include "../platform/r3_port.h"

extern float GLI_g_a512_xOverLightCoef[];

void TEX_vSetDepthQualityLevel(GLI_tdstTexture *p_stTexture, char cQuality);

/* Bits de lTextureCaps lus ici (noms supposés) | EN: lTextureCaps bits read here (assumed names) */
#define GLI_C_ulTexCapsAlpha1Bit 0x00000100u    /* alpha sur 1 bit (formats 1555, 1888 ; réduction en 1555) ; même
                                                   bit que TEX_C_ulCapsNoMultiTexture
                                                   EN: 1-bit alpha (formats 1555, 1888; reduction in 1555); same
                                                   bit as TEX_C_ulCapsNoMultiTexture */
#define GLI_C_ulTexCapsLookup2D 0x00020000u     /* image d'une ligne étendue en carré : ligne 0 + colonne, sans
                                                   réductions
                                                   EN: one-line image extended to a square: line 0 + column, without
                                                   reductions */

/* Formats d'image (FIL_tdstPictureDesc_.ulUnknown10, codés en décimal)
 * EN: Image formats (FIL_tdstPictureDesc_.ulUnknown10, coded in decimal) */
#define GLI_C_ulFormat888 888
#define GLI_C_ulFormat8888 8888
#define GLI_C_ulFormat1888 1888
#define GLI_C_ulFormat1555 1555
#define GLI_C_ulFormat4444 4444
#define GLI_C_ulDivideKeepFormat 0              /* mode de FIL_vDivideBitmapSurfaceBy2
                                                 * EN: FIL_vDivideBitmapSurfaceBy2 mode */
#define GLI_C_lMaxFileNameLength 1024

/* 0x12af30 : charge l'image GF de la texture (nom du fichier avec l'extension « .gf ») depuis le grand fichier des
 * textures dans p_lTexelField, puis ses réductions successives si la texture en demande ; règle les tailles et les
 * drapeaux de transparence d'après le format. Rend le format (0 si l'image est absente).
 * EN: load the texture's GF image (file name with the ".gf" extension) from the big textures
 * file into p_lTexelField, then its successive reductions if the texture requests them; set the sizes and
 * transparency flags according to the format. Returns the format (0 if the image is absent). */
ubiU32 GLI_ulLoadTextureTGA(GLI_tdstTexture *p_stTexture, char *szFileName, ubiS32 *p_lTexelField)
{
    char szName[GLI_C_lMaxFileNameLength];
    FIL_tdstPictureDesc_ stPicture, stHalf;
    ubiU8 *p_ucDst = (ubiU8 *)p_lTexelField;
    ubiU32 ulFormat;

    if (p_stTexture->lTextureCaps & GLI_C_ulTexCapsLookup2D) {
        p_stTexture->lHeight = 1;
        p_stTexture->lRealHeight = 1;
    }
    strcpy(szName, szFileName);
    strcpy(strrchr(szName, '.'), ".gf");    /* sic : pas de test d'un nom sans point
                                             * EN: sic: no test for a name without a dot */
    FIL_fn_vLoadGFFromConcatFileWithoutInvertPicture((FIL_tdstConcatFile_ *)GLI_g_p_stBigFileTextures,
                                                     GLI_fn_szGetPathOfTexture(), szName, &stPicture);
    if (stPicture.ucBytesPerPixel == 0)
        return 0;
    p_stTexture->lWidth = (ubiU16)stPicture.ulWidth;
    p_stTexture->lRealWidth = (ubiU16)stPicture.ulWidth;
    p_stTexture->lHeight = (ubiU16)stPicture.ulHeight;
    p_stTexture->lRealHeight = (ubiU16)stPicture.ulHeight;
    {
        ubiS32 lSize = (ubiS32)(FIL_fn_ulComputeSizeOfData(&stPicture) * stPicture.ucBytesPerPixel);

        GLI_M_vCopyBySize(p_ucDst, stPicture.p_ucData, lSize);
    }
    if (!(p_stTexture->lTextureCaps & GLI_C_ulTexCapsLookup2D) && p_stTexture->lNumberOfLod != 0) {
        if (stPicture.ucNbLevels != 0) {
            p_stTexture->lNumberOfLod = stPicture.ucNbLevels;
        } else {
            ubiU32 ulWidth = stPicture.ulWidth, ulHeight = stPicture.ulHeight;
            ubiS32 lLevel;

            p_ucDst += ulWidth * ulHeight * stPicture.ucBytesPerPixel;
            for (lLevel = 1; lLevel < p_stTexture->lNumberOfLod; lLevel++) {
                if (ulWidth != 1)
                    ulWidth >>= 1;
                if (ulHeight != 1)
                    ulHeight >>= 1;
                if (p_stTexture->lTextureCaps & GLI_C_ulTexCapsAlpha1Bit)
                    FIL_vDivideBitmapSurfaceBy2(&stHalf, &stPicture, GLI_C_ulFormat1555);
                else
                    FIL_vDivideBitmapSurfaceBy2(&stHalf, &stPicture, GLI_C_ulDivideKeepFormat);
                GLI_M_vCopyBySize(p_ucDst, stHalf.p_ucData,
                                  (ubiS32)(stHalf.ucBytesPerPixel * (stHalf.ulHeight * stHalf.ulWidth)));
                p_ucDst += stHalf.ucBytesPerPixel * (ulWidth * ulHeight);
                FIL_fn_vFreePicture(&stPicture);
                stPicture.p_ucData = stHalf.p_ucData;
                stPicture.ucNbLevels = stHalf.ucNbLevels;
                stPicture.ucBytesPerPixel = stHalf.ucBytesPerPixel;
                stPicture.ulWidth = stHalf.ulWidth;
                stPicture.ulHeight = stHalf.ulHeight;
                stPicture.ulUnknown10 = stHalf.ulUnknown10;
            }
        }
    }
    if (p_stTexture->lTextureCaps & GLI_C_ulTexCapsLookup2D) {
        p_stTexture->lRealHeight = p_stTexture->lRealWidth;
        p_stTexture->lHeight = p_stTexture->lWidth;
        if (stPicture.ulUnknown10 == GLI_C_ulFormat888 || stPicture.ulUnknown10 == GLI_C_ulFormat8888) {
            /* texel (ligne j, colonne k) = gris de (ligne 0 [k] + ligne 0 [j] - ligne 0 [0]), borné à 255 (octet de
             * poids faible de chaque mot)
             * EN: texel (line j, column k) = gray of (line 0 [k] + line 0 [j] - line 0 [0]), clamped to 255 (low
             * byte of each word) */
            ubiU32 ulSize = p_stTexture->lRealWidth;
            ubiU32 *p_ulRow0 = (ubiU32 *)p_lTexelField;
            ubiU32 *p_ulOut = p_ulRow0 + ulSize;
            ubiU32 ulRow, ulCol;

            for (ulRow = 1; ulRow < ulSize; ulRow++) {
                for (ulCol = 0; ulCol < ulSize; ulCol++) {
                    ubiU32 ulValue = (p_ulRow0[ulCol] & 0xFFu) + (p_ulRow0[ulRow] & 0xFFu) - (p_ulRow0[0] & 0xFFu);

                    if (ulValue > 255)
                        ulValue = 255;
                    *p_ulOut++ = ulValue | (ulValue << 16) | ((ulValue << 8) | 0xFF000000u);
                }
            }
        }
    }
    p_stTexture->ulLoadedTextureFormat = stPicture.ulUnknown10;
    switch (stPicture.ulUnknown10) {
    case GLI_C_ulFormat1888:
    case GLI_C_ulFormat1555:
        p_stTexture->lTextureCaps = (p_stTexture->lTextureCaps | GLI_C_ulTexCapsAlpha1Bit) & ~TEX_C_ulCapsChromakey;
        break;
    case GLI_C_ulFormat4444:
    case GLI_C_ulFormat8888:
        if (!(p_stTexture->lTextureCaps & GLI_C_ulTexCapsAlpha1Bit))
            p_stTexture->lTextureCaps |= TEX_C_ulCapsChromakey;
        break;
    default:
        break;
    }
    ulFormat = stPicture.ulUnknown10;
    FIL_fn_vFreePicture(&stPicture);
    return ulFormat;
}

/* ==== Carte d'éclairage des faces transparentes ==========================================================
 * EN: ==== Lightmap of transparent faces ===================================================================== */

#define GLI_C_lOverLightTableSize 512           /* entrées de la table (hauteur par défaut)
                                                 * EN: table entries (default height) */
#define GLI_C_xOverLightScale 2.0f
#define GLI_C_xColorMax 255.0f
#define GLI_C_xOverLightRampStep 0.001953125f   /* 1 / 512 : rampe linéaire sans texture
                                                 * EN: 1 / 512: linear ramp without texture */
#define GLI_C_ucOverLightChannel 1

/* 0x46e0 : table d'intensité de la carte d'éclairage des faces transparentes : premier octet de chaque ligne de la
 * texture (2 × valeur / 255), ou rampe de 0 à 2 sur 512 entrées sans texture chargée
 * EN: intensity table of the lightmap of transparent faces: first byte of each line of the
 * texture (2 × value / 255), or ramp from 0 to 2 over 512 entries without a loaded texture */
void GLI_vUpdateInfoForLMOnTransparentFaces(GLI_tdstTexture *p_stTexture)
{
    ubiU8 *p_ucTexels = NULL;
    ubiS32 lNb = GLI_C_lOverLightTableSize;
    ubiS32 i;

    if (p_stTexture == NULL)
        return;
    if (p_stTexture->lRealHeight != 0 && p_stTexture->lRealWidth != 0) {
        lNb = p_stTexture->lRealHeight;
        p_ucTexels = (ubiU8 *)HMU_fn_p_vMalloc((ubiU32)(p_stTexture->lRealHeight * p_stTexture->lRealWidth) * 4,
                                               GLI_C_ucOverLightChannel);
        GLI_ulLoadTextureTGA(p_stTexture, p_stTexture->a128_cFileName, (ubiS32 *)p_ucTexels);
    } else {
        Erm_fn_v_Printsz("Missing light map texture ...\n");
    }
    if (p_ucTexels != NULL) {
        for (i = 0; i < lNb; i++)
            GLI_g_a512_xOverLightCoef[i] =
                GLI_C_xOverLightScale * ((float)p_ucTexels[i * p_stTexture->lRealWidth * 4] / GLI_C_xColorMax);
    } else {
        for (i = 0; i < lNb; i++)
            GLI_g_a512_xOverLightCoef[i] = GLI_C_xOverLightScale * ((float)i * GLI_C_xOverLightRampStep);
    }
    if (p_ucTexels != NULL)
        HMU_fn_vFree((void **)&p_ucTexels, GLI_C_ucOverLightChannel);
    TEX_vSetDepthQualityLevel(p_stTexture, 1);
}

/* ==== Envoi des textures au pilote ========================================================================
 * EN: ==== Sending textures to the driver ====================================================================== */

#define D3DFMT_DXT1 0x31545844u                 /* MAKEFOURCC('D','X','T','1') */
#define D3DFMT_DXT5 0x35545844u
#define D3DPOOL_MANAGED 1
#define GLI_C_ulFormat565 565
#define GLI_C_lProgressSteps 10                 /* GLI_g_ulTextReadUnknown / 10 : pas de l'avancement (sans effet)
                                                 * EN: GLI_g_ulTextReadUnknown / 10: progress step (no effect) */
#define GLI_C_lCopyBitmapFailed 5               /* code affiché avec « Copy bitmap failed »
                                                 * EN: code displayed with "Copy bitmap failed" */
#define GLI_C_ucDX8BufferCreating 0x02          /* *p_ucBufferFlags : création de tampon en cours
                                                 * EN: *p_ucBufferFlags: buffer creation in progress */

extern IDirect3DDevice8 *GLI_DX8_g_p_stDevice;
extern ubiU32 GLI_g_ulNbVisualMaterials;
extern void **GLI_g_d_hVisualMaterials;

ubiU8 GLI_fn_bIsPixelFormatAvailable(ubiU32 eFormat);
ACP_tdxBool GLI_DX8_bCopyBitmapToSurface(char *p_cBits, IDirect3DTexture8 *p_stTexture, ubiU32 ulFormat,
                                         ubiU32 ulLevel);
void GLI_DRV_fn_vDX8Error(ubiS32 hResult);
void GAM_fn_vEnterTransitionCriticalSection(void);
void GAM_fn_vLeaveTransitionCriticalSection(void);

/* Texture Direct3D associée à une texture du moteur (champ p_stSpecParam)
 * EN: Direct3D texture associated with an engine texture (p_stSpecParam field) */
#define GLI_M_p_stDX8Texture(p_stTexture) (*(IDirect3DTexture8 **)&(p_stTexture)->p_stSpecParam)

/* Format Direct3D d'une image chargée (format codé en décimal) : compressé (DXT5 avec alpha, DXT1 sans) si demandé
 * et disponible, sinon le plus proche disponible. Format inconnu : message, *p_eFormat inchangé.
 * EN: Direct3D format of a loaded image (format coded in decimal): compressed (DXT5 with alpha, DXT1 without) if
 * requested and available, otherwise the closest available. Unknown format: message, *p_eFormat unchanged. */
static void GLI_fn_vGetPixelFormat(ubiU32 ulFormat, ubiU32 *p_eFormat)
{
    char szMessage[128];

    if (GLI_g_stDisplayModeConfig.bCompressTexture && GLI_fn_bIsPixelFormatAvailable(D3DFMT_DXT5)
        && GLI_fn_bIsPixelFormatAvailable(D3DFMT_DXT1)) {
        if (ulFormat == GLI_C_ulFormat8888 || ulFormat == GLI_C_ulFormat1888 || ulFormat == GLI_C_ulFormat4444
            || ulFormat == GLI_C_ulFormat1555) {
            *p_eFormat = D3DFMT_DXT5;
            return;
        }
        if (ulFormat == GLI_C_ulFormat888 || ulFormat == GLI_C_ulFormat565) {
            *p_eFormat = D3DFMT_DXT1;
            return;
        }
    } else if (ulFormat == GLI_C_ulFormat8888 || ulFormat == GLI_C_ulFormat1888) {
        *p_eFormat = GLI_fn_bIsPixelFormatAvailable(D3DFMT_A8R8G8B8) ? D3DFMT_A8R8G8B8 : D3DFMT_A4R4G4B4;
        return;
    } else if (ulFormat == GLI_C_ulFormat4444) {
        *p_eFormat = D3DFMT_A4R4G4B4;
        return;
    } else if (ulFormat == GLI_C_ulFormat1555) {
        *p_eFormat = D3DFMT_A1R5G5B5;
        return;
    } else if (ulFormat == GLI_C_ulFormat888) {
        if (GLI_fn_bIsPixelFormatAvailable(D3DFMT_R8G8B8))
            *p_eFormat = D3DFMT_R8G8B8;
        else if (GLI_fn_bIsPixelFormatAvailable(D3DFMT_A8R8G8B8))
            *p_eFormat = D3DFMT_A8R8G8B8;
        else
            *p_eFormat = D3DFMT_R5G6B5;
        return;
    } else if (ulFormat == GLI_C_ulFormat565) {
        *p_eFormat = D3DFMT_R5G6B5;
        return;
    }
    sprintf(szMessage, "texture.c :%s : %X -> ", "GLI_fn_vGetPixelFormat : Invalid format", 0);
    Erm_fn_v_PrintErrMsg(szMessage, "Unknown texture name");
}

#ifdef R3_NATIVE
/* Format Direct3D d'une image d'un pack : celui du jeu (GLI_fn_vGetPixelFormat), 0 si inconnu
 * EN: Direct3D format of a pack image: that of the game (GLI_fn_vGetPixelFormat), 0 if unknown */
static void GLI_fn_ulGetPixelFormatForPack(ubiU32 ulFormat, ubiU32 *p_eFormat)
{
    if (ulFormat == GLI_C_ulFormat8888 || ulFormat == GLI_C_ulFormat1888 || ulFormat == GLI_C_ulFormat888
        || ulFormat == GLI_C_ulFormat4444 || ulFormat == GLI_C_ulFormat1555 || ulFormat == GLI_C_ulFormat565)
        GLI_fn_vGetPixelFormat(ulFormat, p_eFormat);
}
#endif

/* Prépare une texture avant son envoi : une seule réduction sans correction de perspective (ou si elle n'en a
 * pas), taille réelle, image chargée dans le champ de texels ; rend le format de l'image
 * EN: Prepare a texture before sending it: a single reduction without perspective correction (or if it has
 * none), real size, image loaded into the texel field; returns the image format */
static ubiU32 GLI_fn_ulPrepareTextureForDownload(GLI_tdstTexture **p_p_stSlot, ubiS32 lParam)
{
    GLI_tdstTexture *p_stTexture = *p_p_stSlot;
    ubiU32 ulFormat;

    if (!(GLI_DX8_g_stDriverInfo.ulCapsFlags & GLI_C_ulDriverCapsPerspective) || p_stTexture->lNumberOfLod == 0)
        p_stTexture->lNumberOfLod = 1;
    p_stTexture->lWidth = p_stTexture->lRealWidth;
    p_stTexture->lHeight = p_stTexture->lRealHeight;
    ulFormat = GLI_ulLoadTextureInTexelField(p_stTexture, (ubiS32 *)GLI_g_p_vTexelField, lParam);
    (*p_p_stSlot)->ulLoadedTextureFormat = ulFormat;
    return ulFormat;
}

/* Copie le niveau ulLevel de l'image dans la texture Direct3D ; en cas de succès, avance *p_pcBits au niveau suivant
 * et divise la taille courante par 2
 * EN: Copy level ulLevel of the image into the Direct3D texture; on success, advance *p_pcBits to the next level
 * and divide the current size by 2 */
static void GLI_fn_vCopyTextureLevel(GLI_tdstTexture *p_stTexture, IDirect3DTexture8 *p_stD3DTexture, ubiU32 ulFormat,
                                     ubiU32 ulLevel, char **p_pcBits, ubiU32 *p_ulWidth, ubiU32 *p_ulHeight)
{
    char szMessage[128];
    ubiU32 ulLoaded;

    if (GLI_DX8_bCopyBitmapToSurface(*p_pcBits, p_stD3DTexture, ulFormat, ulLevel) == 0) {
        sprintf(szMessage, "texture.c :%s : %X -> ", "Copy bitmap failed", GLI_C_lCopyBitmapFailed);
        if (p_stTexture != NULL)
            Erm_fn_v_PrintErrMsg(szMessage, p_stTexture->a128_cFileName);
        else
            Erm_fn_v_PrintErrMsg(szMessage, "Unknown texture name");
        return;
    }
    ulLoaded = p_stTexture->ulLoadedTextureFormat;
    if (ulLoaded == GLI_C_ulFormat565 || ulLoaded == GLI_C_ulFormat1555 || ulLoaded == GLI_C_ulFormat4444)
        *p_pcBits += *p_ulWidth * *p_ulHeight * 2;
    else if (ulLoaded == GLI_C_ulFormat888)
        *p_pcBits += *p_ulWidth * (*p_ulHeight * 3);
    else if (ulLoaded == GLI_C_ulFormat8888 || ulLoaded == GLI_C_ulFormat1888)
        *p_pcBits += *p_ulWidth * *p_ulHeight * 4;
    if (*p_ulWidth != 1)
        *p_ulWidth >>= 1;
    if (*p_ulHeight != 1)
        *p_ulHeight >>= 1;
}

#ifdef R3_NATIVE
/* Portage : texture remplaçante d'un pack (docs/packs.md). Après l'envoi de l'image d'origine, si le dossier des
 * données contient « remplacements\tex32\<chemin de la texture>.gf », cette image (même dessin, plus grande, avec
 * ses réductions) remplace la texture Direct3D. Les dimensions gardées par le moteur (lWidth, lRealWidth…) restent
 * celles d'origine : seule l'image échantillonnée change. Réglage et bilan : port/glue/r3_texpack.c.
 * EN: Port: replacement texture from a pack (docs/packs.md). After the original image is sent, if the data
 * folder contains "remplacements\tex32\<chemin de la texture>.gf", this image (same drawing, larger, with
 * its reductions) replaces the Direct3D texture. The dimensions kept by the engine (lWidth, lRealWidth…) stay
 * the original ones: only the sampled image changes. Setting and summary: port/glue/r3_texpack.c. */
int R3TEX_bPackEnabled(void);
void R3TEX_vCount(const char *szName, ubiU32 ulOldW, ubiU32 ulOldH, ubiU32 ulNewW, ubiU32 ulNewH, ubiU32 ulBytes,
                  const char *szSkipped);
static void GLI_fn_ulGetPixelFormatForPack(ubiU32 ulFormat, ubiU32 *p_eFormat);

/* Texture Direct3D faite d'une image GF (points dans l'ordre du grand fichier des textures), ulLevels niveaux ;
 * rend les octets copiés, 0 si échec (*p_szFailed : « format » ou « copie »)
 * EN: Direct3D texture made from a GF image (points in the order of the big textures file), ulLevels levels;
 * returns the bytes copied, 0 if failure (*p_szFailed: "format" or "copie") */
static ubiU32 GLI_fn_ulTextureFromPicture(FIL_tdstPictureDesc_ *p_stPicture, ubiU32 ulLevels,
                                          IDirect3DTexture8 **p_p_stNew, const char **p_szFailed)
{
    ubiU32 eFormat = 0, ulLevel, ulW, ulH, ulBytes = 0, ulBpp = p_stPicture->ucBytesPerPixel;
    char *p_cBits = (char *)p_stPicture->p_ucData;

    GLI_fn_ulGetPixelFormatForPack(p_stPicture->ulUnknown10, &eFormat);
    if (eFormat == 0 || IDirect3DDevice8_CreateTexture(GLI_DX8_g_p_stDevice, p_stPicture->ulWidth, p_stPicture->ulHeight,
                                                       ulLevels, 0, eFormat, D3DPOOL_MANAGED, p_p_stNew) < 0) {
        *p_szFailed = "format";
        return 0;
    }
    ulW = p_stPicture->ulWidth;
    ulH = p_stPicture->ulHeight;
    for (ulLevel = 0; ulLevel < ulLevels; ulLevel++) {
        if (!GLI_DX8_bCopyBitmapToSurface(p_cBits, *p_p_stNew, p_stPicture->ulUnknown10, ulLevel))
            break;
        ulBytes += ulW * ulH * ulBpp;
        p_cBits += ulW * ulH * ulBpp;
        if (ulW != 1)
            ulW >>= 1;
        if (ulH != 1)
            ulH >>= 1;
    }
    if (ulLevel != ulLevels) {
        IDirect3DTexture8_Release(*p_p_stNew);
        *p_p_stNew = NULL;
        *p_szFailed = "copie";
        return 0;
    }
    return ulBytes;
}

/* Portage, TexturesAlpha32 (port/glue/r3_texpack.c) : en 16 bits, une texture A4R4G4B4 dont l'image 32 bits a un
 * dégradé de transparence (au moins 10 % de points ni transparents ni opaques : brumes, fumées, ombres) est lue dans
 * tex32.cnt ; ses 16 niveaux d'alpha marquaient ses bords (sprites de brume qui suivent la caméra). Même taille,
 * mêmes réductions que l'original.
 * EN: Port, TexturesAlpha32 (port/glue/r3_texpack.c): in 16 bits, an A4R4G4B4 texture whose 32-bit image has a
 * transparency gradient (at least 10% of points neither transparent nor opaque: mists, smoke, shadows) is read
 * from tex32.cnt; its 16 alpha levels marked its edges (mist sprites that follow the camera). Same size,
 * same reductions as the original. */
int R3TEX_bAlpha32Enabled(void);
void R3TEX_vCountAlpha32(const char *szName, ubiU32 ulW, ubiU32 ulH, ubiU32 ulBytes);
extern ubiU8 GAM_g_ucTexturesBitDepth;
char *GAM_fn_p_szGetFullPathTexturesCntNameUsed(void);
FIL_tdstConcatFile_ *FIL_fn_vOpenConcatFile(char *szName);
#define GLI_C_lAlpha32MinPercent 10
static void GLI_fn_vAlpha32(GLI_tdstTexture *p_stTexture, IDirect3DTexture8 **p_p_stD3DTexture)
{
    static int bOpened;
    static FIL_tdstConcatFile_ *p_stBig32;
    char szName[GLI_C_lMaxFileNameLength], *p_cDot;
    FIL_tdstPictureDesc_ stPicture;
    DX8_tdstSurfaceDesc stDesc;
    IDirect3DTexture8 *p_stNew = NULL;
    const char *szFailed = NULL;
    ubiU32 ulNb, ulSoft = 0, ulP, ulLevels, ulBytes;

    if (GAM_g_ucTexturesBitDepth == 32 || p_stTexture == NULL || *p_p_stD3DTexture == NULL || !R3TEX_bAlpha32Enabled())
        return;
    if (!(p_stTexture->lTextureCaps & GLI_C_ulTexCapsTGA) || (p_stTexture->lTextureCaps & GLI_C_ulTexCapsLookup2D))
        return;
    IDirect3DTexture8_GetLevelDesc(*p_p_stD3DTexture, 0, &stDesc);
    if (stDesc.eFormat != D3DFMT_A4R4G4B4)
        return;
    if (!bOpened) {   /* « …BIN\tex16.cnt » → « …BIN\tex32.cnt » | EN: "…BIN\tex16.cnt" → "…BIN\tex32.cnt" */
        char szPath[1100], *p_cTex;
        bOpened = 1;
        snprintf(szPath, sizeof szPath, "%s", GAM_fn_p_szGetFullPathTexturesCntNameUsed());
        if ((p_cTex = strstr(szPath, "tex16.cnt")) != NULL) {
            memcpy(p_cTex, "tex32", 5);
            p_stBig32 = FIL_fn_vOpenConcatFile(szPath);
        }
        fprintf(stderr, "[tex] TexturesAlpha32 : %s\n", p_stBig32 ? szPath : "tex32.cnt introuvable");
    }
    if (p_stBig32 == NULL)
        return;
    snprintf(szName, sizeof szName, "%s", p_stTexture->a128_cFileName);
    if ((p_cDot = strrchr(szName, '.')) == NULL)
        return;
    strcpy(p_cDot, ".gf");
    FIL_fn_vLoadGFFromConcatFileWithoutInvertPicture(p_stBig32, GLI_fn_szGetPathOfTexture(), szName, &stPicture);
    if (stPicture.ucBytesPerPixel == 0)
        return;
    if (stPicture.ucBytesPerPixel != 4 || stPicture.ulWidth != (ubiU32)p_stTexture->lRealWidth ||
        stPicture.ulHeight != (ubiU32)p_stTexture->lRealHeight) {
        FIL_fn_vFreePicture(&stPicture);
        return;
    }
    /* alpha : premier octet du point dans l'ordre du grand fichier (A, R, G, B)
     * EN: alpha: first byte of the point in the big file's order (A, R, G, B) */
    ulNb = stPicture.ulWidth * stPicture.ulHeight;
    for (ulP = 0; ulP < ulNb; ulP++) {
        ubiU8 ucA = stPicture.p_ucData[4 * ulP];
        ulSoft += ucA != 0 && ucA != 255;
    }
    if (ulSoft * 100 < ulNb * GLI_C_lAlpha32MinPercent) {
        FIL_fn_vFreePicture(&stPicture);
        return;
    }
    ulLevels = p_stTexture->lNumberOfLod <= 1 ? 1 : (stPicture.ucNbLevels != 0 ? stPicture.ucNbLevels : 1);
    ulBytes = GLI_fn_ulTextureFromPicture(&stPicture, ulLevels, &p_stNew, &szFailed);
    if (ulBytes != 0) {
        IDirect3DTexture8_Release(*p_p_stD3DTexture);
        *p_p_stD3DTexture = p_stNew;
        R3TEX_vCountAlpha32(p_stTexture->a128_cFileName, stPicture.ulWidth, stPicture.ulHeight, ulBytes);
    }
    FIL_fn_vFreePicture(&stPicture);
}

static void GLI_fn_vReplaceFromPack(GLI_tdstTexture *p_stTexture, IDirect3DTexture8 **p_p_stD3DTexture)
{
    char szName[GLI_C_lMaxFileNameLength], szDir[GLI_C_lMaxFileNameLength];
    FIL_tdstPictureDesc_ stPicture;
    IDirect3DTexture8 *p_stNew = NULL;
    ubiU32 ulLevels, ulBytes = 0;
    const char *szFailed = NULL;
    char *p_cDot, *p_cSlash;

    if (!R3TEX_bPackEnabled() || p_stTexture == NULL || *p_p_stD3DTexture == NULL)
        return;
    if (!(p_stTexture->lTextureCaps & GLI_C_ulTexCapsTGA) || (p_stTexture->lTextureCaps & GLI_C_ulTexCapsLookup2D))
        return;
    snprintf(szDir, sizeof szDir, "remplacements\\tex32\\%s", p_stTexture->a128_cFileName);
    p_cSlash = strrchr(szDir, '\\');
    p_cDot = strrchr(szDir, '.');
    if (p_cSlash == NULL || p_cDot == NULL || p_cDot < p_cSlash)
        return;
    strcpy(p_cDot, ".gf");
    *p_cSlash = '\0';
    snprintf(szName, sizeof szName, "%s", p_cSlash + 1);
    FIL_fn_vLoadGFFromFileWithoutInvertPicture(szDir, szName, &stPicture);
    if (stPicture.ucBytesPerPixel == 0)
        return;
    /* le lecteur de fichiers range les plans du GF du premier octet au dernier, celui du grand fichier des textures
     * (FIL_fn_vLoadGFFromConcatFileWithoutInvertPicture) du dernier au premier : ordre de ce dernier rétabli
     * EN: the file reader stores the GF planes from the first byte to the last, that of the big textures file
     * (FIL_fn_vLoadGFFromConcatFileWithoutInvertPicture) from the last to the first: order of the latter restored */
    if (stPicture.ucBytesPerPixel >= 2 && stPicture.ucBytesPerPixel <= 4) {
        ubiU32 ulNb = FIL_fn_ulComputeSizeOfData(&stPicture), ulBpp2 = stPicture.ucBytesPerPixel, ulP;
        ubiU8 *p_ucPixel = stPicture.p_ucData;

        for (ulP = 0; ulP < ulNb; ulP++, p_ucPixel += ulBpp2) {
            ubiU8 ucT = p_ucPixel[0];

            p_ucPixel[0] = p_ucPixel[ulBpp2 - 1];
            p_ucPixel[ulBpp2 - 1] = ucT;
            if (ulBpp2 == 4) {
                ucT = p_ucPixel[1];
                p_ucPixel[1] = p_ucPixel[2];
                p_ucPixel[2] = ucT;
            }
        }
    }
    /* même taille : rien à gagner (textures que le pack ajoute aux archives, déjà chargées telles quelles)
     * EN: same size: nothing to gain (textures the pack adds to the archives, already loaded as is) */
    if (stPicture.ulWidth == (ubiU32)p_stTexture->lRealWidth && stPicture.ulHeight == (ubiU32)p_stTexture->lRealHeight) {
        FIL_fn_vFreePicture(&stPicture);
        return;
    }
    /* même proportion, plus grande | EN: same proportion, larger */
    if (stPicture.ulWidth * (ubiU32)p_stTexture->lRealHeight != stPicture.ulHeight * (ubiU32)p_stTexture->lRealWidth
        || stPicture.ulWidth < (ubiU32)p_stTexture->lRealWidth) {
        R3TEX_vCount(p_stTexture->a128_cFileName, p_stTexture->lRealWidth, p_stTexture->lRealHeight,
                     stPicture.ulWidth, stPicture.ulHeight, 0, "taille");
        FIL_fn_vFreePicture(&stPicture);
        return;
    }
    /* réductions : aucune si l'original n'en a pas (même filtrage), sinon celles de l'image du pack
     * EN: reductions: none if the original has none (same filtering), otherwise those of the pack image */
    ulLevels = p_stTexture->lNumberOfLod <= 1 ? 1 : (stPicture.ucNbLevels != 0 ? stPicture.ucNbLevels : 1);
    ulBytes = GLI_fn_ulTextureFromPicture(&stPicture, ulLevels, &p_stNew, &szFailed);
    if (ulBytes == 0) {
        R3TEX_vCount(p_stTexture->a128_cFileName, p_stTexture->lRealWidth, p_stTexture->lRealHeight,
                     stPicture.ulWidth, stPicture.ulHeight, 0, szFailed);
    } else {
        IDirect3DTexture8_Release(*p_p_stD3DTexture);
        *p_p_stD3DTexture = p_stNew;
        R3TEX_vCount(p_stTexture->a128_cFileName, p_stTexture->lRealWidth, p_stTexture->lRealHeight,
                     stPicture.ulWidth, stPicture.ulHeight, ulBytes, NULL);
    }
    FIL_fn_vFreePicture(&stPicture);
}
void R3D_vTagTexture(void *p_vTexture, const char *szName);   /* port/glue/d3d8.c : nom pour les effets (glow)
                                                               * EN: port/glue/d3d8.c: name for the effects (glow) */
#define GLI_M_vReplaceFromPack(p_stTexture)                                                                        \
    (GLI_fn_vAlpha32((p_stTexture), &GLI_M_p_stDX8Texture(p_stTexture)),                                          \
     GLI_fn_vReplaceFromPack((p_stTexture), &GLI_M_p_stDX8Texture(p_stTexture)),                                  \
     R3D_vTagTexture(GLI_M_p_stDX8Texture(p_stTexture), (p_stTexture)->a128_cFileName))
void R3TEX_vReport(void);
#define GLI_M_vReplaceReport() R3TEX_vReport()
#else
#define GLI_M_vReplaceFromPack(p_stTexture)
#define GLI_M_vReplaceReport()
#endif

/* 0xfd4c0 : envoie au pilote les textures du canal ucChannel : image chargée, texture Direct3D créée (format choisi
 * d'après l'image), niveaux copiés ; drapeau « création de tampon » de *p_ucBufferFlags effacé après chaque case
 * EN: send the textures of channel ucChannel to the driver: image loaded, Direct3D texture created (format chosen
 * according to the image), levels copied; "buffer creation" flag of *p_ucBufferFlags cleared after each slot */
void GLI_DRV_vDownLoadTexturesInChannel(ubiU8 ucChannel, ubiS32 lUnused1, ubiS32 lUnused2, ubiS32 lParam,
                                        ubiU8 *p_ucBufferFlags)
{
    ubiS32 lNextStep = (ubiS32)GLI_g_ulTextReadUnknown / GLI_C_lProgressSteps;
    ubiU32 eFormat = 0;
    ubiS32 i;

    (void)lUnused1;
    (void)lUnused2;
    for (i = 0; i < GLI_C_lMaxTextures; i++) {
        GLI_tdstTexture *p_stTexture;
        IDirect3DTexture8 *p_stD3DTexture;
        DX8_HRESULT hResult;
        ubiU32 ulFormat, ulWidth, ulHeight;
        char *p_cBits;
        ubiS32 lLevel;

        if ((ubiS32)ucChannel == (ubiS32)GLI_g_a_ulTextureChannel[i] && (p_stTexture = GLI_g_a_p_stTextures[i]) != NULL) {
            ulFormat = GLI_fn_ulPrepareTextureForDownload(&GLI_g_a_p_stTextures[i], lParam);
            GLI_fn_vGetPixelFormat(ulFormat, &eFormat);
            GAM_fn_vEnterTransitionCriticalSection();
            hResult = IDirect3DDevice8_CreateTexture(GLI_DX8_g_p_stDevice, p_stTexture->lWidth, p_stTexture->lHeight,
                                                     (ubiU32)p_stTexture->lNumberOfLod, 0, eFormat, D3DPOOL_MANAGED,
                                                     &p_stD3DTexture);
            if (hResult < 0)
                GLI_DRV_fn_vDX8Error(hResult);
            ulWidth = p_stTexture->lRealWidth;
            ulHeight = p_stTexture->lRealHeight;
            p_cBits = (char *)p_stTexture->p_vBitMap;
            for (lLevel = 0; lLevel < p_stTexture->lNumberOfLod; lLevel++)
                GLI_fn_vCopyTextureLevel(p_stTexture, p_stD3DTexture, ulFormat, (ubiU32)lLevel, &p_cBits, &ulWidth,
                                         &ulHeight);
            GLI_M_p_stDX8Texture(p_stTexture) = p_stD3DTexture;
            GLI_M_vReplaceFromPack(p_stTexture);
            p_stTexture->bIsAvailable = 1;
            GAM_fn_vLeaveTransitionCriticalSection();
            if (i >= lNextStep)
                lNextStep += (ubiS32)GLI_g_ulTextReadUnknown / GLI_C_lProgressSteps;
        }
        *p_ucBufferFlags &= (ubiU8)~GLI_C_ucDX8BufferCreating;
    }
    GLI_M_vReplaceReport();
}

/* 0xfd8e0 : envoie au pilote toutes les textures chargées (comme GLI_DRV_vDownLoadTexturesInChannel, sans section
 * critique), puis passe à l'opérateur 8 le premier étage des matériaux visuels à un étage au plus dont la texture a
 * un alpha sur 1 bit (opérateur 3)
 * EN: send all loaded textures to the driver (like GLI_DRV_vDownLoadTexturesInChannel, without critical
 * section), then switch to operator 8 the first stage of visual materials with at most one stage whose texture
 * has a 1-bit alpha (operator 3) */
void GLI_DRV_vDownLoadTextures(ubiS32 lUnused1, ubiS32 lUnused2, ubiS32 lParam)
{
    ubiS32 lNextStep = (ubiS32)GLI_g_ulTextReadUnknown / GLI_C_lProgressSteps;
    ubiU32 eFormat = 0;
    ubiS32 i;
    ubiU32 ulMat;

    (void)lUnused1;
    (void)lUnused2;
    for (i = 0; i < GLI_C_lMaxTextures; i++) {
        GLI_tdstTexture *p_stTexture;
        IDirect3DTexture8 *p_stD3DTexture;
        DX8_HRESULT hResult;
        ubiU32 ulFormat, ulWidth, ulHeight, ulLevel;
        char *p_cBits;

        if (GLI_g_a_ulTextureChannel[i] == GLI_C_ulNoTextureChannel || (p_stTexture = GLI_g_a_p_stTextures[i]) == NULL)
            continue;
        ulFormat = GLI_fn_ulPrepareTextureForDownload(&GLI_g_a_p_stTextures[i], lParam);
        GLI_fn_vGetPixelFormat(ulFormat, &eFormat);
        hResult = IDirect3DDevice8_CreateTexture(GLI_DX8_g_p_stDevice, p_stTexture->lWidth, p_stTexture->lHeight,
                                                 (ubiU32)p_stTexture->lNumberOfLod, 0, eFormat, D3DPOOL_MANAGED,
                                                 &p_stD3DTexture);
        if (hResult < 0)
            GLI_DRV_fn_vDX8Error(hResult);
        ulWidth = p_stTexture->lRealWidth;
        ulHeight = p_stTexture->lRealHeight;
        p_cBits = (char *)p_stTexture->p_vBitMap;
        for (ulLevel = 0; ulLevel < (ubiU32)p_stTexture->lNumberOfLod; ulLevel++)
            GLI_fn_vCopyTextureLevel(p_stTexture, p_stD3DTexture, ulFormat, ulLevel, &p_cBits, &ulWidth, &ulHeight);
        GLI_M_p_stDX8Texture(p_stTexture) = p_stD3DTexture;
        GLI_M_vReplaceFromPack(p_stTexture);
        p_stTexture->bIsAvailable = 1;
        if (i >= lNextStep)
            lNextStep += (ubiS32)GLI_g_ulTextReadUnknown / GLI_C_lProgressSteps;
    }
    GLI_M_vReplaceReport();
    for (ulMat = 0; ulMat < GLI_g_ulNbVisualMaterials; ulMat++) {
        GLI_tdstMaterial *p_stMat = ((GLI_tdstMaterial **)GLI_g_d_hVisualMaterials)[ulMat];
        GLI_tdstTexture *p_stTexture;

        if (p_stMat->ulNbTextureStages != 0 && p_stMat->ulNbTextureStages != 1)
            continue;
        p_stTexture = p_stMat->a_stMultiMaterial[0].pst_Texture;
        if (p_stTexture == NULL)
            continue;
        if (p_stTexture->ulLoadedTextureFormat != GLI_C_ulFormat1555
            && p_stTexture->ulLoadedTextureFormat != GLI_C_ulFormat1888)
            continue;
        if (p_stMat->a_stMultiMaterial[0].c_Operator == GLI_C_ucTexOpModulateAlpha)
            p_stMat->a_stMultiMaterial[0].c_Operator = GLI_C_ucTexOpEnvironmentMap;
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
float GLI_g_a512_xOverLightCoef[512];   /* données+0x1d480 */
ubiU32 GLI_g_ulNbVisualMaterials;   /* données+0x19b264 */
#endif /* R3_NATIVE */
