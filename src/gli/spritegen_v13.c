/*
 * spritegen_v13.c — vague 13 (lot fx_sprites) : dessin des sprites semés sur les faces d'un élément (générateur de
 * sprites, appelé par GLI_vSendEITToSpriteGenerator, src/gli/gli_v12.c). Chaque sprite devient un quad de quatre
 * sommets GLI_tdstVertex3D écrit dans le tampon de la pluie (positions par GLI_g_p_ucRainCurrentVertex, couleurs par
 * GLI_g_p_ucRainVertices, qui avancent ensemble), dessiné par paquets de 1996 sommets, puis à la fin.
 *
 * Quatre variantes : sprites face à la caméra (axes GLI_g_stSpriteGenSide/Up déjà calculés) ou « 3D » (axes
 * recalculés d'après la normale de la face, au premier sprite et après chaque premier sprite d'une face), chacune
 * avec une texture fixe ou animée (planche de ulNbColumns × ulNbRows images, nombres rangés dans les octets du bleu
 * diffus du matériau ; ulNbFrames images jouées à 20 images par seconde).
 * Globales : src/gli/globals.tsv.
 *
 * EN: spritegen_v13.c — wave 13 (fx_sprites batch): drawing of the sprites sown on the faces of an element (sprite
 * generator, called by GLI_vSendEITToSpriteGenerator, src/gli/gli_v12.c). Each sprite becomes a quad of four
 * GLI_tdstVertex3D vertices written into the rain buffer (positions through GLI_g_p_ucRainCurrentVertex, colors
 * through GLI_g_p_ucRainVertices, which advance together), drawn in batches of 1996 vertices, then at the end.
 *
 * Four variants: camera-facing sprites (axes GLI_g_stSpriteGenSide/Up already computed) or "3D" (axes
 * recomputed from the face normal, at the first sprite and after each first sprite of a face), each
 * with a fixed or animated texture (sheet of ulNbColumns × ulNbRows images, numbers stored in the bytes of the
 * material's diffuse blue; ulNbFrames images played at 20 images per second).
 * Globals: src/gli/globals.tsv.
 */
#include "gli.h"
#include "gli_dx8.h"
#include "../fx/fx.h"
#include "../gld/gld.h"

extern IDirect3DDevice8 *GLI_DX8_g_p_stDevice;
extern IDirect3DIndexBuffer8 *GLI_g_p_stQuadIndexBuffer;
extern IDirect3DVertexBuffer8 *GLI_g_p_stRainVertexBuffer;
extern ubiU32 GLI_g_ulNbRainVertices;
extern ubiU8 *GLI_g_p_ucRainVertices;
extern ubiU8 *GLI_g_p_ucRainCurrentVertex;
extern MTH3D_tdstVector GLI_g_stSpriteGenUp;
extern MTH3D_tdstVector GLI_g_stSpriteGenSide;
extern GLI_tdstCamera *GLI_g_p_stSpriteGenCamera;
extern GLD_tdstViewportAttributes *GLI_g_p_stElementViewport;
extern ubiU32 GLI_g_ulSpriteGenNbPasses;

void GLI_vStartDrawWorldSpriteList(void *p_vUnused, float xSizeX, float xSizeY, GLD_tdstViewportAttributes *p_stVpt,
                                   ubiU32 ulUnused);
void GLI_v_CalculateVectorsFor3DSpriteGen(MAT_tdstTransformation *p_stMatrix, J_ParticleSprite *p_stSprite,
                                          float xSizeX, float xSizeY);

#define GLI_C_ulSpriteGenFlushVertices 1996u  /* tampon dessiné et vidé au-delà
                                               * EN: buffer drawn and emptied beyond this */
#define GLI_C_ulSpriteGenVertexStride 24u     /* GLI_tdstVertex3D */
#define GLI_C_ulSpriteGenVertexFVF 0x142u     /* D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1 */
#define GLI_C_xSpriteGenSizeScale 10.0f       /* tailles = 10 × (rouge, vert) de l'ambiante du matériau
                                               * EN: sizes = 10 × (red, green) of the material ambient */
#define GLI_C_xSpriteGenMinSize 0.00999999978f
#define GLI_C_xSpriteGenMaxColor 255.0f
#define GLI_C_xSpriteGenNearDepth2 9.0f       /* profondeur² sous laquelle le sprite n'est pas dessiné ...
                                               * EN: depth² under which the sprite is not drawn ... */
#define GLI_C_xSpriteGenFadeDepth2 25.0f      /* ... et sous laquelle il s'efface (de 9 à 25)
                                               * EN: ... and under which it fades out (from 9 to 25) */
#define GLI_C_xSpriteGenFadeScale 0.0625f     /* 1 / (25 - 9) */
#define GLI_C_xSpriteGenFramesPerTime 25.0f   /* image de l'animation : 0,8 × 25 × GLI_g_xCurrentTime
                                               * EN: animation image: 0.8 × 25 × GLI_g_xCurrentTime */
#define GLI_C_xSpriteGenFrameScale 0.800000012f

/* ---- tampon des quads ---- | EN: ---- quad buffer ---- */

/* Dessine les quads en attente | EN: Draw the pending quads */
static void GLI_fn_vDrawSpriteGenQuads(void)
{
    IDirect3DVertexBuffer8_Unlock(GLI_g_p_stRainVertexBuffer);
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, GLI_g_p_stRainVertexBuffer,
                                     GLI_C_ulSpriteGenVertexStride);
    IDirect3DDevice8_SetIndices(GLI_DX8_g_p_stDevice, GLI_g_p_stQuadIndexBuffer, 0);
    IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, GLI_C_ulSpriteGenVertexFVF);
    IDirect3DDevice8_DrawIndexedPrimitive(GLI_DX8_g_p_stDevice, D3DPT_TRIANGLELIST, 0, GLI_g_ulNbRainVertices, 0,
                                          GLI_g_ulNbRainVertices >> 1);
}

/* Tampon plein : dessiné, puis reverrouillé (vidé) | EN: Buffer full: drawn, then relocked (discarded) */
static void GLI_fn_vFlushFullSpriteGenQuads(void)
{
    if (GLI_g_ulNbRainVertices < GLI_C_ulSpriteGenFlushVertices)
        return;
    GLI_fn_vDrawSpriteGenQuads();
    if (IDirect3DVertexBuffer8_Lock(GLI_g_p_stRainVertexBuffer, 0, 0, &GLI_g_p_ucRainVertices, D3DLOCK_DISCARD) < 0)
        GLI_g_p_ucRainVertices = NULL;
    GLI_g_ulNbRainVertices = 0;
    GLI_g_p_ucRainCurrentVertex = GLI_g_p_ucRainVertices;
}

/* Un quad de plus écrit ; tampon plein : vidé | EN: One more quad written; buffer full: emptied */
static void GLI_fn_vNextSpriteGenQuad(void)
{
    ubiU32 ulNb = GLI_g_ulNbRainVertices + 4;
    ubiU8 *p_ucCurrent = GLI_g_p_ucRainCurrentVertex + 4 * GLI_C_ulSpriteGenVertexStride;
    ubiU8 *p_ucVertices = GLI_g_p_ucRainVertices + 4 * GLI_C_ulSpriteGenVertexStride;

    GLI_g_ulNbRainVertices = ulNb;
    GLI_g_p_ucRainCurrentVertex = p_ucCurrent;
    GLI_g_p_ucRainVertices = p_ucVertices;
    GLI_fn_vFlushFullSpriteGenQuads();
}

/* Fin de liste : quads en attente dessinés, sinon tampon simplement déverrouillé
 * EN: End of list: pending quads drawn, otherwise buffer simply unlocked */
static void GLI_fn_vEndSpriteGenQuads(void)
{
    if (GLI_g_ulNbRainVertices != 0) {
        GLI_fn_vDrawSpriteGenQuads();
        GLI_g_ulNbRainVertices = 0;
    } else {
        IDirect3DVertexBuffer8_Unlock(GLI_g_p_stRainVertexBuffer);
    }
}

/* Couleur ARGB du sprite (composantes 0..1 × 255, décalages sans masque comme l'original)
 * EN: ARGB color of the sprite (components 0..1 × 255, shifts without mask like the original) */
static ubiU32 GLI_fn_ulSpriteGenColor(J_ParticleSprite *p_stSprite, MTH_tdxReal xAlpha)
{
    ubiU32 ulRed = FX_fn_ulFloatToU32(GLI_C_xSpriteGenMaxColor * p_stSprite->a4_xColor[0]);
    ubiU32 ulAlpha = FX_fn_ulFloatToU32(GLI_C_xSpriteGenMaxColor * xAlpha);
    ubiU32 ulGreen = FX_fn_ulFloatToU32(GLI_C_xSpriteGenMaxColor * p_stSprite->a4_xColor[1]);
    ubiU32 ulBlue = FX_fn_ulFloatToU32(GLI_C_xSpriteGenMaxColor * p_stSprite->a4_xColor[2]);

    return (ulAlpha << 24) | (ulRed << 16) | (ulGreen << 8) | ulBlue;
}

/* Sommet ulIndex du quad en cours (pointeurs du tampon relus à chaque écriture, comme l'original)
 * EN: Vertex ulIndex of the current quad (buffer pointers reread at each write, like the original) */
static void GLI_fn_vSetSpriteGenVertex(ubiU32 ulIndex, MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ, ubiU32 ulColor,
                                       MTH_tdxReal xU, MTH_tdxReal xV)
{
    ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[ulIndex].fX = xX;
    ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[ulIndex].fY = xY;
    ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[ulIndex].fZ = xZ;
    ((GLI_tdstVertex3D *)GLI_g_p_ucRainVertices)[ulIndex].ulColor = ulColor;
    ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[ulIndex].fU = xU;
    ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[ulIndex].fV = xV;
}

/* Tailles des sprites d'après le matériau (au moins 0,01)
 * EN: Sprite sizes according to the material (at least 0.01) */
static void GLI_fn_vSpriteGenSizes(GLI_tdstMaterial *p_stMat, MTH_tdxReal *p_xSizeX, MTH_tdxReal *p_xSizeY)
{
    MTH_tdxReal xSizeX = GLI_C_xSpriteGenSizeScale * p_stMat->stAmbient.xR;
    MTH_tdxReal xSizeY = GLI_C_xSpriteGenSizeScale * p_stMat->stAmbient.xG;

    if (!(xSizeX > 0.0f))
        xSizeX = GLI_C_xSpriteGenMinSize;
    if (!(xSizeY > 0.0f))
        xSizeY = GLI_C_xSpriteGenMinSize;
    *p_xSizeX = xSizeX;
    *p_xSizeY = xSizeY;
}

/* Caméra de la fenêtre de l'élément gardée dans GLI_g_p_stSpriteGenCamera ; son inverse dans p_stInverse
 * EN: Camera of the element's window kept in GLI_g_p_stSpriteGenCamera; its inverse in p_stInverse */
static void GLI_fn_vSpriteGenCamera(MAT_tdstTransformation *p_stInverse)
{
    GLI_tdstCamera *p_stCam = (GLI_tdstCamera *)GLI_g_p_stElementViewport->p_vSpecificToXD->p_stCam;

    GLI_g_p_stSpriteGenCamera = p_stCam;
    MAT_fn_vInvert(p_stInverse, &p_stCam->stMatrix);
}

/* Planche d'animation : colonnes, lignes et images rangées dans les octets 0, 1 et 2 du bleu diffus du matériau
 * (0 compte pour 1)
 * EN: Animation sheet: columns, rows and images stored in bytes 0, 1 and 2 of the material's diffuse blue
 * (0 counts as 1) */
typedef struct GLI_tdstSpriteGenAnim {
    ubiU32 ulNbColumns;
    ubiU32 ulNbFrames;
    MTH_tdxReal xCellU;                       /* largeur d'une image dans la planche (1 / colonnes)
                                               * EN: width of an image in the sheet (1 / columns) */
    MTH_tdxReal xCellV;                       /* hauteur d'une image (1 / lignes) | EN: height of an image (1 / rows) */
} GLI_tdstSpriteGenAnim;

static void GLI_fn_vSpriteGenAnim(GLI_tdstMaterial *p_stMat, GLI_tdstSpriteGenAnim *p_stAnim)
{
    GEO_tdstColor stDiffuse;
    ubiU32 ulPacked, ulNbRows;

    GLI_xGetMaterialDiffuseCoef(p_stMat, &stDiffuse);
    ulPacked = (ubiU32)R3_FloatToS32(stDiffuse.xB);
    p_stAnim->ulNbColumns = ulPacked & 0xFF;
    ulNbRows = (ulPacked >> 8) & 0xFF;
    p_stAnim->ulNbFrames = (ulPacked >> 16) & 0xFF;
    if (p_stAnim->ulNbColumns == 0)
        p_stAnim->ulNbColumns = 1;
    if (ulNbRows == 0)
        ulNbRows = 1;
    if (p_stAnim->ulNbFrames == 0)
        p_stAnim->ulNbFrames = 1;
    p_stAnim->xCellU = 1.0f / (MTH_tdxReal)p_stAnim->ulNbColumns;
    p_stAnim->xCellV = 1.0f / (MTH_tdxReal)ulNbRows;
}

/* Quad animé : image ulFrame de la planche (V de la ligne comptée depuis le haut), sommets
 * p - (côté + haut), p + (côté - haut), p + (côté + haut), p - (côté - haut)
 * EN: Animated quad: image ulFrame of the sheet (V of the row counted from the top), vertices
 * p - (side + up), p + (side - up), p + (side + up), p - (side - up) */
static void GLI_fn_vAnimatedSpriteGenQuad(J_ParticleSprite *p_stSprite, GLI_tdstSpriteGenAnim *p_stAnim, ubiU32 ulFrame,
                                          MTH_tdxReal *a3_xSum, MTH_tdxReal *a3_xDiff)
{
    ubiU32 ulRow = ulFrame / p_stAnim->ulNbColumns;
    ubiU32 ulColumn = ulFrame - ulRow * p_stAnim->ulNbColumns;
    MTH_tdxReal xMinusCellU = -p_stAnim->xCellU, xMinusCellV = -p_stAnim->xCellV;
    MTH_tdxReal xPX = p_stSprite->stPosition.xX, xPY = p_stSprite->stPosition.xY, xPZ = p_stSprite->stPosition.xZ;
    MTH_tdxReal xV1 = R3_FMA((MTH_tdxReal)(ubiS32)ulRow, xMinusCellV, 1.0f);
    MTH_tdxReal xU0 = -(xMinusCellU * (MTH_tdxReal)ulColumn);
    MTH_tdxReal xV0 = xV1 + xMinusCellV, xU1 = xU0 - xMinusCellU;
    ubiU32 ulColor = GLI_fn_ulSpriteGenColor(p_stSprite, p_stSprite->a4_xColor[3]);

    GLI_fn_vSetSpriteGenVertex(0, xPX - a3_xSum[0], xPY - a3_xSum[1], xPZ - a3_xSum[2], ulColor, xU0, xV0);
    GLI_fn_vSetSpriteGenVertex(1, xPX + a3_xDiff[0], xPY + a3_xDiff[1], xPZ + a3_xDiff[2], ulColor, xU1, xV0);
    GLI_fn_vSetSpriteGenVertex(2, xPX + a3_xSum[0], xPY + a3_xSum[1], xPZ + a3_xSum[2], ulColor, xU1, xV1);
    GLI_fn_vSetSpriteGenVertex(3, xPX - a3_xDiff[0], xPY - a3_xDiff[1], xPZ - a3_xDiff[2], ulColor, xU0, xV1);
    GLI_fn_vNextSpriteGenQuad();
}

/* Côté + haut et côté - haut (axes courants) | EN: Side + up and side - up (current axes) */
static void GLI_fn_vSpriteGenAxes(MTH_tdxReal *a3_xSum, MTH_tdxReal *a3_xDiff)
{
    MTH_tdxReal xUpX = GLI_g_stSpriteGenUp.xX, xSideX = GLI_g_stSpriteGenSide.xX;
    MTH_tdxReal xUpY = GLI_g_stSpriteGenUp.xY, xSideY = GLI_g_stSpriteGenSide.xY;
    MTH_tdxReal xUpZ = GLI_g_stSpriteGenUp.xZ, xSideZ = GLI_g_stSpriteGenSide.xZ;

    a3_xSum[0] = xSideX + xUpX;
    a3_xDiff[0] = xSideX - xUpX;
    a3_xSum[1] = xSideY + xUpY;
    a3_xDiff[1] = xSideY - xUpY;
    a3_xSum[2] = xSideZ + xUpZ;
    a3_xDiff[2] = xSideZ - xUpZ;
}

/* Sprites 3D : un des sprites suivants (jusqu'au prochain de la passe compris) commence une face : axes à
 * recalculer
 * EN: 3D sprites: one of the following sprites (up to and including the next of the pass) starts a face: axes to
 * recompute */
static ACP_tdxBool GLI_fn_bNextFaceStarts(J_ParticleSprite *d_stSprites, ubiU32 ulIndex, ubiU32 ulStride,
                                         ACP_tdxBool bRecompute)
{
    ubiU32 j = ulIndex + 1, ulCount;

    if (j > ulIndex + ulStride)
        return bRecompute;
    for (ulCount = ulStride; ulCount != 0; ulCount--, j++)
        if (d_stSprites[j].ucFirst != 0)
            bRecompute = 1;
    return bRecompute;
}

/* ==== Les quatre variantes ==================================================================================
 * EN: ==== The four variants ===================================================================================== */

/* 0x1144d0 : sprites face à la caméra, texture fixe : un sprite trop près (profondeur² ≤ 9) n'est pas dessiné, il
 * s'efface de 25 à 9 ; quad (p - côté) - haut, (p + côté) - haut, haut + (p + côté), haut + (p - côté)
 * EN: camera-facing sprites, fixed texture: a sprite too close (depth² ≤ 9) is not drawn, it
 * fades out from 25 to 9; quad (p - side) - up, (p + side) - up, up + (p + side), up + (p - side) */
void J_DrawSpriteGenList(GLI_tdstMaterial *p_stMat, J_ParticleSprite *d_stSprites, ubiU32 ulNb)
{
    J_ParticleSprite *p_stSprite = d_stSprites;
    MTH_tdxReal xSizeX, xSizeY;
    ubiU32 i;

    GLI_fn_vSpriteGenSizes(p_stMat, &xSizeX, &xSizeY);
    GLI_vStartDrawWorldSpriteList(p_stMat, xSizeX, xSizeY, GLI_g_p_stElementViewport, 1);
    for (i = 0; i < ulNb; i++, p_stSprite++) {
        MTH3D_tdstVector stInCamera;
        MTH_tdxReal xDepth2, xAlpha;

        MTH4D_fn_vMul4DMatrix3DVertexWithoutBuffer(&stInCamera,
                                                   &GLI_g_p_stSpriteGenCamera->stMatrix.stTransformMatrix,
                                                   &p_stSprite->stPosition);
        xDepth2 = stInCamera.xZ * stInCamera.xZ;
        xAlpha = p_stSprite->a4_xColor[3];
        if (!(xDepth2 > GLI_C_xSpriteGenNearDepth2))
            continue;
        if (xDepth2 < GLI_C_xSpriteGenFadeDepth2)
            xAlpha = xAlpha * ((xDepth2 - GLI_C_xSpriteGenNearDepth2) * GLI_C_xSpriteGenFadeScale);
        if (GLI_g_p_ucRainVertices != NULL) {
            ubiU32 ulColor = GLI_fn_ulSpriteGenColor(p_stSprite, xAlpha);

            /* position, côté et haut relus pour chaque coordonnée, comme l'original
             * EN: position, side and up reread for each coordinate, like the original */
#define GLI_M_SET_XYZ(k, OP1, OP2)                                                                                \
    ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[k].fX = OP2(OP1(p_stSprite->stPosition.xX, GLI_g_stSpriteGenSide.xX), GLI_g_stSpriteGenUp.xX); \
    ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[k].fY = OP2(OP1(p_stSprite->stPosition.xY, GLI_g_stSpriteGenSide.xY), GLI_g_stSpriteGenUp.xY); \
    ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[k].fZ = OP2(OP1(p_stSprite->stPosition.xZ, GLI_g_stSpriteGenSide.xZ), GLI_g_stSpriteGenUp.xZ)
#define GLI_M_ADD(a, b) ((a) + (b))
#define GLI_M_SUB(a, b) ((a) - (b))
#define GLI_M_UPADD(a, u) ((u) + (a))
#define GLI_M_SET_COLOR_UV(k, u, v)                                                                               \
    ((GLI_tdstVertex3D *)GLI_g_p_ucRainVertices)[k].ulColor = ulColor;                                           \
    ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[k].fU = (u);                                               \
    ((GLI_tdstVertex3D *)GLI_g_p_ucRainCurrentVertex)[k].fV = (v)
            GLI_M_SET_XYZ(0, GLI_M_SUB, GLI_M_SUB);
            GLI_M_SET_COLOR_UV(0, 0.0f, 0.0f);
            GLI_M_SET_XYZ(1, GLI_M_ADD, GLI_M_SUB);
            GLI_M_SET_COLOR_UV(1, 1.0f, 0.0f);
            GLI_M_SET_XYZ(2, GLI_M_ADD, GLI_M_UPADD);
            GLI_M_SET_COLOR_UV(2, 1.0f, 1.0f);
            GLI_M_SET_XYZ(3, GLI_M_SUB, GLI_M_UPADD);
            GLI_M_SET_COLOR_UV(3, 0.0f, 1.0f);
#undef GLI_M_SET_XYZ
#undef GLI_M_ADD
#undef GLI_M_SUB
#undef GLI_M_UPADD
#undef GLI_M_SET_COLOR_UV
            GLI_fn_vNextSpriteGenQuad();
        } else {
            GLI_fn_vFlushFullSpriteGenQuads();        /* tampon non verrouillé : test du vidage quand même
                                                       * EN: buffer not locked: flush test anyway */
        }
    }
    GLI_fn_vEndSpriteGenQuads();
}

/* 0x113840 : sprites 3D (posés sur leur face), texture fixe ; sprites redondants sautés ; un pas de
 * GLI_g_ulSpriteGenNbPasses sprites ; rien si le tampon n'est pas verrouillé. Aucun sprite : rien, tampon laissé
 * verrouillé. Quad p - (côté + haut), p + (côté + haut), p + (côté - haut), p - (côté - haut).
 * EN: 3D sprites (laid on their face), fixed texture; redundant sprites skipped; a step of
 * GLI_g_ulSpriteGenNbPasses sprites; nothing if the buffer is not locked. No sprite: nothing, buffer left
 * locked. Quad p - (side + up), p + (side + up), p + (side - up), p - (side - up). */
void J_Draw3DSpriteGenList(GLI_tdstMaterial *p_stMat, J_ParticleSprite *d_stSprites, ubiU32 ulNb)
{
    MAT_tdstTransformation stInverse;
    MTH_tdxReal xSizeX, xSizeY;
    MTH_tdxReal a3_xSum[3] = { 0.0f, 0.0f, 0.0f }, a3_xDiff[3] = { 0.0f, 0.0f, 0.0f };
    ACP_tdxBool bRecompute = 1;
    ubiU32 ulStride, i;
    J_ParticleSprite *p_stSprite;

    if (ulNb == 0)
        return;
    GLI_fn_vSpriteGenSizes(p_stMat, &xSizeX, &xSizeY);
    GLI_fn_vSpriteGenCamera(&stInverse);
    GLI_vStartDrawWorldSpriteList(p_stMat, xSizeX, xSizeY, GLI_g_p_stElementViewport, 1);
    ulStride = GLI_g_ulSpriteGenNbPasses;
    if (GLI_g_p_ucRainVertices != NULL)
        for (i = 0, p_stSprite = d_stSprites; i < ulNb; i += ulStride, p_stSprite += ulStride) {
            if (bRecompute) {
                bRecompute = 0;
                GLI_v_CalculateVectorsFor3DSpriteGen(&stInverse, p_stSprite, xSizeX, xSizeY);
                GLI_fn_vSpriteGenAxes(a3_xSum, a3_xDiff);
            }
            if (p_stSprite->ucState != J_C_ucSpriteRedundant) {
                MTH_tdxReal xPX = p_stSprite->stPosition.xX, xPY = p_stSprite->stPosition.xY;
                MTH_tdxReal xPZ = p_stSprite->stPosition.xZ;
                ubiU32 ulColor = GLI_fn_ulSpriteGenColor(p_stSprite, p_stSprite->a4_xColor[3]);

                GLI_fn_vSetSpriteGenVertex(0, xPX - a3_xSum[0], xPY - a3_xSum[1], xPZ - a3_xSum[2], ulColor, 0.0f,
                                           0.0f);
                GLI_fn_vSetSpriteGenVertex(1, xPX + a3_xSum[0], xPY + a3_xSum[1], xPZ + a3_xSum[2], ulColor, 1.0f,
                                           0.0f);
                GLI_fn_vSetSpriteGenVertex(2, xPX + a3_xDiff[0], xPY + a3_xDiff[1], xPZ + a3_xDiff[2], ulColor,
                                           1.0f, 1.0f);
                GLI_fn_vSetSpriteGenVertex(3, xPX - a3_xDiff[0], xPY - a3_xDiff[1], xPZ - a3_xDiff[2], ulColor,
                                           0.0f, 1.0f);
                GLI_fn_vNextSpriteGenQuad();
            }
            bRecompute = GLI_fn_bNextFaceStarts(d_stSprites, i, ulStride, bRecompute);
        }
    GLI_fn_vEndSpriteGenQuads();
}

/* 0x113d70 : sprites face à la caméra, texture animée (image suivante à chaque sprite dessiné, à partir de celle
 * de l'heure courante) ; un pas de GLI_g_ulSpriteGenNbPasses sprites. Aucun sprite : rien.
 * EN: camera-facing sprites, animated texture (next image at each sprite drawn, starting from that
 * of the current time); a step of GLI_g_ulSpriteGenNbPasses sprites. No sprite: nothing. */
void J_DrawSpriteGenListAnimated(GLI_tdstMaterial *p_stMat, J_ParticleSprite *d_stSprites, ubiU32 ulNb)
{
    GLI_tdstSpriteGenAnim stAnim;
    MAT_tdstTransformation stInverse;
    MTH_tdxReal xSizeX, xSizeY, a3_xSum[3], a3_xDiff[3];
    ubiU32 ulFrame, ulStride, i;
    J_ParticleSprite *p_stSprite;

    GLI_fn_vSpriteGenAnim(p_stMat, &stAnim);
    if (ulNb == 0)
        return;
    ulFrame = FX_fn_ulFloatToU32(GLI_C_xSpriteGenFrameScale * (GLI_C_xSpriteGenFramesPerTime * GLI_g_xCurrentTime))
              % stAnim.ulNbFrames;
    GLI_fn_vSpriteGenSizes(p_stMat, &xSizeX, &xSizeY);
    GLI_fn_vSpriteGenCamera(&stInverse);                 /* inverse non utilisé ici | EN: inverse not used here */
    GLI_vStartDrawWorldSpriteList(p_stMat, xSizeX, xSizeY, GLI_g_p_stElementViewport, 1);
    ulStride = GLI_g_ulSpriteGenNbPasses;
    GLI_fn_vSpriteGenAxes(a3_xSum, a3_xDiff);
    for (i = 0, p_stSprite = d_stSprites; i < ulNb; i += ulStride, p_stSprite += ulStride) {
        if (p_stSprite->ucState == J_C_ucSpriteRedundant)
            continue;
        GLI_fn_vAnimatedSpriteGenQuad(p_stSprite, &stAnim, ulFrame, a3_xSum, a3_xDiff);
        ulFrame++;
        if (ulFrame == stAnim.ulNbFrames)
            ulFrame = 0;
    }
    GLI_fn_vEndSpriteGenQuads();
}

/* 0x113200 : sprites 3D, texture animée (axes recalculés comme J_Draw3DSpriteGenList, images comme
 * J_DrawSpriteGenListAnimated). Aucun sprite : rien.
 * EN: 3D sprites, animated texture (axes recomputed like J_Draw3DSpriteGenList, images like
 * J_DrawSpriteGenListAnimated). No sprite: nothing. */
void J_Draw3DSpriteGenListAnimated(GLI_tdstMaterial *p_stMat, J_ParticleSprite *d_stSprites, ubiU32 ulNb)
{
    GLI_tdstSpriteGenAnim stAnim;
    MAT_tdstTransformation stInverse;
    MTH_tdxReal xSizeX, xSizeY;
    MTH_tdxReal a3_xSum[3] = { 0.0f, 0.0f, 0.0f }, a3_xDiff[3] = { 0.0f, 0.0f, 0.0f };
    ACP_tdxBool bRecompute = 1;
    ubiU32 ulFrame, ulStride, i;
    J_ParticleSprite *p_stSprite;

    GLI_fn_vSpriteGenAnim(p_stMat, &stAnim);
    if (ulNb == 0)
        return;
    ulFrame = FX_fn_ulFloatToU32(GLI_C_xSpriteGenFrameScale * (GLI_C_xSpriteGenFramesPerTime * GLI_g_xCurrentTime))
              % stAnim.ulNbFrames;
    GLI_fn_vSpriteGenSizes(p_stMat, &xSizeX, &xSizeY);
    GLI_fn_vSpriteGenCamera(&stInverse);
    GLI_vStartDrawWorldSpriteList(p_stMat, xSizeX, xSizeY, GLI_g_p_stElementViewport, 1);
    ulStride = GLI_g_ulSpriteGenNbPasses;
    for (i = 0, p_stSprite = d_stSprites; i < ulNb; i += ulStride, p_stSprite += ulStride) {
        if (bRecompute) {
            bRecompute = 0;
            GLI_v_CalculateVectorsFor3DSpriteGen(&stInverse, p_stSprite, xSizeX, xSizeY);
            GLI_fn_vSpriteGenAxes(a3_xSum, a3_xDiff);
        }
        if (p_stSprite->ucState != J_C_ucSpriteRedundant) {
            GLI_fn_vAnimatedSpriteGenQuad(p_stSprite, &stAnim, ulFrame, a3_xSum, a3_xDiff);
            ulFrame++;
            if (ulFrame == stAnim.ulNbFrames)
                ulFrame = 0;
        }
        bRecompute = GLI_fn_bNextFaceStarts(d_stSprites, i, ulStride, bRecompute);
    }
    GLI_fn_vEndSpriteGenQuads();
}
