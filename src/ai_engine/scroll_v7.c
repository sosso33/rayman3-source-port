/*
 * scroll_v7.c — vitesse de défilement de la surface (matériau animé) touchée par un personnage, dans le repère du
 * personnage.
 * EN: scroll_v7.c — scroll speed of the surface (animated material) touched by a character, in the frame of the
 * character.
 */
#include "ai_engine.h"
#include "../dnm/dnm_types.h"

#define C_xSegmentFlag 1                      /* INT_fn_bIntersectSegmentWithFaceOfGeometricObject : une seule
                                                 intersection cherchée (supposé)
                                                 EN: INT_fn_bIntersectSegmentWithFaceOfGeometricObject: a single
                                                 intersection sought (assumed) */

/* Obstacle du compte rendu choisi par fn_vGetScrollSpeedMatCollided
 * EN: Obstacle of the report chosen by fn_vGetScrollSpeedMatCollided */
#define C_ulObstacleGround 1
#define C_ulObstacleWall 2
#define C_ulObstacleCharacter 3
#define C_ulObstacleWater 4
#define C_ulObstacleCeil 5

/* Point d'intersection rempli par INT (type opaque de src/int/int.h ; même disposition que
 * PIC_tdstDataOfElement de src/pic/pic.h, qui ne s'inclut pas avec int.h : à réunir)
 * EN: Intersection point filled by INT (opaque type of src/int/int.h; same layout as
 * PIC_tdstDataOfElement of src/pic/pic.h, which cannot be included with int.h: to be merged) */
typedef struct GLI_tdstDataOfElement GLI_tdstDataOfElement;
struct GLI_tdstDataOfElement {
    MTH3D_tdstVector stHit;                   /* +0x00 point touché | EN: +0x00 point touched */
    MTH_tdxReal xDistance;                    /* +0x0c */
    ubiS16 xElement;                          /* +0x10 élément touché (supposé) | EN: +0x10 element touched (assumed) */
    ubiS16 xFace;                             /* +0x12 face de l'élément (supposé)
                                               * EN: +0x12 face of the element (assumed) */
    ubiU8 aUnknown14[0x18 - 0x14];
};
struct GMT_tdstGameMaterial;
ACP_tdxBool GMT_fn_b_ulIsValid(struct GMT_tdstGameMaterial *hGameMat);
GEO_tdstGeometricObject *HIE_fn_p_stGetGeometricObjectFromSuperObject(HIE_tdstSuperObject *hSO);
void MAT_fn_vInvert(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc);
void MAT_fn_vApplyOnVector(MTH3D_tdstVector *p_stDst, MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stSrc);
ubiU8 INT_fn_bIntersectSegmentWithFaceOfGeometricObject(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stEnd,
                                                        MTH3D_tdstVector *p_stVector,
                                                        struct GEO_tdstGeometricObject *p_stObj, ubiS16 xMaxNb,
                                                        ubiS16 *p_xNb, GLI_tdstDataOfElement *p_stData);
ubiS32 GEO_vGetFaceSurfaceSpeed(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xFace,
                                MTH3D_tdstVector *p_stSpeed, ubiS32 lStage);

/* 0x1aeda0 — vitesse de défilement (texture animée) de la face touchée par l'obstacle ulObstacle du compte rendu de
 * la mécanique du perso (0 : obstacle, 1 : sol, 2 : mur, 3 : perso, 4 : eau, 5 : plafond), exprimée dans le
 * repère du perso ; nulle si rien n'est touché
 * EN: scroll speed (animated texture) of the face touched by obstacle ulObstacle of the report of
 * the character's mechanics (0: obstacle, 1: ground, 2: wall, 3: character, 4: water, 5: ceiling), expressed in
 * the frame of the character; zero if nothing is touched */
void fn_vGetScrollSpeedMatCollided(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stSpeed, ubiU32 ulObstacle,
                                   ubiS32 lStage)
{
    DNM_stDynamics *p_stDynamics;
    DNM_tdstReport *p_stReport;
    DNM_tdstObstacle *p_stObstacle;
    HIE_tdstSuperObject *hCollided;
    GEO_tdstGeometricObject *p_stGeo;
    MAT_tdstTransformation stInvert;
    MAT_tdstTransformation stInvertCharacter;
    MTH3D_tdstVector stLocalContact;
    MTH3D_tdstVector stLocalNormal;
    MTH3D_tdstVector stStart;
    MTH3D_tdstVector stEnd;
    MTH3D_tdstVector stDirection;
    MTH3D_tdstVector stFaceSpeed;
    MTH3D_tdstVector stWorldSpeed;
    GLI_tdstDataOfElement stData;
    ubiS16 xNbHits;

    p_stSpeed->xX = 0.0f;
    p_stSpeed->xY = 0.0f;
    p_stSpeed->xZ = 0.0f;
    if (M_hEngineObject(hSO)->h_Dynam == NULL)
        return;
    p_stDynamics = fn_p_stDynamGetDynamics(M_hEngineObject(hSO)->h_Dynam);
    if (p_stDynamics == NULL)
        return;
    p_stReport = p_stDynamics->m_pstReport;
    if (p_stReport == NULL)
        return;
    switch ((ubiS32)ulObstacle) {
    case C_ulObstacleGround: p_stObstacle = &p_stReport->m_stGround; break;
    case C_ulObstacleWall: p_stObstacle = &p_stReport->m_stWall; break;
    case C_ulObstacleCharacter: p_stObstacle = &p_stReport->m_stCharacter; break;
    case C_ulObstacleWater: p_stObstacle = &p_stReport->m_stWater; break;
    case C_ulObstacleCeil: p_stObstacle = &p_stReport->m_stCeil; break;
    default: p_stObstacle = &p_stReport->m_stObstacle; break;
    }
    if (!GMT_fn_b_ulIsValid(p_stObstacle->hCollidedMaterial))
        return;

    /* segment de part et d'autre du point de contact, le long de la normale, dans le repère de l'objet touché
     * EN: segment on both sides of the contact point, along the normal, in the frame of the touched object */
    hCollided = p_stObstacle->mp_stSupObj;
    p_stGeo = HIE_fn_p_stGetGeometricObjectFromSuperObject(hCollided);
    MAT_fn_vInvert(&stInvert, (MAT_tdstTransformation *)hCollided->hGlobalMatrix);
    MAT_fn_vApplyOnVertex(&stLocalContact, &stInvert, &p_stObstacle->m_stContact);
    MAT_fn_vApplyOnVector(&stLocalNormal, &stInvert, &p_stObstacle->m_stNorm);
    stStart = stLocalContact;
    stEnd = stLocalContact;
    stStart.xY = stStart.xY + stLocalNormal.xY;
    stEnd.xY = stEnd.xY - stLocalNormal.xY;
    stStart.xZ = stStart.xZ + stLocalNormal.xZ;
    stEnd.xZ = stEnd.xZ - stLocalNormal.xZ;
    stStart.xX = stStart.xX + stLocalNormal.xX;
    stEnd.xX = stEnd.xX - stLocalNormal.xX;
    stDirection.xX = stEnd.xX - stStart.xX;
    stDirection.xY = stEnd.xY - stStart.xY;
    stDirection.xZ = stEnd.xZ - stStart.xZ;
    INT_fn_bIntersectSegmentWithFaceOfGeometricObject(&stStart, &stEnd, &stDirection, p_stGeo, C_xSegmentFlag,
                                                      &xNbHits, &stData);
    if (xNbHits == 0)
        return;
    if (!(ubiU8)GEO_vGetFaceSurfaceSpeed(p_stGeo, stData.xElement, stData.xFace, &stFaceSpeed, lStage))
        return;
    MAT_fn_vApplyOnVector(&stWorldSpeed, (MAT_tdstTransformation *)hCollided->hGlobalMatrix, &stFaceSpeed);
    MAT_fn_vInvert(&stInvertCharacter, (MAT_tdstTransformation *)hSO->hGlobalMatrix);
    MAT_fn_vApplyOnVector(p_stSpeed, &stInvertCharacter, &stWorldSpeed);
}
