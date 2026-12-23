/*
 * isi.c — module ISI : accès aux couleurs de sommets par niveau de détail et conversions de couleurs.
 * Commentaire avant chaque fonction : décalages des copies d'origine dans la section de code du fragment Mac.
 * Conversions flottant → entier : cast C (fctiwz). Pour une valeur hors de l'intervalle des entiers 32 bits ou
 * NaN, le PowerPC sature (0x7fffffff / 0x80000000) ; d'autres processeurs peuvent donner autre chose.
 * Les « xIndex » de LOD sont des index (entiers 16 bits) malgré la notation x : résultat dans r3, pas dans f1.
 *
 * EN: isi.c — ISI module: access to vertex colors by level of detail and color conversions.
 * Comment before each function: offsets of the original copies in the code section of the Mac fragment.
 * Float → integer conversions: C cast (fctiwz). For a value outside the 32-bit integer range or
 * NaN, the PowerPC saturates (0x7fffffff / 0x80000000); other processors may give something else.
 * The LOD "xIndex" are indices (16-bit integers) despite the x notation: result in r3, not in f1.
 */
#include "isi.h"
#include "../platform/r3_port.h"

#define ISI_C_xToISIScale 256.0f                 /* flottant → ISI (ColGEOToISI) | EN: float → ISI (ColGEOToISI) */
#define ISI_C_xFromISIScale 0.003921568859368563f /* 1/255 : ISI → flottant | EN: 1/255: ISI → float */
#define ISI_C_xLightmapScale 0.00390625f         /* 1/256 */
#define ISI_C_xLightmapRange 256.0f
#define ISI_C_xLuminanceThreshold 0.5f
#define ISI_C_xFactorTableScale 255.0f           /* luminance [0, 0.5] → index de la table de facteurs
                                                  * EN: luminance [0, 0.5] → index into the factor table */
#define ISI_C_lMinS16 (-32768)
#define ISI_C_lMaxS16 32767
#define ISI_C_lMaxComponent 255
#define ISI_C_ulSignBit 0x80000000u

/* Conversions sans vectorisation : les opérations flottantes AltiVec ne suivent pas IEEE (dénormaux mis à zéro,
 * fusions), et une boucle vectorisée lirait plusieurs éléments source avant d'écrire, alors que source et
 * destination peuvent se recouvrir.
 * EN: Conversions without vectorization: AltiVec floating-point operations do not follow IEEE (denormals
 * flushed
 * to zero, fusions), and a vectorized loop would read several source elements before writing, while source
 * and
 * destination may overlap. */
#define ISI_M_NoVectorize _Pragma("clang loop vectorize(disable) interleave(disable)")
#if defined(__ALTIVEC__)
#define ISI_M_NoAltivec __attribute__((target("no-altivec")))
#else
#define ISI_M_NoAltivec
#endif

static ISI_tdstLOD *ISI_fn_p_stGetLOD(void *hISI, ubiS16 xLOD)
{
    return &((ISI_tdstISI *)hISI)->d_stLOD[xLOD];
}

/* Nombre de tours des boucles de conversion vers RGB et vers GEO : l'original compare les adresses courante et
 * de fin sur 32 bits (fin = début + ulNb éléments, modulo 2^32). Pour un nombre plausible, c'est ulNb.
 * EN: Iteration count of the conversion loops to RGB and to GEO: the original compares the current and
 * end addresses on 32 bits (end = start + ulNb elements, modulo 2^32). For a plausible number, it is ulNb. */
static ubiU32 ISI_fn_ulNbIterations(const void *p_vStart, ubiU32 ulNb, ubiU32 ulElementSize)
{
    ubiU32 ulBytes = ulNb * ulElementSize;
    R3_size_t ulStart = (R3_size_t)p_vStart;

    if (!(ulStart < (R3_size_t)(ulStart + ulBytes)))
        return 0;
    return ulBytes / ulElementSize;
}

static ubiS32 ISI_fn_lClampS16(ubiS32 lValue)
{
    if (lValue < ISI_C_lMinS16)
        return ISI_C_lMinS16;
    if (lValue > ISI_C_lMaxS16)
        return ISI_C_lMaxS16;
    return lValue;
}

/* Bornage dans [0, 255] (le test haut d'abord, comme l'original)
 * EN: Clamping to [0, 255] (the upper test first, like the original) */
static ubiS32 ISI_fn_lClampComponent(ubiS32 lValue)
{
    if (lValue > ISI_C_lMaxComponent)
        lValue = ISI_C_lMaxComponent;
    if (lValue < 0)
        lValue = 0;
    return lValue;
}

/* Couleur 32 bits ARGB à partir de composantes entières bornées dans [0, 255]
 * EN: 32-bit ARGB color from integer components clamped to [0, 255] */
static ubiU32 ISI_fn_ulPackARGB(ubiS32 lR, ubiS32 lG, ubiS32 lB, ubiS32 lA)
{
    lR = ISI_fn_lClampComponent(lR);
    lG = ISI_fn_lClampComponent(lG);
    lB = ISI_fn_lClampComponent(lB);
    lA = ISI_fn_lClampComponent(lA);
    return (ubiU32)lA << 24 | (ubiU32)lR << 16 | (ubiU32)lG << 8 | (ubiU32)lB;
}

/* fsel du PowerPC : xTest >= 0 (NaN exclu) ? xIfPositive : xOtherwise
 * EN: PowerPC fsel: xTest >= 0 (NaN excluded) ? xIfPositive : xOtherwise */
static float ISI_fn_xSelect(float xTest, float xIfPositive, float xOtherwise)
{
    return xTest >= 0.0f ? xIfPositive : xOtherwise;
}

/* 0x1428a0 : couleurs flottantes → ISI (×256, bornées aux 16 bits signés). Chaque couleur source est lue en
 * entier avant l'écriture de la destination.
 * EN: float colors → ISI (×256, clamped to signed 16 bits). Each source color is read in
 * full before the destination is written. */
ISI_M_NoAltivec ISI_tdstColor *ISI_ColGEOToISI(ISI_tdstColor *d_stDst, GEO_tdstColor *d_stSrc, ubiU32 ulNb)
{
    ubiU32 i;

    ISI_M_NoVectorize
    for (i = 0; i < ulNb; i++) {
        ubiS32 lR = R3_FloatToS32(ISI_C_xToISIScale * d_stSrc->xR);
        ubiS32 lG = R3_FloatToS32(ISI_C_xToISIScale * d_stSrc->xG);
        ubiS32 lB = R3_FloatToS32(ISI_C_xToISIScale * d_stSrc->xB);
        ubiS32 lA = R3_FloatToS32(ISI_C_xToISIScale * d_stSrc->xA);

        d_stDst->xR = (ubiS16)ISI_fn_lClampS16(lR);
        d_stDst->xG = (ubiS16)ISI_fn_lClampS16(lG);
        d_stDst->xB = (ubiS16)ISI_fn_lClampS16(lB);
        d_stDst->xA = (ubiS16)ISI_fn_lClampS16(lA);
        d_stDst++;
        d_stSrc++;
    }
    return d_stDst;
}

/* 0x1429e0 : couleurs ISI → flottantes (/255), composante par composante (lecture puis écriture)
 * EN: ISI colors → float (/255), component by component (read then write) */
ISI_M_NoAltivec GEO_tdstColor *ISI_ColISIToGEO(GEO_tdstColor *d_stDst, ISI_tdstColor *d_stSrc, ubiU32 ulNb)
{
    ubiU32 ulCount = ISI_fn_ulNbIterations(d_stDst, ulNb, sizeof(GEO_tdstColor));

    ISI_M_NoVectorize
    for (; ulCount != 0; ulCount--) {
        d_stDst->xR = ISI_C_xFromISIScale * (float)d_stSrc->xR;
        d_stDst->xG = ISI_C_xFromISIScale * (float)d_stSrc->xG;
        d_stDst->xB = ISI_C_xFromISIScale * (float)d_stSrc->xB;
        d_stDst->xA = ISI_C_xFromISIScale * (float)d_stSrc->xA;
        d_stDst++;
        d_stSrc++;
    }
    return d_stDst;
}

/* 0x141f90 : couleurs ISI → ARGB 32 bits. Sans table de facteurs : composantes bornées telles quelles. Avec : pour
 * une couleur sombre (luminance (max + min) / 4 au plus 0,5), chaque composante c devient
 * facteur[255 × luminance] × c × (c / 255) ; sinon elle reste telle quelle. L'alpha n'est que borné.
 * EN: ISI colors → 32-bit ARGB. Without a factor table: components clamped as is. With one: for
 * a dark color (luminance (max + min) / 4 at most 0.5), each component c becomes
 * factor[255 × luminance] × c × (c / 255); otherwise it stays as is. Alpha is only clamped. */
ISI_M_NoAltivec ubiU32 *ISI_ColISIToRGB(ubiU32 *d_ulDst, ISI_tdstColor *d_stSrc, ubiU32 ulNb, float *d_xFactors)
{
    ubiU32 ulCount = ISI_fn_ulNbIterations(d_ulDst, ulNb, sizeof(ubiU32));

    if (d_xFactors == NULL) {
        for (; ulCount != 0; ulCount--) {
            *d_ulDst = ISI_fn_ulPackARGB(d_stSrc->xR, d_stSrc->xG, d_stSrc->xB, d_stSrc->xA);
            d_ulDst++;
            d_stSrc++;
        }
        return d_ulDst;
    }
    ISI_M_NoVectorize
    for (; ulCount != 0; ulCount--) {
        ubiS32 lR = d_stSrc->xR, lG = d_stSrc->xG, lB = d_stSrc->xB, lA;
        float xR = ISI_C_xFromISIScale * (float)lR;
        float xG = ISI_C_xFromISIScale * (float)lG;
        float xB = ISI_C_xFromISIScale * (float)lB;
        float xMax, xMin, xLuminance, xFactor;

        /* composantes négatives (bit de signe, -0 compris, testé en mémoire par l'original) ramenées à 0
         * EN: negative components (sign bit, -0 included, tested in memory by the original) brought back to 0 */
        if (R3_FloatBits(xR) & ISI_C_ulSignBit)
            xR = 0.0f;
        if (R3_FloatBits(xG) & ISI_C_ulSignBit)
            xG = 0.0f;
        if (R3_FloatBits(xB) & ISI_C_ulSignBit)
            xB = 0.0f;
        xMax = ISI_fn_xSelect(xB - xG, xB, xG);
        if (xR > xMax)
            xMax = xR;
        xMin = ISI_fn_xSelect(xG - xB, xB, xG);
        if (xR < xMin)
            xMin = xR;
        xLuminance = ISI_C_xLuminanceThreshold * (ISI_C_xLuminanceThreshold * (xMax + xMin));
        if (!(xLuminance > ISI_C_xLuminanceThreshold)) {
            xFactor = d_xFactors[R3_FloatToS32(ISI_C_xFactorTableScale * xLuminance)];
            lR = R3_FloatToS32(xFactor * ((float)lR * xR));
            lG = R3_FloatToS32(xFactor * ((float)lG * xG));
            lB = R3_FloatToS32(xFactor * ((float)lB * xB));
        }
        lA = d_stSrc->xA;
        *d_ulDst = ISI_fn_ulPackARGB(lR, lG, lB, lA);
        d_ulDst++;
        d_stSrc++;
    }
    return d_ulDst;
}

/* Composante de lightmap : (c / 256)² × 256 × atténuation | EN: Lightmap component: (c / 256)² × 256 × attenuation */
static ubiS32 ISI_fn_lLightmapComponent(ubiS16 xComponent, float xAttenuation)
{
    float xScaled = (float)xComponent * ISI_C_xLightmapScale;

    return R3_FloatToS32(ISI_C_xLightmapRange * (xAttenuation * (xScaled * xScaled)));
}

static ubiS32 ISI_fn_lLightmapComponentNoAttenuation(ubiS16 xComponent)
{
    float xScaled = (float)xComponent * ISI_C_xLightmapScale;

    return R3_FloatToS32(ISI_C_xLightmapRange * (xScaled * xScaled));
}

/* 0x142300 : couleurs ISI → ARGB 32 bits pour une lightmap sans texture : chaque composante (alpha compris) est
 * élevée au carré dans [0, 1] puis, avec une table d'atténuations, multipliée par min(atténuation, 1).
 * EN: ISI colors → 32-bit ARGB for a lightmap without texture: each component (alpha included) is
 * squared in [0, 1] then, with an attenuation table, multiplied by min(attenuation, 1). */
ISI_M_NoAltivec ubiU32 *ISI_ColISIToRGBForLightmapWithoutTextureMultiTex(ubiU32 *d_ulDst, ISI_tdstColor *d_stSrc, ubiU32 ulNb,
                                                         float *d_xFactors)
{
    ubiU32 ulCount = ISI_fn_ulNbIterations(d_ulDst, ulNb, sizeof(ubiU32));

    if (d_xFactors != NULL) {
        for (; ulCount != 0; ulCount--) {
            float xAttenuation = *d_xFactors < 1.0f ? *d_xFactors : 1.0f;
            ubiS16 xR = d_stSrc->xR, xG = d_stSrc->xG, xB = d_stSrc->xB, xA = d_stSrc->xA;

            *d_ulDst = ISI_fn_ulPackARGB(ISI_fn_lLightmapComponent(xR, xAttenuation),
                                         ISI_fn_lLightmapComponent(xG, xAttenuation),
                                         ISI_fn_lLightmapComponent(xB, xAttenuation),
                                         ISI_fn_lLightmapComponent(xA, xAttenuation));
            d_ulDst++;
            d_stSrc++;
            d_xFactors++;
        }
        return d_ulDst;
    }
    ISI_M_NoVectorize
    for (; ulCount != 0; ulCount--) {
        ubiS16 xR = d_stSrc->xR, xG = d_stSrc->xG, xB = d_stSrc->xB, xA = d_stSrc->xA;

        *d_ulDst = ISI_fn_ulPackARGB(ISI_fn_lLightmapComponentNoAttenuation(xR),
                                     ISI_fn_lLightmapComponentNoAttenuation(xG),
                                     ISI_fn_lLightmapComponentNoAttenuation(xB),
                                     ISI_fn_lLightmapComponentNoAttenuation(xA));
        d_ulDst++;
        d_stSrc++;
    }
    return d_ulDst;
}

/* 0x141930 */
void *ISI_fn_dGetVertexRLILODLightMapU(void *hISI, ubiS16 xLOD)
{
    return ISI_fn_p_stGetLOD(hISI, xLOD)->d_VertexRLILightMapU;
}

/* 0x141990 */
ISI_tdstColor *ISI_fn_dGetVertexRLILOD(void *hISI, ubiS16 xLOD)
{
    return ISI_fn_p_stGetLOD(hISI, xLOD)->d_stVertexRLI;
}

/* 0x1418b0 : couleurs du premier niveau de détail | EN: colors of the first level of detail */
ISI_tdstColor *ISI_fn_dGetVertexRLI(void *hISI)
{
    return ISI_fn_p_stGetLOD(hISI, 0)->d_stVertexRLI;
}

/* 0x141a30 */
ubiS16 ISI_fn_xGetNbLOD(void *hISI)
{
    return ((ISI_tdstISI *)hISI)->xNbLOD;
}

/* 0x1419e0 */
ubiS16 ISI_fn_xGetNbVertexRLILOD(void *hISI, ubiS16 xLOD)
{
    return ISI_fn_p_stGetLOD(hISI, xLOD)->xNbVertex;
}

/* 0x1418f0 : nombre de sommets du premier niveau de détail | EN: number of vertices of the first level of detail */
ubiS16 ISI_fn_xGetNbVertexRLI(void *hISI)
{
    return ISI_fn_p_stGetLOD(hISI, 0)->xNbVertex;
}

/* ---- lot jeu ---- | EN: ---- game batch ---- */
void HMU_fn_vFree(void **p_p_vBlock, ubiU8 ucChannel);
void ISI_fn_vFreeISI(void *hISI);

/* 0x141a60 — libère les couleurs de chaque niveau de détail, la table des niveaux, puis l'ISI
 * EN: frees the colors of each level of detail, the table of levels, then the ISI */
void ISI_fn_vFreeISI(void *hISI)
{
    ISI_tdstISI *p_stISI = (ISI_tdstISI *)hISI;
    ubiS16 i;

    for (i = 0; i < p_stISI->xNbLOD; i++) {
        if (p_stISI->d_stLOD[i].d_stVertexRLI != NULL)
            HMU_fn_vFree((void **)&p_stISI->d_stLOD[i].d_stVertexRLI, 0);
        if (p_stISI->d_stLOD[i].d_VertexRLILightMapU != NULL)
            HMU_fn_vFree(&p_stISI->d_stLOD[i].d_VertexRLILightMapU, 0);
    }
    HMU_fn_vFree((void **)&p_stISI->d_stLOD, 0);
    HMU_fn_vFree((void **)&p_stISI, 0);
}

/* ===================================================================================================== *
 * Vague 5 : création des ISI, lightmaps sans texture
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Wave 5: ISI creation, lightmaps without texture
 * ===================================================================================================== */
#include "../platform/r3_port.h"

#define ISI_C_xDefaultLightMapU 0.5f
#define ISI_C_xDefaultIntensity 32000            /* couleur grise initiale des sommets
                                                  * EN: initial gray color of the vertices */

void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);

/* 0x142d10 : coordonnées de lightmap du niveau de détail xLOD (xNb sommets, toutes à 0,5)
 * EN: lightmap coordinates of level of detail xLOD (xNb vertices, all at 0.5) */
void *ISI_fn_pCreateISILODLightMapU(void *hISI, ubiS16 xLOD, ubiS16 xNb)
{
    float *d_xU = (float *)HMU_fn_p_vMalloc((ubiU32)(xNb * (ubiS32)sizeof(float)), 0);
    ubiS16 i;

    ISI_fn_p_stGetLOD(hISI, xLOD)->d_VertexRLILightMapU = d_xU;
    for (i = 0; i < xNb; i++)
        d_xU[i] = ISI_C_xDefaultLightMapU;
    return d_xU;
}

/* 0x142e50 : couleurs du niveau de détail xLOD (xNb sommets, gris 32000, alpha nul)
 * EN: colors of level of detail xLOD (xNb vertices, gray 32000, zero alpha) */
ISI_tdstColor *ISI_fn_hCreateISILOD(void *hISI, ubiS16 xLOD, ubiS16 xNb)
{
    ISI_tdstColor *d_stColors;
    ubiS16 i;

    ISI_fn_p_stGetLOD(hISI, xLOD)->xNbVertex = xNb;
    d_stColors = (ISI_tdstColor *)HMU_fn_p_vMalloc((ubiU32)(xNb * (ubiS32)sizeof(ISI_tdstColor)), 0);
    ISI_fn_p_stGetLOD(hISI, xLOD)->d_stVertexRLI = d_stColors;
    for (i = 0; i < xNb; i++) {
        d_stColors[i].xR = ISI_C_xDefaultIntensity;
        d_stColors[i].xG = ISI_C_xDefaultIntensity;
        d_stColors[i].xB = ISI_C_xDefaultIntensity;
        d_stColors[i].xA = 0;
    }
    return d_stColors;
}

/* 0x142af0 : ISI de xNbLOD niveaux de détail vides | EN: ISI of xNbLOD empty levels of detail */
ISI_tdstISI *ISI_fn_hCreateISI(ubiS16 xNbLOD)
{
    ISI_tdstISI *p_stISI = (ISI_tdstISI *)HMU_fn_p_vMalloc(sizeof(ISI_tdstISI), 0);
    ubiS16 i;

    p_stISI->xNbLOD = xNbLOD;
    p_stISI->d_stLOD = (ISI_tdstLOD *)HMU_fn_p_vMalloc((ubiU32)(xNbLOD * (ubiS32)sizeof(ISI_tdstLOD)), 0);
    for (i = 0; i < xNbLOD; i++) {
        p_stISI->d_stLOD[i].xNbVertex = 0;
        p_stISI->d_stLOD[i].d_stVertexRLI = NULL;
        p_stISI->d_stLOD[i].d_VertexRLILightMapU = NULL;
    }
    return p_stISI;
}

/* 0x1426a0 : couleurs ISI → ARGB 32 bits pour une lightmap sans texture : chaque composante multipliée par la racine
 * de min(facteur, 1), bornée dans [0, 255]
 * EN: ISI colors → 32-bit ARGB for a lightmap without texture: each component multiplied by the square root
 * of min(factor, 1), clamped to [0, 255] */
ISI_M_NoAltivec void ISI_ColISIToRGBForLightmapWithoutTexture(ubiU32 *d_ulDst, ISI_tdstColor *d_stSrc, ubiU32 ulNb,
                                                              float *d_xFactors)
{
    ubiU32 ulCount = ISI_fn_ulNbIterations(d_ulDst, ulNb, sizeof(ubiU32));

    ISI_M_NoVectorize
    for (; ulCount != 0; ulCount--) {
        float xFactor = *d_xFactors < 1.0f ? *d_xFactors : 1.0f;
        float xScale = (float)sqrt((double)xFactor);

        *d_ulDst = ISI_fn_ulPackARGB(R3_FloatToS32((float)d_stSrc->xR * xScale),
                                     R3_FloatToS32((float)d_stSrc->xG * xScale),
                                     R3_FloatToS32((float)d_stSrc->xB * xScale),
                                     R3_FloatToS32((float)d_stSrc->xA * xScale));
        d_ulDst++;
        d_stSrc++;
        d_xFactors++;
    }
}

/* ==== Lot affsys =====================================================================================
 * EN: ==== affsys batch ================================================================================== */

void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 bTemporary);

/* Composante mélangée (1 - xFactor) × A + xFactor × B, tronquée
 * EN: Blended component (1 - xFactor) × A + xFactor × B, truncated */
static ubiS16 ISI_fn_xBlendComponent(ubiS16 xA, ubiS16 xB, MTH_tdxReal xOneMinus, MTH_tdxReal xFactor)
{
    return (ubiS16)R3_FloatToS32(R3_FMA(xOneMinus, (MTH_tdxReal)xA, xFactor * (MTH_tdxReal)xB));
}

/* 0x141b40 : nouvel éclairage précalculé avec autant de niveaux de détail que hISIA (tous vides) sauf le niveau
 * xLOD : couleurs et coordonnées de lightmap de hISIA et hISIB mélangées, (1 - xFactor) × A + xFactor × B
 * EN: new precomputed lighting with as many levels of detail as hISIA (all empty) except level
 * xLOD: colors and lightmap coordinates of hISIA and hISIB blended, (1 - xFactor) × A + xFactor × B */
void *ISI_hComputeBlendRLI(void *hISIA, void *hISIB, ubiS16 xLOD, MTH_tdxReal xFactor)
{
    ISI_tdstISI *p_stA = (ISI_tdstISI *)hISIA;
    ISI_tdstISI *p_stB = (ISI_tdstISI *)hISIB;
    ISI_tdstISI *p_stResult;
    ISI_tdstColor *d_stColors, *d_stColorsA, *d_stColorsB;
    MTH_tdxReal *d_xLightMap, *d_xLightMapA, *d_xLightMapB;
    MTH_tdxReal xOneMinus;
    ubiS16 xNbLOD = p_stA->xNbLOD;
    ubiS16 xNbVertex, i;

    p_stResult = (ISI_tdstISI *)HMU_fn_p_vMalloc(sizeof(ISI_tdstISI), 0);
    p_stResult->xNbLOD = xNbLOD;
    p_stResult->d_stLOD = (ISI_tdstLOD *)HMU_fn_p_vMalloc(xNbLOD * sizeof(ISI_tdstLOD), 0);
    for (i = 0; i < xNbLOD; i++) {
        p_stResult->d_stLOD[i].xNbVertex = 0;
        p_stResult->d_stLOD[i].d_stVertexRLI = NULL;
        p_stResult->d_stLOD[i].d_VertexRLILightMapU = NULL;
    }
    xNbVertex = p_stA->d_stLOD[xLOD].xNbVertex;
    p_stResult->d_stLOD[xLOD].xNbVertex = xNbVertex;
    d_stColors = (ISI_tdstColor *)HMU_fn_p_vMalloc((ubiU32)xNbVertex * sizeof(ISI_tdstColor), 0);
    p_stResult->d_stLOD[xLOD].d_stVertexRLI = d_stColors;
    d_stColorsA = p_stA->d_stLOD[xLOD].d_stVertexRLI;
    d_stColorsB = p_stB->d_stLOD[xLOD].d_stVertexRLI;
    d_xLightMap = (MTH_tdxReal *)HMU_fn_p_vMalloc((ubiU32)xNbVertex * sizeof(MTH_tdxReal), 0);
    p_stResult->d_stLOD[xLOD].d_VertexRLILightMapU = d_xLightMap;
    xOneMinus = 1.0f - xFactor;
    d_xLightMapB = (MTH_tdxReal *)p_stB->d_stLOD[xLOD].d_VertexRLILightMapU;
    d_xLightMapA = (MTH_tdxReal *)p_stA->d_stLOD[xLOD].d_VertexRLILightMapU;
    for (i = 0; i < xNbVertex; i++) {
        d_stColors[i].xR = ISI_fn_xBlendComponent(d_stColorsA[i].xR, d_stColorsB[i].xR, xOneMinus, xFactor);
        d_stColors[i].xG = ISI_fn_xBlendComponent(d_stColorsA[i].xG, d_stColorsB[i].xG, xOneMinus, xFactor);
        d_stColors[i].xB = ISI_fn_xBlendComponent(d_stColorsA[i].xB, d_stColorsB[i].xB, xOneMinus, xFactor);
        d_stColors[i].xA = ISI_fn_xBlendComponent(d_stColorsA[i].xA, d_stColorsB[i].xA, xOneMinus, xFactor);
        d_xLightMap[i] = R3_FMA(xOneMinus, d_xLightMapA[i], xFactor * d_xLightMapB[i]);
    }
    return p_stResult;
}
