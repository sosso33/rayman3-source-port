/*
 * mth.c — module MTH : fonctions non inlinées du binaire Mac 1.0.2.
 *
 * Chaque fonction reprend l'ordre des lectures et des écritures du code d'origine (les cas de recouvrement
 * entre source et destination donnent donc le même résultat), et les fusions fmadds de CodeWarrior.
 * Décalage dans la section de code du fragment Mac indiqué pour chaque fonction ; vérifié par
 * tools/difftest.py (comparaison au bit près avec l'original sous Unicorn).
 */
#include "mth.h"

/* Constantes lues par le TOC (code+0x2957a8 : 0.0, 1.0, … ; code+0x29b348 : 1.0, 0.0, … ;
 * code+0x29cc70 : 1.0, …). */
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

/* 0x85cc0 */
MTH_tdxReal MTH_M_xAbs(MTH_tdxReal x)
{
    return R3_BitsFloat(R3_FloatBits(x) & 0x7FFFFFFFu);
}

/* 0x85d00 : y*y, puis + x*x, puis + z*z (deux fmadds) */
MTH_tdxReal MTH3D_M_xDotProductVectorORG(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB)
{
    MTH_tdxReal xDot = p_stA->xY * p_stB->xY;
    xDot = R3_FMA(p_stA->xX, p_stB->xX, xDot);
    return R3_FMA(p_stA->xZ, p_stB->xZ, xDot);
}

/* 0x4e00 : trois premières colonnes seulement ; W de ces colonnes mis à 1. La colonne 3 n'est pas touchée. */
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

/* 0x6c00 : quatre BlockMoveData de 16 octets, colonne par colonne */
void MTH4D_fn_vCopyMatrix(MTH4D_tdstMatrix *p_stDst, const MTH4D_tdstMatrix *p_stSrc)
{
    R3_MemMove(&p_stDst->stCol_0, &p_stSrc->stCol_0, sizeof(MTH4D_tdstVector));
    R3_MemMove(&p_stDst->stCol_1, &p_stSrc->stCol_1, sizeof(MTH4D_tdstVector));
    R3_MemMove(&p_stDst->stCol_2, &p_stSrc->stCol_2, sizeof(MTH4D_tdstVector));
    R3_MemMove(&p_stDst->stCol_3, &p_stSrc->stCol_3, sizeof(MTH4D_tdstVector));
}

/* Élément (ligne i) de A * colonne de B : A.c1[i]*b.y, puis + A.c0[i]*b.x, puis + A.c2[i]*b.z */
#define MTH4D_M_ROW(A, i, B) \
    R3_FMA((&(A)->stCol_2.xX)[i], (B)->xZ, R3_FMA((&(A)->stCol_0.xX)[i], (B)->xX, (&(A)->stCol_1.xX)[i] * (B)->xY))

/* 0x6ce0 : produit de matrices affines (partie 3×3 multipliée, translation de A ajoutée). Pas de tampon :
 * chaque élément est relu après l'écriture du précédent, comme dans l'original. */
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

/* 0x8460 : si la destination est le vecteur source, celui-ci est d'abord copié (BlockMoveData de 16 octets). */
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

/* 0x8630 : changement de signe par le bit de signe (pas de fneg) ; W mis à 1 */
void MTH4D_fn_vNegVector(MTH4D_tdstVector *p_stDst, MTH4D_tdstVector *p_stSrc)
{
    p_stDst->xX = R3_BitsFloat(R3_FloatBits(p_stSrc->xX) + 0x80000000u);
    p_stDst->xY = R3_BitsFloat(R3_FloatBits(p_stSrc->xY) + 0x80000000u);
    p_stDst->xZ = R3_BitsFloat(R3_FloatBits(p_stSrc->xZ) + 0x80000000u);
    p_stDst->xW = MTH_C_ONE;
}

/* 0x114a10 : tout est lu avant la première écriture (destination et source peuvent se recouvrir). */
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

/* 0x19b240 : copie des trois composantes (en entiers), W mis à 1 */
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
 * Si direction == normal (même adresse), le dénominateur vaut 1. */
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
