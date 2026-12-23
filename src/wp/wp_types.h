/*
 * wp_types.h — modules WP et WPG : points de passage, graphes, arcs, liste des graphes du niveau, listes de types
 * de points de passage. Seulement des types (inclus aussi par l'IA).
 * Dispositions : templates WP_tdstWayPoint, WP_tdstGraph, WP_tdstGraphNode, WP_tdstListOfArc, WP_tdstWayArc,
 * confirmées par les accès du code.
 *
 * EN: wp_types.h — WP and WPG modules: waypoints, graphs, arcs, list of the level's graphs, lists of waypoint
 * types. Only types (also included by the AI).
 * Layouts: templates WP_tdstWayPoint, WP_tdstGraph, WP_tdstGraphNode, WP_tdstListOfArc, WP_tdstWayArc,
 * confirmed by the code's accesses.
 */
#ifndef R3_WP_TYPES_H
#define R3_WP_TYPES_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../hie/hie.h"

typedef struct WP_tdstWayPoint {
    MTH3D_tdstVector m_stVertex;                     /* +0x00 */
    MTH_tdxReal m_xRadius;                           /* +0x0c */
    HIE_tdstSuperObject *m_hSuperObject;             /* +0x10 non nul : point de passage dynamique
                                                      * EN: +0x10 non-null: dynamic waypoint */
} WP_tdstWayPoint;
R3_CHECK_OFFSET(WP_tdstWayPoint, m_hSuperObject, 0x10);

typedef struct WP_tdstWayArc WP_tdstWayArc;
typedef struct WP_tdstGraphNode WP_tdstGraphNode;

/* Ancre LST2 des arcs partant d'un nœud | EN: LST2 anchor of the arcs starting from a node */
typedef struct WP_tdstListOfArc {
    WP_tdstWayArc *hFirstElement;                    /* +0x00 */
    WP_tdstWayArc *hLastElement;                     /* +0x04 */
    ubiS32 lNumberOfElements;                        /* +0x08 */
} WP_tdstListOfArc;

struct WP_tdstWayArc {
    WP_tdstWayArc *hNextBrother;                     /* +0x00 */
    WP_tdstWayArc *hPrevBrother;                     /* +0x04 */
    WP_tdstListOfArc *hFather;                       /* +0x08 */
    WP_tdstGraphNode *m_hNode;                       /* +0x0c nœud d'arrivée | EN: +0x0c arrival node */
    ubiU32 m_ulCapability;                           /* +0x10 */
    ubiU32 m_ulCapabilityInit;                       /* +0x14 */
    ubiS32 m_lWeight;                                /* +0x18 */
    ubiS32 m_lWeightInit;                            /* +0x1c */
};
R3_CHECK_OFFSET(WP_tdstWayArc, m_lWeightInit, 0x1c);

/* Ancre LST2 des nœuds d'un graphe | EN: LST2 anchor of a graph's nodes */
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

/* Maillon de la liste des graphes du niveau (g_stEngineStructure +0x1b50)
 * EN: Link of the list of the level's graphs (g_stEngineStructure +0x1b50) */
typedef struct WPG_tdstListOfGraphs WPG_tdstListOfGraphs;
struct WPG_tdstListOfGraphs {
    WP_tdstGraph *hGraph;                            /* +0x00 */
    WPG_tdstListOfGraphs *hNext;                     /* +0x04 */
};

/* Ancienne vue, plus employée : fn_p_stMiscFuncOnTypeOfWP et fn_p_stMiscProcOnTypeOfWP la prenaient pour une liste de
 * types ; c'est en fait WP_tdstGraphNode vu en 32 bits (suivant +0, point +0x0c, type +0x10). Fausse en natif.
 * EN: Old view, no longer used: fn_p_stMiscFuncOnTypeOfWP and fn_p_stMiscProcOnTypeOfWP took it for a list of
 * types; it is in fact WP_tdstGraphNode seen in 32 bits (next +0, point +0x0c, type +0x10). Wrong in
 * native. */
typedef struct WP_tdstTypeOfWP {
    struct WP_tdstTypeOfWP *p_stNext;                /* +0x00 */
    ubiU8 aUnknown04[8];
    ubiU32 ulType;                                   /* +0x0c clé | EN: +0x0c key */
    ubiU32 ulCapabilities;                           /* +0x10 masque associé | EN: +0x10 associated mask */
} WP_tdstTypeOfWP;
R3_CHECK_OFFSET(WP_tdstTypeOfWP, ulCapabilities, 0x10);

#endif
