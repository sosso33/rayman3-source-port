/*
 * wat.c — module WAT : paramètres et capacités de l'effet d'eau.
 * Globales : src/wat/globals.tsv.
 * Vague 4 : WAT_bIsWaterMaterial, WAT_vClose (interfaces Direct3D : src/gli/gli_dx8.h).
 *
 * EN: wat.c — WAT module: parameters and capabilities of the water effect.
 * Globals: src/wat/globals.tsv.
 * Wave 4: WAT_bIsWaterMaterial, WAT_vClose (Direct3D interfaces: src/gli/gli_dx8.h).
 */
#include "wat.h"
#include "../gli/gli.h"
#include "../gli/gli_dx8.h"
#include "../platform/r3_port.h"

extern ubiS32 WAT_g_bRandomImpulseGeneration;
extern ubiU32 WAT_g_ulRandomImpulsePeriod;    /* supposé | EN: assumed */
extern ubiS32 WAT_g_bCapsTested;
extern ubiU32 WAT_g_bCapsOk;
extern ubiU32 WAT_g_ulTextureSize;
extern ubiU32 WAT_g_ulTextureHalfSizeMinus1;

/* 0x121390 */
void WAT_vSetRandomImpulseGeneration(ubiS32 bActive, ubiU32 ulPeriod)
{
    WAT_g_bRandomImpulseGeneration = bActive;
    WAT_g_ulRandomImpulsePeriod = ulPeriod;
}

/* 0x121f60 : capacités du périphérique (testées une seule fois) : ADDSIGNED et SUBTRACT sont nécessaires
 * EN: device capabilities (tested only once): ADDSIGNED and SUBTRACT are necessary */
ACP_tdxBool WAT_bTestCaps(void *p_vCaps)
{
    const ubiU32 ulNeeded = WAT_C_ulTexOpCapsAddSigned | WAT_C_ulTexOpCapsSubtract;

    if (WAT_g_bCapsTested == 0 && p_vCaps != NULL) {
        ubiU32 ulTexOpCaps = ((WAT_tdstD3DCaps8_ *)p_vCaps)->ulTextureOpCaps;

        WAT_g_bCapsTested = 1;
        WAT_g_bCapsOk = (ulTexOpCaps & ulNeeded) == ulNeeded;
    }
    return (ACP_tdxBool)WAT_g_bCapsOk;
}

/* 0x121fd0 */
void WAT_vSetTextureSize(ubiU32 ulSize)
{
    WAT_g_ulTextureSize = ulSize;
    WAT_g_ulTextureHalfSizeMinus1 = (ulSize >> 1) - 1;
}

/* ==== Vague 4 (lot affichage) ============================================================================
 * EN: ==== Wave 4 (affichage batch) ============================================================================= */

#define WAT_C_lNbTextureStages 4                /* étages de texture d'un matériau examinés
                                                 * EN: texture stages of a material examined */

extern ubiU32 WAT_g_ulWaterTextureStage;
extern IDirect3DTexture8 *WAT_g_a2_p_stWaveTextures[2];
extern IDirect3DVertexBuffer8 *WAT_g_p_stVertexBuffer;
extern ubiU8 *WAT_g_p_stPalette0;
extern ubiU8 *WAT_g_p_stPalette1;
extern ubiU32 WAT_g_bInitDone;
extern ubiU32 WAT_g_bVertexBufferReady;

/* 0x1201f0 : un étage de texture du matériau porte-t-il « watereffect » ? Mémorise le dernier étage trouvé.
 * EN: does a texture stage of the material carry "watereffect"? Remembers the last stage found. */
ACP_tdxBool WAT_bIsWaterMaterial(GEO_tdstElementIndexedTriangles *p_stElement)
{
    GLI_tdstMaterial *p_stMaterial = (GLI_tdstMaterial *)p_stElement->hMaterial;
    ACP_tdxBool bFound = 0;
    ubiU32 ulStage;

    for (ulStage = 0; ulStage < WAT_C_lNbTextureStages; ulStage++) {
        GLI_tdstTexture *p_stTexture = p_stMaterial->a_stMultiMaterial[ulStage].pst_Texture;

        if (p_stTexture == NULL || p_stTexture->a128_cFileName[0] == 0)
            continue;
        if (strstr(p_stTexture->a128_cFileName, "watereffect") != NULL) {
            bFound = 1;
            WAT_g_ulWaterTextureStage = ulStage;
        }
    }
    return bFound;
}

/* 0x1219e0 : libère les textures et les tampons de l'effet d'eau
 * EN: frees the textures and buffers of the water effect */
void WAT_vClose(void)
{
    if (WAT_g_a2_p_stWaveTextures[0] != NULL) {
        IDirect3DTexture8_Release(WAT_g_a2_p_stWaveTextures[0]);
        WAT_g_a2_p_stWaveTextures[0] = NULL;
    }
    if (WAT_g_a2_p_stWaveTextures[1] != NULL) {
        IDirect3DTexture8_Release(WAT_g_a2_p_stWaveTextures[1]);
        WAT_g_a2_p_stWaveTextures[1] = NULL;
    }
    if (WAT_g_p_stPalette1 != NULL) {
        HMU_fn_vFree((void **)&WAT_g_p_stPalette1, 1);
        WAT_g_p_stPalette1 = NULL;
    }
    if (WAT_g_p_stPalette0 != NULL) {
        HMU_fn_vFree((void **)&WAT_g_p_stPalette0, 1);
        WAT_g_p_stPalette0 = NULL;
    }
    if (WAT_g_p_stVertexBuffer != NULL) {
        IDirect3DVertexBuffer8_Release(WAT_g_p_stVertexBuffer);
        WAT_g_p_stVertexBuffer = NULL;
    }
    WAT_g_bRandomImpulseGeneration = 0;
    WAT_g_ulRandomImpulsePeriod = 0;
    WAT_g_bInitDone = 0;
    WAT_g_bVertexBufferReady = 0;
}

/* ==== Vague 7 (lot fx) ===================================================================================
 * EN: ==== Wave 7 (batch fx)
 * =================================================================================== */

#define WAT_C_ulPaletteSize 1024              /* 256 entrées PALETTEENTRY (R, G, B, drapeaux)
                                               * EN: 256 PALETTEENTRY entries (R, G, B, flags) */
#define WAT_C_ulPaletteHalf 127
#define WAT_C_ulD3DFmtP8 41                   /* D3DFMT_P8 */
#define WAT_C_ulD3DPoolDefault 0
#define WAT_C_ulD3DPoolManaged 1
#define WAT_C_xRandMax 32767.0f
#define WAT_C_xInitNoiseMin (-10.0f)          /* bruit initial des textures : -10 à 10
                                               * EN: initial noise of the textures: -10 to 10 */
#define WAT_C_xInitNoiseRange 20.0f
#define WAT_C_xImpulseMin 48.0f               /* impulsion aléatoire : 48 à 160 | EN: random impulse: 48 to 160 */
#define WAT_C_xImpulseRange 112.0f
#define WAT_C_lRowStride 512                  /* pas d'une ligne dans la propagation : fixe, quelle que soit
                                                 WAT_g_ulTextureSize
                                                 EN: stride of a line in the propagation: fixed, whatever
                                                 WAT_g_ulTextureSize is */
#define WAT_C_ulVertexColor 0x5f33727fu       /* couleur diffuse des sommets de l'eau
                                               * EN: diffuse color of the water vertices */
#define WAT_C_ulD3DUsageWriteOnlyDynamic 0x208u   /* D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC */
#define WAT_C_ulD3DUsageSoftware 0x10u        /* D3DUSAGE_SOFTWAREPROCESSING (sans T&L matériel)
                                               * EN: D3DUSAGE_SOFTWAREPROCESSING (without hardware T&L) */
#define WAT_C_xMaxReal 0x1.fffffep+127f       /* __float_max de la bibliothèque C | EN: __float_max of the C library */

/* Format des sommets (D3DFVF_…) | EN: Vertex format (D3DFVF_…) */
#define WAT_C_ulFVFPositionMask 0x00e
#define WAT_C_ulFVFXYZRHW 0x004
#define WAT_C_ulFVFXYZB1 0x006
#define WAT_C_ulFVFXYZB2 0x008
#define WAT_C_ulFVFXYZB3 0x00a
#define WAT_C_ulFVFXYZB4 0x00c
#define WAT_C_ulFVFXYZB5 0x00e
#define WAT_C_ulFVFNormal 0x010
#define WAT_C_ulFVFPSize 0x020
#define WAT_C_ulFVFDiffuse 0x040
#define WAT_C_ulFVFSpecular 0x080
#define WAT_C_ulFVFTexCountMask 0xf00
#define WAT_C_ulFVFTexCountShift 8
#define WAT_C_lNbTexCountsHandled 4           /* TEX1 à TEX4 | EN: TEX1 to TEX4 */

extern ubiU32 WAT_g_ulCurrentTexture;
extern ubiU32 WAT_g_ulCurrentHalf;
extern ubiS8 *WAT_g_a2_p_cInitBits[2];
extern ubiS8 *WAT_g_p_cSourceBits;
extern ubiS8 *WAT_g_p_cDestBits;
extern IDirect3DTexture8 *WAT_g_p_stSourceTexture;
extern IDirect3DTexture8 *WAT_g_p_stDestTexture;
extern ubiU32 WAT_g_ulPrimitiveType;
extern ubiU32 WAT_g_ulNbVertices;
extern ubiU32 WAT_g_ulPrimitiveCount;
extern IDirect3DIndexBuffer8 *WAT_g_p_stIndexBuffer;
extern ubiU32 WAT_g_ulVertexFVF;
extern WAT_tdstBounds WAT_g_stBounds;
extern IDirect3DDevice8 *GLI_DX8_g_p_stDevice;

void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);
ubiS8 GLIDX8_fnc_IsTnLHardware(void);

/* Bruit aléatoire de -10 à 10 (WAT_bInit) | EN: Random noise from -10 to 10 (WAT_bInit) */
static ubiS8 WAT_fn_cInitNoise(void)
{
    MTH_tdxReal xRand = (MTH_tdxReal)rand();

    return (ubiS8)R3_FloatToS32(WAT_C_xInitNoiseMin + WAT_C_xInitNoiseRange * xRand / WAT_C_xRandMax);
}

/* 0x121b20 : une seule fois : palettes 0 et 1, deux textures de vagues 8 bits (bruit aléatoire de -10 à 10).
 * En cas d'échec, tout est libéré (sauf à la création de la première texture) et le résultat est 0.
 * EN: only once: palettes 0 and 1, two 8-bit wave textures (random noise from -10 to 10). On failure,
 * everything is freed (except when creating the first texture) and the result is 0. */
ubiU32 WAT_bInit(void)
{
    DX8_tdstLockedRect stLock;
    ubiU32 i;

    if (WAT_g_bInitDone != 0)
        return 1;
    WAT_g_ulCurrentTexture = 0;
    WAT_g_p_stPalette1 = (ubiU8 *)HMU_fn_p_vMalloc(WAT_C_ulPaletteSize, 1);
    WAT_g_p_stPalette0 = (ubiU8 *)HMU_fn_p_vMalloc(WAT_C_ulPaletteSize, 1);
    for (i = 0; i < WAT_C_ulPaletteHalf; i++) {
        WAT_g_p_stPalette0[4 * i] = 0;
        WAT_g_p_stPalette0[4 * i + 1] = 0;
        WAT_g_p_stPalette0[4 * i + 2] = 0;
        WAT_g_p_stPalette0[4 * i + 3] = (ubiU8)(i << 1);
        WAT_g_p_stPalette1[4 * i] = (ubiU8)(i >> 1);
        WAT_g_p_stPalette1[4 * i + 1] = (ubiU8)(i >> 1);
        WAT_g_p_stPalette1[4 * i + 2] = (ubiU8)(i >> 1);
        WAT_g_p_stPalette1[4 * i + 3] = (ubiU8)(i >> 1);
    }
    for (i = WAT_C_ulPaletteHalf; i < 256; i++) {
        ubiU32 ulDown = 255 - i;

        WAT_g_p_stPalette1[4 * i] = 0;
        WAT_g_p_stPalette1[4 * i + 1] = 0;
        WAT_g_p_stPalette1[4 * i + 2] = 0;
        WAT_g_p_stPalette1[4 * i + 3] = (ubiU8)(ulDown >> 1);
        WAT_g_p_stPalette0[4 * i] = (ubiU8)(ulDown << 1);
        WAT_g_p_stPalette0[4 * i + 1] = (ubiU8)(ulDown << 1);
        WAT_g_p_stPalette0[4 * i + 2] = (ubiU8)(ulDown << 1);
        WAT_g_p_stPalette0[4 * i + 3] = (ubiU8)(ulDown << 1);
    }

    if (GLI_DX8_g_p_stDevice->lpVtbl->SetPaletteEntries(GLI_DX8_g_p_stDevice, 0, WAT_g_p_stPalette0) < 0) {
        WAT_vClose();
        return 0;
    }
    if (GLI_DX8_g_p_stDevice->lpVtbl->SetPaletteEntries(GLI_DX8_g_p_stDevice, 1, WAT_g_p_stPalette1) < 0) {
        WAT_vClose();
        return 0;
    }
    if (IDirect3DDevice8_CreateTexture(GLI_DX8_g_p_stDevice, WAT_g_ulTextureSize, WAT_g_ulTextureSize, 1, 0,
                                       WAT_C_ulD3DFmtP8, WAT_C_ulD3DPoolManaged, &WAT_g_a2_p_stWaveTextures[0]) < 0)
        return 0;                             /* sans WAT_vClose (sic) | EN: without WAT_vClose (sic) */
    if (IDirect3DDevice8_CreateTexture(GLI_DX8_g_p_stDevice, WAT_g_ulTextureSize, WAT_g_ulTextureSize, 1, 0,
                                       WAT_C_ulD3DFmtP8, WAT_C_ulD3DPoolManaged, &WAT_g_a2_p_stWaveTextures[1]) < 0) {
        WAT_vClose();
        return 0;
    }
    if (IDirect3DTexture8_LockRect(WAT_g_a2_p_stWaveTextures[0], 0, &stLock, NULL, 0) < 0) {
        WAT_vClose();
        return 0;
    }
    WAT_g_a2_p_cInitBits[0] = (ubiS8 *)stLock.p_vBits;
    if (IDirect3DTexture8_LockRect(WAT_g_a2_p_stWaveTextures[1], 0, &stLock, NULL, 0) < 0) {
        WAT_vClose();
        return 0;
    }
    WAT_g_a2_p_cInitBits[1] = (ubiS8 *)stLock.p_vBits;
    for (i = 0; i < WAT_g_ulTextureSize * WAT_g_ulTextureSize; i++) {
        WAT_g_a2_p_cInitBits[0][i] = WAT_fn_cInitNoise();
        WAT_g_a2_p_cInitBits[1][i] = WAT_fn_cInitNoise();
    }
    if (IDirect3DTexture8_UnlockRect(WAT_g_a2_p_stWaveTextures[0], 0) < 0) {
        WAT_vClose();
        return 0;
    }
    if (IDirect3DTexture8_UnlockRect(WAT_g_a2_p_stWaveTextures[1], 0) < 0) {
        WAT_vClose();
        return 0;
    }
    WAT_g_p_cSourceBits = NULL;
    WAT_g_p_cDestBits = NULL;
    WAT_g_ulWaterTextureStage = 0;
    WAT_g_bInitDone = 1;
    return 1;
}

/* Verrouille la texture destination puis la source si elles ne le sont pas (résultats ignorés)
 * EN: Locks the destination texture then the source if they are not already (results ignored) */
static void WAT_fn_vLockTextures(void)
{
    DX8_tdstLockedRect stDest, stSource;
    ubiU32 ulCurrent;

    if (WAT_g_p_cSourceBits != NULL)
        return;
    ulCurrent = WAT_g_ulCurrentTexture;
    WAT_g_p_stSourceTexture = WAT_g_a2_p_stWaveTextures[ulCurrent];
    WAT_g_p_stDestTexture = WAT_g_a2_p_stWaveTextures[ulCurrent ^ 1];
    IDirect3DTexture8_LockRect(WAT_g_p_stDestTexture, 0, &stDest, NULL, 0);
    WAT_g_p_cDestBits = (ubiS8 *)stDest.p_vBits;
    IDirect3DTexture8_LockRect(WAT_g_p_stSourceTexture, 0, &stSource, NULL, 0);
    WAT_g_p_cSourceBits = (ubiS8 *)stSource.p_vBits;
}

/* Valeur aléatoire de 0 à 1 | EN: Random value from 0 to 1 */
static MTH_tdxReal WAT_fn_xRandomRatio(void)
{
    return (MTH_tdxReal)rand() / WAT_C_xRandMax;
}

/* 0x120b20 : propagation des vagues sur une moitié de la texture (l'autre au tour suivant) : impulsions aléatoires
 * dans la destination, puis destination = moyenne des quatre voisins de la source - destination, amortie de 1/32.
 * Les deux moitiés faites, source et destination sont échangées.
 * EN: propagation of the waves over one half of the texture (the other on the next turn): random impulses in
 * the destination, then destination = average of the four neighbors of the source - destination, damped by
 * 1/32. Once both halves are done, source and destination are swapped. */
void WAT_vSpreadImpulse(void)
{
    ubiU32 a2_ulStart[2], a2_ulEnd[2];
    ubiU32 ulNbPixels, ulOffset, i;

    if (WAT_g_bVertexBufferReady == 0 || WAT_bInit() == 0)
        return;
    WAT_fn_vLockTextures();
    if (WAT_g_bRandomImpulseGeneration != 0) {
        for (i = 0; i < WAT_g_ulRandomImpulsePeriod; i++) {
            MTH_tdxReal xRatio;
            ubiS32 lX, lY;

            if (WAT_g_bVertexBufferReady == 0 || WAT_bInit() == 0)
                continue;
            WAT_fn_vLockTextures();
            xRatio = WAT_fn_xRandomRatio();
            lX = R3_FloatToS32((MTH_tdxReal)(WAT_g_ulTextureSize - 1) * xRatio);
            xRatio = WAT_fn_xRandomRatio();
            lY = R3_FloatToS32((MTH_tdxReal)(WAT_g_ulTextureSize - 1) * xRatio);
            xRatio = WAT_fn_xRandomRatio();
            WAT_g_p_cDestBits[(ubiU32)lX + (ubiU32)lY * WAT_g_ulTextureSize] =
                (ubiS8)R3_FloatToS32(R3_FMA(WAT_C_xImpulseRange, xRatio, WAT_C_xImpulseMin));
        }
    }

    ulOffset = WAT_g_ulCurrentHalf * (WAT_g_ulTextureHalfSizeMinus1 * WAT_g_ulTextureSize);
    WAT_g_p_cSourceBits = WAT_g_p_cSourceBits + ulOffset;
    WAT_g_p_cDestBits = WAT_g_p_cDestBits + ulOffset;
    QueryPerformanceCounter(a2_ulStart);
    ulNbPixels = (WAT_g_ulTextureSize * WAT_g_ulTextureSize - WAT_g_ulTextureSize) >> 1;
    for (i = 0; i < ulNbPixels; i++) {
        ubiS8 *p_cSource = WAT_g_p_cSourceBits;
        ubiS8 *p_cDest = WAT_g_p_cDestBits;
        ubiS8 cValue = (ubiS8)((p_cSource[-1] >> 1) + (p_cSource[1] >> 1) + (p_cSource[-WAT_C_lRowStride] >> 1) +
                               (p_cSource[WAT_C_lRowStride] >> 1) - (ubiU8)p_cDest[0]);

        p_cDest[0] = (ubiS8)(cValue - (cValue >> 5));
        WAT_g_p_cDestBits = WAT_g_p_cDestBits + 1;
        WAT_g_p_cSourceBits = WAT_g_p_cSourceBits + 1;
    }
    QueryPerformanceCounter(a2_ulEnd);       /* durée mesurée puis ignorée | EN: duration measured then ignored */
    (void)a2_ulStart;
    (void)a2_ulEnd;

    IDirect3DTexture8_UnlockRect(WAT_g_p_stDestTexture, 0);
    IDirect3DTexture8_UnlockRect(WAT_g_p_stSourceTexture, 0);
    WAT_g_p_cSourceBits = NULL;
    WAT_g_p_cDestBits = NULL;
    WAT_g_ulCurrentHalf ^= 1;
    if (WAT_g_ulCurrentHalf == 0)
        WAT_g_ulCurrentTexture ^= 1;
}

/* 0x121610 : copie les sommets (format ulFVF) dans un tampon de sommets de l'eau (position, coordonnées de l'étage
 * « watereffect », couleur fixe) et mémorise les primitives à dessiner et les X, Y extrêmes. Une seule fois.
 * EN: copies the vertices (format ulFVF) into a water vertex buffer (position, coordinates of the "watereffect"
 * stage, fixed color) and remembers the primitives to draw and the extreme X, Y. Only once. */
void WAT_vSetVertexBuffer(ubiU32 ulFVF, ubiU8 *p_ucVertices, ubiU32 ePrimitiveType, ubiU32 ulNbVertices,
                          ubiU32 ulPrimitiveCount, IDirect3DIndexBuffer8 *p_stIndexBuffer)
{
    ubiU32 ulSize, ulUsage, ulPosition, ulTexCount, i;
    WAT_tdstVertex *p_stVertex;

    if (WAT_g_p_stVertexBuffer != NULL)
        return;
    WAT_g_ulPrimitiveType = ePrimitiveType;
    WAT_g_ulNbVertices = ulNbVertices;
    WAT_g_ulPrimitiveCount = ulPrimitiveCount;
    WAT_g_p_stIndexBuffer = p_stIndexBuffer;
    ulUsage = WAT_C_ulD3DUsageWriteOnlyDynamic;
    if (GLIDX8_fnc_IsTnLHardware() == 0)
        ulUsage |= WAT_C_ulD3DUsageSoftware;
    ulSize = ulNbVertices * sizeof(WAT_tdstVertex);
    if (IDirect3DDevice8_CreateVertexBuffer(GLI_DX8_g_p_stDevice, ulSize, ulUsage, WAT_g_ulVertexFVF,
                                            WAT_C_ulD3DPoolDefault, &WAT_g_p_stVertexBuffer) < 0)
        return;
    if (IDirect3DVertexBuffer8_Lock(WAT_g_p_stVertexBuffer, 0, ulSize, (ubiU8 **)&p_stVertex, D3DLOCK_DISCARD) < 0) {
        IDirect3DVertexBuffer8_Release(WAT_g_p_stVertexBuffer);
        WAT_g_p_stVertexBuffer = NULL;
        return;
    }

    WAT_g_stBounds.xMinY = WAT_C_xMaxReal;
    WAT_g_stBounds.xMinX = WAT_C_xMaxReal;
    WAT_g_stBounds.xMaxY = -WAT_C_xMaxReal;
    WAT_g_stBounds.xMaxX = -WAT_C_xMaxReal;
    ulPosition = ulFVF & WAT_C_ulFVFPositionMask;
    ulTexCount = ulFVF & WAT_C_ulFVFTexCountMask;
    for (i = 0; i < ulNbVertices; i++) {
        ubiU32 j;

        if (ulPosition != 0) {
            MTH_tdxReal *p_xSource = (MTH_tdxReal *)p_ucVertices;

            p_stVertex->xX = p_xSource[0];
            p_stVertex->xY = p_xSource[1];
            p_stVertex->xZ = p_xSource[2];
            p_ucVertices += 3 * sizeof(MTH_tdxReal);
            /* tests indépendants : les formats à poids de mélange sont mal sautés (sic : XYZB1 avance de 8 au lieu
             * de 4, XYZB3 de 20 au lieu de 12, etc.) ; seul XYZ ou XYZRHW est correct
             * EN: independent tests: the formats with blend weights are skipped wrongly (sic: XYZB1 advances by 8
             * instead
             * of 4, XYZB3 by 20 instead of 12, etc.); only XYZ or XYZRHW is correct */
            if ((ulFVF & WAT_C_ulFVFXYZRHW) == WAT_C_ulFVFXYZRHW)
                p_ucVertices += 4;
            if ((ulFVF & WAT_C_ulFVFXYZB1) == WAT_C_ulFVFXYZB1)
                p_ucVertices += 4;
            if ((ulFVF & WAT_C_ulFVFXYZB2) == WAT_C_ulFVFXYZB2)
                p_ucVertices += 8;
            if ((ulFVF & WAT_C_ulFVFXYZB3) == WAT_C_ulFVFXYZB3)
                p_ucVertices += 12;
            if ((ulFVF & WAT_C_ulFVFXYZB4) == WAT_C_ulFVFXYZB4)
                p_ucVertices += 16;
            if (ulPosition == WAT_C_ulFVFXYZB5)
                p_ucVertices += 20;
        }
        if ((ulFVF & WAT_C_ulFVFPSize) == WAT_C_ulFVFPSize)
            p_ucVertices += 4;
        if ((ulFVF & WAT_C_ulFVFNormal) == WAT_C_ulFVFNormal)
            p_ucVertices += 12;
        if ((ulFVF & WAT_C_ulFVFDiffuse) == WAT_C_ulFVFDiffuse)
            p_ucVertices += 4;
        if ((ulFVF & WAT_C_ulFVFSpecular) == WAT_C_ulFVFSpecular)
            p_ucVertices += 4;
        for (j = 0; j < WAT_C_lNbTexCountsHandled; j++) {
            if (ulTexCount == (j + 1) << WAT_C_ulFVFTexCountShift) {
                MTH_tdxReal *p_xUV;

                p_ucVertices += WAT_g_ulWaterTextureStage * 2 * sizeof(MTH_tdxReal);
                p_xUV = (MTH_tdxReal *)p_ucVertices;
                p_stVertex->xU = p_xUV[0];
                p_stVertex->xV = p_xUV[1];
                p_ucVertices += 2 * sizeof(MTH_tdxReal);
                p_ucVertices += (j - WAT_g_ulWaterTextureStage) * 2 * sizeof(MTH_tdxReal);
            }
        }
        p_stVertex->ulColor = WAT_C_ulVertexColor;
        if (p_stVertex->xX < WAT_g_stBounds.xMinX)
            WAT_g_stBounds.xMinX = p_stVertex->xX;
        if (p_stVertex->xY < WAT_g_stBounds.xMinY)
            WAT_g_stBounds.xMinY = p_stVertex->xY;
        if (p_stVertex->xX > WAT_g_stBounds.xMaxX)
            WAT_g_stBounds.xMaxX = p_stVertex->xX;
        if (p_stVertex->xY > WAT_g_stBounds.xMaxY)
            WAT_g_stBounds.xMaxY = p_stVertex->xY;
        p_stVertex++;
    }
    IDirect3DVertexBuffer8_Unlock(WAT_g_p_stVertexBuffer);
    WAT_g_bVertexBufferReady = 1;
}

#define WAT_C_ulD3DRSBlendOp 171              /* D3DRS_BLENDOP */
#define WAT_C_ulD3DBlendOpAdd 1
#define WAT_C_ulD3DBlendOpRevSubtract 3
#define WAT_C_ulD3DTOpDisable 1
#define WAT_C_ulD3DTOpSelectArg1 2
#define WAT_C_ulD3DTOpModulate 4
#define WAT_C_ulD3DTAddressWrap 1

extern ubiS32 WAT_g_bSpreadRequested;

/* État de rendu posé seulement s'il change (cache du pilote)
 * EN: Render state set only if it changes (driver cache) */
static void WAT_fn_vSetRenderState(ubiU32 eState, ubiU32 *p_ulCache, ubiU32 ulValue)
{
    if (*p_ulCache == ulValue)
        return;
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, eState, ulValue);
    *p_ulCache = ulValue;
}

static void WAT_fn_vSetStageState(ubiU32 ulStage, ubiU32 eType, ubiU32 *p_ulCache, ubiU32 ulValue)
{
    if (*p_ulCache == ulValue)
        return;
    IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, ulStage, eType, ulValue);
    *p_ulCache = ulValue;
}

/* Étage 0 : texture × diffuse pour l'alpha, texture seule pour la couleur ; additif (ONE, ONE)
 * EN: Stage 0: texture × diffuse for alpha, texture alone for color; additive (ONE, ONE) */
static void WAT_fn_vSetStage0AndBlend(void)
{
    GLI_tdstDX8StageState *p_stStage0 = &GLI_DX8_g_stTextureStages.a_stStages[0];

    WAT_fn_vSetStageState(0, D3DTSS_ALPHAOP, &p_stStage0->ulAlphaOp, WAT_C_ulD3DTOpModulate);
    WAT_fn_vSetStageState(0, D3DTSS_ALPHAARG1, &p_stStage0->ulAlphaArg1, D3DTA_TEXTURE);
    WAT_fn_vSetStageState(0, D3DTSS_ALPHAARG2, &p_stStage0->ulAlphaArg2, D3DTA_DIFFUSE);
    WAT_fn_vSetStageState(0, D3DTSS_COLOROP, &p_stStage0->ulColorOp, WAT_C_ulD3DTOpSelectArg1);
    WAT_fn_vSetStageState(0, D3DTSS_COLORARG1, &p_stStage0->ulColorArg1, D3DTA_TEXTURE);
    WAT_fn_vSetStageState(0, D3DTSS_COLORARG2, &p_stStage0->ulColorArg2, D3DTA_DIFFUSE);
}

static void WAT_fn_vSetBlendOneOne(void)
{
    WAT_fn_vSetRenderState(D3DRS_SRCBLEND, &GLI_DX8_g_stRenderStates.ulSrcBlend, D3DBLEND_ONE);
    WAT_fn_vSetRenderState(D3DRS_DESTBLEND, &GLI_DX8_g_stRenderStates.ulDestBlend, D3DBLEND_ONE);
}

/* 0x1202d0 : dessine l'eau en deux passes additives sur la texture de vagues source : palette 0 en soustraction
 * inverse, puis palette 1 en addition (les vagues sont d'abord propagées si c'est demandé)
 * EN: draws the water in two additive passes on the source wave texture: palette 0 with reverse subtraction,
 * then palette 1 with addition (the waves are first propagated if requested) */
void WAT_vRenderTextures(void)
{
    GLI_tdstDX8StageState *p_stStage0 = &GLI_DX8_g_stTextureStages.a_stStages[0];
    GLI_tdstDX8StageState *p_stStage1 = &GLI_DX8_g_stTextureStages.a_stStages[1];

    if (WAT_bInit() == 0 || WAT_g_a2_p_stWaveTextures[0] == NULL)
        return;
    WAT_fn_vLockTextures();
    if (WAT_g_bSpreadRequested != 0) {
        WAT_vSpreadImpulse();
        WAT_g_bSpreadRequested = 0;
    }
    WAT_fn_vSetRenderState(D3DRS_ALPHABLENDENABLE, &GLI_DX8_g_stRenderStates.ulAlphaBlendEnable, 1);
    WAT_fn_vSetRenderState(D3DRS_FOGENABLE, &GLI_DX8_g_stRenderStates.ulFogEnable, 0);
    WAT_fn_vSetRenderState(D3DRS_LIGHTING, &GLI_DX8_g_stRenderStates.ulLighting, 0);
    WAT_fn_vSetRenderState(D3DRS_ZENABLE, &GLI_DX8_g_stRenderStates.ulZEnable, 1);
    WAT_fn_vSetStageState(0, D3DTSS_ADDRESSU, &p_stStage0->ulAddressU, WAT_C_ulD3DTAddressWrap);
    WAT_fn_vSetStageState(0, D3DTSS_ADDRESSV, &p_stStage0->ulAddressV, WAT_C_ulD3DTAddressWrap);

    /* première passe : palette 0, soustraction inverse | EN: first pass: palette 0, reverse subtraction */
    IDirect3DDevice8_SetTexture(GLI_DX8_g_p_stDevice, 0, WAT_g_p_stSourceTexture);
    IDirect3DDevice8_SetCurrentTexturePalette(GLI_DX8_g_p_stDevice, 0);
    WAT_fn_vSetStage0AndBlend();
    WAT_fn_vSetStageState(1, D3DTSS_ALPHAOP, &p_stStage1->ulAlphaOp, WAT_C_ulD3DTOpDisable);
    WAT_fn_vSetStageState(1, D3DTSS_ALPHAARG1, &p_stStage1->ulAlphaArg1, D3DTA_TEXTURE);
    WAT_fn_vSetStageState(1, D3DTSS_ALPHAARG2, &p_stStage1->ulAlphaArg2, D3DTA_DIFFUSE);
    WAT_fn_vSetStageState(1, D3DTSS_COLOROP, &p_stStage1->ulColorOp, WAT_C_ulD3DTOpDisable);
    WAT_fn_vSetStageState(1, D3DTSS_COLORARG1, &p_stStage1->ulColorArg1, D3DTA_TEXTURE);
    WAT_fn_vSetStageState(1, D3DTSS_COLORARG2, &p_stStage1->ulColorArg2, D3DTA_DIFFUSE);
    WAT_fn_vSetBlendOneOne();
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, WAT_g_p_stVertexBuffer, sizeof(WAT_tdstVertex));
    IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, WAT_g_ulVertexFVF);
    IDirect3DDevice8_SetIndices(GLI_DX8_g_p_stDevice, WAT_g_p_stIndexBuffer, 0);
    IDirect3DDevice8_DrawIndexedPrimitive(GLI_DX8_g_p_stDevice, WAT_g_ulPrimitiveType, 0, WAT_g_ulNbVertices, 0,
                                          WAT_g_ulPrimitiveCount);
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, WAT_C_ulD3DRSBlendOp, WAT_C_ulD3DBlendOpRevSubtract);

    /* seconde passe : palette 1, addition (indices déjà posés)
     * EN: second pass: palette 1, addition (indices already set) */
    IDirect3DDevice8_SetTexture(GLI_DX8_g_p_stDevice, 0, WAT_g_p_stSourceTexture);
    IDirect3DDevice8_SetCurrentTexturePalette(GLI_DX8_g_p_stDevice, 1);
    WAT_fn_vSetStage0AndBlend();
    WAT_fn_vSetBlendOneOne();
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, WAT_g_p_stVertexBuffer, sizeof(WAT_tdstVertex));
    IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, WAT_g_ulVertexFVF);
    IDirect3DDevice8_DrawIndexedPrimitive(GLI_DX8_g_p_stDevice, WAT_g_ulPrimitiveType, 0, WAT_g_ulNbVertices, 0,
                                          WAT_g_ulPrimitiveCount);
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, WAT_C_ulD3DRSBlendOp, WAT_C_ulD3DBlendOpAdd);
}

/* ==== Vague 11 (lot effets) ==============================================================================
 * EN: ==== Wave 11 (effects batch) ========================================================================== */

#define WAT_C_xSplashMin (-1.0f)              /* écart aléatoire d'une goutte : -1 à 1 fois le rayon au carré
                                               * EN: random deviation of a drop: -1 to 1 times the radius squared */
#define WAT_C_xSplashRange 2.0f
#define WAT_C_ulBorder 5                      /* les pixels à moins de 5 du bord ne reçoivent pas d'impulsion
                                               * EN: pixels less than 5 from the edge receive no impulse */

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature.
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation. */
static ubiU32 WAT_fn_ulFloatToU32(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* Impulsion aléatoire (48 à 160) au pixel de la texture destination qui correspond au point (xX, xY) de l'eau ;
 * rien près des bords. Textures verrouillées au préalable par l'appelant.
 * EN: Random impulse (48 to 160) at the pixel of the destination texture that corresponds to point (xX, xY) of
 * the water; nothing near the edges. Textures locked beforehand by the caller. */
static void WAT_fn_vImpulseAt(MTH_tdxReal xX, MTH_tdxReal xY)
{
    ubiU32 ulSize = WAT_g_ulTextureSize;
    ubiU32 ulPixelX, ulPixelY;
    MTH_tdxReal xRatio;

    ulPixelX = WAT_fn_ulFloatToU32((MTH_tdxReal)ulSize * ((xX - WAT_g_stBounds.xMinX) /
                                                          (WAT_g_stBounds.xMaxX - WAT_g_stBounds.xMinX)));
    ulPixelY = WAT_fn_ulFloatToU32((MTH_tdxReal)ulSize * ((xY - WAT_g_stBounds.xMinY) /
                                                          (WAT_g_stBounds.xMaxY - WAT_g_stBounds.xMinY)));
    if (ulPixelX < WAT_C_ulBorder || ulPixelX >= ulSize - WAT_C_ulBorder)
        return;
    if (ulPixelY < WAT_C_ulBorder || ulPixelY >= ulSize - WAT_C_ulBorder)
        return;
    xRatio = WAT_fn_xRandomRatio();
    /* taille et pixels relus après rand() | EN: size and pixels reread after rand() */
    WAT_g_p_cDestBits[ulPixelY * WAT_g_ulTextureSize + ulPixelX] =
        (ubiS8)R3_FloatToS32(R3_FMA(WAT_C_xImpulseRange, xRatio, WAT_C_xImpulseMin));
}

/* 0x121060 : ulNbDrops gouttes tirées au hasard autour de p_stCenter (écart de -r² à r² en X et Y, ramené dans
 * le cercle de rayon r² s'il en sort), chacune une impulsion dans la texture des vagues
 * EN: ulNbDrops drops drawn at random around p_stCenter (deviation from -r² to r² in X and Y, brought back into
 * the circle of radius r² if it leaves it), each an impulse in the wave texture */
void WAT_vGenerateSplash(MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius, ubiU32 ulNbDrops)
{
    MTH_tdxReal xRadius2;
    ubiU32 i;

    if (WAT_g_bVertexBufferReady == 0 || xRadius == 0.0f)
        return;
    xRadius2 = xRadius * xRadius;
    for (i = 0; i < ulNbDrops; i++) {
        MTH_tdxReal xDX, xDY, xDist2;

        xDX = xRadius2 * (WAT_C_xSplashMin + WAT_C_xSplashRange * (MTH_tdxReal)rand() / WAT_C_xRandMax);
        xDY = xRadius2 * (WAT_C_xSplashMin + WAT_C_xSplashRange * (MTH_tdxReal)rand() / WAT_C_xRandMax);
        xDist2 = R3_FMA(xDX, xDX, xDY * xDY);
        if (xDist2 > xRadius2) {
            xDist2 = xDist2 / xRadius2;
            xDX = xDX / xDist2;
            xDY = xDY / xDist2;
        }
        xDX = xDX + p_stCenter->xX;
        xDY = xDY + p_stCenter->xY;
        if (WAT_g_bVertexBufferReady == 0 || WAT_bInit() == 0)
            continue;
        WAT_fn_vLockTextures();
        WAT_fn_vImpulseAt(xDX, xDY);
    }
}

/* 0x1213e0 : une impulsion dans la texture des vagues au point p_stPos de l'eau
 * EN: an impulse in the wave texture at point p_stPos of the water */
void WAT_vGenerateImpulse(MTH3D_tdstVector *p_stPos)
{
    if (WAT_g_bVertexBufferReady == 0 || WAT_bInit() == 0)
        return;
    WAT_fn_vLockTextures();
    WAT_fn_vImpulseAt(p_stPos->xX, p_stPos->xY);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiS8 *WAT_g_a2_p_cInitBits[2];   /* données+0x19aee8 */
IDirect3DTexture8 *WAT_g_a2_p_stWaveTextures[2];   /* données+0x19ae88 */
ubiU32 WAT_g_bCapsOk;   /* données+0x19aef4 */
ubiS32 WAT_g_bCapsTested;   /* données+0x19aef8 */
ubiU32 WAT_g_bInitDone;   /* données+0x19aef0 */
ubiS32 WAT_g_bRandomImpulseGeneration;   /* données+0x19ae64 */
ubiS32 WAT_g_bSpreadRequested;   /* données+0x19ae58 */
ubiU32 WAT_g_bVertexBufferReady;   /* données+0x19aefc */
ubiS8 *WAT_g_p_cDestBits;   /* données+0x19aedc */
ubiS8 *WAT_g_p_cSourceBits;   /* données+0x19aee0 */
IDirect3DTexture8 *WAT_g_p_stDestTexture;   /* données+0x19ae6c */
IDirect3DIndexBuffer8 *WAT_g_p_stIndexBuffer;   /* données+0x19ae7c */
ubiU8 *WAT_g_p_stPalette0;   /* données+0x19aed4 */
ubiU8 *WAT_g_p_stPalette1;   /* données+0x19aed8 */
IDirect3DTexture8 *WAT_g_p_stSourceTexture;   /* données+0x19ae68 */
IDirect3DVertexBuffer8 *WAT_g_p_stVertexBuffer;   /* données+0x19ae80 */
WAT_tdstBounds WAT_g_stBounds;   /* données+0x19ae90 */
ubiU32 WAT_g_ulCurrentHalf;   /* données+0x19aecc */
ubiU32 WAT_g_ulCurrentTexture;   /* données+0x19aed0 */
ubiU32 WAT_g_ulNbVertices;   /* données+0x19ae70 */
ubiU32 WAT_g_ulPrimitiveCount;   /* données+0x19ae74 */
ubiU32 WAT_g_ulPrimitiveType;   /* données+0x19ae78 */
ubiU32 WAT_g_ulRandomImpulsePeriod;   /* données+0x19ae60 */
ubiU32 WAT_g_ulTextureHalfSizeMinus1 = 0x7fu;   /* données+0x10354 */
ubiU32 WAT_g_ulTextureSize = 0x100u;   /* données+0x10350 */
ubiU32 WAT_g_ulVertexFVF = 0x142u;   /* données+0x10358 */
ubiU32 WAT_g_ulWaterTextureStage;   /* données+0x19ae5c */
#endif /* R3_NATIVE */
