/*
 * graphes_v21.c — fonctions de l'IA « point de passage le plus proche dans un graphe » (173 à 180) et procédures
 * de l'écran partagé (680 à 692). Vague 21 : la première fait parcourir le décor à la caméra de l'écran-titre.
 * EN: graphes_v21.c — AI functions "nearest waypoint in a graph" (173 to 180) and split-screen procedures
 * (680 to 692). Wave 21: the former makes the title screen camera travel through the scenery.
 */
#include "ai_fn2.h"
#include "../platform/r3_port.h"

#define M_GlobalMatrix(hSO) ((MAT_tdstTransformation *)(hSO)->hGlobalMatrix)
#define AI_C_uwErmBadFunctionId 39            /* erreur de l'IA : identifiant de fonction inattendu (supposé)
                                               * EN: AI error: unexpected function identifier (assumed) */
#define AI_C_xNoDistanceYet (-1.0f)           /* meilleure valeur quand aucun point n'est retenu
                                               * EN: best value when no point is selected */
#define AI_C_xDegToRad 0.0174532924f          /* degrés -> radians | EN: degrees -> radians */
#define AI_C_xMinDistanceInCone 1e-05f        /* distance minimale à l'origine du cône (fonction 180)
                                               * EN: minimum distance to the cone's origin (function 180) */

#define AI_C_eFuncCloserWP 173                /* point le plus proche | EN: nearest point */
#define AI_C_eFuncCloserWPZFactor 174         /* … écart vertical multiplié par un facteur (argument 3)
                                               * EN: … vertical difference multiplied by a factor (argument 3) */
#define AI_C_eFuncCloserWPCaps 175            /* … de type contenant un masque, deux points exclus
                                               * EN: … of a type containing a mask, two points excluded */
#define AI_C_eFuncCloserWPCapsInRadius 176    /* … et dont le rayon contient le perso
                                               * EN: … and whose radius contains the character */
#define AI_C_eFuncCloserWPExactCaps 177       /* … de type égal au masque | EN: … of a type equal to the mask */
#define AI_C_eFuncBestDirWP 178               /* point le mieux placé dans une direction, deux points exclus
                                               * EN: best placed point in a direction, two points excluded */
#define AI_C_eFuncBestDirWPCaps 179           /* … de type contenant un masque | EN: … of a type containing a mask */
#define AI_C_eFuncCloserWPInCone 180          /* point le plus proche dans un cône (origine, axe, angle)
                                               * EN: nearest point in a cone (origin, axis, angle) */

MTH_tdxReal fn_xGetDistanceWaypointMax(void);
MTH_tdxReal fn_xGetDistanceWaypointMin(void);
MTH_tdxReal WP_fnx_WayPoint_GetRadius(WP_tdstWayPoint *hWP);
void WP_fnv_WayPoint_ComputeLocation(WP_tdstWayPoint *hWP, MTH3D_tdstVector *p_stLocation);

/* distance hors des bornes de l'IA (bornes ignorées si la distance maximale est nulle, signe compris)
 * EN: distance outside the AI bounds (bounds ignored if the maximum distance is zero, sign included) */
static inline ubiS8 fn_bOutOfWPBounds(MTH_tdxReal xDist, MTH_tdxReal xMax, MTH_tdxReal xMin)
{
    return (R3_FloatBits(xMax) & 0x7FFFFFFFu) != 0 && (xDist > xMax || xDist < xMin);
}

/* 0x46ba0 — fonctions 173 à 180 : point du graphe (argument 1) le mieux placé par rapport au perso de
 * l'ultra-opérateur, parmi ceux dont la distance au perso est entre les bornes de l'IA.
 *   173 à 177 (argument 2 : test de collision) : le plus proche ; 174 : écart vertical multiplié par le facteur
 *     de l'argument 3 ; 175 à 177 : arguments masque, point exclu, point exclu ; type du point contenant le masque
 *     (177 : égal au masque) ; 176 : distance dans le rayon du point ;
 *   178, 179 (argument 2 : test de collision ; 179 : masque ; puis deux points exclus et une direction) : celui
 *     dont la direction depuis le perso fait le plus petit angle avec la direction donnée ;
 *   180 (origine, axe, angle en degrés, masque, deux points exclus ; pas de test de collision) : le plus
 *     proche du perso parmi ceux qui sont dans le cône (origine, axe, angle).
 * Test de collision : le point est écarté si le segment du perso vers lui coupe le décor de son secteur.
 * Résultat : point de passage (0 sans graphe ou si aucun ne convient).
 *
 * EN: functions 173 to 180: point of the graph (argument 1) best placed relative to the ultra-operator's
 * character, among those whose distance to the character is within the AI bounds.
 *   173 to 177 (argument 2: collision test): the nearest; 174: vertical difference multiplied by the factor
 *     of argument 3; 175 to 177: arguments mask, excluded point, excluded point; point type containing the mask
 *     (177: equal to the mask); 176: distance within the point's radius;
 *   178, 179 (argument 2: collision test; 179: mask; then two excluded points and a direction): the one
 *     whose direction from the character makes the smallest angle with the given direction;
 *   180 (origin, axis, angle in degrees, mask, two excluded points; no collision test): the nearest to the
 *     character among those inside the cone (origin, axis, angle).
 * Collision test: the point is rejected if the segment from the character to it cuts the scenery of its sector.
 * Result: waypoint (0 without a graph or if none fits). */
tdstNodeInterpret *fn_p_stCloserWPInGraph(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                          tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso, *hSector;
    MTH_tdxReal xMax, xMin, xBest = AI_C_xNoDistanceYet;
    MTH_tdxReal xAngle, xZFactor, xDist, xValue, xOriginDist, xAxisNorm, xDot, xCosAngle;
    MTH_tdxReal xAxisXSq, xAxisYSq, xAxisZSq;
    MTH3D_tdstVector stPos, stWP, stDiff, stOrigin, stAxis;
    tdstGetSetParam stDirParam = {{0}, 0};    /* écrite par l'évaluation de la direction (non initialisée)
                                               * EN: written by the evaluation of the direction (uninitialized) */
    void *hGraph, *hWayPoint, *hBest = NULL;
    void *hExcluded1 = NULL, *hExcluded2 = NULL;
    ubiS32 lCollisionTest = 0, lCaps = 0, lTypeOfWP = 0, lNbWayPoints, lIndex;

    hPerso = AI_fn_hGetFunctionPerso(hSO, eFuncId);
    xMax = fn_xGetDistanceWaypointMax();
    xMin = fn_xGetDistanceWaypointMin();
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    hGraph = p_stParam->uParam.pValue;
    if (eFuncId != AI_C_eFuncCloserWPInCone) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lCollisionTest = p_stParam->uParam.lValue;
    }
    xAngle = 0.0f;
    stAxis.xX = stAxis.xY = stAxis.xZ = 0.0f;
    stOrigin.xX = stOrigin.xY = stOrigin.xZ = 0.0f;
    if (eFuncId == AI_C_eFuncCloserWPInCone) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        stOrigin = p_stParam->uParam.stVector;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        stAxis = p_stParam->uParam.stVector;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        if (p_stParam->eType == AI_C_eGetSetTypeReal)
            xAngle = p_stParam->uParam.xValue;
        else
            xAngle = (MTH_tdxReal)(double)p_stParam->uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lCaps = p_stParam->uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        hExcluded1 = p_stParam->uParam.pValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        hExcluded2 = p_stParam->uParam.pValue;
    }
    if (eFuncId == AI_C_eFuncCloserWPZFactor) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        xZFactor = p_stParam->uParam.xValue * p_stParam->uParam.xValue;
    } else {
        xZFactor = 1.0f;
    }

    switch (eFuncId) {
    case AI_C_eFuncCloserWPCaps:
    case AI_C_eFuncCloserWPCapsInRadius:
    case AI_C_eFuncCloserWPExactCaps:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lCaps = p_stParam->uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        hExcluded1 = p_stParam->uParam.pValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        hExcluded2 = p_stParam->uParam.pValue;
        /* fallthrough */
    case AI_C_eFuncCloserWP:
    case AI_C_eFuncCloserWPZFactor:
    case AI_C_eFuncCloserWPInCone:
        if (hGraph != NULL)
            break;
        p_stParam->uParam.pValue = NULL;
        p_stParam->eType = AI_C_eGetSetTypeWayPointRef;
        return p_stNode;

    case AI_C_eFuncBestDirWPCaps:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lCaps = p_stParam->uParam.lValue;
        /* fallthrough */
    case AI_C_eFuncBestDirWP:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        hExcluded1 = p_stParam->uParam.pValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        hExcluded2 = p_stParam->uParam.pValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stDirParam);
        stAxis = stDirParam.uParam.stVector;
        if (hGraph == NULL) {
            p_stParam->uParam.pValue = NULL;
            p_stParam->eType = AI_C_eGetSetTypeWayPointRef;
            return p_stNode;
        }
        AI_fn_vCopyVectorNow(&stPos, (MTH3D_tdstVector *)&M_GlobalMatrix(hPerso)->stTransformMatrix.stCol_3.xX);
        hSector = fn_h_SectInfoGetCurrentSector(M_hEngineObject(hPerso)->h_SectInfo);
        lNbWayPoints = WPG_fn_lNumberOfWaypointOfGraph(hGraph);
        for (lIndex = 0; lIndex < lNbWayPoints; lIndex++) {
            hWayPoint = WPG_fn_hGetWaypointOfGraph(hGraph, lIndex, &lTypeOfWP);
            if (hWayPoint == hExcluded1 || hWayPoint == hExcluded2)
                continue;
            if (eFuncId == AI_C_eFuncBestDirWPCaps && (lCaps & lTypeOfWP) != lCaps)
                continue;
            WP_fnv_WayPoint_ComputeLocation((WP_tdstWayPoint *)hWayPoint, &stWP);
            stDiff.xX = stWP.xX - stPos.xX;
            stDiff.xY = stWP.xY - stPos.xY;
            stDiff.xZ = stWP.xZ - stPos.xZ;
            xDist = (MTH_tdxReal)sqrt(
                (double)(stDiff.xZ * stDiff.xZ + (stDiff.xX * stDiff.xX + stDiff.xY * stDiff.xY)));
            if (fn_bOutOfWPBounds(xDist, xMax, xMin))
                continue;
            /* cosinus de l'angle entre la direction donnée et la direction du point (direction non normée)
             * EN: cosine of the angle between the given direction and the direction of the point (direction not
             * normalized) */
            xValue = R3_FMA(stAxis.xZ, stDiff.xZ, R3_FMA(stAxis.xX, stDiff.xX, stAxis.xY * stDiff.xY)) / xDist;
            if (xBest != AI_C_xNoDistanceYet && !(xValue > xBest))
                continue;
            if (lCollisionTest != 0 && HIE_bDetectIntersectSegmentWithSuperObject(&stPos, &stDiff, hSector))
                continue;
            xBest = xValue;
            hBest = hWayPoint;
        }
        p_stParam->uParam.pValue = hBest;
        p_stParam->eType = AI_C_eGetSetTypeWayPointRef;
        return p_stNode;

    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmBadFunctionId, NULL);
        return p_stNode;
    }

    /* fonctions 173 à 177 et 180 | EN: functions 173 to 177 and 180 */
    AI_fn_vCopyVectorNow(&stPos, (MTH3D_tdstVector *)&M_GlobalMatrix(hPerso)->stTransformMatrix.stCol_3.xX);
    hSector = fn_h_SectInfoGetCurrentSector(M_hEngineObject(hPerso)->h_SectInfo);
    lNbWayPoints = WPG_fn_lNumberOfWaypointOfGraph(hGraph);
    xAxisYSq = stAxis.xY * stAxis.xY;
    xAxisXSq = stAxis.xX * stAxis.xX;
    xAxisZSq = stAxis.xZ * stAxis.xZ;
    xAngle = AI_C_xDegToRad * xAngle;
    for (lIndex = 0; lIndex < lNbWayPoints; lIndex++) {
        hWayPoint = WPG_fn_hGetWaypointOfGraph(hGraph, lIndex, &lTypeOfWP);
        if (eFuncId != AI_C_eFuncCloserWP) {
            /* 174 et 180 aussi : masque nul et points exclus nuls (180 : ses arguments)
             * EN: 174 and 180 too: null mask and null excluded points (180: its arguments) */
            if (hWayPoint == hExcluded1 || hWayPoint == hExcluded2)
                continue;
            if (eFuncId == AI_C_eFuncCloserWPExactCaps ? lCaps != lTypeOfWP : (lCaps & lTypeOfWP) != lCaps)
                continue;
        }
        WP_fnv_WayPoint_ComputeLocation((WP_tdstWayPoint *)hWayPoint, &stWP);
        stDiff.xX = stWP.xX - stPos.xX;
        stDiff.xY = stWP.xY - stPos.xY;
        stDiff.xZ = stWP.xZ - stPos.xZ;
        xValue = stDiff.xZ * xZFactor;
        xDist = (MTH_tdxReal)sqrt((double)(xValue * xValue + (stDiff.xX * stDiff.xX + stDiff.xY * stDiff.xY)));
        if (xBest != AI_C_xNoDistanceYet && !(xDist < xBest))
            continue;
        if (fn_bOutOfWPBounds(xDist, xMax, xMin))
            continue;
        if (eFuncId == AI_C_eFuncCloserWPInCone) {
            /* dans le cône : angle entre l'axe et la direction origine -> point au plus l'angle donné
             * EN: inside the cone: angle between the axis and the origin -> point direction at most the given angle */
            stDiff.xX = stWP.xX - stOrigin.xX;
            stDiff.xY = stWP.xY - stOrigin.xY;
            stDiff.xZ = stWP.xZ - stOrigin.xZ;
            xOriginDist = (MTH_tdxReal)sqrt(
                (double)(stDiff.xZ * stDiff.xZ + (stDiff.xX * stDiff.xX + stDiff.xY * stDiff.xY)));
            xDot = R3_FMA(stDiff.xZ, stAxis.xZ, R3_FMA(stDiff.xX, stAxis.xX, stDiff.xY * stAxis.xY));
            if (!(xOriginDist > AI_C_xMinDistanceInCone))
                continue;
            xAxisNorm = (MTH_tdxReal)sqrt((double)(xAxisZSq + (xAxisXSq + xAxisYSq)));
            xCosAngle = (MTH_tdxReal)cos((double)xAngle);
            if (!(xDot > xAxisNorm * (xOriginDist * xCosAngle)))
                continue;
            xBest = xDist;
            hBest = hWayPoint;
            continue;
        }
        if (eFuncId == AI_C_eFuncCloserWPCapsInRadius &&
            xDist > WP_fnx_WayPoint_GetRadius((WP_tdstWayPoint *)hWayPoint))
            continue;
        if (lCollisionTest != 0 && HIE_bDetectIntersectSegmentWithSuperObject(&stPos, &stDiff, hSector))
            continue;
        /* sic : distance recalculée sans le facteur vertical, alors que les comparaisons (fonction 174) se font
         * avec la distance pondérée ; la distance pondérée était sans doute voulue
         * EN: sic: distance recomputed without the vertical factor, whereas the comparisons (function 174) use the
         * weighted distance; the weighted distance was probably intended */
        xBest = (MTH_tdxReal)sqrt(
            (double)(stDiff.xZ * stDiff.xZ + (stDiff.xX * stDiff.xX + stDiff.xY * stDiff.xY)));
        hBest = hWayPoint;
    }
    p_stParam->uParam.pValue = hBest;
    p_stParam->eType = AI_C_eGetSetTypeWayPointRef;
    return p_stNode;
}

/* ---- Procédures de l'écran partagé ---- | EN: ---- Split-screen procedures ---- */

#define AI_C_eProcSetAspectRatio 680
#define AI_C_eProcSetNumberOfPlayers 681      /* joueurs, colonnes ; puis association des joueurs principaux
                                               * EN: players, columns; then association of the main players */
#define AI_C_eProcSetPlayerForViewPort 682
#define AI_C_eProcInvertViewPorts 683
#define AI_C_eProcChangeViewPortPercent 691   /* fenêtre (1 à 4, 0 : toutes ?), taille et position en %
                                               * EN: window (1 to 4, 0: all?), size and position in % */
#define AI_C_eProcViewPortDisplayOrder 692    /* quatre fenêtres, dans l'ordre d'affichage
                                               * EN: four windows, in display order */
#define AI_C_ucNbViewPorts 4
#define AI_C_ucAllViewPorts 4                 /* fenêtre 0 de l'IA (supposé : toutes)
                                               * EN: AI window 0 (assumed: all) */

void GAM_MultiVP_fn_vSetAspectRatio(ubiU8 ucAspectRatio);
void GAM_MultiVP_fn_vAutoAssociateMainPlayersForViewPorts(void);
void GAM_MultiVP_fn_vSetPlayerForViewPort(ubiU8 ucViewport, HIE_tdstSuperObject *hPlayer);
void GAM_MultiVP_fn_vInvertViewPorts(ubiU8 ucViewport1, ubiU8 ucViewport2);
void GAM_MultiVP_fn_vChangeOneVPSizeAndPositionPercent(ubiU8 ucViewport, ubiU32 *a2_ulSize, ubiU32 *a2_ulPosition);

extern ubiU8 GAM_g_bUseViewportDisplayOrder;
extern ubiU8 GAM_g_a_ucViewportDisplayOrder[4];

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature (même code que fn_ulDoubleToU32, display_v11.c)
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation (same code as fn_ulDoubleToU32,
 * display_v11.c) */
static ubiU32 fn_ulDoubleToU32V21(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* 0x50030 — procédures 680 à 692 de l'écran partagé : rapport d'aspect, nombre de joueurs, joueur d'une fenêtre,
 * échange de deux fenêtres, taille et position d'une fenêtre (en %), ordre d'affichage des fenêtres (ordre naturel
 * et ordre désactivé si une valeur n'est pas une fenêtre). 684 à 690 : rien (arguments non évalués).
 * EN: split-screen procedures 680 to 692: aspect ratio, number of players, player of a window, swap of two
 * windows, size and position of a window (in %), display order of the windows (natural order and order
 * disabled if a value is not a window). 684 to 690: nothing (arguments not evaluated). */
tdstNodeInterpret *fn_p_stMultiPlayerProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiU8 ucA, ucB, ucC, ucD;
    ubiU32 a2_ulSize[2], a2_ulPosition[2];

    switch (p_stNode[-1].lParam) {
    case AI_C_eProcSetAspectRatio:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        GAM_MultiVP_fn_vSetAspectRatio((ubiU8)stParam.uParam.lValue);
        return p_stNode;

    case AI_C_eProcViewPortDisplayOrder:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucA = (ubiU8)stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucB = (ubiU8)stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucC = (ubiU8)stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucD = (ubiU8)stParam.uParam.lValue;
        if (ucA < AI_C_ucNbViewPorts && ucB < AI_C_ucNbViewPorts && ucC < AI_C_ucNbViewPorts &&
            ucD < AI_C_ucNbViewPorts) {
            GAM_g_a_ucViewportDisplayOrder[0] = ucA;
            GAM_g_a_ucViewportDisplayOrder[1] = ucB;
            GAM_g_a_ucViewportDisplayOrder[2] = ucC;
            GAM_g_a_ucViewportDisplayOrder[3] = ucD;
            GAM_g_bUseViewportDisplayOrder = 1;
        } else {
            GAM_g_a_ucViewportDisplayOrder[0] = 0;
            GAM_g_a_ucViewportDisplayOrder[1] = 1;
            GAM_g_a_ucViewportDisplayOrder[2] = 2;
            GAM_g_a_ucViewportDisplayOrder[3] = 3;
            GAM_g_bUseViewportDisplayOrder = 0;
        }
        return p_stNode;

    case AI_C_eProcChangeViewPortPercent:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucA = (ubiU8)(stParam.uParam.lValue - 1);
        if (ucA == 0xFF)
            ucA = AI_C_ucAllViewPorts;
        else if (ucA >= AI_C_ucNbViewPorts)
            ucA = 0;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        a2_ulSize[0] = fn_ulDoubleToU32V21((double)stParam.uParam.stVector.xX);
        a2_ulSize[1] = fn_ulDoubleToU32V21((double)stParam.uParam.stVector.xY);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        a2_ulPosition[0] = fn_ulDoubleToU32V21((double)stParam.uParam.stVector.xX);
        a2_ulPosition[1] = fn_ulDoubleToU32V21((double)stParam.uParam.stVector.xY);
        GAM_MultiVP_fn_vChangeOneVPSizeAndPositionPercent(ucA, a2_ulSize, a2_ulPosition);
        return p_stNode;

    case AI_C_eProcSetNumberOfPlayers:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucA = (ubiU8)stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        GAM_MultiVP_fn_vSetNumberOfPlayers(ucA, (ubiU8)stParam.uParam.lValue);
        GAM_MultiVP_fn_vAutoAssociateMainPlayersForViewPorts();
        return p_stNode;

    case AI_C_eProcSetPlayerForViewPort:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucA = (ubiU8)stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        GAM_MultiVP_fn_vSetPlayerForViewPort(ucA, AI_fn_hGetParamSuperObject(&stParam));
        return p_stNode;

    case AI_C_eProcInvertViewPorts:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucA = (ubiU8)stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        GAM_MultiVP_fn_vInvertViewPorts(ucA, (ubiU8)stParam.uParam.lValue);
        return p_stNode;

    default:
        return p_stNode;
    }
}
