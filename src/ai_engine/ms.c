/*
 * ms.c — blocs « MS » de l'objet moteur : chemin (MSWay), lumière (MSLight), son (MSSound), micro (tdstMicro),
 * et insertion des personnages dans les listes de leur secteur.
 *
 * Les fonctions d'allocation, d'initialisation, de désinitialisation et de libération de ces blocs vérifient
 * d'abord l'objet moteur (erreur 14 s'il est nul) puis le bloc (erreur 15 s'il manque, 13 s'il existe déjà à
 * l'allocation).
 *
 * EN: ms.c — "MS" blocks of the engine object: path (MSWay), light (MSLight), sound (MSSound), microphone
 * (tdstMicro), and insertion of characters into the lists of their sector.
 *
 * The allocation, initialization, deinitialization and release functions of these blocks first check
 * the engine object (error 14 if null) then the block (error 15 if missing, 13 if it already exists at
 * allocation).
 */
#include "ai_engine.h"
#include "../platform/r3_port.h"


#define C_uwSaiFlags 50                       /* drapeaux passés à SAI (sauvegarde des valeurs au réinit)
                                               * EN: flags passed to SAI (saving of the values on reinit) */
#define C_lMSWayNoIndex (-1)
#define C_lLightTypeCone 3                    /* (supposé : lumière de type spot) | EN: (assumed: spot-type light) */
#define C_xRLIBlendPercentScale 100.0f
#define C_xMicroCoordinateScale 65536.0f      /* coordonnées du micro rendues en 16.16
                                               * EN: microphone coordinates returned in 16.16 */

/* Ancre de la liste des micros actifs (GAM_g_stMicroList) et ses maillons (20 octets)
 * EN: Anchor of the list of active microphones (GAM_g_stMicroList) and its links (20 bytes) */
typedef struct tdstMicroNode tdstMicroNode;
typedef struct tdstMicroList {
    tdstMicroNode *hFirstElement;             /* +0x00 */
    tdstMicroNode *hLastElement;              /* +0x04 */
    ubiS32 lNumberOfElements;                 /* +0x08 */
} tdstMicroList;

struct tdstMicroNode {
    tdstMicroNode *hNextBrother;              /* +0x00 */
    tdstMicroNode *hPrevBrother;              /* +0x04 */
    tdstMicroList *hFather;                   /* +0x08 */
    ubiS32 lMicroSound;                       /* +0x0c micro du module son | EN: +0x0c microphone of the sound module */
    tdstEngineObject *p_stObject;             /* +0x10 personnage qui porte le micro
                                               * EN: +0x10 character carrying the microphone */
};



extern tdstMicroList GAM_g_stMicroList;

void WPG_fn_vDestroy(WP_tdstGraph *hGraph);
ubiS32 WPG_fn_lGetLinkWeight(WP_tdstGraph *hGraph, WP_tdstWayPoint *hFrom, WP_tdstWayPoint *hTo, ubiS32 *p_lWeight);
ubiS32 WPG_fn_lChangeLinkWeight(WP_tdstGraph *hGraph, WP_tdstWayPoint *hFrom, WP_tdstWayPoint *hTo, ubiS32 lWeight);
ubiS32 WPG_fn_lGetLinkCapabilities(WP_tdstGraph *hGraph, WP_tdstWayPoint *hFrom, WP_tdstWayPoint *hTo,
                                   ubiU32 *p_ulCapabilities);
ubiS32 WPG_fn_lChangeLinkCapabilities(WP_tdstGraph *hGraph, WP_tdstWayPoint *hFrom, WP_tdstWayPoint *hTo,
                                      ubiU32 ulCapabilities, ubiS32 lMode);
void GAM_fn_vPopAllocMode(void);
void GLI_xSetLightColor(GLI_tdstLight *p_stLight, GEO_tdstColor *p_stColor);
void GLI_vGetLightAlphas(GLI_tdstLight *p_stLight, MTH_tdxReal *p_xLittleAlpha, MTH_tdxReal *p_xBigAlpha);
void GLI_vSetLightAlphas(GLI_tdstLight *p_stLight, MTH_tdxReal xLittleAlpha, MTH_tdxReal xBigAlpha);
MTH_tdxReal GLI_xCreateLight(GLI_tdstLight **p_p_stLight, ubiS32 lType);
void GLI_vStoreLightForInit(GLI_tdstLight *p_stLight, ubiU16 uwFlags);
void GLI_vRemoveLightForInit(GLI_tdstLight *p_stLight, ubiU16 uwFlags);
void SECT_fn_vIsolateCharListNode(SECT_tdstListOfSOCharacters *hNode);
ubiU8 SAI_fn_bRemoveValueFromTable(void *p_vData, ubiU16 uwFlags);
ubiU8 SAI_fn_bInsertMTHVectorInTable(void *p_vData, ubiU16 uwFlags);
ubiU8 SAI_fn_bInsertMTHRealInTable(void *p_vData, ubiU16 uwFlags);
ubiU8 SAI_fn_bInsertCharInTable(void *p_vData, ubiU16 uwFlags);
ubiU8 SAI_fn_bInsertLongInTable(void *p_vData, ubiU16 uwFlags);
void SND_fn_vGetDefaultRollOff(void *p_stRollOff);
ubiS32 SND_fn_lCreateMicroSound(void);
void SND_fn_vDestroyMicroSound(ubiS32 lMicro);
MAT_tdstTransformation *GEO_fn_hCreateMatrix(void);
void MAT_fn_vGetRotationVectors(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ,
                                MTH3D_tdstVector *p_stK);
void MAT_fn_vSetRotationVectors(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ,
                                MTH3D_tdstVector *p_stK);
void fn_vPushAllocModeAccordingToEngineObject(tdstEngineObject *p_stObject);

/* ====================================================================================================== */
/* Chemin (MSWay) : graphe de points de passage parcouru dans l'ordre ; l'indice 0 est le DERNIER nœud de la
 * liste du graphe (les nœuds sont comptés depuis la fin).
 * EN: Path (MSWay): graph of waypoints traversed in order; index 0 is the LAST node of the graph's
 * list (nodes are counted from the end). */

/* Ramène l'indice dans [0, lNb[ pour un chemin circulaire (diviseur nul : indice inchangé, le résultat est alors
 * rejeté par les contrôles qui suivent dans tous les appelants)
 * EN: Brings the index back into [0, lNb[ for a circular path (zero divisor: index unchanged, the result is then
 * rejected by the checks that follow in all callers) */
static ubiS32 MSWay_fn_lWrapIndex(ubiS32 lIndex, ubiS32 lNb)
{
    if (lNb == 0)
        return lIndex;
    lIndex = lIndex % lNb;
    if (lIndex < 0)
        lIndex += lNb;
    return lIndex;
}

/* 0x187730 */
ubiS32 MSWay_fn_lGetCurrentIndexInPath(tdstMSWay *p_stMSWay)
{
    if (p_stMSWay == NULL || p_stMSWay->m_hPath == NULL)
        return C_lMSWayNoIndex;
    return p_stMSWay->m_lIndex;
}

/* 0x187650 */
ubiS32 MSWay_fn_lGetFirstIndexInPath(tdstMSWay *p_stMSWay)
{
    if (p_stMSWay == NULL || p_stMSWay->m_hPath == NULL)
        return C_lMSWayNoIndex;
    return 0;
}

/* 0x1876c0 */
ubiS32 MSWay_fn_lGetLastIndexInPath(tdstMSWay *p_stMSWay)
{
    if (p_stMSWay == NULL || p_stMSWay->m_hPath == NULL)
        return C_lMSWayNoIndex;
    return p_stMSWay->m_hPath->lNumberOfElements - 1;
}

/* 0x1877a0 */
ubiS32 MSWay_fn_lGetNumberWayPointInPath(tdstMSWay *p_stMSWay)
{
    if (p_stMSWay == NULL || p_stMSWay->m_hPath == NULL)
        return C_lMSWayNoIndex;
    return p_stMSWay->m_hPath->lNumberOfElements;
}

/* 0x1875a0 — fixe le point courant (ramené dans le chemin) ; rend l'indice retenu
 * EN: sets the current point (brought back into the path); returns the index retained */
ubiS32 MSWay_fn_lSetCurrentIndexInPath(tdstMSWay *p_stMSWay, ubiS32 lIndex)
{
    ubiS32 lNb;

    if (p_stMSWay == NULL || p_stMSWay->m_hPath == NULL)
        return C_lMSWayNoIndex;
    lNb = p_stMSWay->m_hPath->lNumberOfElements;
    if (p_stMSWay->m_bIsCircular) {
        lIndex = lIndex % lNb;
        if (lIndex < 0)
            lIndex += lNb;
    }
    if (lIndex >= lNb)
        lIndex = lNb - 1;
    if (lIndex < 0)
        lIndex = 0;
    p_stMSWay->m_lIndex = lIndex;
    return lIndex;
}

/* 0x187410 — avance le point courant de iIncrement ; -1 si l'on sort d'un chemin non circulaire
 * EN: advances the current point by iIncrement; -1 if it leaves a non-circular path */
ubiS32 MSWay_fn_lIncrementCurrentIndexInPath(tdstMSWay *p_stMSWay, int iIncrement)
{
    ubiS32 lNb;
    ubiS32 lNew;

    if (p_stMSWay == NULL || p_stMSWay->m_hPath == NULL)
        return C_lMSWayNoIndex;
    lNb = p_stMSWay->m_hPath->lNumberOfElements;
    if (p_stMSWay->m_bIsCircular) {
        p_stMSWay->m_lIndex = (p_stMSWay->m_lIndex + iIncrement) % lNb;
        if (p_stMSWay->m_lIndex < 0)
            p_stMSWay->m_lIndex += lNb;
        return p_stMSWay->m_lIndex;
    }
    lNew = p_stMSWay->m_lIndex + iIncrement;
    if (lNew < 0 || lNew >= lNb)
        return C_lMSWayNoIndex;
    p_stMSWay->m_lIndex = lNew;
    return lNew;
}

/* 0x187300 — point de passage d'indice iIndex (nul hors du chemin)
 * EN: waypoint of index iIndex (null outside the path) */
WP_tdstWayPoint *MSWay_fn_hGetWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex)
{
    WP_tdstGraph *hPath;
    WP_tdstGraphNode *hNode;
    ubiS32 lNb;
    ubiS32 lSkip;

    if (p_stMSWay == NULL || (hPath = p_stMSWay->m_hPath) == NULL)
        return NULL;
    lNb = hPath->lNumberOfElements;
    if (p_stMSWay->m_bIsCircular) {
        if (lNb == 0)
            return NULL;
        iIndex = MSWay_fn_lWrapIndex(iIndex, lNb);
    } else if (iIndex < 0 || iIndex >= lNb) {
        return NULL;
    }
    hNode = hPath->hFirstElement;
    for (lSkip = lNb - iIndex - 1; lSkip > 0; lSkip--)
        hNode = hNode->hNextBrother;
    return hNode->m_hWayPoint;
}

/* 0x1874f0 — indice d'un point de passage dans le chemin (-1 s'il n'y est pas)
 * EN: index of a waypoint in the path (-1 if not in it) */
ubiS32 MSWay_fn_lLookForWPInMSWay(tdstMSWay *p_stMSWay, WP_tdstWayPoint *hWayPoint)
{
    WP_tdstGraph *hPath;
    WP_tdstGraphNode *hNode;
    ubiS32 lI = 0;

    if (p_stMSWay == NULL || (hPath = p_stMSWay->m_hPath) == NULL)
        return C_lMSWayNoIndex;
    for (hNode = hPath->hFirstElement; hNode != NULL; hNode = hNode->hNextBrother, lI++)
        if (hWayPoint == hNode->m_hWayPoint)
            return hPath->lNumberOfElements - lI - 1;
    return C_lMSWayNoIndex;
}

/* Arc entre le point iIndex et le suivant : rend vrai et les deux points s'ils existent
 * EN: Arc between point iIndex and the next: returns true and the two points if they exist */
static ubiU8 MSWay_fn_bGetArcOfPath(tdstMSWay *p_stMSWay, int iIndex, WP_tdstWayPoint **p_hFrom,
                                    WP_tdstWayPoint **p_hTo)
{
    ubiS32 lNb;

    if (p_stMSWay == NULL || p_stMSWay->m_hPath == NULL)
        return 0;
    lNb = p_stMSWay->m_hPath->lNumberOfElements;
    if (p_stMSWay->m_bIsCircular)
        iIndex = MSWay_fn_lWrapIndex(iIndex, lNb);
    if (iIndex < 0 || iIndex >= lNb)
        return 0;
    *p_hFrom = MSWay_fn_hGetWayPointOfPath(p_stMSWay, iIndex);
    *p_hTo = MSWay_fn_hGetWayPointOfPath(p_stMSWay, iIndex + 1);
    return *p_hTo != NULL;
}

/* 0x1871e0 — capacités de l'arc vers le point suivant (0 si pas d'arc)
 * EN: abilities of the arc to the next point (0 if no arc) */
ubiU32 MSWay_fn_ulGetCapsForNextWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex)
{
    WP_tdstWayPoint *hFrom;
    WP_tdstWayPoint *hTo;
    ubiU32 ulCapabilities;

    if (!MSWay_fn_bGetArcOfPath(p_stMSWay, iIndex, &hFrom, &hTo))
        return 0;
    if (WPG_fn_lGetLinkCapabilities(p_stMSWay->m_hPath, hFrom, hTo, &ulCapabilities) == -1)
        return 0;
    return ulCapabilities;
}

/* 0x1870d0 */
ubiS32 MSWay_fn_lChangeCapsForNextWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex, ubiU32 ulCapabilities,
                                                 ubiS32 lMode)
{
    WP_tdstWayPoint *hFrom;
    WP_tdstWayPoint *hTo;

    if (!MSWay_fn_bGetArcOfPath(p_stMSWay, iIndex, &hFrom, &hTo))
        return -1;
    return WPG_fn_lChangeLinkCapabilities(p_stMSWay->m_hPath, hFrom, hTo, ulCapabilities, lMode);
}

/* 0x186fb0 — poids de l'arc vers le point suivant (0 si pas d'arc)
 * EN: weight of the arc to the next point (0 if no arc) */
ubiS32 MSWay_fn_lGetWeightForNextWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex)
{
    WP_tdstWayPoint *hFrom;
    WP_tdstWayPoint *hTo;
    ubiS32 lWeight;

    if (!MSWay_fn_bGetArcOfPath(p_stMSWay, iIndex, &hFrom, &hTo))
        return 0;
    if (WPG_fn_lGetLinkWeight(p_stMSWay->m_hPath, hFrom, hTo, &lWeight) == -1)
        return 0;
    return lWeight;
}

/* 0x186e90 */
ubiS32 MSWay_fn_lChangeWeightForNextWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex, ubiS32 lWeight)
{
    WP_tdstWayPoint *hFrom;
    WP_tdstWayPoint *hTo;

    if (!MSWay_fn_bGetArcOfPath(p_stMSWay, iIndex, &hFrom, &hTo))
        return -1;
    return WPG_fn_lChangeLinkWeight(p_stMSWay->m_hPath, hFrom, hTo, lWeight);
}

/* 0x187810 — remplace le chemin (l'ancien graphe est détruit) | EN: replaces the path (the old graph is destroyed) */
void MSWay_fn_vSetPath(tdstMSWay *p_stMSWay, WP_tdstGraph *hPath, char bIsCircular)
{
    if (p_stMSWay == NULL || hPath == NULL)
        return;
    if (p_stMSWay->m_hPath != NULL)
        WPG_fn_vDestroy(p_stMSWay->m_hPath);
    p_stMSWay->m_hPath = hPath;
    p_stMSWay->m_lIndex = 0;
    p_stMSWay->m_bIsCircular = bIsCircular;
}

/* 0x1878d0 — oublie le chemin (graphe détruit si la désallocation est permise)
 * EN: forgets the path (graph destroyed if deallocation is allowed) */
void MSWay_fn_vDesinitPath(tdstMSWay *p_stMSWay)
{
    if (p_stMSWay == NULL)
        return;
    if (fn_bScriptTransitionDeallocationCondition() && p_stMSWay->m_hPath != NULL)
        WPG_fn_vDestroy(p_stMSWay->m_hPath);
    p_stMSWay->m_hPath = NULL;
    p_stMSWay->m_lIndex = C_lMSWayNoIndex;
    p_stMSWay->m_bIsCircular = 0;
}

/* 0x187a90 0x187cf0 */
void fn_vMSWayDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit)
{
    tdstMSWay *p_stMSWay;

    if (p_stObject == NULL)
        fn_vEngineObjectError(C_uwErmErrorNoEngineObject);
    p_stMSWay = p_stObject->h_MSWay;
    if (p_stMSWay == NULL)
        fn_vEngineObjectError(C_uwErmErrorNoBlock);
    MSWay_fn_vDesinitPath(p_stMSWay);
}

/* 0x187bc0 — même effet que la désinitialisation, dans le mode d'allocation du personnage
 * EN: same effect as deinitialization, in the character's allocation mode */
void fn_vMSWayInit(tdstEngineObject *p_stObject, ubiU32 eObjectInit)
{
    tdstMSWay *p_stMSWay;

    fn_vPushAllocModeAccordingToEngineObject(p_stObject);
    if (p_stObject == NULL)
        fn_vEngineObjectError(C_uwErmErrorNoEngineObject);
    p_stMSWay = p_stObject->h_MSWay;
    if (p_stMSWay == NULL)
        fn_vEngineObjectError(C_uwErmErrorNoBlock);
    MSWay_fn_vDesinitPath(p_stMSWay);
    GAM_fn_vPopAllocMode();
}

/* 0x187e00 */
void fn_vMSWayAlloc(tdstEngineObject *p_stObject)
{
    tdstMSWay *p_stMSWay;

    fn_vCheckBlockForAlloc(p_stObject, (void *const *)&p_stObject->h_MSWay);
    p_stMSWay = (tdstMSWay *)HMU_fn_p_vMalloc(sizeof(tdstMSWay), 0);
    MSWay_fn_vDesinitPath(p_stMSWay);
    p_stObject->h_MSWay = p_stMSWay;
}

/* ====================================================================================================== */
/* Lumière (MSLight) | EN: Light (MSLight) */

/* 0x185580 */
ubiU8 fn_bMSLightGetPulse(tdstMSLight *p_stMSLight)
{
    return p_stMSLight->bPulsing;
}

/* 0x1855c0 */
void fn_vMSLightSetPulse(tdstMSLight *p_stMSLight, ubiU8 bPulsing, MTH_tdxReal xStep, MTH_tdxReal xMaxRange)
{
    p_stMSLight->bPulsing = bPulsing;
    p_stMSLight->xStepPulse = xStep;
    p_stMSLight->xMaxRangePulse = xMaxRange;
}

/* 0x185610 */
ubiU8 fn_bMSLightGetGiroPhare(tdstMSLight *p_stMSLight)
{
    return p_stMSLight->bGiroPhare;
}

/* 0x185660 */
void fn_vMSLightSetGiroPhare(tdstMSLight *p_stMSLight, ubiU8 bGiroPhare, MTH_tdxReal xStep)
{
    p_stMSLight->bGiroPhare = bGiroPhare;
    p_stMSLight->xStepGiro = xStep;
}

/* 0x185750 */
ubiU8 fn_bMSLightGetLocalLight(tdstMSLight *p_stMSLight)
{
    return p_stMSLight->bLocalLight;
}

/* 0x1857a0 */
void fn_vMSLightSetLocalLight(tdstMSLight *p_stMSLight, ubiU8 bLocal)
{
    p_stMSLight->bLocalLight = bLocal;
}

/* 0x1856b0 */
ubiU8 fn_bMSLightGetOnlyLocalLight(tdstMSLight *p_stMSLight)
{
    return p_stMSLight->bOnlyLocalLight;
}

/* 0x185700 */
void fn_vMSLightSetOnlyLocalLight(tdstMSLight *p_stMSLight, ubiU8 bOnlyLocal)
{
    p_stMSLight->bOnlyLocalLight = bOnlyLocal;
}

/* 0x1857f0 */
GLI_tdstLight *fn_p_stMSLightGetLight(tdstMSLight *p_stMSLight)
{
    return p_stMSLight->p_stLight;
}

/* 0x185ba0 */
SECT_tdstListOfDNMLights *fn_hMSLightGetLightNodeInSector(tdstMSLight *p_stMSLight)
{
    return p_stMSLight->hLightInSector;
}

/* 0x185ac0 — lumière allumée ? (octet de poids faible de l'état GLI) | EN: light on? (low byte of the GLI state) */
ubiU8 fn_ucMSLightGetOnOff(tdstMSLight *p_stMSLight)
{
    ubiS32 lOnOff;

    GLI_xGetLightState(p_stMSLight->p_stLight, &lOnOff);
    return (ubiU8)lOnOff;
}

/* 0x185a50 */
void fn_vMSLightSetOnOff(tdstMSLight *p_stMSLight, ubiU8 ucOnOff)
{
    GLI_xSetLightState(p_stMSLight->p_stLight, ucOnOff);
}

/* 0x1859f0 */
void fn_vMSLightSetNearFar(tdstMSLight *p_stMSLight, MTH_tdxReal xNear, MTH_tdxReal xFar)
{
    GLI_vSetLightNearFar(p_stMSLight->p_stLight, xNear, xFar);
}

/* 0x185b30 */
void fn_vMSLightSetTypeOfLight(tdstMSLight *p_stMSLight, ubiS32 lType)
{
    GLI_vSetLightType(p_stMSLight->p_stLight, (ubiU16)lType);
}

/* 0x185840 */
void fn_vMSLightSetColorRGBA(tdstMSLight *p_stMSLight, MTH_tdxReal xR, MTH_tdxReal xG, MTH_tdxReal xB,
                             MTH_tdxReal xA)
{
    GEO_tdstColor stColor;

    stColor.xR = xR;
    stColor.xG = xG;
    stColor.xB = xB;
    stColor.xA = xA;
    GLI_xSetLightColor(p_stMSLight->p_stLight, &stColor);
}

/* 0x185950 — change le petit angle du cône (le grand est conservé)
 * EN: changes the small angle of the cone (the large one is kept) */
void fn_vMSLightSetLittleAlpha(tdstMSLight *p_stMSLight, MTH_tdxReal xLittleAlpha)
{
    MTH_tdxReal xOldLittle;
    MTH_tdxReal xBig;

    GLI_vGetLightAlphas(p_stMSLight->p_stLight, &xOldLittle, &xBig);
    GLI_vSetLightAlphas(p_stMSLight->p_stLight, xLittleAlpha, xBig);
}

/* 0x1858c0 — change le grand angle du cône (le petit est conservé)
 * EN: changes the large angle of the cone (the small one is kept) */
void fn_vMSLightSetBigAlpha(tdstMSLight *p_stMSLight, MTH_tdxReal xBigAlpha)
{
    MTH_tdxReal xLittle;
    MTH_tdxReal xOldBig;

    GLI_vGetLightAlphas(p_stMSLight->p_stLight, &xLittle, &xOldBig);
    GLI_vSetLightAlphas(p_stMSLight->p_stLight, xLittle, xBigAlpha);
}

/* 0x184d10 — paramètres d'éclairage précalculé (RLI) : nombre, premier, second, pourcentage de mélange
 * EN: precomputed lighting parameters (RLI): count, first, second, blend percentage */
void fn_vMSLightSetRLIParameter(tdstMSLight *p_stMSLight, ubiS32 lNbRLI, ubiS32 lFirst, ubiS32 lSecond,
                                ubiS32 lBlendPercent)
{
    if (p_stMSLight == NULL)
        return;
    p_stMSLight->ucNbRLIUse = (ubiU8)lNbRLI;
    p_stMSLight->ucFirstRLI = (ubiU8)lFirst;
    p_stMSLight->ucSecondRLI = (ubiU8)lSecond;
    p_stMSLight->xBlendPercent = (MTH_tdxReal)(ubiU8)lBlendPercent;
}

/* 0x184d90 — paramètres RLI de la lumière d'un personnage ; rend le nombre de RLI (0 sans lumière)
 * EN: RLI parameters of a character's light; returns the number of RLIs (0 without a light) */
ubiU8 fn_ucGetNumberOfRLIFromCharacter(HIE_tdstSuperObject *hSO, ubiU8 *p_ucFirst, ubiU8 *p_ucSecond,
                                       MTH_tdxReal *p_xBlend)
{
    tdstMSLight *p_stMSLight;

    if (hSO->ulTypeOfLinkedObject != HIE_C_ulActor)
        return 0;
    p_stMSLight = M_hEngineObject(hSO)->h_MSLight;
    if (p_stMSLight == NULL)
        return 0;
    *p_ucFirst = p_stMSLight->ucFirstRLI;
    *p_ucSecond = p_stMSLight->ucSecondRLI;
    *p_xBlend = p_stMSLight->xBlendPercent / C_xRLIBlendPercentScale;
    return p_stMSLight->ucNbRLIUse;
}

/* 0x185cd0 */
void fn_vLightDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit)
{
    fn_vCheckBlock(p_stObject, (void *const *)&p_stObject->h_MSLight);
}

/* Valeurs de la lumière sauvegardées (SAI) pour la réinitialisation
 * EN: Light values saved (SAI) for reinitialization */
static void fn_vMSLightInsertInSaiTables(tdstMSLight *p_stMSLight)
{
    GLI_vStoreLightForInit(p_stMSLight->p_stLight, C_uwSaiFlags);
    SAI_fn_bInsertMTHVectorInTable(&p_stMSLight->stOffsetVect, C_uwSaiFlags);
    SAI_fn_bInsertMTHVectorInTable(&p_stMSLight->stAngle, C_uwSaiFlags);
    SAI_fn_bInsertCharInTable(&p_stMSLight->bPulsing, C_uwSaiFlags);
    SAI_fn_bInsertMTHRealInTable(&p_stMSLight->xStepPulse, C_uwSaiFlags);
    SAI_fn_bInsertMTHRealInTable(&p_stMSLight->xMaxRangePulse, C_uwSaiFlags);
    SAI_fn_bInsertCharInTable(&p_stMSLight->bLocalLight, C_uwSaiFlags);
    SAI_fn_bInsertCharInTable(&p_stMSLight->bOnlyLocalLight, C_uwSaiFlags);
    SAI_fn_bInsertCharInTable(&p_stMSLight->bGiroPhare, C_uwSaiFlags);
    SAI_fn_bInsertMTHRealInTable(&p_stMSLight->xStepGiro, C_uwSaiFlags);
    SAI_fn_bInsertMTHRealInTable(&p_stMSLight->xGiroAngle, C_uwSaiFlags);
}

/* 0x186000 — retire les valeurs de la lumière des tables de sauvegarde
 * EN: removes the light values from the save tables */
void fn_vLightFree(tdstEngineObject *p_stObject)
{
    tdstMSLight *p_stMSLight;

    fn_vCheckBlock(p_stObject, (void *const *)&p_stObject->h_MSLight);
    p_stMSLight = p_stObject->h_MSLight;
    GLI_vRemoveLightForInit(p_stMSLight->p_stLight, C_uwSaiFlags);
    SAI_fn_bRemoveValueFromTable(&p_stMSLight->stOffsetVect, C_uwSaiFlags);
    SAI_fn_bRemoveValueFromTable(&p_stMSLight->stAngle, C_uwSaiFlags);
    SAI_fn_bRemoveValueFromTable(&p_stMSLight->bPulsing, C_uwSaiFlags);
    SAI_fn_bRemoveValueFromTable(&p_stMSLight->xStepPulse, C_uwSaiFlags);
    SAI_fn_bRemoveValueFromTable(&p_stMSLight->xMaxRangePulse, C_uwSaiFlags);
    SAI_fn_bRemoveValueFromTable(&p_stMSLight->bLocalLight, C_uwSaiFlags);
    SAI_fn_bRemoveValueFromTable(&p_stMSLight->bOnlyLocalLight, C_uwSaiFlags);
    SAI_fn_bRemoveValueFromTable(&p_stMSLight->bGiroPhare, C_uwSaiFlags);
    SAI_fn_bRemoveValueFromTable(&p_stMSLight->xStepGiro, C_uwSaiFlags);
    SAI_fn_bRemoveValueFromTable(&p_stMSLight->xGiroAngle, C_uwSaiFlags);
}

/* 0x186160 — crée le bloc lumière : lumière GLI de type 1, maillon de secteur, valeurs sauvegardées
 * EN: creates the light block: GLI light of type 1, sector link, saved values */
void fn_vLightAlloc(tdstEngineObject *p_stObject)
{
    tdstMSLight *p_stMSLight;

    fn_vCheckBlockForAlloc(p_stObject, (void *const *)&p_stObject->h_MSLight);
    p_stMSLight = (tdstMSLight *)HMU_fn_p_vMalloc(sizeof(tdstMSLight), 0);
    p_stMSLight->xGiroAngle = 0.0f;
    p_stMSLight->stOffsetVect.xX = 0.0f;
    p_stMSLight->stOffsetVect.xY = 0.0f;
    p_stMSLight->stOffsetVect.xZ = 0.0f;
    GLI_xCreateLight(&p_stMSLight->p_stLight, 1);
    p_stMSLight->hLightInSector = SECT_fn_hCreateElementLstDNMLights();
    p_stObject->h_MSLight = p_stMSLight;
    fn_vMSLightInsertInSaiTables(p_stMSLight);
}

/* ====================================================================================================== */
/* Son (MSSound) | EN: Sound (MSSound) */

/* 0x186800 0x18d910 0x182710 0x1b81e0 — deuxième mot de la structure (code partagé par d'autres accesseurs)
 * EN: second word of the structure (code shared by other accessors) */
ubiS32 fn_xMSSoundGetBackGroundDistance(tdstMSSound *p_stMSSound)
{
    return p_stMSSound->lBackGroundDistance;
}

/* 0x186850 0x188760 0x1d89c0 0x1e02c0 0x1e0930 0x218eb0 0x221890 0x22a3d0 0x22bdb0 0x231ee0 0x23b740 0x244e90
 * 0x24b070 0x24bf40 0x24c9f0 0x24e7b0 0x2533a0 0x260c00 0x261510 0x26c400 0x27f2e0 0x28bb50 */
void fn_vMSSoundSetSaturationDistance(tdstMSSound *p_stMSSound, ubiS32 lDistance)
{
    p_stMSSound->lSaturationDistance = lDistance;
}

/* 0x1867b0 0x1b8190 */
void fn_vMSSoundSetBackGroundDistance(tdstMSSound *p_stMSSound, ubiS32 lDistance)
{
    p_stMSSound->lBackGroundDistance = lDistance;
}

/* 0x186700 */
void fn_vMSSoundSetMechaCharacter(tdstMSSound *p_stMSSound, HIE_tdstSuperObject *hCharacter)
{
    p_stMSSound->hMechaCharacter = hCharacter;
}

/* 0x186980 */
void fn_vMSSoundDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit)
{
    fn_vCheckBlock(p_stObject, (void *const *)&p_stObject->h_MSSound);
}

/* Valeurs du son sauvegardées (SAI) pour la réinitialisation | EN: Sound values saved (SAI) for reinitialization */
static void fn_vMSSoundInsertInSaiTables(tdstMSSound *p_stMSSound)
{
    SAI_fn_bInsertLongInTable(&p_stMSSound->lSaturationDistance, C_uwSaiFlags);
    SAI_fn_bInsertLongInTable(&p_stMSSound->lBackGroundDistance, C_uwSaiFlags);
    SAI_fn_bInsertCharInTable(&p_stMSSound->ucRollOffFlag, C_uwSaiFlags);
}

/* 0x186a70 — à la première initialisation (eObjectInit 1) : valeurs sauvegardées, pas de personnage mécanique
 * EN: on the first initialization (eObjectInit 1): saved values, no mechanical character */
void fn_vMSSoundInit(tdstEngineObject *p_stObject, ubiU32 eObjectInit)
{
    fn_vCheckBlock(p_stObject, (void *const *)&p_stObject->h_MSSound);
    if ((ubiS32)eObjectInit == 1) {
        fn_vMSSoundInsertInSaiTables(p_stObject->h_MSSound);
        p_stObject->h_MSSound->hMechaCharacter = NULL;
    }
}

/* 0x186bb0 */
void fn_vMSSoundFree(tdstEngineObject *p_stObject)
{
    tdstMSSound *p_stMSSound;

    fn_vCheckBlock(p_stObject, (void *const *)&p_stObject->h_MSSound);
    p_stMSSound = p_stObject->h_MSSound;
    SAI_fn_bRemoveValueFromTable(&p_stMSSound->lSaturationDistance, C_uwSaiFlags);
    SAI_fn_bRemoveValueFromTable(&p_stMSSound->lBackGroundDistance, C_uwSaiFlags);
    SAI_fn_bRemoveValueFromTable(&p_stMSSound->ucRollOffFlag, C_uwSaiFlags);
}

/* 0x186cb0 */
void fn_vMSSoundAlloc(tdstEngineObject *p_stObject)
{
    tdstMSSound *p_stMSSound;

    fn_vCheckBlockForAlloc(p_stObject, (void *const *)&p_stObject->h_MSSound);
    p_stMSSound = (tdstMSSound *)HMU_fn_p_vMalloc(sizeof(tdstMSSound), 0);
    SND_fn_vGetDefaultRollOff(p_stMSSound);
    p_stMSSound->hMechaCharacter = NULL;
    p_stObject->h_MSSound = p_stMSSound;
    fn_vMSSoundInsertInSaiTables(p_stMSSound);
}

/* ====================================================================================================== */
/* Micros | EN: Microphones */

/* Retire un maillon de sa liste (LST2) et remet ses liens à zéro
 * EN: Removes a link from its list (LST2) and resets its links to zero */
static void fn_vMicroNodeIsolate(tdstMicroNode *hNode)
{
    tdstMicroList *hList;

    if (hNode->hNextBrother != NULL)
        hNode->hNextBrother->hPrevBrother = hNode->hPrevBrother;
    if (hNode->hPrevBrother != NULL)
        hNode->hPrevBrother->hNextBrother = hNode->hNextBrother;
    hList = hNode->hFather;
    if (hList != NULL) {
        hList->lNumberOfElements--;
        if (hNode->hFather->hFirstElement == hNode)
            hNode->hFather->hFirstElement = hNode->hNextBrother;
        if (hNode->hFather->hLastElement == hNode)
            hNode->hFather->hLastElement = hNode->hPrevBrother;
    }
}

/* Personnage dont le micro a le numéro de son lMicro (nul si aucun)
 * EN: Character whose microphone has sound number lMicro (null if none) */
static tdstEngineObject *fn_p_stFindMicroObject(ubiS32 lMicro)
{
    tdstMicroNode *hNode;

    for (hNode = GAM_g_stMicroList.hFirstElement; hNode != NULL; hNode = hNode->hNextBrother)
        if (hNode->lMicroSound == lMicro)
            return hNode->p_stObject;
    return NULL;
}

/* 0x1835e0 — ajoute un micro au personnage (en fin de liste)
 * EN: adds a microphone to the character (at the end of the list) */
void fn_vAddMicro(tdstEngineObject *p_stObject)
{
    tdstMicroList *hList = &GAM_g_stMicroList;
    tdstMicroNode *hNode = (tdstMicroNode *)HMU_fn_p_vMalloc(sizeof(tdstMicroNode), 0);

    hNode->hNextBrother = NULL;
    hNode->hPrevBrother = NULL;
    hNode->hFather = NULL;
    hNode->lMicroSound = SND_fn_lCreateMicroSound();
    hNode->p_stObject = p_stObject;
    fn_vMicroNodeIsolate(hNode);
    hNode->hPrevBrother = NULL;
    hNode->hFather = NULL;
    hNode->hNextBrother = NULL;

    hNode->hPrevBrother = hList->hLastElement;
    hNode->hFather = hList;
    if (hList->hFirstElement == NULL)
        hList->hFirstElement = hNode;
    else
        hList->hLastElement->hNextBrother = hNode;
    hList->hLastElement = hNode;
    hList->lNumberOfElements++;
    p_stObject->h_Micro->bIsActive = 1;
}

/* 0x1834b0 — enlève le micro du personnage (le dernier trouvé ; le maillon n'est pas libéré)
 * EN: removes the character's microphone (the last one found; the link is not freed) */
void fn_vDeleteMicro(tdstEngineObject *p_stObject)
{
    tdstMicroNode *hFound = NULL;
    tdstMicroNode *hNode;

    for (hNode = GAM_g_stMicroList.hFirstElement; hNode != NULL; hNode = hNode->hNextBrother)
        if (hNode->p_stObject == p_stObject)
            hFound = hNode;
    if (hFound == NULL)
        return;
    SND_fn_vDestroyMicroSound(hFound->lMicroSound);
    fn_vMicroNodeIsolate(hFound);
    hFound->hNextBrother = NULL;
    hFound->hPrevBrother = NULL;
    hFound->hFather = NULL;
    p_stObject->h_Micro->bIsActive = 0;
}

/* 0x183370 — enlève tous les micros | EN: removes all microphones */
void fn_vRemoveAllMicros(void)
{
    tdstMicroList *hList = &GAM_g_stMicroList;
    tdstMicroNode *hNode = hList->hFirstElement;
    tdstMicroNode *hNext = hNode != NULL ? hNode->hNextBrother : NULL;

    while (hNode != NULL) {
        SND_fn_vDestroyMicroSound(hNode->lMicroSound);
        fn_vMicroNodeIsolate(hNode);
        hNode->hNextBrother = NULL;
        hNode->hPrevBrother = NULL;
        hNode->hFather = NULL;
        hNode = hNext;
        hNext = hNext != NULL ? hNext->hNextBrother : NULL;
    }
    hList->hFirstElement = NULL;
    hList->hLastElement = NULL;
    hList->lNumberOfElements = 0;
}

/* 0x184620 — active ou coupe le micro du personnage | EN: activates or cuts the character's microphone */
void fn_vMicroSetActivationFlag(tdstEngineObject *p_stObject, tdstMicro *p_stMicro, ubiU8 bActive)
{
    if (bActive) {
        if (p_stMicro->bIsActive == 0)
            fn_vAddMicro(p_stObject);
    } else {
        if (p_stMicro->bIsActive != 0)
            fn_vDeleteMicro(p_stObject);
    }
    p_stMicro->bIsActive = bActive;
}

/* 0x1845a0 */
tdstEngineObject *fn_hReturnHandleMicroFromIndex(ubiS32 lMicro)
{
    return fn_p_stFindMicroObject(lMicro);
}

/* 0x1844a0 — position (translation de la matrice globale) du personnage qui porte le micro
 * EN: position (translation of the global matrix) of the character carrying the microphone */
ubiU8 fn_bGetMicroPosition(ubiS32 lMicro, MTH3D_tdstVector *p_stPosition)
{
    tdstEngineObject *p_stObject;
    HIE_tdstSuperObject *hSO;
    MTH3D_tdstVector stPosition;
    MAT_tdstTransformation *p_stMatrix;

    if (p_stPosition == NULL)
        return 0;
    p_stObject = fn_p_stFindMicroObject(lMicro);
    if (p_stObject == NULL)
        return 0;
    hSO = fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame);
    if (hSO == NULL)
        return 0;
    p_stMatrix = (MAT_tdstTransformation *)hSO->hGlobalMatrix;
    R3_CopyWord(&stPosition.xX, &p_stMatrix->stTransformMatrix.stCol_3.xX);
    R3_CopyWord(&stPosition.xY, &p_stMatrix->stTransformMatrix.stCol_3.xY);
    R3_CopyWord(&stPosition.xZ, &p_stMatrix->stTransformMatrix.stCol_3.xZ);
    *p_stPosition = stPosition;
    return 1;
}

/* Composante d'un vecteur du micro en 16.16 | EN: Component of a microphone vector in 16.16 */
static ubiS32 fn_lToFixed16(MTH_tdxReal xValue)
{
    return R3_FloatToS32(C_xMicroCoordinateScale * xValue);
}

/* 0x184380 */
ubiS32 fn_rGetMicroCoordinateX(ubiS32 lMicro)
{
    MTH3D_tdstVector stVector;

    if (!fn_bGetMicroPosition(lMicro, &stVector))
        return 0;
    return fn_lToFixed16(stVector.xX);
}

/* 0x184260 */
ubiS32 fn_rGetMicroCoordinateY(ubiS32 lMicro)
{
    MTH3D_tdstVector stVector;

    if (!fn_bGetMicroPosition(lMicro, &stVector))
        return 0;
    return fn_lToFixed16(stVector.xY);
}

/* 0x184140 */
ubiS32 fn_rGetMicroCoordinateZ(ubiS32 lMicro)
{
    MTH3D_tdstVector stVector;

    if (!fn_bGetMicroPosition(lMicro, &stVector))
        return 0;
    return fn_lToFixed16(stVector.xZ);
}

/* Axe iAxis du repère du micro exprimé dans le repère global du personnage
 * EN: Axis iAxis of the microphone frame expressed in the global frame of the character */
static ubiU8 fn_bGetMicroAxis(ubiS32 lMicro, MTH3D_tdstVector *p_stResult, int iAxis)
{
    tdstEngineObject *p_stObject;
    HIE_tdstSuperObject *hSO;
    tdstMicro *p_stMicro;
    MAT_tdstTransformation *p_stMicroMatrix;
    MTH3D_tdstVector a_stGlobal[3];
    MTH3D_tdstVector a_stMicro[3];
    MTH3D_tdstVector *p_stAxis;

    if (p_stResult == NULL)
        return 0;
    p_stObject = fn_p_stFindMicroObject(lMicro);
    if (p_stObject == NULL)
        return 0;
    hSO = fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame);
    if (hSO == NULL)
        return 0;
    p_stMicro = M_hEngineObject(hSO)->h_Micro;
    if (p_stMicro == NULL)
        return 0;
    p_stMicroMatrix = p_stMicro->hMicroMatrix;
    MAT_fn_vGetRotationVectors((MAT_tdstTransformation *)hSO->hGlobalMatrix, &a_stGlobal[0], &a_stGlobal[1],
                               &a_stGlobal[2]);
    MAT_fn_vGetRotationVectors(p_stMicroMatrix, &a_stMicro[0], &a_stMicro[1], &a_stMicro[2]);
    p_stAxis = &a_stMicro[iAxis];
    p_stResult->xX = R3_FMA(a_stGlobal[2].xX, p_stAxis->xZ,
                            R3_FMA(a_stGlobal[0].xX, p_stAxis->xX, a_stGlobal[1].xX * p_stAxis->xY));
    p_stResult->xY = R3_FMA(a_stGlobal[2].xY, p_stAxis->xZ,
                            R3_FMA(a_stGlobal[0].xY, p_stAxis->xX, a_stGlobal[1].xY * p_stAxis->xY));
    p_stResult->xZ = R3_FMA(a_stGlobal[2].xZ, p_stAxis->xZ,
                            R3_FMA(a_stGlobal[0].xZ, p_stAxis->xX, a_stGlobal[1].xZ * p_stAxis->xY));
    return 1;
}

/* 0x183940 — tangente du micro (deuxième axe de sa matrice) dans le repère global
 * EN: tangent of the microphone (second axis of its matrix) in the global frame */
ubiU8 fn_bGetMicroTangent(ubiS32 lMicro, MTH3D_tdstVector *p_stTangent)
{
    return fn_bGetMicroAxis(lMicro, p_stTangent, 1);
}

/* 0x183c60 — normale du micro (premier axe de sa matrice) dans le repère global
 * EN: normal of the microphone (first axis of its matrix) in the global frame */
ubiU8 fn_bGetMicroNormal(ubiS32 lMicro, MTH3D_tdstVector *p_stNormal)
{
    return fn_bGetMicroAxis(lMicro, p_stNormal, 0);
}

/* 0x183f70 — vitesse du personnage qui porte le micro (unités par seconde, supposé)
 * EN: speed of the character carrying the microphone (units per second, assumed) */
ubiU8 fn_bGetMicroVelocity(ubiS32 lMicro, MTH3D_tdstVector *p_stVelocity)
{
    tdstEngineObject *p_stObject;
    HIE_tdstSuperObject *hSO;
    DNM_stDynamics *p_stDynamics;
    MTH3D_tdstVector stSpeed;
    MTH3D_tdstVector stCopy;

    if (p_stVelocity == NULL)
        return 0;
    p_stObject = fn_p_stFindMicroObject(lMicro);
    if (p_stObject == NULL)
        return 0;
    hSO = fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame);
    if (hSO == NULL)
        return 0;
    if (M_hEngineObject(hSO)->h_Dynam == NULL)
        return 0;
    p_stDynamics = fn_p_stDynamGetDynamics(M_hEngineObject(hSO)->h_Dynam);
    if (p_stDynamics == NULL)
        return 0;
    if (p_stDynamics->m_lObjectType == 0) {
        MTH3D_tdstVector *p_stPrev = &p_stDynamics->m_pstReport->m_stAbsolutePrevSpeed.m_stLinear;
        MTH_tdxReal xFactor = 1000.0f / (MTH_tdxReal)GAM_g_stEngineStructure.ulUsefulDeltaTime;

        stSpeed.xX = p_stPrev->xX * xFactor;
        stSpeed.xY = p_stPrev->xY * xFactor;
        stSpeed.xZ = p_stPrev->xZ * xFactor;
    } else {
        stSpeed = p_stDynamics->m_stPreviousSpeed;
    }
    stCopy = stSpeed;
    *p_stVelocity = stCopy;
    return 1;
}

/* 0x183ee0 */
ubiS32 fn_rGetMicroVelocityX(ubiS32 lMicro)
{
    MTH3D_tdstVector stVector;

    if (!fn_bGetMicroVelocity(lMicro, &stVector))
        return 0;
    return fn_lToFixed16(stVector.xX);
}

/* 0x183e50 */
ubiS32 fn_rGetMicroVelocityY(ubiS32 lMicro)
{
    MTH3D_tdstVector stVector;

    if (!fn_bGetMicroVelocity(lMicro, &stVector))
        return 0;
    return fn_lToFixed16(stVector.xY);
}

/* 0x183dc0 */
ubiS32 fn_rGetMicroVelocityZ(ubiS32 lMicro)
{
    MTH3D_tdstVector stVector;

    if (!fn_bGetMicroVelocity(lMicro, &stVector))
        return 0;
    return fn_lToFixed16(stVector.xZ);
}

/* 0x1838b0 */
ubiS32 fn_rGetMicroTangentX(ubiS32 lMicro)
{
    MTH3D_tdstVector stVector;

    if (!fn_bGetMicroTangent(lMicro, &stVector))
        return 0;
    return fn_lToFixed16(stVector.xX);
}

/* 0x183820 */
ubiS32 fn_rGetMicroTangentY(ubiS32 lMicro)
{
    MTH3D_tdstVector stVector;

    if (!fn_bGetMicroTangent(lMicro, &stVector))
        return 0;
    return fn_lToFixed16(stVector.xY);
}

/* 0x183790 */
ubiS32 fn_rGetMicroTangentZ(ubiS32 lMicro)
{
    MTH3D_tdstVector stVector;

    if (!fn_bGetMicroTangent(lMicro, &stVector))
        return 0;
    return fn_lToFixed16(stVector.xZ);
}

/* 0x183bd0 */
ubiS32 fn_rGetMicroNormalX(ubiS32 lMicro)
{
    MTH3D_tdstVector stVector;

    if (!fn_bGetMicroNormal(lMicro, &stVector))
        return 0;
    return fn_lToFixed16(stVector.xX);
}

/* 0x183b40 */
ubiS32 fn_rGetMicroNormalY(ubiS32 lMicro)
{
    MTH3D_tdstVector stVector;

    if (!fn_bGetMicroNormal(lMicro, &stVector))
        return 0;
    return fn_lToFixed16(stVector.xY);
}

/* 0x183ab0 */
ubiS32 fn_rGetMicroNormalZ(ubiS32 lMicro)
{
    MTH3D_tdstVector stVector;

    if (!fn_bGetMicroNormal(lMicro, &stVector))
        return 0;
    return fn_lToFixed16(stVector.xZ);
}

/* 0x184750 0x184970 */
void fn_vMicroDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit)
{
    fn_vCheckBlock(p_stObject, (void *const *)&p_stObject->h_Micro);
}

/* 0x184840 — aux initialisations 1 et 2, rebranche le micro s'il était actif
 * EN: on initializations 1 and 2, reconnects the microphone if it was active */
void fn_vMicroInit(tdstEngineObject *p_stObject, ubiU32 eObjectInit)
{
    fn_vCheckBlock(p_stObject, (void *const *)&p_stObject->h_Micro);
    if ((ubiS32)eObjectInit > 0 && (ubiS32)eObjectInit < 3 && p_stObject->h_Micro->bIsActive != 0)
        fn_vAddMicro(p_stObject);
}

/* 0x184a50 — crée le micro ; sa matrice a pour axes I = -Y si le personnage a des infos de caméra (+Y sinon),
 * J = -X, K = +Z
 * EN: creates the microphone; its matrix has as axes I = -Y if the character has camera info (+Y otherwise),
 * J = -X, K = +Z */
void fn_vMicroAlloc(tdstEngineObject *p_stObject)
{
    tdstMicro *p_stMicro;
    MTH3D_tdstVector stI;
    MTH3D_tdstVector stJ;
    MTH3D_tdstVector stK;

    fn_vCheckBlockForAlloc(p_stObject, (void *const *)&p_stObject->h_Micro);
    p_stMicro = (tdstMicro *)HMU_fn_p_vMalloc(sizeof(tdstMicro), 0);
    p_stMicro->hMicroMatrix = GEO_fn_hCreateMatrix();
    p_stObject->h_Micro = p_stMicro;
    stJ.xX = -1.0f;
    stJ.xY = 0.0f;
    stJ.xZ = 0.0f;
    stK.xX = 0.0f;
    stK.xY = 0.0f;
    stK.xZ = 1.0f;
    stI.xX = 0.0f;
    stI.xY = p_stObject->h_Cineinfo != NULL ? -1.0f : 1.0f;
    stI.xZ = 0.0f;
    MAT_fn_vSetRotationVectors(p_stObject->h_Micro->hMicroMatrix, &stI, &stJ, &stK);
}

/* ====================================================================================================== */
/* Listes du secteur | EN: Sector lists */

/* 0x188820 — retire le personnage des listes de son secteur (personnages, et lumières s'il en porte une)
 * EN: removes the character from the lists of its sector (characters, and lights if it carries one) */
void fn_vRemoveObjectInSectorList(HIE_tdstSuperObject *hCharacter)
{
    SECT_fn_vIsolateCharListNode(M_hEngineObject(hCharacter)->h_SectInfo->hNodeInSector);
    if (M_hEngineObject(hCharacter)->h_MSLight != NULL)
        SECT_fn_vIsolateDNMLightsListNode(fn_hMSLightGetLightNodeInSector(M_hEngineObject(hCharacter)->h_MSLight));
}

/* 0x1888c0 — insère le personnage dans les listes du secteur hSector (en tête s'il est une plate-forme) ; sa
 * lumière va dans la liste des lumières du secteur, sauf lumière locale (drapeau 0x20000 du super-objet posé
 * pour une lumière uniquement locale)
 * EN: inserts the character into the lists of sector hSector (at the head if it is a platform); its
 * light goes into the sector's light list, except a local light (flag 0x20000 of the superobject set
 * for a purely local light) */
void fn_vInsertObjectInSectorList(HIE_tdstSuperObject *hSector, HIE_tdstSuperObject *hCharacter)
{
    tdstSectInfo *p_stSectInfo = M_hEngineObject(hCharacter)->h_SectInfo;
    tdstMSLight *p_stMSLight;

    SECT_fn_vIsolateCharListNode(p_stSectInfo->hNodeInSector);
    if (M_hStdGame(hCharacter)->ucPlatFormType != 0)
        SECT_fn_vAddHeadCharListNode(hSector, p_stSectInfo->hNodeInSector);
    else
        SECT_fn_vAddTailCharListNode(hSector, p_stSectInfo->hNodeInSector);

    p_stMSLight = M_hEngineObject(hCharacter)->h_MSLight;
    if (p_stMSLight == NULL)
        return;
    if (fn_bMSLightGetLocalLight(p_stMSLight)) {
        if (fn_bMSLightGetOnlyLocalLight(p_stMSLight))
            hCharacter->ulFlags |= HIE_C_Flag_NoViewportLights;
        else
            hCharacter->ulFlags &= ~HIE_C_Flag_NoViewportLights;
        return;
    }
    SECT_fn_vIsolateDNMLightsListNode(fn_hMSLightGetLightNodeInSector(p_stMSLight));
    SECT_fn_vAddTailDNMLightsListNode(hSector, fn_hMSLightGetLightNodeInSector(p_stMSLight));
}

/* Fonctions de micro données au module son (template _tdstAllRetMicroSound, 17 pointeurs)
 * EN: Microphone functions given to the sound module (template _tdstAllRetMicroSound, 17 pointers) */
typedef struct tdstAllRetMicroSound {
    void *a_p_fnFunctions[17];
} tdstAllRetMicroSound;

ubiS32 RetMicroSonoreFILTRE(ubiS32 lMicro);
void SND_fn_vSetRetMicroSound(const void *p_stRetMicroSound);

/* 0x183260 — donne au module son les fonctions de position, vitesse, normale et tangente des micros ; vide la
 * liste des micros
 * EN: gives the sound module the position, velocity, normal and tangent functions of the microphones; empties the
 * microphone list */
void fn_vInitMicrosFunction(void)
{
    tdstAllRetMicroSound stRet;

    memset(&stRet, 0, sizeof(stRet));
    stRet.a_p_fnFunctions[0] = (void *)fn_rGetMicroCoordinateX;
    stRet.a_p_fnFunctions[1] = (void *)fn_rGetMicroCoordinateY;
    stRet.a_p_fnFunctions[2] = (void *)fn_rGetMicroCoordinateZ;
    stRet.a_p_fnFunctions[3] = (void *)fn_rGetMicroVelocityX;
    stRet.a_p_fnFunctions[4] = (void *)fn_rGetMicroVelocityY;
    stRet.a_p_fnFunctions[5] = (void *)fn_rGetMicroVelocityZ;
    stRet.a_p_fnFunctions[6] = (void *)fn_rGetMicroNormalX;
    stRet.a_p_fnFunctions[7] = (void *)fn_rGetMicroNormalY;
    stRet.a_p_fnFunctions[8] = (void *)fn_rGetMicroNormalZ;
    stRet.a_p_fnFunctions[9] = (void *)fn_rGetMicroTangentX;
    stRet.a_p_fnFunctions[10] = (void *)fn_rGetMicroTangentY;
    stRet.a_p_fnFunctions[11] = (void *)fn_rGetMicroTangentZ;
    stRet.a_p_fnFunctions[12] = (void *)RetMicroSonoreFILTRE;
    stRet.a_p_fnFunctions[13] = (void *)fn_bGetMicroPosition;
    stRet.a_p_fnFunctions[14] = (void *)fn_bGetMicroVelocity;
    stRet.a_p_fnFunctions[15] = (void *)fn_bGetMicroNormal;
    stRet.a_p_fnFunctions[16] = (void *)fn_bGetMicroTangent;
    SND_fn_vSetRetMicroSound(&stRet);
    GAM_g_stMicroList.hFirstElement = NULL;
    GAM_g_stMicroList.hLastElement = NULL;
    GAM_g_stMicroList.lNumberOfElements = 0;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
tdstMicroList GAM_g_stMicroList;   /* données+0x278bb4 */
#endif /* R3_NATIVE */
