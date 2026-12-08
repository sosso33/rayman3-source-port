/*
 * hie_dyn_v7.c — hiérarchie dynamique (fils de GAM_g_hDynamicWorld : acteurs actifs ; GAM_g_hInactiveDynamicWorld :
 * acteurs inactifs) : insertion d'un acteur, vidage, parcours des plates-formes et des acteurs pour le calcul des
 * matrices et le traitement des personnages par secteur.
 * Globales : src/gam/globals.tsv (mondes dynamiques), structure moteur (src/gam/gam_engine_struct.h).
 */
#include "hie.h"
#include "../gam/gam_object.h"
#include "../gam/gam_engine_struct.h"
#include "../cam/cam_types.h"
#include "../sect/sect.h"

/* tdstStandardGame.ucMiscFlags (mêmes valeurs que src/gam/gam_dynhie.c ; noms supposés) */
#define HIE_C_ucMiscFlagDesactivated 0x01
#define HIE_C_ucMiscFlagActive 0x02
#define HIE_C_ucMiscFlagInActiveWorld 0x04
#define HIE_C_ucMiscFlagTooFar 0x80

/* tdstStandardGame.eInitFlagWhenDeadOrTaken : à partir de cette valeur, un acteur désactivé n'est pas réinséré
 * (supposé) */
#define HIE_C_ucInitFlagReinsertMax 2

/* tdstStandardGame.ulCustomBits (noms supposés) */
#define HIE_C_ulCustomBitTreatWhenFrozen 0x00100000u /* traité même moteur figé (supposé) */
#define HIE_C_ulCustomBitsTooFarTest 0x004c0000u     /* l'un de ces bits : drapeau « trop loin » recalculé */

/* Nœud de la liste des secteurs en interaction d'activité (SECT_tdstSector.stListOfSectorsInActivityInteraction) */
typedef struct HIE_tdstActivitySectorNode {
    HIE_tdstSuperObject *hSector;                    /* +0x00 */
    struct HIE_tdstActivitySectorNode *p_stNext;     /* +0x04 */
} HIE_tdstActivitySectorNode;

/* Ancre de cette liste (premier, dernier, nombre) */
typedef struct HIE_tdstActivitySectorAnchor {
    HIE_tdstActivitySectorNode *hFirst;              /* +0x00 */
    HIE_tdstActivitySectorNode *hLast;               /* +0x04 */
    ubiS32 lNumber;                                  /* +0x08 */
} HIE_tdstActivitySectorAnchor;

extern HIE_tdstSuperObject *GAM_g_hDynamicWorld;
extern HIE_tdstSuperObject *GAM_g_hInactiveDynamicWorld;

typedef struct tdstNodeMainCharacter_ tdstNodeMainCharacter_;
tdstNodeMainCharacter_ *MC_fn_hGetFirstMainCharNode(void);
HIE_tdstSuperObject *MC_fn_hGetCharacterInMainCharacterNode(tdstNodeMainCharacter_ *hNode);
ACP_tdxBool CAM_fn_bSuperObjectIsACamera(HIE_tdstSuperObject *hSO);
HIE_tdstSuperObject *CAM_fn_hGetActiveCamera(ubiS32 lViewport);
HIE_tdstSuperObject *CAM_fn_hCineInfoGetSuperObjectTargeted(tdstInternalStructurCineinfo *p_stInternal);
void GAM_fn_vUpdateTooFarFlag(HIE_tdstSuperObject *hSO);
void fn_vTreatCharactersInSector(HIE_tdstSuperObject *hSO);

void fn_vTreatDynamicHierarchy(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hTargeted, MTH3D_tdstVector *p_stPos);

/* ---- Listes de fils (recopies en ligne de HIE_fn_vIsolate et des ajouts en tête / en queue dans l'original) ---- */

/* Détache un super-objet de son père */
static void HIE_fn_vDynIsolate(HIE_tdstSuperObject *hSO)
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
}

/* Ajoute hSO en tête des fils de hFather (hSO déjà détaché) */
static void HIE_fn_vDynAddHead(HIE_tdstSuperObject *hFather, HIE_tdstSuperObject *hSO)
{
    hSO->hNextBrother = NULL;
    hSO->hFather = NULL;
    hSO->hPrevBrother = NULL;
    hSO->hNextBrother = hFather->hFirstElement;
    hSO->hFather = hFather;
    if (hFather->hLastElement == NULL)
        hFather->hLastElement = hSO;
    else
        hFather->hFirstElement->hPrevBrother = hSO;
    hFather->hFirstElement = hSO;
    hFather->lNumberOfElements++;
}

/* Ajoute hSO en queue des fils de hFather (hSO déjà détaché ; remises à zéro dans un autre ordre, comme
 * l'original) */
static void HIE_fn_vDynAddTail(HIE_tdstSuperObject *hFather, HIE_tdstSuperObject *hSO)
{
    hSO->hPrevBrother = NULL;
    hSO->hFather = NULL;
    hSO->hNextBrother = NULL;
    hSO->hPrevBrother = hFather->hLastElement;
    hSO->hFather = hFather;
    if (hFather->hFirstElement == NULL)
        hFather->hFirstElement = hSO;
    else
        hFather->hLastElement->hNextBrother = hSO;
    hFather->hLastElement = hSO;
    hFather->lNumberOfElements++;
}

/* Déplace hSO sous hFather : en tête pour une plate-forme (elles sont traitées d'abord), en queue sinon.
 * hFather est lu par l'appelant avant le détachement, comme dans l'original. */
static void HIE_fn_vDynMoveTo(HIE_tdstSuperObject *hFather, HIE_tdstSuperObject *hSO, ubiU8 ucPlatFormType)
{
    HIE_fn_vDynIsolate(hSO);
    if (ucPlatFormType != 0)
        HIE_fn_vDynAddHead(hFather, hSO);
    else
        HIE_fn_vDynAddTail(hFather, hSO);
}

/* 0x1ac5d0 — fait passer un acteur actif du monde dynamique inactif au monde dynamique (en tête si c'est une
 * plate-forme) ; bActive non nul : un acteur désactivé est aussi repris si son drapeau de réinitialisation à la
 * mort est inférieur à 2 */
void fn_vInsertActorInDynamicHierarchy(HIE_tdstSuperObject *hSO, ubiU8 bActive)
{
    tdstEngineObject *p_stObject = M_hEngineObject(hSO);
    HIE_tdstSuperObject *hDynamicWorld;
    tdstStandardGame *p_stStdGame = p_stObject->h_StandardGame;
    ubiU8 ucMiscFlags = p_stStdGame->ucMiscFlags;

    if (((ucMiscFlags >> 1) & 1) != 1)
        return;
    if (p_stStdGame->ucImportance > GAM_g_stEngineStructure.ucImportanceLimit)
        return;
    if (ucMiscFlags & HIE_C_ucMiscFlagDesactivated) {
        if (bActive == 0 || p_stStdGame->eInitFlagWhenDeadOrTaken >= HIE_C_ucInitFlagReinsertMax)
            return;
    }
    if (hSO->hFather != GAM_g_hInactiveDynamicWorld)
        return;

    hDynamicWorld = GAM_g_hDynamicWorld;
    HIE_fn_vDynMoveTo(hDynamicWorld, hSO, p_stObject->h_StandardGame->ucPlatFormType);
    p_stObject->h_StandardGame->ucMiscFlags |= HIE_C_ucMiscFlagInActiveWorld;
}

/* 0x1ac950 — renvoie dans le monde dynamique inactif tous les acteurs du monde dynamique (sauf les caméras) ; si
 * hSector est donné, son compteur et celui des secteurs de sa liste d'interaction d'activité reçoivent l'octet de
 * poids faible du numéro de trame */
void fn_vClearDynamicHierarchy(HIE_tdstSuperObject *hSector)
{
    HIE_tdstSuperObject **p_hInactiveWorld = &GAM_g_hInactiveDynamicWorld;
    HIE_tdstSuperObject *hChild = GAM_g_hDynamicWorld->hFirstElement;
    HIE_tdstSuperObject *hNext = HIE_fn_hForceGetSuperObjectNextBrother(hChild);

    while (hChild != NULL) {
        if (hChild->ulTypeOfLinkedObject == HIE_C_ulActor && !CAM_fn_bSuperObjectIsACamera(hChild)) {
            HIE_fn_vIsolate(hChild);
            HIE_fn_vDynMoveTo(*p_hInactiveWorld, hChild, M_hStdGame(hChild)->ucPlatFormType);
        }
        hChild = hNext;
        hNext = HIE_fn_hForceGetSuperObjectNextBrother(hNext);
    }

    if (hSector != NULL) {
        ubiU8 ucCounter = (ubiU8)GAM_g_stEngineStructure.ulTrameNumber;
        HIE_tdstActivitySectorAnchor *p_stList;
        HIE_tdstActivitySectorNode *p_stNode;
        ubiS32 lCount;

        SECT_M_Sector(hSector)->cCounter = ucCounter;
        p_stList = (HIE_tdstActivitySectorAnchor *)SECT_M_Sector(hSector)->stListOfSectorsInActivityInteraction;
        lCount = p_stList->lNumber;
        p_stNode = p_stList->hFirst;
        for (; lCount > 0; lCount--) {
            SECT_M_Sector(p_stNode->hSector)->cCounter = ucCounter;
            p_stNode = p_stNode->p_stNext;
        }
    }
}

/* Partie commune : recalcul du drapeau « trop loin » d'un acteur (effacé pour l'acteur visé par la caméra) */
static void HIE_fn_vDynUpdateTooFar(HIE_tdstSuperObject *hSO, tdstStandardGame *p_stStdGame,
                                    HIE_tdstSuperObject *hTargeted)
{
    if (hSO == hTargeted)
        p_stStdGame->ucMiscFlags &= (ubiU8)~HIE_C_ucMiscFlagTooFar;
    else if (p_stStdGame->ulCustomBits & HIE_C_ulCustomBitsTooFarTest)
        GAM_fn_vUpdateTooFarFlag(hSO);
}

/* 0x1ad660 — traite les plates-formes (en tête des fils de hDynamicWorld) : drapeau « trop loin », matrices et
 * personnages de leur secteur ; s'arrête au premier acteur qui n'est pas une plate-forme */
void fn_vTreatDynamicHierarchyOfPlatForms(HIE_tdstSuperObject *hDynamicWorld)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    HIE_tdstSuperObject *hTargeted = NULL;
    HIE_tdstSuperObject *hCamera = CAM_fn_hGetActiveCamera(0);
    HIE_tdstSuperObject *hChild;
    HIE_tdstSuperObject *hNext;

    if (hCamera != NULL)
        hTargeted = CAM_fn_hCineInfoGetSuperObjectTargeted(M_hEngineObject(hCamera)->h_Cineinfo->hCurrent);
    HIE_fn_vPushMatrix(hDynamicWorld);
    hChild = hDynamicWorld->hFirstElement;
    hNext = HIE_fn_hForceGetSuperObjectNextBrother(hChild);
    while (hChild != NULL) {
        tdstStandardGame *p_stStdGame;

        if (hChild->ulTypeOfLinkedObject != HIE_C_ulActor)
            goto next;
        p_stStdGame = M_hStdGame(hChild);
        if (p_stStdGame == NULL)
            goto next;
        if (((p_stStdGame->ucMiscFlags >> 2) & 1) != 1)
            goto next;
        /* sic : égalité stricte avec le bit, alors que fn_vTreatDynamicHierarchy teste le bit seul (sans doute
         * « ulCustomBits & HIE_C_ulCustomBitTreatWhenFrozen » voulu) */
        if (p_stEngine->bEngineFrozen != 0 && p_stStdGame->ulCustomBits != HIE_C_ulCustomBitTreatWhenFrozen)
            goto next;
        if (p_stStdGame->ucPlatFormType == 0)
            break;
        if (p_stEngine->ulTrameNumber == p_stStdGame->ulLastTrame)
            goto next;
        HIE_fn_vDynUpdateTooFar(hChild, p_stStdGame, hTargeted);
        HIE_fn_vPushMatrix(hChild);
        fn_vTreatCharactersInSector(hChild);
        HIE_fn_bPopMatrix();
    next:
        hChild = hNext;
        hNext = HIE_fn_hForceGetSuperObjectNextBrother(hNext);
    }
    HIE_fn_bPopMatrix();
}

/* 0x1ad800 — parcours récursif de la hiérarchie dynamique : pour un acteur, drapeau « trop loin », matrice et
 * personnages de son secteur, puis ses fils (dans l'ordre pour le personnage principal, à rebours pour une
 * plate-forme) ; pour un autre super-objet, ses fils acteurs qui ne sont pas des caméras */
void fn_vTreatDynamicHierarchy(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hTargeted, MTH3D_tdstVector *p_stPos)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    HIE_tdstSuperObject *hChild;
    HIE_tdstSuperObject *hNext;

    if (hSO->ulTypeOfLinkedObject == HIE_C_ulActor) {
        tdstStandardGame *p_stStdGame = M_hStdGame(hSO);

        if (p_stStdGame == NULL)
            return;
        if (p_stStdGame->ucPlatFormType == 0) {
            if (((p_stStdGame->ucMiscFlags >> 2) & 1) != 1)
                return;
            if (p_stEngine->ulTrameNumber == p_stStdGame->ulLastTrame)
                return;
        }
        HIE_fn_vPushMatrix(hSO);
        if (p_stStdGame->ucPlatFormType != 0) {
            hChild = hSO->hLastElement;
            hNext = HIE_fn_hForceGetSuperObjectPrevBrother(hChild);
            while (hChild != NULL) {
                /* sic : la caméra testée est hSO et non le fils (sans doute hChild voulu, comme dans les deux
                 * autres boucles) */
                if (hChild->ulTypeOfLinkedObject == HIE_C_ulActor && !CAM_fn_bSuperObjectIsACamera(hSO))
                    fn_vTreatDynamicHierarchy(hChild, hTargeted, p_stPos);
                hChild = hNext;
                hNext = HIE_fn_hForceGetSuperObjectPrevBrother(hNext);
            }
        } else {
            if (p_stEngine->bEngineFrozen == 0 || (p_stStdGame->ulCustomBits & HIE_C_ulCustomBitTreatWhenFrozen)) {
                HIE_fn_vDynUpdateTooFar(hSO, p_stStdGame, hTargeted);
                fn_vTreatCharactersInSector(hSO);
            }
            HIE_fn_bPopMatrix();
            HIE_fn_vPushMatrix(hSO);
            if (hSO != MC_fn_hGetCharacterInMainCharacterNode(MC_fn_hGetFirstMainCharNode()))
                goto end;
            hChild = hSO->hFirstElement;
            hNext = HIE_fn_hForceGetSuperObjectNextBrother(hChild);
            while (hChild != NULL) {
                if (hChild->ulTypeOfLinkedObject == HIE_C_ulActor && !CAM_fn_bSuperObjectIsACamera(hChild))
                    fn_vTreatDynamicHierarchy(hChild, hTargeted, p_stPos);
                hChild = hNext;
                hNext = HIE_fn_hForceGetSuperObjectNextBrother(hNext);
            }
        }
    } else {
        HIE_fn_vPushMatrix(hSO);
        hChild = hSO->hFirstElement;
        hNext = HIE_fn_hForceGetSuperObjectNextBrother(hChild);
        while (hChild != NULL) {
            if (hChild->ulTypeOfLinkedObject == HIE_C_ulActor && !CAM_fn_bSuperObjectIsACamera(hChild))
                fn_vTreatDynamicHierarchy(hChild, hTargeted, p_stPos);
            hChild = hNext;
            hNext = HIE_fn_hForceGetSuperObjectNextBrother(hNext);
        }
    }
end:
    HIE_fn_bPopMatrix();
}
