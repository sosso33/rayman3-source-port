/*
 * particules_v11.c — particules semées sur les faces : sprite interpolé entre deux points d'arête (vague 11, lot
 * particules ; le reste du module est dans fx.c). Globales : src/fx/globals.tsv.
 * EN: particules_v11.c — particles sown on faces: sprite interpolated between two edge points (wave 11,
 * particules batch; the rest of the module is in fx.c). Globals: src/fx/globals.tsv.
 */
#include "fx.h"
#include "../platform/r3_port.h"

extern MTH_tdxReal *J_g_a_xRandomTable;
extern MTH_tdxReal J_g_xSpriteJitter;
extern MTH_tdxReal J_g_xSpriteJitterZ;

#define J_C_ulRandomIndexMask 0x7FFu          /* 2 048 entrées (la table en a 2 052 : l'indice + 3 reste dedans)
                                               * EN: 2,048 entries (the table has 2,052: index + 3 stays inside) */
#define J_C_xRandomIndexScale 1024.0f
#define J_C_xRandomKeyWeight 1.5f
#define J_C_xRandomValueWeight 3.0f
#define J_C_xSpriteEndEpsilon 1.00000001e-07f /* sprite à une extrémité du segment (ucState = 1)
                                               * EN: sprite at an end of the segment (ucState = 1) */

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature (même code que GLI_fn_ulFloatToU32, src/gli)
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation (same code as GLI_fn_ulFloatToU32, src/gli) */
static ubiU32 J_fn_ulFloatToU32(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* Valeur absolue par sélection (fsel), comme l'original | EN: Absolute value by selection (fsel), like the original */
static MTH_tdxReal J_fn_xAbs(MTH_tdxReal x)
{
    return x >= 0.0f ? x : -x;
}

/* 0x126050 : sprite au point de valeur xValue entre les points A et B (interpolation linéaire des quatre
 * coordonnées et des quatre attributs), position décalée par la table aléatoire (indice tiré de la clé de A et de
 * xValue : même tirage d'une trame à l'autre) ; ucState = 1 si le point est à une extrémité.
 * J_ParticleSprite ne nomme pas encore les réels +0x0c..+0x1c (fx.h, lot effets) : les huit premiers réels du sprite
 * (position sur quatre réels puis quatre attributs, même disposition que J_InterpolPoint) sont pris à la suite.
 *
 * EN: sprite at the point of value xValue between points A and B (linear interpolation of the four coordinates
 * and the four attributes), position offset by the random table (index drawn from the key of A and from
 * xValue: same draw from one frame to the next); ucState = 1 if the point is at an end.
 * J_ParticleSprite does not yet name the floats +0x0c..+0x1c (fx.h, effects batch): the first eight floats
 * of the sprite (position on four floats then four attributes, same layout as J_InterpolPoint) are taken in
 * sequence. */
void J_GetParticleSpriteFromInterpolatedPoints(J_ParticleSprite *p_stSprite, J_InterpolPoint *p_stA,
                                               J_InterpolPoint *p_stB, float xValue)
{
    MTH_tdxReal *p_xOut = &p_stSprite->stPosition.xX;  /* a4_xPoint puis a4_xAttrib, comme J_InterpolPoint
                                                        * EN: a4_xPoint then a4_xAttrib, like J_InterpolPoint */
    MTH_tdxReal xRange = p_stB->xValue - p_stA->xValue;
    MTH_tdxReal xT, xOneMinusT;
    ubiU32 ulIndex, i;

    if (xRange == 0.0f)
        xT = 1.0f;
    else
        xT = (xValue - p_stA->xValue) / xRange;
    xOneMinusT = 1.0f - xT;
    ulIndex = J_fn_ulFloatToU32(J_C_xRandomIndexScale
                                * R3_FMA(J_C_xRandomKeyWeight, p_stA->xKey, J_C_xRandomValueWeight * xValue))
              & J_C_ulRandomIndexMask;
    if (J_fn_xAbs(xOneMinusT) < J_C_xSpriteEndEpsilon || J_fn_xAbs(xT) < J_C_xSpriteEndEpsilon)
        p_stSprite->ucState = 1;
    else
        p_stSprite->ucState = 0;
    for (i = 0; i < 4; i++) {
        MTH_tdxReal xRandom = J_g_a_xRandomTable[ulIndex + i];
        MTH_tdxReal xScale = i == 2 ? J_g_xSpriteJitterZ : J_g_xSpriteJitter;

        p_xOut[i] = R3_FMA(xRandom, xScale, R3_FMA(xOneMinusT, p_stA->a4_xPoint[i], xT * p_stB->a4_xPoint[i]));
        p_xOut[4 + i] = R3_FMA(xOneMinusT, p_stA->a4_xAttrib[i], xT * p_stB->a4_xAttrib[i]);
    }
}
