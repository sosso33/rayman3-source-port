/*
 * ago2_v11.c — AGO2, vague 11 (lot effets) : neige autour de la caméra, murs de feu, champ de force, tempête
 * d'aura, tourbillon de champ de force. Types et globales : src/ago/ago.h, src/ago/globals.tsv.
 * Les aides statiques de ago2.c (tirage au hasard, recherche d'un type) sont recopiées ici (fichier séparé).
 *
 * EN: ago2_v11.c — AGO2, wave 11 (effects batch): snow around the camera, fire walls, force field, aura
 * storm, force field whirl. Types and globals: src/ago/ago.h, src/ago/globals.tsv.
 * The static helpers of ago2.c (random draw, search for a type) are copied here (separate file).
 */
#include "ago.h"
#include "../platform/r3_port.h"

extern ubiU32 AGO2_g_ulNbParts;
extern AGO2_Part_ AGO2_g_a_stParts[];
extern GLD_tdstViewportAttributes *AGO2_g_p_stCurrentViewport;
extern AGO_V4D AGO2_g_stCameraDirection;
extern AGO_V4D AGO2_g_stCameraPosition;
extern MTH_tdxReal AGO_g_xFrameParam;
extern MTH_tdxReal GLI_g_xCurrentTime;

ubiU32 AGO2_MEM_Alloc(ubiU32 ulSize);
void GLI_vSetGlobalAlpha(float xAlpha);
ubiU8 GLI_vDrawWorldSpriteWithUVs(float *p_xPosition, void *p_vMaterial, float xSizeX, float xSizeY, float xU1,
                                 float xV1, float xU2, float xV2, GLD_tdstViewportAttributes *p_stVpt,
                                 ubiU32 ulFlags);

#define AGO2_C_xRandMax 32767.0f              /* RAND_MAX de la bibliothèque C | EN: RAND_MAX of the C library */
#define AGO2_C_xMaxFrameLength 0.0333333351f  /* durée de trame bornée à 1/30 s | EN: frame duration capped at 1/30 s */

/* Base + amplitude × hasard | EN: Base + amplitude × random */
static MTH_tdxReal AGO2_fn_xRandomIn(MTH_tdxReal xBase, MTH_tdxReal xRange)
{
    MTH_tdxReal xRandom = (MTH_tdxReal)rand();

    return xBase + xRange * xRandom / AGO2_C_xRandMax;
}

/* Une particule de ce type existe-t-elle déjà ? | EN: Does a particle of this type already exist? */
static ACP_tdxBool AGO2_fn_bTypeExists(ubiU32 ulType)
{
    ubiU32 ulNb = AGO2_g_ulNbParts;
    ubiU32 i;

    for (i = 0; i < ulNb && ulType != AGO2_g_a_stParts[i].ulType; i++)
        ;
    return i != ulNb;
}

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature.
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation. */
static ubiU32 AGO2_fn_ulFloatToU32(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* ==== Neige autour de la caméra ==========================================================================
 * EN: ==== Snow around the camera ============================================================================= */

#define AGO2_C_ulMaxSnowFlakes 200
#define AGO2_C_xSnowGravity 3.5f
#define AGO2_C_xSnowZLimitBelowCamera 20.0f   /* hauteur sous la caméra où les flocons sont relancés
                                               * EN: height below the camera where flakes are relaunched */
#define AGO2_C_xSnowSpawnHeight 15.0f         /* flocons créés 15 au-dessus du point visé
                                               * EN: flakes created 15 above the aimed point */
#define AGO2_C_xSnowSize 0.15f
#define AGO2_C_xSnowLife 150.0f
#define AGO2_C_xSnowDistBase 10.0f            /* flocons semés de 10 à 100 devant la caméra
                                               * EN: flakes seeded from 10 to 100 in front of the camera */
#define AGO2_C_xSnowDistRange 90.0f
#define AGO2_C_xSnowWeightBase 0.2f           /* poids : 0 ou 1 (0,2 + hasard, tronqué)
                                               * EN: weight: 0 or 1 (0.2 + random, truncated) */
#define AGO2_C_xSnowParam2cBase (-10.0f)      /* second entier tiré : 0 à 10 (supposé : phase du flottement)
                                               * EN: second integer drawn: 0 to 10 (assumed: phase of the fluttering) */
#define AGO2_C_xSnowParam2cRange 20.0f
#define AGO2_C_xSnowSpeedXYBase (-6.0f)
#define AGO2_C_xSnowSpeedXYRange 12.0f
#define AGO2_C_xSnowSpeedZBase (-15.0f)
#define AGO2_C_xSnowSpeedZRange 13.0f
#define AGO2_C_xSnowMinDot 0.8f               /* flocon relancé hors de ce cône de vision
                                               * EN: flake relaunched if outside this cone of vision */
#define AGO2_C_ulSnowFlakeDead 1u

/* Flocon (48 octets, comme une goutte de pluie) | EN: Flake (48 bytes, like a raindrop) */
typedef struct AGO2_tdstSnowFlake {
    MTH3D_tdstVector stPosition;              /* +0x00 */
    ubiU32 ulUnknown0c;
    MTH3D_tdstVector stSpeed;                 /* +0x10 */
    ubiU32 ulUnknown1c;
    MTH_tdxReal xLife;                        /* +0x20 */
    ubiU32 ulFlags;                           /* +0x24 bit 0 : mort | EN: +0x24 bit 0: dead */
    ubiU32 ulWeight;                          /* +0x28 facteur de la gravité (0 ou 1)
                                               * EN: +0x28 gravity factor (0 or 1) */
    ubiU32 ulUnknown2c;                       /* +0x2c entier tiré de 0 à 10 (rôle inconnu)
                                               * EN: +0x2c integer drawn from 0 to 10 (role unknown) */
} AGO2_tdstSnowFlake;
R3_CHECK_OFFSET(AGO2_tdstSnowFlake, ulWeight, 0x28);

/* Poids et second entier d'un flocon, tirés au hasard | EN: Weight and second integer of a flake, drawn at random */
static void AGO2_fn_vSnowRandomParams(AGO2_tdstSnowFlake *p_stFlake)
{
    p_stFlake->ulWeight = AGO2_fn_ulFloatToU32(AGO2_C_xSnowWeightBase + (MTH_tdxReal)rand() / AGO2_C_xRandMax);
    p_stFlake->ulUnknown2c = AGO2_fn_ulFloatToU32(AGO2_fn_xRandomIn(AGO2_C_xSnowParam2cBase,
                                                                    AGO2_C_xSnowParam2cRange));
}

/* Vitesse d'un flocon, tirée au hasard | EN: Velocity of a flake, drawn at random */
static void AGO2_fn_vSnowRandomSpeed(AGO2_tdstSnowFlake *p_stFlake)
{
    p_stFlake->stSpeed.xX = AGO2_fn_xRandomIn(AGO2_C_xSnowSpeedXYBase, AGO2_C_xSnowSpeedXYRange);
    p_stFlake->stSpeed.xY = AGO2_fn_xRandomIn(AGO2_C_xSnowSpeedXYBase, AGO2_C_xSnowSpeedXYRange);
    p_stFlake->stSpeed.xZ = AGO2_fn_xRandomIn(AGO2_C_xSnowSpeedZBase, AGO2_C_xSnowSpeedZRange);
}

/* 0x1e9b0 : flocons qui tombent (gravité × poids du flocon) ; celui qui passe sous xLowerZLimit (caméra − 20) ou
 * sort du cône de vision est relancé devant la caméra, de 10 à 100
 * EN: falling flakes (gravity × flake weight); one that goes below xLowerZLimit (camera − 20) or
 * leaves the cone of vision is relaunched in front of the camera, from 10 to 100 */
void AGO2_ProcessSnowParticleGroupWithSpeedAndGravityAndKillWithLowerZLimit(AGO2_Part_ *p_stPart)
{
    AGO2_tdstSnowFlake *p_stFlake;
    MTH_tdxReal xFrame, xFall;
    ubiS32 lNb;

    if (p_stPart->ulMemHandle == 0) {
        p_stPart->lNbParticles = 0;
        p_stPart->ulFlags |= AGO2_C_ulFlagDead;
        return;
    }
    p_stFlake = (AGO2_tdstSnowFlake *)AGO2_MEM_GetPointerFromHandle(p_stPart->ulMemHandle);
    if (p_stFlake == NULL) {
        printf("AGO2MEM DECONNE UN MAX !!!\n");
        return;
    }
    xFrame = (AGO_g_xFrameParam > AGO2_C_xMaxFrameLength) ? AGO2_C_xMaxFrameLength : AGO_g_xFrameParam;
    p_stPart->xLowerZLimit = AGO2_g_stCameraPosition.xZ - AGO2_C_xSnowZLimitBelowCamera;
    xFall = AGO2_C_xSnowGravity * xFrame;
    for (lNb = p_stPart->lNbParticles; lNb != 0; lNb--, p_stFlake++) {
        MTH_tdxReal xPX, xPY, xPZ, xDX, xDY, xDZ, xInv, xSpeedZ;

        if (p_stFlake->ulFlags & AGO2_C_ulSnowFlakeDead)
            continue;
        /* fnmsubs : -(chute × poids - vitesse) | EN: fnmsubs: -(fall × weight - velocity) */
        xSpeedZ = -R3_FMS(xFall, (MTH_tdxReal)p_stFlake->ulWeight, p_stFlake->stSpeed.xZ);
        p_stFlake->stSpeed.xZ = xSpeedZ;
        xPX = R3_FMA(p_stFlake->stSpeed.xX, xFrame, p_stFlake->stPosition.xX);
        p_stFlake->stPosition.xX = xPX;
        xPY = R3_FMA(p_stFlake->stSpeed.xY, xFrame, p_stFlake->stPosition.xY);
        p_stFlake->stPosition.xY = xPY;
        xPZ = R3_FMA(xSpeedZ, xFrame, p_stFlake->stPosition.xZ);
        p_stFlake->stPosition.xZ = xPZ;
        xDX = xPX - AGO2_g_stCameraPosition.xX;
        xDY = xPY - AGO2_g_stCameraPosition.xY;
        xDZ = xPZ - AGO2_g_stCameraPosition.xZ;
        xInv = 1.0f / (MTH_tdxReal)sqrt(xDZ * xDZ + (xDX * xDX + xDY * xDY));
        xDX = xDX * xInv;
        xDY = xDY * xInv;
        xDZ = xDZ * xInv;
        if (!(p_stFlake->stPosition.xZ < p_stPart->xLowerZLimit)) {
            MTH_tdxReal xDot = R3_FMA(xDZ, AGO2_g_stCameraDirection.xZ,
                                      R3_FMA(xDX, AGO2_g_stCameraDirection.xX, xDY * AGO2_g_stCameraDirection.xY));

            if (!(xDot < AGO2_C_xSnowMinDot))
                continue;
        }
        {
            MTH_tdxReal xDist = AGO2_fn_xRandomIn(AGO2_C_xSnowDistBase, AGO2_C_xSnowDistRange);
            MTH_tdxReal xJX = AGO2_fn_xRandomIn(-xDist, xDist + xDist);
            MTH_tdxReal xJY = AGO2_fn_xRandomIn(-xDist, xDist + xDist);
            MTH_tdxReal xJZ = AGO2_fn_xRandomIn(-xDist, xDist + xDist);

            AGO2_fn_vSnowRandomParams(p_stFlake);
            p_stFlake->stPosition.xX = xJX + R3_FMA(xDist, AGO2_g_stCameraDirection.xX, AGO2_g_stCameraPosition.xX);
            p_stFlake->stPosition.xY = xJY + R3_FMA(xDist, AGO2_g_stCameraDirection.xY, AGO2_g_stCameraPosition.xY);
            p_stFlake->stPosition.xZ = xJZ + R3_FMA(xDist, AGO2_g_stCameraDirection.xZ, AGO2_g_stCameraPosition.xZ);
            p_stFlake->xLife = AGO2_C_xSnowLife;
            AGO2_fn_vSnowRandomSpeed(p_stFlake);
        }
    }
}

/* 0x1ee60 : neige autour de la caméra (une seule à la fois, 200 flocons au plus). V1 : position de la caméra,
 * V2 : direction de visée ; flocons semés devant elle de 10 à 100, 15 plus haut.
 * EN: snow around the camera (only one at a time, 200 flakes at most). V1: camera position,
 * V2: aiming direction; flakes seeded in front of it from 10 to 100, 15 higher. */
ubiU32 AGO2_CreateSerialCameraParticleSnow(AGO2_M_CREATE_PARAMS)
{
    AGO2_tdstSnowFlake *p_stFlake;
    ubiU32 ulNb = (ulParam > AGO2_C_ulMaxSnowFlakes) ? AGO2_C_ulMaxSnowFlakes : ulParam;
    ubiU32 i;

    AGO2_g_stCameraPosition = *p_stV1;
    AGO2_g_stCameraDirection = *p_stV2;
    if (AGO2_fn_bTypeExists(ulType))
        return 0;
    p_stPart->lNbParticles = (ubiS32)ulNb;
    p_stPart->ulMemHandle = AGO2_MEM_Alloc(ulNb * sizeof(AGO2_tdstSnowFlake));
    if (p_stPart->ulMemHandle == 0) {
        p_stPart->lNbParticles = 0;
        p_stPart->ulFlags |= AGO2_C_ulFlagDead;
        return 0;
    }
    p_stFlake = (AGO2_tdstSnowFlake *)AGO2_MEM_GetPointerFromHandle(p_stPart->ulMemHandle);
    if (p_stFlake == NULL) {
        printf("AGO2MEM DECONNE UN MAX !!!\n");
        return 0;
    }
    p_stPart->xLowerZLimit = AGO2_g_stCameraPosition.xZ - AGO2_C_xSnowZLimitBelowCamera;
    p_stPart->xFadeSpeed = 0.0f;
    p_stPart->xSizeX = AGO2_C_xSnowSize;
    p_stPart->xSizeY = AGO2_C_xSnowSize;
    p_stPart->xShrinkSpeed = 0.0f;
    for (i = 0; i < ulNb; i++, p_stFlake++) {
        MTH_tdxReal xDist = AGO2_fn_xRandomIn(AGO2_C_xSnowDistBase, AGO2_C_xSnowDistRange);
        MTH_tdxReal xJX = AGO2_fn_xRandomIn(-xDist, xDist + xDist);
        MTH_tdxReal xJY = AGO2_fn_xRandomIn(-xDist, xDist + xDist);

        AGO2_fn_vSnowRandomParams(p_stFlake);
        p_stFlake->stPosition.xX = xJX + R3_FMA(xDist, p_stV2->xX, p_stV1->xX);
        p_stFlake->stPosition.xY = xJY + R3_FMA(xDist, p_stV2->xY, p_stV1->xY);
        p_stFlake->stPosition.xZ = AGO2_C_xSnowSpawnHeight + R3_FMA(xDist, p_stV2->xZ, p_stV1->xZ);
        p_stFlake->xLife = AGO2_C_xSnowLife;
        AGO2_fn_vSnowRandomSpeed(p_stFlake);
        p_stFlake->ulFlags = 0;
    }
    return 1;
}

/* ==== Murs de feu ========================================================================================
 * EN: ==== Fire walls ========================================================================================= */

#define AGO2_C_xFireWallHalfLength 10.0f      /* le mur s'étend de 10 de part et d'autre de la position
                                               * EN: the wall extends 10 on either side of the position */
#define AGO2_C_lFireWallNbFrames 16           /* planche de 4 × 4 images | EN: sheet of 4 × 4 frames */
#define AGO2_C_lFireWallFramesPerRow 4
#define AGO2_C_xFireWallCell 0.25f            /* côté d'une image de la planche (UV)
                                               * EN: side of one frame of the sheet (UV) */
#define AGO2_C_xFireWallAlphaBase 127.0f      /* mur 1 : transparence tirée de 127 à 255
                                               * EN: wall 1: transparency drawn from 127 to 255 */
#define AGO2_C_xFireWallAlphaRange 128.0f

typedef struct AGO2_tdstFireWallSettings {
    ubiS32 lNbSprites;                        /* sprites le long du mur | EN: sprites along the wall */
    MTH_tdxReal xStepScale;                   /* pas entre deux sprites, en fraction de la longueur (20)
                                               * EN: step between two sprites, as a fraction of the length (20) */
    MTH_tdxReal xHeight;                      /* hauteur des sprites au-dessus de la position
                                               * EN: sprite height above the position */
    MTH_tdxReal xTimeScale;                   /* vitesse de l'animation (cycles par seconde)
                                               * EN: animation speed (cycles per second) */
    MTH_tdxReal xSizeX, xSizeY;
    ACP_tdxBool bRandomAlpha;                 /* transparence tirée au hasard (sinon xAlpha)
                                               * EN: transparency drawn at random (otherwise xAlpha) */
    MTH_tdxReal xAlpha;
} AGO2_tdstFireWallSettings;

/* Côtés du mur, calculés puis ignorés par l'original (restes) : (0, 0, 1) ∧ direction, puis les normes de
 * (0, 0, 1) + côté et (0, 0, 1) − côté (deux appels de sqrt sans usage)
 * EN: Sides of the wall, computed then ignored by the original (leftovers): (0, 0, 1) ∧ direction, then the norms of
 * (0, 0, 1) + side and (0, 0, 1) − side (two unused sqrt calls) */
static void AGO2_fn_vUnusedWallSides(MTH_tdxReal xDX, MTH_tdxReal xDY, MTH_tdxReal xDZ)
{
    MTH_tdxReal xSideX = -R3_FMS(1.0f, xDY, 0.0f * xDZ);      /* fnmsubs */
    MTH_tdxReal xSideY = R3_FMS(1.0f, xDX, 0.0f * xDZ);
    MTH_tdxReal xSideZ = R3_FMS(0.0f, xDY, 0.0f * xDX);
    MTH_tdxReal xAX = 0.0f + xSideX, xAY = 0.0f + xSideY, xAZ = 1.0f + xSideZ;
    MTH_tdxReal xBX = 0.0f - xSideX, xBY = 0.0f - xSideY;

    (void)sqrt(xAZ * xAZ + (xAX * xAX + xAY * xAY));
    (void)sqrt(xAZ * xAZ + (xBX * xBX + xBY * xBY));
}

/* Sprites animés (planche 4 × 4) alignés de position − 10 × direction à position + 10 × direction (direction :
 * vers stEnd), image décalée d'un sprite à l'autre ; la particule meurt après un affichage
 * EN: Animated sprites (4 × 4 sheet) aligned from position − 10 × direction to position + 10 × direction (direction:
 * toward stEnd), frame shifted from one sprite to the next; the particle dies after one display */
static void AGO2_fn_vDisplayFireWall(AGO2_Part_ *p_stPart, const AGO2_tdstFireWallSettings *p_stSet)
{
    MTH_tdxReal xDX, xDY, xDZ, xInv;
    MTH_tdxReal xStartX, xStartY, xStartZ, xStepX, xStepY, xStepZ, xTime;
    MTH_tdxReal a3_xPoint[3];
    ubiS32 lFrame, i;

    xDX = p_stPart->stEnd.xX - p_stPart->stPosition.xX;
    xDY = p_stPart->stEnd.xY - p_stPart->stPosition.xY;
    xDZ = p_stPart->stEnd.xZ - p_stPart->stPosition.xZ;
    xInv = 1.0f / (MTH_tdxReal)sqrt(xDZ * xDZ + (xDX * xDX + xDY * xDY));
    xDZ = xDZ * xInv;
    xDX = xDX * xInv;
    xDY = xDY * xInv;
    AGO2_fn_vUnusedWallSides(xDX, xDY, xDZ);

    xDZ = xDZ * AGO2_C_xFireWallHalfLength;
    xDX = xDX * AGO2_C_xFireWallHalfLength;
    xDY = xDY * AGO2_C_xFireWallHalfLength;
    xStartZ = p_stPart->stPosition.xZ - xDZ;
    xStartX = p_stPart->stPosition.xX - xDX;
    xStartY = p_stPart->stPosition.xY - xDY;
    xStepZ = ((p_stPart->stPosition.xZ + xDZ) - xStartZ) * p_stSet->xStepScale;
    xStepX = ((p_stPart->stPosition.xX + xDX) - xStartX) * p_stSet->xStepScale;
    xStepY = ((p_stPart->stPosition.xY + xDY) - xStartY) * p_stSet->xStepScale;
    a3_xPoint[0] = R3_FMA(xStepX, 0.0f, xStartX);
    a3_xPoint[2] = p_stSet->xHeight + R3_FMA(xStepZ, 0.0f, xStartZ);
    a3_xPoint[1] = R3_FMA(xStepY, 0.0f, xStartY);

    /* image de départ : partie fractionnaire de (heure - ulSpriteFlags) × vitesse, sur 16 images
     * EN: starting frame: fractional part of (time - ulSpriteFlags) × speed, over 16 frames */
    xTime = (GLI_g_xCurrentTime - (MTH_tdxReal)p_stPart->ulSpriteFlags) * p_stSet->xTimeScale;
    xTime = xTime - (MTH_tdxReal)R3_FloatToS32(xTime);
    lFrame = R3_FloatToS32((MTH_tdxReal)AGO2_C_lFireWallNbFrames * xTime);

    for (i = 0; i < p_stSet->lNbSprites; i++) {
        ubiS32 lRow = lFrame >> 2;            /* décalage arithmétique : ligne et colonne restent dans 0..3
                                               * EN: arithmetic shift: row and column stay in 0..3 */
        MTH_tdxReal xV = (MTH_tdxReal)lRow * AGO2_C_xFireWallCell;
        MTH_tdxReal xU = (MTH_tdxReal)(lFrame - (lRow << 2)) * AGO2_C_xFireWallCell;

        if (p_stSet->bRandomAlpha)
            GLI_vSetGlobalAlpha(AGO2_fn_xRandomIn(AGO2_C_xFireWallAlphaBase, AGO2_C_xFireWallAlphaRange));
        else
            GLI_vSetGlobalAlpha(p_stSet->xAlpha);
        GLI_vDrawWorldSpriteWithUVs(a3_xPoint, p_stPart->p_stMaterial, p_stSet->xSizeX, p_stSet->xSizeY, xU, xV,
                                    AGO2_C_xFireWallCell + xU, AGO2_C_xFireWallCell + xV,
                                    AGO2_g_p_stCurrentViewport, p_stPart->ulSpriteFlags);
        lFrame += i + 10;
        while (lFrame >= AGO2_C_lFireWallNbFrames)
            lFrame -= AGO2_C_lFireWallNbFrames;
        a3_xPoint[1] = a3_xPoint[1] + xStepY;
        a3_xPoint[2] = a3_xPoint[2] + xStepZ;
        a3_xPoint[0] = a3_xPoint[0] + xStepX;
    }
    p_stPart->ulFlags |= AGO2_C_ulFlagDead;
}

/* 0x1c150 : mur de feu : 10 sprites de 1 × 2, transparence au hasard, 0,83 cycle par seconde
 * EN: fire wall: 10 sprites of 1 × 2, random transparency, 0.83 cycles per second */
void AGO2_DisplayFireWall(AGO2_Part_ *p_stPart)
{
    static const AGO2_tdstFireWallSettings stSettings = { 10, 0.1f, 1.0f, 0.8333333134651184f, 1.0f, 2.0f, 1, 0.0f };

    AGO2_fn_vDisplayFireWall(p_stPart, &stSettings);
}

/* 0x1be50 : second mur de feu : 30 sprites de 3 × 3, opaques (255), 1,33 cycle par seconde
 * EN: second fire wall: 30 sprites of 3 × 3, opaque (255), 1.33 cycles per second */
void AGO2_DisplayFireWall2(AGO2_Part_ *p_stPart)
{
    static const AGO2_tdstFireWallSettings stSettings = { 30, AGO2_C_xMaxFrameLength, 2.0f, 1.3333333730697632f,
                                                          3.0f, 3.0f, 0,
                                                          255.0f };

    AGO2_fn_vDisplayFireWall(p_stPart, &stSettings);
}

/* ==== Champ de force =====================================================================================
 * EN: ==== Force field ======================================================================================== */

/* Éclat d'un champ de force (116 octets) : même disposition que AGO2_tdstBalloon de ago2.c (définie dans ce .c, non
 * partagée)
 * EN: Shard of a force field (116 bytes): same layout as AGO2_tdstBalloon of ago2.c (defined in this .c, not
 * shared) */
typedef struct AGO2_tdstFFQuad {
    MTH3D_tdstVector stCenter;                /* +0x00 */
    MTH3D_tdstVector a4_stCorner[4];          /* +0x0c coins du quadrilatère | EN: +0x0c quadrilateral corners */
    MTH3D_tdstVector stAngularSpeed;          /* +0x3c */
    MTH3D_tdstVector stSpeed;                 /* +0x48 (pas écrit à la création)
                                               * EN: +0x48 (not written at creation) */
    MTH_tdxReal a4_xUV[4];                    /* +0x54 U1, V1, U2, V2 */
    MTH_tdxReal xAlpha;                       /* +0x64 */
    MTH_tdxReal xFadeSpeed;                   /* +0x68 */
    ubiU32 bDisplayed;                        /* +0x6c */
    MTH_tdxReal xSpin;                        /* +0x70 vitesse de rotation autour de Z
                                               * EN: +0x70 rotation speed around Z */
} AGO2_tdstFFQuad;
R3_CHECK_OFFSET(AGO2_tdstFFQuad, a4_xUV, 0x54);
R3_CHECK_OFFSET(AGO2_tdstFFQuad, xSpin, 0x70);

#define AGO2_C_xFFRingStepFactor 0.02f        /* pas entre deux anneaux : 0,02 × (25 − nombre par anneau)
                                               * EN: step between two rings: 0.02 × (25 − number per ring) */
#define AGO2_C_xFFRingStepBase 25.0f
#define AGO2_C_xFFMinRingStep 0.1f
#define AGO2_C_xFFFirstZ (-0.9f)              /* anneaux de la sphère unité de z = −0,9 à z < 0,8
                                               * EN: rings of the unit sphere from z = −0.9 to z < 0.8 */
#define AGO2_C_xFFLastZ 0.8f
#define AGO2_C_xTwoPi 6.28318548f
#define AGO2_C_xFFAngularSpeedBase (-30.0f)   /* vitesses de rotation tirées de −30 à 30
                                               * EN: rotation speeds drawn from −30 to 30 */
#define AGO2_C_xFFAngularSpeedRange 60.0f

/* 0x19930 : sphère de rayon xParam1 autour de la position, en anneaux horizontaux de V2.z éclats (quadrilatères
 * entre deux anneaux, UV d'après l'angle et la hauteur), au plus ulParam éclats ; transparence xParam2, extinction
 * xParam3, rotation xParam4 ; vitesses de rotation tirées au hasard
 * EN: sphere of radius xParam1 around the position, in horizontal rings of V2.z shards (quadrilaterals
 * between two rings, UVs from the angle and height), at most ulParam shards; transparency xParam2, fade-out
 * xParam3, rotation xParam4; rotation speeds drawn at random */
ubiU32 AGO2_CreateForceField(AGO2_M_CREATE_PARAMS)
{
    AGO2_tdstFFQuad *p_stQuad;
    MTH_tdxReal xNbPerRing, xRingStep, xAngleStep, xZ;
    ubiU32 ulNbCreated = 0;

    p_stPart->lNbParticles = (ubiS32)ulParam;
    p_stPart->ulMemHandle = AGO2_MEM_Alloc(ulParam * sizeof(AGO2_tdstFFQuad));
    if (p_stPart->ulMemHandle == 0) {
        p_stPart->lNbParticles = 0;
        p_stPart->ulFlags |= AGO2_C_ulFlagDead;
        return 0;
    }
    p_stQuad = (AGO2_tdstFFQuad *)AGO2_MEM_GetPointerFromHandle(p_stPart->ulMemHandle);
    if (p_stQuad == NULL) {
        printf("AGO2MEM DECONNE UN MAX !!!\n");
        return 0;
    }
    xNbPerRing = p_stV2->xZ;
    xRingStep = AGO2_C_xFFRingStepFactor * (AGO2_C_xFFRingStepBase - xNbPerRing);
    if (xRingStep < AGO2_C_xFFMinRingStep)
        xRingStep = AGO2_C_xFFMinRingStep;
    xAngleStep = AGO2_C_xTwoPi / xNbPerRing;

    for (xZ = AGO2_C_xFFFirstZ; xZ < AGO2_C_xFFLastZ; xZ = xZ + xRingStep) {
        MTH_tdxReal xZ2 = xZ + xRingStep;
        MTH_tdxReal xR1 = (MTH_tdxReal)sqrt(-R3_FMS(xZ, xZ, 1.0f));       /* rayon de l'anneau : √(1 − z²)
                                                                           * EN: ring radius: √(1 − z²) */
        MTH_tdxReal xR2 = (MTH_tdxReal)sqrt(-R3_FMS(xZ2, xZ2, 1.0f));
        MTH_tdxReal xHeight1 = xZ * xParam1, xHeight2 = xZ2 * xParam1;
        MTH_tdxReal xV1 = 0.5f * (1.0f + xZ), xV2 = 0.5f * (1.0f + xZ2);
        MTH_tdxReal xAngle = 0.0f;
        ubiU32 j;

        for (j = 0; (MTH_tdxReal)j < xNbPerRing; j++, xAngle = xAngle + xAngleStep) {
            MTH_tdxReal xCos1, xSin1, xCos2, xSin2, xAngle2;

            if (ulNbCreated >= (ubiU32)p_stPart->lNbParticles)
                continue;
            xCos1 = (MTH_tdxReal)cos(xAngle);
            xSin1 = (MTH_tdxReal)sin(xAngle);
            xAngle2 = xAngle + xAngleStep;
            xCos2 = (MTH_tdxReal)cos(xAngle2);
            xSin2 = (MTH_tdxReal)sin(xAngle2);

            p_stQuad->a4_stCorner[0].xX = R3_FMA(xParam1, xCos1 * xR1, p_stPart->stPosition.xX);
            p_stQuad->a4_stCorner[0].xY = R3_FMA(xParam1, xSin1 * xR1, p_stPart->stPosition.xY);
            p_stQuad->a4_stCorner[0].xZ = p_stPart->stPosition.xZ + xHeight1;
            p_stQuad->a4_stCorner[1].xX = R3_FMA(xParam1, xCos2 * xR1, p_stPart->stPosition.xX);
            p_stQuad->a4_stCorner[1].xY = R3_FMA(xParam1, xSin2 * xR1, p_stPart->stPosition.xY);
            p_stQuad->a4_stCorner[1].xZ = p_stPart->stPosition.xZ + xHeight1;
            p_stQuad->a4_stCorner[2].xX = R3_FMA(xParam1, xCos2 * xR2, p_stPart->stPosition.xX);
            p_stQuad->a4_stCorner[2].xY = R3_FMA(xParam1, xSin2 * xR2, p_stPart->stPosition.xY);
            p_stQuad->a4_stCorner[2].xZ = p_stPart->stPosition.xZ + xHeight2;
            p_stQuad->a4_stCorner[3].xX = R3_FMA(xParam1, xCos1 * xR2, p_stPart->stPosition.xX);
            p_stQuad->a4_stCorner[3].xY = R3_FMA(xParam1, xSin1 * xR2, p_stPart->stPosition.xY);
            p_stQuad->a4_stCorner[3].xZ = p_stPart->stPosition.xZ + xHeight2;
            /* centre : milieu des coins 0 et 1 en X, Y ; des coins 0 et 2 en Z
             * EN: center: middle of corners 0 and 1 in X, Y; of corners 0 and 2 in Z */
            p_stQuad->stCenter.xX = 0.5f * (p_stQuad->a4_stCorner[0].xX + p_stQuad->a4_stCorner[1].xX);
            p_stQuad->stCenter.xY = 0.5f * (p_stQuad->a4_stCorner[0].xY + p_stQuad->a4_stCorner[1].xY);
            p_stQuad->stCenter.xZ = 0.5f * (p_stQuad->a4_stCorner[0].xZ + p_stQuad->a4_stCorner[2].xZ);
            p_stQuad->a4_xUV[0] = 0.5f * (1.0f + xCos1);
            p_stQuad->a4_xUV[1] = xV1;
            p_stQuad->a4_xUV[2] = 0.5f * (1.0f + xCos2);
            p_stQuad->a4_xUV[3] = xV2;
            p_stQuad->stAngularSpeed.xX = AGO2_fn_xRandomIn(AGO2_C_xFFAngularSpeedBase, AGO2_C_xFFAngularSpeedRange);
            p_stQuad->stAngularSpeed.xY = AGO2_fn_xRandomIn(AGO2_C_xFFAngularSpeedBase, AGO2_C_xFFAngularSpeedRange);
            p_stQuad->stAngularSpeed.xZ = AGO2_fn_xRandomIn(AGO2_C_xFFAngularSpeedBase, AGO2_C_xFFAngularSpeedRange);
            p_stQuad->xAlpha = xParam2;
            p_stQuad->xFadeSpeed = xParam3;
            p_stQuad->bDisplayed = 0;
            p_stQuad->xSpin = xParam4;
            ulNbCreated++;
            p_stQuad++;
        }
    }
    p_stPart->lNbParticles = (ubiS32)ulNbCreated;
    return 1;
}

/* ==== Tourbillon du champ de force =======================================================================
 * EN: ==== Force field whirl ================================================================================== */

void GLI_vDrawWorldQuad(GLD_tdstViewportAttributes *p_stVpt, float *p_fA, float *p_fB, float *p_fC, float *p_fD,
                        void *p_vMaterial);

#define AGO2_C_lWhirlNbTurns 5                /* 5 tours de 12 quadrilatères par spirale
                                               * EN: 5 turns of 12 quadrilaterals per spiral */
#define AGO2_C_lWhirlStepsPerTurn 12
#define AGO2_C_xWhirlAngleStep 0.52359879f    /* π / 6 */
#define AGO2_C_xWhirlRadiusScale 0.25f
#define AGO2_C_xWhirlAlpha 255.0f

typedef struct AGO2_tdstWhirlSettings {
    MTH_tdxReal xAngleSpeed;                  /* angle de départ = vitesse × heure
                                               * EN: starting angle = speed × time */
    ACP_tdxBool bReverse;                     /* … × (− heure) | EN: … × (− time) */
    ACP_tdxBool bSinOnX;                      /* sinus sur X et cosinus sur Y (sinon l'inverse)
                                               * EN: sine on X and cosine on Y (otherwise the reverse) */
    MTH_tdxReal xZStep;                       /* montée par quadrilatère | EN: rise per quadrilateral */
    MTH_tdxReal xHeight;                      /* hauteur d'un quadrilatère | EN: height of a quadrilateral */
    MTH_tdxReal xAlphaStep;                   /* la transparence décroît de 255 à 0
                                               * EN: transparency decreases from 255 to 0 */
    MTH_tdxReal xScaleStep;                   /* la spirale s'élargit (facteur parti de 1)
                                               * EN: the spiral widens (factor starting from 1) */
} AGO2_tdstWhirlSettings;

/* Spirale de 60 quadrilatères verticaux autour de la position, de rayon stEnd.y / 4
 * EN: Spiral of 60 vertical quadrilaterals around the position, of radius stEnd.y / 4 */
static void AGO2_fn_vDisplayWhirlSpiral(AGO2_Part_ *p_stPart, const AGO2_tdstWhirlSettings *p_stSet)
{
    MTH_tdxReal xAngle, xZ = 0.0f, xAlpha = AGO2_C_xWhirlAlpha, xScale = 1.0f, xCos, xSin;
    MTH3D_tdstVector stA, stB, stC, stD;
    ubiS32 lTurn, lStep;

    xAngle = p_stSet->bReverse ? p_stSet->xAngleSpeed * -GLI_g_xCurrentTime
                               : p_stSet->xAngleSpeed * GLI_g_xCurrentTime;
    for (lTurn = 0; (MTH_tdxReal)lTurn < (MTH_tdxReal)AGO2_C_lWhirlNbTurns; lTurn++) {
        /* multiplication par xScale = 1 exacte : la première spirale de l'original ne l'a pas
         * EN: multiplication by xScale = 1 exactly: the original's first spiral does not have it */
        xCos = xScale * (AGO2_C_xWhirlRadiusScale * (MTH_tdxReal)cos(xAngle));
        xSin = xScale * (AGO2_C_xWhirlRadiusScale * (MTH_tdxReal)sin(xAngle));
        for (lStep = 0; (MTH_tdxReal)lStep < (MTH_tdxReal)AGO2_C_lWhirlStepsPerTurn; lStep++) {
            MTH_tdxReal xRadius = p_stPart->stEnd.xY;

            stA.xX = R3_FMA(xRadius, p_stSet->bSinOnX ? xSin : xCos, p_stPart->stPosition.xX);
            xAngle = xAngle + AGO2_C_xWhirlAngleStep;
            stA.xY = R3_FMA(xRadius, p_stSet->bSinOnX ? xCos : xSin, p_stPart->stPosition.xY);
            stB.xZ = p_stPart->stPosition.xZ + xZ;
            stB.xX = stA.xX;
            stB.xY = stA.xY;
            stA.xZ = p_stSet->xHeight + stB.xZ;

            xCos = xScale * (AGO2_C_xWhirlRadiusScale * (MTH_tdxReal)cos(xAngle));
            xSin = xScale * (AGO2_C_xWhirlRadiusScale * (MTH_tdxReal)sin(xAngle));
            xZ = xZ + p_stSet->xZStep;
            xScale = xScale + p_stSet->xScaleStep;
            xRadius = p_stPart->stEnd.xY;
            stC.xX = R3_FMA(xRadius, p_stSet->bSinOnX ? xSin : xCos, p_stPart->stPosition.xX);
            stC.xY = R3_FMA(xRadius, p_stSet->bSinOnX ? xCos : xSin, p_stPart->stPosition.xY);
            stD.xZ = p_stPart->stPosition.xZ + xZ;
            stD.xX = stC.xX;
            stD.xY = stC.xY;
            stC.xZ = p_stSet->xHeight + stD.xZ;

            GLI_vSetGlobalAlpha(xAlpha);
            xAlpha = xAlpha - p_stSet->xAlphaStep;
            if (!(xAlpha > 0.0f))
                xAlpha = 0.0f;
            GLI_vDrawWorldQuad(AGO2_g_p_stCurrentViewport, &stC.xX, &stA.xX, &stB.xX, &stD.xX,
                               p_stPart->p_stMaterial);
        }
    }
}

/* 0x1b2b0 : tourbillon du champ de force : stEnd.x divisé par 2 à chaque affichage, puis trois spirales de
 * quadrilatères qui montent en s'effaçant (la première tourne en sens inverse) ; la particule meurt ensuite
 * EN: force field whirl: stEnd.x divided by 2 at each display, then three spirals of
 * quadrilaterals rising while fading (the first rotates in the opposite direction); the particle then dies */
void AGO2_DisplayFFWhirl(AGO2_Part_ *p_stPart)
{
    static const AGO2_tdstWhirlSettings a3_stSpirals[3] = {
        { 30.75f, 1, 0, 0.2f, 3.3f, 5.0f, 0.0f },
        { 12.55f, 0, 1, 0.15f, 3.2f, 4.5f, 0.013f },
        { 20.55f, 0, 1, 0.175f, 3.2f, 4.0f, 0.01f },
    };
    ubiU32 i;

    p_stPart->stEnd.xX = p_stPart->stEnd.xX * 0.5f;
    for (i = 0; i < 3; i++)
        AGO2_fn_vDisplayWhirlSpiral(p_stPart, &a3_stSpirals[i]);
    p_stPart->ulFlags |= AGO2_C_ulFlagDead;
}

/* ==== Tempête d'aura =====================================================================================
 * EN: ==== Aura storm ========================================================================================= */

void GLI_vDrawWorldTwoTrianglesWithUVs(GLD_tdstViewportAttributes *p_stVpt, float *p_fA1, float *p_fB1,
                                       float *p_fC1, float xU1, float xV1, float xU2, float xV2, float *p_fA2,
                                       float *p_fB2, float *p_fC2, float xU3, float xV3, float xU4, float xV4,
                                       void *p_vMaterial);

extern MTH_tdxReal AGO2_g_a_xCosTable[];

#define AGO2_C_ulCosTableMask 511u            /* table des cosinus : 512 pas sur un tour
                                               * EN: cosine table: 512 steps per turn */
#define AGO2_C_lCosQuarterTurn 128            /* cos(θ + π/2) */
#define AGO2_C_xAngleToCosIndex 81.4873276f   /* 512 / 2π */
#define AGO2_C_xAuraTwoPi 6.283f              /* 2π arrondi à 6,283 dans l'original
                                               * EN: 2π rounded to 6.283 in the original */
#define AGO2_C_ulAuraNbBlades 50
#define AGO2_C_xAuraTimeScale 0.1f
#define AGO2_C_xAuraRadiusScale 0.577350259f  /* 1/√3 */
#define AGO2_C_xAuraWobble 0.02f
#define AGO2_C_xAuraLength 10.0f
#define AGO2_C_xAuraAlphaScale 128.0f

/* Cosinus de la table pour un indice quelconque (modulo 512) | EN: Table cosine for any index (modulo 512) */
static MTH_tdxReal AGO2_fn_xCosIndex(ubiS32 lIndex)
{
    return AGO2_g_a_xCosTable[(ubiU32)lIndex & AGO2_C_ulCosTableMask];
}

/* Partie fractionnaire. La partie entière (tronquée, signée) est reconvertie comme un entier NON signé (sic : une
 * valeur négative donne une « partie entière » proche de 2^32 ; voulu sans doute : x − (float)(int)x).
 * EN: Fractional part. The integer part (truncated, signed) is converted back as an UNSIGNED integer (sic: a
 * negative value gives an "integer part" close to 2^32; probably intended: x − (float)(int)x). */
static MTH_tdxReal AGO2_fn_xAuraFrac(MTH_tdxReal x)
{
    return x - (MTH_tdxReal)(ubiU32)R3_FloatToS32(x);
}

/* Indice de cosinus de la fraction de tour x | EN: Cosine index of the turn fraction x */
static ubiS32 AGO2_fn_lAuraAngleIndex(MTH_tdxReal x)
{
    return R3_FloatToS32(AGO2_C_xAngleToCosIndex * (AGO2_fn_xAuraFrac(x) * AGO2_C_xAuraTwoPi));
}

/* Direction d'une lame (deux angles par leurs cosinus ; sinus = −cos(θ + π/2)), multipliée par xScale
 * EN: Direction of a blade (two angles by their cosines; sine = −cos(θ + π/2)), multiplied by xScale */
static void AGO2_fn_vAuraDirection(MTH3D_tdstVector *p_stDir, ubiS32 lAngle1, ubiS32 lAngle2, MTH_tdxReal xScale)
{
    MTH_tdxReal xC1 = AGO2_fn_xCosIndex(lAngle1), xQ1 = AGO2_fn_xCosIndex(lAngle1 + AGO2_C_lCosQuarterTurn);
    MTH_tdxReal xC2 = AGO2_fn_xCosIndex(lAngle2), xQ2 = AGO2_fn_xCosIndex(lAngle2 + AGO2_C_lCosQuarterTurn);

    p_stDir->xX = xScale * R3_FMA(xC1, xQ2, R3_FMA(xC1, xC2, xQ1));
    p_stDir->xY = xScale * -R3_FMS(xQ1, xQ2, R3_FMA(-xQ1, xC2, xC1));     /* fnmsubs */
    p_stDir->xZ = xScale * (-xQ2 + xC2);
}

/* 0x18e40 : tempête d'aura : 50 lames autour de la position, chacune deux triangles entre la position et deux
 * directions qui tournent (angles tirés de l'heure et de l'indice de la lame, avec un léger tremblement), longues
 * de 10 × xScale / √3 ; transparence pulsée. Si xScale2 n'est pas nul, les lames restent au-dessus de la position
 * (Z en valeur absolue).
 * EN: aura storm: 50 blades around the position, each two triangles between the position and two
 * rotating directions (angles drawn from the time and blade index, with a slight jitter), of length
 * 10 × xScale / √3; pulsing transparency. If xScale2 is non-zero, the blades stay above the position
 * (Z in absolute value). */
void AGO2_DisplayAuraStorm(AGO2_Part_ *p_stPart)
{
    MTH_tdxReal xT = AGO2_C_xAuraTimeScale * GLI_g_xCurrentTime;
    MTH_tdxReal xScale = AGO2_C_xAuraRadiusScale * p_stPart->xScale;
    ACP_tdxBool bUpward = !(0.0f == p_stPart->xScale2);
    MTH_tdxReal xU0 = 0.9f * xT, xV0 = 0.811120f * xT, xAlpha0 = 0.811f * xT;
    MTH_tdxReal xPosX = p_stPart->stPosition.xX, xPosY = p_stPart->stPosition.xY, xPosZ = p_stPart->stPosition.xZ;
    MTH_tdxReal xI = 0.0f;
    ubiU32 i;

    for (i = 0; i < AGO2_C_ulAuraNbBlades; i++, xI = xI + 1.0f) {
        MTH3D_tdstVector stA, stB, stP0, stP1, stP2, stP3;
        MTH_tdxReal xU, xV, xU2, xV2, xBladeI, xAlpha;
        ubiS32 lWobble;

        lWobble = R3_FloatToS32(AGO2_C_xAngleToCosIndex * (xT + xI));
        xV = R3_FMA(0.2321f, xI, xV0);
        xBladeI = 0.1354f * xI;
        xU = xU0 + xBladeI;
        xU2 = R3_FMA(AGO2_C_xAuraWobble, AGO2_fn_xCosIndex(lWobble), xU);
        xV2 = R3_FMA(AGO2_C_xAuraWobble, AGO2_fn_xCosIndex(lWobble + AGO2_C_lCosQuarterTurn), xV);
        AGO2_fn_vAuraDirection(&stA, AGO2_fn_lAuraAngleIndex(xU), AGO2_fn_lAuraAngleIndex(xV), xScale);
        AGO2_fn_vAuraDirection(&stB, AGO2_fn_lAuraAngleIndex(xU2), AGO2_fn_lAuraAngleIndex(xV2), xScale);
        if (bUpward) {
            stA.xZ = __builtin_fabsf(stA.xZ);
            stB.xZ = __builtin_fabsf(stB.xZ);
        }
        /* P0, P1 : extrémités des lames ; P3 : leur milieu ; P2 : milieu des directions non allongées
         * EN: P0, P1: blade ends; P3: their midpoint; P2: midpoint of the non-lengthened directions */
        stP0.xX = R3_FMA(AGO2_C_xAuraLength, stA.xX, xPosX);
        stP0.xY = R3_FMA(AGO2_C_xAuraLength, stA.xY, xPosY);
        stP0.xZ = R3_FMA(AGO2_C_xAuraLength, stA.xZ, xPosZ);
        stP1.xX = R3_FMA(AGO2_C_xAuraLength, stB.xX, xPosX);
        stP1.xY = R3_FMA(AGO2_C_xAuraLength, stB.xY, xPosY);
        stP1.xZ = R3_FMA(AGO2_C_xAuraLength, stB.xZ, xPosZ);
        stP2.xX = 0.5f * ((xPosX + stA.xX) + (xPosX + stB.xX));
        stP2.xY = 0.5f * ((xPosY + stA.xY) + (xPosY + stB.xY));
        stP2.xZ = 0.5f * ((xPosZ + stA.xZ) + (xPosZ + stB.xZ));
        stP3.xX = 0.5f * (stP0.xX + stP1.xX);
        stP3.xY = 0.5f * (stP0.xY + stP1.xY);
        stP3.xZ = 0.5f * (stP0.xZ + stP1.xZ);

        xAlpha = xAlpha0 + AGO2_fn_xCosIndex(R3_FloatToS32(AGO2_C_xAngleToCosIndex * xBladeI));
        GLI_vSetGlobalAlpha(AGO2_fn_xAuraFrac(xAlpha) * AGO2_C_xAuraAlphaScale);
        GLI_vDrawWorldTwoTrianglesWithUVs(AGO2_g_p_stCurrentViewport, &stP0.xX, &stP3.xX, &stP2.xX, 0.0f, 1.0f, 0.5f,
                                          0.0f, &stP3.xX, &stP1.xX, &stP2.xX, 0.5f, 1.0f, 1.0f, 0.0f,
                                          p_stPart->p_stMaterial);
    }
}
