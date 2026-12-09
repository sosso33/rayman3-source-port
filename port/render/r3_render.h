/*
 * port/render/r3_render.h — couche de rendu du portage : ce que reçoit un dorsal graphique.
 *
 * Le jeu dessine par Direct3D 8 (src/gli, code de référence). L'émulation de Direct3D 8 (port/glue/d3d8.c) garde
 * les ressources en mémoire et l'état du périphérique, et transmet à cette interface des appels de dessin complets
 * (état utile, sommets, index, textures). Dorsals (port/render/<R3_RENDER>/) :
 *   null   : rien n'est dessiné ; compte les appels (exécution sans affichage, comparaison aux captures) ;
 *   à venir : vulkan (MoltenVK sous macOS), et d'autres API derrière la même interface.
 * Aucun code hors d'un dorsal n'appelle une API graphique.
 *
 * L'interface est volontairement étroite tant qu'un seul dorsal réel n'existe pas : elle sera complétée (textures
 * transmises une fois, tampons persistants, états regroupés) avec le dorsal Vulkan.
 */
#ifndef R3_RENDER_H
#define R3_RENDER_H

#include <stddef.h>
#include <stdint.h>

int R3REN_Init(void *p_vHostWindow, uint32_t ulWidth, uint32_t ulHeight, int bFullScreen);
void R3REN_Shutdown(void);

void R3REN_BeginFrame(void);
void R3REN_Clear(uint32_t ulFlags, uint32_t ulColor, float fZ, uint32_t ulStencil);   /* D3DCLEAR_… */
void R3REN_Present(void);

/* Un appel de dessin : primitive D3DPT_…, sommets au format FVF de Direct3D 8 (pas ulStride), index 16 bits
 * facultatifs. Les états (rendu, étages de texture, transformations, matériau, lumières) sont fournis par
 * R3REN_SetState avant le dessin. */
typedef struct R3REN_Draw {
    uint32_t ePrimitive, ulPrimitiveCount;
    const void *p_vVertices;
    uint32_t ulStride, ulFVF, ulVertexCount;
    const uint16_t *p_uwIndices;
    uint32_t ulIndexCount;
} R3REN_Draw;
void R3REN_Submit(const R3REN_Draw *p_stDraw);

/* Statistiques (dorsal null : vérification d'une exécution sans affichage) */
typedef struct R3REN_Stats {
    uint64_t ullFrames, ullDraws, ullPrimitives, ullClears;
} R3REN_Stats;
void R3REN_GetStats(R3REN_Stats *p_stStats);

#endif
