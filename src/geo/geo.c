/*
 * geo.c — module GEO : accès aux objets géométriques et à leurs éléments (feuilles).
 * Les index d'élément, de face, de point sont des ubiS16 (étendus avec leur signe, comme dans l'original).
 * Vague 2 (en fin de fichier) : découpage (culling), création des objets et de leurs éléments, collecte des
 * objets d'un secteur. Globales : src/geo/globals.tsv et src/platform/r3_globals.tsv.
 *
 * EN: geo.c — GEO module: access to geometric objects and their elements (leaves).
 * Element, face and point indices are ubiS16 (sign-extended, as in the original).
 * Wave 2 (at the end of the file): culling, creation of objects and their elements, collection of the
 * objects of a sector. Globals: src/geo/globals.tsv and src/platform/r3_globals.tsv.
 */
#include "geo_int.h"
#include "../platform/r3_port.h"

#define GEO_M_Element(p_stObj, xElem) ((p_stObj)->d_stListOfElements[(xElem)])
#define GEO_M_Triangles(p_stObj, xElem) ((GEO_tdstElementIndexedTriangles *)GEO_M_Element(p_stObj, xElem))
#define GEO_M_Spheres(p_stObj, xElem) ((GEO_tdstElementSpheres *)GEO_M_Element(p_stObj, xElem))
#define GEO_M_Cones(p_stObj, xElem) ((GEO_tdstElementCones *)GEO_M_Element(p_stObj, xElem))

/* 0xeb920 : octet de poids faible de ulType | EN: low byte of ulType */
ACP_tdxBool GEO_bIsLookAt(GEO_tdstGeometricObject *p_stObj)
{
    return (ACP_tdxBool)p_stObj->ulType;
}

/* 0xe7b80 */
GEO_tdstParallelBox *GEO_hGetParallelBox(GEO_tdstGeometricObject *p_stObj, ubiS16 xIndex)
{
    if (xIndex < p_stObj->xNbParallelBoxes)
        return &p_stObj->d_stListOfParallelBoxes[xIndex];
    return NULL;
}

/* 0xe9d70 : agrandit la boîte [min, max] pour contenir le point (une seule borne modifiée par axe)
 * EN: enlarges the box [min, max] to contain the point (only one bound modified per axis) */
void GEO_fn_vUpdateMinMaxBoxWithPoint(MTH3D_tdstVector *p_stMin, MTH3D_tdstVector *p_stMax,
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

/* 0xea970 */
ubiS32 GEO_lGetIndexedTriangleNbFaces(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem)
{
    return GEO_M_Triangles(p_stObj, xElem)->xNbFaces;
}

/* 0xeaa80 */
void GEO_vGetFaceOfIndexedTriangles(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xFace,
                                    ubiS16 *p_xA, ubiS16 *p_xB, ubiS16 *p_xC)
{
    GEO_tdstElementIndexedTriangles *p_stTri = GEO_M_Triangles(p_stObj, xElem);

    *p_xA = p_stTri->d_stListOfFacesTripled[xFace].a3_xIndex[0];
    *p_xB = p_stTri->d_stListOfFacesTripled[xFace].a3_xIndex[1];
    *p_xC = p_stTri->d_stListOfFacesTripled[xFace].a3_xIndex[2];
}

/* 0xeab20 */
void GEO_vSetFaceOfIndexedTriangles(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xFace, ubiS16 xA,
                                    ubiS16 xB, ubiS16 xC)
{
    GEO_tdstElementIndexedTriangles *p_stTri = GEO_M_Triangles(p_stObj, xElem);

    p_stTri->d_stListOfFacesTripled[xFace].a3_xIndex[0] = xA;
    p_stTri->d_stListOfFacesTripled[xFace].a3_xIndex[1] = xB;
    p_stTri->d_stListOfFacesTripled[xFace].a3_xIndex[2] = xC;
}

/* 0xea9e0 */
void GEO_vSetIndexedUVOfFaceOfIndexedTriangles(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xFace,
                                               ubiS16 xA, ubiS16 xB, ubiS16 xC)
{
    GEO_tdstElementIndexedTriangles *p_stTri = GEO_M_Triangles(p_stObj, xElem);

    p_stTri->d_stListOfFacesTripledIndexOfUV[xFace].a3_xIndex[0] = xA;
    p_stTri->d_stListOfFacesTripledIndexOfUV[xFace].a3_xIndex[1] = xB;
    p_stTri->d_stListOfFacesTripledIndexOfUV[xFace].a3_xIndex[2] = xC;
}

/* 0xea8d0 */
void GEO_vSetUVOfIndexedTriangles(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xIndex,
                                  ACP_tdst2DUVValues *p_stUV)
{
    ACP_tdst2DUVValues *p_stDst = &GEO_M_Triangles(p_stObj, xElem)->d_stListOfUV[xIndex];

    p_stDst->xU = p_stUV->xU;
    p_stDst->xV = p_stUV->xV;
}

/* 0xea7b0 */
void GEO_vGetVisualMaterialOfIndexedTriangles(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem,
                                              GLI_tdhMaterial *p_hMaterial)
{
    *p_hMaterial = GEO_M_Triangles(p_stObj, xElem)->hMaterial;
}

/* 0xea840 */
void GEO_vSetVisualMaterialOfIndexedTriangles(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem,
                                              GLI_tdhMaterial hMaterial)
{
    GEO_M_Triangles(p_stObj, xElem)->hMaterial = hMaterial;
}

/* 0xea740 */
void GEO_vSetElementVisibleInPortalFlag(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiU8 ucFlag)
{
    GEO_M_Triangles(p_stObj, xElem)->ucVisibleInPortal = ucFlag;
}

/* 0xe7420 */
void GEO_vSetRadiusOfIndexedSphere(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xSphere,
                                   MTH_tdxReal xRadius)
{
    GEO_M_Spheres(p_stObj, xElem)->d_stListOfSpheres[xSphere].xRadius = xRadius;
}

/* 0xe7380 */
void GEO_vSetVisualMaterialOfIndexedSphere(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xSphere,
                                           GLI_tdhMaterial hMaterial)
{
    GEO_M_Spheres(p_stObj, xElem)->d_stListOfSpheres[xSphere].hMaterial = hMaterial;
}

/* 0xe74a0 */
void GEO_vSetCenterPointOfIndexedSphere(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xSphere,
                                        ubiS16 xPoint)
{
    GEO_M_Spheres(p_stObj, xElem)->d_stListOfSpheres[xSphere].xCenterPoint = xPoint;
}

/* 0xe71c0 : la liste des cônes est relue entre les deux écritures
 * EN: the cone list is reread between the two writes */
void GEO_vSetPointsOfIndexedCone(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xCone, ubiS16 xPoint1,
                                 ubiS16 xPoint2)
{
    GEO_M_Cones(p_stObj, xElem)->d_stListOfCones[xCone].xIndexOfPoint1 = xPoint1;
    GEO_M_Cones(p_stObj, xElem)->d_stListOfCones[xCone].xIndexOfPoint2 = xPoint2;
}

/* 0xe7140 */
void GEO_vSetRadiusOfIndexedCone(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xCone,
                                 MTH_tdxReal xRadius)
{
    GEO_M_Cones(p_stObj, xElem)->d_stListOfCones[xCone].xRadius = xRadius;
}

/* 0xe70a0 */
void GEO_vSetVisualMaterialOfIndexedCone(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xCone,
                                         GLI_tdhMaterial hMaterial)
{
    GEO_M_Cones(p_stObj, xElem)->d_stListOfCones[xCone].hMaterial = hMaterial;
}

/* 0xe8220 */
void GEO_vGetPointOfObject(GEO_tdstGeometricObject *p_stObj, MTH3D_tdstVector *p_stPoint, ubiS16 xIndex)
{
    MTH3D_tdstVector *p_stSrc = &p_stObj->d_stListOfPoints[xIndex];

    p_stPoint->xX = p_stSrc->xX;
    p_stPoint->xY = p_stSrc->xY;
    p_stPoint->xZ = p_stSrc->xZ;
}

/* 0xe82b0 */
void GEO_vSetPointOfObject(GEO_tdstGeometricObject *p_stObj, MTH3D_tdstVector *p_stPoint, ubiS16 xIndex)
{
    MTH3D_tdstVector *p_stDst = &p_stObj->d_stListOfPoints[xIndex];

    p_stDst->xX = p_stPoint->xX;
    p_stDst->xY = p_stPoint->xY;
    p_stDst->xZ = p_stPoint->xZ;
}

/* Copie d'un vecteur mot à mot. La liste est passée comme expression et donc relue avant chaque mot, comme
 * dans l'original (ça ne compte que si la destination recouvre l'élément).
 * EN: Word-for-word copy of a vector. The list is passed as an expression and therefore reread before each word,
 * as in the original (it only matters if the destination overlaps the element). */
#define GEO_M_CopyVectorWords(p_stDst, a_stList, xIndex)          \
    do {                                                           \
        R3_CopyWord(&(p_stDst)->xX, &(a_stList)[xIndex].xX);       \
        R3_CopyWord(&(p_stDst)->xY, &(a_stList)[xIndex].xY);       \
        R3_CopyWord(&(p_stDst)->xZ, &(a_stList)[xIndex].xZ);       \
    } while (0)

/* 0xe7fe0 : normale d'une face de l'élément ; (0, 0, 0) si l'élément n'a pas de normales par face.
 * La destination est mise à zéro avant la lecture du type (elle pourrait recouvrir la liste des types).
 * EN: normal of a face of the element; (0, 0, 0) if the element has no per-face normals. The destination is set
 * to zero before reading the type (it could overlap the type list). */
void GEO_vGetNormalOfGeometricObjectElement(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xFace,
                                            MTH3D_tdstVector *p_stNormal)
{
    ubiS16 xType;

    p_stNormal->xX = 0.0f;
    p_stNormal->xY = 0.0f;
    p_stNormal->xZ = 0.0f;
    xType = p_stObj->d_xListOfElementsTypes[xElem];
    if (xType == GEO_C_xElementFaceMaps) {
        GEO_tdstElementFaceMaps *p_stFaceMaps = (GEO_tdstElementFaceMaps *)GEO_M_Element(p_stObj, xElem);
        GEO_M_CopyVectorWords(p_stNormal, p_stFaceMaps->d_stListOfFacesNormals, xFace);
    } else if (xType == GEO_C_xElementIndexedTriangles) {
        GEO_tdstElementIndexedTriangles *p_stTriangles = GEO_M_Triangles(p_stObj, xElem);
        GEO_M_CopyVectorWords(p_stNormal, p_stTriangles->d_stListOfFacesNormals, xFace);
    }
}

/* 0xe8550 : le deuxième paramètre (nombre de points) n'est pas utilisé
 * EN: the second parameter (number of points) is not used */
void GEO_vInitGeometricObject(GEO_tdstGeometricObject *p_stObj, ubiS16 xNbPoints, ubiS16 xNbElements)
{
    ubiS16 i;

    for (i = 0; i < xNbElements; i++)
        p_stObj->d_xListOfElementsTypes[i] = 0;
    p_stObj->xNbParallelBoxes = 0;
    p_stObj->d_stListOfParallelBoxes = NULL;
    p_stObj->ulType = 0;
    p_stObj->d_dfVertexTransparency = NULL;
    p_stObj->bVT_Used_As_Sinus_Percent = 0;
    p_stObj->bDeformable = 0;
    p_stObj->bUsedForShadowDrawing = 1;
    p_stObj->bUsedForShadowCreating = 1;
    p_stObj->ulReflectionType = 0;
}

/* 0xe91c0 : normale non normalisée du triangle (A, B, C) = (B - A) ^ (C - A), avec les fmsubs de l'original.
 * L'original ne renvoie pas de valeur explicite : f1 contient la composante Y à la sortie ; on la renvoie
 * pour garder le même état.
 * EN: unnormalized normal of triangle (A, B, C) = (B - A) ^ (C - A), with the original's fmsubs. The original
 * does not return an explicit value: f1 contains the Y component on exit; we return it to keep the same
 * state. */
MTH_tdxReal GEO_xComputeNormalWeightedBySurf(MTH3D_tdstVector *p_stNormal, MTH3D_tdstVector *p_stA,
                                             MTH3D_tdstVector *p_stB, MTH3D_tdstVector *p_stC)
{
    MTH_tdxReal xUX = p_stB->xX - p_stA->xX, xUY = p_stB->xY - p_stA->xY, xUZ = p_stB->xZ - p_stA->xZ;
    MTH_tdxReal xVX = p_stC->xX - p_stA->xX, xVY = p_stC->xY - p_stA->xY, xVZ = p_stC->xZ - p_stA->xZ;
    MTH_tdxReal xX = R3_FMS(xUY, xVZ, xUZ * xVY);
    MTH_tdxReal xY = R3_FMS(xUZ, xVX, xUX * xVZ);
    MTH_tdxReal xZ = R3_FMS(xUX, xVY, xUY * xVX);

    p_stNormal->xX = xX;
    p_stNormal->xY = xY;
    p_stNormal->xZ = xZ;
    return xY;
}

/* 0xeac30 */
void GEO_xGetFaceMapDescriptorVisualMaterial(GEO_tdstFaceMapDescriptor *p_stFMD, GLI_tdhMaterial *p_hMaterial)
{
    *p_hMaterial = p_stFMD->hMaterial;
}

/* ==== Vague 2 ==== | EN: ==== Wave 2 ==== */

extern MTH_tdxReal GEO_g_xZFarTransparencyZone;
extern MTH_tdxReal GEO_g_xZFarTransparencyInvZone;
extern MTH_tdxReal GEO_g_xZFarTransparencyLevel;
extern MTH_tdxReal GEO_g_xZFar;
extern MTH3D_tdstVector GEO_g_stCullingCameraPosition;
extern MTH3D_tdstVector GEO_g_stCullingCameraDirection;
extern MTH3D_tdstVector GEO_g_stCullingPlaneNormal3;
extern MTH3D_tdstVector GEO_g_stCullingPlaneNormal2;
extern MTH3D_tdstVector GEO_g_stCullingPlaneNormal0;
extern MTH3D_tdstVector GEO_g_stCullingPlaneNormal1;
extern ubiU8 GEO_g_ucErmModuleId;
extern GLI_tdhMaterial GEO_g_hBoundingVolumeMaterial;

/* Bits du masque de découpage : plans latéraux, plan proche, plan lointain (bit à 1 : entièrement du bon
 * côté, plus besoin de tester), et 64 toujours mis par les fonctions de découpage
 * EN: Bits of the culling mask: side planes, near plane, far plane (bit at 1: entirely on the right side, no
 * need to test any more), and 64 always set by the culling functions */
#define GEO_C_lCullPlane0 1
#define GEO_C_lCullPlane1 2
#define GEO_C_lCullPlane2 4
#define GEO_C_lCullPlane3 8
#define GEO_C_lCullNear 16
#define GEO_C_lCullFar 32
#define GEO_C_lCullDone 64

/* Types d'éléments : src/geo/geo.h | EN: Element types: src/geo/geo.h */

#define GEO_C_ucMemoryChannel 0
#define GEO_C_xMaxReal 0x1.fffff0p+127f /* 3.40282e38 (bits 0x7f7ffff8 : un peu moins que FLT_MAX)
                                         * EN: 3.40282e38 (bits 0x7f7ffff8: a little less than FLT_MAX) */
#define GEO_C_xScrollingFrameRate 60.0f  /* vitesse de défilement des textures : par trame -> par seconde
                                          * EN: texture scrolling speed: per frame -> per second */

/* Le plan lointain vaut 0 (aux signes près) : pas de plan lointain
 * EN: The far plane is 0 (up to signs): no far plane */
static ACP_tdxBool GEO_fn_bNoZFar(MTH_tdxReal xZFar)
{
    return (R3_FloatBits(xZFar) & 0x7FFFFFFFu) == 0;
}

/* Plus petite et plus grande projection sur n de la boîte [A, B] (coins relatifs à la caméra) : par axe,
 * min/max des deux produits par fsel ((t >= 0) ? … : …, un NaN prend la seconde branche), puis
 * z + (x + y)
 * EN: Smallest and largest projection on n of box [A, B] (corners relative to the camera): per axis, min/max of
 * the two products by fsel ((t >= 0) ? … : …, a NaN takes the second branch), then z + (x + y) */
static MTH_tdxReal GEO_fn_xBoxMinProjection(const MTH3D_tdstVector *p_stA, const MTH3D_tdstVector *p_stB,
                                            const MTH3D_tdstVector *p_stN)
{
    MTH_tdxReal xAX = p_stA->xX * p_stN->xX, xBX = p_stB->xX * p_stN->xX;
    MTH_tdxReal xAY = p_stA->xY * p_stN->xY, xBY = p_stB->xY * p_stN->xY;
    MTH_tdxReal xAZ = p_stA->xZ * p_stN->xZ, xBZ = p_stB->xZ * p_stN->xZ;
    MTH_tdxReal xMinX = (xAX - xBX >= 0.0f) ? xBX : xAX;
    MTH_tdxReal xMinY = (xAY - xBY >= 0.0f) ? xBY : xAY;
    MTH_tdxReal xMinZ = (xAZ - xBZ >= 0.0f) ? xBZ : xAZ;

    return xMinZ + (xMinX + xMinY);
}

static MTH_tdxReal GEO_fn_xBoxMaxProjection(const MTH3D_tdstVector *p_stA, const MTH3D_tdstVector *p_stB,
                                            const MTH3D_tdstVector *p_stN)
{
    MTH_tdxReal xAX = p_stA->xX * p_stN->xX, xBX = p_stB->xX * p_stN->xX;
    MTH_tdxReal xAY = p_stA->xY * p_stN->xY, xBY = p_stB->xY * p_stN->xY;
    MTH_tdxReal xAZ = p_stA->xZ * p_stN->xZ, xBZ = p_stB->xZ * p_stN->xZ;
    MTH_tdxReal xMaxX = (xBX - xAX >= 0.0f) ? xBX : xAX;
    MTH_tdxReal xMaxY = (xBY - xAY >= 0.0f) ? xBY : xAY;
    MTH_tdxReal xMaxZ = (xBZ - xAZ >= 0.0f) ? xBZ : xAZ;

    return xMaxZ + (xMaxX + xMaxY);
}

/* Plan latéral de la boîte : 0 si elle est entièrement dehors, sinon le masque (avec le bit si elle est
 * entièrement dedans)
 * EN: Side plane of the box: 0 if it is entirely outside, otherwise the mask (with the bit if it is entirely
 * inside) */
static ubiS32 GEO_fn_lCullBoxPlane(ubiS32 lMask, ubiS32 lBit, const MTH3D_tdstVector *p_stA,
                                   const MTH3D_tdstVector *p_stB, const MTH3D_tdstVector *p_stNormal,
                                   MTH_tdxReal xDistance)
{
    if (GEO_fn_xBoxMinProjection(p_stA, p_stB, p_stNormal) > xDistance)
        return 0;
    if (GEO_fn_xBoxMaxProjection(p_stA, p_stB, p_stNormal) < xDistance)
        lMask |= lBit;
    return lMask;
}

/* 0xe6430 : découpage d'une boîte alignée (repère monde) par la pyramide de vue ; 0 si elle est invisible,
 * sinon le masque enrichi. Met à jour le niveau de transparence du plan lointain.
 * EN: culling of an aligned box (world frame) by the view pyramid; 0 if it is invisible, otherwise the enriched
 * mask. Updates the transparency level of the far plane. */
ubiS32 GEO_lCullingBox(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stMin, MTH3D_tdstVector *p_stMax,
                       ubiS32 lMask)
{
    GEO_tdstCullingCamera *p_stCam;
    MTH3D_tdstVector stA, stB;
    MTH_tdxReal xMaxDepth = 0.0f;
    ACP_tdxBool bDepthComputed = 0;

    lMask |= GEO_C_lCullDone;
    stA.xX = p_stMin->xX - GEO_g_stCullingCameraPosition.xX;
    stB.xX = p_stMax->xX - GEO_g_stCullingCameraPosition.xX;
    stA.xY = p_stMin->xY - GEO_g_stCullingCameraPosition.xY;
    stB.xY = p_stMax->xY - GEO_g_stCullingCameraPosition.xY;
    stA.xZ = p_stMin->xZ - GEO_g_stCullingCameraPosition.xZ;
    stB.xZ = p_stMax->xZ - GEO_g_stCullingCameraPosition.xZ;
    p_stCam = GEO_M_Camera(p_stVpt);

    if (!(lMask & GEO_C_lCullNear)) {
        MTH_tdxReal xNegNear = -p_stCam->xNear;

        if (GEO_fn_xBoxMinProjection(&stA, &stB, &GEO_g_stCullingCameraDirection) > xNegNear)
            return 0;
        xMaxDepth = GEO_fn_xBoxMaxProjection(&stA, &stB, &GEO_g_stCullingCameraDirection);
        if (xMaxDepth < xNegNear)
            lMask |= GEO_C_lCullNear;
        bDepthComputed = 1;
    }

    if (!(lMask & GEO_C_lCullFar)) {
        MTH_tdxReal xZFar = GEO_g_xZFar;

        if (GEO_fn_bNoZFar(xZFar)) {
            lMask |= GEO_C_lCullFar;
            GEO_g_xZFarTransparencyLevel = 1.0f;
        } else {
            MTH_tdxReal xDepth, xZoneStart;

            if (!bDepthComputed)
                xMaxDepth = GEO_fn_xBoxMaxProjection(&stA, &stB, &GEO_g_stCullingCameraDirection);
            xDepth = -xMaxDepth;
            if (xDepth > xZFar)
                return 0;
            xZoneStart = xZFar - GEO_g_xZFarTransparencyZone;
            GEO_g_xZFarTransparencyLevel = xZoneStart; /* écrit tel quel avant le vrai niveau
                                                        * EN: written as is before the real level */
            if (xDepth > xZoneStart) {
                GEO_g_xZFarTransparencyLevel = -R3_FMS(GEO_g_xZFarTransparencyInvZone, xDepth - xZoneStart, 1.0f);
            } else {
                lMask |= GEO_C_lCullFar;
                GEO_g_xZFarTransparencyLevel = 1.0f;
            }
        }
    } else {
        GEO_g_xZFarTransparencyLevel = 1.0f;
    }

    if (!(lMask & GEO_C_lCullPlane0)) {
        lMask = GEO_fn_lCullBoxPlane(lMask, GEO_C_lCullPlane0, &stA, &stB, &GEO_g_stCullingPlaneNormal1,
                                     p_stCam->a_stPlanes[0].xDistance);
        if (lMask == 0)
            return 0;
    }
    if (!(lMask & GEO_C_lCullPlane1)) {
        lMask = GEO_fn_lCullBoxPlane(lMask, GEO_C_lCullPlane1, &stA, &stB, &GEO_g_stCullingPlaneNormal0,
                                     p_stCam->a_stPlanes[1].xDistance);
        if (lMask == 0)
            return 0;
    }
    if (!(lMask & GEO_C_lCullPlane2)) {
        lMask = GEO_fn_lCullBoxPlane(lMask, GEO_C_lCullPlane2, &stA, &stB, &GEO_g_stCullingPlaneNormal2,
                                     p_stCam->a_stPlanes[2].xDistance);
        if (lMask == 0)
            return 0;
    }
    if (!(lMask & GEO_C_lCullPlane3)) {
        lMask = GEO_fn_lCullBoxPlane(lMask, GEO_C_lCullPlane3, &stA, &stB, &GEO_g_stCullingPlaneNormal3,
                                     p_stCam->a_stPlanes[3].xDistance);
        if (lMask == 0)
            return 0;
    }
    return lMask;
}

/* Plan latéral de la sphère (centre en repère caméra) | EN: Side plane of the sphere (center in camera frame) */
static ubiS32 GEO_fn_lCullSpherePlane(ubiS32 lMask, ubiS32 lBit, const MTH3D_tdstVector *p_stCenter,
                                      MTH_tdxReal xRadius, const MTH3D_tdstVector *p_stNormal,
                                      MTH_tdxReal xDistance)
{
    MTH_tdxReal xDot = R3_FMA(p_stCenter->xZ, p_stNormal->xZ,
                              R3_FMA(p_stCenter->xX, p_stNormal->xX, p_stCenter->xY * p_stNormal->xY));

    if (xDot > xRadius + xDistance)
        return 0;
    if (xDot < xDistance - xRadius)
        lMask |= lBit;
    return lMask;
}

/* 0xe6b20 : découpage d'une sphère (centre transformé par p_stMatrix vers le repère caméra ; rayon agrandi
 * par la plus grande échelle si la matrice en a une) ; 0 si invisible, sinon le masque enrichi
 * EN: culling of a sphere (center transformed by p_stMatrix into the camera frame; radius enlarged by the
 * largest scale if the matrix has one); 0 if invisible, otherwise the enriched mask */
ubiS32 GEO_lMainCullingSphere(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stCenter,
                              MTH_tdxReal xRadius, MAT_tdstTransformation *p_stMatrix,
                              MAT_tdstTransformation *p_stUnused, ubiS32 lMask)
{
    GEO_tdstCullingCamera *p_stCam;
    MTH3D_tdstVector stCenter;
    MTH_tdxReal xNearestDepth = 0.0f;
    ubiS32 eType = p_stMatrix->eType;
    (void)p_stUnused;

    /* zoom, échelle, rotation + zoom, rotation + échelle, rotation + échelle quelconque
     * EN: zoom, scale, rotation + zoom, rotation + scale, rotation + arbitrary scale */
    if (eType == MAT_C_ucZoom || eType == MAT_C_ucScale || eType == MAT_C_ucRotationZoom
        || eType == MAT_C_ucRotationScale || eType == MAT_C_ucRotationScaleComplex)
        xRadius = xRadius * MAT_fn_xGetMaxScale(p_stMatrix);
    p_stCam = GEO_M_Camera(p_stVpt);
    MAT_fn_vApplyOnVertex(&stCenter, p_stMatrix, p_stCenter);
    lMask |= GEO_C_lCullDone;

    if (!(lMask & GEO_C_lCullNear)) {
        MTH_tdxReal xNear = p_stCam->xNear;

        if (stCenter.xZ + xRadius < xNear)
            return 0;
        xNearestDepth = stCenter.xZ - xRadius;
        if (xNearestDepth > xNear)
            lMask |= GEO_C_lCullNear;
    }

    if (!(lMask & GEO_C_lCullFar)) {
        MTH_tdxReal xZFar = GEO_g_xZFar;

        if (GEO_fn_bNoZFar(xZFar)) {
            lMask |= GEO_C_lCullFar;
            GEO_g_xZFarTransparencyLevel = 1.0f;
        } else if (xNearestDepth > xZFar) {
            GEO_g_xZFarTransparencyLevel = 0.0f;
            return 0;
        } else if (xNearestDepth > xZFar - GEO_g_xZFarTransparencyZone) {
            MTH_tdxReal xZone = GEO_g_xZFarTransparencyZone;

            GEO_g_xZFarTransparencyLevel =
                -R3_FMS(GEO_g_xZFarTransparencyInvZone, xZone + ((stCenter.xZ - xRadius) - xZFar), 1.0f);
        } else {
            lMask |= GEO_C_lCullFar;
            GEO_g_xZFarTransparencyLevel = 1.0f;
        }
    } else {
        GEO_g_xZFarTransparencyLevel = 1.0f;
    }

    /* tel quel : les deux premiers tests croisent normale et distance des plans 0 et 1
     * EN: as is: the first two tests cross normal and distance of planes 0 and 1 */
    if (!(lMask & GEO_C_lCullPlane0)) {
        lMask = GEO_fn_lCullSpherePlane(lMask, GEO_C_lCullPlane0, &stCenter, xRadius,
                                        &p_stCam->a_stPlanes[1].stNormal, p_stCam->a_stPlanes[0].xDistance);
        if (lMask == 0)
            return 0;
    }
    if (!(lMask & GEO_C_lCullPlane1)) {
        lMask = GEO_fn_lCullSpherePlane(lMask, GEO_C_lCullPlane1, &stCenter, xRadius,
                                        &p_stCam->a_stPlanes[0].stNormal, p_stCam->a_stPlanes[1].xDistance);
        if (lMask == 0)
            return 0;
    }
    if (!(lMask & GEO_C_lCullPlane2)) {
        lMask = GEO_fn_lCullSpherePlane(lMask, GEO_C_lCullPlane2, &stCenter, xRadius,
                                        &p_stCam->a_stPlanes[2].stNormal, p_stCam->a_stPlanes[2].xDistance);
        if (lMask == 0)
            return 0;
    }
    if (!(lMask & GEO_C_lCullPlane3)) {
        lMask = GEO_fn_lCullSpherePlane(lMask, GEO_C_lCullPlane3, &stCenter, xRadius,
                                        &p_stCam->a_stPlanes[3].stNormal, p_stCam->a_stPlanes[3].xDistance);
        if (lMask == 0)
            return 0;
    }
    return lMask;
}

/* 0xe68e0 : sphère dans le repère de la matrice courante de la hiérarchie
 * EN: sphere in the frame of the current matrix of the hierarchy */
ubiS32 GEO_lCullingSphereNoMMM(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stCenter,
                               MTH_tdxReal xRadius, MAT_tdstTransformation *p_stMatrix, ubiS32 lMask)
{
    return GEO_lMainCullingSphere(p_stVpt, p_stCenter, xRadius,
                                  (MAT_tdstTransformation *)HIE_hRetrieveCurrentMatrix(), p_stMatrix, lMask);
}

/* 0xea5b0 : sphère dans le repère p_stMatrix (composé avec la matrice de la caméra)
 * EN: sphere in frame p_stMatrix (composed with the camera matrix) */
ubiS32 GEO_lCullingSphere(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius,
                          MAT_tdstTransformation *p_stMatrix, ubiS32 lMask)
{
    MAT_tdstTransformation stCamMatrix;

    MAT_fn_vCompose(&stCamMatrix, &GEO_M_Camera(p_stVpt)->stMatrix, p_stMatrix);
    return GEO_lMainCullingSphere(p_stVpt, p_stCenter, xRadius, &stCamMatrix, p_stMatrix, lMask);
}

/* 0xe69e0 : position, direction et normales des plans de la caméra en repère monde (pour GEO_lCullingBox),
 * et distance du plan lointain
 * EN: position, direction and plane normals of the camera in world frame (for GEO_lCullingBox), and far plane
 * distance */
void GEO_fn_vComputeCameraParametersForCulling(GLD_tdstViewportAttributes *p_stVpt, MTH_tdxReal xZFar)
{
    GEO_tdstCullingCamera *p_stCam = GEO_M_Camera(p_stVpt);
    MAT_tdstTransformation stInvCam;

    MAT_fn_vInvertRotation(&stInvCam, &p_stCam->stMatrix);
    /* la position sert d'abord d'axe de visée (0, 0, -1) en repère caméra
     * EN: the position first serves as the view axis (0, 0, -1) in camera frame */
    GEO_g_stCullingCameraPosition.xX = 0.0f;
    GEO_g_stCullingCameraPosition.xY = 0.0f;
    GEO_g_stCullingCameraPosition.xZ = -1.0f;
    MAT_fn_vApplyOnVector(&GEO_g_stCullingCameraDirection, &stInvCam, &GEO_g_stCullingCameraPosition);
    R3_CopyWord(&GEO_g_stCullingCameraPosition.xX, &stInvCam.stTransformMatrix.stCol_3.xX);
    R3_CopyWord(&GEO_g_stCullingCameraPosition.xY, &stInvCam.stTransformMatrix.stCol_3.xY);
    R3_CopyWord(&GEO_g_stCullingCameraPosition.xZ, &stInvCam.stTransformMatrix.stCol_3.xZ);
    MAT_fn_vApplyOnVector(&GEO_g_stCullingPlaneNormal1, &stInvCam, &p_stCam->a_stPlanes[1].stNormal);
    MAT_fn_vApplyOnVector(&GEO_g_stCullingPlaneNormal0, &stInvCam, &p_stCam->a_stPlanes[0].stNormal);
    MAT_fn_vApplyOnVector(&GEO_g_stCullingPlaneNormal2, &stInvCam, &p_stCam->a_stPlanes[2].stNormal);
    MAT_fn_vApplyOnVector(&GEO_g_stCullingPlaneNormal3, &stInvCam, &p_stCam->a_stPlanes[3].stNormal);
    GEO_g_xZFar = xZFar;
}

/* Premier élément libre (type 0) de l'objet ; xNbElements s'il n'y en a pas
 * EN: First free element (type 0) of the object; xNbElements if there is none */
static ubiS16 GEO_fn_xFindFreeElement(GEO_tdstGeometricObject *p_stObj)
{
    ubiS16 xNbElements = p_stObj->xNbElements;
    ubiS16 xElem;

    for (xElem = 0; xElem < xNbElements; xElem++)
        if (p_stObj->d_xListOfElementsTypes[xElem] == 0)
            break;
    return xElem;
}

/* 0xe7250 : nouvel élément « cônes » dans le premier élément libre (rien s'il n'y en a pas)
 * EN: new "cones" element in the first free element (nothing if there is none) */
void GEO_vCreateElementCones(GEO_tdstGeometricObject *p_stObj, ubiS16 *p_xElem, ubiS16 xNbCones)
{
    ubiS16 xElem = GEO_fn_xFindFreeElement(p_stObj);
    GEO_tdstElementCones *p_stCones;

    if (xElem == p_stObj->xNbElements)
        return;
    p_stObj->d_xListOfElementsTypes[xElem] = GEO_C_xElementCones;
    *p_xElem = xElem;
    p_stCones = (GEO_tdstElementCones *)HMU_fn_p_vMalloc(sizeof(*p_stCones), GEO_C_ucMemoryChannel);
    p_stCones->d_stListOfCones = (GEO_tdstIndexedCone *)HMU_fn_p_vMalloc(
        (ubiU32)(xNbCones * (ubiS32)sizeof(GEO_tdstIndexedCone)), GEO_C_ucMemoryChannel);
    p_stCones->xNbCones = xNbCones;
    p_stCones->xIndexOfParallelBox = -1;
    p_stObj->d_stListOfElements[xElem] = p_stCones;
}

/* 0xe7520 : nouvel élément « sphères » dans le premier élément libre (rien s'il n'y en a pas)
 * EN: new "spheres" element in the first free element (nothing if there is none) */
void GEO_vCreateElementSpheres(GEO_tdstGeometricObject *p_stObj, ubiS16 *p_xElem, ubiS16 xNbSpheres)
{
    ubiS16 xElem = GEO_fn_xFindFreeElement(p_stObj);
    GEO_tdstElementSpheres *p_stSpheres;

    if (xElem == p_stObj->xNbElements)
        return;
    p_stObj->d_xListOfElementsTypes[xElem] = GEO_C_xElementSpheres;
    *p_xElem = xElem;
    p_stSpheres = (GEO_tdstElementSpheres *)HMU_fn_p_vMalloc(sizeof(*p_stSpheres), GEO_C_ucMemoryChannel);
    p_stSpheres->d_stListOfSpheres = (GEO_tdstIndexedSphere *)HMU_fn_p_vMalloc(
        (ubiU32)(xNbSpheres * (ubiS32)sizeof(GEO_tdstIndexedSphere)), GEO_C_ucMemoryChannel);
    p_stSpheres->xNbSpheres = xNbSpheres;
    p_stSpheres->xIndexOfParallelBox = -1;
    p_stObj->d_stListOfElements[xElem] = p_stSpheres;
}

/* Erreur « élément sans face » signalée au gestionnaire d'erreurs
 * EN: "Element without face" error reported to the error manager */
#define GEO_C_uwErmModule 4       /* supposé : numéro du module GEO | EN: assumed: GEO module number */
#define GEO_C_ulErrNoFace 9

/* 0xe7650 : alloue un élément « triangles indexés » (sans face : listes nulles et erreur signalée)
 * EN: allocates an "indexed triangles" element (without faces: null lists and error reported) */
GEO_tdstElementIndexedTriangles *GEO_p_stAllocElementIndexedTriangles(ubiS16 xNbFaces, ubiS16 xNbElementUV,
                                                                      ubiS16 xNbUVSets)
{
    GEO_tdstElementIndexedTriangles *p_stTri =
        (GEO_tdstElementIndexedTriangles *)HMU_fn_p_vMalloc(sizeof(*p_stTri), GEO_C_ucMemoryChannel);

    if (xNbFaces != 0) {
        ubiS32 lFacesSize = xNbFaces * (ubiS32)sizeof(GEO_tdstTripledIndex);

        p_stTri->d_stListOfFacesTripled =
            (GEO_tdstTripledIndex *)HMU_fn_p_vMalloc((ubiU32)lFacesSize, GEO_C_ucMemoryChannel);
        if (xNbUVSets != 0)
            p_stTri->d_stListOfFacesTripledIndexOfUV =
                (GEO_tdstTripledIndex *)HMU_fn_p_vMalloc((ubiU32)(xNbUVSets * lFacesSize), GEO_C_ucMemoryChannel);
        else
            p_stTri->d_stListOfFacesTripledIndexOfUV = NULL;
        p_stTri->d_stListOfFacesNormals = (MTH3D_tdstVector *)HMU_fn_p_vMalloc(
            (ubiU32)(xNbFaces * (ubiS32)sizeof(MTH3D_tdstVector)), GEO_C_ucMemoryChannel);
    } else {
        p_stTri->d_stListOfFacesTripled = NULL;
        p_stTri->d_stListOfFacesTripledIndexOfUV = NULL;
        p_stTri->d_stListOfFacesNormals = NULL;
        Erm_fn_ClearLastError(0);
        Erm_fn_v_UpdateLastError(GEO_C_uwErmModule, GEO_g_ucErmModuleId, 0, GEO_C_ulErrNoFace, -1, 255, 255, NULL);
    }
    if (xNbElementUV != 0)
        p_stTri->d_stListOfUV = (ACP_tdst2DUVValues *)HMU_fn_p_vMalloc(
            (ubiU32)(xNbElementUV * (ubiS32)sizeof(ACP_tdst2DUVValues)), GEO_C_ucMemoryChannel);
    else
        p_stTri->d_stListOfUV = NULL;
    p_stTri->xNbElementUV = xNbElementUV;
    p_stTri->xNbUVSets = xNbUVSets;
    p_stTri->xNbFaces = xNbFaces;
    p_stTri->xNbIndexUsedByElement = 0;
    p_stTri->d_xIndexUsedByElement = NULL;
    p_stTri->xIndexOfParallelBox = -1;
    p_stTri->ucVisibleInPortal = 1;
    p_stTri->xValue32 = 0;
    p_stTri->lValue4c = -1;
    return p_stTri;
}

/* 0xe77d0 : nouvel élément « triangles indexés » dans le premier élément libre (rien s'il n'y en a pas)
 * EN: new "indexed triangles" element in the first free element (nothing if there is none) */
void GEO_vCreateElementIndexedTriangles(GEO_tdstGeometricObject *p_stObj, ubiS16 *p_xElem, ubiS16 xNbFaces,
                                        ubiS16 xNbElementUV, ubiS16 xNbUVSets)
{
    ubiS16 xElem = GEO_fn_xFindFreeElement(p_stObj);

    if (xElem == p_stObj->xNbElements)
        return;
    p_stObj->d_xListOfElementsTypes[xElem] = GEO_C_xElementIndexedTriangles;
    *p_xElem = xElem;
    p_stObj->d_stListOfElements[xElem] = GEO_p_stAllocElementIndexedTriangles(xNbFaces, xNbElementUV, xNbUVSets);
}

/* 0xe7950 : initialise (une fois) le canal d'erreurs du module ; canal de mémoire GLI remis à 255.
 * L'original ne renvoie rien malgré son nom.
 * EN: initializes (once) the module's error channel; GLI memory channel reset to 255. The original returns
 * nothing despite its name. */
void GEO_xInitGEOError(void)
{
    if (GEO_g_ucErmModuleId == 255)
        GEO_g_ucErmModuleId = Erm_fn_ucInitErrMsg();
    GLI_vSignalCurrentMemoryChannel(255);
}

/* 0xe7bf0 : fixe le nombre de boîtes parallèles et, si la liste n'existe pas, l'alloue (boîtes vides :
 * min = +max, max = -max)
 * EN: sets the number of parallel boxes and, if the list does not exist, allocates it (empty boxes: min = +max,
 * max = -max) */
void GEO_vCreateObjectListOfParallelBox(GEO_tdstGeometricObject *p_stObj, ubiS16 xNbBoxes)
{
    ubiS16 i;

    p_stObj->xNbParallelBoxes = xNbBoxes;
    if (xNbBoxes == 0 || p_stObj->d_stListOfParallelBoxes != NULL)
        return;
    p_stObj->d_stListOfParallelBoxes = (GEO_tdstParallelBox *)HMU_fn_p_vMalloc(
        (ubiU32)(xNbBoxes * (ubiS32)sizeof(GEO_tdstParallelBox)), GEO_C_ucMemoryChannel);
    for (i = 0; i < p_stObj->xNbParallelBoxes; i++) {
        p_stObj->d_stListOfParallelBoxes[i].stMinPoint.xX = GEO_C_xMaxReal;
        p_stObj->d_stListOfParallelBoxes[i].stMinPoint.xY = GEO_C_xMaxReal;
        p_stObj->d_stListOfParallelBoxes[i].stMinPoint.xZ = GEO_C_xMaxReal;
        p_stObj->d_stListOfParallelBoxes[i].stMaxPoint.xX = -GEO_C_xMaxReal;
        p_stObj->d_stListOfParallelBoxes[i].stMaxPoint.xY = -GEO_C_xMaxReal;
        p_stObj->d_stListOfParallelBoxes[i].stMaxPoint.xZ = -GEO_C_xMaxReal;
    }
}

/* 0xe7d10 : vitesse de surface d'une face (défilement de texture du matériau ramené dans l'espace par le
 * repère (dU, dV) de la face, par seconde) ; 1 si la face défile, 0 sinon (vitesse nulle)
 * EN: surface speed of a face (texture scrolling of the material brought into space by the (dU, dV) frame of the
 * face, per second); 1 if the face scrolls, 0 otherwise (zero speed) */
ubiS32 GEO_vGetFaceSurfaceSpeed(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xFace,
                                MTH3D_tdstVector *p_stSpeed, ubiS32 lStage)
{
    GEO_tdstElementIndexedTriangles *p_stTri;
    ubiS32 lScrolling;
    MTH_tdxReal xU, xV, xSpeedU, xSpeedV;
    GEO_tdstTripledIndex *p_stUVIndex, *p_stPointIndex;
    ACP_tdst2DUVValues *p_stUVA, *p_stUVB, *p_stUVC;
    MTH3D_tdstVector *p_stP0, *p_stP1, *p_stP2;
    MTH_tdxReal xDU1, xDU2, xDV1, xDV2, xDet, xI0, xI1;

    p_stSpeed->xX = 0.0f;
    p_stSpeed->xY = 0.0f;
    p_stSpeed->xZ = 0.0f;
    if (p_stObj->d_xListOfElementsTypes[xElem] != GEO_C_xElementIndexedTriangles)
        return 0;
    p_stTri = GEO_M_Triangles(p_stObj, xElem);
    if (lStage == -1) {
        GLI_xGetMaterialTextureScrollingCoef(p_stTri->hMaterial, 0, &lScrolling, &xU, &xV);
    } else {
        GLI_Material_fn_ulGetMaterialScrollingSpeed(p_stTri->hMaterial, (ubiU32)lStage, &xU, &xV);
        lScrolling = 1;
    }
    if (lScrolling == 0)
        return 0;
    xSpeedU = GEO_C_xScrollingFrameRate * -xU;
    xSpeedV = GEO_C_xScrollingFrameRate * -xV;

    p_stUVIndex = &p_stTri->d_stListOfFacesTripledIndexOfUV[xFace];
    p_stPointIndex = &p_stTri->d_stListOfFacesTripled[xFace];
    p_stUVA = &p_stTri->d_stListOfUV[p_stUVIndex->a3_xIndex[0]];
    p_stUVB = &p_stTri->d_stListOfUV[p_stUVIndex->a3_xIndex[1]];
    p_stUVC = &p_stTri->d_stListOfUV[p_stUVIndex->a3_xIndex[2]];
    p_stP0 = &p_stObj->d_stListOfPoints[p_stPointIndex->a3_xIndex[0]];
    p_stP1 = &p_stObj->d_stListOfPoints[p_stPointIndex->a3_xIndex[1]];
    p_stP2 = &p_stObj->d_stListOfPoints[p_stPointIndex->a3_xIndex[2]];

    xDU1 = p_stUVB->xU - p_stUVA->xU;
    xDU2 = p_stUVC->xU - p_stUVA->xU;
    xDV1 = p_stUVB->xV - p_stUVA->xV;
    xDV2 = p_stUVC->xV - p_stUVA->xV;
    xDet = R3_FMS(xDU1, xDV2, xDV1 * xDU2);
    /* coefficients des arêtes P0P2 et P0P1 dans la vitesse (inverse de la matrice des UV)
     * EN: coefficients of edges P0P2 and P0P1 in the speed (inverse of the UV matrix) */
    xI0 = R3_FMA(-xDV1 / xDet, xSpeedU, (xDU1 / xDet) * xSpeedV);
    xI1 = R3_FMA(xDV2 / xDet, xSpeedU, (-xDU2 / xDet) * xSpeedV);
    p_stSpeed->xX = 0.0f + R3_FMA(p_stP1->xX - p_stP0->xX, xI1, (p_stP2->xX - p_stP0->xX) * xI0);
    p_stSpeed->xY = 0.0f + R3_FMA(p_stP1->xY - p_stP0->xY, xI1, (p_stP2->xY - p_stP0->xY) * xI0);
    p_stSpeed->xZ = 0.0f + R3_FMA(p_stP1->xZ - p_stP0->xZ, xI1, (p_stP2->xZ - p_stP0->xZ) * xI0);
    return 1;
}

/* 0xe8110 : fin de modification : normales, index utilisés, boîtes parallèles, sphère englobante
 * EN: end of modification: normals, used indices, parallel boxes, bounding sphere */
void GEO_vEndModifyObject(GEO_tdstGeometricObject *p_stObj)
{
    ubiS16 xNbBoxes, i;

    GEO_xComputeObjectNormals(p_stObj);
    GEO_xComputeIndexUsedByElements(p_stObj);
    xNbBoxes = p_stObj->xNbParallelBoxes;
    if (xNbBoxes != 0) {
        if (p_stObj->d_stListOfParallelBoxes == NULL)
            GEO_vCreateObjectListOfParallelBox(p_stObj, xNbBoxes);
        for (i = 0; i < p_stObj->xNbParallelBoxes; i++)
            GEO_vComputeObjectParallelBox(p_stObj, i);
    }
    p_stObj->stBoundingSphereCenter.xX = p_stObj->d_stListOfPoints->xX;
    p_stObj->stBoundingSphereCenter.xY = p_stObj->d_stListOfPoints->xY;
    p_stObj->stBoundingSphereCenter.xZ = p_stObj->d_stListOfPoints->xZ;
    p_stObj->xBoundingSphereRadius = 0.0f;
    GEO_fn_vAddObjectToSphere(p_stObj, &p_stObj->stBoundingSphereCenter, &p_stObj->xBoundingSphereRadius);
}

/* 0xe8340 : crée un objet géométrique vide (points, normales, éléments libres)
 * EN: creates an empty geometric object (points, normals, free elements) */
void GEO_vCreateGeometricObject(GEO_tdstGeometricObject **p_hObj, ubiS16 xNbPoints, ubiS16 xNbElements)
{
    GEO_tdstGeometricObject *p_stObj =
        (GEO_tdstGeometricObject *)HMU_fn_p_vMalloc(sizeof(*p_stObj), GEO_C_ucMemoryChannel);
    ubiU32 ulPointsSize;
    ubiS16 i;

    p_stObj->xNbElements = xNbElements;
    p_stObj->xNbPoints = xNbPoints;
    p_stObj->d_xListOfElementsTypes =
        (ubiS16 *)HMU_fn_p_vMalloc((ubiU32)(xNbElements * 2), GEO_C_ucMemoryChannel);
    p_stObj->d_stListOfElements = (void **)HMU_fn_p_vMalloc((ubiU32)(xNbElements * sizeof(void *)), GEO_C_ucMemoryChannel);
    ulPointsSize = (ubiU32)(xNbPoints * (ubiS32)sizeof(MTH3D_tdstVector));
    p_stObj->d_stListOfPoints = (MTH3D_tdstVector *)HMU_fn_p_vMalloc(ulPointsSize, GEO_C_ucMemoryChannel);
    p_stObj->d_stListOfPointsNormals = (MTH3D_tdstVector *)HMU_fn_p_vMalloc(ulPointsSize, GEO_C_ucMemoryChannel);
    p_stObj->d_stListOfEdges = NULL;
    p_stObj->p_stCartoonData = NULL;
    *p_hObj = p_stObj;
    for (i = 0; i < xNbElements; i++)
        p_stObj->d_xListOfElementsTypes[i] = 0;
    p_stObj->xNbParallelBoxes = 0;
    p_stObj->d_stListOfParallelBoxes = NULL;
    p_stObj->ulType = 0;
    p_stObj->d_dfVertexTransparency = NULL;
    p_stObj->bVT_Used_As_Sinus_Percent = 0;
    p_stObj->bDeformable = 0;
    p_stObj->bUsedForShadowDrawing = 1;
    p_stObj->bUsedForShadowCreating = 1;
    p_stObj->ulReflectionType = 0;
    (*p_hObj)->xNbEdges = 0;
}

/* 0xea430 : ajoute l'objet au tableau s'il n'y est pas déjà (et note s'il est dans le bloc de transition)
 * EN: adds the object to the array if not already there (and notes whether it is in the transition block) */
void GEO_vAddObjectToArray(GEO_tdstGeometricObject *p_stObj, char *szUnused, GEO_tdstGeometricObject **a_hObjects,
                           ubiS32 *a_bInTransition, ubiS32 *p_lNbObjects, ubiS32 lUnused)
{
    ubiS32 lNb, i;
    (void)szUnused;
    (void)lUnused;

    if (p_stObj == NULL)
        return;
    lNb = *p_lNbObjects;
    for (i = 0; i < lNb; i++)
        if (a_hObjects[i] == p_stObj)
            return;
    a_hObjects[lNb] = p_stObj;
    if (a_bInTransition != NULL)
        a_bInTransition[*p_lNbObjects] = GLI_fn_bIsObjectInTransitionBloc(p_stObj);
    (*p_lNbObjects)++;
}

/* Types de super-objets qui portent un objet physique instancié (IPO) : bits 5 et 6 (supposé)
 * EN: Superobject types carrying an instantiated physical object (IPO): bits 5 and 6 (assumed) */
#define GEO_C_ulTypeIPOMask 0x60u

/* 0xe9f90 : collecte récursive des objets géométriques (et de leur radiosité) des IPO sous le secteur.
 * L'original déroule trois niveaux de récursion ; ces niveaux font les mêmes accès.
 * EN: recursive collection of the geometric objects (and their radiosity) of the IPOs under the sector. The
 * original unrolls three levels of recursion; these levels make the same accesses. */
void GEO_vGetGeometricObjectsFromSector(HIE_tdstSuperObject *hSector, GEO_tdstGeometricObject **a_hObjects,
                                        void **a_hRLI, ubiS32 *a_bInTransition, ubiS32 *p_lNbObjects,
                                        ubiS32 lUnused)
{
    HIE_tdstSuperObject *hChild;

    for (hChild = hSector->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
        if (hChild->ulTypeOfLinkedObject & GEO_C_ulTypeIPOMask) {
            void *hIPO = hChild->hLinkedObject;

            a_hRLI[*p_lNbObjects] = IPO_fn_hGetRadiosity(hIPO);
            GEO_vAddObjectToArray(
                GLI_hGetVisualSetGeometricForADistance(PO_fn_hGetVisualSet(IPO_fn_hGetPhysicalObject(
                                                           hChild->hLinkedObject)),
                                                       0.0f),
                NULL, a_hObjects, a_bInTransition, p_lNbObjects, lUnused);
        }
        GEO_vGetGeometricObjectsFromSector(hChild, a_hObjects, a_hRLI, a_bInTransition, p_lNbObjects, lUnused);
    }
}

/* Types (wTypeOfTarget) des éléments des tables d'objets d'une famille qui ont un objet visuel (supposé)
 * EN: Types (wTypeOfTarget) of the elements of a family's object tables that have a visual object (assumed) */
#define GEO_C_uwKindVisual0 0
#define GEO_C_uwKindVisual4 4

/* 0xea2c0 : collecte des objets géométriques des tables d'objets d'une famille
 * EN: collection of the geometric objects of a family's object tables */
void GEO_vGetGeometricObjectsFromFamily(tdstFamilyList *p_stFamily, char *szUnused,
                                        GEO_tdstGeometricObject **a_hObjects, ubiS32 *a_bInTransition,
                                        ubiS32 *p_lNbObjects, ubiS32 lUnused)
{
    tdstObjectsTablesList *hTable;
    ubiS32 i;
    (void)szUnused;

    if (p_stFamily == NULL)
        return;
    for (hTable = p_stFamily->hFirstObjectsTable; hTable != NULL; hTable = hTable->hNextBrother) {
        for (i = 0; i < hTable->wNumberOfElement; i++) {
            tdstObjectsTableElement *p_stElem = &hTable->d_stObjectsTable[i];

            if (p_stElem->wTypeOfTarget == GEO_C_uwKindVisual0 || p_stElem->wTypeOfTarget == GEO_C_uwKindVisual4)
                GEO_vAddObjectToArray(GLI_hGetVisualSetGeometricForADistance(
                                          PO_fn_hGetVisualSet(p_stElem->h_Target), 0.0f),
                                      NULL, a_hObjects, a_bInTransition, p_lNbObjects, lUnused);
        }
    }
}

/* 0xeb2f0 : matériau des volumes englobants | EN: material of the bounding volumes */
void GEO_fn_vInitBoundingVolumeMaterial(void)
{
    GLI_xCreateMaterial(&GEO_g_hBoundingVolumeMaterial);
}

/* 0xeb970 : matériau visuel d'une face (triangles, face maps), d'une sphère ou d'une boîte alignée ;
 * NULL pour les autres types (cônes compris)
 * EN: visual material of a face (triangles, face maps), of a sphere or of an aligned box; NULL for other types
 * (cones included) */
GLI_tdhMaterial GEO_hGetVisualMaterialOfGeometricObjectElement(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem,
                                                               ubiS16 xIndex)
{
    GLI_tdhMaterial hMaterial;

    switch (p_stObj->d_xListOfElementsTypes[xElem]) {
    case GEO_C_xElementIndexedTriangles:
        return GEO_M_Triangles(p_stObj, xElem)->hMaterial;
    case GEO_C_xElementFaceMaps: {
        GEO_tdstFaceMapFace *a_stFaces = ((GEO_tdstElementFaceMaps *)GEO_M_Element(p_stObj, xElem))->d_stListOfFaces;

        GEO_xGetFaceMapDescriptorVisualMaterial(a_stFaces[xIndex].hDescriptor, &hMaterial);
        return hMaterial;
    }
    case GEO_C_xElementSpheres:
        return GEO_M_Spheres(p_stObj, xElem)->d_stListOfSpheres[xIndex].hMaterial;
    case GEO_C_xElementAlignedBoxes:
        return ((GEO_tdstElementAlignedBoxes *)GEO_M_Element(p_stObj, xElem))->d_stListOfAlignedBoxes[xIndex].hMaterial;
    default:
        return NULL;
    }
}

/* 0x1d0170 : nouvelle matrice (identité) | EN: new matrix (identity) */
MAT_tdstTransformation *GEO_fn_hCreateMatrix(void)
{
    MAT_tdstTransformation *p_stMatrix =
        (MAT_tdstTransformation *)HMU_fn_p_vMalloc(sizeof(*p_stMatrix), GEO_C_ucMemoryChannel);

    MAT_fn_vSetIdentity(p_stMatrix);
    return p_stMatrix;
}

/* ==== Vague 4 (lot affichage) : objets temporaires, sphères englobantes, boîtes des éléments ============
 * EN: ==== Wave 4 (affichage batch): temporary objects, bounding spheres, element boxes ========================= */

#define GEO_C_xHalf 0.5f

/* Sprite indexé (44 octets), vu par le calcul de la sphère englobante
 * EN: Indexed sprite (44 bytes), as seen by the bounding sphere computation */
typedef struct GEO_tdstSpriteShapeView {
    ubiU8 aUnknown00[0x04];                          /* même disposition que GLI_tdstSpriteDescView (gli.h)
                                                      * EN: same layout as GLI_tdstSpriteDescView (gli.h) */
    ubiS16 *p_xFlags;                                /* +0x04 */
    void *p_vUnknown08;                              /* +0x08 */
    ACP_tdst2DUVValues *p_stCorner1;                 /* +0x0c */
    ACP_tdst2DUVValues *p_stCorner2;                 /* +0x10 */
} GEO_tdstSpriteShapeView;

typedef struct GEO_tdstIndexedSpriteForBV {
    GEO_tdstSpriteShapeView *p_stShape;              /* +0x00 (supposé) | EN: +0x00 (assumed) */
    MTH_tdxReal xSizeX;                              /* +0x04 */
    MTH_tdxReal xSizeY;                              /* +0x08 */
    ubiU8 aUnknown0c[0x28 - 0x0c];
    ubiS16 xCenterPoint;                             /* +0x28 point du centre | EN: +0x28 center point */
    ubiU8 aUnknown2a[2];
} GEO_tdstIndexedSpriteForBV;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(GEO_tdstIndexedSpriteForBV) == 44, "GEO_tdstIndexedSpriteForBV");
#endif

/* 0xe7a40 : index de la boîte englobante d'un élément, selon son type (-1 : type inconnu)
 * EN: index of an element's bounding box, according to its type (-1: unknown type) */
ubiS16 GEO_xGetParallelBoxIndexOfElement(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem)
{
    switch ((ubiU32)p_stObj->d_xListOfElementsTypes[xElem]) {
    case GEO_C_xElementIndexedTriangles:
        return GEO_M_Triangles(p_stObj, xElem)->xIndexOfParallelBox;
    case GEO_C_xElementFaceMaps:
        return ((GEO_tdstElementFaceMaps *)GEO_M_Element(p_stObj, xElem))->xIndexOfParallelBox;
    case GEO_C_xElementSprites:
        return ((GEO_tdstElementSprites *)GEO_M_Element(p_stObj, xElem))->xIndexOfParallelBox;
    case GEO_C_xElementTMeshes:
        return ((GEO_tdstElementTMeshes *)GEO_M_Element(p_stObj, xElem))->xIndexOfParallelBox;
    case GEO_C_xElementPoints:
        return ((GEO_tdstElementPoints *)GEO_M_Element(p_stObj, xElem))->xIndexOfParallelBox;
    case GEO_C_xElementLines:
        return ((GEO_tdstElementLines *)GEO_M_Element(p_stObj, xElem))->xIndexOfParallelBox;
    case GEO_C_xElementSpheres:
        return GEO_M_Spheres(p_stObj, xElem)->xIndexOfParallelBox;
    case GEO_C_xElementAlignedBoxes:
        return ((GEO_tdstElementAlignedBoxes *)GEO_M_Element(p_stObj, xElem))->xIndexOfParallelBox;
    case GEO_C_xElementCones:
        return GEO_M_Cones(p_stObj, xElem)->xIndexOfParallelBox;
    default:
        return -1;
    }
}

/* Partie commune des deux créations d'objets temporaires (canal mémoire 1) : points et normales à zéro
 * EN: Common part of the two temporary object creations (memory channel 1): points and normals at zero */
static GEO_tdstGeometricObject *GEO_fn_p_stAllocTMPGeometricObject(ubiS16 xNbPoints, ubiS16 xNbElements)
{
    GEO_tdstGeometricObject *p_stObj = (GEO_tdstGeometricObject *)HMU_fn_p_vMalloc(sizeof(GEO_tdstGeometricObject), 1);
    ubiU32 ulPointsSize;

    p_stObj->xNbElements = xNbElements;
    p_stObj->xNbPoints = xNbPoints;
    p_stObj->d_xListOfElementsTypes = (ubiS16 *)HMU_fn_p_vMalloc((ubiU32)(xNbElements * 2), 1);
    p_stObj->d_stListOfElements = (void **)HMU_fn_p_vMalloc((ubiU32)(xNbElements * sizeof(void *)), 1);
    ulPointsSize = (ubiU32)(xNbPoints * (ubiS32)sizeof(MTH3D_tdstVector));
    p_stObj->d_stListOfPoints = (MTH3D_tdstVector *)HMU_fn_p_vMalloc(ulPointsSize, 1);
    memset(p_stObj->d_stListOfPoints, 0, ulPointsSize);
    p_stObj->d_stListOfPointsNormals = (MTH3D_tdstVector *)HMU_fn_p_vMalloc(ulPointsSize, 1);
    memset(p_stObj->d_stListOfPointsNormals, 0, ulPointsSize);
    p_stObj->d_dfVertexTransparency = NULL;
    p_stObj->d_stListOfEdges = NULL;
    p_stObj->bVT_Used_As_Sinus_Percent = 0;
    p_stObj->bDeformable = 0;
    p_stObj->p_stCartoonData = NULL;
    return p_stObj;
}

/* 0xebc20 : objet géométrique temporaire sans arêtes | EN: temporary geometric object without edges */
void GEO_vCreateTMPGeometricObject(GEO_tdstGeometricObject **p_p_stObj, ubiS16 xNbPoints, ubiS16 xNbElements)
{
    GEO_tdstGeometricObject *p_stObj = GEO_fn_p_stAllocTMPGeometricObject(xNbPoints, xNbElements);

    *p_p_stObj = p_stObj;
    GEO_vInitGeometricObject(p_stObj, xNbPoints, xNbElements);
    (*p_p_stObj)->xNbEdges = 0;
}

/* 0xebac0 : objet géométrique temporaire avec xNbEdges arêtes (28 octets chacune)
 * EN: temporary geometric object with xNbEdges edges (28 bytes each) */
void GEO_vCreateTMPGeometricObjectWithEdges(GEO_tdstGeometricObject **p_p_stObj, ubiS16 xNbPoints,
                                            ubiS16 xNbElements, ubiS16 xNbEdges)
{
    GEO_tdstGeometricObject *p_stObj = GEO_fn_p_stAllocTMPGeometricObject(xNbPoints, xNbElements);

    p_stObj->d_stListOfEdges = HMU_fn_p_vMalloc((ubiU32)(xNbEdges * 28), 1);
    *p_p_stObj = p_stObj;
    GEO_vInitGeometricObject(p_stObj, xNbPoints, xNbElements);
    (*p_p_stObj)->xNbEdges = xNbEdges;
}

/* Distance entre deux points, comme l'original (somme dx² + dy², puis dz² ajouté ; racine en double)
 * EN: Distance between two points, like the original (sum dx² + dy², then dz² added; square root in double) */
static MTH_tdxReal GEO_fn_xDistance(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB)
{
    MTH_tdxReal xDX = p_stA->xX - p_stB->xX;
    MTH_tdxReal xDY = p_stA->xY - p_stB->xY;
    MTH_tdxReal xDZ = p_stA->xZ - p_stB->xZ;

    return (MTH_tdxReal)sqrt(xDZ * xDZ + (xDX * xDX + xDY * xDY));
}

/* p_stDst = p_stFrom + xCoef * (p_stTo - p_stFrom), en fmadds
 * EN: p_stDst = p_stFrom + xCoef * (p_stTo - p_stFrom), with fmadds */
static void GEO_fn_vInterpolate(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stFrom, MTH3D_tdstVector *p_stTo,
                                MTH_tdxReal xCoef)
{
    MTH_tdxReal xX = R3_FMA(xCoef, p_stTo->xX - p_stFrom->xX, p_stFrom->xX);
    MTH_tdxReal xY = R3_FMA(xCoef, p_stTo->xY - p_stFrom->xY, p_stFrom->xY);
    MTH_tdxReal xZ = R3_FMA(xCoef, p_stTo->xZ - p_stFrom->xZ, p_stFrom->xZ);

    p_stDst->xX = xX;
    p_stDst->xY = xY;
    p_stDst->xZ = xZ;
}

/* 0xeaf80 : plus petite sphère contenant la sphère (centre, rayon) et le point
 * EN: smallest sphere containing the sphere (center, radius) and the point */
void GEO_fn_vComputeBoundingSphereOfOneSphereAndOnePoint(MTH3D_tdstVector *p_stDstCenter, MTH_tdxReal *p_xDstRadius,
                                                         MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius,
                                                         MTH3D_tdstVector *p_stPoint)
{
    MTH_tdxReal xDistance = GEO_fn_xDistance(p_stCenter, p_stPoint);

    if (xDistance > xRadius) {
        MTH_tdxReal xCoef = (1.0f - xRadius / xDistance) * GEO_C_xHalf;
        MTH_tdxReal xNewRadius = (xDistance + xRadius) * GEO_C_xHalf;

        GEO_fn_vInterpolate(p_stDstCenter, p_stCenter, p_stPoint, xCoef);
        *p_xDstRadius = xNewRadius;
    } else {
        R3_CopyWord(&p_stDstCenter->xX, &p_stCenter->xX);
        R3_CopyWord(&p_stDstCenter->xY, &p_stCenter->xY);
        R3_CopyWord(&p_stDstCenter->xZ, &p_stCenter->xZ);
        *p_xDstRadius = xRadius;
    }
}

/* 0xeb120 : plus petite sphère contenant les deux sphères | EN: smallest sphere containing both spheres */
void GEO_fn_vComputeBoundingSphereOfTwoSpheres(MTH3D_tdstVector *p_stDstCenter, MTH_tdxReal *p_xDstRadius,
                                               MTH3D_tdstVector *p_stCenter1, MTH_tdxReal xRadius1,
                                               MTH3D_tdstVector *p_stCenter2, MTH_tdxReal xRadius2)
{
    MTH_tdxReal xDistance = GEO_fn_xDistance(p_stCenter1, p_stCenter2);
    MTH_tdxReal xFar1 = xDistance + xRadius1;

    if (!(xFar1 > xRadius2)) {
        /* la première sphère est dans la seconde | EN: the first sphere is inside the second */
        R3_CopyWord(&p_stDstCenter->xX, &p_stCenter2->xX);
        R3_CopyWord(&p_stDstCenter->xY, &p_stCenter2->xY);
        R3_CopyWord(&p_stDstCenter->xZ, &p_stCenter2->xZ);
        *p_xDstRadius = xRadius2;
    } else if (xDistance + xRadius2 < xRadius1) {
        /* la seconde est dans la première | EN: the second is inside the first */
        R3_CopyWord(&p_stDstCenter->xX, &p_stCenter1->xX);
        R3_CopyWord(&p_stDstCenter->xY, &p_stCenter1->xY);
        R3_CopyWord(&p_stDstCenter->xZ, &p_stCenter1->xZ);
        *p_xDstRadius = xRadius1;
    } else {
        MTH_tdxReal xCoef = (1.0f - (xRadius1 - xRadius2) / xDistance) * GEO_C_xHalf;
        MTH_tdxReal xNewRadius = (xRadius2 + xFar1) * GEO_C_xHalf;

        GEO_fn_vInterpolate(p_stDstCenter, p_stCenter1, p_stCenter2, xCoef);
        *p_xDstRadius = xNewRadius;
    }
}

/* 0xead30 : agrandit la sphère (centre, rayon) pour contenir les points de l'objet, ses sphères et ses sprites
 * EN: enlarges the sphere (center, radius) to contain the object's points, spheres and sprites */
void GEO_fn_vAddObjectToSphere(GEO_tdstGeometricObject *p_stObj, MTH3D_tdstVector *p_stCenter, MTH_tdxReal *p_xRadius)
{
    ubiS32 i, lElem;
    MTH3D_tdstVector *p_stPoint = p_stObj->d_stListOfPoints;   /* lu une seule fois, avant la boucle
                                                                * EN: read only once, before the loop */

    for (i = 0; i < p_stObj->xNbPoints; i++, p_stPoint++)
        GEO_fn_vComputeBoundingSphereOfOneSphereAndOnePoint(p_stCenter, p_xRadius, p_stCenter, *p_xRadius,
                                                            p_stPoint);
    for (lElem = 0; lElem < p_stObj->xNbElements; lElem++) {
        ubiS16 xType = p_stObj->d_xListOfElementsTypes[lElem];

        if (xType == GEO_C_xElementSpheres) {
            GEO_tdstElementSpheres *p_stSpheres = (GEO_tdstElementSpheres *)p_stObj->d_stListOfElements[lElem];

            for (i = 0; i < p_stSpheres->xNbSpheres; i++) {
                GEO_tdstIndexedSphere *p_stSphere = &p_stSpheres->d_stListOfSpheres[i];
                MTH3D_tdstVector stPoint = p_stObj->d_stListOfPoints[p_stSphere->xCenterPoint];

                GEO_fn_vComputeBoundingSphereOfTwoSpheres(p_stCenter, p_xRadius, p_stCenter, *p_xRadius, &stPoint,
                                                          p_stSphere->xRadius);
            }
        } else if (xType == GEO_C_xElementSprites) {
            GEO_tdstElementSprites *p_stSprites = (GEO_tdstElementSprites *)p_stObj->d_stListOfElements[lElem];

            for (i = 0; i < p_stSprites->xNbSprites; i++) {
                GEO_tdstIndexedSpriteForBV *p_stSprite =
                    &((GEO_tdstIndexedSpriteForBV *)p_stSprites->d_stListOfSprites)[i];
                ACP_tdst2DUVValues *p_stA = p_stSprite->p_stShape->p_stCorner1;
                ACP_tdst2DUVValues *p_stB = p_stSprite->p_stShape->p_stCorner2;
                MTH_tdxReal xHalfY = p_stSprite->xSizeY * (p_stA->xV + p_stB->xV);
                MTH_tdxReal xHalfX = p_stSprite->xSizeX * (p_stA->xU + p_stB->xU);
                MTH_tdxReal xRadius = (MTH_tdxReal)sqrt(R3_FMA(xHalfX, xHalfX, xHalfY * xHalfY));
                MTH3D_tdstVector stPoint = p_stObj->d_stListOfPoints[p_stSprite->xCenterPoint];

                GEO_fn_vComputeBoundingSphereOfTwoSpheres(p_stCenter, p_xRadius, p_stCenter, *p_xRadius, &stPoint,
                                                          xRadius);
            }
        }
    }
}

#define GEO_C_lMaxVertexPerObject 5000
#define GEO_C_lMaxVertexBitsBytes ((GEO_C_lMaxVertexPerObject + 7) / 8)

ubiS32 Erm_fn_iMessageBox(char *szText, char *szTitle, ubiU32 ulStyle);

/* 0xe86b0 : pour chaque élément (triangles), liste croissante des points de l'objet qu'il utilise (canal mémoire
 * 0). Au-delà de 5000 points, un message prévient (et la table de bits sur la pile déborde, comme l'original).
 * Rend le compteur d'éléments final (valeur que l'original laisse dans r3).
 * EN: for each element (triangles), increasing list of the object's points it uses (memory channel 0). Beyond
 * 5000 points, a message warns (and the bit table on the stack overflows, like the original). Returns the
 * final element counter (value the original leaves in r3). */
ubiS32 GEO_xComputeIndexUsedByElements(GEO_tdstGeometricObject *p_stObj)
{
    ubiU8 a_ucUsed[GEO_C_lMaxVertexBitsBytes];
    ubiS16 xElem;

    if (p_stObj->xNbPoints > GEO_C_lMaxVertexPerObject) {
        char szMessage[200];

        sprintf(szMessage, "(GEO_xComputeIndexUsedByElements) Too much points in object : %d (C_lMaxVertexPerObject = %d)\n", p_stObj->xNbPoints, GEO_C_lMaxVertexPerObject);
        Erm_fn_iMessageBox(szMessage, (char *)"Info", 0);
    }
    for (xElem = 0; xElem < p_stObj->xNbElements; xElem++) {
        GEO_tdstElementIndexedTriangles *p_stTri;
        ubiU32 ulByte, ulBit, ulNbIndex;
        ubiS16 xFace;

        if (p_stObj->d_xListOfElementsTypes[xElem] != GEO_C_xElementIndexedTriangles)
            continue;
        p_stTri = GEO_M_Triangles(p_stObj, xElem);
        memset(a_ucUsed, 0, (R3_size_t)((p_stObj->xNbPoints + 7) >> 3));
        for (xFace = 0; xFace < p_stTri->xNbFaces; xFace++) {
            ubiS32 k;

            for (k = 0; k < 3; k++) {
                ubiS32 lPoint = p_stTri->d_stListOfFacesTripled[xFace].a3_xIndex[k];

                a_ucUsed[(ubiU32)lPoint >> 3] |= (ubiU8)(1u << (lPoint & 7));
            }
        }
        p_stTri->xNbIndexUsedByElement = 0;
        for (ulByte = 0; ulByte < (ubiU32)(p_stObj->xNbPoints + 7) >> 3; ulByte++)
            for (ulBit = 0; ulBit < 8; ulBit++)
                if (a_ucUsed[ulByte] & (1u << ulBit))
                    p_stTri->xNbIndexUsedByElement++;
        p_stTri->d_xIndexUsedByElement =
            (ubiS16 *)HMU_fn_p_vMalloc((ubiU32)(p_stTri->xNbIndexUsedByElement * 2), 0);
        ulNbIndex = 0;
        for (ulByte = 0; ulByte < (ubiU32)(p_stObj->xNbPoints + 7) >> 3; ulByte++)
            for (ulBit = 0; ulBit < 8; ulBit++)
                if (a_ucUsed[ulByte] & (1u << ulBit))
                    p_stTri->d_xIndexUsedByElement[ulNbIndex++] = (ubiS16)(ulByte * 8 + ulBit);
    }
    return xElem;
}

/* ---- vague 6 ---- | EN: ---- wave 6 ---- */

#define GEO_C_xZeroCoord 0.0f
#define GEO_C_xOneCoord 1.0f
#define GEO_C_ucMemoryChannelNormals 0 /* canal HMU des normales des points (supposé)
                                        * EN: HMU channel of the point normals (assumed) */
/* Cache au compilateur l'origine d'une borne de fin : l'original compare les adresses sans signe (cmplw) et
 * clang supposerait sinon que base + n ne déborde pas (boucle déroulée sans test initial)
 * EN: Hides from the compiler the origin of an end bound: the original compares addresses unsigned (cmplw) and
 * clang would otherwise assume that base + n does not overflow (unrolled loop without initial test) */
#define GEO_M_Launder(p) __asm__("" : "+r"(p))

static ACP_tdxBool GEO_fn_bIsNullVector(MTH3D_tdstVector *p_stV)
{
    return (R3_FloatBits(p_stV->xX) & 0x7FFFFFFFu) == 0 && (R3_FloatBits(p_stV->xY) & 0x7FFFFFFFu) == 0
           && (R3_FloatBits(p_stV->xZ) & 0x7FFFFFFFu) == 0;
}

/* Ajoute la normale à celle du point (composantes écrites une à une, point relu à chaque fois)
 * EN: Adds the normal to that of the point (components written one by one, point reread each time) */
static void GEO_fn_vAddToPointNormal(GEO_tdstGeometricObject *p_stObj, ubiS16 *p_xIndex, MTH3D_tdstVector *p_stN)
{
    MTH3D_tdstVector *p_stPoint = &p_stObj->d_stListOfPointsNormals[*p_xIndex];
    MTH_tdxReal xX = p_stPoint->xX + p_stN->xX;
    MTH_tdxReal xY = p_stPoint->xY + p_stN->xY;
    MTH_tdxReal xZ = p_stPoint->xZ + p_stN->xZ;

    p_stPoint->xX = xX;
    p_stObj->d_stListOfPointsNormals[*p_xIndex].xY = xY;
    p_stObj->d_stListOfPointsNormals[*p_xIndex].xZ = xZ;
}

/* Normales des faces d'un élément (index des sommets tous les lStride octets) ; chaque normale non nulle, encore
 * pondérée par la surface, est ajoutée à celles des trois sommets, puis normalisée. La liste des normales des faces
 * est relue dans l'élément (*p_d_stFacesNormals) à chaque accès.
 * EN: Face normals of an element (vertex indices every lStride bytes); each nonzero normal, still weighted by
 * the area, is added to those of the three vertices, then normalized. The face normal list is reread from
 * the element (*p_d_stFacesNormals) on each access. */
static void GEO_fn_vComputeFacesNormals(GEO_tdstGeometricObject *p_stObj, ubiU8 *p_ucFace, ubiS32 lStride,
                                        ubiS16 xNbFaces, MTH3D_tdstVector **p_d_stFacesNormals)
{
    ubiU8 *p_ucEnd = p_ucFace + xNbFaces * lStride;
    MTH3D_tdstVector stNormal, *p_stFaceNormal;
    MTH_tdxReal xInv;
    ubiS32 i;

    GEO_M_Launder(p_ucEnd);
    for (i = 0; p_ucFace < p_ucEnd; p_ucFace += lStride, i++) {
        GEO_tdstTripledIndex *p_stFace = (GEO_tdstTripledIndex *)p_ucFace;

        GEO_xComputeNormalWeightedBySurf(&stNormal, &p_stObj->d_stListOfPoints[p_stFace->a3_xIndex[0]],
                                         &p_stObj->d_stListOfPoints[p_stFace->a3_xIndex[1]],
                                         &p_stObj->d_stListOfPoints[p_stFace->a3_xIndex[2]]);
        p_stFaceNormal = &(*p_d_stFacesNormals)[i];
        p_stFaceNormal->xX = stNormal.xX;
        p_stFaceNormal->xY = stNormal.xY;
        p_stFaceNormal->xZ = stNormal.xZ;
        if (GEO_fn_bIsNullVector(&stNormal))
            continue;
        GEO_fn_vAddToPointNormal(p_stObj, &p_stFace->a3_xIndex[0], &stNormal);
        GEO_fn_vAddToPointNormal(p_stObj, &p_stFace->a3_xIndex[1], &stNormal);
        GEO_fn_vAddToPointNormal(p_stObj, &p_stFace->a3_xIndex[2], &stNormal);
        p_stFaceNormal = &(*p_d_stFacesNormals)[i];
        xInv = GEO_C_xOneCoord
               / (MTH_tdxReal)sqrt((double)(p_stFaceNormal->xZ * p_stFaceNormal->xZ
                                            + (p_stFaceNormal->xX * p_stFaceNormal->xX
                                               + p_stFaceNormal->xY * p_stFaceNormal->xY)));
        p_stFaceNormal = &(*p_d_stFacesNormals)[i];
        {
            MTH_tdxReal xX = xInv * p_stFaceNormal->xX;
            MTH_tdxReal xY = xInv * p_stFaceNormal->xY;
            MTH_tdxReal xZ = xInv * p_stFaceNormal->xZ;

            p_stFaceNormal->xX = xX;
            (*p_d_stFacesNormals)[i].xY = xY;
            (*p_d_stFacesNormals)[i].xZ = xZ;
        }
    }
}

/* 0xe8a60 : normales des faces (triangles indexés et faces « map ») et des points de l'objet : normale d'un point
 * = somme des normales (pondérées par la surface) des faces qui l'utilisent, normalisée ; (0, 0, 1) si nulle. La
 * liste des normales des points est allouée si besoin. Ne rend rien (préfixe x).
 * EN: face normals (indexed triangles and "map" faces) and point normals of the object: normal of a point = sum
 * of the normals (weighted by area) of the faces using it, normalized; (0, 0, 1) if zero. The point normal
 * list is allocated if needed. Returns nothing (x prefix). */
void GEO_xComputeObjectNormals(GEO_tdstGeometricObject *p_stObj)
{
    MTH3D_tdstVector *p_stN, *p_stEnd;
    MTH_tdxReal xInv;
    ubiS16 xElem, xType;

    if (p_stObj->xNbPoints == 0)
        return;
    if (p_stObj->d_stListOfPointsNormals == NULL)
        p_stObj->d_stListOfPointsNormals = (MTH3D_tdstVector *)HMU_fn_p_vMalloc(
            (ubiU32)(p_stObj->xNbPoints * (ubiS32)sizeof(MTH3D_tdstVector)), GEO_C_ucMemoryChannelNormals);
    p_stN = p_stObj->d_stListOfPointsNormals;
    p_stEnd = p_stN + p_stObj->xNbPoints;
    GEO_M_Launder(p_stEnd);
    for (; p_stN < p_stEnd; p_stN++)
        p_stN->xX = p_stN->xY = p_stN->xZ = GEO_C_xZeroCoord;

    for (xElem = 0; xElem < p_stObj->xNbElements; xElem++) {
        xType = p_stObj->d_xListOfElementsTypes[xElem];
        if (xType == GEO_C_xElementIndexedTriangles) {
            GEO_tdstElementIndexedTriangles *p_stTri = GEO_M_Triangles(p_stObj, xElem);

            GEO_fn_vComputeFacesNormals(p_stObj, (ubiU8 *)p_stTri->d_stListOfFacesTripled,
                                        (ubiS32)sizeof(GEO_tdstTripledIndex), p_stTri->xNbFaces,
                                        &p_stTri->d_stListOfFacesNormals);
        } else if (xType == GEO_C_xElementFaceMaps) {
            GEO_tdstElementFaceMaps *p_stMaps = (GEO_tdstElementFaceMaps *)GEO_M_Element(p_stObj, xElem);

            GEO_fn_vComputeFacesNormals(p_stObj, (ubiU8 *)p_stMaps->d_stListOfFaces,
                                        (ubiS32)sizeof(GEO_tdstFaceMapFace), p_stMaps->xNbFaces,
                                        &p_stMaps->d_stListOfFacesNormals);
        }
    }

    p_stN = p_stObj->d_stListOfPointsNormals;
    p_stEnd = p_stN + p_stObj->xNbPoints;
    GEO_M_Launder(p_stEnd);
    for (; p_stN < p_stEnd; p_stN++) {
        if (GEO_fn_bIsNullVector(p_stN)) {
            p_stN->xX = GEO_C_xZeroCoord;
            p_stN->xY = GEO_C_xZeroCoord;
            p_stN->xZ = GEO_C_xOneCoord;
        } else {
            xInv = GEO_C_xOneCoord / (MTH_tdxReal)sqrt((double)(p_stN->xZ * p_stN->xZ
                                                                + (p_stN->xX * p_stN->xX + p_stN->xY * p_stN->xY)));
            {
                MTH_tdxReal xX = xInv * p_stN->xX, xY = xInv * p_stN->xY, xZ = xInv * p_stN->xZ;

                p_stN->xX = xX;
                p_stN->xY = xY;
                p_stN->xZ = xZ;
            }
        }
    }
}

/* Boîte réduite au point (mots copiés un à un, le point relu à chaque fois comme l'original)
 * EN: Box reduced to the point (words copied one by one, the point reread each time like the original) */
#define GEO_M_vInitBoxWithPoint(p_stBox, stPoint)                    \
    do {                                                             \
        R3_CopyWord(&(p_stBox)->stMinPoint.xX, &(stPoint).xX);       \
        R3_CopyWord(&(p_stBox)->stMinPoint.xY, &(stPoint).xY);       \
        R3_CopyWord(&(p_stBox)->stMinPoint.xZ, &(stPoint).xZ);       \
        R3_CopyWord(&(p_stBox)->stMaxPoint.xX, &(stPoint).xX);       \
        R3_CopyWord(&(p_stBox)->stMaxPoint.xY, &(stPoint).xY);       \
        R3_CopyWord(&(p_stBox)->stMaxPoint.xZ, &(stPoint).xZ);       \
    } while (0)

#define GEO_M_Point(p_stObj, xIndex) ((p_stObj)->d_stListOfPoints[(xIndex)])
#define GEO_M_vAddPoint(p_stBox, p_stObj, xIndex)                                                         \
    GEO_fn_vUpdateMinMaxBoxWithPoint(&(p_stBox)->stMinPoint, &(p_stBox)->stMaxPoint,                      \
                                     &GEO_M_Point(p_stObj, (xIndex)))

/* 0xe9330 : boîte englobante xIndex de l'objet = boîte des points utilisés par les éléments qui s'y rattachent
 * (faces, sprites, points, lignes, sphères — centre seulement —, boîtes alignées, cônes — extrémités seulement) ;
 * elle part du premier point du premier élément non vide.
 * EN: bounding box xIndex of the object = box of the points used by the elements attached to it (faces, sprites,
 * points, lines, spheres — center only —, aligned boxes, cones — ends only); it starts from the first point
 * of the first non-empty element. */
void GEO_vComputeObjectParallelBox(GEO_tdstGeometricObject *p_stObj, ubiS16 xIndex)
{
    GEO_tdstParallelBox *p_stBox = GEO_hGetParallelBox(p_stObj, xIndex);
    ACP_tdxBool bStarted = 0;
    ubiS16 xElem, i;

    if (p_stBox == NULL)
        return;
    for (xElem = 0; xElem < p_stObj->xNbElements; xElem++) {
        if (xIndex != GEO_xGetParallelBoxIndexOfElement(p_stObj, xElem))
            continue;
        switch ((ubiU16)p_stObj->d_xListOfElementsTypes[xElem]) {
        case GEO_C_xElementIndexedTriangles: {
            GEO_tdstElementIndexedTriangles *p_stEl = GEO_M_Triangles(p_stObj, xElem);

            if (!bStarted && p_stEl->xNbFaces != 0) {
                bStarted = 1;
                GEO_M_vInitBoxWithPoint(p_stBox, GEO_M_Point(p_stObj, p_stEl->d_stListOfFacesTripled[0].a3_xIndex[0]));
            }
            for (i = 0; i < p_stEl->xNbFaces; i++) {
                GEO_M_vAddPoint(p_stBox, p_stObj, p_stEl->d_stListOfFacesTripled[i].a3_xIndex[0]);
                GEO_M_vAddPoint(p_stBox, p_stObj, p_stEl->d_stListOfFacesTripled[i].a3_xIndex[1]);
                GEO_M_vAddPoint(p_stBox, p_stObj, p_stEl->d_stListOfFacesTripled[i].a3_xIndex[2]);
            }
            break;
        }
        case GEO_C_xElementFaceMaps: {
            GEO_tdstElementFaceMaps *p_stEl = (GEO_tdstElementFaceMaps *)GEO_M_Element(p_stObj, xElem);

            if (!bStarted && p_stEl->xNbFaces != 0) {
                bStarted = 1;
                GEO_M_vInitBoxWithPoint(p_stBox, GEO_M_Point(p_stObj, p_stEl->d_stListOfFaces[0].stFaceIndex.a3_xIndex[0]));
            }
            for (i = 0; i < p_stEl->xNbFaces; i++) {
                GEO_M_vAddPoint(p_stBox, p_stObj, p_stEl->d_stListOfFaces[i].stFaceIndex.a3_xIndex[0]);
                GEO_M_vAddPoint(p_stBox, p_stObj, p_stEl->d_stListOfFaces[i].stFaceIndex.a3_xIndex[1]);
                GEO_M_vAddPoint(p_stBox, p_stObj, p_stEl->d_stListOfFaces[i].stFaceIndex.a3_xIndex[2]);
            }
            break;
        }
        case GEO_C_xElementSprites: {
            GEO_tdstElementSprites *p_stEl = (GEO_tdstElementSprites *)GEO_M_Element(p_stObj, xElem);

            if (!bStarted && p_stEl->xNbSprites != 0) {
                bStarted = 1;
                GEO_M_vInitBoxWithPoint(
                    p_stBox, GEO_M_Point(p_stObj, ((GEO_tdstIndexedSprite *)p_stEl->d_stListOfSprites)[0].xCenterPoint));
            }
            for (i = 0; i < p_stEl->xNbSprites; i++)
                GEO_M_vAddPoint(p_stBox, p_stObj, ((GEO_tdstIndexedSprite *)p_stEl->d_stListOfSprites)[i].xCenterPoint);
            break;
        }
        case GEO_C_xElementPoints: {
            GEO_tdstElementPoints *p_stEl = (GEO_tdstElementPoints *)GEO_M_Element(p_stObj, xElem);

            if (!bStarted && p_stEl->xNbPoints != 0) {
                bStarted = 1;
                GEO_M_vInitBoxWithPoint(p_stBox, GEO_M_Point(p_stObj, p_stEl->d_xListOfPoints[0]));
            }
            for (i = 0; i < p_stEl->xNbPoints; i++)
                GEO_M_vAddPoint(p_stBox, p_stObj, p_stEl->d_xListOfPoints[i]);
            break;
        }
        case GEO_C_xElementLines: {
            GEO_tdstElementLines *p_stEl = (GEO_tdstElementLines *)GEO_M_Element(p_stObj, xElem);

            if (!bStarted && p_stEl->xNbLines != 0) {
                bStarted = 1;
                GEO_M_vInitBoxWithPoint(p_stBox, GEO_M_Point(p_stObj, p_stEl->d_stListOfLines[0].a2_xIndex[0]));
            }
            for (i = 0; i < p_stEl->xNbLines; i++) {
                GEO_M_vAddPoint(p_stBox, p_stObj, p_stEl->d_stListOfLines[i].a2_xIndex[0]);
                GEO_M_vAddPoint(p_stBox, p_stObj, p_stEl->d_stListOfLines[i].a2_xIndex[1]);
            }
            break;
        }
        case GEO_C_xElementSpheres: {
            GEO_tdstElementSpheres *p_stEl = GEO_M_Spheres(p_stObj, xElem);

            if (!bStarted && p_stEl->xNbSpheres != 0) {
                bStarted = 1;
                GEO_M_vInitBoxWithPoint(p_stBox, GEO_M_Point(p_stObj, p_stEl->d_stListOfSpheres[0].xCenterPoint));
            }
            for (i = 0; i < p_stEl->xNbSpheres; i++)
                GEO_M_vAddPoint(p_stBox, p_stObj, p_stEl->d_stListOfSpheres[i].xCenterPoint);
            break;
        }
        case GEO_C_xElementAlignedBoxes: {
            GEO_tdstElementAlignedBoxes *p_stEl = (GEO_tdstElementAlignedBoxes *)GEO_M_Element(p_stObj, xElem);

            if (!bStarted && p_stEl->xNbAlignedBoxes != 0) {
                bStarted = 1;
                GEO_M_vInitBoxWithPoint(p_stBox, GEO_M_Point(p_stObj, p_stEl->d_stListOfAlignedBoxes[0].xMinPoint));
            }
            for (i = 0; i < p_stEl->xNbAlignedBoxes; i++) {
                GEO_M_vAddPoint(p_stBox, p_stObj, p_stEl->d_stListOfAlignedBoxes[i].xMinPoint);
                GEO_M_vAddPoint(p_stBox, p_stObj, p_stEl->d_stListOfAlignedBoxes[i].xMaxPoint);
            }
            break;
        }
        case GEO_C_xElementCones: {
            GEO_tdstElementCones *p_stEl = GEO_M_Cones(p_stObj, xElem);

            if (!bStarted && p_stEl->xNbCones != 0) {
                bStarted = 1;
                GEO_M_vInitBoxWithPoint(p_stBox, GEO_M_Point(p_stObj, p_stEl->d_stListOfCones[0].xIndexOfPoint1));
            }
            for (i = 0; i < p_stEl->xNbCones; i++) {
                GEO_M_vAddPoint(p_stBox, p_stObj, p_stEl->d_stListOfCones[i].xIndexOfPoint1);
                GEO_M_vAddPoint(p_stBox, p_stObj, p_stEl->d_stListOfCones[i].xIndexOfPoint2);
            }
            break;
        }
        default:
            break;
        }
    }
}

/* Modes « look at » (GEO_tdstGeometricObject.ulType) | EN: "Look at" modes (GEO_tdstGeometricObject.ulType) */
#define GEO_C_ulLookAtKeepAxisJ 3 /* l'axe J de la matrice reste fixe (noms supposés)
                                   * EN: the J axis of the matrix stays fixed (assumed names) */
#define GEO_C_ulLookAtKeepAxisK 2 /* l'axe K de la matrice reste fixe | EN: the K axis of the matrix stays fixed */

/* Norme (z² + (x² + y²)) | EN: Norm (z² + (x² + y²)) */
static MTH_tdxReal GEO_fn_xNorm(MTH3D_tdstVector *p_stV)
{
    return (MTH_tdxReal)sqrt((double)(p_stV->xZ * p_stV->xZ + (p_stV->xX * p_stV->xX + p_stV->xY * p_stV->xY)));
}

/* Normalise le vecteur (norme recalculée, comme l'original)
 * EN: Normalizes the vector (norm recomputed, like the original) */
static void GEO_fn_vNormalize(MTH3D_tdstVector *p_stV)
{
    MTH_tdxReal xInv = GEO_C_xOneCoord / GEO_fn_xNorm(p_stV);

    p_stV->xX = p_stV->xX * xInv;
    p_stV->xY = xInv * p_stV->xY;
    p_stV->xZ = xInv * p_stV->xZ;
}

/* Produit vectoriel a ^ b (fmsubs de l'original) | EN: Cross product a ^ b (original's fmsubs) */
static void GEO_fn_vCross(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB)
{
    MTH_tdxReal xX = R3_FMS(p_stA->xY, p_stB->xZ, p_stA->xZ * p_stB->xY);
    MTH_tdxReal xY = R3_FMS(p_stA->xZ, p_stB->xX, p_stA->xX * p_stB->xZ);
    MTH_tdxReal xZ = R3_FMS(p_stA->xX, p_stB->xY, p_stA->xY * p_stB->xX);

    p_stDst->xX = xX;
    p_stDst->xY = xY;
    p_stDst->xZ = xZ;
}

/* 0xeb3d0 : oriente la matrice p_stMatrix d'un objet « look at » vers la caméra (celle du viewport si p_stCam est
 * nul) : I = direction objet -> caméra ; selon le mode, J (mode 3) ou K (mode 2) de la matrice est gardé, sinon
 * J est l'axe J de la caméra (vecteur haut). Rien si la caméra est sur l'objet ou si les axes sont alignés.
 * EN: orients the matrix p_stMatrix of a "look at" object toward the camera (that of the viewport if p_stCam is
 * null): I = direction object -> camera; depending on the mode, J (mode 3) or K (mode 2) of the matrix is
 * kept, otherwise J is the camera's J axis (up vector). Nothing if the camera is on the object or if the
 * axes are aligned. */
void GEO_vTurnLookAt(GEO_tdstGeometricObject *p_stObj, GLD_tdstViewportAttributes *p_stVpt, GEO_tdstCullingCamera *p_stCam,
                     MAT_tdstTransformation *p_stMatrix)
{
    MAT_tdstTransformation stInvCam;
    MTH3D_tdstVector stI, stJ, stK;
    MTH_tdxReal xInv;

    if (p_stCam == NULL)
        p_stCam = GEO_M_Camera(p_stVpt);
    MAT_fn_vInvertRotation(&stInvCam, &p_stCam->stMatrix);
    stI.xX = stInvCam.stTransformMatrix.stCol_3.xX - p_stMatrix->stTransformMatrix.stCol_3.xX;
    stI.xY = stInvCam.stTransformMatrix.stCol_3.xY - p_stMatrix->stTransformMatrix.stCol_3.xY;
    stI.xZ = stInvCam.stTransformMatrix.stCol_3.xZ - p_stMatrix->stTransformMatrix.stCol_3.xZ;
    if (GEO_fn_bIsNullVector(&stI))
        return;
    xInv = GEO_C_xOneCoord / GEO_fn_xNorm(&stI);
    stI.xX = stI.xX * xInv;
    stI.xY = xInv * stI.xY;
    stI.xZ = xInv * stI.xZ;

    if (p_stObj->ulType == GEO_C_ulLookAtKeepAxisJ) {
        R3_CopyWord(&stJ.xX, &p_stMatrix->stTransformMatrix.stCol_1.xX);
        R3_CopyWord(&stJ.xY, &p_stMatrix->stTransformMatrix.stCol_1.xY);
        R3_CopyWord(&stJ.xZ, &p_stMatrix->stTransformMatrix.stCol_1.xZ);
        GEO_fn_vCross(&stK, &stI, &stJ);
        if (!(GEO_fn_xNorm(&stK) > GEO_C_xZeroCoord))
            return;
        GEO_fn_vNormalize(&stK);
        GEO_fn_vCross(&stI, &stJ, &stK);
    } else if (p_stObj->ulType == GEO_C_ulLookAtKeepAxisK) {
        R3_CopyWord(&stK.xX, &p_stMatrix->stTransformMatrix.stCol_2.xX);
        R3_CopyWord(&stK.xY, &p_stMatrix->stTransformMatrix.stCol_2.xY);
        R3_CopyWord(&stK.xZ, &p_stMatrix->stTransformMatrix.stCol_2.xZ);
        GEO_fn_vCross(&stJ, &stK, &stI);
        if (!(GEO_fn_xNorm(&stJ) > GEO_C_xZeroCoord))
            return;
        GEO_fn_vNormalize(&stJ);
        GEO_fn_vCross(&stI, &stJ, &stK);
    } else {
        R3_CopyWord(&stK.xX, &stInvCam.stTransformMatrix.stCol_1.xX);
        R3_CopyWord(&stK.xY, &stInvCam.stTransformMatrix.stCol_1.xY);
        R3_CopyWord(&stK.xZ, &stInvCam.stTransformMatrix.stCol_1.xZ);
        GEO_fn_vNormalize(&stK);
        GEO_fn_vCross(&stJ, &stK, &stI);
        if (!(GEO_fn_xNorm(&stJ) > GEO_C_xZeroCoord))
            return;
        GEO_fn_vNormalize(&stJ);
        GEO_fn_vCross(&stK, &stI, &stJ);
    }
    MAT_fn_vSetRotationVectors(p_stMatrix, &stI, &stJ, &stK);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
GLI_tdhMaterial GEO_g_hBoundingVolumeMaterial;   /* données+0x18a22c */
MTH3D_tdstVector GEO_g_stCullingCameraDirection;   /* données+0x18a114 */
MTH3D_tdstVector GEO_g_stCullingCameraPosition;   /* données+0x18a108 */
MTH3D_tdstVector GEO_g_stCullingPlaneNormal0;   /* données+0x18a138 */
MTH3D_tdstVector GEO_g_stCullingPlaneNormal1;   /* données+0x18a144 */
MTH3D_tdstVector GEO_g_stCullingPlaneNormal2;   /* données+0x18a12c */
MTH3D_tdstVector GEO_g_stCullingPlaneNormal3;   /* données+0x18a120 */
ubiU8 GEO_g_ucErmModuleId = 0xffu;   /* données+0x133c3 */
MTH_tdxReal GEO_g_xZFar;   /* données+0x18a150 */
MTH_tdxReal GEO_g_xZFarTransparencyInvZone = 0x1.99999a0000000p-4f;   /* données+0x10050 */
MTH_tdxReal GEO_g_xZFarTransparencyLevel = 0x1.0000000000000p+0f;   /* données+0x10054 */
MTH_tdxReal GEO_g_xZFarTransparencyZone = 0x1.4000000000000p+3f;   /* données+0x1004c */
#endif /* R3_NATIVE */
