/*
 * gli_shadowvol_v9.c — module GLI (vague 9, lot menus_anim3d) : volume d'ombre d'un modificateur dynamique
 * (fn_vComputeNewVerticesForNode, appelée par GLI_fn_vDrawAllDynamicModifierVolumes) : les arêtes des triangles
 * de l'objet que coupe le plan perpendiculaire à l'axe de vue de la caméra, passant un peu devant elle, donnent
 * des triangles dont le sommet commun est la caméra. Sommets et triangles pris dans les réserves de la trame
 * (GLI_g_a_stShadowVertexPool, GLI_g_a_stShadowTrianglePool).
 *
 * EN: gli_shadowvol_v9.c — GLI module (wave 9, menus_anim3d batch): shadow volume of a dynamic modifier
 * (fn_vComputeNewVerticesForNode, called by GLI_fn_vDrawAllDynamicModifierVolumes): the edges of the object's
 * triangles cut by the plane perpendicular to the camera view axis, passing slightly in front of it, give
 * triangles whose common vertex is the camera. Vertices and triangles taken from the frame pools
 * (GLI_g_a_stShadowVertexPool, GLI_g_a_stShadowTrianglePool).
 */
#include "gli.h"

#define GLI_C_xShadowApexMargin 0.005f        /* le sommet est placé à xNear + 0.005 devant la caméra
                                               * EN: the vertex is placed at xNear + 0.005 in front of the camera */
#define GLI_C_lMaxShadowPoints 505            /* distances des points de l'objet (place sur la pile de l'original)
                                               * EN: distances of the object's points (location on the original's
                                               * stack) */

extern MTH3D_tdstVector GLI_g_a_stShadowVertexPool[];
extern GEO_tdstTripledIndex GLI_g_a_stShadowTrianglePool[];

/* Valeur absolue par le bit de signe (l'original passe par la mémoire : stfs, clrlwi, lfs)
 * EN: Absolute value through the sign bit (the original goes through memory: stfs, clrlwi, lfs) */
static MTH_tdxReal GLI_fn_xAbsBits(MTH_tdxReal xValue)
{
    return R3_BitsFloat(R3_FloatBits(xValue) & 0x7FFFFFFFu);
}

/* 0x128250 — volume d'ombre du modificateur : sommet 0 = caméra ramenée dans le repère de l'objet et avancée
 * de xNear + 0.005 sur son axe de vue ; pour chaque triangle coupé par le plan perpendiculaire à cet axe passant
 * par ce sommet, deux sommets sur les arêtes coupées et un triangle
 * EN: shadow volume of the modifier: vertex 0 = camera brought into the object frame and moved forward
 * by xNear + 0.005 on its view axis; for each triangle cut by the plane perpendicular to this axis through
 * this vertex, two vertices on the cut edges and one triangle */
void fn_vComputeNewVerticesForNode(GLI_tdstModifier *p_stNode)
{
    MAT_tdstTransformation stInvCamera;
    MAT_tdstTransformation stInvObject;
    MTH3D_tdstVector stAxis;                  /* axe de vue de la caméra, dans le repère de l'objet
                                               * EN: camera view axis, in the object frame */
    MTH3D_tdstVector stApex;
    MTH_tdxReal a_xDist[GLI_C_lMaxShadowPoints];   /* sic : xNbPoints n'est pas borné
                                                    * EN: sic: xNbPoints is not bounded */
    MTH3D_tdstVector *d_stVertices;
    MTH3D_tdstVector *p_stOut;
    GEO_tdstTripledIndex *p_stTriangle;
    GEO_tdstElementIndexedTriangles *p_stElement;
    GEO_tdstTripledIndex *p_stFace;
    MTH3D_tdstVector *p_stPoint;
    MTH_tdxReal *p_xDist;
    MTH_tdxReal xOffset, xPlane;
    MTH_tdxReal xTx, xTy, xTz;
    MTH4D_tdstMatrix *p_stM;

    p_stNode->ulNbVertices = 0;
    p_stNode->ulNbTriangles = 0;
    p_stTriangle = &GLI_g_a_stShadowTrianglePool[GLI_g_ulDynShadowCounter4];
    p_stNode->d_stTriangles = p_stTriangle;
    d_stVertices = &GLI_g_a_stShadowVertexPool[GLI_g_ulDynShadowCounter1];
    p_stNode->d_stVertices = d_stVertices;
    p_stOut = d_stVertices + 1;
    MAT_fn_vInvert(&stInvCamera, GLI_BIG_GLOBALS->p_stCameraMatrix);
    MAT_fn_vInvert(&stInvObject, p_stNode->p_stMatrix);
    MAT_fn_vApplyOnVector(&stAxis, &stInvObject, (MTH3D_tdstVector *)&stInvCamera.stTransformMatrix.stCol_2);
    /* position de la caméra dans le repère de l'objet (MAT_fn_vApplyOnVertex développée en ligne ; son test de
     * recouvrement de la source et de la destination est toujours faux ici)
     * EN: camera position in the object frame (MAT_fn_vApplyOnVertex inlined; its test for
     * overlap of source and destination is always false here) */
    p_stM = &stInvObject.stTransformMatrix;
    xTx = stInvCamera.stTransformMatrix.stCol_3.xX;
    xTy = stInvCamera.stTransformMatrix.stCol_3.xY;
    xTz = stInvCamera.stTransformMatrix.stCol_3.xZ;
    stApex.xX = p_stM->stCol_3.xX + R3_FMA(p_stM->stCol_2.xX, xTz, R3_FMA(p_stM->stCol_0.xX, xTx, p_stM->stCol_1.xX * xTy));
    stApex.xY = p_stM->stCol_3.xY + R3_FMA(p_stM->stCol_2.xY, xTz, R3_FMA(p_stM->stCol_0.xY, xTx, p_stM->stCol_1.xY * xTy));
    stApex.xZ = p_stM->stCol_3.xZ + R3_FMA(p_stM->stCol_2.xZ, xTz, R3_FMA(p_stM->stCol_0.xZ, xTx, p_stM->stCol_1.xZ * xTy));
    xOffset = GLI_C_xShadowApexMargin + GLI_BIG_GLOBALS->p_stCurrentCamera->xNear;
    stApex.xY = R3_FMA(xOffset, stAxis.xY, stApex.xY);
    stApex.xX = R3_FMA(xOffset, stAxis.xX, stApex.xX);
    stApex.xZ = R3_FMA(xOffset, stAxis.xZ, stApex.xZ);
    xPlane = -R3_FMA(stAxis.xZ, stApex.xZ, R3_FMA(stAxis.xX, stApex.xX, stAxis.xY * stApex.xY));

    /* distance signée de chaque point de l'objet au plan | EN: signed distance of each object point to the plane */
    p_xDist = a_xDist;
    for (p_stPoint = p_stNode->p_stObject->d_stListOfPoints;
         p_stPoint < p_stNode->p_stObject->d_stListOfPoints + p_stNode->p_stObject->xNbPoints; p_stPoint++)
        *p_xDist++ = xPlane + R3_FMA(stAxis.xZ, p_stPoint->xZ,
                                     R3_FMA(stAxis.xX, p_stPoint->xX, stAxis.xY * p_stPoint->xY));

    /* triangles coupés par le plan : le point seul de son côté (xLone) et les deux autres
     * EN: triangles cut by the plane: the point alone on its side (xLone) and the other two */
    p_stElement = (GEO_tdstElementIndexedTriangles *)p_stNode->p_vData;
    for (p_stFace = p_stElement->d_stListOfFacesTripled;
         p_stFace < p_stElement->d_stListOfFacesTripled + p_stElement->xNbFaces; p_stFace++) {
        ubiS16 xA = p_stFace->a3_xIndex[0];
        ubiS16 xB = p_stFace->a3_xIndex[1];
        ubiS16 xC = p_stFace->a3_xIndex[2];
        ubiS16 xLone, xNext, xLast;
        MTH3D_tdstVector *p_stP0, *p_stP1, *p_stP2;
        MTH_tdxReal xD0, xAbs0, xAbs1, xAbs2, xT;
        MTH_tdxReal xX0, xY0, xZ0, xX1, xY1, xZ1;

        if (a_xDist[xA] * a_xDist[xB] < 0.0f) {
            if (a_xDist[xA] * a_xDist[xC] < 0.0f) {
                xLone = xA; xNext = xB; xLast = xC;
            } else {
                xLone = xB; xNext = xC; xLast = xA;
            }
        } else if (a_xDist[xA] * a_xDist[xC] < 0.0f) {
            xLone = xC; xNext = xA; xLast = xB;
        } else {
            continue;
        }
        p_stP0 = &p_stNode->p_stObject->d_stListOfPoints[xLone];
        p_stP1 = &p_stNode->p_stObject->d_stListOfPoints[xNext];
        xD0 = a_xDist[xLone];
        xAbs0 = GLI_fn_xAbsBits(xD0);
        xAbs1 = GLI_fn_xAbsBits(a_xDist[xNext]);
        xAbs2 = GLI_fn_xAbsBits(a_xDist[xLast]);
        /* point de coupe de l'arête (lone, next) | EN: cut point of edge (lone, next) */
        xX0 = p_stP0->xX; xY0 = p_stP0->xY; xZ0 = p_stP0->xZ;
        xX1 = p_stP1->xX; xY1 = p_stP1->xY; xZ1 = p_stP1->xZ;
        xT = xAbs0 / (xAbs0 + xAbs1);
        p_stOut[0].xX = R3_FMA(xT, xX1 - xX0, xX0);
        p_stOut[0].xY = R3_FMA(xT, xY1 - xY0, xY0);
        p_stOut[0].xZ = R3_FMA(xT, xZ1 - xZ0, xZ0);
        /* point de coupe de l'arête (lone, last) : points relus après l'écriture
         * EN: cut point of edge (lone, last): points reread after the write */
        xT = xAbs0 / (xAbs0 + xAbs2);
        xX0 = p_stP0->xX; xY0 = p_stP0->xY; xZ0 = p_stP0->xZ;
        p_stP2 = &p_stNode->p_stObject->d_stListOfPoints[xLast];
        xX1 = p_stP2->xX; xY1 = p_stP2->xY; xZ1 = p_stP2->xZ;
        p_stOut[1].xX = R3_FMA(xT, xX1 - xX0, xX0);
        p_stOut[1].xY = R3_FMA(xT, xY1 - xY0, xY0);
        p_stOut[1].xZ = R3_FMA(xT, xZ1 - xZ0, xZ0);
        p_stOut += 2;
        /* triangle (sommets 0 et les deux nouveaux), orienté selon le côté du point seul
         * EN: triangle (vertices 0 and the two new ones), oriented according to the side of the lone point */
        p_stTriangle->a3_xIndex[0] = (ubiS16)(p_stNode->ulNbVertices + 1);
        if (xD0 < 0.0f) {
            p_stTriangle->a3_xIndex[1] = (ubiS16)(p_stNode->ulNbVertices + 2);
            p_stTriangle->a3_xIndex[2] = 0;
        } else {
            p_stTriangle->a3_xIndex[1] = 0;
            p_stTriangle->a3_xIndex[2] = (ubiS16)(p_stNode->ulNbVertices + 2);
        }
        p_stNode->ulNbTriangles++;
        p_stTriangle++;
        p_stNode->ulNbVertices += 2;
        GLI_g_ulDynShadowCounter4++;
        GLI_g_ulDynShadowCounter1 += 2;
    }
    if (p_stNode->ulNbVertices != 0) {
        R3_CopyWord(&p_stNode->d_stVertices[0].xX, &stApex.xX);
        R3_CopyWord(&p_stNode->d_stVertices[0].xY, &stApex.xY);
        R3_CopyWord(&p_stNode->d_stVertices[0].xZ, &stApex.xZ);
        p_stNode->ulNbVertices++;
        GLI_g_ulDynShadowCounter1++;
    }
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
GEO_tdstTripledIndex GLI_g_a_stShadowTrianglePool[15000];   /* données+0x1c87e0 */
MTH3D_tdstVector GLI_g_a_stShadowVertexPool[15000];   /* données+0x19c8c0 */
#endif /* R3_NATIVE */
