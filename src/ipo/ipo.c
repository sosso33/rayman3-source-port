/*
 * ipo.c — module IPO : couleurs précalculées (RLI) des objets physiques instanciés et transitions entre tables.
 * Globales : src/ipo/globals.tsv. Commentaire avant chaque fonction : décalages des copies d'origine.
 * EN: ipo.c — IPO module: precomputed colors (RLI) of instantiated physical objects and transitions between
 * tables. Globals: src/ipo/globals.tsv. Comment before each function: offsets of the original copies.
 */
#include "ipo.h"
#include "../platform/r3_port.h"

#define IPO_C_ulTypeIPO 0x20                  /* type de super-objet : objet physique instancié
                                               * EN: superobject type: instantiated physical object */
#define IPO_C_xMinSpeed 1e-9f                 /* vitesse minimale d'une transition (jamais nulle)
                                               * EN: minimum speed of a transition (never zero) */
#define IPO_C_xNoLightMapCoord 0.5f           /* coordonnée de lightmap des sommets sans source
                                               * EN: lightmap coordinate of vertices without a source */
#define IPO_C_ulNeverComputed 0xFFFFFFFFu

/* ---- Accesseurs | EN: ---- Accessors */

/* 0x176b70 */
void IPO_fn_vSetRadiosity(IPO_tdstInstanciatedPhysicalObject *hIPO, void *hRadiosity)
{
    hIPO->hRadiosity = hRadiosity;
}

/* 0x176bd0 */
void *IPO_fn_hGetRadiosity(IPO_tdstInstanciatedPhysicalObject *hIPO)
{
    return hIPO->hRadiosity;
}

/* 0x176c30 */
void *IPO_fn_hGetPhysicalObject(IPO_tdstInstanciatedPhysicalObject *hIPO)
{
    return hIPO->hPhysicalObject;
}

/* 0x139800 */
void IPO_fn_vSetRLITransitionsBlocking(ubiS8 cBlocked)
{
    IPO_g_cTransitionBlocked = cBlocked;
}

/* 0x139850 */
ubiS8 IPO_fn_bRLITransitionInProgress(void)
{
    return IPO_g_cTransitionInProgress;
}

/* ---- Calcul des couleurs d'une IPO | EN: ---- Computing the colors of an IPO */

/* 0x138320 : rapport déjà ajouté à l'IPO pendant l'ajout en cours (0 si elle n'a pas encore été calculée)
 * EN: ratio already added to the IPO during the addition in progress (0 if it has not been computed yet) */
MTH_tdxReal IPO_fn_fGetPreviousRatioForIPO(IPO_tdstInstanciatedPhysicalObject *hIPO)
{
    if ((ubiU8)IPO_g_cTransitionType != IPO_C_cAddTable)
        return 0.0f;
    if (hIPO->ulLastChange != IPO_g_ulChangeCounter)
        return 0.0f;
    return hIPO->xLastRatio;
}

/* 0x1383c0 : l'IPO a été calculée pour la transition et le rapport de la trame précédente
 * EN: the IPO was computed for the transition and ratio of the previous frame */
ubiS8 IPO_fn_bIPOIsUpToDate(IPO_tdstInstanciatedPhysicalObject *hIPO)
{
    if (hIPO->ulLastChange != IPO_g_ulChangeCounter)
        return 0;
    return hIPO->xLastRatio == IPO_g_xLastRatio;
}

/* Composante entière multipliée par un rapport, tronquée | EN: Integer component multiplied by a ratio, truncated */
static ubiS32 IPO_fn_lScale(MTH_tdxReal xRatio, ubiS16 swValue)
{
    return R3_FloatToS32(xRatio * (MTH_tdxReal)swValue);
}

/* 0x138450 : ajoute la table IPO_g_ucAddTable aux couleurs courantes : on retire la part déjà ajoutée
 * (xPreviousRatio) puis on ajoute la nouvelle (xRatio). Chaque composante est relue entre les deux étapes.
 * EN: adds table IPO_g_ucAddTable to the current colors: the part already added
 * (xPreviousRatio) is removed then the new one (xRatio) is added. Each component is reread between the two
 * steps. */
void IPO_fn_vInternalComputeRLI_Add(IPO_tdstInstanciatedPhysicalObject *hIPO, MTH_tdxReal xRatio,
                                    MTH_tdxReal xPreviousRatio)
{
    ISI_tdstColor *d_stAdd, *d_stDst;
    ubiS16 swNbDst, swNbAdd, swNb, i;

    if (hIPO->hRadiosity == NULL || hIPO->d_hRadiosityTables[IPO_g_ucAddTable] == NULL)
        return;
    d_stAdd = ISI_fn_dGetVertexRLI(hIPO->d_hRadiosityTables[IPO_g_ucAddTable]);
    swNbDst = ISI_fn_xGetNbVertexRLILOD(hIPO->hRadiosity, 0);
    swNbAdd = ISI_fn_xGetNbVertexRLILOD(hIPO->d_hRadiosityTables[IPO_g_ucAddTable], 0);
    swNb = swNbDst > swNbAdd ? swNbAdd : swNbDst;
    d_stDst = ISI_fn_dGetVertexRLI(hIPO->hRadiosity);
    for (i = 0; i < swNb; i++, d_stAdd++, d_stDst++) {
        d_stDst->xR = (ubiS16)(d_stDst->xR - IPO_fn_lScale(xPreviousRatio, d_stAdd->xR));
        d_stDst->xR = (ubiS16)(d_stDst->xR + IPO_fn_lScale(xRatio, d_stAdd->xR));
        d_stDst->xG = (ubiS16)(d_stDst->xG - IPO_fn_lScale(xPreviousRatio, d_stAdd->xG));
        d_stDst->xG = (ubiS16)(d_stDst->xG + IPO_fn_lScale(xRatio, d_stAdd->xG));
        d_stDst->xB = (ubiS16)(d_stDst->xB - IPO_fn_lScale(xPreviousRatio, d_stAdd->xB));
        d_stDst->xB = (ubiS16)(d_stDst->xB + IPO_fn_lScale(xRatio, d_stAdd->xB));
        d_stDst->xA = (ubiS16)(d_stDst->xA - IPO_fn_lScale(xPreviousRatio, d_stAdd->xA));
        d_stDst->xA = (ubiS16)(d_stDst->xA + IPO_fn_lScale(xRatio, d_stAdd->xA));
    }
}

/* Interpolation (1 - r) × a + r × b, tronquée | EN: Interpolation (1 - r) × a + r × b, truncated */
static ubiS16 IPO_fn_swBlend(MTH_tdxReal xOneMinusRatio, MTH_tdxReal xRatio, ubiS16 swFrom, ubiS16 swTo)
{
    MTH_tdxReal xTo = xRatio * (MTH_tdxReal)swTo;

    return (ubiS16)R3_FloatToS32(R3_FMA(xOneMinusRatio, (MTH_tdxReal)swFrom, xTo));
}

/* ISI d'une table (NULL s'il n'y en a pas) | EN: ISI of a table (NULL if there is none) */
static void *IPO_fn_hTable(IPO_tdstInstanciatedPhysicalObject *hIPO, ubiU8 ucTable)
{
    return hIPO->d_hRadiosityTables[ucTable];
}

/* 0x138760 : couleurs courantes = interpolation de la table IPO_g_ucCurrentTable vers IPO_g_ucNextTable (une
 * table absente compte pour IPO_g_stNullRLIColor) ; idem pour les coordonnées de lightmap. Les sommets en trop
 * de l'IPO sont mis à zéro.
 * EN: current colors = interpolation from table IPO_g_ucCurrentTable to IPO_g_ucNextTable (a
 * missing table counts as IPO_g_stNullRLIColor); same for the lightmap coordinates. The IPO's extra
 * vertices are zeroed. */
void IPO_fn_vInternalComputeRLI_Normal(IPO_tdstInstanciatedPhysicalObject *hIPO, MTH_tdxReal xRatio)
{
    MTH_tdxReal xOneMinusRatio = 1.0f - xRatio;
    ISI_tdstColor *d_stDst, *d_stFrom, *d_stTo;
    MTH_tdxReal *d_xLightMapFrom, *d_xLightMapTo, *d_xLightMapDst;
    void *hTable;
    ubiS16 swNbDst, swNbFrom, swNbTo, swNb, i;

    if (hIPO->hRadiosity == NULL)
        return;
    d_stDst = ISI_fn_dGetVertexRLI(hIPO->hRadiosity);
    hTable = IPO_fn_hTable(hIPO, IPO_g_ucCurrentTable);
    d_stFrom = hTable != NULL ? ISI_fn_dGetVertexRLI(hTable) : NULL;
    hTable = IPO_fn_hTable(hIPO, IPO_g_ucNextTable);
    d_stTo = hTable != NULL ? ISI_fn_dGetVertexRLI(hTable) : NULL;

    swNbDst = ISI_fn_xGetNbVertexRLILOD(hIPO->hRadiosity, 0);
    hTable = IPO_fn_hTable(hIPO, IPO_g_ucCurrentTable);
    swNbFrom = hTable != NULL ? ISI_fn_xGetNbVertexRLILOD(hTable, 0) : swNbDst;
    hTable = IPO_fn_hTable(hIPO, IPO_g_ucNextTable);
    swNbTo = hTable != NULL ? ISI_fn_xGetNbVertexRLILOD(hTable, 0) : swNbDst;
    swNb = swNbFrom < swNbTo ? swNbFrom : swNbTo;

    d_xLightMapFrom = ISI_fn_dGetVertexRLILODLightMapU(IPO_fn_hTable(hIPO, IPO_g_ucCurrentTable), 0);
    d_xLightMapTo = ISI_fn_dGetVertexRLILODLightMapU(IPO_fn_hTable(hIPO, IPO_g_ucNextTable), 0);
    d_xLightMapDst = ISI_fn_dGetVertexRLILODLightMapU(hIPO->hRadiosity, 0);

    for (i = 0; i < swNb; i++) {
        ISI_tdstColor *p_stFrom = d_stFrom != NULL ? &d_stFrom[i] : &IPO_g_stNullRLIColor;
        ISI_tdstColor *p_stTo = d_stTo != NULL ? &d_stTo[i] : &IPO_g_stNullRLIColor;

        d_stDst[i].xR = IPO_fn_swBlend(xOneMinusRatio, xRatio, p_stFrom->xR, p_stTo->xR);
        d_stDst[i].xG = IPO_fn_swBlend(xOneMinusRatio, xRatio, p_stFrom->xG, p_stTo->xG);
        d_stDst[i].xB = IPO_fn_swBlend(xOneMinusRatio, xRatio, p_stFrom->xB, p_stTo->xB);
        d_stDst[i].xA = IPO_fn_swBlend(xOneMinusRatio, xRatio, p_stFrom->xA, p_stTo->xA);
        d_xLightMapDst[i] = R3_FMA(xOneMinusRatio, d_xLightMapFrom[i], xRatio * d_xLightMapTo[i]);
    }
    for (i = swNb; i < swNbDst; i++) {
        d_stDst[i].xR = 0;
        d_stDst[i].xG = 0;
        d_stDst[i].xB = 0;
        d_stDst[i].xA = 0;
        d_xLightMapDst[i] = IPO_C_xNoLightMapCoord;
    }
}

/* Après un calcul : l'IPO est à jour pour la transition et le rapport courants
 * EN: After a computation: the IPO is up to date for the current transition and ratio */
static void IPO_fn_vMarkComputed(IPO_tdstInstanciatedPhysicalObject *hIPO)
{
    R3_CopyWord(&hIPO->xLastRatio, &IPO_g_xCurrentRatio);
    hIPO->ulLastChange = IPO_g_ulChangeCounter;
    GLI_vApplyChangesToObjectRLI(hIPO);
}

/* 0x138b50 : calcule les couleurs d'une IPO selon le type de transition en cours
 * EN: computes the colors of an IPO according to the type of transition in progress */
void IPO_fn_vInternalComputeRLI(IPO_tdstInstanciatedPhysicalObject *hIPO, MTH_tdxReal xRatio)
{
    ubiS8 cType = IPO_g_cTransitionType;

    if (cType == IPO_C_cChangeTable) {
        IPO_fn_vInternalComputeRLI_Normal(hIPO, xRatio);
        IPO_fn_vMarkComputed(hIPO);
    } else if (cType == IPO_C_cAddTable) {
        IPO_fn_vInternalComputeRLI_Add(hIPO, xRatio, IPO_fn_fGetPreviousRatioForIPO(hIPO));
        IPO_fn_vMarkComputed(hIPO);
    }
}

/* 0x138c70 : couleurs d'une IPO au rapport courant, si une transition est en cours
 * EN: colors of an IPO at the current ratio, if a transition is in progress */
void IPO_fn_vComputeRadiosity(IPO_tdstInstanciatedPhysicalObject *hIPO)
{
    if (IPO_g_cTransitionInProgress == 0)
        return;
    IPO_fn_vInternalComputeRLI(hIPO, IPO_g_xCurrentRatio);
}

/* 0x138da0 : met à jour, fils d'abord, les IPO de l'arbre qui ne sont pas à jour
 * EN: updates, children first, the IPOs of the tree that are not up to date */
void IPO_fn_vUpdateAllIPOAfterTransition(HIE_tdstSuperObject *hSO)
{
    HIE_tdstSuperObject *hChild;
    IPO_tdstInstanciatedPhysicalObject *hIPO;

    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
        IPO_fn_vUpdateAllIPOAfterTransition(hChild);
    if (HIE_fn_ulGetSuperObjectType(hSO) != IPO_C_ulTypeIPO)
        return;
    hIPO = HIE_fn_hGetSuperObjectObject(hSO);
    if (!IPO_fn_bIPOIsUpToDate(hIPO))
        IPO_fn_vInternalComputeRLI(hIPO, IPO_g_xCurrentRatio);
}

/* 0x139970 : remet les IPO de l'arbre (fils d'abord) sur la table 0
 * EN: puts the IPOs of the tree (children first) back on table 0 */
void IPO_fn_vReInitIPO(HIE_tdstSuperObject *hSO)
{
    HIE_tdstSuperObject *hChild;
    IPO_tdstInstanciatedPhysicalObject *hIPO;

    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
        IPO_fn_vReInitIPO(hChild);
    if (HIE_fn_ulGetSuperObjectType(hSO) != IPO_C_ulTypeIPO)
        return;
    hIPO = HIE_fn_hGetSuperObjectObject(hSO);
    if (hIPO->hRadiosity != NULL) {
        IPO_fn_vSetRadiosityFromIndex(hIPO, 0);
        hIPO->xLastRatio = 0.0f;
        hIPO->ulLastChange = IPO_C_ulNeverComputed;
    }
    GLI_vApplyChangesToObjectRLI(hIPO);
}

/* ---- Transitions */

/* Fin de transition : mise à jour des IPO restantes et remise à zéro
 * EN: End of transition: update of the remaining IPOs and reset */
static void IPO_fn_vEndTransition(void)
{
    R3_CopyWord(&IPO_g_xLastRatio, &IPO_g_xCurrentRatio);
    IPO_fn_vUpdateAllIPOAfterTransition(IPO_g_hRootSuperObject);
    IPO_g_cTransitionType = IPO_C_cNoTransition;
    IPO_g_cTransitionInProgress = 0;
    IPO_g_xRatioStep = 0.0f;
    IPO_g_xCurrentRatio = 0.0f;
}

/* 0x1391d0 : fin de trame : passage à la table suivante, ou fin de la transition
 * EN: end of frame: move to the next table, or end of the transition */
void IPO_fn_vFrameEndForRLITables(void)
{
    ubiS8 cType;
    ubiU8 bEnd = 0;

    if (IPO_g_cTransitionInProgress == 0)
        return;
    cType = IPO_g_cTransitionType;
    if (cType == IPO_C_cChangeTable) {
        if (!(IPO_g_xCurrentRatio < 1.0f)) {
            ubiU8 ucReached = IPO_g_ucNextTable;
            IPO_g_ucCurrentTable = ucReached;
            if (ucReached == IPO_g_ucTargetTable) {
                bEnd = 1;
            } else {
                /* table intermédiaire atteinte : on repart vers la suivante
                 * EN: intermediate table reached: set off again toward the next one */
                ubiU8 ucNb = IPO_g_ucNbRLITables;
                IPO_g_xCurrentRatio = 0.0f;
                IPO_g_xRatioStep = 0.0f;
                IPO_g_ucNextTable = (ubiU8)((ubiS32)(ucReached + 1) % (ubiS32)ucNb);
            }
        }
    } else if (cType == IPO_C_cAddTable) {
        MTH_tdxReal xTarget = IPO_g_xAddTarget;
        if (xTarget > 0.0f && !(IPO_g_xCurrentRatio < xTarget))
            bEnd = 1;
        else if (xTarget < 0.0f && !(IPO_g_xCurrentRatio > xTarget))
            bEnd = 1;
    } else {
        bEnd = 1;
    }
    if (bEnd)
        IPO_fn_vEndTransition();
}

/* 0x139380 : début de trame : avance du rapport d'après le temps écoulé, borné par la cible
 * EN: start of frame: advance of the ratio from the elapsed time, clamped to the target */
void IPO_fn_vFrameInitForRLITables(void)
{
    ubiU32 ulNow;
    ubiS8 cType;
    MTH_tdxReal xRatio, xStep;

    if (IPO_g_cTransitionInProgress == 0)
        return;
    ulNow = GAM_g_stEngineStructure.ulCurrentTimerCount;
    xStep = IPO_g_xSpeed * (MTH_tdxReal)(ubiU32)(ulNow - IPO_g_ulLastFrameTime);
    cType = IPO_g_cTransitionType;
    xRatio = IPO_g_xCurrentRatio;
    IPO_g_xLastRatio = xRatio;
    xRatio = xRatio + xStep;
    IPO_g_xRatioStep = xStep;
    IPO_g_xCurrentRatio = xRatio;
    if (cType == IPO_C_cChangeTable) {
        if (xRatio > 1.0f)
            IPO_g_xCurrentRatio = 1.0f;
    } else if (cType == IPO_C_cAddTable) {
        MTH_tdxReal xTarget = IPO_g_xAddTarget;
        if (!(xTarget < 0.0f)) {
            if (xRatio > xTarget)
                IPO_g_xCurrentRatio = xTarget;
        } else if (xRatio < xTarget) {
            IPO_g_xCurrentRatio = xTarget;
        }
    } else {
        IPO_g_cTransitionInProgress = 0;
    }
    IPO_g_ulLastFrameTime = ulNow;
}

/* Une transition peut-elle commencer vers la table cTable ? | EN: Can a transition start toward table cTable? */
static ubiU8 IPO_fn_bCanStartTransition(ubiS8 cTable)
{
    ubiU8 ucNb = IPO_g_ucNbRLITables;

    if (ucNb == 0 || cTable >= (ubiS32)ucNb || cTable < 0)
        return 0;
    return IPO_g_cTransitionBlocked == 0 || IPO_g_cTransitionInProgress == 0;
}

/* Transition lancée : nouvelle date de calcul pour les IPO
 * EN: Transition started: new computation date for the IPOs */
static void IPO_fn_vStartTransition(ubiS8 cType)
{
    IPO_g_cTransitionInProgress = 1;
    IPO_g_cTransitionType = cType;
    IPO_g_ulChangeCounter = IPO_g_ulChangeCounter + 1;
}

/* Vitesse d'une transition (jamais nulle) | EN: Speed of a transition (never zero) */
static void IPO_fn_vSetSpeed(MTH_tdxReal xSpeed)
{
    IPO_g_xSpeed = xSpeed;
    if (0.0f == xSpeed)
        IPO_g_xSpeed = IPO_C_xMinSpeed;
}

/* 0x1394a0 : ajoute la table cTable jusqu'au rapport xTarget, en ulDuration ms (immédiatement si 0)
 * EN: adds table cTable up to ratio xTarget, in ulDuration ms (immediately if 0) */
void IPO_fn_vSetAddRLITable(ubiS8 cTable, ubiU32 ulDuration, MTH_tdxReal xTarget)
{
    if (!IPO_fn_bCanStartTransition(cTable) || 0.0f == xTarget)
        return;
    IPO_g_xAddTarget = xTarget;
    IPO_g_ucAddTable = (ubiU8)cTable;
    if (ulDuration == 0) {
        IPO_g_xCurrentRatio = xTarget;
        IPO_g_xSpeed = 0.0f;
    } else {
        ubiU32 ulNow = GAM_g_stEngineStructure.ulCurrentTimerCount;
        IPO_g_ulTransitionDuration = ulDuration;
        IPO_g_xRatioStep = 0.0f;
        IPO_g_ulLastFrameTime = ulNow - 1;
        IPO_g_xCurrentRatio = 0.0f;
        IPO_fn_vSetSpeed(xTarget / (MTH_tdxReal)ulDuration);
    }
    IPO_fn_vStartTransition(IPO_C_cAddTable);
}

/* 0x1395e0 : passe à la table cTable (relative à la table courante si cAbsolute est nul), en ulDuration ms par table
 * traversée (immédiatement si 0)
 * EN: switches to table cTable (relative to the current table if cAbsolute is zero), in ulDuration ms per table
 * crossed (immediately if 0) */
void IPO_fn_vSetChangeOfRLITable(ubiS8 cTable, ubiU32 ulDuration, ubiS8 cAbsolute)
{
    ubiU8 ucNb = IPO_g_ucNbRLITables;
    ubiU8 ucTarget, ucCurrent;
    ubiS32 lNbSteps;

    if (!IPO_fn_bCanStartTransition(cTable))
        return;
    if (cAbsolute != 0)
        ucTarget = (ubiU8)cTable;
    else
        ucTarget = (ubiU8)((IPO_g_ucCurrentTable + cTable) % (ubiS32)ucNb);
    IPO_g_ucTargetTable = ucTarget;
    if (ulDuration == 0) {
        IPO_g_ucNextTable = ucTarget;
        IPO_g_ucCurrentTable = ucTarget;
        IPO_g_xRatioStep = 0.0f;
        IPO_g_xCurrentRatio = 1.0f;
    } else {
        ubiU32 ulNow = GAM_g_stEngineStructure.ulCurrentTimerCount;
        ucCurrent = IPO_g_ucCurrentTable;
        IPO_g_ulTransitionDuration = ulDuration;
        IPO_g_xRatioStep = 0.0f;
        IPO_g_ulLastFrameTime = ulNow - 1;
        IPO_g_xCurrentRatio = 0.0f;
        IPO_g_ucNextTable = (ubiU8)((ubiS32)(ucCurrent + 1) % (ubiS32)ucNb);
        /* nombre de tables à traverser, en tournant | EN: number of tables to cross, wrapping around */
        if (ucTarget > ucCurrent)
            lNbSteps = ucTarget - ucCurrent;
        else
            lNbSteps = ucTarget + (ucNb - ucCurrent);
        IPO_fn_vSetSpeed((MTH_tdxReal)lNbSteps / (MTH_tdxReal)ulDuration);
    }
    IPO_fn_vStartTransition(IPO_C_cChangeTable);
}

/* 0x139bf0 : remise à zéro des transitions au chargement du niveau, puis des IPO
 * EN: reset of transitions at level load, then of the IPOs */
void IPO_fn_vLevelReInitRLI(void)
{
    IPO_g_cTransitionBlocked = 1;
    IPO_g_cTransitionType = IPO_C_cNoTransition;
    IPO_g_ulChangeCounter = 0;
    IPO_g_cTransitionInProgress = 0;
    IPO_g_ulTransitionDuration = 0;
    IPO_g_ulLastFrameTime = 0;
    IPO_g_xRatioStep = 0.0f;
    IPO_g_xCurrentRatio = 0.0f;
    IPO_g_xLastRatio = 0.0f;
    IPO_g_xSpeed = 0.0f;
    IPO_g_ucCurrentTable = 0;
    IPO_g_ucNextTable = 0;
    IPO_g_ucTargetTable = 0;
    IPO_g_ucAddTable = 0;
    IPO_g_xAddTarget = 0.0f;
    IPO_fn_vReInitIPO(IPO_g_hRootSuperObject);
}

/* ---- vague 4 ---- | EN: ---- wave 4 ---- */

#define IPO_C_ucNoRLITable 255

/* 0x1398a0 : indice de la table RLI de ce nom (sans distinction de casse), 255 si aucune
 * EN: index of the RLI table with this name (case-insensitive), 255 if none */
ubiU8 IPO_fn_ucGetRLITableIndex(char *szName)
{
    ubiS32 i;

    for (i = 0; i < IPO_g_ucNbRLITables; i++) {
        if (IPO_g_a_szRLITableNames[i] != NULL && stricmp(IPO_g_a_szRLITableNames[i], szName) == 0)
            return (ubiU8)i;
    }
    return IPO_C_ucNoRLITable;
}

/* ---- vague 6 ---- | EN: ---- wave 6 ---- */

#define IPO_C_xNoLightMapU 0.5f /* coordonnée U de carte de lumière d'un sommet sans couleur de table (supposé)
                                 * EN: lightmap U coordinate of a vertex without a table color (assumed) */
#define IPO_C_ucMemoryChannelTables 0

/* Copie mémoire en ligne de CodeWarrior (tailles 1, 2, 4 et 8 copiées directement, sinon BlockMoveData)
 * EN: CodeWarrior's inline memory copy (sizes 1, 2, 4 and 8 copied directly, otherwise BlockMoveData) */
static void IPO_fn_vCopyBlock(void *p_vDst, void *p_vSrc, ubiS32 lSize)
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

/* Sommets [xFirst, xEnd) sans couleur : couleur nulle, U = 0.5
 * EN: Vertices [xFirst, xEnd) without color: null color, U = 0.5 */
static void IPO_fn_vClearVertices(ISI_tdstColor *d_stColors, MTH_tdxReal *d_xU, ubiS16 xFirst, ubiS16 xEnd)
{
    ubiS16 i;

    for (i = xFirst; i < xEnd; i++) {
        d_stColors[i].xR = 0;
        d_stColors[i].xG = 0;
        d_stColors[i].xB = 0;
        d_stColors[i].xA = 0;
        d_xU[i] = IPO_C_xNoLightMapU;
    }
}

/* 0x137df0 : couleurs courantes de l'IPO = celles de sa table RLI cIndex (niveau de détail 0) ; les sommets
 * en trop sont mis à zéro. Sans table cIndex, tout est mis à zéro.
 * EN: current colors of the IPO = those of its RLI table cIndex (level of detail 0); extra vertices
 * are zeroed. Without table cIndex, everything is zeroed. */
void IPO_fn_vSetRadiosityFromIndex(IPO_tdstInstanciatedPhysicalObject *hIPO, ubiS8 cIndex)
{
    ubiS16 xNbCurrent, xNbTable;
    ISI_tdstColor *d_stColors;
    MTH_tdxReal *d_xU;

    if (!(cIndex < IPO_g_ucNbRLITables) || cIndex < 0 || hIPO->d_hRadiosityTables == NULL)
        return;
    if (hIPO->d_hRadiosityTables[cIndex] != NULL) {
        xNbCurrent = ISI_fn_xGetNbVertexRLILOD(hIPO->hRadiosity, 0);
        xNbTable = ISI_fn_xGetNbVertexRLILOD(hIPO->d_hRadiosityTables[cIndex], 0);
        if (xNbCurrent <= xNbTable) {
            ISI_tdstColor *d_stSrc = ISI_fn_dGetVertexRLI(hIPO->d_hRadiosityTables[cIndex]);
            void *d_vSrcU;

            IPO_fn_vCopyBlock(ISI_fn_dGetVertexRLI(hIPO->hRadiosity), d_stSrc, xNbCurrent * 8);
            d_vSrcU = ISI_fn_dGetVertexRLILODLightMapU(hIPO->d_hRadiosityTables[cIndex], 0);
            IPO_fn_vCopyBlock(ISI_fn_dGetVertexRLILODLightMapU(hIPO->hRadiosity, 0), d_vSrcU, xNbCurrent * 4);
        } else {
            ISI_tdstColor *d_stSrc;
            void *d_vSrcU;

            d_stColors = ISI_fn_dGetVertexRLI(hIPO->hRadiosity);
            d_xU = (MTH_tdxReal *)ISI_fn_dGetVertexRLILODLightMapU(hIPO->hRadiosity, 0);
            d_stSrc = ISI_fn_dGetVertexRLI(hIPO->d_hRadiosityTables[cIndex]);
            IPO_fn_vCopyBlock(ISI_fn_dGetVertexRLI(hIPO->hRadiosity), d_stSrc, xNbTable * 8);
            d_vSrcU = ISI_fn_dGetVertexRLILODLightMapU(hIPO->d_hRadiosityTables[cIndex], 0);
            IPO_fn_vCopyBlock(ISI_fn_dGetVertexRLILODLightMapU(hIPO->hRadiosity, 0), d_vSrcU, xNbTable * 4);
            IPO_fn_vClearVertices(d_stColors, d_xU, xNbTable, xNbCurrent);
        }
    } else {
        xNbCurrent = ISI_fn_xGetNbVertexRLILOD(hIPO->hRadiosity, 0);
        d_xU = (MTH_tdxReal *)ISI_fn_dGetVertexRLILODLightMapU(hIPO->hRadiosity, 0);
        d_stColors = ISI_fn_dGetVertexRLI(hIPO->hRadiosity);
        IPO_fn_vClearVertices(d_stColors, d_xU, 0, xNbCurrent);
    }
}

/* 0x1768c0 : range les couleurs courantes de l'IPO (niveau de détail 0) dans sa table RLI cIndex, créée si besoin
 * (le nombre de tables du niveau suit). Seule la table 0 est acceptée (liste de tables d'une entrée allouée à la
 * demande) : renvoie 1, et 0 sans rien faire pour une autre table, malgré le préfixe v.
 * EN: stores the current colors of the IPO (level of detail 0) into its RLI table cIndex, created if needed
 * (the level's table count follows). Only table 0 is accepted (one-entry table list allocated on
 * demand): returns 1, and 0 without doing anything for another table, despite the v prefix. */
ubiS32 IPO_fn_vSetRadiosityToArray(IPO_tdstInstanciatedPhysicalObject *hIPO, ubiS8 cIndex)
{
    ISI_tdstColor *d_stSrc;
    void *d_vSrcU;
    ubiS32 lSize;

    if (cIndex != 0)
        return 0;
    if (hIPO->d_hRadiosityTables == NULL)
#ifndef R3_NATIVE
        hIPO->d_hRadiosityTables = (void **)HMU_fn_p_vMalloc(4, IPO_C_ucMemoryChannelTables);
#else
        hIPO->d_hRadiosityTables = (void **)HMU_fn_p_vMalloc(sizeof(void *), IPO_C_ucMemoryChannelTables);
#endif
    /* liste relue après l'écriture, comme l'original (lecture volatile : clang reprendrait la valeur écrite)
     * EN: list reread after the write, like the original (volatile read: clang would reuse the written value) */
    if ((*(void **volatile *)&hIPO->d_hRadiosityTables)[cIndex] == NULL) {
        void *hNew = ISI_fn_hCreateISI(1);

        hIPO->d_hRadiosityTables[cIndex] = hNew;
        {
            ubiS16 xNb = ISI_fn_xGetNbVertexRLILOD(hIPO->hRadiosity, 0);

            ISI_fn_hCreateISILOD(hIPO->d_hRadiosityTables[cIndex], 0, xNb);
            xNb = ISI_fn_xGetNbVertexRLILOD(hIPO->hRadiosity, 0);
            ISI_fn_pCreateISILODLightMapU(hIPO->d_hRadiosityTables[cIndex], 0, xNb);
        }
        if (IPO_g_ucNbRLITables < cIndex + 1)
            IPO_g_ucNbRLITables = (ubiU8)(cIndex + 1);
    }
    lSize = ISI_fn_xGetNbVertexRLILOD(hIPO->d_hRadiosityTables[cIndex], 0) * 8;
    d_stSrc = ISI_fn_dGetVertexRLI(hIPO->hRadiosity);
    IPO_fn_vCopyBlock(ISI_fn_dGetVertexRLI(hIPO->d_hRadiosityTables[cIndex]), d_stSrc, lSize);
    lSize = ISI_fn_xGetNbVertexRLILOD(hIPO->d_hRadiosityTables[cIndex], 0) * 4;
    d_vSrcU = ISI_fn_dGetVertexRLILODLightMapU(hIPO->hRadiosity, 0);
    IPO_fn_vCopyBlock(ISI_fn_dGetVertexRLILODLightMapU(hIPO->d_hRadiosityTables[cIndex], 0), d_vSrcU, lSize);
    return 1;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
char *IPO_g_a_szRLITableNames[10];   /* données+0x1eed48 */
ubiS8 IPO_g_cTransitionBlocked = 1;   /* données+0x10ba0 */
ubiS8 IPO_g_cTransitionInProgress;   /* données+0x1eed38 */
ubiS8 IPO_g_cTransitionType;   /* données+0x1eed40 */
ISI_tdstColor IPO_g_stNullRLIColor;   /* données+0x1eecf8 */
ubiU8 IPO_g_ucAddTable;   /* données+0x1eed1c */
ubiU8 IPO_g_ucCurrentTable;   /* données+0x1eed1f */
ubiU8 IPO_g_ucNextTable;   /* données+0x1eed1e */
ubiU8 IPO_g_ucTargetTable;   /* données+0x1eed1d */
ubiU32 IPO_g_ulChangeCounter;   /* données+0x1eed3c */
ubiU32 IPO_g_ulLastFrameTime;   /* données+0x1eed30 */
ubiU32 IPO_g_ulTransitionDuration;   /* données+0x1eed34 */
MTH_tdxReal IPO_g_xAddTarget;   /* données+0x1eed18 */
MTH_tdxReal IPO_g_xCurrentRatio;   /* données+0x1eed28 */
MTH_tdxReal IPO_g_xLastRatio;   /* données+0x1eed24 */
MTH_tdxReal IPO_g_xRatioStep;   /* données+0x1eed2c */
MTH_tdxReal IPO_g_xSpeed;   /* données+0x1eed20 */
#endif /* R3_NATIVE */
