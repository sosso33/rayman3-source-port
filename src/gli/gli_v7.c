/*
 * gli_v7.c — module GLI, vague 7 (lot gli) : tampons Direct3D des éléments, rubans Toby, textures, dessin.
 * Comportement Direct3D 8 exact (macros IDirect3DDevice8_… de gli_dx8.h) : la future couche d'abstraction du rendu
 * reprendra ces appels.
 * Globales : src/gli/globals.tsv.
 *
 * EN: gli_v7.c — GLI module, wave 7 (gli batch): Direct3D buffers of elements, Toby ribbons, textures, drawing.
 * Exact Direct3D 8 behavior (IDirect3DDevice8_… macros of gli_dx8.h): the future rendering abstraction layer
 * will take over these calls.
 * Globals: src/gli/globals.tsv.
 */
#include "gli.h"
#include "gli_dx8.h"
/* ai_fn1.h (rubans Toby) redéclare GLI_DX8_fn_bLightReflectionTestCaps avec un autre type de retour : nom écarté le
 * temps de l'inclusion
 * EN: ai_fn1.h (Toby ribbons) redeclares GLI_DX8_fn_bLightReflectionTestCaps with another return type: name kept
 * away during the include */
#define GLI_DX8_fn_bLightReflectionTestCaps AI_FN1_GLI_DX8_fn_bLightReflectionTestCaps
#include "../ai_fn1/ai_fn1.h"
#undef GLI_DX8_fn_bLightReflectionTestCaps
#include "../platform/r3_port.h"

extern IDirect3DDevice8 *GLI_DX8_g_p_stDevice;
extern GLI_tdstD3DMatrix GLI_DX8_g_stIdentityMatrix;
extern AI_tdstToby *AI_g_a_stToby;
extern GLI_tdstMaterial *AI_g_hTobyMaterial;

ubiS8 GLIDX8_fnc_IsTnLHardware(void);
void GLI_DRV_fn_vDX8Error(ubiS32 hResult);
void GLI_vEndWorldSprites(void);
void GLI_fn_vSetRenderParametersBeforeTransparencyFace(void);
void DrawToby(AI_tdstTobySegment *p_stSegment);
void GAM_fn_vPushAllocMode(ubiS32 eMode);
void GAM_fn_vPopAllocMode(void);

/* Usages et réserves Direct3D | EN: Direct3D usages and pools */
#define D3DUSAGE_WRITEONLY 0x200u
#define D3DUSAGE_SOFTWAREPROCESSING 0x10u
#define D3DPOOL_DEFAULT 0
#define D3DPOOL_SYSTEMMEM 2
#define D3DFMT_INDEX16 101
#define D3DFVF_XYZ 0x002u
#define D3DFVF_NORMAL 0x010u
#define D3DFVF_TEXCOUNT_SHIFT 8

/* Premier octet de GLI_g_a_ucDownloadBuffer : drapeaux d'accès aux tampons Direct3D partagés (supposé)
 * EN: First byte of GLI_g_a_ucDownloadBuffer: access flags of the shared Direct3D buffers (assumed) */
#define GLI_M_ucDX8BufferFlags (GLI_g_a_ucDownloadBuffer[0])
#define GLI_C_ucDX8BufferBusy 0x01              /* tampon occupé ailleurs : attendre
                                                 * EN: buffer busy elsewhere: wait */
#define GLI_C_ucDX8BufferCreating 0x02          /* création de tampon en cours | EN: buffer creation in progress */

#define GLI_C_ucDX8ElementDataChannel 1        /* canal mémoire des blocs GLI_tdstDX8ElementData
                                                * EN: memory channel of the GLI_tdstDX8ElementData blocks */
#define GLI_C_lMaxUVSetsInFVF 5                 /* au-delà, le format ne déclare pas de coordonnées de texture
                                                 * EN: beyond this, the format does not declare texture coordinates */

#define GLI_C_ulDrawMaskToby 0xFFFFFBFFu        /* -1025 : masque de dessin des rubans Toby
                                                 * EN: -1025: draw mask of Toby ribbons */
#define GLI_C_ulRenderFlagTransparent 0x8000u   /* BIG->ulRenderFlags : rendu transparent
                                                 * EN: BIG->ulRenderFlags: transparent rendering */

/* Attente de la fin d'un usage concurrent des tampons partagés. Sic : l'original ne lit les drapeaux qu'une fois ;
 * si le bit « occupé » est posé, il boucle sans fin au lieu d'attendre qu'il retombe.
 * EN: Wait for the end of a concurrent use of the shared buffers. Sic: the original reads the flags only once;
 * if the "busy" bit is set, it loops forever instead of waiting for it to clear. */
static void GLI_fn_vWaitDX8BufferNotBusy(void)
{
    ubiU8 ucFlags = GLI_M_ucDX8BufferFlags;

    if (ucFlags & GLI_C_ucDX8BufferBusy)
        for (;;) {
        }
}

/* ==== Tampons Direct3D des éléments de triangles indexés ================================================
 * EN: ==== Direct3D buffers of indexed triangles elements ==================================================== */

/* 0x11c9b0 : prépare un tampon de sommets commun à tous les éléments (triangles indexés) de p_stObj, à remplir
 * par copie : tous doivent avoir déjà leurs tampons, avec la même taille de sommet. Tampon créé de la taille
 * cumulée (format du dernier élément) puis verrouillé (*p_p_ulData). Faux si impossible.
 * EN: prepare a vertex buffer common to all elements (indexed triangles) of p_stObj, to be filled
 * by copy: all must already have their buffers, with the same vertex size. Buffer created with the cumulative
 * size (format of the last element) then locked (*p_p_ulData). False if impossible. */
ubiU8 GLI_DX8_bPrepareDuplicateVertexBufferForIndexedTriangleElement(GEO_tdstGeometricObject *p_stObj,
                                                                     IDirect3DVertexBuffer8 **p_p_stVertexBuffer,
                                                                     ubiU32 **p_p_ulData)
{
    ubiU32 ulStride = 0;
    ubiS32 bFirst = 1;
    ubiU32 ulUsage = D3DUSAGE_WRITEONLY;
    ubiU32 ulSize = 0;
    ubiU32 ulFormat = 0;
    ubiS16 xElem;
    GLI_tdstDX8ElementData *p_stData;
    DX8_HRESULT hResult;

    *p_p_stVertexBuffer = NULL;
    if (!GLIDX8_fnc_IsTnLHardware())
        ulUsage |= D3DUSAGE_SOFTWAREPROCESSING;
    for (xElem = 0; xElem < p_stObj->xNbElements; xElem++) {
        if (p_stObj->d_xListOfElementsTypes[xElem] != GEO_C_xElementIndexedTriangles)
            continue;
        p_stData = (GLI_tdstDX8ElementData *)
                       ((GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[xElem])->p_stDX8Data;
        if (p_stData == NULL)
            return 0;
        if (bFirst) {
            ulStride = p_stData->ulVertexStride;
            bFirst = 0;
        } else if (p_stData->ulVertexStride != ulStride) {
            return 0;
        }
    }
    for (xElem = 0; xElem < p_stObj->xNbElements; xElem++) {
        if (p_stObj->d_xListOfElementsTypes[xElem] != GEO_C_xElementIndexedTriangles)
            continue;
        p_stData = (GLI_tdstDX8ElementData *)
                       ((GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[xElem])->p_stDX8Data;
        if (p_stData == NULL)
            return 0;
        ulSize += p_stData->ulNbVertices * p_stData->ulVertexStride;
        ulFormat = p_stData->ulVertexFormat;
    }
    GLI_fn_vWaitDX8BufferNotBusy();
    GLI_M_ucDX8BufferFlags |= GLI_C_ucDX8BufferCreating;
    hResult = IDirect3DDevice8_CreateVertexBuffer(GLI_DX8_g_p_stDevice, ulSize, ulUsage, ulFormat, D3DPOOL_DEFAULT,
                                                  p_p_stVertexBuffer);
    if (hResult < 0) {
        GLI_M_ucDX8BufferFlags &= (ubiU8)~GLI_C_ucDX8BufferCreating;
        return 0;
    }
    if (IDirect3DVertexBuffer8_Lock(*p_p_stVertexBuffer, 0, 0, (ubiU8 **)p_p_ulData, D3DLOCK_DISCARD) < 0) {
        IDirect3DVertexBuffer8_Release(*p_p_stVertexBuffer);
        GLI_M_ucDX8BufferFlags &= (ubiU8)~GLI_C_ucDX8BufferCreating;
        return 0;
    }
    GLI_M_ucDX8BufferFlags &= (ubiU8)~GLI_C_ucDX8BufferCreating;
    return 1;
}

/* 0x11c140 : tampons Direct3D d'un élément (triangles indexés) recalculé à chaque trame : sommets (position,
 * normale, un couple de coordonnées par jeu de texture) pour tous les points de l'objet, index 16 bits des faces,
 * et bloc de description. Faux en cas d'échec.
 * EN: Direct3D buffers of an element (indexed triangles) recomputed at each frame: vertices (position,
 * normal, one coordinate pair per texture set) for all the object's points, 16-bit face indices,
 * and description block. False on failure. */
ubiU8 GLI_DX8_bCreateVertexBuffersForRealTimeComputedEIT(GEO_tdstGeometricObject *p_stObj, ubiS16 xElement)
{
    GEO_tdstElementIndexedTriangles *p_stElement =
        (GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[xElement];
    ubiU32 ulUsage = D3DUSAGE_WRITEONLY;
    ubiU32 ulFormat = D3DFVF_XYZ | D3DFVF_NORMAL;
    ubiU32 ulNbWords = 6;                       /* position et normale | EN: position and normal */
    ubiS16 xNbUVSets, i;
    IDirect3DVertexBuffer8 *p_stVertexBuffer;
    IDirect3DIndexBuffer8 *p_stIndexBuffer;
    GLI_tdstDX8ElementData *p_stData;
    DX8_HRESULT hResult;

    if (!GLIDX8_fnc_IsTnLHardware())
        ulUsage |= D3DUSAGE_SOFTWAREPROCESSING;
    xNbUVSets = p_stElement->xNbUVSets;
    if (xNbUVSets >= 1 && xNbUVSets <= GLI_C_lMaxUVSetsInFVF)
        ulFormat |= (ubiU32)xNbUVSets << D3DFVF_TEXCOUNT_SHIFT;
    for (i = 0; i < xNbUVSets; i++)
        ulNbWords += 2;
    p_stElement->xNbIndexUsedByElement = p_stObj->xNbPoints;
    hResult = IDirect3DDevice8_CreateVertexBuffer(GLI_DX8_g_p_stDevice, p_stObj->xNbPoints * ulNbWords * 4, ulUsage,
                                                  ulFormat, D3DPOOL_DEFAULT, &p_stVertexBuffer);
    if (hResult < 0) {
        GLI_DRV_fn_vDX8Error(hResult);
        return 0;
    }
    hResult = IDirect3DDevice8_CreateIndexBuffer(GLI_DX8_g_p_stDevice, p_stElement->xNbFaces * 6, ulUsage,
                                                 D3DFMT_INDEX16, D3DPOOL_SYSTEMMEM, &p_stIndexBuffer);
    if (hResult < 0) {
        GLI_DRV_fn_vDX8Error(hResult);
        return 0;
    }
    /* bloc de description suivi d'un index par sommet et par jeu (n° du point compris)
     * EN: description block followed by one index per vertex and per set (point number included) */
    p_stData = (GLI_tdstDX8ElementData *)HMU_fn_p_vMalloc(
        sizeof(GLI_tdstDX8ElementData) + (ubiU32)(p_stObj->xNbPoints * (p_stElement->xNbUVSets + 1)) * 2,
        GLI_C_ucDX8ElementDataChannel);
    if (p_stData == NULL) {
        IDirect3DVertexBuffer8_Release(p_stVertexBuffer);   /* sic : le tampon d'index n'est pas libéré
                                                             * EN: sic: the index buffer is not freed */
        return 0;
    }
    p_stData->ulNbVertices = (ubiU32)p_stObj->xNbPoints;
    p_stData->p_stVertexBuffer = p_stVertexBuffer;
    p_stData->p_stIndexBuffer = p_stIndexBuffer;
    p_stData->ulVertexStride = ulNbWords * 4;
    p_stData->ulVertexFormat = ulFormat;
    p_stData->ulFirstVertex = 0;
    p_stData->ulFirstSharedVertex = 0;
    p_stData->p_vSharedData = NULL;
    p_stData->ulUnknown3c = 0;
    for (i = 0; i < GLI_C_lNbExtraBuffers; i++)
        p_stData->a5_p_stExtraBuffers[i] = NULL;
    p_stElement->p_stDX8Data = p_stData;
    return 1;
}

/* ---- 0x11cc70 : tampons d'un élément de triangles indexés ----------------------------------------------
 * EN: ---- 0x11cc70: buffers of an indexed triangles element ------------------------------------------------ */

#define D3DFVF_DIFFUSE 0x040u
#define GLI_C_ulDX8VertexColorAlpha 0xFF000000u /* couleur précalculée rendue opaque
                                                 * EN: precomputed color made opaque */
#define GLI_C_ulMatColorOpaque 0x04000000u      /* xMaterialType : couleurs des sommets opaques (supposé)
                                                 * EN: xMaterialType: opaque vertex colors (assumed) */
#define GLI_C_ucStageFlagSkip 0x40              /* c_Flags : étage sauté (supposé)
                                                 * EN: c_Flags: stage skipped (assumed) */
#define GLI_C_ulMultiTextureTypeDual 2          /* ulMultiTextureType : deux textures, coordonnées communes (supposé)
                                                 * EN: ulMultiTextureType: two textures, shared coordinates (assumed) */
#define GLI_C_ucTexOpOverLight 3                /* c_Operator de l'étage 0 : surbrillance par la table de 512
                                                 * EN: c_Operator of stage 0: highlight through the 512 table */
#define GLI_C_ucTexOpWater 10                   /* c_Operator posé sur l'étage 0 de l'eau (supposé)
                                                 * EN: c_Operator set on the water's stage 0 (assumed) */
#define GLI_C_ulTexPropWater 0x200u             /* ulTextureProperties de l'étage « watereffect » (supposé)
                                                 * EN: ulTextureProperties of the "watereffect" stage (assumed) */
#define GLI_C_ulSFXWaterV7 0x00000002u          /* ulSFXOptions / ulSFXCaps : eau
                                                 * EN: ulSFXOptions / ulSFXCaps: water */
#define GLI_C_ulSFXHeatV7 0x00000004u           /* ulSFXOptions / ulSFXCaps : chaleur
                                                 * EN: ulSFXOptions / ulSFXCaps: heat */
#define GLI_C_lTransitionBlocFirst 2            /* fn_lGetTransitionBloc : bloc qui choisit le mode 1
                                                 * EN: fn_lGetTransitionBloc: block that chooses mode 1 */
#define GLI_C_xDefaultLightMapU 0.5f            /* coordonnée fixe des jeux sans valeur
                                                 * EN: fixed coordinate of sets without a value */

ubiS16 ISI_fn_xGetNbVertexRLI(void *hISI);
ISI_tdstColor_GLI *ISI_fn_dGetVertexRLI(void *hISI);
void *ISI_fn_dGetVertexRLILODLightMapU(void *hISI, ubiS16 xLOD);
ubiU32 *ISI_ColISIToRGB(ubiU32 *d_ulDst, ISI_tdstColor_GLI *d_stSrc, ubiU32 ulNb, float *d_xFactors);
void ISI_ColISIToRGBForLightmapWithoutTexture(ubiU32 *d_ulDst, ISI_tdstColor_GLI *d_stSrc, ubiU32 ulNb,
                                              float *d_xFactors);
ubiS32 fn_lGetTransitionBloc(void);
void HMU_fn_vSetMemoriesInTransition1Mode(void);
void HMU_fn_vSetMemoriesInTransition2Mode(void);
ACP_tdxBool WAT_bIsWaterMaterial(GEO_tdstElementIndexedTriangles *p_stElement);
void WAT_vSetTextureSize(ubiU32 ulSize);
void WAT_vSetVertexBuffer(ubiU32 ulFVF, ubiU8 *p_ucVertices, ubiU32 ePrimitiveType, ubiU32 ulNbVertices,
                          ubiU32 ulPrimitiveCount, IDirect3DIndexBuffer8 *p_stIndexBuffer);
ACP_tdxBool HEA_bIsHeatMaterial(GEO_tdstElementIndexedTriangles *p_stElement);
void HEA_vSetTextureSize(ubiU32 ulSize);
ubiU8 HEA_bInit(GLI_tdstMaterial *p_stMat);
extern float GLI_g_a512_xOverLightCoef[];
#ifdef R3_NATIVE
void R3N_fn_vXboxGradeRLI(ubiU32 *d_ulColors, ubiU32 ulNb);
#endif
extern ubiU32 WAT_g_ulWaterTextureStage;
extern ubiU32 HEA_g_ulHeatTextureStage;

/* Abandon de la création : drapeau « création en cours » retombé, échec rendu
 * EN: Creation abort: "creation in progress" flag cleared, failure returned */
static ubiU8 GLI_fn_bEndCreation(ubiU8 bResult)
{
    GLI_M_ucDX8BufferFlags &= (ubiU8)~GLI_C_ucDX8BufferCreating;
    return bResult;
}

/* Couleurs précalculées (RLI) des points de l'élément, en ARGB : surbrillance (étage 0 en surbrillance ou
 * transparence des sommets venue de l'objet), sinon brutes, ou pour une carte d'éclairage sans texture
 * EN: Precomputed colors (RLI) of the element's points, in ARGB: highlight (highlighted stage 0 or
 * vertex transparency coming from the object), otherwise raw, or for a lightmap without texture */
static void GLI_fn_vConvertRLIColors(GEO_tdstGeometricObject *p_stObj, GEO_tdstElementIndexedTriangles *p_stElement,
                                     void *hISI, ubiU32 *d_ulColors, ISI_tdstColor_GLI *d_stRLI,
                                     float *d_xLightMapU, ubiU8 bLightMap)
{
    GLI_tdstMaterial *p_stMat = p_stElement->hMaterial;

    if (p_stMat->a_stMultiMaterial[0].c_Operator == GLI_C_ucTexOpOverLight
        || (p_stObj != NULL && p_stObj->d_dfVertexTransparency != NULL && p_stObj->bVT_Used_As_Sinus_Percent == 0
            && ((void **)p_stObj->d_dfVertexTransparency)[p_stMat->a_stMultiMaterial[0].ulVTSource] != NULL))
        ISI_ColISIToRGB(d_ulColors, d_stRLI, (ubiU32)ISI_fn_xGetNbVertexRLI(hISI), GLI_g_a512_xOverLightCoef);
    else if (GLI_DX8_g_stDriverInfo.ulMaxStreams == 0 || bLightMap == 0)
        ISI_ColISIToRGB(d_ulColors, d_stRLI, (ubiU32)ISI_fn_xGetNbVertexRLI(hISI), NULL);
    else
        ISI_ColISIToRGBForLightmapWithoutTexture(d_ulColors, d_stRLI, (ubiU32)ISI_fn_xGetNbVertexRLI(hISI),
                                                 d_xLightMapU);
#ifdef R3_NATIVE
    /* « restauré » : étalonnage de la version Xbox (port/glue/r3_xbox_grading.c ; sans effet par défaut)
     * EN: "restauré": color grading of the Xbox version (port/glue/r3_xbox_grading.c; no effect by default) */
    R3N_fn_vXboxGradeRLI(d_ulColors, (ubiU32)ISI_fn_xGetNbVertexRLI(hISI));
#endif
}

/* Cherche parmi les xNbDone sommets déjà écrits celui du même point avec les mêmes index de texture (jeux espacés de
 * xNbFaces * 3 index) ; s'il existe, son numéro est écrit dans *p_uwIndex. Vrai si trouvé.
 * EN: Look among the xNbDone vertices already written for that of the same point with the same texture indices
 * (sets spaced xNbFaces * 3 indices apart); if it exists, its number is written to *p_uwIndex. True if found. */
static ubiS32 GLI_fn_bFindSameVertex(GEO_tdstElementIndexedTriangles *p_stElement, GLI_tdstDX8ElementData *p_stData,
                                     ubiS16 xNbDone, ubiS16 *p_xFace, ubiS16 *p_xUV, ubiU16 *p_uwIndex)
{
    ubiS32 bFound = 0;
    ubiS32 lUVStride = p_stElement->xNbFaces * 3;
    ubiS16 xVertex, xSet;
    ubiS32 lNbSets, lBase;

    for (xVertex = 0; xVertex < xNbDone; xVertex++) {
        lNbSets = p_stElement->xNbUVSets;
        lBase = (lNbSets + 1) * xVertex;
        if (*p_xFace != (ubiU16)p_stData->a_xVertexIndices[lBase])
            continue;
        bFound = 1;
        for (xSet = 0; xSet < lNbSets; xSet++)
            if ((ubiU16)p_stData->a_xVertexIndices[lBase + xSet + 1] != p_xUV[xSet * lUVStride])
                bFound = 0;
        if (bFound == 1) {
            *p_uwIndex = (ubiU16)xVertex;
            return 1;
        }
    }
    return bFound;
}

/* Écrit le sommet n° xVertex (point *p_xFace, index de texture p_xUV[jeu * xNbFaces * 3]), et son numéro dans
 * *p_uwIndex, à *p_p_ucVertex :
 * position, normale, couleur précalculée, coordonnées de chaque jeu, puis coordonnées de la carte d'éclairage
 * EN: Write vertex #xVertex (point *p_xFace, texture indices p_xUV[jeu * xNbFaces * 3]), and its number to
 * *p_uwIndex, at *p_p_ucVertex:
 * position, normal, precomputed color, coordinates of each set, then lightmap coordinates */
static void GLI_fn_vWriteNewVertex(GEO_tdstGeometricObject *p_stObj, GEO_tdstElementIndexedTriangles *p_stElement,
                                   GLI_tdstDX8ElementData *p_stData, ubiS16 xVertex, ubiS16 *p_xFace, ubiS16 *p_xUV,
                                   ubiU16 *p_uwIndex, void *hISI, ubiU8 bLightMap, ubiU32 *d_ulColors, float *d_xLightMapU,
                                   ubiU8 **p_p_ucVertex)
{
    ubiS16 xSet;
    ubiU32 ulColor;

    p_stData->a_xVertexIndices[(p_stElement->xNbUVSets + 1) * xVertex] = *p_xFace;
    *p_uwIndex = (ubiU16)xVertex;
    R3_MemMove(*p_p_ucVertex, &p_stObj->d_stListOfPoints[*p_xFace], sizeof(MTH3D_tdstVector));
    *p_p_ucVertex += sizeof(MTH3D_tdstVector);
    R3_MemMove(*p_p_ucVertex, &p_stObj->d_stListOfPointsNormals[*p_xFace], sizeof(MTH3D_tdstVector));
    *p_p_ucVertex += sizeof(MTH3D_tdstVector);
    if (hISI != NULL) {
        ulColor = d_ulColors[*p_xFace];
        if (p_stElement->hMaterial->xMaterialType & GLI_C_ulMatColorOpaque)
            ulColor |= GLI_C_ulDX8VertexColorAlpha;
        *(ubiU32 *)*p_p_ucVertex = ulColor;
        *p_p_ucVertex += sizeof(ubiU32);
    }
    for (xSet = 0; xSet < p_stElement->xNbUVSets; xSet++) {
        p_stData->a_xVertexIndices[(p_stElement->xNbUVSets + 1) * xVertex + xSet + 1] =
            p_xUV[xSet * p_stElement->xNbFaces * 3];
        *(ACP_tdst2DUVValues *)*p_p_ucVertex =
            p_stElement->d_stListOfUV[p_xUV[xSet * p_stElement->xNbFaces * 3]];
        *p_p_ucVertex += sizeof(ACP_tdst2DUVValues);
    }
    if (p_stElement->hMaterial->ulMultiTextureType != GLI_C_ulMultiTextureTypeDual && hISI != NULL
        && bLightMap != 0) {
        ((float *)*p_p_ucVertex)[0] = GLI_C_xDefaultLightMapU;
        ((float *)*p_p_ucVertex)[1] = d_xLightMapU[*p_xFace];
        *p_p_ucVertex += sizeof(ACP_tdst2DUVValues);
    }
    if (hISI == NULL) {
        ((float *)*p_p_ucVertex)[0] = GLI_C_xDefaultLightMapU;
        ((float *)*p_p_ucVertex)[1] = GLI_C_xDefaultLightMapU;
        *p_p_ucVertex += sizeof(ACP_tdst2DUVValues);
    }
    if (p_stElement->hMaterial->ulMultiTextureType == GLI_C_ulMultiTextureTypeDual && p_stElement->xNbUVSets == 1)
        *p_p_ucVertex += sizeof(ACP_tdst2DUVValues);
}

/* Effets eau et chaleur du matériau de l'élément (si activés et disponibles)
 * EN: Water and heat effects of the element material (if enabled and available) */
static void GLI_fn_vInitElementSFX(GEO_tdstElementIndexedTriangles *p_stElement, ubiU32 ulFormat,
                                   ubiU8 *p_ucVertices, ubiU32 ulNbVertices, IDirect3DIndexBuffer8 *p_stIndexBuffer)
{
    GLI_tdstMaterial *p_stMat;

    if ((GLI_BIG_GLOBALS->ulSFXOptions & GLI_C_ulSFXWaterV7) == GLI_C_ulSFXWaterV7
        && (GLI_BIG_GLOBALS->ulSFXCaps & GLI_C_ulSFXWaterV7) == GLI_C_ulSFXWaterV7
        && WAT_bIsWaterMaterial(p_stElement)) {
        WAT_vSetTextureSize(
            p_stElement->hMaterial->a_stMultiMaterial[WAT_g_ulWaterTextureStage].pst_Texture->lRealWidth);
        WAT_vSetVertexBuffer(ulFormat, p_ucVertices, D3DPT_TRIANGLELIST, ulNbVertices,
                             (ubiU32)p_stElement->xNbFaces, p_stIndexBuffer);
        p_stMat = p_stElement->hMaterial;
        if (WAT_g_ulWaterTextureStage == 0)
            p_stMat->a_stMultiMaterial[0].ulTextureProperties |= GLI_C_ulTexPropWater;
        else
            p_stMat->a_stMultiMaterial[WAT_g_ulWaterTextureStage].c_Operator = GLI_C_ucTexOpWater;
    }
    if ((GLI_BIG_GLOBALS->ulSFXOptions & GLI_C_ulSFXHeatV7) == GLI_C_ulSFXHeatV7
        && (GLI_BIG_GLOBALS->ulSFXCaps & GLI_C_ulSFXHeatV7) == GLI_C_ulSFXHeatV7
        && HEA_bIsHeatMaterial(p_stElement)) {
        HEA_vSetTextureSize(
            p_stElement->hMaterial->a_stMultiMaterial[HEA_g_ulHeatTextureStage].pst_Texture->lRealWidth);
        HEA_bInit(p_stElement->hMaterial);
    }
}

/* 0x11cc70 : tampons Direct3D de l'élément xElement (triangles indexés) de p_stObj : sommets distincts (point et index
 * de texture), avec la couleur précalculée de hISI s'il y en a une et les coordonnées de la carte d'éclairage si
 * bLightMap ; index 16 bits des faces ; bloc de description. Rien à faire (vrai) si l'élément a déjà ses tampons ou
 * génère des sprites. ulNbPoints n'est pas lu. Faux en cas d'échec.
 * EN: Direct3D buffers of element xElement (indexed triangles) of p_stObj: distinct vertices (point and texture
 * indices), with the precomputed color of hISI if there is one and the lightmap coordinates if
 * bLightMap; 16-bit face indices; description block. Nothing to do (true) if the element already has its buffers
 * or generates sprites. ulNbPoints is not read. False on failure. */
ACP_tdxBool GLI_DX8_bCreateVertexBufferForIndexedTriangleElement(GEO_tdstGeometricObject *p_stObj, void *hISI,
                                                                 ubiS16 xElement, ubiU32 ulNbPoints, ubiU8 bLightMap)
{
    GEO_tdstElementIndexedTriangles *p_stElement =
        (GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[xElement];
    ubiU32 ulUsage = D3DUSAGE_WRITEONLY;
    ubiU32 ulFormat, ulNbWords;
    ubiS16 xNbUVSets, i, xNbVertices, xNbDone, xFace;
    volatile ubiU8 *p_ucStageFlags;
    IDirect3DVertexBuffer8 *p_stVertexBuffer;
    IDirect3DIndexBuffer8 *p_stIndexBuffer;
    GLI_tdstDX8ElementData *p_stData;
    ubiU8 *p_ucVertex, *p_ucVertices;
    ubiU16 *p_uwIndex;
    ubiU32 *d_ulColors;
    ISI_tdstColor_GLI *d_stRLI = NULL;
    float *d_xLightMapU;
    ubiS16 *p_xFace, *p_xUV;
    DX8_HRESULT hResult;

    (void)ulNbPoints;
    if (p_stElement->p_stDX8Data != NULL || GLI_Material_IsSpriteGenerator(p_stElement->hMaterial))
        return 1;
    if (GLI_DX8_g_stDriverInfo.ulMaxStreams == 0) {
        p_stElement->xValue32 = 0;
        p_stElement->ulMultiTextureMode = GLI_C_ulMultiTextureNone;
    }
    if (!GLIDX8_fnc_IsTnLHardware())
        ulUsage |= D3DUSAGE_SOFTWAREPROCESSING;
    if (hISI != NULL) {
        ulFormat = D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_DIFFUSE;
        ulNbWords = 7;                          /* position, normale, couleur | EN: position, normal, color */
    } else {
        ulFormat = D3DFVF_XYZ | D3DFVF_NORMAL;
        ulNbWords = 6;
    }
    /* Reste d'un décompte des étages sautés, au résultat inutilisé (lecture gardée : elle ne s'arrête qu'au premier
     * étage sans le drapeau)
     * EN: Remnant of a count of skipped stages, with an unused result (read kept: it only stops at the first
     * stage without the flag) */
    p_ucStageFlags = &p_stElement->hMaterial->a_stMultiMaterial[0].c_Flags;
    while (*p_ucStageFlags & GLI_C_ucStageFlagSkip)
        p_ucStageFlags += sizeof(GLI_tdstMultiTextureMaterial);
    /* jeux de coordonnées du format : un de plus pour la carte d'éclairage, ou sans éclairage précalculé un jeu fixe
     * (0.5, 0.5)
     * EN: coordinate sets of the format: one more for the lightmap, or without precomputed lighting a fixed set
     * (0.5, 0.5) */
    if (hISI != NULL && bLightMap != 0)
        p_stElement->xNbUVSets++;
    if (hISI == NULL)
        p_stElement->xNbUVSets++;
    if (p_stElement->hMaterial->ulMultiTextureType == GLI_C_ulMultiTextureTypeDual) {
        ulFormat |= 2u << D3DFVF_TEXCOUNT_SHIFT;
    } else {
        xNbUVSets = p_stElement->xNbUVSets;
        if (xNbUVSets >= 1 && xNbUVSets <= GLI_C_lMaxUVSetsInFVF)
            ulFormat |= (ubiU32)xNbUVSets << D3DFVF_TEXCOUNT_SHIFT;
        for (i = 0; i < xNbUVSets; i++)
            ulNbWords += 2;
    }
    if (hISI != NULL && bLightMap != 0)
        p_stElement->xNbUVSets--;
    if (hISI == NULL)
        p_stElement->xNbUVSets--;
    if (p_stElement->xNbIndexUsedByElement == 0)
        p_stElement->xNbIndexUsedByElement = p_stObj->xNbPoints;
    xNbVertices = (ubiS16)GLI_DX8_ulNbOfDifferentPointsForVB(p_stElement);

    GLI_fn_vWaitDX8BufferNotBusy();
    GLI_M_ucDX8BufferFlags |= GLI_C_ucDX8BufferCreating;
    hResult = IDirect3DDevice8_CreateVertexBuffer(GLI_DX8_g_p_stDevice, (ubiU32)(xNbVertices * (ubiS32)ulNbWords) * 4,
                                                  ulUsage, ulFormat, D3DPOOL_DEFAULT, &p_stVertexBuffer);
    if (hResult < 0) {
        GLI_M_ucDX8BufferFlags &= (ubiU8)~GLI_C_ucDX8BufferCreating;
        GLI_DRV_fn_vDX8Error(hResult);
        return 0;
    }
    hResult = IDirect3DDevice8_CreateIndexBuffer(GLI_DX8_g_p_stDevice, p_stElement->xNbFaces * 6, ulUsage,
                                                 D3DFMT_INDEX16, D3DPOOL_SYSTEMMEM, &p_stIndexBuffer);
    if (hResult < 0) {
        GLI_M_ucDX8BufferFlags &= (ubiU8)~GLI_C_ucDX8BufferCreating;
        GLI_DRV_fn_vDX8Error(hResult);
        return 0;
    }
    d_ulColors = NULL;
    d_xLightMapU = NULL;
    if (IDirect3DVertexBuffer8_Lock(p_stVertexBuffer, 0, 0, &p_ucVertex, D3DLOCK_DISCARD) < 0) {
        IDirect3DVertexBuffer8_Release(p_stVertexBuffer);   /* sic : le tampon d'index n'est pas libéré
                                                             * EN: sic: the index buffer is not freed */
        return GLI_fn_bEndCreation(0);
    }
    p_ucVertices = p_ucVertex;

    /* bloc de description, dans la mémoire du niveau ou de la transition
     * EN: description block, in level or transition memory */
    if ((ubiU8)fn_bLevelHasTransitionMemory()) {
        if (fn_lGetTransitionBloc() == GLI_C_lTransitionBlocFirst)
            HMU_fn_vSetMemoriesInTransition1Mode();
        else
            HMU_fn_vSetMemoriesInTransition2Mode();
    }
    p_stData = (GLI_tdstDX8ElementData *)HMU_fn_p_vMalloc(
        (ubiU32)(xNbVertices * (p_stElement->xNbUVSets + 1)) * 2 + sizeof(GLI_tdstDX8ElementData),
        GLI_C_ucDX8ElementDataChannel);
    if ((ubiU8)fn_bLevelHasTransitionMemory())
        GAM_fn_vSetEngineInLevelMode();
    if (p_stData == NULL) {
        IDirect3DVertexBuffer8_Release(p_stVertexBuffer);
        IDirect3DIndexBuffer8_Release(p_stIndexBuffer);
        return GLI_fn_bEndCreation(0);
    }
    p_stData->ulMaterialLastModified = 2;
    p_stData->p_stVertexBuffer = p_stVertexBuffer;
    p_stData->p_stIndexBuffer = p_stIndexBuffer;
    p_stData->ulVertexStride = ulNbWords * 4;
    p_stData->ulVertexFormat = ulFormat;
    p_stData->ulUnknown3c = 0;
    p_stData->ulFirstVertex = 0;
    p_stData->ulFirstSharedVertex = 0;
    p_stData->p_vSharedData = NULL;
    for (i = 0; i < GLI_C_lNbExtraBuffers; i++)
        p_stData->a5_p_stExtraBuffers[i] = NULL;
    if (IDirect3DIndexBuffer8_Lock(p_stIndexBuffer, 0, 0, (ubiU8 **)&p_uwIndex, D3DLOCK_DISCARD) < 0) {
        IDirect3DIndexBuffer8_Release(p_stIndexBuffer);     /* sic : ni le tampon de sommets ni le bloc libérés
                                                             * EN: sic: neither the vertex buffer nor the block freed */
        return GLI_fn_bEndCreation(0);
    }
    p_xFace = &p_stElement->d_stListOfFacesTripled[0].a3_xIndex[0];
    p_xUV = &p_stElement->d_stListOfFacesTripledIndexOfUV[0].a3_xIndex[0];

    /* couleurs précalculées des points | EN: precomputed point colors */
    if (hISI != NULL) {
        d_ulColors = (ubiU32 *)HMU_fn_p_vMalloc((ubiU32)ISI_fn_xGetNbVertexRLI(hISI) * 4, 1);
        d_stRLI = ISI_fn_dGetVertexRLI(hISI);
        if (bLightMap != 0)
            d_xLightMapU = (float *)ISI_fn_dGetVertexRLILODLightMapU(hISI, 0);
        GLI_fn_vConvertRLIColors(p_stObj, p_stElement, hISI, d_ulColors, d_stRLI, d_xLightMapU, bLightMap);
    }
    p_stData->ulNbVertices = (ubiU32)xNbVertices;

    /* un sommet par couple (point, index de texture) distinct ; chaque coin de face pointe sur le sien
     * EN: one vertex per distinct (point, texture index) pair; each face corner points to its own */
    xNbDone = 0;
    for (xFace = 0; xFace < p_stElement->xNbFaces * 3; xFace++, p_uwIndex++, p_xFace++, p_xUV++) {
        if (GLI_fn_bFindSameVertex(p_stElement, p_stData, xNbDone, p_xFace, p_xUV, p_uwIndex))
            continue;
        GLI_fn_vWriteNewVertex(p_stObj, p_stElement, p_stData, xNbDone, p_xFace, p_xUV, p_uwIndex, hISI, bLightMap,
                               d_ulColors, d_xLightMapU, &p_ucVertex);
        xNbDone++;
    }

    GLI_fn_vInitElementSFX(p_stElement, ulFormat, p_ucVertices, (ubiU32)xNbVertices, p_stIndexBuffer);
    if (hISI != NULL && bLightMap != 0)
        p_stData->ulLightMapUVSet = (ubiU32)p_stElement->xNbUVSets;
    else
        p_stData->ulLightMapUVSet = 0xFFFFFFFFu;
    if (d_ulColors != NULL)
        HMU_fn_vFree((void **)&d_ulColors, 1);
    if (IDirect3DVertexBuffer8_Unlock(p_stVertexBuffer) < 0) {
        IDirect3DVertexBuffer8_Release(p_stVertexBuffer);
        HMU_fn_vFree((void **)&p_stData, GLI_C_ucDX8ElementDataChannel);
        return GLI_fn_bEndCreation(0);
    }
    if (IDirect3DIndexBuffer8_Unlock(p_stIndexBuffer) < 0) {
        IDirect3DVertexBuffer8_Release(p_stVertexBuffer);
        IDirect3DIndexBuffer8_Release(p_stIndexBuffer);
        HMU_fn_vFree((void **)&p_stData, GLI_C_ucDX8ElementDataChannel);
        return GLI_fn_bEndCreation(0);
    }
    GLI_M_ucDX8BufferFlags &= (ubiU8)~GLI_C_ucDX8BufferCreating;
    p_stElement->p_stDX8Data = p_stData;
    return 1;
}

/* ---- 0x11f350 : préparation des tableaux de géométrie -----------------------------------------------
 * EN: ---- 0x11f350: preparation of the geometry arrays --------------------------------------------------- */

#define GEO_C_xElementIndexedTrianglesBis 13    /* type d'élément accepté avec les triangles indexés (supposé)
                                                 * EN: element type accepted along with indexed triangles (assumed) */
#define GLI_C_lMaxVerticesPerArray 65535        /* index 16 bits | EN: 16-bit index */
#define GLI_C_lNbGeometricArrays 2
#define GLI_C_lMaxColorStreams 5
/* Jetons de déclaration de nuanceur de sommets (D3DVSD_…) | EN: Vertex shader declaration tokens (D3DVSD_…) */
#define D3DVSD_STREAM(n) (0x20000000u | (ubiU32)(n))
#define D3DVSD_REG(lReg, lType) (0x40000000u | ((ubiU32)(lType) << 16) | (ubiU32)(lReg))
#define D3DVSD_END 0xFFFFFFFFu
#define D3DVSDT_FLOAT2 1
#define D3DVSDT_FLOAT3 2
#define D3DVSDT_D3DCOLOR 4
#define GLI_C_lVSRegPosition 0
#define GLI_C_lVSRegNormal 3
#define GLI_C_lVSRegColor 5
#define GLI_C_lVSRegFirstUV 7
#define GLI_C_lMaxUVSetsInDeclaration 4
#define MB_ICONERROR 0x10u

extern ubiU8 GAM_g_bGeometricsOfFamilies;
extern ubiU32 GLI_g_ulGeometricArrayFVF;
extern ubiS32 GLI_g_bGeometricArrayColorStreams;
extern ubiS32 GLI_g_lGeometricArrayNbStages;
extern ubiS32 GLI_g_lGeometricArrayNbUVSets;
extern ubiS32 GLI_g_a2_lGeometricArrayNbVertices[GLI_C_lNbGeometricArrays];
extern ubiS32 GLI_g_lGeometricArrayNbVertices;
extern ubiS32 GLI_g_lGeometricArrayNbColors;
extern ubiS32 GLI_g_lGeometricArrayNbWords;
extern ubiS32 GLI_g_lGeometricArrayVertexSize;
extern IDirect3DVertexBuffer8 *GLI_g_a5x2_p_stGeometricArrayColorVB[GLI_C_lMaxColorStreams][GLI_C_lNbGeometricArrays];
extern IDirect3DVertexBuffer8 *GLI_g_a2_p_stGeometricArrayVB[GLI_C_lNbGeometricArrays];
extern void *GLI_g_a2_p_vGeometricArrayCopy[GLI_C_lNbGeometricArrays];
extern ubiS32 GLI_g_a2_lGeometricArraySize[GLI_C_lNbGeometricArrays];
extern ubiS8 GLI_g_cCurrentGeometricArray;
ACP_tdxBool GAM_fn_bIsEngineInFixMode(void);
void GAM_fn_vSetEngineInFixMode(void);

/* L'objet entre-t-il dans ce passage ? Avec bDeformable, seulement les objets déformables (sinus de transparence ou
 * déformation), sinon seulement les autres
 * EN: Does the object enter this pass? With bDeformable, only deformable objects (transparency sine or
 * deformation), otherwise only the others */
static ubiS32 GLI_fn_bObjectInArrayPass(GEO_tdstGeometricObject *p_stObj, ubiS32 bDeformable)
{
    if (bDeformable != 0 && p_stObj->bVT_Used_As_Sinus_Percent == 0 && p_stObj->bDeformable == 0)
        return 0;
    if (bDeformable == 0 && (p_stObj->bVT_Used_As_Sinus_Percent != 0 || p_stObj->bDeformable != 0))
        return 0;
    return 1;
}

/* Tous les éléments de l'objet sont-ils des triangles indexés (types 1 ou 13) ?
 * EN: Are all the object's elements indexed triangles (types 1 or 13)? */
static ubiS32 GLI_fn_bOnlyTriangleElements(GEO_tdstGeometricObject *p_stObj)
{
    ubiS32 lNb = p_stObj->xNbElements;
    ubiS16 *p_xType = p_stObj->d_xListOfElementsTypes;

    for (; lNb > 0; lNb--, p_xType++)
        if (*p_xType != GEO_C_xElementIndexedTriangles && *p_xType != GEO_C_xElementIndexedTrianglesBis)
            return 0;
    return 1;
}

/* Premier passage, pour un objet : multitexture optimisée de chaque élément (avec éclairage précalculé, d'après la
 * transparence des sommets ; sinon comme un personnage), jeux de coordonnées et étages de texture maximaux
 * EN: First pass, for one object: optimized multitexture of each element (with precomputed lighting, according
 * to the vertex transparency; otherwise like a character), maximum coordinate sets and texture stages */
static void GLI_fn_vScanObjectForArray(GEO_tdstGeometricObject *p_stObj, void *hISI, ubiS32 *p_lMaxUVSets,
                                       ubiS32 *p_lNbUVSets, ubiS32 *p_lMaxStages)
{
    GEO_tdstElementIndexedTriangles *p_stElement;
    GLI_tdstMaterial *p_stMat;
    volatile ubiU8 *p_ucStageFlags;
    ubiS32 lElem, lNb;

    for (lElem = 0; lElem < p_stObj->xNbElements; lElem++) {
        if (p_stObj->d_xListOfElementsTypes[lElem] != GEO_C_xElementIndexedTriangles)
            continue;
        p_stElement = (GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[lElem];
        if (GLI_Material_IsSpriteGenerator(p_stElement->hMaterial))
            continue;
        if (hISI != NULL)
            GLI_fn_vOptimizeMultiTexture(p_stElement, p_stObj->bVT_Used_As_Sinus_Percent == 0
                                                          ? (MTH_tdxReal **)p_stObj->d_dfVertexTransparency
                                                          : NULL);
        else
            GLI_fn_vOptimizeMultiTextureForCharacters(p_stElement);
        p_stMat = p_stElement->hMaterial;
        /* reste d'un décompte des étages sautés, au résultat inutilisé (voir 0x11cc70)
         * EN: remnant of a count of skipped stages, with an unused result (see 0x11cc70) */
        p_ucStageFlags = &p_stMat->a_stMultiMaterial[0].c_Flags;
        while (*p_ucStageFlags & GLI_C_ucStageFlagSkip)
            p_ucStageFlags += sizeof(GLI_tdstMultiTextureMaterial);
        lNb = p_stElement->xNbUVSets;
        if (hISI != NULL)
            lNb++;
        if (*p_lMaxUVSets < lNb)
            *p_lMaxUVSets = lNb;
        *p_lNbUVSets = *p_lMaxUVSets;
        lNb = p_stMat->ulNbTextureStages != 0 ? (ubiS32)p_stMat->ulNbTextureStages : 1;
        if (hISI != NULL)
            lNb++;
        if (*p_lMaxStages < lNb)
            *p_lMaxStages = lNb;
    }
}

/* Second passage, pour un objet : sommets de chaque élément comptés dans le tableau courant *p_p_lNbVertices ; un
 * élément qui le ferait dépasser 65535 sommets passe au tableau suivant (*p_lNbArrays + 1)
 * EN: Second pass, for one object: vertices of each element counted in the current array *p_p_lNbVertices; an
 * element that would push it past 65535 vertices moves to the next array (*p_lNbArrays + 1) */
static void GLI_fn_vCountObjectVertices(GEO_tdstGeometricObject *p_stObj, ubiS32 **p_p_lNbVertices,
                                        ubiS32 *p_lNbArrays)
{
    GEO_tdstElementIndexedTriangles *p_stElement;
    ubiS32 lElem, lNb;

    for (lElem = 0; lElem < p_stObj->xNbElements; lElem++) {
        if (p_stObj->d_xListOfElementsTypes[lElem] != GEO_C_xElementIndexedTriangles)
            continue;
        p_stElement = (GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[lElem];
        if (GLI_Material_IsSpriteGenerator(p_stElement->hMaterial))
            continue;
        if (p_stElement->hMaterial->ulMultiTextureType == GLI_C_ulMultiTextureTypeDual)
            continue;
        if (p_stElement->xNbIndexUsedByElement == 0)
            p_stElement->xNbIndexUsedByElement = p_stObj->xNbPoints;
        if (p_stElement->xValue32 != 0)
            lNb = p_stElement->xValue32;
        else
            lNb = (ubiS32)GLI_DX8_ulNbOfDifferentPointsForVB(p_stElement);
        **p_p_lNbVertices += lNb;
        if ((ubiU32)**p_p_lNbVertices > GLI_C_lMaxVerticesPerArray) {
            (*p_lNbArrays)++;
            **p_p_lNbVertices -= lNb;
            (*p_p_lNbVertices)[1] += lNb;
            (*p_p_lNbVertices)++;
        }
    }
}

/* Troisième passage : tampon de sommets (et sa copie en mémoire pour les familles) du tableau lArrayNo, et avec des
 * flux de couleurs, un tampon de couleurs par étage. Faux si une création échoue.
 * EN: Third pass: vertex buffer (and its in-memory copy for families) of array lArrayNo, and with
 * color streams, one color buffer per stage. False if a creation fails. */
static ubiS32 GLI_fn_bCreateGeometricArray(ubiS32 lArrayNo, ubiS32 lSize, ubiU32 ulUsage, ubiU32 ulFVF,
                                           ubiU32 ulColorUsage, ubiU32 ulColorSize, ubiS32 lInTransition)
{
    DX8_HRESULT hResult;
    ubiS32 lStage, bRestoreLevelMode;

    GLI_fn_vWaitDX8BufferNotBusy();
    GLI_M_ucDX8BufferFlags |= GLI_C_ucDX8BufferCreating;
    hResult = IDirect3DDevice8_CreateVertexBuffer(GLI_DX8_g_p_stDevice, (ubiU32)lSize, ulUsage, ulFVF, D3DPOOL_DEFAULT,
                                                  &GLI_g_a2_p_stGeometricArrayVB[lArrayNo]);
    if (hResult < 0) {
        GLI_M_ucDX8BufferFlags &= (ubiU8)~GLI_C_ucDX8BufferCreating;
        GLI_DRV_fn_vDX8Error(hResult);
        return 0;
    }
    /* le drapeau « création en cours » reste posé après une création réussie
     * EN: the "creation in progress" flag stays set after a successful creation */
    if (GAM_g_bGeometricsOfFamilies != 0) {
        if (lInTransition != 0) {
            bRestoreLevelMode = 0;
            if (!GAM_fn_bIsEngineInFixMode()) {
                GAM_fn_vSetEngineInFixMode();
                bRestoreLevelMode = 1;
            }
            GLI_g_a2_p_vGeometricArrayCopy[lArrayNo] = HMU_fn_p_vMalloc((ubiU32)lSize, 1);
            if (bRestoreLevelMode != 0)
                GAM_fn_vSetEngineInLevelMode();
        } else {
            GLI_g_a2_p_vGeometricArrayCopy[lArrayNo] = HMU_fn_p_vMalloc((ubiU32)lSize, 1);
        }
        GLI_g_a2_lGeometricArraySize[lArrayNo] = lSize;
    } else {
        GLI_g_a2_p_vGeometricArrayCopy[lArrayNo] = NULL;
    }
    if (GLI_g_bGeometricArrayColorStreams == 0)
        return 1;
    for (lStage = 0; lStage < GLI_g_lGeometricArrayNbStages; lStage++) {
        hResult = IDirect3DDevice8_CreateVertexBuffer(GLI_DX8_g_p_stDevice, ulColorSize, ulColorUsage, 0,
                                                      D3DPOOL_DEFAULT,
                                                      &GLI_g_a5x2_p_stGeometricArrayColorVB[lStage][lArrayNo]);
        if (hResult < 0) {
            GLI_M_ucDX8BufferFlags &= (ubiU8)~GLI_C_ucDX8BufferCreating;
            GLI_DRV_fn_vDX8Error(hResult);
            return 0;
        }
    }
    for (lStage = GLI_g_lGeometricArrayNbStages; lStage < GLI_C_lMaxColorStreams; lStage++)
        GLI_g_a5x2_p_stGeometricArrayColorVB[lStage][lArrayNo] = NULL;
    return 1;
}

/* Nuanceur de sommets des flux séparés (recréé) : flux 0 = position, normale et coordonnées de texture
 * (a_ulTokens), flux 1 = couleur
 * EN: Vertex shader of the separate streams (recreated): stream 0 = position, normal and texture coordinates
 * (a_ulTokens), stream 1 = color */
static void GLI_fn_vCreateGeometricArrayShader(const ubiU32 *a_ulTokens, ubiS32 lNbTokens)
{
    ubiU32 a_ulDeclaration[1 + 2 + GLI_C_lMaxUVSetsInDeclaration + 3];
    ubiS32 i;
    DX8_HRESULT hResult;

    if (GLI_g_bDriverIsOpen != 0) {
        IDirect3DDevice8_DeleteVertexShader(GLI_DX8_g_p_stDevice, (ubiU32)GLI_g_bDriverIsOpen);
        GLI_g_bDriverIsOpen = 0;
    }
    if (GLI_g_bDriverIsOpen != 0)
        return;
    a_ulDeclaration[0] = D3DVSD_STREAM(0);
    for (i = 0; i < lNbTokens; i++)
        a_ulDeclaration[1 + i] = a_ulTokens[i];
    a_ulDeclaration[1 + lNbTokens] = D3DVSD_STREAM(1);
    a_ulDeclaration[2 + lNbTokens] = D3DVSD_REG(GLI_C_lVSRegColor, D3DVSDT_D3DCOLOR);
    a_ulDeclaration[3 + lNbTokens] = D3DVSD_END;
    hResult = IDirect3DDevice8_CreateVertexShader(GLI_DX8_g_p_stDevice, a_ulDeclaration, NULL,
                                                  (ubiU32 *)&GLI_g_bDriverIsOpen, 0);
    if (hResult < 0)
        GLI_DRV_fn_vDX8Error(hResult);
}

/* 0x11f350 : prépare les tableaux de géométrie (tampons de sommets communs) des objets d_p_stObjects[i] du tableau
 * lArray (d_lArrayIndex[i] == lArray ; avec bDeformable, les objets déformables) : format des sommets (position,
 * normale, couleur si éclairage précalculé, jeux de coordonnées), sommets comptés et répartis en tableaux de 65535
 * au plus, tampons créés ; avec des objets à transparence des sommets, couleurs en flux séparés et nuanceur de
 * sommets. Rien sans flux multiples (ulMaxStreams nul).
 *
 * EN: prepare the geometry arrays (common vertex buffers) of objects d_p_stObjects[i] of array
 * lArray (d_lArrayIndex[i] == lArray; with bDeformable, the deformable objects): vertex format (position,
 * normal, color if precomputed lighting, coordinate sets), vertices counted and split into arrays of 65535
 * at most, buffers created; with objects having vertex transparency, colors in separate streams and vertex
 * shader. Nothing without multiple streams (ulMaxStreams zero). */
void GLI_fn_vPrepareInitArrayOfGeometrics(GEO_tdstGeometricObject **d_p_stObjects, void **d_hISI,
                                          ubiS32 *d_lArrayIndex, ubiS32 lNbObjects, ubiS32 lArray,
                                          ubiS32 bDeformable)
{
    /* Sic (latent) : nombres de sommets des tableaux et jetons de la déclaration se suivent ; au-delà de deux
     * tableaux (plus de 2 × 65535 sommets), l'original écrit et lit les compteurs dans les jetons, comme ici.
     * EN: Sic (latent): the arrays' vertex counts and the declaration tokens are contiguous; beyond two
     * arrays (more than 2 × 65535 vertices), the original writes and reads the counters in the tokens, as here. */
    ubiS32 a_lWork[GLI_C_lNbGeometricArrays + 2 + GLI_C_lMaxUVSetsInDeclaration + 2];
    ubiS32 *a2_lNbVertices = a_lWork;
    ubiU32 *a_ulTokens = (ubiU32 *)&a_lWork[GLI_C_lNbGeometricArrays];
    ubiS32 *p_lNbVertices;
    ubiS32 lNbTokens = 0, lNbArrays = 1, lNbUVSets = 1, lMaxStages = 1, lMaxUVSets = 0;
    ubiS32 bHasRLI = 0, lUVWords = 0, lWords = 0, lColorSize = 0, lSize, i, k;
    ubiU32 ulUsage, ulColorUsage, ulFVF;
    GEO_tdstGeometricObject *p_stObj;

    a2_lNbVertices[0] = 0;
    a2_lNbVertices[1] = 0;
    if (GLI_DX8_g_stDriverInfo.ulMaxStreams == 0)
        return;
    ulUsage = D3DUSAGE_WRITEONLY;
    GLI_g_lGeometricArrayVertexSize = 0;
    if (!GLIDX8_fnc_IsTnLHardware())
        ulUsage |= D3DUSAGE_SOFTWAREPROCESSING;
    ulColorUsage = D3DUSAGE_WRITEONLY;
    if (!GLIDX8_fnc_IsTnLHardware())
        ulColorUsage |= D3DUSAGE_SOFTWAREPROCESSING;
    ulFVF = D3DFVF_XYZ | D3DFVF_NORMAL;
    GLI_g_lGeometricArrayVertexSize += 6;      /* position, normale | EN: position, normal */

    /* flux de couleurs séparés si un objet a une transparence des sommets (jamais pour les familles)
     * EN: separate color stream if an object has vertex transparency (never for families) */
    if (GAM_g_bGeometricsOfFamilies != 0) {
        GLI_g_bGeometricArrayColorStreams = 0;
    } else {
        ubiS32 bFound = 0;

        for (i = 0; i < lNbObjects; i++) {
            p_stObj = d_p_stObjects[i];
            if (p_stObj != NULL && p_stObj->d_dfVertexTransparency != NULL
                && p_stObj->bVT_Used_As_Sinus_Percent == 0) {
                bFound = 1;
                break;
            }
        }
        GLI_g_bGeometricArrayColorStreams = bFound;
    }
    if (GLI_g_bGeometricArrayColorStreams != 0) {
        a_ulTokens[lNbTokens++] = D3DVSD_REG(GLI_C_lVSRegPosition, D3DVSDT_FLOAT3);
        a_ulTokens[lNbTokens++] = D3DVSD_REG(GLI_C_lVSRegNormal, D3DVSDT_FLOAT3);
    }

    /* premier passage : multitexture, jeux de coordonnées et étages
     * EN: first pass: multitexture, coordinate sets and stages */
    for (i = 0; i < lNbObjects; i++) {
        if (d_hISI[i] != NULL && bHasRLI == 0)
            bHasRLI = 1;
        if (lArray != d_lArrayIndex[i])
            continue;
        p_stObj = d_p_stObjects[i];
        if (!GLI_fn_bObjectInArrayPass(p_stObj, bDeformable) || !GLI_fn_bOnlyTriangleElements(p_stObj))
            continue;
        GLI_fn_vScanObjectForArray(p_stObj, d_hISI[i], &lMaxUVSets, &lNbUVSets, &lMaxStages);
    }
    GLI_g_lGeometricArrayNbStages = lMaxStages;

    /* jeux de coordonnées : fixés par la carte ; transition et objets déformables ne peuvent pas en avoir plus
     * EN: coordinate sets: fixed by the card; transition and deformable objects cannot have more */
    if (lArray != 0 || bDeformable != 0) {
        if (lNbUVSets <= GLI_g_lGeometricArrayNbUVSets)
            lNbUVSets = GLI_g_lGeometricArrayNbUVSets;
        else if (lArray != 0)
            MessageBoxA(NULL, "The objects in transition have more uv layers than the objects of the map", "ERROR",
                        MB_ICONERROR);
        else
            MessageBoxA(NULL, "The deformable objects have more uv layers than the objects of the map", "ERROR",
                        MB_ICONERROR);
    } else {
        GLI_g_lGeometricArrayNbUVSets = lNbUVSets;
    }
    if (lNbUVSets >= 1 && lNbUVSets <= GLI_C_lMaxUVSetsInDeclaration) {
        for (k = 0; k < lNbUVSets; k++)
            a_ulTokens[lNbTokens++] = D3DVSD_REG(GLI_C_lVSRegFirstUV + k, D3DVSDT_FLOAT2);
        ulFVF |= (ubiU32)lNbUVSets << D3DFVF_TEXCOUNT_SHIFT;
    }
    for (k = 0; k < lNbUVSets; k++)
        lWords += 2;
    if (lWords > 0)
        lUVWords = lWords;
    if (GLI_g_bGeometricArrayColorStreams == 0) {
        if (bHasRLI != 0)
            ulFVF |= D3DFVF_DIFFUSE;
        GLI_g_lGeometricArrayVertexSize += lUVWords + bHasRLI;
    } else {
        GLI_g_lGeometricArrayVertexSize += lUVWords;
    }

    /* second passage : sommets comptés, répartis en tableaux | EN: second pass: vertices counted, split into arrays */
    p_lNbVertices = a2_lNbVertices;
    for (i = 0; i < lNbObjects; i++) {
        p_stObj = d_p_stObjects[i];
        if (lArray != d_lArrayIndex[i])
            continue;
        if (!GLI_fn_bObjectInArrayPass(p_stObj, bDeformable))
            continue;
        GLI_fn_vCountObjectVertices(p_stObj, &p_lNbVertices, &lNbArrays);
    }

    /* tampons | EN: buffers */
    for (k = 0; k < lNbArrays; k++) {
        lSize = (ubiS32)((ubiU32)(GLI_g_lGeometricArrayVertexSize * a2_lNbVertices[k]) << 2);
        if (lSize == 0)
            break;
        GLI_g_a2_lGeometricArrayNbVertices[k] = a2_lNbVertices[k];
        if (GLI_g_bGeometricArrayColorStreams != 0)
            lColorSize = a2_lNbVertices[k] * 4;
        if (!GLI_fn_bCreateGeometricArray(k, lSize, ulUsage, ulFVF, ulColorUsage, (ubiU32)lColorSize, lArray))
            return;
    }
    GLI_g_lGeometricArrayNbWords = 0;
    GLI_g_lGeometricArrayNbVertices = 0;
    GLI_g_cCurrentGeometricArray = 0;
    GLI_g_lGeometricArrayNbColors = 0;
    GLI_g_ulGeometricArrayFVF = ulFVF;
    if (GLI_g_bGeometricArrayColorStreams != 0)
        GLI_fn_vCreateGeometricArrayShader(a_ulTokens, lNbTokens);
}

/* ==== Rubans Toby ========================================================================================
 * EN: ==== Toby ribbons ======================================================================================= */

/* 0xedab0 : dessine les rubans Toby (matériau commun, alpha propre à chaque ruban), dans le repère monde
 * EN: draw the Toby ribbons (common material, alpha specific to each ribbon), in the world frame */
void GLI_v_DisplayTobies(GLD_tdstViewportAttributes *p_stVpt)
{
    MAT_tdstTransformation *p_stInv = &GLI_g_stInvertedCameraMatrix;
    MTH4D_tdstVector *p_stColX = &p_stInv->stTransformMatrix.stCol_0;
    MTH4D_tdstVector *p_stColY = &p_stInv->stTransformMatrix.stCol_1;
    ubiU32 ulToby, ulSegment;

    if (AI_g_hTobyMaterial == NULL)
        return;
    MAT_fn_vInvert(p_stInv, &((GLI_tdstCamera *)p_stVpt->p_vSpecificToXD->p_stCam)->stMatrix);
    GLI_g_stAGOCameraAxisX.xX = p_stColX->xX;
    GLI_g_stAGOCameraAxisX.xY = p_stColX->xY;
    GLI_g_stAGOCameraAxisX.xZ = p_stColX->xZ;
    GLI_g_stAGOCameraAxisY.xX = p_stColY->xX;
    GLI_g_stAGOCameraAxisY.xY = p_stColY->xY;
    GLI_g_stAGOCameraAxisY.xZ = p_stColY->xZ;
    GLI_g_stAGOCameraAxisY.xW = 0.0f;
    GLI_g_stAGOCameraAxisX.xW = 0.0f;
    GLI_BIG_GLOBALS->xGlobalAlpha = 1.0f;
    GLI_vEndWorldSprites();
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = AI_g_hTobyMaterial;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->xMaterialType = GLI_C_ulDrawMaskToby;
    GLI_BIG_GLOBALS->ulDrawMask = GLI_C_ulDrawMaskToby;
    GLI_BIG_GLOBALS->ulCurrentDrawMask = GLI_C_ulDrawMaskToby;
    GLI_DRV_vBeginNewLightSet();
    GLI_vDoMaterialSelection();
    GLI_BIG_GLOBALS->bTextureWithAlpha = 1;
    if (GLI_BIG_GLOBALS->ulRenderFlags & GLI_C_ulRenderFlagTransparent) {
        GLI_fn_vSetRenderParametersBeforeTransparencyFace();
        GLI_vDoTransparentTextureSelection();
    }
    if (IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_WORLD, &GLI_DX8_g_stIdentityMatrix) < 0)
        return;
    for (ulToby = 0; ulToby < AI_C_ulNbToby; ulToby++) {
        if (AI_g_a_stToby[ulToby].d_stSegments != NULL && AI_g_a_stToby[ulToby].xTransparency != 0.0f)
            GLI_BIG_GLOBALS->xGlobalAlpha = AI_g_a_stToby[ulToby].xTransparency;
        for (ulSegment = 0; ulSegment < AI_g_a_stToby[ulToby].ulNbUsed; ulSegment++)
            DrawToby(&AI_g_a_stToby[ulToby].d_stSegments[ulSegment]);
    }
}

/* ==== Mise à jour des sommets des éléments ===============================================================
 * EN: ==== Updating element vertices ========================================================================== */

/* Bit de uiFlags des matériaux : élément ni dessiné (0x1198f0) ni mis à jour (0x11af80) (rôle supposé ; gli.c le lit
 * aussi comme « élément prioritaire » pour les ombres)
 * EN: uiFlags bit of materials: element neither drawn (0x1198f0) nor updated (0x11af80) (assumed role; gli.c also
 * reads it as "priority element" for shadows) */
#define GLI_C_uwMatSkipElement 0x0020
#define GLI_C_ulNbBaseWords 6                   /* position et normale | EN: position and normal */

/* Élément de triangles indexés de p_stObj dont les sommets sont à mettre à jour (sans GLI_C_uwMatSkipElement)
 * EN: Indexed triangles element of p_stObj whose vertices are to be updated (without GLI_C_uwMatSkipElement) */
static GEO_tdstElementIndexedTriangles *GLI_fn_p_stGetUpdatedElement(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem)
{
    GEO_tdstElementIndexedTriangles *p_stElement;

    if (p_stObj->d_xListOfElementsTypes[xElem] != GEO_C_xElementIndexedTriangles)
        return NULL;
    p_stElement = (GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[xElem];
    if (p_stElement->hMaterial->uiFlags & GLI_C_uwMatSkipElement)
        return NULL;
    return p_stElement;
}

/* 0x11af80 : recopie les positions (et les normales si bNormals) des points de p_stObj dans les sommets des
 * éléments à mettre à jour. Si tous partagent un même tampon de sommets avec une copie en mémoire, la copie est
 * mise à jour puis envoyée en entier dans le tampon (une fois par élément) ; sinon chaque élément est traité seul.
 * EN: copy the positions (and normals if bNormals) of the points of p_stObj into the vertices of the
 * elements to update. If all share the same vertex buffer with an in-memory copy, the copy is
 * updated then sent whole into the buffer (once per element); otherwise each element is handled alone. */
void GLI_DX8_vApplyChangesToVerticesOfObject(GEO_tdstGeometricObject *p_stObj, ubiU8 bNormals)
{
    IDirect3DVertexBuffer8 *p_stCommonBuffer = NULL;
    ubiS32 bSeparate = 0;
    ubiS16 xElem;
    GEO_tdstElementIndexedTriangles *p_stElement;
    GLI_tdstDX8ElementData *p_stData;
    MTH3D_tdstVector *d_stPoints, *d_stNormals;
    DX8_tdstVertexBufferDesc stDesc;
    ubiU8 *p_ucBuffer;

    for (xElem = 0; xElem < p_stObj->xNbElements && !bSeparate; xElem++) {
        p_stElement = GLI_fn_p_stGetUpdatedElement(p_stObj, xElem);
        if (p_stElement == NULL)
            continue;
        p_stData = (GLI_tdstDX8ElementData *)p_stElement->p_stDX8Data;
        if (p_stCommonBuffer == NULL)
            p_stCommonBuffer = p_stData->p_stVertexBuffer;
        else if (p_stData->p_stVertexBuffer != p_stCommonBuffer)
            bSeparate = 1;
        if (p_stData->p_vSharedData == NULL)
            bSeparate = 1;
    }
    if (bSeparate) {
        for (xElem = 0; xElem < p_stObj->xNbElements; xElem++)
            if (GLI_fn_p_stGetUpdatedElement(p_stObj, xElem) != NULL)
                GLI_DX8_vApplyChangesToVerticesOfElementIndexedTrianglesOfObject(xElem, p_stObj, bNormals);
        return;
    }
    d_stPoints = p_stObj->d_stListOfPoints;
    d_stNormals = p_stObj->d_stListOfPointsNormals;
    for (xElem = 0; xElem < p_stObj->xNbElements; xElem++) {
        ubiS16 *p_xIndex;
        ubiU8 *p_ucVertex;
        ubiU32 ulFormat, ulVertexSize, ulIndexStep;
        ubiU8 ucNbWords;
        ubiS16 xNb;

        if (p_stObj->d_xListOfElementsTypes[xElem] != GEO_C_xElementIndexedTriangles)
            continue;
        p_stElement = (GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[xElem];
        p_stData = (GLI_tdstDX8ElementData *)p_stElement->p_stDX8Data;
        if (p_stElement->hMaterial->uiFlags & GLI_C_uwMatSkipElement)
            continue;
        ulFormat = p_stData->ulVertexFormat;
        p_xIndex = p_stData->a_xVertexIndices;
        ucNbWords = GLI_C_ulNbBaseWords;
        if (ulFormat & GLI_C_ulDX8VertexColor)
            ucNbWords = 7;
        switch (ulFormat & GLI_C_ulDX8VertexTexCountMask) {
        case 0x100: ucNbWords += 2; break;
        case 0x200: ucNbWords += 4; break;
        case 0x300: ucNbWords += 6; break;
        case 0x400: ucNbWords += 8; break;
        default: break;
        }
        if (!(ulFormat & GLI_C_ulDX8VertexNormal))
            ucNbWords -= 3;
        /* copie en mémoire du tampon commun, à partir du premier sommet de l'élément
         * EN: in-memory copy of the common buffer, from the element's first vertex */
        p_ucVertex = (ubiU8 *)p_stData->p_vSharedData + ucNbWords * p_stData->ulFirstSharedVertex * 4;
        xNb = (ubiS16)p_stData->ulNbVertices;
        ulVertexSize = ((ubiU32)ucNbWords << 2) & 0x3FCu;
        ulIndexStep = (ubiU32)(p_stElement->xNbUVSets + 1);
        /* sic : boucles « faire tant que » : un sommet est écrit même si l'élément n'en a pas
         * EN: sic: "do while" loops: one vertex is written even if the element has none */
        if (bNormals) {
            do {
                R3_MemMove(p_ucVertex, &d_stPoints[*p_xIndex], sizeof(MTH3D_tdstVector));
                R3_MemMove(p_ucVertex + sizeof(MTH3D_tdstVector), &d_stNormals[*p_xIndex], sizeof(MTH3D_tdstVector));
                xNb--;
                p_xIndex += ulIndexStep;
                p_ucVertex += ulVertexSize;
            } while (xNb > 0);
        } else {
            do {
                R3_MemMove(p_ucVertex, &d_stPoints[*p_xIndex], sizeof(MTH3D_tdstVector));
                xNb--;
                p_xIndex += ulIndexStep;
                p_ucVertex += ulVertexSize;
            } while (xNb > 0);
        }
        IDirect3DVertexBuffer8_GetDesc(p_stCommonBuffer, &stDesc);
        if (IDirect3DVertexBuffer8_Lock(p_stCommonBuffer, 0, 0, &p_ucBuffer, D3DLOCK_DISCARD) < 0)
            return;
        GLI_M_vCopyBySize(p_ucBuffer, p_stData->p_vSharedData, (ubiS32)stDesc.ulSize);
        IDirect3DVertexBuffer8_Unlock(p_stCommonBuffer);
    }
}

/* 0x11b5c0 : recopie positions, normales et coordonnées de texture de tous les points de l'objet dans le tampon de
 * sommets de l'élément xElement, et ses faces dans son tampon d'index (élément recalculé à chaque trame)
 * EN: copy positions, normals and texture coordinates of all the object's points into the vertex
 * buffer of element xElement, and its faces into its index buffer (element recomputed at each frame) */
void GLI_DX8_fn_vApplyChangesToVerticesAndUvsOfElementIndexedTrianglesOfObject(ubiS16 xElement,
                                                                             GEO_tdstGeometricObject *p_stObj)
{
    GEO_tdstElementIndexedTriangles *p_stElement =
        (GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[xElement];
    GLI_tdstDX8ElementData *p_stData = (GLI_tdstDX8ElementData *)p_stElement->p_stDX8Data;
    IDirect3DVertexBuffer8 *p_stVertexBuffer = p_stData->p_stVertexBuffer;
    IDirect3DIndexBuffer8 *p_stIndexBuffer = p_stData->p_stIndexBuffer;
    DX8_tdstVertexBufferDesc stDesc;
    MTH3D_tdstVector *p_stPoint, *p_stNormal;
    ACP_tdst2DUVValues *p_stUV;
    ubiU8 *p_ucVertex, *p_ucIndices;
    ubiU32 ulTexCount;
    ubiU8 ucNbWords = GLI_C_ulNbBaseWords;
    ubiS16 xPoint, xSet;

    if (IDirect3DVertexBuffer8_GetDesc(p_stVertexBuffer, &stDesc) < 0)
        return;
    ulTexCount = stDesc.ulFVF & GLI_C_ulDX8VertexTexCountMask;
    if (ulTexCount == 0x100)
        ucNbWords = 8;
    if (ulTexCount == 0x200)
        ucNbWords += 4;
    if (ulTexCount == 0x300)
        ucNbWords += 6;
    if (ulTexCount == 0x400)
        ucNbWords += 8;
    if (ulTexCount == 0x500)
        ucNbWords += 10;
    p_stPoint = p_stObj->d_stListOfPoints;
    p_stNormal = p_stObj->d_stListOfPointsNormals;
    p_stUV = p_stElement->d_stListOfUV;
    if (IDirect3DVertexBuffer8_Lock(p_stVertexBuffer, 0, 0, &p_ucVertex, 0) < 0)
        return;
    if (IDirect3DIndexBuffer8_Lock(p_stIndexBuffer, 0, 0, &p_ucIndices, 0) < 0)
        return;
    p_ucVertex += ucNbWords * p_stData->ulFirstVertex * 4;
    for (xPoint = 0; xPoint < p_stObj->xNbPoints; xPoint++) {
        R3_MemMove(p_ucVertex, p_stPoint, sizeof(MTH3D_tdstVector));
        R3_MemMove(p_ucVertex + sizeof(MTH3D_tdstVector), p_stNormal, sizeof(MTH3D_tdstVector));
        /* coordonnées de texture prises à la suite dans la liste de l'élément (lfd/stfd : bits conservés)
         * EN: texture coordinates taken in sequence from the element's list (lfd/stfd: bits preserved) */
        for (xSet = 0; xSet < p_stElement->xNbUVSets; xSet++) {
            *(unsigned long long *)(p_ucVertex + 2 * sizeof(MTH3D_tdstVector) + xSet * sizeof(ACP_tdst2DUVValues)) =
                *(unsigned long long *)p_stUV;
            p_stUV++;
        }
        p_stPoint++;
        p_stNormal++;
        p_ucVertex += ((ubiU32)ucNbWords << 2) & 0x3FCu;
    }
    GLI_M_vCopyBySize(p_ucIndices, p_stElement->d_stListOfFacesTripled, p_stElement->xNbFaces * 6);
    IDirect3DVertexBuffer8_Unlock(p_stVertexBuffer);
    IDirect3DIndexBuffer8_Unlock(p_stIndexBuffer);
}

/* 0x11a460 : copie ulNbVertices positions dans le tampon de sommets des volumes d'ombre (vidé à l'occasion)
 * EN: copy ulNbVertices positions into the shadow volume vertex buffer (discarded on occasion) */
void GLI_vUpdateVertexBufferForShadowVol(IDirect3DVertexBuffer8 *p_stVertexBuffer, MTH3D_tdstVector *d_stVertices,
                                         ubiU32 ulNbVertices)
{
    float *p_fVertex;
    ubiU32 i;
    DX8_HRESULT hResult;

    hResult = IDirect3DVertexBuffer8_Lock(p_stVertexBuffer, 0, 0, (ubiU8 **)&p_fVertex, D3DLOCK_DISCARD);
    if (hResult < 0) {
        GLI_DRV_fn_vDX8Error(hResult);
        return;
    }
    for (i = 0; i < ulNbVertices; i++) {
        *p_fVertex++ = d_stVertices[i].xX;
        *p_fVertex++ = d_stVertices[i].xY;
        *p_fVertex++ = d_stVertices[i].xZ;
    }
    IDirect3DVertexBuffer8_Unlock(p_stVertexBuffer);
}

/* ==== Arêtes des objets (ombres dynamiques) =============================================================
 * EN: ==== Object edges (dynamic shadows) ==================================================================== */

#define GLI_C_ucSendingCharacterInTransition 2  /* GLI_GetSendingACharacter : personnage en cours de transition
                                                   (supposé) : allocation dans le mode « niveau »
                                                   EN: GLI_GetSendingACharacter: character in transition
                                                   (assumed): allocation in "level" mode */
#define GLI_C_lAllocModeLevel 0
#define GLI_C_ucEdgesChannel 1

/* N° de l'arête (xA, xB) dans la table en cours, dans un sens ou dans l'autre ; ajoutée à la fin si absente
 * EN: Number of edge (xA, xB) in the current table, in either direction; appended at the end if absent */
static ubiS16 GLI_fn_xFindOrAddEdge(GLI_tdstEdge *a_stEdges, ubiU32 *p_ulNbEdges, ubiS16 xA, ubiS16 xB)
{
    GLI_tdstEdge *p_stEdge = a_stEdges;
    ubiU32 k;

    for (k = 0; k < *p_ulNbEdges; k++, p_stEdge++) {
        if ((p_stEdge->xA == xA && p_stEdge->xB == xB) || (p_stEdge->xA == xB && p_stEdge->xB == xA))
            return (ubiS16)k;
    }
    p_stEdge->xA = xA;
    p_stEdge->xB = xB;
    return (ubiS16)(*p_ulNbEdges)++;
}

/* 0x126e70 : arêtes de l'objet courant : table des arêtes distinctes (rangée dans l'objet) et, pour chaque face
 * des éléments de triangles, le n° de ses trois arêtes
 * EN: edges of the current object: table of distinct edges (stored in the object) and, for each face
 * of the triangle elements, the numbers of its three edges */
void GLI_vComputeEdges(void)
{
    GLI_tdstEdge *a_stEdges = GLI_BIG_GLOBALS->a_stTmpEdges;
    ubiU32 ulNbEdges = 0;
    ubiS16 xElem;
    ubiS32 lSize;

    for (xElem = 0; xElem < GLI_BIG_GLOBALS->p_stCurrentObject->xNbElements; xElem++) {
        GEO_tdstGeometricObject *p_stObj = GLI_BIG_GLOBALS->p_stCurrentObject;
        GEO_tdstElementIndexedTriangles *p_stElement;
        GEO_tdstTripledIndex *p_stFace;
        ubiS16 *p_xFaceEdges;
        ubiU32 ulFace;

        if (p_stObj->d_xListOfElementsTypes[xElem] != GEO_C_xElementIndexedTriangles)
            continue;
        p_stElement = (GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[xElem];
        p_stFace = p_stElement->d_stListOfFacesTripled;
        if (GLI_GetSendingACharacter() == GLI_C_ucSendingCharacterInTransition) {
            GAM_fn_vPushAllocMode(GLI_C_lAllocModeLevel);
            p_xFaceEdges = (ubiS16 *)HMU_fn_p_vMalloc(p_stElement->xNbFaces * 6, GLI_C_ucEdgesChannel);
            ((GLI_tdstIndexedTrianglesView *)p_stElement)->d_xListOfFacesEdges = p_xFaceEdges;
            GAM_fn_vPopAllocMode();
        } else {
            p_xFaceEdges = (ubiS16 *)HMU_fn_p_vMalloc(p_stElement->xNbFaces * 6, GLI_C_ucEdgesChannel);
            ((GLI_tdstIndexedTrianglesView *)p_stElement)->d_xListOfFacesEdges = p_xFaceEdges;
        }
        for (ulFace = 0; ulFace < (ubiU32)(ubiS32)p_stElement->xNbFaces; ulFace++) {
            p_xFaceEdges[0] = GLI_fn_xFindOrAddEdge(a_stEdges, &ulNbEdges, p_stFace->a3_xIndex[0],
                                                    p_stFace->a3_xIndex[1]);
            p_xFaceEdges[1] = GLI_fn_xFindOrAddEdge(a_stEdges, &ulNbEdges, p_stFace->a3_xIndex[1],
                                                    p_stFace->a3_xIndex[2]);
            p_xFaceEdges[2] = GLI_fn_xFindOrAddEdge(a_stEdges, &ulNbEdges, p_stFace->a3_xIndex[2],
                                                    p_stFace->a3_xIndex[0]);
            p_stFace++;
            p_xFaceEdges += 3;
        }
    }
    lSize = (ubiS32)(ulNbEdges * sizeof(GLI_tdstEdge));
    GLI_M_OutlineView(GLI_BIG_GLOBALS->p_stCurrentObject)->p_vOutlineEdges = HMU_fn_p_vMalloc((ubiU32)lSize,
                                                                                              GLI_C_ucEdgesChannel);
    GLI_M_vCopyBySize(GLI_M_OutlineView(GLI_BIG_GLOBALS->p_stCurrentObject)->p_vOutlineEdges, a_stEdges, lSize);
    GLI_M_OutlineView(GLI_BIG_GLOBALS->p_stCurrentObject)->xNbOutlineEdges = (ubiS16)ulNbEdges;
}

/* ==== Effet sinusoïdal sur les sommets ===================================================================
 * EN: ==== Sine effect on vertices ============================================================================ */

#define GLI_C_ulSFXSinus 0x10u                  /* ulSFXOptions / ulSFXCaps : effet sinusoïdal (supposé)
                                                 * EN: ulSFXOptions / ulSFXCaps: sine effect (assumed) */
#define GLI_C_ucUVSourceEnvironment 4           /* c_UVSource : coordonnées calculées depuis les normales
                                                   (supposé)
                                                   EN: c_UVSource: coordinates computed from the normals
                                                   (assumed) */
#define GLI_C_ucStageFollows 0x40               /* c_Flags : un autre étage suit (supposé)
                                                 * EN: c_Flags: another stage follows (assumed) */

void GLI_vSinusEffetOn3DVertexDstSrcNormal(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc,
                                           MTH3D_tdstVector *p_stNormal);
void GLI_vSinusEffectOnNormals(MTH3D_tdstVector *p_stPoint, MTH3D_tdstVector *p_stNormal);

/* 0x11a930 : applique l'effet sinusoïdal aux sommets de tous les éléments de l'objet, dans le tampon de sommets du
 * premier élément (atténué par la transparence des sommets si l'objet courant l'utilise ainsi ; normales
 * recalculées pour les matériaux à coordonnées d'environnement)
 * EN: apply the sine effect to the vertices of all the object's elements, in the vertex buffer of the
 * first element (attenuated by vertex transparency if the current object uses it that way; normals
 * recomputed for materials with environment coordinates) */
void GLI_vApplySinusToObject(GEO_tdstGeometricObject *p_stObj)
{
    MTH3D_tdstVector *d_stPoints = p_stObj->d_stListOfPoints;
    MTH_tdxReal **d_p_xTransparency = (MTH_tdxReal **)p_stObj->d_dfVertexTransparency;
    GLI_tdstDX8ElementData *p_stFirstData =
        (GLI_tdstDX8ElementData *)((GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[0])->p_stDX8Data;
    IDirect3DVertexBuffer8 *p_stVertexBuffer = p_stFirstData->p_stVertexBuffer;
    ubiU32 ulFormat, ulVertexSize;
    ubiU8 ucNbWords = GLI_C_ulNbBaseWords;
    ubiU8 *p_ucBuffer;
    ubiS16 xElem;

    if ((GLI_BIG_GLOBALS->ulSFXOptions & GLI_C_ulSFXSinus) != GLI_C_ulSFXSinus)
        return;
    if ((GLI_BIG_GLOBALS->ulSFXCaps & GLI_C_ulSFXSinus) != GLI_C_ulSFXSinus)
        return;
    ulFormat = p_stFirstData->ulVertexFormat;
    if (ulFormat & GLI_C_ulDX8VertexColor)
        ucNbWords = 7;
    switch (ulFormat & GLI_C_ulDX8VertexTexCountMask) {
    case 0x100: ucNbWords += 2; break;
    case 0x200: ucNbWords += 4; break;
    case 0x300: ucNbWords += 6; break;
    case 0x400: ucNbWords += 8; break;
    default: break;
    }
    if (!(ulFormat & GLI_C_ulDX8VertexNormal))
        ucNbWords -= 3;
    if (IDirect3DVertexBuffer8_Lock(p_stVertexBuffer, 0, 0, &p_ucBuffer, 0) < 0)
        return;
    ulVertexSize = ((ubiU32)ucNbWords << 2) & 0x3FCu;
    for (xElem = 0; xElem < p_stObj->xNbElements; xElem++) {
        GEO_tdstElementIndexedTriangles *p_stElement =
            (GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[xElem];
        GLI_tdstDX8ElementData *p_stData = (GLI_tdstDX8ElementData *)p_stElement->p_stDX8Data;
        GLI_tdstMaterial *p_stMat = p_stElement->hMaterial;
        GLI_tdstMultiTextureMaterial *p_stStage = p_stMat->a_stMultiMaterial;
        ubiS16 *p_xIndex = p_stData->a_xVertexIndices;
        ubiU8 *p_ucVertex = p_ucBuffer + ucNbWords * p_stData->ulFirstVertex * 4;
        ubiU8 *p_ucFirstVertex = p_ucVertex;
        ubiS32 bEnvironment = 0, bNormalsDone = 0;
        GEO_tdstGeometricObject *p_stCurrent;
        ubiS16 i;

        /* sic : parcours des étages sans limite, jusqu'au premier sans le bit « étage suivant »
         * EN: sic: walk of the stages without limit, up to the first without the "next stage" bit */
        do {
            if (p_stStage->c_UVSource == GLI_C_ucUVSourceEnvironment)
                bEnvironment = 1;
        } while ((p_stStage++)->c_Flags & GLI_C_ucStageFollows);
        p_stCurrent = GLI_BIG_GLOBALS->p_stCurrentObject;
        if (p_stCurrent != NULL && p_stCurrent->d_dfVertexTransparency != NULL
            && p_stCurrent->bVT_Used_As_Sinus_Percent != 0) {
            MTH_tdxReal *d_xAttenuation = d_p_xTransparency[p_stMat->a_stMultiMaterial[0].ulVTSource];

            for (i = 0; i < (ubiS16)p_stData->ulNbVertices; i++) {
                GLI_vSinusEffetOn3DVertexWithAttenuation((MTH3D_tdstVector *)p_ucVertex, &d_stPoints[*p_xIndex],
                                                         d_xAttenuation[*p_xIndex]);
                p_ucVertex += ulVertexSize;
                p_xIndex += p_stElement->xNbUVSets + 1;
            }
        } else if (bEnvironment) {
            for (i = 0; i < (ubiS16)p_stData->ulNbVertices; i++) {
                GLI_vSinusEffetOn3DVertexDstSrcNormal((MTH3D_tdstVector *)p_ucVertex, &d_stPoints[*p_xIndex],
                                                      (MTH3D_tdstVector *)(p_ucVertex + sizeof(MTH3D_tdstVector)));
                p_ucVertex += ulVertexSize;
                p_xIndex += p_stElement->xNbUVSets + 1;
            }
            bNormalsDone = 1;
        } else {
            for (i = 0; i < (ubiS16)p_stData->ulNbVertices; i++) {
                GLI_vSinusEffetOn3DVertex((MTH3D_tdstVector *)p_ucVertex, &d_stPoints[*p_xIndex]);
                p_ucVertex += ulVertexSize;
                p_xIndex += p_stElement->xNbUVSets + 1;
            }
        }
        if (bEnvironment && !bNormalsDone) {
            p_ucVertex = p_ucFirstVertex;
            for (i = 0; i < (ubiS16)p_stData->ulNbVertices; i++) {
                GLI_vSinusEffectOnNormals((MTH3D_tdstVector *)p_ucVertex,
                                          (MTH3D_tdstVector *)(p_ucVertex + sizeof(MTH3D_tdstVector)));
                p_ucVertex += ulVertexSize;
            }
        }
    }
    IDirect3DVertexBuffer8_Unlock(p_stVertexBuffer);
}

/* ==== Initialisation de GLI ==============================================================================
 * EN: ==== GLI initialization ================================================================================= */

#define GLI_C_lGliInitInProgress 2              /* GLI_g_lIsGliInit pendant l'initialisation
                                                 * EN: GLI_g_lIsGliInit during initialization */
#define GLI_C_ucBigGlobalsChannel 1
#define GLI_C_xMinRefreshRate 40.0f             /* fréquence d'affichage acceptée : [40, 210[ Hz
                                                 * EN: accepted display frequency: [40, 210[ Hz */
#define GLI_C_xMaxRefreshRate 210.0f
#define GLI_C_xDefaultRefreshRate 60.0f
#define GLI_C_ulDriverFlagDefaultRefreshRate 0x40u /* ulFlags : fréquence remplacée par la valeur par défaut
                                                    * EN: ulFlags: frequency replaced by the default value */
#define GLI_C_sTimerHighResolution 1            /* horloge passée à fn_ulTimerTickPerSecond (supposé)
                                                 * EN: clock passed to fn_ulTimerTickPerSecond (assumed) */

extern ubiS32 GLI_g_bFirstGliInit;
extern GLI_tdstTexture *GLI_g_p_stLightMapTexture;
extern ubiU32 GAM_g_ulFrameLengthTicks;

void GLI_vInitWaterplaneModule(void);
void GLI_vInitLensFlare(void);
void GLI_fn_vCreateTextureForBlit(void);
void *fn_hGetBaseFrameWnd(void);
void GLI_DRV_xInitDriver(void *hWnd, ubiS32 bFullScreen, ubiS32 lWidth, ubiS32 lHeight, ubiS32 lBPP);
ubiU32 fn_ulTimerTickPerSecond(ubiS16 wTimer);
void fn_vInitFrameLenght(void);

/* 0x4a80 : initialise GLI une fois : à la première fois, grosses globales, matériau par défaut, textes, plans d'eau,
 * pile de matrices et options d'effets ; puis pilote d'affichage (mode demandé), durée d'une trame d'après la
 * fréquence d'affichage, texture de copie
 * EN: initialize GLI once: the first time, big globals, default material, texts, water surfaces,
 * matrix stack and effect options; then display driver (requested mode), duration of a frame according to the
 * display frequency, copy texture */
void GLI_xInitGli(void)
{
    if (GLI_g_lIsGliInit != 0)
        return;
    GLI_g_lIsGliInit = GLI_C_lGliInitInProgress;
    if (GLI_g_bFirstGliInit != 0) {
        GLI_BIG_GLOBALS = (GLI_tdstInternalGlobalValues *)HMU_fn_p_vMalloc(sizeof(GLI_tdstInternalGlobalValues),
                                                                           GLI_C_ucBigGlobalsChannel);
        GLI_BIG_GLOBALS->lUnknown10 = -1;
        GLI_BIG_GLOBALS->p_stFogParams = NULL;
        GLI_BIG_GLOBALS->p_stAppliedFogParams = NULL;
        GLI_BIG_GLOBALS->bFogIsOn = 0;
        GLI_BIG_GLOBALS->lDrawMirrorMode = 0;
        GLI_BIG_GLOBALS->ulUnknown5a6c8 = 0;
        GLI_BIG_GLOBALS->bSinusEffectOn = 0;
        GLI_BIG_GLOBALS->xGlobalAlpha = 0.0f;
        GLI_BIG_GLOBALS->p_stCurrentCamera = NULL;
        GLI_BIG_GLOBALS->p_stZList = NULL;
        GLI_BIG_GLOBALS->p_stZList2 = NULL;
        GLI_BIG_GLOBALS->p_stZList3 = NULL;
        GLI_BIG_GLOBALS->p_stLightMap = NULL;
        GLI_g_p_stLightMapTexture = NULL;
        GLI_xCreateMaterial(&GLI_g_p_stDefaultMaterial);
        GLI_Material_fn_lSetTextureOp(GLI_g_p_stDefaultMaterial, 0, GLI_C_ucTexOpModulate);
        GLI_vIniTextRead();
        GLI_vInitWaterplaneModule();
        GLI_vInitLensFlare();
        GLI_xInitMatrixStack();
        GLI_BIG_GLOBALS->ulSFXOptions |= 0xFFFFFFFFu;
        GLI_BIG_GLOBALS->ulSFXCaps |= 0xFFFFFFFFu;
    }
    {
        ubiS32 lBPP = GLI_fn_lDisplayModeBPP();
        ubiS32 lHeight = GLI_fn_lDisplayModeHeight();
        ubiS32 lWidth = GLI_fn_lDisplayModeWidth();
        ubiS32 bFullScreen = GLI_fn_lIsFullScreenMode();

        GLI_DRV_xInitDriver(fn_hGetBaseFrameWnd(), bFullScreen, lWidth, lHeight, lBPP);
    }
    GLI_g_bFirstGliInit = 0;
    if (GLI_DX8_g_stDriverInfo.xRefreshRate < GLI_C_xMinRefreshRate
        || !(GLI_DX8_g_stDriverInfo.xRefreshRate < GLI_C_xMaxRefreshRate)) {
        GLI_DX8_g_stDriverInfo.xRefreshRate = GLI_C_xDefaultRefreshRate;
        GLI_DX8_g_stDriverInfo.ulFlags |= GLI_C_ulDriverFlagDefaultRefreshRate;
    }
    GAM_g_ulFrameLengthTicks = (ubiU32)R3_FloatToS32((float)fn_ulTimerTickPerSecond(GLI_C_sTimerHighResolution)
                                                     / GLI_DX8_g_stDriverInfo.xRefreshRate);
    fn_vInitFrameLenght();
    GLI_g_lIsGliInit = 1;
    GLI_fn_vCreateTextureForBlit();
}

/* ==== Envoi des éléments d'un objet ======================================================================
 * EN: ==== Sending the elements of an object ================================================================== */

#define GLI_C_ulMatTypeNoSort 0x00000400u       /* bit du masque de dessin retiré pendant les sprites
                                                 * EN: draw mask bit removed during sprites */
#define GLI_C_lZListTypeSprites 3               /* type d'élément mis en attente : élément « sprites »
                                                 * EN: type of queued element: "sprites" element */

extern GLD_tdstViewportAttributes *GLI_g_p_stElementViewport;

void GLI_fn_vSendElementIndexedTriangleToViewportWithLights(ubiS16 xElement);
void GLI_DX8_vRegisterD3DWorldMatrix(GLI_tdstD3DMatrix *p_stMatrix);

/* Bits de ulDrawMask, ulReflectionType et des options d'effets lus à l'envoi d'un élément (noms supposés)
 * EN: Bits of ulDrawMask, ulReflectionType and effect options read when sending an element (assumed names) */
#define GLI_C_ulDrawMaskIgnorePortals 0x01000000u /* ulDrawMask : éléments dessinés même hors des portails visibles
                                                   * EN: ulDrawMask: elements drawn even outside the visible portals */
#define GLI_C_ulReflectionMirror 0x00000020u    /* ulReflectionType : objet miroir (liste 3)
                                                 * EN: ulReflectionType: mirror object (list 3) */
#define GLI_C_ulReflectionLight 0x00000010u     /* ulReflectionType : reflet de lumière (liste 2), après le dessin
                                                 * EN: ulReflectionType: light reflection (list 2), after drawing */
#define GLI_C_ulReflectionHeat 0x00000008u      /* ulReflectionType : effet de chaleur (listes 2 et 3)
                                                 * EN: ulReflectionType: heat effect (lists 2 and 3) */
#define GLI_C_ulSFXReflection 0x00000001u       /* ulSFXOptions / ulSFXCaps */
#define GLI_C_ulSFXHeat 0x00000004u
#define GLI_C_lReflectionBPP 32                 /* effets seulement en 32 bits | EN: effects only in 32 bits */
#define GLI_C_ulNodeZElement 1                  /* valeur passée en ulZ pour les éléments mis en attente
                                                 * EN: value passed in ulZ for queued elements */
#define D3DTOP_MODULATE2X 5
#define D3DTOP_SELECTARG1 2

extern ubiS32 GLI_DX8_g_bFullScreen;
extern ubiS32 GLI_DX8_g_lBitsPerPixel;
extern ubiS32 GLI_g_bElementsAsModifiers;
extern GLI_tdstMultiTextureMaterial *GLI_g_p_stCurrentMultiMaterial;

void GEO_vGetVisualMaterialOfIndexedTriangles(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem,
                                              GLI_tdstMaterial **p_hMaterial);
void GLI_vSendEITToSpriteGenerator(GEO_tdstElementIndexedTriangles *p_stElement);

/* Règle un état de l'étage 0 s'il diffère de la valeur mémorisée
 * EN: Set a stage 0 state if it differs from the cached value */
static void GLI_fn_vSetStage0State(ubiU32 *p_ulCached, ubiU32 eType, ubiU32 ulValue)
{
    if (*p_ulCached != ulValue) {
        IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 0, eType, ulValue);
        *p_ulCached = ulValue;
    }
}

/* Effet de reflet (bit d'option et de capacité ucBit), plein écran en 32 bits
 * EN: Reflection effect (option and capability bit ucBit), full screen in 32 bits */
static ACP_tdxBool GLI_fn_bReflectionAllowed(void)
{
    return GLI_DX8_g_bFullScreen != 0 && GLI_DX8_g_lBitsPerPixel == GLI_C_lReflectionBPP
           && (GLI_BIG_GLOBALS->ulSFXOptions & GLI_C_ulSFXReflection) == GLI_C_ulSFXReflection
           && (GLI_BIG_GLOBALS->ulSFXCaps & GLI_C_ulSFXReflection) == GLI_C_ulSFXReflection;
}

/* 0x1198f0 : envoie l'élément xElement (triangles indexés) de l'objet courant : modificateur, générateur de
 * sprites, ou dessin avec son matériau (étage 0 forcé pour les personnages) ; miroirs, chaleur et éléments
 * transparents mis en attente dans les listes de tri, reflets de lumière en plus après le dessin
 * EN: send element xElement (indexed triangles) of the current object: modifier, sprite
 * generator, or drawing with its material (stage 0 forced for characters); mirrors, heat and transparent
 * elements queued in the sort lists, light reflections additionally after drawing */
void GLI_fn_vSendElementIndexedTriangleToViewportWithLights(ubiS16 xElement)
{
    GLI_tdstDX8StageState *p_stStage0 = &GLI_DX8_g_stTextureStages.a_stStages[0];
    GEO_tdstElementIndexedTriangles *p_stElement;
    GEO_tdstGeometricObject *p_stObj;
    ubiU32 ulReflection;

    GEO_vGetVisualMaterialOfIndexedTriangles(GLI_BIG_GLOBALS->p_stCurrentObject, xElement,
                                             &GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial);
    if (GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->uiFlags & GLI_C_uwMatSkipElement)
        return;
    p_stElement = (GEO_tdstElementIndexedTriangles *)GLI_BIG_GLOBALS->p_stCurrentObject->d_stListOfElements[xElement];
    if (!(GLI_BIG_GLOBALS->ulDrawMask & GLI_C_ulDrawMaskIgnorePortals) && p_stElement->ucVisibleInPortal == 0)
        return;
    if (GLI_g_bElementsAsModifiers != 0) {
        GLI_fn_bAddModifierInList(p_stElement, 0);
        return;
    }
    GLI_g_p_stCurrentMultiMaterial = GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->a_stMultiMaterial;
    if (GLI_Material_IsSpriteGenerator(GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial)) {
        GLI_vDoMaterialSelectionForSpriteGenerator();
        if (GLI_BIG_GLOBALS->ulRenderFlags & GLI_C_ulRenderFlagTransparent)
            GLI_v_AddNodeInList(p_stElement, GLI_C_ulNodeZElement, GLI_BIG_GLOBALS->p_stZList, 0);
        else
            GLI_vSendEITToSpriteGenerator(
                (GEO_tdstElementIndexedTriangles *)GLI_BIG_GLOBALS->p_stCurrentObject->d_stListOfElements[xElement]);
        return;
    }
    GLI_BIG_GLOBALS->xCurrentElementIndex = xElement;
    {
        ubiU32 ulMode = ((GLI_tdstIndexedTrianglesView *)GLI_BIG_GLOBALS->p_stCurrentObject
                             ->d_stListOfElements[xElement])->ulMultiTextureMode;

        if (ulMode != GLI_C_ulMultiTextureNone)
            GLI_DRV_vDoMultiTextureSelection(ulMode);
        else
            GLI_vDoMaterialSelection();
    }
    if (GLI_g_bSendingACharacter) {
        /* personnage : texture × couleur × 2, alpha de la texture
         * EN: character: texture × color × 2, texture alpha */
        GLI_fn_vSetStage0State(&p_stStage0->ulColorOp, D3DTSS_COLOROP, D3DTOP_MODULATE2X);
        GLI_fn_vSetStage0State(&p_stStage0->ulColorArg1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        GLI_fn_vSetStage0State(&p_stStage0->ulColorArg2, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        GLI_fn_vSetStage0State(&p_stStage0->ulAlphaOp, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        GLI_fn_vSetStage0State(&p_stStage0->ulAlphaArg1, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        GLI_fn_vSetStage0State(&p_stStage0->ulAlphaArg2, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    }
    p_stObj = GLI_BIG_GLOBALS->p_stCurrentObject;
    ulReflection = p_stObj->ulReflectionType;
    if (ulReflection & GLI_C_ulReflectionMirror) {
        if (GLI_fn_bReflectionAllowed())
            GLI_v_AddNodeInList(p_stElement, GLI_C_ulNodeZElement, GLI_BIG_GLOBALS->p_stZList3, 0);
        return;
    }
    if (ulReflection & GLI_C_ulReflectionHeat) {
        if (GLI_DX8_g_lBitsPerPixel == GLI_C_lReflectionBPP
            && (GLI_BIG_GLOBALS->ulSFXOptions & GLI_C_ulSFXHeat) == GLI_C_ulSFXHeat
            && (GLI_BIG_GLOBALS->ulSFXCaps & GLI_C_ulSFXHeat) == GLI_C_ulSFXHeat) {
            GLI_v_AddNodeInList(p_stElement, GLI_C_ulNodeZElement, GLI_BIG_GLOBALS->p_stZList2, 0);
            GLI_v_AddNodeInList(p_stElement, GLI_C_ulNodeZElement, GLI_BIG_GLOBALS->p_stZList3, 0);
        }
        return;
    }
    if (GLI_BIG_GLOBALS->ulRenderFlags & GLI_C_ulRenderFlagTransparent) {
        GLI_v_AddNodeInList(p_stElement, GLI_C_ulNodeZElement, GLI_BIG_GLOBALS->p_stZList, GLI_g_bSendingACharacter);
        return;
    }
    R3_PROF_BEGIN(CLIP);
    GLI_DRV_xSendElementTIToClip_TRIANGLES(p_stObj->d_stListOfElements[xElement]);
    R3_PROF_END(CLIP);
    if ((GLI_BIG_GLOBALS->p_stCurrentObject->ulReflectionType & GLI_C_ulReflectionLight) && GLI_fn_bReflectionAllowed())
        GLI_v_AddNodeInList(p_stElement, GLI_C_ulNodeZElement, GLI_BIG_GLOBALS->p_stZList2, 0);
}

/* 0x1194e0 : envoie les éléments de l'objet courant : triangles indexés dessinés avec les lumières, sprites
 * transparents mis en attente (liste de tri, une fois par élément) et sprites opaques dessinés tout de suite, orientés
 * comme la caméra (matrice calculée au premier sprite opaque)
 * EN: send the elements of the current object: indexed triangles drawn with the lights, transparent
 * sprites queued (sort list, once per element) and opaque sprites drawn immediately, oriented
 * like the camera (matrix computed at the first opaque sprite) */
void GLI_xSendObjectElement(ubiU8 ucUnused, GLD_tdstViewportAttributes *p_stVpt)
{
    GEO_tdstGeometricObject *p_stSavedObject = GLI_BIG_GLOBALS->p_stCurrentObject;
    GLI_tdstD3DMatrix stMatrix;     /* m[3][0..2] : écrits par GLI_vDrawIndexedSprite
                                     * EN: m[3][0..2]: written by GLI_vDrawIndexedSprite */
    ubiS16 xElem;

    (void)ucUnused;
    for (xElem = 0; xElem < GLI_BIG_GLOBALS->p_stCurrentObject->xNbElements; xElem++) {
        GEO_tdstGeometricObject *p_stObj = GLI_BIG_GLOBALS->p_stCurrentObject;
        GLI_tdstElementSpriteView *p_stElement;
        GLI_tdstIndexedSpriteView *p_stSprite, *p_stEnd;
        ubiU8 bFirstOpaque, bFirstTransparent;
        ubiU32 ulSavedMask;

        switch (p_stObj->d_xListOfElementsTypes[xElem]) {
        case GEO_C_xElementIndexedTriangles:
            GLI_g_p_stElementViewport = p_stVpt;
            GLI_fn_vSendElementIndexedTriangleToViewportWithLights(xElem);
            continue;
        case GEO_C_xElementSprites:
            break;
        default:
            continue;
        }
        bFirstOpaque = 1;
        bFirstTransparent = 1;
        p_stElement = (GLI_tdstElementSpriteView *)p_stObj->d_stListOfElements[xElem];
        ulSavedMask = GLI_BIG_GLOBALS->ulDrawMask;
        GLI_BIG_GLOBALS->ulDrawMask = ulSavedMask & ~GLI_C_ulMatTypeNoSort;
        p_stSprite = p_stElement->d_stListOfSprites;
        p_stEnd = p_stSprite + p_stElement->xNbSprites;
        for (; p_stSprite != p_stEnd; p_stSprite++) {
            GLI_tdstMaterial *p_stMat = *p_stSprite->p_stSprite->p_hVisualMaterial;

            GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = p_stMat;
            GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = p_stMat; /* écrit deux fois par l'original
                                                                     * EN: written twice by the original */
            GLI_vDoMaterialSelection();
            if (GLI_BIG_GLOBALS->ulRenderFlags & GLI_C_ulRenderFlagTransparent) {
                if (bFirstTransparent) {
                    GLI_DX8_vRegisterD3DWorldMatrix(
                        (GLI_tdstD3DMatrix *)&GLI_g_p_stCurrentStackMatrix->stTransformMatrix);
#ifndef R3_NATIVE
                    p_stElement->p_stObject = GLI_BIG_GLOBALS->p_stCurrentObject;
#else
                    GLI_fn_vSetSpriteElementObject(p_stElement, GLI_BIG_GLOBALS->p_stCurrentObject);
#endif
                    GLI_v_AddNodeInZList(p_stElement, GLI_C_lZListTypeSprites, 0);
                    bFirstTransparent = 0;
                }
                continue;
            }
            if (bFirstOpaque) {
                MTH4D_tdstMatrix *p_stCam = &((GLI_tdstCamera *)GLI_BIG_GLOBALS->p_stCurrentViewport->p_vSpecificToXD
                                                  ->p_stCam)->stMatrix.stTransformMatrix;

                GLI_M_vCopyBySize(&GLI_BIG_GLOBALS->stSpriteMatrix, &GLI_g_p_stCurrentStackMatrix->stTransformMatrix,
                                  sizeof(GLI_tdstD3DMatrix));
                if (MAT_fn_bHasScale(GLI_g_p_stCurrentStackMatrix)) {
                    float fScale = MAT_fn_xGetXScale(GLI_g_p_stCurrentStackMatrix);

                    /* sic (supposé) : avec échelle, la ligne 1 (composantes Z de la caméra) est mise à 0
                     * EN: sic (assumed): with scale, row 1 (Z components of the camera) is set to 0 */
                    stMatrix.m[0][0] = p_stCam->stCol_0.xX * fScale;
                    stMatrix.m[0][1] = p_stCam->stCol_1.xX * fScale;
                    stMatrix.m[0][2] = p_stCam->stCol_2.xX * fScale;
                    stMatrix.m[1][2] = 0.0f;
                    stMatrix.m[1][1] = 0.0f;
                    stMatrix.m[1][0] = 0.0f;
                    stMatrix.m[2][0] = p_stCam->stCol_0.xY * fScale;
                    stMatrix.m[2][1] = p_stCam->stCol_1.xY * fScale;
                    stMatrix.m[2][2] = p_stCam->stCol_2.xY * fScale;
                } else {
                    stMatrix.m[0][0] = p_stCam->stCol_0.xX;
                    stMatrix.m[2][0] = p_stCam->stCol_0.xY;
                    stMatrix.m[1][0] = p_stCam->stCol_0.xZ;
                    stMatrix.m[0][1] = p_stCam->stCol_1.xX;
                    stMatrix.m[2][1] = p_stCam->stCol_1.xY;
                    stMatrix.m[1][1] = p_stCam->stCol_1.xZ;
                    stMatrix.m[0][2] = p_stCam->stCol_2.xX;
                    stMatrix.m[2][2] = p_stCam->stCol_2.xY;
                    stMatrix.m[1][2] = p_stCam->stCol_2.xZ;
                }
                stMatrix.m[2][3] = 0.0f;
                stMatrix.m[1][3] = 0.0f;
                stMatrix.m[0][3] = 0.0f;
                stMatrix.m[3][3] = 1.0f;
                bFirstOpaque = 0;
            }
            GLI_vDrawIndexedSprite(GLI_BIG_GLOBALS->p_stCurrentViewport, GLI_BIG_GLOBALS->p_stCurrentObject,
                                   p_stSprite, &stMatrix);
        }
        GLI_BIG_GLOBALS->ulDrawMask = ulSavedMask;
        GLI_BIG_GLOBALS->p_stCurrentObject = p_stSavedObject;
    }
}

/* ==== Particules : feuilles ==============================================================================
 * EN: ==== Particles: leaves ================================================================================== */

/* Feuille (particule AGO2, 144 octets ; vue partielle, noms supposés)
 * EN: Leaf (AGO2 particle, 144 bytes; partial view, assumed names) */
typedef struct GLI_tdstLeafParticleView {
    MTH3D_tdstVector stPosition;             /* +0x00 */
    ubiU8 aUnknown0c[0x50 - 0x0c];
    MTH3D_tdstVector stHalfAxis1;            /* +0x50 demi-côté de la feuille | EN: +0x50 half-side of the leaf */
    ubiU8 aUnknown5c[0x60 - 0x5c];
    MTH3D_tdstVector stHalfAxis2;            /* +0x60 autre demi-côté | EN: +0x60 other half-side */
    ubiU8 aUnknown6c[0x80 - 0x6c];
    float xAlpha;                            /* +0x80 opacité, de 0 à 255 | EN: +0x80 opacity, from 0 to 255 */
    ubiU32 ulHidden;                         /* +0x84 non nul : feuille non dessinée
                                              * EN: +0x84 nonzero: leaf not drawn */
    ubiU8 aUnknown88[0x90 - 0x88];
} GLI_tdstLeafParticleView;
R3_CHECK_OFFSET(GLI_tdstLeafParticleView, ulHidden, 0x84);
_Static_assert(sizeof(GLI_tdstLeafParticleView) == 0x90, "GLI_tdstLeafParticleView");

#define GLI_C_ulRainQuadVertices 1996           /* tampon de la pluie : dessiné et vidé au-delà
                                                 * EN: rain buffer: drawn and emptied beyond this */
#define GLI_C_ulRainVertexStride 24             /* GLI_tdstVertex3D */
#define GLI_C_ulRainVertexFVF 0x142u            /* D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1 */

extern IDirect3DIndexBuffer8 *GLI_g_p_stQuadIndexBuffer;
extern IDirect3DVertexBuffer8 *GLI_g_p_stRainVertexBuffer;
extern ubiU32 GLI_g_ulNbRainVertices;
extern ubiU8 *GLI_g_p_ucRainVertices;
extern ubiU8 *GLI_g_p_ucRainCurrentVertex;

void GLI_vDoTransparentTextureSelectionForSpritegen(void);

/* Dessine les quads en attente dans le tampon de la pluie | EN: Draw the pending quads in the rain buffer */
static void GLI_fn_vDrawRainQuads(void)
{
    IDirect3DVertexBuffer8_Unlock(GLI_g_p_stRainVertexBuffer);
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, GLI_g_p_stRainVertexBuffer, GLI_C_ulRainVertexStride);
    IDirect3DDevice8_SetIndices(GLI_DX8_g_p_stDevice, GLI_g_p_stQuadIndexBuffer, 0);
    IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, GLI_C_ulRainVertexFVF);
    IDirect3DDevice8_DrawIndexedPrimitive(GLI_DX8_g_p_stDevice, D3DPT_TRIANGLELIST, 0, GLI_g_ulNbRainVertices, 0,
                                          GLI_g_ulNbRainVertices >> 1);
}

/* 0x110470 : feuilles (quads de deux demi-côtés autour de leur position, blancs avec leur opacité) écrites dans le
 * tampon de la pluie, dessinées par paquets ; le tampon est rendu à la fin. Les positions sont écrites par
 * GLI_g_p_ucRainCurrentVertex, les couleurs par GLI_g_p_ucRainVertices (les deux avancent ensemble).
 * EN: leaves (quads of two half-sides around their position, white with their opacity) written into the
 * rain buffer, drawn in batches; the buffer is returned at the end. Positions are written through
 * GLI_g_p_ucRainCurrentVertex, colors through GLI_g_p_ucRainVertices (both advance together). */
void GLI_vDisplaySerialLeaves(GLD_tdstViewportAttributes *p_stVpt, GLI_tdstLeafParticleView *d_stLeaves, ubiS32 lNb,
                              void *p_vMaterial, float fUnused1, float fUnused2)
{
    GLI_tdstLeafParticleView *p_stLeaf = d_stLeaves;

    (void)p_stVpt;
    (void)fUnused1;
    (void)fUnused2;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = (GLI_tdstMaterial *)p_vMaterial;
    GLI_vDoTransparentTextureSelectionForSpritegen();
    for (; lNb != 0; lNb--, p_stLeaf++) {
        if (p_stLeaf->ulHidden == 0) {
            float xPX = p_stLeaf->stPosition.xX, xPY = p_stLeaf->stPosition.xY, xPZ = p_stLeaf->stPosition.xZ;
            float xAX = p_stLeaf->stHalfAxis1.xX, xAY = p_stLeaf->stHalfAxis1.xY, xAZ = p_stLeaf->stHalfAxis1.xZ;
            float xBX = p_stLeaf->stHalfAxis2.xX, xBY = p_stLeaf->stHalfAxis2.xY, xBZ = p_stLeaf->stHalfAxis2.xZ;
            float xMX = xPX - xAX, xMY = xPY - xAY, xMZ = xPZ - xAZ;     /* position - demi-côté 1
                                                                          * EN: position - half-side 1 */
            float xQX = xPX + xAX, xQY = xPY + xAY, xQZ = xPZ + xAZ;     /* position + demi-côté 1
                                                                          * EN: position + half-side 1 */
            ubiU32 ulColor = ((ubiU32)R3_FloatToS32(p_stLeaf->xAlpha) << 24) | 0x00FFFFFFu;

            /* pointeurs relus à chaque écriture, comme l'original
             * EN: pointers reread at each write, like the original */
            ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[0].fX = xMX - xBX;
            ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[0].fY = xMY - xBY;
            ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[0].fZ = xMZ - xBZ;
            ((GLI_tdstVertex3D *)GLI_g_p_ucRainVertices)[0].ulColor = ulColor;
            ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[0].fU = 1.0f;
            ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[0].fV = 1.0f;
            ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[1].fX = xQX - xBX;
            ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[1].fY = xQY - xBY;
            ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[1].fZ = xQZ - xBZ;
            ((GLI_tdstVertex3D *)GLI_g_p_ucRainVertices)[1].ulColor = ulColor;
            ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[1].fU = 0.0f;
            ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[1].fV = 1.0f;
            ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[2].fX = xBX + xQX;
            ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[2].fY = xBY + xQY;
            ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[2].fZ = xBZ + xQZ;
            ((GLI_tdstVertex3D *)GLI_g_p_ucRainVertices)[2].ulColor = ulColor;
            ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[2].fU = 0.0f;
            ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[2].fV = 0.0f;
            ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[3].fX = xBX + xMX;
            ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[3].fY = xBY + xMY;
            ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[3].fZ = xBZ + xMZ;
            ((GLI_tdstVertex3D *)GLI_g_p_ucRainVertices)[3].ulColor = ulColor;
            ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[3].fU = 1.0f;
            ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[3].fV = 0.0f;
            {
                ubiU8 *p_ucCurrent = GLI_g_p_ucRainCurrentVertex + 4 * GLI_C_ulRainVertexStride;
                ubiU8 *p_ucVertices = GLI_g_p_ucRainVertices + 4 * GLI_C_ulRainVertexStride;
                ubiU32 ulNb = GLI_g_ulNbRainVertices + 4;

                GLI_g_p_ucRainCurrentVertex = p_ucCurrent;
                GLI_g_p_ucRainVertices = p_ucVertices;
                GLI_g_ulNbRainVertices = ulNb;
            }
        }
        if (GLI_g_ulNbRainVertices >= GLI_C_ulRainQuadVertices) {
            GLI_fn_vDrawRainQuads();
            if (IDirect3DVertexBuffer8_Lock(GLI_g_p_stRainVertexBuffer, 0, 0, &GLI_g_p_ucRainVertices,
                                            D3DLOCK_DISCARD) < 0)
                GLI_g_p_ucRainVertices = NULL;
            GLI_g_ulNbRainVertices = 0;
            GLI_g_p_ucRainCurrentVertex = GLI_g_p_ucRainVertices;
        }
    }
    if (GLI_g_ulNbRainVertices != 0) {
        GLI_fn_vDrawRainQuads();
        GLI_g_ulNbRainVertices = 0;
    } else {
        IDirect3DVertexBuffer8_Unlock(GLI_g_p_stRainVertexBuffer);
    }
}

/* ==== Envoi d'un objet avec les lumières =================================================================
 * EN: ==== Sending an object with the lights ================================================================== */

#define GLI_C_lMaxPointsPerObject 5000          /* objets plus grands non dessinés | EN: larger objects not drawn */
#define GLI_C_ulDrawMaskSinusAlt 0x80000000u    /* ulDrawMask : choisit l'effet sinusoïdal de l'état 2 (sinon état 1)
                                                 * EN: ulDrawMask: chooses the sine effect of state 2 (otherwise
                                                 * state 1) */
#define GLI_C_ulDrawMaskDynShadow 0x01000000u   /* lDrawMask : l'objet reçoit l'ombre dynamique (supposé)
                                                 * EN: lDrawMask: the object receives the dynamic shadow (assumed) */
#define GLI_C_ucSinusStateNoAlt 1               /* GLI_g_ucSinusEffectState */
#define GLI_C_ucSinusStateAlt 2
#define GLI_C_ucSinusStateAll 3

extern MTH3D_tdstVector GLI_g_a_stSavedLightAxisZ[];
extern ubiU32 GLI_g_a_ulSavedLightPainting[];
extern ubiU32 GLI_g_a_ulSavedLightType[];
extern GEO_tdstColor GLI_g_a_stSavedLightColor[];

ACP_tdxBool GEO_bIsLookAt(GEO_tdstGeometricObject *p_stObj);
void GEO_vTurnLookAt(GEO_tdstGeometricObject *p_stObj, GLD_tdstViewportAttributes *p_stVpt, GLI_tdstCamera *p_stCam,
                     MAT_tdstTransformation *p_stMatrix);
void GLI_vSendObjectToLights(GLI_tdstLight **d_p_stLights, GEO_tdstGeometricObject *p_stObj, ubiS32 lNbLights,
                             ubiS32 lParam);
void GLI_fn_vSetStencil(void);
void GLI_fn_vResetStencil(void);

/* 0x118ee0 : dessine un objet géométrique dans le viewport : grosses globales préparées (objet, masque, matrices,
 * caméra), matrice orientée vers la caméra le temps du dessin pour les objets « look at », lumières appliquées à
 * l'objet (puis remises : type, couleur, axe, bIsPainting), effet sinusoïdal, éléments, contour, ombre dynamique
 * EN: draw a geometric object in the viewport: big globals prepared (object, mask, matrices,
 * camera), matrix turned toward the camera while drawing for "look at" objects, lights applied to
 * the object (then put back: type, color, axis, bIsPainting), sine effect, elements, outline, dynamic shadow */
void GLI_xSendObjectToViewportWithLights(GLD_tdstViewportAttributes *p_stVpt, GEO_tdstGeometricObject *p_stObj,
                                         ubiS32 lDrawMask)
{
    MAT_tdstTransformation stSavedMatrix;
    GLD_tdstSpecificAttributes *p_stSpecific;
    ubiS32 i, lNbLights;
    ubiU8 ucSinusState;

    /* matrice sauvée mise à zéro d'abord (84 octets), comme l'original
     * EN: saved matrix zeroed first (84 bytes), like the original */
    {
        ubiU32 *p_ulWord = (ubiU32 *)&stSavedMatrix;

        for (i = 0; i < (ubiS32)(sizeof(stSavedMatrix) / sizeof(ubiU32)); i++)
            p_ulWord[i] = 0;
    }
    if (p_stObj->xNbPoints > GLI_C_lMaxPointsPerObject)
        return;
    p_stSpecific = p_stVpt->p_vSpecificToXD;
    GLI_BIG_GLOBALS->p_stCurrentViewport = p_stVpt;
    GLI_BIG_GLOBALS->ulDrawMask = (ubiU32)lDrawMask;
    GLI_BIG_GLOBALS->ulRenderFlags = 0;
    GLI_BIG_GLOBALS->p_stCurrentObject = p_stObj;
    GLI_BIG_GLOBALS->p_stCurrentMatrix = GLI_g_p_stCurrentStackMatrix;
    GLI_BIG_GLOBALS->p_stCameraMatrix = &((GLI_tdstCamera *)p_stSpecific->p_stCam)->stMatrix;
    GLI_BIG_GLOBALS->p_stCurrentCamera = (GLI_tdstCamera *)p_stSpecific->p_stCam;
    if (GEO_bIsLookAt(p_stObj)) {
        stSavedMatrix = *GLI_g_p_stCurrentStackMatrix;
        GEO_vTurnLookAt(p_stObj, p_stVpt, NULL, GLI_g_p_stCurrentStackMatrix);
    }
    GLI_DX8_vRegisterD3DWorldMatrix((GLI_tdstD3DMatrix *)&GLI_g_p_stCurrentStackMatrix->stTransformMatrix);
    if (IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_WORLD,
                                      &GLI_g_p_stCurrentStackMatrix->stTransformMatrix) < 0)
        return;
    R3_PROF_BEGIN(OBJETS);
    GLI_DRV_vComputeFogEffect();
    lNbLights = GLI_g_lNbLightsInViewport;
    for (i = 0; i < lNbLights; i++) {
        GLI_tdstLight *p_stLight = GLI_g_a_p_stLightsInViewport[i];

        GLI_g_a_ulSavedLightType[i] = p_stLight->lTypeOfLight;
        GLI_g_a_ulSavedLightPainting[i] = p_stLight->bIsPainting;
        GLI_g_a_stSavedLightColor[i].xR = p_stLight->stColor.xR;
        GLI_g_a_stSavedLightColor[i].xG = p_stLight->stColor.xG;
        GLI_g_a_stSavedLightColor[i].xB = p_stLight->stColor.xB;
        GLI_g_a_stSavedLightColor[i].xA = p_stLight->stColor.xA;
        GLI_g_a_stSavedLightAxisZ[i].xX = p_stLight->stMatrix.stTransformMatrix.stCol_2.xX;
        GLI_g_a_stSavedLightAxisZ[i].xY = p_stLight->stMatrix.stTransformMatrix.stCol_2.xY;
        GLI_g_a_stSavedLightAxisZ[i].xZ = p_stLight->stMatrix.stTransformMatrix.stCol_2.xZ;
    }
    R3_PROF_BEGIN(LUMIERES);
    GLI_vSendObjectToLights(GLI_g_a_p_stLightsInViewport, GLI_BIG_GLOBALS->p_stCurrentObject,
                            GLI_g_lNbLightsInViewport, 0);
    R3_PROF_END(LUMIERES);
    if (GLI_g_ucDynShadowState)
        GLI_fn_vSetStencil();
    ucSinusState = GLI_g_ucSinusEffectState;
    if ((ucSinusState == GLI_C_ucSinusStateNoAlt && !(GLI_BIG_GLOBALS->ulDrawMask & GLI_C_ulDrawMaskSinusAlt))
        || ((ubiS8)ucSinusState == GLI_C_ucSinusStateAlt && (GLI_BIG_GLOBALS->ulDrawMask & GLI_C_ulDrawMaskSinusAlt))
        || (ubiS8)ucSinusState == GLI_C_ucSinusStateAll)
        GLI_vApplySinusToObject(p_stObj);
    R3_PROF_BEGIN(ELEMENTS);
    GLI_xSendObjectElement(0, p_stVpt);
    R3_PROF_END(ELEMENTS);
    GLI_vDrawOutline();
    if (GLI_g_ucDynShadowState && ((ubiU32)lDrawMask & GLI_C_ulDrawMaskDynShadow)) {
        GLI_fn_vResetStencil();
        R3_PROF_BEGIN(OMBRES);
        GLI_vDrawDynamicShadow();
        R3_PROF_END(OMBRES);
    }
    if (GEO_bIsLookAt(p_stObj))
        *GLI_g_p_stCurrentStackMatrix = stSavedMatrix;
    lNbLights = GLI_g_lNbLightsInViewport;
    for (i = 0; i < lNbLights; i++) {
        GLI_g_a_p_stLightsInViewport[i]->lTypeOfLight = (ubiU16)GLI_g_a_ulSavedLightType[i];
        GLI_g_a_p_stLightsInViewport[i]->bIsPainting = (ubiU8)GLI_g_a_ulSavedLightPainting[i];
        GLI_g_a_p_stLightsInViewport[i]->stColor.xR = GLI_g_a_stSavedLightColor[i].xR;
        GLI_g_a_p_stLightsInViewport[i]->stColor.xG = GLI_g_a_stSavedLightColor[i].xG;
        GLI_g_a_p_stLightsInViewport[i]->stColor.xB = GLI_g_a_stSavedLightColor[i].xB;
        GLI_g_a_p_stLightsInViewport[i]->stColor.xA = GLI_g_a_stSavedLightColor[i].xA;
        GLI_g_a_p_stLightsInViewport[i]->stMatrix.stTransformMatrix.stCol_2.xX = GLI_g_a_stSavedLightAxisZ[i].xX;
        GLI_g_a_p_stLightsInViewport[i]->stMatrix.stTransformMatrix.stCol_2.xY = GLI_g_a_stSavedLightAxisZ[i].xY;
        GLI_g_a_p_stLightsInViewport[i]->stMatrix.stTransformMatrix.stCol_2.xZ = GLI_g_a_stSavedLightAxisZ[i].xZ;
    }
    R3_PROF_END(OBJETS);
}

/* ==== Volumes d'ombre des éléments =======================================================================
 * EN: ==== Element shadow volumes ============================================================================= */

#define GLI_C_xNoShadowVertex -1                /* a_xShadowPointRemap : sommet pas encore créé
                                                 * EN: a_xShadowPointRemap: vertex not yet created */

extern MTH3D_tdstVector GLI_g_a_stShadowVertexPool[];
extern GEO_tdstTripledIndex GLI_g_a_stShadowTrianglePool[];
extern ubiU32 GLI_g_ulNbModifiers;
extern ubiU8 GLI_g_ucDynShadowParam;

/* Nouveau modificateur (volume d'ombre) de l'objet courant, sommets et triangles pris à la suite des réserves
 * EN: New modifier (shadow volume) of the current object, vertices and triangles taken next from the pools */
static GLI_tdstModifier *GLI_fn_p_stNewShadowModifier(void)
{
    GLI_tdstModifier *p_stModifier = &GLI_g_a_stModifiers[GLI_g_ulNbModifiers];

    p_stModifier->d_stVertices = &GLI_g_a_stShadowVertexPool[GLI_g_ulDynShadowCounter1];
    GLI_g_ulNbModifiers++;
    p_stModifier->d_stTriangles = &GLI_g_a_stShadowTrianglePool[GLI_g_ulDynShadowCounter4];
    p_stModifier->p_stObject = GLI_BIG_GLOBALS->p_stCurrentObject;
    p_stModifier->ulNbTriangles = 0;
    p_stModifier->ulNbVertices = 0;
    p_stModifier->p_vData = NULL;
    p_stModifier->p_stMatrixData = &GLI_BIG_GLOBALS->p_stCurrentMatrix->stTransformMatrix;
    return p_stModifier;
}

/* Sommets d'ombre du point xPoint (s'il n'en a pas encore) : point + direction locale, point + extrusion ; le
 * point reçoit 2 × n° du premier
 * EN: Shadow vertices of point xPoint (if it has none yet): point + local direction, point + extrusion; the
 * point receives 2 × number of the first */
static void GLI_fn_vAddShadowPoint(GLI_tdstModifier *p_stModifier, ubiS16 xPoint, ubiS16 *p_xNbNew)
{
    ubiS16 *a_xRemap = GLI_BIG_GLOBALS->a_xShadowPointRemap;
    MTH3D_tdstVector *p_stPoint, *p_stVertex;
    float xDX, xDY, xDZ;
    ubiS16 xIndex;

    if (a_xRemap[xPoint] != GLI_C_xNoShadowVertex)
        return;
    xIndex = (ubiS16)((*p_xNbNew)++ * 2);
    a_xRemap[xPoint] = xIndex;
    xDX = GLI_g_stLocalShadowDirection.xX;
    xDY = GLI_g_stLocalShadowDirection.xY;
    xDZ = GLI_g_stLocalShadowDirection.xZ;
    p_stVertex = &((MTH3D_tdstVector *)p_stModifier->d_stVertices)[xIndex];
    p_stPoint = &GLI_BIG_GLOBALS->p_stCurrentObject->d_stListOfPoints[xPoint];
    p_stVertex[0].xX = p_stPoint->xX + xDX;
    p_stVertex[0].xY = p_stPoint->xY + xDY;
    p_stVertex[0].xZ = p_stPoint->xZ + xDZ;
    p_stVertex[1].xX = p_stPoint->xX + GLI_g_stLocalShadowExtrusion.xX;
    p_stVertex[1].xY = p_stPoint->xY + GLI_g_stLocalShadowExtrusion.xY;
    p_stVertex[1].xZ = p_stPoint->xZ + GLI_g_stLocalShadowExtrusion.xZ;
}

/* Ajoute un triangle à la suite (*p_p_xOut avance) | EN: Append a triangle (*p_p_xOut advances) */
static void GLI_fn_vPutShadowTriangle(ubiS16 **p_p_xOut, ubiS16 xA, ubiS16 xB, ubiS16 xC)
{
    (*p_p_xOut)[0] = xA;
    (*p_p_xOut)[1] = xB;
    (*p_p_xOut)[2] = xC;
    *p_p_xOut += 3;
}

/* Côté du volume le long de l'arête (xA, xB) : deux triangles entre les sommets proches et extrudés
 * EN: Side of the volume along edge (xA, xB): two triangles between the near and extruded vertices */
static void GLI_fn_vPutShadowSide(GLI_tdstModifier *p_stModifier, ubiS16 **p_p_xOut, ubiS16 xA, ubiS16 xB)
{
    GLI_fn_vPutShadowTriangle(p_p_xOut, xA, (ubiS16)(xA + 1), (ubiS16)(xB + 1));
    GLI_fn_vPutShadowTriangle(p_p_xOut, xA, (ubiS16)(xB + 1), xB);
    GLI_g_ulDynShadowCounter4 += 2;
    p_stModifier->ulNbTriangles += 2;
}

/* Fin d'un volume : faces (et leur copie extrudée si GLI_g_ucDynShadowParam) et sommets comptés
 * EN: End of a volume: faces (and their extruded copy if GLI_g_ucDynShadowParam) and vertices counted */
static void GLI_fn_vCountShadowFaces(GLI_tdstModifier *p_stModifier, ubiS16 xNbFaces, ubiU8 bCaps, ubiS16 xNbNew)
{
    ubiU32 ulCounter = GLI_g_ulDynShadowCounter4 + (ubiU32)(ubiS32)xNbFaces;

    GLI_g_ulDynShadowCounter4 = ulCounter;
    p_stModifier->ulNbTriangles += (ubiU32)(ubiS32)xNbFaces;
    if (bCaps) {
        GLI_g_ulDynShadowCounter4 = ulCounter + (ubiU32)(ubiS32)xNbFaces;
        p_stModifier->ulNbTriangles += (ubiU32)(ubiS32)xNbFaces;
    }
    p_stModifier->ulNbVertices += (ubiU32)(xNbNew * 2);
    GLI_g_ulDynShadowCounter1 += (ubiU32)(xNbNew * 2);
}

/* 0x1271a0 : volume d'ombre d'un élément d'objet transparent : toutes les faces (dans leur sens, retournées si elles
 * ne font pas face à la lumière), côtés le long de toutes leurs arêtes
 * EN: shadow volume of an element of a transparent object: all the faces (in their winding, flipped if they
 * do not face the light), sides along all their edges */
void GLI_vDrawDynamicShadowElem_OnlyLonelyEdges_ForTransparentObject(GEO_tdstElementIndexedTriangles *p_stElement,
                                                                     ubiS16 *p_xUnused)
{
    GLI_tdstModifier *p_stModifier;
    GEO_tdstTripledIndex *p_stFace;
    ubiS16 *p_xFaceEdges, *p_xFaceEntry, *p_xOut;
    MTH3D_tdstVector *d_stPoints;
    ubiS16 xNbFaces = 0, xNbNew = 0, xFace, k;
    ubiU8 bCaps;

    (void)p_xUnused;
    if (!GLI_g_bStencilAvailable || GLI_g_ulNbModifiers >= GLI_C_lMaxModifiers)
        return;
#ifdef R3_NATIVE
    /* données de Rayman 3 HD converties (tools/loader/hd_to_mac.py) : pas de liste d'arêtes par face (la HD fait
     * ses ombres par carte d'ombre) ; jamais nulle dans les données Mac ou PC
     * EN: converted Rayman 3 HD data (tools/loader/hd_to_mac.py): no edge list per face (the HD does
     * its shadows with a shadow map); never null in the Mac or PC data */
    if (((GLI_tdstIndexedTrianglesView *)p_stElement)->d_xListOfFacesEdges == NULL)
        return;
#endif
    p_stModifier = GLI_fn_p_stNewShadowModifier();
    memset(GLI_BIG_GLOBALS->a_ucShadowEdgeUse, 0,
           (R3_size_t)(GLI_M_OutlineView(GLI_BIG_GLOBALS->p_stCurrentObject)->xNbOutlineEdges * 2));
    p_stFace = p_stElement->d_stListOfFacesTripled;
    p_xFaceEdges = ((GLI_tdstIndexedTrianglesView *)p_stElement)->d_xListOfFacesEdges;
    d_stPoints = GLI_BIG_GLOBALS->p_stCurrentObject->d_stListOfPoints;
    p_xFaceEntry = GLI_BIG_GLOBALS->a_xShadowFaces;
    memset(GLI_BIG_GLOBALS->a_xShadowPointRemap, 255, (R3_size_t)(GLI_BIG_GLOBALS->p_stCurrentObject->xNbPoints * 2));
    for (xFace = 0; xFace < p_stElement->xNbFaces; xFace++, p_stFace++, p_xFaceEdges += 3) {
        ubiS16 xA = p_stFace->a3_xIndex[0], xB = p_stFace->a3_xIndex[1], xC = p_stFace->a3_xIndex[2];

        GLI_BIG_GLOBALS->a_ucShadowEdgeUse[p_xFaceEdges[0]]++;
        GLI_BIG_GLOBALS->a_ucShadowEdgeUse[p_xFaceEdges[1]]++;
        GLI_BIG_GLOBALS->a_ucShadowEdgeUse[p_xFaceEdges[2]]++;
        p_xFaceEntry[0] = xFace;
        p_xFaceEntry[1] = (ubiS16)GLI_bTestFaceOrientation(&d_stPoints[xA], &d_stPoints[xB], &d_stPoints[xC],
                                                           (MTH3D_tdstVector *)&GLI_g_stLocalShadowDirection4D);
        p_xFaceEntry += 2;
        xNbFaces++;
        GLI_fn_vAddShadowPoint(p_stModifier, xA, &xNbNew);
        GLI_fn_vAddShadowPoint(p_stModifier, xB, &xNbNew);
        GLI_fn_vAddShadowPoint(p_stModifier, xC, &xNbNew);
    }
    p_xOut = (ubiS16 *)p_stModifier->d_stTriangles;
    bCaps = GLI_g_ucDynShadowParam;
    p_xFaceEntry = GLI_BIG_GLOBALS->a_xShadowFaces;
    for (k = 0; k < xNbFaces; k++, p_xFaceEntry += 2) {
        ubiS16 xIndex = p_xFaceEntry[0];
        GEO_tdstTripledIndex *p_stF = &p_stElement->d_stListOfFacesTripled[xIndex];
        ubiS16 *p_xE = &((GLI_tdstIndexedTrianglesView *)p_stElement)->d_xListOfFacesEdges[xIndex * 3];
        ubiS16 xE0 = p_xE[0], xE1 = p_xE[1], xE2 = p_xE[2];
        ubiS16 xI0 = GLI_BIG_GLOBALS->a_xShadowPointRemap[p_stF->a3_xIndex[0]];
        ubiS16 xI1 = GLI_BIG_GLOBALS->a_xShadowPointRemap[p_stF->a3_xIndex[1]];
        ubiS16 xI2 = GLI_BIG_GLOBALS->a_xShadowPointRemap[p_stF->a3_xIndex[2]];

        if (p_xFaceEntry[1] != 0) {
            GLI_fn_vPutShadowTriangle(&p_xOut, xI0, xI1, xI2);
            if (bCaps)
                GLI_fn_vPutShadowTriangle(&p_xOut, (ubiS16)(xI0 + 1), (ubiS16)(xI2 + 1), (ubiS16)(xI1 + 1));
            if (GLI_BIG_GLOBALS->a_ucShadowEdgeUse[xE0] != 0)
                GLI_fn_vPutShadowSide(p_stModifier, &p_xOut, xI0, xI1);
            if (GLI_BIG_GLOBALS->a_ucShadowEdgeUse[xE1] != 0)
                GLI_fn_vPutShadowSide(p_stModifier, &p_xOut, xI1, xI2);
            if (GLI_BIG_GLOBALS->a_ucShadowEdgeUse[xE2] != 0)
                GLI_fn_vPutShadowSide(p_stModifier, &p_xOut, xI2, xI0);
        } else {
            GLI_fn_vPutShadowTriangle(&p_xOut, xI0, xI2, xI1);
            if (bCaps)
                GLI_fn_vPutShadowTriangle(&p_xOut, (ubiS16)(xI0 + 1), (ubiS16)(xI1 + 1), (ubiS16)(xI2 + 1));
            if (GLI_BIG_GLOBALS->a_ucShadowEdgeUse[xE0] != 0)
                GLI_fn_vPutShadowSide(p_stModifier, &p_xOut, xI1, xI0);
            if (GLI_BIG_GLOBALS->a_ucShadowEdgeUse[xE1] != 0)
                GLI_fn_vPutShadowSide(p_stModifier, &p_xOut, xI2, xI1);
            if (GLI_BIG_GLOBALS->a_ucShadowEdgeUse[xE2] != 0)
                GLI_fn_vPutShadowSide(p_stModifier, &p_xOut, xI0, xI2);
        }
    }
    GLI_fn_vCountShadowFaces(p_stModifier, xNbFaces, bCaps, xNbNew);
}

/* 0x1278c0 : volume d'ombre d'un élément d'objet opaque : faces tournées vers la lumière, côtés le long des seules
 * arêtes bordées par un nombre impair de ces faces (arêtes de la silhouette)
 * EN: shadow volume of an element of an opaque object: faces turned toward the light, sides only along the
 * edges bordered by an odd number of these faces (silhouette edges) */
void GLI_vDrawDynamicShadowElem_OnlyLonelyEdges_ForOpaqueObject(GEO_tdstElementIndexedTriangles *p_stElement,
                                                                ubiS16 *p_xUnused)
{
    GLI_tdstModifier *p_stModifier;
    GEO_tdstTripledIndex *p_stFace;
    ubiS16 *p_xFaceEdges, *p_xFaceEntry, *p_xOut;
    MTH3D_tdstVector *d_stPoints;
    ubiS16 xNbFaces = 0, xNbNew = 0, xFace, k;
    ubiU8 *a_ucUse;

    (void)p_xUnused;
    if (!GLI_g_bStencilAvailable || GLI_g_ulNbModifiers >= GLI_C_lMaxModifiers)
        return;
#ifdef R3_NATIVE
    /* données de Rayman 3 HD converties (tools/loader/hd_to_mac.py) : pas de liste d'arêtes par face (la HD fait
     * ses ombres par carte d'ombre) ; jamais nulle dans les données Mac ou PC
     * EN: converted Rayman 3 HD data (tools/loader/hd_to_mac.py): no edge list per face (the HD does
     * its shadows with a shadow map); never null in the Mac or PC data */
    if (((GLI_tdstIndexedTrianglesView *)p_stElement)->d_xListOfFacesEdges == NULL)
        return;
#endif
    p_stModifier = GLI_fn_p_stNewShadowModifier();
    a_ucUse = GLI_BIG_GLOBALS->a_ucShadowEdgeUse;
    memset(a_ucUse, 0, (R3_size_t)(GLI_M_OutlineView(GLI_BIG_GLOBALS->p_stCurrentObject)->xNbOutlineEdges * 2));
    p_stFace = p_stElement->d_stListOfFacesTripled;
    p_xFaceEdges = ((GLI_tdstIndexedTrianglesView *)p_stElement)->d_xListOfFacesEdges;
    d_stPoints = GLI_BIG_GLOBALS->p_stCurrentObject->d_stListOfPoints;
    p_xFaceEntry = GLI_BIG_GLOBALS->a_xShadowFaces;
    memset(GLI_BIG_GLOBALS->a_xShadowPointRemap, 255, (R3_size_t)(GLI_BIG_GLOBALS->p_stCurrentObject->xNbPoints * 2));
    for (xFace = 0; xFace < p_stElement->xNbFaces; xFace++, p_stFace++, p_xFaceEdges += 3) {
        ubiS16 xA = p_stFace->a3_xIndex[0], xB = p_stFace->a3_xIndex[1], xC = p_stFace->a3_xIndex[2];

        if (!GLI_bTestFaceOrientation(&d_stPoints[xA], &d_stPoints[xB], &d_stPoints[xC],
                                      (MTH3D_tdstVector *)&GLI_g_stLocalShadowDirection4D))
            continue;
        xNbFaces++;
        a_ucUse[p_xFaceEdges[0]]++;
        a_ucUse[p_xFaceEdges[1]]++;
        a_ucUse[p_xFaceEdges[2]]++;
        *p_xFaceEntry++ = xFace;
        GLI_fn_vAddShadowPoint(p_stModifier, xA, &xNbNew);
        GLI_fn_vAddShadowPoint(p_stModifier, xB, &xNbNew);
        GLI_fn_vAddShadowPoint(p_stModifier, xC, &xNbNew);
    }
    p_xOut = (ubiS16 *)p_stModifier->d_stTriangles;
    p_xFaceEntry = GLI_BIG_GLOBALS->a_xShadowFaces;
    for (k = 0; k < xNbFaces; k++, p_xFaceEntry++) {
        ubiS16 xIndex = *p_xFaceEntry;
        GEO_tdstTripledIndex *p_stF = &p_stElement->d_stListOfFacesTripled[xIndex];
        ubiS16 *p_xE = &((GLI_tdstIndexedTrianglesView *)p_stElement)->d_xListOfFacesEdges[xIndex * 3];
        ubiS16 xI0 = GLI_BIG_GLOBALS->a_xShadowPointRemap[p_stF->a3_xIndex[0]];
        ubiS16 xI1 = GLI_BIG_GLOBALS->a_xShadowPointRemap[p_stF->a3_xIndex[1]];
        ubiS16 xI2 = GLI_BIG_GLOBALS->a_xShadowPointRemap[p_stF->a3_xIndex[2]];
        ubiS16 xE0 = p_xE[0], xE1 = p_xE[1], xE2 = p_xE[2];

        GLI_fn_vPutShadowTriangle(&p_xOut, xI0, xI1, xI2);
        if (GLI_g_ucDynShadowParam)
            GLI_fn_vPutShadowTriangle(&p_xOut, (ubiS16)(xI0 + 1), (ubiS16)(xI2 + 1), (ubiS16)(xI1 + 1));
        /* arête au bord de la silhouette : nombre impair de faces ; compte rendu pair une fois le côté posé
         * EN: edge at the border of the silhouette: odd number of faces; count made even once the side is placed */
        if (a_ucUse[xE0] & 1) {
            GLI_fn_vPutShadowTriangle(&p_xOut, xI0, (ubiS16)(xI0 + 1), (ubiS16)(xI1 + 1));
            GLI_fn_vPutShadowTriangle(&p_xOut, xI0, (ubiS16)(xI1 + 1), xI1);
            a_ucUse[xE0]++;
            GLI_g_ulDynShadowCounter4 += 2;
            p_stModifier->ulNbTriangles += 2;
        }
        if (a_ucUse[xE1] & 1) {
            GLI_fn_vPutShadowTriangle(&p_xOut, xI1, (ubiS16)(xI1 + 1), (ubiS16)(xI2 + 1));
            GLI_fn_vPutShadowTriangle(&p_xOut, xI1, (ubiS16)(xI2 + 1), xI2);
            a_ucUse[xE1]++;
            GLI_g_ulDynShadowCounter4 += 2;
            p_stModifier->ulNbTriangles += 2;
        }
        if (a_ucUse[xE2] & 1) {
            GLI_fn_vPutShadowTriangle(&p_xOut, xI2, (ubiS16)(xI2 + 1), (ubiS16)(xI0 + 1));
            GLI_fn_vPutShadowTriangle(&p_xOut, xI2, (ubiS16)(xI0 + 1), xI0);
            a_ucUse[xE2]++;
            GLI_g_ulDynShadowCounter4 += 2;
            p_stModifier->ulNbTriangles += 2;
        }
    }
    GLI_fn_vCountShadowFaces(p_stModifier, xNbFaces, GLI_g_ucDynShadowParam, xNbNew);
}

/* ==== Duplication des tampons d'un élément ===============================================================
 * EN: ==== Duplicating the buffers of an element ============================================================== */

#define D3DLOCK_READONLY 0x10u

/* Abandon d'une duplication : tampon d'index et bloc de description libérés
 * EN: Abort of a duplication: index buffer and description block freed */
static ubiU8 GLI_fn_bCancelDuplicate(IDirect3DIndexBuffer8 *p_stIndexBuffer, GLI_tdstDX8ElementData **p_p_stData)
{
    IDirect3DIndexBuffer8_Release(p_stIndexBuffer);
    HMU_fn_vFree((void **)p_p_stData, GLI_C_ucDX8ElementDataChannel);
    return 0;
}

/* 0x11c3c0 : tampons de l'élément xElement de p_stDst copiés de ceux de p_stSrc : sommets recopiés à la suite
 * (*p_ulOffset sommets déjà copiés) dans le tampon commun p_stVertexBuffer verrouillé en p_ulData, tampon d'index
 * propre, bloc de description recopié. Faux en cas d'échec (rien n'est laissé alloué).
 * EN: buffers of element xElement of p_stDst copied from those of p_stSrc: vertices copied in sequence
 * (*p_ulOffset vertices already copied) into the common buffer p_stVertexBuffer locked at p_ulData, own index
 * buffer, description block copied. False on failure (nothing is left allocated). */
ubiU8 GLI_DX8_bDuplicateVertexBufferForIndexedTriangleElement(GEO_tdstGeometricObject *p_stDst,
                                                              GEO_tdstGeometricObject *p_stSrc, ubiS16 xElement,
                                                              IDirect3DVertexBuffer8 *p_stVertexBuffer,
                                                              ubiU32 *p_ulData, ubiU32 *p_ulOffset)
{
    GEO_tdstElementIndexedTriangles *p_stSrcElement =
        (GEO_tdstElementIndexedTriangles *)p_stSrc->d_stListOfElements[xElement];
    GEO_tdstElementIndexedTriangles *p_stDstElement =
        (GEO_tdstElementIndexedTriangles *)p_stDst->d_stListOfElements[xElement];
    GLI_tdstDX8ElementData *p_stSrcData = (GLI_tdstDX8ElementData *)p_stSrcElement->p_stDX8Data;
    GLI_tdstDX8ElementData *p_stData;
    IDirect3DIndexBuffer8 *p_stIndexBuffer;
    ubiU8 *p_ucSrcVertices, *p_ucIndices, *p_ucSrcIndices;
    ubiU32 ulUsage = D3DUSAGE_WRITEONLY, ulOffset;

    if (!GLIDX8_fnc_IsTnLHardware())
        ulUsage |= D3DUSAGE_SOFTWAREPROCESSING;
    if (IDirect3DDevice8_CreateIndexBuffer(GLI_DX8_g_p_stDevice, p_stSrcElement->xNbFaces * 6, ulUsage,
                                           D3DFMT_INDEX16, D3DPOOL_SYSTEMMEM, &p_stIndexBuffer) < 0)
        return 0;
    GAM_fn_vPushAllocMode(GLI_C_lAllocModeLevel);
    p_stData = (GLI_tdstDX8ElementData *)HMU_fn_p_vMalloc(
        sizeof(GLI_tdstDX8ElementData) + p_stSrcData->ulNbVertices * (ubiU32)(p_stSrcElement->xNbUVSets + 1) * 2,
        GLI_C_ucDX8ElementDataChannel);
    GAM_fn_vPopAllocMode();
    if (p_stData == NULL) {
        IDirect3DIndexBuffer8_Release(p_stIndexBuffer);
        return 0;
    }
    p_stData->ulMaterialLastModified = p_stSrcData->ulMaterialLastModified;
    p_stData->p_stVertexBuffer = p_stVertexBuffer;
    p_stData->p_vSharedData = p_stSrcData->p_vSharedData;
    p_stData->p_stIndexBuffer = p_stIndexBuffer;
    p_stData->ulVertexStride = p_stSrcData->ulVertexStride;
    p_stData->ulVertexFormat = p_stSrcData->ulVertexFormat;
    p_stData->ulUnknown3c = p_stSrcData->ulUnknown3c;
    p_stData->ulFirstVertex = *p_ulOffset;
    p_stData->ulFirstSharedVertex = p_stSrcData->ulFirstVertex;
    p_stData->ulNbVertices = p_stSrcData->ulNbVertices;
    p_stData->ulLightMapUVSet = p_stSrcData->ulLightMapUVSet;
    p_stData->a5_p_stExtraBuffers[0] = NULL;
    p_stData->a5_p_stExtraBuffers[1] = NULL;
    p_stData->a5_p_stExtraBuffers[2] = NULL;
    p_stData->a5_p_stExtraBuffers[3] = NULL;
    p_stData->a5_p_stExtraBuffers[4] = NULL;
    GLI_M_vCopyBySize(p_stData->a_xVertexIndices, p_stSrcData->a_xVertexIndices,
                      (ubiS32)(p_stSrcData->ulNbVertices * (ubiU32)(p_stSrcElement->xNbUVSets + 1) * 2));
    if (IDirect3DIndexBuffer8_Lock(p_stIndexBuffer, 0, 0, &p_ucIndices, D3DLOCK_DISCARD) < 0)
        return GLI_fn_bCancelDuplicate(p_stIndexBuffer, &p_stData);
    if (IDirect3DVertexBuffer8_Lock(p_stSrcData->p_stVertexBuffer, 0, 0, &p_ucSrcVertices, D3DLOCK_READONLY) < 0)
        return GLI_fn_bCancelDuplicate(p_stIndexBuffer, &p_stData);
    p_ucSrcVertices += p_stSrcData->ulFirstVertex * (p_stSrcData->ulVertexStride >> 2) * 4;
    ulOffset = *p_ulOffset;
    *p_ulOffset = ulOffset + p_stSrcData->ulNbVertices;
    p_ulData += ulOffset * (p_stSrcData->ulVertexStride >> 2);
    if (IDirect3DIndexBuffer8_Lock(p_stSrcData->p_stIndexBuffer, 0, 0, &p_ucSrcIndices, D3DLOCK_READONLY) < 0)
        return GLI_fn_bCancelDuplicate(p_stIndexBuffer, &p_stData);
    GLI_M_vCopyBySize(p_ulData, p_ucSrcVertices, (ubiS32)(p_stSrcData->ulNbVertices * p_stSrcData->ulVertexStride));
    GLI_M_vCopyBySize(p_ucIndices, p_ucSrcIndices, p_stSrcElement->xNbFaces * 6);
    if (IDirect3DIndexBuffer8_Unlock(p_stIndexBuffer) < 0)
        return GLI_fn_bCancelDuplicate(p_stIndexBuffer, &p_stData);
    if (IDirect3DVertexBuffer8_Unlock(p_stSrcData->p_stVertexBuffer) < 0)
        return GLI_fn_bCancelDuplicate(p_stIndexBuffer, &p_stData);
    if (IDirect3DIndexBuffer8_Unlock(p_stSrcData->p_stIndexBuffer) < 0)
        return GLI_fn_bCancelDuplicate(p_stIndexBuffer, &p_stData);
    p_stDstElement->p_stDX8Data = p_stData;
    return 1;
}

/* ==== Choix des textures : multitexture ==================================================================
 * EN: ==== Texture selection: multitexture ==================================================================== */

#define GLI_C_ulDrawMaskNoTransparency 0x00000008u /* ulCurrentDrawMask : alpha global ignoré
                                                    * EN: ulCurrentDrawMask: global alpha ignored */
#define GLI_C_ulDrawMaskCulling 0x00000400u     /* ulCurrentDrawMask : faces arrière cachées
                                                 * EN: ulCurrentDrawMask: back faces culled */
#define GLI_C_ulDrawMaskBackSide 0x00080000u    /* ulCurrentDrawMask : sens des faces inversé (supposé)
                                                 * EN: ulCurrentDrawMask: face winding inverted (assumed) */
#define GLI_C_ulDrawMaskFlipSide 0x02000000u    /* ulDrawMask : choix du sens des faces inversé (supposé)
                                                 * EN: ulDrawMask: choice of the face winding inverted (assumed) */
#define GLI_C_xOpaqueAlpha 0.98f                /* alpha global en dessous duquel le rendu est transparent
                                                 * EN: global alpha below which rendering is transparent */
#define GLI_C_ucTexOpTrans 3                    /* opérateurs qui imposent le rendu transparent
                                                 * EN: operators that force transparent rendering */
#define GLI_C_ucTexOpAdd 5
#define D3DRS_FOGENABLE_ON 1
#define GLI_C_ulMultiTextureTrans 3             /* modes de GLI_DRV_vDoMultiTextureSelection1 (noms supposés)
                                                 * EN: modes of GLI_DRV_vDoMultiTextureSelection1 (assumed names) */
#define GLI_C_ulMultiTextureMul 4
#define GLI_C_ulMultiTextureAdd 5
#define GLI_C_ulMultiTextureLM 6
#define GLI_C_ulMultiTextureOverlight 7

void GLI_DX8_vUseCurrentLightSet(void);
void GLI_DRV_vDoCopyTrans0(void);
void GLI_DRV_vDoCopyAdd0(void);
void GLI_DRV_vDoCopyMul0(void);
void GLI_DRV_vDoCopyLM0(void);
void GLI_DRV_vDoCopyOverlight(void);

/* Rendu transparent : texture à alpha si elle n'a pas de couleur de transparence
 * EN: Transparent rendering: texture with alpha if it has no transparency color */
static void GLI_fn_vSetTransparentRendering(ubiU8 bTextured)
{
    GLI_BIG_GLOBALS->ulRenderFlags |= GLI_C_ulRenderFlagTransparent;
    if (!bTextured)
        return;
    if (GLI_g_p_stCurrentMultiMaterial->pst_Texture->lTextureCaps & TEX_C_ulCapsChromakey)
        return;
    GLI_BIG_GLOBALS->bTextureWithAlpha = 1;
}

/* Brouillard du rendu opaque : paramètres transmis, état de rendu mémorisé. Sic : l'original teste « appliqués !=
 * demandés || demandés != NULL », toujours vrai ici : les paramètres sont retransmis à chaque fois (corrigé en vague
 * 8 : le C testait « == NULL » et sautait l'envoi quand ils n'avaient pas changé).
 * EN: Fog of opaque rendering: parameters sent, cached render state. Sic: the original tests "applied !=
 * requested || requested != NULL", always true here: the parameters are resent every time (fixed in wave
 * 8: the C tested "== NULL" and skipped the send when they had not changed). */
static void GLI_fn_vApplyFogForOpaque(void)
{
    tdstFogParams *p_stFog;

    if (GLI_BIG_GLOBALS->bFogIsOn == 0) {
        if (GLI_DX8_g_stRenderStates.ulFogEnable != 0) {
            IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_FOGENABLE, 0);
            GLI_DX8_g_stRenderStates.ulFogEnable = 0;
        }
        return;
    }
    p_stFog = GLI_BIG_GLOBALS->p_stFogParams;
    if (p_stFog == NULL)
        return;
    if (GLI_BIG_GLOBALS->p_stAppliedFogParams != p_stFog || p_stFog != NULL) {
        GLI_vSetFogParams(p_stFog);
        GLI_BIG_GLOBALS->p_stAppliedFogParams = GLI_BIG_GLOBALS->p_stFogParams;
    }
    if (GLI_DX8_g_stRenderStates.ulFogEnable != D3DRS_FOGENABLE_ON) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_FOGENABLE, D3DRS_FOGENABLE_ON);
        GLI_DX8_g_stRenderStates.ulFogEnable = D3DRS_FOGENABLE_ON;
    }
}

/* Mode de culling mémorisé (rangé en flottant) | EN: Cached culling mode (stored as float) */
static void GLI_fn_vSetCullMode(ubiU32 ulCull)
{
    if ((float)ulCull != GLI_DX8_g_stRenderStates.xCullMode) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_CULLMODE, ulCull);
        GLI_DX8_g_stRenderStates.xCullMode = (float)ulCull;
    }
}

/* Faces cachées d'après le masque de dessin, sens inversé pour une caméra miroir
 * EN: Faces culled according to the draw mask, winding inverted for a mirror camera */
static void GLI_fn_vApplyCulling(void)
{
    GLI_tdstCamera *p_stCam = GLI_BIG_GLOBALS->p_stCurrentCamera;
    ubiU32 ulMask = GLI_BIG_GLOBALS->ulCurrentDrawMask;
    ubiS32 bBack;

    if (!(ulMask & GLI_C_ulDrawMaskCulling)) {
        GLI_fn_vSetCullMode(D3DCULL_NONE);
        return;
    }
    if (GLI_BIG_GLOBALS->ulDrawMask & GLI_C_ulDrawMaskFlipSide)
        bBack = (ulMask & GLI_C_ulDrawMaskBackSide) != 0;
    else
        bBack = (ulMask & GLI_C_ulDrawMaskBackSide) == 0;
    if (p_stCam == NULL || p_stCam->bCameraIsMirrored == 0)
        GLI_fn_vSetCullMode(bBack ? D3DCULL_CW : D3DCULL_CCW);
    else
        GLI_fn_vSetCullMode(bBack ? D3DCULL_CCW : D3DCULL_CW);
}

/* 0xf1a20 : états de rendu d'un élément multitexture : rendu transparent (opérateur, alpha global, transparence des
 * sommets) ou opaque (lumières, brouillard, faces cachées), puis copie des étages selon le mode
 * EN: render states of a multitexture element: transparent rendering (operator, global alpha, vertex
 * transparency) or opaque (lights, fog, culled faces), then stage copy according to the mode */
void GLI_DRV_vDoMultiTextureSelection1(ubiU32 ulMode)
{
    GEO_tdstGeometricObject *p_stObj;
    GLI_tdstTexture *p_stTexture;
    ubiU8 bTextured = 0;

    GLI_g_p_stCurrentMultiMaterial = GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->a_stMultiMaterial;
    GLI_BIG_GLOBALS->bLightMapSent = 0;
    p_stTexture = GLI_g_p_stCurrentMultiMaterial->pst_Texture;
    if (p_stTexture != NULL && p_stTexture->bIsAvailable != 0)
        bTextured = 1;
    GLI_BIG_GLOBALS->bTextureWithAlpha = 0;
    if (GLI_BIG_GLOBALS->lDrawMirrorMode != 0)
        GLI_BIG_GLOBALS->lDrawMirrorMode = GLI_C_lDrawMirrorOn;
    if (bTextured) {
        ubiU8 ucOp = GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->a_stMultiMaterial[0].c_Operator;

        if (ucOp == GLI_C_ucTexOpTrans || ucOp <= GLI_C_ucTexOpSelect || ucOp == GLI_C_ucTexOpAdd) {
            GLI_fn_vSetTransparentRendering(bTextured);
            return;
        }
    }
    if (!(GLI_BIG_GLOBALS->ulCurrentDrawMask & GLI_C_ulDrawMaskNoTransparency)
        && GLI_BIG_GLOBALS->xGlobalAlpha < GLI_C_xOpaqueAlpha) {
        GLI_fn_vSetTransparentRendering(bTextured);
        return;
    }
    /* transparence par sommet (premier élément de l'objet en triangles)
     * EN: per-vertex transparency (first triangles element of the object) */
    p_stObj = GLI_BIG_GLOBALS->p_stCurrentObject;
    if (p_stObj != NULL && p_stObj->d_dfVertexTransparency != NULL && p_stObj->bVT_Used_As_Sinus_Percent == 0
        && ((void **)p_stObj->d_dfVertexTransparency)[GLI_g_p_stCurrentMultiMaterial->ulVTSource] != NULL
        && p_stObj->d_xListOfElementsTypes[0] == GEO_C_xElementIndexedTriangles) {
        GLI_fn_vSetTransparentRendering(bTextured);
        return;
    }
    GLI_DX8_vUseCurrentLightSet();
    GLI_BIG_GLOBALS->ulRenderFlags &= ~GLI_C_ulRenderFlagTransparent;
    GLI_fn_vApplyFogForOpaque();
    GLI_fn_vApplyCulling();
    switch (ulMode) {
    case GLI_C_ulMultiTextureTrans: GLI_DRV_vDoCopyTrans0(); break;
    case GLI_C_ulMultiTextureMul: GLI_DRV_vDoCopyMul0(); break;
    case GLI_C_ulMultiTextureAdd: GLI_DRV_vDoCopyAdd0(); break;
    case GLI_C_ulMultiTextureLM: GLI_DRV_vDoCopyLM0(); break;
    case GLI_C_ulMultiTextureOverlight: GLI_DRV_vDoCopyOverlight(); break;
    default: break;
    }
}

/* ==== Copie d'étages : surbrillance ======================================================================
 * EN: ==== Stage copy: highlight ============================================================================== */

#define D3DTSS_TCI_CAMERASPACENORMAL 0x10000u
#define D3DTTFF_COUNT2 2
#define D3DTS_TEXTURE0 16
#define D3DTADDRESS_WRAP 1
#define D3DTADDRESS_CLAMP 3
#define GLI_C_ulTexPropTileU 0x00000001u        /* ulTextureProperties : répétition en U, en V
                                                 * EN: ulTextureProperties: repeat in U, in V */
#define GLI_C_ulTexPropTileV 0x00000002u
#define GLI_C_ucUVSourceMaxIndex 4              /* c_UVSource : 0..3 jeu de coordonnées, 4 environnement
                                                 * EN: c_UVSource: 0..3 coordinate set, 4 environment */
#define GLI_C_xEnvMapScale 0.5f

extern GLI_tdstD3DMatrix GLI_DX8_g_stTextureMatrix;

/* État mémorisé de l'étage ulStage, rangé en entier | EN: Cached state of stage ulStage, stored as integer */
static void GLI_fn_vSetStage(ubiU32 ulStage, ubiU32 *p_ulCached, ubiU32 eType, ubiU32 ulValue)
{
    if (*p_ulCached != ulValue) {
        IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, ulStage, eType, ulValue);
        *p_ulCached = ulValue;
    }
}

/* État mémorisé de l'étage ulStage, rangé en flottant | EN: Cached state of stage ulStage, stored as float */
static void GLI_fn_vSetStageFloat(ubiU32 ulStage, float *p_xCached, ubiU32 eType, ubiU32 ulValue)
{
    if ((float)ulValue != *p_xCached) {
        IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, ulStage, eType, ulValue);
        *p_xCached = (float)ulValue;
    }
}

/* Répétition de la texture de l'étage du matériau courant (GLI_g_p_stCurrentMultiMaterial) sur l'étage ulStage
 * EN: Repeat of the stage texture of the current material (GLI_g_p_stCurrentMultiMaterial) on stage ulStage */
static void GLI_fn_vSetStageAddressing(ubiU32 ulStage)
{
    GLI_tdstDX8StageState *p_stStage = &GLI_DX8_g_stTextureStages.a_stStages[ulStage];
    ubiU32 ulTiling = GLI_g_p_stCurrentMultiMaterial->ulTextureProperties
                      & (GLI_C_ulTexPropTileU | GLI_C_ulTexPropTileV);

    GLI_fn_vSetStage(ulStage, &p_stStage->ulAddressU, D3DTSS_ADDRESSU,
                     (ulTiling & GLI_C_ulTexPropTileU) ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP);
    GLI_fn_vSetStage(ulStage, &p_stStage->ulAddressV, D3DTSS_ADDRESSV,
                     (ulTiling & GLI_C_ulTexPropTileV) ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP);
}

/* Opérateurs et arguments de couleur et d'alpha de l'étage ulStage
 * EN: Color and alpha operators and arguments of stage ulStage */
static void GLI_fn_vSetStageOps(ubiU32 ulStage, ubiU32 ulColorOp, ubiU32 ulColorArg1, ubiU32 ulColorArg2,
                                ubiU32 ulAlphaOp, ubiU32 ulAlphaArg1, ubiU32 ulAlphaArg2)
{
    GLI_tdstDX8StageState *p_stStage = &GLI_DX8_g_stTextureStages.a_stStages[ulStage];

    GLI_fn_vSetStage(ulStage, &p_stStage->ulColorOp, D3DTSS_COLOROP, ulColorOp);
    GLI_fn_vSetStage(ulStage, &p_stStage->ulColorArg1, D3DTSS_COLORARG1, ulColorArg1);
    GLI_fn_vSetStage(ulStage, &p_stStage->ulColorArg2, D3DTSS_COLORARG2, ulColorArg2);
    GLI_fn_vSetStage(ulStage, &p_stStage->ulAlphaOp, D3DTSS_ALPHAOP, ulAlphaOp);
    GLI_fn_vSetStage(ulStage, &p_stStage->ulAlphaArg1, D3DTSS_ALPHAARG1, ulAlphaArg1);
    GLI_fn_vSetStage(ulStage, &p_stStage->ulAlphaArg2, D3DTSS_ALPHAARG2, ulAlphaArg2);
}

/* Texture de l'étage ulStage : celle de l'étage du matériau courant, et sa matrice de texture (environnement : de
 * la normale vers [0, 1] ; sinon défilement, rotation et échelle de l'étage)
 * EN: Texture of stage ulStage: that of the current material's stage, and its texture matrix (environment: from
 * the normal to [0, 1]; otherwise scrolling, rotation and scale of the stage) */
static void GLI_fn_vSetStageTextureAndMatrix(ubiU32 ulStage)
{
    GLI_tdstDX8StageState *p_stStage = &GLI_DX8_g_stTextureStages.a_stStages[ulStage];
    GLI_tdstMultiTextureMaterial *p_stMM;
    GLI_tdstD3DMatrix *p_stM = &GLI_DX8_g_stTextureMatrix;
    ubiU8 ucSource;

    if (p_stStage->p_stTexture != GLI_g_p_stCurrentMultiMaterial->pst_Texture->p_stSpecParam) {
        IDirect3DDevice8_SetTexture(GLI_DX8_g_p_stDevice, ulStage,
                                    GLI_g_p_stCurrentMultiMaterial->pst_Texture->p_stSpecParam);
        p_stStage->p_stTexture = GLI_g_p_stCurrentMultiMaterial->pst_Texture->p_stSpecParam;
    }
    p_stMM = GLI_g_p_stCurrentMultiMaterial;
    ucSource = p_stMM->c_UVSource;
    if (ucSource < GLI_C_ucUVSourceMaxIndex) {
        if ((float)ucSource != p_stStage->xTexCoordIndex) {
            IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, ulStage, D3DTSS_TEXCOORDINDEX, ucSource);
            p_stStage->xTexCoordIndex = (float)p_stMM->c_UVSource;
        }
    } else if (ucSource == GLI_C_ucUVSourceEnvironment) {
        GLI_fn_vSetStageFloat(ulStage, &p_stStage->xTexCoordIndex, D3DTSS_TEXCOORDINDEX,
                              D3DTSS_TCI_CAMERASPACENORMAL);
    }
    if (p_stMM->c_UVSource == GLI_C_ucUVSourceEnvironment) {
        p_stM->m[0][0] = GLI_C_xEnvMapScale;
        p_stM->m[1][0] = 0.0f;
        p_stM->m[0][1] = 0.0f;
        p_stM->m[1][1] = GLI_C_xEnvMapScale;
        p_stM->m[2][0] = 0.0f;
        p_stM->m[2][1] = 0.0f;
        p_stM->m[3][0] = GLI_C_xEnvMapScale;
        p_stM->m[3][1] = GLI_C_xEnvMapScale;
    } else {
        float xCos = p_stMM->xCurrentCosAngle, xScaleU = p_stMM->xScaleU, xSin, xScaleV;

        p_stM->m[0][0] = xCos * xScaleU;
        xSin = p_stMM->xCurrentSinAngle;
        p_stM->m[1][0] = xSin * xScaleU;
        xScaleV = p_stMM->xScaleV;
        p_stM->m[0][1] = -xSin * xScaleV;
        p_stM->m[1][1] = xCos * xScaleV;
        p_stM->m[2][0] = p_stMM->xCurrentPosU;
        p_stM->m[2][1] = p_stMM->xCurrentPosV;
    }
    GLI_fn_vSetStageFloat(ulStage, &p_stStage->xTextureTransformFlags, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
    IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_TEXTURE0 + ulStage, p_stM);
}

/* 0xf1f00 : étage 0 de la surbrillance : sans test alpha ni mélange, profondeur écrite, répétition de la texture,
 * texture × couleur × 2 (alpha de la texture), coordonnées et matrice de texture
 * EN: highlight stage 0: without alpha test or blending, depth written, texture repeat,
 * texture × color × 2 (texture alpha), texture coordinates and matrix */
void GLI_DRV_vDoCopyOverlight(void)
{
    if (GLI_DX8_g_stRenderStates.ulAlphaTestEnable != 0) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ALPHATESTENABLE, 0);
        GLI_DX8_g_stRenderStates.ulAlphaTestEnable = 0;
    }
    if (GLI_DX8_g_stRenderStates.ulAlphaBlendEnable != 0) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ALPHABLENDENABLE, 0);
        GLI_DX8_g_stRenderStates.ulAlphaBlendEnable = 0;
    }
    if (GLI_DX8_g_stRenderStates.ulZWriteEnable != 1) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ZWRITEENABLE, 1);
        GLI_DX8_g_stRenderStates.ulZWriteEnable = 1;
    }
    GLI_fn_vSetStageAddressing(0);
    GLI_fn_vSetStageOps(0, D3DTOP_MODULATE2X, D3DTA_TEXTURE, D3DTA_DIFFUSE, D3DTOP_SELECTARG1, D3DTA_TEXTURE,
                        D3DTA_DIFFUSE);
    GLI_fn_vSetStageTextureAndMatrix(0);
}

/* ==== Copie d'étages : deux textures =====================================================================
 * EN: ==== Stage copy: two textures =========================================================================== */

#define D3DTOP_MODULATE 4
#define D3DTOP_ADD 7
#define D3DTOP_BLENDCURRENTALPHA 16
#define D3DTA_CURRENT 1

/* Étages 0 et 1 du matériau multitexture courant (GLI_g_p_stCurrentMultiMaterial avance au second étage) : sans
 * mélange ni test alpha (désactivé s'il valait 1), profondeur écrite ; opérateurs donnés pour chaque étage
 * EN: Stages 0 and 1 of the current multitexture material (GLI_g_p_stCurrentMultiMaterial advances to the second
 * stage): without blending or alpha test (disabled if it was 1), depth written; operators given for each stage */
static void GLI_fn_vDoCopy2Stages(const ubiU32 *a6_ulStage0, const ubiU32 *a6_ulStage1)
{
    if (GLI_DX8_g_stRenderStates.ulAlphaTestEnable == 1) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ALPHATESTENABLE, 0);
        GLI_DX8_g_stRenderStates.ulAlphaTestEnable = 0;
    }
    if (GLI_DX8_g_stRenderStates.ulAlphaBlendEnable != 0) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ALPHABLENDENABLE, 0);
        GLI_DX8_g_stRenderStates.ulAlphaBlendEnable = 0;
    }
    if (GLI_DX8_g_stRenderStates.ulZWriteEnable != 1) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ZWRITEENABLE, 1);
        GLI_DX8_g_stRenderStates.ulZWriteEnable = 1;
    }
    GLI_fn_vSetStageAddressing(0);
    GLI_fn_vSetStageOps(0, a6_ulStage0[0], a6_ulStage0[1], a6_ulStage0[2], a6_ulStage0[3], a6_ulStage0[4],
                        a6_ulStage0[5]);
    GLI_fn_vSetStageTextureAndMatrix(0);
    GLI_g_p_stCurrentMultiMaterial++;
    GLI_fn_vSetStageAddressing(1);
    GLI_fn_vSetStageOps(1, a6_ulStage1[0], a6_ulStage1[1], a6_ulStage1[2], a6_ulStage1[3], a6_ulStage1[4],
                        a6_ulStage1[5]);
    GLI_fn_vSetStageTextureAndMatrix(1);
}

/* 0xf48f0 : deux textures, la seconde mélangée par son alpha à la première
 * EN: two textures, the second blended by its alpha onto the first */
void GLI_DRV_vDoCopyTrans0(void)
{
    static const ubiU32 a6_ulStage0[6] = { D3DTOP_SELECTARG1, D3DTA_TEXTURE, D3DTA_DIFFUSE,
                                           D3DTOP_MODULATE, D3DTA_TEXTURE, D3DTA_DIFFUSE };
    static const ubiU32 a6_ulStage1[6] = { D3DTOP_BLENDCURRENTALPHA, D3DTA_TEXTURE, D3DTA_CURRENT,
                                           D3DTOP_BLENDCURRENTALPHA, D3DTA_TEXTURE, D3DTA_CURRENT };

    GLI_fn_vDoCopy2Stages(a6_ulStage0, a6_ulStage1);
}

/* 0xf3d80 : deux textures ajoutées (première × couleur des sommets) | EN: two textures added (first × vertex color) */
void GLI_DRV_vDoCopyAdd0(void)
{
    static const ubiU32 a6_ulStage0[6] = { D3DTOP_MODULATE, D3DTA_TEXTURE, D3DTA_DIFFUSE,
                                           D3DTOP_MODULATE, D3DTA_TEXTURE, D3DTA_DIFFUSE };
    static const ubiU32 a6_ulStage1[6] = { D3DTOP_ADD, D3DTA_CURRENT, D3DTA_TEXTURE,
                                           D3DTOP_MODULATE, D3DTA_CURRENT, D3DTA_TEXTURE };

    GLI_fn_vDoCopy2Stages(a6_ulStage0, a6_ulStage1);
}

/* 0xf3210 : deux textures multipliées | EN: two textures multiplied */
void GLI_DRV_vDoCopyMul0(void)
{
    static const ubiU32 a6_ulStage0[6] = { D3DTOP_SELECTARG1, D3DTA_TEXTURE, D3DTA_DIFFUSE,
                                           D3DTOP_SELECTARG1, D3DTA_TEXTURE, D3DTA_DIFFUSE };
    static const ubiU32 a6_ulStage1[6] = { D3DTOP_MODULATE, D3DTA_CURRENT, D3DTA_TEXTURE,
                                           D3DTOP_MODULATE, D3DTA_CURRENT, D3DTA_TEXTURE };

    GLI_fn_vDoCopy2Stages(a6_ulStage0, a6_ulStage1);
}

/* ==== Copie du tampon avant ==============================================================================
 * EN: ==== Front buffer copy ================================================================================== */

#define GLI_C_lDX8ErrorStringSize 512

/* D3DDISPLAYMODE */
typedef struct GLI_tdstDX8DisplayMode {
    ubiU32 ulWidth;
    ubiU32 ulHeight;
    ubiU32 ulRefreshRate;
    ubiU32 eFormat;
} GLI_tdstDX8DisplayMode;

extern IDirect3D8 *GLI_DX8_g_p_stD3D;
extern char GLI_DX8_g_szErrorString[];
extern void *GLI_DX8_g_hWnd;

/* Copie ulNb pixels 32 bits en 24 bits (les trois premiers octets de chaque pixel) ; rend la destination suivante
 * EN: Copy ulNb 32-bit pixels as 24 bits (the first three bytes of each pixel); returns the next destination */
static ubiU8 *GLI_fn_p_ucCopyPixelsTo24Bits(ubiU8 *p_ucDst, const ubiU8 *p_ucSrc, ubiU32 ulNb)
{
    ubiU32 i;

    for (i = 0; i < ulNb; i++) {
        p_ucDst[0] = p_ucSrc[0];
        p_ucDst[1] = p_ucSrc[1];
        p_ucDst[2] = p_ucSrc[2];
        p_ucSrc += 4;
        p_ucDst += 3;
    }
    return p_ucDst;
}

/* 0xff7f0 : copie du tampon avant (ulWidth × ulHeight, 24 bits) dans p_ucBuffer : en plein écran, tout le tampon ;
 * en fenêtre, le rectangle de la fenêtre dans un tampon de la taille de l'écran. Faux si la copie ne peut se faire
 * (la surface n'est alors pas toujours libérée, comme l'original).
 * EN: copy of the front buffer (ulWidth × ulHeight, 24 bits) into p_ucBuffer: in full screen, the whole buffer;
 * windowed, the window rectangle in a buffer of the screen size. False if the copy cannot be done
 * (the surface is then not always freed, like the original). */
ubiU8 GLI_DRV_bGetFrontBufferIn24BppFormat(ubiU32 ulWidth, ubiU32 ulHeight, ubiU8 *p_ucBuffer)
{
    IDirect3DSurface8 *p_stSurface;
    DX8_tdstLockedRect stLocked;
    ubiS32 a4_lRect[4];
    DX8_HRESULT hResult;

    if (p_ucBuffer == NULL)
        return 0;
    if (GLI_g_stDisplayModeConfig.bFullScreen) {
        hResult = IDirect3DDevice8_CreateImageSurface(GLI_DX8_g_p_stDevice, ulWidth, ulHeight, D3DFMT_A8R8G8B8,
                                                      &p_stSurface);
        if (hResult < 0)
            D3DXGetErrorStringA(hResult, GLI_DX8_g_szErrorString, GLI_C_lDX8ErrorStringSize);
    } else {
        GLI_tdstDX8DisplayMode stMode;

        if (GLI_DX8_g_p_stD3D->lpVtbl->GetAdapterDisplayMode(GLI_DX8_g_p_stD3D, 0, &stMode) < 0)
            return 0;
        hResult = IDirect3DDevice8_CreateImageSurface(GLI_DX8_g_p_stDevice, stMode.ulWidth, stMode.ulHeight,
                                                      D3DFMT_A8R8G8B8, &p_stSurface);
        if (hResult < 0)
            D3DXGetErrorStringA(hResult, GLI_DX8_g_szErrorString, GLI_C_lDX8ErrorStringSize);
    }
    if (hResult != 0)
        return 0;
    if (GLI_DX8_g_p_stDevice->lpVtbl->GetFrontBuffer(GLI_DX8_g_p_stDevice, p_stSurface) != 0)
        return 0;
    if (GLI_g_stDisplayModeConfig.bFullScreen) {
        if (IDirect3DSurface8_LockRect(p_stSurface, &stLocked, NULL, D3DLOCK_READONLY) == 0) {
            GLI_fn_p_ucCopyPixelsTo24Bits(p_ucBuffer, (const ubiU8 *)stLocked.p_vBits, ulWidth * ulHeight);
            IDirect3DSurface8_UnlockRect(p_stSurface);
        }
    } else {
        GetWindowRect(GLI_DX8_g_hWnd, a4_lRect);
        if (IDirect3DSurface8_LockRect(p_stSurface, &stLocked, a4_lRect, D3DLOCK_READONLY) == 0) {
            const ubiU8 *p_ucRow = (const ubiU8 *)stLocked.p_vBits;
            ubiU32 ulRow;

            for (ulRow = 0; ulRow < ulHeight; ulRow++) {
                p_ucBuffer = GLI_fn_p_ucCopyPixelsTo24Bits(p_ucBuffer, p_ucRow, ulWidth);
                p_ucRow += stLocked.lPitch;
            }
            IDirect3DSurface8_UnlockRect(p_stSurface);
        }
    }
    IDirect3DSurface8_Release(p_stSurface);
    return 1;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
GLI_tdstD3DMatrix GLI_DX8_g_stTextureMatrix = {{{0x1.0000000000000p+0f}, {0, 0x1.0000000000000p+0f}, {0, 0, 0x1.0000000000000p+0f}, {0, 0, 0, 0x1.0000000000000p+0f}}};   /* données+0x100a8 */
MTH3D_tdstVector GLI_g_a_stSavedLightAxisZ[50];   /* données+0x19a6a0 */
GEO_tdstColor GLI_g_a_stSavedLightColor[50];   /* données+0x19aa88 */
ubiU32 GLI_g_a_ulSavedLightPainting[50];   /* données+0x19a8f8 */
ubiU32 GLI_g_a_ulSavedLightType[50];   /* données+0x19a9c0 */
ubiS32 GLI_g_bElementsAsModifiers;   /* données+0x271c30 */
ubiS32 GLI_g_bFirstGliInit = 1;   /* données+0x43d0 */
GLI_tdstMultiTextureMaterial *GLI_g_p_stCurrentMultiMaterial;   /* données+0x18adc0 */
GLI_tdstTexture *GLI_g_p_stLightMapTexture;   /* données+0x1dc80 */
ubiU32 GLI_g_ulNbModifiers;   /* données+0x4498 */
#endif /* R3_NATIVE */

#ifdef R3_NATIVE
/* Objet de chaque élément « sprites » (voir gli.h) : table à adressage ouvert, clé = adresse de l'élément ; les
 * éléments durent le temps du niveau (une adresse réutilisée reprend la case)
 * EN: Object of each "sprites" element (see gli.h): open-addressing table, key = element address; the
 * elements last as long as the level (a reused address takes back the slot) */
#define GLI_C_lNbSpriteElementSlots 4096
static struct {
    GLI_tdstElementSpriteView *p_stElement;
    GEO_tdstGeometricObject *p_stObj;
} GLI_g_a_stSpriteElementObjects[GLI_C_lNbSpriteElementSlots];

static ubiU32 GLI_fn_ulSpriteElementSlot(GLI_tdstElementSpriteView *p_stElement)
{
    ubiU32 ulSlot = (ubiU32)(((R3_uintptr_t)p_stElement >> 3) * 2654435761u) % GLI_C_lNbSpriteElementSlots;
    ubiU32 i;
    for (i = 0; i < GLI_C_lNbSpriteElementSlots; i++, ulSlot = (ulSlot + 1) % GLI_C_lNbSpriteElementSlots)
        if (GLI_g_a_stSpriteElementObjects[ulSlot].p_stElement == p_stElement ||
            GLI_g_a_stSpriteElementObjects[ulSlot].p_stElement == NULL)
            return ulSlot;
    return ulSlot;                              /* table pleine : la case de départ est reprise
                                                 * EN: table full: the starting slot is taken back */
}

void GLI_fn_vSetSpriteElementObject(GLI_tdstElementSpriteView *p_stElement, GEO_tdstGeometricObject *p_stObj)
{
    ubiU32 ulSlot = GLI_fn_ulSpriteElementSlot(p_stElement);
    GLI_g_a_stSpriteElementObjects[ulSlot].p_stElement = p_stElement;
    GLI_g_a_stSpriteElementObjects[ulSlot].p_stObj = p_stObj;
}

GEO_tdstGeometricObject *GLI_fn_pGetSpriteElementObject(GLI_tdstElementSpriteView *p_stElement)
{
    ubiU32 ulSlot = GLI_fn_ulSpriteElementSlot(p_stElement);
    return GLI_g_a_stSpriteElementObjects[ulSlot].p_stElement == p_stElement ? GLI_g_a_stSpriteElementObjects[ulSlot].p_stObj
                                                                             : NULL;
}
#endif /* R3_NATIVE */
