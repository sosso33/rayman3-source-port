/*
 * gli_v11.c — module GLI, vague 11 (lot gli) : fonctions que les vagues précédentes avaient écartées à cause des
 * appels de sauvegarde des flottants du compilateur (rien à écrire en C pour ceux-là) : particules (pluie, flot,
 * abeilles), éclairs, barres de vie, générateur de sprites, éclairage Direct3D, découpage des triangles…
 * Comportement Direct3D 8 exact (macros IDirect3DDevice8_… de gli_dx8.h).
 * Globales : src/gli/globals.tsv.
 */
#include "gli.h"
#include "gli_dx8.h"
#include "../platform/r3_port.h"

extern IDirect3DDevice8 *GLI_DX8_g_p_stDevice;
extern IDirect3DIndexBuffer8 *GLI_g_p_stQuadIndexBuffer;
extern IDirect3DVertexBuffer8 *GLI_g_p_stRainVertexBuffer;
extern ubiU32 GLI_g_ulNbRainVertices;
extern ubiU8 *GLI_g_p_ucRainVertices;
extern ubiU8 *GLI_g_p_ucRainCurrentVertex;
extern GLI_tdstMaterial *GLI_g_p_stRainMaterial;
extern GLI_tdstCamera *GLI_g_p_stSpriteGenCamera;
extern MTH3D_tdstVector GLI_g_stSpriteGenUp;
extern MTH3D_tdstVector GLI_g_stSpriteGenSide;

ubiS8 GLIDX8_fnc_IsTnLHardware(void);
void GLI_DRV_fn_vDX8Error(ubiS32 hResult);
void GLI_vDoTransparentTextureSelectionForSpritegen(void);
IDirect3DIndexBuffer8 *GLI_lpCreateVertexBufferIndexArrayForSpriteGenQuads(ubiU32 ulNbQuads);
void GLI_v_StartDrawingRain(GLD_tdstViewportAttributes *p_stVpt);
void GLI_v_StopDrawingRain(GLD_tdstViewportAttributes *p_stVpt);
void GLI_v_CalculateVectorsFor3DRain(MAT_tdstTransformation *p_stMatrix, float *p_xDirection, float xSizeX,
                                     float xSizeY, float xUnused);

/* ==== Particules dessinées en quads dans le tampon de la pluie ========================================== */

#define GLI_C_ulRainVertexStride 24             /* GLI_tdstVertex3D */
#define GLI_C_ulRainVertexFVF 0x142u            /* D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1 */
#define GLI_C_ulRainBufferSize 48000            /* octets du tampon de sommets de la pluie */
#define GLI_C_ulRainBufferUsage 0x208u          /* D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC */
#define GLI_C_ulUsageSoftwareProcessing 0x10u   /* D3DUSAGE_SOFTWAREPROCESSING */
#define GLI_C_ulNbRainQuads 2000
#define GLI_C_ulRainFlushVertices 1996          /* au-delà, les quads en attente sont dessinés (un quad par particule) */
#define GLI_C_ulBeeFlushVertices 1992           /* idem pour les ailes des abeilles (deux quads par abeille) */
#define GLI_C_ulOpaqueWhite 0xFFFFFFFFu
#define GLI_C_xBeeRandMax 32767.0f              /* RAND_MAX de la bibliothèque C */

/* Goutte de pluie ou de flot (AGO2_RainParticle, 48 octets ; vue partielle, noms supposés) */
typedef struct GLI_tdstRainParticleView {
    MTH3D_tdstVector stPosition;             /* +0x00 */
    ubiU8 aUnknown0c[0x10 - 0x0c];
    MTH3D_tdstVector stDirection;            /* +0x10 direction de la goutte (pluie : axes des quads) */
    ubiU8 aUnknown1c[0x20 - 0x1c];
    float xAlpha;                            /* +0x20 opacité, de 0 à 255 */
    ubiU32 ulHidden;                         /* +0x24 non nul : goutte non dessinée */
    ubiU8 aUnknown28[0x30 - 0x28];
} GLI_tdstRainParticleView;
R3_CHECK_OFFSET(GLI_tdstRainParticleView, xAlpha, 0x20);
R3_CHECK_OFFSET(GLI_tdstRainParticleView, ulHidden, 0x24);

/* Abeille (AGO2_BeeParticle, 80 octets ; vue partielle, noms supposés) */
typedef struct GLI_tdstBeeParticleView {
    MTH3D_tdstVector stPosition;             /* +0x00 */
    ubiU8 aUnknown0c[0x10 - 0x0c];
    MTH3D_tdstVector stWingAxis;             /* +0x10 axe des ailes (multiplié par xSizeX) */
    ubiU8 aUnknown1c[0x24 - 0x1c];
    ubiU32 ulHidden;                         /* +0x24 non nul : abeille non dessinée */
    ubiU8 aUnknown28[0x30 - 0x28];
    MTH3D_tdstVector stSpeed;                /* +0x30 direction du vol (supposé) */
    ubiU8 aUnknown3c[0x50 - 0x3c];
} GLI_tdstBeeParticleView;
R3_CHECK_OFFSET(GLI_tdstBeeParticleView, ulHidden, 0x24);
R3_CHECK_OFFSET(GLI_tdstBeeParticleView, stSpeed, 0x30);

/* Sommet k à la position courante du tampon de la pluie (pointeurs relus à chaque accès, comme l'original : les
 * positions et coordonnées par GLI_g_p_ucRainCurrentVertex, les couleurs par GLI_g_p_ucRainVertices) */
#define GLI_M_stRainPos(k) (((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[k])
#define GLI_M_stRainCol(k) (((GLI_tdstVertex3D *)GLI_g_p_ucRainVertices)[k])

static void GLI_fn_vSetRainVertex(ubiS32 k, float xX, float xY, float xZ, ubiU32 ulColor, float xU, float xV)
{
    GLI_M_stRainPos(k).fX = xX;
    GLI_M_stRainPos(k).fY = xY;
    GLI_M_stRainPos(k).fZ = xZ;
    GLI_M_stRainCol(k).ulColor = ulColor;
    GLI_M_stRainPos(k).fU = xU;
    GLI_M_stRainPos(k).fV = xV;
}

/* Quad écrit : sommets (A, B, C, D), couleurs ulColorAB (A et B) et ulColorCD, coordonnées de texture a8_xUV ;
 * les deux pointeurs du tampon et le compte avancent de quatre sommets */
static void GLI_fn_vPutRainQuadEx(const float *p_xA, const float *p_xB, const float *p_xC, const float *p_xD,
                                  ubiU32 ulColorAB, ubiU32 ulColorCD, const float *a8_xUV)
{
    GLI_fn_vSetRainVertex(0, p_xA[0], p_xA[1], p_xA[2], ulColorAB, a8_xUV[0], a8_xUV[1]);
    GLI_fn_vSetRainVertex(1, p_xB[0], p_xB[1], p_xB[2], ulColorAB, a8_xUV[2], a8_xUV[3]);
    GLI_fn_vSetRainVertex(2, p_xC[0], p_xC[1], p_xC[2], ulColorCD, a8_xUV[4], a8_xUV[5]);
    GLI_fn_vSetRainVertex(3, p_xD[0], p_xD[1], p_xD[2], ulColorCD, a8_xUV[6], a8_xUV[7]);
    {
        ubiU8 *p_ucCurrent = GLI_g_p_ucRainCurrentVertex + 4 * GLI_C_ulRainVertexStride;
        ubiU8 *p_ucVertices = GLI_g_p_ucRainVertices + 4 * GLI_C_ulRainVertexStride;
        ubiU32 ulNb = GLI_g_ulNbRainVertices + 4;

        GLI_g_p_ucRainCurrentVertex = p_ucCurrent;
        GLI_g_p_ucRainVertices = p_ucVertices;
        GLI_g_ulNbRainVertices = ulNb;
    }
}

/* Coordonnées de texture des quads des particules : (1,1), (0,1), (0,0), (1,0) */
static const float GLI_a8_xParticleQuadUV[8] = { 1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f };

/* Quad de particule d'une seule couleur */
static void GLI_fn_vPutRainQuad(const float *p_xA, const float *p_xB, const float *p_xC, const float *p_xD,
                                ubiU32 ulColor)
{
    GLI_fn_vPutRainQuadEx(p_xA, p_xB, p_xC, p_xD, ulColor, ulColor, GLI_a8_xParticleQuadUV);
}

/* Quad face à la caméra autour de p_stPos : demi-côtés S (largeur) et U (hauteur) ; A = P − S − U, B = P + S − U,
 * C = U + (P + S), D = U + (P − S) */
static void GLI_fn_vPutSpriteGenQuad(const MTH3D_tdstVector *p_stPos, const MTH3D_tdstVector *p_stS,
                                     const MTH3D_tdstVector *p_stU, ubiU32 ulColor)
{
    float a3_xM[3], a3_xP[3], a3_xA[3], a3_xB[3], a3_xC[3], a3_xD[3];

    a3_xM[0] = p_stPos->xX - p_stS->xX;
    a3_xM[1] = p_stPos->xY - p_stS->xY;
    a3_xM[2] = p_stPos->xZ - p_stS->xZ;
    a3_xP[0] = p_stPos->xX + p_stS->xX;
    a3_xP[1] = p_stPos->xY + p_stS->xY;
    a3_xP[2] = p_stPos->xZ + p_stS->xZ;
    a3_xA[0] = a3_xM[0] - p_stU->xX;
    a3_xA[1] = a3_xM[1] - p_stU->xY;
    a3_xA[2] = a3_xM[2] - p_stU->xZ;
    a3_xB[0] = a3_xP[0] - p_stU->xX;
    a3_xB[1] = a3_xP[1] - p_stU->xY;
    a3_xB[2] = a3_xP[2] - p_stU->xZ;
    a3_xC[0] = p_stU->xX + a3_xP[0];
    a3_xC[1] = p_stU->xY + a3_xP[1];
    a3_xC[2] = p_stU->xZ + a3_xP[2];
    a3_xD[0] = p_stU->xX + a3_xM[0];
    a3_xD[1] = p_stU->xY + a3_xM[1];
    a3_xD[2] = p_stU->xZ + a3_xM[2];
    GLI_fn_vPutRainQuad(a3_xA, a3_xB, a3_xC, a3_xD, ulColor);
}

/* Blanc avec l'opacité xAlpha (0 à 255) */
static ubiU32 GLI_fn_ulAlphaWhite(float xAlpha)
{
    return ((ubiU32)R3_FloatToS32(xAlpha) << 24) | 0x00FFFFFFu;
}

/* Dessine les quads en attente du tampon de la pluie (après l'avoir rendu) ; rend le résultat du dessin */
static DX8_HRESULT GLI_fn_hDrawRainQuads(void)
{
    IDirect3DVertexBuffer8_Unlock(GLI_g_p_stRainVertexBuffer);
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, GLI_g_p_stRainVertexBuffer, GLI_C_ulRainVertexStride);
    IDirect3DDevice8_SetIndices(GLI_DX8_g_p_stDevice, GLI_g_p_stQuadIndexBuffer, 0);
    IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, GLI_C_ulRainVertexFVF);
    return IDirect3DDevice8_DrawIndexedPrimitive(GLI_DX8_g_p_stDevice, D3DPT_TRIANGLELIST, 0, GLI_g_ulNbRainVertices,
                                                 0, GLI_g_ulNbRainVertices >> 1);
}

/* Tampon plein (au moins ulLimit sommets) : quads dessinés, tampon reverrouillé (vidé) */
static void GLI_fn_vFlushRainQuadsIfFull(ubiU32 ulLimit)
{
    if (GLI_g_ulNbRainVertices < ulLimit)
        return;
    GLI_fn_hDrawRainQuads();
    if (IDirect3DVertexBuffer8_Lock(GLI_g_p_stRainVertexBuffer, 0, 0, &GLI_g_p_ucRainVertices, D3DLOCK_DISCARD) < 0)
        GLI_g_p_ucRainVertices = NULL;
    GLI_g_ulNbRainVertices = 0;
    GLI_g_p_ucRainCurrentVertex = GLI_g_p_ucRainVertices;
}

/* Fin : quads restants dessinés (compte remis à 0), sinon tampon seulement rendu (GLI_v_StopDrawingRain, en ligne
 * dans l'original) ; rend le résultat du dernier appel Direct3D */
static DX8_HRESULT GLI_fn_hEndRainQuads(void)
{
    DX8_HRESULT hResult;

    if (GLI_g_ulNbRainVertices != 0) {
        hResult = GLI_fn_hDrawRainQuads();
        GLI_g_ulNbRainVertices = 0;
    } else {
        hResult = IDirect3DVertexBuffer8_Unlock(GLI_g_p_stRainVertexBuffer);
    }
    return hResult;
}

/* Inverse de la matrice de la caméra du viewport (caméra retenue pour le générateur de sprites) */
static void GLI_fn_vGetInvSpriteGenCamera(GLD_tdstViewportAttributes *p_stVpt, MAT_tdstTransformation *p_stInv)
{
    GLI_tdstCamera *p_stCam = p_stVpt->p_vSpecificToXD->p_stCam;

    GLI_g_p_stSpriteGenCamera = p_stCam;
    MAT_fn_vInvert(p_stInv, &p_stCam->stMatrix);
}

/* Tampon de sommets de la pluie, tampon d'index des quads et matériau de la pluie créés s'ils manquent */
static void GLI_fn_vCreateRainBuffers(void)
{
    if (GLI_g_p_stRainVertexBuffer == NULL) {
        IDirect3DVertexBuffer8 *p_stVertexBuffer;
        ubiU32 ulUsage = GLI_C_ulRainBufferUsage;
        DX8_HRESULT hResult;

        if (!GLIDX8_fnc_IsTnLHardware())        /* traitement logiciel des sommets sans T&L matériel */
            ulUsage |= GLI_C_ulUsageSoftwareProcessing;
        hResult = IDirect3DDevice8_CreateVertexBuffer(GLI_DX8_g_p_stDevice, GLI_C_ulRainBufferSize, ulUsage,
                                                      GLI_C_ulRainVertexFVF, 0 /* D3DPOOL_DEFAULT */,
                                                      &p_stVertexBuffer);
        if (hResult < 0) {
            GLI_DRV_fn_vDX8Error(hResult);
            p_stVertexBuffer = NULL;
        }
        GLI_g_p_stRainVertexBuffer = p_stVertexBuffer;
    }
    if (GLI_g_p_stQuadIndexBuffer == NULL)
        GLI_g_p_stQuadIndexBuffer = GLI_lpCreateVertexBufferIndexArrayForSpriteGenQuads(GLI_C_ulNbRainQuads);
    if (GLI_g_p_stRainMaterial == NULL)
        GLI_xCreateMaterial(&GLI_g_p_stRainMaterial);
}

/* 0x1117c0 : pluie : quads face à la caméra (axes de GLI_v_CalculateVectorsFor3DRain d'après la direction de la
 * première goutte), blancs avec l'opacité de chaque goutte ; tampon de la pluie, d'index des quads et matériau
 * créés au besoin. Le tampon n'est ni dessiné ni rendu à la fin (GLI_v_StopDrawingRain s'en charge). */
void GLI_vDisplaySerialParticleRain(GLD_tdstViewportAttributes *p_stVpt, GLI_tdstRainParticleView *d_stDrops,
                                    ubiS32 lNb, void *p_vMaterial, float xSizeX, float xSizeY)
{
    MAT_tdstTransformation stInvCamera;
    MTH3D_tdstVector stSide, stUp;
    GLI_tdstRainParticleView *p_stDrop = d_stDrops;

    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = (GLI_tdstMaterial *)p_vMaterial;
    GLI_vDoTransparentTextureSelectionForSpritegen();
    GLI_fn_vCreateRainBuffers();
    GLI_fn_vGetInvSpriteGenCamera(p_stVpt, &stInvCamera);
    /* cinquième réel ignoré par l'appelée */
    GLI_v_CalculateVectorsFor3DRain(&stInvCamera, &d_stDrops->stDirection.xX, xSizeX, xSizeY, 0.0f);
    if (GLI_g_p_ucRainVertices == NULL)
        return;
    stSide = GLI_g_stSpriteGenSide;
    stUp = GLI_g_stSpriteGenUp;
    for (; lNb != 0; lNb--, p_stDrop++) {
        if (p_stDrop->ulHidden == 0)
            GLI_fn_vPutSpriteGenQuad(&p_stDrop->stPosition, &stSide, &stUp, GLI_fn_ulAlphaWhite(p_stDrop->xAlpha));
        GLI_fn_vFlushRainQuadsIfFull(GLI_C_ulRainFlushVertices);
    }
}

/* 0x111370 : flot : quads face à la caméra (largeur xSizeX, hauteur xSizeY, axes de l'inverse de la caméra),
 * blancs avec l'opacité de chaque goutte, dans le tampon de la pluie déjà verrouillé ; dessinés à la fin */
void GLI_vDisplaySerialFlow(GLD_tdstViewportAttributes *p_stVpt, GLI_tdstRainParticleView *d_stDrops, ubiS32 lNb,
                            void *p_vMaterial, float xSizeX, float xSizeY)
{
    MAT_tdstTransformation stInvCamera;
    MTH3D_tdstVector stSide, stUp;
    GLI_tdstRainParticleView *p_stDrop = d_stDrops;

    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = (GLI_tdstMaterial *)p_vMaterial;
    GLI_vDoTransparentTextureSelectionForSpritegen();
    GLI_fn_vGetInvSpriteGenCamera(p_stVpt, &stInvCamera);
    stSide.xX = stInvCamera.stTransformMatrix.stCol_0.xX * xSizeX;
    stSide.xY = stInvCamera.stTransformMatrix.stCol_0.xY * xSizeX;
    stSide.xZ = stInvCamera.stTransformMatrix.stCol_0.xZ * xSizeX;
    stUp.xX = stInvCamera.stTransformMatrix.stCol_1.xX * xSizeY;
    stUp.xY = stInvCamera.stTransformMatrix.stCol_1.xY * xSizeY;
    stUp.xZ = stInvCamera.stTransformMatrix.stCol_1.xZ * xSizeY;
    if (GLI_g_p_ucRainVertices == NULL)
        return;
    for (; lNb != 0; lNb--, p_stDrop++) {
        if (p_stDrop->ulHidden == 0)
            GLI_fn_vPutSpriteGenQuad(&p_stDrop->stPosition, &stSide, &stUp, GLI_fn_ulAlphaWhite(p_stDrop->xAlpha));
        GLI_fn_vFlushRainQuadsIfFull(GLI_C_ulRainFlushVertices);
    }
    GLI_fn_hEndRainQuads();
}

/* 0x10fa10 : abeilles en deux passes, chacune entre GLI_v_StartDrawingRain et deux fins de dessin (la seconde ne
 * fait que rendre le tampon) : corps (matériau p_vBodyMaterial, le second des deux, quad blanc face à la caméra), puis
 * ailes (matériau p_vWingMaterial) : deux quads de part et d'autre de l'axe des ailes, écartés suivant N = direction ^ (0, 0, −1)
 * × 3·xSizeX, avec un battement vertical aléatoire (rand) entre −xSizeX et +xSizeX */
void GLI_vDisplaySerialBees(GLD_tdstViewportAttributes *p_stVpt, GLI_tdstBeeParticleView *d_stBees, ubiS32 lNb,
                            void *p_vWingMaterial, void *p_vBodyMaterial, float xSizeX, float xSizeY)
{
    MAT_tdstTransformation stInvCamera;
    MTH3D_tdstVector stSide, stUp;
    GLI_tdstBeeParticleView *p_stBee;
    ubiS32 lCount;
    float xFlapMin, xFlapSpan, xWingSpread;

    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = (GLI_tdstMaterial *)p_vBodyMaterial;
    GLI_vDoTransparentTextureSelectionForSpritegen();
    GLI_v_StartDrawingRain(p_stVpt);
    GLI_fn_vGetInvSpriteGenCamera(p_stVpt, &stInvCamera);
    stSide.xX = stInvCamera.stTransformMatrix.stCol_0.xX * xSizeX;
    stSide.xY = stInvCamera.stTransformMatrix.stCol_0.xY * xSizeX;
    stSide.xZ = stInvCamera.stTransformMatrix.stCol_0.xZ * xSizeX;
    stUp.xX = stInvCamera.stTransformMatrix.stCol_1.xX * xSizeY;
    stUp.xY = stInvCamera.stTransformMatrix.stCol_1.xY * xSizeY;
    stUp.xZ = stInvCamera.stTransformMatrix.stCol_1.xZ * xSizeY;
    /* corps */
    for (p_stBee = d_stBees, lCount = lNb; lCount != 0; lCount--, p_stBee++) {
        if (p_stBee->ulHidden == 0)
            GLI_fn_vPutSpriteGenQuad(&p_stBee->stPosition, &stSide, &stUp, GLI_C_ulOpaqueWhite);
        GLI_fn_vFlushRainQuadsIfFull(GLI_C_ulRainFlushVertices);
    }
    GLI_fn_hEndRainQuads();
    GLI_fn_hEndRainQuads();

    /* ailes */
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = (GLI_tdstMaterial *)p_vWingMaterial;
    GLI_vDoTransparentTextureSelectionForSpritegen();
    GLI_v_StartDrawingRain(p_stVpt);
    xFlapMin = -1.0f * xSizeX;
    xWingSpread = 3.0f * xSizeX;
    xFlapSpan = xSizeX - xFlapMin;
    for (p_stBee = d_stBees, lCount = lNb; lCount != 0; lCount--, p_stBee++) {
        if (p_stBee->ulHidden == 0) {
            float xDX = p_stBee->stSpeed.xX, xDY = p_stBee->stSpeed.xY, xDZ = p_stBee->stSpeed.xZ;
            float xNX, xNY, xNZ, xFlap;
            float a3_xA[3], a3_xB[3], a3_xC[3], a3_xD[3];
            float xWX, xWY, xWZ;

            /* N = D ^ (0, 0, −1), produit écrit comme l'original (fusions avec les composantes nulles) */
            xNZ = R3_FMS(xDX, 0.0f, xDY * 0.0f);
            xNX = R3_FMS(xDY, -1.0f, xDZ * 0.0f);
            xNY = -R3_FMS(xDX, -1.0f, xDZ * 0.0f);
            xFlap = xFlapMin + xFlapSpan * (float)rand() / GLI_C_xBeeRandMax;
            xNX = xNX * xWingSpread;
            xNY = xNY * xWingSpread;
            xNZ = xNZ * xWingSpread;
            xWX = p_stBee->stWingAxis.xX * xSizeX;
            xWY = p_stBee->stWingAxis.xY * xSizeX;
            xWZ = p_stBee->stWingAxis.xZ * xSizeX;
            /* A = P − W, B = P + W */
            a3_xA[0] = p_stBee->stPosition.xX - xWX;
            a3_xA[1] = p_stBee->stPosition.xY - xWY;
            a3_xA[2] = p_stBee->stPosition.xZ - xWZ;
            a3_xB[0] = p_stBee->stPosition.xX + xWX;
            a3_xB[1] = p_stBee->stPosition.xY + xWY;
            a3_xB[2] = p_stBee->stPosition.xZ + xWZ;
            /* première aile : du côté +N */
            a3_xC[0] = xNX + a3_xB[0];
            a3_xC[1] = xNY + a3_xB[1];
            a3_xC[2] = xFlap + (xNZ + a3_xB[2]);
            a3_xD[0] = xNX + a3_xA[0];
            a3_xD[1] = xNY + a3_xA[1];
            a3_xD[2] = xFlap + (xNZ + a3_xA[2]);
            GLI_fn_vPutRainQuad(a3_xA, a3_xB, a3_xC, a3_xD, GLI_C_ulOpaqueWhite);
            /* seconde aile : du côté −N */
            a3_xC[0] = a3_xB[0] - xNX;
            a3_xC[1] = a3_xB[1] - xNY;
            a3_xC[2] = xFlap + (a3_xB[2] - xNZ);
            a3_xD[0] = a3_xA[0] - xNX;
            a3_xD[1] = a3_xA[1] - xNY;
            a3_xD[2] = xFlap + (a3_xA[2] - xNZ);
            GLI_fn_vPutRainQuad(a3_xA, a3_xB, a3_xC, a3_xD, GLI_C_ulOpaqueWhite);
        }
        GLI_fn_vFlushRainQuadsIfFull(GLI_C_ulBeeFlushVertices);
    }
    GLI_fn_hEndRainQuads();
    GLI_fn_hEndRainQuads();
}

/* ==== Quad du monde ====================================================================================== */

#define GLI_C_ulDrawMaskWorldQuad 0xFFFFFBFFu   /* -1025 : masque de dessin (comme les rubans Toby) */
#define GLI_C_xAlphaToByte 255.0f

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature. */
static ubiU32 GLI_fn_ulFloatToU32(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* Sommet k du quad en cours du tampon 3D (tampon et compte relus à chaque accès, comme l'original) */
#define GLI_M_stVB3DQuadVertex(k) (GLI_g_d_stVB3D[GLI_g_lNbVerticesInVB3D + (k)])

/* 0x10c090 : quad du monde A, B, C, D (positions recopiées telles quelles) écrit dans le tampon 3D, blanc avec
 * l'alpha global, coordonnées de texture (xU1, xV1) (xU2, xV1) (xU2, xV2) (xU1, xV2) ; matériau p_vMaterial (son
 * type pris le temps de l'écriture au masque des quads, puis mis au masque de dessin précédent). Le dessin se
 * fait plus tard (GLI_vEndWorldSprites). */
void GLI_vDrawWorldQuadWithUVs(GLD_tdstViewportAttributes *p_stVpt, float *p_xA, float *p_xB, float *p_xC,
                               float *p_xD, float xU1, float xV1, float xU2, float xV2, void *p_vMaterial)
{
    ubiU32 ulSavedMask = GLI_BIG_GLOBALS->ulDrawMask;
    ubiU32 ulColor;

    (void)p_stVpt;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = (GLI_tdstMaterial *)p_vMaterial;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->xMaterialType = GLI_C_ulDrawMaskWorldQuad;
    GLI_BIG_GLOBALS->ulDrawMask = GLI_C_ulDrawMaskWorldQuad;
    GLI_BIG_GLOBALS->ulCurrentDrawMask = GLI_C_ulDrawMaskWorldQuad;
    M_LockVB3DOpt(4);
    R3_MemMove(&GLI_M_stVB3DQuadVertex(0), p_xA, 3 * sizeof(float));
    R3_MemMove(&GLI_M_stVB3DQuadVertex(1), p_xB, 3 * sizeof(float));
    R3_MemMove(&GLI_M_stVB3DQuadVertex(2), p_xC, 3 * sizeof(float));
    R3_MemMove(&GLI_M_stVB3DQuadVertex(3), p_xD, 3 * sizeof(float));
    ulColor = (GLI_fn_ulFloatToU32(GLI_C_xAlphaToByte * GLI_BIG_GLOBALS->xGlobalAlpha) << 24) | 0x00FFFFFFu;
    GLI_M_stVB3DQuadVertex(3).ulColor = ulColor;
    GLI_M_stVB3DQuadVertex(2).ulColor = ulColor;
    GLI_M_stVB3DQuadVertex(1).ulColor = ulColor;
    GLI_M_stVB3DQuadVertex(0).ulColor = ulColor;
    GLI_M_stVB3DQuadVertex(0).fU = xU1;
    GLI_M_stVB3DQuadVertex(1).fU = xU2;
    GLI_M_stVB3DQuadVertex(2).fU = xU2;
    GLI_M_stVB3DQuadVertex(3).fU = xU1;
    GLI_M_stVB3DQuadVertex(0).fV = xV1;
    GLI_M_stVB3DQuadVertex(1).fV = xV1;
    GLI_M_stVB3DQuadVertex(2).fV = xV2;
    GLI_M_stVB3DQuadVertex(3).fV = xV2;
    GLI_g_lNbVerticesInVB3D += 4;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->xMaterialType = ulSavedMask;
}

/* ==== Lumières d'un objet ================================================================================ */

#define GLI_C_lMaxLightsForObject 50            /* place des drapeaux locaux sur la pile de l'original (non bornée) */
#define GLI_C_ucLightedByObject 0x02            /* ucObjectLighted : la lumière éclaire les objets (supposé) */
#define GLI_C_ulReflectionAllLights 0x40u       /* ulReflectionType : lumières même inactives pour le perso (supposé) */
#define GLI_C_ucAmbientAlphaAndColor 0          /* ucIsAlpha d'une lumière ambiante : alpha et couleur */
#define GLI_C_ucAmbientAlphaOnly 1
#define GLI_C_ucAmbientColorOnly 2
#define GLI_C_ucIsAlphaNoAlpha 2                /* ucIsAlpha : l'alpha de la lumière n'est pas atténué */
#define GLI_C_lLightTypeCharacterOnly 8         /* sphérique, ignorée quand on envoie un personnage (supposé) */
#define GLI_C_xAmbientHalf 0.5f                 /* part d'une ambiante appliquée à un personnage */

ACP_tdxBool GLI_bIsObjectIntersectWithHotSpotLight(GLI_tdstLight *p_stLight);

/* Couleur ARGB (alpha 0xFF) des trois composantes déjà mises sur 0..255 (octets de poids faible gardés) */
static ubiU32 GLI_fn_ulAmbientARGB(float xR, float xG, float xB)
{
    ubiS32 lB = R3_FloatToS32(xB), lR = R3_FloatToS32(xR), lG = R3_FloatToS32(xG);

    return ((ubiU32)lB & 0xFFu) | (0xFF000000u | (((ubiU32)lR << 16) & 0x00FF0000u) | (((ubiU32)lG << 8) & 0xFF00u));
}

/* Lumière allumée, valide (et, si bCheckActivity, active pour le personnage) */
static ACP_tdxBool GLI_fn_bLightIsOn(GLI_tdstLight *p_stLight)
{
    return p_stLight->b_lOnOff != 0 && p_stLight->bValid != 0;
}

/* 0x101bf0 : lumières de l'objet courant mises dans le jeu de lumières du pilote : centre et rayon de l'objet dans
 * le monde ; les lumières sphériques actives qui l'éclairent sont changées en lumières parallèles (direction
 * lumière -> objet, couleur atténuée par la distance) ou en ambiantes si « bIsPainting » ; les ambiantes s'ajoutent
 * dans stLightsAmbientColor ; puis chaque type est envoyé au pilote (sphérique : si l'objet est à portée ; type 7 :
 * couleur atténuée dans stBackgroundColor ; hot spot : si l'objet est dans le cône). Une ambiante négative est
 * répartie sur les lumières changées. Ambiante transmise (blanche en mode contour) bornée à 1. */
void GLI_vSendObjectToLights(GLI_tdstLight **d_p_stLights, GEO_tdstGeometricObject *p_stObj, ubiS32 lNbLights,
                             ubiS32 lUnused)
{
    ubiS32 a_bChanged[GLI_C_lMaxLightsForObject];   /* sic : lNbLights n'est pas borné */
    GEO_tdstColor *p_stAmbient = &GLI_BIG_GLOBALS->stLightsAmbientColor;
    ACP_tdxBool bAllLights = (p_stObj->ulReflectionType & GLI_C_ulReflectionAllLights) == GLI_C_ulReflectionAllLights;
    ACP_tdxBool bHasAmbient = 0;
    ubiU32 ulNbChanged = 0;
    GLI_tdstInternalGlobalValues *p_stBig;
    MTH_tdxReal xMaxScale;
    ubiS32 i;

    (void)lUnused;
    MAT_fn_vApplyOnVertex(&GLI_BIG_GLOBALS->stCurrentObjectCenter, GLI_BIG_GLOBALS->p_stCurrentMatrix,
                          &GLI_BIG_GLOBALS->p_stCurrentObject->stBoundingSphereCenter);
    p_stBig = GLI_BIG_GLOBALS;
    xMaxScale = MAT_fn_xGetMaxScale(p_stBig->p_stCurrentMatrix);
    p_stBig->xCurrentObjectRadius = p_stBig->p_stCurrentObject->xBoundingSphereRadius * xMaxScale;
    GLI_BIG_GLOBALS->ulRenderFlags = 0;
    p_stAmbient->xR = 0.0f;
    p_stAmbient->xG = 0.0f;
    p_stAmbient->xB = 0.0f;
    p_stAmbient->xA = 1.0f;

    /* lumières sphériques actives changées en parallèles (ou ambiantes) */
    for (i = 0; i < lNbLights; i++) {
        GLI_tdstLight *p_stLight = d_p_stLights[i];

        a_bChanged[i] = 0;
        if (!GLI_fn_bLightIsOn(p_stLight) || GLI_g_a_ucLightActivityForChar[i] == 0 ||
            (p_stLight->ucObjectLighted & GLI_C_ucLightedByObject) != GLI_C_ucLightedByObject)
            continue;
        if (p_stLight->lTypeOfLight == GLI_C_lSphericalLight) {
            MTH_tdxReal xNear2 = p_stLight->xNear * p_stLight->xNear;
            MTH_tdxReal xFar2 = p_stLight->xFar * p_stLight->xFar;
            MTH3D_tdstVector stLightPos;
            MTH_tdxReal xDX, xDY, xDZ, xInvRange, xDist2, xFactor;

            stLightPos.xX = p_stLight->stMatrix.stTransformMatrix.stCol_3.xX;
            stLightPos.xY = p_stLight->stMatrix.stTransformMatrix.stCol_3.xY;
            stLightPos.xZ = p_stLight->stMatrix.stTransformMatrix.stCol_3.xZ;
            p_stBig = GLI_BIG_GLOBALS;
            xDX = p_stBig->stCurrentObjectCenter.xX - stLightPos.xX;
            xDY = p_stBig->stCurrentObjectCenter.xY - stLightPos.xY;
            xDZ = p_stBig->stCurrentObjectCenter.xZ - stLightPos.xZ;
            if (xNear2 == xFar2)
                xInvRange = 1.0f;
            else
                xInvRange = 1.0f / (xFar2 - xNear2);
            xFactor = MAT_fn_xGetMaxScale(p_stBig->p_stCurrentMatrix);
            xDist2 = xDX * xDX;
            if (!(xDist2 < xFar2))
                continue;
            xDist2 = R3_FMA(xDY, xDY, xDist2);
            if (!(xDist2 < xFar2))
                continue;
            xDist2 = R3_FMA(xDZ, xDZ, xDist2);
            if (xDist2 < xNear2) {
                /* en deçà de xNear : facteur = échelle maximale de la matrice de l'objet, 1 au centre exact */
                if (0.0f == xDist2)
                    xFactor = 1.0f;
            } else {
                /* entre xNear et xFar : échelle × (xFar² − d²) / (xFar² − xNear²) */
                if (!(xDist2 < xFar2))
                    continue;
                xFactor = xFactor * (xInvRange * (xFar2 - xDist2));
            }
            d_p_stLights[i]->stColor.xR = d_p_stLights[i]->stColor.xR * xFactor;
            d_p_stLights[i]->stColor.xG = d_p_stLights[i]->stColor.xG * xFactor;
            d_p_stLights[i]->stColor.xB = d_p_stLights[i]->stColor.xB * xFactor;
            if (d_p_stLights[i]->ucIsAlpha != GLI_C_ucIsAlphaNoAlpha)
                d_p_stLights[i]->stColor.xA = d_p_stLights[i]->stColor.xA * xFactor;
            p_stLight = d_p_stLights[i];
            if (p_stLight->bIsPainting != 0) {
                p_stLight->lTypeOfLight = GLI_C_lAmbientLight;
                a_bChanged[i] = 0;
                d_p_stLights[i]->bIsPainting = 0;
            } else {
                ulNbChanged++;
                p_stLight->lTypeOfLight = GLI_C_lParallelLight;
                a_bChanged[i] = 1;
                d_p_stLights[i]->stMatrix.stTransformMatrix.stCol_2.xX = xDX;
                d_p_stLights[i]->stMatrix.stTransformMatrix.stCol_2.xY = xDY;
                d_p_stLights[i]->stMatrix.stTransformMatrix.stCol_2.xZ = xDZ;
            }
        } else if (p_stLight->lTypeOfLight != GLI_C_lAmbientLight) {
            a_bChanged[i] = 1;
            ulNbChanged++;
        }
    }

    /* envoi au pilote */
    GLI_DRV_vBeginNewLightSet();
    for (i = 0; i < lNbLights; i++) {
        GLI_tdstLight *p_stLight = d_p_stLights[i];

        if (!GLI_fn_bLightIsOn(p_stLight))
            continue;
        if (GLI_g_a_ucLightActivityForChar[i] == 0 && !bAllLights)
            continue;
        switch (p_stLight->lTypeOfLight) {
        case GLI_C_lAmbientLight:
            bHasAmbient = 1;
            switch (p_stLight->ucIsAlpha) {
            case GLI_C_ucAmbientAlphaOnly:
                p_stAmbient->xA = p_stAmbient->xA + p_stLight->stColor.xA;
                continue;
            case GLI_C_ucAmbientAlphaAndColor:
                p_stAmbient->xA = p_stAmbient->xA + p_stLight->stColor.xA;
                break;
            case GLI_C_ucAmbientColorOnly:
                break;
            default:
                continue;
            }
            if (GLI_GetSendingACharacter()) {
                p_stAmbient->xR = R3_FMA(GLI_C_xAmbientHalf, p_stLight->stColor.xR, p_stAmbient->xR);
                p_stAmbient->xG = R3_FMA(GLI_C_xAmbientHalf, p_stLight->stColor.xG, p_stAmbient->xG);
                p_stAmbient->xB = R3_FMA(GLI_C_xAmbientHalf, p_stLight->stColor.xB, p_stAmbient->xB);
            } else {
                p_stAmbient->xR = p_stAmbient->xR + p_stLight->stColor.xR;
                p_stAmbient->xG = p_stAmbient->xG + p_stLight->stColor.xG;
                p_stAmbient->xB = p_stAmbient->xB + p_stLight->stColor.xB;
            }
            break;
        case GLI_C_lLightTypeCharacterOnly:
            if (GLI_GetSendingACharacter())
                break;
            /* fallthrough */
        case GLI_C_lSphericalLight: {
            /* à portée : l'objet n'est pas au-delà de xFar ; le test de xNear ne change pas le résultat (masque
             * réduit de 15 à 3) */
            ubiS32 lMask = 15;
            MTH_tdxReal xRadius;

            p_stBig = GLI_BIG_GLOBALS;
            p_stLight = d_p_stLights[i];
            if (0.0f != p_stBig->xCurrentObjectRadius) {
                MTH_tdxReal xDX = p_stLight->stMatrix.stTransformMatrix.stCol_3.xX - p_stBig->stCurrentObjectCenter.xX;
                MTH_tdxReal xDY = p_stLight->stMatrix.stTransformMatrix.stCol_3.xY - p_stBig->stCurrentObjectCenter.xY;
                MTH_tdxReal xDZ = p_stLight->stMatrix.stTransformMatrix.stCol_3.xZ - p_stBig->stCurrentObjectCenter.xZ;
                MTH_tdxReal xDist = (MTH_tdxReal)sqrt(xDZ * xDZ + (xDX * xDX + xDY * xDY));

                xRadius = GLI_BIG_GLOBALS->xCurrentObjectRadius;
                if (xDist - xRadius > p_stLight->xFar)
                    lMask = 0;
                else if (xDist + xRadius < p_stLight->xNear)
                    lMask &= 3;
            }
            if (lMask != 0)
                GLI_DX8_vAddLightInCurrentLightSet(d_p_stLights[i]);
            break;
        }
        case GLI_C_lParallelLight:
            GLI_DX8_vAddLightInCurrentLightSet(p_stLight);
            break;
        case GLI_C_lSphericalLightBis: {
            MTH_tdxReal xAtt = GLI_fGetAttenuationFromSphericalLight(p_stLight, p_stObj);

            if (0.0f == xAtt)
                break;
            d_p_stLights[i]->stBackgroundColor.xR = d_p_stLights[i]->stColor.xR * xAtt;
            d_p_stLights[i]->stBackgroundColor.xG = d_p_stLights[i]->stColor.xG * xAtt;
            d_p_stLights[i]->stBackgroundColor.xB = d_p_stLights[i]->stColor.xB * xAtt;
            d_p_stLights[i]->stBackgroundColor.xA = d_p_stLights[i]->stColor.xA * xAtt;
            GLI_DX8_vAddLightInCurrentLightSet(d_p_stLights[i]);
            break;
        }
        case GLI_C_lHotLight:
            if (GLI_bIsObjectIntersectWithHotSpotLight(p_stLight) != 0)
                GLI_DX8_vAddLightInCurrentLightSet(d_p_stLights[i]);
            break;
        default:
            break;
        }
    }

    /* ambiante */
    if (GLI_g_ucOutlineMode != 0) {
        GLI_DX8_vSetAmbientInCurrentLightSet(GLI_fn_ulAmbientARGB(GLI_C_xAlphaToByte, GLI_C_xAlphaToByte,
                                                                  GLI_C_xAlphaToByte));
        return;
    }
    if (!bHasAmbient)
        return;
    if (ulNbChanged != 0 && (p_stAmbient->xR < 0.0f || p_stAmbient->xG < 0.0f || p_stAmbient->xB < 0.0f)) {
        /* ambiante négative : répartie à parts égales sur les lumières changées ou envoyées telles quelles */
        MTH_tdxReal xShare = 1.0f / (MTH_tdxReal)ulNbChanged;
        MTH_tdxReal xR = p_stAmbient->xR, xG = p_stAmbient->xG, xB = p_stAmbient->xB, xA = p_stAmbient->xA;

        p_stAmbient->xB = 0.0f;
        p_stAmbient->xG = 0.0f;
        p_stAmbient->xR = 0.0f;
        p_stAmbient->xA = 1.0f;
        xR = xR * xShare;
        xG = xG * xShare;
        xB = xB * xShare;
        xA = xA * xShare;
        for (i = 0; i < lNbLights; i++) {
            if (!GLI_fn_bLightIsOn(d_p_stLights[i]) || GLI_g_a_ucLightActivityForChar[i] == 0 || a_bChanged[i] == 0)
                continue;
            d_p_stLights[i]->stColor.xR = d_p_stLights[i]->stColor.xR + xR;
            d_p_stLights[i]->stColor.xG = d_p_stLights[i]->stColor.xG + xG;
            d_p_stLights[i]->stColor.xB = d_p_stLights[i]->stColor.xB + xB;
            d_p_stLights[i]->stColor.xA = d_p_stLights[i]->stColor.xA + xA;
        }
    }
    {
        MTH_tdxReal xG = p_stAmbient->xG < 1.0f ? p_stAmbient->xG : 1.0f;
        MTH_tdxReal xR = p_stAmbient->xR < 1.0f ? p_stAmbient->xR : 1.0f;
        MTH_tdxReal xB = p_stAmbient->xB < 1.0f ? p_stAmbient->xB : 1.0f;

        GLI_DX8_vSetAmbientInCurrentLightSet(GLI_fn_ulAmbientARGB(GLI_C_xAlphaToByte * xR, GLI_C_xAlphaToByte * xG,
                                                                  GLI_C_xAlphaToByte * xB));
    }
}

/* ==== Éclair ============================================================================================= */

#define GLI_C_lLightningSegments 7              /* segments de l'éclair */
#define GLI_C_xLightningAmplitude 0.071428575f  /* écart latéral : longueur / 14 */
#define GLI_C_xLightningGlowAlpha 0.1f          /* opacité du second quad (lueur) par rapport au premier */

/* Écart aléatoire xMin + xSpan × rand / RAND_MAX */
static float GLI_fn_xRandomOffset(float xMin, float xSpan)
{
    return xMin + xSpan * (float)rand() / GLI_C_xBeeRandMax;
}

/* Coordonnées de texture des quads de l'éclair : (0,0), (1,0), (1,1), (0,1) */
static const float GLI_a8_xLightningQuadUV[8] = { 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f };

/* Quad d'un segment de l'éclair, de largeur GLI_g_stSpriteGenSide (relu à chaque composante, comme l'original) :
 * P − S, P + S, Q + S, Q − S */
static void GLI_fn_vPutLightningQuad(const MTH3D_tdstVector *p_stP, const MTH3D_tdstVector *p_stQ, ubiU32 ulColorP,
                                     ubiU32 ulColorQ)
{
    float a3_xA[3], a3_xB[3], a3_xC[3], a3_xD[3];

    a3_xA[0] = p_stP->xX - GLI_g_stSpriteGenSide.xX;
    a3_xA[1] = p_stP->xY - GLI_g_stSpriteGenSide.xY;
    a3_xA[2] = p_stP->xZ - GLI_g_stSpriteGenSide.xZ;
    a3_xB[0] = p_stP->xX + GLI_g_stSpriteGenSide.xX;
    a3_xB[1] = p_stP->xY + GLI_g_stSpriteGenSide.xY;
    a3_xB[2] = p_stP->xZ + GLI_g_stSpriteGenSide.xZ;
    a3_xC[0] = p_stQ->xX + GLI_g_stSpriteGenSide.xX;
    a3_xC[1] = p_stQ->xY + GLI_g_stSpriteGenSide.xY;
    a3_xC[2] = p_stQ->xZ + GLI_g_stSpriteGenSide.xZ;
    a3_xD[0] = p_stQ->xX - GLI_g_stSpriteGenSide.xX;
    a3_xD[1] = p_stQ->xY - GLI_g_stSpriteGenSide.xY;
    a3_xD[2] = p_stQ->xZ - GLI_g_stSpriteGenSide.xZ;
    GLI_fn_vPutRainQuadEx(a3_xA, a3_xB, a3_xC, a3_xD, ulColorP, ulColorQ, GLI_a8_xLightningQuadUV);
}

/* 0x110880 : éclair de p_stEnd à p_stStart en sept segments (quads de largeur xSize face à la caméra, matrice monde
 * identité) dans le tampon de la pluie ; les six points intermédiaires sont écartés au hasard en X et Y de ±L/14
 * (L = longueur). Opacité tirée au hasard (aussi mise en alpha global) ; à chaque coude, un second quad plus pâle
 * (lueur) vers un point écarté de plus. Rend le résultat du dernier appel Direct3D (que l'appelant d'origine
 * transmet). */
ubiU32 GLI_v_DisplayLightning(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stStart,
                              MTH3D_tdstVector *p_stEnd, void *p_vMaterial, float xSize)
{
    GLI_tdstD3DMatrix stIdentity = { { { 1.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f, 0.0f },
                                       { 0.0f, 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 1.0f } } };
    MAT_tdstTransformation stInvCamera;
    MTH3D_tdstVector stDelta, stStep, stPrev, stCur, stNext, stDir, stGlow;
    GLI_tdstCamera *p_stCam;
    DX8_HRESULT hResult;
    float xAmplitude, xLength, xInv, xAlpha, xMin, xSpan, xGlowMin, xGlowSpanXY, xGlowSpanZ;
    ubiU32 ulColor, ulGlowColor;
    ubiS32 i;

    hResult = IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_WORLD, &stIdentity);
    if (hResult < 0)
        return (ubiU32)hResult;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = (GLI_tdstMaterial *)p_vMaterial;
    GLI_vDoTransparentTextureSelectionForSpritegen();
    GLI_fn_vCreateRainBuffers();
    if (GLI_g_p_stRainVertexBuffer == NULL) {
        GLI_g_p_ucRainVertices = NULL;
        return 0;
    }
    hResult = IDirect3DVertexBuffer8_Lock(GLI_g_p_stRainVertexBuffer, 0, 0, &GLI_g_p_ucRainVertices,
                                          D3DLOCK_DISCARD);
    if (hResult < 0) {
        GLI_g_p_ucRainVertices = NULL;
        return (ubiU32)hResult;
    }
    GLI_g_p_ucRainCurrentVertex = GLI_g_p_ucRainVertices;

    /* pas d'un segment, écart latéral */
    stDelta.xX = p_stStart->xX - p_stEnd->xX;
    stDelta.xY = p_stStart->xY - p_stEnd->xY;
    stDelta.xZ = p_stStart->xZ - p_stEnd->xZ;
    stStep.xX = stDelta.xX / (float)GLI_C_lLightningSegments;
    stStep.xY = stDelta.xY / (float)GLI_C_lLightningSegments;
    stStep.xZ = stDelta.xZ / (float)GLI_C_lLightningSegments;
    xAmplitude = (float)sqrt(stDelta.xZ * stDelta.xZ + (stDelta.xX * stDelta.xX + stDelta.xY * stDelta.xY));
    xAmplitude = xAmplitude * GLI_C_xLightningAmplitude;
    /* direction normée (calculée par l'original, inutilisée) */
    xLength = (float)sqrt(stDelta.xZ * stDelta.xZ + (stDelta.xX * stDelta.xX + stDelta.xY * stDelta.xY));
    xInv = 1.0f / xLength;
    p_stCam = p_stVpt->p_vSpecificToXD->p_stCam;
    GLI_g_p_stSpriteGenCamera = p_stCam;
    stDelta.xX = stDelta.xX * xInv;
    stDelta.xY = xInv * stDelta.xY;
    stDelta.xZ = xInv * stDelta.xZ;
    MAT_fn_vInvert(&stInvCamera, &p_stCam->stMatrix);
    stPrev = *p_stEnd;
    stCur = *p_stEnd;

    /* opacité et bornes des écarts */
    xAlpha = GLI_C_xAlphaToByte * (float)rand() / GLI_C_xBeeRandMax;
    xMin = -xAmplitude;
    xSpan = xAmplitude + xAmplitude;
    xGlowMin = 2.0f * xMin;
    xGlowSpanZ = xMin - xGlowMin;
    xGlowSpanXY = 2.0f * xAmplitude - xGlowMin;
    GLI_BIG_GLOBALS->xGlobalAlpha = xAlpha / GLI_C_xAlphaToByte;
    ulColor = ((ubiU32)R3_FloatToS32(xAlpha) << 24) | 0x00FFFFFFu;
    ulGlowColor = ((ubiU32)R3_FloatToS32(GLI_C_xLightningGlowAlpha * xAlpha) << 24) | 0x00FFFFFFu;

    for (i = 0; i < GLI_C_lLightningSegments; i++) {
        stNext.xX = stCur.xX + stStep.xX;
        stNext.xY = stCur.xY + stStep.xY;
        stNext.xZ = stCur.xZ + stStep.xZ;
        stCur = stNext;
        if (i != GLI_C_lLightningSegments - 1) {
            stNext.xX = stNext.xX + GLI_fn_xRandomOffset(xMin, xSpan);
            stNext.xY = stNext.xY + GLI_fn_xRandomOffset(xMin, xSpan);
        }
        stDir.xX = stNext.xX - stPrev.xX;
        stDir.xY = stNext.xY - stPrev.xY;
        stDir.xZ = stNext.xZ - stPrev.xZ;
        xInv = 1.0f / (float)sqrt(stDir.xZ * stDir.xZ + (stDir.xX * stDir.xX + stDir.xY * stDir.xY));
        stDir.xX = stDir.xX * xInv;
        stDir.xY = xInv * stDir.xY;
        stDir.xZ = xInv * stDir.xZ;
        /* troisième réel ignoré par l'appelée (l'original y laisse la composante Y de la direction) */
        GLI_v_CalculateVectorsFor3DRain(&stInvCamera, &stDir.xX, xSize, 1.0f, stDir.xY);
        GLI_fn_vPutLightningQuad(&stPrev, &stNext, ulColor, ulColor);
        if (i != GLI_C_lLightningSegments - 1) {
            /* lueur : du coude vers un point encore écarté (X, Y et Z) */
            stGlow = stNext;
            stGlow.xX = stGlow.xX + GLI_fn_xRandomOffset(xGlowMin, xGlowSpanXY);
            stGlow.xY = stGlow.xY + GLI_fn_xRandomOffset(xGlowMin, xGlowSpanXY);
            stGlow.xZ = stGlow.xZ + GLI_fn_xRandomOffset(xGlowMin, xGlowSpanZ);
            GLI_fn_vPutLightningQuad(&stNext, &stGlow, ulColor, ulGlowColor);
        }
        stPrev = stNext;
        GLI_fn_vFlushRainQuadsIfFull(GLI_C_ulBeeFlushVertices);
    }
    return (ubiU32)GLI_fn_hEndRainQuads();
}

/* ==== Jeu de lumières transmis à Direct3D ================================================================ */

/* D3DMATERIAL8 */
typedef struct GLI_tdstD3DMaterial_ {
    GEO_tdstColor stDiffuse;                 /* +0x00 */
    GEO_tdstColor stAmbient;                 /* +0x10 */
    GEO_tdstColor stSpecular;                /* +0x20 */
    GEO_tdstColor stEmissive;                /* +0x30 */
    MTH_tdxReal xPower;                      /* +0x40 */
} GLI_tdstD3DMaterial;
R3_CHECK_OFFSET(GLI_tdstD3DMaterial, xPower, 0x40);

/* D3DLIGHT8 */
typedef struct GLI_tdstD3DLight_ {
    ubiU32 eType;                            /* +0x00 GLI_C_ulD3DLight… */
    GEO_tdstColor stDiffuse;                 /* +0x04 */
    GEO_tdstColor stSpecular;                /* +0x14 */
    GEO_tdstColor stAmbient;                 /* +0x24 */
    MTH3D_tdstVector stPosition;             /* +0x34 */
    MTH3D_tdstVector stDirection;            /* +0x40 */
    MTH_tdxReal xRange;                      /* +0x4c */
    MTH_tdxReal xFalloff;                    /* +0x50 */
    MTH_tdxReal xAttenuation0;               /* +0x54 */
    MTH_tdxReal xAttenuation1;               /* +0x58 */
    MTH_tdxReal xAttenuation2;               /* +0x5c */
    MTH_tdxReal xTheta;                      /* +0x60 */
    MTH_tdxReal xPhi;                        /* +0x64 */
} GLI_tdstD3DLight;
R3_CHECK_OFFSET(GLI_tdstD3DLight, stPosition, 0x34);
R3_CHECK_OFFSET(GLI_tdstD3DLight, xPhi, 0x64);

#define GLI_C_ulD3DLightPoint 1
#define GLI_C_ulD3DLightSpot 2
#define GLI_C_ulD3DLightDirectional 3
#define GLI_C_ulD3DMaterialSourceMaterial 0     /* D3DMCS_MATERIAL */
#define GLI_C_ulD3DMaterialSourceColor1 1       /* D3DMCS_COLOR1 : couleur des sommets */
#define GLI_C_xOutlineDiffuse 0.2f              /* diffuse du matériau en mode contour */
#define GLI_C_xOutlineEmissiveScale 0.0039f     /* octet de GLI_g_ulOutlineColor -> émissive (≈ 1/255) */
#define GLI_C_xCharacterDiffuseScale 0.75f      /* personnage, élément multitexture « personnages » */
#define GLI_C_xCharacterScale 0.5f              /* personnage : couleurs réduites de moitié */
#define GLI_C_xPointAttenuationScale 9.0f       /* lumière sphérique : atténuation 1 = 9 / xFar */
#define GLI_C_xCharPointRangeScale 1.5f         /* lumière de type 8 : portée 1,5 × xFar */
#define GLI_C_xCharPointAttenuationScale 10.0f  /* lumière de type 8 : atténuation 2 = 10 / xFar */
#define GLI_C_xFloatMax 0x1.fffffep+127f        /* __float_max de la bibliothèque C (FLT_MAX) */

extern GLI_tdstD3DMaterial GLI_DX8_g_stMaterial;
extern MTH3D_tdstVector GLI_g_stCharacterLightColor;
extern ubiU8 GLI_g_bWorldSpritesInDrawing;

/* Couleur ARGB d'une couleur réelle (composantes × 255, conversion non signée de la bibliothèque) */
static ubiU32 GLI_fn_ulColorToARGB(const GEO_tdstColor *p_stColor)
{
    ubiU32 ulR = GLI_fn_ulFloatToU32(GLI_C_xAlphaToByte * p_stColor->xR);
    ubiU32 ulA = GLI_fn_ulFloatToU32(GLI_C_xAlphaToByte * p_stColor->xA);
    ubiU32 ulG = GLI_fn_ulFloatToU32(GLI_C_xAlphaToByte * p_stColor->xG);
    ubiU32 ulB = GLI_fn_ulFloatToU32(GLI_C_xAlphaToByte * p_stColor->xB);

    return (ulB & 0xFFu) | ((ulG << 8) & 0xFF00u) | ((ulA << 24) | ((ulR << 16) & 0x00FF0000u));
}

/* État de rendu mémorisé *p_ulCached mis à ulValue (appel au pilote seulement s'il change) */
static void GLI_fn_vSetCachedRenderState(ubiU32 *p_ulCached, ubiU32 eState, ubiU32 ulValue)
{
    if (*p_ulCached != ulValue) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, eState, ulValue);
        *p_ulCached = ulValue;
    }
}

/* Mode multitexture du premier élément « triangles indexés » de l'objet courant (0 s'il n'y en a pas). Sic : le
 * type de l'élément est lu avant la vérification du rang (une case au-delà de la table quand aucun ne convient). */
static ubiU32 GLI_fn_ulFirstIndexedTrianglesMode(void)
{
    GLI_tdstInternalGlobalValues *p_stBig = GLI_BIG_GLOBALS;
    GEO_tdstGeometricObject *p_stObj = p_stBig->p_stCurrentObject;
    ubiS16 *p_xType = p_stObj->d_xListOfElementsTypes;
    ubiS16 xElem = 0;

    while (*p_xType != GEO_C_xElementIndexedTriangles && xElem < p_stBig->p_stCurrentObject->xNbElements) {
        p_xType++;
        xElem++;
    }
    if (xElem < p_stObj->xNbElements)
        return ((GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[xElem])->ulMultiTextureMode;
    return GLI_C_ulMultiTextureNone;
}

/* 0x115b80 : transmet au pilote le jeu de lumières courant : masques de dessin, matériau Direct3D (diffuse et
 * émissive du matériau courant, blanc sans émissive pour un objet à éclairage précalculé ou un sprite du monde,
 * gris et couleur de contour en mode contour, réduites pour un personnage, alpha du jeu), éclairage coupé ou mis,
 * source des couleurs (sommets si éclairage précalculé), ambiante, puis lumières Direct3D (ponctuelles, spots,
 * directionnelles ; ambiantes « bIsPainting ») ; les lumières en trop du jeu précédent sont éteintes. */
void GLI_DX8_vUseCurrentLightSet(void)
{
    ubiU8 bSendingCharacter = GLI_g_bSendingACharacter;
    GLI_tdstLightSet *p_stSet = GLI_BIG_GLOBALS->p_stZList->p_stCurrentLightSet;
    GLI_tdstD3DMaterial *p_stMat = &GLI_DX8_g_stMaterial;
    GLI_tdstDX8RenderStates *p_stRS = &GLI_DX8_g_stRenderStates;
    GLI_tdstD3DLight stLight;
    ubiU32 ulSet, ulD3DLight;

    GLI_BIG_GLOBALS->ulDrawMask = p_stSet->ulDrawMask;
    GLI_BIG_GLOBALS->ulCurrentDrawMask = p_stSet->ulDrawMask & GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->xMaterialType;

    /* matériau */
    if (GLI_g_p_stRLIForNextObject != NULL || GLI_g_bWorldSpritesInDrawing != 0) {
        p_stMat->stDiffuse.xR = 1.0f;
        p_stMat->stDiffuse.xG = 1.0f;
        p_stMat->stDiffuse.xB = 1.0f;
        p_stMat->stEmissive.xR = 0.0f;
        p_stMat->stEmissive.xG = 0.0f;
        p_stMat->stEmissive.xB = 0.0f;
    } else {
        ubiU8 ucOutline = GLI_g_ucOutlineMode;

        if (ucOutline != 0) {
            p_stMat->stDiffuse.xR = GLI_C_xOutlineDiffuse;
            p_stMat->stDiffuse.xG = GLI_C_xOutlineDiffuse;
            p_stMat->stDiffuse.xB = GLI_C_xOutlineDiffuse;
        } else {
            GLI_tdstMaterial *p_stCur = GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial;

            p_stMat->stDiffuse.xR = p_stCur->stDiffuse.xR;
            p_stMat->stDiffuse.xG = p_stCur->stDiffuse.xG;
            p_stMat->stDiffuse.xB = p_stCur->stDiffuse.xB;
        }
        if (ucOutline != 0) {
            ubiU32 ulColor = GLI_g_ulOutlineColor;

            p_stMat->stEmissive.xR = GLI_C_xOutlineEmissiveScale * (float)((ulColor >> 16) & 0xFFu);
            p_stMat->stEmissive.xG = GLI_C_xOutlineEmissiveScale * (float)((ulColor >> 8) & 0xFFu);
            p_stMat->stEmissive.xB = GLI_C_xOutlineEmissiveScale * (float)(ulColor & 0xFFu);
        } else {
            GLI_tdstMaterial *p_stCur = GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial;
            float xOffset = GLI_g_xMaterialColorOffset;

            p_stMat->stEmissive.xR = p_stCur->stAmbient.xR + xOffset;
            p_stMat->stEmissive.xG = p_stCur->stAmbient.xG + xOffset;
            p_stMat->stEmissive.xB = p_stCur->stAmbient.xB + xOffset;
        }
    }
    {
        float xAlpha = p_stSet->xGlobalAlpha;
        float xR = p_stMat->stDiffuse.xR, xG = p_stMat->stDiffuse.xG, xB = p_stMat->stDiffuse.xB;

        p_stMat->stDiffuse.xA = xAlpha;
        p_stMat->stEmissive.xA = xAlpha;
        p_stMat->stAmbient.xR = xR;
        p_stMat->stAmbient.xG = xG;
        p_stMat->stAmbient.xB = xB;
        p_stMat->stAmbient.xA = xAlpha;
    }
    if (bSendingCharacter != 0) {
        float xDiffuseScale = GLI_fn_ulFirstIndexedTrianglesMode() == GLI_C_ulMultiTextureOptimizedForCharacters
                                  ? GLI_C_xCharacterDiffuseScale : GLI_C_xCharacterScale;
        float xDR = p_stMat->stDiffuse.xR * xDiffuseScale, xDG = p_stMat->stDiffuse.xG * xDiffuseScale;
        float xDB = p_stMat->stDiffuse.xB * xDiffuseScale;
        float xER = p_stMat->stEmissive.xR * GLI_C_xCharacterScale, xEG = p_stMat->stEmissive.xG * GLI_C_xCharacterScale;
        float xEB = p_stMat->stEmissive.xB * GLI_C_xCharacterScale;

        p_stMat->stDiffuse.xR = xDR;
        p_stMat->stDiffuse.xG = xDG;
        p_stMat->stDiffuse.xB = xDB;
        p_stMat->stEmissive.xR = xER;
        p_stMat->stEmissive.xG = xEG;
        p_stMat->stEmissive.xB = xEB;
    }
    IDirect3DDevice8_SetMaterial(GLI_DX8_g_p_stDevice, p_stMat);

    /* jeu déjà transmis : rien d'autre (sauf pendant les sprites du monde) */
    if ((GLI_BIG_GLOBALS->p_stZList->ulLightSetFlags & GLI_C_ulLightSetSent) && GLI_g_bWorldSpritesInDrawing == 0)
        return;
    /* éclairage coupé : sprites du monde, ou éclairage précalculé sans lumière ni ambiante */
    if ((GLI_g_p_stRLIForNextObject != NULL && p_stSet->ucNbLights == 0 && p_stSet->ulAmbientColor == 0) ||
        GLI_g_bWorldSpritesInDrawing != 0) {
        if (p_stRS->ulLighting != 0) {
            IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_LIGHTING, 0);
            p_stRS->ulLighting = 0;
        }
        return;
    }
    GLI_fn_vSetCachedRenderState(&p_stRS->ulLighting, D3DRS_LIGHTING, 1);
    if (GLI_g_p_stRLIForNextObject != NULL) {
        /* éclairage précalculé : couleurs des sommets, ambiante du matériau */
        ubiU32 ulAmbient;

        GLI_fn_vSetCachedRenderState(&p_stRS->ulAmbientMaterialSource, D3DRS_AMBIENTMATERIALSOURCE,
                                     GLI_C_ulD3DMaterialSourceColor1);
        GLI_fn_vSetCachedRenderState(&p_stRS->ulDiffuseMaterialSource, D3DRS_DIFFUSEMATERIALSOURCE,
                                     GLI_C_ulD3DMaterialSourceColor1);
        GLI_fn_vSetCachedRenderState(&p_stRS->ulEmissiveMaterialSource, D3DRS_EMISSIVEMATERIALSOURCE,
                                     GLI_C_ulD3DMaterialSourceMaterial);
        ulAmbient = GLI_fn_ulColorToARGB(&p_stMat->stAmbient);
        if (p_stRS->ulAmbient != ulAmbient) {
            IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_AMBIENT, ulAmbient);
            p_stRS->ulAmbient = GLI_fn_ulColorToARGB(&p_stMat->stAmbient);
        }
    } else {
        GLI_fn_vSetCachedRenderState(&p_stRS->ulAmbientMaterialSource, D3DRS_AMBIENTMATERIALSOURCE,
                                     GLI_C_ulD3DMaterialSourceMaterial);
        GLI_fn_vSetCachedRenderState(&p_stRS->ulDiffuseMaterialSource, D3DRS_DIFFUSEMATERIALSOURCE,
                                     GLI_C_ulD3DMaterialSourceMaterial);
        GLI_fn_vSetCachedRenderState(&p_stRS->ulEmissiveMaterialSource, D3DRS_EMISSIVEMATERIALSOURCE,
                                     GLI_C_ulD3DMaterialSourceMaterial);
        if (p_stRS->ulAmbient != p_stSet->ulAmbientColor) {
            IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_AMBIENT, p_stSet->ulAmbientColor);
            p_stRS->ulAmbient = p_stSet->ulAmbientColor;
        }
    }

    /* lumières du jeu précédent en trop éteintes */
    for (ulSet = p_stSet->ucNbLights; (ubiU8)ulSet < GLI_BIG_GLOBALS->p_stZList->ulNbEnabledD3DLights; ulSet++)
        IDirect3DDevice8_LightEnable(GLI_DX8_g_p_stDevice, (ubiU8)ulSet, 0);

    /* lumières du jeu */
    for (ulSet = 0, ulD3DLight = 0; (ubiU8)ulSet < p_stSet->ucNbLights; ulSet++) {
        GLI_tdstLight *p_stSrc;
        float *p_xColor;

        memset(&stLight, 0, sizeof(stLight));
        p_xColor = &p_stSet->a_p_stLights[ulSet]->stColor.xR;
        p_stSrc = p_stSet->a_p_stLights[ulSet];
        switch ((ubiS32)p_stSrc->lTypeOfLight) {
        case GLI_C_lSphericalLight:
            if (bSendingCharacter != 0)
                continue;               /* pas de lumière sphérique sur un personnage */
            stLight.eType = GLI_C_ulD3DLightPoint;
            stLight.xRange = p_stSrc->xFar;
            stLight.xAttenuation0 = 1.0f;
            if (p_stSrc->xFar > 0.0f)
                stLight.xAttenuation1 = GLI_C_xPointAttenuationScale / p_stSrc->xFar;
            else
                stLight.xAttenuation1 = 0.0f;
            stLight.xAttenuation2 = 0.0f;
            break;
        case GLI_C_lLightTypeCharacterOnly:
            if (bSendingCharacter != 0) {
                GLI_g_stCharacterLightColor.xX = GLI_C_xCharacterScale * p_xColor[0];
                GLI_g_stCharacterLightColor.xY = GLI_C_xCharacterScale * p_xColor[1];
                GLI_g_stCharacterLightColor.xZ = GLI_C_xCharacterScale * p_xColor[2];
                p_xColor = &GLI_g_stCharacterLightColor.xX;
            }
            stLight.eType = GLI_C_ulD3DLightPoint;
            p_stSrc = p_stSet->a_p_stLights[ulSet];
            stLight.xAttenuation0 = 1.0f;
            stLight.xAttenuation1 = 0.0f;
            stLight.xAttenuation2 = GLI_C_xCharPointAttenuationScale / p_stSrc->xFar;
            stLight.xRange = GLI_C_xCharPointRangeScale * p_stSrc->xFar;
            break;
        case GLI_C_lSphericalLightBis:
            /* directionnelle de couleur atténuée (GLI_vSendObjectToLights), portée infinie */
            stLight.eType = GLI_C_ulD3DLightDirectional;
            stLight.stDirection.xX = p_stSrc->stMatrix.stTransformMatrix.stCol_2.xX;
            stLight.stDirection.xY = p_stSrc->stMatrix.stTransformMatrix.stCol_2.xY;
            stLight.stDirection.xZ = p_stSrc->stMatrix.stTransformMatrix.stCol_2.xZ;
            stLight.xRange = (float)sqrt(GLI_C_xFloatMax);
            p_xColor = &p_stSet->a_p_stLights[ulSet]->stBackgroundColor.xR;
            break;
        case GLI_C_lParallelLight:
            stLight.eType = GLI_C_ulD3DLightDirectional;
            stLight.stDirection.xX = p_stSrc->stMatrix.stTransformMatrix.stCol_2.xX;
            stLight.stDirection.xY = p_stSrc->stMatrix.stTransformMatrix.stCol_2.xY;
            stLight.stDirection.xZ = p_stSrc->stMatrix.stTransformMatrix.stCol_2.xZ;
            stLight.xRange = (float)sqrt(GLI_C_xFloatMax);
            break;
        case GLI_C_lHotLight:
            stLight.eType = GLI_C_ulD3DLightSpot;
            stLight.xFalloff = 1.0f;
            stLight.xTheta = p_stSrc->xLittleAlpha;
            stLight.xPhi = p_stSrc->xBigAlpha;
            stLight.xRange = p_stSrc->xFar;
            stLight.xAttenuation0 = p_stSrc->xAttenuation0;
            stLight.xAttenuation1 = p_stSrc->xAttenuation1;
            stLight.xAttenuation2 = p_stSrc->xAttenuation2;
            stLight.stDirection.xX = -p_stSrc->stMatrix.stTransformMatrix.stCol_0.xX;
            stLight.stDirection.xY = -p_stSrc->stMatrix.stTransformMatrix.stCol_0.xY;
            stLight.stDirection.xZ = -p_stSrc->stMatrix.stTransformMatrix.stCol_0.xZ;
            break;
        default:
            break;
        }
        if (p_stSet->a_p_stLights[ulSet]->bIsPainting != 0) {
            /* ambiante : couleur entière en ambiante, diffuse et spéculaire blanches */
            R3_MemMove(&stLight.stAmbient, p_xColor, sizeof(GEO_tdstColor));
            stLight.stDiffuse.xR = 1.0f;
            stLight.stDiffuse.xG = 1.0f;
            stLight.stDiffuse.xB = 1.0f;
            stLight.stSpecular.xR = 1.0f;
            stLight.stSpecular.xG = 1.0f;
            stLight.stSpecular.xB = 1.0f;
        } else {
            memset(&stLight.stAmbient, 0, sizeof(GEO_tdstColor));
            stLight.stDiffuse.xR = GLI_C_xCharacterScale * p_xColor[0];
            stLight.stDiffuse.xG = GLI_C_xCharacterScale * p_xColor[1];
            stLight.stDiffuse.xB = GLI_C_xCharacterScale * p_xColor[2];
        }
        p_stSrc = p_stSet->a_p_stLights[ulSet];
        stLight.stPosition.xX = p_stSrc->stMatrix.stTransformMatrix.stCol_3.xX;
        stLight.stPosition.xY = p_stSrc->stMatrix.stTransformMatrix.stCol_3.xY;
        stLight.stPosition.xZ = p_stSrc->stMatrix.stTransformMatrix.stCol_3.xZ;
        IDirect3DDevice8_SetLight(GLI_DX8_g_p_stDevice, (ubiU8)ulD3DLight, &stLight);
        IDirect3DDevice8_LightEnable(GLI_DX8_g_p_stDevice, (ubiU8)ulD3DLight, 1);
        ulD3DLight++;
    }
    GLI_BIG_GLOBALS->p_stZList->ulNbEnabledD3DLights = p_stSet->ucNbLights;
    GLI_BIG_GLOBALS->p_stZList->ulLightSetFlags |= GLI_C_ulLightSetSent;
}

/* ==== Envoi d'un élément de triangles indexés au pilote ================================================== */

#define GLI_C_ulTexPropWater 0x00000200u        /* ulTextureProperties : surface d'eau (textures rendues par WAT) */
#define GLI_C_ulTexPropWaterFx 0x00001000u      /* effet d'eau (WaterFx) */
#define GLI_C_ulTexPropGrass 0x00002000u        /* herbe (GrassFx) */
#define GLI_C_ulTexPropFireFx 0x00004000u       /* effet de feu (FireFx) */
#define GLI_C_ulMultiTextureNotDrawn 2          /* ulMultiTextureType : élément non dessiné */
#define GLI_C_ulMultiTextureSecondStage 3       /* ulMultiTextureMode : la passe commence au second étage */
#define GLI_C_lNoForcedStage (-1)               /* lValue4c : pas d'étage imposé (étage de reflet sinon) */
#define GLI_C_ulBaseVertexWords 7               /* position, normale, couleur */
#define GLI_C_lVertexColorWord 6                /* mot de la couleur (position et normale avant) */
#define GLI_C_ulOpaqueAlphaMask 0xFF000000u
#define D3DPT_TRIANGLESTRIP 5
#define D3DTSS_COLORARG1 2
#define D3DTSS_COLORARG2 3
#define D3DTSS_ALPHAOP 4
#define D3DTSS_ALPHAARG1 5
#define D3DTSS_ALPHAARG2 6
#define D3DTOP_DISABLE 1

void GrassFx_vSetCurrentGrass(void *hElement);
void GrassFX_vStartDrawing(GLI_tdstD3DMatrix *p_stMatrix);
ubiS32 GrassFX_bNextLayer(void);
void GrassFX_vEndLayer(void);
void WAT_vRenderTextures(void);
void WaterFx_vProcessAndDisplayElement(GEO_tdstElementIndexedTriangles *p_stElement, GLI_tdstD3DMatrix *p_stMatrix);
void FireFx_vProcessAndDisplayElement(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stPosition,
                                      GEO_tdstElementIndexedTriangles *p_stElement, GLI_tdstMaterial *p_stMaterial);
ACP_tdxBool GLI_DX8_bPrepareNextRenderState(ubiU32 *p_ulIndex, GLI_tdstDX8ElementData *p_stSpecial, ubiU32 ulMode);

extern GLD_tdstViewportAttributes *GLI_g_p_stElementViewport;

/* Taille d'un sommet en octets d'après son format : 7 mots, 2 de plus par jeu de coordonnées (1 à 4), 3 de moins
 * sans normale */
static ubiU32 GLI_fn_ulDX8VertexBytes(ubiU32 ulFormat)
{
    ubiU32 ulWords = GLI_C_ulBaseVertexWords;

    switch (ulFormat & GLI_C_ulDX8VertexTexCountMask) {
    case 0x100: ulWords = 9; break;
    case 0x200: ulWords = 11; break;
    case 0x300: ulWords = 13; break;
    case 0x400: ulWords = 15; break;
    default: break;
    }
    if (!(ulFormat & GLI_C_ulDX8VertexNormal))
        ulWords -= 3;
    return (ulWords << 2) & 0x3FCu;
}

/* Table des transparences par sommet de l'objet courant (une table de réels par source, NULL : aucune) */
static MTH_tdxReal **GLI_fn_d_p_xVertexTransparency(void)
{
    return (MTH_tdxReal **)GLI_BIG_GLOBALS->p_stCurrentObject->d_dfVertexTransparency;
}

/* Étage 1 : état mémorisé *p_ulCached mis à ulValue (appel au pilote seulement s'il change) */
static void GLI_fn_vSetStage1State(ubiU32 *p_ulCached, ubiU32 eType, ubiU32 ulValue)
{
    if (*p_ulCached != ulValue) {
        IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 1, eType, ulValue);
        *p_ulCached = ulValue;
    }
}

/* Flux et index de l'élément posés (second flux : tampon de l'étage, nuanceur de sommets du pilote) */
static void GLI_fn_vSetElementStreams(GLI_tdstDX8ElementData *p_stData, ubiU32 ulStage)
{
    if (p_stData->a5_p_stExtraBuffers[ulStage] != NULL)
        IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, (ubiU32)GLI_g_bDriverIsOpen);
    else
        IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, p_stData->ulVertexFormat);
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, p_stData->p_stVertexBuffer, p_stData->ulVertexStride);
    if (p_stData->a5_p_stExtraBuffers[ulStage] != NULL)
        IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 1, p_stData->a5_p_stExtraBuffers[ulStage], 4);
    IDirect3DDevice8_SetIndices(GLI_DX8_g_p_stDevice, p_stData->p_stIndexBuffer, p_stData->ulFirstVertex);
}

/* 0x116db0 : dessine un élément de triangles indexés, une passe par étage du matériau (GLI_DX8_bPrepareNextRenderState
 * prépare la suivante) : eau (WAT), effets d'eau et de feu (première passe seulement), sinon triangles (liste, ou
 * bande puis liste) pour chaque couche d'herbe. Sans second flux, l'alpha des sommets est recopié de la transparence
 * par sommet de l'objet (et remis opaque quand elle disparaît). Étage 1 coupé après les passes multitexture. */
void GLI_DRV_xSendElementTIToClip_TRIANGLES(void *p_vElement)
{
    GEO_tdstElementIndexedTriangles *p_stElement = (GEO_tdstElementIndexedTriangles *)p_vElement;
    GLI_tdstDX8ElementData *p_stData = (GLI_tdstDX8ElementData *)p_stElement->p_stDX8Data;
    GLI_tdstDX8StageState *p_stStage1 = &GLI_DX8_g_stTextureStages.a_stStages[1];
    GLI_tdstMaterial *p_stMat;
    ubiU32 ulIndex;
    ACP_tdxBool bAlphaFromVT = 1;     /* l'alpha des sommets vient de la transparence (sinon remis opaque) */

    if ((p_stElement->hMaterial->a_stMultiMaterial[0].ulTextureProperties & GLI_C_ulTexPropGrass) == GLI_C_ulTexPropGrass)
        GrassFx_vSetCurrentGrass(p_stElement);
    if (p_stElement->hMaterial->ulMultiTextureType == GLI_C_ulMultiTextureNotDrawn)
        return;
    ulIndex = p_stElement->ulMultiTextureMode == GLI_C_ulMultiTextureSecondStage;
    if (p_stElement->lValue4c != GLI_C_lNoForcedStage)
        ulIndex = (ubiU32)p_stElement->lValue4c;
    p_stMat = GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial;
    if (p_stMat->ulLastModified > p_stData->ulUnknown00) {
        p_stData->ulUnknown00 = p_stMat->ulLastModified;
        if (GLI_g_p_stCurrentIPO != NULL)
            GLI_vApplyChangesToObjectRLI(GLI_g_p_stCurrentIPO);
    }

    do {
        GLI_tdstMultiTextureMaterial *p_stStage = &p_stElement->hMaterial->a_stMultiMaterial[ulIndex];

        if ((p_stStage->ulTextureProperties & GLI_C_ulTexPropWater) == GLI_C_ulTexPropWater) {
            WAT_vRenderTextures();
            goto L_NextPass;
        }

        /* alpha des sommets (sans second flux) */
        if (GLI_DX8_g_stDriverInfo.ulMaxStreams == 0) {
            GEO_tdstGeometricObject *p_stObj = GLI_BIG_GLOBALS->p_stCurrentObject;
            ubiU32 ulFormat;

            if (p_stObj == NULL || p_stObj->d_dfVertexTransparency == NULL || p_stObj->bVT_Used_As_Sinus_Percent != 0)
                goto L_Draw;
            ulFormat = p_stData->ulVertexFormat;
            if (!(ulFormat & GLI_C_ulDX8VertexColor))
                goto L_Draw;
            if (bAlphaFromVT == 1 &&
                (((MTH_tdxReal **)p_stObj->d_dfVertexTransparency)[p_stStage->ulVTSource] == NULL ||
                 GLI_BIG_GLOBALS->ulUnknown5a590 != 0)) {
                /* plus de transparence : sommets remis opaques */
                ubiU8 *p_ucVertex;
                ubiU32 ulBytes, ulNb;

                bAlphaFromVT = 0;
                if (IDirect3DVertexBuffer8_Lock(p_stData->p_stVertexBuffer, 0, 0, &p_ucVertex, 0) < 0)
                    return;
                ulBytes = GLI_fn_ulDX8VertexBytes(ulFormat);
                ulNb = p_stData->ulNbVertices;
                do {    /* sic : au moins un sommet (ulNbVertices nul : 2^32 tours) */
                    ((ubiU32 *)p_ucVertex)[GLI_C_lVertexColorWord] |= GLI_C_ulOpaqueAlphaMask;
                    p_ucVertex += ulBytes;
                } while (--ulNb != 0);
                IDirect3DVertexBuffer8_Unlock(p_stData->p_stVertexBuffer);
            }
            if (GLI_BIG_GLOBALS->ulUnknown5a590 == 0 &&
                GLI_fn_d_p_xVertexTransparency()[p_stElement->hMaterial->a_stMultiMaterial[ulIndex].ulVTSource] != NULL) {
                /* alpha de chaque sommet = 255 × transparence de son point */
                ubiS16 *p_xPoint = &p_stData->a_xVertexIndices[0];
                ubiU32 ulFormat2 = p_stData->ulVertexFormat;
                ubiU8 *p_ucVertex;
                ubiU32 ulBytes, ulNb;

                bAlphaFromVT = 1;
                if (IDirect3DVertexBuffer8_Lock(p_stData->p_stVertexBuffer, 0, 0, &p_ucVertex, 0) < 0)
                    return;
                ulBytes = GLI_fn_ulDX8VertexBytes(ulFormat2);
                ulNb = p_stData->ulNbVertices;
                do {    /* sic : au moins un sommet */
                    MTH_tdxReal *d_xVT =
                        GLI_fn_d_p_xVertexTransparency()[p_stElement->hMaterial->a_stMultiMaterial[ulIndex].ulVTSource];
                    ubiU32 ulAlpha = GLI_fn_ulFloatToU32(GLI_C_xAlphaToByte * d_xVT[*p_xPoint]);
                    ubiU32 *p_ulColor = &((ubiU32 *)p_ucVertex)[GLI_C_lVertexColorWord];

                    *p_ulColor = (*p_ulColor & 0x00FFFFFFu) | (ulAlpha << 24);
                    p_ucVertex += ulBytes;
                    p_xPoint += p_stElement->xNbUVSets + 1;
                } while (--ulNb != 0);
                IDirect3DVertexBuffer8_Unlock(p_stData->p_stVertexBuffer);
            }
        }

    L_Draw:
        p_stMat = p_stElement->hMaterial;
        if ((p_stMat->a_stMultiMaterial[0].ulTextureProperties & GLI_C_ulTexPropWaterFx) == GLI_C_ulTexPropWaterFx) {
            if (ulIndex == 0)
                WaterFx_vProcessAndDisplayElement(
                    p_stElement, (GLI_tdstD3DMatrix *)&GLI_BIG_GLOBALS->p_stCurrentMatrix->stTransformMatrix);
        } else if ((p_stMat->a_stMultiMaterial[0].ulTextureProperties & GLI_C_ulTexPropFireFx) ==
                   GLI_C_ulTexPropFireFx) {
            if (ulIndex == 0)
                FireFx_vProcessAndDisplayElement(
                    GLI_g_p_stElementViewport,
                    (MTH3D_tdstVector *)&GLI_BIG_GLOBALS->p_stCurrentMatrix->stTransformMatrix.stCol_3, p_stElement,
                    p_stMat);
        } else {
            GrassFX_vStartDrawing((GLI_tdstD3DMatrix *)&GLI_g_p_stCurrentStackMatrix->stTransformMatrix);
            do {
                if (p_stElement->xValue32 == 0) {
                    GLI_fn_vSetElementStreams(p_stData, ulIndex);
                    IDirect3DDevice8_DrawIndexedPrimitive(GLI_DX8_g_p_stDevice, D3DPT_TRIANGLELIST, 0,
                                                          p_stData->ulNbVertices, 0, (ubiS32)p_stElement->xNbFaces);
                } else {
                    /* bande de triangles, puis le reste en liste */
                    if (p_stElement->xNbStripIndices != 0) {
                        GLI_fn_vSetElementStreams(p_stData, ulIndex);
                        IDirect3DDevice8_DrawIndexedPrimitive(GLI_DX8_g_p_stDevice, D3DPT_TRIANGLESTRIP, 0,
                                                              p_stData->ulNbVertices, 0,
                                                              (ubiS32)p_stElement->xNbStripIndices - 2);
                    }
                    if (p_stElement->xNbStripListFaces != 0) {
                        GLI_fn_vSetElementStreams(p_stData, ulIndex);
                        IDirect3DDevice8_DrawIndexedPrimitive(GLI_DX8_g_p_stDevice, D3DPT_TRIANGLELIST, 0,
                                                              p_stData->ulNbVertices,
                                                              (ubiS32)p_stElement->xNbStripIndices,
                                                              (ubiS32)p_stElement->xNbStripListFaces);
                    }
                }
            } while (GrassFX_bNextLayer() != 0);
        }

        /* passes multitexture : étage 1 coupé */
        {
            ubiU32 ulMode = p_stElement->ulMultiTextureMode;

            if ((ulMode - GLI_C_ulMultiTextureSecondStage) <= 3 || ulMode == GLI_C_ulMultiTextureOptimizedForCharacters) {
                if (ulMode != GLI_C_ulMultiTextureSecondStage && ulIndex == 0)
                    ulIndex = 1;
                GLI_fn_vSetStage1State(&p_stStage1->ulColorOp, D3DTSS_COLOROP, D3DTOP_DISABLE);
                GLI_fn_vSetStage1State(&p_stStage1->ulColorArg1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                GLI_fn_vSetStage1State(&p_stStage1->ulColorArg2, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
                GLI_fn_vSetStage1State(&p_stStage1->ulAlphaOp, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
                GLI_fn_vSetStage1State(&p_stStage1->ulAlphaArg1, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
                GLI_fn_vSetStage1State(&p_stStage1->ulAlphaArg2, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
            }
        }
        if (p_stElement->lValue4c != GLI_C_lNoForcedStage)
            break;              /* étage imposé : une seule passe */

    L_NextPass:
        ulIndex++;
    } while (GLI_DX8_bPrepareNextRenderState(&ulIndex, p_stData, p_stElement->ulMultiTextureMode));
    GrassFX_vEndLayer();
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
GLI_tdstD3DMaterial GLI_DX8_g_stMaterial;   /* données+0x18adc8 */
GLD_tdstViewportAttributes *GLI_g_p_stElementViewport;   /* données+0x19a64c */
MTH3D_tdstVector GLI_g_stCharacterLightColor;   /* données+0x19a690 */
#endif /* R3_NATIVE */
