/*
 * mat.c — module MAT : transformations (matrice typée + vecteur d'échelle), fonctions feuilles.
 * Le type de transformation (eType) dit quelles parties de la matrice sont significatives : chaque fonction
 * ne traite que ce qui est utile pour le type, comme l'original.
 *
 * EN: mat.c — MAT module: transforms (typed matrix + scale vector), leaf functions.
 * The transform type (eType) says which parts of the matrix are significant: each function
 * processes only what is useful for the type, like the original.
 */
#include "mat.h"
#include "../platform/r3_port.h"
#include "../hie/hie.h"

#define MAT_C_xOne 1.0f
#define MAT_C_xZero 0.0f
/* écart minimal à 1 pour qu'un zoom soit appliqué | EN: minimum difference from 1 for a zoom to be applied */
#define MAT_C_xZoomEpsilon 9.999999747378752e-05f

#define MAT_M_Col(p_stT, n) ((p_stT)->stTransformMatrix.stCol_##n)

/* 0x52e0 : deux transformations sont-elles égales ? Même type, puis comparaison des seules parties
 * significatives pour ce type (égalité flottante stricte).
 * EN: are two transforms equal? Same type, then comparison of only the parts significant
 * for this type (strict float equality). */
ACP_tdxBool MAT_fn_bAreEquivalent(MAT_tdstTransformation *p_stA, MAT_tdstTransformation *p_stB)
{
    MTH4D_tdstMatrix *p_stMA = &p_stA->stTransformMatrix, *p_stMB = &p_stB->stTransformMatrix;

    if (p_stA->eType != p_stB->eType)
        return 0;
    switch (p_stA->eType) {
    case MAT_C_ucIdentityMatrix:
        return 1;
    case MAT_C_ucZoom:
    case MAT_C_ucScale:
        if (p_stA->stScaleVector.xX != p_stB->stScaleVector.xX || p_stA->stScaleVector.xY != p_stB->stScaleVector.xY
            || p_stA->stScaleVector.xZ != p_stB->stScaleVector.xZ)
            return 0;
        /* puis la translation | EN: then the translation */
    case MAT_C_ucTranslation:
        return p_stMA->stCol_3.xX == p_stMB->stCol_3.xX && p_stMA->stCol_3.xY == p_stMB->stCol_3.xY
               && p_stMA->stCol_3.xZ == p_stMB->stCol_3.xZ;
    case MAT_C_ucRotation:
    case MAT_C_ucRotationZoom:
    case MAT_C_ucRotationScale:
    case MAT_C_ucRotationScaleComplex:
        /* les 16 termes de la matrice (pas le vecteur d'échelle), dans l'ordre de la mémoire
         * EN: the 16 terms of the matrix (not the scale vector), in memory order */
        return p_stMA->stCol_0.xX == p_stMB->stCol_0.xX && p_stMA->stCol_0.xY == p_stMB->stCol_0.xY
               && p_stMA->stCol_0.xZ == p_stMB->stCol_0.xZ && p_stMA->stCol_0.xW == p_stMB->stCol_0.xW
               && p_stMA->stCol_1.xX == p_stMB->stCol_1.xX && p_stMA->stCol_1.xY == p_stMB->stCol_1.xY
               && p_stMA->stCol_1.xZ == p_stMB->stCol_1.xZ && p_stMA->stCol_1.xW == p_stMB->stCol_1.xW
               && p_stMA->stCol_2.xX == p_stMB->stCol_2.xX && p_stMA->stCol_2.xY == p_stMB->stCol_2.xY
               && p_stMA->stCol_2.xZ == p_stMB->stCol_2.xZ && p_stMA->stCol_2.xW == p_stMB->stCol_2.xW
               && p_stMA->stCol_3.xX == p_stMB->stCol_3.xX && p_stMA->stCol_3.xY == p_stMB->stCol_3.xY
               && p_stMA->stCol_3.xZ == p_stMB->stCol_3.xZ && p_stMA->stCol_3.xW == p_stMB->stCol_3.xW;
    default:
        return 0;
    }
}

/* 0x1197c0 : la transformation comporte-t-elle une échelle (zoom, échelle, rotation avec zoom ou échelle) ?
 * EN: does the transform include a scale (zoom, scale, rotation with zoom or scale)? */
ACP_tdxBool MAT_fn_bHasScale(MAT_tdstTransformation *p_stT)
{
    switch (p_stT->eType) {
    case MAT_C_ucZoom:
    case MAT_C_ucScale:
    case MAT_C_ucRotationZoom:
    case MAT_C_ucRotationScale:
    case MAT_C_ucRotationScaleComplex:
        return 1;
    default:
        return 0;
    }
}

/* 0x82f40 : adresse de la translation (colonne 3 de la matrice)
 * EN: address of the translation (column 3 of the matrix) */
MTH3D_tdstVector *MAT_fn_p_stGetTranslation_Handle(MAT_tdstTransformation *p_stT)
{
    return (MTH3D_tdstVector *)&MAT_M_Col(p_stT, 3);
}

/* Partie 3x3 de la matrice appliquée à (xX, xY, xZ), ligne n : col1 * y, puis + col0 * x, puis + col2 * z
 * (deux fmadds, dans cet ordre).
 * EN: 3x3 part of the matrix applied to (xX, xY, xZ), row n: col1 * y, then + col0 * x, then + col2 * z
 * (two fmadds, in this order). */
#define MAT_M_RotateRow(p_stT, c, xX, xY, xZ) \
    R3_FMA(MAT_M_Col(p_stT, 2).c, (xZ), R3_FMA(MAT_M_Col(p_stT, 0).c, (xX), MAT_M_Col(p_stT, 1).c * (xY)))

/* 0x9670 : transforme un vecteur (direction : la translation est ignorée). Si la source est aussi la
 * destination, elle est lue une fois avant le calcul ; sinon elle est relue pour chaque composante, comme
 * dans l'original (ça compte si elle recouvre la destination d'un mot).
 * EN: transforms a vector (direction: the translation is ignored). If the source is also the
 * destination, it is read once before the computation; otherwise it is reread for each component, as
 * in the original (it matters if it overlaps the destination by one word). */
void MAT_fn_vApplyOnVector(MTH3D_tdstVector *p_stDst, MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stSrc)
{
    MTH_tdxReal xX, xY, xZ;

    switch (p_stT->eType) {
    case MAT_C_ucIdentityMatrix:
    case MAT_C_ucTranslation:
        if (p_stDst != p_stSrc) {
            R3_CopyWord(&p_stDst->xX, &p_stSrc->xX);
            R3_CopyWord(&p_stDst->xY, &p_stSrc->xY);
            R3_CopyWord(&p_stDst->xZ, &p_stSrc->xZ);
        }
        break;
    case MAT_C_ucZoom:
    case MAT_C_ucScale:
        xX = p_stSrc->xX * p_stT->stScaleVector.xX;
        xY = p_stSrc->xY * p_stT->stScaleVector.xY;
        xZ = p_stSrc->xZ * p_stT->stScaleVector.xZ;
        p_stDst->xX = xX;
        p_stDst->xY = xY;
        p_stDst->xZ = xZ;
        break;
    case MAT_C_ucRotation:
    case MAT_C_ucRotationZoom:
    case MAT_C_ucRotationScale:
    case MAT_C_ucRotationScaleComplex:
        if (p_stSrc == p_stDst) {
            xX = p_stSrc->xX;
            xY = p_stSrc->xY;
            xZ = p_stSrc->xZ;
            p_stDst->xX = MAT_M_RotateRow(p_stT, xX, xX, xY, xZ);
            p_stDst->xY = MAT_M_RotateRow(p_stT, xY, xX, xY, xZ);
            p_stDst->xZ = MAT_M_RotateRow(p_stT, xZ, xX, xY, xZ);
        } else {
            p_stDst->xX = MAT_M_RotateRow(p_stT, xX, p_stSrc->xX, p_stSrc->xY, p_stSrc->xZ);
            p_stDst->xY = MAT_M_RotateRow(p_stT, xY, p_stSrc->xX, p_stSrc->xY, p_stSrc->xZ);
            p_stDst->xZ = MAT_M_RotateRow(p_stT, xZ, p_stSrc->xX, p_stSrc->xY, p_stSrc->xZ);
        }
        break;
    }
}

/* 0x9870 : transforme un point (translation comprise) | EN: transforms a point (translation included) */
void MAT_fn_vApplyOnVertex(MTH3D_tdstVector *p_stDst, MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stSrc)
{
    MTH_tdxReal xX, xY, xZ, xRX, xRY, xRZ;

    switch (p_stT->eType) {
    case MAT_C_ucIdentityMatrix:
        if (p_stDst != p_stSrc) {
            R3_CopyWord(&p_stDst->xX, &p_stSrc->xX);
            R3_CopyWord(&p_stDst->xY, &p_stSrc->xY);
            R3_CopyWord(&p_stDst->xZ, &p_stSrc->xZ);
        }
        break;
    case MAT_C_ucTranslation:
        xX = MAT_M_Col(p_stT, 3).xX + p_stSrc->xX;
        xY = MAT_M_Col(p_stT, 3).xY + p_stSrc->xY;
        xZ = MAT_M_Col(p_stT, 3).xZ + p_stSrc->xZ;
        p_stDst->xX = xX;
        p_stDst->xY = xY;
        p_stDst->xZ = xZ;
        break;
    case MAT_C_ucZoom:
    case MAT_C_ucScale:
        /* l'échelle est écrite dans la destination avant la lecture de la translation (recouvrement possible)
         * EN: the scale is written to the destination before the translation is read (possible overlap) */
        xX = p_stSrc->xX * p_stT->stScaleVector.xX;
        xY = p_stSrc->xY * p_stT->stScaleVector.xY;
        xZ = p_stSrc->xZ * p_stT->stScaleVector.xZ;
        p_stDst->xX = xX;
        p_stDst->xY = xY;
        p_stDst->xZ = xZ;
        xRX = MAT_M_Col(p_stT, 3).xX;
        xRY = MAT_M_Col(p_stT, 3).xY;
        xRZ = MAT_M_Col(p_stT, 3).xZ;
        p_stDst->xX = xRX + xX;
        p_stDst->xY = xRY + xY;
        p_stDst->xZ = xRZ + xZ;
        break;
    case MAT_C_ucRotation:
    case MAT_C_ucRotationZoom:
    case MAT_C_ucRotationScale:
    case MAT_C_ucRotationScaleComplex:
        /* tout est lu avant la première écriture | EN: everything is read before the first write */
        xX = p_stSrc->xX;
        xY = p_stSrc->xY;
        xZ = p_stSrc->xZ;
        xRX = MAT_M_Col(p_stT, 3).xX + MAT_M_RotateRow(p_stT, xX, xX, xY, xZ);
        xRY = MAT_M_Col(p_stT, 3).xY + MAT_M_RotateRow(p_stT, xY, xX, xY, xZ);
        xRZ = MAT_M_Col(p_stT, 3).xZ + MAT_M_RotateRow(p_stT, xZ, xX, xY, xZ);
        p_stDst->xX = xRX;
        p_stDst->xY = xRY;
        p_stDst->xZ = xRZ;
        break;
    }
}

/* 0x145fa0 : vecteur d'échelle de la transformation ; (1, 1, 1) pour les types sans échelle, et aussi pour
 * MAT_C_ucRotationScaleComplex (le vecteur d'échelle n'y est pas tenu à jour).
 * EN: scale vector of the transform; (1, 1, 1) for types without scale, and also for
 * MAT_C_ucRotationScaleComplex (the scale vector is not kept up to date there). */
void MAT_fn_vGetScale(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stScale)
{
    switch (p_stT->eType) {
    case MAT_C_ucIdentityMatrix:
    case MAT_C_ucTranslation:
    case MAT_C_ucRotation:
    case MAT_C_ucRotationScaleComplex:
        p_stScale->xX = MAT_C_xOne;
        p_stScale->xY = MAT_C_xOne;
        p_stScale->xZ = MAT_C_xOne;
        break;
    case MAT_C_ucZoom:
    case MAT_C_ucScale:
    case MAT_C_ucRotationZoom:
    case MAT_C_ucRotationScale:
        R3_CopyWord(&p_stScale->xX, &p_stT->stScaleVector.xX);
        R3_CopyWord(&p_stScale->xY, &p_stT->stScaleVector.xY);
        R3_CopyWord(&p_stScale->xZ, &p_stT->stScaleVector.xZ);
        break;
    }
}

/* 0x146fd0 : matrice de rotation d'un quaternion normé (x, y, z, w) ; colonne 3 = (0, 0, 0, 1)
 * EN: rotation matrix of a normalized quaternion (x, y, z, w); column 3 = (0, 0, 0, 1) */
void MAT_fn_vNormQuatToMatrix(MTH4D_tdstMatrix *p_stM, MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ,
                              MTH_tdxReal xW)
{
    MTH_tdxReal x2 = xX + xX, y2 = xY + xY, z2 = xZ + xZ;
    MTH_tdxReal xx = xX * x2, yy = xY * y2, zz = xZ * z2;
    MTH_tdxReal xy = xX * y2, xz = xX * z2, yz = xY * z2;
    MTH_tdxReal wx = xW * x2, wy = xW * y2, wz = xW * z2;

    p_stM->stCol_0.xX = MAT_C_xOne - (yy + zz);
    p_stM->stCol_1.xX = xy + wz;
    p_stM->stCol_2.xX = xz - wy;
    p_stM->stCol_3.xX = MAT_C_xZero;
    p_stM->stCol_0.xY = xy - wz;
    p_stM->stCol_1.xY = MAT_C_xOne - (xx + zz);
    p_stM->stCol_2.xY = yz + wx;
    p_stM->stCol_3.xY = MAT_C_xZero;
    p_stM->stCol_0.xZ = xz + wy;
    p_stM->stCol_1.xZ = yz - wx;
    p_stM->stCol_2.xZ = MAT_C_xOne - (xx + yy);
    p_stM->stCol_3.xZ = MAT_C_xZero;
    p_stM->stCol_0.xW = MAT_C_xZero;
    p_stM->stCol_1.xW = MAT_C_xZero;
    p_stM->stCol_2.xW = MAT_C_xZero;
    p_stM->stCol_3.xW = MAT_C_xOne;
}

/* 0x9ae0 : transformation identité (matrice unité, échelle 1) | EN: identity transform (unit matrix, scale 1) */
void MAT_fn_vSetIdentity(MAT_tdstTransformation *p_stT)
{
    p_stT->eType = MAT_C_ucIdentityMatrix;
    p_stT->stTransformMatrix.stCol_0 = (MTH4D_tdstVector){ MAT_C_xOne, MAT_C_xZero, MAT_C_xZero, MAT_C_xZero };
    p_stT->stTransformMatrix.stCol_1 = (MTH4D_tdstVector){ MAT_C_xZero, MAT_C_xOne, MAT_C_xZero, MAT_C_xZero };
    p_stT->stTransformMatrix.stCol_2 = (MTH4D_tdstVector){ MAT_C_xZero, MAT_C_xZero, MAT_C_xOne, MAT_C_xZero };
    p_stT->stTransformMatrix.stCol_3 = (MTH4D_tdstVector){ MAT_C_xZero, MAT_C_xZero, MAT_C_xZero, MAT_C_xOne };
    p_stT->stScaleVector = (MTH4D_tdstVector){ MAT_C_xOne, MAT_C_xOne, MAT_C_xOne, MAT_C_xOne };
}

/* Écrit la translation (copie des bits) et W = 1 | EN: Writes the translation (bit copy) and W = 1 */
static inline void MAT_fn_vWriteTranslation(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stTranslation)
{
    R3_CopyWord(&MAT_M_Col(p_stT, 3).xX, &p_stTranslation->xX);
    R3_CopyWord(&MAT_M_Col(p_stT, 3).xY, &p_stTranslation->xY);
    R3_CopyWord(&MAT_M_Col(p_stT, 3).xZ, &p_stTranslation->xZ);
    MAT_M_Col(p_stT, 3).xW = MAT_C_xOne;
}

/* 0x1502c0 : impose la translation ; une identité devient une translation
 * EN: sets the translation; an identity becomes a translation */
void MAT_fn_vSetTranslation(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stTranslation)
{
    if (p_stT->eType == MAT_C_ucIdentityMatrix)
        p_stT->eType = MAT_C_ucTranslation;
    MAT_fn_vWriteTranslation(p_stT, p_stTranslation);
}

/* 0x6180 : ajoute une translation (une identité devient une translation)
 * EN: adds a translation (an identity becomes a translation) */
void MAT_fn_vTranslate(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stTranslation)
{
    MTH_tdxReal xX, xY, xZ;

    if (p_stT->eType == MAT_C_ucIdentityMatrix) {
        p_stT->eType = MAT_C_ucTranslation;
        MAT_fn_vWriteTranslation(p_stT, p_stTranslation);
    } else if (p_stT->eType > MAT_C_ucIdentityMatrix && p_stT->eType < MAT_C_ucNbTypes) {
        xX = MAT_M_Col(p_stT, 3).xX + p_stTranslation->xX;
        xY = MAT_M_Col(p_stT, 3).xY + p_stTranslation->xY;
        xZ = MAT_M_Col(p_stT, 3).xZ + p_stTranslation->xZ;
        MAT_M_Col(p_stT, 3).xX = xX;
        MAT_M_Col(p_stT, 3).xY = xY;
        MAT_M_Col(p_stT, 3).xZ = xZ;
    }
}

/* Multiplie le vecteur d'échelle par xZoom (les trois composantes lues d'abord)
 * EN: Multiplies the scale vector by xZoom (the three components read first) */
static inline void MAT_fn_vZoomScaleVector(MAT_tdstTransformation *p_stT, MTH_tdxReal xZoom)
{
    MTH_tdxReal xX = xZoom * p_stT->stScaleVector.xX;
    MTH_tdxReal xY = xZoom * p_stT->stScaleVector.xY;
    MTH_tdxReal xZ = xZoom * p_stT->stScaleVector.xZ;

    p_stT->stScaleVector.xX = xX;
    p_stT->stScaleVector.xY = xY;
    p_stT->stScaleVector.xZ = xZ;
}

/* 0x146d90 : applique un zoom uniforme, sauf s'il vaut 1 à 1e-4 près. Selon le type : identité ou
 * translation → zoom pur ; zoom/échelle → diagonale et vecteur d'échelle ; rotation → rotation + zoom ;
 * rotations zoomées → partie 3x3 multipliée (et vecteur d'échelle, sauf pour l'échelle complexe).
 * EN: applies a uniform zoom, unless it is 1 within 1e-4. According to the type: identity or
 * translation → pure zoom; zoom/scale → diagonal and scale vector; rotation → rotation + zoom;
 * zoomed rotations → 3x3 part multiplied (and scale vector, except for complex scale). */
void MAT_fn_vZoom(MAT_tdstTransformation *p_stT, MTH_tdxReal xZoom)
{
    MTH4D_tdstMatrix *p_stM = &p_stT->stTransformMatrix;

    if (R3_BitsFloat(R3_FloatBits(xZoom - MAT_C_xOne) & 0x7FFFFFFFu) < MAT_C_xZoomEpsilon)
        return;
    switch (p_stT->eType) {
    case MAT_C_ucIdentityMatrix:
    case MAT_C_ucTranslation:
        p_stT->eType = MAT_C_ucZoom;
        p_stM->stCol_2.xZ = xZoom;
        p_stM->stCol_1.xY = xZoom;
        p_stM->stCol_0.xX = xZoom;
        p_stT->stScaleVector.xX = xZoom;
        p_stT->stScaleVector.xY = xZoom;
        p_stT->stScaleVector.xZ = xZoom;
        p_stT->stScaleVector.xW = MAT_C_xOne;
        return;
    case MAT_C_ucZoom:
    case MAT_C_ucScale:
        p_stM->stCol_0.xX = p_stM->stCol_0.xX * xZoom;
        p_stM->stCol_1.xY = p_stM->stCol_1.xY * xZoom;
        p_stM->stCol_2.xZ = p_stM->stCol_2.xZ * xZoom;
        MAT_fn_vZoomScaleVector(p_stT, xZoom);
        return;
    case MAT_C_ucRotation:
        p_stT->eType = MAT_C_ucRotationZoom;
        /* puis comme une rotation zoomée | EN: then like a zoomed rotation */
    case MAT_C_ucRotationZoom:
    case MAT_C_ucRotationScale:
        MAT_fn_vZoomScaleVector(p_stT, xZoom);
        /* puis la partie 3x3 | EN: then the 3x3 part */
    case MAT_C_ucRotationScaleComplex:
        p_stM->stCol_0.xX = p_stM->stCol_0.xX * xZoom;
        p_stM->stCol_0.xY = p_stM->stCol_0.xY * xZoom;
        p_stM->stCol_0.xZ = p_stM->stCol_0.xZ * xZoom;
        p_stM->stCol_1.xX = p_stM->stCol_1.xX * xZoom;
        p_stM->stCol_1.xY = p_stM->stCol_1.xY * xZoom;
        p_stM->stCol_1.xZ = p_stM->stCol_1.xZ * xZoom;
        p_stM->stCol_2.xX = p_stM->stCol_2.xX * xZoom;
        p_stM->stCol_2.xY = p_stM->stCol_2.xY * xZoom;
        p_stM->stCol_2.xZ = p_stM->stCol_2.xZ * xZoom;
        p_stM->stCol_2.xW = MAT_C_xZero;
        p_stM->stCol_1.xW = MAT_C_xZero;
        p_stM->stCol_0.xW = MAT_C_xZero;
        return;
    }
}

/* ---- Fonctions avec appels (vague 2) ---- | EN: ---- Functions with calls (wave 2) ---- */

extern ubiU8 MAT_g_ucModuleId;   /* identifiant du module MAT auprès d'Erm (0xff tant que non attribué)
                                  * EN: identifier of the MAT module with Erm (0xff until assigned) */

/* Erreur signalée pour un type de transformation non géré (code supposé)
 * EN: Error reported for an unhandled transform type (assumed code) */
#define MAT_C_uwErrChannel 4
#define MAT_C_uwErrBadTransformationType 5

/* Signale puis efface aussitôt l'erreur « type de transformation non géré »
 * EN: Reports then immediately clears the "unhandled transform type" error */
static void MAT_fn_vSignalBadType(void)
{
    Erm_fn_v_UpdateLastError(MAT_C_uwErrChannel, MAT_g_ucModuleId, 0, MAT_C_uwErrBadTransformationType, -1,
                             0xff, 0xff, NULL);
    Erm_fn_ClearLastError(0);
}

/* Colonne divisée par une composante d'échelle : (1 / s) × c. La colonne est lue d'abord ; l'échelle est
 * relue après chaque écriture (le vecteur de destination peut la recouvrir).
 * EN: Column divided by a scale component: (1 / s) × c. The column is read first; the scale is
 * reread after each write (the destination vector may overlap it). */
static inline void MAT_fn_vColumnTimesInvScale(MTH3D_tdstVector *p_stDst, MTH4D_tdstVector *p_stCol,
                                               MTH_tdxReal *p_xScale)
{
    MTH_tdxReal xX = p_stCol->xX, xY = p_stCol->xY, xZ = p_stCol->xZ;

    p_stDst->xX = (MAT_C_xOne / *p_xScale) * xX;
    p_stDst->xY = (MAT_C_xOne / *p_xScale) * xY;
    p_stDst->xZ = (MAT_C_xOne / *p_xScale) * xZ;
}

/* Même chose par une vraie division : c / s (MAT_fn_vGetRotationMatrix)
 * EN: Same thing by a true division: c / s (MAT_fn_vGetRotationMatrix) */
static inline void MAT_fn_vColumnDivScale(MTH3D_tdstVector *p_stDst, MTH4D_tdstVector *p_stCol,
                                          MTH_tdxReal *p_xScale)
{
    MTH_tdxReal xX = p_stCol->xX, xY = p_stCol->xY, xZ = p_stCol->xZ;

    p_stDst->xX = xX / *p_xScale;
    p_stDst->xY = xY / *p_xScale;
    p_stDst->xZ = xZ / *p_xScale;
}

/* Copie des bits des trois premières composantes d'une colonne
 * EN: Bit copy of the first three components of a column */
static inline void MAT_fn_vCopyColumn(MTH3D_tdstVector *p_stDst, const void *p_vCol)
{
    const MTH_tdxReal *p_xSrc = (const MTH_tdxReal *)p_vCol;

    R3_CopyWord(&p_stDst->xX, &p_xSrc[0]);
    R3_CopyWord(&p_stDst->xY, &p_xSrc[1]);
    R3_CopyWord(&p_stDst->xZ, &p_xSrc[2]);
}

static inline void MAT_fn_vSetVector(MTH3D_tdstVector *p_stDst, MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ)
{
    p_stDst->xX = xX;
    p_stDst->xY = xY;
    p_stDst->xZ = xZ;
}

/* Les types 6 et 7 (rotation avec zoom ou échelle) gardent l'échelle dans les colonnes ; le type 8 n'est
 * pas géré par I et K (erreur, puis vecteur unité), alors que J, les trois vecteurs et la matrice lisent le
 * vecteur d'échelle comme un quaternion. Types hors de 1 … 8 : destination inchangée.
 * EN: Types 6 and 7 (rotation with zoom or scale) keep the scale in the columns; type 8 is not
 * handled by I and K (error, then unit vector), whereas J, the three vectors and the matrix read the
 * scale vector like a quaternion. Types outside 1 … 8: destination unchanged. */

/* 0x144340 : premier vecteur de la base de rotation | EN: first vector of the rotation basis */
void MAT_fn_vGetRotationVectorBaseI(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stI)
{
    switch (p_stT->eType) {
    case MAT_C_ucIdentityMatrix:
    case MAT_C_ucTranslation:
    case MAT_C_ucZoom:
    case MAT_C_ucScale:
        MAT_fn_vSetVector(p_stI, MAT_C_xOne, MAT_C_xZero, MAT_C_xZero);
        break;
    case MAT_C_ucRotation:
        MAT_fn_vCopyColumn(p_stI, &MAT_M_Col(p_stT, 0));
        break;
    case MAT_C_ucRotationZoom:
    case MAT_C_ucRotationScale:
        MAT_fn_vColumnTimesInvScale(p_stI, &MAT_M_Col(p_stT, 0), &p_stT->stScaleVector.xX);
        break;
    case MAT_C_ucRotationScaleComplex:
        MAT_fn_vSignalBadType();
        MAT_fn_vSetVector(p_stI, MAT_C_xOne, MAT_C_xZero, MAT_C_xZero);
        break;
    }
}

/* 0x1441d0 : deuxième vecteur de la base de rotation | EN: second vector of the rotation basis */
void MAT_fn_vGetRotationVectorBaseJ(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stJ)
{
    MTH4D_tdstMatrix stQuatMatrix;

    switch (p_stT->eType) {
    case MAT_C_ucIdentityMatrix:
    case MAT_C_ucTranslation:
    case MAT_C_ucZoom:
    case MAT_C_ucScale:
        MAT_fn_vSetVector(p_stJ, MAT_C_xZero, MAT_C_xOne, MAT_C_xZero);
        break;
    case MAT_C_ucRotation:
        MAT_fn_vCopyColumn(p_stJ, &MAT_M_Col(p_stT, 1));
        break;
    case MAT_C_ucRotationZoom:
    case MAT_C_ucRotationScale:
        MAT_fn_vColumnTimesInvScale(p_stJ, &MAT_M_Col(p_stT, 1), &p_stT->stScaleVector.xY);
        break;
    case MAT_C_ucRotationScaleComplex:
        MAT_fn_vQuatToMatrix(&stQuatMatrix, p_stT->stScaleVector.xX, p_stT->stScaleVector.xY,
                             p_stT->stScaleVector.xZ, p_stT->stScaleVector.xW);
        MAT_fn_vCopyColumn(p_stJ, &stQuatMatrix.stCol_1);
        break;
    }
}

/* 0x144050 : troisième vecteur de la base de rotation | EN: third vector of the rotation basis */
void MAT_fn_vGetRotationVectorBaseK(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stK)
{
    switch (p_stT->eType) {
    case MAT_C_ucIdentityMatrix:
    case MAT_C_ucTranslation:
    case MAT_C_ucZoom:
    case MAT_C_ucScale:
        MAT_fn_vSetVector(p_stK, MAT_C_xZero, MAT_C_xZero, MAT_C_xOne);
        break;
    case MAT_C_ucRotation:
        MAT_fn_vCopyColumn(p_stK, &MAT_M_Col(p_stT, 2));
        break;
    case MAT_C_ucRotationZoom:
    case MAT_C_ucRotationScale:
        MAT_fn_vColumnTimesInvScale(p_stK, &MAT_M_Col(p_stT, 2), &p_stT->stScaleVector.xZ);
        break;
    case MAT_C_ucRotationScaleComplex:
        MAT_fn_vSignalBadType();
        MAT_fn_vSetVector(p_stK, MAT_C_xZero, MAT_C_xZero, MAT_C_xOne);
        break;
    }
}

/* 0x1444c0 : les trois vecteurs de la base de rotation | EN: the three vectors of the rotation basis */
void MAT_fn_vGetRotationVectors(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ,
                                MTH3D_tdstVector *p_stK)
{
    MTH4D_tdstMatrix stQuatMatrix;

    switch (p_stT->eType) {
    case MAT_C_ucIdentityMatrix:
    case MAT_C_ucTranslation:
    case MAT_C_ucZoom:
    case MAT_C_ucScale:
        MAT_fn_vSetVector(p_stI, MAT_C_xOne, MAT_C_xZero, MAT_C_xZero);
        MAT_fn_vSetVector(p_stJ, MAT_C_xZero, MAT_C_xOne, MAT_C_xZero);
        MAT_fn_vSetVector(p_stK, MAT_C_xZero, MAT_C_xZero, MAT_C_xOne);
        break;
    case MAT_C_ucRotation:
        MAT_fn_vCopyColumn(p_stI, &MAT_M_Col(p_stT, 0));
        MAT_fn_vCopyColumn(p_stJ, &MAT_M_Col(p_stT, 1));
        MAT_fn_vCopyColumn(p_stK, &MAT_M_Col(p_stT, 2));
        break;
    case MAT_C_ucRotationZoom:
    case MAT_C_ucRotationScale:
        MAT_fn_vColumnTimesInvScale(p_stI, &MAT_M_Col(p_stT, 0), &p_stT->stScaleVector.xX);
        MAT_fn_vColumnTimesInvScale(p_stJ, &MAT_M_Col(p_stT, 1), &p_stT->stScaleVector.xY);
        MAT_fn_vColumnTimesInvScale(p_stK, &MAT_M_Col(p_stT, 2), &p_stT->stScaleVector.xZ);
        break;
    case MAT_C_ucRotationScaleComplex:
        MAT_fn_vQuatToMatrix(&stQuatMatrix, p_stT->stScaleVector.xX, p_stT->stScaleVector.xY,
                             p_stT->stScaleVector.xZ, p_stT->stScaleVector.xW);
        MAT_fn_vCopyColumn(p_stI, &stQuatMatrix.stCol_0);
        MAT_fn_vCopyColumn(p_stJ, &stQuatMatrix.stCol_1);
        MAT_fn_vCopyColumn(p_stK, &stQuatMatrix.stCol_2);
        break;
    }
}

/* 0x144760 : matrice de rotation 3x3 (colonnes I, J, K) | EN: 3x3 rotation matrix (columns I, J, K) */
void MAT_fn_vGetRotationMatrix(MAT_tdstTransformation *p_stT, MTH3D_tdstMatrix *p_stRotation)
{
    MTH4D_tdstMatrix stQuatMatrix;

    switch (p_stT->eType) {
    case MAT_C_ucIdentityMatrix:
    case MAT_C_ucTranslation:
    case MAT_C_ucZoom:
    case MAT_C_ucScale:
        MAT_fn_vSetVector(&p_stRotation->stCol_0, MAT_C_xOne, MAT_C_xZero, MAT_C_xZero);
        MAT_fn_vSetVector(&p_stRotation->stCol_1, MAT_C_xZero, MAT_C_xOne, MAT_C_xZero);
        MAT_fn_vSetVector(&p_stRotation->stCol_2, MAT_C_xZero, MAT_C_xZero, MAT_C_xOne);
        break;
    case MAT_C_ucRotation:
        MAT_fn_vCopyColumn(&p_stRotation->stCol_0, &MAT_M_Col(p_stT, 0));
        MAT_fn_vCopyColumn(&p_stRotation->stCol_1, &MAT_M_Col(p_stT, 1));
        MAT_fn_vCopyColumn(&p_stRotation->stCol_2, &MAT_M_Col(p_stT, 2));
        break;
    case MAT_C_ucRotationZoom:
    case MAT_C_ucRotationScale:
        MAT_fn_vColumnDivScale(&p_stRotation->stCol_0, &MAT_M_Col(p_stT, 0), &p_stT->stScaleVector.xX);
        MAT_fn_vColumnDivScale(&p_stRotation->stCol_1, &MAT_M_Col(p_stT, 1), &p_stT->stScaleVector.xY);
        MAT_fn_vColumnDivScale(&p_stRotation->stCol_2, &MAT_M_Col(p_stT, 2), &p_stT->stScaleVector.xZ);
        break;
    case MAT_C_ucRotationScaleComplex:
        MAT_fn_vQuatToMatrix(&stQuatMatrix, p_stT->stScaleVector.xX, p_stT->stScaleVector.xY,
                             p_stT->stScaleVector.xZ, p_stT->stScaleVector.xW);
        MAT_fn_vCopyColumn(&p_stRotation->stCol_0, &stQuatMatrix.stCol_0);
        MAT_fn_vCopyColumn(&p_stRotation->stCol_1, &stQuatMatrix.stCol_1);
        MAT_fn_vCopyColumn(&p_stRotation->stCol_2, &stQuatMatrix.stCol_2);
        break;
    }
}

/* 0x9b90 : premier appel : obtient l'identifiant d'erreurs du module
 * EN: first call: obtains the module's error identifier */
void MAT_fn_vFirstInit(void)
{
    if (MAT_g_ucModuleId == 0xff)
        MAT_g_ucModuleId = Erm_fn_ucInitErrMsg();
}

/* 0x143070 : transformation de rotation d'après un quaternion normé (x, y, z, w), échelle 1
 * EN: rotation transform from a normalized quaternion (x, y, z, w), scale 1 */
void MAT_fn_vInitTransformationWithNormQuaternion(MAT_tdstTransformation *p_stT, MTH_tdxReal *a4_xQuat)
{
    p_stT->eType = MAT_C_ucRotation;
    p_stT->stScaleVector.xX = MAT_C_xOne;
    p_stT->stScaleVector.xY = MAT_C_xOne;
    p_stT->stScaleVector.xZ = MAT_C_xOne;
    p_stT->stScaleVector.xW = MAT_C_xOne;
    MAT_fn_vNormQuatToMatrix(&p_stT->stTransformMatrix, a4_xQuat[0], a4_xQuat[1], a4_xQuat[2], a4_xQuat[3]);
}

/* 0x58c0 : transformation d'après une matrice 3x3 et une translation ; le type est ensuite deviné. Les W des
 * trois premières colonnes valent 1 (sic), et W de la translation est écrit deux fois, comme l'original.
 * EN: transform from a 3x3 matrix and a translation; the type is then guessed. The W of the
 * first three columns are 1 (sic), and the translation's W is written twice, like the original. */
void MAT_fn_vInitTransformation(MAT_tdstTransformation *p_stT, MTH3D_tdstMatrix *p_stMatrix,
                                MTH3D_tdstVector *p_stTranslation)
{
    MAT_fn_vCopyColumn((MTH3D_tdstVector *)&MAT_M_Col(p_stT, 0), &p_stMatrix->stCol_0);
    MAT_M_Col(p_stT, 0).xW = MAT_C_xOne;
    MAT_fn_vCopyColumn((MTH3D_tdstVector *)&MAT_M_Col(p_stT, 1), &p_stMatrix->stCol_1);
    MAT_M_Col(p_stT, 1).xW = MAT_C_xOne;
    MAT_fn_vCopyColumn((MTH3D_tdstVector *)&MAT_M_Col(p_stT, 2), &p_stMatrix->stCol_2);
    MAT_M_Col(p_stT, 2).xW = MAT_C_xOne;
    MAT_M_Col(p_stT, 3) = (MTH4D_tdstVector){ MAT_C_xZero, MAT_C_xZero, MAT_C_xZero, MAT_C_xOne };
    MAT_fn_vWriteTranslation(p_stT, p_stTranslation);
    MAT_fn_vGuessTransformationType(p_stT);
}

/* |x| par le bit de signe (l'original passe par la mémoire)
 * EN: |x| by the sign bit (the original goes through memory) */
static inline MTH_tdxReal MAT_M_xAbsBits(MTH_tdxReal x)
{
    return R3_BitsFloat(R3_FloatBits(x) & 0x7FFFFFFFu);
}

/* |a - b| < xEps (faux pour un NaN) | EN: |a - b| < xEps (false for a NaN) */
static inline ACP_tdxBool MAT_M_bClose(MTH_tdxReal xA, MTH_tdxReal xB, MTH_tdxReal xEps)
{
    return MAT_M_xAbsBits(xA - xB) < xEps;
}

/* 0x4f20 : deux transformations sont-elles égales à xEps près ? Même type exigé ; puis selon le type :
 * identité : oui ; translation : translations ; zoom/échelle : échelles puis translations ; rotations : les
 * seize termes de la matrice (pas l'échelle). Les comparaisons croisées (x de A avec z de B) sont celles de
 * l'original.
 * EN: are two transforms equal within xEps? Same type required; then according to the type:
 * identity: yes; translation: translations; zoom/scale: scales then translations; rotations: the
 * sixteen terms of the matrix (not the scale). The crossed comparisons (x of A with z of B) are those of
 * the original. */
ACP_tdxBool MAT_fn_bAreEquivalentWithEps(MAT_tdstTransformation *p_stA, MAT_tdstTransformation *p_stB,
                                         MTH_tdxReal xEps)
{
    ubiS32 eType = p_stA->eType;
    ACP_tdxBool bSame;

    if (eType != p_stB->eType)
        return 0;
    switch (eType) {
    case MAT_C_ucIdentityMatrix:
        return 1;
    case MAT_C_ucZoom:
    case MAT_C_ucScale:
        bSame = 0;
        if (MAT_M_bClose(p_stA->stScaleVector.xX, p_stB->stScaleVector.xX, xEps)
            && MAT_M_bClose(p_stA->stScaleVector.xY, p_stB->stScaleVector.xY, xEps)
            && MAT_M_bClose(p_stA->stScaleVector.xX, p_stB->stScaleVector.xZ, xEps))
            bSame = 1;
        if (!bSame)
            return 0;
        /* puis les translations | EN: then the translations */
    case MAT_C_ucTranslation:
        return MAT_M_bClose(MAT_M_Col(p_stA, 3).xX, MAT_M_Col(p_stB, 3).xX, xEps)
               && MAT_M_bClose(MAT_M_Col(p_stA, 3).xY, MAT_M_Col(p_stB, 3).xY, xEps)
               && MAT_M_bClose(MAT_M_Col(p_stA, 3).xX, MAT_M_Col(p_stB, 3).xZ, xEps);
    case MAT_C_ucRotation:
    case MAT_C_ucRotationZoom:
    case MAT_C_ucRotationScale:
    case MAT_C_ucRotationScaleComplex: {
        MTH_tdxReal *a_xA = &MAT_M_Col(p_stA, 0).xX;
        MTH_tdxReal *a_xB = &MAT_M_Col(p_stB, 0).xX;
        int i;

        for (i = 0; i < 16; i++) {
            if (!(MTH_M_xAbs(a_xA[i] - a_xB[i]) < xEps))
                return 0;
        }
        return 1;
    }
    default:
        return 0;
    }
}

/* 0x143440 : les rotations des deux transformations sont-elles égales ? L'échelle est d'abord retirée (copie)
 * de celle qui en a une ; dans ce cas la comparaison se fait à 1e-4 près.
 * EN: are the rotations of the two transforms equal? The scale is first removed (copy)
 * from the one that has one; in that case the comparison is within 1e-4. */
ACP_tdxBool MAT_fn_bAreRotationEquivalent(MAT_tdstTransformation *p_stA, MAT_tdstTransformation *p_stB)
{
    MAT_tdstTransformation stA, stB;
    ACP_tdxBool bScaleRemoved = 0;

    if (MAT_fn_bHasScale(p_stA)) {
        MAT_fn_vRemoveScale(&stA, p_stA);
        p_stA = &stA;
        bScaleRemoved = 1;
    }
    if (MAT_fn_bHasScale(p_stB)) {
        MAT_fn_vRemoveScale(&stB, p_stB);
        p_stB = &stB;
        bScaleRemoved = 1;
    }
    if (bScaleRemoved)
        return MAT_fn_bAreEquivalentWithEps(p_stA, p_stB, MAT_C_xZoomEpsilon);
    return MAT_fn_bAreEquivalent(p_stA, p_stB);
}

/* Multiplie les trois premiers termes de la colonne par xS, puis écrit W = xW
 * EN: Multiplies the first three terms of the column by xS, then writes W = xW */
static inline void MAT_fn_vScaleColumn(MTH4D_tdstVector *p_stCol, MTH_tdxReal xS, MTH_tdxReal xW)
{
    p_stCol->xX = p_stCol->xX * xS;
    p_stCol->xY = p_stCol->xY * xS;
    p_stCol->xZ = p_stCol->xZ * xS;
    p_stCol->xW = xW;
}

/* 0x146b20 : applique une échelle (sx, sy, sz). Presque uniforme (à 1e-4 près) : zoom de sx. Sinon selon le
 * type : identité/translation -> échelle (diagonale = s) ; zoom -> échelle ; échelle : diagonale × s ;
 * rotation (+ zoom) -> rotation + échelle ; avec une rotation, le vecteur d'échelle et les colonnes sont
 * multipliés (W des colonnes écrit à 1 puis à 0, comme l'original).
 * EN: applies a scale (sx, sy, sz). Almost uniform (within 1e-4): zoom by sx. Otherwise according to the
 * type: identity/translation -> scale (diagonal = s); zoom -> scale; scale: diagonal × s;
 * rotation (+ zoom) -> rotation + scale; with a rotation, the scale vector and the columns are
 * multiplied (W of the columns written to 1 then to 0, like the original). */
void MAT_fn_vScale(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stScale)
{
    MTH_tdxReal xSx = p_stScale->xX;

    if (MAT_M_bClose(xSx, p_stScale->xY, MAT_C_xZoomEpsilon) && MAT_M_bClose(xSx, p_stScale->xZ, MAT_C_xZoomEpsilon)) {
        MAT_fn_vZoom(p_stT, p_stScale->xX);
        return;
    }
    switch (p_stT->eType) {
    case MAT_C_ucIdentityMatrix:
    case MAT_C_ucTranslation:
        p_stT->eType = MAT_C_ucScale;
        MAT_M_Col(p_stT, 0).xX = p_stScale->xX;
        MAT_M_Col(p_stT, 1).xY = p_stScale->xY;
        MAT_M_Col(p_stT, 2).xZ = p_stScale->xZ;
        R3_CopyWord(&p_stT->stScaleVector.xX, &p_stScale->xX);
        R3_CopyWord(&p_stT->stScaleVector.xY, &p_stScale->xY);
        R3_CopyWord(&p_stT->stScaleVector.xZ, &p_stScale->xZ);
        break;
    case MAT_C_ucZoom:
        p_stT->eType = MAT_C_ucScale;
        /* puis comme une échelle | EN: then like a scale */
    case MAT_C_ucScale:
        MAT_M_Col(p_stT, 0).xX = MAT_M_Col(p_stT, 0).xX * p_stScale->xX;
        MAT_M_Col(p_stT, 1).xY = MAT_M_Col(p_stT, 1).xY * p_stScale->xY;
        MAT_M_Col(p_stT, 2).xZ = MAT_M_Col(p_stT, 2).xZ * p_stScale->xZ;
        break;
    case MAT_C_ucRotation:
    case MAT_C_ucRotationZoom:
        p_stT->eType = MAT_C_ucRotationScale;
        /* puis comme une rotation + échelle | EN: then like a rotation + scale */
    case MAT_C_ucRotationScale: {
        MTH_tdxReal xX = p_stT->stScaleVector.xX * p_stScale->xX;
        MTH_tdxReal xY = p_stT->stScaleVector.xY * p_stScale->xY;
        MTH_tdxReal xZ = p_stT->stScaleVector.xZ * p_stScale->xZ;

        p_stT->stScaleVector.xX = xX;
        p_stT->stScaleVector.xY = xY;
        p_stT->stScaleVector.xZ = xZ;
    }
        /* puis comme une rotation + échelle quelconque | EN: then like a rotation + arbitrary scale */
    case MAT_C_ucRotationScaleComplex:
        MAT_fn_vScaleColumn(&MAT_M_Col(p_stT, 0), p_stScale->xX, MAT_C_xOne);
        MAT_fn_vScaleColumn(&MAT_M_Col(p_stT, 1), p_stScale->xY, MAT_C_xOne);
        MAT_fn_vScaleColumn(&MAT_M_Col(p_stT, 2), p_stScale->xZ, MAT_C_xOne);
        MAT_M_Col(p_stT, 2).xW = MAT_C_xZero;
        MAT_M_Col(p_stT, 1).xW = MAT_C_xZero;
        MAT_M_Col(p_stT, 0).xW = MAT_C_xZero;
        break;
    }
}

/* Composante d'un produit matrice 3x3 × vecteur : c0 x + c1 y + c2 z, fusions de l'original
 * (c2 z + (c0 x + c1 y), en deux fmadds)
 * EN: Component of a 3x3 matrix × vector product: c0 x + c1 y + c2 z, fusions of the original
 * (c2 z + (c0 x + c1 y), in two fmadds) */
static inline MTH_tdxReal MAT_M_xRotRow(MTH_tdxReal xC0, MTH_tdxReal xC1, MTH_tdxReal xC2, MTH3D_tdstVector *p_stV)
{
    return R3_FMA(xC2, p_stV->xZ, R3_FMA(xC0, p_stV->xX, xC1 * p_stV->xY));
}

/* dst = [c0 c1 c2] × v, composante par composante ; la matrice et v sont relus après chaque écriture
 * EN: dst = [c0 c1 c2] × v, component by component; the matrix and v are reread after each write */
static void MAT_fn_vMulRotation(MTH3D_tdstVector *p_stDst, MTH4D_tdstMatrix *p_stM, MTH3D_tdstVector *p_stV)
{
    p_stDst->xX = MAT_M_xRotRow(p_stM->stCol_0.xX, p_stM->stCol_1.xX, p_stM->stCol_2.xX, p_stV);
    p_stDst->xY = MAT_M_xRotRow(p_stM->stCol_0.xY, p_stM->stCol_1.xY, p_stM->stCol_2.xY, p_stV);
    p_stDst->xZ = MAT_M_xRotRow(p_stM->stCol_0.xZ, p_stM->stCol_1.xZ, p_stM->stCol_2.xZ, p_stV);
}

/* Même produit ; si la destination est la source, celle-ci est d'abord copiée
 * EN: Same product; if the destination is the source, the latter is first copied */
static void MAT_fn_vMulRotationSafe(MTH3D_tdstVector *p_stDst, MTH4D_tdstMatrix *p_stM, MTH3D_tdstVector *p_stSrc)
{
    MTH3D_tdstVector stCopy;

    if (p_stSrc == p_stDst) {
        MAT_fn_vCopyColumn(&stCopy, p_stSrc);
        p_stSrc = &stCopy;
    }
    MAT_fn_vMulRotation(p_stDst, p_stM, p_stSrc);
}

/* 0x9260 : applique la rotation seule (sans échelle ni translation) à un vecteur
 * EN: applies the rotation only (without scale or translation) to a vector */
void MAT_fn_vRotateVector(MTH3D_tdstVector *p_stDst, MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stSrc)
{
    MAT_tdstTransformation stNoScale;
    MTH4D_tdstMatrix stQuatMatrix;

    switch (p_stT->eType) {
    case MAT_C_ucIdentityMatrix:
    case MAT_C_ucTranslation:
    case MAT_C_ucZoom:
    case MAT_C_ucScale:
        if (p_stDst != p_stSrc)
            MAT_fn_vCopyColumn(p_stDst, p_stSrc);
        break;
    case MAT_C_ucRotation:
        MAT_fn_vMulRotationSafe(p_stDst, &p_stT->stTransformMatrix, p_stSrc);
        break;
    case MAT_C_ucRotationZoom:
    case MAT_C_ucRotationScale:
        MAT_fn_vRemoveScale(&stNoScale, p_stT);
        MAT_fn_vMulRotationSafe(p_stDst, &stNoScale.stTransformMatrix, p_stSrc);
        break;
    case MAT_C_ucRotationScaleComplex:
        MAT_fn_vQuatToMatrix(&stQuatMatrix, p_stT->stScaleVector.xX, p_stT->stScaleVector.xY,
                             p_stT->stScaleVector.xZ, p_stT->stScaleVector.xW);
        MAT_fn_vMulRotationSafe(p_stDst, &stQuatMatrix, p_stSrc);
        break;
    }
}

/* Terme (Q S) · q de MAT_fn_vInitTransformationWithNonDiagonalScale : v.z q.z + (v.x q.x + v.y q.y)
 * EN: Term (Q S) · q of MAT_fn_vInitTransformationWithNonDiagonalScale: v.z q.z + (v.x q.x + v.y q.y) */
static inline MTH_tdxReal MAT_M_xDotFma(MTH3D_tdstVector *p_stV, MTH4D_tdstVector *p_stQ)
{
    return R3_FMA(p_stV->xZ, p_stQ->xZ, R3_FMA(p_stV->xX, p_stQ->xX, p_stV->xY * p_stQ->xY));
}

/* 0x143130 : transformation « rotation + échelle quelconque » : la rotation R du quaternion q (x, y, z, w)
 * et l'échelle S = diag(sx, sy, sz) donnent la matrice R S Rᵀ … terme (i, j) = (ligne j de R S) · (colonne i
 * de R) ; translation nulle ; le quaternion est gardé dans le vecteur d'échelle (type 8).
 * EN: "rotation + arbitrary scale" transform: the rotation R of quaternion q (x, y, z, w)
 * and the scale S = diag(sx, sy, sz) give the matrix R S Rᵀ … term (i, j) = (row j of R S) · (column i
 * of R); zero translation; the quaternion is kept in the scale vector (type 8). */
void MAT_fn_vInitTransformationWithNonDiagonalScale(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stScale,
                                                    MTH_tdxReal *a4_xQuat)
{
    MTH4D_tdstVector stScale;
    MTH4D_tdstMatrix stR;
    MTH3D_tdstVector a3_stRS[3];   /* lignes de R S | EN: rows of R S */
    MTH_tdxReal xQx, xQy, xQz, xQw;
    int i;

    R3_CopyWord(&stScale.xX, &p_stScale->xX);
    R3_CopyWord(&stScale.xY, &p_stScale->xY);
    R3_CopyWord(&stScale.xZ, &p_stScale->xZ);
    stScale.xW = MAT_C_xOne;
    MAT_fn_vQuatToMatrix(&stR, a4_xQuat[0], a4_xQuat[1], a4_xQuat[2], a4_xQuat[3]);
    a3_stRS[0] = (MTH3D_tdstVector){ stR.stCol_0.xX * stScale.xX, stR.stCol_0.xY * stScale.xY,
                                     stR.stCol_0.xZ * stScale.xZ };
    a3_stRS[1] = (MTH3D_tdstVector){ stR.stCol_1.xX * stScale.xX, stR.stCol_1.xY * stScale.xY,
                                     stR.stCol_1.xZ * stScale.xZ };
    a3_stRS[2] = (MTH3D_tdstVector){ stR.stCol_2.xX * stScale.xX, stR.stCol_2.xY * stScale.xY,
                                     stR.stCol_2.xZ * stScale.xZ };
    for (i = 0; i < 3; i++) {
        MTH4D_tdstVector *p_stQ = &(&stR.stCol_0)[i];
        MTH4D_tdstVector *p_stDst = &(&MAT_M_Col(p_stT, 0))[i];

        p_stDst->xX = MAT_M_xDotFma(&a3_stRS[0], p_stQ);
        p_stDst->xY = MAT_M_xDotFma(&a3_stRS[1], p_stQ);
        p_stDst->xZ = MAT_M_xDotFma(&a3_stRS[2], p_stQ);
    }
    MAT_M_Col(p_stT, 2).xW = MAT_C_xZero;
    MAT_M_Col(p_stT, 1).xW = MAT_C_xZero;
    MAT_M_Col(p_stT, 0).xW = MAT_C_xZero;
    MAT_M_Col(p_stT, 3) = (MTH4D_tdstVector){ MAT_C_xZero, MAT_C_xZero, MAT_C_xZero, MAT_C_xOne };
    p_stT->eType = MAT_C_ucRotationScaleComplex;
    xQw = a4_xQuat[3];
    xQz = a4_xQuat[2];
    xQy = a4_xQuat[1];
    xQx = a4_xQuat[0];
    p_stT->stScaleVector.xX = xQx;
    p_stT->stScaleVector.xY = xQy;
    p_stT->stScaleVector.xZ = xQz;
    p_stT->stScaleVector.xW = xQw;
}

/* ======================================================================================================
 * Vague 4 : fonctions qui appellent la bibliothèque C (sqrt, sin, cos) ou BlockMoveData.
 * ======================================================================================================
 * EN: ======================================================================================================
 * Wave 4: functions that call the C library (sqrt, sin, cos) or BlockMoveData.
 * ====================================================================================================== */

#define MAT_C_xHalf 0.5f
#define MAT_C_xSqrt2 1.4142135381698608f /* facteur appliqué par MAT_fn_xGetMaxScale (type 8)
                                          * EN: factor applied by MAT_fn_xGetMaxScale (type 8) */

/* Inverse de la racine carrée comme CodeWarrior l'écrit en ligne : estimation (frsqrte) puis deux itérations
 * de Newton. L'estimation du 7447A n'est pas reproduite : le banc (Unicorn) rend 1 / sqrt exact (voir ai_fn2).
 * EN: Inverse of the square root as CodeWarrior writes it inline: estimate (frsqrte) then two Newton
 * iterations. The 7447A estimate is not reproduced: the test bench (Unicorn) returns exact 1 / sqrt (see
 * ai_fn2). */
static MTH_tdxReal MAT_fn_xInvSqrt(MTH_tdxReal xSq)
{
    MTH_tdxReal xEst = (MTH_tdxReal)(1.0 / sqrt((double)xSq));
    MTH_tdxReal xT, xHalfEst;

    xT = xSq * xEst;
    xHalfEst = MAT_C_xHalf * xEst;
    xT = -R3_FMS(xEst, xT, MAT_C_xOne);
    xEst = R3_FMA(xHalfEst, xT, xEst);
    xT = xSq * xEst;
    xHalfEst = MAT_C_xHalf * xEst;
    xT = -R3_FMS(xEst, xT, MAT_C_xOne);
    return R3_FMA(xHalfEst, xT, xEst);
}

/* 0x1a5030 : copie d'une transformation (BlockMoveData de 0x54 octets) ; nom non décoré dans l'original
 * EN: copy of a transform (BlockMoveData of 0x54 bytes); undecorated name in the original */
void MAT_fn_vCopy(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc)
{
    R3_MemMove(p_stDst, p_stSrc, sizeof(MAT_tdstTransformation));
}

/* 0x145d50 : échelle selon X. Identité, translation, rotation : 1 ; zoom, échelle : composante X du vecteur
 * d'échelle ; types avec rotation et échelle : norme de la première ligne de la matrice ; type invalide : 0.
 * EN: scale along X. Identity, translation, rotation: 1; zoom, scale: X component of the scale
 * vector; types with rotation and scale: norm of the first row of the matrix; invalid type: 0. */
MTH_tdxReal MAT_fn_xGetXScale(MAT_tdstTransformation *p_stT)
{
    MTH4D_tdstMatrix *p_stM = &p_stT->stTransformMatrix;

    switch (p_stT->eType) {
    case MAT_C_ucIdentityMatrix:
    case MAT_C_ucTranslation:
    case MAT_C_ucRotation:
        return MAT_C_xOne;
    case MAT_C_ucZoom:
    case MAT_C_ucScale:
        return p_stT->stScaleVector.xX;
    case MAT_C_ucRotationZoom:
    case MAT_C_ucRotationScale:
    case MAT_C_ucRotationScaleComplex:
        return (MTH_tdxReal)sqrt((double)(p_stM->stCol_2.xX * p_stM->stCol_2.xX
                                          + (p_stM->stCol_0.xX * p_stM->stCol_0.xX
                                             + p_stM->stCol_1.xX * p_stM->stCol_1.xX)));
    default:
        return MAT_C_xZero;
    }
}

/* Plus grand de deux flottants comme fsel (a - b >= 0 ? a : b ; NaN : b)
 * EN: Larger of two floats like fsel (a - b >= 0 ? a : b; NaN: b) */
static MTH_tdxReal MAT_fn_xSelMax(MTH_tdxReal xA, MTH_tdxReal xB)
{
    return (xA - xB >= MAT_C_xZero) ? xA : xB;
}

/* 0x145e30 : plus grande échelle. Identité, translation, rotation : 1 ; zoom : X ; échelle : plus grande
 * composante ; type 8 : plus grande norme de colonne, multipliée par racine de 2 ; type invalide : 0.
 * EN: largest scale. Identity, translation, rotation: 1; zoom: X; scale: largest
 * component; type 8: largest column norm, multiplied by the square root of 2; invalid type: 0. */
MTH_tdxReal MAT_fn_xGetMaxScale(MAT_tdstTransformation *p_stT)
{
    MTH4D_tdstMatrix *p_stM = &p_stT->stTransformMatrix;
    MTH_tdxReal xSq0, xSq1, xSq2, xMax;

    switch (p_stT->eType) {
    case MAT_C_ucIdentityMatrix:
    case MAT_C_ucTranslation:
    case MAT_C_ucRotation:
        return MAT_C_xOne;
    case MAT_C_ucZoom:
    case MAT_C_ucRotationZoom:
        return p_stT->stScaleVector.xX;
    case MAT_C_ucScale:
    case MAT_C_ucRotationScale:
        return MAT_fn_xSelMax(p_stT->stScaleVector.xZ,
                              MAT_fn_xSelMax(p_stT->stScaleVector.xY, p_stT->stScaleVector.xX));
    case MAT_C_ucRotationScaleComplex:
        xSq0 = p_stM->stCol_0.xZ * p_stM->stCol_0.xZ
               + (p_stM->stCol_0.xX * p_stM->stCol_0.xX + p_stM->stCol_0.xY * p_stM->stCol_0.xY);
        xSq1 = p_stM->stCol_1.xZ * p_stM->stCol_1.xZ
               + (p_stM->stCol_1.xX * p_stM->stCol_1.xX + p_stM->stCol_1.xY * p_stM->stCol_1.xY);
        xSq2 = p_stM->stCol_2.xZ * p_stM->stCol_2.xZ
               + (p_stM->stCol_2.xX * p_stM->stCol_2.xX + p_stM->stCol_2.xY * p_stM->stCol_2.xY);
        xMax = MAT_fn_xSelMax(xSq2, MAT_fn_xSelMax(xSq1, xSq0));
        /* racine carrée en ligne (x * 1/racine(x)), sauf pour 0 et 1
         * EN: inline square root (x * 1/sqrt(x)), except for 0 and 1 */
        if (!(xMax == MAT_C_xZero) && !(xMax == MAT_C_xOne))
            xMax = xMax * MAT_fn_xInvSqrt(xMax);
        return xMax * MAT_C_xSqrt2;
    default:
        return MAT_C_xZero;
    }
}

/* 0x144990 : rotation pure d'angle xAngle autour de Z (translation nulle, échelle 1)
 * EN: pure rotation of angle xAngle around Z (zero translation, scale 1) */
void MAT_fn_vSetZRotation(MAT_tdstTransformation *p_stT, MTH_tdxReal xAngle)
{
    MTH_tdxReal xSin = (MTH_tdxReal)sin((double)xAngle);
    MTH_tdxReal xCos = (MTH_tdxReal)cos((double)xAngle);

    p_stT->eType = MAT_C_ucRotation;
    MAT_M_Col(p_stT, 0) = (MTH4D_tdstVector){ xCos, xSin, MAT_C_xZero, MAT_C_xZero };
    MAT_M_Col(p_stT, 1) = (MTH4D_tdstVector){ -xSin, xCos, MAT_C_xZero, MAT_C_xZero };
    MAT_M_Col(p_stT, 2) = (MTH4D_tdstVector){ MAT_C_xZero, MAT_C_xZero, MAT_C_xOne, MAT_C_xZero };
    MAT_M_Col(p_stT, 3) = (MTH4D_tdstVector){ MAT_C_xZero, MAT_C_xZero, MAT_C_xZero, MAT_C_xOne };
    p_stT->stScaleVector = (MTH4D_tdstVector){ MAT_C_xOne, MAT_C_xOne, MAT_C_xOne, MAT_C_xOne };
}

/* 0x144ab0 : rotation pure d'angle xAngle autour de X (translation nulle, échelle 1)
 * EN: pure rotation of angle xAngle around X (zero translation, scale 1) */
void MAT_fn_vSetXRotation(MAT_tdstTransformation *p_stT, MTH_tdxReal xAngle)
{
    MTH_tdxReal xSin = (MTH_tdxReal)sin((double)xAngle);
    MTH_tdxReal xCos = (MTH_tdxReal)cos((double)xAngle);

    p_stT->eType = MAT_C_ucRotation;
    MAT_M_Col(p_stT, 0) = (MTH4D_tdstVector){ MAT_C_xOne, MAT_C_xZero, MAT_C_xZero, MAT_C_xZero };
    MAT_M_Col(p_stT, 1) = (MTH4D_tdstVector){ MAT_C_xZero, xCos, xSin, MAT_C_xZero };
    MAT_M_Col(p_stT, 2) = (MTH4D_tdstVector){ MAT_C_xZero, -xSin, xCos, MAT_C_xZero };
    MAT_M_Col(p_stT, 3) = (MTH4D_tdstVector){ MAT_C_xZero, MAT_C_xZero, MAT_C_xZero, MAT_C_xOne };
    p_stT->stScaleVector = (MTH4D_tdstVector){ MAT_C_xOne, MAT_C_xOne, MAT_C_xOne, MAT_C_xOne };
}

/* 0x1470e0 : matrice de rotation d'un quaternion quelconque : normé d'abord (divisé par sa norme), puis
 * comme MAT_fn_vNormQuatToMatrix (même calcul, en ligne dans l'original)
 * EN: rotation matrix of an arbitrary quaternion: normalized first (divided by its norm), then
 * like MAT_fn_vNormQuatToMatrix (same computation, inline in the original) */
void MAT_fn_vQuatToMatrix(MTH4D_tdstMatrix *p_stM, MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ, MTH_tdxReal xW)
{
    MTH_tdxReal xNorm = (MTH_tdxReal)sqrt((double)(xW * xW + (xZ * xZ + (xX * xX + xY * xY))));
    MTH_tdxReal xInv = MAT_C_xOne / xNorm;

    MAT_fn_vNormQuatToMatrix(p_stM, xX * xInv, xY * xInv, xZ * xInv, xW * xInv);
}

/* 0x146070 : retire l'échelle. Sans échelle : simple copie (si destination et source diffèrent) ; zoom ou
 * échelle : translation seule ; rotation avec zoom ou échelle : chaque colonne divisée par son échelle ;
 * type 8 : rotation reconstruite d'après le quaternion gardé dans le vecteur d'échelle… de la DESTINATION
 * (l'original ne lit pas la source dans ce cas), translation de la destination gardée.
 * EN: removes the scale. Without scale: simple copy (if destination and source differ); zoom or
 * scale: translation only; rotation with zoom or scale: each column divided by its scale;
 * type 8: rotation rebuilt from the quaternion kept in the scale vector… of the DESTINATION
 * (the original does not read the source in this case), translation of the destination kept. */
void MAT_fn_vRemoveScale(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc)
{
    MTH4D_tdstMatrix stRotation;
    MTH_tdxReal xInv;

    switch (p_stSrc->eType) {
    case MAT_C_ucIdentityMatrix:
    case MAT_C_ucTranslation:
    case MAT_C_ucRotation:
        if (p_stDst != p_stSrc)
            R3_MemMove(p_stDst, p_stSrc, sizeof(MAT_tdstTransformation));
        break;
    case MAT_C_ucZoom:
    case MAT_C_ucScale:
        p_stDst->eType = MAT_C_ucTranslation;
        MAT_M_Col(p_stDst, 0) = (MTH4D_tdstVector){ MAT_C_xOne, MAT_C_xZero, MAT_C_xZero, MAT_C_xZero };
        MAT_M_Col(p_stDst, 1) = (MTH4D_tdstVector){ MAT_C_xZero, MAT_C_xOne, MAT_C_xZero, MAT_C_xZero };
        MAT_M_Col(p_stDst, 2) = (MTH4D_tdstVector){ MAT_C_xZero, MAT_C_xZero, MAT_C_xOne, MAT_C_xZero };
        R3_MemMove(&MAT_M_Col(p_stDst, 3), &MAT_M_Col(p_stSrc, 3), sizeof(MTH4D_tdstVector));
        p_stDst->stScaleVector = (MTH4D_tdstVector){ MAT_C_xOne, MAT_C_xOne, MAT_C_xOne, MAT_C_xOne };
        break;
    case MAT_C_ucRotationZoom:
    case MAT_C_ucRotationScale:
        /* lectures et écritures entrelacées comme l'original (la destination peut être la source) ; les W
         * reçoivent 1 puis 0
         * EN: reads and writes interleaved like the original (the destination may be the source); the W
         * receive 1 then 0 */
        p_stDst->eType = MAT_C_ucRotation;
        xInv = MAT_C_xOne / p_stSrc->stScaleVector.xX;
        MAT_M_Col(p_stDst, 0).xX = xInv * MAT_M_Col(p_stSrc, 0).xX;
        MAT_M_Col(p_stDst, 0).xY = xInv * MAT_M_Col(p_stSrc, 0).xY;
        MAT_M_Col(p_stDst, 0).xZ = xInv * MAT_M_Col(p_stSrc, 0).xZ;
        MAT_M_Col(p_stDst, 0).xW = MAT_C_xOne;
        xInv = MAT_C_xOne / p_stSrc->stScaleVector.xY;
        MAT_M_Col(p_stDst, 1).xX = xInv * MAT_M_Col(p_stSrc, 1).xX;
        MAT_M_Col(p_stDst, 1).xY = xInv * MAT_M_Col(p_stSrc, 1).xY;
        MAT_M_Col(p_stDst, 1).xZ = xInv * MAT_M_Col(p_stSrc, 1).xZ;
        MAT_M_Col(p_stDst, 1).xW = MAT_C_xOne;
        xInv = MAT_C_xOne / p_stSrc->stScaleVector.xZ;
        MAT_M_Col(p_stDst, 2).xX = xInv * MAT_M_Col(p_stSrc, 2).xX;
        MAT_M_Col(p_stDst, 2).xY = xInv * MAT_M_Col(p_stSrc, 2).xY;
        MAT_M_Col(p_stDst, 2).xZ = xInv * MAT_M_Col(p_stSrc, 2).xZ;
        MAT_M_Col(p_stDst, 2).xW = MAT_C_xOne;
        R3_MemMove(&MAT_M_Col(p_stDst, 3), &MAT_M_Col(p_stSrc, 3), sizeof(MTH4D_tdstVector));
        MAT_M_Col(p_stDst, 2).xW = MAT_C_xZero;
        MAT_M_Col(p_stDst, 1).xW = MAT_C_xZero;
        MAT_M_Col(p_stDst, 0).xW = MAT_C_xZero;
        p_stDst->stScaleVector = (MTH4D_tdstVector){ MAT_C_xOne, MAT_C_xOne, MAT_C_xOne, MAT_C_xOne };
        break;
    case MAT_C_ucRotationScaleComplex:
        MAT_fn_vQuatToMatrix(&stRotation, p_stDst->stScaleVector.xX, p_stDst->stScaleVector.xY,
                             p_stDst->stScaleVector.xZ, p_stDst->stScaleVector.xW);
        R3_MemMove(&stRotation.stCol_3, &MAT_M_Col(p_stDst, 3), sizeof(MTH4D_tdstVector));
        R3_MemMove(&MAT_M_Col(p_stDst, 0), &stRotation.stCol_0, sizeof(MTH4D_tdstVector));
        R3_MemMove(&MAT_M_Col(p_stDst, 1), &stRotation.stCol_1, sizeof(MTH4D_tdstVector));
        R3_MemMove(&MAT_M_Col(p_stDst, 2), &stRotation.stCol_2, sizeof(MTH4D_tdstVector));
        R3_MemMove(&MAT_M_Col(p_stDst, 3), &stRotation.stCol_3, sizeof(MTH4D_tdstVector));
        p_stDst->stScaleVector = (MTH4D_tdstVector){ MAT_C_xOne, MAT_C_xOne, MAT_C_xOne, MAT_C_xOne };
        p_stDst->eType = MAT_C_ucRotation;
        break;
    default:
        break;
    }
}

/* Multiplie les trois premiers termes d'une colonne par un facteur (lu une fois, avant la colonne)
 * EN: Multiplies the first three terms of a column by a factor (read once, before the column) */
#define MAT_M_MulColumnXYZ(stCol, xFactor) \
    do { \
        MTH_tdxReal xF_ = (xFactor); \
        (stCol).xX = (stCol).xX * xF_; \
        (stCol).xY = (stCol).xY * xF_; \
        (stCol).xZ = (stCol).xZ * xF_; \
    } while (0)

/* Rotation de type 8 : reconstruit la rotation d'après le quaternion gardé dans le vecteur d'échelle, en
 * gardant la translation (copies par BlockMoveData comme l'original)
 * EN: Type 8 rotation: rebuilds the rotation from the quaternion kept in the scale vector,
 * keeping the translation (copies by BlockMoveData like the original) */
static void MAT_fn_vRebuildRotationFromQuat(MAT_tdstTransformation *p_stT)
{
    MTH4D_tdstMatrix stRotation;

    MAT_fn_vQuatToMatrix(&stRotation, p_stT->stScaleVector.xX, p_stT->stScaleVector.xY, p_stT->stScaleVector.xZ,
                         p_stT->stScaleVector.xW);
    R3_MemMove(&stRotation.stCol_3, &MAT_M_Col(p_stT, 3), sizeof(MTH4D_tdstVector));
    R3_MemMove(&MAT_M_Col(p_stT, 0), &stRotation.stCol_0, sizeof(MTH4D_tdstVector));
    R3_MemMove(&MAT_M_Col(p_stT, 1), &stRotation.stCol_1, sizeof(MTH4D_tdstVector));
    R3_MemMove(&MAT_M_Col(p_stT, 2), &stRotation.stCol_2, sizeof(MTH4D_tdstVector));
    R3_MemMove(&MAT_M_Col(p_stT, 3), &stRotation.stCol_3, sizeof(MTH4D_tdstVector));
}

/* 0x1467a0 : impose un zoom (échelle uniforme) xZoom. Zoom égal à 1 (à 1e-4 près) : retire l'échelle.
 * Sinon selon le type : sans rotation → type zoom, diagonale = xZoom ; rotation → colonnes multipliées par
 * xZoom ; rotation avec échelle → colonnes multipliées par xZoom / ancienne échelle ; type 8 → rotation
 * reconstruite d'après le quaternion, puis multipliée. Vecteur d'échelle = (xZoom, xZoom, xZoom, 1).
 * EN: sets a zoom (uniform scale) xZoom. Zoom equal to 1 (within 1e-4): removes the scale.
 * Otherwise according to the type: without rotation → zoom type, diagonal = xZoom; rotation → columns
 * multiplied by xZoom; rotation with scale → columns multiplied by xZoom / old scale; type 8 → rotation
 * rebuilt from the quaternion, then multiplied. Scale vector = (xZoom, xZoom, xZoom, 1). */
void MAT_fn_vSetZoom(MAT_tdstTransformation *p_stT, MTH_tdxReal xZoom)
{
    if (__builtin_fabsf(xZoom - MAT_C_xOne) < MAT_C_xZoomEpsilon) {
        MAT_fn_vRemoveScale(p_stT, p_stT);
        return;
    }
    switch ((ubiU32)p_stT->eType) {
    case MAT_C_ucIdentityMatrix:
    case MAT_C_ucTranslation:
    case MAT_C_ucScale:
        p_stT->eType = MAT_C_ucZoom;
        /* fall through */
    case MAT_C_ucZoom:
        MAT_M_Col(p_stT, 2).xZ = xZoom;
        MAT_M_Col(p_stT, 1).xY = xZoom;
        MAT_M_Col(p_stT, 0).xX = xZoom;
        p_stT->stScaleVector.xX = xZoom;
        p_stT->stScaleVector.xY = xZoom;
        p_stT->stScaleVector.xZ = xZoom;
        p_stT->stScaleVector.xW = MAT_C_xOne;
        break;
    case MAT_C_ucRotation:
        p_stT->eType = MAT_C_ucRotationZoom;
        MAT_M_MulColumnXYZ(MAT_M_Col(p_stT, 0), xZoom);
        MAT_M_MulColumnXYZ(MAT_M_Col(p_stT, 1), xZoom);
        MAT_M_MulColumnXYZ(MAT_M_Col(p_stT, 2), xZoom);
        MAT_M_Col(p_stT, 2).xW = MAT_C_xZero;
        MAT_M_Col(p_stT, 1).xW = MAT_C_xZero;
        MAT_M_Col(p_stT, 0).xW = MAT_C_xZero;
        p_stT->stScaleVector = (MTH4D_tdstVector){ xZoom, xZoom, xZoom, MAT_C_xOne };
        break;
    case MAT_C_ucRotationScale:
        p_stT->eType = MAT_C_ucRotationZoom;
        /* fall through */
    case MAT_C_ucRotationZoom:
        MAT_M_MulColumnXYZ(MAT_M_Col(p_stT, 0), xZoom / p_stT->stScaleVector.xX);
        MAT_M_Col(p_stT, 0).xW = MAT_C_xOne;
        MAT_M_MulColumnXYZ(MAT_M_Col(p_stT, 1), xZoom / p_stT->stScaleVector.xY);
        MAT_M_Col(p_stT, 1).xW = MAT_C_xOne;
        MAT_M_MulColumnXYZ(MAT_M_Col(p_stT, 2), xZoom / p_stT->stScaleVector.xZ);
        MAT_M_Col(p_stT, 2).xW = MAT_C_xZero;
        MAT_M_Col(p_stT, 1).xW = MAT_C_xZero;
        MAT_M_Col(p_stT, 0).xW = MAT_C_xZero;
        p_stT->stScaleVector = (MTH4D_tdstVector){ xZoom, xZoom, xZoom, MAT_C_xOne };
        break;
    case MAT_C_ucRotationScaleComplex:
        MAT_fn_vRebuildRotationFromQuat(p_stT);
        MAT_M_MulColumnXYZ(MAT_M_Col(p_stT, 0), xZoom);
        MAT_M_MulColumnXYZ(MAT_M_Col(p_stT, 1), xZoom);
        MAT_M_MulColumnXYZ(MAT_M_Col(p_stT, 2), xZoom);
        MAT_M_Col(p_stT, 2).xW = MAT_C_xZero;
        MAT_M_Col(p_stT, 1).xW = MAT_C_xZero;
        MAT_M_Col(p_stT, 0).xW = MAT_C_xZero;
        p_stT->stScaleVector = (MTH4D_tdstVector){ xZoom, xZoom, xZoom, MAT_C_xOne };
        p_stT->eType = MAT_C_ucRotationZoom;
        break;
    default: /* 0 et types invalides (comparaison non signée) : rien
              * EN: 0 and invalid types (unsigned comparison): nothing */
        break;
    }
}

/* Recopie (bits) X, Y, Z de l'échelle dans le vecteur d'échelle
 * EN: Copies (bits) X, Y, Z of the scale into the scale vector */
static void MAT_fn_vCopyScaleXYZ(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stScale)
{
    R3_CopyWord(&p_stT->stScaleVector.xX, &p_stScale->xX);
    R3_CopyWord(&p_stT->stScaleVector.xY, &p_stScale->xY);
    R3_CopyWord(&p_stT->stScaleVector.xZ, &p_stScale->xZ);
}

/* 0x146350 : impose l'échelle *p_stScale. Trois échelles égales (à 1e-4 près) : MAT_fn_vSetZoom. Sinon :
 * sans rotation → type échelle, diagonale = échelle ; rotation → colonnes multipliées par l'échelle ;
 * rotation avec zoom ou échelle → par nouvelle / ancienne échelle ; type 8 → rotation reconstruite d'après
 * le quaternion, puis multipliée. X, Y, Z du vecteur d'échelle recopiés (W non touché).
 * EN: sets the scale *p_stScale. Three equal scales (within 1e-4): MAT_fn_vSetZoom. Otherwise:
 * without rotation → scale type, diagonal = scale; rotation → columns multiplied by the scale;
 * rotation with zoom or scale → by new / old scale; type 8 → rotation rebuilt from
 * the quaternion, then multiplied. X, Y, Z of the scale vector copied (W not touched). */
void MAT_fn_vSetScale(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stScale)
{
    MTH_tdxReal xScaleX = p_stScale->xX;
    ACP_tdxBool bComplex = 0;

    if (__builtin_fabsf(xScaleX - p_stScale->xY) < MAT_C_xZoomEpsilon && __builtin_fabsf(xScaleX - p_stScale->xZ) < MAT_C_xZoomEpsilon) {
        MAT_fn_vSetZoom(p_stT, p_stScale->xX);
        return;
    }
    switch (p_stT->eType) {
    case MAT_C_ucIdentityMatrix:
    case MAT_C_ucTranslation:
    case MAT_C_ucZoom:
        p_stT->eType = MAT_C_ucScale;
        /* fall through */
    case MAT_C_ucScale:
        MAT_M_Col(p_stT, 0).xX = p_stScale->xX;
        MAT_M_Col(p_stT, 1).xY = p_stScale->xY;
        MAT_M_Col(p_stT, 2).xZ = p_stScale->xZ;
        MAT_fn_vCopyScaleXYZ(p_stT, p_stScale);
        return;
    case MAT_C_ucRotation:
        p_stT->eType = MAT_C_ucRotationScale;
        MAT_M_MulColumnXYZ(MAT_M_Col(p_stT, 0), p_stScale->xX);
        MAT_M_Col(p_stT, 0).xW = MAT_C_xOne;
        MAT_M_MulColumnXYZ(MAT_M_Col(p_stT, 1), p_stScale->xY);
        MAT_M_Col(p_stT, 1).xW = MAT_C_xOne;
        MAT_M_MulColumnXYZ(MAT_M_Col(p_stT, 2), p_stScale->xZ);
        break;
    case MAT_C_ucRotationZoom:
        p_stT->eType = MAT_C_ucRotationScale;
        /* fall through */
    case MAT_C_ucRotationScale:
        MAT_M_MulColumnXYZ(MAT_M_Col(p_stT, 0), p_stScale->xX / p_stT->stScaleVector.xX);
        MAT_M_Col(p_stT, 0).xW = MAT_C_xOne;
        MAT_M_MulColumnXYZ(MAT_M_Col(p_stT, 1), p_stScale->xY / p_stT->stScaleVector.xY);
        MAT_M_Col(p_stT, 1).xW = MAT_C_xOne;
        MAT_M_MulColumnXYZ(MAT_M_Col(p_stT, 2), p_stScale->xZ / p_stT->stScaleVector.xZ);
        break;
    case MAT_C_ucRotationScaleComplex:
        bComplex = 1;
        MAT_fn_vRebuildRotationFromQuat(p_stT);
        MAT_M_MulColumnXYZ(MAT_M_Col(p_stT, 0), p_stScale->xX);
        MAT_M_Col(p_stT, 0).xW = MAT_C_xOne;
        MAT_M_MulColumnXYZ(MAT_M_Col(p_stT, 1), p_stScale->xY);
        MAT_M_Col(p_stT, 1).xW = MAT_C_xOne;
        MAT_M_MulColumnXYZ(MAT_M_Col(p_stT, 2), p_stScale->xZ);
        break;
    default:
        return;
    }
    /* types avec rotation : W des colonnes remis à 0 | EN: types with rotation: W of the columns reset to 0 */
    MAT_M_Col(p_stT, 2).xW = MAT_C_xZero;
    MAT_M_Col(p_stT, 1).xW = MAT_C_xZero;
    MAT_M_Col(p_stT, 0).xW = MAT_C_xZero;
    MAT_fn_vCopyScaleXYZ(p_stT, p_stScale);
    if (bComplex) /* type 8 : devient rotation + échelle, après la copie
                   * EN: type 8: becomes rotation + scale, after the copy */
        p_stT->eType = MAT_C_ucRotationScale;
}

/* 0x147260 : quaternion (X, Y, Z, W) d'une matrice de rotation. Trace positive : W d'abord ; sinon d'après
 * le plus grand terme diagonal (X, Y ou Z d'abord). Les sorties sont écrites au fil du calcul.
 * EN: quaternion (X, Y, Z, W) of a rotation matrix. Positive trace: W first; otherwise from
 * the largest diagonal term (X, Y or Z first). The outputs are written as the computation proceeds. */
void MAT_fn_v_MatrixToQuat(MTH4D_tdstMatrix *p_stM, MTH_tdxReal *p_xX, MTH_tdxReal *p_xY, MTH_tdxReal *p_xZ,
                           MTH_tdxReal *p_xW)
{
    MTH_tdxReal xM00 = p_stM->stCol_0.xX, xM11 = p_stM->stCol_1.xY, xM22 = p_stM->stCol_2.xZ;
    MTH_tdxReal xTrace = xM22 + (xM00 + xM11);
    MTH_tdxReal xMax, xOther1, xOther2, xRoot, xInv;

    if (xTrace > MAT_C_xZero) {
        xRoot = (MTH_tdxReal)sqrt((double)(MAT_C_xOne + xTrace));
        xInv = MAT_C_xHalf / xRoot;
        *p_xW = MAT_C_xHalf * xRoot;
        *p_xX = xInv * (p_stM->stCol_2.xY - p_stM->stCol_1.xZ);
        *p_xY = xInv * (p_stM->stCol_0.xZ - p_stM->stCol_2.xX);
        *p_xZ = xInv * (p_stM->stCol_1.xX - p_stM->stCol_0.xY);
        return;
    }
    /* plus grand terme diagonal, et les deux autres | EN: largest diagonal term, and the other two */
    xMax = xM00;
    xOther1 = xM11;
    xOther2 = xM22;
    if (xM11 > xM00) {
        xMax = xM11;
        xOther1 = xM22;
        xOther2 = xM00;
    }
    if (xM22 > xMax) {
        xMax = xM22;
        xOther1 = xM00;
        xOther2 = xM11;
    }
    xRoot = (MTH_tdxReal)sqrt((double)((MAT_C_xOne + xMax) - (xOther1 + xOther2)));
    if (xMax == p_stM->stCol_0.xX) {
        xInv = MAT_C_xHalf / xRoot;
        *p_xX = MAT_C_xHalf * xRoot;
        *p_xY = xInv * (p_stM->stCol_0.xY + p_stM->stCol_1.xX);
        *p_xZ = xInv * (p_stM->stCol_0.xZ + p_stM->stCol_2.xX);
        *p_xW = xInv * (p_stM->stCol_2.xY - p_stM->stCol_1.xZ);
    } else if (xMax == p_stM->stCol_1.xY) {
        xInv = MAT_C_xHalf / xRoot;
        *p_xY = MAT_C_xHalf * xRoot;
        *p_xZ = xInv * (p_stM->stCol_1.xZ + p_stM->stCol_2.xY);
        *p_xX = xInv * (p_stM->stCol_1.xX + p_stM->stCol_0.xY);
        *p_xW = xInv * (p_stM->stCol_0.xZ - p_stM->stCol_2.xX);
    } else {
        xInv = MAT_C_xHalf / xRoot;
        *p_xZ = MAT_C_xHalf * xRoot;
        *p_xX = xInv * (p_stM->stCol_2.xX + p_stM->stCol_0.xZ);
        *p_xY = xInv * (p_stM->stCol_2.xY + p_stM->stCol_1.xZ);
        *p_xW = xInv * (p_stM->stCol_1.xX - p_stM->stCol_0.xY);
    }
}

/* a et b égaux à 1e-4 près | EN: a and b equal within 1e-4 */
#define MAT_M_bNear(xA, xB) (__builtin_fabsf((xA) - (xB)) < MAT_C_xZoomEpsilon)

/* 0x59e0 : devine le type d'une transformation d'après sa matrice, et met à jour le vecteur d'échelle.
 * Rotation identité (diagonale 1, reste nul à 1e-4 près) : identité (matrice réécrite) ou translation ;
 * matrice diagonale : zoom, échelle, rotation (diagonale ±1) ou rotation + zoom, sans changement si les
 * valeurs absolues de la diagonale diffèrent ; sinon normes des colonnes : rotation (normes 1), rotation +
 * zoom ou + échelle (colonnes orthogonales), ou type 8 (le vecteur d'échelle garde les carrés des normes).
 *
 * EN: guesses the type of a transform from its matrix, and updates the scale vector.
 * Identity rotation (diagonal 1, rest zero within 1e-4): identity (matrix rewritten) or translation;
 * diagonal matrix: zoom, scale, rotation (diagonal ±1) or rotation + zoom, unchanged if the
 * absolute values of the diagonal differ; otherwise column norms: rotation (norms 1), rotation +
 * zoom or + scale (orthogonal columns), or type 8 (the scale vector keeps the squares of the norms). */
void MAT_fn_vGuessTransformationType(MAT_tdstTransformation *p_stT)
{
    MTH4D_tdstMatrix *p_stM = &p_stT->stTransformMatrix;
    ACP_tdxBool bDiagonal, bIdentityRotation, bNoTranslation;
    MTH_tdxReal xNorm0, xNorm1, xNorm2, xAbsX, xSqrtX, xSqrtY, xSqrtZ;

    bDiagonal = MAT_M_bNear(p_stM->stCol_0.xY, MAT_C_xZero) && MAT_M_bNear(p_stM->stCol_0.xZ, MAT_C_xZero)
                && MAT_M_bNear(p_stM->stCol_1.xX, MAT_C_xZero) && MAT_M_bNear(p_stM->stCol_1.xZ, MAT_C_xZero)
                && MAT_M_bNear(p_stM->stCol_2.xX, MAT_C_xZero) && MAT_M_bNear(p_stM->stCol_2.xY, MAT_C_xZero);
    bIdentityRotation = bDiagonal && MAT_M_bNear(p_stM->stCol_0.xX, MAT_C_xOne)
                        && MAT_M_bNear(p_stM->stCol_1.xY, MAT_C_xOne) && MAT_M_bNear(p_stM->stCol_2.xZ, MAT_C_xOne);
    bNoTranslation = p_stM->stCol_3.xX == MAT_C_xZero && p_stM->stCol_3.xY == MAT_C_xZero
                     && p_stM->stCol_3.xZ == MAT_C_xZero;

    if (bIdentityRotation) {
        p_stT->eType = bNoTranslation ? MAT_C_ucIdentityMatrix : MAT_C_ucTranslation;
        MAT_M_Col(p_stT, 0) = (MTH4D_tdstVector){ MAT_C_xOne, MAT_C_xZero, MAT_C_xZero, MAT_C_xZero };
        MAT_M_Col(p_stT, 1) = (MTH4D_tdstVector){ MAT_C_xZero, MAT_C_xOne, MAT_C_xZero, MAT_C_xZero };
        MAT_M_Col(p_stT, 2) = (MTH4D_tdstVector){ MAT_C_xZero, MAT_C_xZero, MAT_C_xOne, MAT_C_xZero };
        if (bNoTranslation) {
            MAT_M_Col(p_stT, 3) = (MTH4D_tdstVector){ MAT_C_xZero, MAT_C_xZero, MAT_C_xZero, MAT_C_xOne };
            p_stT->stScaleVector = (MTH4D_tdstVector){ MAT_C_xOne, MAT_C_xOne, MAT_C_xOne, MAT_C_xOne };
        }
        return;
    }

    if (bDiagonal) {
        if (MAT_M_bNear(p_stM->stCol_0.xX, p_stM->stCol_1.xY) && MAT_M_bNear(p_stM->stCol_0.xX, p_stM->stCol_2.xZ)) {
            p_stT->eType = MAT_C_ucZoom;
            xAbsX = p_stM->stCol_0.xX;
            p_stT->stScaleVector = (MTH4D_tdstVector){ xAbsX, xAbsX, xAbsX, MAT_C_xOne };
            return;
        }
        /* diagonale de valeurs absolues égales (au signe près) : rotation (±1) ou rotation + zoom
         * EN: diagonal of equal absolute values (up to sign): rotation (±1) or rotation + zoom */
        if (!MAT_M_bNear(__builtin_fabsf(p_stM->stCol_0.xX), __builtin_fabsf(p_stM->stCol_1.xY)))
            return;
        if (!MAT_M_bNear(__builtin_fabsf(p_stM->stCol_1.xY), __builtin_fabsf(p_stM->stCol_2.xZ)))
            return;
        xAbsX = __builtin_fabsf(p_stM->stCol_0.xX);
        if (p_stM->stCol_2.xZ * (p_stM->stCol_0.xX * p_stM->stCol_1.xY) > MAT_C_xZero) {
            if (MAT_M_bNear(xAbsX, MAT_C_xOne)) {
                p_stT->eType = MAT_C_ucRotation;
                p_stT->stScaleVector = (MTH4D_tdstVector){ MAT_C_xOne, MAT_C_xOne, MAT_C_xOne, MAT_C_xOne };
            } else {
                p_stT->eType = MAT_C_ucRotationZoom;
                p_stT->stScaleVector = (MTH4D_tdstVector){ xAbsX, xAbsX, xAbsX, MAT_C_xOne };
            }
        } else {
            /* produit négatif (ou nul) : échelle signée | EN: negative (or zero) product: signed scale */
            p_stT->eType = MAT_C_ucScale;
            p_stT->stScaleVector = (MTH4D_tdstVector){ p_stM->stCol_0.xX, p_stM->stCol_1.xY, p_stM->stCol_2.xZ,
                                                       MAT_C_xOne };
        }
        return;
    }

    /* cas général : carrés des normes des colonnes rangés dans le vecteur d'échelle
     * EN: general case: squares of the column norms stored in the scale vector */
    xNorm0 = p_stM->stCol_0.xZ * p_stM->stCol_0.xZ
             + (p_stM->stCol_0.xX * p_stM->stCol_0.xX + p_stM->stCol_0.xY * p_stM->stCol_0.xY);
    xNorm1 = p_stM->stCol_1.xZ * p_stM->stCol_1.xZ
             + (p_stM->stCol_1.xX * p_stM->stCol_1.xX + p_stM->stCol_1.xY * p_stM->stCol_1.xY);
    p_stT->stScaleVector.xX = xNorm0;
    p_stT->stScaleVector.xY = xNorm1;
    xNorm2 = p_stM->stCol_2.xZ * p_stM->stCol_2.xZ
             + (p_stM->stCol_2.xX * p_stM->stCol_2.xX + p_stM->stCol_2.xY * p_stM->stCol_2.xY);
    p_stT->stScaleVector.xZ = xNorm2;
    p_stT->stScaleVector.xW = MAT_C_xOne;
    if (MAT_M_bNear(MAT_fn_xSelMax(xNorm2, MAT_fn_xSelMax(xNorm1, xNorm0)), MAT_C_xOne)) {
        p_stT->eType = MAT_C_ucRotation;
        p_stT->stScaleVector = (MTH4D_tdstVector){ MAT_C_xOne, MAT_C_xOne, MAT_C_xOne, MAT_C_xOne };
        return;
    }
    /* colonnes deux à deux orthogonales ? | EN: columns pairwise orthogonal? */
    if (!MAT_M_bNear(R3_FMA(p_stM->stCol_0.xZ, p_stM->stCol_1.xZ,
                            R3_FMA(p_stM->stCol_0.xX, p_stM->stCol_1.xX, p_stM->stCol_0.xY * p_stM->stCol_1.xY)),
                     MAT_C_xZero)
        || !MAT_M_bNear(R3_FMA(p_stM->stCol_0.xZ, p_stM->stCol_2.xZ,
                               R3_FMA(p_stM->stCol_0.xX, p_stM->stCol_2.xX, p_stM->stCol_0.xY * p_stM->stCol_2.xY)),
                        MAT_C_xZero)
        || !MAT_M_bNear(R3_FMA(p_stM->stCol_1.xZ, p_stM->stCol_2.xZ,
                               R3_FMA(p_stM->stCol_1.xX, p_stM->stCol_2.xX, p_stM->stCol_1.xY * p_stM->stCol_2.xY)),
                        MAT_C_xZero)) {
        p_stT->eType = MAT_C_ucRotationScaleComplex;
        return;
    }
    if (MAT_M_bNear(p_stT->stScaleVector.xX, p_stT->stScaleVector.xY)
        && MAT_M_bNear(p_stT->stScaleVector.xX, p_stT->stScaleVector.xZ)) {
        p_stT->eType = MAT_C_ucRotationZoom;
        xSqrtX = (MTH_tdxReal)sqrt((double)p_stT->stScaleVector.xX);
        p_stT->stScaleVector = (MTH4D_tdstVector){ xSqrtX, xSqrtX, xSqrtX, MAT_C_xOne };
    } else {
        p_stT->eType = MAT_C_ucRotationScale;
        xSqrtZ = (MTH_tdxReal)sqrt((double)p_stT->stScaleVector.xZ);
        xSqrtY = (MTH_tdxReal)sqrt((double)p_stT->stScaleVector.xY);
        xSqrtX = (MTH_tdxReal)sqrt((double)p_stT->stScaleVector.xX);
        p_stT->stScaleVector = (MTH4D_tdstVector){ xSqrtX, xSqrtY, xSqrtZ, MAT_C_xOne };
    }
}

/* Translation opposée de celle de p_stSrc (changement du bit de signe), W = 1
 * EN: Translation opposite to that of p_stSrc (sign bit flip), W = 1 */
static void MAT_fn_vSetOppositeTranslation(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc)
{
    MAT_M_Col(p_stDst, 3).xX = -MAT_M_Col(p_stSrc, 3).xX;
    MAT_M_Col(p_stDst, 3).xY = -MAT_M_Col(p_stSrc, 3).xY;
    MAT_M_Col(p_stDst, 3).xZ = -MAT_M_Col(p_stSrc, 3).xZ;
    MAT_M_Col(p_stDst, 3).xW = MAT_C_xOne;
}


/* Transposée 3×3 sur place (échange des termes symétriques)
 * EN: In-place 3×3 transpose (swap of the symmetric terms) */
static void MAT_fn_vTranspose3x3(MTH4D_tdstMatrix *p_stM)
{
    MTH_tdxReal x01 = p_stM->stCol_0.xY, x10 = p_stM->stCol_1.xX, x02 = p_stM->stCol_0.xZ;
    MTH_tdxReal x20 = p_stM->stCol_2.xX, x12 = p_stM->stCol_1.xZ, x21 = p_stM->stCol_2.xY;

    p_stM->stCol_0.xY = x10;
    p_stM->stCol_1.xX = x01;
    p_stM->stCol_0.xZ = x20;
    p_stM->stCol_2.xX = x02;
    p_stM->stCol_1.xZ = x21;
    p_stM->stCol_2.xY = x12;
}

/* Colonne := vecteur (copie des bits) | EN: Column := vector (bit copy) */
static void MAT_fn_vCopyColumnBits(MTH4D_tdstVector *p_stCol, MTH3D_tdstVector *p_stV)
{
    R3_CopyWord(&p_stCol->xX, &p_stV->xX);
    R3_CopyWord(&p_stCol->xY, &p_stV->xY);
    R3_CopyWord(&p_stCol->xZ, &p_stV->xZ);
}

/* Partie commune de MAT_fn_vSetRotationMatrix et MAT_fn_vSetRotationVectors (types 1 à 7) : colonnes I, J, K
 * copiées (type rotation) ou multipliées par le zoom ou l'échelle. Renvoie 0 si le type n'est pas traité.
 * EN: Common part of MAT_fn_vSetRotationMatrix and MAT_fn_vSetRotationVectors (types 1 to 7): columns I, J, K
 * copied (rotation type) or multiplied by the zoom or scale. Returns 0 if the type is not handled. */
static ACP_tdxBool MAT_fn_bSetRotationColumns(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stI,
                                             MTH3D_tdstVector *p_stJ, MTH3D_tdstVector *p_stK)
{
    MTH4D_tdstMatrix *p_stM = &p_stT->stTransformMatrix;
    MTH_tdxReal xZoom, xA, xB, xC;

    switch ((ubiU32)p_stT->eType) {
    case MAT_C_ucIdentityMatrix:
    case MAT_C_ucTranslation:
        p_stT->eType = MAT_C_ucRotation;
        /* fall through */
    case MAT_C_ucRotation:
        /* W mis à 1 au passage puis à 0, comme l'original | EN: W set to 1 in passing then to 0, like the original */
        MAT_fn_vCopyColumnBits(&p_stM->stCol_0, p_stI);
        p_stM->stCol_0.xW = MAT_C_xOne;
        MAT_fn_vCopyColumnBits(&p_stM->stCol_1, p_stJ);
        p_stM->stCol_1.xW = MAT_C_xOne;
        MAT_fn_vCopyColumnBits(&p_stM->stCol_2, p_stK);
        p_stM->stCol_0.xW = MAT_C_xZero;
        p_stM->stCol_1.xW = MAT_C_xZero;
        p_stM->stCol_2.xW = MAT_C_xZero;
        return 1;
    case MAT_C_ucZoom:
        p_stT->eType = MAT_C_ucRotationZoom;
        /* fall through */
    case MAT_C_ucRotationZoom:
        xZoom = p_stT->stScaleVector.xX;
        xA = p_stI->xX, xB = p_stI->xY, xC = p_stI->xZ;
        p_stM->stCol_0.xX = xZoom * xA;
        p_stM->stCol_0.xY = xZoom * xB;
        p_stM->stCol_0.xZ = xZoom * xC;
        xA = p_stJ->xX, xB = p_stJ->xY, xC = p_stJ->xZ;
        p_stM->stCol_1.xX = xZoom * xA;
        p_stM->stCol_1.xY = xZoom * xB;
        p_stM->stCol_1.xZ = xZoom * xC;
        xA = p_stK->xX, xB = p_stK->xY, xC = p_stK->xZ;
        p_stM->stCol_2.xX = xZoom * xA;
        p_stM->stCol_2.xY = xZoom * xB;
        p_stM->stCol_2.xZ = xZoom * xC;
        return 1;
    case MAT_C_ucScale:
        p_stT->eType = MAT_C_ucRotationScale;
        /* fall through */
    case MAT_C_ucRotationScale:
        xA = p_stI->xX, xB = p_stI->xY, xC = p_stI->xZ;
        p_stM->stCol_0.xX = p_stT->stScaleVector.xX * xA;
        p_stM->stCol_0.xY = p_stT->stScaleVector.xX * xB;
        p_stM->stCol_0.xZ = p_stT->stScaleVector.xX * xC;
        xA = p_stJ->xX, xB = p_stJ->xY, xC = p_stJ->xZ;
        p_stM->stCol_1.xX = p_stT->stScaleVector.xY * xA;
        p_stM->stCol_1.xY = p_stT->stScaleVector.xY * xB;
        p_stM->stCol_1.xZ = p_stT->stScaleVector.xY * xC;
        xA = p_stK->xX, xB = p_stK->xY, xC = p_stK->xZ;
        p_stM->stCol_2.xX = p_stT->stScaleVector.xZ * xA;
        p_stM->stCol_2.xY = p_stT->stScaleVector.xZ * xB;
        p_stM->stCol_2.xZ = p_stT->stScaleVector.xZ * xC;
        return 1;
    default:
        return 0;
    }
}

/* 0x143940 : impose la rotation *p_stRotation en gardant l'échelle. Sans rotation ou rotation : copie
 * (type rotation) ; zoom : rotation × zoom ; échelle : colonnes × échelle (relue à chaque terme) ;
 * type 8 : la transformation est d'abord ramenée par la rotation inverse du quaternion gardé dans le vecteur
 * d'échelle, puis composée avec la nouvelle rotation, dont le quaternion devient le nouveau vecteur d'échelle.
 * EN: sets the rotation *p_stRotation while keeping the scale. Without rotation or rotation: copy
 * (rotation type); zoom: rotation × zoom; scale: columns × scale (reread at each term);
 * type 8: the transform is first brought back by the inverse rotation of the quaternion kept in the scale
 * vector, then composed with the new rotation, whose quaternion becomes the new scale vector. */
void MAT_fn_vSetRotationMatrix(MAT_tdstTransformation *p_stT, MTH3D_tdstMatrix *p_stRotation)
{
    MTH4D_tdstMatrix *p_stM = &p_stT->stTransformMatrix;
    MTH4D_tdstMatrix stRotation, stProduct1, stProduct2;
    MTH_tdxReal xQuatX, xQuatY, xQuatZ, xQuatW;

    if (p_stT->eType != MAT_C_ucRotationScaleComplex) {
        MAT_fn_bSetRotationColumns(p_stT, &p_stRotation->stCol_0, &p_stRotation->stCol_1, &p_stRotation->stCol_2);
        return;
    }
    /* type 8 : retire l'ancienne rotation (transposée de celle du quaternion)
     * EN: type 8: removes the old rotation (transpose of that of the quaternion) */
    MAT_fn_vQuatToMatrix(&stRotation, p_stT->stScaleVector.xX, p_stT->stScaleVector.xY, p_stT->stScaleVector.xZ,
                         p_stT->stScaleVector.xW);
    MAT_fn_vTranspose3x3(&stRotation);
    MTH4D_fn_vSpecializedMulMatrixMatrixWithoutBuffer(&stProduct1, &stRotation, p_stM);
    MTH4D_fn_vCopyMatrix(p_stM, &stProduct1);
    /* applique la nouvelle | EN: applies the new one */
    MAT_fn_vCopyColumnBits(&stRotation.stCol_0, &p_stRotation->stCol_0);
    stRotation.stCol_0.xW = MAT_C_xOne;
    MAT_fn_vCopyColumnBits(&stRotation.stCol_1, &p_stRotation->stCol_1);
    stRotation.stCol_1.xW = MAT_C_xOne;
    MAT_fn_vCopyColumnBits(&stRotation.stCol_2, &p_stRotation->stCol_2);
    stRotation.stCol_2.xW = MAT_C_xOne;
    stRotation.stCol_3 = (MTH4D_tdstVector){ MAT_C_xZero, MAT_C_xZero, MAT_C_xZero, MAT_C_xOne };
    MTH4D_fn_vSpecializedMulMatrixMatrixWithoutBuffer(&stProduct2, &stRotation, p_stM);
    MTH4D_fn_vCopyMatrix(p_stM, &stProduct2);
    MAT_fn_v_MatrixToQuat(&stRotation, &xQuatX, &xQuatY, &xQuatZ, &xQuatW);
    p_stT->stScaleVector = (MTH4D_tdstVector){ xQuatX, xQuatY, xQuatZ, xQuatW };
}

/* Colonne := norme actuelle de la colonne × vecteur ; la norme devient la composante d'échelle
 * EN: Column := current norm of the column × vector; the norm becomes the scale component */
static void MAT_fn_vSetColumnKeepNorm(MTH4D_tdstVector *p_stCol, MTH_tdxReal *p_xScale, MTH3D_tdstVector *p_stV)
{
    MTH_tdxReal xNorm = (MTH_tdxReal)sqrt((double)(p_stCol->xZ * p_stCol->xZ
                                                  + (p_stCol->xX * p_stCol->xX + p_stCol->xY * p_stCol->xY)));
    MTH_tdxReal xX, xY, xZ;

    *p_xScale = xNorm;
    xX = p_stV->xX, xY = p_stV->xY, xZ = p_stV->xZ;
    p_stCol->xX = xNorm * xX;
    p_stCol->xY = xNorm * xY;
    p_stCol->xZ = xNorm * xZ;
}

/* 0x1435b0 : impose les vecteurs de base I, J, K (colonnes) en gardant l'échelle, comme
 * MAT_fn_vSetRotationMatrix ; type 8 : chaque colonne garde sa norme (qui devient l'échelle, type 7)
 * EN: sets the basis vectors I, J, K (columns) while keeping the scale, like
 * MAT_fn_vSetRotationMatrix; type 8: each column keeps its norm (which becomes the scale, type 7) */
void MAT_fn_vSetRotationVectors(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ,
                                MTH3D_tdstVector *p_stK)
{
    if (p_stT->eType != MAT_C_ucRotationScaleComplex) {
        MAT_fn_bSetRotationColumns(p_stT, p_stI, p_stJ, p_stK);
        return;
    }
    p_stT->eType = MAT_C_ucRotationScale;
    MAT_fn_vSetColumnKeepNorm(&MAT_M_Col(p_stT, 0), &p_stT->stScaleVector.xX, p_stI);
    MAT_fn_vSetColumnKeepNorm(&MAT_M_Col(p_stT, 1), &p_stT->stScaleVector.xY, p_stJ);
    MAT_fn_vSetColumnKeepNorm(&MAT_M_Col(p_stT, 2), &p_stT->stScaleVector.xZ, p_stK);
}

/* Colonnes 3×3 := colonnes de la rotation *p_stQ × facteur (zoom : xZoom pour les trois ; sinon composante
 * d'échelle relue pour chaque colonne) ; W des trois colonnes à 1 (comme l'original)
 * EN: 3×3 columns := columns of rotation *p_stQ × factor (zoom: xZoom for all three; otherwise scale
 * component reread for each column); W of the three columns at 1 (like the original) */
static void MAT_fn_vSetScaledRotation(MAT_tdstTransformation *p_stT, MTH4D_tdstMatrix *p_stQ, ACP_tdxBool bZoom,
                                      MTH_tdxReal xZoom)
{
    MTH4D_tdstMatrix *p_stM = &p_stT->stTransformMatrix;
    MTH_tdxReal xS;

    xS = bZoom ? xZoom : p_stT->stScaleVector.xX;
    p_stM->stCol_0.xX = xS * p_stQ->stCol_0.xX;
    p_stM->stCol_0.xY = xS * p_stQ->stCol_0.xY;
    p_stM->stCol_0.xZ = xS * p_stQ->stCol_0.xZ;
    p_stM->stCol_0.xW = MAT_C_xOne;
    xS = bZoom ? xZoom : p_stT->stScaleVector.xY;
    p_stM->stCol_1.xX = xS * p_stQ->stCol_1.xX;
    p_stM->stCol_1.xY = xS * p_stQ->stCol_1.xY;
    p_stM->stCol_1.xZ = xS * p_stQ->stCol_1.xZ;
    p_stM->stCol_1.xW = MAT_C_xOne;
    xS = bZoom ? xZoom : p_stT->stScaleVector.xZ;
    p_stM->stCol_2.xX = xS * p_stQ->stCol_2.xX;
    p_stM->stCol_2.xY = xS * p_stQ->stCol_2.xY;
    p_stM->stCol_2.xZ = xS * p_stQ->stCol_2.xZ;
    p_stM->stCol_2.xW = MAT_C_xOne;
}

/* Translation tournée par la partie 3×3 de la matrice (copie préalable par BlockMoveData), W = 1
 * EN: Translation rotated by the 3×3 part of the matrix (prior copy by BlockMoveData), W = 1 */
static void MAT_fn_vRotateTranslation(MAT_tdstTransformation *p_stT)
{
    MTH4D_tdstMatrix *p_stM = &p_stT->stTransformMatrix;
    MTH4D_tdstVector stT;

    R3_MemMove(&stT, &p_stM->stCol_3, sizeof(MTH4D_tdstVector));
    p_stM->stCol_3.xX = R3_FMA(p_stM->stCol_2.xX, stT.xZ, R3_FMA(p_stM->stCol_0.xX, stT.xX, p_stM->stCol_1.xX * stT.xY));
    p_stM->stCol_3.xY = R3_FMA(p_stM->stCol_2.xY, stT.xZ, R3_FMA(p_stM->stCol_0.xY, stT.xX, p_stM->stCol_1.xY * stT.xY));
    p_stM->stCol_3.xZ = R3_FMA(p_stM->stCol_2.xZ, stT.xZ, R3_FMA(p_stM->stCol_0.xZ, stT.xX, p_stM->stCol_1.xZ * stT.xY));
    p_stM->stCol_3.xW = MAT_C_xOne;
}

/* Matrice := matrice × rotation *p_stQ (produit affine, sans tampon)
 * EN: Matrix := matrix × rotation *p_stQ (affine product, without buffer) */
static void MAT_fn_vMulByRotation(MAT_tdstTransformation *p_stT, MTH4D_tdstMatrix *p_stQ)
{
    MTH4D_tdstMatrix stProduct;

    MTH4D_fn_vSpecializedMulMatrixMatrixWithoutBuffer(&stProduct, &p_stT->stTransformMatrix, p_stQ);
    MTH4D_fn_vCopyMatrix(&p_stT->stTransformMatrix, &stProduct);
}

/* Composante vectorielle (sin(a/2) × axe) et scalaire (cos(a/2)) du quaternion d'une rotation
 * EN: Vector component (sin(a/2) × axis) and scalar (cos(a/2)) of the quaternion of a rotation */
static void MAT_fn_vAxisAngleToQuat(MTH3D_tdstVector *p_stAxis, MTH_tdxReal xAngle, MTH_tdxReal *a4_xQuat)
{
    MTH_tdxReal xHalf = xAngle * MAT_C_xHalf;
    MTH_tdxReal xCos = (MTH_tdxReal)cos((double)xHalf);
    MTH_tdxReal xSin = (MTH_tdxReal)sin((double)xHalf);

    a4_xQuat[0] = xSin * p_stAxis->xX;
    a4_xQuat[1] = xSin * p_stAxis->xY;
    a4_xQuat[2] = xSin * p_stAxis->xZ;
    a4_xQuat[3] = xCos;
}

/* 0x144bd0 : rotation d'angle xAngle autour de l'axe (normé) *p_stAxis, translation gardée.
 * Sans rotation : la matrice devient la rotation ; zoom ou échelle : rotation × échelle ; rotation (avec
 * ou sans zoom, type 8) : composée à droite ; rotation + échelle : composée sans l'échelle, échelle remise.
 * Dans tous les cas la colonne de translation est restaurée ou laissée telle quelle.
 * EN: rotation of angle xAngle around the (normalized) axis *p_stAxis, translation kept.
 * Without rotation: the matrix becomes the rotation; zoom or scale: rotation × scale; rotation (with
 * or without zoom, type 8): composed on the right; rotation + scale: composed without the scale, scale
 * restored. In all cases the translation column is restored or left as is. */
void MAT_fn_vRotateAroundAxisNoTranslation(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stAxis,
                                           MTH_tdxReal xAngle)
{
    MTH_tdxReal a4_xQuat[4], xZoom;
    MTH4D_tdstVector stTranslation;
    MTH3D_tdstVector stScale;
    MTH4D_tdstMatrix stRotation;

    MAT_fn_vAxisAngleToQuat(p_stAxis, xAngle, a4_xQuat);
    switch (p_stT->eType) {
    case MAT_C_ucIdentityMatrix:
    case MAT_C_ucTranslation:
        p_stT->eType = MAT_C_ucRotation;
        R3_MemMove(&stTranslation, &MAT_M_Col(p_stT, 3), sizeof(MTH4D_tdstVector));
        MAT_fn_vQuatToMatrix(&p_stT->stTransformMatrix, a4_xQuat[0], a4_xQuat[1], a4_xQuat[2], a4_xQuat[3]);
        R3_MemMove(&MAT_M_Col(p_stT, 3), &stTranslation, sizeof(MTH4D_tdstVector));
        break;
    case MAT_C_ucZoom:
        xZoom = p_stT->stScaleVector.xX;
        p_stT->eType = MAT_C_ucRotationZoom;
        MAT_fn_vQuatToMatrix(&stRotation, a4_xQuat[0], a4_xQuat[1], a4_xQuat[2], a4_xQuat[3]);
        MAT_fn_vSetScaledRotation(p_stT, &stRotation, 1, xZoom);
        break;
    case MAT_C_ucScale:
        p_stT->eType = MAT_C_ucRotationScale;
        MAT_fn_vQuatToMatrix(&stRotation, a4_xQuat[0], a4_xQuat[1], a4_xQuat[2], a4_xQuat[3]);
        MAT_fn_vSetScaledRotation(p_stT, &stRotation, 0, MAT_C_xZero);
        break;
    case MAT_C_ucRotationScale:
        R3_CopyWord(&stScale.xX, &p_stT->stScaleVector.xX);
        R3_CopyWord(&stScale.xY, &p_stT->stScaleVector.xY);
        R3_CopyWord(&stScale.xZ, &p_stT->stScaleVector.xZ);
        MAT_fn_vRemoveScale(p_stT, p_stT);
        MAT_fn_vQuatToMatrix(&stRotation, a4_xQuat[0], a4_xQuat[1], a4_xQuat[2], a4_xQuat[3]);
        MAT_fn_vMulByRotation(p_stT, &stRotation);
        MAT_fn_vScale(p_stT, &stScale);
        break;
    case MAT_C_ucRotation:
    case MAT_C_ucRotationZoom:
    case MAT_C_ucRotationScaleComplex:
        R3_MemMove(&stTranslation, &MAT_M_Col(p_stT, 3), sizeof(MTH4D_tdstVector));
        MAT_fn_vQuatToMatrix(&stRotation, a4_xQuat[0], a4_xQuat[1], a4_xQuat[2], a4_xQuat[3]);
        MAT_fn_vMulByRotation(p_stT, &stRotation);
        R3_MemMove(&MAT_M_Col(p_stT, 3), &stTranslation, sizeof(MTH4D_tdstVector));
        break;
    default:
        break;
    }
}

/* 0x144f60 : rotation d'angle xAngle autour de l'axe (normé) *p_stAxis, translation comprise.
 * Identité : la matrice devient la rotation ; translation : idem, translation tournée (en fait remise à zéro :
 * la rotation vient d'écraser la colonne de translation, comme dans l'original) ; zoom ou échelle :
 * rotation × échelle, translation tournée ; rotation, rotation + zoom, type 8 : composée à droite ;
 * rotation + échelle : composée sans l'échelle, échelle remise.
 *
 * EN: rotation of angle xAngle around the (normalized) axis *p_stAxis, translation included.
 * Identity: the matrix becomes the rotation; translation: same, translation rotated (in fact reset to zero:
 * the rotation has just overwritten the translation column, as in the original); zoom or scale:
 * rotation × scale, translation rotated; rotation, rotation + zoom, type 8: composed on the right;
 * rotation + scale: composed without the scale, scale restored. */
void MAT_fn_vRotateAroundAxis(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stAxis, MTH_tdxReal xAngle)
{
    MTH_tdxReal a4_xQuat[4], xZoom;
    MTH3D_tdstVector stScale;
    MTH4D_tdstMatrix stRotation;

    MAT_fn_vAxisAngleToQuat(p_stAxis, xAngle, a4_xQuat);
    switch ((ubiU32)p_stT->eType) {
    case MAT_C_ucIdentityMatrix:
        p_stT->eType = MAT_C_ucRotation;
        MAT_fn_vQuatToMatrix(&p_stT->stTransformMatrix, a4_xQuat[0], a4_xQuat[1], a4_xQuat[2], a4_xQuat[3]);
        break;
    case MAT_C_ucTranslation:
        p_stT->eType = MAT_C_ucRotation;
        MAT_fn_vQuatToMatrix(&p_stT->stTransformMatrix, a4_xQuat[0], a4_xQuat[1], a4_xQuat[2], a4_xQuat[3]);
        MAT_fn_vRotateTranslation(p_stT);
        break;
    case MAT_C_ucZoom:
        xZoom = p_stT->stScaleVector.xX;
        p_stT->eType = MAT_C_ucRotationZoom;
        MAT_fn_vQuatToMatrix(&stRotation, a4_xQuat[0], a4_xQuat[1], a4_xQuat[2], a4_xQuat[3]);
        MAT_fn_vSetScaledRotation(p_stT, &stRotation, 1, xZoom);
        MAT_fn_vRotateTranslation(p_stT);
        break;
    case MAT_C_ucScale:
        p_stT->eType = MAT_C_ucRotationScale;
        MAT_fn_vQuatToMatrix(&stRotation, a4_xQuat[0], a4_xQuat[1], a4_xQuat[2], a4_xQuat[3]);
        MAT_fn_vSetScaledRotation(p_stT, &stRotation, 0, MAT_C_xZero);
        MAT_fn_vRotateTranslation(p_stT);
        break;
    case MAT_C_ucRotationScale:
        R3_CopyWord(&stScale.xX, &p_stT->stScaleVector.xX);
        R3_CopyWord(&stScale.xY, &p_stT->stScaleVector.xY);
        R3_CopyWord(&stScale.xZ, &p_stT->stScaleVector.xZ);
        MAT_fn_vRemoveScale(p_stT, p_stT);
        MAT_fn_vQuatToMatrix(&stRotation, a4_xQuat[0], a4_xQuat[1], a4_xQuat[2], a4_xQuat[3]);
        MAT_fn_vMulByRotation(p_stT, &stRotation);
        MAT_fn_vScale(p_stT, &stScale);
        break;
    case MAT_C_ucRotation:
    case MAT_C_ucRotationZoom:
    case MAT_C_ucRotationScaleComplex:
        MAT_fn_vQuatToMatrix(&stRotation, a4_xQuat[0], a4_xQuat[1], a4_xQuat[2], a4_xQuat[3]);
        MAT_fn_vMulByRotation(p_stT, &stRotation);
        break;
    default:
        break;
    }
}

/* Colonne multipliée par l'inverse de sa norme | EN: Column multiplied by the inverse of its norm */
static void MAT_fn_vNormalizeColumn(MTH4D_tdstVector *p_stCol)
{
    MTH_tdxReal xInv = MAT_C_xOne / (MTH_tdxReal)sqrt((double)(p_stCol->xZ * p_stCol->xZ
                                                               + (p_stCol->xX * p_stCol->xX
                                                                  + p_stCol->xY * p_stCol->xY)));

    p_stCol->xX = p_stCol->xX * xInv;
    p_stCol->xY = p_stCol->xY * xInv;
    p_stCol->xZ = p_stCol->xZ * xInv;
}

/* Orthonormalise la partie 3×3 : J := K ∧ I, I et J normés, K := I ∧ J ; W des colonnes à 0 (1 au passage)
 * EN: Orthonormalizes the 3×3 part: J := K ∧ I, I and J normalized, K := I ∧ J; W of the columns at 0 (1 in
 * passing) */
static void MAT_fn_vOrthonormalize(MTH4D_tdstMatrix *p_stM)
{
    MTH4D_tdstVector *p_stI = &p_stM->stCol_0, *p_stJ = &p_stM->stCol_1, *p_stK = &p_stM->stCol_2;

    p_stJ->xX = R3_FMS(p_stK->xY, p_stI->xZ, p_stK->xZ * p_stI->xY);
    p_stJ->xY = R3_FMS(p_stK->xZ, p_stI->xX, p_stK->xX * p_stI->xZ);
    p_stJ->xZ = R3_FMS(p_stK->xX, p_stI->xY, p_stK->xY * p_stI->xX);
    p_stJ->xW = MAT_C_xOne;
    MAT_fn_vNormalizeColumn(p_stI);
    p_stI->xW = MAT_C_xOne;
    MAT_fn_vNormalizeColumn(p_stJ);
    p_stK->xX = R3_FMS(p_stI->xY, p_stJ->xZ, p_stI->xZ * p_stJ->xY);
    p_stK->xY = R3_FMS(p_stI->xZ, p_stJ->xX, p_stI->xX * p_stJ->xZ);
    p_stK->xZ = R3_FMS(p_stI->xX, p_stJ->xY, p_stI->xY * p_stJ->xX);
    p_stK->xW = MAT_C_xZero;
    p_stJ->xW = MAT_C_xZero;
    p_stI->xW = MAT_C_xZero;
}

/* 0x145870 : renormalise une transformation. Zoom, échelle : partie linéaire remise à l'identité (type
 * translation) ; rotation (après retrait de l'échelle pour les types 6 et 7) : orthonormalisée ; type 8 :
 * rotation reconstruite d'après le quaternion, orthonormalisée, type rotation.
 * EN: renormalizes a transform. Zoom, scale: linear part reset to identity (translation
 * type); rotation (after removing the scale for types 6 and 7): orthonormalized; type 8:
 * rotation rebuilt from the quaternion, orthonormalized, rotation type. */
void MAT_fn_vNormalize(MAT_tdstTransformation *p_stT)
{
    switch (p_stT->eType) {
    case MAT_C_ucZoom:
    case MAT_C_ucScale:
        p_stT->eType = MAT_C_ucTranslation;
        MAT_M_Col(p_stT, 0) = (MTH4D_tdstVector){ MAT_C_xOne, MAT_C_xZero, MAT_C_xZero, MAT_C_xZero };
        MAT_M_Col(p_stT, 1) = (MTH4D_tdstVector){ MAT_C_xZero, MAT_C_xOne, MAT_C_xZero, MAT_C_xZero };
        MAT_M_Col(p_stT, 2) = (MTH4D_tdstVector){ MAT_C_xZero, MAT_C_xZero, MAT_C_xOne, MAT_C_xZero };
        p_stT->stScaleVector = (MTH4D_tdstVector){ MAT_C_xOne, MAT_C_xOne, MAT_C_xOne, MAT_C_xOne };
        break;
    case MAT_C_ucRotationZoom:
    case MAT_C_ucRotationScale:
        MAT_fn_vRemoveScale(p_stT, p_stT);
        /* fall through */
    case MAT_C_ucRotation:
        MAT_fn_vOrthonormalize(&p_stT->stTransformMatrix);
        break;
    case MAT_C_ucRotationScaleComplex:
        MAT_fn_vRebuildRotationFromQuat(p_stT);
        MAT_fn_vOrthonormalize(&p_stT->stTransformMatrix);
        p_stT->stScaleVector = (MTH4D_tdstVector){ MAT_C_xOne, MAT_C_xOne, MAT_C_xOne, MAT_C_xOne };
        p_stT->eType = MAT_C_ucRotation;
        break;
    default:
        break;
    }
}

/* ---- Composition ---- */

extern ubiU32 MAT_g_ulNbComposeGuess;     /* compositions dont le type a été recherché (supposé)
                                           * EN: compositions whose type was searched for (assumed) */
extern ubiU32 MAT_g_ulNbComposeSimplified; /* … et simplifié (supposé) | EN: … and simplified (assumed) */

/* Partie 3×3 (avec les W) de la destination := celle de la source, terme à terme
 * EN: 3×3 part (with the W) of the destination := that of the source, term by term */
static void MAT_fn_vCopyLinearPart(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc)
{
    MTH_tdxReal *p_xDst = &MAT_M_Col(p_stDst, 0).xX;
    MTH_tdxReal *p_xSrc = &MAT_M_Col(p_stSrc, 0).xX;
    ubiS32 i;

    for (i = 0; i < 12; i++)
        p_xDst[i] = p_xSrc[i];
}

/* Colonnes 3×3 de la destination := colonnes de *p_stCols multipliées chacune par une composante de
 * *p_stScaleOf (relue avant chaque colonne) ; W à 1 au passage
 * EN: 3×3 columns of the destination := columns of *p_stCols each multiplied by a component of
 * *p_stScaleOf (reread before each column); W at 1 in passing */
static void MAT_fn_vScaledColumns(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stScaleOf,
                                  MAT_tdstTransformation *p_stCols)
{
    MTH_tdxReal xS;

    xS = p_stScaleOf->stScaleVector.xX;
    MAT_M_Col(p_stDst, 0).xX = xS * MAT_M_Col(p_stCols, 0).xX;
    MAT_M_Col(p_stDst, 0).xY = xS * MAT_M_Col(p_stCols, 0).xY;
    MAT_M_Col(p_stDst, 0).xZ = xS * MAT_M_Col(p_stCols, 0).xZ;
    MAT_M_Col(p_stDst, 0).xW = MAT_C_xOne;
    xS = p_stScaleOf->stScaleVector.xY;
    MAT_M_Col(p_stDst, 1).xX = xS * MAT_M_Col(p_stCols, 1).xX;
    MAT_M_Col(p_stDst, 1).xY = xS * MAT_M_Col(p_stCols, 1).xY;
    MAT_M_Col(p_stDst, 1).xZ = xS * MAT_M_Col(p_stCols, 1).xZ;
    MAT_M_Col(p_stDst, 1).xW = MAT_C_xOne;
    xS = p_stScaleOf->stScaleVector.xZ;
    MAT_M_Col(p_stDst, 2).xX = xS * MAT_M_Col(p_stCols, 2).xX;
    MAT_M_Col(p_stDst, 2).xY = xS * MAT_M_Col(p_stCols, 2).xY;
    MAT_M_Col(p_stDst, 2).xZ = xS * MAT_M_Col(p_stCols, 2).xZ;
    MAT_M_Col(p_stDst, 2).xW = MAT_C_xOne;
}

/* W des trois colonnes à 0 | EN: W of the three columns at 0 */
static void MAT_fn_vClearLinearW(MAT_tdstTransformation *p_stT)
{
    MAT_M_Col(p_stT, 2).xW = MAT_C_xZero;
    MAT_M_Col(p_stT, 1).xW = MAT_C_xZero;
    MAT_M_Col(p_stT, 0).xW = MAT_C_xZero;
}

/* Échelle := produit des échelles de A et B (W = 1) | EN: Scale := product of the scales of A and B (W = 1) */
static void MAT_fn_vMulScales(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stA,
                              MAT_tdstTransformation *p_stB)
{
    p_stDst->stScaleVector.xX = p_stA->stScaleVector.xX * p_stB->stScaleVector.xX;
    p_stDst->stScaleVector.xY = p_stA->stScaleVector.xY * p_stB->stScaleVector.xY;
    p_stDst->stScaleVector.xZ = p_stA->stScaleVector.xZ * p_stB->stScaleVector.xZ;
    p_stDst->stScaleVector.xW = MAT_C_xOne;
}

/* Matrice du résultat := A × B (par un tampon si le résultat recouvre A ou B)
 * EN: Result matrix := A × B (through a buffer if the result overlaps A or B) */
static void MAT_fn_vComposeMatrices(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stA,
                                    MAT_tdstTransformation *p_stB)
{
    MTH4D_tdstMatrix stProduct;

    if (&p_stDst->stTransformMatrix == &p_stA->stTransformMatrix
        || &p_stDst->stTransformMatrix == &p_stB->stTransformMatrix) {
        MTH4D_fn_vSpecializedMulMatrixMatrixWithoutBuffer(&stProduct, &p_stA->stTransformMatrix,
                                                          &p_stB->stTransformMatrix);
        MTH4D_fn_vCopyMatrix(&p_stDst->stTransformMatrix, &stProduct);
    } else {
        MTH4D_fn_vSpecializedMulMatrixMatrixWithoutBuffer(&p_stDst->stTransformMatrix, &p_stA->stTransformMatrix,
                                                          &p_stB->stTransformMatrix);
    }
}

/* Simplifie le type d'un résultat de composition d'après son échelle : échelle uniforme → zoom, zoom 1 →
 * sans échelle (la matrice n'est pas retouchée)
 * EN: Simplifies the type of a composition result according to its scale: uniform scale → zoom, zoom 1 →
 * without scale (the matrix is not touched) */
static void MAT_fn_vSimplifyComposedType(MAT_tdstTransformation *p_stT, ubiU32 *p_ulNbGuess,
                                         ubiU32 *p_ulNbSimplified)
{
    MTH_tdxReal xScaleX;

    (*p_ulNbGuess)++;
    switch ((ubiU32)p_stT->eType) {
    case MAT_C_ucScale:
        xScaleX = p_stT->stScaleVector.xX;
        if (!(MAT_M_bNear(xScaleX, p_stT->stScaleVector.xY) && MAT_M_bNear(xScaleX, p_stT->stScaleVector.xZ)))
            break;
        p_stT->eType = MAT_C_ucZoom;
        (*p_ulNbSimplified)++;
        /* fall through */
    case MAT_C_ucZoom:
        if (MAT_M_bNear(p_stT->stScaleVector.xX, MAT_C_xOne)) {
            p_stT->eType = MAT_C_ucTranslation;
            (*p_ulNbSimplified)++;
        }
        break;
    case MAT_C_ucRotationScale:
        xScaleX = p_stT->stScaleVector.xX;
        if (!(MAT_M_bNear(xScaleX, p_stT->stScaleVector.xY) && MAT_M_bNear(xScaleX, p_stT->stScaleVector.xZ)))
            break;
        p_stT->eType = MAT_C_ucRotationZoom;
        (*p_ulNbSimplified)++;
        /* fall through */
    case MAT_C_ucRotationZoom:
        if (MAT_M_bNear(p_stT->stScaleVector.xX, MAT_C_xOne)) {
            (*p_ulNbSimplified)++;
            p_stT->eType = MAT_C_ucRotation;
        }
        break;
    default:
        break;
    }
}

/* 0x6260 : *p_stDst := A ∘ B pour la partie linéaire ; la translation est celle de B. Le résultat est
 * construit dans un tampon si la destination est A ou B.
 * EN: *p_stDst := A ∘ B for the linear part; the translation is that of B. The result is
 * built in a buffer if the destination is A or B. */
void MAT_fn_vComposeWithoutTranslation(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stA,
                                       MAT_tdstTransformation *p_stB)
{
    MAT_tdstTransformation stBuffer;
    MAT_tdstTransformation *p_stR;
    ACP_tdxBool bMultiply = 0, bGuess = 0;
    ubiS32 lTypeA;

    if (p_stA->eType == MAT_C_ucIdentityMatrix || p_stA->eType == MAT_C_ucTranslation) {
        if (p_stDst != p_stB)
            R3_MemMove(p_stDst, p_stB, sizeof(MAT_tdstTransformation));
        return;
    }
    if (p_stB->eType == MAT_C_ucIdentityMatrix) {
        if (p_stDst != p_stA)
            R3_MemMove(p_stDst, p_stA, sizeof(MAT_tdstTransformation));
        return;
    }
    if (p_stDst == p_stA || p_stDst == p_stB) {
        stBuffer.eType = MAT_C_ucIdentityMatrix;
        p_stR = &stBuffer;
    } else {
        p_stR = p_stDst;
    }
    p_stR->stScaleVector = (MTH4D_tdstVector){ MAT_C_xOne, MAT_C_xOne, MAT_C_xOne, MAT_C_xOne };

    lTypeA = p_stA->eType;
    switch (lTypeA) {
    case MAT_C_ucRotation:
    case MAT_C_ucRotationZoom:
        switch ((ubiU32)p_stB->eType) {
        case MAT_C_ucTranslation:
            p_stR->eType = lTypeA;
            MAT_fn_vCopyLinearPart(p_stR, p_stA);
            R3_MemMove(&p_stR->stScaleVector, &p_stA->stScaleVector, sizeof(MTH4D_tdstVector));
            break;
        case MAT_C_ucRotation:
            p_stR->eType = MAT_C_ucRotation;
            bMultiply = 1;
            p_stR->stScaleVector = (MTH4D_tdstVector){ MAT_C_xOne, MAT_C_xOne, MAT_C_xOne, MAT_C_xOne };
            break;
        case MAT_C_ucZoom:
            p_stR->eType = MAT_C_ucRotationZoom;
            MAT_fn_vScaledColumns(p_stR, p_stB, p_stA);
            R3_MemMove(&p_stR->stTransformMatrix.stCol_3, &p_stA->stTransformMatrix.stCol_3,
                       sizeof(MTH4D_tdstVector));
            MAT_fn_vClearLinearW(p_stR);
            bGuess = 1;
            MAT_fn_vMulScales(p_stR, p_stA, p_stB);
            break;
        case MAT_C_ucRotationZoom:
            p_stR->eType = MAT_C_ucRotationZoom;
            bMultiply = 1;
            bGuess = 1;
            MAT_fn_vMulScales(p_stR, p_stA, p_stB);
            break;
        case MAT_C_ucScale:
        case MAT_C_ucRotationScale:
            p_stR->eType = MAT_C_ucRotationScale;
            bMultiply = 1;
            bGuess = 1;
            MAT_fn_vMulScales(p_stR, p_stA, p_stB);
            break;
        case MAT_C_ucRotationScaleComplex:
            p_stR->eType = MAT_C_ucRotationScaleComplex;
            R3_MemMove(&p_stR->stScaleVector, &p_stB->stScaleVector, sizeof(MTH4D_tdstVector));
            bMultiply = 1;
            break;
        default:
            break;
        }
        break;
    case MAT_C_ucZoom:
        switch (p_stB->eType) {
        case MAT_C_ucTranslation:
            p_stR->eType = lTypeA;
            MAT_fn_vCopyLinearPart(p_stR, p_stA);
            R3_MemMove(&p_stR->stScaleVector, &p_stA->stScaleVector, sizeof(MTH4D_tdstVector));
            break;
        case MAT_C_ucRotation:
            p_stR->eType = MAT_C_ucRotationZoom;
            MAT_fn_vScaledColumns(p_stR, p_stA, p_stB);
            R3_MemMove(&p_stR->stTransformMatrix.stCol_3, &p_stB->stTransformMatrix.stCol_3,
                       sizeof(MTH4D_tdstVector));
            MAT_fn_vClearLinearW(p_stR);
            R3_MemMove(&p_stR->stScaleVector, &p_stA->stScaleVector, sizeof(MTH4D_tdstVector));
            break;
        case MAT_C_ucZoom:
        case MAT_C_ucScale:
        case MAT_C_ucRotationZoom:
        case MAT_C_ucRotationScale:
        case MAT_C_ucRotationScaleComplex:
            p_stR->eType = p_stB->eType;
            MAT_fn_vScaledColumns(p_stR, p_stA, p_stB);
            R3_MemMove(&p_stR->stTransformMatrix.stCol_3, &p_stB->stTransformMatrix.stCol_3,
                       sizeof(MTH4D_tdstVector));
            MAT_fn_vClearLinearW(p_stR);
            bGuess = 1;
            if (p_stB->eType != MAT_C_ucRotationScaleComplex)
                MAT_fn_vMulScales(p_stR, p_stA, p_stB);
            break;
        default:
            break;
        }
        break;
    case MAT_C_ucScale:
    case MAT_C_ucRotationScale:
    case MAT_C_ucRotationScaleComplex:
        switch (p_stB->eType) {
        case MAT_C_ucTranslation:
            p_stR->eType = lTypeA;
            MAT_fn_vCopyLinearPart(p_stR, p_stA);
            R3_MemMove(&p_stR->stScaleVector, &p_stA->stScaleVector, sizeof(MTH4D_tdstVector));
            break;
        case MAT_C_ucZoom:
        case MAT_C_ucScale:
            p_stR->eType = lTypeA;
            bMultiply = 1;
            bGuess = 1;
            MAT_fn_vMulScales(p_stR, p_stA, p_stB);
            break;
        case MAT_C_ucRotation:
        case MAT_C_ucRotationZoom:
        case MAT_C_ucRotationScale:
        case MAT_C_ucRotationScaleComplex:
            p_stR->eType = MAT_C_ucRotationScaleComplex;
            R3_MemMove(&p_stR->stScaleVector, &p_stB->stScaleVector, sizeof(MTH4D_tdstVector));
            bMultiply = 1;
            bGuess = 1;
            break;
        default:
            break;
        }
        break;
    default:
        break;
    }

    if (bMultiply)
        MAT_fn_vComposeMatrices(p_stR, p_stA, p_stB);
    R3_MemMove(&p_stR->stTransformMatrix.stCol_3, &p_stB->stTransformMatrix.stCol_3, sizeof(MTH4D_tdstVector));
    if (bGuess)
        MAT_fn_vSimplifyComposedType(p_stR, &MAT_g_ulNbComposeGuess, &MAT_g_ulNbComposeSimplified);
    if (p_stDst != p_stR)
        R3_MemMove(p_stDst, p_stR, sizeof(MAT_tdstTransformation));
}

extern ubiU32 MAT_g_ulNbFullComposeGuess;      /* même chose pour MAT_fn_vCompose (supposé)
                                                * EN: same thing for MAT_fn_vCompose (assumed) */
extern ubiU32 MAT_g_ulNbFullComposeSimplified;

/* Ligne i (0 à 3) de A × V, V vecteur homogène : A.c1[i]·y, + A.c0[i]·x, + A.c2[i]·z, + A.c3[i]·w
 * EN: Row i (0 to 3) of A × V, V homogeneous vector: A.c1[i]·y, + A.c0[i]·x, + A.c2[i]·z, + A.c3[i]·w */
#define MAT_M_RowTimesVector(p_stM, i, p_stV) \
    R3_FMA((&(p_stM)->stCol_3.xX)[i], (p_stV)->xW, \
           R3_FMA((&(p_stM)->stCol_2.xX)[i], (p_stV)->xZ, \
                  R3_FMA((&(p_stM)->stCol_0.xX)[i], (p_stV)->xX, (&(p_stM)->stCol_1.xX)[i] * (p_stV)->xY)))

/* Translation du résultat := A × (translation de B, homogène) ; W remis à 1 ensuite
 * EN: Result translation := A × (translation of B, homogeneous); W reset to 1 afterward */
static void MAT_fn_vComposeTranslation(MAT_tdstTransformation *p_stR, MAT_tdstTransformation *p_stA,
                                       MTH4D_tdstVector *p_stV)
{
    MTH4D_tdstMatrix *p_stMA = &p_stA->stTransformMatrix;

    MAT_M_Col(p_stR, 3).xX = MAT_M_RowTimesVector(p_stMA, 0, p_stV);
    MAT_M_Col(p_stR, 3).xY = MAT_M_RowTimesVector(p_stMA, 1, p_stV);
    MAT_M_Col(p_stR, 3).xZ = MAT_M_RowTimesVector(p_stMA, 2, p_stV);
    MAT_M_Col(p_stR, 3).xW = MAT_M_RowTimesVector(p_stMA, 3, p_stV);
    MAT_M_Col(p_stR, 3).xW = MAT_C_xOne;
}

/* 0x6f90 : *p_stDst := A ∘ B (B appliquée d'abord). Le type du résultat est déduit des deux types ; le
 * résultat est construit dans un tampon si la destination est A ou B.
 * EN: *p_stDst := A ∘ B (B applied first). The result type is deduced from the two types; the
 * result is built in a buffer if the destination is A or B. */
void MAT_fn_vCompose(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stA, MAT_tdstTransformation *p_stB)
{
    MAT_tdstTransformation stBuffer;
    MAT_tdstTransformation *p_stR;
    MTH4D_tdstVector stTranslation;
    ACP_tdxBool bMultiply = 0, bTransform = 0, bGuess = 0;
    ubiS32 lTypeA;

    if (p_stA->eType == MAT_C_ucIdentityMatrix) {
        R3_MemMove(p_stDst, p_stB, sizeof(MAT_tdstTransformation));
        return;
    }
    if (p_stB->eType == MAT_C_ucIdentityMatrix) {
        R3_MemMove(p_stDst, p_stA, sizeof(MAT_tdstTransformation));
        return;
    }
    if (p_stDst == p_stA || p_stDst == p_stB) {
        stBuffer.eType = MAT_C_ucIdentityMatrix;
        p_stR = &stBuffer;
    } else {
        p_stR = p_stDst;
    }

    lTypeA = p_stA->eType;
    switch (lTypeA) {
    case MAT_C_ucTranslation:
        /* translations ajoutées, partie linéaire de B | EN: translations added, linear part of B */
        p_stR->eType = p_stB->eType;
        MAT_M_Col(p_stR, 3).xX = MAT_M_Col(p_stA, 3).xX + MAT_M_Col(p_stB, 3).xX;
        MAT_M_Col(p_stR, 3).xY = MAT_M_Col(p_stA, 3).xY + MAT_M_Col(p_stB, 3).xY;
        MAT_M_Col(p_stR, 3).xZ = MAT_M_Col(p_stA, 3).xZ + MAT_M_Col(p_stB, 3).xZ;
        MAT_M_Col(p_stR, 3).xW = MAT_C_xOne;
        MAT_fn_vCopyLinearPart(p_stR, p_stB);
        R3_MemMove(&p_stR->stScaleVector, &p_stB->stScaleVector, sizeof(MTH4D_tdstVector));
        break;
    case MAT_C_ucRotation:
    case MAT_C_ucRotationZoom:
        bTransform = 1;
        switch ((ubiU32)p_stB->eType) {
        case MAT_C_ucTranslation:
            p_stR->eType = lTypeA;
            MAT_fn_vCopyLinearPart(p_stR, p_stA);
            R3_MemMove(&p_stR->stScaleVector, &p_stA->stScaleVector, sizeof(MTH4D_tdstVector));
            break;
        case MAT_C_ucRotation:
            p_stR->eType = lTypeA;
            bMultiply = 1;
            R3_MemMove(&p_stR->stScaleVector, &p_stA->stScaleVector, sizeof(MTH4D_tdstVector));
            break;
        case MAT_C_ucZoom:
        case MAT_C_ucRotationZoom:
            p_stR->eType = MAT_C_ucRotationZoom;
            bMultiply = 1;
            bGuess = 1;
            MAT_fn_vMulScales(p_stR, p_stA, p_stB);
            break;
        case MAT_C_ucScale:
        case MAT_C_ucRotationScale:
            p_stR->eType = MAT_C_ucRotationScale;
            bMultiply = 1;
            bGuess = 1;
            MAT_fn_vMulScales(p_stR, p_stA, p_stB);
            break;
        case MAT_C_ucRotationScaleComplex:
            p_stR->eType = MAT_C_ucRotationScaleComplex;
            R3_MemMove(&p_stR->stScaleVector, &p_stB->stScaleVector, sizeof(MTH4D_tdstVector));
            bMultiply = 1;
            break;
        default:
            break;
        }
        break;
    case MAT_C_ucZoom:
        bTransform = 1;
        switch (p_stB->eType) {
        case MAT_C_ucTranslation:
            p_stR->eType = lTypeA;
            MAT_fn_vCopyLinearPart(p_stR, p_stA);
            R3_MemMove(&p_stR->stScaleVector, &p_stA->stScaleVector, sizeof(MTH4D_tdstVector));
            break;
        case MAT_C_ucRotation:
            p_stR->eType = MAT_C_ucRotationZoom;
            R3_MemMove(&p_stR->stScaleVector, &p_stA->stScaleVector, sizeof(MTH4D_tdstVector));
            bMultiply = 1;
            break;
        case MAT_C_ucZoom:
        case MAT_C_ucScale:
        case MAT_C_ucRotationZoom:
        case MAT_C_ucRotationScale:
            bGuess = 1;
            /* fall through */
        case MAT_C_ucRotationScaleComplex:
            /* échelle de B seule (comme l'original) | EN: scale of B only (like the original) */
            p_stR->eType = p_stB->eType;
            R3_MemMove(&p_stR->stScaleVector, &p_stB->stScaleVector, sizeof(MTH4D_tdstVector));
            bMultiply = 1;
            break;
        default:
            break;
        }
        break;
    case MAT_C_ucScale:
    case MAT_C_ucRotationScale:
    case MAT_C_ucRotationScaleComplex:
        bTransform = 1;
        switch (p_stB->eType) {
        case MAT_C_ucTranslation:
            p_stR->eType = lTypeA;
            MAT_fn_vCopyLinearPart(p_stR, p_stA);
            R3_MemMove(&p_stR->stScaleVector, &p_stA->stScaleVector, sizeof(MTH4D_tdstVector));
            break;
        case MAT_C_ucZoom:
        case MAT_C_ucScale:
            p_stR->eType = lTypeA;
            bMultiply = 1;
            bGuess = 1;
            MAT_fn_vMulScales(p_stR, p_stA, p_stB);
            break;
        case MAT_C_ucRotation:
        case MAT_C_ucRotationZoom:
        case MAT_C_ucRotationScale:
            bGuess = 1;
            /* fall through */
        case MAT_C_ucRotationScaleComplex:
            p_stR->eType = MAT_C_ucRotationScaleComplex;
            R3_MemMove(&p_stR->stScaleVector, &p_stB->stScaleVector, sizeof(MTH4D_tdstVector));
            bMultiply = 1;
            break;
        default:
            break;
        }
        break;
    default:
        break;
    }

    if (bMultiply) {
        MAT_fn_vComposeMatrices(p_stR, p_stA, p_stB);
    } else if (bTransform) {
        /* partie linéaire déjà en place : seule la translation est transformée
         * EN: linear part already in place: only the translation is transformed */
        if (&MAT_M_Col(p_stB, 3) == &MAT_M_Col(p_stR, 3)) {
            R3_MemMove(&stTranslation, &MAT_M_Col(p_stB, 3), sizeof(MTH4D_tdstVector));
            MAT_fn_vComposeTranslation(p_stR, p_stA, &stTranslation);
        } else {
            MAT_fn_vComposeTranslation(p_stR, p_stA, &MAT_M_Col(p_stB, 3));
        }
    }
    if (bGuess)
        MAT_fn_vSimplifyComposedType(p_stR, &MAT_g_ulNbFullComposeGuess, &MAT_g_ulNbFullComposeSimplified);
    if (p_stDst != p_stR)
        R3_MemMove(p_stDst, p_stR, sizeof(MAT_tdstTransformation));
}

/* ---- Inversion ---- */

/* Partie linéaire transposée : sur place (échange des termes symétriques) si destination = source, sinon
 * copie terme à terme dans l'ordre de l'original (recouvrement partiel possible ; W et translation recopiés)
 * EN: Transposed linear part: in place (swap of the symmetric terms) if destination = source, otherwise
 * term-by-term copy in the original's order (partial overlap possible; W and translation copied) */
static void MAT_fn_vTransposeLinear(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc)
{
    MTH4D_tdstMatrix *p_stM = &p_stDst->stTransformMatrix;
    MTH4D_tdstMatrix *p_stS = &p_stSrc->stTransformMatrix;
    MTH_tdxReal xTmp;

    if (p_stM == p_stS) {
        xTmp = p_stS->stCol_0.xY;
        p_stS->stCol_0.xY = p_stS->stCol_1.xX;
        p_stS->stCol_1.xX = xTmp;
        xTmp = p_stS->stCol_0.xZ;
        p_stS->stCol_0.xZ = p_stS->stCol_2.xX;
        p_stS->stCol_2.xX = xTmp;
        xTmp = p_stS->stCol_1.xZ;
        p_stS->stCol_1.xZ = p_stS->stCol_2.xY;
        p_stS->stCol_2.xY = xTmp;
        return;
    }
    p_stM->stCol_0.xX = p_stS->stCol_0.xX;
    p_stM->stCol_0.xY = p_stS->stCol_1.xX;
    p_stM->stCol_0.xZ = p_stS->stCol_2.xX;
    p_stM->stCol_0.xW = p_stS->stCol_0.xW;
    p_stM->stCol_1.xX = p_stS->stCol_0.xY;
    p_stM->stCol_1.xY = p_stS->stCol_1.xY;
    p_stM->stCol_1.xZ = p_stS->stCol_2.xY;
    p_stM->stCol_1.xW = p_stS->stCol_1.xW;
    p_stM->stCol_2.xX = p_stS->stCol_0.xZ;
    p_stM->stCol_2.xY = p_stS->stCol_1.xZ;
    p_stM->stCol_2.xZ = p_stS->stCol_2.xZ;
    p_stM->stCol_2.xW = p_stS->stCol_2.xW;
    p_stM->stCol_3.xX = p_stS->stCol_3.xX;
    p_stM->stCol_3.xY = p_stS->stCol_3.xY;
    p_stM->stCol_3.xZ = p_stS->stCol_3.xZ;
    p_stM->stCol_3.xW = p_stS->stCol_3.xW;
}

/* Translation inverse : -T de la source, tournée par la partie linéaire (déjà inversée) de la destination
 * EN: Inverse translation: -T of the source, rotated by the (already inverted) linear part of the destination */
static void MAT_fn_vInvertTranslation(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc)
{
    MAT_fn_vSetOppositeTranslation(p_stDst, p_stSrc);
    MAT_fn_vRotateTranslation(p_stDst);
}

/* Inverse d'une rotation pure : transposée, translation -Rᵗ·T, échelle 1
 * EN: Inverse of a pure rotation: transpose, translation -Rᵗ·T, scale 1 */
static void MAT_fn_vInvertPureRotation(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc)
{
    p_stDst->eType = MAT_C_ucRotation;
    MAT_fn_vTransposeLinear(p_stDst, p_stSrc);
    MAT_fn_vInvertTranslation(p_stDst, p_stSrc);
    p_stDst->stScaleVector = (MTH4D_tdstVector){ MAT_C_xOne, MAT_C_xOne, MAT_C_xOne, MAT_C_xOne };
}

/* 0x145460 : inverse d'une transformation, en supposant que sa partie linéaire est une rotation.
 * Identité : identité ; translation, zoom, échelle : translation opposée (sans échelle) ; rotation
 * (après retrait de l'échelle pour les types 6 et 7) : transposée, translation -Rᵗ·T ; type 8 : erreur
 * signalée, identité.
 * EN: inverse of a transform, assuming that its linear part is a rotation.
 * Identity: identity; translation, zoom, scale: opposite translation (without scale); rotation
 * (after removing the scale for types 6 and 7): transpose, translation -Rᵗ·T; type 8: error
 * reported, identity. */
void MAT_fn_vInvertRotation(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc)
{
    switch (p_stSrc->eType) {
    case MAT_C_ucIdentityMatrix:
        if (p_stDst != p_stSrc)
            MAT_fn_vSetIdentity(p_stDst);
        return;
    case MAT_C_ucTranslation:
        if (p_stDst == p_stSrc) {
            MAT_fn_vSetOppositeTranslation(p_stDst, p_stSrc);
            return;
        }
        /* fall through */
    case MAT_C_ucZoom:
    case MAT_C_ucScale:
        p_stDst->eType = MAT_C_ucTranslation;
        MAT_M_Col(p_stDst, 0) = (MTH4D_tdstVector){ MAT_C_xOne, MAT_C_xZero, MAT_C_xZero, MAT_C_xZero };
        MAT_M_Col(p_stDst, 1) = (MTH4D_tdstVector){ MAT_C_xZero, MAT_C_xOne, MAT_C_xZero, MAT_C_xZero };
        MAT_M_Col(p_stDst, 2) = (MTH4D_tdstVector){ MAT_C_xZero, MAT_C_xZero, MAT_C_xOne, MAT_C_xZero };
        p_stDst->stScaleVector = (MTH4D_tdstVector){ MAT_C_xOne, MAT_C_xOne, MAT_C_xOne, MAT_C_xOne };
        MAT_fn_vSetOppositeTranslation(p_stDst, p_stSrc);
        return;
    case MAT_C_ucRotationZoom:
    case MAT_C_ucRotationScale:
        MAT_fn_vRemoveScale(p_stDst, p_stSrc);
        p_stSrc = p_stDst;
        /* fall through */
    case MAT_C_ucRotation:
        break;
    case MAT_C_ucRotationScaleComplex:
        MAT_fn_vSignalBadType();
        if (p_stDst != p_stSrc)
            MAT_fn_vSetIdentity(p_stDst);
        return;
    default:
        return;
    }

    MAT_fn_vInvertPureRotation(p_stDst, p_stSrc);
}

/* Inverse de la partie 3×3 par les cofacteurs (type 8 de MAT_fn_vFastInvert) : chaque terme est lu dans la
 * source au moment où l'original le lit (la destination peut être la source) ; renvoie 1 / déterminant
 * EN: Inverse of the 3×3 part by cofactors (type 8 of MAT_fn_vFastInvert): each term is read from the
 * source at the moment the original reads it (the destination may be the source); returns 1 / determinant */
static MTH_tdxReal MAT_fn_xCofactorInverse(MTH4D_tdstMatrix *p_stD, MTH4D_tdstMatrix *p_stS)
{
    MTH_tdxReal xCof, xDet, xC01;

    xCof = R3_FMS(p_stS->stCol_1.xY, p_stS->stCol_2.xZ, p_stS->stCol_1.xZ * p_stS->stCol_2.xY);
    p_stD->stCol_0.xX = xCof;
    xDet = p_stS->stCol_0.xX * xCof;
    xCof = R3_FMS(p_stS->stCol_1.xZ, p_stS->stCol_2.xX, p_stS->stCol_1.xX * p_stS->stCol_2.xZ);
    p_stD->stCol_1.xX = xCof;
    xDet = R3_FMA(p_stS->stCol_0.xY, xCof, xDet);
    xCof = R3_FMS(p_stS->stCol_1.xX, p_stS->stCol_2.xY, p_stS->stCol_1.xY * p_stS->stCol_2.xX);
    p_stD->stCol_2.xX = xCof;
    xDet = R3_FMA(p_stS->stCol_0.xZ, xCof, xDet);
    xC01 = R3_FMS(p_stS->stCol_0.xZ, p_stS->stCol_2.xY, p_stS->stCol_0.xY * p_stS->stCol_2.xZ);
    p_stD->stCol_0.xY = xC01;
    p_stD->stCol_0.xZ = R3_FMS(p_stS->stCol_0.xY, p_stS->stCol_1.xZ, p_stS->stCol_0.xZ * p_stS->stCol_1.xY);
    p_stD->stCol_1.xY = R3_FMS(p_stS->stCol_0.xX, p_stS->stCol_2.xZ, p_stS->stCol_0.xZ * p_stS->stCol_2.xX);
    p_stD->stCol_1.xZ = R3_FMS(p_stS->stCol_0.xZ, p_stS->stCol_1.xX, p_stS->stCol_0.xX * p_stS->stCol_1.xZ);
    p_stD->stCol_2.xY = R3_FMS(p_stS->stCol_0.xY, p_stS->stCol_2.xX, p_stS->stCol_0.xX * p_stS->stCol_2.xY);
    p_stD->stCol_2.xZ = R3_FMS(p_stS->stCol_0.xX, p_stS->stCol_1.xY, p_stS->stCol_0.xY * p_stS->stCol_1.xX);
    return MAT_C_xOne / xDet;
}

/* Inverse selon le type. Identité ; translation : opposée ; zoom, échelle : diagonale et
 * échelle inversées, translation opposée multipliée par l'échelle inverse ; rotation : transposée ; rotation
 * + zoom : transposée / zoom² ; rotation + échelle : colonnes / échelle², transposée (le résultat est de
 * type 8, vecteur d'échelle non touché) ; type 8 : inverse par les cofacteurs.
 * Partie commune de MAT_fn_vFastInvert et MAT_fn_vInvert (qui ne diffèrent que pour la rotation + échelle).
 *
 * EN: Inverse according to the type. Identity; translation: opposite; zoom, scale: diagonal and
 * scale inverted, opposite translation multiplied by the inverse scale; rotation: transpose; rotation
 * + zoom: transpose / zoom²; rotation + scale: columns / scale², transposed (the result is of
 * type 8, scale vector not touched); type 8: inverse by cofactors.
 * Common part of MAT_fn_vFastInvert and MAT_fn_vInvert (which differ only for rotation + scale). */
static void MAT_fn_vInvertByType(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc,
                                 ACP_tdxBool bKeepQuaternion)
{
    MTH4D_tdstMatrix *p_stM = &p_stDst->stTransformMatrix;
    MTH_tdxReal xInv, xInvX, xInvY, xInvZ, xNegZ;
    MTH_tdxReal xQuatX, xQuatY, xQuatZ, xQuatW;

    switch ((ubiU32)p_stSrc->eType) {
    case MAT_C_ucIdentityMatrix:
        if (p_stDst != p_stSrc)
            MAT_fn_vSetIdentity(p_stDst);
        break;
    case MAT_C_ucTranslation:
        if (p_stDst != p_stSrc) {
            MAT_fn_vSetIdentity(p_stDst);
            p_stDst->eType = MAT_C_ucTranslation;
        }
        MAT_fn_vSetOppositeTranslation(p_stDst, p_stSrc);
        break;
    case MAT_C_ucZoom:
    case MAT_C_ucScale:
        if (p_stDst != p_stSrc)
            R3_MemMove(p_stDst, p_stSrc, sizeof(MAT_tdstTransformation));
        xInv = MAT_C_xOne / MAT_M_Col(p_stSrc, 0).xX;
        MAT_M_Col(p_stDst, 0).xX = xInv;
        p_stDst->stScaleVector.xX = xInv;
        xInv = MAT_C_xOne / MAT_M_Col(p_stSrc, 1).xY;
        MAT_M_Col(p_stDst, 1).xY = xInv;
        p_stDst->stScaleVector.xY = xInv;
        xInv = MAT_C_xOne / MAT_M_Col(p_stSrc, 2).xZ;
        MAT_M_Col(p_stDst, 2).xZ = xInv;
        p_stDst->stScaleVector.xZ = xInv;
        MAT_M_Col(p_stDst, 3).xX = -MAT_M_Col(p_stSrc, 3).xX;
        MAT_M_Col(p_stDst, 3).xY = -MAT_M_Col(p_stSrc, 3).xY;
        xNegZ = -MAT_M_Col(p_stSrc, 3).xZ;
        MAT_M_Col(p_stDst, 3).xX = MAT_M_Col(p_stDst, 3).xX * p_stDst->stScaleVector.xX;
        MAT_M_Col(p_stDst, 3).xY = MAT_M_Col(p_stDst, 3).xY * p_stDst->stScaleVector.xY;
        MAT_M_Col(p_stDst, 3).xZ = xNegZ * p_stDst->stScaleVector.xZ;
        MAT_M_Col(p_stDst, 3).xW = MAT_C_xOne;
        break;
    case MAT_C_ucRotation:
        MAT_fn_vInvertPureRotation(p_stDst, p_stSrc);
        break;
    case MAT_C_ucRotationZoom:
        p_stDst->eType = MAT_C_ucRotationZoom;
        MAT_fn_vTransposeLinear(p_stDst, p_stSrc);
        xInv = MAT_C_xOne / (p_stSrc->stScaleVector.xX * p_stSrc->stScaleVector.xX);
        MAT_M_MulColumnXYZ(p_stM->stCol_0, xInv);
        MAT_M_MulColumnXYZ(p_stM->stCol_1, xInv);
        MAT_M_MulColumnXYZ(p_stM->stCol_2, xInv);
        MAT_fn_vClearLinearW(p_stDst);
        xInv = MAT_C_xOne / p_stSrc->stScaleVector.xX;
        p_stDst->stScaleVector = (MTH4D_tdstVector){ xInv, xInv, xInv, MAT_C_xOne };
        MAT_fn_vInvertTranslation(p_stDst, p_stSrc);
        break;
    case MAT_C_ucRotationScale:
        if (bKeepQuaternion) {
            /* MAT_fn_vInvert : quaternion de la rotation inverse, gardé dans le vecteur d'échelle
             * EN: MAT_fn_vInvert: quaternion of the inverse rotation, kept in the scale vector */
            MAT_fn_vInvertRotation(p_stDst, p_stSrc);
            MAT_fn_v_MatrixToQuat(p_stM, &xQuatX, &xQuatY, &xQuatZ, &xQuatW);
        }
        p_stDst->eType = MAT_C_ucRotationScaleComplex;
        xInvX = MAT_C_xOne / (p_stSrc->stScaleVector.xX * p_stSrc->stScaleVector.xX);
        xInvY = MAT_C_xOne / (p_stSrc->stScaleVector.xY * p_stSrc->stScaleVector.xY);
        xInvZ = MAT_C_xOne / (p_stSrc->stScaleVector.xZ * p_stSrc->stScaleVector.xZ);
        p_stM->stCol_0.xX = xInvX * MAT_M_Col(p_stSrc, 0).xX;
        p_stM->stCol_0.xY = xInvX * MAT_M_Col(p_stSrc, 0).xY;
        p_stM->stCol_0.xZ = xInvX * MAT_M_Col(p_stSrc, 0).xZ;
        p_stM->stCol_0.xW = MAT_C_xOne;
        p_stM->stCol_1.xX = xInvY * MAT_M_Col(p_stSrc, 1).xX;
        p_stM->stCol_1.xY = xInvY * MAT_M_Col(p_stSrc, 1).xY;
        p_stM->stCol_1.xZ = xInvY * MAT_M_Col(p_stSrc, 1).xZ;
        p_stM->stCol_1.xW = MAT_C_xOne;
        p_stM->stCol_2.xX = xInvZ * MAT_M_Col(p_stSrc, 2).xX;
        p_stM->stCol_2.xY = xInvZ * MAT_M_Col(p_stSrc, 2).xY;
        p_stM->stCol_2.xZ = xInvZ * MAT_M_Col(p_stSrc, 2).xZ;
        p_stM->stCol_2.xW = MAT_C_xOne;
        R3_MemMove(&p_stM->stCol_3, &MAT_M_Col(p_stSrc, 3), sizeof(MTH4D_tdstVector));
        MAT_fn_vClearLinearW(p_stDst);
        MAT_fn_vTransposeLinear(p_stDst, p_stDst);
        MAT_fn_vInvertTranslation(p_stDst, p_stSrc);
        if (bKeepQuaternion)
            p_stDst->stScaleVector = (MTH4D_tdstVector){ xQuatX, xQuatY, xQuatZ, xQuatW };
        break;
    case MAT_C_ucRotationScaleComplex:
        p_stDst->eType = MAT_C_ucRotationScaleComplex;
        xInv = MAT_fn_xCofactorInverse(p_stM, &p_stSrc->stTransformMatrix);
        MTH4D_fn_vMulScalarMatrix(p_stM, xInv, p_stM);
        MAT_fn_vClearLinearW(p_stDst);
        MTH4D_fn_vNegVector(&p_stM->stCol_3, &MAT_M_Col(p_stSrc, 3));
        MTH4D_fn_vMulMatrixVector(&p_stM->stCol_3, p_stM, &p_stM->stCol_3);
        /* puis recalculée comme pour les autres types (le résultat précédent est écrasé)
         * EN: then recomputed as for the other types (the previous result is overwritten) */
        MAT_fn_vInvertTranslation(p_stDst, p_stSrc);
        break;
    default:
        break;
    }
}

/* 0x7920 : inverse rapide (MAT_fn_vInvertByType ; rotation + échelle : vecteur d'échelle non tenu à jour)
 * EN: fast inverse (MAT_fn_vInvertByType; rotation + scale: scale vector not kept up to date) */
void MAT_fn_vFastInvert(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc)
{
    MAT_fn_vInvertByType(p_stDst, p_stSrc, 0);
}

/* 0x86f0 : inverse (MAT_fn_vInvertByType) ; rotation + échelle : le résultat (type 8) garde dans son vecteur
 * d'échelle le quaternion de la rotation inverse
 * EN: inverse (MAT_fn_vInvertByType); rotation + scale: the result (type 8) keeps in its scale
 * vector the quaternion of the inverse rotation */
void MAT_fn_vInvert(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc)
{
    MAT_fn_vInvertByType(p_stDst, p_stSrc, 1);
}

/* ======================================================================================================
 * Vague 7
 * ======================================================================================================
 * EN: ======================================================================================================
 * Wave 7
 * ====================================================================================================== */

/* Norme à partir du carré, comme CodeWarrior la calcule en ligne : x * 1/racine(x), sauf pour 0 et 1
 * EN: Norm from the square, as CodeWarrior computes it inline: x * 1/sqrt(x), except for 0 and 1 */
static MTH_tdxReal MAT_fn_xSqrtInline(MTH_tdxReal xSq)
{
    if (xSq == MAT_C_xZero || xSq == MAT_C_xOne)
        return xSq;
    return xSq * MAT_fn_xInvSqrt(xSq);
}

/* Colonne de la matrice : recopie du vecteur (mots bruts) s'il est donné, sinon valeur par défaut ; W = 1 puis 0
 * (l'original écrit 1 puis réécrit 0 : seule la colonne de translation garde W = 1)
 * EN: Matrix column: copy of the vector (raw words) if given, otherwise default value; W = 1 then 0
 * (the original writes 1 then rewrites 0: only the translation column keeps W = 1) */
static inline void MAT_fn_vInitColumn(MTH4D_tdstVector *p_stCol, MTH3D_tdstVector *p_stSrc, MTH_tdxReal xX,
                                      MTH_tdxReal xY, MTH_tdxReal xZ)
{
    if (p_stSrc != NULL) {
        R3_CopyWord(&p_stCol->xX, &p_stSrc->xX);
        R3_CopyWord(&p_stCol->xY, &p_stSrc->xY);
        R3_CopyWord(&p_stCol->xZ, &p_stSrc->xZ);
    } else {
        p_stCol->xX = xX;
        p_stCol->xZ = xZ;
        p_stCol->xY = xY;
    }
    p_stCol->xW = MAT_C_xOne;
}

/* 0x5520 : initialise une transformation d'un type donné à partir de ses trois vecteurs de base et de sa
 * translation (vecteur absent : base par défaut, translation nulle), puis le vecteur d'échelle selon le type :
 * identité, translation, rotation : 1 ; zoom, échelle : diagonale ; rotation + zoom/échelle : normes des
 * colonnes ; type 8 ou invalide : inchangé.
 * EN: initializes a transform of a given type from its three basis vectors and its
 * translation (vector absent: default basis, zero translation), then the scale vector according to the
 * type:
 * identity, translation, rotation: 1; zoom, scale: diagonal; rotation + zoom/scale: column
 * norms; type 8 or invalid: unchanged. */
void MAT_fn_vInitTransformationAndType(MAT_tdstTransformation *p_stT, ubiS32 eType, MTH3D_tdstVector *p_stI,
                                       MTH3D_tdstVector *p_stJ, MTH3D_tdstVector *p_stK,
                                       MTH3D_tdstVector *p_stTranslation)
{
    MTH4D_tdstMatrix *p_stM = &p_stT->stTransformMatrix;
    MTH_tdxReal xNorm0, xNorm1, xNorm2;

    p_stT->eType = eType;
    /* sic : bases par défaut J = (0, 0, 1) et K = (0, 1, 0), échangées par rapport au repère direct attendu
     * EN: sic: default bases J = (0, 0, 1) and K = (0, 1, 0), swapped relative to the expected right-handed frame */
    MAT_fn_vInitColumn(&p_stM->stCol_0, p_stI, MAT_C_xOne, MAT_C_xZero, MAT_C_xZero);
    p_stM->stCol_0.xW = MAT_C_xZero;
    MAT_fn_vInitColumn(&p_stM->stCol_1, p_stJ, MAT_C_xZero, MAT_C_xZero, MAT_C_xOne);
    p_stM->stCol_1.xW = MAT_C_xZero;
    MAT_fn_vInitColumn(&p_stM->stCol_2, p_stK, MAT_C_xZero, MAT_C_xOne, MAT_C_xZero);
    p_stM->stCol_2.xW = MAT_C_xZero;
    MAT_fn_vInitColumn(&p_stM->stCol_3, p_stTranslation, MAT_C_xZero, MAT_C_xZero, MAT_C_xZero);

    switch (eType) {
    case MAT_C_ucIdentityMatrix:
    case MAT_C_ucTranslation:
    case MAT_C_ucRotation:
        p_stT->stScaleVector = (MTH4D_tdstVector){ MAT_C_xOne, MAT_C_xOne, MAT_C_xOne, MAT_C_xOne };
        break;
    case MAT_C_ucZoom:
    case MAT_C_ucScale:
        p_stT->stScaleVector = (MTH4D_tdstVector){ p_stM->stCol_0.xX, p_stM->stCol_1.xY, p_stM->stCol_2.xZ,
                                                   MAT_C_xOne };
        break;
    case MAT_C_ucRotationZoom:
    case MAT_C_ucRotationScale:
        xNorm2 = MAT_fn_xSqrtInline(p_stM->stCol_2.xZ * p_stM->stCol_2.xZ
                                    + (p_stM->stCol_2.xX * p_stM->stCol_2.xX
                                       + p_stM->stCol_2.xY * p_stM->stCol_2.xY));
        xNorm1 = MAT_fn_xSqrtInline(p_stM->stCol_1.xZ * p_stM->stCol_1.xZ
                                    + (p_stM->stCol_1.xX * p_stM->stCol_1.xX
                                       + p_stM->stCol_1.xY * p_stM->stCol_1.xY));
        xNorm0 = MAT_fn_xSqrtInline(p_stM->stCol_0.xZ * p_stM->stCol_0.xZ
                                    + (p_stM->stCol_0.xX * p_stM->stCol_0.xX
                                       + p_stM->stCol_0.xY * p_stM->stCol_0.xY));
        p_stT->stScaleVector = (MTH4D_tdstVector){ xNorm0, xNorm1, xNorm2, MAT_C_xOne };
        break;
    default:
        break;
    }
}

/* Procédures IA de rotation d'un objet (identifiants, voir src/ai_fn2/proc_spo.c)
 * EN: AI procedures for rotating an object (identifiers, see src/ai_fn2/proc_spo.c) */
#define MAT_C_eProcRotateX 494       /* 494..498 : autour de X | EN: 494..498: around X */
#define MAT_C_eProcRotateY 499       /* 499..503 : autour de Y | EN: 499..503: around Y */
#define MAT_C_eProcRotateZ 504       /* 504..508 : autour de Z | EN: 504..508: around Z */
#define MAT_C_eProcRotateAxis 509    /* 509..513 : autour d'un axe donné | EN: 509..513: around a given axis */
#define MAT_C_eProcRotateEnd 514
#define MAT_C_xAxisEpsilon 0.0010000000474974513f

/* -x par le bit de signe | EN: -x by the sign bit */
static inline MTH_tdxReal MAT_M_xNegBits(MTH_tdxReal x)
{
    return R3_BitsFloat(R3_FloatBits(x) ^ 0x80000000u);
}

/* Rotation d'angle (cos, sin) autour de Z, vecteurs de base dans p_stI, p_stJ, p_stK
 * EN: Rotation of angle (cos, sin) around Z, basis vectors in p_stI, p_stJ, p_stK */
static void MAT_fn_vZRotationVectors(MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ, MTH3D_tdstVector *p_stK,
                                     MTH_tdxReal xCos, MTH_tdxReal xSin)
{
    *p_stI = (MTH3D_tdstVector){ xCos, xSin, MAT_C_xZero };
    *p_stJ = (MTH3D_tdstVector){ MAT_M_xNegBits(xSin), xCos, MAT_C_xZero };
    *p_stK = (MTH3D_tdstVector){ MAT_C_xZero, MAT_C_xZero, MAT_C_xOne };
}

/* 0x57110 : matrice de rotation d'angle xAngle des procédures IA de rotation d'objet : autour de X, Y ou Z
 * selon le groupe de la procédure, ou autour de l'axe p_stAxis (normé) pour 509..513 ; un axe presque vertical
 * est traité comme Z (sens inversé s'il pointe vers le bas). Autre procédure : p_stT inchangée.
 * EN: rotation matrix of angle xAngle of the AI object rotation procedures: around X, Y or Z
 * according to the procedure's group, or around axis p_stAxis (normalized) for 509..513; a nearly vertical
 * axis is treated as Z (direction reversed if it points down). Other procedure: p_stT unchanged. */
void fn_vComputeRotationMatrix(ubiS32 eProcId, MTH_tdxReal xAngle, MTH3D_tdstVector *p_stAxis,
                               MAT_tdstTransformation *p_stT)
{
    MTH_tdxReal xCos = (MTH_tdxReal)cos((double)xAngle);
    MTH_tdxReal xSin = (MTH_tdxReal)sin((double)xAngle);
    MTH_tdxReal xX, xY, xZ;
    MTH3D_tdstVector stI, stJ, stK, stU, stV;
    MAT_tdstTransformation stInvAxisFrame, stAxisFrame, stZRotation;

    if (eProcId >= MAT_C_eProcRotateAxis) {
        if (eProcId >= MAT_C_eProcRotateEnd)
            return;
        xX = p_stAxis->xX;
        xY = p_stAxis->xY;
        xZ = p_stAxis->xZ;
        if (MAT_M_xAbsBits(xX) < MAT_C_xAxisEpsilon && MAT_M_xAbsBits(xY) < MAT_C_xAxisEpsilon) {
            if (xZ > MAT_C_xZero) {
                MAT_fn_vZRotationVectors(&stI, &stJ, &stK, xCos, xSin);
            } else {
                stI = (MTH3D_tdstVector){ xCos, MAT_M_xNegBits(xSin), MAT_C_xZero };
                stJ = (MTH3D_tdstVector){ xSin, xCos, MAT_C_xZero };
                stK = (MTH3D_tdstVector){ MAT_C_xZero, MAT_C_xZero, MAT_C_xOne };
            }
        } else {
            /* repère dont l'axe est le troisième vecteur ; rotation autour de Z exprimée dans ce repère
             * EN: frame whose axis is the third vector; rotation around Z expressed in this frame */
            stU = (MTH3D_tdstVector){ xY, MAT_M_xNegBits(xX), MAT_C_xZero };
            stV = (MTH3D_tdstVector){ xX * xZ, xY * xZ, MAT_M_xNegBits(R3_FMA(xX, xX, xY * xY)) };
            MAT_fn_vSetIdentity(&stAxisFrame);
            MAT_fn_vSetRotationVectors(&stAxisFrame, &stU, &stV, p_stAxis);
            MAT_fn_vNormalize(&stAxisFrame);
            MAT_fn_vSetIdentity(&stInvAxisFrame);
            MAT_fn_vInvert(&stInvAxisFrame, &stAxisFrame);
            MAT_fn_vZRotationVectors(&stI, &stJ, &stK, xCos, xSin);
            MAT_fn_vSetIdentity(&stZRotation);
            MAT_fn_vSetRotationVectors(&stZRotation, &stI, &stJ, &stK);
            MAT_fn_vSetIdentity(p_stT);
            MAT_fn_vCompose(p_stT, &stZRotation, &stInvAxisFrame);
            MAT_fn_vCompose(p_stT, &stAxisFrame, p_stT);
            MAT_fn_vNormalize(p_stT);
            return;
        }
    } else if (eProcId >= MAT_C_eProcRotateZ) {
        MAT_fn_vZRotationVectors(&stI, &stJ, &stK, xCos, xSin);
    } else if (eProcId >= MAT_C_eProcRotateY) {
        stI = (MTH3D_tdstVector){ xCos, MAT_C_xZero, MAT_M_xNegBits(xSin) };
        stJ = (MTH3D_tdstVector){ MAT_C_xZero, MAT_C_xOne, MAT_C_xZero };
        stK = (MTH3D_tdstVector){ xSin, MAT_C_xZero, xCos };
    } else if (eProcId >= MAT_C_eProcRotateX) {
        stI = (MTH3D_tdstVector){ MAT_C_xOne, MAT_C_xZero, MAT_C_xZero };
        stJ = (MTH3D_tdstVector){ MAT_C_xZero, xCos, xSin };
        stK = (MTH3D_tdstVector){ MAT_C_xZero, MAT_M_xNegBits(xSin), xCos };
    } else {
        return;
    }
    MAT_fn_vSetIdentity(p_stT);
    MAT_fn_vSetRotationVectors(p_stT, &stI, &stJ, &stK);
}

/* Matrices locales des objets dynamiques mises de côté (tableau GAM_g_a_ucDynSpoMatrices, 300 entrées de 0x58
 * octets ; disposition d'après fn_vSaveOneDynSpoMatrix)
 * EN: Local matrices of the dynamic objects set aside (array GAM_g_a_ucDynSpoMatrices, 300 entries of 0x58
 * bytes; layout from fn_vSaveOneDynSpoMatrix) */
typedef struct GAM_tdstDynSpoMatrix {
    HIE_tdstSuperObject *hSuperObject;        /* +0x00 */
    MAT_tdstTransformation stLocalMatrix;     /* +0x04 */
} GAM_tdstDynSpoMatrix;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(GAM_tdstDynSpoMatrix) == 0x58, "GAM_tdstDynSpoMatrix");
#endif
extern ubiU8 GAM_g_a_ucDynSpoMatrices[];
extern ubiU32 GAM_g_ulNbDynSpoMatrices;
#define MAT_C_ulSOFlagNotDynamic 0x00000004u /* bit 2 de ulFlags : matrice locale à ne pas sauver (supposé)
                                              * EN: bit 2 of ulFlags: local matrix not to be saved (assumed) */

/* 0x1a4dd0 : met de côté la matrice locale de chaque super-objet du sous-arbre (lui compris, parcours en
 * profondeur, fils dans l'ordre) dont le bit 2 de ulFlags n'est pas posé
 * EN: sets aside the local matrix of each superobject of the subtree (itself included, depth-first
 * traversal, children in order) whose bit 2 of ulFlags is not set */
void fn_vSaveOneDynSpoMatrix(HIE_tdstSuperObject *hSuperObject)
{
    GAM_tdstDynSpoMatrix *p_stEntry;
    HIE_tdstSuperObject *hChild;

    if (!(hSuperObject->ulFlags & MAT_C_ulSOFlagNotDynamic)) {
        p_stEntry = (GAM_tdstDynSpoMatrix *)GAM_g_a_ucDynSpoMatrices + GAM_g_ulNbDynSpoMatrices;
        p_stEntry->hSuperObject = hSuperObject;
        MAT_fn_vCopy(&p_stEntry->stLocalMatrix, (MAT_tdstTransformation *)hSuperObject->hLocalMatrix);
        GAM_g_ulNbDynSpoMatrices++;
    }
    for (hChild = hSuperObject->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
        fn_vSaveOneDynSpoMatrix(hChild);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU8 MAT_g_ucModuleId = 0xffu;   /* données+0xad52 */
ubiU32 MAT_g_ulNbComposeGuess;   /* données+0x43d8 */
ubiU32 MAT_g_ulNbComposeSimplified;   /* données+0x43dc */
ubiU32 MAT_g_ulNbFullComposeGuess;   /* données+0x43e0 */
ubiU32 MAT_g_ulNbFullComposeSimplified;   /* données+0x43e4 */
#endif /* R3_NATIVE */
