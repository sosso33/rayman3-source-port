/*
 * ago.c — module AGO : particules, triangles du monde et éléments 2D (images, icônes, jauges).
 * Globales : src/ago/globals.tsv. Structures : ago.h.
 */
#include "ago.h"

extern AGO_tdstPart AGO_g_a_stParts[];
extern ubiU32 AGO_g_ulNbParts;
extern ubiS32 AGO_g_lNbLimitedParts;
extern ubiU32 AGO_g_ulNbTriangles;
extern AGO_tdstBitmap AGO_g_a_stBitmaps[];
extern AGO_tdstGauge AGO_g_a_stGauges[];
extern AGO_tdstIcon AGO_g_a_stIcons[];
extern ubiS8 AGO_g_bUseCustomIconUVs;
extern MTH_tdxReal AGO_g_a2_xIconUV1[2];
extern MTH_tdxReal AGO_g_a2_xIconUV2[2];
extern ubiU8 AGO_g_ucCurrentViewportId;
extern ubiU32 AGO_g_bDisplaying2D;
extern MTH_tdxReal AGO_g_xFrameParam;
extern ubiU8 AGO_g_ucUnknown28c7c;
extern MTH_tdxReal AGO_g_xUnknown28c80;
extern MTH_tdxReal AGO_g_xUnknown28c8c;
extern ubiU8 AGO_g_ucUnknown28c94;
extern ubiU8 AGO_g_ucUnknown28ca0;
extern ubiU32 AGO_g_ulUnknown28ca4;
extern ubiU32 AGO_g_ulUnknown28ca8;
extern ubiU32 AGO_g_ulUnknown28cb0;
extern ubiU32 AGO_g_ulUnknown429e8;
extern ubiU32 AGO_g_ulNbFootSteps;
extern ubiU32 AGO_g_ulUnknown215f8;
extern MTH_tdxReal AGO_g_xUnknown215fc;
extern ubiU32 AGO_g_ulUnknown21600;
extern ubiU32 AGO_g_ulUnknown21604;
extern ubiU8 AGO_g_bKeepBitmapSurfaces;
extern ubiU32 AGO_g_bUnknownae38;

/* Numéro de fenêtre rangé dans un élément 2D : 0 (toutes ?) devient 255, sinon numéro - 1 */
static ubiU8 AGO_fn_ucViewportCode(int iViewport)
{
    return iViewport != 0 ? (ubiU8)(iViewport - 1) : AGO_C_ucAllViewports;
}

/* 0x180a0 : retire les particules marquées mortes en tassant le tableau (ordre conservé) */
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
            /* copie mot à mot (l'original copie par lwz/lfs/lfd, sans interprétation des valeurs) */
            for (w = 0; w < sizeof(AGO_tdstPart) / 4; w++)
                R3_CopyWord((ubiU32 *)p_stDst + w, (ubiU32 *)p_stSrc + w);
        }
        p_stDst++;
    }
    AGO_g_ulNbParts -= ulNbRemoved;
}

/* 0xae90 : pour les démos, tue les particules de type 17 puis les retire */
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

/* Coordonnée en pixels : pourcentage de la taille de la fenêtre + origine */
static ubiU32 AGO_fn_ulPercentToPixel(float xSize, float xPercent, float xOrigin)
{
    return (ubiU32)R3_FloatToS32(R3_FMA(xSize, xPercent / AGO_C_xPercentScale, xOrigin));
}

/* 0x176a0 : copie dans le tampon arrière les images de la fenêtre courante (de la 20e à la 1re) */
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

/* 0x17880 : affiche icônes, jauges (partie pleine puis partie vide) et textes */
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
                /* jauge horizontale : remplie de gauche à droite */
                xLimit = xX1 + ((xX2 - xX1) * p_stGauge->xPercent) / AGO_C_xPercentScale;
                GLI_vSetGlobalAlpha((float)p_stGauge->lAlpha);
                GLI_vDraw2DSpriteWithPercent(p_stVpt, p_stGauge->xX1, p_stGauge->xY1, xLimit, p_stGauge->xY2,
                                             p_stGauge->p_stFullMaterial);
                if (p_stGauge->xPercent < AGO_C_xPercentScale)
                    GLI_vDraw2DSpriteWithPercent(p_stVpt, xLimit, p_stGauge->xY1, p_stGauge->xX2, p_stGauge->xY2,
                                                 p_stGauge->p_stEmptyMaterial);
            } else {
                /* jauge verticale : remplie de bas en haut */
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

/* 0x17c10 : définit une image (l'ancienne surface est libérée) */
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

/* 0x17ed0 : définit une icône (UV imposées une fois par AGO_g_bUseCustomIconUVs, sinon toute la texture) */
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

/* 0x18000 : définit une jauge */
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
 * n'avance qu'en fin de tour) ; une particule morte en j - 1 fait renvoyer j. */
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

/* 0x18ac0 : remise à zéro de tout le module (particules, éléments 2D, AGO2, AGO3) */
void AGO_vInit(void)
{
    int i;

    AGO_g_ulNbParts = 0;
    AGO_g_ucUnknown28ca0 = 0;
    AGO_g_ulNbFootSteps = 0;
    AGO_g_xUnknown28c8c = 0.0f;
    AGO_g_lNbLimitedParts = 0;
    AGO_g_bUnknownae38 = 1;
    AGO_g_ulUnknown28cb0 = 0;
    AGO_g_ulUnknown28ca8 = 0;
    AGO_g_ulUnknown28ca4 = 0;
    AGO_g_xUnknown28c80 = 0.0f;
    AGO_g_ucUnknown28c94 = 0;
    AGO_g_ulUnknown429e8 = 0;
    AGO_g_ucUnknown28c7c = 0;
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
    AGO_g_ulUnknown21604 = 0;
    AGO_g_ulUnknown21600 = 0;
    AGO_g_xUnknown215fc = 4.0f;
    AGO_g_ulUnknown215f8 = 0;
    GLI_vDesinitLifeBars();
    GLI_vDesinitBigBossLifeBars();
}

/* 0x18d20 : position (translation de la matrice globale) du premier personnage principal.
 * Fonction sans résultat dans l'original, mais elle laisse la matrice dans r3, que le banc compare : on la rend. */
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
 * ===================================================================================================== */
#include "../platform/r3_port.h"

void AGO_Define_OrthogonalVectorsV1Flat(MTH3D_tdstVector *p_stV1, MTH3D_tdstVector *p_stV2,
                                        MTH3D_tdstVector *p_stV3);
void AGO_Define_OrthogonalVectors(MTH3D_tdstVector *p_stV1, MTH3D_tdstVector *p_stV2, MTH3D_tdstVector *p_stV3);

/* V2 = (xA, xB, xC) normé (norme au carré xNorm2), V3 = V1 ^ V2 (V1 relu à chaque composante, comme
 * l'original : V3 peut être V1) */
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

/* 0xb390 — V2 horizontal (perpendiculaire à V1 dans le plan XY), V3 = V1 ^ V2 */
void AGO_Define_OrthogonalVectorsV1Flat(MTH3D_tdstVector *p_stV1, MTH3D_tdstVector *p_stV2,
                                        MTH3D_tdstVector *p_stV3)
{
    MTH_tdxReal xX = p_stV1->xX;
    MTH_tdxReal xMinusY = -p_stV1->xY;

    AGO_fn_vFinishOrthogonalVectors(p_stV1, p_stV2, p_stV3, xMinusY, xX, 0.0f,
                                    0.0f + R3_FMA(xMinusY, xMinusY, xX * xX));
}

/* 0xb4f0 — V2 perpendiculaire à V1, choisi parmi (-y, x, 0), (0, -z, y), (-z, 0, x) : le plus long */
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
