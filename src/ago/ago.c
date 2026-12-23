/*
 * ago.c — module AGO : particules, triangles du monde et éléments 2D (images, icônes, jauges).
 * Globales : src/ago/globals.tsv. Structures : ago.h.
 * EN: ago.c — AGO module: particles, world triangles and 2D elements (images, icons, gauges).
 * Globals: src/ago/globals.tsv. Structures: ago.h.
 */
#include "ago.h"
#include <stdint.h>

extern AGO_tdstPart AGO_g_a_stParts[];
extern ubiU32 AGO_g_ulNbParts;
extern ubiS32 AGO_g_lNbLimitedParts;
extern ubiU32 AGO_g_ulNbTriangles;
extern AGO_tdstBitmap AGO_g_a_stBitmaps[];
extern AGO_tdstGauge AGO_g_a_stGauges[];
extern AGO_tdstIcon AGO_g_a_stIcons[];
extern ubiS8 AGO_g_bUseCustomIconUVs;
extern MTH_tdxReal AGO_g_a2_xIconUV1[3];   /* (le 3e réel n'est écrit que par AGO_vAddParticle, type 50)
                                            * EN: (the 3rd float is only written by AGO_vAddParticle, type 50) */
extern MTH_tdxReal AGO_g_a2_xIconUV2[3];
extern ubiU8 AGO_g_ucCurrentViewportId;
extern ubiU32 AGO_g_bDisplaying2D;
extern MTH_tdxReal AGO_g_xFrameParam;
extern ubiU8 AGO_g_bMainCharPositionKnown;
extern MTH_tdxReal AGO_g_xType7NextTime;
extern MTH_tdxReal AGO_g_xLastFrameTime;
extern ubiU8 AGO_g_bReducedParticles;
extern ubiU8 AGO_g_bLockSpecialCharactersMode;
extern ubiU32 AGO_g_ulUnknown28ca4;
extern void *AGO_g_p_vUnknown28ca8;
extern void *AGO_g_p_vType7Material;
extern void *AGO_g_p_vUnknown429e8;
extern ubiU32 AGO_g_ulNbFootSteps;
extern void *AGO_g_p_vLightSpriteMaterial;
extern MTH_tdxReal AGO_g_xLightOffSqrDistance;
extern ubiU32 AGO_g_ulNbLights;
extern ubiU32 AGO_g_ulNbActiveLights;
extern ubiU8 AGO_g_bKeepBitmapSurfaces;
extern ubiU32 AGO_g_bResetRates;

/* Numéro de fenêtre rangé dans un élément 2D : 0 (toutes ?) devient 255, sinon numéro - 1
 * EN: Window number stored in a 2D element: 0 (all?) becomes 255, otherwise number - 1 */
static ubiU8 AGO_fn_ucViewportCode(int iViewport)
{
    return iViewport != 0 ? (ubiU8)(iViewport - 1) : AGO_C_ucAllViewports;
}

extern MTH_tdxReal AGO_g_xType21Phase;   /* zone du TOC | EN: TOC area */
extern MTH_tdxReal AGO_g_xNextType28Time;

/* 0x180a0 : retire les particules marquées mortes en tassant le tableau (ordre conservé)
 * EN: removes particles marked dead by compacting the array (order preserved) */
void AGO_vDestroyAllParts(void)
{
    ubiU32 ulNbParts = AGO_g_ulNbParts;
    ubiU32 ulNbRemoved = 0;
    AGO_tdstPart *p_stDst = AGO_g_a_stParts;
    AGO_tdstPart *p_stSrc = AGO_g_a_stParts;
    ubiU32 i, w;

    for (i = 0; i < ulNbParts; i++, p_stSrc++) {
        ubiU32 ulFlags = p_stSrc->ulFlags;

        if (ulFlags & AGO_C_ulFlagDead) {
            if (ulFlags & AGO_C_ulFlagLimited)
                AGO_g_lNbLimitedParts--;
            ulNbRemoved++;
            continue;
        }
        if (p_stSrc != p_stDst) {
            /* copie mot à mot (l'original copie par lwz/lfs/lfd, sans interprétation des valeurs)
             * EN: word-by-word copy (the original copies with lwz/lfs/lfd, without interpreting the values) */
            for (w = 0; w < sizeof(AGO_tdstPart) / 4; w++)
                R3_CopyWord((ubiU32 *)p_stDst + w, (ubiU32 *)p_stSrc + w);
        }
        p_stDst++;
    }
    AGO_g_ulNbParts -= ulNbRemoved;
}

/* 0xae90 : pour les démos, tue les particules de type 17 puis les retire
 * EN: for demos, kills type 17 particles then removes them */
void AGO_vClearUnwanted110AGOsForDemos(void)
{
    AGO_tdstPart *p_stPart = AGO_g_a_stParts;
    ubiU32 i;

    for (i = 0; i < AGO_g_ulNbParts; i++, p_stPart++) {
        ubiU32 ulFlags = p_stPart->ulFlags;

        if (AGO_M_ulType(ulFlags) == AGO_C_ulTypeDemoUnwanted && !(ulFlags & AGO_C_ulFlagDead))
            p_stPart->ulFlags = ulFlags | AGO_C_ulFlagDead;
    }
    AGO_vDestroyAllParts();
}

/* Coordonnée en pixels : pourcentage de la taille de la fenêtre + origine
 * EN: Coordinate in pixels: percentage of the window size + origin */
static ubiU32 AGO_fn_ulPercentToPixel(float xSize, float xPercent, float xOrigin)
{
    return (ubiU32)R3_FloatToS32(R3_FMA(xSize, xPercent / AGO_C_xPercentScale, xOrigin));
}

/* 0x176a0 : copie dans le tampon arrière les images de la fenêtre courante (de la 20e à la 1re)
 * EN: copies into the back buffer the images of the current window (from the 20th to the 1st) */
void AGO_fn_vDisplayBitmaps(GLD_tdstViewportAttributes *p_stVpt)
{
    GLD_tdstViewportAttributes *p_stView = p_stVpt;
    int i;

    for (i = AGO_C_ulNbBitmaps - 1; i >= 0; i--) {
        AGO_tdstBitmap *p_stBmp = &AGO_g_a_stBitmaps[i];
        void *p_vSurface = p_stBmp->p_vSurface;
        float xX, xY, xW, xH;

        if (p_vSurface == NULL || AGO_g_ucCurrentViewportId != p_stBmp->ucViewport)
            continue;
        xX = p_stBmp->xX;
        xY = p_stBmp->xY;
        xW = p_stBmp->xWidth;
        xH = p_stBmp->xHeight;
        GLI_fn_vBlitSurfaceForBlitInBackBuffer(
            p_vSurface, p_stBmp->ulParam1, p_stBmp->ulParam2,
            AGO_fn_ulPercentToPixel((float)p_stView->ulWidth, xX, (float)p_stView->lLeft),
            AGO_fn_ulPercentToPixel((float)p_stView->ulHeight, xY, (float)p_stView->lTop),
            AGO_fn_ulPercentToPixel((float)p_stView->ulWidth, xW, (float)p_stView->lLeft),
            AGO_fn_ulPercentToPixel((float)p_stView->ulHeight, xH, (float)p_stView->lTop), 0);
    }
}

/* 0x17880 : affiche icônes, jauges (partie pleine puis partie vide) et textes
 * EN: displays icons, gauges (full part then empty part) and texts */
void AGO_vDisplayGAUGES(GLD_tdstViewportAttributes *p_stVpt)
{
    AGO_g_bDisplaying2D = 1;
    GLI_vPrepareDisplayingAGOs(p_stVpt);
    if (!fn_bIsEngineInPause() || GAM_g_stEngineStructure.bEngineFrozen == 0) {
        AGO_tdstGauge *p_stGauge = AGO_g_a_stGauges;
        int i;

        AGO_vDisplayIcones(p_stVpt);
        for (i = 0; i < AGO_C_ulNbGauges; i++, p_stGauge++) {
            float xX1, xY1, xX2, xY2, xLimit;

            if (p_stGauge->lAlpha <= 0 || AGO_g_ucCurrentViewportId != p_stGauge->ucViewport)
                continue;
            xX1 = p_stGauge->xX1;
            xX2 = p_stGauge->xX2;
            xY2 = p_stGauge->xY2;
            xY1 = p_stGauge->xY1;
            if (xX2 - xX1 > xY2 - xY1) {
                /* jauge horizontale : remplie de gauche à droite | EN: horizontal gauge: filled from left to right */
                xLimit = xX1 + ((xX2 - xX1) * p_stGauge->xPercent) / AGO_C_xPercentScale;
                GLI_vSetGlobalAlpha((float)p_stGauge->lAlpha);
                GLI_vDraw2DSpriteWithPercent(p_stVpt, p_stGauge->xX1, p_stGauge->xY1, xLimit, p_stGauge->xY2,
                                             p_stGauge->p_stFullMaterial);
                if (p_stGauge->xPercent < AGO_C_xPercentScale)
                    GLI_vDraw2DSpriteWithPercent(p_stVpt, xLimit, p_stGauge->xY1, p_stGauge->xX2, p_stGauge->xY2,
                                                 p_stGauge->p_stEmptyMaterial);
            } else {
                /* jauge verticale : remplie de bas en haut | EN: vertical gauge: filled from bottom to top */
                xLimit = xY2 - ((xY2 - xY1) * p_stGauge->xPercent) / AGO_C_xPercentScale;
                GLI_vSetGlobalAlpha((float)p_stGauge->lAlpha);
                GLI_vDraw2DSpriteWithPercent(p_stVpt, p_stGauge->xX1, xLimit, p_stGauge->xX2, p_stGauge->xY2,
                                             p_stGauge->p_stFullMaterial);
                if (p_stGauge->xPercent < AGO_C_xPercentScale)
                    GLI_vDraw2DSpriteWithPercent(p_stVpt, p_stGauge->xX1, p_stGauge->xY1, p_stGauge->xX2, xLimit,
                                                 p_stGauge->p_stEmptyMaterial);
            }
        }
    }
    TXT_vAffiche(p_stVpt, AGO_g_xFrameParam);
    AGO_g_bDisplaying2D = 0;
}

/* 0x17c10 : définit une image (l'ancienne surface est libérée) | EN: defines an image (the old surface is freed) */
void AGO_fn_vSetBitmap(int iViewport, int iIndex, float *p_xPosition, float *p_xSize, void *p_vSurface,
                       ubiU32 ulParam1, ubiU32 ulParam2)
{
    AGO_tdstBitmap *p_stBmp = &AGO_g_a_stBitmaps[iIndex];

    if (p_stBmp->p_vSurface != NULL)
        GLI_fn_vFreeSurfaceForBlit(&p_stBmp->p_vSurface);
    R3_CopyWord(&p_stBmp->xX, &p_xPosition[0]);
    R3_CopyWord(&p_stBmp->xY, &p_xPosition[1]);
    R3_CopyWord(&p_stBmp->xWidth, &p_xSize[0]);
    R3_CopyWord(&p_stBmp->xHeight, &p_xSize[1]);
    p_stBmp->ulParam1 = ulParam1;
    p_stBmp->ulParam2 = ulParam2;
    p_stBmp->p_vSurface = p_vSurface;
    p_stBmp->ucViewport = AGO_fn_ucViewportCode(iViewport);
}

/* 0x17ed0 : définit une icône (UV imposées une fois par AGO_g_bUseCustomIconUVs, sinon toute la texture)
 * EN: defines an icon (UVs imposed once by AGO_g_bUseCustomIconUVs, otherwise the whole texture) */
void AGO_vSetIcon(int iViewport, int iIndex, float *p_xPos1, float *p_xPos2, float xAlpha, void *p_vMaterial)
{
    AGO_tdstIcon *p_stIcon = &AGO_g_a_stIcons[iIndex];

    if (AGO_g_bUseCustomIconUVs != 0) {
        float xU1 = AGO_g_a2_xIconUV1[0], xV1 = AGO_g_a2_xIconUV1[1];
        float xU2 = AGO_g_a2_xIconUV2[0], xV2 = AGO_g_a2_xIconUV2[1];

        p_stIcon->xU1 = xU1;
        p_stIcon->xV1 = xV1;
        p_stIcon->xU2 = xU2;
        p_stIcon->xV2 = xV2;
        AGO_g_bUseCustomIconUVs = 0;
    } else {
        p_stIcon->xV1 = 0.0f;
        p_stIcon->xU1 = 0.0f;
        p_stIcon->xV2 = AGO_C_xIconDefaultUV;
        p_stIcon->xU2 = AGO_C_xIconDefaultUV;
    }
    R3_CopyWord(&p_stIcon->xX1, &p_xPos1[0]);
    R3_CopyWord(&p_stIcon->xY1, &p_xPos1[1]);
    R3_CopyWord(&p_stIcon->xX2, &p_xPos2[0]);
    R3_CopyWord(&p_stIcon->xY2, &p_xPos2[1]);
    if (p_xPos1[2] != 0.0f)
        p_stIcon->xZ = p_xPos1[2];
    else
        p_stIcon->xZ = AGO_C_xIconDefaultUV;
    p_stIcon->p_stMaterial = (AGO_tdstMaterial_ *)p_vMaterial;
    p_stIcon->lAlpha = R3_FloatToS32(xAlpha);
    p_stIcon->ucViewport = AGO_fn_ucViewportCode(iViewport);
}

/* 0x18000 : définit une jauge | EN: defines a gauge */
void AGO_vSetGauge(ubiS32 lViewport, ubiS32 lIndex, float *p_xPos1, float *p_xPos2, float xPercent, float xAlpha,
                   void *p_vEmptyMaterial, void *p_vFullMaterial)
{
    AGO_tdstGauge *p_stGauge = &AGO_g_a_stGauges[lIndex];

    R3_CopyWord(&p_stGauge->xX1, &p_xPos1[0]);
    R3_CopyWord(&p_stGauge->xY1, &p_xPos1[1]);
    R3_CopyWord(&p_stGauge->xX2, &p_xPos2[0]);
    R3_CopyWord(&p_stGauge->xY2, &p_xPos2[1]);
    p_stGauge->p_stEmptyMaterial = (AGO_tdstMaterial_ *)p_vEmptyMaterial;
    p_stGauge->p_stFullMaterial = (AGO_tdstMaterial_ *)p_vFullMaterial;
    p_stGauge->xPercent = xPercent;
    p_stGauge->lAlpha = R3_FloatToS32(xAlpha);
    p_stGauge->ucViewport = AGO_fn_ucViewportCode(lViewport);
}

/* 0x189e0 : particule à recycler (la plus ancienne), ou -1.
 * Fidélité : dans la seconde boucle, l'index courant j est comparé aux champs de l'élément j - 1 (le pointeur
 * n'avance qu'en fin de tour) ; une particule morte en j - 1 fait renvoyer j.
 * EN: particle to recycle (the oldest), or -1.
 * Fidelity: in the second loop, the current index j is compared to the fields of element j - 1 (the pointer
 * only advances at the end of the iteration); a dead particle at j - 1 makes it return j. */
ubiU32 AGO_ulGetElderOne(void)
{
    AGO_tdstPart *p_stPart = AGO_g_a_stParts;
    ubiU32 i = 0, j, ulBest;
    float xOldest;

    while (p_stPart->ulFlags != AGO_C_ulFlagsFree && i < AGO_C_ulMaxParts) {
        i++;
        p_stPart++;
    }
    if (i >= AGO_C_ulMaxParts - 1)
        return (ubiU32)-1;
    ulBest = i;
    xOldest = p_stPart->xBirthTime;
    for (j = i + 1; j < AGO_C_ulMaxParts; j++, p_stPart++) {
        ubiU32 ulFlags = p_stPart->ulFlags;
        float xTime;

        if (ulFlags & AGO_C_ulFlagDead)
            return j;
        xTime = p_stPart->xBirthTime;
        if (xTime < xOldest && ulFlags != AGO_C_ulFlagsFree && AGO_M_ulType(ulFlags) != AGO_C_ulTypeNeverRecycled1
            && AGO_M_ulType(ulFlags) != AGO_C_ulTypeNeverRecycled2) {
            ulBest = j;
            xOldest = xTime;
        }
    }
    return ulBest;
}

/* 0x18ac0 : remise à zéro de tout le module (particules, éléments 2D, AGO2, AGO3)
 * EN: reset of the whole module (particles, 2D elements, AGO2, AGO3) */
void AGO_vInit(void)
{
    int i;

    AGO_g_ulNbParts = 0;
    AGO_g_bLockSpecialCharactersMode = 0;
    AGO_g_ulNbFootSteps = 0;
    AGO_g_xLastFrameTime = 0.0f;
    AGO_g_lNbLimitedParts = 0;
    AGO_g_bResetRates = 1;
    AGO_g_p_vType7Material = NULL;
    AGO_g_p_vUnknown28ca8 = NULL;
    AGO_g_ulUnknown28ca4 = 0;
    AGO_g_xType7NextTime = 0.0f;
    AGO_g_bReducedParticles = 0;
    AGO_g_p_vUnknown429e8 = NULL;
    AGO_g_bMainCharPositionKnown = 0;
    for (i = 0; i < AGO_C_ulNbGauges; i++) {
        AGO_g_a_stGauges[i].lAlpha = 0;
        AGO_g_a_stGauges[i].xPercent = 0.0f;
    }
    for (i = AGO_C_ulNbIcons - 1; i >= 0; i--)
        AGO_g_a_stIcons[i].lAlpha = 0;
    for (i = 0; i < AGO_C_ulNbBitmaps; i++) {
        AGO_tdstBitmap *p_stBmp = &AGO_g_a_stBitmaps[i];

        if (AGO_g_bKeepBitmapSurfaces == 0 && p_stBmp->p_vSurface != NULL)
            GLI_fn_vFreeSurfaceForBlit(&p_stBmp->p_vSurface);
        p_stBmp->p_vSurface = NULL;
    }
    AGO_g_bKeepBitmapSurfaces = 0;
    AGO3_vInit();
    AGO2_vReInit();
    AGO_g_ulNbTriangles = 0;
    AGO_g_ulNbActiveLights = 0;
    AGO_g_ulNbLights = 0;
    AGO_g_xLightOffSqrDistance = 4.0f;
    AGO_g_p_vLightSpriteMaterial = NULL;
    GLI_vDesinitLifeBars();
    GLI_vDesinitBigBossLifeBars();
}

/* 0x18d20 : position (translation de la matrice globale) du premier personnage principal.
 * Fonction sans résultat dans l'original, mais elle laisse la matrice dans r3, que le banc compare : on la rend.
 * EN: position (translation of the global matrix) of the first main character.
 * Function with no result in the original, but it leaves the matrix in r3, which the test bench compares: it is
 * returned. */
MAT_tdstTransformation *AGO_GetMainCharacterPosition(MTH3D_tdstVector *p_stPosition)
{
    HIE_tdstSuperObject *hChar = MC_fn_hGetCharacterInMainCharacterNode(MC_fn_hGetFirstMainCharNode());
    MAT_tdstTransformation *p_stMatrix = (MAT_tdstTransformation *)hChar->hGlobalMatrix;

    R3_CopyWord(&p_stPosition->xX, &p_stMatrix->stTransformMatrix.stCol_3.xX);
    R3_CopyWord(&p_stPosition->xY, &p_stMatrix->stTransformMatrix.stCol_3.xY);
    R3_CopyWord(&p_stPosition->xZ, &p_stMatrix->stTransformMatrix.stCol_3.xZ);
    return p_stMatrix;
}

/* ===================================================================================================== *
 * Repères orthonormés autour d'un vecteur (lot jeu)
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Orthonormal bases around a vector (game batch)
 * ===================================================================================================== */
#include "../platform/r3_port.h"

void AGO_Define_OrthogonalVectorsV1Flat(MTH3D_tdstVector *p_stV1, MTH3D_tdstVector *p_stV2,
                                        MTH3D_tdstVector *p_stV3);
void AGO_Define_OrthogonalVectors(MTH3D_tdstVector *p_stV1, MTH3D_tdstVector *p_stV2, MTH3D_tdstVector *p_stV3);

/* V2 = (xA, xB, xC) normé (norme au carré xNorm2), V3 = V1 ^ V2 (V1 relu à chaque composante, comme
 * l'original : V3 peut être V1)
 * EN: V2 = (xA, xB, xC) normalized (squared norm xNorm2), V3 = V1 ^ V2 (V1 reread at each component, like
 * the original: V3 may be V1) */
static void AGO_fn_vFinishOrthogonalVectors(MTH3D_tdstVector *p_stV1, MTH3D_tdstVector *p_stV2,
                                            MTH3D_tdstVector *p_stV3, MTH_tdxReal xA, MTH_tdxReal xB,
                                            MTH_tdxReal xC, MTH_tdxReal xNorm2)
{
    MTH_tdxReal xInv = 1.0f / (MTH_tdxReal)sqrt((double)xNorm2);

    xB = xB * xInv;
    xC = xC * xInv;
    xA = xA * xInv;
    p_stV3->xX = R3_FMS(p_stV1->xY, xC, p_stV1->xZ * xB);
    p_stV3->xY = R3_FMS(p_stV1->xZ, xA, p_stV1->xX * xC);
    p_stV3->xZ = R3_FMS(p_stV1->xX, xB, p_stV1->xY * xA);
    p_stV2->xX = xA;
    p_stV2->xY = xB;
    p_stV2->xZ = xC;
}

/* 0xb390 — V2 horizontal (perpendiculaire à V1 dans le plan XY), V3 = V1 ^ V2
 * EN: horizontal V2 (perpendicular to V1 in the XY plane), V3 = V1 ^ V2 */
void AGO_Define_OrthogonalVectorsV1Flat(MTH3D_tdstVector *p_stV1, MTH3D_tdstVector *p_stV2,
                                        MTH3D_tdstVector *p_stV3)
{
    MTH_tdxReal xX = p_stV1->xX;
    MTH_tdxReal xMinusY = -p_stV1->xY;

    AGO_fn_vFinishOrthogonalVectors(p_stV1, p_stV2, p_stV3, xMinusY, xX, 0.0f,
                                    0.0f + R3_FMA(xMinusY, xMinusY, xX * xX));
}

/* 0xb4f0 — V2 perpendiculaire à V1, choisi parmi (-y, x, 0), (0, -z, y), (-z, 0, x) : le plus long
 * EN: V2 perpendicular to V1, chosen among (-y, x, 0), (0, -z, y), (-z, 0, x): the longest */
void AGO_Define_OrthogonalVectors(MTH3D_tdstVector *p_stV1, MTH3D_tdstVector *p_stV2, MTH3D_tdstVector *p_stV3)
{
    MTH_tdxReal xX = p_stV1->xX;
    MTH_tdxReal xY = p_stV1->xY;
    MTH_tdxReal xMinusZ = -p_stV1->xZ;
    MTH_tdxReal xMinusY = -xY;
    MTH_tdxReal xXX = xX * xX;
    MTH_tdxReal xZZ = xMinusZ * xMinusZ;
    MTH_tdxReal xNorm1 = 0.0f + R3_FMA(xMinusY, xMinusY, xXX);
    MTH_tdxReal xZZ0 = xZZ + 0.0f;
    MTH_tdxReal xNorm2 = R3_FMA(xY, xY, xZZ0);
    MTH_tdxReal xNorm3 = xXX + xZZ0;
    MTH_tdxReal xA = xMinusY, xB = xX, xC = 0.0f, xNorm = xNorm1;

    if (xNorm2 > xNorm) {
        xA = 0.0f;
        xB = xMinusZ;
        xC = xY;
        xNorm = xNorm2;
    }
    if (xNorm3 > xNorm) {
        xA = xMinusZ;
        xB = 0.0f;
        xC = xX;
        xNorm = xNorm3;
    }
    AGO_fn_vFinishOrthogonalVectors(p_stV1, p_stV2, p_stV3, xA, xB, xC, xNorm);
}

/* ===================================================================================================== *
 * Vague 5 : icônes posées par le code (hors IA) et leur affichage
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Wave 5: icons set by code (outside AI) and their display
 * ===================================================================================================== */

#define AGO_C_ulLastIcon (AGO_C_ulNbIcons - 1)

extern ubiS32 GAM_g_lFixClippingParam;
extern MTH_tdxReal GLI_g_xFrameLengthScale;
extern ubiS32 AGO_g_lIconTextureState;
void GLI_DRV_fn_vSetMipMapOff(void);
void GLI_DRV_fn_vSetMipMapOn(void);
ubiS32 GLI_xRefreshAnimatedTextureIfNeeded(AGO_tdstMaterial_ *p_stMat);
void GLI_vDraw2DSpriteWithPercentAndUVs(GLD_tdstViewportAttributes *p_stVpt, float xX1, float xY1, float xX2,
                                        float xY2, float xU1, float xU2, float xV1, float xV2,
                                        AGO_tdstMaterial_ *p_stMaterial);
void GLI_vDisplayLifeBars(void);
void GLI_vDisplayBigBossLifeBars(void);
void GAM_fn_vClipFixObject(GLD_tdstViewportAttributes *p_stVpt);
void GAM_fn_vResetClipFixObject(GLD_tdstViewportAttributes *p_stVpt);
void AGO3_DisplayDigitalScore(GLD_tdstViewportAttributes *p_stVpt);

/* Partie commune d'AddIcone et AddIconeWithUVs : position, matériau, opacité, toutes fenêtres ; éteinte si y2 < 0
 * EN: Common part of AddIcone and AddIconeWithUVs: position, material, opacity, all windows; off if y2 < 0 */
static AGO_tdstIcon *AGO_fn_p_stPlaceIcon(float *p_xPos1, float *p_xPos2, float xIndex, void *p_vMaterial)
{
    AGO_tdstIcon *p_stIcon = &AGO_g_a_stIcons[R3_FloatToS32(xIndex)];

    R3_CopyWord(&p_stIcon->xX1, &p_xPos1[0]);
    R3_CopyWord(&p_stIcon->xY1, &p_xPos1[1]);
    R3_CopyWord(&p_stIcon->xX2, &p_xPos2[0]);
    R3_CopyWord(&p_stIcon->xY2, &p_xPos2[1]);
    return p_stIcon;
}

static void AGO_fn_vFinishIcon(AGO_tdstIcon *p_stIcon, float *p_xPos2, void *p_vMaterial)
{
    p_stIcon->p_stMaterial = (AGO_tdstMaterial_ *)p_vMaterial;
    p_stIcon->lAlpha = R3_FloatToS32(p_xPos2[2]);
    p_stIcon->ucViewport = AGO_C_ucAllViewports;
    if (p_stIcon->xY2 < 0.0f)
        p_stIcon->lAlpha = 0;
}

/* 0x17df0 : icône d'indice xIndex, toute la texture ; opacité dans p_xPos2[2], profondeur dans p_xPos1[2] (1 si
 * nulle)
 * EN: icon of index xIndex, whole texture; opacity in p_xPos2[2], depth in p_xPos1[2] (1 if
 * zero) */
void AddIcone(float *p_xPos1, float *p_xPos2, float xIndex, void *p_vMaterial)
{
    AGO_tdstIcon *p_stIcon = AGO_fn_p_stPlaceIcon(p_xPos1, p_xPos2, xIndex, p_vMaterial);

    p_stIcon->xV1 = 0.0f;
    p_stIcon->xU1 = 0.0f;
    p_stIcon->xV2 = AGO_C_xIconDefaultUV;
    p_stIcon->xU2 = AGO_C_xIconDefaultUV;
    if (p_xPos1[2] != 0.0f)
        R3_CopyWord(&p_stIcon->xZ, &p_xPos1[2]);
    else
        p_stIcon->xZ = AGO_C_xIconDefaultUV;
    AGO_fn_vFinishIcon(p_stIcon, p_xPos2, p_vMaterial);
}

/* 0x17cf0 : même chose avec les coordonnées de texture des deux coins
 * EN: same with the texture coordinates of the two corners */
void AddIconeWithUVs(float *p_xPos1, float *p_xPos2, float xIndex, void *p_vMaterial, float *p_xUV1, float *p_xUV2)
{
    AGO_tdstIcon *p_stIcon = AGO_fn_p_stPlaceIcon(p_xPos1, p_xPos2, xIndex, p_vMaterial);

    if (p_xPos1[2] != 0.0f)
        R3_CopyWord(&p_stIcon->xZ, &p_xPos1[2]);
    else
        p_stIcon->xZ = AGO_C_xIconDefaultUV;
    AGO_fn_vFinishIcon(p_stIcon, p_xPos2, p_vMaterial);
    R3_CopyWord(&p_stIcon->xU1, &p_xUV1[0]);
    R3_CopyWord(&p_stIcon->xV1, &p_xUV1[1]);
    R3_CopyWord(&p_stIcon->xU2, &p_xUV2[0]);
    R3_CopyWord(&p_stIcon->xV2, &p_xUV2[1]);
}

/* 0x17ab0 : icônes de la fenêtre courante (de la 200e à la 1re ; découpe de la partie fixe autour de l'icône
 * GAM_g_lFixClippingParam), puis barres de vie et score
 * EN: icons of the current window (from the 200th to the 1st; clipping of the fixed part around icon
 * GAM_g_lFixClippingParam), then health bars and score */
void AGO_vDisplayIcones(GLD_tdstViewportAttributes *p_stVpt)
{
    ubiS32 i;

    GLI_DRV_fn_vSetMipMapOff();
    for (i = AGO_C_ulLastIcon; i >= 0; i--) {
        AGO_tdstIcon *p_stIcon = &AGO_g_a_stIcons[i];

        if (i == GAM_g_lFixClippingParam)
            GAM_fn_vClipFixObject(p_stVpt);
        if (p_stIcon->lAlpha > 0 && AGO_g_ucCurrentViewportId == p_stIcon->ucViewport) {
            GLI_vSetGlobalAlpha((MTH_tdxReal)p_stIcon->lAlpha);
            AGO_g_lIconTextureState = GLI_xRefreshAnimatedTextureIfNeeded(p_stIcon->p_stMaterial);
            GLI_vDraw2DSpriteWithPercentAndUVs(p_stVpt, p_stIcon->xX1, p_stIcon->xY1, p_stIcon->xX2, p_stIcon->xY2,
                                               p_stIcon->xU1, p_stIcon->xU2, p_stIcon->xV1, p_stIcon->xV2,
                                               p_stIcon->p_stMaterial);
        }
        if (i == GAM_g_lFixClippingParam)
            GAM_fn_vResetClipFixObject(p_stVpt);
    }
    GLI_DRV_fn_vSetMipMapOn();
    AGO_g_lIconTextureState = 0;
    GLI_vDisplayLifeBars();
    GLI_vDisplayBigBossLifeBars();
    AGO3_DisplayDigitalScore(p_stVpt);
}

/* ===================================================================================================== *
 * Vague 5 : triangles du monde
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Wave 5: world triangles
 * ===================================================================================================== */

#define AGO_C_ulTriangleFlagFade 2u           /* le triangle s'éteint au fil de sa durée de vie
                                               * EN: the triangle fades out over its lifetime */
#define AGO_C_ulTriangleFlagDead 0x80000000u  /* durée de vie écoulée : retiré après l'affichage
                                               * EN: lifetime elapsed: removed after display */

extern AGO_tdstTriangle AGO_g_a_stTriangles[AGO_C_ulMaxTriangles];
extern ubiU32 AGO_g_ulTriangleTimeStamp;
void GLI_vDisplayWorldTriangle(GLD_tdstViewportAttributes *p_stVpt, float (*p_a3_xPoints)[3],
                               float (*p_a2_xParams)[2], void *p_vMaterial);

/* 0xaf40 : avance la date, affiche chaque triangle (opacité décroissante s'il s'éteint ; ulParam7 = durée de vie),
 * puis retire ceux dont la durée de vie est écoulée
 * EN: advances the date, displays each triangle (opacity decreasing if it fades; ulParam7 = lifetime),
 * then removes those whose lifetime has elapsed */
void AGO_vDisplayTriangles(GLD_tdstViewportAttributes *p_stVpt)
{
    ubiU32 i, j;

    AGO_g_ulTriangleTimeStamp++;
    for (i = 0; i < AGO_g_ulNbTriangles; i++) {
        AGO_tdstTriangle *p_stTri = &AGO_g_a_stTriangles[i];

        if (p_stTri->ulFlags & AGO_C_ulTriangleFlagFade) {
            MTH_tdxReal xAge = (MTH_tdxReal)(AGO_g_ulTriangleTimeStamp - p_stTri->ulTimeStamp - 1);

            p_stTri->xAlpha = 255.0f - 255.0f * xAge / (MTH_tdxReal)p_stTri->ulParam7;
        }
        GLI_vSetGlobalAlpha(p_stTri->xAlpha);
        GLI_vDisplayWorldTriangle(p_stVpt, (float (*)[3])p_stTri->a_stPoints, (float (*)[2])p_stTri->a_xParams,
                                  p_stTri->p_vMaterial);
        if (AGO_g_ulTriangleTimeStamp - p_stTri->ulTimeStamp >= p_stTri->ulParam7)
            p_stTri->ulFlags |= AGO_C_ulTriangleFlagDead;
    }
    i = 0;
    while (i < AGO_g_ulNbTriangles) {
        if (AGO_g_a_stTriangles[i].ulFlags & AGO_C_ulTriangleFlagDead) {
            for (j = i + 1; j < AGO_g_ulNbTriangles; j++)
                R3_MemMove(&AGO_g_a_stTriangles[j - 1], &AGO_g_a_stTriangles[j], sizeof(AGO_tdstTriangle));
            AGO_g_ulNbTriangles = AGO_g_ulNbTriangles - 1;
        } else {
            i++;
        }
    }
}

/* ===================================================================================================== *
 * Vague 5 : créateurs de particules par type (CreateTypeNNAGO : position, deuxième vecteur, matériau, taille)
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Wave 5: particle creators by type (CreateTypeNNAGO: position, second vector, material, size)
 * ===================================================================================================== */

#define AGO_C_xRandMax 32767.0f

AGO_tdstPart *AGO_vCreatePart(ubiU32 ulType, float *p_xPos1, float *p_xPos2, float xParam68, float xSize1,
                              float xSize2, void *p_vMaterial);

/* Base + amplitude × hasard | EN: Base + amplitude × random */
static MTH_tdxReal AGO_fn_xRandomIn(MTH_tdxReal xBase, MTH_tdxReal xRange)
{
    MTH_tdxReal xRandom = (MTH_tdxReal)rand();

    return xBase + xRange * xRandom / AGO_C_xRandMax;
}

/* Copie mot à mot d'un vecteur | EN: Word-by-word copy of a vector */
static void AGO_fn_vCopyVector(MTH3D_tdstVector *p_stDst, const MTH3D_tdstVector *p_stSrc)
{
    R3_CopyWord(&p_stDst->xX, &p_stSrc->xX);
    R3_CopyWord(&p_stDst->xY, &p_stSrc->xY);
    R3_CopyWord(&p_stDst->xZ, &p_stSrc->xZ);
}

/* 0x13380 : type 12, vers le haut, taille 0,1 à 0,15 | EN: type 12, upward, size 0.1 to 0.15 */
void CreateType65AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH3D_tdstVector stPos, stUp;
    MTH_tdxReal xRand;

    AGO_fn_vCopyVector(&stPos, p_stPos);
    stUp.xX = 0.0f;
    stUp.xY = 1.0f;
    stUp.xZ = 0.0f;
    (void)p_stVec;
    xRand = AGO_fn_xRandomIn(0.1f, 0.0500000045f);
    AGO_vCreatePart(12, &stPos.xX, &stUp.xX, 3.0f * xSize, xRand, xRand, p_vMaterial);
}

/* 0x11550 : particule 0x3000c703 (type 3) ; p_stVec->xZ et les UV d'icône personnalisées règlent son extinction
 * EN: particle 0x3000c703 (type 3); p_stVec->xZ and the custom icon UVs control its extinction */
void CreateType13AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH3D_tdstVector stPos, stVec;
    MTH_tdxReal xV1, xVecZ;
    AGO_tdstPart *p_stPart;

    /* sans UV personnalisées, UV1 = (1, p_stVec->xZ) sert de réglage
     * EN: without custom UVs, UV1 = (1, p_stVec->xZ) serves as a setting */
    if (AGO_g_bUseCustomIconUVs == 0) {
        AGO_g_a2_xIconUV1[0] = 1.0f;
        R3_CopyWord(&AGO_g_a2_xIconUV1[1], &p_stVec->xZ);
    }
    AGO_fn_vCopyVector(&stPos, p_stPos);
    R3_CopyWord(&stVec.xX, &p_stVec->xX);
    R3_CopyWord(&stVec.xY, &p_stVec->xY);
    stVec.xZ = 0.0f;
    xV1 = AGO_g_a2_xIconUV1[1];
    xVecZ = p_stVec->xZ;
    p_stPart = AGO_vCreatePart(0x3000c703u, &stPos.xX, &stVec.xX, xSize, 0.01f, 0.01f, p_vMaterial);
    if (p_stPart != NULL) {
        MTH_tdxReal xSpeed;

        p_stPart->xParam5c = xVecZ;
        p_stPart->xParam60 = xV1;
        xSpeed = 255.0f / AGO_g_a2_xIconUV1[0];
        p_stPart->xFadeSpeed = xSpeed;
        p_stPart->xAlpha = R3_FMA(xSize, xSpeed, 255.0f);
    }
}

/* 0x134b0 : xSize particules 0x6000 réparties sur le segment, décalées d'une phase qui avance avec le temps
 * EN: xSize 0x6000 particles spread along the segment, shifted by a phase that advances with time */
void CreateType21AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stEnd, void *p_vMaterial, float xSize)
{
    MTH3D_tdstVector stStep, stPos;
    MTH_tdxReal xInv = 1.0f / xSize;
    MTH_tdxReal xPhase;
    ubiS32 i;

    stStep.xX = xInv * (p_stEnd->xX - p_stPos->xX);
    stStep.xY = xInv * (p_stEnd->xY - p_stPos->xY);
    stStep.xZ = xInv * (p_stEnd->xZ - p_stPos->xZ);
    for (i = 0; (MTH_tdxReal)i < xSize; i++) {
        MTH_tdxReal xT = (MTH_tdxReal)i + AGO_g_xType21Phase;
        AGO_tdstPart *p_stPart;

        stPos.xX = R3_FMA(xT, stStep.xX, p_stPos->xX);
        stPos.xY = R3_FMA(xT, stStep.xY, p_stPos->xY);
        stPos.xZ = R3_FMA(xT, stStep.xZ, p_stPos->xZ);
        p_stPart = AGO_vCreatePart(0x6000, &stPos.xX, NULL, 2.0f, 0.699999988f, 0.699999988f, p_vMaterial);
        if (p_stPart != NULL)
            p_stPart->xAlpha = 400.0f;
    }
    xPhase = R3_FMA(6.12345600f, AGO_g_xFrameParam, AGO_g_xType21Phase);
    AGO_g_xType21Phase = xPhase;
    while (!(xPhase < 1.0f))
        xPhase = xPhase - 1.0f;
    AGO_g_xType21Phase = xPhase;
}

/* 0x14160 : trois particules 0x5400 tirées sur le segment (de 5 à 95 %), vers p_stEnd, taille 0,2 à 1
 * EN: three 0x5400 particles drawn on the segment (from 5 to 95%), toward p_stEnd, size 0.2 to 1 */
void CreateType72AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stEnd, void *p_vMaterial, float xSize)
{
    MTH3D_tdstVector stPos, stEnd;
    ubiS32 i;

    AGO_fn_vCopyVector(&stEnd, p_stEnd);
    for (i = 0; i < 3; i++) {
        MTH_tdxReal xT = AGO_fn_xRandomIn(0.0500000007f, 0.899999976f);
        MTH_tdxReal xRand;

        stPos.xX = R3_FMA(xT, p_stEnd->xX - p_stPos->xX, p_stPos->xX);
        stPos.xY = R3_FMA(xT, p_stEnd->xY - p_stPos->xY, p_stPos->xY);
        stPos.xZ = R3_FMA(xT, p_stEnd->xZ - p_stPos->xZ, p_stPos->xZ);
        xRand = AGO_fn_xRandomIn(0.200000003f, 0.800000012f);
        AGO_vCreatePart(0x5400, &stPos.xX, &stEnd.xX, xSize, xRand, xRand, p_vMaterial);
    }
}

/* 0x142f0 : deux particules 0x30005100 de part et d'autre de la direction horizontale de p_stVec (écart de -0,9 à 0)
 * relevées de 0,2 ; rien si cette direction est presque nulle
 * EN: two 0x30005100 particles on either side of the horizontal direction of p_stVec (spread from -0.9 to 0)
 * raised by 0.2; nothing if this direction is almost zero */
void CreateType8AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH3D_tdstVector stLeft, stVec, stRight;
    MTH_tdxReal xPerpX, xPerpY, xLength, xT;

    (void)xSize;
    R3_CopyWord(&stLeft.xX, &p_stPos->xX);
    R3_CopyWord(&stLeft.xY, &p_stPos->xY);
    stLeft.xZ = p_stPos->xZ + 0.200000003f;
    stRight = stLeft;
    AGO_fn_vCopyVector(&stVec, p_stVec);
    /* (xPerpY, -xPerpX) : perpendiculaire horizontale | EN: (xPerpY, -xPerpX): horizontal perpendicular */
    xPerpY = p_stVec->xX;
    xPerpX = -p_stVec->xY;
    xLength = (MTH_tdxReal)sqrt(R3_FMA(xPerpX, xPerpX, xPerpY * xPerpY));
    if (xLength < 0.00999999978f)
        return;
    xPerpX = xPerpX * (0.400000006f / xLength);
    xPerpY = xPerpY * (0.400000006f / xLength);
    xT = AGO_fn_xRandomIn(-0.899999976f, 0.899999976f);
    stLeft.xX = stLeft.xX + R3_FMA(xT, stVec.xX, -xPerpX);
    stLeft.xY = stLeft.xY + R3_FMA(xT, stVec.xY, -xPerpY);
    xT = AGO_fn_xRandomIn(-0.899999976f, 0.899999976f);
    stRight.xX = stRight.xX + R3_FMA(xT, stVec.xX, xPerpX);
    stRight.xY = stRight.xY + R3_FMA(xT, stVec.xY, xPerpY);
    AGO_vCreatePart(0x30005100u, &stLeft.xX, &stVec.xX, 200.0f, 0.200000003f, 0.800000012f, p_vMaterial);
    AGO_vCreatePart(0x30005100u, &stRight.xX, &stVec.xX, 200.0f, 0.200000003f, 0.800000012f, p_vMaterial);
}

/* 0x13670 : huit particules 0x3009 projetées le long de p_stVec (durée d'animation tirée à chaque fois)
 * EN: eight 0x3009 particles thrown along p_stVec (animation duration drawn each time) */
void CreateType15AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH3D_tdstVector stPos, stSpeed;
    ubiS32 i;

    for (i = 8; i > 0; i--) {
        MTH_tdxReal xOffset, xSpeed, xSize3;

        GLI_g_xFrameLengthScale = AGO_fn_xRandomIn(0.200000003f, 2.79999995f);
        xOffset = AGO_fn_xRandomIn(-0.5f, 1.29999995f);
        xSpeed = xSize * AGO_fn_xRandomIn(0.5f, 1.70000005f);
        xSize3 = AGO_fn_xRandomIn(0.800000012f, 0.699999988f);
        stSpeed.xX = xSpeed * p_stVec->xX;
        stPos.xX = R3_FMA(xOffset, p_stVec->xX, p_stPos->xX);
        stSpeed.xY = xSpeed * p_stVec->xY;
        stPos.xY = R3_FMA(xOffset, p_stVec->xY, p_stPos->xY);
        stSpeed.xZ = xSpeed * p_stVec->xZ;
        stPos.xZ = R3_FMA(xOffset, p_stVec->xZ, p_stPos->xZ);
        AGO_vCreatePart(0x3009, &stPos.xX, &stSpeed.xX, xSpeed, xSize3, xSize3, p_vMaterial);
    }
}

/* 0x12650 : dix particules 0x10001 en éventail horizontal aléatoire, taille 1 à 3
 * EN: ten 0x10001 particles in a random horizontal fan, size 1 to 3 */
void CreateType104AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH3D_tdstVector stPos, stDir;
    ubiS32 i;

    (void)xSize;
    AGO_fn_vCopyVector(&stPos, p_stPos);
    AGO_fn_vCopyVector(&stDir, p_stVec);
    for (i = 0; i < 10; i++) {
        MTH_tdxReal xSize1;

        stDir.xX = AGO_fn_xRandomIn(-1.0f, 2.0f);
        stDir.xZ = 0.0f;
        stDir.xY = AGO_fn_xRandomIn(-1.0f, 2.0f);
        xSize1 = AGO_fn_xRandomIn(1.0f, 2.0f);
        AGO_vCreatePart(0x10001, &stPos.xX, &stDir.xX, xSize1, 0.0f, 0.0f, p_vMaterial);
    }
}

/* 0x13d70 : dix éclats 0x21001 projetés au hasard (vers le haut), sauf si AGO_g_bReducedParticles est posé ;
 * leur première taille est la hauteur du point de départ (sic)
 * EN: ten 0x21001 shards thrown at random (upward), unless AGO_g_bReducedParticles is set;
 * their first size is the height of the starting point (sic) */
void CreateType60AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH3D_tdstVector stPos, stSpeed;
    ubiS32 i;

    (void)xSize;
    if ((ubiS8)AGO_g_bReducedParticles != 0)
        return;
    AGO_fn_vCopyVector(&stPos, p_stPos);
    AGO_fn_vCopyVector(&stSpeed, p_stVec);
    for (i = 0; i < 10; i++) {
        MTH_tdxReal xSize2;

        stSpeed.xX = AGO_fn_xRandomIn(-3.0f, 6.0f);
        stSpeed.xY = AGO_fn_xRandomIn(-3.0f, 6.0f);
        stSpeed.xZ = AGO_fn_xRandomIn(2.0f, 4.0f);
        xSize2 = AGO_fn_xRandomIn(0.0299999993f, 0.0200000014f);
        AGO_vCreatePart(0x21001, &stPos.xX, &stSpeed.xX, stPos.xZ, xSize2, xSize2, p_vMaterial);
    }
}

/* 0x13f60 : une particule 0x90003 : position = p_stPos + 4 × p_stVec + 0,3 × décalage + bruit ±4, vitesse =
 * décalage + bruit de -0,2 à 0,2 ; le décalage est le vecteur rangé en AGO_g_a2_xIconUV1 (trois réels lus)
 * EN: one 0x90003 particle: position = p_stPos + 4 × p_stVec + 0.3 × offset + noise ±4, velocity =
 * offset + noise from -0.2 to 0.2; the offset is the vector stored in AGO_g_a2_xIconUV1 (three floats read) */
void CreateType52AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH3D_tdstVector stPos, stSpeed;
    MTH_tdxReal *p_xPos = &stPos.xX, *p_xSpeed = &stSpeed.xX;
    MTH_tdxReal *p_xSrc = &p_stPos->xX, *p_xVec = &p_stVec->xX;
    MTH_tdxReal *p_xOffset = AGO_g_a2_xIconUV1;  /* vecteur de trois réels (supposé)
                                                  * EN: vector of three floats (assumed) */
    MTH_tdxReal xSize2;
    ubiS32 k;

    (void)xSize;
    AGO_fn_vCopyVector(&stPos, p_stPos);
    AGO_fn_vCopyVector(&stSpeed, p_stVec);
    for (k = 0; k < 3; k++) {
        MTH_tdxReal xNoise = AGO_fn_xRandomIn(-4.0f, 8.0f);

        p_xPos[k] = R3_FMA(0.300000012f, p_xOffset[k], R3_FMA(4.0f, p_xVec[k], p_xSrc[k]) + xNoise);
        xNoise = AGO_fn_xRandomIn(-0.200000003f, 0.400000006f);
        p_xSpeed[k] = p_xOffset[k] + xNoise;
    }
    xSize2 = AGO_fn_xRandomIn(0.400000006f, 0.0499999821f);
    AGO_vCreatePart(0x90003, &stPos.xX, &stSpeed.xX, 1.0f, xSize2, xSize2, p_vMaterial);
}

/* 0x13b20 : dix particules 0x10003 en éventail horizontal aléatoire (plus petites si AGO_g_bReducedParticles est
 * posé)
 * EN: ten 0x10003 particles in a random horizontal fan (smaller if AGO_g_bReducedParticles is
 * set) */
void CreateType62AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH3D_tdstVector stPos, stDir;
    ubiS32 i;

    (void)xSize;
    AGO_fn_vCopyVector(&stPos, p_stPos);
    AGO_fn_vCopyVector(&stDir, p_stVec);
    for (i = 0; i < 10; i++) {
        MTH_tdxReal xSize1, xSize2;

        stDir.xX = AGO_fn_xRandomIn(-1.0f, 2.0f);
        stDir.xZ = 0.0f;
        stDir.xY = AGO_fn_xRandomIn(-1.0f, 2.0f);
        xSize2 = AGO_fn_xRandomIn(0.00999999978f, 0.0900000036f);
        if ((ubiS8)AGO_g_bReducedParticles != 0)
            xSize1 = AGO_fn_xRandomIn(0.200000003f, 0.800000012f);
        else
            xSize1 = AGO_fn_xRandomIn(1.0f, 2.0f);
        AGO_vCreatePart(0x10003, &stPos.xX, &stDir.xX, xSize1, xSize2, xSize2, p_vMaterial);
    }
}

/* 0x11040 : couronne de (int)xSize particules 0xc703 (rayon p_stVec->xX) ; réglages pris dans les vecteurs
 * AGO_g_a2_xIconUV1/2 (trois réels chacun ; valeurs par défaut posées sans UV personnalisées)
 * EN: ring of (int)xSize 0xc703 particles (radius p_stVec->xX); settings taken from the vectors
 * AGO_g_a2_xIconUV1/2 (three floats each; default values set without custom UVs) */
void CreateType18AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    extern MTH_tdxReal AGO_g_xCustomIconParam;
    MTH_tdxReal *p_xSet1 = AGO_g_a2_xIconUV1;  /* durée d'animation, écart, échelle de vitesse (supposé)
                                                * EN: animation duration, spread, velocity scale (assumed) */
    MTH_tdxReal *p_xSet2 = AGO_g_a2_xIconUV2;  /* 255 / extinction, paramètre 0x70, vitesse verticale
                                                * EN: 255 / extinction, parameter 0x70, vertical velocity */
    MTH3D_tdstVector stPos, stSpeed;
    MTH_tdxReal xRadius;
    ubiS32 i, lNb;

    if (AGO_g_bUseCustomIconUVs == 0) {
        p_xSet1[0] = 1.04999995f;
        p_xSet1[1] = 0.25f;
        p_xSet1[2] = 1.0f;
        p_xSet2[0] = 100.0f;
        p_xSet2[1] = 160.0f;
        p_xSet2[2] = 1.52999997f;
        AGO_g_xCustomIconParam = 0.0f;
    }
    lNb = R3_FloatToS32(xSize);
    xRadius = p_stVec->xX;
    for (i = 0; i < lNb; i++) {
        MTH_tdxReal xAngle = 6.28320000f * (MTH_tdxReal)i / (MTH_tdxReal)lNb;
        MTH_tdxReal xCos = (MTH_tdxReal)cos((double)xAngle);
        MTH_tdxReal xSin = (MTH_tdxReal)sin((double)xAngle);
        MTH_tdxReal xSpread = p_xSet1[1];
        MTH_tdxReal xJitter = AGO_fn_xRandomIn(-xSpread, xSpread + xSpread);
        MTH_tdxReal xRCos = xRadius * xCos;
        MTH_tdxReal xRSin = xRadius * xSin;
        MTH_tdxReal xSize2;
        AGO_tdstPart *p_stPart;

        stSpeed.xX = p_xSet1[2] * xRCos;
        stSpeed.xY = p_xSet1[2] * xRSin;
        GLI_g_xFrameLengthScale = p_xSet1[0] + xJitter;
        stPos.xX = p_stPos->xX + xRCos;
        stPos.xY = p_stPos->xY + xRSin;
        R3_CopyWord(&stPos.xZ, &p_stPos->xZ);
        R3_CopyWord(&stSpeed.xZ, &p_xSet2[2]);
        xSpread = p_stVec->xZ;
        xSize2 = p_stVec->xY + AGO_fn_xRandomIn(-xSpread, xSpread + xSpread);
        p_stPart = AGO_vCreatePart(0xc703, &stPos.xX, &stSpeed.xX, xSize, xSize2, xSize2, p_vMaterial);
        if (p_stPart != NULL) {
            p_stPart->xParam5c = AGO_g_xCustomIconParam;
            p_stPart->xParam60 = AGO_g_xCustomIconParam;
            p_stPart->xAlpha = p_xSet2[1];
            p_stPart->xFadeSpeed = 255.0f / p_xSet2[0];
        }
    }
}

/* 0x13890 : une particule 0x4000000a partie de p_stEnd, lancée dans une direction tirée au hasard sur le cercle
 * perpendiculaire à (p_stPos - p_stEnd), à la vitesse xSize ; arrivée p_stPos
 * EN: one 0x4000000a particle starting from p_stEnd, launched in a direction drawn at random on the circle
 * perpendicular to (p_stPos - p_stEnd), at speed xSize; destination p_stPos */
void CreateType35AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stEnd, void *p_vMaterial, float xSize)
{
    extern ubiU32 AGO_g_bOddFrame;
    MTH3D_tdstVector stDir, stO1, stO2, stStart, stTarget;
    MTH_tdxReal xInv, xAngle, xCos, xSin, xSqNorm, xScale;

    stDir.xX = p_stPos->xX - p_stEnd->xX;
    stDir.xY = p_stPos->xY - p_stEnd->xY;
    stDir.xZ = p_stPos->xZ - p_stEnd->xZ;
    xInv = 1.0f / (MTH_tdxReal)sqrt(R3_FMA(stDir.xZ, stDir.xZ, R3_FMA(stDir.xX, stDir.xX, stDir.xY * stDir.xY)));
    stDir.xX = stDir.xX * xInv;
    stDir.xY = stDir.xY * xInv;
    stDir.xZ = stDir.xZ * xInv;
    AGO_Define_OrthogonalVectors(&stDir, &stO1, &stO2);
    xAngle = AGO_fn_xRandomIn(-6.28000021f, 12.5600004f);
    xCos = (MTH_tdxReal)cos((double)xAngle);
    xSin = (MTH_tdxReal)sin((double)xAngle);
    stDir.xY = R3_FMA(xCos, stO1.xY, xSin * stO2.xY);
    stDir.xX = R3_FMA(xCos, stO1.xX, xSin * stO2.xX);
    stDir.xZ = R3_FMA(xCos, stO1.xZ, xSin * stO2.xZ);
    xSqNorm = R3_FMA(stDir.xZ, stDir.xZ, R3_FMA(stDir.xX, stDir.xX, stDir.xY * stDir.xY));
    if (xSqNorm < 1.0f && AGO_g_bOddFrame != 0)
        xScale = xSqNorm * xSize;
    else
        xScale = xSize * (1.0f / (MTH_tdxReal)sqrt(xSqNorm));
    stStart.xX = R3_FMA(xScale, stDir.xX, p_stEnd->xX);
    stStart.xY = R3_FMA(xScale, stDir.xY, p_stEnd->xY);
    stStart.xZ = R3_FMA(xScale, stDir.xZ, p_stEnd->xZ);
    AGO_fn_vCopyVector(&stTarget, p_stPos);
    AGO_vCreatePart(0x4000000au, &stStart.xX, &stTarget.xX, 2.0f, 0.899999976f, 0.899999976f, p_vMaterial);
}

/* 0x12360 : deux particules 23 autour de la position (±20 en X et Y, 2,2 à 6,6 au-dessus)
 * EN: two type 23 particles around the position (±20 in X and Y, 2.2 to 6.6 above) */
void CreateType1202AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    extern void *AGO_g_p_vCustomIconMaterial;
    MTH3D_tdstVector stPos, stDir;
    ubiS32 i;

    (void)p_stVec;
    (void)xSize;
    for (i = 0; i < 2; i++) {
        MTH_tdxReal xSize2, xSize3;
        AGO_tdstPart *p_stPart;

        AGO_fn_vCopyVector(&stPos, p_stPos);
        stPos.xX = stPos.xX + AGO_fn_xRandomIn(-20.0f, 40.0f);
        stPos.xY = stPos.xY + AGO_fn_xRandomIn(-20.0f, 40.0f);
        {
            MTH_tdxReal xRise = AGO_fn_xRandomIn(2.20000005f, 4.39999962f);

            stDir.xX = -0.5f;
            stDir.xY = 0.5f;
            stDir.xZ = 0.0f;
            stPos.xZ = stPos.xZ + xRise;
        }
        xSize2 = AGO_fn_xRandomIn(25.0f, 20.0f);
        xSize3 = AGO_fn_xRandomIn(25.0f, 20.0f);
        p_stPart = AGO_vCreatePart(23, &stPos.xX, &stDir.xX, 0.5f, xSize2, xSize3, p_vMaterial);
        if (p_stPart != NULL) {
            p_stPart->p_vMaterial4c = AGO_g_p_vCustomIconMaterial;
            p_stPart->xParam3c = AGO_fn_xRandomIn(120.0f, 80.0f);
            p_stPart->xParam40 = 1.0f;
            p_stPart->xParam44 = AGO_fn_xRandomIn(50.0f, 100.0f);
            p_stPart->xAlpha = 5.0f;
        }
    }
}

/* 0x12050 : une particule 0x4016 près de la position, qui est elle-même déplacée au hasard (X : -8 à 2,
 * Y : -2 à 8)
 * EN: one 0x4016 particle near the position, which is itself moved at random (X: -8 to 2,
 * Y: -2 to 8) */
void CreateType1203AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH3D_tdstVector stPos, stSpeed;
    MTH_tdxReal xSize2;
    AGO_tdstPart *p_stPart;

    (void)p_stVec;
    (void)xSize;
    p_stPos->xX = p_stPos->xX + AGO_fn_xRandomIn(-8.0f, 10.0f);
    p_stPos->xY = p_stPos->xY + AGO_fn_xRandomIn(-2.0f, 10.0f);
    AGO_fn_vCopyVector(&stPos, p_stPos);
    stPos.xZ = stPos.xZ + AGO_fn_xRandomIn(-0.200000003f, 0.400000006f);
    stSpeed.xX = 0.300000012f * (MTH_tdxReal)rand() / AGO_C_xRandMax;
    stSpeed.xY = AGO_fn_xRandomIn(16.0f, 4.0f);
    stSpeed.xZ = 0.899999976f + (MTH_tdxReal)rand() / AGO_C_xRandMax;
    xSize2 = AGO_fn_xRandomIn(0.200000003f, 0.200000003f);
    p_stPart = AGO_vCreatePart(0x4016, &stPos.xX, &stSpeed.xX, 0.5f, xSize2, xSize2, p_vMaterial);
    if (p_stPart != NULL) {
        p_stPart->xAlpha = 200.0f;
        p_stPart->xParam5c = 1.0f;
        p_stPart->xParam58 = AGO_fn_xRandomIn(50.0f, 80.0f);
        p_stPart->xParam3c = stSpeed.xX;
        p_stPart->xParam40 = 20.0f;
    }
}

/* ---- créateurs à cadence limitée ---- | EN: ---- rate-limited creators ---- */

extern ubiU32 AGO_g_ulTimerCurrent;
extern ubiU32 AGO_g_ulTimerPrevious;
extern ubiS32 AGO_g_bTimeFrozen;
extern MTH_tdxReal AGO_g_xFrozenTime;
extern MTH_tdxReal AGO_g_xNextType1204Time;
extern MTH_tdxReal AGO_g_xNextType83Time;
extern MTH_tdxReal GLI_g_xCurrentTime;
extern ubiU32 HIE_g_ulFakeInstanceCondition;

/* Heure courante en secondes (rangée dans GLI_g_xCurrentTime). Pendant l'affichage des fausses instances, l'heure
 * est gardée pour être reprise telle quelle au calcul suivant.
 * EN: Current time in seconds (stored in GLI_g_xCurrentTime). While fake instances are displayed, the time
 * is kept so as to be reused as is in the next computation. */
static MTH_tdxReal AGO_fn_xUpdateCurrentTime(void)
{
    MTH_tdxReal xTime;

    if (HIE_g_ulFakeInstanceCondition == 1) {
        ubiU32 ulTimer = GAM_g_stEngineStructure.ulCurrentTimerCount;
        MTH_tdxReal xMs;

        AGO_g_bTimeFrozen = 1;
        AGO_g_ulTimerPrevious = AGO_g_ulTimerCurrent;
        AGO_g_ulTimerCurrent = ulTimer;
        xMs = (MTH_tdxReal)ulTimer;
        xTime = 0.00100000005f * xMs;
        AGO_g_xFrozenTime = xMs;
    } else if (AGO_g_bTimeFrozen == 1) {
        AGO_g_bTimeFrozen = 0;
        xTime = 0.00100000005f * AGO_g_xFrozenTime;
    } else {
        ubiU32 ulTimer = GAM_g_stEngineStructure.ulCurrentTimerCount;

        AGO_g_ulTimerPrevious = AGO_g_ulTimerCurrent;
        AGO_g_ulTimerCurrent = ulTimer;
        xTime = 0.00100000005f * (MTH_tdxReal)ulTimer;
    }
    GLI_g_xCurrentTime = xTime;
    return xTime;
}

/* Cadence : vrai (et prochaine heure = maintenant + xPeriod) si l'heure *p_xNext est atteinte ; *p_xNext est
 * remise à l'heure courante si elle est nulle ou si AGO_g_bResetRates est posé
 * EN: Rate: true (and next time = now + xPeriod) if the time *p_xNext is reached; *p_xNext is
 * reset to the current time if it is zero or if AGO_g_bResetRates is set */
static ACP_tdxBool AGO_fn_bTimeGate(MTH_tdxReal *p_xNext, MTH_tdxReal xTime, MTH_tdxReal xPeriod)
{
    if (AGO_g_bResetRates != 0 || *p_xNext == 0.0f)
        *p_xNext = xTime;
    if (*p_xNext > xTime)
        return 0;
    *p_xNext = xPeriod + xTime;
    return 1;
}

/* ---- création d'une particule et créateurs à réglages d'icône (vague 11) ----
 * EN: ---- creation of a particle and creators with icon settings (wave 11) ---- */

extern MTH_tdxReal AGO_g_xStartFrameOffset;
extern MTH_tdxReal AGO_g_xCustomIconParam;
extern void *AGO_g_p_vCustomIconMaterial;
extern MTH_tdxReal GLI_g_xCyclingTexturesTime;

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature (même code que GLI_fn_ulFloatToU32, src/gli)
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation (same code as GLI_fn_ulFloatToU32, src/gli) */
static ubiU32 AGO_fn_ulFloatToU32(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* Amplitude × hasard, sans base (pas de « 0 + » : -0 doit rester -0)
 * EN: Amplitude × random, without base (no "0 + ": -0 must remain -0) */
static MTH_tdxReal AGO_fn_xRandomScaled(MTH_tdxReal xRange)
{
    MTH_tdxReal xRandom = (MTH_tdxReal)rand();

    return xRange * xRandom / AGO_C_xRandMax;
}

/* Hasard dans [-xSpread, xSpread] | EN: Random in [-xSpread, xSpread] */
static MTH_tdxReal AGO_fn_xRandomSpread(MTH_tdxReal xSpread)
{
    return AGO_fn_xRandomIn(-xSpread, xSpread + xSpread);
}

/* Champ ulType de AGO_vCreatePart : octet bas = type ; quartet haut = construction du repère
 * EN: ulType field of AGO_vCreatePart: low byte = type; high nibble = construction of the basis */
#define AGO_C_ulFlagsHighMask 0xF0000000u
#define AGO_C_ulFlagsOrthoFromSpeed 0x20000000u   /* stPosition et stParam3c : repère orthonormé autour de stSpeed
                                                   * EN: stPosition and stParam3c: orthonormal basis around stSpeed */
#define AGO_C_ulFlagsRotatedFrame 0x90000000u     /* même repère tourné de l'angle xParam68, puis quartet → 0x2
                                                   * EN: same basis rotated by angle xParam68, then nibble → 0x2 */
#define AGO_C_ulFlagsFade7Mask 0x0000F000u
#define AGO_C_ulFlagsFade7 0x00007000u            /* xAlpha = 5 au lieu de 255 | EN: xAlpha = 5 instead of 255 */
#define AGO_C_ulTypeOpacityFromSpeed 0x10003300u  /* xAlpha = premier réel de p_xPos2
                                                   * EN: xAlpha = first float of p_xPos2 */
#define AGO_C_xInitialAlpha 255.0f
#define AGO_C_xMsToSeconds 0.00100000005f
#define AGO_C_xQuarterTurn 1.57079625f

/* 0x18200 : prend une particule (nouvelle, ou la plus ancienne quand le tableau est plein ; NULL si aucune, ou si
 * elle est « limitée » et que les 35 limitées sont déjà en vie), la place en p_xPos1 avec la vitesse p_xPos2
 * (facultative), la date et l'initialise selon son type. xParam68 : rangé en +0x68 (rayon du type 12, angle des
 * types 0x9…).
 * EN: takes a particle (new, or the oldest when the array is full; NULL if none, or if it is "limited" and the
 * 35 limited ones are already alive), places it at p_xPos1 with velocity p_xPos2 (optional) and the date, and
 * initializes it according to its type. xParam68: stored at +0x68 (radius of type 12, angle of types 0x9…). */
AGO_tdstPart *AGO_vCreatePart(ubiU32 ulType, float *p_xPos1, float *p_xPos2, float xParam68, float xSize1,
                              float xSize2, void *p_vMaterial)
{
    ubiU32 ulLimited = ulType & AGO_C_ulFlagLimited;
    AGO_tdstPart *p_stPart;
    MTH_tdxReal xTime, xFrame;
    ubiU32 ulPartType, ulHigh;

    if (ulLimited != 0 && AGO_g_ulNbParts != AGO_C_ulMaxParts) {
        if (AGO_g_lNbLimitedParts == AGO_C_ulMaxLimitedParts)
            return NULL;
        AGO_g_lNbLimitedParts++;
    }
    if (AGO_g_ulNbParts == AGO_C_ulMaxParts) {
        ubiU32 ulIndex = AGO_ulGetElderOne();

        if (ulIndex == (ubiU32)-1)
            return NULL;
        p_stPart = &AGO_g_a_stParts[ulIndex];
    } else {
        p_stPart = &AGO_g_a_stParts[AGO_g_ulNbParts++];
    }

    p_stPart->ulFlags = ulType;
    R3_CopyWord(&p_stPart->stInitialPosition.xX, &p_xPos1[0]);
    R3_CopyWord(&p_stPart->stInitialPosition.xY, &p_xPos1[1]);
    R3_CopyWord(&p_stPart->stInitialPosition.xZ, &p_xPos1[2]);
    R3_CopyWord(&p_stPart->stPosition.xX, &p_xPos1[0]);
    R3_CopyWord(&p_stPart->stPosition.xY, &p_xPos1[1]);
    R3_CopyWord(&p_stPart->stPosition.xZ, &p_xPos1[2]);
    if (p_xPos2 != NULL) {
        R3_CopyWord(&p_stPart->stSpeed.xX, &p_xPos2[0]);
        R3_CopyWord(&p_stPart->stSpeed.xY, &p_xPos2[1]);
        R3_CopyWord(&p_stPart->stSpeed.xZ, &p_xPos2[2]);
    }

    xTime = AGO_fn_xUpdateCurrentTime();
    p_stPart->xBirthTime = xTime;
    p_stPart->ulId = 0;
    p_stPart->xSize1 = xSize1;
    p_stPart->xSize2 = xSize2;
    p_stPart->ulTimeStamp = AGO_g_ulTimerCurrent;
    p_stPart->xLifeParam = xParam68;
    p_stPart->p_stMaterial = (AGO_tdstMaterial_ *)p_vMaterial;
    /* image de départ (supposé) : temps des textures cycliques tronqué + AGO_g_xStartFrameOffset (somme en simple
     * précision d'un entier exact en double)
     * EN: starting frame (assumed): truncated time of cyclic textures + AGO_g_xStartFrameOffset (single-precision sum
     * of an integer exact in double) */
    xFrame = (MTH_tdxReal)((double)R3_FloatToS32(GLI_g_xCyclingTexturesTime) + (double)AGO_g_xStartFrameOffset);
    p_stPart->ulStartFrame = AGO_fn_ulFloatToU32(xFrame);
    R3_CopyWord(&p_stPart->xParam58, &GLI_g_xFrameLengthScale);
    p_stPart->xAlpha = AGO_C_xInitialAlpha;
    if (ulType == AGO_C_ulTypeOpacityFromSpeed && p_xPos2 != NULL)
        R3_CopyWord(&p_stPart->xAlpha, &p_xPos2[0]);
    if ((ulType & AGO_C_ulFlagsFade7Mask) == AGO_C_ulFlagsFade7)
        p_stPart->xAlpha = 5.0f;

    ulPartType = AGO_M_ulType(ulType);
    if (ulPartType == 6) {
        /* décalage tiré dans le cube ±3,5 | EN: offset drawn in the ±3.5 cube */
        p_stPart->stPosition.xX = AGO_fn_xRandomIn(-3.5f, 7.0f);
        p_stPart->stPosition.xY = AGO_fn_xRandomIn(-3.5f, 7.0f);
        p_stPart->stPosition.xZ = AGO_fn_xRandomIn(-3.5f, 7.0f);
    }
    if (ulPartType == 7 || ulPartType == 11) {
        /* X et Z seulement | EN: X and Z only */
        if (ulLimited != 0) {
            p_stPart->stPosition.xX = AGO_fn_xRandomIn(-1.5f, 3.0f);
            p_stPart->stPosition.xZ = AGO_fn_xRandomIn(1.0f, 3.0f);
        } else {
            p_stPart->stPosition.xX = AGO_fn_xRandomIn(-0.5f, 1.0f);
            p_stPart->stPosition.xZ = AGO_fn_xRandomIn(1.0f, 1.0f);
        }
    }
    if (ulPartType == 8) {
        p_stPart->stPosition.xX = AGO_fn_xRandomScaled(0.00499999989f);
        p_stPart->stPosition.xY = AGO_fn_xRandomIn(-0.0500000007f, 0.100000001f);
        p_stPart->stPosition.xZ = AGO_fn_xRandomIn(5.0f, 1.0f);
        p_stPart->xAlpha = 200.0f;
    }
    if (ulPartType == 18) {
        /* un neuvième du trajet de la position initiale vers la « vitesse » (point d'arrivée)
         * EN: one ninth of the path from the initial position to the "velocity" (destination point) */
        p_stPart->xLifeParam = 0.0f;
        p_stPart->stPosition.xX = (p_stPart->stSpeed.xX - p_stPart->stInitialPosition.xX) / 9.0f;
        p_stPart->stPosition.xY = (p_stPart->stSpeed.xY - p_stPart->stInitialPosition.xY) / 9.0f;
        p_stPart->stPosition.xZ = (p_stPart->stSpeed.xZ - p_stPart->stInitialPosition.xZ) / 9.0f;
    }
    if (ulPartType == 12) {
        /* position initiale tirée sur le cercle de rayon xParam68 autour de p_xPos1, dans le plan normal à p_xPos2
         * EN: initial position drawn on the circle of radius xParam68 around p_xPos1, in the plane normal to p_xPos2 */
        MTH3D_tdstVector stOrtho1, stOrtho2;
        MTH_tdxReal xAngle, xSin, xCos;

        R3_CopyWord(&p_stPart->stPosition.xX, &p_xPos1[0]);
        R3_CopyWord(&p_stPart->stPosition.xY, &p_xPos1[1]);
        R3_CopyWord(&p_stPart->stPosition.xZ, &p_xPos1[2]);
        AGO_Define_OrthogonalVectors((MTH3D_tdstVector *)p_xPos2, &stOrtho1, &stOrtho2);
        xAngle = AGO_fn_xRandomScaled(7.0f);
        p_stPart->xParam58 = xAngle;
        p_stPart->xRotationSpeed = AGO_fn_xRandomIn(0.5f, 0.5f);
        xSin = xParam68 * (MTH_tdxReal)sin((double)xAngle);
        xCos = xParam68 * (MTH_tdxReal)cos((double)xAngle);
        p_stPart->stInitialPosition.xX = R3_FMA(stOrtho2.xX, xCos, R3_FMA(stOrtho1.xX, xSin, p_xPos1[0]));
        p_stPart->stInitialPosition.xY = R3_FMA(stOrtho2.xY, xCos, R3_FMA(stOrtho1.xY, xSin, p_xPos1[1]));
        p_stPart->stInitialPosition.xZ = R3_FMA(stOrtho2.xZ, xCos, R3_FMA(stOrtho1.xZ, xSin, p_xPos1[2]));
    }

    ulHigh = ulType & AGO_C_ulFlagsHighMask;
    if (ulHigh == AGO_C_ulFlagsOrthoFromSpeed) {
        AGO_Define_OrthogonalVectors(&p_stPart->stSpeed, &p_stPart->stPosition, &p_stPart->stParam3c);
    } else if (ulHigh == AGO_C_ulFlagsRotatedFrame) {
        MTH3D_tdstVector stOrtho1, stOrtho2;
        MTH_tdxReal xCos1, xSin1, xCos2, xSin2, xAngle2;

        AGO_Define_OrthogonalVectors(&p_stPart->stSpeed, &stOrtho1, &stOrtho2);
        xCos1 = (MTH_tdxReal)cos((double)xParam68);
        xSin1 = (MTH_tdxReal)sin((double)xParam68);
        xAngle2 = xParam68 + AGO_C_xQuarterTurn;
        xCos2 = (MTH_tdxReal)cos((double)xAngle2);
        xSin2 = (MTH_tdxReal)sin((double)xAngle2);
        p_stPart->stPosition.xX = R3_FMA(xCos1, stOrtho1.xX, xSin1 * stOrtho2.xX);
        p_stPart->stPosition.xY = R3_FMA(xCos1, stOrtho1.xY, xSin1 * stOrtho2.xY);
        p_stPart->stPosition.xZ = R3_FMA(xCos1, stOrtho1.xZ, xSin1 * stOrtho2.xZ);
        p_stPart->stParam3c.xX = R3_FMA(xCos2, stOrtho1.xX, xSin2 * stOrtho2.xX);
        p_stPart->stParam3c.xY = R3_FMA(xCos2, stOrtho1.xY, xSin2 * stOrtho2.xY);
        p_stPart->stParam3c.xZ = R3_FMA(xCos2, stOrtho1.xZ, xSin2 * stOrtho2.xZ);
        p_stPart->ulFlags = (p_stPart->ulFlags & ~AGO_C_ulFlagsHighMask) | AGO_C_ulFlagsOrthoFromSpeed;
    }
    return p_stPart;
}

/* 0x10800 : (int)xSize particules 0xc014 au-dessus de la position (Z ± UV1[1]), lancées vers le haut ; réglages
 * dans AGO_g_a2_xIconUV1/2 (valeurs par défaut posées sans UV personnalisées, matériau secondaire compris)
 * EN: (int)xSize 0xc014 particles above the position (Z ± UV1[1]), launched upward; settings
 * in AGO_g_a2_xIconUV1/2 (default values set without custom UVs, secondary material included) */
void CreateType25AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH_tdxReal *p_xSet1 = AGO_g_a2_xIconUV1;  /* largeur, écart vertical, vitesse horizontale (supposé)
                                                * EN: width, vertical spread, horizontal velocity (assumed) */
    MTH_tdxReal *p_xSet2 = AGO_g_a2_xIconUV2;  /* 255 / extinction, paramètre 0x70, paramètre 0x5c
                                                * EN: 255 / extinction, parameter 0x70, parameter 0x5c */
    MTH3D_tdstVector stPos, stSpeed;
    ubiU32 ulNb;

    if (AGO_g_bUseCustomIconUVs == 0) {
        p_xSet1[0] = 1.0f;
        p_xSet1[1] = 1.0f;
        p_xSet1[2] = 1.0f;
        p_xSet2[0] = 2.0f;
        p_xSet2[1] = 255.0f;
        p_xSet2[2] = 0.5f;
        AGO_g_p_vCustomIconMaterial = p_vMaterial;
        AGO_g_xCustomIconParam = 0.0f;
    }
    for (ulNb = AGO_fn_ulFloatToU32(xSize); ulNb != 0; ulNb--) {
        MTH_tdxReal xSize1;
        AGO_tdstPart *p_stPart;

        AGO_fn_vCopyVector(&stPos, p_stPos);
        stPos.xZ = R3_FMA(p_xSet1[1], AGO_fn_xRandomIn(-0.200000003f, 0.400000006f), stPos.xZ);
        stSpeed.xX = p_xSet1[2] * AGO_fn_xRandomScaled(0.300000012f);
        stSpeed.xY = p_xSet1[0] * AGO_fn_xRandomIn(16.0f, 4.0f);
        stSpeed.xZ = p_stVec->xY * AGO_fn_xRandomIn(0.400000006f, 0.200000018f);
        xSize1 = p_stVec->xX * AGO_fn_xRandomIn(0.400000006f, 0.200000018f);
        p_stPart = AGO_vCreatePart(0xc014, &stPos.xX, &stSpeed.xX, 0.5f, xSize1, p_stVec->xZ, p_vMaterial);
        if (p_stPart != NULL) {
            MTH_tdxReal xParam40;

            R3_CopyWord(&p_stPart->xParam5c, &p_xSet2[2]);
            R3_CopyWord(&p_stPart->xAlpha, &p_xSet2[1]);
            p_stPart->xFadeSpeed = 255.0f / p_xSet2[0];
            p_stPart->p_vMaterial4c = AGO_g_p_vCustomIconMaterial;
            p_stPart->xParam3c = stSpeed.xX;
            xParam40 = 40.0f + AGO_g_xCustomIconParam;
            p_stPart->xParam40 = xParam40;
            if (xParam40 < 0.0f)
                p_stPart->xParam40 = 0.0f;
        }
    }
}

/* 0x10af0 : (int)xSize particules 0xb718 autour de la position (± UV1[2] sur chaque axe), de vitesse p_stVec ;
 * taille UV1[0] ± UV1[1]
 * EN: (int)xSize 0xb718 particles around the position (± UV1[2] on each axis), with velocity p_stVec;
 * size UV1[0] ± UV1[1] */
void CreateType24AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH_tdxReal *p_xSet1 = AGO_g_a2_xIconUV1;
    MTH_tdxReal *p_xSet2 = AGO_g_a2_xIconUV2;
    MTH3D_tdstVector stPos, stSpeed;
    ubiU32 ulNb;

    if (AGO_g_bUseCustomIconUVs == 0) {
        p_xSet1[2] = 0.5f;
        p_xSet1[0] = 5.0f;
        p_xSet1[1] = 8.0f;
        p_xSet2[0] = 0.5f;
        p_xSet2[1] = 0.5f;
        p_xSet2[2] = 0.5f;
        AGO_g_xCustomIconParam = 1.0f;
    }
    R3_CopyWord(&GLI_g_xFrameLengthScale, &AGO_g_xCustomIconParam);
    for (ulNb = AGO_fn_ulFloatToU32(xSize); ulNb != 0; ulNb--) {
        MTH_tdxReal xSize0, xSize1;
        AGO_tdstPart *p_stPart;

        AGO_fn_vCopyVector(&stSpeed, p_stVec);
        xSize0 = p_xSet1[0] + AGO_fn_xRandomSpread(p_xSet1[1]);
        xSize1 = p_xSet2[0];
        stPos.xX = p_stPos->xX + AGO_fn_xRandomSpread(p_xSet1[2]);
        stPos.xY = p_stPos->xY + AGO_fn_xRandomSpread(p_xSet1[2]);
        stPos.xZ = p_stPos->xZ + AGO_fn_xRandomSpread(p_xSet1[2]);
        p_stPart = AGO_vCreatePart(0xb718, &stPos.xX, &stSpeed.xX, xSize0, xSize1, xSize1, p_vMaterial);
        if (p_stPart != NULL) {
            R3_CopyWord(&p_stPart->xParam5c, &p_xSet2[2]);
            R3_CopyWord(&p_stPart->xParam60, &p_xSet2[2]);
            R3_CopyWord(&p_stPart->xParam3c, &p_xSet2[1]);
        }
    }
}

/* 0x10d90 : (int)xSize particules 0x401c010 près de la position (± UV1[2] en X et Y), vitesse horizontale
 * ± UV1[0], verticale de UV1[1] à p_stVec->xZ ; tailles p_stVec->xX et ->xY
 * EN: (int)xSize 0x401c010 particles near the position (± UV1[2] in X and Y), horizontal velocity
 * ± UV1[0], vertical from UV1[1] to p_stVec->xZ; sizes p_stVec->xX and ->xY */
void CreateType22AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH_tdxReal *p_xSet1 = AGO_g_a2_xIconUV1;
    MTH_tdxReal *p_xSet2 = AGO_g_a2_xIconUV2;
    MTH3D_tdstVector stPos, stSpeed;
    ubiU32 ulNb;

    if (AGO_g_bUseCustomIconUVs == 0) {
        p_xSet1[0] = 6.0f;
        p_xSet1[1] = 1.0f;
        p_xSet1[2] = 0.200000003f;
        p_xSet2[0] = 100.0f;
        p_xSet2[1] = 255.0f;
    }
    for (ulNb = AGO_fn_ulFloatToU32(xSize); ulNb != 0; ulNb--) {
        MTH_tdxReal xMin;
        AGO_tdstPart *p_stPart;

        stSpeed.xX = AGO_fn_xRandomSpread(p_xSet1[0]);
        stSpeed.xY = AGO_fn_xRandomSpread(p_xSet1[0]);
        xMin = p_xSet1[1];
        stSpeed.xZ = AGO_fn_xRandomIn(xMin, p_stVec->xZ - xMin);
        stPos.xX = p_stPos->xX + AGO_fn_xRandomSpread(p_xSet1[2]);
        stPos.xY = p_stPos->xY + AGO_fn_xRandomSpread(p_xSet1[2]);
        R3_CopyWord(&stPos.xZ, &p_stPos->xZ);
        p_stPart = AGO_vCreatePart(0x401c010, &stPos.xX, &stSpeed.xX, p_stVec->xY, p_stVec->xX, p_stVec->xX,
                                   p_vMaterial);
        if (p_stPart != NULL) {
            R3_CopyWord(&p_stPart->xAlpha, &p_xSet2[1]);
            p_stPart->xFadeSpeed = 255.0f / p_xSet2[0];
        }
    }
}

/* 0x112e0 : (int)xSize particules 0xc703 réparties en travers de la direction horizontale de p_stVec (± UV1[0]),
 * montant à 2 × AGO_g_xCustomIconParam
 * EN: (int)xSize 0xc703 particles spread across the horizontal direction of p_stVec (± UV1[0]),
 * rising at 2 × AGO_g_xCustomIconParam */
void CreateType17AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH_tdxReal *p_xSet1 = AGO_g_a2_xIconUV1;
    MTH_tdxReal *p_xSet2 = AGO_g_a2_xIconUV2;
    MTH3D_tdstVector stPos, stSpeed;
    MTH_tdxReal xDirX, xDirY, xZ, xInvNorm;
    ubiU32 ulNb;

    if (AGO_g_bUseCustomIconUVs == 0) {
        p_xSet1[0] = 1.0f;
        p_xSet1[1] = 1.0f;
        p_xSet1[2] = 0.5f;
        p_xSet2[0] = 4.0f;
        p_xSet2[1] = 255.0f;
        p_xSet2[2] = 1.0f;
        AGO_g_xCustomIconParam = 0.0f;
    }
    stSpeed.xX = 0.0f;
    stSpeed.xY = 0.0f;
    stSpeed.xZ = 2.0f * AGO_g_xCustomIconParam;
    xDirX = p_stVec->xX;
    xDirY = p_stVec->xY;
    xZ = p_stVec->xZ;
    xInvNorm = 1.0f / (MTH_tdxReal)sqrt((double)(xZ * xZ + (xDirX * xDirX + xDirY * xDirY)));
    R3_CopyWord(&GLI_g_xFrameLengthScale, &p_xSet2[2]);
    xDirX = xDirX * xInvNorm;
    xDirY = xDirY * xInvNorm;
    for (ulNb = AGO_fn_ulFloatToU32(xSize); ulNb != 0; ulNb--) {
        MTH_tdxReal xT, xSize1;
        AGO_tdstPart *p_stPart;

        xT = AGO_fn_xRandomSpread(p_xSet1[0]);
        stPos.xX = -R3_FMS(xT, xDirY, p_stPos->xX);
        stPos.xY = R3_FMA(xT, xDirX, p_stPos->xY);
        R3_CopyWord(&stPos.xZ, &p_stPos->xZ);
        xSize1 = p_xSet1[1] + AGO_fn_xRandomSpread(p_xSet1[2]);
        p_stPart = AGO_vCreatePart(0xc703, &stPos.xX, &stSpeed.xX, 2.0f, xSize1, xSize1, p_vMaterial);
        if (p_stPart != NULL) {
            R3_CopyWord(&p_stPart->xParam5c, &AGO_g_xCustomIconParam);
            R3_CopyWord(&p_stPart->xParam60, &AGO_g_xCustomIconParam);
            p_stPart->xFadeSpeed = 255.0f / p_xSet2[0];
            R3_CopyWord(&p_stPart->xAlpha, &p_xSet2[1]);
        }
    }
}

/* 0x116a0 : (int)xSize particules 0xb018 tirées dans la boule de rayon UV1[2] autour de la position (tirage
 * répété tant qu'il en sort), de vitesse p_stVec ; la taille décroît avec la distance à la droite (position,
 * p_stVec)
 * EN: (int)xSize 0xb018 particles drawn in the ball of radius UV1[2] around the position (draw
 * repeated while it falls outside), with velocity p_stVec; size decreases with distance to the line (position,
 * p_stVec) */
void CreateType6AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH_tdxReal *p_xSet1 = AGO_g_a2_xIconUV1;  /* taille, taille secondaire, rayon | EN: size, secondary size, radius */
    MTH_tdxReal *p_xSet2 = AGO_g_a2_xIconUV2;  /* écart de taille, atténuation, paramètre 0x3c
                                                * EN: size spread, attenuation, parameter 0x3c */
    MTH3D_tdstVector stPos, stSpeed, stProj;
    MTH_tdxReal xT;
    ubiU32 ulNb;

    if (AGO_g_bUseCustomIconUVs == 0) {
        p_xSet1[0] = 5.0f;
        p_xSet1[1] = 0.150000006f;
        p_xSet1[2] = 0.75f;
        p_xSet2[0] = 0.0f;
        p_xSet2[1] = 5.0f;
        p_xSet2[2] = 1.0f;
    }
    for (ulNb = AGO_fn_ulFloatToU32(xSize); ulNb != 0; ulNb--) {
        MTH_tdxReal xSize0, xSize1, xDist, xRadius, xDX, xDY, xDZ;
        AGO_tdstPart *p_stPart;

        AGO_fn_vCopyVector(&stSpeed, p_stVec);
        xSize0 = p_xSet1[0] + AGO_fn_xRandomSpread(p_xSet2[0]);
        xSize1 = p_xSet1[1];
        do {
            stPos.xX = p_stPos->xX + AGO_fn_xRandomSpread(p_xSet1[2]);
            stPos.xY = p_stPos->xY + AGO_fn_xRandomSpread(p_xSet1[2]);
            stPos.xZ = p_stPos->xZ + AGO_fn_xRandomSpread(p_xSet1[2]);
            xDZ = stPos.xZ - p_stPos->xZ;
            xDY = stPos.xY - p_stPos->xY;
            xDX = stPos.xX - p_stPos->xX;
            xDist = (MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY)));
        } while (xDist > p_xSet1[2]);
        xDist = INT_fn_xDistancePointToLine(&stPos, p_stPos, p_stVec, &xT, &stProj);
        xRadius = p_xSet1[2];
        xSize0 = xSize0 * (1.0f / (1.0f + p_xSet2[1] * (xDist * xDist / (xRadius * xRadius))));
        p_stPart = AGO_vCreatePart(0xb018, &stPos.xX, &stSpeed.xX, xSize0, xSize1, xSize1, p_vMaterial);
        if (p_stPart != NULL)
            R3_CopyWord(&p_stPart->xParam3c, &p_xSet2[2]);
    }
}

/* 0x119a0 : (int)xSize particules 0x4100001 près de la position (± p_stVec->xY en X et Y), qui montent de 0 à
 * p_stVec->xZ ; avec un matériau secondaire (AGO_g_p_vCustomIconMaterial), une particule 0x100705 de plus,
 * immobile, au même endroit
 * EN: (int)xSize 0x4100001 particles near the position (± p_stVec->xY in X and Y), which rise from 0 to
 * p_stVec->xZ; with a secondary material (AGO_g_p_vCustomIconMaterial), one more 0x100705 particle,
 * motionless, at the same place */
void CreateType3AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH_tdxReal *p_xSet1 = AGO_g_a2_xIconUV1;  /* taille, écart de taille, écart de AGO_g_xStartFrameOffset
                                                * EN: size, size spread, spread of AGO_g_xStartFrameOffset */
    MTH_tdxReal *p_xSet2 = AGO_g_a2_xIconUV2;  /* GLI_g_xFrameLengthScale ± écart, échelle du halo
                                                * EN: GLI_g_xFrameLengthScale ± spread, halo scale */
    MTH3D_tdstVector stPos, stSpeed;
    ubiU32 ulNb;

    if (AGO_g_bUseCustomIconUVs == 0) {
        p_xSet1[0] = 0.300000012f;
        p_xSet1[1] = 0.150000006f;
        p_xSet1[2] = 50.0f;
        p_xSet2[0] = 0.5f;
        p_xSet2[1] = 0.200000003f;
        p_xSet2[2] = 0.5f;
        AGO_g_p_vCustomIconMaterial = NULL;
        AGO_g_xCustomIconParam = 3.0f;
    }
    for (ulNb = AGO_fn_ulFloatToU32(xSize); ulNb != 0; ulNb--) {
        MTH_tdxReal xSize1;

        AGO_fn_vCopyVector(&stPos, p_stPos);
        stPos.xX = stPos.xX + AGO_fn_xRandomSpread(p_stVec->xY);
        stSpeed.xX = 0.0f;
        stSpeed.xY = 0.0f;
        stPos.xY = stPos.xY + AGO_fn_xRandomSpread(p_stVec->xY);
        stSpeed.xZ = AGO_fn_xRandomScaled(p_stVec->xZ);
        xSize1 = p_xSet1[0] + AGO_fn_xRandomSpread(p_xSet1[1]);
        /* sic ? : hasard dans [-UV1[2], 0] seulement (l'amplitude n'est pas doublée, contrairement aux autres)
         * EN: sic?: random in [-UV1[2], 0] only (the amplitude is not doubled, unlike the others) */
        AGO_g_xStartFrameOffset = 60.0f * AGO_fn_xRandomIn(-p_xSet1[2], p_xSet1[2]);
        GLI_g_xFrameLengthScale = p_xSet2[0] + AGO_fn_xRandomSpread(p_xSet2[1]);
        AGO_vCreatePart(0x4100001, &stPos.xX, &stSpeed.xX, p_stVec->xX, xSize1, xSize1, p_vMaterial);
        if (AGO_g_p_vCustomIconMaterial != NULL) {
            void *p_vHaloMaterial = AGO_g_p_vCustomIconMaterial;
            AGO_tdstPart *p_stPart;

            xSize1 = xSize1 * p_xSet2[2];
            AGO_g_xStartFrameOffset = 0.0f;
            GLI_g_xFrameLengthScale = 1.0f;
            stSpeed.xX = 0.0f;
            stSpeed.xY = 0.0f;
            stSpeed.xZ = 0.0f;
            p_stPart = AGO_vCreatePart(0x100705, &stPos.xX, &stSpeed.xX, p_stVec->xX, xSize1, xSize1,
                                       p_vHaloMaterial);
            if (p_stPart != NULL) {
                MTH_tdxReal xValue = xSize1 * AGO_g_xCustomIconParam;

                p_stPart->xParam60 = xValue;
                p_stPart->xParam5c = xValue;
                p_stPart->xAlpha = 128.0f;
            }
        }
    }
}

/* 0x11d20 : toutes les 0,5 s, une particule 0x3014 en X, Y de la position, mais à un Z absolu tiré entre 0 et
 * 0,3 (sic : le Z de la position est remplacé, pas décalé)
 * EN: every 0.5 s, a 0x3014 particle at the position's X, Y, but at an absolute Z drawn between 0 and
 * 0.3 (sic: the position's Z is replaced, not offset) */
void CreateType1204AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    extern void *AGO_g_p_vCustomIconMaterial;
    MTH3D_tdstVector stPos, stSpeed;
    MTH_tdxReal xSize2;
    AGO_tdstPart *p_stPart;

    (void)p_stVec;
    (void)xSize;
    if (!AGO_fn_bTimeGate(&AGO_g_xNextType1204Time, AGO_fn_xUpdateCurrentTime(), 0.5f))
        return;
    AGO_fn_vCopyVector(&stPos, p_stPos);
    stPos.xZ = 0.300000012f * (MTH_tdxReal)rand() / AGO_C_xRandMax;
    stSpeed.xX = 0.300000012f * (MTH_tdxReal)rand() / AGO_C_xRandMax;
    stSpeed.xY = AGO_fn_xRandomIn(32.0f, 8.0f);
    stSpeed.xZ = AGO_fn_xRandomIn(0.5f, 0.100000024f);
    xSize2 = AGO_fn_xRandomIn(0.400000006f, 0.0999999940f);
    p_stPart = AGO_vCreatePart(0x3014, &stPos.xX, &stSpeed.xX, 0.5f, xSize2, 0.5f * xSize2, p_vMaterial);
    if (p_stPart != NULL) {
        p_stPart->xParam5c = 0.5f;
        p_stPart->p_vMaterial4c = AGO_g_p_vCustomIconMaterial;
        p_stPart->xParam3c = stSpeed.xX;
        p_stPart->xParam40 = 40.0f;
    }
}

/* 0x12800 : toutes les 0,05 s, une particule 0x87007 près de p_stPos + 5 × p_stVec (4 plus bas)
 * EN: every 0.05 s, a 0x87007 particle near p_stPos + 5 × p_stVec (4 lower) */
void CreateType83AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH3D_tdstVector stPos, stSpeed;
    MTH_tdxReal xSize2;

    if (!AGO_fn_bTimeGate(&AGO_g_xNextType83Time, AGO_fn_xUpdateCurrentTime(), 0.0500000007f))
        return;
    stPos.xX = R3_FMA(2.0f, AGO_fn_xRandomIn(-2.0f, 4.0f), R3_FMA(5.0f, p_stVec->xX, p_stPos->xX));
    {
        MTH_tdxReal xJitter = AGO_fn_xRandomIn(-2.0f, 4.0f);

        xSize2 = 0.200000003f * xSize;
        stPos.xY = R3_FMA(2.0f, xJitter, R3_FMA(5.0f, p_stVec->xY, p_stPos->xY));
    }
    stPos.xZ = R3_FMA(5.0f, p_stVec->xZ, p_stPos->xZ) - 4.0f;
    xSize2 = xSize2 + R3_FMS(0.25f, xSize, xSize2) * (MTH_tdxReal)rand() / AGO_C_xRandMax;
    stSpeed.xX = AGO_fn_xRandomIn(-0.200000003f, 0.400000006f);
    stSpeed.xY = AGO_fn_xRandomIn(-0.200000003f, 0.400000006f);
    stSpeed.xZ = AGO_fn_xRandomIn(2.5f, 2.0f);
    AGO_vCreatePart(0x87007, &stPos.xX, &stSpeed.xX, 0.5f, xSize2, xSize2, p_vMaterial);
}

/* 0x12bb0 : toutes les 0,05 s, une particule 0xa700b près de p_stPos + 8 × p_stVec (de -10 à -8 plus bas)
 * EN: every 0.05 s, a 0xa700b particle near p_stPos + 8 × p_stVec (from -10 to -8 lower) */
void CreateType67AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    extern MTH_tdxReal AGO_g_xNextType67Time;
    MTH3D_tdstVector stPos, stSpeed;
    MTH_tdxReal xSize2;

    if (!AGO_fn_bTimeGate(&AGO_g_xNextType67Time, AGO_fn_xUpdateCurrentTime(), 0.0500000007f))
        return;
    stPos.xX = R3_FMA(2.0f, AGO_fn_xRandomIn(-4.0f, 8.0f), R3_FMA(8.0f, p_stVec->xX, p_stPos->xX));
    stPos.xY = R3_FMA(2.0f, AGO_fn_xRandomIn(-4.0f, 8.0f), R3_FMA(8.0f, p_stVec->xY, p_stPos->xY));
    {
        MTH_tdxReal xRandom = (MTH_tdxReal)rand();

        xSize2 = 0.100000001f * xSize;
        stPos.xZ = R3_FMA(2.0f, -5.0f + xRandom / AGO_C_xRandMax, R3_FMA(8.0f, p_stVec->xZ, p_stPos->xZ));
    }
    xSize2 = xSize2 + R3_FMS(0.150000006f, xSize, xSize2) * (MTH_tdxReal)rand() / AGO_C_xRandMax;
    stSpeed.xX = AGO_fn_xRandomIn(-0.200000003f, 0.400000006f);
    stSpeed.xY = AGO_fn_xRandomIn(-0.200000003f, 0.400000006f);
    stSpeed.xZ = AGO_fn_xRandomIn(2.5f, 2.0f);
    AGO_vCreatePart(0xa700b, &stPos.xX, &stSpeed.xX, 0.5f, xSize2, xSize2, p_vMaterial);
}

/* 0x12fa0 : toutes les 0,05 s, une particule 0x8700b près de p_stPos + 8 × p_stVec (de -5 à -4 plus bas)
 * EN: every 0.05 s, a 0x8700b particle near p_stPos + 8 × p_stVec (from -5 to -4 lower) */
void CreateType28AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH3D_tdstVector stPos, stSpeed;
    MTH_tdxReal xSize2;

    if (!AGO_fn_bTimeGate(&AGO_g_xNextType28Time, AGO_fn_xUpdateCurrentTime(), 0.0500000007f))
        return;
    {
        MTH_tdxReal xJitter = AGO_fn_xRandomIn(-4.0f, 8.0f);

        stPos.xX = R3_FMA(8.0f, p_stVec->xX, p_stPos->xX) + xJitter;
        xJitter = AGO_fn_xRandomIn(-4.0f, 8.0f);
        stPos.xY = R3_FMA(8.0f, p_stVec->xY, p_stPos->xY) + xJitter;
    }
    {
        MTH_tdxReal xRandom = (MTH_tdxReal)rand();

        xSize2 = 0.200000003f * xSize;
        stPos.xZ = R3_FMA(8.0f, p_stVec->xZ, p_stPos->xZ) + (-5.0f + xRandom / AGO_C_xRandMax);
    }
    xSize2 = xSize2 + R3_FMS(0.25f, xSize, xSize2) * (MTH_tdxReal)rand() / AGO_C_xRandMax;
    stSpeed.xX = AGO_fn_xRandomIn(-0.200000003f, 0.400000006f);
    stSpeed.xY = AGO_fn_xRandomIn(-0.200000003f, 0.400000006f);
    stSpeed.xZ = AGO_fn_xRandomIn(2.5f, 2.0f);
    AGO_vCreatePart(0x8700b, &stPos.xX, &stSpeed.xX, 0.5f, xSize2, xSize2, p_vMaterial);
}

/* Une particule 0x1103 de CreateType5AGO : durée d'animation de 0,7 à 2, position et direction données
 * EN: A 0x1103 particle of CreateType5AGO: animation duration from 0.7 to 2, position and direction given */
static void AGO_fn_vType5Part(MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ, MTH_tdxReal xDX, MTH_tdxReal xDY,
                              MTH_tdxReal xDZ, MTH_tdxReal xSize, MTH_tdxReal xSize2, MTH_tdxReal xSize3,
                              void *p_vMaterial)
{
    MTH3D_tdstVector stPos, stDir;

    stPos.xX = xX;
    stPos.xY = xY;
    stPos.xZ = xZ;
    stDir.xX = xDX;
    stDir.xY = xDY;
    stDir.xZ = xDZ;
    AGO_vCreatePart(0x1103, &stPos.xX, &stDir.xX, xSize, xSize2, xSize3, p_vMaterial);
}

/* 0x14520 : quatre particules 0x1103 en gerbe autour de la position (relevée de 0,6 : p_stPos est modifié)
 * EN: four 0x1103 particles in a burst around the position (raised by 0.6: p_stPos is modified) */
void CreateType5AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    (void)p_stVec;
    p_stPos->xZ = p_stPos->xZ + 0.600000024f;
    GLI_g_xFrameLengthScale = AGO_fn_xRandomIn(0.699999988f, 1.29999995f);
    AGO_fn_vType5Part(p_stPos->xX, 0.5f + p_stPos->xY, 0.800000012f + p_stPos->xZ, 1.0f, 0.560000002f,
                      -0.529999971f, xSize, 0.800000012f, 0.800000012f, p_vMaterial);
    GLI_g_xFrameLengthScale = AGO_fn_xRandomIn(0.699999988f, 1.29999995f);
    AGO_fn_vType5Part(p_stPos->xX, p_stPos->xY - 0.5f, 1.5f + p_stPos->xZ, -0.5f, -0.980000019f, 0.230000004f,
                      xSize, 0.5f, 0.600000024f, p_vMaterial);
    GLI_g_xFrameLengthScale = AGO_fn_xRandomIn(0.699999988f, 1.29999995f);
    AGO_fn_vType5Part(p_stPos->xX, 0.5f + p_stPos->xY, p_stPos->xZ - 0.5f, 0.5f, 0.159999996f, 0.129999995f, xSize,
                      0.300000012f, 0.300000012f, p_vMaterial);
    GLI_g_xFrameLengthScale = AGO_fn_xRandomIn(0.699999988f, 1.29999995f);
    AGO_fn_vType5Part(p_stPos->xX, p_stPos->xY - 0.5f, p_stPos->xZ, 1.0f, -0.289999992f, -0.629999995f, xSize,
                      1.0f, 1.0f, p_vMaterial);
}

/* ==== Vague 7 (lot fx) ==================================================================================
 * EN: ==== Wave 7 (fx batch) ================================================================================== */

extern AGO_tdstFootStep AGO_g_a_stFootSteps[AGO_C_ulMaxFootSteps];

/* 0xaa70 : nouvelle trace de pas en p_xPosition, sur un sol de normale p_xNormal, dans la direction stDirection.
 * Tableau plein : la trace la plus effacée est remplacée (le compte n'est comparé qu'à 100 exactement).
 * Côté = normale ^ direction ; la normale rangée devient côté ^ direction, orientée du côté de la normale.
 * EN: new footprint at p_xPosition, on ground with normal p_xNormal, in direction stDirection.
 * Array full: the most faded print is replaced (the count is compared only to exactly 100).
 * Side = normal ^ direction; the stored normal becomes side ^ direction, oriented on the normal's side. */
void AGO_vCreateFootStep(float *p_xPosition, float *p_xNormal, MTH4D_tdstVector stDirection, void *p_vMaterial)
{
    AGO_tdstFootStep *p_stStep;
    MTH3D_tdstVector stAxis;
    MTH_tdxReal xDot;

    if (AGO_g_ulNbFootSteps == AGO_C_ulMaxFootSteps) {
        ubiU32 ulBest = 0, i;

        for (i = 1; i < AGO_g_ulNbFootSteps; i++)
            if (AGO_g_a_stFootSteps[i].xAlpha < AGO_g_a_stFootSteps[ulBest].xAlpha)
                ulBest = i;
        p_stStep = &AGO_g_a_stFootSteps[ulBest];
    } else {
        p_stStep = &AGO_g_a_stFootSteps[AGO_g_ulNbFootSteps];
        AGO_g_ulNbFootSteps = AGO_g_ulNbFootSteps + 1;
    }
    p_stStep->stPosition.xX = p_xPosition[0];
    p_stStep->stPosition.xY = p_xPosition[1];
    p_stStep->stPosition.xZ = p_xPosition[2];
    p_stStep->stPosition.xW = 1.0f;
    p_stStep->stNormal.xX = p_xNormal[0];
    p_stStep->stNormal.xY = p_xNormal[1];
    p_stStep->stNormal.xZ = p_xNormal[2];
    p_stStep->stNormal.xW = 0.0f;

    p_stStep->stSide.xX = R3_FMS(p_stStep->stNormal.xY, stDirection.xZ, p_stStep->stNormal.xZ * stDirection.xY);
    p_stStep->stSide.xY = R3_FMS(p_stStep->stNormal.xZ, stDirection.xX, p_stStep->stNormal.xX * stDirection.xZ);
    p_stStep->stSide.xZ = R3_FMS(p_stStep->stNormal.xX, stDirection.xY, p_stStep->stNormal.xY * stDirection.xX);
    p_stStep->stSide.xW = 1.0f;

    stAxis.xX = R3_FMS(p_stStep->stSide.xY, stDirection.xZ, p_stStep->stSide.xZ * stDirection.xY);
    stAxis.xY = R3_FMS(p_stStep->stSide.xZ, stDirection.xX, p_stStep->stSide.xX * stDirection.xZ);
    stAxis.xZ = R3_FMS(p_stStep->stSide.xX, stDirection.xY, p_stStep->stSide.xY * stDirection.xX);
    xDot = R3_FMA(stAxis.xZ, p_stStep->stNormal.xZ,
                  R3_FMA(stAxis.xX, p_stStep->stNormal.xX, stAxis.xY * p_stStep->stNormal.xY));
    if (xDot > 0.0f) {
        p_stStep->stNormal.xX = stAxis.xX;
        p_stStep->stNormal.xY = stAxis.xY;
        p_stStep->stNormal.xZ = stAxis.xZ;
    } else {
        p_stStep->stNormal.xX = -stAxis.xX;
        p_stStep->stNormal.xY = -stAxis.xY;
        p_stStep->stNormal.xZ = -stAxis.xZ;
    }
    p_stStep->xAlpha = 1.0f;
    p_stStep->p_vMaterial = p_vMaterial;
}

extern ubiU32 AGO_g_ulUnknown28c98;
extern ubiU8 GLI_g_bWorldSpriteFlag;
extern ubiU32 HIE_g_ulFakeInstanceCondition;
extern ubiS8 LUM_g_a_cLightActive[];
extern MTH4D_tdstVector LUM_g_a_stLightPositions[];   /* LUM_tdstLightPosition (16 octets : position)
                                                       * EN: LUM_tdstLightPosition (16 bytes: position) */
extern ubiS32 AGO_g_lIconTextureState;

void GLI_vRemoveLights(void);
ubiU8 EngineIsFrozen(void);
float GLI_vGetGlobalAlpha(void);
void GLI_vEndWorldSprites(void);
/* laisse dans r3 un octet (résultat du tracé) que AGO_vDisplayPart teste : déclaré avec un résultat entier
 * EN: leaves a byte in r3 (result of the draw) that AGO_vDisplayPart tests: declared with an integer result */
ubiU8 GLI_vDrawWorldOrthoPlanarSprite(float *p_fPoint, void *p_vMaterial, float fSizeX, float fSizeY,
                                       GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulParam,
                                       MTH3D_tdstVector *p_stAxis1, MTH3D_tdstVector *p_stAxis2);
void GLI_v_DisplayTobies(GLD_tdstViewportAttributes *p_stVpt);
void AGO2_vDisplayAllParts(GLD_tdstViewportAttributes *p_stVpt);
void AGO3_vDisplayAll(GLD_tdstViewportAttributes *p_stVpt);
void AGO_vDisplayTriangles(GLD_tdstViewportAttributes *p_stVpt);
void AGO_vDisplayPart(ubiU32 ulIndex, GLD_tdstViewportAttributes *p_stVpt);

#define AGO_C_xFootStepSize 0.75f
#define AGO_C_xLightSpriteSize 1.0f
#define AGO_C_xMaxAlpha 255.0f
#define AGO_C_ulNoGroup 0xffffffffu

/* ---- affichage d'une particule (vague 11) ---- | EN: ---- display of a particle (wave 11) ---- */

extern ubiU8 SCT_g_bOnlySpecialCharacters;
extern ubiU32 AGO_g_bOddFrame;
extern MTH3D_tdstVector AGO_g_stMainCharPosition2;
extern MTH3D_tdstVector AGO_g_stWind;
extern ubiU8 GLI_g_bDrawingWorldSprite;

/* Les tracés suivants laissent dans r3 un octet que l'original teste (non nul : la particule meurt) : ils sont
 * déclarés avec un résultat entier (voir GLI_vDrawWorldSprite dans ago.h)
 * EN: The following draws leave in r3 a byte that the original tests (non-zero: the particle dies): they are
 * declared with an integer result (see GLI_vDrawWorldSprite in ago.h) */
ubiU8 GLI_vDrawWorldSpriteWithUVAnimation(void *p_vMaterial, MTH3D_tdstVector *p_stPoint, float fSizeX,
                                           float fSizeY, float xStartTime);
ubiU8 GLI_vDrawWorldPlanarSprite(float *p_fPoint, void *p_vMaterial, float fSizeX, float fSizeY,
                                  GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulParam);
void GLI_vDisplayFrame(float *a2_fTopLeft, float *a2_fBottomRight, float fAlpha, GLD_tdstViewportAttributes *p_stVpt);
void GLI_vDrawWorldQuad(GLD_tdstViewportAttributes *p_stVpt, float *p_fA, float *p_fB, float *p_fC, float *p_fD,
                        void *p_vMaterial);
void GLI_vDrawWorldSemiLookatSprite(float *p_fStart, float *p_fEnd, void *p_vMaterial, float fSize,
                                    GLD_tdstViewportAttributes *p_stVpt, float fParam, ubiS32 lParam, float fStartSize,
                                    float fEndSize);

/* Types (octet bas de ulFlags) traités à part par AGO_vDisplayPart
 * EN: Types (low byte of ulFlags) handled separately by AGO_vDisplayPart */
#define AGO_C_ulTypeWobbleXZ1 7               /* oscillation (stPosition : amplitude, -, pulsation)
                                               * EN: oscillation (stPosition: amplitude, -, angular frequency) */
#define AGO_C_ulTypeWobbleXZ2 11
#define AGO_C_ulTypeWobble3D 8                /* oscillation sur trois axes (stPosition, phase dans stSpeed.xZ)
                                               * EN: oscillation on three axes (stPosition, phase in stSpeed.xZ) */
#define AGO_C_ulTypeFrame 17                  /* cadre 2D, affiché une fois (sauf fausses instances)
                                               * EN: 2D frame, displayed once (except fake instances) */
#define AGO_C_ulTypeTrail 32                  /* traînée de 10 sprites entre la position et stSpeed
                                               * EN: trail of 10 sprites between the position and stSpeed */
#define AGO_C_ulTypeChain 25                  /* chaîne de 5 sprites « semi-lookat » entre la position et stSpeed
                                               * EN: chain of 5 "semi-lookat" sprites between the position and
                                               * stSpeed */
#define AGO_C_ulTypeSpiral 20                 /* ruban en spirale autour du perso principal (supposé)
                                               * EN: spiral ribbon around the main character (assumed) */
#define AGO_C_ulTypeSpiralCurrent 22          /* ruban en spirale qui dérive (vent : AGO_g_stWind)
                                               * EN: drifting spiral ribbon (wind: AGO_g_stWind) */
#define AGO_C_ulTypeRibbon 23                 /* quadrilatère orienté par stSpeed
                                               * EN: quadrilateral oriented by stSpeed */
#define AGO_C_ulTypeAlphaFromSpeed 33         /* opacité = 255 × stSpeed.xX | EN: opacity = 255 × stSpeed.xX */
#define AGO_C_ulTypeNoAnimScale 12            /* GLI_g_xFrameLengthScale = 1 */

/* Quartet haut de ulFlags (mode de tracé) | EN: High nibble of ulFlags (draw mode) */
#define AGO_C_ulDrawOrthoFromSpeed 0x30000000u   /* sprite plan, orienté par la vitesse horizontale
                                                  * EN: planar sprite, oriented by the horizontal velocity */
#define AGO_C_ulDrawSegmentWide 0x40000000u      /* sprite plan sur le segment stPosition → position
                                                  * EN: planar sprite on the segment stPosition → position */
#define AGO_C_ulDrawSegmentCross 0x50000000u     /* idem, deux plans croisés | EN: same, two crossed planes */
#define AGO_C_ulDrawSegmentFlat 0x60000000u      /* idem, segment horizontal | EN: same, horizontal segment */
#define AGO_C_ulDrawSemiLookat 0x70000000u
#define AGO_C_ulDrawUVAnimation 0x80000000u
#define AGO_C_ulDrawPlanar 0x10000000u
#define AGO_C_ulFlagNoDrawingSprite 0x04000000u  /* GLI_g_bDrawingWorldSprite = 0 pendant le tracé
                                                  * EN: GLI_g_bDrawingWorldSprite = 0 during the draw */
#define AGO_C_ulFlagLiftBySize 0x08000000u       /* sprite relevé de xSize2 le temps du tracé
                                                  * EN: sprite raised by xSize2 for the duration of the draw */
#define AGO_C_xMaxAlpha 255.0f
#define AGO_C_xMinOrthoSpeed 0.00999999978f
#define AGO_C_xMinSegmentLength2 0.0500000007f

/* Vecteur des huit premiers réels d'une suite de copies de pile (pour les quadrilatères)
 * EN: Vector of the first eight floats of a series of stack copies (for the quadrilaterals) */
static void AGO_fn_vSet(MTH3D_tdstVector *p_stV, MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ)
{
    p_stV->xX = xX;
    p_stV->xY = xY;
    p_stV->xZ = xZ;
}

/* Type 32 : 10 sprites plans le long de stSpeed - position (pas = 1/10), décalés d'une phase qui avance de 50 par
 * seconde ; opacité de 0 à 120 puis de 150 à 30 ; taille de xSize1 à 1,8 × xSize1 puis de 2 × xSize1 à 1,2 × xSize1
 * EN: Type 32: 10 planar sprites along stSpeed - position (step = 1/10), shifted by a phase that advances by 50 per
 * second; opacity from 0 to 120 then from 150 to 30; size from xSize1 to 1.8 × xSize1 then from 2 × xSize1 to
 * 1.2 × xSize1 */
static void AGO_fn_vDisplayTrail(AGO_tdstPart *p_stPart, GLD_tdstViewportAttributes *p_stVpt)
{
    MTH3D_tdstVector stDir, stOrtho1, stOrtho2, stPos, stDraw;
    MTH_tdxReal xDX, xDY, xDZ, xInv, xTime, xFrac;
    ubiS32 i;

    xDX = p_stPart->stSpeed.xX - p_stPart->stInitialPosition.xX;
    xDY = p_stPart->stSpeed.xY - p_stPart->stInitialPosition.xY;
    xDZ = p_stPart->stSpeed.xZ - p_stPart->stInitialPosition.xZ;
    xInv = 1.0f / (MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY)));
    AGO_fn_vSet(&stDir, xInv * xDX, xInv * xDY, xInv * xDZ);
    AGO_Define_OrthogonalVectors(&stDir, &stOrtho1, &stOrtho2);
    xTime = 50.0f * GLI_g_xCurrentTime;
    xDX = xDX * 0.100000001f;
    xDY = xDY * 0.100000001f;
    xDZ = xDZ * 0.100000001f;
    AGO_fn_vCopyVector(&stPos, &p_stPart->stInitialPosition);
    xFrac = xTime - (MTH_tdxReal)AGO_fn_ulFloatToU32(xTime);
    stPos.xX = R3_FMA(xDX, xFrac, stPos.xX);
    stPos.xY = R3_FMA(xDY, xFrac, stPos.xY);
    stPos.xZ = R3_FMA(xDZ, xFrac, stPos.xZ);
    (void)rand();                             /* tirage sans effet (sic) | EN: draw with no effect (sic) */
    for (i = 0; i < 10; i++) {
        MTH_tdxReal xSize = p_stPart->xSize1, xAlpha;

        stDraw.xX = stPos.xX + xDX;
        stDraw.xY = stPos.xY + xDY;
        stDraw.xZ = stPos.xZ + xDZ;
        stPos = stDraw;
        if (i < 5) {
            MTH_tdxReal xI = (MTH_tdxReal)i;

            xAlpha = 150.0f * xI / 5.0f;
            xSize = xSize + xSize * xI / 5.0f;
        } else {
            MTH_tdxReal xI = (MTH_tdxReal)(i - 5);

            xAlpha = 150.0f - 150.0f * xI / 5.0f;
            xSize = R3_FMS(2.0f, xSize, xSize * xI / 5.0f);
        }
        GLI_vSetGlobalAlpha(xAlpha);
        GLI_vDrawWorldOrthoPlanarSprite(&stDraw.xX, p_stPart->p_stMaterial, xSize, xSize, p_stVpt,
                                        p_stPart->ulStartFrame, &stOrtho1, &stOrtho2);
    }
}

/* Type 25 : chaîne de 5 sprites « semi-lookat » le long de stSpeed - position, maillons décalés au hasard (± 1/5 de
 * la longueur) sauf le dernier ; épaisseur tirée entre 20 et 200, nulle aux deux bouts
 * EN: Type 25: chain of 5 "semi-lookat" sprites along stSpeed - position, links offset at random (± 1/5 of
 * the length) except the last; thickness drawn between 20 and 200, zero at both ends */
static void AGO_fn_vDisplayChain(AGO_tdstPart *p_stPart, GLD_tdstViewportAttributes *p_stVpt)
{
    MTH3D_tdstVector stDir, stOrtho1, stOrtho2, stPrev, stNext, stLink;
    MTH_tdxReal xDX, xDY, xDZ, xInv, xSpread, xSpread2, xMinusSpread, xWidth;
    ubiS32 i;

    xDX = p_stPart->stSpeed.xX - p_stPart->stInitialPosition.xX;
    xDY = p_stPart->stSpeed.xY - p_stPart->stInitialPosition.xY;
    xDZ = p_stPart->stSpeed.xZ - p_stPart->stInitialPosition.xZ;
    xInv = 1.0f / (MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY)));
    AGO_fn_vSet(&stDir, xInv * xDX, xInv * xDY, xInv * xDZ);
    AGO_Define_OrthogonalVectors(&stDir, &stOrtho1, &stOrtho2);
    xDX = xDX * 0.200000003f;
    xDY = xDY * 0.200000003f;
    xDZ = xDZ * 0.200000003f;
    AGO_fn_vCopyVector(&stPrev, &p_stPart->stInitialPosition);
    xSpread = 0.200000003f * (MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY)));
    AGO_fn_vCopyVector(&stLink, &p_stPart->stInitialPosition);
    xSpread2 = xSpread + xSpread;
    xMinusSpread = -xSpread;
    xWidth = AGO_fn_xRandomIn(20.0f, 180.0f);
    for (i = 0; i < 5; i++) {
        MTH_tdxReal xA, xB, xEndWidth;

        stNext.xX = stLink.xX + xDX;
        stNext.xY = stLink.xY + xDY;
        stNext.xZ = stLink.xZ + xDZ;
        stLink = stNext;
        if (i == 4) {
            xA = 0.0f;
            xB = 0.0f;
            xEndWidth = 0.0f;
        } else {
            xA = AGO_fn_xRandomIn(xMinusSpread, xSpread2);
            xB = AGO_fn_xRandomIn(xMinusSpread, xSpread2);
            xEndWidth = xWidth;
        }
        stNext.xX = stNext.xX + R3_FMA(xA, stOrtho1.xX, xB * stOrtho2.xX);
        stNext.xY = stNext.xY + R3_FMA(xA, stOrtho1.xY, xB * stOrtho2.xY);
        stNext.xZ = stNext.xZ + R3_FMA(xA, stOrtho1.xZ, xB * stOrtho2.xZ);
        GLI_vDrawWorldSemiLookatSprite(&stPrev.xX, &stNext.xX, p_stPart->p_stMaterial, p_stPart->xSize1, p_stVpt,
                                       (MTH_tdxReal)p_stPart->ulStartFrame, 0, i == 0 ? 0.0f : xWidth, xEndWidth);
        stPrev = stNext;
    }
}

/* Types à quartet 0x4, 0x5, 0x6 : sprite(s) plan(s) au milieu du segment stPosition → position, de longueur
 * xSize1 = moitié du segment (rangée dans la particule) ; rien si le segment est presque vertical
 * EN: Types with nibble 0x4, 0x5, 0x6: planar sprite(s) in the middle of the segment stPosition → position, of
 * length
 * xSize1 = half the segment (stored in the particle); nothing if the segment is nearly vertical */
static void AGO_fn_vDisplaySegment(AGO_tdstPart *p_stPart, GLD_tdstViewportAttributes *p_stVpt)
{
    MTH3D_tdstVector stDir, stSide, stCross, stMiddle;
    MTH_tdxReal xHoriz2, xFull2, xInvHoriz, xInvFull;
    MTH_tdxReal xWidth = 0.0f;
    ubiU32 ulHigh;

    stDir.xX = p_stPart->stInitialPosition.xX - p_stPart->stPosition.xX;
    stDir.xY = p_stPart->stInitialPosition.xY - p_stPart->stPosition.xY;
    stDir.xZ = p_stPart->stInitialPosition.xZ - p_stPart->stPosition.xZ;
    if ((p_stPart->ulFlags & AGO_C_ulFlagsHighMask) == AGO_C_ulDrawSegmentFlat)
        stDir.xZ = 0.0f;
    stMiddle.xX = R3_FMA(0.5f, stDir.xX, p_stPart->stPosition.xX);
    stMiddle.xY = R3_FMA(0.5f, stDir.xY, p_stPart->stPosition.xY);
    stMiddle.xZ = R3_FMA(0.5f, stDir.xZ, p_stPart->stPosition.xZ);
    /* côté : (-dy, dx, 0) pour le segment horizontal, mais (-dy, dz, 0) sinon (sic ? pas perpendiculaire en
     * général ; (-dy, dx, 0) était sans doute voulu)
     * EN: side: (-dy, dx, 0) for the horizontal segment, but (-dy, dz, 0) otherwise (sic? not perpendicular in
     * general; (-dy, dx, 0) was probably intended) */
    stSide.xX = -stDir.xY;
    stSide.xY = stDir.xZ;
    stSide.xZ = 0.0f;
    if ((p_stPart->ulFlags & AGO_C_ulFlagsHighMask) == AGO_C_ulDrawSegmentFlat)
        stSide.xY = stDir.xX;
    xHoriz2 = R3_FMA(stDir.xX, stDir.xX, stDir.xY * stDir.xY);
    if (xHoriz2 < AGO_C_xMinSegmentLength2)
        return;
    xFull2 = R3_FMA(stDir.xZ, stDir.xZ, xHoriz2);
    p_stPart->xSize1 = 0.5f * (MTH_tdxReal)sqrt((double)xFull2);
    xInvHoriz = 1.0f / (MTH_tdxReal)sqrt((double)xHoriz2);
    xInvFull = 1.0f / (MTH_tdxReal)sqrt((double)xFull2);
    stSide.xX = stSide.xX * xInvHoriz;
    stSide.xY = stSide.xY * xInvHoriz;
    stDir.xX = stDir.xX * xInvFull;
    stDir.xY = stDir.xY * xInvFull;
    stDir.xZ = stDir.xZ * xInvFull;
    ulHigh = p_stPart->ulFlags & AGO_C_ulFlagsHighMask;
    if (ulHigh == AGO_C_ulDrawSegmentFlat) {
        if (SCT_g_bOnlySpecialCharacters == 0)
            GLI_vDrawWorldOrthoPlanarSprite(&stMiddle.xX, p_stPart->p_stMaterial, 0.400000006f, p_stPart->xSize1,
                                            p_stVpt, p_stPart->ulStartFrame, &stSide, &stDir);
        return;
    }
    if (ulHigh == AGO_C_ulDrawSegmentCross) {
        xWidth = 0.300000012f;
        GLI_vDrawWorldOrthoPlanarSprite(&stMiddle.xX, p_stPart->p_stMaterial, xWidth, p_stPart->xSize1, p_stVpt,
                                        p_stPart->ulStartFrame, &stSide, &stDir);
    } else {
        xWidth = 0.100000001f;
        if (AGO_g_bOddFrame != 0) {
            GLI_vDrawWorldOrthoPlanarSprite(&stMiddle.xX, p_stPart->p_stMaterial, xWidth, p_stPart->xSize1, p_stVpt,
                                            p_stPart->ulStartFrame, &stSide, &stDir);
            return;
        }
    }
    /* second plan : direction ^ côté | EN: second plane: direction ^ side */
    stCross.xX = R3_FMS(stDir.xY, stSide.xZ, stDir.xZ * stSide.xY);
    stCross.xY = R3_FMS(stDir.xZ, stSide.xX, stDir.xX * stSide.xZ);
    stCross.xZ = R3_FMS(stDir.xX, stSide.xY, stDir.xY * stSide.xX);
    GLI_vDrawWorldOrthoPlanarSprite(&stMiddle.xX, p_stPart->p_stMaterial, xWidth, p_stPart->xSize1, p_stVpt,
                                    p_stPart->ulStartFrame, &stCross, &stDir);
}

/* Types 20 et 22 : ruban en spirale descendante, quadrilatères de hauteur xSize2 tracés tant que l'angle (parti de
 * stSpeed.xX, pas de 2π/10 ou 2π/12) n'est pas descendu sous xParam3c, xParam40 au plus ; opacité de xAlpha vers 0
 * en xParam40 pas. Type 20 : autour du perso principal (copie de sa position, Z relevé de stInitialPosition.xZ),
 * rayon xSize1 ; type 22 : autour de stInitialPosition (relue à chaque pas), le rayon croît de 0,2 par pas.
 * EN: Types 20 and 22: descending spiral ribbon, quadrilaterals of height xSize2 drawn as long as the angle
 * (starting
 * from stSpeed.xX, step of 2π/10 or 2π/12) has not gone below xParam3c, xParam40 at most; opacity from xAlpha
 * to 0 in xParam40 steps. Type 20: around the main character (copy of its position, Z raised by
 * stInitialPosition.xZ), radius xSize1; type 22: around stInitialPosition (reread at each step), the radius grows
 * by 0.2 per step. */
static void AGO_fn_vDisplaySpiral(AGO_tdstPart *p_stPart, GLD_tdstViewportAttributes *p_stVpt, ACP_tdxBool bType22)
{
    MTH3D_tdstVector stMainChar, stA, stB, stC, stD;
    const MTH3D_tdstVector *p_stCenter;
    MTH_tdxReal xAngleStep, xAngle, xRadius, xHeight, xAlpha, xAlphaStep, xZ, xZStep;
    ubiS32 lNb;

    xAngle = p_stPart->stSpeed.xX;
    xAlpha = p_stPart->xAlpha;
    xHeight = p_stPart->xSize2;
    xRadius = p_stPart->xSize1;
    if (bType22) {
        xAngleStep = 0.523598731f;
        xZStep = p_stPart->stSpeed.xZ / 12.0f;
        p_stCenter = &p_stPart->stInitialPosition;
        xZ = p_stPart->stInitialPosition.xZ;
    } else {
        xAngleStep = 0.628318489f;
        xZStep = p_stPart->stSpeed.xZ / 10.0f;
        stMainChar = AGO_g_stMainCharPosition2;
        stMainChar.xZ = stMainChar.xZ + p_stPart->stInitialPosition.xZ;
        p_stCenter = &stMainChar;
        xZ = stMainChar.xZ;
    }
    xAlphaStep = xAlpha / p_stPart->xParam40;
    xZ = R3_FMA(xZStep, xAngle / xAngleStep, xZ);
    stA.xX = R3_FMA(xRadius, (MTH_tdxReal)sin((double)xAngle), p_stCenter->xX);
    lNb = R3_FloatToS32(p_stPart->xParam40);
    stA.xZ = xZ;
    stA.xY = R3_FMA(xRadius, (MTH_tdxReal)cos((double)xAngle), p_stCenter->xY);
    while (!(xAngle - xAngleStep < p_stPart->xParam3c) && lNb != 0) {
        xZ = xZ - xZStep;
        xAngle = xAngle - xAngleStep;
        stB = stA;
        stA.xX = R3_FMA(xRadius, (MTH_tdxReal)sin((double)xAngle), p_stCenter->xX);
        stA.xY = R3_FMA(xRadius, (MTH_tdxReal)cos((double)xAngle), p_stCenter->xY);
        if (bType22)
            xRadius = xRadius + 0.200000003f;
        stA.xZ = xZ;
        AGO_fn_vSet(&stC, stB.xX, stB.xY, stB.xZ - xHeight);
        AGO_fn_vSet(&stD, stA.xX, stA.xY, xZ - xHeight);
        GLI_vSetGlobalAlpha(xAlpha);
        xAlpha = xAlpha - xAlphaStep;
        GLI_vDrawWorldQuad(p_stVpt, &stA.xX, &stB.xX, &stC.xX, &stD.xX, p_stPart->p_stMaterial);
        lNb--;
    }
}

/* 0x15790 : affiche la particule ulIndex selon son type et son mode de tracé (quartet haut). Les types 7, 11 et 8
 * oscillent : le décalage est ajouté à stInitialPosition le temps du tracé puis retiré (sic : pas retiré quand la
 * particule n'a pas de matériau). La particule est marquée morte quand le tracé le demande.
 * EN: displays particle ulIndex according to its type and draw mode (high nibble). Types 7, 11 and 8
 * oscillate: the offset is added to stInitialPosition for the duration of the draw then removed (sic: not removed
 * when the particle has no material). The particle is marked dead when the draw asks for it. */
void AGO_vDisplayPart(ubiU32 ulIndex, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO_tdstPart *p_stPart = &AGO_g_a_stParts[ulIndex];
    MTH_tdxReal xOffX = 0.0f, xOffY = 0.0f, xOffZ = 0.0f;
    ubiU32 ulFlags, ulType, ulHigh;
    void *p_vMaterial;

    ulType = AGO_M_ulType(p_stPart->ulFlags);
    if (ulType == AGO_C_ulTypeWobbleXZ1 || ulType == AGO_C_ulTypeWobbleXZ2) {
        MTH_tdxReal xPhase = p_stPart->stPosition.xZ * (GLI_g_xCurrentTime - p_stPart->xBirthTime);

        xOffX = p_stPart->stPosition.xX * (MTH_tdxReal)sin((double)xPhase);
        xOffY = p_stPart->stPosition.xX * (MTH_tdxReal)cos((double)xPhase);
        p_stPart->stInitialPosition.xX = p_stPart->stInitialPosition.xX + xOffX;
        p_stPart->stInitialPosition.xY = p_stPart->stInitialPosition.xY + xOffY;
        p_stPart->stInitialPosition.xZ = p_stPart->stInitialPosition.xZ + (xOffX + xOffY);
    } else if (ulType == AGO_C_ulTypeWobble3D) {
        MTH_tdxReal xPhase = R3_FMA(p_stPart->stPosition.xZ, GLI_g_xCurrentTime - p_stPart->xBirthTime,
                                    p_stPart->stSpeed.xZ);

        xOffX = p_stPart->stPosition.xX * (MTH_tdxReal)sin((double)xPhase);
        xOffY = p_stPart->stPosition.xX * (MTH_tdxReal)cos((double)xPhase);
        xOffX = R3_FMA(p_stPart->stPosition.xY, (MTH_tdxReal)cos((double)xPhase), xOffX);
        xOffZ = p_stPart->stPosition.xY * (MTH_tdxReal)sin((double)xPhase);
        p_stPart->stInitialPosition.xX = p_stPart->stInitialPosition.xX + xOffX;
        p_stPart->stInitialPosition.xY = p_stPart->stInitialPosition.xY + xOffY;
        p_stPart->stInitialPosition.xZ = p_stPart->stInitialPosition.xZ + xOffZ;
    } else if (ulType == AGO_C_ulTypeAlphaFromSpeed) {
        p_stPart->xAlpha = AGO_C_xMaxAlpha * p_stPart->stSpeed.xX;
    }

    ulFlags = p_stPart->ulFlags;
    GLI_g_bDrawingWorldSprite = (ulFlags & AGO_C_ulFlagNoDrawingSprite) == 0;
    GLI_g_xFrameLengthScale = AGO_M_ulType(ulFlags) == AGO_C_ulTypeNoAnimScale ? 1.0f : p_stPart->xParam58;
    GLI_vSetGlobalAlpha(p_stPart->xAlpha < AGO_C_xMaxAlpha ? p_stPart->xAlpha : AGO_C_xMaxAlpha);
    p_vMaterial = p_stPart->p_stMaterial;
    if (p_vMaterial == NULL)
        return;

    ulFlags = p_stPart->ulFlags;
    if (!(ulFlags & AGO_C_ulFlagDead)) {
        ulType = AGO_M_ulType(ulFlags);
        ulHigh = ulFlags & AGO_C_ulFlagsHighMask;
        if (ulType == AGO_C_ulTypeFrame) {
            GLI_vDisplayFrame(&p_stPart->stInitialPosition.xX, &p_stPart->stSpeed.xX, p_stPart->xAlpha, p_stVpt);
            if (HIE_g_ulFakeInstanceCondition == 0)
                p_stPart->ulFlags |= AGO_C_ulFlagDead;
        } else if (ulHigh == AGO_C_ulDrawOrthoFromSpeed) {
            /* plan vertical face à la vitesse horizontale ; trop lente : la particule meurt
             * EN: vertical plane facing the horizontal velocity; too slow: the particle dies */
            MTH3D_tdstVector stAxis1, stAxis2;
            MTH_tdxReal xLength, xInv;

            AGO_fn_vSet(&stAxis2, -p_stPart->stSpeed.xX, -p_stPart->stSpeed.xY, 0.0f);
            xLength = (MTH_tdxReal)sqrt((double)R3_FMA(stAxis2.xX, stAxis2.xX, stAxis2.xY * stAxis2.xY));
            if (xLength < AGO_C_xMinOrthoSpeed) {
                p_stPart->ulFlags |= AGO_C_ulFlagDead;
            } else {
                xInv = 1.0f / xLength;
                stAxis1.xZ = 0.0f;
                stAxis1.xY = p_stPart->stSpeed.xX * xInv;
                stAxis2.xX = stAxis2.xX * xInv;
                stAxis1.xX = -p_stPart->stSpeed.xY * xInv;
                stAxis2.xY = stAxis2.xY * xInv;
                if (GLI_vDrawWorldOrthoPlanarSprite(&p_stPart->stInitialPosition.xX, p_stPart->p_stMaterial,
                                                    p_stPart->xSize1, p_stPart->xSize2, p_stVpt,
                                                    p_stPart->ulStartFrame, &stAxis1, &stAxis2)
                    != 0)
                    p_stPart->ulFlags |= AGO_C_ulFlagDead;
            }
        } else if (ulHigh == AGO_C_ulDrawSemiLookat) {
            GLI_vDrawWorldSemiLookatSprite(&p_stPart->stInitialPosition.xX, &p_stPart->stSpeed.xX, p_vMaterial,
                                           p_stPart->xSize1, p_stVpt, (MTH_tdxReal)p_stPart->ulStartFrame, 1, 0.0f,
                                           0.0f);
        } else if (ulHigh == AGO_C_ulDrawUVAnimation) {
            if (GLI_vDrawWorldSpriteWithUVAnimation(p_vMaterial, &p_stPart->stInitialPosition, p_stPart->xSize1,
                                                    p_stPart->xSize2, (MTH_tdxReal)p_stPart->ulStartFrame)
                != 0)
                p_stPart->ulFlags |= AGO_C_ulFlagDead;
        } else if (ulType == AGO_C_ulTypeTrail) {
            AGO_fn_vDisplayTrail(p_stPart, p_stVpt);
        } else if (ulType == AGO_C_ulTypeChain) {
            AGO_fn_vDisplayChain(p_stPart, p_stVpt);
        } else if (ulHigh == AGO_C_ulDrawSegmentWide || ulHigh == AGO_C_ulDrawSegmentCross
                   || ulHigh == AGO_C_ulDrawSegmentFlat) {
            AGO_fn_vDisplaySegment(p_stPart, p_stVpt);
        } else if (ulType == AGO_C_ulTypeSpiral) {
            MTH_tdxReal xFrame;

            AGO_fn_vDisplaySpiral(p_stPart, p_stVpt, 0);
            GLI_vSetGlobalAlpha(p_stPart->xAlpha * (MTH_tdxReal)rand() / AGO_C_xRandMax);
            xFrame = AGO_g_xFrameParam;
            p_stPart->stSpeed.xX = R3_FMA(p_stPart->stSpeed.xY, xFrame, p_stPart->stSpeed.xX);
            p_stPart->xSize1 = R3_FMA(p_stPart->xParam5c, xFrame, p_stPart->xSize1);
            p_stPart->stSpeed.xY = R3_FMA(3.0f, xFrame, p_stPart->stSpeed.xY);
        } else if (ulType == AGO_C_ulTypeSpiralCurrent) {
            MTH_tdxReal xFrame, xWindX, xWindY, xWindZ;

            AGO_fn_vDisplaySpiral(p_stPart, p_stVpt, 1);
            xFrame = AGO_g_xFrameParam;
            xWindX = AGO_g_stWind.xX;
            xWindY = AGO_g_stWind.xY;
            xWindZ = AGO_g_stWind.xZ;
            p_stPart->stSpeed.xX = R3_FMA(2.0f, p_stPart->stSpeed.xY * xFrame, p_stPart->stSpeed.xX);
            p_stPart->xSize1 = R3_FMA(3.0f, p_stPart->xParam5c * xFrame, p_stPart->xSize1);
            p_stPart->stSpeed.xY = R3_FMA(2.0f, 3.0f * xFrame, p_stPart->stSpeed.xY);
            p_stPart->stInitialPosition.xX = R3_FMA(xFrame, p_stPart->xParam58 * xWindX,
                                                    p_stPart->stInitialPosition.xX);
            p_stPart->stInitialPosition.xY = R3_FMA(xFrame, p_stPart->xParam58 * xWindY,
                                                    p_stPart->stInitialPosition.xY);
            p_stPart->stInitialPosition.xZ = R3_FMA(xFrame, p_stPart->xParam58 * xWindZ,
                                                    p_stPart->stInitialPosition.xZ);
        } else if (ulType == AGO_C_ulTypeRibbon) {
            /* quadrilatère : position, + xSize1 × vitesse, puis + xSize2 × (-vy, vx, 0)
             * EN: quadrilateral: position, + xSize1 × velocity, then + xSize2 × (-vy, vx, 0) */
            MTH3D_tdstVector stA, stB, stC, stD;
            MTH_tdxReal xVX = p_stPart->stSpeed.xX, xVY = p_stPart->stSpeed.xY, xVZ = p_stPart->stSpeed.xZ;
            MTH_tdxReal xL = p_stPart->xSize1, xW = p_stPart->xSize2, xFrame, xAlpha;

            stA = p_stPart->stInitialPosition;
            AGO_fn_vSet(&stB, R3_FMA(xL, xVX, stA.xX), R3_FMA(xL, xVY, stA.xY), R3_FMA(xL, xVZ, stA.xZ));
            AGO_fn_vSet(&stC, R3_FMA(xW, -xVY, stB.xX), R3_FMA(xW, xVX, stB.xY), R3_FMA(xW, 0.0f, stB.xZ));
            AGO_fn_vSet(&stD, R3_FMA(xW, -xVY, stA.xX), R3_FMA(xW, xVX, stA.xY), R3_FMA(xW, 0.0f, stA.xZ));
            GLI_vSetGlobalAlpha(p_stPart->xAlpha);
            GLI_vDrawWorldQuad(p_stVpt, &stA.xX, &stB.xX, &stC.xX, &stD.xX, p_stPart->p_stMaterial);
            xFrame = AGO_g_xFrameParam;
            p_stPart->stInitialPosition.xX = R3_FMA(p_stPart->xParam3c, p_stPart->stSpeed.xX * xFrame,
                                                    p_stPart->stInitialPosition.xX);
            p_stPart->stInitialPosition.xY = R3_FMA(p_stPart->xParam3c, p_stPart->stSpeed.xY * xFrame,
                                                    p_stPart->stInitialPosition.xY);
            if (p_stPart->xParam40 == 1.0f) {
                /* apparition jusqu'à xParam44, puis extinction | EN: fade-in until xParam44, then fade-out */
                xAlpha = R3_FMA(700.0f, xFrame, p_stPart->xAlpha);
                p_stPart->xAlpha = xAlpha;
                if (!(xAlpha < p_stPart->xParam44)) {
                    p_stPart->xParam40 = 0.0f;
                    p_stPart->xAlpha = p_stPart->xParam44;
                }
            } else {
                xAlpha = -R3_FMS(400.0f, xFrame, p_stPart->xAlpha);
                p_stPart->xAlpha = xAlpha;
                if (!(xAlpha > 0.0f)) {
                    p_stPart->ulFlags |= AGO_C_ulFlagDead;
                    p_stPart->xAlpha = 0.0f;
                }
            }
        } else if (ulHigh == AGO_C_ulFlagsOrthoFromSpeed) {
            if (GLI_vDrawWorldOrthoPlanarSprite(&p_stPart->stInitialPosition.xX, p_vMaterial, p_stPart->xSize1,
                                                p_stPart->xSize2, p_stVpt, p_stPart->ulStartFrame,
                                                &p_stPart->stPosition, &p_stPart->stParam3c)
                != 0)
                p_stPart->ulFlags |= AGO_C_ulFlagDead;
        } else if (ulHigh == AGO_C_ulDrawPlanar) {
            if (GLI_vDrawWorldPlanarSprite(&p_stPart->stInitialPosition.xX, p_vMaterial, p_stPart->xSize1,
                                           p_stPart->xSize2, p_stVpt, p_stPart->ulStartFrame)
                != 0)
                p_stPart->ulFlags |= AGO_C_ulFlagDead;
        } else {
            if (ulFlags & AGO_C_ulFlagLiftBySize)
                p_stPart->stInitialPosition.xZ = p_stPart->stInitialPosition.xZ + p_stPart->xSize2;
            if (GLI_vDrawWorldSprite(&p_stPart->stInitialPosition.xX, p_stPart->p_stMaterial, p_stPart->xSize1,
                                     p_stPart->xSize2, p_stVpt, p_stPart->ulStartFrame)
                != 0)
                p_stPart->ulFlags |= AGO_C_ulFlagDead;
            if (p_stPart->ulFlags & AGO_C_ulFlagLiftBySize)
                p_stPart->stInitialPosition.xZ = p_stPart->stInitialPosition.xZ - p_stPart->xSize2;
        }
    }

    /* retrait du décalage d'oscillation | EN: removal of the oscillation offset */
    ulType = AGO_M_ulType(p_stPart->ulFlags);
    if (ulType == AGO_C_ulTypeWobbleXZ1 || ulType == AGO_C_ulTypeWobbleXZ2) {
        p_stPart->stInitialPosition.xX = p_stPart->stInitialPosition.xX - xOffX;
        p_stPart->stInitialPosition.xY = p_stPart->stInitialPosition.xY - xOffY;
        p_stPart->stInitialPosition.xZ = p_stPart->stInitialPosition.xZ - (xOffY + xOffX);
    }
    if (AGO_M_ulType(p_stPart->ulFlags) == AGO_C_ulTypeWobble3D) {
        p_stPart->stInitialPosition.xX = p_stPart->stInitialPosition.xX - xOffX;
        p_stPart->stInitialPosition.xY = p_stPart->stInitialPosition.xY - xOffY;
        p_stPart->stInitialPosition.xZ = p_stPart->stInitialPosition.xZ - xOffZ;
    }
}

/* 0x16b00 : réaffiche tout sans rien faire avancer : traces de pas, AGO2, AGO3, « tobies », sprites des lumières,
 * puis les particules groupe par groupe (dans l'ordre de la première particule non affichée de chaque groupe), et les
 * triangles.
 * EN: redisplays everything without advancing anything: footprints, AGO2, AGO3, "tobies", light sprites,
 * then the particles group by group (in the order of the first undisplayed particle of each group), and the
 * triangles. */
void AGO_vReDisplayAllParts(GLD_tdstViewportAttributes *p_stVpt)
{
    MTH_tdxReal xSavedAlpha;
    ubiU32 i;

    GLI_vPrepareDisplayingAGOs(p_stVpt);
    if (HIE_g_ulFakeInstanceCondition == 0 && fn_bIsEngineInPause() == 0 && EngineIsFrozen() == 0)
        GLI_vRemoveLights();

    AGO_g_lIconTextureState = 0;
    for (i = 0; i < AGO_g_ulNbFootSteps; i++) {
        AGO_tdstFootStep *p_stStep = &AGO_g_a_stFootSteps[i];

        if (p_stStep->xAlpha > 0.0f) {
            GLI_vSetGlobalAlpha(AGO_C_xMaxAlpha * p_stStep->xAlpha);
            GLI_vDrawWorldOrthoPlanarSprite(&p_stStep->stPosition.xX, p_stStep->p_vMaterial, AGO_C_xFootStepSize,
                                            AGO_C_xFootStepSize, p_stVpt, 1, (MTH3D_tdstVector *)&p_stStep->stSide,
                                            (MTH3D_tdstVector *)&p_stStep->stNormal);
        }
    }
    GLI_vSetGlobalAlpha(AGO_C_xMaxAlpha);
    AGO_g_lIconTextureState = 0;
    AGO2_vDisplayAllParts(p_stVpt);
    AGO3_vDisplayAll(p_stVpt);
    GLI_v_DisplayTobies(p_stVpt);
    GLI_vEndWorldSprites();

    if (AGO_g_ulNbLights != 0) {
        GLI_vSetGlobalAlpha(AGO_C_xMaxAlpha);
        for (i = 0; i < AGO_g_ulNbLights; i++)
            if (LUM_g_a_cLightActive[i] != 0)
                GLI_vDrawWorldSprite(&LUM_g_a_stLightPositions[i].xX, AGO_g_p_vLightSpriteMaterial,
                                     AGO_C_xLightSpriteSize, AGO_C_xLightSpriteSize, p_stVpt, 1);
        GLI_vEndWorldSprites();
    }

    if (AGO_g_ulNbParts == 0) {
        AGO_vDisplayTriangles(p_stVpt);
        return;
    }

    xSavedAlpha = GLI_vGetGlobalAlpha();
    GLI_g_bWorldSpriteFlag = 1;
    AGO_g_bDisplaying2D = 1;
    AGO_g_ulUnknown28c98 = 0;
    if (AGO_g_ulNbParts != 0) {
        ubiU32 ulFirst = 0;
        ubiU32 ulNextGroup;

        for (i = 0; i < AGO_g_ulNbParts; i++)
            AGO_g_a_stParts[i].bDisplayed = 0;
        do {
            ubiU32 ulGroup = AGO_g_a_stParts[ulFirst].ulDisplayGroup;

            ulNextGroup = AGO_C_ulNoGroup;
            GLI_vEndWorldSprites();
            AGO_g_lIconTextureState = (ubiS32)ulGroup;
            for (i = ulFirst; i < AGO_g_ulNbParts; i++) {
                AGO_tdstPart *p_stPart = &AGO_g_a_stParts[i];

                if (p_stPart->ulDisplayGroup == ulGroup) {
                    AGO_vDisplayPart(i, p_stVpt);
                    p_stPart->bDisplayed = 1;
                } else if (ulNextGroup == AGO_C_ulNoGroup && p_stPart->bDisplayed == 0) {
                    ulNextGroup = p_stPart->ulDisplayGroup;
                    ulFirst = i;
                }
            }
        } while (ulNextGroup != AGO_C_ulNoGroup);
    }
    GLI_vEndWorldSprites();
    GLI_g_bWorldSpriteFlag = 0;
    AGO_g_ulUnknown28c98 = 0;
    AGO_vDisplayTriangles(p_stVpt);
    AGO_g_bDisplaying2D = 0;
    AGO_g_ulUnknown28c98 = 0;
    GLI_vSetGlobalAlpha(xSavedAlpha);
    AGO_g_bResetRates = 0;
}

extern MTH3D_tdstVector AGO_g_stMainCharPosition;
extern ubiU32 AGO_g_bOddFrame;
extern MTH3D_tdstVector AGO_g_stMainCharPrevPosition;
extern MTH3D_tdstVector AGO_g_stMainCharPosition2;
extern ubiS32 AGO_g_bSpecialCharactersMode;
extern ubiU8 SCT_g_bOnlySpecialCharacters;
extern ubiS8 GLI_g_bRandomFog;
extern ubiU8 GLI_g_ucWorldSpriteResult;
extern ubiU8 GLI_g_bDrawingWorldSprite;
extern MTH_tdxReal GLI_g_xWorldSpriteParam;
extern MTH_tdxReal GLI_g_xFrameLengthScale;

void AGO2_vProcessAllParts(void);
void AGO3_vBurryDiedParts(void);
#ifdef R3_NATIVE
void R3N_fn_vAgoMemCheck(const char *szWhere); /* port/glue/r3_agocheck.c (R3_AGO_CHECK=1) */
#endif
void AGO3_vProcessAll(void);
void AGO_vProcessPart(ubiU32 ulIndex, GLD_tdstViewportAttributes *p_stVpt);
void AGO_vAddParticle(ubiU32 ulType, MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial,
                      float xSize);


#define AGO_C_xMaxFrameLength 0.0833333358f   /* durée de trame au-delà de laquelle on prend 1/60 s
                                               * EN: frame duration beyond which 1/60 s is used */
#define AGO_C_xDefaultFrameLength 0.0166666675f
#define AGO_C_xFootStepFadeSpeed 0.00999999978f
#define AGO_C_ucRandomFogPeriod 10
#define AGO_C_ulFlagLifeTime 0x00010000u      /* tuée quand l'âge dépasse xLifeParam
                                               * EN: killed when the age exceeds xLifeParam */
#define AGO_C_ulFlagCountDown 0x00200000u     /* xLifeParam décrémenté de 1 à chaque trame, tuée sous 0
                                               * EN: xLifeParam decremented by 1 each frame, killed below 0 */
#define AGO_C_ulFlagKillAboveZ 0x00040000u    /* tuée quand Z initial > xLifeParam (supposé)
                                               * EN: killed when initial Z > xLifeParam (assumed) */
#define AGO_C_ulFlagKillBelowZ 0x00100000u    /* tuée quand Z initial < xLifeParam (supposé)
                                               * EN: killed when initial Z < xLifeParam (assumed) */
#define AGO_C_ulFlagNoDrawingWorldSprite 0x04000000u
#define AGO_C_ulFlagNoWorldSpriteFlag 0x00400000u
#define AGO_C_ulFlagSpawnOnDeath1 0x00020000u /* les deux : une particule 68 peut naître à la mort (supposé)
                                               * EN: both: a particle 68 may be born at death (assumed) */
#define AGO_C_ulFlagSpawnOnDeath2 0x00080000u
#define AGO_C_ulTypeFixedFrameScale 12
#define AGO_C_ulTypeSpawnedOnDeath 68
#define AGO_C_xSpawnChanceMin (-6.0f)         /* -6 + 7 × hasard : une chance sur 7 d'être positif
                                               * EN: -6 + 7 × random: one chance in 7 of being positive */
#define AGO_C_xSpawnChanceRange 7.0f
#define AGO_C_xRandMax 32767.0f

/* Position (translation de la matrice globale) du premier perso principal
 * EN: Position (translation of the global matrix) of the first main character */
static void AGO_fn_vGetMainCharacterPosition(MTH3D_tdstVector *p_stPos)
{
    HIE_tdstSuperObject *hSO = MC_fn_hGetCharacterInMainCharacterNode(MC_fn_hGetFirstMainCharNode());
    MAT_tdstTransformation *p_stMatrix = (MAT_tdstTransformation *)hSO->hGlobalMatrix;

    p_stPos->xX = p_stMatrix->stTransformMatrix.stCol_3.xX;
    p_stPos->xY = p_stMatrix->stTransformMatrix.stCol_3.xY;
    p_stPos->xZ = p_stMatrix->stTransformMatrix.stCol_3.xZ;
}

/* 0x16e60 : fait avancer et affiche tous les effets de la trame : position du perso principal, heure et durée de
 * trame, traces de pas (qui s'effacent), AGO2, AGO3, « tobies », sprites des lumières, puis les particules (mort
 * selon leurs drapeaux, éventuellement remplacées par une particule 68) traitées groupe par groupe, et les
 * triangles
 * EN: advances and displays all the frame's effects: main character position, time and frame
 * duration, footprints (which fade), AGO2, AGO3, "tobies", light sprites, then the particles (death
 * according to their flags, possibly replaced by a particle 68) processed group by group, and the
 * triangles */
void AGO_vProcessAllParts(GLD_tdstViewportAttributes *p_stVpt)
{
    MTH3D_tdstVector stPos;
    MTH_tdxReal xTime, xSavedAlpha, xFade;
    ubiU8 ucOnlySpecial;
    ubiU32 i;

    if (AGO_g_bMainCharPositionKnown == 0) {
        AGO_g_bMainCharPositionKnown = 1;
    } else {
        AGO_g_stMainCharPrevPosition.xX = AGO_g_stMainCharPosition.xX;
        AGO_g_stMainCharPrevPosition.xY = AGO_g_stMainCharPosition.xY;
        AGO_g_stMainCharPrevPosition.xZ = AGO_g_stMainCharPosition.xZ;
    }
    AGO_fn_vGetMainCharacterPosition(&stPos);
    AGO_g_stMainCharPosition.xX = stPos.xX;
    AGO_g_stMainCharPosition.xY = stPos.xY;
    AGO_g_stMainCharPosition.xZ = stPos.xZ;
    AGO_g_stMainCharPosition2.xX = stPos.xX;
    AGO_g_stMainCharPosition2.xY = stPos.xY;
    AGO_g_stMainCharPosition2.xZ = stPos.xZ;

    GLI_vPrepareDisplayingAGOs(p_stVpt);
    if (HIE_g_ulFakeInstanceCondition == 0 && fn_bIsEngineInPause() == 0 && EngineIsFrozen() == 0)
        GLI_vRemoveLights();

    /* heure et durée de trame (nulle en pause, bornée) | EN: time and frame duration (zero when paused, clamped) */
    xTime = AGO_fn_xUpdateCurrentTime();
    if (AGO_g_xLastFrameTime == 0.0f) {
        AGO_g_xFrameParam = 0.0f;
        AGO_g_xLastFrameTime = xTime;
    } else if (fn_bIsEngineInPause() != 0 || EngineIsFrozen() != 0) {
        AGO_g_xFrameParam = 0.0f;
        GLI_g_xCurrentTime = AGO_g_xLastFrameTime;
    } else {
        MTH_tdxReal xNow = GLI_g_xCurrentTime;

        AGO_g_xFrameParam = xNow - AGO_g_xLastFrameTime;
        AGO_g_xLastFrameTime = xNow;
    }
    if (AGO_g_xFrameParam > AGO_C_xMaxFrameLength)
        AGO_g_xFrameParam = AGO_C_xDefaultFrameLength;
    if (AGO_g_xFrameParam < 0.0f)
        AGO_g_xFrameParam = 0.0f;

    /* passage au mode « seulement les persos spéciaux » (ou retour) : toutes les particules disparaissent
     * EN: switch to "special characters only" mode (or back): all particles disappear */
    ucOnlySpecial = SCT_g_bOnlySpecialCharacters;
    if (ucOnlySpecial != 0 && AGO_g_bSpecialCharactersMode == 0 && AGO_g_bLockSpecialCharactersMode == 0) {
        AGO_g_bSpecialCharactersMode = 1;
        AGO_g_ulNbParts = 0;
        AGO_g_lNbLimitedParts = 0;
    } else if (ucOnlySpecial == 0 && AGO_g_bSpecialCharactersMode != 0 && AGO_g_bLockSpecialCharactersMode == 0) {
        AGO_g_bSpecialCharactersMode = 0;
        AGO_g_ulNbParts = 0;
        AGO_g_lNbLimitedParts = 0;
    }
    if (GLI_g_bRandomFog != 0) {
        GLI_g_bRandomFog = (ubiS8)(GLI_g_bRandomFog + 1);
        if (GLI_g_bRandomFog == AGO_C_ucRandomFogPeriod)
            GLI_g_bRandomFog = 0;
    }

    /* traces de pas | EN: footprints */
    xFade = AGO_C_xFootStepFadeSpeed * AGO_g_xFrameParam;
    for (i = 0; i < AGO_g_ulNbFootSteps; i++)
        if (AGO_g_a_stFootSteps[i].xAlpha > 0.0f)
            AGO_g_a_stFootSteps[i].xAlpha = AGO_g_a_stFootSteps[i].xAlpha - xFade;
    AGO_g_lIconTextureState = 0;
    for (i = 0; i < AGO_g_ulNbFootSteps; i++) {
        AGO_tdstFootStep *p_stStep = &AGO_g_a_stFootSteps[i];

        if (p_stStep->xAlpha > 0.0f) {
            GLI_vSetGlobalAlpha(AGO_C_xMaxAlpha * p_stStep->xAlpha);
            GLI_vDrawWorldOrthoPlanarSprite(&p_stStep->stPosition.xX, p_stStep->p_vMaterial, AGO_C_xFootStepSize,
                                            AGO_C_xFootStepSize, p_stVpt, 1, (MTH3D_tdstVector *)&p_stStep->stSide,
                                            (MTH3D_tdstVector *)&p_stStep->stNormal);
        }
    }
    GLI_vSetGlobalAlpha(AGO_C_xMaxAlpha);
#ifdef R3_NATIVE
    R3N_fn_vAgoMemCheck("avant AGO2_vProcessAllParts");
#endif
    AGO2_vProcessAllParts();
#ifdef R3_NATIVE
    R3N_fn_vAgoMemCheck("after AGO2_vProcessAllParts");
#endif
    AGO_g_lIconTextureState = 0;
    AGO2_vDisplayAllParts(p_stVpt);
#ifdef R3_NATIVE
    R3N_fn_vAgoMemCheck("after AGO2_vDisplayAllParts");
#endif
    AGO3_vBurryDiedParts();
#ifdef R3_NATIVE
    R3N_fn_vAgoMemCheck("after AGO3_vBurryDiedParts");
#endif
    AGO3_vProcessAll();
#ifdef R3_NATIVE
    R3N_fn_vAgoMemCheck("after AGO3_vProcessAll");
#endif
    AGO_g_lIconTextureState = 0;
    AGO3_vDisplayAll(p_stVpt);
#ifdef R3_NATIVE
    R3N_fn_vAgoMemCheck("after AGO3_vDisplayAll");
#endif
    GLI_v_DisplayTobies(p_stVpt);
    GLI_vEndWorldSprites();
    if (AGO_g_ulNbLights != 0) {
        GLI_vSetGlobalAlpha(AGO_C_xMaxAlpha);
        for (i = 0; i < AGO_g_ulNbLights; i++)
            if (LUM_g_a_cLightActive[i] != 0)
                GLI_vDrawWorldSprite(&LUM_g_a_stLightPositions[i].xX, AGO_g_p_vLightSpriteMaterial,
                                     AGO_C_xLightSpriteSize, AGO_C_xLightSpriteSize, p_stVpt, 1);
        GLI_vEndWorldSprites();
    }
    if (AGO_g_ulNbParts == 0) {
        AGO_vDisplayTriangles(p_stVpt);
        return;
    }

    /* mort des particules | EN: death of particles */
    AGO_g_bOddFrame = AGO_g_bOddFrame == 0;
    xSavedAlpha = GLI_vGetGlobalAlpha();
    GLI_g_bWorldSpriteFlag = 1;
    for (i = 0; i < AGO_g_ulNbParts; i++) {
        AGO_tdstPart *p_stPart = &AGO_g_a_stParts[i];
        ubiU32 ulFlags = p_stPart->ulFlags;
        ubiU8 bKill = 0;
        ubiU8 ucResult;

        if (ulFlags & AGO_C_ulFlagLifeTime) {
            if (GLI_g_xCurrentTime - p_stPart->xBirthTime > p_stPart->xLifeParam)
                bKill = 1;
        } else if (ulFlags & AGO_C_ulFlagCountDown) {
            p_stPart->xLifeParam = p_stPart->xLifeParam - 1.0f;
            if (p_stPart->xLifeParam < 0.0f)
                bKill = 1;
        }
        if (ulFlags & AGO_C_ulFlagKillAboveZ) {
            if (p_stPart->stInitialPosition.xZ > p_stPart->xLifeParam)
                bKill = 1;
        } else if (ulFlags & AGO_C_ulFlagKillBelowZ) {
            if (p_stPart->stInitialPosition.xZ < p_stPart->xLifeParam)
                bKill = 1;
        }
        if (!(p_stPart->xAlpha > 0.0f))
            bKill = 1;
        GLI_g_ucWorldSpriteResult = 0;
        if ((p_stPart->ulFlags & AGO_C_ulFlagNoDrawingWorldSprite) == 0)
            GLI_g_bDrawingWorldSprite = 1;
        GLI_g_xFrameLengthScale =
            AGO_M_ulType(p_stPart->ulFlags) == AGO_C_ulTypeFixedFrameScale ? 1.0f : p_stPart->xParam58;
        GLI_g_bWorldSpriteFlag = (p_stPart->ulFlags & AGO_C_ulFlagNoWorldSpriteFlag) == 0;
        GLI_g_xWorldSpriteParam = (MTH_tdxReal)p_stPart->ulStartFrame;
        p_stPart->ulDisplayGroup = (ubiU32)GLI_xRefreshAnimatedTextureIfNeeded(p_stPart->p_stMaterial);
        ucResult = GLI_g_ucWorldSpriteResult;
        GLI_g_bDrawingWorldSprite = 0;
        p_stPart->bDisplayed = 0;
        if (ucResult != 0)
            bKill = 1;
        if (!bKill && (p_stPart->ulFlags & AGO_C_ulFlagDead) == 0)
            continue;
        ulFlags = p_stPart->ulFlags;
        if ((ulFlags & AGO_C_ulFlagSpawnOnDeath1) && (ulFlags & AGO_C_ulFlagSpawnOnDeath2)) {
            MTH_tdxReal xRand = (MTH_tdxReal)rand();

            if (AGO_C_xSpawnChanceMin + AGO_C_xSpawnChanceRange * xRand / AGO_C_xRandMax > 0.0f)
                AGO_vAddParticle(AGO_C_ulTypeSpawnedOnDeath, &p_stPart->stInitialPosition, &p_stPart->stSpeed,
                                 p_stPart->p_stMaterial, 1.0f);
        }
        p_stPart->ulFlags |= AGO_C_ulFlagDead;
    }
    AGO_vDestroyAllParts();

    /* traitement et affichage groupe par groupe | EN: processing and display group by group */
    AGO_g_bDisplaying2D = 1;
    AGO_g_ulUnknown28c98 = 0;
    if (AGO_g_ulNbParts != 0) {
        ubiU32 ulFirst = 0;
        ubiU32 ulNextGroup;

        do {
            ubiU32 ulGroup = AGO_g_a_stParts[ulFirst].ulDisplayGroup;

            ulNextGroup = AGO_C_ulNoGroup;
            GLI_vEndWorldSprites();
            AGO_g_lIconTextureState = (ubiS32)ulGroup;
            for (i = ulFirst; i < AGO_g_ulNbParts; i++) {
                AGO_tdstPart *p_stPart = &AGO_g_a_stParts[i];

                if (p_stPart->ulDisplayGroup == ulGroup) {
                    AGO_vProcessPart(i, p_stVpt);
                    p_stPart->bDisplayed = 1;
                } else if (ulNextGroup == AGO_C_ulNoGroup && p_stPart->bDisplayed == 0) {
                    ulNextGroup = p_stPart->ulDisplayGroup;
                    ulFirst = i;
                }
            }
        } while (ulNextGroup != AGO_C_ulNoGroup);
    }
    GLI_vEndWorldSprites();
    GLI_g_bWorldSpriteFlag = 0;
    AGO_g_ulUnknown28c98 = 0;
    AGO_vDisplayTriangles(p_stVpt);
    AGO_g_bDisplaying2D = 0;
    AGO_g_ulUnknown28c98 = 0;
    GLI_vSetGlobalAlpha(xSavedAlpha);
    AGO_g_bResetRates = 0;
}

/* ==== Vague 9 : AGO_vAddParticle ========================================================================
 * EN: ==== Wave 9: AGO_vAddParticle ======================================================================== */

extern ubiU32 AGO_g_bAGO2TypesRegistered;
extern MTH_tdxReal AGO_g_xStartFrameOffset;
extern MTH_tdxReal AGO_g_xNextType10Time;
extern MTH_tdxReal AGO_g_xNextType26Time;
extern MTH_tdxReal AGO_g_xNextType27Time;
extern MTH_tdxReal AGO_g_xNextType31Time;
extern void *AGO_g_p_vCustomIconMaterial;
extern MTH_tdxReal AGO_g_xCustomIconParam;

void AGO2_vFirstInitAndRegisterAGO2Types(void);
void AGO3_vAddPart(ubiU32 ulType, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2, void *p_stMaterial,
                   MTH_tdxReal xSize, MTH3D_tdstVector *p_stPos3, MTH3D_tdstVector *p_stPos4, void *p_stMaterial2,
                   MTH_tdxReal xSize2);
void AGO_vAddParticleContd(ubiU32 ulType, MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial,
                           float xSize);
void CreateType3AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize);
void CreateType6AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize);
void CreateType17AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize);
void CreateType22AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize);
void CreateType24AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize);
void CreateType25AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize);

#define AGO_C_ulAGO3TypeOffset 10000          /* types AGO3 : ulType - 10000 | EN: AGO3 types: ulType - 10000 */
#define AGO_C_ulTypeCustomUVs 50              /* range les UV (et la taille) de la prochaine icône
                                               * EN: stores the UVs (and size) of the next icon */
#define AGO_C_ulLastSwitchType 67             /* au-delà : AGO_vAddParticleContd | EN: beyond: AGO_vAddParticleContd */
#define AGO_C_xMaxSpeedX 300.0f               /* types 7 et 32 : premier réel ramené à 250 au-delà
                                               * EN: types 7 and 32: first float brought down to 250 if above */
#define AGO_C_xClampedSpeedX 250.0f
#define AGO_C_xType27MaxSize 7.0f
#define AGO_C_xType48SizeLimit 9.0f
#define AGO_C_xMinSquaredLength 0.0010000000474974513f

/* Types créés même moteur figé ou en pause | EN: Types created even with the engine frozen or paused */
static ACP_tdxBool AGO_fn_bAlwaysCreated(ubiU32 ulType)
{
    return ulType == 110 || ulType == 125 || ulType == 120 || ulType == 50 || ulType == 4600 || ulType == 4601;
}

/* Type 7 : toutes les 0,2 s (sans AGO_g_bResetRates), une particule 0x10003100 (ou 0x10003300) le long de stVec.
 * Rend 0 si la cadence n'est pas atteinte.
 * EN: Type 7: every 0.2 s (without AGO_g_bResetRates), a 0x10003100 (or 0x10003300) particle along stVec.
 * Returns 0 if the rate is not reached. */
static ACP_tdxBool AGO_fn_bAddType7(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial)
{
    MTH_tdxReal xTime;

    AGO_g_p_vType7Material = p_vMaterial;
    xTime = AGO_fn_xUpdateCurrentTime();
    if (0.0f == AGO_g_xType7NextTime)
        AGO_g_xType7NextTime = xTime;
    if (AGO_g_xType7NextTime > xTime)
        return 0;
    AGO_g_xType7NextTime = 0.200000003f + xTime;
    if (p_stVec->xX > AGO_C_xMaxSpeedX)
        p_stVec->xX = AGO_C_xClampedSpeedX;
    AGO_vCreatePart(AGO_g_bReducedParticles != 0 ? 0x10003100u : 0x10003300u, &p_stPos->xX, &p_stVec->xX, p_stVec->xX,
                    p_stVec->xZ, p_stVec->xZ, p_vMaterial);
    return 1;
}

/* Type 9 : une particule 0x4500 puis huit 0x3001 projetées vers le haut
 * EN: Type 9: a 0x4500 particle then eight 0x3001 thrown upward */
static void AGO_fn_vAddType9(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH_tdxReal xSize2 = AGO_fn_xRandomIn(0.5f, 0.300000012f);
    ubiS32 i;

    AGO_vCreatePart(0x4500, &p_stPos->xX, NULL, xSize, xSize2, xSize2, p_vMaterial);
    for (i = 8; i > 0; i--) {
        p_stVec->xX = AGO_fn_xRandomIn(-2.0f, 4.0f);
        p_stVec->xY = AGO_fn_xRandomIn(-2.0f, 4.0f);
        p_stVec->xZ = AGO_fn_xRandomIn(-0.200000003f, 6.19999981f);
        xSize2 = AGO_fn_xRandomIn(0.189999998f, 0.159999996f);
        AGO_vCreatePart(0x3001, &p_stPos->xX, &p_stVec->xX, xSize, xSize2, xSize2, p_vMaterial);
    }
}

/* Type 11 : (int) p_stVec->xY particules 0x3303 en cercle de rayon p_stVec->xX autour de p_stPos
 * EN: Type 11: (int) p_stVec->xY 0x3303 particles in a circle of radius p_stVec->xX around p_stPos */
static void AGO_fn_vAddType11(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial,
                              MTH3D_tdstVector *p_stPart, MTH3D_tdstVector *p_stSpeed, float xSize)
{
    MTH_tdxReal xRadius = p_stVec->xX;
    ubiS32 lNb = R3_FloatToS32(p_stVec->xY);
    ubiS32 i;

    for (i = 0; i < lNb; i++) {
        MTH_tdxReal xAngle = 6.28000021f * (MTH_tdxReal)i / (MTH_tdxReal)lNb;
        MTH_tdxReal xCos = (MTH_tdxReal)cos(xAngle);
        MTH_tdxReal xSin = (MTH_tdxReal)sin(xAngle);
        MTH_tdxReal xRandom = (MTH_tdxReal)rand();
        MTH_tdxReal xDX = xRadius * xCos, xDY = xRadius * xSin, xSize2;

        GLI_g_xFrameLengthScale = 0.200000003f + 2.79999995f * xRandom / AGO_C_xRandMax;
        p_stPart->xX = p_stPos->xX + xDX;
        p_stPart->xY = p_stPos->xY + xDY;
        p_stPart->xZ = p_stPos->xZ;
        p_stSpeed->xX = xDX;
        p_stSpeed->xY = xDY;
        p_stSpeed->xZ = 1.52999997f;
        xSize2 = 0.200000003f + (MTH_tdxReal)rand() / AGO_C_xRandMax;
        AGO_vCreatePart(0x3303, &p_stPart->xX, &p_stSpeed->xX, xSize, xSize2, xSize2, p_vMaterial);
    }
}

/* Types 19 et 20 : p_stVec normé (en place) si sa norme dépasse 0,03 ; une particule ulPartType le long de lui
 * EN: Types 19 and 20: p_stVec normalized (in place) if its norm exceeds 0.03; a ulPartType particle along it */
static ACP_tdxBool AGO_fn_bAddNormalized(ubiU32 ulPartType, MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec,
                                         MTH3D_tdstVector *p_stSpeed, void *p_vMaterial, float xSize)
{
    MTH_tdxReal xSq = R3_FMA(p_stVec->xZ, p_stVec->xZ, R3_FMA(p_stVec->xX, p_stVec->xX, p_stVec->xY * p_stVec->xY));
    MTH_tdxReal xInv;

    if (!(xSq > AGO_C_xMinSquaredLength))
        return 0;
    xInv = 1.0f / (MTH_tdxReal)sqrt(xSq);
    p_stVec->xX = p_stVec->xX * xInv;
    p_stVec->xY = p_stVec->xY * xInv;
    p_stVec->xZ = p_stVec->xZ * xInv;
    p_stSpeed->xX = p_stVec->xX;
    p_stSpeed->xY = p_stVec->xY;
    p_stSpeed->xZ = p_stVec->xZ;
    AGO_vCreatePart(ulPartType, &p_stPos->xX, &p_stSpeed->xX, xSize, 0.5f, 0.5f, p_vMaterial);
    return 1;
}

/* Type 23 : une particule 14 autour de la position d'origine (sic : la position décalée le long de stVec, calculée
 * d'abord, est aussitôt remplacée par la position d'origine tirée au hasard ; stVec devient cette position)
 * EN: Type 23: a particle 14 around the original position (sic: the position offset along stVec, computed
 * first, is immediately replaced by the original position drawn at random; stVec becomes this position) */
static void AGO_fn_vAddType23(MTH3D_tdstVector *p_stOrigin, MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec,
                              void *p_vMaterial, float xSize)
{
    MTH_tdxReal *a_xPos = &p_stPos->xX, *a_xVec = &p_stVec->xX;
    MTH_tdxReal xSize2;
    ubiS32 i;

    p_stPos->xX = R3_FMA(0.300000012f, p_stVec->xY, R3_FMA(0.129999995f, p_stVec->xX, p_stPos->xX));
    p_stPos->xY = R3_FMA(0.300000012f, -p_stVec->xX, R3_FMA(0.129999995f, p_stVec->xY, p_stPos->xY));
    p_stPos->xZ = p_stPos->xZ + R3_FMA(0.100000001f, p_stVec->xZ, 0.200000003f);
    AGO_fn_vCopyVector(p_stVec, p_stOrigin);
    xSize2 = AGO_fn_xRandomIn(0.100000001f, 0.0500000045f);
    for (i = 0; i < 3; i++)
        a_xPos[i] = a_xVec[i] + AGO_fn_xRandomIn(-1.0f, 2.0f);
    AGO_vCreatePart(14, &p_stPos->xX, &p_stVec->xX, xSize, xSize2, xSize2, p_vMaterial);
}

/* Cadence à période tirée (types 26 et 27) : rend 0 si l'heure *p_xNext n'est pas atteinte ; sinon prochaine heure
 * = maintenant + 0 à 0,5 s
 * EN: Rate with a drawn period (types 26 and 27): returns 0 if the time *p_xNext is not reached; otherwise next time
 * = now + 0 to 0.5 s */
static ACP_tdxBool AGO_fn_bRandomTimeGate(MTH_tdxReal *p_xNext)
{
    MTH_tdxReal xTime = AGO_fn_xUpdateCurrentTime();

    if (AGO_g_bResetRates != 0 || 0.0f == *p_xNext)
        *p_xNext = xTime;
    if (*p_xNext > xTime)
        return 0;
    *p_xNext = AGO_fn_xRandomIn(GLI_g_xCurrentTime, 0.5f);
    return 1;
}

/* Types 26 et 27 : trois particules ulPartType en colonne (taille 0,02 à 0,1) ; bLimited : seulement sous Z = xSize
 * EN: Types 26 and 27: three ulPartType particles in a column (size 0.02 to 0.1); bLimited: only below Z = xSize */
static void AGO_fn_vAddColumn(ubiU32 ulPartType, MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec,
                              void *p_vMaterial, float xSize, MTH_tdxReal xZBase, MTH_tdxReal xZRange,
                              ACP_tdxBool bLimited)
{
    MTH_tdxReal xSize2 = AGO_fn_xRandomIn(0.0199999996f, 0.0799999982f);

    p_stVec->xX = AGO_fn_xRandomIn(-1.0f, 2.0f);
    p_stVec->xY = AGO_fn_xRandomIn(-1.0f, 2.0f);
    p_stVec->xZ = AGO_fn_xRandomIn(xZBase, xZRange);
    AGO_vCreatePart(ulPartType, &p_stPos->xX, &p_stVec->xX, xSize, xSize2, xSize2, p_vMaterial);
    p_stPos->xZ = p_stPos->xZ + 0.200000003f;
    p_stPos->xY = p_stPos->xY + 0.200000003f;
    if (!bLimited || p_stPos->xZ < xSize)
        AGO_vCreatePart(ulPartType, &p_stPos->xX, &p_stVec->xX, xSize, xSize2, xSize2, p_vMaterial);
    p_stPos->xZ = p_stPos->xZ + 0.100000001f;
    p_stPos->xY = p_stPos->xY - 0.5f;
    if (!bLimited || p_stPos->xZ < xSize)
        AGO_vCreatePart(ulPartType, &p_stPos->xX, &p_stVec->xX, xSize, xSize2, xSize2, p_vMaterial);
}

/* Type 29 : une particule 0x87007 près de p_stPos + 8 × p_stVec
 * EN: Type 29: a 0x87007 particle near p_stPos + 8 × p_stVec */
static void AGO_fn_vAddType29(MTH3D_tdstVector *p_stOrigin, MTH3D_tdstVector *p_stDir, MTH3D_tdstVector *p_stPos,
                              MTH3D_tdstVector *p_stVec, void *p_vMaterial)
{
    MTH_tdxReal *a_xOrigin = &p_stOrigin->xX, *a_xDir = &p_stDir->xX, *a_xPos = &p_stPos->xX, *a_xVec = &p_stVec->xX;
    MTH_tdxReal xSize2;
    ubiS32 i;

    for (i = 0; i < 3; i++) {
        MTH_tdxReal xRandom = (MTH_tdxReal)rand();

        a_xPos[i] = R3_FMA(8.0f, a_xDir[i], a_xOrigin[i]) + (-4.0f + 8.0f * xRandom / AGO_C_xRandMax);
        a_xVec[i] = -0.5f + (MTH_tdxReal)rand() / AGO_C_xRandMax;
    }
    xSize2 = AGO_fn_xRandomIn(0.119999997f, 0.0700000003f);
    AGO_vCreatePart(0x87007, &p_stPos->xX, &p_stVec->xX, 0.5f, xSize2, xSize2, p_vMaterial);
}

/* Type 30 : une particule 0x4500 puis (int) xSize particules 0x3001
 * EN: Type 30: a 0x4500 particle then (int) xSize 0x3001 particles */
static void AGO_fn_vAddType30(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH_tdxReal xSize2 = AGO_fn_xRandomIn(0.5f, 0.300000012f);
    ubiS32 i;

    AGO_vCreatePart(0x4500, &p_stPos->xX, NULL, xSize, xSize2, xSize2, p_vMaterial);
    for (i = R3_FloatToS32(xSize); i != 0; i--) {
        p_stVec->xX = AGO_fn_xRandomIn(-2.0f, 4.0f);
        p_stVec->xY = AGO_fn_xRandomIn(-2.0f, 4.0f);
        p_stVec->xZ = AGO_fn_xRandomIn(-0.200000003f, 3.20000005f);
        xSize2 = AGO_fn_xRandomIn(0.100000001f, 0.0500000045f);
        AGO_vCreatePart(0x3001, &p_stPos->xX, &p_stVec->xX, xSize, xSize2, xSize2, p_vMaterial);
    }
}

/* Type 42 : une particule 0x103 tirée autour de la position
 * EN: Type 42: a 0x103 particle drawn around the position */
static void AGO_fn_vAddType42(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial)
{
    MTH_tdxReal xSize2;

    GLI_g_xFrameLengthScale = AGO_fn_xRandomIn(0.699999988f, 1.09999990f);
    xSize2 = AGO_fn_xRandomIn(0.200000003f, 0.600000024f);
    p_stPos->xX = p_stPos->xX + AGO_fn_xRandomIn(-1.0f, 2.0f);
    p_stPos->xY = p_stPos->xY + AGO_fn_xRandomIn(-1.0f, 2.0f);
    p_stVec->xX = AGO_fn_xRandomIn(-0.200000003f, 0.400000006f);
    p_stVec->xY = AGO_fn_xRandomIn(-0.200000003f, 0.400000006f);
    p_stVec->xZ = 1.0f + (MTH_tdxReal)rand() / AGO_C_xRandMax;
    AGO_vCreatePart(0x103, &p_stPos->xX, &p_stVec->xX, 0.00999999978f, xSize2, xSize2, p_vMaterial);
}

/* Type 45 : neuf particules 0x2501 projetées (amplitudes proportionnelles à xSize)
 * EN: Type 45: nine thrown 0x2501 particles (amplitudes proportional to xSize) */
static void AGO_fn_vAddType45(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH_tdxReal xBaseXY = -2.0f * xSize;
    MTH_tdxReal xRangeXY = 2.0f * xSize - xBaseXY;
    MTH_tdxReal xBaseZ = -0.200000003f * xSize;
    MTH_tdxReal xRangeZ = 6.0f * xSize - xBaseZ;
    MTH_tdxReal xBaseSize = 0.800000012f * xSize;
    MTH_tdxReal xRangeSize = 0.159999996f * xSize - xBaseSize;
    ubiS32 i;

    for (i = 9; i > 0; i--) {
        MTH_tdxReal xSize2;

        p_stVec->xX = AGO_fn_xRandomIn(xBaseXY, xRangeXY);
        p_stVec->xY = AGO_fn_xRandomIn(xBaseXY, xRangeXY);
        p_stVec->xZ = AGO_fn_xRandomIn(xBaseZ, xRangeZ);
        xSize2 = AGO_fn_xRandomIn(xBaseSize, xRangeSize);
        AGO_vCreatePart(0x2501, &p_stPos->xX, &p_stVec->xX, xSize, xSize2, xSize2, p_vMaterial);
    }
}

/* Type 46 : deux particules 0x100 (la seconde déplacée au hasard en X puis en Y)
 * EN: Type 46: two 0x100 particles (the second moved at random in X then Y) */
static void AGO_fn_vAddType46(MTH3D_tdstVector *p_stPos, void *p_vMaterial, float xSize)
{
    MTH_tdxReal xSize2 = 0.5f * xSize;
    MTH_tdxReal xBase, xRange, xOffset;

    GLI_g_xFrameLengthScale = 0.699999988f;
    AGO_vCreatePart(0x100, &p_stPos->xX, NULL, 0.00999999978f, xSize2, xSize2, p_vMaterial);
    xBase = -2.0f * xSize;
    xRange = 2.0f * xSize - xBase;
    p_stPos->xX = p_stPos->xX + AGO_fn_xRandomIn(xBase, xRange);
    xOffset = AGO_fn_xRandomIn(xBase, xRange);
    GLI_g_xFrameLengthScale = 1.25f;
    p_stPos->xY = p_stPos->xY + xOffset;
    AGO_vCreatePart(0x100, &p_stPos->xX, NULL, 0.00999999978f, xSize2, xSize2, p_vMaterial);
}

/* Type 55 : (int) p_stVec->xY + 1 particules 0x3003 de direction tirée (taille p_stVec->xX)
 * EN: Type 55: (int) p_stVec->xY + 1 0x3003 particles of drawn direction (size p_stVec->xX) */
static void AGO_fn_vAddType55(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH_tdxReal xRange = xSize + xSize;
    MTH_tdxReal xBase = -xSize;
    MTH_tdxReal xSize2 = p_stVec->xX;
    MTH_tdxReal *a_xVec = &p_stVec->xX;
    ubiS32 lNb, i;

    for (lNb = R3_FloatToS32(p_stVec->xY) + 1; lNb != 0; lNb--) {
        for (i = 0; i < 3; i++)
            a_xVec[i] = AGO_fn_xRandomIn(xBase, xRange);
        AGO_vCreatePart(0x3003, &p_stPos->xX, &p_stVec->xX, 1.0f, xSize2, xSize2, p_vMaterial);
    }
}

/* ---- AGO_vAddParticleContd (vague 11) : types de AGO_vAddParticle au-delà de 67 ----
 * EN: ---- AGO_vAddParticleContd (wave 11): AGO_vAddParticle types beyond 67 ---- */

extern void *AGO_g_p_vUnknown28ca8;
extern void *AGO_g_p_vUnknown429e8;
extern void *AGO_g_p_vUnknown25eac;
extern HIE_tdstSuperObject *AGO_g_hUnknown25eb0;
extern HIE_tdstSuperObject *AGO_g_hParticleOwner;
extern AGO_V4D AGO_g_stFogDirection;
extern AGO_V4D AGO_g_stFogPosition;
extern MTH_tdxReal AGO_g_a3_xType132Angles[3];
extern ubiS8 GLI_g_bRandomFog;
extern MTH_tdxReal AGO_g_xType7NextTime;
extern AGO_tdstGauge AGO_g_a_stGauges[];
extern ubiU8 AGO_g_bReducedParticles;
extern ubiU8 AGO_g_bLockSpecialCharactersMode;
extern ubiS8 LUM_g_a_cLightActive[];
extern MTH4D_tdstVector LUM_g_a_stLightPositions[];

ubiU8 GAM_MultiVP_fn_ucGetNumberOfPlayers(void);
void CreateType72AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize);
void CreateType83AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize);
void CreateType104AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize);
void CreateType1202AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize);
void CreateType1203AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize);
void CreateType1204AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize);
void GLI_fn_vDoCompleteFadeOut(ubiU32 ulFrames);
void GLI_vDoCompleteFade(ubiS32 bFadeIn, float *a3_fRGB, float fDuration);
void AGO_vCreateTriangle(float *p_xA, float *p_xB, float *p_xC, void *p_vMaterial, float x1, float x2, float x3,
                         float x4, float x5, float x6, float x7, ubiU32 ulParam);
void SND_fn_vSetNearestMicro(ubiS32 iMicro);
void AGO2_vClearParticlesOfThatTypeWithChannel(ubiU32 ulType, ubiU32 ulChannel);
void AGO2_vClearParticlesOfThatType(ubiU32 ulType);
AGO2_tdstPart *AGO2_bIsTypeAlreadyExists(ubiU32 ulType);
AGO2_tdstPart *AGO2_vCreatePart(ubiU32 ulType, AGO_V4D *p_stV1, AGO_V4D *p_stV2, AGO_V4D *p_stV3, AGO_V4D *p_stV4,
                                AGO_V4D *p_stV5, AGO_V4D *p_stV6, void *p_vParam1, void *p_vParam2, float xParam1,
                                float xParam2, float xParam3, float xParam4, HIE_tdstSuperObject *hSO,
                                ubiU32 ulParam);
void TestAddAGOLight(ubiU32 ulParam, MTH3D_tdstVector *p_stPos, float *p_xColor, float xRadius);
void GLI_vAddLifeBars(float x1, float x2, float x3, float x4, float x5, float x6, AGO_tdstMaterial_ *p_stMaterial, float x7);
void GLI_vAddBigBossLifeBars(float x1, float x2, float x3, float x4, float x5, AGO_tdstMaterial_ *p_stMaterial, float x6);
ubiU32 LUM_TestPosition(MTH_tdxReal *p_xPoint);
void WaterFx_Perturb(float *p_xPoint, float xForce);
void WaterFx_SetPerturbationMode(float *p_xPoint, ubiS32 lMode, float xParam);
void WaterFx_SetPosition(float *p_xPoint, float *p_xOffset);

#define AGO_C_ulMaxLights 150                 /* lumières AGO (type 4001) | EN: AGO lights (type 4001) */

/* Particule AGO2 sans position propre : les quatre vecteurs de travail sont pris sur la pile de l'original, non
 * initialisés ; ils sont mis à zéro ici (même contenu que la pile remise à zéro du banc ; supposé sans effet)
 * EN: AGO2 particle without a position of its own: the four work vectors are taken from the original's stack,
 * uninitialized; they are zeroed here (same content as the zeroed stack of the test bench; assumed harmless) */
static AGO2_tdstPart *AGO_fn_p_stCreateAGO2(ubiU32 ulType, AGO_V4D *p_stV1, AGO_V4D *p_stV2, void *p_vMaterial,
                                            void *p_vMaterial2, float xParam1, float xParam2, float xParam3,
                                            float xParam4, ubiU32 ulParam)
{
    AGO_V4D a_stWork[4] = { { 0 } };

    return AGO2_vCreatePart(ulType, p_stV1, p_stV2, &a_stWork[0], &a_stWork[1], &a_stWork[2], &a_stWork[3],
                            p_vMaterial, p_vMaterial2, xParam1, xParam2, xParam3, xParam4, NULL, ulParam);
}

/* Vecteur à quatre composantes (W donné) | EN: Four-component vector (W given) */
static void AGO_fn_vSetV4D(AGO_V4D *p_stV, const MTH3D_tdstVector *p_stSrc, MTH_tdxReal xW)
{
    p_stV->xX = p_stSrc->xX;
    p_stV->xY = p_stSrc->xY;
    p_stV->xZ = p_stSrc->xZ;
    p_stV->xW = xW;
}

/* Types 69 et 71 : point devant la direction p_stVec : 0,13 × vec + 0,3 × (vec.y, -vec.x) horizontalement, et
 * 0,2 + 0,1 × vec.z au-dessus
 * EN: Types 69 and 71: point ahead in direction p_stVec: 0.13 × vec + 0.3 × (vec.y, -vec.x) horizontally, and
 * 0.2 + 0.1 × vec.z above */
static void AGO_fn_vMuzzlePoint(MTH3D_tdstVector *p_stOut, const MTH3D_tdstVector *p_stPos,
                                const MTH3D_tdstVector *p_stVec)
{
    MTH_tdxReal xX = R3_FMA(0.129999995f, p_stVec->xX, p_stPos->xX);
    MTH_tdxReal xY = R3_FMA(0.129999995f, p_stVec->xY, p_stPos->xY);
    MTH_tdxReal xZ = R3_FMA(0.100000001f, p_stVec->xZ, 0.200000003f);

    p_stOut->xX = R3_FMA(0.300000012f, p_stVec->xY, xX);
    p_stOut->xZ = p_stPos->xZ + xZ;
    p_stOut->xY = R3_FMA(0.300000012f, -p_stVec->xX, xY);
}

/* Type 68 : gerbe de particules 0x3005 (6 à un joueur, 3 à deux, 1 sinon)
 * EN: Type 68: burst of 0x3005 particles (6 with one player, 3 with two, 1 otherwise) */
static void AGO_fn_vAddType68(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stSpeed, void *p_vMaterial,
                              float xSize)
{
    ubiU8 ucNbPlayers = GAM_MultiVP_fn_ucGetNumberOfPlayers();
    ubiS32 lNb = ucNbPlayers == 1 ? 6 : (ucNbPlayers == 2 ? 3 : 1);

    for (; lNb != 0; lNb--) {
        MTH_tdxReal xSize2;

        p_stSpeed->xX = AGO_fn_xRandomIn(-1.0f, 2.0f);
        p_stSpeed->xY = AGO_fn_xRandomIn(-1.0f, 2.0f);
        p_stSpeed->xZ = AGO_fn_xRandomIn(-0.200000003f, 4.19999981f);
        xSize2 = AGO_fn_xRandomIn(0.0500000007f, 0.0699999928f);
        AGO_vCreatePart(0x3005, &p_stPos->xX, &p_stSpeed->xX, xSize, xSize2, xSize2, p_vMaterial);
    }
}

/* Type 69 : trois particules 0x50006000 au point de sortie, la seconde extrémité (stPosition) tirée à ± 1,5
 * EN: Type 69: three 0x50006000 particles at the exit point, the second end (stPosition) drawn at ± 1.5 */
static void AGO_fn_vAddType69(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stEnd, const MTH3D_tdstVector *p_stVec,
                              void *p_vMaterial)
{
    ubiS32 i;

    AGO_fn_vMuzzlePoint(p_stPos, p_stPos, p_stVec);
    for (i = 0; i < 3; i++) {
        AGO_tdstPart *p_stPart;

        p_stEnd->xX = p_stPos->xX + AGO_fn_xRandomIn(-1.5f, 3.0f);
        p_stEnd->xY = p_stPos->xY + AGO_fn_xRandomIn(-1.5f, 3.0f);
        p_stEnd->xZ = p_stPos->xZ + AGO_fn_xRandomIn(-1.5f, 3.0f);
        p_stPart = AGO_vCreatePart(0x50006000u, &p_stPos->xX, NULL, 0.100000001f, 5.0f, 5.0f, p_vMaterial);
        if (p_stPart != NULL) {
            R3_CopyWord(&p_stPart->stPosition.xX, &p_stEnd->xX);
            R3_CopyWord(&p_stPart->stPosition.xY, &p_stEnd->xY);
            R3_CopyWord(&p_stPart->stPosition.xZ, &p_stEnd->xZ);
        }
    }
}

/* Types 99 : éclat 0x4500 puis (int)(4 × xSize + 4) particules 0x3001 projetées au hasard
 * EN: Types 99: 0x4500 flash then (int)(4 × xSize + 4) 0x3001 particles thrown at random */
static void AGO_fn_vAddType99(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stSpeed, void *p_vMaterial,
                              float xSize)
{
    MTH_tdxReal xSize2 = AGO_fn_xRandomIn(0.5f, 0.300000012f);
    ubiS32 lNb;

    AGO_vCreatePart(0x4500, &p_stPos->xX, NULL, xSize, xSize2, xSize2, p_vMaterial);
    for (lNb = R3_FloatToS32(R3_FMA(4.0f, xSize, 4.0f)); lNb != 0; lNb--) {
        p_stSpeed->xX = AGO_fn_xRandomIn(-2.0f, 4.0f);
        p_stSpeed->xY = AGO_fn_xRandomIn(-2.0f, 4.0f);
        p_stSpeed->xZ = AGO_fn_xRandomIn(-0.200000003f, 6.19999981f);
        xSize2 = AGO_fn_xRandomIn(0.189999998f, 0.159999996f);
        AGO_vCreatePart(0x3001, &p_stPos->xX, &p_stSpeed->xX, xSize, xSize2, xSize2, p_vMaterial);
    }
}

/* Types 105 et 155 : (int)vec.y + 1 particules de vitesse tirée dans le cube ± xSize, taille vec.x
 * EN: Types 105 and 155: (int)vec.y + 1 particles with velocity drawn in the ± xSize cube, size vec.x */
static void AGO_fn_vAddRandomCube(ubiU32 ulPartType, MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stSpeed,
                                  MTH_tdxReal xVecX, MTH_tdxReal xVecY, void *p_vMaterial, float xSize)
{
    MTH_tdxReal xRange = xSize + xSize, xMin = -xSize;
    ubiS32 lNb;

    for (lNb = R3_FloatToS32(xVecY) + 1; lNb != 0; lNb--) {
        p_stSpeed->xX = AGO_fn_xRandomIn(xMin, xRange);
        p_stSpeed->xY = AGO_fn_xRandomIn(xMin, xRange);
        p_stSpeed->xZ = AGO_fn_xRandomIn(xMin, xRange);
        AGO_vCreatePart(ulPartType, &p_stPos->xX, &p_stSpeed->xX, 1.0f, xVecX, xVecX, p_vMaterial);
    }
}

/* Type 132 : deux particules 0x20004000 de directions opposées (X et Z échangés) tirées par trois angles qui
 * tournent (AGO_g_a3_xType132Angles, 6,9 / 3,16 / 1 tour par seconde environ), la seconde décalée de p_stVec
 * EN: Type 132: two 0x20004000 particles of opposite directions (X and Z swapped) drawn from three rotating
 * angles (AGO_g_a3_xType132Angles, about 6.9 / 3.16 / 1 turn per second), the second offset by p_stVec */
static void AGO_fn_vAddType132(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stDir, MTH3D_tdstVector *p_stVec,
                               void *p_vMaterial, float xSize)
{
    const MTH_tdxReal k = 0.577350259f;       /* 1/√3 */
    MTH_tdxReal *a_xAngle = AGO_g_a3_xType132Angles;
    MTH_tdxReal xMin = 0.600000024f * xSize;
    MTH_tdxReal xSize2, xT, xNorm2, xInv, xFrame, xDirX;

    xSize2 = AGO_fn_xRandomIn(xMin, R3_FMS(0.800000012f, xSize, xMin));
    xT = k * (MTH_tdxReal)sin((double)a_xAngle[1]);
    p_stDir->xX = R3_FMS(k, (MTH_tdxReal)cos((double)a_xAngle[2]), xT);
    xT = k * (MTH_tdxReal)cos((double)a_xAngle[1]);
    xT = R3_FMA(k, (MTH_tdxReal)sin((double)a_xAngle[0]), xT);
    xT = R3_FMA(k, (MTH_tdxReal)cos((double)a_xAngle[2]), xT);
    p_stDir->xY = -R3_FMS(k, (MTH_tdxReal)sin((double)a_xAngle[1]), xT);
    xT = k * (MTH_tdxReal)cos((double)a_xAngle[2]);
    xT = R3_FMS(k, (MTH_tdxReal)cos((double)a_xAngle[0]), xT);
    xT = R3_FMA(k, (MTH_tdxReal)sin((double)a_xAngle[1]), xT);
    p_stDir->xZ = -R3_FMS(k, (MTH_tdxReal)cos((double)a_xAngle[2]), xT);
    xFrame = AGO_g_xFrameParam;
    xNorm2 = R3_FMA(p_stDir->xZ, p_stDir->xZ, R3_FMA(p_stDir->xX, p_stDir->xX, p_stDir->xY * p_stDir->xY));
    a_xAngle[2] = a_xAngle[2] + xFrame;
    a_xAngle[1] = R3_FMA(6.9000001f, xFrame, a_xAngle[1]);
    a_xAngle[0] = R3_FMA(3.15639997f, xFrame, a_xAngle[0]);
    xInv = 1.0f / (MTH_tdxReal)sqrt((double)xNorm2);
    p_stDir->xX = p_stDir->xX * xInv;
    p_stDir->xY = p_stDir->xY * xInv;
    p_stDir->xZ = p_stDir->xZ * xInv;
    AGO_vCreatePart(0x20004000u, &p_stPos->xX, &p_stDir->xX, 0.100000001f, xSize2, xSize2, p_vMaterial);
    p_stPos->xX = p_stPos->xX + p_stVec->xX;
    p_stPos->xY = p_stPos->xY + p_stVec->xY;
    p_stPos->xZ = p_stPos->xZ + p_stVec->xZ;
    xDirX = p_stDir->xX;
    p_stDir->xX = p_stDir->xZ;
    p_stDir->xZ = xDirX;
    AGO_vCreatePart(0x20004000u, &p_stPos->xX, &p_stDir->xX, 0.100000001f, xSize2, xSize2, p_vMaterial);
}

/* Type 158 : huit particules 0x2103 projetées le long de p_stVec (vitesse 4 à 6,5 fois, ± 1,5 fois en écart),
 * parties à 0 à 0,3 × p_stVec de la position
 * EN: Type 158: eight 0x2103 particles thrown along p_stVec (speed 4 to 6.5 times, ± 1.5 times spread),
 * starting at 0 to 0.3 × p_stVec from the position */
static void AGO_fn_vAddType158(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH3D_tdstVector stStart, stSpeed;
    ubiS32 lNb = 8;

    do {
        MTH_tdxReal xSpeed;
        ubiS32 k;

        GLI_g_xFrameLengthScale = AGO_fn_xRandomIn(0.200000003f, 2.79999995f);
        xSpeed = AGO_fn_xRandomIn(4.0f, 2.5f);
        for (k = 0; k < 3; k++) {
            MTH_tdxReal xVec = (&p_stVec->xX)[k];
            MTH_tdxReal xT = xVec * AGO_fn_xRandomIn(-1.5f, 3.0f);

            (&stSpeed.xX)[k] = R3_FMA(xSpeed, xVec, xT);
            (&stStart.xX)[k] = R3_FMA((&p_stVec->xX)[k], AGO_fn_xRandomScaled(0.300000012f), (&p_stPos->xX)[k]);
        }
        AGO_vCreatePart(0x2103, &stStart.xX, &stSpeed.xX, xSpeed, xSize, xSize, p_vMaterial);
    } while (--lNb > 0);
}

/* Type 163 : segment 0x60000000 de la position à p_stVec, sauf s'il existe déjà (dans un sens ou dans l'autre).
 * L'extrémité est écrite dans la particule d'indice AGO_g_ulNbParts lu avant la création (sic : quand le tableau
 * est plein, AGO_vCreatePart recycle une autre particule et l'écriture tombe juste après le tableau)
 * EN: Type 163: 0x60000000 segment from the position to p_stVec, unless it already exists (in either direction).
 * The end is written into the particle of index AGO_g_ulNbParts read before creation (sic: when the array
 * is full, AGO_vCreatePart recycles another particle and the write lands just after the array) */
static void AGO_fn_vAddType163(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stEnd, void *p_vMaterial)
{
    ubiU32 ulNb = AGO_g_ulNbParts, i;
    AGO_tdstPart *p_stPart = AGO_g_a_stParts;

    for (i = 0; i < ulNb; i++, p_stPart++) {
        if ((p_stPart->ulFlags & AGO_C_ulFlagsHighMask) != AGO_C_ulDrawSegmentFlat)
            continue;
        if (p_stPart->stPosition.xX == p_stPos->xX && p_stPart->stPosition.xY == p_stPos->xY
            && p_stPart->stPosition.xZ == p_stPos->xZ && p_stPart->stInitialPosition.xX == p_stEnd->xX
            && p_stPart->stInitialPosition.xY == p_stEnd->xY && p_stPart->stInitialPosition.xZ == p_stEnd->xZ)
            return;
        if (p_stPart->stPosition.xX == p_stEnd->xX && p_stPart->stPosition.xY == p_stEnd->xY
            && p_stPart->stPosition.xZ == p_stEnd->xZ && p_stPart->stInitialPosition.xX == p_stPos->xX
            && p_stPart->stInitialPosition.xY == p_stPos->xY && p_stPart->stInitialPosition.xZ == p_stPos->xZ)
            return;
    }
    p_stPart = &AGO_g_a_stParts[ulNb];
    AGO_vCreatePart(AGO_C_ulDrawSegmentFlat, &p_stPos->xX, NULL, 0.100000001f, 1.0f, 1.0f, p_vMaterial);
    p_stPart->stPosition.xX = p_stEnd->xX;
    p_stPart->stPosition.xY = p_stEnd->xY;
    p_stPart->stPosition.xZ = p_stEnd->xZ;
    AGO_g_bLockSpecialCharactersMode = 1;
}

/* Type 175 : 12 particules 18 tirées sur un disque perpendiculaire à (vec - pos), de rayon xSize / 2 autour de
 * p_stVec, qui vont vers la position
 * EN: Type 175: 12 type 18 particles drawn on a disc perpendicular to (vec - pos), of radius xSize / 2 around
 * p_stVec, moving toward the position */
static void AGO_fn_vAddType175(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stDir, const MTH3D_tdstVector *p_stVec,
                               void *p_vMaterial, float xSize)
{
    MTH3D_tdstVector stTarget, stOrtho1, stOrtho2, stPoint;
    MTH_tdxReal xRadius, xNorm2, xInv;
    ubiS32 i;

    if (0.0f == xSize)
        return;
    p_stDir->xX = p_stVec->xX - p_stPos->xX;
    p_stDir->xY = p_stVec->xY - p_stPos->xY;
    p_stDir->xZ = p_stVec->xZ - p_stPos->xZ;
    stTarget = *p_stVec;
    xRadius = xSize * 0.5f;
    xNorm2 = R3_FMA(p_stDir->xZ, p_stDir->xZ,
                    R3_FMA(p_stDir->xY, p_stDir->xY, R3_FMA(p_stDir->xX, p_stDir->xX, 0.0f)));
    if (0.0f == xNorm2)
        return;
    xInv = 1.0f / (MTH_tdxReal)sqrt((double)xNorm2);
    p_stDir->xZ = p_stDir->xZ * xInv;
    p_stDir->xY = p_stDir->xY * xInv;
    p_stDir->xX = p_stDir->xX * xInv;
    AGO_Define_OrthogonalVectors(p_stDir, &stOrtho1, &stOrtho2);
    for (i = 0; i < 12; i++) {
        MTH_tdxReal xLen2 = 0.0f, xSize2;
        ubiS32 k;

        for (k = 0; k < 3; k++) {
            MTH_tdxReal xB = (&stOrtho2.xX)[k] * AGO_fn_xRandomIn(-8.0f, 16.0f);
            MTH_tdxReal xV = R3_FMA((&stOrtho1.xX)[k], AGO_fn_xRandomIn(-8.0f, 16.0f), xB);

            xLen2 = R3_FMA(xV, xV, xLen2);
            (&stPoint.xX)[k] = xV;
        }
        if (0.0f != xLen2) {
            MTH_tdxReal xScale = xRadius * (1.0f / (MTH_tdxReal)sqrt((double)xLen2));

            stPoint.xZ = R3_FMA(xScale, stPoint.xZ, stTarget.xZ);
            stPoint.xY = R3_FMA(xScale, stPoint.xY, stTarget.xY);
            stPoint.xX = R3_FMA(xScale, stPoint.xX, stTarget.xX);
        }
        xSize2 = AGO_fn_xRandomIn(0.0500000007f, 0.25f);
        AGO_vCreatePart(18, &stPoint.xX, &p_stPos->xX, 2.0f, xSize2, xSize2, p_vMaterial);
    }
}

/* Type 176 : cinq particules 0x6000 autour de la position, qui tournent (angles fonction du temps)
 * EN: Type 176: five 0x6000 particles around the position, rotating (angles as a function of time) */
static void AGO_fn_vAddType176(MTH3D_tdstVector *p_stPos, void *p_vMaterial, float xSize)
{
    MTH3D_tdstVector stPoint;
    MTH_tdxReal xT, xAngle, xAngle2, xScale, xCos, xSin;

    GLI_g_xFrameLengthScale = 0.5f;
    stPoint.xX = p_stPos->xX;
    stPoint.xY = p_stPos->xY;
    stPoint.xZ = 2.125f + p_stPos->xZ;
    xScale = 0.25f * (xSize * 2.0f);
    xT = 10.0f * GLI_g_xCurrentTime;
    AGO_vCreatePart(0x6000, &stPoint.xX, NULL, 1.0f, xScale, xScale, p_vMaterial);

    xScale = xSize * AGO_fn_xRandomIn(0.5f, 1.5f);
    stPoint.xX = p_stPos->xX;
    stPoint.xY = 1.0f + p_stPos->xY;
    xAngle = R3_FMA(1.16540003f, xT, 45.6546555f);
    stPoint.xZ = (1.0f + p_stPos->xZ) + (MTH_tdxReal)sin((double)xAngle);
    AGO_vCreatePart(0x6000, &stPoint.xX, NULL, 1.0f, 0.25f * xScale, 0.25f * xScale, p_vMaterial);

    xAngle2 = 2.0f * xT;
    xAngle = 3.01321006f + xAngle2;
    xScale = xSize * AGO_fn_xRandomIn(0.5f, 1.5f);
    stPoint.xX = p_stPos->xX + (MTH_tdxReal)sin((double)xAngle);
    stPoint.xY = p_stPos->xY + (MTH_tdxReal)cos((double)xAngle);
    xCos = (MTH_tdxReal)cos((double)xAngle2);
    xSin = (MTH_tdxReal)sin((double)xAngle2);
    stPoint.xZ = R3_FMA(xSin, xCos, 2.56399989f + p_stPos->xZ);
    AGO_vCreatePart(0x6000, &stPoint.xX, NULL, 1.0f, 0.25f * xScale, 0.25f * xScale, p_vMaterial);

    xAngle = 10.0f + xT;
    xScale = xSize * AGO_fn_xRandomIn(0.5f, 1.5f);
    stPoint.xX = p_stPos->xX - (MTH_tdxReal)cos((double)xAngle);
    stPoint.xY = p_stPos->xY + (MTH_tdxReal)sin((double)xAngle);
    xSin = (MTH_tdxReal)sin((double)(1.12310004f * xT));
    stPoint.xZ = (2.5f + p_stPos->xZ) + xSin;
    AGO_vCreatePart(0x6000, &stPoint.xX, NULL, 1.0f, 0.25f * xScale, 0.25f * xScale, p_vMaterial);

    xAngle = 0.154599994f * xT;
    xScale = xSize * AGO_fn_xRandomIn(0.5f, 1.5f);
    stPoint.xX = p_stPos->xX + (MTH_tdxReal)sin((double)xAngle);
    stPoint.xY = p_stPos->xY + (MTH_tdxReal)cos((double)xAngle);
    xCos = (MTH_tdxReal)cos((double)(1.65445995f * xT));
    stPoint.xZ = (2.0f + p_stPos->xZ) + xCos;
    AGO_vCreatePart(0x6000, &stPoint.xX, NULL, 1.0f, 0.25f * xScale, 0.25f * xScale, p_vMaterial);
}

/* Types 2023 et 2028 : nuée AGO2 (15 ou 16) du canal (int)vec.x, qui remplace celle du même canal ; p_stVec est
 * récrit (500, 1, 10) et les réglages UV1 (0,4, 1)
 * EN: Types 2023 and 2028: AGO2 swarm (15 or 16) of channel (int)vec.x, which replaces that of the same channel;
 * p_stVec is rewritten (500, 1, 10) and the UV1 settings (0.4, 1) */
static void AGO_fn_vAddSwarm(ubiU32 ulAGO2Type, MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec,
                             void *p_vMaterial, float xSize)
{
    ubiU32 ulChannel = AGO_fn_ulFloatToU32(p_stVec->xX);
    AGO2_tdstPart *p_stPart;

    p_stVec->xX = 500.0f;
    p_stVec->xY = 1.0f;
    p_stVec->xZ = 10.0f;
    (void)rand();                             /* tirage sans effet (sic) | EN: draw with no effect (sic) */
    AGO_g_a2_xIconUV1[0] = 0.400000006f;
    AGO_g_a2_xIconUV1[1] = 1.0f;
    AGO2_vClearParticlesOfThatTypeWithChannel(ulAGO2Type, ulChannel);
    p_stPart = AGO_fn_p_stCreateAGO2(ulAGO2Type, (AGO_V4D *)p_stPos, (AGO_V4D *)p_stVec, p_vMaterial, NULL, xSize,
                                     AGO_g_a2_xIconUV1[0], AGO_g_a2_xIconUV1[1], AGO_g_a2_xIconUV1[2],
                                     AGO_fn_ulFloatToU32(p_stVec->xX));
    if (p_stPart != NULL)
        p_stPart->ulChannel = ulChannel;
}

/* Type 2029 : une particule 0x85003 décalée au hasard dans le repère de p_stVec, lancée le long de p_stVec à 200 à
 * 1 000 fois sa longueur
 * EN: Type 2029: a 0x85003 particle offset at random in the basis of p_stVec, launched along p_stVec at 200 to
 * 1 000 times its length */
static void AGO_fn_vAddType2029(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH3D_tdstVector stOrtho1, stOrtho2;
    MTH_tdxReal xA, xB, xC, xSpeed, xSize2;

    AGO_Define_OrthogonalVectors(p_stVec, &stOrtho1, &stOrtho2);
    xA = AGO_fn_xRandomIn(-10.0f, 20.0f);
    xB = AGO_fn_xRandomIn(-10.0f, 20.0f);
    xC = AGO_fn_xRandomIn(5.0f, 15.0f);
    xSpeed = AGO_fn_xRandomIn(200.0f, 800.0f);
    p_stPos->xX = p_stPos->xX + R3_FMA(xC, p_stVec->xX, R3_FMA(xA, stOrtho1.xX, xB * stOrtho2.xX));
    p_stPos->xY = p_stPos->xY + R3_FMA(xC, p_stVec->xY, R3_FMA(xA, stOrtho1.xY, xB * stOrtho2.xY));
    p_stPos->xZ = p_stPos->xZ + R3_FMA(xC, p_stVec->xZ, R3_FMA(xA, stOrtho1.xZ, xB * stOrtho2.xZ));
    p_stVec->xX = p_stVec->xX * xSpeed;
    p_stVec->xY = p_stVec->xY * xSpeed;
    p_stVec->xZ = p_stVec->xZ * xSpeed;
    xSize2 = xSize * AGO_fn_xRandomIn(0.200000003f, 0.200000003f);
    AGO_vCreatePart(0x85003, &p_stPos->xX, &p_stVec->xX, 1.0f, xSize2, xSize2, p_vMaterial);
}

/* Type 2031 : couronne de 12 particules 0x80003803 (vitesse 2 dans le plan horizontal) puis une 0x80003800
 * EN: Type 2031: ring of 12 0x80003803 particles (velocity 2 in the horizontal plane) then one 0x80003800 */
static void AGO_fn_vAddType2031(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stSpeed, void *p_vMaterial)
{
    ubiU32 i;

    for (i = 0; i < 12; i++) {
        MTH_tdxReal xAngle = 0.523333371f * (MTH_tdxReal)i;
        MTH_tdxReal xSize2;

        p_stSpeed->xX = 2.0f * (MTH_tdxReal)cos((double)xAngle);
        p_stSpeed->xY = 2.0f * (MTH_tdxReal)sin((double)xAngle);
        p_stSpeed->xZ = AGO_fn_xRandomIn(0.25f, 0.25f);
        xSize2 = AGO_fn_xRandomIn(0.5f, 0.5f);
        GLI_g_xFrameLengthScale = AGO_fn_xRandomIn(0.5f, 1.5f);
        AGO_vCreatePart(0x80003803u, &p_stPos->xX, &p_stSpeed->xX, 2.0f, xSize2, xSize2, p_vMaterial);
    }
    GLI_g_xFrameLengthScale = 1.0f;
    AGO_vCreatePart(0x80003800u, &p_stPos->xX, &p_stSpeed->xX, 2.0f, 1.0f, 1.0f, p_vMaterial);
}

/* Types 3031 et 3252 : p_stVec est normé (rien si sa norme au carré ne dépasse pas 0,001), copié en vitesse.
 * Rend 0 si rien n'est à créer.
 * EN: Types 3031 and 3252: p_stVec is normalized (nothing if its squared norm does not exceed 0.001), copied as
 * velocity. Returns 0 if nothing is to be created. */
static ACP_tdxBool AGO_fn_bNormalizeVec(MTH3D_tdstVector *p_stVec, MTH3D_tdstVector *p_stSpeed,
                                        const MTH3D_tdstVector *p_stVecCopy)
{
    MTH_tdxReal xNorm2 = R3_FMA(p_stVecCopy->xZ, p_stVecCopy->xZ,
                                R3_FMA(p_stVecCopy->xX, p_stVecCopy->xX, p_stVecCopy->xY * p_stVecCopy->xY));
    MTH_tdxReal xInv;

    if (!(xNorm2 > 0.00100000005f))
        return 0;
    xInv = 1.0f / (MTH_tdxReal)sqrt((double)xNorm2);
    p_stVec->xX = p_stVec->xX * xInv;
    p_stVec->xY = p_stVec->xY * xInv;
    p_stVec->xZ = p_stVec->xZ * xInv;
    p_stSpeed->xX = p_stVec->xX;
    p_stSpeed->xY = p_stVec->xY;
    p_stSpeed->xZ = p_stVec->xZ;
    return 1;
}

/* Type 4604 : comme le type 7 de AGO_vAddParticle, toutes les 0,2 s (cadence AGO_g_xType7NextTime)
 * EN: Type 4604: like type 7 of AGO_vAddParticle, every 0.2 s (rate AGO_g_xType7NextTime) */
static void AGO_fn_vAddType4604(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stSpeed, void *p_vMaterial)
{
    MTH_tdxReal xTime;

    AGO_g_p_vType7Material = p_vMaterial;
    xTime = AGO_fn_xUpdateCurrentTime();
    if (0.0f == AGO_g_xType7NextTime)
        AGO_g_xType7NextTime = xTime;
    if (AGO_g_xType7NextTime > xTime)
        return;
    AGO_g_xType7NextTime = 0.200000003f + xTime;
    if (p_stSpeed->xX > 300.0f)
        p_stSpeed->xX = 250.0f;
    AGO_vCreatePart(AGO_g_bReducedParticles != 0 ? 0x10003100u : 0x10001100u, &p_stPos->xX, &p_stSpeed->xX,
                    p_stSpeed->xX, p_stSpeed->xZ, p_stSpeed->xZ, p_vMaterial);
}

/* 0xb6a0 : suite de AGO_vAddParticle (types au-delà de 67) : particules AGO (AGO_vCreatePart et créateurs
 * CreateType…AGO), particules AGO2, lumières, jauges, icônes, triangles, fondus, effets d'eau. La position et le
 * vecteur sont copiés au départ (certains types récrivent pourtant les vecteurs de l'appelant). Type inconnu :
 * une particule 0x4010000.
 * EN: continuation of AGO_vAddParticle (types beyond 67): AGO particles (AGO_vCreatePart and CreateType…AGO
 * creators), AGO2 particles, lights, gauges, icons, triangles, fades, water effects. The position and
 * vector are copied at the start (some types nevertheless rewrite the caller's vectors). Unknown type:
 * a 0x4010000 particle. */
#ifdef R3_NATIVE
/* Portage : types d'effets sans effet sur Mac, qui sont des effets d'écran sur Xbox (filtres, flou : port/glue/d3d8.c,
 * docs/xbox_rendu.md §4.3) ; sans le réglage XboxScreenFx, rien ne change
 * EN: Port: effect types with no effect on Mac, which are screen effects on Xbox (filters, blur: port/glue/d3d8.c,
 * docs/xbox_rendu.md §4.3); without the XboxScreenFx setting, nothing changes */
void R3D_vXboxEffect(ubiU32 ulType, const float *p_xPos, const float *p_xVec, float xSize);
#define AGO_M_vXboxEffect(ulType, p_stPos, p_stVec, xSize) R3D_vXboxEffect((ulType), &(p_stPos)->xX, &(p_stVec)->xX, (xSize))
#else
#define AGO_M_vXboxEffect(ulType, p_stPos, p_stVec, xSize)
#endif
void AGO_vAddParticleContd(ubiU32 ulType, MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial,
                           float xSize)
{
    MTH3D_tdstVector stPos, stVec, stVecCopy;
    AGO_tdstPart *p_stPart;
    AGO_V4D stV1, stV2;

    GLI_g_xFrameLengthScale = 1.0f;
    stPos = *p_stPos;
    stVec = *p_stVec;
    stVecCopy = stVec;
    switch (ulType) {
    case 68:
        AGO_fn_vAddType68(&stPos, &stVec, p_vMaterial, xSize);
        break;
    case 69:
        AGO_fn_vAddType69(&stPos, &stVec, &stVecCopy, p_vMaterial);
        break;
    case 71: {
        /* une particule 0x6000 au point de sortie (sic : hasard d'amplitude 0,3 × xSize - 0,3 × xSize, donc nulle)
         * EN: a 0x6000 particle at the exit point (sic: random of amplitude 0.3 × xSize - 0.3 × xSize, hence zero) */
        MTH_tdxReal xSize2 = 0.300000012f * xSize;

        AGO_fn_vMuzzlePoint(&stPos, &stPos, &stVecCopy);
        xSize2 = AGO_fn_xRandomIn(xSize2, xSize2 - xSize2);
        p_stPart = AGO_vCreatePart(0x6000, &stPos.xX, NULL, 0.100000001f, xSize2, xSize2, p_vMaterial);
        if (p_stPart != NULL)
            p_stPart->xAlpha = 500.0f;
        break;
    }
    case 72:
        CreateType72AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 83:
        CreateType83AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 99:
        AGO_fn_vAddType99(&stPos, &stVec, p_vMaterial, xSize);
        break;
    case 104:
        CreateType104AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 105:
        AGO_fn_vAddRandomCube(0x3e10, &stPos, &stVec, stVecCopy.xX, stVecCopy.xY, p_vMaterial, xSize);
        break;
    case 110: {
        /* particule 17 d'opacité xSize (ramenée à 0..255 ; au-delà de 249 : 255)
         * EN: particle 17 of opacity xSize (clamped to 0..255; above 249: 255) */
        if (xSize < 0.0f)
            xSize = 0.0f;
        if (xSize > 249.0f)
            xSize = 255.0f;
        p_stPart = AGO_vCreatePart(17, &stPos.xX, &stVec.xX, xSize, 1.0f, 1.0f, p_vMaterial);
        if (p_stPart != NULL)
            p_stPart->xAlpha = xSize;
        break;
    }
    case 120: {
        /* jauge d'indice xSize : coin (pos.x, pos.y), coin (vec.x, vec.y), remplissage pos.z, opacité vec.z
         * EN: gauge of index xSize: corner (pos.x, pos.y), corner (vec.x, vec.y), fill pos.z, opacity vec.z */
        AGO_tdstGauge *p_stGauge = &AGO_g_a_stGauges[R3_FloatToS32(xSize)];
        ubiS32 lAlpha = R3_FloatToS32(stVecCopy.xZ);

        p_stGauge->xX1 = stPos.xX;
        p_stGauge->xY1 = stPos.xY;
        p_stGauge->xX2 = stVecCopy.xX;
        p_stGauge->xY2 = stVecCopy.xY;
        p_stGauge->p_stEmptyMaterial = (AGO_tdstMaterial_ *)AGO_g_p_vCustomIconMaterial;
        p_stGauge->p_stFullMaterial = (AGO_tdstMaterial_ *)p_vMaterial;
        p_stGauge->xPercent = stPos.xZ;
        p_stGauge->lAlpha = lAlpha;
        p_stGauge->ucViewport = AGO_C_ucAllViewports;
        break;
    }
    case 125:
        if (AGO_g_bUseCustomIconUVs != 0)
            AddIconeWithUVs(&stPos.xX, &stVec.xX, xSize, p_vMaterial, AGO_g_a2_xIconUV1, AGO_g_a2_xIconUV2);
        else
            AddIcone(&stPos.xX, &stVec.xX, xSize, p_vMaterial);
        break;
    case 132:
        AGO_fn_vAddType132(&stPos, &stVec, p_stVec, p_vMaterial, xSize);
        break;
    case 151: {
        MTH_tdxReal xSize2 = AGO_fn_xRandomIn(0.100000001f, 0.400000006f);

        p_stPart = AGO_vCreatePart(0x1a003, &stPos.xX, &stVec.xX, xSize, xSize2, xSize2, p_vMaterial);
        if (p_stPart != NULL)
            p_stPart->xAlpha = 0.00999999978f;
        break;
    }
    case 155:
        AGO_fn_vAddRandomCube(0x5003, &stPos, &stVec, stVecCopy.xX, stVecCopy.xY, p_vMaterial, xSize);
        break;
    case 156:
        xSize = xSize + 1.0f;
        GLI_g_xFrameLengthScale = 0.333333313f;
        AGO_vCreatePart(0x10000, &stPos.xX, NULL, 2.0f, xSize, xSize, p_vMaterial);
        break;
    case 157:
        AGO_vCreatePart(0x10006000, &stPos.xX, NULL, 2.0f, xSize, xSize, p_vMaterial);
        break;
    case 158:
        AGO_fn_vAddType158(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 163:
        AGO_fn_vAddType163(&stPos, &stVec, p_vMaterial);
        break;
    case 167:
        AGO_g_bReducedParticles = xSize > 0.00999999978f ? 1 : 0;
        break;
    case 175:
        AGO_fn_vAddType175(&stPos, &stVec, &stVecCopy, p_vMaterial, xSize);
        break;
    case 176:
        AGO_fn_vAddType176(&stPos, p_vMaterial, xSize);
        break;
    case 177:
        stPos.xZ = stPos.xZ + 2.125f;
        stVec.xX = AGO_fn_xRandomIn(-1.0f, 2.0f);
        stVec.xY = AGO_fn_xRandomIn(-1.0f, 2.0f);
        stVec.xZ = AGO_fn_xRandomIn(1.0f, 3.0f);
        AGO_vCreatePart(0x4005, &stPos.xX, &stVec.xX, 1.0f, 0.100000001f, 0.100000001f, p_vMaterial);
        break;
    case 178: {
        MTH3D_tdstVector stSpeed;

        stPos.xZ = stPos.xZ + 2.11999989f;
        stSpeed.xX = AGO_fn_xRandomIn(-2.0f, 4.0f);
        stSpeed.xY = AGO_fn_xRandomIn(-2.0f, 4.0f);
        xSize = xSize * 3.0f;
        stSpeed.xZ = AGO_fn_xRandomIn(-2.0f, 4.0f);
        AGO_vCreatePart(0x20006000, &stPos.xX, &stSpeed.xX, 1.0f, xSize, xSize, p_vMaterial);
        break;
    }
    case 260:
        GLI_fn_vDoCompleteFadeOut(15);
        break;
    case 262:
        GLI_vDoCompleteFade(stPos.xX != 0.0f, &p_stVec->xX, xSize);
        break;
    case 500: {
        /* triangle(s) : sommets UV1, UV2 et la position (et vec, UV1, position si (int)xSize est impair)
         * EN: triangle(s): vertices UV1, UV2 and the position (and vec, UV1, position if (int)xSize is odd) */
        ubiU32 ulParam = (ubiU32)R3_FloatToS32(xSize);

        AGO_vCreateTriangle(AGO_g_a2_xIconUV1, AGO_g_a2_xIconUV2, &stPos.xX, AGO_g_p_vCustomIconMaterial, 0.0f, 0.0f,
                            1.0f, 0.0f, 1.0f, 1.0f, AGO_g_xCustomIconParam, ulParam);
        if (ulParam & 1)
            AGO_vCreateTriangle(&stVec.xX, AGO_g_a2_xIconUV1, &stPos.xX, AGO_g_p_vCustomIconMaterial, 0.0f, 1.0f,
                                0.0f, 0.0f, 1.0f, 1.0f, AGO_g_xCustomIconParam, ulParam);
        break;
    }
    case 1201:
        AGO_vCreatePart(19, &stPos.xX, NULL, 0.5f, xSize, xSize, p_vMaterial);
        break;
    case 1202:
        CreateType1202AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 1203:
        CreateType1203AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 1204:
        CreateType1204AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 1205:
        SND_fn_vSetNearestMicro(R3_FloatToS32(xSize));
        break;
    case 2021: {
        MTH3D_tdstVector stStart = stPos, stEnd = stVecCopy;

        p_stPart = AGO_vCreatePart(0x7000f000, &stStart.xX, &stEnd.xX, 2.0f, 0.699999988f, 0.699999988f,
                                   p_vMaterial);
        if (p_stPart != NULL)
            p_stPart->xAlpha = 400.0f;
        break;
    }
    case 2022: {
        /* particule 0x4010000 marquée de l'identifiant (int)vec.x ; les particules de même identifiant sont
         * ramenées à la position
         * EN: 0x4010000 particle marked with identifier (int)vec.x; particles with the same identifier are
         * brought to the position */
        ubiU32 ulId = AGO_fn_ulFloatToU32(stVecCopy.xX), i;
        MTH_tdxReal xRange, xSize1, xSize2;

        GLI_g_xFrameLengthScale = 10.0f;
        xRange = 2.0f * xSize - xSize;
        xSize2 = AGO_fn_xRandomIn(xSize, xRange);
        xSize1 = AGO_fn_xRandomIn(xSize, xRange);
        p_stPart = AGO_vCreatePart(0x4010000, &stPos.xX, &stVec.xX, 0.150000006f, xSize1, xSize2, p_vMaterial);
        if (p_stPart != NULL) {
            p_stPart->xAlpha = 50.0f;
            p_stPart->ulId = ulId;
        }
        p_stPart = AGO_g_a_stParts;
        for (i = 0; i < AGO_g_ulNbParts; i++, p_stPart++) {
            if (p_stPart->ulId == ulId)
                p_stPart->stInitialPosition = stPos;
        }
        break;
    }
    case 2023:
        AGO_fn_vAddSwarm(15, p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 2025:
        AGO_vCreatePart(0xf019, &stPos.xX, &stVec.xX, 1.0f, xSize, xSize, p_vMaterial);
        break;
    case 2026:
        AGO_vCreatePart(0xf020, &stPos.xX, &stVec.xX, 1.0f, 0.300000012f, 0.300000012f, p_vMaterial);
        break;
    case 2028:
        AGO_fn_vAddSwarm(16, p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 2029:
        AGO_fn_vAddType2029(&stPos, &stVec, p_vMaterial, xSize);
        break;
    case 2030: {
        /* particule 0x30003000 orientée à l'opposé de la direction horizontale de p_stVec
         * EN: 0x30003000 particle oriented opposite to the horizontal direction of p_stVec */
        MTH_tdxReal xNorm2 = R3_FMA(stVecCopy.xX, stVecCopy.xX, stVecCopy.xY * stVecCopy.xY), xInv;

        if (!(xNorm2 > 0.0f))
            break;
        xInv = -1.0f / (MTH_tdxReal)sqrt((double)xNorm2);
        stVec.xZ = 0.0f;
        stVec.xX = stVec.xX * xInv;
        stVec.xY = stVec.xY * xInv;
        p_stPart = AGO_vCreatePart(0x30003000, &stPos.xX, &stVec.xX, 2.0f, 0.200000003f, 1.5f, p_vMaterial);
        if (p_stPart != NULL)
            p_stPart->xAlpha = 255.0f;
        break;
    }
    case 2031:
        AGO_fn_vAddType2031(&stPos, &stVec, p_vMaterial);
        break;
    case 2900:
        AGO_g_p_vUnknown429e8 = 1.0f == xSize ? p_vMaterial : NULL;
        break;
    case 3000:
        AGO_g_p_vUnknown25eac = p_vMaterial;
        AGO_g_hUnknown25eb0 = AGO_g_hParticleOwner;
        break;
    case 3001:
    case 3006:
    case 3007:
    case 3301: {
        /* particule AGO2 (2, 6, 7, 19) ; xSize nul : celles du type sont retirées
         * EN: AGO2 particle (2, 6, 7, 19); zero xSize: those of the type are removed */
        ubiU32 ulAGO2Type = ulType == 3001 ? 2 : ulType == 3006 ? 6 : ulType == 3007 ? 7 : 19;

        if (ulType == 3001 || ulType == 3301) {
            AGO_fn_vSetV4D(&stV1, &stPos, 1.0f);
            AGO_fn_vSetV4D(&stV2, &stVecCopy, 1.0f);
        }
        if (0.0f == xSize) {
            AGO2_vClearParticlesOfThatType(ulAGO2Type);
            break;
        }
        if (ulType == 3001 || ulType == 3301)
            AGO_fn_p_stCreateAGO2(ulAGO2Type, &stV1, &stV2, p_vMaterial, NULL, 0.0f, 0.0f, 0.0f, 0.0f,
                                  AGO_fn_ulFloatToU32(xSize));
        else
            AGO_fn_p_stCreateAGO2(ulAGO2Type, (AGO_V4D *)p_stPos, (AGO_V4D *)p_stVec, p_vMaterial, NULL, 0.0f, 0.0f,
                                  0.0f, 0.0f, AGO_fn_ulFloatToU32(xSize));
        break;
    }
    case 3002:
        AGO_g_p_vType7Material = p_vMaterial;
        break;
    case 3003:
        /* brouillard (supposé) : position et direction gardées dans AGO_g_stFogPosition / AGO_g_stFogDirection
         * EN: fog (assumed): position and direction kept in AGO_g_stFogPosition / AGO_g_stFogDirection */
        GLI_g_bRandomFog = 1;
        AGO_g_stFogPosition.xX = p_stPos->xX;
        AGO_g_stFogPosition.xY = p_stPos->xY;
        AGO_g_stFogPosition.xZ = p_stPos->xZ;
        AGO_g_stFogDirection.xX = p_stVec->xX;
        AGO_g_stFogDirection.xY = p_stVec->xY;
        AGO_g_stFogDirection.xZ = p_stVec->xZ;
        AGO_fn_p_stCreateAGO2(3, &AGO_g_stFogPosition, &AGO_g_stFogDirection, p_vMaterial, NULL, 0.0f, 0.0f, 0.0f,
                              0.0f, 0);
        break;
    case 3004:
    case 3005:
        AGO_fn_p_stCreateAGO2(ulType - 3000, (AGO_V4D *)p_stPos, (AGO_V4D *)p_stVec, p_vMaterial, NULL, 0.0f, 0.0f,
                              0.0f, 0.0f, AGO_fn_ulFloatToU32(xSize));
        break;
    case 3009:
        AGO_fn_p_stCreateAGO2(8, (AGO_V4D *)p_stPos, (AGO_V4D *)p_stVec, p_vMaterial, AGO_g_p_vCustomIconMaterial,
                              0.0f, 0.0f, 0.0f, 0.0f, 10);
        break;
    case 3014:
    case 3015:
    case 3016:
    case 3017:
    case 3018:
    case 3019: {
        /* lumière AGO : couleur p_stVec (3014, rayon xSize) ou couleur fixe (rayon 500)
         * EN: AGO light: color p_stVec (3014, radius xSize) or fixed color (radius 500) */
        AGO_V4D stColor;
        MTH_tdxReal xRadius = 500.0f;

        switch (ulType) {
        case 3014:
            AGO_fn_vSetV4D(&stColor, &stVecCopy, 0.0f);
            xRadius = xSize;
            break;
        case 3015:
            stColor.xX = 50.0f, stColor.xY = 120.0f, stColor.xZ = 255.0f, stColor.xW = 0.0f;
            break;
        case 3016:
            stColor.xX = 0.0f, stColor.xY = 255.0f, stColor.xZ = 0.0f, stColor.xW = 0.0f;
            break;
        case 3017:
            stColor.xX = 0.0f, stColor.xY = 127.0f, stColor.xZ = 255.0f, stColor.xW = 0.0f;
            break;
        case 3018:
            stColor.xX = 0.0f, stColor.xY = 255.0f, stColor.xZ = 255.0f, stColor.xW = 0.0f;
            break;
        default:
            stColor.xX = 0.0f, stColor.xY = 0.0f, stColor.xZ = 255.0f, stColor.xW = 0.0f;
            break;
        }
        TestAddAGOLight(0, p_stPos, &stColor.xX, xRadius);
        break;
    }
    case 3031:
        if (AGO_fn_bNormalizeVec(p_stVec, &stVec, &stVecCopy)) {
            p_stPart = AGO_vCreatePart(0x9000f000u, &stPos.xX, &stVec.xX, AGO_g_xCustomIconParam, xSize, xSize,
                                       p_vMaterial);
            if (p_stPart != NULL)
                R3_CopyWord(&p_stPart->xAlpha, &AGO_g_a2_xIconUV1[0]);
        }
        break;
    case 3100:
    case 3101:
    case 3200:
    case 3201:
        AGO_fn_p_stCreateAGO2(ulType == 3100 ? 10 : ulType == 3101 ? 13 : ulType == 3200 ? 11 : 12,
                              (AGO_V4D *)p_stPos, (AGO_V4D *)p_stVec, p_vMaterial, NULL, xSize, 0.0f, 0.0f, 0.0f, 1);
        break;
    case 3102:
        /* nuée 15 unique, réglages imposés (p_stPos et p_stVec de l'appelant récrits)
         * EN: single swarm 15, imposed settings (caller's p_stPos and p_stVec rewritten) */
        if (AGO_g_bUseCustomIconUVs == 0)
            break;
        p_stPos->xZ = stPos.xZ + 3.0f;
        p_stVec->xX = 100.0f;
        p_stVec->xY = 2.5f;
        p_stVec->xZ = 15.0f;
        AGO_g_a2_xIconUV1[0] = 2.0f;
        AGO_g_a2_xIconUV1[1] = 1.5f;
        p_stPos->xZ = p_stPos->xZ + 1.0f;
        p_stVec->xX = 4000.0f;
        p_stVec->xY = 1.00999999f;
        p_stVec->xZ = 15.0f;
        AGO_g_a2_xIconUV1[0] = 255.0f;
        AGO_g_a2_xIconUV1[1] = 255.0f;
        AGO_g_a2_xIconUV1[2] = 5.0f;
        if (AGO2_bIsTypeAlreadyExists(15) != NULL)
            break;
        AGO_fn_p_stCreateAGO2(15, (AGO_V4D *)p_stPos, (AGO_V4D *)p_stVec, p_vMaterial, NULL, 1.20000005f,
                              AGO_g_a2_xIconUV1[0], AGO_g_a2_xIconUV1[1], AGO_g_a2_xIconUV1[2],
                              AGO_fn_ulFloatToU32(p_stVec->xX));
        break;
    case 3252:
        if (AGO_fn_bNormalizeVec(p_stVec, &stVec, &stVecCopy))
            AGO_vCreatePart(0x20003100, &stPos.xX, &stVec.xX, xSize, 0.00999999978f, 0.00999999978f, p_vMaterial);
        break;
    case 3300:
        AGO_g_p_vUnknown28ca8 = p_vMaterial;
        break;
    case 3400:
        if (AGO_g_bUseCustomIconUVs == 0)
            break;
        AGO_fn_p_stCreateAGO2(15, (AGO_V4D *)p_stPos, (AGO_V4D *)p_stVec, p_vMaterial, NULL, xSize,
                              AGO_g_a2_xIconUV1[0], AGO_g_a2_xIconUV1[1], AGO_g_a2_xIconUV1[2],
                              AGO_fn_ulFloatToU32(stVecCopy.xX));
        break;
    case 3450:
        if (AGO_g_bUseCustomIconUVs == 0)
            break;
        AGO_vCreatePart(0x6000, &stPos.xX, NULL, 2.0f, xSize, xSize, p_vMaterial);
        break;
    case 3500:
        if (AGO_g_bUseCustomIconUVs == 0)
            break;
        if (AGO_g_p_vCustomIconMaterial != p_vMaterial)
            AGO_vCreatePart(0x10000, &p_stPos->xX, NULL, 2.0f, 1.5f * xSize, 1.5f * xSize,
                            AGO_g_p_vCustomIconMaterial);
        AGO_fn_p_stCreateAGO2(14, (AGO_V4D *)p_stPos, (AGO_V4D *)p_stVec, p_vMaterial, NULL, xSize,
                              AGO_g_a2_xIconUV1[0], AGO_g_a2_xIconUV1[1], AGO_g_a2_xIconUV1[2],
                              AGO_fn_ulFloatToU32(p_stVec->xX));
        break;
    case 4000:
        /* remise à zéro des lumières AGO | EN: reset of the AGO lights */
        AGO_g_ulNbActiveLights = 0;
        AGO_g_ulNbLights = 0;
        AGO_g_p_vLightSpriteMaterial = NULL;
        AGO_g_xLightOffSqrDistance = 4.0f;
        break;
    case 4001: {
        /* nouvelle lumière AGO à la position (150 au plus) ; xSize : rayon
         * EN: new AGO light at the position (150 at most); xSize: radius */
        ubiU32 ulLight = AGO_g_ulNbLights;
        ubiU32 ulNbActive;

        if (!(ulLight < AGO_C_ulMaxLights))
            break;
        ulNbActive = AGO_g_ulNbActiveLights;
        LUM_g_a_stLightPositions[ulLight].xX = stPos.xX;
        LUM_g_a_stLightPositions[ulLight].xY = stPos.xY;
        LUM_g_a_stLightPositions[ulLight].xZ = stPos.xZ;
        AGO_g_ulNbLights = ulLight + 1;
        LUM_g_a_stLightPositions[ulLight].xW = 1.0f;
        LUM_g_a_cLightActive[ulLight] = 1;
        AGO_g_ulNbActiveLights = ulNbActive + 1;
        AGO_g_xLightOffSqrDistance = xSize * xSize;
        AGO_g_p_vLightSpriteMaterial = p_vMaterial;
        break;
    }
    case 4002:
        LUM_TestPosition(&stPos.xX);
        break;
    case 4003:
        AGO_fn_p_stCreateAGO2(17, (AGO_V4D *)p_stPos, (AGO_V4D *)p_stVec, p_vMaterial, NULL, xSize, 0.0f, 0.0f, 0.0f,
                              20);
        break;
    case 4010:
    case 4011:
        AGO_fn_p_stCreateAGO2(18, (AGO_V4D *)p_stPos, (AGO_V4D *)p_stVec, p_vMaterial, NULL, xSize,
                              ulType == 4011 ? 1.0f : 0.0f, 0.0f, 0.0f, 0);
        break;
    case 4012:
        AGO_vCreatePart(0xf000, &stPos.xX, NULL, 1.0f, xSize, xSize, p_vMaterial);
        break;
    case 4602:
        GLI_fn_vDoCompleteFadeOut(10);
        break;
    case 4604:
        AGO_fn_vAddType4604(&stPos, &stVec, p_vMaterial);
        break;
    case 4605: {
        ubiS32 i;

        for (i = 0; i < 3; i++) {
            MTH_tdxReal xMin;

            stVec.xX = AGO_fn_xRandomSpread(p_stVec->xZ);
            stVec.xY = AGO_fn_xRandomSpread(p_stVec->xZ);
            xMin = 1.20000005f * p_stVec->xZ;
            stVec.xZ = AGO_fn_xRandomIn(xMin, R3_FMS(1.79999995f, p_stVec->xZ, xMin));
            AGO_vCreatePart(0x3001, &stPos.xX, &stVec.xX, 1.0f, 0.5f * p_stVec->xX, 0.5f * p_stVec->xY, p_vMaterial);
        }
        break;
    }
    case 4606:
        GLI_vAddLifeBars(88.5630035f, 87.2600021f, stPos.xZ, stVecCopy.xX, stVecCopy.xY, stVecCopy.xZ, p_vMaterial,
                         xSize);
        break;
    case 4607: {
        /* cinq particules 0x10005100 tirées sur le segment position → p_stVec (en X et Y)
         * EN: five 0x10005100 particles drawn on the segment position → p_stVec (in X and Y) */
        MTH3D_tdstVector stPoint;
        ubiU32 i;

        for (i = 0; i < 5; i++) {
            MTH_tdxReal xX0 = stPos.xX, xY0;

            stPoint.xX = R3_FMA(stVec.xX - xX0, (MTH_tdxReal)rand() / AGO_C_xRandMax, xX0);
            xY0 = stPos.xY;
            stPoint.xZ = stPos.xZ;
            stPoint.xY = R3_FMA(stVec.xY - xY0, (MTH_tdxReal)rand() / AGO_C_xRandMax, xY0);
            AGO_vCreatePart(0x10005100, &stPoint.xX, NULL, 1.0f, 0.200000003f, 0.200000003f, p_vMaterial);
        }
        break;
    }
    case 4608: {
        MTH4D_tdstVector stDirection;

        stDirection.xX = AGO_g_a2_xIconUV1[0];
        stDirection.xY = AGO_g_a2_xIconUV1[1];
        stDirection.xZ = AGO_g_a2_xIconUV1[2];
        stDirection.xW = 0.0f;
        AGO_vCreateFootStep(&stPos.xX, &stVec.xX, stDirection, p_vMaterial);
        break;
    }
    case 5606:
        GLI_vAddBigBossLifeBars(91.5630035f, 90.7600021f, stVecCopy.xX, stVecCopy.xY, stVecCopy.xZ, p_vMaterial,
                                xSize);
        break;
    case 7000:
        CreateType1204AGO(&stPos, &stVec, p_vMaterial, xSize);
        break;
    case 7005:
        WaterFx_Perturb(&p_stPos->xX, xSize);
        break;
    case 7006:
        WaterFx_SetPerturbationMode(&p_stPos->xX, R3_FloatToS32(stVecCopy.xX), xSize);
        break;
    case 7007:
        WaterFx_SetPosition(&p_stPos->xX, &p_stVec->xX);
        break;
    case 7008: {
        MTH_tdxReal xSize1, xSize2;

        xSize1 = p_stVec->xX + AGO_fn_xRandomSpread(stVecCopy.xZ);
        xSize2 = p_stVec->xY + AGO_fn_xRandomSpread(p_stVec->xZ);
        stVec.xX = AGO_fn_xRandomScaled(xSize);
        AGO_vCreatePart(0xf021, &stPos.xX, &stVec.xX, 1.0f, xSize1, xSize2, p_vMaterial);
        break;
    }
    /* types sans effet | EN: types with no effect */
    case 100: case 101: case 102: case 103: case 170: case 171: case 261: case 300: case 1242: case 2024: case 2027:
    case 2032: case 2033: case 2034: case 2901: case 2902: case 3008: case 3010: case 3020: case 3030: case 3251:
    case 3299: case 4500: case 4600: case 4601: case 4603: case 5000: case 5001: case 5002: case 5003: case 5004:
    case 5005: case 5006: case 5007: case 5008: case 5009: case 5010: case 5011: case 5012: case 5013: case 7001:
    case 7002:
        AGO_M_vXboxEffect(ulType, &stPos, &stVec, xSize);
        break;
    default:
        AGO_vCreatePart(0x4010000, &stPos.xX, NULL, 2.0f, 1.0f, 1.0f, p_vMaterial);
        break;
    }
}

/* 0xe860 : crée une particule (ou un groupe) du type ulType en p_stPos, de vecteur p_stVec. Types ≥ 10000 : AGO3 ;
 * au-delà de 67 : AGO_vAddParticleContd. Moteur figé ou en pause, seuls quelques types sont créés. Le type 50 range
 * les UV et la taille de la prochaine icône ; tout autre type (sauf cadence non atteinte) efface ce réglage.
 * EN: creates a particle (or a group) of type ulType at p_stPos, with vector p_stVec. Types ≥ 10000: AGO3;
 * beyond 67: AGO_vAddParticleContd. With the engine frozen or paused, only some types are created. Type 50 stores
 * the UVs and size of the next icon; any other type (unless the rate is not reached) clears this setting. */
void AGO_vAddParticle(ubiU32 ulType, MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial,
                      float xSize)
{
    MTH3D_tdstVector stPos, stVec, stA, stB;
    AGO_tdstPart *p_stPart;

    GLI_g_xFrameLengthScale = 1.0f;
    AGO_g_xStartFrameOffset = 0.0f;
    if (AGO_g_bAGO2TypesRegistered == 0) {
        AGO_g_bAGO2TypesRegistered = 1;
        AGO2_vFirstInitAndRegisterAGO2Types();
    }
    if (ulType >= AGO_C_ulAGO3TypeOffset) {
        if (AGO_g_bUseCustomIconUVs != 0) {
            AGO3_vAddPart(ulType - AGO_C_ulAGO3TypeOffset, p_stPos, p_stVec, p_vMaterial, xSize,
                          (MTH3D_tdstVector *)AGO_g_a2_xIconUV1, (MTH3D_tdstVector *)AGO_g_a2_xIconUV2,
                          AGO_g_p_vCustomIconMaterial, AGO_g_xCustomIconParam);
            AGO_g_bUseCustomIconUVs = 0;
        } else {
            AGO3_vAddPart(ulType - AGO_C_ulAGO3TypeOffset, p_stPos, p_stVec, p_vMaterial, xSize, NULL, NULL, NULL,
                          0.0f);
        }
        return;
    }
    AGO_fn_vCopyVector(&stPos, p_stPos);
    AGO_fn_vCopyVector(&stVec, p_stVec);
    if ((EngineIsFrozen() != 0 || fn_bIsEngineInPause() != 0) && !AGO_fn_bAlwaysCreated(ulType))
        return;

    switch (ulType > AGO_C_ulLastSwitchType ? (ubiU32)-1 : ulType) {
    case 1:
        xSize = xSize + 1.0f;
        AGO_vCreatePart(0x10000, &stPos.xX, NULL, 2.0f, xSize, xSize, p_vMaterial);
        break;
    case 2:
        xSize = xSize + 1.0f;
        AGO_vCreatePart(0x10000, &stPos.xX, NULL, stVec.xX, xSize, xSize, p_vMaterial);
        break;
    case 3:
        CreateType3AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 4:
        AGO_fn_vCopyVector(&stA, p_stPos);
        stB.xX = 0.0f;
        stB.xY = 0.0f;
        stB.xZ = 0.0f;
        GLI_g_xFrameLengthScale = p_stVec->xZ;
        p_stPart = AGO_vCreatePart(0x100705, &stA.xX, &stB.xX, xSize, p_stVec->xX, p_stVec->xX, p_vMaterial);
        if (p_stPart != NULL) {
            MTH_tdxReal xValue = p_stVec->xY;

            p_stPart->xParam60 = xValue;
            p_stPart->xParam5c = xValue;
        }
        break;
    case 5:
        CreateType5AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 6:
        CreateType6AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 7:
        if (!AGO_fn_bAddType7(&stPos, &stVec, p_vMaterial))
            return;
        break;
    case 8:
        CreateType8AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 9:
        AGO_fn_vAddType9(&stPos, &stVec, p_vMaterial, xSize);
        break;
    case 10:
        if (!AGO_fn_bTimeGate(&AGO_g_xNextType10Time, AGO_fn_xUpdateCurrentTime(), 0.100000001f))
            return;
        stVec.xX = 0.0f;
        stVec.xY = 0.0f;
        stVec.xZ = 0.0f;
        AGO_vCreatePart(0x1605, &stPos.xX, &stVec.xX, xSize, 0.400000006f, 0.400000006f, p_vMaterial);
        break;
    case 11:
        AGO_fn_vAddType11(p_stPos, p_stVec, p_vMaterial, &stPos, &stVec, xSize);
        break;
    case 12: {
        ubiS32 i;

        for (i = 8; i > 0; i--) {
            stVec.xX = p_stVec->xX * AGO_fn_xRandomIn(-2.0f, 4.0f);
            stVec.xY = p_stVec->xX * AGO_fn_xRandomIn(-2.0f, 4.0f);
            stVec.xZ = p_stVec->xX * AGO_fn_xRandomIn(-0.200000003f, 6.19999981f);
            AGO_vCreatePart(0xb001, &stPos.xX, &stVec.xX, p_stVec->xX, xSize, xSize, p_vMaterial);
        }
        break;
    }
    case 13:
        CreateType13AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 14:
        AGO_fn_vCopyVector(&stA, p_stPos);
        stB.xX = p_stVec->xX;
        stB.xY = p_stVec->xY;
        stB.xZ = 0.0f;
        AGO_vCreatePart(0x30200000u, &stA.xX, &stB.xX, 1.0f, xSize, xSize, p_vMaterial);
        break;
    case 15:
        CreateType15AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 17:
        CreateType17AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 18:
        CreateType18AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 19:
        if (!AGO_fn_bAddNormalized(0x20002100u, &stPos, p_stVec, &stVec, p_vMaterial, xSize))
            return;
        break;
    case 20:
        if (!AGO_fn_bAddNormalized(0x20005400u, &stPos, p_stVec, &stVec, p_vMaterial, xSize))
            return;
        break;
    case 21:
        CreateType21AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 22:
        CreateType22AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 23:
        AGO_fn_vAddType23(p_stPos, &stPos, &stVec, p_vMaterial, xSize);
        break;
    case 24:
        CreateType24AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 25:
        CreateType25AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 26:
        if (!AGO_fn_bRandomTimeGate(&AGO_g_xNextType26Time) || stPos.xZ > xSize)
            return;
        AGO_fn_vAddColumn(0x40807, &stPos, &stVec, p_vMaterial, xSize, 1.0f, 3.0f, 1);
        break;
    case 27:
        if (!AGO_fn_bRandomTimeGate(&AGO_g_xNextType27Time))
            return;
        if (xSize > AGO_C_xType27MaxSize)
            xSize = AGO_C_xType27MaxSize;
        AGO_fn_vAddColumn(0x10807, &stPos, &stVec, p_vMaterial, xSize, 2.0f, 2.0f, 0);
        break;
    case 28:
        CreateType28AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 29:
        AGO_fn_vAddType29(p_stPos, p_stVec, &stPos, &stVec, p_vMaterial);
        break;
    case 30:
        AGO_fn_vAddType30(&stPos, &stVec, p_vMaterial, xSize);
        break;
    case 31: {
        MTH_tdxReal xSize2;

        if (!AGO_fn_bTimeGate(&AGO_g_xNextType31Time, AGO_fn_xUpdateCurrentTime(), 0.5f))
            return;
        stVec.xX = AGO_fn_xRandomIn(-2.0f, 4.0f);
        stVec.xY = AGO_fn_xRandomIn(-2.0f, 4.0f);
        stVec.xZ = 6.0f * (MTH_tdxReal)rand() / AGO_C_xRandMax;
        xSize2 = AGO_fn_xRandomIn(0.349999994f, 0.299999982f);
        AGO_vCreatePart(0x1008, &stPos.xX, &stVec.xX, xSize, xSize2, xSize2, p_vMaterial);
        break;
    }
    case 32:
        if (stVec.xX > AGO_C_xMaxSpeedX)
            stVec.xX = AGO_C_xClampedSpeedX;
        AGO_vCreatePart(0x10006200u, &stPos.xX, &stVec.xX, stVec.xX, stVec.xZ, stVec.xZ, p_vMaterial);
        break;
    case 33: {
        MTH_tdxReal xT = AGO_fn_xRandomIn(-xSize, xSize + xSize);

        stPos.xX = -R3_FMS(xT, p_stVec->xY, stPos.xX);
        stPos.xY = R3_FMA(xT, p_stVec->xX, stPos.xY);
        AGO_vCreatePart(0x3000, &stPos.xX, NULL, 2.0f, 2.0f, 2.0f, p_vMaterial);
        break;
    }
    case 35:
        CreateType35AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 39:
        AGO_vCreatePart(0x08001100u, &stPos.xX, NULL, 0.00999999978f, 0.5f * p_stVec->xY, 0.5f * p_stVec->xY,
                        p_vMaterial);
        break;
    case 42:
        AGO_fn_vAddType42(&stPos, &stVec, p_vMaterial);
        break;
    case 45:
        AGO_fn_vAddType45(&stPos, &stVec, p_vMaterial, xSize);
        break;
    case 46:
        AGO_fn_vAddType46(&stPos, p_vMaterial, xSize);
        break;
    case 47:
        AGO_vCreatePart(0x6400, &stPos.xX, NULL, 0.00999999978f, xSize, xSize, p_vMaterial);
        break;
    case 48:
        if (xSize < AGO_C_xType48SizeLimit)
            AGO_vCreatePart(0x10003400u, &stPos.xX, NULL, 0.100000001f, 0.0500000007f * xSize,
                            0.0500000007f * xSize, p_vMaterial);
        else
            AGO_vCreatePart(0x10002400u, &stPos.xX, NULL, 0.100000001f, 0.699999988f * xSize,
                            0.699999988f * xSize, p_vMaterial);
        break;
    case 49:
        p_stPart = AGO_vCreatePart(0x5a00, &stPos.xX, NULL, 255.0f, 0.699999988f * xSize, 0.699999988f * xSize,
                                   p_vMaterial);
        if (p_stPart != NULL)
            p_stPart->xAlpha = 300.0f;
        break;
    case 50:
        /* UV de la prochaine icône (trois réels chacune) : position et vecteur ; taille et matériau
         * EN: UVs of the next icon (three floats each): position and vector; size and material */
        ((MTH3D_tdstVector *)AGO_g_a2_xIconUV1)->xX = stPos.xX;
        ((MTH3D_tdstVector *)AGO_g_a2_xIconUV1)->xY = stPos.xY;
        ((MTH3D_tdstVector *)AGO_g_a2_xIconUV1)->xZ = stPos.xZ;
        ((MTH3D_tdstVector *)AGO_g_a2_xIconUV2)->xX = stVec.xX;
        ((MTH3D_tdstVector *)AGO_g_a2_xIconUV2)->xY = stVec.xY;
        ((MTH3D_tdstVector *)AGO_g_a2_xIconUV2)->xZ = stVec.xZ;
        AGO_g_xCustomIconParam = xSize;
        AGO_g_p_vCustomIconMaterial = p_vMaterial;
        AGO_g_bUseCustomIconUVs = 1;
        break;
    case 51:
        p_stPart = AGO_vCreatePart(0x50005000u, &stPos.xX, NULL, 0.100000001f, 1.0f, 1.0f, p_vMaterial);
        if (p_stPart != NULL) {
            p_stPart->stPosition.xX = stVec.xX;
            p_stPart->stPosition.xY = stVec.xY;
            p_stPart->stPosition.xZ = stVec.xZ;
        }
        break;
    case 52:
        CreateType52AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 55:
        AGO_fn_vAddType55(&stPos, &stVec, p_vMaterial, xSize);
        break;
    case 60:
        CreateType60AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 62:
        CreateType62AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 65:
        CreateType65AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 67:
        CreateType67AGO(p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    case 16:
        break;
    default:
        AGO_vAddParticleContd(ulType, p_stPos, p_stVec, p_vMaterial, xSize);
        break;
    }
    if (ulType != AGO_C_ulTypeCustomUVs)
        AGO_g_bUseCustomIconUVs = 0;
}

/* ==== Vague 9 : AGO_vProcessPart ========================================================================
 * EN: ==== Wave 9: AGO_vProcessPart ======================================================================== */

/* Dans AGO_vProcessPart, stInitialPosition sert de position courante (affichée) ; stSpeed de vitesse (ou, types 10
 * et 14, de position visée) ; stPosition d'origine (types 6 et 12) ou de déplacement par trame (type 18)
 * EN: In AGO_vProcessPart, stInitialPosition serves as the current (displayed) position; stSpeed as velocity (or,
 * types 10 and 14, as target position); stPosition as origin (types 6 and 12) or per-frame displacement (type 18) */
#define AGO_C_ulFlagMaskSize 0x00000F00u      /* évolution des tailles xSize1 et xSize2
                                               * EN: evolution of sizes xSize1 and xSize2 */
#define AGO_C_ulFlagMaskAlpha 0x0000F000u     /* évolution de xAlpha (opacité, supposé)
                                               * EN: evolution of xAlpha (opacity, assumed) */
#define AGO_C_ulAlphaFadeIn 0x7000u           /* jusqu'à 255, puis 0x8000 | EN: up to 255, then 0x8000 */
#define AGO_C_ulAlphaHold 0x8000u             /* jusqu'à ce que l'âge dépasse xLifeParam, puis 0x3000
                                               * EN: until the age exceeds xLifeParam, then 0x3000 */
#define AGO_C_xGravity (-9.81000042f)
#define AGO_C_xMinSize 0.00999999978f
void AGO_vDisplayPart(ubiU32 ulIndex, GLD_tdstViewportAttributes *p_stVpt);

static void AGO_fn_vKill(AGO_tdstPart *p_stPart)
{
    p_stPart->ulFlags = p_stPart->ulFlags | AGO_C_ulFlagDead;
}

/* Position += vitesse × durée de trame | EN: Position += velocity × frame duration */
static void AGO_fn_vIntegrate(AGO_tdstPart *p_stPart, MTH_tdxReal xFrame)
{
    p_stPart->stInitialPosition.xX = R3_FMA(p_stPart->stSpeed.xX, xFrame, p_stPart->stInitialPosition.xX);
    p_stPart->stInitialPosition.xY = R3_FMA(p_stPart->stSpeed.xY, xFrame, p_stPart->stInitialPosition.xY);
    p_stPart->stInitialPosition.xZ = R3_FMA(p_stPart->stSpeed.xZ, xFrame, p_stPart->stInitialPosition.xZ);
}

/* Chute : vitesse verticale += xAccel × durée, puis position += vitesse × durée (la vitesse verticale n'est pas
 * relue)
 * EN: Fall: vertical velocity += xAccel × duration, then position += velocity × duration (the vertical velocity is
 * not
 * reread) */
static void AGO_fn_vFall(AGO_tdstPart *p_stPart, MTH_tdxReal xAccel, MTH_tdxReal xFrame)
{
    MTH_tdxReal xSpeedZ = R3_FMA(xAccel, xFrame, p_stPart->stSpeed.xZ);

    p_stPart->stSpeed.xZ = xSpeedZ;
    p_stPart->stInitialPosition.xX = R3_FMA(p_stPart->stSpeed.xX, xFrame, p_stPart->stInitialPosition.xX);
    p_stPart->stInitialPosition.xY = R3_FMA(p_stPart->stSpeed.xY, xFrame, p_stPart->stInitialPosition.xY);
    p_stPart->stInitialPosition.xZ = R3_FMA(xSpeedZ, xFrame, p_stPart->stInitialPosition.xZ);
}

/* Types 10 et 14 : chaque coordonnée rejoint stSpeed (position visée) à xRate × écart par seconde ; stPosition
 * garde la position précédente ; tuée dès qu'une coordonnée est arrivée (à 0,1 près)
 * EN: Types 10 and 14: each coordinate approaches stSpeed (target position) at xRate × difference per second;
 * stPosition keeps the previous position; killed as soon as one coordinate has arrived (within 0.1) */
static void AGO_fn_vMoveToTarget(AGO_tdstPart *p_stPart, MTH_tdxReal xRate, MTH_tdxReal *p_xFrame)
{
    MTH_tdxReal *a_xTarget = &p_stPart->stSpeed.xX, *a_xPos = &p_stPart->stInitialPosition.xX;
    MTH_tdxReal *a_xPrev = &p_stPart->stPosition.xX;
    ubiS32 i, lArrived = 0;

    for (i = 0; i < 3; i++) {
        MTH_tdxReal xPos = a_xPos[i];
        MTH_tdxReal xDiff = a_xTarget[i] - xPos;
        MTH_tdxReal xStep;

        if (!(__builtin_fabsf(xDiff) > 0.100000001f)) {
            lArrived++;
            continue;
        }
        a_xPrev[i] = xPos;
        xStep = xRate * xDiff * *p_xFrame;
        if (__builtin_fabsf(xStep) < __builtin_fabsf(xDiff)) {
            a_xPos[i] = a_xPos[i] + xStep;
        } else {
            a_xPos[i] = a_xTarget[i];
            lArrived++;
        }
    }
    if (lArrived != 0)
        AGO_fn_vKill(p_stPart);
}

/* Type 19 : position tirée autour d'elle-même ; tailles et opacité décroissantes
 * EN: Type 19: position drawn around itself; decreasing sizes and opacity */
static void AGO_fn_vProcessType19(AGO_tdstPart *p_stPart, MTH_tdxReal xFrame)
{
    MTH_tdxReal xShrink, xFade, xSize1;

    p_stPart->stInitialPosition.xX = p_stPart->stInitialPosition.xX + AGO_fn_xRandomIn(-0.200000003f, 0.400000006f);
    p_stPart->stInitialPosition.xY = p_stPart->stInitialPosition.xY + AGO_fn_xRandomIn(-0.200000003f, 0.400000006f);
    p_stPart->stInitialPosition.xZ = p_stPart->stInitialPosition.xZ + AGO_fn_xRandomIn(0.200000003f, 0.300000012f);
    xShrink = AGO_fn_xRandomIn(6.0f, 4.0f);
    xFade = AGO_fn_xRandomIn(100.0f, 50.0f);
    xSize1 = -R3_FMS(xShrink, xFrame, p_stPart->xSize1);
    p_stPart->xSize1 = xSize1;
    p_stPart->xSize2 = -R3_FMS(xShrink, xFrame, p_stPart->xSize2);
    p_stPart->xAlpha = -R3_FMS(xFade, xFrame, p_stPart->xAlpha);
    if (xSize1 > 0.0f && p_stPart->xSize2 > 0.0f && p_stPart->xAlpha > 0.0f)
        return;
    p_stPart->xAlpha = 0.0f;
    p_stPart->xSize1 = AGO_C_xMinSize;
    p_stPart->xSize2 = AGO_C_xMinSize;
    AGO_fn_vKill(p_stPart);
}

/* Type 8 : stPosition.xX grandit (vite sous 0,25, moins sous 0,5) puis rétrécit, stPosition.xY de même
 * EN: Type 8: stPosition.xX grows (fast below 0.25, slower below 0.5) then shrinks, stPosition.xY likewise */
static void AGO_fn_vProcessType8(AGO_tdstPart *p_stPart)
{
    MTH3D_tdstVector *p_stV = &p_stPart->stPosition;
    MTH_tdxReal xX = p_stV->xX;

    if (xX < 0.25f) {
        p_stV->xX = xX * 1.50999999f;
        p_stV->xY = p_stV->xY * 1.10000002f;
    } else if (xX < 0.5f) {
        p_stV->xX = xX * 1.10000002f;
        p_stV->xY = p_stV->xY * 1.00999999f;
    } else {
        p_stV->xX = xX * 0.899999976f;
        p_stV->xY = p_stV->xY * 0.980000019f;
    }
}

/* Type 12 : rotation autour de stSpeed (angle xParam58, vitesse xRotationSpeed qui augmente), rayon xLifeParam qui
 * diminue ; tuée sous 0,01
 * EN: Type 12: rotation around stSpeed (angle xParam58, increasing speed xRotationSpeed), radius xLifeParam that
 * decreases; killed below 0.01 */
static void AGO_fn_vProcessType12(AGO_tdstPart *p_stPart, MTH_tdxReal xFrame)
{
    MTH3D_tdstVector stV2, stV3;
    MTH_tdxReal xAngle, xRadius, xSin, xCos;

    p_stPart->xParam58 = R3_FMA(6.5f * xFrame, p_stPart->xRotationSpeed, p_stPart->xParam58);
    p_stPart->xRotationSpeed = R3_FMA(0.200000003f, xFrame, p_stPart->xRotationSpeed);
    xRadius = p_stPart->xLifeParam - xFrame;
    p_stPart->xLifeParam = xRadius;
    if (!(xRadius > 0.00999999978f))
        AGO_fn_vKill(p_stPart);
    xAngle = p_stPart->xParam58;
    xSin = p_stPart->xLifeParam * (MTH_tdxReal)sin(xAngle);
    xCos = p_stPart->xLifeParam * (MTH_tdxReal)cos(xAngle);
    AGO_Define_OrthogonalVectors(&p_stPart->stSpeed, &stV2, &stV3);
    p_stPart->stInitialPosition.xX = R3_FMA(stV3.xX, xCos, R3_FMA(stV2.xX, xSin, p_stPart->stPosition.xX));
    p_stPart->stInitialPosition.xY = R3_FMA(stV3.xY, xCos, R3_FMA(stV2.xY, xSin, p_stPart->stPosition.xY));
    p_stPart->stInitialPosition.xZ = R3_FMA(stV3.xZ, xCos, R3_FMA(stV2.xZ, xSin, p_stPart->stPosition.xZ));
}

/* Type 6 : position = stSpeed + xLifeParam × (rotation d'angles stPosition × heure appliquée à un vecteur fixe,
 * calcul déplié de l'original) ; xLifeParam diminue de 4,5 par seconde, tuée sous 0,01
 * EN: Type 6: position = stSpeed + xLifeParam × (rotation of angles stPosition × time applied to a fixed vector,
 * unrolled computation of the original); xLifeParam decreases by 4.5 per second, killed below 0.01 */
static void AGO_fn_vProcessType6(AGO_tdstPart *p_stPart, MTH_tdxReal xFrame)
{
    const MTH_tdxReal xHalf = 0.5f, xK = 0.707000017f;
    MTH_tdxReal xTime = GLI_g_xCurrentTime;
    MTH_tdxReal xA = p_stPart->stPosition.xX * xTime;
    MTH_tdxReal xB = p_stPart->stPosition.xY * xTime;
    MTH_tdxReal xC = p_stPart->stPosition.xZ * xTime;
    MTH_tdxReal xCosA = (MTH_tdxReal)cos(xA), xSinA = (MTH_tdxReal)sin(xA);
    MTH_tdxReal xCosB = (MTH_tdxReal)cos(xB), xSinB = (MTH_tdxReal)sin(xB);
    MTH_tdxReal xCosC = (MTH_tdxReal)cos(xC), xSinC = (MTH_tdxReal)sin(xC);
    MTH_tdxReal xT12, xT26, xT6, xT5, xT9, xT7, xT4, xRadius;

    xT12 = xCosC * (-xSinB * xCosA);
    xT26 = -xSinC * xSinB;
    xT6 = -R3_FMS(xCosA, xSinC, xT12);
    xT5 = xHalf * R3_FMA(xSinA, xT26, xCosA * xCosC);
    xT12 = R3_FMA(xSinA, xSinC, xT12);
    xT9 = R3_FMA(xHalf, xT12, R3_FMA(xK, xCosB * xCosC, xHalf * xT6));
    xT7 = R3_FMS(xCosA, xT26, xSinA * xCosC);
    xT7 = R3_FMA(xHalf, xT7, R3_FMA(xK, xCosB * xSinC, xT5));
    xT4 = R3_FMA(xSinB, xK, xHalf * (xSinA * xSinB));
    p_stPart->stInitialPosition.xX = R3_FMA(p_stPart->xLifeParam, xT9, p_stPart->stSpeed.xX);
    p_stPart->stInitialPosition.xY = R3_FMA(p_stPart->xLifeParam, xT7, p_stPart->stSpeed.xY);
    xT4 = R3_FMA(xHalf, xCosA * xCosB, xT4);
    p_stPart->stInitialPosition.xZ = R3_FMA(p_stPart->xLifeParam, xT4, p_stPart->stSpeed.xZ);
    xRadius = -R3_FMS(4.5f, xFrame, p_stPart->xLifeParam);
    p_stPart->xLifeParam = xRadius;
    if (!(xRadius > 0.00999999978f))
        AGO_fn_vKill(p_stPart);
}

/* Mouvement propre au type | EN: Type-specific movement */
static void AGO_fn_vProcessMove(AGO_tdstPart *p_stPart, MTH_tdxReal xFrame)
{
    switch (AGO_M_ulType(p_stPart->ulFlags)) {
    case 16: {
        /* chute quatre fois plus rapide | EN: fall four times faster */
        MTH_tdxReal xSpeedZ = R3_FMA(4.0f, AGO_C_xGravity * xFrame, p_stPart->stSpeed.xZ);

        p_stPart->stSpeed.xZ = xSpeedZ;
        p_stPart->stInitialPosition.xX = R3_FMA(p_stPart->stSpeed.xX, xFrame, p_stPart->stInitialPosition.xX);
        p_stPart->stInitialPosition.xY = R3_FMA(p_stPart->stSpeed.xY, xFrame, p_stPart->stInitialPosition.xY);
        p_stPart->stInitialPosition.xZ = R3_FMA(xSpeedZ, xFrame, p_stPart->stInitialPosition.xZ);
        break;
    }
    case 1:
    case 4:
        AGO_fn_vFall(p_stPart, AGO_C_xGravity, xFrame);
        break;
    case 5:
        AGO_fn_vFall(p_stPart, -3.5f, xFrame);
        break;
    case 3:
    case 7:
    case 11:
        AGO_fn_vIntegrate(p_stPart, xFrame);
        break;
    case 24:
        AGO_fn_vIntegrate(p_stPart, xFrame);
        p_stPart->stSpeed.xZ = p_stPart->stSpeed.xZ * (MTH_tdxReal)pow(p_stPart->xParam3c, xFrame);
        break;
    case 14:
        AGO_fn_vMoveToTarget(p_stPart, 6.5f, &AGO_g_xFrameParam);
        break;
    case 10:
        AGO_fn_vMoveToTarget(p_stPart, 1.5f, &AGO_g_xFrameParam);
        break;
    case 18: {
        MTH_tdxReal xCount;

        p_stPart->stInitialPosition.xX = p_stPart->stInitialPosition.xX + p_stPart->stPosition.xX;
        p_stPart->stInitialPosition.xY = p_stPart->stInitialPosition.xY + p_stPart->stPosition.xY;
        p_stPart->stInitialPosition.xZ = p_stPart->stInitialPosition.xZ + p_stPart->stPosition.xZ;
        xCount = p_stPart->xLifeParam + 1.0f;
        p_stPart->xLifeParam = xCount;
        if (!(xCount < 8.0f))
            AGO_fn_vKill(p_stPart);
        break;
    }
    case 9: {
        MTH_tdxReal xBrake = -1.60000002f * xFrame;
        MTH_tdxReal xSpeedX = p_stPart->stSpeed.xX + xBrake;

        p_stPart->stSpeed.xX = xSpeedX;
        p_stPart->stSpeed.xY = p_stPart->stSpeed.xY + xBrake;
        p_stPart->stSpeed.xZ = p_stPart->stSpeed.xZ + xBrake;
        p_stPart->stInitialPosition.xX = R3_FMA(xSpeedX, xFrame, p_stPart->stInitialPosition.xX);
        p_stPart->stInitialPosition.xY = R3_FMA(p_stPart->stSpeed.xY, xFrame, p_stPart->stInitialPosition.xY);
        p_stPart->stInitialPosition.xZ = R3_FMA(p_stPart->stSpeed.xZ, xFrame, p_stPart->stInitialPosition.xZ);
        break;
    }
    case 19:
        AGO_fn_vProcessType19(p_stPart, xFrame);
        break;
    case 8:
        AGO_fn_vProcessType8(p_stPart);
        break;
    case 12:
        AGO_fn_vProcessType12(p_stPart, xFrame);
        break;
    case 6:
        AGO_fn_vProcessType6(p_stPart, xFrame);
        break;
    default:
        break;
    }
}

/* Évolution des tailles (champ AGO_C_ulFlagMaskSize) : vitesses fixes, ou enchaînements 0x900 / 0xA00 → 0xB00 →
 * 0xD00 (tuée), 0x700 (vitesses xParam5c et xParam60) ; 0xE00 et 0xF00 : tailles tirées. Tuée si une taille
 * devient négative ou nulle.
 * EN: Evolution of sizes (AGO_C_ulFlagMaskSize field): fixed speeds, or sequences 0x900 / 0xA00 → 0xB00 →
 * 0xD00 (killed), 0x700 (speeds xParam5c and xParam60); 0xE00 and 0xF00: drawn sizes. Killed if a size
 * becomes negative or zero. */
static void AGO_fn_vProcessSize(AGO_tdstPart *p_stPart, MTH_tdxReal xFrame)
{
    MTH_tdxReal xRate = 0.0f;
    ubiU32 ulSize;

    switch (p_stPart->ulFlags & AGO_C_ulFlagMaskSize) {
    case 0x100:
        xRate = 1.29999995f;
        break;
    case 0x200:
        xRate = 3.70000005f;
        break;
    case 0x300:
        xRate = 6.5f;
        break;
    case 0x400:
        xRate = 9.5f;
        break;
    case 0x500:
        xRate = -0.5f;
        break;
    case 0x600:
        xRate = -0.200000003f;
        break;
    case 0x800:
        xRate = 0.0500000007f;
        break;
    case 0x700:
        p_stPart->xSize1 = R3_FMA(p_stPart->xParam5c, xFrame, p_stPart->xSize1);
        p_stPart->xSize2 = R3_FMA(p_stPart->xParam60, xFrame, p_stPart->xSize2);
        break;
    case 0x900:
        p_stPart->xSize1 = R3_FMA(5.30000019f, xFrame, p_stPart->xSize1);
        p_stPart->xSize2 = R3_FMA(20.5f, xFrame, p_stPart->xSize2);
        break;
    case 0xA00: {
        MTH_tdxReal xSize1 = R3_FMA(60.0f, xFrame, p_stPart->xSize1);

        p_stPart->xSize1 = xSize1;
        p_stPart->xSize2 = -R3_FMS(16.5f, xFrame, p_stPart->xSize2);
        if (!(xSize1 < 5.0f))
            p_stPart->ulFlags = (p_stPart->ulFlags & ~AGO_C_ulFlagMaskSize) | 0xB00;
        break;
    }
    case 0xB00: {
        MTH_tdxReal xSize1 = -R3_FMS(60.0f, xFrame, p_stPart->xSize1);

        p_stPart->xSize1 = xSize1;
        if (!(xSize1 > 1.0f)) {
            p_stPart->xSize1 = 2.0f;
            p_stPart->ulFlags = (p_stPart->ulFlags & ~AGO_C_ulFlagMaskSize) | 0xD00;
        }
        break;
    }
    case 0xD00: {
        MTH_tdxReal xSize2;

        p_stPart->xSize1 = -R3_FMS(16.5f, xFrame, p_stPart->xSize1);
        xSize2 = R3_FMA(61.5f, xFrame, p_stPart->xSize2);
        p_stPart->xSize2 = xSize2;
        if (!(xSize2 < 10.0f))
            AGO_fn_vKill(p_stPart);
        break;
    }
    default:
        break;
    }
    if (0.0f != xRate) {
        MTH_tdxReal xDelta = xRate * xFrame;

        p_stPart->xSize1 = p_stPart->xSize1 + xDelta;
        p_stPart->xSize2 = p_stPart->xSize2 + xDelta;
    }
    ulSize = p_stPart->ulFlags & AGO_C_ulFlagMaskSize;
    if (ulSize == 0xE00) {
        MTH_tdxReal xRandom = (MTH_tdxReal)rand() / AGO_C_xRandMax;

        p_stPart->xSize1 = xRandom;
        p_stPart->xSize2 = xRandom;
    } else if (ulSize == 0xF00) {
        MTH_tdxReal xRandom = AGO_fn_xRandomIn(0.200000003f, 0.400000036f);

        p_stPart->xSize1 = xRandom;
        p_stPart->xSize2 = xRandom;
    }
    if (!(p_stPart->xSize1 > 0.0f)) {
        p_stPart->xSize1 = AGO_C_xMinSize;
        AGO_fn_vKill(p_stPart);
    }
    if (!(p_stPart->xSize2 > 0.0f)) {
        p_stPart->xSize2 = AGO_C_xMinSize;
        AGO_fn_vKill(p_stPart);
    }
}

/* Évolution de l'opacité xAlpha (champ AGO_C_ulFlagMaskAlpha) : apparition (0x7000) puis tenue (0x8000) puis
 * extinction (0x3000) ; extinctions à vitesse fixe ou xFadeSpeed (0xC000), scintillement (0x9000), montée
 * (0xA000), décroissance avec l'âge (0xB000) ; 0xF000 : tuée dès que la trame change. Tuée sous 0 (sauf en
 * apparition).
 * EN: Evolution of opacity xAlpha (AGO_C_ulFlagMaskAlpha field): fade-in (0x7000) then hold (0x8000) then
 * fade-out (0x3000); fade-outs at fixed speed or xFadeSpeed (0xC000), twinkling (0x9000), rise
 * (0xA000), decrease with age (0xB000); 0xF000: killed as soon as the frame changes. Killed below 0 (except
 * during fade-in). */
static void AGO_fn_vProcessAlpha(AGO_tdstPart *p_stPart, MTH_tdxReal *p_xFrame)
{
    ubiU32 ulFlags = p_stPart->ulFlags;

    switch (ulFlags & AGO_C_ulFlagMaskAlpha) {
    case AGO_C_ulAlphaHold:
        if (GLI_g_xCurrentTime - p_stPart->xBirthTime > p_stPart->xLifeParam)
            p_stPart->ulFlags = (ulFlags & ~AGO_C_ulFlagMaskAlpha) | 0x3000;
        break;
    case AGO_C_ulAlphaFadeIn: {
        MTH_tdxReal xAlpha = R3_FMA(350.0f, *p_xFrame, p_stPart->xAlpha);

        p_stPart->xAlpha = xAlpha;
        if (!(xAlpha < 255.0f)) {
            p_stPart->xAlpha = 255.0f;
            p_stPart->ulFlags = (p_stPart->ulFlags & ~AGO_C_ulFlagMaskAlpha) | AGO_C_ulAlphaHold;
            p_stPart->xBirthTime = GLI_g_xCurrentTime;
        }
        break;
    }
    case 0x1000:
        p_stPart->xAlpha = -R3_FMS(100.0f, *p_xFrame, p_stPart->xAlpha);
        break;
    case 0x2000:
        p_stPart->xAlpha = -R3_FMS(160.0f, *p_xFrame, p_stPart->xAlpha);
        break;
    case 0x3000:
        p_stPart->xAlpha = -R3_FMS(260.0f, *p_xFrame, p_stPart->xAlpha);
        break;
    case 0x4000:
        p_stPart->xAlpha = -R3_FMS(350.0f, *p_xFrame, p_stPart->xAlpha);
        break;
    case 0x5000:
        p_stPart->xAlpha = -R3_FMS(850.0f, *p_xFrame, p_stPart->xAlpha);
        break;
    case 0x6000:
        p_stPart->xAlpha = -R3_FMS(2500.0f, *p_xFrame, p_stPart->xAlpha);
        break;
    case 0xF000:
        if (p_stPart->ulTimeStamp != AGO_g_ulTimerPrevious) {
            p_stPart->ulFlags = ulFlags | AGO_C_ulFlagDead;
            p_stPart->xAlpha = 0.0f;
        }
        break;
    case 0x9000:
        p_stPart->xAlpha = AGO_fn_xRandomIn(100.0f, 155.0f);
        break;
    case 0xA000:
        p_stPart->xAlpha = R3_FMA(100.0f, *p_xFrame, p_stPart->xAlpha);
        break;
    case 0xB000:
        p_stPart->xAlpha =
            255.0f * (1.0f - (GLI_g_xCurrentTime - p_stPart->xBirthTime) / p_stPart->xLifeParam);
        break;
    case 0xC000:
        p_stPart->xAlpha = -R3_FMS(p_stPart->xFadeSpeed, *p_xFrame, p_stPart->xAlpha);
        break;
    default:
        break;
    }
    if (p_stPart->xAlpha < 0.0f && (p_stPart->ulFlags & AGO_C_ulFlagMaskAlpha) != AGO_C_ulAlphaFadeIn) {
        p_stPart->ulFlags = p_stPart->ulFlags | AGO_C_ulFlagDead;
        p_stPart->xAlpha = 0.0f;
    }
}

/* 0x14850 : fait avancer la particule ulIndex d'une trame (mouvement selon son type, éclaboussure au sol pour
 * les particules marquées AGO_C_ulFlagSpawnOnDeath1 quand un matériau de type 7 est connu, tailles, opacité) et
 * l'affiche si elle n'est pas morte
 * EN: advances particle ulIndex by one frame (movement according to its type, splash on the ground for
 * particles marked AGO_C_ulFlagSpawnOnDeath1 when a type 7 material is known, sizes, opacity) and
 * displays it if it is not dead */
void AGO_vProcessPart(ubiU32 ulIndex, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO_tdstPart *p_stPart = &AGO_g_a_stParts[ulIndex];
    ubiU32 ulFlags;

    if (AGO_M_ulType(p_stPart->ulFlags) <= 24)
        AGO_fn_vProcessMove(p_stPart, AGO_g_xFrameParam);

    /* éclaboussure : la particule descendue sous Z = xLifeParam devient une particule 0x10003100
     * EN: splash: the particle that has gone below Z = xLifeParam becomes a 0x10003100 particle */
    ulFlags = p_stPart->ulFlags;
    if ((ulFlags & AGO_C_ulFlagSpawnOnDeath1) && AGO_g_p_vType7Material != NULL
        && !(ulFlags & AGO_C_ulFlagSpawnOnDeath2) && !(p_stPart->stInitialPosition.xZ > p_stPart->xLifeParam)) {
        void *p_vMaterial = AGO_g_p_vType7Material;

        p_stPart->stInitialPosition.xZ = p_stPart->xLifeParam;
        p_stPart->ulFlags = 0x10003100u;
        p_stPart->xSize1 = 0.100000001f;
        p_stPart->xSize2 = 0.100000001f;
        p_stPart->xBirthTime = GLI_g_xCurrentTime;
        p_stPart->xAlpha = 250.0f;
        p_stPart->p_stMaterial = (AGO_tdstMaterial_ *)p_vMaterial;
    }
    AGO_fn_vProcessSize(p_stPart, AGO_g_xFrameParam);
    AGO_fn_vProcessAlpha(p_stPart, &AGO_g_xFrameParam);
    if (!(p_stPart->ulFlags & AGO_C_ulFlagDead))
        AGO_vDisplayPart(ulIndex, p_stVpt);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
MTH_tdxReal AGO_g_a2_xIconUV1[3];   /* données+0x28cc8 */
MTH_tdxReal AGO_g_a2_xIconUV2[3];   /* données+0x28cbc */
MTH_tdxReal AGO_g_a3_xType132Angles[3];   /* données+0x43ec */
AGO_tdstBitmap AGO_g_a_stBitmaps[20];   /* données+0x25eb8 */
AGO_tdstFootStep AGO_g_a_stFootSteps[AGO_C_ulMaxFootSteps];   /* données+0x20018 */
AGO_tdstGauge AGO_g_a_stGauges[40];   /* données+0x26138 */
AGO_tdstIcon AGO_g_a_stIcons[200];   /* données+0x266d8 */
AGO_tdstPart AGO_g_a_stParts[800];   /* données+0x28ce0 */
AGO_tdstTriangle AGO_g_a_stTriangles[AGO_C_ulMaxTriangles];   /* données+0x22008 */
ubiU32 AGO_g_bAGO2TypesRegistered;   /* données+0x25ea8 */
ubiU32 AGO_g_bDisplaying2D;   /* données+0x28c9c */
ubiU8 AGO_g_bKeepBitmapSurfaces = 0x1u;   /* données+0x43e8 */
ubiS32 AGO_g_bSpecialCharactersMode;   /* données+0x441c */
ubiS32 AGO_g_bTimeFrozen;   /* données+0x4420 */
ubiU32 AGO_g_bResetRates = 0x1u;   /* données+0xae38 */
ubiS8 AGO_g_bUseCustomIconUVs;   /* données+0x28cb8 */
HIE_tdstSuperObject *AGO_g_hParticleOwner;   /* données+0x16bb28 */
HIE_tdstSuperObject *AGO_g_hUnknown25eb0;   /* données+0x25eb0 */
ubiS32 AGO_g_lIconTextureState;   /* données+0x19a5f8 */
ubiS32 AGO_g_lNbLimitedParts;   /* données+0x28c84 */
void *AGO_g_p_vCustomIconMaterial;   /* données+0x28cac */
void *AGO_g_p_vLightSpriteMaterial;   /* données+0x215f8 */
void *AGO_g_p_vType7Material;   /* données+0x28cb0 */
void *AGO_g_p_vUnknown25eac;   /* données+0x25eac */
void *AGO_g_p_vUnknown28ca8;   /* données+0x28ca8 */
void *AGO_g_p_vUnknown429e8;   /* données+0x429e8 */
AGO_V4D AGO_g_stFogDirection;   /* données+0x25e88 */
AGO_V4D AGO_g_stFogPosition;   /* données+0x25e98 */
MTH3D_tdstVector AGO_g_stMainCharPosition;   /* données+0x28c70 */
MTH3D_tdstVector AGO_g_stMainCharPosition2;   /* données+0x28c58 */
MTH3D_tdstVector AGO_g_stMainCharPrevPosition;   /* données+0x28c64 */
MTH3D_tdstVector AGO_g_stWind = {-0x1.0000000000000p-1f, 0x1.0000000000000p-1f};   /* données+0xae2c */
ubiU8 AGO_g_ucCurrentViewportId;   /* données+0x1f0965 */
ubiU8 AGO_g_bMainCharPositionKnown;   /* données+0x28c7c */
ubiU8 AGO_g_bReducedParticles;   /* données+0x28c94 */
ubiU8 AGO_g_bLockSpecialCharactersMode;   /* données+0x28ca0 */
ubiU32 AGO_g_ulNbFootSteps;   /* données+0x20010 */
ubiU32 AGO_g_ulNbParts;   /* données+0x429e4 */
ubiU32 AGO_g_ulNbTriangles;   /* données+0x22004 */
ubiU32 AGO_g_ulTimerCurrent;   /* données+0x429f0 */
ubiU32 AGO_g_ulTimerPrevious;   /* données+0x429ec */
ubiU32 AGO_g_ulTriangleTimeStamp;   /* données+0x22000 */
ubiU32 AGO_g_ulNbLights;   /* données+0x21600 */
ubiU32 AGO_g_ulNbActiveLights;   /* données+0x21604 */
ubiU32 AGO_g_ulUnknown28c98;   /* données+0x28c98 */
ubiU32 AGO_g_ulUnknown28ca4;   /* données+0x28ca4 */
ubiU32 AGO_g_bOddFrame;   /* données+0x28cdc */
MTH_tdxReal AGO_g_xFrameParam;   /* données+0x28c88 */
MTH_tdxReal AGO_g_xFrozenTime;   /* données+0x4424 */
MTH_tdxReal AGO_g_xNextType10Time;   /* données+0x4404 */
MTH_tdxReal AGO_g_xNextType1204Time;   /* données+0x4408 */
MTH_tdxReal AGO_g_xNextType26Time;   /* données+0x4400 */
MTH_tdxReal AGO_g_xNextType27Time;   /* données+0x43fc */
MTH_tdxReal AGO_g_xNextType28Time;   /* données+0x4414 */
MTH_tdxReal AGO_g_xNextType31Time;   /* données+0x43f8 */
MTH_tdxReal AGO_g_xNextType67Time;   /* données+0x4410 */
MTH_tdxReal AGO_g_xNextType83Time;   /* données+0x440c */
MTH_tdxReal AGO_g_xType21Phase;   /* données+0x4418 */
MTH_tdxReal AGO_g_xLightOffSqrDistance;   /* données+0x215fc */
MTH_tdxReal AGO_g_xType7NextTime;   /* données+0x28c80 */
MTH_tdxReal AGO_g_xLastFrameTime;   /* données+0x28c8c */
MTH_tdxReal AGO_g_xCustomIconParam;   /* données+0x28cb4 */
MTH_tdxReal AGO_g_xStartFrameOffset;   /* données+0x28cd4 */
ubiS32 GAM_g_lFixClippingParam = -1;   /* données+0xae3c */
MTH_tdxReal GLI_g_xCurrentTime;   /* données+0x28c90 */
#endif /* R3_NATIVE */
