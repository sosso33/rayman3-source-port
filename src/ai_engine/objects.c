/*
 * objects.c — objets moteur : initialisations d'ensemble, désactivation, libération, types d'objets (familles,
 * types personnels), tables d'objets, états, canaux, mémoire des niveaux.
 * EN: objects.c — engine objects: overall initializations, deactivation, release, object types (families,
 * personal types), object tables, states, channels, level memory.
 */
#include "ai_engine.h"
#include "../platform/r3_port.h"

#define C_lNbEngineObjectBlocks 11            /* blocs de tdstEngineObject (h_3dData … h_MSSound)
                                               * EN: blocks of tdstEngineObject (h_3dData … h_MSSound) */

/* Valeurs de tdeObjectTreeInit (supposées d'après les appelants)
 * EN: Values of tdeObjectTreeInit (assumed from the callers) */
#define C_eObjectInitMapLoaded 1
#define C_eObjectInitReinit 2
#define C_eObjectInitPlayerDead 4

#define C_ucMiscFlag_01 0x01                  /* (rôle inconnu) | EN: (role unknown) */
#define C_ucMiscFlag_02 0x02                  /* (rôle inconnu) | EN: (role unknown) */

#define C_ulSPOFlagsDesactivated 0x83u        /* drapeaux d'un objet de canal désactivé (supposé)
                                               * EN: flags of a deactivated channel object (assumed) */
#define C_uwEngineModeNoCamera 2              /* CAM_g_uwEngineMode */

/* Fonctions de gestion d'un bloc de l'objet moteur (24 octets par bloc ; seul p_fnFree est appelé ici)
 * EN: Management functions of an engine object block (24 bytes per block; only p_fnFree is called here) */
typedef void (*tdfnEngineObjectBlock)(tdstEngineObject *p_stObject);
typedef void (*tdfnEngineObjectBlockInit)(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
typedef struct tdstEngineObjectBlockFunctions {
    void *a_pvUnknown00[3];                   /* +0x00 (allocation… supposé) | EN: +0x00 (allocation… assumed) */
    tdfnEngineObjectBlock p_fnFree;           /* +0x0c */
    tdfnEngineObjectBlockInit p_fnInit;       /* +0x10 */
    tdfnEngineObjectBlockInit p_fnDesinit;    /* +0x14 */
} tdstEngineObjectBlockFunctions;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(tdstEngineObjectBlockFunctions) == 24, "tdstEngineObjectBlockFunctions");
#endif

/* Types d'objets : trois listes (familles, modèles, types personnels)
 * EN: Object types: three lists (families, models, personal types) */
typedef struct tdstObjectTypeElement {
    struct tdstObjectTypeElement *hNextBrother; /* +0x00 */
    void *hPrevBrother;                       /* +0x04 */
    void *hFather;                            /* +0x08 */
    char *szName;                             /* +0x0c */
    ubiU8 ucElementPriority;                  /* +0x10 */
    ubiU8 ucPermanentId;                      /* +0x11 */
} tdstObjectTypeElement;

typedef struct tdstObjectTypeList {
    tdstObjectTypeElement *hFirstElement;
    void *hLastElement;
    ubiS32 lNumberOfElements;
} tdstObjectTypeList;

typedef struct tdstObjectType {
    tdstObjectTypeList stFamilyType;          /* +0x00 */
    tdstObjectTypeList stModelType;           /* +0x0c */
    tdstObjectTypeList stPersonalType;        /* +0x18 */
} tdstObjectType;

/* Maillon des listes d'états interdits et de transitions d'un état
 * EN: Link of the lists of forbidden states and transitions of a state */
typedef struct tdstStateLink {
    struct tdstStateLink *hNextBrother;       /* +0x00 */
    tdstState *h_TargetState;                 /* +0x04 */
} tdstStateLink;

extern tdstEngineObjectBlockFunctions GAM_g_a_stEngineObjectBlockFunctions[C_lNbEngineObjectBlocks];
extern tdstObjectType GAM_g_stObjectTypes;
extern HIE_tdstSuperObject *GAM_g_hDynamicWorld;
extern HIE_tdstSuperObject *GAM_g_hInactiveDynamicWorld;
extern HIE_tdstSuperObject *GAM_g_hTransitionDynamicWorld;
extern ubiS32 SND_g_lObjectTypeVoice;
extern ubiU16 CAM_g_uwEngineMode;

void HIE_fn_vInitMatrixStack(void);
void *MOR_fn_hGetMorphedObject(ubiS16 wIndex);
void CAM_fn_vReInitCameras(void);
void fn_vInitAllObjectTree(ubiU32 eObjectInit, HIE_tdstSuperObject *hRoot);
void PLA_fn_vDesInitAllChildOfCharacter(HIE_tdstSuperObject *hSO, tdstEngineObject *p_stObject);
void SND_fn_vKillObjectSound2(R3_intptr_t lObject, ubiS32 lType);
void HMU_fn_vFree(void **p_pvPointer, ubiU8 ucChannel);
void PLD_fn_vUnLoadTransition(void);
void PLD_fn_vUnLoadLevel(void);
void HMU_fn_vSetMemoriesInFixMode(void);
ubiU8 HMU_fn_ucGetLevelNormalMemoryBlock(void);
void GLI_TEX_vKillMemoryChannel(ubiU8 ucChannel);
void SAI_fn_vFreeLevelMemory(void);
void *DNM_p_stDynamicsCameraMechanics(void *p_stDynamics, HIE_tdstSuperObject *hSO, void *p_stParsingDatas,
                                      void *p_vParam, MTH_tdxReal xParam);
void *MEC_p_stDynamicsBaseMechanics(void *p_stDynamics, HIE_tdstSuperObject *hSO, void *p_stParsingDatas,
                                    void *p_vParam, MTH_tdxReal xParam);
ubiU8 fn_bObjectTypeAnimationVelocity(R3_intptr_t lParam1, R3_intptr_t lParam2, MTH3D_tdstVector *p_stVelocity);

/* ---- Initialisations d'ensemble ---- | EN: ---- Overall initializations ---- */

/* 0x1b36d0 */
void fn_vInitAllObjectsWhenPlayerDead(void)
{
    HIE_fn_vInitMatrixStack();
    fn_vInitAllObjectTree(C_eObjectInitPlayerDead, GAM_g_hDynamicWorld);
    fn_vInitAllObjectTree(C_eObjectInitPlayerDead, GAM_g_hInactiveDynamicWorld);
    fn_vInitAlwaysModel(C_eObjectInitPlayerDead);
}

/* 0x1b3a00 */
void fn_vForceReinitAllObjects(void)
{
    HIE_fn_vInitMatrixStack();
    fn_vInitAllObjectTree(C_eObjectInitReinit, GAM_g_hDynamicWorld);
    fn_vInitAllObjectTree(C_eObjectInitReinit, GAM_g_hInactiveDynamicWorld);
    fn_vInitAlwaysModel(C_eObjectInitReinit);
    CAM_fn_vReInitCameras();
}

/* 0x1b3d50 — après le chargement d'une carte : l'arbre initialisé dépend de la mémoire de transition
 * EN: after loading a map: the initialized tree depends on the transition memory */
void fn_vInitAllObjectsWhenMapJustLoaded(void)
{
    HIE_fn_vInitMatrixStack();
    if (fn_bLevelHadTransitionMemory())
        fn_vInitAllObjectTree(C_eObjectInitMapLoaded, GAM_g_hTransitionDynamicWorld);
    else
        fn_vInitAllObjectTree(C_eObjectInitMapLoaded, GAM_g_hDynamicWorld);
    fn_vInitAlwaysModel(C_eObjectInitMapLoaded);
}

/* ---- Objets moteur ---- | EN: ---- Engine objects ---- */

/* 0x1b3f90 — désactive un personnage : fils désinitialisés, voix coupée ; drapeaux 0x01, 0x02, 0x04 retirés si
 * seul 0x02 des deux premiers était posé
 * EN: deactivates a character: children deinitialized, voice cut; flags 0x01, 0x02, 0x04 removed if
 * only 0x02 of the first two was set */
void fn_vDesactiveAnObject(tdstEngineObject *p_stObject)
{
    ubiU8 ucFlags;

    PLA_fn_vDesInitAllChildOfCharacter(fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame), p_stObject);
    SND_fn_vKillObjectSound2((R3_intptr_t)fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame),
                             SND_g_lObjectTypeVoice);
    ucFlags = p_stObject->h_StandardGame->ucMiscFlags;
    if ((ucFlags & C_ucMiscFlag_01) || !(ucFlags & C_ucMiscFlag_02))
        return;
    p_stObject->h_StandardGame->ucMiscFlags = ucFlags & (ubiU8)~C_ucMiscFlag_02;
    p_stObject->h_StandardGame->ucMiscFlags &= (ubiU8)~C_ucMiscFlag_01;
    p_stObject->h_StandardGame->ucMiscFlags &= (ubiU8)~C_ucMiscFlag_ZdeInClashTest;
}

/* 0x1b4630 — libère les blocs présents de l'objet moteur (du dernier au premier) ; rend l'objet
 * EN: frees the blocks present in the engine object (from last to first); returns the object */
tdstEngineObject *fn_p_stFreeEngineObject(tdstEngineObject *p_stObject)
{
    void **a_hBlocks = (void **)p_stObject;
    ubiS32 lI;

    for (lI = C_lNbEngineObjectBlocks - 1; lI >= 0; lI--)
        if (a_hBlocks[lI] != NULL)
            GAM_g_a_stEngineObjectBlockFunctions[lI].p_fnFree(p_stObject);
    return p_stObject;
}

#define C_uwErmErrorNoMandatoryBlock 12        /* objet moteur sans données 3D ou sans jeu standard (supposé)
                                                * EN: engine object without 3D data or without standard game
                                                * (assumed) */
#define C_uwErmErrorNoFamily 71                 /* (supposé) */
#define C_uwErmErrorKillNoFamily 56             /* (supposé) */
#define C_lFamilyTypeNone (-1)
#define C_ucMiscFlag_08 0x08                    /* posé à la première initialisation (rôle inconnu)
                                                 * EN: set on the first initialization (role unknown) */
#define C_ucInitFlagDeadOrTakenKeep 5           /* eInitFlagWhenDeadOrTaken (supposé)
                                                 * EN: eInitFlagWhenDeadOrTaken (assumed) */
#define C_ucInitFlagDeadOrTakenReinit 1         /* eInitFlagWhenDeadOrTaken : réinitialisé à la mort (supposé)
                                                 * EN: eInitFlagWhenDeadOrTaken: reinitialized on death (assumed) */

void fn_vKillAlwaysByPersonalType(ubiS32 lPersonalType);

/* Contrôles communs de l'initialisation et de la désinitialisation d'un objet moteur
 * EN: Common checks of the initialization and deinitialization of an engine object */
static void fn_vCheckEngineObjectForInit(tdstEngineObject *p_stObject)
{
    if (p_stObject->h_3dData == NULL || p_stObject->h_StandardGame == NULL)
        fn_vEngineObjectError(C_uwErmErrorNoMandatoryBlock);
    if (p_stObject->h_StandardGame->otObjectFamilyType == C_lFamilyTypeNone) {
        Erm_fn_v_UpdateLastError(C_uwErmCallerEngineObject, GAM_g_ucModuleId, 0, C_uwErmErrorNoFamily, -1, 0, 0,
                                 NULL);
        Erm_fn_ClearLastError(0);
    }
}

/* 0x1b44d0 — initialise tous les blocs présents de l'objet moteur
 * EN: initializes all the blocks present in the engine object */
void fn_vInitOneObject(tdstEngineObject *p_stObject, ubiU32 eObjectInit)
{
    void **a_hBlocks = (void **)p_stObject;
    ubiU32 ulI;

    fn_vCheckEngineObjectForInit(p_stObject);
    for (ulI = 0; ulI < C_lNbEngineObjectBlocks; ulI++)
        if (a_hBlocks[ulI] != NULL)
            GAM_g_a_stEngineObjectBlockFunctions[ulI].p_fnInit(p_stObject, eObjectInit);
    if ((ubiS32)eObjectInit == C_eObjectInitMapLoaded)
        p_stObject->h_StandardGame->ucMiscFlags |= C_ucMiscFlag_08;
}

/* 0x1b4380 — désinitialise tous les blocs présents de l'objet moteur
 * EN: deinitializes all the blocks present in the engine object */
void fn_vDesinitOneObject(tdstEngineObject *p_stObject, ubiU32 eObjectInit)
{
    void **a_hBlocks = (void **)p_stObject;
    ubiU32 ulI;

    fn_vCheckEngineObjectForInit(p_stObject);
    for (ulI = 0; ulI < C_lNbEngineObjectBlocks; ulI++)
        if (a_hBlocks[ulI] != NULL)
            GAM_g_a_stEngineObjectBlockFunctions[ulI].p_fnDesinit(p_stObject, eObjectInit);
}

/* 0x1b3e30 — tue un personnage : un objet « always » est détruit ; sinon il est marqué mort (et réinitialisé
 * s'il doit l'être)
 * EN: kills a character: an "always" object is destroyed; otherwise it is marked dead (and reinitialized
 * if it must be) */
void fn_vKillEngineObjectOrAlwaysByPointer(tdstEngineObject *p_stObject)
{
    tdstStandardGame *p_stStdGame = p_stObject->h_StandardGame;

    if (p_stStdGame->otObjectFamilyType == C_lFamilyTypeNone) {
        Erm_fn_v_UpdateLastError(C_uwErmCallerEngineObject, GAM_g_ucModuleId, 0, C_uwErmErrorKillNoFamily, -1,
                                 255, 255, NULL);
        return;
    }
    if (p_stStdGame->otObjectPersonalType >= C_lAlwaysPersonalTypeBase) {
        fn_vKillAlwaysByPersonalType(p_stStdGame->otObjectPersonalType);
        return;
    }
    PLA_fn_vDesInitAllChildOfCharacter(fn_h_StandardGameGetSuperObject(p_stStdGame), p_stObject);
    p_stStdGame = p_stObject->h_StandardGame;
    if (!(p_stStdGame->ucMiscFlags & C_ucMiscFlag_01)) {
        p_stStdGame->ucMiscFlags |= C_ucMiscFlag_01;
        p_stStdGame = p_stObject->h_StandardGame;
        if (p_stStdGame->eInitFlagWhenDeadOrTaken == C_ucInitFlagDeadOrTakenKeep)
            p_stStdGame->ucMiscFlags &= (ubiU8)~C_ucMiscFlag_02;
        else
            p_stStdGame->ucMiscFlags |= C_ucMiscFlag_02;
        p_stStdGame = p_stObject->h_StandardGame;
        if (p_stStdGame->eInitFlagWhenDeadOrTaken == C_ucInitFlagDeadOrTakenReinit)
            fn_vInitOneObject(p_stObject, C_eObjectInitPlayerDead);
        else
            p_stStdGame->ucMiscFlags &= (ubiU8)~C_ucMiscFlag_ZdeInClashTest;
    }
    SND_fn_vKillObjectSound2((R3_intptr_t)fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame),
                             SND_g_lObjectTypeVoice);
}

#define C_uwErmErrorFreeNotActor 57             /* (supposé) */

ubiS32 fn_otFindFamilyTypeOfFamilyTypeName(char *p_szName);

/* 0x1b4700 — libère les blocs de l'objet moteur d'un acteur (erreur pour un autre super-objet) ; rend le
 * super-objet
 * EN: frees the engine object blocks of an actor (error for another superobject); returns the
 * superobject */
HIE_tdstSuperObject *fn_p_stFreeEngineSuperObject(HIE_tdstSuperObject *hSO)
{
    tdstEngineObject *p_stObject = M_hEngineObject(hSO);
    void **a_hBlocks = (void **)p_stObject;
    ubiS32 lI;

    if (hSO->ulTypeOfLinkedObject != HIE_C_ulActor) {
        Erm_fn_v_UpdateLastError(C_uwErmCallerEngineObject, GAM_g_ucModuleId, 0, C_uwErmErrorFreeNotActor, -1, 255,
                                 255, NULL);
        return hSO;
    }
    for (lI = C_lNbEngineObjectBlocks - 1; lI >= 0; lI--)
        if (a_hBlocks[lI] != NULL)
            GAM_g_a_stEngineObjectBlockFunctions[lI].p_fnFree(p_stObject);
    return hSO;
}

/* 0x1b4a90 — retire des listes de leur secteur les acteurs du monde dynamique de la famille « World »
 * EN: removes from the lists of their sector the actors of the dynamic world of the "World" family */
void fn_vRemoveWorldSectInfo(void)
{
    HIE_tdstSuperObject *hChild = GAM_g_hDynamicWorld->hFirstElement;
    HIE_tdstSuperObject *hNext = HIE_fn_hForceGetSuperObjectNextBrother(hChild);

    while (hChild != NULL) {
        if (hChild->ulTypeOfLinkedObject == HIE_C_ulActor) {
            tdstEngineObject *p_stObject = M_hEngineObject(hChild);
            ubiS32 lWorldFamily = fn_otFindFamilyTypeOfFamilyTypeName("World");

            if (p_stObject->h_StandardGame->otObjectFamilyType == lWorldFamily)
                fn_vRemoveObjectInSectorList(hChild);
        }
        hChild = hNext;
        hNext = HIE_fn_hForceGetSuperObjectNextBrother(hNext);
    }
}

/* 0x1a6310 — rebranche le micro d'un personnage | EN: reconnects a character's microphone */
void fn_vPlugMicroOnSO(HIE_tdstSuperObject *hSO)
{
    if (hSO->ulTypeOfLinkedObject != HIE_C_ulActor || M_hEngineObject(hSO)->h_Micro == NULL)
        return;
    fn_vMicroInit(M_hEngineObject(hSO), C_eObjectInitMapLoaded);
}

/* 0x1aeb20 — mécaniques appelées par la dynamique : caméra, puis mécanique de base
 * EN: mechanics called by the dynamics: camera, then base mechanics */
void InitArrayOfDynamicFunction(tdfnDynamicFunction *a_pfnFunctions, void *p_stDynamics)
{
    a_pfnFunctions[0] = DNM_p_stDynamicsCameraMechanics;
    a_pfnFunctions[1] = MEC_p_stDynamicsBaseMechanics;
}

/* ---- Familles ---- | EN: ---- Families ---- */

/* Maillon d'une liste LST2 (suivant, précédent, ancre : premier, dernier, nombre)
 * EN: Link of an LST2 list (next, previous, anchor: first, last, count) */
typedef struct tdstLst2Node {
    struct tdstLst2Node *hNextBrother;        /* +0x00 */
    struct tdstLst2Node *hPrevBrother;        /* +0x04 */
    struct tdstLst2Anchor *hFather;           /* +0x08 */
} tdstLst2Node;

typedef struct tdstLst2Anchor {
    tdstLst2Node *hFirstElement;
    tdstLst2Node *hLastElement;
    ubiS32 lNumberOfElements;
} tdstLst2Anchor;

/* Retire le maillon de sa liste et remet ses liens à zéro
 * EN: Removes the link from its list and resets its links to zero */
static void fn_vLst2Isolate(tdstLst2Node *hNode)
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
    hNode->hNextBrother = NULL;
    hNode->hPrevBrother = NULL;
    hNode->hFather = NULL;
}

/* 0x1abc80 — vide la liste des familles (maillons isolés un à un, sans libération)
 * EN: empties the family list (links isolated one by one, without release) */
void fn_vLastDesinitFamilyStructure(void)
{
    tdstLst2Node *hNode = (tdstLst2Node *)GAM_g_stEngineStructure.hFirstFamily;
    tdstLst2Node *hNext = hNode != NULL ? hNode->hNextBrother : NULL;

    while (hNode != NULL) {
        fn_vLst2Isolate(hNode);
        hNode = hNext;
        hNext = hNext != NULL ? hNext->hNextBrother : NULL;
    }
}

/* ---- Types d'objets ---- | EN: ---- Object types ---- */

/* 0x1b5b70 */
void fn_vFirstInitObjectTypeStructure(void)
{
    GAM_g_stObjectTypes.stFamilyType.hFirstElement = NULL;
    GAM_g_stObjectTypes.stFamilyType.hLastElement = NULL;
    GAM_g_stObjectTypes.stFamilyType.lNumberOfElements = 0;
    GAM_g_stObjectTypes.stModelType.hFirstElement = NULL;
    GAM_g_stObjectTypes.stModelType.hLastElement = NULL;
    GAM_g_stObjectTypes.stModelType.lNumberOfElements = 0;
    GAM_g_stObjectTypes.stPersonalType.hFirstElement = NULL;
    GAM_g_stObjectTypes.stPersonalType.hLastElement = NULL;
    GAM_g_stObjectTypes.stPersonalType.lNumberOfElements = 0;
}

/* Élément d'indice lIndex d'une liste de types (sans contrôle)
 * EN: Element of index lIndex of a type list (without check) */
static tdstObjectTypeElement *fn_hGetObjectTypeElement(tdstObjectTypeElement *hElement, ubiS32 lIndex)
{
    ubiU32 ulI;

    for (ulI = 0; ulI < (ubiU32)lIndex; ulI++)
        hElement = hElement->hNextBrother;
    return hElement;
}

/* 0x1b58b0 */
char *fn_szFindPersonalTypeNameOfPersonalType(ubiS32 lPersonalType)
{
    tdstObjectTypeElement *hElement =
        fn_hGetObjectTypeElement(GAM_g_stObjectTypes.stPersonalType.hFirstElement, lPersonalType);

    if (hElement == NULL)
        return NULL;
    return hElement->szName;
}

/* 0x1b5960 */
ubiU8 fn_ucFindPersonalIdOfPersonalType(ubiS32 lPersonalType)
{
    return fn_hGetObjectTypeElement(GAM_g_stObjectTypes.stPersonalType.hFirstElement, lPersonalType)
        ->ucPermanentId;
}

/* 0x1b5ad0 */
ubiU8 fn_ucFindFamilyIdOfFamilyType(ubiS32 lFamilyType)
{
    return fn_hGetObjectTypeElement(GAM_g_stObjectTypes.stFamilyType.hFirstElement, lFamilyType)->ucPermanentId;
}

/* 0x1b5620 — copie un élément d'une table d'objets dans une autre
 * EN: copies an element of one object table into another */
void fn_vCopyObjectFromObjectTabletoAnother(tdstObjectsTablesList *p_stDst, tdstObjectsTablesList *p_stSrc,
                                            ubiU16 uwDstIndex, ubiU16 uwSrcIndex)
{
    tdstObjectsTableElement *p_stD;
    tdstObjectsTableElement *p_stS;

    if (p_stDst == NULL || p_stSrc == NULL)
        return;
    p_stS = &((tdstObjectsTableElement *)p_stSrc->d_stObjectsTable)[uwSrcIndex];
    p_stD = &((tdstObjectsTableElement *)p_stDst->d_stObjectsTable)[uwDstIndex];
    p_stD->p_stCustomZoom = p_stS->p_stCustomZoom;
    p_stD->h_Target = p_stS->h_Target;
    p_stD->ulChannelNumber = p_stS->ulChannelNumber;
    p_stD->wTypeOfTarget = p_stS->wTypeOfTarget;
    p_stD->ucPhoneme = p_stS->ucPhoneme;
    p_stD->ucIntensity = p_stS->ucIntensity;
    p_stD->ucExpression = p_stS->ucExpression;
}

/* ---- États ---- | EN: ---- States ---- */

/* 0x1b7ca0 — libère un état temporaire | EN: frees a temporary state */
void fn_h_TmpStateFree(tdstState *h_State)
{
    HMU_fn_vFree((void **)&h_State, 1);
}

/* 0x1b7db0 — l'état cible est-il interdit depuis l'état ? | EN: is the target state forbidden from the state? */
ubiU8 fn_hIfExistProhibitedState(tdstState *h_State, tdstState *h_Target)
{
    tdstStateLink *hLink = (tdstStateLink *)h_State->hFirstProhibited;
    ubiS32 lNb = h_State->lNbProhibited;
    ubiS32 lI;

    for (lI = 0; hLink != NULL && lI < lNb; lI++, hLink = hLink->hNextBrother)
        if (hLink->h_TargetState == h_Target)
            return 1;
    return 0;
}

/* 0x1b7e50 — transition de l'état vers l'état cible (nulle s'il n'y en a pas)
 * EN: transition from the state to the target state (null if there is none) */
tdstTransition *fn_hIfExistTransitionalWithTargetState(tdstState *h_State, tdstState *h_Target)
{
    tdstStateLink *hLink;

    for (hLink = (tdstStateLink *)h_State->hFirstTransition; hLink != NULL; hLink = hLink->hNextBrother)
        if (hLink->h_TargetState == h_Target)
            return (tdstTransition *)hLink;
    return NULL;
}

/* ---- Canaux ---- | EN: ---- Channels ---- */

/* 0x1a8e00 — drapeaux de l'objet d'un canal selon l'activation (hors mode moteur sans caméra)
 * EN: flags of a channel's object according to activation (outside engine mode without camera) */
void fn_vUpdateSPOFlagsOfChannelForActivation(HIE_tdstSuperObject *hSO, ubiU8 bActive)
{
    if (CAM_g_uwEngineMode == C_uwEngineModeNoCamera || hSO == NULL)
        return;
    if (bActive)
        hSO->ulFlags &= ~C_ulSPOFlagsDesactivated;
    else
        hSO->ulFlags |= C_ulSPOFlagsDesactivated;
}

#define C_uwAllChannels 0xFFFFu

/* 0x1a9010 — pilotage par l'IA d'un canal (ou de tous : 0xFFFF) | EN: AI control of a channel (or of all: 0xFFFF) */
void fn_vTakeControlOfChannel(tdstEngineObject *p_stObject, ubiU16 uwChannel, ubiU8 bControlled)
{
    tdst3dData *p_st3dData = p_stObject->h_3dData;
    tdstAChannel *a_stChannels = p_st3dData->hArrayOfChannels;
    ubiU32 ulNb;
    ubiU32 ulI;

    if (a_stChannels == NULL)
        return;
    ulNb = p_st3dData->ulNumberOfChannels;
    if (uwChannel != C_uwAllChannels) {
        a_stChannels[uwChannel].bControlled = bControlled;
        return;
    }
    for (ulI = 0; ulI < ulNb; ulI++)
        a_stChannels[ulI].bControlled = bControlled;
}

/* Active ou désactive un canal et met à jour les drapeaux de son objet (courant, sinon initial)
 * EN: Activates or deactivates a channel and updates the flags of its object (current, otherwise initial) */
static void fn_vActivateOneChannel(tdstAChannel *p_stChannel, ubiU8 bActive)
{
    p_stChannel->bActive = bActive;
    fn_vUpdateSPOFlagsOfChannelForActivation(
        p_stChannel->hZoomSuperObject != NULL ? p_stChannel->hZoomSuperObject : p_stChannel->hSuperObject, bActive);
}

/* 0x1a8cc0 — active ou désactive un canal du personnage (ou tous : 0xFFFF)
 * EN: activates or deactivates a channel of the character (or all: 0xFFFF) */
void fn_vActivateChannel(HIE_tdstSuperObject *hSO, ubiU16 uwChannel, ubiU8 bActive)
{
    tdst3dData *p_st3dData = M_hEngineObject(hSO)->h_3dData;
    tdstAChannel *a_stChannels = p_st3dData->hArrayOfChannels;
    ubiU32 ulNb;
    ubiU32 ulI;

    if (a_stChannels == NULL)
        return;
    ulNb = p_st3dData->ulNumberOfChannels;
    if (uwChannel != C_uwAllChannels) {
        fn_vActivateOneChannel(&a_stChannels[uwChannel], bActive);
        return;
    }
    for (ulI = 0; ulI < ulNb; ulI++)
        fn_vActivateOneChannel(&a_stChannels[ulI], bActive);
}

/* 0x1a9110 — libère la liste (le pointeur de l'appelant n'est pas remis à zéro, comme dans l'original)
 * EN: frees the list (the caller's pointer is not reset to zero, as in the original) */
void fn_vFreeCSOList(tdstAChannel **p_hList)
{
    void *p_vList = *p_hList;

    if (p_vList == NULL)
        return;
    HMU_fn_vFree(&p_vList, 1);
}

/* 0x1a9190 — crée la liste de ulNb canaux, initialisés (chaque champ est écrit en relisant *p_hList, comme
 * l'original)
 * EN: creates the list of ulNb channels, initialized (each field is written by rereading *p_hList, like
 * the original) */
void fn_vInitCSOList(tdstAChannel **p_hList, ubiU32 ulNb)
{
    ubiU32 ulI;

    *p_hList = (tdstAChannel *)HMU_fn_p_vMalloc(ulNb * sizeof(tdstAChannel), 1);
    for (ulI = 0; ulI < ulNb; ulI++) {
        (*p_hList)[ulI].hSuperObject = NULL;
        (*p_hList)[ulI].hZoomSuperObject = NULL;
        (*p_hList)[ulI].hNextActiveChannel = NULL;
        (*p_hList)[ulI].hFatherChannel = NULL;
        (*p_hList)[ulI].bActive = 1;
        (*p_hList)[ulI].bControlled = 0;
        (*p_hList)[ulI].bLipControlled = 0;
    }
}

/* 0x1a85a0 — indice associé au canal uwChannel dans la liste de morphing triée (-1 s'il n'y est pas)
 * EN: index associated with channel uwChannel in the sorted morphing list (-1 if not in it) */
ubiS32 fn_hMorphListIndex(tdstMorphList *hList, ubiU16 uwChannel)
{
    tdstMorphElement *hElement;

    if (hList == NULL)
        return -1;
    for (hElement = hList->hFirstElement; hElement != NULL; hElement = hElement->hNextBrother) {
        if (hElement->uwChannel == uwChannel)
            return hElement->wIndex;
        if (hElement->uwChannel > uwChannel)
            return -1;
    }
    return -1;
}

/* 0x1a84b0 — objet morphé associé au canal (nul s'il n'y en a pas)
 * EN: morphed object associated with the channel (null if there is none) */
void *fn_hGetMorphedObjectInChannel(tdstMorphList *hList, ubiU16 uwChannel)
{
    ubiS32 lIndex = fn_hMorphListIndex(hList, uwChannel);

    if ((ubiS16)lIndex == -1)
        return NULL;
    return MOR_fn_hGetMorphedObject((ubiS16)lIndex);
}

/* 0x1a8c00 — crée la liste de morphing si elle n'existe pas | EN: creates the morphing list if it does not exist */
void fn_vInitMorphList(tdstMorphList **p_hList)
{
    if (*p_hList != NULL)
        return;
    *p_hList = (tdstMorphList *)HMU_fn_p_vMalloc(sizeof(tdstMorphList), 1);
    (*p_hList)->hFirstElement = NULL;
    (*p_hList)->hLastElement = NULL;
    (*p_hList)->lNumberOfElements = 0;
}

/* ---- Vitesse d'animation des types d'objets ---- | EN: ---- Animation speed of the object types ---- */

/* 0x1b0850 */
ubiU8 fn_bObjectTypeAnimationLinkBis(R3_intptr_t lParam1, ubiS32 lUnused, ubiS32 lParam2)
{
    return fn_bObjectTypeAnimationLink(lParam1, lParam2);
}

/* 0x1b0f00 — composante X de la vitesse d'animation, en 16.16 | EN: X component of the animation speed, in 16.16 */
ubiS32 fn_s32ObjectTypeAnimationVX(R3_intptr_t lParam)
{
    MTH3D_tdstVector stVelocity;

    stVelocity.xX = 0.0f;
    fn_bObjectTypeAnimationVelocity(lParam, -1, &stVelocity);
    return R3_FloatToS32(65536.0f * stVelocity.xX);
}

/* 0x1b0e70 */
ubiS32 fn_s32ObjectTypeAnimationVY(R3_intptr_t lParam)
{
    MTH3D_tdstVector stVelocity;

    stVelocity.xY = 0.0f;
    fn_bObjectTypeAnimationVelocity(lParam, -1, &stVelocity);
    return R3_FloatToS32(65536.0f * stVelocity.xY);
}

/* 0x1b0de0 */
ubiS32 fn_s32ObjectTypeAnimationVZ(R3_intptr_t lParam)
{
    MTH3D_tdstVector stVelocity;

    stVelocity.xZ = 0.0f;
    fn_bObjectTypeAnimationVelocity(lParam, -1, &stVelocity);
    return R3_FloatToS32(65536.0f * stVelocity.xZ);
}

/* ---- Mémoire ---- | EN: ---- Memory ---- */

/* 0x1bdd60 */
void fn_vFreeTransitionAllocatedMemory(void)
{
    PLD_fn_vUnLoadTransition();
    fn_vSetLevelHasTransitionMemory(0);
    HMU_fn_vSetMemoriesInFixMode();
}

/* 0x1bddd0 */
void fn_vFreeLevelAllowedMemory(void)
{
    GLI_TEX_vKillMemoryChannel(HMU_fn_ucGetLevelNormalMemoryBlock());
    SAI_fn_vFreeLevelMemory();
    PLD_fn_vUnLoadLevel();
    HMU_fn_vSetMemoriesInFixMode();
}

/* 0x1a8ab0 — libère la liste de morphing et ses éléments | EN: frees the morphing list and its elements */
void fn_vFreeMorphList(tdstMorphList **p_hList)
{
    if (*p_hList == NULL)
        return;
    while ((*p_hList)->lNumberOfElements > 0) {
        void *p_vElement = (*p_hList)->hFirstElement;

        fn_vLst2Isolate((tdstLst2Node *)p_vElement);
        HMU_fn_vFree(&p_vElement, 1);
    }
    HMU_fn_vFree((void **)p_hList, 1);
    *p_hList = NULL;
}

/* 0x1b7d00 — nouvel état vide (vitesse d'animation 1), NULL si l'allocation échoue
 * EN: new empty state (animation speed 1), NULL if the allocation fails */
tdstState *fn_h_TmpStateAlloc(void)
{
    tdstState *hState;

    hState = (tdstState *)HMU_fn_p_vMalloc(sizeof(tdstState), 1);
    if (hState == NULL)
        return NULL;
    memset(hState, 0, sizeof(tdstState));
    hState->hFirstTransition = NULL;
    hState->hLastTransition = NULL;
    hState->lNbTransitions = 0;
    hState->hFirstProhibited = NULL;
    hState->hLastProhibited = NULL;
    hState->lNbProhibited = 0;
    hState->ucTransitionStatusFlag = 0;
    hState->scSpeedAnim = 1;
    return hState;
}

/* 0x1b5a00 — rang du type de famille de nom szName (le dernier s'il y en a plusieurs), -1 s'il est inconnu
 * EN: rank of the family type named szName (the last one if there are several), -1 if unknown */
ubiS32 fn_otFindFamilyTypeOfFamilyTypeName(char *szName)
{
    tdstObjectTypeElement *hElement;
    ubiS32 lIndex = 0;
    ubiS32 lFound = -1;

    for (hElement = GAM_g_stObjectTypes.stFamilyType.hFirstElement; hElement != NULL;
         hElement = hElement->hNextBrother, lIndex++)
        if (stricmp(szName, hElement->szName) == 0)
            lFound = lIndex;
    return lFound;
}

/* 0x1b54d0 — remet la table d'objets à son état initial (copie à la façon de CodeWarrior)
 * EN: resets the object table to its initial state (CodeWarrior-style copy) */
void fn_vReInitObjectTable(tdstObjectsTablesList *hObjectsTable)
{
    ubiS32 lSize = (ubiS32)hObjectsTable->wNumberOfElement * (ubiS32)sizeof(tdstObjectsTableElement);
    void *p_vDst = hObjectsTable->d_stObjectsTable;
    void *p_vSrc = hObjectsTable->d_stInitObjectsTable;

    switch (lSize) {
    case 1: *(ubiU8 *)p_vDst = *(ubiU8 *)p_vSrc; break;
    case 2: *(ubiU16 *)p_vDst = *(ubiU16 *)p_vSrc; break;
    case 4: *(ubiU32 *)p_vDst = *(ubiU32 *)p_vSrc; break;
    case 8:
        ((ubiU32 *)p_vDst)[0] = ((ubiU32 *)p_vSrc)[0];
        ((ubiU32 *)p_vDst)[1] = ((ubiU32 *)p_vSrc)[1];
        break;
    default: R3_MemMove(p_vDst, p_vSrc, (R3_size_t)lSize); break;
    }
}

/* Ancre d'une liste de familles (premier, dernier, nombre) | EN: Anchor of a family list (first, last, count) */
typedef struct tdstFamilyAnchor {
    tdstFamilyList *hFirst;                   /* +0x00 */
    tdstFamilyList *hLast;                    /* +0x04 */
    ubiS32 lNumber;                           /* +0x08 */
} tdstFamilyAnchor;

/* 0x1abb60 — retire de la liste des familles celles de priorité ucPriority
 * EN: removes from the family list those of priority ucPriority */
void fn_vDesinitFamilyStructureForPriority(ubiU8 ucPriority)
{
    tdstFamilyList *hFamily = GAM_g_stEngineStructure.hFirstFamily;
    tdstFamilyList *hNext = (hFamily != NULL) ? hFamily->hNextBrother : NULL;
    tdstFamilyAnchor *p_stAnchor;

    while (hFamily != NULL) {
        if (hFamily->ucPriority == ucPriority) {
            if (hFamily->hNextBrother != NULL)
                hFamily->hNextBrother->hPrevBrother = hFamily->hPrevBrother;
            if (hFamily->hPrevBrother != NULL)
                ((tdstFamilyList *)hFamily->hPrevBrother)->hNextBrother = hFamily->hNextBrother;
            p_stAnchor = (tdstFamilyAnchor *)hFamily->hFather;
            if (p_stAnchor != NULL) {
                p_stAnchor->lNumber--;
                if (((tdstFamilyAnchor *)hFamily->hFather)->hFirst == hFamily)
                    ((tdstFamilyAnchor *)hFamily->hFather)->hFirst = hFamily->hNextBrother;
                if (((tdstFamilyAnchor *)hFamily->hFather)->hLast == hFamily)
                    ((tdstFamilyAnchor *)hFamily->hFather)->hLast = hFamily->hPrevBrother;
            }
            hFamily->hNextBrother = NULL;
            hFamily->hPrevBrother = NULL;
            hFamily->hFather = NULL;
        }
        hFamily = hNext;
        hNext = (hFamily != NULL) ? hFamily->hNextBrother : NULL;
    }
}

/* ---- Vague 7 : résurrection, activation forcée, destruction partielle de la hiérarchie ----
 * EN: ---- Wave 7: resurrection, forced activation, partial destruction of the hierarchy ---- */

#define C_uwSaiTableMatrix 50                   /* valeur sauvegardée (SAI) de la matrice d'un objet (supposé)
                                                 * EN: saved value (SAI) of an object's matrix (assumed) */
#define C_ucEngineModeResurrection 8            /* mode du moteur après la mort du joueur (supposé)
                                                 * EN: engine mode after the player's death (assumed) */
#define C_eObjectInitDesinitPartial 1           /* tdeObjectTreeInit passé à fn_vDesinitOneObject (supposé)
                                                 * EN: tdeObjectTreeInit passed to fn_vDesinitOneObject (assumed) */
#define C_ucMiscFlagActive 0x02
#define C_ucMiscFlagInActiveWorld 0x04

void *MC_fn_hGetFirstMainCharNode(void);
HIE_tdstSuperObject *MC_fn_hGetCharacterInMainCharacterNode(void *hNode);
void *SAI_fn_p_vGetTableValuePointerOf(void *p_vData, ubiU16 uwFlags);
void SND_fn_vKillAllObjectTypeSound(ubiS32 lTypeId);
void fn_vAllocArrayOfElts3d(tdst3dData *h3dData, ubiU16 uwNbElts);

/* Matrice sauvegardée (SAI) de l'objet 3D d'un acteur | EN: Saved (SAI) matrix of an actor's 3D object */
static MAT_tdstTransformation *fn_p_stSavedObjectMatrix(HIE_tdstSuperObject *hSO)
{
    return (MAT_tdstTransformation *)SAI_fn_p_vGetTableValuePointerOf(&M_hEngineObject(hSO)->h_3dData->stGLIObjectMatrix,
                                                                      C_uwSaiTableMatrix);
}

/* 0x1b3750 — mort du joueur : met de côté la matrice sauvegardée du personnage principal (et de la caméra) dans la
 * structure moteur ; si un point de résurrection (ou une position de caméra) est donné, sa matrice globale devient
 * la matrice sauvegardée ; coupe les voix et passe le moteur en mode 8
 * EN: player death: sets aside the saved matrix of the main character (and of the camera) in the
 * engine structure; if a resurrection point (or a camera position) is given, its global matrix becomes
 * the saved matrix; cuts the voices and switches the engine to mode 8 */
void fn_vSnifThePlayerIsDeadWithResurrectionAt(HIE_tdstSuperObject *hResurrection, HIE_tdstSuperObject *hCameraPos)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    HIE_tdstSuperObject *hMainChar = MC_fn_hGetCharacterInMainCharacterNode(MC_fn_hGetFirstMainCharNode());

    p_stEngine->bRestoreSavedMatrices = 0;
    if (hResurrection != NULL && hMainChar != NULL) {
        MAT_tdstTransformation *p_stGlobal;

        R3_MemMove(&p_stEngine->stMatrix620, fn_p_stSavedObjectMatrix(hMainChar), sizeof(MAT_tdstTransformation));
        p_stGlobal = (MAT_tdstTransformation *)hResurrection->hGlobalMatrix;
        R3_MemMove(fn_p_stSavedObjectMatrix(hMainChar), p_stGlobal, sizeof(MAT_tdstTransformation));
        p_stEngine->bRestoreSavedMatrices = 1;
    } else if (hMainChar != NULL) {
        R3_MemMove(&p_stEngine->stMatrix620, fn_p_stSavedObjectMatrix(hMainChar), sizeof(MAT_tdstTransformation));
        p_stEngine->bRestoreSavedMatrices = 1;
    }
    if (hCameraPos != NULL && p_stEngine->hDebugCamera != NULL) {
        MAT_tdstTransformation *p_stGlobal;

        R3_MemMove(&p_stEngine->stMatrix674, fn_p_stSavedObjectMatrix(p_stEngine->hDebugCamera),
                   sizeof(MAT_tdstTransformation));
        p_stGlobal = (MAT_tdstTransformation *)hCameraPos->hGlobalMatrix;
        R3_MemMove(fn_p_stSavedObjectMatrix(p_stEngine->hDebugCamera), p_stGlobal, sizeof(MAT_tdstTransformation));
        p_stEngine->bRestoreSavedMatrices = 1;
    } else if (p_stEngine->hDebugCamera != NULL) {
        R3_MemMove(&p_stEngine->stMatrix674, fn_p_stSavedObjectMatrix(p_stEngine->hDebugCamera),
                   sizeof(MAT_tdstTransformation));
        p_stEngine->bRestoreSavedMatrices = 1;
    }
    SND_fn_vKillAllObjectTypeSound(SND_g_lObjectTypeVoice);
    fn_vChangeEngineMode(C_ucEngineModeResurrection);
}

/* 0x1b4060 — active de force un objet : passé du monde dynamique inactif au monde dynamique (en tête pour une
 * plate-forme), secteur recalculé d'après sa position, drapeaux « actif », heure de départ de l'animation, tableau
 * d'éléments 3D alloué s'il manque
 * EN: force-activates an object: moved from the inactive dynamic world to the dynamic world (at the head for a
 * platform), sector recomputed from its position, "active" flags, animation start time, array
 * of 3D elements allocated if missing */
void fn_vForceActiveAnObject(tdstEngineObject *p_stObject)
{
    HIE_tdstSuperObject **p_hDynamicWorld = &GAM_g_hDynamicWorld;
    HIE_tdstSuperObject *hSO;
    MAT_tdstTransformation *p_stFatherMatrix;
    MAT_tdstTransformation *p_stLocal;
    MTH3D_tdstVector stPosition;
    tdst3dData *p_st3dData;

    if (fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame)->hFather == GAM_g_hInactiveDynamicWorld) {
        ubiU8 ucPlatFormType =
            M_hStdGame(fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame))->ucPlatFormType;
        HIE_tdstSuperObject *hWorld;

        hSO = fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame);
        hWorld = *p_hDynamicWorld;
        /* détachement et ajout en tête ou en queue (macros LST2 en ligne dans l'original)
         * EN: detaching and adding at the head or tail (inline LST2 macros in the original) */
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
        if (ucPlatFormType != 0) {
            hSO->hNextBrother = NULL;
            hSO->hFather = NULL;
            hSO->hPrevBrother = NULL;
            hSO->hNextBrother = hWorld->hFirstElement;
            hSO->hFather = hWorld;
            if (hWorld->hLastElement == NULL)
                hWorld->hLastElement = hSO;
            else
                hWorld->hFirstElement->hPrevBrother = hSO;
            hWorld->hFirstElement = hSO;
        } else {
            hSO->hPrevBrother = NULL;
            hSO->hFather = NULL;
            hSO->hNextBrother = NULL;
            hSO->hPrevBrother = hWorld->hLastElement;
            hSO->hFather = hWorld;
            if (hWorld->hFirstElement == NULL)
                hWorld->hFirstElement = hSO;
            else
                hWorld->hLastElement->hNextBrother = hSO;
            hWorld->hLastElement = hSO;
        }
        hWorld->lNumberOfElements++;
    }

    p_stFatherMatrix = (MAT_tdstTransformation *)fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame)
                           ->hFather->hGlobalMatrix;
    p_stLocal = (MAT_tdstTransformation *)fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame)->hLocalMatrix;
    R3_CopyWord(&stPosition.xX, &p_stLocal->stTransformMatrix.stCol_3.xX);
    R3_CopyWord(&stPosition.xY, &p_stLocal->stTransformMatrix.stCol_3.xY);
    R3_CopyWord(&stPosition.xZ, &p_stLocal->stTransformMatrix.stCol_3.xZ);
    MAT_fn_vApplyOnVertex(&stPosition, p_stFatherMatrix, &stPosition);
    fn_vSectInfoInitForSingleCharacter(fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame), &stPosition);

    p_stObject->h_StandardGame->ucMiscFlags |= C_ucMiscFlagActive;
    p_stObject->h_StandardGame->ucMiscFlags |= C_ucMiscFlagInActiveWorld;
    p_stObject->h_3dData->ulStartTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
    p_stObject->h_3dData->ulTimePreviousFrame = GAM_g_stEngineStructure.ulCurrentTimerCount;
    p_st3dData = p_stObject->h_3dData;
    if (p_st3dData->p_stArrayOfElts3d == NULL) {
        tdstState *hState = p_st3dData->h_CurrentState;

        if (hState != NULL && hState->p_stAnim != NULL) {
            tdstAnim3d *p_stAnim = hState->p_stAnim;

            p_st3dData->p_stFrameAnim = NULL;
            fn_vAllocArrayOfElts3d(p_stObject->h_3dData, p_stAnim->ucNumberOfChannels);
        }
        p_stObject->h_3dData->p_stFrameAnim = NULL;
    }
}

/* Objet moteur d'un super-objet acteur (NULL sinon), comme la macro de l'original
 * EN: Engine object of an actor superobject (NULL otherwise), like the original's macro */
static tdstEngineObject *fn_p_stActorObject(HIE_tdstSuperObject *hSO)
{
    return hSO->ulTypeOfLinkedObject == HIE_C_ulActor ? (tdstEngineObject *)hSO->hLinkedObject : NULL;
}

/* 0x1b4800 — détruit récursivement la partie de la hiérarchie qui n'appartient pas au niveau fixe : acteurs de la
 * famille « World » retirés de leur secteur, fils traités d'abord, super-objet détaché (sauf type 1) ; un acteur
 * qui n'est pas « always » est désinitialisé s'il est dans le fixe, sinon ses blocs sont libérés
 * EN: recursively destroys the part of the hierarchy that does not belong to the fix level: actors of the
 * "World" family removed from their sector, children handled first, superobject detached (except type 1); an actor
 * that is not "always" is deinitialized if it is in the fix, otherwise its blocks are freed */
void fn_vPartiallyDestroyHierarchy(HIE_tdstSuperObject *hSO)
{
    ubiS32 lType = (ubiS32)hSO->ulTypeOfLinkedObject;
    HIE_tdstSuperObject *hChild;
    HIE_tdstSuperObject *hNext;

    if (lType == HIE_C_ulActor && fn_bIsInFix(fn_p_stActorObject(hSO)))
        return;
    if (hSO->xTransition != 0 && lType != HIE_C_ulTypeUnknown)
        return;
    if (lType == HIE_C_ulActor) {
        tdstEngineObject *p_stObject = M_hEngineObject(hSO);
        ubiS32 lWorldFamily = fn_otFindFamilyTypeOfFamilyTypeName("World");

        if (p_stObject->h_StandardGame->otObjectFamilyType == lWorldFamily)
            fn_vRemoveObjectInSectorList(hSO);
    }

    hChild = hSO->hFirstElement;
    hNext = HIE_fn_hForceGetSuperObjectNextBrother(hChild);
    while (hChild != NULL) {
        fn_vPartiallyDestroyHierarchy(hChild);
        hChild = hNext;
        hNext = HIE_fn_hForceGetSuperObjectNextBrother(hNext);
    }
    if (lType == HIE_C_ulTypeUnknown)
        return;

    HIE_fn_vIsolate(hSO);
    if (hSO->ulTypeOfLinkedObject == HIE_C_ulActor && !fn_ucIsAnAlwaysObject(fn_p_stActorObject(hSO))) {
        if (fn_bIsInFix(fn_p_stActorObject(hSO)))
            fn_vDesinitOneObject(fn_p_stActorObject(hSO), C_eObjectInitDesinitPartial);
        else
            fn_p_stFreeEngineSuperObject(hSO); /* en ligne dans l'original | EN: inline in the original */
    }
    /* sic : même test refait après coup (0x1b49b8) : un acteur du fixe est désinitialisé une seconde fois ; pour un
     * acteur hors du fixe, l'objet moteur dont les blocs viennent d'être libérés est relu (toujours, et en fixe)
     * EN: sic: same test redone afterwards (0x1b49b8): an actor of the fix is deinitialized a second time; for an
     * actor outside the fix, the engine object whose blocks have just been freed is reread (always, and in fix mode) */
    if (hSO->ulTypeOfLinkedObject == HIE_C_ulActor && !fn_ucIsAnAlwaysObject(fn_p_stActorObject(hSO))
        && fn_bIsInFix(fn_p_stActorObject(hSO)))
        fn_vDesinitOneObject(fn_p_stActorObject(hSO), C_eObjectInitDesinitPartial);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU16 CAM_g_uwEngineMode;   /* données+0x24c388 */
HIE_tdstSuperObject *GAM_g_hTransitionDynamicWorld;   /* données+0x278d20 */
tdstObjectType GAM_g_stObjectTypes;   /* données+0x278b90 */
#endif /* R3_NATIVE */
