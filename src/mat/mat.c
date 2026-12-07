/*
 * mat.c — module MAT : transformations (matrice typée + vecteur d'échelle), fonctions feuilles.
 * Le type de transformation (eType) dit quelles parties de la matrice sont significatives : chaque fonction
 * ne traite que ce qui est utile pour le type, comme l'original.
 */
#include "mat.h"

#define MAT_C_xOne 1.0f
#define MAT_C_xZero 0.0f
/* écart minimal à 1 pour qu'un zoom soit appliqué */
#define MAT_C_xZoomEpsilon 9.999999747378752e-05f

#define MAT_M_Col(p_stT, n) ((p_stT)->stTransformMatrix.stCol_##n)

/* 0x52e0 : deux transformations sont-elles égales ? Même type, puis comparaison des seules parties
 * significatives pour ce type (égalité flottante stricte). */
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
        /* puis la translation */
    case MAT_C_ucTranslation:
        return p_stMA->stCol_3.xX == p_stMB->stCol_3.xX && p_stMA->stCol_3.xY == p_stMB->stCol_3.xY
               && p_stMA->stCol_3.xZ == p_stMB->stCol_3.xZ;
    case MAT_C_ucRotation:
    case MAT_C_ucRotationZoom:
    case MAT_C_ucRotationScale:
    case MAT_C_ucRotationScaleComplex:
        /* les 16 termes de la matrice (pas le vecteur d'échelle), dans l'ordre de la mémoire */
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

/* 0x1197c0 : la transformation comporte-t-elle une échelle (zoom, échelle, rotation avec zoom ou échelle) ? */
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

/* 0x82f40 : adresse de la translation (colonne 3 de la matrice) */
MTH3D_tdstVector *MAT_fn_p_stGetTranslation_Handle(MAT_tdstTransformation *p_stT)
{
    return (MTH3D_tdstVector *)&MAT_M_Col(p_stT, 3);
}

/* Partie 3x3 de la matrice appliquée à (xX, xY, xZ), ligne n : col1 * y, puis + col0 * x, puis + col2 * z
 * (deux fmadds, dans cet ordre). */
#define MAT_M_RotateRow(p_stT, c, xX, xY, xZ) \
    R3_FMA(MAT_M_Col(p_stT, 2).c, (xZ), R3_FMA(MAT_M_Col(p_stT, 0).c, (xX), MAT_M_Col(p_stT, 1).c * (xY)))

/* 0x9670 : transforme un vecteur (direction : la translation est ignorée). Si la source est aussi la
 * destination, elle est lue une fois avant le calcul ; sinon elle est relue pour chaque composante, comme
 * dans l'original (ça compte si elle recouvre la destination d'un mot). */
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

/* 0x9870 : transforme un point (translation comprise) */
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
        /* l'échelle est écrite dans la destination avant la lecture de la translation (recouvrement possible) */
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
        /* tout est lu avant la première écriture */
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
 * MAT_C_ucRotationScaleComplex (le vecteur d'échelle n'y est pas tenu à jour). */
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

/* 0x146fd0 : matrice de rotation d'un quaternion normé (x, y, z, w) ; colonne 3 = (0, 0, 0, 1) */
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

/* 0x9ae0 : transformation identité (matrice unité, échelle 1) */
void MAT_fn_vSetIdentity(MAT_tdstTransformation *p_stT)
{
    p_stT->eType = MAT_C_ucIdentityMatrix;
    p_stT->stTransformMatrix.stCol_0 = (MTH4D_tdstVector){ MAT_C_xOne, MAT_C_xZero, MAT_C_xZero, MAT_C_xZero };
    p_stT->stTransformMatrix.stCol_1 = (MTH4D_tdstVector){ MAT_C_xZero, MAT_C_xOne, MAT_C_xZero, MAT_C_xZero };
    p_stT->stTransformMatrix.stCol_2 = (MTH4D_tdstVector){ MAT_C_xZero, MAT_C_xZero, MAT_C_xOne, MAT_C_xZero };
    p_stT->stTransformMatrix.stCol_3 = (MTH4D_tdstVector){ MAT_C_xZero, MAT_C_xZero, MAT_C_xZero, MAT_C_xOne };
    p_stT->stScaleVector = (MTH4D_tdstVector){ MAT_C_xOne, MAT_C_xOne, MAT_C_xOne, MAT_C_xOne };
}

/* Écrit la translation (copie des bits) et W = 1 */
static inline void MAT_fn_vWriteTranslation(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stTranslation)
{
    R3_CopyWord(&MAT_M_Col(p_stT, 3).xX, &p_stTranslation->xX);
    R3_CopyWord(&MAT_M_Col(p_stT, 3).xY, &p_stTranslation->xY);
    R3_CopyWord(&MAT_M_Col(p_stT, 3).xZ, &p_stTranslation->xZ);
    MAT_M_Col(p_stT, 3).xW = MAT_C_xOne;
}

/* 0x1502c0 : impose la translation ; une identité devient une translation */
void MAT_fn_vSetTranslation(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stTranslation)
{
    if (p_stT->eType == MAT_C_ucIdentityMatrix)
        p_stT->eType = MAT_C_ucTranslation;
    MAT_fn_vWriteTranslation(p_stT, p_stTranslation);
}

/* 0x6180 : ajoute une translation (une identité devient une translation) */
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

/* Multiplie le vecteur d'échelle par xZoom (les trois composantes lues d'abord) */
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
 * rotations zoomées → partie 3x3 multipliée (et vecteur d'échelle, sauf pour l'échelle complexe). */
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
        /* puis comme une rotation zoomée */
    case MAT_C_ucRotationZoom:
    case MAT_C_ucRotationScale:
        MAT_fn_vZoomScaleVector(p_stT, xZoom);
        /* puis la partie 3x3 */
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

/* ---- Fonctions avec appels (vague 2) ---- */

extern ubiU8 MAT_g_ucModuleId;   /* identifiant du module MAT auprès d'Erm (0xff tant que non attribué) */

/* Erreur signalée pour un type de transformation non géré (code supposé) */
#define MAT_C_uwErrChannel 4
#define MAT_C_uwErrBadTransformationType 5

/* Signale puis efface aussitôt l'erreur « type de transformation non géré » */
static void MAT_fn_vSignalBadType(void)
{
    Erm_fn_v_UpdateLastError(MAT_C_uwErrChannel, MAT_g_ucModuleId, 0, MAT_C_uwErrBadTransformationType, -1,
                             0xff, 0xff, NULL);
    Erm_fn_ClearLastError(0);
}

/* Colonne divisée par une composante d'échelle : (1 / s) × c. La colonne est lue d'abord ; l'échelle est
 * relue après chaque écriture (le vecteur de destination peut la recouvrir). */
static inline void MAT_fn_vColumnTimesInvScale(MTH3D_tdstVector *p_stDst, MTH4D_tdstVector *p_stCol,
                                               MTH_tdxReal *p_xScale)
{
    MTH_tdxReal xX = p_stCol->xX, xY = p_stCol->xY, xZ = p_stCol->xZ;

    p_stDst->xX = (MAT_C_xOne / *p_xScale) * xX;
    p_stDst->xY = (MAT_C_xOne / *p_xScale) * xY;
    p_stDst->xZ = (MAT_C_xOne / *p_xScale) * xZ;
}

/* Même chose par une vraie division : c / s (MAT_fn_vGetRotationMatrix) */
static inline void MAT_fn_vColumnDivScale(MTH3D_tdstVector *p_stDst, MTH4D_tdstVector *p_stCol,
                                          MTH_tdxReal *p_xScale)
{
    MTH_tdxReal xX = p_stCol->xX, xY = p_stCol->xY, xZ = p_stCol->xZ;

    p_stDst->xX = xX / *p_xScale;
    p_stDst->xY = xY / *p_xScale;
    p_stDst->xZ = xZ / *p_xScale;
}

/* Copie des bits des trois premières composantes d'une colonne */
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
 * vecteur d'échelle comme un quaternion. Types hors de 1 … 8 : destination inchangée. */

/* 0x144340 : premier vecteur de la base de rotation */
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

/* 0x1441d0 : deuxième vecteur de la base de rotation */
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

/* 0x144050 : troisième vecteur de la base de rotation */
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

/* 0x1444c0 : les trois vecteurs de la base de rotation */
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

/* 0x144760 : matrice de rotation 3x3 (colonnes I, J, K) */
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

/* 0x9b90 : premier appel : obtient l'identifiant d'erreurs du module */
void MAT_fn_vFirstInit(void)
{
    if (MAT_g_ucModuleId == 0xff)
        MAT_g_ucModuleId = Erm_fn_ucInitErrMsg();
}

/* 0x143070 : transformation de rotation d'après un quaternion normé (x, y, z, w), échelle 1 */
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
 * trois premières colonnes valent 1 (sic), et W de la translation est écrit deux fois, comme l'original. */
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

/* |x| par le bit de signe (l'original passe par la mémoire) */
static inline MTH_tdxReal MAT_M_xAbsBits(MTH_tdxReal x)
{
    return R3_BitsFloat(R3_FloatBits(x) & 0x7FFFFFFFu);
}

/* |a - b| < xEps (faux pour un NaN) */
static inline ACP_tdxBool MAT_M_bClose(MTH_tdxReal xA, MTH_tdxReal xB, MTH_tdxReal xEps)
{
    return MAT_M_xAbsBits(xA - xB) < xEps;
}

/* 0x4f20 : deux transformations sont-elles égales à xEps près ? Même type exigé ; puis selon le type :
 * identité : oui ; translation : translations ; zoom/échelle : échelles puis translations ; rotations : les
 * seize termes de la matrice (pas l'échelle). Les comparaisons croisées (x de A avec z de B) sont celles de
 * l'original. */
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
        /* puis les translations */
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
 * de celle qui en a une ; dans ce cas la comparaison se fait à 1e-4 près. */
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

/* Multiplie les trois premiers termes de la colonne par xS, puis écrit W = xW */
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
 * multipliés (W des colonnes écrit à 1 puis à 0, comme l'original). */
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
        /* puis comme une échelle */
    case MAT_C_ucScale:
        MAT_M_Col(p_stT, 0).xX = MAT_M_Col(p_stT, 0).xX * p_stScale->xX;
        MAT_M_Col(p_stT, 1).xY = MAT_M_Col(p_stT, 1).xY * p_stScale->xY;
        MAT_M_Col(p_stT, 2).xZ = MAT_M_Col(p_stT, 2).xZ * p_stScale->xZ;
        break;
    case MAT_C_ucRotation:
    case MAT_C_ucRotationZoom:
        p_stT->eType = MAT_C_ucRotationScale;
        /* puis comme une rotation + échelle */
    case MAT_C_ucRotationScale: {
        MTH_tdxReal xX = p_stT->stScaleVector.xX * p_stScale->xX;
        MTH_tdxReal xY = p_stT->stScaleVector.xY * p_stScale->xY;
        MTH_tdxReal xZ = p_stT->stScaleVector.xZ * p_stScale->xZ;

        p_stT->stScaleVector.xX = xX;
        p_stT->stScaleVector.xY = xY;
        p_stT->stScaleVector.xZ = xZ;
    }
        /* puis comme une rotation + échelle quelconque */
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
 * (c2 z + (c0 x + c1 y), en deux fmadds) */
static inline MTH_tdxReal MAT_M_xRotRow(MTH_tdxReal xC0, MTH_tdxReal xC1, MTH_tdxReal xC2, MTH3D_tdstVector *p_stV)
{
    return R3_FMA(xC2, p_stV->xZ, R3_FMA(xC0, p_stV->xX, xC1 * p_stV->xY));
}

/* dst = [c0 c1 c2] × v, composante par composante ; la matrice et v sont relus après chaque écriture */
static void MAT_fn_vMulRotation(MTH3D_tdstVector *p_stDst, MTH4D_tdstMatrix *p_stM, MTH3D_tdstVector *p_stV)
{
    p_stDst->xX = MAT_M_xRotRow(p_stM->stCol_0.xX, p_stM->stCol_1.xX, p_stM->stCol_2.xX, p_stV);
    p_stDst->xY = MAT_M_xRotRow(p_stM->stCol_0.xY, p_stM->stCol_1.xY, p_stM->stCol_2.xY, p_stV);
    p_stDst->xZ = MAT_M_xRotRow(p_stM->stCol_0.xZ, p_stM->stCol_1.xZ, p_stM->stCol_2.xZ, p_stV);
}

/* Même produit ; si la destination est la source, celle-ci est d'abord copiée */
static void MAT_fn_vMulRotationSafe(MTH3D_tdstVector *p_stDst, MTH4D_tdstMatrix *p_stM, MTH3D_tdstVector *p_stSrc)
{
    MTH3D_tdstVector stCopy;

    if (p_stSrc == p_stDst) {
        MAT_fn_vCopyColumn(&stCopy, p_stSrc);
        p_stSrc = &stCopy;
    }
    MAT_fn_vMulRotation(p_stDst, p_stM, p_stSrc);
}

/* 0x9260 : applique la rotation seule (sans échelle ni translation) à un vecteur */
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

/* Terme (Q S) · q de MAT_fn_vInitTransformationWithNonDiagonalScale : v.z q.z + (v.x q.x + v.y q.y) */
static inline MTH_tdxReal MAT_M_xDotFma(MTH3D_tdstVector *p_stV, MTH4D_tdstVector *p_stQ)
{
    return R3_FMA(p_stV->xZ, p_stQ->xZ, R3_FMA(p_stV->xX, p_stQ->xX, p_stV->xY * p_stQ->xY));
}

/* 0x143130 : transformation « rotation + échelle quelconque » : la rotation R du quaternion q (x, y, z, w)
 * et l'échelle S = diag(sx, sy, sz) donnent la matrice R S Rᵀ … terme (i, j) = (ligne j de R S) · (colonne i
 * de R) ; translation nulle ; le quaternion est gardé dans le vecteur d'échelle (type 8). */
void MAT_fn_vInitTransformationWithNonDiagonalScale(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stScale,
                                                    MTH_tdxReal *a4_xQuat)
{
    MTH4D_tdstVector stScale;
    MTH4D_tdstMatrix stR;
    MTH3D_tdstVector a3_stRS[3];   /* lignes de R S */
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
