/*
 * gli_2d.c — module GLI, lot affsys : sprites et rectangles 2D (tampon de sommets transformés des sprites,
 * 4 sommets par quad, dessinés aussitôt par le tampon d'index des quads).
 * Comportement Direct3D 8 exact (macros IDirect3DDevice8_… de gli_dx8.h) : la future couche d'abstraction du rendu
 * reprendra ces appels.
 * Globales : src/gli/globals.tsv, src/txt/globals.tsv.
 *
 * EN: gli_2d.c — GLI module, affsys batch: 2D sprites and rectangles (transformed vertex buffer of the sprites,
 * 4 vertices per quad, drawn immediately through the quad index buffer).
 * Exact Direct3D 8 behavior (IDirect3DDevice8_… macros of gli_dx8.h): the future rendering abstraction layer
 * will take over these calls.
 * Globals: src/gli/globals.tsv, src/txt/globals.tsv.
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
#define GLI_C_ulDrawMask2DSprite 0xFFFFFBF7u    /* -1033 : masque de dessin des sprites 2D (supposé)
                                                 * EN: -1033: draw mask of 2D sprites (assumed) */
#define GLI_C_ulDrawMask2DRectangle 0xFFFFFBFFu /* -1025 */
#define GLI_C_ulRenderFlagTransparent 0x8000u   /* BIG->ulRenderFlags : rendu transparent
                                                 * EN: BIG->ulRenderFlags: transparent rendering */
#define GLI_C_xHalf 0.5f
#define GLI_C_xRotatePi 3.1416f                 /* valeur approchée de pi du code
                                                 * EN: approximate value of pi in the code */
#define GLI_C_xColorScale 255.0f

/* Verrouille le tampon des sprites pour 4 sommets de plus : à la suite (D3DLOCK_NOOVERWRITE) s'il reste de la
 * place, sinon tampon vidé (D3DLOCK_DISCARD) et profondeur des 1000 sommets remise. Faux (sommets à NULL) si le
 * verrouillage échoue
 * EN: Lock the sprite buffer for 4 more vertices: appending (D3DLOCK_NOOVERWRITE) if there is room left,
 * otherwise buffer discarded (D3DLOCK_DISCARD) and depth of the 1000 vertices set again. False (vertices NULL)
 * if the lock fails */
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

/* Sommet k du quad en cours (relu à chaque accès, comme l'original)
 * EN: Vertex k of the current quad (reread at each access, like the original) */
#define GLI_M_stQuadVertex(k) (GLI_g_p_vSpriteVertices[GLI_g_ulNbSpriteVertices + (k)])

/* Déverrouille le tampon et dessine le quad en cours (brouillard coupé le temps du dessin)
 * EN: Unlock the buffer and draw the current quad (fog off while drawing) */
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

/* Pourcentage de la fenêtre de rendu -> pixels | EN: Percentage of the rendering window -> pixels */
static void GLI_fn_vPercentToPixel(float *p_xValue, ubiU32 ulSize, ubiS32 lOffset)
{
    *p_xValue = R3_FMA(*p_xValue / GLI_C_xPercent, (float)ulSize, (float)lOffset);
}

/* 0x1091a0 : début d'un sprite 2D : coordonnées en pourcentage converties en pixels de la fenêtre, matériau choisi
 * (masque de dessin des sprites 2D), tampon verrouillé, couleur des quatre sommets (dégradé si TXT_g_ucDrawState)
 * EN: start of a 2D sprite: percentage coordinates converted to window pixels, material selected
 * (2D sprite draw mask), buffer locked, color of the four vertices (gradient if TXT_g_ucDrawState) */
void GLI_vBegin2DSpriteWithPercent(GLD_tdstViewportAttributes *p_stVpt, float *p_xX1, float *p_xY1, float *p_xX2,
                                   float *p_xY2, GLI_tdstMaterial *p_stMaterial)
{
    ubiU32 ulColor, ulBottomColor;

    GLI_fn_vPercentToPixel(p_xX2, p_stVpt->ulWidth, p_stVpt->lLeft);
    GLI_fn_vPercentToPixel(p_xY1, p_stVpt->ulHeight, p_stVpt->lTop);
    GLI_fn_vPercentToPixel(p_xX1, p_stVpt->ulWidth, p_stVpt->lLeft);
    GLI_fn_vPercentToPixel(p_xY2, p_stVpt->ulHeight, p_stVpt->lTop);
    *p_xY1 = *p_xY1 * 1.0f;       /* sans effet, comme l'original | EN: no effect, like the original */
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
        /* dégradé : haut blanc, bas de la couleur du texte (alpha du matériau)
         * EN: gradient: white top, text color bottom (material alpha) */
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

/* Positions du quad : sommets 0 (X1, Y1), 1 (X2, Y1), 2 (X2, Y2), 3 (X1, Y2)
 * EN: Quad positions: vertices 0 (X1, Y1), 1 (X2, Y1), 2 (X2, Y2), 3 (X1, Y2) */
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

/* 0x108ec0 : sprite 2D (coordonnées en pourcentage de la fenêtre), texture entière retournée verticalement
 * EN: 2D sprite (coordinates in percentage of the window), whole texture flipped vertically */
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

/* 0x108bb0 : sprite 2D (pourcentages) avec coordonnées de texture : U de xU1 à xU2, V de 1 - xV1 à 1 - xV2
 * EN: 2D sprite (percentages) with texture coordinates: U from xU1 to xU2, V from 1 - xV1 to 1 - xV2 */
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
 * le cercle circonscrit, aux angles pi - xAngle ± a et -xAngle ± a (a : angle de la diagonale)
 * EN: 2D sprite (percentages, texture coordinates) rotated by xAngle around its center: vertices on
 * the circumscribed circle, at angles pi - xAngle ± a and -xAngle ± a (a: angle of the diagonal) */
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

/* État de rendu mémorisé : posé seulement s'il change | EN: Cached render state: set only if it changes */
static void GLI_fn_vSetRenderState(ubiU32 *p_ulCached, ubiU32 eState, ubiU32 ulValue)
{
    if (*p_ulCached != ulValue) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, eState, ulValue);
        *p_ulCached = ulValue;
    }
}

/* État de l'étage 0 mémorisé : posé seulement s'il change | EN: Cached stage 0 state: set only if it changes */
static void GLI_fn_vSetStage0State(ubiU32 *p_ulCached, ubiU32 eType, ubiU32 ulValue)
{
    if (*p_ulCached != ulValue) {
        IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 0, eType, ulValue);
        *p_ulCached = ulValue;
    }
}

/* 0x107ed0 : rectangle 2D en pixels (abscisses xX1, xX2, ordonnées xY1, xY2, tronquées à l'entier), d'une couleur
 * ARGB ; sans matériau, couleur des sommets seule (sans texture) mélangée par son alpha ; sans profondeur ni
 * brouillard
 * EN: 2D rectangle in pixels (x values xX1, xX2, y values xY1, xY2, truncated to integer), of an ARGB
 * color; without a material, vertex color only (no texture) blended by its alpha; no depth or
 * fog */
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

/* Composante de couleur 0-255 (tronquée) | EN: Color component 0-255 (truncated) */
static ubiU32 GLI_fn_ulColorByte(float xValue)
{
    return (ubiU32)R3_FloatToS32(GLI_C_xColorScale * xValue) & 0xFFu;
}

/* 0x10ab60 : sprite 2D en pixels (décalés de l'origine de la fenêtre) : abscisses xX1, xX2, ordonnées xY1, xY2,
 * coordonnées de texture données ; couleur ambiante du matériau, alpha pondéré par l'alpha global ; transformation
 * des coordonnées de texture de l'étage 0 coupée si elle était posée
 * EN: 2D sprite in pixels (offset from the window origin): x values xX1, xX2, y values xY1, xY2,
 * given texture coordinates; material ambient color, alpha weighted by the global alpha; stage 0 texture
 * coordinate transform turned off if it was set */
void GLI_vDraw2DSpriteWithUV(GLD_tdstViewportAttributes *p_stVpt, float xX1, float xX2, float xY1, float xY2,
                             float xU1, float xU2, float xV1, float xV2, GLI_tdstMaterial *p_stMaterial)
{
    float xLeft = (float)p_stVpt->lLeft;     /* lus avant toute écriture, comme l'original
                                              * EN: read before any write, like the original */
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

/* ==== Quads du monde dessinés aussitôt (tampon 3D des sprites du monde) ==============================
 * EN: ==== World quads drawn immediately (3D buffer of world sprites) ==================================== */

extern IDirect3DVertexBuffer8 *GLI_g_p_stVB3DVertexBuffer;
extern ubiS32 GLI_g_lFirstUndrawnVertexInVB3D;
extern ubiU32 GLI_g_ulCurrentVB3D;
extern GLI_tdstD3DMatrix GLI_DX8_g_stIdentityMatrix;

void GLI_vEndWorldSprites(void);

#define GLI_C_ulMaxWorldQuads 1000
#define GLI_C_ulVertex3DFVF 0x142u          /* D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1 */

/* Coupe la transformation des coordonnées de texture de l'étage 0 si elle a été posée
 * EN: Turn off the stage 0 texture coordinate transform if it has been set */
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

/* Sommet k du quad du monde en cours | EN: Vertex k of the current world quad */
#define GLI_M_stWorldVertex(k) (GLI_g_d_stVB3D[GLI_g_lNbVerticesInVB3D + (k)])

/* 0x10c350 : dessine tout de suite le quad (p_xP1 … p_xP4, coordonnées du monde) d'une couleur ARGB, matrice monde
 * identité, après les sprites du monde en attente ; tampon 3D vidé (et alterné) quand il est plein
 * EN: immediately draw the quad (p_xP1 … p_xP4, world coordinates) of an ARGB color, identity world
 * matrix, after the queued world sprites; 3D buffer emptied (and alternated) when full */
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

/* ==== Quads du monde (vague 7) ==========================================================================
 * EN: ==== World quads (wave 7) ============================================================================== */

extern ubiU8 GLI_g_bWorldSpritesInDrawing;

/* Verrouille le tampon 3D pour ulNbNew sommets de plus : à la suite s'il reste de la place (compte en quads),
 * sinon tampon alterné et vidé. Faux (sommets à NULL) si le verrouillage échoue
 * EN: Lock the 3D buffer for ulNbNew more vertices: appending if there is room left (count in quads),
 * otherwise buffer alternated and emptied. False (vertices NULL) if the lock fails */
static ACP_tdxBool GLI_fn_bLockWorldVertices(ubiU32 ulNbNew)
{
    if ((ubiU32)(GLI_g_lNbVerticesInVB3D + ulNbNew) >> 2 <= GLI_C_ulMaxWorldQuads) {
        if (IDirect3DVertexBuffer8_Lock(GLI_g_p_stVB3DVertexBuffer, 0, 0, (ubiU8 **)&GLI_g_d_stVB3D,
                                        D3DLOCK_NOOVERWRITE) < 0) {
            GLI_g_d_stVB3D = NULL;
            return 0;
        }
        return 1;
    }
    GLI_g_ulCurrentVB3D = 1 - GLI_g_ulCurrentVB3D;
    if (IDirect3DVertexBuffer8_Lock(GLI_g_p_stVB3DVertexBuffer, 0, 0, (ubiU8 **)&GLI_g_d_stVB3D,
                                    D3DLOCK_DISCARD) < 0) {
        GLI_g_d_stVB3D = NULL;
        return 0;
    }
    GLI_g_lNbVerticesInVB3D = 0;
    GLI_g_lFirstUndrawnVertexInVB3D = 0;
    return 1;
}

/* Le tampon 3D est-il plein ? Il est alors vidé avant le quad suivant
 * EN: Is the 3D buffer full? It is then emptied before the next quad */
static void GLI_fn_vResetWorldQuadsIfFull(void)
{
    if ((ubiU32)(GLI_g_lNbVerticesInVB3D + 4) >> 2 >= GLI_C_ulMaxWorldQuads) {
        GLI_g_lNbVerticesInVB3D = 0;
        GLI_g_lFirstUndrawnVertexInVB3D = 0;
    }
}

/* Coordonnées de texture du quad en cours : (1,0) (0,0) (0,1) (1,1)
 * EN: Texture coordinates of the current quad: (1,0) (0,0) (0,1) (1,1) */
static void GLI_fn_vSetWorldQuadUVs(void)
{
    GLI_M_stWorldVertex(0).fU = 1.0f;
    GLI_M_stWorldVertex(1).fU = 0.0f;
    GLI_M_stWorldVertex(2).fU = 0.0f;
    GLI_M_stWorldVertex(3).fU = 1.0f;
    GLI_M_stWorldVertex(0).fV = 0.0f;
    GLI_M_stWorldVertex(1).fV = 0.0f;
    GLI_M_stWorldVertex(2).fV = 1.0f;
    GLI_M_stWorldVertex(3).fV = 1.0f;
}

/* Couleur des quatre sommets (du dernier au premier) | EN: Color of the four vertices (from last to first) */
static void GLI_fn_vSetWorldQuadColor(ubiU32 ulColor)
{
    GLI_M_stWorldVertex(3).ulColor = ulColor;
    GLI_M_stWorldVertex(2).ulColor = ulColor;
    GLI_M_stWorldVertex(1).ulColor = ulColor;
    GLI_M_stWorldVertex(0).ulColor = ulColor;
}

/* Déverrouille le tampon 3D et dessine le quad en cours (deux triangles du tampon d'index des quads)
 * EN: Unlock the 3D buffer and draw the current quad (two triangles of the quad index buffer) */
static void GLI_fn_vDrawWorldQuad(void)
{
    IDirect3DVertexBuffer8_Unlock(GLI_g_p_stVB3DVertexBuffer);
    GLI_fn_vResetTextureTransform();
    IDirect3DDevice8_SetIndices(GLI_DX8_g_p_stDevice, GLI_g_p_stQuadIndexBuffer, (ubiU32)GLI_g_lNbVerticesInVB3D);
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, GLI_g_p_stVB3DVertexBuffer, sizeof(GLI_tdstVertex3D));
    IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, GLI_C_ulVertex3DFVF);
    IDirect3DDevice8_DrawIndexedPrimitive(GLI_DX8_g_p_stDevice, D3DPT_TRIANGLELIST, 0, 4, 0, 2);
}

/* Compte le quad dessiné | EN: Count the drawn quad */
static void GLI_fn_vCountWorldQuad(void)
{
    ubiS32 lNb = GLI_g_lNbVerticesInVB3D + 4;
    ubiS32 lFirst = GLI_g_lFirstUndrawnVertexInVB3D + 4;

    GLI_g_lNbVerticesInVB3D = lNb;
    GLI_g_lFirstUndrawnVertexInVB3D = lFirst;
}

/* ==== Sprites indexés des objets (vague 7) ===============================================================
 * EN: ==== Indexed sprites of objects (wave 7) ================================================================ */

/* 0x10ea40 : dessine un sprite indexé de p_stObj : p_stMatrix (orientation) reçoit en translation le point du
 * sprite transformé par la matrice des sprites ; quad de 2 demi-tailles dans le plan XZ, blanc ou de la couleur du
 * matériau, dans le tampon 3D (vidé et alterné quand il est plein)
 * EN: draw an indexed sprite of p_stObj: p_stMatrix (orientation) receives as translation the sprite's
 * point transformed by the sprite matrix; quad of 2 half-sizes in the XZ plane, white or of the material
 * color, in the 3D buffer (emptied and alternated when full) */
void GLI_vDrawIndexedSprite(GLD_tdstViewportAttributes *p_stVpt, GEO_tdstGeometricObject *p_stObj,
                            GLI_tdstIndexedSpriteView *p_stSprite, GLI_tdstD3DMatrix *p_stMatrix)
{
    GLI_tdstD3DMatrix *p_stW = &GLI_BIG_GLOBALS->stSpriteMatrix;
    MTH3D_tdstVector *p_stPoint;
    float xValue;
    ubiS32 c;

    (void)p_stVpt;
    if (p_stSprite->p_stSprite == NULL || (*p_stSprite->p_stSprite->p_xFlags & GLI_C_xSpriteHidden))
        return;
    GLI_vEndWorldSprites();
    GLI_vDoTransparentTextureSelection();
    GLI_fn_vResetWorldQuadsIfFull();
    p_stPoint = &p_stObj->d_stListOfPoints[p_stSprite->xCenterPoint];
    for (c = 0; c < 3; c++) {
        float xT = p_stPoint->xY * p_stW->m[1][c];

        xT = R3_FMA(p_stPoint->xX, p_stW->m[0][c], xT);
        xT = R3_FMA(p_stPoint->xZ, p_stW->m[2][c], xT);
        p_stMatrix->m[3][c] = p_stW->m[3][c] + xT;
    }
    IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_WORLD, p_stMatrix);
    if (!GLI_fn_bLockWorldVertices(4))
        return;
    xValue = p_stSprite->p_stSprite->p_xSize[0];
    GLI_M_stWorldVertex(2).fX = xValue;
    GLI_M_stWorldVertex(1).fX = xValue;
    xValue = -GLI_M_stWorldVertex(1).fX;
    GLI_M_stWorldVertex(3).fX = xValue;
    GLI_M_stWorldVertex(0).fX = xValue;
    xValue = p_stSprite->p_stSprite->p_xSize[1];
    GLI_M_stWorldVertex(3).fZ = xValue;
    GLI_M_stWorldVertex(2).fZ = xValue;
    xValue = -GLI_M_stWorldVertex(2).fZ;
    GLI_M_stWorldVertex(1).fZ = xValue;
    GLI_M_stWorldVertex(0).fZ = xValue;
    GLI_M_stWorldVertex(3).fY = 0.0f;
    GLI_M_stWorldVertex(2).fY = 0.0f;
    GLI_M_stWorldVertex(1).fY = 0.0f;
    GLI_M_stWorldVertex(0).fY = 0.0f;
    GLI_fn_vSetWorldQuadUVs();
    if (*p_stSprite->p_stSprite->p_xFlags & GLI_C_xSpriteWhite)
        GLI_fn_vSetWorldQuadColor(0xFFFFFFFFu);
    else
        GLI_fn_vSetWorldQuadColor(GLI_BIG_GLOBALS->ulCurrentMaterialColor);
    GLI_fn_vDrawWorldQuad();
    GLI_fn_vCountWorldQuad();
}

/* ==== Sprites du monde dessinés tout de suite (vague 7) ==================================================
 * EN: ==== World sprites drawn immediately (wave 7) =========================================================== */

/* 0x10d260 : sprite du monde dans le plan XY (matrice monde identité) : quad de demi-tailles fSizeX, fSizeY autour
 * de p_xPoint, d'une couleur ARGB, après les sprites en attente (rendu transparent)
 * EN: world sprite in the XY plane (identity world matrix): quad of half-sizes fSizeX, fSizeY around
 * p_xPoint, of an ARGB color, after the queued sprites (transparent rendering) */
void GLI_vDrawWorldPlanarSpriteNow(float *p_xPoint, float fSizeX, float fSizeY, GLD_tdstViewportAttributes *p_stVpt,
                                   ubiU32 ulColor)
{
    float xValue;

    (void)p_stVpt;
    GLI_BIG_GLOBALS->p_stCurrentObject = NULL;
    if (IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_WORLD, &GLI_DX8_g_stIdentityMatrix) < 0)
        return;
    GLI_vEndWorldSprites();
    GLI_fn_vSetRenderParametersBeforeTransparencyFace();
    GLI_vDoTransparentTextureSelection();
    GLI_fn_vResetWorldQuadsIfFull();
    if (!GLI_fn_bLockWorldVertices(4))
        return;
    xValue = p_xPoint[0] + fSizeX;
    GLI_M_stWorldVertex(2).fX = xValue;
    GLI_M_stWorldVertex(1).fX = xValue;
    xValue = p_xPoint[0] - fSizeX;
    GLI_M_stWorldVertex(3).fX = xValue;
    GLI_M_stWorldVertex(0).fX = xValue;
    xValue = p_xPoint[1] + fSizeY;
    GLI_M_stWorldVertex(1).fY = xValue;
    GLI_M_stWorldVertex(0).fY = xValue;
    xValue = p_xPoint[1] - fSizeY;
    GLI_M_stWorldVertex(3).fY = xValue;
    GLI_M_stWorldVertex(2).fY = xValue;
    xValue = p_xPoint[2];
    GLI_M_stWorldVertex(3).fZ = xValue;
    GLI_M_stWorldVertex(2).fZ = xValue;
    GLI_M_stWorldVertex(1).fZ = xValue;
    GLI_M_stWorldVertex(0).fZ = xValue;
    GLI_fn_vSetWorldQuadColor(ulColor);
    GLI_fn_vSetWorldQuadUVs();
    GLI_fn_vDrawWorldQuad();
    GLI_fn_vCountWorldQuad();
}

/* 0x10c760 : sprite du monde dans le plan des axes p_stAxis1, p_stAxis2 (matrice des sprites : axes, leur produit
 * vectoriel, translation p_xPoint) : quad de demi-tailles fSizeX, fSizeY d'une couleur ARGB
 * EN: world sprite in the plane of axes p_stAxis1, p_stAxis2 (sprite matrix: axes, their cross
 * product, translation p_xPoint): quad of half-sizes fSizeX, fSizeY of an ARGB color */
void GLI_vDrawWorldOrthoPlanarSpriteNow(float *p_xPoint, float fSizeX, float fSizeY,
                                        GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulColor,
                                        MTH3D_tdstVector *p_stAxis1, MTH3D_tdstVector *p_stAxis2)
{
    GLI_tdstD3DMatrix *p_stM = &GLI_BIG_GLOBALS->stSpriteMatrix;
    float xAX, xAY, xAZ, xBX, xBY, xBZ, xCX, xCY, xCZ;

    (void)p_stVpt;
    GLI_BIG_GLOBALS->p_stCurrentObject = NULL;
    GLI_vEndWorldSprites();
    GLI_g_bWorldSpritesInDrawing = 1;
    GLI_vDoTransparentTextureSelection();
    GLI_fn_vResetWorldQuadsIfFull();
    GLI_fn_vResetTextureTransform();
    xAX = p_stAxis1->xX;
    xBZ = p_stAxis2->xZ;
    xAY = p_stAxis1->xY;
    xBX = p_stAxis2->xX;
    xAZ = p_stAxis1->xZ;
    xBY = p_stAxis2->xY;
    xCY = R3_FMS(xAZ, xBX, xAX * xBZ);
    xCZ = R3_FMS(xAX, xBY, xAY * xBX);
    xCX = R3_FMS(xAY, xBZ, xAZ * xBY);
    p_stM->m[0][0] = xAX;
    p_stM->m[0][1] = p_stAxis1->xY;
    p_stM->m[0][2] = p_stAxis1->xZ;
    p_stM->m[1][0] = p_stAxis2->xX;
    p_stM->m[1][1] = p_stAxis2->xY;
    p_stM->m[1][2] = p_stAxis2->xZ;
    p_stM->m[2][0] = xCX;
    p_stM->m[2][1] = xCY;
    p_stM->m[2][2] = xCZ;
    p_stM->m[2][3] = 0.0f;
    p_stM->m[1][3] = 0.0f;
    p_stM->m[0][3] = 0.0f;
    p_stM->m[3][0] = p_xPoint[0];
    p_stM->m[3][1] = p_xPoint[1];
    p_stM->m[3][2] = p_xPoint[2];
    p_stM->m[3][3] = 1.0f;
    if (IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_WORLD, p_stM) < 0)
        return;
    if (!GLI_fn_bLockWorldVertices(4))
        return;
    GLI_M_stWorldVertex(2).fX = -fSizeX;
    GLI_M_stWorldVertex(1).fX = -fSizeX;
    GLI_M_stWorldVertex(3).fX = fSizeX;
    GLI_M_stWorldVertex(0).fX = fSizeX;
    GLI_M_stWorldVertex(1).fY = -fSizeY;
    GLI_M_stWorldVertex(0).fY = -fSizeY;
    GLI_M_stWorldVertex(3).fY = fSizeY;
    GLI_M_stWorldVertex(2).fY = fSizeY;
    GLI_M_stWorldVertex(1).fZ = 0.0f;
    GLI_M_stWorldVertex(0).fZ = 0.0f;
    GLI_M_stWorldVertex(3).fZ = 0.0f;
    GLI_M_stWorldVertex(2).fZ = 0.0f;
    GLI_fn_vSetWorldQuadColor(ulColor);
    GLI_fn_vSetWorldQuadUVs();
    GLI_fn_vDrawWorldQuad();
    GLI_g_bWorldSpritesInDrawing = 0;
    GLI_fn_vCountWorldQuad();
}

/* 0x10e670 : triangle du monde (trois points, coordonnées de texture), blanc, matrice monde identité : matériau
 * choisi avec le masque de dessin des sprites, dessiné tout de suite dans le tampon 3D
 * EN: world triangle (three points, texture coordinates), white, identity world matrix: material
 * selected with the sprite draw mask, drawn immediately in the 3D buffer */
void GLI_DX8_vDisplayWorldTriangle(GLD_tdstViewportAttributes *p_stVpt, float (*a3_xPoints)[3], float (*a2_xUV)[2],
                                   void *p_vMaterial)
{
    ubiU32 ulSavedMask;
    ubiS32 k;

    (void)p_stVpt;
    GLI_vEndWorldSprites();
    GLI_fn_vResetWorldQuadsIfFull();
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = (GLI_tdstMaterial *)p_vMaterial;
    ulSavedMask = GLI_BIG_GLOBALS->ulDrawMask;
    GLI_BIG_GLOBALS->ulDrawMask = ulSavedMask & GLI_C_ulDrawMask2DSprite;
    GLI_BIG_GLOBALS->ulCurrentDrawMask = GLI_BIG_GLOBALS->ulDrawMask;
    GLI_vDoMaterialSelection();
    if (GLI_BIG_GLOBALS->ulRenderFlags & GLI_C_ulRenderFlagTransparent)
        GLI_vDoTransparentTextureSelection();
    GLI_BIG_GLOBALS->p_stCurrentObject = NULL;
    GLI_fn_vResetTextureTransform();
    IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_WORLD, &GLI_DX8_g_stIdentityMatrix);
    if (!GLI_fn_bLockWorldVertices(3))
        return;
    for (k = 0; k < 3; k++) {
        GLI_M_stWorldVertex(k).fX = a3_xPoints[k][0];
        GLI_M_stWorldVertex(k).fY = a3_xPoints[k][1];
        GLI_M_stWorldVertex(k).fZ = a3_xPoints[k][2];
        GLI_M_stWorldVertex(k).ulColor = 0xFFFFFFFFu;
        GLI_M_stWorldVertex(k).fU = a2_xUV[k][0];
        GLI_M_stWorldVertex(k).fV = a2_xUV[k][1];
    }
    IDirect3DVertexBuffer8_Unlock(GLI_g_p_stVB3DVertexBuffer);
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, GLI_g_p_stVB3DVertexBuffer, sizeof(GLI_tdstVertex3D));
    IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, GLI_C_ulVertex3DFVF);
    IDirect3DDevice8_DrawPrimitive(GLI_DX8_g_p_stDevice, D3DPT_TRIANGLELIST, (ubiU32)GLI_g_lNbVerticesInVB3D, 1);
    GLI_fn_vResetTextureTransform();
    GLI_BIG_GLOBALS->ulDrawMask = ulSavedMask;
    {
        ubiS32 lNb = GLI_g_lNbVerticesInVB3D + 3;
        ubiS32 lFirst = GLI_g_lFirstUndrawnVertexInVB3D + 3;

        GLI_g_lNbVerticesInVB3D = lNb;
        GLI_g_lFirstUndrawnVertexInVB3D = lFirst;
    }
}

/* ==== Copie d'une surface dans le tampon arrière (vague 7) ==============================================
 * EN: ==== Copying a surface to the back buffer (wave 7) ===================================================== */

#define D3DPT_TRIANGLESTRIP 5
#define D3DTOP_MODULATE 4
#define D3DRS_ZFUNC_ALWAYS 8                    /* D3DCMP_ALWAYS */

/* 0xee5c0 : affiche la texture de la surface de copie en un quad écran (abscisses ulLeft..ulRight… en pixels, en
 * pile de triangles), sans test alpha, mélange, profondeur ni écriture de profondeur ; texture × couleur des sommets
 * (blancs). ulUnused1, ulUnused2 et bUnused ne sont pas lus.
 * EN: display the copy surface texture as a screen quad (x values ulLeft..ulRight… in pixels, as a
 * triangle stack), without alpha test, blending, depth or depth write; texture × vertex color
 * (white). ulUnused1, ulUnused2 and bUnused are not read. */
void GLI_fn_vBlitSurfaceForBlitInBackBuffer(void *p_vSurface, ubiU32 ulUnused1, ubiU32 ulUnused2, ubiU32 ulX1,
                                            ubiU32 ulY1, ubiU32 ulX2, ubiU32 ulY2, ubiU8 bUnused)
{
    GLI_tdstSurfaceForBlit *p_stSurface = (GLI_tdstSurfaceForBlit *)p_vSurface;
    GLI_tdstSpriteVertex a4_stQuad[4];
    float xX1 = (float)ulX1, xY1 = (float)ulY1, xX2 = (float)ulX2, xY2 = (float)ulY2;
    GLI_tdstDX8RenderStates *p_stRS = &GLI_DX8_g_stRenderStates;
    GLI_tdstDX8StageState *p_stStage0 = &GLI_DX8_g_stTextureStages.a_stStages[0];
    ubiS32 i;

    (void)ulUnused1;
    (void)ulUnused2;
    (void)bUnused;
    a4_stQuad[0].fX = xX2;
    a4_stQuad[0].fY = xY1;
    a4_stQuad[1].fX = xX1;
    a4_stQuad[1].fY = xY1;
    a4_stQuad[2].fX = xX2;
    a4_stQuad[2].fY = xY2;
    a4_stQuad[3].fX = xX1;
    a4_stQuad[3].fY = xY2;
    for (i = 0; i < 4; i++) {
        a4_stQuad[i].fZ = 0.0f;
        a4_stQuad[i].fRHW = 1.0f;
        a4_stQuad[i].ulColor = 0xFFFFFFFFu;
    }
    a4_stQuad[0].fU = 1.0f;
    a4_stQuad[0].fV = 0.0f;
    a4_stQuad[1].fU = 0.0f;
    a4_stQuad[1].fV = 0.0f;
    a4_stQuad[2].fU = 1.0f;
    a4_stQuad[2].fV = 1.0f;
    a4_stQuad[3].fU = 0.0f;
    a4_stQuad[3].fV = 1.0f;
    IDirect3DDevice8_SetTexture(GLI_DX8_g_p_stDevice, 0, p_stSurface->p_stTexture);
    GLI_fn_vSetRenderState(&p_stRS->ulAlphaTestEnable, D3DRS_ALPHATESTENABLE, 0);
    GLI_fn_vSetRenderState(&p_stRS->ulAlphaBlendEnable, D3DRS_ALPHABLENDENABLE, 0);
    GLI_fn_vSetStage0State(&p_stStage0->ulColorOp, D3DTSS_COLOROP, D3DTOP_MODULATE);
    GLI_fn_vSetStage0State(&p_stStage0->ulColorArg1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    GLI_fn_vSetStage0State(&p_stStage0->ulColorArg2, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    GLI_fn_vSetStage0State(&p_stStage0->ulAlphaOp, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    GLI_fn_vSetStage0State(&p_stStage0->ulAlphaArg1, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    GLI_fn_vSetStage0State(&p_stStage0->ulAlphaArg2, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    GLI_fn_vSetRenderState(&p_stRS->ulSrcBlend, D3DRS_SRCBLEND, D3DBLEND_ONE);
    GLI_fn_vSetRenderState(&p_stRS->ulDestBlend, D3DRS_DESTBLEND, D3DBLEND_ZERO);
    GLI_fn_vSetRenderState(&p_stRS->ulZWriteEnable, D3DRS_ZWRITEENABLE, 0);
    GLI_fn_vSetRenderState(&p_stRS->ulZFunc, D3DRS_ZFUNC, D3DRS_ZFUNC_ALWAYS);
    GLI_fn_vSetRenderState(&p_stRS->ulZEnable, D3DRS_ZENABLE, 0);
    IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, GLI_C_ulSpriteVertexFVF);
    /* sic : l'original passe un pas de 0 (et non sizeof(GLI_tdstSpriteVertex)) ; IndirectX prend alors la taille
     * du format de sommets courant. Rendu identique sous IndirectX, mais en Direct3D un pas nul répéterait le
     * premier sommet.
     * EN: sic: the original passes a stride of 0 (and not sizeof(GLI_tdstSpriteVertex)); IndirectX then takes the
     * size of the current vertex format. Identical rendering under IndirectX, but in Direct3D a zero stride would
     * repeat the first vertex. */
    IDirect3DDevice8_DrawPrimitiveUP(GLI_DX8_g_p_stDevice, D3DPT_TRIANGLESTRIP, 2, a4_stQuad, 0);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
IDirect3DDevice8 *GLI_DX8_g_p_stDevice;   /* données+0x18b27c */
GLI_tdstD3DMatrix GLI_DX8_g_stIdentityMatrix = {{{0x1.0000000000000p+0f}, {0, 0x1.0000000000000p+0f}, {0, 0, 0x1.0000000000000p+0f}, {0, 0, 0, 0x1.0000000000000p+0f}}};   /* données+0x10310 */
ubiU32 GLI_g_bTextureTransformUsed;   /* données+0x18ae0c */
ubiU8 GLI_g_bWorldSpritesInDrawing;   /* données+0x19a62c */
ubiS32 GLI_g_lFirstUndrawnVertexInVB3D;   /* données+0x19a5cc */
IDirect3DIndexBuffer8 *GLI_g_p_stQuadIndexBuffer;   /* données+0x19a60c */
IDirect3DVertexBuffer8 *GLI_g_p_stSpriteVertexBuffer;   /* données+0x19a5b4 */
IDirect3DVertexBuffer8 *GLI_g_p_stVB3DVertexBuffer;   /* données+0x19a5c8 */
GLI_tdstSpriteVertex *GLI_g_p_vSpriteVertices;   /* données+0x19a5ac */
ubiU32 GLI_g_ulCurrentVB3D;   /* données+0x19a5d8 */
ubiU32 GLI_g_ulNbSpriteVertices;   /* données+0x19a5bc */
ubiU8 TXT_g_a3_ucGradientColor[3];   /* données+0x1de830 */
#endif /* R3_NATIVE */
