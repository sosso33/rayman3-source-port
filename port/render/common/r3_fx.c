/*
 * port/render/common/r3_fx.c — passes d'effets écrites sur la couche de rendu (r3_fx.h).
 * EN: port/render/common/r3_fx.c — effect passes written on the render layer (r3_fx.h).
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "r3_fx.h"

/* valeurs des énumérations de Direct3D 8 gardées dans R3REN_State (r3_render.h)
 * EN: values of the Direct3D 8 enumerations kept in R3REN_State (r3_render.h) */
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

/* ---- Filtre à 4 lectures ---- | EN: ---- 4-read filter ---- */
typedef struct r3fx_tdstVertex {
    float a4_fPos[4];                          /* x, y écran, z, 1/w | EN: screen x, y, z, 1/w */
    uint32_t ulDiffuse;                        /* alpha : poids | EN: alpha: weight */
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

static void r3fx_vQuad4(R3REN_Texture hSrc, uint32_t ulSrcW, uint32_t ulSrcH, uint32_t ulDstW, uint32_t ulDstH,
                        const float a4_2_fOffset[4][2], float fWeight, int eBlend, uint8_t ucStage0Op);
void R3FX_vFilter4(R3REN_Texture hSrc, uint32_t ulSrcW, uint32_t ulSrcH, uint32_t ulDstW, uint32_t ulDstH,
                   const float a4_2_fOffset[4][2], float fWeight, int eBlend)
{
    r3fx_vQuad4(hSrc, ulSrcW, ulSrcH, ulDstW, ulDstH, a4_2_fOffset, fWeight, eBlend, 0);
}

/* quad plein écran à 4 lectures ; ucStage0Op : opération de l'étage 0 imposée (filtres de la Xbox), 0 : moyenne
 * EN: full-screen quad with 4 reads; ucStage0Op: imposed operation of stage 0 (Xbox filters), 0: average */
static void r3fx_vQuad4(R3REN_Texture hSrc, uint32_t ulSrcW, uint32_t ulSrcH, uint32_t ulDstW, uint32_t ulDstH,
                        const float a4_2_fOffset[4][2], float fWeight, int eBlend, uint8_t ucStage0Op)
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
    st.ulTextureFactor = 0x40404040u;          /* 0,25 : moyenne des 4 lectures | EN: 0.25: average of the 4 reads */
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
    if (ucStage0Op != 0)
        st.a_stStage[0].eColorOp = ucStage0Op;
    R3REN_SetState(&st);

    if (fWeight < 0.0f)
        fWeight = 0.0f;
    ulAlpha = (uint32_t)(fWeight * 255.0f + 0.5f);
    if (ulAlpha > 255)
        ulAlpha = 255;
    for (v = 0; v < 4; v++) {                  /* bande : (0,0) (1,0) (0,1) (1,1)
                                                * EN: strip: (0,0) (1,0) (0,1) (1,1) */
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
    float fCurrent;                            /* intensité de l'image (moyenne glissante du tirage)
                                                * EN: intensity of the frame (running average of the random draw) */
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
        R3REN_Clear(1, 0, 1.0f, 0, 0, NULL);   /* couleur seulement : la profondeur est celle de la scène
                                                * EN: color only: the depth is that of the scene */
        r3fx_g.bUsedThisFrame = 1;
    }
    return 1;
}

void R3FX_vGlowCompose(float fIntensity, float fAmplitude, int bPaused)
{
    uint32_t w = r3fx_g.ulW, h = r3fx_g.ulH, qw = w / 2, qh = h / 2;
    float kx = (float)w / 640.0f, ky = (float)h / 480.0f;   /* décalages de la Xbox (640 × 480) mis à l'échelle
                                                             * EN: Xbox offsets (640 × 480) scaled */
    R3REN_Viewport stQ = {0, 0, 0, 0, 0.0f, 1.0f}, stFull = {0, 0, 0, 0, 0.0f, 1.0f};
    float a4_2_fDiag28[4][2], a4_2_fCross4[4][2], a4_2_fDiag14[4][2], a4_2_fCross2[4][2];
    static const float a4_2_fZero[4][2] = {{0, 0}, {0, 0}, {0, 0}, {0, 0}};

    /* intensité : hors pause, moyenne de l'ancienne et d'un tirage uniforme dans [a − b, a + b] (0x6c370)
     * EN: intensity: when not paused, average of the old one and of a uniform random draw in [a − b, a + b]
     * (0x6c370) */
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

    /* passes 1 et 2 : source → quart, diagonale ±2,8 puis croix ±4 ajoutée
     * EN: passes 1 and 2: source → quarter, ±2.8 diagonal then ±4 cross added */
    R3REN_SetRenderTarget(r3fx_g.a2_hQuarter[0]);
    R3REN_SetViewport(&stQ);
    R3FX_vFilter4(r3fx_g.hSource, w, h, qw, qh, a4_2_fDiag28, 1.0f, R3FX_REPLACE);
    R3FX_vFilter4(r3fx_g.hSource, w, h, qw, qh, a4_2_fCross4, 1.0f, R3FX_ADD);
    /* passe 3 : la Xbox ajoute au quart son propre flou (diagonale ±1,4) × g ; ici dans le second quart
     * EN: pass 3: the Xbox adds to the quarter its own blur (±1.4 diagonal) × g; here into the second quarter */
    R3REN_SetRenderTarget(r3fx_g.a2_hQuarter[1]);
    R3REN_SetViewport(&stQ);
    R3FX_vFilter4(r3fx_g.a2_hQuarter[0], qw, qh, qw, qh, a4_2_fZero, 1.0f, R3FX_REPLACE);
    R3FX_vFilter4(r3fx_g.a2_hQuarter[0], qw, qh, qw, qh, a4_2_fDiag14, r3fx_g.fCurrent, R3FX_ADD);
    /* passe 4 : quart → tampon arrière, croix ±2, × g | EN: pass 4: quarter → back buffer, ±2 cross, × g */
    R3REN_SetRenderTarget(0);
    R3REN_SetViewport(&stFull);
    {
        const char *szDebug = getenv("R3_FX_DEBUG");   /* mise au point : 1 source du glow, 2 quart flouté
                                                        * EN: debugging: 1 glow source, 2 blurred quarter */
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

/* ---- Reflets flous ---- | EN: ---- Blurred reflections ---- */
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

/* ---- Copie de l'image (gouttes, filtres) ---- | EN: ---- Copy of the image (drops, filters) ---- */
static R3REN_Texture r3fx_hScreen;
static uint32_t r3fx_ulScreenW, r3fx_ulScreenH;

/* Recopie le tampon arrière dans r3fx_hScreen (créée à sa taille) ; cible 0 et fenêtre pleine posées ; 0 si
 * impossible
 * EN: Copies the back buffer into r3fx_hScreen (created at its size); target 0 and full viewport set; 0 if
 * impossible */
static int r3fx_bScreenCopy(uint32_t ulBackW, uint32_t ulBackH)
{
    R3REN_Viewport stFull = {0, 0, 0, 0, 0.0f, 1.0f};
    if (!R3REN_Supports(R3REN_CAP_COPYBACKBUFFER))
        return 0;
    if (r3fx_hScreen == 0 || r3fx_ulScreenW != ulBackW || r3fx_ulScreenH != ulBackH) {
        if (r3fx_hScreen)
            R3REN_TextureDestroy(r3fx_hScreen);
        r3fx_hScreen = R3REN_TextureCreate(ulBackW, ulBackH, 1, 0);
        r3fx_ulScreenW = ulBackW;
        r3fx_ulScreenH = ulBackH;
        if (r3fx_hScreen == 0)
            return 0;
    }
    R3REN_SetRenderTarget(0);
    stFull.ulWidth = ulBackW;
    stFull.ulHeight = ulBackH;
    R3REN_SetViewport(&stFull);
    R3REN_CopyBackbuffer(r3fx_hScreen);
    return 1;
}

void R3FX_vScreenFilter(uint32_t ulBackW, uint32_t ulBackH, uint8_t ucOp)
{
    /* lectures aux coins à ± ½ point (Xbox, 0x430c0) | EN: reads at the corners at ± ½ pixel (Xbox, 0x430c0) */
    static const float a4_2_fCorners[4][2] = {{-0.5f, -0.5f}, {0.5f, -0.5f}, {-0.5f, 0.5f}, {0.5f, 0.5f}};
    if (!R3REN_Supports(R3REN_CAP_XBOXFILTERS) || !r3fx_bScreenCopy(ulBackW, ulBackH))
        return;
    r3fx_vQuad4(r3fx_hScreen, ulBackW, ulBackH, ulBackW, ulBackH, a4_2_fCorners, 1.0f, R3FX_REPLACE, ucOp);
}

/* ---- Gouttes sur l'objectif ---- | EN: ---- Drops on the lens ---- */
#define R3FX_C_lNbDrops 60
#define R3FX_C_lDropCellsX 16                  /* cases de la grille d'une goutte : un sommet par texel du relief
                                                * EN: cells of a drop's grid: one vertex per texel of the relief */
#define R3FX_C_lDropCellsY 24
#define R3FX_C_lDropVertsX (R3FX_C_lDropCellsX + 1)
#define R3FX_C_lDropVertsY (R3FX_C_lDropCellsY + 1)
#define R3FX_C_lDropVerts (R3FX_C_lDropVertsX * R3FX_C_lDropVertsY)
#define R3FX_C_lDropIndices (R3FX_C_lDropCellsX * R3FX_C_lDropCellsY * 6)
#define R3FX_D3DBLEND_INVSRCALPHA 6
#define R3FX_D3DPT_TRIANGLELIST 4

typedef struct r3fx_tdstDrop {
    uint32_t ulLife, ulAge;                    /* images | EN: frames */
    int32_t lY, lX;                            /* position dans 640 × 480 | EN: position in 640 × 480 */
    uint8_t ucAlpha;
} r3fx_tdstDrop;

typedef struct r3fx_tdstDropVertex {
    float a4_fPos[4];
    uint32_t ulDiffuse;
    float a2_fUV[2];
} r3fx_tdstDropVertex;

static struct {
    r3fx_tdstDrop a_stDrop[R3FX_C_lNbDrops];
    int bFailed, bIdle;
    r3fx_tdstDropVertex a_stV[R3FX_C_lNbDrops * R3FX_C_lDropVerts];
    uint16_t a_uwI[R3FX_C_lNbDrops * R3FX_C_lDropIndices];
} r3fx_d;

/* naissance d'une goutte (0x44640) | EN: birth of a drop (0x44640) */
static void r3fx_vDropSpawn(r3fx_tdstDrop *p)
{
    p->ulLife = (uint32_t)(rand() % 100);
    p->ulAge = 0;
    p->lY = (int32_t)(480.0f * (float)(rand() & 0x7fff) / 32767.0f);
    p->lX = (int32_t)(640.0f * (float)(rand() & 0x7fff) / 32767.0f);
    p->ucAlpha = 0xff;
}

/* une image (0x446c0) : vieillissement, opacité, glissement ; renaissance limitée par la pluie
 * EN: one frame (0x446c0): aging, opacity, sliding; rebirth limited by the rain */
static void r3fx_vDropsUpdate(uint32_t ulRainDrops)
{
    int32_t lBudget = R3FX_C_lNbDrops;
    int32_t lLimit = (int32_t)(ulRainDrops * R3FX_C_lNbDrops / 100);
    if (r3fx_d.bIdle && ulRainDrops == 0)
        return;
    r3fx_d.bIdle = 0;
    for (int i = 0; i < R3FX_C_lNbDrops; i++) {
        r3fx_tdstDrop *p = &r3fx_d.a_stDrop[i];
        if (p->ulAge < p->ulLife) {
            p->ulAge++;
            p->ucAlpha = (uint8_t)((float)(p->ulLife - p->ulAge) * 255.0f / (float)p->ulLife);
            if (rand() % 10 > 5)
                p->lY++;
        } else if (ulRainDrops != 0 && lBudget < lLimit) {
            r3fx_vDropSpawn(p);
        } else {
            lBudget--;
        }
    }
    if (lBudget == 0)
        r3fx_d.bIdle = 1;
}

/* relief de la Xbox (0x444c0) : texture 16 × 16 en V8U8, texel (x, y) dans le cercle (distance entière au point
 * (8, 8) < 8) : (127 cos(πx/16), 127 cos(πy/16)) tronqués, 0 dehors ; lue en bilinéaire comme le matériel (centres
 * des texels à +0,5, bords prolongés), rendue dans [-1, 1]
 * EN: Xbox relief (0x444c0): 16 × 16 V8U8 texture, texel (x, y) inside the circle (integer distance to point
 * (8, 8) < 8): (127 cos(πx/16), 127 cos(πy/16)) truncated, 0 outside; read bilinearly like the hardware (texel
 * centers at +0.5, edges extended), returned in [-1, 1] */
static int8_t r3fx_a16_16_2_cBump[16][16][2];
static void r3fx_vBumpInit(void)
{
    static int bDone;
    if (bDone)
        return;
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            int lR2 = (x - 8) * (x - 8) + (y - 8) * (y - 8);
            if ((float)sqrt((double)lR2) < 8.0f) {
                r3fx_a16_16_2_cBump[y][x][0] = (int8_t)(127.0 * cos(x * 0.19634954084936207));
                r3fx_a16_16_2_cBump[y][x][1] = (int8_t)(127.0 * cos(y * 0.19634954084936207));
            }
        }
    bDone = 1;
}
static void r3fx_vBump(float fTx, float fTy, float *p_fDu, float *p_fDv)
{
    float fx = fTx - 0.5f, fy = fTy - 0.5f;
    int x0 = (int)floorf(fx), y0 = (int)floorf(fy);
    float ax = fx - (float)x0, ay = fy - (float)y0, a2_fOut[2];
    for (int c = 0; c < 2; c++) {
        float a4_f[4];
        for (int k = 0; k < 4; k++) {
            int x = x0 + (k & 1), y = y0 + (k >> 1);
            x = x < 0 ? 0 : (x > 15 ? 15 : x);
            y = y < 0 ? 0 : (y > 15 ? 15 : y);
            a4_f[k] = (float)r3fx_a16_16_2_cBump[y][x][c] / 127.0f;
        }
        a2_fOut[c] = (a4_f[0] * (1.0f - ax) + a4_f[1] * ax) * (1.0f - ay) + (a4_f[2] * (1.0f - ax) + a4_f[3] * ax) * ay;
    }
    *p_fDu = a2_fOut[0];
    *p_fDv = a2_fOut[1];
}

void R3FX_vDropsFrame(uint32_t ulBackW, uint32_t ulBackH, uint32_t ulRainDrops, int bPaused)
{
    float kx = (float)ulBackW / 640.0f, ky = (float)ulBackH / 480.0f;
    uint32_t ulV = 0, ulI = 0;
    R3REN_State st;
    R3REN_Draw stDraw;
    static R3REN_VertexLayout stLayout;
    R3REN_Viewport stFull = {0, 0, 0, 0, 0.0f, 1.0f};

    r3fx_vBumpInit();
    if (!bPaused)
        r3fx_vDropsUpdate(ulRainDrops);
    if (r3fx_d.bIdle || r3fx_d.bFailed || !R3REN_Supports(R3REN_CAP_COPYBACKBUFFER))
        return;
    for (int i = 0; i < R3FX_C_lNbDrops; i++) {
        const r3fx_tdstDrop *p = &r3fx_d.a_stDrop[i];
        float x0, y0;
        uint32_t ulBase = ulV;
        if (p->ulAge <= 2 || p->ulAge >= p->ulLife)
            continue;
        x0 = (float)p->lX * kx;
        y0 = (float)p->lY * ky;
        for (int gy = 0; gy < R3FX_C_lDropVertsY; gy++)
            for (int gx = 0; gx < R3FX_C_lDropVertsX; gx++) {
                r3fx_tdstDropVertex *v = &r3fx_d.a_stV[ulV++];
                float fU = (float)gx / R3FX_C_lDropCellsX, fVv = (float)gy / R3FX_C_lDropCellsY;
                float sx = x0 + 16.0f * kx * fU, sy = y0 + 24.0f * ky * fVv, du, dv;
                r3fx_vBump(16.0f * fU, 16.0f * fVv, &du, &dv);
                v->a4_fPos[0] = sx - 0.5f;
                v->a4_fPos[1] = sy - 0.5f;
                v->a4_fPos[2] = 0.0f;
                v->a4_fPos[3] = 1.0f;
                v->ulDiffuse = (uint32_t)(p->ucAlpha / 2) << 24 | 0xFFFFFFu;
                v->a2_fUV[0] = (sx + 8.0f * kx * du) / (float)ulBackW;
                v->a2_fUV[1] = (sy + 8.0f * ky * dv) / (float)ulBackH;
            }
        for (int gy = 0; gy < R3FX_C_lDropCellsY; gy++)
            for (int gx = 0; gx < R3FX_C_lDropCellsX; gx++) {
                uint16_t a = (uint16_t)(ulBase + gy * R3FX_C_lDropVertsX + gx), b = (uint16_t)(a + 1),
                         c = (uint16_t)(a + R3FX_C_lDropVertsX), d = (uint16_t)(c + 1);
                r3fx_d.a_uwI[ulI++] = a; r3fx_d.a_uwI[ulI++] = b; r3fx_d.a_uwI[ulI++] = c;
                r3fx_d.a_uwI[ulI++] = b; r3fx_d.a_uwI[ulI++] = d; r3fx_d.a_uwI[ulI++] = c;
            }
    }
    {
        static unsigned long ulFrames;
        if (getenv("R3_XBOX_DROPS_TRACE") && (++ulFrames % 300) == 0) {
            int lAlive = 0;
            for (int i = 0; i < R3FX_C_lNbDrops; i++)
                lAlive += r3fx_d.a_stDrop[i].ulAge < r3fx_d.a_stDrop[i].ulLife;
            fprintf(stderr, "[xbox_drops] %d gouttes vivantes, %u dessinées, pluie %u\n", lAlive,
                    (unsigned)(ulV / R3FX_C_lDropVerts), (unsigned)ulRainDrops);
        }
    }
    if (ulV == 0)
        return;
    if (!r3fx_bScreenCopy(ulBackW, ulBackH)) {
        r3fx_d.bFailed = 1;
        return;
    }
    (void)stFull;

    memset(&st, 0, sizeof st);
    st.bBlend = 1;
    st.eSrcBlend = R3FX_D3DBLEND_SRCALPHA;
    st.eDestBlend = R3FX_D3DBLEND_INVSRCALPHA;
    st.eBlendOp = R3FX_D3DBLENDOP_ADD;
    st.ucColorWriteMask = 0xF;
    st.eZFunc = R3FX_D3DCMP_ALWAYS;
    st.eCullMode = R3FX_D3DCULL_NONE;
    st.eFillMode = R3FX_D3DFILL_SOLID;
    st.a_stStage[0].eColorOp = R3FX_D3DTOP_SELECTARG1;
    st.a_stStage[0].eColorArg1 = R3FX_D3DTA_TEXTURE;
    st.a_stStage[0].eAlphaOp = R3FX_D3DTOP_SELECTARG1;
    st.a_stStage[0].eAlphaArg1 = R3FX_D3DTA_DIFFUSE;
    st.a_stStage[0].eResultArg = R3FX_D3DTA_CURRENT;
    st.a_stStage[0].eAddressU = st.a_stStage[0].eAddressV = R3FX_D3DTADDRESS_CLAMP;
    st.a_stStage[0].eMagFilter = st.a_stStage[0].eMinFilter = R3FX_D3DTEXF_LINEAR;
    st.a_stStage[0].hTexture = r3fx_hScreen;
    st.a_stStage[1].eColorOp = 1;              /* D3DTOP_DISABLE */
    st.a_stStage[1].eAlphaOp = 1;
    R3REN_SetState(&st);
    if (stLayout.ucNbStreams == 0) {
        stLayout.a_stAttrib[R3REN_ATTR_POSITION].eType = R3REN_TYPE_FLOAT4;
        stLayout.a_stAttrib[R3REN_ATTR_DIFFUSE].eType = R3REN_TYPE_COLOR;
        stLayout.a_stAttrib[R3REN_ATTR_DIFFUSE].uwOffset = 16;
        stLayout.a_stAttrib[R3REN_ATTR_TEXCOORD0].eType = R3REN_TYPE_FLOAT2;
        stLayout.a_stAttrib[R3REN_ATTR_TEXCOORD0].uwOffset = 20;
        stLayout.bPreTransformed = 1;
        stLayout.ucNbStreams = 1;
        stLayout.a2_uwStride[0] = sizeof(r3fx_tdstDropVertex);
    }
    memset(&stDraw, 0, sizeof stDraw);
    stDraw.ePrimitive = R3FX_D3DPT_TRIANGLELIST;
    stDraw.ulPrimitiveCount = ulI / 3;
    stDraw.p_stLayout = &stLayout;
    stDraw.a2_pvStream[0] = r3fx_d.a_stV;
    stDraw.ulVertexCount = ulV;
    stDraw.p_uwIndices = r3fx_d.a_uwI;
    stDraw.ulIndexCount = ulI;
    R3REN_Submit(&stDraw);
}

void R3FX_vShutdown(void)
{
    if (r3fx_hScreen)
        R3REN_TextureDestroy(r3fx_hScreen);
    r3fx_hScreen = 0;
    memset(&r3fx_d, 0, sizeof r3fx_d);
    if (r3fx_m.hTarget)
        R3REN_TextureDestroy(r3fx_m.hTarget);
    memset(&r3fx_m, 0, sizeof r3fx_m);
    r3fx_vGlowFree();
    memset(&r3fx_g, 0, sizeof r3fx_g);
}
