/*
 * ago_v12.c — AGO, AGO2, AGO3, vague 12 (lot ago_fx) : création des triangles du monde et des particules AGO2,
 * lumière AGO de test (vide), ajout d'un effet AGO3. Globales : src/ago/globals.tsv.
 * EN: ago_v12.c — AGO, AGO2, AGO3, wave 12 (ago_fx batch): creation of the world triangles and AGO2 particles,
 * AGO test light (empty), adding an AGO3 effect. Globals: src/ago/globals.tsv.
 */
#include "ago.h"
#include "../platform/r3_port.h"

extern ubiU32 AGO_g_ulNbTriangles;
extern AGO_tdstTriangle AGO_g_a_stTriangles[AGO_C_ulMaxTriangles];
extern ubiU32 AGO_g_ulTriangleTimeStamp;
extern ubiU32 AGO2_g_ulNbParts;
extern AGO2_tdstTypeDesc AGO2_g_a_stTypes[AGO2_C_ulNbTypes];
extern AGO2_tdstPart AGO2_g_a_stParts[];
extern MTH_tdxReal GLI_g_xCurrentTime;

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature.
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation. */
static ubiU32 AGO_fn_ulFloatToU32(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* ==== AGO : triangles du monde ============================================================================
 * EN: ==== AGO: world triangles ================================================================================ */

#define AGO_C_xTriangleAlphaInit 255.0f

/* 0xb110 : nouveau triangle (le plus ancien, d'après sa date, est remplacé quand les 200 sont pris) : trois points,
 * six réels, matériau, septième réel converti en entier non signé ; seul le bit AGO_C_ulTriangleFlagCopied des
 * drapeaux est repris
 * EN: new triangle (the oldest, by its date, is replaced when the 200 are taken): three points,
 * six floats, material, seventh float converted to unsigned integer; only the AGO_C_ulTriangleFlagCopied bit
 * of the flags is kept */
void AGO_vCreateTriangle(float *p_xA, float *p_xB, float *p_xC, void *p_vMaterial, float x1, float x2, float x3,
                         float x4, float x5, float x6, float x7, ubiU32 ulFlags)
{
    AGO_tdstTriangle *p_stTriangle;

    if (AGO_g_ulNbTriangles == AGO_C_ulMaxTriangles) {
        ubiU32 ulOldest = 0, ulOldestStamp = AGO_g_a_stTriangles[0].ulTimeStamp, i;

        for (i = 0; i < AGO_C_ulMaxTriangles; i++) {
            if (AGO_g_a_stTriangles[i].ulTimeStamp < ulOldestStamp) {
                ulOldestStamp = AGO_g_a_stTriangles[i].ulTimeStamp;
                ulOldest = i;
            }
        }
        p_stTriangle = &AGO_g_a_stTriangles[ulOldest];
    } else {
        p_stTriangle = &AGO_g_a_stTriangles[AGO_g_ulNbTriangles++];
    }
    p_stTriangle->ulTimeStamp = AGO_g_ulTriangleTimeStamp;
    /* coordonnées recopiées dans l'ordre de l'original : les X des trois points, puis les Y, puis les Z
     * EN: coordinates copied in the order of the original: the X of the three points, then the Y, then the Z */
    p_stTriangle->a_stPoints[0].xX = p_xA[0];
    p_stTriangle->a_stPoints[1].xX = p_xB[0];
    p_stTriangle->a_stPoints[2].xX = p_xC[0];
    p_stTriangle->a_stPoints[0].xY = p_xA[1];
    p_stTriangle->a_stPoints[1].xY = p_xB[1];
    p_stTriangle->a_stPoints[2].xY = p_xC[1];
    p_stTriangle->a_stPoints[0].xZ = p_xA[2];
    p_stTriangle->a_stPoints[1].xZ = p_xB[2];
    p_stTriangle->a_stPoints[2].xZ = p_xC[2];
    p_stTriangle->a_xParams[0] = x1;
    p_stTriangle->a_xParams[1] = x2;
    p_stTriangle->a_xParams[2] = x3;
    p_stTriangle->a_xParams[3] = x4;
    p_stTriangle->a_xParams[4] = x5;
    p_stTriangle->a_xParams[5] = x6;
    p_stTriangle->xAlpha = AGO_C_xTriangleAlphaInit;
    p_stTriangle->p_vMaterial = p_vMaterial;
    p_stTriangle->ulParam7 = AGO_fn_ulFloatToU32(x7);
    p_stTriangle->ulFlags = 0;
    if (ulFlags & AGO_C_ulTriangleFlagCopied)
        p_stTriangle->ulFlags |= AGO_C_ulTriangleFlagCopied;
}

/* 0xebeb0 : lumière AGO de test : vide dans cette version | EN: AGO test light: empty in this version */
void TestAddAGOLight(ubiU32 ulParam, MTH3D_tdstVector *p_stPos, float *p_xColor, float xRadius)
{
    (void)ulParam;
    (void)p_stPos;
    (void)p_xColor;
    (void)xRadius;
}

/* ==== AGO2 : création d'une particule =====================================================================
 * EN: ==== AGO2: creating a particle =========================================================================== */

#define AGO2_C_ulMaxParts 300
#define AGO2_C_xInitZValue 1.0f
#define AGO2_C_xInitAlpha 255.0f
#define AGO2_C_xInitFadeSpeed 100.0f
#define AGO2_C_xInitShrinkSpeed 1.0f
#define AGO2_C_xInitLowerZLimit 0.0f

/* 0x21140 : particule AGO2 du type ulType (300 au plus) : remise à zéro, heure de création, positions de départ et
 * d'arrivée (V1, V2), matériaux, fonctions de rappel du type, objet, valeurs par défaut ; puis le créateur du type
 * la remplit et rend non nul si elle est gardée (alors seulement le compte augmente). Rend la particule, ou NULL si
 * le tableau est plein, le type hors table ou incomplet (affichage, traitement ou création absent).
 * EN: AGO2 particle of type ulType (300 at most): zeroed, creation time, start and end positions
 * (V1, V2), materials, callbacks of the type, object, default values; then the creator of the type
 * fills it and returns nonzero if it is kept (only then does the count increase). Returns the particle, or NULL
 * if the array is full, the type out of table or incomplete (display, processing or creation missing). */
AGO2_tdstPart *AGO2_vCreatePart(ubiU32 ulType, AGO_V4D *p_stV1, AGO_V4D *p_stV2, AGO_V4D *p_stV3, AGO_V4D *p_stV4,
                                AGO_V4D *p_stV5, AGO_V4D *p_stV6, void *p_vParam1, void *p_vParam2, float xParam1,
                                float xParam2, float xParam3, float xParam4, HIE_tdstSuperObject *hSO,
                                ubiU32 ulParam)
{
    AGO2_tdstTypeDesc *p_stType;
    AGO2_tdstPart *p_stPart;

    if (AGO2_g_ulNbParts == AGO2_C_ulMaxParts || ulType >= AGO2_C_ulNbTypes)
        return NULL;
    p_stType = &AGO2_g_a_stTypes[ulType];
    if (p_stType->p_fnDisplay == NULL || p_stType->p_fnProcess == NULL || p_stType->p_fnCreate == NULL)
        return NULL;
    p_stPart = &AGO2_g_a_stParts[AGO2_g_ulNbParts];
    memset(p_stPart, 0, sizeof(AGO2_tdstPart));
    p_stPart->ulFlags = 0;
    p_stPart->ulSpriteFlags = AGO_fn_ulFloatToU32(GLI_g_xCurrentTime);   /* +0x28 : heure de création
                                                                          * EN: +0x28: creation time */
    p_stPart->xZValue = AGO2_C_xInitZValue;
    p_stPart->ulType = ulType;
    p_stPart->stPosition.xX = p_stV1->xX;
    p_stPart->stPosition.xY = p_stV1->xY;
    p_stPart->stPosition.xZ = p_stV1->xZ;
    R3_CopyWord(&p_stPart->ulPositionW, &p_stV1->xW);
    p_stPart->stEnd.xX = p_stV2->xX;
    p_stPart->stEnd.xY = p_stV2->xY;
    p_stPart->stEnd.xZ = p_stV2->xZ;
    R3_CopyWord(&p_stPart->ulEndW, &p_stV2->xW);
    p_stPart->p_stMaterial = (AGO_tdstMaterial_ *)p_vParam1;
    p_stPart->p_vMaterial2 = p_vParam2;
    p_stPart->a_p_vCallbacks[0] = (void *)p_stType->p_fnDisplay;
    p_stPart->a_p_vCallbacks[1] = (void *)p_stType->p_fnProcess;
    p_stPart->a_p_vCallbacks[2] = (void *)p_stType->p_fnFade;
    p_stPart->a_p_vCallbacks[3] = (void *)p_stType->p_fnShrink;
    p_stPart->hSuperObject = hSO;
    p_stPart->xFadeSpeed = AGO2_C_xInitFadeSpeed;
    p_stPart->xShrinkSpeed = AGO2_C_xInitShrinkSpeed;
    p_stPart->xAlpha = AGO2_C_xInitAlpha;
    p_stPart->xLowerZLimit = AGO2_C_xInitLowerZLimit;
    p_stPart->ulChannel = 0;
    if ((ubiU8)p_stType->p_fnCreate(ulType, p_stPart, p_stV1, p_stV2, p_stV3, p_stV4, p_stV5, p_stV6, p_vParam1,
                                    p_vParam2, xParam1, xParam2, xParam3, xParam4, hSO, ulParam) != 0)
        AGO2_g_ulNbParts++;
    return p_stPart;
}

/* ==== AGO3 : ajout d'un effet objet (classe C++) =========================================================
 * EN: ==== AGO3: adding an object effect (C++ class) =========================================================== */

extern ubiU32 AGO3_g_a_ulPartHandles[AGO3_C_ulMaxParts];
extern ubiU32 AGO3_g_ulNbParts;
extern ubiU32 AGO3_g_ulLastHandle;
extern ubiU32 AGO3_g_bReInitInProgress;
extern ubiU32 AGO3_g_ulReInitId;
extern ubiU32 AGO3_g_ulTransitionHandle;
extern AGO3_tdstDigitalScoreSlot AGO3_g_stDigitalScore;
extern ubiS8 AGO_g_bUseCustomIconUVs;
extern MTH_tdxReal AGO_g_a2_xIconUV1[3];
extern MTH_tdxReal AGO_g_xCustomIconParam;
extern ubiU32 AGO3_g_a10_ulSphericalRadianceHandles[10];
extern ubiU32 AGO3_g_ulSwirlingBubblesHandle;
extern ubiU32 AGO3_g_ulFistSmokeHandle;
extern void *AGO3_g_p_vTurningFistSmoke;
extern ubiU32 AGO3_g_ulWaveEnvelopedFistHandle;
extern ubiU32 AGO3_g_ulWaveEnvelopedFist2Handle;
extern ubiU32 AGO3_g_ulUnknown169580;
extern ubiU32 AGO3_g_ulLinkChainComputingHandle;
extern MTH_tdxReal AGO3_g_xScoreSizeReference;
extern MTH_tdxReal AGO3_g_xScoreRow1InvDuration;
extern MTH_tdxReal AGO3_g_xScoreRow1Duration;
extern ubiU32 AGO3_g_bScoreFrozen;
extern char AGO3_g_szTransitionDots[];

/* Tables des méthodes virtuelles des classes AGO3 (données du fragment ; le constructeur pose d'abord celle de la
 * base AGO3_Part, puis celle de la classe)
 * EN: Virtual method tables of the AGO3 classes (fragment data; the constructor first sets that of the
 * AGO3_Part base, then that of the class) */
extern AGO3_tdstVTable AGO3_g_stVtblPart;
extern AGO3_tdstVTable AGO3_g_stVtblSimpleSparks;
extern AGO3_tdstVTable AGO3_g_stVtblGrowingUVAnimatedFireBall;
extern AGO3_tdstVTable AGO3_g_stVtblTarget;
extern AGO3_tdstVTable AGO3_g_stVtblBeamWithUVs;
extern AGO3_tdstVTable AGO3_g_stVtblGrowingUVAnimatedFireBallMoving;
extern AGO3_tdstVTable AGO3_g_stVtblWaveEnvelopedFist;
extern AGO3_tdstVTable AGO3_g_stVtblShootSmoke;
extern AGO3_tdstVTable AGO3_g_stVtblWaveEnvelopedFist2;
extern AGO3_tdstVTable AGO3_g_stVtblTurningFistSmoke;
extern AGO3_tdstVTable AGO3_g_stVtblFistSmoke;
extern AGO3_tdstVTable AGO3_g_stVtblSpriteDurationFade;
extern AGO3_tdstVTable AGO3_g_stVtblSpriteZoom;
extern AGO3_tdstVTable AGO3_g_stVtblScrollMatUV;
extern AGO3_tdstVTable AGO3_g_stVtblChain;
extern AGO3_tdstVTable AGO3_g_stVtblSmoke;
extern AGO3_tdstVTable AGO3_g_stVtblCanRipple;
extern AGO3_tdstVTable AGO3_g_stVtblSwirlingBubbles;
extern AGO3_tdstVTable AGO3_g_stVtblLightExplosion;
extern AGO3_tdstVTable AGO3_g_stVtblScoreDisplay;
extern AGO3_tdstVTable AGO3_g_stVtblDigitalScoreDisplay;
extern AGO3_tdstVTable AGO3_g_stVtblSnowboardSnowEffect;
extern AGO3_tdstVTable AGO3_g_stVtblSpriteDurationFade2;
extern AGO3_tdstVTable AGO3_g_stVtblOrientedTarget;
extern AGO3_tdstVTable AGO3_g_stVtblTransition;
extern AGO3_tdstVTable AGO3_g_stVtblLinkChainComputing;

ubiU32 AGO2_MEM_Alloc(ubiU32 ulSize);

/* Méthodes C++ des classes AGO3 (non recompilées : noms décorés ; this en premier paramètre, invisible dans le nom
 * décoré : les raccords du banc ne déplacent aucun registre, le réel vient après les entiers)
 * EN: C++ methods of the AGO3 classes (not rewritten: mangled names; this as first parameter, invisible in the
 * mangled name: the test bench glue moves no register, the float comes after the integers) */
#define AGO3_M_INIT_PARAMS                                                                                         \
    void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2, void *p_stMaterial, MTH_tdxReal xSize
/* constructeurs et destructeurs des éléments des tableaux construits par __construct_array : ago.h
 * EN: constructors and destructors of the elements of the arrays built by __construct_array: ago.h */

/* Types d'effets AGO3 (premier paramètre d'AGO3_vAddPart) | EN: AGO3 effect types (first parameter of AGO3_vAddPart) */
#define AGO3_C_ulTypePart 1
#define AGO3_C_ulTypeSimpleSparks 2
#define AGO3_C_ulTypeGrowingUVAnimatedFireBall 4
#define AGO3_C_ulTypeTarget 5
#define AGO3_C_ulTypeReset169580 6
#define AGO3_C_ulTypeBeamWithUVs 9
#define AGO3_C_ulTypeGrowingUVAnimatedFireBallMoving 10
#define AGO3_C_ulTypeWaveEnvelopedFist 12
#define AGO3_C_ulTypeShootSmoke 13
#define AGO3_C_ulTypeWaveEnvelopedFist2 14
#define AGO3_C_ulTypeTurningFistSmoke 15
#define AGO3_C_ulTypeFistSmoke 16
#define AGO3_C_ulTypeSpriteDurationFade 17
#define AGO3_C_ulTypeSpriteZoom 18
#define AGO3_C_ulTypeScrollMatUV 19
#define AGO3_C_ulTypeChain 20
#define AGO3_C_ulTypeSmoke 21
#define AGO3_C_ulTypeHurricaneUpper 22
#define AGO3_C_ulTypeCanRipple 23
#define AGO3_C_ulTypeSwirlingBubbles 24
#define AGO3_C_ulTypeSphericalRadiance 25
#define AGO3_C_ulTypeLightExplosion 26
#define AGO3_C_ulTypeScoreDisplay 27
#define AGO3_C_ulTypeDigitalScore0 28
#define AGO3_C_ulTypeDigitalScore1 29
#define AGO3_C_ulTypeSnowboardSnowEffect 30
#define AGO3_C_ulTypeSpriteDurationFade2 31
#define AGO3_C_ulTypeCustomRipple 32
#define AGO3_C_ulTypeOrientedTarget 33
#define AGO3_C_ulTypeTransition 34
#define AGO3_C_ulTypeLinkChainComputing 999

/* Tailles des objets (octets, disposition de la version Mac : blocs AGO2_MEM)
 * EN: Object sizes (bytes, layout of the Mac version: AGO2_MEM blocks) */
#define AGO3_C_ulSizePart 32
#define AGO3_C_ulSizeSimpleSparks 48
#define AGO3_C_ulSizeGrowingUVAnimatedFireBall 52
#define AGO3_C_ulSizeTarget 40
#define AGO3_C_ulSizeBeamWithUVs 56
#define AGO3_C_ulSizeGrowingUVAnimatedFireBallMoving 68
#define AGO3_C_ulSizeWaveEnvelopedFist 21596
#define AGO3_C_ulSizeShootSmoke 396
#define AGO3_C_ulSizeTurningFistSmoke 57264
#define AGO3_C_ulSizeFistSmoke 51264
#define AGO3_C_ulSizeSpriteDurationFade 72
#define AGO3_C_ulSizeSpriteZoom 56
#define AGO3_C_ulSizeScrollMatUV 84
#define AGO3_C_ulSizeChain 108
#define AGO3_C_ulSizeSmoke 480
#define AGO3_C_ulSizeHurricaneUpper 1172
#define AGO3_C_ulSizeCanRipple 144
#define AGO3_C_ulSizeSwirlingBubbles 18512
#define AGO3_C_ulSizeSphericalRadiance 1352
#define AGO3_C_ulSizeLightExplosion 1296
#define AGO3_C_ulSizeScoreDisplay 60
#define AGO3_C_ulSizeDigitalScoreDisplay 92
#define AGO3_C_ulSizeSnowboardSnowEffect 2440
#define AGO3_C_ulSizeSpriteDurationFade2 72
#define AGO3_C_ulSizeCustomRipple 1936
#define AGO3_C_ulSizeOrientedTarget 100
#define AGO3_C_ulSizeTransition 112
#define AGO3_C_ulSizeLinkChainComputing 1892
#ifdef R3_NATIVE
/* natif : les 25 étages de la tornade portent deux pointeurs chacun (AGO3_tdstHurricaneLevel, ago.h) : l'objet fait
 * 0x5d0 octets au lieu de 0x494 ; la marge de la base (AGO3_fn_p_vAllocPart) ne suffit pas (0x120 octets écrits sur
 * le bloc suivant). Taille demandée : celle de la structure native, moins la marge déjà ajoutée.
 * EN: native: the 25 levels of the hurricane each carry two pointers (AGO3_tdstHurricaneLevel, ago.h): the object
 * is 0x5d0 bytes instead of 0x494; the margin of the base (AGO3_fn_p_vAllocPart) is not enough (0x120 bytes
 * written over the next block). Size requested: that of the native structure, minus the margin already added. */
#define AGO3_C_ulSizeHurricaneUpperAlloc ((ubiU32)(sizeof(AGO3_tdstHurricaneUpper) - (sizeof(AGO3_tdstObject) - 0x20)))
/* idem pour l'explosion de lumière : son pointeur p_vMaterial2 (+0x20) décale la suite de 8 octets ; le dernier
 * rang de a20_ulRays2Group (ago3_init_a_v13.c) tombait sur l'en-tête du bloc suivant
 * EN: same for the light explosion: its pointer p_vMaterial2 (+0x20) shifts what follows by 8 bytes; the last
 * row of a20_ulRays2Group (ago3_init_a_v13.c) fell on the header of the next block */
#define AGO3_C_ulSizeLightExplosionAlloc (AGO3_C_ulSizeLightExplosion + 8)
#else
#define AGO3_C_ulSizeHurricaneUpperAlloc AGO3_C_ulSizeHurricaneUpper
#define AGO3_C_ulSizeLightExplosionAlloc AGO3_C_ulSizeLightExplosion
#endif

/* Tableaux d'éléments construits par __construct_array | EN: Element arrays built by __construct_array */
#define AGO3_C_ulSmokeDataOffset 32           /* 8 éléments AGO3Smoke_InternalData_ de 56 octets
                                               * EN: 8 AGO3Smoke_InternalData_ elements of 56 bytes */
#define AGO3_C_ulSmokeDataSize 56
#define AGO3_C_ulSmokeDataCount 8
#define AGO3_C_ulFistSpritesOffset 64         /* 100 sprites (AGO3_FS_SpriteData : 512 o, AGO3_TFS_SpriteData : 572 o)
                                               * EN: 100 sprites (AGO3_FS_SpriteData: 512 bytes, AGO3_TFS_SpriteData:
                                               * 572 bytes) */
#define AGO3_C_ulFSSpriteSize 512
#define AGO3_C_ulTFSSpriteSize 572
#define AGO3_C_ulFistSpritesCount 100

#define AGO3_C_ulNbSphericalRadiance 10       /* objets SphericalRadiance repérés par |taille| (0 au-delà de 9)
                                               * EN: SphericalRadiance objects identified by |size| (0 above 9) */
#define AGO3_C_ulCanRippleNbRings 4

/* Réels (code+0x296304) | EN: Floats (code+0x296304) */
#define AGO3_C_xRandMax 32767.0f
#define AGO3_C_xFireBallRotationSpeedMin -5.0f
#define AGO3_C_xFireBallRotationSpeedRange 10.0f
#define AGO3_C_xFireBallLifeTimeMin 0.5f
#define AGO3_C_xFireBallLifeTimeRange 0.5f
#define AGO3_C_xFireBallSizeMin 0.5f
#define AGO3_C_xFireBallSizeRange 1.5f
#define AGO3_C_xWaveFistSize 0.0166666694f
#define AGO3_C_xWaveFist2Size 0.00740740821f
#define AGO3_C_xFistSmokeSize 0.0148148164f
#define AGO3_C_xCanRippleSizeScale 0.400000006f
#define AGO3_C_xScoreDefaultSize 16.25f
#define AGO3_C_xSnowOrientX 0.200000003f
#define AGO3_C_xSnowOrientY 2.0f
#define AGO3_C_xSnowOrientZ 1.22173059f      /* 70 degrés | EN: 70 degrees */
#define AGO3_C_xOrientedTargetAngle 0.523598790f /* 30 degrés | EN: 30 degrees */
#define AGO3_C_xTransitionMessageDelay 2.0f

/* ---- vues des objets (champs posés par les constructeurs en ligne d'AGO3_vAddPart) ----
 * EN: ---- object views (fields set by the inline constructors of AGO3_vAddPart) ---- */
typedef struct AGO3_tdstGrowingFireBall {
    AGO3_tdstObject stPart;
    MTH_tdxReal xSize;                        /* +0x20 0,5 à 2 au hasard | EN: +0x20 random 0.5 to 2 */
    ubiU8 aUnknown24[0x2c - 0x24];
    MTH_tdxReal xLifeTime;                    /* +0x2c 0,5 à 1 au hasard | EN: +0x2c random 0.5 to 1 */
    MTH_tdxReal xRotationSpeed;               /* +0x30 -5 à 5 au hasard | EN: +0x30 random -5 to 5 */
} AGO3_tdstGrowingFireBall;

typedef struct AGO3_tdstWaveFist {          /* AGO3_WaveEnvelopedFist et AGO3_WaveEnvelopedFist2
                                             * EN: AGO3_WaveEnvelopedFist and AGO3_WaveEnvelopedFist2 */
    AGO3_tdstObject stPart;
    MTH_tdxReal xInitialSize;                 /* +0x20 (supposé) | EN: +0x20 (assumed) */
    ubiU8 aUnknown24[0x3c - 0x24];
    ubiU32 a6_ulUnknown3c[6];                 /* +0x3c remis à zéro | EN: +0x3c reset to zero */
} AGO3_tdstWaveFist;

typedef struct AGO3_tdstFistSmoke {         /* AGO3_FistSmoke et AGO3_TurningFistSmoke
                                             * EN: AGO3_FistSmoke and AGO3_TurningFistSmoke */
    AGO3_tdstObject stPart;
    MTH_tdxReal xInitialSize;                 /* +0x20 (supposé) | EN: +0x20 (assumed) */
    ubiU8 aUnknown24[0x28 - 0x24];
    ubiU32 a6_ulUnknown28[6];                 /* +0x28 remis à zéro | EN: +0x28 reset to zero */
    ubiU8 a_ucSprites[1];                     /* +0x40 100 sprites */
} AGO3_tdstFistSmoke;

typedef struct AGO3_tdstCanRippleRing {
    ubiU8 aUnknown00[0x0c];
    ubiU32 ulState;                           /* +0x0c 0 pour le premier anneau, 1 pour les autres
                                               * EN: +0x0c 0 for the first ring, 1 for the others */
} AGO3_tdstCanRippleRing;
typedef struct AGO3_tdstCanRipple {
    AGO3_tdstObject stPart;
    MTH_tdxReal xSizeScale;                   /* +0x20 */
    MTH_tdxReal xCycleTime;                   /* +0x24 */
    MTH_tdxReal xModeTime;                    /* +0x28 */
    AGO3_tdstCanRippleRing a4_stRings[AGO3_C_ulCanRippleNbRings]; /* +0x2c */
    ubiU8 aUnknown6c[0x70 - 0x6c];
    ubiU32 ulFirstRing;                       /* +0x70 */
    ubiU8 aUnknown74[0x8c - 0x74];
    ubiU32 ulMode;                            /* +0x8c */
} AGO3_tdstCanRipple;

typedef struct AGO3_tdstSwirlingBubbles {
    AGO3_tdstObject stPart;
    ubiU8 aUnknown20[0x2c - 0x20];
    MTH_tdxReal a3_xPrevPosition[3];          /* +0x2c */
    MTH_tdxReal xAngle;                       /* +0x38 */
    ubiU32 a5_ulUnknown3c[5];                 /* +0x3c */
} AGO3_tdstSwirlingBubbles;

typedef struct AGO3_tdstSphericalRadiance {
    AGO3_tdstObject stPart;                   /* base (0x30 octets en natif : champs suivants par leur nom)
                                               * EN: base (0x30 bytes on native: following fields by name) */
    ubiU8 aUnknown20[0x544 - 0x20];
    ubiU32 ulIndex;                           /* +0x544 rang dans AGO3_g_a10_ulSphericalRadianceHandles
                                               * EN: +0x544 rank in AGO3_g_a10_ulSphericalRadianceHandles */
} AGO3_tdstSphericalRadiance;

typedef struct AGO3_tdstLightExplosion {
    AGO3_tdstObject stPart;
    void *p_vMaterial2;                       /* +0x20 (pointeur : les champs suivants sont décalés en natif)
                                               * EN: +0x20 (pointer: following fields are offset on native) */
    MTH3D_tdstVector stCenter;                /* +0x24 */
    MTH_tdxReal xSize;                        /* +0x30 */
    MTH_tdxReal xTime;                        /* +0x34 */
    ubiU8 aUnknown38[0x3c - 0x38];
    ubiU32 ulFrame;                           /* +0x3c */
} AGO3_tdstLightExplosion;

typedef struct AGO3_tdstDigitalScoreView {  /* AGO3_DigitalScoreDisplay (vue d'AGO3_vAddPart)
                                             * EN: AGO3_DigitalScoreDisplay (view of AGO3_vAddPart) */
    AGO3_tdstObject stPart;
    ubiU32 bReset;                            /* +0x20 1 à la création | EN: +0x20 1 at creation */
    ubiU32 ulRolledInt;                       /* +0x24 */
    MTH_tdxReal xRolled;                      /* +0x28 */
    ubiU8 aUnknown2c[0x40 - 0x2c];
    ubiU32 ulLastCarryUp;                     /* +0x40 */
    ubiU32 ulLastBorrowDown;                  /* +0x44 */
    ubiU8 aUnknown48[0x54 - 0x48];
    MTH_tdxReal xRow1Direction;               /* +0x54 */
    ubiU32 ulScoreIndex;                      /* +0x58 0 ou 1 : case de AGO3_g_stDigitalScore
                                               * EN: +0x58 0 or 1: slot of AGO3_g_stDigitalScore */
} AGO3_tdstDigitalScoreView;

typedef struct AGO3_tdstSnowEffect {
    AGO3_tdstObject stPart;
    MTH_tdxReal a3_xOrient[3];                /* +0x20 */
    AGO_tdstMaterial_ *p_stCustomMaterial;    /* +0x2c (pointeur : les champs suivants sont décalés en natif)
                                               * EN: +0x2c (pointer: following fields are offset on native) */
    ubiU8 aUnknown30[0x954 - 0x30];
    ubiU32 a4_ulUnknown954[4];                /* +0x954 */
    ubiU8 aUnknown964[0x978 - 0x964];
    ubiU32 bFirstInit;                        /* +0x978 1 à la création | EN: +0x978 1 at creation */
    MTH_tdxReal a3_xUnknown97c[3];            /* +0x97c */
} AGO3_tdstSnowEffect;

typedef struct AGO3_tdstOrientedTarget {
    AGO3_tdstObject stPart;
    ubiU8 aUnknown20[0x2c - 0x20];
    MTH_tdxReal xAngle;                       /* +0x2c (supposé) | EN: +0x2c (assumed) */
} AGO3_tdstOrientedTarget;

typedef struct AGO3_tdstTransitionView {    /* AGO3_Transition (vue d'AGO3_vAddPart ; voir aussi ago3_v11.c)
                                             * EN: AGO3_Transition (view of AGO3_vAddPart; see also ago3_v11.c) */
    AGO3_tdstObject stPart;
    MTH_tdxReal xFadeLength;                  /* +0x20 1 à la création ; AGO_g_a2_xIconUV1[0] s'il est imposé
                                               * EN: +0x20 1 at creation; AGO_g_a2_xIconUV1[0] if it is forced */
    MTH_tdxReal xMessageDelay;                /* +0x24 2 à la création ; AGO_g_a2_xIconUV1[1] + xFadeLength s'il est
                                                 imposé (délai du message de chargement, ago3_v11.c)
                                                 EN: +0x24 2 at creation; AGO_g_a2_xIconUV1[1] + xFadeLength if it is
                                                 forced (delay of the loading message, ago3_v11.c) */
    MTH_tdxReal xElapsed;                     /* +0x28 */
    MTH_tdxReal xDotTimer;                    /* +0x2c */
    ubiU8 aUnknown30[0x68 - 0x30];
    ubiU32 ulNbDots;                          /* +0x68 longueur de « ... » | EN: +0x68 length of "..." */
} AGO3_tdstTransitionView;

typedef struct AGO3_tdstLinkChainComputing {
    AGO3_tdstObject stPart;                   /* base (0x30 octets en natif : champs suivants par leur nom)
                                               * EN: base (0x30 bytes on native: following fields by name) */
    ubiU8 aUnknown20[0x44 - 0x20];
    void *p_vMaterial2;                       /* +0x44 (pointeur : les champs suivants sont décalés en natif)
                                               * EN: +0x44 (pointer: following fields are offset on native) */
    ubiU8 aUnknown48[0x75c - 0x48];
    MTH_tdxReal xCustomU1Timer;               /* +0x75c */
} AGO3_tdstLinkChainComputing;

#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
R3_CHECK_OFFSET(AGO3_tdstCanRipple, ulMode, 0x8c);
R3_CHECK_OFFSET(AGO3_tdstSwirlingBubbles, a5_ulUnknown3c, 0x3c);
R3_CHECK_OFFSET(AGO3_tdstDigitalScoreView, ulScoreIndex, 0x58);
R3_CHECK_OFFSET(AGO3_tdstSnowEffect, a3_xUnknown97c, 0x97c);
R3_CHECK_OFFSET(AGO3_tdstLightExplosion, ulFrame, 0x3c);
R3_CHECK_OFFSET(AGO3_tdstLinkChainComputing, xCustomU1Timer, 0x75c);
R3_CHECK_OFFSET(AGO3_tdstTransitionView, ulNbDots, 0x68);
R3_CHECK_OFFSET(AGO3_tdstFistSmoke, a_ucSprites, 0x40);
R3_CHECK_OFFSET(AGO3_tdstWaveFist, a6_ulUnknown3c, 0x3c);
R3_CHECK_OFFSET(AGO3_tdstGrowingFireBall, xRotationSpeed, 0x30);
#endif

/* Emplacement d'un nouvel objet AGO3. Hors réinitialisation : bloc AGO2_MEM de ulSize octets (*p_bNew = 1 : à
 * construire, puis à inscrire par AGO3_fn_vRegisterPart ; échec de l'allocation : dernière poignée remise à 0, NULL).
 * Pendant AGO3_ReInit : l'objet existant de la poignée AGO3_g_ulReInitId (*p_bNew = 0). Rend l'objet (NULL possible) ;
 * *p_ulHandle : sa poignée.
 * EN: Slot of a new AGO3 object. Outside reinitialization: AGO2_MEM block of ulSize bytes (*p_bNew = 1: to be
 * constructed, then registered by AGO3_fn_vRegisterPart; allocation failure: last handle reset to 0, NULL).
 * During AGO3_ReInit: the existing object of handle AGO3_g_ulReInitId (*p_bNew = 0). Returns the object (NULL
 * possible); *p_ulHandle: its handle. */
static void *AGO3_fn_p_vAllocPart(ubiU32 ulSize, ubiU32 *p_ulHandle, ubiU32 *p_bNew)
{
    ubiU32 ulHandle;

    *p_bNew = 0;
    if (AGO3_g_bReInitInProgress != 0) {
        ulHandle = AGO3_g_ulReInitId;
        *p_ulHandle = ulHandle;
        return AGO2_MEM_GetPointerFromHandle(ulHandle);
    }
#ifdef R3_NATIVE
    /* natif : la base AGO3_Part (deux pointeurs) fait 0x30 octets au lieu de 0x20 ; les vues des objets (champs après
     * stPart) sont décalées d'autant. Sans cette marge, les derniers champs (ex. ulScoreIndex du compteur à chiffres,
     * 0x58 + 0x10 pour un bloc de 92 octets) débordaient sur l'en-tête du bloc AGO2_MEM suivant.
     * EN: native: the AGO3_Part base (two pointers) is 0x30 bytes instead of 0x20; the object views (fields after
     * stPart) are offset accordingly. Without this margin, the last fields (e.g. ulScoreIndex of the digit counter,
     * 0x58 + 0x10 for a 92-byte block) overflowed onto the header of the next AGO2_MEM block. */
    ulSize += (ubiU32)(sizeof(AGO3_tdstObject) - 0x20);
#endif
    ulHandle = AGO2_MEM_Alloc(ulSize);
    *p_ulHandle = ulHandle;
    if (ulHandle == 0) {
        AGO3_g_ulLastHandle = 0;
        return NULL;
    }
    *p_bNew = 1;
    return AGO2_MEM_GetPointerFromHandle(ulHandle);
}

/* Inscription d'un objet créé (même si son bloc n'a pas d'adresse) : place libre ulSlot, dernière poignée, compte
 * EN: Registration of a created object (even if its block has no address): free slot ulSlot, last handle, count */
static void AGO3_fn_vRegisterPart(ubiU32 ulSlot, ubiU32 ulHandle)
{
    ubiU32 ulNb = AGO3_g_ulNbParts;

    AGO3_g_a_ulPartHandles[ulSlot] = ulHandle;
    AGO3_g_ulLastHandle = ulHandle;
    AGO3_g_ulNbParts = ulNb + 1;
}

/* Objet dont le constructeur ne fait que poser sa table de méthodes virtuelles (cas le plus courant)
 * EN: Object whose constructor only sets its virtual method table (most common case) */
static AGO3_tdstObject *AGO3_fn_p_stNewPart(ubiU32 ulSize, ubiU32 ulSlot, AGO3_tdstVTable *p_stVtbl)
{
    ubiU32 ulHandle, bNew;
    AGO3_tdstObject *p_stObject = (AGO3_tdstObject *)AGO3_fn_p_vAllocPart(ulSize, &ulHandle, &bNew);

    if (bNew) {
        if (p_stObject != NULL)
            p_stObject->p_stVTable = p_stVtbl;     /* après celle d'AGO3_Part | EN: after that of AGO3_Part */
        AGO3_fn_vRegisterPart(ulSlot, ulHandle);
    }
    return p_stObject;
}

/* Champs de la base AGO3_Part posés par les types 1 et 4 | EN: Fields of the AGO3_Part base set by types 1 and 4 */
static void AGO3_fn_vInitBasePart(AGO3_tdstObject *p_stObject, MTH3D_tdstVector *p_stPos, void *p_stMaterial)
{
    p_stObject->bDead = 0;
    p_stObject->stPosition.xX = p_stPos->xX;
    p_stObject->stPosition.xY = p_stPos->xY;
    p_stObject->stPosition.xZ = p_stPos->xZ;
    p_stObject->xPositionW = 1.0f;
    p_stObject->p_stMaterial = (AGO_tdstMaterial_ *)p_stMaterial;
    p_stObject->xBirthTime = GLI_g_xCurrentTime;
}

/* Réel tiré au hasard : xMin + xRange × rand() / 32767 | EN: Float drawn at random: xMin + xRange × rand() / 32767 */
static MTH_tdxReal AGO3_fn_xRandom(MTH_tdxReal xMin, MTH_tdxReal xRange)
{
    return xMin + xRange * (MTH_tdxReal)rand() / AGO3_C_xRandMax;
}

/* Taille des ondes des poings, multipliée par AGO_g_xCustomIconParam quand les UV d'icône sont imposées
 * EN: Size of the fist waves, multiplied by AGO_g_xCustomIconParam when the icon UVs are forced */
static void AGO3_fn_vInitWaveFist(AGO3_tdstWaveFist *p_stFist, AGO3_tdstVTable *p_stVtbl, MTH_tdxReal xSize)
{
    ubiU32 i;

    p_stFist->stPart.p_stVTable = p_stVtbl;
    for (i = 0; i < 6; i++)
        p_stFist->a6_ulUnknown3c[i] = 0;
    p_stFist->xInitialSize = xSize;
    if (AGO_g_bUseCustomIconUVs != 0)
        p_stFist->xInitialSize = p_stFist->xInitialSize * AGO_g_xCustomIconParam;
}

/* Compteur à chiffres (types 28 et 29) : constructeur en ligne
 * EN: Digit counter (types 28 and 29): inline constructor */
static void AGO3_fn_vConstructDigitalScore(AGO3_tdstDigitalScoreView *p_stScore)
{
    p_stScore->stPart.p_stVTable = &AGO3_g_stVtblDigitalScoreDisplay;
    if (AGO3_g_xScoreSizeReference == 0.0f)
        AGO3_DigitalScoreDisplay_vSetSizes(p_stScore, AGO3_C_xScoreDefaultSize);
    p_stScore->bReset = 1;
    AGO3_g_xScoreRow1Duration = 0.0f;
    AGO3_g_xScoreRow1InvDuration = 1.0f;
    p_stScore->ulRolledInt = 0;
    p_stScore->xRolled = 0.0f;
    p_stScore->ulLastBorrowDown = 0;
    p_stScore->ulLastCarryUp = 0;
    AGO3_g_bScoreFrozen = 0;
    p_stScore->xRow1Direction = 0.0f;
}

/* Compteur à chiffres ulIndex (0 : type 28, 1 : type 29) : créé s'il n'existe pas, puis initialisé
 * EN: Digit counter ulIndex (0: type 28, 1: type 29): created if it does not exist, then initialized */
static void AGO3_fn_vAddDigitalScore(ubiU32 ulIndex, ubiU32 *p_ulScoreHandle, ubiU32 ulSlot, MTH3D_tdstVector *p_stPos1,
                                     MTH3D_tdstVector *p_stPos2, void *p_stMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstDigitalScoreView *p_stScore;
    ubiU32 ulHandle, bNew;

#ifdef R3_NATIVE
    /* poignée d'un compteur détruit sans sa méthode DesInit (non écrite : elle remettait la poignée à 0)
     * EN: handle of a counter destroyed without its DesInit method (not written: it reset the handle to 0) */
    if (*p_ulScoreHandle != 0 && AGO2_MEM_GetPointerFromHandle(*p_ulScoreHandle) == NULL)
        *p_ulScoreHandle = 0;
#endif
    if (*p_ulScoreHandle != 0) {
        AGO3_DigitalScoreDisplay_vInit(
            AGO2_MEM_GetPointerFromHandle(*p_ulScoreHandle), p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;
    }
    p_stScore = (AGO3_tdstDigitalScoreView *)AGO3_fn_p_vAllocPart(AGO3_C_ulSizeDigitalScoreDisplay, &ulHandle, &bNew);
    if (bNew) {
        if (p_stScore != NULL)
            AGO3_fn_vConstructDigitalScore(p_stScore);
        AGO3_fn_vRegisterPart(ulSlot, ulHandle);
    }
    if (p_stScore == NULL)
        return;
    p_stScore->ulScoreIndex = ulIndex;
    *p_ulScoreHandle = ulHandle;
    AGO3_DigitalScoreDisplay_vInit(
        p_stScore, p_stPos1, p_stPos2, p_stMaterial, xSize);
}

/* Réels imposés par AGO_g_bUseCustomIconUVs (les « UV d'icône » servent ici de paramètres de la transition) :
 * [0] remplace xFadeLength s'il est non nul, [1] + xFadeLength remplace le délai du message si [1] est non nul
 * EN: Floats forced by AGO_g_bUseCustomIconUVs (the "icon UVs" serve here as transition parameters):
 * [0] replaces xFadeLength if nonzero, [1] + xFadeLength replaces the message delay if [1] is nonzero */
static void AGO3_fn_vTransitionCustomUVs(AGO3_tdstTransitionView *p_stTransition)
{
    if (AGO_g_bUseCustomIconUVs == 0)
        return;
    if (AGO_g_a2_xIconUV1[0] != 0.0f)
        p_stTransition->xFadeLength = AGO_g_a2_xIconUV1[0];
    if (AGO_g_a2_xIconUV1[1] != 0.0f)
        p_stTransition->xMessageDelay = AGO_g_a2_xIconUV1[1] + p_stTransition->xFadeLength;
}

/* 0x22530 : crée (ou, pendant AGO3_ReInit, réinitialise) l'effet AGO3 du type donné dans la première place libre des
 * 2 048 : objet C++ alloué dans un bloc AGO2_MEM, construit, inscrit, puis initialisé par sa méthode Init. Certains
 * types sont uniques (poings, bulles, transition, compteurs…) : s'ils existent, seul Init est rappelé. Les seconds
 * point, matériau et taille ne servent qu'au type 9 (premier réel du point p_stPos3). Rien sans place libre.
 * EN: creates (or, during AGO3_ReInit, reinitializes) the AGO3 effect of the given type in the first free slot of
 * the 2,048: C++ object allocated in an AGO2_MEM block, constructed, registered, then initialized by its Init
 * method. Some types are unique (fists, bubbles, transition, counters…): if they exist, only Init is called
 * again. The second point, material and size are used only by type 9 (first float of point p_stPos3). Nothing
 * without a free slot. */
void AGO3_vAddPart(ubiU32 ulType, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2, void *p_stMaterial,
                   MTH_tdxReal xSize, MTH3D_tdstVector *p_stPos3, MTH3D_tdstVector *p_stPos4, void *p_stMaterial2,
                   MTH_tdxReal xSize2)
{
    AGO3_tdstObject *p_stObject;
    ubiU32 ulSlot, ulHandle, bNew;

    (void)p_stPos4;
    (void)p_stMaterial2;
    (void)xSize2;
    for (ulSlot = 0; ulSlot < AGO3_C_ulMaxParts && AGO3_g_a_ulPartHandles[ulSlot] != 0; ulSlot++)
        ;
    if (ulSlot >= AGO3_C_ulMaxParts)
        return;

    switch ((ubiS32)ulType) {
    case AGO3_C_ulTypePart:
        p_stObject = AGO3_fn_p_stNewPart(AGO3_C_ulSizePart, ulSlot, &AGO3_g_stVtblPart);
        if (p_stObject != NULL)
            AGO3_fn_vInitBasePart(p_stObject, p_stPos1, p_stMaterial);
        return;

    case AGO3_C_ulTypeSimpleSparks:
        p_stObject = AGO3_fn_p_stNewPart(AGO3_C_ulSizeSimpleSparks, ulSlot, &AGO3_g_stVtblSimpleSparks);
        if (p_stObject != NULL)
            AGO3_SimpleSparks_vInit(
                p_stObject, p_stPos1, p_stMaterial, p_stPos2, xSize);
        return;

    case AGO3_C_ulTypeGrowingUVAnimatedFireBall: {
        AGO3_tdstGrowingFireBall *p_stBall = (AGO3_tdstGrowingFireBall *)AGO3_fn_p_stNewPart(
            AGO3_C_ulSizeGrowingUVAnimatedFireBall, ulSlot, &AGO3_g_stVtblGrowingUVAnimatedFireBall);

        if (p_stBall == NULL)
            return;
        p_stBall->xRotationSpeed = AGO3_fn_xRandom(AGO3_C_xFireBallRotationSpeedMin,
                                                 AGO3_C_xFireBallRotationSpeedRange);
        p_stBall->xLifeTime = AGO3_fn_xRandom(AGO3_C_xFireBallLifeTimeMin, AGO3_C_xFireBallLifeTimeRange);
        AGO3_fn_vInitBasePart(&p_stBall->stPart, p_stPos1, p_stMaterial);
        p_stBall->xSize = AGO3_fn_xRandom(AGO3_C_xFireBallSizeMin, AGO3_C_xFireBallSizeRange);
        return;
    }

    case AGO3_C_ulTypeTarget:
        p_stObject = AGO3_fn_p_stNewPart(AGO3_C_ulSizeTarget, ulSlot, &AGO3_g_stVtblTarget);
        if (p_stObject != NULL)
            AGO3_Target_vInit(
                p_stObject, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;

    case AGO3_C_ulTypeReset169580:
        AGO3_g_ulUnknown169580 = 0;
        return;

    case AGO3_C_ulTypeBeamWithUVs:
        p_stObject = AGO3_fn_p_stNewPart(AGO3_C_ulSizeBeamWithUVs, ulSlot, &AGO3_g_stVtblBeamWithUVs);
        if (p_stObject != NULL)
            AGO3_BeamWithUVs_vInit(
                p_stObject, p_stPos1, p_stPos2, p_stMaterial, p_stPos3->xX, xSize);
        return;

    case AGO3_C_ulTypeGrowingUVAnimatedFireBallMoving:
        p_stObject = AGO3_fn_p_stNewPart(AGO3_C_ulSizeGrowingUVAnimatedFireBallMoving, ulSlot,
                                         &AGO3_g_stVtblGrowingUVAnimatedFireBallMoving);
        if (p_stObject != NULL)
            AGO3_GrowingUVAnimatedFireBallMoving_vInit(
                p_stObject, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;

    case AGO3_C_ulTypeWaveEnvelopedFist:
    case AGO3_C_ulTypeWaveEnvelopedFist2: {
        ubiU32 bFirst = ulType == AGO3_C_ulTypeWaveEnvelopedFist;
        ubiU32 *p_ulFistHandle = bFirst ? &AGO3_g_ulWaveEnvelopedFistHandle : &AGO3_g_ulWaveEnvelopedFist2Handle;
        AGO3_tdstWaveFist *p_stFist;

        if (*p_ulFistHandle == 0) {
            p_stFist = (AGO3_tdstWaveFist *)AGO3_fn_p_vAllocPart(AGO3_C_ulSizeWaveEnvelopedFist, &ulHandle, &bNew);
            if (bNew) {
                if (p_stFist != NULL) {
                    if (bFirst)
                        AGO3_fn_vInitWaveFist(p_stFist, &AGO3_g_stVtblWaveEnvelopedFist, AGO3_C_xWaveFistSize);
                    else
                        AGO3_fn_vInitWaveFist(p_stFist, &AGO3_g_stVtblWaveEnvelopedFist2, AGO3_C_xWaveFist2Size);
                }
                AGO3_fn_vRegisterPart(ulSlot, ulHandle);
            }
            if (p_stFist == NULL)
                return;
            *p_ulFistHandle = ulHandle;
        } else {
            p_stFist = (AGO3_tdstWaveFist *)AGO2_MEM_GetPointerFromHandle(*p_ulFistHandle);
        }
        if (bFirst)
            AGO3_WaveEnvelopedFist_vInit(
                p_stFist, p_stPos1, p_stPos2, p_stMaterial, xSize);
        else
            AGO3_WaveEnvelopedFist2_vInit(
                p_stFist, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;
    }

    case AGO3_C_ulTypeShootSmoke:
        p_stObject = AGO3_fn_p_stNewPart(AGO3_C_ulSizeShootSmoke, ulSlot, &AGO3_g_stVtblShootSmoke);
        if (p_stObject != NULL)
            AGO3_ShootSmoke_vInit(
                p_stObject, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;

    case AGO3_C_ulTypeTurningFistSmoke: {
        /* unique : le constructeur range l'objet lui-même (et non sa poignée) dans AGO3_g_p_vTurningFistSmoke
         * EN: unique: the constructor stores the object itself (and not its handle) in AGO3_g_p_vTurningFistSmoke */
        AGO3_tdstFistSmoke *p_stSmoke = (AGO3_tdstFistSmoke *)AGO3_g_p_vTurningFistSmoke;

        if (p_stSmoke == NULL) {
            p_stSmoke = (AGO3_tdstFistSmoke *)AGO3_fn_p_vAllocPart(AGO3_C_ulSizeTurningFistSmoke, &ulHandle, &bNew);
            if (bNew) {
                if (p_stSmoke != NULL) {
                    ubiU32 i;

                    p_stSmoke->stPart.p_stVTable = &AGO3_g_stVtblTurningFistSmoke;
                    R3_ConstructArray(p_stSmoke->a_ucSprites, (void *)__ct__19AGO3_TFS_SpriteDataFv,
                                      (void *)__dt__19AGO3_TFS_SpriteDataFv, AGO3_C_ulTFSSpriteSize,
                                      AGO3_C_ulFistSpritesCount);
                    AGO3_g_p_vTurningFistSmoke = p_stSmoke;
                    for (i = 0; i < 6; i++)
                        p_stSmoke->a6_ulUnknown28[i] = 0;
                    p_stSmoke->xInitialSize = AGO3_C_xFistSmokeSize;
                }
                AGO3_fn_vRegisterPart(ulSlot, ulHandle);
            }
            if (p_stSmoke == NULL)
                return;
        }
        AGO3_TurningFistSmoke_vInit(
            p_stSmoke, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;
    }

    case AGO3_C_ulTypeFistSmoke: {
        AGO3_tdstFistSmoke *p_stSmoke;

        if (AGO3_g_ulFistSmokeHandle == 0) {
            p_stSmoke = (AGO3_tdstFistSmoke *)AGO3_fn_p_vAllocPart(AGO3_C_ulSizeFistSmoke, &ulHandle, &bNew);
            if (bNew) {
                if (p_stSmoke != NULL) {
                    ubiU32 i;

                    p_stSmoke->stPart.p_stVTable = &AGO3_g_stVtblFistSmoke;
                    R3_ConstructArray(p_stSmoke->a_ucSprites, (void *)__ct__18AGO3_FS_SpriteDataFv,
                                      (void *)__dt__18AGO3_FS_SpriteDataFv, AGO3_C_ulFSSpriteSize,
                                      AGO3_C_ulFistSpritesCount);
                    AGO3_g_ulFistSmokeHandle = 0;
                    for (i = 0; i < 6; i++)
                        p_stSmoke->a6_ulUnknown28[i] = 0;
                    p_stSmoke->xInitialSize = AGO3_C_xFistSmokeSize;
                }
                AGO3_fn_vRegisterPart(ulSlot, ulHandle);
            }
            if (p_stSmoke == NULL)
                return;
            AGO3_g_ulFistSmokeHandle = ulHandle;
        } else {
            p_stSmoke = (AGO3_tdstFistSmoke *)AGO2_MEM_GetPointerFromHandle(AGO3_g_ulFistSmokeHandle);
        }
        AGO3_FistSmoke_vInit(
            p_stSmoke, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;
    }

    case AGO3_C_ulTypeSpriteDurationFade:
        p_stObject = AGO3_fn_p_stNewPart(AGO3_C_ulSizeSpriteDurationFade, ulSlot, &AGO3_g_stVtblSpriteDurationFade);
        if (p_stObject != NULL)
            AGO3_SpriteDurationFade_vInit(
                p_stObject, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;

    case AGO3_C_ulTypeSpriteZoom:
        p_stObject = AGO3_fn_p_stNewPart(AGO3_C_ulSizeSpriteZoom, ulSlot, &AGO3_g_stVtblSpriteZoom);
        if (p_stObject != NULL)
            AGO3_SpriteZoom_vInit(
                p_stObject, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;

    case AGO3_C_ulTypeScrollMatUV:
        p_stObject = AGO3_fn_p_stNewPart(AGO3_C_ulSizeScrollMatUV, ulSlot, &AGO3_g_stVtblScrollMatUV);
        if (p_stObject != NULL)
            AGO3_ScrollMatUV_vInit(
                p_stObject, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;

    case AGO3_C_ulTypeChain:
        p_stObject = AGO3_fn_p_stNewPart(AGO3_C_ulSizeChain, ulSlot, &AGO3_g_stVtblChain);
        if (p_stObject != NULL)
            AGO3_Chain_vInit(
                p_stObject, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;

    case AGO3_C_ulTypeSmoke:
        p_stObject = (AGO3_tdstObject *)AGO3_fn_p_vAllocPart(AGO3_C_ulSizeSmoke, &ulHandle, &bNew);
        if (bNew) {
            if (p_stObject != NULL) {
                p_stObject->p_stVTable = &AGO3_g_stVtblSmoke;
                R3_ConstructArray((ubiU8 *)p_stObject + AGO3_C_ulSmokeDataOffset,
                                  (void *)__ct__23AGO3Smoke_InternalData_Fv, (void *)__dt__23AGO3Smoke_InternalData_Fv,
                                  AGO3_C_ulSmokeDataSize, AGO3_C_ulSmokeDataCount);
            }
            AGO3_fn_vRegisterPart(ulSlot, ulHandle);
        }
        if (p_stObject != NULL)
            AGO3_Smoke_vInit(p_stObject, p_stPos1, p_stMaterial, xSize);
        return;

    case AGO3_C_ulTypeHurricaneUpper:
    case AGO3_C_ulTypeCustomRipple: {
        ubiU32 bHurricane = ulType == AGO3_C_ulTypeHurricaneUpper;

        p_stObject = (AGO3_tdstObject *)AGO3_fn_p_vAllocPart(
            bHurricane ? AGO3_C_ulSizeHurricaneUpperAlloc : AGO3_C_ulSizeCustomRipple, &ulHandle, &bNew);
        if (bNew) {
            if (p_stObject != NULL) {
                if (bHurricane)
                    AGO3_HurricaneUpper_p_vConstruct(p_stObject);
                else
                    AGO3_CustomRipple_p_vConstruct(p_stObject);
            }
            AGO3_fn_vRegisterPart(ulSlot, ulHandle);
        }
        if (p_stObject == NULL)
            return;
        if (bHurricane)
            AGO3_HurricaneUpper_vInit(
                p_stObject, p_stPos1, p_stPos2, p_stMaterial, xSize);
        else
            AGO3_CustomRipple_vInit(
                p_stObject, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;
    }

    case AGO3_C_ulTypeCanRipple: {
        AGO3_tdstCanRipple *p_stRipple =
            (AGO3_tdstCanRipple *)AGO3_fn_p_vAllocPart(AGO3_C_ulSizeCanRipple, &ulHandle, &bNew);

        if (bNew) {
            if (p_stRipple != NULL) {
                ubiU32 i;

                p_stRipple->stPart.p_stVTable = &AGO3_g_stVtblCanRipple;
                p_stRipple->xSizeScale = AGO3_C_xCanRippleSizeScale;
                p_stRipple->xCycleTime = 0.0f;
                p_stRipple->xModeTime = 0.0f;
                p_stRipple->ulMode = 1;
                p_stRipple->ulFirstRing = 0;
                for (i = 0; i < AGO3_C_ulCanRippleNbRings; i++)
                    p_stRipple->a4_stRings[i].ulState = i != 0;
            }
            AGO3_fn_vRegisterPart(ulSlot, ulHandle);
        }
        if (p_stRipple != NULL)
            AGO3_CanRipple_vInit(
                p_stRipple, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;
    }

    case AGO3_C_ulTypeSwirlingBubbles: {
        AGO3_tdstSwirlingBubbles *p_stBubbles;

        if (AGO3_g_ulSwirlingBubblesHandle == 0) {
            p_stBubbles =
                (AGO3_tdstSwirlingBubbles *)AGO3_fn_p_vAllocPart(AGO3_C_ulSizeSwirlingBubbles, &ulHandle, &bNew);
            if (bNew) {
                if (p_stBubbles != NULL) {
                    ubiU32 i;

                    p_stBubbles->stPart.p_stVTable = &AGO3_g_stVtblSwirlingBubbles;
                    p_stBubbles->xAngle = 0.0f;
                    for (i = 0; i < 5; i++)
                        p_stBubbles->a5_ulUnknown3c[i] = 0;
                    for (i = 0; i < 3; i++)
                        p_stBubbles->a3_xPrevPosition[i] = 0.0f;
                }
                AGO3_fn_vRegisterPart(ulSlot, ulHandle);
            }
            if (p_stBubbles == NULL)
                return;
            AGO3_g_ulSwirlingBubblesHandle = ulHandle;
        } else {
            p_stBubbles = (AGO3_tdstSwirlingBubbles *)AGO2_MEM_GetPointerFromHandle(AGO3_g_ulSwirlingBubblesHandle);
        }
        AGO3_SwirlingBubbles_vInit(
            p_stBubbles, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;
    }

    case AGO3_C_ulTypeSphericalRadiance: {
        /* xSize : rang de l'objet (|partie entière|, 0 au-delà de 9) ; négatif : l'objet existant est arrêté
         * EN: xSize: rank of the object (|integer part|, 0 above 9); negative: the existing object is stopped */
        ubiS32 lValue = R3_FloatToS32(xSize);
        ubiU32 ulAbs = lValue < 0 ? 0u - (ubiU32)lValue : (ubiU32)lValue;
        ubiU32 ulIndex = ulAbs <= AGO3_C_ulNbSphericalRadiance - 1 ? ulAbs : 0;
        AGO3_tdstSphericalRadiance *p_stRadiance;

        if (lValue >= 0 && AGO3_g_a10_ulSphericalRadianceHandles[ulIndex] == 0) {
            p_stRadiance =
                (AGO3_tdstSphericalRadiance *)AGO3_fn_p_vAllocPart(AGO3_C_ulSizeSphericalRadiance, &ulHandle, &bNew);
            if (bNew) {
                if (p_stRadiance != NULL)
                    AGO3_SphericalRadiance_p_vConstruct(p_stRadiance);
                AGO3_fn_vRegisterPart(ulSlot, ulHandle);
            }
            if (p_stRadiance == NULL)
                return;
            p_stRadiance->ulIndex = ulIndex;
            AGO3_g_a10_ulSphericalRadianceHandles[ulIndex] = ulHandle;
            AGO3_SphericalRadiance_vInit(
                p_stRadiance, p_stPos1, p_stPos2, p_stMaterial, 1.0f);
            return;
        }
        ulHandle = AGO3_g_a10_ulSphericalRadianceHandles[ulIndex];
        if (ulHandle == 0)
            return;
        if (lValue < 0) {
            p_stObject = (AGO3_tdstObject *)AGO2_MEM_GetPointerFromHandle(ulHandle);
            p_stObject->p_stVTable->p_fnDestroy(p_stObject);
        } else {
            AGO3_SphericalRadiance_vInit(
                AGO2_MEM_GetPointerFromHandle(ulHandle), p_stPos1, p_stPos2, p_stMaterial, 0.0f);
        }
        return;
    }

    case AGO3_C_ulTypeLightExplosion: {
        AGO3_tdstLightExplosion *p_stExplosion =
            (AGO3_tdstLightExplosion *)AGO3_fn_p_vAllocPart(AGO3_C_ulSizeLightExplosionAlloc, &ulHandle, &bNew);

        if (bNew) {
            if (p_stExplosion != NULL) {
                p_stExplosion->stPart.p_stVTable = &AGO3_g_stVtblLightExplosion;
                p_stExplosion->xTime = 0.0f;
                p_stExplosion->ulFrame = 0;
            }
            AGO3_fn_vRegisterPart(ulSlot, ulHandle);
        }
        if (p_stExplosion != NULL)
            AGO3_LightExplosion_vInit(
                p_stExplosion, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;
    }

    case AGO3_C_ulTypeScoreDisplay:
        p_stObject = AGO3_fn_p_stNewPart(AGO3_C_ulSizeScoreDisplay, ulSlot, &AGO3_g_stVtblScoreDisplay);
        if (p_stObject != NULL)
            AGO3_ScoreDisplay_vInit(
                p_stObject, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;

    case AGO3_C_ulTypeDigitalScore0:
        AGO3_fn_vAddDigitalScore(0, &AGO3_g_stDigitalScore.ulHandle0, ulSlot, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;

    case AGO3_C_ulTypeDigitalScore1:
        AGO3_fn_vAddDigitalScore(1, &AGO3_g_stDigitalScore.ulHandle, ulSlot, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;

    case AGO3_C_ulTypeSnowboardSnowEffect: {
        AGO3_tdstSnowEffect *p_stSnow =
            (AGO3_tdstSnowEffect *)AGO3_fn_p_vAllocPart(AGO3_C_ulSizeSnowboardSnowEffect, &ulHandle, &bNew);

        if (bNew) {
            if (p_stSnow != NULL) {
                ubiU32 i;

                p_stSnow->stPart.p_stVTable = &AGO3_g_stVtblSnowboardSnowEffect;
                p_stSnow->a3_xOrient[0] = AGO3_C_xSnowOrientX;
                p_stSnow->a3_xOrient[1] = AGO3_C_xSnowOrientY;
                p_stSnow->a3_xOrient[2] = AGO3_C_xSnowOrientZ;
                p_stSnow->bFirstInit = 1;
                for (i = 0; i < 3; i++)
                    p_stSnow->a3_xUnknown97c[i] = 0.0f;
                for (i = 0; i < 4; i++)
                    p_stSnow->a4_ulUnknown954[i] = 0;
            }
            AGO3_fn_vRegisterPart(ulSlot, ulHandle);
        }
        if (p_stSnow != NULL)
            AGO3_SnowboardSnowEffect_vInit(
                p_stSnow, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;
    }

    case AGO3_C_ulTypeSpriteDurationFade2:
        p_stObject = AGO3_fn_p_stNewPart(AGO3_C_ulSizeSpriteDurationFade2, ulSlot, &AGO3_g_stVtblSpriteDurationFade2);
        if (p_stObject != NULL)
            AGO3_SpriteDurationFade2_vInit(
                p_stObject, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;

    case AGO3_C_ulTypeOrientedTarget: {
        AGO3_tdstOrientedTarget *p_stTarget =
            (AGO3_tdstOrientedTarget *)AGO3_fn_p_vAllocPart(AGO3_C_ulSizeOrientedTarget, &ulHandle, &bNew);

        if (bNew) {
            if (p_stTarget != NULL) {
                p_stTarget->stPart.p_stVTable = &AGO3_g_stVtblOrientedTarget;
                p_stTarget->xAngle = AGO3_C_xOrientedTargetAngle;
            }
            AGO3_fn_vRegisterPart(ulSlot, ulHandle);
        }
        if (p_stTarget != NULL)
            AGO3_OrientedTarget_vInit(
                p_stTarget, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;
    }

    case AGO3_C_ulTypeTransition: {
        /* transition unique ; pas d'Init : seules les UV d'icône imposées sont reportées
         * EN: unique transition; no Init: only the forced icon UVs are carried over */
        AGO3_tdstTransitionView *p_stTransition;

        if (AGO3_g_ulTransitionHandle != 0) {
            p_stTransition = (AGO3_tdstTransitionView *)AGO2_MEM_GetPointerFromHandle(AGO3_g_ulTransitionHandle);
            AGO3_fn_vTransitionCustomUVs(p_stTransition);
            return;
        }
        p_stTransition = (AGO3_tdstTransitionView *)AGO3_fn_p_vAllocPart(AGO3_C_ulSizeTransition, &ulHandle, &bNew);
        if (bNew) {
            if (p_stTransition != NULL) {
                p_stTransition->stPart.p_stVTable = &AGO3_g_stVtblTransition;
                p_stTransition->xFadeLength = 1.0f;
                p_stTransition->xMessageDelay = AGO3_C_xTransitionMessageDelay;
                p_stTransition->xDotTimer = 0.0f;
                p_stTransition->xElapsed = 0.0f;
                p_stTransition->ulNbDots = 0;
                p_stTransition->ulNbDots = (ubiU32)strlen(AGO3_g_szTransitionDots);   /* champ de 32 bits de l objet
                                                                                       * EN: 32-bit field of the object */
            }
            AGO3_fn_vRegisterPart(ulSlot, ulHandle);
        }
        if (p_stTransition == NULL)
            return;
        AGO3_g_ulTransitionHandle = ulHandle;
        AGO3_fn_vTransitionCustomUVs(p_stTransition);
        return;
    }

    case AGO3_C_ulTypeLinkChainComputing: {
        AGO3_tdstLinkChainComputing *p_stChain;

        if (AGO3_g_ulLinkChainComputingHandle == 0) {
            p_stChain = (AGO3_tdstLinkChainComputing *)AGO3_fn_p_vAllocPart(AGO3_C_ulSizeLinkChainComputing,
                                                                            &ulHandle, &bNew);
            if (bNew) {
                if (p_stChain != NULL) {
                    ((AGO3_tdstObject *)p_stChain)->p_stVTable = &AGO3_g_stVtblLinkChainComputing;
                    p_stChain->xCustomU1Timer = 0.0f;
                }
                AGO3_fn_vRegisterPart(ulSlot, ulHandle);
            }
            if (p_stChain == NULL)
                return;
            AGO3_g_ulLinkChainComputingHandle = ulHandle;
        } else {
            p_stChain = (AGO3_tdstLinkChainComputing *)AGO2_MEM_GetPointerFromHandle(AGO3_g_ulLinkChainComputingHandle);
        }
        AGO3_LinkChainComputing_vInit(
            p_stChain, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;
    }

    default:                                  /* 3, 7, 8, 11 et autres : rien | EN: 3, 7, 8, 11 and others: nothing */
        return;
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
extern char r3n_AGO3_BeamWithUVs_vDisplay[] __asm__(R3_ASM_NAME("AGO3_BeamWithUVs_vDisplay"));
extern char r3n_AGO3_CanRipple_vDisplay[] __asm__(R3_ASM_NAME("AGO3_CanRipple_vDisplay"));
extern char r3n_AGO3_CanRipple_vProcess[] __asm__(R3_ASM_NAME("AGO3_CanRipple_vProcess"));
extern char r3n_AGO3_Chain_vDisplay[] __asm__(R3_ASM_NAME("AGO3_Chain_vDisplay"));
extern char r3n_AGO3_DelayedFade_vProcess[] __asm__(R3_ASM_NAME("AGO3_DelayedFade_vProcess"));
extern char r3n_AGO3_DigitalScoreDisplay_vDesInit[] __asm__(R3_ASM_NAME("AGO3_DigitalScoreDisplay_vDesInit"));
extern char r3n_AGO3_DigitalScoreDisplay_vProcess[] __asm__(R3_ASM_NAME("AGO3_DigitalScoreDisplay_vProcess"));
extern char r3n_AGO3_FistSmoke_vDesInit[] __asm__(R3_ASM_NAME("AGO3_FistSmoke_vDesInit"));
extern char r3n_AGO3_FistSmoke_vDisplay[] __asm__(R3_ASM_NAME("AGO3_FistSmoke_vDisplay"));
extern char r3n_AGO3_FistSmoke_vProcess[] __asm__(R3_ASM_NAME("AGO3_FistSmoke_vProcess"));
extern char r3n_AGO3_GrowingFireBall_vDisplay[] __asm__(R3_ASM_NAME("AGO3_GrowingFireBall_vDisplay"));
extern char r3n_AGO3_GrowingUVAnimatedFireBallMoving_vDisplay[] __asm__(R3_ASM_NAME("AGO3_GrowingUVAnimatedFireBallMoving_vDisplay"));
extern char r3n_AGO3_GrowingUVAnimatedFireBallMoving_vProcess[] __asm__(R3_ASM_NAME("AGO3_GrowingUVAnimatedFireBallMoving_vProcess"));
extern char r3n_AGO3_GrowingUVAnimatedFireBall_vProcess[] __asm__(R3_ASM_NAME("AGO3_GrowingUVAnimatedFireBall_vProcess"));
extern char r3n_AGO3_LightExplosion_vDisplay[] __asm__(R3_ASM_NAME("AGO3_LightExplosion_vDisplay"));
extern char r3n_AGO3_LightExplosion_vProcess[] __asm__(R3_ASM_NAME("AGO3_LightExplosion_vProcess"));
extern char r3n_AGO3_LinkChainComputing_vDesInit[] __asm__(R3_ASM_NAME("AGO3_LinkChainComputing_vDesInit"));
extern char r3n_AGO3_LinkChainComputing_vDisplay[] __asm__(R3_ASM_NAME("AGO3_LinkChainComputing_vDisplay"));
extern char r3n_AGO3_LinkChainComputing_vProcess[] __asm__(R3_ASM_NAME("AGO3_LinkChainComputing_vProcess"));
extern char r3n_AGO3_OrientedTarget_vDisplay[] __asm__(R3_ASM_NAME("AGO3_OrientedTarget_vDisplay"));
extern char r3n_AGO3_Part_ulKillEnabled[] __asm__(R3_ASM_NAME("AGO3_Part_ulKillEnabled"));
extern char r3n_AGO3_Part_vDoNothing[] __asm__(R3_ASM_NAME("AGO3_Part_vDoNothing"));
extern char r3n_AGO3_Part_vProcess[] __asm__(R3_ASM_NAME("AGO3_Part_vProcess"));
extern char r3n_AGO3_ScoreDisplay_vDisplay[] __asm__(R3_ASM_NAME("AGO3_ScoreDisplay_vDisplay"));
extern char r3n_AGO3_ScrollMatUV_vDesInit[] __asm__(R3_ASM_NAME("AGO3_ScrollMatUV_vDesInit"));
extern char r3n_AGO3_ScrollMatUV_vProcess[] __asm__(R3_ASM_NAME("AGO3_ScrollMatUV_vProcess"));
extern char r3n_AGO3_ShootSmoke_vDisplay[] __asm__(R3_ASM_NAME("AGO3_ShootSmoke_vDisplay"));
extern char r3n_AGO3_ShootSmoke_vProcess[] __asm__(R3_ASM_NAME("AGO3_ShootSmoke_vProcess"));
extern char r3n_AGO3_SimpleSparks_vDesInit[] __asm__(R3_ASM_NAME("AGO3_SimpleSparks_vDesInit"));
extern char r3n_AGO3_SimpleSparks_vDisplay[] __asm__(R3_ASM_NAME("AGO3_SimpleSparks_vDisplay"));
extern char r3n_AGO3_SimpleSparks_vProcess[] __asm__(R3_ASM_NAME("AGO3_SimpleSparks_vProcess"));
extern char r3n_AGO3_Smoke_vDisplay[] __asm__(R3_ASM_NAME("AGO3_Smoke_vDisplay"));
extern char r3n_AGO3_Smoke_vProcess[] __asm__(R3_ASM_NAME("AGO3_Smoke_vProcess"));
extern char r3n_AGO3_SnowboardSnowEffect_vDesInit[] __asm__(R3_ASM_NAME("AGO3_SnowboardSnowEffect_vDesInit"));
extern char r3n_AGO3_SnowboardSnowEffect_vDisplay[] __asm__(R3_ASM_NAME("AGO3_SnowboardSnowEffect_vDisplay"));
extern char r3n_AGO3_SnowboardSnowEffect_vProcess[] __asm__(R3_ASM_NAME("AGO3_SnowboardSnowEffect_vProcess"));
extern char r3n_AGO3_SpriteDurationFade2_vDisplay[] __asm__(R3_ASM_NAME("AGO3_SpriteDurationFade2_vDisplay"));
extern char r3n_AGO3_SpriteDurationFade_vDisplay[] __asm__(R3_ASM_NAME("AGO3_SpriteDurationFade_vDisplay"));
extern char r3n_AGO3_SpriteDurationFade_vProcess[] __asm__(R3_ASM_NAME("AGO3_SpriteDurationFade_vProcess"));
extern char r3n_AGO3_SpriteZoom_vDisplay[] __asm__(R3_ASM_NAME("AGO3_SpriteZoom_vDisplay"));
extern char r3n_AGO3_SpriteZoom_vProcess[] __asm__(R3_ASM_NAME("AGO3_SpriteZoom_vProcess"));
extern char r3n_AGO3_SwirlingBubbles_vDesInit[] __asm__(R3_ASM_NAME("AGO3_SwirlingBubbles_vDesInit"));
extern char r3n_AGO3_SwirlingBubbles_vDisplay[] __asm__(R3_ASM_NAME("AGO3_SwirlingBubbles_vDisplay"));
extern char r3n_AGO3_SwirlingBubbles_vProcess[] __asm__(R3_ASM_NAME("AGO3_SwirlingBubbles_vProcess"));
extern char r3n_AGO3_Target_vDisplay[] __asm__(R3_ASM_NAME("AGO3_Target_vDisplay"));
extern char r3n_AGO3_Transition_vDesInit[] __asm__(R3_ASM_NAME("AGO3_Transition_vDesInit"));
extern char r3n_AGO3_Transition_vProcess[] __asm__(R3_ASM_NAME("AGO3_Transition_vProcess"));
extern char r3n_AGO3_TurningFistSmoke_vDisplay[] __asm__(R3_ASM_NAME("AGO3_TurningFistSmoke_vDisplay"));
extern char r3n_AGO3_TurningFistSmoke_vProcess[] __asm__(R3_ASM_NAME("AGO3_TurningFistSmoke_vProcess"));
extern char r3n_AGO3_WaveEnvelopedFist2_vDesInit[] __asm__(R3_ASM_NAME("AGO3_WaveEnvelopedFist2_vDesInit"));
extern char r3n_AGO3_WaveEnvelopedFist2_vDisplay[] __asm__(R3_ASM_NAME("AGO3_WaveEnvelopedFist2_vDisplay"));
extern char r3n_AGO3_WaveEnvelopedFist2_vProcess[] __asm__(R3_ASM_NAME("AGO3_WaveEnvelopedFist2_vProcess"));
extern char r3n_AGO3_WaveEnvelopedFist_vDesInit[] __asm__(R3_ASM_NAME("AGO3_WaveEnvelopedFist_vDesInit"));
extern char r3n_AGO3_WaveEnvelopedFist_vDisplay[] __asm__(R3_ASM_NAME("AGO3_WaveEnvelopedFist_vDisplay"));
extern char r3n_AGO3_WaveEnvelopedFist_vProcess[] __asm__(R3_ASM_NAME("AGO3_WaveEnvelopedFist_vProcess"));
extern char r3n_AGO3_g_stVtblBeamWithUVs[] __asm__(R3_ASM_NAME("AGO3_g_stVtblBeamWithUVs"));
extern char r3n_AGO3_g_stVtblChain[] __asm__(R3_ASM_NAME("AGO3_g_stVtblChain"));
extern char r3n_AGO3_g_stVtblCustomRipple[] __asm__(R3_ASM_NAME("AGO3_g_stVtblCustomRipple"));
extern char r3n_AGO3_g_stVtblDigitalScoreDisplay[] __asm__(R3_ASM_NAME("AGO3_g_stVtblDigitalScoreDisplay"));
extern char r3n_AGO3_g_stVtblFistSmoke[] __asm__(R3_ASM_NAME("AGO3_g_stVtblFistSmoke"));
extern char r3n_AGO3_g_stVtblGrowingUVAnimatedFireBall[] __asm__(R3_ASM_NAME("AGO3_g_stVtblGrowingUVAnimatedFireBall"));
extern char r3n_AGO3_g_stVtblGrowingUVAnimatedFireBallMoving[] __asm__(R3_ASM_NAME("AGO3_g_stVtblGrowingUVAnimatedFireBallMoving"));
extern char r3n_AGO3_g_stVtblHurricaneUpper[] __asm__(R3_ASM_NAME("AGO3_g_stVtblHurricaneUpper"));
extern char r3n_AGO3_g_stVtblLinkChainComputing[] __asm__(R3_ASM_NAME("AGO3_g_stVtblLinkChainComputing"));
extern char r3n_AGO3_g_stVtblScoreDisplay[] __asm__(R3_ASM_NAME("AGO3_g_stVtblScoreDisplay"));
extern char r3n_AGO3_g_stVtblScrollMatUV[] __asm__(R3_ASM_NAME("AGO3_g_stVtblScrollMatUV"));
extern char r3n_AGO3_g_stVtblShootSmoke[] __asm__(R3_ASM_NAME("AGO3_g_stVtblShootSmoke"));
extern char r3n_AGO3_g_stVtblSmoke[] __asm__(R3_ASM_NAME("AGO3_g_stVtblSmoke"));
extern char r3n_AGO3_g_stVtblSnowboardSnowEffect[] __asm__(R3_ASM_NAME("AGO3_g_stVtblSnowboardSnowEffect"));
extern char r3n_AGO3_g_stVtblSphericalRadiance[] __asm__(R3_ASM_NAME("AGO3_g_stVtblSphericalRadiance"));
extern char r3n_AGO3_g_stVtblSpriteDurationFade[] __asm__(R3_ASM_NAME("AGO3_g_stVtblSpriteDurationFade"));
extern char r3n_AGO3_g_stVtblSpriteDurationFade2[] __asm__(R3_ASM_NAME("AGO3_g_stVtblSpriteDurationFade2"));
extern char r3n_AGO3_g_stVtblSpriteZoom[] __asm__(R3_ASM_NAME("AGO3_g_stVtblSpriteZoom"));
extern char r3n_AGO3_g_stVtblSwirlingBubbles[] __asm__(R3_ASM_NAME("AGO3_g_stVtblSwirlingBubbles"));
extern char r3n_AGO3_g_stVtblTransition[] __asm__(R3_ASM_NAME("AGO3_g_stVtblTransition"));
extern char r3n_AGO3_g_stVtblTurningFistSmoke[] __asm__(R3_ASM_NAME("AGO3_g_stVtblTurningFistSmoke"));
extern char r3n_AGO3_g_stVtblWaveEnvelopedFist[] __asm__(R3_ASM_NAME("AGO3_g_stVtblWaveEnvelopedFist"));
extern char r3n_AGO3_g_stVtblWaveEnvelopedFist2[] __asm__(R3_ASM_NAME("AGO3_g_stVtblWaveEnvelopedFist2"));
AGO3_tdstVTable AGO3_g_stVtblBeamWithUVs = {{(void *)(r3n_AGO3_g_stVtblWaveEnvelopedFist + 40)}, (void *)r3n_AGO3_Part_vDoNothing /* DesInit__9AGO3_PartFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_Part_vProcess /* Process__16AGO3_BeamWithUVsFv : même code */, (void *)r3n_AGO3_BeamWithUVs_vDisplay /* Display__16AGO3_BeamWithUVsFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb448 */
AGO3_tdstVTable AGO3_g_stVtblCanRipple = {{(void *)(r3n_AGO3_g_stVtblSwirlingBubbles + 40)}, (void *)r3n_AGO3_Part_vDoNothing /* DesInit__9AGO3_PartFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_CanRipple_vProcess /* Process__14AGO3_CanRippleFv : même code */, (void *)r3n_AGO3_CanRipple_vDisplay /* Display__14AGO3_CanRippleFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb238 */
AGO3_tdstVTable AGO3_g_stVtblChain = {{(void *)(r3n_AGO3_g_stVtblHurricaneUpper + 40)}, (void *)r3n_AGO3_Part_vDoNothing /* DesInit__9AGO3_PartFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_Part_vProcess /* Process__10AGO3_ChainFv : même code */, (void *)r3n_AGO3_Chain_vDisplay /* Display__10AGO3_ChainFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb298 */
AGO3_tdstVTable AGO3_g_stVtblDigitalScoreDisplay = {{(void *)(r3n_AGO3_g_stVtblSnowboardSnowEffect + 40)}, (void *)r3n_AGO3_DigitalScoreDisplay_vDesInit /* DesInit__24AGO3_DigitalScoreDisplayFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_DigitalScoreDisplay_vProcess /* Process__24AGO3_DigitalScoreDisplayFv : même code */, (void *)r3n_AGO3_Part_vDoNothing /* Display__24AGO3_DigitalScoreDisplayFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb148 */
AGO3_tdstVTable AGO3_g_stVtblFistSmoke = {{(void *)(r3n_AGO3_g_stVtblSpriteDurationFade + 40)}, (void *)r3n_AGO3_FistSmoke_vDesInit /* DesInit__14AGO3_FistSmokeFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_FistSmoke_vProcess /* Process__14AGO3_FistSmokeFv : même code */, (void *)r3n_AGO3_FistSmoke_vDisplay /* Display__14AGO3_FistSmokeFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb358 */
AGO3_tdstVTable AGO3_g_stVtblGrowingUVAnimatedFireBall = {{0 /* données+0xb4f0 : cible sans nom */}, (void *)r3n_AGO3_Part_vDoNothing /* DesInit__9AGO3_PartFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_GrowingUVAnimatedFireBall_vProcess /* Process__30AGO3_GrowingUVAnimatedFireBallFv : même code */, (void *)r3n_AGO3_GrowingFireBall_vDisplay /* Display__20AGO3_GrowingFireBallFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb4f8 */
AGO3_tdstVTable AGO3_g_stVtblGrowingUVAnimatedFireBallMoving = {{(void *)(r3n_AGO3_g_stVtblGrowingUVAnimatedFireBall + 40)}, (void *)r3n_AGO3_Part_vDoNothing /* DesInit__9AGO3_PartFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_GrowingUVAnimatedFireBallMoving_vProcess /* Process__36AGO3_GrowingUVAnimatedFireBallMovingFv : même code */, (void *)r3n_AGO3_GrowingUVAnimatedFireBallMoving_vDisplay /* Display__36AGO3_GrowingUVAnimatedFireBallMovingFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb528 */
AGO3_tdstVTable AGO3_g_stVtblLightExplosion = {{(void *)(r3n_AGO3_g_stVtblScoreDisplay + 40)}, (void *)r3n_AGO3_Part_vProcess /* DesInit__19AGO3_LightExplosionFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_LightExplosion_vProcess /* Process__19AGO3_LightExplosionFv : même code */, (void *)r3n_AGO3_LightExplosion_vDisplay /* Display__19AGO3_LightExplosionFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb1a8 */
AGO3_tdstVTable AGO3_g_stVtblLinkChainComputing = {{0 /* données+0xb020 : cible sans nom */}, (void *)r3n_AGO3_LinkChainComputing_vDesInit /* DesInit__23AGO3_LinkChainComputingFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_LinkChainComputing_vProcess /* Process__23AGO3_LinkChainComputingFv : même code */, (void *)r3n_AGO3_LinkChainComputing_vDisplay /* Display__23AGO3_LinkChainComputingFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb028 */
AGO3_tdstVTable AGO3_g_stVtblOrientedTarget = {{(void *)(r3n_AGO3_g_stVtblTransition + 40)}, (void *)r3n_AGO3_Part_vProcess /* DesInit__19AGO3_OrientedTargetFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_Part_vProcess /* Process__19AGO3_OrientedTargetFv : même code */, (void *)r3n_AGO3_OrientedTarget_vDisplay /* Display__19AGO3_OrientedTargetFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb088 */
AGO3_tdstVTable AGO3_g_stVtblScoreDisplay = {{(void *)(r3n_AGO3_g_stVtblDigitalScoreDisplay + 40)}, (void *)r3n_AGO3_Part_vDoNothing /* DesInit__9AGO3_PartFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_DelayedFade_vProcess /* Process__17AGO3_ScoreDisplayFv : même code */, (void *)r3n_AGO3_ScoreDisplay_vDisplay /* Display__17AGO3_ScoreDisplayFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb178 */
AGO3_tdstVTable AGO3_g_stVtblScrollMatUV = {{(void *)(r3n_AGO3_g_stVtblChain + 40)}, (void *)r3n_AGO3_ScrollMatUV_vDesInit /* DesInit__16AGO3_ScrollMatUVFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_ScrollMatUV_vProcess /* Process__16AGO3_ScrollMatUVFv : même code */, (void *)r3n_AGO3_Part_vDoNothing /* Display__16AGO3_ScrollMatUVFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb2c8 */
AGO3_tdstVTable AGO3_g_stVtblShootSmoke = {{(void *)(r3n_AGO3_g_stVtblTurningFistSmoke + 40)}, (void *)r3n_AGO3_Part_vDoNothing /* DesInit__9AGO3_PartFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_ShootSmoke_vProcess /* Process__15AGO3_ShootSmokeFv : même code */, (void *)r3n_AGO3_ShootSmoke_vDisplay /* Display__15AGO3_ShootSmokeFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb3b8 */
AGO3_tdstVTable AGO3_g_stVtblSimpleSparks = {{(void *)(r3n_AGO3_g_stVtblGrowingUVAnimatedFireBallMoving + 40)}, (void *)r3n_AGO3_SimpleSparks_vDesInit /* DesInit__17AGO3_SimpleSparksFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_SimpleSparks_vProcess /* Process__17AGO3_SimpleSparksFv : même code */, (void *)r3n_AGO3_SimpleSparks_vDisplay /* Display__17AGO3_SimpleSparksFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb558 */
AGO3_tdstVTable AGO3_g_stVtblSmoke = {{(void *)(r3n_AGO3_g_stVtblBeamWithUVs + 40)}, (void *)r3n_AGO3_Part_vDoNothing /* DesInit__9AGO3_PartFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_Smoke_vProcess /* Process__10AGO3_SmokeFv : même code */, (void *)r3n_AGO3_Smoke_vDisplay /* Display__10AGO3_SmokeFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb478 */
AGO3_tdstVTable AGO3_g_stVtblSnowboardSnowEffect = {{(void *)(r3n_AGO3_g_stVtblSpriteDurationFade2 + 40)}, (void *)r3n_AGO3_SnowboardSnowEffect_vDesInit /* DesInit__25AGO3_Snowboard_SnowEffectFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_SnowboardSnowEffect_vProcess /* Process__25AGO3_Snowboard_SnowEffectFv : même code */, (void *)r3n_AGO3_SnowboardSnowEffect_vDisplay /* Display__25AGO3_Snowboard_SnowEffectFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb118 */
AGO3_tdstVTable AGO3_g_stVtblSpriteDurationFade = {{(void *)(r3n_AGO3_g_stVtblSpriteZoom + 40)}, (void *)r3n_AGO3_Part_vDoNothing /* DesInit__9AGO3_PartFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_SpriteDurationFade_vProcess /* Process__23AGO3_SpriteDurationFadeFv : même code */, (void *)r3n_AGO3_SpriteDurationFade_vDisplay /* Display__23AGO3_SpriteDurationFadeFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb328 */
AGO3_tdstVTable AGO3_g_stVtblSpriteDurationFade2 = {{(void *)(r3n_AGO3_g_stVtblCustomRipple + 40)}, (void *)r3n_AGO3_Part_vDoNothing /* DesInit__9AGO3_PartFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_DelayedFade_vProcess /* Process__24AGO3_SpriteDurationFade2Fv : même code */, (void *)r3n_AGO3_SpriteDurationFade2_vDisplay /* Display__24AGO3_SpriteDurationFade2FP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb0e8 */
AGO3_tdstVTable AGO3_g_stVtblSpriteZoom = {{(void *)(r3n_AGO3_g_stVtblScrollMatUV + 40)}, (void *)r3n_AGO3_Part_vDoNothing /* DesInit__9AGO3_PartFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_SpriteZoom_vProcess /* Process__15AGO3_SpriteZoomFv : même code */, (void *)r3n_AGO3_SpriteZoom_vDisplay /* Display__15AGO3_SpriteZoomFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb2f8 */
AGO3_tdstVTable AGO3_g_stVtblSwirlingBubbles = {{(void *)(r3n_AGO3_g_stVtblSphericalRadiance + 40)}, (void *)r3n_AGO3_SwirlingBubbles_vDesInit /* DesInit__20AGO3_SwirlingBubblesFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_SwirlingBubbles_vProcess /* Process__20AGO3_SwirlingBubblesFv : même code */, (void *)r3n_AGO3_SwirlingBubbles_vDisplay /* Display__20AGO3_SwirlingBubblesFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb208 */
AGO3_tdstVTable AGO3_g_stVtblTarget = {{(void *)(r3n_AGO3_g_stVtblSmoke + 40)}, (void *)r3n_AGO3_Part_vDoNothing /* DesInit__9AGO3_PartFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_Part_vProcess /* Process__11AGO3_TargetFv : même code */, (void *)r3n_AGO3_Target_vDisplay /* Display__11AGO3_TargetFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb4a8 */
AGO3_tdstVTable AGO3_g_stVtblTransition = {{(void *)(r3n_AGO3_g_stVtblLinkChainComputing + 40)}, (void *)r3n_AGO3_Transition_vDesInit /* DesInit__15AGO3_TransitionFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_Transition_vProcess /* Process__15AGO3_TransitionFv : même code */, (void *)r3n_AGO3_Part_vDoNothing /* Display__15AGO3_TransitionFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb058 */
AGO3_tdstVTable AGO3_g_stVtblTurningFistSmoke = {{(void *)(r3n_AGO3_g_stVtblFistSmoke + 40)}, (void *)r3n_AGO3_Part_vDoNothing /* DesInit__9AGO3_PartFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_TurningFistSmoke_vProcess /* Process__21AGO3_TurningFistSmokeFv : même code */, (void *)r3n_AGO3_TurningFistSmoke_vDisplay /* Display__21AGO3_TurningFistSmokeFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb388 */
AGO3_tdstVTable AGO3_g_stVtblWaveEnvelopedFist = {{(void *)(r3n_AGO3_g_stVtblWaveEnvelopedFist2 + 40)}, (void *)r3n_AGO3_WaveEnvelopedFist_vDesInit /* DesInit__22AGO3_WaveEnvelopedFistFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_WaveEnvelopedFist_vProcess /* Process__22AGO3_WaveEnvelopedFistFv : même code */, (void *)r3n_AGO3_WaveEnvelopedFist_vDisplay /* Display__22AGO3_WaveEnvelopedFistFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb418 */
AGO3_tdstVTable AGO3_g_stVtblWaveEnvelopedFist2 = {{(void *)(r3n_AGO3_g_stVtblShootSmoke + 40)}, (void *)r3n_AGO3_WaveEnvelopedFist2_vDesInit /* DesInit__23AGO3_WaveEnvelopedFist2Fv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_WaveEnvelopedFist2_vProcess /* Process__23AGO3_WaveEnvelopedFist2Fv : même code */, (void *)r3n_AGO3_WaveEnvelopedFist2_vDisplay /* Display__23AGO3_WaveEnvelopedFist2FP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb3e8 */
ubiU32 AGO3_g_ulUnknown169580;   /* données+0x169580 */
#endif /* R3_NATIVE */
