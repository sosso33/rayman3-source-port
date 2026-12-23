/*
 * hea.c — module HEA : capacités et taille de la texture de chaleur.
 * Globales : src/hea/globals.tsv.
 * Vague 4 : HEA_vSetTexture, HEA_bIsHeatMaterial, HEA_SpreadHeat, HEA_vClose (interfaces Direct3D :
 * src/gli/gli_dx8.h).
 *
 * EN: hea.c — HEA module: capabilities and size of the heat texture.
 * Globals: src/hea/globals.tsv.
 * Wave 4: HEA_vSetTexture, HEA_bIsHeatMaterial, HEA_SpreadHeat, HEA_vClose (Direct3D interfaces:
 * src/gli/gli_dx8.h).
 */
#include "hea.h"
#include "../gli/gli.h"
#include "../gli/gli_dx8.h"
#include "../gam/gam_engine_struct.h"
#include "../platform/r3_port.h"

extern ubiS32 HEA_g_bCapsTested;
extern ubiU32 HEA_g_bCapsOk;
extern ubiU32 HEA_g_ulTextureSizeDiv4;        /* taille de la texture / 4 | EN: texture size / 4 */

/* 0xfef30 : capacités du périphérique (testées une seule fois, si p_stCaps n'est pas nul)
 * EN: device capabilities (tested only once, if p_stCaps is not null) */
ACP_tdxBool HEA_bTestCaps(void *p_vCaps)
{
    if (HEA_g_bCapsTested == 0 && p_vCaps != NULL) {
        ubiU32 ulTexOpCaps = ((HEA_tdstD3DCaps8_ *)p_vCaps)->ulTextureOpCaps;

        HEA_g_bCapsTested = 1;
        HEA_g_bCapsOk = ulTexOpCaps & HEA_C_ulTexOpCapsDisable;
    }
    return (ACP_tdxBool)HEA_g_bCapsOk;
}

/* 0xfef90 */
void HEA_vSetTextureSize(ubiU32 ulSize)
{
    HEA_g_ulTextureSizeDiv4 = ulSize >> 2;
}

/* ==== Vague 4 (lot affichage) ============================================================================
 * EN: ==== Wave 4 (affichage batch) ============================================================================= */

#define HEA_C_lNbTextureStages 4                /* étages de texture d'un matériau examinés
                                                 * EN: texture stages of a material examined */
#define HEA_C_lBounceFactor 10                  /* un texel qui atteint 10 fois sa vitesse repart en sens inverse
                                                 * EN: a texel that reaches 10 times its speed goes back in the
                                                 * opposite direction */
#define HEA_C_ulHeatPalette 2                   /* palette de la texture de chaleur | EN: palette of the heat texture */

extern IDirect3DDevice8 *GLI_DX8_g_p_stDevice;
extern tdstEngineStructure GAM_g_stEngineStructure;
extern IDirect3DTexture8 *HEA_g_p_stHeatTexture;
extern ubiU32 HEA_g_ulHeatTextureStage;
extern ubiU8 *HEA_g_p_ucLockedBits;
extern ubiS8 *HEA_g_d_cHeatSpeeds;
extern void *HEA_g_p_vHeatBuffer;
extern ubiU32 HEA_g_ulNextSpreadTime;
extern ubiU32 HEA_g_ulSpreadPeriod;
extern ubiU32 HEA_g_ulSpreadCounter;
extern ubiU32 HEA_g_bInitDone;
extern ubiU32 HEA_g_ulUnknown18af00;

/* 0xfe0d0 : texture de chaleur (palettisée) sur l'étage 0 | EN: heat texture (palettized) on stage 0 */
void HEA_vSetTexture(void)
{
    IDirect3DDevice8_SetCurrentTexturePalette(GLI_DX8_g_p_stDevice, HEA_C_ulHeatPalette);
    IDirect3DDevice8_SetTexture(GLI_DX8_g_p_stDevice, 0, HEA_g_p_stHeatTexture);
}

/* 0xfe160 : un étage de texture du matériau porte-t-il « _heatfx » (ou « _HEATFX ») ? Mémorise l'étage.
 * EN: does a texture stage of the material carry "_heatfx" (or "_HEATFX")? Stores the stage. */
ACP_tdxBool HEA_bIsHeatMaterial(GEO_tdstElementIndexedTriangles *p_stElement)
{
    GLI_tdstMaterial *p_stMaterial = (GLI_tdstMaterial *)p_stElement->hMaterial;
    ubiU32 ulStage;

    for (ulStage = 0; ulStage < HEA_C_lNbTextureStages; ulStage++) {
        GLI_tdstTexture *p_stTexture = p_stMaterial->a_stMultiMaterial[ulStage].pst_Texture;

        if (p_stTexture == NULL || p_stTexture->a128_cFileName[0] == 0)
            continue;
        if (strstr(p_stTexture->a128_cFileName, "_heatfx") != NULL) {
            HEA_g_ulHeatTextureStage = ulStage;
            return 1;
        }
        if (strstr(p_stTexture->a128_cFileName, "_HEATFX") != NULL) {
            HEA_g_ulHeatTextureStage = ulStage;
            return 1;
        }
    }
    return 0;
}

/* 0xfe270 : anime la texture de chaleur : chaque texel avance de sa vitesse, une fois par période écoulée depuis
 * le dernier appel ; arrivé à 10 fois sa vitesse, il repart en sens inverse
 * EN: animate the heat texture: each texel advances by its speed, once per period elapsed since
 * the last call; on reaching 10 times its speed, it goes back in the opposite direction */
void HEA_SpreadHeat(void)
{
    DX8_tdstLockedRect stLocked;

    if (HEA_g_p_ucLockedBits != NULL || HEA_g_p_stHeatTexture == NULL)
        return;
    IDirect3DTexture8_LockRect(HEA_g_p_stHeatTexture, 0, &stLocked, NULL, 0);
    HEA_g_p_ucLockedBits = (ubiU8 *)stLocked.p_vBits;

    if (HEA_g_ulNextSpreadTime == 0)
        HEA_g_ulNextSpreadTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
    if (HEA_g_ulNextSpreadTime > GAM_g_stEngineStructure.ulCurrentTimerCount)
        HEA_g_ulNextSpreadTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
    while (HEA_g_ulNextSpreadTime < GAM_g_stEngineStructure.ulCurrentTimerCount) {
        ubiU32 ulNb = HEA_g_ulTextureSizeDiv4 * HEA_g_ulTextureSizeDiv4;
        ubiS8 *p_cSpeed = HEA_g_d_cHeatSpeeds;
        ubiU8 *p_ucTexel = HEA_g_p_ucLockedBits;

        HEA_g_ulSpreadCounter++;
        for (; ulNb != 0; ulNb--) {
            ubiS8 cSpeed = *p_cSpeed;
            ubiU8 ucTexel = *p_ucTexel;

            if ((ubiS8)ucTexel == cSpeed * HEA_C_lBounceFactor) {
                *p_cSpeed = (ubiS8)-cSpeed;
                cSpeed = (ubiS8)-cSpeed;
            }
            *p_ucTexel = (ubiU8)(ucTexel + cSpeed);
            p_ucTexel++;
            p_cSpeed++;
        }
        HEA_g_ulNextSpreadTime += HEA_g_ulSpreadPeriod;
    }
    IDirect3DTexture8_UnlockRect(HEA_g_p_stHeatTexture, 0);
    HEA_g_p_ucLockedBits = NULL;
}

/* 0xfe400 : libère les tampons et la texture de chaleur | EN: free the buffers and the heat texture */
void HEA_vClose(void)
{
    if (HEA_g_d_cHeatSpeeds != NULL) {
        HMU_fn_vFree((void **)&HEA_g_d_cHeatSpeeds, 1);
        HEA_g_d_cHeatSpeeds = NULL;
    }
    if (HEA_g_p_vHeatBuffer != NULL) {
        HMU_fn_vFree(&HEA_g_p_vHeatBuffer, 1);
        HEA_g_p_vHeatBuffer = NULL;
    }
    if (HEA_g_p_stHeatTexture != NULL) {
        IDirect3DTexture8_Release(HEA_g_p_stHeatTexture);
        HEA_g_p_stHeatTexture = NULL;
    }
    HEA_g_bInitDone = 0;
    HEA_g_ulUnknown18af00 = 0;
    HEA_g_ulNextSpreadTime = 0;
}

/* ==== Vague 7 ============================================================================================
 * EN: ==== Wave 7 ============================================================================================= */

#define HEA_C_xRandMax 32767.0f

/* Valeur tirée dans [xMin, xMin + xRange] : xMin + xRange * rand() / 32767
 * EN: Value drawn in [xMin, xMin + xRange]: xMin + xRange * rand() / 32767 */
static MTH_tdxReal HEA_fn_xRandom(MTH_tdxReal xMin, MTH_tdxReal xRange)
{
    MTH_tdxReal xRand = (MTH_tdxReal)rand();

    return xMin + (xRange * xRand) / HEA_C_xRandMax;
}

/* 0xfe4f0 : texels de la texture de chaleur tirés entre -10 et 10, vitesse de chaque texel tirée (+1 ou -1) ;
 * tout est libéré si la texture ne se verrouille ou ne se déverrouille pas
 * EN: heat texture texels drawn between -10 and 10, speed of each texel drawn (+1 or -1);
 * everything is freed if the texture does not lock or unlock */
void HEA_vGenerateTexture(void)
{
    DX8_tdstLockedRect stLocked;
    ubiU32 ulI;

    if (IDirect3DTexture8_LockRect(HEA_g_p_stHeatTexture, 0, &stLocked, NULL, 0) < 0) {
        HEA_vClose();
        return;
    }
    HEA_g_p_ucLockedBits = (ubiU8 *)stLocked.p_vBits;
    for (ulI = 0; ulI < HEA_g_ulTextureSizeDiv4 * HEA_g_ulTextureSizeDiv4; ulI++)
        HEA_g_p_ucLockedBits[ulI] = (ubiU8)R3_FloatToS32(HEA_fn_xRandom(-10.0f, 20.0f));
    if (IDirect3DTexture8_UnlockRect(HEA_g_p_stHeatTexture, 0) < 0) {
        HEA_vClose();
        return;
    }
    HEA_g_p_ucLockedBits = NULL;
    for (ulI = 0; ulI < HEA_g_ulTextureSizeDiv4 * HEA_g_ulTextureSizeDiv4; ulI++)
        HEA_g_d_cHeatSpeeds[ulI] = HEA_fn_xRandom(-1.0f, 2.0f) > 0.0f ? 1 : -1;
}

/* ==== Vague 11 (lot effets) ==============================================================================
 * EN: ==== Wave 11 (effects batch) ========================================================================== */

#define HEA_C_xMilliSecondsPerSecond 1000.0f
#define HEA_C_ulSpreadFramesPerPeriod 3       /* l'animation avance toutes les 3 images
                                               * EN: the animation advances every 3 frames */
#define HEA_C_ulD3DFmtP8 41                   /* D3DFMT_P8 */
#define HEA_C_ulD3DPoolManaged 1
#define HEA_C_ulPaletteSize 1024              /* 256 entrées PALETTEENTRY (R, G, B, drapeaux)
                                               * EN: 256 PALETTEENTRY entries (R, G, B, flags) */
#define HEA_C_ulPaletteHalf 127               /* entrées 0..126 croissantes, 127..255 décroissantes
                                               * EN: entries 0..126 increasing, 127..255 decreasing */

extern GLI_tdstMaterial *HEA_g_p_stMaterial;
extern ubiU32 HEA_g_bInitDone;
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature.
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation. */
static ubiU32 HEA_fn_ulFloatToU32(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* 0xfe7a0 : une seule fois : période de l'animation (3 images), texture de chaleur palettisée (côté : taille / 4),
 * vitesses des texels, texture tirée au hasard, palette 2 en dents de scie (gris = alpha = 2 × i puis
 * 2 × (255 − i)). Résultat 0 si la texture ne se crée pas ou si la palette est refusée (tout est libéré).
 * EN: only once: animation period (3 frames), palettized heat texture (side: size / 4),
 * texel speeds, texture drawn at random, sawtooth palette 2 (gray = alpha = 2 × i then
 * 2 × (255 − i)). Result 0 if the texture is not created or if the palette is refused (everything is freed). */
ubiU8 HEA_bInit(GLI_tdstMaterial *p_stMat)
{
    ubiU32 i;

    if (HEA_g_bInitDone != 0)
        return 1;
    HEA_g_p_stMaterial = p_stMat;
    HEA_g_ulSpreadPeriod =
        HEA_fn_ulFloatToU32(HEA_C_xMilliSecondsPerSecond * GAM_g_stEngineStructure.xFrameLength) *
        HEA_C_ulSpreadFramesPerPeriod;
    if (IDirect3DDevice8_CreateTexture(GLI_DX8_g_p_stDevice, HEA_g_ulTextureSizeDiv4, HEA_g_ulTextureSizeDiv4, 1,
                                       0, HEA_C_ulD3DFmtP8, HEA_C_ulD3DPoolManaged, &HEA_g_p_stHeatTexture) < 0)
        return 0;
    HEA_g_d_cHeatSpeeds = (ubiS8 *)HMU_fn_p_vMalloc(HEA_g_ulTextureSizeDiv4 * HEA_g_ulTextureSizeDiv4, 1);
    HEA_vGenerateTexture();
    HEA_g_p_vHeatBuffer = HMU_fn_p_vMalloc(HEA_C_ulPaletteSize, 1);
    for (i = 0; i < HEA_C_ulPaletteHalf; i++) {
        ubiU8 ucValue = (ubiU8)(i << 1);

        ((ubiU8 *)HEA_g_p_vHeatBuffer)[4 * i] = ucValue;
        ((ubiU8 *)HEA_g_p_vHeatBuffer)[4 * i + 1] = ucValue;
        ((ubiU8 *)HEA_g_p_vHeatBuffer)[4 * i + 2] = ucValue;
        ((ubiU8 *)HEA_g_p_vHeatBuffer)[4 * i + 3] = ucValue;
    }
    for (i = HEA_C_ulPaletteHalf; i < 256; i++) {
        ubiU8 ucValue = (ubiU8)((255 - i) << 1);

        ((ubiU8 *)HEA_g_p_vHeatBuffer)[4 * i] = ucValue;
        ((ubiU8 *)HEA_g_p_vHeatBuffer)[4 * i + 1] = ucValue;
        ((ubiU8 *)HEA_g_p_vHeatBuffer)[4 * i + 2] = ucValue;
        ((ubiU8 *)HEA_g_p_vHeatBuffer)[4 * i + 3] = ucValue;
    }
    if (GLI_DX8_g_p_stDevice->lpVtbl->SetPaletteEntries(GLI_DX8_g_p_stDevice, HEA_C_ulHeatPalette,
                                                         HEA_g_p_vHeatBuffer) < 0) {
        HEA_vClose();                         /* en ligne dans l'original | EN: inline in the original */
        return 0;
    }
    HEA_g_ulHeatTextureStage = 0;
    HEA_g_bInitDone = 1;
    return 1;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU32 HEA_g_bCapsOk;   /* données+0x18aef8 */
ubiS32 HEA_g_bCapsTested;   /* données+0x18aefc */
ubiU32 HEA_g_bInitDone;   /* données+0x18aef4 */
ubiS8 *HEA_g_d_cHeatSpeeds;   /* données+0x18aed8 */
IDirect3DTexture8 *HEA_g_p_stHeatTexture;   /* données+0x18aeec */
GLI_tdstMaterial *HEA_g_p_stMaterial;   /* données+0x18aee4 */
ubiU8 *HEA_g_p_ucLockedBits;   /* données+0x18aef0 */
void *HEA_g_p_vHeatBuffer;   /* données+0x18aee8 */
ubiU32 HEA_g_ulHeatTextureStage;   /* données+0x18aed4 */
ubiU32 HEA_g_ulNextSpreadTime;   /* données+0x18aee0 */
ubiU32 HEA_g_ulSpreadCounter;   /* données+0x4474 */
ubiU32 HEA_g_ulSpreadPeriod;   /* données+0x18aedc */
ubiU32 HEA_g_ulTextureSizeDiv4 = 0x20u;   /* données+0x10124 */
ubiU32 HEA_g_ulUnknown18af00;   /* données+0x18af00 */
#endif /* R3_NATIVE */
