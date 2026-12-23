/*
 * mth.h — module MTH (mathématiques) : types et fonctions non inlinées.
 * Types d'après les templates de byte-swap (include/r3_templates.h).
 * EN: mth.h — MTH (math) module: types and non-inlined functions.
 * Types based on the byte-swap templates (include/r3_templates.h).
 */
#ifndef R3_MTH_H
#define R3_MTH_H

#include "../platform/r3_base.h"

typedef struct MTH3D_tdstVector {
    MTH_tdxReal xX;
    MTH_tdxReal xY;
    MTH_tdxReal xZ;
} MTH3D_tdstVector;

typedef struct MTH4D_tdstVector {
    MTH_tdxReal xX;
    MTH_tdxReal xY;
    MTH_tdxReal xZ;
    MTH_tdxReal xW;
} MTH4D_tdstVector;

/* matrices rangées par colonnes | EN: column-major matrices */
typedef struct MTH3D_tdstMatrix {
    MTH3D_tdstVector stCol_0;
    MTH3D_tdstVector stCol_1;
    MTH3D_tdstVector stCol_2;
} MTH3D_tdstMatrix;

typedef struct MTH4D_tdstMatrix {
    MTH4D_tdstVector stCol_0;
    MTH4D_tdstVector stCol_1;
    MTH4D_tdstVector stCol_2;
    MTH4D_tdstVector stCol_3;
} MTH4D_tdstMatrix;

/* Rotation : angle autour d'un axe (normé) | EN: Rotation: angle around a (normalized) axis */
typedef struct MTH_stRotation {
    MTH_tdxReal xAngle;          /* +0x00 */
    MTH3D_tdstVector stAxis;     /* +0x04 */
} MTH_stRotation;

ACP_tdxBool MTH_M_bEqualZeroOpt(MTH_tdxReal x);
MTH_tdxReal MTH_M_xSqrOpt(MTH_tdxReal x);
MTH_tdxReal MTH_M_xAbs(MTH_tdxReal x);
MTH_tdxReal MTH3D_M_xDotProductVectorORG(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB);

void MTH4D_fn_vMulScalarMatrix(MTH4D_tdstMatrix *p_stDst, MTH_tdxReal xScalar, MTH4D_tdstMatrix *p_stSrc);
void MTH4D_fn_vCopyMatrix(MTH4D_tdstMatrix *p_stDst, const MTH4D_tdstMatrix *p_stSrc);
void MTH4D_fn_vSpecializedMulMatrixMatrixWithoutBuffer(MTH4D_tdstMatrix *p_stDst, MTH4D_tdstMatrix *p_stA,
                                                       MTH4D_tdstMatrix *p_stB);
void MTH4D_fn_vMulMatrixVector(MTH4D_tdstVector *p_stDst, MTH4D_tdstMatrix *p_stM, MTH4D_tdstVector *p_stV);
void MTH4D_fn_vNegVector(MTH4D_tdstVector *p_stDst, MTH4D_tdstVector *p_stSrc);
void MTH4D_fn_vMul4DMatrix3DVertexWithoutBuffer(MTH3D_tdstVector *p_stDst, MTH4D_tdstMatrix *p_stM,
                                                MTH3D_tdstVector *p_stV);
void MTH4D_fn_vCopy3DTo4DVector(MTH4D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc);
void MTH_fn_vVectorPlaneProjection(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stVector,
                                   MTH3D_tdstVector *p_stNormal, MTH3D_tdstVector *p_stDirection);

void MTH_fn_vInit(void);

/* Fonctions recompilées (vague 4) | EN: Rewritten functions (wave 4) */
MTH3D_tdstVector *MTH_p_stRotationMulVector(MTH_stRotation *p_stRot, MTH3D_tdstVector *p_stSrc,
                                            MTH3D_tdstVector *p_stDst);
MTH_stRotation *MTH_p_stRotationComputeRotationWith2Vectors(MTH_stRotation *p_stRot, MTH3D_tdstVector *p_stA,
                                                            MTH3D_tdstVector *p_stB);

/* Vague 7 | EN: Wave 7 */
MTH_tdxReal fn_xAngleVectorVertical(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB);
MTH_tdxReal fn_xAngleVectorXOY(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB);
void JR_GetABCForInterpolation(MTH_tdxReal *a3_xA, MTH_tdxReal *a3_xB, MTH_tdxReal *a3_xC, MTH_tdxReal *a3_xD,
                               MTH_tdxReal *a3_xABC);

#endif
