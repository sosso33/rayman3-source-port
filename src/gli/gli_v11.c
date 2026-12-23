/*
 * gli_v11.c — module GLI, vague 11 (lot gli) : fonctions que les vagues précédentes avaient écartées à cause des
 * appels de sauvegarde des flottants du compilateur (rien à écrire en C pour ceux-là) : particules (pluie, flot,
 * abeilles), éclairs, barres de vie, générateur de sprites, éclairage Direct3D, découpage des triangles…
 * Comportement Direct3D 8 exact (macros IDirect3DDevice8_… de gli_dx8.h).
 * Globales : src/gli/globals.tsv.
 *
 * EN: gli_v11.c — GLI module, wave 11 (gli batch): functions that earlier waves had set aside because of the
 * compiler's float save calls (nothing to write in C for those): particles (rain, stream,
 * bees), lightning, health bars, sprite generator, Direct3D lighting, triangle clipping…
 * Exact Direct3D 8 behavior (IDirect3DDevice8_… macros of gli_dx8.h).
 * Globals: src/gli/globals.tsv.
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

/* ==== Particules dessinées en quads dans le tampon de la pluie ==========================================
 * EN: ==== Particles drawn as quads in the rain buffer ======================================================= */

#define GLI_C_ulRainVertexStride 24             /* GLI_tdstVertex3D */
#define GLI_C_ulRainVertexFVF 0x142u            /* D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1 */
#define GLI_C_ulRainBufferSize 48000            /* octets du tampon de sommets de la pluie
                                                 * EN: bytes of the rain vertex buffer */
#define GLI_C_ulRainBufferUsage 0x208u          /* D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC */
#define GLI_C_ulUsageSoftwareProcessing 0x10u   /* D3DUSAGE_SOFTWAREPROCESSING */
#define GLI_C_ulNbRainQuads 2000
#define GLI_C_ulRainFlushVertices 1996          /* au-delà, les quads en attente sont dessinés (un quad par particule)
                                                 * EN: beyond this, the pending quads are drawn (one quad per
                                                 * particle) */
#define GLI_C_ulBeeFlushVertices 1992           /* idem pour les ailes des abeilles (deux quads par abeille)
                                                 * EN: same for the bee wings (two quads per bee) */
#define GLI_C_ulOpaqueWhite 0xFFFFFFFFu
#define GLI_C_xBeeRandMax 32767.0f              /* RAND_MAX de la bibliothèque C | EN: RAND_MAX of the C library */

/* Goutte de pluie ou de flot (AGO2_RainParticle, 48 octets ; vue partielle, noms supposés)
 * EN: Rain or stream drop (AGO2_RainParticle, 48 bytes; partial view, assumed names) */
typedef struct GLI_tdstRainParticleView {
    MTH3D_tdstVector stPosition;             /* +0x00 */
    ubiU8 aUnknown0c[0x10 - 0x0c];
    MTH3D_tdstVector stDirection;            /* +0x10 direction de la goutte (pluie : axes des quads)
                                              * EN: +0x10 drop direction (rain: quad axes) */
    ubiU8 aUnknown1c[0x20 - 0x1c];
    float xAlpha;                            /* +0x20 opacité, de 0 à 255 | EN: +0x20 opacity, from 0 to 255 */
    ubiU32 ulHidden;                         /* +0x24 non nul : goutte non dessinée
                                              * EN: +0x24 nonzero: drop not drawn */
    ubiU8 aUnknown28[0x30 - 0x28];
} GLI_tdstRainParticleView;
R3_CHECK_OFFSET(GLI_tdstRainParticleView, xAlpha, 0x20);
R3_CHECK_OFFSET(GLI_tdstRainParticleView, ulHidden, 0x24);

/* Abeille (AGO2_BeeParticle, 80 octets ; vue partielle, noms supposés)
 * EN: Bee (AGO2_BeeParticle, 80 bytes; partial view, assumed names) */
typedef struct GLI_tdstBeeParticleView {
    MTH3D_tdstVector stPosition;             /* +0x00 */
    ubiU8 aUnknown0c[0x10 - 0x0c];
    MTH3D_tdstVector stWingAxis;             /* +0x10 axe des ailes (multiplié par xSizeX)
                                              * EN: +0x10 wing axis (multiplied by xSizeX) */
    ubiU8 aUnknown1c[0x24 - 0x1c];
    ubiU32 ulHidden;                         /* +0x24 non nul : abeille non dessinée
                                              * EN: +0x24 nonzero: bee not drawn */
    ubiU8 aUnknown28[0x30 - 0x28];
    MTH3D_tdstVector stSpeed;                /* +0x30 direction du vol (supposé)
                                              * EN: +0x30 flight direction (assumed) */
    ubiU8 aUnknown3c[0x50 - 0x3c];
} GLI_tdstBeeParticleView;
R3_CHECK_OFFSET(GLI_tdstBeeParticleView, ulHidden, 0x24);
R3_CHECK_OFFSET(GLI_tdstBeeParticleView, stSpeed, 0x30);

/* Sommet k à la position courante du tampon de la pluie (pointeurs relus à chaque accès, comme l'original : les
 * positions et coordonnées par GLI_g_p_ucRainCurrentVertex, les couleurs par GLI_g_p_ucRainVertices)
 * EN: Vertex k at the current position of the rain buffer (pointers reread at each access, like the original:
 * positions and coordinates through GLI_g_p_ucRainCurrentVertex, colors through GLI_g_p_ucRainVertices) */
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
 * les deux pointeurs du tampon et le compte avancent de quatre sommets
 * EN: Written quad: vertices (A, B, C, D), colors ulColorAB (A and B) and ulColorCD, texture coordinates a8_xUV;
 * both buffer pointers and the count advance by four vertices */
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

/* Coordonnées de texture des quads des particules : (1,1), (0,1), (0,0), (1,0)
 * EN: Texture coordinates of particle quads: (1,1), (0,1), (0,0), (1,0) */
static const float GLI_a8_xParticleQuadUV[8] = { 1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f };

/* Quad de particule d'une seule couleur | EN: Single-color particle quad */
static void GLI_fn_vPutRainQuad(const float *p_xA, const float *p_xB, const float *p_xC, const float *p_xD,
                                ubiU32 ulColor)
{
    GLI_fn_vPutRainQuadEx(p_xA, p_xB, p_xC, p_xD, ulColor, ulColor, GLI_a8_xParticleQuadUV);
}

/* Quad face à la caméra autour de p_stPos : demi-côtés S (largeur) et U (hauteur) ; A = P − S − U, B = P + S − U,
 * C = U + (P + S), D = U + (P − S)
 * EN: Camera-facing quad around p_stPos: half-sides S (width) and U (height); A = P − S − U, B = P + S − U,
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

/* Blanc avec l'opacité xAlpha (0 à 255) | EN: White with opacity xAlpha (0 to 255) */
static ubiU32 GLI_fn_ulAlphaWhite(float xAlpha)
{
    return ((ubiU32)R3_FloatToS32(xAlpha) << 24) | 0x00FFFFFFu;
}

/* Dessine les quads en attente du tampon de la pluie (après l'avoir rendu) ; rend le résultat du dessin
 * EN: Draw the pending quads of the rain buffer (after returning it); returns the result of the draw */
static DX8_HRESULT GLI_fn_hDrawRainQuads(void)
{
    IDirect3DVertexBuffer8_Unlock(GLI_g_p_stRainVertexBuffer);
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, GLI_g_p_stRainVertexBuffer, GLI_C_ulRainVertexStride);
    IDirect3DDevice8_SetIndices(GLI_DX8_g_p_stDevice, GLI_g_p_stQuadIndexBuffer, 0);
    IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, GLI_C_ulRainVertexFVF);
    return IDirect3DDevice8_DrawIndexedPrimitive(GLI_DX8_g_p_stDevice, D3DPT_TRIANGLELIST, 0, GLI_g_ulNbRainVertices,
                                                 0, GLI_g_ulNbRainVertices >> 1);
}

/* Tampon plein (au moins ulLimit sommets) : quads dessinés, tampon reverrouillé (vidé)
 * EN: Buffer full (at least ulLimit vertices): quads drawn, buffer relocked (discarded) */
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
 * dans l'original) ; rend le résultat du dernier appel Direct3D
 * EN: End: remaining quads drawn (count reset to 0), otherwise buffer only returned (GLI_v_StopDrawingRain, inlined
 * in the original); returns the result of the last Direct3D call */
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

/* Inverse de la matrice de la caméra du viewport (caméra retenue pour le générateur de sprites)
 * EN: Inverse of the viewport camera matrix (camera kept for the sprite generator) */
static void GLI_fn_vGetInvSpriteGenCamera(GLD_tdstViewportAttributes *p_stVpt, MAT_tdstTransformation *p_stInv)
{
    GLI_tdstCamera *p_stCam = p_stVpt->p_vSpecificToXD->p_stCam;

    GLI_g_p_stSpriteGenCamera = p_stCam;
    MAT_fn_vInvert(p_stInv, &p_stCam->stMatrix);
}

/* Tampon de sommets de la pluie, tampon d'index des quads et matériau de la pluie créés s'ils manquent
 * EN: Rain vertex buffer, quad index buffer and rain material created if missing */
static void GLI_fn_vCreateRainBuffers(void)
{
    if (GLI_g_p_stRainVertexBuffer == NULL) {
        IDirect3DVertexBuffer8 *p_stVertexBuffer;
        ubiU32 ulUsage = GLI_C_ulRainBufferUsage;
        DX8_HRESULT hResult;

        if (!GLIDX8_fnc_IsTnLHardware())        /* traitement logiciel des sommets sans T&L matériel
                                                 * EN: software vertex processing without hardware T&L */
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
 * créés au besoin. Le tampon n'est ni dessiné ni rendu à la fin (GLI_v_StopDrawingRain s'en charge).
 * EN: rain: camera-facing quads (axes of GLI_v_CalculateVectorsFor3DRain according to the direction of the
 * first drop), white with the opacity of each drop; rain buffer, quad index buffer and material
 * created as needed. The buffer is neither drawn nor returned at the end (GLI_v_StopDrawingRain takes care of it). */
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
    /* cinquième réel ignoré par l'appelée | EN: fifth float ignored by the callee */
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
 * blancs avec l'opacité de chaque goutte, dans le tampon de la pluie déjà verrouillé ; dessinés à la fin
 * EN: stream: camera-facing quads (width xSizeX, height xSizeY, axes of the camera inverse),
 * white with the opacity of each drop, in the already locked rain buffer; drawn at the end */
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
 * × 3·xSizeX, avec un battement vertical aléatoire (rand) entre −xSizeX et +xSizeX
 * EN: bees in two passes, each between GLI_v_StartDrawingRain and two draw ends (the second only
 * returns the buffer): body (material p_vBodyMaterial, the second of the two, white camera-facing quad), then
 * wings (material p_vWingMaterial): two quads on either side of the wing axis, spread along N =
 * direction ^ (0, 0, −1) × 3·xSizeX, with a random vertical flapping (rand) between −xSizeX and +xSizeX */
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
    /* corps | EN: body */
    for (p_stBee = d_stBees, lCount = lNb; lCount != 0; lCount--, p_stBee++) {
        if (p_stBee->ulHidden == 0)
            GLI_fn_vPutSpriteGenQuad(&p_stBee->stPosition, &stSide, &stUp, GLI_C_ulOpaqueWhite);
        GLI_fn_vFlushRainQuadsIfFull(GLI_C_ulRainFlushVertices);
    }
    GLI_fn_hEndRainQuads();
    GLI_fn_hEndRainQuads();

    /* ailes | EN: wings */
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

            /* N = D ^ (0, 0, −1), produit écrit comme l'original (fusions avec les composantes nulles)
             * EN: N = D ^ (0, 0, −1), product written like the original (fusions with the zero components) */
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
            /* première aile : du côté +N | EN: first wing: on the +N side */
            a3_xC[0] = xNX + a3_xB[0];
            a3_xC[1] = xNY + a3_xB[1];
            a3_xC[2] = xFlap + (xNZ + a3_xB[2]);
            a3_xD[0] = xNX + a3_xA[0];
            a3_xD[1] = xNY + a3_xA[1];
            a3_xD[2] = xFlap + (xNZ + a3_xA[2]);
            GLI_fn_vPutRainQuad(a3_xA, a3_xB, a3_xC, a3_xD, GLI_C_ulOpaqueWhite);
            /* seconde aile : du côté −N | EN: second wing: on the −N side */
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

/* ==== Quad du monde ======================================================================================
 * EN: ==== World quad ======================================================================================== */

#define GLI_C_ulDrawMaskWorldQuad 0xFFFFFBFFu   /* -1025 : masque de dessin (comme les rubans Toby)
                                                 * EN: -1025: draw mask (like the Toby ribbons) */
#define GLI_C_xAlphaToByte 255.0f

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature.
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation. */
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

/* Sommet k du quad en cours du tampon 3D (tampon et compte relus à chaque accès, comme l'original)
 * EN: Vertex k of the current quad of the 3D buffer (buffer and count reread at each access, like the original) */
#define GLI_M_stVB3DQuadVertex(k) (GLI_g_d_stVB3D[GLI_g_lNbVerticesInVB3D + (k)])

/* 0x10c090 : quad du monde A, B, C, D (positions recopiées telles quelles) écrit dans le tampon 3D, blanc avec
 * l'alpha global, coordonnées de texture (xU1, xV1) (xU2, xV1) (xU2, xV2) (xU1, xV2) ; matériau p_vMaterial (son
 * type pris le temps de l'écriture au masque des quads, puis mis au masque de dessin précédent). Le dessin se
 * fait plus tard (GLI_vEndWorldSprites).
 * EN: world quad A, B, C, D (positions copied as is) written to the 3D buffer, white with
 * the global alpha, texture coordinates (xU1, xV1) (xU2, xV1) (xU2, xV2) (xU1, xV2); material p_vMaterial (its
 * type taken for the duration of the write to the quad mask, then set to the previous draw mask). Drawing
 * happens later (GLI_vEndWorldSprites). */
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

/* ==== Lumières d'un objet ================================================================================
 * EN: ==== Lights of an object ================================================================================ */

#define GLI_C_lMaxLightsForObject 50            /* place des drapeaux locaux sur la pile de l'original (non bornée)
                                                 * EN: location of the local flags on the original's stack
                                                 * (unbounded) */
#define GLI_C_ucLightedByObject 0x02            /* ucObjectLighted : la lumière éclaire les objets (supposé)
                                                 * EN: ucObjectLighted: the light lights objects (assumed) */
#define GLI_C_ulReflectionAllLights 0x40u       /* ulReflectionType : lumières même inactives pour le perso (supposé)
                                                 * EN: ulReflectionType: lights even inactive for the character
                                                 * (assumed) */
#define GLI_C_ucAmbientAlphaAndColor 0          /* ucIsAlpha d'une lumière ambiante : alpha et couleur
                                                 * EN: ucIsAlpha of an ambient light: alpha and color */
#define GLI_C_ucAmbientAlphaOnly 1
#define GLI_C_ucAmbientColorOnly 2
#define GLI_C_ucIsAlphaNoAlpha 2                /* ucIsAlpha : l'alpha de la lumière n'est pas atténué
                                                 * EN: ucIsAlpha: the light's alpha is not attenuated */
#define GLI_C_lLightTypeCharacterOnly 8         /* sphérique, ignorée quand on envoie un personnage (supposé)
                                                 * EN: spherical, ignored when a character is sent (assumed) */
#define GLI_C_xAmbientHalf 0.5f                 /* part d'une ambiante appliquée à un personnage
                                                 * EN: share of an ambient applied to a character */

ACP_tdxBool GLI_bIsObjectIntersectWithHotSpotLight(GLI_tdstLight *p_stLight);

/* Couleur ARGB (alpha 0xFF) des trois composantes déjà mises sur 0..255 (octets de poids faible gardés)
 * EN: ARGB color (alpha 0xFF) of the three components already put on 0..255 (low bytes kept) */
static ubiU32 GLI_fn_ulAmbientARGB(float xR, float xG, float xB)
{
    ubiS32 lB = R3_FloatToS32(xB), lR = R3_FloatToS32(xR), lG = R3_FloatToS32(xG);

    return ((ubiU32)lB & 0xFFu) | (0xFF000000u | (((ubiU32)lR << 16) & 0x00FF0000u) | (((ubiU32)lG << 8) & 0xFF00u));
}

/* Lumière allumée, valide (et, si bCheckActivity, active pour le personnage)
 * EN: Light on, valid (and, if bCheckActivity, active for the character) */
static ACP_tdxBool GLI_fn_bLightIsOn(GLI_tdstLight *p_stLight)
{
    return p_stLight->b_lOnOff != 0 && p_stLight->bValid != 0;
}

/* 0x101bf0 : lumières de l'objet courant mises dans le jeu de lumières du pilote : centre et rayon de l'objet dans
 * le monde ; les lumières sphériques actives qui l'éclairent sont changées en lumières parallèles (direction
 * lumière -> objet, couleur atténuée par la distance) ou en ambiantes si « bIsPainting » ; les ambiantes s'ajoutent
 * dans stLightsAmbientColor ; puis chaque type est envoyé au pilote (sphérique : si l'objet est à portée ; type 7 :
 * couleur atténuée dans stBackgroundColor ; hot spot : si l'objet est dans le cône). Une ambiante négative est
 * répartie sur les lumières changées. Ambiante transmise (blanche en mode contour) bornée à 1.
 *
 * EN: lights of the current object put into the driver light set: object center and radius in
 * the world; active spherical lights that light it are turned into parallel lights (direction
 * light -> object, color attenuated by distance) or into ambients if "bIsPainting"; ambients are added
 * into stLightsAmbientColor; then each type is sent to the driver (spherical: if the object is in range; type 7:
 * color attenuated in stBackgroundColor; hot spot: if the object is in the cone). A negative ambient is
 * spread over the converted lights. Sent ambient (white in outline mode) clamped to 1. */
void GLI_vSendObjectToLights(GLI_tdstLight **d_p_stLights, GEO_tdstGeometricObject *p_stObj, ubiS32 lNbLights,
                             ubiS32 lUnused)
{
    ubiS32 a_bChanged[GLI_C_lMaxLightsForObject];   /* sic : lNbLights n'est pas borné
                                                     * EN: sic: lNbLights is not bounded */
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

    /* lumières sphériques actives changées en parallèles (ou ambiantes)
     * EN: active spherical lights turned into parallel (or ambient) lights */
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
                /* en deçà de xNear : facteur = échelle maximale de la matrice de l'objet, 1 au centre exact
                 * EN: inside xNear: factor = maximum scale of the object matrix, 1 at the exact center */
                if (0.0f == xDist2)
                    xFactor = 1.0f;
            } else {
                /* entre xNear et xFar : échelle × (xFar² − d²) / (xFar² − xNear²)
                 * EN: between xNear and xFar: scale × (xFar² − d²) / (xFar² − xNear²) */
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

    /* envoi au pilote | EN: sending to the driver */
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
             * réduit de 15 à 3)
             * EN: in range: the object is not beyond xFar; the xNear test does not change the result (mask
             * reduced from 15 to 3) */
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

    /* ambiante | EN: ambient */
    if (GLI_g_ucOutlineMode != 0) {
        GLI_DX8_vSetAmbientInCurrentLightSet(GLI_fn_ulAmbientARGB(GLI_C_xAlphaToByte, GLI_C_xAlphaToByte,
                                                                  GLI_C_xAlphaToByte));
        return;
    }
    if (!bHasAmbient)
        return;
    if (ulNbChanged != 0 && (p_stAmbient->xR < 0.0f || p_stAmbient->xG < 0.0f || p_stAmbient->xB < 0.0f)) {
        /* ambiante négative : répartie à parts égales sur les lumières changées ou envoyées telles quelles
         * EN: negative ambient: spread in equal shares over the lights converted or sent as is */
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

/* ==== Éclair =============================================================================================
 * EN: ==== Lightning ========================================================================================= */

#define GLI_C_lLightningSegments 7              /* segments de l'éclair | EN: lightning segments */
#define GLI_C_xLightningAmplitude 0.071428575f  /* écart latéral : longueur / 14 | EN: lateral offset: length / 14 */
#define GLI_C_xLightningGlowAlpha 0.1f          /* opacité du second quad (lueur) par rapport au premier
                                                 * EN: opacity of the second quad (glow) relative to the first */

/* Écart aléatoire xMin + xSpan × rand / RAND_MAX | EN: Random spread xMin + xSpan × rand / RAND_MAX */
static float GLI_fn_xRandomOffset(float xMin, float xSpan)
{
    return xMin + xSpan * (float)rand() / GLI_C_xBeeRandMax;
}

/* Coordonnées de texture des quads de l'éclair : (0,0), (1,0), (1,1), (0,1)
 * EN: Texture coordinates of the lightning quads: (0,0), (1,0), (1,1), (0,1) */
static const float GLI_a8_xLightningQuadUV[8] = { 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f };

/* Quad d'un segment de l'éclair, de largeur GLI_g_stSpriteGenSide (relu à chaque composante, comme l'original) :
 * P − S, P + S, Q + S, Q − S
 * EN: Quad of a lightning segment, of width GLI_g_stSpriteGenSide (reread at each component, like the original):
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
 * transmet).
 *
 * EN: lightning from p_stEnd to p_stStart in seven segments (camera-facing quads of width xSize, identity world
 * matrix) in the rain buffer; the six intermediate points are randomly offset in X and Y by ±L/14
 * (L = length). Opacity drawn at random (also set as global alpha); at each bend, a second paler quad
 * (glow) toward a further offset point. Returns the result of the last Direct3D call (which the original caller
 * passes on). */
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

    /* pas d'un segment, écart latéral | EN: step of a segment, lateral offset */
    stDelta.xX = p_stStart->xX - p_stEnd->xX;
    stDelta.xY = p_stStart->xY - p_stEnd->xY;
    stDelta.xZ = p_stStart->xZ - p_stEnd->xZ;
    stStep.xX = stDelta.xX / (float)GLI_C_lLightningSegments;
    stStep.xY = stDelta.xY / (float)GLI_C_lLightningSegments;
    stStep.xZ = stDelta.xZ / (float)GLI_C_lLightningSegments;
    xAmplitude = (float)sqrt(stDelta.xZ * stDelta.xZ + (stDelta.xX * stDelta.xX + stDelta.xY * stDelta.xY));
    xAmplitude = xAmplitude * GLI_C_xLightningAmplitude;
    /* direction normée (calculée par l'original, inutilisée)
     * EN: normalized direction (computed by the original, unused) */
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

    /* opacité et bornes des écarts | EN: opacity and offset bounds */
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
        /* troisième réel ignoré par l'appelée (l'original y laisse la composante Y de la direction)
         * EN: third float ignored by the callee (the original leaves the Y component of the direction there) */
        GLI_v_CalculateVectorsFor3DRain(&stInvCamera, &stDir.xX, xSize, 1.0f, stDir.xY);
        GLI_fn_vPutLightningQuad(&stPrev, &stNext, ulColor, ulColor);
        if (i != GLI_C_lLightningSegments - 1) {
            /* lueur : du coude vers un point encore écarté (X, Y et Z)
             * EN: glow: from the bend toward a further offset point (X, Y and Z) */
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

/* ==== Jeu de lumières transmis à Direct3D ================================================================
 * EN: ==== Light set sent to Direct3D ========================================================================= */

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
#define GLI_C_ulD3DMaterialSourceColor1 1       /* D3DMCS_COLOR1 : couleur des sommets
                                                 * EN: D3DMCS_COLOR1: vertex color */
#define GLI_C_xOutlineDiffuse 0.2f              /* diffuse du matériau en mode contour
                                                 * EN: diffuse of the material in outline mode */
#define GLI_C_xOutlineEmissiveScale 0.0039f     /* octet de GLI_g_ulOutlineColor -> émissive (≈ 1/255)
                                                 * EN: byte of GLI_g_ulOutlineColor -> emissive (≈ 1/255) */
#define GLI_C_xCharacterDiffuseScale 0.75f      /* personnage, élément multitexture « personnages »
                                                 * EN: character, "characters" multitexture element */
#define GLI_C_xCharacterScale 0.5f              /* personnage : couleurs réduites de moitié
                                                 * EN: character: colors halved */
#define GLI_C_xPointAttenuationScale 9.0f       /* lumière sphérique : atténuation 1 = 9 / xFar
                                                 * EN: spherical light: attenuation 1 = 9 / xFar */
#define GLI_C_xCharPointRangeScale 1.5f         /* lumière de type 8 : portée 1,5 × xFar
                                                 * EN: type 8 light: range 1.5 × xFar */
#define GLI_C_xCharPointAttenuationScale 10.0f  /* lumière de type 8 : atténuation 2 = 10 / xFar
                                                 * EN: type 8 light: attenuation 2 = 10 / xFar */
#define GLI_C_xFloatMax 0x1.fffffep+127f        /* __float_max de la bibliothèque C (FLT_MAX)
                                                 * EN: __float_max of the C library (FLT_MAX) */

extern GLI_tdstD3DMaterial GLI_DX8_g_stMaterial;
extern MTH3D_tdstVector GLI_g_stCharacterLightColor;
extern ubiU8 GLI_g_bWorldSpritesInDrawing;

/* Couleur ARGB d'une couleur réelle (composantes × 255, conversion non signée de la bibliothèque)
 * EN: ARGB color of a float color (components × 255, unsigned conversion of the library) */
static ubiU32 GLI_fn_ulColorToARGB(const GEO_tdstColor *p_stColor)
{
    ubiU32 ulR = GLI_fn_ulFloatToU32(GLI_C_xAlphaToByte * p_stColor->xR);
    ubiU32 ulA = GLI_fn_ulFloatToU32(GLI_C_xAlphaToByte * p_stColor->xA);
    ubiU32 ulG = GLI_fn_ulFloatToU32(GLI_C_xAlphaToByte * p_stColor->xG);
    ubiU32 ulB = GLI_fn_ulFloatToU32(GLI_C_xAlphaToByte * p_stColor->xB);

    return (ulB & 0xFFu) | ((ulG << 8) & 0xFF00u) | ((ulA << 24) | ((ulR << 16) & 0x00FF0000u));
}

/* État de rendu mémorisé *p_ulCached mis à ulValue (appel au pilote seulement s'il change)
 * EN: Cached render state *p_ulCached set to ulValue (driver call only if it changes) */
static void GLI_fn_vSetCachedRenderState(ubiU32 *p_ulCached, ubiU32 eState, ubiU32 ulValue)
{
    if (*p_ulCached != ulValue) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, eState, ulValue);
        *p_ulCached = ulValue;
    }
}

/* Mode multitexture du premier élément « triangles indexés » de l'objet courant (0 s'il n'y en a pas). Sic : le
 * type de l'élément est lu avant la vérification du rang (une case au-delà de la table quand aucun ne convient).
 * EN: Multitexture mode of the first "indexed triangles" element of the current object (0 if there is none). Sic:
 * the element type is read before the rank check (one slot past the table when none matches). */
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
 * directionnelles ; ambiantes « bIsPainting ») ; les lumières en trop du jeu précédent sont éteintes.
 *
 * EN: send the current light set to the driver: draw masks, Direct3D material (diffuse and
 * emissive of the current material, white without emissive for an object with precomputed lighting or a world
 * sprite, gray and outline color in outline mode, reduced for a character, set alpha), lighting off or on,
 * color source (vertices if precomputed lighting), ambient, then Direct3D lights (point, spot,
 * directional; "bIsPainting" ambients); the extra lights of the previous set are turned off. */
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

    /* matériau | EN: material */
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

    /* jeu déjà transmis : rien d'autre (sauf pendant les sprites du monde)
     * EN: set already sent: nothing else (except during world sprites) */
    if ((GLI_BIG_GLOBALS->p_stZList->ulLightSetFlags & GLI_C_ulLightSetSent) && GLI_g_bWorldSpritesInDrawing == 0)
        return;
    /* éclairage coupé : sprites du monde, ou éclairage précalculé sans lumière ni ambiante
     * EN: lighting off: world sprites, or precomputed lighting without light or ambient */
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
        /* éclairage précalculé : couleurs des sommets, ambiante du matériau
         * EN: precomputed lighting: vertex colors, material ambient */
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

    /* lumières du jeu précédent en trop éteintes | EN: extra lights of the previous set turned off */
    for (ulSet = p_stSet->ucNbLights; (ubiU8)ulSet < GLI_BIG_GLOBALS->p_stZList->ulNbEnabledD3DLights; ulSet++)
        IDirect3DDevice8_LightEnable(GLI_DX8_g_p_stDevice, (ubiU8)ulSet, 0);

    /* lumières du jeu | EN: lights of the set */
    for (ulSet = 0, ulD3DLight = 0; (ubiU8)ulSet < p_stSet->ucNbLights; ulSet++) {
        GLI_tdstLight *p_stSrc;
        float *p_xColor;

        memset(&stLight, 0, sizeof(stLight));
        p_xColor = &p_stSet->a_p_stLights[ulSet]->stColor.xR;
        p_stSrc = p_stSet->a_p_stLights[ulSet];
        switch ((ubiS32)p_stSrc->lTypeOfLight) {
        case GLI_C_lSphericalLight:
            if (bSendingCharacter != 0)
                continue;               /* pas de lumière sphérique sur un personnage
                                         * EN: no spherical light on a character */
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
            /* directionnelle de couleur atténuée (GLI_vSendObjectToLights), portée infinie
             * EN: directional with attenuated color (GLI_vSendObjectToLights), infinite range */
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
            /* ambiante : couleur entière en ambiante, diffuse et spéculaire blanches
             * EN: ambient: full color as ambient, white diffuse and specular */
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

/* ==== Envoi d'un élément de triangles indexés au pilote ==================================================
 * EN: ==== Sending an indexed triangles element to the driver ================================================ */

#define GLI_C_ulTexPropWater 0x00000200u        /* ulTextureProperties : surface d'eau (textures rendues par WAT)
                                                 * EN: ulTextureProperties: water surface (textures rendered by WAT) */
#define GLI_C_ulTexPropWaterFx 0x00001000u      /* effet d'eau (WaterFx) | EN: water effect (WaterFx) */
#define GLI_C_ulTexPropGrass 0x00002000u        /* herbe (GrassFx) | EN: grass (GrassFx) */
#define GLI_C_ulTexPropFireFx 0x00004000u       /* effet de feu (FireFx) | EN: fire effect (FireFx) */
#define GLI_C_ulMultiTextureNotDrawn 2          /* ulMultiTextureType : élément non dessiné
                                                 * EN: ulMultiTextureType: element not drawn */
#define GLI_C_ulMultiTextureSecondStage 3       /* ulMultiTextureMode : la passe commence au second étage
                                                 * EN: ulMultiTextureMode: the pass starts at the second stage */
#define GLI_C_lNoForcedStage (-1)               /* lValue4c : pas d'étage imposé (étage de reflet sinon)
                                                 * EN: lValue4c: no forced stage (reflection stage otherwise) */
#define GLI_C_ulBaseVertexWords 7               /* position, normale, couleur | EN: position, normal, color */
#define GLI_C_lVertexColorWord 6                /* mot de la couleur (position et normale avant)
                                                 * EN: color word (position and normal before it) */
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
 * sans normale
 * EN: Size of a vertex in bytes according to its format: 7 words, 2 more per coordinate set (1 to 4), 3 fewer
 * without a normal */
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

/* Table des transparences par sommet de l'objet courant (une table de réels par source, NULL : aucune)
 * EN: Table of per-vertex transparencies of the current object (one float table per source, NULL: none) */
static MTH_tdxReal **GLI_fn_d_p_xVertexTransparency(void)
{
    return (MTH_tdxReal **)GLI_BIG_GLOBALS->p_stCurrentObject->d_dfVertexTransparency;
}

/* Étage 1 : état mémorisé *p_ulCached mis à ulValue (appel au pilote seulement s'il change)
 * EN: Stage 1: cached state *p_ulCached set to ulValue (driver call only if it changes) */
static void GLI_fn_vSetStage1State(ubiU32 *p_ulCached, ubiU32 eType, ubiU32 ulValue)
{
    if (*p_ulCached != ulValue) {
        IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 1, eType, ulValue);
        *p_ulCached = ulValue;
    }
}

/* Flux et index de l'élément posés (second flux : tampon de l'étage, nuanceur de sommets du pilote)
 * EN: Element streams and index set (second stream: stage buffer, driver vertex shader) */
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
 * par sommet de l'objet (et remis opaque quand elle disparaît). Étage 1 coupé après les passes multitexture.
 * EN: draw an indexed triangles element, one pass per material stage (GLI_DX8_bPrepareNextRenderState
 * prepares the next one): water (WAT), water and fire effects (first pass only), otherwise triangles (list, or
 * strip then list) for each grass layer. Without a second stream, vertex alpha is copied from the object's
 * per-vertex transparency (and set back to opaque when it disappears). Stage 1 off after multitexture passes. */
void GLI_DRV_xSendElementTIToClip_TRIANGLES(void *p_vElement)
{
    GEO_tdstElementIndexedTriangles *p_stElement = (GEO_tdstElementIndexedTriangles *)p_vElement;
    GLI_tdstDX8ElementData *p_stData = (GLI_tdstDX8ElementData *)p_stElement->p_stDX8Data;
    GLI_tdstDX8StageState *p_stStage1 = &GLI_DX8_g_stTextureStages.a_stStages[1];
    GLI_tdstMaterial *p_stMat;
    ubiU32 ulIndex;
    ACP_tdxBool bAlphaFromVT = 1;     /* l'alpha des sommets vient de la transparence (sinon remis opaque)
                                       * EN: vertex alpha comes from the transparency (otherwise set back to opaque) */

    if ((p_stElement->hMaterial->a_stMultiMaterial[0].ulTextureProperties & GLI_C_ulTexPropGrass) == GLI_C_ulTexPropGrass)
        GrassFx_vSetCurrentGrass(p_stElement);
    if (p_stElement->hMaterial->ulMultiTextureType == GLI_C_ulMultiTextureNotDrawn)
        return;
    ulIndex = p_stElement->ulMultiTextureMode == GLI_C_ulMultiTextureSecondStage;
    if (p_stElement->lValue4c != GLI_C_lNoForcedStage)
        ulIndex = (ubiU32)p_stElement->lValue4c;
    p_stMat = GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial;
    if (p_stMat->ulLastModified > p_stData->ulMaterialLastModified) {
        p_stData->ulMaterialLastModified = p_stMat->ulLastModified;
        if (GLI_g_p_stCurrentIPO != NULL)
            GLI_vApplyChangesToObjectRLI(GLI_g_p_stCurrentIPO);
    }

    do {
        GLI_tdstMultiTextureMaterial *p_stStage = &p_stElement->hMaterial->a_stMultiMaterial[ulIndex];

        if ((p_stStage->ulTextureProperties & GLI_C_ulTexPropWater) == GLI_C_ulTexPropWater) {
            WAT_vRenderTextures();
            goto L_NextPass;
        }

        /* alpha des sommets (sans second flux) | EN: vertex alpha (without second stream) */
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
                 GLI_BIG_GLOBALS->bLightMapSent != 0)) {
                /* plus de transparence : sommets remis opaques
                 * EN: no more transparency: vertices set back to opaque */
                ubiU8 *p_ucVertex;
                ubiU32 ulBytes, ulNb;

                bAlphaFromVT = 0;
                if (IDirect3DVertexBuffer8_Lock(p_stData->p_stVertexBuffer, 0, 0, &p_ucVertex, 0) < 0)
                    return;
                ulBytes = GLI_fn_ulDX8VertexBytes(ulFormat);
                ulNb = p_stData->ulNbVertices;
                do {    /* sic : au moins un sommet (ulNbVertices nul : 2^32 tours)
                         * EN: sic: at least one vertex (ulNbVertices zero: 2^32 iterations) */
                    ((ubiU32 *)p_ucVertex)[GLI_C_lVertexColorWord] |= GLI_C_ulOpaqueAlphaMask;
                    p_ucVertex += ulBytes;
                } while (--ulNb != 0);
                IDirect3DVertexBuffer8_Unlock(p_stData->p_stVertexBuffer);
            }
            if (GLI_BIG_GLOBALS->bLightMapSent == 0 &&
                GLI_fn_d_p_xVertexTransparency()[p_stElement->hMaterial->a_stMultiMaterial[ulIndex].ulVTSource] != NULL) {
                /* alpha de chaque sommet = 255 × transparence de son point
                 * EN: alpha of each vertex = 255 × transparency of its point */
                ubiS16 *p_xPoint = &p_stData->a_xVertexIndices[0];
                ubiU32 ulFormat2 = p_stData->ulVertexFormat;
                ubiU8 *p_ucVertex;
                ubiU32 ulBytes, ulNb;

                bAlphaFromVT = 1;
                if (IDirect3DVertexBuffer8_Lock(p_stData->p_stVertexBuffer, 0, 0, &p_ucVertex, 0) < 0)
                    return;
                ulBytes = GLI_fn_ulDX8VertexBytes(ulFormat2);
                ulNb = p_stData->ulNbVertices;
                do {    /* sic : au moins un sommet | EN: sic: at least one vertex */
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
                    /* bande de triangles, puis le reste en liste | EN: triangle strip, then the rest as a list */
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

        /* passes multitexture : étage 1 coupé | EN: multitexture passes: stage 1 off */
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
            break;              /* étage imposé : une seule passe | EN: forced stage: a single pass */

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
