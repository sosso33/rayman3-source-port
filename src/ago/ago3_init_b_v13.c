/*
 * ago3_init_b_v13.c — AGO3, vague 13 (lot ago3_b) : méthodes Init des classes C++ AGO3 (appelées par AGO3_vAddPart
 * après la construction en ligne de l'objet), constructeurs et destructeur des éléments de tableaux, et
 * SetSizes du compteur à chiffres. Globales : src/ago/globals.tsv.
 *
 * Noms C : méthodes Init et SetSizes sous un nom lisible (AGO3_<Classe>_vInit, this : void * en premier paramètre,
 * comme le lot ago3_a ; prototypes dans ago.h, appelées sous ce nom par AGO3_vAddPart, ago_v12.c). Les constructeurs
 * et le destructeur gardent le nom décoré : AGO3_vAddPart passe leur adresse à __construct_array, et le banc relie
 * une adresse de fonction par le nom de base de l'original. Ils rendent this comme l'original.
 *
 * Toutes les méthodes Init commencent par poser les champs de la base AGO3_Part (AGO3_fn_vInitBase).
 *
 * EN: ago3_init_b_v13.c — AGO3, wave 13 (batch ago3_b): Init methods of the AGO3 C++ classes (called by
 * AGO3_vAddPart after the inline construction of the object), constructors and destructor of array elements, and
 * SetSizes of the digit counter. Globals: src/ago/globals.tsv.
 *
 * C names: Init and SetSizes methods under a readable name (AGO3_<Class>_vInit, this: void * as first parameter,
 * like batch ago3_a; prototypes in ago.h, called under this name by AGO3_vAddPart, ago_v12.c). The constructors
 * and destructor keep the mangled name: AGO3_vAddPart passes their address to __construct_array, and the bench
 * links a function address by the original's base name. They return this like the original.
 *
 * All Init methods start by setting the fields of the AGO3_Part base (AGO3_fn_vInitBase).
 */
#include "ago.h"
#include "../platform/r3_port.h"

/* ---- fonctions d'autres modules ---- | EN: ---- functions of other modules ---- */
ubiS16 GLI_xGetMaterialTextureScrollingCoef(AGO_tdstMaterial_ *p_stMat, ubiS32 lStage, ubiS32 *p_lMode,
                                            MTH_tdxReal *p_xU, MTH_tdxReal *p_xV); /* gli.h (non inclus : conflits)
                                                                                    * EN: gli.h (not included: conflicts) */
void GLI_fn_vApplyAddColorToMaterial(AGO_tdstMaterial_ *p_stMat);
void AGO_Define_OrthogonalVectors(MTH3D_tdstVector *p_stAxis, MTH3D_tdstVector *p_stOrtho1,
                                  MTH3D_tdstVector *p_stOrtho2);

extern MTH_tdxReal GLI_g_xCurrentTime;
extern ubiS8 AGO_g_bUseCustomIconUVs;
extern MTH_tdxReal AGO_g_xCustomIconParam;
extern AGO_tdstMaterial_ *AGO_g_p_vCustomIconMaterial;
extern MTH_tdxReal AGO_g_a2_xIconUV1[3];
extern MTH_tdxReal AGO_g_a2_xIconUV2[3];
extern MTH_tdxReal AGO_g_xFrameParam;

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

/* Champs de la base AGO3_Part posés au début de chaque Init
 * EN: Fields of the AGO3_Part base set at the start of each Init */
static void AGO3_fn_vInitBase(AGO3_tdstObject *p_stObject, MTH3D_tdstVector *p_stPos, AGO_tdstMaterial_ *p_stMaterial)
{
    p_stObject->bDead = 0;
    p_stObject->stPosition.xX = p_stPos->xX;
    p_stObject->stPosition.xY = p_stPos->xY;
    p_stObject->stPosition.xZ = p_stPos->xZ;
    p_stObject->xPositionW = 1.0f;
    p_stObject->p_stMaterial = p_stMaterial;
    p_stObject->xBirthTime = GLI_g_xCurrentTime;
}

/* Réel tiré au hasard : xMin + xRange × rand() / 32767 | EN: Float drawn at random: xMin + xRange × rand() / 32767 */
#define AGO3_C_xRandMax 32767.0f
static MTH_tdxReal AGO3_fn_xRandom(MTH_tdxReal xMin, MTH_tdxReal xRange)
{
    return xMin + xRange * (MTH_tdxReal)rand() / AGO3_C_xRandMax;
}

/* Longueur d'un vecteur (ordre des opérations de l'original : z² + (x² + y²))
 * EN: Length of a vector (order of operations of the original: z² + (x² + y²)) */
static MTH_tdxReal AGO3_fn_xNorm(MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ)
{
    return (MTH_tdxReal)sqrt(R3_FMA(xZ, xZ, R3_FMA(xX, xX, xY * xY)));
}

/* ==== Éléments des tableaux construits par __construct_array ============================================
 * EN: ==== Elements of the arrays built by __construct_array ================================================== */

#define AGO3_C_ulNbSpriteSides 2              /* deux C_Vector par sprite de fumée
                                               * EN: two C_Vector per smoke sprite */

/* 0x24270 __ct__23AGO3Smoke_InternalData_Fv : constructeur (vide) des éléments d'AGO3_Smoke. Rend this.
 * EN: __ct__23AGO3Smoke_InternalData_Fv: (empty) constructor of AGO3_Smoke's elements. Returns this. */
void *__ct__23AGO3Smoke_InternalData_Fv(void *p_vThis)
{
    return p_vThis;
}

/* 0x24350 __ct__18AGO3_FS_SpriteDataFv : construit les deux C_Vector du sprite. Rend this.
 * EN: __ct__18AGO3_FS_SpriteDataFv: constructs the two C_Vector of the sprite. Returns this. */
void *__ct__18AGO3_FS_SpriteDataFv(void *p_vThis)
{
    AGO3_tdstFSSpriteData *p_stThis = (AGO3_tdstFSSpriteData *)p_vThis;

    R3_ConstructArray(p_stThis->a2_stSides, (void *)__ct__8C_VectorFv, (void *)__dt__8C_VectorFv,
                      sizeof(AGO3_tdstCVector), AGO3_C_ulNbSpriteSides);
    return p_stThis;
}

/* 0x244a0 __ct__19AGO3_TFS_SpriteDataFv : construit les deux C_Vector du sprite. Rend this.
 * EN: __ct__19AGO3_TFS_SpriteDataFv: constructs the two C_Vector of the sprite. Returns this. */
void *__ct__19AGO3_TFS_SpriteDataFv(void *p_vThis)
{
    AGO3_tdstTFSSpriteData *p_stThis = (AGO3_tdstTFSSpriteData *)p_vThis;

    R3_ConstructArray(p_stThis->a2_stSides, (void *)__ct__8C_VectorFv, (void *)__dt__8C_VectorFv,
                      sizeof(AGO3_tdstCVector), AGO3_C_ulNbSpriteSides);
    return p_stThis;
}

/* 0x24400 __dt__19AGO3_TFS_SpriteDataFv : détruit les deux C_Vector ; libère le sprite si wFlags > 0. Rend this.
 * EN: __dt__19AGO3_TFS_SpriteDataFv: destroys the two C_Vector; frees the sprite if wFlags > 0. Returns this. */
void *__dt__19AGO3_TFS_SpriteDataFv(void *p_vThis, ubiS16 wFlags)
{
    AGO3_tdstTFSSpriteData *p_stThis = (AGO3_tdstTFSSpriteData *)p_vThis;

    if (p_stThis != NULL) {
        R3_DestroyArray(p_stThis->a2_stSides, (void *)__dt__8C_VectorFv, sizeof(AGO3_tdstCVector),
                        AGO3_C_ulNbSpriteSides);
        if (wFlags > 0)
            R3_Delete(p_stThis);
    }
    return p_stThis;
}

/* ==== Effets simples =====================================================================================
 * EN: ==== Simple effects ===================================================================================== */

#define AGO3_C_xDegToRad 0.0174532924f        /* π / 180 */
#define AGO3_C_xAlphaMax 255.0f

/* AGO3_OrientedTarget (100 octets) | EN: AGO3_OrientedTarget (100 bytes) */
typedef struct AGO3_tdstOrientedTarget {
    AGO3_tdstObject stPart;
    MTH3D_tdstVector stDirection;             /* +0x20 second vecteur reçu | EN: +0x20 second vector received */
    MTH_tdxReal xAngle;                       /* +0x2c 30° à la construction ; AGO_g_xCustomIconParam degrés si les
                                                 UV d'icône sont imposées
                                                 EN: +0x2c 30° at construction; AGO_g_xCustomIconParam degrees if the
                                                 icon UVs are imposed */
    MTH_tdxReal xSize;                        /* +0x30 */
    ubiU8 aUnknown34[0x64 - 0x34];
} AGO3_tdstOrientedTarget;

/* 0x25910 Init__19AGO3_OrientedTargetFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f */
void AGO3_OrientedTarget_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                               void *p_vMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstOrientedTarget *p_stThis = (AGO3_tdstOrientedTarget *)p_vThis;
    AGO_tdstMaterial_ *p_stMaterial = (AGO_tdstMaterial_ *)p_vMaterial;
    AGO3_fn_vInitBase(&p_stThis->stPart, p_stPos1, p_stMaterial);
    p_stThis->stDirection.xX = p_stPos2->xX;
    p_stThis->stDirection.xY = p_stPos2->xY;
    p_stThis->stDirection.xZ = p_stPos2->xZ;
    p_stThis->xSize = xSize;
    if (AGO_g_bUseCustomIconUVs != 0)
        p_stThis->xAngle = AGO3_C_xDegToRad * AGO_g_xCustomIconParam;
}

/* AGO3_SpriteZoom (56 octets) | EN: AGO3_SpriteZoom (56 bytes) */
typedef struct AGO3_tdstSpriteZoom {
    AGO3_tdstObject stPart;
    MTH3D_tdstVector stParam;                 /* +0x20 second vecteur reçu | EN: +0x20 second vector received */
    MTH_tdxReal xElapsed;                     /* +0x2c 0 */
    MTH_tdxReal xScale;                       /* +0x30 1 */
    MTH_tdxReal xSize;                        /* +0x34 X du second vecteur | EN: +0x34 X of the second vector */
} AGO3_tdstSpriteZoom;

/* 0x2c610 Init__15AGO3_SpriteZoomFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f */
void AGO3_SpriteZoom_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                           void *p_vMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstSpriteZoom *p_stThis = (AGO3_tdstSpriteZoom *)p_vThis;
    AGO_tdstMaterial_ *p_stMaterial = (AGO_tdstMaterial_ *)p_vMaterial;
    MTH_tdxReal xX;

    (void)xSize;
    AGO3_fn_vInitBase(&p_stThis->stPart, p_stPos1, p_stMaterial);
    xX = p_stPos2->xX;
    p_stThis->stParam.xX = xX;
    p_stThis->xSize = xX;
    p_stThis->stParam.xY = p_stPos2->xY;
    p_stThis->stParam.xZ = p_stPos2->xZ;
    p_stThis->xElapsed = 0.0f;
    p_stThis->xScale = 1.0f;
}

/* AGO3_SpriteDurationFade (72 octets) | EN: AGO3_SpriteDurationFade (72 bytes) */
typedef struct AGO3_tdstSpriteDurationFade {
    AGO3_tdstObject stPart;
    MTH_tdxReal xParamX;                      /* +0x20 X du second vecteur | EN: +0x20 X of the second vector */
    MTH_tdxReal xEndTime;                     /* +0x24 Y du second vecteur + durée (supposé)
                                               * EN: +0x24 Y of the second vector + duration (assumed) */
    MTH_tdxReal xDuration;                    /* +0x28 taille reçue (supposé : durée)
                                               * EN: +0x28 size received (assumed: duration) */
    MTH_tdxReal xFadeDuration;                /* +0x2c Z du second vecteur (supposé)
                                               * EN: +0x2c Z of the second vector (assumed) */
    MTH_tdxReal xElapsed;                     /* +0x30 0 */
    MTH_tdxReal xAlpha;                       /* +0x34 255 */
    ubiU8 aUnknown38[0x3c - 0x38];
    MTH_tdxReal xFadeElapsed;                 /* +0x3c 0 */
    MTH_tdxReal xAlphaPerSecond;              /* +0x40 255 / durée (non posé si la durée est nulle)
                                               * EN: +0x40 255 / duration (not set if the duration is zero) */
    MTH_tdxReal xFadePerSecond;               /* +0x44 255 / xFadeDuration (non posé si nulle)
                                               * EN: +0x44 255 / xFadeDuration (not set if zero) */
} AGO3_tdstSpriteDurationFade;

/* 0x2c860 Init__23AGO3_SpriteDurationFadeFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f */
void AGO3_SpriteDurationFade_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                                   void *p_vMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstSpriteDurationFade *p_stThis = (AGO3_tdstSpriteDurationFade *)p_vThis;
    AGO_tdstMaterial_ *p_stMaterial = (AGO_tdstMaterial_ *)p_vMaterial;
    AGO3_fn_vInitBase(&p_stThis->stPart, p_stPos1, p_stMaterial);
    p_stThis->xParamX = p_stPos2->xX;
    p_stThis->xEndTime = p_stPos2->xY + xSize;
    p_stThis->xFadeDuration = p_stPos2->xZ;
    p_stThis->xDuration = xSize;
    if (xSize != 0.0f)
        p_stThis->xAlphaPerSecond = AGO3_C_xAlphaMax * (1.0f / xSize);
    if (p_stThis->xFadeDuration != 0.0f)
        p_stThis->xFadePerSecond = AGO3_C_xAlphaMax * (1.0f / p_stThis->xFadeDuration);
    p_stThis->xElapsed = 0.0f;
    p_stThis->xFadeElapsed = 0.0f;
    p_stThis->xAlpha = AGO3_C_xAlphaMax;
}

/* AGO3_Target (40 octets) | EN: AGO3_Target (40 bytes) */
typedef struct AGO3_tdstTarget {
    AGO3_tdstObject stPart;
    MTH_tdxReal xRadius;                      /* +0x20 taille × (k + 0,25 cos(3 t)) : pulsation (supposé)
                                               * EN: +0x20 size × (k + 0.25 cos(3 t)): pulsation (assumed) */
    MTH_tdxReal xParamX;                      /* +0x24 X du second vecteur | EN: +0x24 X of the second vector */
} AGO3_tdstTarget;

#define AGO3_C_xTargetDefaultFactor 0.75f     /* facteur sans Y du second vecteur
                                               * EN: factor without Y of the second vector */
#define AGO3_C_xTargetFactorScale 0.01f       /* sinon Y en centièmes | EN: otherwise Y in hundredths */
#define AGO3_C_xTargetPulseFreq 3.0f
#define AGO3_C_xTargetPulseAmp 0.25f

/* 0x30300 Init__11AGO3_TargetFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f */
void AGO3_Target_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                       void *p_vMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstTarget *p_stThis = (AGO3_tdstTarget *)p_vThis;
    AGO_tdstMaterial_ *p_stMaterial = (AGO_tdstMaterial_ *)p_vMaterial;
    MTH_tdxReal xFactor, xCos;

    if (p_stPos2->xY == 0.0f)
        xFactor = AGO3_C_xTargetDefaultFactor;
    else
        xFactor = AGO3_C_xTargetFactorScale * p_stPos2->xY;
    AGO3_fn_vInitBase(&p_stThis->stPart, p_stPos1, p_stMaterial);
    xCos = (MTH_tdxReal)cos(AGO3_C_xTargetPulseFreq * GLI_g_xCurrentTime);
    p_stThis->xRadius = R3_FMA(xSize, xFactor, (AGO3_C_xTargetPulseAmp * xSize) * xCos);
    p_stThis->xParamX = p_stPos2->xX;
}

/* AGO3_ScoreDisplay (60 octets) | EN: AGO3_ScoreDisplay (60 bytes) */
typedef struct AGO3_tdstScoreDisplay {
    AGO3_tdstObject stPart;
    MTH3D_tdstVector stParam;                 /* +0x20 second vecteur reçu | EN: +0x20 second vector received */
    MTH_tdxReal xElapsed;                     /* +0x2c 0 */
    MTH_tdxReal xAlpha;                       /* +0x30 255 */
    MTH_tdxReal xFadeElapsed;                 /* +0x34 0 */
    ubiU32 ulValueIndex;                      /* +0x38 rang de la taille dans AGO3_a12_lScoreValues (0 si absente)
                                               * EN: +0x38 rank of the size in AGO3_a12_lScoreValues (0 if absent) */
} AGO3_tdstScoreDisplay;

/* Valeurs affichables (code+0x295f48) : la taille reçue, convertie en entier, y est cherchée
 * EN: Displayable values (code+0x295f48): the received size, converted to integer, is searched for there */
#define AGO3_C_ulNbScoreValues 12
static const ubiS32 AGO3_a12_lScoreValues[AGO3_C_ulNbScoreValues] = {
    -1, 10, 30, 100, 250, 1500, -2, 20, 60, 200, 500, 3000,
};

/* 0x28e80 Init__17AGO3_ScoreDisplayFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f */
void AGO3_ScoreDisplay_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                             void *p_vMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstScoreDisplay *p_stThis = (AGO3_tdstScoreDisplay *)p_vThis;
    AGO_tdstMaterial_ *p_stMaterial = (AGO_tdstMaterial_ *)p_vMaterial;
    ubiU32 ulValue = AGO3_fn_ulFloatToU32(xSize);
    ubiU32 i;

    AGO3_fn_vInitBase(&p_stThis->stPart, p_stPos1, p_stMaterial);
    p_stThis->stParam.xX = p_stPos2->xX;
    p_stThis->stParam.xY = p_stPos2->xY;
    p_stThis->stParam.xZ = p_stPos2->xZ;
    p_stThis->xElapsed = 0.0f;
    p_stThis->xFadeElapsed = 0.0f;
    p_stThis->xAlpha = AGO3_C_xAlphaMax;
    p_stThis->ulValueIndex = 0;
    for (i = 0; i < AGO3_C_ulNbScoreValues; i++) {
        if ((ubiS32)ulValue == AGO3_a12_lScoreValues[i]) {
            p_stThis->ulValueIndex = i;
            return;
        }
    }
}

/* ==== AGO3_Snowboard_SnowEffect ========================================================================== */

typedef struct AGO3_tdstSnowEffect {
    AGO3_tdstObject stPart;
    MTH3D_tdstVector stOrient;                /* +0x20 mode 4 : X, Y du point, Z du point en degrés -> radians
                                               * EN: +0x20 mode 4: X, Y of the point, Z of the point in degrees ->
                                               * radians */
    AGO_tdstMaterial_ *p_stCustomMaterial;    /* +0x2c AGO_g_p_vCustomIconMaterial si les UV sont imposées
                                               * EN: +0x2c AGO_g_p_vCustomIconMaterial if the UVs are imposed */
    MTH3D_tdstVector stDirection;             /* +0x30 second vecteur normé | EN: +0x30 second vector normalized */
    MTH3D_tdstVector stMove;                  /* +0x3c déplacement depuis le point précédent
                                               * EN: +0x3c displacement since the previous point */
    ubiU32 ulMode;                            /* +0x48 4, 0 (taille dans [-1, 1]) ou taille convertie
                                               * EN: +0x48 4, 0 (size in [-1, 1]) or converted size */
    ubiU8 aUnknown4c[0x50 - 0x4c];
    MTH_tdxReal xUnknown50;                   /* +0x50 (-stOrient.xZ) × (-taille) en mode 0
                                               * EN: +0x50 (-stOrient.xZ) × (-size) in mode 0 */
    ubiU8 aUnknown54[0x964 - 0x54];
    MTH_tdxReal xSize;                        /* +0x964 taille reçue, puis son opposée en mode 0
                                               * EN: +0x964 size received, then its opposite in mode 0 */
    MTH_tdxReal xSign;                        /* +0x968 mode 0 : -1 si -taille < 1, sinon 1
                                               * EN: +0x968 mode 0: -1 if -size < 1, otherwise 1 */
    MTH3D_tdstVector stLastPosition;          /* +0x96c */
    ubiU32 bFirstInit;                        /* +0x978 1 à la construction : pas de déplacement au premier Init
                                               * EN: +0x978 1 at construction: no displacement at the first Init */
    MTH_tdxReal xMoveLength;                  /* +0x97c */
    MTH_tdxReal xPhase1;                      /* +0x980 } phases ramenées dans ]-1, 1] (supposé)
                                               * EN: +0x980 } phases brought into ]-1, 1] (assumed) */
    MTH_tdxReal xPhase2;                      /* +0x984 } */
} AGO3_tdstSnowEffect;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
R3_CHECK_OFFSET(AGO3_tdstSnowEffect, xSize, 0x964);
R3_CHECK_OFFSET(AGO3_tdstSnowEffect, xPhase2, 0x984);
#endif

#define AGO3_C_xSnowPhaseScale 0.142857149f   /* 1/7 */
#define AGO3_C_xSnowPhase2Scale 0.5f
#define AGO3_C_xSnowModeOrient 4.0f
#define AGO3_C_ulSnowModeOrient 4
#define AGO3_C_x2Pi 6.28318548f
#define AGO3_C_xDegrees 360.0f

/* Phase ramenée sous 1 : retire sa partie entière quand elle dépasse 1
 * EN: Phase brought below 1: removes its integer part when it exceeds 1 */
static void AGO3_fn_vWrapPhase(MTH_tdxReal *p_xPhase, MTH_tdxReal xValue)
{
    if (xValue > 1.0f)
        *p_xPhase = *p_xPhase - (MTH_tdxReal)AGO3_fn_ulFloatToU32(xValue);
}

/* 0x27030 Init__25AGO3_Snowboard_SnowEffectFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f :
 * déplacement depuis le point précédent (sauf au premier Init), phases avancées selon la distance, direction
 * normée ; mode d'après la taille (4 : orientation donnée par le point ; [-1, 1] : mode 0 ; sinon taille entière).
 * EN: Init__25AGO3_Snowboard_SnowEffectFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f:
 * displacement since the previous point (except at the first Init), phases advanced by the distance, direction
 * normalized; mode from the size (4: orientation given by the point; [-1, 1]: mode 0; otherwise integer size). */
void AGO3_SnowboardSnowEffect_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                                    void *p_vMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstSnowEffect *p_stThis = (AGO3_tdstSnowEffect *)p_vThis;
    AGO_tdstMaterial_ *p_stMaterial = (AGO_tdstMaterial_ *)p_vMaterial;
    MTH_tdxReal xInvLength, xNeg;

    if (AGO_g_bUseCustomIconUVs != 0)
        p_stThis->p_stCustomMaterial = AGO_g_p_vCustomIconMaterial;

    if (p_stThis->bFirstInit == 0) {
        MTH_tdxReal xDX, xDY, xDZ, xValue;

        xDX = p_stPos1->xX - p_stThis->stLastPosition.xX;
        p_stThis->stMove.xX = xDX;
        xDY = p_stPos1->xY - p_stThis->stLastPosition.xY;
        p_stThis->stMove.xY = xDY;
        xDZ = p_stPos1->xZ - p_stThis->stLastPosition.xZ;
        p_stThis->stMove.xZ = xDZ;
        p_stThis->xMoveLength = (MTH_tdxReal)sqrt(xDZ * xDZ + (xDX * xDX + xDY * xDY));

        xValue = R3_FMA(AGO3_C_xSnowPhaseScale, p_stThis->xMoveLength, p_stThis->xPhase1);
        p_stThis->xPhase1 = xValue;
        AGO3_fn_vWrapPhase(&p_stThis->xPhase1, xValue);

        xValue = R3_FMA(AGO3_C_xSnowPhase2Scale, (AGO3_C_xSnowPhaseScale * p_stThis->xMoveLength) * xSize,
                        p_stThis->xPhase2);
        p_stThis->xPhase2 = xValue;
        AGO3_fn_vWrapPhase(&p_stThis->xPhase2, xValue);

        xValue = p_stThis->xPhase2;
        if (xValue < -1.0f)
            p_stThis->xPhase2 = p_stThis->xPhase2 + (MTH_tdxReal)AGO3_fn_ulFloatToU32(-xValue);
    } else {
        p_stThis->bFirstInit = 0;
    }

    AGO3_fn_vInitBase(&p_stThis->stPart, p_stPos1, p_stMaterial);
    p_stThis->stLastPosition.xX = p_stPos1->xX;
    p_stThis->stLastPosition.xY = p_stPos1->xY;
    p_stThis->stLastPosition.xZ = p_stPos1->xZ;

    xInvLength = 1.0f / (MTH_tdxReal)sqrt(p_stPos2->xZ * p_stPos2->xZ +
                                          (p_stPos2->xX * p_stPos2->xX + p_stPos2->xY * p_stPos2->xY));
    p_stThis->stDirection.xX = xInvLength * p_stPos2->xX;
    p_stThis->stDirection.xY = xInvLength * p_stPos2->xY;
    p_stThis->stDirection.xZ = xInvLength * p_stPos2->xZ;
    p_stThis->xSize = xSize;

    if (xSize == AGO3_C_xSnowModeOrient) {
        p_stThis->ulMode = AGO3_C_ulSnowModeOrient;
        p_stThis->stOrient.xX = p_stPos1->xX;
        p_stThis->stOrient.xY = p_stPos1->xY;
        p_stThis->stOrient.xZ = (AGO3_C_x2Pi * p_stPos1->xZ) / AGO3_C_xDegrees;
    } else if (p_stThis->xSize < -1.0f || p_stThis->xSize > 1.0f) {
        p_stThis->ulMode = AGO3_fn_ulFloatToU32(xSize);
    } else {
        xNeg = -xSize;
        p_stThis->xSize = xNeg;
        p_stThis->ulMode = 0;
        p_stThis->xUnknown50 = -p_stThis->stOrient.xZ * xNeg;
        p_stThis->xSign = (MTH_tdxReal)(xNeg < 1.0f ? -1 : 1);
    }
}

/* ==== AGO3_DigitalScoreDisplay =========================================================================== */

#define AGO3_C_ulScoreNbRows 2
#define AGO3_C_ulScoreMaxDigits 5
#define AGO3_C_ulScoreDigitBase 10
#define AGO3_C_ulScoreRow1 1                  /* rangée à icône, qui apparaît et disparaît
                                               * EN: row with icon, which appears and disappears */

/* Objet C++ AGO3_DigitalScoreDisplay (92 octets ; voir aussi ago3_v11.c et la vue d'AGO3_vAddPart)
 * EN: C++ object AGO3_DigitalScoreDisplay (92 bytes; see also ago3_v11.c and the view of AGO3_vAddPart) */
typedef struct AGO3_tdstDigitalScore {
    AGO3_tdstObject stPart;
    ubiU32 bReset;                            /* +0x20 1 à la construction : chiffres remis à zéro au premier Init
                                               * EN: +0x20 1 at construction: digits reset to zero at the first Init */
    ubiU32 ulRolledInt;                       /* +0x24 */
    MTH_tdxReal xRolled;                      /* +0x28 */
    ubiU32 a5_ulAddDigits[AGO3_C_ulScoreMaxDigits]; /* +0x2c chiffres de la valeur ajoutée (unités d'abord)
                                                     * EN: +0x2c digits of the added value (units first) */
    ubiU32 ulLastCarryUp;                     /* +0x40 */
    ubiU32 ulLastBorrowDown;                  /* +0x44 */
    ubiU32 ulNbDigits;                        /* +0x48 (ago3_v11.c : fond dessiné à partir de 3) ; l'Init y range
                                                 Z du second vecteur puis l'écrase (voir l'Init)
                                                 EN: +0x48 (ago3_v11.c: background drawn from 3 up); the Init stores
                                                 Z of the second vector there then overwrites it (see the Init) */
    MTH_tdxReal xRollFactor;                  /* +0x4c */
    MTH_tdxReal xRollHalfStep;                /* +0x50 */
    MTH_tdxReal xRow1Direction;               /* +0x54 1 : la rangée 1 apparaît, -1 : elle disparaît (supposé)
                                               * EN: +0x54 1: row 1 appears, -1: it disappears (assumed) */
    ubiU32 ulScoreIndex;                      /* +0x58 0 ou 1 : case de AGO3_g_stDigitalScore
                                               * EN: +0x58 0 or 1: slot of AGO3_g_stDigitalScore */
} AGO3_tdstDigitalScore;
R3_CHECK_OFFSET(AGO3_tdstDigitalScore, ulNbDigits, 0x48);
R3_CHECK_OFFSET(AGO3_tdstDigitalScore, ulScoreIndex, 0x58);

/* Commandes passées dans X du second vecteur | EN: Commands passed in X of the second vector */
#define AGO3_C_xScoreCmdReset 1.0f            /* chiffres remis à zéro | EN: digits reset to zero */
#define AGO3_C_xScoreCmdShow 0.0f             /* montrer (rangée 1 : apparition) | EN: show (row 1: appearance) */
#define AGO3_C_xScoreCmdHide 2.0f             /* cacher | EN: hide */
#define AGO3_C_xScoreCmdToggle 3.0f           /* bascule AGO3_g_bScoreFrozen
                                               * EN: toggles AGO3_g_bScoreFrozen */
#define AGO3_C_xScoreCmdClear4 4.0f           /* AGO3_g_bScoreFrozen à 0
                                               * EN: AGO3_g_bScoreFrozen to 0 */
#define AGO3_C_xScoreCmdNoAdd 5.0f            /* chiffres fixes remis à zéro au lieu d'ajouter (supposé)
                                               * EN: fixed digits reset to zero instead of adding (assumed) */
#define AGO3_C_xScoreInstant -1.0f            /* AGO3_g_xScoreRow1Duration : changement immédiat de la rangée 1
                                               * EN: AGO3_g_xScoreRow1Duration: immediate change of row 1 */

#define AGO3_C_ulRow1Hidden 0
#define AGO3_C_ulRow1Appearing 1
#define AGO3_C_ulRow1Shown 2
#define AGO3_C_ulRow1Disappearing 3

#define AGO3_C_xScoreRollingStep 0.5f
#define AGO3_C_xScoreRollingMax 1.0f

extern ubiU32 AGO3_g_bDigitalScoreVisible;
extern ubiU32 AGO3_g_bScoreRow1Visible;
extern MTH_tdxReal AGO3_g_a4_xScoreModeAmplitude[4];
extern MTH_tdxReal AGO3_g_a2_xScoreModeThreshold[2];
extern MTH_tdxReal AGO3_g_a2_xScoreRowY[AGO3_C_ulScoreNbRows];
extern MTH_tdxReal AGO3_g_a2_xScoreRowRolling[AGO3_C_ulScoreNbRows];
extern MTH_tdxReal AGO3_g_a2_a5_xScoreRollingDigits[AGO3_C_ulScoreNbRows][AGO3_C_ulScoreMaxDigits];
extern ubiU32 AGO3_g_a2_a5_ulScoreDigits[AGO3_C_ulScoreNbRows][AGO3_C_ulScoreMaxDigits];
extern MTH_tdxReal AGO3_g_a2_a5_xScoreRemainingDigits[AGO3_C_ulScoreNbRows][AGO3_C_ulScoreMaxDigits];
extern MTH_tdxReal AGO3_g_a2_xScoreRollRatio[AGO3_C_ulScoreNbRows];
extern MTH_tdxReal AGO3_g_a2_xScoreRollTotal[AGO3_C_ulScoreNbRows];
extern MTH_tdxReal AGO3_g_a2_xScoreRollSpeed[AGO3_C_ulScoreNbRows];
extern ubiU32 AGO3_g_ulScoreRow1State;
extern MTH_tdxReal AGO3_g_xScoreRow1Timer;
extern MTH_tdxReal AGO3_g_xScoreScale;
extern MTH_tdxReal AGO3_g_xScoreSizeReference;
extern MTH_tdxReal AGO3_g_xScoreRow1InvDuration;
extern MTH_tdxReal AGO3_g_xScoreRow1Duration;
extern ubiU32 AGO3_g_bScoreFrozen;
extern MTH_tdxReal AGO3_g_a6_xScoreIconOffset[6];
extern MTH_tdxReal AGO3_g_a4_xScoreIconSize[4];
extern MTH_tdxReal AGO3_g_a2_a5_stScoreDigitPos[AGO3_C_ulScoreNbRows][AGO3_C_ulScoreMaxDigits][2];
extern MTH_tdxReal AGO3_g_a2_stScoreDigitSize[AGO3_C_ulScoreNbRows][2];

/* Pas de défilement selon que la rangée défile (code+0x296068)
 * EN: Scroll step depending on whether the row is scrolling (code+0x296068) */
static const MTH_tdxReal AGO3_a2_xScoreRollStep[2] = { 0.0f, 0.0666666701f };

/* Chiffres fixes, réels et AGO3_g_a2_a5_xScoreRemainingDigits de la rangée de l'objet remis à zéro (l'original relit
 * ulScoreIndex avant chaque écriture)
 * EN: Fixed digits, floats and AGO3_g_a2_a5_xScoreRemainingDigits of the object's row reset to zero (the original
 * rereads ulScoreIndex before each write) */
static void AGO3_fn_vResetScoreRow(AGO3_tdstDigitalScore *p_stThis)
{
    ubiU32 i;

    for (i = 0; i < AGO3_C_ulScoreMaxDigits; i++) {
        AGO3_g_a2_a5_ulScoreDigits[p_stThis->ulScoreIndex][i] = 0;
        AGO3_g_a2_a5_xScoreRollingDigits[p_stThis->ulScoreIndex][i] = 0.0f;
        AGO3_g_a2_a5_xScoreRemainingDigits[p_stThis->ulScoreIndex][i] = 0.0f;
    }
}

/* Rangée 1 montrée (xDirection = 1, décalage de l'icône [3]) ou cachée (-1, décalage [1]) tout de suite
 * EN: Row 1 shown (xDirection = 1, icon offset [3]) or hidden (-1, offset [1]) right away */
static void AGO3_fn_vSetRow1(AGO3_tdstDigitalScore *p_stThis, ubiU32 bVisible, ubiU32 ulState,
                             MTH_tdxReal xIconOffset, MTH_tdxReal xDirection)
{
    AGO3_g_bScoreRow1Visible = bVisible;
    AGO3_g_ulScoreRow1State = ulState;
    AGO3_g_xScoreRow1Duration = 0.0f;
    AGO3_g_a6_xScoreIconOffset[5] = xIconOffset;
    p_stThis->xRow1Direction = xDirection;
}

/* Chiffres de ulValue (unités d'abord) | EN: Digits of ulValue (units first) */
static void AGO3_fn_vSplitDigits(AGO3_tdstDigitalScore *p_stThis, ubiU32 ulValue)
{
    ubiU32 i;

    for (i = 0; i < AGO3_C_ulScoreMaxDigits; i++) {
        p_stThis->a5_ulAddDigits[i] = ulValue % AGO3_C_ulScoreDigitBase;
        ulValue /= AGO3_C_ulScoreDigitBase;
    }
}

/* 0x27fd0 Init__24AGO3_DigitalScoreDisplayFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f :
 * Z du point : taille des chiffres (SetSizes si elle change) ; Y du second vecteur : durée d'apparition de la
 * rangée 1 ; X : commande (AGO3_C_xScoreCmd…) ; la taille est la valeur ajoutée (ou retirée si négative) aux
 * chiffres fixes de la rangée de l'objet, avec retenue.
 * EN: Init__24AGO3_DigitalScoreDisplayFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f:
 * Z of the point: digit size (SetSizes if it changes); Y of the second vector: appearance duration of
 * row 1; X: command (AGO3_C_xScoreCmd…); the size is the value added (or removed if negative) to the
 * fixed digits of the object's row, with carry. */
void AGO3_DigitalScoreDisplay_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                                    void *p_vMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstDigitalScore *p_stThis = (AGO3_tdstDigitalScore *)p_vThis;
    AGO_tdstMaterial_ *p_stMaterial = (AGO_tdstMaterial_ *)p_vMaterial;
    MTH_tdxReal xCommand, xValue;
    ubiU32 ulCarry, ulRolling, i;

    AGO3_fn_vInitBase(&p_stThis->stPart, p_stPos1, p_stMaterial);
    if (AGO_g_bUseCustomIconUVs != 0) {
        AGO3_g_a4_xScoreModeAmplitude[1] = AGO_g_a2_xIconUV1[0];
        AGO3_g_a4_xScoreModeAmplitude[2] = AGO_g_a2_xIconUV1[1];
        AGO3_g_a4_xScoreModeAmplitude[3] = AGO_g_a2_xIconUV1[2];
        AGO3_g_a2_xScoreModeThreshold[0] = AGO_g_a2_xIconUV2[0];
        AGO3_g_a2_xScoreModeThreshold[1] = AGO_g_a2_xIconUV2[1];
    }
    if (p_stThis->bReset != 0) {
        p_stThis->ulRolledInt = 0;
        AGO3_fn_vResetScoreRow(p_stThis);
        p_stThis->bReset = 0;
        AGO3_g_a2_xScoreRowY[p_stThis->ulScoreIndex] = 0.0f;
    }

    /* taille des chiffres | EN: digit size */
    xValue = p_stPos1->xZ;
    if (xValue != 0.0f && xValue != AGO3_g_xScoreSizeReference)
        AGO3_DigitalScoreDisplay_vSetSizes(p_stThis, xValue);
    xValue = p_stPos2->xY;
    if (xValue != 0.0f && AGO3_g_xScoreRow1Duration != xValue) {
        AGO3_g_xScoreRow1Duration = xValue;
        AGO3_g_xScoreRow1InvDuration = 1.0f / xValue;
    }

    /* commande | EN: command */
    xCommand = p_stPos2->xX;
    if (xCommand == AGO3_C_xScoreCmdReset) {
        p_stThis->ulRolledInt = 0;
        AGO3_fn_vResetScoreRow(p_stThis);
    } else if (xCommand == AGO3_C_xScoreCmdShow) {
        if (p_stThis->ulScoreIndex != AGO3_C_ulScoreRow1) {
            /* l'original écrit dans (&AGO3_g_bDigitalScoreVisible)[ulScoreIndex], ici la rangée 0
             * EN: the original writes into (&AGO3_g_bDigitalScoreVisible)[ulScoreIndex], here row 0 */
            AGO3_g_bDigitalScoreVisible = 1;
        } else if (AGO3_g_ulScoreRow1State == AGO3_C_ulRow1Disappearing) {
            if (AGO3_C_xScoreInstant == AGO3_g_xScoreRow1Duration) {
                AGO3_fn_vSetRow1(p_stThis, 1, AGO3_C_ulRow1Shown, AGO3_g_a6_xScoreIconOffset[3], 1.0f);
            } else {
                /* demi-tour : le reste de la disparition devient la durée de l'apparition
                 * EN: U-turn: the rest of the disappearance becomes the duration of the appearance */
                AGO3_g_ulScoreRow1State = AGO3_C_ulRow1Appearing;
                AGO3_g_xScoreRow1Timer = AGO3_g_xScoreRow1Duration - AGO3_g_xScoreRow1Timer;
            }
        } else if (AGO3_g_bScoreRow1Visible == 0) {
            if (AGO3_C_xScoreInstant == AGO3_g_xScoreRow1Duration)
                AGO3_fn_vSetRow1(p_stThis, 1, AGO3_C_ulRow1Shown, AGO3_g_a6_xScoreIconOffset[3], 1.0f);
            else
                AGO3_g_ulScoreRow1State = AGO3_C_ulRow1Appearing;
        }
    } else if (xCommand == AGO3_C_xScoreCmdHide) {
        if (p_stThis->ulScoreIndex != AGO3_C_ulScoreRow1) {
            AGO3_g_bDigitalScoreVisible = 0;     /* idem | EN: same */
        } else if (AGO3_g_ulScoreRow1State == AGO3_C_ulRow1Appearing) {
            if (AGO3_C_xScoreInstant == AGO3_g_xScoreRow1Duration) {
                AGO3_fn_vSetRow1(p_stThis, 0, AGO3_C_ulRow1Hidden, AGO3_g_a6_xScoreIconOffset[1], -1.0f);
            } else {
                AGO3_g_ulScoreRow1State = AGO3_C_ulRow1Disappearing;
                AGO3_g_xScoreRow1Timer = AGO3_g_xScoreRow1Duration - AGO3_g_xScoreRow1Timer;
            }
        } else if (AGO3_g_bScoreRow1Visible == 1) {
            if (AGO3_C_xScoreInstant == AGO3_g_xScoreRow1Duration)
                AGO3_fn_vSetRow1(p_stThis, 0, AGO3_C_ulRow1Hidden, AGO3_g_a6_xScoreIconOffset[1], -1.0f);
            else
                AGO3_g_ulScoreRow1State = AGO3_C_ulRow1Disappearing;
        }
    } else if (xCommand == AGO3_C_xScoreCmdToggle) {
        AGO3_g_bScoreFrozen = AGO3_g_bScoreFrozen == 1 ? 0 : 1;
    } else if (xCommand == AGO3_C_xScoreCmdClear4) {
        AGO3_g_bScoreFrozen = 0;
    }

    /* défilement | EN: scrolling */
    if (AGO3_C_xScoreCmdNoAdd == p_stPos2->xX) {
        for (i = 0; i < AGO3_C_ulScoreMaxDigits; i++)
            AGO3_g_a2_a5_ulScoreDigits[p_stThis->ulScoreIndex][i] = 0;
    } else if (xSize != 0.0f) {
        AGO3_g_a2_xScoreRollTotal[p_stThis->ulScoreIndex] = AGO3_g_a2_xScoreRollTotal[p_stThis->ulScoreIndex] + xSize;
        AGO3_g_a2_xScoreRowRolling[p_stThis->ulScoreIndex] =
            AGO3_g_a2_xScoreRowRolling[p_stThis->ulScoreIndex] + AGO3_C_xScoreRollingStep;
        if (AGO3_g_a2_xScoreRowRolling[p_stThis->ulScoreIndex] > AGO3_C_xScoreRollingMax)
            AGO3_g_a2_xScoreRowRolling[p_stThis->ulScoreIndex] = AGO3_C_xScoreRollingMax;
        AGO3_g_a2_xScoreRollSpeed[p_stThis->ulScoreIndex] = AGO3_g_a2_xScoreRowRolling[p_stThis->ulScoreIndex];
        AGO3_g_a2_xScoreRollRatio[p_stThis->ulScoreIndex] =
            AGO3_g_a2_xScoreRollTotal[p_stThis->ulScoreIndex] / AGO3_g_a2_xScoreRollSpeed[p_stThis->ulScoreIndex];
    }

    /* valeur ajoutée (taille > 0) ou retirée (taille < 0) aux chiffres fixes, avec retenue
     * EN: value added (size > 0) or removed (size < 0) from the fixed digits, with carry */
    if (xSize > 0.0f) {
        AGO3_fn_vSplitDigits(p_stThis, AGO3_fn_ulFloatToU32(xSize));
        ulCarry = 0;
        for (i = 0; i < AGO3_C_ulScoreMaxDigits; i++) {
            ubiU32 *p_ulDigit = &AGO3_g_a2_a5_ulScoreDigits[p_stThis->ulScoreIndex][i];

            *p_ulDigit = *p_ulDigit + (p_stThis->a5_ulAddDigits[i] + ulCarry);
            p_ulDigit = &AGO3_g_a2_a5_ulScoreDigits[p_stThis->ulScoreIndex][i];
            if ((ubiS32)*p_ulDigit >= (ubiS32)AGO3_C_ulScoreDigitBase) {
                *p_ulDigit = *p_ulDigit - AGO3_C_ulScoreDigitBase;
                ulCarry = 1;
            } else {
                ulCarry = 0;
            }
        }
    } else if (xSize < 0.0f) {
        AGO3_fn_vSplitDigits(p_stThis, AGO3_fn_ulFloatToU32(-xSize));
        ulCarry = 0;
        for (i = 0; i < AGO3_C_ulScoreMaxDigits; i++) {
            ubiU32 *p_ulDigit = &AGO3_g_a2_a5_ulScoreDigits[p_stThis->ulScoreIndex][i];

            *p_ulDigit = *p_ulDigit - (p_stThis->a5_ulAddDigits[i] + ulCarry);
            p_ulDigit = &AGO3_g_a2_a5_ulScoreDigits[p_stThis->ulScoreIndex][i];
            if ((ubiS32)*p_ulDigit < 0) {
                *p_ulDigit = *p_ulDigit + AGO3_C_ulScoreDigitBase;
                ulCarry = 1;
            } else {
                ulCarry = 0;
            }
        }
    }
    if (AGO3_C_xScoreCmdNoAdd != p_stPos2->xX)
        AGO3_g_a2_a5_xScoreRemainingDigits[p_stThis->ulScoreIndex][0] =
            AGO3_g_a2_a5_xScoreRemainingDigits[p_stThis->ulScoreIndex][0] + xSize;

    /* sic : Z du second vecteur (nombre de chiffres, d'après DisplayScore qui dessine le fond à partir de 3) est
     * rangé dans ulNbDigits puis aussitôt écrasé par l'indicateur « la rangée défile » (0 ou 1) : le fond du
     * compteur n'est donc jamais dessiné après un Init. Sans doute deux champs distincts voulus.
     * EN: sic: Z of the second vector (number of digits, according to DisplayScore which draws the background from 3
     * up)
     * is stored in ulNbDigits then immediately overwritten by the "row is scrolling" indicator (0 or 1): so the
     * counter background is never drawn after an Init. Probably two distinct fields were intended. */
    p_stThis->ulNbDigits = AGO3_fn_ulFloatToU32(p_stPos2->xZ);
    ulRolling = (ubiU8)(AGO3_g_a2_xScoreRowRolling[p_stThis->ulScoreIndex] != 0.0f);
    p_stThis->ulNbDigits = ulRolling;
    if (ulRolling != 0)
        p_stThis->xRollFactor = 1.0f / AGO3_a2_xScoreRollStep[ulRolling];
    else
        p_stThis->xRollFactor = 1.0f;
    p_stThis->xRollHalfStep = (MTH_tdxReal)(0.5 * (double)AGO3_a2_xScoreRollStep[p_stThis->ulNbDigits]);
}

/* Planche du compteur (code+0x295fc8) : étiquette (U1, V1, U2, V2), puis icône de la rangée 1
 * EN: Counter sheet (code+0x295fc8): label (U1, V1, U2, V2), then icon of row 1 */
static const MTH_tdxReal AGO3_a8_xScoreLabelUV[8] = {
    0.0f, 0.0f, 0.890625f, 0.3203125f, 0.0f, 0.3359375f, 0.875f, 0.4921875f,
};
/* Position de chaque chiffre sur la planche, en unités de l'étiquette (code+0x295ff8)
 * EN: Position of each digit on the sheet, in units of the label (code+0x295ff8) */
static const MTH_tdxReal AGO3_a2_a5_a2_xScoreDigitPos[AGO3_C_ulScoreNbRows][AGO3_C_ulScoreMaxDigits][2] = {
    { { 0.625f, 0.0703125f }, { 0.484375f, 0.0703125f }, { 0.3515625f, 0.0703125f }, { 0.2109375f, 0.0703125f },
      { 0.0703125f, 0.0703125f } },
    { { 0.7109375f, 0.0234375f }, { 0.6015625f, 0.0234375f }, { 0.5f, 0.0234375f }, { 0.390625f, 0.0234375f },
      { 0.0f, 0.0f } },
};
/* Taille d'un chiffre de chaque rangée (code+0x296050) | EN: Size of a digit of each row (code+0x296050) */
static const MTH_tdxReal AGO3_a2_a2_xScoreDigitSize[AGO3_C_ulScoreNbRows][2] = {
    { 0.140625f, 0.171875f },
    { 0.1015625f, 0.1171875f },
};
#define AGO3_C_xScoreIconShownY 0.21875f      /* décalage V de l'icône montrée (supposé)
                                               * EN: V offset of the icon shown (assumed) */
#define AGO3_C_xScoreIconHiddenY 0.0625f

/* 0x289c0 SetSizes__24AGO3_DigitalScoreDisplayFf : tailles et positions du compteur pour une étiquette de
 * largeur xSize (pourcentage de l'écran), hauteurs corrigées par le rapport hauteur / largeur de l'affichage.
 * N'utilise pas this.
 * EN: SetSizes__24AGO3_DigitalScoreDisplayFf: sizes and positions of the counter for a label of
 * width xSize (percentage of the screen), heights corrected by the height / width ratio of the display.
 * Does not use this. */
void AGO3_DigitalScoreDisplay_vSetSizes(void *p_vThis, MTH_tdxReal xSize)
{
    GLD_tdstDeviceAttributes stAttributes;
    MTH_tdxReal xWidth, xHeight, xRatio, xScale, xScaleY, xIconX, xIconY;
    ubiU32 ulRow, i;

    (void)p_vThis;
    GLD_bGetDeviceAttributes(GAM_g_stEngineStructure.swDisplayDevice, &stAttributes);
    xWidth = (MTH_tdxReal)stAttributes.ulWidth;
    xHeight = (MTH_tdxReal)stAttributes.ulHeight;
    if (0.0f == xWidth)
        xRatio = 1.0f;
    else
        xRatio = xHeight / xWidth;

    xScale = xSize / (AGO3_a8_xScoreLabelUV[2] - AGO3_a8_xScoreLabelUV[0]);
    xScaleY = xScale * xRatio;
    AGO3_g_xScoreSizeReference = xSize;
    AGO3_g_a4_xScoreIconSize[0] = xSize;
    AGO3_g_xScoreScale = xScale;
    xIconX = AGO3_a8_xScoreLabelUV[4] * xScale;
    xIconY = (AGO3_a8_xScoreLabelUV[5] - AGO3_C_xScoreIconShownY) * xScaleY;
    AGO3_g_a6_xScoreIconOffset[0] = xIconX;
    AGO3_g_a6_xScoreIconOffset[1] = xIconY;
    AGO3_g_a4_xScoreIconSize[1] = xScaleY * (AGO3_a8_xScoreLabelUV[3] - AGO3_a8_xScoreLabelUV[1]);
    AGO3_g_a4_xScoreIconSize[2] = xScale * (AGO3_a8_xScoreLabelUV[6] - AGO3_a8_xScoreLabelUV[4]);
    AGO3_g_a4_xScoreIconSize[3] = xScaleY * (AGO3_a8_xScoreLabelUV[7] - AGO3_a8_xScoreLabelUV[5]);
    AGO3_g_a6_xScoreIconOffset[2] = xIconX;
    AGO3_g_a6_xScoreIconOffset[3] = (AGO3_a8_xScoreLabelUV[5] - AGO3_C_xScoreIconHiddenY) * xScaleY;
    AGO3_g_a6_xScoreIconOffset[4] = xIconX;
    AGO3_g_a6_xScoreIconOffset[5] = xIconY;
    for (ulRow = 0; ulRow < AGO3_C_ulScoreNbRows; ulRow++) {
        for (i = 0; i < AGO3_C_ulScoreMaxDigits; i++) {
            AGO3_g_a2_a5_stScoreDigitPos[ulRow][i][0] = xScale * AGO3_a2_a5_a2_xScoreDigitPos[ulRow][i][0];
            AGO3_g_a2_a5_stScoreDigitPos[ulRow][i][1] = xScaleY * AGO3_a2_a5_a2_xScoreDigitPos[ulRow][i][1];
        }
    }
    for (ulRow = 0; ulRow < AGO3_C_ulScoreNbRows; ulRow++) {
        AGO3_g_a2_stScoreDigitSize[ulRow][0] = AGO3_a2_a2_xScoreDigitSize[ulRow][0] * xScale;
        AGO3_g_a2_stScoreDigitSize[ulRow][1] = AGO3_a2_a2_xScoreDigitSize[ulRow][1] * xScaleY;
    }
}

extern AGO3_tdstDigitalScoreSlot AGO3_g_stDigitalScore;

/* 0x288f0 DesInit__24AGO3_DigitalScoreDisplayFv : la poignée de la rangée de l'objet est oubliée (case ulScoreIndex
 * de AGO3_g_stDigitalScore), le compteur redevient visible, la rangée 1 cachée et immobile, les valeurs de
 * défilement de la rangée remises à zéro
 * EN: DesInit__24AGO3_DigitalScoreDisplayFv: the handle of the object's row is forgotten (slot ulScoreIndex
 * of AGO3_g_stDigitalScore), the counter becomes visible again, row 1 hidden and motionless, the scroll
 * values of the row reset to zero */
void AGO3_DigitalScoreDisplay_vDesInit(void *p_vThis)
{
    AGO3_tdstDigitalScore *p_stThis = (AGO3_tdstDigitalScore *)p_vThis;

    ((ubiU32 *)&AGO3_g_stDigitalScore)[p_stThis->ulScoreIndex] = 0;
    AGO3_g_bDigitalScoreVisible = 1;
    AGO3_g_bScoreRow1Visible = 0;
    AGO3_g_xScoreRow1Timer = 0.0f;
    AGO3_g_ulScoreRow1State = AGO3_C_ulRow1Hidden;
    AGO3_g_a6_xScoreIconOffset[5] = AGO3_g_a6_xScoreIconOffset[1];
    AGO3_g_a2_xScoreRowRolling[p_stThis->ulScoreIndex] = 0.0f;
    AGO3_g_a2_xScoreRollSpeed[p_stThis->ulScoreIndex] = 0.0f;
    AGO3_g_a2_xScoreRollTotal[p_stThis->ulScoreIndex] = 0.0f;
    AGO3_g_a2_xScoreRollRatio[p_stThis->ulScoreIndex] = 0.0f;
}

/* ---- Vague 22 : Process du compteur à chiffres ---- | EN: ---- Wave 22: Process of the digit counter ---- */

extern MTH_tdxReal AGO_g_xFrameParam;
extern MTH_tdxReal *AGO3_g_p_xCosTable;
extern ubiU32 AGO3_g_ulScoreIconIndex;
extern MTH_tdxReal AGO3_g_a4_xScoreBackgroundRect[4];
extern MTH_tdxReal AGO3_g_xScoreIconPhase;
extern MTH_tdxReal AGO3_g_xScoreIconTimer;
extern MTH_tdxReal AGO3_g_xScoreRollTime;

/* Mode de défilement (champ +0x48) : 0 immobile, 1 défilement, 2 et 3 au-delà des seuils AGO3_g_a2_xScoreModeThreshold
 * de AGO3_g_xScoreRollTime ; pas de défilement et amplitude de chaque mode (code+0x296068,
 * AGO3_g_a4_xScoreModeAmplitude)
 * EN: Scroll mode (field +0x48): 0 still, 1 scrolling, 2 and 3 beyond the thresholds AGO3_g_a2_xScoreModeThreshold
 * of AGO3_g_xScoreRollTime; scroll step and amplitude of each mode (code+0x296068,
 * AGO3_g_a4_xScoreModeAmplitude) */
static const MTH_tdxReal AGO3_a4_xScoreModeStep[4] = { 0.0f, 0.0666666701f, 0.0666666701f, 0.0666666701f };
#define AGO3_C_ulScoreModeFast 2
#define AGO3_C_ulScoreModeFastest 3
#define AGO3_C_xScoreDigitMax 9.0f
#define AGO3_C_xScoreTenth 0.1f
#define AGO3_C_xScoreIconPeriod 0.1f          /* l'icône de la rangée 1 change toutes les 0,1 s en mode 3
                                               * EN: the icon of row 1 changes every 0.1 s in mode 3 */
#define AGO3_C_ulScoreIconToggle 3u           /* icônes 1 et 2 alternées | EN: icons 1 and 2 alternated */
#define AGO3_C_xScoreIconSpeed 2.0f
#define AGO3_C_xScoreIconFreq 10.0f
#define AGO3_C_xScoreIconShake 7.0f           /* tremblement du fond, en pourcentage de l'écran
                                               * EN: background jitter, as a percentage of the screen */
#define AGO3_C_dScoreRow1Damping 0.75         /* rebond de la rangée 1 : direction × -0,75 à chaque trame
                                               * EN: bounce of row 1: direction × -0.75 at each frame */
#define AGO3_C_xCosTableScale 81.4873275756836f /* 512 / 2π : radians -> indice de AGO3_g_p_xCosTable
                                                 * EN: 512 / 2π: radians -> index of AGO3_g_p_xCosTable */
#define AGO3_C_lCosQuarterTurn 128
#define AGO3_C_ulCosTableMask 511u

/* Cosinus par la table de 512 sinus (quart de tour décalé)
 * EN: Cosine through the 512-sine table (quarter turn offset) */
static MTH_tdxReal AGO3_fn_xTableCos(MTH_tdxReal xRadians)
{
    ubiS32 lIndex = R3_FloatToS32(AGO3_C_xCosTableScale * xRadians);

    return AGO3_g_p_xCosTable[(ubiU32)(lIndex + AGO3_C_lCosQuarterTurn) & AGO3_C_ulCosTableMask];
}

/* Valeur d'icône de la rangée 1 interpolée entre xFrom (début) et xTo (fin) selon le temps écoulé
 * EN: Icon value of row 1 interpolated between xFrom (start) and xTo (end) according to elapsed time */
static void AGO3_fn_vScoreRow1Slide(MTH_tdxReal xFrom, MTH_tdxReal xTo)
{
    MTH_tdxReal xRatio = AGO3_g_xScoreRow1Timer * AGO3_g_xScoreRow1InvDuration;

    AGO3_g_a6_xScoreIconOffset[5] = R3_FMA(1.0f - xRatio, xFrom, xRatio * xTo);
}

/* 0x27830 Process__24AGO3_DigitalScoreDisplayFv : une trame du compteur (rien si AGO3_g_bScoreFrozen) :
 * apparition ou disparition de la rangée 1 ; défilement des chiffres de la rangée de l'objet vers leurs valeurs
 * fixes (la valeur ajoutée par l'Init s'écoule à la vitesse AGO3_g_a2_xScoreRollRatio, chiffre par chiffre avec
 * retenue) ; ondulation verticale de la rangée ; en mode 3 sur la rangée 1, icône alternée et fond qui tremble ;
 * rebond amorti de la rangée 1.
 *
 * EN: Process__24AGO3_DigitalScoreDisplayFv: one frame of the counter (nothing if AGO3_g_bScoreFrozen):
 * appearance or disappearance of row 1; scrolling of the digits of the object's row toward their fixed
 * values (the value added by the Init flows at speed AGO3_g_a2_xScoreRollRatio, digit by digit with
 * carry); vertical undulation of the row; in mode 3 on row 1, alternated icon and shaking background;
 * damped bounce of row 1. */
void AGO3_DigitalScoreDisplay_vProcess(void *p_vThis)
{
    AGO3_tdstDigitalScore *p_stThis = (AGO3_tdstDigitalScore *)p_vThis;
    MTH_tdxReal xFrame, xValue, xStep, xCarry, xDigit, xDiff;
    ubiU32 bCarried, bChanged, ulMode, i;

    if (AGO3_g_bScoreFrozen != 0)
        return;

    /* apparition (état 1) ou disparition (état 3) de la rangée 1
     * EN: appearance (state 1) or disappearance (state 3) of row 1 */
    if (p_stThis->ulScoreIndex == AGO3_C_ulScoreRow1) {
        if (AGO3_g_ulScoreRow1State == AGO3_C_ulRow1Appearing) {
            xValue = AGO3_g_xScoreRow1Timer + AGO_g_xFrameParam;
            AGO3_g_xScoreRow1Timer = xValue;
            if (!(xValue < AGO3_g_xScoreRow1Duration)) {
                AGO3_g_xScoreRow1Timer = AGO3_g_xScoreRow1Duration;
                AGO3_g_ulScoreRow1State = AGO3_C_ulRow1Shown;
            }
            AGO3_fn_vScoreRow1Slide(AGO3_g_a6_xScoreIconOffset[1], AGO3_g_a6_xScoreIconOffset[3]);
        } else if (AGO3_g_ulScoreRow1State == AGO3_C_ulRow1Disappearing) {
            xValue = AGO3_g_xScoreRow1Timer + AGO_g_xFrameParam;
            AGO3_g_xScoreRow1Timer = xValue;
            if (!(xValue < AGO3_g_xScoreRow1Duration)) {
                AGO3_g_ulScoreRow1State = AGO3_C_ulRow1Hidden;
                AGO3_g_xScoreRow1Timer = AGO3_g_xScoreRow1Duration;
                AGO3_g_bScoreRow1Visible = 0;
            }
            AGO3_fn_vScoreRow1Slide(AGO3_g_a6_xScoreIconOffset[3], AGO3_g_a6_xScoreIconOffset[1]);
        } else {
            AGO3_g_xScoreRow1Timer = 0.0f;
        }
    }

    if (0.0f == AGO3_g_a2_xScoreRowRolling[p_stThis->ulScoreIndex]) {
        /* rangée immobile | EN: row still */
        p_stThis->ulNbDigits = 0;
        AGO3_g_a2_xScoreRowY[p_stThis->ulScoreIndex] = 0.0f;
        if (0.0f == AGO3_g_a2_xScoreRowRolling[p_stThis->ulScoreIndex ^ 1])
            AGO3_g_xScoreRollTime = 0.0f;
        if (p_stThis->ulScoreIndex == AGO3_C_ulScoreRow1) {
            AGO3_g_ulScoreIconIndex = 1;
            AGO3_g_xScoreIconTimer = 0.0f;
        }
    } else {
        xFrame = AGO_g_xFrameParam;
        AGO3_g_a2_xScoreRowRolling[p_stThis->ulScoreIndex] =
            AGO3_g_a2_xScoreRowRolling[p_stThis->ulScoreIndex] - xFrame;
        if (!(AGO3_g_a2_xScoreRowRolling[p_stThis->ulScoreIndex] > 0.0f)) {
            /* fin du défilement : chiffres déroulants posés sur les chiffres fixes
             * EN: end of scrolling: rolling digits set onto the fixed digits */
            AGO3_g_a2_xScoreRowRolling[p_stThis->ulScoreIndex] = 0.0f;
            AGO3_g_a2_xScoreRollTotal[p_stThis->ulScoreIndex] = 0.0f;
            AGO3_g_a2_xScoreRollRatio[p_stThis->ulScoreIndex] = 0.0f;
            for (i = 0; i < AGO3_C_ulScoreMaxDigits; i++) {
                AGO3_g_a2_a5_xScoreRemainingDigits[p_stThis->ulScoreIndex][i] = 0.0f;
                AGO3_g_a2_a5_xScoreRollingDigits[p_stThis->ulScoreIndex][i] =
                    (MTH_tdxReal)(ubiS32)AGO3_g_a2_a5_ulScoreDigits[p_stThis->ulScoreIndex][i];
            }
            AGO3_g_a2_xScoreRowY[p_stThis->ulScoreIndex] = 0.0f;
        } else {
            /* part de la valeur ajoutée qui s'écoule pendant cette trame
             * EN: part of the added value that flows during this frame */
            xStep = xFrame * AGO3_g_a2_xScoreRollRatio[p_stThis->ulScoreIndex];
            xCarry = 0.0f;
            AGO3_g_a2_xScoreRollTotal[p_stThis->ulScoreIndex] =
                AGO3_g_a2_xScoreRollTotal[p_stThis->ulScoreIndex] - xStep;
            p_stThis->xRolled = p_stThis->xRolled + xStep;
            p_stThis->ulRolledInt = AGO3_fn_ulFloatToU32(p_stThis->xRolled);
            bChanged = 0;
            if (xStep > xCarry) {
                /* montée : un chiffre qui passe 9 retombe et reporte la retenue sur le suivant (seulement si la
                 * partie entière écoulée a changé depuis le dernier report)
                 * EN: rising: a digit that passes 9 wraps and carries to the next one (only if the elapsed
                 * integer part has changed since the last carry) */
                bCarried = p_stThis->ulRolledInt != p_stThis->ulLastCarryUp;
                for (i = 0; i < AGO3_C_ulScoreMaxDigits; i++) {
                    MTH_tdxReal *p_xRest = &AGO3_g_a2_a5_xScoreRemainingDigits[p_stThis->ulScoreIndex][i];
                    MTH_tdxReal *p_xDigit;

                    *p_xRest = *p_xRest + xCarry;
                    xValue = AGO3_g_a2_a5_xScoreRemainingDigits[p_stThis->ulScoreIndex][i];
                    xDiff = xValue - xStep;
                    xStep = xDiff >= 0.0f ? xStep : xValue;
                    AGO3_g_a2_a5_xScoreRemainingDigits[p_stThis->ulScoreIndex][i] = xValue - xStep;
                    AGO3_g_a2_a5_xScoreRollingDigits[p_stThis->ulScoreIndex][i] =
                        AGO3_g_a2_a5_xScoreRollingDigits[p_stThis->ulScoreIndex][i] + xStep;
                    p_xDigit = &AGO3_g_a2_a5_xScoreRollingDigits[p_stThis->ulScoreIndex][i];
                    xDigit = *p_xDigit;
                    if (xDigit > AGO3_C_xScoreDigitMax && bCarried) {
                        MTH_tdxReal xTens = 1.0f + xDigit;

                        bChanged = 1;
                        xCarry = (MTH_tdxReal)AGO3_fn_ulFloatToU32(AGO3_C_xScoreTenth * xTens);
                        *p_xDigit = -R3_FMS(10.0f, xCarry, *p_xDigit);
                    } else {
                        xCarry = 0.0f;
                    }
                }
                if (bChanged)
                    p_stThis->ulLastCarryUp = p_stThis->ulRolledInt;
            } else if (xStep < xCarry) {
                /* descente : un chiffre qui passe sous 0 remonte et emprunte au suivant
                 * EN: falling: a digit that goes below 0 wraps up and borrows from the next one */
                bCarried = p_stThis->ulRolledInt != p_stThis->ulLastBorrowDown;
                for (i = 0; i < AGO3_C_ulScoreMaxDigits; i++) {
                    MTH_tdxReal *p_xRest = &AGO3_g_a2_a5_xScoreRemainingDigits[p_stThis->ulScoreIndex][i];
                    MTH_tdxReal *p_xDigit;

                    *p_xRest = *p_xRest - xCarry;
                    xValue = AGO3_g_a2_a5_xScoreRemainingDigits[p_stThis->ulScoreIndex][i];
                    xDiff = xStep - xValue;
                    xStep = xDiff >= 0.0f ? xStep : xValue;
                    AGO3_g_a2_a5_xScoreRemainingDigits[p_stThis->ulScoreIndex][i] = xValue - xStep;
                    AGO3_g_a2_a5_xScoreRollingDigits[p_stThis->ulScoreIndex][i] =
                        AGO3_g_a2_a5_xScoreRollingDigits[p_stThis->ulScoreIndex][i] + xStep;
                    p_xDigit = &AGO3_g_a2_a5_xScoreRollingDigits[p_stThis->ulScoreIndex][i];
                    xDigit = *p_xDigit;
                    if (xDigit < 0.0f && bCarried) {
                        MTH_tdxReal xTens = 10.0f - xDigit;

                        bChanged = 1;
                        xCarry = (MTH_tdxReal)AGO3_fn_ulFloatToU32(AGO3_C_xScoreTenth * xTens);
                        *p_xDigit = R3_FMA(10.0f, xCarry, *p_xDigit);
                    } else {
                        xCarry = 0.0f;
                    }
                }
                if (bChanged)
                    p_stThis->ulLastBorrowDown = p_stThis->ulRolledInt;
            }
        }

        /* mode selon la durée du défilement, ondulation verticale de la rangée
         * EN: mode according to the scroll duration, vertical undulation of the row */
        if (AGO3_g_xScoreRollTime > AGO3_g_a2_xScoreModeThreshold[0])
            p_stThis->ulNbDigits = AGO3_C_ulScoreModeFast;
        if (AGO3_g_xScoreRollTime > AGO3_g_a2_xScoreModeThreshold[1])
            p_stThis->ulNbDigits = AGO3_C_ulScoreModeFastest;
        AGO3_g_xScoreRollTime = AGO3_g_xScoreRollTime + AGO_g_xFrameParam;
        {
            ubiU32 ulIndex = p_stThis->ulScoreIndex;
            MTH_tdxReal xFactor = p_stThis->xRollFactor;
            MTH_tdxReal xRolling = AGO3_g_a2_xScoreRowRolling[ulIndex];
            MTH_tdxReal xSteps;

            ulMode = p_stThis->ulNbDigits;
            xSteps = (MTH_tdxReal)AGO3_fn_ulFloatToU32(xFactor * xRolling);
            xValue = -R3_FMS(xSteps, AGO3_a4_xScoreModeStep[ulMode], xRolling) * xFactor;
            AGO3_g_a2_xScoreRowY[ulIndex] = AGO3_fn_xTableCos(xValue) * AGO3_g_a4_xScoreModeAmplitude[ulMode];
        }

        /* mode 3 sur la rangée 1 : icône alternée, fond du compteur qui tremble
         * EN: mode 3 on row 1: alternated icon, shaking counter background */
        if (p_stThis->ulScoreIndex == AGO3_C_ulScoreRow1 && p_stThis->ulNbDigits >= AGO3_C_ulScoreModeFastest) {
            MTH_tdxReal xPhase, xShake, xX, xY;

            if (!(AGO3_g_xScoreIconTimer < AGO3_C_xScoreIconPeriod)) {
                xValue = AGO3_g_xScoreIconTimer - AGO3_C_xScoreIconPeriod;
                AGO3_g_ulScoreIconIndex = AGO3_g_ulScoreIconIndex ^ AGO3_C_ulScoreIconToggle;
                AGO3_g_xScoreIconTimer = xValue;
            }
            xFrame = AGO_g_xFrameParam;
            xPhase = R3_FMA(AGO3_C_xScoreIconSpeed, xFrame, AGO3_g_xScoreIconPhase);
            xValue = AGO3_g_xScoreIconTimer + xFrame;
            AGO3_g_xScoreIconPhase = xPhase;
            AGO3_g_xScoreIconTimer = xValue;
            xShake = AGO3_C_xScoreIconShake * AGO3_fn_xTableCos(AGO3_C_xScoreIconFreq * xPhase);
            xShake = xShake >= 0.0f ? xShake : -xShake;
            xX = p_stThis->stPart.stPosition.xX;
            AGO3_g_a4_xScoreBackgroundRect[0] = xX - xShake;
            xY = p_stThis->stPart.stPosition.xY;
            AGO3_g_a4_xScoreBackgroundRect[2] = xShake + (AGO3_g_a4_xScoreIconSize[0] + xX);
            AGO3_g_a4_xScoreBackgroundRect[1] = xY - xShake;
            AGO3_g_a4_xScoreBackgroundRect[3] = xShake + (AGO3_g_a4_xScoreIconSize[3] +
                                                          (AGO3_g_a6_xScoreIconOffset[5] + xY));
        }
    }

    /* rebond amorti de la rangée 1 | EN: damped bounce of row 1 */
    if (p_stThis->ulScoreIndex == AGO3_C_ulScoreRow1) {
        AGO3_g_a2_xScoreRowY[AGO3_C_ulScoreRow1] = AGO3_g_a2_xScoreRowY[AGO3_C_ulScoreRow1] + p_stThis->xRow1Direction;
        p_stThis->xRow1Direction = (MTH_tdxReal)(AGO3_C_dScoreRow1Damping * (double)-p_stThis->xRow1Direction);
    }
}

/* ==== AGO3_HurricaneUpper ================================================================================ */

#define AGO3_C_xHurricaneBaseDrop 1.5f        /* base 1,5 sous le point reçu | EN: base 1.5 below the point received */
#define AGO3_C_xHurricaneAngleOffset 2.3561945f /* 3π/4 */
#define AGO3_C_xHurricaneDefaultCosSin 0.707106769f /* √2/2 : direction nulle | EN: √2/2: zero direction */
#define AGO3_C_xHurricaneTilt 0.342020154f    /* sin 20° : pente de l'axe du premier étage
                                               * EN: sin 20°: slope of the first tier's axis */
#define AGO3_C_xHurricaneTiltStep 0.00658249343f
#define AGO3_C_xHurricaneLevelHeight 0.12f
#define AGO3_C_xHurricaneSpin 5.0f

/* 0x2b800 Init__19AGO3_HurricaneUpperFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f : au premier
 * Init, étages posés selon la direction horizontale du second vecteur (son Z est mis à 0 et son X, Y normés : le
 * vecteur de l'appelant est modifié) ; puis rotation de l'ensemble.
 * EN: Init__19AGO3_HurricaneUpperFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f: at the first
 * Init, tiers laid according to the horizontal direction of the second vector (its Z is set to 0 and its X, Y
 * normalized: the caller's vector is modified); then rotation of the whole. */
void AGO3_HurricaneUpper_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                               void *p_vMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstHurricaneUpper *p_stThis = (AGO3_tdstHurricaneUpper *)p_vThis;
    AGO_tdstMaterial_ *p_stMaterial = (AGO_tdstMaterial_ *)p_vMaterial;
    (void)xSize;
    AGO3_fn_vInitBase(&p_stThis->stPart, p_stPos1, p_stMaterial);
    p_stThis->stBase.xX = p_stPos1->xX;
    p_stThis->stBase.xY = p_stPos1->xY;
    p_stThis->stBase.xZ = p_stPos1->xZ - AGO3_C_xHurricaneBaseDrop;

    if (p_stThis->bLevelsInitialized == 0) {
        MTH_tdxReal xSqLength, xCos, xSin, xZ, xTilt;
        MTH3D_tdstVector stAxis;
        ubiU32 i;

        p_stPos2->xZ = 0.0f;
        xSqLength = R3_FMA(p_stPos2->xX, p_stPos2->xX, p_stPos2->xY * p_stPos2->xY);
        if (xSqLength != 0.0f) {
            MTH_tdxReal xInv = 1.0f / (MTH_tdxReal)sqrt(xSqLength);
            MTH_tdxReal xX = p_stPos2->xX * xInv, xAngle;

            p_stPos2->xX = xX;
            p_stPos2->xY = p_stPos2->xY * xInv;
            xAngle = (MTH_tdxReal)acos(xX);
            if (p_stPos2->xY < 0.0f) {
                if (p_stPos2->xX < 0.0f)
                    xAngle = AGO3_C_x2Pi - xAngle;
                else
                    xAngle = -xAngle;
            }
            xAngle = xAngle + AGO3_C_xHurricaneAngleOffset;
            xCos = (MTH_tdxReal)cos(xAngle);
            xSin = (MTH_tdxReal)sin(xAngle);
        } else {
            xSin = AGO3_C_xHurricaneDefaultCosSin;
            xCos = xSin;
        }

        xZ = p_stThis->stBase.xZ;
        xTilt = AGO3_C_xHurricaneTilt;
        stAxis.xZ = 1.0f;
        for (i = 0; i < AGO3_C_ulHurricaneNbLevels; i++) {
            AGO3_tdstHurricaneLevel *p_stLevel = &p_stThis->a25_stLevels[i];
            MTH_tdxReal xInv;

            /* l'axe garde le Z normé de l'étage précédent | EN: the axis keeps the normalized Z of the previous tier */
            stAxis.xY = xSin * xTilt;
            stAxis.xX = xCos * xTilt;
            xInv = 1.0f / AGO3_fn_xNorm(stAxis.xX, stAxis.xY, stAxis.xZ);
            stAxis.xX = stAxis.xX * xInv;
            stAxis.xY = stAxis.xY * xInv;
            stAxis.xZ = stAxis.xZ * xInv;
            p_stLevel->xZ = xZ;
            AGO_Define_OrthogonalVectors(&stAxis, &p_stThis->a25_stOrtho1[i], &p_stThis->a25_stOrtho2[i]);
            xZ = xZ + AGO3_C_xHurricaneLevelHeight;
            xTilt = xTilt + AGO3_C_xHurricaneTiltStep;
            p_stLevel->p_stOrtho1 = &p_stThis->a25_stOrtho1[i];
            p_stLevel->p_stOrtho2 = &p_stThis->a25_stOrtho2[i];
        }
        p_stThis->bLevelsInitialized = 1;
    }
    p_stThis->xAngle = R3_FMA(AGO3_C_x2Pi, AGO3_C_xHurricaneSpin * AGO_g_xFrameParam, p_stThis->xAngle);
    p_stThis->bInitThisFrame = 1;
    p_stThis->xStepTimer = 0.0f;
}

/* ==== AGO3_Chain ========================================================================================= */

typedef struct AGO3_tdstChain {
    AGO3_tdstObject stPart;
    MTH3D_tdstVector stMiddle;                /* +0x20 milieu des deux points | EN: +0x20 midpoint of the two points */
    MTH3D_tdstVector stNormal;                /* +0x2c (-dir.y, dir.x, 0) */
    MTH3D_tdstVector stPrevNormal;            /* +0x38 (-prev.z, 0, prev.x) si la taille est non nulle
                                               * EN: +0x38 (-prev.z, 0, prev.x) if the size is non-zero */
    MTH3D_tdstVector stDirection;             /* +0x44 du point 1 vers le point 2, normée
                                               * EN: +0x44 from point 1 to point 2, normalized */
    MTH3D_tdstVector stPrevDirection;         /* +0x50 du dernier point reçu vers le point 2, normée
                                               * EN: +0x50 from the last point received to point 2, normalized */
    MTH_tdxReal xHalfLength;                  /* +0x5c (y passe d'abord la longueur au carré, puis la longueur)
                                               * EN: +0x5c (the squared length goes there first, then the length) */
    MTH_tdxReal xHalfLength2;                 /* +0x60 */
    MTH_tdxReal xSize;                        /* +0x64 */
    MTH_tdxReal xWidth;                       /* +0x68 0,2 (× AGO_g_xCustomIconParam s'il est non nul et que les UV
                                                 d'icône sont imposées)
                                                 EN: +0x68 0.2 (× AGO_g_xCustomIconParam if it is non-zero and the icon
                                                 UVs are imposed) */
} AGO3_tdstChain;
R3_CHECK_OFFSET(AGO3_tdstChain, xWidth, 0x68);

#define AGO3_C_xChainWidth 0.2f

extern MTH3D_tdstVector AGO3_g_stChainLastPoint;

/* Vecteur normé sur place (rien si sa longueur est nulle) ; rend la longueur
 * EN: Vector normalized in place (nothing if its length is zero); returns the length */
static MTH_tdxReal AGO3_fn_xNormalizeInPlace(MTH3D_tdstVector *p_stVector, MTH_tdxReal xLength)
{
    if (xLength != 0.0f) {
        MTH_tdxReal xInv = 1.0f / xLength;

        p_stVector->xX = p_stVector->xX * xInv;
        p_stVector->xY = p_stVector->xY * xInv;
        p_stVector->xZ = p_stVector->xZ * xInv;
    }
    return xLength;
}

/* 0x2bd20 Init__10AGO3_ChainFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f : maillon entre les
 * deux points ; si la taille est non nulle, normale tirée du dernier point reçu (AGO3_g_stChainLastPoint).
 * EN: Init__10AGO3_ChainFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f: link between the
 * two points; if the size is non-zero, normal drawn from the last point received (AGO3_g_stChainLastPoint). */
void AGO3_Chain_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                      void *p_vMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstChain *p_stThis = (AGO3_tdstChain *)p_vThis;
    AGO_tdstMaterial_ *p_stMaterial = (AGO_tdstMaterial_ *)p_vMaterial;
    MTH_tdxReal xDX, xDY, xDZ, xFactor;

    AGO3_fn_vInitBase(&p_stThis->stPart, p_stPos1, p_stMaterial);
    xDX = p_stPos2->xX - p_stPos1->xX;
    p_stThis->stDirection.xX = xDX;
    xDY = p_stPos2->xY - p_stPos1->xY;
    p_stThis->stDirection.xY = xDY;
    xDZ = p_stPos2->xZ - p_stPos1->xZ;
    p_stThis->stDirection.xZ = xDZ;
    p_stThis->xHalfLength = R3_FMA(xDZ, xDZ, R3_FMA(xDX, xDX, xDY * xDY));
    p_stThis->xHalfLength = (MTH_tdxReal)sqrt(p_stThis->xHalfLength);
    AGO3_fn_xNormalizeInPlace(&p_stThis->stDirection, p_stThis->xHalfLength);
    p_stThis->xHalfLength = p_stThis->xHalfLength * 0.5f;
    p_stThis->xHalfLength2 = p_stThis->xHalfLength;
    p_stThis->stNormal.xX = -p_stThis->stDirection.xY;
    p_stThis->stNormal.xY = p_stThis->stDirection.xX;
    p_stThis->stNormal.xZ = 0.0f;
    p_stThis->stMiddle.xX = 0.5f * (p_stPos1->xX + p_stPos2->xX);
    p_stThis->stMiddle.xY = 0.5f * (p_stPos1->xY + p_stPos2->xY);
    p_stThis->stMiddle.xZ = 0.5f * (p_stPos1->xZ + p_stPos2->xZ);

    if (xSize != 0.0f) {
        xDX = p_stPos2->xX - AGO3_g_stChainLastPoint.xX;
        p_stThis->stPrevDirection.xX = xDX;
        xDY = p_stPos2->xY - AGO3_g_stChainLastPoint.xY;
        p_stThis->stPrevDirection.xY = xDY;
        xDZ = p_stPos2->xZ - AGO3_g_stChainLastPoint.xZ;
        p_stThis->stPrevDirection.xZ = xDZ;
        AGO3_fn_xNormalizeInPlace(&p_stThis->stPrevDirection, AGO3_fn_xNorm(xDX, xDY, xDZ));
        p_stThis->stPrevNormal.xX = -p_stThis->stPrevDirection.xZ;
        p_stThis->stPrevNormal.xY = 0.0f;
        p_stThis->stPrevNormal.xZ = p_stThis->stPrevDirection.xX;
    }
    AGO3_g_stChainLastPoint.xX = p_stPos1->xX;
    AGO3_g_stChainLastPoint.xY = p_stPos1->xY;
    AGO3_g_stChainLastPoint.xZ = p_stPos1->xZ;
    p_stThis->xSize = xSize;
    p_stThis->xWidth = AGO3_C_xChainWidth;
    if (AGO_g_bUseCustomIconUVs != 0) {
        xFactor = AGO_g_xCustomIconParam;
        if (0.0f == xFactor)
            xFactor = 1.0f;
        p_stThis->xWidth = p_stThis->xWidth * xFactor;
    }
}

/* ==== AGO3_ScrollMatUV =================================================================================== */

typedef struct AGO3_tdstScrollMatUV {
    AGO3_tdstObject stPart;
    MTH_tdxReal xElapsed;                     /* +0x20 0 */
    MTH_tdxReal xDuration;                    /* +0x24 taille reçue | EN: +0x24 size received */
    MTH_tdxReal xInvDuration;                 /* +0x28 1 / durée (1 si nulle ; l'objet meurt alors)
                                               * EN: +0x28 1 / duration (1 if zero; the object then dies) */
    MTH_tdxReal xScrollU;                     /* +0x2c } coefficients de défilement du matériau (étage 0)
                                               * EN: +0x2c } scroll coefficients of the material (stage 0) */
    MTH_tdxReal xStartU;                      /* +0x30 X, Y du point | EN: +0x30 X, Y of the point */
    MTH_tdxReal xStartV;                      /* +0x34 */
    MTH_tdxReal xCustomCurve1;                /* +0x38 Z du point - 1 (courbe 3)
                                               * EN: +0x38 Z of the point - 1 (curve 3) */
    ubiU32 ulCurve1;                          /* +0x3c d'après Z : 0 -> 0, 0,5 -> 1, 1 -> 2, autre -> 3 (supposé)
                                               * EN: +0x3c according to Z: 0 -> 0, 0.5 -> 1, 1 -> 2, other -> 3
                                               * (assumed) */
    MTH_tdxReal xScrollV;                     /* +0x40 } */
    MTH_tdxReal xEndU;                        /* +0x44 X, Y du second vecteur | EN: +0x44 X, Y of the second vector */
    MTH_tdxReal xEndV;                        /* +0x48 */
    MTH_tdxReal xCustomCurve2;                /* +0x4c Z du second vecteur - 1 (courbe 3)
                                               * EN: +0x4c Z of the second vector - 1 (curve 3) */
    ubiU32 ulCurve2;                          /* +0x50 */
} AGO3_tdstScrollMatUV;
R3_CHECK_OFFSET(AGO3_tdstScrollMatUV, ulCurve1, 0x3c);
R3_CHECK_OFFSET(AGO3_tdstScrollMatUV, ulCurve2, 0x50);

#define AGO3_C_ulScrollCurveZero 0
#define AGO3_C_ulScrollCurveHalf 1
#define AGO3_C_ulScrollCurveOne 2
#define AGO3_C_ulScrollCurveCustom 3

/* Courbe tirée d'un Z reçu | EN: Curve drawn from a received Z */
static void AGO3_fn_vSetScrollCurve(ubiU32 *p_ulCurve, MTH_tdxReal *p_xCustom, MTH_tdxReal xZ)
{
    if (0.0f == xZ) {
        *p_ulCurve = AGO3_C_ulScrollCurveZero;
    } else if (0.5f == xZ) {
        *p_ulCurve = AGO3_C_ulScrollCurveHalf;
    } else if (1.0f == xZ) {
        *p_ulCurve = AGO3_C_ulScrollCurveOne;
    } else {
        *p_ulCurve = AGO3_C_ulScrollCurveCustom;
        *p_xCustom = xZ - 1.0f;
    }
}

/* 0x2c280 Init__16AGO3_ScrollMatUVFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f : défilement
 * des UV du matériau d'un point (X, Y) à l'autre pendant la durée reçue ; courbes d'après les Z.
 * EN: Init__16AGO3_ScrollMatUVFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f: scrolling
 * of the material UVs from one point (X, Y) to the other during the received duration; curves according to the Z. */
void AGO3_ScrollMatUV_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                            void *p_vMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstScrollMatUV *p_stThis = (AGO3_tdstScrollMatUV *)p_vThis;
    AGO_tdstMaterial_ *p_stMaterial = (AGO_tdstMaterial_ *)p_vMaterial;
    ubiS32 lMode;

    AGO3_fn_vInitBase(&p_stThis->stPart, p_stPos1, p_stMaterial);
    p_stThis->xStartU = p_stPos1->xX;
    p_stThis->xStartV = p_stPos1->xY;
    p_stThis->xEndU = p_stPos2->xX;
    p_stThis->xEndV = p_stPos2->xY;
    p_stThis->xElapsed = 0.0f;
    p_stThis->xDuration = xSize;
    if (xSize != 0.0f) {
        p_stThis->xInvDuration = 1.0f / xSize;
    } else {
        p_stThis->xInvDuration = 1.0f;
        p_stThis->stPart.bDead = 1;
    }
    GLI_xGetMaterialTextureScrollingCoef(p_stMaterial, 0, &lMode, &p_stThis->xScrollU,
                                         &p_stThis->xScrollV);
    AGO3_fn_vSetScrollCurve(&p_stThis->ulCurve1, &p_stThis->xCustomCurve1, p_stPos1->xZ);
    AGO3_fn_vSetScrollCurve(&p_stThis->ulCurve2, &p_stThis->xCustomCurve2, p_stPos2->xZ);
}

/* ==== Fumées des poings ==================================================================================
 * EN: ==== Fist smoke ========================================================================================= */

/* En-tête commun d'AGO3_FistSmoke et d'AGO3_TurningFistSmoke : deux côtés (taille reçue positive : 0, négative :
 * 1), 50 sprites chacun
 * EN: Common header of AGO3_FistSmoke and AGO3_TurningFistSmoke: two sides (received size positive: 0, negative:
 * 1), 50 sprites each */
#define AGO3_C_ulFistNbSides 2
#define AGO3_C_ulFistNbSprites 50             /* sprites de chaque côté | EN: sprites of each side */
#define AGO3_C_ulFistSpriteMask 63            /* sic : indices pris modulo 64 (voir AGO3_FistSmoke)
                                               * EN: sic: indices taken modulo 64 (see AGO3_FistSmoke) */
/* Indice précédent / suivant d'un sprite. Original : modulo 64 (les sprites 50 à 63 du côté 1 débordent de l'objet,
 * et le parcours de Process, modulo 50, part alors au-delà). En natif, modulo 50 partout : ce débordement écrasait
 * les objets voisins du tas AGO2_MEM (table de méthodes, plantage dans AGO3_vBurryDiedParts). Même code PowerPC.
 * EN: Previous / next index of a sprite. Original: modulo 64 (sprites 50 to 63 of side 1 overflow the object,
 * and Process's traversal, modulo 50, then goes beyond). Natively, modulo 50 everywhere: this overflow
 * overwrote neighboring objects of the AGO2_MEM heap (method table, crash in AGO3_vBurryDiedParts). Same PowerPC
 * code. */
#ifdef R3_NATIVE
#define AGO3_C_ulFistLastIndex (AGO3_C_ulFistNbSprites - 1)
#define AGO3_M_FistPrev(i) ((i) == 0 ? AGO3_C_ulFistNbSprites - 1 : (i) - 1)
#define AGO3_M_FistNext(i) ((i) + 1 == AGO3_C_ulFistNbSprites ? 0 : (i) + 1)
#else
#define AGO3_C_ulFistLastIndex AGO3_C_ulFistSpriteMask
#define AGO3_M_FistPrev(i) (((i) + AGO3_C_ulFistSpriteMask) & AGO3_C_ulFistSpriteMask)
#define AGO3_M_FistNext(i) (((i) + 1) & AGO3_C_ulFistSpriteMask)
#endif
#define AGO3_C_ulFistMaxSteps 5
#define AGO3_C_xFistSpriteInitialAlpha 300.0f
#define AGO3_C_xFistSideOffset 0.02f          /* décalage latéral des anneaux, et Z de base des côtés
                                               * EN: lateral offset of the rings, and base Z of the sides */
#define AGO3_C_xFistSideZRange 0.08f
#define AGO3_C_xFistSpreadMin 0.01f           /* (AGO3_FistSmoke) écart des C_Vector
                                               * EN: (AGO3_FistSmoke) spread of the C_Vector */
#define AGO3_C_xFistSpreadZRange 0.04f
#define AGO3_C_xFistTurningSpread 0.1f        /* (AGO3_TurningFistSmoke) */
#define AGO3_C_xFistRingMin -1.1f             /* rayon d'un point d'anneau : -1,1 à 1,1
                                               * EN: radius of a ring point: -1.1 to 1.1 */
#define AGO3_C_xFistRingRange 2.2f
#define AGO3_C_xFistTurningRingMin -0.5f      /* (AGO3_TurningFistSmoke) -0,5 à 0,5
                                               * EN: (AGO3_TurningFistSmoke) -0.5 to 0.5 */

typedef struct AGO3_tdstFistSmoke {
    AGO3_tdstObject stPart;
    MTH_tdxReal xInitialSize;                 /* +0x20 (supposé) | EN: +0x20 (assumed) */
    ubiU8 aUnknown24[0x28 - 0x24];
    ubiU32 a2_ulCount[AGO3_C_ulFistNbSides];  /* +0x28 points reçus de chaque côté
                                               * EN: +0x28 points received on each side */
    ubiU32 a2_ulCurrent[AGO3_C_ulFistNbSides]; /* +0x30 prochain sprite | EN: +0x30 next sprite */
    ubiU8 aUnknown38[0x40 - 0x38];
    AGO3_tdstFSSpriteData a2_a50_stSprites[AGO3_C_ulFistNbSides][AGO3_C_ulFistNbSprites]; /* +0x40 */
} AGO3_tdstFistSmoke;

typedef struct AGO3_tdstTurningFistSmoke {
    AGO3_tdstObject stPart;
    MTH_tdxReal xInitialSize;                 /* +0x20 (supposé) | EN: +0x20 (assumed) */
    ubiU8 aUnknown24[0x28 - 0x24];
    ubiU32 a2_ulCount[AGO3_C_ulFistNbSides];  /* +0x28 */
    ubiU32 a2_ulCurrent[AGO3_C_ulFistNbSides]; /* +0x30 */
    ubiU8 aUnknown38[0x40 - 0x38];
    AGO3_tdstTFSSpriteData a2_a50_stSprites[AGO3_C_ulFistNbSides][AGO3_C_ulFistNbSprites]; /* +0x40 */
} AGO3_tdstTurningFistSmoke;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(AGO3_tdstFistSmoke) == 51264, "AGO3_tdstFistSmoke");
_Static_assert(sizeof(AGO3_tdstTurningFistSmoke) == 57264, "AGO3_tdstTurningFistSmoke");
#endif

extern AGO3_tdstCVector AGO3_g_a2_stTurningFistOrigin[AGO3_C_ulFistNbSides];
extern AGO3_tdstCVector AGO3_g_a2_stTurningFistDir[AGO3_C_ulFistNbSides];
extern ubiU32 AGO3_g_a2_ulTurningFistStarted[AGO3_C_ulFistNbSides];

/* Nombre de pas intermédiaires d'après la durée de trame : arrondi de 0,5 + AGO_g_xFrameParam / durée moteur, moins
 * 1, borné à 5 (comparaison non signée : un résultat négatif donne aussi 5)
 * EN: Number of intermediate steps from the frame duration: rounding of 0.5 + AGO_g_xFrameParam / engine duration,
 * minus 1, capped at 5 (unsigned comparison: a negative result also gives 5) */
static ubiU32 AGO3_fn_ulFistNbSteps(void)
{
    ubiU32 ulNb = (ubiU32)R3_FloatToS32(0.5f + AGO_g_xFrameParam / GAM_g_stEngineStructure.xFrameLength) - 1;

    return ulNb;
}

/* 0x2d090 Init__14AGO3_FistSmokeFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f : nouveau sprite
 * du côté choisi par le signe de la taille : anneau 0 autour du point, anneaux intermédiaires depuis le point du
 * sprite précédent, anneaux de 6 points tirés au hasard autour de la direction reçue.
 * EN: Init__14AGO3_FistSmokeFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f: new sprite
 * on the side chosen by the sign of the size: ring 0 around the point, intermediate rings from the point of the
 * previous sprite, rings of 6 points drawn at random around the received direction. */
void AGO3_FistSmoke_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                          void *p_vMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstFistSmoke *p_stThis = (AGO3_tdstFistSmoke *)p_vThis;
    AGO_tdstMaterial_ *p_stMaterial = (AGO_tdstMaterial_ *)p_vMaterial;
    ubiU32 ulSide = xSize < 0.0f;
    ubiU32 ulIndex, ulRing, j, bOther;
    AGO3_tdstFSSpriteData *p_stSprite;
    AGO3_tdstCVector stDir, stOffsetA, stOffsetB;
    MTH_tdxReal xInv, xSideX, xSideY;

    if (p_stThis->a2_ulCount[ulSide] == 0)
        AGO3_fn_vInitBase(&p_stThis->stPart, p_stPos1, p_stMaterial);

    /* sic : l'indice des sprites tourne modulo 64 alors que chaque côté n'en a que 50 : les sprites 50 à 63 du côté
     * 0 sont ceux du côté 1, et ceux du côté 1 débordent de l'objet (51 264 octets alloués). Sans doute 50 voulu.
     * EN: sic: the sprite index wraps modulo 64 although each side only has 50: sprites 50 to 63 of side
     * 0 are those of side 1, and those of side 1 overflow the object (51 264 bytes allocated). 50 probably intended. */
    ulIndex = p_stThis->a2_ulCurrent[ulSide];
    p_stSprite = &p_stThis->a2_a50_stSprites[ulSide][0] + ulIndex;
    p_stSprite->xSize = p_stThis->xInitialSize;
    p_stSprite->xAlpha = AGO3_C_xFistSpriteInitialAlpha;
    p_stSprite->stCenter.xX = p_stPos1->xX;
    p_stSprite->stCenter.xY = p_stPos1->xY;
    p_stSprite->stCenter.xZ = p_stPos1->xZ;
    for (j = 0; j < AGO3_C_ulFistNbRingPoints; j++) {
        p_stSprite->a6_a6_stRings[0][j].xX = p_stPos1->xX;
        p_stSprite->a6_a6_stRings[0][j].xY = p_stPos1->xY;
        p_stSprite->a6_a6_stRings[0][j].xZ = p_stPos1->xZ;
    }

    if (p_stThis->a2_ulCount[ulSide] != 0) {
        AGO3_tdstFSSpriteData *p_stPrev = &p_stThis->a2_a50_stSprites[ulSide][0] +
                                          (ulIndex == 0 ? AGO3_C_ulFistLastIndex : ulIndex - 1);
        MTH_tdxReal xDX, xDY, xDZ, xStep, xT;
        ubiU32 ulNb = AGO3_fn_ulFistNbSteps();

        xDX = p_stPrev->stCenter.xX - p_stPos1->xX;
        xDY = p_stPrev->stCenter.xY - p_stPos1->xY;
        xDZ = p_stPrev->stCenter.xZ - p_stPos1->xZ;
        p_stSprite->ulNbRings = ulNb;
        if (ulNb > AGO3_C_ulFistMaxSteps)
            p_stSprite->ulNbRings = AGO3_C_ulFistMaxSteps;
        xStep = 1.0f / (MTH_tdxReal)p_stSprite->ulNbRings;
        xT = xStep;
        for (ulRing = 1; ulRing < p_stSprite->ulNbRings + 1; ulRing++) {
            MTH_tdxReal xOX = xDX * xT, xOY = xDY * xT, xOZ = xDZ * xT;

            xT = xT + xStep;
            for (j = 0; j < AGO3_C_ulFistNbRingPoints; j++) {
                p_stSprite->a6_a6_stRings[ulRing][j].xX = p_stPos1->xX + xOX;
                p_stSprite->a6_a6_stRings[ulRing][j].xY = p_stPos1->xY + xOY;
                p_stSprite->a6_a6_stRings[ulRing][j].xZ = p_stPos1->xZ + xOZ;
            }
        }
    } else {
        p_stSprite->ulNbRings = 0;
    }

    /* direction normée (W = 1) et décalages latéraux des anneaux pairs (A) et impairs (B)
     * EN: normalized direction (W = 1) and lateral offsets of the even (A) and odd (B) rings */
    stDir.xX = p_stPos2->xX;
    stDir.xY = p_stPos2->xY;
    stDir.xZ = p_stPos2->xZ;
    stDir.xW = 1.0f;
    xInv = 1.0f / AGO3_fn_xNorm(stDir.xX, stDir.xY, stDir.xZ);
    stDir.xX = stDir.xX * xInv;
    stDir.xY = stDir.xY * xInv;
    stDir.xZ = stDir.xZ * xInv;
    xSideX = AGO3_C_xFistSideOffset * stDir.xX;
    xSideY = AGO3_C_xFistSideOffset * stDir.xY;
    stOffsetA.xX = xSideY;
    stOffsetA.xY = -xSideX;
    stOffsetA.xZ = AGO3_fn_xRandom(AGO3_C_xFistSideOffset, AGO3_C_xFistSideZRange);
    stOffsetB.xX = -xSideY;
    stOffsetB.xY = xSideX;
    xSideX = AGO3_C_xFistSpreadMin * stDir.xX;
    xSideY = AGO3_C_xFistSpreadMin * stDir.xY;
    p_stSprite->a2_stSides[0].xX = xSideY;
    p_stSprite->a2_stSides[0].xY = -xSideX;
    stOffsetB.xZ = AGO3_fn_xRandom(AGO3_C_xFistSideOffset, AGO3_C_xFistSideZRange);
    p_stSprite->a2_stSides[0].xZ = AGO3_fn_xRandom(AGO3_C_xFistSpreadMin, AGO3_C_xFistSpreadZRange);
    p_stSprite->a2_stSides[1].xX = -xSideY;
    p_stSprite->a2_stSides[1].xY = xSideX;
    p_stSprite->a2_stSides[1].xZ = p_stSprite->a2_stSides[0].xZ;

    /* points des anneaux : direction × rayon au hasard + décalage alterné
     * EN: ring points: direction × random radius + alternating offset */
    bOther = 0;
    for (ulRing = 0; ulRing < p_stSprite->ulNbRings + 1; ulRing++) {
        for (j = 0; j < AGO3_C_ulFistNbRingPoints; j++) {
            AGO3_tdstCVector stPoint = stDir;
            AGO3_tdstCVector *p_stOffset;
            MTH_tdxReal xRadius = AGO3_fn_xRandom(AGO3_C_xFistRingMin, AGO3_C_xFistRingRange);

            stPoint.xX = stPoint.xX * xRadius;
            stPoint.xY = stPoint.xY * xRadius;
            stPoint.xZ = stPoint.xZ * xRadius;
            p_stOffset = bOther == 0 ? &stOffsetA : &stOffsetB;
            stPoint.xX = stPoint.xX + p_stOffset->xX;
            stPoint.xY = stPoint.xY + p_stOffset->xY;
            stPoint.xZ = stPoint.xZ + p_stOffset->xZ;
            p_stSprite->a6_a6_stRings[ulRing][j].xX = p_stPos1->xX + stPoint.xX;
            p_stSprite->a6_a6_stRings[ulRing][j].xY = p_stPos1->xY + stPoint.xY;
            p_stSprite->a6_bBelow[ulRing] = stPoint.xZ < 0.0f;
            p_stSprite->a6_a6_stRings[ulRing][j].xZ = p_stPos1->xZ + stPoint.xZ;
        }
        bOther ^= 1;
    }

    p_stThis->a2_ulCurrent[ulSide] = p_stThis->a2_ulCurrent[ulSide] + 1;
    if (p_stThis->a2_ulCurrent[ulSide] == AGO3_C_ulFistLastIndex + 1)
        p_stThis->a2_ulCurrent[ulSide] = 0;
    p_stThis->a2_ulCount[ulSide] = p_stThis->a2_ulCount[ulSide] + 1;
}

/* 0x2deb0 Init__21AGO3_TurningFistSmokeFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f : comme
 * AGO3_FistSmoke, mais le point et la direction du premier Init de chaque côté sont gardés et imposés aux suivants
 * (les vecteurs de l'appelant sont réécrits) ; un seul anneau, points intermédiaires dans a5_stSteps.
 * EN: Init__21AGO3_TurningFistSmokeFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f: like
 * AGO3_FistSmoke, but the point and direction of the first Init of each side are kept and imposed on the following
 * ones (the caller's vectors are rewritten); a single ring, intermediate points in a5_stSteps. */
void AGO3_TurningFistSmoke_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                                 void *p_vMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstTurningFistSmoke *p_stThis = (AGO3_tdstTurningFistSmoke *)p_vThis;
    AGO_tdstMaterial_ *p_stMaterial = (AGO_tdstMaterial_ *)p_vMaterial;
    ubiU32 ulSide = xSize < 0.0f;
    ubiU32 ulIndex, j;
    AGO3_tdstTFSSpriteData *p_stSprite;
    AGO3_tdstCVector stDir, stOffsetA, stOffsetB;
    MTH_tdxReal xInv, xSideX, xSideY;

    if (p_stThis->a2_ulCount[ulSide] == 0) {
        AGO3_fn_vInitBase(&p_stThis->stPart, p_stPos1, p_stMaterial);
        AGO3_g_a2_ulTurningFistStarted[ulSide] = 1;
        AGO3_g_a2_stTurningFistOrigin[ulSide].xX = p_stThis->stPart.stPosition.xX;
        AGO3_g_a2_stTurningFistOrigin[ulSide].xY = p_stThis->stPart.stPosition.xY;
        AGO3_g_a2_stTurningFistOrigin[ulSide].xZ = p_stThis->stPart.stPosition.xZ;
        AGO3_g_a2_stTurningFistOrigin[ulSide].xW = p_stThis->stPart.xPositionW;
        AGO3_g_a2_stTurningFistDir[ulSide].xX = p_stPos2->xX;
        AGO3_g_a2_stTurningFistDir[ulSide].xY = p_stPos2->xY;
        AGO3_g_a2_stTurningFistDir[ulSide].xZ = p_stPos2->xZ;
    } else {
        p_stPos1->xX = AGO3_g_a2_stTurningFistOrigin[ulSide].xX;
        p_stPos1->xY = AGO3_g_a2_stTurningFistOrigin[ulSide].xY;
        p_stPos1->xZ = AGO3_g_a2_stTurningFistOrigin[ulSide].xZ;
        p_stPos2->xX = AGO3_g_a2_stTurningFistDir[ulSide].xX;
        p_stPos2->xY = AGO3_g_a2_stTurningFistDir[ulSide].xY;
        p_stPos2->xZ = AGO3_g_a2_stTurningFistDir[ulSide].xZ;
    }

    /* sic : indices modulo 64 pour 50 sprites par côté, comme AGO3_FistSmoke
     * EN: sic: indices modulo 64 for 50 sprites per side, like AGO3_FistSmoke */
    ulIndex = p_stThis->a2_ulCurrent[ulSide];
    p_stSprite = &p_stThis->a2_a50_stSprites[ulSide][0] + ulIndex;
    p_stSprite->xSize = p_stThis->xInitialSize;
    p_stSprite->xAlpha = AGO3_C_xFistSpriteInitialAlpha;
    p_stSprite->stCenter.xX = p_stPos1->xX;
    p_stSprite->stCenter.xY = p_stPos1->xY;
    p_stSprite->stCenter.xZ = p_stPos1->xZ;

    if (p_stThis->a2_ulCount[ulSide] != 0) {
        AGO3_tdstTFSSpriteData *p_stPrev = &p_stThis->a2_a50_stSprites[ulSide][0] +
                                           AGO3_M_FistPrev(ulIndex);
        MTH_tdxReal xStep, xT;
        ubiU32 ulNb = AGO3_fn_ulFistNbSteps(), i;

        p_stSprite->ulNbSteps = ulNb;
        if (ulNb > AGO3_C_ulFistMaxSteps)
            p_stSprite->ulNbSteps = AGO3_C_ulFistMaxSteps;
        xStep = 1.0f / (MTH_tdxReal)(p_stSprite->ulNbSteps + 1);
        xT = xStep;
        for (i = 0; i < p_stSprite->ulNbSteps; i++) {
            MTH_tdxReal xFrom;

            xFrom = p_stPos1->xX;
            p_stSprite->a5_stSteps[i].xX = R3_FMA(xT, p_stPrev->stCenter.xX - xFrom, xFrom);
            xFrom = p_stPos1->xY;
            p_stSprite->a5_stSteps[i].xY = R3_FMA(xT, p_stPrev->stCenter.xY - xFrom, xFrom);
            xFrom = p_stPos1->xZ;
            p_stSprite->a5_stSteps[i].xZ = R3_FMA(xT, p_stPrev->stCenter.xZ - xFrom, xFrom);
            xT = xT + xStep;
        }
    }

    stDir.xX = p_stPos2->xX;
    stDir.xY = p_stPos2->xY;
    stDir.xZ = p_stPos2->xZ;
    stDir.xW = 1.0f;
    xInv = 1.0f / AGO3_fn_xNorm(stDir.xX, stDir.xY, stDir.xZ);
    stDir.xX = stDir.xX * xInv;
    stDir.xY = stDir.xY * xInv;
    stDir.xZ = stDir.xZ * xInv;
    xSideX = AGO3_C_xFistSideOffset * stDir.xX;
    xSideY = AGO3_C_xFistSideOffset * stDir.xY;
    stOffsetA.xX = xSideY;
    stOffsetA.xY = -xSideX;
    stOffsetA.xZ = AGO3_fn_xRandom(AGO3_C_xFistSideOffset, AGO3_C_xFistSideZRange);
    stOffsetB.xX = -xSideY;
    stOffsetB.xY = xSideX;
    xSideX = AGO3_C_xFistTurningSpread * stDir.xX;
    xSideY = AGO3_C_xFistTurningSpread * stDir.xY;
    p_stSprite->a2_stSides[0].xX = xSideX;
    p_stSprite->a2_stSides[0].xY = xSideY;
    stOffsetB.xZ = AGO3_fn_xRandom(AGO3_C_xFistSideOffset, AGO3_C_xFistSideZRange);
    p_stSprite->a2_stSides[0].xZ = AGO3_fn_xRandom(AGO3_C_xFistSpreadMin, AGO3_C_xFistSpreadZRange);
    p_stSprite->a2_stSides[1].xX = xSideX;
    p_stSprite->a2_stSides[1].xY = xSideY;
    p_stSprite->a2_stSides[1].xZ = p_stSprite->a2_stSides[0].xZ;

    for (j = 0; j < AGO3_C_ulFistNbRingPoints; j++) {
        AGO3_tdstCVector stPoint = stDir;
        AGO3_tdstCVector *p_stOffset;
        MTH_tdxReal xRadius = AGO3_C_xFistTurningRingMin + (MTH_tdxReal)rand() / AGO3_C_xRandMax;

        stPoint.xX = stPoint.xX * xRadius;
        stPoint.xY = stPoint.xY * xRadius;
        stPoint.xZ = stPoint.xZ * xRadius;
        p_stOffset = (j & 1) == 0 ? &stOffsetA : &stOffsetB;
        stPoint.xX = stPoint.xX + p_stOffset->xX;
        stPoint.xY = stPoint.xY + p_stOffset->xY;
        stPoint.xZ = stPoint.xZ + p_stOffset->xZ;
        p_stSprite->a6_stRing[j].xX = p_stPos1->xX + stPoint.xX;
        p_stSprite->a6_stRing[j].xY = p_stPos1->xY + stPoint.xY;
        p_stSprite->a6_bBelow[j] = stPoint.xZ < 0.0f;
        p_stSprite->a6_stRing[j].xZ = p_stPos1->xZ + stPoint.xZ;
    }

    p_stThis->a2_ulCurrent[ulSide] = AGO3_M_FistNext(p_stThis->a2_ulCurrent[ulSide]);
    p_stThis->a2_ulCount[ulSide] = p_stThis->a2_ulCount[ulSide] + 1;
}

/* ==== AGO3_WaveEnvelopedFist ============================================================================= */

#define AGO3_C_lWaveFistColorBase 150         /* chaque composante : 150 - (valeur selon la taille)
                                               * EN: each component: 150 - (value according to size) */
#define AGO3_C_ulWaveFistAlpha 0xFF000000u
#define AGO3_C_xWaveFistBlueScale 92.5f
#define AGO3_C_xWaveFistRedScale 21.5f
#define AGO3_C_xWaveFistGreenA 25.0f
#define AGO3_C_xWaveFistGreenB 59.0f

/* 0x2f780 Init__22AGO3_WaveEnvelopedFistFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f : nouvelle
 * entrée du côté choisi par le signe de la taille (|taille| : teinte entre deux couleurs) ; au premier point du
 * côté, base posée et couleur additive appliquée au matériau.
 * EN: Init__22AGO3_WaveEnvelopedFistFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f: new
 * entry on the side chosen by the sign of the size (|size|: hue between two colors); at the first point of the
 * side, base set and additive color applied to the material. */
void AGO3_WaveEnvelopedFist_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                                  void *p_vMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstWaveEnvelopedFist *p_stThis = (AGO3_tdstWaveEnvelopedFist *)p_vThis;
    AGO_tdstMaterial_ *p_stMaterial = (AGO_tdstMaterial_ *)p_vMaterial;
    ubiU32 ulSide;
    ubiS32 lBlue, lRed, lGreen;
    MTH_tdxReal xInvSize;
    AGO3_tdstWaveFistEntry *p_stEntry;

    if (xSize < 0.0f) {
        xSize = -xSize;
        ulSide = 1;
    } else {
        ulSide = 0;
    }
    /* copie composante par composante, dans l'ordre de l'original (le point peut recouvrir l'objet)
     * EN: component-by-component copy, in the original's order (the point may overlap the object) */
    p_stThis->a2_stLastPosition[ulSide].xX = p_stPos1->xX;
    p_stThis->a2_stLastPosition[ulSide].xY = p_stPos1->xY;
    p_stThis->a2_stLastPosition[ulSide].xZ = p_stPos1->xZ;
    if (p_stThis->a2_ulCount[ulSide] == 0) {
        AGO3_fn_vInitBase(&p_stThis->stPart, p_stPos1, p_stMaterial);
        GLI_fn_vApplyAddColorToMaterial(p_stMaterial);
    }

    p_stEntry = &p_stThis->a2_a64_stEntries[ulSide][p_stThis->a2_ulCurrent[ulSide]];
    xInvSize = 1.0f - xSize;
    lBlue = R3_FloatToS32(AGO3_C_xWaveFistBlueScale * xSize);
    lRed = R3_FloatToS32(AGO3_C_xWaveFistRedScale * xInvSize);
    lGreen = R3_FloatToS32(R3_FMA(AGO3_C_xWaveFistGreenA, xInvSize, AGO3_C_xWaveFistGreenB * xSize));
    p_stThis->a2_ulColor[ulSide] = ((ubiU32)(AGO3_C_lWaveFistColorBase - lRed) << 16 | AGO3_C_ulWaveFistAlpha) |
                                   (ubiU32)(AGO3_C_lWaveFistColorBase - lGreen) << 8 |
                                   (ubiU32)(AGO3_C_lWaveFistColorBase - lBlue);
    p_stEntry->xSize = p_stThis->xInitialSize;
    p_stEntry->xAlpha = AGO3_C_xFistSpriteInitialAlpha;
    p_stEntry->stPosition.xX = p_stPos1->xX;
    p_stEntry->stPosition.xY = p_stPos1->xY;
    p_stEntry->stPosition.xZ = p_stPos1->xZ;
    AGO_Define_OrthogonalVectors(p_stPos2, &p_stEntry->stOrtho1, &p_stEntry->stOrtho2);
    p_stEntry->ulNbSteps = 0;
    p_stThis->a2_ulCurrent[ulSide] = (p_stThis->a2_ulCurrent[ulSide] + 1) & (AGO3_C_ulWaveFistNbEntries - 1);
    p_stThis->a2_ulCount[ulSide] = p_stThis->a2_ulCount[ulSide] + 1;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
MTH_tdxReal AGO3_g_a2_a5_stScoreDigitPos[AGO3_C_ulScoreNbRows][AGO3_C_ulScoreMaxDigits][2];   /* données+0x169448 */
ubiU32 AGO3_g_a2_a5_ulScoreDigits[AGO3_C_ulScoreNbRows][AGO3_C_ulScoreMaxDigits];   /* données+0x1694a8 */
MTH_tdxReal AGO3_g_a2_a5_xScoreRollingDigits[AGO3_C_ulScoreNbRows][AGO3_C_ulScoreMaxDigits];   /* données+0x1693a8 */
MTH_tdxReal AGO3_g_a2_a5_xScoreRemainingDigits[AGO3_C_ulScoreNbRows][AGO3_C_ulScoreMaxDigits];   /* données+0x1693d0 */
MTH_tdxReal AGO3_g_a2_stScoreDigitSize[AGO3_C_ulScoreNbRows][2];   /* données+0x169410 */
AGO3_tdstCVector AGO3_g_a2_stTurningFistDir[AGO3_C_ulFistNbSides];   /* données+0x169540 */
AGO3_tdstCVector AGO3_g_a2_stTurningFistOrigin[AGO3_C_ulFistNbSides];   /* données+0x169510 */
ubiU32 AGO3_g_a2_ulTurningFistStarted[AGO3_C_ulFistNbSides];   /* données+0x169570 */
MTH_tdxReal AGO3_g_a2_xScoreRollRatio[AGO3_C_ulScoreNbRows];   /* données+0x169388 */
MTH_tdxReal AGO3_g_a2_xScoreRollSpeed[AGO3_C_ulScoreNbRows];   /* données+0x169398 */
MTH_tdxReal AGO3_g_a2_xScoreRollTotal[AGO3_C_ulScoreNbRows];   /* données+0x169390 */
MTH_tdxReal AGO3_g_a2_xScoreRowRolling[AGO3_C_ulScoreNbRows];   /* données+0x1693a0 */
MTH_tdxReal AGO3_g_a2_xScoreRowY[AGO3_C_ulScoreNbRows];   /* données+0x169378 */
MTH_tdxReal AGO3_g_a2_xScoreModeThreshold[2] = {0x1.0000000000000p+1f, 0x1.0000000000000p+2f};   /* données+0xafe0 */
MTH_tdxReal AGO3_g_a4_xScoreBackgroundRect[4];   /* données+0x169360 */
MTH_tdxReal AGO3_g_a4_xScoreIconSize[4];   /* données+0x169438 */
MTH_tdxReal AGO3_g_a4_xScoreModeAmplitude[4] = {0, 0x1.0000000000000p-1f, 0x1.6666660000000p-1f,
                                               0x1.0000000000000p+0f};   /* données+0xafd0 */
MTH_tdxReal AGO3_g_a6_xScoreIconOffset[6];   /* données+0x169420 */
ubiU32 AGO3_g_bDigitalScoreVisible = 0x1u;   /* données+0xafc8 */
ubiU32 AGO3_g_bScoreRow1Visible;   /* données+0xafcc */
MTH3D_tdstVector AGO3_g_stChainLastPoint;   /* données+0x1694fc */
ubiU32 AGO3_g_ulScoreIconIndex = 0x1u;   /* données+0xafe8 */
ubiU32 AGO3_g_ulScoreRow1State;   /* données+0x169404 */
ubiU32 AGO3_g_bScoreFrozen;   /* données+0x1694a0 */
MTH_tdxReal AGO3_g_xScoreIconPhase;   /* données+0x169358 */
MTH_tdxReal AGO3_g_xScoreIconTimer;   /* données+0x169370 */
MTH_tdxReal AGO3_g_xScoreRollTime;   /* données+0x169380 */
MTH_tdxReal AGO3_g_xScoreRow1Timer;   /* données+0x169408 */
MTH_tdxReal AGO3_g_xScoreScale;   /* données+0x169498 */
MTH_tdxReal AGO3_g_xScoreSizeReference;   /* données+0x169400 */
MTH_tdxReal AGO3_g_xScoreRow1InvDuration;   /* données+0x1693f8 */
MTH_tdxReal AGO3_g_xScoreRow1Duration;   /* données+0x1693fc */
#endif /* R3_NATIVE */
