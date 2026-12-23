/*
 * wparclst.c — module WPARCLST : poids et capacités des arcs d'une liste, désignés par leur nœud d'arrivée.
 * Toutes les fonctions renvoient 0 si l'arc est trouvé, -1 sinon (liste ou nœud nul compris).
 * EN: wparclst.c — WPARCLST module: weights and capabilities of a list's arcs, designated by their arrival
 * node. All functions return 0 if the arc is found, -1 otherwise (null list or node included).
 */
#include "wp.h"

#define WPARCLST_C_lFound 0
#define WPARCLST_C_lNotFound (-1)

/* Modes de WPARCLST_fn_lChangeCapabilities (noms supposés d'après l'effet ; 0 et 2, 1 et 3 se confondent)
 * EN: Modes of WPARCLST_fn_lChangeCapabilities (names assumed from the effect; 0 and 2, 1 and 3 are the same) */
#define WPARCLST_C_lCapaAdd 0
#define WPARCLST_C_lCapaSet 1
#define WPARCLST_C_lCapaAdd2 2
#define WPARCLST_C_lCapaSet2 3
#define WPARCLST_C_lCapaRemove 4
#define WPARCLST_C_lCapaClear 5

/* Premier arc de la liste qui mène à hNode, NULL si aucun | EN: First arc of the list leading to hNode, NULL if none */
static inline WP_tdstWayArc *WPARCLST_M_FindArc(WP_tdstListOfArc *hList, WP_tdstGraphNode *hNode)
{
    WP_tdstWayArc *hArc;

    for (hArc = hList->hFirstElement; hArc != NULL; hArc = hArc->hNextBrother)
        if (hArc->m_hNode == hNode)
            return hArc;
    return NULL;
}

/* 0x6d340 : poids de l'arc menant à hNode | EN: weight of the arc leading to hNode */
ubiS32 WPARCLST_fn_lGetWeight(WP_tdstListOfArc *hList, WP_tdstGraphNode *hNode, ubiS32 *p_lWeight)
{
    WP_tdstWayArc *hArc;

    if (hList == NULL || hNode == NULL)
        return WPARCLST_C_lNotFound;
    hArc = WPARCLST_M_FindArc(hList, hNode);
    if (hArc == NULL)
        return WPARCLST_C_lNotFound;
    *p_lWeight = hArc->m_lWeight;
    return WPARCLST_C_lFound;
}

/* 0x6d3f0 : change le poids de l'arc menant à hNode | EN: changes the weight of the arc leading to hNode */
ubiS32 WPARCLST_fn_lChangeWeight(WP_tdstListOfArc *hList, WP_tdstGraphNode *hNode, ubiS32 lWeight)
{
    WP_tdstWayArc *hArc;

    if (hList == NULL || hNode == NULL)
        return WPARCLST_C_lNotFound;
    hArc = WPARCLST_M_FindArc(hList, hNode);
    if (hArc == NULL)
        return WPARCLST_C_lNotFound;
    hArc->m_lWeight = lWeight;
    return WPARCLST_C_lFound;
}

/* 0x6d490 : capacités de l'arc menant à hNode | EN: capabilities of the arc leading to hNode */
ubiS32 WPARCLST_fn_lGetCapabilities(WP_tdstListOfArc *hList, WP_tdstGraphNode *hNode, ubiU32 *p_ulCapabilities)
{
    WP_tdstWayArc *hArc;

    if (hList == NULL || hNode == NULL)
        return WPARCLST_C_lNotFound;
    hArc = WPARCLST_M_FindArc(hList, hNode);
    if (hArc == NULL)
        return WPARCLST_C_lNotFound;
    *p_ulCapabilities = hArc->m_ulCapability;
    return WPARCLST_C_lFound;
}

/* 0x6d540 : ajoute, impose, retire ou efface les capacités de l'arc menant à hNode selon lMode ;
 * un mode inconnu ne change rien mais l'arc compte comme trouvé
 * EN: adds, imposes, removes or clears the capabilities of the arc leading to hNode according to lMode; an
 * unknown mode changes nothing but the arc counts as found */
ubiS32 WPARCLST_fn_lChangeCapabilities(WP_tdstListOfArc *hList, WP_tdstGraphNode *hNode, ubiU32 ulCapabilities,
                                       ubiS32 lMode)
{
    WP_tdstWayArc *hArc;

    if (hList == NULL || hNode == NULL)
        return WPARCLST_C_lNotFound;
    hArc = WPARCLST_M_FindArc(hList, hNode);
    if (hArc == NULL)
        return WPARCLST_C_lNotFound;
    switch (lMode) {
    case WPARCLST_C_lCapaAdd:
    case WPARCLST_C_lCapaAdd2:
        hArc->m_ulCapability |= ulCapabilities;
        break;
    case WPARCLST_C_lCapaSet:
    case WPARCLST_C_lCapaSet2:
        hArc->m_ulCapability = ulCapabilities;
        break;
    case WPARCLST_C_lCapaRemove:
        hArc->m_ulCapability &= ~ulCapabilities;
        break;
    case WPARCLST_C_lCapaClear:
        hArc->m_ulCapability = 0;
        break;
    }
    return WPARCLST_C_lFound;
}

/* ==== WPG (vague 2) : construction, recherche et destruction des graphes.
 * Rangé dans ce fichier parce que ces fonctions appellent les WPARCLST_fn_… ci-dessus (le banc ne relie
 * pas entre eux deux fichiers d'un même dossier). ====
 * EN: ==== WPG (wave 2): construction, search and destruction of graphs.
 * Placed in this file because these functions call the WPARCLST_fn_… above (the test bench does not link
 * two files of one same folder to each other). ==== */


/* Mode d'allocation des graphes (GAM_eLoadingMode, supposé : mémoire du niveau)
 * EN: Allocation mode of the graphs (GAM_eLoadingMode, assumed: level memory) */
#define WPG_C_eAllocModeLevel 2
/* Canal de mémoire HMU des graphes | EN: HMU memory channel of the graphs */
#define WPG_C_ucMemoryChannel 1

/* 0x6dca0 : chemin aléatoire = chemin ordonné en mode aléatoire | EN: random path = ordered path in random mode */
WP_tdstGraph *WPG_fn_lBuildRandomPath(WP_tdstGraph *hGraph, WP_tdstWayPoint *hWP, ubiS32 bCircular)
{
    return WPG_fn_lBuildOrderedPath(hGraph, hWP, bCircular, 1);
}

/* Retire le nœud de sa liste (LST2) | EN: Removes the node from its list (LST2) */
static void WPG_fn_vUnlinkNode(WP_tdstGraphNode *hNode)
{
    if (hNode->hNextBrother != NULL)
        hNode->hNextBrother->hPrevBrother = hNode->hPrevBrother;
    if (hNode->hPrevBrother != NULL)
        hNode->hPrevBrother->hNextBrother = hNode->hNextBrother;
    if (hNode->hFather != NULL) {
        hNode->hFather->lNumberOfElements--;
        if (hNode->hFather->hFirstElement == hNode)
            hNode->hFather->hFirstElement = hNode->hNextBrother;
        if (hNode->hFather->hLastElement == hNode)
            hNode->hFather->hLastElement = hNode->hPrevBrother;
    }
}

/* 0x6f9a0 : nouveau nœud (point de passage, type) en queue du graphe ; 0, ou -1 si un argument est nul
 * EN: new node (waypoint, type) at the tail of the graph; 0, or -1 if an argument is null */
ubiS32 WPG_fn_lAddWayPoint(WP_tdstGraph *hGraph, WP_tdstWayPoint *hWP, ubiS32 lTypeOfWP)
{
    WP_tdstGraphNode *hNode;

    if (hGraph == NULL || hWP == NULL)
        return -1;
    hNode = NULL;
    GAM_fn_vPushAllocMode(WPG_C_eAllocModeLevel);
    if (hWP != NULL) {
        hNode = (WP_tdstGraphNode *)HMU_fn_p_vMalloc(sizeof(*hNode), WPG_C_ucMemoryChannel);
        if (hNode != NULL) {
            hNode->hNextBrother = NULL;
            hNode->hPrevBrother = NULL;
            hNode->hFather = NULL;
            hNode->m_hWayPoint = hWP;
            hNode->m_lTypeOfWP = lTypeOfWP;
            hNode->m_lTypeOfWPInit = lTypeOfWP;
            hNode->m_hListOfArc = WPARCLST_fn_hInit();
        }
    }
    GAM_fn_vPopAllocMode();
    /* isolement puis ajout en queue (macros LST2 de l'original ; une allocation ratée fait une faute)
     * EN: isolation then appending at the tail (the original's LST2 macros; a failed allocation faults) */
    WPG_fn_vUnlinkNode(hNode);
    hNode->hPrevBrother = NULL;
    hNode->hFather = NULL;
    hNode->hNextBrother = NULL;
    hNode->hPrevBrother = hGraph->hLastElement;
    hNode->hFather = hGraph;
    if (hGraph->hFirstElement == NULL)
        hGraph->hFirstElement = hNode;
    else
        hGraph->hLastElement->hNextBrother = hNode;
    hGraph->hLastElement = hNode;
    hGraph->lNumberOfElements++;
    return 0;
}

/* Nœud du graphe qui porte ce point de passage (NULL si aucun)
 * EN: Node of the graph that carries this waypoint (NULL if none) */
static WP_tdstGraphNode *WPG_fn_hFindNodeOfWayPoint(WP_tdstGraph *hGraph, WP_tdstWayPoint *hWP)
{
    WP_tdstGraphNode *hNode;

    for (hNode = hGraph->hFirstElement; hNode != NULL; hNode = hNode->hNextBrother)
        if (hNode->m_hWayPoint == hWP)
            break;
    return hNode;
}

/* Les fonctions sur un lien cherchent d'abord le nœud d'arrivée, puis celui de départ ; -1 si un argument
 * est nul ou si un des nœuds manque.
 * EN: The functions on a link first look for the arrival node, then the start one; -1 if an argument is null or
 * if one of the nodes is missing. */

/* 0x6f880 : ajoute l'arc hFrom -> hTo | EN: adds the arc hFrom -> hTo */
ubiS32 WPG_fn_lAddArcToWayPoint(WP_tdstGraph *hGraph, WP_tdstWayPoint *hFrom, WP_tdstWayPoint *hTo,
                                ubiS32 lWeight, ubiU32 ulCapabilities)
{
    WP_tdstGraphNode *hNodeTo, *hNodeFrom;

    if (hGraph == NULL || hFrom == NULL || hTo == NULL)
        return -1;
    hNodeTo = WPG_fn_hFindNodeOfWayPoint(hGraph, hTo);
    if (hNodeTo == NULL)
        return -1;
    hNodeFrom = WPG_fn_hFindNodeOfWayPoint(hGraph, hFrom);
    if (hNodeFrom == NULL)
        return -1;
    WPARCLST_fn_vAdd(hNodeFrom->m_hListOfArc, hNodeTo, lWeight, ulCapabilities);
    return 0;
}

/* 0x6f3f0 : poids de l'arc hFrom -> hTo | EN: weight of the arc hFrom -> hTo */
ubiS32 WPG_fn_lGetLinkWeight(WP_tdstGraph *hGraph, WP_tdstWayPoint *hFrom, WP_tdstWayPoint *hTo,
                             ubiS32 *p_lWeight)
{
    WP_tdstGraphNode *hNodeTo, *hNodeFrom;

    if (hGraph == NULL || hFrom == NULL || hTo == NULL)
        return -1;
    hNodeTo = WPG_fn_hFindNodeOfWayPoint(hGraph, hTo);
    if (hNodeTo == NULL)
        return -1;
    hNodeFrom = WPG_fn_hFindNodeOfWayPoint(hGraph, hFrom);
    if (hNodeFrom == NULL)
        return -1;
    return WPARCLST_fn_lGetWeight(hNodeFrom->m_hListOfArc, hNodeTo, p_lWeight);
}

/* 0x6f510 : change le poids de l'arc hFrom -> hTo | EN: changes the weight of the arc hFrom -> hTo */
ubiS32 WPG_fn_lChangeLinkWeight(WP_tdstGraph *hGraph, WP_tdstWayPoint *hFrom, WP_tdstWayPoint *hTo,
                                ubiS32 lWeight)
{
    WP_tdstGraphNode *hNodeTo, *hNodeFrom;

    if (hGraph == NULL || hFrom == NULL || hTo == NULL)
        return -1;
    hNodeTo = WPG_fn_hFindNodeOfWayPoint(hGraph, hTo);
    if (hNodeTo == NULL)
        return -1;
    hNodeFrom = WPG_fn_hFindNodeOfWayPoint(hGraph, hFrom);
    if (hNodeFrom == NULL)
        return -1;
    return WPARCLST_fn_lChangeWeight(hNodeFrom->m_hListOfArc, hNodeTo, lWeight);
}

/* 0x6f630 : capacités de l'arc hFrom -> hTo | EN: capabilities of the arc hFrom -> hTo */
ubiS32 WPG_fn_lGetLinkCapabilities(WP_tdstGraph *hGraph, WP_tdstWayPoint *hFrom, WP_tdstWayPoint *hTo,
                                   ubiU32 *p_ulCapabilities)
{
    WP_tdstGraphNode *hNodeTo, *hNodeFrom;

    if (hGraph == NULL || hFrom == NULL || hTo == NULL)
        return -1;
    hNodeTo = WPG_fn_hFindNodeOfWayPoint(hGraph, hTo);
    if (hNodeTo == NULL)
        return -1;
    hNodeFrom = WPG_fn_hFindNodeOfWayPoint(hGraph, hFrom);
    if (hNodeFrom == NULL)
        return -1;
    return WPARCLST_fn_lGetCapabilities(hNodeFrom->m_hListOfArc, hNodeTo, p_ulCapabilities);
}

/* 0x6f750 : change les capacités de l'arc hFrom -> hTo | EN: changes the capabilities of the arc hFrom -> hTo */
ubiS32 WPG_fn_lChangeLinkCapabilities(WP_tdstGraph *hGraph, WP_tdstWayPoint *hFrom, WP_tdstWayPoint *hTo,
                                      ubiU32 ulCapabilities, ubiS32 lMode)
{
    WP_tdstGraphNode *hNodeTo, *hNodeFrom;

    if (hGraph == NULL || hFrom == NULL || hTo == NULL)
        return -1;
    hNodeTo = WPG_fn_hFindNodeOfWayPoint(hGraph, hTo);
    if (hNodeTo == NULL)
        return -1;
    hNodeFrom = WPG_fn_hFindNodeOfWayPoint(hGraph, hFrom);
    if (hNodeFrom == NULL)
        return -1;
    return WPARCLST_fn_lChangeCapabilities(hNodeFrom->m_hListOfArc, hNodeTo, ulCapabilities, lMode);
}

/* Ajoute au nouveau graphe l'arc hFrom -> hTo avec le poids et les capacités de l'arc d'origine (lus
 * seulement si les deux nœuds existent : sinon les valeurs précédentes restent)
 * EN: Adds to the new graph the arc hFrom -> hTo with the weight and capabilities of the original arc (read
 * only if both nodes exist: otherwise the previous values remain) */
static void WPG_fn_vCopyArc(WP_tdstGraph *hNewGraph, WP_tdstGraphNode *hFrom, WP_tdstGraphNode *hTo,
                            ubiS32 *p_lWeight, ubiU32 *p_ulCapabilities)
{
    if (hFrom != NULL && hTo != NULL)
        WPARCLST_fn_lGetCapabilities(hFrom->m_hListOfArc, hTo, p_ulCapabilities);
    if (hFrom != NULL && hTo != NULL)
        WPARCLST_fn_lGetWeight(hFrom->m_hListOfArc, hTo, p_lWeight);
    WPG_fn_lAddArcToWayPoint(hNewGraph, hFrom->m_hWayPoint, hTo->m_hWayPoint, *p_lWeight, *p_ulCapabilities);
}

/* 0x6e380 : nouveau graphe = meilleur chemin ordonné de A à B (boucle fermée : arcs i -> i-1, puis
 * premier -> dernier)
 * EN: new graph = best ordered path from A to B (closed loop: arcs i -> i-1, then first -> last) */
WP_tdstGraph *WPG_fn_hBuildOrderedPathFromAtoB(WP_tdstGraph *hGraph, WP_tdstGraphNode *hNodeA,
                                               WP_tdstGraphNode *hNodeB, ubiS32 iParam)
{
    ubiS32 lNbNodes = hGraph->lNumberOfElements;
    WP_tdstGraphNode **a_hNodes, **a_hPath;
    WP_tdstGraph *hNewGraph;
    ubiS32 i, lPathLength;
    /* sic : jamais initialisés dans l'original (pile). Chemin d'un seul nœud (arc direct A -> B) : l'arc A -> A
     * ajouté à la fin reçoit ces restes de pile (vague 10, greffe sur Wood_19) ; 0 ici.
     * EN: sic: never initialized in the original (stack). Path of a single node (direct arc A -> B): the arc A -> A
     * added at the end receives these stack leftovers (wave 10, graft on Wood_19); 0 here. */
    ubiS32 lWeight = 0;
    ubiU32 ulCapabilities = 0;

    a_hNodes = (WP_tdstGraphNode **)HMU_fn_p_vMalloc((ubiU32)lNbNodes * sizeof(WP_tdstGraphNode *), WPG_C_ucMemoryChannel);
    a_hPath = (WP_tdstGraphNode **)HMU_fn_p_vMalloc((ubiU32)lNbNodes * sizeof(WP_tdstGraphNode *), WPG_C_ucMemoryChannel);
    for (i = 0; i < lNbNodes; i++) {
        WP_tdstGraphNode *hNode = hGraph->hFirstElement;
        ubiS32 j;

        for (j = 0; j < i; j++)
            hNode = hNode->hNextBrother;
        a_hNodes[i] = hNode;
        a_hPath[i] = NULL;
    }
    GAM_fn_vPushAllocMode(WPG_C_eAllocModeLevel);
    hNewGraph = (WP_tdstGraph *)HMU_fn_p_vMalloc(sizeof(*hNewGraph), WPG_C_ucMemoryChannel);
    if (hNewGraph != NULL) {
        hNewGraph->hFirstElement = NULL;
        hNewGraph->hLastElement = NULL;
        hNewGraph->lNumberOfElements = 0;
    }
    GAM_fn_vPopAllocMode();
    lPathLength = WPG_fn_hRecursiveBuildBestOrderedPathFromAtoB(hNodeA, hNodeB, a_hNodes, lNbNodes, a_hPath,
                                                                iParam);
    if (lPathLength != 0) {
        WPG_fn_lAddWayPoint(hNewGraph, a_hPath[0]->m_hWayPoint, a_hPath[0]->m_lTypeOfWP);
        for (i = 1; i < lPathLength; i++) {
            WPG_fn_lAddWayPoint(hNewGraph, a_hPath[i]->m_hWayPoint, a_hPath[i]->m_lTypeOfWP);
            WPG_fn_vCopyArc(hNewGraph, a_hPath[i], a_hPath[i - 1], &lWeight, &ulCapabilities);
        }
        WPG_fn_vCopyArc(hNewGraph, a_hPath[0], a_hPath[lPathLength - 1], &lWeight, &ulCapabilities);
    }
    HMU_fn_vFree((void **)&a_hNodes, WPG_C_ucMemoryChannel);
    HMU_fn_vFree((void **)&a_hPath, WPG_C_ucMemoryChannel);
    return hNewGraph;
}

/* 0x6eff0 : graphe du niveau le plus proche de la position. Tel quel : la meilleure distance n'est pas
 * mise à jour, chaque graphe est comparé à la distance du premier (le dernier plus proche que lui gagne).
 * EN: graph of the level closest to the position. As is: the best distance is not updated, each graph is
 * compared with the distance of the first (the last one closer than it wins). */
WP_tdstGraph *WPG_fn_hGetNearestGraph(MTH3D_tdstVector *p_stPosition)
{
    WPG_tdstListOfGraphs *hList = GAM_g_stEngineStructure.hListOfGraphs;
    WP_tdstGraph *hBest;
    MTH_tdxReal xFirstDist;

    if (hList == NULL)
        return NULL;
    xFirstDist = WPG_xGetCloserWPDistInGraph(hList->hGraph, p_stPosition);
    hBest = hList->hGraph;
    for (hList = hList->hNext; hList != NULL; hList = hList->hNext)
        if (WPG_xGetCloserWPDistInGraph(hList->hGraph, p_stPosition) < xFirstDist)
            hBest = hList->hGraph;
    return hBest;
}

/* 0x6f2c0 : remet tous les graphes du niveau dans leur état initial
 * EN: puts all the level's graphs back in their initial state */
void WPG_fn_vReinitAllGraphs(void)
{
    WPG_tdstListOfGraphs *hList;

    WP_tdstGraphNode *hNode;
    WP_tdstWayArc *hArc;

    /* même parcours que WPG_fn_vReinitGraph (wpg.c), copié ici comme dans l'original
     * EN: same traversal as WPG_fn_vReinitGraph (wpg.c), copied here as in the original */
    for (hList = GAM_g_stEngineStructure.hListOfGraphs; hList != NULL; hList = hList->hNext) {
        if (hList->hGraph == NULL)
            continue;
        for (hNode = hList->hGraph->hFirstElement; hNode != NULL; hNode = hNode->hNextBrother) {
            hNode->m_lTypeOfWP = hNode->m_lTypeOfWPInit;
            for (hArc = hNode->m_hListOfArc->hFirstElement; hArc != NULL; hArc = hArc->hNextBrother) {
                hArc->m_ulCapability = hArc->m_ulCapabilityInit;
                hArc->m_lWeight = hArc->m_lWeightInit;
            }
        }
    }
}

/* 0x6fb60 : détruit le graphe (nœuds, listes d'arcs) si la transition le permet
 * EN: destroys the graph (nodes, arc lists) if the transition allows it */
void WPG_fn_vDestroy(WP_tdstGraph *hGraph)
{
    WP_tdstGraphNode *hNode, *hNext;

    if (!fn_bScriptTransitionDeallocationCondition())
        return;
    GAM_fn_vPushAllocMode(WPG_C_eAllocModeLevel);
    hNode = hGraph->hFirstElement;
    hNext = (hNode != NULL) ? hNode->hNextBrother : NULL;
    while (hNode != NULL) {
        WP_tdstGraphNode *hToFree;

        WPG_fn_vUnlinkNode(hNode);
        hNode->hNextBrother = NULL;
        hNode->hPrevBrother = NULL;
        hNode->hFather = NULL;
        hToFree = hNode;
        if (fn_bScriptTransitionDeallocationCondition()) {
            GAM_fn_vPushAllocMode(WPG_C_eAllocModeLevel);
            if (hToFree != NULL) {
                WPARCLST_fn_vDestroy(hToFree->m_hListOfArc);
                HMU_fn_vFree((void **)&hToFree, WPG_C_ucMemoryChannel);
                hToFree = NULL;
            }
            GAM_fn_vPopAllocMode();
        }
        hNode = hNext;
        hNext = (hNext != NULL) ? hNext->hNextBrother : NULL;
    }
    HMU_fn_vFree((void **)&hGraph, WPG_C_ucMemoryChannel);
    hGraph = NULL;
    GAM_fn_vPopAllocMode();
}

/* 0x6fcf0 */
void WPG_fn_vClearAllocMode(void)
{
    GAM_fn_vPopAllocMode();
}

/* 0x6fd40 */
void WPG_fn_vSetAllocMode(void)
{
    GAM_fn_vPushAllocMode(WPG_C_eAllocModeLevel);
}

/* ---- Listes d'arcs (vague 4) ---- | EN: ---- Arc lists (wave 4) ---- */

/* Retire l'arc de sa liste (LST2) | EN: Removes the arc from its list (LST2) */
static void WPARCLST_fn_vUnlinkArc(WP_tdstWayArc *hArc)
{
    if (hArc->hNextBrother != NULL)
        hArc->hNextBrother->hPrevBrother = hArc->hPrevBrother;
    if (hArc->hPrevBrother != NULL)
        hArc->hPrevBrother->hNextBrother = hArc->hNextBrother;
    if (hArc->hFather != NULL) {
        hArc->hFather->lNumberOfElements--;
        if (hArc->hFather->hFirstElement == hArc)
            hArc->hFather->hFirstElement = hArc->hNextBrother;
        if (hArc->hFather->hLastElement == hArc)
            hArc->hFather->hLastElement = hArc->hPrevBrother;
    }
}

/* Capacités et poids (courants et initiaux) de l'arc | EN: Capabilities and weights (current and initial) of the arc */
static void WPARCLST_fn_vSetArc(WP_tdstWayArc *hArc, ubiS32 lWeight, ubiU32 ulCapabilities)
{
    hArc->m_ulCapabilityInit = ulCapabilities;
    hArc->m_ulCapability = ulCapabilities;
    hArc->m_lWeightInit = lWeight;
    hArc->m_lWeight = lWeight;
}

/* 0x6d650 : arc vers hNode : s'il existe déjà, ses poids et capacités sont remplacés ; sinon un arc est
 * alloué et ajouté en queue de la liste (rien si la liste est nulle)
 * EN: arc toward hNode: if it already exists, its weights and capabilities are replaced; otherwise an arc is
 * allocated and appended at the tail of the list (nothing if the list is null) */
void WPARCLST_fn_vAdd(WP_tdstListOfArc *hList, WP_tdstGraphNode *hNode, ubiS32 lWeight, ubiU32 ulCapabilities)
{
    WP_tdstWayArc *hArc;

    if (hList == NULL)
        return;
    hArc = WPARCLST_M_FindArc(hList, hNode);
    if (hArc != NULL) {
        WPARCLST_fn_vSetArc(hArc, lWeight, ulCapabilities);
        return;
    }
    WPG_fn_vSetAllocMode();
    hArc = (WP_tdstWayArc *)HMU_fn_p_vMalloc(sizeof(*hArc), WPG_C_ucMemoryChannel);
    if (hArc != NULL) {
        hArc->hNextBrother = NULL;
        hArc->hPrevBrother = NULL;
        hArc->hFather = NULL;
        hArc->m_hNode = hNode;
        WPARCLST_fn_vSetArc(hArc, lWeight, ulCapabilities);
    }
    WPG_fn_vClearAllocMode();
    if (hArc == NULL)
        return;
    /* isolement puis ajout en queue (macros LST2 de l'original)
     * EN: isolation then appending at the tail (the original's LST2 macros) */
    WPARCLST_fn_vUnlinkArc(hArc);
    hArc->hPrevBrother = NULL;
    hArc->hFather = NULL;
    hArc->hNextBrother = NULL;
    hArc->hPrevBrother = hList->hLastElement;
    hArc->hFather = hList;
    if (hList->hFirstElement == NULL)
        hList->hFirstElement = hArc;
    else
        hList->hLastElement->hNextBrother = hArc;
    hList->hLastElement = hArc;
    hList->lNumberOfElements++;
}

/* 0x6d830 : détruit la liste et ses arcs, si la transition le permet
 * EN: destroys the list and its arcs, if the transition allows it */
void WPARCLST_fn_vDestroy(WP_tdstListOfArc *hList)
{
    WP_tdstWayArc *hArc, *hNext, *hToFree;

    if (!fn_bScriptTransitionDeallocationCondition())
        return;
    WPG_fn_vSetAllocMode();
    if (hList != NULL) {
        hArc = hList->hFirstElement;
        hNext = (hArc != NULL) ? hArc->hNextBrother : NULL;
        while (hArc != NULL) {
            WPARCLST_fn_vUnlinkArc(hArc);
            hArc->hNextBrother = NULL;
            hArc->hPrevBrother = NULL;
            hArc->hFather = NULL;
            hToFree = hArc;
            WPG_fn_vSetAllocMode();
            if (hToFree != NULL) {
                HMU_fn_vFree((void **)&hToFree, WPG_C_ucMemoryChannel);
                hToFree = NULL;
            }
            WPG_fn_vClearAllocMode();
            hArc = hNext;
            hNext = (hNext != NULL) ? hNext->hNextBrother : NULL;
        }
        HMU_fn_vFree((void **)&hList, WPG_C_ucMemoryChannel);
        hList = NULL;
    }
    WPG_fn_vClearAllocMode();
}

/* 0x6d9c0 : nouvelle liste d'arcs vide (NULL si l'allocation échoue)
 * EN: new empty arc list (NULL if the allocation fails) */
WP_tdstListOfArc *WPARCLST_fn_hInit(void)
{
    WP_tdstListOfArc *hList;

    WPG_fn_vSetAllocMode();
    hList = (WP_tdstListOfArc *)HMU_fn_p_vMalloc(sizeof(*hList), WPG_C_ucMemoryChannel);
    if (hList != NULL) {
        hList->hFirstElement = NULL;
        hList->hLastElement = NULL;
        hList->lNumberOfElements = 0;
    }
    WPG_fn_vClearAllocMode();
    return hList;
}
