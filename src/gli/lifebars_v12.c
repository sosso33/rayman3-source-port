/*
 * lifebars_v12.c — module GLI, vague 12 (lot menus_barres) : barres de vie dessinées en sprites 2D (barres du
 * joueur et barre de boss), d'après les paramètres posés par l'IA (GLI_vAddLifeBars, GLI_vAddBigBossLifeBars,
 * appelées par les procédures 4606 et 5606 de src/ago/ago.c) ; dessin par AGO (src/ago/ago.c).
 * Les éléments sont pris dans une même texture (matériau des paramètres) : rectangles de coordonnées de texture
 * en données (GLI_tdstLifeBarUV, noms supposés d'après leur place à l'écran).
 * Comportement Direct3D 8 exact (macros IDirect3DDevice8_… de gli_dx8.h).
 * Globales : src/gli/globals.tsv.
 *
 * EN: lifebars_v12.c — GLI module, wave 12 (menus_barres batch): health bars drawn as 2D sprites (player bars
 * and boss bar), according to the parameters set by the AI (GLI_vAddLifeBars, GLI_vAddBigBossLifeBars,
 * called by procedures 4606 and 5606 of src/ago/ago.c); drawn by AGO (src/ago/ago.c).
 * The elements are taken from a single texture (material of the parameters): texture coordinate rectangles
 * as data (GLI_tdstLifeBarUV, names assumed from their place on screen).
 * Exact Direct3D 8 behavior (IDirect3DDevice8_… macros of gli_dx8.h).
 * Globals: src/gli/globals.tsv.
 */
#include "gli.h"
#include "gli_dx8.h"
#include "../platform/r3_port.h"
#include "../gam/gam_engine_struct.h"

/* Rectangle d'une texture : coins (xU1, xV1) et (xU2, xV2) ; sert aussi de position relative dans le cadre
 * EN: Rectangle of a texture: corners (xU1, xV1) and (xU2, xV2); also used as relative position in the frame */
typedef struct GLI_tdstLifeBarUV_ {
    float xU1, xV1, xU2, xV2;
} GLI_tdstLifeBarUV;

extern IDirect3DDevice8 *GLI_DX8_g_p_stDevice;
extern IDirect3DIndexBuffer8 *GLI_g_p_stQuadIndexBuffer;
extern IDirect3DVertexBuffer8 *GLI_g_p_stSpriteVertexBuffer;
extern GLI_tdstSpriteVertex *GLI_g_p_vSpriteVertices;
extern ubiU32 GLI_g_ulNbSpriteVertices;
extern IDirect3DVertexBuffer8 *GLI_g_p_stSprite2VertexBuffer;
extern GLI_tdstSpriteVertex *GLI_g_p_vSprite2Vertices;
extern ubiU32 GLI_g_bTextureTransformUsed;

void GLI_fn_vSetRenderParametersBeforeTransparencyFace(void);

/* Barre de boss | EN: Boss bar */
extern const GLI_tdstLifeBarUV GLI_g_stBossBarIconUV;        /* données+0x10228 */
extern const GLI_tdstLifeBarUV GLI_g_stBossBarCapUV;         /* données+0x10238 */
extern const GLI_tdstLifeBarUV GLI_g_stBossBarFrameUV;       /* données+0x10248 */
extern const GLI_tdstLifeBarUV GLI_g_stBossBarSegment1UV;    /* données+0x10258 */
extern const GLI_tdstLifeBarUV GLI_g_stBossBarSegment2UV;    /* données+0x10268 */
extern const GLI_tdstLifeBarUV GLI_g_stBossBarSegment3UV;    /* données+0x10278 */
extern const GLI_tdstLifeBarUV GLI_g_stBossBarGaugePos;      /* données+0x10288 */
extern const GLI_tdstLifeBarUV GLI_g_stBossBarSegmentStart;  /* données+0x10298 (xU1 seul lu) */
extern const GLI_tdstLifeBarUV GLI_g_a5_stBossBarCounterUV[5]; /* données+0x102a8 */
extern const GLI_tdstLifeBarUV GLI_g_stBossBarCounterPos;    /* données+0x102f8 */
/* Barres du joueur (le cadre sert aussi de référence des proportions à la barre de boss)
 * EN: Player bars (the frame also serves as proportion reference for the boss bar) */
extern const GLI_tdstLifeBarUV GLI_g_stLifeBarCapUV;         /* données+0x10160 */
extern const GLI_tdstLifeBarUV GLI_g_stLifeBarExtensionUV;   /* données+0x10170 */
extern const GLI_tdstLifeBarUV GLI_g_stLifeBarFrameUV;       /* données+0x10180 */
extern const GLI_tdstLifeBarUV GLI_g_stLifeBarSegment1UV;    /* données+0x10190 */
extern const GLI_tdstLifeBarUV GLI_g_stLifeBarSegment2UV;    /* données+0x101a0 */
extern const GLI_tdstLifeBarUV GLI_g_stLifeBarSegment3UV;    /* données+0x101b0 */
extern const GLI_tdstLifeBarUV GLI_g_stLifeBarDialEdgeUV;    /* données+0x101c0 */
extern const GLI_tdstLifeBarUV GLI_g_stLifeBarExtraUV;       /* données+0x101d0 */
extern const GLI_tdstLifeBarUV GLI_g_stLifeBarExtraPos;      /* données+0x101e0 */
extern const GLI_tdstLifeBarUV GLI_g_stLifeBarGaugePosRight; /* données+0x101f0 */
extern const GLI_tdstLifeBarUV GLI_g_stLifeBarGaugePosLeft;  /* données+0x10200 */
extern const GLI_tdstLifeBarUV GLI_g_stLifeBarDialPos;       /* données+0x10210 */
extern const float GLI_g_a2_xLifeBarDialCentreUV[2];       /* données+0x10220 (u, v) */

#define GLI_C_xLifeBarPercent 0.01f          /* pourcentage -> fraction | EN: percentage -> fraction */
#define GLI_C_xLifeBarHeight 20.0f           /* hauteur des barres (pourcentage de l'écran, supposé)
                                              * EN: height of the bars (percentage of the screen, assumed) */
#define GLI_C_xLifeBarFull 100.0f
#define GLI_C_xAlphaToByte 255.0f
#define GLI_C_xSpriteZ 0.0f
#define GLI_C_xSpriteRHW 0.99999f
#define GLI_C_ulDrawMaskLifeBars 0xFFFFFBFFu  /* -1025 */
#define GLI_C_ulOpaqueRGB 0x00FFFFFFu
#define GLI_C_xLifeBarExtensionWidth 0.8f  /* largeur ajoutée pour un maximum de 120 (supposé)
                                            * EN: width added for a maximum of 120 (assumed) */
#define GLI_C_xLifeBarExtensionScale 0.00833333377f  /* 1 / 120 */
#define GLI_C_xDialStartAngle 1.96349549f    /* 5 pi / 8 */
#define GLI_C_xDialSweep 5.89048624f         /* 15 pi / 8 pour 100 % | EN: 15 pi / 8 for 100% */
#define GLI_C_xDialStep 0.490873843f         /* 5 pi / 32 */
#define GLI_C_ulDialMaxSteps 12
#define GLI_C_ulTriangleFan 6u            /* D3DPT_TRIANGLEFAN */
#define GLI_C_xHalf 0.5f
#define GLI_C_xOne 1.0f
#define GLI_C_ulBossCounterMax 5             /* compteur de la barre de boss : 1 à 5 | EN: boss bar counter: 1 to 5 */

/* fnmsubs : -(a × b - c) en une seule opération | EN: fnmsubs: -(a × b - c) in a single operation */
#define GLI_M_xFNMS(a, b, c) (-R3_FMS((a), (b), (c)))

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature.
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation. */
static ubiU32 GLI_fn_ulLifeBarFloatToU32(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* ==== Paramètres posés par l'IA =========================================================================
 * EN: ==== Parameters set by the AI ========================================================================== */

/* 0x107730 — barres de vie du joueur : six paramètres, matériau, opacité (0..1, mise sur l'octet de poids fort)
 * EN: player health bars: six parameters, material, opacity (0..1, put in the high byte) */
void GLI_vAddLifeBars(float xParam0, float xParam1, float xParam2, float xParam3, float xParam4, float xParam5,
                      GLI_tdstMaterial *p_stMaterial, float xAlpha)
{
    GLI_g_stLifeBars.a6_fParams[0] = xParam0;
    GLI_g_stLifeBars.a6_fParams[1] = xParam1;
    GLI_g_stLifeBars.a6_fParams[2] = xParam2;
    GLI_g_stLifeBars.a6_fParams[3] = xParam3;
    GLI_g_stLifeBars.a6_fParams[4] = xParam4;
    GLI_g_stLifeBars.a6_fParams[5] = xParam5;
    GLI_g_stLifeBars.p_stMaterial = p_stMaterial;
    GLI_g_ulLifeBarsAlpha = GLI_fn_ulLifeBarFloatToU32(GLI_C_xAlphaToByte * xAlpha) << 24;
}

/* 0x107650 — barre de vie de boss : position (x, y), valeur et maximum, compteur (1 à 5), matériau, opacité
 * EN: boss health bar: position (x, y), value and maximum, counter (1 to 5), material, opacity */
void GLI_vAddBigBossLifeBars(float xParam0, float xParam1, float xParam2, float xParam3, float xParam4,
                             GLI_tdstMaterial *p_stMaterial, float xAlpha)
{
    GLI_g_stBigBossLifeBars.a5_fParams[0] = xParam0;
    GLI_g_stBigBossLifeBars.a5_fParams[1] = xParam1;
    GLI_g_stBigBossLifeBars.a5_fParams[2] = xParam2;
    GLI_g_stBigBossLifeBars.a5_fParams[3] = xParam3;
    GLI_g_stBigBossLifeBars.a5_fParams[4] = xParam4;
    GLI_g_stBigBossLifeBars.p_stMaterial = p_stMaterial;
    GLI_g_ulBigBossLifeBarsAlpha = GLI_fn_ulLifeBarFloatToU32(GLI_C_xAlphaToByte * xAlpha) << 24;
}

/* ==== Outils communs ====================================================================================
 * EN: ==== Common tools ====================================================================================== */

/* Verrouille le tampon des sprites pour ulNb sommets de plus : à la suite (D3DLOCK_NOOVERWRITE) s'il reste de la
 * place, sinon tampon vidé (D3DLOCK_DISCARD), profondeur des 1000 sommets remise et compte remis à 0. Faux
 * (sommets à NULL) si le verrouillage échoue
 * EN: Lock the sprite buffer for ulNb more vertices: appending (D3DLOCK_NOOVERWRITE) if there is room left,
 * otherwise buffer discarded (D3DLOCK_DISCARD), depth of the 1000 vertices set again and count reset to 0. False
 * (vertices NULL) if the lock fails */
static ACP_tdxBool GLI_fn_bLockLifeBarVertices(ubiU32 ulNb)
{
    ubiU32 i;

    if (GLI_g_ulNbSpriteVertices + ulNb <= GLI_C_ulMaxSpriteVertices) {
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

/* Coupe la transformation des coordonnées de texture de l'étage 0 si elle a été posée
 * EN: Turn off the stage 0 texture coordinate transform if it has been set */
static void GLI_fn_vLifeBarResetTextureTransform(void)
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

/* Couleur des ulNb sommets suivants du tampon des sprites | EN: Color of the next ulNb vertices of the sprite buffer */
static void GLI_fn_vLifeBarSetColors(ubiU32 ulNb, ubiU32 ulColor)
{
    GLI_tdstSpriteVertex *p_stVertex = &GLI_g_p_vSpriteVertices[GLI_g_ulNbSpriteVertices];
    ubiU32 i;

    for (i = 0; i < ulNb; i++)
        p_stVertex[i].ulColor = ulColor;
}

/* Quad écrit en p_stVertex : sommets (xX1, xY1) (xX1, xY2) (xX2, xY2) (xX2, xY1), coordonnées de texture prises
 * dans p_stUV (xU1 relu pour les deux premiers sommets, xU2 pour les deux derniers, comme l'original)
 * EN: Quad written at p_stVertex: vertices (xX1, xY1) (xX1, xY2) (xX2, xY2) (xX2, xY1), texture coordinates taken
 * from p_stUV (xU1 reread for the first two vertices, xU2 for the last two, like the original) */
static void GLI_fn_vLifeBarQuad(GLI_tdstSpriteVertex *p_stVertex, float xX1, float xY1, float xX2, float xY2,
                                float xU1, const GLI_tdstLifeBarUV *p_stUV)
{
    p_stVertex[0].fX = xX1;
    p_stVertex[0].fY = xY1;
    p_stVertex[0].fU = xU1;
    p_stVertex[0].fV = p_stUV->xV1;
    p_stVertex[1].fX = xX1;
    p_stVertex[1].fY = xY2;
    p_stVertex[1].fU = xU1;
    p_stVertex[1].fV = p_stUV->xV2;
    p_stVertex[2].fX = xX2;
    p_stVertex[2].fY = xY2;
    p_stVertex[2].fU = p_stUV->xU2;
    p_stVertex[2].fV = p_stUV->xV2;
    p_stVertex[3].fX = xX2;
    p_stVertex[3].fY = xY1;
    p_stVertex[3].fU = p_stUV->xU2;
    p_stVertex[3].fV = p_stUV->xV1;
}

/* Dessine ulNb sommets (ulNb / 2 triangles) du tampon des sprites à partir du compte courant
 * EN: Draw ulNb vertices (ulNb / 2 triangles) of the sprite buffer from the current count */
static void GLI_fn_vLifeBarDraw(ubiU32 ulNb)
{
    IDirect3DDevice8_SetIndices(GLI_DX8_g_p_stDevice, GLI_g_p_stQuadIndexBuffer, GLI_g_ulNbSpriteVertices);
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, GLI_g_p_stSpriteVertexBuffer,
                                     sizeof(GLI_tdstSpriteVertex));
    IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, GLI_C_ulSpriteVertexFVF);
    IDirect3DDevice8_DrawIndexedPrimitive(GLI_DX8_g_p_stDevice, D3DPT_TRIANGLELIST, 0, ulNb, 0, ulNb >> 1);
}

/* Début commun : brouillard coupé, matériau des barres choisi (masque de dessin -1025), test alpha coupé,
 * paramètres de transparence
 * EN: Common start: fog off, bar material selected (draw mask -1025), alpha test off,
 * transparency parameters */
static void GLI_fn_vLifeBarBeginMaterial(GLI_tdstMaterial *p_stMaterial)
{
    GLI_vFogOff();
    GLI_BIG_GLOBALS->p_stCurrentObject = NULL;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = p_stMaterial;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->xMaterialType = GLI_C_ulDrawMaskLifeBars;
    GLI_BIG_GLOBALS->ulDrawMask = GLI_C_ulDrawMaskLifeBars;
    GLI_BIG_GLOBALS->ulCurrentDrawMask = GLI_C_ulDrawMaskLifeBars;
    if (GLI_DX8_g_stRenderStates.ulAlphaTestEnable != 0) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ALPHATESTENABLE, 0);
        GLI_DX8_g_stRenderStates.ulAlphaTestEnable = 0;
    }
    GLI_vDoMaterialSelection();
    GLI_fn_vSetRenderParametersBeforeTransparencyFace();
    GLI_vDoTransparentTextureSelection();
}

/* ==== Barre de boss =====================================================================================
 * EN: ==== Boss bar ========================================================================================== */

/* 0x1058e0 — barre de vie de boss (si son opacité n'est pas nulle) : cadre, embout et pictogramme à gauche,
 * compteur (1 à 5, paramètre 4) dans le cadre, puis les parties vides des trois segments de la jauge à droite de
 * la valeur (paramètre 2 sur le maximum, paramètre 3). Position : paramètres 0 et 1 en pourcentage de l'écran.
 * Un échec du verrouillage du tampon quitte sans rétablir le brouillard, comme l'original.
 * EN: boss health bar (if its opacity is not zero): frame, end piece and pictogram on the left,
 * counter (1 to 5, parameter 4) in the frame, then the empty parts of the three gauge segments to the right of
 * the value (parameter 2 over the maximum, parameter 3). Position: parameters 0 and 1 as screen percentage.
 * A buffer lock failure exits without restoring the fog, like the original. */
void GLI_vDisplayBigBossLifeBars(void)
{
    GLI_tdstDeviceAttributesView stDev;
    GLI_tdstSpriteVertex *p_stVertex;
    ubiU32 ulColor, ulCounter, ulNbFrameVertices, ulNbGaugeVertices;
    ubiS32 bFog;
    ACP_tdxBool bSegment3, bSegment2, bSegment1;
    float xScreenX, xScreenY, xToScreenX, xToScreenY, xRatio, xUVToX, xUVToY, xFrameW, xFrameH;
    float xRight, xBottom, xLeft, xTop, xAnchorX, xIconSpan, xCapLeft, xIconLeft, xCapY;
    float xValueX, xGaugeStart, xSeg1End, xSeg2End, xGaugeEnd, xGaugeTop, xGaugeBottom;
    /* bornes gauches des parties vides : posées seulement avec leur drapeau, lues de même
     * EN: left bounds of the empty parts: set only with their flag, read likewise */
    float xQuad1X = 0.0f, xQuad1U = 0.0f, xQuad2X = 0.0f, xQuad2U = 0.0f, xQuad3X = 0.0f, xQuad3U = 0.0f;

    if (GLI_g_ulBigBossLifeBarsAlpha == 0)
        return;
    ulColor = GLI_g_ulBigBossLifeBarsAlpha | GLI_C_ulOpaqueRGB;
    GLD_bGetDeviceAttributes(GAM_g_stEngineStructure.swDisplayDevice, &stDev);
    /* le champ +0x04 sert d'abscisse et +0x00 d'ordonnée (noms de GLD_tdstDeviceAttributes peut-être inversés)
     * EN: field +0x04 serves as x and +0x00 as y (names of GLD_tdstDeviceAttributes possibly swapped) */
    xScreenX = (float)stDev.ulHeight;
    xScreenY = (float)stDev.ulWidth;
    xToScreenX = GLI_C_xLifeBarPercent * xScreenX;
    xToScreenY = GLI_C_xLifeBarPercent * xScreenY;
    bFog = GLI_BIG_GLOBALS->bFogIsOn;
    GLI_fn_vLifeBarBeginMaterial(GLI_g_stBigBossLifeBars.p_stMaterial);

    /* échelles : la hauteur du cadre de la barre du joueur vaut 20 % de l'écran ; sa largeur suit ses
     * proportions corrigées du rapport de l'écran (xRatio)
     * EN: scales: the height of the player bar frame is 20% of the screen; its width follows its
     * proportions corrected by the screen ratio (xRatio) */
    xRight = GLI_g_stBigBossLifeBars.a5_fParams[0] * xToScreenX;
    xBottom = GLI_g_stBigBossLifeBars.a5_fParams[1] * xToScreenY;
    xFrameW = GLI_g_stLifeBarFrameUV.xU2 - GLI_g_stLifeBarFrameUV.xU1;
    xFrameH = GLI_g_stLifeBarFrameUV.xV1 - GLI_g_stLifeBarFrameUV.xV2;
    xRatio = GLI_C_xLifeBarHeight / (xScreenX / xScreenY) * xFrameW / xFrameH;
    /* bord droit de la barre du joueur (son paramètre 0) | EN: right edge of the player bar (its parameter 0) */
    xAnchorX = (GLI_C_xLifeBarFull - GLI_g_stLifeBars.a6_fParams[0]) * xToScreenX;
    xUVToY = xToScreenY * (GLI_C_xLifeBarHeight / xFrameH);
    xUVToX = xToScreenX * (xRatio / xFrameW);
    /* cadre (bas droit en paramètres 0 et 1), puis jauge : début, fins des segments 1 et 2, fin
     * EN: frame (bottom right in parameters 0 and 1), then gauge: start, ends of segments 1 and 2, end */
    xLeft = GLI_M_xFNMS(xUVToX, GLI_g_stBossBarFrameUV.xU2 - GLI_g_stBossBarFrameUV.xU1, xRight);
    xTop = GLI_M_xFNMS(xUVToY, GLI_g_stBossBarFrameUV.xV1 - GLI_g_stBossBarFrameUV.xV2, xBottom);
    xGaugeStart = R3_FMA(xUVToX, GLI_g_stBossBarSegmentStart.xU1 - GLI_g_stBossBarIconUV.xU1, xAnchorX);
    xSeg2End = R3_FMA(xUVToX, GLI_g_stBossBarGaugePos.xU1 - GLI_g_stBossBarFrameUV.xU1, xLeft);
    xGaugeEnd = R3_FMA(xUVToX, GLI_g_stBossBarGaugePos.xU2 - GLI_g_stBossBarFrameUV.xU1, xLeft);
    xGaugeTop = R3_FMA(xUVToY, GLI_g_stBossBarFrameUV.xV1 - GLI_g_stBossBarGaugePos.xV1, xTop);
    xGaugeBottom = R3_FMA(xUVToY, GLI_g_stBossBarFrameUV.xV1 - GLI_g_stBossBarGaugePos.xV2, xTop);
    xSeg1End = R3_FMA(xUVToX, GLI_g_stBossBarSegment1UV.xU2 - GLI_g_stBossBarSegment1UV.xU1, xGaugeStart);

    /* compteur 1 à 5 : quatre quads (le quatrième est le chiffre), sinon trois
     * EN: counter 1 to 5: four quads (the fourth is the digit), otherwise three */
    ulCounter = GLI_fn_ulLifeBarFloatToU32(GLI_g_stBigBossLifeBars.a5_fParams[4]);
    ulNbFrameVertices = 16;
    if (ulCounter > GLI_C_ulBossCounterMax || ulCounter == 0)
        ulNbFrameVertices = 12;
    else
        ulCounter--;
    /* valeur : paramètre 2 sur le maximum (paramètre 3), comptée depuis la fin de la jauge
     * EN: value: parameter 2 over the maximum (parameter 3), counted from the end of the gauge */
    xValueX = GLI_M_xFNMS(GLI_g_stBigBossLifeBars.a5_fParams[2] / GLI_g_stBigBossLifeBars.a5_fParams[3],
                          xGaugeEnd - xGaugeStart, xGaugeEnd);
    xIconSpan = GLI_M_xFNMS(xUVToX, GLI_g_stBossBarIconUV.xU2 - GLI_g_stBossBarIconUV.xU1, xLeft - xAnchorX);

    if (!GLI_fn_bLockLifeBarVertices(ulNbFrameVertices))
        return;
    GLI_fn_vLifeBarResetTextureTransform();
    GLI_fn_vLifeBarSetColors(ulNbFrameVertices, ulColor);

    /* cadre, embout, pictogramme | EN: frame, end piece, pictogram */
    p_stVertex = &GLI_g_p_vSpriteVertices[GLI_g_ulNbSpriteVertices];
    xCapLeft = xLeft - xIconSpan;
    GLI_fn_vLifeBarQuad(&p_stVertex[0], xLeft, xTop, xRight, xBottom, GLI_g_stBossBarFrameUV.xU1,
                        &GLI_g_stBossBarFrameUV);
    xCapY = GLI_M_xFNMS(xToScreenY,
                        GLI_C_xLifeBarHeight * (GLI_g_stBossBarCapUV.xV2 - GLI_g_stBossBarCapUV.xV1)
                            / (GLI_g_stLifeBarFrameUV.xV2 - GLI_g_stLifeBarFrameUV.xV1),
                        xBottom);
    GLI_fn_vLifeBarQuad(&p_stVertex[4], xCapLeft, xCapY, xLeft, xBottom, GLI_g_stBossBarCapUV.xU1,
                        &GLI_g_stBossBarCapUV);
    xIconLeft = GLI_M_xFNMS(xToScreenX,
                            xRatio * (GLI_g_stBossBarIconUV.xU2 - GLI_g_stBossBarIconUV.xU1)
                                / (GLI_g_stBossBarFrameUV.xU2 - GLI_g_stBossBarFrameUV.xU1),
                            xCapLeft);
    GLI_fn_vLifeBarQuad(&p_stVertex[8], xIconLeft, xCapY, xCapLeft, xBottom, GLI_g_stBossBarIconUV.xU1,
                        &GLI_g_stBossBarIconUV);
    /* sic : un compteur nul (12 sommets dessinés) écrit quand même le quatrième quad, avec le chiffre 1
     * EN: sic: a zero counter (12 vertices drawn) still writes the fourth quad, with the digit 1 */
    if (ulCounter < GLI_C_ulBossCounterMax) {
        float xX1 = R3_FMA(xUVToX, GLI_g_stBossBarCounterPos.xU1 - GLI_g_stBossBarFrameUV.xU1, xLeft);
        float xY1 = R3_FMA(xUVToY, GLI_g_stBossBarFrameUV.xV1 - GLI_g_stBossBarCounterPos.xV1, xTop);
        float xY2 = R3_FMA(xUVToY, GLI_g_stBossBarFrameUV.xV1 - GLI_g_stBossBarCounterPos.xV2, xTop);
        float xX2 = R3_FMA(xUVToX, GLI_g_stBossBarCounterPos.xU2 - GLI_g_stBossBarFrameUV.xU1, xLeft);

        GLI_fn_vLifeBarQuad(&p_stVertex[12], xX1, xY1, xX2, xY2, GLI_g_a5_stBossBarCounterUV[ulCounter].xU1,
                            &GLI_g_a5_stBossBarCounterUV[ulCounter]);
    }
    IDirect3DVertexBuffer8_Unlock(GLI_g_p_stSpriteVertexBuffer);
    GLI_fn_vLifeBarDraw(ulNbFrameVertices);
    GLI_g_ulNbSpriteVertices += ulNbFrameVertices;

    /* parties vides de la jauge, de la valeur vers la droite : segment 3 (le plus à droite), 2, puis 1
     * EN: empty parts of the gauge, from the value to the right: segment 3 (rightmost), 2, then 1 */
    bSegment3 = bSegment2 = bSegment1 = 0;
    ulNbGaugeVertices = 0;
    if (xValueX < xGaugeEnd) {
        bSegment3 = 1;
        ulNbGaugeVertices = 4;
        xQuad3X = xValueX;
        xQuad3U = GLI_g_stBossBarSegment3UV.xU2
                  - (GLI_g_stBossBarSegment3UV.xU2 - GLI_g_stBossBarSegment3UV.xU1) * (xGaugeEnd - xValueX)
                        / (xGaugeEnd - xSeg2End);
    }
    if (xValueX < xSeg2End) {
        bSegment2 = 1;
        ulNbGaugeVertices += 4;
        xQuad3X = xSeg2End;
        xQuad3U = GLI_g_stBossBarSegment3UV.xU1;
        xQuad2X = xValueX;
        xQuad2U = GLI_g_stBossBarSegment2UV.xU2
                  - (GLI_g_stBossBarSegment2UV.xU2 - GLI_g_stBossBarSegment2UV.xU1) * (xSeg2End - xValueX)
                        / (xSeg2End - xSeg1End);
    }
    if (xValueX < xSeg1End) {
        bSegment1 = 1;
        ulNbGaugeVertices += 4;
        xQuad2X = xSeg1End;
        xQuad1X = xValueX;
        xQuad2U = GLI_g_stBossBarSegment2UV.xU1;
        xQuad1U = GLI_g_stBossBarSegment1UV.xU2
                  - (GLI_g_stBossBarSegment1UV.xU2 - GLI_g_stBossBarSegment1UV.xU1) * (xSeg1End - xValueX)
                        / (xSeg1End - xGaugeStart);
    }
    if (!GLI_fn_bLockLifeBarVertices(ulNbGaugeVertices))
        return;
    GLI_fn_vLifeBarSetColors(ulNbGaugeVertices, ulColor);
    p_stVertex = &GLI_g_p_vSpriteVertices[GLI_g_ulNbSpriteVertices];
    if (bSegment3) {
        GLI_fn_vLifeBarQuad(p_stVertex, xQuad3X, xGaugeTop, xGaugeEnd, xGaugeBottom, xQuad3U,
                            &GLI_g_stBossBarSegment3UV);
        p_stVertex += 4;
    }
    if (bSegment2) {
        GLI_fn_vLifeBarQuad(p_stVertex, xQuad2X, xGaugeTop, xSeg2End, xGaugeBottom, xQuad2U,
                            &GLI_g_stBossBarSegment2UV);
        p_stVertex += 4;
    }
    if (bSegment1)
        GLI_fn_vLifeBarQuad(p_stVertex, xQuad1X, xGaugeTop, xSeg1End, xGaugeBottom, xQuad1U,
                            &GLI_g_stBossBarSegment1UV);
    IDirect3DVertexBuffer8_Unlock(GLI_g_p_stSpriteVertexBuffer);
    if (ulNbGaugeVertices != 0)
        GLI_fn_vLifeBarDraw(ulNbGaugeVertices);
    GLI_g_ulNbSpriteVertices += ulNbGaugeVertices;
    if (bFog == 1)
        GLI_vFogOn();
}

/* ==== Barres du joueur ==================================================================================
 * EN: ==== Player bars ======================================================================================= */

/* Sommet du cadran (éventail de triangles) : position (xX, xY), coordonnées de texture
 * EN: Vertex of the dial (triangle fan): position (xX, xY), texture coordinates */
static void GLI_fn_vLifeBarDialVertex(GLI_tdstSpriteVertex *p_stVertex, float xX, float xY, ubiU32 ulColor, float xU,
                                      float xV)
{
    p_stVertex->fX = xX;
    p_stVertex->fY = xY;
    p_stVertex->fZ = GLI_C_xSpriteZ;
    p_stVertex->fRHW = GLI_C_xSpriteRHW;
    p_stVertex->ulColor = ulColor;
    p_stVertex->fU = xU;
    p_stVertex->fV = xV;
}

/* 0x1065b0 — barres de vie du joueur (si leur opacité n'est pas nulle) : cadran rond (paramètre 2 en pourcentage,
 * second tampon des sprites, éventail de triangles), cadre, rallonge (d'autant plus longue que le maximum,
 * paramètre 4, est grand), embout, élément facultatif (paramètre 5 non nul), puis les parties vides des trois
 * segments de la jauge à droite de la valeur (paramètre 3 sur le maximum). Position : bas droit du cadre en
 * paramètres 0 et 1, en pourcentage de l'écran. Un échec du verrouillage quitte sans rétablir le brouillard.
 *
 * EN: player health bars (if their opacity is not zero): round dial (parameter 2 as percentage,
 * second sprite buffer, triangle fan), frame, extension (longer the larger the maximum,
 * parameter 4), end piece, optional element (parameter 5 nonzero), then the empty parts of the three
 * gauge segments to the right of the value (parameter 3 over the maximum). Position: bottom right of the frame in
 * parameters 0 and 1, as screen percentage. A lock failure exits without restoring the fog. */
void GLI_vDisplayLifeBars(void)
{
    GLI_tdstDeviceAttributesView stDev;
    GLI_tdstSpriteVertex *p_stVertex;
    ubiU32 ulColor, ulExtra, ulNbFrameVertices, ulNbGaugeVertices, ulNbDialTriangles, ulStep;
    ubiS32 bFog;
    ACP_tdxBool bSegment3, bSegment2, bSegment1;
    float xScreenX, xScreenY, xToScreenX, xToScreenY, xRatio, xUVToX, xUVToY, xFrameW, xFrameH;
    float xLeft, xRight, xTop, xBottom, xExtension, xExtensionShift, xCapRight, xCapTop, xCapLeft;
    float xValueX, xGaugeStart, xSeg1End, xSeg2End, xGaugeEnd, xGaugeTop, xGaugeBottom;
    float xValue, xMax;
    /* bornes gauches des parties vides : posées seulement avec leur drapeau, lues de même
     * EN: left bounds of the empty parts: set only with their flag, read likewise */
    float xQuad1X = 0.0f, xQuad1U = 0.0f, xQuad2X = 0.0f, xQuad2U = 0.0f, xQuad3X = 0.0f, xQuad3U = 0.0f;

    if (GLI_g_ulLifeBarsAlpha == 0)
        return;
    xMax = GLI_g_stLifeBars.a6_fParams[4];
    xValue = GLI_g_stLifeBars.a6_fParams[3];
    ulColor = GLI_g_ulLifeBarsAlpha | GLI_C_ulOpaqueRGB;
    GLD_bGetDeviceAttributes(GAM_g_stEngineStructure.swDisplayDevice, &stDev);
    /* le champ +0x04 sert d'abscisse et +0x00 d'ordonnée (comme pour la barre de boss)
     * EN: field +0x04 serves as x and +0x00 as y (as for the boss bar) */
    xScreenX = (float)stDev.ulHeight;
    xScreenY = (float)stDev.ulWidth;
    xToScreenX = GLI_C_xLifeBarPercent * xScreenX;
    xToScreenY = GLI_C_xLifeBarPercent * xScreenY;
    ulExtra = GLI_fn_ulLifeBarFloatToU32(GLI_g_stLifeBars.a6_fParams[5]);
    bFog = GLI_BIG_GLOBALS->bFogIsOn;
    GLI_fn_vLifeBarBeginMaterial(GLI_g_stLifeBars.p_stMaterial);

    /* échelles (comme la barre de boss) et cadre : bas droit en paramètres 0 et 1, hauteur 20 %
     * EN: scales (like the boss bar) and frame: bottom right in parameters 0 and 1, height 20% */
    xFrameH = GLI_g_stLifeBarFrameUV.xV1 - GLI_g_stLifeBarFrameUV.xV2;
    xFrameW = GLI_g_stLifeBarFrameUV.xU2 - GLI_g_stLifeBarFrameUV.xU1;
    xRatio = GLI_C_xLifeBarHeight / (xScreenX / xScreenY) * xFrameW / xFrameH;
    xTop = (GLI_g_stLifeBars.a6_fParams[1] - GLI_C_xLifeBarHeight) * xToScreenY;
    xUVToX = xToScreenX * (xRatio / xFrameW);
    xUVToY = xToScreenY * (GLI_C_xLifeBarHeight / xFrameH);
    xLeft = (GLI_g_stLifeBars.a6_fParams[0] - xRatio) * xToScreenX;
    /* rallonge : proportionnelle au maximum, moins la place déjà prise à droite de la jauge
     * EN: extension: proportional to the maximum, minus the room already taken to the right of the gauge */
    xExtension = (GLI_C_xLifeBarExtensionWidth * xScreenX
                  - R3_FMA(xUVToX, GLI_g_stLifeBarFrameUV.xU2 - GLI_g_stLifeBarGaugePosRight.xU2,
                           xUVToX * (GLI_g_stLifeBarGaugePosLeft.xU1 - GLI_g_stLifeBarCapUV.xU1)))
                 * xMax;
    xSeg2End = R3_FMA(xUVToX, GLI_g_stLifeBarGaugePosRight.xU1 - GLI_g_stLifeBarFrameUV.xU1, xLeft);
    xGaugeEnd = R3_FMA(xUVToX, GLI_g_stLifeBarGaugePosRight.xU2 - GLI_g_stLifeBarFrameUV.xU1, xLeft);
    xExtension = GLI_C_xLifeBarExtensionScale * xExtension;
    xSeg1End = R3_FMA(xUVToX, GLI_g_stLifeBarGaugePosLeft.xU2 - GLI_g_stLifeBarFrameUV.xU1, xLeft);
    xRight = GLI_g_stLifeBars.a6_fParams[0] * xToScreenX;
    /* sic : longueur en abscisse corrigée par l'échelle des ordonnées
     * EN: sic: horizontal length corrected by the vertical scale */
    xExtension = GLI_M_xFNMS(xUVToY, GLI_g_stLifeBarGaugePosRight.xU2 - GLI_g_stLifeBarFrameUV.xU1, xExtension);
    xBottom = GLI_g_stLifeBars.a6_fParams[1] * xToScreenY;
    xGaugeTop = R3_FMA(xUVToY, GLI_g_stLifeBarFrameUV.xV1 - GLI_g_stLifeBarGaugePosRight.xV1, xTop);
    xGaugeBottom = R3_FMA(xUVToY, GLI_g_stLifeBarFrameUV.xV1 - GLI_g_stLifeBarGaugePosRight.xV2, xTop);
    xGaugeStart = R3_FMA(xUVToX, GLI_g_stLifeBarGaugePosLeft.xU1 - GLI_g_stLifeBarFrameUV.xU1, xLeft);
    xExtensionShift = 0.0f;
    if (xExtension > 0.0f) {
        /* rallonge visible : début de la jauge et fin du segment 1 décalés à gauche
         * EN: extension visible: gauge start and end of segment 1 shifted left */
        xExtensionShift = GLI_M_xFNMS(xUVToX, GLI_g_stLifeBarCapUV.xU2 - GLI_g_stLifeBarGaugePosLeft.xU2,
                                      xExtension);
        xGaugeStart = xGaugeStart - xExtensionShift;
        xSeg1End = xSeg1End - xExtensionShift;
        ulNbFrameVertices = 16;
    } else {
        ulNbFrameVertices = 12;
    }
    if (ulExtra == 0)
        ulNbFrameVertices -= 4;
    xValueX = GLI_M_xFNMS(xValue / xMax, xGaugeEnd - xGaugeStart, xGaugeEnd);

    /* cadran : éventail autour du centre, de 5 pi / 8 à 5 pi / 8 + 15 pi / 8 × paramètre 2 / 100, par pas de
     * 5 pi / 32 (douze au plus) ; sommets écrits à l'adresse lue AVANT le verrouillage, comme l'original
     * EN: dial: fan around the center, from 5 pi / 8 to 5 pi / 8 + 15 pi / 8 × parameter 2 / 100, in steps of
     * 5 pi / 32 (twelve at most); vertices written at the address read BEFORE the lock, like the original */
    if (GLI_g_stLifeBars.a6_fParams[2] > 0.0f) {
        float xDialYV2 = R3_FMA(xUVToY, GLI_g_stLifeBarFrameUV.xV1 - GLI_g_stLifeBarDialPos.xV2, xTop);
        float xDialYV1 = R3_FMA(xUVToY, GLI_g_stLifeBarFrameUV.xV1 - GLI_g_stLifeBarDialPos.xV1, xTop);
        float xDialXU2 = R3_FMA(xUVToX, GLI_g_stLifeBarDialPos.xU2 - GLI_g_stLifeBarFrameUV.xU1, xLeft);
        float xDialXU1 = R3_FMA(xUVToX, GLI_g_stLifeBarDialPos.xU1 - GLI_g_stLifeBarFrameUV.xU1, xLeft);
        float xCentreY, xCentreX, xRadiusY, xRadiusX, xRadiusU, xRadiusV, xEndAngle, xAngle, xCos, xSin, xUsed;
        ACP_tdxBool bLast;

        p_stVertex = GLI_g_p_vSprite2Vertices;
        xAngle = GLI_C_xDialStartAngle;
        xCentreY = GLI_C_xHalf * (xDialYV1 + xDialYV2);
        xEndAngle = R3_FMA(GLI_C_xDialSweep, GLI_C_xLifeBarPercent * GLI_g_stLifeBars.a6_fParams[2],
                           GLI_C_xDialStartAngle);
        xCentreX = GLI_C_xHalf * (xDialXU1 + xDialXU2);
        xRadiusY = xDialYV2 - xCentreY;
        xRadiusU = GLI_g_stLifeBarDialEdgeUV.xU2 - GLI_g_a2_xLifeBarDialCentreUV[0];
        xRadiusX = xDialXU2 - xCentreX;
        xRadiusV = GLI_g_a2_xLifeBarDialCentreUV[1] - GLI_g_stLifeBarDialEdgeUV.xV2;
        xCos = (float)cos(GLI_C_xDialStartAngle);
        xSin = (float)sin(xAngle);
        if (IDirect3DVertexBuffer8_Lock(GLI_g_p_stSprite2VertexBuffer, 0, 0, (ubiU8 **)&GLI_g_p_vSprite2Vertices,
                                        D3DLOCK_DISCARD) < 0) {
            GLI_g_p_vSprite2Vertices = NULL;
            return;
        }
        ulNbDialTriangles = 0;
        GLI_fn_vLifeBarDialVertex(&p_stVertex[0], xCentreX, GLI_C_xOne + xCentreY, ulColor,
                                  GLI_g_a2_xLifeBarDialCentreUV[0], GLI_g_a2_xLifeBarDialCentreUV[1]);
        GLI_fn_vLifeBarDialVertex(&p_stVertex[1], R3_FMA(xCos, xRadiusX, xCentreX),
                                  GLI_M_xFNMS(xSin, xRadiusY, xCentreY), ulColor,
                                  R3_FMA(xCos, xRadiusU, GLI_g_a2_xLifeBarDialCentreUV[0]),
                                  R3_FMA(xSin, xRadiusV, GLI_g_a2_xLifeBarDialCentreUV[1]));
        p_stVertex += 2;
        for (ulStep = 0; ulStep < GLI_C_ulDialMaxSteps; ulStep++) {
            xAngle = xAngle + GLI_C_xDialStep;
            xUsed = xAngle;
            bLast = 0;
            if (!(xEndAngle > xAngle)) {
                /* dernier pas : arrêté sur l'angle final | EN: last step: stopped at the final angle */
                xUsed = xEndAngle;
                bLast = 1;
            }
            xCos = (float)cos(xUsed);
            xSin = (float)sin(xUsed);
            ulNbDialTriangles++;
            GLI_fn_vLifeBarDialVertex(p_stVertex, R3_FMA(xCos, xRadiusX, xCentreX),
                                      GLI_M_xFNMS(xSin, xRadiusY, xCentreY), ulColor,
                                      R3_FMA(xCos, xRadiusU, GLI_g_a2_xLifeBarDialCentreUV[0]),
                                      R3_FMA(xSin, xRadiusV, GLI_g_a2_xLifeBarDialCentreUV[1]));
            p_stVertex++;
            if (bLast)
                break;
        }
        IDirect3DVertexBuffer8_Unlock(GLI_g_p_stSprite2VertexBuffer);
        IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, GLI_g_p_stSprite2VertexBuffer,
                                         sizeof(GLI_tdstSpriteVertex));
        IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, GLI_C_ulSpriteVertexFVF);
        IDirect3DDevice8_DrawPrimitive(GLI_DX8_g_p_stDevice, GLI_C_ulTriangleFan, 0, ulNbDialTriangles);
    }

    /* cadre, rallonge, embout, élément facultatif | EN: frame, extension, end piece, optional element */
    if (!GLI_fn_bLockLifeBarVertices(ulNbFrameVertices))
        return;
    GLI_fn_vLifeBarResetTextureTransform();
    GLI_fn_vLifeBarSetColors(ulNbFrameVertices, ulColor);
    p_stVertex = &GLI_g_p_vSpriteVertices[GLI_g_ulNbSpriteVertices];
    GLI_fn_vLifeBarQuad(p_stVertex, xLeft, xTop, xRight, xBottom, GLI_g_stLifeBarFrameUV.xU1,
                        &GLI_g_stLifeBarFrameUV);
    p_stVertex += 4;
    xCapTop = GLI_M_xFNMS(xToScreenY,
                          GLI_C_xLifeBarHeight * (GLI_g_stLifeBarExtensionUV.xV2 - GLI_g_stLifeBarExtensionUV.xV1)
                              / (GLI_g_stLifeBarFrameUV.xV2 - GLI_g_stLifeBarFrameUV.xV1),
                          xBottom);
    if (xExtension > 0.0f) {
        xCapRight = xLeft - xExtensionShift;
        GLI_fn_vLifeBarQuad(p_stVertex, xCapRight, xCapTop, xLeft, xBottom, GLI_g_stLifeBarExtensionUV.xU1,
                            &GLI_g_stLifeBarExtensionUV);
        p_stVertex += 4;
    } else {
        xCapRight = xLeft;
    }
    xCapLeft = GLI_M_xFNMS(xToScreenX,
                           xRatio * (GLI_g_stLifeBarCapUV.xU2 - GLI_g_stLifeBarCapUV.xU1)
                               / (GLI_g_stLifeBarFrameUV.xU2 - GLI_g_stLifeBarFrameUV.xU1),
                           xCapRight);
    GLI_fn_vLifeBarQuad(p_stVertex, xCapLeft, xCapTop, xCapRight, xBottom, GLI_g_stLifeBarCapUV.xU1,
                        &GLI_g_stLifeBarCapUV);
    if (ulExtra != 0) {
        float xX1 = R3_FMA(xUVToX, GLI_g_stLifeBarExtraPos.xU1 - GLI_g_stLifeBarFrameUV.xU1, xLeft);
        float xY1 = R3_FMA(xUVToY, GLI_g_stLifeBarFrameUV.xV1 - GLI_g_stLifeBarExtraPos.xV1, xTop);
        float xY2 = R3_FMA(xUVToY, GLI_g_stLifeBarFrameUV.xV1 - GLI_g_stLifeBarExtraPos.xV2, xTop);
        float xX2 = R3_FMA(xUVToX, GLI_g_stLifeBarExtraPos.xU2 - GLI_g_stLifeBarFrameUV.xU1, xLeft);

        GLI_fn_vLifeBarQuad(&p_stVertex[4], xX1, xY1, xX2, xY2, GLI_g_stLifeBarExtraUV.xU1, &GLI_g_stLifeBarExtraUV);
    }
    IDirect3DVertexBuffer8_Unlock(GLI_g_p_stSpriteVertexBuffer);
    GLI_fn_vLifeBarDraw(ulNbFrameVertices);
    /* sic : 16 sommets comptés quel que soit le nombre dessiné (8 à 16) ; place perdue sans autre effet
     * EN: sic: 16 vertices counted whatever the number drawn (8 to 16); wasted space with no other effect */
    GLI_g_ulNbSpriteVertices += 16;

    /* parties vides de la jauge, de la valeur vers la droite : segment 3 (le plus à droite), 2, puis 1
     * EN: empty parts of the gauge, from the value to the right: segment 3 (rightmost), 2, then 1 */
    bSegment3 = bSegment2 = bSegment1 = 0;
    ulNbGaugeVertices = 0;
    if (xValueX < xGaugeEnd) {
        bSegment3 = 1;
        ulNbGaugeVertices = 4;
        xQuad3X = xValueX;
        xQuad3U = GLI_g_stLifeBarSegment3UV.xU2
                  - (GLI_g_stLifeBarSegment3UV.xU2 - GLI_g_stLifeBarSegment3UV.xU1) * (xGaugeEnd - xValueX)
                        / (xGaugeEnd - xSeg2End);
    }
    if (xValueX < xSeg2End) {
        bSegment2 = 1;
        ulNbGaugeVertices += 4;
        xQuad3X = xSeg2End;
        xQuad3U = GLI_g_stLifeBarSegment3UV.xU1;
        xQuad2X = xValueX;
        xQuad2U = GLI_g_stLifeBarSegment2UV.xU2
                  - (GLI_g_stLifeBarSegment2UV.xU2 - GLI_g_stLifeBarSegment2UV.xU1) * (xSeg2End - xValueX)
                        / (xSeg2End - xSeg1End);
    }
    if (xValueX < xSeg1End) {
        bSegment1 = 1;
        ulNbGaugeVertices += 4;
        xQuad2X = xSeg1End;
        xQuad1X = xValueX;
        xQuad2U = GLI_g_stLifeBarSegment2UV.xU1;
        xQuad1U = GLI_g_stLifeBarSegment1UV.xU2
                  - (GLI_g_stLifeBarSegment1UV.xU2 - GLI_g_stLifeBarSegment1UV.xU1) * (xSeg1End - xValueX)
                        / (xSeg1End - xGaugeStart);
    }
    if (!GLI_fn_bLockLifeBarVertices(ulNbGaugeVertices))
        return;
    GLI_fn_vLifeBarSetColors(ulNbGaugeVertices, ulColor);
    p_stVertex = &GLI_g_p_vSpriteVertices[GLI_g_ulNbSpriteVertices];
    if (bSegment3) {
        GLI_fn_vLifeBarQuad(p_stVertex, xQuad3X, xGaugeTop, xGaugeEnd, xGaugeBottom, xQuad3U,
                            &GLI_g_stLifeBarSegment3UV);
        p_stVertex += 4;
    }
    if (bSegment2) {
        GLI_fn_vLifeBarQuad(p_stVertex, xQuad2X, xGaugeTop, xSeg2End, xGaugeBottom, xQuad2U,
                            &GLI_g_stLifeBarSegment2UV);
        p_stVertex += 4;
    }
    if (bSegment1)
        GLI_fn_vLifeBarQuad(p_stVertex, xQuad1X, xGaugeTop, xSeg1End, xGaugeBottom, xQuad1U,
                            &GLI_g_stLifeBarSegment1UV);
    IDirect3DVertexBuffer8_Unlock(GLI_g_p_stSpriteVertexBuffer);
    if (ulNbGaugeVertices != 0)
        GLI_fn_vLifeBarDraw(ulNbGaugeVertices);
    GLI_g_ulNbSpriteVertices += ulNbGaugeVertices;
    if (bFog == 1)
        GLI_vFogOn();
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
const float GLI_g_a2_xLifeBarDialCentreUV[2] = {0x1.1800000000000p-3f, 0x1.c000000000000p-3f};   /* données+0x10220 */
const GLI_tdstLifeBarUV GLI_g_a5_stBossBarCounterUV[5] = {{0, 0x1.fe00000000000p-1f, 0x1.0000000000000p-3f, 0x1.be00000000000p-1f}, {0x1.0800000000000p-3f, 0x1.fe00000000000p-1f, 0x1.0400000000000p-2f, 0x1.be00000000000p-1f}, {0x1.0800000000000p-2f, 0x1.fe00000000000p-1f, 0x1.8800000000000p-2f, 0x1.be00000000000p-1f}, {0x1.8c00000000000p-2f, 0x1.fe00000000000p-1f, 0x1.0600000000000p-1f, 0x1.be00000000000p-1f}, {0, 0x1.b600000000000p-1f, 0x1.0000000000000p-3f, 0x1.7600000000000p-1f}};   /* données+0x102a8 */
const GLI_tdstLifeBarUV GLI_g_stBossBarCapUV = {0x1.9400000000000p-2f, 0x1.5000000000000p-1f, 0x1.ac00000000000p-2f, 0x1.1200000000000p-1f};   /* données+0x10238 */
const GLI_tdstLifeBarUV GLI_g_stBossBarCounterPos = {0x1.b000000000000p-1f, 0x1.9200000000000p-1f, 0x1.f600000000000p-1f, 0x1.4e00000000000p-1f};   /* données+0x102f8 */
const GLI_tdstLifeBarUV GLI_g_stBossBarFrameUV = {0x1.2600000000000p-1f, 0x1.9a00000000000p-1f, 0x1.fe00000000000p-1f, 0x1.1200000000000p-1f};   /* données+0x10248 */
const GLI_tdstLifeBarUV GLI_g_stBossBarGaugePos = {0x1.d200000000000p-1f, 0x1.4000000000000p-1f, 0x1.e600000000000p-1f, 0x1.2000000000000p-1f};   /* données+0x10288 */
const GLI_tdstLifeBarUV GLI_g_stBossBarIconUV = {0x1.9000000000000p-2f, 0x1.9c00000000000p-1f, 0x1.1a00000000000p-1f, 0x1.5e00000000000p-1f};   /* données+0x10228 */
const GLI_tdstLifeBarUV GLI_g_stBossBarSegment1UV = {0x1.a000000000000p-4f, 0x1.2a00000000000p-1f, 0x1.4000000000000p-3f, 0x1.0a00000000000p-1f};   /* données+0x10258 */
const GLI_tdstLifeBarUV GLI_g_stBossBarSegment2UV = {0x1.7000000000000p-3f, 0x1.2a00000000000p-1f, 0x1.e000000000000p-3f, 0x1.0a00000000000p-1f};   /* données+0x10268 */
const GLI_tdstLifeBarUV GLI_g_stBossBarSegment3UV = {0x1.0800000000000p-2f, 0x1.2a00000000000p-1f, 0x1.3000000000000p-2f, 0x1.0a00000000000p-1f};   /* données+0x10278 */
const GLI_tdstLifeBarUV GLI_g_stBossBarSegmentStart = {0x1.d000000000000p-2f, 0x1.4000000000000p-1f, 0x1.0400000000000p-1f, 0x1.2000000000000p-1f};   /* données+0x10298 */
const GLI_tdstLifeBarUV GLI_g_stLifeBarCapUV = {0x1.9000000000000p-2f, 0x1.2c00000000000p-2f, 0x1.1a00000000000p-1f, 0x1.4000000000000p-3f};   /* données+0x10160 */
const GLI_tdstLifeBarUV GLI_g_stLifeBarDialEdgeUV = {0x1.8000000000000p-7f, 0x1.6000000000000p-2f, 0x1.0c00000000000p-2f, 0x1.8000000000000p-4f};   /* données+0x101c0 */
const GLI_tdstLifeBarUV GLI_g_stLifeBarDialPos = {0x1.7800000000000p-1f, 0x1.8400000000000p-2f, 0x1.f800000000000p-1f, 0x1.0800000000000p-3f};   /* données+0x10210 */
const GLI_tdstLifeBarUV GLI_g_stLifeBarExtensionUV = {0x1.9400000000000p-2f, 0x1.2800000000000p-3f, 0x1.ac00000000000p-2f, 0x1.0000000000000p-7f};   /* données+0x10170 */
const GLI_tdstLifeBarUV GLI_g_stLifeBarExtraPos = {0x1.9a00000000000p-1f, 0x1.4800000000000p-2f, 0x1.de00000000000p-1f, 0x1.8000000000000p-3f};   /* données+0x101e0 */
const GLI_tdstLifeBarUV GLI_g_stLifeBarExtraUV = {0x1.0c00000000000p-1f, 0x1.fe00000000000p-1f, 0x1.5000000000000p-1f, 0x1.ba00000000000p-1f};   /* données+0x101d0 */
const GLI_tdstLifeBarUV GLI_g_stLifeBarFrameUV = {0x1.2600000000000p-1f, 0x1.0400000000000p-1f, 0x1.fe00000000000p-1f, 0x1.0000000000000p-7f};   /* données+0x10180 */
const GLI_tdstLifeBarUV GLI_g_stLifeBarGaugePosLeft = {0x1.ec00000000000p-2f, 0x1.d000000000000p-4f, 0x1.1200000000000p-1f, 0x1.a000000000000p-5f};   /* données+0x10200 */
const GLI_tdstLifeBarUV GLI_g_stLifeBarGaugePosRight = {0x1.c000000000000p-1f, 0x1.d000000000000p-4f, 0x1.d400000000000p-1f, 0x1.a000000000000p-5f};   /* données+0x101f0 */
const GLI_tdstLifeBarUV GLI_g_stLifeBarSegment1UV = {0x1.a000000000000p-4f, 0x1.3000000000000p-4f, 0x1.4000000000000p-3f, 0x1.8000000000000p-7f};   /* données+0x10190 */
const GLI_tdstLifeBarUV GLI_g_stLifeBarSegment2UV = {0x1.7000000000000p-3f, 0x1.3000000000000p-4f, 0x1.e000000000000p-3f, 0x1.8000000000000p-7f};   /* données+0x101a0 */
const GLI_tdstLifeBarUV GLI_g_stLifeBarSegment3UV = {0x1.0800000000000p-2f, 0x1.3000000000000p-4f, 0x1.3000000000000p-2f, 0x1.8000000000000p-7f};   /* données+0x101b0 */
#endif /* R3_NATIVE */
