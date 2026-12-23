/*
 * gli_quads_v22.c — module GLI, vague 22 : quadrilatères du monde à coordonnées de texture avec alpha par sommet,
 * appelés par des méthodes Display des objets AGO3 (rayonnement sphérique, rubans). Même schéma que
 * GLI_vDrawWorldQuadWithUVs (0x10c090, gli_v11.c) : sommets écrits dans le tampon 3D, dessinés plus tard
 * (GLI_vEndWorldSprites).
 * Globales : src/gli/globals.tsv.
 *
 * EN: gli_quads_v22.c — GLI module, wave 22: world quadrilaterals with texture coordinates and per-vertex alpha,
 * called by Display methods of AGO3 objects (spherical radiance, ribbons). Same scheme as
 * GLI_vDrawWorldQuadWithUVs (0x10c090, gli_v11.c): vertices written to the 3D buffer, drawn later
 * (GLI_vEndWorldSprites).
 * Globals: src/gli/globals.tsv.
 */
#include "gli.h"
#include "../platform/r3_port.h"

#define GLI_C_ulDrawMaskWorldQuad 0xFFFFFBFFu   /* -1025 : masque de dessin des quads du monde (comme 0x10c090)
                                                 * EN: -1025: draw mask of world quads (like 0x10c090) */
#define GLI_C_xAlphaToByte 255.0f               /* alpha 0..1 -> octet (table code+0x29ac90, +8)
                                                 * EN: alpha 0..1 -> byte (table code+0x29ac90, +8) */
#define GLI_C_ulWhiteRGB 0x00FFFFFFu            /* couleur blanche, l'alpha est dans l'octet de poids fort
                                                 * EN: white color, the alpha is in the high byte */
#define GLI_C_ulTransparent 0u                  /* couleur des sommets extrêmes du quad à fondu : noir, alpha nul
                                                 * EN: color of the outer vertices of the fading quad: black, zero
                                                 * alpha */
#define GLI_C_lNbFadeVertices 12                /* trois quads : fondu d'entrée, plein, fondu de sortie
                                                 * EN: three quads: fade-in, solid, fade-out */
#define GLI_C_lNbQuadVertices 4

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature.
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation. */
static ubiU32 GLI_fn_ulFloatToU32Quads(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* Blanc d'alpha xAlpha (0..1) | EN: White of alpha xAlpha (0..1) */
static ubiU32 GLI_fn_ulWhiteWithAlpha(float xAlpha)
{
    return (GLI_fn_ulFloatToU32Quads(GLI_C_xAlphaToByte * xAlpha) << 24) | GLI_C_ulWhiteRGB;
}

/* Sommet k du quad en cours du tampon 3D (tampon et compte relus à chaque accès, comme l'original)
 * EN: Vertex k of the current quad of the 3D buffer (buffer and count reread at each access, like the original) */
#define GLI_M_stVB3DQuadVertex(k) (GLI_g_d_stVB3D[GLI_g_lNbVerticesInVB3D + (k)])

/* Matériau courant pris le temps de l'écriture : son type et les masques de dessin au masque des quads ; rend
 * l'ancien masque de dessin (que les fonctions remettent à la fin dans le type du matériau, comme 0x10c090).
 * EN: Current material taken for the duration of the write: its type and the draw masks to the quad mask; returns
 * the old draw mask (which the functions put back at the end into the material type, like 0x10c090). */
static ubiU32 GLI_fn_ulBeginWorldQuad(void *p_vMaterial)
{
    ubiU32 ulSavedMask = GLI_BIG_GLOBALS->ulDrawMask;

    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = (GLI_tdstMaterial *)p_vMaterial;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->xMaterialType = GLI_C_ulDrawMaskWorldQuad;
    GLI_BIG_GLOBALS->ulDrawMask = GLI_C_ulDrawMaskWorldQuad;
    GLI_BIG_GLOBALS->ulCurrentDrawMask = GLI_C_ulDrawMaskWorldQuad;
    return ulSavedMask;
}

/* Point p_xFrom + xRatio·(p_xTo − p_xFrom) et son symétrique p_xTo − xRatio·(p_xTo − p_xFrom)
 * EN: Point p_xFrom + xRatio·(p_xTo − p_xFrom) and its symmetric p_xTo − xRatio·(p_xTo − p_xFrom) */
static void GLI_fn_vFadePoints(const float *p_xFrom, const float *p_xTo, float xRatio, float *p_xNearFrom,
                               float *p_xNearTo)
{
    int i;

    for (i = 0; i < 3; i++) {
        float xDelta = xRatio * (p_xTo[i] - p_xFrom[i]);

        p_xNearFrom[i] = p_xFrom[i] + xDelta;
        p_xNearTo[i] = p_xTo[i] - xDelta;
    }
}

/* 0x10b6f0 GLI_vDrawWorldQuadWithUVsAndFade__FP27GLD_tdstViewportAttributes_PfPfPfPfffffPvff : quad A, B, C, D
 * (bord A-B en haut, C-D en bas) découpé en trois bandes le long des côtés B->C et A->D : xFade est la part de
 * chaque côté prise par les bandes de fondu (alpha 0 en A-B et C-D, xAlpha à l'intérieur), la bande du milieu est
 * pleine (blanc d'alpha xAlpha). Coordonnées de texture : U de xU0 (côté A-D) à xU1 (côté B-C), V de xV0 à xV1,
 * interpolé de même. Douze sommets écrits dans le tampon 3D ; p_stVpt n'est pas lu.
 *
 * EN: GLI_vDrawWorldQuadWithUVsAndFade__FP27GLD_tdstViewportAttributes_PfPfPfPfffffPvff: quad A, B, C, D
 * (edge A-B at top, C-D at bottom) split into three bands along sides B->C and A->D: xFade is the share of
 * each side taken by the fade bands (alpha 0 at A-B and C-D, xAlpha inside), the middle band is
 * solid (white of alpha xAlpha). Texture coordinates: U from xU0 (side A-D) to xU1 (side B-C), V from xV0 to xV1,
 * interpolated likewise. Twelve vertices written to the 3D buffer; p_stVpt is not read. */
void GLI_vDrawWorldQuadWithUVsAndFade(GLD_tdstViewportAttributes *p_stVpt, float *p_xA, float *p_xB, float *p_xC,
                                      float *p_xD, float xU0, float xV0, float xU1, float xV1, void *p_vMaterial,
                                      float xAlpha, float xFade)
{
    ubiU32 ulColor = GLI_fn_ulWhiteWithAlpha(xAlpha);
    ubiU32 ulSavedMask;
    float xDeltaV, xVIn, xVOut;
    float a3_xE[3], a3_xF[3], a3_xG[3], a3_xH[3];   /* E, F sur B->C ; H, G sur A->D | EN: E, F on B->C; H, G on A->D */

    (void)p_stVpt;
    ulSavedMask = GLI_fn_ulBeginWorldQuad(p_vMaterial);
    xDeltaV = xFade * (xV1 - xV0);
    xVIn = xV0 + xDeltaV;
    xVOut = xV1 - xDeltaV;
    GLI_fn_vFadePoints(p_xB, p_xC, xFade, a3_xE, a3_xF);
    GLI_fn_vFadePoints(p_xA, p_xD, xFade, a3_xH, a3_xG);

    M_LockVB3DOpt(GLI_C_lNbFadeVertices);
    /* bande d'entrée A B E H, bande pleine H E F G, bande de sortie G F C D
     * EN: entry band A B E H, solid band H E F G, exit band G F C D */
    R3_MemMove(&GLI_M_stVB3DQuadVertex(0), p_xA, 3 * sizeof(float));
    R3_MemMove(&GLI_M_stVB3DQuadVertex(1), p_xB, 3 * sizeof(float));
    R3_MemMove(&GLI_M_stVB3DQuadVertex(2), a3_xE, 3 * sizeof(float));
    R3_MemMove(&GLI_M_stVB3DQuadVertex(3), a3_xH, 3 * sizeof(float));
    R3_MemMove(&GLI_M_stVB3DQuadVertex(4), a3_xH, 3 * sizeof(float));
    R3_MemMove(&GLI_M_stVB3DQuadVertex(5), a3_xE, 3 * sizeof(float));
    R3_MemMove(&GLI_M_stVB3DQuadVertex(6), a3_xF, 3 * sizeof(float));
    R3_MemMove(&GLI_M_stVB3DQuadVertex(7), a3_xG, 3 * sizeof(float));
    R3_MemMove(&GLI_M_stVB3DQuadVertex(8), a3_xG, 3 * sizeof(float));
    R3_MemMove(&GLI_M_stVB3DQuadVertex(9), a3_xF, 3 * sizeof(float));
    R3_MemMove(&GLI_M_stVB3DQuadVertex(10), p_xC, 3 * sizeof(float));
    R3_MemMove(&GLI_M_stVB3DQuadVertex(11), p_xD, 3 * sizeof(float));

    GLI_M_stVB3DQuadVertex(1).ulColor = GLI_C_ulTransparent;
    GLI_M_stVB3DQuadVertex(0).ulColor = GLI_C_ulTransparent;
    GLI_M_stVB3DQuadVertex(2).ulColor = ulColor;
    GLI_M_stVB3DQuadVertex(3).ulColor = ulColor;
    GLI_M_stVB3DQuadVertex(7).ulColor = ulColor;
    GLI_M_stVB3DQuadVertex(6).ulColor = ulColor;
    GLI_M_stVB3DQuadVertex(5).ulColor = ulColor;
    GLI_M_stVB3DQuadVertex(4).ulColor = ulColor;
    GLI_M_stVB3DQuadVertex(9).ulColor = ulColor;
    GLI_M_stVB3DQuadVertex(8).ulColor = ulColor;
    GLI_M_stVB3DQuadVertex(11).ulColor = GLI_C_ulTransparent;
    GLI_M_stVB3DQuadVertex(10).ulColor = GLI_C_ulTransparent;

    GLI_M_stVB3DQuadVertex(0).fU = xU0;
    GLI_M_stVB3DQuadVertex(1).fU = xU1;
    GLI_M_stVB3DQuadVertex(2).fU = xU1;
    GLI_M_stVB3DQuadVertex(3).fU = xU0;
    GLI_M_stVB3DQuadVertex(4).fU = xU0;
    GLI_M_stVB3DQuadVertex(5).fU = xU1;
    GLI_M_stVB3DQuadVertex(6).fU = xU1;
    GLI_M_stVB3DQuadVertex(7).fU = xU0;
    GLI_M_stVB3DQuadVertex(8).fU = xU0;
    GLI_M_stVB3DQuadVertex(9).fU = xU1;
    GLI_M_stVB3DQuadVertex(10).fU = xU1;
    GLI_M_stVB3DQuadVertex(11).fU = xU0;

    GLI_M_stVB3DQuadVertex(0).fV = xV0;
    GLI_M_stVB3DQuadVertex(1).fV = xV0;
    GLI_M_stVB3DQuadVertex(2).fV = xVIn;
    GLI_M_stVB3DQuadVertex(3).fV = xVIn;
    GLI_M_stVB3DQuadVertex(4).fV = xVIn;
    GLI_M_stVB3DQuadVertex(5).fV = xVIn;
    GLI_M_stVB3DQuadVertex(6).fV = xVOut;
    GLI_M_stVB3DQuadVertex(7).fV = xVOut;
    GLI_M_stVB3DQuadVertex(8).fV = xVOut;
    GLI_M_stVB3DQuadVertex(9).fV = xVOut;
    GLI_M_stVB3DQuadVertex(10).fV = xV1;
    GLI_M_stVB3DQuadVertex(11).fV = xV1;

    GLI_g_lNbVerticesInVB3D += GLI_C_lNbFadeVertices;
    /* l'ancien masque de dessin remis dans le type du matériau (et non dans le masque), comme 0x10c090
     * EN: the old draw mask put back into the material type (and not into the mask), like 0x10c090 */
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->xMaterialType = ulSavedMask;
}

/* 0x10bd80 GLI_vDrawWorldQuadWithUVsAndAlpha__FP27GLD_tdstViewportAttributes_PfPfPfPfffffffffPv : quad A, B, C, D
 * blanc avec un alpha (0..1) par sommet, coordonnées de texture (xU0, xV0) (xU1, xV0) (xU1, xV1) (xU0, xV1).
 * Le nom décoré annonce neuf réels après les quatre pointeurs, mais la fonction n'en lit que huit (f1 à f8) et
 * prend le matériau dans le 14e mot de paramètres (juste après eux) : la signature C suit ce qu'elle lit et ce
 * que passent ses appelants. Quatre sommets écrits dans le tampon 3D ; p_stVpt n'est pas lu.
 *
 * EN: GLI_vDrawWorldQuadWithUVsAndAlpha__FP27GLD_tdstViewportAttributes_PfPfPfPfffffffffPv: quad A, B, C, D,
 * white with one alpha (0..1) per vertex, texture coordinates (xU0, xV0) (xU1, xV0) (xU1, xV1) (xU0, xV1).
 * The decorated name announces nine floats after the four pointers, but the function reads only eight (f1 to f8)
 * and takes the material from the 14th parameter word (just after them): the C signature follows what it reads
 * and what its callers pass. Four vertices written to the 3D buffer; p_stVpt is not read. */
void GLI_vDrawWorldQuadWithUVsAndAlpha(GLD_tdstViewportAttributes *p_stVpt, float *p_xA, float *p_xB, float *p_xC,
                                       float *p_xD, float xU0, float xV0, float xU1, float xV1, float xAlphaA,
                                       float xAlphaB, float xAlphaC, float xAlphaD, void *p_vMaterial)
{
    ubiU32 ulSavedMask;

    (void)p_stVpt;
    ulSavedMask = GLI_fn_ulBeginWorldQuad(p_vMaterial);
    M_LockVB3DOpt(GLI_C_lNbQuadVertices);
    R3_MemMove(&GLI_M_stVB3DQuadVertex(0), p_xA, 3 * sizeof(float));
    R3_MemMove(&GLI_M_stVB3DQuadVertex(1), p_xB, 3 * sizeof(float));
    R3_MemMove(&GLI_M_stVB3DQuadVertex(2), p_xC, 3 * sizeof(float));
    R3_MemMove(&GLI_M_stVB3DQuadVertex(3), p_xD, 3 * sizeof(float));
    GLI_M_stVB3DQuadVertex(0).ulColor = GLI_fn_ulWhiteWithAlpha(xAlphaA);
    GLI_M_stVB3DQuadVertex(1).ulColor = GLI_fn_ulWhiteWithAlpha(xAlphaB);
    GLI_M_stVB3DQuadVertex(2).ulColor = GLI_fn_ulWhiteWithAlpha(xAlphaC);
    GLI_M_stVB3DQuadVertex(3).ulColor = GLI_fn_ulWhiteWithAlpha(xAlphaD);
    GLI_M_stVB3DQuadVertex(0).fU = xU0;
    GLI_M_stVB3DQuadVertex(1).fU = xU1;
    GLI_M_stVB3DQuadVertex(2).fU = xU1;
    GLI_M_stVB3DQuadVertex(3).fU = xU0;
    GLI_M_stVB3DQuadVertex(0).fV = xV0;
    GLI_M_stVB3DQuadVertex(1).fV = xV0;
    GLI_M_stVB3DQuadVertex(2).fV = xV1;
    GLI_M_stVB3DQuadVertex(3).fV = xV1;
    GLI_g_lNbVerticesInVB3D += GLI_C_lNbQuadVertices;
    /* l'ancien masque de dessin remis dans le type du matériau (et non dans le masque), comme 0x10c090
     * EN: the old draw mask put back into the material type (and not into the mask), like 0x10c090 */
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->xMaterialType = ulSavedMask;
}
