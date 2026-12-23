/*
 * wp.h — modules WP (points de passage), WPG (graphes de points de passage) et WPARCLST (listes d'arcs).
 * Types (points de passage, graphes, arcs) : wp_types.h.
 * EN: wp.h — WP (waypoints), WPG (waypoint graphs) and WPARCLST (arc lists) modules.
 * Types (waypoints, graphs, arcs): wp_types.h.
 */
#ifndef R3_WP_H
#define R3_WP_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../hie/hie.h"
#include "../gam/gam_engine_struct.h"
#include "wp_types.h"
#include "../platform/r3_port.h"
#include "../mat/mat.h"


/* WP */
ACP_tdxBool WP_fnb_WayPoint_IsDynamic(WP_tdstWayPoint *hWP);
void WP_fnv_WayPoint_GetVertex(WP_tdstWayPoint *hWP, MTH3D_tdstVector *p_stVertex);
void WP_fnv_WayPoint_SetVertex(WP_tdstWayPoint *hWP, MTH3D_tdstVector *p_stVertex);
void WP_fnv_WayPoint_SetRadius(WP_tdstWayPoint *hWP, MTH_tdxReal xRadius);
MTH_tdxReal WP_fnx_WayPoint_GetRadius(WP_tdstWayPoint *hWP);
void WP_fnv_WayPoint_ComputeLocation(WP_tdstWayPoint *hWP, MTH3D_tdstVector *p_stLocation);

/* WPARCLST */
ubiS32 WPARCLST_fn_lGetWeight(WP_tdstListOfArc *hList, WP_tdstGraphNode *hNode, ubiS32 *p_lWeight);
ubiS32 WPARCLST_fn_lChangeWeight(WP_tdstListOfArc *hList, WP_tdstGraphNode *hNode, ubiS32 lWeight);
ubiS32 WPARCLST_fn_lGetCapabilities(WP_tdstListOfArc *hList, WP_tdstGraphNode *hNode, ubiU32 *p_ulCapabilities);
ubiS32 WPARCLST_fn_lChangeCapabilities(WP_tdstListOfArc *hList, WP_tdstGraphNode *hNode, ubiU32 ulCapabilities,
                                       ubiS32 lMode);

/* WPG */
WP_tdstListOfArc *WPG_fn_hGetArcList(WP_tdstGraphNode *hNode);
WP_tdstWayPoint *WPG_fn_hGetWaypointOfGraph(WP_tdstGraph *hGraph, ubiS32 iIndex, ubiS32 *p_lTypeOfWP);
ubiS32 WPG_fn_lNumberOfWaypointOfGraph(WP_tdstGraph *hGraph);
void WPG_fn_vReinitGraph(WP_tdstGraph *hGraph);

/* ---- WPG (vague 2) ---- | EN: ---- WPG (wave 2) ---- */



WP_tdstGraph *WPG_fn_lBuildRandomPath(WP_tdstGraph *hGraph, WP_tdstWayPoint *hWP, ubiS32 bCircular);
ubiS32 WPG_fn_lAddWayPoint(WP_tdstGraph *hGraph, WP_tdstWayPoint *hWP, ubiS32 lTypeOfWP);
ubiS32 WPG_fn_lAddArcToWayPoint(WP_tdstGraph *hGraph, WP_tdstWayPoint *hFrom, WP_tdstWayPoint *hTo,
                                ubiS32 lWeight, ubiU32 ulCapabilities);
WP_tdstGraph *WPG_fn_hBuildOrderedPathFromAtoB(WP_tdstGraph *hGraph, WP_tdstGraphNode *hNodeA,
                                               WP_tdstGraphNode *hNodeB, ubiS32 iParam);
WP_tdstGraph *WPG_fn_hGetNearestGraph(MTH3D_tdstVector *p_stPosition);
void WPG_fn_vReinitAllGraphs(void);
ubiS32 WPG_fn_lGetLinkWeight(WP_tdstGraph *hGraph, WP_tdstWayPoint *hFrom, WP_tdstWayPoint *hTo,
                             ubiS32 *p_lWeight);
ubiS32 WPG_fn_lChangeLinkWeight(WP_tdstGraph *hGraph, WP_tdstWayPoint *hFrom, WP_tdstWayPoint *hTo,
                                ubiS32 lWeight);
ubiS32 WPG_fn_lGetLinkCapabilities(WP_tdstGraph *hGraph, WP_tdstWayPoint *hFrom, WP_tdstWayPoint *hTo,
                                   ubiU32 *p_ulCapabilities);
ubiS32 WPG_fn_lChangeLinkCapabilities(WP_tdstGraph *hGraph, WP_tdstWayPoint *hFrom, WP_tdstWayPoint *hTo,
                                      ubiU32 ulCapabilities, ubiS32 lMode);
void WPG_fn_vDestroy(WP_tdstGraph *hGraph);
void WPG_fn_vClearAllocMode(void);
void WPG_fn_vSetAllocMode(void);

/* ---- Fonctions d'autres modules (ou de WP) pas encore recompilées ----
 * EN: ---- Functions of other modules (or of WP) not yet rewritten ---- */
WP_tdstGraph *WPG_fn_lBuildOrderedPath(WP_tdstGraph *hGraph, WP_tdstWayPoint *hWP, ubiS32 bCircular, ubiS32 bRandom);
WP_tdstGraph *WPG_fn_lShortestPath(WP_tdstGraph *hGraph, WP_tdstWayPoint *hFrom, WP_tdstWayPoint *hTo,
                                   ubiU32 ulCapabilities);
ubiS32 WPG_fn_hRecursiveBuildBestOrderedPathFromAtoB(WP_tdstGraphNode *hNodeA, WP_tdstGraphNode *hNodeB,
                                                     WP_tdstGraphNode **a_hNodes, ubiS32 lNbNodes,
                                                     WP_tdstGraphNode **a_hPath, ubiS32 iParam);
MTH_tdxReal WPG_xGetCloserWPDistInGraph(WP_tdstGraph *hGraph, MTH3D_tdstVector *p_stPosition);
WP_tdstListOfArc *WPARCLST_fn_hInit(void);
void WPARCLST_fn_vAdd(WP_tdstListOfArc *hList, WP_tdstGraphNode *hNode, ubiS32 lWeight, ubiU32 ulCapabilities);
void WPARCLST_fn_vDestroy(WP_tdstListOfArc *hList);
void GAM_fn_vPushAllocMode(ubiS32 eLoadingMode);
void GAM_fn_vPopAllocMode(void);
ACP_tdxBool fn_bScriptTransitionDeallocationCondition(void);
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);
void HMU_fn_vFree(void **p_pvPointer, ubiU8 ucChannel);

#endif
