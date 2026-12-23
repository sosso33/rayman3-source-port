/*
 * gam_level.c — module GAM (vague 7) : initialisation et désinitialisation d'un niveau (boucle du niveau, reprise
 * après la mort, chargement du fichier de niveau), tableaux de géométrie des familles et des secteurs.
 * Globales : src/gam/globals.tsv.
 *
 * EN: gam_level.c — GAM module (wave 7): initialization and deinitialization of a level (level loop, restart
 * after death, loading of the level file), geometry arrays of families and sectors.
 * Globals: src/gam/globals.tsv.
 */
#include "gam.h"
#include "../platform/r3_port.h"
#include "../mat/mat.h"
#include "../geo/geo.h"
#include "../sect/sect.h"

#define GAM_C_lMaxGeometrics 512              /* taille des tableaux de géométrie | EN: size of the geometry arrays */
#define GAM_C_lNbDynSpoMatrices 300           /* objets dynamiques dont la matrice est mise de côté
                                               * EN: dynamic objects whose matrix is set aside */
#define GAM_C_lMaxTransitionCharacters 30     /* (taille d'après l'écart avec la globale suivante)
                                               * EN: (size from the gap to the next global) */
#define GAM_C_lNbGameViewports 4
#define GAM_C_lSuperimposedViewport 4         /* fenêtre des objets superposés | EN: viewport of the overlaid objects */

/* eEngineMode (d'après l'aiguillage de fn_vChooseTheGoodInit et les noms de src/ai_fn1)
 * EN: eEngineMode (from the switch of fn_vChooseTheGoodInit and the names of src/ai_fn1) */
#define GAM_C_ucEngineModeEnterGame 3         /* fn_vInitGameLoop (supposé) | EN: fn_vInitGameLoop (assumed) */
#define GAM_C_ucEngineModeChangeLevel 5       /* fn_vInitLevelLoop */
#define GAM_C_ucEngineModeEndLevel 6          /* supposé | EN: assumed */
#define GAM_C_ucEngineModeDeadLoop 7          /* fn_vInitDeadLoop */

/* Bits « quand » de SAI | EN: SAI "when" bits */
#define GAM_C_uwSaiWhenMapLoaded 2            /* supposé | EN: assumed */
#define GAM_C_uwSaiWhenPlayerDead 32          /* supposé | EN: assumed */
#define GAM_C_uwSaiWhenMatrix 50              /* matrice des données 3D (voir gam_objinit.c)
                                               * EN: matrix of the 3D data (see gam_objinit.c) */

/* Matrice d'un objet dynamique mise de côté (88 octets) | EN: Matrix of a dynamic object set aside (88 bytes) */
typedef struct GAM_tdstDynSpoMatrix {
    HIE_tdstSuperObject *hSuperObject;        /* +0x00 nul : entrée libre | EN: +0x00 null: free entry */
    MAT_tdstTransformation stLocalMatrix;     /* +0x04 */
} GAM_tdstDynSpoMatrix;

/* Bloc de rappel (même forme que PLA_g_stHeapsCallback ; rôle inconnu)
 * EN: Callback block (same form as PLA_g_stHeapsCallback; unknown role) */
typedef struct GAM_tdstCallbackBlock {
    ubiU32 ulUnknown00;                       /* +0x00 */
    ubiU32 ulUnknown04;                       /* +0x04 nul : appeler p_fnCallback | EN: +0x04 zero: call p_fnCallback */
    ubiU32 ulUnknown08;                       /* +0x08 */
    void (*p_fnCallback)(void);               /* +0x0c */
} GAM_tdstCallbackBlock;

extern tdstEngineStructure GAM_g_stEngineStructure;
extern HIE_tdstSuperObject *GAM_g_hSectorWorld;
extern HIE_tdstSuperObject *GAM_g_hDynamicWorld;
extern HIE_tdstSuperObject *GAM_g_a_hMainCharOldSector[GAM_C_lNbGameViewports];
extern ubiU8 GAM_g_a_ucDynSpoMatrices[];
extern ubiS8 GAM_g_cMapNumberToShow;
extern ubiS32 GAM_g_lFixClippingParam;
extern char GAM_g_szSaveRequestName[];
extern HIE_tdstSuperObject *IPO_g_hRootSuperObject;
extern ubiU8 AI_g_bFogSaved;
extern char SECT_g_cFogForced;
extern ubiU8 SCT_g_bOnlySpecialCharacters;
extern void *GLI_g_p_stRainMaterial;
extern ubiS32 SND_g_lObjectTypeAmbiance;
extern ubiS32 GLI_g_lNbTransitionObjects;
extern GEO_tdstGeometricObject **GLI_g_d_p_stTransitionObjects;
extern void **GLI_g_d_p_vTransitionObjectsParams;
/* globales nommées par ce fichier (src/gam/globals.tsv) | EN: globals named by this file (src/gam/globals.tsv) */
extern ubiU8 GAM_g_bGeometricsOfFamilies;
extern ubiS32 GAM_g_a_bGeometricInTransition[GAM_C_lMaxGeometrics];
extern void *GAM_g_a_hGeometricRLI[GAM_C_lMaxGeometrics];
extern GEO_tdstGeometricObject *GAM_g_a_hGeometricObjects[GAM_C_lMaxGeometrics];
extern GAM_tdstCallbackBlock GAM_g_stDeadLoopCallback;
extern HIE_tdstSuperObject *GAM_g_hActivationSectorWorld;
extern ubiU8 GAM_g_bAmbianceSoundActive;
extern ubiU8 GAM_g_bInitLevelLoopInProgress;
extern void *GAM_g_p_stAmbianceBlockEvent;
extern ubiU32 GAM_g_ulUnknown20a7ec;
extern void *GLI_g_p_stLightMapTexture;
extern void *GAM_g_a_p_fnDynamicFunctions[2];
extern ubiU32 GAM_g_ulUnknown11f6c;
extern ubiU8 GAM_g_ucUnknown11ff4;
extern ubiS32 GAM_g_lNbTransitionCharacters;
extern HIE_tdstSuperObject *GAM_g_a_hTransitionCharacters[GAM_C_lMaxTransitionCharacters];
extern MAT_tdstTransformation GAM_g_stSavedMainCharGlobalMatrix;
extern MAT_tdstTransformation GAM_g_stSavedMainCharLocalMatrix;
extern MAT_tdstTransformation GAM_g_stSavedCameraGlobalMatrix;
extern MAT_tdstTransformation GAM_g_stSavedCameraLocalMatrix;

/* ---- Autres modules ---- | EN: ---- Other modules ---- */
void GEO_vGetGeometricObjectsFromSector(HIE_tdstSuperObject *hSector, GEO_tdstGeometricObject **a_hObjects,
                                        void **a_hRLI, ubiS32 *a_bInTransition, ubiS32 *p_lNbObjects,
                                        ubiS32 lMax);
void GEO_vGetGeometricObjectsFromFamily(tdstFamilyList *p_stFamily, char *szUnused,
                                        GEO_tdstGeometricObject **a_hObjects, ubiS32 *a_bInTransition,
                                        ubiS32 *p_lNbObjects, ubiS32 lMax);
void GLI_fn_vPrepareInitArrayOfGeometrics(GEO_tdstGeometricObject **a_hObjects, void **a_hRLI,
                                          ubiS32 *a_bInTransition, ubiS32 lNbObjects, ubiS32 bTransition,
                                          ubiS32 lParam);
ubiS32 GLI_fn_vInitGeometricObjectFromArray(GEO_tdstGeometricObject *p_stObj, void *p_vArray, ubiS32 lParam1,
                                            ubiS32 lParam2);
void GLI_fn_vFinishInitArrayOfGeometrics(void);
void *PO_fn_hGetVisualSet(void *hPhysicalObject);
void GLI_vGetVisualSetLOD(void *p_stVisualSet, ubiS32 lLod, MTH_tdxReal *p_xThreshold,
                          GEO_tdstGeometricObject **p_hObject);
void *GLI_hGetRLI(void *p_stVisualSet, ubiU8 ucIndex);

void InitListOfCheapCharacterList(void);
void fn_vStartEngineClock(void);
void fn_vStopEngineClock(void);
void fn_vReinitTheStaticHierarchie(HIE_tdstSuperObject *hSO);
void HIE_fn_vUpdateGlobalMatrix(HIE_tdstSuperObject *hSO);
void CAM_fn_vActualizeAViewport(ubiS32 lViewport);
void SECT_fn_vInitActivationSector(HIE_tdstSuperObject *hSO);
void *MC_fn_hGetFirstMainCharNode(void);
HIE_tdstSuperObject *MC_fn_hGetCharacterInMainCharacterNode(void *hNode);
ubiU8 SAI_fn_bInitAllWhen(ubiU16 uwWhen);
void *SAI_fn_p_vGetTableValuePointerOf(void *p_vData, ubiU16 uwFlags);
void fn_vInitAllObjectsWhenPlayerDead(void);
void IPT_fn_vActivateAllEntryElements(void);
void fn_vReinitTheMap(void);
void fn_vInitAllObjectsWhenMapJustLoaded(void);
void GLI_vInitWaterplaneModule(void);
void fn_vReputCharacterSuperObjectAtTheWorld(HIE_tdstSuperObject *hSO);
void *GAM_p_stGetBlockEventSlotMemory(ubiS32 lSlot);
void GAM_fn_vSaveBlockEventSlotMemory(void *p_stBlockEvent, ubiS32 lSlot);
ubiS32 SND_fn_s32SendRequestSound(R3_intptr_t lObject, R3_intptr_t lVoice, ubiS32 lType, void *uEvent, ubiS32 lPriority,
                                  void (*p_fnCallback)(ubiS32));
void GAM_MultiVP_fn_vInitMultiPlayerMode(void);
void IPO_fn_vLevelReInitRLI(void);
void CAM_fn_vAssignCameraToAViewport(ubiS32 lViewport, HIE_tdstSuperObject *hCamera);

char *fn_p_szGetLevelName(void);
ubiU8 fn_bLevelHasTransitionMemory(void);
ubiU8 fn_bLevelHadTransitionMemory(void);
void fn_vSetLevelHadTransitionMemory(ubiU8 bValue);
void fn_vSetLevelHasTransitionMemory(ubiU8 bValue);
void SCT_fn_vInitMaterialForGoThrough(void);
void SECT_fnvInitGlobalsForActivity(void);
void fn_vReInitAllMiscFlagForAlwaysActiveState(void);
void GAM_fn_vInitFamiliesToLoad(void);
void GAM_fn_vInitActorsToLoad(void);
ubiS16 fn_hGetGLDDevice(ubiU32 ulIndex);
ubiU8 GLD_bSetBackgroundColorForDevice(ubiS16 swDevice, ubiU32 ulColor);
void fn_vSetDisplayFlag(ubiU32 ulFlag, ubiU8 bValue);
void GLI_vComputeTexturesInChannel(ubiU8 ucChannel);
ubiU8 HMU_fn_ucGetTransition1NormalMemoryBlock(void);
ubiU8 HMU_fn_ucGetTransition2NormalMemoryBlock(void);
void fn_vSetLoadIsInProgress(ubiU8 bValue);
ubiU8 fn_bIsTransitionRunning(void);
void fn_vEndTransition(void);
void fn_vSaveDynSpoMatrix(void);
void CAM_fn_vInitCameras(void);
void GLI_fn_vSetLightMap(void *p_stTexture);
void PLD_fn_vReinitPositionOfFixCharacters(void);
void GAM_fn_vActualizeAllGameViewportSize(void);
void TXT_vInit(void);
void InitArrayOfDynamicFunction(void **a_p_fnFunctions);
void IPT_fn_vResetInputEntry(void);
void PLA_fn_vInitHeaps(void);
void SCT_fn_vInitMirrorFlagForAllSectors(HIE_tdstSuperObject *hSectorWorld);
void IPT_fn_vReadInput(ubiU32 ulTime);
void AGO_vInit(void);
void GLD_fn_vInitSmoothSynchro(void);
void GLI_fn_vHandleArrayOfGeometricAfterLoading(void);
void MEC_fn_vImposeActorMatrix(HIE_tdstSuperObject *hSO);
void GLI_fn_vCloseBigFileTextures(void);

void SND_fn_vKillAllObjectSound(void);
ubiU8 SAV2_fn_bSaveAllOnDisk(char *szName);
void SAV2_fn_vClearExistingSaveFileList(void);
void GLI_fn_vHandleArrayOfGeometricBeforeEnding(void);
void Toby_DestroyAll(void);
void SND_fn_vSetDopplerFactorSound(ubiS32 lFactor);
void fn_vDestructAllFatherSonLinks(void);
void fn_vKillAllAlways(void);
void SPO_ReinitSuperimposedArray(void);
void fn_vKillAllAlwaysModel(void);
void fn_vLastDesinitAlwaysStructure(void);
void CINE_fn_pResetCineList(void);
void PLD_fn_vUnLoadLevelFamilies(void);
void fn_vDesinitFamilyStructureForPriority(ubiU8 ucPriority);
ubiU8 fn_bDoTransition(void);
void fn_vDestroyAllHierarchy(HIE_tdstSuperObject *hRoot);
void CAM_fn_vInvalidateViewports(void);
HIE_tdstSuperObject *fn_h_SectInfoGetCurrentSector(tdstSectInfo *p_stSectInfo);
void fn_vRemoveObjectInSectorList(HIE_tdstSuperObject *hSO);
void fn_vRemoveCharactersFromTransitionSector(HIE_tdstSuperObject *hSector);
void fn_vPartiallyDestroyHierarchy(HIE_tdstSuperObject *hRoot);
void fn_vRemoveWorldSectInfo(void);
void fn_vLastDeinitMorphTaskList(void);
void fn_vReinitAnimsStackSizes(void);
void fn_vRemoveAllMicros(void);
void fn_vReputGameViewportCamera(void);
void GLI_fn_vFreeTextureForRendering(void);
void fn_vTakeControlOfLipChannel(tdstEngineObject *p_stObject, ubiU16 uwChannel);
void fn_vFreeLevelAllowedMemory(void);
void fn_vFreeTransitionAllocatedMemory(void);
void VID_fn_vPlayVideoIfAskedAfterLevel(void);

void fn_vInitTransitionHierarchy(void);
void fn_vBinary_LoadLevelFileAndSetEngineFields(void);
void fn_vBeginTransition(void);
void fn_vSetTransitionBloc(ubiS32 lBloc);
void PLD_fn_vLoadLevel(char *szLevelName);
void DEMO_fn_vLoadDemoIfNeeded(void);

#define M_stEngine GAM_g_stEngineStructure

/* Personnage principal (premier de la liste) | EN: Main character (first of the list) */
static HIE_tdstSuperObject *GAM_fn_hMainCharacter(void)
{
    return MC_fn_hGetCharacterInMainCharacterNode(MC_fn_hGetFirstMainCharNode());
}

/* 0x1a4940 — tableaux de géométrie des objets des familles : bTransition choisit les familles du bloc de
 * transition (premier objet de la famille) ; remplit aussi la radiosité des objets du bloc de transition
 * EN: geometry arrays of the objects of the families: bTransition chooses the families of the transition block
 * (first object of the family); also fills the radiosity of the objects of the transition block */
void fn_vInitArrayOfGeometricsForAllFamilies(ubiS32 bTransition)
{
    tdstFamilyList *p_stFamily;
    tdstFamilyList *p_stNextFamily;
    tdstObjectsTablesList *p_stTable;
    tdstObjectsTableElement *p_stElement;
    GEO_tdstGeometricObject *p_stObject;
    GEO_tdstGeometricObject **d_p_stTransitionObjects;
    void *p_stVisualSet;
    MTH_tdxReal xThreshold;
    ubiS32 lNbObjects = 0;
    ubiS32 lNbTransitionObjects;
    ubiS32 lI, lK;

    GAM_g_bGeometricsOfFamilies = 1;
    p_stFamily = M_stEngine.hFirstFamily;
    p_stNextFamily = p_stFamily != NULL ? p_stFamily->hNextBrother : NULL;
    while (p_stFamily != NULL) {
        lNbObjects = 0;
        GEO_vGetGeometricObjectsFromFamily(p_stFamily, NULL, GAM_g_a_hGeometricObjects, GAM_g_a_bGeometricInTransition,
                                           &lNbObjects, GAM_C_lMaxGeometrics);
        /* famille traitée si son premier objet est du bloc demandé
         * EN: family processed if its first object is from the requested block */
        if ((bTransition != 0) == (GAM_g_a_bGeometricInTransition[0] != 0)) {
            for (lI = 0; lI < lNbObjects; lI++)
                GAM_g_a_hGeometricRLI[lI] = NULL;
            for (p_stTable = p_stFamily->hFirstObjectsTable; p_stTable != NULL; p_stTable = p_stTable->hNextBrother) {
                for (lI = 0; lI < p_stTable->wNumberOfElement; lI++) {
                    p_stElement = &p_stTable->d_stObjectsTable[lI];
                    if (p_stElement->wTypeOfTarget != 0 && p_stElement->wTypeOfTarget != 4)
                        continue;
                    p_stVisualSet = PO_fn_hGetVisualSet(p_stElement->h_Target);
                    GLI_vGetVisualSetLOD(p_stVisualSet, 0, &xThreshold, &p_stObject);
                    /* recherche de l'objet parmi ceux du bloc de transition (sic : la première entrée est lue
                     * même si le bloc est vide)
                     * EN: search of the object among those of the transition block (sic: the first entry is read
                     * even if the block
                     * is empty) */
                    d_p_stTransitionObjects = GLI_g_d_p_stTransitionObjects;
                    lNbTransitionObjects = GLI_g_lNbTransitionObjects;
                    for (lK = 0; p_stObject != d_p_stTransitionObjects[lK] && (ubiU32)lK < (ubiU32)lNbTransitionObjects;
                         lK++)
                        ;
                    if ((ubiU32)lK != (ubiU32)lNbTransitionObjects)
                        GLI_g_d_p_vTransitionObjectsParams[lK] = GLI_hGetRLI(p_stVisualSet, 0);
                }
            }
            for (lI = 0; lI < lNbObjects; lI++) {
                /* le cinquième paramètre est l'appartenance du PREMIER objet (lue à chaque tour)
                 * EN: the fifth parameter is the membership of the FIRST object (read on each iteration) */
                GLI_fn_vPrepareInitArrayOfGeometrics(&GAM_g_a_hGeometricObjects[lI], &GAM_g_a_hGeometricRLI[lI],
                                                     &GAM_g_a_bGeometricInTransition[lI], 1,
                                                     GAM_g_a_bGeometricInTransition[0], 0);
                if (bTransition == GAM_g_a_bGeometricInTransition[lI])
                    GLI_fn_vInitGeometricObjectFromArray(GAM_g_a_hGeometricObjects[lI], GAM_g_a_hGeometricRLI[lI],
                                                         GAM_g_a_bGeometricInTransition[lI], 1);
                GLI_fn_vFinishInitArrayOfGeometrics();
            }
        }
        p_stFamily = p_stNextFamily;
        p_stNextFamily = p_stFamily != NULL ? p_stFamily->hNextBrother : NULL;
    }
}

/* 0x1a4710 — tableaux de géométrie des objets des secteurs, du bloc de transition (bTransition) ou du niveau ;
 * pour le niveau, les objets déformables (sinus de transparence ou déformation) ont chacun leur tableau
 * EN: geometry arrays of the objects of the sectors, of the transition block (bTransition) or of the level; for
 * the level, deformable objects (transparency sine or deformation) each have their own array */
void fn_vInitArrayOfGeometricsForAllSectors(ubiS32 bTransition)
{
    HIE_tdstSuperObject *hSector;
    GEO_tdstGeometricObject *p_stObject;
    ubiS32 lNbObjects = 0;
    ubiS32 lI;

    if (GAM_g_hSectorWorld == NULL)
        return;
    GAM_g_bGeometricsOfFamilies = 0;
    for (hSector = GAM_g_hSectorWorld->hFirstElement; hSector != NULL; hSector = hSector->hNextBrother)
        GEO_vGetGeometricObjectsFromSector(hSector, GAM_g_a_hGeometricObjects, GAM_g_a_hGeometricRLI,
                                           GAM_g_a_bGeometricInTransition, &lNbObjects, GAM_C_lMaxGeometrics);
    if (bTransition != 0) {
        GLI_fn_vPrepareInitArrayOfGeometrics(GAM_g_a_hGeometricObjects, GAM_g_a_hGeometricRLI,
                                             GAM_g_a_bGeometricInTransition, lNbObjects, 1, 0);
        for (lI = 0; lI < lNbObjects; lI++)
            if (GAM_g_a_bGeometricInTransition[lI] != 0)
                GLI_fn_vInitGeometricObjectFromArray(GAM_g_a_hGeometricObjects[lI], GAM_g_a_hGeometricRLI[lI],
                                                     GAM_g_a_bGeometricInTransition[lI], 0);
        return;
    }
    GLI_fn_vPrepareInitArrayOfGeometrics(GAM_g_a_hGeometricObjects, GAM_g_a_hGeometricRLI,
                                         GAM_g_a_bGeometricInTransition, lNbObjects, 0, 0);
    for (lI = 0; lI < lNbObjects; lI++) {
        if (GAM_g_a_bGeometricInTransition[lI] != 0)
            continue;
        p_stObject = GAM_g_a_hGeometricObjects[lI];
        if (p_stObject->bVT_Used_As_Sinus_Percent == 0 && p_stObject->bDeformable == 0)
            GLI_fn_vInitGeometricObjectFromArray(p_stObject, GAM_g_a_hGeometricRLI[lI],
                                                 GAM_g_a_bGeometricInTransition[lI], 0);
    }
    for (lI = 0; lI < lNbObjects; lI++) {
        if (GAM_g_a_bGeometricInTransition[lI] != 0)
            continue;
        p_stObject = GAM_g_a_hGeometricObjects[lI];
        if (p_stObject->bVT_Used_As_Sinus_Percent != 0 || p_stObject->bDeformable != 0) {
            GLI_fn_vPrepareInitArrayOfGeometrics(&GAM_g_a_hGeometricObjects[lI], &GAM_g_a_hGeometricRLI[lI],
                                                 &GAM_g_a_bGeometricInTransition[lI], 1, 0, 1);
            GLI_fn_vInitGeometricObjectFromArray(GAM_g_a_hGeometricObjects[lI], GAM_g_a_hGeometricRLI[lI],
                                                 GAM_g_a_bGeometricInTransition[lI], 0);
        }
    }
}

/* 0x1a4490 — reprise du niveau (au chargement et après la mort du joueur) : horloge, matrices des objets
 * dynamiques, fenêtres, activation des secteurs, réinitialisation des objets
 * EN: level restart (at loading and after player death): clock, matrices of the dynamic objects, viewports,
 * sector activation, object reinitialization */
void fn_vInitDeadLoop(void)
{
    GAM_tdstDynSpoMatrix *a_stDynSpo = (GAM_tdstDynSpoMatrix *)GAM_g_a_ucDynSpoMatrices;
    HIE_tdstSuperObject *hMainChar = NULL;
    ubiS32 lI;
    ubiU8 ucViewport;

    M_stEngine.ulTrameNumber = 0;
    M_stEngine.bEngineFrozen = 0;
    M_stEngine.ucCameraMode = 0;
    InitListOfCheapCharacterList();
    fn_vStartEngineClock();
    fn_vReinitTheStaticHierarchie(GAM_g_hSectorWorld);
    for (lI = 0; lI < GAM_C_lNbDynSpoMatrices; lI++)
        if (a_stDynSpo[lI].hSuperObject != NULL)
            R3_MemMove(a_stDynSpo[lI].hSuperObject->hLocalMatrix, &a_stDynSpo[lI].stLocalMatrix,
                       sizeof(MAT_tdstTransformation));
    for (lI = 0; lI < GAM_C_lNbDynSpoMatrices; lI++)
        if (a_stDynSpo[lI].hSuperObject != NULL)
            HIE_fn_vUpdateGlobalMatrix(a_stDynSpo[lI].hSuperObject);
    for (ucViewport = 0; ucViewport < GAM_C_lNbGameViewports; ucViewport++)
        CAM_fn_vActualizeAViewport(ucViewport);
    SECT_fn_vInitActivationSector(GAM_g_hActivationSectorWorld);

    if (M_stEngine.eEngineMode != GAM_C_ucEngineModeChangeLevel &&
        M_stEngine.eEngineMode != GAM_C_ucEngineModeEnterGame) {
        hMainChar = GAM_fn_hMainCharacter();
        if (M_hStdGame(hMainChar)->ucHitPoints != 0) {
            SAI_fn_bInitAllWhen(GAM_C_uwSaiWhenPlayerDead);
            fn_vInitAllObjectsWhenPlayerDead();
            IPT_fn_vActivateAllEntryElements();
        } else {
            fn_vReinitTheMap();
            fn_vInitAllObjectsWhenMapJustLoaded();
        }
        if (M_stEngine.bRestoreSavedMatrices != 0) {
            /* les matrices de départ du personnage et de la caméra remplacent celles enregistrées
             * EN: the start matrices of the character and camera replace the recorded ones */
            if (hMainChar != NULL)
                R3_MemMove(SAI_fn_p_vGetTableValuePointerOf(&M_hEngineObject(hMainChar)->h_3dData->stGLIObjectMatrix,
                                                            GAM_C_uwSaiWhenMatrix),
                           &M_stEngine.stMatrix620, sizeof(MAT_tdstTransformation));
            if (M_stEngine.hDebugCamera != NULL)
                R3_MemMove(SAI_fn_p_vGetTableValuePointerOf(
                               &M_hEngineObject(M_stEngine.hDebugCamera)->h_3dData->stGLIObjectMatrix,
                               GAM_C_uwSaiWhenMatrix),
                           &M_stEngine.stMatrix674, sizeof(MAT_tdstTransformation));
        }
        M_stEngine.bRestoreSavedMatrices = 0;
        GAM_g_a_hMainCharOldSector[0] = NULL;
        GAM_g_a_hMainCharOldSector[1] = NULL;
        GAM_g_a_hMainCharOldSector[2] = NULL;
        GAM_g_a_hMainCharOldSector[3] = NULL;
        SECT_g_cFogForced = 0;
        GLI_vInitWaterplaneModule();
    }
    fn_vReputCharacterSuperObjectAtTheWorld(GAM_fn_hMainCharacter());
    if (M_stEngine.eEngineMode == GAM_C_ucEngineModeDeadLoop && GAM_g_bAmbianceSoundActive != 0)
        SND_fn_s32SendRequestSound(-1, -1, SND_g_lObjectTypeAmbiance, GAM_p_stGetBlockEventSlotMemory(0), 0, NULL);
    GAM_MultiVP_fn_vInitMultiPlayerMode();
    IPO_fn_vLevelReInitRLI();
    CAM_fn_vAssignCameraToAViewport(GAM_C_lSuperimposedViewport, M_stEngine.hDebugCamera);
    if (GAM_g_stDeadLoopCallback.ulUnknown04 == 0)
        GAM_g_stDeadLoopCallback.p_fnCallback();
}

/* Mémoire de transition : textures calculées dans le bloc de la transition courante
 * EN: Transition memory: textures computed in the block of the current transition */
static void GAM_fn_vComputeTransitionTextures(void)
{
    if (fn_lGetTransitionBloc() == 1) {
        HMU_fn_vSetMemoriesInTransition2Mode();
        GLI_vComputeTexturesInChannel(HMU_fn_ucGetTransition2NormalMemoryBlock());
    } else {
        HMU_fn_vSetMemoriesInTransition1Mode();
        GLI_vComputeTexturesInChannel(HMU_fn_ucGetTransition1NormalMemoryBlock());
    }
    HMU_fn_vSetMemoriesInLevelMode();
}

/* 0x1a2d30 — initialisation d'un niveau : chargement, textures, objets, caméras, entrées, géométrie
 * EN: initialization of a level: loading, textures, objects, cameras, inputs, geometry */
void fn_vInitLevelLoop(void)
{
    char szEnter[1024];
    char szLeave[1024];

    sprintf(szEnter, "Enter function = fn_vInitLevelLoop (%s)", fn_p_szGetLevelName());
    fn_vSetLevelHadTransitionMemory(fn_bLevelHasTransitionMemory());
    fn_vSetLevelHasTransitionMemory(0);
    GAM_g_bInitLevelLoopInProgress = 1;
    InitListOfCheapCharacterList();
    SCT_fn_vInitMaterialForGoThrough();
    SECT_fnvInitGlobalsForActivity();
    fn_vBinary_LoadLevelFileAndSetEngineFields();
    fn_vReInitAllMiscFlagForAlwaysActiveState();
    GAM_fn_vInitFamiliesToLoad();
    GAM_fn_vInitActorsToLoad();
    AI_g_bFogSaved = 0;
    GLD_bSetBackgroundColorForDevice(fn_hGetGLDDevice(0), 0);
    GAM_g_ulUnknown20a7ec = 0;
    SCT_g_bOnlySpecialCharacters = 0;
    fn_vSetDisplayFlag(0, 1);
    if (!fn_bLevelHasTransitionMemory()) {
        GAM_g_a_hMainCharOldSector[0] = NULL;
        GAM_g_a_hMainCharOldSector[1] = NULL;
        GAM_g_a_hMainCharOldSector[2] = NULL;
        GAM_g_a_hMainCharOldSector[3] = NULL;
    }
    M_stEngine.stCameraList.hFirstElement = NULL;
    M_stEngine.stCameraList.hLastElement = NULL;
    M_stEngine.stCameraList.lNumberOfElements = 0;
    GLI_vComputeTexturesInChannel(HMU_fn_ucGetLevelNormalMemoryBlock());
    if (fn_bLevelHasTransitionMemory())
        GAM_fn_vComputeTransitionTextures();
    if (fn_bLevelHadTransitionMemory()) {
        /* le fil de transition doit avoir fini | EN: the transition thread must have finished */
        fn_vSetLoadIsInProgress(0);
        while (fn_bIsTransitionRunning())
            Sleep(0);
        fn_vEndTransition();
    }
    GAM_g_cMapNumberToShow = -1;
    fn_vSaveDynSpoMatrix();
    fn_vInitAllObjectsWhenMapJustLoaded();
    CAM_fn_vInitCameras();
    GLI_fn_vSetLightMap(GLI_g_p_stLightMapTexture);
    GAM_g_hActivationSectorWorld = GAM_g_hSectorWorld;
    PLD_fn_vReinitPositionOfFixCharacters();
    SAI_fn_bInitAllWhen(GAM_C_uwSaiWhenMapLoaded);
    fn_vInitDeadLoop();
    GAM_fn_vActualizeAllGameViewportSize();
    TXT_vInit();
    if ((M_stEngine.eEngineMode == GAM_C_ucEngineModeChangeLevel ||
         M_stEngine.eEngineMode == GAM_C_ucEngineModeEnterGame) &&
        GAM_g_bAmbianceSoundActive != 0) {
        GAM_fn_vSaveBlockEventSlotMemory(GAM_g_p_stAmbianceBlockEvent, 0);
        SND_fn_s32SendRequestSound(-1, -1, SND_g_lObjectTypeAmbiance, GAM_g_p_stAmbianceBlockEvent, 0, NULL);
    }
    InitArrayOfDynamicFunction(GAM_g_a_p_fnDynamicFunctions);
    IPT_fn_vResetInputEntry();
    PLA_fn_vInitHeaps();
    GAM_g_ulUnknown11f6c = 0;
    SECT_g_cFogForced = 0;
    GLI_vInitWaterplaneModule();
    SCT_fn_vInitMirrorFlagForAllSectors(GAM_g_hSectorWorld);
    IPT_fn_vActivateAllEntryElements();
    IPT_fn_vReadInput(M_stEngine.ulCurrentTimerCount);
    IPT_fn_vReadInput(M_stEngine.ulCurrentTimerCount);
    GAM_g_a_hMainCharOldSector[0] = NULL;
    GAM_g_a_hMainCharOldSector[1] = NULL;
    GAM_g_a_hMainCharOldSector[2] = NULL;
    GAM_g_a_hMainCharOldSector[3] = NULL;
    AGO_vInit();
    GAM_MultiVP_fn_vInitMultiPlayerMode();
    GLD_fn_vInitSmoothSynchro();
    GAM_g_bInitLevelLoopInProgress = 0;
    GAM_g_lFixClippingParam = -1;
    fn_vInitArrayOfGeometricsForAllFamilies(0);
    fn_vInitArrayOfGeometricsForAllSectors(0);
    fn_vInitArrayOfGeometricsForAllFamilies(1);
    fn_vInitArrayOfGeometricsForAllSectors(1);
    GAM_g_ucUnknown11ff4 = 0;
    GLI_fn_vHandleArrayOfGeometricAfterLoading();
    if (fn_bLevelHadTransitionMemory() && fn_bLevelHasTransitionMemory())
        MEC_fn_vImposeActorMatrix(GAM_fn_hMainCharacter());
    sprintf(szLeave, "Leave function = fn_vInitLevelLoop (%s)", fn_p_szGetLevelName());
    GLI_fn_vCloseBigFileTextures();
}

/* Détache le super-objet de son père et de ses frères (HIE_fn_vIsolate en ligne)
 * EN: Detaches the superobject from its father and brothers (HIE_fn_vIsolate inline) */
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
    hSO->hPrevBrother = NULL;
    hSO->hFather = NULL;
    hSO->hNextBrother = NULL;
}

/* 0x1a2980 — fin d'un niveau : sauvegarde demandée, sons, persos « always », familles, hiérarchie (détruite, ou
 * en partie seulement quand une transition garde des persos), listes du moteur, mémoire
 * EN: end of a level: requested save, sounds, "always" characters, families, hierarchy (destroyed, or only
 * partly when a transition keeps characters), engine lists, memory */
void fn_vDesInitLevelLoop(void)
{
    char szEnter[1024];
    char szLeave[1024];
    HIE_tdstSuperObject *hSO, *hNext;
    HIE_tdstSuperObject *hWorld;
    HIE_tdstSuperObject *hMainChar;
    ubiS32 lI;

    sprintf(szEnter, "Enter function = fn_vDesInitLevelLoop (%s)", fn_p_szGetLevelName());
    SND_fn_vKillAllObjectSound();
    if (GAM_g_szSaveRequestName[0] != 0) {
        SAV2_fn_bSaveAllOnDisk(GAM_g_szSaveRequestName);
        GAM_g_szSaveRequestName[0] = 0;
    }
    SAV2_fn_vClearExistingSaveFileList();
    GLI_fn_vHandleArrayOfGeometricBeforeEnding();
    Toby_DestroyAll();
    GLI_g_p_stRainMaterial = NULL;
    SND_fn_vSetDopplerFactorSound(0);
    fn_vDestructAllFatherSonLinks();
    fn_vKillAllAlways();
    AGO_vInit();
    if (!fn_bLevelHasTransitionMemory())
        fn_vStopEngineClock();
    SPO_ReinitSuperimposedArray();
    fn_vKillAllAlwaysModel();
    fn_vLastDesinitAlwaysStructure();
    CINE_fn_pResetCineList();
    PLD_fn_vUnLoadLevelFamilies();
    fn_vDesinitFamilyStructureForPriority(HMU_fn_ucGetLevelNormalMemoryBlock());

    if (!fn_bDoTransition()) {
        fn_vDestroyAllHierarchy(IPO_g_hRootSuperObject);
    } else {
        /* transition : les persos hors des secteurs de transition quittent leurs listes de secteur
         * EN: transition: characters outside the transition sectors leave their sector lists */
        CAM_fn_vInvalidateViewports();
        hSO = GAM_g_hDynamicWorld->hFirstElement;
        for (hNext = HIE_fn_hForceGetSuperObjectNextBrother(hSO); hSO != NULL;
             hSO = hNext, hNext = HIE_fn_hForceGetSuperObjectNextBrother(hNext))
            if (hSO->ulTypeOfLinkedObject == HIE_C_ulActor &&
                fn_h_SectInfoGetCurrentSector(M_hEngineObject(hSO)->h_SectInfo)->xTransition == 0)
                fn_vRemoveObjectInSectorList(hSO);
        fn_vRemoveCharactersFromTransitionSector(GAM_fn_hGetCurrentSector(M_stEngine.hDebugCamera));
        fn_vPartiallyDestroyHierarchy(IPO_g_hRootSuperObject);
        for (lI = 0; lI < GAM_g_lNbTransitionCharacters; lI++)
            HIE_fn_vIsolate(GAM_g_a_hTransitionCharacters[lI]);
        /* les persos de la transition sont remis en queue du monde dynamique
         * EN: the transition characters are put back at the tail of the dynamic world */
        for (lI = 0; lI < GAM_g_lNbTransitionCharacters; lI++) {
            hSO = GAM_g_a_hTransitionCharacters[lI];
            hWorld = GAM_g_hDynamicWorld;
            GAM_fn_vIsolateInline(hSO);
            hSO->hPrevBrother = hWorld->hLastElement;
            hSO->hFather = hWorld;
            if (hWorld->hFirstElement != NULL)
                hWorld->hLastElement->hNextBrother = hSO;
            else
                hWorld->hFirstElement = hSO;
            hWorld->hLastElement = hSO;
            hWorld->lNumberOfElements++;
        }
        /* matrices du personnage principal et de la caméra mises de côté
         * EN: matrices of the main character and camera set aside */
        hMainChar = GAM_fn_hMainCharacter();
        R3_MemMove(&GAM_g_stSavedMainCharGlobalMatrix, hMainChar->hGlobalMatrix, sizeof(MAT_tdstTransformation));
        R3_MemMove(&GAM_g_stSavedMainCharLocalMatrix, hMainChar->hLocalMatrix, sizeof(MAT_tdstTransformation));
        R3_MemMove(&GAM_g_stSavedCameraGlobalMatrix, M_stEngine.hDebugCamera->hGlobalMatrix,
                   sizeof(MAT_tdstTransformation));
        R3_MemMove(&GAM_g_stSavedCameraLocalMatrix, M_stEngine.hDebugCamera->hLocalMatrix,
                   sizeof(MAT_tdstTransformation));
        fn_vRemoveWorldSectInfo();
    }
    fn_vLastDeinitMorphTaskList();
    fn_vReinitAnimsStackSizes();
    GAM_g_hActivationSectorWorld = NULL;
    fn_vRemoveAllMicros();
    fn_vReputGameViewportCamera();
    GLI_fn_vFreeTextureForRendering();
    fn_vTakeControlOfLipChannel(NULL, 0);
    M_stEngine.stCameraList.hFirstElement = NULL;
    M_stEngine.stCameraList.hLastElement = NULL;
    M_stEngine.stCameraList.lNumberOfElements = 0;
    if (!fn_bLevelHasTransitionMemory()) {
        M_stEngine.a_pvList604[0] = NULL;
        M_stEngine.a_pvList604[1] = NULL;
        M_stEngine.a_pvList604[2] = NULL;
    }
    M_stEngine.hFirstAlwaysActiveCharacter = NULL;
    M_stEngine.hLastAlwaysActiveCharacter = NULL;
    M_stEngine.lNbAlwaysActiveCharacters = 0;
    fn_vFreeLevelAllowedMemory();
    if (fn_bLevelHasTransitionMemory() && !fn_bDoTransition())
        fn_vFreeTransitionAllocatedMemory();
    if (M_stEngine.eEngineMode == GAM_C_ucEngineModeEndLevel)
        VID_fn_vPlayVideoIfAskedAfterLevel();
    sprintf(szLeave, "Leave function = fn_vDesInitLevelLoop (%s)", fn_p_szGetLevelName());
}

/* 0x1a3050 — charge le niveau szLevelName en préservant des champs de la structure moteur (mode, noms des
 * niveaux, horloge, sémaphore, carte du monde, liste des niveaux, parties propres des fenêtres fixes)
 * EN: loads level szLevelName while preserving fields of the engine structure (mode, level names, clock,
 * semaphore, world map, level list, specific parts of the fixed viewports) */
void fn_vBinary_LoadLevelFileAndSetEngineFields(void)
{
    /* sic : l'original relit la partie propre de la fenêtre 4 (objets superposés) dans a_xSaved[4], qui n'est
     * écrite que s'il y a plus de 4 joueurs : lecture d'un emplacement de pile non initialisé (0 ici)
     * EN: sic: the original rereads the specific part of viewport 4 (overlaid objects) from a_xSaved[4], which is
     * only written if there are more than 4 players: read of an uninitialized stack slot (0 here) */
    MTH_tdxReal a_xSaved[GAM_C_lMaxViewport] = {0};
    ubiU8 a_ucSavedClock[0x70];
    char szFirstLevelName[1024];
    char szNextLevelName[1024];
    struct FIL_tdstFileNameList_ *p_stLevelList = M_stEngine.p_stLevelList;
    ubiU8 ucEngineMode = M_stEngine.eEngineMode;
    void *hDrawSemaphore;
    ubiS16 wEngineTimer;
    ubiU8 ucWorldMapValueA, ucWorldMapValueB;
    MTH_tdxReal xValue;
    ubiU8 ucI;

    strcpy(szFirstLevelName, M_stEngine.szFirstLevelName);
    strcpy(szNextLevelName, M_stEngine.szNextLevelName);
    hDrawSemaphore = M_stEngine.hDrawSemaphore;
    wEngineTimer = M_stEngine.wEngineTimer;
    ucWorldMapValueA = M_stEngine.ucWorldMapValueA;
    ucWorldMapValueB = M_stEngine.ucWorldMapValueB;
    for (ucI = 0; ucI < M_stEngine.ucNumberOfPlayers; ucI++)
        a_xSaved[ucI] = M_stEngine.a_stFixViewportAttributes[ucI].p_vSpecificToXD->xUnknown04;
    /* horloge et compteurs (de ulTrameNumber à ulTicksPerMilliSecond)
     * EN: clock and counters (from ulTrameNumber to ulTicksPerMilliSecond) */
    R3_MemMove(a_ucSavedClock, &M_stEngine.ulTrameNumber, sizeof(a_ucSavedClock));

    if (fn_bLevelHadTransitionMemory()) {
        fn_vInitTransitionHierarchy();
        fn_vBeginTransition();
    }
    if (fn_lGetTransitionBloc() == 1)
        fn_vSetTransitionBloc(2);
    else
        fn_vSetTransitionBloc(1);
    PLD_fn_vLoadLevel(M_stEngine.szLevelName);
    DEMO_fn_vLoadDemoIfNeeded();

    for (ucI = 0; ucI < M_stEngine.ucNumberOfPlayers; ucI++) {
        xValue = a_xSaved[ucI];
        M_stEngine.a_stFixViewportAttributes[ucI].p_vSpecificToXD->p_stCam =
            (GLD_tdstCamera_ *)M_stEngine.a_hFixViewportCamera[ucI];
        M_stEngine.a_stFixViewportAttributes[ucI].p_vSpecificToXD->xUnknown04 = xValue;
    }
    M_stEngine.a_stFixViewportAttributes[GAM_C_lSuperimposedViewport].p_vSpecificToXD->p_stCam =
        (GLD_tdstCamera_ *)M_stEngine.a_hFixViewportCamera[GAM_C_lSuperimposedViewport];
    M_stEngine.a_stFixViewportAttributes[GAM_C_lSuperimposedViewport].p_vSpecificToXD->xUnknown04 =
        a_xSaved[GAM_C_lSuperimposedViewport];
    strcpy(M_stEngine.szFirstLevelName, szFirstLevelName);
    strcpy(M_stEngine.szNextLevelName, szNextLevelName);
    M_stEngine.wEngineTimer = wEngineTimer;
    M_stEngine.ucWorldMapValueA = ucWorldMapValueA;
    M_stEngine.ucWorldMapValueB = ucWorldMapValueB;
    M_stEngine.hDrawSemaphore = hDrawSemaphore;
    R3_MemMove(&M_stEngine.ulTrameNumber, a_ucSavedClock, sizeof(a_ucSavedClock));
    M_stEngine.p_stLevelList = p_stLevelList;
    M_stEngine.eEngineMode = ucEngineMode;
}

/* ---- Choix de l'initialisation, hiérarchie de transition ----
 * EN: ---- Choice of initialization, transition hierarchy ---- */

#define GAM_C_ucEngineModeInitApplication 1
#define GAM_C_ucEngineModePlaying 9           /* mode après une initialisation (supposé)
                                               * EN: mode after an initialization (assumed) */
#define GAM_C_ucEngineModeRestart 10          /* repasse par la première initialisation (supposé)
                                               * EN: goes through the first initialization again (assumed) */
#define GAM_C_ucImportanceLimitDefault 10
#define GAM_C_ulFadeInFrames 4                /* paramètre de GLI_fn_vInitInstantFadeIn (supposé)
                                               * EN: parameter of GLI_fn_vInitInstantFadeIn (assumed) */
#define GAM_C_uwErmBadEngineMode 17           /* (supposé) */
#define GAM_C_uwErmCallerEngine 48

extern void (*GAM_g_p_fnEngineLoop)(ubiU8 ucParam);
extern void (*GAM_g_p_fnDisplayLoop)(ubiU8 ucParam);
extern char GAM_g_szLoadedFixPath[];
extern ubiU8 GAM_g_bFreezeEngineAtReinit;
extern ubiS32 GAM_g_lTransitionSectorValue;
extern ubiS32 AI_g_bGameDataPathSet;
extern char DPT_g_a_cDataPaths[];
extern HIE_tdstSuperObject *GAM_g_hInactiveDynamicWorld;
extern ubiS32 SND_g_lObjectTypeMusic;

void fn_vFirstInitEngine(void);
void fn_vFreeNextLevelName(void);
void fn_vChangeEngineMode(ubiU8 ucMode);
void fn_vInitGameLoop(void);
ubiU8 fn_bIsEngineInPause(void);
void fn_vEngine(ubiU8 ucParam);
void fn_vDisplayAll(ubiU8 ucParam);
/* 0x15f0c0 — affichage pendant la pause (GAM_g_p_fnDisplayLoop) : rien (vecteur données+0x6740)
 * EN: display during pause (GAM_g_p_fnDisplayLoop): nothing (vector data+0x6740) */
void fn_vEmptyFunction2(ubiU8 ucParam)
{
    (void)ucParam;
}
void fn_vValidateAllOption(void);
void fn_vSaveEngineClock(void);
void GLI_fn_vInitInstantFadeIn(ubiU32 ulFrames);
void SAV2_fn_vUpdateVibrations(void);
void VIG_fn_vCompleteProgressBar(void);
void SND_fn_vPurgeDataDirectory(void);
void fn_vInitSoundDirectories(void);
void IPT_fn_vDesinitInput(void);
void PLD_fn_vUnLoadFix(void);
void PLD_fn_vLoadFix(void);
void *fn_hGetBaseFrameWnd(void);
void *fn_hGetApplicationInstance(void);
void IPT_fn_vInitDevices(void *hInstance, void *hWnd, ubiS16 wParam);
void VIG_fn_vCloseBigFileVignette(void);
char *GAM_fn_p_szGetTexturesCntNameUsed(void);
char *GAM_fn_p_szGetVignettesCntNameUsed(void);
void GLI_fn_vOpenBigFileTextures(char *szName);
void VIG_fn_vOpenBigFileVignette(char *szName);
void VIG_fn_vFreeVignette(void);
void VIG_fn_vLoadVignetteInStructure(char *szName);
void VIG_fn_vDisplayVignette(ubiU8 bValue);
void Erm_fn_ClearLastError(ubiU32 ulChannel);
void Erm_fn_v_UpdateLastError(ubiU16 uwErrType, ubiU8 ucModuleId, ubiU32 ulErrNumber, ubiU16 uwMessage,
                              ubiS32 lDebugInfo, ubiU8 ucChannel, ubiU8 ucMessageType, char *p_szText);
extern ubiU8 GAM_g_ucModuleId;
void HIE_fn_vApplyFunctionOnHierarchy(HIE_tdstSuperObject *hSO, void (*p_fnFunction)(HIE_tdstSuperObject *));
void fn_vPlugMicroOnSO(HIE_tdstSuperObject *hSO);

/* Boucle du moteur et affichage (rien à afficher pendant la pause)
 * EN: Engine loop and display (nothing to display during pause) */
static void GAM_fn_vSetEngineLoops(void)
{
    GAM_g_p_fnEngineLoop = fn_vEngine;
    GAM_g_p_fnDisplayLoop = fn_bIsEngineInPause() ? fn_vEmptyFunction2 : fn_vDisplayAll;
}

/* 0x15ed60 — initialisation demandée par le mode du moteur (première, début de partie, changement de niveau,
 * reprise après la mort)
 * EN: initialization requested by the engine mode (first, start of game, level change, restart after death) */
void fn_vChooseTheGoodInit(void)
{
    char szFixPath[256];
    char szBigFile[256];

    M_stEngine.ucImportanceLimit = GAM_C_ucImportanceLimitDefault;
    switch (M_stEngine.eEngineMode) {
    case GAM_C_ucEngineModeRestart:
        M_stEngine.eEngineMode = GAM_C_ucEngineModeInitApplication;
        /* puis comme la première initialisation | EN: then like the first initialization */
    case GAM_C_ucEngineModeInitApplication:
        fn_vFirstInitEngine();
        fn_vFreeNextLevelName();
        fn_vChangeEngineMode(GAM_C_ucEngineModeEnterGame);
        /* puis comme le début de partie | EN: then like the start of game */
    case GAM_C_ucEngineModeEnterGame:
        GAM_fn_vActualizeAllGameViewportSize();
        fn_vInitGameLoop();
        GAM_fn_vSetEngineLoops();
        fn_vChangeEngineMode(GAM_C_ucEngineModePlaying);
        fn_vValidateAllOption();
        fn_vFreeNextLevelName();
        fn_vStartEngineClock();
        if (GAM_g_bFreezeEngineAtReinit != 0) {
            fn_vSaveEngineClock();
            M_stEngine.bEngineFrozen = 1;
        }
        GLI_fn_vInitInstantFadeIn(GAM_C_ulFadeInFrames);
        SAV2_fn_vUpdateVibrations();
        VIG_fn_vCompleteProgressBar();
        break;
    case GAM_C_ucEngineModeChangeLevel:
        if (AI_g_bGameDataPathSet != 0) {
            /* un script a changé le chemin des données : nouvelle partie fixe si ce n'est plus la même
             * EN: a script changed the data path: new fix if it is no longer the same */
            AI_g_bGameDataPathSet = 0;
            sprintf(szFixPath, "%sBIN/fix.lvl", DPT_g_a_cDataPaths);
            if (stricmp(GAM_g_szLoadedFixPath, szFixPath) != 0) {
                void *hWnd;

                SND_fn_vPurgeDataDirectory();
                fn_vInitSoundDirectories();
                IPT_fn_vDesinitInput();
                PLD_fn_vUnLoadFix();
                PLD_fn_vLoadFix();
                hWnd = fn_hGetBaseFrameWnd();
                IPT_fn_vInitDevices(fn_hGetApplicationInstance(), hWnd, 0);
                GLI_fn_vCloseBigFileTextures();
                VIG_fn_vCloseBigFileVignette();
                sprintf(szBigFile, "%sBIN\\%s", DPT_g_a_cDataPaths, GAM_fn_p_szGetTexturesCntNameUsed());
                GLI_fn_vOpenBigFileTextures(szBigFile);
                sprintf(szBigFile, "%sBIN\\%s", DPT_g_a_cDataPaths, GAM_fn_p_szGetVignettesCntNameUsed());
                VIG_fn_vOpenBigFileVignette(szBigFile);
                VIG_fn_vFreeVignette();
                VIG_fn_vLoadVignetteInStructure("UbiSoft.bmp");
                VIG_fn_vDisplayVignette(1);
            }
        }
        GAM_fn_vSetEngineLoops();
        fn_vInitLevelLoop();
        fn_vChangeEngineMode(GAM_C_ucEngineModePlaying);
        fn_vValidateAllOption();
        GLI_fn_vInitInstantFadeIn(GAM_C_ulFadeInFrames);
        VIG_fn_vCompleteProgressBar();
        break;
    case GAM_C_ucEngineModeDeadLoop:
        fn_vInitDeadLoop();
        fn_vValidateAllOption();
        fn_vChangeEngineMode(GAM_C_ucEngineModePlaying);
        GLI_fn_vInitInstantFadeIn(GAM_C_ulFadeInFrames);
        break;
    default:
        Erm_fn_ClearLastError(0);
        Erm_fn_v_UpdateLastError(GAM_C_uwErmCallerEngine, GAM_g_ucModuleId, 0, GAM_C_uwErmBadEngineMode, -1, 255, 255,
                                 NULL);
        break;
    }
}

/* Détache hSO (en ligne) et l'ajoute en dernier fils de hFather
 * EN: Detaches hSO (inline) and adds it as the last child of hFather */
static void GAM_fn_vMoveToTail(HIE_tdstSuperObject *hFather, HIE_tdstSuperObject *hSO)
{
    GAM_fn_vIsolateInline(hSO);
    hSO->hPrevBrother = hFather->hLastElement;
    hSO->hFather = hFather;
    if (hFather->hFirstElement != NULL)
        hFather->hLastElement->hNextBrother = hSO;
    else
        hFather->hFirstElement = hSO;
    hFather->hLastElement = hSO;
    hFather->lNumberOfElements++;
}

/* 0x1a5fe0 — hiérarchie pendant le chargement d'une transition : la racine ne garde que les mondes dynamique et
 * inactif et le secteur courant de la caméra ; micros branchés, musique de la transition lancée
 * EN: hierarchy during the loading of a transition: the root only keeps the dynamic and inactive worlds and the
 * current sector of the camera; microphones plugged in, transition music started */
void fn_vInitTransitionHierarchy(void)
{
    HIE_tdstSuperObject *hSector = GAM_fn_hGetCurrentSector(M_stEngine.hDebugCamera);
    SECT_tdstSector *p_stSector = SECT_M_Sector(hSector);

    GAM_g_lTransitionSectorValue = p_stSector->lTransitionValue;
    p_stSector->stCollisionInteractions.lNumberOfElements = 0;
    p_stSector->lNbGraphicInteraction = 0;
    p_stSector->stActivityInteractions.lNumberOfElements = 0;
    HIE_fn_vApplyFunctionOnHierarchy(GAM_g_hDynamicWorld, fn_vPlugMicroOnSO);
    SND_fn_s32SendRequestSound(-1, -1, SND_g_lObjectTypeMusic, p_stSector->hMusicEvent, 0, NULL);
    IPO_g_hRootSuperObject->hFirstElement = NULL;
    IPO_g_hRootSuperObject->hLastElement = NULL;
    IPO_g_hRootSuperObject->lNumberOfElements = 0;
    GAM_fn_vMoveToTail(IPO_g_hRootSuperObject, GAM_g_hDynamicWorld);
    GAM_fn_vMoveToTail(IPO_g_hRootSuperObject, GAM_g_hInactiveDynamicWorld);
    GAM_fn_vMoveToTail(IPO_g_hRootSuperObject, hSector);
}

/* 0x1af730 — lecture du fichier .ini du premier niveau (dialogue de choix du niveau de l'éditeur, LevelDlg.c) :
 * vide dans la version Mac (appelée par PLD_fn_vLoadFix)
 * EN: reading of the .ini file of the first level (level selection dialog of the editor, LevelDlg.c): empty in
 * the Mac version (called by PLD_fn_vLoadFix) */
void fnv_GetFirstLevelIniFile(void)
{
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
extern char r3n_fn_vEmptyFunction2[] __asm__(R3_ASM_NAME("fn_vEmptyFunction2"));
extern char r3n_fn_vInitDeadLoop[] __asm__(R3_ASM_NAME("fn_vInitDeadLoop"));
ubiS32 GAM_g_a_bGeometricInTransition[GAM_C_lMaxGeometrics];   /* données+0x24d7b8 */
GEO_tdstGeometricObject *GAM_g_a_hGeometricObjects[GAM_C_lMaxGeometrics];   /* données+0x24e7b8 */
void *GAM_g_a_hGeometricRLI[GAM_C_lMaxGeometrics];   /* données+0x24dfb8 */
HIE_tdstSuperObject *GAM_g_a_hTransitionCharacters[GAM_C_lMaxTransitionCharacters];   /* données+0x1f59f0 */
void *GAM_g_a_p_fnDynamicFunctions[2];   /* données+0x278cf8 */
ubiU8 GAM_g_bAmbianceSoundActive;   /* données+0x255731 */
ubiU8 GAM_g_bGeometricsOfFamilies;   /* données+0x24d7b4 */
ubiU8 GAM_g_bInitLevelLoopInProgress;   /* données+0x255a3e */
HIE_tdstSuperObject *GAM_g_hActivationSectorWorld;   /* données+0x255734 */
ubiS32 GAM_g_lNbTransitionCharacters;   /* données+0x1f5a68 */
ubiS32 GAM_g_lTransitionSectorValue;   /* données+0x255a38 */
void (*GAM_g_p_fnDisplayLoop)(ubiU8 ucParam) = (void *)r3n_fn_vEmptyFunction2;   /* données+0x10f00 */
void (*GAM_g_p_fnEngineLoop)(ubiU8 ucParam) = (void *)r3n_fn_vEmptyFunction2;   /* données+0x10efc */
void *GAM_g_p_stAmbianceBlockEvent;   /* données+0x278bc0 */
GAM_tdstCallbackBlock GAM_g_stDeadLoopCallback = {0xd4f70933u, 0x4u, 0x84u, (void *)r3n_fn_vInitDeadLoop};   /* données+0x11f70 */
MAT_tdstTransformation GAM_g_stSavedCameraGlobalMatrix;   /* données+0x25593c */
MAT_tdstTransformation GAM_g_stSavedCameraLocalMatrix;   /* données+0x2558e8 */
MAT_tdstTransformation GAM_g_stSavedMainCharGlobalMatrix;   /* données+0x2559e4 */
MAT_tdstTransformation GAM_g_stSavedMainCharLocalMatrix;   /* données+0x255990 */
char GAM_g_szLoadedFixPath[256];   /* données+0x1f65b0 */
ubiU8 GAM_g_ucUnknown11ff4 = 0x1u;   /* données+0x11ff4 */
ubiU32 GAM_g_ulUnknown11f6c = 0x1u;   /* données+0x11f6c */
ubiU32 GAM_g_ulUnknown20a7ec;   /* données+0x20a7ec */
GEO_tdstGeometricObject **GLI_g_d_p_stTransitionObjects;   /* données+0x19b670 */
void **GLI_g_d_p_vTransitionObjectsParams;   /* données+0x19b668 */
ubiS32 GLI_g_lNbTransitionObjects;   /* données+0x19b66c */
#endif /* R3_NATIVE */
