/*
 * sect.c — module SECT : bornes, activité et listes (personnages, lumières dynamiques) des secteurs.
 * Les listes sont des listes LST2 doublement chaînées dont chaque nœud pointe vers son ancre (hFather).
 * Le secteur est toujours relu depuis le super-objet (hLinkedObject) après une écriture, comme l'original :
 * le nœud peut recouvrir le super-objet ou le secteur.
 * Vague 2 : liste des secteurs actifs (chaînée par les secteurs eux-mêmes : h_PreviousSectorInList /
 * h_NextSectorInList), activité voulue, brouillard. Globales : src/sect/globals.tsv.
 *
 * EN: sect.c — SECT module: bounds, activity and lists (characters, dynamic lights) of sectors.
 * The lists are doubly linked LST2 lists whose every node points to its anchor (hFather).
 * The sector is always reread from the superobject (hLinkedObject) after a write, like the original: the
 * node may overlap the superobject or the sector.
 * Wave 2: list of active sectors (chained through the sectors themselves: h_PreviousSectorInList /
 * h_NextSectorInList), wanted activity, fog. Globals: src/sect/globals.tsv.
 */
#include "sect.h"
#include "../platform/r3_port.h"

/* États d'activité d'un secteur (cCurrentActivity, cWantedActivity)
 * EN: Activity states of a sector (cCurrentActivity, cWantedActivity) */
#define SECT_C_cInactive 0
#define SECT_C_cActive 1
#define SECT_C_cNoWish (-1) /* aucune activité demandée / pas encore résolue
                             * EN: no activity requested / not yet resolved */

/* Retire un nœud de sa liste : chaînage des voisins, ancre (nombre, premier, dernier). Écrit comme une
 * macro parce que les deux types de nœuds ont la même disposition et que l'ordre de remise à zéro des
 * liens diffère d'une fonction à l'autre (il est donné par l'appelant).
 * EN: Removes a node from its list: chaining of the neighbors, anchor (count, first, last). Written as a macro
 * because the two node types have the same layout and the order in which the links are reset differs from
 * one function to another (it is given by the caller). */
#define SECT_M_UnlinkNode(hNode)                                              \
    do {                                                                      \
        if ((hNode)->hNextBrother != NULL)                                    \
            (hNode)->hNextBrother->hPrevBrother = (hNode)->hPrevBrother;      \
        if ((hNode)->hPrevBrother != NULL)                                    \
            (hNode)->hPrevBrother->hNextBrother = (hNode)->hNextBrother;      \
        if ((hNode)->hFather != NULL) {                                       \
            (hNode)->hFather->lNumberOfElements--;                            \
            if ((hNode)->hFather->hFirstElement == (hNode))                   \
                (hNode)->hFather->hFirstElement = (hNode)->hNextBrother;      \
            if ((hNode)->hFather->hLastElement == (hNode))                    \
                (hNode)->hFather->hLastElement = (hNode)->hPrevBrother;       \
        }                                                                     \
    } while (0)

/* Copie un vecteur mot à mot, en entiers et dans l'ordre X, Y, Z (comme l'original : lwz/stw alternés,
 * ce qui fixe le résultat quand source et destination se recouvrent)
 * EN: Copies a vector word by word, as integers and in X, Y, Z order (like the original: alternating lwz/stw,
 * which fixes the result when source and destination overlap) */
static inline void SECT_M_CopyVectorWords(MTH3D_tdstVector *p_stDst, const MTH3D_tdstVector *p_stSrc)
{
    R3_CopyWord(&p_stDst->xX, &p_stSrc->xX);
    R3_CopyWord(&p_stDst->xY, &p_stSrc->xY);
    R3_CopyWord(&p_stDst->xZ, &p_stSrc->xZ);
}

/* 0x179dd0 : le point est-il dans la boîte des bornes du secteur (bornes comprises) ? Un NaN compte
 * comme dedans.
 * EN: is the point in the box of the sector bounds (bounds included)? A NaN counts as inside. */
ACP_tdxBool SECT_fn_bIsInBorderBox(MTH3D_tdstVector *p_stPoint, SECT_tdstSector *p_stSector)
{
    MTH3D_tdstVector stMin = p_stSector->stMinPoint;
    MTH3D_tdstVector stMax = p_stSector->stMaxPoint;

    if (p_stPoint->xX < stMin.xX || p_stPoint->xX > stMax.xX)
        return 0;
    if (p_stPoint->xY < stMin.xY || p_stPoint->xY > stMax.xY)
        return 0;
    if (p_stPoint->xZ < stMin.xZ || p_stPoint->xZ > stMax.xZ)
        return 0;
    return 1;
}

/* 0x179060 : le secteur vient-il d'être demandé actif (voulu actif, pas encore actif) ?
 * EN: has the sector just been requested active (wanted active, not yet active)? */
ACP_tdxBool SECT_fn_bIsSectorNewlyActive(HIE_tdstSuperObject *hSO)
{
    SECT_tdstSector *p_stSector = SECT_M_Sector(hSO);
    ACP_tdxBool bResult = 0;

    if (p_stSector->cWantedActivity == SECT_C_cActive && p_stSector->cCurrentActivity != SECT_C_cActive)
        bResult = 1;
    return bResult;
}

/* 0x178fe0 : le secteur vient-il d'être demandé inactif (voulu inactif, encore actif) ?
 * EN: has the sector just been requested inactive (wanted inactive, still active)? */
ACP_tdxBool SECT_fn_bIsSectorNewlyInactive(HIE_tdstSuperObject *hSO)
{
    SECT_tdstSector *p_stSector = SECT_M_Sector(hSO);
    ACP_tdxBool bResult = 0;

    if (p_stSector->cWantedActivity == SECT_C_cInactive && p_stSector->cCurrentActivity != SECT_C_cInactive)
        bResult = 1;
    return bResult;
}

/* 0x179210 : secteur virtuel (sans géométrie propre) ? | EN: virtual sector (without geometry of its own)? */
ACP_tdxBool SECT_fn_bIsThisSectorVirtual(HIE_tdstSuperObject *hSO)
{
    return SECT_M_Sector(hSO)->xVirtual;
}

/* 0x166a00 : secteur suivant dans la liste des secteurs actifs | EN: next sector in the list of active sectors */
HIE_tdstSuperObject *SECT_fn_hGetActiveSectorListNext(HIE_tdstSuperObject *hSO)
{
    return SECT_M_Sector(hSO)->h_NextSectorInList;
}

/* 0x178d20 : coin maximal de la boîte des bornes | EN: maximum corner of the bounds box */
MTH3D_tdstVector *SECT_fn_p_stGetMaxPointInBorder(SECT_tdstSector *p_stSector)
{
    return &p_stSector->stMaxPoint;
}

/* 0x178d70 : coin minimal de la boîte des bornes | EN: minimum corner of the bounds box */
MTH3D_tdstVector *SECT_fn_p_stGetMinPointInBorder(SECT_tdstSector *p_stSector)
{
    return &p_stSector->stMinPoint;
}

/* 0x166c20 : rend le secteur actif (écrit seulement s'il ne l'est pas déjà)
 * EN: makes the sector active (written only if it is not already) */
void SECT_fn_vActivateSector(HIE_tdstSuperObject *hSO)
{
    SECT_tdstSector *p_stSector = SECT_M_Sector(hSO);

    if (p_stSector->cCurrentActivity != SECT_C_cActive)
        p_stSector->cCurrentActivity = SECT_C_cActive;
}

/* 0x166ab0 : rend le secteur inactif (écrit seulement s'il ne l'est pas déjà)
 * EN: makes the sector inactive (written only if it is not already) */
void SECT_fn_vDesactivateSector(HIE_tdstSuperObject *hSO)
{
    SECT_tdstSector *p_stSector = SECT_M_Sector(hSO);

    if (p_stSector->cCurrentActivity != SECT_C_cInactive)
        p_stSector->cCurrentActivity = SECT_C_cInactive;
}

/* 0x179490 : retire le nœud de sa liste et l'insère en tête de la liste des personnages du secteur
 * EN: removes the node from its list and inserts it at the head of the sector's character list */
void SECT_fn_vAddHeadCharListNode(HIE_tdstSuperObject *hSO, SECT_tdstListOfSOCharacters *hNode)
{
    SECT_M_UnlinkNode(hNode);
    hNode->hNextBrother = NULL;
    hNode->hFather = NULL;
    hNode->hPrevBrother = NULL;

    hNode->hNextBrother = SECT_M_Sector(hSO)->stListOfCharacters.hFirstElement;
    hNode->hFather = &SECT_M_Sector(hSO)->stListOfCharacters;
    if (SECT_M_Sector(hSO)->stListOfCharacters.hLastElement == NULL)
        SECT_M_Sector(hSO)->stListOfCharacters.hLastElement = hNode;
    else
        SECT_M_Sector(hSO)->stListOfCharacters.hFirstElement->hPrevBrother = hNode;
    SECT_M_Sector(hSO)->stListOfCharacters.hFirstElement = hNode;
    SECT_M_Sector(hSO)->stListOfCharacters.lNumberOfElements++;
}

/* 0x1795d0 : retire le nœud de sa liste et l'ajoute en queue de la liste des personnages du secteur
 * EN: removes the node from its list and appends it at the tail of the sector's character list */
void SECT_fn_vAddTailCharListNode(HIE_tdstSuperObject *hSO, SECT_tdstListOfSOCharacters *hNode)
{
    SECT_M_UnlinkNode(hNode);
    hNode->hPrevBrother = NULL;
    hNode->hFather = NULL;
    hNode->hNextBrother = NULL;

    hNode->hPrevBrother = SECT_M_Sector(hSO)->stListOfCharacters.hLastElement;
    hNode->hFather = &SECT_M_Sector(hSO)->stListOfCharacters;
    if (SECT_M_Sector(hSO)->stListOfCharacters.hFirstElement == NULL)
        SECT_M_Sector(hSO)->stListOfCharacters.hFirstElement = hNode;
    else
        SECT_M_Sector(hSO)->stListOfCharacters.hLastElement->hNextBrother = hNode;
    SECT_M_Sector(hSO)->stListOfCharacters.hLastElement = hNode;
    SECT_M_Sector(hSO)->stListOfCharacters.lNumberOfElements++;
}

/* 0x179270 : retire le nœud de sa liste et l'ajoute en queue de la liste des lumières dynamiques du secteur
 * EN: removes the node from its list and appends it at the tail of the sector's dynamic light list */
void SECT_fn_vAddTailDNMLightsListNode(HIE_tdstSuperObject *hSO, SECT_tdstListOfDNMLights *hNode)
{
    SECT_M_UnlinkNode(hNode);
    hNode->hPrevBrother = NULL;
    hNode->hFather = NULL;
    hNode->hNextBrother = NULL;

    hNode->hPrevBrother = SECT_M_Sector(hSO)->stListOfDNMLights.hLastElement;
    hNode->hFather = &SECT_M_Sector(hSO)->stListOfDNMLights;
    if (SECT_M_Sector(hSO)->stListOfDNMLights.hFirstElement == NULL)
        SECT_M_Sector(hSO)->stListOfDNMLights.hFirstElement = hNode;
    else
        SECT_M_Sector(hSO)->stListOfDNMLights.hLastElement->hNextBrother = hNode;
    SECT_M_Sector(hSO)->stListOfDNMLights.hLastElement = hNode;
    SECT_M_Sector(hSO)->stListOfDNMLights.lNumberOfElements++;
}

/* 0x1793b0 0x179710 : retire le nœud de sa liste et remet ses liens à zéro (la seconde copie sert à la
 * liste des personnages, de même disposition)
 * EN: removes the node from its list and resets its links (the second copy serves the character list, which has
 * the same layout) */
void SECT_fn_vIsolateDNMLightsListNode(SECT_tdstListOfDNMLights *hNode)
{
    SECT_M_UnlinkNode(hNode);
    hNode->hNextBrother = NULL;
    hNode->hPrevBrother = NULL;
    hNode->hFather = NULL;
}

/* 0x179ed0 0x179fd0 : lumière portée par le nœud | EN: light carried by the node */
void SECT_fn_vSetHandleOfLightsInDNMLightsList(SECT_tdstListOfDNMLights *hNode, GLI_tdstLight *hLight)
{
    hNode->hDNMLights = hLight;
}

/* 0x17a0d0 : centre de la boîte des bornes ; les six bornes sont lues avant d'écrire le résultat
 * EN: center of the bounds box; the six bounds are read before writing the result */
void SECT_fn_vGetCenterOfBorder(SECT_tdstSector *p_stSector, MTH3D_tdstVector *p_stCenter)
{
    MTH_tdxReal xX = (p_stSector->stMinPoint.xX + p_stSector->stMaxPoint.xX) * 0.5f;
    MTH_tdxReal xY = (p_stSector->stMinPoint.xY + p_stSector->stMaxPoint.xY) * 0.5f;
    MTH_tdxReal xZ = (p_stSector->stMinPoint.xZ + p_stSector->stMaxPoint.xZ) * 0.5f;

    p_stCenter->xX = xX;
    p_stCenter->xY = xY;
    p_stCenter->xZ = xZ;
}

/* 0x17a170 : copie du coin maximal | EN: copy of the maximum corner */
void SECT_fn_vGetMaxPointInBorder(SECT_tdstSector *p_stSector, MTH3D_tdstVector *p_stPoint)
{
    SECT_M_CopyVectorWords(p_stPoint, &p_stSector->stMaxPoint);
}

/* 0x17a1f0 : copie du coin minimal | EN: copy of the minimum corner */
void SECT_fn_vGetMinPointInBorder(SECT_tdstSector *p_stSector, MTH3D_tdstVector *p_stPoint)
{
    SECT_M_CopyVectorWords(p_stPoint, &p_stSector->stMinPoint);
}

/* ==== Liste des secteurs actifs et activité voulue ==== | EN: ==== List of active sectors and wanted activity ==== */

/* Type de lumière « brouillard » (GLI_lGetLightType) | EN: "Fog" light type (GLI_lGetLightType) */
#define SECT_C_uwFogLight 6

extern ubiU16 SECT_g_uwNbSectorsInActiveList;
extern HIE_tdstSuperObject *SECT_g_hLastActiveSector;
extern HIE_tdstSuperObject *SECT_g_hFirstActiveSector;
extern ubiS8 SECT_g_cFogForced; /* supposé : brouillard imposé partout | EN: assumed: fog imposed everywhere */

/* 0x1669b0 : liste des secteurs actifs vide | EN: list of active sectors empty */
void SECT_fnvInitGlobalsForActivity(void)
{
    SECT_g_hLastActiveSector = NULL;
    SECT_g_hFirstActiveSector = NULL;
}

/* 0x166a60 */
HIE_tdstSuperObject *SECT_fn_hGetActiveSectorListHead(void)
{
    return SECT_g_hFirstActiveSector;
}

/* 0x166b20 : retire le secteur de la liste des secteurs actifs (s'il y est)
 * EN: removes the sector from the list of active sectors (if it is in it) */
void SECT_fn_vRemoveSectorFromList(HIE_tdstSuperObject *hSO)
{
    SECT_tdstSector *p_stSector = SECT_M_Sector(hSO);
    HIE_tdstSuperObject *hOther;

    if (!p_stSector->ucInList)
        return;
    if (p_stSector->h_PreviousSectorInList != NULL) {
        SECT_M_Sector(p_stSector->h_PreviousSectorInList)->h_NextSectorInList = p_stSector->h_NextSectorInList;
    } else {
        hOther = p_stSector->h_NextSectorInList;
        SECT_g_hFirstActiveSector = hOther;
        if (hOther != NULL)
            SECT_M_Sector(hOther)->h_PreviousSectorInList = NULL;
    }
    if (p_stSector->h_NextSectorInList != NULL) {
        SECT_M_Sector(p_stSector->h_NextSectorInList)->h_PreviousSectorInList = p_stSector->h_PreviousSectorInList;
    } else {
        hOther = p_stSector->h_PreviousSectorInList;
        SECT_g_hLastActiveSector = hOther;
        if (hOther != NULL)
            SECT_M_Sector(hOther)->h_NextSectorInList = NULL;
    }
    p_stSector->h_NextSectorInList = NULL;
    p_stSector->h_PreviousSectorInList = NULL;
    p_stSector->ucInList = 0;
    SECT_g_uwNbSectorsInActiveList--;
}

/* 0x166c80 : ajoute le secteur en queue de la liste des secteurs actifs (s'il n'y est pas)
 * EN: appends the sector at the tail of the list of active sectors (if it is not in it) */
void SECT_fn_vAddSectorInList(HIE_tdstSuperObject *hSO)
{
    SECT_tdstSector *p_stSector = SECT_M_Sector(hSO);

    if (p_stSector->ucInList)
        return;
    if (SECT_g_hLastActiveSector != NULL) {
        SECT_M_Sector(SECT_g_hLastActiveSector)->h_NextSectorInList = hSO;
        p_stSector->h_PreviousSectorInList = SECT_g_hLastActiveSector;
        SECT_g_hLastActiveSector = hSO;
    } else {
        SECT_g_hLastActiveSector = hSO;
        SECT_g_hFirstActiveSector = hSO;
        p_stSector->h_PreviousSectorInList = NULL;
    }
    p_stSector->h_NextSectorInList = NULL;
    p_stSector->ucInList = 1;
    SECT_g_uwNbSectorsInActiveList++;
}

/* 0x178e10 : remet à zéro l'activité de tous les secteurs (fils du super-objet père des secteurs)
 * EN: resets the activity of all sectors (children of the father superobject of sectors) */
void SECT_fn_vInitActivationSector(HIE_tdstSuperObject *hFatherSector)
{
    HIE_tdstSuperObject *hChild;

    for (hChild = hFatherSector->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
        SECT_tdstSector *p_stSector = SECT_M_Sector(hChild);

        p_stSector->cCurrentActivity = SECT_C_cNoWish;
        p_stSector->ucInList = 0;
        p_stSector->h_PreviousSectorInList = NULL;
        p_stSector->h_NextSectorInList = NULL;
    }
    SECT_fnvInitGlobalsForActivity();
}

/* 0x178eb0 : applique l'activité voulue d'un secteur de la liste ; renvoie le secteur suivant (lu avant
 * un éventuel retrait), NULL si le secteur n'est pas dans la liste
 * EN: applies the wanted activity of a sector of the list; returns the next sector (read before a possible
 * removal), NULL if the sector is not in the list */
HIE_tdstSuperObject *SECT_fn_hResolveSectorNextActivity(HIE_tdstSuperObject *hSO)
{
    SECT_tdstSector *p_stSector = SECT_M_Sector(hSO);
    HIE_tdstSuperObject *hNext;

    if (!p_stSector->ucInList)
        return NULL;
    hNext = p_stSector->h_NextSectorInList;
    if (p_stSector->cWantedActivity == SECT_C_cActive && p_stSector->cCurrentActivity != SECT_C_cActive) {
        SECT_fn_vActivateSector(hSO);
    } else if (p_stSector->cWantedActivity == SECT_C_cInactive
               && p_stSector->cCurrentActivity != SECT_C_cInactive) {
        SECT_fn_vDesactivateSector(hSO);
        SECT_fn_vRemoveSectorFromList(hSO);
    }
    p_stSector->cWantedActivity = SECT_C_cNoWish;
    return hNext;
}

/* 0x1790e0 : demande une activité (refusée si -1 ou déjà demandée). Une demande en attente n'est remplacée
 * que si elle vaut -1, ou 0 par une demande « actif ». Une demande « actif » met le secteur dans la liste.
 * EN: requests an activity (refused if -1 or already requested). A pending request is replaced only if it is
 * -1, or 0 by an "active" request. An "active" request puts the sector in the list. */
ubiS8 SECT_fn_cSetWantedActivity(HIE_tdstSuperObject *hSO, ubiS8 cActivity)
{
    SECT_tdstSector *p_stSector = SECT_M_Sector(hSO);
    ubiS8 cWanted;

    if (cActivity == SECT_C_cNoWish)
        return 0;
    cWanted = p_stSector->cWantedActivity;
    if (cWanted == cActivity)
        return 0;
    if (cWanted == SECT_C_cNoWish || (cWanted == SECT_C_cInactive && cActivity == SECT_C_cActive))
        p_stSector->cWantedActivity = cActivity;
    if (cActivity == SECT_C_cActive && !p_stSector->ucInList)
        SECT_fn_vAddSectorInList(hSO);
    return 1;
}

/* 0x179f50 0x17a050 : nouveau nœud de liste de lumières dynamiques (lumière non initialisée)
 * EN: new node of a dynamic light list (light not initialized) */
SECT_tdstListOfDNMLights *SECT_fn_hCreateElementLstDNMLights(void)
{
    SECT_tdstListOfDNMLights *hNode = (SECT_tdstListOfDNMLights *)HMU_fn_p_vMalloc(sizeof(*hNode), 0);

    hNode->hNextBrother = NULL;
    hNode->hPrevBrother = NULL;
    hNode->hFather = NULL;
    return hNode;
}

/* 0x1665f0 : brouillard du secteur : la première lumière statique de type brouillard est envoyée ; sans
 * brouillard, il est coupé (sauf s'il est imposé)
 * EN: sector fog: the first static light of fog type is sent; with no fog, it is turned off (unless imposed) */
void SECT_fn_vSendFogToViewport(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *hSO)
{
    SECT_tdstStaticLightNode *hNode;
    (void)p_stVpt;

    if (SECT_g_cFogForced != 0) {
        GLI_vFogOn();
        return;
    }
    for (hNode = SECT_M_Sector(hSO)->stListOfStaticLights.hFirstElement; hNode != NULL;
         hNode = hNode->hNextBrother) {
        GLI_tdstLight *hLight = hNode->hLight;

        if ((ubiU16)GLI_lGetLightType(hLight) == SECT_C_uwFogLight) {
            SECT_tdstColor stColor;
            MTH_tdxReal xInfinite, xFar, xBlendFar, xNear, xBlendNear;

            GLI_xGetLightColor(hLight, &stColor);
            xInfinite = GLI_fn_xFogGetInfinite(hLight);
            xFar = GLI_fn_xFogGetFar(hLight);
            xBlendFar = GLI_fn_xFogGetBlendFar(hLight);
            xNear = GLI_fn_xFogGetNear(hLight);
            xBlendNear = GLI_fn_xFogGetBlendNear(hLight);
            GLI_vSetFog2(xBlendNear, xNear, xBlendFar, xFar, xInfinite, &stColor);
            GLI_vFogOn();
            return;
        }
    }
    GLI_vFogOff();
}

/* ---- vague 6 ---- | EN: ---- wave 6 ---- */

#define SECT_C_ucLightLightsObjects 0x02 /* bits de GLI_ucGetObjectLighted (supposés)
                                          * EN: bits of GLI_ucGetObjectLighted (assumed) */
#define SECT_C_ucLightIsCartoon 0x04

/* Envoie au viewport les lumières dynamiques du secteur (une liste qui boucle sur elle-même s'arrête)
 * EN: Sends the sector's dynamic lights to the viewport (a list that loops on itself stops) */
static void SECT_fn_vSendDNMLightsOfSector(GLD_tdstViewportAttributes *p_stVpt, SECT_tdstSector *p_stSector)
{
    SECT_tdstListOfDNMLights *hNode, *hPrevious = NULL;
    ubiU8 ucLighted;

    for (hNode = p_stSector->stListOfDNMLights.hFirstElement; hNode != NULL && hNode != hPrevious;
         hPrevious = hNode, hNode = hNode->hNextBrother) {
        ucLighted = GLI_ucGetObjectLighted(hNode->hDNMLights);
        if (ucLighted & SECT_C_ucLightLightsObjects)
            GLI_vAddLightToViewport(p_stVpt, hNode->hDNMLights);
        if (ucLighted & SECT_C_ucLightIsCartoon)
            GLI_vAddCartoonLight(hNode->hDNMLights);
    }
}

/* 0x166740 : lumières dynamiques du secteur hSO, puis (hors transition) celles des secteurs en interaction
 * graphique et les lumières des AGO
 * EN: dynamic lights of sector hSO, then (outside transition) those of the sectors in graphic interaction and
 * the lights of the AGOs */
void SECT_fn_vSendDynamicLightsFromWhereIAmToViewport(GLD_tdstViewportAttributes *p_stVpt,
                                                      HIE_tdstSuperObject *hSO)
{
    SECT_tdstSector *p_stSector = SECT_M_Sector(hSO);
    SCT_tdstGraphicInteractionNode *hNode;

    SECT_fn_vSendDNMLightsOfSector(p_stVpt, p_stSector);
    if (fn_bIsTransitionInProgress())
        return;
    for (hNode = p_stSector->hFirstGraphicInteraction; hNode != NULL; hNode = hNode->pNext)
        SECT_fn_vSendDNMLightsOfSector(p_stVpt, SECT_M_Sector(hNode->hSector));
    GLI_vSendAGOLightsToViewport(p_stVpt);
}

#define SECT_C_xInfiniteDistance 3.4028220466166163e+38f

/* Point dans la boîte du secteur (bornes comprises ; NaN : dedans)
 * EN: Point in the sector box (bounds included; NaN: inside) */
static ACP_tdxBool SECT_fn_bPointInBox(MTH3D_tdstVector *p_stPoint, MTH3D_tdstVector *p_stMin,
                                       MTH3D_tdstVector *p_stMax)
{
    if (p_stPoint->xX < p_stMin->xX || p_stPoint->xX > p_stMax->xX)
        return 0;
    if (p_stPoint->xY < p_stMin->xY || p_stPoint->xY > p_stMax->xY)
        return 0;
    if (p_stPoint->xZ < p_stMin->xZ || p_stPoint->xZ > p_stMax->xZ)
        return 0;
    return 1;
}

/* 0x179b50 : secteur fils de hFatherSector qui contient le point : parmi les secteurs réels qui le contiennent,
 * celui de plus forte priorité (à priorité égale, celui dont le centre est le plus proche) ; à défaut un secteur
 * virtuel choisi de même ; à défaut le dernier fils (NULL s'il n'y en a pas). Priorités comptées à partir de 0.
 * EN: child sector of hFatherSector that contains the point: among the real sectors that contain it, the one
 * with the highest priority (at equal priority, the one whose center is closest); failing that a virtual
 * sector chosen the same way; failing that the last child (NULL if there is none). Priorities counted from
 * 0. */
HIE_tdstSuperObject *SECT_fn_hResearchInWhatSectorIAm(HIE_tdstSuperObject *hFatherSector, MTH3D_tdstVector *p_stPoint)
{
    HIE_tdstSuperObject *hChild, *hLast = NULL, *hBestReal = NULL, *hBestVirtual = NULL;
    MTH_tdxReal xBestReal = SECT_C_xInfiniteDistance, xBestVirtual = SECT_C_xInfiniteDistance, xDist;
    ubiS8 cBestReal = 0, cBestVirtual = 0, cPriority;
    SECT_tdstSector *p_stSector;
    MTH3D_tdstVector stMin, stMax, stCenter;

    for (hChild = hFatherSector->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
        p_stSector = SECT_M_Sector(hChild);
        hLast = hChild;
        stMin = p_stSector->stMinPoint;
        stMax = p_stSector->stMaxPoint;
        if (!SECT_fn_bPointInBox(p_stPoint, &stMin, &stMax))
            continue;
        SECT_fn_vGetCenterOfBorder(p_stSector, &stCenter);
        stCenter.xY = stCenter.xY - p_stPoint->xY;
        stCenter.xX = stCenter.xX - p_stPoint->xX;
        stCenter.xZ = stCenter.xZ - p_stPoint->xZ;
        xDist = (MTH_tdxReal)sqrt((double)(stCenter.xZ * stCenter.xZ
                                           + (stCenter.xX * stCenter.xX + stCenter.xY * stCenter.xY)));
        cPriority = (ubiS8)p_stSector->cPriority;
        if (!p_stSector->xVirtual) {
            if (cPriority > cBestReal) {
                xBestReal = xDist;
                hBestReal = hChild;
                cBestReal = cPriority;
            } else if (cPriority == cBestReal && xDist < xBestReal) {
                xBestReal = xDist;
                hBestReal = hChild;
            }
        } else {
            if (cPriority > cBestVirtual) {
                xBestVirtual = xDist;
                hBestVirtual = hChild;
                cBestVirtual = cPriority;
            } else if (cPriority == cBestVirtual && xDist < xBestVirtual) {
                hBestVirtual = hChild;
                xBestVirtual = xDist;
            }
        }
    }
    if (hBestReal == NULL)
        hBestReal = hBestVirtual;
    if (hBestReal == NULL)
        hBestReal = hLast;
    return hBestReal;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiS8 SECT_g_cFogForced;   /* données+0x19b1e4 */
HIE_tdstSuperObject *SECT_g_hFirstActiveSector;   /* données+0x1f89c4 */
HIE_tdstSuperObject *SECT_g_hLastActiveSector;   /* données+0x1f89c0 */
ubiU16 SECT_g_uwNbSectorsInActiveList;   /* données+0x1f89bc */
#endif /* R3_NATIVE */
