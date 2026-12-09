/*
 * ago_v12.c — AGO, AGO2, AGO3, vague 12 (lot ago_fx) : création des triangles du monde et des particules AGO2,
 * lumière AGO de test (vide), ajout d'un effet AGO3. Globales : src/ago/globals.tsv.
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
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature. */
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

/* ==== AGO : triangles du monde ============================================================================ */

#define AGO_C_xTriangleAlphaInit 255.0f

/* 0xb110 : nouveau triangle (le plus ancien, d'après sa date, est remplacé quand les 200 sont pris) : trois points,
 * six réels, matériau, septième réel converti en entier non signé ; seul le bit AGO_C_ulTriangleFlagCopied des
 * drapeaux est repris */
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
    /* coordonnées recopiées dans l'ordre de l'original : les X des trois points, puis les Y, puis les Z */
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

/* 0xebeb0 : lumière AGO de test : vide dans cette version */
void TestAddAGOLight(ubiU32 ulParam, MTH3D_tdstVector *p_stPos, float *p_xColor, float xRadius)
{
    (void)ulParam;
    (void)p_stPos;
    (void)p_xColor;
    (void)xRadius;
}

/* ==== AGO2 : création d'une particule ===================================================================== */

#define AGO2_C_ulMaxParts 300
#define AGO2_C_xInitZValue 1.0f
#define AGO2_C_xInitAlpha 255.0f
#define AGO2_C_xInitFadeSpeed 100.0f
#define AGO2_C_xInitShrinkSpeed 1.0f
#define AGO2_C_xInitLowerZLimit 0.0f

/* 0x21140 : particule AGO2 du type ulType (300 au plus) : remise à zéro, heure de création, positions de départ et
 * d'arrivée (V1, V2), matériaux, fonctions de rappel du type, objet, valeurs par défaut ; puis le créateur du type
 * la remplit et rend non nul si elle est gardée (alors seulement le compte augmente). Rend la particule, ou NULL si
 * le tableau est plein, le type hors table ou incomplet (affichage, traitement ou création absent). */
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
    p_stPart->ulSpriteFlags = AGO_fn_ulFloatToU32(GLI_g_xCurrentTime);   /* +0x28 : heure de création */
    p_stPart->xZValue = AGO2_C_xInitZValue;
    p_stPart->ulType = ulType;
    p_stPart->stPosition.xX = p_stV1->xX;
    p_stPart->stPosition.xY = p_stV1->xY;
    p_stPart->stPosition.xZ = p_stV1->xZ;
    R3_CopyWord(&p_stPart->ulUnknown44, &p_stV1->xW);
    p_stPart->stEnd.xX = p_stV2->xX;
    p_stPart->stEnd.xY = p_stV2->xY;
    p_stPart->stEnd.xZ = p_stV2->xZ;
    R3_CopyWord(&p_stPart->ulUnknown54, &p_stV2->xW);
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

/* ==== AGO3 : ajout d'un effet objet (classe C++) ========================================================= */

extern ubiU32 AGO3_g_a_ulPartHandles[AGO3_C_ulMaxParts];
extern ubiU32 AGO3_g_ulNbParts;
extern ubiU32 AGO3_g_ulLastHandle;
extern ubiU32 AGO3_g_bReInitInProgress;
extern ubiU32 AGO3_g_ulReInitId;
extern ubiU32 AGO3_g_ulTransitionHandle;
extern AGO3_tdstDigitalScoreSlot AGO3_g_stDigitalScore;
extern ubiS8 AGO_g_bUseCustomIconUVs;
extern MTH_tdxReal AGO_g_a2_xIconUV1[3];
extern MTH_tdxReal AGO_g_xUnknown28cb4;
extern ubiU32 AGO3_g_a10_ulSphericalRadianceHandles[10];
extern ubiU32 AGO3_g_ulSwirlingBubblesHandle;
extern ubiU32 AGO3_g_ulFistSmokeHandle;
extern void *AGO3_g_p_vTurningFistSmoke;
extern ubiU32 AGO3_g_ulWaveEnvelopedFistHandle;
extern ubiU32 AGO3_g_ulWaveEnvelopedFist2Handle;
extern ubiU32 AGO3_g_ulUnknown169580;
extern ubiU32 AGO3_g_ulLinkChainComputingHandle;
extern MTH_tdxReal AGO3_g_xScoreSizeReference;
extern MTH_tdxReal AGO3_g_xScoreUnknown1693f8;
extern MTH_tdxReal AGO3_g_xScoreUnknown1693fc;
extern ubiU32 AGO3_g_ulScoreUnknown1694a0;
extern char AGO3_g_szTransitionDots[];

/* Tables des méthodes virtuelles des classes AGO3 (données du fragment ; le constructeur pose d'abord celle de la
 * base AGO3_Part, puis celle de la classe) */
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
 * décoré : les raccords du banc ne déplacent aucun registre, le réel vient après les entiers) */
#define AGO3_M_INIT_PARAMS                                                                                         \
    void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2, void *p_stMaterial, MTH_tdxReal xSize
void Init__17AGO3_SimpleSparksFP17MTH3D_tdstVector_P17GLI_tdstMaterial_P17MTH3D_tdstVector_f(
    void *p_vThis, MTH3D_tdstVector *p_stPos1, void *p_stMaterial, MTH3D_tdstVector *p_stPos2, MTH_tdxReal xSize);
void Init__11AGO3_TargetFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(AGO3_M_INIT_PARAMS);
void Init__16AGO3_BeamWithUVsFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_ff(
    void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2, void *p_stMaterial, MTH_tdxReal xWidth,
    MTH_tdxReal xSize);
void Init__36AGO3_GrowingUVAnimatedFireBallMovingFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
    AGO3_M_INIT_PARAMS);
void Init__22AGO3_WaveEnvelopedFistFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(AGO3_M_INIT_PARAMS);
void Init__15AGO3_ShootSmokeFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(AGO3_M_INIT_PARAMS);
void Init__23AGO3_WaveEnvelopedFist2FP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(AGO3_M_INIT_PARAMS);
void Init__21AGO3_TurningFistSmokeFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(AGO3_M_INIT_PARAMS);
void Init__14AGO3_FistSmokeFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(AGO3_M_INIT_PARAMS);
void Init__23AGO3_SpriteDurationFadeFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(AGO3_M_INIT_PARAMS);
void Init__15AGO3_SpriteZoomFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(AGO3_M_INIT_PARAMS);
void Init__16AGO3_ScrollMatUVFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(AGO3_M_INIT_PARAMS);
void Init__10AGO3_ChainFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(AGO3_M_INIT_PARAMS);
void Init__10AGO3_SmokeFP17MTH3D_tdstVector_P17GLI_tdstMaterial_f(void *p_vThis, MTH3D_tdstVector *p_stPos1,
                                                                    void *p_stMaterial, MTH_tdxReal xSize);
void Init__19AGO3_HurricaneUpperFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(AGO3_M_INIT_PARAMS);
void Init__14AGO3_CanRippleFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(AGO3_M_INIT_PARAMS);
void Init__20AGO3_SwirlingBubblesFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(AGO3_M_INIT_PARAMS);
void Init__22AGO3_SphericalRadianceFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(AGO3_M_INIT_PARAMS);
void Init__19AGO3_LightExplosionFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(AGO3_M_INIT_PARAMS);
void Init__17AGO3_ScoreDisplayFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(AGO3_M_INIT_PARAMS);
void Init__24AGO3_DigitalScoreDisplayFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(AGO3_M_INIT_PARAMS);
void Init__25AGO3_Snowboard_SnowEffectFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(AGO3_M_INIT_PARAMS);
void Init__24AGO3_SpriteDurationFade2FP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(AGO3_M_INIT_PARAMS);
void Init__17AGO3_CustomRippleFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(AGO3_M_INIT_PARAMS);
void Init__19AGO3_OrientedTargetFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(AGO3_M_INIT_PARAMS);
void Init__23AGO3_LinkChainComputingFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(AGO3_M_INIT_PARAMS);
void SetSizes__24AGO3_DigitalScoreDisplayFf(void *p_vThis, MTH_tdxReal xSize);
void __ct__19AGO3_HurricaneUpperFv(void *p_vThis);
void __ct__22AGO3_SphericalRadianceFv(void *p_vThis);
void __ct__17AGO3_CustomRippleFv(void *p_vThis);
/* constructeurs et destructeurs des éléments des tableaux construits par __construct_array */
void __ct__23AGO3Smoke_InternalData_Fv(void *p_vThis);
void __dt__23AGO3Smoke_InternalData_Fv(void *p_vThis, ubiS16 wFlags);
void __ct__18AGO3_FS_SpriteDataFv(void *p_vThis);
void __dt__18AGO3_FS_SpriteDataFv(void *p_vThis, ubiS16 wFlags);
void __ct__19AGO3_TFS_SpriteDataFv(void *p_vThis);
void __dt__19AGO3_TFS_SpriteDataFv(void *p_vThis, ubiS16 wFlags);

/* Types d'effets AGO3 (premier paramètre d'AGO3_vAddPart) */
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

/* Tailles des objets (octets, disposition de la version Mac : blocs AGO2_MEM) */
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

/* Tableaux d'éléments construits par __construct_array */
#define AGO3_C_ulSmokeDataOffset 32           /* 8 éléments AGO3Smoke_InternalData_ de 56 octets */
#define AGO3_C_ulSmokeDataSize 56
#define AGO3_C_ulSmokeDataCount 8
#define AGO3_C_ulFistSpritesOffset 64         /* 100 sprites (AGO3_FS_SpriteData : 512 o, AGO3_TFS_SpriteData : 572 o) */
#define AGO3_C_ulFSSpriteSize 512
#define AGO3_C_ulTFSSpriteSize 572
#define AGO3_C_ulFistSpritesCount 100

#define AGO3_C_ulNbSphericalRadiance 10       /* objets SphericalRadiance repérés par |taille| (0 au-delà de 9) */
#define AGO3_C_ulCanRippleNbRings 4

/* Réels (code+0x296304) */
#define AGO3_C_xRandMax 32767.0f
#define AGO3_C_xFireBallUnknown30Min -5.0f
#define AGO3_C_xFireBallUnknown30Range 10.0f
#define AGO3_C_xFireBallUnknown2cMin 0.5f
#define AGO3_C_xFireBallUnknown2cRange 0.5f
#define AGO3_C_xFireBallUnknown20Min 0.5f
#define AGO3_C_xFireBallUnknown20Range 1.5f
#define AGO3_C_xWaveFistSpeed 0.0166666694f
#define AGO3_C_xWaveFist2Speed 0.00740740821f
#define AGO3_C_xFistSmokeSpeed 0.0148148164f
#define AGO3_C_xCanRippleUnknown20 0.400000006f
#define AGO3_C_xScoreDefaultSize 16.25f
#define AGO3_C_xSnowUnknown20 0.200000003f
#define AGO3_C_xSnowUnknown24 2.0f
#define AGO3_C_xSnowUnknown28 1.22173059f     /* 70 degrés */
#define AGO3_C_xOrientedTargetAngle 0.523598790f /* 30 degrés */
#define AGO3_C_xTransitionMessageDelay 2.0f

/* ---- vues des objets (champs posés par les constructeurs en ligne d'AGO3_vAddPart) ---- */
typedef struct AGO3_tdstGrowingFireBall {
    AGO3_tdstObject stPart;
    MTH_tdxReal xUnknown20;                   /* +0x20 0,5 à 2 au hasard */
    ubiU8 aUnknown24[0x2c - 0x24];
    MTH_tdxReal xUnknown2c;                   /* +0x2c 0,5 à 1 au hasard */
    MTH_tdxReal xUnknown30;                   /* +0x30 -5 à 5 au hasard */
} AGO3_tdstGrowingFireBall;

typedef struct AGO3_tdstWaveFist {          /* AGO3_WaveEnvelopedFist et AGO3_WaveEnvelopedFist2 */
    AGO3_tdstObject stPart;
    MTH_tdxReal xSpeed;                       /* +0x20 (supposé) */
    ubiU8 aUnknown24[0x3c - 0x24];
    ubiU32 a6_ulUnknown3c[6];                 /* +0x3c remis à zéro */
} AGO3_tdstWaveFist;

typedef struct AGO3_tdstFistSmoke {         /* AGO3_FistSmoke et AGO3_TurningFistSmoke */
    AGO3_tdstObject stPart;
    MTH_tdxReal xSpeed;                       /* +0x20 (supposé) */
    ubiU8 aUnknown24[0x28 - 0x24];
    ubiU32 a6_ulUnknown28[6];                 /* +0x28 remis à zéro */
    ubiU8 a_ucSprites[1];                     /* +0x40 100 sprites */
} AGO3_tdstFistSmoke;

typedef struct AGO3_tdstCanRippleRing {
    ubiU8 aUnknown00[0x0c];
    ubiU32 bUnknown0c;                        /* +0x0c 0 pour le premier anneau, 1 pour les autres */
} AGO3_tdstCanRippleRing;
typedef struct AGO3_tdstCanRipple {
    AGO3_tdstObject stPart;
    MTH_tdxReal xUnknown20;                   /* +0x20 */
    MTH_tdxReal xUnknown24;                   /* +0x24 */
    MTH_tdxReal xUnknown28;                   /* +0x28 */
    AGO3_tdstCanRippleRing a4_stRings[AGO3_C_ulCanRippleNbRings]; /* +0x2c */
    ubiU8 aUnknown6c[0x70 - 0x6c];
    ubiU32 ulUnknown70;                       /* +0x70 */
    ubiU8 aUnknown74[0x8c - 0x74];
    ubiU32 ulUnknown8c;                       /* +0x8c */
} AGO3_tdstCanRipple;

typedef struct AGO3_tdstSwirlingBubbles {
    AGO3_tdstObject stPart;
    ubiU8 aUnknown20[0x2c - 0x20];
    MTH_tdxReal a3_xUnknown2c[3];             /* +0x2c */
    MTH_tdxReal xUnknown38;                   /* +0x38 */
    ubiU32 a5_ulUnknown3c[5];                 /* +0x3c */
} AGO3_tdstSwirlingBubbles;

typedef struct AGO3_tdstSphericalRadiance {
    ubiU8 aUnknown00[0x544];
    ubiU32 ulIndex;                           /* +0x544 rang dans AGO3_g_a10_ulSphericalRadianceHandles */
} AGO3_tdstSphericalRadiance;

typedef struct AGO3_tdstLightExplosion {
    AGO3_tdstObject stPart;
    ubiU8 aUnknown20[0x34 - 0x20];
    MTH_tdxReal xUnknown34;                   /* +0x34 */
    ubiU8 aUnknown38[0x3c - 0x38];
    ubiU32 ulUnknown3c;                       /* +0x3c */
} AGO3_tdstLightExplosion;

typedef struct AGO3_tdstDigitalScoreView {  /* AGO3_DigitalScoreDisplay (vue d'AGO3_vAddPart) */
    AGO3_tdstObject stPart;
    ubiU32 ulUnknown20;                       /* +0x20 1 à la création */
    ubiU32 ulUnknown24;                       /* +0x24 */
    MTH_tdxReal xUnknown28;                   /* +0x28 */
    ubiU8 aUnknown2c[0x40 - 0x2c];
    ubiU32 ulUnknown40;                       /* +0x40 */
    ubiU32 ulUnknown44;                       /* +0x44 */
    ubiU8 aUnknown48[0x54 - 0x48];
    MTH_tdxReal xUnknown54;                   /* +0x54 */
    ubiU32 ulScoreIndex;                      /* +0x58 0 ou 1 : case de AGO3_g_stDigitalScore */
} AGO3_tdstDigitalScoreView;

typedef struct AGO3_tdstSnowEffect {
    AGO3_tdstObject stPart;
    MTH_tdxReal a3_xUnknown20[3];             /* +0x20 */
    ubiU8 aUnknown2c[0x954 - 0x2c];
    ubiU32 a4_ulUnknown954[4];                /* +0x954 */
    ubiU8 aUnknown964[0x978 - 0x964];
    ubiU32 ulUnknown978;                      /* +0x978 1 à la création */
    MTH_tdxReal a3_xUnknown97c[3];            /* +0x97c */
} AGO3_tdstSnowEffect;

typedef struct AGO3_tdstOrientedTarget {
    AGO3_tdstObject stPart;
    ubiU8 aUnknown20[0x2c - 0x20];
    MTH_tdxReal xAngle;                       /* +0x2c (supposé) */
} AGO3_tdstOrientedTarget;

typedef struct AGO3_tdstTransitionView {    /* AGO3_Transition (vue d'AGO3_vAddPart ; voir aussi ago3_v11.c) */
    AGO3_tdstObject stPart;
    MTH_tdxReal xUnknown20;                   /* +0x20 1 à la création ; AGO_g_a2_xIconUV1[0] s'il est imposé */
    MTH_tdxReal xMessageDelay;                /* +0x24 2 à la création ; AGO_g_a2_xIconUV1[1] + xUnknown20 s'il est
                                                 imposé (délai du message de chargement, ago3_v11.c) */
    MTH_tdxReal xElapsed;                     /* +0x28 */
    MTH_tdxReal xUnknown2c;                   /* +0x2c */
    ubiU8 aUnknown30[0x68 - 0x30];
    ubiU32 ulNbDots;                          /* +0x68 longueur de « ... » */
} AGO3_tdstTransitionView;

typedef struct AGO3_tdstLinkChainComputing {
    ubiU8 aUnknown00[0x75c];
    MTH_tdxReal xUnknown75c;                  /* +0x75c */
} AGO3_tdstLinkChainComputing;

#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
R3_CHECK_OFFSET(AGO3_tdstCanRipple, ulUnknown8c, 0x8c);
R3_CHECK_OFFSET(AGO3_tdstSwirlingBubbles, a5_ulUnknown3c, 0x3c);
R3_CHECK_OFFSET(AGO3_tdstDigitalScoreView, ulScoreIndex, 0x58);
R3_CHECK_OFFSET(AGO3_tdstSnowEffect, a3_xUnknown97c, 0x97c);
R3_CHECK_OFFSET(AGO3_tdstTransitionView, ulNbDots, 0x68);
R3_CHECK_OFFSET(AGO3_tdstFistSmoke, a_ucSprites, 0x40);
R3_CHECK_OFFSET(AGO3_tdstWaveFist, a6_ulUnknown3c, 0x3c);
R3_CHECK_OFFSET(AGO3_tdstGrowingFireBall, xUnknown30, 0x30);
#endif

/* Emplacement d'un nouvel objet AGO3. Hors réinitialisation : bloc AGO2_MEM de ulSize octets (*p_bNew = 1 : à
 * construire, puis à inscrire par AGO3_fn_vRegisterPart ; échec de l'allocation : dernière poignée remise à 0, NULL).
 * Pendant AGO3_ReInit : l'objet existant de la poignée AGO3_g_ulReInitId (*p_bNew = 0). Rend l'objet (NULL possible) ;
 * *p_ulHandle : sa poignée. */
static void *AGO3_fn_p_vAllocPart(ubiU32 ulSize, ubiU32 *p_ulHandle, ubiU32 *p_bNew)
{
    ubiU32 ulHandle;

    *p_bNew = 0;
    if (AGO3_g_bReInitInProgress != 0) {
        ulHandle = AGO3_g_ulReInitId;
        *p_ulHandle = ulHandle;
        return AGO2_MEM_GetPointerFromHandle(ulHandle);
    }
    ulHandle = AGO2_MEM_Alloc(ulSize);
    *p_ulHandle = ulHandle;
    if (ulHandle == 0) {
        AGO3_g_ulLastHandle = 0;
        return NULL;
    }
    *p_bNew = 1;
    return AGO2_MEM_GetPointerFromHandle(ulHandle);
}

/* Inscription d'un objet créé (même si son bloc n'a pas d'adresse) : place libre ulSlot, dernière poignée, compte */
static void AGO3_fn_vRegisterPart(ubiU32 ulSlot, ubiU32 ulHandle)
{
    ubiU32 ulNb = AGO3_g_ulNbParts;

    AGO3_g_a_ulPartHandles[ulSlot] = ulHandle;
    AGO3_g_ulLastHandle = ulHandle;
    AGO3_g_ulNbParts = ulNb + 1;
}

/* Objet dont le constructeur ne fait que poser sa table de méthodes virtuelles (cas le plus courant) */
static AGO3_tdstObject *AGO3_fn_p_stNewPart(ubiU32 ulSize, ubiU32 ulSlot, AGO3_tdstVTable *p_stVtbl)
{
    ubiU32 ulHandle, bNew;
    AGO3_tdstObject *p_stObject = (AGO3_tdstObject *)AGO3_fn_p_vAllocPart(ulSize, &ulHandle, &bNew);

    if (bNew) {
        if (p_stObject != NULL)
            p_stObject->p_stVTable = p_stVtbl;     /* après celle d'AGO3_Part */
        AGO3_fn_vRegisterPart(ulSlot, ulHandle);
    }
    return p_stObject;
}

/* Champs de la base AGO3_Part posés par les types 1 et 4 */
static void AGO3_fn_vInitBasePart(AGO3_tdstObject *p_stObject, MTH3D_tdstVector *p_stPos, void *p_stMaterial)
{
    p_stObject->bDead = 0;
    p_stObject->stPosition.xX = p_stPos->xX;
    p_stObject->stPosition.xY = p_stPos->xY;
    p_stObject->stPosition.xZ = p_stPos->xZ;
    p_stObject->xUnknown10 = 1.0f;
    p_stObject->p_stMaterial = (AGO_tdstMaterial_ *)p_stMaterial;
    p_stObject->xBirthTime = GLI_g_xCurrentTime;
}

/* Réel tiré au hasard : xMin + xRange × rand() / 32767 */
static MTH_tdxReal AGO3_fn_xRandom(MTH_tdxReal xMin, MTH_tdxReal xRange)
{
    return xMin + xRange * (MTH_tdxReal)rand() / AGO3_C_xRandMax;
}

/* Vitesse des poings ondulants, réduite par AGO_g_xUnknown28cb4 quand les UV d'icône sont imposées */
static void AGO3_fn_vInitWaveFist(AGO3_tdstWaveFist *p_stFist, AGO3_tdstVTable *p_stVtbl, MTH_tdxReal xSpeed)
{
    ubiU32 i;

    p_stFist->stPart.p_stVTable = p_stVtbl;
    for (i = 0; i < 6; i++)
        p_stFist->a6_ulUnknown3c[i] = 0;
    p_stFist->xSpeed = xSpeed;
    if (AGO_g_bUseCustomIconUVs != 0)
        p_stFist->xSpeed = p_stFist->xSpeed * AGO_g_xUnknown28cb4;
}

/* Compteur à chiffres (types 28 et 29) : constructeur en ligne */
static void AGO3_fn_vConstructDigitalScore(AGO3_tdstDigitalScoreView *p_stScore)
{
    p_stScore->stPart.p_stVTable = &AGO3_g_stVtblDigitalScoreDisplay;
    if (AGO3_g_xScoreSizeReference == 0.0f)
        SetSizes__24AGO3_DigitalScoreDisplayFf(p_stScore, AGO3_C_xScoreDefaultSize);
    p_stScore->ulUnknown20 = 1;
    AGO3_g_xScoreUnknown1693fc = 0.0f;
    AGO3_g_xScoreUnknown1693f8 = 1.0f;
    p_stScore->ulUnknown24 = 0;
    p_stScore->xUnknown28 = 0.0f;
    p_stScore->ulUnknown44 = 0;
    p_stScore->ulUnknown40 = 0;
    AGO3_g_ulScoreUnknown1694a0 = 0;
    p_stScore->xUnknown54 = 0.0f;
}

/* Compteur à chiffres ulIndex (0 : type 28, 1 : type 29) : créé s'il n'existe pas, puis initialisé */
static void AGO3_fn_vAddDigitalScore(ubiU32 ulIndex, ubiU32 *p_ulScoreHandle, ubiU32 ulSlot, MTH3D_tdstVector *p_stPos1,
                                     MTH3D_tdstVector *p_stPos2, void *p_stMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstDigitalScoreView *p_stScore;
    ubiU32 ulHandle, bNew;

    if (*p_ulScoreHandle != 0) {
        Init__24AGO3_DigitalScoreDisplayFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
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
    Init__24AGO3_DigitalScoreDisplayFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
        p_stScore, p_stPos1, p_stPos2, p_stMaterial, xSize);
}

/* Réels imposés par AGO_g_bUseCustomIconUVs (les « UV d'icône » servent ici de paramètres de la transition) :
 * [0] remplace xUnknown20 s'il est non nul, [1] + xUnknown20 remplace le délai du message si [1] est non nul */
static void AGO3_fn_vTransitionCustomUVs(AGO3_tdstTransitionView *p_stTransition)
{
    if (AGO_g_bUseCustomIconUVs == 0)
        return;
    if (AGO_g_a2_xIconUV1[0] != 0.0f)
        p_stTransition->xUnknown20 = AGO_g_a2_xIconUV1[0];
    if (AGO_g_a2_xIconUV1[1] != 0.0f)
        p_stTransition->xMessageDelay = AGO_g_a2_xIconUV1[1] + p_stTransition->xUnknown20;
}

/* 0x22530 : crée (ou, pendant AGO3_ReInit, réinitialise) l'effet AGO3 du type donné dans la première place libre des
 * 2 048 : objet C++ alloué dans un bloc AGO2_MEM, construit, inscrit, puis initialisé par sa méthode Init. Certains
 * types sont uniques (poings, bulles, transition, compteurs…) : s'ils existent, seul Init est rappelé. Les seconds
 * point, matériau et taille ne servent qu'au type 9 (premier réel du point p_stPos3). Rien sans place libre. */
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
            Init__17AGO3_SimpleSparksFP17MTH3D_tdstVector_P17GLI_tdstMaterial_P17MTH3D_tdstVector_f(
                p_stObject, p_stPos1, p_stMaterial, p_stPos2, xSize);
        return;

    case AGO3_C_ulTypeGrowingUVAnimatedFireBall: {
        AGO3_tdstGrowingFireBall *p_stBall = (AGO3_tdstGrowingFireBall *)AGO3_fn_p_stNewPart(
            AGO3_C_ulSizeGrowingUVAnimatedFireBall, ulSlot, &AGO3_g_stVtblGrowingUVAnimatedFireBall);

        if (p_stBall == NULL)
            return;
        p_stBall->xUnknown30 = AGO3_fn_xRandom(AGO3_C_xFireBallUnknown30Min, AGO3_C_xFireBallUnknown30Range);
        p_stBall->xUnknown2c = AGO3_fn_xRandom(AGO3_C_xFireBallUnknown2cMin, AGO3_C_xFireBallUnknown2cRange);
        AGO3_fn_vInitBasePart(&p_stBall->stPart, p_stPos1, p_stMaterial);
        p_stBall->xUnknown20 = AGO3_fn_xRandom(AGO3_C_xFireBallUnknown20Min, AGO3_C_xFireBallUnknown20Range);
        return;
    }

    case AGO3_C_ulTypeTarget:
        p_stObject = AGO3_fn_p_stNewPart(AGO3_C_ulSizeTarget, ulSlot, &AGO3_g_stVtblTarget);
        if (p_stObject != NULL)
            Init__11AGO3_TargetFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
                p_stObject, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;

    case AGO3_C_ulTypeReset169580:
        AGO3_g_ulUnknown169580 = 0;
        return;

    case AGO3_C_ulTypeBeamWithUVs:
        p_stObject = AGO3_fn_p_stNewPart(AGO3_C_ulSizeBeamWithUVs, ulSlot, &AGO3_g_stVtblBeamWithUVs);
        if (p_stObject != NULL)
            Init__16AGO3_BeamWithUVsFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_ff(
                p_stObject, p_stPos1, p_stPos2, p_stMaterial, p_stPos3->xX, xSize);
        return;

    case AGO3_C_ulTypeGrowingUVAnimatedFireBallMoving:
        p_stObject = AGO3_fn_p_stNewPart(AGO3_C_ulSizeGrowingUVAnimatedFireBallMoving, ulSlot,
                                         &AGO3_g_stVtblGrowingUVAnimatedFireBallMoving);
        if (p_stObject != NULL)
            Init__36AGO3_GrowingUVAnimatedFireBallMovingFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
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
                        AGO3_fn_vInitWaveFist(p_stFist, &AGO3_g_stVtblWaveEnvelopedFist, AGO3_C_xWaveFistSpeed);
                    else
                        AGO3_fn_vInitWaveFist(p_stFist, &AGO3_g_stVtblWaveEnvelopedFist2, AGO3_C_xWaveFist2Speed);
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
            Init__22AGO3_WaveEnvelopedFistFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
                p_stFist, p_stPos1, p_stPos2, p_stMaterial, xSize);
        else
            Init__23AGO3_WaveEnvelopedFist2FP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
                p_stFist, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;
    }

    case AGO3_C_ulTypeShootSmoke:
        p_stObject = AGO3_fn_p_stNewPart(AGO3_C_ulSizeShootSmoke, ulSlot, &AGO3_g_stVtblShootSmoke);
        if (p_stObject != NULL)
            Init__15AGO3_ShootSmokeFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
                p_stObject, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;

    case AGO3_C_ulTypeTurningFistSmoke: {
        /* unique : le constructeur range l'objet lui-même (et non sa poignée) dans AGO3_g_p_vTurningFistSmoke */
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
                    p_stSmoke->xSpeed = AGO3_C_xFistSmokeSpeed;
                }
                AGO3_fn_vRegisterPart(ulSlot, ulHandle);
            }
            if (p_stSmoke == NULL)
                return;
        }
        Init__21AGO3_TurningFistSmokeFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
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
                    p_stSmoke->xSpeed = AGO3_C_xFistSmokeSpeed;
                }
                AGO3_fn_vRegisterPart(ulSlot, ulHandle);
            }
            if (p_stSmoke == NULL)
                return;
            AGO3_g_ulFistSmokeHandle = ulHandle;
        } else {
            p_stSmoke = (AGO3_tdstFistSmoke *)AGO2_MEM_GetPointerFromHandle(AGO3_g_ulFistSmokeHandle);
        }
        Init__14AGO3_FistSmokeFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
            p_stSmoke, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;
    }

    case AGO3_C_ulTypeSpriteDurationFade:
        p_stObject = AGO3_fn_p_stNewPart(AGO3_C_ulSizeSpriteDurationFade, ulSlot, &AGO3_g_stVtblSpriteDurationFade);
        if (p_stObject != NULL)
            Init__23AGO3_SpriteDurationFadeFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
                p_stObject, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;

    case AGO3_C_ulTypeSpriteZoom:
        p_stObject = AGO3_fn_p_stNewPart(AGO3_C_ulSizeSpriteZoom, ulSlot, &AGO3_g_stVtblSpriteZoom);
        if (p_stObject != NULL)
            Init__15AGO3_SpriteZoomFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
                p_stObject, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;

    case AGO3_C_ulTypeScrollMatUV:
        p_stObject = AGO3_fn_p_stNewPart(AGO3_C_ulSizeScrollMatUV, ulSlot, &AGO3_g_stVtblScrollMatUV);
        if (p_stObject != NULL)
            Init__16AGO3_ScrollMatUVFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
                p_stObject, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;

    case AGO3_C_ulTypeChain:
        p_stObject = AGO3_fn_p_stNewPart(AGO3_C_ulSizeChain, ulSlot, &AGO3_g_stVtblChain);
        if (p_stObject != NULL)
            Init__10AGO3_ChainFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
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
            Init__10AGO3_SmokeFP17MTH3D_tdstVector_P17GLI_tdstMaterial_f(p_stObject, p_stPos1, p_stMaterial, xSize);
        return;

    case AGO3_C_ulTypeHurricaneUpper:
    case AGO3_C_ulTypeCustomRipple: {
        ubiU32 bHurricane = ulType == AGO3_C_ulTypeHurricaneUpper;

        p_stObject = (AGO3_tdstObject *)AGO3_fn_p_vAllocPart(
            bHurricane ? AGO3_C_ulSizeHurricaneUpper : AGO3_C_ulSizeCustomRipple, &ulHandle, &bNew);
        if (bNew) {
            if (p_stObject != NULL) {
                if (bHurricane)
                    __ct__19AGO3_HurricaneUpperFv(p_stObject);
                else
                    __ct__17AGO3_CustomRippleFv(p_stObject);
            }
            AGO3_fn_vRegisterPart(ulSlot, ulHandle);
        }
        if (p_stObject == NULL)
            return;
        if (bHurricane)
            Init__19AGO3_HurricaneUpperFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
                p_stObject, p_stPos1, p_stPos2, p_stMaterial, xSize);
        else
            Init__17AGO3_CustomRippleFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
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
                p_stRipple->xUnknown20 = AGO3_C_xCanRippleUnknown20;
                p_stRipple->xUnknown24 = 0.0f;
                p_stRipple->xUnknown28 = 0.0f;
                p_stRipple->ulUnknown8c = 1;
                p_stRipple->ulUnknown70 = 0;
                for (i = 0; i < AGO3_C_ulCanRippleNbRings; i++)
                    p_stRipple->a4_stRings[i].bUnknown0c = i != 0;
            }
            AGO3_fn_vRegisterPart(ulSlot, ulHandle);
        }
        if (p_stRipple != NULL)
            Init__14AGO3_CanRippleFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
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
                    p_stBubbles->xUnknown38 = 0.0f;
                    for (i = 0; i < 5; i++)
                        p_stBubbles->a5_ulUnknown3c[i] = 0;
                    for (i = 0; i < 3; i++)
                        p_stBubbles->a3_xUnknown2c[i] = 0.0f;
                }
                AGO3_fn_vRegisterPart(ulSlot, ulHandle);
            }
            if (p_stBubbles == NULL)
                return;
            AGO3_g_ulSwirlingBubblesHandle = ulHandle;
        } else {
            p_stBubbles = (AGO3_tdstSwirlingBubbles *)AGO2_MEM_GetPointerFromHandle(AGO3_g_ulSwirlingBubblesHandle);
        }
        Init__20AGO3_SwirlingBubblesFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
            p_stBubbles, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;
    }

    case AGO3_C_ulTypeSphericalRadiance: {
        /* xSize : rang de l'objet (|partie entière|, 0 au-delà de 9) ; négatif : l'objet existant est arrêté */
        ubiS32 lValue = R3_FloatToS32(xSize);
        ubiU32 ulAbs = lValue < 0 ? 0u - (ubiU32)lValue : (ubiU32)lValue;
        ubiU32 ulIndex = ulAbs <= AGO3_C_ulNbSphericalRadiance - 1 ? ulAbs : 0;
        AGO3_tdstSphericalRadiance *p_stRadiance;

        if (lValue >= 0 && AGO3_g_a10_ulSphericalRadianceHandles[ulIndex] == 0) {
            p_stRadiance =
                (AGO3_tdstSphericalRadiance *)AGO3_fn_p_vAllocPart(AGO3_C_ulSizeSphericalRadiance, &ulHandle, &bNew);
            if (bNew) {
                if (p_stRadiance != NULL)
                    __ct__22AGO3_SphericalRadianceFv(p_stRadiance);
                AGO3_fn_vRegisterPart(ulSlot, ulHandle);
            }
            if (p_stRadiance == NULL)
                return;
            p_stRadiance->ulIndex = ulIndex;
            AGO3_g_a10_ulSphericalRadianceHandles[ulIndex] = ulHandle;
            Init__22AGO3_SphericalRadianceFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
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
            Init__22AGO3_SphericalRadianceFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
                AGO2_MEM_GetPointerFromHandle(ulHandle), p_stPos1, p_stPos2, p_stMaterial, 0.0f);
        }
        return;
    }

    case AGO3_C_ulTypeLightExplosion: {
        AGO3_tdstLightExplosion *p_stExplosion =
            (AGO3_tdstLightExplosion *)AGO3_fn_p_vAllocPart(AGO3_C_ulSizeLightExplosion, &ulHandle, &bNew);

        if (bNew) {
            if (p_stExplosion != NULL) {
                p_stExplosion->stPart.p_stVTable = &AGO3_g_stVtblLightExplosion;
                p_stExplosion->xUnknown34 = 0.0f;
                p_stExplosion->ulUnknown3c = 0;
            }
            AGO3_fn_vRegisterPart(ulSlot, ulHandle);
        }
        if (p_stExplosion != NULL)
            Init__19AGO3_LightExplosionFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
                p_stExplosion, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;
    }

    case AGO3_C_ulTypeScoreDisplay:
        p_stObject = AGO3_fn_p_stNewPart(AGO3_C_ulSizeScoreDisplay, ulSlot, &AGO3_g_stVtblScoreDisplay);
        if (p_stObject != NULL)
            Init__17AGO3_ScoreDisplayFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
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
                p_stSnow->a3_xUnknown20[0] = AGO3_C_xSnowUnknown20;
                p_stSnow->a3_xUnknown20[1] = AGO3_C_xSnowUnknown24;
                p_stSnow->a3_xUnknown20[2] = AGO3_C_xSnowUnknown28;
                p_stSnow->ulUnknown978 = 1;
                for (i = 0; i < 3; i++)
                    p_stSnow->a3_xUnknown97c[i] = 0.0f;
                for (i = 0; i < 4; i++)
                    p_stSnow->a4_ulUnknown954[i] = 0;
            }
            AGO3_fn_vRegisterPart(ulSlot, ulHandle);
        }
        if (p_stSnow != NULL)
            Init__25AGO3_Snowboard_SnowEffectFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
                p_stSnow, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;
    }

    case AGO3_C_ulTypeSpriteDurationFade2:
        p_stObject = AGO3_fn_p_stNewPart(AGO3_C_ulSizeSpriteDurationFade2, ulSlot, &AGO3_g_stVtblSpriteDurationFade2);
        if (p_stObject != NULL)
            Init__24AGO3_SpriteDurationFade2FP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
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
            Init__19AGO3_OrientedTargetFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
                p_stTarget, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;
    }

    case AGO3_C_ulTypeTransition: {
        /* transition unique ; pas d'Init : seules les UV d'icône imposées sont reportées */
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
                p_stTransition->xUnknown20 = 1.0f;
                p_stTransition->xMessageDelay = AGO3_C_xTransitionMessageDelay;
                p_stTransition->xUnknown2c = 0.0f;
                p_stTransition->xElapsed = 0.0f;
                p_stTransition->ulNbDots = 0;
                p_stTransition->ulNbDots = (ubiU32)strlen(AGO3_g_szTransitionDots);   /* champ de 32 bits de l objet */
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
                    p_stChain->xUnknown75c = 0.0f;
                }
                AGO3_fn_vRegisterPart(ulSlot, ulHandle);
            }
            if (p_stChain == NULL)
                return;
            AGO3_g_ulLinkChainComputingHandle = ulHandle;
        } else {
            p_stChain = (AGO3_tdstLinkChainComputing *)AGO2_MEM_GetPointerFromHandle(AGO3_g_ulLinkChainComputingHandle);
        }
        Init__23AGO3_LinkChainComputingFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f(
            p_stChain, p_stPos1, p_stPos2, p_stMaterial, xSize);
        return;
    }

    default:                                  /* 3, 7, 8, 11 et autres : rien */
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
extern char r3n_AGO3_g_stVtblBeamWithUVs[] __asm__(R3_ASM_NAME("AGO3_g_stVtblBeamWithUVs"));
extern char r3n_AGO3_g_stVtblChain[] __asm__(R3_ASM_NAME("AGO3_g_stVtblChain"));
extern char r3n_AGO3_g_stVtblDigitalScoreDisplay[] __asm__(R3_ASM_NAME("AGO3_g_stVtblDigitalScoreDisplay"));
extern char r3n_AGO3_g_stVtblFistSmoke[] __asm__(R3_ASM_NAME("AGO3_g_stVtblFistSmoke"));
extern char r3n_AGO3_g_stVtblGrowingUVAnimatedFireBall[] __asm__(R3_ASM_NAME("AGO3_g_stVtblGrowingUVAnimatedFireBall"));
extern char r3n_AGO3_g_stVtblGrowingUVAnimatedFireBallMoving[] __asm__(R3_ASM_NAME("AGO3_g_stVtblGrowingUVAnimatedFireBallMoving"));
extern char r3n_AGO3_g_stVtblLinkChainComputing[] __asm__(R3_ASM_NAME("AGO3_g_stVtblLinkChainComputing"));
extern char r3n_AGO3_g_stVtblScoreDisplay[] __asm__(R3_ASM_NAME("AGO3_g_stVtblScoreDisplay"));
extern char r3n_AGO3_g_stVtblScrollMatUV[] __asm__(R3_ASM_NAME("AGO3_g_stVtblScrollMatUV"));
extern char r3n_AGO3_g_stVtblShootSmoke[] __asm__(R3_ASM_NAME("AGO3_g_stVtblShootSmoke"));
extern char r3n_AGO3_g_stVtblSmoke[] __asm__(R3_ASM_NAME("AGO3_g_stVtblSmoke"));
extern char r3n_AGO3_g_stVtblSnowboardSnowEffect[] __asm__(R3_ASM_NAME("AGO3_g_stVtblSnowboardSnowEffect"));
extern char r3n_AGO3_g_stVtblSpriteDurationFade[] __asm__(R3_ASM_NAME("AGO3_g_stVtblSpriteDurationFade"));
extern char r3n_AGO3_g_stVtblSpriteDurationFade2[] __asm__(R3_ASM_NAME("AGO3_g_stVtblSpriteDurationFade2"));
extern char r3n_AGO3_g_stVtblSpriteZoom[] __asm__(R3_ASM_NAME("AGO3_g_stVtblSpriteZoom"));
extern char r3n_AGO3_g_stVtblSwirlingBubbles[] __asm__(R3_ASM_NAME("AGO3_g_stVtblSwirlingBubbles"));
extern char r3n_AGO3_g_stVtblTransition[] __asm__(R3_ASM_NAME("AGO3_g_stVtblTransition"));
extern char r3n_AGO3_g_stVtblTurningFistSmoke[] __asm__(R3_ASM_NAME("AGO3_g_stVtblTurningFistSmoke"));
extern char r3n_AGO3_g_stVtblWaveEnvelopedFist[] __asm__(R3_ASM_NAME("AGO3_g_stVtblWaveEnvelopedFist"));
extern char r3n_AGO3_g_stVtblWaveEnvelopedFist2[] __asm__(R3_ASM_NAME("AGO3_g_stVtblWaveEnvelopedFist2"));
ubiU32 AGO3_g_a10_ulSphericalRadianceHandles[10];   /* données+0x1694d0 */
void *AGO3_g_p_vTurningFistSmoke;   /* données+0x16950c */
AGO3_tdstVTable AGO3_g_stVtblBeamWithUVs = {{(void *)(r3n_AGO3_g_stVtblWaveEnvelopedFist + 40)}, 0 /* code+0x31060 DesInit__9AGO3_PartFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x2fae0 Process__16AGO3_BeamWithUVsFv : pas en C */, 0 /* code+0x2fa20 Display__16AGO3_BeamWithUVsFP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb448 */
AGO3_tdstVTable AGO3_g_stVtblCanRipple = {{(void *)(r3n_AGO3_g_stVtblSwirlingBubbles + 40)}, 0 /* code+0x31060 DesInit__9AGO3_PartFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x2ae90 Process__14AGO3_CanRippleFv : pas en C */, 0 /* code+0x2ad50 Display__14AGO3_CanRippleFP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb238 */
AGO3_tdstVTable AGO3_g_stVtblChain = {{0 /* données+0xb290 : cible sans nom */}, 0 /* code+0x31060 DesInit__9AGO3_PartFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x31670 Process__10AGO3_ChainFv : pas en C */, 0 /* code+0x2bc30 Display__10AGO3_ChainFP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb298 */
AGO3_tdstVTable AGO3_g_stVtblDigitalScoreDisplay = {{(void *)(r3n_AGO3_g_stVtblSnowboardSnowEffect + 40)}, 0 /* code+0x288f0 DesInit__24AGO3_DigitalScoreDisplayFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x27830 Process__24AGO3_DigitalScoreDisplayFv : pas en C */, 0 /* code+0x31540 Display__24AGO3_DigitalScoreDisplayFP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb148 */
AGO3_tdstVTable AGO3_g_stVtblFistSmoke = {{(void *)(r3n_AGO3_g_stVtblSpriteDurationFade + 40)}, 0 /* code+0x2d760 DesInit__14AGO3_FistSmokeFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x2cc70 Process__14AGO3_FistSmokeFv : pas en C */, 0 /* code+0x2c990 Display__14AGO3_FistSmokeFP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb358 */
AGO3_tdstVTable AGO3_g_stVtblGrowingUVAnimatedFireBall = {{0 /* données+0xb4f0 : cible sans nom */}, 0 /* code+0x31060 DesInit__9AGO3_PartFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x307b0 Process__30AGO3_GrowingUVAnimatedFireBallFv : pas en C */, 0 /* code+0x30450 Display__20AGO3_GrowingFireBallFP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb4f8 */
AGO3_tdstVTable AGO3_g_stVtblGrowingUVAnimatedFireBallMoving = {{(void *)(r3n_AGO3_g_stVtblGrowingUVAnimatedFireBall + 40)}, 0 /* code+0x31060 DesInit__9AGO3_PartFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x30630 Process__36AGO3_GrowingUVAnimatedFireBallMovingFv : pas en C */, 0 /* code+0x30530 Display__36AGO3_GrowingUVAnimatedFireBallMovingFP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb528 */
AGO3_tdstVTable AGO3_g_stVtblLightExplosion = {{(void *)(r3n_AGO3_g_stVtblScoreDisplay + 40)}, 0 /* code+0x315a0 DesInit__19AGO3_LightExplosionFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x291b0 Process__19AGO3_LightExplosionFv : pas en C */, 0 /* code+0x29040 Display__19AGO3_LightExplosionFP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb1a8 */
AGO3_tdstVTable AGO3_g_stVtblLinkChainComputing = {{0 /* données+0xb020 : cible sans nom */}, 0 /* code+0x222b0 DesInit__23AGO3_LinkChainComputingFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x24890 Process__23AGO3_LinkChainComputingFv : pas en C */, 0 /* code+0x24520 Display__23AGO3_LinkChainComputingFP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb028 */
AGO3_tdstVTable AGO3_g_stVtblOrientedTarget = {{(void *)(r3n_AGO3_g_stVtblTransition + 40)}, 0 /* code+0x314a0 DesInit__19AGO3_OrientedTargetFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x258d0 Process__19AGO3_OrientedTargetFv : pas en C */, 0 /* code+0x25520 Display__19AGO3_OrientedTargetFP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb088 */
AGO3_tdstVTable AGO3_g_stVtblPart = {{0 /* données+0xb008 : cible sans nom */}, 0 /* code+0x31060 DesInit__9AGO3_PartFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x30f90 Process__9AGO3_PartFv : pas en C */, 0 /* code+0x30fd0 Display__9AGO3_PartFP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb570 */
AGO3_tdstVTable AGO3_g_stVtblScoreDisplay = {{(void *)(r3n_AGO3_g_stVtblDigitalScoreDisplay + 40)}, 0 /* code+0x31060 DesInit__9AGO3_PartFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x28df0 Process__17AGO3_ScoreDisplayFv : pas en C */, 0 /* code+0x28d00 Display__17AGO3_ScoreDisplayFP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb178 */
AGO3_tdstVTable AGO3_g_stVtblScrollMatUV = {{(void *)(r3n_AGO3_g_stVtblChain + 40)}, 0 /* code+0x2c210 DesInit__16AGO3_ScrollMatUVFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x2c000 Process__16AGO3_ScrollMatUVFv : pas en C */, 0 /* code+0x316b0 Display__16AGO3_ScrollMatUVFP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb2c8 */
AGO3_tdstVTable AGO3_g_stVtblShootSmoke = {{(void *)(r3n_AGO3_g_stVtblTurningFistSmoke + 40)}, 0 /* code+0x31060 DesInit__9AGO3_PartFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x2e730 Process__15AGO3_ShootSmokeFv : pas en C */, 0 /* code+0x2e470 Display__15AGO3_ShootSmokeFP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb3b8 */
AGO3_tdstVTable AGO3_g_stVtblSimpleSparks = {{(void *)(r3n_AGO3_g_stVtblGrowingUVAnimatedFireBallMoving + 40)}, 0 /* code+0x30cc0 DesInit__17AGO3_SimpleSparksFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x30b40 Process__17AGO3_SimpleSparksFv : pas en C */, 0 /* code+0x30a60 Display__17AGO3_SimpleSparksFP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb558 */
AGO3_tdstVTable AGO3_g_stVtblSmoke = {{(void *)(r3n_AGO3_g_stVtblBeamWithUVs + 40)}, 0 /* code+0x31060 DesInit__9AGO3_PartFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x2fcf0 Process__10AGO3_SmokeFv : pas en C */, 0 /* code+0x2fbf0 Display__10AGO3_SmokeFP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb478 */
AGO3_tdstVTable AGO3_g_stVtblSnowboardSnowEffect = {{(void *)(r3n_AGO3_g_stVtblSpriteDurationFade2 + 40)}, 0 /* code+0x314e0 DesInit__25AGO3_Snowboard_SnowEffectFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x26670 Process__25AGO3_Snowboard_SnowEffectFv : pas en C */, 0 /* code+0x26570 Display__25AGO3_Snowboard_SnowEffectFP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb118 */
AGO3_tdstVTable AGO3_g_stVtblSpriteDurationFade = {{(void *)(r3n_AGO3_g_stVtblSpriteZoom + 40)}, 0 /* code+0x31060 DesInit__9AGO3_PartFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x2c7b0 Process__23AGO3_SpriteDurationFadeFv : pas en C */, 0 /* code+0x2c6e0 Display__23AGO3_SpriteDurationFadeFP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb328 */
AGO3_tdstVTable AGO3_g_stVtblSpriteDurationFade2 = {{0 /* données+0xb0e0 : cible sans nom */}, 0 /* code+0x31060 DesInit__9AGO3_PartFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x263e0 Process__24AGO3_SpriteDurationFade2Fv : pas en C */, 0 /* code+0x262f0 Display__24AGO3_SpriteDurationFade2FP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb0e8 */
AGO3_tdstVTable AGO3_g_stVtblSpriteZoom = {{(void *)(r3n_AGO3_g_stVtblScrollMatUV + 40)}, 0 /* code+0x31060 DesInit__9AGO3_PartFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x2c540 Process__15AGO3_SpriteZoomFv : pas en C */, 0 /* code+0x2c490 Display__15AGO3_SpriteZoomFP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb2f8 */
AGO3_tdstVTable AGO3_g_stVtblSwirlingBubbles = {{0 /* données+0xb200 : cible sans nom */}, 0 /* code+0x315e0 DesInit__20AGO3_SwirlingBubblesFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x2a640 Process__20AGO3_SwirlingBubblesFv : pas en C */, 0 /* code+0x2a550 Display__20AGO3_SwirlingBubblesFP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb208 */
AGO3_tdstVTable AGO3_g_stVtblTarget = {{(void *)(r3n_AGO3_g_stVtblSmoke + 40)}, 0 /* code+0x31060 DesInit__9AGO3_PartFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x302c0 Process__11AGO3_TargetFv : pas en C */, 0 /* code+0x301e0 Display__11AGO3_TargetFP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb4a8 */
AGO3_tdstVTable AGO3_g_stVtblTransition = {{(void *)(r3n_AGO3_g_stVtblLinkChainComputing + 40)}, 0 /* code+0x31400 DesInit__15AGO3_TransitionFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x25340 Process__15AGO3_TransitionFv : pas en C */, 0 /* code+0x31450 Display__15AGO3_TransitionFP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb058 */
AGO3_tdstVTable AGO3_g_stVtblTurningFistSmoke = {{(void *)(r3n_AGO3_g_stVtblFistSmoke + 40)}, 0 /* code+0x31060 DesInit__9AGO3_PartFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x2da30 Process__21AGO3_TurningFistSmokeFv : pas en C */, 0 /* code+0x2d7c0 Display__21AGO3_TurningFistSmokeFP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb388 */
AGO3_tdstVTable AGO3_g_stVtblWaveEnvelopedFist = {{(void *)(r3n_AGO3_g_stVtblWaveEnvelopedFist2 + 40)}, 0 /* code+0x2f9b0 DesInit__22AGO3_WaveEnvelopedFistFv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x2f4c0 Process__22AGO3_WaveEnvelopedFistFv : pas en C */, 0 /* code+0x2f220 Display__22AGO3_WaveEnvelopedFistFP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb418 */
AGO3_tdstVTable AGO3_g_stVtblWaveEnvelopedFist2 = {{(void *)(r3n_AGO3_g_stVtblShootSmoke + 40)}, 0 /* code+0x2f1b0 DesInit__23AGO3_WaveEnvelopedFist2Fv : pas en C */, 0 /* code+0x22300 Kill_Enabled__9AGO3_PartFv : pas en C */, 0 /* code+0x2ecd0 Process__23AGO3_WaveEnvelopedFist2Fv : pas en C */, 0 /* code+0x2ea40 Display__23AGO3_WaveEnvelopedFist2FP27GLD_tdstViewportAttributes_ : pas en C */};   /* données+0xb3e8 */
char AGO3_g_szTransitionDots[4] = {46, 46, 46, 0};   /* données+0xb000 */
ubiU32 AGO3_g_ulFistSmokeHandle;   /* données+0x169508 */
ubiU32 AGO3_g_ulLinkChainComputingHandle;   /* données+0x169340 */
ubiU32 AGO3_g_ulScoreUnknown1694a0;   /* données+0x1694a0 */
ubiU32 AGO3_g_ulSwirlingBubblesHandle;   /* données+0x1694f8 */
ubiU32 AGO3_g_ulUnknown169580;   /* données+0x169580 */
ubiU32 AGO3_g_ulWaveEnvelopedFist2Handle;   /* données+0x169578 */
ubiU32 AGO3_g_ulWaveEnvelopedFistHandle;   /* données+0x16957c */
MTH_tdxReal AGO3_g_xScoreSizeReference;   /* données+0x169400 */
MTH_tdxReal AGO3_g_xScoreUnknown1693f8;   /* données+0x1693f8 */
MTH_tdxReal AGO3_g_xScoreUnknown1693fc;   /* données+0x1693fc */
#endif /* R3_NATIVE */
