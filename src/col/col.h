/*
 * col.h — module COL (objets de collision, boîtes, sphères).
 *
 * COL_tdstCollideObject : template confirmé par les accès du code (+0x00, +0x02, +0x08, +0x0c, +0x10).
 * Les éléments (non décrits par les templates) sont définis d'après les accès :
 *  - triangles indexés (type 1) : matériau +0x00, normales des faces +0x08, index de boîte parallèle +0x0e ;
 *  - sphères (type 7) et boîtes alignées (type 8) : liste +0x00, nombre (s16) +0x04, index de boîte +0x06.
 *
 * EN: col.h — COL module (collision objects, boxes, spheres).
 *
 * COL_tdstCollideObject: template confirmed by the code's accesses (+0x00, +0x02, +0x08, +0x0c, +0x10).
 * The elements (not described by the templates) are defined from the accesses:
 *  - indexed triangles (type 1): material +0x00, face normals +0x08, parallel box index +0x0e;
 *  - spheres (type 7) and aligned boxes (type 8): list +0x00, count (s16) +0x04, box index +0x06.
 */
#ifndef R3_COL_H
#define R3_COL_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../int/int.h"
#include "../mat/mat.h"
#include "../hie/hie.h"
#include "../gam/gam_object.h"
#include "../dnm/dnm_types.h"

/* à déplacer dans src/gmt | EN: to be moved to src/gmt */
typedef struct GMT_tdstGameMaterial GMT_tdstGameMaterial;

/* Types d'éléments (d_xListOfElementsTypes) | EN: Element types (d_xListOfElementsTypes) */
#define COL_C_xElementIndexedTriangles 1
#define COL_C_xElementSpheres 7
#define COL_C_xElementAlignedBoxes 8

typedef struct COL_tdstParallelBox {
    MTH3D_tdstVector stMinPoint;                     /* +0x00 */
    MTH3D_tdstVector stMaxPoint;                     /* +0x0c */
} COL_tdstParallelBox;
R3_CHECK_OFFSET(COL_tdstParallelBox, stMaxPoint, 0x0c);

typedef struct COL_tdstElementIndexedTriangles {
    GMT_tdstGameMaterial *hMaterial;                 /* +0x00 */
    void *d_stListOfFacesTripled;                    /* +0x04 */
    MTH3D_tdstVector *d_stListOfFacesNormals;        /* +0x08 */
    ubiS16 xNbFaces;                                 /* +0x0c */
    ubiS16 xIndexOfParallelBox;                      /* +0x0e */
    ubiU8 aUnknown10[4];                             /* +0x10 non utilisé ici | EN: +0x10 not used here */
    void *d_xListOfFacesEdges;                       /* +0x14 COL_tdstTripledIndex : arêtes de chaque face
                                                      * EN: +0x14 COL_tdstTripledIndex: edges of each face */
    MTH3D_tdstVector *d_stListOfEdges;               /* +0x18 vecteur de chaque arête (supposé)
                                                      * EN: +0x18 vector of each edge (assumed) */
    MTH_tdxReal *d_xListOfEdgesCoefficients;         /* +0x1c un flottant par arête (rôle supposé)
                                                      * EN: +0x1c one float per edge (assumed role) */
} COL_tdstElementIndexedTriangles;
R3_CHECK_OFFSET(COL_tdstElementIndexedTriangles, d_xListOfEdgesCoefficients, 0x1c);
R3_CHECK_OFFSET(COL_tdstElementIndexedTriangles, d_stListOfFacesNormals, 0x08);
R3_CHECK_OFFSET(COL_tdstElementIndexedTriangles, xIndexOfParallelBox, 0x0e);

typedef struct COL_tdstIndexedSphere {
    MTH_tdxReal xRadius;                             /* +0x00 */
    GMT_tdstGameMaterial *hMaterial;                 /* +0x04 */
    ubiS16 xCenterPoint;                             /* +0x08 */
} COL_tdstIndexedSphere;
R3_CHECK_OFFSET(COL_tdstIndexedSphere, xCenterPoint, 0x08);

typedef struct COL_tdstElementSpheres {
    COL_tdstIndexedSphere *d_stListOfSpheres;        /* +0x00 */
    ubiS16 xNbSpheres;                               /* +0x04 */
    ubiS16 xIndexOfParallelBox;                      /* +0x06 */
} COL_tdstElementSpheres;
R3_CHECK_OFFSET(COL_tdstElementSpheres, xIndexOfParallelBox, 0x06);

typedef struct COL_tdstIndexedAlignedBox {
    ubiS16 xMinPoint;                                /* +0x00 */
    ubiS16 xMaxPoint;                                /* +0x02 */
    GMT_tdstGameMaterial *hMaterial;                 /* +0x04 */
} COL_tdstIndexedAlignedBox;
R3_CHECK_OFFSET(COL_tdstIndexedAlignedBox, hMaterial, 0x04);

typedef struct COL_tdstElementAlignedBoxes {
    COL_tdstIndexedAlignedBox *d_stListOfAlignedBoxes; /* +0x00 */
    ubiS16 xNbAlignedBoxes;                          /* +0x04 */
    ubiS16 xIndexOfParallelBox;                      /* +0x06 */
} COL_tdstElementAlignedBoxes;
R3_CHECK_OFFSET(COL_tdstElementAlignedBoxes, xIndexOfParallelBox, 0x06);

typedef struct COL_tdstCollideObject {
    ubiS16 xNbPoints;                                /* +0x00 */
    ubiS16 xNbElements;                              /* +0x02 */
    ubiS16 xNbParallelBoxes;                         /* +0x04 */
    ubiU8 aAlign06[2];                               /* alignement | EN: alignment */
    MTH3D_tdstVector *d_stListOfPoints;              /* +0x08 */
    ubiS16 *d_xListOfElementsTypes;                  /* +0x0c */
    void **d_stListOfElements;                       /* +0x10 */
    void *p_stOctree;                                /* +0x14 */
    COL_tdstParallelBox *d_stListOfParallelBoxes;    /* +0x18 */
    MTH_tdxReal xBoudingSphereRadius;                /* +0x1c */
    MTH3D_tdstVector xBoudingSphereCenter;           /* +0x20 */
} COL_tdstCollideObject;
R3_CHECK_OFFSET(COL_tdstCollideObject, d_stListOfPoints, 0x08);
R3_CHECK_OFFSET(COL_tdstCollideObject, d_stListOfElements, 0x10);
R3_CHECK_OFFSET(COL_tdstCollideObject, xBoudingSphereCenter, 0x20);

ACP_tdxBool COL_fn_bDetectCollisionBetweenTwoParallelBoxes(MTH3D_tdstVector *p_stMin1, MTH3D_tdstVector *p_stMax1,
                                                           MTH3D_tdstVector *p_stMin2, MTH3D_tdstVector *p_stMax2);
MTH3D_tdstVector *COL_fn_pGetMaxPointOfParallelBox(COL_tdstParallelBox *p_stBox);
void COL_fn_vComputeBoundingBoxOfSphereAndBox(MTH3D_tdstVector *p_stMin, MTH3D_tdstVector *p_stMax,
                                              MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius,
                                              MTH3D_tdstVector *p_stBoxMin, MTH3D_tdstVector *p_stBoxMax);
void COL_fn_vComputeBoundingBoxOfSphere(MTH3D_tdstVector *p_stMin, MTH3D_tdstVector *p_stMax,
                                        MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius);
void COL_fn_vGetInfoFromGeometricSphere(MTH3D_tdstVector *p_stCenter, MTH_tdxReal *p_xRadius,
                                        COL_tdstCollideObject *p_stObj);
void COL_fn_vMinMaxBox2VerticesBox(MTH3D_tdstVector *a8_stVertices, MTH3D_tdstVector *p_stMin,
                                   MTH3D_tdstVector *p_stMax);
void COL_fn_vUpdateMinMaxBoxWithPoint(MTH3D_tdstVector *p_stMin, MTH3D_tdstVector *p_stMax,
                                      MTH3D_tdstVector *p_stPoint);
GMT_tdstGameMaterial *COL_hGetGameMaterialOfIndexedAlignedBox(COL_tdstCollideObject *p_stObj, ubiS16 xElem,
                                                              ubiS16 xBox);
GMT_tdstGameMaterial *COL_hGetGameMaterialOfIndexedSphere(COL_tdstCollideObject *p_stObj, ubiS16 xElem,
                                                          ubiS16 xSphere);
ubiS32 COL_lGetAlignedBoxNbBoxes(COL_tdstCollideObject *p_stObj, ubiS16 xElem);
void COL_vGetGameMaterialOfIndexedTriangles(COL_tdstCollideObject *p_stObj, ubiS16 xElem,
                                            GMT_tdstGameMaterial **p_hMaterial);
void COL_vGetMinMaxPointOfIndexedAlignedBox(COL_tdstCollideObject *p_stObj, ubiS16 xElem, ubiS16 xBox,
                                            ubiS16 *p_xMin, ubiS16 *p_xMax);
void COL_vGetNormalOfGeometricObjectElement(COL_tdstCollideObject *p_stObj, ubiS16 xElem, ubiS16 xFace,
                                            MTH3D_tdstVector *p_stNormal);
void COL_vGetPointOfObject(COL_tdstCollideObject *p_stObj, MTH3D_tdstVector *p_stPoint, ubiS16 xIndex);
void COL_vSetPointOfObject(COL_tdstCollideObject *p_stObj, MTH3D_tdstVector *p_stPoint, ubiS16 xIndex);
void COL_vSetRadiusOfIndexedSphere(COL_tdstCollideObject *p_stObj, ubiS16 xElem, ubiS16 xSphere,
                                   MTH_tdxReal xRadius);
ubiS16 COL_xGetCollideObjectNumberOfElementsMax(COL_tdstCollideObject *p_stObj);
ubiS16 COL_xGetCollideObjectNumberOfPoints(COL_tdstCollideObject *p_stObj);
ubiS16 COL_xGetElementType(COL_tdstCollideObject *p_stObj, ubiS16 xElem);
ubiS16 COL_xGetParallelBoxIndexOfElement(COL_tdstCollideObject *p_stObj, ubiS16 xElem);

/* ---- Ajouts de la vague 2 ---- | EN: ---- Wave 2 additions ---- */

/* Bornes « infinies » du moteur (0x7f7ffff8 : un peu en dessous de FLT_MAX)
 * EN: Engine "infinite" bounds (0x7f7ffff8: a little below FLT_MAX) */
#define COL_C_xInfinitePlus 0x1.fffffp+127f
#define COL_C_xInfiniteMinus (-0x1.fffffp+127f)

/* Index des trois sommets d'une face (liste d_stListOfFacesTripled des triangles indexés)
 * EN: Indices of the three vertices of a face (list d_stListOfFacesTripled of the indexed triangles) */
typedef struct COL_tdstTripledIndex {
    ubiS16 a3_xIndex[3];
} COL_tdstTripledIndex;

void COL_vCreateElementAlignedBoxes(COL_tdstCollideObject *p_stObj, ubiS16 *p_xElem, ubiS16 xNbBoxes);
void COL_vCreateElementSpheres(COL_tdstCollideObject *p_stObj, ubiS16 *p_xElem, ubiS16 xNbSpheres);
void COL_vCreateCollideObject(COL_tdstCollideObject **p_hObj, ubiS16 xNbPoints, ubiS16 xNbElements);
void COL_vCreateObjectListOfParallelBox(COL_tdstCollideObject *p_stObj, ubiS16 xNbBoxes);
void COL_vComputeObjectParallelBox(COL_tdstCollideObject *p_stObj, ubiS16 xBox);
void COL_vEndModifyObject(COL_tdstCollideObject *p_stObj);
void COL_fn_vAddObjectToSphere(COL_tdstCollideObject *p_stObj, MTH3D_tdstVector *p_stCenter,
                               MTH_tdxReal *p_xRadius);

/* Octree des faces d'un objet de collision (template COL_tdstOctree / COL_tdstOctreeNode)
 * EN: Octree of the faces of a collision object (template COL_tdstOctree / COL_tdstOctreeNode) */
#define COL_C_xOctreeNbChildren 8
#define COL_C_xOctreeMaxSelectedNodes 100

typedef struct COL_tdstOctreeNode COL_tdstOctreeNode;
struct COL_tdstOctreeNode {
    MTH3D_tdstVector stMinPart;                      /* +0x00 */
    MTH3D_tdstVector stMaxPart;                      /* +0x0c */
    COL_tdstOctreeNode **p_pstChildList;             /* +0x18 huit fils, NULL pour une feuille
                                                      * EN: +0x18 eight children, NULL for a leaf */
    void *d_xFaceIndexList;                          /* +0x1c faces de la feuille (NULL : aucune)
                                                      * EN: +0x1c faces of the leaf (NULL: none) */
};
R3_CHECK_OFFSET(COL_tdstOctreeNode, d_xFaceIndexList, 0x1c);
/* Nombre de faces en tête de d_xFaceIndexList (16 bits, puis les index compactés octet par octet). En natif, le
 * chargeur laisse ces octets dans l'ordre du fichier (données Mac : gros-boutistes) : le mot est lu dans cet ordre.
 * EN: Number of faces at the head of d_xFaceIndexList (16 bits, then the indices packed byte by byte). In the
 * native port, the loader leaves these bytes in file order (Mac data: big-endian): the word is read in
 * that order. */
#ifdef R3_NATIVE
int R3GLUE_bDataBigEndian(void);   /* port/glue/r3_zones.c */
#define COL_M_xOctreeNbFaces(p_ucList)                                                                               \
    ((ubiS16)(R3GLUE_bDataBigEndian() ? (((const ubiU8 *)(p_ucList))[0] << 8 | ((const ubiU8 *)(p_ucList))[1])      \
                                      : (((const ubiU8 *)(p_ucList))[1] << 8 | ((const ubiU8 *)(p_ucList))[0])))
#else
#define COL_M_xOctreeNbFaces(p_ucList) ((ubiS16)*(ubiU16 *)(p_ucList))
#endif

typedef struct COL_tdstOctree {
    COL_tdstOctreeNode *p_stOctreeRoot;              /* +0x00 */
    ubiS16 xNbFaces;                                 /* +0x04 */
    ubiU16 *d_xElementBasesTable;                    /* +0x08 premier index de face de chaque élément (lu en
                                                        ubiU16 par le code ; ubiS32* dans le template)
                                                        EN: +0x08 first face index of each element (read as
                                                        ubiU16 by the code; ubiS32* in the template) */
    MTH3D_tdstVector stMinBoundingBox;               /* +0x0c */
    MTH3D_tdstVector stMaxBoundingBox;               /* +0x18 */
} COL_tdstOctree;
R3_CHECK_OFFSET(COL_tdstOctree, stMaxBoundingBox, 0x18);

void COL_fn_vExploreRecursiveOctreeWithBox(COL_tdstOctreeNode *p_stNode, MTH3D_tdstVector *p_stMin,
                                           MTH3D_tdstVector *p_stMax, COL_tdstOctreeNode **a_p_stSelected,
                                           ubiS16 *p_xNbSelected);
void COL_fn_vExploreOctreeWithBox(COL_tdstOctree *p_stOctree, MTH3D_tdstVector *p_stMin, MTH3D_tdstVector *p_stMax,
                                  COL_tdstOctreeNode **a_p_stSelected, ubiS16 *p_xNbSelected);
void COL_fn_vExploreRecursiveOctreeWithSegment(COL_tdstOctreeNode *p_stNode, MTH3D_tdstVector *p_stStart,
                                               MTH3D_tdstVector *p_stVector, COL_tdstOctreeNode **a_p_stSelected,
                                               MTH_tdxReal *a_xDistances, ubiS16 *p_xNbSelected);
void COL_fn_vExploreOctreeWithSegment(COL_tdstOctree *p_stOctree, MTH3D_tdstVector *p_stStart,
                                      MTH3D_tdstVector *p_stVector, COL_tdstOctreeNode **a_p_stSelected,
                                      MTH_tdxReal *a_xDistances, ubiS16 *p_xNbSelected);

/* Volume englobant sphérique d'un super-objet (hCollideBoundingVolume)
 * EN: Spherical bounding volume of a superobject (hCollideBoundingVolume) */
typedef struct COL_tdstBoundingSphere {
    MTH3D_tdstVector stCenter;                       /* +0x00 */
    MTH_tdxReal xRadius;                             /* +0x0c */
} COL_tdstBoundingSphere;

/* Bits de COL_tdstGVForCollision.ulFlags (valeur initiale 0x01FFFFFF)
 * EN: Bits of COL_tdstGVForCollision.ulFlags (initial value 0x01FFFFFF) */
#define COL_C_ulFlagSphereWithEdges 0x00000800u        /* sphère contre arêtes des triangles (supposé)
                                                        * EN: sphere against triangle edges (assumed) */
#define COL_C_ulFlagsAllTests 0x01FFE000u               /* tests géométriques possibles
                                                         * EN: possible geometric tests */
#define COL_C_ulFlagsKeptWithoutCollidingElement 0xFE00000Fu
#define COL_C_ulFlagSphereWithTriangles 0x00020000u
#define COL_C_ulFlagSphereWithSpheres 0x00080000u
#define COL_C_ulFlagSphereWithAlignedBoxes 0x00100000u
#define COL_C_ulFlagsSphereWithAnything 0x001E0000u

/* Variables globales de la collision statique « objet géométrique contre objet géométrique » (une seule
 * instance, COL_g_stGVForCollision, 0x75c octets au moins). Disposition d'après les accès du code ; l'objet 1 (mobile, ses sphères)
 * est exprimé dans le repère de l'objet 2.
 * EN: Global variables of the "geometric object against geometric object" static collision (a single instance,
 * COL_g_stGVForCollision, at least 0x75c bytes). Layout from the code's accesses; object 1 (moving, its
 * spheres) is expressed in the frame of object 2. */
typedef struct COL_tdstGVForCollision {
    MTH3D_tdstVector *p_stEdgeStart;                 /* +0x000 arête en cours : origine
                                                      * EN: +0x000 current edge: origin */
    MTH3D_tdstVector stEdgeVector;                   /* +0x004 arête en cours : vecteur
                                                      * EN: +0x004 current edge: vector */
    MTH3D_tdstVector *p_stEdgeOppositePoint;         /* +0x010 troisième sommet de la face (supposé)
                                                      * EN: +0x010 third vertex of the face (assumed) */
    MTH3D_tdstVector stT0Center;                     /* +0x014 centre de la sphère 1 au début du mouvement
                                                      * EN: +0x014 center of sphere 1 at the start of the movement */
    MTH_tdxReal xRadius;                             /* +0x020 rayon de la sphère 1 (divisé par l'échelle)
                                                      * EN: +0x020 radius of sphere 1 (divided by the scale) */
    MAT_tdstTransformation *p_stMatrix2;             /* +0x024 matrice de l'objet 2 | EN: +0x024 matrix of object 2 */
    MTH3D_tdstVector stT1Center;                     /* +0x028 centre de la sphère 1 à la fin du mouvement
                                                      * EN: +0x028 center of sphere 1 at the end of the movement */
    MTH3D_tdstVector stMove;                         /* +0x034 stT1Center - stT0Center */
    GMT_tdstGameMaterial *hMaterial1;                /* +0x040 */
    GMT_tdstGameMaterial *hMaterial2;                /* +0x044 */
    void *p_vParameter;                              /* +0x048 transmis au rapport de collision (supposé)
                                                      * EN: +0x048 passed to the collision report (assumed) */
    ubiS16 xParameter;                               /* +0x04c idem | EN: +0x04c same */
    ubiU8 aPad04e[2];
    COL_tdstCollideObject *p_stObj2;                 /* +0x050 */
    COL_tdstElementIndexedTriangles *p_stTriangles2; /* +0x054 élément « triangles » courant de l'objet 2
                                                      * EN: +0x054 current "triangles" element of object 2 */
    ubiU32 ulFlags;                                  /* +0x058 COL_C_ulFlag… */
    ubiS16 xElement2;                                /* +0x05c élément courant de l'objet 2
                                                      * EN: +0x05c current element of object 2 */
    ubiS16 xFace2;                                   /* +0x05e face courante | EN: +0x05e current face */
    COL_tdstIndexedSphere *p_stSphere1;              /* +0x060 sphère courante de l'objet 1
                                                      * EN: +0x060 current sphere of object 1 */
    COL_tdstOctree *p_stOctree2;                     /* +0x064 */
    ubiU8 bTranslationOnly2;                         /* +0x068 matrice 2 sans rotation ni échelle (supposé)
                                                      * EN: +0x068 matrix 2 without rotation or scale (assumed) */
    ubiU8 ucParameter105;                            /* +0x069 rôle inconnu | EN: +0x069 unknown role */
    ubiU8 aPad06a[2];
    COL_tdstCollideObject *p_stObj1;                 /* +0x06c */
    MAT_tdstTransformation *p_stT0Matrix1;           /* +0x070 matrice de l'objet 1 au début du mouvement
                                                      * EN: +0x070 matrix of object 1 at the start of the movement */
    MAT_tdstTransformation *p_stT1Matrix1;           /* +0x074 à la fin | EN: +0x074 at the end */
    MAT_tdstTransformation stInvMatrix2;             /* +0x078 */
    MAT_tdstTransformation stT0Matrix1In2;           /* +0x0cc inverse(matrice 2) × T0
                                                      * EN: +0x0cc inverse(matrix 2) × T0 */
    MAT_tdstTransformation stT1Matrix1In2;           /* +0x120 inverse(matrice 2) × T1
                                                      * EN: +0x120 inverse(matrix 2) × T1 */
    MAT_tdstTransformation stMatrix174;              /* +0x174 mise à l'identité seulement ici
                                                      * EN: +0x174 set to identity only here */
    MAT_tdstTransformation stMatrix1c8;              /* +0x1c8 idem | EN: +0x1c8 same */
    MTH_tdxReal xScale2;                             /* +0x21c plus grande échelle de la matrice 2
                                                      * EN: +0x21c largest scale of matrix 2 */
    COL_tdstElementSpheres *p_stSpheres1;            /* +0x220 élément « sphères » courant de l'objet 1
                                                      * EN: +0x220 current "spheres" element of object 1 */
    COL_tdstElementSpheres *p_stSpheres2;            /* +0x224 */
    ubiS32 lSpheresMask;                             /* +0x228 sphères de l'objet 1 à tester (-1 : toutes)
                                                      * EN: +0x228 spheres of object 1 to test (-1: all) */
    COL_tdstIndexedSphere *p_stSphere2;              /* +0x22c */
    MTH3D_tdstVector stSwapCenter;                   /* +0x230 centre échangé avec stT0Center (supposé)
                                                      * EN: +0x230 center swapped with stT0Center (assumed) */
    MTH3D_tdstVector *p_stCenterPoint1;              /* +0x23c point centre de la sphère courante de l'objet 1
                                                      * EN: +0x23c center point of the current sphere of object 1 */
    MTH3D_tdstVector *p_stCenterPoint2;              /* +0x240 point centre de la sphère courante de l'objet 2
                                                      * EN: +0x240 center point of the current sphere of object 2 */
    MTH_tdxReal xSwapRadius;                         /* +0x244 rayon échangé avec xRadius (supposé)
                                                      * EN: +0x244 radius swapped with xRadius (assumed) */
    ubiU8 bSwapped;                                  /* +0x248 */
    ubiU8 aPad249;
    ubiS16 xNbSelectedNodes;                         /* +0x24a feuilles d'octree retenues
                                                      * EN: +0x24a kept octree leaves */
    COL_tdstOctreeNode *a_p_stSelectedNodes[COL_C_xOctreeMaxSelectedNodes]; /* +0x24c */
    ubiU8 aUnknown3dc[0x6d4 - 0x3dc];
    COL_tdstElementAlignedBoxes *p_stAlignedBoxes2;  /* +0x6d4 */
    COL_tdstIndexedAlignedBox *p_stAlignedBox2;      /* +0x6d8 */
    MTH3D_tdstVector *p_stBoxMinPoint2;              /* +0x6dc */
    MTH3D_tdstVector *p_stBoxMaxPoint2;              /* +0x6e0 */
    MTH3D_tdstVector stBoxMin2;                      /* +0x6e4 boîte alignée courante recalculée (centre - demi-côtés)
                                                      * EN: +0x6e4 current aligned box recomputed (center -
                                                      * half-sides) */
    MTH3D_tdstVector stBoxMax2;                      /* +0x6f0 */
    MTH3D_tdstVector a8_stBoxVertices2[8];           /* +0x6fc ses huit sommets | EN: +0x6fc its eight vertices */
} COL_tdstGVForCollision;
R3_CHECK_OFFSET(COL_tdstGVForCollision, a8_stBoxVertices2, 0x6fc);
R3_CHECK_OFFSET(COL_tdstGVForCollision, p_stMatrix2, 0x24);
R3_CHECK_OFFSET(COL_tdstGVForCollision, p_stObj2, 0x50);
R3_CHECK_OFFSET(COL_tdstGVForCollision, p_stObj1, 0x6c);
R3_CHECK_OFFSET(COL_tdstGVForCollision, stT1Matrix1In2, 0x120);
R3_CHECK_OFFSET(COL_tdstGVForCollision, xScale2, 0x21c);
R3_CHECK_OFFSET(COL_tdstGVForCollision, p_stCenterPoint1, 0x23c);
R3_CHECK_OFFSET(COL_tdstGVForCollision, xNbSelectedNodes, 0x24a);
R3_CHECK_OFFSET(COL_tdstGVForCollision, p_stAlignedBoxes2, 0x6d4);

/* Obstacle de la mécanique : DNM_stMecObstacle (src/dnm/dnm_types.h)
 * EN: Mechanics obstacle: DNM_stMecObstacle (src/dnm/dnm_types.h) */

void COL_fn_vInitCollideStaticGeomObjWithStaticGeomObj(COL_tdstGVForCollision *p_stGV);
ACP_tdxBool COL_fn_bCollideStaticElementSpheresWithStaticBoundingVolumes(COL_tdstGVForCollision *p_stGV,
                                                                         ubiS32 *a_lMasks, ubiU8 bStopAtFirst);
void COL_fn_vCollideStaticElementSpheresWithStaticElementIndexedTriangles(COL_tdstGVForCollision *p_stGV);
void COL_fn_vCollideStaticElementSpheresWithStaticElementSpheres(COL_tdstGVForCollision *p_stGV);
void COL_fn_vCollideStaticElementSpheresWithStaticElementAlignedBoxes(COL_tdstGVForCollision *p_stGV);
void COL_fn_vCollideStaticElementSpheresWithStaticOctree(COL_tdstGVForCollision *p_stGV);
void COL_fn_vCollideStaticElementSpheresWithStaticElements(COL_tdstGVForCollision *p_stGV);
void COL_fn_vCollideStaticGeomObj1WithStaticGeomObj2(COL_tdstCollideObject *p_stObj1,
                                                     MAT_tdstTransformation *p_stT1Matrix1,
                                                     MAT_tdstTransformation *p_stT0Matrix1,
                                                     COL_tdstCollideObject *p_stObj2,
                                                     MAT_tdstTransformation *p_stMatrix2, void *p_vParameter,
                                                     ubiS16 xParameter, ubiU8 bTranslationOnly2,
                                                     ubiU8 ucParameter105);
ACP_tdxBool COL_fn_bDetectCollisionStaticGeomObjWithStaticGeomObj(COL_tdstBoundingSphere *p_stSphere1,
                                                                  MAT_tdstTransformation *p_stMatrix1,
                                                                  void *p_vBoundingVolume2,
                                                                  MAT_tdstTransformation *p_stMatrix2,
                                                                  ubiU8 bTranslationOnly2, ubiU8 ucUnused,
                                                                  ubiU8 bIsBox2);


#define COL_C_ulSOFlagNotPickable 0x00000001u          /* HIE ulFlags : pas de collision (supposé)
                                                        * EN: HIE ulFlags: no collision (assumed) */
#define COL_C_ulSOFlagTranslationOnly 0x00000004u      /* volume englobant sans rotation (supposé)
                                                        * EN: bounding volume without rotation (assumed) */
#define COL_C_ulSOFlagUnused8 0x00000008u              /* transmis tel quel (rôle inconnu)
                                                        * EN: passed as is (unknown role) */
#define COL_C_ulSOFlagBoxBoundingVolume 0x00000010u    /* volume englobant = boîte parallèle
                                                        * EN: bounding volume = parallel box */
#define COL_C_ulSOFlagExploreChildren 0x00000200u      /* fils explorés même hors du volume (supposé)
                                                        * EN: children explored even outside the volume (assumed) */
#define COL_C_ulSOTypesWithPhysicalObject 0x00000060u  /* ulTypeOfLinkedObject : objet physique
                                                        * EN: ulTypeOfLinkedObject: physical object */

void COL_fn_vStaticCollisionWithPartOfTreeForSector(HIE_tdstSuperObject *hCharacter, HIE_tdstSuperObject *hNode,
                                                    COL_tdstCollideObject *p_stObj, MAT_tdstTransformation *p_stT1,
                                                    MAT_tdstTransformation *p_stT0);
ubiS32 COL_lHaveITakeSThgIntoTheMug(DNM_stMecObstacle *a_stObstacles, HIE_tdstSuperObject *hCharacter,
                                    MAT_tdstTransformation *p_stT1, MAT_tdstTransformation *p_stT0);

/* ---- fonctions d'autres modules (ou de COL) pas encore recompilées ----
 * EN: ---- functions of other modules (or of COL) not yet rewritten ---- */
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucMode);
void COL_fn_vComputeBoundingSphereOfOneSphereAndOnePoint(MTH3D_tdstVector *p_stDstCenter, MTH_tdxReal *p_xDstRadius,
                                                         MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius,
                                                         MTH3D_tdstVector *p_stPoint);
void COL_fn_vComputeBoundingSphereOfTwoSpheres(MTH3D_tdstVector *p_stDstCenter, MTH_tdxReal *p_xDstRadius,
                                               MTH3D_tdstVector *p_stCenter1, MTH_tdxReal xRadius1,
                                               MTH3D_tdstVector *p_stCenter2, MTH_tdxReal xRadius2);

void MAT_fn_vInvert(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc);
void MAT_fn_vCompose(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stA, MAT_tdstTransformation *p_stB);
MTH_tdxReal MAT_fn_xGetMaxScale(MAT_tdstTransformation *p_stT);
void COL_fn_vEnlargeSphereIfNecessary(COL_tdstGVForCollision *p_stGV);
void COL_fn_vCollideStaticSphereWithStaticSphere(COL_tdstGVForCollision *p_stGV);
void COL_fn_vCollideStaticSphereWithStaticAlignedBox(COL_tdstGVForCollision *p_stGV);
void COL_fn_vCollideStaticSphereWithStaticEdge(COL_tdstGVForCollision *p_stGV, MTH3D_tdstVector *p_stEdge);
ACP_tdxBool COL_fn_bCollideStaticSphereWithStaticIndexedTriangle(COL_tdstGVForCollision *p_stGV, ubiU8 ucParam);
MTH_tdxReal COL_fn_xGetRadiusOfBoundingSphere(COL_tdstBoundingSphere *p_stSphere);
void *IPO_fn_hGetPhysicalObject(void *hIPO);
void *PO_fn_hGetCollideSet(void *hPO);
COL_tdstCollideObject *PCS_fn_hGetZdrGeoObjOfPhysicalCollSet(void *hCollSet); /* recompilée (src/pcs)
                                                                               * EN: rewritten (src/pcs) */
ACP_tdxBool CAM_fn_bSuperObjectIsACamera(HIE_tdstSuperObject *hSO);           /* recompilée (src/cam)
                                                                               * EN: rewritten (src/cam) */
void *CS_fn_hGetZdxList(ubiU8 ucType, HIE_tdstSuperObject *hCharacter);       /* recompilée (src/cs)
                                                                               * EN: rewritten (src/cs) */
HIE_tdstSuperObject *fn_h_SectInfoGetCurrentSector(void *hSectInfo);
void COL_fn_vNewStaticCollisionForCharacter(HIE_tdstSuperObject *hCharacter, HIE_tdstSuperObject *hSector,
                                            MAT_tdstTransformation *p_stT1, MAT_tdstTransformation *p_stT0);
void COL_fn_vResetNbCollidedEdges(void);

/* Fonctions recompilées (vague 4) | EN: Rewritten functions (wave 4) */
void COL_fn_vComputeBoundingSphereOfTwoSpheres(MTH3D_tdstVector *p_stCenter, MTH_tdxReal *p_xRadius,
                                               MTH3D_tdstVector *p_stCenter1, MTH_tdxReal xRadius1,
                                               MTH3D_tdstVector *p_stCenter2, MTH_tdxReal xRadius2);
void COL_fn_vComputeBoundingSphereOfOneSphereAndOnePoint(MTH3D_tdstVector *p_stCenter, MTH_tdxReal *p_xRadius,
                                                         MTH3D_tdstVector *p_stCenter1, MTH_tdxReal xRadius1,
                                                         MTH3D_tdstVector *p_stPoint);
void COL_fn_vEnlargeSphereIfNecessary(COL_tdstGVForCollision *p_stGV);

/* Vague 5 | EN: Wave 5 */
MTH3D_tdstVector *COL_fn_pGetCenterPointOfBoundingSphere(COL_tdstBoundingSphere *p_stSphere);
void COL_fn_vAddInStaticCollisionTable(MTH_tdxReal xRate, MTH3D_tdstVector *p_stTranslation, MTH3D_tdstVector *p_stContact,
                                       MTH3D_tdstVector *p_stNormal, GMT_tdstGameMaterial *hMat1,
                                       GMT_tdstGameMaterial *hMat2, ubiS16 xType1, ubiS16 xType2, void *p_vParameter,
                                       ubiS16 xParameter, MTH3D_tdstVector *p_stMove, MTH_tdxReal xRadius,
                                       MTH3D_tdstVector *p_stStart);
void COL_fn_vCollideStaticSphereWithStaticSphere(COL_tdstGVForCollision *p_stGV);
void COL_fn_vNewStaticCollisionForCharacter(HIE_tdstSuperObject *hCharacter, HIE_tdstSuperObject *hSector,
                                            MAT_tdstTransformation *p_stT1, MAT_tdstTransformation *p_stT0);
/* autres modules | EN: other modules */
void COL_fn_vStaticCollisionWithPartOfTreeForSector(HIE_tdstSuperObject *hCharacter, HIE_tdstSuperObject *hNode,
                                                    COL_tdstCollideObject *p_stObj, MAT_tdstTransformation *p_stT1,
                                                    MAT_tdstTransformation *p_stT0);

/* Vague 6 | EN: Wave 6 */
COL_tdstCollideObject *COL_fn_hTransformTableOfObjectInOneObjectForGAM(COL_tdstCollideObject *hDst,
                                                                    COL_tdstCollideObject **a_hObjects,
                                                                    ubiS16 xNbObjects);

#endif
