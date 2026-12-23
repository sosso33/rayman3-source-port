/*
 * mat.h — module MAT (transformations : matrice 4x4 typée + vecteur d'échelle).
 *
 * Disposition d'après le code : le template MAT_tdstTransformation du portage Mac place eType et la matrice
 * toutes deux en +0x00 (l'énumération y est comptée pour 0 octet). En réalité eType occupe 4 octets :
 * matrice en +0x04, vecteur d'échelle en +0x44, taille 0x54 (et non 0x50). Vérifié sur MAT_fn_vSetIdentity
 * (écrit +0x00 … +0x50) et MAT_fn_vApplyOnVertex (translation en +0x34).
 * Toutes les structures qui contiennent une MAT_tdstTransformation sont donc décalées de 4 par transformation
 * dans les templates (DNM_tdstDynamicsBaseBlock, tdst3dData…).
 *
 * EN: mat.h — MAT module (transforms: typed 4x4 matrix + scale vector).
 *
 * Layout from the code: the template MAT_tdstTransformation of the Mac port places eType and the matrix
 * both at +0x00 (the enumeration is counted there as 0 bytes). In reality eType occupies 4 bytes:
 * matrix at +0x04, scale vector at +0x44, size 0x54 (not 0x50). Checked on MAT_fn_vSetIdentity
 * (writes +0x00 … +0x50) and MAT_fn_vApplyOnVertex (translation at +0x34).
 * All structures that contain a MAT_tdstTransformation are therefore offset by 4 per transform
 * in the templates (DNM_tdstDynamicsBaseBlock, tdst3dData…).
 */
#ifndef R3_MAT_H
#define R3_MAT_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"

/* Types de transformation (eType). Ce qui reste valide selon le type :
 * identité ; translation seule ; zoom (échelle uniforme) ; échelle ; rotation ; rotation + zoom ;
 * rotation + échelle ; rotation + échelle quelconque (matrice complète, vecteur d'échelle non tenu à jour).
 * EN: Transform types (eType). What remains valid according to the type:
 * identity; translation only; zoom (uniform scale); scale; rotation; rotation + zoom;
 * rotation + scale; rotation + arbitrary scale (full matrix, scale vector not kept up to date). */
#define MAT_C_ucIdentityMatrix 1
#define MAT_C_ucTranslation 2
#define MAT_C_ucZoom 3
#define MAT_C_ucScale 4
#define MAT_C_ucRotation 5
#define MAT_C_ucRotationZoom 6
#define MAT_C_ucRotationScale 7
#define MAT_C_ucRotationScaleComplex 8
#define MAT_C_ucNbTypes 9 /* types valides : 1 … 8 | EN: valid types: 1 … 8 */

typedef struct MAT_tdstTransformation {
    ubiS32 eType;                       /* +0x00 MAT_C_uc… (comparé signé) | EN: +0x00 MAT_C_uc… (compared as signed) */
    MTH4D_tdstMatrix stTransformMatrix; /* +0x04 colonnes ; stCol_3 = translation (W = 1)
                                         * EN: +0x04 columns; stCol_3 = translation (W = 1) */
    MTH4D_tdstVector stScaleVector;     /* +0x44 */
} MAT_tdstTransformation;
R3_CHECK_OFFSET(MAT_tdstTransformation, stTransformMatrix, 0x04);
R3_CHECK_OFFSET(MAT_tdstTransformation, stTransformMatrix.stCol_3, 0x34);
R3_CHECK_OFFSET(MAT_tdstTransformation, stScaleVector, 0x44);
_Static_assert(sizeof(MAT_tdstTransformation) == 0x54, "MAT_tdstTransformation");

ACP_tdxBool MAT_fn_bAreEquivalent(MAT_tdstTransformation *p_stA, MAT_tdstTransformation *p_stB);
ACP_tdxBool MAT_fn_bHasScale(MAT_tdstTransformation *p_stT);
MTH3D_tdstVector *MAT_fn_p_stGetTranslation_Handle(MAT_tdstTransformation *p_stT);
void MAT_fn_vApplyOnVector(MTH3D_tdstVector *p_stDst, MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stSrc);
void MAT_fn_vApplyOnVertex(MTH3D_tdstVector *p_stDst, MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stSrc);
void MAT_fn_vGetScale(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stScale);
void MAT_fn_vNormQuatToMatrix(MTH4D_tdstMatrix *p_stM, MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ,
                              MTH_tdxReal xW);
void MAT_fn_vSetIdentity(MAT_tdstTransformation *p_stT);
void MAT_fn_vSetTranslation(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stTranslation);
void MAT_fn_vTranslate(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stTranslation);
void MAT_fn_vZoom(MAT_tdstTransformation *p_stT, MTH_tdxReal xZoom);

/* Fonctions du module pas encore recompilées | EN: Functions of the module not yet rewritten */
void MAT_fn_vCompose(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stA, MAT_tdstTransformation *p_stB);
void MAT_fn_vSetRotationMatrix(MAT_tdstTransformation *p_stT, MTH3D_tdstMatrix *p_stRotation);
void MAT_fn_vNormalize(MAT_tdstTransformation *p_stT);
void MAT_fn_vSetScale(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stScale);
void MAT_fn_vRotateAroundAxis(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stAxis, MTH_tdxReal xAngle);
void MAT_fn_vGuessTransformationType(MAT_tdstTransformation *p_stT);
void MAT_fn_vInvert(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc);
void MAT_fn_vRemoveScale(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc);
void MAT_fn_vQuatToMatrix(MTH4D_tdstMatrix *p_stM, MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ, MTH_tdxReal xW);
/* fonctions d'autres modules pas encore recompilées (module Erm)
 * EN: functions of other modules not yet rewritten (Erm module) */
void Erm_fn_v_UpdateLastError(ubiU16 uwChannel, ubiU8 ucModuleId, ubiU32 ulErrNum, ubiU16 uwErrType, ubiS32 lDebugLevel,
                              ubiU8 ucOpenInfoWindow, ubiU8 ucMayIStopProgram, char *szPersonalMsg);
void Erm_fn_ClearLastError(ubiU32 ulChannel);
ubiU8 Erm_fn_ucInitErrMsg(void);
/* Fonctions recompilées (vague 2) | EN: Rewritten functions (wave 2) */
void MAT_fn_vFirstInit(void);
ACP_tdxBool MAT_fn_bAreEquivalentWithEps(MAT_tdstTransformation *p_stA, MAT_tdstTransformation *p_stB,
                                         MTH_tdxReal xEps);
ACP_tdxBool MAT_fn_bAreRotationEquivalent(MAT_tdstTransformation *p_stA, MAT_tdstTransformation *p_stB);
void MAT_fn_vScale(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stScale);
void MAT_fn_vRotateVector(MTH3D_tdstVector *p_stDst, MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stSrc);
void MAT_fn_vInitTransformationWithNonDiagonalScale(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stScale,
                                                    MTH_tdxReal *a4_xQuat);
void MAT_fn_vInitTransformationWithNormQuaternion(MAT_tdstTransformation *p_stT, MTH_tdxReal *a4_xQuat);
void MAT_fn_vInitTransformation(MAT_tdstTransformation *p_stT, MTH3D_tdstMatrix *p_stMatrix,
                                MTH3D_tdstVector *p_stTranslation);
void MAT_fn_vGetRotationVectors(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ,
                                MTH3D_tdstVector *p_stK);
void MAT_fn_vGetRotationVectorBaseI(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stI);
void MAT_fn_vGetRotationVectorBaseJ(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stJ);
void MAT_fn_vGetRotationVectorBaseK(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stK);
void MAT_fn_vGetRotationMatrix(MAT_tdstTransformation *p_stT, MTH3D_tdstMatrix *p_stRotation);

/* Fonctions recompilées (vague 4 : appels de bibliothèque) | EN: Rewritten functions (wave 4: library calls) */
void MAT_fn_vCopy(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc);
MTH_tdxReal MAT_fn_xGetXScale(MAT_tdstTransformation *p_stT);
MTH_tdxReal MAT_fn_xGetMaxScale(MAT_tdstTransformation *p_stT);
void MAT_fn_vSetZRotation(MAT_tdstTransformation *p_stT, MTH_tdxReal xAngle);
void MAT_fn_vSetXRotation(MAT_tdstTransformation *p_stT, MTH_tdxReal xAngle);
void MAT_fn_vInvertRotation(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc);
void MAT_fn_vRotateAroundAxisNoTranslation(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stAxis, MTH_tdxReal xAngle);
void MAT_fn_vSetRotationVectors(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ, MTH3D_tdstVector *p_stK);
void MAT_fn_vFastInvert(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc);
void MAT_fn_vComposeWithoutTranslation(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stA, MAT_tdstTransformation *p_stB);
void MAT_fn_vSetZoom(MAT_tdstTransformation *p_stT, MTH_tdxReal xZoom);
void MAT_fn_v_MatrixToQuat(MTH4D_tdstMatrix *p_stM, MTH_tdxReal *p_xX, MTH_tdxReal *p_xY, MTH_tdxReal *p_xZ,
                           MTH_tdxReal *p_xW);
/* Vague 7 | EN: Wave 7 */
void MAT_fn_vInitTransformationAndType(MAT_tdstTransformation *p_stT, ubiS32 eType, MTH3D_tdstVector *p_stI,
                                       MTH3D_tdstVector *p_stJ, MTH3D_tdstVector *p_stK,
                                       MTH3D_tdstVector *p_stTranslation);
void fn_vComputeRotationMatrix(ubiS32 eProcId, MTH_tdxReal xAngle, MTH3D_tdstVector *p_stAxis,
                               MAT_tdstTransformation *p_stT);
struct HIE_tdstSuperObject;
void fn_vSaveOneDynSpoMatrix(struct HIE_tdstSuperObject *hSuperObject);

#endif
