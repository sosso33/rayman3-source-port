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

/* ---- vague 4 ---- */

#define WPG_C_ucMemoryChannelPath 1
#define WPG_C_lInfiniteWeight 0x7FFFFFFF

/* Distance du point de passage du nœud à la position */
static MTH_tdxReal WPG_fn_xNodeDistance(WP_tdstGraphNode *hNode, MTH3D_tdstVector *p_stPosition)
{
    MTH3D_tdstVector stLocation;
    MTH_tdxReal xDX, xDY, xDZ;

    WP_fnv_WayPoint_ComputeLocation(hNode->m_hWayPoint, &stLocation);
    xDY = stLocation.xY - p_stPosition->xY;
    xDX = stLocation.xX - p_stPosition->xX;
    xDZ = stLocation.xZ - p_stPosition->xZ;
    return (MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY)));
}

/* 0x6f0e0 : distance de la position au point de passage le plus proche du graphe (le graphe doit avoir au
 * moins un nœud). Chaque nœud est retrouvé en reparcourant la liste depuis le début, comme l'original. */
MTH_tdxReal WPG_xGetCloserWPDistInGraph(WP_tdstGraph *hGraph, MTH3D_tdstVector *p_stPosition)
{
    ubiS32 lNbNodes = hGraph->lNumberOfElements;
    MTH_tdxReal xBest, xDist;
    WP_tdstGraphNode *hNode;
    ubiS32 i, j;

    xBest = WPG_fn_xNodeDistance(hGraph->hFirstElement, p_stPosition);
    for (i = 1; i < lNbNodes; i++) {
        hNode = hGraph->hFirstElement;
        for (j = 0; j < i; j++)
            hNode = hNode->hNextBrother;
        xDist = WPG_fn_xNodeDistance(hNode, p_stPosition);
        xBest = (xDist - xBest >= 0.0f) ? xBest : xDist;
    }
    return xBest;
}

/* Copie de chemin (copie mémoire en ligne de CodeWarrior : 4 et 8 octets copiés directement, sinon
 * BlockMoveData) */
static void WPG_fn_vCopyPath(WP_tdstGraphNode **a_hDst, WP_tdstGraphNode **a_hSrc, ubiS32 lSize)
{
    if (lSize == 4)
        R3_CopyWord(a_hDst, a_hSrc);
    else if (lSize == 8) {
        R3_CopyWord(&a_hDst[0], &a_hSrc[0]);
        R3_CopyWord(&a_hDst[1], &a_hSrc[1]);
    } else
        R3_MemMove(a_hDst, a_hSrc, (unsigned long)lSize);
}

/* 0x6e6a0 : meilleur chemin de hNodeA à hNodeB (recherche récursive exhaustive) parmi les nœuds de a_hNodes,
 * écrit dans a_hPath de B vers A ; renvoie le nombre de nœuds du chemin (0 si aucun). hNodeA est retiré de
 * a_hNodes (première entrée de même point de passage). Arc direct A -> B : chemin de longueur 1. Sinon, pour
 * chaque nœud restant relié à A (premier arc trouvé), chemin récursif depuis ce nœud ; le meilleur poids
 * d'arc (ou un tirage aléatoire si iRandom) l'emporte. */
ubiS32 WPG_fn_hRecursiveBuildBestOrderedPathFromAtoB(WP_tdstGraphNode *hNodeA, WP_tdstGraphNode *hNodeB,
                                                     WP_tdstGraphNode **a_hNodes, ubiS32 lNbNodes,
                                                     WP_tdstGraphNode **a_hPath, ubiS32 iRandom)
{
    WP_tdstGraphNode **a_hSubPath;
    WP_tdstWayArc *hArc;
    ubiU32 ulCapabilities;
    ubiS32 lWeight, lBest = WPG_C_lInfiniteWeight, lResult = 0, lSub, lValue, lStatus, i;

    a_hSubPath = (WP_tdstGraphNode **)HMU_fn_p_vMalloc((ubiU32)lNbNodes * 4, WPG_C_ucMemoryChannelPath);
    for (i = 0; i < lNbNodes; i++) {
        if (a_hNodes[i] != NULL && hNodeA->m_hWayPoint == a_hNodes[i]->m_hWayPoint) {
            a_hNodes[i] = NULL;
            break;
        }
    }
    lStatus = (hNodeA != NULL && hNodeB != NULL)
                  ? WPARCLST_fn_lGetCapabilities(hNodeA->m_hListOfArc, hNodeB, &ulCapabilities)
                  : -1;
    if (lStatus != -1) {
        lStatus = (hNodeA != NULL && hNodeB != NULL)
                      ? WPARCLST_fn_lGetWeight(hNodeA->m_hListOfArc, hNodeB, &lWeight)
                      : -1;
    }
    if (lStatus != -1) {
        lResult = 1;
    } else {
        for (i = 0; i < lNbNodes; i++) {
            if (a_hNodes[i] == NULL || hNodeA->m_hListOfArc == NULL)
                continue;
            for (hArc = hNodeA->m_hListOfArc->hFirstElement; hArc != NULL; hArc = hArc->hNextBrother) {
                if (hArc->m_hNode != a_hNodes[i])
                    continue;
                ulCapabilities = hArc->m_ulCapability;
                lWeight = hArc->m_lWeight;
                lSub = WPG_fn_hRecursiveBuildBestOrderedPathFromAtoB(a_hNodes[i], hNodeB, a_hNodes, lNbNodes,
                                                                     a_hSubPath, iRandom);
                if (lSub == 0)
                    break;
                lValue = iRandom ? rand() % WPG_C_lInfiniteWeight : lWeight;
                if (lValue < lBest) {
                    lResult = lSub + 1;
                    lBest = lValue;
                    WPG_fn_vCopyPath(a_hPath, a_hSubPath, (lResult - 1) * 4);
                }
                break;
            }
        }
    }
    if (lResult >= 1)
        a_hPath[lResult - 1] = hNodeA;
    HMU_fn_vFree((void **)&a_hSubPath, WPG_C_ucMemoryChannelPath);
    return lResult;
}
