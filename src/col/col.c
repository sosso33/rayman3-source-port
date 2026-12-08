/*
 * col.c — module COL : boîtes englobantes et accès aux objets de collision (feuilles).
 * Les index d'élément, de face, de point sont des ubiS16 (étendus avec leur signe, comme dans l'original).
 * Les fonctions « x » de ce module renvoient un ubiS16 dans r3 (nombres et index), pas un flottant.
 * Vague 2 : création des objets, octree, collision statique sphères / objet, arêtes touchées, collision d'un
 * personnage avec le décor. Tout est dans ce seul fichier : le banc ne sait pas relier un appel entre deux
 * fichiers recompilés du même module (il génère alors un raccord en double).
 * Globales : src/col/globals.tsv.
 */
#include "col.h"
#include "../platform/r3_port.h"

/* Fonctions et globales d'autres modules (déclarées ici et non dans l'en-tête partagé) */
COL_tdstCollideObject *fn_hMakeOneObjectFromManyZdx(ubiU8 ucType, HIE_tdstSuperObject *hCharacter);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithMap(void *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithProjectile(void *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithSecondaryCharacter(void *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithMainCharacter(void *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithOtherSectors(void *p_stCollSet);
ACP_tdxBool SECT_fn_bIsThisSectorVirtual(HIE_tdstSuperObject *hSO);
void fn_vNewTestStaticCollideFor2Characters(HIE_tdstSuperObject *hCharacter, COL_tdstCollideObject *p_stObj,
                                            HIE_tdstSuperObject *hOther, MAT_tdstTransformation *p_stT1,
                                            MAT_tdstTransformation *p_stT0);

#define COL_M_Element(p_stObj, xElem) ((p_stObj)->d_stListOfElements[(xElem)])
#define COL_M_Triangles(p_stObj, xElem) ((COL_tdstElementIndexedTriangles *)COL_M_Element(p_stObj, xElem))
#define COL_M_Spheres(p_stObj, xElem) ((COL_tdstElementSpheres *)COL_M_Element(p_stObj, xElem))
#define COL_M_AlignedBoxes(p_stObj, xElem) ((COL_tdstElementAlignedBoxes *)COL_M_Element(p_stObj, xElem))

/* 0x940a0 : chevauchement strict des deux boîtes sur les trois axes (un NaN donne « pas de collision ») */
ACP_tdxBool COL_fn_bDetectCollisionBetweenTwoParallelBoxes(MTH3D_tdstVector *p_stMin1, MTH3D_tdstVector *p_stMax1,
                                                           MTH3D_tdstVector *p_stMin2, MTH3D_tdstVector *p_stMax2)
{
    if (p_stMin2->xX > p_stMax1->xX && p_stMax2->xX < p_stMin1->xX && p_stMin2->xY > p_stMax1->xY &&
        p_stMax2->xY < p_stMin1->xY && p_stMin2->xZ > p_stMax1->xZ && p_stMax2->xZ < p_stMin1->xZ)
        return 1;
    return 0;
}

/* 0x96770 : coin maximal de la boîte parallèle */
MTH3D_tdstVector *COL_fn_pGetMaxPointOfParallelBox(COL_tdstParallelBox *p_stBox)
{
    return &p_stBox->stMaxPoint;
}

/* 0x941b0 : boîte englobant la sphère et la boîte [BoxMin, BoxMax]. Les min/max sont des fsel sur la
 * différence : (d >= 0) ? borne : valeur (un NaN donne la valeur, -0 compte comme positif). */
void COL_fn_vComputeBoundingBoxOfSphereAndBox(MTH3D_tdstVector *p_stMin, MTH3D_tdstVector *p_stMax,
                                              MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius,
                                              MTH3D_tdstVector *p_stBoxMin, MTH3D_tdstVector *p_stBoxMax)
{
    MTH_tdxReal xC, xB, xT;

    xC = p_stCenter->xX;
    xB = p_stBoxMin->xX;
    xT = xC - xRadius;
    p_stMin->xX = (xT - xB >= 0.0f) ? xB : xT;
    xC = p_stCenter->xY;
    xB = p_stBoxMin->xY;
    xT = xC - xRadius;
    p_stMin->xY = (xT - xB >= 0.0f) ? xB : xT;
    xC = p_stCenter->xZ;
    xB = p_stBoxMin->xZ;
    xT = xC - xRadius;
    p_stMin->xZ = (xT - xB >= 0.0f) ? xB : xT;

    xC = p_stCenter->xX;
    xB = p_stBoxMax->xX;
    xT = xC + xRadius;
    p_stMax->xX = (xB - xT >= 0.0f) ? xB : xT;
    xC = p_stCenter->xY;
    xB = p_stBoxMax->xY;
    xT = xC + xRadius;
    p_stMax->xY = (xB - xT >= 0.0f) ? xB : xT;
    xC = p_stCenter->xZ;
    xB = p_stBoxMax->xZ;
    xT = xC + xRadius;
    p_stMax->xZ = (xB - xT >= 0.0f) ? xB : xT;
}

/* 0x942f0 : boîte englobante d'une sphère */
void COL_fn_vComputeBoundingBoxOfSphere(MTH3D_tdstVector *p_stMin, MTH3D_tdstVector *p_stMax,
                                        MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius)
{
    p_stMin->xX = p_stCenter->xX - xRadius;
    p_stMin->xY = p_stCenter->xY - xRadius;
    p_stMin->xZ = p_stCenter->xZ - xRadius;
    p_stMax->xX = p_stCenter->xX + xRadius;
    p_stMax->xY = p_stCenter->xY + xRadius;
    p_stMax->xZ = p_stCenter->xZ + xRadius;
}

/* 0x966c0 : centre et rayon de la première sphère du premier élément. Le centre est copié mot à mot
 * (entiers) ; le rayon est lu après la copie. */
void COL_fn_vGetInfoFromGeometricSphere(MTH3D_tdstVector *p_stCenter, MTH_tdxReal *p_xRadius,
                                        COL_tdstCollideObject *p_stObj)
{
    COL_tdstIndexedSphere *p_stSphere = COL_M_Spheres(p_stObj, 0)->d_stListOfSpheres;
    MTH3D_tdstVector *p_stPoint = &p_stObj->d_stListOfPoints[p_stSphere->xCenterPoint];

    R3_CopyWord(&p_stCenter->xX, &p_stPoint->xX);
    R3_CopyWord(&p_stCenter->xY, &p_stPoint->xY);
    R3_CopyWord(&p_stCenter->xZ, &p_stPoint->xZ);
    *p_xRadius = p_stSphere->xRadius;
}

/* 0x943c0 : les huit sommets de la boîte [Min, Max] (bit 2 : X, bit 1 : Y, bit 0 : Z pris dans Max) */
void COL_fn_vMinMaxBox2VerticesBox(MTH3D_tdstVector *a8_stVertices, MTH3D_tdstVector *p_stMin,
                                   MTH3D_tdstVector *p_stMax)
{
    a8_stVertices[0].xX = p_stMin->xX;
    a8_stVertices[0].xY = p_stMin->xY;
    a8_stVertices[0].xZ = p_stMin->xZ;
    a8_stVertices[1].xX = p_stMin->xX;
    a8_stVertices[1].xY = p_stMin->xY;
    a8_stVertices[1].xZ = p_stMax->xZ;
    a8_stVertices[2].xX = p_stMin->xX;
    a8_stVertices[2].xY = p_stMax->xY;
    a8_stVertices[2].xZ = p_stMin->xZ;
    a8_stVertices[3].xX = p_stMin->xX;
    a8_stVertices[3].xY = p_stMax->xY;
    a8_stVertices[3].xZ = p_stMax->xZ;
    a8_stVertices[4].xX = p_stMax->xX;
    a8_stVertices[4].xY = p_stMin->xY;
    a8_stVertices[4].xZ = p_stMin->xZ;
    a8_stVertices[5].xX = p_stMax->xX;
    a8_stVertices[5].xY = p_stMin->xY;
    a8_stVertices[5].xZ = p_stMax->xZ;
    a8_stVertices[6].xX = p_stMax->xX;
    a8_stVertices[6].xY = p_stMax->xY;
    a8_stVertices[6].xZ = p_stMin->xZ;
    a8_stVertices[7].xX = p_stMax->xX;
    a8_stVertices[7].xY = p_stMax->xY;
    a8_stVertices[7].xZ = p_stMax->xZ;
}

/* 0x974e0 : agrandit la boîte [min, max] pour contenir le point (une seule borne modifiée par axe) */
void COL_fn_vUpdateMinMaxBoxWithPoint(MTH3D_tdstVector *p_stMin, MTH3D_tdstVector *p_stMax,
                                      MTH3D_tdstVector *p_stPoint)
{
    MTH_tdxReal x;

    x = p_stPoint->xX;
    if (x < p_stMin->xX)
        p_stMin->xX = x;
    else if (x > p_stMax->xX)
        p_stMax->xX = x;
    x = p_stPoint->xY;
    if (x < p_stMin->xY)
        p_stMin->xY = x;
    else if (x > p_stMax->xY)
        p_stMax->xY = x;
    x = p_stPoint->xZ;
    if (x < p_stMin->xZ)
        p_stMin->xZ = x;
    else if (x > p_stMax->xZ)
        p_stMax->xZ = x;
}

/* 0x945f0 : matériau de jeu d'une boîte alignée */
GMT_tdstGameMaterial *COL_hGetGameMaterialOfIndexedAlignedBox(COL_tdstCollideObject *p_stObj, ubiS16 xElem,
                                                              ubiS16 xBox)
{
    return COL_M_AlignedBoxes(p_stObj, xElem)->d_stListOfAlignedBoxes[xBox].hMaterial;
}

/* 0x94930 : matériau de jeu d'une sphère */
GMT_tdstGameMaterial *COL_hGetGameMaterialOfIndexedSphere(COL_tdstCollideObject *p_stObj, ubiS16 xElem,
                                                          ubiS16 xSphere)
{
    return COL_M_Spheres(p_stObj, xElem)->d_stListOfSpheres[xSphere].hMaterial;
}

/* 0x94580 0x948c0 : nombre de boîtes alignées (même code pour le nombre de sphères : même disposition) */
ubiS32 COL_lGetAlignedBoxNbBoxes(COL_tdstCollideObject *p_stObj, ubiS16 xElem)
{
    return COL_M_AlignedBoxes(p_stObj, xElem)->xNbAlignedBoxes;
}

/* 0x94ae0 : matériau de jeu d'un élément en triangles indexés */
void COL_vGetGameMaterialOfIndexedTriangles(COL_tdstCollideObject *p_stObj, ubiS16 xElem,
                                            GMT_tdstGameMaterial **p_hMaterial)
{
    *p_hMaterial = COL_M_Triangles(p_stObj, xElem)->hMaterial;
}

/* 0x94670 : index des points min et max d'une boîte alignée ; la liste des boîtes est relue entre les deux écritures */
void COL_vGetMinMaxPointOfIndexedAlignedBox(COL_tdstCollideObject *p_stObj, ubiS16 xElem, ubiS16 xBox,
                                            ubiS16 *p_xMin, ubiS16 *p_xMax)
{
    *p_xMin = COL_M_AlignedBoxes(p_stObj, xElem)->d_stListOfAlignedBoxes[xBox].xMinPoint;
    *p_xMax = COL_M_AlignedBoxes(p_stObj, xElem)->d_stListOfAlignedBoxes[xBox].xMaxPoint;
}

/* 0x96830 : normale d'une face ; (0, 0, 0) si l'élément n'est pas en triangles indexés. La normale est
 * copiée mot à mot (entiers), la liste des normales relue entre chaque copie. */
void COL_vGetNormalOfGeometricObjectElement(COL_tdstCollideObject *p_stObj, ubiS16 xElem, ubiS16 xFace,
                                            MTH3D_tdstVector *p_stNormal)
{
    COL_tdstElementIndexedTriangles *p_stTri;

    p_stNormal->xX = 0.0f;
    p_stNormal->xY = 0.0f;
    p_stNormal->xZ = 0.0f;
    if (p_stObj->d_xListOfElementsTypes[xElem] != COL_C_xElementIndexedTriangles)
        return;
    p_stTri = COL_M_Triangles(p_stObj, xElem);
    R3_CopyWord(&p_stNormal->xX, &p_stTri->d_stListOfFacesNormals[xFace].xX);
    R3_CopyWord(&p_stNormal->xY, &p_stTri->d_stListOfFacesNormals[xFace].xY);
    R3_CopyWord(&p_stNormal->xZ, &p_stTri->d_stListOfFacesNormals[xFace].xZ);
}

/* 0x96c70 : lit un point de l'objet */
void COL_vGetPointOfObject(COL_tdstCollideObject *p_stObj, MTH3D_tdstVector *p_stPoint, ubiS16 xIndex)
{
    MTH3D_tdstVector *p_stSrc = &p_stObj->d_stListOfPoints[xIndex];

    p_stPoint->xX = p_stSrc->xX;
    p_stPoint->xY = p_stSrc->xY;
    p_stPoint->xZ = p_stSrc->xZ;
}

/* 0x96d00 : écrit un point de l'objet */
void COL_vSetPointOfObject(COL_tdstCollideObject *p_stObj, MTH3D_tdstVector *p_stPoint, ubiS16 xIndex)
{
    MTH3D_tdstVector *p_stDst = &p_stObj->d_stListOfPoints[xIndex];

    p_stDst->xX = p_stPoint->xX;
    p_stDst->xY = p_stPoint->xY;
    p_stDst->xZ = p_stPoint->xZ;
}

/* 0x94840 : rayon d'une sphère */
void COL_vSetRadiusOfIndexedSphere(COL_tdstCollideObject *p_stObj, ubiS16 xElem, ubiS16 xSphere,
                                   MTH_tdxReal xRadius)
{
    COL_M_Spheres(p_stObj, xElem)->d_stListOfSpheres[xSphere].xRadius = xRadius;
}

/* 0x969e0 : nombre d'éléments */
ubiS16 COL_xGetCollideObjectNumberOfElementsMax(COL_tdstCollideObject *p_stObj)
{
    return p_stObj->xNbElements;
}

/* 0x96a40 : nombre de points */
ubiS16 COL_xGetCollideObjectNumberOfPoints(COL_tdstCollideObject *p_stObj)
{
    return p_stObj->xNbPoints;
}

/* 0x96d90 : type d'un élément */
ubiS16 COL_xGetElementType(COL_tdstCollideObject *p_stObj, ubiS16 xElem)
{
    return p_stObj->d_xListOfElementsTypes[xElem];
}

/* 0x96910 : index de la boîte parallèle de l'élément ; -1 pour les types sans boîte */
ubiS16 COL_xGetParallelBoxIndexOfElement(COL_tdstCollideObject *p_stObj, ubiS16 xElem)
{
    switch (p_stObj->d_xListOfElementsTypes[xElem]) {
    case COL_C_xElementIndexedTriangles:
        return COL_M_Triangles(p_stObj, xElem)->xIndexOfParallelBox;
    case COL_C_xElementSpheres:
        return COL_M_Spheres(p_stObj, xElem)->xIndexOfParallelBox;
    case COL_C_xElementAlignedBoxes:
        return COL_M_AlignedBoxes(p_stObj, xElem)->xIndexOfParallelBox;
    default:
        return -1;
    }
}

/* ======== Création d'un objet de collision, de ses éléments et de ses boîtes parallèles, sphère englobante ======== */

#define COL_C_ucMallocMode 0 /* mode d'allocation passé à HMU_fn_p_vMalloc (supposé : bloc courant) */

/* Premier élément libre (type 0) ; xNbElements s'il n'y en a pas */
static ubiS16 COL_fn_xFindFreeElement(COL_tdstCollideObject *p_stObj)
{
    ubiS16 xNbElements = p_stObj->xNbElements;
    ubiS16 xElem;

    for (xElem = 0; xElem < xNbElements; xElem++)
        if (p_stObj->d_xListOfElementsTypes[xElem] == 0)
            break;
    return xElem;
}

/* 0x94710 : ajoute un élément « boîtes alignées » de xNbBoxes boîtes dans le premier élément libre */
void COL_vCreateElementAlignedBoxes(COL_tdstCollideObject *p_stObj, ubiS16 *p_xElem, ubiS16 xNbBoxes)
{
    ubiS16 xElem = COL_fn_xFindFreeElement(p_stObj);
    COL_tdstElementAlignedBoxes *p_stElem;

    if (xElem == p_stObj->xNbElements)
        return;
    p_stObj->d_xListOfElementsTypes[xElem] = COL_C_xElementAlignedBoxes;
    *p_xElem = xElem;
    p_stElem = HMU_fn_p_vMalloc(sizeof(COL_tdstElementAlignedBoxes), COL_C_ucMallocMode);
    p_stElem->d_stListOfAlignedBoxes =
        HMU_fn_p_vMalloc((ubiS32)xNbBoxes * sizeof(COL_tdstIndexedAlignedBox), COL_C_ucMallocMode);
    p_stElem->xNbAlignedBoxes = xNbBoxes;
    p_stElem->xIndexOfParallelBox = -1;
    p_stObj->d_stListOfElements[xElem] = p_stElem;
}

/* 0x949b0 : ajoute un élément « sphères » de xNbSpheres sphères dans le premier élément libre */
void COL_vCreateElementSpheres(COL_tdstCollideObject *p_stObj, ubiS16 *p_xElem, ubiS16 xNbSpheres)
{
    ubiS16 xElem = COL_fn_xFindFreeElement(p_stObj);
    COL_tdstElementSpheres *p_stElem;

    if (xElem == p_stObj->xNbElements)
        return;
    p_stObj->d_xListOfElementsTypes[xElem] = COL_C_xElementSpheres;
    *p_xElem = xElem;
    p_stElem = HMU_fn_p_vMalloc(sizeof(COL_tdstElementSpheres), COL_C_ucMallocMode);
    p_stElem->d_stListOfSpheres =
        HMU_fn_p_vMalloc((ubiS32)xNbSpheres * sizeof(COL_tdstIndexedSphere), COL_C_ucMallocMode);
    p_stElem->xNbSpheres = xNbSpheres;
    p_stElem->xIndexOfParallelBox = -1;
    p_stObj->d_stListOfElements[xElem] = p_stElem;
}

/* 0x96aa0 : alloue un objet de collision vide (tous les éléments libres, sans boîte ni octree) */
void COL_vCreateCollideObject(COL_tdstCollideObject **p_hObj, ubiS16 xNbPoints, ubiS16 xNbElements)
{
    COL_tdstCollideObject *p_stObj;
    ubiS16 xNb, xElem;

    p_stObj = HMU_fn_p_vMalloc(sizeof(COL_tdstCollideObject), COL_C_ucMallocMode);
    p_stObj->xNbElements = xNbElements;
    p_stObj->xNbPoints = xNbPoints;
    p_stObj->d_xListOfElementsTypes = HMU_fn_p_vMalloc((ubiS32)xNbElements * sizeof(ubiS16), COL_C_ucMallocMode);
    p_stObj->d_stListOfElements = HMU_fn_p_vMalloc((ubiS32)xNbElements * sizeof(void *), COL_C_ucMallocMode);
    p_stObj->d_stListOfPoints =
        HMU_fn_p_vMalloc((ubiS32)xNbPoints * sizeof(MTH3D_tdstVector), COL_C_ucMallocMode);
    *p_hObj = p_stObj;
    xNb = p_stObj->xNbElements;
    for (xElem = 0; xElem < xNb; xElem++)
        p_stObj->d_xListOfElementsTypes[xElem] = 0;
    p_stObj->p_stOctree = NULL;
    p_stObj->xNbParallelBoxes = 0;
    p_stObj->d_stListOfParallelBoxes = NULL;
    p_stObj->xBoudingSphereRadius = 0.0f;
    p_stObj->xBoudingSphereCenter.xX = 0.0f;
    p_stObj->xBoudingSphereCenter.xY = 0.0f;
    p_stObj->xBoudingSphereCenter.xZ = 0.0f;
}

/* 0x973c0 : fixe le nombre de boîtes parallèles ; alloue la liste si elle n'existe pas encore, chaque boîte
 * étant initialisée « vide » (min = +infini, max = -infini) */
void COL_vCreateObjectListOfParallelBox(COL_tdstCollideObject *p_stObj, ubiS16 xNbBoxes)
{
    ubiS16 xBox;

    p_stObj->xNbParallelBoxes = xNbBoxes;
    if (xNbBoxes == 0 || p_stObj->d_stListOfParallelBoxes != NULL)
        return;
    p_stObj->d_stListOfParallelBoxes =
        HMU_fn_p_vMalloc((ubiS32)xNbBoxes * sizeof(COL_tdstParallelBox), COL_C_ucMallocMode);
    for (xBox = 0; xBox < p_stObj->xNbParallelBoxes; xBox++) {
        p_stObj->d_stListOfParallelBoxes[xBox].stMinPoint.xX = COL_C_xInfinitePlus;
        p_stObj->d_stListOfParallelBoxes[xBox].stMinPoint.xY = COL_C_xInfinitePlus;
        p_stObj->d_stListOfParallelBoxes[xBox].stMinPoint.xZ = COL_C_xInfinitePlus;
        p_stObj->d_stListOfParallelBoxes[xBox].stMaxPoint.xX = COL_C_xInfiniteMinus;
        p_stObj->d_stListOfParallelBoxes[xBox].stMaxPoint.xY = COL_C_xInfiniteMinus;
        p_stObj->d_stListOfParallelBoxes[xBox].stMaxPoint.xZ = COL_C_xInfiniteMinus;
    }
}

/* Boîte parallèle d'un élément (-1 pour un type inconnu) */
static ubiS16 COL_fn_xParallelBoxOfElement(COL_tdstCollideObject *p_stObj, ubiS16 xType, ubiS32 lElem)
{
    switch (xType) {
    case COL_C_xElementIndexedTriangles:
        return ((COL_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[lElem])->xIndexOfParallelBox;
    case COL_C_xElementSpheres:
        return ((COL_tdstElementSpheres *)p_stObj->d_stListOfElements[lElem])->xIndexOfParallelBox;
    case COL_C_xElementAlignedBoxes:
        return ((COL_tdstElementAlignedBoxes *)p_stObj->d_stListOfElements[lElem])->xIndexOfParallelBox;
    default:
        return -1;
    }
}

/* Min et max reçoivent le point d'index *p_xIndex (copie mot à mot ; l'original relit l'index et la liste
 * de points avant chaque mot, d'où le pointeur sur l'index) */
static void COL_fn_vInitBoxWithPoint(MTH3D_tdstVector *p_stMin, MTH3D_tdstVector *p_stMax,
                                     COL_tdstCollideObject *p_stObj, void *const *p_p_vList, ubiS32 lStride)
{
    R3_CopyWord(&p_stMin->xX, &p_stObj->d_stListOfPoints[*(ubiS16 *)((ubiU8 *)*p_p_vList + lStride)].xX);
    R3_CopyWord(&p_stMin->xY, &p_stObj->d_stListOfPoints[*(ubiS16 *)((ubiU8 *)*p_p_vList + lStride)].xY);
    R3_CopyWord(&p_stMin->xZ, &p_stObj->d_stListOfPoints[*(ubiS16 *)((ubiU8 *)*p_p_vList + lStride)].xZ);
    R3_CopyWord(&p_stMax->xX, &p_stObj->d_stListOfPoints[*(ubiS16 *)((ubiU8 *)*p_p_vList + lStride)].xX);
    R3_CopyWord(&p_stMax->xY, &p_stObj->d_stListOfPoints[*(ubiS16 *)((ubiU8 *)*p_p_vList + lStride)].xY);
    R3_CopyWord(&p_stMax->xZ, &p_stObj->d_stListOfPoints[*(ubiS16 *)((ubiU8 *)*p_p_vList + lStride)].xZ);
}

/* 0x96ef0 : boîte parallèle xBox = boîte englobant les points de tous les éléments qui s'y rattachent
 * (sommets des faces, centres des sphères — sans leur rayon —, coins des boîtes alignées). La boîte est
 * initialisée sur le premier point du premier élément non vide rencontré. */
void COL_vComputeObjectParallelBox(COL_tdstCollideObject *p_stObj, ubiS16 xBox)
{
    COL_tdstParallelBox *p_stBox = &p_stObj->d_stListOfParallelBoxes[xBox];
    MTH3D_tdstVector *p_stMin = &p_stBox->stMinPoint;
    MTH3D_tdstVector *p_stMax = &p_stBox->stMaxPoint;
    ACP_tdxBool bInit = 0;
    ubiS16 xElem, xIndex;

    for (xElem = 0; xElem < p_stObj->xNbElements; xElem++) {
        ubiS16 xType = p_stObj->d_xListOfElementsTypes[xElem];

        if (xBox != COL_fn_xParallelBoxOfElement(p_stObj, xType, xElem))
            continue;
        switch (xType) {
        case COL_C_xElementIndexedTriangles: {
            COL_tdstElementIndexedTriangles *p_stTri = p_stObj->d_stListOfElements[xElem];

            if (!bInit && p_stTri->xNbFaces != 0) {
                bInit = 1;
                COL_fn_vInitBoxWithPoint(p_stMin, p_stMax, p_stObj,
                                         (void *const *)&p_stTri->d_stListOfFacesTripled, 0);
            }
            for (xIndex = 0; xIndex < p_stTri->xNbFaces; xIndex++) {
                COL_tdstTripledIndex *a_stFaces;

                a_stFaces = p_stTri->d_stListOfFacesTripled;
                COL_fn_vUpdateMinMaxBoxWithPoint(p_stMin, p_stMax,
                                                 &p_stObj->d_stListOfPoints[a_stFaces[xIndex].a3_xIndex[0]]);
                a_stFaces = p_stTri->d_stListOfFacesTripled;
                COL_fn_vUpdateMinMaxBoxWithPoint(p_stMin, p_stMax,
                                                 &p_stObj->d_stListOfPoints[a_stFaces[xIndex].a3_xIndex[1]]);
                a_stFaces = p_stTri->d_stListOfFacesTripled;
                COL_fn_vUpdateMinMaxBoxWithPoint(p_stMin, p_stMax,
                                                 &p_stObj->d_stListOfPoints[a_stFaces[xIndex].a3_xIndex[2]]);
            }
            break;
        }
        case COL_C_xElementSpheres: {
            COL_tdstElementSpheres *p_stSpheres = p_stObj->d_stListOfElements[xElem];

            if (!bInit && p_stSpheres->xNbSpheres != 0) {
                bInit = 1;
                COL_fn_vInitBoxWithPoint(p_stMin, p_stMax, p_stObj,
                                         (void *const *)&p_stSpheres->d_stListOfSpheres,
                                         __builtin_offsetof(COL_tdstIndexedSphere, xCenterPoint));
            }
            for (xIndex = 0; xIndex < p_stSpheres->xNbSpheres; xIndex++)
                COL_fn_vUpdateMinMaxBoxWithPoint(
                    p_stMin, p_stMax,
                    &p_stObj->d_stListOfPoints[p_stSpheres->d_stListOfSpheres[xIndex].xCenterPoint]);
            break;
        }
        case COL_C_xElementAlignedBoxes: {
            COL_tdstElementAlignedBoxes *p_stBoxes = p_stObj->d_stListOfElements[xElem];

            if (!bInit && p_stBoxes->xNbAlignedBoxes != 0) {
                bInit = 1;
                COL_fn_vInitBoxWithPoint(p_stMin, p_stMax, p_stObj,
                                         (void *const *)&p_stBoxes->d_stListOfAlignedBoxes, 0);
            }
            for (xIndex = 0; xIndex < p_stBoxes->xNbAlignedBoxes; xIndex++) {
                COL_fn_vUpdateMinMaxBoxWithPoint(
                    p_stMin, p_stMax,
                    &p_stObj->d_stListOfPoints[p_stBoxes->d_stListOfAlignedBoxes[xIndex].xMinPoint]);
                COL_fn_vUpdateMinMaxBoxWithPoint(
                    p_stMin, p_stMax,
                    &p_stObj->d_stListOfPoints[p_stBoxes->d_stListOfAlignedBoxes[xIndex].xMaxPoint]);
            }
            break;
        }
        }
    }
}

/* 0x96110 : agrandit la sphère (centre, rayon) pour contenir tous les points de l'objet, puis toutes les
 * sphères de ses éléments « sphères » */
void COL_fn_vAddObjectToSphere(COL_tdstCollideObject *p_stObj, MTH3D_tdstVector *p_stCenter,
                               MTH_tdxReal *p_xRadius)
{
    MTH3D_tdstVector *p_stPoint = p_stObj->d_stListOfPoints;
    MTH3D_tdstVector stSphereCenter;
    ubiS32 lIndex, lElem, lSphere;

    for (lIndex = 0; lIndex < p_stObj->xNbPoints; lIndex++, p_stPoint++)
        COL_fn_vComputeBoundingSphereOfOneSphereAndOnePoint(p_stCenter, p_xRadius, p_stCenter, *p_xRadius,
                                                            p_stPoint);
    for (lElem = 0; lElem < p_stObj->xNbElements; lElem++) {
        COL_tdstElementSpheres *p_stSpheres;

        if (p_stObj->d_xListOfElementsTypes[lElem] != COL_C_xElementSpheres)
            continue;
        p_stSpheres = p_stObj->d_stListOfElements[lElem];
        for (lSphere = 0; lSphere < p_stSpheres->xNbSpheres; lSphere++) {
            COL_tdstIndexedSphere *p_stSphere = &p_stSpheres->d_stListOfSpheres[lSphere];
            MTH3D_tdstVector *p_stSrc = &p_stObj->d_stListOfPoints[p_stSphere->xCenterPoint];

            stSphereCenter.xX = p_stSrc->xX;
            stSphereCenter.xY = p_stSrc->xY;
            stSphereCenter.xZ = p_stSrc->xZ;
            COL_fn_vComputeBoundingSphereOfTwoSpheres(p_stCenter, p_xRadius, p_stCenter, *p_xRadius,
                                                      &stSphereCenter, p_stSphere->xRadius);
        }
    }
}

/* 0x96df0 : fin de modification : calcule les boîtes parallèles (en créant la liste au besoin), puis la
 * sphère englobante en partant du premier point avec un rayon nul */
void COL_vEndModifyObject(COL_tdstCollideObject *p_stObj)
{
    ubiS16 xNbBoxes = p_stObj->xNbParallelBoxes;
    ubiS16 xBox;
    MTH3D_tdstVector *p_stFirst;

    if (xNbBoxes != 0) {
        if (p_stObj->d_stListOfParallelBoxes == NULL)
            COL_vCreateObjectListOfParallelBox(p_stObj, xNbBoxes);
        for (xBox = 0; xBox < p_stObj->xNbParallelBoxes; xBox++)
            COL_vComputeObjectParallelBox(p_stObj, xBox);
    }
    p_stFirst = p_stObj->d_stListOfPoints;
    p_stObj->xBoudingSphereCenter.xX = p_stFirst->xX;
    p_stObj->xBoudingSphereCenter.xY = p_stFirst->xY;
    p_stObj->xBoudingSphereCenter.xZ = p_stFirst->xZ;
    p_stObj->xBoudingSphereRadius = 0.0f;
    COL_fn_vAddObjectToSphere(p_stObj, &p_stObj->xBoudingSphereCenter, &p_stObj->xBoudingSphereRadius);
}

/* ======== Octree : sélection des feuilles touchées par une boîte ou un segment ======== */

extern ubiS16 COL_g_xOctreeDepth;          /* profondeur courante de l'exploration */
extern ubiS16 COL_g_xOctreeSelectedDepth;  /* profondeur du dernier nœud retenu (supposé) */

/* 0x9f6e0 : retient (au plus 100) les feuilles non vides dont la boîte coupe [Min, Max] */
void COL_fn_vExploreRecursiveOctreeWithBox(COL_tdstOctreeNode *p_stNode, MTH3D_tdstVector *p_stMin,
                                           MTH3D_tdstVector *p_stMax, COL_tdstOctreeNode **a_p_stSelected,
                                           ubiS16 *p_xNbSelected)
{
    ubiS32 lChild;

    COL_g_xOctreeDepth++;
    if (INT_fn_bIntersectBoxWithBox(p_stMin, p_stMax, &p_stNode->stMinPart, &p_stNode->stMaxPart)) {
        if (p_stNode->p_pstChildList != NULL) {
            for (lChild = 0; lChild < COL_C_xOctreeNbChildren; lChild++)
                COL_fn_vExploreRecursiveOctreeWithBox(p_stNode->p_pstChildList[lChild], p_stMin, p_stMax,
                                                      a_p_stSelected, p_xNbSelected);
        } else if (p_stNode->d_xFaceIndexList != NULL && *p_xNbSelected < COL_C_xOctreeMaxSelectedNodes) {
            a_p_stSelected[*p_xNbSelected] = p_stNode;
            (*p_xNbSelected)++;
            COL_g_xOctreeSelectedDepth = COL_g_xOctreeDepth;
        }
    }
    COL_g_xOctreeDepth--;
}

/* 0x9f610 */
void COL_fn_vExploreOctreeWithBox(COL_tdstOctree *p_stOctree, MTH3D_tdstVector *p_stMin, MTH3D_tdstVector *p_stMax,
                                  COL_tdstOctreeNode **a_p_stSelected, ubiS16 *p_xNbSelected)
{
    *p_xNbSelected = 0;
    COL_g_xOctreeSelectedDepth = 0;
    COL_g_xOctreeDepth = 0;
    if (p_stOctree != NULL)
        COL_fn_vExploreRecursiveOctreeWithBox(p_stOctree->p_stOctreeRoot, p_stMin, p_stMax, a_p_stSelected,
                                              p_xNbSelected);
}

/* 0x9f340 : retient (au plus 100) les feuilles non vides coupées par le segment, triées par distance
 * croissante le long du segment (tri par insertion ; au-delà de 100 la plus lointaine est perdue) */
void COL_fn_vExploreRecursiveOctreeWithSegment(COL_tdstOctreeNode *p_stNode, MTH3D_tdstVector *p_stStart,
                                               MTH3D_tdstVector *p_stVector, COL_tdstOctreeNode **a_p_stSelected,
                                               MTH_tdxReal *a_xDistances, ubiS16 *p_xNbSelected)
{
    MTH_tdxReal xDistance = 0.0f;
    ubiS32 lChild;
    ubiS16 xIndex;

    COL_g_xOctreeDepth++;
    if (INT_fn_bDetectIntersectSegmentWithBox(p_stStart, p_stVector, &p_stNode->stMinPart, &p_stNode->stMaxPart,
                                              &xDistance)) {
        if (p_stNode->p_pstChildList != NULL) {
            for (lChild = 0; lChild < COL_C_xOctreeNbChildren; lChild++)
                COL_fn_vExploreRecursiveOctreeWithSegment(p_stNode->p_pstChildList[lChild], p_stStart, p_stVector,
                                                          a_p_stSelected, a_xDistances, p_xNbSelected);
        } else if (p_stNode->d_xFaceIndexList != NULL) {
            /* décale vers la fin les nœuds plus lointains */
            for (xIndex = *p_xNbSelected; xIndex > 0 && xDistance < a_xDistances[xIndex - 1]; xIndex--) {
                if (xIndex < COL_C_xOctreeMaxSelectedNodes) {
                    a_p_stSelected[xIndex] = a_p_stSelected[xIndex - 1];
                    a_xDistances[xIndex] = a_xDistances[xIndex - 1];
                }
            }
            if (xIndex < COL_C_xOctreeMaxSelectedNodes) {
                a_p_stSelected[xIndex] = p_stNode;
                a_xDistances[xIndex] = xDistance;
                if (*p_xNbSelected < COL_C_xOctreeMaxSelectedNodes)
                    (*p_xNbSelected)++;
            }
            COL_g_xOctreeSelectedDepth = COL_g_xOctreeDepth;
        }
    }
    COL_g_xOctreeDepth--;
}

/* 0x9f270 */
void COL_fn_vExploreOctreeWithSegment(COL_tdstOctree *p_stOctree, MTH3D_tdstVector *p_stStart,
                                      MTH3D_tdstVector *p_stVector, COL_tdstOctreeNode **a_p_stSelected,
                                      MTH_tdxReal *a_xDistances, ubiS16 *p_xNbSelected)
{
    *p_xNbSelected = 0;
    COL_g_xOctreeSelectedDepth = 0;
    COL_g_xOctreeDepth = 0;
    if (p_stOctree != NULL)
        COL_fn_vExploreRecursiveOctreeWithSegment(p_stOctree->p_stOctreeRoot, p_stStart, p_stVector,
                                                  a_p_stSelected, a_xDistances, p_xNbSelected);
}

/* ======== Collision statique d'un objet géométrique (ses sphères) contre un autre objet ======== */

extern COL_tdstGVForCollision COL_g_stGVForCollision;
extern COL_tdstGVForCollision *COL_g_p_stCurrentGVForCollision;
extern MTH3D_tdstVector *COL_g_p_stCurrentFaceNormal;
extern ubiS32 *COL_g_d_lOctreeFaceStamp;
extern ubiS32 COL_g_lOctreeFaceStamp;
extern MTH_tdxReal COL_g_xCurrentEdgeCoefficient;

#define COL_C_lNoSphereMask (-1) /* lSpheresMask : toutes les sphères */
#define COL_C_ulInitialFlags 0x01FFFFFFu

/* Bit n d'un masque, comme slw (0 au-delà de 31) */
static ubiU32 COL_fn_ulBit(ubiS32 lBit)
{
    return (lBit & 63) >= 32 ? 0 : 1u << (lBit & 31);
}

/* 0x94e00 : matrices de l'objet 1 dans le repère de l'objet 2 ; ne garde les tests géométriques que si
 * l'objet 1 a un élément qui sait entrer en collision ; échelle de l'objet 2 */
void COL_fn_vInitCollideStaticGeomObjWithStaticGeomObj(COL_tdstGVForCollision *p_stGV)
{
    ubiS16 xNbElements, xElem;
    ACP_tdxBool bHasCollidingElement;

    MAT_fn_vSetIdentity(&p_stGV->stInvMatrix2);
    MAT_fn_vSetIdentity(&p_stGV->stT0Matrix1In2);
    MAT_fn_vSetIdentity(&p_stGV->stT1Matrix1In2);
    MAT_fn_vSetIdentity(&p_stGV->stMatrix174);
    MAT_fn_vSetIdentity(&p_stGV->stMatrix1c8);
    MAT_fn_vInvert(&p_stGV->stInvMatrix2, p_stGV->p_stMatrix2);
    MAT_fn_vCompose(&p_stGV->stT0Matrix1In2, &p_stGV->stInvMatrix2, p_stGV->p_stT0Matrix1);
    MAT_fn_vCompose(&p_stGV->stT1Matrix1In2, &p_stGV->stInvMatrix2, p_stGV->p_stT1Matrix1);

    bHasCollidingElement = 0;
    xNbElements = p_stGV->p_stObj1->xNbElements;
    for (xElem = 0; xElem < xNbElements; xElem++) {
        ubiS16 xType = p_stGV->p_stObj1->d_xListOfElementsTypes[xElem];

        if (xType == COL_C_xElementIndexedTriangles || xType == COL_C_xElementSpheres ||
            xType == COL_C_xElementAlignedBoxes) {
            bHasCollidingElement = 1;
            break;
        }
    }
    if (!bHasCollidingElement)
        p_stGV->ulFlags &= COL_C_ulFlagsKeptWithoutCollidingElement;

    p_stGV->p_stOctree2 = p_stGV->p_stObj2->p_stOctree;
    if (p_stGV->bTranslationOnly2)
        p_stGV->xScale2 = 1.0f;
    else
        p_stGV->xScale2 = MAT_fn_xGetMaxScale(p_stGV->p_stMatrix2);
}

/* Centre (repère de l'objet 2) de la sphère xSphere de l'élément « sphères » courant de l'objet 1 */
static void COL_fn_vGetSphere1CenterIn2(COL_tdstGVForCollision *p_stGV, MTH3D_tdstVector *p_stCenter,
                                        ubiS32 lSphere)
{
    COL_tdstIndexedSphere *p_stSphere = &p_stGV->p_stSpheres1->d_stListOfSpheres[lSphere];

    MAT_fn_vApplyOnVertex(p_stCenter, &p_stGV->stT0Matrix1In2,
                          &p_stGV->p_stObj1->d_stListOfPoints[p_stSphere->xCenterPoint]);
}

/* 0x97f20 : boîte englobant toutes les sphères (début du mouvement) de l'élément courant de l'objet 1 ;
 * pour chaque boîte parallèle de l'objet 2 qu'elle touche, masque des sphères qui la touchent. Vrai si une
 * sphère au moins touche une boîte (on s'arrête à la première si bStopAtFirst). */
ACP_tdxBool COL_fn_bCollideStaticElementSpheresWithStaticBoundingVolumes(COL_tdstGVForCollision *p_stGV,
                                                                         ubiS32 *a_lMasks, ubiU8 bStopAtFirst)
{
    MTH3D_tdstVector stCenter, stAllMin, stAllMax, stMin, stMax;
    COL_tdstParallelBox *p_stBox;
    ACP_tdxBool bResult = 0;
    ubiS16 xSphere, xBox;

    COL_fn_vGetSphere1CenterIn2(p_stGV, &stCenter, 0);
    COL_fn_vComputeBoundingBoxOfSphere(&stAllMin, &stAllMax, &stCenter,
                                       p_stGV->p_stSpheres1->d_stListOfSpheres[0].xRadius / p_stGV->xScale2);
    for (xSphere = 1; xSphere < p_stGV->p_stSpheres1->xNbSpheres; xSphere++) {
        COL_fn_vGetSphere1CenterIn2(p_stGV, &stCenter, xSphere);
        COL_fn_vComputeBoundingBoxOfSphereAndBox(
            &stAllMin, &stAllMax, &stCenter,
            p_stGV->p_stSpheres1->d_stListOfSpheres[xSphere].xRadius / p_stGV->xScale2, &stAllMin, &stAllMax);
    }

    p_stBox = p_stGV->p_stObj2->d_stListOfParallelBoxes;
    for (xBox = 0; xBox < p_stGV->p_stObj2->xNbParallelBoxes; xBox++, p_stBox++) {
        a_lMasks[xBox] = 0;
        if (!COL_fn_bDetectCollisionBetweenTwoParallelBoxes(&stAllMax, &stAllMin, &p_stBox->stMaxPoint,
                                                            &p_stBox->stMinPoint))
            continue;
        for (xSphere = 0; xSphere < p_stGV->p_stSpheres1->xNbSpheres; xSphere++) {
            COL_fn_vGetSphere1CenterIn2(p_stGV, &stCenter, xSphere);
            COL_fn_vComputeBoundingBoxOfSphere(
                &stMin, &stMax, &stCenter,
                p_stGV->p_stSpheres1->d_stListOfSpheres[xSphere].xRadius / p_stGV->xScale2);
            if (COL_fn_bDetectCollisionBetweenTwoParallelBoxes(&stMax, &stMin, &p_stBox->stMaxPoint,
                                                               &p_stBox->stMinPoint)) {
                a_lMasks[xBox] |= COL_fn_ulBit(xSphere);
                bResult = 1;
                if (bStopAtFirst)
                    return 1;
            }
        }
    }
    return bResult;
}

/* Sphère courante de l'objet 1 (xSphere) : centres au début et à la fin du mouvement dans le repère de
 * l'objet 2, et déplacement */
static void COL_fn_vSetCurrentSphere1(COL_tdstGVForCollision *p_stGV, ubiS32 lSphere)
{
    COL_tdstIndexedSphere *p_stSphere = &p_stGV->p_stSpheres1->d_stListOfSpheres[lSphere];
    MTH3D_tdstVector *p_stPoint;

    p_stGV->p_stSphere1 = p_stSphere;
    p_stPoint = &p_stGV->p_stObj1->d_stListOfPoints[p_stSphere->xCenterPoint];
    p_stGV->p_stCenterPoint1 = p_stPoint;
    MAT_fn_vApplyOnVertex(&p_stGV->stT0Center, &p_stGV->stT0Matrix1In2, p_stPoint);
    MAT_fn_vApplyOnVertex(&p_stGV->stT1Center, &p_stGV->stT1Matrix1In2, p_stGV->p_stCenterPoint1);
}

/* Déplacement de la sphère courante */
static void COL_fn_vComputeMove(COL_tdstGVForCollision *p_stGV)
{
    MTH_tdxReal xX = p_stGV->stT1Center.xX - p_stGV->stT0Center.xX;
    MTH_tdxReal xY = p_stGV->stT1Center.xY - p_stGV->stT0Center.xY;
    MTH_tdxReal xZ = p_stGV->stT1Center.xZ - p_stGV->stT0Center.xZ;

    p_stGV->stMove.xX = xX;
    p_stGV->stMove.xY = xY;
    p_stGV->stMove.xZ = xZ;
}

/* Rayon de la sphère courante, ramené à l'échelle de l'objet 2 */
static void COL_fn_vSetCurrentRadius(COL_tdstGVForCollision *p_stGV)
{
    p_stGV->xRadius = p_stGV->p_stSphere1->xRadius / p_stGV->xScale2;
}

/* Arête courante [A, B] (C : sommet opposé), matériaux si bSetMaterials, coefficient de l'arête et normale de
 * la face, puis test de la sphère contre l'arête lEdge de la face */
static void COL_fn_vCollideWithEdge(COL_tdstGVForCollision *p_stGV, MTH3D_tdstVector *p_stA,
                                    MTH3D_tdstVector *p_stB, MTH3D_tdstVector *p_stC, ubiS32 lFace, ubiS32 lEdge,
                                    ACP_tdxBool bSetMaterials)
{
    COL_tdstElementIndexedTriangles *p_stTri;
    COL_tdstTripledIndex *a_stFacesEdges;
    MTH_tdxReal xX, xY, xZ;
    MTH3D_tdstVector *p_stEdge;
    ubiS16 xEdge;

    p_stGV->p_stEdgeStart = p_stA;
    p_stGV->p_stEdgeOppositePoint = p_stB;
    xX = p_stB->xX - p_stA->xX;
    xY = p_stB->xY - p_stA->xY;
    xZ = p_stB->xZ - p_stA->xZ;
    p_stGV->stEdgeVector.xX = xX;
    p_stGV->stEdgeVector.xY = xY;
    p_stGV->stEdgeVector.xZ = xZ;
    p_stGV->p_stEdgeOppositePoint = p_stC;
    if (bSetMaterials) {
        p_stGV->hMaterial1 = p_stGV->p_stSphere1->hMaterial;
        p_stGV->hMaterial2 = p_stGV->p_stTriangles2->hMaterial;
    }
    p_stTri = p_stGV->p_stTriangles2;
    a_stFacesEdges = p_stTri->d_xListOfFacesEdges;
    xEdge = a_stFacesEdges[lFace].a3_xIndex[lEdge];
    p_stEdge = &p_stTri->d_stListOfEdges[xEdge];
    COL_g_xCurrentEdgeCoefficient = p_stTri->d_xListOfEdgesCoefficients[xEdge];
    COL_g_p_stCurrentFaceNormal = &p_stGV->p_stTriangles2->d_stListOfFacesNormals[lFace];
    COL_fn_vCollideStaticSphereWithStaticEdge(p_stGV, p_stEdge);
}

/* 0x98e10 : chaque sphère retenue de l'objet 1 contre chaque face de l'élément « triangles » courant de
 * l'objet 2 (la face, puis ses trois arêtes) */
void COL_fn_vCollideStaticElementSpheresWithStaticElementIndexedTriangles(COL_tdstGVForCollision *p_stGV)
{
    ubiS16 xSphere, xEdge;

    for (xSphere = 0; xSphere < p_stGV->p_stSpheres1->xNbSpheres; xSphere++) {
        ubiS32 lMask = p_stGV->lSpheresMask;

        if (lMask != COL_C_lNoSphereMask && (lMask & COL_fn_ulBit(xSphere)) == 0)
            continue;
        COL_fn_vSetCurrentSphere1(p_stGV, xSphere);
        COL_fn_vComputeMove(p_stGV);
        COL_fn_vSetCurrentRadius(p_stGV);
        COL_fn_vEnlargeSphereIfNecessary(p_stGV);
        for (p_stGV->xFace2 = 0; p_stGV->xFace2 < p_stGV->p_stTriangles2->xNbFaces; p_stGV->xFace2++) {
            p_stGV->hMaterial1 = p_stGV->p_stSphere1->hMaterial;
            p_stGV->hMaterial2 = p_stGV->p_stTriangles2->hMaterial;
            COL_fn_bCollideStaticSphereWithStaticIndexedTriangle(p_stGV, 0);
            for (xEdge = 0; xEdge < 3; xEdge++) {
                /* l'original relit la face et les listes avant chaque sommet */
                COL_tdstTripledIndex *a_stFaces;
                MTH3D_tdstVector *p_stA, *p_stB, *p_stC;

                a_stFaces = p_stGV->p_stTriangles2->d_stListOfFacesTripled;
                p_stA = &p_stGV->p_stObj2->d_stListOfPoints[a_stFaces[p_stGV->xFace2].a3_xIndex[xEdge]];
                p_stGV->p_stEdgeStart = p_stA;
                a_stFaces = p_stGV->p_stTriangles2->d_stListOfFacesTripled;
                p_stB = &p_stGV->p_stObj2->d_stListOfPoints[a_stFaces[p_stGV->xFace2].a3_xIndex[(xEdge + 1) % 3]];
                a_stFaces = p_stGV->p_stTriangles2->d_stListOfFacesTripled;
                p_stC = &p_stGV->p_stObj2->d_stListOfPoints[a_stFaces[p_stGV->xFace2].a3_xIndex[(xEdge + 2) % 3]];
                COL_fn_vCollideWithEdge(p_stGV, p_stGV->p_stEdgeStart, p_stB, p_stC, p_stGV->xFace2, xEdge, 0);
            }
        }
    }
}

/* 0x98820 : chaque sphère de l'objet 1 contre chaque sphère de l'élément courant de l'objet 2 */
void COL_fn_vCollideStaticElementSpheresWithStaticElementSpheres(COL_tdstGVForCollision *p_stGV)
{
    ubiS16 xSphere1, xSphere2;

    COL_g_p_stCurrentGVForCollision = p_stGV;
    for (xSphere1 = 0; xSphere1 < p_stGV->p_stSpheres1->xNbSpheres; xSphere1++) {
        COL_tdstIndexedSphere *p_stSphere = &p_stGV->p_stSpheres1->d_stListOfSpheres[xSphere1];

        p_stGV->p_stSphere1 = p_stSphere;
        p_stGV->p_stCenterPoint1 = &p_stGV->p_stObj1->d_stListOfPoints[p_stSphere->xCenterPoint];
        p_stGV->xRadius = p_stSphere->xRadius / p_stGV->xScale2;
        MAT_fn_vApplyOnVertex(&p_stGV->stT0Center, &p_stGV->stT0Matrix1In2, p_stGV->p_stCenterPoint1);
        MAT_fn_vApplyOnVertex(&p_stGV->stT1Center, &p_stGV->stT1Matrix1In2, p_stGV->p_stCenterPoint1);
        COL_fn_vComputeMove(p_stGV);
        COL_fn_vEnlargeSphereIfNecessary(p_stGV);
        for (xSphere2 = 0; xSphere2 < p_stGV->p_stSpheres2->xNbSpheres; xSphere2++) {
            p_stGV->p_stSphere2 = &p_stGV->p_stSpheres2->d_stListOfSpheres[xSphere2];
            p_stGV->hMaterial1 = p_stGV->p_stSphere1->hMaterial;
            p_stGV->hMaterial2 = p_stGV->p_stSphere2->hMaterial;
            COL_fn_vCollideStaticSphereWithStaticSphere(p_stGV);
        }
    }
}

/* 0x97cf0 : chaque sphère de l'objet 1 contre chaque boîte alignée de l'élément courant de l'objet 2. Les
 * centres ne subissent que la translation relative des matrices (pas de rotation). */
void COL_fn_vCollideStaticElementSpheresWithStaticElementAlignedBoxes(COL_tdstGVForCollision *p_stGV)
{
    ubiS16 xSphere, xBox;

    for (xSphere = 0; xSphere < p_stGV->p_stSpheres1->xNbSpheres; xSphere++) {
        COL_tdstIndexedSphere *p_stSphere = &p_stGV->p_stSpheres1->d_stListOfSpheres[xSphere];
        MTH3D_tdstVector *p_stPoint, *p_stT2, *p_stT0, *p_stT1;
        MTH_tdxReal xX0, xY0, xZ0, xX1, xY1, xZ1;

        p_stGV->p_stSphere1 = p_stSphere;
        p_stPoint = &p_stGV->p_stObj1->d_stListOfPoints[p_stSphere->xCenterPoint];
        p_stGV->p_stCenterPoint1 = p_stPoint;
        p_stGV->xRadius = p_stSphere->xRadius / p_stGV->xScale2;
        p_stT2 = (MTH3D_tdstVector *)&p_stGV->p_stMatrix2->stTransformMatrix.stCol_3;
        p_stT0 = (MTH3D_tdstVector *)&p_stGV->p_stT0Matrix1->stTransformMatrix.stCol_3;
        p_stT1 = (MTH3D_tdstVector *)&p_stGV->p_stT1Matrix1->stTransformMatrix.stCol_3;
        xX0 = (p_stT0->xX - p_stT2->xX) + p_stPoint->xX;
        xY0 = (p_stT0->xY - p_stT2->xY) + p_stPoint->xY;
        xZ0 = (p_stT0->xZ - p_stT2->xZ) + p_stPoint->xZ;
        p_stGV->stT0Center.xX = xX0;
        p_stGV->stT0Center.xY = xY0;
        p_stGV->stT0Center.xZ = xZ0;
        xX1 = (p_stT1->xX - p_stT2->xX) + p_stPoint->xX;
        xY1 = (p_stT1->xY - p_stT2->xY) + p_stPoint->xY;
        xZ1 = (p_stT1->xZ - p_stT2->xZ) + p_stPoint->xZ;
        p_stGV->stT1Center.xX = xX1;
        p_stGV->stT1Center.xY = xY1;
        p_stGV->stT1Center.xZ = xZ1;
        p_stGV->stMove.xX = xX1 - xX0;
        p_stGV->stMove.xY = xY1 - xY0;
        p_stGV->stMove.xZ = xZ1 - xZ0;
        COL_fn_vEnlargeSphereIfNecessary(p_stGV);
        for (xBox = 0; xBox < p_stGV->p_stAlignedBoxes2->xNbAlignedBoxes; xBox++) {
            COL_tdstIndexedAlignedBox *p_stBox = &p_stGV->p_stAlignedBoxes2->d_stListOfAlignedBoxes[xBox];

            p_stGV->p_stAlignedBox2 = p_stBox;
            p_stGV->p_stBoxMinPoint2 = &p_stGV->p_stObj2->d_stListOfPoints[p_stBox->xMinPoint];
            p_stGV->p_stBoxMaxPoint2 = &p_stGV->p_stObj2->d_stListOfPoints[p_stBox->xMaxPoint];
            p_stGV->hMaterial1 = p_stGV->p_stSphere1->hMaterial;
            p_stGV->hMaterial2 = p_stBox->hMaterial;
            COL_fn_vCollideStaticSphereWithStaticAlignedBox(p_stGV);
        }
    }
}

/* Index compressé de la liste de faces d'une feuille d'octree : un octet (< 128) ou deux octets, bit fort
 * du premier effacé */
static ubiU8 *COL_fn_p_ucReadPackedIndex(ubiU8 *p_ucData, ubiS16 *p_xIndex)
{
    ubiU8 ucFirst = p_ucData[0];

    if (ucFirst < 128) {
        *p_xIndex = ucFirst;
        return p_ucData + 1;
    }
    *p_xIndex = (ubiS16)(((ucFirst << 8) | p_ucData[1]) & 0x7FFF);
    return p_ucData + 2;
}

/* Case du tableau des passages pour la face xFace de l'élément courant de l'objet 2 */
static ubiS32 *COL_fn_p_lFaceStamp(COL_tdstGVForCollision *p_stGV, ubiS16 xFace)
{
    return &COL_g_d_lOctreeFaceStamp[xFace + p_stGV->p_stOctree2->d_xElementBasesTable[p_stGV->xElement2]];
}

/* 0x983c0 : chaque sphère de l'objet 1 contre les faces des feuilles d'octree de l'objet 2 que touche la boîte
 * de la sphère ; une face déjà vue pendant le passage de la même sphère n'est pas retestée */
void COL_fn_vCollideStaticElementSpheresWithStaticOctree(COL_tdstGVForCollision *p_stGV)
{
    MTH3D_tdstVector stMin, stMax;
    ubiS16 xSphere, xNode, xEdge;

    for (xSphere = 0; xSphere < p_stGV->p_stSpheres1->xNbSpheres; xSphere++) {
        COL_tdstIndexedSphere *p_stSphere = &p_stGV->p_stSpheres1->d_stListOfSpheres[xSphere];

        p_stGV->p_stSphere1 = p_stSphere;
        p_stGV->p_stCenterPoint1 = &p_stGV->p_stObj1->d_stListOfPoints[p_stSphere->xCenterPoint];
        p_stGV->xRadius = p_stSphere->xRadius / p_stGV->xScale2;
        MAT_fn_vApplyOnVertex(&p_stGV->stT0Center, &p_stGV->stT0Matrix1In2, p_stGV->p_stCenterPoint1);
        MAT_fn_vApplyOnVertex(&p_stGV->stT1Center, &p_stGV->stT1Matrix1In2, p_stGV->p_stCenterPoint1);
        COL_fn_vComputeMove(p_stGV);
        COL_fn_vEnlargeSphereIfNecessary(p_stGV);
        COL_fn_vComputeBoundingBoxOfSphere(&stMin, &stMax, &p_stGV->stT0Center, p_stGV->xRadius);
        COL_fn_vExploreOctreeWithBox(p_stGV->p_stOctree2, &stMin, &stMax, p_stGV->a_p_stSelectedNodes,
                                     &p_stGV->xNbSelectedNodes);
        COL_g_lOctreeFaceStamp++;

        for (xNode = 0; xNode < p_stGV->xNbSelectedNodes; xNode++) {
            ubiU8 *p_ucData = p_stGV->a_p_stSelectedNodes[xNode]->d_xFaceIndexList;
            ubiS16 xNbFaces = (ubiS16)*(ubiU16 *)p_ucData; /* nombre de faces, puis les index */
            ubiU8 ucFace;

            p_ucData += 2;
            for (ucFace = 0; ucFace < xNbFaces; ucFace++) {
                ubiS16 xElement, xFace;

                p_ucData = COL_fn_p_ucReadPackedIndex(p_ucData, &xElement);
                p_stGV->xElement2 = xElement;
                p_ucData = COL_fn_p_ucReadPackedIndex(p_ucData, &xFace);
                if (COL_g_lOctreeFaceStamp == *COL_fn_p_lFaceStamp(p_stGV, xFace))
                    continue; /* déjà testée */

                switch (p_stGV->p_stObj2->d_xListOfElementsTypes[p_stGV->xElement2]) {
                case COL_C_xElementIndexedTriangles:
                    if (p_stGV->ulFlags & COL_C_ulFlagSphereWithTriangles) {
                        COL_tdstElementIndexedTriangles *p_stTri =
                            p_stGV->p_stObj2->d_stListOfElements[p_stGV->xElement2];

                        p_stGV->p_stTriangles2 = p_stTri;
                        p_stGV->xFace2 = xFace;
                        p_stGV->hMaterial1 = p_stGV->p_stSphere1->hMaterial;
                        p_stGV->hMaterial2 = p_stTri->hMaterial;
                        if (COL_fn_bCollideStaticSphereWithStaticIndexedTriangle(p_stGV, 0))
                            break;
                    }
                    if (p_stGV->ulFlags & COL_C_ulFlagSphereWithEdges) {
                        COL_tdstTripledIndex *p_stFace =
                            &((COL_tdstTripledIndex *)p_stGV->p_stTriangles2->d_stListOfFacesTripled)[xFace];
                        MTH3D_tdstVector *a_stPoints = p_stGV->p_stObj2->d_stListOfPoints;
                        MTH3D_tdstVector *p_stA = &a_stPoints[p_stFace->a3_xIndex[0]];
                        MTH3D_tdstVector *p_stB = &a_stPoints[p_stFace->a3_xIndex[1]];
                        MTH3D_tdstVector *p_stC = &a_stPoints[p_stFace->a3_xIndex[2]];

                        for (xEdge = 0; xEdge < 3; xEdge++) {
                            MTH3D_tdstVector *p_stNext = p_stA;

                            COL_fn_vCollideWithEdge(p_stGV, p_stA, p_stB, p_stC, xFace, xEdge, 1);
                            p_stA = p_stB;
                            p_stB = p_stC;
                            p_stC = p_stNext;
                        }
                    }
                    break;
                case COL_C_xElementSpheres:
                    if (p_stGV->ulFlags & COL_C_ulFlagSphereWithSpheres) {
                        p_stGV->p_stSpheres2 = p_stGV->p_stObj2->d_stListOfElements[p_stGV->xElement2];
                        /* p_stSphere2 n'est pas mis à jour ici (comme dans l'original) */
                        p_stGV->hMaterial1 = p_stGV->p_stSphere1->hMaterial;
                        p_stGV->hMaterial2 = p_stGV->p_stSphere2->hMaterial;
                        COL_fn_vCollideStaticSphereWithStaticSphere(p_stGV);
                    }
                    break;
                }
                *COL_fn_p_lFaceStamp(p_stGV, xFace) = COL_g_lOctreeFaceStamp;
            }
        }
    }
}

/* 0x981b0 : les sphères de l'élément courant de l'objet 1 contre les éléments de l'objet 2 (filtrés par ses
 * boîtes parallèles), ou contre son octree s'il en a un */
void COL_fn_vCollideStaticElementSpheresWithStaticElements(COL_tdstGVForCollision *p_stGV)
{
    ubiS32 a_lMasks[56]; /* masque des sphères par boîte parallèle de l'objet 2 */

    COL_g_p_stCurrentGVForCollision = p_stGV;
    if (p_stGV->p_stObj2->xNbParallelBoxes != 0 &&
        !COL_fn_bCollideStaticElementSpheresWithStaticBoundingVolumes(p_stGV, a_lMasks,
                                                                      p_stGV->p_stOctree2 != NULL))
        return;
    if (p_stGV->p_stOctree2 != NULL) {
        if (p_stGV->ulFlags & COL_C_ulFlagsSphereWithAnything)
            COL_fn_vCollideStaticElementSpheresWithStaticOctree(p_stGV);
        return;
    }
    for (p_stGV->xElement2 = 0; p_stGV->xElement2 < p_stGV->p_stObj2->xNbElements; p_stGV->xElement2++) {
        COL_tdstCollideObject *p_stObj2 = p_stGV->p_stObj2;
        ubiS16 xElement = p_stGV->xElement2;

        if (p_stObj2->xNbParallelBoxes != 0) {
            ubiS16 xBox = COL_xGetParallelBoxIndexOfElement(p_stObj2, xElement);
            ubiS32 lMask = (xBox == -1) ? COL_C_lNoSphereMask : a_lMasks[xBox];

            p_stGV->lSpheresMask = lMask;
            if (lMask == 0)
                continue;
        } else {
            p_stGV->lSpheresMask = COL_C_lNoSphereMask;
        }
        p_stObj2 = p_stGV->p_stObj2;
        xElement = p_stGV->xElement2;
        switch (p_stObj2->d_xListOfElementsTypes[xElement]) {
        case COL_C_xElementIndexedTriangles:
            if (p_stGV->ulFlags & COL_C_ulFlagSphereWithTriangles) {
                p_stGV->p_stTriangles2 = p_stObj2->d_stListOfElements[xElement];
                COL_fn_vCollideStaticElementSpheresWithStaticElementIndexedTriangles(p_stGV);
            }
            break;
        case COL_C_xElementSpheres:
            if (p_stGV->ulFlags & COL_C_ulFlagSphereWithSpheres) {
                p_stGV->p_stSpheres2 = p_stObj2->d_stListOfElements[xElement];
                COL_fn_vCollideStaticElementSpheresWithStaticElementSpheres(p_stGV);
            }
            break;
        case COL_C_xElementAlignedBoxes:
            if (p_stGV->ulFlags & COL_C_ulFlagSphereWithAlignedBoxes) {
                p_stGV->p_stAlignedBoxes2 = p_stObj2->d_stListOfElements[xElement];
                COL_fn_vCollideStaticElementSpheresWithStaticElementAlignedBoxes(p_stGV);
            }
            break;
        }
    }
}

/* 0x94bf0 : collision statique de l'objet 1 (ses éléments « sphères », de T0 à T1) contre l'objet 2 */
void COL_fn_vCollideStaticGeomObj1WithStaticGeomObj2(COL_tdstCollideObject *p_stObj1,
                                                     MAT_tdstTransformation *p_stT1Matrix1,
                                                     MAT_tdstTransformation *p_stT0Matrix1,
                                                     COL_tdstCollideObject *p_stObj2,
                                                     MAT_tdstTransformation *p_stMatrix2, void *p_vParameter,
                                                     ubiS16 xParameter, ubiU8 bTranslationOnly2,
                                                     ubiU8 ucParameter105)
{
    COL_tdstGVForCollision *p_stGV = &COL_g_stGVForCollision;
    ubiS16 xElem;

    p_stGV->bTranslationOnly2 = bTranslationOnly2;
    p_stGV->p_stObj1 = p_stObj1;
    p_stGV->ucParameter105 = ucParameter105;
    p_stGV->p_stT0Matrix1 = p_stT0Matrix1;
    p_stGV->p_stT1Matrix1 = p_stT1Matrix1;
    p_stGV->p_stObj2 = p_stObj2;
    p_stGV->p_stMatrix2 = p_stMatrix2;
    p_stGV->ulFlags = COL_C_ulInitialFlags;
    p_stGV->p_vParameter = p_vParameter;
    p_stGV->xParameter = xParameter;
    if (p_stObj1 == NULL || p_stObj2 == NULL || p_stObj1->xNbPoints == 0 || p_stObj2->xNbPoints == 0 ||
        p_stObj1->xNbElements == 0 || p_stObj2->xNbElements == 0)
        return;
    COL_fn_vInitCollideStaticGeomObjWithStaticGeomObj(p_stGV);
    if ((p_stGV->ulFlags & COL_C_ulFlagsAllTests) == 0)
        return;
    for (xElem = 0; xElem < p_stGV->p_stObj1->xNbElements; xElem++) {
        COL_tdstCollideObject *p_stObj = p_stGV->p_stObj1;

        if (p_stObj->d_xListOfElementsTypes[xElem] != COL_C_xElementSpheres ||
            (p_stGV->ulFlags & COL_C_ulFlagsSphereWithAnything) == 0)
            continue;
        p_stGV->p_stSpheres1 = p_stObj->d_stListOfElements[xElem];
        if (p_stGV->p_stSpheres1->xNbSpheres != 0)
            COL_fn_vCollideStaticElementSpheresWithStaticElements(p_stGV);
    }
}

/* 0x94f90 : test rapide entre la sphère englobante 1 et le volume englobant 2 (sphère, ou boîte parallèle si
 * bIsBox2), chacun dans son repère. Vrai si les volumes se touchent. */
ACP_tdxBool COL_fn_bDetectCollisionStaticGeomObjWithStaticGeomObj(COL_tdstBoundingSphere *p_stSphere1,
                                                                  MAT_tdstTransformation *p_stMatrix1,
                                                                  void *p_vBoundingVolume2,
                                                                  MAT_tdstTransformation *p_stMatrix2,
                                                                  ubiU8 bTranslationOnly2, ubiU8 ucUnused,
                                                                  ubiU8 bIsBox2)
{
    MTH3D_tdstVector stCenter1, stCenter2;
    MTH3D_tdstVector *p_stT2 = (MTH3D_tdstVector *)&p_stMatrix2->stTransformMatrix.stCol_3;
    MTH_tdxReal xScale1, xRadius2;

    (void)ucUnused;
    /* (COL_fn_p_stGetCenterOfBoundingSphere, 0x96660, renvoie la sphère elle-même) */
    MAT_fn_vApplyOnVertex(&stCenter1, p_stMatrix1, &p_stSphere1->stCenter);
    if (!bIsBox2) {
        COL_tdstBoundingSphere *p_stSphere2 = p_vBoundingVolume2;
        MTH_tdxReal xDx, xDy, xDz, xSum;

        if (bTranslationOnly2) {
            MTH_tdxReal xY = p_stSphere2->stCenter.xY + p_stT2->xY;
            MTH_tdxReal xZ = p_stSphere2->stCenter.xZ + p_stT2->xZ;
            MTH_tdxReal xX = p_stSphere2->stCenter.xX + p_stT2->xX;

            stCenter2.xY = xY;
            stCenter2.xZ = xZ;
            stCenter2.xX = xX;
            xRadius2 = COL_fn_xGetRadiusOfBoundingSphere(p_stSphere2);
        } else {
            MTH_tdxReal xScale2;

            MAT_fn_vApplyOnVertex(&stCenter2, p_stMatrix2, &p_stSphere2->stCenter);
            xScale2 = MAT_fn_xGetMaxScale(p_stMatrix2);
            xRadius2 = COL_fn_xGetRadiusOfBoundingSphere(p_stSphere2) * xScale2;
        }
        xScale1 = MAT_fn_xGetMaxScale(p_stMatrix1);
        xSum = R3_FMA(COL_fn_xGetRadiusOfBoundingSphere(p_stSphere1), xScale1, xRadius2);
        xDy = stCenter1.xY - stCenter2.xY;
        xDx = stCenter1.xX - stCenter2.xX;
        xDz = stCenter1.xZ - stCenter2.xZ;
        /* fcmpo puis « non supérieur » : un NaN compte comme une collision */
        return !(xDz * xDz + (xDx * xDx + xDy * xDy) > xSum * xSum);
    } else {
        COL_tdstParallelBox *p_stBox2 = p_vBoundingVolume2;
        MTH3D_tdstVector *p_stMax = COL_fn_pGetMaxPointOfParallelBox(p_stBox2);
        MTH3D_tdstVector *p_stMin = &p_stBox2->stMinPoint; /* (0x967d0 renvoie la boîte elle-même) */
        MTH3D_tdstVector stBoxMax, stBoxMin, stSphereMin, stSphereMax;
        MTH_tdxReal xTx = p_stT2->xX, xTy = p_stT2->xY, xTz = p_stT2->xZ;

        stBoxMax.xY = xTy + p_stMax->xY;
        stBoxMax.xZ = xTz + p_stMax->xZ;
        stBoxMax.xX = xTx + p_stMax->xX;
        stBoxMin.xY = xTy + p_stMin->xY;
        stBoxMin.xX = xTx + p_stMin->xX;
        stBoxMin.xZ = xTz + p_stMin->xZ;
        xScale1 = MAT_fn_xGetMaxScale(p_stMatrix1);
        COL_fn_vComputeBoundingBoxOfSphere(&stSphereMin, &stSphereMax, &stCenter1,
                                           COL_fn_xGetRadiusOfBoundingSphere(p_stSphere1) * xScale1);
        return COL_fn_bDetectCollisionBetweenTwoParallelBoxes(&stBoxMax, &stBoxMin, &stSphereMax, &stSphereMin);
    }
}

/* ======== Arêtes touchées pendant la collision courante (50 au plus) ======== */

#define COL_C_lMaxCollidedEdges 50

/* Arête touchée : ses deux extrémités et l'index fourni par l'appelant */
typedef struct COL_tdstCollidedEdge {
    MTH3D_tdstVector stPoint1;                       /* +0x00 */
    MTH3D_tdstVector stPoint2;                       /* +0x0c */
    ubiS32 iIndex;                                   /* +0x18 */
} COL_tdstCollidedEdge;

extern ubiS32 COL_g_iNbCollidedEdges;
extern COL_tdstCollidedEdge COL_g_a_stCollidedEdges[COL_C_lMaxCollidedEdges];

/* 0x95970 : range l'arête en cours de test (origine et origine + vecteur) ; renvoie son rang (0 si la liste est pleine) */
ubiS32 COL_fn_vAddCollidedEgde(ubiS32 iIndex)
{
    ubiS32 iNb = COL_g_iNbCollidedEdges;
    COL_tdstGVForCollision *p_stGV;
    COL_tdstCollidedEdge *p_stDst;

    if (iNb >= COL_C_lMaxCollidedEdges)
        return 0;
    p_stGV = COL_g_p_stCurrentGVForCollision;
    p_stDst = &COL_g_a_stCollidedEdges[iNb];
    R3_CopyWord(&p_stDst->stPoint1.xX, &p_stGV->p_stEdgeStart->xX);
    R3_CopyWord(&p_stDst->stPoint1.xY, &p_stGV->p_stEdgeStart->xY);
    R3_CopyWord(&p_stDst->stPoint1.xZ, &p_stGV->p_stEdgeStart->xZ);
    {
        MTH3D_tdstVector *p_stP = p_stGV->p_stEdgeStart;
        MTH_tdxReal xX = p_stP->xX + p_stGV->stEdgeVector.xX;
        MTH_tdxReal xY = p_stP->xY + p_stGV->stEdgeVector.xY;
        MTH_tdxReal xZ = p_stP->xZ + p_stGV->stEdgeVector.xZ;

        COL_g_iNbCollidedEdges = iNb + 1;
        p_stDst->stPoint2.xX = xX;
        p_stDst->stPoint2.xY = xY;
        p_stDst->stPoint2.xZ = xZ;
    }
    p_stDst->iIndex = iIndex;
    return iNb;
}

/* 0x95a40 */
void COL_fn_vGetCollidedEgde(ubiS32 iEdge, MTH3D_tdstVector *p_stPoint1, MTH3D_tdstVector *p_stPoint2,
                             ubiS32 *p_iIndex)
{
    COL_tdstCollidedEdge *p_stEdge = &COL_g_a_stCollidedEdges[iEdge];

    R3_CopyWord(&p_stPoint1->xX, &p_stEdge->stPoint1.xX);
    R3_CopyWord(&p_stPoint1->xY, &p_stEdge->stPoint1.xY);
    R3_CopyWord(&p_stPoint1->xZ, &p_stEdge->stPoint1.xZ);
    R3_CopyWord(&p_stPoint2->xX, &p_stEdge->stPoint2.xX);
    R3_CopyWord(&p_stPoint2->xY, &p_stEdge->stPoint2.xY);
    R3_CopyWord(&p_stPoint2->xZ, &p_stEdge->stPoint2.xZ);
    *p_iIndex = p_stEdge->iIndex;
}

/* 0x95ae0 */
ubiS32 COL_fn_iNbCollidedEdges(void)
{
    return COL_g_iNbCollidedEdges;
}

/* 0x95b20 */
void COL_fn_vResetNbCollidedEdges(void)
{
    COL_g_iNbCollidedEdges = 0;
}

/* ======== Collision statique d'un personnage contre le décor ======== */

extern COL_tdstMecObstacle_ *COL_g_p_stObstacleTable;
extern ubiS32 COL_g_lNbObstacles;
extern MTH_tdxReal COL_g_xObstacleInitValue58;
extern MTH_tdxReal COL_g_xObstacleInitValue5c;
extern ubiU8 COL_g_bNoCollisionForCameras;

#define COL_C_ucZdrList 1 /* CS_fn_hGetZdxList : liste des zones de collision avec le décor (supposé) */

/* 0x1aae20 : collision de l'objet p_stObj du personnage (T0 -> T1) contre le sous-arbre hNode du secteur :
 * test des volumes englobants, puis de l'objet physique du nœud, puis des fils */
void COL_fn_vStaticCollisionWithPartOfTreeForSector(HIE_tdstSuperObject *hCharacter, HIE_tdstSuperObject *hNode,
                                                    COL_tdstCollideObject *p_stObj, MAT_tdstTransformation *p_stT1,
                                                    MAT_tdstTransformation *p_stT0)
{
    ubiU32 ulFlags = hNode->ulFlags;
    HIE_tdstSuperObject *hChild;

    if (ulFlags & COL_C_ulSOFlagNotPickable)
        return;
    if (hCharacter->hCollideBoundingVolume != NULL && hNode->hCollideBoundingVolume != NULL &&
        !COL_fn_bDetectCollisionStaticGeomObjWithStaticGeomObj(
            hCharacter->hCollideBoundingVolume, p_stT0, hNode->hCollideBoundingVolume, hNode->hGlobalMatrix,
            (ubiU8)(ulFlags & COL_C_ulSOFlagTranslationOnly),
            (ubiU8)(hCharacter->ulFlags & COL_C_ulSOFlagUnused8),
            (ubiU8)(ulFlags & COL_C_ulSOFlagBoxBoundingVolume))) {
        /* volumes disjoints : on ne descend que si le nœud le demande */
        if ((hNode->ulFlags & COL_C_ulSOFlagExploreChildren) == 0)
            return;
        for (hChild = hNode->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
            COL_fn_vStaticCollisionWithPartOfTreeForSector(hCharacter, hChild, p_stObj, p_stT1, p_stT0);
        return;
    }
    if (hNode->ulTypeOfLinkedObject & COL_C_ulSOTypesWithPhysicalObject) {
        void *hCollSet = PO_fn_hGetCollideSet(IPO_fn_hGetPhysicalObject(hNode->hLinkedObject));

        if (hCollSet != NULL) {
            COL_tdstCollideObject *p_stZdr = PCS_fn_hGetZdrGeoObjOfPhysicalCollSet(hCollSet);
            ubiU8 ucCharacterFlag = (ubiU8)(hCharacter->ulFlags & COL_C_ulSOFlagUnused8);

            COL_fn_vCollideStaticGeomObj1WithStaticGeomObj2(p_stObj, p_stT1, p_stT0, p_stZdr, hNode->hGlobalMatrix,
                                                            hNode, 0,
                                                            (ubiU8)(hNode->ulFlags & COL_C_ulSOFlagTranslationOnly),
                                                            ucCharacterFlag);
        }
    }
    for (hChild = hNode->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
        COL_fn_vStaticCollisionWithPartOfTreeForSector(hCharacter, hChild, p_stObj, p_stT1, p_stT0);
}

/* 0x1ab720 : collision du personnage contre le décor de son secteur ; les obstacles trouvés sont rangés dans
 * a_stObstacles, dont les drapeaux sont ensuite convertis. Renvoie le nombre d'obstacles. */
ubiS32 COL_lHaveITakeSThgIntoTheMug(COL_tdstMecObstacle_ *a_stObstacles, HIE_tdstSuperObject *hCharacter,
                                    MAT_tdstTransformation *p_stT1, MAT_tdstTransformation *p_stT0)
{
    tdstEngineObject *p_stEngine;
    COL_tdstMecObstacle_ *p_stObstacle;
    ubiS32 lNb = 0;
    ubiS16 xObstacle;

    if (COL_g_bNoCollisionForCameras && CAM_fn_bSuperObjectIsACamera(hCharacter)) {
        a_stObstacles->m_ulFlags = 0;
        return 0;
    }
    p_stEngine = hCharacter->hLinkedObject;
    if (p_stEngine->h_CollSet == NULL || CS_fn_hGetZdxList(COL_C_ucZdrList, hCharacter) == NULL)
        return 0;
    COL_g_lNbObstacles = 0;
    COL_g_p_stObstacleTable = a_stObstacles;
    COL_fn_vResetNbCollidedEdges();
    p_stEngine = hCharacter->hLinkedObject;
    COL_fn_vNewStaticCollisionForCharacter(hCharacter, fn_h_SectInfoGetCurrentSector(p_stEngine->h_SectInfo), p_stT1,
                                           p_stT0);
    p_stObstacle = a_stObstacles;
    for (xObstacle = 0; xObstacle < COL_g_lNbObstacles; xObstacle++, p_stObstacle++) {
        ubiU32 ulFlags = p_stObstacle->m_ulFlags;

        /* bit 0 -> 2, sinon 1 ; bit 1 -> 4 en plus */
        p_stObstacle->m_ulFlags = ((ulFlags & 1) == 1) ? 2 : 1;
        if (ulFlags & 2)
            p_stObstacle->m_ulFlags |= 4;
        p_stObstacle->xValue58 = COL_g_xObstacleInitValue58;
        p_stObstacle->xValue5c = COL_g_xObstacleInitValue5c;
        lNb = xObstacle + 1;
    }
    return lNb;
}

/* ---- Sphères englobantes (vague 4) ---- */

#define COL_C_xHalf 0.5f
#define COL_C_xMinSqMove 0.0010000000474974513f /* carré minimal du déplacement pour élargir la sphère */

/* Distance de deux points (z² + (x² + y²)) */
static MTH_tdxReal COL_fn_xDistance(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB)
{
    MTH_tdxReal xDX = p_stA->xX - p_stB->xX;
    MTH_tdxReal xDY = p_stA->xY - p_stB->xY;
    MTH_tdxReal xDZ = p_stA->xZ - p_stB->xZ;

    return (MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY)));
}

/* Centre := c1 + t (c2 - c1) */
static void COL_fn_vInterpolateCenter(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stC1,
                                      MTH3D_tdstVector *p_stC2, MTH_tdxReal xT)
{
    MTH_tdxReal xX = R3_FMA(xT, p_stC2->xX - p_stC1->xX, p_stC1->xX);
    MTH_tdxReal xY = R3_FMA(xT, p_stC2->xY - p_stC1->xY, p_stC1->xY);
    MTH_tdxReal xZ = R3_FMA(xT, p_stC2->xZ - p_stC1->xZ, p_stC1->xZ);

    p_stDst->xX = xX;
    p_stDst->xY = xY;
    p_stDst->xZ = xZ;
}

/* Copie des bits d'un point */
static void COL_fn_vCopyPoint(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc)
{
    R3_CopyWord(&p_stDst->xX, &p_stSrc->xX);
    R3_CopyWord(&p_stDst->xY, &p_stSrc->xY);
    R3_CopyWord(&p_stDst->xZ, &p_stSrc->xZ);
}

/* 0x96290 : plus petite sphère englobant deux sphères (l'une si elle contient l'autre) */
void COL_fn_vComputeBoundingSphereOfTwoSpheres(MTH3D_tdstVector *p_stCenter, MTH_tdxReal *p_xRadius,
                                               MTH3D_tdstVector *p_stCenter1, MTH_tdxReal xRadius1,
                                               MTH3D_tdstVector *p_stCenter2, MTH_tdxReal xRadius2)
{
    MTH_tdxReal xDist = COL_fn_xDistance(p_stCenter1, p_stCenter2);
    MTH_tdxReal xFar1 = xDist + xRadius1;
    MTH_tdxReal xT, xRadius;

    if (!(xFar1 > xRadius2)) {
        COL_fn_vCopyPoint(p_stCenter, p_stCenter2);
        *p_xRadius = xRadius2;
    } else if (xDist + xRadius2 < xRadius1) {
        COL_fn_vCopyPoint(p_stCenter, p_stCenter1);
        *p_xRadius = xRadius1;
    } else {
        xT = (1.0f - (xRadius1 - xRadius2) / xDist) * COL_C_xHalf;
        xRadius = (xRadius2 + xFar1) * COL_C_xHalf;
        COL_fn_vInterpolateCenter(p_stCenter, p_stCenter1, p_stCenter2, xT);
        *p_xRadius = xRadius;
    }
}

/* 0x96460 : plus petite sphère englobant une sphère et un point */
void COL_fn_vComputeBoundingSphereOfOneSphereAndOnePoint(MTH3D_tdstVector *p_stCenter, MTH_tdxReal *p_xRadius,
                                                         MTH3D_tdstVector *p_stCenter1, MTH_tdxReal xRadius1,
                                                         MTH3D_tdstVector *p_stPoint)
{
    MTH_tdxReal xDist = COL_fn_xDistance(p_stCenter1, p_stPoint);
    MTH_tdxReal xT, xRadius;

    if (!(xDist > xRadius1)) {
        COL_fn_vCopyPoint(p_stCenter, p_stCenter1);
        *p_xRadius = xRadius1;
        return;
    }
    xT = (1.0f - xRadius1 / xDist) * COL_C_xHalf;
    xRadius = (xDist + xRadius1) * COL_C_xHalf;
    COL_fn_vInterpolateCenter(p_stCenter, p_stCenter1, p_stPoint, xT);
    *p_xRadius = xRadius;
}

/* 0x99d40 : sphère 1 élargie pour couvrir tout son déplacement (centre au milieu, rayon + moitié du
 * déplacement) ; centre et rayon d'origine gardés dans stSwapCenter et xSwapRadius. Déplacement trop court :
 * rien (bSwapped = 0). */
void COL_fn_vEnlargeSphereIfNecessary(COL_tdstGVForCollision *p_stGV)
{
    MTH3D_tdstVector *p_stMove = &p_stGV->stMove;
    MTH_tdxReal xSqMove, xMove;

    p_stGV->xSwapRadius = p_stGV->xRadius;
    COL_fn_vCopyPoint(&p_stGV->stSwapCenter, &p_stGV->stT0Center);
    xSqMove = p_stMove->xZ * p_stMove->xZ + (p_stMove->xX * p_stMove->xX + p_stMove->xY * p_stMove->xY);
    if (xSqMove < COL_C_xMinSqMove) {
        p_stGV->bSwapped = 0;
        return;
    }
    xMove = (MTH_tdxReal)sqrt((double)xSqMove);
    p_stGV->stT0Center.xX = p_stGV->stT0Center.xX + COL_C_xHalf * p_stMove->xX;
    p_stGV->stT0Center.xY = p_stGV->stT0Center.xY + COL_C_xHalf * p_stMove->xY;
    p_stGV->stT0Center.xZ = p_stGV->stT0Center.xZ + COL_C_xHalf * p_stMove->xZ;
    p_stGV->xRadius = R3_FMA(2.0f, p_stGV->xRadius, xMove) * COL_C_xHalf;
    p_stGV->bSwapped = 1;
}

/* 0x96660 0x967d0 0x191f60 0x1ba4b0 : centre du volume englobant sphérique (premier champ) */
MTH3D_tdstVector *COL_fn_pGetCenterPointOfBoundingSphere(COL_tdstBoundingSphere *p_stSphere)
{
    return &p_stSphere->stCenter;
}

/* ======== Vague 5 : collision sphère contre sphère ======== */

#define COL_C_xZero 0.0f
#define COL_C_xOne 1.0f
#define COL_C_xRateInside -1.0f                 /* instant de choc « déjà en contact au départ » */
#define COL_C_xSphereContactMargin 0.0010000000474974513f
#define COL_C_xObstacleTypeSphere 3             /* type d'obstacle transmis au rapport (supposé) */

/* x vaut-il ±0 ? (test sur les bits) */
static inline ACP_tdxBool COL_M_bIsZero(MTH_tdxReal x)
{
    return (R3_FloatBits(x) & 0x7FFFFFFFu) == 0;
}

/* 0x989c0 : collision de la sphère courante de l'objet 1 (mobile, repère de l'objet 2) avec la sphère courante
 * de l'objet 2. Si la sphère 1 est déjà en contact à la fin du mouvement, l'obstacle est signalé avec
 * l'instant -1 (contact sur la sphère 2, normale vers le centre de départ) ; sinon le segment parcouru est
 * intersecté avec la sphère agrandie. Rien si le départ n'est pas déjà proche (sphère agrandie). */
void COL_fn_vCollideStaticSphereWithStaticSphere(COL_tdstGVForCollision *p_stGV)
{
    MTH3D_tdstVector stBack, stDir, stUnit, stContact, stTranslation, stStart, stHit, stHitNormal, stNormal, stZero;
    MTH3D_tdstVector *p_stCenter2;
    MTH_tdxReal xSum, xInv, xGrown, xRate, xK, xSwap;

    p_stCenter2 = &p_stGV->p_stObj2->d_stListOfPoints[p_stGV->p_stSphere2->xCenterPoint];
    p_stGV->p_stCenterPoint2 = p_stCenter2;
    if (!INT_fn_bGetInclusionPointInSphere(&p_stGV->stT0Center, p_stCenter2,
                                           p_stGV->xRadius + p_stGV->p_stSphere2->xRadius))
        return;
    stBack.xX = R3_BitsFloat(R3_FloatBits(p_stGV->stMove.xX) ^ 0x80000000u);
    stBack.xY = R3_BitsFloat(R3_FloatBits(p_stGV->stMove.xY) ^ 0x80000000u);
    stBack.xZ = R3_BitsFloat(R3_FloatBits(p_stGV->stMove.xZ) ^ 0x80000000u);
    if (p_stGV->bSwapped) {
        /* rayon et centre de départ échangés avec leurs copies */
        xSwap = p_stGV->xRadius;
        p_stGV->xRadius = p_stGV->xSwapRadius;
        p_stGV->xSwapRadius = xSwap;
        stDir = p_stGV->stT0Center;
        R3_CopyWord(&p_stGV->stT0Center.xX, &p_stGV->stSwapCenter.xX);
        R3_CopyWord(&p_stGV->stT0Center.xY, &p_stGV->stSwapCenter.xY);
        R3_CopyWord(&p_stGV->stT0Center.xZ, &p_stGV->stSwapCenter.xZ);
        R3_CopyWord(&p_stGV->stSwapCenter.xX, &stDir.xX);
        R3_CopyWord(&p_stGV->stSwapCenter.xY, &stDir.xY);
        R3_CopyWord(&p_stGV->stSwapCenter.xZ, &stDir.xZ);
        p_stGV->bSwapped = 0;
    }
    xSum = p_stGV->xRadius + p_stGV->p_stSphere2->xRadius;
    if (INT_fn_bGetInclusionPointInSphere(&p_stGV->stT1Center, p_stGV->p_stCenterPoint2, xSum)) {
        p_stCenter2 = p_stGV->p_stCenterPoint2;
        stDir.xX = p_stGV->stT0Center.xX - p_stCenter2->xX;
        stDir.xY = p_stGV->stT0Center.xY - p_stCenter2->xY;
        stDir.xZ = p_stGV->stT0Center.xZ - p_stCenter2->xZ;
        if (COL_M_bIsZero(stDir.xX) && COL_M_bIsZero(stDir.xY) && COL_M_bIsZero(stDir.xZ))
            return;
        MAT_fn_vApplyOnVector(&stDir, p_stGV->p_stMatrix2, &stDir);
        xInv = COL_C_xOne / (MTH_tdxReal)sqrt((double)(stDir.xZ * stDir.xZ + (stDir.xX * stDir.xX + stDir.xY * stDir.xY)));
        stUnit.xX = xInv * stDir.xX;
        stUnit.xY = xInv * stDir.xY;
        stUnit.xZ = xInv * stDir.xZ;
        MAT_fn_vApplyOnVertex(&stContact, p_stGV->p_stMatrix2, p_stGV->p_stCenterPoint2);
        xGrown = COL_C_xSphereContactMargin + xSum;
        stContact.xX = R3_FMA(p_stGV->p_stSphere2->xRadius, stUnit.xX, stContact.xX);
        stContact.xY = R3_FMA(p_stGV->p_stSphere2->xRadius, stUnit.xY, stContact.xY);
        stContact.xZ = R3_FMA(p_stGV->p_stSphere2->xRadius, stUnit.xZ, stContact.xZ);
        stTranslation.xX = xGrown * stUnit.xX - stDir.xX;
        stTranslation.xY = xGrown * stUnit.xY - stDir.xY;
        stTranslation.xZ = xGrown * stUnit.xZ - stDir.xZ;
        MAT_fn_vApplyOnVector(&stBack, p_stGV->p_stMatrix2, &stBack);
        MAT_fn_vApplyOnVertex(&stStart, p_stGV->p_stMatrix2, &p_stGV->stT0Center);
        COL_fn_vAddInStaticCollisionTable(COL_C_xRateInside, &stTranslation, &stContact, &stUnit, p_stGV->hMaterial1,
                                          p_stGV->hMaterial2, COL_C_xObstacleTypeSphere, COL_C_xObstacleTypeSphere,
                                          p_stGV->p_vParameter, p_stGV->xParameter, &stBack,
                                          p_stGV->p_stSphere1->xRadius, &stStart);
        return;
    }
    MAT_fn_vApplyOnVertex(&stStart, p_stGV->p_stMatrix2, &p_stGV->stT0Center);
    if (!INT_fn_bIntersectSegmentWithSphere(&p_stGV->stT1Center, &stBack, p_stGV->p_stCenterPoint2, xSum, &xRate, &stHit,
                                            &stHitNormal))
        return;
    /* point de contact ramené sur la sphère 2 */
    xK = p_stGV->xRadius / xSum;
    p_stCenter2 = p_stGV->p_stCenterPoint2;
    stHit.xX = R3_FMA(xK, p_stCenter2->xX - stHit.xX, stHit.xX);
    stHit.xY = R3_FMA(xK, p_stCenter2->xY - stHit.xY, stHit.xY);
    stHit.xZ = R3_FMA(xK, p_stCenter2->xZ - stHit.xZ, stHit.xZ);
    MAT_fn_vApplyOnVertex(&stContact, p_stGV->p_stMatrix2, &stHit);
    MAT_fn_vRotateVector(&stNormal, p_stGV->p_stMatrix2, &stHitNormal);
    stZero.xX = stZero.xY = stZero.xZ = COL_C_xZero;
    MAT_fn_vApplyOnVector(&stBack, p_stGV->p_stMatrix2, &stBack);
    COL_fn_vAddInStaticCollisionTable(xRate, &stZero, &stContact, &stNormal, p_stGV->hMaterial1, p_stGV->hMaterial2,
                                      COL_C_xObstacleTypeSphere, COL_C_xObstacleTypeSphere, p_stGV->p_vParameter,
                                      p_stGV->xParameter, &stBack, p_stGV->p_stSphere1->xRadius, &stStart);
}

/* ======== Vague 5 : collision statique d'un personnage ======== */

#define HIE_C_ulFlagBoxBoundingVolume 0x00000010u   /* volume englobant de collision : boîte (sinon sphère) */

/* Vues des secteurs (src/sect/sect.h) : liste des personnages (+0x00) et des secteurs en interaction de
 * collision (+0x30, ancre de liste : premier, dernier, nombre) */
typedef struct COL_tdstCharacterNode_ {
    HIE_tdstSuperObject *hCharacter;                 /* +0x00 */
    struct COL_tdstCharacterNode_ *p_stNext;         /* +0x04 */
} COL_tdstCharacterNode_;
typedef struct COL_tdstSectorNode_ {
    HIE_tdstSuperObject *hSector;                    /* +0x00 */
    struct COL_tdstSectorNode_ *p_stNext;            /* +0x04 */
} COL_tdstSectorNode_;
typedef struct COL_tdstSectorView_ {
    COL_tdstCharacterNode_ *p_stFirstCharacter;      /* +0x00 */
    ubiU8 aUnknown04[0x30 - 0x04];
    COL_tdstSectorNode_ *p_stFirstCollisionSector;   /* +0x30 */
    COL_tdstSectorNode_ *p_stLastCollisionSector;    /* +0x34 */
    ubiS32 lNbCollisionSectors;                      /* +0x38 */
} COL_tdstSectorView_;
R3_CHECK_OFFSET(COL_tdstSectorView_, lNbCollisionSectors, 0x38);

#define COL_M_p_stSector(hSO) ((COL_tdstSectorView_ *)(hSO)->hLinkedObject)

/* Teste hCharacter contre les autres personnages du secteur hSector */
static void COL_fn_vCollideWithCharactersOfSectorV5(HIE_tdstSuperObject *hCharacter, COL_tdstCollideObject *p_stObj,
                                                   HIE_tdstSuperObject *hSector, MAT_tdstTransformation *p_stT1,
                                                   MAT_tdstTransformation *p_stT0)
{
    COL_tdstCharacterNode_ *p_stNode;

    for (p_stNode = COL_M_p_stSector(hSector)->p_stFirstCharacter; p_stNode != NULL; p_stNode = p_stNode->p_stNext) {
        if (hCharacter != p_stNode->hCharacter)
            fn_vNewTestStaticCollideFor2Characters(hCharacter, p_stObj, p_stNode->hCharacter, p_stT1, p_stT0);
    }
}

/* 0x1ab030 : collision statique d'un personnage entre ses matrices p_stT1 et p_stT0 : le volume englobant de
 * collision est provisoirement agrandi du déplacement (boîte étendue dans son sens, ou rayon de la sphère
 * augmenté de sa longueur), puis collisions avec les personnages du secteur et des secteurs voisins (sauf
 * si toutes les catégories sont exclues), puis avec la carte (secteurs non virtuels) */
void COL_fn_vNewStaticCollisionForCharacter(HIE_tdstSuperObject *hCharacter, HIE_tdstSuperObject *hSector,
                                            MAT_tdstTransformation *p_stT1, MAT_tdstTransformation *p_stT0)
{
    COL_tdstCollideObject *p_stObj;
    COL_tdstParallelBox *p_stBox, stSavedBox;
    COL_tdstBoundingSphere *p_stSphere;
    COL_tdstSectorNode_ *p_stSectorNode;
    void *p_stCollSet;
    MTH_tdxReal xMoveX, xMoveY, xMoveZ, xSavedRadius = COL_C_xOne;
    ubiS32 lNb;

    p_stObj = fn_hMakeOneObjectFromManyZdx(1, hCharacter);
    xMoveX = p_stT0->stTransformMatrix.stCol_3.xX - p_stT1->stTransformMatrix.stCol_3.xX;
    xMoveY = p_stT0->stTransformMatrix.stCol_3.xY - p_stT1->stTransformMatrix.stCol_3.xY;
    xMoveZ = p_stT0->stTransformMatrix.stCol_3.xZ - p_stT1->stTransformMatrix.stCol_3.xZ;
    p_stCollSet = M_hEngineObject(hCharacter)->h_CollSet;
    if (hCharacter->ulFlags & HIE_C_ulFlagBoxBoundingVolume) {
        p_stBox = (COL_tdstParallelBox *)hCharacter->hCollideBoundingVolume;
        R3_MemMove(&stSavedBox, p_stBox, sizeof(COL_tdstParallelBox));
        if (xMoveX > COL_C_xZero)
            p_stBox->stMaxPoint.xX = p_stBox->stMaxPoint.xX + xMoveX;
        else
            p_stBox->stMinPoint.xX = p_stBox->stMinPoint.xX + xMoveX;
        if (xMoveY > COL_C_xZero)
            p_stBox->stMaxPoint.xY = p_stBox->stMaxPoint.xY + xMoveY;
        else
            p_stBox->stMinPoint.xY = p_stBox->stMinPoint.xY + xMoveY;
        if (xMoveZ > COL_C_xZero)
            p_stBox->stMaxPoint.xZ = p_stBox->stMaxPoint.xZ + xMoveZ;
        else
            p_stBox->stMinPoint.xZ = p_stBox->stMinPoint.xZ + xMoveZ;
    } else {
        p_stSphere = (COL_tdstBoundingSphere *)hCharacter->hCollideBoundingVolume;
        xSavedRadius = p_stSphere->xRadius;
        p_stSphere->xRadius = p_stSphere->xRadius
                              + (MTH_tdxReal)sqrt((double)(xMoveZ * xMoveZ + (xMoveX * xMoveX + xMoveY * xMoveY)));
    }
    if (!fn_bCollSetGetCharacterNoCollisionWithProjectile(p_stCollSet)
        || !fn_bCollSetGetCharacterNoCollisionWithSecondaryCharacter(p_stCollSet)
        || !fn_bCollSetGetCharacterNoCollisionWithMainCharacter(p_stCollSet)) {
        COL_fn_vCollideWithCharactersOfSectorV5(hCharacter, p_stObj, hSector, p_stT1, p_stT0);
        if (!fn_bCollSetGetCharacterNoCollisionWithOtherSectors(p_stCollSet)) {
            lNb = COL_M_p_stSector(hSector)->lNbCollisionSectors;
            for (p_stSectorNode = COL_M_p_stSector(hSector)->p_stFirstCollisionSector; lNb > 0;
                 p_stSectorNode = p_stSectorNode->p_stNext, lNb--)
                COL_fn_vCollideWithCharactersOfSectorV5(hCharacter, p_stObj, p_stSectorNode->hSector, p_stT1, p_stT0);
        }
    }
    if (!fn_bCollSetGetCharacterNoCollisionWithMap(p_stCollSet) && !SECT_fn_bIsThisSectorVirtual(hSector)) {
        COL_fn_vStaticCollisionWithPartOfTreeForSector(hCharacter, hSector, p_stObj, p_stT1, p_stT0);
        if (!fn_bCollSetGetCharacterNoCollisionWithOtherSectors(p_stCollSet)) {
            lNb = COL_M_p_stSector(hSector)->lNbCollisionSectors;
            for (p_stSectorNode = COL_M_p_stSector(hSector)->p_stFirstCollisionSector; lNb > 0;
                 p_stSectorNode = p_stSectorNode->p_stNext, lNb--) {
                if (!SECT_fn_bIsThisSectorVirtual(p_stSectorNode->hSector))
                    COL_fn_vStaticCollisionWithPartOfTreeForSector(hCharacter, p_stSectorNode->hSector, p_stObj, p_stT1,
                                                                   p_stT0);
            }
        }
    }
    if (hCharacter->ulFlags & HIE_C_ulFlagBoxBoundingVolume)
        R3_MemMove(hCharacter->hCollideBoundingVolume, &stSavedBox, sizeof(COL_tdstParallelBox));
    else
        ((COL_tdstBoundingSphere *)hCharacter->hCollideBoundingVolume)->xRadius = xSavedRadius;
}
