/*
 * isi.h — module ISI (éclairage précalculé : couleurs par sommet « RLI », par niveau de détail).
 * Pas de template pour ces structures : dispositions d'après les accès du code.
 * EN: isi.h — ISI module (precomputed lighting: per-vertex "RLI" colors, per level of detail).
 * No template for these structures: layouts from the code's accesses.
 */
#ifndef R3_ISI_H
#define R3_ISI_H

#include "../platform/r3_base.h"
#include "../geo/geo.h"


/* Couleur de sommet compacte : composantes entières sur 16 bits signés (255 = intensité 1)
 * EN: Compact vertex color: integer components on signed 16 bits (255 = intensity 1) */
typedef struct ISI_tdstColor {
    ubiS16 xR;                        /* +0x00 */
    ubiS16 xG;                        /* +0x02 */
    ubiS16 xB;                        /* +0x04 */
    ubiS16 xA;                        /* +0x06 */
} ISI_tdstColor;

/* Couleurs d'un niveau de détail | EN: Colors of one level of detail */
typedef struct ISI_tdstLOD {
    ubiS16 xNbVertex;                 /* +0x00 */
    ubiS16 xPad02;
    ISI_tdstColor *d_stVertexRLI;     /* +0x04 une couleur par sommet | EN: +0x04 one color per vertex */
    void *d_VertexRLILightMapU;       /* +0x08 coordonnées de lightmap (supposé)
                                       * EN: +0x08 lightmap coordinates (assumed) */
} ISI_tdstLOD;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(ISI_tdstLOD) == 12, "ISI_tdstLOD");
#endif

typedef struct ISI_tdstISI {
    ubiS16 xNbLOD;                    /* +0x00 */
    ubiS16 xPad02;
    ISI_tdstLOD *d_stLOD;             /* +0x04 */
} ISI_tdstISI;
R3_CHECK_OFFSET(ISI_tdstISI, d_stLOD, 0x04);

/* Les conversions de couleurs sont déclarées sans résultat dans l'original, mais laissent dans r3 la destination
 * après la boucle ; on la renvoie pour garder le même état.
 * EN: Color conversions are declared without a result in the original, but leave in r3 the destination
 * after the loop; we return it to keep the same state. */
ISI_tdstColor *ISI_ColGEOToISI(ISI_tdstColor *d_stDst, GEO_tdstColor *d_stSrc, ubiU32 ulNb);
GEO_tdstColor *ISI_ColISIToGEO(GEO_tdstColor *d_stDst, ISI_tdstColor *d_stSrc, ubiU32 ulNb);
ubiU32 *ISI_ColISIToRGB(ubiU32 *d_ulDst, ISI_tdstColor *d_stSrc, ubiU32 ulNb, float *d_xFactors);
ubiU32 *ISI_ColISIToRGBForLightmapWithoutTextureMultiTex(ubiU32 *d_ulDst, ISI_tdstColor *d_stSrc, ubiU32 ulNb,
                                                         float *d_xFactors);
void *ISI_fn_dGetVertexRLILODLightMapU(void *hISI, ubiS16 xLOD);
ISI_tdstColor *ISI_fn_dGetVertexRLILOD(void *hISI, ubiS16 xLOD);
ISI_tdstColor *ISI_fn_dGetVertexRLI(void *hISI);
ubiS16 ISI_fn_xGetNbLOD(void *hISI);
ubiS16 ISI_fn_xGetNbVertexRLILOD(void *hISI, ubiS16 xLOD);
ubiS16 ISI_fn_xGetNbVertexRLI(void *hISI);

#endif
