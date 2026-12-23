/*
 * lum.c — module LUM (lumières ponctuelles des particules AGO, supposé) : extinction de la plus proche.
 * Globales : src/lum/globals.tsv (celles d'AGO : src/ago/globals.tsv).
 * EN: lum.c — LUM module (point lights of the AGO particles, assumed): switching off the closest one.
 * Globals: src/lum/globals.tsv (AGO's: src/ago/globals.tsv).
 */
#include "../platform/r3_base.h"
#include "../mth/mth.h"

#define LUM_C_lMaxLights 150                     /* aussi l'index rendu quand aucune lumière n'est active
                                                  * EN: also the index returned when no light is active */
#define LUM_C_xNoDistance 1000000000.0f          /* distance (au carré) de départ de la recherche
                                                  * EN: starting (squared) distance of the search */

/* Lumière : position (16 octets, la quatrième composante n'est pas lue)
 * EN: Light: position (16 bytes, the fourth component is not read) */
typedef struct LUM_tdstLightPosition {
    MTH3D_tdstVector stPosition;                 /* +0x00 */
    MTH_tdxReal xUnused;                         /* +0x0c */
} LUM_tdstLightPosition;

extern ubiU32 AGO_g_ulNbLights;              /* nombre de lumières | EN: number of lights */
extern ubiU32 AGO_g_ulNbActiveLights;              /* nombre de lumières actives | EN: number of active lights */
extern MTH_tdxReal AGO_g_xLightOffSqrDistance;          /* distance (au carré) d'extinction
                                                  * EN: (squared) switch-off distance */
extern ubiS8 LUM_g_a_cLightActive[];
extern LUM_tdstLightPosition LUM_g_a_stLightPositions[];

/* 0xada0 : éteint la lumière active la plus proche du point si elle est à moins de la distance d'extinction
 * (au carré) ; rend le nombre de lumières actives
 * EN: switches off the active light closest to the point if it is within the switch-off distance
 * (squared); returns the number of active lights */
ubiU32 LUM_TestPosition(MTH_tdxReal *p_xPoint)
{
    MTH_tdxReal xMinDist = LUM_C_xNoDistance;
    ubiU32 ulNearest = LUM_C_lMaxLights;
    ubiU32 i;

    for (i = 0; i < AGO_g_ulNbLights; i++) {
        MTH3D_tdstVector *p_stPos = &LUM_g_a_stLightPositions[i].stPosition;
        MTH_tdxReal xDY, xDX, xDZ, xDist;

        if (LUM_g_a_cLightActive[i] == 0)
            continue;
        xDY = p_stPos->xY - p_xPoint[1];
        xDX = p_stPos->xX - p_xPoint[0];
        xDZ = p_stPos->xZ - p_xPoint[2];
        xDist = R3_FMA(xDZ, xDZ, R3_FMA(xDX, xDX, xDY * xDY));
        if (xDist < xMinDist) {
            xMinDist = xDist;
            ulNearest = i;
        }
    }
    if (!(xMinDist > AGO_g_xLightOffSqrDistance)) {
        LUM_g_a_cLightActive[ulNearest] = 0;
        AGO_g_ulNbActiveLights--;
    }
    return AGO_g_ulNbActiveLights;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiS8 LUM_g_a_cLightActive[150];   /* données+0x21608 */
LUM_tdstLightPosition LUM_g_a_stLightPositions[150];   /* données+0x216a0 */
#endif /* R3_NATIVE */
