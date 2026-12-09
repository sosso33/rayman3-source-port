/* port/render/null/r3_render_null.c — dorsal de rendu « null » : rien n'est dessiné, les appels sont comptés. */
#include <stdio.h>
#include <stdlib.h>

#include "../r3_render.h"

static R3REN_Stats r3r_stStats;

int R3REN_Init(void *p_vHostWindow, uint32_t ulWidth, uint32_t ulHeight, int bFullScreen)
{
    (void)p_vHostWindow; (void)ulWidth; (void)ulHeight; (void)bFullScreen;
    return 1;
}

void R3REN_Shutdown(void)
{
    if (getenv("R3_RENDER_STATS"))
        fprintf(stderr, "[rendu null] %llu images, %llu dessins, %llu primitives, %llu effacements\n",
                (unsigned long long)r3r_stStats.ullFrames, (unsigned long long)r3r_stStats.ullDraws,
                (unsigned long long)r3r_stStats.ullPrimitives, (unsigned long long)r3r_stStats.ullClears);
}

void R3REN_BeginFrame(void) {}
void R3REN_Clear(uint32_t ulFlags, uint32_t ulColor, float fZ, uint32_t ulStencil)
{
    (void)ulFlags; (void)ulColor; (void)fZ; (void)ulStencil;
    r3r_stStats.ullClears++;
}
void R3REN_Present(void) { r3r_stStats.ullFrames++; }
void R3REN_Submit(const R3REN_Draw *p_stDraw)
{
    r3r_stStats.ullDraws++;
    r3r_stStats.ullPrimitives += p_stDraw->ulPrimitiveCount;
}
void R3REN_GetStats(R3REN_Stats *p_stStats) { *p_stStats = r3r_stStats; }
