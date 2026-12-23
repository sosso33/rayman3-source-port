/*
 * tools/native/rentest_stubs.c — ce que les dorsaux de rendu demandent hors du jeu, pour le banc tools/native/rentest.c
 * sur macOS : pas de fenêtre (le dorsal Vulkan dessine hors écran), pas de blocs du jeu à décrire au profileur.
 * EN: tools/native/rentest_stubs.c — what the render backends require outside the game, for the test bench
 * tools/native/rentest.c on macOS: no window (the Vulkan backend draws offscreen), no game blocks to describe
 * to the profiler.
 */
#include <stdint.h>
#include <stdio.h>

void R3HOST_WindowPixelSize(int *p_iWidth, int *p_iHeight) { *p_iWidth = *p_iHeight = 0; }
const char *const *R3HOST_VulkanInstanceExtensions(uint32_t *p_ulCount)
{
    *p_ulCount = 0;
    return NULL;
}
int R3HOST_VulkanCreateSurface(void *p_vInstance, uint64_t *p_ullSurface)
{
    (void)p_vInstance;
    (void)p_ullSurface;
    return 0;
}
void R3GLUE_vMmgReport(FILE *f) { (void)f; }
