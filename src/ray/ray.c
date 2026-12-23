/*
 * ray.c — module RAY : radiosité précalculée des objets des secteurs (RLI et lightmaps « U »).
 * Globales : src/ray/globals.tsv.
 * EN: ray.c — RAY module: precomputed radiosity of sector objects (RLI and "U" lightmaps).
 * Globals: src/ray/globals.tsv.
 */
#include "ray.h"

/* Couleurs de travail (une par sommet) | EN: Working colors (one per vertex) */
extern GEO_tdstColor RAY_g_a_stVertexColors[];

/* Valeur initiale d'une lightmap « U » (intensité moyenne) | EN: Initial value of a "U" lightmap (average intensity) */
#define RAY_C_xDefaultLightMapU 0.5f

/* Lightmaps : la luminosité HSL (moyenne du max et du min des composantes) est mise dans d_xLightMapU (×0.5) ;
 * une couleur trop claire (luminosité > 1) est divisée par sa luminosité. Composantes négatives (bit de signe)
 * ramenées à 0.
 * EN: Lightmaps: the HSL lightness (average of the max and min of the components) is put in d_xLightMapU
 * (×0.5); a color that is too bright (lightness > 1) is divided by its lightness. Negative components (sign
 * bit) brought to 0. */
/* 0x1f7030 */
void RAY_vComputeGEOLighMaps(GEO_tdstColor *d_stColors, float *d_xLightMapU, ubiS16 xNb)
{
    ubiS16 xIndex;

    for (xIndex = 0; xIndex < xNb; xIndex++, d_stColors++, d_xLightMapU++) {
        MTH_tdxReal xR, xG, xB, xMax, xMin, xLight;

        if (R3_FloatBits(d_stColors->xR) & 0x80000000u)
            d_stColors->xR = 0.0f;
        if (R3_FloatBits(d_stColors->xG) & 0x80000000u)
            d_stColors->xG = 0.0f;
        if (R3_FloatBits(d_stColors->xB) & 0x80000000u)
            d_stColors->xB = 0.0f;
        xB = d_stColors->xB;
        xG = d_stColors->xG;
        xR = d_stColors->xR;
        /* max et min des trois composantes (fsel : B - G >= 0, NaN : G)
         * EN: max and min of the three components (fsel: B - G >= 0, NaN: G) */
        xMax = (xB - xG >= 0.0f) ? xB : xG;
        if (xR > xMax)
            xMax = xR;
        xMin = (xG - xB >= 0.0f) ? xB : xG;
        if (xR < xMin)
            xMin = xR;
        xLight = 0.5f * (xMax + xMin);
        if (xLight > 1.0f) {
            d_stColors->xR = d_stColors->xR / xLight;
            d_stColors->xG = d_stColors->xG / xLight;
            d_stColors->xB = d_stColors->xB / xLight;
            xLight = R3_FMA(0.5f, xLight - 1.0f, 1.0f);
        }
        *d_xLightMapU = 0.5f * xLight;
    }
}

/* 0x1f6ea0 : recalcule les lightmaps « U » des objets d'un secteur (récursif) à partir de leurs RLI
 * EN: recomputes the "U" lightmaps of a sector's objects (recursive) from their RLI */
void RAY_vComputeAllLightMapUInSector(HIE_tdstSuperObject *hSO, int bComputeLightMaps)
{
    HIE_tdstSuperObject *hChild;

    if (hSO->ulTypeOfLinkedObject & RAY_C_ulTypeMaskIPO) {
        GEO_tdstVisualSet *p_stVisualSet = PO_fn_hGetVisualSet(IPO_fn_hGetPhysicalObject(hSO->hLinkedObject));
        ubiS32 lNbLOD = GLI_lGetVisualSetNumbertOfLOD(p_stVisualSet);
        void *hISI = IPO_fn_hGetRadiosity(hSO->hLinkedObject);
        ubiS32 lLOD;

        for (lLOD = 0; (ubiS16)lLOD < lNbLOD; lLOD++) {
            MTH_tdxReal xThreshold;
            GEO_tdstGeometricObject *p_stObj;
            ubiS16 xNbVertex;

            GLI_vGetVisualSetLOD(p_stVisualSet, (ubiS16)lLOD, &xThreshold, &p_stObj);
            xNbVertex = ISI_fn_xGetNbVertexRLILOD(hISI, (ubiS16)lLOD);
            /* bUsedForShadowDrawing (+0x48) : testé ici comme « objet à lightmap » (supposé)
             * EN: bUsedForShadowDrawing (+0x48): tested here as "object with lightmap" (assumed) */
            if (bComputeLightMaps != 0 && p_stObj->bUsedForShadowDrawing != 0) {
                ISI_ColISIToGEO(RAY_g_a_stVertexColors, ISI_fn_dGetVertexRLILOD(hISI, (ubiS16)lLOD),
                                (ubiU32)(ubiS32)xNbVertex);
                RAY_vComputeGEOLighMaps(RAY_g_a_stVertexColors,
                                        (float *)ISI_fn_dGetVertexRLILODLightMapU(hISI, (ubiS16)lLOD), xNbVertex);
            }
            ISI_ColGEOToISI(ISI_fn_dGetVertexRLILOD(hISI, (ubiS16)lLOD), RAY_g_a_stVertexColors,
                            (ubiU32)(ubiS32)xNbVertex);
        }
        IPO_fn_vSetRadiosityToArray(hSO->hLinkedObject, 0);
    }
    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
        RAY_vComputeAllLightMapUInSector(hChild, bComputeLightMaps);
}

/* 0x1f6c40 : crée au besoin la radiosité (ISI) des objets d'un secteur et la remplit (récursif)
 * EN: creates the radiosity (ISI) of a sector's objects if needed and fills it (recursive) */
void RAY_vComputeAllIPOInSector(HIE_tdstSuperObject *hSO, int iParam)
{
    HIE_tdstSuperObject *hChild;

    HIE_fn_vPushMatrix(hSO);
    if (hSO->ulTypeOfLinkedObject & RAY_C_ulTypeMaskIPO) {
        GEO_tdstVisualSet *p_stVisualSet = PO_fn_hGetVisualSet(IPO_fn_hGetPhysicalObject(hSO->hLinkedObject));
        ubiS32 lNbLOD = GLI_lGetVisualSetNumbertOfLOD(p_stVisualSet);
        void *hISI = IPO_fn_hGetRadiosity(hSO->hLinkedObject);
        MTH_tdxReal xThreshold;
        GEO_tdstGeometricObject *p_stObj;
        ubiS32 lLOD;

        if (hISI == NULL) {
            hISI = ISI_fn_hCreateISI((ubiS16)lNbLOD);
            for (lLOD = 0; (ubiS16)lLOD < lNbLOD; lLOD++) {
                GLI_vGetVisualSetLOD(p_stVisualSet, (ubiS16)lLOD, &xThreshold, &p_stObj);
                ISI_fn_hCreateISILOD(hISI, (ubiS16)lLOD, p_stObj->xNbPoints);
                ISI_fn_pCreateISILODLightMapU(hISI, (ubiS16)lLOD, p_stObj->xNbPoints);
            }
            IPO_fn_vSetRadiosity(hSO->hLinkedObject, hISI);
        }
        for (lLOD = 0; (ubiS16)lLOD < lNbLOD; lLOD++) {
            ubiS16 xNbVertex, xVertex;
            float *d_xLightMapU;

            GLI_vGetVisualSetLOD(p_stVisualSet, (ubiS16)lLOD, &xThreshold, &p_stObj);
            /* GLI_xComputeRLIForObject(p_stObj, RAY_g_a_stVertexColors, iParam) : fonction vide (0x128980)
             * EN: GLI_xComputeRLIForObject(p_stObj, RAY_g_a_stVertexColors, iParam): empty function (0x128980) */
            (void)iParam;
            xNbVertex = ISI_fn_xGetNbVertexRLILOD(hISI, (ubiS16)lLOD);
            d_xLightMapU = (float *)ISI_fn_dGetVertexRLILODLightMapU(hISI, (ubiS16)lLOD);
            for (xVertex = 0; xVertex < xNbVertex; xVertex++)
                d_xLightMapU[xVertex] = RAY_C_xDefaultLightMapU;
            ISI_ColGEOToISI(ISI_fn_dGetVertexRLILOD(hISI, (ubiS16)lLOD), RAY_g_a_stVertexColors,
                            (ubiU32)(ubiS32)xNbVertex);
            WaterFx_vReinitObject(p_stObj);
        }
        IPO_fn_vSetRadiosityToArray(hSO->hLinkedObject, 0);
    }
    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
        RAY_vComputeAllIPOInSector(hChild, iParam);
    HIE_fn_bPopMatrix();
}

/* 0x1f6b00 : parcourt la hiérarchie ; dans chaque secteur, allume ses lumières statiques puis calcule la
 * radiosité de ses objets
 * EN: traverses the hierarchy; in each sector, turns on its static lights then computes the radiosity of its
 * objects */
void RAY_vComputeAllSectorRec(HIE_tdstSuperObject *hSO, int iParam)
{
    HIE_tdstSuperObject *hChild;

    HIE_fn_vPushMatrix(hSO);
    if (hSO->ulTypeOfLinkedObject == RAY_C_ulTypeSector) {
        RAY_tdstSector *p_stSector;
        RAY_tdstStaticLightNode *p_stNode;
        ubiS16 xNbLights;

        GLI_vClearListOfLightInViewport(NULL);
        p_stSector = (RAY_tdstSector *)hSO->hLinkedObject;
        xNbLights = (ubiS16)p_stSector->lNbStaticLights;
        for (p_stNode = p_stSector->hFirstStaticLight; xNbLights > 0; p_stNode = p_stNode->hNext, xNbLights--) {
            GLI_tdstLight *hLight = p_stNode->hLight;

            if (GLI_ucGetObjectLighted(hLight) & RAY_C_ucLightLightsStatic)
                GLI_vAddLightToViewport(NULL, hLight);
        }
        for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
            RAY_vComputeAllIPOInSector(hChild, iParam);
            RAY_vComputeAllLightMapUInSector(hChild, 1);
        }
    } else {
        for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
            HIE_fn_bLoadIdentity();
            HIE_fn_vInvalidateAllGlobalMatrices();
            GLI_vResetTableOfActiveLightsForChar(1);
            RAY_vComputeAllSectorRec(hChild, iParam);
            HIE_fn_bPopMatrix();
        }
    }
    HIE_fn_bPopMatrix();
}

/* 0x1f6a60 : radiosité de tout le monde (à partir de la racine des secteurs)
 * EN: radiosity of the whole world (from the sector root) */
void RAY_vComputeAllSector(HIE_tdstSuperObject *hSO, int iParam)
{
    HIE_fn_bLoadIdentity();
    HIE_fn_vInvalidateAllGlobalMatrices();
    GLI_vResetTableOfActiveLightsForChar(1);
    RAY_vComputeAllSectorRec(hSO, iParam);
    HIE_fn_bPopMatrix();
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
GEO_tdstColor RAY_g_a_stVertexColors[10000];   /* données+0x278d68 */
#endif /* R3_NATIVE */
