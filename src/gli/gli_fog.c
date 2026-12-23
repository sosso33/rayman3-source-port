/*
 * gli_fog.c — module GLI, lot affsys : brouillard (paramètres rangés dans une réserve circulaire, transmis au
 * pilote Direct3D 8 en brouillard linéaire).
 * Globales : src/gli/globals.tsv.
 *
 * EN: gli_fog.c — GLI module, affsys batch: fog (parameters stored in a circular pool, sent to the
 * Direct3D 8 driver as linear fog).
 * Globals: src/gli/globals.tsv.
 */
#include "gli.h"
#include "gli_dx8.h"
#include "../platform/r3_port.h"

extern IDirect3DDevice8 *GLI_DX8_g_p_stDevice;
extern ubiU32 GLI_g_ulFogColor;
extern ubiS8 GLI_g_bRandomFog;
extern tdstFogParams *GLI_g_p_stNextFogParams;
extern tdstFogParams *GLI_g_p_stFogParamsEnd;
extern tdstFogParams GLI_g_a_stFogParams[];

#define GLI_C_xFogColorScale 255.0f
#define GLI_C_xCharacterFogColorScale 0.5f   /* personnage : couleur du brouillard atténuée de moitié
                                              * EN: character: fog color attenuated by half */
#define GLI_C_xRandomFogNearRange 40.0f       /* brouillard tiré au hasard (mise au point, supposé)
                                               * EN: randomly drawn fog (debugging, assumed) */
#define GLI_C_xRandomFogNearMin 60.0f
#define GLI_C_xRandomFogBlendNear 10.0f
#define GLI_C_xRandomFogBlendFarRange 55.0f
#define GLI_C_xRandomFogBlendFarMin 150.0f
#define GLI_C_xRandMax 32767.0f
#define GLI_C_xMaxBlend 255.0f

/* Composante de couleur bornée à [0, 1] (écrite seulement si elle est hors bornes)
 * EN: Color component clamped to [0, 1] (written only if out of bounds) */
static void GLI_fn_vClampColorComponent(MTH_tdxReal *p_xValue)
{
    if (*p_xValue < 0.0f)
        *p_xValue = 0.0f;
    else if (*p_xValue > 1.0f)
        *p_xValue = 1.0f;
}

/* Couleur RVB 0x00RRVVBB d'après des composantes de 0 à 1 (tronquées)
 * EN: RGB color 0x00RRVVBB from components from 0 to 1 (truncated) */
static ubiU32 GLI_fn_ulFogColor(float xR, float xG, float xB)
{
    ubiU32 ulG = (ubiU32)R3_FloatToS32(GLI_C_xFogColorScale * xG);
    ubiU32 ulR = (ubiU32)R3_FloatToS32(GLI_C_xFogColorScale * xR);
    ubiU32 ulB = (ubiU32)R3_FloatToS32(GLI_C_xFogColorScale * xB);

    return ((ulG & 0xFFu) << 8) | ((ulR & 0xFFu) << 16) | (ulB & 0xFFu);
}

/* 0xfb330 : transmet les paramètres au pilote : début du brouillard ramené à une densité nulle (extrapolation
 * linéaire des densités proche et lointaine), fin, couleur (bornée à [0, 1] dans les paramètres ; atténuée de
 * moitié pour un personnage, sauf matériau à placage d'environnement) ; états posés seulement s'ils changent
 * EN: send the parameters to the driver: fog start brought back to zero density (linear
 * extrapolation of the near and far densities), end, color (clamped to [0, 1] in the parameters; attenuated by
 * half for a character, except environment-mapped material); states set only if they change */
void GLI_vSetFogParams(tdstFogParams *p_stFog)
{
    GLI_tdstDX8RenderStates *p_stRS = &GLI_DX8_g_stRenderStates;
    float xBlendNear = p_stFog->xBlendNear / GLI_C_xMaxBlend;
    float xBlendFar = p_stFog->xBlendFar / GLI_C_xMaxBlend;
    float xFar = p_stFog->xFar;
    float xNear = p_stFog->xNear;
    float xStart, xEnd;

    xEnd = xFar;
    if (xFar - xNear == 0.0f)
        xStart = 0.0f;
    else if (0.0f == xBlendNear)
        xStart = xNear;
    else
        xStart = R3_FMS(xBlendFar, xNear, xBlendNear * xFar) / (xBlendFar - xBlendNear);
    GLI_fn_vClampColorComponent(&p_stFog->stColor.xR);
    GLI_fn_vClampColorComponent(&p_stFog->stColor.xG);
    GLI_fn_vClampColorComponent(&p_stFog->stColor.xB);
    if (GLI_GetSendingACharacter() != 0
        && GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->a_stMultiMaterial[0].c_Operator
               != GLI_C_ucTexOpEnvironmentMap) {
        float xR = GLI_C_xCharacterFogColorScale * p_stFog->stColor.xR;
        float xG = GLI_C_xCharacterFogColorScale * p_stFog->stColor.xG;
        float xB = GLI_C_xCharacterFogColorScale * p_stFog->stColor.xB;

        if (xR > 1.0f)
            xR = 1.0f;
        if (xG > 1.0f)
            xG = 1.0f;
        if (xB > 1.0f)
            xB = 1.0f;
        GLI_g_ulFogColor = GLI_fn_ulFogColor(xR, xG, xB);
    } else {
        GLI_g_ulFogColor = GLI_fn_ulFogColor(p_stFog->stColor.xR, p_stFog->stColor.xG, p_stFog->stColor.xB);
    }
    if (p_stRS->xFogStart != xStart) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_FOGSTART, R3_FloatBits(xStart));
        p_stRS->xFogStart = xStart;
    }
    if (p_stRS->xFogEnd != xEnd) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_FOGEND, R3_FloatBits(xEnd));
        p_stRS->xFogEnd = xEnd;
    }
    if (p_stRS->ulFogColor != GLI_g_ulFogColor) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_FOGCOLOR, GLI_g_ulFogColor);
        p_stRS->ulFogColor = GLI_g_ulFogColor;
    }
}

/* rand() / 32767 */
static float GLI_fn_xRand01(void)
{
    return (float)rand() / GLI_C_xRandMax;
}

/* Densité bornée à [0, 255] | EN: Density clamped to [0, 255] */
static float GLI_fn_xClampBlend(float xBlend)
{
    if (xBlend < 0.0f)
        return 0.0f;
    if (xBlend > GLI_C_xMaxBlend)
        return GLI_C_xMaxBlend;
    return xBlend;
}

/* 0x125650 : nouveaux paramètres de brouillard (couleur, distances, densités ; tirés au hasard si
 * GLI_g_bRandomFog) écrits dans la case suivante de la réserve ; si une case précédente est identique, elle devient
 * le brouillard demandé (case suivante inchangée), sinon la nouvelle case, et la réserve avance (circulaire)
 * EN: new fog parameters (color, distances, densities; drawn at random if
 * GLI_g_bRandomFog) written into the next slot of the pool; if a previous slot is identical, it becomes
 * the requested fog (next slot unchanged), otherwise the new slot, and the pool advances (circular) */
void GLI_vSetFog2(float xBlendNear, float xDistanceA, float xBlendFar, float xDistanceB, float xFarDistance,
                  GEO_tdstColor *p_stColor)
{
    tdstFogParams *p_stFog;

    if (GLI_g_bRandomFog != 0) {
        GLI_g_p_stNextFogParams->stColor.xR = 1.0f;
        GLI_g_p_stNextFogParams->stColor.xG = 1.0f;
        GLI_g_p_stNextFogParams->stColor.xB = 1.0f;
        GLI_g_p_stNextFogParams->stColor.xA = 1.0f;
        xDistanceB = R3_FMA(GLI_C_xRandomFogNearRange, GLI_fn_xRand01(), GLI_C_xRandomFogNearMin);
        xDistanceA = 0.0f;
        xBlendNear = GLI_C_xRandomFogBlendNear;
        xBlendFar = R3_FMA(GLI_C_xRandomFogBlendFarRange, GLI_fn_xRand01(), GLI_C_xRandomFogBlendFarMin);
    } else {
        p_stFog = GLI_g_p_stNextFogParams;
        p_stFog->stColor.xR = p_stColor->xR;
        p_stFog->stColor.xG = p_stColor->xG;
        p_stFog->stColor.xB = p_stColor->xB;
        p_stFog->stColor.xA = p_stColor->xA;
    }
    if (xDistanceB < xDistanceA) {
        GLI_g_p_stNextFogParams->xNear = xDistanceB;
        GLI_g_p_stNextFogParams->xFar = xDistanceA;
    } else {
        GLI_g_p_stNextFogParams->xNear = xDistanceA;
        GLI_g_p_stNextFogParams->xFar = xDistanceB;
    }
    p_stFog = GLI_g_p_stNextFogParams;
    /* sic : quand xFarDistance est en deçà de la fin, c'est xDistanceB (et non la fin) qui est retenu
     * EN: sic: when xFarDistance is short of the end, it is xDistanceB (and not the end) that is kept */
    if (xFarDistance < p_stFog->xFar)
        p_stFog->xFarDistance = xDistanceB;
    else
        p_stFog->xFarDistance = xFarDistance;
    xBlendNear = GLI_fn_xClampBlend(xBlendNear);
    xBlendFar = GLI_fn_xClampBlend(xBlendFar);
    GLI_g_p_stNextFogParams->xBlendNear = xBlendNear;
    GLI_g_p_stNextFogParams->xBlendFar = xBlendFar;
    for (p_stFog = GLI_g_a_stFogParams; p_stFog < GLI_g_p_stNextFogParams; p_stFog++) {
        if (memcmp(GLI_g_p_stNextFogParams, p_stFog, sizeof(tdstFogParams)) == 0) {
            GLI_BIG_GLOBALS->p_stFogParams = p_stFog;
            return;
        }
    }
    p_stFog = GLI_g_p_stNextFogParams;
    GLI_g_p_stNextFogParams = p_stFog + 1;
    GLI_BIG_GLOBALS->p_stFogParams = p_stFog;
    if (GLI_g_p_stNextFogParams == GLI_g_p_stFogParamsEnd)
        GLI_g_p_stNextFogParams = GLI_g_a_stFogParams;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
extern char r3n_GLI_g_a_stFogParams[] __asm__(R3_ASM_NAME("GLI_g_a_stFogParams"));
extern char r3n_SECT_g_stForcedFogColor[] __asm__(R3_ASM_NAME("SECT_g_stForcedFogColor"));
tdstFogParams GLI_g_a_stFogParams[16];   /* données+0x19af80 */
ubiS8 GLI_g_bRandomFog;   /* données+0x28c95 */
tdstFogParams *GLI_g_p_stFogParamsEnd = (void *)r3n_SECT_g_stForcedFogColor;   /* données+0x10360 */
tdstFogParams *GLI_g_p_stNextFogParams = (void *)r3n_GLI_g_a_stFogParams;   /* données+0x1035c */
ubiU32 GLI_g_ulFogColor;   /* données+0x4470 */
#endif /* R3_NATIVE */
