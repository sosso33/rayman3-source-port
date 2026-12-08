/*
 * fx.c — effets de surface : reconnaissance des matériaux d'eau, de feu et d'herbe (nom de texture), boîte des
 * objets d'eau, dessin des couches d'herbe, particules semées sur les faces.
 * Globales : src/fx/globals.tsv.
 */
#include "fx.h"
#include "../platform/r3_port.h"

extern FX_tdstGrassFxNode *GrassFx_g_hList;
extern FX_tdstGrassFx *GrassFx_g_hCurrentGrass;
extern ubiU32 GrassFx_g_bInProgress;
extern ubiU32 GrassFx_g_bLayersDone;
extern FX_tdstWaterFxNode *WaterFx_g_hList;
extern IDirect3DDevice8 *GLI_DX8_g_p_stDevice;

void HMU_fn_vFree(void **p_p_vBlock, ubiU8 ucChannel);

#define FX_C_ulGrassAlphaRef 192              /* seuil alpha rétabli après les couches d'herbe */
#define FX_C_ulGrassFirstLayerMode 4
#define J_C_xSameSpriteEpsilon 1.00000001e-07f

/* ---- reconnaissance par le nom de texture ---- */

/* Une des textures du matériau de l'élément porte-t-elle szTag dans son nom ? (toutes les étapes examinées) */
static ubiS32 FX_fn_bMaterialHasTag(GEO_tdstElementIndexedTriangles *p_stElement, const char *szTag)
{
    GLI_tdstMaterial *p_stMat = (GLI_tdstMaterial *)p_stElement->hMaterial;
    ubiS32 bFound = 0;
    ubiU32 i;

    for (i = 0; i < GLI_C_lNbMaxTextureStages; i++) {
        GLI_tdstTexture *p_stTex = p_stMat->a_stMultiMaterial[i].pst_Texture;

        if (p_stTex != NULL && p_stTex->a128_cFileName[0] != 0 && strstr(p_stTex->a128_cFileName, szTag) != NULL)
            bFound = 1;
    }
    return bFound;
}

/* 0xfb6a0 */
ubiS32 FireFx_bIsFireMaterial(void *p_stElement)
{
    return FX_fn_bMaterialHasTag((GEO_tdstElementIndexedTriangles *)p_stElement, "firefx");
}

/* 0xfc780 */
ubiS32 GrassFx_bIsGrassMaterial(void *p_stElement)
{
    return FX_fn_bMaterialHasTag((GEO_tdstElementIndexedTriangles *)p_stElement, "grassfx");
}

/* 0x1220b0 */
ubiS32 WaterFx_bIsWaterMaterial(void *p_stElement)
{
    return FX_fn_bMaterialHasTag((GEO_tdstElementIndexedTriangles *)p_stElement, "waterfx");
}

/* ---- eau ---- */

/* 0x1221b0 : chaque objet d'eau dont la boîte d'origine contient strictement le point (en X et Y) est déplacé de
 * p_xOffset */
void WaterFx_SetPosition(float *p_xPoint, float *p_xOffset)
{
    FX_tdstWaterFxNode *hNode;

    for (hNode = WaterFx_g_hList; hNode != NULL; hNode = hNode->hNext) {
        FX_tdstWaterFx *p_stWater = hNode->hWater;

        if (p_xPoint[0] < p_stWater->stBaseMax.stV.xX && p_xPoint[0] > p_stWater->stBaseMin.stV.xX &&
            p_xPoint[1] < p_stWater->stBaseMax.stV.xY && p_xPoint[1] > p_stWater->stBaseMin.stV.xY) {
            p_stWater->stMin.stV.xX = p_stWater->stBaseMin.stV.xX + p_xOffset[0];
            p_stWater->stMin.stV.xY = p_stWater->stBaseMin.stV.xY + p_xOffset[1];
            p_stWater->stMin.stV.xZ = p_stWater->stBaseMin.stV.xZ + p_xOffset[2];
            p_stWater->stMax.stV.xX = p_stWater->stBaseMax.stV.xX + p_xOffset[0];
            p_stWater->stMax.stV.xY = p_stWater->stBaseMax.stV.xY + p_xOffset[1];
            p_stWater->stMax.stV.xZ = p_stWater->stBaseMax.stV.xZ + p_xOffset[2];
            R3_CopyWord(&p_stWater->stOffset.xX, &p_xOffset[0]);
            R3_CopyWord(&p_stWater->stOffset.xY, &p_xOffset[1]);
            R3_CopyWord(&p_stWater->stOffset.xZ, &p_xOffset[2]);
        }
    }
}

/* ---- herbe ---- */

/* 0xfc880 : détruit les objets d'herbe et libère la liste */
void GrassFx_vDesinit(void)
{
    FX_tdstGrassFxNode *hNode = GrassFx_g_hList;

    while (hNode != NULL) {
        FX_tdstGrassFx *hGrass = hNode->hGrass;
        FX_tdstGrassFxNode *hNext = hNode->hNext;

        if (hGrass != NULL) {
            hGrass->hElement = NULL;      /* destructeur en ligne */
            R3_Delete(hGrass);
        }
        HMU_fn_vFree((void **)&hNode, 1);
        hNode = hNext;
    }
    GrassFx_g_hList = NULL;
}

/* 0xfcae0 : début du dessin de l'herbe courante. Première couche : matrice monde gardée deux fois, seuil alpha nul ;
 * couches suivantes : écriture en profondeur coupée (état d'avant gardé). */
void GrassFX_vStartDrawing(GLI_tdstD3DMatrix *p_stMatrix)
{
    FX_tdstGrassFx *hGrass = GrassFx_g_hCurrentGrass;

    if (hGrass == NULL)
        return;
    if (hGrass->ulLayer != 0) {
        hGrass->ulSavedZWrite = GLI_DX8_g_stRenderStates.ulZWriteEnable;
        if (GLI_DX8_g_stRenderStates.ulZWriteEnable != 0) {
            IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ZWRITEENABLE, 0);
            GLI_DX8_g_stRenderStates.ulZWriteEnable = 0;
        }
    } else {
        ubiU32 i;

        hGrass->ulUnknown04 = FX_C_ulGrassFirstLayerMode;
        for (i = 0; i < 16; i++)
            R3_CopyWord(&hGrass->stMatrix.m[i >> 2][i & 3], &p_stMatrix->m[i >> 2][i & 3]);
        for (i = 0; i < 16; i++)
            R3_CopyWord(&hGrass->stLayerMatrix.m[i >> 2][i & 3], &p_stMatrix->m[i >> 2][i & 3]);
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ALPHAREF, 0);
    }
    GrassFx_g_bInProgress = 1;
    GrassFx_g_bLayersDone = 0;
}

/* 0xfc980 : fin du dessin de l'herbe courante : matrice monde et seuil alpha rétablis */
void GrassFX_vEndLayer(void)
{
    FX_tdstGrassFx *hGrass = GrassFx_g_hCurrentGrass;

    if (hGrass == NULL)
        return;
    IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_WORLD, &hGrass->stMatrix);
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ALPHAREF, FX_C_ulGrassAlphaRef);
    hGrass->ulLayer = 0;
    GrassFx_g_hCurrentGrass = NULL;
    GrassFx_g_bLayersDone = 0;
    GrassFx_g_bInProgress = 0;
}

/* ---- particules sur les faces ---- */

/* Valeur absolue comme fsel (le signe de -0 et d'un NaN ne compte pas dans les comparaisons qui suivent) */
static MTH_tdxReal J_fn_xAbs(MTH_tdxReal x)
{
    return x >= 0.0f ? x : -x;
}

/* 0x126280 : marque redondant tout sprite vivant confondu (à 1e-7 près sur chaque axe) avec un sprite vivant
 * précédent */
void J_RemoveRedundantSprites(J_ParticleSprite *d_stSprites, ubiU32 ulNb)
{
    ubiU32 i, j;

    for (i = 0; i < ulNb; i++) {
        J_ParticleSprite *p_stA = &d_stSprites[i];

        if (p_stA->ucState != J_C_ucSpriteAlive)
            continue;
        for (j = i + 1; j < ulNb; j++) {
            J_ParticleSprite *p_stB = &d_stSprites[j];

            if (p_stB->ucState != J_C_ucSpriteAlive)
                continue;
            if (J_fn_xAbs(p_stB->stPosition.xX - p_stA->stPosition.xX) < J_C_xSameSpriteEpsilon &&
                J_fn_xAbs(p_stB->stPosition.xY - p_stA->stPosition.xY) < J_C_xSameSpriteEpsilon &&
                J_fn_xAbs(p_stB->stPosition.xZ - p_stA->stPosition.xZ) < J_C_xSameSpriteEpsilon)
                p_stB->ucState = J_C_ucSpriteRedundant;
        }
    }
}

/* 0x125eb0 : point de l'arête ulEdge (0 : sommets 0-1, 1 : 1-2, 2 : 2-0, sinon 0-1) dont la clé vaut xKey ;
 * sommet, attribut et valeur interpolés linéairement */
void J_GetInterpolPointOnEdge(J_ParticleFace *p_stFace, J_InterpolPoint *p_stOut, ubiU32 ulEdge, float xKey)
{
    ubiU32 ulA, ulB, i;
    MTH_tdxReal xT, xS;

    switch (ulEdge) {
    case 1:
        ulA = 1;
        ulB = 2;
        break;
    case 2:
        ulA = 2;
        ulB = 0;
        break;
    default:
        ulA = 0;
        ulB = 1;
        break;
    }
    xT = (xKey - p_stFace->a3_stKey[ulA].xKey) / (p_stFace->a3_stKey[ulB].xKey - p_stFace->a3_stKey[ulA].xKey);
    xS = 1.0f - xT;
    for (i = 0; i < 4; i++) {
        p_stOut->a4_xPoint[i] = R3_FMA(xS, p_stFace->a3_a4_xPoint[ulA][i], xT * p_stFace->a3_a4_xPoint[ulB][i]);
        p_stOut->a4_xAttrib[i] = R3_FMA(xS, p_stFace->a3_a4_xAttrib[ulA][i], xT * p_stFace->a3_a4_xAttrib[ulB][i]);
    }
    p_stOut->xKey = xKey;
    p_stOut->xValue = R3_FMA(xS, p_stFace->a3_stKey[ulA].xValue, xT * p_stFace->a3_stKey[ulB].xValue);
}

/* ==== Lot affsys ===================================================================================== */

void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);

/* 0xfcd40 : crée l'objet d'herbe de l'élément s'il n'existe pas encore et l'ajoute en fin de liste (l'élément est
 * écrit même si la création a échoué, sic : écriture à l'adresse 0) */
void GrassFx_vCreateEffectFromEIT(void *p_vElement)
{
    GEO_tdstElementIndexedTriangles *p_stElement = (GEO_tdstElementIndexedTriangles *)p_vElement;
    FX_tdstGrassFxNode *hNode;
    FX_tdstGrassFxNode *hLast;
    FX_tdstGrassFx *hGrass;

    for (hNode = GrassFx_g_hList; hNode != NULL; hNode = hNode->hNext)
        if (hNode->hGrass->hElement == p_stElement)
            break;
    if (hNode != NULL && hNode->hGrass->hElement == p_stElement)
        return;
    hGrass = (FX_tdstGrassFx *)R3_New(sizeof(FX_tdstGrassFx));
    if (hGrass != NULL) {
        hGrass->hElement = NULL;              /* constructeur en ligne */
        hGrass->ulLayer = 0;
    }
    hGrass->hElement = p_stElement;
    hNode = (FX_tdstGrassFxNode *)HMU_fn_p_vMalloc(sizeof(FX_tdstGrassFxNode), 1);
    hNode->hGrass = hGrass;
    hNode->hNext = NULL;
    if (GrassFx_g_hList == NULL) {
        GrassFx_g_hList = hNode;
        return;
    }
    for (hLast = GrassFx_g_hList; hLast->hNext != NULL; hLast = hLast->hNext)
        ;
    hLast->hNext = hNode;
}
