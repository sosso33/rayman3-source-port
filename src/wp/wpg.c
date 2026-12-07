/*
 * wpg.c — module WPG : parcours des graphes de points de passage (feuilles).
 */
#include "wp.h"

/* 0x6db40 : liste des arcs partant du nœud (NULL pour un nœud nul) */
WP_tdstListOfArc *WPG_fn_hGetArcList(WP_tdstGraphNode *hNode)
{
    if (hNode == NULL)
        return NULL;
    return hNode->m_hListOfArc;
}

/* 0x6dba0 : point de passage du iIndex-ième nœud du graphe et type du nœud (pas de contrôle de borne) */
WP_tdstWayPoint *WPG_fn_hGetWaypointOfGraph(WP_tdstGraph *hGraph, ubiS32 iIndex, ubiS32 *p_lTypeOfWP)
{
    WP_tdstGraphNode *hNode = hGraph->hFirstElement;
    ubiS32 i;

    for (i = 0; i < iIndex; i++)
        hNode = hNode->hNextBrother;
    *p_lTypeOfWP = hNode->m_lTypeOfWP;
    return hNode->m_hWayPoint;
}

/* 0x6dc50 : nombre de nœuds du graphe */
ubiS32 WPG_fn_lNumberOfWaypointOfGraph(WP_tdstGraph *hGraph)
{
    return hGraph->lNumberOfElements;
}

/* 0x6f360 : remet chaque nœud et chaque arc du graphe dans son état initial (type, capacités, poids) */
void WPG_fn_vReinitGraph(WP_tdstGraph *hGraph)
{
    WP_tdstGraphNode *hNode;
    WP_tdstWayArc *hArc;

    if (hGraph == NULL)
        return;
    for (hNode = hGraph->hFirstElement; hNode != NULL; hNode = hNode->hNextBrother) {
        hNode->m_lTypeOfWP = hNode->m_lTypeOfWPInit;
        for (hArc = hNode->m_hListOfArc->hFirstElement; hArc != NULL; hArc = hArc->hNextBrother) {
            hArc->m_ulCapability = hArc->m_ulCapabilityInit;
            hArc->m_lWeight = hArc->m_lWeightInit;
        }
    }
}
