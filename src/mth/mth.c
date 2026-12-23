/*
 * mth.c — module MTH : fonctions non inlinées du binaire Mac 1.0.2.
 *
 * Chaque fonction reprend l'ordre des lectures et des écritures du code d'origine (les cas de recouvrement
 * entre source et destination donnent donc le même résultat), et les fusions fmadds de CodeWarrior.
 * Décalage dans la section de code du fragment Mac indiqué pour chaque fonction ; vérifié par
 * tools/difftest.py (comparaison au bit près avec l'original sous Unicorn).
 *
 * EN: mth.c — MTH module: non-inlined functions of the Mac 1.0.2 binary.
 *
 * Each function follows the order of reads and writes of the original code (cases of overlap between
 * source and destination therefore give the same result), and CodeWarrior's fmadds fusions.
 * Offset in the code section of the Mac fragment given for each function; verified by
 * tools/difftest.py (bit-exact comparison with the original under Unicorn).
 */
#include "mth.h"
#include "../platform/r3_port.h"

/* Constantes lues par le TOC (code+0x2957a8 : 0.0, 1.0, … ; code+0x29b348 : 1.0, 0.0, … ;
 * code+0x29cc70 : 1.0, …).
 * EN: Constants read through the TOC (code+0x2957a8: 0.0, 1.0, …; code+0x29b348: 1.0, 0.0, …;
 * code+0x29cc70: 1.0, …). */
#define MTH_C_ZERO 0.0f
#define MTH_C_ONE 1.0f

/* 0x82e50 */
ACP_tdxBool MTH_M_bEqualZeroOpt(MTH_tdxReal x)
{
    return (R3_FloatBits(x) & 0x7FFFFFFFu) == 0;
}

/* 0x83a70 */
MTH_tdxReal MTH_M_xSqrOpt(MTH_tdxReal x)
{
    return x * x;
}

/* 0x85cc0 0x4ee0 */
MTH_tdxReal MTH_M_xAbs(MTH_tdxReal x)
{
    return R3_BitsFloat(R3_FloatBits(x) & 0x7FFFFFFFu);
}

/* 0x85d00 : y*y, puis + x*x, puis + z*z (deux fmadds) | EN: y*y, then + x*x, then + z*z (two fmadds) */
MTH_tdxReal MTH3D_M_xDotProductVectorORG(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB)
{
    MTH_tdxReal xDot = p_stA->xY * p_stB->xY;
    xDot = R3_FMA(p_stA->xX, p_stB->xX, xDot);
    return R3_FMA(p_stA->xZ, p_stB->xZ, xDot);
}

/* 0x4e00 : trois premières colonnes seulement ; W de ces colonnes mis à 1. La colonne 3 n'est pas touchée.
 * EN: first three columns only; W of these columns set to 1. Column 3 is not touched. */
void MTH4D_fn_vMulScalarMatrix(MTH4D_tdstMatrix *p_stDst, MTH_tdxReal xScalar, MTH4D_tdstMatrix *p_stSrc)
{
    p_stDst->stCol_0.xX = xScalar * p_stSrc->stCol_0.xX;
    p_stDst->stCol_0.xY = xScalar * p_stSrc->stCol_0.xY;
    p_stDst->stCol_0.xZ = xScalar * p_stSrc->stCol_0.xZ;
    p_stDst->stCol_0.xW = MTH_C_ONE;
    p_stDst->stCol_1.xX = xScalar * p_stSrc->stCol_1.xX;
    p_stDst->stCol_1.xY = xScalar * p_stSrc->stCol_1.xY;
    p_stDst->stCol_1.xZ = xScalar * p_stSrc->stCol_1.xZ;
    p_stDst->stCol_1.xW = MTH_C_ONE;
    p_stDst->stCol_2.xX = xScalar * p_stSrc->stCol_2.xX;
    p_stDst->stCol_2.xY = xScalar * p_stSrc->stCol_2.xY;
    p_stDst->stCol_2.xZ = xScalar * p_stSrc->stCol_2.xZ;
    p_stDst->stCol_2.xW = MTH_C_ONE;
}

/* 0x6c00 0x143cc0 : quatre BlockMoveData de 16 octets, colonne par colonne
 * EN: four 16-byte BlockMoveData, column by column */
void MTH4D_fn_vCopyMatrix(MTH4D_tdstMatrix *p_stDst, const MTH4D_tdstMatrix *p_stSrc)
{
    R3_MemMove(&p_stDst->stCol_0, &p_stSrc->stCol_0, sizeof(MTH4D_tdstVector));
    R3_MemMove(&p_stDst->stCol_1, &p_stSrc->stCol_1, sizeof(MTH4D_tdstVector));
    R3_MemMove(&p_stDst->stCol_2, &p_stSrc->stCol_2, sizeof(MTH4D_tdstVector));
    R3_MemMove(&p_stDst->stCol_3, &p_stSrc->stCol_3, sizeof(MTH4D_tdstVector));
}

/* Élément (ligne i) de A * colonne de B : A.c1[i]*b.y, puis + A.c0[i]*b.x, puis + A.c2[i]*b.z
 * EN: Element (row i) of A * column of B: A.c1[i]*b.y, then + A.c0[i]*b.x, then + A.c2[i]*b.z */
#define MTH4D_M_ROW(A, i, B) \
    R3_FMA((&(A)->stCol_2.xX)[i], (B)->xZ, R3_FMA((&(A)->stCol_0.xX)[i], (B)->xX, (&(A)->stCol_1.xX)[i] * (B)->xY))

/* 0x6ce0 0x143da0 : produit de matrices affines (partie 3×3 multipliée, translation de A ajoutée). Pas de tampon :
 * chaque élément est relu après l'écriture du précédent, comme dans l'original.
 * EN: product of affine matrices (3×3 part multiplied, translation of A added). No buffer: each element is
 * reread after the previous one is written, as in the original. */
void MTH4D_fn_vSpecializedMulMatrixMatrixWithoutBuffer(MTH4D_tdstMatrix *p_stDst, MTH4D_tdstMatrix *p_stA,
                                                       MTH4D_tdstMatrix *p_stB)
{
    MTH_tdxReal xY, xZ;

    p_stDst->stCol_0.xX = MTH4D_M_ROW(p_stA, 0, &p_stB->stCol_0);
    p_stDst->stCol_0.xY = MTH4D_M_ROW(p_stA, 1, &p_stB->stCol_0);
    p_stDst->stCol_0.xZ = MTH4D_M_ROW(p_stA, 2, &p_stB->stCol_0);
    p_stDst->stCol_0.xW = MTH_C_ZERO;
    p_stDst->stCol_1.xX = MTH4D_M_ROW(p_stA, 0, &p_stB->stCol_1);
    p_stDst->stCol_1.xY = MTH4D_M_ROW(p_stA, 1, &p_stB->stCol_1);
    p_stDst->stCol_1.xZ = MTH4D_M_ROW(p_stA, 2, &p_stB->stCol_1);
    p_stDst->stCol_1.xW = MTH_C_ZERO;
    p_stDst->stCol_2.xX = MTH4D_M_ROW(p_stA, 0, &p_stB->stCol_2);
    p_stDst->stCol_2.xY = MTH4D_M_ROW(p_stA, 1, &p_stB->stCol_2);
    p_stDst->stCol_2.xZ = MTH4D_M_ROW(p_stA, 2, &p_stB->stCol_2);
    p_stDst->stCol_2.xW = MTH_C_ZERO;
    p_stDst->stCol_3.xX = MTH4D_M_ROW(p_stA, 0, &p_stB->stCol_3);
    xY = MTH4D_M_ROW(p_stA, 1, &p_stB->stCol_3);
    p_stDst->stCol_3.xY = xY;
    xZ = MTH4D_M_ROW(p_stA, 2, &p_stB->stCol_3);
    p_stDst->stCol_3.xZ = xZ;
    p_stDst->stCol_3.xX = p_stDst->stCol_3.xX + p_stA->stCol_3.xX;
    p_stDst->stCol_3.xY = xY + p_stA->stCol_3.xY;
    p_stDst->stCol_3.xZ = xZ + p_stA->stCol_3.xZ;
    p_stDst->stCol_3.xW = MTH_C_ONE;
}

/* 0x8460 : si la destination est le vecteur source, celui-ci est d'abord copié (BlockMoveData de 16 octets).
 * EN: if the destination is the source vector, the latter is copied first (16-byte BlockMoveData). */
void MTH4D_fn_vMulMatrixVector(MTH4D_tdstVector *p_stDst, MTH4D_tdstMatrix *p_stM, MTH4D_tdstVector *p_stV)
{
    MTH4D_tdstVector stCopy;

    if (p_stV == p_stDst) {
        R3_MemMove(&stCopy, p_stV, sizeof(stCopy));
        p_stV = &stCopy;
    }
    p_stDst->xX = MTH4D_M_ROW(p_stM, 0, p_stV);
    p_stDst->xY = MTH4D_M_ROW(p_stM, 1, p_stV);
    p_stDst->xZ = MTH4D_M_ROW(p_stM, 2, p_stV);
    p_stDst->xW = MTH_C_ONE;
}

/* 0x8630 : changement de signe par le bit de signe (pas de fneg) ; W mis à 1
 * EN: sign change through the sign bit (no fneg); W set to 1 */
void MTH4D_fn_vNegVector(MTH4D_tdstVector *p_stDst, MTH4D_tdstVector *p_stSrc)
{
    p_stDst->xX = R3_BitsFloat(R3_FloatBits(p_stSrc->xX) + 0x80000000u);
    p_stDst->xY = R3_BitsFloat(R3_FloatBits(p_stSrc->xY) + 0x80000000u);
    p_stDst->xZ = R3_BitsFloat(R3_FloatBits(p_stSrc->xZ) + 0x80000000u);
    p_stDst->xW = MTH_C_ONE;
}

/* 0x114a10 : tout est lu avant la première écriture (destination et source peuvent se recouvrir).
 * EN: everything is read before the first write (destination and source may overlap). */
void MTH4D_fn_vMul4DMatrix3DVertexWithoutBuffer(MTH3D_tdstVector *p_stDst, MTH4D_tdstMatrix *p_stM,
                                                MTH3D_tdstVector *p_stV)
{
    MTH_tdxReal xX = p_stV->xX, xY = p_stV->xY, xZ = p_stV->xZ;
    MTH_tdxReal xRX = R3_FMA(p_stM->stCol_2.xX, xZ, R3_FMA(p_stM->stCol_0.xX, xX, p_stM->stCol_1.xX * xY));
    MTH_tdxReal xRY = R3_FMA(p_stM->stCol_2.xY, xZ, R3_FMA(p_stM->stCol_0.xY, xX, p_stM->stCol_1.xY * xY));
    MTH_tdxReal xRZ = R3_FMA(p_stM->stCol_2.xZ, xZ, R3_FMA(p_stM->stCol_0.xZ, xX, p_stM->stCol_1.xZ * xY));

    xRX = p_stM->stCol_3.xX + xRX;
    xRY = p_stM->stCol_3.xY + xRY;
    xRZ = p_stM->stCol_3.xZ + xRZ;
    p_stDst->xX = xRX;
    p_stDst->xY = xRY;
    p_stDst->xZ = xRZ;
}

/* 0x19b240 : copie des trois composantes (en entiers), W mis à 1
 * EN: copy of the three components (as integers), W set to 1 */
void MTH4D_fn_vCopy3DTo4DVector(MTH4D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc)
{
    const ubiU32 *a_uSrc = (const ubiU32 *)p_stSrc;
    ubiU32 *a_uDst = (ubiU32 *)p_stDst;

    a_uDst[0] = a_uSrc[0];
    a_uDst[1] = a_uSrc[1];
    a_uDst[2] = a_uSrc[2];
    p_stDst->xW = MTH_C_ONE;
}

/* 0x14b3d0 : projette p_stVector sur le plan de normale p_stNormal, le long de p_stDirection :
 * dst = vector - (vector·normal / direction·normal) * direction. Rien n'est écrit si direction·normal = ±0.
 * Si direction == normal (même adresse), le dénominateur vaut 1.
 * EN: projects p_stVector onto the plane with normal p_stNormal, along p_stDirection:
 * dst = vector - (vector·normal / direction·normal) * direction. Nothing is written if direction·normal =
 * ±0. If direction == normal (same address), the denominator is 1. */
void MTH_fn_vVectorPlaneProjection(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stVector,
                                   MTH3D_tdstVector *p_stNormal, MTH3D_tdstVector *p_stDirection)
{
    MTH_tdxReal xDenom, xNum, xK;
    MTH3D_tdstVector stDir;
    const ubiU32 *a_uSrc;
    ubiU32 *a_uDst;

    if (p_stDirection == p_stNormal)
        xDenom = 1.0f;
    else
        xDenom = MTH3D_M_xDotProductVectorORG(p_stDirection, p_stNormal);
    if ((R3_FloatBits(xDenom) & 0x7FFFFFFFu) == 0)
        return;

    stDir = *p_stDirection;
    xNum = MTH3D_M_xDotProductVectorORG(p_stVector, p_stNormal);
    xK = R3_BitsFloat(R3_FloatBits(xNum) + 0x80000000u) / xDenom;
    stDir.xX = xK * stDir.xX;
    stDir.xY = xK * stDir.xY;
    stDir.xZ = xK * stDir.xZ;

    if (p_stDst != p_stVector) {
        a_uSrc = (const ubiU32 *)p_stVector;
        a_uDst = (ubiU32 *)p_stDst;
        a_uDst[0] = a_uSrc[0];
        a_uDst[1] = a_uSrc[1];
        a_uDst[2] = a_uSrc[2];
    }
    p_stDst->xX = p_stDst->xX + stDir.xX;
    p_stDst->xY = p_stDst->xY + stDir.xY;
    p_stDst->xZ = p_stDst->xZ + stDir.xZ;
}

/* ---- Rotations (vague 4) ---- | EN: ---- Rotations (wave 4) ---- */

#define MTH_C_xPi 3.1415927410125732f
#define MTH_C_xMinusOne (-1.0f)
#define MTH_C_xRotationEpsilon 9.999999747378752e-06f

/* 0x14ae60 : *p_stDst := rotation de *p_stSrc (formule de Rodrigues : cos·v + (1 - cos)(a·v)a + sin·(a ∧ v)) ;
 * renvoie p_stDst. La source et la destination peuvent être le même vecteur.
 * EN: *p_stDst := rotation of *p_stSrc (Rodrigues' formula: cos·v + (1 - cos)(a·v)a + sin·(a ∧ v));
 * returns p_stDst. Source and destination may be the same vector. */
MTH3D_tdstVector *MTH_p_stRotationMulVector(MTH_stRotation *p_stRot, MTH3D_tdstVector *p_stSrc,
                                            MTH3D_tdstVector *p_stDst)
{
    MTH3D_tdstVector *p_stAxis = &p_stRot->stAxis;
    MTH3D_tdstVector stCross, stProj;
    MTH_tdxReal xAngle = p_stRot->xAngle;
    MTH_tdxReal xCos = (MTH_tdxReal)cos((double)xAngle);
    MTH_tdxReal xSin = (MTH_tdxReal)sin((double)xAngle);
    MTH_tdxReal xOneMinusCos, xK, xX, xY, xZ;

    /* sin · (axe ∧ v) | EN: sin · (axis ∧ v) */
    stCross.xX = R3_FMS(p_stAxis->xY, p_stSrc->xZ, p_stAxis->xZ * p_stSrc->xY);
    stCross.xY = R3_FMS(p_stAxis->xZ, p_stSrc->xX, p_stAxis->xX * p_stSrc->xZ);
    stCross.xZ = R3_FMS(p_stAxis->xX, p_stSrc->xY, p_stAxis->xY * p_stSrc->xX);
    stCross.xY = xSin * stCross.xY;
    stCross.xX = stCross.xX * xSin;
    stCross.xZ = xSin * stCross.xZ;
    /* (1 - cos)(axe · v) axe | EN: (1 - cos)(axis · v) axis */
    xOneMinusCos = MTH_C_ONE - xCos;
    xK = xOneMinusCos * R3_FMA(p_stAxis->xZ, p_stSrc->xZ,
                               R3_FMA(p_stAxis->xX, p_stSrc->xX, p_stAxis->xY * p_stSrc->xY));
    R3_CopyWord(&stProj.xX, &p_stAxis->xX);
    R3_CopyWord(&stProj.xY, &p_stAxis->xY);
    R3_CopyWord(&stProj.xZ, &p_stAxis->xZ);
    stProj.xX = stProj.xX * xK;
    stProj.xY = xK * stProj.xY;
    stProj.xZ = xK * stProj.xZ;
    if (p_stSrc != p_stDst) {
        R3_CopyWord(&p_stDst->xX, &p_stSrc->xX);
        R3_CopyWord(&p_stDst->xY, &p_stSrc->xY);
        R3_CopyWord(&p_stDst->xZ, &p_stSrc->xZ);
    }
    xX = xCos * p_stDst->xX + stProj.xX;
    xY = xCos * p_stDst->xY + stProj.xY;
    xZ = xCos * p_stDst->xZ + stProj.xZ;
    p_stDst->xX = xX;
    p_stDst->xY = xY;
    p_stDst->xZ = xZ;
    p_stDst->xX = xX + stCross.xX;
    p_stDst->xY = xY + stCross.xY;
    p_stDst->xZ = xZ + stCross.xZ;
    return p_stDst;
}

/* 0x14b100 : rotation qui amène la direction (normée) de *p_stA sur celle de *p_stB : axe A ∧ B normé, angle
 * acos(A · B). Vecteurs colinéaires : rotation nulle s'ils sont égaux, sinon angle π (axe laissé quasi nul) ;
 * produit scalaire hors de ]-1, 1[ : π ou rotation nulle. Renvoie p_stRot.
 * EN: rotation that brings the (normalized) direction of *p_stA onto that of *p_stB: axis A ∧ B normalized,
 * angle acos(A · B). Collinear vectors: null rotation if they are equal, otherwise angle π (axis left
 * nearly null); dot product outside ]-1, 1[: π or null rotation. Returns p_stRot. */
MTH_stRotation *MTH_p_stRotationComputeRotationWith2Vectors(MTH_stRotation *p_stRot, MTH3D_tdstVector *p_stA,
                                                            MTH3D_tdstVector *p_stB)
{
    MTH3D_tdstVector *p_stAxis = &p_stRot->stAxis;
    MTH_tdxReal xCX, xCY, xCZ, xInv, xDot;

    xCX = R3_FMS(p_stA->xY, p_stB->xZ, p_stA->xZ * p_stB->xY);
    xCZ = R3_FMS(p_stA->xX, p_stB->xY, p_stA->xY * p_stB->xX);
    xCY = R3_FMS(p_stA->xZ, p_stB->xX, p_stA->xX * p_stB->xZ);
    p_stAxis->xX = xCX;
    p_stAxis->xY = xCY;
    p_stAxis->xZ = xCZ;
    if (__builtin_fabsf(xCX) < MTH_C_xRotationEpsilon && __builtin_fabsf(p_stAxis->xY) < MTH_C_xRotationEpsilon
        && __builtin_fabsf(p_stAxis->xZ) < MTH_C_xRotationEpsilon) {
        if (__builtin_fabsf(p_stA->xX - p_stB->xX) < MTH_C_xRotationEpsilon
            && __builtin_fabsf(p_stA->xY - p_stB->xY) < MTH_C_xRotationEpsilon
            && __builtin_fabsf(p_stA->xZ - p_stB->xZ) < MTH_C_xRotationEpsilon) {
            p_stRot->xAngle = MTH_C_ZERO;
            p_stAxis->xX = MTH_C_ZERO;
            p_stAxis->xY = MTH_C_ZERO;
            p_stAxis->xZ = MTH_C_ZERO;
        } else {
            p_stRot->xAngle = MTH_C_xPi;
        }
        return p_stRot;
    }
    xInv = MTH_C_ONE / (MTH_tdxReal)sqrt((double)(p_stAxis->xZ * p_stAxis->xZ
                                                  + (p_stAxis->xX * p_stAxis->xX + p_stAxis->xY * p_stAxis->xY)));
    xCX = xInv * p_stAxis->xX;
    xCY = xInv * p_stAxis->xY;
    xCZ = xInv * p_stAxis->xZ;
    p_stAxis->xX = xCX;
    p_stAxis->xY = xCY;
    p_stAxis->xZ = xCZ;
    xDot = R3_FMA(p_stA->xZ, p_stB->xZ, R3_FMA(p_stA->xX, p_stB->xX, p_stA->xY * p_stB->xY));
    if (!(xDot > MTH_C_xMinusOne)) {
        p_stRot->xAngle = MTH_C_xPi;
    } else if (!(xDot < MTH_C_ONE)) {
        p_stRot->xAngle = MTH_C_ZERO;
        p_stAxis->xX = MTH_C_ZERO;
        p_stAxis->xY = MTH_C_ZERO;
        p_stAxis->xZ = MTH_C_ZERO;
    } else {
        p_stRot->xAngle = (MTH_tdxReal)acos((double)xDot);
    }
    return p_stRot;
}

/* ---- vague 6 : tables des racines et inverses rapides ----
 * EN: ---- wave 6: tables for fast roots and inverses ---- */

#define MTH_C_lTableSize 1024
#define MTH_C_ulMantissaMask 0x007FFFFFu
#define MTH_C_ulOneMantissaExponent 0x00800000u /* +1 à l'exposant (ou mantisse « 1.0 » de la case 0)
                                                 * EN: +1 to the exponent (or "1.0" mantissa of slot 0) */
#define MTH_C_dTwo 2.0
#define MTH_C_dMagicExponent 51.0
#define MTH_C_dMagicFactor 3.0
#define MTH_C_xStep 0.0009765625f /* 1/1024 */

extern ubiU32 MTH_g_a_ulInvSqrtTable[2 * MTH_C_lTableSize];
extern ubiU32 MTH_g_a_ulInvTable[MTH_C_lTableSize];
extern ubiU32 MTH_g_a_ulSqrtTable[2 * MTH_C_lTableSize];
extern double MTH_g_dFloatToIntMagic;
extern ubiU8 MTH_g_bTablesInitialized;

/* Mantisse d'un réel simple précision | EN: Mantissa of a single-precision float */
static ubiU32 MTH_fn_ulMantissa(double dValue)
{
    return R3_FloatBits((MTH_tdxReal)dValue) & MTH_C_ulMantissaMask;
}

/* 1 + i/1024, en double (le pas est calculé en simple précision)
 * EN: 1 + i/1024, as double (the step is computed in single precision) */
static double MTH_fn_dTableAbscissa(ubiS32 i)
{
    return 1.0 + (double)((MTH_tdxReal)i * MTH_C_xStep);
}

/* 0x15fd90 : constante 3 × 2^51, puis (une seule fois) tables des mantisses de sqrt, 1/x et 1/sqrt pour
 * x = 1 + i/1024
 * EN: constant 3 × 2^51, then (only once) mantissa tables of sqrt, 1/x and 1/sqrt for x = 1 + i/1024 */
void MTH_fn_vInit(void)
{
    ubiS32 i;
    double dX, dSqrt;

    MTH_g_dFloatToIntMagic = MTH_C_dMagicFactor * pow(MTH_C_dTwo, MTH_C_dMagicExponent);
    if (MTH_g_bTablesInitialized)
        return;
    for (i = 0; i < MTH_C_lTableSize; i++) {
        dX = MTH_fn_dTableAbscissa(i);
        MTH_g_a_ulSqrtTable[MTH_C_lTableSize + i] = MTH_fn_ulMantissa(sqrt(dX));
        dSqrt = sqrt(dX);
        MTH_g_a_ulSqrtTable[i] = MTH_fn_ulMantissa(sqrt(MTH_C_dTwo) * dSqrt);
    }
    for (i = 0; i < MTH_C_lTableSize; i++)
        MTH_g_a_ulInvTable[i] = R3_FloatBits(1.0f / R3_FMA((MTH_tdxReal)i, MTH_C_xStep, 1.0f)) & MTH_C_ulMantissaMask;
    MTH_g_a_ulInvTable[0] = MTH_C_ulOneMantissaExponent;
    for (i = 0; i < MTH_C_lTableSize; i++) {
        dX = MTH_fn_dTableAbscissa(i);
        MTH_g_a_ulInvSqrtTable[MTH_C_lTableSize + i] = MTH_fn_ulMantissa(MTH_C_dTwo / sqrt(dX));
        dSqrt = sqrt(dX);
        MTH_g_a_ulInvSqrtTable[i] = MTH_fn_ulMantissa(sqrt(MTH_C_dTwo) / dSqrt) + MTH_C_ulOneMantissaExponent;
    }
    MTH_g_a_ulInvSqrtTable[MTH_C_lTableSize] = MTH_C_ulOneMantissaExponent;
    MTH_g_bTablesInitialized = 1;
}

/* ======================================================================================================
 * Vague 7 : angles entre vecteurs (code+0x72990…, au milieu du module IA)
 * ======================================================================================================
 * EN: ======================================================================================================
 * Wave 7: angles between vectors (code+0x72990…, in the middle of the AI module)
 * ====================================================================================================== */

#define MTH_C_HALF 0.5f
#define MTH_C_MINUS_ONE -1.0f

/* Axe vertical (0, 0, 1) (globale des caméras shooter, zone du TOC)
 * EN: Vertical axis (0, 0, 1) (global of the shooter cameras, TOC area) */
extern MTH3D_tdstVector CSH_g_stUpAxis;

/* Facteur de normalisation en ligne de CodeWarrior : 1/racine(x) par estimation (frsqrte) et deux itérations de
 * Newton, sauf pour 0 et 1 où le facteur vaut x lui-même. L'estimation du 7447A n'est pas reproduite : le banc
 * (Unicorn) rend 1/racine exacte (voir mat.c).
 * EN: CodeWarrior's inline normalization factor: 1/sqrt(x) by estimate (frsqrte) and two Newton iterations,
 * except for 0 and 1 where the factor is x itself. The 7447A estimate is not reproduced: the test bench
 * (Unicorn) returns the exact 1/sqrt (see mat.c). */
static MTH_tdxReal MTH_fn_xInvNormFactor(MTH_tdxReal xSq)
{
    MTH_tdxReal xEst, xT, xHalfEst;

    if (xSq == MTH_C_ZERO || xSq == MTH_C_ONE)
        return xSq;
    xEst = (MTH_tdxReal)(1.0 / sqrt((double)xSq));
    xT = xSq * xEst;
    xHalfEst = MTH_C_HALF * xEst;
    xT = -R3_FMS(xEst, xT, MTH_C_ONE);
    xEst = R3_FMA(xHalfEst, xT, xEst);
    xT = xSq * xEst;
    xHalfEst = MTH_C_HALF * xEst;
    xT = -R3_FMS(xEst, xT, MTH_C_ONE);
    return R3_FMA(xHalfEst, xT, xEst);
}

/* Normalise un vecteur sur place (facteur de MTH_fn_xInvNormFactor)
 * EN: Normalizes a vector in place (factor from MTH_fn_xInvNormFactor) */
static void MTH_fn_vNormalizeInline(MTH3D_tdstVector *p_stV)
{
    MTH_tdxReal xInv = MTH_fn_xInvNormFactor(p_stV->xZ * p_stV->xZ
                                             + (p_stV->xX * p_stV->xX + p_stV->xY * p_stV->xY));

    p_stV->xX = p_stV->xX * xInv;
    p_stV->xY = p_stV->xY * xInv;
    p_stV->xZ = p_stV->xZ * xInv;
}

/* Arc cosinus d'un cosinus ramené dans [-1, 1] (NaN inchangé)
 * EN: Arc cosine of a cosine clamped to [-1, 1] (NaN unchanged) */
static MTH_tdxReal MTH_fn_xClampedAcos(MTH_tdxReal xCos)
{
    if (xCos > MTH_C_ONE)
        xCos = MTH_C_ONE;
    else if (xCos < MTH_C_MINUS_ONE)
        xCos = MTH_C_MINUS_ONE;
    return (MTH_tdxReal)acos((double)xCos);
}

/* -x par le bit de signe | EN: -x by the sign bit */
static inline MTH_tdxReal MTH_fn_xNegBits(MTH_tdxReal x)
{
    return R3_BitsFloat(R3_FloatBits(x) ^ 0x80000000u);
}

/* 0x72990 : angle entre deux vecteurs mesuré dans le plan vertical qui contient le premier (le premier qui
 * n'est pas vertical ; 0 si les deux le sont) : le second est projeté sur ce plan (normale : premier ^ axe
 * vertical) avant le calcul de l'angle. Négatif si p_stA est plus bas que p_stB.
 * EN: angle between two vectors measured in the vertical plane that contains the first one (the first one that
 * is not vertical; 0 if both are): the second is projected onto this plane (normal: first ^ vertical axis)
 * before computing the angle. Negative if p_stA is lower than p_stB. */
MTH_tdxReal fn_xAngleVectorVertical(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB)
{
    MTH3D_tdstVector stRef, stOther, stNormal, stProj;
    MTH_tdxReal xDot, xInv, xAngle;

    if (p_stA->xX == MTH_C_ZERO && p_stA->xY == MTH_C_ZERO) {
        if (p_stB->xX == MTH_C_ZERO && p_stB->xY == MTH_C_ZERO)
            return MTH_C_ZERO;
        R3_CopyWord(&stRef.xX, &p_stB->xX);
        R3_CopyWord(&stRef.xY, &p_stB->xY);
        R3_CopyWord(&stRef.xZ, &p_stB->xZ);
        R3_CopyWord(&stOther.xX, &p_stA->xX);
        R3_CopyWord(&stOther.xY, &p_stA->xY);
        R3_CopyWord(&stOther.xZ, &p_stA->xZ);
    } else {
        R3_CopyWord(&stRef.xX, &p_stA->xX);
        R3_CopyWord(&stRef.xY, &p_stA->xY);
        R3_CopyWord(&stRef.xZ, &p_stA->xZ);
        R3_CopyWord(&stOther.xX, &p_stB->xX);
        R3_CopyWord(&stOther.xY, &p_stB->xY);
        R3_CopyWord(&stOther.xZ, &p_stB->xZ);
    }
    MTH_fn_vNormalizeInline(&stRef);
    MTH_fn_vNormalizeInline(&stOther);

    /* normale du plan vertical : stRef ^ axe vertical | EN: normal of the vertical plane: stRef ^ vertical axis */
    stNormal.xX = R3_FMS(stRef.xY, CSH_g_stUpAxis.xZ, stRef.xZ * CSH_g_stUpAxis.xY);
    stNormal.xY = R3_FMS(stRef.xZ, CSH_g_stUpAxis.xX, stRef.xX * CSH_g_stUpAxis.xZ);
    stNormal.xZ = R3_FMS(stRef.xX, CSH_g_stUpAxis.xY, stRef.xY * CSH_g_stUpAxis.xX);

    /* projection de stOther sur le plan, normalisée | EN: projection of stOther onto the plane, normalized */
    xDot = R3_FMA(stOther.xZ, stNormal.xZ, R3_FMA(stOther.xX, stNormal.xX, stOther.xY * stNormal.xY));
    stProj.xX = stOther.xX - xDot * stNormal.xX;
    stProj.xY = stOther.xY - xDot * stNormal.xY;
    stProj.xZ = stOther.xZ - xDot * stNormal.xZ;
    xInv = MTH_fn_xInvNormFactor(stProj.xZ * stProj.xZ + (stProj.xX * stProj.xX + stProj.xY * stProj.xY));
    stProj.xY = stProj.xY * xInv;
    stProj.xX = stProj.xX * xInv;
    stProj.xZ = stProj.xZ * xInv;

    xAngle = MTH_fn_xClampedAcos(R3_FMA(stRef.xZ, stProj.xZ, R3_FMA(stRef.xX, stProj.xX, stRef.xY * stProj.xY)));
    if (p_stA->xZ < p_stB->xZ)
        xAngle = MTH_fn_xNegBits(xAngle);
    return xAngle;
}

/* 0x72db0 : angle signé entre les projections horizontales (X, Y) de deux vecteurs ; 0 si l'une est nulle.
 * Positif dans le sens trigonométrique (de p_stA vers p_stB). Les vecteurs sont traités comme des vecteurs 3D
 * de Z nul (d'où les termes en 0 conservés).
 * EN: signed angle between the horizontal (X, Y) projections of two vectors; 0 if either is null.
 * Positive counterclockwise (from p_stA toward p_stB). The vectors are treated as 3D vectors with zero Z
 * (hence the 0 terms kept). */
MTH_tdxReal fn_xAngleVectorXOY(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB)
{
    MTH_tdxReal xAX = p_stA->xX, xAY = p_stA->xY, xBX = p_stB->xX, xBY = p_stB->xY;
    MTH_tdxReal xZero = MTH_C_ZERO;
    MTH_tdxReal xInvA, xInvB, xAZ, xBZ, xAngle;

    if ((MTH_M_bEqualZeroOpt(xAX) && MTH_M_bEqualZeroOpt(xAY))
        || (MTH_M_bEqualZeroOpt(xBX) && MTH_M_bEqualZeroOpt(xBY)))
        return MTH_C_ZERO;

    xInvA = MTH_fn_xInvNormFactor(xZero + (xAX * xAX + xAY * xAY));
    xAX = xAX * xInvA;
    xAY = xAY * xInvA;
    xAZ = xInvA * xZero;
    xInvB = MTH_fn_xInvNormFactor(xZero + (xBX * xBX + xBY * xBY));
    xBY = xBY * xInvB;
    xBX = xBX * xInvB;
    xBZ = xInvB * xZero;

    xAngle = MTH_fn_xClampedAcos(R3_FMA(xAZ, xBZ, R3_FMA(xAX, xBX, xAY * xBY)));
    if (R3_FMS(xAX, xBY, xAY * xBX) < MTH_C_ZERO)
        xAngle = MTH_fn_xNegBits(xAngle);
    return xAngle;
}

/* ======================================================================================================
 * Vague 7 : coefficients d'interpolation (fonction C isolée au milieu de DX8_WaterFx2.cpp, code+0x124520)
 * ======================================================================================================
 * EN: ======================================================================================================
 * Wave 7: interpolation coefficients (C function isolated in the middle of DX8_WaterFx2.cpp, code+0x124520)
 * ====================================================================================================== */

#define JR_C_xEpsilon 9.999999974752427e-07f /* 1e-6 */
#define JR_C_xOneThird 0.3333333432674408f

/* |x - 0| < 1e-6 */
static inline ACP_tdxBool JR_M_bNearZero(MTH_tdxReal x)
{
    return __builtin_fabsf(x - MTH_C_ZERO) < JR_C_xEpsilon;
}

/* « Norme » des écarts utilisée par JR_GetABCForInterpolation : racine de x² + y² + 2z (sic : z est ajouté deux
 * fois au lieu de z², sans doute une macro mal écrite ; voulu : x² + y² + z²)
 * EN: "Norm" of the differences used by JR_GetABCForInterpolation: square root of x² + y² + 2z (sic: z is added
 * twice instead of z², probably a badly written macro; intended: x² + y² + z²) */
static MTH_tdxReal JR_fn_xBuggyNorm(const MTH_tdxReal *a3_xV)
{
    MTH_tdxReal xSum = a3_xV[2] + R3_FMA(a3_xV[0], a3_xV[0], a3_xV[1] * a3_xV[1]);

    return (MTH_tdxReal)sqrt((double)(a3_xV[2] + xSum));
}

/* Résout D - A = b (B - A) + c (C - A) sur deux composantes : p (où A - B n'est pas nul) et q (où C - A ne l'est
 * pas). Faux si le déterminant est presque nul ; sinon écrit (1 - b - c, b, c) dans a3_xABC.
 * EN: Solves D - A = b (B - A) + c (C - A) on two components: p (where A - B is nonzero) and q (where C - A is
 * not zero). False if the determinant is nearly zero; otherwise writes (1 - b - c, b, c) into a3_xABC. */
static ACP_tdxBool JR_fn_bSolve(MTH_tdxReal *a3_xABC, const MTH_tdxReal *a3_xAB, const MTH_tdxReal *a3_xCA,
                                const MTH_tdxReal *a3_xAD, ubiS32 p, ubiS32 q)
{
    MTH_tdxReal xDet = R3_FMS(a3_xAB[p], a3_xCA[q], a3_xAB[q] * a3_xCA[p]);
    MTH_tdxReal xB, xC;

    if (JR_M_bNearZero(xDet))
        return 0;
    xC = R3_FMS(a3_xAB[q], a3_xAD[p], a3_xAB[p] * a3_xAD[q]) / xDet;
    a3_xABC[2] = xC;
    xB = R3_FMA(xC, a3_xCA[p], a3_xAD[p]) / a3_xAB[p];
    a3_xABC[1] = xB;
    a3_xABC[0] = (MTH_C_ONE - xB) - xC;
    return 1;
}

/* 0x124520 : coefficients (a, b, c) tels que D = a A + b B + c C (points 3D A, B, C, D), pour interpoler une
 * valeur définie aux trois sommets A, B, C. A, B et C tous distincts : résolution sur deux composantes (en
 * cherchant d'abord une composante non nulle de A - B, puis de C - A ; à défaut (1, 0, 0)). Tous confondus :
 * (1/3, 1/3, 1/3). Deux points confondus sur trois : rapport des distances à A (avec la « norme » fautive de
 * JR_fn_xBuggyNorm). Une seule paire distincte (cas impossible) : a3_xABC inchangé.
 *
 * EN: coefficients (a, b, c) such that D = a A + b B + c C (3D points A, B, C, D), to interpolate a value
 * defined at the three vertices A, B, C. A, B and C all distinct: solved on two components (looking first
 * for a nonzero component of A - B, then of C - A; failing that (1, 0, 0)). All coincident:
 * (1/3, 1/3, 1/3). Two points coincident out of three: ratio of the distances to A (with the faulty "norm"
 * of JR_fn_xBuggyNorm). A single distinct pair (impossible case): a3_xABC unchanged. */
void JR_GetABCForInterpolation(MTH_tdxReal *a3_xA, MTH_tdxReal *a3_xB, MTH_tdxReal *a3_xC, MTH_tdxReal *a3_xD,
                               MTH_tdxReal *a3_xABC)
{
    MTH_tdxReal a3_xCA[3], a3_xAD[3], a3_xAB[3];
    ubiS32 bAB = 0, bAC = 0, bCB = 0; /* les points diffèrent-ils (sur au moins une composante) ?
                                       * EN: do the points differ (on at least one component)? */
    ubiS32 i, j, lNbDistinct;
    MTH_tdxReal xDist;

    for (i = 0; i < 3; i++) {
        if (!(__builtin_fabsf(a3_xA[i] - a3_xB[i]) < JR_C_xEpsilon))
            bAB = 1;
        if (!(__builtin_fabsf(a3_xA[i] - a3_xC[i]) < JR_C_xEpsilon))
            bAC = 1;
        if (!(__builtin_fabsf(a3_xC[i] - a3_xB[i]) < JR_C_xEpsilon))
            bCB = 1;
        a3_xCA[i] = a3_xC[i] - a3_xA[i];
        a3_xAD[i] = a3_xA[i] - a3_xD[i];
        a3_xAB[i] = a3_xA[i] - a3_xB[i];
    }

    lNbDistinct = bAC + (bCB + bAB);
    if (lNbDistinct == 3) {
        /* composante p où A - B n'est pas nul, puis q (≠ p) où C - A ne l'est pas
         * EN: component p where A - B is nonzero, then q (≠ p) where C - A is nonzero */
        for (i = 0; i < 3 && JR_M_bNearZero(a3_xAB[i]); i++)
            ;
        if (i != 3) {
            for (j = 0; j < 3 && (JR_M_bNearZero(a3_xCA[j]) || j == i); j++)
                ;
            /* second essai avec la composante suivante (sans tester qu'elle diffère de i ni qu'elle soit non
             * nulle)
             * EN: second attempt with the next component (without testing that it differs from i or that it is
             * nonzero) */
            if (j != 3 && (JR_fn_bSolve(a3_xABC, a3_xAB, a3_xCA, a3_xAD, i, j)
                           || (j + 1 != 3 && JR_fn_bSolve(a3_xABC, a3_xAB, a3_xCA, a3_xAD, i, j + 1))))
                return;
        }
        /* rôles inversés : composante q où C - A n'est pas nul, puis p (≠ q) où A - B ne l'est pas
         * EN: roles swapped: component q where C - A is nonzero, then p (≠ q) where A - B is nonzero */
        for (i = 0; i < 3 && JR_M_bNearZero(a3_xCA[i]); i++)
            ;
        if (i != 3) {
            for (j = 0; j < 3 && (JR_M_bNearZero(a3_xAB[j]) || j == i); j++)
                ;
            if (j != 3 && (JR_fn_bSolve(a3_xABC, a3_xAB, a3_xCA, a3_xAD, j, i)
                           || (j + 1 != 3 && JR_fn_bSolve(a3_xABC, a3_xAB, a3_xCA, a3_xAD, j + 1, i))))
                return;
        }
        a3_xABC[0] = MTH_C_ONE;
        a3_xABC[1] = MTH_C_ZERO;
        a3_xABC[2] = MTH_C_ZERO;
    } else if (lNbDistinct == 0) {
        a3_xABC[2] = JR_C_xOneThird;
        a3_xABC[1] = JR_C_xOneThird;
        a3_xABC[0] = JR_C_xOneThird;
    } else if (lNbDistinct == 2) {
        if (bAB) {
            /* C confondu avec A ou B : D sur la droite (A, B) | EN: C coincides with A or B: D on line (A, B) */
            xDist = JR_fn_xBuggyNorm(a3_xAD);
            xDist = xDist / JR_fn_xBuggyNorm(a3_xAB);
            a3_xABC[0] = xDist;
            a3_xABC[1] = MTH_C_ONE - xDist;
            a3_xABC[2] = MTH_C_ZERO;
        } else if (bAC) {
            /* A et B confondus : D sur la droite (A, C) | EN: A and B coincide: D on line (A, C) */
            xDist = JR_fn_xBuggyNorm(a3_xAD);
            xDist = xDist / JR_fn_xBuggyNorm(a3_xCA);
            a3_xABC[0] = xDist;
            a3_xABC[1] = MTH_C_ZERO;
            a3_xABC[2] = MTH_C_ONE - xDist;
        }
    }
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
extern char r3n_R3_IMP___dt__10CMemBufferFv[] __asm__(R3_ASM_NAME("R3_IMP___dt__10CMemBufferFv"));
extern char r3n_R3_IMP__fcreator[] __asm__(R3_ASM_NAME("R3_IMP__fcreator"));
extern char r3n_R3_IMP__ftype[] __asm__(R3_ASM_NAME("R3_IMP__ftype"));
extern char r3n_R3_IMP_smDefaultTextEncoding__7CString[] __asm__(R3_ASM_NAME("R3_IMP_smDefaultTextEncoding__7CString"));
ubiU32 MTH_g_a_ulInvSqrtTable[2 * MTH_C_lTableSize];   /* données+0x1f09a0 */
ubiU32 MTH_g_a_ulInvTable[MTH_C_lTableSize];   /* données+0x1f29a0 */
ubiU32 MTH_g_a_ulSqrtTable[2 * MTH_C_lTableSize];   /* données+0x1f39a0 */
ubiU8 MTH_g_bTablesInitialized;   /* données+0x44dc */
double MTH_g_dFloatToIntMagic;   /* données+0x1f59a0 */
void *const R3_g_p_fnCMemBufferDestructor = (void *)r3n_R3_IMP___dt__10CMemBufferFv;   /* données+0x9cc */
void *const R3_g_p_fnCStringDestructor = 0 /* code+0xa10 __dt__7CStringFv : pas en C */;   /* données+0x19d0 */
const ubiU32 *const R3_g_p_ulCStringDefaultTextEncoding = (void *)r3n_R3_IMP_smDefaultTextEncoding__7CString;   /* données+0x560 */
ubiU32 *const R3_g_p_ulFileCreator = (void *)r3n_R3_IMP__fcreator;   /* données+0xc18 */
ubiU32 *const R3_g_p_ulFileType = (void *)r3n_R3_IMP__ftype;   /* données+0xc14 */
const void *const R3_g_stCStringVTable[2] = {0 /* données+0xacc0 : cible sans nom */};   /* données+0xacc8 */
#endif /* R3_NATIVE */
