/*
 * reinit_v7.c — réinitialisation de la carte (après la mort du joueur ou le rechargement du niveau) : sons, micros,
 * objets, hiérarchie statique, matrices des objets dynamiques, graphes, fenêtres, horloge, caméras.
 * EN: reinit_v7.c — reinitialization of the map (after the player's death or a level reload): sounds, microphones,
 * objects, static hierarchy, matrices of the dynamic objects, graphs, windows, clock, cameras.
 */
#include "ai_engine.h"
#include "../platform/r3_port.h"

#define C_lNbDynSpoMatrices 300
#define C_ucNbGameViewports 4
#define C_uwSaiInitWhenReinitMap 16           /* SAI_fn_bInitAllWhen : valeurs à restaurer quand la carte est
                                                 réinitialisée (supposé)
                                                 EN: SAI_fn_bInitAllWhen: values to restore when the map is
                                                 reinitialized (assumed) */
#define C_lFadeInFrames 4                     /* GLI_fn_vInitInstantFadeIn (supposé)
                                               * EN: GLI_fn_vInitInstantFadeIn (assumed) */
#define C_ucNbMainCharOldSectors 4

/* Matrice locale d'un objet dynamique mise de côté (même disposition que GAM_tdstDynSpoMatrix de src/mat/mat.c,
 * privée à ce fichier-là : à réunir)
 * EN: Local matrix of a dynamic object set aside (same layout as GAM_tdstDynSpoMatrix of src/mat/mat.c,
 * private to that file: to be merged) */
typedef struct GAM_tdstDynSpoMatrixV7 {
    HIE_tdstSuperObject *hSuperObject;        /* +0x00 */
    MAT_tdstTransformation stMatrix;          /* +0x04 */
} GAM_tdstDynSpoMatrixV7;

typedef struct _SND_tdstBlockEvent _SND_tdstBlockEvent;

extern ubiU8 GAM_g_bDebugCameraActive;
extern GAM_tdstDynSpoMatrixV7 GAM_g_a_ucDynSpoMatrices[C_lNbDynSpoMatrices];
extern _SND_tdstBlockEvent *GAM_g_p_stAmbianceBlockEvent;
extern ubiU8 GAM_g_bAmbianceSoundActive;
extern ubiU8 GAM_g_bFreezeEngineAtReinit;
extern HIE_tdstSuperObject *GAM_g_hActivationSectorWorld;
extern HIE_tdstSuperObject *GAM_g_hSectorWorld;
extern HIE_tdstSuperObject *GAM_g_a_hMainCharOldSector[C_ucNbMainCharOldSectors];
extern ubiS32 SND_g_lObjectTypeVoice;
extern ubiS32 SND_g_lObjectTypeAmbiance;
extern ubiS8 SECT_g_cFogForced;
extern ubiS32 AI_g_lLoopDepth;

ubiS16 fn_hGetGLDDevice(ubiU32 ulIndex);
ACP_tdxBool GLD_bSetBackgroundColorForDevice(ubiS16 hDev, ubiU32 ulColor);
ACP_tdxBool GLD_bClearViewportWithChoice(ubiS16 hDev, ubiS16 hVp, ubiS16 wChoice);
void InitListOfCheapCharacterList(void);
void SND_fn_vKillAllObjectTypeSound(ubiS32 lTypeId);
void SND_fn_vKillAllObjectSound(void);
void fn_vRemoveAllMicros(void);
void fn_vKillAllAlways(void);
void fn_vDestructAllFatherSonLinks(void);
ACP_tdxBool SAI_fn_bInitAllWhen(ubiU16 uwWhen);
void fn_vForceReinitAllObjects(void);
void fn_vReinitTheStaticHierarchie(HIE_tdstSuperObject *hSO);
void WPG_fn_vReinitAllGraphs(void);
void CAM_fn_vActualizeAViewport(ubiS32 lViewport);
void GLI_vInitWaterplaneModule(void);
void GAM_fn_vSaveBlockEventSlotMemory(_SND_tdstBlockEvent *p_stBlockEvent, ubiS32 lSlot);
ubiS32 SND_fn_s32SendRequestSound(R3_intptr_t lObject, R3_intptr_t lVoice, ubiS32 lType, void *p_vEvent, ubiS32 lPriority,
                                  void (*p_fnCallback)(ubiS32));
void MOR_fn_vRemoveAllMorphedObjects(void);
void SPO_ReinitSuperimposedArray(void);
void IPT_fn_vActivateAllEntryElements(void);
void TFMT_vInitTextAfficheStructure(void);
void fn_vStartEngineClock(void);
void fn_vSaveEngineClock(void);
void SECT_fn_vInitActivationSector(HIE_tdstSuperObject *hSectorWorld);
void CAM_fn_vAssignCameraToAViewport(ubiS32 lViewport, HIE_tdstSuperObject *hCamera);
void fn_vReInitAllDynamicAlwaysActiveState(void);
void IPO_fn_vLevelReInitRLI(void);
void GLI_fn_vInitInstantFadeIn(ubiU32 ulFrames);

/* 0x1a41c0 — remet la carte dans son état initial (mort du joueur, nouveau départ du niveau)
 * EN: puts the map back in its initial state (player death, new start of the level) */
void fn_vReinitTheMap(void)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    ubiS32 lI;
    ubiU8 ucViewport;

    GLD_bSetBackgroundColorForDevice(fn_hGetGLDDevice(0), 0);
    InitListOfCheapCharacterList();
    SND_fn_vKillAllObjectTypeSound(SND_g_lObjectTypeVoice);
    SND_fn_vKillAllObjectSound();
    fn_vRemoveAllMicros();
    MAT_fn_vSetIdentity(&p_stEngine->stMatrix620);
    MAT_fn_vSetIdentity(&p_stEngine->stMatrix674);
    p_stEngine->bRestoreSavedMatrices = 0;
    fn_vKillAllAlways();
    fn_vDestructAllFatherSonLinks();
    SAI_fn_bInitAllWhen(C_uwSaiInitWhenReinitMap);
    fn_vForceReinitAllObjects();
    fn_vReinitTheStaticHierarchie(GAM_g_hSectorWorld);

    /* matrices locales des objets dynamiques remises à leur valeur mise de côté, puis matrices globales
     * EN: local matrices of the dynamic objects reset to their set-aside value, then global matrices */
    for (lI = 0; lI < C_lNbDynSpoMatrices; lI++)
        if (GAM_g_a_ucDynSpoMatrices[lI].hSuperObject != NULL)
            R3_MemMove(GAM_g_a_ucDynSpoMatrices[lI].hSuperObject->hLocalMatrix, &GAM_g_a_ucDynSpoMatrices[lI].stMatrix,
                       sizeof(MAT_tdstTransformation));
    for (lI = 0; lI < C_lNbDynSpoMatrices; lI++)
        if (GAM_g_a_ucDynSpoMatrices[lI].hSuperObject != NULL)
            HIE_fn_vUpdateGlobalMatrix(GAM_g_a_ucDynSpoMatrices[lI].hSuperObject);

    WPG_fn_vReinitAllGraphs();
    for (ucViewport = 0; ucViewport < C_ucNbGameViewports; ucViewport++)
        CAM_fn_vActualizeAViewport(ucViewport);
    GLI_vInitWaterplaneModule();
    if (GAM_g_bAmbianceSoundActive) {
        GAM_fn_vSaveBlockEventSlotMemory(GAM_g_p_stAmbianceBlockEvent, 0);
        SND_fn_s32SendRequestSound(-1, -1, SND_g_lObjectTypeAmbiance, GAM_g_p_stAmbianceBlockEvent, 0,
                                   NULL);
    }
    MOR_fn_vRemoveAllMorphedObjects();
    SECT_g_cFogForced = 0;
    SPO_ReinitSuperimposedArray();
    for (lI = 0; lI < C_ucNbMainCharOldSectors; lI++)
        GAM_g_a_hMainCharOldSector[lI] = NULL;
    AI_g_lLoopDepth = 0;
    IPT_fn_vActivateAllEntryElements();
    TFMT_vInitTextAfficheStructure();
    AGO_vInit();
    for (ucViewport = 0; ucViewport < C_ucNbGameViewports; ucViewport++)
        GLD_bClearViewportWithChoice(p_stEngine->swDisplayDevice, p_stEngine->a_swViewport[ucViewport], 1);
    fn_vStartEngineClock();
    if (GAM_g_bFreezeEngineAtReinit) {
        fn_vSaveEngineClock();
        p_stEngine->bEngineFrozen = 1;
    }
    SECT_fn_vInitActivationSector(GAM_g_hActivationSectorWorld);
    if (GAM_g_bDebugCameraActive) {
        GAM_g_bDebugCameraActive = 0;
        CAM_fn_vAssignCameraToAViewport(0, p_stEngine->hMainCamera);
        CAM_fn_vAssignCameraToAViewport(1, p_stEngine->hDebugCamera);
        p_stEngine->hDebugCamera = p_stEngine->hMainCamera;
    }
    fn_vReInitAllDynamicAlwaysActiveState();
    IPO_fn_vLevelReInitRLI();
    GLI_fn_vInitInstantFadeIn(C_lFadeInFrames);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiS32 AI_g_lLoopDepth;   /* données+0x16bb2c */
ubiU8 GAM_g_bFreezeEngineAtReinit;   /* données+0x255730 */
#endif /* R3_NATIVE */
