/*
 * gam_engine_loop.c — module GAM (vague 7) : trame du moteur (fn_vEngine), touches spéciales de mise au point.
 * Globales : src/gam/globals.tsv.
 * EN: gam_engine_loop.c — GAM module (wave 7): engine frame (fn_vEngine), special debug keys.
 * Globals: src/gam/globals.tsv.
 */
#include "gam.h"
#include "../platform/r3_port.h"
#include "../mat/mat.h"
#include "../cam/cam_types.h"
#include "../dnm/dnm_types.h"
#include "../cine/cine.h"

#define GAM_C_uwEngineModeDemo 2              /* CAM_g_uwEngineMode : démo (caméras non traitées)
                                               * EN: CAM_g_uwEngineMode: demo (cameras not processed) */
#define GAM_C_ulFlagSectorTest 0x20           /* ulFlags du super-objet : posé, pas de test de changement de secteur
                                                 (supposé)
                                                 EN: ulFlags of the superobject: set, no sector change test (assumed) */
#define GAM_C_uwDNMFlagNoSectorTest 0x40      /* uwDNMFlags (+0x70) de la caméra de travail : elle prend le secteur
                                               * de l'acteur visé (lhz 112 en 0x1ad33c)
                                               * EN: uwDNMFlags (+0x70) of the working camera: it takes the sector of
                                               * the aimed actor (lhz 112 at 0x1ad33c) */
#define GAM_C_ulDynamicsFlag2 0x02            /* bit testé à +0x08 et +0x0c de la mécanique (supposé)
                                               * EN: bit tested at +0x08 and +0x0c of the mechanics (assumed) */
#define GAM_C_ucCameraModeFollow 1            /* ucCameraMode (supposé) | EN: ucCameraMode (assumed) */

/* Liste des cinématiques et mécanique : les vraies structures (src/cine/cine.h, src/dnm/dnm_types.h). Les vues
 * partielles d'avant (bourrage de 0x0c octets, puis 0x08 et 0x1c4) n'avaient les bons décalages qu'en 32 bits : en natif,
 * la matrice de caméra et le super-objet de la cinématique étaient lus 8 octets trop tôt (caméra toujours « imposée »,
 * figée à l'écran-titre). Matrice imposée à la caméra active : stChannelMatrix ; une échelle X négative demande un
 * miroir. hCameraActor non nul : cinématique en cours (caméra imposée). Mécanique : bit 2 de ulFlags et ulEndFlags,
 * m_cCollideCounter nul : changement de secteur testé (supposé).
 *
 * EN: Cinematic list and mechanics: the real structures (src/cine/cine.h, src/dnm/dnm_types.h). The earlier
 * partial views (padding of 0x0c bytes, then 0x08 and 0x1c4) only had the right offsets in 32-bit: in the
 * native port, the camera matrix and the superobject of the cinematic were read 8 bytes too early (camera
 * always "forced", frozen on the title screen). Matrix forced on the active camera: stChannelMatrix; a
 * negative X scale requests a mirror. hCameraActor non-null: cinematic in progress (camera forced). Mechanics:
 * bit 2 of ulFlags and ulEndFlags, m_cCollideCounter zero: sector change tested (assumed). */

extern tdstEngineStructure GAM_g_stEngineStructure;
extern HIE_tdstSuperObject *GAM_g_hDynamicWorld;
extern ubiU16 CAM_g_uwEngineMode;
extern ubiU8 COL_g_bNoCollisionForCameras;
extern ubiS8 GAM_g_cMapNumberToShow;
extern ubiU8 GAM_g_ucNbBinarizedLevels;
extern char GAM_g_a_szBinarizedLevelNames[][C_lLevelNameLength];
extern ubiU8 GAM_g_bDebugCameraActive;
/* globales nommées par ce fichier | EN: globals named by this file */
extern ubiU8 GAM_g_bDebugCameraSwapped;
extern char GAM_g_szTypedKeys[256];
extern void *GAM_g_a_hDebugInputEntries[64];
extern ubiU8 GAM_g_ucUnknown24c464;
extern ubiU8 GAM_g_ucUnknown16fbb8;
extern ubiU8 GAM_g_ucUnknown16fbb9;
extern ubiU8 GAM_g_ucUnknown255cd8;
extern ubiU8 GAM_g_ucUnknown255cdb;

void GAM_fn_vInitTableOfMovedOnes(void);
void SND_fn_vSynchroSound(void);
ubiU8 fn_bIsEngineInPause(void);
void HIE_fn_vInvalidateAllGlobalMatrices(void);
void *MC_fn_hGetFirstMainCharNode(void);
HIE_tdstSuperObject *MC_fn_hGetNewMainCharacter(void *hNode);
HIE_tdstSuperObject *MC_fn_hGetCharacterInMainCharacterNode(void *hNode);
void MC_fn_vSetCharacterInMainCharacterNode(void *hNode, HIE_tdstSuperObject *hCharacter);
void MC_fn_vSetNewMainCharacter(void *hNode, HIE_tdstSuperObject *hCharacter);
void GAM_fn_vUpdateDynamicHierarchy_New(void);
ubiU8 fn_bIsTransitionInProgress(void);
void fn_vKillAllAlwaysInNonActiveSectors(void);
void fn_vClearUnusedAlwaysInDemoMode(void);
void HIE_fn_vInitMatrixStack(void);
ubiU8 DEMO_fn_bUpdateDynamicHierarchy(void);
HIE_tdstSuperObject *CAM_fn_hGetActiveCamera(ubiS32 lViewport);
HIE_tdstSuperObject *CAM_fn_hCineInfoGetSuperObjectTargeted(tdstInternalStructurCineinfo *p_stInternal);
void fn_vTreatDynamicHierarchyOfPlatForms(HIE_tdstSuperObject *hSO);
void fn_vTreatDynamicHierarchy(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hTargeted, MTH3D_tdstVector *p_stPos);
void MAT_fn_vCompose(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stA, MAT_tdstTransformation *p_stB);
ubiU8 CAM_fn_bSuperObjectIsACamera(HIE_tdstSuperObject *hSO);
HIE_tdstSuperObject *fn_h_SectInfoGetCurrentSector(tdstSectInfo *p_stSectInfo);
void fn_vSectInfoSetCurrentSector(tdstSectInfo *p_stSectInfo, HIE_tdstSuperObject *hSector);
void fn_vInsertObjectInSectorList(HIE_tdstSuperObject *hSector, HIE_tdstSuperObject *hSO);
DNM_stDynamics *fn_p_stDynamGetDynamics(tdstDynam *p_stDynam);
void GAM_fn_vSectInfoTestChangeSectorForCharacter(HIE_tdstSuperObject *hSO);
void CAM_fn_vCameraManagement(void);
void GLI_vRefreshAllCyclingTextures(MTH_tdxReal xDeltaTime);

ubiU8 IPT_fn_ucScanForAnASCIIKey(void);
ubiU8 CAM_fn_bGetMirrorFlag(tdstCineinfo *p_stCineInfo);
void CAM_fn_vSetMirrorFlag(tdstCineinfo *p_stCineInfo, ubiU8 bOn);
ubiU8 IPT_fn_bIsJustValidated(void *hEntry);
void fn_vSaveEngineClock(void);
void fn_vLoadEngineClock(void);
void fn_vGetAndSaveSnapShotOfScreenAsBMP(void);
void fn_vFillLevelNameArrayWithBinarizedLevels(void);
void SND_fn_vKillAllObjectSound(void);
void GAM_fn_vAskToChangeLevel(char *szLevelName, ubiU8 bSaveGame);
HIE_tdstSuperObject *fn_hGetDebugCamera(ubiS32 lIndex);
void CAM_fn_vAssignCameraToAViewport(ubiS32 lViewport, HIE_tdstSuperObject *hCamera);

#define M_stEngine GAM_g_stEngineStructure

/* Miroir : rotation d'un demi-tour autour de Z (type 5, échelle 1)
 * EN: Mirror: half-turn rotation around Z (type 5, scale 1) */
static const MAT_tdstTransformation GAM_c_stMirrorMatrix = {
    5,
    {{-1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, -1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}},
    {1.0f, 1.0f, 1.0f, 0.0f},
};

/* Cinématique en cours qui impose sa matrice à la caméra active ?
 * EN: Cinematic in progress that forces its matrix on the active camera? */
static ubiU8 GAM_fn_bCineCameraImposed(void)
{
    CINE_tdstCineList_ *p_stCineList = M_stEngine.p_stCineList;

    return (p_stCineList != NULL ? p_stCineList->hCameraActor : NULL) != NULL;
}

/* Caméra hCamera placée par la cinématique ; une échelle X négative est prise pour une focale (en valeur
 * absolue) et remise à 1
 * EN: Camera hCamera placed by the cinematic; a negative X scale is taken as a focal length (in absolute value)
 * and reset to 1 */
static void GAM_fn_vImposeCineCamera(HIE_tdstSuperObject *hCamera)
{
    MAT_tdstTransformation stMirror;
    MTH_tdxReal xScale = M_stEngine.p_stCineList->stChannelMatrix.stScaleVector.xX;
    tdstCineinfo *p_stCineinfo = M_hEngineObject(hCamera)->h_Cineinfo;
    ubiS32 lI;

    /* copie mot à mot de la matrice constante (pas d'appel à memcpy : l'original copie en ligne)
     * EN: word-for-word copy of the constant matrix (no call to memcpy: the original copies inline) */
    for (lI = 0; lI < (ubiS32)(sizeof(MAT_tdstTransformation) / sizeof(ubiU32)); lI++)
        ((ubiU32 *)&stMirror)[lI] = ((const ubiU32 *)&GAM_c_stMirrorMatrix)[lI];
    if (xScale < 0.0f) {
        xScale = -xScale;
        p_stCineinfo->hCurrent->xFocal = xScale;
        p_stCineinfo->hWork->xFocal = xScale;
        M_stEngine.p_stCineList->stChannelMatrix.stScaleVector.xX = 1.0f;
    }
    MAT_fn_vCompose((MAT_tdstTransformation *)hCamera->hGlobalMatrix,
                    &M_stEngine.p_stCineList->stChannelMatrix, &stMirror);
}

/* La caméra doit-elle tester son changement de secteur (pas de mécanique, ou mécanique qui le permet) ?
 * EN: Must the camera test its sector change (no mechanics, or mechanics that allows it)? */
static ubiU8 GAM_fn_bCameraTestsSector(HIE_tdstSuperObject *hCamera)
{
    DNM_stDynamics *p_stDynamics;

    if (M_hEngineObject(hCamera)->h_Dynam == NULL)
        return 1;
    p_stDynamics = fn_p_stDynamGetDynamics(M_hEngineObject(hCamera)->h_Dynam);
    if (p_stDynamics == NULL)
        return 1;
    if (!(p_stDynamics->ulEndFlags & GAM_C_ulDynamicsFlag2) || !(p_stDynamics->ulFlags & GAM_C_ulDynamicsFlag2))
        return 1;
    return p_stDynamics->m_cCollideCounter == 0;
}

/* 0x1ad110 — une trame du moteur : personnage principal, hiérarchie dynamique, caméras, textures animées ; en pause,
 * seule la caméra imposée par une cinématique est replacée
 * EN: one engine frame: main character, dynamic hierarchy, cameras, animated textures; when paused, only the
 * camera forced by a cinematic is repositioned */
void fn_vEngine(ubiU8 ucParam)
{
    HIE_tdstSuperObject *hCamera;
    HIE_tdstSuperObject *hTargeted;
    HIE_tdstSuperObject *hNewMainChar;
    HIE_tdstSuperObject *hMainChar;
    tdstEngineObject *p_stCamObject;

    GAM_fn_vInitTableOfMovedOnes();
    R3_PROF_BEGIN(SON);
    SND_fn_vSynchroSound();
    R3_PROF_END(SON);
    if (fn_bIsEngineInPause()) {
        hCamera = CAM_fn_hGetActiveCamera(0);
        if (hCamera != NULL && GAM_fn_bCineCameraImposed())
            GAM_fn_vImposeCineCamera(hCamera);
        return;
    }

    HIE_fn_vInvalidateAllGlobalMatrices();
    if (MC_fn_hGetNewMainCharacter(MC_fn_hGetFirstMainCharNode()) != NULL) {
        hNewMainChar = MC_fn_hGetNewMainCharacter(MC_fn_hGetFirstMainCharNode());
        MC_fn_vSetCharacterInMainCharacterNode(MC_fn_hGetFirstMainCharNode(), hNewMainChar);
        MC_fn_vSetNewMainCharacter(MC_fn_hGetFirstMainCharNode(), NULL);
    }
    R3_PROF_BEGIN(HIER_DYN);
    GAM_fn_vUpdateDynamicHierarchy_New();
    R3_PROF_END(HIER_DYN);
    if (CAM_g_uwEngineMode == GAM_C_uwEngineModeDemo)
        fn_vClearUnusedAlwaysInDemoMode();
    else if (!fn_bIsTransitionInProgress())
        fn_vKillAllAlwaysInNonActiveSectors();
    HIE_fn_vInitMatrixStack();

    if (CAM_g_uwEngineMode == GAM_C_uwEngineModeDemo) {
        if (!DEMO_fn_bUpdateDynamicHierarchy())
            return;
    } else {
        hCamera = CAM_fn_hGetActiveCamera(0);
        hTargeted = CAM_fn_hCineInfoGetSuperObjectTargeted(M_hEngineObject(hCamera)->h_Cineinfo->hCurrent);
        R3_PROF_BEGIN(ACTEURS);
        fn_vTreatDynamicHierarchyOfPlatForms(GAM_g_hDynamicWorld);
        fn_vTreatDynamicHierarchy(GAM_g_hDynamicWorld, hTargeted,
                                  (MTH3D_tdstVector *)&((MAT_tdstTransformation *)hTargeted->hGlobalMatrix)
                                      ->stTransformMatrix.stCol_3);
        R3_PROF_END(ACTEURS);
        if (hCamera != NULL && GAM_fn_bCineCameraImposed()) {
            GAM_fn_vImposeCineCamera(hCamera);
            if (COL_g_bNoCollisionForCameras != 0 && CAM_fn_bSuperObjectIsACamera(hCamera)) {
                /* caméra sans collision : elle prend le secteur du personnage principal
                 * EN: camera without collision: it takes the sector of the main character */
                hMainChar = MC_fn_hGetCharacterInMainCharacterNode(MC_fn_hGetFirstMainCharNode());
                p_stCamObject = M_hEngineObject(hCamera);
                fn_vSectInfoSetCurrentSector(p_stCamObject->h_SectInfo,
                                             fn_h_SectInfoGetCurrentSector(M_hEngineObject(hMainChar)->h_SectInfo));
                fn_vInsertObjectInSectorList(fn_h_SectInfoGetCurrentSector(M_hEngineObject(hCamera)->h_SectInfo),
                                             hCamera);
            } else if (!(hCamera->ulFlags & GAM_C_ulFlagSectorTest) &&
                       (!CAM_fn_bSuperObjectIsACamera(hCamera) ||
                        M_stEngine.ucCameraMode != GAM_C_ucCameraModeFollow ||
                        !(M_hEngineObject(hCamera)->h_Cineinfo->hWork->uwDNMFlags & GAM_C_uwDNMFlagNoSectorTest))) {
                ubiU8 bTest = GAM_fn_bCameraTestsSector(hCamera);

                if (!fn_bIsTransitionInProgress() && bTest)
                    GAM_fn_vSectInfoTestChangeSectorForCharacter(hCamera);
            }
        }
    }
    R3_PROF_BEGIN(CAMERAS);
    if (!GAM_fn_bCineCameraImposed())
        CAM_fn_vCameraManagement();
    R3_PROF_END(CAMERAS);
    GLI_vRefreshAllCyclingTextures((MTH_tdxReal)M_stEngine.ulDeltaTimerCount);
}

/* Entrées de mise au point (indices dans GAM_g_a_hDebugInputEntries ; rôles d'après le code)
 * EN: Debug inputs (indices in GAM_g_a_hDebugInputEntries; roles from the code) */
#define GAM_C_lEntryScreenShot 0
#define GAM_C_lEntryMapMenu 15
#define GAM_C_lEntryMapNext 16
#define GAM_C_lEntryMapPrevious 17
#define GAM_C_lEntryMapValidate 18
#define GAM_C_lEntryMapCancel 19
#define GAM_C_lEntryDebugCamera 58

static ubiU8 GAM_fn_bEntryJustValidated(ubiS32 lEntry)
{
    return (ubiU8)IPT_fn_bIsJustValidated(GAM_g_a_hDebugInputEntries[lEntry]) == 1;
}

/* 0x1af120 — touches spéciales : « reverse » tapé au clavier inverse le miroir de toutes les caméras ; capture
 * d'écran ; menu de choix de carte ; caméras de mise au point
 * EN: special keys: "reverse" typed on the keyboard inverts the mirror of all cameras; screen capture; map
 * selection menu; debug cameras */
void fn_vAnalyse3DOSSpecialInputActions(void)
{
    ubiS8 cKey = (ubiS8)IPT_fn_ucScanForAnASCIIKey();
    tdstNodeCamera *p_stNode;
    HIE_tdstSuperObject *hMainCamera;
    HIE_tdstSuperObject *hCamera;
    ubiU8 ucNext;

    if (cKey != 0) {
        /* dernières touches, la plus récente en tête : « reverse » se lit à l'envers
         * EN: last keys, most recent first: "reverse" reads backwards */
        R3_MemMove(GAM_g_szTypedKeys + 1, GAM_g_szTypedKeys, 255);
        GAM_g_szTypedKeys[0] = cKey;
        if (strncmp(GAM_g_szTypedKeys, "esrever", 7) == 0) {
            ubiU8 bMirror = CAM_fn_bGetMirrorFlag(M_hEngineObject(M_stEngine.stCameraList.hFirstElement->hCamera)
                                                      ->h_Cineinfo) ? 0 : 1;

            for (p_stNode = M_stEngine.stCameraList.hFirstElement; p_stNode != NULL; p_stNode = p_stNode->hNextBrother)
                CAM_fn_vSetMirrorFlag(M_hEngineObject(p_stNode->hCamera)->h_Cineinfo, bMirror);
        }
    }
    if (GAM_fn_bEntryJustValidated(GAM_C_lEntryScreenShot)) {
        fn_vSaveEngineClock();
        fn_vGetAndSaveSnapShotOfScreenAsBMP();
        fn_vLoadEngineClock();
    }
    if (GAM_fn_bEntryJustValidated(GAM_C_lEntryMapMenu)) {
        fn_vFillLevelNameArrayWithBinarizedLevels();
        if (GAM_g_cMapNumberToShow >= 0)
            GAM_g_cMapNumberToShow = -1;
        else if (M_stEngine.ucNbLevelNames > 1)
            GAM_g_cMapNumberToShow = 0;
    }
    if (GAM_g_cMapNumberToShow > -1) {
        if (GAM_fn_bEntryJustValidated(GAM_C_lEntryMapNext))
            GAM_g_cMapNumberToShow = (ubiS8)((GAM_g_cMapNumberToShow + 1) % (ubiS32)GAM_g_ucNbBinarizedLevels);
        if (GAM_fn_bEntryJustValidated(GAM_C_lEntryMapPrevious))
            GAM_g_cMapNumberToShow = (ubiS8)((GAM_g_cMapNumberToShow + (GAM_g_ucNbBinarizedLevels - 1)) %
                                             (ubiS32)GAM_g_ucNbBinarizedLevels);
        if (GAM_fn_bEntryJustValidated(GAM_C_lEntryMapValidate)) {
            GAM_g_ucUnknown24c464 = 0;
            GAM_g_ucUnknown16fbb8 = 0;
            if (M_stEngine.a_szLevelName[GAM_g_cMapNumberToShow][0] != 0) {
                SND_fn_vKillAllObjectSound();
                GAM_g_ucUnknown255cdb = 0;
                GAM_g_ucUnknown255cd8 = 0;
                GAM_g_ucUnknown16fbb9 = 0;
                GAM_fn_vAskToChangeLevel(GAM_g_a_szBinarizedLevelNames[GAM_g_cMapNumberToShow], 1);
            }
        }
        if (GAM_fn_bEntryJustValidated(GAM_C_lEntryMapCancel))
            GAM_g_cMapNumberToShow = -1;
    }
    if (GAM_fn_bEntryJustValidated(GAM_C_lEntryDebugCamera) && (hMainCamera = M_stEngine.hMainCamera) != NULL) {
        if (GAM_g_bDebugCameraActive != 0 && GAM_g_bDebugCameraSwapped == 0) {
            M_stEngine.hDebugCamera = hMainCamera;
            GAM_g_bDebugCameraSwapped = 1;
            return;
        }
        /* caméra de mise au point suivante, puis retour à la caméra principale
         * EN: next debug camera, then return to the main camera */
        ucNext = (ubiU8)(GAM_g_bDebugCameraActive + 1);
        GAM_g_bDebugCameraActive = ucNext;
        if ((ubiS32)ucNext < M_stEngine.stCameraList.lNumberOfElements) {
            GAM_g_bDebugCameraSwapped = 0;
            hCamera = fn_hGetDebugCamera(ucNext);
            if (hCamera != NULL) {
                CAM_fn_vAssignCameraToAViewport(0, hCamera);
                if (GAM_g_bDebugCameraActive == 1) {
                    CAM_fn_vAssignCameraToAViewport(1, M_stEngine.hDebugCamera);
                    M_stEngine.hMainCamera = M_stEngine.hDebugCamera;
                }
                M_stEngine.hDebugCamera = fn_hGetDebugCamera(GAM_g_bDebugCameraActive);
            } else {
                GAM_g_bDebugCameraActive = 0;
            }
        } else {
            M_stEngine.hDebugCamera = hMainCamera;
            CAM_fn_vAssignCameraToAViewport(0, hMainCamera);
            GAM_g_bDebugCameraActive = 0;
        }
    }
}

/* ---- Changement de niveau ou de sous-carte demandé ---- | EN: ---- Requested level or submap change ---- */

#define GAM_C_ucEngineModeEndLevel 6          /* changement de niveau (supposé, comme src/ai_fn1)
                                               * EN: level change (assumed, like src/ai_fn1) */
#define GAM_C_uwErmBadSubMapNumber 24         /* (supposé) */
#define GAM_C_uwErmCallerEngine 48
#define GAM_C_ulObjectInitLoadSavedGame 3
#define GAM_C_uwSaiWhenMatrix 50

extern ubiS32 GAM_g_bReInitDynamicActorsAtChange;
extern ubiU8 GAM_g_ucModuleId;

void fn_vSetDoTransition(ubiU8 bValue);
void fn_vReInitAllDynamicActors(void);
void fn_vChangeEngineMode(ubiU8 ucMode);
void Erm_fn_ClearLastError(ubiU32 ulChannel);
void Erm_fn_v_UpdateLastError(ubiU16 uwErrType, ubiU8 ucModuleId, ubiU32 ulErrNumber, ubiU16 uwMessage,
                              ubiS32 lDebugInfo, ubiU8 ucChannel, ubiU8 ucMessageType, char *p_szText);
void *GAM_fn_hGetSubMapPosition(ubiS32 lMap, ubiS32 lSubMap);
void *SAI_fn_p_vGetTableValuePointerOf(void *p_vData, ubiU16 uwFlags);
void fn_vInitOneObject(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void HIE_fn_vComputeNewRelativeMatrix(HIE_tdstSuperObject *hSO);
void MEC_fn_vImposeActorMatrix(HIE_tdstSuperObject *hSO);
void CAM_fn_vUpdateTargetPosition(tdstCineinfo *p_stCineinfo);
void fn_vInitAveragePositionDatasIfNecessary(tdstCineinfo *p_stCineinfo);
void MAT_fn_vApplyOnVertex(MTH3D_tdstVector *p_stDst, MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stSrc);
void CAM_fn_vForceCameraPos(HIE_tdstSuperObject *hCamera, MTH3D_tdstVector *p_stPos);
void CAM_fn_vForceCameraTgt(HIE_tdstSuperObject *hCamera, MTH3D_tdstVector *p_stTarget, MTH3D_tdstVector *p_stUp);
void CAM_fn_vForceBestPosition(HIE_tdstSuperObject *hCamera);
void fn_vInitObjectsWhenPlayerChangeSector(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hNewSector,
                                           HIE_tdstSuperObject *hOldSector);
void fn_vSetLevelName(char *szName);

/* sic : le contrôle du numéro ne peut jamais échouer (« inférieur à '0' ET supérieur à '9' » ; il fallait sans
 * doute OU) : l'erreur n'est jamais signalée
 * EN: sic: the number check can never fail ("less than '0' AND greater than '9'"; OR was probably needed): the
 * error is never reported */
static void GAM_fn_vCheckSubMapNumber(char cFirst)
{
    if (cFirst < '0' && cFirst > '9' && cFirst != '+' && cFirst != '-') {
        Erm_fn_ClearLastError(0);
        Erm_fn_v_UpdateLastError(GAM_C_uwErmCallerEngine, GAM_g_ucModuleId, 0, GAM_C_uwErmBadSubMapNumber, -1, 255,
                                 255, NULL);
    }
}

/* Détache hSO et l'insère en tête (bHead) ou en queue des fils de hFather
 * EN: Detaches hSO and inserts it at the head (bHead) or tail of the children of hFather */
static void GAM_fn_vMoveUnderFather(HIE_tdstSuperObject *hFather, HIE_tdstSuperObject *hSO, ubiU8 bHead)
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
    if (bHead) {
        hSO->hNextBrother = hFather->hFirstElement;
        hSO->hFather = hFather;
        if (hFather->hLastElement != NULL)
            hFather->hFirstElement->hPrevBrother = hSO;
        else
            hFather->hLastElement = hSO;
        hFather->hFirstElement = hSO;
    } else {
        hSO->hPrevBrother = hFather->hLastElement;
        hSO->hFather = hFather;
        if (hFather->hFirstElement != NULL)
            hFather->hLastElement->hNextBrother = hSO;
        else
            hFather->hFirstElement = hSO;
        hFather->hLastElement = hSO;
    }
    hFather->lNumberOfElements++;
}

/* 0x1973c0 — demande d'aller au niveau szLevelName ; « niveau$sous-carte[$position] » dans le niveau courant
 * déplace seulement le personnage principal (et les caméras) à la position de la sous-carte
 * EN: request to go to level szLevelName; "level$submap[$position]" within the current level only moves the main
 * character (and the cameras) to the submap position */
void GAM_fn_vAskToChangeLevel(char *szLevelName, ubiU8 bSaveGame)
{
    char szName[120];
    char *p_cSubMap;
    char *p_cPosition;
    ubiS32 lSubMap;
    ubiS32 lPosition;
    HIE_tdstSuperObject *hMainChar;
    HIE_tdstSuperObject *hOldSector;
    HIE_tdstSuperObject *hCamera;
    MAT_tdstTransformation *p_stMatrix;
    ubiU32 *p_ulPosition;
    ubiS32 lI;
    ubiU8 ucViewport;
    MTH3D_tdstVector stVertex;
    MTH3D_tdstVector stUp;

    SND_fn_vKillAllObjectSound();
    fn_vSetDoTransition(0);
    if (GAM_g_bReInitDynamicActorsAtChange != 0) {
        fn_vReInitAllDynamicActors();
        GAM_g_bReInitDynamicActorsAtChange = 0;
    }
    strcpy(szName, szLevelName);
    p_cSubMap = strchr(szName, '$');
    if (p_cSubMap == NULL) {
        strcpy(M_stEngine.szNextLevelName, szLevelName);
        fn_vChangeEngineMode(GAM_C_ucEngineModeEndLevel);
        return;
    }
    *p_cSubMap++ = 0;
    if (stricmp(szName, M_stEngine.szLevelName) != 0) {
        strcpy(M_stEngine.szNextLevelName, szLevelName);
        fn_vChangeEngineMode(GAM_C_ucEngineModeEndLevel);
        return;
    }
    GAM_fn_vCheckSubMapNumber(*p_cSubMap);
    lSubMap = (ubiS32)strtoul(p_cSubMap, NULL, 10);
    if (lSubMap == (ubiS32)((ubiU32)M_stEngine.lSubMapNumber >> 16))
        return;
    hMainChar = MC_fn_hGetCharacterInMainCharacterNode(MC_fn_hGetFirstMainCharNode());
    p_cPosition = strchr(p_cSubMap + 1, '$');
    if (p_cPosition == NULL) {
        lPosition = 0;
    } else {
        GAM_fn_vCheckSubMapNumber(p_cPosition[1]);
        lPosition = (ubiS32)strtoul(p_cPosition + 1, NULL, 10);
    }
    p_ulPosition = GAM_fn_hGetSubMapPosition(lSubMap, lPosition);
    if (p_ulPosition == NULL)
        return;

    /* le personnage principal prend la matrice de la position
     * EN: the main character takes the matrix of the position */
    p_stMatrix = (MAT_tdstTransformation *)hMainChar->hGlobalMatrix;
    hOldSector = M_hEngineObject(hMainChar)->h_SectInfo->hCurrentSector;
    for (lI = 0; lI < (ubiS32)(sizeof(MAT_tdstTransformation) / sizeof(ubiU32)); lI++)
        ((ubiU32 *)p_stMatrix)[lI] = p_ulPosition[lI];
    if (hMainChar->hFather != GAM_g_hDynamicWorld)
        GAM_fn_vMoveUnderFather(GAM_g_hDynamicWorld, hMainChar, M_hStdGame(hMainChar)->ucPlatFormType != 0);
    R3_MemMove(SAI_fn_p_vGetTableValuePointerOf(&M_hEngineObject(hMainChar)->h_3dData->stGLIObjectMatrix,
                                                GAM_C_uwSaiWhenMatrix),
               p_stMatrix, sizeof(MAT_tdstTransformation));
    fn_vInitOneObject(M_hEngineObject(hMainChar), GAM_C_ulObjectInitLoadSavedGame);
    HIE_fn_vComputeNewRelativeMatrix(hMainChar);
    MEC_fn_vImposeActorMatrix(hMainChar);
    /* caméras des joueurs replacées derrière le personnage | EN: player cameras repositioned behind the character */
    for (ucViewport = 0; ucViewport < M_stEngine.ucNumberOfPlayers; ucViewport++) {
        hCamera = CAM_fn_hGetActiveCamera(ucViewport);
        CAM_fn_vUpdateTargetPosition(M_hEngineObject(hCamera)->h_Cineinfo);
        fn_vInitAveragePositionDatasIfNecessary(M_hEngineObject(hCamera)->h_Cineinfo);
        stVertex.xY = 2.0f;
        stVertex.xX = 0.0f;
        stVertex.xZ = 2.0f;
        MAT_fn_vApplyOnVertex(&stVertex, p_stMatrix, &stVertex);
        CAM_fn_vForceCameraPos(hCamera, &stVertex);
        stUp.xX = 0.0f;
        stUp.xY = 0.0f;
        stUp.xZ = 1.0f;
        CAM_fn_vForceCameraTgt(hCamera, (MTH3D_tdstVector *)&p_stMatrix->stTransformMatrix.stCol_3, &stUp);
        CAM_fn_vForceBestPosition(hCamera);
    }
    if (M_hEngineObject(hMainChar)->h_SectInfo->hCurrentSector != hOldSector) {
        fn_vInitObjectsWhenPlayerChangeSector(hMainChar, M_hEngineObject(hMainChar)->h_SectInfo->hCurrentSector,
                                              hOldSector);
        fn_vSetLevelName(szLevelName);
    }
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
void *GAM_g_a_hDebugInputEntries[64];   /* données+0x278bf0 */
ubiU8 GAM_g_bDebugCameraActive;   /* données+0x255cda */
ubiU8 GAM_g_bDebugCameraSwapped;   /* données+0x255cd9 */
ubiS32 GAM_g_bReInitDynamicActorsAtChange;   /* données+0x16ba64 */
ubiS8 GAM_g_cMapNumberToShow;   /* données+0x278be8 */
tdstEngineStructure GAM_g_stEngineStructure;   /* données+0x275558 */
char GAM_g_szTypedKeys[256];   /* données+0x255bc8 */
ubiU8 GAM_g_ucModuleId = 0xffu;   /* données+0x133c2 */
ubiU8 GAM_g_ucUnknown16fbb8;   /* données+0x16fbb8 */
ubiU8 GAM_g_ucUnknown16fbb9;   /* données+0x16fbb9 */
ubiU8 GAM_g_ucUnknown24c464;   /* données+0x24c464 */
ubiU8 GAM_g_ucUnknown255cd8;   /* données+0x255cd8 */
ubiU8 GAM_g_ucUnknown255cdb;   /* données+0x255cdb */
#endif /* R3_NATIVE */
