/*
 * wpg.c — module WPG : parcours des graphes de points de passage (feuilles).
 * EN: wpg.c — WPG module: traversal of waypoint graphs (leaves).
 */
#include "wp.h"

/* 0x6db40 : liste des arcs partant du nœud (NULL pour un nœud nul)
 * EN: list of the arcs starting from the node (NULL for a null node) */
WP_tdstListOfArc *WPG_fn_hGetArcList(WP_tdstGraphNode *hNode)
{
    if (hNode == NULL)
        return NULL;
    return hNode->m_hListOfArc;
}

/* 0x6dba0 : point de passage du iIndex-ième nœud du graphe et type du nœud (pas de contrôle de borne)
 * EN: waypoint of the iIndex-th node of the graph and type of the node (no bounds check) */
WP_tdstWayPoint *WPG_fn_hGetWaypointOfGraph(WP_tdstGraph *hGraph, ubiS32 iIndex, ubiS32 *p_lTypeOfWP)
{
    WP_tdstGraphNode *hNode = hGraph->hFirstElement;
    ubiS32 i;

    for (i = 0; i < iIndex; i++)
        hNode = hNode->hNextBrother;
    *p_lTypeOfWP = hNode->m_lTypeOfWP;
    return hNode->m_hWayPoint;
}

/* 0x6dc50 : nombre de nœuds du graphe | EN: number of nodes of the graph */
ubiS32 WPG_fn_lNumberOfWaypointOfGraph(WP_tdstGraph *hGraph)
{
    return hGraph->lNumberOfElements;
}

/* 0x6f360 : remet chaque nœud et chaque arc du graphe dans son état initial (type, capacités, poids)
 * EN: puts each node and each arc of the graph back in its initial state (type, capabilities, weights) */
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

/* ---- vague 4 ---- | EN: ---- wave 4 ---- */

#define WPG_C_ucMemoryChannelPath 1
#define WPG_C_lInfiniteWeight 0x7FFFFFFF

/* Distance du point de passage du nœud à la position | EN: Distance from the node's waypoint to the position */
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
 * moins un nœud). Chaque nœud est retrouvé en reparcourant la liste depuis le début, comme l'original.
 * EN: distance from the position to the closest waypoint of the graph (the graph must have at least one node).
 * Each node is found again by traversing the list from the start, like the original. */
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
 * BlockMoveData)
 * EN: Path copy (CodeWarrior's inline memory copy: 4 and 8 bytes copied directly, otherwise BlockMoveData) */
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
 * d'arc (ou un tirage aléatoire si iRandom) l'emporte.
 *
 * EN: best path from hNodeA to hNodeB (exhaustive recursive search) among the nodes of a_hNodes, written into
 * a_hPath from B to A; returns the number of nodes of the path (0 if none). hNodeA is removed from a_hNodes
 * (first entry with the same waypoint). Direct arc A -> B: path of length 1. Otherwise, for each remaining
 * node linked to A (first arc found), recursive path from that node; the best arc weight (or a random draw
 * if iRandom) wins. */
ubiS32 WPG_fn_hRecursiveBuildBestOrderedPathFromAtoB(WP_tdstGraphNode *hNodeA, WP_tdstGraphNode *hNodeB,
                                                     WP_tdstGraphNode **a_hNodes, ubiS32 lNbNodes,
                                                     WP_tdstGraphNode **a_hPath, ubiS32 iRandom)
{
    WP_tdstGraphNode **a_hSubPath;
    WP_tdstWayArc *hArc;
    ubiU32 ulCapabilities;
    ubiS32 lWeight, lBest = WPG_C_lInfiniteWeight, lResult = 0, lSub, lValue, lStatus, i;

    a_hSubPath = (WP_tdstGraphNode **)HMU_fn_p_vMalloc((ubiU32)lNbNodes * sizeof(WP_tdstGraphNode *), WPG_C_ucMemoryChannelPath);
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
                    WPG_fn_vCopyPath(a_hPath, a_hSubPath, (lResult - 1) * (ubiS32)sizeof(WP_tdstGraphNode *));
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

/* ---- vague 6 ---- | EN: ---- wave 6 ---- */

#define WPG_C_lNoIndex (-1)

/* Nouveau graphe vide (mémoire du niveau) | EN: New empty graph (level memory) */
static WP_tdstGraph *WPG_fn_hNewEmptyGraph(void)
{
    WP_tdstGraph *hGraph;

    GAM_fn_vPushAllocMode(2 /* GAM_eLoadingMode : mémoire du niveau (supposé) | EN: GAM_eLoadingMode: level memory (assumed) */);
    hGraph = (WP_tdstGraph *)HMU_fn_p_vMalloc(sizeof(*hGraph), WPG_C_ucMemoryChannelPath);
    if (hGraph != NULL) {
        hGraph->hFirstElement = NULL;
        hGraph->hLastElement = NULL;
        hGraph->lNumberOfElements = 0;
    }
    GAM_fn_vPopAllocMode();
    return hGraph;
}

/* Valeur de comparaison d'un arc : son poids, ou un tirage aléatoire en mode aléatoire
 * EN: Comparison value of an arc: its weight, or a random draw in random mode */
static ubiS32 WPG_fn_lArcValue(ubiS32 bRandom, ubiS32 lWeight)
{
    return bRandom ? rand() % WPG_C_lInfiniteWeight : lWeight;
}

/* Capacités puis poids de l'arc hFrom -> hTo (-1 si un nœud est nul ou si l'arc manque)
 * EN: Capabilities then weight of the arc hFrom -> hTo (-1 if a node is null or if the arc is missing) */
static ubiS32 WPG_fn_lGetArc(WP_tdstGraphNode *hFrom, WP_tdstGraphNode *hTo, ubiU32 *p_ulCapabilities,
                             ubiS32 *p_lWeight)
{
    if (hFrom == NULL || hTo == NULL || WPARCLST_fn_lGetCapabilities(hFrom->m_hListOfArc, hTo, p_ulCapabilities) == -1)
        return -1;
    if (hFrom == NULL || hTo == NULL)
        return -1;
    return WPARCLST_fn_lGetWeight(hFrom->m_hListOfArc, hTo, p_lWeight);
}

/* 0x6dd20 : chemin qui parcourt le graphe en partant du nœud de hWP : à chaque pas, l'arc de plus petit poids (ou
 * de plus petit tirage si bRandom) vers un nœud pas encore visité. Le nœud de départ n'est pas candidat dans la
 * boucle ; en mode aléatoire, un dernier tirage sur l'arc de retour vers le départ peut arrêter le parcours. Le
 * nouveau graphe relie chaque nœud au précédent, et le dernier nœud au départ. Sans arc de retour et si
 * bCircular, le résultat est celui de WPG_fn_hBuildOrderedPathFromAtoB (départ -> départ). NULL si hWP n'est pas
 * dans le graphe (0 aussi pour un graphe vide).
 *
 * EN: path that traverses the graph starting from the node of hWP: at each step, the arc of smallest weight (or
 * of smallest draw if bRandom) toward a node not yet visited. The start node is not a candidate in the
 * loop; in random mode, a last draw on the return arc to the start may stop the traversal. The new graph
 * links each node to the previous one, and the last node to the start. Without a return arc and if
 * bCircular, the result is that of WPG_fn_hBuildOrderedPathFromAtoB (start -> start). NULL if hWP is not in
 * the graph (0 also for an empty graph). */
WP_tdstGraph *WPG_fn_lBuildOrderedPath(WP_tdstGraph *hGraph, WP_tdstWayPoint *hWP, ubiS32 bCircular, ubiS32 bRandom)
{
    ubiS32 lNbNodes = hGraph->lNumberOfElements;
    WP_tdstGraphNode **a_hNodes;     /* nœuds, le départ en tête ; un nœud quitté est effacé
                                      * EN: nodes, the start at the head; a node that is left is cleared */
    WP_tdstWayPoint **a_hWayPoints;  /* chemin : points de passage | EN: path: waypoints */
    ubiS32 *a_lTypes;                /* chemin : types des nœuds | EN: path: node types */
    ubiU32 *a_ulCapabilities;        /* chemin : capacités de l'arc qui mène au nœud
                                      * EN: path: capabilities of the arc leading to the node */
    ubiS32 *a_lWeights;              /* chemin : poids de l'arc qui mène au nœud
                                      * EN: path: weight of the arc leading to the node */
    WP_tdstGraphNode *hNode, *hStart;
    WP_tdstGraph *hNewGraph = NULL;
    ubiS32 lStartIndex, lIndex, k, i, lValue;
    ubiS32 lLast = 0, lCurrent = 0, lBest, lBestIndex;
    ubiS32 lBestWeight, lWeight;
    ubiU32 ulBestCapabilities = 0, ulCapabilities;

    if (lNbNodes == 0)
        return NULL;
    a_hNodes = (WP_tdstGraphNode **)HMU_fn_p_vMalloc((ubiU32)lNbNodes * sizeof(WP_tdstGraphNode *), WPG_C_ucMemoryChannelPath);
    a_hWayPoints = (WP_tdstWayPoint **)HMU_fn_p_vMalloc((ubiU32)lNbNodes * sizeof(WP_tdstWayPoint *), WPG_C_ucMemoryChannelPath);
    a_lTypes = (ubiS32 *)HMU_fn_p_vMalloc((ubiU32)lNbNodes * 4, WPG_C_ucMemoryChannelPath);
    a_ulCapabilities = (ubiU32 *)HMU_fn_p_vMalloc((ubiU32)lNbNodes * 4, WPG_C_ucMemoryChannelPath);
    a_lWeights = (ubiS32 *)HMU_fn_p_vMalloc((ubiU32)lNbNodes * 4, WPG_C_ucMemoryChannelPath);

    /* nœud de départ | EN: start node */
    lStartIndex = WPG_C_lNoIndex;
    for (hNode = hGraph->hFirstElement, i = 0; hNode != NULL; hNode = hNode->hNextBrother, i++) {
        if (hNode->m_hWayPoint == hWP) {
            lStartIndex = i;
            a_hNodes[0] = hNode;
            break;
        }
    }
    if (lStartIndex != WPG_C_lNoIndex) {
        /* les autres nœuds, dans l'ordre du graphe à partir du suivant du départ (liste reparcourue à chaque fois)
         * EN: the other nodes, in graph order from the one following the start (list traversed again each time) */
        k = lStartIndex + 1;
        while (k != WPG_C_lNoIndex) {
            lIndex = k % lNbNodes;
            hNode = hGraph->hFirstElement;
            for (i = 0; i < lIndex; i++)
                hNode = hNode->hNextBrother;
            a_hNodes[(k - lStartIndex) % lNbNodes] = hNode;
            k++;
            if (lStartIndex == k % lNbNodes)
                k = WPG_C_lNoIndex;
        }

        hStart = a_hNodes[0];
        a_hWayPoints[0] = hStart->m_hWayPoint;
        a_lTypes[0] = a_hNodes[0]->m_lTypeOfWP;
        do {
            lBest = WPG_C_lInfiniteWeight;
            lBestWeight = WPG_C_lInfiniteWeight;
            lBestIndex = WPG_C_lNoIndex;
            for (i = 1; i < lNbNodes; i++) {
                if (i == lCurrent)
                    continue;
                if (WPG_fn_lGetArc(a_hNodes[lCurrent], a_hNodes[i], &ulCapabilities, &lWeight) == -1)
                    continue;
                lValue = WPG_fn_lArcValue(bRandom, lWeight);
                if (lValue < lBest) {
                    lBestWeight = lWeight;
                    lBest = lValue;
                    lBestIndex = i;
                    ulBestCapabilities = ulCapabilities;
                }
            }
            /* en mode aléatoire, le retour au départ peut l'emporter : fin du parcours
             * EN: in random mode, the return to the start may win: end of the traversal */
            if (bRandom && WPG_fn_lGetArc(a_hNodes[lCurrent], hStart, &ulCapabilities, &lWeight) != -1
                && rand() % WPG_C_lInfiniteWeight < lBest)
                lBestIndex = WPG_C_lNoIndex;
            if (lBestIndex != WPG_C_lNoIndex) {
                lLast++;
                a_hWayPoints[lLast] = a_hNodes[lBestIndex]->m_hWayPoint;
                a_lTypes[lLast] = a_hNodes[lBestIndex]->m_lTypeOfWP;
                a_ulCapabilities[lLast] = ulBestCapabilities;
                a_lWeights[lLast] = lBestWeight;
                a_hNodes[lCurrent] = NULL;
                lCurrent = lBestIndex;
            }
        } while (lBestIndex != WPG_C_lNoIndex);

        /* arc du dernier nœud vers le départ | EN: arc from the last node to the start */
        a_ulCapabilities[0] = 0;
        a_lWeights[0] = 0;
        if (WPG_fn_lGetArc(a_hNodes[lCurrent], hStart, &ulCapabilities, &lWeight) != -1) {
            a_ulCapabilities[0] = ulCapabilities;
            a_lWeights[0] = lWeight;
        } else if (bCircular) {
            HMU_fn_vFree((void **)&a_hNodes, WPG_C_ucMemoryChannelPath);
            HMU_fn_vFree((void **)&a_hWayPoints, WPG_C_ucMemoryChannelPath);
            HMU_fn_vFree((void **)&a_lTypes, WPG_C_ucMemoryChannelPath);
            HMU_fn_vFree((void **)&a_ulCapabilities, WPG_C_ucMemoryChannelPath);
            HMU_fn_vFree((void **)&a_lWeights, WPG_C_ucMemoryChannelPath);
            return WPG_fn_hBuildOrderedPathFromAtoB(hGraph, hStart, hStart, bRandom);
        }

        /* nouveau graphe, nœuds du dernier au départ ; arcs nœud -> suivant du chemin
         * EN: new graph, nodes from last to start; arcs node -> next of the path */
        hNewGraph = WPG_fn_hNewEmptyGraph();
        WPG_fn_lAddWayPoint(hNewGraph, a_hWayPoints[lLast], a_lTypes[lLast]);
        for (i = lLast - 1; i >= 0; i--) {
            WPG_fn_lAddWayPoint(hNewGraph, a_hWayPoints[i], a_lTypes[i]);
            WPG_fn_lAddArcToWayPoint(hNewGraph, a_hWayPoints[i], a_hWayPoints[i + 1], a_lWeights[i + 1],
                                     a_ulCapabilities[i + 1]);
        }
        WPG_fn_lAddArcToWayPoint(hNewGraph, a_hNodes[lCurrent]->m_hWayPoint, a_hWayPoints[0], a_lWeights[0],
                                 a_ulCapabilities[0]);
    }
    HMU_fn_vFree((void **)&a_hNodes, WPG_C_ucMemoryChannelPath);
    HMU_fn_vFree((void **)&a_hWayPoints, WPG_C_ucMemoryChannelPath);
    HMU_fn_vFree((void **)&a_lTypes, WPG_C_ucMemoryChannelPath);
    HMU_fn_vFree((void **)&a_ulCapabilities, WPG_C_ucMemoryChannelPath);
    HMU_fn_vFree((void **)&a_lWeights, WPG_C_ucMemoryChannelPath);
    return hNewGraph;
}

/* Copie mémoire en ligne de CodeWarrior (tailles 1, 2, 4 et 8 copiées directement, sinon BlockMoveData)
 * EN: CodeWarrior's inline memory copy (sizes 1, 2, 4 and 8 copied directly, otherwise BlockMoveData) */
static void WPG_fn_vCopyBlock(void *p_vDst, void *p_vSrc, ubiS32 lSize)
{
    switch (lSize) {
    case 1:
        *(ubiU8 *)p_vDst = *(ubiU8 *)p_vSrc;
        break;
    case 2:
        *(ubiU16 *)p_vDst = *(ubiU16 *)p_vSrc;
        break;
    case 4:
        R3_CopyWord(p_vDst, p_vSrc);
        break;
    case 8:
        R3_CopyWord(p_vDst, p_vSrc);
        R3_CopyWord((ubiU32 *)p_vDst + 1, (ubiU32 *)p_vSrc + 1);
        break;
    default:
        R3_MemMove(p_vDst, p_vSrc, (unsigned long)lSize);
        break;
    }
}

/* 0x6e9e0 : plus court chemin (Dijkstra) de hFrom à hTo par les arcs qui ont une des capacités demandées. Nouveau
 * graphe : nœuds de l'arrivée au départ, arcs parent -> nœud recopiés du graphe d'origine ; NULL si hFrom n'est pas
 * dans le graphe ou si hTo n'est pas atteint.
 * EN: shortest path (Dijkstra) from hFrom to hTo through the arcs that have one of the requested capabilities.
 * New graph: nodes from arrival to start, arcs parent -> node copied from the original graph; NULL if hFrom
 * is not in the graph or if hTo is not reached. */
WP_tdstGraph *WPG_fn_lShortestPath(WP_tdstGraph *hGraph, WP_tdstWayPoint *hFrom, WP_tdstWayPoint *hTo,
                                   ubiU32 ulCapabilities)
{
    ubiS32 lSize = hGraph->lNumberOfElements * 4;
    /* tableaux de nœuds : 4 octets par nœud dans l'original, la taille d'un pointeur en natif (avec 4, a_hClosed
     * et a_hOpen débordaient sur les blocs voisins du tas : objets de morphing écrasés)
     * EN: node arrays: 4 bytes per node in the original, the size of a pointer in native (with 4, a_hClosed and
     * a_hOpen overflowed onto the neighboring heap blocks: morph objects overwritten) */
    ubiS32 lSizeOfNodes = hGraph->lNumberOfElements * (ubiS32)sizeof(WP_tdstGraphNode *);
    WP_tdstGraphNode **a_hClosed;    /* nœuds traités | EN: processed nodes */
    WP_tdstGraphNode **a_hOpen;      /* nœuds atteints, à traiter | EN: reached nodes, to be processed */
    ubiS32 *a_lClosedParent;         /* indice (dans a_hClosed) du parent d'un nœud traité, -1 pour le départ
                                      * EN: index (in a_hClosed) of the parent of a processed node, -1 for the start */
    ubiS32 *a_lClosedCost, *a_lOpenParent, *a_lOpenCost;
    WP_tdstGraphNode *hNode, *hTarget;
    WP_tdstWayArc *hArc;
    WP_tdstGraph *hNewGraph = NULL;
    ubiS32 lNbClosed = 0, lNbOpen = 1, lBestOpen = 0, lCurrent = 0, lMinCost, lCost, lMove, i;
    ubiS32 bFound = 0;
    ubiS32 lWeight = 0; /* non initialisé dans l'original (lu si l'arc manque)
                         * EN: not initialized in the original (read if the arc is missing) */

    a_hClosed = (WP_tdstGraphNode **)HMU_fn_p_vMalloc((ubiU32)lSizeOfNodes, WPG_C_ucMemoryChannelPath);
    a_hOpen = (WP_tdstGraphNode **)HMU_fn_p_vMalloc((ubiU32)lSizeOfNodes, WPG_C_ucMemoryChannelPath);
    a_lClosedParent = (ubiS32 *)HMU_fn_p_vMalloc((ubiU32)lSize, WPG_C_ucMemoryChannelPath);
    a_lClosedCost = (ubiS32 *)HMU_fn_p_vMalloc((ubiU32)lSize, WPG_C_ucMemoryChannelPath);
    a_lOpenParent = (ubiS32 *)HMU_fn_p_vMalloc((ubiU32)lSize, WPG_C_ucMemoryChannelPath);
    a_lOpenCost = (ubiS32 *)HMU_fn_p_vMalloc((ubiU32)lSize, WPG_C_ucMemoryChannelPath);

    a_hOpen[0] = NULL;
    for (hNode = hGraph->hFirstElement; hNode != NULL; hNode = hNode->hNextBrother) {
        if (hNode->m_hWayPoint == hFrom) {
            a_hOpen[0] = hNode;
            a_lOpenParent[0] = WPG_C_lNoIndex;
            a_lOpenCost[0] = 0;
            break;
        }
    }
    if (a_hOpen[0] != NULL) {
        while (lNbOpen != 0 && !bFound) {
            /* nœud ouvert de plus petit coût (l'indice précédent reste si aucun n'est sous l'infini)
             * EN: open node of smallest cost (the previous index remains if none is below infinity) */
            lMinCost = WPG_C_lInfiniteWeight;
            for (i = 0; i < lNbOpen; i++) {
                if (lMinCost > a_lOpenCost[i]) {
                    lMinCost = a_lOpenCost[i];
                    lBestOpen = i;
                }
            }
            lCurrent = lNbClosed;
            lNbClosed++;
            a_hClosed[lCurrent] = a_hOpen[lBestOpen];
            a_lClosedCost[lCurrent] = a_lOpenCost[lBestOpen];
            a_lClosedParent[lCurrent] = a_lOpenParent[lBestOpen];
            /* retrait de la liste ouverte. sic : déplace (lNbOpen - lBestOpen) éléments au lieu de
             * (lNbOpen - lBestOpen - 1) : lit un élément au-delà des nœuds ouverts (au-delà du bloc si la liste
             * est pleine)
             * EN: removal from the open list. sic: moves (lNbOpen - lBestOpen) elements instead of
             * (lNbOpen - lBestOpen - 1): reads one element beyond the open nodes (beyond the block if the list is
             * full) */
            lMove = (lNbOpen - lBestOpen) * 4;
            WPG_fn_vCopyBlock(&a_lOpenCost[lBestOpen], &a_lOpenCost[lBestOpen + 1], lMove);
            WPG_fn_vCopyBlock(&a_lOpenParent[lBestOpen], &a_lOpenParent[lBestOpen + 1], lMove);
            WPG_fn_vCopyBlock(&a_hOpen[lBestOpen], &a_hOpen[lBestOpen + 1],
                              (lNbOpen - lBestOpen) * (ubiS32)sizeof(WP_tdstGraphNode *));
            lNbOpen--;
            hNode = a_hClosed[lCurrent];
            if (hNode->m_hWayPoint == hTo)
                bFound = 1;
            for (hArc = hNode->m_hListOfArc->hFirstElement; hArc != NULL; hArc = hArc->hNextBrother) {
                hTarget = hArc->m_hNode;
                if ((hArc->m_ulCapability & ulCapabilities) == 0)
                    continue;
                for (i = 0; i < lNbClosed; i++)
                    if (a_hClosed[i] == hTarget)
                        break;
                if (i != lNbClosed)
                    continue;
                for (i = 0; i < lNbOpen; i++)
                    if (a_hOpen[i] == hTarget)
                        break;
                if (i == lNbOpen) {
                    a_hOpen[lNbOpen] = hTarget;
                    a_lOpenCost[lNbOpen] = hArc->m_lWeight + a_lClosedCost[lCurrent];
                    a_lOpenParent[lNbOpen] = lCurrent;
                    lNbOpen++;
                } else {
                    lCost = hArc->m_lWeight + a_lClosedCost[lCurrent];
                    if (a_lOpenCost[i] > lCost) {
                        a_lOpenCost[i] = lCost;
                        a_lOpenParent[i] = lCurrent;
                    }
                }
            }
        }
        if (bFound) {
            hNewGraph = WPG_fn_hNewEmptyGraph();
            for (i = lCurrent; i != WPG_C_lNoIndex; i = a_lClosedParent[i])
                WPG_fn_lAddWayPoint(hNewGraph, a_hClosed[i]->m_hWayPoint, a_hClosed[i]->m_lTypeOfWP);
            for (i = lCurrent; i != 0; i = a_lClosedParent[i]) {
                WPG_fn_lGetLinkCapabilities(hGraph, a_hClosed[a_lClosedParent[i]]->m_hWayPoint,
                                            a_hClosed[i]->m_hWayPoint, &ulCapabilities);
                WPG_fn_lGetLinkWeight(hGraph, a_hClosed[a_lClosedParent[i]]->m_hWayPoint,
                                      a_hClosed[i]->m_hWayPoint, &lWeight);
                WPG_fn_lAddArcToWayPoint(hNewGraph, a_hClosed[a_lClosedParent[i]]->m_hWayPoint,
                                         a_hClosed[i]->m_hWayPoint, lWeight, ulCapabilities);
            }
        }
    }
    HMU_fn_vFree((void **)&a_hClosed, WPG_C_ucMemoryChannelPath);
    HMU_fn_vFree((void **)&a_hOpen, WPG_C_ucMemoryChannelPath);
    HMU_fn_vFree((void **)&a_lClosedParent, WPG_C_ucMemoryChannelPath);
    HMU_fn_vFree((void **)&a_lClosedCost, WPG_C_ucMemoryChannelPath);
    HMU_fn_vFree((void **)&a_lOpenParent, WPG_C_ucMemoryChannelPath);
    HMU_fn_vFree((void **)&a_lOpenCost, WPG_C_ucMemoryChannelPath);
    return hNewGraph;
}
