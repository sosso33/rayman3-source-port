/*
 * ago.c — module AGO : particules, triangles du monde et éléments 2D (images, icônes, jauges).
 * Globales : src/ago/globals.tsv. Structures : ago.h.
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
extern MTH_tdxReal AGO_g_a2_xIconUV1[3];   /* (le 3e réel n'est écrit que par AGO_vAddParticle, type 50) */
extern MTH_tdxReal AGO_g_a2_xIconUV2[3];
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
extern void *AGO_g_p_vType7Material;
extern ubiU32 AGO_g_ulUnknown429e8;
extern ubiU32 AGO_g_ulNbFootSteps;
extern void *AGO_g_p_vLightSpriteMaterial;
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
    AGO_g_p_vType7Material = NULL;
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
    AGO_g_p_vLightSpriteMaterial = NULL;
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

/* ===================================================================================================== *
 * Vague 5 : icônes posées par le code (hors IA) et leur affichage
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
ubiU32 AGO3_DisplayDigitalScore(GLD_tdstViewportAttributes *p_stVpt);

/* Partie commune d'AddIcone et AddIconeWithUVs : position, matériau, opacité, toutes fenêtres ; éteinte si y2 < 0 */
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
 * nulle) */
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

/* 0x17cf0 : même chose avec les coordonnées de texture des deux coins */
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
 * GAM_g_lFixClippingParam), puis barres de vie et score. Résultat : celui de l'affichage du score. */
ubiU32 AGO_vDisplayIcones(GLD_tdstViewportAttributes *p_stVpt)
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
    return AGO3_DisplayDigitalScore(p_stVpt);
}

/* ===================================================================================================== *
 * Vague 5 : triangles du monde
 * ===================================================================================================== */

#define AGO_C_ulTriangleFlagFade 2u           /* le triangle s'éteint au fil de sa durée de vie */
#define AGO_C_ulTriangleFlagDead 0x80000000u  /* durée de vie écoulée : retiré après l'affichage */

extern AGO_tdstTriangle AGO_g_a_stTriangles[AGO_C_ulMaxTriangles];
extern ubiU32 AGO_g_ulTriangleTimeStamp;
void GLI_vDisplayWorldTriangle(GLD_tdstViewportAttributes *p_stVpt, float (*p_a3_xPoints)[3],
                               float (*p_a2_xParams)[2], void *p_vMaterial);

/* 0xaf40 : avance la date, affiche chaque triangle (opacité décroissante s'il s'éteint ; ulParam7 = durée de vie),
 * puis retire ceux dont la durée de vie est écoulée */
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
 * ===================================================================================================== */

#define AGO_C_xRandMax 32767.0f

AGO_tdstPart *AGO_vCreatePart(ubiU32 ulType, float *p_xPos1, float *p_xPos2, float xSize1, float xSize2,
                              float xSize3, void *p_vMaterial);

/* Base + amplitude × hasard */
static MTH_tdxReal AGO_fn_xRandomIn(MTH_tdxReal xBase, MTH_tdxReal xRange)
{
    MTH_tdxReal xRandom = (MTH_tdxReal)rand();

    return xBase + xRange * xRandom / AGO_C_xRandMax;
}

/* Copie mot à mot d'un vecteur */
static void AGO_fn_vCopyVector(MTH3D_tdstVector *p_stDst, const MTH3D_tdstVector *p_stSrc)
{
    R3_CopyWord(&p_stDst->xX, &p_stSrc->xX);
    R3_CopyWord(&p_stDst->xY, &p_stSrc->xY);
    R3_CopyWord(&p_stDst->xZ, &p_stSrc->xZ);
}

/* 0x13380 : type 12, vers le haut, taille 0,1 à 0,15 */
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

/* 0x11550 : particule 0x3000c703 (type 3) ; p_stVec->xZ et les UV d'icône personnalisées règlent son extinction */
void CreateType13AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH3D_tdstVector stPos, stVec;
    MTH_tdxReal xV1, xVecZ;
    AGO_tdstPart *p_stPart;

    /* sans UV personnalisées, UV1 = (1, p_stVec->xZ) sert de réglage */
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
        p_stPart->xParam70 = R3_FMA(xSize, xSpeed, 255.0f);
    }
}

/* 0x134b0 : xSize particules 0x6000 réparties sur le segment, décalées d'une phase qui avance avec le temps */
void CreateType21AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stEnd, void *p_vMaterial, float xSize)
{
    extern MTH_tdxReal AGO_g_xType21Phase;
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
            p_stPart->xParam70 = 400.0f;
    }
    xPhase = R3_FMA(6.12345600f, AGO_g_xFrameParam, AGO_g_xType21Phase);
    AGO_g_xType21Phase = xPhase;
    while (!(xPhase < 1.0f))
        xPhase = xPhase - 1.0f;
    AGO_g_xType21Phase = xPhase;
}

/* 0x14160 : trois particules 0x5400 tirées sur le segment (de 5 à 95 %), vers p_stEnd, taille 0,2 à 1 */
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
 * relevées de 0,2 ; rien si cette direction est presque nulle */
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
    /* (xPerpY, -xPerpX) : perpendiculaire horizontale */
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

/* 0x13670 : huit particules 0x3009 projetées le long de p_stVec (durée d'animation tirée à chaque fois) */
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

/* 0x12650 : dix particules 0x10001 en éventail horizontal aléatoire, taille 1 à 3 */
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

/* 0x13d70 : dix éclats 0x21001 projetés au hasard (vers le haut), sauf si AGO_g_ucUnknown28c94 est posé ;
 * leur première taille est la hauteur du point de départ (sic) */
void CreateType60AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH3D_tdstVector stPos, stSpeed;
    ubiS32 i;

    (void)xSize;
    if ((ubiS8)AGO_g_ucUnknown28c94 != 0)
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
 * décalage + bruit de -0,2 à 0,2 ; le décalage est le vecteur rangé en AGO_g_a2_xIconUV1 (trois réels lus) */
void CreateType52AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    MTH3D_tdstVector stPos, stSpeed;
    MTH_tdxReal *p_xPos = &stPos.xX, *p_xSpeed = &stSpeed.xX;
    MTH_tdxReal *p_xSrc = &p_stPos->xX, *p_xVec = &p_stVec->xX;
    MTH_tdxReal *p_xOffset = AGO_g_a2_xIconUV1;  /* vecteur de trois réels (supposé) */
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

/* 0x13b20 : dix particules 0x10003 en éventail horizontal aléatoire (plus petites si AGO_g_ucUnknown28c94 est
 * posé) */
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
        if ((ubiS8)AGO_g_ucUnknown28c94 != 0)
            xSize1 = AGO_fn_xRandomIn(0.200000003f, 0.800000012f);
        else
            xSize1 = AGO_fn_xRandomIn(1.0f, 2.0f);
        AGO_vCreatePart(0x10003, &stPos.xX, &stDir.xX, xSize1, xSize2, xSize2, p_vMaterial);
    }
}

/* 0x11040 : couronne de (int)xSize particules 0xc703 (rayon p_stVec->xX) ; réglages pris dans les vecteurs
 * AGO_g_a2_xIconUV1/2 (trois réels chacun ; valeurs par défaut posées sans UV personnalisées) */
void CreateType18AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    extern MTH_tdxReal AGO_g_xUnknown28cb4;
    MTH_tdxReal *p_xSet1 = AGO_g_a2_xIconUV1;  /* durée d'animation, écart, échelle de vitesse (supposé) */
    MTH_tdxReal *p_xSet2 = AGO_g_a2_xIconUV2;  /* 255 / extinction, paramètre 0x70, vitesse verticale */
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
        AGO_g_xUnknown28cb4 = 0.0f;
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
            p_stPart->xParam5c = AGO_g_xUnknown28cb4;
            p_stPart->xParam60 = AGO_g_xUnknown28cb4;
            p_stPart->xParam70 = p_xSet2[1];
            p_stPart->xFadeSpeed = 255.0f / p_xSet2[0];
        }
    }
}

/* 0x13890 : une particule 0x4000000a partie de p_stEnd, lancée dans une direction tirée au hasard sur le cercle
 * perpendiculaire à (p_stPos - p_stEnd), à la vitesse xSize ; arrivée p_stPos */
void CreateType35AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stEnd, void *p_vMaterial, float xSize)
{
    extern ubiU32 AGO_g_ulUnknown28cdc;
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
    if (xSqNorm < 1.0f && AGO_g_ulUnknown28cdc != 0)
        xScale = xSqNorm * xSize;
    else
        xScale = xSize * (1.0f / (MTH_tdxReal)sqrt(xSqNorm));
    stStart.xX = R3_FMA(xScale, stDir.xX, p_stEnd->xX);
    stStart.xY = R3_FMA(xScale, stDir.xY, p_stEnd->xY);
    stStart.xZ = R3_FMA(xScale, stDir.xZ, p_stEnd->xZ);
    AGO_fn_vCopyVector(&stTarget, p_stPos);
    AGO_vCreatePart(0x4000000au, &stStart.xX, &stTarget.xX, 2.0f, 0.899999976f, 0.899999976f, p_vMaterial);
}

/* 0x12360 : deux particules 23 autour de la position (±20 en X et Y, 2,2 à 6,6 au-dessus) */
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
            p_stPart->ulParam4c = (ubiU32)(uintptr_t)AGO_g_p_vCustomIconMaterial; /* (champ de 32 bits) */
            p_stPart->xParam3c = AGO_fn_xRandomIn(120.0f, 80.0f);
            p_stPart->xParam40 = 1.0f;
            p_stPart->xParam44 = AGO_fn_xRandomIn(50.0f, 100.0f);
            p_stPart->xParam70 = 5.0f;
        }
    }
}

/* 0x12050 : une particule 0x4016 près de la position, qui est elle-même déplacée au hasard (X : -8 à 2,
 * Y : -2 à 8) */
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
        p_stPart->xParam70 = 200.0f;
        p_stPart->xParam5c = 1.0f;
        p_stPart->xParam58 = AGO_fn_xRandomIn(50.0f, 80.0f);
        p_stPart->xParam3c = stSpeed.xX;
        p_stPart->xParam40 = 20.0f;
    }
}

/* ---- créateurs à cadence limitée ---- */

extern ubiU32 AGO_g_ulTimerCurrent;
extern ubiU32 AGO_g_ulTimerPrevious;
extern ubiS32 AGO_g_bTimeFrozen;
extern MTH_tdxReal AGO_g_xFrozenTime;
extern MTH_tdxReal AGO_g_xNextType1204Time;
extern MTH_tdxReal AGO_g_xNextType83Time;
extern MTH_tdxReal GLI_g_xCurrentTime;
extern ubiU32 HIE_g_ulFakeInstanceCondition;

/* Heure courante en secondes (rangée dans GLI_g_xCurrentTime). Pendant l'affichage des fausses instances, l'heure
 * est gardée pour être reprise telle quelle au calcul suivant. */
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
 * remise à l'heure courante si elle est nulle ou si AGO_g_bUnknownae38 est posé */
static ACP_tdxBool AGO_fn_bTimeGate(MTH_tdxReal *p_xNext, MTH_tdxReal xTime, MTH_tdxReal xPeriod)
{
    if (AGO_g_bUnknownae38 != 0 || *p_xNext == 0.0f)
        *p_xNext = xTime;
    if (*p_xNext > xTime)
        return 0;
    *p_xNext = xPeriod + xTime;
    return 1;
}

/* 0x11d20 : toutes les 0,5 s, une particule 0x3014 en X, Y de la position, mais à un Z absolu tiré entre 0 et
 * 0,3 (sic : le Z de la position est remplacé, pas décalé) */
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
        p_stPart->ulParam4c = (ubiU32)(uintptr_t)AGO_g_p_vCustomIconMaterial; /* (champ de 32 bits) */
        p_stPart->xParam3c = stSpeed.xX;
        p_stPart->xParam40 = 40.0f;
    }
}

/* 0x12800 : toutes les 0,05 s, une particule 0x87007 près de p_stPos + 5 × p_stVec (4 plus bas) */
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

/* 0x12bb0 : toutes les 0,05 s, une particule 0xa700b près de p_stPos + 8 × p_stVec (de -10 à -8 plus bas) */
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

/* 0x12fa0 : toutes les 0,05 s, une particule 0x8700b près de p_stPos + 8 × p_stVec (de -5 à -4 plus bas) */
void CreateType28AGO(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial, float xSize)
{
    extern MTH_tdxReal AGO_g_xNextType28Time;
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

/* Une particule 0x1103 de CreateType5AGO : durée d'animation de 0,7 à 2, position et direction données */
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

/* 0x14520 : quatre particules 0x1103 en gerbe autour de la position (relevée de 0,6 : p_stPos est modifié) */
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

/* ==== Vague 7 (lot fx) ================================================================================== */

extern AGO_tdstFootStep AGO_g_a_stFootSteps[AGO_C_ulMaxFootSteps];

/* 0xaa70 : nouvelle trace de pas en p_xPosition, sur un sol de normale p_xNormal, dans la direction stDirection.
 * Tableau plein : la trace la plus effacée est remplacée (le compte n'est comparé qu'à 100 exactement).
 * Côté = normale ^ direction ; la normale rangée devient côté ^ direction, orientée du côté de la normale. */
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
extern MTH4D_tdstVector LUM_g_a_stLightPositions[];   /* LUM_tdstLightPosition (16 octets : position) */
extern ubiS32 AGO_g_lIconTextureState;

void GLI_vRemoveLights(void);
ubiU8 EngineIsFrozen(void);
float GLI_vGetGlobalAlpha(void);
void GLI_vEndWorldSprites(void);
void GLI_vDrawWorldOrthoPlanarSprite(float *p_fPoint, void *p_vMaterial, float fSizeX, float fSizeY,
                                     GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulParam, MTH3D_tdstVector *p_stAxis1,
                                     MTH3D_tdstVector *p_stAxis2);
void GLI_v_DisplayTobies(GLD_tdstViewportAttributes *p_stVpt);
void AGO2_vDisplayAllParts(GLD_tdstViewportAttributes *p_stVpt);
void AGO3_vDisplayAll(GLD_tdstViewportAttributes *p_stVpt);
void AGO_vDisplayTriangles(GLD_tdstViewportAttributes *p_stVpt);
void AGO_vDisplayPart(ubiU32 ulIndex, GLD_tdstViewportAttributes *p_stVpt);

#define AGO_C_xFootStepSize 0.75f
#define AGO_C_xLightSpriteSize 1.0f
#define AGO_C_xMaxAlpha 255.0f
#define AGO_C_ulNoGroup 0xffffffffu

/* 0x16b00 : réaffiche tout sans rien faire avancer : traces de pas, AGO2, AGO3, « tobies », sprites des lumières,
 * puis les particules groupe par groupe (dans l'ordre de la première particule non affichée de chaque groupe), et les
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

    if (AGO_g_ulUnknown21600 != 0) {
        GLI_vSetGlobalAlpha(AGO_C_xMaxAlpha);
        for (i = 0; i < AGO_g_ulUnknown21600; i++)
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
    AGO_g_bUnknownae38 = 0;
}

extern MTH3D_tdstVector AGO_g_stMainCharPosition;
extern ubiU32 AGO_g_ulUnknown28cdc;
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
void AGO3_vProcessAll(void);
void AGO_vProcessPart(ubiU32 ulIndex, GLD_tdstViewportAttributes *p_stVpt);
void AGO_vAddParticle(ubiU32 ulType, MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial,
                      float xSize);


#define AGO_C_xMaxFrameLength 0.0833333358f   /* durée de trame au-delà de laquelle on prend 1/60 s */
#define AGO_C_xDefaultFrameLength 0.0166666675f
#define AGO_C_xFootStepFadeSpeed 0.00999999978f
#define AGO_C_ucRandomFogPeriod 10
#define AGO_C_ulFlagLifeTime 0x00010000u      /* tuée quand l'âge dépasse xUnknown68 */
#define AGO_C_ulFlagCountDown 0x00200000u     /* xUnknown68 décrémenté de 1 à chaque trame, tuée sous 0 */
#define AGO_C_ulFlagKillAboveZ 0x00040000u    /* tuée quand Z initial > xUnknown68 (supposé) */
#define AGO_C_ulFlagKillBelowZ 0x00100000u    /* tuée quand Z initial < xUnknown68 (supposé) */
#define AGO_C_ulFlagNoDrawingWorldSprite 0x04000000u
#define AGO_C_ulFlagNoWorldSpriteFlag 0x00400000u
#define AGO_C_ulFlagSpawnOnDeath1 0x00020000u /* les deux : une particule 68 peut naître à la mort (supposé) */
#define AGO_C_ulFlagSpawnOnDeath2 0x00080000u
#define AGO_C_ulTypeFixedFrameScale 12
#define AGO_C_ulTypeSpawnedOnDeath 68
#define AGO_C_xSpawnChanceMin (-6.0f)         /* -6 + 7 × hasard : une chance sur 7 d'être positif */
#define AGO_C_xSpawnChanceRange 7.0f
#define AGO_C_xRandMax 32767.0f

/* Position (translation de la matrice globale) du premier perso principal */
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
 * triangles */
void AGO_vProcessAllParts(GLD_tdstViewportAttributes *p_stVpt)
{
    MTH3D_tdstVector stPos;
    MTH_tdxReal xTime, xSavedAlpha, xFade;
    ubiU8 ucOnlySpecial;
    ubiU32 i;

    if (AGO_g_ucUnknown28c7c == 0) {
        AGO_g_ucUnknown28c7c = 1;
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

    /* heure et durée de trame (nulle en pause, bornée) */
    xTime = AGO_fn_xUpdateCurrentTime();
    if (AGO_g_xUnknown28c8c == 0.0f) {
        AGO_g_xFrameParam = 0.0f;
        AGO_g_xUnknown28c8c = xTime;
    } else if (fn_bIsEngineInPause() != 0 || EngineIsFrozen() != 0) {
        AGO_g_xFrameParam = 0.0f;
        GLI_g_xCurrentTime = AGO_g_xUnknown28c8c;
    } else {
        MTH_tdxReal xNow = GLI_g_xCurrentTime;

        AGO_g_xFrameParam = xNow - AGO_g_xUnknown28c8c;
        AGO_g_xUnknown28c8c = xNow;
    }
    if (AGO_g_xFrameParam > AGO_C_xMaxFrameLength)
        AGO_g_xFrameParam = AGO_C_xDefaultFrameLength;
    if (AGO_g_xFrameParam < 0.0f)
        AGO_g_xFrameParam = 0.0f;

    /* passage au mode « seulement les persos spéciaux » (ou retour) : toutes les particules disparaissent */
    ucOnlySpecial = SCT_g_bOnlySpecialCharacters;
    if (ucOnlySpecial != 0 && AGO_g_bSpecialCharactersMode == 0 && AGO_g_ucUnknown28ca0 == 0) {
        AGO_g_bSpecialCharactersMode = 1;
        AGO_g_ulNbParts = 0;
        AGO_g_lNbLimitedParts = 0;
    } else if (ucOnlySpecial == 0 && AGO_g_bSpecialCharactersMode != 0 && AGO_g_ucUnknown28ca0 == 0) {
        AGO_g_bSpecialCharactersMode = 0;
        AGO_g_ulNbParts = 0;
        AGO_g_lNbLimitedParts = 0;
    }
    if (GLI_g_bRandomFog != 0) {
        GLI_g_bRandomFog = (ubiS8)(GLI_g_bRandomFog + 1);
        if (GLI_g_bRandomFog == AGO_C_ucRandomFogPeriod)
            GLI_g_bRandomFog = 0;
    }

    /* traces de pas */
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
    AGO2_vProcessAllParts();
    AGO_g_lIconTextureState = 0;
    AGO2_vDisplayAllParts(p_stVpt);
    AGO3_vBurryDiedParts();
    AGO3_vProcessAll();
    AGO_g_lIconTextureState = 0;
    AGO3_vDisplayAll(p_stVpt);
    GLI_v_DisplayTobies(p_stVpt);
    GLI_vEndWorldSprites();
    if (AGO_g_ulUnknown21600 != 0) {
        GLI_vSetGlobalAlpha(AGO_C_xMaxAlpha);
        for (i = 0; i < AGO_g_ulUnknown21600; i++)
            if (LUM_g_a_cLightActive[i] != 0)
                GLI_vDrawWorldSprite(&LUM_g_a_stLightPositions[i].xX, AGO_g_p_vLightSpriteMaterial,
                                     AGO_C_xLightSpriteSize, AGO_C_xLightSpriteSize, p_stVpt, 1);
        GLI_vEndWorldSprites();
    }
    if (AGO_g_ulNbParts == 0) {
        AGO_vDisplayTriangles(p_stVpt);
        return;
    }

    /* mort des particules */
    AGO_g_ulUnknown28cdc = AGO_g_ulUnknown28cdc == 0;
    xSavedAlpha = GLI_vGetGlobalAlpha();
    GLI_g_bWorldSpriteFlag = 1;
    for (i = 0; i < AGO_g_ulNbParts; i++) {
        AGO_tdstPart *p_stPart = &AGO_g_a_stParts[i];
        ubiU32 ulFlags = p_stPart->ulFlags;
        ubiU8 bKill = 0;
        ubiU8 ucResult;

        if (ulFlags & AGO_C_ulFlagLifeTime) {
            if (GLI_g_xCurrentTime - p_stPart->xBirthTime > p_stPart->xUnknown68)
                bKill = 1;
        } else if (ulFlags & AGO_C_ulFlagCountDown) {
            p_stPart->xUnknown68 = p_stPart->xUnknown68 - 1.0f;
            if (p_stPart->xUnknown68 < 0.0f)
                bKill = 1;
        }
        if (ulFlags & AGO_C_ulFlagKillAboveZ) {
            if (p_stPart->stInitialPosition.xZ > p_stPart->xUnknown68)
                bKill = 1;
        } else if (ulFlags & AGO_C_ulFlagKillBelowZ) {
            if (p_stPart->stInitialPosition.xZ < p_stPart->xUnknown68)
                bKill = 1;
        }
        if (!(p_stPart->xParam70 > 0.0f))
            bKill = 1;
        GLI_g_ucWorldSpriteResult = 0;
        if ((p_stPart->ulFlags & AGO_C_ulFlagNoDrawingWorldSprite) == 0)
            GLI_g_bDrawingWorldSprite = 1;
        GLI_g_xFrameLengthScale =
            AGO_M_ulType(p_stPart->ulFlags) == AGO_C_ulTypeFixedFrameScale ? 1.0f : p_stPart->xParam58;
        GLI_g_bWorldSpriteFlag = (p_stPart->ulFlags & AGO_C_ulFlagNoWorldSpriteFlag) == 0;
        GLI_g_xWorldSpriteParam = (MTH_tdxReal)p_stPart->ulUnknown04;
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

    /* traitement et affichage groupe par groupe */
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
    AGO_g_bUnknownae38 = 0;
}

/* ==== Vague 9 : AGO_vAddParticle ======================================================================== */

extern ubiU32 AGO_g_bAGO2TypesRegistered;
extern MTH_tdxReal AGO_g_xUnknown28cd4;
extern MTH_tdxReal AGO_g_xNextType10Time;
extern MTH_tdxReal AGO_g_xNextType26Time;
extern MTH_tdxReal AGO_g_xNextType27Time;
extern MTH_tdxReal AGO_g_xNextType31Time;
extern void *AGO_g_p_vCustomIconMaterial;
extern MTH_tdxReal AGO_g_xUnknown28cb4;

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

#define AGO_C_ulAGO3TypeOffset 10000          /* types AGO3 : ulType - 10000 */
#define AGO_C_ulTypeCustomUVs 50              /* range les UV (et la taille) de la prochaine icône */
#define AGO_C_ulLastSwitchType 67             /* au-delà : AGO_vAddParticleContd */
#define AGO_C_xMaxSpeedX 300.0f               /* types 7 et 32 : premier réel ramené à 250 au-delà */
#define AGO_C_xClampedSpeedX 250.0f
#define AGO_C_xType27MaxSize 7.0f
#define AGO_C_xType48SizeLimit 9.0f
#define AGO_C_xMinSquaredLength 0.0010000000474974513f

/* Types créés même moteur figé ou en pause */
static ACP_tdxBool AGO_fn_bAlwaysCreated(ubiU32 ulType)
{
    return ulType == 110 || ulType == 125 || ulType == 120 || ulType == 50 || ulType == 4600 || ulType == 4601;
}

/* Type 7 : toutes les 0,2 s (sans AGO_g_bUnknownae38), une particule 0x10003100 (ou 0x10003300) le long de stVec.
 * Rend 0 si la cadence n'est pas atteinte. */
static ACP_tdxBool AGO_fn_bAddType7(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial)
{
    MTH_tdxReal xTime;

    AGO_g_p_vType7Material = p_vMaterial;
    xTime = AGO_fn_xUpdateCurrentTime();
    if (0.0f == AGO_g_xUnknown28c80)
        AGO_g_xUnknown28c80 = xTime;
    if (AGO_g_xUnknown28c80 > xTime)
        return 0;
    AGO_g_xUnknown28c80 = 0.200000003f + xTime;
    if (p_stVec->xX > AGO_C_xMaxSpeedX)
        p_stVec->xX = AGO_C_xClampedSpeedX;
    AGO_vCreatePart(AGO_g_ucUnknown28c94 != 0 ? 0x10003100u : 0x10003300u, &p_stPos->xX, &p_stVec->xX, p_stVec->xX,
                    p_stVec->xZ, p_stVec->xZ, p_vMaterial);
    return 1;
}

/* Type 9 : une particule 0x4500 puis huit 0x3001 projetées vers le haut */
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

/* Type 11 : (int) p_stVec->xY particules 0x3303 en cercle de rayon p_stVec->xX autour de p_stPos */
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

/* Types 19 et 20 : p_stVec normé (en place) si sa norme dépasse 0,03 ; une particule ulPartType le long de lui */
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
 * d'abord, est aussitôt remplacée par la position d'origine tirée au hasard ; stVec devient cette position) */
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
 * = maintenant + 0 à 0,5 s */
static ACP_tdxBool AGO_fn_bRandomTimeGate(MTH_tdxReal *p_xNext)
{
    MTH_tdxReal xTime = AGO_fn_xUpdateCurrentTime();

    if (AGO_g_bUnknownae38 != 0 || 0.0f == *p_xNext)
        *p_xNext = xTime;
    if (*p_xNext > xTime)
        return 0;
    *p_xNext = AGO_fn_xRandomIn(GLI_g_xCurrentTime, 0.5f);
    return 1;
}

/* Types 26 et 27 : trois particules ulPartType en colonne (taille 0,02 à 0,1) ; bLimited : seulement sous Z = xSize */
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

/* Type 29 : une particule 0x87007 près de p_stPos + 8 × p_stVec */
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

/* Type 30 : une particule 0x4500 puis (int) xSize particules 0x3001 */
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

/* Type 42 : une particule 0x103 tirée autour de la position */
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

/* Type 45 : neuf particules 0x2501 projetées (amplitudes proportionnelles à xSize) */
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

/* Type 46 : deux particules 0x100 (la seconde déplacée au hasard en X puis en Y) */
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

/* Type 55 : (int) p_stVec->xY + 1 particules 0x3003 de direction tirée (taille p_stVec->xX) */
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

/* 0xe860 : crée une particule (ou un groupe) du type ulType en p_stPos, de vecteur p_stVec. Types ≥ 10000 : AGO3 ;
 * au-delà de 67 : AGO_vAddParticleContd. Moteur figé ou en pause, seuls quelques types sont créés. Le type 50 range
 * les UV et la taille de la prochaine icône ; tout autre type (sauf cadence non atteinte) efface ce réglage. */
void AGO_vAddParticle(ubiU32 ulType, MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial,
                      float xSize)
{
    MTH3D_tdstVector stPos, stVec, stA, stB;
    AGO_tdstPart *p_stPart;

    GLI_g_xFrameLengthScale = 1.0f;
    AGO_g_xUnknown28cd4 = 0.0f;
    if (AGO_g_bAGO2TypesRegistered == 0) {
        AGO_g_bAGO2TypesRegistered = 1;
        AGO2_vFirstInitAndRegisterAGO2Types();
    }
    if (ulType >= AGO_C_ulAGO3TypeOffset) {
        if (AGO_g_bUseCustomIconUVs != 0) {
            AGO3_vAddPart(ulType - AGO_C_ulAGO3TypeOffset, p_stPos, p_stVec, p_vMaterial, xSize,
                          (MTH3D_tdstVector *)AGO_g_a2_xIconUV1, (MTH3D_tdstVector *)AGO_g_a2_xIconUV2,
                          AGO_g_p_vCustomIconMaterial, AGO_g_xUnknown28cb4);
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
            p_stPart->xParam70 = 300.0f;
        break;
    case 50:
        /* UV de la prochaine icône (trois réels chacune) : position et vecteur ; taille et matériau */
        ((MTH3D_tdstVector *)AGO_g_a2_xIconUV1)->xX = stPos.xX;
        ((MTH3D_tdstVector *)AGO_g_a2_xIconUV1)->xY = stPos.xY;
        ((MTH3D_tdstVector *)AGO_g_a2_xIconUV1)->xZ = stPos.xZ;
        ((MTH3D_tdstVector *)AGO_g_a2_xIconUV2)->xX = stVec.xX;
        ((MTH3D_tdstVector *)AGO_g_a2_xIconUV2)->xY = stVec.xY;
        ((MTH3D_tdstVector *)AGO_g_a2_xIconUV2)->xZ = stVec.xZ;
        AGO_g_xUnknown28cb4 = xSize;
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

/* ==== Vague 9 : AGO_vProcessPart ======================================================================== */

/* Dans AGO_vProcessPart, stInitialPosition sert de position courante (affichée) ; stSpeed de vitesse (ou, types 10
 * et 14, de position visée) ; stPosition d'origine (types 6 et 12) ou de déplacement par trame (type 18) */
#define AGO_C_ulFlagMaskSize 0x00000F00u      /* évolution des tailles xSize1 et xSize2 */
#define AGO_C_ulFlagMaskAlpha 0x0000F000u     /* évolution de xParam70 (opacité, supposé) */
#define AGO_C_ulAlphaFadeIn 0x7000u           /* jusqu'à 255, puis 0x8000 */
#define AGO_C_ulAlphaHold 0x8000u             /* jusqu'à ce que l'âge dépasse xUnknown68, puis 0x3000 */
#define AGO_C_xGravity (-9.81000042f)
#define AGO_C_xMinSize 0.00999999978f
void AGO_vDisplayPart(ubiU32 ulIndex, GLD_tdstViewportAttributes *p_stVpt);

static void AGO_fn_vKill(AGO_tdstPart *p_stPart)
{
    p_stPart->ulFlags = p_stPart->ulFlags | AGO_C_ulFlagDead;
}

/* Position += vitesse × durée de trame */
static void AGO_fn_vIntegrate(AGO_tdstPart *p_stPart, MTH_tdxReal xFrame)
{
    p_stPart->stInitialPosition.xX = R3_FMA(p_stPart->stSpeed.xX, xFrame, p_stPart->stInitialPosition.xX);
    p_stPart->stInitialPosition.xY = R3_FMA(p_stPart->stSpeed.xY, xFrame, p_stPart->stInitialPosition.xY);
    p_stPart->stInitialPosition.xZ = R3_FMA(p_stPart->stSpeed.xZ, xFrame, p_stPart->stInitialPosition.xZ);
}

/* Chute : vitesse verticale += xAccel × durée, puis position += vitesse × durée (la vitesse verticale n'est pas
 * relue) */
static void AGO_fn_vFall(AGO_tdstPart *p_stPart, MTH_tdxReal xAccel, MTH_tdxReal xFrame)
{
    MTH_tdxReal xSpeedZ = R3_FMA(xAccel, xFrame, p_stPart->stSpeed.xZ);

    p_stPart->stSpeed.xZ = xSpeedZ;
    p_stPart->stInitialPosition.xX = R3_FMA(p_stPart->stSpeed.xX, xFrame, p_stPart->stInitialPosition.xX);
    p_stPart->stInitialPosition.xY = R3_FMA(p_stPart->stSpeed.xY, xFrame, p_stPart->stInitialPosition.xY);
    p_stPart->stInitialPosition.xZ = R3_FMA(xSpeedZ, xFrame, p_stPart->stInitialPosition.xZ);
}

/* Types 10 et 14 : chaque coordonnée rejoint stSpeed (position visée) à xRate × écart par seconde ; stPosition
 * garde la position précédente ; tuée dès qu'une coordonnée est arrivée (à 0,1 près) */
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

/* Type 19 : position tirée autour d'elle-même ; tailles et opacité décroissantes */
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
    p_stPart->xParam70 = -R3_FMS(xFade, xFrame, p_stPart->xParam70);
    if (xSize1 > 0.0f && p_stPart->xSize2 > 0.0f && p_stPart->xParam70 > 0.0f)
        return;
    p_stPart->xParam70 = 0.0f;
    p_stPart->xSize1 = AGO_C_xMinSize;
    p_stPart->xSize2 = AGO_C_xMinSize;
    AGO_fn_vKill(p_stPart);
}

/* Type 8 : stPosition.xX grandit (vite sous 0,25, moins sous 0,5) puis rétrécit, stPosition.xY de même */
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

/* Type 12 : rotation autour de stSpeed (angle xParam58, vitesse xUnknown04 qui augmente), rayon xUnknown68 qui
 * diminue ; tuée sous 0,01 */
static void AGO_fn_vProcessType12(AGO_tdstPart *p_stPart, MTH_tdxReal xFrame)
{
    MTH3D_tdstVector stV2, stV3;
    MTH_tdxReal xAngle, xRadius, xSin, xCos;

    p_stPart->xParam58 = R3_FMA(6.5f * xFrame, p_stPart->xUnknown04, p_stPart->xParam58);
    p_stPart->xUnknown04 = R3_FMA(0.200000003f, xFrame, p_stPart->xUnknown04);
    xRadius = p_stPart->xUnknown68 - xFrame;
    p_stPart->xUnknown68 = xRadius;
    if (!(xRadius > 0.00999999978f))
        AGO_fn_vKill(p_stPart);
    xAngle = p_stPart->xParam58;
    xSin = p_stPart->xUnknown68 * (MTH_tdxReal)sin(xAngle);
    xCos = p_stPart->xUnknown68 * (MTH_tdxReal)cos(xAngle);
    AGO_Define_OrthogonalVectors(&p_stPart->stSpeed, &stV2, &stV3);
    p_stPart->stInitialPosition.xX = R3_FMA(stV3.xX, xCos, R3_FMA(stV2.xX, xSin, p_stPart->stPosition.xX));
    p_stPart->stInitialPosition.xY = R3_FMA(stV3.xY, xCos, R3_FMA(stV2.xY, xSin, p_stPart->stPosition.xY));
    p_stPart->stInitialPosition.xZ = R3_FMA(stV3.xZ, xCos, R3_FMA(stV2.xZ, xSin, p_stPart->stPosition.xZ));
}

/* Type 6 : position = stSpeed + xUnknown68 × (rotation d'angles stPosition × heure appliquée à un vecteur fixe,
 * calcul déplié de l'original) ; xUnknown68 diminue de 4,5 par seconde, tuée sous 0,01 */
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
    p_stPart->stInitialPosition.xX = R3_FMA(p_stPart->xUnknown68, xT9, p_stPart->stSpeed.xX);
    p_stPart->stInitialPosition.xY = R3_FMA(p_stPart->xUnknown68, xT7, p_stPart->stSpeed.xY);
    xT4 = R3_FMA(xHalf, xCosA * xCosB, xT4);
    p_stPart->stInitialPosition.xZ = R3_FMA(p_stPart->xUnknown68, xT4, p_stPart->stSpeed.xZ);
    xRadius = -R3_FMS(4.5f, xFrame, p_stPart->xUnknown68);
    p_stPart->xUnknown68 = xRadius;
    if (!(xRadius > 0.00999999978f))
        AGO_fn_vKill(p_stPart);
}

/* Mouvement propre au type */
static void AGO_fn_vProcessMove(AGO_tdstPart *p_stPart, MTH_tdxReal xFrame)
{
    switch (AGO_M_ulType(p_stPart->ulFlags)) {
    case 16: {
        /* chute quatre fois plus rapide */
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
        xCount = p_stPart->xUnknown68 + 1.0f;
        p_stPart->xUnknown68 = xCount;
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
 * devient négative ou nulle. */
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

/* Évolution de l'opacité xParam70 (champ AGO_C_ulFlagMaskAlpha) : apparition (0x7000) puis tenue (0x8000) puis
 * extinction (0x3000) ; extinctions à vitesse fixe ou xFadeSpeed (0xC000), scintillement (0x9000), montée
 * (0xA000), décroissance avec l'âge (0xB000) ; 0xF000 : tuée dès que la trame change. Tuée sous 0 (sauf en
 * apparition). */
static void AGO_fn_vProcessAlpha(AGO_tdstPart *p_stPart, MTH_tdxReal *p_xFrame)
{
    ubiU32 ulFlags = p_stPart->ulFlags;

    switch (ulFlags & AGO_C_ulFlagMaskAlpha) {
    case AGO_C_ulAlphaHold:
        if (GLI_g_xCurrentTime - p_stPart->xBirthTime > p_stPart->xUnknown68)
            p_stPart->ulFlags = (ulFlags & ~AGO_C_ulFlagMaskAlpha) | 0x3000;
        break;
    case AGO_C_ulAlphaFadeIn: {
        MTH_tdxReal xAlpha = R3_FMA(350.0f, *p_xFrame, p_stPart->xParam70);

        p_stPart->xParam70 = xAlpha;
        if (!(xAlpha < 255.0f)) {
            p_stPart->xParam70 = 255.0f;
            p_stPart->ulFlags = (p_stPart->ulFlags & ~AGO_C_ulFlagMaskAlpha) | AGO_C_ulAlphaHold;
            p_stPart->xBirthTime = GLI_g_xCurrentTime;
        }
        break;
    }
    case 0x1000:
        p_stPart->xParam70 = -R3_FMS(100.0f, *p_xFrame, p_stPart->xParam70);
        break;
    case 0x2000:
        p_stPart->xParam70 = -R3_FMS(160.0f, *p_xFrame, p_stPart->xParam70);
        break;
    case 0x3000:
        p_stPart->xParam70 = -R3_FMS(260.0f, *p_xFrame, p_stPart->xParam70);
        break;
    case 0x4000:
        p_stPart->xParam70 = -R3_FMS(350.0f, *p_xFrame, p_stPart->xParam70);
        break;
    case 0x5000:
        p_stPart->xParam70 = -R3_FMS(850.0f, *p_xFrame, p_stPart->xParam70);
        break;
    case 0x6000:
        p_stPart->xParam70 = -R3_FMS(2500.0f, *p_xFrame, p_stPart->xParam70);
        break;
    case 0xF000:
        if (p_stPart->ulTimeStamp != AGO_g_ulTimerPrevious) {
            p_stPart->ulFlags = ulFlags | AGO_C_ulFlagDead;
            p_stPart->xParam70 = 0.0f;
        }
        break;
    case 0x9000:
        p_stPart->xParam70 = AGO_fn_xRandomIn(100.0f, 155.0f);
        break;
    case 0xA000:
        p_stPart->xParam70 = R3_FMA(100.0f, *p_xFrame, p_stPart->xParam70);
        break;
    case 0xB000:
        p_stPart->xParam70 =
            255.0f * (1.0f - (GLI_g_xCurrentTime - p_stPart->xBirthTime) / p_stPart->xUnknown68);
        break;
    case 0xC000:
        p_stPart->xParam70 = -R3_FMS(p_stPart->xFadeSpeed, *p_xFrame, p_stPart->xParam70);
        break;
    default:
        break;
    }
    if (p_stPart->xParam70 < 0.0f && (p_stPart->ulFlags & AGO_C_ulFlagMaskAlpha) != AGO_C_ulAlphaFadeIn) {
        p_stPart->ulFlags = p_stPart->ulFlags | AGO_C_ulFlagDead;
        p_stPart->xParam70 = 0.0f;
    }
}

/* 0x14850 : fait avancer la particule ulIndex d'une trame (mouvement selon son type, éclaboussure au sol pour
 * les particules marquées AGO_C_ulFlagSpawnOnDeath1 quand un matériau de type 7 est connu, tailles, opacité) et
 * l'affiche si elle n'est pas morte */
void AGO_vProcessPart(ubiU32 ulIndex, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO_tdstPart *p_stPart = &AGO_g_a_stParts[ulIndex];
    ubiU32 ulFlags;

    if (AGO_M_ulType(p_stPart->ulFlags) <= 24)
        AGO_fn_vProcessMove(p_stPart, AGO_g_xFrameParam);

    /* éclaboussure : la particule descendue sous Z = xUnknown68 devient une particule 0x10003100 */
    ulFlags = p_stPart->ulFlags;
    if ((ulFlags & AGO_C_ulFlagSpawnOnDeath1) && AGO_g_p_vType7Material != NULL
        && !(ulFlags & AGO_C_ulFlagSpawnOnDeath2) && !(p_stPart->stInitialPosition.xZ > p_stPart->xUnknown68)) {
        void *p_vMaterial = AGO_g_p_vType7Material;

        p_stPart->stInitialPosition.xZ = p_stPart->xUnknown68;
        p_stPart->ulFlags = 0x10003100u;
        p_stPart->xSize1 = 0.100000001f;
        p_stPart->xSize2 = 0.100000001f;
        p_stPart->xBirthTime = GLI_g_xCurrentTime;
        p_stPart->xParam70 = 250.0f;
        p_stPart->p_stMaterial = (AGO_tdstMaterial_ *)p_vMaterial;
    }
    AGO_fn_vProcessSize(p_stPart, AGO_g_xFrameParam);
    AGO_fn_vProcessAlpha(p_stPart, &AGO_g_xFrameParam);
    if (!(p_stPart->ulFlags & AGO_C_ulFlagDead))
        AGO_vDisplayPart(ulIndex, p_stVpt);
}
