/*
 * toby_v12.c — module GLI, vague 12 (lot ago_fx) : dessin d'un segment de ruban Toby (DrawToby, appelée par
 * GLI_v_DisplayTobies, src/gli/gli_v7.c) dans le tampon 3D des sprites.
 *
 * Un segment A-B donne :
 *  - trois croix de 18 sommets (deux triangles par axe Z, Y, X : quadrilatère A±d, B±d), U = partie fractionnaire
 *    de s × |heure| (s = 1 ; 0,8 ; 1,5) et U + N à l'autre bout, N = 1 + longueur / 20 en entier ;
 *  - trois suites de quadrilatères le long du segment (pas 0,2 ; 0,3 ; 0,25), dans une fenêtre qui glisse avec
 *    l'heure : la première dans le plan perpendiculaire au segment, les deux autres face à la caméra et décalées
 *    sur un cercle (sin/cos d'un angle tiré de la position).
 * Le tout est dessiné aussitôt (liste de triangles).
 *
 * EN: toby_v12.c — GLI module, wave 12 (ago_fx batch): drawing of a Toby ribbon segment (DrawToby, called by
 * GLI_v_DisplayTobies, src/gli/gli_v7.c) in the 3D sprite buffer.
 *
 * A segment A-B gives:
 *  - three crosses of 18 vertices (two triangles per axis Z, Y, X: quadrilateral A±d, B±d), U = fractional part
 *    of s × |time| (s = 1; 0.8; 1.5) and U + N at the other end, N = 1 + length / 20 as integer;
 *  - three series of quadrilaterals along the segment (step 0.2; 0.3; 0.25), in a window that slides with
 *    time: the first in the plane perpendicular to the segment, the other two facing the camera and offset
 *    on a circle (sin/cos of an angle derived from the position).
 * The whole is drawn immediately (triangle list).
 */
#include "gli.h"
#include "gli_dx8.h"
/* ai_fn1.h (rubans Toby) redéclare GLI_DX8_fn_bLightReflectionTestCaps avec un autre type de retour (comme gli_v7.c)
 * EN: ai_fn1.h (Toby ribbons) redeclares GLI_DX8_fn_bLightReflectionTestCaps with another return type (like
 * gli_v7.c) */
#define GLI_DX8_fn_bLightReflectionTestCaps AI_FN1_GLI_DX8_fn_bLightReflectionTestCaps
#include "../ai_fn1/ai_fn1.h"
#undef GLI_DX8_fn_bLightReflectionTestCaps
#include "../platform/r3_port.h"

extern IDirect3DVertexBuffer8 *GLI_g_p_stVB3DVertexBuffer;
extern ubiU32 GLI_g_ulCurrentVB3D;
extern ubiS32 GLI_g_lFirstUndrawnVertexInVB3D;
extern ubiU32 GLI_g_bTextureTransformUsed;
extern IDirect3DDevice8 *GLI_DX8_g_p_stDevice;

#define GLI_C_ulTobyVB3DLimit 1000            /* (sommets + 4000) / 4 au-delà : tampon repris de zéro (dès 4 sommets)
                                               * EN: (vertices + 4000) / 4 beyond this: buffer restarted from zero
                                               * (from 4 vertices) */
#define GLI_C_ulTobyVB3DBias 4000
#define GLI_C_ulTobyFVF 0x142u                /* D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1 */
#define GLI_C_ulTobyPrimTriangleList 4u
#define GLI_C_ulTobyCrossColor 0x30101010u
#define GLI_C_ulTobyLoopAColor 0x20808080u
#define GLI_C_ulTobyLoopBCColor 0x80404040u
#define GLI_C_ulTobyNbCrossTriangles 18       /* trois croix de 6 triangles | EN: three crosses of 6 triangles */

/* Réels (code+0x29a988) | EN: Floats (code+0x29a988) */
#define GLI_C_xTobyLengthScale 0.0500000007f  /* N = 1 + 0,05 × longueur | EN: N = 1 + 0.05 × length */
#define GLI_C_xTobyCross1VA 0.75f
#define GLI_C_xTobyCross1D 1.0f
#define GLI_C_xTobyCross1VB 1.0f
#define GLI_C_xTobyCross2Scale 0.800000012f
#define GLI_C_xTobyCross2VA 0.5f
#define GLI_C_xTobyCross2D 0.699999988f
#define GLI_C_xTobyCross2VB 0.75f
#define GLI_C_xTobyCross3Scale 1.5f
#define GLI_C_xTobyCross3VA 0.25f
#define GLI_C_xTobyCross3D 0.800000012f
#define GLI_C_xTobyCross3VB 0.5f
#define GLI_C_xTobyLoopAScale 1.5f
#define GLI_C_xTobyLoopAStep 0.200000003f
#define GLI_C_xTobyLoopAWidth 0.600000024f
#define GLI_C_xTobyLoopBScale 0.5f
#define GLI_C_xTobyLoopBOffset 0.213332996f
#define GLI_C_xTobyLoopBStep 0.300000012f
#define GLI_C_xTobyLoopBCRadius 1.20000005f
#define GLI_C_xTobyLoopBSize 0.0700000003f
#define GLI_C_xTobyLoopCScale 0.300000012f
#define GLI_C_xTobyLoopCOffset 0.133330002f
#define GLI_C_xTobyLoopCStep 0.25f
#define GLI_C_xTobyLoopCSize 0.0500000007f
#define GLI_C_xTobyLoopCAngleScale 1.53999996f

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature.
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation. */
static ubiU32 GLI_fn_ulTobyFloatToU32(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* Partie « fractionnaire » de x par la conversion non signée : x - (float)ulx
 * EN: "Fractional" part of x through unsigned conversion: x - (float)ulx */
static MTH_tdxReal GLI_fn_xTobyFrac(MTH_tdxReal x)
{
    return x - (MTH_tdxReal)GLI_fn_ulTobyFloatToU32(x);
}

/* |heure| (relue à chaque usage, comme l'original) | EN: |time| (reread at each use, like the original) */
static MTH_tdxReal GLI_fn_xTobyAbsTime(void)
{
    return __builtin_fabsf(GLI_g_xCurrentTime);
}

/* Sommet d'une croix : couleur, (U, V), puis la position p_stP décalée de xOffset sur l'axe ulAxis (0 : X, 1 : Y,
 * 2 : Z) ; chaque coordonnée lue juste avant d'être écrite
 * EN: Vertex of a cross: color, (U, V), then position p_stP offset by xOffset on axis ulAxis (0: X, 1: Y,
 * 2: Z); each coordinate read just before being written */
static void GLI_fn_vTobyCrossVertex(GLI_tdstVertex3D *p_stV, MTH_tdxReal xU, MTH_tdxReal xV, const MTH4D_tdstVector *p_stP,
                                    ubiU32 ulAxis, MTH_tdxReal xOffset)
{
    p_stV->ulColor = GLI_C_ulTobyCrossColor;
    p_stV->fU = xU;
    p_stV->fV = xV;
    p_stV->fX = ulAxis == 0 ? p_stP->xX + xOffset : p_stP->xX;
    p_stV->fY = ulAxis == 1 ? p_stP->xY + xOffset : p_stP->xY;
    p_stV->fZ = ulAxis == 2 ? p_stP->xZ + xOffset : p_stP->xZ;
}

/* Croix de 18 sommets : pour les axes Z, Y puis X, triangles (A-d, A+d, B+d) et (A-d, B+d, B-d)
 * EN: Cross of 18 vertices: for axes Z, Y then X, triangles (A-d, A+d, B+d) and (A-d, B+d, B-d) */
static void GLI_fn_vTobyCross(GLI_tdstVertex3D *p_stV, AI_tdstTobySegment *p_stSeg, MTH_tdxReal xU0, MTH_tdxReal xU1,
                              MTH_tdxReal xVA, MTH_tdxReal xVB, MTH_tdxReal xD)
{
    ubiS32 lAxis;

    for (lAxis = 2; lAxis >= 0; lAxis--, p_stV += 6) {
        GLI_fn_vTobyCrossVertex(&p_stV[0], xU0, xVA, &p_stSeg->stA, (ubiU32)lAxis, -xD);
        GLI_fn_vTobyCrossVertex(&p_stV[1], xU0, xVB, &p_stSeg->stA, (ubiU32)lAxis, xD);
        GLI_fn_vTobyCrossVertex(&p_stV[2], xU1, xVB, &p_stSeg->stB, (ubiU32)lAxis, xD);
        GLI_fn_vTobyCrossVertex(&p_stV[3], xU0, xVA, &p_stSeg->stA, (ubiU32)lAxis, -xD);
        GLI_fn_vTobyCrossVertex(&p_stV[4], xU1, xVB, &p_stSeg->stB, (ubiU32)lAxis, xD);
        GLI_fn_vTobyCrossVertex(&p_stV[5], xU1, xVA, &p_stSeg->stB, (ubiU32)lAxis, -xD);
    }
}

/* Fenêtre d'une suite de quadrilatères : t = s × |heure| ramené dans [0, 1[ (+ xOffset si bAddOffset), puis dans
 * [0, pas[ ; la suite couvre [début, début + N] avec des positions multiples du pas jusqu'à N / pas
 * EN: Window of a series of quadrilaterals: t = s × |time| brought into [0, 1[ (+ xOffset if bAddOffset), then into
 * [0, step[; the series covers [start, start + N] with positions that are multiples of the step up to N / step */
typedef struct GLI_tdstTobyWindow {
    MTH_tdxReal xStart, xEnd, xLimit, xRange;
} GLI_tdstTobyWindow;

static void GLI_fn_vTobyWindow(GLI_tdstTobyWindow *p_stW, MTH_tdxReal xScale, ubiU32 bAddOffset, MTH_tdxReal xOffset,
                               MTH_tdxReal xStep, MTH_tdxReal xN)
{
    MTH_tdxReal xT = GLI_fn_xTobyFrac(xScale * GLI_fn_xTobyAbsTime());
    ubiU32 ulSteps;

    if (bAddOffset)
        xT = xT + xOffset;
    ulSteps = GLI_fn_ulTobyFloatToU32(xT / xStep);
    p_stW->xLimit = xN / xStep;
    p_stW->xStart = -R3_FMS(xStep, (MTH_tdxReal)ulSteps, xT);
    p_stW->xEnd = p_stW->xStart + xN;
    p_stW->xRange = p_stW->xEnd - p_stW->xStart;
}

/* Base d'une suite : direction B - A divisée par le CARRÉ de sa longueur (sic : sans doute voulu, la longueur ; le
 * ruban n'en dépend pas, seuls v1 et v2 s'en servent), v1 = d ^ Z, v2 = d ^ v1, tous deux mis à l'échelle xScale
 * EN: Basis of a series: direction B - A divided by the SQUARE of its length (sic: probably intended, the length;
 * the ribbon does not depend on it, only v1 and v2 use it), v1 = d ^ Z, v2 = d ^ v1, both scaled by xScale */
static void GLI_fn_vTobyBasis(AI_tdstTobySegment *p_stSeg, MTH_tdxReal xScale, MTH3D_tdstVector *p_stV1,
                              MTH3D_tdstVector *p_stV2)
{
    MTH_tdxReal xDX = p_stSeg->stB.xX - p_stSeg->stA.xX;
    MTH_tdxReal xDY = p_stSeg->stB.xY - p_stSeg->stA.xY;
    MTH_tdxReal xDZ = p_stSeg->stB.xZ - p_stSeg->stA.xZ;
    MTH_tdxReal xLen2 = xDY * xDY, xInv;
    MTH3D_tdstVector stV1;

    xLen2 = R3_FMA(xDX, xDX, xLen2);
    xLen2 = R3_FMA(xDZ, xDZ, xLen2);
    xInv = xLen2 > 0.0f ? 1.0f / xLen2 : 1.0f;
    xDY = xDY * xInv;
    xDZ = xDZ * xInv;
    xDX = xDX * xInv;
    stV1.xX = R3_FMS(xDY, 1.0f, xDZ * 0.0f);
    stV1.xY = -R3_FMS(xDX, 1.0f, xDZ * 0.0f);
    stV1.xZ = R3_FMS(xDX, 0.0f, xDY * 0.0f);
    p_stV2->xX = R3_FMS(xDY, stV1.xZ, xDZ * stV1.xY) * xScale;
    p_stV2->xY = R3_FMS(xDZ, stV1.xX, xDX * stV1.xZ) * xScale;
    p_stV2->xZ = R3_FMS(xDX, stV1.xY, xDY * stV1.xX) * xScale;
    p_stV1->xX = stV1.xX * xScale;
    p_stV1->xY = stV1.xY * xScale;
    p_stV1->xZ = stV1.xZ * xScale;
}

/* Point du segment au paramètre xT : (B - A) × t + A | EN: Point of the segment at parameter xT: (B - A) × t + A */
static void GLI_fn_vTobyLerp(AI_tdstTobySegment *p_stSeg, MTH_tdxReal xT, MTH3D_tdstVector *p_stM)
{
    p_stM->xX = (p_stSeg->stB.xX - p_stSeg->stA.xX) * xT + p_stSeg->stA.xX;
    p_stM->xY = (p_stSeg->stB.xY - p_stSeg->stA.xY) * xT + p_stSeg->stA.xY;
    p_stM->xZ = (p_stSeg->stB.xZ - p_stSeg->stA.xZ) * xT + p_stSeg->stA.xZ;
}

/* Quadrilatère de centre C : triangles (C-P, C+Q, C+P) et (C-P, C+P, C-Q) ; UV (U0,V0) (U0,V1) (U1,V1) … (U1,V0)
 * EN: Quadrilateral of center C: triangles (C-P, C+Q, C+P) and (C-P, C+P, C-Q); UV (U0,V0) (U0,V1) (U1,V1) … (U1,V0) */
static void GLI_fn_vTobyQuad(GLI_tdstVertex3D *p_stV, ubiU32 ulColor, const MTH3D_tdstVector *p_stC,
                             const MTH3D_tdstVector *p_stP, const MTH3D_tdstVector *p_stQ, MTH_tdxReal xU0,
                             MTH_tdxReal xU1, MTH_tdxReal xV0, MTH_tdxReal xV1)
{
    MTH3D_tdstVector a4_stCorner[4];          /* C-P, C+Q, C+P, C-Q */
    static const ubiU8 a6_ucCorner[6] = { 0, 1, 2, 0, 2, 3 };
    ubiU32 i;

    a4_stCorner[0].xX = p_stC->xX - p_stP->xX;
    a4_stCorner[0].xY = p_stC->xY - p_stP->xY;
    a4_stCorner[0].xZ = p_stC->xZ - p_stP->xZ;
    a4_stCorner[1].xX = p_stC->xX + p_stQ->xX;
    a4_stCorner[1].xY = p_stC->xY + p_stQ->xY;
    a4_stCorner[1].xZ = p_stC->xZ + p_stQ->xZ;
    a4_stCorner[2].xX = p_stC->xX + p_stP->xX;
    a4_stCorner[2].xY = p_stC->xY + p_stP->xY;
    a4_stCorner[2].xZ = p_stC->xZ + p_stP->xZ;
    a4_stCorner[3].xX = p_stC->xX - p_stQ->xX;
    a4_stCorner[3].xY = p_stC->xY - p_stQ->xY;
    a4_stCorner[3].xZ = p_stC->xZ - p_stQ->xZ;
    for (i = 0; i < 6; i++) {
        const MTH3D_tdstVector *p_stK = &a4_stCorner[a6_ucCorner[i]];

        p_stV[i].ulColor = ulColor;
        p_stV[i].fU = (i == 0 || i == 1 || i == 3) ? xU0 : xU1;
        p_stV[i].fV = (i == 0 || i == 3 || i == 5) ? xV0 : xV1;
        p_stV[i].fX = p_stK->xX;
        p_stV[i].fY = p_stK->xY;
        p_stV[i].fZ = p_stK->xZ;
    }
}

/* Demi-diagonales face à la caméra : P = (X + Y) × s, Q = (X - Y) × s
 * EN: Camera-facing half-diagonals: P = (X + Y) × s, Q = (X - Y) × s */
static void GLI_fn_vTobyFacing(MTH_tdxReal xSize, MTH3D_tdstVector *p_stP, MTH3D_tdstVector *p_stQ)
{
    MTH_tdxReal xXx = GLI_g_stAGOCameraAxisX.xX * xSize, xYx = GLI_g_stAGOCameraAxisY.xX * xSize;
    MTH_tdxReal xXy = GLI_g_stAGOCameraAxisX.xY * xSize, xYy = GLI_g_stAGOCameraAxisY.xY * xSize;
    MTH_tdxReal xXz = GLI_g_stAGOCameraAxisX.xZ * xSize, xYz = GLI_g_stAGOCameraAxisY.xZ * xSize;

    p_stP->xX = xXx + xYx;
    p_stP->xY = xXy + xYy;
    p_stP->xZ = xXz + xYz;
    p_stQ->xX = xXx - xYx;
    p_stQ->xY = xXy - xYy;
    p_stQ->xZ = xXz - xYz;
}

/* 0xec5c0 : segment de ruban Toby écrit dans le tampon 3D puis dessiné (rien si le verrouillage échoue)
 * EN: Toby ribbon segment written to the 3D buffer then drawn (nothing if the lock fails) */
void DrawToby(AI_tdstTobySegment *p_stSegment)
{
    GLI_tdstVertex3D *p_stV;
    GLI_tdstTobyWindow stW;
    MTH3D_tdstVector stV1, stV2, stP, stQ, stM, stC;
    MTH_tdxReal xLen2, xN, xAbsTime, xU0, xX;
    ubiU32 ulNbTriangles;

    /* N : nombre entier 1 + longueur / 20 | EN: N: integer 1 + length / 20 */
    {
        MTH_tdxReal xDY = p_stSegment->stA.xY - p_stSegment->stB.xY;
        MTH_tdxReal xDX = p_stSegment->stA.xX - p_stSegment->stB.xX;
        MTH_tdxReal xDZ = p_stSegment->stA.xZ - p_stSegment->stB.xZ;

        xLen2 = xDY * xDY;
        xLen2 = R3_FMA(xDX, xDX, xLen2);
        xLen2 = R3_FMA(xDZ, xDZ, xLen2);
        if (xLen2 > 0.0f)
            xLen2 = GLI_C_xTobyLengthScale * (MTH_tdxReal)sqrt(xLen2);
        xN = (MTH_tdxReal)GLI_fn_ulTobyFloatToU32(1.0f + xLen2);
    }
    xAbsTime = GLI_fn_xTobyAbsTime();
    xU0 = GLI_fn_xTobyFrac(xAbsTime);

    /* verrouillage du tampon 3D : à la suite, ou repris de zéro dans l'autre tampon
     * EN: lock of the 3D buffer: appending, or restarted from zero in the other buffer */
    if (((ubiU32)GLI_g_lNbVerticesInVB3D + GLI_C_ulTobyVB3DBias) >> 2 <= GLI_C_ulTobyVB3DLimit) {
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
    p_stV = &GLI_g_d_stVB3D[GLI_g_lNbVerticesInVB3D];

    /* trois croix | EN: three crosses */
    GLI_fn_vTobyCross(p_stV, p_stSegment, xU0, xU0 + xN, GLI_C_xTobyCross1VA, GLI_C_xTobyCross1VB, GLI_C_xTobyCross1D);
    xU0 = GLI_fn_xTobyFrac(GLI_C_xTobyCross2Scale * GLI_fn_xTobyAbsTime());
    GLI_fn_vTobyCross(p_stV + 18, p_stSegment, xU0, xU0 + xN, GLI_C_xTobyCross2VA, GLI_C_xTobyCross2VB,
                      GLI_C_xTobyCross2D);
    xU0 = GLI_fn_xTobyFrac(GLI_C_xTobyCross3Scale * GLI_fn_xTobyAbsTime());
    GLI_fn_vTobyCross(p_stV + 36, p_stSegment, xU0, xU0 + xN, GLI_C_xTobyCross3VA, GLI_C_xTobyCross3VB,
                      GLI_C_xTobyCross3D);
    p_stV += 54;
    ulNbTriangles = GLI_C_ulTobyNbCrossTriangles;

    /* suite A : quadrilatères perpendiculaires au segment
     * EN: series A: quadrilaterals perpendicular to the segment */
    GLI_fn_vTobyWindow(&stW, GLI_C_xTobyLoopAScale, 0, 0.0f, GLI_C_xTobyLoopAStep, xN);
    GLI_fn_vTobyBasis(p_stSegment, GLI_C_xTobyLoopAWidth, &stV1, &stV2);
    stP.xX = stV1.xX + stV2.xX;
    stP.xY = stV1.xY + stV2.xY;
    stP.xZ = stV1.xZ + stV2.xZ;
    stQ.xX = stV1.xX - stV2.xX;
    stQ.xY = stV1.xY - stV2.xY;
    stQ.xZ = stV1.xZ - stV2.xZ;
    for (xX = 0.0f; !(xX > stW.xLimit); xX = xX + GLI_C_xTobyLoopAStep) {
        if (xX < stW.xStart || xX > stW.xEnd)
            continue;
        GLI_fn_vTobyLerp(p_stSegment, (xX - stW.xStart) / stW.xRange, &stM);
        ulNbTriangles += 2;
        GLI_fn_vTobyQuad(p_stV, GLI_C_ulTobyLoopAColor, &stM, &stP, &stQ, 0.0f, 0.25f, 0.0f, 0.25f);
        p_stV += 6;
    }

    /* suite B : face à la caméra, centre tournant (cos, sin de Mz + (Mx + My))
     * EN: series B: facing the camera, rotating center (cos, sin of Mz + (Mx + My)) */
    GLI_fn_vTobyWindow(&stW, GLI_C_xTobyLoopBScale, 1, GLI_C_xTobyLoopBOffset, GLI_C_xTobyLoopBStep, xN);
    GLI_fn_vTobyBasis(p_stSegment, GLI_C_xTobyLoopBCRadius, &stV1, &stV2);
    GLI_fn_vTobyFacing(GLI_C_xTobyLoopBSize, &stP, &stQ);
    for (xX = 0.0f; !(xX > stW.xLimit); xX = xX + GLI_C_xTobyLoopBStep) {
        MTH_tdxReal xAngle, xCos, xSin;

        if (xX < stW.xStart || xX > stW.xEnd)
            continue;
        GLI_fn_vTobyLerp(p_stSegment, (xX - stW.xStart) / stW.xRange, &stM);
        xAngle = stM.xZ + (stM.xX + stM.xY);
        xCos = (MTH_tdxReal)cos(xAngle);
        xSin = (MTH_tdxReal)sin(xAngle);
        ulNbTriangles += 2;
        stC.xX = (stM.xX + stV1.xX * xCos) + stV2.xX * xSin;
        stC.xY = (stM.xY + stV1.xY * xCos) + stV2.xY * xSin;
        stC.xZ = (stM.xZ + stV1.xZ * xCos) + stV2.xZ * xSin;
        GLI_fn_vTobyQuad(p_stV, GLI_C_ulTobyLoopBCColor, &stC, &stP, &stQ, 0.5f, 0.75f, 0.0f, 0.25f);
        p_stV += 6;
    }

    /* suite C : face à la caméra, centre tournant (sin, cos de 1,54 × (Mz + (Mx + My)))
     * EN: series C: facing the camera, rotating center (sin, cos of 1.54 × (Mz + (Mx + My))) */
    GLI_fn_vTobyWindow(&stW, GLI_C_xTobyLoopCScale, 1, GLI_C_xTobyLoopCOffset, GLI_C_xTobyLoopCStep, xN);
    GLI_fn_vTobyBasis(p_stSegment, GLI_C_xTobyLoopBCRadius, &stV1, &stV2);
    GLI_fn_vTobyFacing(GLI_C_xTobyLoopCSize, &stP, &stQ);
    for (xX = 0.0f; !(xX > stW.xLimit); xX = xX + GLI_C_xTobyLoopCStep) {
        MTH_tdxReal xAngle, xCos, xSin;

        if (xX < stW.xStart || xX > stW.xEnd)
            continue;
        GLI_fn_vTobyLerp(p_stSegment, (xX - stW.xStart) / stW.xRange, &stM);
        xAngle = GLI_C_xTobyLoopCAngleScale * (stM.xZ + (stM.xX + stM.xY));
        xSin = (MTH_tdxReal)sin(xAngle);
        xCos = (MTH_tdxReal)cos(xAngle);
        ulNbTriangles += 2;
        stC.xX = (stM.xX + stV1.xX * xSin) + stV2.xX * xCos;
        stC.xY = (stM.xY + stV1.xY * xSin) + stV2.xY * xCos;
        stC.xZ = (stM.xZ + stV1.xZ * xSin) + stV2.xZ * xCos;
        GLI_fn_vTobyQuad(p_stV, GLI_C_ulTobyLoopBCColor, &stC, &stP, &stQ, 0.25f, 0.5f, 0.0f, 0.25f);
        p_stV += 6;
    }

    /* dessin | EN: drawing */
    IDirect3DVertexBuffer8_Unlock(GLI_g_p_stVB3DVertexBuffer);
    if (GLI_g_bTextureTransformUsed != 0) {
        if (GLI_DX8_g_stTextureStages.a_stStages[0].xTextureTransformFlags != 0.0f) {
            IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 0, D3DTSS_TEXTURETRANSFORMFLAGS, 0);
            GLI_DX8_g_stTextureStages.a_stStages[0].xTextureTransformFlags = 0.0f;
        }
        GLI_g_bTextureTransformUsed = 0;
    }
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, GLI_g_p_stVB3DVertexBuffer, sizeof(GLI_tdstVertex3D));
    IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, GLI_C_ulTobyFVF);
    IDirect3DDevice8_DrawPrimitive(GLI_DX8_g_p_stDevice, GLI_C_ulTobyPrimTriangleList, GLI_g_lNbVerticesInVB3D,
                                   ulNbTriangles);
    {
        ubiS32 lNb = GLI_g_lNbVerticesInVB3D, lFirst = GLI_g_lFirstUndrawnVertexInVB3D;

        GLI_g_lNbVerticesInVB3D = lNb + (ubiS32)(ulNbTriangles * 3);
        GLI_g_lFirstUndrawnVertexInVB3D = lFirst + (ubiS32)(ulNbTriangles * 3);
    }
}
