/*
 * geo.h — module GEO (objets géométriques).
 *
 * Disposition d'après le code (accès des fonctions) et raymap. Le template GEO_tdstGeometricObject du portage
 * Mac omet d_stListOfElements (+0x14) : tous les champs suivants y sont décalés de -4 (vérifié sur
 * GEO_vInitGeometricObject, qui écrit +0x08, +0x0c, +0x0d, +0x1c, +0x20, +0x2a, +0x48, +0x4c, +0x58).
 *
 * EN: geo.h — GEO module (geometric objects).
 *
 * Layout from the code (function accesses) and raymap. The GEO_tdstGeometricObject template of the Mac port
 * omits d_stListOfElements (+0x14): all following fields are shifted there by -4 (verified on
 * GEO_vInitGeometricObject, which writes +0x08, +0x0c, +0x0d, +0x1c, +0x20, +0x2a, +0x48, +0x4c, +0x58).
 */
#ifndef R3_GEO_H
#define R3_GEO_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"

typedef struct GLI_tdstMaterial_ *GLI_tdhMaterial;

/* Couleur RVBA en flottants (template GEO_tdstColor, confirmé par le code)
 * EN: RGBA color in floats (template GEO_tdstColor, confirmed by the code) */
typedef struct GEO_tdstColor {
    MTH_tdxReal xR;                          /* +0x00 */
    MTH_tdxReal xG;                          /* +0x04 */
    MTH_tdxReal xB;                          /* +0x08 */
    MTH_tdxReal xA;                          /* +0x0c */
} GEO_tdstColor;

typedef struct ACP_tdst2DUVValues {
    float xU;
    float xV;
} ACP_tdst2DUVValues;

typedef struct GEO_tdstTripledIndex {
    ubiS16 a3_xIndex[3];
} GEO_tdstTripledIndex;

/* Types d'éléments (d_xListOfElementsTypes) | EN: Element types (d_xListOfElementsTypes) */
#define GEO_C_xElementIndexedTriangles 1
#define GEO_C_xElementFaceMaps 2

typedef struct GEO_tdstElementIndexedTriangles {
    GLI_tdhMaterial hMaterial;                       /* +0x00 */
    ubiS16 xNbFaces;                                 /* +0x04 */
    ubiS16 xNbElementUV;                             /* +0x06 nombre de coordonnées de texture
                                                      * EN: +0x06 number of texture coordinates */
    ubiS16 xNbUVSets;                                /* +0x08 jeux d'index de texture (supposé : multitexture)
                                                      * EN: +0x08 sets of texture indices (assumed: multitexture) */
    ubiU8 aPad0a[2];
    GEO_tdstTripledIndex *d_stListOfFacesTripled;    /* +0x0c */
    GEO_tdstTripledIndex *d_stListOfFacesTripledIndexOfUV; /* +0x10 */
    MTH3D_tdstVector *d_stListOfFacesNormals;        /* +0x14 */
    ACP_tdst2DUVValues *d_stListOfUV;                /* +0x18 */
    ubiU8 aPad1c[8];
    ubiS16 *d_xIndexUsedByElement;                   /* +0x24 points de l'objet utilisés par l'élément
                                                      * EN: +0x24 points of the object used by the element */
    ubiS16 xNbIndexUsedByElement;                    /* +0x28 */
    ubiS16 xIndexOfParallelBox;                      /* +0x2a (supposé ; -1 à la création)
                                                      * EN: +0x2a (assumed; -1 at creation) */
    void *p_stDX8Data;                               /* +0x2c tampons Direct3D de l'élément (GLI_tdstDX8ElementData)
                                                      * EN: +0x2c Direct3D buffers of the element
                                                      * (GLI_tdstDX8ElementData) */
    ubiU8 ucVisibleInPortal;                         /* +0x30 */
    ubiU8 aPad31;
    ubiS16 xValue32;                                 /* +0x32 (rôle inconnu, mis à 0)
                                                      * EN: +0x32 (unknown role, set to 0) */
    ubiS16 *d_xStripPoints;                          /* +0x34 xValue32 non nul : point de chaque sommet (xValue32 ;
                                                        supposé)
                                                        EN: +0x34 xValue32 nonzero: point of each vertex (xValue32;
                                                        assumed) */
    ubiS16 *d_xStripUVs;                             /* +0x38 index de texture de chaque sommet, xNbUVSets à la suite
                                                        (supposé)
                                                        EN: +0x38 texture index of each vertex, xNbUVSets in sequence
                                                        (assumed) */
    ubiS16 xNbStripIndices;                          /* +0x3c xValue32 non nul : index de la bande de triangles
                                                        (supposé)
                                                        EN: +0x3c xValue32 nonzero: indices of the triangle strip
                                                        (assumed) */
    ubiS16 xNbStripListFaces;                        /* +0x3e faces dessinées en liste après la bande (supposé)
                                                      * EN: +0x3e faces drawn as a list after the strip (assumed) */
    ubiS16 *d_xStripIndices;                         /* +0x40 index de la bande (xNbStripIndices ; supposé)
                                                      * EN: +0x40 strip indices (xNbStripIndices; assumed) */
    ubiS16 *d_xStripListFaces;                       /* +0x44 index des faces en liste (3 par face ; supposé)
                                                      * EN: +0x44 face indices as a list (3 per face; assumed) */
    ubiU32 ulMultiTextureMode;                      /* +0x48 mode multitexture (GLI_C_ulMultiTexture…, src/gli/gli.h)
                                                     * EN: +0x48 multitexture mode (GLI_C_ulMultiTexture…,
                                                     * src/gli/gli.h) */
    ubiS32 lValue4c;                                /* +0x4c (rôle inconnu, -1 à la création)
                                                     * EN: +0x4c (unknown role, -1 at creation) */
} GEO_tdstElementIndexedTriangles;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(GEO_tdstElementIndexedTriangles) == 0x50, "GEO_tdstElementIndexedTriangles");
#endif
R3_CHECK_OFFSET(GEO_tdstElementIndexedTriangles, d_stListOfUV, 0x18);
R3_CHECK_OFFSET(GEO_tdstElementIndexedTriangles, ucVisibleInPortal, 0x30);
R3_CHECK_OFFSET(GEO_tdstElementIndexedTriangles, xNbStripIndices, 0x3c);
R3_CHECK_OFFSET(GEO_tdstElementIndexedTriangles, d_xStripListFaces, 0x44);

typedef struct GEO_tdstElementFaceMaps {
    ubiS16 xNbFaces;                                 /* +0x00 */
    ubiU8 aPad02[2];
    struct GEO_tdstFaceMapFace *d_stListOfFaces;     /* +0x04 faces (GEO_tdstFaceMapFace, src/geo/geo_int.h) */
    MTH3D_tdstVector *d_stListOfFacesNormals;        /* +0x08 */
    ubiS16 xIndexOfParallelBox;                      /* +0x0c */
} GEO_tdstElementFaceMaps;

/* Types d'éléments dont seul l'index de boîte englobante est lu (GEO_xGetParallelBoxIndexOfElement) ; les
 * sprites (type 3) : liste des sprites indexés (44 octets) et leur nombre
 * EN: Element types of which only the bounding box index is read (GEO_xGetParallelBoxIndexOfElement); sprites
 * (type 3): list of indexed sprites (44 bytes) and their count */
#define GEO_C_xElementSprites 3
#define GEO_C_xElementTMeshes 4
#define GEO_C_xElementPoints 5
#define GEO_C_xElementLines 6
#define GEO_C_xElementSpheres 7
#define GEO_C_xElementAlignedBoxes 8
#define GEO_C_xElementCones 9

typedef struct GEO_tdstElementSprites {
    void *d_stListOfSprites;                         /* +0x00 GEO_tdstIndexedSprite[], 44 octets chacun
                                                      * EN: +0x00 GEO_tdstIndexedSprite[], 44 bytes each */
    ubiS16 xNbSprites;                               /* +0x04 */
    ubiS16 xIndexOfParallelBox;                      /* +0x06 */
} GEO_tdstElementSprites;

typedef struct GEO_tdstElementTMeshes {
    ubiU8 aUnknown00[0x18];
    ubiS16 xIndexOfParallelBox;                      /* +0x18 */
} GEO_tdstElementTMeshes;

typedef struct GEO_tdstElementPoints {
    ubiU8 aUnknown00[4];
    ubiS16 *d_xListOfPoints;                         /* +0x04 index des points | EN: +0x04 point indices */
    ubiU8 aUnknown08[4];
    ubiS16 xNbPoints;                                /* +0x0c */
    ubiS16 xIndexOfParallelBox;                      /* +0x0e */
} GEO_tdstElementPoints;

/* Index des deux extrémités d'une ligne | EN: Indices of the two ends of a line */
typedef struct GEO_tdstDoubledIndex {
    ubiS16 a2_xIndex[2];
} GEO_tdstDoubledIndex;

typedef struct GEO_tdstElementLines {
    ubiU8 aUnknown00[4];
    GEO_tdstDoubledIndex *d_stListOfLines;           /* +0x04 */
    ubiU8 aUnknown08[8];
    ubiS16 xNbLines;                                 /* +0x10 */
    ubiS16 xIndexOfParallelBox;                      /* +0x12 */
} GEO_tdstElementLines;
R3_CHECK_OFFSET(GEO_tdstElementLines, xIndexOfParallelBox, 0x12);

typedef struct GEO_tdstIndexedSphere {
    MTH_tdxReal xRadius;                             /* +0x00 */
    GLI_tdhMaterial hMaterial;                       /* +0x04 */
    ubiS16 xCenterPoint;                             /* +0x08 */
} GEO_tdstIndexedSphere;

typedef struct GEO_tdstElementSpheres {
    GEO_tdstIndexedSphere *d_stListOfSpheres;        /* +0x00 */
    ubiS16 xNbSpheres;                               /* +0x04 */
    ubiS16 xIndexOfParallelBox;                      /* +0x06 */
} GEO_tdstElementSpheres;

typedef struct GEO_tdstIndexedCone {
    ubiS16 xIndexOfPoint1;                           /* +0x00 */
    ubiS16 xIndexOfPoint2;                           /* +0x02 */
    MTH_tdxReal xRadius;                             /* +0x04 */
    GLI_tdhMaterial hMaterial;                       /* +0x08 */
} GEO_tdstIndexedCone;

typedef struct GEO_tdstElementCones {
    GEO_tdstIndexedCone *d_stListOfCones;            /* +0x00 */
    ubiS16 xNbCones;                                 /* +0x04 */
    ubiS16 xIndexOfParallelBox;                      /* +0x06 */
} GEO_tdstElementCones;

typedef struct GEO_tdstIndexedAlignedBox {
    ubiS16 xMinPoint;                                /* +0x00 */
    ubiS16 xMaxPoint;                                /* +0x02 */
    GLI_tdhMaterial hMaterial;                       /* +0x04 */
} GEO_tdstIndexedAlignedBox;

typedef struct GEO_tdstElementAlignedBoxes {
    GEO_tdstIndexedAlignedBox *d_stListOfAlignedBoxes; /* +0x00 */
    ubiS16 xNbAlignedBoxes;                          /* +0x04 */
    ubiS16 xIndexOfParallelBox;                      /* +0x06 */
} GEO_tdstElementAlignedBoxes;

typedef struct GEO_tdstParallelBox {
    MTH3D_tdstVector stMinPoint;                     /* +0x00 */
    MTH3D_tdstVector stMaxPoint;                     /* +0x0c */
} GEO_tdstParallelBox;

typedef struct GEO_tdstGeometricObject {
    MTH3D_tdstVector *d_stListOfPoints;              /* +0x00 */
    MTH3D_tdstVector *d_stListOfPointsNormals;       /* +0x04 */
    void *d_dfVertexTransparency;                    /* +0x08 */
    ubiU8 bVT_Used_As_Sinus_Percent;                 /* +0x0c */
    ubiU8 bDeformable;                               /* +0x0d */
    ubiU8 aPad0e[2];
    ubiS16 *d_xListOfElementsTypes;                  /* +0x10 */
    void **d_stListOfElements;                       /* +0x14 */
    void *d_stListOfEdges;                           /* +0x18 */
    GEO_tdstParallelBox *d_stListOfParallelBoxes;    /* +0x1c */
    ubiU32 ulType;                                   /* +0x20 (octet de poids faible : mode « look at »)
                                                      * EN: +0x20 (low byte: "look at" mode) */
    ubiS16 xNbPoints;                                /* +0x24 */
    ubiS16 xNbElements;                              /* +0x26 */
    ubiS16 xNbEdges;                                 /* +0x28 */
    ubiS16 xNbParallelBoxes;                         /* +0x2a */
    MTH_tdxReal xBoundingSphereRadius;               /* +0x2c */
    MTH3D_tdstVector stBoundingSphereCenter;         /* +0x30 */
    void *p_vOutlineEdges;                           /* +0x3c arêtes du contour (GLI_tdstEdge_ de src/gli/gli.h, deux
                                                        index de points ; xNbOutlineEdges) : calculées à la demande
                                                        (gli_v7.c, GLI_M_OutlineView) ou chargées ; remises à 0 par
                                                        MOR_fn_vDeleteGeometricObject
                                                        EN: +0x3c outline edges (GLI_tdstEdge_ of src/gli/gli.h, two
                                                        point indices; xNbOutlineEdges): computed on demand
                                                        (gli_v7.c, GLI_M_OutlineView) or loaded; reset to 0 by
                                                        MOR_fn_vDeleteGeometricObject */
    ubiS16 xNbOutlineEdges;                          /* +0x40 */
    ubiU8 bOutlineOn;                                /* +0x42 (GLI_tdstGeometricObjectOutlineView) */
    ubiU8 aPad43[0x48 - 0x43];
    ubiS32 bUsedForShadowDrawing;                    /* +0x48 */
    ubiS32 bUsedForShadowCreating;                   /* +0x4c */
    void *p_stCartoonData;                           /* +0x50 */
    void *pSDC_Data;                                 /* +0x54 */
    ubiU32 ulReflectionType;                         /* +0x58 */
} GEO_tdstGeometricObject;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(GEO_tdstGeometricObject) == 0x5c, "GEO_tdstGeometricObject (taille allouée par GEO_vCreateGeometricObject)");
#endif
R3_CHECK_OFFSET(GEO_tdstGeometricObject, d_stListOfElements, 0x14);
R3_CHECK_OFFSET(GEO_tdstGeometricObject, xNbParallelBoxes, 0x2a);
R3_CHECK_OFFSET(GEO_tdstGeometricObject, bUsedForShadowDrawing, 0x48);
R3_CHECK_OFFSET(GEO_tdstGeometricObject, ulReflectionType, 0x58);
R3_CHECK_OFFSET(GEO_tdstGeometricObject, stBoundingSphereCenter, 0x30);
R3_CHECK_OFFSET(GEO_tdstGeometricObject, p_vOutlineEdges, 0x3c);
R3_CHECK_OFFSET(GEO_tdstGeometricObject, xNbOutlineEdges, 0x40);
R3_CHECK_OFFSET(GEO_tdstGeometricObject, bOutlineOn, 0x42);

typedef struct GEO_tdstFaceMapDescriptor {
    ubiU8 aPad[0x18];
    GLI_tdhMaterial hMaterial;                       /* +0x18 */
} GEO_tdstFaceMapDescriptor;

#endif
