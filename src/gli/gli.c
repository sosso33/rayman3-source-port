/*
 * gli.c — module GLI : accesseurs des matériaux, lumières, caméras, jeux visuels, et boucles de transformation
 * et de projection des sommets (feuilles).
 * Commentaire avant chaque fonction : décalages des copies d'origine dans la section de code du fragment Mac.
 *
 * Fonctions « x » : beaucoup ne renvoient rien d'utile, mais l'original laisse une valeur dans f1 ; on la
 * renvoie pour garder le même état (voir GEO_xComputeNormalWeightedBySurf). Quand l'original ne touche pas
 * à f1, la fonction est déclarée void.
 *
 * Vague 2 (fonctions avec appels et globales) : sections « Vague 2 » en fin de fichier, globales dans
 * src/gli/globals.tsv. Tout est dans ce seul fichier : le banc relie chaque fichier objet séparément, et un appel
 * vers une fonction recompilée d'un autre fichier .c du module y serait pris pour un appel à l'original.
 *
 * EN: gli.c — GLI module: accessors of materials, lights, cameras, visual sets, and vertex transformation and
 * projection loops (leaves).
 * Comment before each function: offsets of the original copies in the code section of the Mac fragment.
 *
 * "x" functions: many return nothing useful, but the original leaves a value in f1; we return it to keep the
 * same state (see GEO_xComputeNormalWeightedBySurf). When the original does not touch f1, the function is
 * declared void.
 *
 * Wave 2 (functions with calls and globals): "Wave 2" sections at the end of the file, globals in
 * src/gli/globals.tsv. Everything is in this single file: the test bench links each object file separately,
 * and a call to a rewritten function of another .c file of the module would be taken there for a call to the
 * original.
 */
#include "gli.h"
#include "../platform/r3_port.h"

extern ubiS32 GLI_g_lIsGliInit;
extern ubiS32 GLI_g_lNbTransparentWorldSprites;
extern MTH_tdxReal GLI_g_xSinEffetBase;
extern ubiS32 GLI_DX8_g_bReflectionCapsTested;
extern ubiS32 GLI_DX8_g_bLightReflectionCaps;

/* Constantes lues par le TOC | EN: Constants read through the TOC */
#define GLI_C_xOoZScale 0.25f              /* mise à l'échelle de 1/z en perspective
                                            * EN: scaling of 1/z in perspective */
#define GLI_C_xDefaultNear 0.25f           /* plan proche imposé par GLI_xSetCameraNearFar
                                            * EN: near plane imposed by GLI_xSetCameraNearFar */
#define GLI_C_xDefaultFar 100000.0f        /* plan lointain quand on passe 0 | EN: far plane when 0 is passed */
#define GLI_C_xAttenuationScale 40.0f      /* atténuation quadratique = 40 / far²
                                            * EN: quadratic attenuation = 40 / far² */
#define GLI_C_xNoFarAttenuation 10000.0f   /* atténuation quadratique quand far <= 0
                                            * EN: quadratic attenuation when far <= 0 */
#define GLI_C_lMaxLog2n 13                 /* GLI_lGetLog2n : textures de 8192 au plus
                                            * EN: GLI_lGetLog2n: textures of 8192 at most */

/* Double dont les 32 bits de poids fort valent ulHigh (mot de plus petite adresse en mémoire).
 * EN: Double whose 32 high-order bits equal ulHigh (word at the lowest address in memory). */
static double GLI_fn_dDoubleFromWords(ubiU32 ulHigh, ubiU32 ulLow)
{
    union { double d; unsigned long long u; } v;
    v.u = ((unsigned long long)ulHigh << 32) | ulLow;
    return v.d;
}

/* Copie de la matrice et de l'échelle d'une transformation (20 flottants) telle que la fait CodeWarrior :
 * par paires de doubles (lfd, lfd, stfd, stfd), donc 4 mots lus avant d'en écrire aucun (les zones peuvent
 * se recouvrir). Rend le dernier double chargé dans f1 (mots 16 et 17 de la source).
 * EN: Copy of the matrix and scale of a transformation (20 floats) as CodeWarrior does it: by pairs of doubles
 * (lfd, lfd, stfd, stfd), so 4 words read before writing any (the areas may overlap). Returns the last
 * double loaded into f1 (words 16 and 17 of the source). */
static double GLI_fn_dCopyTransformationData(MTH_tdxReal *a20_xDst, const MTH_tdxReal *a20_xSrc)
{
    ubiU32 ul0, ul1, ul2, ul3, ulLastHigh = 0, ulLastLow = 0;
    int i;

    for (i = 0; i < 20; i += 4) {
        ul0 = R3_FloatBits(a20_xSrc[i]);
        ul1 = R3_FloatBits(a20_xSrc[i + 1]);
        ul2 = R3_FloatBits(a20_xSrc[i + 2]);
        ul3 = R3_FloatBits(a20_xSrc[i + 3]);
        a20_xDst[i] = R3_BitsFloat(ul0);
        a20_xDst[i + 1] = R3_BitsFloat(ul1);
        a20_xDst[i + 2] = R3_BitsFloat(ul2);
        a20_xDst[i + 3] = R3_BitsFloat(ul3);
        ulLastHigh = ul0;
        ulLastLow = ul1;
    }
    return GLI_fn_dDoubleFromWords(ulLastHigh, ulLastLow);
}


/* Premier flottant des 20 (matrice puis échelle) d'une transformation
 * EN: First float of the 20 (matrix then scale) of a transformation */
#define GLI_M_TransformationData(p_stMat) (&(p_stMat)->stTransformMatrix.stCol_0.xX)

/* Copie de trois flottants par mots, comme l'original : les deux premiers lus avant d'être écrits, puis le
 * troisième (ordre qui compte si source et destination se recouvrent).
 * EN: Copy of three floats by words, like the original: the first two read before being written, then the third
 * (order that matters if source and destination overlap). */
#define GLI_M_CopyThreeWords(p_stDst, p_stSrc, A, B, C)                 \
    do {                                                                \
        ubiU32 ulA_ = R3_FloatBits((p_stSrc)->A);                       \
        ubiU32 ulB_ = R3_FloatBits((p_stSrc)->B);                       \
        (p_stDst)->A = R3_BitsFloat(ulA_);                              \
        (p_stDst)->B = R3_BitsFloat(ulB_);                              \
        (p_stDst)->C = R3_BitsFloat(R3_FloatBits((p_stSrc)->C));        \
    } while (0)
#define GLI_M_CopyVector(p_stDst, p_stSrc) GLI_M_CopyThreeWords(p_stDst, p_stSrc, xX, xY, xZ)
#define GLI_M_Copy2DVertex(p_stDst, p_stSrc) GLI_M_CopyThreeWords(p_stDst, p_stSrc, xX, xY, xOoZ)

/* ==== Pilote et état global =============================================================================
 * EN: ==== Driver and global state =========================================================================== */

/* 0xfb1d0 0x1000a0 0x124df0 0x124e40 0x124e80 0x124f00 0x124f40 0x1253b0 0x1253f0 0x178290 : fonctions de
 * pilote sans effet sur Mac, qui renvoient toujours « réussi »
 * EN: driver functions with no effect on Mac, which always return "success" */
ACP_tdxBool GLI_DRV_bEndScene(void)
{
    return 1;
}

/* 0x125340 : luminosité fixe (100 %) | EN: fixed brightness (100%) */
ubiS32 GLI_fn_lGetBrightness(void)
{
    return 100;
}

/* 0x124ec0 : un seul mode d'affichage | EN: a single display mode */
ubiS32 GLI_fn_lGetCurrentDisplayMode(void)
{
    return 0;
}

/* 0x4d40 : GLI initialisée ? Malgré le préfixe x, le résultat est dans r3 (f1 n'est pas touché).
 * EN: GLI initialized? Despite the x prefix, the result is in r3 (f1 is not touched). */
ACP_tdxBool GLI_xIsGliInit(void)
{
    return GLI_g_lIsGliInit == 1;
}

/* 0x10f690 : vide la liste des sprites transparents du monde
 * EN: empties the list of transparent sprites of the world */
void GLI_vClearTransparentWorldSpritesList(void)
{
    GLI_g_lNbTransparentWorldSprites = 0;
}

/* 0x12a630 */
void GLI_vSetSinEffetBase(MTH_tdxReal xBase)
{
    GLI_g_xSinEffetBase = xBase;
}

/* 0xec230 : la carte gère-t-elle l'opérateur de texture utilisé pour les reflets ? Lu une seule fois dans les
 * capacités Direct3D, puis gardé en cache.
 * EN: does the card support the texture operator used for reflections? Read once from the Direct3D
 * capabilities, then kept cached. */
ACP_tdxBool GLI_DX8_fn_bLightReflectionTestCaps(void *p_vCaps)
{
    if (!GLI_DX8_g_bReflectionCapsTested) {
        GLI_DX8_g_bReflectionCapsTested = 1;
        GLI_DX8_g_bLightReflectionCaps = ((GLI_tdstDX8Caps *)p_vCaps)->ulTextureOpCaps & 1;
    }
    return (ACP_tdxBool)GLI_DX8_g_bLightReflectionCaps;
}

/* 0xebfc0 : taille d'une texture et de ses niveaux de mipmap (dimensions divisées par 2 à chaque niveau).
 * Bogue d'origine : la hauteur n'est divisée que si la largeur, déjà divisée, dépasse encore 1.
 * Paramètres « char » signés chez CodeWarrior ; calcul modulo 2^32 comme l'original.
 * EN: size of a texture and its mipmap levels (dimensions divided by 2 at each level). Original bug: the height
 * is only divided if the width, already divided, still exceeds 1. Signed "char" parameters in CodeWarrior;
 * computation modulo 2^32 like the original. */
ubiS32 GLI_DX8_fn_lGetPrecalculatedTextureSize(ubiS8 cBytesPerPixel, ubiS8 cNbLod, ubiS32 lWidth,
                                               ubiS32 lHeight)
{
    ubiU32 ulSize = 0;

    for (; cNbLod > 0; cNbLod--) {
        ulSize += (ubiU32)cBytesPerPixel * (ubiU32)lWidth * (ubiU32)lHeight;
        if (lWidth > 1)
            lWidth /= 2;
        if (lWidth > 1) /* sic : lWidth | EN: sic: lWidth */
            lHeight /= 2;
    }
    return (ubiS32)ulSize;
}

/* 0x12b6f0 : plus grand n tel que 2^n < l (0 si l <= 2), borné à 13 : nombre de réductions de moitié d'une
 * dimension de texture
 * EN: largest n such that 2^n < l (0 if l <= 2), bounded to 13: number of halvings of a texture dimension */
ubiS32 GLI_lGetLog2n(ubiS32 l)
{
    ubiS32 lLog;

    for (lLog = GLI_C_lMaxLog2n; lLog >= 1; lLog--)
        if (l > (1 << lLog))
            return lLog;
    return 0;
}

/* 0xee330 */
void GLI_fn_vFreeTextureForBlit(void **p_pvTexture)
{
    *p_pvTexture = NULL;
}

/* ==== Matériaux =========================================================================================
 * EN: ==== Materials ========================================================================================= */

/* 0x177210 : le matériau génère-t-il des sprites ? (CodeWarrior lit uiFlags avant le test du pointeur nul,
 * ce qui ne change rien au résultat ; ici le test vient d'abord, comme dans la source.)
 * EN: does the material generate sprites? (CodeWarrior reads uiFlags before the null pointer test, which changes
 * nothing in the result; here the test comes first, as in the source.) */
ACP_tdxBool GLI_Material_IsSpriteGenerator(GLI_tdstMaterial *p_stMat)
{
    return p_stMat != NULL && (p_stMat->uiFlags & GLI_C_uwMatSpriteGenerator) != 0;
}

/* 0x177280 : générateur de sprites 3D | EN: 3D sprite generator */
ACP_tdxBool GLI_Material_Is3DSpriteGenerator(GLI_tdstMaterial *p_stMat)
{
    ubiU16 uwMask = GLI_C_uwMatSpriteGenerator | GLI_C_uwMat3DSprite;

    return p_stMat != NULL && (p_stMat->uiFlags & uwMask) == uwMask;
}

/* 0x177300 : générateur de sprites animés | EN: animated sprite generator */
ACP_tdxBool GLI_Material_IsAnimatedSpriteGenerator(GLI_tdstMaterial *p_stMat)
{
    ubiU16 uwMask = GLI_C_uwMatSpriteGenerator | GLI_C_uwMatAnimatedSprite;

    return p_stMat != NULL && (p_stMat->uiFlags & uwMask) == uwMask;
}

/* 0x1771b0 : pas de contrôle de l'étage | EN: no check of the stage */
ubiS32 GLI_Material_fn_lGetTextureOp(GLI_tdstMaterial *p_stMat, ubiS32 lStage)
{
    return p_stMat->a_stMultiMaterial[lStage].c_Operator;
}

/* 0x177380 : renvoie 0 si l'étage n'existe pas | EN: returns 0 if the stage does not exist */
ubiS32 GLI_Material_fn_lSetTextureOp(GLI_tdstMaterial *p_stMat, ubiS32 lStage, ubiS32 lOp)
{
    if (lStage < 0 || lStage >= GLI_C_lNbMaxTextureStages)
        return 0;
    p_stMat->a_stMultiMaterial[lStage].c_Operator = (ubiU8)lOp;
    return 1;
}

/* 0x177400 */
GLI_tdstTexture *GLI_Material_fn_stGetTexture(GLI_tdstMaterial *p_stMat, ubiS32 lStage)
{
    return p_stMat->a_stMultiMaterial[lStage].pst_Texture;
}

/* 0x178470 */
void GLI_xSetMaterialType(GLI_tdstMaterial *p_stMat, ubiU32 ulType)
{
    p_stMat->xMaterialType = ulType;
}

/* 0x178400 : le bit est « non chromé », d'où l'inversion | EN: the bit is "not chromed", hence the inversion */
void GLI_vSetMaterialAsChromed(GLI_tdstMaterial *p_stMat, ubiS32 bChromed)
{
    if (bChromed)
        p_stMat->xMaterialType &= ~GLI_C_ulMatNotChromed;
    else
        p_stMat->xMaterialType |= GLI_C_ulMatNotChromed;
}

/* 0xede40 : le premier étage passe en ajout de couleur ; le matériau ne garde que son bit « texturé »
 * EN: the first stage switches to color add; the material only keeps its "textured" bit */
void GLI_fn_vApplyAddColorToMaterial(GLI_tdstMaterial *p_stMat)
{
    p_stMat->a_stMultiMaterial[0].c_Operator = GLI_C_ucTexOpAddColor;
    p_stMat->a_stMultiMaterial[0].pst_Texture->lTextureCaps &= ~TEX_C_ulCapsAddColor;
    p_stMat->xMaterialType &= GLI_C_ulMatTextured;
}

/* 0x178300 : texture unique du matériau ; l'opérateur dépend des propriétés de l'étage, puis des capacités de
 * la texture
 * EN: single texture of the material; the operator depends on the stage properties, then on the texture's
 * capabilities */
void GLI_xSetMaterialTexture(GLI_tdstMaterial *p_stMat, GLI_tdstTexture *p_stTexture)
{
    GLI_tdstMultiTextureMaterial *p_stStage = &p_stMat->a_stMultiMaterial[0];
    ubiU32 ulProperties, ulCaps;

    p_stStage->pst_Texture = p_stTexture;
    p_stStage->c_UVSource = 0;
    p_stStage->c_ColorOperator = GLI_C_ucColorOpDefault;
    p_stMat->ulNbTextureStages = 1;
    if (p_stTexture == NULL) {
        p_stStage->c_Operator = GLI_C_ucTexOpModulate;
        return;
    }
    ulProperties = p_stStage->ulTextureProperties;
    if (ulProperties & GLI_C_ulTexPropEnvironmentMap)
        p_stStage->c_Operator = GLI_C_ucTexOpEnvironmentMap;
    else if (ulProperties & GLI_C_ulTexPropSelect)
        p_stStage->c_Operator = GLI_C_ucTexOpSelect;
    else if (ulProperties & GLI_C_ulTexPropDisable)
        p_stStage->c_Operator = GLI_C_ucTexOpDisable;
    else if (ulProperties & GLI_C_ulTexPropBlend)
        p_stStage->c_Operator = GLI_C_ucTexOpBlend;
    else {
        ulCaps = p_stTexture->lTextureCaps;
        if (ulCaps & (TEX_C_ulCapsChromakey | TEX_C_ulCapsAlpha))
            p_stStage->c_Operator = GLI_C_ucTexOpModulateAlpha;
        else
            p_stStage->c_Operator = GLI_C_ucTexOpModulate;
    }
}

/* 0x178790 */
void GLI_xGetMaterialAmbientCoef(GLI_tdstMaterial *p_stMat, GEO_tdstColor *p_stColor)
{
    p_stColor->xR = p_stMat->stAmbient.xR;
    p_stColor->xG = p_stMat->stAmbient.xG;
    p_stColor->xB = p_stMat->stAmbient.xB;
    p_stColor->xA = p_stMat->stAmbient.xA;
}

/* 0x178810 : chaque modification du matériau incrémente son compteur
 * EN: each modification of the material increments its counter */
void GLI_xSetMaterialAmbientCoef(GLI_tdstMaterial *p_stMat, GEO_tdstColor *p_stColor)
{
    p_stMat->stAmbient.xR = p_stColor->xR;
    p_stMat->stAmbient.xG = p_stColor->xG;
    p_stMat->stAmbient.xB = p_stColor->xB;
    p_stMat->stAmbient.xA = p_stColor->xA;
    p_stMat->ulLastModified++;
}

/* 0x178580 */
void GLI_xGetMaterialDiffuseCoef(GLI_tdstMaterial *p_stMat, GEO_tdstColor *p_stColor)
{
    p_stColor->xR = p_stMat->stDiffuse.xR;
    p_stColor->xG = p_stMat->stDiffuse.xG;
    p_stColor->xB = p_stMat->stDiffuse.xB;
    p_stColor->xA = p_stMat->stDiffuse.xA;
}

/* 0x178600 */
void GLI_xSetMaterialDiffuseCoef(GLI_tdstMaterial *p_stMat, GEO_tdstColor *p_stColor)
{
    p_stMat->stDiffuse.xR = p_stColor->xR;
    p_stMat->stDiffuse.xG = p_stColor->xG;
    p_stMat->stDiffuse.xB = p_stColor->xB;
    p_stMat->stDiffuse.xA = p_stColor->xA;
    p_stMat->ulLastModified++;
}

/* 0x178690 */
void GLI_xGetMaterialColor(GLI_tdstMaterial *p_stMat, GEO_tdstColor *p_stColor)
{
    p_stColor->xR = p_stMat->stColor.xR;
    p_stColor->xG = p_stMat->stColor.xG;
    p_stColor->xB = p_stMat->stColor.xB;
    p_stColor->xA = p_stMat->stColor.xA;
}

/* 0x178710 */
void GLI_xSetMaterialColor(GLI_tdstMaterial *p_stMat, GEO_tdstColor *p_stColor)
{
    p_stMat->stColor.xR = p_stColor->xR;
    p_stMat->stColor.xG = p_stColor->xG;
    p_stMat->stColor.xB = p_stColor->xB;
    p_stMat->stColor.xA = p_stColor->xA;
    p_stMat->ulLastModified++;
}

/* 0x178090 : vitesses de défilement du premier étage et mode (aucun, défilement, décalage fixe) ; l'étage
 * demandé est ignoré. Les drapeaux lus restent dans r3 à la sortie.
 * EN: scrolling speeds of the first stage and mode (none, scrolling, fixed offset); the requested stage is
 * ignored. The flags read remain in r3 on exit. */
ubiS16 GLI_xGetMaterialTextureScrollingCoef(GLI_tdstMaterial *p_stMat, ubiS32 lStage, ubiS32 *p_lMode,
                                          MTH_tdxReal *p_xU, MTH_tdxReal *p_xV)
{
    ubiU8 ucFlags;

    *p_xU = p_stMat->a_stMultiMaterial[0].xPosU;
    *p_xV = p_stMat->a_stMultiMaterial[0].xPosV;
    ucFlags = p_stMat->a_stMultiMaterial[0].c_Flags;
    if (ucFlags & (GLI_C_ucScrollU | GLI_C_ucScrollV))
        *p_lMode = GLI_C_lScrolling;
    else if (ucFlags & GLI_C_ucShift)
        *p_lMode = GLI_C_lShift;
    else
        *p_lMode = GLI_C_lNoScrolling;
    return ucFlags;
}

/* 0x1781c0 : vitesse de défilement nulle sur un axe = décalage fixe ; f1 (xU) est rendu tel quel
 * EN: zero scrolling speed on one axis = fixed offset; f1 (xU) is returned as is */
MTH_tdxReal GLI_xSetMaterialTextureScrollingCoef(GLI_tdstMaterial *p_stMat, ubiS32 lStage, ubiS32 lUnused,
                                                 MTH_tdxReal xU, MTH_tdxReal xV)
{
    GLI_tdstMultiTextureMaterial *p_stStage = &p_stMat->a_stMultiMaterial[0];

    if (xU != 0.0f)
        p_stStage->c_Flags |= GLI_C_ucScrollU;
    else
        p_stStage->c_Flags = (ubiU8)((p_stStage->c_Flags & ~GLI_C_ucScrollU) | GLI_C_ucShift);
    p_stStage->xPosU = xU;
    if (xV != 0.0f)
        p_stStage->c_Flags |= GLI_C_ucScrollV;
    else
        p_stStage->c_Flags = (ubiU8)((p_stStage->c_Flags & ~GLI_C_ucScrollV) | GLI_C_ucShift);
    p_stStage->xPosV = xV;
    return xU;
}

/* 0x178130 : décalage fixe des coordonnées (valeur de départ et courante) ; ne fait rien si lApply est nul.
 * f1 (xU) est rendu tel quel.
 * EN: fixed offset of the coordinates (start and current value); does nothing if lApply is zero. f1 (xU) is
 * returned as is. */
MTH_tdxReal GLI_xSetMaterialTextureDecalage(GLI_tdstMaterial *p_stMat, ubiS32 lStage, ubiS32 lApply,
                                            MTH_tdxReal xU, MTH_tdxReal xV)
{
    GLI_tdstMultiTextureMaterial *p_stStage = &p_stMat->a_stMultiMaterial[0];

    if (lApply == 0)
        return xU;
    p_stStage->xCurrentPosU = xU;
    p_stStage->xPosU = xU;
    p_stStage->xCurrentPosV = xV;
    p_stStage->xPosV = xV;
    if (xU != 0.0f || xV != 0.0f)
        p_stStage->c_Flags |= GLI_C_ucShift;
    return xU;
}

/* 0x177fc0 : coupe le défilement (0 : tout, 1 : décalage fixe, 2 : défilement en U et V) ; ne fait rien si le décalage est
 * nul. L'original laisse 0.0 dans f1 si lMode != 0, sinon ne touche pas à f1 (valeur indéfinie ici).
 * EN: stops the scrolling (0: all, 1: fixed offset, 2: scrolling in U and V); does nothing if the offset is
 * zero. The original leaves 0.0 in f1 if lMode != 0, otherwise does not touch f1 (undefined value here). */
MTH_tdxReal GLI_xSetMaterialTextureScrollingOnOff(GLI_tdstMaterial *p_stMat, ubiS32 lMode)
{
    GLI_tdstMultiTextureMaterial *p_stStage = &p_stMat->a_stMultiMaterial[0];
    MTH_tdxReal xF1;

    if (lMode != 0) {
        xF1 = 0.0f;
        if (p_stStage->xPosU == 0.0f && p_stStage->xPosV == 0.0f)
            return xF1;
    }
    switch (lMode) {
    case 0:
        p_stStage->c_Flags &= (ubiU8)~(GLI_C_ucScrollU | GLI_C_ucScrollV | GLI_C_ucShift);
        break;
    case 1:
        p_stStage->c_Flags &= (ubiU8)~GLI_C_ucShift;
        break;
    case 2:
        p_stStage->c_Flags &= (ubiU8)~(GLI_C_ucScrollU | GLI_C_ucScrollV);
        break;
    }
    return xF1;
}

/* 0x177d80 */
void GLI_vLockAnimatedTexture(GLI_tdstMaterial *p_stMat)
{
    p_stMat->uiFlags |= GLI_C_uwMatLockedAnimatedTexture;
}

/* 0x177d20 */
void GLI_vUnLockAnimatedTexture(GLI_tdstMaterial *p_stMat)
{
    p_stMat->uiFlags &= (ubiU16)~GLI_C_uwMatLockedAnimatedTexture;
}

/* 0x177f60 */
ubiS32 GLI_lGetMaterialNumberOfAnimatedTexture(GLI_tdstMaterial *p_stMat)
{
    return p_stMat->lNumberOfDisplayNode;
}

/* 0x177ed0 : rang (à partir de 1) de l'image courante dans la liste des images de la texture animée
 * EN: rank (from 1) of the current image in the image list of the animated texture */
ubiS32 GLI_lGetCurrentAnimatedTextureNumber(GLI_tdstMaterial *p_stMat)
{
    GLI_tdstAnimatedTextureNode *p_stNode = p_stMat->p_stFirstAnimatedTextureNode;
    GLI_tdstAnimatedTextureNode *p_stCurrent = p_stMat->p_stActualAnimatedTextureNode;
    ubiS32 lNumber = 1;

    while (p_stNode != p_stCurrent) {
        p_stNode = p_stNode->p_stNextDisplayNode;
        lNumber++;
    }
    return lNumber;
}

/* La texture du premier étage se prête-t-elle à la multitexture optimisée ?
 * EN: Is the first stage's texture suitable for optimized multitexture? */
static ACP_tdxBool GLI_fn_bStageCanBeOptimized(GLI_tdstMultiTextureMaterial *p_stStage)
{
    ubiU8 ucOp = p_stStage->c_Operator;

    if (ucOp == GLI_C_ucTexOpModulateAlpha || ucOp == GLI_C_ucTexOpEnvironmentMap)
        return 0;
    if (p_stStage->pst_Texture == NULL)
        return 0;
    return (p_stStage->pst_Texture->lTextureCaps & TEX_C_ulCapsNoMultiTexture) == 0;
}

/* 0xf5520 : un élément dont le matériau n'a qu'un étage peut être dessiné en multitexture optimisée si la
 * liste de coordonnées de son étage n'est pas déjà fournie et si sa texture s'y prête
 * EN: an element whose material has only one stage can be drawn in optimized multitexture if the coordinate list
 * of its stage is not already provided and its texture is suitable */
void GLI_fn_vOptimizeMultiTexture(GEO_tdstElementIndexedTriangles *p_stElement, MTH_tdxReal **d_p_xVertexUV)
{
    GLI_tdstIndexedTrianglesView *p_stElem = (GLI_tdstIndexedTrianglesView *)p_stElement;
    GLI_tdstMaterial *p_stMat = p_stElem->hMaterial;
    GLI_tdstMultiTextureMaterial *p_stStage = &p_stMat->a_stMultiMaterial[0];

    if (p_stMat->ulNbTextureStages < 2
        && (d_p_xVertexUV == NULL || d_p_xVertexUV[p_stStage->ulVTSource] == NULL)
        && GLI_fn_bStageCanBeOptimized(p_stStage))
        p_stElem->ulMultiTextureMode = GLI_C_ulMultiTextureOptimized;
    else
        p_stElem->ulMultiTextureMode = GLI_C_ulMultiTextureNone;
}

/* 0xf5460 : même chose pour les personnages ; rien n'est écrit si le matériau a plusieurs étages
 * EN: same thing for characters; nothing is written if the material has several stages */
void GLI_fn_vOptimizeMultiTextureForCharacters(GEO_tdstElementIndexedTriangles *p_stElement)
{
    GLI_tdstIndexedTrianglesView *p_stElem = (GLI_tdstIndexedTrianglesView *)p_stElement;
    GLI_tdstMaterial *p_stMat = p_stElem->hMaterial;

    if (p_stMat->ulNbTextureStages >= 2)
        return;
    if (GLI_fn_bStageCanBeOptimized(&p_stMat->a_stMultiMaterial[0]))
        p_stElem->ulMultiTextureMode = GLI_C_ulMultiTextureOptimizedForCharacters;
    else
        p_stElem->ulMultiTextureMode = GLI_C_ulMultiTextureNone;
}

/* ==== Lumières ==========================================================================================
 * EN: ==== Lights ============================================================================================ */

/* 0x102d20 : allumée ? (0 ou 1). L'octet lu reste dans r3 à la sortie.
 * EN: lit? (0 or 1). The byte read remains in r3 on exit. */
ubiS16 GLI_xGetLightState(GLI_tdstLight *p_stLight, ubiS32 *p_lOnOff)
{
    ubiU8 ucOnOff = p_stLight->b_lOnOff;

    *p_lOnOff = ucOnOff != 0;
    return ucOnOff;
}

/* 0x102d80 */
void GLI_xSetLightState(GLI_tdstLight *p_stLight, ubiS32 lOnOff)
{
    p_stLight->b_lOnOff = lOnOff != 0;
}

/* 0x102930 */
ubiS32 GLI_lGetLightType(GLI_tdstLight *p_stLight)
{
    return p_stLight->lTypeOfLight;
}

/* 0x1028e0 */
void GLI_vSetLightType(GLI_tdstLight *p_stLight, ubiU16 uwType)
{
    p_stLight->lTypeOfLight = uwType;
}

/* 0x102810 */
ubiU8 GLI_ucGetObjectLighted(GLI_tdstLight *p_stLight)
{
    return p_stLight->ucObjectLighted;
}

/* 0x1027c0 */
void GLI_vSetObjectLighted(GLI_tdstLight *p_stLight, ubiU8 ucLighted)
{
    p_stLight->ucObjectLighted = ucLighted;
}

/* 0x102970 */
void GLI_vGetLightAlphas(GLI_tdstLight *p_stLight, MTH_tdxReal *p_xLittleAlpha, MTH_tdxReal *p_xBigAlpha)
{
    *p_xLittleAlpha = p_stLight->xLittleAlpha;
    *p_xBigAlpha = p_stLight->xBigAlpha;
}

/* 0x102a90 */
void GLI_vGetLightNearFar(GLI_tdstLight *p_stLight, MTH_tdxReal *p_xNear, MTH_tdxReal *p_xFar)
{
    *p_xNear = p_stLight->xNear;
    *p_xFar = p_stLight->xFar;
}

/* 0x102af0 : pour une lumière sphérique, recalcule l'atténuation : constante 1, quadratique 40 / far²
 * (10000 si far <= 0), linéaire = quadratique * (far - near)
 * EN: for a spherical light, recompute the attenuation: constant 1, quadratic 40 / far²
 * (10000 if far <= 0), linear = quadratic * (far - near) */
void GLI_vSetLightNearFar(GLI_tdstLight *p_stLight, MTH_tdxReal xNear, MTH_tdxReal xFar)
{
    p_stLight->xNear = xNear;
    p_stLight->xFar = xFar;
    if (p_stLight->lTypeOfLight != GLI_C_lSphericalLight)
        return;
    p_stLight->xAttenuation0 = 1.0f;
    if (xFar > 0.0f)
        p_stLight->xAttenuation2 = GLI_C_xAttenuationScale / (xFar * xFar);
    else
        p_stLight->xAttenuation2 = GLI_C_xNoFarAttenuation;
    p_stLight->xAttenuation1 = p_stLight->xAttenuation2 * (xFar - xNear);
}

/* 0x102730 */
MTH_tdxReal GLI_fn_xFogGetFar(GLI_tdstLight *p_stLight)
{
    return p_stLight->xFar;
}

/* 0x102770 */
MTH_tdxReal GLI_fn_xFogGetNear(GLI_tdstLight *p_stLight)
{
    return p_stLight->xNear;
}

/* 0x1026e0 */
MTH_tdxReal GLI_fn_xFogGetInfinite(GLI_tdstLight *p_stLight)
{
    return p_stLight->xLittleAlpha;
}

/* 0x102690 */
MTH_tdxReal GLI_fn_xFogGetBlendNear(GLI_tdstLight *p_stLight)
{
    return p_stLight->xBigAlpha;
}

/* 0x102640 */
MTH_tdxReal GLI_fn_xFogGetBlendFar(GLI_tdstLight *p_stLight)
{
    return p_stLight->xIntensity_Min;
}

/* 0x102c40 */
void GLI_xGetLightColor(GLI_tdstLight *p_stLight, GEO_tdstColor *p_stColor)
{
    p_stColor->xR = p_stLight->stColor.xR;
    p_stColor->xG = p_stLight->stColor.xG;
    p_stColor->xB = p_stLight->stColor.xB;
    p_stColor->xA = p_stLight->stColor.xA;
}

/* 0x102cb0 */
void GLI_xSetLightColor(GLI_tdstLight *p_stLight, GEO_tdstColor *p_stColor)
{
    p_stLight->stColor.xR = p_stColor->xR;
    p_stLight->stColor.xG = p_stColor->xG;
    p_stLight->stColor.xB = p_stColor->xB;
    p_stLight->stColor.xA = p_stColor->xA;
}

/* 0x102860 */
void GLI_xGetLightBackgroundColor(GLI_tdstLight *p_stLight, GEO_tdstColor *p_stColor)
{
    p_stColor->xR = p_stLight->stBackgroundColor.xR;
    p_stColor->xG = p_stLight->stBackgroundColor.xG;
    p_stColor->xB = p_stLight->stBackgroundColor.xB;
    p_stColor->xA = p_stLight->stBackgroundColor.xA;
}

/* 0x102b90 : copie de la transformation ; rend le double laissé dans f1 par la copie
 * EN: copy of the transformation; returns the double left in f1 by the copy */
double GLI_xSetLightMatrix(GLI_tdstLight *p_stLight, MAT_tdstTransformation *p_stMatrix)
{
    p_stLight->stMatrix.eType = p_stMatrix->eType;
    return GLI_fn_dCopyTransformationData(GLI_M_TransformationData(&p_stLight->stMatrix),
                                          GLI_M_TransformationData(p_stMatrix));
}

/* 0x1033e0 : la sphère (centre, rayon) est-elle à portée de la lumière ? Les lumières sans portée (parallèles,
 * ambiantes…) touchent tout.
 * EN: is the sphere (center, radius) within range of the light? Lights without a range (parallel,
 * ambient…) reach everything. */
ACP_tdxBool GLI_bDoesLightAffectBV(GLI_tdstLight *p_stLight, MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius)
{
    MTH4D_tdstVector *p_stPosition = &p_stLight->stMatrix.stTransformMatrix.stCol_3;
    MTH_tdxReal xDX, xDY, xDZ, xReach;

    switch (p_stLight->lTypeOfLight) {
    case GLI_C_lSphericalLight:
    case GLI_C_lHotLight:
    case GLI_C_lSphericalLightBis:
        xReach = xRadius + p_stLight->xFar;
        break;
    case GLI_C_lSphericalLightWithRadius:
        xReach = xRadius + p_stLight->xRadius;
        break;
    default:
        return 1;
    }
    xDX = p_stCenter->xX - p_stPosition->xX;
    xDY = p_stCenter->xY - p_stPosition->xY;
    xDZ = p_stCenter->xZ - p_stPosition->xZ;
    return xDX * xDX + xDY * xDY + xDZ * xDZ < xReach * xReach;
}

/* ==== Caméras ===========================================================================================
 * EN: ==== Cameras =========================================================================================== */

/* 0x173810 */
void GLI_fn_vSetCameraMirrorMode(GLI_tdstCamera *p_stCam, ubiU8 ucMirrored)
{
    p_stCam->bCameraIsMirrored = ucMirrored;
}

/* 0x173a50 */
void GLI_xGetCameraAspectAndRatio(GLI_tdstCamera *p_stCam, MTH_tdxReal *p_xAspect, MTH_tdxReal *p_xRatio)
{
    *p_xAspect = p_stCam->xAlphaX;
    *p_xRatio = p_stCam->xRatio;
}

/* 0x173ab0 : f1 (xAspect) est rendu tel quel | EN: f1 (xAspect) is returned as is */
MTH_tdxReal GLI_xSetCameraAspectAndRatio(GLI_tdstCamera *p_stCam, MTH_tdxReal xAspect, MTH_tdxReal xRatio)
{
    p_stCam->xAlphaX = xAspect;
    p_stCam->xRatio = xRatio;
    p_stCam->xAlphaY = xAspect * xRatio;
    return xAspect;
}

/* 0x173a00 : f1 (xRatio) est rendu tel quel | EN: f1 (xRatio) is returned as is */
MTH_tdxReal GLI_xSetCameraRatio(GLI_tdstCamera *p_stCam, MTH_tdxReal xRatio)
{
    p_stCam->xRatio = xRatio;
    p_stCam->xAlphaY = p_stCam->xAlphaX * xRatio;
    return xRatio;
}

/* 0x173c90 : le plan proche demandé est ignoré (toujours 0.25) ; plan lointain par défaut si 0
 * EN: the requested near plane is ignored (always 0.25); default far plane if 0 */
MTH_tdxReal GLI_xSetCameraNearFar(GLI_tdstCamera *p_stCam, MTH_tdxReal xNear, MTH_tdxReal xFar)
{
    p_stCam->xNear = GLI_C_xDefaultNear;
    if (xFar == 0.0f)
        p_stCam->xFar = GLI_C_xDefaultFar;
    else
        p_stCam->xFar = xFar;
    return GLI_C_xDefaultNear;
}

/* 0x173bd0 : rend le double laissé dans f1 par la copie | EN: returns the double left in f1 by the copy */
double GLI_xGetCameraMatrix(GLI_tdstCamera *p_stCam, MAT_tdstTransformation *p_stMatrix)
{
    p_stMatrix->eType = p_stCam->stMatrix.eType;
    return GLI_fn_dCopyTransformationData(GLI_M_TransformationData(p_stMatrix),
                                          GLI_M_TransformationData(&p_stCam->stMatrix));
}

/* 0x173b10 */
double GLI_xSetCameraMatrix(GLI_tdstCamera *p_stCam, MAT_tdstTransformation *p_stMatrix)
{
    p_stCam->stMatrix.eType = p_stMatrix->eType;
    return GLI_fn_dCopyTransformationData(GLI_M_TransformationData(&p_stCam->stMatrix),
                                          GLI_M_TransformationData(p_stMatrix));
}

/* 0x173d00 : copie champ par champ, avec les mêmes groupes de lectures et d'écritures que l'original
 * EN: field-by-field copy, with the same groups of reads and writes as the original */
void GLI_vCopyCamera(GLI_tdstCamera *p_stDst, GLI_tdstCamera *p_stSrc)
{
    p_stDst->lCameraMode = p_stSrc->lCameraMode;
    {
        /* eType, matrice et échelle : 21 mots copiés par paires (lwz, lwz, stw, stw), la première paire étant
         * (eType, premier flottant) et le dernier mot copié seul
         * EN: eType, matrix and scale: 21 words copied in pairs (lwz, lwz, stw, stw), the first pair being
         * (eType, first float) and the last word copied alone */
        MTH_tdxReal *a20_xDst = GLI_M_TransformationData(&p_stDst->stMatrix);
        MTH_tdxReal *a20_xSrc = GLI_M_TransformationData(&p_stSrc->stMatrix);
        ubiU32 ul0 = p_stSrc->stMatrix.eType;
        ubiU32 ul1 = R3_FloatBits(a20_xSrc[0]);
        int i;

        p_stDst->stMatrix.eType = ul0;
        a20_xDst[0] = R3_BitsFloat(ul1);
        for (i = 1; i < 19; i += 2) {
            ul0 = R3_FloatBits(a20_xSrc[i]);
            ul1 = R3_FloatBits(a20_xSrc[i + 1]);
            a20_xDst[i] = R3_BitsFloat(ul0);
            a20_xDst[i + 1] = R3_BitsFloat(ul1);
        }
        a20_xDst[19] = R3_BitsFloat(R3_FloatBits(a20_xSrc[19]));
    }
    p_stDst->xAlphaX = p_stSrc->xAlphaX;
    p_stDst->xAlphaY = p_stSrc->xAlphaY;
    p_stDst->xNear = p_stSrc->xNear;
    p_stDst->xFar = p_stSrc->xFar;
    p_stDst->xScreen = p_stSrc->xScreen;
    GLI_M_Copy2DVertex(&p_stDst->stScale, &p_stSrc->stScale);
    GLI_M_Copy2DVertex(&p_stDst->stTrans, &p_stSrc->stTrans);
    p_stDst->xXProjectionRatio = p_stSrc->xXProjectionRatio;
    p_stDst->xYProjectionRatio = p_stSrc->xYProjectionRatio;
    GLI_M_CopyVector(&p_stDst->stNormPlaneLeft, &p_stSrc->stNormPlaneLeft);
    p_stDst->xDistPlaneLeft = p_stSrc->xDistPlaneLeft;
    GLI_M_CopyVector(&p_stDst->stNormPlaneRight, &p_stSrc->stNormPlaneRight);
    p_stDst->xDistPlaneRight = p_stSrc->xDistPlaneRight;
    GLI_M_CopyVector(&p_stDst->stNormPlaneUp, &p_stSrc->stNormPlaneUp);
    p_stDst->xDistPlaneUp = p_stSrc->xDistPlaneUp;
    GLI_M_CopyVector(&p_stDst->stNormPlaneDown, &p_stSrc->stNormPlaneDown);
    p_stDst->xDistPlaneDown = p_stSrc->xDistPlaneDown;
    p_stDst->xRatio = p_stSrc->xRatio;
    p_stDst->ucCameraTransparency = p_stSrc->ucCameraTransparency;
    p_stDst->xTranspDist = p_stSrc->xTranspDist;
    p_stDst->bCameraIsMirrored = p_stSrc->bCameraIsMirrored;
}

/* ==== Sommets ===========================================================================================
 * EN: ==== Vertices ========================================================================================== */

/* 0x127ef0 : la face (A, B, C) est-elle tournée à l'opposé de la direction ? Vrai si
 * ((B - A) ^ (C - B)) . D <= 0 (ou NaN).
 * EN: is the face (A, B, C) turned away from the direction? True if
 * ((B - A) ^ (C - B)) . D <= 0 (or NaN). */
ACP_tdxBool GLI_bTestFaceOrientation(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, MTH3D_tdstVector *p_stC,
                                     MTH3D_tdstVector *p_stDirection)
{
    MTH_tdxReal xABX = p_stB->xX - p_stA->xX, xABY = p_stB->xY - p_stA->xY, xABZ = p_stB->xZ - p_stA->xZ;
    MTH_tdxReal xBCX = p_stC->xX - p_stB->xX, xBCY = p_stC->xY - p_stB->xY, xBCZ = p_stC->xZ - p_stB->xZ;
    MTH_tdxReal xNX = R3_FMS(xABY, xBCZ, xABZ * xBCY);
    MTH_tdxReal xNY = R3_FMS(xABZ, xBCX, xABX * xBCZ);
    MTH_tdxReal xNZ = R3_FMS(xABX, xBCY, xABY * xBCX);
    MTH_tdxReal xDot = R3_FMA(xNZ, p_stDirection->xZ, R3_FMA(xNX, p_stDirection->xX, xNY * p_stDirection->xY));

    return !(xDot > 0.0f);
}


/* 0x1294a0 : projette lNb points sur l'écran de la caméra (perspective ou orthographique). Rend dans f1 la
 * dernière valeur intermédiaire de l'original ; si rien n'est projeté, f1 n'est pas touché (indéfini ici).
 * EN: project lNb points onto the camera screen (perspective or orthographic). Returns in f1 the
 * last intermediate value of the original; if nothing is projected, f1 is not touched (undefined here). */
MTH_tdxReal GLI_xSerialProjection(GLI_tdstCamera *p_stCam, ubiS32 lNb, MTH4D_tdstVector *p_stIn,
                                  GLI_tdstAligned2DVector *p_stOut)
{
    ubiS32 lMode = p_stCam->lCameraMode;
    GLI_tdstAligned2DVector *p_stEnd = p_stOut + lNb;
    MTH_tdxReal xOoZ, xScale, xF1;
    ubiS32 i;

    if (lMode == GLI_C_lPerspectiveCamera || lMode == GLI_C_lPerspectiveCameraBis) {
        for (; p_stOut < p_stEnd; p_stIn++, p_stOut++) {
            /* division en double précision puis arrondi (fdiv + frsp), comme l'original
             * EN: double-precision division then rounding (fdiv + frsp), like the original */
            xOoZ = (MTH_tdxReal)(1.0 / (double)p_stIn->xZ);
            p_stOut->xOoZ = xOoZ * GLI_C_xOoZScale;
            xScale = p_stCam->xScreen * xOoZ;
            p_stOut->xX = R3_FMA(xScale, p_stIn->xX * p_stCam->stScale.xX, p_stCam->stTrans.xX);
            xF1 = p_stIn->xY * p_stCam->stScale.xY;
            p_stOut->xY = R3_FMA(xScale, xF1, p_stCam->stTrans.xY);
        }
    } else if (lMode == GLI_C_lOrthoCamera || lMode == GLI_C_lOrthoCameraBis) {
        for (i = 0; i < lNb; i++) {
            p_stOut[i].xOoZ = 1.0f;
            p_stOut[i].xX = R3_FMA(p_stCam->stScale.xX, p_stIn[i].xX, p_stCam->stTrans.xX);
            xF1 = p_stIn[i].xY;
            p_stOut[i].xY = R3_FMA(p_stCam->stScale.xY, xF1, p_stCam->stTrans.xY);
        }
    }
    return xF1;
}

/* ==== Jeux visuels (niveaux de détail) ==================================================================
 * EN: ==== Visual sets (levels of detail) ==================================================================== */

/* 0x12cab0 */
ubiS32 GLI_lGetVisualSetNumbertOfLOD(GEO_tdstVisualSet *p_stVisualSet)
{
    return p_stVisualSet->xNbLodDefinitions;
}

/* 0x12c150 : éclairage précalculé n° ucIndex, NULL s'il n'existe pas
 * EN: precomputed lighting #ucIndex, NULL if it does not exist */
void *GLI_hGetRLI(GEO_tdstVisualSet *p_stVisualSet, ubiU8 ucIndex)
{
    if (ucIndex < p_stVisualSet->lNumberOfRLI)
        return p_stVisualSet->d_hRLI[ucIndex];
    return NULL;
}

/* 0x12c9f0 : objet du niveau de détail correspondant à la distance (dernier niveau dont le seuil suivant
 * n'est pas dépassé) ; NULL si le jeu n'est pas de type LOD
 * EN: object of the level of detail matching the distance (last level whose next threshold
 * is not exceeded); NULL if the set is not of LOD type */
void *GLI_hGetVisualSetGeometricForADistance(GEO_tdstVisualSet *p_stVisualSet, MTH_tdxReal xDistance)
{
    ubiS32 lLod;

    if (p_stVisualSet->xType != GEO_C_xVisualSetLOD)
        return NULL;
    for (lLod = 0; lLod < p_stVisualSet->xNbLodDefinitions - 1; lLod++)
        if (p_stVisualSet->d_xThresholdsTable[lLod + 1] > xDistance)
            break;
    return p_stVisualSet->d_p_stLodDefinitions[lLod];
}

/* 0x12cb00 : seuil et objet du niveau lLod ; hors jeu LOD, la liste pointe sur des descripteurs dont le
 * premier champ est l'objet
 * EN: threshold and object of level lLod; outside a LOD set, the list points to descriptors whose
 * first field is the object */
void GLI_vGetVisualSetLOD(GEO_tdstVisualSet *p_stVisualSet, ubiS32 lLod, MTH_tdxReal *p_xThreshold,
                          GEO_tdstGeometricObject **p_hObject)
{
    if (lLod >= p_stVisualSet->xNbLodDefinitions)
        return;
    *p_xThreshold = p_stVisualSet->d_xThresholdsTable[lLod];
    if (p_stVisualSet->xType == GEO_C_xVisualSetLOD)
        *p_hObject = p_stVisualSet->d_p_stLodDefinitions[lLod];
    else
        *p_hObject = *(GEO_tdstGeometricObject **)p_stVisualSet->d_p_stLodDefinitions[lLod];
}

/* Nombre de tours des boucles de l'original « pour p de d_Début à d_Début + lNb » (pas ulStride octets) : la fin
 * est calculée modulo 2^32 et comparée sans signe au début (adresses 32 bits du Mac). En C, la comparaison de
 * pointeurs supposerait au contraire que la fin ne déborde pas.
 * EN: Iteration count of the original's loops "for p from d_Début to d_Début + lNb" (not ulStride bytes): the end
 * is computed modulo 2^32 and compared unsigned with the start (Mac 32-bit addresses). In C, pointer
 * comparison would instead assume that the end does not overflow. */
static ubiU32 GLI_fn_ulNbLoopIterations(const void *p_vBegin, ubiS32 lNb, ubiU32 ulStride)
{
    ubiU32 ulBegin = (ubiU32)(unsigned long)p_vBegin;
    ubiU32 ulEnd = ulBegin + (ubiU32)lNb * ulStride;

    if (!(ulBegin < ulEnd))
        return 0;
    return (ulEnd + (ulStride - 1) - ulBegin) / ulStride;
}

/* ######################################################################################################
 * Vague 2 : petits accesseurs de l'état global (grosses globales, réglages du pilote,
 * effet sinusoïdal, contour, barres de vie) et enveloppes d'appels.
 * ######################################################################################################
 * EN: ######################################################################################################
 * Wave 2: small accessors of the global state (big globals, driver settings,
 * sine effect, outline, health bars) and call wrappers.
 * ###################################################################################################### */

/* Alpha global rendu sur 0..255 | EN: Global alpha returned on 0..255 */
#define GLI_C_xAlphaToByte 255.0f
#define GLI_C_xByteToAlpha 0.003921568859368563f   /* 1/255 arrondi en simple précision
                                                    * EN: 1/255 rounded to single precision */
#define GLI_C_xMaxCyclingDT 167.0f                 /* pas de temps maximal des textures cycliques
                                                    * EN: maximum time step of cyclic textures */

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned) : négatif -> 0,
 * >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature.
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned): negative -> 0,
 * >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation. */
static ubiU32 GLI_fn_ulFloatToU32(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* ==== Grosses globales ==================================================================================
 * EN: ==== Big globals ======================================================================================= */

/* 0x4580 */
void GLI_fn_vResetBigGlobalCamera(void)
{
    GLI_BIG_GLOBALS->p_stCurrentCamera = NULL;
}

/* 0x45d0 : active (mode 3) ou coupe le dessin du miroir | EN: enable (mode 3) or disable mirror drawing */
void GLI_fn_vDrawMirror(ubiS32 bDraw)
{
    GLI_BIG_GLOBALS->lDrawMirrorMode = bDraw != 0 ? GLI_C_lDrawMirrorOn : 0;
}

/* 0x4690 */
void GLI_fn_vSetLightMap(GLI_tdstTexture *p_stTexture)
{
    GLI_BIG_GLOBALS->p_stLightMap = p_stTexture;
}

/* 0x119d50 */
void GLI_xSetRLILightMapUForNextObjectToDraw(MTH_tdxReal *d_xU)
{
    GLI_BIG_GLOBALS->d_xRLILightMapU = d_xU;
}

/* 0x115a10 */
void GLI_fn_vResetGliBigGlobalCurrentElementIndex(void)
{
    GLI_BIG_GLOBALS->xCurrentElementIndex = 0;
}

/* 0x125610 */
void GLI_vFogOn(void)
{
    GLI_BIG_GLOBALS->bFogIsOn = 1;
}

/* 0x1255b0 : relit le pointeur des grosses globales avant chaque écriture, comme l'original
 * EN: reread the big globals pointer before each write, like the original */
void GLI_vFogOff(void)
{
    GLI_BIG_GLOBALS->p_stAppliedFogParams = NULL;
    GLI_BIG_GLOBALS->p_stFogParams = NULL;
    GLI_BIG_GLOBALS->bFogIsOn = 0;
}

/* 0x128fd0 */
float GLI_fGetGlobalAlpha_Normalized(void)
{
    return GLI_BIG_GLOBALS->xGlobalAlpha;
}

/* 0x129020 : alpha global sur 0..255 (rendu dans f1 malgré le préfixe v)
 * EN: global alpha on 0..255 (returned in f1 despite the v prefix) */
float GLI_vGetGlobalAlpha(void)
{
    return GLI_C_xAlphaToByte * GLI_BIG_GLOBALS->xGlobalAlpha;
}

/* ==== Réglages du pilote ================================================================================
 * EN: ==== Driver settings =================================================================================== */

/* 0x125430 */
ubiS32 GLI_fn_lDisplayModeBPP(void)
{
    return GLI_g_stDisplayModeConfig.lBPP;
}

/* 0x125470 */
ubiS32 GLI_fn_lDisplayModeHeight(void)
{
    return GLI_g_stDisplayModeConfig.lHeight;
}

/* 0x1254b0 */
ubiS32 GLI_fn_lDisplayModeWidth(void)
{
    return GLI_g_stDisplayModeConfig.lWidth;
}

/* 0x1254f0 */
ubiS32 GLI_fn_lIsFullScreenMode(void)
{
    return GLI_g_stDisplayModeConfig.bFullScreen;
}

/* 0xffde0 */
void GLI_fn_vSetCompressTexture(ubiS32 lCompress)
{
    GLI_g_stDisplayModeConfig.bCompressTexture = (ubiU8)lCompress;
}

/* 0xffe20 */
void GLI_fn_vSetAdapter(ubiS32 lAdapter)
{
    GLI_g_stDisplayModeConfig.lAdapter = lAdapter;
}

/* 0xffe60 */
void GLI_fn_vSetTriLinearWanted(ubiU8 bWanted)
{
    GLI_g_stDisplayModeConfig.bTriLinearWanted = bWanted;
}

/* 0xffea0 */
void GLI_fn_vSetTnLWanted(ubiU8 bWanted)
{
    GLI_g_stDisplayModeConfig.bTnLWanted = bWanted;
}

/* 0x100f30 : ferme le pilote puis libère l'environnement 3D | EN: close the driver then free the 3D environment */
void GLI_DRV_vCloseDriver(void)
{
    GLI_g_bDriverIsOpen = 0;
    GLI_fn_hRelease3DEnvironment();
}

/* ==== Lumières du viewport ==============================================================================
 * EN: ==== Viewport lights =================================================================================== */

/* 0x103350 : ajoute la lumière à la liste (50 au plus ; au-delà, ignorée)
 * EN: add the light to the list (50 at most; beyond that, ignored) */
void GLI_vAddLightToViewport(GLD_tdstViewportAttributes *p_stVpt, GLI_tdstLight *p_stLight)
{
    ubiS32 lNb = GLI_g_lNbLightsInViewport;

    (void)p_stVpt;
    if (lNb == GLI_C_lMaxLightsInViewport)
        return;
    GLI_g_lNbLightsInViewport = lNb + 1;
    GLI_g_a_p_stLightsInViewport[lNb] = p_stLight;
}

/* 0x103200 : allume ou éteint toutes les lumières de la liste | EN: turn all the lights of the list on or off */
void GLI_xSetViewportLightsOnOff(ubiU8 ucOnOff)
{
    ubiS32 i;

    for (i = 0; i < GLI_g_lNbLightsInViewport; i++)
        GLI_g_a_p_stLightsInViewport[i]->bValid = ucOnOff;
}

/* 0x103270 */
void GLI_vClearListOfLightInViewport(GLD_tdstViewportAttributes *p_stVpt)
{
    (void)p_stVpt;
    GLI_g_lNbLightsInViewport = 0;
}

/* 0x1032e0 : retire les ulNb dernières lumières (le compte ne descend pas sous 0)
 * EN: remove the last ulNb lights (the count does not go below 0) */
void GLI_vPopLightsInViewport(GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulNb)
{
    ubiS32 lNb = GLI_g_lNbLightsInViewport - (ubiS32)ulNb;

    (void)p_stVpt;
    GLI_g_lNbLightsInViewport = lNb;
    if (lNb < 0)
        GLI_g_lNbLightsInViewport = 0;
}

/* 0x103520 */
void GLI_vSetLightActivityForChar(ubiS32 lLight, ubiU8 ucActive)
{
    GLI_g_a_ucLightActivityForChar[lLight] = ucActive;
}

/* ==== Divers ============================================================================================
 * EN: ==== Miscellaneous ===================================================================================== */

/* 0x12b860 */
void GLI_TEX_vSignalCurrentMemoryChannel(ubiU8 ucChannel)
{
    GLI_g_ulTEXCurrentMemoryChannel = ucChannel;
}

/* 0x4630 */
void GLI_vSignalCurrentMemoryChannel(ubiU8 ucChannel)
{
    GLI_TEX_vSignalCurrentMemoryChannel(ucChannel);
}

/* 0x11a080 */
ubiU8 GLI_GetSendingACharacter(void)
{
    return GLI_g_bSendingACharacter;
}

/* 0x11a0c0 */
void GLI_vSetSendingACharacter(ubiU8 bSending)
{
    GLI_g_bSendingACharacter = bSending;
}

/* 0x119db0 : l'objet n'est pas utilisé | EN: the object is not used */
void GLI_xSetRLIForNextObjectToDraw(ISI_tdstColor_GLI *p_stRLI, GEO_tdstGeometricObject *p_stObj)
{
    (void)p_stObj;
    GLI_g_p_stRLIForNextObject = p_stRLI;
}

/* 0x1250b0 */
void GLI_fn_vInitInstantFadeIn(ubiU32 ulParam)
{
    GLI_g_ulInstantFadeInParam = ulParam;
    GLI_g_ulInstantFadeInCounter = 0;
}

/* 0x1266a0 */
char *GLI_fn_szGetPathOfTexture(void)
{
    return GLI_g_szPathOfTexture;
}

/* 0x128100 */
void GLI_vSetDynShadowState(ubiU8 ucState)
{
    GLI_g_ucDynShadowState = ucState;
}

/* 0xedfc0 */
void *GLI_fn_hGetTextureForRendering(void)
{
    return GLI_g_hTextureForRendering;
}

/* 0x1293d0 */
void GLI_vSetOutlineMode(ubiU8 ucMode, ubiU32 ulColor, float fWidth)
{
    GLI_g_ucOutlineMode = ucMode;
    GLI_g_ulOutlineColor = ulColor;
    GLI_g_xOutlineWidth = fWidth;
}

/* 0x107600 : alpha nul : barres cachées | EN: zero alpha: bars hidden */
void GLI_vDesinitBigBossLifeBars(void)
{
    GLI_g_ulBigBossLifeBarsAlpha = 0;
}

/* 0x1076f0 */
void GLI_vDesinitLifeBars(void)
{
    GLI_g_ulLifeBarsAlpha = 0;
}


/* ==== Effet sinusoïdal ==================================================================================
 * EN: ==== Sine effect ======================================================================================= */

/* 0x12a370 */
void GLI_fn_vSetSinusPreMultiplier(MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ)
{
    GLI_g_xSinusPreMultiplierX = xX;
    GLI_g_xSinusPreMultiplierY = xY;
    GLI_g_xSinusPreMultiplierZ = xZ;
}

/* 0x12a670 : copie par mots ; r3 garde l'adresse passée, que le banc compare (préfixe « fn_ » sans type)
 * EN: word copy; r3 keeps the address passed in, which the test bench compares ("fn_" prefix without a type) */
MTH3D_tdstVector *GLI_fn_SinusEffect_vSetAmplitude(MTH3D_tdstVector *p_stAmplitude)
{
    R3_CopyWord(&GLI_g_stSinusAmplitude.xX, &p_stAmplitude->xX);
    R3_CopyWord(&GLI_g_stSinusAmplitude.xY, &p_stAmplitude->xY);
    R3_CopyWord(&GLI_g_stSinusAmplitude.xZ, &p_stAmplitude->xZ);
    return p_stAmplitude;
}

/* 0x12a6e0 */
void GLI_fn_SinusEffect_vSetFreqRLI(ubiS32 lX, ubiS32 lY, ubiS32 lZ)
{
    GLI_g_a3_lSinusFreqRLI[0] = lX;
    GLI_g_a3_lSinusFreqRLI[1] = lY;
    GLI_g_a3_lSinusFreqRLI[2] = lZ;
}

/* 0x12a730 */
void GLI_fn_SinusEffect_vSetFreqMesh(ubiS32 lX, ubiS32 lY, ubiS32 lZ)
{
    GLI_g_a3_lSinusFreqMesh[0] = lX;
    GLI_g_a3_lSinusFreqMesh[1] = lY;
    GLI_g_a3_lSinusFreqMesh[2] = lZ;
}

/* 0x12a780 : bit 0 des drapeaux | EN: bit 0 of the flags */
ubiS8 GLI_fn_SinusEffect_cIsSecondViewportAffected(void)
{
    return (ubiS8)(GLI_g_ucSinusEffectFlag & 1);
}

/* 0x12a7e0 */
ubiU8 GLI_fn_SinusEffect_vGetFlag(void)
{
    return GLI_g_ucSinusEffectFlag;
}

/* 0x12a860 */
ubiU8 GLI_fn_SinusEffect_vGetState(void)
{
    return GLI_g_ucSinusEffectState;
}

/* ==== Enveloppes ========================================================================================
 * EN: ==== Wrappers ========================================================================================== */

/* 0x12b350 */
void GLI_vFreeTemporaryTexture(GLI_tdstTexture *p_stTexture)
{
    HMU_fn_vFree((void **)&p_stTexture, 1);
}

/* 0x1788a0 */
void GLI_xDeleteMaterial(GLI_tdstMaterial *p_stMat)
{
    HMU_fn_vFree((void **)&p_stMat, 0);
}

/* 0xff1d0 */
void GLI_vReleasePicture(void)
{
    HMU_fn_vFree(&GLI_g_stPicture.p_vData, 1);
}

/* 0x12b510 */
void GLI_fn_vCloseBigFileTextures(void)
{
    FIL_fn_vCloseConcatFile(&GLI_g_p_stBigFileTextures);
}

/* 0xffcc0 */
void GLI_vDisplayWorldTriangle(GLD_tdstViewportAttributes *p_stVpt, float (*a3_xPoints)[3], float (*a2_xUV)[2],
                               void *p_vMaterial)
{
    GLI_DX8_vDisplayWorldTriangle(p_stVpt, a3_xPoints, a2_xUV, p_vMaterial);
}

/* 0x11ae20 */
void GLI_vApplyChangesToObjectVertices(GEO_tdstGeometricObject *p_stObj, ubiU8 ucFlags)
{
    GLI_DX8_vApplyChangesToVerticesOfObject(p_stObj, ucFlags);
}

/* 0x118e40 : le dernier paramètre est ignoré | EN: the last parameter is ignored */
void GLI_xSendObjectToViewportWithLightsFlag(GLD_tdstViewportAttributes *p_stVpt, GEO_tdstGeometricObject *p_stObj,
                                             ubiS32 lDrawMask, ubiU32 ulFlags)
{
    (void)ulFlags;
    GLI_xSendObjectToViewportWithLights(p_stVpt, p_stObj, lDrawMask);
}

/* ==== Vague 2, suite ===================================================================================
 * EN: ==== Wave 2, continued ================================================================================ */

/* 0x4a10 : ferme GLI (état 3 pendant la fermeture du pilote) | EN: close GLI (state 3 while the driver is closing) */
void GLI_vCloseGli(void)
{
    if (GLI_g_lIsGliInit != 1)
        return;
    GLI_fn_vReleaseTextureForBlit();
    GLI_g_lIsGliInit = 3;
    GLI_DRV_vCloseDriver();
    GLI_g_lIsGliInit = 0;
}

/* 0x4cd0 : met ou enlève des bits d'options d'effets | EN: set or clear effect option bits */
void GLI_vSetSFXOption(ubiU32 ulOptions, ubiS32 bSet)
{
    if (bSet)
        GLI_BIG_GLOBALS->ulSFXOptions |= ulOptions;
    else
        GLI_BIG_GLOBALS->ulSFXOptions &= ~ulOptions;
}

/* 0xfb2a0 : brouillard allumé et paramètres demandés différents de ceux déjà transmis : les transmet au pilote
 * EN: fog on and requested parameters differ from those already sent: send them to the driver */
void GLI_DRV_vComputeFogEffect(void)
{
    GLI_tdstInternalGlobalValues *p_stGlobals = GLI_BIG_GLOBALS;

    if (p_stGlobals->bFogIsOn == 0)
        return;
    if (p_stGlobals->p_stAppliedFogParams == p_stGlobals->p_stFogParams)
        return;
    GLI_vSetFogParams(p_stGlobals->p_stFogParams);
    GLI_BIG_GLOBALS->p_stAppliedFogParams = GLI_BIG_GLOBALS->p_stFogParams;
}

/* 0x129070 : alpha global, borné à [0, 1] | EN: global alpha, clamped to [0, 1] */
void GLI_vSetGlobalAlpha_Normalized(float fAlpha)
{
    if (fAlpha > 1.0f)
        GLI_BIG_GLOBALS->xGlobalAlpha = 1.0f;
    else if (fAlpha < 0.0f)
        GLI_BIG_GLOBALS->xGlobalAlpha = 0.0f;
    else
        GLI_BIG_GLOBALS->xGlobalAlpha = fAlpha;
}

/* 0x129100 : alpha global donné sur 0..255 | EN: global alpha given on 0..255 */
void GLI_vSetGlobalAlpha(float fAlpha)
{
    if (fAlpha > GLI_C_xAlphaToByte)
        GLI_BIG_GLOBALS->xGlobalAlpha = 1.0f;
    else if (fAlpha < 0.0f)
        GLI_BIG_GLOBALS->xGlobalAlpha = 0.0f;
    else
        GLI_BIG_GLOBALS->xGlobalAlpha = GLI_C_xByteToAlpha * fAlpha;
}

/* 0x111dc0 : rafraîchit la texture animée d'un matériau qui a plusieurs images ; rend toujours 0
 * EN: refresh the animated texture of a material that has several images; always returns 0 */
ubiS32 GLI_xRefreshAnimatedTextureIfNeeded(GLI_tdstMaterial *p_stMat)
{
    if (p_stMat == NULL)
        return 0;
    if (p_stMat->lNumberOfDisplayNode > 1) {
        GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = p_stMat;
        GLI_xRefreshAnimatedTexture(p_stMat);
    }
    return 0;
}

/* 0x1157a0 : libère les tampons des volumes d'ombre | EN: free the shadow volume buffers */
void GLI_fn_vDeleteVertexBufferForShadowVol(void)
{
    if (GLI_g_p_stVertexBufferForShadowVol != NULL) {
        GLI_DX8_vFreeVertexBufferForShadowVol(GLI_g_p_stVertexBufferForShadowVol);
        GLI_g_p_stVertexBufferForShadowVol = NULL;
    }
    if (GLI_g_p_stIndexBufferForShadowVol != NULL) {
        GLI_DX8_vFreeIndexBufferForShadowVol(GLI_g_p_stIndexBufferForShadowVol);
        GLI_g_p_stIndexBufferForShadowVol = NULL;
    }
}

/* 0x1165d0 : ajoute une lumière au jeu courant (8 au plus) | EN: add a light to the current set (8 at most) */
void GLI_DX8_vAddLightInCurrentLightSet(GLI_tdstLight *p_stLight)
{
    GLI_tdstLightSet *p_stSet = GLI_BIG_GLOBALS->p_stZList->p_stCurrentLightSet;
    ubiU8 ucNb = p_stSet->ucNbLights;

    if (ucNb >= GLI_C_lMaxLightsInSet)
        return;
    p_stSet->ucNbLights = ucNb + 1;
    p_stSet->a_p_stLights[ucNb] = p_stLight;
}

/* 0x116570 */
void GLI_DX8_vSetAmbientInCurrentLightSet(ubiU32 ulColor)
{
    GLI_BIG_GLOBALS->p_stZList->p_stCurrentLightSet->ulAmbientColor = ulColor;
}

/* 0x116900 */
void GLI_v_AddNodeInZList(void *p_vNode, ubiU32 ulZ, ubiS32 lType)
{
    GLI_v_AddNodeInList(p_vNode, ulZ, GLI_BIG_GLOBALS->p_stZList, lType);
}

/* 0x1287d0 : mémorise un modificateur (100 au plus) ; 0 si la liste est pleine
 * EN: store a modifier (100 at most); 0 if the list is full */
ACP_tdxBool GLI_fn_bAddModifierInList(void *p_vData, ubiU32 ulType)
{
    ubiU32 ulNb = GLI_g_ulNbModifiers;
    GLI_tdstModifier *p_stModifier;
    GLI_tdstInternalGlobalValues *p_stGlobals;

    if (ulNb >= GLI_C_lMaxModifiers)
        return 0;
    p_stModifier = &GLI_g_a_stModifiers[ulNb];
    p_stModifier->ulType = ulType;
    p_stModifier->p_vData = p_vData;
    p_stGlobals = GLI_BIG_GLOBALS;
    p_stModifier->p_stMatrixData = &p_stGlobals->p_stCurrentMatrix->stTransformMatrix;
    p_stModifier->p_stObject = p_stGlobals->p_stCurrentObject;
    p_stModifier->p_stMatrix = p_stGlobals->p_stCurrentMatrix;
    GLI_g_ulNbModifiers = ulNb + 1;
    return 1;
}

/* 0x126a00 : remet à zéro les compteurs des ombres dynamiques (si le stencil existe)
 * EN: reset the dynamic shadow counters (if the stencil exists) */
void GLI_fn_vReInitDynamicShadows(void)
{
    if (!GLI_g_bStencilAvailable)
        return;
    GLI_fn_vClearStencilBuffer();
    GLI_g_ulDynShadowCounter1 = 0;
    GLI_g_ulNbShadowFaces = 0;
    GLI_g_ulDynShadowCounter3 = 0;
    GLI_g_ulDynShadowCounter4 = 0;
    GLI_g_ulNbModifiers = 0;
}

/* 0x12b7f0 : décharge du pilote puis libère les textures du canal
 * EN: unload from the driver then free the channel's textures */
void GLI_TEX_vKillMemoryChannel(ubiU8 ucChannel)
{
    GLI_DRV_vUnLoadTexturesInChannel(ucChannel);
    GLI_fn_vUnallocTextureInChannel(ucChannel);
}

/* 0x12c0a0 : mélange de deux éclairages précalculés du jeu visuel ; NULL si un index est hors liste
 * EN: blend of two precomputed lightings of the visual set; NULL if an index is out of the list */
void *GLI_hComputeBlendRLI(GEO_tdstVisualSet *p_stVisualSet, ubiU8 ucRLI1, ubiU8 ucRLI2, ubiS16 xLevel,
                           float fBlend)
{
    if (ucRLI1 >= p_stVisualSet->lNumberOfRLI || ucRLI2 >= p_stVisualSet->lNumberOfRLI)
        return NULL;
    return ISI_hComputeBlendRLI(p_stVisualSet->d_hRLI[ucRLI1], p_stVisualSet->d_hRLI[ucRLI2], xLevel, fBlend);
}

/* 0x173860 : caméra d'une fenêtre de rendu (inchangée si la fenêtre n'existe pas)
 * EN: camera of a rendering window (unchanged if the window does not exist) */
void GLI_xGetViewportCamera(ubiS16 hDev, ubiS16 hVpt, GLI_tdstCamera **p_p_stCam)
{
    union {
        GLD_tdstViewportAttributes st;
        ubiU8 a_ucRaw[0x70];   /* GLD_bGetViewportAttributes copie 0x70 octets
                                * EN: GLD_bGetViewportAttributes copies 0x70 bytes */
    } uVpt;

    if (GLD_bGetViewportAttributes(hDev, hVpt, &uVpt.st))
        *p_p_stCam = (GLI_tdstCamera *)uVpt.st.p_vSpecificToXD->p_stCam;
}

/* 0x177ca0 : avance l'horloge des textures cycliques (pas mémorisé borné à 167)
 * EN: advance the cyclic texture clock (stored step capped at 167) */
void GLI_vRefreshAllCyclingTextures(float fDT)
{
    float fBoundedDT = GLI_C_xMaxCyclingDT;
    float fTime;
    ubiU32 ulFrame;

    if (fDT < fBoundedDT)
        fBoundedDT = fDT;
    fTime = GLI_g_xCyclingTexturesTime;
    ulFrame = GLI_g_ulCyclingTexturesFrame;
    GLI_g_xCyclingTexturesLastDT = fBoundedDT;
    GLI_g_ulCyclingTexturesFrame = ulFrame + 1;
    GLI_g_xCyclingTexturesTime = fTime + fDT;
}

/* Prépare une lumière interne allumée, de couleur stColor (alpha nul), éclairant les objets de type 2
 * EN: Prepare a lit internal light, of color stColor (zero alpha), lighting type 2 objects */
static void GLI_fn_vInitInternalLight(GLI_tdstLight *p_stLight, MTH3D_tdstVector *p_stColor)
{
    p_stLight->b_lOnOff = 1;
    p_stLight->stColor.xR = p_stColor->xX;
    p_stLight->stColor.xG = p_stColor->xY;
    p_stLight->stColor.xB = p_stColor->xZ;
    p_stLight->stColor.xA = 0.0f;
    p_stLight->stZBuffer.p_stZBufferMap = NULL;
    p_stLight->bValid = 1;
    p_stLight->bIsPainting = 0;
    p_stLight->bCreatesShadows = 0;
    GLI_vSetObjectLighted(p_stLight, 2);
}

/* 0x1f8300 : ajoute au viewport une lumière ambiante (couleur p_stAmbient) et une lumière parallèle (direction
 * p_stDirection, couleur p_stColor), dans la limite de 50 lumières
 * EN: add to the viewport an ambient light (color p_stAmbient) and a parallel light (direction
 * p_stDirection, color p_stColor), within the limit of 50 lights */
void GLI_vAddInternalLightToViewport(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stAmbient,
                                     MTH3D_tdstVector *p_stDirection, MTH3D_tdstVector *p_stColor)
{
    GLI_tdstLight *p_stAmbientLight = &GLI_g_stInternalAmbientLight;
    GLI_tdstLight *p_stParallelLight = &GLI_g_stInternalParallelLight;
    MTH4D_tdstVector *p_stAxisZ;
    ubiS32 lNb;

    (void)p_stVpt;
    p_stAmbientLight->lTypeOfLight = GLI_C_lAmbientLight;
    MAT_fn_vSetIdentity(&p_stAmbientLight->stMatrix);
    GLI_fn_vInitInternalLight(p_stAmbientLight, p_stAmbient);
    lNb = GLI_g_lNbLightsInViewport;
    if (lNb == GLI_C_lMaxLightsInViewport)
        return;
    GLI_g_lNbLightsInViewport = lNb + 1;
    GLI_g_a_p_stLightsInViewport[lNb] = p_stAmbientLight;

    p_stParallelLight->lTypeOfLight = GLI_C_lParallelLight;
    MAT_fn_vSetIdentity(&p_stParallelLight->stMatrix);
    p_stAxisZ = &p_stParallelLight->stMatrix.stTransformMatrix.stCol_2;
    p_stAxisZ->xX = p_stDirection->xX;
    p_stAxisZ->xY = p_stDirection->xY;
    p_stAxisZ->xZ = p_stDirection->xZ;
    GLI_fn_vInitInternalLight(p_stParallelLight, p_stColor);
    lNb = GLI_g_lNbLightsInViewport;
    if (lNb == GLI_C_lMaxLightsInViewport)
        return;
    GLI_g_lNbLightsInViewport = lNb + 1;
    GLI_g_a_p_stLightsInViewport[lNb] = p_stParallelLight;
}

/* ######################################################################################################
 * Vague 2 : parcours des éléments des objets géométriques, lumières des AGO, contour,
 * ombres dynamiques, capture d'écran et tampon de texels des textures.
 * ######################################################################################################
 * EN: ######################################################################################################
 * Wave 2: traversal of geometric object elements, AGO lights, outline,
 * dynamic shadows, screenshot and texture texel buffer.
 * ###################################################################################################### */

#define GLI_C_lPictureSize 512               /* capture d'écran : 512 x 512, 3 octets par pixel
                                              * EN: screenshot: 512 x 512, 3 bytes per pixel */
#define GLI_C_ucPictureBytesPerPixel 3
#define GLI_C_ulPictureUnknown10 888         /* valeur écrite à +0x10 (rôle inconnu)
                                              * EN: value written at +0x10 (role unknown) */
#define GLI_C_ucTexOpShadow 3                /* opérateur du matériau d'ombre (GLI_C_ucTexOpModulateAlpha)
                                              * EN: shadow material operator (GLI_C_ucTexOpModulateAlpha) */
#define GLI_C_xShadowAlpha 0.7f

/* Champs du contour d'un objet géométrique : GLI_M_OutlineView (gli.h)
 * EN: Outline fields of a geometric object: GLI_M_OutlineView (gli.h) */

/* ==== Éléments des objets géométriques ==================================================================
 * EN: ==== Geometric object elements ========================================================================= */

/* 0x11bad0 : libère le tampon de sommets de chaque élément « triangles indexés »
 * EN: free the vertex buffer of each "indexed triangles" element */
void GLI_DRV_vFreeVertexBuffersForElementsInObject(GEO_tdstGeometricObject *p_stObj, ubiS32 lParam)
{
    ubiS16 xElement;

    for (xElement = 0; xElement < p_stObj->xNbElements; xElement++)
        if (p_stObj->d_xListOfElementsTypes[xElement] == GEO_C_xElementIndexedTriangles)
            GLI_DX8_vFreeVertexBufferForIndexedTriangleElement(p_stObj, xElement, lParam);
}

/* 0x11aea0 */
void GLI_fn_vApplyChangesToObjectVerticesAndUvs(GEO_tdstGeometricObject *p_stObj)
{
    ubiS16 xElement;

    for (xElement = 0; xElement < p_stObj->xNbElements; xElement++)
        if (p_stObj->d_xListOfElementsTypes[xElement] == GEO_C_xElementIndexedTriangles)
            GLI_DX8_fn_vApplyChangesToVerticesAndUvsOfElementIndexedTrianglesOfObject(xElement, p_stObj);
}

/* 0x11b9e0 */
void GLI_vCreateVertexBufferForRealTimeComputedGeometricObject(GEO_tdstGeometricObject *p_stObj)
{
    ubiS16 xElement;

    for (xElement = 0; xElement < p_stObj->xNbElements; xElement++)
        if (p_stObj->d_xListOfElementsTypes[xElement] == GEO_C_xElementIndexedTriangles)
            GLI_DX8_bCreateVertexBuffersForRealTimeComputedEIT(p_stObj, xElement);
}

/* 0x11d770 : rend 1 (dans r3, malgré le préfixe v) | EN: returns 1 (in r3, despite the v prefix) */
ubiS32 GLI_fn_vInitGeometricObjectFromArray(GEO_tdstGeometricObject *p_stObj, void *p_vArray, ubiS32 lParam1,
                                            ubiS32 lParam2)
{
    ubiS16 xElement;

    for (xElement = 0; xElement < p_stObj->xNbElements; xElement++)
        if (p_stObj->d_xListOfElementsTypes[xElement] == GEO_C_xElementIndexedTriangles)
            GLI_fn_vCreateSpecialValueForElementOfObject(p_stObj, p_vArray, xElement, lParam1, lParam2);
    return 1;
}

/* 0x100810 : drapeau de l'objet s'il fait partie du bloc de transition, 0 sinon
 * EN: object flag if it belongs to the transition block, 0 otherwise */
ACP_tdxBool GLI_fn_bIsObjectInTransitionBloc(GEO_tdstGeometricObject *p_stObj)
{
    GEO_tdstGeometricObject **d_p_stObj = GLI_g_d_p_stTransitionObjects;
    ubiU32 ulNb = GLI_fn_ulNbLoopIterations(d_p_stObj, GLI_g_lNbTransitionObjects, sizeof(*d_p_stObj));
    ubiU32 i;

    for (i = 0; i < ulNb; i++)
        if (d_p_stObj[i] == p_stObj)
            return GLI_g_d_ucTransitionObjectsFlags[(ubiS16)i];
    return 0;
}

/* ==== Lumières ==========================================================================================
 * EN: ==== Lights ============================================================================================ */

/* 0xebdf0 : ajoute au viewport toutes les lumières des AGO | EN: add all the AGO lights to the viewport */
void GLI_vSendAGOLightsToViewport(GLD_tdstViewportAttributes *p_stVpt)
{
    ubiU32 i;

    for (i = 0; i < GLI_g_ulNbAGOLights; i++)
        GLI_vAddLightToViewport(p_stVpt, &GLI_g_a_stAGOLights[i]);
}

/* ==== Contour et ombres =================================================================================
 * EN: ==== Outline and shadows =============================================================================== */

/* 0x129310 : contour de l'objet courant. Mode coupé : efface le drapeau de l'objet et met à jour l'éclairage de
 * l'objet physique courant ; mode actif : met le drapeau et calcule les arêtes s'il n'y en a pas encore.
 * EN: outline of the current object. Off mode: clear the object flag and update the lighting of
 * the current physical object; on mode: set the flag and compute the edges if there are none yet. */
void GLI_vDrawOutline(void)
{
    GLI_tdstGeometricObjectOutlineView *p_stObj;

    if (GLI_g_ucOutlineMode == 0) {
        p_stObj = GLI_M_OutlineView(GLI_BIG_GLOBALS->p_stCurrentObject);
        if (!p_stObj->bOutlineOn)
            return;
        p_stObj->bOutlineOn = 0;
        if (GLI_g_p_stCurrentIPO != NULL)
            GLI_vApplyChangesToObjectRLI(GLI_g_p_stCurrentIPO);
    } else {
        GLI_M_OutlineView(GLI_BIG_GLOBALS->p_stCurrentObject)->bOutlineOn = 1;
        if (GLI_M_OutlineView(GLI_BIG_GLOBALS->p_stCurrentObject)->p_vOutlineEdges == NULL)
            GLI_vComputeEdges();
    }
}

/* 0x126a90 : crée le matériau des ombres dynamiques (noir, alpha 0,7)
 * EN: create the dynamic shadow material (black, alpha 0.7) */
void GLI_fn_vInitDynamicShadows(void)
{
    GEO_tdstColor stColor;

    stColor.xR = 0.0f;
    stColor.xA = GLI_C_xShadowAlpha;
    stColor.xB = 0.0f;
    stColor.xG = 0.0f;
    GLI_xCreateMaterial(&GLI_g_p_stShadowMaterial);
    GLI_xSetMaterialAmbientCoef(GLI_g_p_stShadowMaterial, &stColor);
    GLI_xSetMaterialDiffuseCoef(GLI_g_p_stShadowMaterial, &stColor);
    GLI_g_p_stShadowMaterial->a_stMultiMaterial[0].c_Operator = GLI_C_ucTexOpShadow;
}

/* 0x126b40 : ombre dynamique du premier niveau de détail d'un jeu visuel
 * EN: dynamic shadow of the first level of detail of a visual set */
void GLI_vDrawVisualSetDynamicShadow(GEO_tdstVisualSet *p_stVisualSet)
{
    GEO_tdstGeometricObject *p_stObj;
    GLI_tdstCamera *p_stCamera;

    GLI_BIG_GLOBALS->p_stCurrentMatrix = HIE_g_p_stCurrentMatrix;
    if (p_stVisualSet->xType != GEO_C_xVisualSetLOD)
        return;
    p_stCamera = GLI_BIG_GLOBALS->p_stCurrentCamera;
    p_stObj = (GEO_tdstGeometricObject *)p_stVisualSet->d_p_stLodDefinitions[0];
    GLI_BIG_GLOBALS->p_stCameraMatrix = &p_stCamera->stMatrix;
    GLI_BIG_GLOBALS->ulRenderFlags = 0;
    GLI_BIG_GLOBALS->p_stCurrentObject = p_stObj;
    GLI_vDrawDynamicShadow();
}

/* ==== Capture d'écran ===================================================================================
 * EN: ==== Screenshot ======================================================================================== */

/* 0xff3d0 : capture le tampon arrière en 512 x 512, 24 bits | EN: capture the back buffer in 512 x 512, 24 bits */
void GLI_vTakePicture(void)
{
    GLI_tdstPicture *p_stPicture = &GLI_g_stPicture;
    ubiS16 hDev, hVpt;

    p_stPicture->ulWidth = GLI_C_lPictureSize;
    p_stPicture->ulHeight = GLI_C_lPictureSize;
    p_stPicture->ucUnknown4 = 0;
    p_stPicture->ucBytesPerPixel = GLI_C_ucPictureBytesPerPixel;
    p_stPicture->ulUnknown10 = GLI_C_ulPictureUnknown10;
    p_stPicture->p_vData = HMU_fn_p_vMalloc(GLI_C_lPictureSize * GLI_C_lPictureSize * GLI_C_ucPictureBytesPerPixel,
                                            1);
    hDev = GAM_g_stEngineStructure.swDisplayDevice;
    hVpt = GAM_g_stEngineStructure.a_swViewport[4];
    GLD_vGetBackBufferInStretched24BitsAA(hDev, hVpt, p_stPicture->ulWidth, p_stPicture->ulHeight,
                                          (ubiU8 *)p_stPicture->p_vData);
}

/* ==== Textures ========================================================================================== */

/* 0x12be00 : vide la table des textures (parcourue de la fin vers le début)
 * EN: empty the texture table (walked from the end to the start) */
void GLI_fn_vUnallocAllTextures(void)
{
    ubiS32 i;

    for (i = GLI_C_lMaxTextures - 1; i >= 0; i--) {
        GLI_g_a_ulTextureChannel[i] = GLI_C_ulNoTextureChannel;
        GLI_g_a_p_stTextures[i] = NULL;
    }
}

/* 0x12b690 : vide la table des textures avant la lecture des textures
 * EN: empty the texture table before reading the textures */
void GLI_vIniTextRead(void)
{
    GLI_fn_vUnallocAllTextures();
    GLI_g_ulTextReadUnknown = 0;
}

/* 0x12bd40 : taille totale des textures d'un canal | EN: total size of a channel's textures */
ubiS32 GLI_lComputeTexturesSizeInChannel(ubiU8 ucChannel)
{
    ubiS32 lSize = 0;
    ubiS32 i;

    for (i = 0; i < GLI_C_lMaxTextures; i++)
        if (GLI_g_a_ulTextureChannel[i] == ucChannel && GLI_g_a_p_stTextures[i] != NULL)
            lSize += GLI_DRV_lGetTextureSize(GLI_g_a_p_stTextures[i], GLI_g_a_p_stTextures[i]->ulLoadedTextureFormat);
    return lSize;
}

/* 0x12ae60 : charge une texture TGA dans le tampon de texels ; 0 si pas de texture ou pas TGA
 * EN: load a TGA texture into the texel buffer; 0 if no texture or not TGA */
ubiU32 GLI_ulLoadTextureInTexelField(GLI_tdstTexture *p_stTex, ubiS32 *p_lTexelField, ubiS32 lUnused)
{
    ubiU32 ulResult;

    (void)lUnused;
    if (p_stTex == NULL)
        return 0;
    GLI_g_lNbLoadedTextures++;
    if (!(p_stTex->lTextureCaps & GLI_C_ulTexCapsTGA))
        return 0;
    ulResult = GLI_ulLoadTextureTGA(p_stTex, p_stTex->a128_cFileName, p_lTexelField);
    p_stTex->p_vBitMap = p_lTexelField;
    return ulResult;
}

/* 0x12ac30 : recharge toutes les textures dans le pilote, à travers un tampon de texels temporaire
 * EN: reload all textures into the driver, through a temporary texel buffer */
void GLI_vReloadTextures(void)
{
    ubiS32 lParam;

    GLI_g_lTexelFieldSize = GLI_lGetBigestSizeOfTexture();
    if (GLI_g_lTexelFieldSize != 0)
        GLI_g_p_vTexelField = HMU_fn_p_vMalloc((ubiU32)GLI_g_lTexelFieldSize, 1);
    lParam = GLI_g_lTextureDownloadParam;
    GLI_g_lNbLoadedTextures = 0;
    GLI_DRV_vDownLoadTextures(0, lParam, 1);
    if (GLI_g_lTexelFieldSize != 0)
        HMU_fn_vFree(&GLI_g_p_vTexelField, 1);
}

/* ==== Pile de matrices, AGO, fondu ======================================================================
 * EN: ==== Matrix stack, AGO, fade =========================================================================== */

#define GLI_C_lMatrixStackSize 100
#define GLI_C_xColorScale 255.0f

/* 0x126760 : remet la pile à l'identité et empile la première matrice
 * EN: reset the stack to identity and push the first matrix */
void GLI_xInitMatrixStack(void)
{
    ubiS16 i;
    ubiS32 lIndex;

    GLI_g_lMatrixStackIndex = 0;
    for (i = 0; i < GLI_C_lMatrixStackSize; i++)
        MAT_fn_vSetIdentity(&GLI_g_a_stMatrixStack[i]);
    lIndex = GLI_g_lMatrixStackIndex;
    GLI_g_lMatrixStackIndex = lIndex + 1;
    GLI_g_p_stCurrentStackMatrix = &GLI_g_a_stMatrixStack[lIndex];
}

/* 0xedcc0 : inverse de la matrice caméra du viewport, et ses deux premières colonnes (W = 0) pour les AGO
 * EN: inverse of the viewport camera matrix, and its first two columns (W = 0) for the AGOs */
void GLI_vPrepareDisplayingAGOs(GLD_tdstViewportAttributes *p_stVpt)
{
    MAT_tdstTransformation *p_stInv = &GLI_g_stInvertedCameraMatrix;
    GLI_tdstCamera *p_stCam = (GLI_tdstCamera *)p_stVpt->p_vSpecificToXD->p_stCam;
    MTH4D_tdstVector *p_stColX = &p_stInv->stTransformMatrix.stCol_0;
    MTH4D_tdstVector *p_stColY = &p_stInv->stTransformMatrix.stCol_1;
    MTH_tdxReal xX0, xY0, xZ0, xX1, xY1, xZ1;

    MAT_fn_vInvert(p_stInv, &p_stCam->stMatrix);
    xX0 = p_stColX->xX;
    xY0 = p_stColX->xY;
    xZ0 = p_stColX->xZ;
    xX1 = p_stColY->xX;
    xY1 = p_stColY->xY;
    xZ1 = p_stColY->xZ;
    GLI_g_stAGOCameraAxisX.xX = xX0;
    GLI_g_stAGOCameraAxisX.xY = xY0;
    GLI_g_stAGOCameraAxisX.xZ = xZ0;
    GLI_g_stAGOCameraAxisY.xX = xX1;
    GLI_g_stAGOCameraAxisY.xY = xY1;
    GLI_g_stAGOCameraAxisY.xZ = xZ1;
    GLI_g_stAGOCameraAxisY.xW = 0.0f;
    GLI_g_stAGOCameraAxisX.xW = 0.0f;
}

/* 0x100250 : libère les tampons de sommets des objets géométriques marqués
 * EN: free the vertex buffers of the marked geometric objects */
void GLI_fn_vHandleArrayOfGeometricBeforeEndingPart2(void)
{
    GEO_tdstGeometricObject **d_p_stObj = GLI_g_d_p_stGeometricArray;
    ubiU32 ulNb = GLI_fn_ulNbLoopIterations(d_p_stObj, GLI_g_lNbGeometricInArray, sizeof(*d_p_stObj));
    ubiU32 i;

    for (i = 0; i < ulNb; i++)
        if (GLI_g_d_ucGeometricArrayFlags[i] && d_p_stObj[i] != NULL)
            GLI_DRV_vFreeVertexBuffersForElementsInObject(d_p_stObj[i], 1);
}

/* 0x103d90 : lance un fondu complet (vers le noir si bFadeIn est nul) d'une durée fDuration, couleur aRGB
 * EN: start a full fade (to black if bFadeIn is zero) of duration fDuration, color aRGB */
void GLI_vDoCompleteFade(ubiS32 bFadeIn, float *a3_fRGB, float fDuration)
{
    MTH_tdxReal xValue;
    ubiS32 lA, lR, lG, lB;

    if (bFadeIn) {
        GLI_g_xFadeValue = 0.0f;
        GLI_g_xFadeSpeed = 1.0f / fDuration;
    } else {
        GLI_g_xFadeValue = 1.0f;
        GLI_g_xFadeSpeed = -1.0f / fDuration;
    }
    xValue = GLI_g_xFadeValue;
    GLI_g_xFadeStartValue = xValue;
    GLI_g_xFadeStartTime = GLI_g_xCurrentTime;
    lA = R3_FloatToS32(GLI_C_xColorScale * xValue);
    lR = R3_FloatToS32(GLI_C_xColorScale * a3_fRGB[0]);
    lG = R3_FloatToS32(GLI_C_xColorScale * a3_fRGB[1]);
    lB = R3_FloatToS32(GLI_C_xColorScale * a3_fRGB[2]);
    GLI_g_ulFadeColor = ((ubiU32)lA << 24) | (((ubiU32)lR & 0xff) << 16) | (((ubiU32)lG & 0xff) << 8)
                        | ((ubiU32)lB & 0xff);
}

/* 0x1054e0 : dessine le cadre (matériau noir) avec l'alpha donné, puis rétablit l'alpha global
 * EN: draw the frame (black material) with the given alpha, then restore the global alpha */
void GLI_vDisplayFrame(float *a2_fTopLeft, float *a2_fBottomRight, float fAlpha, GLD_tdstViewportAttributes *p_stVpt)
{
    float fSavedAlpha = GLI_fGetGlobalAlpha_Normalized();

    GLI_vSetGlobalAlpha(fAlpha);
    GLI_g_p_stDefaultMaterial->stAmbient.xB = 0.0f;
    GLI_g_p_stDefaultMaterial->stAmbient.xG = 0.0f;
    GLI_g_p_stDefaultMaterial->stAmbient.xR = 0.0f;
    GLI_vDraw2DSpriteWithPercent(p_stVpt, a2_fTopLeft[0], a2_fTopLeft[1], a2_fBottomRight[0], a2_fBottomRight[1],
                                 GLI_g_p_stDefaultMaterial);
    GLI_vSetGlobalAlpha_Normalized(fSavedAlpha);
}

/* 0x128140 : dessine les volumes d'ombre de tous les modificateurs (effet sinusoïdal suspendu pendant ce temps) ;
 * si bCompute, recalcule d'abord leurs sommets
 * EN: draw the shadow volumes of all modifiers (sine effect suspended meanwhile);
 * if bCompute, first recompute their vertices */
void GLI_fn_vDrawAllDynamicModifierVolumes(ubiU8 bCompute)
{
    ubiU8 ucSavedSinusState = GLI_g_ucSinusEffectState;
    GLI_tdstModifier *p_stModifier;
    ubiU32 i;

    GLI_g_ucSinusEffectState = 0;
    if (bCompute) {
        for (i = 0, p_stModifier = GLI_g_a_stModifiers; i < GLI_g_ulNbModifiers; i++, p_stModifier++)
            if (p_stModifier->p_vData != NULL)
                fn_vComputeNewVerticesForNode(p_stModifier);
    }
    for (i = 0, p_stModifier = GLI_g_a_stModifiers; i < GLI_g_ulNbModifiers; i++, p_stModifier++) {
        if (p_stModifier->ulNbVertices != 0)
            GLI_fn_vDrawShadowVolumePrimitive(p_stModifier->p_stMatrixData, p_stModifier->d_stVertices,
                                              p_stModifier->ulNbVertices, p_stModifier->d_stTriangles,
                                              p_stModifier->ulNbTriangles);
        if (p_stModifier->p_vData != NULL)
            GLI_DRV_xSendElementTIToClip_TRIANGLES(p_stModifier->p_vData);
    }
    GLI_g_ucSinusEffectState = ucSavedSinusState;
}

/* ==== Caméra et texture animée ==========================================================================
 * EN: ==== Camera and animated texture ======================================================================= */

#define GLI_C_xDefaultOrthoAlpha 1.0f
#define GLI_C_xDefaultPerspectiveAlpha 0.7853981852531433f   /* pi / 4 */
#define GLI_C_xCreateNear 0.25f
#define GLI_C_xCreateFar 10000.0f
#define GLI_C_ulCameraAllocSize 220

/* 0x174c60 : alloue une caméra du mode donné, avec ouverture, plans et rapport par défaut. Pour un mode inconnu,
 * les ouvertures restent telles que l'allocation les a laissées. Rend dans f1 l'ouverture verticale.
 * EN: allocate a camera of the given mode, with default opening, planes and ratio. For an unknown mode,
 * the openings stay as the allocation left them. Returns the vertical opening in f1. */
MTH_tdxReal GLI_xCreateCamera(GLI_tdstCamera **p_p_stCam, ubiS32 lMode)
{
    GLI_tdstCamera *p_stCam;
    ubiS32 lCamMode;

    *p_p_stCam = p_stCam = (GLI_tdstCamera *)HMU_fn_p_vMalloc(GLI_C_ulCameraAllocSize, 0);
    if (p_stCam == NULL)
        return 0.0f; /* l'original laisse f1 tel quel | EN: the original leaves f1 as is */
    p_stCam->lCameraMode = lMode;
    lCamMode = (*p_p_stCam)->lCameraMode;
    if (lCamMode == GLI_C_lOrthoCamera || lCamMode == GLI_C_lOrthoCameraBis) {
        (*p_p_stCam)->xAlphaX = GLI_C_xDefaultOrthoAlpha;
        (*p_p_stCam)->xAlphaY = GLI_C_xDefaultOrthoAlpha;
    } else if (lCamMode == GLI_C_lPerspectiveCamera || lCamMode == GLI_C_lPerspectiveCameraBis) {
        (*p_p_stCam)->xAlphaX = GLI_C_xDefaultPerspectiveAlpha;
        (*p_p_stCam)->xAlphaY = GLI_C_xDefaultPerspectiveAlpha;
    }
    (*p_p_stCam)->xNear = GLI_C_xCreateNear;
    (*p_p_stCam)->xFar = GLI_C_xCreateFar;
    p_stCam = *p_p_stCam;
    p_stCam->xRatio = p_stCam->xAlphaY / p_stCam->xAlphaX;
    return p_stCam->xAlphaY;
}

/* 0x177de0 : passe à l'image n° lNumber (à partir de 1) de la texture animée, ou à la première si elle n'existe
 * pas ; le type du matériau est conservé
 * EN: switch to image #lNumber (from 1) of the animated texture, or to the first if it does not
 * exist; the material type is kept */
void GLI_vSetCurrentAnimatedTextureNumber(GLI_tdstMaterial *p_stMat, ubiS32 lNumber)
{
    GLI_tdstAnimatedTextureNode *p_stNode = p_stMat->p_stFirstAnimatedTextureNode;
    ubiS32 lRank = 1;
    ubiU32 ulSavedType;

    while (p_stNode != NULL && lRank != lNumber) {
        p_stNode = p_stNode->p_stNextDisplayNode;
        lRank++;
    }
    if (p_stNode == NULL)
        p_stNode = p_stMat->p_stFirstAnimatedTextureNode;
    p_stMat->p_stActualAnimatedTextureNode = p_stNode;
    ulSavedType = p_stMat->xMaterialType;
    GLI_xSetMaterialTexture(p_stMat, p_stNode->p_stTexture);
    p_stMat->xMaterialType = ulSavedType;
}

/* ######################################################################################################
 * Vague 2 : effet sinusoïdal (déformation des sommets), sauvegarde de son contexte,
 * création des lumières et jeux visuels temporaires, listes de tri.
 * ######################################################################################################
 * EN: ######################################################################################################
 * Wave 2: sine effect (vertex deformation), saving of its context,
 * creation of temporary lights and visual sets, sort lists.
 * ###################################################################################################### */

#define GLI_C_lSinusTableMask 63    /* table de 64 valeurs | EN: table of 64 values */

/* L'index dans la table est pris dans les bits bas de la mantisse : la base ajoutée (grande constante) aligne
 * la partie entière sur le bit 0.
 * EN: The table index is taken from the low bits of the mantissa: the added base (large constant) aligns
 * the integer part on bit 0. */
static MTH_tdxReal GLI_fn_xSinusFromTable(MTH_tdxReal xAngle)
{
    return GLI_g_a64_xSinusTable[R3_FloatBits(xAngle) & GLI_C_lSinusTableMask];
}

static MTH_tdxReal GLI_fn_xSinusBase(void)
{
    return GLI_BIG_GLOBALS->bSinusEffectOn != 0 ? GLI_g_xSinEffetBase : GLI_g_xSinEffetBaseOff;
}

/* 0x12a060 : déplace le sommet selon la table de sinus (chaque axe dépend des deux autres coordonnées)
 * EN: move the vertex according to the sine table (each axis depends on the other two coordinates) */
void GLI_vSinusEffetOn3DVertex(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc)
{
    MTH_tdxReal xBase = GLI_fn_xSinusBase();
    MTH_tdxReal xX = p_stSrc->xX, xY = p_stSrc->xY, xZ = p_stSrc->xZ;
    MTH_tdxReal xZTerm = xZ * GLI_g_xSinusPreMultiplierZ;
    MTH_tdxReal xAngleX = xBase + (GLI_g_stSinusPhase.xX + R3_FMA(xY, GLI_g_xSinusPreMultiplierY, xZTerm));
    MTH_tdxReal xAngleY = xBase + (GLI_g_stSinusPhase.xY + R3_FMA(xX, GLI_g_xSinusPreMultiplierX, xZTerm));
    MTH_tdxReal xAngleZ = xBase + (GLI_g_stSinusPhase.xZ
                                   + R3_FMA(xY, GLI_g_xSinusPreMultiplierY, xX * GLI_g_xSinusPreMultiplierX));
    MTH_tdxReal xSinX = GLI_fn_xSinusFromTable(xAngleX);
    MTH_tdxReal xSinY = GLI_fn_xSinusFromTable(xAngleY);
    MTH_tdxReal xSinZ = GLI_fn_xSinusFromTable(xAngleZ);

    p_stDst->xX = R3_FMA(GLI_g_stSinusAmplitude.xX, xSinX, xX);
    p_stDst->xY = R3_FMA(GLI_g_stSinusAmplitude.xY, xSinY, xY);
    p_stDst->xZ = R3_FMA(GLI_g_stSinusAmplitude.xZ, xSinZ, xZ);
}

/* 0x129ce0 : même chose, déplacement multiplié par xAttenuation
 * EN: same thing, displacement multiplied by xAttenuation */
void GLI_vSinusEffetOn3DVertexWithAttenuation(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc,
                                              MTH_tdxReal xAttenuation)
{
    MTH_tdxReal xBase = GLI_fn_xSinusBase();
    MTH_tdxReal xX = p_stSrc->xX, xY = p_stSrc->xY, xZ = p_stSrc->xZ;
    MTH_tdxReal xZTerm = xZ * GLI_g_xSinusPreMultiplierZ;
    MTH_tdxReal xAngleX = xBase + (GLI_g_stSinusPhase.xX + R3_FMA(xY, GLI_g_xSinusPreMultiplierY, xZTerm));
    MTH_tdxReal xAngleY = xBase + (GLI_g_stSinusPhase.xY + R3_FMA(xX, GLI_g_xSinusPreMultiplierX, xZTerm));
    MTH_tdxReal xAngleZ = xBase + (GLI_g_stSinusPhase.xZ
                                   + R3_FMA(xY, GLI_g_xSinusPreMultiplierY, xX * GLI_g_xSinusPreMultiplierX));
    MTH_tdxReal xSinX = xAttenuation * GLI_fn_xSinusFromTable(xAngleX);
    MTH_tdxReal xSinY = GLI_fn_xSinusFromTable(xAngleY);
    MTH_tdxReal xSinZ = GLI_fn_xSinusFromTable(xAngleZ);

    xSinY = xAttenuation * xSinY;
    xSinZ = xAttenuation * xSinZ;
    p_stDst->xX = R3_FMA(GLI_g_stSinusAmplitude.xX, xSinX, xX);
    p_stDst->xY = R3_FMA(GLI_g_stSinusAmplitude.xY, xSinY, xY);
    p_stDst->xZ = R3_FMA(GLI_g_stSinusAmplitude.xZ, xSinZ, xZ);
}

/* 0x12a500 : sauve le contexte de l'effet sinusoïdal | EN: save the sine effect context */
void GLI_vSaveSinusContext(void)
{
    GLI_g_stSavedSinusPhase = GLI_g_stSinusPhase;
    GLI_g_a3_lSavedSinusFreqMesh[0] = GLI_g_a3_lSinusFreqMesh[0];
    GLI_g_a3_lSavedSinusFreqMesh[1] = GLI_g_a3_lSinusFreqMesh[1];
    GLI_g_a3_lSavedSinusFreqMesh[2] = GLI_g_a3_lSinusFreqMesh[2];
    GLI_g_stSavedSinusPhaseRLI = GLI_g_stSinusPhaseRLI;
    GLI_g_a3_lSavedSinusFreqRLI[0] = GLI_g_a3_lSinusFreqRLI[0];
    GLI_g_a3_lSavedSinusFreqRLI[1] = GLI_g_a3_lSinusFreqRLI[1];
    GLI_g_a3_lSavedSinusFreqRLI[2] = GLI_g_a3_lSinusFreqRLI[2];
    GLI_g_stSavedSinusAmplitude = GLI_g_stSinusAmplitude;
    GLI_g_stSavedSinusSpeed = GLI_g_stSinusSpeed;
    GLI_g_xSavedSinusTime = GLI_g_xSinusTime;
    GLI_g_ucSavedSinusEffectState = GLI_g_ucSinusEffectState;
    GLI_g_ucSavedSinusEffectFlag = GLI_g_ucSinusEffectFlag;
}

/* 0x12a3d0 : rétablit le contexte sauvé | EN: restore the saved context */
void GLI_vRestoreSinusContext(void)
{
    GLI_g_stSinusPhase = GLI_g_stSavedSinusPhase;
    GLI_g_a3_lSinusFreqMesh[0] = GLI_g_a3_lSavedSinusFreqMesh[0];
    GLI_g_a3_lSinusFreqMesh[1] = GLI_g_a3_lSavedSinusFreqMesh[1];
    GLI_g_a3_lSinusFreqMesh[2] = GLI_g_a3_lSavedSinusFreqMesh[2];
    GLI_g_stSinusPhaseRLI = GLI_g_stSavedSinusPhaseRLI;
    GLI_g_a3_lSinusFreqRLI[0] = GLI_g_a3_lSavedSinusFreqRLI[0];
    GLI_g_a3_lSinusFreqRLI[1] = GLI_g_a3_lSavedSinusFreqRLI[1];
    GLI_g_a3_lSinusFreqRLI[2] = GLI_g_a3_lSavedSinusFreqRLI[2];
    GLI_g_stSinusAmplitude = GLI_g_stSavedSinusAmplitude;
    GLI_g_stSinusSpeed = GLI_g_stSavedSinusSpeed;
    GLI_g_xSinusTime = GLI_g_xSavedSinusTime;
    GLI_g_ucSinusEffectState = GLI_g_ucSavedSinusEffectState;
    GLI_g_ucSinusEffectFlag = GLI_g_ucSavedSinusEffectFlag;
}

/* ==== Lumières : création et sauvegarde pour la réinitialisation ========================================
 * EN: ==== Lights: creation and saving for reinitialization =================================================== */

#define GLI_C_ulLightAllocSize sizeof(GLI_tdstLight)   /* 272 octets en 32 bits | EN: 272 bytes in 32 bits */
#define GLI_C_xDefaultLightIntensity 0.8f
#define GLI_C_ucDefaultObjectLighted 3

/* 0x1030c0 : alloue une lumière allumée, gris 0,8, sans atténuation ; rend 0 dans f1
 * EN: allocate a lit light, gray 0.8, without attenuation; returns 0 in f1 */
MTH_tdxReal GLI_xCreateLight(GLI_tdstLight **p_p_stLight, ubiS32 lType)
{
    GLI_tdstLight *p_stLight;

    *p_p_stLight = p_stLight = (GLI_tdstLight *)HMU_fn_p_vMalloc(GLI_C_ulLightAllocSize, 0);
    if (p_stLight == NULL)
        return 0.0f; /* l'original laisse f1 tel quel | EN: the original leaves f1 as is */
    p_stLight->lTypeOfLight = (ubiU16)lType;
    MAT_fn_vSetIdentity(&(*p_p_stLight)->stMatrix);
    (*p_p_stLight)->b_lOnOff = 1;
    (*p_p_stLight)->stColor.xR = GLI_C_xDefaultLightIntensity;
    (*p_p_stLight)->stColor.xG = GLI_C_xDefaultLightIntensity;
    (*p_p_stLight)->stColor.xB = GLI_C_xDefaultLightIntensity;
    (*p_p_stLight)->stColor.xA = GLI_C_xDefaultLightIntensity;
    (*p_p_stLight)->bValid = 1;
    (*p_p_stLight)->bIsPainting = 0;
    (*p_p_stLight)->ucObjectLighted = GLI_C_ucDefaultObjectLighted;
    (*p_p_stLight)->stBackgroundColor.xR = 0.0f;
    (*p_p_stLight)->stBackgroundColor.xG = 0.0f;
    (*p_p_stLight)->stBackgroundColor.xB = 0.0f;
    (*p_p_stLight)->stBackgroundColor.xA = 0.0f;
    (*p_p_stLight)->xAttenuation0 = 1.0f;
    (*p_p_stLight)->xAttenuation2 = 0.0f;
    (*p_p_stLight)->xAttenuation1 = 0.0f;
    return 0.0f;
}

/* 0x102f00 : enregistre les champs modifiables de la lumière pour pouvoir les rétablir
 * EN: record the light's modifiable fields so they can be restored */
void GLI_vStoreLightForInit(GLI_tdstLight *p_stLight, ubiU16 uwFlags)
{
    SAI_fn_bInsertCharInTable(&p_stLight->b_lOnOff, uwFlags);
    SAI_fn_bInsertMTHRealInTable(&p_stLight->xFar, uwFlags);
    SAI_fn_bInsertMTHRealInTable(&p_stLight->xNear, uwFlags);
    SAI_fn_bInsertMTHRealInTable(&p_stLight->xLittleAlpha, uwFlags);
    SAI_fn_bInsertMTHRealInTable(&p_stLight->xBigAlpha, uwFlags);
    SAI_fn_bInsertMTHRealInTable(&p_stLight->stColor.xR, uwFlags);
    SAI_fn_bInsertMTHRealInTable(&p_stLight->stColor.xG, uwFlags);
    SAI_fn_bInsertMTHRealInTable(&p_stLight->stColor.xB, uwFlags);
    SAI_fn_bInsertMTHRealInTable(&p_stLight->stColor.xA, uwFlags);
    SAI_fn_bInsertCharInTable(&p_stLight->ucObjectLighted, uwFlags);
    SAI_fn_bInsertArrayInTable(&p_stLight->xInter_Min_Pos, sizeof(MTH3D_tdstVector), uwFlags);
    SAI_fn_bInsertArrayInTable(&p_stLight->xInter_Max_Pos, sizeof(MTH3D_tdstVector), uwFlags);
    SAI_fn_bInsertArrayInTable(&p_stLight->xExter_Min_Pos, sizeof(MTH3D_tdstVector), uwFlags);
    SAI_fn_bInsertArrayInTable(&p_stLight->xExter_Max_Pos, sizeof(MTH3D_tdstVector), uwFlags);
    SAI_fn_bInsertMTHRealInTable(&p_stLight->xIntensity_Min, uwFlags);
    SAI_fn_bInsertMTHRealInTable(&p_stLight->xIntensity_Max, uwFlags);
}

/* 0x102dd0 : retire ces mêmes champs de la table | EN: remove those same fields from the table */
void GLI_vRemoveLightForInit(GLI_tdstLight *p_stLight, ubiU16 uwFlags)
{
    SAI_fn_bRemoveValueFromTable(&p_stLight->b_lOnOff, uwFlags);
    SAI_fn_bRemoveValueFromTable(&p_stLight->xFar, uwFlags);
    SAI_fn_bRemoveValueFromTable(&p_stLight->xNear, uwFlags);
    SAI_fn_bRemoveValueFromTable(&p_stLight->xLittleAlpha, uwFlags);
    SAI_fn_bRemoveValueFromTable(&p_stLight->xBigAlpha, uwFlags);
    SAI_fn_bRemoveValueFromTable(&p_stLight->stColor.xR, uwFlags);
    SAI_fn_bRemoveValueFromTable(&p_stLight->stColor.xG, uwFlags);
    SAI_fn_bRemoveValueFromTable(&p_stLight->stColor.xB, uwFlags);
    SAI_fn_bRemoveValueFromTable(&p_stLight->stColor.xA, uwFlags);
    SAI_fn_bRemoveValueFromTable(&p_stLight->ucObjectLighted, uwFlags);
    SAI_fn_bRemoveValueFromTable(&p_stLight->xInter_Min_Pos, uwFlags);
    SAI_fn_bRemoveValueFromTable(&p_stLight->xInter_Max_Pos, uwFlags);
    SAI_fn_bRemoveValueFromTable(&p_stLight->xExter_Min_Pos, uwFlags);
    SAI_fn_bRemoveValueFromTable(&p_stLight->xExter_Max_Pos, uwFlags);
    SAI_fn_bRemoveValueFromTable(&p_stLight->xIntensity_Min, uwFlags);
    SAI_fn_bRemoveValueFromTable(&p_stLight->xIntensity_Max, uwFlags);
}

/* ==== Jeux visuels, textures, listes ====================================================================
 * EN: ==== Visual sets, textures, lists ====================================================================== */

/* 0x12cbc0 : jeu visuel temporaire de lNb niveaux (seuils nuls, objets vides) ; NULL si une allocation échoue
 * EN: temporary visual set of lNb levels (zero thresholds, empty objects); NULL if an allocation fails */
GEO_tdstVisualSet *GLI_p_stCreateTMPVisualSet(ubiS32 lNb)
{
    GEO_tdstVisualSet *p_stVisualSet = (GEO_tdstVisualSet *)HMU_fn_p_vMalloc(sizeof(GEO_tdstVisualSet), 1);
    ubiS32 i;

    if (p_stVisualSet == NULL)
        return NULL;
    p_stVisualSet->lNumberOfRLI = 0;
    p_stVisualSet->d_hRLI = NULL;
    p_stVisualSet->d_xThresholdsTable = (MTH_tdxReal *)HMU_fn_p_vMalloc((ubiU32)lNb * 4, 1);
    if (p_stVisualSet->d_xThresholdsTable == NULL)
        return NULL;
    p_stVisualSet->d_p_stLodDefinitions = (void **)HMU_fn_p_vMalloc((ubiU32)lNb * sizeof(void *), 1);
    if (p_stVisualSet->d_p_stLodDefinitions == NULL)
        return NULL;
    p_stVisualSet->xNbLodDefinitions = (ubiS16)lNb;
    for (i = 0; (ubiS16)i < lNb; i++) { /* compteur comparé sur 16 bits, comme l'original
                                         * EN: counter compared on 16 bits, like the original */
        p_stVisualSet->d_xThresholdsTable[i] = 0.0f;
        p_stVisualSet->d_p_stLodDefinitions[i] = NULL;
    }
    p_stVisualSet->xType = GEO_C_xVisualSetLOD;
    return p_stVisualSet;
}

/* 0x12bef0 : libère les cases de texture du canal | EN: free the channel's texture slots */
void GLI_fn_vUnallocTextureInChannel(ubiU8 ucChannel)
{
    ubiS32 i;

    for (i = 0; i < GLI_C_lMaxTextures; i++) {
        if (GLI_g_a_ulTextureChannel[i] == ucChannel) {
            GLI_g_a_ulTextureChannel[i] = GLI_C_ulNoTextureChannel;
            GLI_g_a_p_stTextures[i] = NULL;
        }
    }
}

/* 0x100490 : crée les tampons de sommets des objets du bloc de transition (le moteur passe en mode transition
 * pour les objets marqués), et marque les objets à reflets si l'effet est actif et disponible
 * EN: create the vertex buffers of the transition block objects (the engine switches to transition mode
 * for the marked objects), and mark the reflective objects if the effect is active and available */
void GLI_fn_vHandleArrayOfGeometricAfterLoading(void)
{
    GEO_tdstGeometricObject **d_p_stObj = GLI_g_d_p_stTransitionObjects;
    ubiU32 ulNb = GLI_fn_ulNbLoopIterations(d_p_stObj, GLI_g_lNbTransitionObjects, sizeof(*d_p_stObj));
    void **d_p_vParam = GLI_g_d_p_vTransitionObjectsParams;
    ubiU32 i;
    ubiU8 bTransition;
    GLI_tdstInternalGlobalValues *p_stGlobals;

    for (i = 0; i < ulNb; i++, d_p_stObj++, d_p_vParam++) {
        bTransition = 0;
        if ((ubiU8)fn_bLevelHasTransitionMemory() && GLI_g_d_ucTransitionObjectsFlags[(ubiS16)i]) {
            GAM_fn_vSetEngineInTransitionMode();
            bTransition = 1;
        }
        GLI_DRV_bCreateVertexBuffersForElementsInObject(*d_p_stObj, *d_p_vParam);
        p_stGlobals = GLI_BIG_GLOBALS;
        if ((p_stGlobals->ulSFXOptions & 1) == 1 && (p_stGlobals->ulSFXCaps & 1) == 1)
            GLI_fn_vFindAndFlagLightReflectionObject(*d_p_stObj);
        if (bTransition)
            GAM_fn_vSetEngineInLevelMode();
    }
}

/* Remet à zéro une liste de tri en Z | EN: Reset a Z sort list */
static void GLI_fn_vClearZList(GLI_tdstZListe *p_stList)
{
    p_stList->ulNbNodesInBlock = 0;
    p_stList->ulCurrentNodeBlock = 0;
    p_stList->p_stCurrentNodeBlock = &p_stList->stFirstNodeBlock;
    p_stList->p_stCurrentNode = p_stList->stFirstNodeBlock.a_stNodes;
    p_stList->ulNbMatricesInBlock = 0;
    p_stList->ulCurrentMatrixBlock = 0;
    p_stList->p_stCurrentMatrixBlock = &p_stList->stFirstMatrixBlock;
    /* la case qui précède le premier bloc : GLI_DX8_vRegisterD3DWorldMatrix avance avant d'écrire
     * EN: the slot preceding the first block: GLI_DX8_vRegisterD3DWorldMatrix advances before writing */
    p_stList->p_stCurrentMatrix =
        (GLI_tdstD3DMatrix *)((ubiU8 *)p_stList->stFirstMatrixBlock.a_stMatrices - sizeof(GLI_tdstD3DMatrix));
    p_stList->p_stFirstSortedNode = NULL;
}

/* 0x116c90 : vide les trois listes de tri (s'arrête à la première absente), puis réinitialise les jeux de
 * lumières de la première et la liste des sprites transparents
 * EN: empty the three sort lists (stops at the first missing one), then reinitialize the light sets
 * of the first and the transparent sprite list */
void GLI_xClearViewingList(void)
{
    GLI_tdstZListe *p_stList;
    GLI_tdstLightSet *p_stFirstSet;
    ubiS32 i;

    for (i = 0; i < 3; i++) {
        if (i == 0)
            p_stList = GLI_BIG_GLOBALS->p_stZList;
        else if (i == 1)
            p_stList = GLI_BIG_GLOBALS->p_stZList2;
        else
            p_stList = GLI_BIG_GLOBALS->p_stZList3;
        if (p_stList == NULL)
            return;
        GLI_fn_vClearZList(p_stList);
    }
    p_stList = GLI_BIG_GLOBALS->p_stZList;
    p_stList->ulLightSetFlags = 128;
    p_stList->ulCurrentLightSetBlock = 0;
    p_stList->ulLightSetIndexInBlock = 0;
    p_stFirstSet = p_stList->stFirstLightSetBlock.a_stSets;
    p_stList->p_stCurrentLightSetBlock = &p_stList->stFirstLightSetBlock;
    p_stList->p_stCurrentLightSet = p_stFirstSet;
    GLI_vClearTransparentWorldSpritesList();
}

/* ######################################################################################################
 * Vague 2 : table des textures chargées (tailles, niveaux de mipmap), création des tampons
 * de sommets des objets, jeux de lumières du pilote, atténuation des lumières sphériques, animation de l'effet
 * sinusoïdal.
 * ######################################################################################################
 *
 * EN: ######################################################################################################
 * Wave 2: table of loaded textures (sizes, mipmap levels), creation of object vertex
 * buffers, driver light sets, attenuation of spherical lights, animation of the sine
 * effect.
 * ###################################################################################################### */

/* Bits de ulTextureProperties du premier étage posés à la création des effets (noms supposés)
 * EN: ulTextureProperties bits of the first stage set when the effects are created (assumed names) */
#define GLI_C_ulTexPropWaterFx 0x1000u
#define GLI_C_ulTexPropGrassFx 0x2000u
#define GLI_C_ulTexPropFireFx 0x4000u

#define GLI_C_lTexelBytes 8          /* octets réservés par texel dans le tampon de chargement
                                      * EN: bytes reserved per texel in the loading buffer */
#define GLI_C_xSinusSpeedScale 0.0128f

/* Taille du tampon de texels pour une texture | EN: Size of the texel buffer for a texture */
static ubiS32 GLI_fn_lTexelFieldSize(GLI_tdstTexture *p_stTex)
{
    return (ubiS32)(p_stTex->lRealHeight * p_stTex->lRealWidth) * GLI_C_lTexelBytes;
}

/* 0x12bbf0 : plus grand tampon de texels nécessaire parmi les textures chargées
 * EN: largest texel buffer needed among the loaded textures */
ubiS32 GLI_lGetBigestSizeOfTexture(void)
{
    ubiS32 lMax = 0, lSize, i;

    for (i = 0; i < GLI_C_lMaxTextures; i++) {
        if (GLI_g_a_ulTextureChannel[i] == GLI_C_ulNoTextureChannel || GLI_g_a_p_stTextures[i] == NULL)
            continue;
        lSize = GLI_fn_lTexelFieldSize(GLI_g_a_p_stTextures[i]);
        if (lMax < lSize)
            lMax = lSize;
    }
    return lMax;
}

/* 0x12baa0 : même chose pour les textures d'un canal | EN: same thing for a channel's textures */
ubiS32 GLI_lGetBigestSizeOfTextureInChannel(ubiU8 ucChannel)
{
    ubiS32 lMax = 0, lSize, i;

    for (i = 0; i < GLI_C_lMaxTextures; i++) {
        if (GLI_g_a_ulTextureChannel[i] != ucChannel || GLI_g_a_p_stTextures[i] == NULL)
            continue;
        lSize = GLI_fn_lTexelFieldSize(GLI_g_a_p_stTextures[i]);
        if (lMax < lSize)
            lMax = lSize;
    }
    return lMax;
}

/* 0x12acf0 : recalcule les textures d'un canal (nombre de niveaux de mipmap) et les recharge dans le pilote
 * EN: recompute a channel's textures (number of mipmap levels) and reload them into the driver */
void GLI_vComputeTexturesInChannel(ubiU8 ucChannel)
{
    GLI_tdstTexture *p_stTex;
    ubiS32 lLog2Width, i, lParam;

    GLI_DRV_vUnLoadTexturesInChannel(ucChannel);
    TEX_lComputeCompressionInChannel(ucChannel);
    for (i = 0; i < GLI_C_lMaxTextures; i++) {
        if (GLI_g_a_ulTextureChannel[i] != ucChannel)
            continue;
        p_stTex = GLI_g_a_p_stTextures[i];
        if (p_stTex->lNumberOfLod == 0 || p_stTex->lHeight <= 1 || p_stTex->lWidth <= 1)
            continue;
        lLog2Width = GLI_lGetLog2n(p_stTex->lWidth);
        if (GLI_lGetLog2n(p_stTex->lHeight) > lLog2Width)
            p_stTex->lNumberOfLod = GLI_lGetLog2n(p_stTex->lHeight) + 1;
        else
            p_stTex->lNumberOfLod = GLI_lGetLog2n(p_stTex->lWidth) + 1;
    }
    GLI_g_lTexelFieldSize = GLI_lGetBigestSizeOfTextureInChannel(ucChannel);
    if (GLI_g_lTexelFieldSize != 0)
        GLI_g_p_vTexelField = HMU_fn_p_vMalloc((ubiU32)GLI_g_lTexelFieldSize, 1);
    lParam = GLI_g_lTextureDownloadParam;
    GLI_g_lNbLoadedTextures = 0;
    GLI_DRV_vDownLoadTexturesInChannel(ucChannel, 0, lParam, 0, GLI_g_a_ucDownloadBuffer);
    if (GLI_g_lTexelFieldSize != 0)
        HMU_fn_vFree(&GLI_g_p_vTexelField, 1);
}

/* 0x11bfb0 : crée les tampons de sommets des éléments « triangles indexés » et branche les effets d'eau, d'herbe
 * et de feu selon leur matériau ; rend toujours 1
 * EN: create the vertex buffers of the "indexed triangles" elements and hook up the water, grass
 * and fire effects according to their material; always returns 1 */
ACP_tdxBool GLI_DRV_bCreateVertexBuffersForElementsInObject(GEO_tdstGeometricObject *p_stObj, void *p_vParam)
{
    GEO_tdstElementIndexedTriangles *p_stElement;
    ubiS32 i;

    for (i = 0; (ubiS16)i < p_stObj->xNbElements; i++) {
        if (p_stObj->d_xListOfElementsTypes[i] != GEO_C_xElementIndexedTriangles)
            continue;
        GLI_DX8_bCreateVertexBufferForIndexedTriangleElement(p_stObj, p_vParam, (ubiS16)i, (ubiU32)p_stObj->xNbPoints,
                                                             1);
        p_stElement = (GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[i];
        if (p_stElement != NULL && WaterFx_bIsWaterMaterial(p_stElement)) {
            WaterFx_vAddObjectEIT(p_stObj, p_stElement, p_vParam);
            p_stElement->hMaterial->a_stMultiMaterial[0].ulTextureProperties |= GLI_C_ulTexPropWaterFx;
        }
        if (p_stElement != NULL && GrassFx_bIsGrassMaterial(p_stElement)) {
            GrassFx_vCreateEffectFromEIT(p_stElement);
            p_stElement->hMaterial->a_stMultiMaterial[0].ulTextureProperties |= GLI_C_ulTexPropGrassFx;
        }
        if (p_stElement != NULL && FireFx_bIsFireMaterial(p_stElement)) {
            FireFx_vAddObject(p_stElement);
            p_stElement->hMaterial->a_stMultiMaterial[0].ulTextureProperties |= GLI_C_ulTexPropFireFx;
        }
    }
    return 1;
}

/* 0x116660 : passe au jeu de lumières suivant si le courant a servi (bloc suivant, alloué au besoin, quand le
 * bloc est plein), puis le vide et y note l'alpha global et le masque de dessin
 * EN: move to the next light set if the current one has been used (next block, allocated as needed, when the
 * block is full), then empty it and record the global alpha and draw mask in it */
void GLI_DRV_vBeginNewLightSet(void)
{
    GLI_tdstZListe *p_stList = GLI_BIG_GLOBALS->p_stZList;
    GLI_tdstLightSetBlock *p_stNext;
    GLI_tdstInternalGlobalValues *p_stGlobals;

    if (p_stList->ulLightSetFlags & GLI_C_ulLightSetUsed) {
        if (p_stList->ulLightSetIndexInBlock == GLI_C_lLightSetsPerBlock) {
            if (p_stList->ulCurrentLightSetBlock == p_stList->ulNbAllocatedLightSetBlocks) {
                p_stList->p_stCurrentLightSetBlock->p_stNext =
                    (GLI_tdstLightSetBlock *)HMU_fn_p_vMalloc(sizeof(GLI_tdstLightSetBlock), 1);
                p_stList->p_stCurrentLightSetBlock->p_stNext->p_stNext = NULL;
                p_stList->ulNbAllocatedLightSetBlocks++;
            }
            p_stNext = p_stList->p_stCurrentLightSetBlock->p_stNext;
            p_stList->p_stCurrentLightSetBlock = p_stNext;
            p_stList->ulCurrentLightSetBlock++;
            p_stList->p_stCurrentLightSet = p_stNext->a_stSets;
            p_stList->ulLightSetIndexInBlock = 0;
        } else {
            p_stList->p_stCurrentLightSet++;
        }
    }
    p_stList->p_stCurrentLightSet->ucNbLights = 0;
    p_stList->p_stCurrentLightSet->ulAmbientColor = 0;
    p_stList->ulLightSetFlags = 0;
    p_stGlobals = GLI_BIG_GLOBALS;
    if (p_stGlobals->ulDrawMask & 8)
        p_stList->p_stCurrentLightSet->xGlobalAlpha = 1.0f;
    else
        p_stList->p_stCurrentLightSet->xGlobalAlpha = p_stGlobals->xGlobalAlpha;
    p_stList->p_stCurrentLightSet->ulDrawMask = GLI_BIG_GLOBALS->ulDrawMask;
}

/* 0x1023a0 : atténuation d'une lumière sphérique au centre de l'objet courant : échelle maximale de la matrice
 * courante en deçà du rayon proche (1 au centre exact), décroissance linéaire en distance au carré jusqu'au
 * rayon lointain, 0 au-delà. L'objet passé n'est pas utilisé.
 * EN: attenuation of a spherical light at the center of the current object: maximum scale of the current
 * matrix inside the near radius (1 at the exact center), linear decrease in squared distance up to the
 * far radius, 0 beyond. The object passed is not used. */
MTH_tdxReal GLI_fGetAttenuationFromSphericalLight(GLI_tdstLight *p_stLight, GEO_tdstGeometricObject *p_stObj)
{
    MTH_tdxReal xNear2 = p_stLight->xNear * p_stLight->xNear;
    MTH_tdxReal xFar2 = p_stLight->xFar * p_stLight->xFar;
    MTH4D_tdstVector *p_stLightPos = &p_stLight->stMatrix.stTransformMatrix.stCol_3;
    GLI_tdstInternalGlobalValues *p_stGlobals = GLI_BIG_GLOBALS;
    MTH_tdxReal xDX = p_stGlobals->stCurrentObjectCenter.xX - p_stLightPos->xX;
    MTH_tdxReal xDY = p_stGlobals->stCurrentObjectCenter.xY - p_stLightPos->xY;
    MTH_tdxReal xDZ = p_stGlobals->stCurrentObjectCenter.xZ - p_stLightPos->xZ;
    MTH_tdxReal xInvRange, xScale, xDist2, xResult = 0.0f;

    (void)p_stObj;
    if (xNear2 == xFar2)
        xInvRange = 1.0f;
    else
        xInvRange = 1.0f / (xFar2 - xNear2);
    xScale = MAT_fn_xGetMaxScale(p_stGlobals->p_stCurrentMatrix);
    xDist2 = xDX * xDX;
    if (xDist2 < xFar2) {
        xDist2 = R3_FMA(xDY, xDY, xDist2);
        if (xDist2 < xFar2) {
            xDist2 = R3_FMA(xDZ, xDZ, xDist2);
            if (xDist2 < xNear2)
                xResult = (0.0f == xDist2) ? 1.0f : xScale;
            else if (xDist2 < xFar2)
                xResult = xScale * (xInvRange * (xFar2 - xDist2));
        }
    }
    return xResult;
}

/* 0x12a1a0 : avance les phases de l'effet sinusoïdal (sommets et couleurs) de fréquence × 0,0128 × ulDT
 * EN: advance the sine effect phases (vertices and colors) by frequency × 0.0128 × ulDT */
void GLI_vUpdateEffectData(ubiU32 ulDT)
{
    MTH_tdxReal xStep = GLI_C_xSinusSpeedScale * (MTH_tdxReal)ulDT;
    MTH_tdxReal xMeshX = (MTH_tdxReal)GLI_g_a3_lSinusFreqMesh[0];
    MTH_tdxReal xMeshY = (MTH_tdxReal)GLI_g_a3_lSinusFreqMesh[1];
    MTH_tdxReal xMeshZ = (MTH_tdxReal)GLI_g_a3_lSinusFreqMesh[2];
    MTH_tdxReal xRLIX = (MTH_tdxReal)GLI_g_a3_lSinusFreqRLI[0];
    MTH_tdxReal xRLIY = (MTH_tdxReal)GLI_g_a3_lSinusFreqRLI[1];
    MTH_tdxReal xRLIZ = (MTH_tdxReal)GLI_g_a3_lSinusFreqRLI[2];
    MTH_tdxReal xPX = GLI_g_stSinusPhase.xX, xPY = GLI_g_stSinusPhase.xY, xPZ = GLI_g_stSinusPhase.xZ;
    MTH_tdxReal xRX = GLI_g_stSinusPhaseRLI.xX, xRY = GLI_g_stSinusPhaseRLI.xY, xRZ = GLI_g_stSinusPhaseRLI.xZ;

    GLI_g_stSinusPhase.xX = R3_FMA(xMeshX, xStep, xPX);
    GLI_g_stSinusPhase.xY = R3_FMA(xMeshY, xStep, xPY);
    GLI_g_stSinusPhase.xZ = R3_FMA(xMeshZ, xStep, xPZ);
    GLI_g_stSinusPhaseRLI.xX = R3_FMA(xRLIX, xStep, xRX);
    GLI_g_stSinusPhaseRLI.xY = R3_FMA(xRLIY, xStep, xRY);
    GLI_g_stSinusPhaseRLI.xZ = R3_FMA(xRLIZ, xStep, xRZ);
}

/* ######################################################################################################
 * Vague 2 : sprites du monde, sélection du matériau des générateurs de sprites, volumes
 * d'ombre et fondu instantané.
 * ######################################################################################################
 * EN: ######################################################################################################
 * Wave 2: world sprites, material selection of sprite generators, shadow
 * volumes and instant fade.
 * ###################################################################################################### */

#define GLI_C_ulMatTypeNoSort 0x00000400u        /* bit du type de matériau retiré pour les sprites transparents
                                                  * EN: material type bit removed for transparent sprites */
#define GLI_C_ulSpriteDrawMask 0xFFFFFBF7u       /* masque de dessin d'un sprite du monde : sans 0x400 ni 0x8
                                                  * EN: draw mask of a world sprite: without 0x400 or 0x8 */
#define GLI_C_ulDrawMaskSpriteGenerator 0x100u   /* le matériau courant des sprites est valable (supposé)
                                                  * EN: the current sprite material is valid (assumed) */
#define GLI_C_ulDrawMaskNoAlpha 0x8u             /* alpha global ignoré (supposé)
                                                  * EN: global alpha ignored (assumed) */
#define GLI_C_ulRenderTransparent 0x8000u
#define GLI_C_xOpaqueAlphaLimit 0.98f
#define GLI_C_ulShadowColor 0x55000000u          /* noir, alpha 0x55 | EN: black, alpha 0x55 */


/* 0x10e370 : dessine tout de suite un sprite du monde avec le matériau donné (blanc opaque) ; rend
 * GLI_g_ucWorldSpriteResult (lbz r3 en fin de fonction : mis à 1 par l'animation de texture quand elle s'arrête sur sa
 * dernière image, testé par AGO_vDisplayPart)
 * EN: immediately draw a world sprite with the given material (opaque white); returns
 * GLI_g_ucWorldSpriteResult (lbz r3 at function end: set to 1 by the texture animation when it stops on its
 * last image, tested by AGO_vDisplayPart) */
ubiU8 GLI_vDrawWorldSprite(float *p_fPoint, void *p_vMaterial, float fSizeX, float fSizeY,
                          GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulParam)
{
    ubiU32 ulSavedMask = GLI_BIG_GLOBALS->ulDrawMask;

    GLI_g_bDrawingWorldSprite = 1;
    GLI_g_bWorldSpriteFlag = 1;
    GLI_g_ucWorldSpriteResult = 0;
    GLI_g_xWorldSpriteParam = (float)ulParam;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = (GLI_tdstMaterial *)p_vMaterial;
    GLI_BIG_GLOBALS->ulDrawMask = GLI_C_ulSpriteDrawMask;
    GLI_BIG_GLOBALS->bTextureWithAlpha = 1;
    GLI_vDrawWorldSpriteNow(p_fPoint, fSizeX, fSizeY, p_stVpt, 0xFFFFFFFFu);
    GLI_BIG_GLOBALS->ulUnknown5a650 = 0;
    GLI_BIG_GLOBALS->ulDrawMask = ulSavedMask;
    GLI_g_bWorldSpriteFlag = 0;
    GLI_g_bDrawingWorldSprite = 0;
    return GLI_g_ucWorldSpriteResult;
}

/* 0x10e240 : même chose avec une couleur ; le masque de dessin est le type du matériau
 * EN: same thing with a color; the draw mask is the material type */
void GLI_vDrawWorldSpriteColor(float *p_fPoint, void *p_vMaterial, float fSizeX, float fSizeY,
                               GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulParam, ubiU32 ulColor)
{
    ubiU32 ulSavedMask = GLI_BIG_GLOBALS->ulDrawMask;

    GLI_g_bDrawingWorldSprite = 1;
    GLI_g_bWorldSpriteFlag = 1;
    GLI_g_ucWorldSpriteResult = 0;
    GLI_g_xWorldSpriteParam = (float)ulParam;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = (GLI_tdstMaterial *)p_vMaterial;
    GLI_BIG_GLOBALS->ulDrawMask = GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->xMaterialType;
    GLI_BIG_GLOBALS->bTextureWithAlpha = 1;
    GLI_vDrawWorldSpriteColorNow(p_fPoint, fSizeX, fSizeY, p_stVpt, ulColor);
    GLI_BIG_GLOBALS->ulUnknown5a650 = 0;
    GLI_BIG_GLOBALS->ulDrawMask = ulSavedMask;
    GLI_g_bWorldSpriteFlag = 0;
    GLI_g_bDrawingWorldSprite = 0;
}

/* 0x10f0c0 : dessine un sprite transparent mis en attente (le type de son matériau est rétabli ensuite)
 * EN: draw a queued transparent sprite (its material type is restored afterwards) */
void GLI_vDrawTransparentWorldSprites(GLI_tdstTransparentWorldSprite *p_stSprite)
{
    GLI_tdstMaterial *p_stMat;
    ubiU32 ulSavedType;

    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = p_stSprite->p_stMaterial;
    p_stMat = GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial;
    ulSavedType = p_stMat->xMaterialType;
    p_stMat->xMaterialType = ulSavedType & ~GLI_C_ulMatTypeNoSort;
    GLI_vDoMaterialSelection();
    GLI_DRV_vBeginNewLightSet();
    GLI_vDoTransparentTextureSelection();
    switch (p_stSprite->cType) {
    case GLI_C_cSprite:
        GLI_vDrawWorldSpriteNow(p_stSprite->a3_fPoint, p_stSprite->a3_fPoint2[0], p_stSprite->a3_fPoint2[1],
                                GLI_BIG_GLOBALS->p_stCurrentViewport, p_stSprite->ulColor);
        break;
    case GLI_C_cPlanarSprite:
        GLI_vDrawWorldPlanarSpriteNow(p_stSprite->a3_fPoint, p_stSprite->a3_fPoint2[0], p_stSprite->a3_fPoint2[1],
                                      GLI_BIG_GLOBALS->p_stCurrentViewport, p_stSprite->ulColor);
        break;
    case GLI_C_cOrthoPlanarSprite:
        GLI_vDrawWorldOrthoPlanarSpriteNow(p_stSprite->a3_fPoint, p_stSprite->a3_fPoint2[0],
                                           p_stSprite->a3_fPoint2[1], GLI_BIG_GLOBALS->p_stCurrentViewport,
                                           p_stSprite->ulColor, (MTH3D_tdstVector *)&p_stSprite->a3_fPoint2[2],
                                           (MTH3D_tdstVector *)&p_stSprite->a3_fPoint3[2]);
        break;
    case GLI_C_cQuad:
        GLI_vDrawWorldQuadNow(p_stSprite->a3_fPoint, p_stSprite->a3_fPoint2, p_stSprite->a3_fPoint3,
                              p_stSprite->a3_fPoint4, p_stSprite->ulColor);
        break;
    }
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->xMaterialType = ulSavedType;
}

/* 0x128e50 : matériau courant des générateurs de sprites (le matériau par défaut s'il n'y en a pas), puis
 * passage en rendu transparent si son opérateur de texture ou l'alpha global l'exigent
 * EN: current material of the sprite generators (the default material if there is none), then
 * switch to transparent rendering if its texture operator or the global alpha require it */
void GLI_vDoMaterialSelectionForSpriteGenerator(void)
{
    GLI_tdstInternalGlobalValues *p_stGlobals = GLI_BIG_GLOBALS;
    GLI_tdstMaterial *p_stMat;
    GLI_tdstTexture *p_stTex;
    ubiU8 bTextured, ucOp;

    if (!(p_stGlobals->ulDrawMask & GLI_C_ulDrawMaskSpriteGenerator) || p_stGlobals->p_stCurrentAnimatedMaterial == NULL)
        p_stGlobals->p_stCurrentAnimatedMaterial = GLI_g_p_stDefaultMaterial;
    p_stGlobals = GLI_BIG_GLOBALS;
    p_stGlobals->ulCurrentDrawMask = p_stGlobals->p_stCurrentAnimatedMaterial->xMaterialType & p_stGlobals->ulDrawMask;
    GLI_xRefreshAnimatedTexture(GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial);

    p_stGlobals = GLI_BIG_GLOBALS;
    p_stMat = p_stGlobals->p_stCurrentAnimatedMaterial;
    p_stTex = p_stMat->a_stMultiMaterial[0].pst_Texture;
    bTextured = p_stTex != NULL && p_stTex->bIsAvailable;
    if (bTextured) {
        ucOp = p_stMat->a_stMultiMaterial[0].c_Operator;
        if (ucOp == GLI_C_ucTexOpModulateAlpha || ucOp <= GLI_C_ucTexOpSelect || ucOp == GLI_C_ucTexOpBlend)
            goto transparent;
    }
    if (p_stGlobals->ulCurrentDrawMask & GLI_C_ulDrawMaskNoAlpha)
        return;
    if (!(p_stGlobals->xGlobalAlpha < GLI_C_xOpaqueAlphaLimit))
        return;
transparent:
    p_stGlobals->ulRenderFlags |= GLI_C_ulRenderTransparent;
    /* texture transparente sans couleur de transparence (chromakey)
     * EN: transparent texture without a transparency color (chromakey) */
    if (bTextured && !(GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->a_stMultiMaterial[0].pst_Texture->lTextureCaps
                       & TEX_C_ulCapsChromakey))
        GLI_BIG_GLOBALS->bTextureWithAlpha = 1;
}

/* 0x1268a0 : dessine les volumes d'ombre au stencil (faces avant puis arrière), puis assombrit l'écran là où
 * le stencil est marqué
 * EN: draw the shadow volumes to the stencil (front then back faces), then darken the screen where
 * the stencil is marked */
void GLI_fn_vDisplayShadowVolume(GLD_tdstViewportAttributes *p_stVpt)
{
    GLD_tdstSpecificAttributes *p_stSpecific = p_stVpt->p_vSpecificToXD;

    if (!GLI_g_bStencilAvailable)
        return;
    if (GLI_g_bShadowVolumeDisabled)
        return;
    GLI_fn_vDisplayShadowVolumeWithStencil_SetFrontFaces(p_stVpt);
    GLI_fn_vDrawAllDynamicModifierVolumes(1);
    GLI_fn_vDisplayShadowVolumeWithStencil_SetBackFaces(p_stVpt);
    GLI_fn_vDrawAllDynamicModifierVolumes(0);
    GLI_fn_vDisplayShadowVolumeWithStencil_SetDrawing(p_stVpt);
    GLI_g_p_stRLIForNextObject = (ISI_tdstColor_GLI *)1; /* valeur écrite par l'original
                                                          * EN: value written by the original */
    GLI_vSetSendingACharacter(0);
    GLI_BIG_GLOBALS->p_stCurrentCamera = (GLI_tdstCamera *)p_stSpecific->p_stCam;
    GLI_vDraw2DRectangleWithColor(0.0f, (float)p_stVpt->ulWidth, 0.0f,
                                  (float)p_stVpt->ulUnknown00, GLI_g_p_stShadowMaterial,
                                  GLI_C_ulShadowColor);
    GLI_fn_vDisableStencil(p_stVpt);
}

/* 0x124f80 : fondu d'entrée instantané : pendant les ulParam premières trames (hors pause), recouvre l'écran
 * d'un noir de moins en moins opaque ; ne fait que compter si le niveau garde la mémoire de transition
 * EN: instant fade-in: during the first ulParam frames (excluding pause), cover the screen
 * with a less and less opaque black; only counts if the level keeps the transition memory */
void GLI_fn_vDoInstantFadeIn(void)
{
    union {
        GLD_tdstViewportAttributes st;
        ubiU8 a_ucRaw[0x70];   /* GLD_bGetViewportAttributes copie 0x70 octets
                                * EN: GLD_bGetViewportAttributes copies 0x70 bytes */
    } uVpt;
    ubiU32 ulCounter, ulTotal, ulAlpha;

    if ((ubiU8)fn_bLevelHadTransitionMemory() && (ubiU8)fn_bLevelHasTransitionMemory()) {
        GLI_g_ulInstantFadeInCounter++;
        return;
    }
    ulCounter = GLI_g_ulInstantFadeInCounter;
    if (ulCounter >= GLI_g_ulInstantFadeInParam)
        return;
    GLI_g_ulInstantFadeInCounter = ulCounter + 1;
    if ((ubiU8)fn_bIsEngineInPause())
        return;
    GLD_bGetViewportAttributes(0, 0, &uVpt.st);
    ulTotal = GLI_g_ulInstantFadeInParam;
    ulAlpha = (ulTotal - GLI_g_ulInstantFadeInCounter) * 255 / ulTotal;
    GLI_vDraw2DRectangleWithColor(0.0f, (float)uVpt.st.ulWidth, 0.0f,
                                  (float)uVpt.st.ulHeight, GLI_g_p_stShadowMaterial,
                                  ulAlpha << 24);
}

/* ######################################################################################################
 * Vague 2 : conversion écran -> monde, sprites transparents des éléments
 * ######################################################################################################
 * EN: ######################################################################################################
 * Wave 2: screen -> world conversion, transparent sprites of elements
 * ###################################################################################################### */

#define GLI_C_xReferenceWidth 640.0f    /* coordonnées écran de référence : 640 x 480
                                         * EN: reference screen coordinates: 640 x 480 */
#define GLI_C_xReferenceHeight 480.0f
#define GLI_C_xReferenceCenterX 320.0f
#define GLI_C_xReferenceCenterY 240.0f
#define GLI_C_xOrthoScreen 0.1f         /* distance de l'écran d'une caméra orthographique
                                         * EN: screen distance of an orthographic camera */

/* 0x174940 : point du monde vu à la position écran (xX, xY) (référence 640 x 480) à la profondeur xZ, d'après
 * la caméra du viewport ; (0, 0, 0) pour un mode de caméra inconnu
 * EN: world point seen at screen position (xX, xY) (640 x 480 reference) at depth xZ, according to
 * the viewport camera; (0, 0, 0) for an unknown camera mode */
void GLI_vGet3DVertexFromScreenPos(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stOut, float xX,
                                   float xY, float xZ)
{
    GLI_tdstCamera *p_stCam;
    MTH3D_tdstVector stLocal;
    MAT_tdstTransformation stCamMatrix, stInvCamMatrix;
    float fRefX = GLI_C_xReferenceWidth * xX;
    float fRefY = GLI_C_xReferenceHeight * xY;
    float fWidth = (float)p_stVpt->ulWidth;
    float fRatio = fWidth / GLI_C_xReferenceWidth;
    float fScreen;
    ubiS32 lMode;

    p_stCam = (GLI_tdstCamera *)p_stVpt->p_vSpecificToXD->p_stCam;
    lMode = p_stCam->lCameraMode;
    if (lMode == GLI_C_lOrthoCamera || lMode == GLI_C_lOrthoCameraBis) {
        fScreen = GLI_C_xOrthoScreen;
    } else if (lMode == GLI_C_lPerspectiveCamera || lMode == GLI_C_lPerspectiveCameraBis) {
        fScreen = p_stCam->xScreen * (float)p_stVpt->ulWidth / GLI_C_xReferenceWidth;
    } else {
        p_stOut->xZ = 0.0f;
        p_stOut->xY = 0.0f;
        p_stOut->xX = 0.0f;
        return;
    }
    if (xZ == 0.0f) {
        stLocal.xX = (fRefX - GLI_C_xReferenceCenterX) / p_stCam->stScale.xX;
        stLocal.xZ = 0.0f;
        stLocal.xY = (fRefY - GLI_C_xReferenceCenterY) / p_stCam->stScale.xY;
    } else {
        stLocal.xX = (fRefX - GLI_C_xReferenceCenterX) / p_stCam->stScale.xX / xZ;
        stLocal.xY = (fRefY - GLI_C_xReferenceCenterY) / p_stCam->stScale.xY / xZ;
        stLocal.xZ = fScreen * ((1.0f + xZ) / xZ) / (fRatio * fRatio);
    }
    /* copie de la transformation de la caméra (l'original inverse une copie)
     * EN: copy of the camera transformation (the original inverts a copy) */
    stCamMatrix.eType = p_stCam->stMatrix.eType;
    GLI_fn_dCopyTransformationData(GLI_M_TransformationData(&stCamMatrix),
                                   GLI_M_TransformationData(&p_stCam->stMatrix));
    MAT_fn_vInvert(&stInvCamMatrix, &stCamMatrix);
    MAT_fn_vApplyOnVertex(p_stOut, &stInvCamMatrix, &stLocal);
}

/* 0x118c00 : dessine les sprites transparents d'un élément ; la matrice des sprites (orientée comme la caméra,
 * mise à l'échelle X de la matrice courante pour certains types) est calculée au premier sprite dessiné
 * EN: draw the transparent sprites of an element; the sprite matrix (oriented like the camera,
 * scaled by the X scale of the current matrix for some types) is computed at the first sprite drawn */
void GLI_fn_vSendTransparentSpriteElement(GLI_tdstElementSpriteView *p_stElement)
{
    GLI_tdstIndexedSpriteView *p_stSprite, *p_stEnd;
    GLI_tdstD3DMatrix stMatrix;
    MTH4D_tdstMatrix *p_stCamMatrix;
    MAT_tdstTransformation *p_stCurrent;
    ubiU8 bFirst = 1, bScaled;
    ubiU32 ulSavedMask, ulType;
    float fScale;
    ubiS32 i, j;

    /* la dernière ligne (sauf m[3][3]) n'est jamais écrite par l'original : pile à zéro
     * EN: the last row (except m[3][3]) is never written by the original: stack at zero */
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            stMatrix.m[i][j] = 0.0f;
#ifndef R3_NATIVE
    GLI_BIG_GLOBALS->p_stCurrentObject = p_stElement->p_stObject;
#else
    GLI_BIG_GLOBALS->p_stCurrentObject = GLI_fn_pGetSpriteElementObject(p_stElement);
#endif
    ulSavedMask = GLI_BIG_GLOBALS->ulDrawMask;
    GLI_BIG_GLOBALS->ulDrawMask = ulSavedMask & ~GLI_C_ulMatTypeNoSort;
    p_stSprite = p_stElement->d_stListOfSprites;
    p_stEnd = p_stSprite + p_stElement->xNbSprites;
    for (; p_stSprite != p_stEnd; p_stSprite++) {
        GLI_tdstMaterial *p_stMat = *p_stSprite->p_stSprite->p_hVisualMaterial; /* vague 7 : corrigé
                                                                                 * EN: wave 7: fixed */

        GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = p_stMat;
        GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = p_stMat; /* écrit deux fois par l'original
                                                                 * EN: written twice by the original */
        GLI_DRV_vBeginNewLightSet();
        GLI_vDoMaterialSelection();
        if (!(GLI_BIG_GLOBALS->ulRenderFlags & GLI_C_ulRenderTransparent))
            continue;
        GLI_vDoTransparentTextureSelection();
        if (bFirst) {
            p_stCurrent = GLI_g_p_stCurrentStackMatrix;
            ulType = (ubiU32)p_stCurrent->eType;
            p_stCamMatrix = &((GLI_tdstCamera *)GLI_BIG_GLOBALS->p_stCurrentViewport->p_vSpecificToXD->p_stCam)
                                 ->stMatrix.stTransformMatrix;
            /* types de matrice 3, 4, 6, 7 et 8 : avec échelle | EN: matrix types 3, 4, 6, 7 and 8: with scale */
            bScaled = ulType - 3 <= 5 && ((1u << (ulType - 3)) & 0x3b) != 0;
            if (bScaled) {
                fScale = MAT_fn_xGetXScale(p_stCurrent);
                stMatrix.m[0][0] = p_stCamMatrix->stCol_0.xX * fScale;
                stMatrix.m[0][1] = p_stCamMatrix->stCol_1.xX * fScale;
                stMatrix.m[0][2] = p_stCamMatrix->stCol_2.xX * fScale;
                stMatrix.m[1][0] = 0.0f;
                stMatrix.m[1][1] = 0.0f;
                stMatrix.m[1][2] = 0.0f;
                stMatrix.m[2][0] = p_stCamMatrix->stCol_0.xY * fScale;
                stMatrix.m[2][1] = p_stCamMatrix->stCol_1.xY * fScale;
                stMatrix.m[2][2] = p_stCamMatrix->stCol_2.xY * fScale;
            } else {
                stMatrix.m[0][0] = p_stCamMatrix->stCol_0.xX;
                stMatrix.m[2][0] = p_stCamMatrix->stCol_0.xY;
                stMatrix.m[1][0] = p_stCamMatrix->stCol_0.xZ;
                stMatrix.m[0][1] = p_stCamMatrix->stCol_1.xX;
                stMatrix.m[2][1] = p_stCamMatrix->stCol_1.xY;
                stMatrix.m[1][1] = p_stCamMatrix->stCol_1.xZ;
                stMatrix.m[0][2] = p_stCamMatrix->stCol_2.xX;
                stMatrix.m[2][2] = p_stCamMatrix->stCol_2.xY;
                stMatrix.m[1][2] = p_stCamMatrix->stCol_2.xZ;
            }
            stMatrix.m[2][3] = 0.0f;
            stMatrix.m[1][3] = 0.0f;
            stMatrix.m[0][3] = 0.0f;
            stMatrix.m[3][3] = 1.0f;
            bFirst = 0;
        }
        GLI_vDrawIndexedSprite(GLI_BIG_GLOBALS->p_stCurrentViewport, GLI_BIG_GLOBALS->p_stCurrentObject, p_stSprite,
                               &stMatrix);
    }
    GLI_BIG_GLOBALS->ulDrawMask = ulSavedMask;
}

/* ######################################################################################################
 * Vague 2 : volumes d'ombre dynamiques
 * ######################################################################################################
 * EN: ######################################################################################################
 * Wave 2: dynamic shadow volumes
 * ###################################################################################################### */

#define GLI_C_lMaxShadowFaces 15000            /* faces d'ombre au plus par trame
                                                * EN: maximum shadow faces per frame */
#define GLI_C_uwMatShadowPriority 0x0020       /* uiFlags : élément traité en premier, seul (supposé)
                                                * EN: uiFlags: element processed first, alone (assumed) */
#define GLI_C_ulMatCastShadow 0x00004000u      /* xMaterialType : l'élément projette une ombre (supposé)
                                                * EN: xMaterialType: the element casts a shadow (assumed) */

/* Dessine le volume d'ombre d'un élément et compte ses faces
 * EN: Draw the shadow volume of an element and count its faces */
static void GLI_fn_vDrawShadowElement(GEO_tdstElementIndexedTriangles *p_stElement, ubiS32 lNewCount)
{
    GLI_g_ulNbShadowFaces = lNewCount;
    GLI_g_ulShadowOpaqueFlag = p_stElement->hMaterial->xMaterialType & GLI_C_ulMatTypeNoSort;
    if (GLI_g_ulShadowOpaqueFlag)
        GLI_vDrawDynamicShadowElem_OnlyLonelyEdges_ForOpaqueObject(p_stElement, NULL);
    else
        GLI_vDrawDynamicShadowElem_OnlyLonelyEdges_ForTransparentObject(p_stElement, NULL);
}

/* 0x126c00 : volume d'ombre de l'objet courant. La direction des ombres est ramenée dans le repère de l'objet ;
 * si un élément est prioritaire, lui seul est dessiné, sinon tous ceux qui projettent une ombre, dans la limite de
 * 15 000 faces par trame.
 * EN: shadow volume of the current object. The shadow direction is brought into the object's frame of
 * reference; if an element has priority, only it is drawn, otherwise all those casting a shadow, within the
 * limit of 15,000 faces per frame. */
void GLI_vDrawDynamicShadow(void)
{
    MAT_tdstTransformation stInvMatrix;
    GEO_tdstGeometricObject *p_stObj;
    GEO_tdstElementIndexedTriangles *p_stElement;
    MTH_tdxReal xX, xY, xZ, xLength;
    ubiU32 ulCount;
    ubiS16 xNbElements;
    ubiS32 i;

    if (!GLI_g_bStencilAvailable)
        return;
    if (GLI_M_OutlineView(GLI_BIG_GLOBALS->p_stCurrentObject)->p_vOutlineEdges == NULL)
        GLI_vComputeEdges();
    GLI_M_CopyVector(&GLI_g_stLocalShadowDirection, &GLI_g_stShadowDirection);
    MAT_fn_vInvert(&stInvMatrix, GLI_BIG_GLOBALS->p_stCurrentMatrix);
    MAT_fn_vApplyOnVector(&GLI_g_stLocalShadowDirection, &stInvMatrix, &GLI_g_stShadowDirection);
    xX = GLI_g_stLocalShadowDirection.xX;
    xY = GLI_g_stLocalShadowDirection.xY;
    xZ = GLI_g_stLocalShadowDirection.xZ;
    xLength = GLI_g_xShadowExtrusionLength;
    GLI_g_stLocalShadowDirection4D.xX = xX;
    GLI_g_stLocalShadowDirection4D.xY = xY;
    GLI_g_stLocalShadowDirection4D.xZ = xZ;
    GLI_g_stLocalShadowDirection4D.xW = 0.0f;
    GLI_g_stLocalShadowExtrusion.xX = xLength * xX;
    GLI_g_stLocalShadowExtrusion.xY = xLength * xY;
    GLI_g_stLocalShadowExtrusion.xZ = xLength * xZ;
    GLI_g_stLocalShadowDirection.xX = 0.0f;
    GLI_g_stLocalShadowDirection.xY = 0.0f;
    GLI_g_stLocalShadowDirection.xZ = 0.0f;

    /* élément prioritaire : comparé au compte du début, dessiné seul
     * EN: priority element: compared with the count at the start, drawn alone */
    ulCount = GLI_g_ulNbShadowFaces;
    p_stObj = GLI_BIG_GLOBALS->p_stCurrentObject;
    xNbElements = p_stObj->xNbElements;
    for (i = 0; (ubiS16)i < xNbElements; i++) {
        if (p_stObj->d_xListOfElementsTypes[i] != GEO_C_xElementIndexedTriangles)
            continue;
        p_stElement = (GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[i];
        if (!(p_stElement->hMaterial->uiFlags & GLI_C_uwMatShadowPriority)
            || !(p_stElement->hMaterial->xMaterialType & GLI_C_ulMatCastShadow))
            continue;
        if (ulCount + (ubiU32)p_stElement->xNbFaces >= GLI_C_lMaxShadowFaces)
            continue;
        GLI_fn_vDrawShadowElement(p_stElement, GLI_g_ulNbShadowFaces + p_stElement->xNbFaces);
        return;
    }

    /* sinon : tous les éléments qui projettent une ombre | EN: otherwise: all the elements that cast a shadow */
    for (i = 0; (ubiS16)i < GLI_BIG_GLOBALS->p_stCurrentObject->xNbElements; i++) {
        p_stObj = GLI_BIG_GLOBALS->p_stCurrentObject;
        if (p_stObj->d_xListOfElementsTypes[i] != GEO_C_xElementIndexedTriangles)
            continue;
        p_stElement = (GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[i];
        if (!(p_stElement->hMaterial->xMaterialType & GLI_C_ulMatCastShadow))
            continue;
        ulCount = GLI_g_ulNbShadowFaces + p_stElement->xNbFaces;
        if (ulCount >= GLI_C_lMaxShadowFaces)
            continue;
        GLI_fn_vDrawShadowElement(p_stElement, ulCount);
    }
}

/* ######################################################################################################
 * Vague 2 : tampons de sommets
 * ######################################################################################################
 * EN: ######################################################################################################
 * Wave 2: vertex buffers
 * ###################################################################################################### */

/* 0x11fee0 : nombre de sommets distincts du tampon de sommets d'un élément : un sommet de face est nouveau si
 * aucun sommet déjà retenu n'a le même point et les mêmes index de texture dans tous les jeux. Table
 * temporaire : pour chaque sommet retenu, le point puis ses xNbUVSets index de texture.
 * EN: number of distinct vertices in an element's vertex buffer: a face vertex is new if
 * no vertex already kept has the same point and the same texture indices in all sets. Temporary
 * table: for each kept vertex, the point then its xNbUVSets texture indices. */
ubiU32 GLI_DX8_ulNbOfDifferentPointsForVB(GEO_tdstElementIndexedTriangles *p_stElement)
{
    ubiS16 *d_xPoints = (ubiS16 *)p_stElement->d_stListOfFacesTripled;          /* 3 index de point par face
                                                                                 * EN: 3 point indices per face */
    ubiS16 *d_xUVs = (ubiS16 *)p_stElement->d_stListOfFacesTripledIndexOfUV;     /* un bloc de 3 × xNbFaces par jeu
                                                                                  * EN: a block of 3 × xNbFaces per set */
    ubiS16 *d_xTable;
    ubiU32 ulNbDifferent = 0, ulVertex, ulStride, ulNbVertices, j, k;
    ubiS32 bFound;

    d_xTable = (ubiS16 *)HMU_fn_p_vMalloc((ubiU32)(p_stElement->xNbFaces * ((p_stElement->xNbUVSets + 1) * 3)) * 2,
                                          1);
    for (ulVertex = 0; ulVertex < (ubiU32)(p_stElement->xNbFaces * 3); ulVertex++, d_xPoints++) {
        ulNbVertices = (ubiU32)(p_stElement->xNbFaces * 3);
        bFound = 0;
        for (j = 0; j < ulNbDifferent; j++) {
            ulStride = (ubiU32)(p_stElement->xNbUVSets + 1);
            if (*d_xPoints != d_xTable[ulStride * j])
                continue;
            bFound = 1;
            for (k = 0; k < (ubiU32)(ubiS32)p_stElement->xNbUVSets; k++)
                if (d_xTable[ulStride * j + k + 1] != d_xUVs[ulVertex + k * ulNbVertices])
                    bFound = 0;
            if (bFound == 1)
                break;
        }
        if (bFound != 0)
            continue;
        d_xTable[(ubiU32)(p_stElement->xNbUVSets + 1) * ulNbDifferent] = *d_xPoints;
        for (k = 0; k < (ubiU32)(ubiS32)p_stElement->xNbUVSets; k++)
            d_xTable[(ubiU32)(p_stElement->xNbUVSets + 1) * ulNbDifferent + k + 1] =
                d_xUVs[ulVertex + k * (ubiU32)(p_stElement->xNbFaces * 3)];
        ulNbDifferent++;
    }
    HMU_fn_vFree((void **)&d_xTable, 1);
    return ulNbDifferent;
}

/* ######################################################################################################
 * Vague 2 : caméras des viewports
 * ######################################################################################################
 * EN: ######################################################################################################
 * Wave 2: viewport cameras
 * ###################################################################################################### */

/* Attributs de viewport : GLD_bGetViewportAttributes en copie 0x70 octets
 * EN: Viewport attributes: GLD_bGetViewportAttributes copies 0x70 bytes of them */
typedef union GLI_tduViewportCopy {
    GLD_tdstViewportAttributes st;
    ubiU8 a_ucRaw[0x70];
} GLI_tduViewportCopy;

/* 0x174b80 : adapte la caméra (la dernière donnée si NULL) au viewport. Résultat sur 16 bits : celui de
 * GLI_xAdjustCameraToViewport2, ou 0 si le périphérique ou le viewport n'existe pas.
 * EN: fit the camera (the last one given if NULL) to the viewport. 16-bit result: that of
 * GLI_xAdjustCameraToViewport2, or 0 if the device or viewport does not exist. */
ubiS16 GLI_xAdjustCameraToViewport(ubiS16 hDev, ubiS16 hVpt, GLI_tdstCamera *p_stCam)
{
    GLI_tdstDeviceAttributesView stDev;
    GLI_tduViewportCopy uVpt;

    if (!GLD_bGetDeviceAttributes(hDev, &stDev))
        return 0;
    if (!GLD_bGetViewportAttributes(hDev, hVpt, &uVpt.st))
        return 0;
    if (p_stCam == NULL)
        p_stCam = GLI_g_p_stLastViewportCamera;
    else
        GLI_g_p_stLastViewportCamera = p_stCam;
    return (ubiS16)GLI_xAdjustCameraToViewport2(&stDev, &uVpt.st, p_stCam);
}

/* 0x1738f0 : donne une caméra au viewport et l'y adapte. Résultat sur 16 bits comme ci-dessus ; si la caméra
 * était déjà en place, l'original rend les 16 bits bas de l'adresse des attributs propres au pilote.
 * EN: give a camera to the viewport and fit it there. 16-bit result as above; if the camera
 * was already in place, the original returns the low 16 bits of the address of the driver's own attributes. */
ubiS16 GLI_xSetViewportCamera(ubiS16 hDev, ubiS16 hVpt, GLI_tdstCamera *p_stCam)
{
    GLI_tduViewportCopy uVpt, uVpt2;
    GLI_tdstDeviceAttributesView stDev;
    GLD_tdstSpecificAttributes *p_stSpecific;
    GLI_tdstCamera *p_stAdjusted = p_stCam;

    if (!GLD_bGetViewportAttributes(hDev, hVpt, &uVpt.st))
        return 0;
    p_stSpecific = uVpt.st.p_vSpecificToXD;
    if ((GLI_tdstCamera *)p_stSpecific->p_stCam == p_stCam)
        return (ubiS16)(R3_uintptr_t)p_stSpecific; /* valeur laissée dans r3 | EN: value left in r3 */
    p_stSpecific->p_stCam = (GLD_tdstCamera_ *)p_stCam;
    if (!GLD_bGetDeviceAttributes(hDev, &stDev))
        return 0;
    if (!GLD_bGetViewportAttributes(hDev, hVpt, &uVpt2.st))
        return 0;
    if (p_stCam == NULL)
        p_stAdjusted = GLI_g_p_stLastViewportCamera;
    else
        GLI_g_p_stLastViewportCamera = p_stCam;
    return (ubiS16)GLI_xAdjustCameraToViewport2(&stDev, &uVpt2.st, p_stAdjusted);
}

/* ######################################################################################################
 * Vague 2 : sélection du matériau courant
 * ######################################################################################################
 * EN: ######################################################################################################
 * Wave 2: current material selection
 * ###################################################################################################### */

#define GLI_C_ulTexCapsUseMaterialColor 0x200u   /* lTextureCaps : la couleur du matériau teinte la texture
                                                    (supposé)
                                                    EN: lTextureCaps: the material color tints the texture
                                                    (assumed) */
#define GLI_C_ulTexCapsNoLighting 0x20u          /* lTextureCaps (supposé) | EN: lTextureCaps (assumed) */
#define GLI_C_ulDrawMaskLighted 0x04000000u      /* ulCurrentDrawMask (supposé) | EN: ulCurrentDrawMask (assumed) */

/* Couleur RVB du matériau sur 0..255 dans les trois octets bas (l'octet haut est nul)
 * EN: RGB color of the material on 0..255 in the low three bytes (the high byte is zero) */
static ubiU32 GLI_fn_ulMaterialRGB(GLI_tdstMaterial *p_stMat)
{
    ubiS32 lR = R3_FloatToS32(GLI_C_xAlphaToByte * p_stMat->stAmbient.xR);
    ubiS32 lG = R3_FloatToS32(GLI_C_xAlphaToByte * p_stMat->stAmbient.xG);
    ubiS32 lB = R3_FloatToS32(GLI_C_xAlphaToByte * p_stMat->stAmbient.xB);

    return (((ubiU32)lR & 0xff) << 16) | (((ubiU32)lG & 0xff) << 8) | ((ubiU32)lB & 0xff);
}

/* Début commun des sélections de matériau : matériau courant (le matériau par défaut s'il n'y en a pas, ou si
 * le masque de dessin ne l'autorise pas), masque combiné, rafraîchissement de la texture animée
 * EN: Common start of material selections: current material (the default material if there is none, or if
 * the draw mask does not allow it), combined mask, animated texture refresh */
static void GLI_fn_vSelectCurrentMaterial(void)
{
    GLI_tdstInternalGlobalValues *p_stGlobals = GLI_BIG_GLOBALS;

    if (!(p_stGlobals->ulDrawMask & GLI_C_ulDrawMaskSpriteGenerator) || p_stGlobals->p_stCurrentAnimatedMaterial == NULL)
        p_stGlobals->p_stCurrentAnimatedMaterial = GLI_g_p_stDefaultMaterial;
    p_stGlobals = GLI_BIG_GLOBALS;
    p_stGlobals->ulCurrentDrawMask = p_stGlobals->p_stCurrentAnimatedMaterial->xMaterialType & p_stGlobals->ulDrawMask;
    GLI_xRefreshAnimatedTexture(GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial);
}

/* Couleur ARGB : si la texture du premier étage le demande, la couleur du matériau remplace le RVB
 * EN: ARGB color: if the first stage texture requires it, the material color replaces the RGB */
static void GLI_fn_vStoreCurrentMaterialColor(GLI_tdstInternalGlobalValues *p_stGlobals, ubiU32 ulColor)
{
    GLI_tdstMaterial *p_stMat = p_stGlobals->p_stCurrentAnimatedMaterial;
    GLI_tdstTexture *p_stTex = p_stMat->a_stMultiMaterial[0].pst_Texture;

    if (p_stTex != NULL && (p_stTex->lTextureCaps & GLI_C_ulTexCapsUseMaterialColor))
        ulColor = (ulColor & 0xFF000000u) | GLI_fn_ulMaterialRGB(p_stMat);
    p_stGlobals->ulCurrentMaterialColor = ulColor;
}

/* Fin commune : couleurs ambiante et diffuse du matériau courant pour le pilote. xHalfAlpha : alpha de l'ambiante
 * pour les matériaux éclairés et les textures non éclairées.
 * EN: Common end: ambient and diffuse colors of the current material for the driver. xHalfAlpha: ambient alpha
 * for lit materials and unlit textures. */
static void GLI_fn_vComputeCurrentMaterialColors(MTH_tdxReal xHalfAlpha)
{
    GLI_tdstInternalGlobalValues *p_stGlobals;
    GLI_tdstTexture *p_stTex;

    /* copiées du matériau, ambiante += ambiante des lumières × diffuse
     * EN: copied from the material, ambient += light ambient × diffuse */
    GLI_BIG_GLOBALS->stCurrentAmbient = GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->stAmbient;
    GLI_BIG_GLOBALS->stCurrentDiffuse = GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->stDiffuse;
    GLI_BIG_GLOBALS->stCurrentAmbient.xR = R3_FMA(GLI_BIG_GLOBALS->stLightsAmbientColor.xR,
                                                  GLI_BIG_GLOBALS->stCurrentDiffuse.xR,
                                                  GLI_BIG_GLOBALS->stCurrentAmbient.xR);
    GLI_BIG_GLOBALS->stCurrentAmbient.xG = R3_FMA(GLI_BIG_GLOBALS->stLightsAmbientColor.xG,
                                                  GLI_BIG_GLOBALS->stCurrentDiffuse.xG,
                                                  GLI_BIG_GLOBALS->stCurrentAmbient.xG);
    GLI_BIG_GLOBALS->stCurrentAmbient.xB = R3_FMA(GLI_BIG_GLOBALS->stLightsAmbientColor.xB,
                                                  GLI_BIG_GLOBALS->stCurrentDiffuse.xB,
                                                  GLI_BIG_GLOBALS->stCurrentAmbient.xB);
    GLI_BIG_GLOBALS->stCurrentAmbient.xA = R3_FMA(GLI_BIG_GLOBALS->stLightsAmbientColor.xA,
                                                  GLI_BIG_GLOBALS->stCurrentDiffuse.xA,
                                                  GLI_BIG_GLOBALS->stCurrentAmbient.xA);

    /* alpha des couleurs | EN: alpha of the colors */
    p_stGlobals = GLI_BIG_GLOBALS;
    if (p_stGlobals->ulCurrentDrawMask & GLI_C_ulDrawMaskNoAlpha) {
        p_stGlobals->stCurrentDiffuse.xA = 0.0f;
        GLI_BIG_GLOBALS->stCurrentAmbient.xA = 1.0f;
    } else if (p_stGlobals->ulCurrentDrawMask & GLI_C_ulDrawMaskLighted) {
        p_stGlobals->stCurrentDiffuse.xA = 0.0f;
        GLI_BIG_GLOBALS->stCurrentAmbient.xA = xHalfAlpha;
    }

    /* texture non éclairée : diffuse nulle, ambiante uniforme | EN: unlit texture: zero diffuse, uniform ambient */
    p_stGlobals = GLI_BIG_GLOBALS;
    p_stTex = p_stGlobals->p_stCurrentAnimatedMaterial->a_stMultiMaterial[0].pst_Texture;
    if (p_stTex != (GLI_tdstTexture *)1 && p_stTex != NULL && (p_stTex->lTextureCaps & GLI_C_ulTexCapsNoLighting)
        && (p_stGlobals->ulCurrentDrawMask & GLI_C_ulDrawMaskLighted)) {
        p_stGlobals->stCurrentDiffuse.xR = 0.0f;
        GLI_BIG_GLOBALS->stCurrentDiffuse.xG = 0.0f;
        GLI_BIG_GLOBALS->stCurrentDiffuse.xB = 0.0f;
        GLI_BIG_GLOBALS->stCurrentDiffuse.xA = 0.0f;
        GLI_BIG_GLOBALS->stCurrentAmbient.xR = xHalfAlpha;
        GLI_BIG_GLOBALS->stCurrentAmbient.xG = xHalfAlpha;
        GLI_BIG_GLOBALS->stCurrentAmbient.xB = xHalfAlpha;
        GLI_BIG_GLOBALS->stCurrentAmbient.xA = xHalfAlpha;
    }

    GLI_BIG_GLOBALS->stCurrentAmbient.xR = GLI_BIG_GLOBALS->stCurrentAmbient.xR + GLI_g_xMaterialColorOffset;
    GLI_BIG_GLOBALS->stCurrentAmbient.xG = GLI_BIG_GLOBALS->stCurrentAmbient.xG + GLI_g_xMaterialColorOffset;
    GLI_BIG_GLOBALS->stCurrentAmbient.xB = GLI_BIG_GLOBALS->stCurrentAmbient.xB + GLI_g_xMaterialColorOffset;
    GLI_BIG_GLOBALS->stCurrentDiffuse.xR = GLI_BIG_GLOBALS->stCurrentDiffuse.xR + GLI_g_xMaterialColorOffset;
    GLI_BIG_GLOBALS->stCurrentDiffuse.xG = GLI_BIG_GLOBALS->stCurrentDiffuse.xG + GLI_g_xMaterialColorOffset;
    GLI_BIG_GLOBALS->stCurrentDiffuse.xB = GLI_BIG_GLOBALS->stCurrentDiffuse.xB + GLI_g_xMaterialColorOffset;
}

/* 0x1289e0 : prépare le matériau courant pour un rendu opaque : texture, couleur ARGB (alpha global), couleurs
 * ambiante et diffuse
 * EN: prepare the current material for opaque rendering: texture, ARGB color (global alpha), ambient
 * and diffuse colors */
void GLI_vDoMaterialSelection(void)
{
    GLI_tdstInternalGlobalValues *p_stGlobals;
    MTH_tdxReal xAlpha, xHalfAlpha;
    ubiU32 ulColor;
    ubiS32 lA;

    GLI_fn_vSelectCurrentMaterial();
    GLI_DRV_vDoOpaqueTextureSelection();
    p_stGlobals = GLI_BIG_GLOBALS;
    if (p_stGlobals->ulCurrentDrawMask & GLI_C_ulDrawMaskNoAlpha) {
        xHalfAlpha = 1.0f;
        ulColor = 0xFFFFFFFFu;
    } else {
        xAlpha = p_stGlobals->xGlobalAlpha;
        if (!(xAlpha < GLI_C_xOpaqueAlphaLimit)) {
            ulColor = p_stGlobals->p_stCurrentAnimatedMaterial->a_stMultiMaterial[0].pst_Texture != NULL
                          ? 0xFFFFFFFFu : 0xFF000000u;
            xHalfAlpha = 0.5f;
        } else {
            xHalfAlpha = 0.5f * xAlpha;
            lA = R3_FloatToS32(GLI_C_xAlphaToByte * xAlpha);
            ulColor = ((ubiU32)lA << 24) | GLI_fn_ulMaterialRGB(p_stGlobals->p_stCurrentAnimatedMaterial);
        }
    }
    GLI_fn_vStoreCurrentMaterialColor(p_stGlobals, ulColor);
    GLI_fn_vComputeCurrentMaterialColors(xHalfAlpha);
}

/* 0xf15a0 : même chose pour un rendu multitexture ; l'octet d'alpha est pris dans les bits bas de
 * 49152 + alpha (arrondi de alpha × 256)
 * EN: same thing for multitexture rendering; the alpha byte is taken from the low bits of
 * 49152 + alpha (rounding of alpha × 256) */
void GLI_DRV_vDoMultiTextureSelection(ubiU32 ulMode)
{
    GLI_tdstInternalGlobalValues *p_stGlobals;
    MTH_tdxReal xAlpha, xHalfAlpha;
    ubiU32 ulColor;

    GLI_fn_vSelectCurrentMaterial();
    GLI_DRV_vDoMultiTextureSelection1(ulMode);
    p_stGlobals = GLI_BIG_GLOBALS;
    if (p_stGlobals->ulCurrentDrawMask & GLI_C_ulDrawMaskNoAlpha) {
        ulColor = 0xFFFFFFFFu;
        xHalfAlpha = 1.0f;
    } else {
        xAlpha = p_stGlobals->xGlobalAlpha;
        if (!(xAlpha < GLI_C_xOpaqueAlphaLimit)) {
            ulColor = 0xFFFFFFFFu;
            xHalfAlpha = 0.5f;
        } else {
            xHalfAlpha = 0.5f * xAlpha;
            ulColor = (R3_FloatBits(16384.0f + (32768.0f + xAlpha)) << 24)
                      | GLI_fn_ulMaterialRGB(p_stGlobals->p_stCurrentAnimatedMaterial);
        }
    }
    GLI_fn_vStoreCurrentMaterialColor(p_stGlobals, ulColor);
    GLI_fn_vComputeCurrentMaterialColors(xHalfAlpha);
}

/* ######################################################################################################
 * Vague 2 : sprites du monde, dessin immédiat
 * ######################################################################################################
 * EN: ######################################################################################################
 * Wave 2: world sprites, immediate drawing
 * ###################################################################################################### */

/* Sommet n° lIndex après ceux déjà écrits (les globales sont relues à chaque accès, comme l'original)
 * EN: Vertex #lIndex after those already written (the globals are reread at each access, like the original) */
#define GLI_M_VB3DVertex(lIndex) (&GLI_g_d_stVB3D[GLI_g_lNbVerticesInVB3D + (lIndex)])

/* Écrit la position et la couleur des quatre sommets d'un sprite face à la caméra : centre p_fPoint,
 * demi-axes stX (axe X de la caméra × taille X) et stY (axe Y × taille Y). Ordre des écritures de l'original.
 * EN: Write the position and color of the four vertices of a camera-facing sprite: center p_fPoint,
 * half-axes stX (camera X axis × X size) and stY (Y axis × Y size). Write order of the original. */
static void GLI_fn_vWriteWorldSpritePositions(float *p_fPoint, MTH3D_tdstVector *p_stX, MTH3D_tdstVector *p_stY,
                                              ubiU32 ulColor)
{
    GLI_M_VB3DVertex(1)->fX = p_stY->xX + (p_fPoint[0] + p_stX->xX);
    GLI_M_VB3DVertex(2)->fX = (p_fPoint[0] + p_stX->xX) - p_stY->xX;
    GLI_M_VB3DVertex(0)->fX = p_stY->xX + (p_fPoint[0] - p_stX->xX);
    GLI_M_VB3DVertex(3)->fX = (p_fPoint[0] - p_stX->xX) - p_stY->xX;
    GLI_M_VB3DVertex(2)->fZ = (p_fPoint[2] + p_stX->xZ) - p_stY->xZ;
    GLI_M_VB3DVertex(3)->fZ = (p_fPoint[2] - p_stX->xZ) - p_stY->xZ;
    GLI_M_VB3DVertex(0)->fZ = p_stY->xZ + (p_fPoint[2] - p_stX->xZ);
    GLI_M_VB3DVertex(1)->fZ = p_stY->xZ + (p_fPoint[2] + p_stX->xZ);
    GLI_M_VB3DVertex(0)->fY = p_stY->xY + (p_fPoint[1] - p_stX->xY);
    GLI_M_VB3DVertex(1)->fY = p_stY->xY + (p_fPoint[1] + p_stX->xY);
    GLI_M_VB3DVertex(2)->fY = (p_fPoint[1] + p_stX->xY) - p_stY->xY;
    GLI_M_VB3DVertex(3)->fY = (p_fPoint[1] - p_stX->xY) - p_stY->xY;
    GLI_M_VB3DVertex(3)->ulColor = ulColor;
    GLI_M_VB3DVertex(2)->ulColor = ulColor;
    GLI_M_VB3DVertex(1)->ulColor = ulColor;
    GLI_M_VB3DVertex(0)->ulColor = ulColor;
}

/* Coordonnées de texture des quatre sommets (rectangle (fU0, fV0) - (fU1, fV1), le sommet 0 en (fU0, fV1)),
 * puis les quatre sommets sont comptés
 * EN: Texture coordinates of the four vertices (rectangle (fU0, fV0) - (fU1, fV1), vertex 0 at (fU0, fV1)),
 * then the four vertices are counted */
static void GLI_fn_vWriteWorldSpriteUVs(float fU0, float fV0, float fU1, float fV1)
{
    GLI_M_VB3DVertex(0)->fU = fU0;
    GLI_M_VB3DVertex(1)->fU = fU1;
    GLI_M_VB3DVertex(2)->fU = fU1;
    GLI_M_VB3DVertex(3)->fU = fU0;
    GLI_M_VB3DVertex(0)->fV = fV1;
    GLI_M_VB3DVertex(1)->fV = fV1;
    GLI_M_VB3DVertex(2)->fV = fV0;
    GLI_M_VB3DVertex(3)->fV = fV0;
    GLI_g_lNbVerticesInVB3D += 4;
}

/* Demi-axes du sprite : colonnes X et Y de l'inverse de la caméra, mises à l'échelle
 * EN: Sprite half-axes: X and Y columns of the camera inverse, scaled */
static void GLI_fn_vWorldSpriteAxes(float fSizeX, float fSizeY, MTH3D_tdstVector *p_stX, MTH3D_tdstVector *p_stY)
{
    MTH4D_tdstMatrix *p_stInv = &GLI_g_stInvertedCameraMatrix.stTransformMatrix;

    p_stX->xX = p_stInv->stCol_0.xX * fSizeX;
    p_stX->xY = p_stInv->stCol_0.xY * fSizeX;
    p_stX->xZ = p_stInv->stCol_0.xZ * fSizeX;
    p_stY->xX = p_stInv->stCol_1.xX * fSizeY;
    p_stY->xY = p_stInv->stCol_1.xY * fSizeY;
    p_stY->xZ = p_stInv->stCol_1.xZ * fSizeY;
}

/* 0x10dcb0 : sprite blanc face à la caméra, alpha global ; le viewport et la couleur passés sont ignorés
 * EN: white camera-facing sprite, global alpha; the viewport and color passed are ignored */
void GLI_vDrawWorldSpriteNow(float *p_fPoint, float fSizeX, float fSizeY, GLD_tdstViewportAttributes *p_stVpt,
                             ubiU32 ulColor)
{
    MTH3D_tdstVector stX, stY;
    ubiU32 ulWhite;

    (void)p_stVpt;
    (void)ulColor;
    GLI_fn_vWorldSpriteAxes(fSizeX, fSizeY, &stX, &stY);
    ulWhite = ((ubiU32)R3_FloatToS32(GLI_C_xAlphaToByte * GLI_BIG_GLOBALS->xGlobalAlpha) << 24) | 0x00FFFFFFu;
    M_LockVB3DOpt(4);
    GLI_fn_vWriteWorldSpritePositions(p_fPoint, &stX, &stY, ulWhite);
    GLI_fn_vWriteWorldSpriteUVs(0.0f, 0.0f, 1.0f, 1.0f);
}

/* 0x10d950 : même chose avec la couleur donnée | EN: same thing with the given color */
void GLI_vDrawWorldSpriteColorNow(float *p_fPoint, float fSizeX, float fSizeY, GLD_tdstViewportAttributes *p_stVpt,
                                  ubiU32 ulColor)
{
    MTH3D_tdstVector stX, stY;

    (void)p_stVpt;
    GLI_fn_vWorldSpriteAxes(fSizeX, fSizeY, &stX, &stY);
    M_LockVB3DOpt(4);
    GLI_fn_vWriteWorldSpritePositions(p_fPoint, &stX, &stY, ulColor);
    GLI_fn_vWriteWorldSpriteUVs(0.0f, 0.0f, 1.0f, 1.0f);
}

/* Couleur blanche avec l'alpha global | EN: White color with the global alpha */
static ubiU32 GLI_fn_ulWhiteWithGlobalAlpha(void)
{
    return ((ubiU32)R3_FloatToS32(GLI_C_xAlphaToByte * GLI_BIG_GLOBALS->xGlobalAlpha) << 24) | 0x00FFFFFFu;
}


#define GLI_C_lSpriteAnimGrid 4                 /* planche d'animation : 4 x 4 images
                                                 * EN: animation sheet: 4 x 4 images */
#define GLI_C_xSpriteAnimCell 0.25f
#define GLI_C_xSpriteAnimDefaultPeriod 0.05f
#define GLI_C_xSpriteAnimTimeScale 0.001f

/* 0x104a10 : sprite animé : le matériau porte une planche de 4 x 4 images ; son diffus R donne le nombre
 * d'images, son diffus G la durée d'une image (0,05 si nulle). L'image dépend du temps écoulé depuis xStartTime
 * et reste sur la dernière une fois l'animation finie.
 * EN: animated sprite: the material holds a sheet of 4 x 4 images; its diffuse R gives the number
 * of images, its diffuse G the duration of an image (0.05 if zero). The image depends on the time elapsed
 * since xStartTime and stays on the last one once the animation is over. */
ubiU8 GLI_vDrawWorldSpriteWithUVAnimation(GLI_tdstMaterial *p_stMat, MTH3D_tdstVector *p_stPoint, float fSizeX,
                                         float fSizeY, float xStartTime)
{
    ubiU32 ulSavedMask = GLI_BIG_GLOBALS->ulDrawMask;
    MTH3D_tdstVector stX, stY;
    ubiU32 ulWhite, ulNbFrames, ulFrame, ulRow, ulColumn;
    float fPeriod, fFrame, fRowV, fRowV1, fColumnU;

    GLI_g_bWorldSpriteFlag = 1;
    GLI_g_xWorldSpriteParam = xStartTime;
    GLI_g_bDrawingWorldSprite = 1;
    GLI_g_ucWorldSpriteResult = 0;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = p_stMat;
    GLI_BIG_GLOBALS->ulDrawMask = GLI_C_ulSpriteDrawMask;
    GLI_BIG_GLOBALS->bTextureWithAlpha = 1;
    GLI_BIG_GLOBALS->ulUnknown5a650 = 0;
    GLI_BIG_GLOBALS->ulDrawMask = ulSavedMask;
    GLI_g_bWorldSpriteFlag = 0;
    GLI_g_bDrawingWorldSprite = 0;
    GLI_fn_vWorldSpriteAxes(fSizeX, fSizeY, &stX, &stY);
    ulWhite = GLI_fn_ulWhiteWithGlobalAlpha();
    M_LockVB3DOpt(4);
    GLI_fn_vWriteWorldSpritePositions(&p_stPoint->xX, &stX, &stY, ulWhite);

    /* image courante | EN: current image */
    ulNbFrames = GLI_fn_ulFloatToU32(p_stMat->stDiffuse.xR);
    fPeriod = p_stMat->stDiffuse.xG;
    if (0.0f == fPeriod)
        fPeriod = GLI_C_xSpriteAnimDefaultPeriod;
    ulFrame = GLI_fn_ulFloatToU32(GLI_C_xSpriteAnimTimeScale
                                  * ((GLI_g_xCyclingTexturesTime - xStartTime) / (fPeriod * GLI_g_xFrameLengthScale)));
    fFrame = (float)ulFrame;
    if ((float)ulFrame - (float)ulNbFrames >= 0.0f) /* fsel : dernière image une fois l'animation finie
                                                     * EN: fsel: last image once the animation is over */
        fFrame = (float)(ulNbFrames - 1);
    ulRow = GLI_fn_ulFloatToU32(GLI_C_xSpriteAnimCell * fFrame);
    fRowV = GLI_C_xSpriteAnimCell * (float)ulRow;
    fRowV1 = GLI_C_xSpriteAnimCell + fRowV;
    ulColumn = GLI_fn_ulFloatToU32(fFrame) - ulRow * GLI_C_lSpriteAnimGrid;
    fColumnU = GLI_C_xSpriteAnimCell * (float)ulColumn;
    GLI_fn_vWriteWorldSpriteUVs(fColumnU, 1.0f - fRowV, GLI_C_xSpriteAnimCell + fColumnU, 1.0f - fRowV1);
    return GLI_g_ucWorldSpriteResult;   /* lbz r3 en fin de fonction, comme GLI_vDrawWorldSprite
                                         * EN: lbz r3 at function end, like GLI_vDrawWorldSprite */
}

/* 0x1050c0 : sprite blanc face à la caméra (alpha global) avec ses coordonnées de texture : rectangle (xU0, xV0) -
 * (xU1, xV1), le sommet 0 en (xU0, xV1). Matériau et masque de dessin posés puis aussitôt rétablis, comme
 * GLI_vDrawWorldSpriteWithUVAnimation ; écrit dans le tampon 3D (dessin plus tard). p_stVpt n'est pas lu. Rend
 * GLI_g_ucWorldSpriteResult.
 * EN: white camera-facing sprite (global alpha) with its texture coordinates: rectangle (xU0, xV0) -
 * (xU1, xV1), vertex 0 at (xU0, xV1). Material and draw mask set then immediately restored, like
 * GLI_vDrawWorldSpriteWithUVAnimation; written to the 3D buffer (drawn later). p_stVpt is not read. Returns
 * GLI_g_ucWorldSpriteResult. */
ubiU8 GLI_vDrawWorldSpriteWithUVs(float *p_fPoint, void *p_vMaterial, float fSizeX, float fSizeY, float xU0,
                                  float xV0, float xU1, float xV1, GLD_tdstViewportAttributes *p_stVpt,
                                  ubiU32 ulParam)
{
    ubiU32 ulSavedMask = GLI_BIG_GLOBALS->ulDrawMask;
    MTH3D_tdstVector stX, stY;
    ubiU32 ulWhite;

    (void)p_stVpt;
    GLI_g_bDrawingWorldSprite = 1;
    GLI_g_bWorldSpriteFlag = 1;
    GLI_g_xWorldSpriteParam = (float)ulParam;
    GLI_g_ucWorldSpriteResult = 0;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = (GLI_tdstMaterial *)p_vMaterial;
    GLI_BIG_GLOBALS->ulDrawMask = GLI_C_ulSpriteDrawMask;
    GLI_BIG_GLOBALS->bTextureWithAlpha = 1;
    GLI_BIG_GLOBALS->ulUnknown5a650 = 0;
    GLI_BIG_GLOBALS->ulDrawMask = ulSavedMask;
    GLI_g_bWorldSpriteFlag = 0;
    GLI_g_bDrawingWorldSprite = 0;
    GLI_fn_vWorldSpriteAxes(fSizeX, fSizeY, &stX, &stY);
    ulWhite = GLI_fn_ulWhiteWithGlobalAlpha();
    M_LockVB3DOpt(4);
    GLI_fn_vWriteWorldSpritePositions(p_fPoint, &stX, &stY, ulWhite);
    GLI_fn_vWriteWorldSpriteUVs(xU0, xV0, xU1, xV1);
    return GLI_g_ucWorldSpriteResult;
}

/* 0x104570 GLI_vDrawWorldSpriteWithUVsOrientedOpt__FP17MTH3D_tdstVector_P17GLI_tdstMaterial_ffffffP27GLD_tdstViewportAttributes_Ulf
 * (vague 22) : comme GLI_vDrawWorldSpriteWithUVs, mais le sprite tourne de xAngle (radians) dans le plan de
 * l'écran : ses demi-axes X et Y sont tournés avant l'écriture des sommets. p_stVpt n'est pas lu. Rend
 * GLI_g_ucWorldSpriteResult. Appelée par les cibles AGO3 (indicateur de visée).
 * EN:
 * GLI_vDrawWorldSpriteWithUVsOrientedOpt__FP17MTH3D_tdstVector_P17GLI_tdstMaterial_ffffffP27GLD_tdstViewportAttributes_Ulf
 * (wave 22): like GLI_vDrawWorldSpriteWithUVs, but the sprite is rotated by xAngle (radians) in the screen
 * plane: its X and Y half-axes are rotated before the vertices are written. p_stVpt is not read. Returns
 * GLI_g_ucWorldSpriteResult. Called by the AGO3 targets (aiming indicator). */
ubiU8 GLI_vDrawWorldSpriteWithUVsOrientedOpt(MTH3D_tdstVector *p_stPoint, void *p_vMaterial, float fSizeX,
                                             float fSizeY, float xU0, float xV0, float xU1, float xV1,
                                             GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulParam, float xAngle)
{
    ubiU32 ulSavedMask = GLI_BIG_GLOBALS->ulDrawMask;
    MTH3D_tdstVector stX, stY, stRotX, stRotY, stCosY, stSinY;
    ubiU32 ulWhite;
    float fCos, fSin;

    (void)p_stVpt;
    GLI_g_bDrawingWorldSprite = 1;
    GLI_g_bWorldSpriteFlag = 1;
    GLI_g_xWorldSpriteParam = (float)ulParam;
    GLI_g_ucWorldSpriteResult = 0;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = (GLI_tdstMaterial *)p_vMaterial;
    GLI_BIG_GLOBALS->ulDrawMask = GLI_C_ulSpriteDrawMask;
    GLI_BIG_GLOBALS->bTextureWithAlpha = 1;
    GLI_BIG_GLOBALS->ulUnknown5a650 = 0;
    GLI_BIG_GLOBALS->ulDrawMask = ulSavedMask;
    GLI_g_bWorldSpriteFlag = 0;
    GLI_g_bDrawingWorldSprite = 0;
    GLI_fn_vWorldSpriteAxes(fSizeX, fSizeY, &stX, &stY);
    ulWhite = GLI_fn_ulWhiteWithGlobalAlpha();

    /* rotation des demi-axes : X' = cos·X − sin·Y, Y' = sin·X + cos·Y
     * EN: rotation of the half-axes: X' = cos·X − sin·Y, Y' = sin·X + cos·Y */
    fCos = (float)cos(xAngle);
    fSin = (float)sin(xAngle);
    stCosY.xX = fCos * stY.xX;
    stCosY.xY = fCos * stY.xY;
    stCosY.xZ = fCos * stY.xZ;
    stSinY.xX = fSin * stY.xX;
    stSinY.xY = fSin * stY.xY;
    stSinY.xZ = fSin * stY.xZ;
    stRotX.xX = R3_FMS(fCos, stX.xX, stSinY.xX);
    stRotX.xY = R3_FMS(fCos, stX.xY, stSinY.xY);
    stRotX.xZ = R3_FMS(fCos, stX.xZ, stSinY.xZ);
    stRotY.xX = R3_FMA(fSin, stX.xX, stCosY.xX);
    stRotY.xY = R3_FMA(fSin, stX.xY, stCosY.xY);
    stRotY.xZ = R3_FMA(fSin, stX.xZ, stCosY.xZ);

    M_LockVB3DOpt(4);
    GLI_fn_vWriteWorldSpritePositions(&p_stPoint->xX, &stRotX, &stRotY, ulWhite);
    GLI_fn_vWriteWorldSpriteUVs(xU0, xV0, xU1, xV1);
    return GLI_g_ucWorldSpriteResult;
}

/* ######################################################################################################
 * Vague 2 : miroirs
 * ######################################################################################################
 * EN: ######################################################################################################
 * Wave 2: mirrors
 * ###################################################################################################### */

/* fsel de l'original : xTest >= 0 ? xIfPositive : xOtherwise (NaN -> xOtherwise)
 * EN: fsel of the original: xTest >= 0 ? xIfPositive : xOtherwise (NaN -> xOtherwise) */
#define GLI_M_FSel(xTest, xIfPositive, xOtherwise) (((xTest) >= 0.0f) ? (xIfPositive) : (xOtherwise))

/* Boîte englobante des points projetés, initialisée aux bornes du viewport (minimum X = +0x44, maximum X et Y =
 * +0x40, minimum Y = +0x3c, comme l'original) ; vrai si elle n'est vide sur aucun des deux axes (fcmpo … bf gt :
 * une comparaison avec NaN compte comme non vide). L'appelant (SCT_fn_vSendSectorWhereIAmToViewportWithMirror)
 * coupe le reflet et l'objet du miroir quand c'est faux.
 * EN: Bounding box of the projected points, initialized to the viewport bounds (minimum X = +0x44, maximum X and Y =
 * +0x40, minimum Y = +0x3c, like the original); true if it is empty on neither of the two axes (fcmpo … bf gt:
 * a comparison with NaN counts as non-empty). The caller (SCT_fn_vSendSectorWhereIAmToViewportWithMirror)
 * turns off the reflection and the mirror object when it is false. */
static ACP_tdxBool GLI_fn_bProjectedBoxIsVisible(GLI_tdstAligned2DVector *d_stProj, ubiS16 xNb, float fBound3c,
                                                 float fBound40, float fBound44)
{
    float fMinX = fBound44, fMaxX = fBound40, fMinY = fBound3c, fMaxY = fBound40;
    ubiS16 i;

    for (i = 0; i < xNb; i++) {
        float fX = d_stProj[i].xX, fY = d_stProj[i].xY;

        fMinX = GLI_M_FSel(fX - fMinX, fMinX, fX);
        fMaxX = GLI_M_FSel(fMaxX - fX, fMaxX, fX);
        fMinY = GLI_M_FSel(fY - fMinY, fMinY, fY);
        fMaxY = GLI_M_FSel(fMaxY - fY, fMaxY, fY);
    }
    return !(fMinX > fMaxX) && !(fMinY > fMaxY);
}

/* 0x173e90 : prépare la caméra pour un miroir : les 4 derniers points de l'objet (déformés par l'effet
 * sinusoïdal selon son état) sont passés dans le repère de la caméra ; le plan proche est avancé jusqu'au plus
 * proche d'entre eux (sans reculer). Le quadrilatère est ensuite découpé au plan proche et projeté ; rend vrai si
 * sa boîte englobante n'est pas vide (faux aussi quand les 4 points sont derrière le plan proche).
 * EN: prepare the camera for a mirror: the object's last 4 points (deformed by the sine
 * effect according to its state) are brought into the camera frame; the near plane is moved forward to the
 * closest of them (without moving back). The quadrilateral is then clipped at the near plane and projected;
 * returns true if its bounding box is not empty (also false when all 4 points are behind the near plane). */
ACP_tdxBool GLI_vAdjustCameraToMirror(GEO_tdstGeometricObject *p_stObj, MAT_tdstTransformation *p_stObjMatrix,
                                      MAT_tdstTransformation *p_stCamMatrix, GLI_tdstCamera *p_stCam,
                                      GLD_tdstViewportAttributes *p_stVpt, ubiS32 lMode)
{
    ubiU8 a4_bBehind[4];
    MTH3D_tdstVector a4_stPoints[4];
    MTH4D_tdstVector a4_stInCam[4];
    /* points découpés puis projections, à cheval comme dans la pile de l'original : la projection n° k écrase le
     * point découpé n° k + 5
     * EN: clipped points then projections, overlapping as on the original's stack: projection #k overwrites
     * clipped point #k + 5 */
    MTH4D_tdstVector a16_stWork[16];
    MTH4D_tdstVector *d_stClipped = a16_stWork;
    GLI_tdstAligned2DVector *d_stProj = (GLI_tdstAligned2DVector *)&a16_stWork[5];
    MAT_tdstTransformation stCompose;
    float fBound44 = (float)p_stVpt->ulClipBottomInPix;
    float fBound40 = (float)p_stVpt->ulClipRightInPix;
    float fBound3c = (float)p_stVpt->ulClipTopInPix;
    float fMinZ, fNear, fK;
    ubiS16 xPoint = p_stObj->xNbPoints, i, xNb, xNext;
    ubiU32 ulNegative;
    ubiU8 ucState;

    for (i = 0; i < 4; i++)
        GEO_vGetPointOfObject(p_stObj, &a4_stPoints[i], --xPoint);
    MAT_fn_vCompose(&stCompose, p_stCamMatrix, p_stObjMatrix);
    GLI_xSerialLinearOp(4, a4_stPoints, a4_stInCam, &stCompose);

    fMinZ = p_stCam->xFar;
    ulNegative = (ubiU32)lMode & 0x80000000u;
    for (i = 0; i < 4; i++) {
        ucState = GLI_g_ucSinusEffectState;
        if ((ucState == 1 && ulNegative == 0) || ((ubiS8)ucState == 2 && ulNegative != 0) || (ubiS8)ucState == 3)
            GLI_vSinusEffetOn3DVertex((MTH3D_tdstVector *)&a4_stInCam[i], (MTH3D_tdstVector *)&a4_stInCam[i]);
        fMinZ = GLI_M_FSel(fMinZ - a4_stInCam[i].xZ, a4_stInCam[i].xZ, fMinZ);
        a4_bBehind[i] = a4_stInCam[i].xZ < p_stCam->xNear ? 1 : 0;
    }
    fNear = GLI_M_FSel(p_stCam->xNear - fMinZ, p_stCam->xNear, fMinZ);
    p_stCam->xNear = fNear;

    if (!a4_bBehind[0] && !a4_bBehind[1] && !a4_bBehind[2] && !a4_bBehind[3]) {
        GLI_xSerialProjection(p_stCam, 4, a4_stInCam, d_stProj);
        return GLI_fn_bProjectedBoxIsVisible(d_stProj, 4, fBound3c, fBound40, fBound44);
    }
    if (a4_bBehind[0] && a4_bBehind[1] && a4_bBehind[2] && a4_bBehind[3])
        return 0;

    /* découpe au plan proche : un point derrière est remplacé par ses intersections avec les côtés vers ses
     * voisins visibles
     * EN: clipping at the near plane: a point behind is replaced by its intersections with the sides toward its
     * visible neighbors */
    xNb = 0;
    for (i = 0; i < 4; i++) {
        if (!a4_bBehind[i]) {
            d_stClipped[xNb].xX = a4_stInCam[i].xX;
            d_stClipped[xNb].xY = a4_stInCam[i].xY;
            d_stClipped[xNb].xZ = a4_stInCam[i].xZ;
            xNb++;
            continue;
        }
        xNext = (ubiS16)((i + 1) % 4);
        if (!a4_bBehind[xNext]) {
            fK = (fNear - a4_stInCam[i].xZ) / a4_stInCam[xNext].xZ;
            d_stClipped[xNb].xX = R3_FMA(fK, a4_stInCam[xNext].xX, a4_stInCam[i].xX);
            d_stClipped[xNb].xY = R3_FMA(fK, a4_stInCam[xNext].xY, a4_stInCam[i].xY);
            d_stClipped[xNb].xZ = fNear;
            xNb++;
        }
        xNext = (ubiS16)((i + 3) % 4);
        if (!a4_bBehind[xNext]) {
            fK = (fNear - a4_stInCam[i].xZ) / a4_stInCam[xNext].xZ;
            d_stClipped[xNb].xX = R3_FMA(fK, a4_stInCam[xNext].xX, a4_stInCam[i].xX);
            d_stClipped[xNb].xY = R3_FMA(fK, a4_stInCam[xNext].xY, a4_stInCam[i].xY);
            d_stClipped[xNb].xZ = fNear;
            xNb++;
        }
    }
    GLI_xSerialProjection(p_stCam, xNb, d_stClipped, d_stProj);
    return GLI_fn_bProjectedBoxIsVisible(d_stProj, xNb, fBound3c, fBound40, fBound44);
}

/* ######################################################################################################
 * Vague 2 : transformation de points
 * ######################################################################################################
 * EN: ######################################################################################################
 * Wave 2: point transformation
 * ###################################################################################################### */

/* 0x126420 : applique la transformation à lNb points (sortie en 4D, W non écrit). Le nombre de tours est celui de
 * l'original (fin du tableau calculée modulo 2^32). Rend dans f1 le dernier Y calculé ; si rien n'est
 * transformé, f1 n'est pas touché (indéfini ici).
 * EN: apply the transformation to lNb points (4D output, W not written). The iteration count is that of
 * the original (end of the array computed modulo 2^32). Returns in f1 the last Y computed; if nothing is
 * transformed, f1 is not touched (undefined here). */
MTH_tdxReal GLI_xSerialLinearOp(ubiS32 lNb, MTH3D_tdstVector *p_stIn, MTH4D_tdstVector *p_stOut,
                                MAT_tdstTransformation *p_stMatrix)
{
    MTH4D_tdstMatrix *p_stM = &p_stMatrix->stTransformMatrix;
    ubiU32 ulNb = GLI_fn_ulNbLoopIterations(p_stOut, lNb, sizeof(MTH4D_tdstVector));
    MTH_tdxReal xX, xY, xZ, xOutX, xOutZ, xF1;
    ubiU32 i;

    for (i = 0; i < ulNb; i++, p_stIn++, p_stOut++) {
        /* les trois coordonnées sont lues avant toute écriture (entrée et sortie peuvent se recouvrir)
         * EN: all three coordinates are read before any write (input and output may overlap) */
        xY = p_stIn->xY;
        xX = p_stIn->xX;
        xZ = p_stIn->xZ;
        /* toute la matrice est lue avant les écritures, comme l'original
         * EN: the whole matrix is read before the writes, like the original */
        xOutX = p_stM->stCol_3.xX
                + R3_FMA(p_stM->stCol_2.xX, xZ, R3_FMA(p_stM->stCol_0.xX, xX, p_stM->stCol_1.xX * xY));
        xF1 = p_stM->stCol_3.xY + R3_FMA(p_stM->stCol_2.xY, xZ, R3_FMA(p_stM->stCol_0.xY, xX, p_stM->stCol_1.xY * xY));
        xOutZ = p_stM->stCol_3.xZ
                + R3_FMA(p_stM->stCol_2.xZ, xZ, R3_FMA(p_stM->stCol_0.xZ, xX, p_stM->stCol_1.xZ * xY));
        p_stOut->xX = xOutX;
        p_stOut->xY = xF1;
        p_stOut->xZ = xOutZ;
    }
    return xF1;
}

/* ==== Vague 4 (lot affichage) : normales de l'effet sinusoïdal ==========================================
 * EN: ==== Wave 4 (display batch): sine effect normals ======================================================= */

/* Normale unitaire (les composantes sont relues en mémoire, comme dans l'original)
 * EN: Unit normal (the components are reread from memory, as in the original) */
static void GLI_fn_vNormalizeInPlace(MTH3D_tdstVector *p_stVector)
{
    MTH_tdxReal xY = p_stVector->xY, xX = p_stVector->xX, xZ = p_stVector->xZ;
    MTH_tdxReal xInvNorm = 1.0f / (MTH_tdxReal)sqrt(xZ * xZ + (xX * xX + xY * xY));

    p_stVector->xX = xInvNorm * p_stVector->xX;
    p_stVector->xY = xInvNorm * p_stVector->xY;
    p_stVector->xZ = xInvNorm * p_stVector->xZ;
}

/* 0x1299a0 : normale déformée par l'effet sinusoïdal en un point (dérivée des déplacements), normée.
 * p_stPoint et p_stNormal peuvent se recouvrir : chaque composante est relue après l'écriture de la précédente.
 * EN: normal deformed by the sine effect at a point (derivative of the displacements), normalized.
 * p_stPoint and p_stNormal may overlap: each component is reread after the previous one is written. */
void GLI_vSinusEffectOnNormals(MTH3D_tdstVector *p_stPoint, MTH3D_tdstVector *p_stNormal)
{
    MTH_tdxReal xBase = GLI_fn_xSinusBase();

    p_stNormal->xX = -GLI_fn_xSinusFromTable(
        xBase + (GLI_g_stSinusPhase.xX + R3_FMA(p_stPoint->xY, GLI_g_xSinusPreMultiplierY,
                                                p_stPoint->xZ * GLI_g_xSinusPreMultiplierZ)));
    p_stNormal->xY = -GLI_fn_xSinusFromTable(
        xBase + (GLI_g_stSinusPhase.xY + R3_FMA(p_stPoint->xX, GLI_g_xSinusPreMultiplierX,
                                                p_stPoint->xZ * GLI_g_xSinusPreMultiplierZ)));
    p_stNormal->xZ = GLI_fn_xSinusFromTable(
        xBase + (GLI_g_stSinusPhase.xZ + R3_FMA(p_stPoint->xY, GLI_g_xSinusPreMultiplierY,
                                                p_stPoint->xX * GLI_g_xSinusPreMultiplierX)));
    GLI_fn_vNormalizeInPlace(p_stNormal);
}

/* 0x129e40 : sommet déplacé par l'effet sinusoïdal (p_stDst) et normale déformée en ce point (p_stNormal, normée)
 * EN: vertex moved by the sine effect (p_stDst) and normal deformed at that point (p_stNormal, normalized) */
void GLI_vSinusEffetOn3DVertexDstSrcNormal(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc,
                                           MTH3D_tdstVector *p_stNormal)
{
    MTH_tdxReal xBase = GLI_fn_xSinusBase();
    MTH_tdxReal xSin, xSrc, xDstX, xDstY, xDstZ;

    xSin = GLI_fn_xSinusFromTable(xBase + (GLI_g_stSinusPhase.xX + R3_FMA(p_stSrc->xY, GLI_g_xSinusPreMultiplierY,
                                                                          p_stSrc->xZ * GLI_g_xSinusPreMultiplierZ)));
    xSrc = p_stSrc->xX;
    xDstX = R3_FMA(xSin, GLI_g_stSinusAmplitude.xX, xSrc);
    p_stNormal->xX = -xSin;
    xSin = GLI_fn_xSinusFromTable(xBase + (GLI_g_stSinusPhase.xY + R3_FMA(p_stSrc->xX, GLI_g_xSinusPreMultiplierX,
                                                                          p_stSrc->xZ * GLI_g_xSinusPreMultiplierZ)));
    xSrc = p_stSrc->xY;
    xDstY = R3_FMA(xSin, GLI_g_stSinusAmplitude.xY, xSrc);
    p_stNormal->xY = -xSin;
    xSin = GLI_fn_xSinusFromTable(xBase + (GLI_g_stSinusPhase.xZ + R3_FMA(p_stSrc->xY, GLI_g_xSinusPreMultiplierY,
                                                                          p_stSrc->xX * GLI_g_xSinusPreMultiplierX)));
    xSrc = p_stSrc->xZ;
    xDstZ = R3_FMA(xSin, GLI_g_stSinusAmplitude.xZ, xSrc);
    p_stNormal->xZ = xSin;
    p_stDst->xX = xDstX;
    p_stDst->xY = xDstY;
    p_stDst->xZ = xDstZ;
    GLI_fn_vNormalizeInPlace(p_stNormal);
}

/* ==== Vague 4 (lot affichage) : sprites du monde mis en attente =========================================
 * EN: ==== Wave 4 (display batch): queued world sprites ====================================================== */

#define GLI_C_lMaxTransparentWorldSprites 1024
#define GLI_C_ulRenderTransparent 0x8000u       /* ulRenderFlags : rendu transparent (supposé)
                                                 * EN: ulRenderFlags: transparent rendering (assumed) */
#define GLI_C_ulZListSpritePriority 128

extern GLI_tdstTransparentWorldSprite GLI_g_a_stTransparentWorldSprites[];
extern ubiU32 GLI_g_bDrawTransparentSpritesNow;
void GLI_vDoTransparentTextureSelection(void);

/* Sprite transparent suivant de la liste d'attente (NULL si elle est pleine)
 * EN: Next transparent sprite of the queue (NULL if it is full) */
static GLI_tdstTransparentWorldSprite *GLI_fn_p_stNewTransparentWorldSprite(void)
{
    ubiS32 lNb = GLI_g_lNbTransparentWorldSprites;

    if ((ubiU32)lNb == GLI_C_lMaxTransparentWorldSprites)
        return NULL;
    GLI_g_lNbTransparentWorldSprites = lNb + 1;
    return &GLI_g_a_stTransparentWorldSprites[lNb];
}

/* 0x10d720 : sprite plan du monde : dessiné tout de suite s'il est opaque, sinon mis en attente dans la liste
 * de tri (ou dessiné tout de suite si GLI_g_bDrawTransparentSpritesNow) ; rend GLI_g_ucWorldSpriteResult
 * EN: flat world sprite: drawn immediately if opaque, otherwise queued in the sort
 * list (or drawn immediately if GLI_g_bDrawTransparentSpritesNow); returns GLI_g_ucWorldSpriteResult */
ubiU8 GLI_vDrawWorldPlanarSprite(float *p_fPoint, void *p_vMaterial, float fSizeX, float fSizeY,
                                GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulParam)
{
    ubiU32 ulSavedMask = GLI_BIG_GLOBALS->ulDrawMask;

    GLI_g_bDrawingWorldSprite = 1;
    GLI_g_bWorldSpriteFlag = 1;
    GLI_g_ucWorldSpriteResult = 0;
    GLI_g_xWorldSpriteParam = (float)ulParam;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = (GLI_tdstMaterial *)p_vMaterial;
    GLI_BIG_GLOBALS->ulDrawMask &= GLI_C_ulSpriteDrawMask;
    GLI_BIG_GLOBALS->ulCurrentDrawMask = GLI_BIG_GLOBALS->ulDrawMask;
    GLI_BIG_GLOBALS->bTextureWithAlpha = 1;
    GLI_BIG_GLOBALS->ulUnknown5a650 = 1;
    GLI_vDoMaterialSelection();
    if ((GLI_BIG_GLOBALS->ulRenderFlags & GLI_C_ulRenderTransparent) == 0) {
        GLI_vDrawWorldPlanarSpriteNow(p_fPoint, fSizeX, fSizeY, p_stVpt, GLI_BIG_GLOBALS->ulCurrentMaterialColor);
    } else if (GLI_g_bDrawTransparentSpritesNow != 0) {
        GLI_DRV_vBeginNewLightSet();
        GLI_vDoTransparentTextureSelection();
        GLI_vDrawWorldPlanarSpriteNow(p_fPoint, fSizeX, fSizeY, p_stVpt, GLI_BIG_GLOBALS->ulCurrentMaterialColor);
    } else {
        ubiU32 ulColor = GLI_BIG_GLOBALS->ulCurrentMaterialColor;
        GLI_tdstTransparentWorldSprite *p_stSprite = GLI_fn_p_stNewTransparentWorldSprite();

        if (p_stSprite != NULL) {
            p_stSprite->cType = GLI_C_cPlanarSprite;
            R3_MemMove(p_stSprite->a3_fPoint, p_fPoint, sizeof(p_stSprite->a3_fPoint));
            p_stSprite->p_stMaterial = (GLI_tdstMaterial *)p_vMaterial;
            p_stSprite->a3_fPoint2[0] = fSizeX;
            p_stSprite->a3_fPoint2[1] = fSizeY;
            p_stSprite->ulColor = ulColor;
            GLI_v_AddNodeInZList(p_stSprite, GLI_C_ulZListSpritePriority, 0);
        }
    }
    GLI_BIG_GLOBALS->ulUnknown5a650 = 0;
    GLI_BIG_GLOBALS->ulDrawMask = ulSavedMask;
    GLI_g_bWorldSpriteFlag = 0;
    GLI_g_bDrawingWorldSprite = 0;
    return GLI_g_ucWorldSpriteResult;   /* lbz r3 en fin de fonction | EN: lbz r3 at function end */
}

/* 0x10e490 : quadrilatère du monde (quatre sommets) : comme GLI_vDrawWorldPlanarSprite
 * EN: world quadrilateral (four vertices): like GLI_vDrawWorldPlanarSprite */
void GLI_vDrawWorldQuad(GLD_tdstViewportAttributes *p_stVpt, float *p_fA, float *p_fB, float *p_fC, float *p_fD,
                        void *p_vMaterial)
{
    GLI_tdstInternalGlobalValues *p_stGlobals = GLI_BIG_GLOBALS;

    (void)p_stVpt;
    p_stGlobals->p_stCurrentObject = NULL;
    GLI_g_bWorldSpriteFlag = 1;
    GLI_g_xWorldSpriteParam = 1.0f;
    GLI_g_bDrawingWorldSprite = 1;
    GLI_g_ucWorldSpriteResult = 0;
    p_stGlobals->p_stCurrentAnimatedMaterial = (GLI_tdstMaterial *)p_vMaterial;
    p_stGlobals->ulDrawMask = GLI_C_ulSpriteDrawMask;
    GLI_vDoMaterialSelection();
    if ((p_stGlobals->ulRenderFlags & GLI_C_ulRenderTransparent) == 0) {
        GLI_vDrawWorldQuadNow(p_fA, p_fB, p_fC, p_fD, p_stGlobals->ulCurrentMaterialColor);
    } else if (GLI_g_bDrawTransparentSpritesNow != 0) {
        GLI_DRV_vBeginNewLightSet();
        GLI_vDoTransparentTextureSelection();
        GLI_vDrawWorldQuadNow(p_fA, p_fB, p_fC, p_fD, p_stGlobals->ulCurrentMaterialColor);
    } else {
        ubiU32 ulColor = p_stGlobals->ulCurrentMaterialColor;
        GLI_tdstTransparentWorldSprite *p_stSprite = GLI_fn_p_stNewTransparentWorldSprite();

        if (p_stSprite != NULL) {
            p_stSprite->cType = GLI_C_cQuad;
            R3_MemMove(p_stSprite->a3_fPoint, p_fA, sizeof(p_stSprite->a3_fPoint));
            R3_MemMove(p_stSprite->a3_fPoint2, p_fB, sizeof(p_stSprite->a3_fPoint2));
            R3_MemMove(p_stSprite->a3_fPoint3, p_fC, sizeof(p_stSprite->a3_fPoint3));
            R3_MemMove(p_stSprite->a3_fPoint4, p_fD, sizeof(p_stSprite->a3_fPoint4));
            p_stSprite->p_stMaterial = (GLI_tdstMaterial *)p_vMaterial;
            p_stSprite->ulColor = ulColor;
            GLI_v_AddNodeInZList(p_stSprite, GLI_C_ulZListSpritePriority, 0);
        }
    }
    GLI_g_bWorldSpriteFlag = 0;
    GLI_g_bDrawingWorldSprite = 0;
}

void GLI_fn_vSetRenderParametersBeforeTransparencyFace(void);

/* Partie commune des deux sprites plans orientés (le masque de dessin est déjà posé) : dessin tout de suite ou mise
 * en attente avec ses deux axes ; bColorFromMaterial : couleur du matériau au lieu de ulColor
 * EN: Common part of the two oriented flat sprites (the draw mask is already set): immediate drawing or queuing
 * with its two axes; bColorFromMaterial: material color instead of ulColor */
static void GLI_fn_vDrawWorldOrthoPlanarSprite(float *p_fPoint, void *p_vMaterial, float fSizeX, float fSizeY,
                                               GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stAxis1,
                                               MTH3D_tdstVector *p_stAxis2, ubiU32 ulColor,
                                               ACP_tdxBool bColorFromMaterial)
{
    GLI_vDoMaterialSelection();
    GLI_BIG_GLOBALS->bTextureWithAlpha = 1;
    GLI_BIG_GLOBALS->ulUnknown5a650 = 1;
    if ((GLI_BIG_GLOBALS->ulRenderFlags & GLI_C_ulRenderTransparent) == 0) {
        if (bColorFromMaterial)
            ulColor = GLI_BIG_GLOBALS->ulCurrentMaterialColor;
        GLI_vDrawWorldOrthoPlanarSpriteNow(p_fPoint, fSizeX, fSizeY, p_stVpt, ulColor, p_stAxis1, p_stAxis2);
    } else if (GLI_g_bDrawTransparentSpritesNow != 0) {
        GLI_DRV_vBeginNewLightSet();
        GLI_fn_vSetRenderParametersBeforeTransparencyFace();
        GLI_vDoTransparentTextureSelection();
        if (bColorFromMaterial)
            ulColor = GLI_BIG_GLOBALS->ulCurrentMaterialColor;
        GLI_vDrawWorldOrthoPlanarSpriteNow(p_fPoint, fSizeX, fSizeY, p_stVpt, ulColor, p_stAxis1, p_stAxis2);
    } else {
        GLI_tdstTransparentWorldSprite *p_stSprite;

        if (bColorFromMaterial)
            ulColor = GLI_BIG_GLOBALS->ulCurrentMaterialColor;
        p_stSprite = GLI_fn_p_stNewTransparentWorldSprite();
        if (p_stSprite != NULL) {
            p_stSprite->cType = GLI_C_cOrthoPlanarSprite;
            R3_MemMove(p_stSprite->a3_fPoint, p_fPoint, sizeof(p_stSprite->a3_fPoint));
            p_stSprite->p_stMaterial = (GLI_tdstMaterial *)p_vMaterial;
            p_stSprite->a3_fPoint2[0] = fSizeX;
            p_stSprite->a3_fPoint2[1] = fSizeY;
            /* les deux axes suivent la taille (mêmes emplacements que dans GLI_vDrawTransparentWorldSprites)
             * EN: both axes follow the size (same locations as in GLI_vDrawTransparentWorldSprites) */
            R3_MemMove(&p_stSprite->a3_fPoint2[2], p_stAxis1, sizeof(MTH3D_tdstVector));
            R3_MemMove(&p_stSprite->a3_fPoint3[2], p_stAxis2, sizeof(MTH3D_tdstVector));
            p_stSprite->ulColor = ulColor;
            GLI_v_AddNodeInZList(p_stSprite, GLI_C_ulZListSpritePriority, 0);
        }
    }
}

/* 0x10cd30 : sprite plan orienté par deux axes, de couleur donnée, masque de dessin sans les bits 0x408
 * EN: flat sprite oriented by two axes, of given color, draw mask without the 0x408 bits */
void GLI_vDrawWorldOrthoPlanarSpriteColor(float *p_fPoint, void *p_vMaterial, float fSizeX, float fSizeY,
                                          GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulParam,
                                          MTH3D_tdstVector *p_stAxis1, MTH3D_tdstVector *p_stAxis2, ubiU32 ulColor)
{
    ubiU32 ulSavedMask = GLI_BIG_GLOBALS->ulDrawMask, ulMask;

    GLI_g_bDrawingWorldSprite = 1;
    GLI_g_bWorldSpriteFlag = 1;
    GLI_g_ucWorldSpriteResult = 0;
    GLI_g_xWorldSpriteParam = (float)ulParam;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = (GLI_tdstMaterial *)p_vMaterial;
    ulMask = GLI_BIG_GLOBALS->ulDrawMask & GLI_C_ulSpriteDrawMask;
    GLI_BIG_GLOBALS->ulDrawMask = ulMask;
    GLI_BIG_GLOBALS->ulCurrentDrawMask = ulMask;
    GLI_fn_vDrawWorldOrthoPlanarSprite(p_fPoint, p_vMaterial, fSizeX, fSizeY, p_stVpt, p_stAxis1, p_stAxis2, ulColor,
                                       0);
    GLI_BIG_GLOBALS->ulUnknown5a650 = 0;
    GLI_BIG_GLOBALS->ulDrawMask = ulSavedMask;
    GLI_g_bWorldSpriteFlag = 0;
    GLI_g_bDrawingWorldSprite = 0;
}

/* 0x10cfc0 : même chose, couleur du matériau, masque de dessin = type du matériau ; rend GLI_g_ucWorldSpriteResult
 * EN: same thing, material color, draw mask = material type; returns GLI_g_ucWorldSpriteResult */
ubiU8 GLI_vDrawWorldOrthoPlanarSprite(float *p_fPoint, void *p_vMaterial, float fSizeX, float fSizeY,
                                      GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulParam,
                                      MTH3D_tdstVector *p_stAxis1, MTH3D_tdstVector *p_stAxis2)
{
    ubiU32 ulSavedMask = GLI_BIG_GLOBALS->ulDrawMask, ulMask;

    GLI_g_bDrawingWorldSprite = 1;
    GLI_g_bWorldSpriteFlag = 1;
    GLI_g_ucWorldSpriteResult = 0;
    GLI_g_xWorldSpriteParam = (float)ulParam;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = (GLI_tdstMaterial *)p_vMaterial;
    ulMask = GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->xMaterialType;
    GLI_BIG_GLOBALS->ulDrawMask = ulMask;
    GLI_BIG_GLOBALS->ulCurrentDrawMask = ulMask;
    GLI_fn_vDrawWorldOrthoPlanarSprite(p_fPoint, p_vMaterial, fSizeX, fSizeY, p_stVpt, p_stAxis1, p_stAxis2, 0, 1);
    GLI_BIG_GLOBALS->ulUnknown5a650 = 0;
    GLI_BIG_GLOBALS->ulDrawMask = ulSavedMask;
    GLI_g_bWorldSpriteFlag = 0;
    GLI_g_bDrawingWorldSprite = 0;
    return GLI_g_ucWorldSpriteResult;   /* lbz r3 en fin de fonction | EN: lbz r3 at function end */
}

/* ==== Vague 5 (lot affichage) ============================================================================
 * EN: ==== Wave 5 (display batch) ============================================================================= */

extern ubiU8 GLI_g_ucDynShadowParam;

/* 0x128000 : état des ombres dynamiques, direction (normée) et longueur d'extrusion ; ulUnused ignoré
 * EN: dynamic shadow state, direction (normalized) and extrusion length; ulUnused ignored */
void GLI_vSetDynShadowParam(ubiU8 ucState, MTH3D_tdstVector *p_stDirection, ubiU32 ulUnused, MTH_tdxReal xLength,
                            ubiU8 ucParam)
{
    MTH_tdxReal xX, xY, xZ, xInv;

    (void)ulUnused;
    GLI_g_ucDynShadowState = ucState;
    xX = p_stDirection->xX;
    xY = p_stDirection->xY;
    xZ = p_stDirection->xZ;
    xInv = 1.0f / (MTH_tdxReal)sqrt(xZ * xZ + (xX * xX + xY * xY));
    GLI_g_xShadowExtrusionLength = xLength;
    GLI_g_ucDynShadowParam = ucParam;
    GLI_g_stShadowDirection.xX = xInv * p_stDirection->xX;
    GLI_g_stShadowDirection.xY = xInv * p_stDirection->xY;
    GLI_g_stShadowDirection.xZ = xInv * p_stDirection->xZ;
}

void *IPO_fn_hGetPhysicalObject(void *hIPO);
void *PO_fn_hGetVisualSet(void *hPhysicalObject);
void *IPO_fn_hGetRadiosity(void *hIPO);
void GLI_vApplyChangesToRLIOfElementIndexedTrianglesOfObject(ubiS16 wElement, GEO_tdstGeometricObject *p_stObj,
                                                             void *p_vRLI, ubiU8 ucParam);

#define GLI_C_wElementIndexedTriangles 1

/* 0x11ac90 : recopie l'éclairage précalculé (RLI) de l'objet instancié dans chaque élément de triangles indexés de
 * son objet géométrique au niveau de détail 0
 * EN: copy the precomputed lighting (RLI) of the instanced object into each indexed triangles element of
 * its geometric object at level of detail 0 */
void GLI_vApplyChangesToObjectRLI(void *hIPO)
{
    GEO_tdstGeometricObject *p_stObj;
    MTH_tdxReal xThreshold;
    void *p_vRLI;
    ubiS16 w;

    GLI_vGetVisualSetLOD((GEO_tdstVisualSet *)PO_fn_hGetVisualSet(IPO_fn_hGetPhysicalObject(hIPO)), 0, &xThreshold,
                         &p_stObj);
    p_vRLI = IPO_fn_hGetRadiosity(hIPO);
    for (w = 0; w < p_stObj->xNbElements; w++)
        if (p_stObj->d_xListOfElementsTypes[w] == GLI_C_wElementIndexedTriangles)
            GLI_vApplyChangesToRLIOfElementIndexedTrianglesOfObject(w, p_stObj, p_vRLI, 1);
}

/* 0x12a820 */
void GLI_fn_SinusEffect_vSetFlag(char cFlag)
{
    GLI_g_ucSinusEffectFlag = (ubiU8)cFlag;
}

/* 0x12a8a0 */
void GLI_fn_SinusEffect_vSetState(char cState)
{
    GLI_g_ucSinusEffectState = (ubiU8)cState;
}

/* 0xebf00 0x1c630 0x20010 0xffd80 0x1000d0 0x100140 0x100110 0x100170 0x1001d0 0x100210 0x105890 0x10f060 0x10f090 0x115a70 0x11ada0
 * 0x125300 0x128980 0x129210 0x129250 0x12a2f0 0x12a330 0x1784c0 0x178520 0x1f84e0 : fonction vide (même code pour
 * d'autres fonctions vides du jeu)
 * EN: empty function (same code for
 * other empty functions of the game) */
void GLI_vRemoveLights(void)
{
}

#include "../fx/fx.h"

extern MTH3D_tdstVector GLI_g_stSpriteGenUp;
extern MTH3D_tdstVector GLI_g_stSpriteGenSide;

/* 0x114330 : axes d'un sprite posé sur une face : hauteur = normale × xSizeY, largeur = normale ^ (axe -Z de la
 * matrice), normée, × xSizeX
 * EN: axes of a sprite laid on a face: height = normal × xSizeY, width = normal ^ (matrix -Z
 * axis), normalized, × xSizeX */
void GLI_v_CalculateVectorsFor3DSpriteGen(MAT_tdstTransformation *p_stMatrix, J_ParticleSprite *p_stSprite,
                                          float xSizeX, float xSizeY)
{
    MTH3D_tdstVector stForward, stLook;
    MTH_tdxReal xNX, xNY, xNZ, xCX, xCY, xCZ, xInv;

    stForward.xX = 0.0f;
    stForward.xY = 0.0f;
    stForward.xZ = -1.0f;
    MAT_fn_vApplyOnVector(&stLook, p_stMatrix, &stForward);
    xNX = p_stSprite->stNormal.xX;
    GLI_g_stSpriteGenUp.xX = xNX;
    xNY = p_stSprite->stNormal.xY;
    GLI_g_stSpriteGenUp.xY = xNY;
    xNZ = p_stSprite->stNormal.xZ;
    GLI_g_stSpriteGenUp.xZ = xNZ;
    xCZ = R3_FMS(xNX, stLook.xY, xNY * stLook.xX);
    xCY = R3_FMS(xNZ, stLook.xX, xNX * stLook.xZ);
    xCX = R3_FMS(xNY, stLook.xZ, xNZ * stLook.xY);
    xInv = 1.0f / (MTH_tdxReal)sqrt(xCZ * xCZ + (xCX * xCX + xCY * xCY));
    GLI_g_stSpriteGenUp.xX = GLI_g_stSpriteGenUp.xX * xSizeY;
    GLI_g_stSpriteGenSide.xX = xInv * xCX * xSizeX;
    GLI_g_stSpriteGenSide.xY = xInv * xCY * xSizeX;
    GLI_g_stSpriteGenSide.xZ = xInv * xCZ * xSizeX;
    GLI_g_stSpriteGenUp.xY = GLI_g_stSpriteGenUp.xY * xSizeY;
    GLI_g_stSpriteGenUp.xZ = GLI_g_stSpriteGenUp.xZ * xSizeY;
}

/* ---- envoi d'un jeu visuel (niveau de détail choisi d'après la distance) ----
 * EN: ---- sending a visual set (level of detail chosen according to distance) ---- */

#define GLI_C_xFogTestMinFar 50000.0f        /* brouillard plus proche : le jeu à un seul niveau est testé aussi
                                              * EN: closer fog: the single-level set is tested too */

ubiS16 ISI_fn_xGetNbLOD(void *hISI);
void *ISI_fn_dGetVertexRLILOD(void *hISI, ubiS16 xLOD);
void *ISI_fn_dGetVertexRLILODLightMapU(void *hISI, ubiS16 xLOD);

/* Distance du centre (repère de la pile de matrices) à l'origine
 * EN: Distance from the center (matrix stack frame) to the origin */
static MTH_tdxReal GLI_fn_xDistanceInStack(MTH3D_tdstVector *p_stCenter)
{
    MTH3D_tdstVector stPoint;

    MAT_fn_vApplyOnVertex(&stPoint, GLI_g_p_stCurrentStackMatrix, p_stCenter);
    return (MTH_tdxReal)sqrt(stPoint.xZ * stPoint.xZ + (stPoint.xX * stPoint.xX + stPoint.xY * stPoint.xY));
}

/* Distance du centre à la caméra de la fenêtre | EN: Distance from the center to the window camera */
static MTH_tdxReal GLI_fn_xDistanceToCamera(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stCenter)
{
    MTH3D_tdstVector stPoint;

    MAT_fn_vApplyOnVertex(&stPoint, GLI_g_p_stCurrentStackMatrix, p_stCenter);
    MAT_fn_vApplyOnVertex(&stPoint, &((GLI_tdstCamera *)p_stVpt->p_vSpecificToXD->p_stCam)->stMatrix, &stPoint);
    return (MTH_tdxReal)sqrt(stPoint.xZ * stPoint.xZ + (stPoint.xX * stPoint.xX + stPoint.xY * stPoint.xY));
}

/* Niveau de détail d'une distance : dernier niveau dont le seuil suivant ne la dépasse pas
 * EN: Level of detail for a distance: last level whose next threshold does not exceed it */
static ubiS16 GLI_fn_xLodForDistance(GEO_tdstVisualSet *p_stVS, MTH_tdxReal xDistance)
{
    ubiS16 xLod = 0;

    while (xLod < p_stVS->xNbLodDefinitions - 1 && !(p_stVS->d_xThresholdsTable[xLod + 1] > xDistance))
        xLod++;
    return xLod;
}

/* Brouillard actif avec des paramètres ? (*p_p_stFog reçoit les paramètres)
 * EN: Fog active with parameters? (*p_p_stFog receives the parameters) */
static ACP_tdxBool GLI_fn_bFogParams(tdstFogParams **p_p_stFog)
{
    if (GLI_BIG_GLOBALS->bFogIsOn == 0)
        return 0;
    *p_p_stFog = GLI_BIG_GLOBALS->p_stFogParams;
    return *p_p_stFog != NULL;
}

/* Choix du niveau de détail commun aux envois avec brouillard : -1 si le jeu est au-delà du brouillard. Un jeu à un
 * seul niveau n'est testé que si le brouillard est plus proche que 50000.
 * EN: Level of detail choice common to sends with fog: -1 if the set is beyond the fog. A single-level
 * set is only tested if the fog is closer than 50000. */
static ubiS16 GLI_fn_xLodWithFog(GLD_tdstViewportAttributes *p_stVpt, GEO_tdstVisualSet *p_stVS,
                                 MTH3D_tdstVector *p_stCenter)
{
    tdstFogParams *p_stFog;
    MTH_tdxReal xDistance;

    if (p_stVS->xNbLodDefinitions == 1) {
        if (GLI_BIG_GLOBALS->bFogIsOn == 0)
            return 0;
        p_stFog = GLI_BIG_GLOBALS->p_stFogParams;
        if (p_stFog != NULL && !(p_stFog->xFarDistance < GLI_C_xFogTestMinFar))
            return 0;
    }
    xDistance = GLI_fn_xDistanceToCamera(p_stVpt, p_stCenter);
    if (GLI_fn_bFogParams(&p_stFog) && !(xDistance < p_stFog->xFarDistance))
        return -1;
    return GLI_fn_xLodForDistance(p_stVS, xDistance);
}

/* 0x12c1b0 : jeu visuel sans niveaux de détail particuliers (xType nul) : niveau d'après la distance, sans RLI
 * EN: visual set without particular levels of detail (zero xType): level according to distance, without RLI */
void GLI_lSendVisualSetToViewport2(GLD_tdstViewportAttributes *p_stVpt, GEO_tdstVisualSet *p_stVS,
                                   MTH3D_tdstVector *p_stCenter, ubiS32 lDrawMask)
{
    MTH_tdxReal xDistance;
    GEO_tdstGeometricObject *p_stObj;

    if (p_stVS->xType != 0)
        return;
    xDistance = GLI_fn_xDistanceInStack(p_stCenter);
    GLI_xSetRLIForNextObjectToDraw(NULL, NULL);
    GLI_xSetRLILightMapUForNextObjectToDraw(NULL);
    p_stObj = (GEO_tdstGeometricObject *)p_stVS->d_p_stLodDefinitions[GLI_fn_xLodForDistance(p_stVS, xDistance)];
    if (p_stObj != NULL)
        GLI_xSendObjectToViewportWithLights(p_stVpt, p_stObj, lDrawMask);
}

/* 0x12c330 : même chose, distance prise à la caméra, rien au-delà du brouillard ; xUnused ignoré
 * EN: same thing, distance taken to the camera, nothing beyond the fog; xUnused ignored */
void GLI_lSendVisualSetToViewportBV2(GLD_tdstViewportAttributes *p_stVpt, GEO_tdstVisualSet *p_stVS,
                                     MTH3D_tdstVector *p_stCenter, MTH_tdxReal xUnused, ubiS32 lDrawMask)
{
    GEO_tdstGeometricObject *p_stObj;
    ubiS16 xLod;

    (void)xUnused;
    GLI_xSetRLIForNextObjectToDraw(NULL, NULL);
    GLI_xSetRLILightMapUForNextObjectToDraw(NULL);
    xLod = GLI_fn_xLodWithFog(p_stVpt, p_stVS, p_stCenter);
    if (xLod < 0)
        return;
    p_stObj = (GEO_tdstGeometricObject *)p_stVS->d_p_stLodDefinitions[xLod];
    if (p_stObj != NULL)
        GLI_xSendObjectToViewportWithLights(p_stVpt, p_stObj, lDrawMask);
}

/* Éclairage précalculé du niveau xLod (s'il existe dans l'ISI) pour le prochain objet
 * EN: Precomputed lighting of level xLod (if it exists in the ISI) for the next object */
static void GLI_fn_vSetRLIOfLod(void *hISI, GEO_tdstVisualSet *p_stVS, ubiS16 xLod)
{
    if (hISI == NULL || xLod > ISI_fn_xGetNbLOD(hISI))
        return;
    GLI_xSetRLIForNextObjectToDraw((ISI_tdstColor_GLI *)ISI_fn_dGetVertexRLILOD(hISI, xLod),
                                   (GEO_tdstGeometricObject *)p_stVS->d_p_stLodDefinitions[xLod]);
    GLI_xSetRLILightMapUForNextObjectToDraw((MTH_tdxReal *)ISI_fn_dGetVertexRLILODLightMapU(hISI, xLod));
}

/* 0x12c790 : comme GLI_lSendVisualSetToViewportBV2, avec l'éclairage précalculé hISI
 * EN: like GLI_lSendVisualSetToViewportBV2, with the precomputed lighting hISI */
void GLI_lSendVisualSetToViewportWithRLI2(GLD_tdstViewportAttributes *p_stVpt, GEO_tdstVisualSet *p_stVS,
                                          MTH3D_tdstVector *p_stCenter, ubiS32 lDrawMask, void *hISI)
{
    GEO_tdstGeometricObject *p_stObj;
    ubiS16 xLod;

    GLI_xSetRLIForNextObjectToDraw(NULL, NULL);
    GLI_xSetRLILightMapUForNextObjectToDraw(NULL);
    xLod = GLI_fn_xLodWithFog(p_stVpt, p_stVS, p_stCenter);
    if (xLod < 0)
        return;
    GLI_fn_vSetRLIOfLod(hISI, p_stVS, xLod);
    p_stObj = (GEO_tdstGeometricObject *)p_stVS->d_p_stLodDefinitions[xLod];
    if (p_stObj != NULL)
        GLI_xSendObjectToViewportWithLights(p_stVpt, p_stObj, lDrawMask);
}

/* 0x12c530 : même chose, avec des drapeaux d'affichage | EN: same thing, with display flags */
void GLI_lSendVisualSetToViewportWithRLI2Flag(GLD_tdstViewportAttributes *p_stVpt, GEO_tdstVisualSet *p_stVS,
                                              MTH3D_tdstVector *p_stCenter, ubiS32 lDrawMask, void *hISI,
                                              ubiU32 ulFlags)
{
    GEO_tdstGeometricObject *p_stObj;
    ubiS16 xLod;

    GLI_xSetRLIForNextObjectToDraw(NULL, NULL);
    GLI_xSetRLILightMapUForNextObjectToDraw(NULL);
    xLod = GLI_fn_xLodWithFog(p_stVpt, p_stVS, p_stCenter);
    if (xLod < 0)
        return;
    GLI_fn_vSetRLIOfLod(hISI, p_stVS, xLod);
    p_stObj = (GEO_tdstGeometricObject *)p_stVS->d_p_stLodDefinitions[xLod];
    if (p_stObj != NULL)
        GLI_xSendObjectToViewportWithLightsFlag(p_stVpt, p_stObj, lDrawMask, ulFlags);
}

/* ---- taille d'une texture ---- | EN: ---- size of a texture ---- */

#define GLI_C_ulTexFormatPaletted 8          /* 1 octet par pixel | EN: 1 byte per pixel */

void Erm_fn_v_PrintErrMsg(char *szMessage, char *szName);

/* 0xfdf20 : taille en mémoire de la texture dans le format ulFormat (8 : palette, 1 octet par pixel ; 1888, 8888,
 * 4444, 1555, 888, 565 : 2 octets ; autre : message d'erreur, 0 octet)
 * EN: in-memory size of the texture in format ulFormat (8: palette, 1 byte per pixel; 1888, 8888,
 * 4444, 1555, 888, 565: 2 bytes; other: error message, 0 bytes) */
ubiS32 GLI_DRV_lGetTextureSize(GLI_tdstTexture *p_stTexture, ubiU32 ulFormat)
{
    ubiS8 cBytesPerPixel = 0;

    if (ulFormat == GLI_C_ulTexFormatPaletted) {
        cBytesPerPixel = 1;
    } else if (ulFormat == 1888 || ulFormat == 8888 || ulFormat == 4444 || ulFormat == 1555 || ulFormat == 888 ||
               ulFormat == 565) {
        cBytesPerPixel = 2;
    } else {
        char szMessage[152];

        sprintf(szMessage, "texture.c :%s : %X -> ", "GLI_DRV_lGetTextureSize : Invalid format", 0);
        if (p_stTexture != NULL)
            Erm_fn_v_PrintErrMsg(szMessage, p_stTexture->a128_cFileName);
        else
            Erm_fn_v_PrintErrMsg(szMessage, "Unknown texture name");
    }
    return GLI_DX8_fn_lGetPrecalculatedTextureSize(cBytesPerPixel, (ubiS8)(p_stTexture->lNumberOfLod != 0),
                                                   p_stTexture->lWidth, p_stTexture->lHeight);
}

/* 0x111bf0 : axes d'une goutte de pluie : hauteur = direction normée × xSizeY, largeur = direction ^ (axe -Z de la
 * matrice), normée, × xSizeX ; xUnused ignoré
 * EN: axes of a raindrop: height = normalized direction × xSizeY, width = direction ^ (matrix -Z
 * axis), normalized, × xSizeX; xUnused ignored */
void GLI_v_CalculateVectorsFor3DRain(MAT_tdstTransformation *p_stMatrix, float *p_xDirection, float xSizeX,
                                     float xSizeY, float xUnused)
{
    MTH3D_tdstVector stForward, stLook;
    MTH_tdxReal xUX, xUY, xUZ, xCX, xCY, xCZ, xInv;

    (void)xUnused;
    stForward.xX = 0.0f;
    stForward.xY = 0.0f;
    stForward.xZ = -1.0f;
    MAT_fn_vApplyOnVector(&stLook, p_stMatrix, &stForward);
    xUX = p_xDirection[0];
    GLI_g_stSpriteGenUp.xX = xUX;
    xUY = p_xDirection[1];
    GLI_g_stSpriteGenUp.xY = xUY;
    xUZ = p_xDirection[2];
    GLI_g_stSpriteGenUp.xZ = xUZ;
    xInv = 1.0f / (MTH_tdxReal)sqrt(xUZ * xUZ + (xUX * xUX + xUY * xUY));
    xUX = GLI_g_stSpriteGenUp.xX * xInv;
    xUZ = xInv * GLI_g_stSpriteGenUp.xZ;
    xUY = xInv * GLI_g_stSpriteGenUp.xY;
    GLI_g_stSpriteGenUp.xX = xUX;
    GLI_g_stSpriteGenUp.xY = xUY;
    GLI_g_stSpriteGenUp.xZ = xUZ;
    xCY = R3_FMS(xUZ, stLook.xX, xUX * stLook.xZ);
    xCX = R3_FMS(xUY, stLook.xZ, xUZ * stLook.xY);
    xCZ = R3_FMS(xUX, stLook.xY, xUY * stLook.xX);
    xInv = 1.0f / (MTH_tdxReal)sqrt(xCZ * xCZ + (xCX * xCX + xCY * xCY));
    GLI_g_stSpriteGenUp.xX = GLI_g_stSpriteGenUp.xX * xSizeY;
    GLI_g_stSpriteGenSide.xX = xInv * xCX * xSizeX;
    GLI_g_stSpriteGenSide.xY = xInv * xCY * xSizeX;
    GLI_g_stSpriteGenSide.xZ = xInv * xCZ * xSizeX;
    GLI_g_stSpriteGenUp.xY = GLI_g_stSpriteGenUp.xY * xSizeY;
    GLI_g_stSpriteGenUp.xZ = GLI_g_stSpriteGenUp.xZ * xSizeY;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiS32 GLI_DX8_g_bLightReflectionCaps;   /* données+0x4464 */
ubiS32 GLI_DX8_g_bReflectionCapsTested;   /* données+0x4468 */
ubiS32 GLI_g_a3_lSavedSinusFreqMesh[3];   /* données+0x1de884 */
ubiS32 GLI_g_a3_lSavedSinusFreqRLI[3];   /* données+0x1de86c */
ubiS32 GLI_g_a3_lSinusFreqMesh[3];   /* données+0x1de8d4 */
ubiS32 GLI_g_a3_lSinusFreqRLI[3];   /* données+0x1de8bc */
MTH_tdxReal GLI_g_a64_xSinusTable[64];   /* données+0x1de8f0 */
GLI_tdstLight GLI_g_a_stAGOLights[8];   /* données+0x18a268 */
MAT_tdstTransformation GLI_g_a_stMatrixStack[100];   /* données+0x1dc88 */
GLI_tdstModifier GLI_g_a_stModifiers[100];   /* données+0x19baa8 */
GLI_tdstTransparentWorldSprite GLI_g_a_stTransparentWorldSprites[1024];   /* données+0x18b5a8 */
ubiU8 GLI_g_a_ucLightActivityForChar[52];   /* données+0x18b2ac */
ubiU32 GLI_g_bDrawTransparentSpritesNow;   /* données+0x1f89e8 */
ubiS32 GLI_g_bDriverIsOpen;   /* données+0x19adcc */
ubiU8 GLI_g_bSendingACharacter;   /* données+0x19ada8 */
ubiU8 GLI_g_bShadowVolumeDisabled;   /* données+0x1de7a8 */
ubiU8 GLI_g_bStencilAvailable;   /* données+0x19a668 */
GLI_tdstVertex3D *GLI_g_d_stVB3D;   /* données+0x19a5c0 */
void *GLI_g_hTextureForRendering;   /* données+0x18ac08 */
ubiS32 GLI_g_lIsGliInit;   /* données+0x43d4 */
ubiS32 GLI_g_lMatrixStackIndex;   /* données+0x1fd58 */
ubiS32 GLI_g_lNbLoadedTextures;   /* données+0x1deb34 */
ubiS32 GLI_g_lNbTransparentWorldSprites;   /* données+0x4490 */
ubiS32 GLI_g_lNbVerticesInVB3D;   /* données+0x19a5dc */
ubiS32 GLI_g_lTexelFieldSize;   /* données+0x1deb0c */
ubiS32 GLI_g_lTextureDownloadParam = 6;   /* données+0x1038c */
GLI_tdstMaterial *GLI_g_p_stDefaultMaterial;   /* données+0x1de7c4 */
void *GLI_g_p_stIndexBufferForShadowVol;   /* données+0x19a684 */
GLI_tdstCamera *GLI_g_p_stLastViewportCamera;   /* données+0x4508 */
ISI_tdstColor_GLI *GLI_g_p_stRLIForNextObject;   /* données+0x1de7c8 */
GLI_tdstMaterial *GLI_g_p_stShadowMaterial;   /* données+0x1de770 */
void *GLI_g_p_stVertexBufferForShadowVol;   /* données+0x19a688 */
void *GLI_g_p_vTexelField;   /* données+0x1deb10 */
MTH4D_tdstVector GLI_g_stAGOCameraAxisX;   /* données+0x18ab80 */
MTH4D_tdstVector GLI_g_stAGOCameraAxisY;   /* données+0x18ab70 */
GLI_tdstBigBossLifeBars GLI_g_stBigBossLifeBars;   /* données+0x18b570 */
GLI_tdstDisplayModeConfig GLI_g_stDisplayModeConfig;   /* données+0x18b238 */
GLI_tdstLight GLI_g_stInternalAmbientLight;   /* données+0x29ffa8 */
GLI_tdstLight GLI_g_stInternalParallelLight;   /* données+0x29fe98 */
MAT_tdstTransformation GLI_g_stInvertedCameraMatrix;   /* données+0x18ab90 */
GLI_tdstLifeBars GLI_g_stLifeBars;   /* données+0x18b58c */
MTH3D_tdstVector GLI_g_stLocalShadowDirection;   /* données+0x1de79c */
MTH4D_tdstVector GLI_g_stLocalShadowDirection4D;   /* données+0x1de780 */
MTH3D_tdstVector GLI_g_stLocalShadowExtrusion;   /* données+0x1de790 */
GLI_tdstPicture GLI_g_stPicture;   /* données+0x18b120 */
MTH3D_tdstVector GLI_g_stSavedSinusAmplitude;   /* données+0x1de860 */
MTH3D_tdstVector GLI_g_stSavedSinusPhase;   /* données+0x1de890 */
MTH3D_tdstVector GLI_g_stSavedSinusPhaseRLI;   /* données+0x1de878 */
MTH3D_tdstVector GLI_g_stSavedSinusSpeed;   /* données+0x1de854 */
MTH3D_tdstVector GLI_g_stShadowDirection = {0, 0, -0x1.0000000000000p+0f};   /* données+0x1036c */
MTH3D_tdstVector GLI_g_stSinusAmplitude;   /* données+0x1de8b0 */
MTH3D_tdstVector GLI_g_stSinusPhase;   /* données+0x1de8e0 */
MTH3D_tdstVector GLI_g_stSinusPhaseRLI;   /* données+0x1de8c8 */
MTH3D_tdstVector GLI_g_stSinusSpeed;   /* données+0x1de8a4 */
MTH3D_tdstVector GLI_g_stSpriteGenSide;   /* données+0x19a63c */
MTH3D_tdstVector GLI_g_stSpriteGenUp;   /* données+0x19a630 */
char GLI_g_szPathOfTexture[1072];   /* données+0x19b678 */
ubiU8 GLI_g_ucDynShadowParam;   /* données+0x44a4 */
ubiU8 GLI_g_ucOutlineMode;   /* données+0x1de7fc */
ubiU8 GLI_g_ucSavedSinusEffectFlag;   /* données+0x1de84c */
ubiU8 GLI_g_ucSavedSinusEffectState;   /* données+0x1de84d */
ubiU8 GLI_g_ucSinusEffectFlag;   /* données+0x1de89c */
ubiU32 GLI_g_ulBigBossLifeBarsAlpha;   /* données+0x18b568 */
ubiU32 GLI_g_ulDynShadowCounter1;   /* données+0x44a0 */
ubiU32 GLI_g_ulDynShadowCounter3;   /* données+0x19c8b8 */
ubiU32 GLI_g_ulDynShadowCounter4;   /* données+0x449c */
ubiU32 GLI_g_ulFadeColor;   /* données+0x18b3c8 */
ubiU32 GLI_g_ulInstantFadeInCounter;   /* données+0x19af58 */
ubiU32 GLI_g_ulInstantFadeInParam;   /* données+0x19af5c */
ubiU32 GLI_g_ulLifeBarsAlpha;   /* données+0x18b588 */
ubiU32 GLI_g_ulModifierIntensity = 0x64u;   /* données+0x10368 */
ubiU32 GLI_g_ulNbAGOLights;   /* données+0x18a260 */
ubiU32 GLI_g_ulNbShadowFaces;   /* données+0x1de778 */
ubiU32 GLI_g_ulOutlineColor = 0xffff0000u;   /* données+0x10378 */
ubiU32 GLI_g_ulShadowOpaqueFlag;   /* données+0x44a8 */
ubiU32 GLI_g_ulTEXCurrentMemoryChannel;   /* données+0x1deb14 */
ubiU32 GLI_g_ulTextReadUnknown;   /* données+0x1deb30 */
MTH_tdxReal GLI_g_xFadeSpeed;   /* données+0x18b3cc */
MTH_tdxReal GLI_g_xFadeStartTime;   /* données+0x18b3d4 */
MTH_tdxReal GLI_g_xFadeStartValue;   /* données+0x18b3d8 */
MTH_tdxReal GLI_g_xFadeValue;   /* données+0x18b3d0 */
MTH_tdxReal GLI_g_xMaterialColorOffset;   /* données+0x19af60 */
MTH_tdxReal GLI_g_xOutlineWidth = 0x1.8000000000000p+0f;   /* données+0x1037c */
MTH_tdxReal GLI_g_xSavedSinusTime;   /* données+0x1de850 */
MTH_tdxReal GLI_g_xShadowExtrusionLength = 0x1.4000000000000p+3f;   /* données+0x4494 */
MTH_tdxReal GLI_g_xSinEffetBase;   /* données+0x44b0 */
MTH_tdxReal GLI_g_xSinEffetBaseOff;   /* données+0x44b4 */
MTH_tdxReal GLI_g_xSinusPreMultiplierX = 0x1.0000000000000p+0f;   /* données+0x10380 */
MTH_tdxReal GLI_g_xSinusPreMultiplierY = 0x1.0000000000000p+0f;   /* données+0x10384 */
MTH_tdxReal GLI_g_xSinusPreMultiplierZ = 0x1.0000000000000p+0f;   /* données+0x10388 */
MTH_tdxReal GLI_g_xSinusTime;   /* données+0x1de8a0 */
#endif /* R3_NATIVE */
