/*
 * port/render/common/r3_fx.c — passes d'effets écrites sur la couche de rendu (r3_fx.h).
 */
#include <stdlib.h>
#include <string.h>

#include "r3_fx.h"

/* valeurs des énumérations de Direct3D 8 gardées dans R3REN_State (r3_render.h) */
#define R3FX_D3DBLEND_ZERO 1
#define R3FX_D3DBLEND_ONE 2
#define R3FX_D3DBLEND_SRCALPHA 5
#define R3FX_D3DBLENDOP_ADD 1
#define R3FX_D3DCMP_ALWAYS 8
#define R3FX_D3DCULL_NONE 1
#define R3FX_D3DFILL_SOLID 3
#define R3FX_D3DTOP_SELECTARG1 2
#define R3FX_D3DTOP_MODULATE 4
#define R3FX_D3DTOP_MULTIPLYADD 25
#define R3FX_D3DTA_DIFFUSE 0
#define R3FX_D3DTA_CURRENT 1
#define R3FX_D3DTA_TEXTURE 2
#define R3FX_D3DTA_TFACTOR 3
#define R3FX_D3DTADDRESS_CLAMP 3
#define R3FX_D3DTEXF_NONE 0
#define R3FX_D3DTEXF_LINEAR 2
#define R3FX_D3DPT_TRIANGLESTRIP 5

/* ---- Filtre à 4 lectures ---- */
typedef struct r3fx_tdstVertex {
    float a4_fPos[4];                          /* x, y écran, z, 1/w */
    uint32_t ulDiffuse;                        /* alpha : poids */
    float a4_2_fUV[4][2];
} r3fx_tdstVertex;

static const R3REN_VertexLayout *r3fx_p_stLayout(void)
{
    static R3REN_VertexLayout stLayout;
    static int bInit;
    if (!bInit) {
        memset(&stLayout, 0, sizeof stLayout);
        stLayout.a_stAttrib[R3REN_ATTR_POSITION].eType = R3REN_TYPE_FLOAT4;
        stLayout.a_stAttrib[R3REN_ATTR_POSITION].uwOffset = 0;
        stLayout.a_stAttrib[R3REN_ATTR_DIFFUSE].eType = R3REN_TYPE_COLOR;
        stLayout.a_stAttrib[R3REN_ATTR_DIFFUSE].uwOffset = 16;
        for (int i = 0; i < 4; i++) {
            stLayout.a_stAttrib[R3REN_ATTR_TEXCOORD0 + i].eType = R3REN_TYPE_FLOAT2;
            stLayout.a_stAttrib[R3REN_ATTR_TEXCOORD0 + i].uwOffset = (uint16_t)(20 + 8 * i);
        }
        stLayout.bPreTransformed = 1;
        stLayout.ucNbStreams = 1;
        stLayout.a2_uwStride[0] = sizeof(r3fx_tdstVertex);
        bInit = 1;
    }
    return &stLayout;
}

void R3FX_vFilter4(R3REN_Texture hSrc, uint32_t ulSrcW, uint32_t ulSrcH, uint32_t ulDstW, uint32_t ulDstH,
                   const float a4_2_fOffset[4][2], float fWeight, int eBlend)
{
    R3REN_State st;
    R3REN_Draw stDraw;
    r3fx_tdstVertex a4_stV[4];
    uint32_t ulAlpha;
    int i, v;

    memset(&st, 0, sizeof st);
    st.bBlend = 1;
    st.eSrcBlend = R3FX_D3DBLEND_SRCALPHA;
    st.eDestBlend = eBlend == R3FX_ADD ? R3FX_D3DBLEND_ONE : R3FX_D3DBLEND_ZERO;
    st.eBlendOp = R3FX_D3DBLENDOP_ADD;
    st.ucColorWriteMask = 0xF;
    st.eZFunc = R3FX_D3DCMP_ALWAYS;
    st.eCullMode = R3FX_D3DCULL_NONE;
    st.eFillMode = R3FX_D3DFILL_SOLID;
    st.ulTextureFactor = 0x40404040u;          /* 0,25 : moyenne des 4 lectures */
    for (i = 0; i < 4; i++) {
        R3REN_Stage *s = &st.a_stStage[i];
        s->eColorOp = i == 0 ? R3FX_D3DTOP_MODULATE : R3FX_D3DTOP_MULTIPLYADD;
        s->eColorArg0 = R3FX_D3DTA_CURRENT;
        s->eColorArg1 = R3FX_D3DTA_TEXTURE;
        s->eColorArg2 = R3FX_D3DTA_TFACTOR;
        s->eAlphaOp = R3FX_D3DTOP_SELECTARG1;
        s->eAlphaArg1 = i == 0 ? R3FX_D3DTA_DIFFUSE : R3FX_D3DTA_CURRENT;
        s->eResultArg = R3FX_D3DTA_CURRENT;
        s->ucTexCoordIndex = (uint8_t)i;
        s->eAddressU = s->eAddressV = R3FX_D3DTADDRESS_CLAMP;
        s->eMagFilter = s->eMinFilter = R3FX_D3DTEXF_LINEAR;
        s->eMipFilter = R3FX_D3DTEXF_NONE;
        s->hTexture = hSrc;
    }
    R3REN_SetState(&st);

    if (fWeight < 0.0f)
        fWeight = 0.0f;
    ulAlpha = (uint32_t)(fWeight * 255.0f + 0.5f);
    if (ulAlpha > 255)
        ulAlpha = 255;
    for (v = 0; v < 4; v++) {                  /* bande : (0,0) (1,0) (0,1) (1,1) */
        float fU = (float)(v & 1), fV = (float)(v >> 1);
        a4_stV[v].a4_fPos[0] = fU * (float)ulDstW - 0.5f;
        a4_stV[v].a4_fPos[1] = fV * (float)ulDstH - 0.5f;
        a4_stV[v].a4_fPos[2] = 0.0f;
        a4_stV[v].a4_fPos[3] = 1.0f;
        a4_stV[v].ulDiffuse = ulAlpha << 24 | 0xFFFFFFu;
        for (i = 0; i < 4; i++) {
            a4_stV[v].a4_2_fUV[i][0] = fU + a4_2_fOffset[i][0] / (float)ulSrcW;
            a4_stV[v].a4_2_fUV[i][1] = fV + a4_2_fOffset[i][1] / (float)ulSrcH;
        }
    }
    memset(&stDraw, 0, sizeof stDraw);
    stDraw.ePrimitive = R3FX_D3DPT_TRIANGLESTRIP;
    stDraw.ulPrimitiveCount = 2;
    stDraw.p_stLayout = r3fx_p_stLayout();
    stDraw.a2_pvStream[0] = a4_stV;
    stDraw.ulFirstVertex = 0;
    stDraw.ulVertexCount = 4;
    R3REN_Submit(&stDraw);
}

/* ---- Glow ---- */
static struct {
    R3REN_Texture hSource, a2_hQuarter[2];
    uint32_t ulW, ulH;
    int bFailed, bUsedThisFrame;
    float fCurrent;                            /* intensité de l'image (moyenne glissante du tirage) */
    int bCurrentValid;
    float fLastIntensity, fLastAmplitude;
} r3fx_g;

static void r3fx_vGlowFree(void)
{
    if (r3fx_g.hSource)
        R3REN_TextureDestroy(r3fx_g.hSource);
    for (int i = 0; i < 2; i++)
        if (r3fx_g.a2_hQuarter[i])
            R3REN_TextureDestroy(r3fx_g.a2_hQuarter[i]);
    r3fx_g.hSource = r3fx_g.a2_hQuarter[0] = r3fx_g.a2_hQuarter[1] = 0;
}

int R3FX_bGlowBeginSource(uint32_t ulBackW, uint32_t ulBackH)
{
    if (r3fx_g.bFailed)
        return 0;
    if (r3fx_g.hSource == 0 || r3fx_g.ulW != ulBackW || r3fx_g.ulH != ulBackH) {
        r3fx_vGlowFree();
        r3fx_g.ulW = ulBackW;
        r3fx_g.ulH = ulBackH;
        r3fx_g.hSource = R3REN_TextureCreate(ulBackW, ulBackH, 1, R3REN_TEX_RENDERTARGET | R3REN_TEX_SHAREDEPTH);
        for (int i = 0; i < 2; i++)
            r3fx_g.a2_hQuarter[i] = R3REN_TextureCreate(ulBackW / 2, ulBackH / 2, 1, R3REN_TEX_RENDERTARGET);
        if (!r3fx_g.hSource || !r3fx_g.a2_hQuarter[0] || !r3fx_g.a2_hQuarter[1]) {
            r3fx_vGlowFree();
            r3fx_g.bFailed = 1;
            return 0;
        }
    }
    R3REN_SetRenderTarget(r3fx_g.hSource);
    if (!r3fx_g.bUsedThisFrame) {
        R3REN_Clear(1, 0, 1.0f, 0, 0, NULL);   /* couleur seulement : la profondeur est celle de la scène */
        r3fx_g.bUsedThisFrame = 1;
    }
    return 1;
}

void R3FX_vGlowCompose(float fIntensity, float fAmplitude, int bPaused)
{
    uint32_t w = r3fx_g.ulW, h = r3fx_g.ulH, qw = w / 2, qh = h / 2;
    float kx = (float)w / 640.0f, ky = (float)h / 480.0f;   /* décalages de la Xbox (640 × 480) mis à l'échelle */
    R3REN_Viewport stQ = {0, 0, 0, 0, 0.0f, 1.0f}, stFull = {0, 0, 0, 0, 0.0f, 1.0f};
    float a4_2_fDiag28[4][2], a4_2_fCross4[4][2], a4_2_fDiag14[4][2], a4_2_fCross2[4][2];
    static const float a4_2_fZero[4][2] = {{0, 0}, {0, 0}, {0, 0}, {0, 0}};

    /* intensité : hors pause, moyenne de l'ancienne et d'un tirage uniforme dans [a − b, a + b] (0x6c370) */
    if (!r3fx_g.bCurrentValid || fIntensity != r3fx_g.fLastIntensity || fAmplitude != r3fx_g.fLastAmplitude) {
        r3fx_g.fCurrent = fIntensity;
        r3fx_g.bCurrentValid = 1;
        r3fx_g.fLastIntensity = fIntensity;
        r3fx_g.fLastAmplitude = fAmplitude;
    }
    if (!bPaused) {
        float fLow = fIntensity - fAmplitude, fDraw = fLow + 2.0f * fAmplitude * (float)rand() / (float)RAND_MAX;
        r3fx_g.fCurrent = (r3fx_g.fCurrent + fDraw) * 0.5f;
    }
    if (!r3fx_g.bUsedThisFrame || r3fx_g.bFailed)
        return;
    r3fx_g.bUsedThisFrame = 0;
    if (fIntensity == 0.0f && fAmplitude == 0.0f)
        return;
    for (int i = 0; i < 4; i++) {
        float sx = (i & 1) ? 1.0f : -1.0f, sy = (i & 2) ? 1.0f : -1.0f;
        a4_2_fDiag28[i][0] = 2.8f * kx * sx;
        a4_2_fDiag28[i][1] = 2.8f * ky * sy;
        a4_2_fDiag14[i][0] = 1.4f * kx * sx;
        a4_2_fDiag14[i][1] = 1.4f * ky * sy;
    }
    a4_2_fCross4[0][0] = -4.0f * kx; a4_2_fCross4[0][1] = 0.0f;
    a4_2_fCross4[1][0] = 4.0f * kx;  a4_2_fCross4[1][1] = 0.0f;
    a4_2_fCross4[2][0] = 0.0f;       a4_2_fCross4[2][1] = 4.0f * ky;
    a4_2_fCross4[3][0] = 0.0f;       a4_2_fCross4[3][1] = -4.0f * ky;
    for (int i = 0; i < 4; i++) {
        a4_2_fCross2[i][0] = a4_2_fCross4[i][0] * 0.5f;
        a4_2_fCross2[i][1] = a4_2_fCross4[i][1] * 0.5f;
    }
    stQ.ulWidth = qw;
    stQ.ulHeight = qh;
    stFull.ulWidth = w;
    stFull.ulHeight = h;

    /* passes 1 et 2 : source → quart, diagonale ±2,8 puis croix ±4 ajoutée */
    R3REN_SetRenderTarget(r3fx_g.a2_hQuarter[0]);
    R3REN_SetViewport(&stQ);
    R3FX_vFilter4(r3fx_g.hSource, w, h, qw, qh, a4_2_fDiag28, 1.0f, R3FX_REPLACE);
    R3FX_vFilter4(r3fx_g.hSource, w, h, qw, qh, a4_2_fCross4, 1.0f, R3FX_ADD);
    /* passe 3 : la Xbox ajoute au quart son propre flou (diagonale ±1,4) × g ; ici dans le second quart */
    R3REN_SetRenderTarget(r3fx_g.a2_hQuarter[1]);
    R3REN_SetViewport(&stQ);
    R3FX_vFilter4(r3fx_g.a2_hQuarter[0], qw, qh, qw, qh, a4_2_fZero, 1.0f, R3FX_REPLACE);
    R3FX_vFilter4(r3fx_g.a2_hQuarter[0], qw, qh, qw, qh, a4_2_fDiag14, r3fx_g.fCurrent, R3FX_ADD);
    /* passe 4 : quart → tampon arrière, croix ±2, × g */
    R3REN_SetRenderTarget(0);
    R3REN_SetViewport(&stFull);
    {
        const char *szDebug = getenv("R3_FX_DEBUG");   /* mise au point : 1 source du glow, 2 quart flouté */
        if (szDebug != NULL && szDebug[0] == '1') {
            R3FX_vFilter4(r3fx_g.hSource, w, h, w, h, a4_2_fZero, 1.0f, R3FX_REPLACE);
            return;
        }
        if (szDebug != NULL && szDebug[0] == '2') {
            R3FX_vFilter4(r3fx_g.a2_hQuarter[1], qw, qh, w, h, a4_2_fZero, 1.0f, R3FX_REPLACE);
            return;
        }
    }
    R3FX_vFilter4(r3fx_g.a2_hQuarter[1], qw, qh, w, h, a4_2_fCross2, r3fx_g.fCurrent, R3FX_ADD);
}

/* ---- Reflets flous ---- */
static struct {
    R3REN_Texture hTarget;
    uint32_t ulW, ulH;
    int bFailed;
} r3fx_m;

int R3FX_bMirrorBegin(uint32_t ulBackW, uint32_t ulBackH, uint32_t ulClearColor)
{
    int bShared;
    if (r3fx_m.bFailed)
        return 0;
    if (r3fx_m.hTarget == 0 || r3fx_m.ulW != ulBackW || r3fx_m.ulH != ulBackH) {
        if (r3fx_m.hTarget)
            R3REN_TextureDestroy(r3fx_m.hTarget);
        r3fx_m.ulW = ulBackW;
        r3fx_m.ulH = ulBackH;
        r3fx_m.hTarget = R3REN_TextureCreate(ulBackW, ulBackH, 1, R3REN_TEX_RENDERTARGET | R3REN_TEX_SHAREDEPTH);
        if (r3fx_m.hTarget == 0) {
            r3fx_m.bFailed = 1;
            return 0;
        }
    }
    bShared = R3REN_Supports(R3REN_CAP_SHAREDEPTH);
    R3REN_SetRenderTarget(r3fx_m.hTarget);
    R3REN_Clear(bShared ? 1 : 1 | 2 | 4, ulClearColor, 1.0f, 0, 0, NULL);
    return 1;
}

void R3FX_vMirrorEnd(void)
{
    uint32_t w = r3fx_m.ulW, h = r3fx_m.ulH;
    float kx = (float)w / 640.0f, ky = (float)h / 480.0f;
    float a4_2_fTaps[4][2] = {{0.0f, 0.0f}, {0.0f, -1.5f}, {1.299f, 0.75f}, {-1.299f, 0.75f}};
    R3REN_Viewport stFull = {0, 0, 0, 0, 0.0f, 1.0f};
    for (int i = 0; i < 4; i++) {
        a4_2_fTaps[i][0] *= kx;
        a4_2_fTaps[i][1] *= ky;
    }
    stFull.ulWidth = w;
    stFull.ulHeight = h;
    R3REN_SetRenderTarget(0);
    R3REN_SetViewport(&stFull);
    R3FX_vFilter4(r3fx_m.hTarget, w, h, w, h, a4_2_fTaps, 1.0f, R3FX_REPLACE);
}

void R3FX_vShutdown(void)
{
    if (r3fx_m.hTarget)
        R3REN_TextureDestroy(r3fx_m.hTarget);
    memset(&r3fx_m, 0, sizeof r3fx_m);
    r3fx_vGlowFree();
    memset(&r3fx_g, 0, sizeof r3fx_g);
}
