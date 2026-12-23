/*
 * col.c — module COL : boîtes englobantes et accès aux objets de collision (feuilles).
 * Les index d'élément, de face, de point sont des ubiS16 (étendus avec leur signe, comme dans l'original).
 * Les fonctions « x » de ce module renvoient un ubiS16 dans r3 (nombres et index), pas un flottant.
 * Vague 2 : création des objets, octree, collision statique sphères / objet, arêtes touchées, collision d'un
 * personnage avec le décor. Tout est dans ce seul fichier : le banc ne sait pas relier un appel entre deux
 * fichiers recompilés du même module (il génère alors un raccord en double).
 * Globales : src/col/globals.tsv.
 *
 * EN: col.c — COL module: bounding boxes and access to collision objects (leaves).
 * Element, face and point indices are ubiS16 (sign-extended, as in the original).
 * The "x" functions of this module return a ubiS16 in r3 (counts and indices), not a float.
 * Wave 2: object creation, octree, static collision spheres / object, touched edges, collision of a
 * character with the scenery. Everything is in this single file: the test bench cannot link a call between
 * two rewritten files of the same module (it then generates a duplicate glue stub).
 * Globals: src/col/globals.tsv.
 */
#include "col.h"
#include "../platform/r3_port.h"
#include "../gmt/gmt.h"

/* Fonctions et globales d'autres modules (déclarées ici et non dans l'en-tête partagé)
 * EN: Functions and globals of other modules (declared here and not in the shared header) */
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

/* 0x940a0 : chevauchement strict des deux boîtes sur les trois axes (un NaN donne « pas de collision »)
 * EN: strict overlap of the two boxes on all three axes (a NaN gives "no collision") */
ACP_tdxBool COL_fn_bDetectCollisionBetweenTwoParallelBoxes(MTH3D_tdstVector *p_stMin1, MTH3D_tdstVector *p_stMax1,
                                                           MTH3D_tdstVector *p_stMin2, MTH3D_tdstVector *p_stMax2)
{
    if (p_stMin2->xX > p_stMax1->xX && p_stMax2->xX < p_stMin1->xX && p_stMin2->xY > p_stMax1->xY &&
        p_stMax2->xY < p_stMin1->xY && p_stMin2->xZ > p_stMax1->xZ && p_stMax2->xZ < p_stMin1->xZ)
        return 1;
    return 0;
}

/* 0x96770 : coin maximal de la boîte parallèle | EN: maximum corner of the parallel box */
MTH3D_tdstVector *COL_fn_pGetMaxPointOfParallelBox(COL_tdstParallelBox *p_stBox)
{
    return &p_stBox->stMaxPoint;
}

/* 0x941b0 : boîte englobant la sphère et la boîte [BoxMin, BoxMax]. Les min/max sont des fsel sur la
 * différence : (d >= 0) ? borne : valeur (un NaN donne la valeur, -0 compte comme positif).
 * EN: box bounding the sphere and the box [BoxMin, BoxMax]. The min/max are fsel on the
 * difference: (d >= 0) ? bound : value (a NaN gives the value, -0 counts as positive). */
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

/* 0x942f0 : boîte englobante d'une sphère | EN: bounding box of a sphere */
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
 * (entiers) ; le rayon est lu après la copie.
 * EN: center and radius of the first sphere of the first element. The center is copied word for word
 * (integers); the radius is read after the copy. */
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

/* 0x943c0 : les huit sommets de la boîte [Min, Max] (bit 2 : X, bit 1 : Y, bit 0 : Z pris dans Max)
 * EN: the eight vertices of the box [Min, Max] (bit 2: X, bit 1: Y, bit 0: Z taken from Max) */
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

/* 0x974e0 : agrandit la boîte [min, max] pour contenir le point (une seule borne modifiée par axe)
 * EN: enlarges the box [min, max] to contain the point (only one bound modified per axis) */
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

/* 0x945f0 : matériau de jeu d'une boîte alignée | EN: game material of an aligned box */
GMT_tdstGameMaterial *COL_hGetGameMaterialOfIndexedAlignedBox(COL_tdstCollideObject *p_stObj, ubiS16 xElem,
                                                              ubiS16 xBox)
{
    return COL_M_AlignedBoxes(p_stObj, xElem)->d_stListOfAlignedBoxes[xBox].hMaterial;
}

/* 0x94930 : matériau de jeu d'une sphère | EN: game material of a sphere */
GMT_tdstGameMaterial *COL_hGetGameMaterialOfIndexedSphere(COL_tdstCollideObject *p_stObj, ubiS16 xElem,
                                                          ubiS16 xSphere)
{
    return COL_M_Spheres(p_stObj, xElem)->d_stListOfSpheres[xSphere].hMaterial;
}

/* 0x94580 0x948c0 : nombre de boîtes alignées (même code pour le nombre de sphères : même disposition)
 * EN: number of aligned boxes (same code for the number of spheres: same layout) */
ubiS32 COL_lGetAlignedBoxNbBoxes(COL_tdstCollideObject *p_stObj, ubiS16 xElem)
{
    return COL_M_AlignedBoxes(p_stObj, xElem)->xNbAlignedBoxes;
}

/* 0x94ae0 : matériau de jeu d'un élément en triangles indexés | EN: game material of an indexed-triangles element */
void COL_vGetGameMaterialOfIndexedTriangles(COL_tdstCollideObject *p_stObj, ubiS16 xElem,
                                            GMT_tdstGameMaterial **p_hMaterial)
{
    *p_hMaterial = COL_M_Triangles(p_stObj, xElem)->hMaterial;
}

/* 0x94670 : index des points min et max d'une boîte alignée ; la liste des boîtes est relue entre les deux écritures
 * EN: indices of the min and max points of an aligned box; the box list is reread between the two writes */
void COL_vGetMinMaxPointOfIndexedAlignedBox(COL_tdstCollideObject *p_stObj, ubiS16 xElem, ubiS16 xBox,
                                            ubiS16 *p_xMin, ubiS16 *p_xMax)
{
    *p_xMin = COL_M_AlignedBoxes(p_stObj, xElem)->d_stListOfAlignedBoxes[xBox].xMinPoint;
    *p_xMax = COL_M_AlignedBoxes(p_stObj, xElem)->d_stListOfAlignedBoxes[xBox].xMaxPoint;
}

/* 0x96830 : normale d'une face ; (0, 0, 0) si l'élément n'est pas en triangles indexés. La normale est
 * copiée mot à mot (entiers), la liste des normales relue entre chaque copie.
 * EN: normal of a face; (0, 0, 0) if the element is not indexed triangles. The normal is copied word for
 * word (integers), the normal list reread between each copy. */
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

/* 0x96c70 : lit un point de l'objet | EN: reads a point of the object */
void COL_vGetPointOfObject(COL_tdstCollideObject *p_stObj, MTH3D_tdstVector *p_stPoint, ubiS16 xIndex)
{
    MTH3D_tdstVector *p_stSrc = &p_stObj->d_stListOfPoints[xIndex];

    p_stPoint->xX = p_stSrc->xX;
    p_stPoint->xY = p_stSrc->xY;
    p_stPoint->xZ = p_stSrc->xZ;
}

/* 0x96d00 : écrit un point de l'objet | EN: writes a point of the object */
void COL_vSetPointOfObject(COL_tdstCollideObject *p_stObj, MTH3D_tdstVector *p_stPoint, ubiS16 xIndex)
{
    MTH3D_tdstVector *p_stDst = &p_stObj->d_stListOfPoints[xIndex];

    p_stDst->xX = p_stPoint->xX;
    p_stDst->xY = p_stPoint->xY;
    p_stDst->xZ = p_stPoint->xZ;
}

/* 0x94840 : rayon d'une sphère | EN: radius of a sphere */
void COL_vSetRadiusOfIndexedSphere(COL_tdstCollideObject *p_stObj, ubiS16 xElem, ubiS16 xSphere,
                                   MTH_tdxReal xRadius)
{
    COL_M_Spheres(p_stObj, xElem)->d_stListOfSpheres[xSphere].xRadius = xRadius;
}

/* 0x969e0 : nombre d'éléments | EN: number of elements */
ubiS16 COL_xGetCollideObjectNumberOfElementsMax(COL_tdstCollideObject *p_stObj)
{
    return p_stObj->xNbElements;
}

/* 0x96a40 : nombre de points | EN: number of points */
ubiS16 COL_xGetCollideObjectNumberOfPoints(COL_tdstCollideObject *p_stObj)
{
    return p_stObj->xNbPoints;
}

/* 0x96d90 : type d'un élément | EN: type of an element */
ubiS16 COL_xGetElementType(COL_tdstCollideObject *p_stObj, ubiS16 xElem)
{
    return p_stObj->d_xListOfElementsTypes[xElem];
}

/* 0x96910 : index de la boîte parallèle de l'élément ; -1 pour les types sans boîte
 * EN: index of the element's parallel box; -1 for types without a box */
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

/* ======== Création d'un objet de collision, de ses éléments et de ses boîtes parallèles, sphère englobante ========
 * EN: ======== Creation of a collision object, its elements and parallel boxes, bounding sphere ======== */

#define COL_C_ucMallocMode 0 /* mode d'allocation passé à HMU_fn_p_vMalloc (supposé : bloc courant)
                              * EN: allocation mode passed to HMU_fn_p_vMalloc (assumed: current block) */

/* Premier élément libre (type 0) ; xNbElements s'il n'y en a pas
 * EN: First free element (type 0); xNbElements if there is none */
static ubiS16 COL_fn_xFindFreeElement(COL_tdstCollideObject *p_stObj)
{
    ubiS16 xNbElements = p_stObj->xNbElements;
    ubiS16 xElem;

    for (xElem = 0; xElem < xNbElements; xElem++)
        if (p_stObj->d_xListOfElementsTypes[xElem] == 0)
            break;
    return xElem;
}

/* 0x94710 : ajoute un élément « boîtes alignées » de xNbBoxes boîtes dans le premier élément libre
 * EN: adds an "aligned boxes" element of xNbBoxes boxes in the first free element */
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

/* 0x949b0 : ajoute un élément « sphères » de xNbSpheres sphères dans le premier élément libre
 * EN: adds a "spheres" element of xNbSpheres spheres in the first free element */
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

/* 0x96aa0 : alloue un objet de collision vide (tous les éléments libres, sans boîte ni octree)
 * EN: allocates an empty collision object (all elements free, without box or octree) */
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
 * étant initialisée « vide » (min = +infini, max = -infini)
 * EN: sets the number of parallel boxes; allocates the list if it does not exist yet, each box being
 * initialized "empty" (min = +infinity, max = -infinity) */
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

/* Boîte parallèle d'un élément (-1 pour un type inconnu) | EN: Parallel box of an element (-1 for an unknown type) */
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
 * de points avant chaque mot, d'où le pointeur sur l'index)
 * EN: Min and max receive the point of index *p_xIndex (word-for-word copy; the original rereads the index
 * and the point list before each word, hence the pointer to the index) */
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
 * initialisée sur le premier point du premier élément non vide rencontré.
 * EN: parallel box xBox = box bounding the points of all elements attached to it (face vertices, sphere
 * centers — without their radius —, corners of aligned boxes). The box is initialized on the first point
 * of the first non-empty element encountered. */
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
 * sphères de ses éléments « sphères »
 * EN: enlarges the sphere (center, radius) to contain all the object's points, then all the spheres of its
 * "spheres" elements */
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
 * sphère englobante en partant du premier point avec un rayon nul
 * EN: end of modification: computes the parallel boxes (creating the list if needed), then the bounding
 * sphere starting from the first point with a zero radius */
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

/* ======== Octree : sélection des feuilles touchées par une boîte ou un segment ========
 * EN: ======== Octree: selection of the leaves touched by a box or a segment ======== */

extern ubiS16 COL_g_xOctreeDepth;          /* profondeur courante de l'exploration
                                            * EN: current depth of the exploration */
extern ubiS16 COL_g_xOctreeSelectedDepth;  /* profondeur du dernier nœud retenu (supposé)
                                            * EN: depth of the last node kept (assumed) */

/* 0x9f6e0 : retient (au plus 100) les feuilles non vides dont la boîte coupe [Min, Max]
 * EN: keeps (at most 100) the non-empty leaves whose box intersects [Min, Max] */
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
 * croissante le long du segment (tri par insertion ; au-delà de 100 la plus lointaine est perdue)
 * EN: keeps (at most 100) the non-empty leaves cut by the segment, sorted by increasing distance
 * along the segment (insertion sort; beyond 100 the farthest is lost) */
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
            /* décale vers la fin les nœuds plus lointains | EN: shifts the farther nodes toward the end */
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

/* ======== Collision statique d'un objet géométrique (ses sphères) contre un autre objet ========
 * EN: ======== Static collision of a geometric object (its spheres) against another object ======== */

extern COL_tdstGVForCollision COL_g_stGVForCollision;
extern COL_tdstGVForCollision *COL_g_p_stCurrentGVForCollision;
extern MTH3D_tdstVector *COL_g_p_stCurrentFaceNormal;
extern ubiS32 *COL_g_d_lOctreeFaceStamp;
extern ubiS32 COL_g_lOctreeFaceStamp;
extern MTH_tdxReal COL_g_xCurrentEdgeCoefficient;

#define COL_C_lNoSphereMask (-1) /* lSpheresMask : toutes les sphères | EN: lSpheresMask: all spheres */
#define COL_C_ulInitialFlags 0x01FFFFFFu

/* Bit n d'un masque, comme slw (0 au-delà de 31) | EN: Bit n of a mask, like slw (0 beyond 31) */
static ubiU32 COL_fn_ulBit(ubiS32 lBit)
{
    return (lBit & 63) >= 32 ? 0 : 1u << (lBit & 31);
}

/* 0x94e00 : matrices de l'objet 1 dans le repère de l'objet 2 ; ne garde les tests géométriques que si
 * l'objet 1 a un élément qui sait entrer en collision ; échelle de l'objet 2
 * EN: matrices of object 1 in the frame of object 2; only keeps the geometric tests if object 1 has an element
 * that can collide; scale of object 2 */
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

/* Centre (repère de l'objet 2) de la sphère xSphere de l'élément « sphères » courant de l'objet 1
 * EN: Center (object 2 frame) of sphere xSphere of the current "spheres" element of object 1 */
static void COL_fn_vGetSphere1CenterIn2(COL_tdstGVForCollision *p_stGV, MTH3D_tdstVector *p_stCenter,
                                        ubiS32 lSphere)
{
    COL_tdstIndexedSphere *p_stSphere = &p_stGV->p_stSpheres1->d_stListOfSpheres[lSphere];

    MAT_fn_vApplyOnVertex(p_stCenter, &p_stGV->stT0Matrix1In2,
                          &p_stGV->p_stObj1->d_stListOfPoints[p_stSphere->xCenterPoint]);
}

/* 0x97f20 : boîte englobant toutes les sphères (début du mouvement) de l'élément courant de l'objet 1 ;
 * pour chaque boîte parallèle de l'objet 2 qu'elle touche, masque des sphères qui la touchent. Vrai si une
 * sphère au moins touche une boîte (on s'arrête à la première si bStopAtFirst).
 * EN: box bounding all spheres (start of the movement) of the current element of object 1; for each parallel
 * box of object 2 it touches, mask of the spheres that touch it. True if at least one sphere touches a box
 * (stops at the first if bStopAtFirst). */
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
 * l'objet 2, et déplacement
 * EN: Current sphere of object 1 (xSphere): centers at the start and end of the movement in the frame of
 * object 2, and displacement */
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

/* Déplacement de la sphère courante | EN: Displacement of the current sphere */
static void COL_fn_vComputeMove(COL_tdstGVForCollision *p_stGV)
{
    MTH_tdxReal xX = p_stGV->stT1Center.xX - p_stGV->stT0Center.xX;
    MTH_tdxReal xY = p_stGV->stT1Center.xY - p_stGV->stT0Center.xY;
    MTH_tdxReal xZ = p_stGV->stT1Center.xZ - p_stGV->stT0Center.xZ;

    p_stGV->stMove.xX = xX;
    p_stGV->stMove.xY = xY;
    p_stGV->stMove.xZ = xZ;
}

/* Rayon de la sphère courante, ramené à l'échelle de l'objet 2
 * EN: Radius of the current sphere, brought to the scale of object 2 */
static void COL_fn_vSetCurrentRadius(COL_tdstGVForCollision *p_stGV)
{
    p_stGV->xRadius = p_stGV->p_stSphere1->xRadius / p_stGV->xScale2;
}

/* Arête courante [A, B] (C : sommet opposé), matériaux si bSetMaterials, coefficient de l'arête et normale de
 * la face, puis test de la sphère contre l'arête lEdge de la face
 * EN: Current edge [A, B] (C: opposite vertex), materials if bSetMaterials, edge coefficient and face normal,
 * then test of the sphere against edge lEdge of the face */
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
 * l'objet 2 (la face, puis ses trois arêtes)
 * EN: each kept sphere of object 1 against each face of the current "triangles" element of
 * object 2 (the face, then its three edges) */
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
                /* l'original relit la face et les listes avant chaque sommet
                 * EN: the original rereads the face and the lists before each vertex */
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

/* 0x98820 : chaque sphère de l'objet 1 contre chaque sphère de l'élément courant de l'objet 2
 * EN: each sphere of object 1 against each sphere of the current element of object 2 */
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
 * centres ne subissent que la translation relative des matrices (pas de rotation).
 * EN: each sphere of object 1 against each aligned box of the current element of object 2. The centers only
 * undergo the relative translation of the matrices (no rotation). */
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
 * du premier effacé
 * EN: Compressed index of the face list of an octree leaf: one byte (< 128) or two bytes, high bit of the
 * first cleared */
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

/* Case du tableau des passages pour la face xFace de l'élément courant de l'objet 2
 * EN: Slot of the pass table for face xFace of the current element of object 2 */
static ubiS32 *COL_fn_p_lFaceStamp(COL_tdstGVForCollision *p_stGV, ubiS16 xFace)
{
    return &COL_g_d_lOctreeFaceStamp[xFace + p_stGV->p_stOctree2->d_xElementBasesTable[p_stGV->xElement2]];
}

/* 0x983c0 : chaque sphère de l'objet 1 contre les faces des feuilles d'octree de l'objet 2 que touche la boîte
 * de la sphère ; une face déjà vue pendant le passage de la même sphère n'est pas retestée
 * EN: each sphere of object 1 against the faces of the octree leaves of object 2 touched by the sphere's box;
 * a face already seen during the pass of the same sphere is not retested */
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
            ubiS16 xNbFaces = COL_M_xOctreeNbFaces(p_ucData); /* nombre de faces, puis les index
                                                               * EN: number of faces, then the indices */
            ubiU8 ucFace;

            p_ucData += 2;
            for (ucFace = 0; ucFace < xNbFaces; ucFace++) {
                ubiS16 xElement, xFace;

                p_ucData = COL_fn_p_ucReadPackedIndex(p_ucData, &xElement);
                p_stGV->xElement2 = xElement;
                p_ucData = COL_fn_p_ucReadPackedIndex(p_ucData, &xFace);
                if (COL_g_lOctreeFaceStamp == *COL_fn_p_lFaceStamp(p_stGV, xFace))
                    continue; /* déjà testée | EN: already tested */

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
                        /* p_stSphere2 n'est pas mis à jour ici (comme dans l'original)
                         * EN: p_stSphere2 is not updated here (as in the original) */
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
 * boîtes parallèles), ou contre son octree s'il en a un
 * EN: the spheres of the current element of object 1 against the elements of object 2 (filtered by its
 * parallel boxes), or against its octree if it has one */
void COL_fn_vCollideStaticElementSpheresWithStaticElements(COL_tdstGVForCollision *p_stGV)
{
    ubiS32 a_lMasks[56]; /* masque des sphères par boîte parallèle de l'objet 2
                          * EN: sphere mask per parallel box of object 2 */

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

/* 0x94bf0 : collision statique de l'objet 1 (ses éléments « sphères », de T0 à T1) contre l'objet 2
 * EN: static collision of object 1 (its "spheres" elements, from T0 to T1) against object 2 */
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
 * bIsBox2), chacun dans son repère. Vrai si les volumes se touchent.
 * EN: quick test between bounding sphere 1 and bounding volume 2 (sphere, or parallel box if bIsBox2), each
 * in its own frame. True if the volumes touch. */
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
    /* (COL_fn_p_stGetCenterOfBoundingSphere, 0x96660, renvoie la sphère elle-même)
     * EN: (COL_fn_p_stGetCenterOfBoundingSphere, 0x96660, returns the sphere itself) */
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
        /* fcmpo puis « non supérieur » : un NaN compte comme une collision
         * EN: fcmpo then "not greater": a NaN counts as a collision */
        return !(xDz * xDz + (xDx * xDx + xDy * xDy) > xSum * xSum);
    } else {
        COL_tdstParallelBox *p_stBox2 = p_vBoundingVolume2;
        MTH3D_tdstVector *p_stMax = COL_fn_pGetMaxPointOfParallelBox(p_stBox2);
        MTH3D_tdstVector *p_stMin = &p_stBox2->stMinPoint; /* (0x967d0 renvoie la boîte elle-même)
                                                            * EN: (0x967d0 returns the box itself) */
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

/* ======== Arêtes touchées pendant la collision courante (50 au plus) ========
 * EN: ======== Edges touched during the current collision (50 at most) ======== */

#define COL_C_lMaxCollidedEdges 50

/* Arête touchée : ses deux extrémités et l'index fourni par l'appelant
 * EN: Touched edge: its two ends and the index provided by the caller */
typedef struct COL_tdstCollidedEdge {
    MTH3D_tdstVector stPoint1;                       /* +0x00 */
    MTH3D_tdstVector stPoint2;                       /* +0x0c */
    ubiS32 iIndex;                                   /* +0x18 */
} COL_tdstCollidedEdge;

extern ubiS32 COL_g_iNbCollidedEdges;
extern COL_tdstCollidedEdge COL_g_a_stCollidedEdges[COL_C_lMaxCollidedEdges];

/* 0x95970 : range l'arête en cours de test (origine et origine + vecteur) ; renvoie son rang (0 si la liste est pleine)
 * EN: stores the edge being tested (origin and origin + vector); returns its rank (0 if the list is full) */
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

/* ======== Collision statique d'un personnage contre le décor ========
 * EN: ======== Static collision of a character against the scenery ======== */

extern DNM_stMecObstacle *COL_g_p_stObstacleTable;
extern ubiS32 COL_g_lNbObstacles;
extern MTH_tdxReal COL_g_xObstacleInitValue58;
extern MTH_tdxReal COL_g_xObstacleInitValue5c;
extern ubiU8 COL_g_bNoCollisionForCameras;

#define COL_C_ucZdrList 1 /* CS_fn_hGetZdxList : liste des zones de collision avec le décor (supposé)
                           * EN: CS_fn_hGetZdxList: list of collision zones with the scenery (assumed) */

/* 0x1aae20 : collision de l'objet p_stObj du personnage (T0 -> T1) contre le sous-arbre hNode du secteur :
 * test des volumes englobants, puis de l'objet physique du nœud, puis des fils
 * EN: collision of the character's object p_stObj (T0 -> T1) against the subtree hNode of the sector: test of
 * the bounding volumes, then of the node's physical object, then of the children */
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
        /* volumes disjoints : on ne descend que si le nœud le demande
         * EN: disjoint volumes: descend only if the node asks for it */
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
 * a_stObstacles, dont les drapeaux sont ensuite convertis. Renvoie le nombre d'obstacles.
 * EN: collision of the character against the scenery of its sector; the obstacles found are stored in
 * a_stObstacles, whose flags are then converted. Returns the number of obstacles. */
ubiS32 COL_lHaveITakeSThgIntoTheMug(DNM_stMecObstacle *a_stObstacles, HIE_tdstSuperObject *hCharacter,
                                    MAT_tdstTransformation *p_stT1, MAT_tdstTransformation *p_stT0)
{
    tdstEngineObject *p_stEngine;
    DNM_stMecObstacle *p_stObstacle;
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

        /* bit 0 -> 2, sinon 1 ; bit 1 -> 4 en plus | EN: bit 0 -> 2, otherwise 1; bit 1 -> 4 in addition */
        p_stObstacle->m_ulFlags = ((ulFlags & 1) == 1) ? 2 : 1;
        if (ulFlags & 2)
            p_stObstacle->m_ulFlags |= 4;
        p_stObstacle->xValue58 = COL_g_xObstacleInitValue58;
        p_stObstacle->xValue5c = COL_g_xObstacleInitValue5c;
        lNb = xObstacle + 1;
    }
    return lNb;
}

/* ---- Sphères englobantes (vague 4) ---- | EN: ---- Bounding spheres (wave 4) ---- */

#define COL_C_xHalf 0.5f
#define COL_C_xMinSqMove 0.0010000000474974513f /* carré minimal du déplacement pour élargir la sphère
                                                 * EN: minimum squared displacement to widen the sphere */

/* Distance de deux points (z² + (x² + y²)) | EN: Distance between two points (z² + (x² + y²)) */
static MTH_tdxReal COL_fn_xDistance(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB)
{
    MTH_tdxReal xDX = p_stA->xX - p_stB->xX;
    MTH_tdxReal xDY = p_stA->xY - p_stB->xY;
    MTH_tdxReal xDZ = p_stA->xZ - p_stB->xZ;

    return (MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY)));
}

/* Centre := c1 + t (c2 - c1) | EN: Center := c1 + t (c2 - c1) */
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

/* Copie des bits d'un point | EN: Copy of the bits of a point */
static void COL_fn_vCopyPoint(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc)
{
    R3_CopyWord(&p_stDst->xX, &p_stSrc->xX);
    R3_CopyWord(&p_stDst->xY, &p_stSrc->xY);
    R3_CopyWord(&p_stDst->xZ, &p_stSrc->xZ);
}

/* 0x96290 : plus petite sphère englobant deux sphères (l'une si elle contient l'autre)
 * EN: smallest sphere bounding two spheres (one of them if it contains the other) */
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

/* 0x96460 : plus petite sphère englobant une sphère et un point | EN: smallest sphere bounding a sphere and a point */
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
 * rien (bSwapped = 0).
 * EN: sphere 1 widened to cover its whole displacement (center in the middle, radius + half the displacement);
 * original center and radius kept in stSwapCenter and xSwapRadius. Displacement too short: nothing
 * (bSwapped = 0). */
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

/* 0x96660 0x967d0 0x191f60 0x1ba4b0 : centre du volume englobant sphérique (premier champ)
 * EN: center of the spherical bounding volume (first field) */
MTH3D_tdstVector *COL_fn_pGetCenterPointOfBoundingSphere(COL_tdstBoundingSphere *p_stSphere)
{
    return &p_stSphere->stCenter;
}

/* ======== Vague 5 : collision sphère contre sphère ========
 * EN: ======== Wave 5: sphere against sphere collision ======== */

#define COL_C_xZero 0.0f
#define COL_C_xOne 1.0f
#define COL_C_xRateInside -1.0f                 /* instant de choc « déjà en contact au départ »
                                                 * EN: impact instant "already in contact at the start" */
#define COL_C_xSphereContactMargin 0.0010000000474974513f
#define COL_C_xObstacleTypeSphere 3             /* type d'obstacle transmis au rapport (supposé)
                                                 * EN: obstacle type passed to the report (assumed) */

/* x vaut-il ±0 ? (test sur les bits) | EN: is x ±0? (test on the bits) */
static inline ACP_tdxBool COL_M_bIsZero(MTH_tdxReal x)
{
    return (R3_FloatBits(x) & 0x7FFFFFFFu) == 0;
}

/* 0x989c0 : collision de la sphère courante de l'objet 1 (mobile, repère de l'objet 2) avec la sphère courante
 * de l'objet 2. Si la sphère 1 est déjà en contact à la fin du mouvement, l'obstacle est signalé avec
 * l'instant -1 (contact sur la sphère 2, normale vers le centre de départ) ; sinon le segment parcouru est
 * intersecté avec la sphère agrandie. Rien si le départ n'est pas déjà proche (sphère agrandie).
 * EN: collision of the current sphere of object 1 (moving, object 2 frame) with the current sphere of
 * object 2. If sphere 1 is already in contact at the end of the movement, the obstacle is reported with
 * instant -1 (contact on sphere 2, normal toward the start center); otherwise the traveled segment is
 * intersected with the enlarged sphere. Nothing if the start is not already close (enlarged sphere). */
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
        /* rayon et centre de départ échangés avec leurs copies
         * EN: start radius and center swapped with their copies */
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
    /* point de contact ramené sur la sphère 2 | EN: contact point brought back onto sphere 2 */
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

/* ======== Vague 5 : collision statique d'un personnage ========
 * EN: ======== Wave 5: static collision of a character ======== */

#define HIE_C_ulFlagBoxBoundingVolume 0x00000010u   /* volume englobant de collision : boîte (sinon sphère)
                                                     * EN: collision bounding volume: box (otherwise sphere) */

/* Vues des secteurs (src/sect/sect.h) : liste des personnages (+0x00) et des secteurs en interaction de
 * collision (+0x30, ancre de liste : premier, dernier, nombre)
 * EN: Views of the sectors (src/sect/sect.h): list of characters (+0x00) and of sectors in collision
 * interaction (+0x30, list anchor: first, last, count) */
typedef struct COL_tdstCharacterNode_ {
    HIE_tdstSuperObject *hCharacter;                 /* +0x00 */
    struct COL_tdstCharacterNode_ *p_stNext;         /* +0x04 */
} COL_tdstCharacterNode_;
typedef struct COL_tdstSectorNode_ {
    HIE_tdstSuperObject *hSector;                    /* +0x00 */
    struct COL_tdstSectorNode_ *p_stNext;            /* +0x04 */
} COL_tdstSectorNode_;
#ifdef R3_NATIVE
#include "../sect/sect.h"
#endif
typedef struct COL_tdstSectorView_ {
    COL_tdstCharacterNode_ *p_stFirstCharacter;      /* +0x00 */
#ifndef R3_NATIVE
    ubiU8 aUnknown04[0x30 - 0x04];
#else
    /* natif : jusqu'à SECT_tdstSector.stCollisionInteractions, au décalage natif
     * EN: native: up to SECT_tdstSector.stCollisionInteractions, at the native offset */
    ubiU8 aUnknown04[__builtin_offsetof(SECT_tdstSector, stCollisionInteractions) - sizeof(void *)];
#endif
    COL_tdstSectorNode_ *p_stFirstCollisionSector;   /* +0x30 */
    COL_tdstSectorNode_ *p_stLastCollisionSector;    /* +0x34 */
    ubiS32 lNbCollisionSectors;                      /* +0x38 */
} COL_tdstSectorView_;
R3_CHECK_OFFSET(COL_tdstSectorView_, lNbCollisionSectors, 0x38);

#define COL_M_p_stSector(hSO) ((COL_tdstSectorView_ *)(hSO)->hLinkedObject)

/* Teste hCharacter contre les autres personnages du secteur hSector
 * EN: Tests hCharacter against the other characters of sector hSector */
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
 * si toutes les catégories sont exclues), puis avec la carte (secteurs non virtuels)
 * EN: static collision of a character between its matrices p_stT1 and p_stT0: the collision bounding volume is
 * temporarily enlarged by the displacement (box extended in its direction, or sphere radius increased by
 * its length), then collisions with the characters of the sector and of neighboring sectors (unless all
 * categories are excluded), then with the map (non-virtual sectors) */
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

/* ---- Table des obstacles de la collision statique (vague 6) ----
 * EN: ---- Static collision obstacle table (wave 6) ---- */

extern ubiS32 MEC_g_lMaxNbObstacles;
extern DNM_stMecObstacle COL_g_a_stStaticObstacles[];

#define COL_C_lStaticObstaclesEnd 76            /* fin supposée de COL_g_a_stStaticObstacles (seule son adresse sert)
                                                 * EN: assumed end of COL_g_a_stStaticObstacles (only its address is
                                                 * used) */
#ifdef R3_NATIVE
/* natif : table définie ici, hors du bloc généré (le registre ne connaît pas sa taille : gen_globals.py en faisait un
 * tableau d'UN obstacle). C'est la table des obstacles de la caméra (CAM_g_d_stCollisionObstacles, mec.c) et de la
 * collision statique : jusqu'à MEC_g_lMaxNbObstacles (75) obstacles, la fin comparée est l'élément 76.
 * EN: native: table defined here, outside the generated block (the registry does not know its size:
 * gen_globals.py made it an array of ONE obstacle). It is the obstacle table of the camera
 * (CAM_g_d_stCollisionObstacles, mec.c) and of static collision: up to MEC_g_lMaxNbObstacles (75)
 * obstacles, the end compared against is element 76. */
DNM_stMecObstacle COL_g_a_stStaticObstacles[COL_C_lStaticObstaclesEnd];   /* données+0x183ea0 */
#endif
#define COL_C_xSameRateEpsilon 0.0010000000474974513f   /* même instant de choc (doublon)
                                                         * EN: same impact instant (duplicate) */
#define COL_C_xSameVectorEpsilon 0.004999999888241291f  /* même point de contact, même normale (doublon)
                                                         * EN: same contact point, same normal (duplicate) */
#define COL_C_xSortRateEpsilon 9.999999747378752e-05f   /* instants égaux pour le tri
                                                         * EN: equal instants for the sort */
#define COL_C_xIdentifierPassThrough 0x0008u    /* identifiant du matériau 1 : obstacle gardé seulement si ...
                                                 * EN: identifier of material 1: obstacle kept only if ... */
#define COL_C_xIdentifierAccept 0x0004u         /* ... le matériau 2 a cet identifiant (noms supposés)
                                                 * EN: ... material 2 has this identifier (assumed names) */
#define COL_C_xObsTypeEdge7 7                /* types d'obstacle d'arête (supposé : ils ajoutent l'arête en cours)
                                              * EN: edge obstacle types (assumed: they add the current edge) */
#define COL_C_xObsTypeEdge8 8
#define COL_C_ulObsFlagDuplicate 0x00000002u    /* obstacle d'arête trouvé deux fois (supposé)
                                                 * EN: edge obstacle found twice (assumed) */

static ACP_tdxBool COL_fn_bNear(MTH_tdxReal xA, MTH_tdxReal xB, MTH_tdxReal xEpsilon)
{
    return INT_fn_xAbsBySignBit(xA - xB) < xEpsilon;
}

/* 0x952b0 : range un obstacle dans la table de la collision en cours (COL_g_p_stObstacleTable), triée par instant
 * de choc croissant (à instants égaux, par x croissant de la normale). Un obstacle d'arête (types 7 et 8) déjà
 * présent (même type, même super-objet, même instant, même contact, même normale) n'est pas ajouté : l'existant est
 * marqué. Les indices d'obstacle des arêtes touchées suivent l'insertion ; un nouvel obstacle d'arête ajoute
 * l'arête en cours à la liste des arêtes touchées.
 *
 * EN: stores an obstacle in the table of the current collision (COL_g_p_stObstacleTable), sorted by increasing
 * impact instant (at equal instants, by increasing x of the normal). An edge obstacle (types 7 and 8)
 * already present (same type, same superobject, same instant, same contact, same normal) is not added: the
 * existing one is marked. The obstacle indices of the touched edges follow the insertion; a new edge
 * obstacle adds the current edge to the list of touched edges. */
void COL_fn_vAddInStaticCollisionTable(MTH_tdxReal xRate, MTH3D_tdstVector *p_stTranslation, MTH3D_tdstVector *p_stContact,
                                       MTH3D_tdstVector *p_stNormal, GMT_tdstGameMaterial *hMat1,
                                       GMT_tdstGameMaterial *hMat2, ubiS16 xType1, ubiS16 xType2, void *p_vParameter,
                                       ubiS16 xParameter, MTH3D_tdstVector *p_stMove, MTH_tdxReal xRadius,
                                       MTH3D_tdstVector *p_stStart)
{
    GMT_tdstCollideMaterial *hCollideMat;
    DNM_stMecObstacle *p_stObs;
    COL_tdstCollidedEdge *p_stEdge;
    ubiS32 lIndex, lNb, lToMove, i;

    hCollideMat = GMT_fn_hGetCollideMaterial(hMat1);
    if (hCollideMat != GMT_C_InvalidCollideMaterial
        && (GMT_fn_hGetCollideMaterialIdentifier(hCollideMat) & COL_C_xIdentifierPassThrough)) {
        hCollideMat = GMT_fn_hGetCollideMaterial(hMat2);
        if (hCollideMat == GMT_C_InvalidCollideMaterial)
            return;
        if ((GMT_fn_hGetCollideMaterialIdentifier(hCollideMat) & COL_C_xIdentifierAccept) != COL_C_xIdentifierAccept)
            return;
    }

    /* obstacle d'arête déjà rangé ? | EN: edge obstacle already stored? */
    if (xType2 == COL_C_xObsTypeEdge7 || xType2 == COL_C_xObsTypeEdge8) {
        p_stObs = COL_g_p_stObstacleTable;
        for (i = COL_g_lNbObstacles; i > 0; i--, p_stObs++) {
            if (p_stObs->m_xType == xType2 && p_stObs->m_hSupObj == p_vParameter
                && COL_fn_bNear(p_stObs->m_xRate, xRate, COL_C_xSameRateEpsilon)
                && COL_fn_bNear(p_stObs->m_stContact.xX, p_stContact->xX, COL_C_xSameVectorEpsilon)
                && COL_fn_bNear(p_stObs->m_stContact.xY, p_stContact->xY, COL_C_xSameVectorEpsilon)
                && COL_fn_bNear(p_stObs->m_stContact.xZ, p_stContact->xZ, COL_C_xSameVectorEpsilon)
                && COL_fn_bNear(p_stObs->m_stNorm.xX, p_stNormal->xX, COL_C_xSameVectorEpsilon)
                && COL_fn_bNear(p_stObs->m_stNorm.xY, p_stNormal->xY, COL_C_xSameVectorEpsilon)
                && COL_fn_bNear(p_stObs->m_stNorm.xZ, p_stNormal->xZ, COL_C_xSameVectorEpsilon)) {
                p_stObs->m_ulFlags |= COL_C_ulObsFlagDuplicate;
                return;
            }
        }
    }

    /* place dans la table triée | EN: slot in the sorted table */
    p_stObs = COL_g_p_stObstacleTable;
    lNb = COL_g_lNbObstacles;
    for (lIndex = 0; lIndex < lNb; lIndex++, p_stObs++) {
        ACP_tdxBool bInsertHere;

        if (COL_fn_bNear(xRate, p_stObs->m_xRate, COL_C_xSortRateEpsilon))
            bInsertHere = p_stNormal->xX < p_stObs->m_stNorm.xX;
        else
            bInsertHere = xRate < p_stObs->m_xRate;
        if (!bInsertHere)
            continue;
        /* décalage des obstacles suivants ; un de moins si le décalage déborderait de la fin de la table statique
         * (bf eq après cmplw : la réduction n'a lieu que si les adresses sont ÉGALES)
         * EN: shift of the following obstacles; one fewer if the shift would overflow the end of the static table
         * (bf eq after cmplw: the reduction only happens if the addresses are EQUAL) */
        lToMove = lNb - lIndex;
        if (&p_stObs[lToMove + 1] == &COL_g_a_stStaticObstacles[COL_C_lStaticObstaclesEnd])
            lToMove--;
        if (lToMove == 0)
            break;
        R3_MemMove(p_stObs + 1, p_stObs, (unsigned long)(lToMove * (ubiS32)sizeof(DNM_stMecObstacle)));
        p_stEdge = COL_g_a_stCollidedEdges;
        for (i = COL_g_iNbCollidedEdges; i > 0; i--, p_stEdge++)
            if (p_stEdge->iIndex >= lIndex)
                p_stEdge->iIndex++;
        break;
    }
    if (lIndex == MEC_g_lMaxNbObstacles)
        return;

    p_stObs->m_xRate = xRate;
    R3_CopyWord(&p_stObs->m_stTranslation.xX, &p_stTranslation->xX);
    R3_CopyWord(&p_stObs->m_stTranslation.xY, &p_stTranslation->xY);
    R3_CopyWord(&p_stObs->m_stTranslation.xZ, &p_stTranslation->xZ);
    R3_CopyWord(&p_stObs->m_stContact.xX, &p_stContact->xX);
    R3_CopyWord(&p_stObs->m_stContact.xY, &p_stContact->xY);
    R3_CopyWord(&p_stObs->m_stContact.xZ, &p_stContact->xZ);
    R3_CopyWord(&p_stObs->m_stNorm.xX, &p_stNormal->xX);
    R3_CopyWord(&p_stObs->m_stNorm.xY, &p_stNormal->xY);
    R3_CopyWord(&p_stObs->m_stNorm.xZ, &p_stNormal->xZ);
    R3_CopyWord(&p_stObs->m_stZoneMove.xX, &p_stMove->xX);
    R3_CopyWord(&p_stObs->m_stZoneMove.xY, &p_stMove->xY);
    R3_CopyWord(&p_stObs->m_stZoneMove.xZ, &p_stMove->xZ);
    R3_CopyWord(&p_stObs->m_stZoneCenter.xX, &p_stStart->xX);
    R3_CopyWord(&p_stObs->m_stZoneCenter.xY, &p_stStart->xY);
    R3_CopyWord(&p_stObs->m_stZoneCenter.xZ, &p_stStart->xZ);
    p_stObs->m_hMyMaterial = hMat1;
    p_stObs->m_hCollidedMaterial = hMat2;
    p_stObs->m_xOtherType = xType1;
    p_stObs->m_xType = xType2;
    p_stObs->m_xZoneRadius = xRadius;
    p_stObs->m_hSupObj = (HIE_tdstSuperObject *)p_vParameter;
    p_stObs->m_ulFlags = (ubiU32)(ubiS32)xParameter;
    if (COL_g_lNbObstacles == MEC_g_lMaxNbObstacles)
        return;
    COL_g_lNbObstacles++;
    if (xType2 == COL_C_xObsTypeEdge7 || xType2 == COL_C_xObsTypeEdge8)
        COL_fn_vAddCollidedEgde((ubiS32)((ubiU8 *)p_stObs - (ubiU8 *)COL_g_p_stObstacleTable)
                                / (ubiS32)sizeof(DNM_stMecObstacle));
}

/* Cache au compilateur l'origine d'une borne de fin : l'original compare les adresses sans signe (cmplw) et
 * clang supposerait sinon que base + n ne déborde pas
 * EN: Hides from the compiler the origin of an end bound: the original compares addresses unsigned (cmplw) and
 * clang would otherwise assume that base + n does not overflow */
#define COL_M_Launder(p) __asm__("" : "+r"(p))

/* Copie mémoire en ligne de CodeWarrior (tailles 1, 2, 4 et 8 copiées directement, sinon BlockMoveData)
 * EN: CodeWarrior's inline memory copy (sizes 1, 2, 4 and 8 copied directly, otherwise BlockMoveData) */
static void COL_fn_vCopyBlock(void *p_vDst, void *p_vSrc, ubiS32 lSize)
{
    switch (lSize) {
    case 1:
        *(ubiU8 *)p_vDst = *(ubiU8 *)p_vSrc;
        break;
    case 2:
        *(ubiU16 *)p_vDst = *(ubiU16 *)p_vSrc;
        break;
    case 4:
        R3_CopyWord(p_vDst, p_vSrc);
        break;
    case 8:
        R3_CopyWord(p_vDst, p_vSrc);
        R3_CopyWord((ubiU32 *)p_vDst + 1, (ubiU32 *)p_vSrc + 1);
        break;
    default:
        R3_MemMove(p_vDst, p_vSrc, (unsigned long)lSize);
        break;
    }
}

/* 0x95bf0 : réunit les objets de collision a_hObjects[0 .. xNbObjects - 1] dans hDst : points mis bout à bout,
 * sphères de tous les objets dans l'élément 0 de hDst (éléments « sphères »), boîtes alignées dans l'élément 1
 * (éléments « boîtes »), indices de points décalés ; les autres éléments sont ignorés. Renvoie hDst.
 * EN: merges collision objects a_hObjects[0 .. xNbObjects - 1] into hDst: points placed end to end, spheres of
 * all objects in element 0 of hDst ("spheres" elements), aligned boxes in element 1 ("boxes" elements),
 * point indices offset; other elements are ignored. Returns hDst. */
COL_tdstCollideObject *COL_fn_hTransformTableOfObjectInOneObjectForGAM(COL_tdstCollideObject *hDst,
                                                                    COL_tdstCollideObject **a_hObjects,
                                                                    ubiS16 xNbObjects)
{
    COL_tdstCollideObject **p_hEnd = a_hObjects + xNbObjects;
    COL_tdstElementSpheres *p_stDstSpheres = (COL_tdstElementSpheres *)hDst->d_stListOfElements[0];
    COL_tdstElementAlignedBoxes *p_stDstBoxes = (COL_tdstElementAlignedBoxes *)hDst->d_stListOfElements[1];
    COL_tdstIndexedSphere *p_stSphere = p_stDstSpheres->d_stListOfSpheres;
    COL_tdstIndexedAlignedBox *p_stBox = p_stDstBoxes->d_stListOfAlignedBoxes;
    ubiS16 xPointOffset = 0; /* nombre de points déjà rangés | EN: number of points already stored */
    ubiS16 xNbPoints, xNb, *p_xType;
    void **p_hElement, **p_hElementsEnd;
    ubiS32 lSize;

    COL_M_Launder(p_hEnd);
    p_stDstSpheres->xNbSpheres = 0;
    p_stDstBoxes->xNbAlignedBoxes = 0;
    for (; a_hObjects < p_hEnd; a_hObjects++) {
        xNbPoints = (*a_hObjects)->xNbPoints;
        lSize = xNbPoints * (ubiS32)sizeof(MTH3D_tdstVector);
        if (lSize != 0)
            COL_fn_vCopyBlock(&hDst->d_stListOfPoints[xPointOffset], (*a_hObjects)->d_stListOfPoints, lSize);
        p_hElement = (*a_hObjects)->d_stListOfElements;
        p_xType = (*a_hObjects)->d_xListOfElementsTypes;
        p_hElementsEnd = p_hElement + (*a_hObjects)->xNbElements;
        COL_M_Launder(p_hElementsEnd);
        for (; p_hElement < p_hElementsEnd; p_hElement++, p_xType++) {
            if (*p_xType == COL_C_xElementSpheres) {
                COL_tdstElementSpheres *p_stSrc = (COL_tdstElementSpheres *)*p_hElement;
                COL_tdstIndexedSphere *p_stSphereEnd;

                xNb = p_stSrc->xNbSpheres;
                COL_fn_vCopyBlock(p_stSphere, p_stSrc->d_stListOfSpheres, xNb * (ubiS32)sizeof(COL_tdstIndexedSphere));
                if (xPointOffset != 0) {
                    COL_tdstIndexedSphere *p_stS;

                    p_stSphereEnd = p_stSphere + xNb;
                    COL_M_Launder(p_stSphereEnd);
                    for (p_stS = p_stSphere; p_stS < p_stSphereEnd; p_stS++)
                        p_stS->xCenterPoint += xPointOffset;
                }
                p_stDstSpheres->xNbSpheres += xNb;
                p_stSphere += xNb;
            } else if (*p_xType == COL_C_xElementAlignedBoxes) {
                COL_tdstElementAlignedBoxes *p_stSrc = (COL_tdstElementAlignedBoxes *)*p_hElement;

                xNb = p_stSrc->xNbAlignedBoxes;
                COL_fn_vCopyBlock(p_stBox, p_stSrc->d_stListOfAlignedBoxes,
                                  xNb * (ubiS32)sizeof(COL_tdstIndexedAlignedBox));
                if (xPointOffset != 0) {
                    /* le curseur avance avec le décalage (il reste en place si xNb <= 0)
                     * EN: the cursor advances with the shift (it stays in place if xNb <= 0) */
                    COL_tdstIndexedAlignedBox *p_stBoxEnd = p_stBox + xNb;

                    COL_M_Launder(p_stBoxEnd);

                    for (; p_stBox < p_stBoxEnd; p_stBox++) {
                        p_stBox->xMinPoint += xPointOffset;
                        p_stBox->xMaxPoint += xPointOffset;
                    }
                } else {
                    p_stBox += xNb;
                }
                p_stDstBoxes->xNbAlignedBoxes += xNb;
            }
        }
        xPointOffset += xNbPoints;
    }
    hDst->xNbPoints = xPointOffset;
    return hDst;
}

/* ======== Vague 6 : collision sphère contre boîte alignée, triangle, arête ========
 * EN: ======== Wave 6: sphere against aligned box, triangle, edge collision ======== */

#define COL_C_xHalfBox 0.5f
#define COL_C_xObstacleTypeAlignedBox 4         /* type d'obstacle d'une boîte alignée (supposé)
                                                 * EN: obstacle type of an aligned box (assumed) */

/* Échange le rayon et le centre de départ de la sphère 1 avec leurs copies
 * EN: Swaps the start radius and center of sphere 1 with their copies */
static void COL_fn_vExchangeSphere(COL_tdstGVForCollision *p_stGV)
{
    MTH_tdxReal xSwap;
    MTH3D_tdstVector stSaved;

    xSwap = p_stGV->xRadius;
    p_stGV->xRadius = p_stGV->xSwapRadius;
    p_stGV->xSwapRadius = xSwap;
    R3_CopyWord(&stSaved.xX, &p_stGV->stT0Center.xX);
    R3_CopyWord(&stSaved.xY, &p_stGV->stT0Center.xY);
    R3_CopyWord(&stSaved.xZ, &p_stGV->stT0Center.xZ);
    R3_CopyWord(&p_stGV->stT0Center.xX, &p_stGV->stSwapCenter.xX);
    R3_CopyWord(&p_stGV->stT0Center.xY, &p_stGV->stSwapCenter.xY);
    R3_CopyWord(&p_stGV->stT0Center.xZ, &p_stGV->stSwapCenter.xZ);
    R3_CopyWord(&p_stGV->stSwapCenter.xX, &stSaved.xX);
    R3_CopyWord(&p_stGV->stSwapCenter.xY, &stSaved.xY);
    R3_CopyWord(&p_stGV->stSwapCenter.xZ, &stSaved.xZ);
}

/* Remet la sphère 1 d'origine si elle était échangée | EN: Restores the original sphere 1 if it was swapped */
static void COL_fn_vUnswapSphere(COL_tdstGVForCollision *p_stGV)
{
    if (!p_stGV->bSwapped)
        return;
    COL_fn_vExchangeSphere(p_stGV);
    p_stGV->bSwapped = 0;
}

/* Met la sphère de rechange à la place de la sphère 1 si ce n'est déjà fait
 * EN: Puts the spare sphere in place of sphere 1 if not already done */
static void COL_fn_vSwapSphere(COL_tdstGVForCollision *p_stGV)
{
    if (p_stGV->bSwapped)
        return;
    COL_fn_vExchangeSphere(p_stGV);
    p_stGV->bSwapped = 1;
}

/* Opposé d'un vecteur (bit de signe) | EN: Opposite of a vector (sign bit) */
static void COL_fn_vNegateBits(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc)
{
    p_stDst->xX = R3_BitsFloat(R3_FloatBits(p_stSrc->xX) ^ 0x80000000u);
    p_stDst->xY = R3_BitsFloat(R3_FloatBits(p_stSrc->xY) ^ 0x80000000u);
    p_stDst->xZ = R3_BitsFloat(R3_FloatBits(p_stSrc->xZ) ^ 0x80000000u);
}

/* Coordonnée ramenée dans [xMin, xMax] ; compte les coordonnées déjà dedans
 * EN: Coordinate brought back into [xMin, xMax]; counts the coordinates already inside */
static MTH_tdxReal COL_fn_xClampInBox(MTH_tdxReal x, MTH_tdxReal xMin, MTH_tdxReal xMax, ubiS16 *p_xNbInside)
{
    if (x > xMax)
        return xMax;
    if (x < xMin)
        return xMin;
    (*p_xNbInside)++;
    return x;
}

/* 0x97650 : collision de la sphère courante de l'objet 1 avec la boîte alignée courante de l'objet 2 (boîte
 * recalculée par son centre et ses demi-côtés). Si la sphère touche la boîte à la fin du mouvement, au départ,
 * ou si le segment parcouru la traverse (instant dans [0, 1]), un obstacle « déjà en contact » (instant -1) est
 * signalé : point de la boîte le plus proche du centre de départ, normale de ce point vers le centre (ou, centre
 * dans la boîte, vers la face la plus proche) et translation qui sort la sphère.
 *
 * EN: collision of the current sphere of object 1 with the current aligned box of object 2 (box recomputed from
 * its center and half-sides). If the sphere touches the box at the end of the movement, at the start, or if
 * the traveled segment crosses it (instant in [0, 1]), an "already in contact" obstacle (instant -1) is
 * reported: point of the box closest to the start center, normal from this point to the center (or, center
 * inside the box, toward the closest face) and translation that takes the sphere out. */
void COL_fn_vCollideStaticSphereWithStaticAlignedBox(COL_tdstGVForCollision *p_stGV)
{
    MTH3D_tdstVector stCenter, stHalf, stBack, stHit, stHitNormal, stClosest, stContact, stNormal, stTranslation;
    MTH3D_tdstVector stStart;
    MTH3D_tdstVector *p_stMin = p_stGV->p_stBoxMinPoint2, *p_stMax = p_stGV->p_stBoxMaxPoint2;
    MTH_tdxReal a6_xDist[6];
    MTH_tdxReal xRate = COL_C_xZero, xDX, xDY, xDZ, xInv, xDepth;
    MTH_tdxReal xMinX, xMaxX, xMinY, xMaxY, xMinZ, xMaxZ;
    ubiU8 bCollision = 0;
    ubiS16 xNbInside, xFace;
    MAT_tdstTransformation *p_stMatrix2;

    stCenter.xX = (p_stMin->xX + p_stMax->xX) * COL_C_xHalfBox;
    stCenter.xY = (p_stMin->xY + p_stMax->xY) * COL_C_xHalfBox;
    stCenter.xZ = (p_stMin->xZ + p_stMax->xZ) * COL_C_xHalfBox;
    stHalf.xX = p_stMax->xX - stCenter.xX;
    stHalf.xY = p_stMax->xY - stCenter.xY;
    stHalf.xZ = p_stMax->xZ - stCenter.xZ;
    p_stGV->stBoxMax2.xX = stCenter.xX + stHalf.xX;
    p_stGV->stBoxMin2.xX = stCenter.xX - stHalf.xX;
    p_stGV->stBoxMax2.xY = stCenter.xY + stHalf.xY;
    p_stGV->stBoxMin2.xY = stCenter.xY - stHalf.xY;
    p_stGV->stBoxMax2.xZ = stCenter.xZ + stHalf.xZ;
    p_stGV->stBoxMin2.xZ = stCenter.xZ - stHalf.xZ;
    COL_fn_vMinMaxBox2VerticesBox(p_stGV->a8_stBoxVertices2, &p_stGV->stBoxMin2, &p_stGV->stBoxMax2);
    if (!INT_fn_bIntersectSphereWithBox(&p_stGV->stT0Center, p_stGV->xRadius, &p_stGV->stBoxMin2, &p_stGV->stBoxMax2))
        return;
    COL_fn_vUnswapSphere(p_stGV);
    COL_fn_vNegateBits(&stBack, &p_stGV->stMove);
    if (INT_fn_bIntersectSphereWithBox(&p_stGV->stT1Center, p_stGV->xRadius, &p_stGV->stBoxMin2, &p_stGV->stBoxMax2))
        bCollision = 255;
    else if (INT_fn_bIntersectSphereWithBox(&p_stGV->stT0Center, p_stGV->xRadius, &p_stGV->stBoxMin2,
                                            &p_stGV->stBoxMax2))
        bCollision = 255;
    else if (INT_fn_bIntersectSegmentWithBox(&p_stGV->stT1Center, &p_stGV->stT0Center, &stBack, &p_stGV->stBoxMin2,
                                             &p_stGV->stBoxMax2, &xRate, &stHit, &stHitNormal)
             && !(xRate < COL_C_xZero) && !(xRate > COL_C_xOne))
        bCollision = 255;
    if (!bCollision)
        return;

    /* point de la boîte le plus proche du centre de départ | EN: point of the box closest to the start center */
    xNbInside = 0;
    stClosest.xX = COL_fn_xClampInBox(p_stGV->stT0Center.xX, p_stGV->stBoxMin2.xX, p_stGV->stBoxMax2.xX, &xNbInside);
    stClosest.xY = COL_fn_xClampInBox(p_stGV->stT0Center.xY, p_stGV->stBoxMin2.xY, p_stGV->stBoxMax2.xY, &xNbInside);
    stClosest.xZ = COL_fn_xClampInBox(p_stGV->stT0Center.xZ, p_stGV->stBoxMin2.xZ, p_stGV->stBoxMax2.xZ, &xNbInside);
    stContact = stClosest;
    if (xNbInside == 3) {
        /* centre dans la boîte : point de contact sur la face la plus proche
         * EN: center inside the box: contact point on the closest face */
        xMaxX = p_stGV->stBoxMax2.xX;
        xMinX = p_stGV->stBoxMin2.xX;
        a6_xDist[0] = xMaxX - p_stGV->stT0Center.xX;
        a6_xDist[1] = p_stGV->stT0Center.xX - xMinX;
        xFace = (a6_xDist[1] < a6_xDist[0]) ? 1 : 0;
        xMaxY = p_stGV->stBoxMax2.xY;
        a6_xDist[2] = xMaxY - p_stGV->stT0Center.xY;
        if (a6_xDist[2] < a6_xDist[xFace])
            xFace = 2;
        xMinY = p_stGV->stBoxMin2.xY;
        a6_xDist[3] = p_stGV->stT0Center.xY - xMinY;
        if (a6_xDist[3] < a6_xDist[xFace])
            xFace = 3;
        xMaxZ = p_stGV->stBoxMax2.xZ;
        a6_xDist[4] = xMaxZ - p_stGV->stT0Center.xZ;
        if (a6_xDist[4] < a6_xDist[xFace])
            xFace = 4;
        xMinZ = p_stGV->stBoxMin2.xZ;
        a6_xDist[5] = p_stGV->stT0Center.xZ - xMinZ;
        if (a6_xDist[5] < a6_xDist[xFace])
            xFace = 5;
        switch (xFace) {
        case 0: stContact.xX = xMaxX; break;
        case 1: stContact.xX = xMinX; break;
        case 2: stContact.xY = xMaxY; break;
        case 3: stContact.xY = xMinY; break;
        case 4: stContact.xZ = xMaxZ; break;
        case 5: stContact.xZ = xMinZ; break;
        }
        xDX = stContact.xX - p_stGV->stT0Center.xX;
        xDY = stContact.xY - p_stGV->stT0Center.xY;
        xDZ = stContact.xZ - p_stGV->stT0Center.xZ;
        xInv = COL_C_xOne / (MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY)));
        stNormal.xY = xInv * xDY;
        stNormal.xX = xInv * xDX;
        stNormal.xZ = xInv * xDZ;
    } else {
        /* centre hors de la boîte : normale du point le plus proche vers le centre
         * EN: center outside the box: normal from the closest point to the center */
        xDX = stContact.xX - p_stGV->stT0Center.xX;
        xDY = stContact.xY - p_stGV->stT0Center.xY;
        xDZ = stContact.xZ - p_stGV->stT0Center.xZ;
        xInv = COL_C_xOne / (MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY)));
        stNormal.xY = R3_BitsFloat(R3_FloatBits(xInv * xDY) ^ 0x80000000u);
        stNormal.xX = R3_BitsFloat(R3_FloatBits(xInv * xDX) ^ 0x80000000u);
        stNormal.xZ = R3_BitsFloat(R3_FloatBits(xInv * xDZ) ^ 0x80000000u);
    }
    /* translation qui sort la sphère : (rayon + n·d) n | EN: translation that takes the sphere out: (radius + n·d) n */
    xDepth = p_stGV->xRadius + R3_FMA(stNormal.xZ, xDZ, R3_FMA(stNormal.xX, xDX, stNormal.xY * xDY));
    stTranslation.xX = xDepth * stNormal.xX;
    stTranslation.xY = xDepth * stNormal.xY;
    stTranslation.xZ = xDepth * stNormal.xZ;

    COL_fn_vNegateBits(&stBack, &p_stGV->stMove);
    /* sic (supposé) : le point le plus proche est déplacé de la seule translation de la matrice 2 (sans
     * rotation ni échelle), alors que le départ est transformé entièrement
     * EN: sic (assumed): the closest point is moved by the translation of matrix 2 alone (without rotation or
     * scale), whereas the start is fully transformed */
    p_stMatrix2 = p_stGV->p_stMatrix2;
    stClosest.xY = stClosest.xY + p_stMatrix2->stTransformMatrix.stCol_3.xY;
    stClosest.xX = stClosest.xX + p_stMatrix2->stTransformMatrix.stCol_3.xX;
    stClosest.xZ = stClosest.xZ + p_stMatrix2->stTransformMatrix.stCol_3.xZ;
    MAT_fn_vApplyOnVertex(&stStart, p_stMatrix2, &p_stGV->stT0Center);
    COL_fn_vAddInStaticCollisionTable(COL_C_xRateInside, &stTranslation, &stClosest, &stNormal, p_stGV->hMaterial1,
                                      p_stGV->hMaterial2, COL_C_xObstacleTypeSphere, COL_C_xObstacleTypeAlignedBox,
                                      p_stGV->p_vParameter, p_stGV->xParameter, &stBack, p_stGV->xRadius, &stStart);
}

#define COL_C_xObstacleTypeTriangle 1           /* type d'obstacle d'un triangle (supposé)
                                                 * EN: obstacle type of a triangle (assumed) */
#define COL_C_xMinusTwo -2.0f

/* 0x99150 : collision de la sphère courante de l'objet 1 avec la face courante (triangle) de l'objet 2.
 * D'abord avec la sphère de rechange (bSwapped) : rien si son diamètre le long de la normale ne coupe pas la
 * face. Puis avec la sphère d'origine à la fin du mouvement : si son diamètre coupe la face, obstacle « déjà en
 * contact » (instant -1) quand le centre de départ, projeté sur le plan, est dans le triangle et pas au-delà ;
 * sinon intersection du segment parcouru (point de la sphère le plus avancé contre la face) avec le triangle.
 * Renvoie 1 si un obstacle est signalé. ucUnused : non lu.
 *
 * EN: collision of the current sphere of object 1 with the current face (triangle) of object 2.
 * First with the spare sphere (bSwapped): nothing if its diameter along the normal does not cut the face.
 * Then with the original sphere at the end of the movement: if its diameter cuts the face, "already in
 * contact" obstacle (instant -1) when the start center, projected onto the plane, is inside the triangle and
 * not beyond it; otherwise intersection of the traveled segment (point of the sphere furthest forward
 * against the face) with the triangle. Returns 1 if an obstacle is reported. ucUnused: not read. */
ACP_tdxBool COL_fn_bCollideStaticSphereWithStaticIndexedTriangle(COL_tdstGVForCollision *p_stGV, ubiU8 ucUnused)
{
    COL_tdstTripledIndex *p_stFace;
    MTH3D_tdstVector *p_stNormal, *p_stA, *p_stB, *p_stC;
    MTH3D_tdstVector stStart, stVector, stBack, stTranslation, stProjection, stNormal, stWorldStart, stHit;
    MTH3D_tdstVector stWorldHit, stZero;
    MTH_tdxReal xD, xRadius, xDist, xDepth, xNegRadius, xDot, xRate;
    MTH_tdxReal xRNX, xRNY, xRNZ;
    ubiS16 xFace = p_stGV->xFace2;

    p_stFace = &((COL_tdstTripledIndex *)p_stGV->p_stTriangles2->d_stListOfFacesTripled)[xFace];
    p_stNormal = &p_stGV->p_stTriangles2->d_stListOfFacesNormals[xFace];
    p_stA = &p_stGV->p_stObj2->d_stListOfPoints[p_stFace->a3_xIndex[0]];
    p_stB = &p_stGV->p_stObj2->d_stListOfPoints[p_stFace->a3_xIndex[1]];
    p_stC = &p_stGV->p_stObj2->d_stListOfPoints[p_stFace->a3_xIndex[2]];
    /* plan de la face : N·P + D = 0 | EN: plane of the face: N·P + D = 0 */
    xD = R3_BitsFloat(R3_FloatBits(R3_FMA(p_stNormal->xZ, p_stA->xZ,
                                          R3_FMA(p_stNormal->xX, p_stA->xX, p_stNormal->xY * p_stA->xY)))
                      ^ 0x80000000u);

    /* sphère de rechange : son diamètre le long de la normale coupe-t-il la face ?
     * EN: spare sphere: does its diameter along the normal cut the face? */
    COL_fn_vSwapSphere(p_stGV);
    xRadius = p_stGV->xRadius;
    xRNX = xRadius * p_stNormal->xX;
    xRNY = xRadius * p_stNormal->xY;
    xRNZ = xRadius * p_stNormal->xZ;
    stStart.xX = p_stGV->stT0Center.xX + xRNX;
    stStart.xY = p_stGV->stT0Center.xY + xRNY;
    stStart.xZ = p_stGV->stT0Center.xZ + xRNZ;
    stVector.xX = COL_C_xMinusTwo * xRNX;
    stVector.xY = COL_C_xMinusTwo * xRNY;
    stVector.xZ = COL_C_xMinusTwo * xRNZ;
    if (!INT_fn_bDetectIntersectSegmentWithTriangle(&stStart, &stVector, p_stA, p_stB, p_stC, p_stNormal, xD))
        return 0;

    /* sphère d'origine à la fin du mouvement | EN: original sphere at the end of the movement */
    COL_fn_vUnswapSphere(p_stGV);
    xRadius = p_stGV->xRadius;
    xRNX = xRadius * p_stNormal->xX;
    xRNY = xRadius * p_stNormal->xY;
    xRNZ = xRadius * p_stNormal->xZ;
    stVector.xX = COL_C_xMinusTwo * xRNX;
    stVector.xY = COL_C_xMinusTwo * xRNY;
    stVector.xZ = COL_C_xMinusTwo * xRNZ;
    COL_fn_vNegateBits(&stBack, &p_stGV->stMove);
    stStart.xY = p_stGV->stT1Center.xY + xRNY;
    stStart.xX = p_stGV->stT1Center.xX + xRNX;
    stStart.xZ = p_stGV->stT1Center.xZ + xRNZ;
    if (INT_fn_bDetectIntersectSegmentWithTriangle(&stStart, &stVector, p_stA, p_stB, p_stC, p_stNormal, xD)) {
        /* distance signée du centre de départ au plan | EN: signed distance from the start center to the plane */
        xDist = R3_FMA(p_stA->xZ - p_stGV->stT0Center.xZ, p_stNormal->xZ,
                       R3_FMA(p_stA->xX - p_stGV->stT0Center.xX, p_stNormal->xX,
                              (p_stA->xY - p_stGV->stT0Center.xY) * p_stNormal->xY));
        xDepth = xDist + p_stGV->xRadius;
        if (!(xDepth > COL_C_xZero))
            return 0;
        stTranslation.xX = xDepth * p_stNormal->xX;
        stTranslation.xY = xDepth * p_stNormal->xY;
        stTranslation.xZ = xDepth * p_stNormal->xZ;
        MAT_fn_vApplyOnVector(&stTranslation, p_stGV->p_stMatrix2, &stTranslation);
        stProjection.xY = p_stGV->stT0Center.xY + xDist * p_stNormal->xY;
        stProjection.xX = xDist * p_stNormal->xX + p_stGV->stT0Center.xX;
        stProjection.xZ = p_stGV->stT0Center.xZ + xDist * p_stNormal->xZ;
        if (!INT_fn_bGetPointInTriangle(&stProjection, p_stA, p_stB, p_stC, p_stNormal))
            return 0;
        MAT_fn_vApplyOnVertex(&stProjection, p_stGV->p_stMatrix2, &stProjection);
        MAT_fn_vRotateVector(&stNormal, p_stGV->p_stMatrix2, p_stNormal);
        MAT_fn_vApplyOnVector(&stBack, p_stGV->p_stMatrix2, &stBack);
        MAT_fn_vApplyOnVertex(&stWorldStart, p_stGV->p_stMatrix2, &p_stGV->stT0Center);
        COL_fn_vAddInStaticCollisionTable(COL_C_xRateInside, &stTranslation, &stProjection, &stNormal,
                                          p_stGV->hMaterial1, p_stGV->hMaterial2, COL_C_xObstacleTypeSphere,
                                          COL_C_xObstacleTypeTriangle, p_stGV->p_vParameter, p_stGV->xParameter,
                                          &stBack, p_stGV->p_stSphere1->xRadius, &stWorldStart);
        return 1;
    }

    /* point de la sphère le plus avancé contre la face, le long du mouvement
     * EN: point of the sphere furthest forward against the face, along the movement */
    xNegRadius = R3_BitsFloat(R3_FloatBits(p_stGV->xRadius) ^ 0x80000000u);
    xDot = R3_FMA(p_stNormal->xZ, stBack.xZ, R3_FMA(p_stNormal->xX, stBack.xX, p_stNormal->xY * stBack.xY));
    stStart.xX = R3_FMA(p_stNormal->xX, xNegRadius, p_stGV->stT1Center.xX);
    stStart.xY = R3_FMA(p_stNormal->xY, xNegRadius, p_stGV->stT1Center.xY);
    stStart.xZ = R3_FMA(p_stNormal->xZ, xNegRadius, p_stGV->stT1Center.xZ);
    if (!INT_fn_bIntersectSegmentWithTriangle2(&stStart, &stBack, p_stA, p_stB, p_stC, p_stNormal, xD, xDot, &xRate,
                                               &stHit))
        return 0;
    MAT_fn_vApplyOnVertex(&stWorldHit, p_stGV->p_stMatrix2, &stHit);
    MAT_fn_vRotateVector(&stNormal, p_stGV->p_stMatrix2, p_stNormal);
    stZero.xX = stZero.xY = stZero.xZ = COL_C_xZero;
    MAT_fn_vApplyOnVector(&stBack, p_stGV->p_stMatrix2, &stBack);
    MAT_fn_vApplyOnVertex(&stWorldStart, p_stGV->p_stMatrix2, &p_stGV->stT0Center);
    COL_fn_vAddInStaticCollisionTable(xRate, &stZero, &stWorldHit, &stNormal, p_stGV->hMaterial1, p_stGV->hMaterial2,
                                      COL_C_xObstacleTypeSphere, COL_C_xObstacleTypeTriangle, p_stGV->p_vParameter,
                                      p_stGV->xParameter, &stBack, p_stGV->p_stSphere1->xRadius, &stWorldStart);
    return 1;
}

#define COL_C_xEdgeMinParam 0.0020000000949949026f  /* projection sur l'arête bornée à [0.002, 0.998]
                                                     * EN: projection onto the edge bounded to [0.002, 0.998] */
#define COL_C_xEdgeMaxParam 0.9980000257492065f
#define COL_C_dFlatFaceNz 0.7                       /* face presque horizontale (z de la normale, en double)
                                                     * EN: almost horizontal face (z of the normal, as double) */
#define COL_C_xObstacleTypeEdgeUp 7                 /* arête dont le troisième sommet de la face est au-dessus
                                                     * EN: edge whose third vertex of the face is above */
#define COL_C_xObstacleTypeEdgeDown 8               /* ... en dessous (noms supposés) | EN: ... below (assumed names) */

/* Normale d'arête rangée : celle de la face si la face est presque horizontale et que la normale du contact
 * s'écarte trop de p_stEdgeNormal (produit scalaire sous le coefficient de l'arête), sinon celle du contact
 * EN: Stored edge normal: that of the face if the face is almost horizontal and the contact normal deviates too
 * much from p_stEdgeNormal (dot product below the edge coefficient), otherwise that of the contact */
static void COL_fn_vEdgeNormal(MTH3D_tdstVector *p_stDst, COL_tdstGVForCollision *p_stGV, MTH3D_tdstVector *p_stUnit,
                               MTH3D_tdstVector *p_stEdgeNormal)
{
    MTH3D_tdstVector *p_stFaceNormal = COL_g_p_stCurrentFaceNormal;

    if ((double)p_stFaceNormal->xZ > COL_C_dFlatFaceNz
        && !(COL_g_xCurrentEdgeCoefficient
             > R3_FMA(p_stUnit->xZ, p_stEdgeNormal->xZ,
                      R3_FMA(p_stUnit->xX, p_stEdgeNormal->xX, p_stUnit->xY * p_stEdgeNormal->xY))))
        MAT_fn_vRotateVector(p_stDst, p_stGV->p_stMatrix2, p_stUnit);
    else
        MAT_fn_vRotateVector(p_stDst, p_stGV->p_stMatrix2, p_stFaceNormal);
}

/* 0x99750 : collision de la sphère courante de l'objet 1 avec l'arête en cours (p_stEdgeStart, stEdgeVector) de
 * la face courante de l'objet 2 ; p_stEdgeNormal : direction de comparaison de l'arête (supposé). Rien si la sphère
 * de rechange ne touche pas l'arête. Sphère d'origine touchant l'arête à la fin du mouvement : obstacle « déjà en
 * contact » (instant -1) au point de l'arête le plus proche du centre de départ, translation de sortie ; sinon
 * intersection du segment parcouru avec le cylindre de l'arête. Type d'obstacle 7 ou 8 selon la position du
 * troisième sommet de la face.
 *
 * EN: collision of the current sphere of object 1 with the current edge (p_stEdgeStart, stEdgeVector) of the
 * current face of object 2; p_stEdgeNormal: comparison direction of the edge (assumed). Nothing if the spare
 * sphere does not touch the edge. Original sphere touching the edge at the end of the movement: "already in
 * contact" obstacle (instant -1) at the point of the edge closest to the start center, exit translation;
 * otherwise intersection of the traveled segment with the edge cylinder. Obstacle type 7 or 8 depending on
 * the position of the third vertex of the face. */
void COL_fn_vCollideStaticSphereWithStaticEdge(COL_tdstGVForCollision *p_stGV, MTH3D_tdstVector *p_stEdgeNormal)
{
    MTH3D_tdstVector stBack, stClosest, stDelta, stUnit, stNormal, stStart, stHit, stOnAxis, stContact, stZero;
    MTH3D_tdstVector *p_stP, *p_stV = &p_stGV->stEdgeVector;
    MTH_tdxReal xT, xInv, xDepth, xClosestZ, xRadius, xRate;
    ubiS16 xType;

    COL_fn_vSwapSphere(p_stGV);
    if (COL_M_bIsZero(p_stV->xX) && COL_M_bIsZero(p_stV->xY) && COL_M_bIsZero(p_stV->xZ))
        return;
    if (!INT_fn_bDetectIntersectSegmentWithSphere(p_stGV->p_stEdgeStart, p_stV, &p_stGV->stT0Center, p_stGV->xRadius))
        return;
    COL_fn_vNegateBits(&stBack, &p_stGV->stMove);
    COL_fn_vUnswapSphere(p_stGV);

    if (INT_fn_bDetectIntersectSegmentWithSphere(p_stGV->p_stEdgeStart, p_stV, &p_stGV->stT1Center,
                                                 p_stGV->xRadius)) {
        /* point de l'arête le plus proche du centre de départ (hors des extrémités)
         * EN: point of the edge closest to the start center (away from the ends) */
        p_stP = p_stGV->p_stEdgeStart;
        xT = R3_FMA(p_stGV->stT0Center.xZ - p_stP->xZ, p_stV->xZ,
                    R3_FMA(p_stGV->stT0Center.xX - p_stP->xX, p_stV->xX,
                           (p_stGV->stT0Center.xY - p_stP->xY) * p_stV->xY))
             / (p_stV->xZ * p_stV->xZ + (p_stV->xX * p_stV->xX + p_stV->xY * p_stV->xY));
        if (xT < COL_C_xEdgeMinParam)
            xT = COL_C_xEdgeMinParam;
        else if (xT > COL_C_xEdgeMaxParam)
            xT = COL_C_xEdgeMaxParam;
        stClosest.xX = R3_FMA(xT, p_stV->xX, p_stP->xX);
        stClosest.xY = R3_FMA(xT, p_stV->xY, p_stP->xY);
        stClosest.xZ = R3_FMA(xT, p_stV->xZ, p_stP->xZ);
        stDelta.xY = p_stGV->stT0Center.xY - stClosest.xY;
        stDelta.xX = p_stGV->stT0Center.xX - stClosest.xX;
        stDelta.xZ = p_stGV->stT0Center.xZ - stClosest.xZ;
        xInv = COL_C_xOne / (MTH_tdxReal)sqrt((double)(stDelta.xZ * stDelta.xZ
                                                       + (stDelta.xX * stDelta.xX + stDelta.xY * stDelta.xY)));
        stUnit.xX = xInv * stDelta.xX;
        stUnit.xY = xInv * stDelta.xY;
        stUnit.xZ = xInv * stDelta.xZ;
        COL_fn_vEdgeNormal(&stNormal, p_stGV, &stUnit, p_stEdgeNormal);
        MAT_fn_vApplyOnVector(&stDelta, p_stGV->p_stMatrix2, &stDelta);
        /* translation de sortie : (rayon × échelle - n·d) n | EN: exit translation: (radius × scale - n·d) n */
        xClosestZ = stClosest.xZ;
        xDepth = R3_FMS(p_stGV->xRadius, p_stGV->xScale2,
                        R3_FMA(stDelta.xZ, stNormal.xZ, R3_FMA(stDelta.xX, stNormal.xX, stDelta.xY * stNormal.xY)));
        stDelta.xX = xDepth * stNormal.xX;
        stDelta.xY = xDepth * stNormal.xY;
        stDelta.xZ = xDepth * stNormal.xZ;
        xType = (p_stGV->p_stEdgeOppositePoint->xZ < xClosestZ) ? COL_C_xObstacleTypeEdgeDown
                                                                 : COL_C_xObstacleTypeEdgeUp;
        MAT_fn_vApplyOnVertex(&stClosest, p_stGV->p_stMatrix2, &stClosest);
        MAT_fn_vApplyOnVector(&stBack, p_stGV->p_stMatrix2, &stBack);
        MAT_fn_vApplyOnVertex(&stStart, p_stGV->p_stMatrix2, &p_stGV->stT0Center);
        COL_fn_vAddInStaticCollisionTable(COL_C_xRateInside, &stDelta, &stClosest, &stNormal, p_stGV->hMaterial1,
                                          p_stGV->hMaterial2, COL_C_xObstacleTypeSphere, xType, p_stGV->p_vParameter,
                                          p_stGV->xParameter, &stBack, p_stGV->p_stSphere1->xRadius, &stStart);
        return;
    }

    /* segment parcouru contre le cylindre de l'arête | EN: traveled segment against the edge cylinder */
    if (!INT_fn_bIntersectSegmentWithCylinder(&p_stGV->stT1Center, &stBack, p_stGV->p_stEdgeStart, p_stV,
                                              p_stGV->xRadius, &xRate, &stHit, &stOnAxis))
        return;
    xType = (p_stGV->p_stEdgeOppositePoint->xZ < stOnAxis.xZ) ? COL_C_xObstacleTypeEdgeDown
                                                               : COL_C_xObstacleTypeEdgeUp;
    MAT_fn_vApplyOnVertex(&stContact, p_stGV->p_stMatrix2, &stOnAxis);
    xRadius = p_stGV->xRadius;
    stUnit.xX = (stHit.xX - stOnAxis.xX) / xRadius;
    stUnit.xY = (stHit.xY - stOnAxis.xY) / xRadius;
    stUnit.xZ = (stHit.xZ - stOnAxis.xZ) / xRadius;
    COL_fn_vEdgeNormal(&stNormal, p_stGV, &stUnit, p_stEdgeNormal);
    stZero.xX = stZero.xY = stZero.xZ = COL_C_xZero;
    MAT_fn_vApplyOnVector(&stBack, p_stGV->p_stMatrix2, &stBack);
    MAT_fn_vApplyOnVertex(&stStart, p_stGV->p_stMatrix2, &p_stGV->stT0Center);
    COL_fn_vAddInStaticCollisionTable(xRate, &stZero, &stContact, &stNormal, p_stGV->hMaterial1, p_stGV->hMaterial2,
                                      COL_C_xObstacleTypeSphere, xType, p_stGV->p_vParameter, p_stGV->xParameter,
                                      &stBack, p_stGV->p_stSphere1->xRadius, &stStart);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
extern char r3n_COL_g_a_stStaticObstacles[] __asm__(R3_ASM_NAME("COL_g_a_stStaticObstacles"));
COL_tdstCollidedEdge COL_g_a_stCollidedEdges[COL_C_lMaxCollidedEdges];   /* données+0x1831c8 */
ubiU8 COL_g_bNoCollisionForCameras;   /* données+0x278d14 */
ubiS32 *COL_g_d_lOctreeFaceStamp;   /* données+0x185db0 */
ubiS32 COL_g_iNbCollidedEdges;   /* données+0x1831c4 */
ubiS32 COL_g_lNbObstacles = 75;   /* données+0xf934 */
ubiS32 COL_g_lOctreeFaceStamp;   /* données+0x185db4 */
MTH3D_tdstVector *COL_g_p_stCurrentFaceNormal;   /* données+0x185d48 */
COL_tdstGVForCollision *COL_g_p_stCurrentGVForCollision;   /* données+0x1831c0 */
DNM_stMecObstacle *COL_g_p_stObstacleTable = (void *)r3n_COL_g_a_stStaticObstacles;   /* données+0xf930 */
COL_tdstGVForCollision COL_g_stGVForCollision;   /* données+0x183740 */
MTH_tdxReal COL_g_xCurrentEdgeCoefficient;   /* données+0x4460 */
MTH_tdxReal COL_g_xObstacleInitValue58;   /* données+0x457c */
MTH_tdxReal COL_g_xObstacleInitValue5c;   /* données+0x4578 */
ubiS16 COL_g_xOctreeDepth;   /* données+0x185dbe */
ubiS16 COL_g_xOctreeSelectedDepth;   /* données+0x185dbc */
ubiS32 MEC_g_lMaxNbObstacles = 75;   /* données+0x12118 */
#endif /* R3_NATIVE */
