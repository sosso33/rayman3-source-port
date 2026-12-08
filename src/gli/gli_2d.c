/*
 * gli_2d.c — module GLI, lot affsys : sprites et rectangles 2D (tampon de sommets transformés des sprites,
 * 4 sommets par quad, dessinés aussitôt par le tampon d'index des quads).
 * Comportement Direct3D 8 exact (macros IDirect3DDevice8_… de gli_dx8.h) : la future couche d'abstraction du rendu
 * reprendra ces appels.
 * Globales : src/gli/globals.tsv, src/txt/globals.tsv.
 */
#include "gli.h"
#include "gli_dx8.h"
#include "../platform/r3_port.h"

extern IDirect3DDevice8 *GLI_DX8_g_p_stDevice;
extern IDirect3DIndexBuffer8 *GLI_g_p_stQuadIndexBuffer;
extern IDirect3DVertexBuffer8 *GLI_g_p_stSpriteVertexBuffer;
extern GLI_tdstSpriteVertex *GLI_g_p_vSpriteVertices;
extern ubiU32 GLI_g_ulNbSpriteVertices;
extern ubiU32 GLI_g_bTextureTransformUsed;
extern ubiS8 TXT_g_ucDrawState;
extern ubiU8 TXT_g_a3_ucGradientColor[3];

void GLI_fn_vSetRenderParametersBeforeTransparencyFace(void);

#define GLI_C_xPercent 100.0f
#define GLI_C_xSpriteZ 0.0f
#define GLI_C_xSpriteRHW 0.99999f
#define GLI_C_ulDrawMask2DSprite 0xFFFFFBF7u    /* -1033 : masque de dessin des sprites 2D (supposé) */
#define GLI_C_ulDrawMask2DRectangle 0xFFFFFBFFu /* -1025 */
#define GLI_C_ulRenderFlagTransparent 0x8000u   /* BIG->ulRenderFlags : rendu transparent */
#define GLI_C_xHalf 0.5f
#define GLI_C_xRotatePi 3.1416f                 /* valeur approchée de pi du code */
#define GLI_C_xColorScale 255.0f

/* Verrouille le tampon des sprites pour 4 sommets de plus : à la suite (D3DLOCK_NOOVERWRITE) s'il reste de la
 * place, sinon tampon vidé (D3DLOCK_DISCARD) et profondeur des 1000 sommets remise. Faux (sommets à NULL) si le
 * verrouillage échoue */
static ACP_tdxBool GLI_fn_bLockSpriteVertices(void)
{
    ubiU32 i;

    if (GLI_g_ulNbSpriteVertices + 4 <= GLI_C_ulMaxSpriteVertices) {
        if (IDirect3DVertexBuffer8_Lock(GLI_g_p_stSpriteVertexBuffer, 0, 0, (ubiU8 **)&GLI_g_p_vSpriteVertices,
                                        D3DLOCK_NOOVERWRITE) < 0) {
            GLI_g_p_vSpriteVertices = NULL;
            return 0;
        }
        return 1;
    }
    if (IDirect3DVertexBuffer8_Lock(GLI_g_p_stSpriteVertexBuffer, 0, 0, (ubiU8 **)&GLI_g_p_vSpriteVertices,
                                    D3DLOCK_DISCARD) < 0) {
        GLI_g_p_vSpriteVertices = NULL;
        return 0;
    }
    for (i = 0; i < GLI_C_ulMaxSpriteVertices; i++) {
        GLI_g_p_vSpriteVertices[i].fZ = GLI_C_xSpriteZ;
        GLI_g_p_vSpriteVertices[i].fRHW = GLI_C_xSpriteRHW;
    }
    GLI_g_ulNbSpriteVertices = 0;
    return 1;
}

/* Sommet k du quad en cours (relu à chaque accès, comme l'original) */
#define GLI_M_stQuadVertex(k) (GLI_g_p_vSpriteVertices[GLI_g_ulNbSpriteVertices + (k)])

/* Déverrouille le tampon et dessine le quad en cours (brouillard coupé le temps du dessin) */
static void GLI_fn_vDrawSpriteQuad(void)
{
    ubiS32 bFog;

    IDirect3DVertexBuffer8_Unlock(GLI_g_p_stSpriteVertexBuffer);
    bFog = GLI_BIG_GLOBALS->bFogIsOn;
    GLI_vFogOff();
    IDirect3DDevice8_SetIndices(GLI_DX8_g_p_stDevice, GLI_g_p_stQuadIndexBuffer, GLI_g_ulNbSpriteVertices);
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, GLI_g_p_stSpriteVertexBuffer,
                                     sizeof(GLI_tdstSpriteVertex));
    IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, GLI_C_ulSpriteVertexFVF);
    IDirect3DDevice8_DrawIndexedPrimitive(GLI_DX8_g_p_stDevice, D3DPT_TRIANGLELIST, 0, 4, 0, 2);
    GLI_g_ulNbSpriteVertices += 4;
    if (bFog == 1)
        GLI_vFogOn();
}

/* Pourcentage de la fenêtre de rendu -> pixels */
static void GLI_fn_vPercentToPixel(float *p_xValue, ubiU32 ulSize, ubiS32 lOffset)
{
    *p_xValue = R3_FMA(*p_xValue / GLI_C_xPercent, (float)ulSize, (float)lOffset);
}

/* 0x1091a0 : début d'un sprite 2D : coordonnées en pourcentage converties en pixels de la fenêtre, matériau choisi
 * (masque de dessin des sprites 2D), tampon verrouillé, couleur des quatre sommets (dégradé si TXT_g_ucDrawState) */
void GLI_vBegin2DSpriteWithPercent(GLD_tdstViewportAttributes *p_stVpt, float *p_xX1, float *p_xY1, float *p_xX2,
                                   float *p_xY2, GLI_tdstMaterial *p_stMaterial)
{
    ubiU32 ulColor, ulBottomColor;

    GLI_fn_vPercentToPixel(p_xX2, p_stVpt->ulWidth, p_stVpt->lLeft);
    GLI_fn_vPercentToPixel(p_xY1, p_stVpt->ulHeight, p_stVpt->lTop);
    GLI_fn_vPercentToPixel(p_xX1, p_stVpt->ulWidth, p_stVpt->lLeft);
    GLI_fn_vPercentToPixel(p_xY2, p_stVpt->ulHeight, p_stVpt->lTop);
    *p_xY1 = *p_xY1 * 1.0f;       /* sans effet, comme l'original */
    *p_xY2 = *p_xY2 * 1.0f;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = p_stMaterial;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->xMaterialType = GLI_C_ulDrawMask2DSprite;
    GLI_BIG_GLOBALS->ulDrawMask = GLI_C_ulDrawMask2DSprite;
    GLI_BIG_GLOBALS->ulCurrentDrawMask = GLI_C_ulDrawMask2DSprite;
    GLI_DRV_vBeginNewLightSet();
    GLI_BIG_GLOBALS->p_stCurrentObject = NULL;
    GLI_vDoMaterialSelection();
    GLI_BIG_GLOBALS->bTextureWithAlpha = 1;
    if (!GLI_fn_bLockSpriteVertices())
        return;
    if (GLI_BIG_GLOBALS->ulRenderFlags & GLI_C_ulRenderFlagTransparent) {
        GLI_fn_vSetRenderParametersBeforeTransparencyFace();
        GLI_vDoTransparentTextureSelection();
    }
    if (TXT_g_ucDrawState != 0) {
        /* dégradé : haut blanc, bas de la couleur du texte (alpha du matériau) */
        ulColor = GLI_BIG_GLOBALS->ulCurrentMaterialColor;
        ulBottomColor = (ulColor & 0xFF000000u) | 0x00FFFFFFu;
        GLI_M_stQuadVertex(1).ulColor = ulBottomColor;
        GLI_M_stQuadVertex(0).ulColor = ulBottomColor;
        ulBottomColor = (ulColor & 0xFF000000u) | ((ubiU32)TXT_g_a3_ucGradientColor[0] << 16)
                        | ((ubiU32)TXT_g_a3_ucGradientColor[1] << 8) | TXT_g_a3_ucGradientColor[2];
        GLI_M_stQuadVertex(3).ulColor = ulBottomColor;
        GLI_M_stQuadVertex(2).ulColor = ulBottomColor;
    } else {
        ulColor = GLI_BIG_GLOBALS->ulCurrentMaterialColor;
        GLI_M_stQuadVertex(3).ulColor = ulColor;
        GLI_M_stQuadVertex(2).ulColor = ulColor;
        GLI_M_stQuadVertex(1).ulColor = ulColor;
        GLI_M_stQuadVertex(0).ulColor = ulColor;
    }
}

/* Positions du quad : sommets 0 (X1, Y1), 1 (X2, Y1), 2 (X2, Y2), 3 (X1, Y2) */
static void GLI_fn_vSetQuadPositions(float xX1, float xY1, float xX2, float xY2)
{
    GLI_M_stQuadVertex(2).fX = xX2;
    GLI_M_stQuadVertex(1).fX = xX2;
    GLI_M_stQuadVertex(3).fX = xX1;
    GLI_M_stQuadVertex(0).fX = xX1;
    GLI_M_stQuadVertex(1).fY = xY1;
    GLI_M_stQuadVertex(0).fY = xY1;
    GLI_M_stQuadVertex(3).fY = xY2;
    GLI_M_stQuadVertex(2).fY = xY2;
}

/* 0x108ec0 : sprite 2D (coordonnées en pourcentage de la fenêtre), texture entière retournée verticalement */
void GLI_vDraw2DSpriteWithPercent(GLD_tdstViewportAttributes *p_stVpt, float xX1, float xY1, float xX2, float xY2,
                                  GLI_tdstMaterial *p_stMaterial)
{
    GLI_vBegin2DSpriteWithPercent(p_stVpt, &xX1, &xY1, &xX2, &xY2, p_stMaterial);
    GLI_fn_vSetQuadPositions(xX1, xY1, xX2, xY2);
    GLI_M_stQuadVertex(0).fU = 0.0f;
    GLI_M_stQuadVertex(1).fU = 1.0f;
    GLI_M_stQuadVertex(2).fU = 1.0f;
    GLI_M_stQuadVertex(3).fU = 0.0f;
    GLI_M_stQuadVertex(0).fV = 1.0f;
    GLI_M_stQuadVertex(1).fV = 1.0f;
    GLI_M_stQuadVertex(2).fV = 0.0f;
    GLI_M_stQuadVertex(3).fV = 0.0f;
    GLI_fn_vDrawSpriteQuad();
}

/* 0x108bb0 : sprite 2D (pourcentages) avec coordonnées de texture : U de xU1 à xU2, V de 1 - xV1 à 1 - xV2 */
void GLI_vDraw2DSpriteWithPercentAndUVs(GLD_tdstViewportAttributes *p_stVpt, float xX1, float xY1, float xX2,
                                        float xY2, float xU1, float xU2, float xV1, float xV2,
                                        GLI_tdstMaterial *p_stMaterial)
{
    float xTopV, xBottomV;

    GLI_vBegin2DSpriteWithPercent(p_stVpt, &xX1, &xY1, &xX2, &xY2, p_stMaterial);
    xTopV = 1.0f - xV1;
    xBottomV = 1.0f - xV2;
    GLI_fn_vSetQuadPositions(xX1, xY1, xX2, xY2);
    GLI_M_stQuadVertex(0).fU = xU1;
    GLI_M_stQuadVertex(1).fU = xU2;
    GLI_M_stQuadVertex(2).fU = xU2;
    GLI_M_stQuadVertex(3).fU = xU1;
    GLI_M_stQuadVertex(0).fV = xTopV;
    GLI_M_stQuadVertex(1).fV = xTopV;
    GLI_M_stQuadVertex(2).fV = xBottomV;
    GLI_M_stQuadVertex(3).fV = xBottomV;
    GLI_fn_vDrawSpriteQuad();
}

/* 0x1087a0 : sprite 2D (pourcentages, coordonnées de texture) tourné de xAngle autour de son centre : sommets sur
 * le cercle circonscrit, aux angles pi - xAngle ± a et -xAngle ± a (a : angle de la diagonale) */
void GLI_vDraw2DSpriteAndRotateWithPercentAndUVs(GLD_tdstViewportAttributes *p_stVpt, float xX1, float xY1,
                                                 float xX2, float xY2, float xU1, float xU2, float xV1, float xV2,
                                                 float xAngle, GLI_tdstMaterial *p_stMaterial)
{
    float xDX, xDY, xRadius, xCenterX, xCenterY, xDiagonal, xMinusAngle, xPiMinusAngle, xTheta, xV1Flip, xV2Flip;

    GLI_vBegin2DSpriteWithPercent(p_stVpt, &xX1, &xY1, &xX2, &xY2, p_stMaterial);
    xDY = xY2 - xY1;
    xDX = xX2 - xX1;
    xRadius = (float)sqrt(R3_FMA(xDX, xDX, xDY * xDY)) * GLI_C_xHalf;
    xCenterX = R3_FMA(xDX, GLI_C_xHalf, xX1);
    xCenterY = R3_FMA(xDY, GLI_C_xHalf, xY1);
    xDiagonal = (float)atan(xDY / xDX);
    xMinusAngle = -xAngle;
    xPiMinusAngle = GLI_C_xRotatePi + xMinusAngle;

    xTheta = xPiMinusAngle - xDiagonal;
    GLI_M_stQuadVertex(0).fX = R3_FMA(xRadius, (float)cos(xTheta), xCenterX);
    GLI_M_stQuadVertex(0).fY = R3_FMA(xRadius, (float)sin(xTheta), xCenterY);
    xTheta = xMinusAngle + xDiagonal;
    GLI_M_stQuadVertex(1).fX = R3_FMA(xRadius, (float)cos(xTheta), xCenterX);
    GLI_M_stQuadVertex(1).fY = R3_FMA(xRadius, (float)sin(xTheta), xCenterY);
    xTheta = xMinusAngle - xDiagonal;
    GLI_M_stQuadVertex(2).fX = R3_FMA(xRadius, (float)cos(xTheta), xCenterX);
    GLI_M_stQuadVertex(2).fY = R3_FMA(xRadius, (float)sin(xTheta), xCenterY);
    xTheta = xPiMinusAngle + xDiagonal;
    GLI_M_stQuadVertex(3).fX = R3_FMA(xRadius, (float)cos(xTheta), xCenterX);
    GLI_M_stQuadVertex(3).fY = R3_FMA(xRadius, (float)sin(xTheta), xCenterY);

    xV1Flip = 1.0f - xV1;
    xV2Flip = 1.0f - xV2;
    GLI_M_stQuadVertex(3).fU = xU1;
    GLI_M_stQuadVertex(2).fU = xU2;
    GLI_M_stQuadVertex(1).fU = xU2;
    GLI_M_stQuadVertex(0).fU = xU1;
    GLI_M_stQuadVertex(3).fV = xV1Flip;
    GLI_M_stQuadVertex(2).fV = xV1Flip;
    GLI_M_stQuadVertex(1).fV = xV2Flip;
    GLI_M_stQuadVertex(0).fV = xV2Flip;
    GLI_fn_vDrawSpriteQuad();
}

/* État de rendu mémorisé : posé seulement s'il change */
static void GLI_fn_vSetRenderState(ubiU32 *p_ulCached, ubiU32 eState, ubiU32 ulValue)
{
    if (*p_ulCached != ulValue) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, eState, ulValue);
        *p_ulCached = ulValue;
    }
}

/* État de l'étage 0 mémorisé : posé seulement s'il change */
static void GLI_fn_vSetStage0State(ubiU32 *p_ulCached, ubiU32 eType, ubiU32 ulValue)
{
    if (*p_ulCached != ulValue) {
        IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 0, eType, ulValue);
        *p_ulCached = ulValue;
    }
}

/* 0x107ed0 : rectangle 2D en pixels (abscisses xX1, xX2, ordonnées xY1, xY2, tronquées à l'entier), d'une couleur
 * ARGB ; sans matériau, couleur des sommets seule (sans texture) mélangée par son alpha ; sans profondeur ni
 * brouillard */
void GLI_vDraw2DRectangleWithColor(float xX1, float xX2, float xY1, float xY2, GLI_tdstMaterial *p_stMaterial,
                                   ubiU32 ulColor)
{
    GLI_tdstDX8RenderStates *p_stRS = &GLI_DX8_g_stRenderStates;
    GLI_tdstDX8StageState *p_stStage0 = &GLI_DX8_g_stTextureStages.a_stStages[0];
    ubiS32 bFog;

    if (!GLI_fn_bLockSpriteVertices())
        return;
    GLI_M_stQuadVertex(3).ulColor = ulColor;
    GLI_M_stQuadVertex(2).ulColor = ulColor;
    GLI_M_stQuadVertex(1).ulColor = ulColor;
    GLI_M_stQuadVertex(0).ulColor = ulColor;
    GLI_M_stQuadVertex(3).fX = (float)R3_FloatToS32(xX1);
    GLI_M_stQuadVertex(0).fX = (float)R3_FloatToS32(xX1);
    GLI_M_stQuadVertex(1).fY = (float)R3_FloatToS32(xY1);
    GLI_M_stQuadVertex(0).fY = (float)R3_FloatToS32(xY1);
    GLI_M_stQuadVertex(2).fX = (float)R3_FloatToS32(xX2);
    GLI_M_stQuadVertex(1).fX = (float)R3_FloatToS32(xX2);
    GLI_M_stQuadVertex(3).fY = (float)R3_FloatToS32(xY2);
    GLI_M_stQuadVertex(2).fY = (float)R3_FloatToS32(xY2);
    GLI_M_stQuadVertex(0).fU = 1.0f;
    GLI_M_stQuadVertex(1).fU = 0.0f;
    GLI_M_stQuadVertex(2).fU = 0.0f;
    GLI_M_stQuadVertex(3).fU = 1.0f;
    GLI_M_stQuadVertex(0).fV = 0.0f;
    GLI_M_stQuadVertex(1).fV = 0.0f;
    GLI_M_stQuadVertex(2).fV = 1.0f;
    GLI_M_stQuadVertex(3).fV = 1.0f;
    IDirect3DVertexBuffer8_Unlock(GLI_g_p_stSpriteVertexBuffer);
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = p_stMaterial;
    GLI_DRV_vBeginNewLightSet();
    GLI_BIG_GLOBALS->p_stCurrentObject = NULL;
    GLI_BIG_GLOBALS->bTextureWithAlpha = 1;
    if (p_stMaterial == NULL) {
        if (p_stStage0->p_stTexture != NULL) {
            IDirect3DDevice8_SetTexture(GLI_DX8_g_p_stDevice, 0, NULL);
            p_stStage0->p_stTexture = NULL;
        }
        GLI_fn_vSetRenderState(&p_stRS->ulAlphaTestEnable, D3DRS_ALPHATESTENABLE, 0);
        GLI_fn_vSetRenderState(&p_stRS->ulAlphaBlendEnable, D3DRS_ALPHABLENDENABLE, 1);
        GLI_fn_vSetStage0State(&p_stStage0->ulColorOp, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
        GLI_fn_vSetStage0State(&p_stStage0->ulColorArg1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        GLI_fn_vSetStage0State(&p_stStage0->ulColorArg2, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        GLI_fn_vSetStage0State(&p_stStage0->ulAlphaOp, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
        GLI_fn_vSetStage0State(&p_stStage0->ulAlphaArg1, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        GLI_fn_vSetStage0State(&p_stStage0->ulAlphaArg2, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
        GLI_fn_vSetRenderState(&p_stRS->ulSrcBlend, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        GLI_fn_vSetRenderState(&p_stRS->ulDestBlend, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    } else {
        GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->xMaterialType = GLI_C_ulDrawMask2DRectangle;
        GLI_BIG_GLOBALS->ulDrawMask = GLI_C_ulDrawMask2DRectangle;
        GLI_BIG_GLOBALS->ulCurrentDrawMask = GLI_C_ulDrawMask2DRectangle;
        GLI_vDoMaterialSelection();
        GLI_vDoTransparentTextureSelection();
    }
    GLI_fn_vSetRenderState(&p_stRS->ulZWriteEnable, D3DRS_ZWRITEENABLE, 0);
    GLI_fn_vSetRenderState(&p_stRS->ulZFunc, D3DRS_ZFUNC, D3DCMP_ALWAYS);
    GLI_fn_vSetRenderState(&p_stRS->ulZEnable, D3DRS_ZENABLE, 0);
    bFog = GLI_BIG_GLOBALS->bFogIsOn;
    GLI_vFogOff();
    GLI_fn_vSetRenderState(&p_stRS->ulFogEnable, D3DRS_FOGENABLE, 0);
    IDirect3DDevice8_SetIndices(GLI_DX8_g_p_stDevice, GLI_g_p_stQuadIndexBuffer, GLI_g_ulNbSpriteVertices);
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, GLI_g_p_stSpriteVertexBuffer,
                                     sizeof(GLI_tdstSpriteVertex));
    IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, GLI_C_ulSpriteVertexFVF);
    IDirect3DDevice8_DrawIndexedPrimitive(GLI_DX8_g_p_stDevice, D3DPT_TRIANGLELIST, 0, 4, 0, 2);
    GLI_g_ulNbSpriteVertices += 4;
    GLI_fn_vSetRenderState(&p_stRS->ulZWriteEnable, D3DRS_ZWRITEENABLE, 1);
    GLI_fn_vSetRenderState(&p_stRS->ulZFunc, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
    GLI_fn_vSetRenderState(&p_stRS->ulZEnable, D3DRS_ZENABLE, 1);
    if (bFog == 1)
        GLI_vFogOn();
}

/* Composante de couleur 0-255 (tronquée) */
static ubiU32 GLI_fn_ulColorByte(float xValue)
{
    return (ubiU32)R3_FloatToS32(GLI_C_xColorScale * xValue) & 0xFFu;
}

/* 0x10ab60 : sprite 2D en pixels (décalés de l'origine de la fenêtre) : abscisses xX1, xX2, ordonnées xY1, xY2,
 * coordonnées de texture données ; couleur ambiante du matériau, alpha pondéré par l'alpha global ; transformation
 * des coordonnées de texture de l'étage 0 coupée si elle était posée */
void GLI_vDraw2DSpriteWithUV(GLD_tdstViewportAttributes *p_stVpt, float xX1, float xX2, float xY1, float xY2,
                             float xU1, float xU2, float xV1, float xV2, GLI_tdstMaterial *p_stMaterial)
{
    float xLeft = (float)p_stVpt->lLeft;     /* lus avant toute écriture, comme l'original */
    float xTop = (float)p_stVpt->lTop;
    float xLeft1, xLeft2, xTop1, xTop2;
    float xAlpha;
    ubiU32 ulColor;
    GLI_tdstDX8StageState *p_stStage0;
    ubiS32 bFog;

    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = p_stMaterial;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->xMaterialType = GLI_C_ulDrawMask2DRectangle;
    GLI_BIG_GLOBALS->ulDrawMask = GLI_C_ulDrawMask2DRectangle;
    xLeft1 = xX1 + xLeft;
    xTop1 = xY1 + xTop;
    xLeft2 = xX2 + xLeft;
    xTop2 = xY2 + xTop;
    GLI_BIG_GLOBALS->ulCurrentDrawMask = GLI_C_ulDrawMask2DRectangle;
    GLI_BIG_GLOBALS->p_stCurrentObject = NULL;
    GLI_DRV_vBeginNewLightSet();
    GLI_vDoMaterialSelection();
    GLI_BIG_GLOBALS->bTextureWithAlpha = 1;
    if (GLI_BIG_GLOBALS->ulRenderFlags & GLI_C_ulRenderFlagTransparent) {
        GLI_fn_vSetRenderParametersBeforeTransparencyFace();
        GLI_vDoTransparentTextureSelection();
    }
    if (!GLI_fn_bLockSpriteVertices())
        return;
    GLI_fn_vSetQuadPositions(xLeft1, xTop1, xLeft2, xTop2);
    xAlpha = GLI_fGetGlobalAlpha_Normalized();
    ulColor = (GLI_fn_ulColorByte(p_stMaterial->stAmbient.xR) << 16)
              | (GLI_fn_ulColorByte(p_stMaterial->stAmbient.xA * xAlpha) << 24)
              | (GLI_fn_ulColorByte(p_stMaterial->stAmbient.xG) << 8) | GLI_fn_ulColorByte(p_stMaterial->stAmbient.xB);
    GLI_M_stQuadVertex(3).ulColor = ulColor;
    GLI_M_stQuadVertex(2).ulColor = ulColor;
    GLI_M_stQuadVertex(1).ulColor = ulColor;
    GLI_M_stQuadVertex(0).ulColor = ulColor;
    GLI_M_stQuadVertex(3).fU = xU2;
    GLI_M_stQuadVertex(0).fU = xU2;
    GLI_M_stQuadVertex(2).fU = xU1;
    GLI_M_stQuadVertex(1).fU = xU1;
    GLI_M_stQuadVertex(1).fV = xV2;
    GLI_M_stQuadVertex(0).fV = xV2;
    GLI_M_stQuadVertex(3).fV = xV1;
    GLI_M_stQuadVertex(2).fV = xV1;
    IDirect3DVertexBuffer8_Unlock(GLI_g_p_stSpriteVertexBuffer);
    if (GLI_g_bTextureTransformUsed != 0) {
        p_stStage0 = &GLI_DX8_g_stTextureStages.a_stStages[0];
        if (0.0f != p_stStage0->xTextureTransformFlags) {
            IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 0, D3DTSS_TEXTURETRANSFORMFLAGS, 0);
            p_stStage0->xTextureTransformFlags = 0.0f;
        }
        GLI_g_bTextureTransformUsed = 0;
    }
    bFog = GLI_BIG_GLOBALS->bFogIsOn;
    GLI_vFogOff();
    IDirect3DDevice8_SetIndices(GLI_DX8_g_p_stDevice, GLI_g_p_stQuadIndexBuffer, GLI_g_ulNbSpriteVertices);
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, GLI_g_p_stSpriteVertexBuffer,
                                     sizeof(GLI_tdstSpriteVertex));
    IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, GLI_C_ulSpriteVertexFVF);
    IDirect3DDevice8_DrawIndexedPrimitive(GLI_DX8_g_p_stDevice, D3DPT_TRIANGLELIST, 0, 4, 0, 2);
    GLI_g_ulNbSpriteVertices += 4;
    if (bFog == 1)
        GLI_vFogOn();
}

/* ==== Quads du monde dessinés aussitôt (tampon 3D des sprites du monde) ============================== */

extern IDirect3DVertexBuffer8 *GLI_g_p_stVB3DVertexBuffer;
extern ubiS32 GLI_g_lFirstUndrawnVertexInVB3D;
extern ubiU32 GLI_g_ulCurrentVB3D;
extern GLI_tdstD3DMatrix GLI_DX8_g_stIdentityMatrix;

void GLI_vEndWorldSprites(void);

#define GLI_C_ulMaxWorldQuads 1000
#define GLI_C_ulVertex3DFVF 0x142u          /* D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1 */

/* Coupe la transformation des coordonnées de texture de l'étage 0 si elle a été posée */
static void GLI_fn_vResetTextureTransform(void)
{
    GLI_tdstDX8StageState *p_stStage0;

    if (GLI_g_bTextureTransformUsed != 0) {
        p_stStage0 = &GLI_DX8_g_stTextureStages.a_stStages[0];
        if (0.0f != p_stStage0->xTextureTransformFlags) {
            IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 0, D3DTSS_TEXTURETRANSFORMFLAGS, 0);
            p_stStage0->xTextureTransformFlags = 0.0f;
        }
        GLI_g_bTextureTransformUsed = 0;
    }
}

/* Sommet k du quad du monde en cours */
#define GLI_M_stWorldVertex(k) (GLI_g_d_stVB3D[GLI_g_lNbVerticesInVB3D + (k)])

/* 0x10c350 : dessine tout de suite le quad (p_xP1 … p_xP4, coordonnées du monde) d'une couleur ARGB, matrice monde
 * identité, après les sprites du monde en attente ; tampon 3D vidé (et alterné) quand il est plein */
void GLI_vDrawWorldQuadNow(float *p_xP1, float *p_xP2, float *p_xP3, float *p_xP4, ubiU32 ulColor)
{
    GLI_vEndWorldSprites();
    GLI_vDoTransparentTextureSelection();
    if ((ubiU32)(GLI_g_lNbVerticesInVB3D + 4) >> 2 >= GLI_C_ulMaxWorldQuads) {
        GLI_g_lNbVerticesInVB3D = 0;
        GLI_g_lFirstUndrawnVertexInVB3D = 0;
    }
    if (IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_WORLD, &GLI_DX8_g_stIdentityMatrix) < 0)
        return;
    if ((ubiU32)(GLI_g_lNbVerticesInVB3D + 4) >> 2 <= GLI_C_ulMaxWorldQuads) {
        if (IDirect3DVertexBuffer8_Lock(GLI_g_p_stVB3DVertexBuffer, 0, 0, (ubiU8 **)&GLI_g_d_stVB3D,
                                        D3DLOCK_NOOVERWRITE) < 0) {
            GLI_g_d_stVB3D = NULL;
            return;
        }
    } else {
        GLI_g_ulCurrentVB3D = 1 - GLI_g_ulCurrentVB3D;
        if (IDirect3DVertexBuffer8_Lock(GLI_g_p_stVB3DVertexBuffer, 0, 0, (ubiU8 **)&GLI_g_d_stVB3D,
                                        D3DLOCK_DISCARD) < 0) {
            GLI_g_d_stVB3D = NULL;
            return;
        }
        GLI_g_lNbVerticesInVB3D = 0;
        GLI_g_lFirstUndrawnVertexInVB3D = 0;
    }
    GLI_BIG_GLOBALS->p_stCurrentObject = NULL;
    R3_MemMove(&GLI_M_stWorldVertex(0), p_xP1, 3 * sizeof(float));
    R3_MemMove(&GLI_M_stWorldVertex(1), p_xP2, 3 * sizeof(float));
    R3_MemMove(&GLI_M_stWorldVertex(2), p_xP3, 3 * sizeof(float));
    R3_MemMove(&GLI_M_stWorldVertex(3), p_xP4, 3 * sizeof(float));
    GLI_M_stWorldVertex(3).ulColor = ulColor;
    GLI_M_stWorldVertex(2).ulColor = ulColor;
    GLI_M_stWorldVertex(1).ulColor = ulColor;
    GLI_M_stWorldVertex(0).ulColor = ulColor;
    GLI_M_stWorldVertex(0).fU = 1.0f;
    GLI_M_stWorldVertex(1).fU = 0.0f;
    GLI_M_stWorldVertex(2).fU = 0.0f;
    GLI_M_stWorldVertex(3).fU = 1.0f;
    GLI_M_stWorldVertex(0).fV = 0.0f;
    GLI_M_stWorldVertex(1).fV = 0.0f;
    GLI_M_stWorldVertex(2).fV = 1.0f;
    GLI_M_stWorldVertex(3).fV = 1.0f;
    IDirect3DVertexBuffer8_Unlock(GLI_g_p_stVB3DVertexBuffer);
    GLI_fn_vResetTextureTransform();
    IDirect3DDevice8_SetIndices(GLI_DX8_g_p_stDevice, GLI_g_p_stQuadIndexBuffer, (ubiU32)GLI_g_lNbVerticesInVB3D);
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, GLI_g_p_stVB3DVertexBuffer, sizeof(GLI_tdstVertex3D));
    IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, GLI_C_ulVertex3DFVF);
    IDirect3DDevice8_DrawIndexedPrimitive(GLI_DX8_g_p_stDevice, D3DPT_TRIANGLELIST, 0, 4, 0, 2);
    {
        ubiS32 lNb = GLI_g_lNbVerticesInVB3D + 4;
        ubiS32 lFirst = GLI_g_lFirstUndrawnVertexInVB3D + 4;

        GLI_g_lNbVerticesInVB3D = lNb;
        GLI_g_lFirstUndrawnVertexInVB3D = lFirst;
    }
}
