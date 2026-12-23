/*
 * fx_v14.c — eau, vague 14 (lot derniers) : C_WaterFx::PerturbFromCharacterPosition, méthode C++ du jeu écrite en
 * C (convention des vagues 12-13 : nom lisible FX_<Classe>_<préfixe><Méthode>, this en premier paramètre, nom décoré
 * dans le commentaire ; l'appelant de src/fx/fx_v13.c appelle le nom lisible).
 *
 * EN: fx_v14.c — water, wave 14 (derniers batch): C_WaterFx::PerturbFromCharacterPosition, C++ method of the game
 * written in C (convention of waves 12-13: readable name FX_<Classe>_<préfixe><Méthode>, this as first
 * parameter, mangled name in the comment; the caller in src/fx/fx_v13.c calls the readable name).
 */
#include "fx.h"
#include "../platform/r3_port.h"

#define FX_C_xWaterCharacterMinShare 0.5f      /* part fixe de l'amplitude d'une vague du personnage
                                                * EN: fixed part of the amplitude of a character wave */
#define FX_C_ulWaterVertexAlphaMask 0xFF000000u /* opacité de la couleur d'un sommet (ARGB)
                                                 * EN: opacity of a vertex color (ARGB) */

/* 0x123350 PerturbFromCharacterPosition__9C_WaterFxFPff : point (X, Y) strictement dans la boîte de l'eau et pas
 * au-dessus d'elle (Z <= Zmax) : si le sommet le plus proche (en bas à gauche) n'est pas transparent, hauteurs de ce
 * sommet, de son voisin de droite et de celui du dessus tirées au hasard entre xForce / 2 et xForce (grille 0).
 * EN: PerturbFromCharacterPosition__9C_WaterFxFPff: point (X, Y) strictly inside the water box and not above it
 * (Z <= Zmax): if the closest vertex (bottom left) is not transparent, heights of this vertex, its right
 * neighbor and the one above drawn at random between xForce / 2 and xForce (grid 0). */
void FX_WaterFx_vPerturbFromCharacterPosition(FX_tdstWaterFx *p_stThis, float *p_xPoint, float xForce)
{
    MTH_tdxReal xX = p_xPoint[0], xY = p_xPoint[1], xZ = p_xPoint[2];
    MTH_tdxReal xColumn, xMinHeight, xRange;
    ubiU32 ulNbColumns = p_stThis->ulNbColumns;
    ubiU32 ulNbVertices = ulNbColumns * p_stThis->ulNbRows;
    ubiU32 ulIndex;
    FX_tdstWaterVertex *p_stVertex;
    ubiS32 lRand;

    if (!(xX < p_stThis->stMax.stV.xX) || !(xX > p_stThis->stMin.stV.xX) || !(xY < p_stThis->stMax.stV.xY)
        || !(xY > p_stThis->stMin.stV.xY) || xZ > p_stThis->stMax.stV.xZ)
        return;
    xColumn = (xX - p_stThis->stMin.stV.xX) / p_stThis->xCellSizeX;
    xY = (xY - p_stThis->stMin.stV.xY) / p_stThis->xCellSizeY;
    xColumn = xColumn + (MTH_tdxReal)(FX_fn_ulFloatToU32(xY) * ulNbColumns);
    ulIndex = FX_fn_ulFloatToU32(xColumn);
    if (ulIndex + ulNbColumns > ulNbVertices)
        ulIndex = ulNbVertices - ulNbColumns - 1;
    p_stVertex = (FX_tdstWaterVertex *)p_stThis->p_ucLockedVertices + ulIndex;
    if ((p_stVertex->ulColor & FX_C_ulWaterVertexAlphaMask) == 0)
        return;
    xMinHeight = FX_C_xWaterCharacterMinShare * xForce;
    xRange = xForce - xMinHeight;
    lRand = rand();
    p_stThis->a2_d_wHeights[0][ulIndex] =
        (ubiS16)R3_FloatToS32(xMinHeight + xRange * (MTH_tdxReal)lRand / FX_C_xRandMax);
    lRand = rand();
    p_stThis->a2_d_wHeights[0][ulIndex + 1] =
        (ubiS16)R3_FloatToS32(xMinHeight + xRange * (MTH_tdxReal)lRand / FX_C_xRandMax);
    lRand = rand();
    p_stThis->a2_d_wHeights[0][ulIndex + ulNbColumns] =
        (ubiS16)R3_FloatToS32(xMinHeight + xRange * (MTH_tdxReal)lRand / FX_C_xRandMax);
}
