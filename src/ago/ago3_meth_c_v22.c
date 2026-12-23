/*
 * ago3_meth_c_v22.c — AGO3, vague 22 (lot c) : méthodes Process / Display / DesInit des explosions et
 * rayonnements AGO3 (AGO3_LightExplosion, AGO3_SphericalRadiance, AGO3_SwirlingBubbles), appelées par leur table
 * (AGO3_vProcessAll, AGO3_vDisplayAll, destruction des objets). Les Init et constructeurs sont dans
 * ago3_init_a_v13.c ; les vues des objets ci-dessous en reprennent les champs, complétés de ceux lus ici
 * (décalages de la version Mac, 32 bits).
 *
 * Noms C : AGO3_<Classe>_v<Méthode>, this : void * en premier paramètre.
 *
 * EN: ago3_meth_c_v22.c — AGO3, wave 22 (batch c): Process / Display / DesInit methods of AGO3 explosions and
 * radiances (AGO3_LightExplosion, AGO3_SphericalRadiance, AGO3_SwirlingBubbles), called through their table
 * (AGO3_vProcessAll, AGO3_vDisplayAll, object destruction). The Inits and constructors are in
 * ago3_init_a_v13.c; the object views below take up their fields, completed with those read here
 * (Mac version offsets, 32 bits).
 *
 * C names: AGO3_<Class>_v<Method>, this: void * as first parameter.
 */
#include "ago.h"
#include "../platform/r3_port.h"

extern MTH_tdxReal GLI_g_xCurrentTime;
extern MTH_tdxReal AGO_g_xFrameParam;
extern MTH_tdxReal *AGO3_g_p_xCosTable;
extern ubiU32 AGO3_g_a10_ulSphericalRadianceHandles[10];

/* ---- fonctions d'autres modules ---- | EN: ---- functions of other modules ---- */
ubiU8 GLI_vDrawWorldSpriteWithUVs(float *p_xPosition, void *p_vMaterial, float xSizeX, float xSizeY, float xU1,
                                  float xV1, float xU2, float xV2, GLD_tdstViewportAttributes *p_stVpt,
                                  ubiU32 ulFlags);
/* GLI_vDrawWorldSpriteWithUVsOrientedOpt__FP17MTH3D_tdstVector_P17GLI_tdstMaterial_ffffff
 * P27GLD_tdstViewportAttributes_Ulf */
void GLI_vDrawWorldSpriteWithUVsOrientedOpt(MTH3D_tdstVector *p_stPosition, void *p_vMaterial, float xSizeX,
                                            float xSizeY, float xU1, float xV1, float xU2, float xV2,
                                            GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulFlags, float xAngle);
/* GLI_vDrawWorldQuadWithUVsAndFade__FP27GLD_tdstViewportAttributes_PfPfPfPfffffPvff */
void GLI_vDrawWorldQuadWithUVsAndFade(GLD_tdstViewportAttributes *p_stVpt, float *p_xA, float *p_xB, float *p_xC,
                                      float *p_xD, float xU0, float xV0, float xU1, float xV1, void *p_vMaterial,
                                      float xFade1, float xFade2);

/* Réels de la table code+0x296304 | EN: Floats of the table code+0x296304 */
#define AGO3_C_xRandMax 32767.0f
#define AGO3_C_xAlphaMax 255.0f
#define AGO3_C_xTwoPi 6.2831854820251465f
#define AGO3_C_xCosTableScale 81.4873275756836f /* 512 / 2π : radians -> indice de AGO3_g_p_xCosTable
                                                 * EN: 512 / 2π: radians -> index of AGO3_g_p_xCosTable */
#define AGO3_C_ulCosTableMask 511u
#define AGO3_C_lCosQuarterTurn 128            /* cos(θ + π/2) = -sin θ */

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature.
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation. */
static ubiU32 AGO3_fn_ulFloatToU32(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* Valeur de la table des cosinus pour l'indice l (modulo 512)
 * EN: Value of the cosine table for index l (modulo 512) */
static MTH_tdxReal AGO3_fn_xCos(ubiS32 lIndex)
{
    return AGO3_g_p_xCosTable[(ubiU32)lIndex & AGO3_C_ulCosTableMask];
}

/* Direction d'angles (A, B) (indices de la table des cosinus), même formule que les rayons de
 * AGO3_LightExplosion::Init, multipliée par xScale
 * EN: Direction of angles (A, B) (indices of the cosine table), same formula as the rays of
 * AGO3_LightExplosion::Init, multiplied by xScale */
static void AGO3_fn_vAnglesDirection(ubiS32 lA, ubiS32 lB, MTH_tdxReal xScale, MTH3D_tdstVector *p_stDir)
{
    MTH_tdxReal xCosA = AGO3_fn_xCos(lA);
    MTH_tdxReal xMSinA = AGO3_fn_xCos(lA + AGO3_C_lCosQuarterTurn);
    MTH_tdxReal xCosB = AGO3_fn_xCos(lB);
    MTH_tdxReal xMSinB = AGO3_fn_xCos(lB + AGO3_C_lCosQuarterTurn);

    p_stDir->xX = xScale * R3_FMA(xCosA, xMSinB, R3_FMA(xCosA, xCosB, xMSinA));
    p_stDir->xY = xScale * -R3_FMS(xMSinA, xMSinB, R3_FMA(-xMSinA, xCosB, xCosA));
    p_stDir->xZ = xScale * (-xMSinB + xCosB);
}

/* ==== AGO3_LightExplosion : rayons lumineux autour d'un centre ============================================
 * EN: ==== AGO3_LightExplosion: light rays around a center ===================================================== */

#define AGO3_C_ulLightNbRays 12
#define AGO3_C_ulLightNbRays2 20
#define AGO3_C_ulLightRaysTableSize 10        /* courbes d'éloignement des rayons, échantillonnées sur 10 points
                                               * EN: ray spreading curves, sampled on 10 points */
#define AGO3_C_xLightDuration 1.0f            /* l'explosion meurt à 1 s | EN: the explosion dies at 1 s */
#define AGO3_C_xLightCurveDuration 0.75f      /* durée de parcours des courbes et de l'animation
                                               * EN: traversal duration of the curves and animation */
#define AGO3_C_xLightCurveSteps 10.0f
#define AGO3_C_xLightCurveMax 9.0f
#define AGO3_C_xLightFadeStart 0.55f          /* première série : s'éteint de 0,55 s à 0,75 s
                                               * EN: first series: fades out from 0.55 s to 0.75 s */
#define AGO3_C_xLightFadeLength 0.19999998807907104f
#define AGO3_C_xLightGrowth 0.2f              /* taille × (1 + 0,2 × avancement) | EN: size × (1 + 0.2 × progress) */
#define AGO3_C_xLightSpin 0.25f               /* rotation des sprites (sens alterné d'un rayon à l'autre)
                                               * EN: sprite rotation (direction alternating from one ray to the next) */
#define AGO3_C_xLightOddSizeScale 0.5f        /* rayons impairs deux fois plus petits | EN: odd rays twice as small */
#define AGO3_C_xLightRays2Start 0.15f         /* seconde série : invisible avant 0,15 s, s'éteint de 0,65 s à 1 s
                                               * EN: second series: invisible before 0.15 s, fades out from 0.65 s to
                                               * 1 s */
#define AGO3_C_xLightRays2FadeStart 0.65f
#define AGO3_C_xLightRays2FadeLength 0.3500000238418579f
#define AGO3_C_xLightRays2Speed 2.5f
#define AGO3_C_xLightRays2Fall 2.0f           /* chute des rayons de la seconde série
                                               * EN: fall of the rays of the second series */
#define AGO3_C_xLightRays2FallScale 0.25f
#define AGO3_C_xLightRays2CenterZ 0.5f
#define AGO3_C_xLightNbFrames 12.0f           /* images de l'animation (UV) | EN: animation frames (UV) */
#define AGO3_C_ulLightLastFrame 11u
#define AGO3_C_ulLightSpriteFlags 1

typedef struct AGO3_tdstLightRay {
    MTH_tdxReal xSize;                        /* +0x00 */
    MTH_tdxReal xAlpha;                       /* +0x04 0 : pas dessiné | EN: +0x04 0: not drawn */
    MTH_tdxReal xAngle;                       /* +0x08 orientation du sprite | EN: +0x08 sprite orientation */
    MTH3D_tdstVector stOrigin;                /* +0x0c position du sprite | EN: +0x0c sprite position */
    MTH3D_tdstVector stEnd;                   /* +0x18 direction (Init : centre + direction normée), lue par
                                                 Process comme une direction (supposé : centre nul)
                                                 EN: +0x18 direction (Init: center + normalized direction), read by
                                                 Process as a direction (assumed: zero center) */
} AGO3_tdstLightRay;

typedef struct AGO3_tdstLightExplosion {
    AGO3_tdstObject stPart;                   /* +0x00 */
    void *p_vMaterial2;                       /* +0x20 AGO_g_p_vCustomIconMaterial si les UV sont imposées
                                               * EN: +0x20 AGO_g_p_vCustomIconMaterial if the UVs are imposed */
    MTH3D_tdstVector stCenter;                /* +0x24 p_stPos2 */
    MTH_tdxReal xSize;                        /* +0x30 */
    MTH_tdxReal xTime;                        /* +0x34 temps écoulé depuis la première trame
                                               * EN: +0x34 time elapsed since the first frame */
    ubiU32 bFirstFrame;                       /* +0x38 1 à l'Init | EN: +0x38 1 at Init */
    ubiU32 ulFrame;                           /* +0x3c image de l'animation (0 à 11)
                                               * EN: +0x3c animation frame (0 to 11) */
    AGO3_tdstLightRay a12_stRays[AGO3_C_ulLightNbRays];    /* +0x40 */
    AGO3_tdstLightRay a20_stRays2[AGO3_C_ulLightNbRays2];  /* +0x1f0 */
    ubiU32 a20_ulRays2Group[AGO3_C_ulLightNbRays2];        /* +0x4c0 rang des UV (0 à 3)
                                                            * EN: +0x4c0 rank of the UVs (0 to 3) */
} AGO3_tdstLightExplosion;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
R3_CHECK_OFFSET(AGO3_tdstLightExplosion, a20_stRays2, 0x1f0);
R3_CHECK_OFFSET(AGO3_tdstLightExplosion, a20_ulRays2Group, 0x4c0);
_Static_assert(sizeof(AGO3_tdstLightExplosion) == 1296, "AGO3_tdstLightExplosion");
#endif

/* code+0x295d90 : éloignement des rayons pairs (× xSize) selon l'avancement
 * EN: code+0x295d90: spreading of the even rays (× xSize) according to progress */
static const MTH_tdxReal AGO3_g_a10_xLightEvenDistance[AGO3_C_ulLightRaysTableSize] = {
    0.2807999849319458f, 0.43199998140335083f, 0.5831999778747559f, 0.6696000099182129f, 0.7128000259399414f,
    0.7343999743461609f, 0.7559999227523804f, 0.7559999227523804f, 0.7776000499725342f, 0.7776000499725342f};
/* code+0x295db8 : idem pour les rayons impairs | EN: code+0x295db8: same for the odd rays */
static const MTH_tdxReal AGO3_g_a10_xLightOddDistance[AGO3_C_ulLightRaysTableSize] = {
    0.07200000435113907f, 0.1728000044822693f, 0.36000001430511475f, 0.4752000570297241f, 0.7056000232696533f,
    0.8495999574661255f, 0.9504001140594482f, 1.0080000162124634f, 1.0368001461029053f, 1.0224000215530396f};
/* code+0x295de0 : UV (u1, v1, u2, v2) des 12 images de l'animation de la première série
 * EN: code+0x295de0: UV (u1, v1, u2, v2) of the 12 animation frames of the first series */
static const MTH_tdxReal AGO3_g_a12_a4_xLightFrameUVs[AGO3_C_ulLightNbRays][4] = {
    {0.0f, 0.75f, 0.25f, 1.0f}, {0.25f, 0.75f, 0.5f, 1.0f}, {0.5f, 0.75f, 0.75f, 1.0f}, {0.75f, 0.75f, 1.0f, 1.0f},
    {0.0f, 0.5f, 0.25f, 0.75f}, {0.25f, 0.5f, 0.5f, 0.75f}, {0.5f, 0.5f, 0.75f, 0.75f}, {0.75f, 0.5f, 1.0f, 0.75f},
    {0.0f, 0.25f, 0.25f, 0.5f}, {0.25f, 0.25f, 0.5f, 0.5f}, {0.5f, 0.25f, 0.75f, 0.5f}, {0.75f, 0.25f, 1.0f, 0.5f}};
/* code+0x295ea0 : UV des quatre groupes de la seconde série
 * EN: code+0x295ea0: UVs of the four groups of the second series */
static const MTH_tdxReal AGO3_g_a4_a4_xLightGroupUVs[4][4] = {
    {0.0f, 0.0f, 0.25f, 0.25f}, {0.25f, 0.0f, 0.5f, 0.25f}, {0.5f, 0.0f, 0.75f, 0.25f}, {0.75f, 0.0f, 1.0f, 0.25f}};

/* Éloignement des rayons à l'avancement xProgress (temps / 0,75) : interpolation linéaire dans une table de 10
 * points, × xSize
 * EN: Spreading of the rays at progress xProgress (time / 0.75): linear interpolation in a table of 10
 * points, × xSize */
static MTH_tdxReal AGO3_fn_xLightDistance(const MTH_tdxReal *p_xTable, MTH_tdxReal xProgress, MTH_tdxReal xSize)
{
    MTH_tdxReal xX = AGO3_C_xLightCurveSteps * xProgress;
    MTH_tdxReal xFrac, xBase;
    ubiU32 ulIndex, ulNext;

    if (xX < 0.0f)
        xX = 0.0f;
    else if (xX > AGO3_C_xLightCurveMax)
        xX = AGO3_C_xLightCurveMax;
    ulIndex = AGO3_fn_ulFloatToU32(xX);
    xFrac = xX - (MTH_tdxReal)ulIndex;
    ulNext = ulIndex < AGO3_C_ulLightRaysTableSize - 1 ? ulIndex + 1 : AGO3_C_ulLightRaysTableSize - 1;
    xBase = p_xTable[ulIndex];
    return xSize * R3_FMA(xFrac, p_xTable[ulNext] - xBase, xBase);
}

/* 0x291b0 Process__19AGO3_LightExplosionFv : avance le temps (meurt à 1 s) ; première série : rayons placés sur
 * leur direction à une distance tirée des tables (pairs, impairs), qui grossissent, tournent (sens alterné) et
 * s'éteignent ; seconde série : rayons qui filent le long de leur direction et retombent ; image de l'animation
 * EN: Process__19AGO3_LightExplosionFv: advances time (dies at 1 s); first series: rays placed on
 * their direction at a distance taken from the tables (even, odd), growing, rotating (alternating direction) and
 * fading; second series: rays that shoot along their direction and fall back; animation frame */
void AGO3_LightExplosion_vProcess(void *p_vThis)
{
    AGO3_tdstLightExplosion *p_stThis = (AGO3_tdstLightExplosion *)p_vThis;
    AGO3_tdstLightRay *p_stRay;
    MTH_tdxReal xTime, xProgress, xAlpha, xAlpha2, xGrowth, xSpin, xDist, xStep, xFall, xRest;
    ubiU32 i, ulFrame;

    if (p_stThis->bFirstFrame != 0) {
        p_stThis->xTime = 0.0f;
        p_stThis->bFirstFrame = 0;
    } else {
        p_stThis->xTime = p_stThis->xTime + AGO_g_xFrameParam;
    }
    xTime = p_stThis->xTime;
    if (!(xTime < AGO3_C_xLightDuration)) {
        p_stThis->stPart.bDead = 1;
        return;
    }

    xProgress = xTime / AGO3_C_xLightCurveDuration;
    /* au-delà de 0,75 s l'alpha devient négatif (le rayon reste dessiné, alpha ≠ 0)
     * EN: beyond 0.75 s alpha becomes negative (the ray remains drawn, alpha ≠ 0) */
    xAlpha2 = AGO3_C_xAlphaMax;
    if (!(xTime < AGO3_C_xLightFadeStart))
        xAlpha = xAlpha2 * ((AGO3_C_xLightCurveDuration - xTime) / AGO3_C_xLightFadeLength);
    else
        xAlpha = xAlpha2;

    /* première série, rayons pairs puis impairs (sens de rotation alterné d'un rayon au suivant de même parité)
     * EN: first series, even rays then odd (rotation direction alternating from one ray to the next of same parity) */
    xDist = AGO3_fn_xLightDistance(AGO3_g_a10_xLightEvenDistance, xProgress, p_stThis->xSize);
    xGrowth = 1.0f + AGO3_C_xLightGrowth * xProgress;
    xSpin = AGO3_C_xLightSpin;
    for (i = 0; i < AGO3_C_ulLightNbRays; i += 2) {
        p_stRay = &p_stThis->a12_stRays[i];
        p_stRay->stOrigin.xX = R3_FMA(p_stRay->stEnd.xX, xDist, p_stThis->stPart.stPosition.xX);
        p_stRay->stOrigin.xY = R3_FMA(p_stRay->stEnd.xY, xDist, p_stThis->stPart.stPosition.xY);
        p_stRay->stOrigin.xZ = R3_FMA(p_stRay->stEnd.xZ, xDist, p_stThis->stPart.stPosition.xZ);
        p_stRay->xAlpha = xAlpha;
        p_stRay->xSize = xGrowth * p_stThis->xSize;
        p_stRay->xAngle = R3_FMA(AGO_g_xFrameParam, xSpin, p_stRay->xAngle);
        xSpin = xSpin * -1.0f;
    }
    xDist = AGO3_fn_xLightDistance(AGO3_g_a10_xLightOddDistance, p_stThis->xTime / AGO3_C_xLightCurveDuration,
                                   p_stThis->xSize);
    for (i = 1; i < AGO3_C_ulLightNbRays; i += 2) {
        p_stRay = &p_stThis->a12_stRays[i];
        p_stRay->stOrigin.xX = R3_FMA(p_stRay->stEnd.xX, xDist, p_stThis->stPart.stPosition.xX);
        p_stRay->stOrigin.xY = R3_FMA(p_stRay->stEnd.xY, xDist, p_stThis->stPart.stPosition.xY);
        p_stRay->stOrigin.xZ = R3_FMA(p_stRay->stEnd.xZ, xDist, p_stThis->stPart.stPosition.xZ);
        p_stRay->xAlpha = xAlpha;
        p_stRay->xSize = AGO3_C_xLightOddSizeScale * (xGrowth * p_stThis->xSize);
        p_stRay->xAngle = R3_FMA(AGO_g_xFrameParam, xSpin, p_stRay->xAngle);
        xSpin = xSpin * -1.0f;
    }

    /* seconde série | EN: second series */
    if (xTime < AGO3_C_xLightRays2Start)
        xAlpha2 = 0.0f;
    else if (!(xTime < AGO3_C_xLightRays2FadeStart))
        xAlpha2 = xAlpha2 * ((1.0f - xTime) / AGO3_C_xLightRays2FadeLength);
    if (xTime > 1.0f)
        xTime = 1.0f;
    xRest = 1.0f - xTime;
    xStep = p_stThis->xSize * ((AGO3_C_xLightRays2Speed * xRest) * AGO_g_xFrameParam);
    xFall = AGO3_C_xLightRays2FallScale *
            (AGO3_C_xLightRays2Fall * ((AGO3_C_xLightRays2Speed * (1.0f - xRest)) * AGO_g_xFrameParam));
    for (i = 0; i < AGO3_C_ulLightNbRays2; i++) {
        p_stRay = &p_stThis->a20_stRays2[i];
        p_stRay->stOrigin.xX = R3_FMA(p_stRay->stEnd.xX, xStep, p_stRay->stOrigin.xX);
        p_stRay->stOrigin.xY = R3_FMA(p_stRay->stEnd.xY, xStep, p_stRay->stOrigin.xY);
        p_stRay->stOrigin.xZ = p_stRay->stOrigin.xZ +
                               R3_FMA(AGO3_C_xLightRays2CenterZ, p_stThis->stCenter.xZ * xStep,
                                      R3_FMS(p_stRay->stEnd.xZ, xStep, xFall));
        p_stRay->xAlpha = xAlpha2;
    }

    ulFrame = AGO3_fn_ulFloatToU32(AGO3_C_xLightNbFrames * xProgress);
    p_stThis->ulFrame = ulFrame;
    if (ulFrame > AGO3_C_ulLightLastFrame)
        p_stThis->ulFrame = AGO3_C_ulLightLastFrame;
}

/* 0x29040 Display__19AGO3_LightExplosionFP27GLD_tdstViewportAttributes_ : rayons d'alpha non nul, première série
 * en sprites orientés (UV de l'image courante), seconde en sprites simples (UV de leur groupe) ; l'alpha global
 * n'est pas rétabli
 * EN: Display__19AGO3_LightExplosionFP27GLD_tdstViewportAttributes_: rays of non-zero alpha, first series
 * as oriented sprites (UVs of the current frame), second as simple sprites (UVs of their group); global alpha
 * is not restored */
void AGO3_LightExplosion_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstLightExplosion *p_stThis = (AGO3_tdstLightExplosion *)p_vThis;
    const MTH_tdxReal *p_xUV = AGO3_g_a12_a4_xLightFrameUVs[p_stThis->ulFrame];
    AGO3_tdstLightRay *p_stRay;
    ubiU32 i;

    for (i = 0; i < AGO3_C_ulLightNbRays; i++) {
        p_stRay = &p_stThis->a12_stRays[i];
        if (0.0f != p_stRay->xAlpha) {
            GLI_vSetGlobalAlpha(p_stRay->xAlpha);
            GLI_vDrawWorldSpriteWithUVsOrientedOpt(&p_stRay->stOrigin, p_stThis->stPart.p_stMaterial,
                                                   p_stRay->xSize, p_stRay->xSize, p_xUV[0], p_xUV[1], p_xUV[2],
                                                   p_xUV[3], p_stVpt, AGO3_C_ulLightSpriteFlags, p_stRay->xAngle);
        }
    }
    for (i = 0; i < AGO3_C_ulLightNbRays2; i++) {
        p_stRay = &p_stThis->a20_stRays2[i];
        if (0.0f != p_stRay->xAlpha) {
            p_xUV = AGO3_g_a4_a4_xLightGroupUVs[p_stThis->a20_ulRays2Group[i]];
            GLI_vSetGlobalAlpha(p_stRay->xAlpha);
            GLI_vDrawWorldSpriteWithUVs(&p_stRay->stOrigin.xX, p_stThis->stPart.p_stMaterial, p_stRay->xSize,
                                        p_stRay->xSize, p_xUV[0], p_xUV[1], p_xUV[2], p_xUV[3], p_stVpt,
                                        AGO3_C_ulLightSpriteFlags);
        }
    }
}

/* ==== AGO3_SphericalRadiance : rayons en quadrilatères autour d'un point ==================================
 * EN: ==== AGO3_SphericalRadiance: quadrilateral rays around a point =========================================== */

#define AGO3_C_ulRadianceMaxRays 25
#define AGO3_C_ulRadianceModeZero 0           /* ulMode : exposant 0, 0,5, 1, ou entier stCurve.xZ + 1
                                               * EN: ulMode: exponent 0, 0.5, 1, or integer stCurve.xZ + 1 */
#define AGO3_C_ulRadianceModeSqrt 1
#define AGO3_C_ulRadianceModeLinear 2
#define AGO3_C_ulRadianceModePower 3
#define AGO3_C_xRadianceTimeScale 0.1f        /* vitesse de rotation des rayons | EN: ray rotation speed */
#define AGO3_C_xRadianceSpeedA 0.9f
#define AGO3_C_xRadianceSpeedB 0.8111199736595154f
#define AGO3_C_xRadianceStepA 0.13539999723434448f /* décalage des paramètres d'un rayon au suivant
                                                    * EN: parameter offset from one ray to the next */
#define AGO3_C_xRadianceStepB 0.2320999950170517f
#define AGO3_C_xRadianceWobble 0.03500000014901161f /* écart des deux bords du rayon
                                                     * EN: spread of the two edges of the ray */
#define AGO3_C_xRadianceTwoPi 6.2829999923706055f   /* 2π arrondi (sic) pour les angles des rayons
                                                     * EN: 2π rounded (sic) for the ray angles */
#define AGO3_C_xRadianceInvSqrt3 0.5773502588272095f
#define AGO3_C_xRadianceFade1 1.0f
#define AGO3_C_xRadianceFade2 0.1f

typedef struct AGO3_tdstRadianceQuad {
    MTH3D_tdstVector stOuter1;                /* +0x00 extrémité extérieure, premier bord
                                               * EN: +0x00 outer end, first edge */
    MTH3D_tdstVector stOuter2;                /* +0x0c extrémité extérieure, second bord
                                               * EN: +0x0c outer end, second edge */
    MTH3D_tdstVector stInner1;                /* +0x18 */
    MTH3D_tdstVector stInner2;                /* +0x24 */
} AGO3_tdstRadianceQuad;

typedef struct AGO3_tdstSphericalRadiance {
    AGO3_tdstObject stPart;                   /* +0x00 */
    ubiU8 aUnknown20[0x50 - 0x20];
    AGO3_tdstRadianceQuad a25_stQuads[AGO3_C_ulRadianceMaxRays]; /* +0x50 */
    ubiU8 aUnknown500[0x510 - 0x500];
    MTH3D_tdstVector stCurve;                 /* +0x510 (début, fin, exposant) de la courbe de V (AGO_g_a2_xIconUV2,
                                                 sinon (0, 0, 1))
                                                 EN: +0x510 (start, end, exponent) of the V curve (AGO_g_a2_xIconUV2,
                                                 otherwise (0, 0, 1)) */
    ubiU32 ulMode;                            /* +0x51c 0, 1, 2 selon l'exposant (0 ; 0,5 ; 1), sinon 3
                                               * EN: +0x51c 0, 1, 2 according to the exponent (0; 0.5; 1), otherwise
                                               * 3 */
    MTH_tdxReal xElapsed;                     /* +0x520 temps écoulé (0 : première trame)
                                               * EN: +0x520 elapsed time (0: first frame) */
    MTH_tdxReal xRemaining;                   /* +0x524 durée de vie restante (AGO_g_xCustomIconParam, sinon 1)
                                               * EN: +0x524 remaining lifetime (AGO_g_xCustomIconParam, otherwise 1) */
    MTH_tdxReal xInvDuration;                 /* +0x528 1 / durée de vie | EN: +0x528 1 / lifetime */
    MTH_tdxReal xU;                           /* +0x52c U des quadrilatères (jamais écrit par ces méthodes)
                                               * EN: +0x52c U of the quadrilaterals (never written by these methods) */
    MTH_tdxReal xV;                           /* +0x530 V des quadrilatères, suit la courbe
                                               * EN: +0x530 V of the quadrilaterals, follows the curve */
    ubiU32 ulNbRays;                          /* +0x534 25 au plus | EN: +0x534 25 at most */
    MTH_tdxReal xInnerRadius;                 /* +0x538 (supposé : retranché du rayon pour les points intérieurs)
                                               * EN: +0x538 (assumed: subtracted from the radius for the inner
                                               * points) */
    MTH_tdxReal xOuterRadius;                 /* +0x53c */
    ubiU32 bCustomU1;                         /* +0x540 Z des directions rendu positif
                                               * EN: +0x540 Z of the directions made positive */
    ubiU32 ulIndex;                           /* +0x544 rang dans AGO3_g_a10_ulSphericalRadianceHandles
                                               * EN: +0x544 rank in AGO3_g_a10_ulSphericalRadianceHandles */
} AGO3_tdstSphericalRadiance;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
R3_CHECK_OFFSET(AGO3_tdstSphericalRadiance, stCurve, 0x510);
R3_CHECK_OFFSET(AGO3_tdstSphericalRadiance, xU, 0x52c);
R3_CHECK_OFFSET(AGO3_tdstSphericalRadiance, ulIndex, 0x544);
_Static_assert(sizeof(AGO3_tdstSphericalRadiance) == 1352, "AGO3_tdstSphericalRadiance");
#endif

/* Angle tiré de la partie fractionnaire de xParam (l'entier tronqué est reconverti comme non signé), en indice de
 * la table des cosinus
 * EN: Angle drawn from the fractional part of xParam (the truncated integer is converted back as unsigned), as an
 * index of the cosine table */
static ubiS32 AGO3_fn_lRadianceAngle(MTH_tdxReal xParam)
{
    MTH_tdxReal xAngle = (xParam - (MTH_tdxReal)(ubiU32)R3_FloatToS32(xParam)) * AGO3_C_xRadianceTwoPi;

    return R3_FloatToS32(AGO3_C_xCosTableScale * xAngle);
}

/* 0x24190 DesInit__22AGO3_SphericalRadianceFv : objet marqué mort et oublié de la table des rayonnements
 * EN: DesInit__22AGO3_SphericalRadianceFv: object marked dead and forgotten from the radiance table */
void AGO3_SphericalRadiance_vDesInit(void *p_vThis)
{
    AGO3_tdstSphericalRadiance *p_stThis = (AGO3_tdstSphericalRadiance *)p_vThis;

    p_stThis->stPart.bDead = 1;
    AGO3_g_a10_ulSphericalRadianceHandles[p_stThis->ulIndex] = 0;
}

/* 0x29d60 Process__22AGO3_SphericalRadianceFv : décompte la durée de vie, fait suivre à V la courbe
 * début + (fin - début) × avancement^exposant, puis place les quadrilatères des rayons : trois directions par
 * rayon tirées d'angles qui tournent avec l'heure, extrémités extérieures à xOuterRadius, points intérieurs
 * reculés le long de la troisième
 * EN: Process__22AGO3_SphericalRadianceFv: counts down the lifetime, makes V follow the curve
 * start + (end - start) × progress^exponent, then places the quadrilaterals of the rays: three directions per
 * ray drawn from angles that rotate with time, outer ends at xOuterRadius, inner points
 * set back along the third */
void AGO3_SphericalRadiance_vProcess(void *p_vThis)
{
    AGO3_tdstSphericalRadiance *p_stThis = (AGO3_tdstSphericalRadiance *)p_vThis;
    AGO3_tdstRadianceQuad *p_stQuad;
    MTH3D_tdstVector stDir1, stDir2, stDir3;
    MTH_tdxReal xProgress, xT, xSpeedA, xSpeedB, xRay, xA, xB, xC, xD, xDepth;
    ubiS32 lWobble;
    ubiU32 i;

    if (p_stThis->stPart.bDead == 1)
        return;
    p_stThis->xRemaining = p_stThis->xRemaining - AGO_g_xFrameParam;
    if (0.0f == p_stThis->xElapsed) {
        p_stThis->xV = p_stThis->stCurve.xX;
        p_stThis->xElapsed = p_stThis->xElapsed + AGO_g_xFrameParam;
    } else {
        p_stThis->xElapsed = p_stThis->xElapsed + AGO_g_xFrameParam;
        if (!(p_stThis->xRemaining > 0.0f))
            p_stThis->stPart.bDead = 1;
        xProgress = p_stThis->xElapsed * p_stThis->xInvDuration;
        switch (p_stThis->ulMode) {
        case AGO3_C_ulRadianceModeZero:
            p_stThis->xV = 0.0f;
            break;
        case AGO3_C_ulRadianceModeSqrt:
            p_stThis->xV = (MTH_tdxReal)sqrt(xProgress);
            break;
        case AGO3_C_ulRadianceModeLinear:
            p_stThis->xV = xProgress;
            break;
        case AGO3_C_ulRadianceModePower:
            p_stThis->xV = xProgress;
            for (i = 0; i < AGO3_fn_ulFloatToU32(p_stThis->stCurve.xZ); i++)
                p_stThis->xV = p_stThis->xV * xProgress;
            break;
        default:
            break;
        }
        p_stThis->xV = R3_FMA(p_stThis->xV, p_stThis->stCurve.xY - p_stThis->stCurve.xX, p_stThis->stCurve.xX);
    }
    if (!(p_stThis->xRemaining > 0.0f)) {
        p_stThis->stPart.bDead = 1;
        return;
    }

    xT = AGO3_C_xRadianceTimeScale * GLI_g_xCurrentTime;
    xSpeedA = AGO3_C_xRadianceSpeedA * xT;
    xSpeedB = AGO3_C_xRadianceSpeedB * xT;
    xRay = 0.0f;
    p_stQuad = p_stThis->a25_stQuads;
    for (i = 0; i < p_stThis->ulNbRays; i++) {
        /* paramètres des deux bords du rayon et de leur milieu
         * EN: parameters of the two edges of the ray and of their middle */
        lWobble = R3_FloatToS32(AGO3_C_xCosTableScale * (xT + xRay));
        xA = R3_FMA(AGO3_C_xRadianceStepA, xRay, xSpeedA);
        xB = R3_FMA(AGO3_C_xRadianceStepB, xRay, xSpeedB);
        xC = R3_FMA(AGO3_C_xRadianceWobble, AGO3_fn_xCos(lWobble), xA);
        xD = R3_FMA(AGO3_C_xRadianceWobble, AGO3_fn_xCos(lWobble + AGO3_C_lCosQuarterTurn), xB);
        AGO3_fn_vAnglesDirection(AGO3_fn_lRadianceAngle(xA), AGO3_fn_lRadianceAngle(xB),
                                 AGO3_C_xRadianceInvSqrt3, &stDir1);
        AGO3_fn_vAnglesDirection(AGO3_fn_lRadianceAngle(xC), AGO3_fn_lRadianceAngle(xD),
                                 AGO3_C_xRadianceInvSqrt3, &stDir2);
        xA = 0.5f * (xA + xC);
        xB = 0.5f * (xB + xD);
        AGO3_fn_vAnglesDirection(AGO3_fn_lRadianceAngle(xA), AGO3_fn_lRadianceAngle(xB),
                                 AGO3_C_xRadianceInvSqrt3, &stDir3);
        if (p_stThis->bCustomU1 != 0) {
            stDir1.xZ = (MTH_tdxReal)fabs(stDir1.xZ);
            stDir2.xZ = (MTH_tdxReal)fabs(stDir2.xZ);
            stDir3.xZ = (MTH_tdxReal)fabs(stDir3.xZ);
        }
        xRay = xRay + 1.0f;

        p_stQuad->stOuter1.xX = R3_FMA(stDir1.xX, p_stThis->xOuterRadius, p_stThis->stPart.stPosition.xX);
        p_stQuad->stOuter1.xY = R3_FMA(stDir1.xY, p_stThis->xOuterRadius, p_stThis->stPart.stPosition.xY);
        p_stQuad->stOuter1.xZ = R3_FMA(stDir1.xZ, p_stThis->xOuterRadius, p_stThis->stPart.stPosition.xZ);
        p_stQuad->stOuter2.xX = R3_FMA(stDir2.xX, p_stThis->xOuterRadius, p_stThis->stPart.stPosition.xX);
        p_stQuad->stOuter2.xY = R3_FMA(stDir2.xY, p_stThis->xOuterRadius, p_stThis->stPart.stPosition.xY);
        p_stQuad->stOuter2.xZ = R3_FMA(stDir2.xZ, p_stThis->xOuterRadius, p_stThis->stPart.stPosition.xZ);
        xDepth = p_stThis->xOuterRadius - p_stThis->xInnerRadius;
        stDir3.xX = stDir3.xX * xDepth;
        stDir3.xY = stDir3.xY * xDepth;
        stDir3.xZ = stDir3.xZ * xDepth;
        p_stQuad->stInner1.xX = p_stQuad->stOuter1.xX - stDir3.xX;
        p_stQuad->stInner1.xY = p_stQuad->stOuter1.xY - stDir3.xY;
        p_stQuad->stInner1.xZ = p_stQuad->stOuter1.xZ - stDir3.xZ;
        p_stQuad->stInner2.xX = p_stQuad->stOuter2.xX - stDir3.xX;
        p_stQuad->stInner2.xY = p_stQuad->stOuter2.xY - stDir3.xY;
        p_stQuad->stInner2.xZ = p_stQuad->stOuter2.xZ - stDir3.xZ;
        p_stQuad++;
    }
}

/* 0x29c70 Display__22AGO3_SphericalRadianceFP27GLD_tdstViewportAttributes_ : quadrilatères des rayons, alpha
 * plein, UV (U, V) - (U + 1, V + 1)
 * EN: Display__22AGO3_SphericalRadianceFP27GLD_tdstViewportAttributes_: ray quadrilaterals, full
 * alpha, UV (U, V) - (U + 1, V + 1) */
void AGO3_SphericalRadiance_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstSphericalRadiance *p_stThis = (AGO3_tdstSphericalRadiance *)p_vThis;
    AGO3_tdstRadianceQuad *p_stQuad = p_stThis->a25_stQuads;
    ubiU32 i;

    for (i = 0; i < p_stThis->ulNbRays; i++, p_stQuad++) {
        GLI_vSetGlobalAlpha(AGO3_C_xAlphaMax);
        GLI_vDrawWorldQuadWithUVsAndFade(p_stVpt, &p_stQuad->stInner1.xX, &p_stQuad->stInner2.xX,
                                         &p_stQuad->stOuter2.xX, &p_stQuad->stOuter1.xX, p_stThis->xU, p_stThis->xV,
                                         1.0f + p_stThis->xU, 1.0f + p_stThis->xV, p_stThis->stPart.p_stMaterial,
                                         AGO3_C_xRadianceFade1, AGO3_C_xRadianceFade2);
    }
}

/* ==== AGO3_SwirlingBubbles : traînée de bulles qui tourbillonnent autour d'une direction ==================
 * EN: ==== AGO3_SwirlingBubbles: trail of bubbles swirling around a direction ================================== */

#define AGO3_C_ulBubblesMax 512               /* file circulaire de bulles | EN: circular queue of bubbles */
#define AGO3_C_ulBubblesMask 511u
#define AGO3_C_ulBubblesFirstMask 0x200u      /* sic : masque de la tête quand une bulle meurt (511 voulu)
                                               * EN: sic: head mask when a bubble dies (511 intended) */
#define AGO3_C_xBubblesSpin 25.132741928100586f /* 8π : tours par seconde × 2π | EN: 8π: turns per second × 2π */
#define AGO3_C_xBubblesRadius 0.9f
#define AGO3_C_xBubblesSizeMin 0.5f           /* taille 0,04 × (0,5 à 2) | EN: size 0.04 × (0.5 to 2) */
#define AGO3_C_xBubblesSizeRange 1.5f
#define AGO3_C_xBubblesSizeScale 0.04f
#define AGO3_C_xBubblesLife 1.0f              /* xLife à la naissance | EN: xLife at birth */
#define AGO3_C_xBubblesDuration 10.0f         /* durée de vie en secondes | EN: lifetime in seconds */
#define AGO3_C_xBubblesJitterMin -0.02f       /* bruit horizontal -0,02 à 0,02 | EN: horizontal noise -0.02 to 0.02 */
#define AGO3_C_xBubblesJitterRange 0.04f
#define AGO3_C_xBubblesRise 0.1f              /* montée proportionnelle à la taille | EN: rise proportional to size */
#define AGO3_C_ulBubblesSpriteFlags 1

typedef struct AGO3_tdstBubble {
    MTH3D_tdstVector stPosition;              /* +0x00 */
    MTH3D_tdstVector stSpeed;                 /* +0x0c -stDirection à la naissance | EN: +0x0c -stDirection at birth */
    MTH_tdxReal xSize;                        /* +0x18 */
    MTH_tdxReal xLife;                        /* +0x1c 1 à la naissance, décroît : la bulle ralentit et monte
                                               * EN: +0x1c 1 at birth, decreases: the bubble slows down and rises */
    MTH_tdxReal xTimeLeft;                    /* +0x20 */
} AGO3_tdstBubble;

typedef struct AGO3_tdstSwirlingBubbles {
    AGO3_tdstObject stPart;                   /* +0x00 */
    MTH3D_tdstVector stDirection;             /* +0x20 p_stPos2 (axe du tourbillon) | EN: +0x20 p_stPos2 (swirl axis) */
    MTH3D_tdstVector stPrevPosition;          /* +0x2c position précédente | EN: +0x2c previous position */
    MTH_tdxReal xAngle;                       /* +0x38 angle du tourbillon | EN: +0x38 swirl angle */
    ubiU32 ulNbBubbles;                       /* +0x3c */
    ubiU32 ulNextBubble;                      /* +0x40 case de la prochaine bulle | EN: +0x40 slot of the next bubble */
    ubiU32 ulFirstBubble;                     /* +0x44 case de la plus ancienne | EN: +0x44 slot of the oldest */
    ubiU32 bNewPosition;                      /* +0x48 1 à chaque Init : émettre cette trame
                                               * EN: +0x48 1 at each Init: emit this frame */
    ubiU32 bHasPosition;                      /* +0x4c position précédente valable
                                               * EN: +0x4c previous position valid */
    AGO3_tdstBubble a512_stBubbles[AGO3_C_ulBubblesMax]; /* +0x50 */
} AGO3_tdstSwirlingBubbles;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
R3_CHECK_OFFSET(AGO3_tdstSwirlingBubbles, a512_stBubbles, 0x50);
_Static_assert(sizeof(AGO3_tdstSwirlingBubbles) == 18512, "AGO3_tdstSwirlingBubbles");
#endif

/* Bulle émise en p_stPoint, vitesse -stDirection, taille au hasard ; avance l'indice d'écriture
 * EN: Bubble emitted at p_stPoint, velocity -stDirection, random size; advances the write index */
static void AGO3_fn_vBubblesEmit(AGO3_tdstSwirlingBubbles *p_stThis, MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ)
{
    AGO3_tdstBubble *p_stBubble = &p_stThis->a512_stBubbles[p_stThis->ulNextBubble];
    MTH_tdxReal xRand;

    p_stBubble->stPosition.xX = xX;
    p_stBubble->stPosition.xY = xY;
    p_stBubble->stPosition.xZ = xZ;
    p_stBubble->stSpeed.xX = -p_stThis->stDirection.xX;
    p_stBubble->stSpeed.xY = -p_stThis->stDirection.xY;
    p_stBubble->stSpeed.xZ = -p_stThis->stDirection.xZ;
    xRand = (MTH_tdxReal)rand();
    p_stBubble->xSize =
        AGO3_C_xBubblesSizeScale * (AGO3_C_xBubblesSizeMin + AGO3_C_xBubblesSizeRange * xRand / AGO3_C_xRandMax);
    p_stBubble->xLife = AGO3_C_xBubblesLife;
    p_stBubble->xTimeLeft = AGO3_C_xBubblesDuration;
    p_stThis->ulNextBubble = (p_stThis->ulNextBubble + 1) & AGO3_C_ulBubblesMask;
    p_stThis->ulNbBubbles = p_stThis->ulNbBubbles + 1;
}

/* 0x2a640 Process__20AGO3_SwirlingBubblesFv : si l'objet a été relancé cette trame, émet des paires de bulles
 * opposées autour de l'axe stDirection (le long du trajet depuis la position précédente, par sous-pas) en faisant
 * tourner l'angle ; puis fait vieillir les bulles (déplacement, bruit, montée), meurt quand il n'y en a plus
 * EN: Process__20AGO3_SwirlingBubblesFv: if the object was relaunched this frame, emits pairs of opposite
 * bubbles around the stDirection axis (along the path from the previous position, by substeps) while
 * rotating the angle; then ages the bubbles (movement, noise, rise), dies when there are none left */
void AGO3_SwirlingBubbles_vProcess(void *p_vThis)
{
    AGO3_tdstSwirlingBubbles *p_stThis = (AGO3_tdstSwirlingBubbles *)p_vThis;
    AGO3_tdstBubble *p_stBubble;
    MTH3D_tdstVector stStep, stCur, stCross;
    MTH_tdxReal xSpin, xInv, xUX, xUY, xUZ, xMTY, xCos, xMSin, xOffX, xOffY, xOffZ, xLife, xMove, xRand;
    ubiU32 ulNbSteps, ulReserve, ulNb, ulIndex, i;
    ubiS32 lAngle;

    if (p_stThis->bNewPosition != 0) {
        stStep.xX = stStep.xY = stStep.xZ = 0.0f;
        xSpin = AGO3_C_xBubblesSpin * AGO_g_xFrameParam;
        if (p_stThis->bHasPosition != 0) {
            /* 2 × (nombre de trames moteur écoulées) sous-pas entre la position précédente et la nouvelle
             * EN: 2 × (number of engine frames elapsed) substeps between the previous position and the new one */
            ulNbSteps = (ubiU32)R3_FloatToS32(0.5f + AGO_g_xFrameParam / GAM_g_stEngineStructure.xFrameLength) << 1;
            xInv = 1.0f / (MTH_tdxReal)ulNbSteps;
            stStep.xX = xInv * (p_stThis->stPart.stPosition.xX - p_stThis->stPrevPosition.xX);
            stStep.xY = xInv * (p_stThis->stPart.stPosition.xY - p_stThis->stPrevPosition.xY);
            stStep.xZ = xInv * (p_stThis->stPart.stPosition.xZ - p_stThis->stPrevPosition.xZ);
            xSpin = xSpin * xInv;
            stCur.xX = p_stThis->stPrevPosition.xX + stStep.xX;
            stCur.xY = p_stThis->stPrevPosition.xY + stStep.xY;
            stCur.xZ = p_stThis->stPrevPosition.xZ + stStep.xZ;
        } else {
            stCur.xX = p_stThis->stPart.stPosition.xX;
            stCur.xY = p_stThis->stPart.stPosition.xY;
            stCur.xZ = p_stThis->stPart.stPosition.xZ;
            ulNbSteps = 1;
        }
        /* place pour 4 bulles par sous-pas (2 seulement sont émises) : les plus anciennes sont oubliées
         * EN: room for 4 bubbles per substep (only 2 are emitted): the oldest are forgotten */
        ulReserve = ulNbSteps << 2;
        if (p_stThis->ulNbBubbles + ulReserve >= AGO3_C_ulBubblesMax) {
            p_stThis->ulFirstBubble = (p_stThis->ulFirstBubble + ulReserve) & AGO3_C_ulBubblesMask;
            p_stThis->ulNbBubbles = p_stThis->ulNbBubbles - ulReserve;
        }
        while (ulNbSteps-- != 0) {
            p_stThis->xAngle = p_stThis->xAngle + xSpin;
            p_stThis->xAngle = p_stThis->xAngle - (p_stThis->xAngle < AGO3_C_xTwoPi ? 0.0f : AGO3_C_xTwoPi);
            /* repère (u, stDirection × u) perpendiculaire à l'axe, u horizontal
             * EN: basis (u, stDirection × u) perpendicular to the axis, u horizontal */
            xMTY = -p_stThis->stDirection.xY;
            xUY = p_stThis->stDirection.xX;
            xUZ = 0.0f;
            xInv = 1.0f / (MTH_tdxReal)sqrt(xUZ + R3_FMA(xMTY, xMTY, xUY * xUY));
            lAngle = R3_FloatToS32(AGO3_C_xCosTableScale * p_stThis->xAngle);
            xUY = xUY * xInv;
            xUX = xMTY * xInv;
            xUZ = xUZ * xInv;
            stCross.xX = R3_FMS(p_stThis->stDirection.xY, xUZ, p_stThis->stDirection.xZ * xUY);
            stCross.xY = R3_FMS(p_stThis->stDirection.xZ, xUX, p_stThis->stDirection.xX * xUZ);
            stCross.xZ = R3_FMS(p_stThis->stDirection.xX, xUY, p_stThis->stDirection.xY * xUX);
            xCos = AGO3_fn_xCos(lAngle);
            xMSin = AGO3_fn_xCos(lAngle + AGO3_C_lCosQuarterTurn);
            xOffX = AGO3_C_xBubblesRadius * R3_FMA(xCos, xUX, xMSin * stCross.xX);
            xOffY = AGO3_C_xBubblesRadius * R3_FMA(xCos, xUY, xMSin * stCross.xY);
            xOffZ = AGO3_C_xBubblesRadius * R3_FMA(xCos, xUZ, xMSin * stCross.xZ);
            AGO3_fn_vBubblesEmit(p_stThis, stCur.xX + xOffX, stCur.xY + xOffY, stCur.xZ + xOffZ);
            AGO3_fn_vBubblesEmit(p_stThis, stCur.xX + -xOffX, stCur.xY + -xOffY, stCur.xZ + -xOffZ);
            /* sic : ET bit à bit avec le nombre de sous-pas restants : la position n'avance qu'un sous-pas sur
             * deux et ne parcourt que la moitié du trajet
             * EN: sic: bitwise AND with the number of remaining substeps: the position only advances one substep out
             * of
             * two and only covers half of the path */
            if ((p_stThis->bHasPosition & ulNbSteps) != 0) {
                stCur.xX = stCur.xX + stStep.xX;
                stCur.xY = stCur.xY + stStep.xY;
                stCur.xZ = stCur.xZ + stStep.xZ;
            }
        }
    }

    p_stThis->bHasPosition = p_stThis->bNewPosition;
    ulNb = p_stThis->ulNbBubbles;
    if (ulNb == 0) {
        p_stThis->stPart.bDead = 1;
    } else {
        ulIndex = p_stThis->ulFirstBubble;
        p_stBubble = &p_stThis->a512_stBubbles[ulIndex];
        for (i = 0; i < ulNb; i++) {
            p_stBubble->xTimeLeft = p_stBubble->xTimeLeft - AGO_g_xFrameParam;
            if (!(p_stBubble->xTimeLeft > 0.0f)) {
                /* bulle morte : la tête de file avance (sic : masque 0x200 au lieu de 0x1ff, l'indice de tête
                 * retombe à 0 ou vaut 512)
                 * EN: dead bubble: the queue head advances (sic: mask 0x200 instead of 0x1ff, the head index
                 * falls back to 0 or equals 512) */
                ulIndex = (ulIndex + 1) & AGO3_C_ulBubblesMask;
                p_stThis->ulFirstBubble = (p_stThis->ulFirstBubble + 1) & AGO3_C_ulBubblesFirstMask;
                p_stBubble = &p_stThis->a512_stBubbles[ulIndex];
                p_stThis->ulNbBubbles = p_stThis->ulNbBubbles - 1;
                continue;
            }
            p_stBubble->xLife = p_stBubble->xLife - AGO_g_xFrameParam;
            xLife = p_stBubble->xLife < 0.0f ? 0.0f : p_stBubble->xLife;
            xMove = xLife * AGO_g_xFrameParam;
            xRand = (MTH_tdxReal)rand();
            p_stBubble->stPosition.xX =
                p_stBubble->stPosition.xX +
                R3_FMA(p_stBubble->stSpeed.xX, xMove,
                       AGO3_C_xBubblesJitterMin + AGO3_C_xBubblesJitterRange * xRand / AGO3_C_xRandMax);
            xRand = (MTH_tdxReal)rand();
            ulIndex = (ulIndex + 1) & AGO3_C_ulBubblesMask;
            p_stBubble->stPosition.xY =
                p_stBubble->stPosition.xY +
                R3_FMA(p_stBubble->stSpeed.xY, xMove,
                       AGO3_C_xBubblesJitterMin + AGO3_C_xBubblesJitterRange * xRand / AGO3_C_xRandMax);
            p_stBubble->stPosition.xZ =
                p_stBubble->stPosition.xZ +
                R3_FMA(AGO3_C_xBubblesRise, p_stBubble->xSize,
                       R3_FMA(p_stBubble->stSpeed.xZ, xMove, (1.0f - xLife) * AGO_g_xFrameParam));
            p_stBubble = &p_stThis->a512_stBubbles[ulIndex];
        }
    }
    p_stThis->bNewPosition = 0;
}

/* 0x2a550 Display__20AGO3_SwirlingBubblesFP27GLD_tdstViewportAttributes_ : un sprite par bulle vivante, de la plus
 * ancienne à la plus récente (la première case n'est pas ramenée dans la file : voir le masque 0x200 de Process)
 * EN: Display__20AGO3_SwirlingBubblesFP27GLD_tdstViewportAttributes_: one sprite per living bubble, from the
 * oldest to the most recent (the first slot is not brought back into the queue: see Process's 0x200 mask) */
void AGO3_SwirlingBubbles_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstSwirlingBubbles *p_stThis = (AGO3_tdstSwirlingBubbles *)p_vThis;
    AGO3_tdstBubble *p_stBubble;
    ubiU32 ulIndex = p_stThis->ulFirstBubble;
    ubiU32 i;

    for (i = 0; i < p_stThis->ulNbBubbles; i++) {
        p_stBubble = &p_stThis->a512_stBubbles[ulIndex];
        GLI_vDrawWorldSprite(&p_stBubble->stPosition.xX, p_stThis->stPart.p_stMaterial, p_stBubble->xSize,
                             p_stBubble->xSize, p_stVpt, AGO3_C_ulBubblesSpriteFlags);
        ulIndex = (ulIndex + 1) & AGO3_C_ulBubblesMask;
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
ubiU32 AGO3_g_a10_ulSphericalRadianceHandles[10];   /* données+0x1694d0 */
#endif /* R3_NATIVE */
