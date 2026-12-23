/*
 * wp.c — module WP : accès aux points de passage (feuilles).
 * EN: wp.c — WP module: access to waypoints (leaves).
 */
#include "wp.h"

/* 0x6fee0 : un point de passage est dynamique s'il est rattaché à un super-objet
 * EN: a waypoint is dynamic if it is attached to a superobject */
ACP_tdxBool WP_fnb_WayPoint_IsDynamic(WP_tdstWayPoint *hWP)
{
    return hWP->m_hSuperObject != NULL;
}

/* 0x70060 : position du point de passage | EN: position of the waypoint */
void WP_fnv_WayPoint_GetVertex(WP_tdstWayPoint *hWP, MTH3D_tdstVector *p_stVertex)
{
    p_stVertex->xX = hWP->m_stVertex.xX;
    p_stVertex->xY = hWP->m_stVertex.xY;
    p_stVertex->xZ = hWP->m_stVertex.xZ;
}

/* 0x6ffe0 : déplace le point de passage | EN: moves the waypoint */
void WP_fnv_WayPoint_SetVertex(WP_tdstWayPoint *hWP, MTH3D_tdstVector *p_stVertex)
{
    hWP->m_stVertex.xX = p_stVertex->xX;
    hWP->m_stVertex.xY = p_stVertex->xY;
    hWP->m_stVertex.xZ = p_stVertex->xZ;
}

/* 0x6ff40 : rayon du point de passage | EN: radius of the waypoint */
void WP_fnv_WayPoint_SetRadius(WP_tdstWayPoint *hWP, MTH_tdxReal xRadius)
{
    hWP->m_xRadius = xRadius;
}

/* 0x6ff90 0x96600 : rayon du point de passage (seconde copie dans le code de COL)
 * EN: radius of the waypoint (second copy in the COL code) */
MTH_tdxReal WP_fnx_WayPoint_GetRadius(WP_tdstWayPoint *hWP)
{
    return hWP->m_xRadius;
}

/* 0x6fe10 : position du point de passage dans le monde (dynamique : transformée par la matrice globale de
 * son super-objet)
 * EN: position of the waypoint in the world (dynamic: transformed by the global matrix of its superobject) */
void WP_fnv_WayPoint_ComputeLocation(WP_tdstWayPoint *hWP, MTH3D_tdstVector *p_stLocation)
{
    MTH3D_tdstVector stVertex;

    if (hWP->m_hSuperObject != NULL) {
        stVertex.xX = hWP->m_stVertex.xX;
        stVertex.xY = hWP->m_stVertex.xY;
        stVertex.xZ = hWP->m_stVertex.xZ;
        MAT_fn_vApplyOnVertex(p_stLocation, (MAT_tdstTransformation *)hWP->m_hSuperObject->hGlobalMatrix, &stVertex);
    } else {
        p_stLocation->xX = hWP->m_stVertex.xX;
        p_stLocation->xY = hWP->m_stVertex.xY;
        p_stLocation->xZ = hWP->m_stVertex.xZ;
    }
}
