/*
 * gam_objinit.c — module GAM (vague 7) : initialisation des blocs « données 3D » et « cerveau » d'un objet moteur,
 * initialisation de l'arbre des objets, destruction d'une hiérarchie de super-objets.
 * Globales : src/gam/globals.tsv (GAM_g_ucModuleId) ; table des blocs : src/ai_engine/globals.tsv.
 *
 * EN: gam_objinit.c — GAM module (wave 7): initialization of the "3D data" and "brain" blocks of an engine
 * object, initialization of the object tree, destruction of a superobject hierarchy.
 * Globals: src/gam/globals.tsv (GAM_g_ucModuleId); block table: src/ai_engine/globals.tsv.
 */
#include "gam.h"
#include "../platform/r3_port.h"
#include "../mat/mat.h"
#include <stdint.h>

/* Types d'initialisation de l'arbre des objets (tdeObjectTreeInit ; noms supposés, comme src/ai_interp)
 * EN: Initialization types of the object tree (tdeObjectTreeInit; assumed names, like src/ai_interp) */
#define GAM_C_eOTI_WhenGameStart 0
#define GAM_C_eOTI_MapLoaded 1
#define GAM_C_eOTI_ReinitTheMap 2
#define GAM_C_eOTI_LoadSavedGame 3
#define GAM_C_eOTI_PlayerDead 4
#define GAM_C_eOTI_AlwaysCreated 5       /* objet « always » créé (fn_p_stAllocateAlways, src/ai_engine/always.c)
                                          * EN: "always" object created (fn_p_stAllocateAlways,
                                          * src/ai_engine/always.c) */
#define GAM_C_eOTI_Count 6

/* Erm : appelant « objet moteur » et messages (noms supposés)
 * EN: Erm: "engine object" caller and messages (assumed names) */
#define GAM_C_uwErmCallerEngineObject 48
#define GAM_C_uwErmNoLinkedObject 10
#define GAM_C_uwErmBadTreeInit 11
#define GAM_C_uwErmNoEngineObject 14
#define GAM_C_uwErmNoBlock 15
#define GAM_C_uwErmNotAnActor 57

/* Types de super-objet qui peuvent n'avoir aucun objet lié (monde, secteur… ; supposé)
 * EN: Superobject types that may have no linked object (world, sector…; assumed) */
#define GAM_C_ulTypesWithoutObject 0x101

/* eInitFlagWhenDeadOrTaken (valeurs supposées d'après Rayman 2)
 * EN: eInitFlagWhenDeadOrTaken (values assumed after Rayman 2) */
#define GAM_C_ucInitFlag_NeverBackWhenTaken 2
#define GAM_C_ucInitFlag_WhenDead 3
#define GAM_C_ucInitFlag_WhenSavedGame 4
#define GAM_C_ucInitFlag_Always 5

#define GAM_C_ucMiscFlag_Dead 0x01            /* ucMiscFlags bit 0 (supposé : perso mort ou pris)
                                               * EN: ucMiscFlags bit 0 (assumed: character dead or taken) */
/* posé à la première initialisation (cf. fn_vInitOneObject) ; absent : 2e passe de l'intelligence
 * EN: set at the first initialization (cf. fn_vInitOneObject); absent: 2nd pass of the intelligence */
#define GAM_C_ucMiscFlag_InitDone 0x08

#define GAM_C_uwSaiWhenMatrix 50              /* bits « quand » SAI de la matrice des données 3D (supposé)
                                               * EN: SAI "when" bits of the 3D data matrix (assumed) */
#define GAM_C_ulBrainMaterialUnset 0xCDCDCDCDu /* motif « non initialisé » du débogueur de Visual C++
                                                * EN: "uninitialized" pattern of the Visual C++ debugger */
#define GAM_C_uwAllChannels 0xFFFF

extern ubiU8 GAM_g_ucModuleId;
extern MAT_tdstTransformation *GLI_g_p_stCurrentStackMatrix;
extern MTH_tdxReal AI_g_xGlobalAccelerationFactor;

void Erm_fn_ClearLastError(ubiU32 ulChannel);
void Erm_fn_v_UpdateLastError(ubiU16 uwErrType, ubiU8 ucModuleId, ubiU32 ulErrNumber, ubiU16 uwMessage,
                              ubiS32 lDebugInfo, ubiU8 ucChannel, ubiU8 ucMessageType, char *p_szText);
ubiU32 fn_bLevelHadTransitionMemory(void);
void *MC_fn_hGetFirstMainCharNode(void);
HIE_tdstSuperObject *MC_fn_hGetCharacterInMainCharacterNode(void *hNode);
void fn_vReinitAIWithFlags(void *p_stMind, ubiU32 eObjectInit);
void fn_vReinitAI(void *p_stMind);
void fn_vSecondPassOfMindLoading(void *p_stMind, ubiU8 bInFix, ubiU32 eObjectInit);
void AI_fn_vInsertDsgVarInSAI(void *p_stMind);
ubiU8 fn_bIsInFix(tdstEngineObject *p_stObject);
void fn_vPushAllocModeAccordingToEngineObject(tdstEngineObject *p_stObject);
void GAM_fn_vPopAllocMode(void);
void *SAI_fn_p_vGetTableValuePointerOf(void *p_vData, ubiU16 uwFlags);
ubiU8 SAI_fn_bInsertArrayInTable(void *p_vData, ubiU32 ulSize, ubiU16 uwFlags);
HIE_tdstSuperObject *fn_h_StandardGameGetSuperObject(tdstStandardGame *p_stStandardGame);
void MAT_fn_vCompose(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stA, MAT_tdstTransformation *p_stB);
void fn_vCorrectAllActivationLists(tdstEngineObject *p_stObject);
void fn_vTakeControlOfChannel(tdstEngineObject *p_stObject, ubiU16 uwChannel, ubiU8 bControl);
void PLA_fn_vDesInitAllChildOfCharacter(HIE_tdstSuperObject *hSO, tdstEngineObject *p_stObject);
void PLA_fn_vCleanMorphTargets(tdstEngineObject *p_stObject);
void fn_vInitMorphList(tdstMorphList **p_hList);
void *fn_d_hGetInitObjectsTable(tdstObjectsTablesList *p_stTable);
void fn_vReInitObjectTable(tdstObjectsTablesList *p_stTable);
ubiS32 RND_fn_lGetLongRandomValue(ubiU32 ulIndex, ubiS32 lMin, ubiS32 lMax);
ACP_tdxBool PLA_fn_vInitNewState(HIE_tdstSuperObject *hSO, tdstState *hState);
void HMU_fn_vFree(void **p_p_vBlock, ubiU8 ucChannel);
void fn_vInitOneObject(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vDesinitOneObject(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vDynamInit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
ubiU8 fn_ucIsAnAlwaysObject(tdstEngineObject *p_stObject);
HIE_tdstSuperObject *fn_p_stFreeEngineSuperObject(HIE_tdstSuperObject *hSO);
tdstEngineObject *fn_p_stFreeEngineObject(tdstEngineObject *p_stObject);

static void GAM_fn_vEngineObjectError(ubiU16 uwMessage)
{
    Erm_fn_v_UpdateLastError(GAM_C_uwErmCallerEngineObject, GAM_g_ucModuleId, 0, uwMessage, -1, 255, 255, NULL);
}

static void GAM_fn_vClearAndEngineObjectError(ubiU16 uwMessage)
{
    Erm_fn_ClearLastError(0);
    GAM_fn_vEngineObjectError(uwMessage);
}

/* Objet moteur d'un super-objet perso, NULL pour un autre type
 * EN: Engine object of a character superobject, NULL for another type */
static tdstEngineObject *GAM_fn_p_stActorObject(HIE_tdstSuperObject *hSO)
{
    return hSO->ulTypeOfLinkedObject == HIE_C_ulActor ? M_hEngineObject(hSO) : NULL;
}

/* 0x17e620 — initialisation du bloc « cerveau » (intelligence) ; le personnage principal garde son
 * intelligence d'un niveau à l'autre quand le niveau avait une mémoire de transition
 * EN: initialization of the "brain" block (intelligence); the main character keeps its intelligence from one
 * level to the next when the level had a transition memory */
void fn_vBrainInit(tdstEngineObject *p_stObject, ubiU32 eObjectInit)
{
    void *p_stMind;

    if ((ubiU8)fn_bLevelHadTransitionMemory() && MC_fn_hGetFirstMainCharNode() != NULL &&
        MC_fn_hGetCharacterInMainCharacterNode(MC_fn_hGetFirstMainCharNode()) != NULL &&
        GAM_fn_p_stActorObject(MC_fn_hGetCharacterInMainCharacterNode(MC_fn_hGetFirstMainCharNode())) == p_stObject)
        return;
    if (p_stObject == NULL)
        GAM_fn_vClearAndEngineObjectError(GAM_C_uwErmNoEngineObject);
    if (p_stObject->h_Brain == NULL)
        GAM_fn_vClearAndEngineObjectError(GAM_C_uwErmNoBlock);
    p_stObject->h_Brain->hLastCollidedGoThroughMaterial = (GMT_tdstGameMaterial *)(uintptr_t)GAM_C_ulBrainMaterialUnset;
    p_stObject->h_Brain->bWarnMechanicsFlag = 0;
    switch ((ubiS32)eObjectInit) {
    case GAM_C_eOTI_WhenGameStart:
        p_stObject->h_Brain->bActiveDuringTransition = 0;
        /* puis comme après le chargement d'une carte | EN: then as after loading a map */
    case GAM_C_eOTI_MapLoaded:
        /* drapeau absent (première initialisation) : deuxième passe du chargement de l'intelligence
         * EN: flag absent (first initialization): second pass of the intelligence loading */
        if (!(p_stObject->h_StandardGame->ucMiscFlags & GAM_C_ucMiscFlag_InitDone)) {
            p_stMind = p_stObject->h_Brain->p_stMind;
            fn_vSecondPassOfMindLoading(p_stMind, fn_bIsInFix(p_stObject), eObjectInit);
        }
        else
            fn_vReinitAI(p_stObject->h_Brain->p_stMind);
        AI_fn_vInsertDsgVarInSAI(p_stObject->h_Brain->p_stMind);
        break;
    case GAM_C_eOTI_ReinitTheMap:
    case GAM_C_eOTI_LoadSavedGame:
    case GAM_C_eOTI_PlayerDead:
        fn_vReinitAIWithFlags(p_stObject->h_Brain->p_stMind, eObjectInit);
        break;
    default:
        break;
    }
}

/* 0x17daf0 — initialisation du bloc « données 3D » : matrice, canaux, état initial, animations secondaires
 * EN: initialization of the "3D data" block: matrix, channels, initial state, secondary animations */
void fn_v3dDataInit(tdstEngineObject *p_stObject, ubiU32 eObjectInit)
{
    HIE_tdstSuperObject *hSO;
    HIE_tdstSuperObject *hFather;
    tdstObjectsTablesList *p_stTable;
    tdstSubAnimInUse *p_stSubAnim;
    tdstSubAnimInUse *p_stNextSubAnim;
    tdstSubAnimInUseList *p_stList;
    ubiS32 lDrawMask;
    void *p_vSaved;

    fn_vPushAllocModeAccordingToEngineObject(p_stObject);
    if (p_stObject == NULL)
        GAM_fn_vClearAndEngineObjectError(GAM_C_uwErmNoEngineObject);
    if (p_stObject->h_3dData == NULL)
        GAM_fn_vClearAndEngineObjectError(GAM_C_uwErmNoBlock);

    if ((ubiS32)eObjectInit == GAM_C_eOTI_LoadSavedGame || (ubiS32)eObjectInit == GAM_C_eOTI_PlayerDead) {
        /* matrice enregistrée au chargement de la carte | EN: matrix recorded at map loading */
        p_vSaved = SAI_fn_p_vGetTableValuePointerOf(&p_stObject->h_3dData->stGLIObjectMatrix, GAM_C_uwSaiWhenMatrix);
        R3_MemMove(&p_stObject->h_3dData->stGLIObjectMatrix, p_vSaved, sizeof(MAT_tdstTransformation));
        hSO = fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame);
        if (hSO != NULL && (hFather = hSO->hFather) != NULL)
            MAT_fn_vCompose(p_stObject->h_3dData->p_stGLIObjectAbsoluteMatrix,
                            (MAT_tdstTransformation *)hFather->hGlobalMatrix,
                            &p_stObject->h_3dData->stGLIObjectMatrix);
    }
    hSO = fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame);
    if (hSO != NULL)
        hSO->fTransparenceLevel = (MTH_tdxReal)p_stObject->h_3dData->ucTransparency;
    fn_vCorrectAllActivationLists(p_stObject);

    switch ((ubiS32)eObjectInit) {
    case GAM_C_eOTI_MapLoaded:
        SAI_fn_bInsertArrayInTable(&p_stObject->h_3dData->stGLIObjectMatrix, sizeof(MAT_tdstTransformation),
                                   GAM_C_uwSaiWhenMatrix);
        p_stObject->h_3dData->hArrayOfChannels = NULL;
        p_stObject->h_3dData->ulNumberOfChannels = p_stObject->h_3dData->h_Family->ulNumberOfChannels;
        /* puis comme une réinitialisation | EN: then like a reinitialization */
    case GAM_C_eOTI_ReinitTheMap:
    case GAM_C_eOTI_LoadSavedGame:
    case GAM_C_eOTI_PlayerDead:
        p_stObject->h_3dData->bAnimMatrixChanged = 1;
        fn_vTakeControlOfChannel(p_stObject, GAM_C_uwAllChannels, 0);
        p_stObject->h_3dData->ulStartTime = 0;
        p_stObject->h_3dData->ulTimeDelay = 0;
        p_stObject->h_3dData->ulTimePreviousFrame = 0;
        PLA_fn_vDesInitAllChildOfCharacter(fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame), p_stObject);
        PLA_fn_vCleanMorphTargets(p_stObject);
        /* stFrame3d (tableau d'éléments 3D … p_stAnim, numéro d'image, drapeaux)
         * EN: stFrame3d (3D element array … p_stAnim, frame number, flags) */
        memset(&p_stObject->h_3dData->p_stArrayOfElts3d, 0, 0x24);
        p_stObject->h_3dData->p_stCurrentHieCouples = NULL;
        p_stObject->h_3dData->wCurrentHieNbCouples = 0;
        p_stObject->h_3dData->wSizeOfArrayOfElts3d = 0;
        p_stObject->h_3dData->lLastComputeFrame = 0;
        p_stObject->h_3dData->bStateJustModified = 0;
        /* 0 × facteur d'accélération : vaut toujours 0 (facteur infini ou NaN : fctiwz rend 0x80000000, dont l'octet
         * bas est 0 aussi)
         * EN: 0 × acceleration factor: always equals 0 (infinite or NaN factor: fctiwz returns 0x80000000, whose low
         * byte is 0 too) */
        p_stObject->h_3dData->ucFrameRate = (ubiU8)R3_FloatToS32(0.0f * AI_g_xGlobalAccelerationFactor);
        p_stObject->h_3dData->h_CurrentState = NULL;
        p_stObject->h_3dData->p_stArrayOfElts3d = NULL;
        p_stObject->h_3dData->p_stFrameAnim = NULL;
        p_stObject->h_3dData->lDrawMask = p_stObject->h_3dData->lDrawMaskInit;
        p_stObject->h_3dData->cBrainCounter = -1;
        p_stObject->h_3dData->bSkipCurrentFrame = 0;
        p_stObject->h_3dData->cLightCounter = -1;
        /* puis comme un objet « always » créé | EN: then like a created "always" object */
    case GAM_C_eOTI_AlwaysCreated:
        fn_vInitMorphList(&p_stObject->h_3dData->hMorphChannelList);
        p_stTable = p_stObject->h_3dData->h_InitialObjectsTable;
        if (p_stTable != NULL && fn_d_hGetInitObjectsTable(p_stTable) != NULL)
            fn_vReInitObjectTable(p_stTable);
        p_stObject->h_3dData->uwBrainMainCounter = (ubiU16)RND_fn_lGetLongRandomValue(0, 1, 17);
        p_stObject->h_3dData->ucBrainComputationFrequency = 1;
        if (p_stObject->h_3dData->cBrainCounter >= 1)
            p_stObject->h_3dData->cBrainCounter = 0;
        break;
    default:
        break;
    }

    if (fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame) != NULL) {
        PLA_fn_vInitNewState(fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame),
                             p_stObject->h_3dData->h_InitialState);
        lDrawMask = p_stObject->h_3dData->lDrawMask;
        fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame)->lDrawModeMask = lDrawMask;
    }

    /* toutes les animations secondaires en cours sont retirées de la liste et libérées
     * EN: all running secondary animations are removed from the list and freed */
    p_stSubAnim = p_stObject->h_3dData->stSubAnimInUse.hFirstElement;
    p_stNextSubAnim = p_stSubAnim != NULL ? p_stSubAnim->hNextBrother : NULL;
    while (p_stSubAnim != NULL) {
        if (p_stSubAnim->hNextBrother != NULL)
            p_stSubAnim->hNextBrother->hPrevBrother = p_stSubAnim->hPrevBrother;
        if (p_stSubAnim->hPrevBrother != NULL)
            p_stSubAnim->hPrevBrother->hNextBrother = p_stSubAnim->hNextBrother;
        p_stList = p_stSubAnim->hFather;
        if (p_stList != NULL) {
            p_stList->lNumberOfElements--;
            if (p_stSubAnim->hFather->hFirstElement == p_stSubAnim)
                p_stSubAnim->hFather->hFirstElement = p_stSubAnim->hNextBrother;
            if (p_stSubAnim->hFather->hLastElement == p_stSubAnim)
                p_stSubAnim->hFather->hLastElement = p_stSubAnim->hPrevBrother;
        }
        p_stSubAnim->hNextBrother = NULL;
        p_stSubAnim->hPrevBrother = NULL;
        p_stSubAnim->hFather = NULL;
        HMU_fn_vFree((void **)&p_stSubAnim, 1);
        p_stSubAnim = p_stNextSubAnim;
        p_stNextSubAnim = p_stSubAnim != NULL ? p_stSubAnim->hNextBrother : NULL;
    }
    GAM_fn_vPopAllocMode();
    p_stObject->h_3dData->h_CurrentCineActor = NULL;
}

/* 0x1b3440 — initialise (ou désinitialise, selon eInitFlagWhenDeadOrTaken) tous les persos de l'arbre hSO, avec
 * leurs matrices globales recalculées ; les fils d'abord
 * EN: initializes (or deinitializes, according to eInitFlagWhenDeadOrTaken) all characters of tree hSO, with
 * their global matrices recomputed; children first */
void fn_vInitAllObjectTree(ubiU32 eObjectInit, HIE_tdstSuperObject *hSO)
{
    HIE_tdstSuperObject *hChild;
    tdstEngineObject *p_stObject;
    ubiU32 ulType;
    ubiU8 ucInitFlag;
    ubiU8 bInit;
    tdstFamilyList *p_stFamily;

    HIE_fn_vPushMatrix(hSO);
    R3_MemMove(hSO->hGlobalMatrix, GLI_g_p_stCurrentStackMatrix, sizeof(MAT_tdstTransformation));
    HIE_fn_vInvalidateOneGlobalMatrix(hSO);
    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
        fn_vInitAllObjectTree(eObjectInit, hChild);
    HIE_fn_bPopMatrix();

    p_stObject = M_hEngineObject(hSO);
    ulType = hSO->ulTypeOfLinkedObject;
    if (p_stObject == NULL && (ulType & GAM_C_ulTypesWithoutObject) == 0)
        GAM_fn_vClearAndEngineObjectError(GAM_C_uwErmNoLinkedObject);
    if (ulType != HIE_C_ulActor)
        return;

    switch ((ubiS32)eObjectInit) {
    case GAM_C_eOTI_ReinitTheMap:
        fn_vInitOneObject(p_stObject, eObjectInit);
        break;
    case GAM_C_eOTI_MapLoaded:
    case GAM_C_eOTI_LoadSavedGame:
        ucInitFlag = p_stObject->h_StandardGame->eInitFlagWhenDeadOrTaken;
        if (ucInitFlag > GAM_C_ucInitFlag_WhenSavedGame &&
            (ucInitFlag != GAM_C_ucInitFlag_Always ||
             (p_stObject->h_StandardGame->ucMiscFlags & GAM_C_ucMiscFlag_Dead)))
            fn_vDesinitOneObject(p_stObject, eObjectInit);
        else if ((ubiS32)eObjectInit == GAM_C_eOTI_LoadSavedGame && ucInitFlag == GAM_C_ucInitFlag_WhenSavedGame)
            fn_vInitOneObject(p_stObject, GAM_C_eOTI_ReinitTheMap);
        else
            fn_vInitOneObject(p_stObject, eObjectInit);
        /* volumes englobants de la famille | EN: bounding volumes of the family */
        p_stFamily = M_hEngineObject(hSO)->h_3dData->h_Family;
        hSO->hVisualBoundingVolume = p_stFamily->hBoundingVolume;
        hSO->hCollideBoundingVolume = p_stFamily->hBoundingVolume;
        break;
    case GAM_C_eOTI_PlayerDead:
    case GAM_C_eOTI_AlwaysCreated:
        ucInitFlag = p_stObject->h_StandardGame->eInitFlagWhenDeadOrTaken;
        if (ucInitFlag <= GAM_C_ucInitFlag_NeverBackWhenTaken)
            bInit = 1;
        else if (ucInitFlag == GAM_C_ucInitFlag_Always &&
                 !(p_stObject->h_StandardGame->ucMiscFlags & GAM_C_ucMiscFlag_Dead))
            bInit = 1;
        else if (ucInitFlag == GAM_C_ucInitFlag_WhenDead &&
                 !(p_stObject->h_StandardGame->ucMiscFlags & GAM_C_ucMiscFlag_Dead))
            bInit = 1;
        else
            bInit = 0;
        if (bInit)
            fn_vInitOneObject(p_stObject, eObjectInit);
        else
            fn_vDesinitOneObject(p_stObject, eObjectInit);
        break;
    default:
        GAM_fn_vClearAndEngineObjectError(GAM_C_uwErmBadTreeInit);
        break;
    }
    HIE_fn_vPushMatrix(hSO);
    HIE_fn_bPopMatrix();
    if (M_hEngineObject(hSO)->h_Dynam != NULL)
        fn_vDynamInit(p_stObject, eObjectInit);
}

/* Fin de vie d'un perso détaché : un objet « always » est gardé ; un perso de la partie fixe est seulement
 * désinitialisé ; sinon, bLevel3 : super-objet et objet libérés, sinon objet moteur seul
 * EN: End of life of a detached character: an "always" object is kept; a character of the fix is only
 * deinitialized; otherwise, bLevel3: superobject and object freed, else engine object only */
static void GAM_fn_vDestroyOneActor(HIE_tdstSuperObject *hSO, ubiU8 bDeepest)
{
    if (bDeepest) {
        /* niveau le plus profond : accès par les fonctions de HIE
         * EN: deepest level: access through the HIE functions */
        if ((ubiS32)HIE_fn_ulGetSuperObjectType(hSO) != HIE_C_ulActor)
            return;
        if ((ubiU8)fn_ucIsAnAlwaysObject(HIE_fn_ulGetSuperObjectType(hSO) == HIE_C_ulActor ?
                                             HIE_fn_hGetSuperObjectObject(hSO) : NULL))
            return;
        if ((ubiU8)fn_bIsInFix(HIE_fn_ulGetSuperObjectType(hSO) == HIE_C_ulActor ?
                                   HIE_fn_hGetSuperObjectObject(hSO) : NULL))
            fn_vDesinitOneObject(HIE_fn_ulGetSuperObjectType(hSO) == HIE_C_ulActor ?
                                     HIE_fn_hGetSuperObjectObject(hSO) : NULL,
                                 GAM_C_eOTI_MapLoaded);
        else
            fn_p_stFreeEngineSuperObject(hSO);
        return;
    }
    if ((ubiS32)hSO->ulTypeOfLinkedObject != HIE_C_ulActor)
        return;
    if ((ubiU8)fn_ucIsAnAlwaysObject(GAM_fn_p_stActorObject(hSO)))
        return;
    if ((ubiU8)fn_bIsInFix(GAM_fn_p_stActorObject(hSO)))
        fn_vDesinitOneObject(GAM_fn_p_stActorObject(hSO), GAM_C_eOTI_MapLoaded);
    else if ((ubiS32)hSO->ulTypeOfLinkedObject == HIE_C_ulActor)
        fn_p_stFreeEngineObject(M_hEngineObject(hSO));
    else
        GAM_fn_vEngineObjectError(GAM_C_uwErmNotAnActor);
}

/* 0x1b4e10 — détruit la hiérarchie sous hRoot puis hRoot (trois niveaux déroulés, récursion au-delà)
 * EN: destroys the hierarchy under hRoot then hRoot (three levels unrolled, recursion beyond) */
void fn_vDestroyAllHierarchy(HIE_tdstSuperObject *hRoot)
{
    HIE_tdstSuperObject *h1, *hNext1, *h2, *hNext2, *h3, *hNext3, *hChild, *hNextChild;

    for (h1 = hRoot->hFirstElement, hNext1 = HIE_fn_hForceGetSuperObjectNextBrother(h1); h1 != NULL;
         h1 = hNext1, hNext1 = HIE_fn_hForceGetSuperObjectNextBrother(hNext1)) {
        for (h2 = h1->hFirstElement, hNext2 = HIE_fn_hForceGetSuperObjectNextBrother(h2); h2 != NULL;
             h2 = hNext2, hNext2 = HIE_fn_hForceGetSuperObjectNextBrother(hNext2)) {
            for (h3 = h2->hFirstElement, hNext3 = HIE_fn_hForceGetSuperObjectNextBrother(h3); h3 != NULL;
                 h3 = hNext3, hNext3 = HIE_fn_hForceGetSuperObjectNextBrother(hNext3)) {
                hChild = HIE_fn_hGetSuperObjectFirstChild(h3);
                for (hNextChild = HIE_fn_hForceGetSuperObjectNextBrother(hChild); hChild != NULL;
                     hChild = hNextChild, hNextChild = HIE_fn_hForceGetSuperObjectNextBrother(hNextChild))
                    fn_vDestroyAllHierarchy(hChild);
                HIE_fn_vIsolate(h3);
                GAM_fn_vDestroyOneActor(h3, 1);
            }
            HIE_fn_vIsolate(h2);
            GAM_fn_vDestroyOneActor(h2, 0);
        }
        HIE_fn_vIsolate(h1);
        GAM_fn_vDestroyOneActor(h1, 0);
    }
    HIE_fn_vIsolate(hRoot);
    GAM_fn_vDestroyOneActor(hRoot, 0);
}
