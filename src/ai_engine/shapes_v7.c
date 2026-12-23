/*
 * shapes_v7.c — objets géométriques simples créés à la volée (cône, sphère) avec leur matériau (outils de mise au
 * point, supposé).
 * EN: shapes_v7.c — simple geometric objects created on the fly (cone, sphere) with their material (debug
 * tools, assumed).
 */
#include "../geo/geo.h"
#include "../gli/gli.h"

#define C_xConeLength 0.1f                    /* le cône va de (x - 0,1, y, z) à (x, y, z)
                                               * EN: the cone goes from (x - 0.1, y, z) to (x, y, z) */
#define C_ulShapeMaterialType 2042            /* GLI_xSetMaterialType (supposé : couleur, éclairage, faces)
                                               * EN: GLI_xSetMaterialType (assumed: color, lighting, faces) */

void GEO_vCreateGeometricObject(GEO_tdstGeometricObject **p_hObj, ubiS16 xNbPoints, ubiS16 xNbElements);
void GEO_vSetPointOfObject(GEO_tdstGeometricObject *p_stObj, MTH3D_tdstVector *p_stPoint, ubiS16 xIndex);
void GEO_vCreateElementCones(GEO_tdstGeometricObject *p_stObj, ubiS16 *p_xElem, ubiS16 xNbCones);
void GEO_vCreateElementSpheres(GEO_tdstGeometricObject *p_stObj, ubiS16 *p_xElem, ubiS16 xNbSpheres);
void GEO_vSetPointsOfIndexedCone(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xCone, ubiS16 xPoint1,
                                 ubiS16 xPoint2);
void GEO_vSetRadiusOfIndexedCone(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xCone, MTH_tdxReal xRadius);
void GEO_vSetVisualMaterialOfIndexedCone(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xCone,
                                         GLI_tdstMaterial *hMaterial);
void GEO_vSetCenterPointOfIndexedSphere(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xSphere,
                                        ubiS16 xPoint);
void GEO_vSetRadiusOfIndexedSphere(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xSphere,
                                   MTH_tdxReal xRadius);
void GEO_vSetVisualMaterialOfIndexedSphere(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xSphere,
                                           GLI_tdstMaterial *hMaterial);
void GEO_vEndModifyObject(GEO_tdstGeometricObject *p_stObj);
void GLI_xCreateMaterial(GLI_tdstMaterial **p_hMat);
void GLI_xSetMaterialAmbientCoef(GLI_tdstMaterial *p_stMat, GEO_tdstColor *p_stColor);
void GLI_xSetMaterialDiffuseCoef(GLI_tdstMaterial *p_stMat, GEO_tdstColor *p_stColor);
void GLI_xSetMaterialSpecularCoef(GLI_tdstMaterial *p_stMat, ubiS32 lExponent, GEO_tdstColor *p_stColor);
void GLI_xSetMaterialColor(GLI_tdstMaterial *p_stMat, GEO_tdstColor *p_stColor);
void GLI_xSetMaterialType(GLI_tdstMaterial *p_stMat, ubiU32 ulType);

/* Couleur (gris, alpha) | EN: Color (gray, alpha) */
static void fn_vSetGrey(GEO_tdstColor *p_stColor, MTH_tdxReal xGrey, MTH_tdxReal xAlpha)
{
    p_stColor->xR = xGrey;
    p_stColor->xG = xGrey;
    p_stColor->xB = xGrey;
    p_stColor->xA = xAlpha;
}

/* 0x186330 — cône court (de x - 0,1 à x) de rayon xRadius au point (xX, xY, xZ), matériau noir
 * EN: short cone (from x - 0.1 to x) of radius xRadius at point (xX, xY, xZ), black material */
GEO_tdstGeometricObject *fn_pCreateCone(MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ, MTH_tdxReal xRadius)
{
    GEO_tdstGeometricObject *p_stGeo;
    GLI_tdstMaterial *p_stMaterial;
    MTH3D_tdstVector stPoint;
    GEO_tdstColor stColor;
    ubiS16 xElement;

    GEO_vCreateGeometricObject(&p_stGeo, 2, 1);
    stPoint.xX = xX;
    stPoint.xY = xY;
    stPoint.xZ = xZ;
    GEO_vSetPointOfObject(p_stGeo, &stPoint, 0);
    stPoint.xY = xY;
    stPoint.xZ = xZ;
    stPoint.xX = xX - C_xConeLength;
    GEO_vSetPointOfObject(p_stGeo, &stPoint, 1);
    GEO_vCreateElementCones(p_stGeo, &xElement, 1);
    GEO_vSetPointsOfIndexedCone(p_stGeo, xElement, 0, 1, 0);
    GEO_vSetRadiusOfIndexedCone(p_stGeo, xElement, 0, xRadius);
    GLI_xCreateMaterial(&p_stMaterial);
    fn_vSetGrey(&stColor, 0.0f, 0.0f);
    GLI_xSetMaterialAmbientCoef(p_stMaterial, &stColor);
    fn_vSetGrey(&stColor, 0.0f, 0.0f);
    GLI_xSetMaterialDiffuseCoef(p_stMaterial, &stColor);
    fn_vSetGrey(&stColor, 0.0f, 0.0f);
    GLI_xSetMaterialSpecularCoef(p_stMaterial, 0, &stColor);
    fn_vSetGrey(&stColor, 0.0f, 0.0f);
    GLI_xSetMaterialColor(p_stMaterial, &stColor);
    GLI_xSetMaterialType(p_stMaterial, C_ulShapeMaterialType);
    GEO_vSetVisualMaterialOfIndexedCone(p_stGeo, xElement, 0, p_stMaterial);
    GEO_vEndModifyObject(p_stGeo);
    return p_stGeo;
}

/* 0x1864e0 — sphère de rayon xRadius centrée en (xX, xY, xZ), matériau gris
 * EN: sphere of radius xRadius centered at (xX, xY, xZ), gray material */
GEO_tdstGeometricObject *fn_pCreateSphere(MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ, MTH_tdxReal xRadius)
{
    GEO_tdstGeometricObject *p_stGeo;
    GLI_tdstMaterial *p_stMaterial;
    MTH3D_tdstVector stPoint;
    GEO_tdstColor stColor;
    ubiS16 xElement;

    GEO_vCreateGeometricObject(&p_stGeo, 1, 1);
    stPoint.xX = xX;
    stPoint.xY = xY;
    stPoint.xZ = xZ;
    GEO_vSetPointOfObject(p_stGeo, &stPoint, 0);
    GEO_vCreateElementSpheres(p_stGeo, &xElement, 1);
    GEO_vSetCenterPointOfIndexedSphere(p_stGeo, xElement, 0, 0);
    GEO_vSetRadiusOfIndexedSphere(p_stGeo, xElement, 0, xRadius);
    GLI_xCreateMaterial(&p_stMaterial);
    fn_vSetGrey(&stColor, 0.10000000149011612f, 0.0f);
    GLI_xSetMaterialAmbientCoef(p_stMaterial, &stColor);
    fn_vSetGrey(&stColor, 0.699999988079071f, 0.0f);
    GLI_xSetMaterialDiffuseCoef(p_stMaterial, &stColor);
    fn_vSetGrey(&stColor, 0.699999988079071f, 0.0f);
    GLI_xSetMaterialSpecularCoef(p_stMaterial, 0, &stColor);
    fn_vSetGrey(&stColor, 0.800000011920929f, -400000000.0f);
    GLI_xSetMaterialColor(p_stMaterial, &stColor);
    GLI_xSetMaterialType(p_stMaterial, C_ulShapeMaterialType);
    GEO_vSetVisualMaterialOfIndexedSphere(p_stGeo, xElement, 0, p_stMaterial);
    GEO_vEndModifyObject(p_stGeo);
    return p_stGeo;
}
