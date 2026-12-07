/*
 * wp.h — modules WP (points de passage), WPG (graphes de points de passage) et WPARCLST (listes d'arcs).
 * Dispositions : templates WP_tdstWayPoint, WP_tdstGraph, WP_tdstGraphNode, WP_tdstListOfArc, WP_tdstWayArc,
 * confirmées par les accès du code.
 */
#ifndef R3_WP_H
#define R3_WP_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../hie/hie.h"

typedef struct WP_tdstWayPoint {
    MTH3D_tdstVector m_stVertex;                     /* +0x00 */
    MTH_tdxReal m_xRadius;                           /* +0x0c */
    HIE_tdstSuperObject *m_hSuperObject;             /* +0x10 non nul : point de passage dynamique */
} WP_tdstWayPoint;
R3_CHECK_OFFSET(WP_tdstWayPoint, m_hSuperObject, 0x10);

typedef struct WP_tdstWayArc WP_tdstWayArc;
typedef struct WP_tdstGraphNode WP_tdstGraphNode;

/* Ancre LST2 des arcs partant d'un nœud */
typedef struct WP_tdstListOfArc {
    WP_tdstWayArc *hFirstElement;                    /* +0x00 */
    WP_tdstWayArc *hLastElement;                     /* +0x04 */
    ubiS32 lNumberOfElements;                        /* +0x08 */
} WP_tdstListOfArc;

struct WP_tdstWayArc {
    WP_tdstWayArc *hNextBrother;                     /* +0x00 */
    WP_tdstWayArc *hPrevBrother;                     /* +0x04 */
    WP_tdstListOfArc *hFather;                       /* +0x08 */
    WP_tdstGraphNode *m_hNode;                       /* +0x0c nœud d'arrivée */
    ubiU32 m_ulCapability;                           /* +0x10 */
    ubiU32 m_ulCapabilityInit;                       /* +0x14 */
    ubiS32 m_lWeight;                                /* +0x18 */
    ubiS32 m_lWeightInit;                            /* +0x1c */
};
R3_CHECK_OFFSET(WP_tdstWayArc, m_lWeightInit, 0x1c);

/* Ancre LST2 des nœuds d'un graphe */
typedef struct WP_tdstGraph {
    WP_tdstGraphNode *hFirstElement;                 /* +0x00 */
    WP_tdstGraphNode *hLastElement;                  /* +0x04 */
    ubiS32 lNumberOfElements;                        /* +0x08 */
} WP_tdstGraph;

struct WP_tdstGraphNode {
    WP_tdstGraphNode *hNextBrother;                  /* +0x00 */
    WP_tdstGraphNode *hPrevBrother;                  /* +0x04 */
    WP_tdstGraph *hFather;                           /* +0x08 */
    WP_tdstWayPoint *m_hWayPoint;                    /* +0x0c */
    ubiS32 m_lTypeOfWP;                              /* +0x10 */
    ubiS32 m_lTypeOfWPInit;                          /* +0x14 */
    WP_tdstListOfArc *m_hListOfArc;                  /* +0x18 */
};
R3_CHECK_OFFSET(WP_tdstGraphNode, m_hListOfArc, 0x18);

/* WP */
ACP_tdxBool WP_fnb_WayPoint_IsDynamic(WP_tdstWayPoint *hWP);
void WP_fnv_WayPoint_GetVertex(WP_tdstWayPoint *hWP, MTH3D_tdstVector *p_stVertex);
void WP_fnv_WayPoint_SetVertex(WP_tdstWayPoint *hWP, MTH3D_tdstVector *p_stVertex);
void WP_fnv_WayPoint_SetRadius(WP_tdstWayPoint *hWP, MTH_tdxReal xRadius);
MTH_tdxReal WP_fnx_WayPoint_GetRadius(WP_tdstWayPoint *hWP);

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

/* ---- WPG (vague 2) ---- */

/* Maillon de la liste des graphes du niveau (g_stEngineStructure +0x1b50) */
typedef struct WPG_tdstListOfGraphs WPG_tdstListOfGraphs;
struct WPG_tdstListOfGraphs {
    WP_tdstGraph *hGraph;                            /* +0x00 */
    WPG_tdstListOfGraphs *hNext;                     /* +0x04 */
};

/* Vue partielle de g_stEngineStructure : à déplacer dans src/gam */
typedef struct WPG_tdstEngineStructure {
    ubiU8 aPad0000[0x1b50];
    WPG_tdstListOfGraphs *hListOfGraphs;             /* +0x1b50 graphes du niveau */
} WPG_tdstEngineStructure;
R3_CHECK_OFFSET(WPG_tdstEngineStructure, hListOfGraphs, 0x1b50);

ubiS32 WPG_fn_lBuildRandomPath(WP_tdstGraph *hGraph, WP_tdstWayPoint *hWP, ubiS32 iParam);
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

/* ---- Fonctions d'autres modules (ou de WP) pas encore recompilées ---- */
ubiS32 WPG_fn_lBuildOrderedPath(WP_tdstGraph *hGraph, WP_tdstWayPoint *hWP, ubiS32 iParam, ubiS32 bRandom);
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
