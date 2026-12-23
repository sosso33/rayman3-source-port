/*
 * ago3_meth_b_v22.c — AGO3, vague 22 (lot b) : méthodes Process / Display / DesInit des effets de tirs et de
 * projectiles (boules de feu, étincelles, fumées, rayon). Appelées par la table des méthodes de chaque classe
 * (AGO3_vProcessAll, AGO3_vDisplayAll, destruction des objets ; src/ago/ago2.c). Les Init sont dans
 * ago3_init_a_v13.c et ago_v12.c (AGO3_vAddPart).
 *
 * Les vues des objets ci-dessous reprennent celles des Init (disposition de la version Mac, 32 bits) et nomment
 * en plus les champs lus par ces méthodes.
 *
 * EN: ago3_meth_b_v22.c — AGO3, wave 22 (batch b): Process / Display / DesInit methods of shot and projectile
 * effects (fireballs, sparks, smoke, beam). Called through each class's method table
 * (AGO3_vProcessAll, AGO3_vDisplayAll, object destruction; src/ago/ago2.c). The Inits are in
 * ago3_init_a_v13.c and ago_v12.c (AGO3_vAddPart).
 *
 * The object views below take up those of the Inits (Mac version layout, 32 bits) and additionally
 * name the fields read by these methods.
 */
#include "ago.h"
#include "../platform/r3_port.h"

extern MTH_tdxReal GLI_g_xCurrentTime;
extern MTH_tdxReal AGO_g_xFrameParam;
extern MTH_tdxReal *AGO3_g_p_xCosTable;
extern MTH_tdxReal AGO3_g_xFireBallRiseSpeed;

/* ---- fonctions d'autres modules (src/gli, src/ago/ago2.c) ----
 * EN: ---- functions of other modules (src/gli, src/ago/ago2.c) ---- */
void GLI_vSetGlobalAlpha(float fAlpha);
ubiU8 GLI_vDrawWorldSpriteWithUVs(float *p_fPoint, void *p_vMaterial, float fSizeX, float fSizeY, float xU0,
                                  float xV0, float xU1, float xV1, GLD_tdstViewportAttributes *p_stVpt,
                                  ubiU32 ulParam);
ubiU8 GLI_vDrawWorldSpriteWithUVsOrientedOpt(MTH3D_tdstVector *p_stPoint, void *p_vMaterial, float fSizeX,
                                             float fSizeY, float xU0, float xV0, float xU1, float xV1,
                                             GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulParam, float xAngle);
void GLI_vDrawWorldSemiLookatSpriteWithUVs(float *p_xP1, float *p_xP2, void *p_vMaterial, float xSizeX,
                                           GLD_tdstViewportAttributes *p_stVpt, float xU1, float xV1, float xU2,
                                           float xV2);
void AGO2_MEM_FreeFromHandle(ubiU32 ulHandle);

/* Réels de la table code+0x296304 | EN: Floats of the table code+0x296304 */
#define AGO3_C_xAlphaMax 255.0f
#define AGO3_C_ulSpriteFlags 1
#define AGO3_C_xCosTableScale 81.4873275756836f /* 512 / 2π : radians -> indice de AGO3_g_p_xCosTable
                                                 * EN: 512 / 2π: radians -> index of AGO3_g_p_xCosTable */
#define AGO3_C_ulCosTableMask 511u
#define AGO3_C_lCosQuarterTurn 128            /* cos(θ + π/2) = -sin θ */

/* ==== Boules de feu (AGO3_GrowingUVAnimatedFireBall, AGO3_GrowingUVAnimatedFireBallMoving) ================
 * EN: ==== Fireballs (AGO3_GrowingUVAnimatedFireBall, AGO3_GrowingUVAnimatedFireBallMoving) =================== */

/* La texture est une planche de 4 × 4 images, parcourue en xLifeTime ; image n : U = 0,25 × (n mod 4),
 * V = 1 - 0,25 × (n / 4)
 * EN: The texture is a sheet of 4 × 4 frames, traversed in xLifeTime; frame n: U = 0.25 × (n mod 4),
 * V = 1 - 0.25 × (n / 4) */
#define AGO3_C_xFireBallNbFrames 16.0f
#define AGO3_C_xFireBallFrameStep 0.25f
#define AGO3_C_xFireBallFrameStepV -0.25f
#define AGO3_C_ulFireBallColumnMask 3u
#define AGO3_C_lFireBallColumnShift 2
#define AGO3_C_xFireBallMovingAlpha 50.0f
#define AGO3_C_xFireBallMovingSpeedScale 8.0f
#define AGO3_C_xFireBallMovingGrowth 0.699999988079071f /* 0,7 : croissance de la taille par seconde
                                                         * EN: 0.7: size growth per second */

typedef struct AGO3_tdstGrowingFireBall {   /* vue commune des deux classes (68 octets pour la seconde)
                                             * EN: common view of the two classes (68 bytes for the second) */
    AGO3_tdstObject stPart;                   /* +0x00 */
    MTH_tdxReal xSize;                        /* +0x20 0,5 à 2 au hasard (taille du sprite)
                                               * EN: +0x20 0.5 to 2 at random (sprite size) */
    MTH_tdxReal xU;                           /* +0x24 coordonnées de texture de l'image courante
                                               * EN: +0x24 texture coordinates of the current frame */
    MTH_tdxReal xV;                           /* +0x28 */
    MTH_tdxReal xLifeTime;                    /* +0x2c 0,5 à 1 au hasard (durée de vie)
                                               * EN: +0x2c 0.5 to 1 at random (lifetime) */
    MTH_tdxReal xRotationSpeed;               /* +0x30 -5 à 5 au hasard (radians par seconde, supposé)
                                               * EN: +0x30 -5 to 5 at random (radians per second, assumed) */
    MTH3D_tdstVector stSpeed;                 /* +0x34 p_stPos2 (classe « Moving » seulement)
                                               * EN: +0x34 p_stPos2 ("Moving" class only) */
    ubiU32 ulUnknown40;                       /* +0x40 */
} AGO3_tdstGrowingFireBall;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
R3_CHECK_OFFSET(AGO3_tdstGrowingFireBall, stSpeed, 0x34);
_Static_assert(sizeof(AGO3_tdstGrowingFireBall) == 68, "AGO3_tdstGrowingFireBall");
#endif

/* Image courante de la planche pour l'âge xAge (fctiwz, puis entiers convertis en réels simples)
 * EN: Current frame of the sheet for age xAge (fctiwz, then integers converted to single floats) */
static void AGO3_fn_vFireBallSetFrame(AGO3_tdstGrowingFireBall *p_stThis, MTH_tdxReal xAge)
{
    ubiS32 lFrame = R3_FloatToS32(xAge * (AGO3_C_xFireBallNbFrames / p_stThis->xLifeTime));

    p_stThis->xU = AGO3_C_xFireBallFrameStep * (MTH_tdxReal)(lFrame & AGO3_C_ulFireBallColumnMask);
    p_stThis->xV = R3_FMA(AGO3_C_xFireBallFrameStepV, (MTH_tdxReal)(lFrame >> AGO3_C_lFireBallColumnShift), 1.0f);
}

/* 0x30450 Display__20AGO3_GrowingFireBallFP27GLD_tdstViewportAttributes_ : sprite opaque tournant (angle =
 * heure courante × vitesse de rotation), texture entière (les coordonnées xU, xV calculées par Process ne sont
 * pas lues)
 * EN: Display__20AGO3_GrowingFireBallFP27GLD_tdstViewportAttributes_: rotating opaque sprite (angle =
 * current time × rotation speed), whole texture (the coordinates xU, xV computed by Process are
 * not read) */
void AGO3_GrowingFireBall_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstGrowingFireBall *p_stThis = (AGO3_tdstGrowingFireBall *)p_vThis;

    GLI_vSetGlobalAlpha(AGO3_C_xAlphaMax);
    GLI_vDrawWorldSpriteWithUVsOrientedOpt(&p_stThis->stPart.stPosition, p_stThis->stPart.p_stMaterial,
                                           p_stThis->xSize, p_stThis->xSize, 0.0f, 0.0f, 1.0f, 1.0f, p_stVpt,
                                           AGO3_C_ulSpriteFlags, GLI_g_xCurrentTime * p_stThis->xRotationSpeed);
}

/* 0x307b0 Process__30AGO3_GrowingUVAnimatedFireBallFv : meurt au bout de xLifeTime, sinon choisit l'image de
 * la planche selon l'âge
 * EN: Process__30AGO3_GrowingUVAnimatedFireBallFv: dies after xLifeTime, otherwise chooses the sheet
 * frame according to age */
void AGO3_GrowingUVAnimatedFireBall_vProcess(void *p_vThis)
{
    AGO3_tdstGrowingFireBall *p_stThis = (AGO3_tdstGrowingFireBall *)p_vThis;
    MTH_tdxReal xAge = GLI_g_xCurrentTime - p_stThis->stPart.xBirthTime;

    if (!(xAge < p_stThis->xLifeTime)) {
        p_stThis->stPart.bDead = 1;
        return;
    }
    AGO3_fn_vFireBallSetFrame(p_stThis, xAge);
}

/* 0x30530 Display__36AGO3_GrowingUVAnimatedFireBallMovingFP27GLD_tdstViewportAttributes_ : sprite tournant
 * semi-transparent, image courante de la planche
 * EN: Display__36AGO3_GrowingUVAnimatedFireBallMovingFP27GLD_tdstViewportAttributes_: rotating semi-transparent
 * sprite, current frame of the sheet */
void AGO3_GrowingUVAnimatedFireBallMoving_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstGrowingFireBall *p_stThis = (AGO3_tdstGrowingFireBall *)p_vThis;

    GLI_vSetGlobalAlpha(AGO3_C_xFireBallMovingAlpha);
    GLI_vDrawWorldSpriteWithUVsOrientedOpt(&p_stThis->stPart.stPosition, p_stThis->stPart.p_stMaterial,
                                           p_stThis->xSize, p_stThis->xSize, p_stThis->xU, p_stThis->xV,
                                           AGO3_C_xFireBallFrameStep + p_stThis->xU,
                                           AGO3_C_xFireBallFrameStepV + p_stThis->xV, p_stVpt,
                                           AGO3_C_ulSpriteFlags, GLI_g_xCurrentTime * p_stThis->xRotationSpeed);
}

/* 0x30630 Process__36AGO3_GrowingUVAnimatedFireBallMovingFv : comme la boule fixe, puis avance de
 * 8 × stSpeed par seconde, monte de AGO3_g_xFireBallRiseSpeed × âge et grossit de 0,7 par seconde
 * EN: Process__36AGO3_GrowingUVAnimatedFireBallMovingFv: like the fixed ball, then advances by
 * 8 × stSpeed per second, rises by AGO3_g_xFireBallRiseSpeed × age and grows by 0.7 per second */
void AGO3_GrowingUVAnimatedFireBallMoving_vProcess(void *p_vThis)
{
    AGO3_tdstGrowingFireBall *p_stThis = (AGO3_tdstGrowingFireBall *)p_vThis;
    MTH_tdxReal xAge = GLI_g_xCurrentTime - p_stThis->stPart.xBirthTime;
    MTH_tdxReal xScale;

    if (!(xAge < p_stThis->xLifeTime)) {
        p_stThis->stPart.bDead = 1;
        return;
    }
    AGO3_fn_vFireBallSetFrame(p_stThis, xAge);

    xScale = AGO3_C_xFireBallMovingSpeedScale * AGO_g_xFrameParam;
    p_stThis->stPart.stPosition.xX = p_stThis->stPart.stPosition.xX + p_stThis->stSpeed.xX * xScale;
    p_stThis->stPart.stPosition.xY = p_stThis->stPart.stPosition.xY + p_stThis->stSpeed.xY * xScale;
    p_stThis->stPart.stPosition.xZ = p_stThis->stPart.stPosition.xZ + p_stThis->stSpeed.xZ * xScale;
    /* sic : la montée est proportionnelle à l'âge, pas à la durée de la trame (accélération)
     * EN: sic: the rise is proportional to age, not to frame duration (acceleration) */
    p_stThis->stPart.stPosition.xZ = R3_FMA(AGO3_g_xFireBallRiseSpeed,
                                            GLI_g_xCurrentTime - p_stThis->stPart.xBirthTime,
                                            p_stThis->stPart.stPosition.xZ);
    p_stThis->xSize = R3_FMA(AGO3_C_xFireBallMovingGrowth, AGO_g_xFrameParam, p_stThis->xSize);
}

/* ==== AGO3_SimpleSparks ===================================================================================== */

#define AGO3_C_xSparksGravity 9.8100004196167f
#define AGO3_C_xSparksAlphaFade 255.0f         /* alpha perdu par seconde | EN: alpha lost per second */
#define AGO3_C_xSparksShrink 0.5f              /* taille perdue par seconde | EN: size lost per second */
#define AGO3_C_xSparksMinSize 0.009999999776482582f

typedef struct AGO3_tdstSpark {
    MTH4D_tdstVector stPosition;              /* +0x00 (W = 1) */
    MTH4D_tdstVector stSpeed;                 /* +0x10 (W = 0) */
} AGO3_tdstSpark;

typedef struct AGO3_tdstSimpleSparks {
    AGO3_tdstObject stPart;                   /* +0x00 */
    ubiU32 ulSparksHandle;                    /* +0x20 poignée AGO2_MEM du tableau d'étincelles
                                               * EN: +0x20 AGO2_MEM handle of the spark array */
    MTH_tdxReal xAlpha;                       /* +0x24 255 à la création | EN: +0x24 255 at creation */
    ubiU32 ulNbSparks;                        /* +0x28 */
    MTH_tdxReal xSize;                        /* +0x2c 0,2 à la création | EN: +0x2c 0.2 at creation */
} AGO3_tdstSimpleSparks;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(AGO3_tdstSimpleSparks) == 48, "AGO3_tdstSimpleSparks");
#endif

/* 0x30a60 Display__17AGO3_SimpleSparksFP27GLD_tdstViewportAttributes_ : un sprite par étincelle
 * EN: Display__17AGO3_SimpleSparksFP27GLD_tdstViewportAttributes_: one sprite per spark */
void AGO3_SimpleSparks_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstSimpleSparks *p_stThis = (AGO3_tdstSimpleSparks *)p_vThis;
    AGO3_tdstSpark *p_stSparks;
    ubiU32 i;

    if (p_stThis->ulSparksHandle == 0)
        return;
    p_stSparks = (AGO3_tdstSpark *)AGO2_MEM_GetPointerFromHandle(p_stThis->ulSparksHandle);
    GLI_vSetGlobalAlpha(p_stThis->xAlpha);
    for (i = 0; i < p_stThis->ulNbSparks; i++)
        GLI_vDrawWorldSprite(&p_stSparks[i].stPosition.xX, p_stThis->stPart.p_stMaterial, p_stThis->xSize,
                             p_stThis->xSize, p_stVpt, AGO3_C_ulSpriteFlags);
}

/* 0x30b40 Process__17AGO3_SimpleSparksFv : les étincelles avancent et tombent (gravité 9,81) ; l'ensemble
 * s'éteint en une seconde (puis meurt) et rapetisse jusqu'à 0,01. Rien sans tableau d'étincelles.
 * EN: Process__17AGO3_SimpleSparksFv: sparks advance and fall (gravity 9.81); the whole
 * fades out in one second (then dies) and shrinks down to 0.01. Nothing without a spark array. */
void AGO3_SimpleSparks_vProcess(void *p_vThis)
{
    AGO3_tdstSimpleSparks *p_stThis = (AGO3_tdstSimpleSparks *)p_vThis;
    AGO3_tdstSpark *p_stSpark;
    MTH_tdxReal xFrame;
    ubiU32 i;

    if (p_stThis->ulSparksHandle == 0)
        return;
    p_stSpark = (AGO3_tdstSpark *)AGO2_MEM_GetPointerFromHandle(p_stThis->ulSparksHandle);
    for (i = 0; i < p_stThis->ulNbSparks; i++, p_stSpark++) {
        xFrame = AGO_g_xFrameParam;
        p_stSpark->stPosition.xX = p_stSpark->stPosition.xX + p_stSpark->stSpeed.xX * xFrame;
        p_stSpark->stPosition.xY = p_stSpark->stPosition.xY + p_stSpark->stSpeed.xY * xFrame;
        p_stSpark->stPosition.xZ = p_stSpark->stPosition.xZ + p_stSpark->stSpeed.xZ * xFrame;
        p_stSpark->stSpeed.xZ = -R3_FMS(AGO3_C_xSparksGravity, AGO_g_xFrameParam, p_stSpark->stSpeed.xZ);
    }
    p_stThis->xAlpha = -R3_FMS(AGO3_C_xSparksAlphaFade, AGO_g_xFrameParam, p_stThis->xAlpha);
    if (!(p_stThis->xAlpha > 0.0f)) {
        p_stThis->xAlpha = 0.0f;
        p_stThis->stPart.bDead = 1;
    }
    p_stThis->xSize = -R3_FMS(AGO3_C_xSparksShrink, AGO_g_xFrameParam, p_stThis->xSize);
    if (!(p_stThis->xSize > AGO3_C_xSparksMinSize))
        p_stThis->xSize = AGO3_C_xSparksMinSize;
}

/* 0x30cc0 DesInit__17AGO3_SimpleSparksFv : libère le tableau d'étincelles
 * EN: DesInit__17AGO3_SimpleSparksFv: frees the spark array */
void AGO3_SimpleSparks_vDesInit(void *p_vThis)
{
    AGO3_tdstSimpleSparks *p_stThis = (AGO3_tdstSimpleSparks *)p_vThis;

    if (p_stThis->ulSparksHandle != 0) {
        AGO2_MEM_FreeFromHandle(p_stThis->ulSparksHandle);
        p_stThis->ulSparksHandle = 0;
    }
}

/* ==== AGO3_Smoke ============================================================================================ */

#define AGO3_C_ulSmokeNbPuffs 8
#define AGO3_C_xSmokeAlphaFade 20.0f           /* alpha perdu par seconde | EN: alpha lost per second */
#define AGO3_C_xSmokeGrowth 0.4000000059604645f /* taille gagnée par seconde | EN: size gained per second */

typedef struct AGO3_tdstSmokePuff {           /* AGO3Smoke_InternalData_ (56 octets)
                                               * EN: AGO3Smoke_InternalData_ (56 bytes) */
    MTH4D_tdstVector stPosition;              /* +0x00 (W = 1) */
    MTH4D_tdstVector stSpeed;                 /* +0x10 (W = 0) */
    MTH_tdxReal xAlpha;                       /* +0x20 40 à la création ; bouffée éteinte à 0
                                               * EN: +0x20 40 at creation; puff out at 0 */
    MTH_tdxReal xRotationSpeed;               /* +0x24 -3 à 3 (radians par seconde, supposé)
                                               * EN: +0x24 -3 to 3 (radians per second, assumed) */
    MTH_tdxReal xAngle;                       /* +0x28 -6 à 6 */
    MTH_tdxReal xSize;                        /* +0x2c 0,75 à 1,5 */
    MTH_tdxReal xUnknown30;                   /* +0x30 25 à 40 : vitesse de xUnknown34
                                               * EN: +0x30 25 to 40: speed of xUnknown34 */
    MTH_tdxReal xUnknown34;                   /* +0x34 0 ; jamais relu ici | EN: +0x34 0; never reread here */
} AGO3_tdstSmokePuff;

typedef struct AGO3_tdstSmoke {
    AGO3_tdstObject stPart;                   /* +0x00 */
    AGO3_tdstSmokePuff a8_stPuffs[AGO3_C_ulSmokeNbPuffs]; /* +0x20 */
} AGO3_tdstSmoke;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(AGO3_tdstSmoke) == 480, "AGO3_tdstSmoke");
#endif

/* 0x2fbf0 Display__10AGO3_SmokeFP27GLD_tdstViewportAttributes_ : sprite tournant de chaque bouffée visible
 * (alpha plafonné à 255, texture retournée verticalement), puis alpha global remis à 255
 * EN: Display__10AGO3_SmokeFP27GLD_tdstViewportAttributes_: rotating sprite of each visible puff
 * (alpha capped at 255, texture flipped vertically), then global alpha reset to 255 */
void AGO3_Smoke_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstSmoke *p_stThis = (AGO3_tdstSmoke *)p_vThis;
    AGO3_tdstSmokePuff *p_stPuff;
    ubiU32 i;

    for (i = 0; i < AGO3_C_ulSmokeNbPuffs; i++) {
        p_stPuff = &p_stThis->a8_stPuffs[i];
        if (!(p_stPuff->xAlpha > 0.0f))
            continue;
        GLI_vSetGlobalAlpha(p_stPuff->xAlpha > AGO3_C_xAlphaMax ? AGO3_C_xAlphaMax : p_stPuff->xAlpha);
        GLI_vDrawWorldSpriteWithUVsOrientedOpt((MTH3D_tdstVector *)&p_stPuff->stPosition,
                                               p_stThis->stPart.p_stMaterial, p_stPuff->xSize, p_stPuff->xSize,
                                               0.0f, 1.0f, 1.0f, 0.0f, p_stVpt, AGO3_C_ulSpriteFlags,
                                               p_stPuff->xAngle);
    }
    GLI_vSetGlobalAlpha(AGO3_C_xAlphaMax);
}

/* 0x2fcf0 Process__10AGO3_SmokeFv : chaque bouffée visible avance, s'éteint (20 par seconde), tourne et
 * grossit ; l'objet meurt quand les 8 bouffées sont éteintes
 * EN: Process__10AGO3_SmokeFv: each visible puff advances, fades (20 per second), rotates and
 * grows; the object dies when all 8 puffs are out */
void AGO3_Smoke_vProcess(void *p_vThis)
{
    AGO3_tdstSmoke *p_stThis = (AGO3_tdstSmoke *)p_vThis;
    AGO3_tdstSmokePuff *p_stPuff;
    MTH_tdxReal xFrame = AGO_g_xFrameParam;   /* lu une fois avant la boucle | EN: read once before the loop */
    MTH_tdxReal xAlphaStep = AGO3_C_xSmokeAlphaFade * xFrame;
    MTH_tdxReal xSizeStep = AGO3_C_xSmokeGrowth * xFrame;
    ubiU32 ulNbOff = 0, i;

    for (i = 0; i < AGO3_C_ulSmokeNbPuffs; i++) {
        p_stPuff = &p_stThis->a8_stPuffs[i];
        if (!(p_stPuff->xAlpha > 0.0f)) {
            ulNbOff++;
            continue;
        }
        p_stPuff->stPosition.xX = p_stPuff->stPosition.xX + p_stPuff->stSpeed.xX * xFrame;
        p_stPuff->stPosition.xY = p_stPuff->stPosition.xY + p_stPuff->stSpeed.xY * xFrame;
        p_stPuff->stPosition.xZ = p_stPuff->stPosition.xZ + p_stPuff->stSpeed.xZ * xFrame;
        p_stPuff->xAlpha = p_stPuff->xAlpha - xAlphaStep;
        p_stPuff->xAngle = R3_FMA(xFrame, p_stPuff->xRotationSpeed, p_stPuff->xAngle);
        p_stPuff->xSize = p_stPuff->xSize + xSizeStep;
        p_stPuff->xUnknown34 = R3_FMA(p_stPuff->xUnknown30, xFrame, p_stPuff->xUnknown34);
    }
    if (ulNbOff == AGO3_C_ulSmokeNbPuffs)
        p_stThis->stPart.bDead = 1;
}

/* ==== AGO3_ShootSmoke ======================================================================================= */

#define AGO3_C_ulShootSmokeNbPuffs 14
#define AGO3_C_ulShootSmokeNbLowerPuffs 7      /* les 7 premières : moitié basse de la texture, les autres : haute
                                                * EN: the first 7: lower half of the texture, the others: upper */
#define AGO3_C_xShootSmokeGrowTime 0.30000001192092896f /* durée de l'ouverture de l'anneau
                                                         * EN: duration of the ring opening */
#define AGO3_C_xShootSmokeLifeTime 1.2999999523162842f
#define AGO3_C_xShootSmokeInvGrowTime 3.3333332538604736f /* 1 / 0,3 */
#define AGO3_C_xPi 3.1415927410125732f
#define AGO3_C_xShootSmokeSpread 0.3999999761581421f /* élargissement de l'anneau par seconde après l'ouverture
                                                      * EN: widening of the ring per second after opening */
#define AGO3_C_xShootSmokeAngleStep 0.4487989544868469f /* 2π / 14 */

typedef struct AGO3_tdstShootSmoke {
    AGO3_tdstObject stPart;                   /* +0x00 */
    ubiU8 aUnknown20[0x2c - 0x20];
    MTH_tdxReal xAge;                         /* +0x2c 0 à la création, augmenté de la durée de chaque trame
                                               * EN: +0x2c 0 at creation, increased by the duration of each frame */
    MTH3D_tdstVector stOrtho1;                /* +0x30 perpendiculaires à la direction du tir
                                               * EN: +0x30 perpendiculars to the shot direction */
    MTH3D_tdstVector stOrtho2;                /* +0x3c */
    MTH3D_tdstVector stAxisX;                 /* +0x48 repère : stOrtho1, direction, stOrtho2
                                               * EN: +0x48 basis: stOrtho1, direction, stOrtho2 */
    MTH3D_tdstVector stAxisY;                 /* +0x54 */
    MTH3D_tdstVector stAxisZ;                 /* +0x60 */
    MTH_tdxReal xAlpha;                       /* +0x6c 255, puis décroît après l'ouverture
                                               * EN: +0x6c 255, then decreases after opening */
    MTH_tdxReal xSize;                        /* +0x70 0,5, puis décroît après l'ouverture
                                               * EN: +0x70 0.5, then decreases after opening */
    MTH3D_tdstVector a14_stOffsets[AGO3_C_ulShootSmokeNbPuffs]; /* +0x74 décalage de chaque bouffée (repère local)
                                                                 * EN: +0x74 offset of each puff (local basis) */
    MTH_tdxReal a14_xSizeScale[AGO3_C_ulShootSmokeNbPuffs];     /* +0x11c 0,6 à 1,4 */
    MTH_tdxReal a14_xAlphaOffset[AGO3_C_ulShootSmokeNbPuffs];   /* +0x154 0 à 128, retranché de xAlpha
                                                                 * EN: +0x154 0 to 128, subtracted from xAlpha */
} AGO3_tdstShootSmoke;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
R3_CHECK_OFFSET(AGO3_tdstShootSmoke, a14_stOffsets, 0x74);
R3_CHECK_OFFSET(AGO3_tdstShootSmoke, a14_xAlphaOffset, 0x154);
_Static_assert(sizeof(AGO3_tdstShootSmoke) == 396, "AGO3_tdstShootSmoke");
#endif

/* 0x2e470 Display__15AGO3_ShootSmokeFP27GLD_tdstViewportAttributes_ : anneau de 14 bouffées autour de l'axe du
 * tir. Pendant 0,3 s le rayon suit sin(π/2 × âge / 0,3) ; ensuite il grandit de 0,4 par seconde, tandis que
 * l'alpha et la taille baissent linéairement (écrits ici, pas dans Process).
 * EN: Display__15AGO3_ShootSmokeFP27GLD_tdstViewportAttributes_: ring of 14 puffs around the shot axis.
 * During 0.3 s the radius follows sin(π/2 × age / 0.3); then it grows by 0.4 per second, while
 * alpha and size drop linearly (written here, not in Process). */
void AGO3_ShootSmoke_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstShootSmoke *p_stThis = (AGO3_tdstShootSmoke *)p_vThis;
    MTH_tdxReal xAge = p_stThis->xAge;
    MTH_tdxReal xRemain, xRadius, xAngle, xCos, xSin, xLocalX, xLocalY, xLocalZ, xX, xY, xZ, xSize;
    MTH3D_tdstVector stPoint;
    ubiS32 lIndex;
    ubiU32 i;

    if (xAge > AGO3_C_xShootSmokeGrowTime) {
        xRemain = 1.0f - (xAge - AGO3_C_xShootSmokeGrowTime);
        p_stThis->xSize = 0.5f * xRemain;
        p_stThis->xAlpha = AGO3_C_xAlphaMax * xRemain;
        xAge = AGO3_C_xShootSmokeGrowTime;
    }
    /* rayon : entrée θ + π/2 de la table des cosinus, θ = π/2 × âge / 0,3
     * EN: radius: entry θ + π/2 of the cosine table, θ = π/2 × age / 0.3 */
    lIndex = R3_FloatToS32(AGO3_C_xCosTableScale *
                           (0.5f * (AGO3_C_xPi * (AGO3_C_xShootSmokeInvGrowTime * xAge))));
    xRadius = AGO3_g_p_xCosTable[(lIndex + AGO3_C_lCosQuarterTurn) & AGO3_C_ulCosTableMask];
    if (p_stThis->xAge > AGO3_C_xShootSmokeGrowTime)
        xRadius = R3_FMA(AGO3_C_xShootSmokeSpread, p_stThis->xAge, xRadius);

    xAngle = 0.0f;
    for (i = 0; i < AGO3_C_ulShootSmokeNbPuffs; i++) {
        lIndex = R3_FloatToS32(AGO3_C_xCosTableScale * xAngle);
        xCos = AGO3_g_p_xCosTable[lIndex & AGO3_C_ulCosTableMask];
        xSin = AGO3_g_p_xCosTable[(lIndex + AGO3_C_lCosQuarterTurn) & AGO3_C_ulCosTableMask];
        /* point du cercle dans le repère local, puis dans le monde
         * EN: point of the circle in the local basis, then in the world */
        xLocalX = R3_FMA(xRadius, xCos, p_stThis->a14_stOffsets[i].xX);
        xLocalY = p_stThis->a14_stOffsets[i].xY;
        xLocalZ = R3_FMA(xRadius, xSin, p_stThis->a14_stOffsets[i].xZ);
        xX = R3_FMA(p_stThis->stAxisZ.xX, xLocalZ,
                    R3_FMA(p_stThis->stAxisX.xX, xLocalX, p_stThis->stAxisY.xX * xLocalY));
        xY = R3_FMA(p_stThis->stAxisZ.xY, xLocalZ,
                    R3_FMA(p_stThis->stAxisX.xY, xLocalX, p_stThis->stAxisY.xY * xLocalY));
        xZ = R3_FMA(p_stThis->stAxisZ.xZ, xLocalZ,
                    R3_FMA(p_stThis->stAxisX.xZ, xLocalX, p_stThis->stAxisY.xZ * xLocalY));
        stPoint.xX = xX + p_stThis->stPart.stPosition.xX;
        stPoint.xY = xY + p_stThis->stPart.stPosition.xY;
        stPoint.xZ = xZ + p_stThis->stPart.stPosition.xZ;

        GLI_vSetGlobalAlpha(p_stThis->xAlpha - p_stThis->a14_xAlphaOffset[i]);
        xSize = p_stThis->xSize * p_stThis->a14_xSizeScale[i];
        if (i < AGO3_C_ulShootSmokeNbLowerPuffs)
            GLI_vDrawWorldSpriteWithUVs(&stPoint.xX, p_stThis->stPart.p_stMaterial, xSize, xSize, 0.0f, 0.5f,
                                        1.0f, 1.0f, p_stVpt, AGO3_C_ulSpriteFlags);
        else
            GLI_vDrawWorldSpriteWithUVs(&stPoint.xX, p_stThis->stPart.p_stMaterial, xSize, xSize, 0.0f, 0.0f,
                                        1.0f, 0.5f, p_stVpt, AGO3_C_ulSpriteFlags);
        xAngle = xAngle + AGO3_C_xShootSmokeAngleStep;
    }
}

/* 0x2e730 Process__15AGO3_ShootSmokeFv : meurt après 1,3 s ; l'âge avance de la durée de la trame
 * EN: Process__15AGO3_ShootSmokeFv: dies after 1.3 s; age advances by the frame duration */
void AGO3_ShootSmoke_vProcess(void *p_vThis)
{
    AGO3_tdstShootSmoke *p_stThis = (AGO3_tdstShootSmoke *)p_vThis;

    if (p_stThis->xAge > AGO3_C_xShootSmokeLifeTime)
        p_stThis->stPart.bDead = 1;
    p_stThis->xAge = p_stThis->xAge + AGO_g_xFrameParam;
}

/* ==== AGO3_BeamWithUVs ====================================================================================== */

typedef struct AGO3_tdstBeamWithUVs {
    AGO3_tdstObject stPart;                   /* +0x00 */
    MTH_tdxReal xWidth;                       /* +0x20 */
    MTH_tdxReal xV2;                          /* +0x24 coordonnée V de l'extrémité (xSize de l'Init)
                                               * EN: +0x24 V coordinate of the end (xSize of the Init) */
    MTH3D_tdstVector stEnd;                   /* +0x28 */
    ubiU32 ulUnknown34;                       /* +0x34 */
} AGO3_tdstBeamWithUVs;

/* 0x2fa20 Display__16AGO3_BeamWithUVsFP27GLD_tdstViewportAttributes_ : rayon opaque de la position à stEnd,
 * texture (0, 0) - (1, xV2)
 * EN: Display__16AGO3_BeamWithUVsFP27GLD_tdstViewportAttributes_: opaque beam from the position to stEnd,
 * texture (0, 0) - (1, xV2) */
void AGO3_BeamWithUVs_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstBeamWithUVs *p_stThis = (AGO3_tdstBeamWithUVs *)p_vThis;

    GLI_vSetGlobalAlpha(AGO3_C_xAlphaMax);
    GLI_vDrawWorldSemiLookatSpriteWithUVs(&p_stThis->stPart.stPosition.xX, &p_stThis->stEnd.xX,
                                          p_stThis->stPart.p_stMaterial, p_stThis->xWidth, p_stVpt, 0.0f, 0.0f,
                                          1.0f, p_stThis->xV2);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
MTH_tdxReal AGO3_g_xFireBallRiseSpeed = 0x1.3333340000000p-3f;   /* données+0xafc0 */
#endif /* R3_NATIVE */
