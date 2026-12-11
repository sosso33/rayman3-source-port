/*
 * fx.c — effets de surface : reconnaissance des matériaux d'eau, de feu et d'herbe (nom de texture), boîte des
 * objets d'eau, dessin des couches d'herbe, particules semées sur les faces.
 * Globales : src/fx/globals.tsv.
 */
#include "fx.h"
#include "../gam/gam_engine_struct.h"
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

        hGrass->lLayersLeft = FX_C_ulGrassFirstLayerMode;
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

/* ==== Vague 7 (lot fx) : particules semées sur une face ================================================= */

extern MTH_tdxReal *J_g_a_xRandomTable;
extern MTH_tdxReal J_g_xSpriteParam1;
extern MTH_tdxReal J_g_xSpriteParam2;

void GAM_fn_vPushAllocMode(ubiS32 eLoadingMode);
void GAM_fn_vPopAllocMode(void);
void J_GetParticleSpriteFromInterpolatedPoints(J_ParticleSprite *p_stSprite, J_InterpolPoint *p_stA,
                                               J_InterpolPoint *p_stB, float xValue);

#define J_C_ulNbRandomValues 2052
#define J_C_xRandomRange 10.0f                /* table aléatoire : de -5 à 5 */
#define J_C_xRandomOffset 5.0f
#define J_C_xRandMax 32767.0f
#define J_C_lAllocModeFix 0                   /* GAM_eLoadingMode (supposé : allocation fixe) */

/* fsel : a >= 0 (ni NaN) ? b : c */
static MTH_tdxReal J_fn_xSel(MTH_tdxReal xA, MTH_tdxReal xB, MTH_tdxReal xC)
{
    return xA >= 0.0f ? xB : xC;
}

/* La clé x est-elle sur l'arête de clés xA, xB (bornes comprises, dans un sens ou dans l'autre) ? Une arête dont
 * les deux clés valent x ne compte pas. */
static ubiU8 J_fn_bKeyOnEdge(MTH_tdxReal x, MTH_tdxReal xA, MTH_tdxReal xB)
{
    if (x == xA && x == xB)
        return 0;
    if (!(x < xA) && !(x > xB))
        return 1;
    if (!(x < xB) && !(x > xA))
        return 1;
    return 0;
}

/* Premier multiple du pas qui n'est pas sous xMin (calculé depuis la troncature de xMin / pas), et le dernier
 * multiple suivant tel que le suivant dépasse xMax, plus un demi-pas */
static MTH_tdxReal J_fn_xFirstStep(MTH_tdxReal xMin, MTH_tdxReal xStep, MTH_tdxReal xInvStep)
{
    MTH_tdxReal xValue = xStep * (MTH_tdxReal)R3_FloatToS32(xMin * xInvStep);

    return J_fn_xSel(xValue - xMin, xValue, xValue + xStep);
}

static MTH_tdxReal J_fn_xLastStep(MTH_tdxReal xFirst, MTH_tdxReal xMax, MTH_tdxReal xStep)
{
    MTH_tdxReal xValue = xFirst;

    while (!(xValue + xStep > xMax))
        xValue = xValue + xStep;
    return xValue;
}

/* 0x125960 : sème des sprites sur la face, sur une grille de pas xKeyStep (le long des clés des sommets) et
 * xValueStep (le long des valeurs) ; au plus ulMax sprites, tous avec la normale de la face ; seul le premier est
 * marqué « premier ». Rend le nombre de sprites (0 pour une face dégénérée). La première fois, crée la table de
 * réels aléatoires. */
ubiU32 J_CreateParticlesOnFace(J_ParticleSprite *d_stSprites, ubiU32 ulMax, J_ParticleFace *p_stFace,
                               float xKeyStep, float xValueStep, float xParam1, float xParam2)
{
    MTH_tdxReal xInvKeyStep = 1.0f / xKeyStep;
    MTH_tdxReal xInvValueStep = 1.0f / xValueStep;
    MTH_tdxReal xAX, xAY, xAZ, xBX, xBY, xBZ, xNX, xNY, xNZ, xInvLength, xLength2;
    MTH_tdxReal xMin, xMax, xKey, xKeyEnd, xHalfValueStep;
    J_ParticleSprite *p_stSprite = d_stSprites;
    ubiU32 ulCount = 0;
    ubiU8 bFirst = 1;

    if (J_g_a_xRandomTable == NULL) {
        ubiS32 i;

        GAM_fn_vPushAllocMode(J_C_lAllocModeFix);
        J_g_a_xRandomTable = (MTH_tdxReal *)HMU_fn_p_vMalloc(J_C_ulNbRandomValues * sizeof(MTH_tdxReal), 1);
        for (i = 0; i < J_C_ulNbRandomValues; i++) {
            MTH_tdxReal xRatio = (MTH_tdxReal)rand() / J_C_xRandMax;

            J_g_a_xRandomTable[i] = R3_FMS(J_C_xRandomRange, xRatio, J_C_xRandomOffset);
        }
        GAM_fn_vPopAllocMode();
    }

    /* normale de la face : (P1 - P0) ^ (P2 - P1), normée */
    xAX = p_stFace->a3_a4_xPoint[1][0] - p_stFace->a3_a4_xPoint[0][0];
    xAY = p_stFace->a3_a4_xPoint[1][1] - p_stFace->a3_a4_xPoint[0][1];
    xAZ = p_stFace->a3_a4_xPoint[1][2] - p_stFace->a3_a4_xPoint[0][2];
    xBX = p_stFace->a3_a4_xPoint[2][0] - p_stFace->a3_a4_xPoint[1][0];
    xBY = p_stFace->a3_a4_xPoint[2][1] - p_stFace->a3_a4_xPoint[1][1];
    xBZ = p_stFace->a3_a4_xPoint[2][2] - p_stFace->a3_a4_xPoint[1][2];
    xNY = R3_FMS(xAZ, xBX, xAX * xBZ);
    xNX = R3_FMS(xAY, xBZ, xAZ * xBY);
    xNZ = R3_FMS(xAX, xBY, xAY * xBX);
    xLength2 = R3_FMA(xNZ, xNZ, R3_FMA(xNX, xNX, xNY * xNY));
    if (xLength2 == 0.0f)
        return 0;
    xInvLength = 1.0f / (MTH_tdxReal)sqrt((double)xLength2);
    J_g_xSpriteParam1 = xParam1;
    J_g_xSpriteParam2 = xParam2;
    xNX = xNX * xInvLength;
    xNY = xNY * xInvLength;
    xNZ = xNZ * xInvLength;

    /* clés extrêmes de la face */
    xMin = J_fn_xSel(p_stFace->a3_stKey[1].xKey - p_stFace->a3_stKey[0].xKey, p_stFace->a3_stKey[0].xKey,
                     p_stFace->a3_stKey[1].xKey);
    xMax = J_fn_xSel(p_stFace->a3_stKey[0].xKey - p_stFace->a3_stKey[1].xKey, p_stFace->a3_stKey[0].xKey,
                     p_stFace->a3_stKey[1].xKey);
    xMin = J_fn_xSel(p_stFace->a3_stKey[2].xKey - xMin, xMin, p_stFace->a3_stKey[2].xKey);
    xMax = J_fn_xSel(xMax - p_stFace->a3_stKey[2].xKey, xMax, p_stFace->a3_stKey[2].xKey);

    xKey = J_fn_xFirstStep(xMin, xKeyStep, xInvKeyStep);
    xKeyEnd = R3_FMA(0.5f, xKeyStep, J_fn_xLastStep(xKey, xMax, xKeyStep));
    if (xKey > xMax || xKeyEnd < xMin)
        return 0;
    xHalfValueStep = 0.5f * xValueStep;

    for (; !(xKey > xKeyEnd) && ulCount < ulMax; xKey = xKey + xKeyStep) {
        ubiS8 a3_cEdges[3];
        ubiU32 ulNbEdges = 0;
        J_InterpolPoint stA, stB;
        J_InterpolPoint *p_stLow, *p_stHigh;
        MTH_tdxReal xValue, xValueEnd;

        if (J_fn_bKeyOnEdge(xKey, p_stFace->a3_stKey[0].xKey, p_stFace->a3_stKey[1].xKey)) {
            a3_cEdges[0] = 0;
            ulNbEdges = 1;
        }
        if (J_fn_bKeyOnEdge(xKey, p_stFace->a3_stKey[1].xKey, p_stFace->a3_stKey[2].xKey))
            a3_cEdges[ulNbEdges++] = 1;
        if (J_fn_bKeyOnEdge(xKey, p_stFace->a3_stKey[2].xKey, p_stFace->a3_stKey[0].xKey))
            a3_cEdges[ulNbEdges++] = 2;
        if (ulNbEdges == 3 || ulNbEdges != 2)
            continue;

        J_GetInterpolPointOnEdge(p_stFace, &stA, (ubiU32)(ubiS32)a3_cEdges[0], xKey);
        J_GetInterpolPointOnEdge(p_stFace, &stB, (ubiU32)(ubiS32)a3_cEdges[1], xKey);
        if (stA.xValue < stB.xValue) {
            p_stLow = &stA;
            p_stHigh = &stB;
        } else {
            p_stLow = &stB;
            p_stHigh = &stA;
        }
        xValue = J_fn_xFirstStep(p_stLow->xValue, xValueStep, xInvValueStep);
        xValueEnd = J_fn_xLastStep(xValue, p_stHigh->xValue, xValueStep) + xHalfValueStep;
        if (xValue > p_stHigh->xValue || xValueEnd < p_stLow->xValue)
            continue;
        for (; !(xValue > xValueEnd) && ulCount < ulMax; xValue = xValue + xValueStep) {
            J_ParticleSprite *p_stNew = &d_stSprites[ulCount];

            p_stSprite->ucFirst = bFirst;
            bFirst = 0;
            ulCount++;
            p_stSprite->stNormal.xX = xNX;
            p_stSprite->stNormal.xY = xNY;
            p_stSprite->stNormal.xZ = xNZ;
            p_stSprite++;
            J_GetParticleSpriteFromInterpolatedPoints(p_stNew, p_stLow, p_stHigh, xValue);
        }
    }
    return ulCount;
}

/* ==== Vague 11 (lot effets) ============================================================================== */

extern FX_tdstFxList FireFx_g_stList;
extern void *FireFx_g_a_vVtbl[];
extern tdstEngineStructure GAM_g_stEngineStructure;
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);

#ifndef R3_NATIVE
#define FX_C_ulFireFxSize 44
#else
#define FX_C_ulFireFxSize sizeof(FX_tdstFireFx)   /* natif : taille native (pointeurs de 8 octets) */
#endif
#define FX_C_ulFireFxUnknown24Init 1

/* ---- feu ---- */

/* 0xfb790 : crée l'objet de feu de l'élément s'il n'en a pas encore (30 particules, heure du moteur) et l'ajoute à
 * la liste. Un échec de l'allocation ajoute un objet nul (sic : vAddElement l'accepte). */
void FireFx_vAddObject(void *p_stElement)
{
    FX_tdstFireFx *p_stFire;

    if (FX_FxList_p_stSearchElement(&FireFx_g_stList, p_stElement) != NULL)
        return;
    p_stFire = (FX_tdstFireFx *)R3_New(FX_C_ulFireFxSize);
    if (p_stFire != NULL) {               /* constructeur en ligne */
        p_stFire->p_vVtbl = FireFx_g_a_vVtbl;
        p_stFire->ulNbParticles = FX_C_ulFireFxNbParticles;
        p_stFire->hElement = p_stElement;
        p_stFire->d_vParticles = HMU_fn_p_vMalloc(FX_C_ulFireFxNbParticles * FX_C_ulFireFxParticleSize, 1);
        p_stFire->ulUnknown24 = FX_C_ulFireFxUnknown24Init;
        p_stFire->xLastTime = (MTH_tdxReal)GAM_g_stEngineStructure.ulCurrentTimerCount;
    }
    FX_FxList_vAddElement(&FireFx_g_stList, p_stFire);
}

/* 0xfb910 : détruit tous les objets de feu */
void FireFx_vDesinit(void)
{
    FX_FxList_vDeleteAll(&FireFx_g_stList);
}

/* ---- eau (objets C_WaterFx) ---- */

/* Objet d'eau dont le champ choisi (élément ou objet géométrique) vaut p_vKey, NULL sinon */
FX_tdstWaterFx *FX_fn_p_stFindWaterByElement(void *p_vKey)
{
    FX_tdstWaterFxNode *hNode = WaterFx_g_hList;

    while (hNode != NULL && hNode->hWater->hElement != p_vKey)
        hNode = hNode->hNext;
    return (hNode != NULL && hNode->hWater->hElement == p_vKey) ? hNode->hWater : NULL;
}

static FX_tdstWaterFx *FX_fn_p_stFindWaterByObject(GEO_tdstGeometricObject *p_stObj)
{
    FX_tdstWaterFxNode *hNode = WaterFx_g_hList;

    while (hNode != NULL && hNode->hWater->hGeoObj != p_stObj)
        hNode = hNode->hNext;
    return (hNode != NULL && hNode->hWater->hGeoObj == p_stObj) ? hNode->hWater : NULL;
}

/* 0x122400 : réinitialise l'objet d'eau de l'objet géométrique (s'il en a un) */
void WaterFx_vReinitObject(GEO_tdstGeometricObject *p_stObj)
{
    FX_tdstWaterFx *p_stWater = FX_fn_p_stFindWaterByObject(p_stObj);

    if (p_stWater != NULL)
        FX_WaterFx_vInit(p_stWater);
}

/* 0x1224c0 : crée l'objet d'eau de l'élément s'il n'en a pas encore, l'initialise et l'ajoute en fin de liste.
 * Pas de test de l'allocation avant l'écriture des champs (sic). */
void WaterFx_vAddObjectEIT(GEO_tdstGeometricObject *p_stObj, void *p_stElement, void *p_vParam)
{
    FX_tdstWaterFx *p_stWater;
    FX_tdstWaterFxNode *hNode, *hLast;

    if (FX_fn_p_stFindWaterByElement(p_stElement) != NULL)
        return;
    p_stWater = (FX_tdstWaterFx *)R3_New(FX_C_ulWaterFxSize);
    if (p_stWater != NULL)
        FX_WaterFx_p_stConstruct(p_stWater);
    p_stWater->hElement = p_stElement;
    p_stWater->hGeoObj = p_stObj;
    p_stWater->p_vParam = p_vParam;
    FX_WaterFx_vInit(p_stWater);

    hNode = (FX_tdstWaterFxNode *)HMU_fn_p_vMalloc(sizeof(FX_tdstWaterFxNode), 1);
    hNode->hWater = p_stWater;
    hNode->hNext = NULL;
    if (WaterFx_g_hList == NULL) {
        WaterFx_g_hList = hNode;
        return;
    }
    for (hLast = WaterFx_g_hList; hLast->hNext != NULL; hLast = hLast->hNext)
        ;
    hLast->hNext = hNode;
}


/* 0x122620 : détruit les objets d'eau et libère la liste */
void WaterFx_vDesinit(void)
{
    FX_tdstWaterFxNode *hNode = WaterFx_g_hList;

    while (hNode != NULL) {
        FX_tdstWaterFxNode *hNext = hNode->hNext;

        FX_WaterFx_p_stDestroy(hNode->hWater, FX_C_wDtorDelete);
        HMU_fn_vFree((void **)&hNode, 1);
        hNode = hNext;
    }
    WaterFx_g_hList = NULL;
}

#ifdef R3_NATIVE
/* Tables des méthodes virtuelles de C_FireFx (données+0x10108) et C_BaseFx (données+0x10114), pour le portage natif.
 * Disposition CodeWarrior : [0] informations de type, [1] décalage, [2] destructeur (appelé par
 * FX_FxList_vDeleteAll avec FX_C_wDtorDelete). Sur PowerPC, ces tables sont dans les données du fragment ; en natif,
 * la table générée n'avait qu'un mot nul, et la destruction des feux au changement de niveau sautait à une adresse
 * au hasard (plantage en rechargeant une partie depuis Wood_10). Destructeurs réécrits d'après 0xfc250 et 0xfb8a0. */
static FX_tdstFireFx *FX_FireFx_p_stDestruct(FX_tdstFireFx *p_stThis, ubiS16 wFlags);
static void *FX_BaseFx_p_vDestruct(void *p_vThis, ubiS16 wFlags);
void *FireFx_g_a_vVtbl[3] = {NULL, NULL, (void *)FX_FireFx_p_stDestruct};
static void *BaseFx_g_a_vVtbl[3] = {NULL, NULL, (void *)FX_BaseFx_p_vDestruct};

/* 0xfb8a0 __dt__8C_BaseFxFv : remet la table de C_BaseFx ; libère l'objet si wFlags > 0 */
static void *FX_BaseFx_p_vDestruct(void *p_vThis, ubiS16 wFlags)
{
    if (p_vThis != NULL) {
        ((FX_tdstBaseFx *)p_vThis)->p_stVtbl = (FX_tdstBaseFxVtbl *)BaseFx_g_a_vVtbl;
        if (wFlags > 0)
            R3_Delete(p_vThis);
    }
    return p_vThis;
}

/* 0xfc250 __dt__8C_FireFxFv : libère les particules, puis destructeur de C_BaseFx en ligne ; libère l'objet si
 * wFlags > 0 */
static FX_tdstFireFx *FX_FireFx_p_stDestruct(FX_tdstFireFx *p_stThis, ubiS16 wFlags)
{
    if (p_stThis != NULL) {
        p_stThis->p_vVtbl = FireFx_g_a_vVtbl;
        if (p_stThis->d_vParticles != NULL) {
            HMU_fn_vFree(&p_stThis->d_vParticles, 1);
            p_stThis->d_vParticles = NULL;
        }
        p_stThis->p_vVtbl = BaseFx_g_a_vVtbl;
        if (wFlags > 0)
            R3_Delete(p_stThis);
    }
    return p_stThis;
}
#endif /* R3_NATIVE */

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
FX_tdstFxList FireFx_g_stList;   /* données+0x18ae38 */
ubiU32 GrassFx_g_bLayersDone;   /* données+0x18ae78 */
MTH_tdxReal *J_g_a_xRandomTable;   /* données+0x19b22c */
MTH_tdxReal J_g_xSpriteParam1;   /* données+0x19b228 */
MTH_tdxReal J_g_xSpriteParam2;   /* données+0x19b224 */
FX_tdstWaterFxNode *WaterFx_g_hList;   /* données+0x19af28 */
#endif /* R3_NATIVE */
