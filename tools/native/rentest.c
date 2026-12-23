/*
 * tools/native/rentest.c — banc de la couche de rendu (port/render/r3_render.h), le même pour tous les dorsaux.
 *
 * Dessine une scène de 960 × 544 qui touche les chemins du pipeline fixe dont dépend le jeu : effacements (entier
 * et rectangle), sommets transformés et non transformés, textures B8G8R8A8 et 16 bits (R5G6B5, A1R5G5B5,
 * A4R4G4B4 si le dorsal les garde), modulation par la couleur du sommet, fusion alpha, test alpha, éclairage
 * directionnel, brouillard linéaire par sommet, deuxième étage de texture, tampon de profondeur, sens des faces.
 * Relit l'image et l'écrit en PNG : l'image du dorsal Vulkan (macOS) sert de référence à celle du dorsal GXM.
 *
 *   macOS : voir tools/native/build_rentest.sh (Vulkan hors écran) → build/rentest/rentest.png
 *   Vita  : tools/native/build_rentest_vita.sh, puis tools/native/vita3k_rentest.sh ou la console
 *           → ux0:data/r3/rentest.png et rentest.log (il faut ur0:data/libshacccg.suprx)
 *
 * EN: tools/native/rentest.c — test bench of the render layer (port/render/r3_render.h), the same for all backends.
 *
 * Draws a 960 × 544 scene that touches the paths of the fixed-function pipeline the game depends on: clears
 * (full and rectangle), transformed and untransformed vertices, B8G8R8A8 and 16-bit textures (R5G6B5, A1R5G5B5,
 * A4R4G4B4 if the backend keeps them), modulation by the vertex color, alpha blending, alpha test, directional
 * lighting, per-vertex linear fog, second texture stage, depth buffer, face winding. Reads back the image and
 * writes it as PNG: the image of the Vulkan backend (macOS) serves as reference for that of the GXM backend.
 *
 *   macOS: see tools/native/build_rentest.sh (offscreen Vulkan) → build/rentest/rentest.png
 *   Vita : tools/native/build_rentest_vita.sh, then tools/native/vita3k_rentest.sh or the console
 *          → ux0:data/r3/rentest.png and rentest.log (ur0:data/libshacccg.suprx is required)
 */
#include "render/r3_render.h"
#include "sys/r3_sys.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __vita__
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
int _newlib_heap_size_user = 64 * 1024 * 1024;
#define RT_DIR "ux0:data/r3/"
#else
#define RT_DIR "build/rentest/"
#endif

#define W 960
#define H 544

typedef struct { float x, y, z, rhw; uint32_t c; float u, v; } rt_tdstTL;   /* XYZRHW | DIFFUSE | TEX1 */
typedef struct { float x, y, z, nx, ny, nz; float u, v; } rt_tdstL;          /* XYZ | NORMAL | TEX1 */

static R3REN_State rt_stState;
static R3REN_VertexLayout rt_stTL, rt_stL;

static void rt_vDefaultState(void)
{
    memset(&rt_stState, 0, sizeof rt_stState);
    rt_stState.ucColorWriteMask = 0xF;
    rt_stState.eZFunc = 4;                     /* LESSEQUAL */
    rt_stState.eCullMode = 1;                  /* NONE */
    rt_stState.eFillMode = 3;
    rt_stState.eSrcBlend = 5;
    rt_stState.eDestBlend = 6;
    rt_stState.eBlendOp = 1;
    rt_stState.eAlphaFunc = 8;
    rt_stState.fScreenXScale = 1.0f;
    rt_stState.eDiffuseSource = 1;
    for (int i = 0; i < 4; i++) {
        R3REN_Stage *s = &rt_stState.a_stStage[i];
        s->eColorOp = i == 0 ? 4 : 1;          /* MODULATE puis DISABLE | EN: MODULATE then DISABLE */
        s->eColorArg1 = 2;                     /* TEXTURE */
        s->eColorArg2 = i == 0 ? 0 : 1;        /* DIFFUSE / CURRENT */
        s->eAlphaOp = i == 0 ? 4 : 1;
        s->eAlphaArg1 = 2;
        s->eAlphaArg2 = 0;
        s->eResultArg = 1;
        s->ucTexCoordIndex = (uint8_t)i;
        s->eAddressU = s->eAddressV = 1;
        s->eMagFilter = s->eMinFilter = 2;
        s->eMipFilter = 2;
    }
}

static void rt_vLayouts(void)
{
    memset(&rt_stTL, 0, sizeof rt_stTL);
    rt_stTL.a_stAttrib[R3REN_ATTR_POSITION].eType = R3REN_TYPE_FLOAT4;
    rt_stTL.a_stAttrib[R3REN_ATTR_DIFFUSE].eType = R3REN_TYPE_COLOR;
    rt_stTL.a_stAttrib[R3REN_ATTR_DIFFUSE].uwOffset = 16;
    rt_stTL.a_stAttrib[R3REN_ATTR_TEXCOORD0].eType = R3REN_TYPE_FLOAT2;
    rt_stTL.a_stAttrib[R3REN_ATTR_TEXCOORD0].uwOffset = 20;
    rt_stTL.bPreTransformed = 1;
    rt_stTL.ucNbStreams = 1;
    rt_stTL.a2_uwStride[0] = sizeof(rt_tdstTL);
    memset(&rt_stL, 0, sizeof rt_stL);
    rt_stL.a_stAttrib[R3REN_ATTR_POSITION].eType = R3REN_TYPE_FLOAT3;
    rt_stL.a_stAttrib[R3REN_ATTR_NORMAL].eType = R3REN_TYPE_FLOAT3;
    rt_stL.a_stAttrib[R3REN_ATTR_NORMAL].uwOffset = 12;
    rt_stL.a_stAttrib[R3REN_ATTR_TEXCOORD0].eType = R3REN_TYPE_FLOAT2;
    rt_stL.a_stAttrib[R3REN_ATTR_TEXCOORD0].uwOffset = 24;
    rt_stL.ucNbStreams = 1;
    rt_stL.a2_uwStride[0] = sizeof(rt_tdstL);
}

/* Damier 64 × 64 de deux couleurs 0xAARRGGBB, avec niveaux réduits, dans le format eFmt (converti ici)
 * EN: 64 × 64 checkerboard of two 0xAARRGGBB colors, with reduced levels, in format eFmt (converted here) */
static R3REN_Texture rt_hChecker(uint32_t eFmt, uint32_t c0, uint32_t c1, int bAlphaRamp)
{
    static uint32_t a_ul[64 * 64];
    static uint16_t a_uw[64 * 64];
    uint32_t ulLevels = 7, e = R3REN_TextureFormatSupported(eFmt) ? eFmt : R3REN_FMT_B8G8R8A8;
    R3REN_Texture h = R3REN_TextureCreate(64, 64, ulLevels, e << R3REN_TEX_FMT_SHIFT);
    for (uint32_t l = 0, n = 64; l < ulLevels; l++, n /= 2) {
        for (uint32_t y = 0; y < n; y++)
            for (uint32_t x = 0; x < n; x++) {
                uint32_t c = (((x * 64 / n) / 8 + (y * 64 / n) / 8) & 1) ? c1 : c0;
                uint32_t a = c >> 24, r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255;
                if (bAlphaRamp)
                    a = x * 255 / (n > 1 ? n - 1 : 1);
                a_ul[y * n + x] = a << 24 | r << 16 | g << 8 | b;
                switch (e) {
                case R3REN_FMT_R5G6B5: a_uw[y * n + x] = (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)); break;
                case R3REN_FMT_A1R5G5B5: a_uw[y * n + x] = (uint16_t)((a >= 128 ? 0x8000u : 0u) | (r >> 3) << 10 | (g >> 3) << 5 | (b >> 3)); break;
                case R3REN_FMT_A4R4G4B4: a_uw[y * n + x] = (uint16_t)((a >> 4) << 12 | (r >> 4) << 8 | (g >> 4) << 4 | (b >> 4)); break;
                default: break;
                }
            }
        if (e == R3REN_FMT_B8G8R8A8)
            R3REN_TextureUpdate(h, l, 0, 0, n, n, a_ul, n * 4);
        else
            R3REN_TextureUpdate(h, l, 0, 0, n, n, a_uw, n * 2);
    }
    return h;
}

static void rt_vQuad(float x0, float y0, float x1, float y1, float z, uint32_t c, float uMax)
{
    rt_tdstTL a4[4] = {{x0, y0, z, 1.0f, c, 0, 0}, {x1, y0, z, 1.0f, c, uMax, 0},
                       {x0, y1, z, 1.0f, c, 0, uMax}, {x1, y1, z, 1.0f, c, uMax, uMax}};
    R3REN_Draw d;
    memset(&d, 0, sizeof d);
    d.ePrimitive = 5;                          /* TRIANGLESTRIP */
    d.ulPrimitiveCount = 2;
    d.p_stLayout = &rt_stTL;
    d.a2_pvStream[0] = a4;
    d.ulVertexCount = 4;
    R3REN_SetState(&rt_stState);
    R3REN_Submit(&d);
}

static void rt_vIdentity(float m[16])
{
    memset(m, 0, 64);
    m[0] = m[5] = m[10] = m[15] = 1.0f;
}

/* Scène 3D : sol damier éclairé, avec brouillard linéaire, et un triangle devant qui le coupe (profondeur)
 * EN: 3D scene: lit checkerboard floor, with linear fog, and a triangle in front that cuts it (depth) */
static void rt_v3D(R3REN_Texture hTex)
{
    float m[16], p[16];
    float zn = 1.0f, zf = 50.0f, fy = 1.0f / tanf(0.5f), fx = fy * 224.0f / (float)W;   /* fenêtre 960 × 224
                                                                                         * EN: 960 × 224 window */
    R3REN_Light L;
    R3REN_Material M;
    R3REN_Viewport vp = {0, 320, W, 224, 0.0f, 1.0f};
    rt_tdstL a4_stFloor[4] = {{-6, -1, 2, 0, 1, 0, 0, 0}, {6, -1, 2, 0, 1, 0, 6, 0},
                              {-6, -1, 40, 0, 1, 0, 0, 20}, {6, -1, 40, 0, 1, 0, 6, 20}};
    rt_tdstL a3_stTri[3] = {{-1.5f, -1, 6, 0, 0, -1, 0, 0}, {1.5f, -1, 6, 0, 0, -1, 1, 0}, {0, 1.5f, 6, 0, 0, -1, 0.5f, 1}};
    R3REN_Draw d;
    R3REN_SetViewport(&vp);
    rt_vIdentity(m);
    R3REN_SetTransform(R3REN_XF_WORLD, m);
    R3REN_SetTransform(R3REN_XF_VIEW, m);
    /* perspective de Direct3D (gauche, z dans [0, 1]) : vecteur ligne
     * EN: Direct3D perspective (left-handed, z in [0, 1]): row vector */
    memset(p, 0, sizeof p);
    p[0] = fx;
    p[5] = fy;
    p[10] = zf / (zf - zn);
    p[11] = 1.0f;
    p[14] = -zn * zf / (zf - zn);
    R3REN_SetTransform(R3REN_XF_PROJECTION, p);
    memset(&L, 0, sizeof L);
    L.eType = 3;
    L.stDiffuse.r = 1.0f; L.stDiffuse.g = 0.9f; L.stDiffuse.b = 0.7f; L.stDiffuse.a = 1.0f;
    L.a3_fDirection[0] = 0.3f; L.a3_fDirection[1] = -1.0f; L.a3_fDirection[2] = 0.4f;
    L.fRange = 1000.0f;
    R3REN_SetLight(0, &L);
    memset(&M, 0, sizeof M);
    M.stDiffuse.r = M.stDiffuse.g = M.stDiffuse.b = M.stDiffuse.a = 1.0f;
    M.stAmbient.r = M.stAmbient.g = M.stAmbient.b = 1.0f;
    R3REN_SetMaterial(&M);
    rt_vDefaultState();
    rt_stState.bLighting = 1;
    rt_stState.ulAmbient = 0xFF202020u;
    rt_stState.bZTest = 1;
    rt_stState.bZWrite = 1;
    rt_stState.bFog = 1;
    rt_stState.eFogVertexMode = 3;             /* LINEAR */
    rt_stState.fFogStart = 5.0f;
    rt_stState.fFogEnd = 40.0f;
    rt_stState.ulFogColor = 0xFF8090A0u;
    rt_stState.a_stStage[0].hTexture = hTex;
    rt_stState.eCullMode = 1;
    memset(&d, 0, sizeof d);
    d.ePrimitive = 5;
    d.ulPrimitiveCount = 2;
    d.p_stLayout = &rt_stL;
    d.a2_pvStream[0] = a4_stFloor;
    d.ulVertexCount = 4;
    R3REN_SetState(&rt_stState);
    R3REN_Submit(&d);
    /* triangle : sans brouillard, éclairé de face par une lumière ambiante seulement (rouge)
     * EN: triangle: without fog, lit head-on by an ambient light only (red) */
    rt_stState.bFog = 0;
    rt_stState.ulAmbient = 0xFFC03030u;
    rt_stState.eCullMode = 1;
    d.ePrimitive = 4;
    d.ulPrimitiveCount = 1;
    d.a2_pvStream[0] = a3_stTri;
    d.ulVertexCount = 3;
    R3REN_SetState(&rt_stState);
    R3REN_Submit(&d);
    /* sens des faces : deux triangles identiques de sens opposés, D3DCULL_CCW ; seul celui de gauche (sommets dans
     * le sens horaire à l'écran) doit rester
     * EN: face winding: two identical triangles of opposite winding, D3DCULL_CCW; only the left one (vertices
     * clockwise on screen) must remain */
    {
        rt_tdstL a6_stCull[6] = {{-4.0f, 0.5f, 8, 0, 0, -1, 0, 0}, {-2.5f, 0.5f, 8, 0, 0, -1, 0, 0}, {-4.0f, -0.8f, 8, 0, 0, -1, 0, 0},
                                 {2.5f, 0.5f, 8, 0, 0, -1, 0, 0}, {2.5f, -0.8f, 8, 0, 0, -1, 0, 0}, {4.0f, 0.5f, 8, 0, 0, -1, 0, 0}};
        rt_stState.eCullMode = 3;
        rt_stState.ulAmbient = 0xFF30C030u;
        rt_stState.a_stStage[0].hTexture = 0;
        rt_stState.a_stStage[0].eColorOp = 3;
        rt_stState.a_stStage[0].eAlphaOp = 3;
        d.ulPrimitiveCount = 2;
        d.a2_pvStream[0] = a6_stCull;
        d.ulVertexCount = 6;
        R3REN_SetState(&rt_stState);
        R3REN_Submit(&d);
    }
    R3REN_SetLight(0, NULL);
}

static int rt_lRun(FILE *log)
{
    static uint32_t a_ulPixels[W * H];
    R3REN_Texture hRGBA, h565, h1555, h4444, hRamp;
    R3REN_Viewport vp = {0, 0, W, H, 0.0f, 1.0f};
    int32_t a4_lRect[4] = {820, 400, 940, 520};
    R3REN_Stats st;
    if (!R3REN_Init(NULL, W, H, 0)) {
        fprintf(log, "R3REN_Init a échoué\n");
        return 1;
    }
    fprintf(log, "formats 16 bits gardés : R5G6B5 %d, X1R5G5B5 %d, A1R5G5B5 %d, A4R4G4B4 %d\n",
            R3REN_TextureFormatSupported(R3REN_FMT_R5G6B5), R3REN_TextureFormatSupported(R3REN_FMT_X1R5G5B5),
            R3REN_TextureFormatSupported(R3REN_FMT_A1R5G5B5), R3REN_TextureFormatSupported(R3REN_FMT_A4R4G4B4));
    rt_vLayouts();
    hRGBA = rt_hChecker(R3REN_FMT_B8G8R8A8, 0xFFFFFFFFu, 0xFF3060FFu, 0);
    h565 = rt_hChecker(R3REN_FMT_R5G6B5, 0xFFFFFF00u, 0xFF00A040u, 0);
    h1555 = rt_hChecker(R3REN_FMT_A1R5G5B5, 0xFFFF8000u, 0x00000000u, 0);
    h4444 = rt_hChecker(R3REN_FMT_A4R4G4B4, 0x80FFFFFFu, 0xFF000000u, 0);
    hRamp = rt_hChecker(R3REN_FMT_B8G8R8A8, 0xFFFF40FFu, 0xFFFF40FFu, 1);
    for (int iFrame = 0; iFrame < 3; iFrame++) {   /* trois images : la file d'affichage tourne
                                                    * EN: three frames: the display queue rotates */
        R3REN_BeginFrame();
        R3REN_SetRenderTarget(0);
        R3REN_SetViewport(&vp);
        R3REN_Clear(1 | 2 | 4, 0xFF102040u, 1.0f, 0, 0, NULL);
        rt_vDefaultState();
        /* 1 : B8G8R8A8 modulé par la couleur du sommet (le coin droit teinté)
         * EN: 1: B8G8R8A8 modulated by the vertex color (the right corner tinted) */
        rt_stState.a_stStage[0].hTexture = hRGBA;
        rt_vQuad(20, 20, 220, 220, 0.5f, 0xFFFFC0C0u, 2.0f);
        /* 2 : R5G6B5 */
        rt_stState.a_stStage[0].hTexture = h565;
        rt_vQuad(250, 20, 450, 220, 0.5f, 0xFFFFFFFFu, 1.0f);
        /* 3 : A1R5G5B5 avec test alpha (les cases transparentes disparaissent)
         * EN: 3: A1R5G5B5 with alpha test (the transparent squares disappear) */
        rt_stState.a_stStage[0].hTexture = h1555;
        rt_stState.bAlphaTest = 1;
        rt_stState.eAlphaFunc = 5;             /* GREATER */
        rt_stState.ucAlphaRef = 128;
        rt_vQuad(480, 20, 680, 220, 0.5f, 0xFFFFFFFFu, 1.0f);
        rt_stState.bAlphaTest = 0;
        /* 4 : A4R4G4B4 fondu sur une barre rouge (fusion SRCALPHA, INVSRCALPHA)
         * EN: 4: A4R4G4B4 blended over a red bar (SRCALPHA, INVSRCALPHA blending) */
        rt_stState.a_stStage[0].hTexture = 0;
        rt_stState.a_stStage[0].eColorOp = 3;  /* SELECTARG2 : diffuse | EN: SELECTARG2: diffuse */
        rt_stState.a_stStage[0].eAlphaOp = 3;
        rt_vQuad(700, 100, 940, 140, 0.5f, 0xFFFF0000u, 1.0f);
        rt_vDefaultState();
        rt_stState.a_stStage[0].hTexture = h4444;
        rt_stState.bBlend = 1;
        rt_vQuad(710, 20, 930, 220, 0.5f, 0xFFFFFFFFu, 1.0f);
        rt_vDefaultState();
        /* 5 : rampe d'alpha fondue, deuxième étage ADD d'un facteur de texture vert
         * EN: 5: blended alpha ramp, second stage ADD of a green texture factor */
        rt_stState.a_stStage[0].hTexture = hRamp;
        rt_stState.bBlend = 1;
        rt_stState.ulTextureFactor = 0xFF004000u;
        rt_stState.a_stStage[1].eColorOp = 7;  /* ADD */
        rt_stState.a_stStage[1].eColorArg1 = 3;   /* TFACTOR */
        rt_stState.a_stStage[1].eColorArg2 = 1;   /* CURRENT */
        rt_stState.a_stStage[1].eAlphaOp = 3;     /* SELECTARG2 */
        rt_stState.a_stStage[1].eAlphaArg2 = 1;
        rt_vQuad(20, 240, 940, 300, 0.5f, 0xFFFFFFFFu, 1.0f);
        rt_vDefaultState();
        /* 6 : 3D éclairée avec brouillard et profondeur | EN: 6: lit 3D with fog and depth */
        rt_v3D(hRGBA);
        R3REN_SetViewport(&vp);
        /* 7 : effacement d'un rectangle (vert) | EN: 7: clear of a rectangle (green) */
        R3REN_Clear(1, 0xFF00C000u, 1.0f, 0, 1, a4_lRect);
        R3REN_Present();
    }
    if (!R3REN_ReadBackbuffer(a_ulPixels, W * 4, W, H)) {
        fprintf(log, "R3REN_ReadBackbuffer a échoué\n");
        return 1;
    }
    R3REN_GetStats(&st);
    fprintf(log, "%llu dessins, %llu effacements, %llu programmes ou pipelines (%.0f ms) ; images du GPU %.1f Mo\n",
            (unsigned long long)st.ullDraws, (unsigned long long)st.ullClears, (unsigned long long)st.ullPipelines,
            st.dPipelineMs, st.ullImageBytes / 1048576.0);
    if (!R3REN_WritePNG(RT_DIR "rentest.png", a_ulPixels, W, H, W * 4)) {
        fprintf(log, "écriture de %srentest.png impossible\n", RT_DIR);
        return 1;
    }
    fprintf(log, "image : %srentest.png\nTERMINÉ\n", RT_DIR);
    R3REN_Shutdown();
    return 0;
}

#ifdef __vita__
int main(void)
{
    FILE *log;
    int r;
    sceIoMkdir("ux0:data/r3", 0777);
    log = fopen(RT_DIR "rentest.log", "w");
    if (log == NULL)
        sceKernelExitProcess(1);
    setvbuf(log, NULL, _IONBF, 0);
    stderr = log;                              /* messages des dorsaux dans le journal (freopen est sans effet ici)
                                                * EN: backend messages in the log (freopen has no effect here) */
    r = rt_lRun(log);
    fclose(log);
    sceKernelExitProcess(r);
    return r;
}
#else
int main(void) { return rt_lRun(stdout); }
#endif
