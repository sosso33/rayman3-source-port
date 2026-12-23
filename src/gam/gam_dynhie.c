/*
 * gam_dynhie.c — module GAM : hiérarchie dynamique (acteurs actifs selon les secteurs), changement de secteur
 * des acteurs, drapeau « trop loin ».
 * Globales : src/gam/globals.tsv.
 *
 * EN: gam_dynhie.c — GAM module: dynamic hierarchy (active actors according to the sectors), sector change of
 * actors, "too far" flag.
 * Globals: src/gam/globals.tsv.
 */
#include "gam.h"
#include "../mat/mat.h"
#include "../sect/sect.h"

/* tdstStandardGame.ucMiscFlags (noms supposés) | EN: tdstStandardGame.ucMiscFlags (assumed names) */
#define GAM_C_ucFlagDesactivated 0x01
#define GAM_C_ucFlagActive 0x02
#define GAM_C_ucFlagInActiveWorld 0x04
#define GAM_C_ucFlagTooFar 0x80

#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(HIE_tdstSuperObject) == 0x80, "HIE_tdstSuperObject");
#endif

/* Nœud de liste de secteurs (interaction d'activité) | EN: Sector list node (activity interaction) */
typedef struct GAM_tdstSectorNode {
    HIE_tdstSuperObject *hSector;             /* +0x00 */
    struct GAM_tdstSectorNode *p_stNext;      /* +0x04 */
} GAM_tdstSectorNode;

/* Nœud de la liste des événements sonores d'un secteur | EN: Node of the list of sound events of a sector */
typedef struct GAM_tdstSoundEventNode {
    HIE_tdstSuperObject *hSectorFrom;         /* +0x00 secteur d'où l'on vient (NULL : tous)
                                               * EN: +0x00 sector we come from (NULL: all) */
    union {                                   /* +0x04 identifiant dans le fichier, adresse de l'événement sonore
                                                 après la retouche du chargement (voir SECT_tdstSoundEventNode)
                                                 EN: +0x04 identifier in the file, address of the sound event after
                                                 the load-time fixup (see
                                                 SECT_tdstSoundEventNode) */
        ubiS32 lSoundEvent;
        void *hSoundEvent;
    };
    struct GAM_tdstSoundEventNode *p_stNext;  /* +0x08 */
} GAM_tdstSoundEventNode;

/* Ancre de liste (premier, dernier, nombre) | EN: List anchor (first, last, count) */
typedef struct GAM_tdstAnchor {
    void *p_vFirst;
    void *p_vLast;
    ubiS32 lNumber;
} GAM_tdstAnchor;

#define GAM_M_SectInfo(hSO) (M_hEngineObject(hSO)->h_SectInfo)
#define GAM_M_Anchor(p_stSector, lOffset) ((GAM_tdstAnchor *)((ubiU8 *)(p_stSector) + (lOffset)))
#define GAM_M_ActivityList(p_stSector) ((GAM_tdstAnchor *)(p_stSector)->stListOfSectorsInActivityInteraction)
#define GAM_M_SoundEventList(p_stSector) ((GAM_tdstAnchor *)(p_stSector)->stListOfSoundEvent)

#define HIE_C_Flag_OnlyLocalLight 0x00020000u   /* ulFlags : l'acteur n'est éclairé que par sa lumière (supposé)
                                                 * EN: ulFlags: the actor is only lit by its own light (assumed) */
#define GAM_C_xLookAheadFactor 0.2f   /* anticipation de la position pour le test de changement de secteur
                                       * EN: anticipation of the position for the sector change test */
#define GAM_C_cSectorActive 1

typedef struct tdstNodeMainCharacter_ tdstNodeMainCharacter_;

extern tdstAlways GAM_g_stAlways;
extern ubiS16 HIE_g_wNbSuperImposedObjects;
extern HIE_tdstSuperObject *GAM_g_hInactiveDynamicWorld;
extern HIE_tdstSuperObject *GAM_g_hSectorWorld;
extern HIE_tdstSuperObject *GAM_g_hDynamicWorld;
extern HIE_tdstSuperObject *GAM_g_a_hMainCharOldSector[];
extern HIE_tdstSuperObject *GAM_g_hMainCharacter;
extern ubiS32 SND_g_lObjectTypeAmbiance;

HIE_tdstSuperObject *fn_h_SectInfoGetCurrentSector(tdstSectInfo *p_stSectInfo);
void fn_vInsertActorInDynamicHierarchy(HIE_tdstSuperObject *hSO, ubiU8 bActive);
tdstAlwaysActiveCharacter *fn_hGetFirstAlwaysActiveCharNode(void);
tdstAlwaysActiveCharacter *fn_hGetNextAlwaysActiveCharNode(tdstAlwaysActiveCharacter *hNode, ubiU8 ucMode);
HIE_tdstSuperObject *fn_hGetCharacterInAlwaysActiveCharacterNode(tdstAlwaysActiveCharacter *hNode);
void fn_vDesinitInactivePerso(void);
void fn_vClearDynamicHierarchy(HIE_tdstSuperObject *hSO);
tdstNodeMainCharacter_ *MC_fn_hGetFirstMainCharNode(void);
tdstNodeMainCharacter_ *MC_fn_hGetNextMainCharNode(tdstNodeMainCharacter_ *hNode);
HIE_tdstSuperObject *MC_fn_hGetCharacterInMainCharacterNode(tdstNodeMainCharacter_ *hNode);
ubiU8 MC_fn_ucIsCharacterInMainCharacterList(HIE_tdstSuperObject *hSO);
ACP_tdxBool CAM_fn_bSuperObjectIsACamera(HIE_tdstSuperObject *hSO);
void SECT_fn_vIsolateCharListNode(SECT_tdstListOfSOCharacters *hNode);
void SECT_fn_vSetCharacterPointerInCharacterList(SECT_tdstListOfSOCharacters *hNode, HIE_tdstSuperObject *hSO);
HIE_tdstSuperObject *SECT_fn_hResearchInWhatSectorIAm(HIE_tdstSuperObject *hFatherSector, MTH3D_tdstVector *p_stPoint);
void SCT_fn_vTestChangeSectorWithHistory(MTH3D_tdstVector *p_stOld, MTH3D_tdstVector *p_stNew,
                                         HIE_tdstSuperObject **p_hSector);
GLI_tdstLight *fn_p_stMSLightGetLight(tdstMSLight *p_stMSLight);
SECT_tdstListOfDNMLights *fn_hMSLightGetLightNodeInSector(tdstMSLight *p_stMSLight);
ubiU8 fn_bMSLightGetLocalLight(tdstMSLight *p_stMSLight);
ubiU8 fn_bMSLightGetOnlyLocalLight(tdstMSLight *p_stMSLight);
ubiU8 fn_ucIsAnAlwaysObject(tdstEngineObject *p_stObject);
ubiU8 fn_bGetIfCharacterIsInAlwaysActiveCharacterListAndDynamicallyActived(HIE_tdstSuperObject *hSO);
void fn_vInitObjectsWhenPlayerChangeSector(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hNewSector,
                                           HIE_tdstSuperObject *hOldSector);
ubiS32 SND_fn_s32SendRequestSound(R3_intptr_t lObject, R3_intptr_t lVoice, ubiS32 lType, void *hEvent, ubiS32 lPriority,
                                  void (*p_fnCallback)(ubiS32));

/* ---- Outils ---- | EN: ---- Tools ---- */

/* Détache un super-objet de son père (recopie en ligne de HIE_fn_vIsolate dans l'original)
 * EN: Detaches a superobject from its father (inline copy of HIE_fn_vIsolate in the original) */
static void GAM_fn_vIsolateInline(HIE_tdstSuperObject *hSO)
{
    if (hSO->hNextBrother != NULL)
        hSO->hNextBrother->hPrevBrother = hSO->hPrevBrother;
    if (hSO->hPrevBrother != NULL)
        hSO->hPrevBrother->hNextBrother = hSO->hNextBrother;
    if (hSO->hFather != NULL) {
        hSO->hFather->lNumberOfElements--;
        if (hSO->hFather->hFirstElement == hSO)
            hSO->hFather->hFirstElement = hSO->hNextBrother;
        if (hSO->hFather->hLastElement == hSO)
            hSO->hFather->hLastElement = hSO->hPrevBrother;
    }
    hSO->hNextBrother = NULL;
    hSO->hFather = NULL;
    hSO->hPrevBrother = NULL;
}

/* Rattache un acteur au monde dynamique inactif : en tête ou en queue selon son jeu standard (code recopié en
 * ligne dans l'original, après un appel à HIE_fn_vIsolate)
 * EN: Attaches an actor to the inactive dynamic world: at the head or tail according to its standard game (code
 * copied inline in the original, after a call to HIE_fn_vIsolate) */
static void GAM_fn_vMoveToInactiveWorld(HIE_tdstSuperObject *hSO)
{
    HIE_tdstSuperObject *hWorld;
    ubiU8 bInsertAtHead;

    HIE_fn_vIsolate(hSO);
    bInsertAtHead = M_hStdGame(hSO)->ucPlatFormType;
    hWorld = GAM_g_hInactiveDynamicWorld;
    GAM_fn_vIsolateInline(hSO);
    if (bInsertAtHead != 0) {
        hSO->hNextBrother = hWorld->hFirstElement;
        hSO->hFather = hWorld;
        if (hWorld->hLastElement == NULL)
            hWorld->hLastElement = hSO;
        else
            hWorld->hFirstElement->hPrevBrother = hSO;
        hWorld->hFirstElement = hSO;
    } else {
        hSO->hPrevBrother = hWorld->hLastElement;
        hSO->hFather = hWorld;
        if (hWorld->hFirstElement == NULL)
            hWorld->hFirstElement = hSO;
        else
            hWorld->hLastElement->hNextBrother = hSO;
        hWorld->hLastElement = hSO;
    }
    hWorld->lNumberOfElements++;
    M_hStdGame(hSO)->ucMiscFlags &= (ubiU8)~GAM_C_ucFlagInActiveWorld;
}

/* Place le nœud de l'acteur dans la liste des personnages de son secteur
 * EN: Places the actor's node in the list of characters of its sector */
static void GAM_fn_vPutInSectorCharList(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hSector)
{
    tdstSectInfo *p_stSectInfo = GAM_M_SectInfo(hSO);

    SECT_fn_vIsolateCharListNode((SECT_tdstListOfSOCharacters *)p_stSectInfo->hNodeInSector);
    if (M_hStdGame(hSO)->ucPlatFormType != 0)
        SECT_fn_vAddHeadCharListNode(hSector, (SECT_tdstListOfSOCharacters *)p_stSectInfo->hNodeInSector);
    else
        SECT_fn_vAddTailCharListNode(hSector, (SECT_tdstListOfSOCharacters *)p_stSectInfo->hNodeInSector);
}

/* Lumière portée par l'acteur : drapeau « lumière seulement locale », ou nœud déplacé dans le secteur
 * EN: Light carried by the actor: "local light only" flag, or node moved into the sector */
static void GAM_fn_vUpdateActorLight(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hSector)
{
    tdstMSLight *p_stMSLight = M_hEngineObject(hSO)->h_MSLight;

    if (p_stMSLight == NULL)
        return;
    if (fn_bMSLightGetLocalLight(p_stMSLight)) {
        if (fn_bMSLightGetOnlyLocalLight(p_stMSLight))
            hSO->ulFlags |= HIE_C_Flag_OnlyLocalLight;
        else
            hSO->ulFlags &= ~HIE_C_Flag_OnlyLocalLight;
    } else {
        SECT_fn_vIsolateDNMLightsListNode(fn_hMSLightGetLightNodeInSector(p_stMSLight));
        SECT_fn_vAddTailDNMLightsListNode(hSector, fn_hMSLightGetLightNodeInSector(p_stMSLight));
    }
}

/* Demande l'activité voulue à un secteur et à ceux de sa liste d'interaction d'activité
 * EN: Requests the wanted activity from a sector and those of its activity interaction list */
static void GAM_fn_vSetWantedActivityAround(HIE_tdstSuperObject *hSector, ubiS8 cActivity)
{
    GAM_tdstAnchor *p_stList;
    GAM_tdstSectorNode *p_stNode;
    ubiS32 lCount;

    SECT_fn_cSetWantedActivity(hSector, cActivity);
    p_stList = GAM_M_ActivityList(SECT_M_Sector(hSector));
    lCount = p_stList->lNumber;
    for (p_stNode = (GAM_tdstSectorNode *)p_stList->p_vFirst; lCount > 0; lCount--) {
        SECT_fn_cSetWantedActivity(p_stNode->hSector, cActivity);
        p_stNode = p_stNode->p_stNext;
    }
}

/* Secteur courant d'un personnage principal | EN: Current sector of a main character */
static HIE_tdstSuperObject *GAM_fn_hMainCharSector(tdstNodeMainCharacter_ *hNode)
{
    HIE_tdstSuperObject *hChar = MC_fn_hGetCharacterInMainCharacterNode(hNode);

    return fn_h_SectInfoGetCurrentSector(GAM_M_SectInfo(hChar));
}

/* Nombre d'acteurs « actifs » (drapeau 0x02) dans la liste des personnages d'un secteur
 * EN: Number of "active" actors (flag 0x02) in the list of characters of a sector */
static ubiS32 GAM_fn_lCountActiveChars(SECT_tdstSector *p_stSector)
{
    SECT_tdstListOfSOCharacters *p_stNode;
    ubiS32 lCount = 0;

    for (p_stNode = p_stSector->stListOfCharacters.hFirstElement; p_stNode != NULL; p_stNode = p_stNode->hNextBrother) {
        if (((M_hStdGame(p_stNode->hPointerOfCharacter)->ucMiscFlags >> 1) & 1) == 1)
            lCount++;
    }
    return lCount;
}

/* ---- Fonctions ---- | EN: ---- Functions ---- */

/* 0x1abe00 : insère dans la hiérarchie dynamique les acteurs toujours actifs, les « toujours là » (quand
 * bCheckSector est faux, actifs seulement si le compteur de leur secteur diffère de celui du moteur) et les
 * objets de la fenêtre fixe
 * EN: inserts into the dynamic hierarchy the always-active actors, the "always there" ones (when bCheckSector is
 * false, active only if the counter of their sector differs from the engine's) and the objects of the fixed
 * window */
void GAM_fn_vAddAlwaysActiveActors(ubiU8 bCheckSector)
{
    ubiS8 cCounter = (ubiS8)GAM_g_stEngineStructure.ulTrameNumber;
    tdstAlwaysActiveCharacter *hNode;
    HIE_tdstSuperObject *hAlways;
    R3_uintptr_t ulEntry, ulEnd;
    ubiS16 wNbFix, w;

    for (hNode = fn_hGetFirstAlwaysActiveCharNode(); hNode != NULL; hNode = fn_hGetNextAlwaysActiveCharNode(hNode, 1))
        fn_vInsertActorInDynamicHierarchy(fn_hGetCharacterInAlwaysActiveCharacterNode(hNode), bCheckSector);

    /* parcours borné par la fin du tableau parallèle (comparaison d'adresses, comme l'original)
     * EN: traversal bounded by the end of the parallel array (address comparison, like the original) */
    ulEntry = (R3_uintptr_t)GAM_g_stAlways.d_hAlwaysGenerator;
    hAlways = GAM_g_stAlways.d_stAlwaysSuperObject;
    ulEnd = ulEntry + GAM_g_stAlways.ulMaxNumberOfAlways * 4;
    for (; ulEntry < ulEnd; ulEntry += 4, hAlways++) {
        tdstEngineObject *p_stObject = (tdstEngineObject *)hAlways->hLinkedObject;
        ubiU8 bActive = 1;

        if (p_stObject->h_StandardGame == NULL)
            continue;
        if (!bCheckSector) {
            /* sans vérification demandée, l'acteur n'est actif que si son secteur a un compteur différent
             * EN: without the requested check, the actor is active only if its sector has a different counter */
            ubiU8 bOtherCounter = 0;
            ubiU8 bHasSector = 0;

            if (p_stObject->h_SectInfo != NULL && fn_h_SectInfoGetCurrentSector(p_stObject->h_SectInfo) != NULL)
                bHasSector = 1;
            if (bHasSector) {
                HIE_tdstSuperObject *hSector = fn_h_SectInfoGetCurrentSector(GAM_M_SectInfo(hAlways));

                if (cCounter != (ubiS8)SECT_M_Sector(hSector)->cCounter)
                    bOtherCounter = 1;
            }
            if (!bOtherCounter)
                bActive = 0;
        }
        fn_vInsertActorInDynamicHierarchy(hAlways, bActive);
    }

    wNbFix = HIE_g_wNbSuperImposedObjects;
    for (w = 0; w < wNbFix; w++)
        fn_vInsertActorInDynamicHierarchy(HIE_fn_hGetElementFormFixViewport(w), bCheckSector);
}

/* 0x1abf90 : insère (actifs) les personnages des secteurs qui viennent de devenir actifs
 * EN: inserts (active) the characters of the sectors that have just become active */
void GAM_fn_vAddActorsFromNewlyActiveSectors(void)
{
    HIE_tdstSuperObject *hSector;

    for (hSector = SECT_fn_hGetActiveSectorListHead(); hSector != NULL;
         hSector = SECT_fn_hGetActiveSectorListNext(hSector)) {
        SECT_tdstListOfSOCharacters *p_stNode;

        if (!SECT_fn_bIsSectorNewlyActive(hSector))
            continue;
        for (p_stNode = SECT_M_Sector(hSector)->stListOfCharacters.hFirstElement; p_stNode != NULL;
             p_stNode = p_stNode->hNextBrother)
            fn_vInsertActorInDynamicHierarchy(p_stNode->hPointerOfCharacter, 1);
    }
}

/* 0x1ac060 : passe dans le monde inactif les acteurs dont le secteur vient de devenir inactif. Le frère
 * suivant est demandé même après le dernier (lecture de la page 0 par HIE_fn_hForceGetSuperObjectNextBrother,
 * comme l'original).
 * EN: moves into the inactive world the actors whose sector has just become inactive. The next brother is
 * requested even after the last one (read of page 0 by HIE_fn_hForceGetSuperObjectNextBrother, like the
 * original). */
void GAM_fn_vRemoveActorsFromNewlyInactiveSectors(void)
{
    HIE_tdstSuperObject *hSO = GAM_g_hDynamicWorld->hFirstElement;
    HIE_tdstSuperObject *hNext = HIE_fn_hForceGetSuperObjectNextBrother(hSO);

    while (hSO != NULL) {
        if (hSO->ulTypeOfLinkedObject == HIE_C_ulActor && !CAM_fn_bSuperObjectIsACamera(hSO) &&
            SECT_fn_bIsSectorNewlyInactive(fn_h_SectInfoGetCurrentSector(GAM_M_SectInfo(hSO))))
            GAM_fn_vMoveToInactiveWorld(hSO);
        hSO = hNext;
        hNext = HIE_fn_hForceGetSuperObjectNextBrother(hNext);
    }
}

/* 0x1ac300 */
void GAM_fn_vApplyChangesInDynamicHierarchy(ubiU8 bCheckSector)
{
    GAM_fn_vRemoveActorsFromNewlyInactiveSectors();
    GAM_fn_vAddActorsFromNewlyActiveSectors();
    GAM_fn_vAddAlwaysActiveActors(bCheckSector);
    fn_vDesinitInactivePerso();
}

/* 0x1ac380 : quand un personnage principal change de secteur, désactive l'ancien voisinage, active le nouveau
 * et met la hiérarchie dynamique à jour (rien pendant une transition)
 * EN: when a main character changes sector, deactivates the old neighborhood, activates the new one and updates
 * the dynamic hierarchy (nothing during a transition) */
void GAM_fn_vUpdateDynamicHierarchy_New(void)
{
    tdstNodeMainCharacter_ *hNode = MC_fn_hGetFirstMainCharNode();
    ubiU8 bSectorChanged = 0;
    ubiU8 bFirstTime = 0;    /* un personnage n'avait pas encore de secteur mémorisé
                              * EN: a character did not yet have a memorized sector */
    HIE_tdstSuperObject *hActive;
    ubiU32 i;

    if (fn_bIsTransitionInProgress())
        return;
    for (i = 0; hNode != NULL; hNode = MC_fn_hGetNextMainCharNode(hNode), i++) {
        HIE_tdstSuperObject *hSector = GAM_fn_hMainCharSector(hNode);
        HIE_tdstSuperObject *hOld = GAM_g_a_hMainCharOldSector[i & 0xff];

        if (hSector != hOld)
            bSectorChanged = 1;
        if (hOld == NULL)
            bFirstTime = 1;
    }
    if (bFirstTime && !fn_bIsTransitionInProgress())
        fn_vClearDynamicHierarchy(NULL);
    if (!bFirstTime && !bSectorChanged)
        return;

    for (i = 0, hNode = MC_fn_hGetFirstMainCharNode(); hNode != NULL; hNode = MC_fn_hGetNextMainCharNode(hNode), i++) {
        HIE_tdstSuperObject *hSector = GAM_fn_hMainCharSector(hNode);
        HIE_tdstSuperObject *hOld = GAM_g_a_hMainCharOldSector[i & 0xff];

        if (hSector == hOld)
            continue;
        if (hOld != NULL)
            GAM_fn_vSetWantedActivityAround(hOld, 0);
        GAM_g_a_hMainCharOldSector[i & 0xff] = hSector;
    }
    for (i = 0, hNode = MC_fn_hGetFirstMainCharNode(); hNode != NULL; hNode = MC_fn_hGetNextMainCharNode(hNode), i++) {
        HIE_tdstSuperObject *hChar = MC_fn_hGetCharacterInMainCharacterNode(hNode);

        if (M_hStdGame(hChar)->ucMiscFlags & GAM_C_ucFlagDesactivated)
            continue;
        GAM_fn_vSetWantedActivityAround(GAM_g_a_hMainCharOldSector[i & 0xff], GAM_C_cSectorActive);
    }
    GAM_fn_vApplyChangesInDynamicHierarchy(bFirstTime);
    for (hActive = SECT_fn_hGetActiveSectorListHead(); hActive != NULL;
         hActive = SECT_fn_hResolveSectorNextActivity(hActive))
        ;
}

/* 0x1accb0 : acteur rattaché (directement ou par son père) au monde dynamique et marqué actif
 * EN: actor attached (directly or through its father) to the dynamic world and marked active */
ACP_tdxBool GAM_fn_bIsCharacterActive(HIE_tdstSuperObject *hSO)
{
    HIE_tdstSuperObject *hDynamicWorld = GAM_g_hDynamicWorld;
    tdstEngineObject *p_stObject;

    if (hSO->hFather != hDynamicWorld && hSO->hFather->hFather != hDynamicWorld)
        return 0;
    p_stObject = hSO->ulTypeOfLinkedObject == HIE_C_ulActor ? (tdstEngineObject *)hSO->hLinkedObject : NULL;
    return ((p_stObject->h_StandardGame->ucMiscFlags >> 2) & 1) == 1;
}

/* 0x1acd70 : acteurs actifs dans le secteur du premier personnage principal et dans son voisinage d'activité
 * EN: active actors in the sector of the first main character and in its activity neighborhood */
ubiS32 GAM_fn_lGetNbPersoActive(void)
{
    HIE_tdstSuperObject *hSector = GAM_fn_hMainCharSector(MC_fn_hGetFirstMainCharNode());
    SECT_tdstSector *p_stSector = SECT_M_Sector(hSector);
    ubiS32 lTotal = GAM_fn_lCountActiveChars(p_stSector);
    GAM_tdstAnchor *p_stList = GAM_M_ActivityList(p_stSector);
    ubiS32 lCount = p_stList->lNumber;
    GAM_tdstSectorNode *p_stNode = (GAM_tdstSectorNode *)p_stList->p_vFirst;

    for (; lCount > 0; lCount--) {
        lTotal += GAM_fn_lCountActiveChars(SECT_M_Sector(p_stNode->hSector));
        p_stNode = p_stNode->p_stNext;
    }
    return lTotal;
}

/* 0x1ada90 : « trop loin » si l'acteur est à plus de sa limite (distance de Manhattan) de chaque personnage
 * principal actif ; jamais pour un personnage principal lui-même
 * EN: "too far" if the actor is further than its limit (Manhattan distance) from each active main character;
 * never for a main character itself */
void GAM_fn_vUpdateTooFarFlag(HIE_tdstSuperObject *hSO)
{
    tdstStandardGame *p_stStdGame = M_hStdGame(hSO);
    tdstNodeMainCharacter_ *hNode;

    if (p_stStdGame == NULL)
        return;
    p_stStdGame->ucMiscFlags |= GAM_C_ucFlagTooFar;
    for (hNode = MC_fn_hGetFirstMainCharNode(); hNode != NULL; hNode = MC_fn_hGetNextMainCharNode(hNode)) {
        HIE_tdstSuperObject *hMain = MC_fn_hGetCharacterInMainCharacterNode(hNode);
        MTH3D_tdstVector *p_stMain, *p_stPos;
        MTH_tdxReal xDx, xDy, xDz;

        if (M_hStdGame(hMain)->ucMiscFlags & GAM_C_ucFlagDesactivated)
            continue;
        if (hSO == hMain) {
            p_stStdGame->ucMiscFlags &= (ubiU8)~GAM_C_ucFlagTooFar;
            return;
        }
        p_stMain = (MTH3D_tdstVector *)&((MAT_tdstTransformation *)hMain->hGlobalMatrix)->stTransformMatrix.stCol_3;
        p_stPos = (MTH3D_tdstVector *)&((MAT_tdstTransformation *)hSO->hGlobalMatrix)->stTransformMatrix.stCol_3;
        xDx = p_stPos->xX - p_stMain->xX;
        xDy = p_stPos->xY - p_stMain->xY;
        xDz = p_stPos->xZ - p_stMain->xZ;
        if (__builtin_fabsf(xDz) + (__builtin_fabsf(xDx) + __builtin_fabsf(xDy)) <
            (MTH_tdxReal)p_stStdGame->ucTooFarLimit) {
            p_stStdGame->ucMiscFlags &= (ubiU8)~GAM_C_ucFlagTooFar;
            return;
        }
    }
}

/* 0x187fd0 : synchronise le secteur d'un objet sur celui d'un autre personnage ; sans personnage de
 * synchronisation, place l'objet dans le secteur où il se trouve
 * EN: synchronizes the sector of an object with that of another character; without a synchronization character,
 * places the object in the sector where it is */
void GAM_fn_vSetObjectSectorSynchro(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hSynchro)
{
    tdstEngineObject *p_stObject;
    tdstSectInfo *p_stSectInfo;
    MTH3D_tdstVector *p_stPosition;
    HIE_tdstSuperObject *hSector;
    tdstMSLight *p_stMSLight;

    GAM_M_SectInfo(hSO)->hSectorSynchroCharacter = hSynchro;
    if (hSynchro != NULL)
        return;
    p_stObject = (tdstEngineObject *)hSO->hLinkedObject;
    p_stSectInfo = p_stObject->h_SectInfo;
    /* position : translation de la matrice de l'objet 3D (tdst3dData.stGLIObjectMatrix, +0x18)
     * EN: position: translation of the 3D object's matrix (tdst3dData.stGLIObjectMatrix, +0x18) */
    p_stPosition = (MTH3D_tdstVector *)&p_stObject->h_3dData->stGLIObjectMatrix.stTransformMatrix.stCol_3;
    hSector = SECT_fn_hResearchInWhatSectorIAm(GAM_g_hSectorWorld, p_stPosition);
    if (hSector == NULL)
        hSector = HIE_fn_hGetChildNumber(GAM_g_hSectorWorld, GAM_g_hSectorWorld->lNumberOfElements - 1);
    p_stSectInfo->hCurrentSector = hSector;
    SECT_fn_vSetCharacterPointerInCharacterList((SECT_tdstListOfSOCharacters *)p_stSectInfo->hNodeInSector, hSO);

    p_stMSLight = M_hEngineObject(hSO)->h_MSLight;
    if (p_stMSLight != NULL) {
        GLI_tdstLight *p_stLight = fn_p_stMSLightGetLight(p_stMSLight);

        SECT_fn_vSetHandleOfLightsInDNMLightsList(fn_hMSLightGetLightNodeInSector(p_stMSLight), p_stLight);
    }
    hSector = p_stSectInfo->hCurrentSector;
    GAM_fn_vPutInSectorCharList(hSO, hSector);
    GAM_fn_vUpdateActorLight(hSO, hSector);
    R3_CopyWord(&GAM_M_SectInfo(hSO)->stPreviousPosition.xX, &p_stPosition->xX);
    R3_CopyWord(&GAM_M_SectInfo(hSO)->stPreviousPosition.xY, &p_stPosition->xY);
    R3_CopyWord(&GAM_M_SectInfo(hSO)->stPreviousPosition.xZ, &p_stPosition->xZ);
}

/* 0x1881d0 : cherche si l'acteur a changé de secteur (position anticipée, ou secteur de l'acteur de
 * synchronisation) ; si oui : sons d'entrée du secteur (personnage principal), passage dans le monde inactif
 * si le nouveau secteur l'est, listes de personnages et lumières du secteur. Mémorise la position.
 * EN: checks whether the actor has changed sector (anticipated position, or sector of the synchronization
 * actor); if so: entry sounds of the sector (main character), move into the inactive world if the new sector
 * is inactive, character lists and lights of the sector. Memorizes the position. */
void GAM_fn_vSectInfoTestChangeSectorForCharacter(HIE_tdstSuperObject *hSO)
{
    tdstSectInfo *p_stSectInfo = GAM_M_SectInfo(hSO);
    HIE_tdstSuperObject *hNewSector, *hOldSector, *hPrevious;
    MTH3D_tdstVector stPosition;
    MTH3D_tdstVector *p_stTranslation;

    if (p_stSectInfo->hSectorSynchroCharacter != NULL) {
        hNewSector = GAM_M_SectInfo(p_stSectInfo->hSectorSynchroCharacter)->hCurrentSector;
        p_stTranslation = (MTH3D_tdstVector *)&((MAT_tdstTransformation *)hSO->hGlobalMatrix)->stTransformMatrix.stCol_3;
        hPrevious = p_stSectInfo->hCurrentSector;
        R3_CopyWord(&stPosition.xX, &p_stTranslation->xX);
        R3_CopyWord(&stPosition.xY, &p_stTranslation->xY);
        R3_CopyWord(&stPosition.xZ, &p_stTranslation->xZ);
    } else {
        MTH3D_tdstVector stI, stJ, stK, stNewPos, stOldPos;

        MAT_fn_vGetRotationVectors((MAT_tdstTransformation *)hSO->hGlobalMatrix, &stI, &stJ, &stK);
        /* anticipation : 0,2 × troisième vecteur de base | EN: anticipation: 0.2 × third basis vector */
        stK.xY = GAM_C_xLookAheadFactor * stK.xY;
        stK.xX = stK.xX * GAM_C_xLookAheadFactor;
        stK.xZ = GAM_C_xLookAheadFactor * stK.xZ;
        p_stTranslation = (MTH3D_tdstVector *)&((MAT_tdstTransformation *)hSO->hGlobalMatrix)->stTransformMatrix.stCol_3;
        hNewSector = p_stSectInfo->hCurrentSector;
        R3_CopyWord(&stPosition.xX, &p_stTranslation->xX);
        R3_CopyWord(&stPosition.xY, &p_stTranslation->xY);
        R3_CopyWord(&stPosition.xZ, &p_stTranslation->xZ);
        hPrevious = p_stSectInfo->hCurrentSector;
        stNewPos.xX = stPosition.xX + stK.xX;
        stNewPos.xY = stPosition.xY + stK.xY;
        stNewPos.xZ = stPosition.xZ + stK.xZ;
        stOldPos.xX = p_stSectInfo->stPreviousPosition.xX + stK.xX;
        stOldPos.xY = p_stSectInfo->stPreviousPosition.xY + stK.xY;
        stOldPos.xZ = p_stSectInfo->stPreviousPosition.xZ + stK.xZ;
        SCT_fn_vTestChangeSectorWithHistory(&stOldPos, &stNewPos, &hNewSector);
    }

    hOldSector = p_stSectInfo->hCurrentSector;
    if (hNewSector != hOldSector) {
        if (hSO == GAM_g_hMainCharacter) {
            /* sons d'entrée du nouveau secteur (ceux qui ne dépendent pas d'un secteur de départ, ou qui viennent
             * de l'ancien)
             * EN: entry sounds of the new sector (those that do not depend on a departure sector, or that come from
             * the old
             * one) */
            GAM_tdstAnchor *p_stEvents = GAM_M_SoundEventList(SECT_M_Sector(hNewSector));
            ubiU32 ulCount = (ubiU32)p_stEvents->lNumber;
            GAM_tdstSoundEventNode *p_stEvent = (GAM_tdstSoundEventNode *)p_stEvents->p_vFirst;

            for (; ulCount != 0; ulCount--) {
                if (p_stEvent->hSectorFrom == hOldSector || p_stEvent->hSectorFrom == NULL)
                    SND_fn_s32SendRequestSound(-1, -1, SND_g_lObjectTypeAmbiance, p_stEvent->hSoundEvent, 0, NULL);
                p_stEvent = p_stEvent->p_stNext;
            }
        }
        p_stSectInfo->hCurrentSector = hNewSector;
        if (!fn_ucIsAnAlwaysObject((tdstEngineObject *)hSO->hLinkedObject) &&
            !fn_bGetIfCharacterIsInAlwaysActiveCharacterListAndDynamicallyActived(hSO) &&
            SECT_M_Sector(p_stSectInfo->hCurrentSector)->cCurrentActivity != GAM_C_cSectorActive)
            GAM_fn_vMoveToInactiveWorld(hSO);

        hNewSector = p_stSectInfo->hCurrentSector;
        GAM_fn_vPutInSectorCharList(hSO, hNewSector);
        GAM_fn_vUpdateActorLight(hSO, hNewSector);
        if (MC_fn_ucIsCharacterInMainCharacterList(hSO))
            fn_vInitObjectsWhenPlayerChangeSector(hSO, p_stSectInfo->hCurrentSector, hPrevious);
    }
    R3_CopyWord(&p_stSectInfo->stPreviousPosition.xX, &stPosition.xX);
    R3_CopyWord(&p_stSectInfo->stPreviousPosition.xY, &stPosition.xY);
    R3_CopyWord(&p_stSectInfo->stPreviousPosition.xZ, &stPosition.xZ);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
HIE_tdstSuperObject *GAM_g_a_hMainCharOldSector[10];   /* données+0x278d00 */
HIE_tdstSuperObject *GAM_g_hDynamicWorld;   /* données+0x278d30 */
HIE_tdstSuperObject *GAM_g_hInactiveDynamicWorld;   /* données+0x278d28 */
HIE_tdstSuperObject *GAM_g_hMainCharacter;   /* données+0x20b0e8 */
HIE_tdstSuperObject *GAM_g_hSectorWorld;   /* données+0x278d2c */
tdstAlways GAM_g_stAlways;   /* données+0x278bc4 */
ubiS16 HIE_g_wNbSuperImposedObjects;   /* données+0x270962 */
#endif /* R3_NATIVE */
