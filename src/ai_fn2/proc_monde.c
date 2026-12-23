/*
 * proc_monde.c — procédures de l'IA sur le monde et les objets : limites d'éloignement, démos, zones de
 * collision, manette, objets superposés (affichés par-dessus le décor), animation, points de passage,
 * éclairage, matériaux défilants, capacités, points de magie et d'air, paramètres des textes.
 *
 * EN: proc_monde.c — AI procedures on the world and objects: distance limits, demos, collision zones, gamepad,
 * superimposed objects (displayed on top of the scenery), animation, waypoints, lighting, scrolling
 * materials, capabilities, magic and air points, text parameters.
 */
#include "ai_fn2.h"

#define AI_C_uwErmProcedureNotFound 39        /* erreur de l'IA : identifiant de procédure inattendu (supposé)
                                               * EN: AI error: unexpected procedure identifier (assumed) */
#define AI_C_uwErmZdxProcNotFound 40          /* même erreur, procédures des zones (supposé)
                                               * EN: same error, zone procedures (assumed) */

#define AI_C_eProcZdxSizeZdm 531              /* zone de type 1 | EN: zone of type 1 */
#define AI_C_eProcZdxSizeZdd 532              /* zone de type 0 : non gérée (erreur)
                                               * EN: zone of type 0: not handled (error) */
#define AI_C_eProcJoystickAnalogOn 529
#define AI_C_eProcJoystickAnalogOff 530
#define AI_C_eProcFreezeAnim 456
#define AI_C_eProcUnfreezeAnim 457
#define AI_C_eProcTractionFactor 525
#define AI_C_eProcWPSetVertexLocal 441        /* coordonnées dans le repère de l'objet du point de passage
                                               * EN: coordinates in the frame of the waypoint's object */
#define AI_C_eProcWPSetVertex 442
#define AI_C_eProcSuperImposedViewport 459    /* superposé dans le viewport par défaut
                                               * EN: superimposed in the default viewport */
#define AI_C_eProcSuperImposedInViewport 460  /* superposé dans le viewport donné (1 à 4 ; 0 : par défaut)
                                               * EN: superimposed in the given viewport (1 to 4; 0: default) */
#define AI_C_eProcSuperImposedPos3D 461       /* position 3D donnée | EN: given 3D position */
#define AI_C_eProcSuperImposedClear 462       /* retour dans le secteur du personnage principal
                                               * EN: return to the main character's sector */
#define AI_C_eProcSuperImposedClipping 463
#define AI_C_eProcSuperImposedNoClipping 464
#define AI_C_eProcSuperImposedSwitchTab 493
#define AI_C_eProcSetFrame 454
#define AI_C_eProcUnsetFrame 455
#define AI_C_eProcRLIOff 437
#define AI_C_eProcRLIOne 438
#define AI_C_eProcRLIThree 439
#define AI_C_eProcScrollSpeed 450
#define AI_C_eProcScrollOnOff 451
#define AI_C_eProcScrollShift 452
#define AI_C_eProcScrollOnOffMode 453
#define AI_C_eProcCapabilitySet 444
#define AI_C_eProcCapabilityAdd 445
#define AI_C_eProcCapabilitySub 446
#define AI_C_eProcCapabilityChange 447
#define AI_C_eProcLightState 432
#define AI_C_eProcLightNearFar 433
#define AI_C_eProcLightColor 434
#define AI_C_eProcComputeSectorsOff 435
#define AI_C_eProcComputeSectorsOn 436
#define AI_C_eProcLocalLight 430
#define AI_C_eProcLocalLightOnOff 431
#define AI_C_eProcMagicFirst 413              /* 413..420 */
#define AI_C_eProcAirFirst 421                /* 421..428 */

#define AI_C_lCurrFrameNone ((ubiS16)-32768)
#define AI_C_ucDemoCurrentLevel '*'           /* nom de niveau « * » : le niveau courant
                                               * EN: level name "*": the current level */
#define AI_C_ulSOFlagOnlyLocalLight 0x20000u  /* drapeau du super-objet : seulement l'éclairage local (supposé)
                                               * EN: superobject flag: local lighting only (assumed) */
#define AI_C_lNbTextParameters 10
#define AI_C_xPercent 100.0f
#define AI_C_xFixScaleWidth 640.0f            /* largeur de référence des objets fixes
                                               * EN: reference width of the fixed objects */
#define AI_C_xScreenPosScaleXY 100.0f         /* objets fixes : abscisse et ordonnée en centièmes
                                               * EN: fixed objects: x and y coordinates in hundredths */
#define AI_C_xScreenPosScaleZ 1000.0f         /* profondeur en millièmes | EN: depth in thousandths */
#define AI_C_xPerThousand 1000.0f

/* Objet moteur d'un super-objet acteur, NULL sinon | EN: Engine object of an actor superobject, else NULL */
static tdstEngineObject *fn_p_stGetActorObject(HIE_tdstSuperObject *hPerso)
{
    if (hPerso->ulTypeOfLinkedObject == HIE_C_ulActor)
        return M_hEngineObject(hPerso);
    return NULL;
}

/* Place la transformation à la position donnée (le type « identité » devient « translation »)
 * EN: Places the transform at the given position (the "identity" type becomes "translation") */
static void fn_vSetMatrixTranslation(MAT_tdstTransformation *p_stMatrix, MTH3D_tdstVector *p_stPos)
{
    if (p_stMatrix->eType == MAT_C_ucIdentityMatrix)
        p_stMatrix->eType = MAT_C_ucTranslation;
    R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xX, &p_stPos->xX);
    R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xY, &p_stPos->xY);
    R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xZ, &p_stPos->xZ);
    p_stMatrix->stTransformMatrix.stCol_3.xW = 1.0f;
}

/* Coordonnée d'écran : origine + taille × (valeur en millièmes), tronquée
 * EN: Screen coordinate: origin + size × (value in thousandths), truncated */
static ubiS32 fn_lScreenCoord(ubiU32 ulSize, ubiU32 ulOrigin, ubiS32 lValue)
{
    return R3_FloatToS32(R3_FMA((MTH_tdxReal)ulSize, (MTH_tdxReal)lValue / AI_C_xPerThousand, (MTH_tdxReal)ulOrigin));
}

/* 0x58010 — limite d'éloignement d'un acteur | EN: distance limit of an actor */
tdstNodeInterpret *fn_p_stSetTooFarLimit(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    tdstEngineObject *p_stObject = fn_p_stGetActorObject(AI_fn_hGetProcedurePerso(hSO, p_stNode[-1].lParam));

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (p_stObject != NULL && p_stObject->h_StandardGame != NULL)
        p_stObject->h_StandardGame->ucTooFarLimit = (ubiU8)stParam.uParam.lValue;
    return p_stNode;
}

/* 0x58480 — lance une démo choisie au hasard (arguments : test des touches, niveau à charger ensuite ; « * » :
 * le niveau courant)
 * EN: starts a randomly chosen demo (arguments: key test, level to load next; "*": the current level) */
tdstNodeInterpret *fn_p_stPlayAutoDemo(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    char *szMap = NULL, *szDemo = NULL;
    char *szNextLevel;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    DEMO_fn_vSetTestInputDuringDemo(stParam.uParam.lValue);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    szNextLevel = fn_szGetStringFromTextOrStringParam(&stParam);
    if ((ubiU8)*szNextLevel == AI_C_ucDemoCurrentLevel)
        DEMO_fn_vSetMapToLoadWhenDemoFinished(fn_p_szGetLevelName());
    else
        DEMO_fn_vSetMapToLoadWhenDemoFinished(szNextLevel);
    GAM_fn_vGetRandomMapAndDemoName(&szMap, &szDemo);
    if (szMap != NULL) {
        GAM_fn_vAskToChangeLevel(szMap, 1);
        DEMO_fn_vAskToLoadDemo(szDemo);
        DEMO_fn_vPrepareForRead(2);
    }
    return p_stNode;
}

/* 0x585a0 — rayon de la sphère d'une zone de collision (531 : zone de type 1, numérotée à partir de 1)
 * EN: radius of the sphere of a collision zone (531: zone of type 1, numbered from 1) */
tdstNodeInterpret *fn_p_stSetZDxSize(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    AI_tdstCollideObject_ *p_stZdx;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (eProcId == AI_C_eProcZdxSizeZdm) {
        p_stZdx = fn_hGetCollideZdxOfTypeAtIndex(1, (ubiU16)(stParam.uParam.lValue - 1), hPerso);
    } else if (eProcId == AI_C_eProcZdxSizeZdd) {
        p_stZdx = fn_hGetCollideZdxOfTypeAtIndex(0, (ubiU16)(stParam.uParam.lValue - 1), hPerso);
    } else {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmZdxProcNotFound, NULL);
        return p_stNode;
    }
    if (p_stZdx == NULL)
        return p_stNode;
    if (eProcId == AI_C_eProcZdxSizeZdd) {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmProcedureNotFound, NULL);
        return p_stNode;
    }
    if (*p_stZdx->p_wType == AI_C_wZdxTypeSphere) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        COL_vSetRadiusOfIndexedSphere(p_stZdx, 0, 0, stParam.uParam.xValue);
    }
    return p_stNode;
}

/* 0x58750 — commande analogique de la manette (529) ou rien (530)
 * EN: analog gamepad control (529) or nothing (530) */
tdstNodeInterpret *fn_p_stActiveJoystickAnal(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    (void)hSO;
    switch (p_stNode[-1].lParam) {
    case AI_C_eProcJoystickAnalogOn:
        IPT_fn_vDesactiveJoystickAndPadControl();
        IPT_fn_vActiveJoystickControl();
        break;
    case AI_C_eProcJoystickAnalogOff:
        IPT_fn_vDesactiveJoystickAndPadControl();
        break;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmProcedureNotFound, NULL);
        break;
    }
    return p_stNode;
}

/* 0x58b40 — fixe un super-objet à l'écran (superposé) : position d'écran en centièmes, profondeur en millièmes,
 * échelle selon la largeur de l'écran
 * EN: fixes a superobject to the screen (superimposed): screen position in hundredths, depth in thousandths,
 * scale according to the screen width */
tdstNodeInterpret *fn_p_stFixePositionFade(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    HIE_tdstSuperObject *hFixed;
    MAT_tdstTransformation *p_stMatrix;
    MTH3D_tdstVector stPos, stScale;
    ubiS32 lX, lY;
    MTH_tdxReal xScale;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hFixed = stParam.uParam.hSuperObject;
    HIE_fn_SO_vSetSuperimposedFlag(hFixed);
    fn_vRemoveObjectInSectorList(hFixed);
    p_stMatrix = (MAT_tdstTransformation *)hFixed->hLocalMatrix;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lX = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lY = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    GLI_vGet3DVertexFromScreenPos(&p_stEngine->a_stFixViewportAttributes[0], &stPos,
                                  (MTH_tdxReal)lX / AI_C_xScreenPosScaleXY, (MTH_tdxReal)lY / AI_C_xScreenPosScaleXY,
                                  (MTH_tdxReal)stParam.uParam.lValue / AI_C_xScreenPosScaleZ);
    fn_vSetMatrixTranslation(p_stMatrix, &stPos);
    stScale.xY = 1.0f;
    xScale = (MTH_tdxReal)p_stEngine->a_stFixViewportAttributes[0].ulWidth / AI_C_xFixScaleWidth;
    stScale.xX = xScale;
    stScale.xZ = xScale;
    MAT_fn_vScale(p_stMatrix, &stScale);
    return p_stNode;
}

/* 0x58d10 — fige (456) ou relance (457) l'animation | EN: freezes (456) or restarts (457) the animation */
tdstNodeInterpret *fn_p_stFreezeAnim(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);

    switch (eProcId) {
    case AI_C_eProcFreezeAnim:
        ANI_fn_vFreeze(hPerso);
        break;
    case AI_C_eProcUnfreezeAnim:
        ANI_fn_vUnFreeze(hPerso);
        break;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmProcedureNotFound, NULL);
        break;
    }
    return p_stNode;
}

/* 0x590b0 — facteur de traction (525) ; l'objet n'est pas testé (acteur supposé)
 * EN: traction factor (525); the object is not tested (actor assumed) */
tdstNodeInterpret *fn_p_stTractionFactorProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstEngineObject *p_stObject = fn_p_stGetActorObject(AI_fn_hGetProcedurePerso(hSO, eProcId));

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (eProcId == AI_C_eProcTractionFactor)
        p_stObject->h_StandardGame->ucTractionFactor = (ubiU8)stParam.uParam.lValue;
    return p_stNode;
}

/* 0x591c0 — types des nœuds d'un graphe (arguments : graphe, point de passage, masque, mode). Mode 2 : masque retiré
 * de tous les nœuds ; 3 : tous remis à zéro ; puis, pour le nœud du point : 0 et 2 ajoutent le masque, 1 et 3 le
 * posent, 4 le retirent, 5 remet à zéro. Comme fn_p_stMiscFuncOnTypeOfWP, l'original parcourt les nœuds du graphe
 * (suivant en +0, point en +0x0c, type en +0x10).
 * EN: types of the nodes of a graph (arguments: graph, waypoint, mask, mode). Mode 2: mask removed from all
 * nodes; 3: all reset to zero; then, for the point's node: 0 and 2 add the mask, 1 and 3 set it, 4 removes it,
 * 5 resets to zero. Like fn_p_stMiscFuncOnTypeOfWP, the original walks the nodes of the graph (next at +0,
 * point at +0x0c, type at +0x10). */
tdstNodeInterpret *fn_p_stMiscProcOnTypeOfWP(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    WP_tdstGraph *hGraph;
    WP_tdstGraphNode *hNode, *hFound = NULL;
    WP_tdstWayPoint *hWayPoint;
    ubiU32 ulMask;
    ubiU8 ucMode;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hGraph = (WP_tdstGraph *)stParam.uParam.pValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hWayPoint = (WP_tdstWayPoint *)stParam.uParam.pValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulMask = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ucMode = (ubiU8)stParam.uParam.lValue;
    for (hNode = hGraph->hFirstElement; hNode != NULL; hNode = hNode->hNextBrother) {
        if (hNode->m_hWayPoint == hWayPoint) {
            hFound = hNode;
            break;
        }
    }
    if (ucMode == 2)
        for (hNode = hGraph->hFirstElement; hNode != NULL; hNode = hNode->hNextBrother)
            hNode->m_lTypeOfWP &= ~ulMask;
    if (ucMode == 3)
        for (hNode = hGraph->hFirstElement; hNode != NULL; hNode = hNode->hNextBrother)
            hNode->m_lTypeOfWP = 0;
    if (hFound == NULL)
        return p_stNode;
    switch (ucMode) {
    case 0:
    case 2:
        hFound->m_lTypeOfWP |= ulMask;
        break;
    case 1:
    case 3:
        hFound->m_lTypeOfWP = ulMask;
        break;
    case 4:
        hFound->m_lTypeOfWP &= ~ulMask;
        break;
    case 5:
        hFound->m_lTypeOfWP = 0;
        break;
    }
    return p_stNode;
}

/* 0x593b0 — distances minimale et maximale des points de passage (réels)
 * EN: minimum and maximum distances of the waypoints (floats) */
tdstNodeInterpret *fn_p_stWPSetRangeValue(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    fn_vSetDistanceWaypointMin(stParam.uParam.xValue);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    fn_vSetDistanceWaypointMax(stParam.uParam.xValue);
    return p_stNode;
}

/* 0x59470 — distances minimale et maximale d'activation (réels)
 * EN: minimum and maximum activation distances (floats) */
tdstNodeInterpret *fn_p_stACTSetRangeValue(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    fn_vSetDistanceActMin(stParam.uParam.xValue);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    fn_vSetDistanceActMax(stParam.uParam.xValue);
    return p_stNode;
}

/* 0x59530 — position d'un point de passage. S'il est dynamique, la variante est lue dans le nœud qui précède
 * celui rendu par la seconde évaluation (et non dans celui de la procédure) : 442 position absolue, 441
 * position ramenée dans le repère de son objet (dont la matrice est inversée sur place).
 * EN: position of a waypoint. If it is dynamic, the variant is read in the node preceding the one returned by
 * the second evaluation (and not in the procedure's): 442 absolute position, 441 position brought into the
 * frame of its object (whose matrix is inverted in place). */
tdstNodeInterpret *fn_p_stSetCoordWP(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stWayPointParam = {{0}, 0};
    tdstGetSetParam stParam = {{0}, 0};
    WP_tdstWayPoint *hWayPoint;
    MTH3D_tdstVector stPos;
    MAT_tdstTransformation *p_stMatrix;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stWayPointParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    stPos = stParam.uParam.stVector;
    hWayPoint = (WP_tdstWayPoint *)stWayPointParam.uParam.pValue;
    if ((ubiU8)WP_fnb_WayPoint_IsDynamic(hWayPoint) == 0) {
        WP_fnv_WayPoint_SetVertex(hWayPoint, &stPos);
        return p_stNode;
    }
    switch (p_stNode[-1].lParam) {
    case AI_C_eProcWPSetVertex:
        WP_fnv_WayPoint_SetVertex(hWayPoint, &stPos);
        break;
    case AI_C_eProcWPSetVertexLocal:
        p_stMatrix = AI_M_hGlobalMatrix(hWayPoint->m_hSuperObject);
        MAT_fn_vInvert(p_stMatrix, p_stMatrix);
        MAT_fn_vApplyOnVertex(&stPos, p_stMatrix, &stPos);
        hWayPoint->m_stVertex.xX = stPos.xX;
        hWayPoint->m_stVertex.xY = stPos.xY;
        hWayPoint->m_stVertex.xZ = stPos.xZ;
        break;
    }
    return p_stNode;
}

/* 0x59690 — rayon d'un point de passage | EN: radius of a waypoint */
tdstNodeInterpret *fn_p_stSetRadiusWP(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stWayPointParam = {{0}, 0};
    tdstGetSetParam stParam = {{0}, 0};

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stWayPointParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    WP_fnv_WayPoint_SetRadius((WP_tdstWayPoint *)stWayPointParam.uParam.pValue, stParam.uParam.xValue);
    return p_stNode;
}

/* Position 3D d'un personnage superposé (mécanique avertie, matrice relative recalculée)
 * EN: 3D position of a superimposed character (mechanics warned, relative matrix recomputed) */
static void fn_vSetSuperImposedPosition(HIE_tdstSuperObject *hPerso, void *p_stDynam,
                                        MAT_tdstTransformation *p_stMatrix, MTH3D_tdstVector *p_stPos)
{
    void *p_stDynamics;

    fn_vSetMatrixTranslation(p_stMatrix, p_stPos);
    if (p_stDynam != NULL) {
        p_stDynamics = fn_p_stDynamGetDynamics(p_stDynam);
        if (p_stDynamics != NULL)
            MEC_vInitTranslation(p_stDynamics, hPerso, p_stPos);
    }
    HIE_fn_vComputeNewRelativeMatrix(hPerso);
}

/* 0x59740 — personnage superposé (dessiné par-dessus le décor, hors des secteurs) : viewport et position
 * d'écran (459, 460 : millièmes), position 3D (461), retour dans le décor (462), découpage (463, 464),
 * tableau des superposés (493)
 * EN: superimposed character (drawn on top of the scenery, outside sectors): viewport and screen position (459,
 * 460: thousandths), 3D position (461), return into the scenery (462), clipping (463, 464), table of the
 * superimposed ones (493) */
tdstNodeInterpret *fn_p_stSPOSuperimpoed(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    ubiU8 ucViewportFlag = 0xff;             /* valeur rangée dans le super-objet (0xff : par défaut)
                                              * EN: value stored in the superobject (0xff: default) */
    ubiU8 ucViewport = AI_C_lViewportSuperImposed;
    void *p_stDynam;
    MAT_tdstTransformation *p_stMatrix;
    MTH3D_tdstVector stPos;
    ubiS32 lA, lB, lC;

    switch (eProcId) {
    case AI_C_eProcSuperImposedInViewport:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucViewportFlag = (ubiU8)stParam.uParam.lValue;
        if (ucViewportFlag != 0) {
            ucViewportFlag--;
            if (ucViewportFlag >= AI_C_lViewportSuperImposed)
                ucViewportFlag = 0;
            ucViewport = ucViewportFlag;
        } else {
            ucViewportFlag = 0xff;
            ucViewport = AI_C_lViewportSuperImposed;
        }
        /* fall through */
    case AI_C_eProcSuperImposedViewport: {
        GLD_tdstViewportAttributes *p_stViewport;

        p_stDynam = M_hEngineObject(hPerso)->h_Dynam;
        HIE_fn_SO_vSetSuperimposedFlag(hPerso);
        hSO->ucSuperImposedOnWhichViewport = ucViewportFlag;
        hPerso->ucSuperImposedOnWhichViewport = ucViewportFlag;
        fn_vRemoveObjectInSectorList(hPerso);
        p_stMatrix = AI_M_hGlobalMatrix(hPerso);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lA = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lB = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_stViewport = &p_stEngine->a_stFixViewportAttributes[ucViewport];
        GLI_vGet3DVertexFromScreenPos(p_stViewport, &stPos, (MTH_tdxReal)lA / AI_C_xPerThousand,
                                      (MTH_tdxReal)lB / AI_C_xPerThousand,
                                      (MTH_tdxReal)stParam.uParam.lValue / AI_C_xPerThousand);
        fn_vSetSuperImposedPosition(hPerso, p_stDynam, p_stMatrix, &stPos);
        break;
    }
    case AI_C_eProcSuperImposedPos3D:
        p_stDynam = M_hEngineObject(hPerso)->h_Dynam;
        HIE_fn_SO_vSetSuperimposedFlag(hPerso);
        fn_vRemoveObjectInSectorList(hPerso);
        p_stMatrix = AI_M_hGlobalMatrix(hPerso);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        stPos.xX = stParam.uParam.xValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        stPos.xY = stParam.uParam.xValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        stPos.xZ = stParam.uParam.xValue;
        fn_vSetSuperImposedPosition(hPerso, p_stDynam, p_stMatrix, &stPos);
        break;
    case AI_C_eProcSuperImposedClear: {
        HIE_tdstSuperObject *hMainChar, *hSector;
        tdstEngineObject *p_stObject;

        HIE_fn_SO_vClearSuperimposedFlag(hPerso);
        hMainChar = MC_fn_hGetCharacterInMainCharacterNode(MC_fn_hGetFirstMainCharNode());
        p_stObject = M_hEngineObject(hPerso);
        hSector = fn_h_SectInfoGetCurrentSector(M_hEngineObject(hMainChar)->h_SectInfo);
        fn_vSectInfoSetCurrentSector(p_stObject->h_SectInfo, hSector);
        fn_vInsertObjectInSectorList(fn_h_SectInfoGetCurrentSector(M_hEngineObject(hPerso)->h_SectInfo), hPerso);
        break;
    }
    case AI_C_eProcSuperImposedClipping: {
        GLD_tdstViewportAttributes *p_stViewport = &p_stEngine->a_stFixViewportAttributes[AI_C_lViewportSuperImposed];

        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lA = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lB = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lC = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        HIE_fn_SO_SetSuperImposedClipping(hPerso,
                                          fn_lScreenCoord(p_stViewport->ulHeight, p_stViewport->ulTopInPix, lA),
                                          fn_lScreenCoord(p_stViewport->ulWidth, p_stViewport->ulLeftInPix, lB),
                                          fn_lScreenCoord(p_stViewport->ulHeight, p_stViewport->ulTopInPix, lC),
                                          fn_lScreenCoord(p_stViewport->ulWidth, p_stViewport->ulLeftInPix,
                                                          stParam.uParam.lValue));
        break;
    }
    case AI_C_eProcSuperImposedNoClipping:
        HIE_fn_SO_UnsetSuperImposedClipping(hPerso);
        break;
    case AI_C_eProcSuperImposedSwitchTab:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        HIE_fn_SO_SwitchSuperImposedTab(stParam.uParam.lValue);
        break;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmProcedureNotFound, NULL);
        break;
    }
    return p_stNode;
}

/* 0x59ce0 — image courante de l'animation (454 ; -32768 devient -1) ou libre (455)
 * EN: current frame of the animation (454; -32768 becomes -1) or free (455) */
tdstNodeInterpret *fn_p_stManageFrame(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    ubiS16 wFrame;

    switch (eProcId) {
    case AI_C_eProcSetFrame:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        wFrame = (ubiS16)stParam.uParam.lValue;
        if (wFrame == AI_C_lCurrFrameNone)
            wFrame = -1;
        PLA_fn_vSetCurrFrame(hPerso, wFrame);
        break;
    case AI_C_eProcUnsetFrame:
        PLA_fn_vSetCurrFrame(hPerso, AI_C_lCurrFrameNone);
        break;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmProcedureNotFound, NULL);
        break;
    }
    return p_stNode;
}

/* 0x59e10 — paramètres de l'éclairage RLI : coupé (437), un paramètre (438), trois (439), autre : -1 partout
 * EN: RLI lighting parameters: cut off (437), one parameter (438), three (439), other: -1 everywhere */
tdstNodeInterpret *fn_p_stRLIProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    void *p_stMSLight = AI_fn_p_vReadNow((void *const *)&M_hEngineObject(hPerso)->h_MSLight);
    ubiS32 lMode = -1, lA = -1, lB = -1, lC = -1;

    switch (eProcId) {
    case AI_C_eProcRLIOff:
        lMode = 0; lA = 0; lB = 0; lC = 0;
        break;
    case AI_C_eProcRLIOne:
        lMode = 1;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lA = stParam.uParam.lValue;
        lB = 0;
        lC = 0;
        break;
    case AI_C_eProcRLIThree:
        lMode = 2;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lA = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lB = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lC = stParam.uParam.lValue;
        break;
    }
    fn_vMSLightSetRLIParameter(p_stMSLight, lMode, lA, lB, lC);
    return p_stNode;
}

/* 0x59f90 — défilement de la texture d'un matériau : vitesse (450) ou décalage (452) en centièmes, marche /
 * arrêt (451 : valeur, 453 : 3 ou 1)
 * EN: scrolling of a material's texture: speed (450) or offset (452) in hundredths, start / stop (451: value,
 * 453: 3 or 1) */
tdstNodeInterpret *fn_p_stSetScrollSpeed(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    GLI_tdstMaterial *hMaterial;
    MTH_tdxReal xU;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hMaterial = (GLI_tdstMaterial *)stParam.uParam.pValue;
    if (eProcId == AI_C_eProcScrollSpeed) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        xU = stParam.uParam.xValue / AI_C_xPercent;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        GLI_xSetMaterialTextureScrollingCoef(hMaterial, 0, 1, xU, stParam.uParam.xValue / AI_C_xPercent);
    } else if (eProcId == AI_C_eProcScrollOnOff) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        GLI_xSetMaterialTextureScrollingOnOff(hMaterial, (ubiU8)stParam.uParam.lValue);
    } else if (eProcId == AI_C_eProcScrollShift) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        xU = stParam.uParam.xValue / AI_C_xPercent;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        GLI_xSetMaterialTextureDecalage(hMaterial, 0, 2, xU, stParam.uParam.xValue / AI_C_xPercent);
    } else if (eProcId == AI_C_eProcScrollOnOffMode) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        GLI_xSetMaterialTextureScrollingOnOff(hMaterial, (ubiU8)stParam.uParam.lValue != 0 ? 3 : 1);
    } else {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmProcedureNotFound, NULL);
    }
    return p_stNode;
}

/* 0x5a180 — réinitialise un graphe de points de passage | EN: resets a waypoint graph */
tdstNodeInterpret *fn_p_stReinitGraphProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    WPG_fn_vReinitGraph((void *)stParam.uParam.pValue);
    return p_stNode;
}

/* 0x5a220 — capacités d'un acteur : poser (444), ajouter (445), retirer (446), changer (447, deux arguments)
 * EN: capabilities of an actor: set (444), add (445), remove (446), change (447, two arguments) */
tdstNodeInterpret *fn_p_stCapabilityProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstEngineObject *p_stObject = fn_p_stGetActorObject(AI_fn_hGetProcedurePerso(hSO, eProcId));
    ubiU32 ulCapabilities;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulCapabilities = stParam.uParam.lValue;
    switch (eProcId) {
    case AI_C_eProcCapabilitySet:
        fn_vSetCapabilities(p_stObject, ulCapabilities);
        break;
    case AI_C_eProcCapabilityAdd:
        fn_vAddCapabilities(p_stObject, ulCapabilities);
        break;
    case AI_C_eProcCapabilitySub:
        fn_vSubCapabilities(p_stObject, ulCapabilities);
        break;
    case AI_C_eProcCapabilityChange:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vChangeCapabilities(p_stObject, ulCapabilities, stParam.uParam.lValue);
        break;
    }
    return p_stNode;
}

/* 0x5a390 — lumière (premier argument, sauf 435 / 436) : état (432), distances (433), couleur (434) ; calcul
 * de tous les secteurs (435 : 0, 436 : 1)
 * EN: light (first argument, except 435 / 436): state (432), distances (433), color (434); computation of all
 * sectors (435: 0, 436: 1) */
tdstNodeInterpret *fn_p_stSetLight(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject **p_hSectorWorld = &GAM_g_hSectorWorld;
    void *hLight = NULL;
    MTH_tdxReal xNear;
    GEO_tdstColor stColor;

    if (eProcId != AI_C_eProcComputeSectorsOff && eProcId != AI_C_eProcComputeSectorsOn) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        hLight = (void *)stParam.uParam.pValue;
    }
    switch (eProcId) {
    case AI_C_eProcLightState:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        GLI_xSetLightState(hLight, (ubiU8)stParam.uParam.lValue);
        break;
    case AI_C_eProcLightNearFar:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        xNear = stParam.uParam.xValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        GLI_vSetLightNearFar(hLight, xNear, stParam.uParam.xValue);
        break;
    case AI_C_eProcLightColor:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        stColor.xR = stParam.uParam.xValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        stColor.xG = stParam.uParam.xValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        stColor.xB = stParam.uParam.xValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        stColor.xA = stParam.uParam.xValue;
        GLI_xSetLightColor(hLight, &stColor);
        break;
    case AI_C_eProcComputeSectorsOff:
        RAY_vComputeAllSector(*p_hSectorWorld, 0);
        break;
    case AI_C_eProcComputeSectorsOn:
        RAY_vComputeAllSector(*p_hSectorWorld, 1);
        break;
    }
    return p_stNode;
}

/* 0x5a590 — allume ou éteint la lumière locale d'un acteur (431) | EN: turns an actor's local light on or off (431) */
tdstNodeInterpret *fn_p_stSetLocalLightOnOff(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    HIE_tdstSuperObject *hActor;
    void *p_stMSLight;

    if (p_stNode[-1].lParam != AI_C_eProcLocalLightOnOff)
        return p_stNode;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hActor = AI_fn_hGetParamSuperObject(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stMSLight = M_hEngineObject(hActor)->h_MSLight;
    if (p_stMSLight != NULL)
        fn_vMSLightSetOnOff(p_stMSLight, (ubiU8)stParam.uParam.lValue);
    return p_stNode;
}

/* 0x5a6a0 — lumière locale d'un acteur (430 ; arguments : acteur, locale, seulement locale). Locale : la lumière
 * quitte la liste de son secteur ; sinon elle est rangée dans celle du secteur courant de l'acteur.
 * EN: local light of an actor (430; arguments: actor, local, local only). Local: the light leaves its sector's
 * list; otherwise it is stored in that of the actor's current sector. */
tdstNodeInterpret *fn_p_stSetLocalLight(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    HIE_tdstSuperObject *hActor, *hSector;
    void *p_stMSLight;
    ubiU8 bLocal, bOnlyLocal;

    if (p_stNode[-1].lParam != AI_C_eProcLocalLight)
        return p_stNode;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hActor = AI_fn_hGetParamSuperObject(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    bLocal = (ubiU8)stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stMSLight = M_hEngineObject(hActor)->h_MSLight;
    bOnlyLocal = (ubiU8)stParam.uParam.lValue;
    if (p_stMSLight == NULL)
        return p_stNode;
    if (bLocal != 0) {
        SECT_fn_vIsolateDNMLightsListNode(fn_hMSLightGetLightNodeInSector(p_stMSLight));
        if (bOnlyLocal != 0)
            hActor->ulFlags |= AI_C_ulSOFlagOnlyLocalLight;
        else
            hActor->ulFlags &= ~AI_C_ulSOFlagOnlyLocalLight;
        fn_vMSLightSetLocalLight(p_stMSLight, 1);
    } else {
        hSector = GAM_fn_hGetCurrentSector(hActor);
        if (bOnlyLocal != 0)
            hActor->ulFlags |= AI_C_ulSOFlagOnlyLocalLight;
        else
            hActor->ulFlags &= ~AI_C_ulSOFlagOnlyLocalLight;
        if (hSector != NULL) {
            SECT_fn_vIsolateDNMLightsListNode(fn_hMSLightGetLightNodeInSector(p_stMSLight));
            SECT_fn_vAddTailDNMLightsListNode(hSector, fn_hMSLightGetLightNodeInSector(p_stMSLight));
        }
        fn_vMSLightSetLocalLight(p_stMSLight, 0);
    }
    fn_vMSLightSetOnlyLocalLight(p_stMSLight, bOnlyLocal);
    return p_stNode;
}

/* 0x5a870 — points de magie (413..420) : valeur ou maximum (deux fois), ajout (borné au maximum) ou retrait
 * (borné à 0)
 * EN: magic points (413..420): value or maximum (twice), add (capped at the maximum) or remove (floored at 0) */
tdstNodeInterpret *fn_p_stCode4MagicPointsProcedures(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    AI_tdstMagicAndAirPoints_ *p_stPoints = &AI_g_stMagicAndAirPoints;
    ubiS32 eProcId = p_stNode[-1].lParam;
    ubiU32 ulCase;
    ubiU8 ucValue;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulCase = (ubiU32)(eProcId - AI_C_eProcMagicFirst);
    ucValue = (ubiU8)stParam.uParam.lValue;
    switch (ulCase) {
    case 0:
    case 2:
        p_stPoints->lMagicPoints = ucValue;
        break;
    case 1:
    case 3:
        p_stPoints->lMagicPointsMax = ucValue;
        break;
    case 4:
        p_stPoints->lMagicPoints += ucValue;
        if (p_stPoints->lMagicPoints > p_stPoints->lMagicPointsMax)
            p_stPoints->lMagicPoints = p_stPoints->lMagicPointsMax;
        break;
    case 5:
        p_stPoints->lMagicPointsMax += ucValue;
        break;
    case 6:
        p_stPoints->lMagicPoints -= ucValue;
        if (p_stPoints->lMagicPoints < 0)
            p_stPoints->lMagicPoints = 0;
        break;
    case 7:
        p_stPoints->lMagicPointsMax -= ucValue;
        if (p_stPoints->lMagicPointsMax < 0)
            p_stPoints->lMagicPointsMax = 0;
        break;
    }
    return p_stNode;
}

/* 0x5a9d0 — points d'air (421..428, réels) : valeur ou maximum (deux fois), ajout ou retrait (valeur bornée
 * à [0, maximum] ; maximum borné à 0, la valeur suit)
 * EN: air points (421..428, floats): value or maximum (twice), add or remove (value clamped to [0, maximum];
 * maximum floored at 0, the value follows) */
tdstNodeInterpret *fn_p_stCode4AirPointsProcedures(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    AI_tdstMagicAndAirPoints_ *p_stPoints = &AI_g_stMagicAndAirPoints;
    ubiS32 eProcId = p_stNode[-1].lParam;
    MTH_tdxReal xValue, xNew, xSign = 1.0f;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xValue = stParam.uParam.xValue;
    switch ((ubiU32)(eProcId - AI_C_eProcAirFirst)) {
    case 0:
    case 2:
        p_stPoints->xAirPoints = xValue;
        break;
    case 1:
    case 3:
        p_stPoints->xAirPointsMax = xValue;
        break;
    case 6:
        xSign = -1.0f;
        /* fall through */
    case 4:
        xNew = R3_FMA(xSign, xValue, p_stPoints->xAirPoints);
        p_stPoints->xAirPoints = xNew;
        if (xNew > p_stPoints->xAirPointsMax)
            p_stPoints->xAirPoints = p_stPoints->xAirPointsMax;
        else if (xNew < 0.0f)
            p_stPoints->xAirPoints = 0.0f;
        break;
    case 7:
        xSign = -1.0f;
        /* fall through */
    case 5:
        xNew = R3_FMA(xSign, xValue, p_stPoints->xAirPointsMax);
        p_stPoints->xAirPointsMax = xNew;
        if (xNew < 0.0f)
            p_stPoints->xAirPointsMax = 0.0f;
        if (p_stPoints->xAirPoints > p_stPoints->xAirPointsMax)
            p_stPoints->xAirPoints = p_stPoints->xAirPointsMax;
        break;
    }
    return p_stNode;
}

/* 0x5b1a0 — paramètre réel n° (premier argument, au plus 9) des textes
 * EN: float parameter no. (first argument, at most 9) of the texts */
tdstNodeInterpret *fn_p_stTextRealParameter(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 lIndex;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lIndex = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (lIndex >= AI_C_lNbTextParameters)
        lIndex = AI_C_lNbTextParameters - 1;
    AI_g_a_xTextRealParameters[lIndex] = stParam.uParam.xValue;
    return p_stNode;
}

/* 0x5b270 — paramètre entier n° (premier argument, au plus 9) des textes
 * EN: integer parameter no. (first argument, at most 9) of the texts */
tdstNodeInterpret *fn_p_stTextIntegerParameter(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 lIndex;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lIndex = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (lIndex >= AI_C_lNbTextParameters)
        lIndex = AI_C_lNbTextParameters - 1;
    AI_g_a_lTextIntegerParameters[lIndex] = stParam.uParam.lValue;
    return p_stNode;
}
