/*
 * fx_v13.c — effets de surface, vague 13 (lot fx_sprites) : méthodes C++ du jeu écrites en C pour l'eau
 * (C_WaterFx::Process, ::SetPerturbationMode, ::Perturb, ::GetInterpolatedColor), le feu (C_FireFx::Process) et
 * l'herbe (C_GrassFx::NextLayer).
 *
 * Convention (vague 12) : nom lisible FX_<Classe>_<préfixe><Méthode>, this en premier paramètre, nom décoré dans le
 * commentaire de la définition ; les appelants de src/fx appellent le nom lisible.
 *
 * Eau : deux grilles de hauteurs (entiers 16 bits, une par sommet) alternées à chaque pas ; un pas propage l'onde
 * de la grille précédente vers la nouvelle, puis calcule les coordonnées de texture des sommets (réfraction : U et V
 * décalés par la pente de la nouvelle grille). Les perturbations (personnage, gouttes) écrivent toujours dans la
 * grille 0.
 * Globales : src/fx/globals.tsv.
 *
 * EN: fx_v13.c — surface effects, wave 13 (fx_sprites batch): C++ methods of the game written in C for water
 * (C_WaterFx::Process, ::SetPerturbationMode, ::Perturb, ::GetInterpolatedColor), fire (C_FireFx::Process)
 * and grass (C_GrassFx::NextLayer).
 *
 * Convention (wave 12): readable name FX_<Classe>_<préfixe><Méthode>, this as first parameter, mangled name in
 * the comment of the definition; the callers in src/fx call the readable name.
 *
 * Water: two height grids (16-bit integers, one per vertex) alternated at each step; a step propagates the
 * wave from the previous grid to the new one, then computes the texture coordinates of the vertices
 * (refraction: U and V offset by the slope of the new grid). Perturbations (character, drops) always write
 * into grid 0.
 * Globals: src/fx/globals.tsv.
 */
#include "fx.h"
#include "../isi/isi.h"
#include "../gam/gam_engine_struct.h"
#include "../platform/r3_port.h"

extern FX_tdstWaterFxNode *WaterFx_g_hList;
extern ubiU32 WaterFx_g_bPerturbationPending;
extern IDirect3DDevice8 *GLI_DX8_g_p_stDevice;
extern tdstEngineStructure GAM_g_stEngineStructure;
extern MTH3D_tdstVector AGO_g_stMainCharPosition;
extern MTH3D_tdstVector AGO_g_stMainCharPosition2;
extern MTH3D_tdstVector AGO_g_stMainCharPrevPosition;

ubiU8 EngineIsFrozen(void);
void JR_GetABCForInterpolation(MTH_tdxReal *a3_xA, MTH_tdxReal *a3_xB, MTH_tdxReal *a3_xC, MTH_tdxReal *a3_xD,
                               MTH_tdxReal *a3_xABC);

/* ==== Eau ===================================================================================================
 * EN: ==== Water =================================================================================================== */

#define FX_C_xWaterUnmovedEpsilon 0.00100000005f  /* écart de position du personnage sous lequel il est immobile
                                                   * EN: position difference of the character below which it is still */
#define FX_C_xWaterCharacterForce 400.0f
#define FX_C_xWaterDropsPerColumn 0.200000003f    /* gouttes par pas : 1/5 du nombre de colonnes
                                                   * EN: drops per step: 1/5 of the number of columns */
#define FX_C_xWaterUVScale 0.0009765625f          /* 1/1024 : décalage de texture par unité de hauteur
                                                   * EN: 1/1024: texture offset per unit of height */
#define FX_C_xWaterMaxColor 255.0f
#define FX_C_ulWaterUVStride 8u                   /* octets d'un couple (U, V) du second flux
                                                   * EN: bytes of a (U, V) pair of the second stream */

/* 0x123c50 SetPerturbationMode__9C_WaterFxFPfif : eau placée : si le point (X, Y) est dans sa boîte, mode et
 * amplitude des gouttes (amplitude nulle : mode 0), demande en attente effacée et indicateur global recalculé ;
 * rend 0. Eau pas encore placée : garde la demande (si elle n'en a pas déjà une) et rend 1.
 * EN: SetPerturbationMode__9C_WaterFxFPfif: water placed: if point (X, Y) is in its box, mode and amplitude of
 * the drops (zero amplitude: mode 0), pending request cleared and global indicator recomputed; returns 0.
 * Water not yet placed: keeps the request (if it does not already have one) and returns 1. */
ubiS32 FX_WaterFx_bSetPerturbationMode(FX_tdstWaterFx *p_stThis, float *p_xPoint, ubiS32 lMode, float xForce)
{
    FX_tdstWaterFxNode *hNode;

    if (p_stThis->ulPlaced != 0) {
        MTH_tdxReal xX = p_xPoint[0], xY = p_xPoint[1];

        if (xX < p_stThis->stMax.stV.xX && xX > p_stThis->stMin.stV.xX && xY < p_stThis->stMax.stV.xY
            && xY > p_stThis->stMin.stV.xY) {
            p_stThis->lPerturbationMode = lMode;
            p_stThis->xPerturbationForce = xForce;
            if (xForce == 0.0f)
                p_stThis->lPerturbationMode = 0;
            p_stThis->ulPendingPerturbation = 0;
            WaterFx_g_bPerturbationPending = 0;
            for (hNode = WaterFx_g_hList; hNode != NULL; hNode = hNode->hNext)
                WaterFx_g_bPerturbationPending = WaterFx_g_bPerturbationPending
                                                 | hNode->hWater->ulPendingPerturbation;
        }
        return 0;
    }
    if (p_stThis->ulPendingPerturbation != 0)
        return 0;
    p_stThis->a2_xPendingPoint[0] = p_xPoint[0];
    p_stThis->a2_xPendingPoint[1] = p_xPoint[1];
    p_stThis->xPendingForce = xForce;
    p_stThis->ulPendingPerturbation = 1;
    WaterFx_g_bPerturbationPending = 1;
    p_stThis->lPendingMode = lMode;
    return 1;
}

/* 0x123d70 Perturb__9C_WaterFxFPff : point (X, Y) dans la boîte de l'eau placée : hauteurs du sommet le plus proche
 * (en bas à gauche), de son voisin de droite et de celui du dessus tirées au hasard entre -xForce et +xForce
 * (grille 0)
 * EN: Perturb__9C_WaterFxFPff: point (X, Y) in the box of the placed water: heights of the closest vertex
 * (bottom left), its right neighbor and the one above drawn at random between -xForce and +xForce (grid 0) */
void FX_WaterFx_vPerturb(FX_tdstWaterFx *p_stThis, float *p_xPoint, float xForce)
{
    MTH_tdxReal xX, xY, xColumn, xIndex, xTwiceForce, xMinusForce;
    ubiU32 ulNbColumns, ulNbVertices, ulRow, ulIndex;
    ubiS32 lRand;

    if (p_stThis->ulPlaced == 0)
        return;
    xX = p_xPoint[0];
    xY = p_xPoint[1];
    if (!(xX < p_stThis->stMax.stV.xX) || !(xX > p_stThis->stMin.stV.xX) || !(xY < p_stThis->stMax.stV.xY)
        || !(xY > p_stThis->stMin.stV.xY))
        return;
    xY = (xY - p_stThis->stMin.stV.xY) / p_stThis->xCellSizeY;
    xColumn = (xX - p_stThis->stMin.stV.xX) / p_stThis->xCellSizeX;
    ulNbColumns = p_stThis->ulNbColumns;
    ulNbVertices = ulNbColumns * p_stThis->ulNbRows;
    ulRow = FX_fn_ulFloatToU32(xY);
    xIndex = xColumn + (MTH_tdxReal)(ulRow * ulNbColumns);
    ulIndex = FX_fn_ulFloatToU32(xIndex);
    if (ulIndex + ulNbColumns > ulNbVertices)
        ulIndex = ulNbVertices - ulNbColumns - 1;
    xTwiceForce = xForce + xForce;
    xMinusForce = -xForce;
    lRand = rand();
    p_stThis->a2_d_wHeights[0][ulIndex] =
        (ubiS16)R3_FloatToS32(xMinusForce + xTwiceForce * (MTH_tdxReal)lRand / FX_C_xRandMax);
    lRand = rand();
    p_stThis->a2_d_wHeights[0][ulIndex + 1] =
        (ubiS16)R3_FloatToS32(xMinusForce + xTwiceForce * (MTH_tdxReal)lRand / FX_C_xRandMax);
    lRand = rand();
    p_stThis->a2_d_wHeights[0][ulIndex + ulNbColumns] =
        (ubiS16)R3_FloatToS32(xMinusForce + xTwiceForce * (MTH_tdxReal)lRand / FX_C_xRandMax);
}

/* Le point P est du même côté de l'arête que le troisième sommet : produits vectoriels de même signe (xArea : aire
 * signée du triangle ; un produit nul passe)
 * EN: Point P is on the same side of the edge as the third vertex: cross products of the same sign (xArea: signed
 * area of the triangle; a zero product passes) */
static ACP_tdxBool FX_fn_bSameSide(MTH_tdxReal xArea, MTH_tdxReal xCross)
{
    if (xArea > 0.0f && !(xCross < 0.0f))
        return 1;
    return xArea < 0.0f && !(xCross > 0.0f);
}

/* 0x123f90 GetInterpolatedColor__9C_WaterFxFPfP17MTH3D_tdstVector_P14ISI_tdstColor_Ul : couleur (ARGB) au point
 * (X, Y), interpolée entre les sommets de la première face de l'élément qui le contient (en projection sur XY) :
 * couleurs des sommets (RLI ; blanc 1.0 sans RLI) et opacité (transparence des sommets × 255, sinon 255), bornées à
 * 0..255. Aucune face : 0. ulNbPoints n'est pas lu.
 * EN: GetInterpolatedColor__9C_WaterFxFPfP17MTH3D_tdstVector_P14ISI_tdstColor_Ul: color (ARGB) at point (X, Y),
 * interpolated between the vertices of the first face of the element that contains it (projected on XY):
 * vertex colors (RLI; white 1.0 without RLI) and opacity (vertex transparency × 255, otherwise 255), bounded
 * to 0..255. No face: 0. ulNbPoints is not read. */
ubiU32 FX_WaterFx_ulGetInterpolatedColor(FX_tdstWaterFx *p_stThis, float *p_xPoint, MTH3D_tdstVector *d_stPoints,
                                         struct ISI_tdstColor *d_stColors, ubiU32 ulNbPoints)
{
    GEO_tdstElementIndexedTriangles *p_stElement = (GEO_tdstElementIndexedTriangles *)p_stThis->hElement;
    ubiU32 ulNbFaces = (ubiU32)(ubiS32)p_stElement->xNbFaces;
    MTH_tdxReal a3_a4_xColor[3][4];
    MTH_tdxReal a3_xABC[3];
    MTH_tdxReal *d_xTransparency;
    ubiU32 i;
    ubiS32 j, k;

    (void)ulNbPoints;
    if (d_stColors == NULL)
        for (k = 0; k < 3; k++)
            for (j = 0; j < 4; j++)
                a3_a4_xColor[k][j] = 1.0f;
    d_xTransparency = p_stThis->hGeoObj->d_dfVertexTransparency != NULL
                          ? *(MTH_tdxReal **)p_stThis->hGeoObj->d_dfVertexTransparency
                          : NULL;
    for (i = 0; i < ulNbFaces; i++) {
        GEO_tdstTripledIndex *p_stFace =
            &((GEO_tdstElementIndexedTriangles *)p_stThis->hElement)->d_stListOfFacesTripled[i];
        ubiS32 a3_lIndex[3];
        MTH3D_tdstVector *p_stA, *p_stB, *p_stC;
        MTH_tdxReal xPX = p_xPoint[0], xPY = p_xPoint[1];
        MTH_tdxReal xABX, xABY, xBCX, xBCY, xArea;

        a3_lIndex[0] = p_stFace->a3_xIndex[0];
        a3_lIndex[1] = p_stFace->a3_xIndex[1];
        a3_lIndex[2] = p_stFace->a3_xIndex[2];
        p_stA = &d_stPoints[a3_lIndex[0]];
        p_stB = &d_stPoints[a3_lIndex[1]];
        p_stC = &d_stPoints[a3_lIndex[2]];
        xABY = p_stB->xY - p_stA->xY;
        xBCX = p_stC->xX - p_stB->xX;
        xABX = p_stB->xX - p_stA->xX;
        xBCY = p_stC->xY - p_stB->xY;
        xArea = R3_FMS(xABX, xBCY, xABY * xBCX);
        if (!FX_fn_bSameSide(xArea, R3_FMS(xABX, xPY - p_stB->xY, xABY * (xPX - p_stB->xX))))
            continue;
        if (!FX_fn_bSameSide(xArea, R3_FMS(p_stB->xX - xPX, xBCY, (p_stB->xY - xPY) * xBCX)))
            continue;
        if (!FX_fn_bSameSide(xArea, R3_FMS(p_stC->xX - xPX, p_stA->xY - p_stC->xY,
                                           (p_stC->xY - xPY) * (p_stA->xX - p_stC->xX))))
            continue;

        JR_GetABCForInterpolation(&p_stA->xX, &p_stB->xX, &p_stC->xX, p_xPoint, a3_xABC);
        if (d_stColors != NULL)
            for (k = 0; k < 3; k++) {
                a3_a4_xColor[k][0] = (MTH_tdxReal)d_stColors[a3_lIndex[k]].xR;
                a3_a4_xColor[k][1] = (MTH_tdxReal)d_stColors[a3_lIndex[k]].xG;
                a3_a4_xColor[k][2] = (MTH_tdxReal)d_stColors[a3_lIndex[k]].xB;
                a3_a4_xColor[k][3] = (MTH_tdxReal)d_stColors[a3_lIndex[k]].xA;
            }
        for (k = 0; k < 3; k++)
            a3_a4_xColor[k][3] = d_xTransparency != NULL ? FX_C_xWaterMaxColor * d_xTransparency[a3_lIndex[k]]
                                                         : FX_C_xWaterMaxColor;
        for (k = 0; k < 3; k++)
            for (j = 0; j < 4; j++) {
                if (a3_a4_xColor[k][j] < 0.0f)
                    a3_a4_xColor[k][j] = 0.0f;
                if (a3_a4_xColor[k][j] > FX_C_xWaterMaxColor)
                    a3_a4_xColor[k][j] = FX_C_xWaterMaxColor;
            }
        {
            ubiU32 a4_ulComponent[4];

            for (j = 0; j < 4; j++)
                a4_ulComponent[j] = FX_fn_ulFloatToU32(
                    R3_FMA(a3_a4_xColor[2][j], a3_xABC[2],
                           R3_FMA(a3_a4_xColor[0][j], a3_xABC[0], a3_a4_xColor[1][j] * a3_xABC[1])));
            return (a4_ulComponent[3] << 24) | ((a4_ulComponent[0] << 16) & 0x00FF0000u)
                   | ((a4_ulComponent[1] << 8) & 0x0000FF00u) | (a4_ulComponent[2] & 0x000000FFu);
        }
    }
    return 0;
}

/* 0x1229f0 Process__9C_WaterFxFPQ29IndirectX10_D3DMATRIX : un pas de l'eau quand son heure est venue (moteur ni
 * gelé ni en pause, tampons créés) : premier pas : boîte déplacée par la translation de la matrice monde et demandes
 * de perturbation en attente appliquées ; onde du personnage s'il a bougé ; gouttes au hasard (mode de
 * perturbation) ; propagation de l'onde de la grille précédente vers la nouvelle (lignes intérieures) ; coordonnées
 * de texture de chaque sommet (première ligne non écrite, dernière nulle) ; bords gauche et droit de la nouvelle
 * grille remis à zéro.
 *
 * EN: Process__9C_WaterFxFPQ29IndirectX10_D3DMATRIX: a water step when its time has come (engine neither frozen
 * nor paused, buffers created): first step: box moved by the translation of the world matrix and pending
 * perturbation requests applied; wave of the character if it has moved; random drops (perturbation mode);
 * propagation of the wave from the previous grid to the new one (inner rows); texture coordinates of each
 * vertex (first row not written, last one zero); left and right edges of the new grid reset to zero. */
void FX_WaterFx_vProcess(FX_tdstWaterFx *p_stThis, GLI_tdstD3DMatrix *p_stMatrix)
{
    MTH_tdxReal xNow;
    ubiU32 ulNbColumns, ulCount, i;
    ubiS16 *p_wNew, *p_wOld, *p_wBelow, *p_wUp;

    if (EngineIsFrozen() != 0)
        return;
    if ((ubiU8)fn_bIsEngineInPause() != 0)
        return;
    xNow = (MTH_tdxReal)GAM_g_stEngineStructure.ulCurrentTimerCount;
    if (xNow < p_stThis->xNextTime)
        return;
    p_stThis->xNextTime = p_stThis->xNextTime + p_stThis->xTimeStep;
    if (p_stThis->xNextTime < xNow)
        p_stThis->xNextTime = xNow + p_stThis->xTimeStep;

    p_wNew = p_stThis->a2_d_wHeights[p_stThis->ulCurrentHeights];
    p_wOld = p_stThis->a2_d_wHeights[p_stThis->ulCurrentHeights ^ 1];
    ulNbColumns = p_stThis->ulNbColumns;
    if (p_stThis->p_stVertexBuffer == NULL)
        return;
    if (IDirect3DVertexBuffer8_Lock(p_stThis->p_stUVBuffer, 0, p_stThis->ulNbVertices * FX_C_ulWaterUVStride,
                                    (ubiU8 **)&p_stThis->p_xLockedUVs, D3DLOCK_DISCARD) < 0)
        return;

    if (p_stThis->ulPlaced == 0) {
        FX_tdstWaterFxNode *hNode;

        p_stThis->stMatrix.m[3][0] = p_stMatrix->m[3][0];
        p_stThis->stMatrix.m[3][1] = p_stMatrix->m[3][1];
        p_stThis->stMatrix.m[3][2] = p_stMatrix->m[3][2];
        p_stThis->stMax.stV.xX = p_stThis->stMax.stV.xX + p_stMatrix->m[3][0];
        p_stThis->stMax.stV.xY = p_stThis->stMax.stV.xY + p_stMatrix->m[3][1];
        p_stThis->stMax.stV.xZ = p_stThis->stMax.stV.xZ + p_stMatrix->m[3][2];
        p_stThis->stMin.stV.xX = p_stThis->stMin.stV.xX + p_stMatrix->m[3][0];
        p_stThis->stMin.stV.xY = p_stThis->stMin.stV.xY + p_stMatrix->m[3][1];
        p_stThis->stMin.stV.xZ = p_stThis->stMin.stV.xZ + p_stMatrix->m[3][2];
        p_stThis->ulPlaced = 1;
        if (WaterFx_g_bPerturbationPending != 0)
            for (hNode = WaterFx_g_hList; hNode != NULL && WaterFx_g_bPerturbationPending != 0;
                 hNode = hNode->hNext)
                FX_WaterFx_bSetPerturbationMode(p_stThis, hNode->hWater->a2_xPendingPoint,
                                                hNode->hWater->lPendingMode, hNode->hWater->xPendingForce);
    }

    if (!(__builtin_fabsf(AGO_g_stMainCharPrevPosition.xX - AGO_g_stMainCharPosition2.xX)
          < FX_C_xWaterUnmovedEpsilon)
        || !(__builtin_fabsf(AGO_g_stMainCharPrevPosition.xY - AGO_g_stMainCharPosition2.xY)
             < FX_C_xWaterUnmovedEpsilon)
        || !(__builtin_fabsf(AGO_g_stMainCharPrevPosition.xZ - AGO_g_stMainCharPosition2.xZ)
             < FX_C_xWaterUnmovedEpsilon)) {
        MTH3D_tdstVector stPosition;

        stPosition.xX = AGO_g_stMainCharPosition.xX;
        stPosition.xY = AGO_g_stMainCharPosition.xY;
        stPosition.xZ = AGO_g_stMainCharPosition.xZ;
        FX_WaterFx_vPerturbFromCharacterPosition(p_stThis, &stPosition.xX, FX_C_xWaterCharacterForce);
    }

    /* lignes intérieures : la première ligne est sautée | EN: inner rows: the first row is skipped */
    p_wNew += ulNbColumns;
    p_wOld += ulNbColumns;

    if (p_stThis->lPerturbationMode != 0) {
        ubiU32 ulNbDrops = FX_fn_ulFloatToU32(FX_C_xWaterDropsPerColumn * (MTH_tdxReal)ulNbColumns);

        for (; ulNbDrops != 0; ulNbDrops--) {
            ubiU32 ulX, ulY, ulIndex;
            MTH_tdxReal xForce;
            ubiS32 lRand;

            lRand = rand();
            ulX = FX_fn_ulFloatToU32(1.0f + (MTH_tdxReal)(ulNbColumns - 2) * (MTH_tdxReal)lRand / FX_C_xRandMax);
            lRand = rand();
            ulY = FX_fn_ulFloatToU32(1.0f + (MTH_tdxReal)(p_stThis->ulNbRows - 2) * (MTH_tdxReal)lRand
                                                / FX_C_xRandMax);
            /* goutte : le sommet, son voisin de droite et celui du dessus (grille 0)
             * EN: drop: the vertex, its right neighbor and the one above (grid 0) */
            xForce = p_stThis->xPerturbationForce;
            ulIndex = ulX + ulNbColumns * ulY;
            lRand = rand();
            p_stThis->a2_d_wHeights[0][ulIndex] = (ubiS16)R3_FloatToS32(
                (MTH_tdxReal)p_stThis->a2_d_wHeights[0][ulIndex]
                + (-xForce + (xForce + xForce) * (MTH_tdxReal)lRand / FX_C_xRandMax));
            xForce = p_stThis->xPerturbationForce;
            lRand = rand();
            p_stThis->a2_d_wHeights[0][ulIndex + 1] = (ubiS16)R3_FloatToS32(
                (MTH_tdxReal)p_stThis->a2_d_wHeights[0][ulIndex + 1]
                + (-xForce + (xForce + xForce) * (MTH_tdxReal)lRand / FX_C_xRandMax));
            xForce = p_stThis->xPerturbationForce;
            lRand = rand();
            ulIndex = ulX + ulNbColumns * (ulY + 1);
            p_stThis->a2_d_wHeights[0][ulIndex] = (ubiS16)R3_FloatToS32(
                (MTH_tdxReal)p_stThis->a2_d_wHeights[0][ulIndex]
                + (-xForce + (xForce + xForce) * (MTH_tdxReal)lRand / FX_C_xRandMax));
        }
    }

    /* coordonnées de texture de la première ligne non écrites | EN: texture coordinates of the first row not written */
    p_stThis->p_xLockedUVs += 2 * ulNbColumns;

    /* propagation : nouvelle = (précédente / 2 + 3/8 de la somme des quatre voisines précédentes) - nouvelle,
     * amortie de 1/32 ; chaque ligne intérieure, toutes les colonnes (les bords sont remis à zéro ensuite)
     * EN: propagation: new = (previous / 2 + 3/8 of the sum of the four previous neighbors) - new, damped by 1/32;
     * each inner row, all columns (the edges are reset to zero afterwards) */
    p_wBelow = p_wOld + ulNbColumns;
    for (ulCount = p_stThis->ulNbRows - 2; ulCount != 0; ulCount--)
        for (i = ulNbColumns; i != 0; i--) {
            ubiS32 lSum = p_wOld[-1] + p_wOld[1] + *(p_wOld - ulNbColumns) + p_wBelow[0];
            ubiS32 lValue = (p_wOld[0] >> 1) + ((lSum * 6) >> 4) - p_wNew[0];

            p_wNew[0] = (ubiS16)(lValue - (lValue >> 5));
            p_wNew++;
            p_wOld++;
            p_wBelow++;
        }

    /* coordonnées de texture : U décalé par la somme avec le voisin de gauche, V par celle avec le voisin du
     * dessous (nouvelle grille)
     * EN: texture coordinates: U offset by the sum with the left neighbor, V by that with the neighbor below (new
     * grid) */
    ulCount = ulNbColumns * (p_stThis->ulNbRows - 2);
    p_wNew = p_stThis->a2_d_wHeights[p_stThis->ulCurrentHeights] + ulNbColumns;
    p_wUp = p_wNew - ulNbColumns;
    for (; ulCount != 0; ulCount--) {
        p_stThis->p_xLockedUVs[0] = FX_C_xWaterUVScale * (MTH_tdxReal)(p_wNew[0] + p_wNew[-1]);
        p_stThis->p_xLockedUVs[1] = FX_C_xWaterUVScale * (MTH_tdxReal)(p_wNew[0] + p_wUp[0]);
        p_stThis->p_xLockedUVs += 2;
        p_wNew++;
        p_wUp++;
    }
    for (i = ulNbColumns; i != 0; i--) {
        p_stThis->p_xLockedUVs[0] = 0.0f;
        p_stThis->p_xLockedUVs[1] = 0.0f;
        p_stThis->p_xLockedUVs += 2;
    }
    IDirect3DVertexBuffer8_Unlock(p_stThis->p_stUVBuffer);

    p_wNew = p_stThis->a2_d_wHeights[p_stThis->ulCurrentHeights];
    for (i = 0; i < p_stThis->ulNbRows; i++) {
        p_wNew[0] = 0;
        p_wNew += ulNbColumns;
        p_wNew[-1] = 0;
    }
}

/* ==== Feu ===================================================================================================
 * EN: ==== Fire =================================================================================================== */

#define FX_C_xFireMaxStepFactor 2.0f          /* pas plus long que deux trames (ou négatif) : une trame
                                               * EN: step longer than two frames (or negative): one frame */
#define FX_C_xFireRisePerSecond 50.0f         /* accélération verticale | EN: vertical acceleration */
#define FX_C_xFireShrinkPerSecond 1.95000005f /* baisse de la taille | EN: decrease of the size */
#define FX_C_xFirePullPerSecond 31.2499981f   /* attraction horizontale vers le centre du feu ...
                                               * EN: horizontal attraction toward the center of the fire ... */
#define FX_C_xFirePullScale 0.600000024f      /* ... multipliée par 0,6 | EN: ... multiplied by 0.6 */

/* 0xfbdc0 Process__8C_FireFxFf : anime les particules de xDeltaTime secondes (moteur non gelé ; pas borné à une
 * trame) : déplacement, montée, attraction horizontale vers le feu, effacement et rétrécissement ; une particule
 * éteinte (opacité ou taille nulle) repart du feu avec des valeurs tirées au hasard. Heure du moteur gardée.
 * EN: Process__8C_FireFxFf: animates the particles by xDeltaTime seconds (engine not frozen; step bounded to one
 * frame): movement, rise, horizontal attraction toward the fire, fading and shrinking; an extinguished
 * particle (zero opacity or size) restarts from the fire with randomly drawn values. Engine time saved. */
void FX_FireFx_vProcess(FX_tdstFireFx *p_stThis, float xDeltaTime)
{
    FX_tdstFireParticle *p_stParticle;
    MTH_tdxReal xFrameLength, xRise, xShrink, xPull;
    ubiU32 ulCount;

    if (GAM_g_stEngineStructure.bEngineFrozen != 0)
        return;
    xFrameLength = GAM_g_stEngineStructure.xFrameLength;
    if (xDeltaTime > FX_C_xFireMaxStepFactor * xFrameLength || xDeltaTime < 0.0f)
        xDeltaTime = xFrameLength;
    p_stThis->xLastTime = (MTH_tdxReal)GAM_g_stEngineStructure.ulCurrentTimerCount;
    xRise = FX_C_xFireRisePerSecond * xDeltaTime;
    xShrink = FX_C_xFireShrinkPerSecond * xDeltaTime;
    xPull = FX_C_xFirePullScale * (FX_C_xFirePullPerSecond * xDeltaTime);

    p_stParticle = (FX_tdstFireParticle *)p_stThis->d_vParticles;
    for (ulCount = p_stThis->ulNbParticles; ulCount != 0; ulCount--, p_stParticle++) {
        MTH_tdxReal xMoveX = p_stParticle->a4_xSpeed[0] * xDeltaTime;
        MTH_tdxReal xMoveY = p_stParticle->a4_xSpeed[1] * xDeltaTime;
        MTH_tdxReal xMoveZ = p_stParticle->a4_xSpeed[2] * xDeltaTime;
        MTH_tdxReal xPullX, xPullY;

        p_stParticle->a4_xPosition[0] = p_stParticle->a4_xPosition[0] + xMoveX;
        p_stParticle->a4_xPosition[1] = p_stParticle->a4_xPosition[1] + xMoveY;
        p_stParticle->a4_xPosition[2] = p_stParticle->a4_xPosition[2] + xMoveZ;
        p_stParticle->a4_xSpeed[2] = p_stParticle->a4_xSpeed[2] + xRise;
        xPullX = (p_stThis->a4_xPosition[0] - p_stParticle->a4_xPosition[0]) * xPull;
        xPullY = (p_stThis->a4_xPosition[1] - p_stParticle->a4_xPosition[1]) * xPull;
        p_stParticle->a4_xSpeed[0] = p_stParticle->a4_xSpeed[0] + xPullX;
        p_stParticle->a4_xSpeed[1] = p_stParticle->a4_xSpeed[1] + xPullY;
        /* attraction horizontale seulement : la composante Z (calculée par l'original) est remplacée par 0
         * EN: horizontal attraction only: the Z component (computed by the original) is replaced by 0 */
        p_stParticle->a4_xSpeed[2] = p_stParticle->a4_xSpeed[2] + 0.0f;
        p_stParticle->xAlpha = -R3_FMS(p_stParticle->xFadeRate, xDeltaTime, p_stParticle->xAlpha);
        p_stParticle->xSize = p_stParticle->xSize - xShrink;
        if (p_stParticle->xAlpha > 0.0f && p_stParticle->xSize > 0.0f)
            continue;

        /* particule éteinte : elle repart du feu | EN: extinguished particle: it restarts from the fire */
        p_stParticle->a4_xSpeed[0] = FX_fn_xRandom(FX_C_xFireSpeedXYMin, FX_C_xFireSpeedXYRange);
        p_stParticle->a4_xSpeed[1] = FX_fn_xRandom(FX_C_xFireSpeedXYMin, FX_C_xFireSpeedXYRange);
        p_stParticle->a4_xSpeed[2] = FX_fn_xRandom(FX_C_xFireSpeedZMin, FX_C_xFireSpeedZRange);
        p_stParticle->a4_xSpeed[3] = 0.0f;
        p_stParticle->a4_xPosition[0] = p_stThis->a4_xPosition[0];
        p_stParticle->a4_xPosition[1] = p_stThis->a4_xPosition[1];
        p_stParticle->a4_xPosition[2] = p_stThis->a4_xPosition[2];
        p_stParticle->a4_xPosition[3] = p_stThis->a4_xPosition[3];
        {
            MTH_tdxReal xSpread = FX_fn_xRandom(FX_C_xFireSpreadMin, FX_C_xFireSpreadRange);

            p_stParticle->a4_xPosition[0] = p_stParticle->a4_xPosition[0] + xSpread;
            xSpread = FX_fn_xRandom(FX_C_xFireSpreadMin, FX_C_xFireSpreadRange);
            p_stParticle->a4_xPosition[1] = p_stParticle->a4_xPosition[1] + xSpread;
        }
        p_stParticle->xAlpha = FX_fn_xRandom(FX_C_xFireAlphaMin, FX_C_xFireAlphaRange);
        p_stParticle->xFadeRate = FX_fn_xRandom(FX_C_xFireFadeMin, FX_C_xFireFadeRange);
        p_stParticle->xSize = FX_fn_xRandom(FX_C_xFireSizeMin, FX_C_xFireSizeRange);
    }
}

/* ==== Herbe =================================================================================================
 * EN: ==== Grass ================================================================================================== */

#define FX_C_lGrassFirstLayer 4               /* lLayersLeft au début du dessin
                                               * EN: lLayersLeft at the start of drawing */
#define FX_C_xGrassFirstLayerLift 0.25f       /* première couche (et dernière passe) relevée de 0,25 ...
                                               * EN: first layer (and last pass) raised by 0.25 ... */
#define FX_C_xGrassLayerStep 0.0500000007f    /* ... puis chaque couche abaissée de 0,05
                                               * EN: ... then each layer lowered by 0.05 */
#define FX_C_xGrassAlphaRefPerLayer 230.0f    /* seuil alpha : 230/4 par couche restante + 10
                                               * EN: alpha threshold: 230/4 per remaining layer + 10 */
#define FX_C_xGrassAlphaRefBase 10.0f
#define FX_C_ulGrassFinalAlphaRef 192u        /* seuil alpha de la dernière passe
                                               * EN: alpha threshold of the last pass */

/* 0xfcf70 NextLayer__9C_GrassFxFv : couche d'herbe suivante (matrice de couche déplacée en Z, seuil alpha
 * décroissant) ; plus de couche : dernière passe préparée (rend 0). Dernière passe déjà faite : écriture en
 * profondeur rétablie, rend 0.
 * EN: NextLayer__9C_GrassFxFv: next grass layer (layer matrix moved in Z, decreasing alpha threshold); no more
 * layers: last pass prepared (returns 0). Last pass already done: depth writing restored, returns 0. */
ubiS32 FX_GrassFx_bNextLayer(FX_tdstGrassFx *p_stThis)
{
    ubiS32 bMore;

    if (p_stThis->ulLayer != 0) {
        ubiU32 ulSaved = p_stThis->ulSavedZWrite;

        if (GLI_DX8_g_stRenderStates.ulZWriteEnable != ulSaved) {
            IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ZWRITEENABLE, ulSaved);
            GLI_DX8_g_stRenderStates.ulZWriteEnable = p_stThis->ulSavedZWrite;
        }
        return 0;
    }
    bMore = p_stThis->lLayersLeft > 0;
    if (p_stThis->lLayersLeft == FX_C_lGrassFirstLayer)
        p_stThis->stLayerMatrix.m[3][2] = p_stThis->stLayerMatrix.m[3][2] + FX_C_xGrassFirstLayerLift;
    p_stThis->lLayersLeft = p_stThis->lLayersLeft - 1;
    if (bMore) {
        p_stThis->stLayerMatrix.m[3][2] = p_stThis->stLayerMatrix.m[3][2] - FX_C_xGrassLayerStep;
        IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_WORLD, &p_stThis->stLayerMatrix);
        IDirect3DDevice8_SetRenderState(
            GLI_DX8_g_p_stDevice, D3DRS_ALPHAREF,
            FX_fn_ulFloatToU32(R3_FMA(FX_C_xGrassAlphaRefPerLayer * (MTH_tdxReal)p_stThis->lLayersLeft,
                                      FX_C_xGrassFirstLayerLift, FX_C_xGrassAlphaRefBase)));
    } else {
        p_stThis->stLayerMatrix.m[3][2] = FX_C_xGrassFirstLayerLift + p_stThis->stMatrix.m[3][2];
        IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_WORLD, &p_stThis->stLayerMatrix);
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ALPHAREF, FX_C_ulGrassFinalAlphaRef);
        p_stThis->ulLayer = 1;
    }
    return bMore;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU32 WaterFx_g_bPerturbationPending;   /* données+0x19af38 */
#endif /* R3_NATIVE */
