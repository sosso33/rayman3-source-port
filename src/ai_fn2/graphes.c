/*
 * graphes.c — fonctions de l'IA sur les graphes de points de passage et les chemins (rails) : liens entre points
 * (capacités, poids), situation du perso sur son chemin.
 * EN: graphes.c — AI functions on waypoint graphs and paths (rails): links between points (capabilities,
 * weights), situation of the character on its path.
 */
#include "ai_fn2.h"
#include "../platform/r3_port.h"

#define AI_C_eFuncGraphGetCapabilities 209
#define AI_C_eFuncGraphChangeCapabilities 210
#define AI_C_eFuncGraphGetWeight 211
#define AI_C_eFuncGraphChangeWeight 212
#define AI_C_uwErmBadFunctionId 39            /* erreur de l'IA : identifiant de fonction inattendu (supposé)
                                               * EN: AI error: unexpected function identifier (assumed) */
#define AI_C_lWPGError (-1)                   /* résultat d'erreur des fonctions WPG
                                               * EN: error result of the WPG functions */

ubiS32 MSWay_fn_lGetCurrentIndexInPath(tdstMSWay *p_stMSWay);
ubiS32 MSWay_fn_lGetNumberWayPointInPath(tdstMSWay *p_stMSWay);
WP_tdstWayPoint *MSWay_fn_hGetWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex);
MTH_tdxReal WP_fnx_WayPoint_GetRadius(WP_tdstWayPoint *hWP);
void WP_fnv_WayPoint_GetVertex(WP_tdstWayPoint *hWP, MTH3D_tdstVector *p_stVertex);
void WP_fnv_WayPoint_ComputeLocation(WP_tdstWayPoint *hWP, MTH3D_tdstVector *p_stLocation);
ubiS32 WPG_fn_lGetLinkCapabilities(WP_tdstGraph *hGraph, WP_tdstWayPoint *hFrom, WP_tdstWayPoint *hTo,
                                   ubiU32 *p_ulCapabilities);
ubiS32 WPG_fn_lChangeLinkCapabilities(WP_tdstGraph *hGraph, WP_tdstWayPoint *hFrom, WP_tdstWayPoint *hTo,
                                      ubiU32 ulCapabilities, ubiS32 lMode);
ubiS32 WPG_fn_lGetLinkWeight(WP_tdstGraph *hGraph, WP_tdstWayPoint *hFrom, WP_tdstWayPoint *hTo, ubiS32 *p_lWeight);
ubiS32 WPG_fn_lChangeLinkWeight(WP_tdstGraph *hGraph, WP_tdstWayPoint *hFrom, WP_tdstWayPoint *hTo,
                                ubiS32 lWeight);

/* 0x47ea0 — fonctions 209 à 212 sur le lien entre deux points d'un graphe : capacités (lire, changer), poids
 * (lire, changer) ; -1 (0 pour les capacités lues) sans graphe ou si le lien n'existe pas
 * EN: functions 209 to 212 on the link between two points of a graph: capabilities (read, change), weight
 * (read, change); -1 (0 for read capabilities) without a graph or if the link does not exist */
tdstNodeInterpret *fn_p_stGraphFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                        tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    WP_tdstGraph *hGraph;
    WP_tdstWayPoint *hFrom, *hTo;
    ubiU32 ulCapabilities = 0;             /* pile à zéro du banc si WPG ne l'écrit pas
                                            * EN: test bench's zeroed stack if WPG does not write it */
    ubiS32 lWeight = 0, lValue;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    hGraph = (WP_tdstGraph *)p_stParam->uParam.pValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    hFrom = (WP_tdstWayPoint *)p_stParam->uParam.pValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    hTo = (WP_tdstWayPoint *)p_stParam->uParam.pValue;
    if (hGraph == NULL) {
        if (eFuncId == AI_C_eFuncGraphGetCapabilities) {
            p_stParam->uParam.lValue = 0;
            p_stParam->eType = AI_C_eGetSetTypeCapability;
        } else {
            p_stParam->uParam.lValue = AI_C_lWPGError;
            p_stParam->eType = AI_C_eGetSetTypeInteger;
        }
        return p_stNode;
    }
    switch (eFuncId) {
    case AI_C_eFuncGraphGetCapabilities:
        if (WPG_fn_lGetLinkCapabilities(hGraph, hFrom, hTo, &ulCapabilities) == AI_C_lWPGError)
            p_stParam->uParam.lValue = 0;
        else
            p_stParam->uParam.lValue = (ubiS32)ulCapabilities;
        p_stParam->eType = AI_C_eGetSetTypeCapability;
        break;
    case AI_C_eFuncGraphChangeCapabilities:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        ulCapabilities = (ubiU32)p_stParam->uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lValue = WPG_fn_lChangeLinkCapabilities(hGraph, hFrom, hTo, ulCapabilities, p_stParam->uParam.lValue);
        p_stParam->uParam.lValue = lValue;
        p_stParam->eType = AI_C_eGetSetTypeInteger;
        break;
    case AI_C_eFuncGraphGetWeight:
        if (WPG_fn_lGetLinkWeight(hGraph, hFrom, hTo, &lWeight) == AI_C_lWPGError)
            p_stParam->uParam.lValue = AI_C_lWPGError;
        else
            p_stParam->uParam.lValue = lWeight;
        p_stParam->eType = AI_C_eGetSetTypeInteger;
        break;
    case AI_C_eFuncGraphChangeWeight:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lValue = WPG_fn_lChangeLinkWeight(hGraph, hFrom, hTo, p_stParam->uParam.lValue);
        p_stParam->uParam.lValue = lValue;
        p_stParam->eType = AI_C_eGetSetTypeInteger;
        break;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmBadFunctionId, NULL);
        break;
    }
    return p_stNode;
}

#define AI_C_lRailNotOnEnd 0                  /* ni au début ni à la fin du chemin (ou trop loin)
                                               * EN: neither at the start nor at the end of the path (or too far) */
#define AI_C_lRailStart 1                     /* près du premier point | EN: near the first point */
#define AI_C_lRailEnd 2                       /* près du dernier point | EN: near the last point */
#define AI_C_lRailNoWay (-1)                  /* le perso n'a pas de chemin | EN: the character has no path */

/* 0x463e0 — fonction : le perso de l'ultra-opérateur est-il au bout de son chemin ? 1 près du premier point (point
 * courant 1), 2 près du dernier, 0 sinon ; distance limite : l'argument, ou le rayon du point s'il est nul
 * EN: function: is the ultra-operator's character at the end of its path? 1 near the first point (current
 * point 1), 2 near the last, 0 otherwise; limit distance: the argument, or the point's radius if it is zero */
tdstNodeInterpret *fn_p_stGetSituationOnRail(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                             tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hPerso = AI_fn_hGetFunctionPerso(hSO, p_stNode[-1].lParam);
    tdstGetSetParam stArg;
    tdstMSWay *p_stMSWay;
    WP_tdstWayPoint *hWayPoint;
    MTH3D_tdstVector stPos, stVertex;
    MTH_tdxReal xRadius, xX, xY, xZ;
    ubiS32 lNbPoints, lIndex, lSituation;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    xRadius = stArg.uParam.xValue;
    p_stMSWay = M_hEngineObject(hPerso)->h_MSWay;
    if (p_stMSWay == NULL) {
        p_stParam->uParam.lValue = AI_C_lRailNoWay;
        p_stParam->eType = AI_C_eGetSetTypeInteger;
        return p_stNode;
    }
    lNbPoints = MSWay_fn_lGetNumberWayPointInPath(p_stMSWay);
    lIndex = MSWay_fn_lGetCurrentIndexInPath(p_stMSWay);
    if (lIndex == 1) {
        lSituation = AI_C_lRailStart;
        hWayPoint = MSWay_fn_hGetWayPointOfPath(p_stMSWay, 0);
    } else if (lIndex == lNbPoints - 1) {
        lSituation = AI_C_lRailEnd;
        hWayPoint = MSWay_fn_hGetWayPointOfPath(p_stMSWay, lIndex);
    } else {
        p_stParam->uParam.lValue = AI_C_lRailNotOnEnd;
        p_stParam->eType = AI_C_eGetSetTypeInteger;
        return p_stNode;
    }
    if ((stArg.uParam.lValue & 0x7fffffff) == 0)    /* ±0 */
        xRadius = WP_fnx_WayPoint_GetRadius(hWayPoint);
    stPos = *(MTH3D_tdstVector *)&((MAT_tdstTransformation *)hPerso->hLocalMatrix)->stTransformMatrix.stCol_3;
    WP_fnv_WayPoint_GetVertex(hWayPoint, &stVertex);
    p_stParam->uParam.lValue = AI_C_lRailNotOnEnd;
    if (stVertex.xX != stPos.xX || stVertex.xY != stPos.xY || stVertex.xZ != stPos.xZ) {
        xX = stVertex.xX - stPos.xX;
        xY = stVertex.xY - stPos.xY;
        xZ = stVertex.xZ - stPos.xZ;
        if ((MTH_tdxReal)sqrt(xZ * xZ + (xX * xX + xY * xY)) < xRadius)
            p_stParam->uParam.lValue = lSituation;
    }
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode;
}

#define AI_C_eGetSetTypeWayPoint 10           /* point de passage (supposé) | EN: waypoint (assumed) */
#define AI_C_ulSOTypeActorWay 2               /* super-objet d'un perso | EN: superobject of a character */

ubiS32 MSWay_fn_lSetCurrentIndexInPath(tdstMSWay *p_stMSWay, ubiS32 lIndex);
ubiS32 MSWay_fn_lGetFirstIndexInPath(tdstMSWay *p_stMSWay);
ubiS32 MSWay_fn_lGetLastIndexInPath(tdstMSWay *p_stMSWay);
ubiS32 MSWay_fn_lIncrementCurrentIndexInPath(tdstMSWay *p_stMSWay, int iIncrement);
ubiU32 MSWay_fn_ulGetCapsForNextWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex);
ubiS32 MSWay_fn_lChangeCapsForNextWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex, ubiU32 ulCaps, ubiS32 lMode);
ubiS32 MSWay_fn_lGetWeightForNextWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex);
ubiS32 MSWay_fn_lChangeWeightForNextWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex, ubiS32 lWeight);
ubiS32 MSWay_fn_lLookForWPInMSWay(tdstMSWay *p_stMSWay, WP_tdstWayPoint *hWayPoint);

#define AI_C_eFuncWayGetCurrentIndex 195      /* 195 à 207 : chemin du perso de l'ultra-opérateur
                                               * EN: 195 to 207: path of the ultra-operator's character */
#define AI_C_eFuncWaySetCurrentIndex 196
#define AI_C_eFuncWayGetFirstIndex 197
#define AI_C_eFuncWayGetLastIndex 198
#define AI_C_eFuncWayIncrementIndex 199
#define AI_C_eFuncWayDecrementIndex 200
#define AI_C_eFuncWayGetWayPoint 201
#define AI_C_eFuncWayGetCapsForNext 202
#define AI_C_eFuncWayChangeCapsForNext 203
#define AI_C_eFuncWayGetWeightForNext 204
#define AI_C_eFuncWayChangeWeightForNext 205
#define AI_C_eFuncWayLookForWayPoint 206
#define AI_C_eFuncWayGoToWayPoint 207

/* 0x476f0 — fonctions 195 à 207 sur le chemin du perso de l'ultra-opérateur : indices (courant, premier,
 * dernier, avance, recul), point, capacités et poids vers le point suivant, recherche d'un point. -1 sans chemin
 * (l'original écrit d'abord une valeur nulle typée pour 201 et 202, aussitôt remplacée).
 * EN: functions 195 to 207 on the path of the ultra-operator's character: indices (current, first, last,
 * advance, step back), point, capabilities and weight toward the next point, search for a point. -1 without a
 * path (the original first writes a typed null value for 201 and 202, immediately replaced). */
tdstNodeInterpret *fn_p_stWayFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetFunctionPerso(hSO, eFuncId);
    tdstMSWay *p_stMSWay = M_hEngineObject(hPerso)->h_MSWay;
    ubiS32 lIndex, eType = AI_C_eGetSetTypeInteger;
    R3_intptr_t lValue;                     /* entier, ou point de passage (AI_C_eFuncWayGetWayPoint)
                                             * EN: integer, or waypoint (AI_C_eFuncWayGetWayPoint) */
    ubiU32 ulCaps;

    if (p_stMSWay == NULL) {
        p_stParam->uParam.lValue = -1;
        p_stParam->eType = AI_C_eGetSetTypeInteger;
        return p_stNode;
    }
    switch (eFuncId) {
    case AI_C_eFuncWayGetCurrentIndex:
        lValue = MSWay_fn_lGetCurrentIndexInPath(p_stMSWay);
        break;
    case AI_C_eFuncWaySetCurrentIndex:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lValue = MSWay_fn_lSetCurrentIndexInPath(p_stMSWay, p_stParam->uParam.lValue);
        break;
    case AI_C_eFuncWayGetFirstIndex:
        lValue = MSWay_fn_lGetFirstIndexInPath(p_stMSWay);
        break;
    case AI_C_eFuncWayGetLastIndex:
        lValue = MSWay_fn_lGetLastIndexInPath(p_stMSWay);
        break;
    case AI_C_eFuncWayIncrementIndex:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lValue = MSWay_fn_lIncrementCurrentIndexInPath(p_stMSWay, p_stParam->uParam.lValue);
        break;
    case AI_C_eFuncWayDecrementIndex:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lValue = MSWay_fn_lIncrementCurrentIndexInPath(p_stMSWay, -p_stParam->uParam.lValue);
        break;
    case AI_C_eFuncWayGetWayPoint:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lValue = (R3_intptr_t)MSWay_fn_hGetWayPointOfPath(p_stMSWay, p_stParam->uParam.lValue);
        eType = AI_C_eGetSetTypeWayPoint;
        break;
    case AI_C_eFuncWayGetCapsForNext:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lValue = (ubiS32)MSWay_fn_ulGetCapsForNextWayPointOfPath(p_stMSWay, p_stParam->uParam.lValue);
        eType = AI_C_eGetSetTypeCapability;
        break;
    case AI_C_eFuncWayChangeCapsForNext:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lIndex = p_stParam->uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        ulCaps = (ubiU32)p_stParam->uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lValue = MSWay_fn_lChangeCapsForNextWayPointOfPath(p_stMSWay, lIndex, ulCaps, p_stParam->uParam.lValue);
        break;
    case AI_C_eFuncWayGetWeightForNext:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lValue = MSWay_fn_lGetWeightForNextWayPointOfPath(p_stMSWay, p_stParam->uParam.lValue);
        break;
    case AI_C_eFuncWayChangeWeightForNext:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lIndex = p_stParam->uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lValue = MSWay_fn_lChangeWeightForNextWayPointOfPath(p_stMSWay, lIndex, p_stParam->uParam.lValue);
        break;
    case AI_C_eFuncWayLookForWayPoint:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lValue = MSWay_fn_lLookForWPInMSWay(p_stMSWay, (WP_tdstWayPoint *)p_stParam->uParam.pValue);
        break;
    case AI_C_eFuncWayGoToWayPoint:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lIndex = MSWay_fn_lLookForWPInMSWay(p_stMSWay, (WP_tdstWayPoint *)p_stParam->uParam.pValue);
        lValue = lIndex != -1 ? MSWay_fn_lSetCurrentIndexInPath(p_stMSWay, lIndex) : -1;
        break;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmBadFunctionId, NULL);
        return p_stNode;
    }
    p_stParam->uParam.pValue = (void *)lValue;   /* mot entier ou pointeur selon eType
                                                  * EN: integer word or pointer depending on eType */
    p_stParam->eType = eType;
    return p_stNode;
}

#define AI_C_eFuncPathShortest 188            /* plus court chemin entre deux points
                                               * EN: shortest path between two points */
#define AI_C_eFuncPathOrdered 189             /* chemin ordonné depuis un point | EN: ordered path from a point */
#define AI_C_eFuncPathOrderedCircular 190
#define AI_C_eFuncPathOrderedFromStart 191    /* chemin ordonné depuis le premier point du graphe
                                               * EN: ordered path from the first point of the graph */
#define AI_C_eFuncPathOrderedFromStartCircular 192
#define AI_C_eFuncPathRandom 193              /* chemin aléatoire depuis un point | EN: random path from a point */
#define AI_C_eFuncPathRandomCircular 194

WP_tdstGraph *WPG_fn_lShortestPath(WP_tdstGraph *hGraph, WP_tdstWayPoint *hFrom, WP_tdstWayPoint *hTo,
                                   ubiU32 ulCapabilities);
WP_tdstGraph *WPG_fn_lBuildOrderedPath(WP_tdstGraph *hGraph, WP_tdstWayPoint *hWP, ubiS32 bCircular, ubiS32 lUnused);
WP_tdstGraph *WPG_fn_lBuildRandomPath(WP_tdstGraph *hGraph, WP_tdstWayPoint *hWP, ubiS32 bCircular);
void MSWay_fn_vSetPath(tdstMSWay *p_stMSWay, WP_tdstGraph *hPath, char bIsCircular);
void MSWay_fn_vDesinitPath(tdstMSWay *p_stMSWay);
ubiU32 fn_ulGetCapabilities(tdstEngineObject *p_stObject);

/* Chemin calculé donné au perso (nombre de points), ou chemin oublié (0)
 * EN: Computed path given to the character (number of points), or path forgotten (0) */
static ubiS32 fn_lSetPathOfWay(tdstMSWay *p_stMSWay, WP_tdstGraph *hPath, ubiS8 bCircular)
{
    if (hPath == NULL) {
        MSWay_fn_vDesinitPath(p_stMSWay);
        return 0;
    }
    MSWay_fn_vSetPath(p_stMSWay, hPath, bCircular);
    return WPG_fn_lNumberOfWaypointOfGraph(hPath);
}

/* 0x47b00 — fonctions 188 à 194 : calcule un chemin dans un graphe (plus court chemin selon les capacités du
 * perso, chemin ordonné ou aléatoire, circulaire ou non) et le donne au perso de l'ultra-opérateur ; résultat :
 * nombre de points du chemin, 0 sans chemin ni graphe
 * EN: functions 188 to 194: computes a path in a graph (shortest path according to the character's
 * capabilities, ordered or random path, circular or not) and gives it to the ultra-operator's character;
 * result: number of points of the path, 0 without a path or graph */
tdstNodeInterpret *fn_p_stGraphToWayFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                             tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetFunctionPerso(hSO, eFuncId);
    tdstMSWay *p_stMSWay = M_hEngineObject(hPerso)->h_MSWay;
    WP_tdstGraph *hGraph;
    WP_tdstWayPoint *hFrom, *hTo;
    ubiS8 bCircular = 0;
    ubiU32 ulCapabilities;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    hGraph = (WP_tdstGraph *)p_stParam->uParam.pValue;
    switch (eFuncId) {
    case AI_C_eFuncPathShortest:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        hFrom = (WP_tdstWayPoint *)p_stParam->uParam.pValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        hTo = (WP_tdstWayPoint *)p_stParam->uParam.pValue;
        if (p_stMSWay == NULL || hGraph == NULL) {
            p_stParam->uParam.lValue = 0;
        } else {
            ulCapabilities = fn_ulGetCapabilities(hPerso->ulTypeOfLinkedObject == AI_C_ulSOTypeActorWay ?
                                                      (tdstEngineObject *)hPerso->hLinkedObject : NULL);
            p_stParam->uParam.lValue =
                fn_lSetPathOfWay(p_stMSWay, WPG_fn_lShortestPath(hGraph, hFrom, hTo, ulCapabilities), 0);
        }
        break;
    case AI_C_eFuncPathOrderedCircular:
        bCircular = 1;
        /* suite commune | EN: common continuation */
    case AI_C_eFuncPathOrdered:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        hFrom = (WP_tdstWayPoint *)p_stParam->uParam.pValue;
        if (p_stMSWay == NULL || hGraph == NULL)
            p_stParam->uParam.lValue = 0;
        else
            p_stParam->uParam.lValue =
                fn_lSetPathOfWay(p_stMSWay, WPG_fn_lBuildOrderedPath(hGraph, hFrom, bCircular, 0), bCircular);
        break;
    case AI_C_eFuncPathRandomCircular:
        bCircular = 1;
        /* suite commune | EN: common continuation */
    case AI_C_eFuncPathRandom:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        hFrom = (WP_tdstWayPoint *)p_stParam->uParam.pValue;
        if (p_stMSWay == NULL || hGraph == NULL)
            p_stParam->uParam.lValue = 0;
        else
            p_stParam->uParam.lValue =
                fn_lSetPathOfWay(p_stMSWay, WPG_fn_lBuildRandomPath(hGraph, hFrom, bCircular), bCircular);
        break;
    case AI_C_eFuncPathOrderedFromStartCircular:
        bCircular = 1;
        /* suite commune | EN: common continuation */
    case AI_C_eFuncPathOrderedFromStart:
        if (p_stMSWay == NULL || hGraph == NULL)
            p_stParam->uParam.lValue = 0;
        else
            p_stParam->uParam.lValue = fn_lSetPathOfWay(
                p_stMSWay, WPG_fn_lBuildOrderedPath(hGraph, hGraph->hFirstElement->m_hWayPoint, bCircular, 0),
                bCircular);
        break;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmBadFunctionId, NULL);
        return p_stNode;
    }
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode;
}

#define AI_C_eFuncTravelCapsIncluded 181      /* 181 à 185 : point voisin de poids le plus faible dont l'arc
                                               * EN: 181 to 185: lowest-weight neighbor point whose arc */
#define AI_C_eFuncTravelCapsEqual 182         /*   contient les capacités (181), les a exactement (182) ;
                                               * EN: contains the capabilities (181), has exactly them (182); */
#define AI_C_eFuncTravelMaxWeight 183         /*   voisin de plus grand poids au plus égal au maximum (183) ;
                                               * EN: highest-weight neighbor at most equal to the maximum (183); */
#define AI_C_eFuncTravelTypeIncluded 184      /*   voisin dont le type contient le type (184), l'égale (185)
                                               * EN: neighbor whose type contains the type (184), equals it (185) */
#define AI_C_eFuncTravelTypeEqual 185
#define AI_C_eFuncTravelSetNeighbourTypes 186 /* types des voisins changés (nombre de voisins traités)
                                               * EN: neighbor types changed (number of neighbors processed) */
#define AI_C_eFuncTravelSetNeighbourTypesCaps 187 /* même chose pour les arcs qui ont les capacités
                                                   * EN: same thing for the arcs that have the capabilities */

/* Modes de changement du type des voisins (fonctions 186 et 187)
 * EN: Modes for changing the neighbors' type (functions 186 and 187) */
#define AI_C_ucTravelTypeOr 0
#define AI_C_ucTravelTypeSet 1
#define AI_C_ucTravelTypeClearAllThenOr 2     /* le type est d'abord retiré de tous les nœuds du graphe
                                               * EN: the type is first removed from all the nodes of the graph */
#define AI_C_ucTravelTypeResetAllThenSet 3    /* tous les types du graphe remis à 0 d'abord
                                               * EN: all the types of the graph reset to 0 first */
#define AI_C_ucTravelTypeClear 4
#define AI_C_ucTravelTypeReset 5

WP_tdstListOfArc *WPG_fn_hGetArcList(WP_tdstGraphNode *hNode);

/* 0x46770 — fonctions 181 à 187 : choix d'un point voisin d'un point de passage dans un graphe d'après les
 * capacités et les poids des arcs ou le type des voisins, ou changement du type des voisins
 * EN: functions 181 to 187: choice of a neighbor of a waypoint in a graph according to the arcs' capabilities
 * and weights or the neighbors' type, or change of the neighbors' type */
tdstNodeInterpret *fn_p_stTravelOnAGraph(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                         tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    ubiU32 ulCaps = 0, ulValue = 0;
    ubiS32 lType = 0, lMaxWeight = 0, lBestLow, lBestHigh, lCount;
    WP_tdstListOfArc *hArcList = NULL;
    WP_tdstGraph *hGraph;
    WP_tdstWayPoint *hWayPoint, *hFound, *hResult;
    WP_tdstGraphNode *hGraphNode;
    WP_tdstWayArc *hArc;
    ubiU8 ucMode = 0;
    ubiU8 bMatch;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    hGraph = (WP_tdstGraph *)p_stParam->uParam.pValue;
    if (eFuncId == AI_C_eFuncTravelSetNeighbourTypes || eFuncId == AI_C_eFuncTravelSetNeighbourTypesCaps) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        ulValue = (ubiU32)p_stParam->uParam.lValue;
    }
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    hWayPoint = (WP_tdstWayPoint *)p_stParam->uParam.pValue;
    switch (eFuncId) {
    case AI_C_eFuncTravelMaxWeight:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lMaxWeight = p_stParam->uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        ulCaps = (ubiU32)p_stParam->uParam.lValue;
        break;
    case AI_C_eFuncTravelCapsIncluded:
    case AI_C_eFuncTravelCapsEqual:
    case AI_C_eFuncTravelSetNeighbourTypesCaps:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        ulCaps = (ubiU32)p_stParam->uParam.lValue;
        break;
    case AI_C_eFuncTravelTypeIncluded:
    case AI_C_eFuncTravelTypeEqual:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lType = p_stParam->uParam.lValue;
        break;
    default:
        break;
    }
    if (eFuncId == AI_C_eFuncTravelSetNeighbourTypes || eFuncId == AI_C_eFuncTravelSetNeighbourTypesCaps) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        ucMode = (ubiU8)p_stParam->uParam.lValue;
    }

    /* arcs partant du nœud du point de passage | EN: arcs leaving the waypoint's node */
    hFound = NULL;
    for (hGraphNode = hGraph->hFirstElement; hGraphNode != NULL; hGraphNode = hGraphNode->hNextBrother) {
        if (hGraphNode->m_hWayPoint == hWayPoint) {
            hFound = hWayPoint;
            break;
        }
    }
    if (hFound != NULL)
        hArcList = WPG_fn_hGetArcList(hGraphNode);

    if (eFuncId >= AI_C_eFuncTravelCapsIncluded && eFuncId < AI_C_eFuncTravelSetNeighbourTypes) {
        hResult = NULL;
        if (hArcList != NULL) {
            lBestLow = 0x7fffffff;
            lBestHigh = 0;
            for (hArc = hArcList->hFirstElement; hArc != NULL; hArc = hArc->hNextBrother) {
                WP_tdstGraphNode *hTarget = hArc->m_hNode;
                WP_tdstWayPoint *hTargetWP = hTarget->m_hWayPoint;

                bMatch = (eFuncId == AI_C_eFuncTravelCapsIncluded && (ulCaps & hArc->m_ulCapability) == ulCaps) ||
                         (eFuncId == AI_C_eFuncTravelCapsEqual && hArc->m_ulCapability == ulCaps) ||
                         (eFuncId == AI_C_eFuncTravelTypeIncluded && (lType & hTarget->m_lTypeOfWP) == lType) ||
                         (eFuncId == AI_C_eFuncTravelTypeEqual && hTarget->m_lTypeOfWP == lType);
                if (bMatch && hArc->m_lWeight < lBestLow) {
                    lBestLow = hArc->m_lWeight;
                    hResult = hTargetWP;
                } else if (eFuncId == AI_C_eFuncTravelMaxWeight && (ulCaps & hArc->m_ulCapability) == ulCaps &&
                           hArc->m_lWeight <= lMaxWeight && hArc->m_lWeight >= lBestHigh) {
                    lBestHigh = hArc->m_lWeight;
                    hResult = hTargetWP;
                }
            }
        }
        p_stParam->uParam.pValue = hResult;
        p_stParam->eType = AI_C_eGetSetTypeWayPoint;
    } else if (eFuncId == AI_C_eFuncTravelSetNeighbourTypes || eFuncId == AI_C_eFuncTravelSetNeighbourTypesCaps) {
        lCount = 0;
        if (ucMode == AI_C_ucTravelTypeClearAllThenOr)
            for (hGraphNode = hGraph->hFirstElement; hGraphNode != NULL; hGraphNode = hGraphNode->hNextBrother)
                hGraphNode->m_lTypeOfWP &= ~ulValue;
        if (ucMode == AI_C_ucTravelTypeResetAllThenSet)
            for (hGraphNode = hGraph->hFirstElement; hGraphNode != NULL; hGraphNode = hGraphNode->hNextBrother)
                hGraphNode->m_lTypeOfWP = 0;
        if (hArcList != NULL) {
            for (hArc = hArcList->hFirstElement; hArc != NULL; hArc = hArc->hNextBrother) {
                if (eFuncId == AI_C_eFuncTravelSetNeighbourTypesCaps && (ulCaps & hArc->m_ulCapability) != ulCaps)
                    continue;
                lCount++;
                switch (ucMode) {
                case AI_C_ucTravelTypeOr:
                case AI_C_ucTravelTypeClearAllThenOr:
                    hArc->m_hNode->m_lTypeOfWP |= ulValue;
                    break;
                case AI_C_ucTravelTypeSet:
                case AI_C_ucTravelTypeResetAllThenSet:
                    hArc->m_hNode->m_lTypeOfWP = (ubiS32)ulValue;
                    break;
                case AI_C_ucTravelTypeClear:
                    hArc->m_hNode->m_lTypeOfWP &= ~ulValue;
                    break;
                case AI_C_ucTravelTypeReset:
                    hArc->m_hNode->m_lTypeOfWP = 0;
                    break;
                default:
                    break;
                }
            }
        }
        p_stParam->uParam.lValue = lCount;
        p_stParam->eType = AI_C_eGetSetTypeInteger;
    } else {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmBadFunctionId, NULL);
    }
    return p_stNode;
}

/* ---- Point de passage le plus proche dans un graphe ---- | EN: ---- Nearest waypoint in a graph ---- */

#define AI_C_eFuncCloserAndCollisionWPInGraph 172
#define AI_C_xNoDistanceYet -1.0f             /* distance du meilleur point quand aucun n'est retenu
                                               * EN: distance of the best point when none is selected */

MTH_tdxReal fn_xGetDistanceWaypointMax(void);
MTH_tdxReal fn_xGetDistanceWaypointMin(void);

/* 0x473c0 — fonction 172 : point du graphe (argument 2) le plus proche de la position (argument 1) parmi ceux
 * dont le rayon contient la position et dont la distance est entre les bornes de l'IA (bornes ignorées si la
 * distance maximale est nulle) ; aucun : 0
 * EN: function 172: point of the graph (argument 2) nearest to the position (argument 1) among those whose
 * radius contains the position and whose distance is within the AI bounds (bounds ignored if the maximum
 * distance is zero); none: 0 */
tdstNodeInterpret *fn_p_stCloserAndCollisionWPInGraph(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                      tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    MTH_tdxReal xBest = AI_C_xNoDistanceYet;
    MTH_tdxReal xMax = fn_xGetDistanceWaypointMax();
    MTH_tdxReal xMin = fn_xGetDistanceWaypointMin();
    MTH3D_tdstVector stPos, stWP;
    MTH_tdxReal xDx, xDy, xDz, xSqDist, xDist;
    void *hGraph, *hWayPoint, *hBest = NULL;
    ubiS32 lNbWayPoints, lIndex, lTypeOfWP;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    stPos = p_stParam->uParam.stVector;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    hGraph = p_stParam->uParam.pValue;
    if (eFuncId != AI_C_eFuncCloserAndCollisionWPInGraph) {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmBadFunctionId, NULL);
        return p_stNode;
    }
    if (hGraph != NULL) {
        lNbWayPoints = WPG_fn_lNumberOfWaypointOfGraph(hGraph);
        for (lIndex = 0; lIndex < lNbWayPoints; lIndex++) {
            hWayPoint = WPG_fn_hGetWaypointOfGraph(hGraph, lIndex, &lTypeOfWP);
            WP_fnv_WayPoint_ComputeLocation((WP_tdstWayPoint *)hWayPoint, &stWP);
            xDx = stWP.xX - stPos.xX;
            xDy = stWP.xY - stPos.xY;
            xDz = stWP.xZ - stPos.xZ;
            xSqDist = xDz * xDz + (xDx * xDx + xDy * xDy);
            xDist = (MTH_tdxReal)sqrt(xSqDist);
            if (xDist > WP_fnx_WayPoint_GetRadius((WP_tdstWayPoint *)hWayPoint))
                continue;
            if (xBest != AI_C_xNoDistanceYet && !(xDist < xBest))
                continue;
            if ((R3_FloatBits(xMax) & 0x7FFFFFFFu) != 0 && (xDist > xMax || xDist < xMin))
                continue;
            xBest = (MTH_tdxReal)sqrt(xSqDist);
            hBest = hWayPoint;
        }
    }
    p_stParam->uParam.pValue = hBest;
    p_stParam->eType = AI_C_eGetSetTypeWayPointRef;
    return p_stNode;
}
