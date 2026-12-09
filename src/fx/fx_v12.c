/*
 * fx_v12.c — effets de surface, vague 12 (lot ago_fx) : méthodes C++ du jeu écrites en C (liste d'effets C_FxList,
 * objet d'eau C_WaterFx : construction, destruction, initialisation de la grille et des tampons Direct3D), et les
 * fonctions qui parcourent les objets d'eau, de feu et d'herbe pour les animer et les dessiner.
 *
 * Convention des méthodes : nom lisible FX_<Classe>_<préfixe><Méthode>, this en premier paramètre, nom décoré dans
 * le commentaire de la définition. Les appelants recompilés (fx.c) appellent le nom lisible ; les méthodes non
 * recompilées (C_WaterFx::Process, ::Perturb…, C_FireFx::Process, C_GrassFx::NextLayer) sont appelées par leur
 * nom décoré (version d'origine au banc).
 * Globales : src/fx/globals.tsv.
 */
#include "fx.h"
#include "../isi/isi.h"
#include "../gam/gam_engine_struct.h"
#include "../platform/r3_port.h"
#include <stdint.h>

extern FX_tdstWaterFxNode *WaterFx_g_hList;
extern FX_tdstGrassFx *GrassFx_g_hCurrentGrass;
extern ubiU32 GrassFx_g_bLayersDone;
extern FX_tdstFxList FireFx_g_stList;
extern IDirect3DDevice8 *GLI_DX8_g_p_stDevice;
extern ubiU32 WaterFx_g_ulVertexShader;
extern tdstEngineStructure GAM_g_stEngineStructure;

void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);
ubiS8 GLIDX8_fnc_IsTnLHardware(void);
void GLI_vEndWorldSprites(void);

/* Méthodes C++ non recompilées (noms décorés). Le banc ne voit pas le this implicite dans le nom décoré : ses
 * raccords ne déplacent aucun registre ici (arguments entiers d'abord, réel en dernier), this reste dans r3. */
void Process__9C_WaterFxFPQ29IndirectX10_D3DMATRIX(FX_tdstWaterFx *p_stThis, GLI_tdstD3DMatrix *p_stMatrix);
void Perturb__9C_WaterFxFPff(FX_tdstWaterFx *p_stThis, float *p_xPoint, float xForce);
ubiS32 SetPerturbationMode__9C_WaterFxFPfif(FX_tdstWaterFx *p_stThis, float *p_xPoint, ubiS32 lMode, float xParam);
ubiU32 GetInterpolatedColor__9C_WaterFxFPfP17MTH3D_tdstVector_P14ISI_tdstColor_Ul(
    FX_tdstWaterFx *p_stThis, float *p_xPoint, MTH3D_tdstVector *d_stPoints, ISI_tdstColor *d_stColors,
    ubiU32 ulNbPoints);
void Process__8C_FireFxFf(FX_tdstFireFx *p_stThis, float xDeltaTime);
ubiS32 NextLayer__9C_GrassFxFv(FX_tdstGrassFx *p_stThis);

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature. */
static ubiU32 FX_fn_ulFloatToU32(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* ==== Liste d'effets C_FxList ============================================================================= */

/* 0xfc3e0 SearchElement__8C_FxListFPv : effet de la liste dont l'élément est p_vElement, NULL sinon */
FX_tdstBaseFx *FX_FxList_p_stSearchElement(FX_tdstFxList *p_stThis, void *p_vElement)
{
    FX_tdstFxNode *hNode = p_stThis->hFirst;

    while (hNode != NULL && ((FX_tdstBaseFx *)hNode->hFx)->hElement != p_vElement)
        hNode = hNode->hNext;
    if (hNode != NULL && ((FX_tdstBaseFx *)hNode->hFx)->hElement == p_vElement)
        return (FX_tdstBaseFx *)hNode->hFx;
    return NULL;
}

/* 0xfc460 vAddElement__8C_FxListFP8C_BaseFx : ajoute l'effet en fin de liste (maillon HMU non testé) */
void FX_FxList_vAddElement(FX_tdstFxList *p_stThis, void *p_vFx)
{
    FX_tdstFxNode *hNode = (FX_tdstFxNode *)HMU_fn_p_vMalloc(sizeof(FX_tdstFxNode), 1);
    FX_tdstFxNode *hLast;

    hNode->hFx = p_vFx;
    hNode->hNext = NULL;
    if (p_stThis->hFirst == NULL) {
        p_stThis->hFirst = hNode;
        return;
    }
    for (hLast = p_stThis->hFirst; hLast->hNext != NULL; hLast = hLast->hNext)
        ;
    hLast->hNext = hNode;
}

/* 0xfc520 DeleteAll__8C_FxListFv : détruit chaque effet (destructeur virtuel, objet libéré) et libère les maillons */
void FX_FxList_vDeleteAll(FX_tdstFxList *p_stThis)
{
    FX_tdstFxNode *hNode = p_stThis->hFirst;

    while (hNode != NULL) {
        FX_tdstBaseFx *p_stFx = (FX_tdstBaseFx *)hNode->hFx;
        FX_tdstFxNode *hNext = hNode->hNext;

        if (p_stFx != NULL)
            p_stFx->p_stVtbl->p_fnDestructor(p_stFx, FX_C_wDtorDelete);
        HMU_fn_vFree((void **)&hNode, 1);
        hNode = hNext;
    }
    p_stThis->hFirst = NULL;
}

/* ==== Objet d'eau C_WaterFx =============================================================================== */

#define FX_C_xWaterCellsPerUnit 1.53846157f   /* cases de la grille par unité de longueur (1 / 0,65) */
#define FX_C_ulWaterCellsAlign 16u            /* nombre de cases en X arrondi au multiple de 16 supérieur */
#define FX_C_ulWaterMinVertices 3u            /* sommets par ligne et par colonne, au moins */
#define FX_C_xWaterDefault80 10.0f
#define FX_C_xWaterDefaultTimeStep 0.0333333351f   /* 1/30 */

/* Direct3D 8 */
#define FX_C_ulUsageWriteOnly 0x8u            /* D3DUSAGE_WRITEONLY */
#define FX_C_ulUsageSoftware 0x10u            /* D3DUSAGE_SOFTWAREPROCESSING (sans T&L matériel) */
#define FX_C_ulUsageDynamic 0x200u            /* D3DUSAGE_DYNAMIC */
#define FX_C_ulFVFPositionColor 0x42u         /* D3DFVF_XYZ | D3DFVF_DIFFUSE */
#define FX_C_ulFVFTex1 0x100u                 /* D3DFVF_TEX1 */
#define FX_C_ulFormatIndex16 101u             /* D3DFMT_INDEX16 */
#define FX_C_ulPoolDefault 0u                 /* D3DPOOL_DEFAULT */
#define FX_C_ulTransformWorld 256u            /* D3DTS_WORLD */
#define FX_C_ulPrimTriangleStrip 5u           /* D3DPT_TRIANGLESTRIP */
#define FX_C_ulUVStride 8u                    /* octets d'un sommet du second flux (U, V) */

/* 0x124c40 __ct__9C_WaterFxFv : constructeur (pointeurs et compteurs nuls, matrice identité) ; rend this */
FX_tdstWaterFx *FX_WaterFx_p_stConstruct(FX_tdstWaterFx *p_stThis)
{
    ubiU32 i;

    p_stThis->xUnknown110 = 0.0f;
    p_stThis->xUnknown114 = 0.0f;
    p_stThis->p_vHeightBlock0 = NULL;
    p_stThis->p_vHeightBlock1 = NULL;
    p_stThis->ulCurrentHeights = 0;
    p_stThis->ulUnknown7c = 0;
    p_stThis->p_stVertexBuffer = NULL;
    p_stThis->p_stUVBuffer = NULL;
    p_stThis->ulUnknown108 = 0;
    p_stThis->p_stIndexBuffer = NULL;
    p_stThis->p_ucLockedVertices = NULL;
    p_stThis->ulNbIndices = 0;
    p_stThis->xUnknown80 = FX_C_xWaterDefault80;
    for (i = 0; i < 16; i++)
        p_stThis->stMatrix.m[i >> 2][i & 3] = (i >> 2) == (i & 3) ? 1.0f : 0.0f;
    p_stThis->ulUnknownc4 = 0;
    p_stThis->ulUnknownc8 = 0;
    p_stThis->stOffset.xZ = 0.0f;
    p_stThis->stOffset.xY = 0.0f;
    p_stThis->stOffset.xX = 0.0f;
    p_stThis->xUnknown10c = FX_C_xWaterDefaultTimeStep;
    return p_stThis;
}

/* 0x124af0 __dt__9C_WaterFxFv : destructeur : grilles de hauteurs, tampons Direct3D et nuanceur de sommets (commun à
 * tous les objets d'eau) libérés ; objet libéré si wFlags > 0. Rend this. */
FX_tdstWaterFx *FX_WaterFx_p_stDestroy(FX_tdstWaterFx *p_stThis, ubiS16 wFlags)
{
    if (p_stThis == NULL)
        return p_stThis;
    if (p_stThis->p_vHeightBlock0 != NULL)
        HMU_fn_vFree(&p_stThis->p_vHeightBlock0, 1);
    if (p_stThis->p_vHeightBlock1 != NULL)
        HMU_fn_vFree(&p_stThis->p_vHeightBlock1, 1);
    if (p_stThis->p_stVertexBuffer != NULL) {
        IDirect3DVertexBuffer8_Release(p_stThis->p_stVertexBuffer);
        p_stThis->p_stVertexBuffer = NULL;
    }
    if (p_stThis->p_stUVBuffer != NULL) {
        IDirect3DVertexBuffer8_Release(p_stThis->p_stUVBuffer);
        p_stThis->p_stUVBuffer = NULL;
    }
    if (WaterFx_g_ulVertexShader != 0) {
        IDirect3DDevice8_DeleteVertexShader(GLI_DX8_g_p_stDevice, WaterFx_g_ulVertexShader);
        WaterFx_g_ulVertexShader = 0;
    }
    if (p_stThis->p_stIndexBuffer != NULL) {
        IDirect3DIndexBuffer8_Release(p_stThis->p_stIndexBuffer);
        p_stThis->p_stIndexBuffer = NULL;
    }
    if (wFlags > 0)
        R3_Delete(p_stThis);
    return p_stThis;
}

/* Usage des tampons de sommets : dynamique, écriture seule, traitement logiciel sans T&L matériel */
static ubiU32 FX_fn_ulWaterVertexUsage(void)
{
    return (GLIDX8_fnc_IsTnLHardware() == 0 ? FX_C_ulUsageSoftware : 0) | FX_C_ulUsageDynamic | FX_C_ulUsageWriteOnly;
}

/* 0x1235a0 Init__9C_WaterFxFv : boîte de l'objet (X et Y extrêmes des points ; Z du premier point), grille de
 * sommets (cases d'environ 0,65 de côté), grilles de hauteurs, tampons Direct3D (créés s'ils n'existent pas),
 * bande de triangles (écrite seulement quand le tampon des positions vient d'être créé), positions et couleurs des
 * sommets, hauteurs remises à zéro. Arrêt sans rien libérer au premier échec Direct3D. */
void FX_WaterFx_vInit(FX_tdstWaterFx *p_stThis)
{
    GEO_tdstGeometricObject *p_stObj;
    MTH3D_tdstVector *d_stPoints, *p_stPoint;
    ubiS32 lNbPoints;
    ubiU32 ulNbCells, ulNbRows, ulIndexCount, i;
    ubiU32 bBuffersExisted = 0;
    ubiU16 *p_uwIndex;
    ubiS16 *p_wBlock;

    p_stThis->hMaterial = ((GEO_tdstElementIndexedTriangles *)p_stThis->hElement)->hMaterial;
    p_stObj = p_stThis->hGeoObj;
    d_stPoints = p_stObj->d_stListOfPoints;
    lNbPoints = p_stObj->xNbPoints;

    /* boîte : X et Y extrêmes, Z du premier point */
    {
        MTH_tdxReal xValue = d_stPoints[0].xX;   /* chaque coordonnée lue une fois pour les deux bornes */

        p_stThis->stMin.stV.xX = xValue;
        p_stThis->stMax.stV.xX = xValue;
        xValue = d_stPoints[0].xY;
        p_stThis->stMin.stV.xY = xValue;
        p_stThis->stMax.stV.xY = xValue;
        xValue = d_stPoints[0].xZ;
        p_stThis->stMin.stV.xZ = xValue;
        p_stThis->stMax.stV.xZ = xValue;
    }
    p_stThis->stMin.xW = 1.0f;
    p_stThis->stMax.xW = 1.0f;
    p_stPoint = d_stPoints;
    for (i = 0; i < (ubiU32)lNbPoints; i++, p_stPoint++) {
        if (p_stPoint->xX < p_stThis->stMin.stV.xX)
            p_stThis->stMin.stV.xX = p_stPoint->xX;
        if (p_stPoint->xX > p_stThis->stMax.stV.xX)
            p_stThis->stMax.stV.xX = p_stPoint->xX;
        if (p_stPoint->xY < p_stThis->stMin.stV.xY)
            p_stThis->stMin.stV.xY = p_stPoint->xY;
        if (p_stPoint->xY > p_stThis->stMax.stV.xY)
            p_stThis->stMax.stV.xY = p_stPoint->xY;
    }
    p_stThis->stBaseMin.stV.xX = p_stThis->stMin.stV.xX;
    p_stThis->stBaseMin.stV.xY = p_stThis->stMin.stV.xY;
    p_stThis->stBaseMin.stV.xZ = p_stThis->stMin.stV.xZ;
    p_stThis->stBaseMax.stV.xX = p_stThis->stMax.stV.xX;
    p_stThis->stBaseMax.stV.xY = p_stThis->stMax.stV.xY;
    p_stThis->stBaseMax.stV.xZ = p_stThis->stMax.stV.xZ;

    /* grille */
    p_stThis->ulNbCellsX =
        FX_fn_ulFloatToU32(FX_C_xWaterCellsPerUnit * (p_stThis->stMax.stV.xX - p_stThis->stMin.stV.xX));
    p_stThis->ulNbCellsY =
        FX_fn_ulFloatToU32(FX_C_xWaterCellsPerUnit * (p_stThis->stMax.stV.xY - p_stThis->stMin.stV.xY));
    ulNbCells = (p_stThis->ulNbCellsX + FX_C_ulWaterCellsAlign - 1) & ~(FX_C_ulWaterCellsAlign - 1);
    p_stThis->ulNbCellsX = ulNbCells;
    p_stThis->ulNbColumns = ulNbCells + 1 < FX_C_ulWaterMinVertices ? FX_C_ulWaterMinVertices : ulNbCells + 1;
    ulNbCells = p_stThis->ulNbCellsY + 1;
    p_stThis->ulNbRows = ulNbCells < FX_C_ulWaterMinVertices ? FX_C_ulWaterMinVertices : ulNbCells;
    p_stThis->xCellSizeX = (p_stThis->stMax.stV.xX - p_stThis->stMin.stV.xX) / (MTH_tdxReal)p_stThis->ulNbCellsX;
    p_stThis->xCellSizeY = (p_stThis->stMax.stV.xY - p_stThis->stMin.stV.xY) / (MTH_tdxReal)p_stThis->ulNbCellsY;

    /* deux grilles de hauteurs (16 bits), alignées sur 8 octets dans leur bloc */
    p_stThis->p_vHeightBlock0 = HMU_fn_p_vMalloc(p_stThis->ulNbColumns * p_stThis->ulNbRows * 2 + 4, 1);
    p_stThis->p_vHeightBlock1 = HMU_fn_p_vMalloc(p_stThis->ulNbColumns * p_stThis->ulNbRows * 2 + 4, 1);
    p_wBlock = (ubiS16 *)(((uintptr_t)p_stThis->p_vHeightBlock1 + 4) & ~(uintptr_t)7);
    p_stThis->d_wHeights0 = (ubiS16 *)(((uintptr_t)p_stThis->p_vHeightBlock0 + 4) & ~(uintptr_t)7);
    p_stThis->d_wHeights1 = p_wBlock;
    p_stThis->ulNbVertices = p_stThis->ulNbColumns * p_stThis->ulNbRows;
    i = p_stThis->ulNbColumns;
    p_stThis->ulNbPrimitives = (p_stThis->ulNbRows - 3) * (i * 2 + 4) + i * 4;

    /* tampons Direct3D */
    if (p_stThis->p_stVertexBuffer == NULL) {
        ubiU32 ulUsage = FX_fn_ulWaterVertexUsage();

        if (IDirect3DDevice8_CreateVertexBuffer(GLI_DX8_g_p_stDevice, p_stThis->ulNbVertices * sizeof(FX_tdstWaterVertex),
                                                ulUsage, FX_C_ulFVFPositionColor, FX_C_ulPoolDefault,
                                                &p_stThis->p_stVertexBuffer) < 0)
            return;
    } else {
        bBuffersExisted = 1;
    }
    if (p_stThis->p_stUVBuffer == NULL) {
        ubiU32 ulUsage = FX_fn_ulWaterVertexUsage();

        if (IDirect3DDevice8_CreateVertexBuffer(GLI_DX8_g_p_stDevice, p_stThis->ulNbVertices * FX_C_ulUVStride,
                                                ulUsage, FX_C_ulFVFTex1, FX_C_ulPoolDefault,
                                                &p_stThis->p_stUVBuffer) < 0)
            return;
    }
    /* taille du tampon d'index, en index de 16 bits (calcul de l'original, plus grand que la bande écrite) */
    ulNbRows = p_stThis->ulNbRows;
    ulIndexCount = (ulNbRows - 2) * 2 + p_stThis->ulNbColumns * (ulNbRows - 1) * 4;
    if (p_stThis->p_stIndexBuffer == NULL &&
        IDirect3DDevice8_CreateIndexBuffer(GLI_DX8_g_p_stDevice, ulIndexCount * 2, FX_C_ulUsageWriteOnly,
                                           FX_C_ulFormatIndex16, FX_C_ulPoolDefault, &p_stThis->p_stIndexBuffer) < 0) {
        IDirect3DVertexBuffer8_Release(p_stThis->p_stVertexBuffer);
        p_stThis->p_stVertexBuffer = NULL;
        IDirect3DVertexBuffer8_Release(p_stThis->p_stUVBuffer);
        p_stThis->p_stUVBuffer = NULL;
        return;
    }

    /* bande de triangles : deux lignes de sommets à la fois, quatre index dégénérés entre deux bandes */
    if (!bBuffersExisted) {
        ubiU16 uwUpper, uwLower, uwLastRow;
        ubiU32 ulRow, ulColumn;

        if (IDirect3DIndexBuffer8_Lock(p_stThis->p_stIndexBuffer, 0, ulIndexCount * 2, (ubiU8 **)&p_uwIndex, 0) < 0)
            return;
        uwLastRow = (ubiU16)(p_stThis->ulNbRows - 2);
        p_stThis->ulNbIndices = 0;
        uwUpper = (ubiU16)p_stThis->ulNbColumns;
        uwLower = 0;
        for (ulRow = 0; ulRow < p_stThis->ulNbRows - 1; ulRow++) {
            for (ulColumn = 0; ulColumn < p_stThis->ulNbColumns; ulColumn++) {
                *p_uwIndex++ = uwUpper++;
                *p_uwIndex++ = uwLower++;
                p_stThis->ulNbIndices += 2;
            }
            if (ulRow != uwLastRow) {
                *p_uwIndex++ = (ubiU16)(uwLower - 1);
                *p_uwIndex++ = (ubiU16)(uwLower - p_stThis->ulNbColumns);
                *p_uwIndex++ = (ubiU16)(uwLower - p_stThis->ulNbColumns);
                *p_uwIndex++ = (ubiU16)(uwLower + p_stThis->ulNbColumns);
                p_stThis->ulNbIndices += 4;
            }
        }
        IDirect3DIndexBuffer8_Unlock(p_stThis->p_stIndexBuffer);
    }

    /* positions (grille posée sur le Z du premier point) et couleurs interpolées des sommets */
    if (IDirect3DVertexBuffer8_Lock(p_stThis->p_stVertexBuffer, 0, p_stThis->ulNbVertices * sizeof(FX_tdstWaterVertex),
                                    &p_stThis->p_ucLockedVertices, 0) < 0)
        return;
    {
        MTH3D_tdstVector stPos;
        FX_tdstWaterVertex *p_stVertex;
        ISI_tdstColor *d_stColors;
        ubiU32 ulRow, ulColumn;

        stPos.xX = p_stThis->stMin.stV.xX;
        stPos.xY = p_stThis->stMin.stV.xY;
        stPos.xZ = p_stThis->stMin.stV.xZ;
        p_stVertex = (FX_tdstWaterVertex *)p_stThis->p_ucLockedVertices;
        d_stColors = p_stThis->p_vParam != NULL ? ISI_fn_dGetVertexRLI(p_stThis->p_vParam) : NULL;
        for (ulRow = 0; ulRow < p_stThis->ulNbRows; ulRow++) {
            stPos.xX = p_stThis->stMin.stV.xX;
            for (ulColumn = 0; ulColumn < p_stThis->ulNbColumns; ulColumn++) {
                ubiU32 ulColor = GetInterpolatedColor__9C_WaterFxFPfP17MTH3D_tdstVector_P14ISI_tdstColor_Ul(
                    p_stThis, &stPos.xX, d_stPoints, d_stColors, (ubiU32)lNbPoints);

                p_stVertex->xX = stPos.xX;
                p_stVertex->xY = stPos.xY;
                p_stVertex->xZ = stPos.xZ;
                p_stVertex->ulColor = ulColor;
                p_stVertex++;
                stPos.xX = stPos.xX + p_stThis->xCellSizeX;
            }
            stPos.xY = stPos.xY + p_stThis->xCellSizeY;
        }
    }
    IDirect3DVertexBuffer8_Unlock(p_stThis->p_stVertexBuffer);

    for (i = 0; i < p_stThis->ulNbColumns * p_stThis->ulNbRows; i++) {
        p_stThis->d_wHeights0[i] = 0;
        p_stThis->d_wHeights1[i] = 0;
    }
}

/* ==== Eau : fonctions du module ============================================================================ */

/* 0x1222b0 : mode de perturbation donné aux objets d'eau dans l'ordre de la liste, jusqu'au premier qui l'accepte */
void WaterFx_SetPerturbationMode(float *p_xPoint, ubiS32 lMode, float xParam)
{
    FX_tdstWaterFxNode *hNode;

    for (hNode = WaterFx_g_hList; hNode != NULL; hNode = hNode->hNext)
        if (SetPerturbationMode__9C_WaterFxFPfif(hNode->hWater, p_xPoint, lMode, xParam) != 0)
            break;
}

/* 0x122370 : perturbation (onde) au point donné, transmise à tous les objets d'eau */
void WaterFx_Perturb(float *p_xPoint, float xForce)
{
    FX_tdstWaterFxNode *hNode;

    for (hNode = WaterFx_g_hList; hNode != NULL; hNode = hNode->hNext)
        Perturb__9C_WaterFxFPff(hNode->hWater, p_xPoint, xForce);
}

/* Déclaration du nuanceur de sommets de l'eau (D3DVSD) : flux 0 = position (registre 0, 3 réels) et couleur
 * (registre 5, D3DCOLOR) ; flux 1 = coordonnées de texture (registre 7, 2 réels) */
#define FX_C_ulVsdStream0 0x20000000u
#define FX_C_ulVsdPosition 0x40020000u
#define FX_C_ulVsdColor 0x40040005u
#define FX_C_ulVsdStream1 0x20000001u
#define FX_C_ulVsdTexCoord 0x40010007u
#define FX_C_ulVsdEnd 0xFFFFFFFFu

/* 0x1226c0 : anime l'objet d'eau de l'élément (C_WaterFx::Process), place sa matrice (translation de la matrice
 * donnée + déplacement de l'objet) et dessine la bande de triangles avec le nuanceur de l'eau (créé une fois) ;
 * puis alterne la grille de hauteurs courante */
void WaterFx_vProcessAndDisplayElement(GEO_tdstElementIndexedTriangles *p_stElement, GLI_tdstD3DMatrix *p_stMatrix)
{
    FX_tdstWaterFx *p_stWater = FX_fn_p_stFindWaterByElement(p_stElement);

    if (p_stWater == NULL)
        return;
    Process__9C_WaterFxFPQ29IndirectX10_D3DMATRIX(p_stWater, p_stMatrix);
    p_stWater->stMatrix.m[3][0] = p_stMatrix->m[3][0] + p_stWater->stOffset.xX;
    p_stWater->stMatrix.m[3][1] = p_stMatrix->m[3][1] + p_stWater->stOffset.xY;
    p_stWater->stMatrix.m[3][2] = p_stMatrix->m[3][2] + p_stWater->stOffset.xZ;
    IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, FX_C_ulTransformWorld, &p_stWater->stMatrix);
    if (WaterFx_g_ulVertexShader == 0) {
        ubiU32 a6_ulDeclaration[6] = { FX_C_ulVsdStream0, FX_C_ulVsdPosition, FX_C_ulVsdColor,
                                       FX_C_ulVsdStream1, FX_C_ulVsdTexCoord, FX_C_ulVsdEnd };

        IDirect3DDevice8_CreateVertexShader(GLI_DX8_g_p_stDevice, a6_ulDeclaration, NULL, &WaterFx_g_ulVertexShader, 0);
    }
    IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, WaterFx_g_ulVertexShader);
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, p_stWater->p_stVertexBuffer, sizeof(FX_tdstWaterVertex));
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 1, p_stWater->p_stUVBuffer, FX_C_ulUVStride);
    IDirect3DDevice8_SetIndices(GLI_DX8_g_p_stDevice, p_stWater->p_stIndexBuffer, 0);
    IDirect3DDevice8_DrawIndexedPrimitive(GLI_DX8_g_p_stDevice, FX_C_ulPrimTriangleStrip, 0, p_stWater->ulNbVertices,
                                          0, p_stWater->ulNbPrimitives);
    p_stWater->ulCurrentHeights ^= 1;
}

/* ==== Feu =================================================================================================== */

/* Particule de feu (48 octets) */
typedef struct FX_tdstFireParticle {
    MTH_tdxReal a4_xPosition[4];              /* +0x00 position (W recopié du feu) */
    MTH_tdxReal a4_xSpeed[4];                 /* +0x10 vitesse (W nul) */
    MTH_tdxReal xAlpha;                       /* +0x20 opacité globale du sprite (0..100, supposé) */
    MTH_tdxReal xUnknown24;                   /* +0x24 50 à 100 au départ (durée de vie, supposé) */
    MTH_tdxReal xSize;                        /* +0x28 taille du sprite */
    ubiU32 ulUnknown2c;
} FX_tdstFireParticle;
_Static_assert(sizeof(FX_tdstFireParticle) == FX_C_ulFireFxParticleSize, "FX_tdstFireParticle");

/* Feu vu avec sa position (+0x08..+0x14), entre la base C_BaseFx et les particules */
typedef struct FX_tdstFireFxPos {
    void *hElement;                           /* +0x00 */
    void *p_vVtbl;                            /* +0x04 */
    MTH_tdxReal a4_xPosition[4];              /* +0x08 position du feu (W = 1) */
} FX_tdstFireFxPos;

#define FX_C_xRandMax 32767.0f
#define FX_C_xFireSpeedXYMin -2.0f
#define FX_C_xFireSpeedXYRange 4.0f
#define FX_C_xFireSpeedZMin 4.30000019f
#define FX_C_xFireSpeedZRange 2.89999962f
#define FX_C_xFireSpreadMin -0.200000003f
#define FX_C_xFireSpreadRange 0.400000006f
#define FX_C_xFireAlphaMin 50.0f
#define FX_C_xFireAlphaRange 30.0f
#define FX_C_xFire24Min 50.0f
#define FX_C_xFire24Range 50.0f
#define FX_C_xFireSizeMin 0.600000024f
#define FX_C_xFireSizeRange 0.25f
#define FX_C_ulFireWarmUpSteps 100            /* pas d'animation joués à la première apparition */
#define FX_C_xFireWarmUpStep 0.0160000008f
#define FX_C_xMsToSeconds 0.00100000005f
#define FX_C_xFireGlobalAlpha 0.899999976f
#define FX_C_xFireSpriteHeightScale 1.29999995f
#define FX_C_ulWorldSpriteFlags 1u

/* Réel tiré au hasard : xMin + xRange × rand() / 32767 */
static MTH_tdxReal FX_fn_xRandom(MTH_tdxReal xMin, MTH_tdxReal xRange)
{
    return xMin + xRange * (MTH_tdxReal)rand() / FX_C_xRandMax;
}

/* 0xfb960 : feu de l'élément : à sa première apparition, place le feu au point donné, arrête le défilement de la
 * texture, tire les particules au hasard autour du feu et joue 100 pas d'animation ; puis anime le feu du temps
 * écoulé depuis la trame précédente et dessine chaque particule en sprite du monde. */
void FireFx_vProcessAndDisplayElement(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stPosition,
                                      GEO_tdstElementIndexedTriangles *p_stElement, GLI_tdstMaterial *p_stMaterial)
{
    FX_tdstFireFx *p_stFire = (FX_tdstFireFx *)FX_FxList_p_stSearchElement(&FireFx_g_stList, p_stElement);
    FX_tdstFireFxPos *p_stFirePos = (FX_tdstFireFxPos *)p_stFire;
    FX_tdstFireParticle *p_stParticle;
    MTH_tdxReal xSpread;
    ubiU32 ulCount, ulOffset, i;

    if (p_stFire == NULL)
        return;
    if (p_stFire->ulUnknown24 != 0) {
        p_stFirePos->a4_xPosition[0] = p_stPosition->xX;
        p_stFirePos->a4_xPosition[1] = p_stPosition->xY;
        p_stFirePos->a4_xPosition[2] = p_stPosition->xZ;
        p_stFirePos->a4_xPosition[3] = 1.0f;
        p_stMaterial->a_stMultiMaterial[0].xCurrentPosV = 0.0f;
        p_stMaterial->a_stMultiMaterial[0].xCurrentPosU = 0.0f;
        p_stMaterial->a_stMultiMaterial[0].xPosV = 0.0f;
        p_stMaterial->a_stMultiMaterial[0].xPosU = 0.0f;
        ulOffset = 0;
        for (ulCount = p_stFire->ulNbParticles; ulCount != 0; ulCount--) {
            p_stParticle = (FX_tdstFireParticle *)((ubiU8 *)p_stFire->d_vParticles + ulOffset);
            p_stParticle->a4_xSpeed[0] = FX_fn_xRandom(FX_C_xFireSpeedXYMin, FX_C_xFireSpeedXYRange);
            p_stParticle->a4_xSpeed[1] = FX_fn_xRandom(FX_C_xFireSpeedXYMin, FX_C_xFireSpeedXYRange);
            p_stParticle->a4_xSpeed[2] = FX_fn_xRandom(FX_C_xFireSpeedZMin, FX_C_xFireSpeedZRange);
            p_stParticle->a4_xSpeed[3] = 0.0f;
            p_stParticle->a4_xPosition[0] = p_stFirePos->a4_xPosition[0];
            p_stParticle->a4_xPosition[1] = p_stFirePos->a4_xPosition[1];
            p_stParticle->a4_xPosition[2] = p_stFirePos->a4_xPosition[2];
            p_stParticle->a4_xPosition[3] = p_stFirePos->a4_xPosition[3];
            xSpread = FX_fn_xRandom(FX_C_xFireSpreadMin, FX_C_xFireSpreadRange);   /* tirage avant la relecture */
            p_stParticle->a4_xPosition[0] = p_stParticle->a4_xPosition[0] + xSpread;
            xSpread = FX_fn_xRandom(FX_C_xFireSpreadMin, FX_C_xFireSpreadRange);
            p_stParticle->a4_xPosition[1] = p_stParticle->a4_xPosition[1] + xSpread;
            p_stParticle->xAlpha = FX_fn_xRandom(FX_C_xFireAlphaMin, FX_C_xFireAlphaRange);
            p_stParticle->xUnknown24 = FX_fn_xRandom(FX_C_xFire24Min, FX_C_xFire24Range);
            p_stParticle->xSize = FX_fn_xRandom(FX_C_xFireSizeMin, FX_C_xFireSizeRange);
            ulOffset += FX_C_ulFireFxParticleSize;
        }
        for (i = 0; i < FX_C_ulFireWarmUpSteps; i++)
            Process__8C_FireFxFf(p_stFire, FX_C_xFireWarmUpStep);
        p_stFire->ulUnknown24 = 0;
    }
    Process__8C_FireFxFf(p_stFire, FX_C_xMsToSeconds * ((MTH_tdxReal)GAM_g_stEngineStructure.ulCurrentTimerCount -
                                                        p_stFire->xLastTime));
    p_stParticle = (FX_tdstFireParticle *)p_stFire->d_vParticles;
    GLI_vSetGlobalAlpha(FX_C_xFireGlobalAlpha);
    for (ulCount = p_stFire->ulNbParticles; ulCount != 0; ulCount--, p_stParticle++) {
        GLI_vSetGlobalAlpha(p_stParticle->xAlpha);
        GLI_vDrawWorldSprite(p_stParticle->a4_xPosition, p_stMaterial, p_stParticle->xSize,
                             FX_C_xFireSpriteHeightScale * p_stParticle->xSize, p_stVpt, FX_C_ulWorldSpriteFlags);
    }
    GLI_vEndWorldSprites();
    p_stFire->xLastTime = (MTH_tdxReal)GAM_g_stEngineStructure.ulCurrentTimerCount;
}

/* ==== Herbe ================================================================================================= */

/* 0xfca50 : couche d'herbe suivante de l'herbe courante ; plus de couche : fin signalée (GrassFx_g_bLayersDone) */
ubiS32 GrassFX_bNextLayer(void)
{
    if (GrassFx_g_hCurrentGrass == NULL)
        return 0;
    if (NextLayer__9C_GrassFxFv(GrassFx_g_hCurrentGrass) != 0)
        return 1;
    GrassFx_g_bLayersDone = 1;
    return 0;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU32 WaterFx_g_ulVertexShader;   /* données+0x19af3c */
#endif /* R3_NATIVE */
