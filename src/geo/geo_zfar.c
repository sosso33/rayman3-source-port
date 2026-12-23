/*
 * geo_zfar.c — module GEO : plan lointain et zone de transparence qui le précède.
 * Globales : src/platform/r3_globals.tsv.
 * EN: geo_zfar.c — GEO module: far plane and transparency zone preceding it.
 * Globals: src/platform/r3_globals.tsv.
 */
#include "geo.h"

extern MTH_tdxReal GEO_g_xZFarTransparencyZone;
extern MTH_tdxReal GEO_g_xZFarTransparencyInvZone;
extern MTH_tdxReal GEO_g_xZFarTransparencyLevel;
extern MTH_tdxReal GEO_g_xZFar;

/* 0xe6e90 : remet le niveau à 1. L'original ne renvoie rien (f1 inchangé) malgré son nom.
 * EN: resets the level to 1. The original returns nothing (f1 unchanged) despite its name. */
void GEO_xReinitZFarTransparencyLevel(void)
{
    GEO_g_xZFarTransparencyLevel = 1.0f;
}

/* 0xe6ee0 */
MTH_tdxReal GEO_xGetZFarTransparencyLevel(void)
{
    return GEO_g_xZFarTransparencyLevel;
}

/* 0xe6f20 : l'inverse n'est mis à jour que si la zone n'est pas nulle
 * EN: the inverse is only updated if the zone is nonzero */
void GEO_vSetZFarTransparencyZone(MTH_tdxReal xZone)
{
    GEO_g_xZFarTransparencyZone = xZone;
    if (xZone == 0.0f)
        return;
    GEO_g_xZFarTransparencyInvZone = 1.0f / xZone;
}

/* 0xe6f80 */
MTH_tdxReal GEO_xGetZFarTransparencyZone(void)
{
    return GEO_g_xZFarTransparencyZone;
}

/* 0xe6fc0 */
void GEO_vSetZFar(MTH_tdxReal xZFar)
{
    GEO_g_xZFar = xZFar;
}

/* 0xe6ff0 */
MTH_tdxReal GEO_xGetZFar(void)
{
    return GEO_g_xZFar;
}
