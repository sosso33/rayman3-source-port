/* port/render/null/r3_render_null.c — dorsal de rendu « null » : rien n'est dessiné, les appels sont comptés.
 * EN: port/render/null/r3_render_null.c — "null" render backend: nothing is drawn, calls are counted. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../r3_render.h"

static R3REN_Stats r3r_stStats;
static uint32_t r3r_ulNextTexture, r3r_ulWidth, r3r_ulHeight;

int R3REN_Init(void *p_vHostWindow, uint32_t ulWidth, uint32_t ulHeight, int bFullScreen)
{
    (void)p_vHostWindow; (void)bFullScreen;
    r3r_ulWidth = ulWidth;
    r3r_ulHeight = ulHeight;
    return 1;
}

void R3REN_Shutdown(void)
{
    if (getenv("R3_RENDER_STATS"))
        fprintf(stderr, "[rendu null] %llu images, %llu dessins, %llu primitives, %llu effacements, %llu envois de texture\n",
                (unsigned long long)r3r_stStats.ullFrames, (unsigned long long)r3r_stStats.ullDraws,
                (unsigned long long)r3r_stStats.ullPrimitives, (unsigned long long)r3r_stStats.ullClears,
                (unsigned long long)r3r_stStats.ullTextureUploads);
}

/* Seul le B8G8R8A8 : l'émulation convertit les formats 16 bits
 * EN: Only B8G8R8A8: the emulation converts 16-bit formats */
int R3REN_TextureFormatSupported(uint32_t eFormat) { return eFormat == R3REN_FMT_B8G8R8A8; }
int R3REN_Supports(uint32_t eCap) { (void)eCap; return 0; }
void R3REN_CopyBackbuffer(R3REN_Texture hDst) { (void)hDst; }
int R3REN_TextureSetExternal(R3REN_Texture hTex, const void *p_vData) { (void)hTex; (void)p_vData; return 0; }

R3REN_Texture R3REN_TextureCreate(uint32_t ulWidth, uint32_t ulHeight, uint32_t ulLevels, uint32_t ulFlags)
{
    (void)ulWidth; (void)ulHeight; (void)ulLevels; (void)ulFlags;
    return ++r3r_ulNextTexture;
}
void R3REN_TextureUpdate(R3REN_Texture hTex, uint32_t ulLevel, uint32_t ulX, uint32_t ulY, uint32_t ulWidth,
                         uint32_t ulHeight, const void *p_vPixels, uint32_t ulPitch)
{
    (void)hTex; (void)ulLevel; (void)ulX; (void)ulY; (void)ulWidth; (void)ulHeight; (void)p_vPixels; (void)ulPitch;
    r3r_stStats.ullTextureUploads++;
}
void R3REN_TextureDestroy(R3REN_Texture hTex) { (void)hTex; }
void R3REN_SetRenderTarget(R3REN_Texture hTex) { (void)hTex; }
void R3REN_SetState(const R3REN_State *p_stState) { (void)p_stState; }
void R3REN_SetTransform(uint32_t eWhich, const float a16_fMatrix[16]) { (void)eWhich; (void)a16_fMatrix; }
void R3REN_SetViewport(const R3REN_Viewport *p_stViewport) { (void)p_stViewport; }
void R3REN_SetLight(uint32_t ulIndex, const R3REN_Light *p_stLight) { (void)ulIndex; (void)p_stLight; }
void R3REN_SetMaterial(const R3REN_Material *p_stMaterial) { (void)p_stMaterial; }

void R3REN_BeginFrame(void) {}
void R3REN_Clear(uint32_t ulFlags, uint32_t ulColor, float fZ, uint32_t ulStencil, uint32_t ulNbRects,
                 const int32_t *a4_lRects)
{
    (void)ulFlags; (void)ulColor; (void)fZ; (void)ulStencil; (void)ulNbRects; (void)a4_lRects;
    r3r_stStats.ullClears++;
}
void R3REN_Present(void) { r3r_stStats.ullFrames++; }
void R3REN_Submit(const R3REN_Draw *p_stDraw)
{
    r3r_stStats.ullDraws++;
    r3r_stStats.ullPrimitives += p_stDraw->ulPrimitiveCount;
}
int R3REN_ReadBackbuffer(void *p_vPixels, uint32_t ulPitch, uint32_t ulWidth, uint32_t ulHeight)
{
    for (uint32_t y = 0; y < ulHeight; y++)
        memset((uint8_t *)p_vPixels + (size_t)y * ulPitch, 0, (size_t)ulWidth * 4);
    return r3r_ulWidth == ulWidth && r3r_ulHeight == ulHeight;
}
void R3REN_GetStats(R3REN_Stats *p_stStats) { *p_stStats = r3r_stStats; }
