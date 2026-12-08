/*
 * ai_engine.h — fonctions du moteur de jeu côté personnages, appelées par l'IA (fonctions sans préfixe) :
 * ensembles de collision et zones (ZDx), persos toujours actifs (« always »), capacités, points de vie, états,
 * micros, lumières et sons des personnages, chemins (MSWay), indicateurs du moteur, scores de Rayman 3.
 *
 * Types partagés : objet moteur et blocs (src/gam/gam_object.h), structure moteur (src/gam/gam_engine_struct.h),
 * ensemble de collision et zones (src/cs/cs_types.h), mécanique (src/dnm/dnm_types.h). Ci-dessous, les types
 * propres à ce lot (tables d'animation A3D…), d'après les accès du code.
 */
#ifndef R3_AI_ENGINE_H
#define R3_AI_ENGINE_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../hie/hie.h"
#include "../mat/mat.h"
#include "../col/col.h"
#include "../mec/mec.h"
#include "../wp/wp.h"
#include "../tmr/tmr.h"
#include "../sect/sect.h"
#include "../geo/geo.h"
#include "../gam/gam_object.h"
#include "../cam/cam_types.h"
#include "../cs/cs_types.h"
#include "../gam/gam_engine_struct.h"

/* ======================================================================================================
 * Objet moteur d'un personnage et ses blocs : types dans src/gam/gam_object.h
 * ====================================================================================================== */

/* Bits de tdstStandardGame.ucMiscFlags */
#define C_ucMiscFlag_ZdeInClashTest 0x04       /* zones ZDE testées contre les autres persos (supposé) */
#define C_ucMiscFlag_AlwaysObject 0x10         /* objet « always » (généré) */
#define C_ucMiscFlag_AlwaysActive 0x40         /* dans la liste des persos toujours actifs */

#define C_lNbCustomValues 2

/* ======================================================================================================
 * Animations 3D (tables chargées par PLA/PLD ; vues d'après le code)
 * ====================================================================================================== */

/* Entrée de la table A3D (60 octets ; vue partielle) */
typedef struct tdstA3dGeneral {
    ubiU8 aUnknown00[0x1c];
    ubiU16 uwStartFrame;                      /* +0x1c première trame (supposé) */
    ubiU8 aUnknown1e[0x34 - 0x1e];
    ubiU16 uwFirstFrame;                      /* +0x34 indice de la première trame dans A3D_g_p_stFrames */
    ubiU8 aUnknown36[0x3c - 0x36];
} tdstA3dGeneral;
R3_CHECK_OFFSET(tdstA3dGeneral, uwFirstFrame, 0x34);
_Static_assert(sizeof(tdstA3dGeneral) == 60, "tdstA3dGeneral");

/* Entrée de la table des animations intermédiaires (16 octets ; vue partielle) */
typedef struct tdstA3dTransition {
    ubiU8 aUnknown00[6];
    ubiU16 uwFrameInNextAnim;                 /* +0x06 */
    ubiU8 aUnknown08[8];
} tdstA3dTransition;
_Static_assert(sizeof(tdstA3dTransition) == 16, "tdstA3dTransition");

/* Trame d'une animation (14 octets) */
typedef struct tdstA3dFrame {
    ubiU16 uwAngularSpeed;                    /* +0x00 quaternion de vitesse angulaire (0xFFFF : aucun) */
    ubiU16 uwLinearSpeed;                     /* +0x02 vecteur de vitesse linéaire (0xFFFF : aucun) */
    ubiU16 uwNbHierarchies;                   /* +0x04 couples de la hiérarchie */
    ubiU16 uwFirstHierarchy;                  /* +0x06 */
    ubiU8 aUnknown08[6];
} tdstA3dFrame;
_Static_assert(sizeof(tdstA3dFrame) == 14, "tdstA3dFrame");

typedef struct tdstA3dHierarchy {
    ubiU16 uwChild;
    ubiU16 uwFather;
} tdstA3dHierarchy;

typedef struct tdstA3dQuaternion {
    ubiS16 a_wValues[4];
} tdstA3dQuaternion;

/* ======================================================================================================
 * Menu 2D (M2D)
 * ====================================================================================================== */
#define M2D_C_lNbEntriesMax 50

/* Page du menu (2672 octets ; vue partielle) */
typedef struct tdstMenuPage {
    ubiU8 aUnknown000[4];
    ubiS32 lPageType;                         /* +0x04 */
    ubiU8 aUnknown008[0x9fe - 0x8];
    signed char a_cGrayed[M2D_C_lNbEntriesMax]; /* +0x9fe ligne grisée (non sélectionnable) */
    signed char a_cValues[M2D_C_lNbEntriesMax]; /* +0xa30 valeur de la ligne (choix courant) */
    ubiU8 aPadA62[2];
    ubiU32 ulNbLines;                         /* +0xa64 lignes affichées */
    ubiU32 ulNbEntries;                       /* +0xa68 lignes de la page (au-delà de ulNbLines : défilement) */
    ubiU32 ulFirstEntry;                      /* +0xa6c première ligne affichée (défilement) */
} tdstMenuPage;
R3_CHECK_OFFSET(tdstMenuPage, a_cValues, 0xa30);
R3_CHECK_OFFSET(tdstMenuPage, ulFirstEntry, 0xa6c);
_Static_assert(sizeof(tdstMenuPage) == 2672, "tdstMenuPage");

extern tdstMenuPage M2D_g_a_stPages[];

/* Nom d'une photo (52 octets) ; le même tableau sert aussi au nom du joueur (champ +8, supposé) */
typedef struct tdstSnapShotName {
    ubiU8 aUnknown00[8];
    char szShortName[8];                      /* +0x08 */
    char szFileName[36];                      /* +0x10 */
} tdstSnapShotName;
_Static_assert(sizeof(tdstSnapShotName) == 52, "tdstSnapShotName");

extern tdstSnapShotName GAM_g_a_stSnapShotNames[];

/* ======================================================================================================
 * Divers
 * ====================================================================================================== */

typedef void *(*tdfnDynamicFunction)(void *p_stDynamics, HIE_tdstSuperObject *hSO, void *p_stParsingDatas,
                                     void *p_vParam, MTH_tdxReal xParam);

/* Structure moteur (GAM_g_stEngineStructure) : src/gam/gam_engine_struct.h */
extern tdstAlways GAM_g_stAlways;

/* ======================================================================================================
 * Fonctions d'autres modules (recompilées ou non)
 * ====================================================================================================== */
ubiS16 GLI_xGetLightState(GLI_tdstLight *p_stLight, ubiS32 *p_lOnOff);
void GLI_xSetLightState(GLI_tdstLight *p_stLight, ubiS32 lOnOff);
void GLI_vSetLightType(GLI_tdstLight *p_stLight, ubiU16 uwType);
void GLI_vSetLightNearFar(GLI_tdstLight *p_stLight, MTH_tdxReal xNear, MTH_tdxReal xFar);
void SND_fn_vResetLastMarker(void);
void Erm_fn_ClearLastError(ubiU32 ulChannel);
extern ubiU8 GAM_g_ucModuleId;
void VIG_fn_vFreeVignette(void);
void VIG_fn_vLoadVignetteInStructure(char *p_szName);
void TXT_fn_vLoadInit(void);
void AGO_vInit(void);
HIE_tdstSuperObject *fn_h_SectInfoGetCurrentSector(void *hSectInfo);
void *CS_fn_hGetZdxList(ubiU8 ucType, HIE_tdstSuperObject *hCharacter); /* tdstZdxList* */
ubiU32 CS_fn_ulGetPrivilegedActivationZoneInCollSet(ubiU8 ucType, tdstCollSet *p_stCollSet);
ubiU32 CS_fn_eGetPrivilegedActivationZone(ubiU8 ucType, tdstCollSet *p_stCollSet, ubiS16 wZone);
void *PO_fn_hGetCollideSet(void *hPO);
COL_tdstCollideObject *PCS_fn_hGetZdeGeoObjOfPhysicalCollSet(void *p_stPCS);
COL_tdstCollideObject *PCS_fn_hGetZddGeoObjOfPhysicalCollSet(void *p_stPCS);
ubiU8 GMT_fn_xMultipleTestCollideIdentifierFromGameMaterial(GMT_tdstGameMaterial *hMaterial, ubiU16 uwType);
void COL_vGetGameMaterialOfIndexedTriangles(COL_tdstCollideObject *p_stObj, ubiS16 xElem,
                                            GMT_tdstGameMaterial **p_hMaterial);
ubiS32 COL_lGetIndexedSphereNbSpheres(COL_tdstCollideObject *p_stObj, ubiS16 xElem);
GMT_tdstGameMaterial *COL_hGetGameMaterialOfIndexedSphere(COL_tdstCollideObject *p_stObj, ubiS16 xElem,
                                                          ubiS16 xIndex);
GMT_tdstGameMaterial *COL_hGetGameMaterialOfIndexedAlignedBox(COL_tdstCollideObject *p_stObj, ubiS16 xElem,
                                                              ubiS16 xIndex);
COL_tdstCollideObject *ZDX_fn_hGetGeoObjOfTypeAndMatrixFromZdxInfos(HIE_tdstSuperObject *hCharacter, ubiU8 ucType,
                                                                    ubiU8 ucZdxIndex, ubiU8 ucParam,
                                                                    MAT_tdstTransformation **p_hMatrix);

/* Fonctions de ce lot pas (encore) écrites */
void fn_vDestructAllFatherSonLinks(void);
void fn_vKillAllAlways(void);
HIE_tdstSuperObject *fn_p_stAllocateAlways(ubiS32 lModel, HIE_tdstSuperObject *hFather,
                                           HIE_tdstSuperObject *hGenerator, ubiU16 uwAction,
                                           MAT_tdstTransformation *p_stMatrix);
COL_tdstCollideObject *fn_hMakeOneObjectFromManyOthers(ubiU8 ucType, HIE_tdstSuperObject *hCharacter,
                                                       COL_tdstCollideObject *p_stObject);
ubiU8 fn_bObjectTypeAnimationLink(ubiS32 lParam1, ubiS32 lParam2);
void fn_vAddMicro(tdstEngineObject *p_stObject);
void fn_vDeleteMicro(tdstEngineObject *p_stObject);

/* ======================================================================================================
 * Contrôles communs des fonctions d'allocation, d'initialisation, de désinitialisation et de libération des
 * blocs de l'objet moteur : erreur 14 sans objet moteur, 15 sans bloc, 13 si le bloc existe déjà à l'allocation
 * ====================================================================================================== */
#define C_uwErmCallerEngineObject 48
#define C_uwErmErrorAlreadyAllocated 13       /* (supposé) */
#define C_uwErmErrorNoEngineObject 14         /* (supposé) */
#define C_uwErmErrorNoBlock 15                /* (supposé) */

/* Erreur du gestionnaire Erm, précédée de l'effacement de la dernière erreur */
static inline void fn_vEngineObjectError(ubiU16 uwError)
{
    Erm_fn_ClearLastError(0);
    Erm_fn_v_UpdateLastError(C_uwErmCallerEngineObject, GAM_g_ucModuleId, 0, uwError, -1, 255, 255, NULL);
}

/* Contrôles communs : objet moteur présent, bloc présent (ou absent pour une allocation) */
static inline void fn_vCheckBlock(tdstEngineObject *p_stObject, void *const *p_hBlock)
{
    if (p_stObject == NULL)
        fn_vEngineObjectError(C_uwErmErrorNoEngineObject);
    if (*p_hBlock == NULL)
        fn_vEngineObjectError(C_uwErmErrorNoBlock);
}

static inline void fn_vCheckBlockForAlloc(tdstEngineObject *p_stObject, void *const *p_hBlock)
{
    if (p_stObject == NULL)
        fn_vEngineObjectError(C_uwErmErrorNoEngineObject);
    if (*p_hBlock != NULL)
        fn_vEngineObjectError(C_uwErmErrorAlreadyAllocated);
}

/* ======================================================================================================
 * Fonctions de ce module (liste régénérée d'après les définitions)
 * ====================================================================================================== */
/* <prototypes> */
ubiS32 fn_bHadToCorrectActivationList(tdstCsaList *hList, ubiS32 lNbStates);
void fn_vCorrectAllActivationLists(tdstEngineObject *p_stObject);
void fn_vUpdateCurrentActivationForCharacter(HIE_tdstSuperObject *hCharacter);
tdstAlwaysActiveCharacter *fn_hGetFirstAlwaysActiveCharNode(void);
tdstAlwaysActiveCharacter *fn_hGetNextAlwaysActiveCharNode(tdstAlwaysActiveCharacter *hNode, ubiU8 bOnlyDynamic);
ubiU8 fn_bGetIfCharacterIsInAlwaysActiveCharacterList(HIE_tdstSuperObject *hCharacter);
ubiU8 fn_bGetIfCharacterIsInAlwaysActiveCharacterListAndDynamicallyActived(HIE_tdstSuperObject *hCharacter);
void fn_vChangeDynamicAlwaysActiveState(HIE_tdstSuperObject *hCharacter, ubiU8 bActive);
void fn_vReInitAllMiscFlagForAlwaysActiveState(void);
void fn_vReInitAllDynamicAlwaysActiveState(void);
ubiU8 fn_ucIsAnAlwaysObject(tdstEngineObject *p_stObject);
ubiU8 fn_ucIsAnAlwaysModel(tdstEngineObject *p_stObject);
ubiU8 fn_ucIsAlwaysGeneratedByMe(HIE_tdstSuperObject *hAlways, HIE_tdstSuperObject *hGenerator);
ubiU32 fn_ulGetNumberOfAlwaysBelongingToMe(HIE_tdstSuperObject *hGenerator);
void fn_vClearUnusedAlwaysInDemoMode(void);
void fn_vKillAllAlwaysInNonActiveSectors(void);
void fn_vInitAlwaysModel(ubiU32 eObjectInit);
void fn_vKillAllAlwaysModel(void);
void fn_vKillAlwaysByPersonalType(ubiS32 lPersonalType);
void fn_vLastDesinitAlwaysStructure(void);
HIE_tdstSuperObject *fn_p_stDemoAllocateAlways(ubiS32 lModel, HIE_tdstSuperObject *hFather, HIE_tdstSuperObject *hGenerator, ubiU16 uwAction, MAT_tdstTransformation *p_stMatrix, ubiS16 wDemoIndex);
tdstA3dGeneral *fn_p_GetA3dGENERAL(ubiU16 uwIndex, ubiU32 ulUnused);
tdstA3dTransition *fn_p_GetA3dGENERALForTransitions(ubiU16 uwIndex);
tdstA3dTransition *fn_p_stFindFreeMergeA3dGeneral(ubiU16 *p_uwIndex);
void fn_vReleaseMergeA3dGeneral(ubiU16 uwIndex);
ubiU16 fn_uwGetFrameInNextAnimForIntermAnim(tdstAnim3d *p_stAnim);
void fn_vDeleteIntermediateAnimation(tdstAnim3d *p_stAnim);
void fn_vSetStackSize(ubiU32 ulBank, ubiU16 uwSlot, ubiU32 ulSize);
void fn_v_InitInterpol(void);
tdstA3dHierarchy *fn_p_stGetHierarchy(tdstAnim3d *p_stAnim, ubiU16 uwFrame, ubiU32 *p_ulNb);
MTH3D_tdstMatrix *fn_p_stGetAngularSpeedMatrix(tdstAnim3d *p_stAnim, ubiU16 uwFrame, MTH3D_tdstMatrix *p_stMatrix);
MTH3D_tdstVector *fn_p_stGetLinearSpeedVector(tdstAnim3d *p_stAnim, ubiU16 uwFrame);
void fn_v_ExpandQuat(MTH_tdxReal *p_xQuat, ubiS16 *p_wCompressed);
void fn_v_QuatToMatrix(MTH_tdxReal (*a_xMatrix)[3], MTH_tdxReal *p_xQuat);
MTH_tdxReal fn_xRModulus(MTH_tdxReal xValue, MTH_tdxReal xModulus);
void fn_vClearPlayanimTempGeometricObjects(void);
void fn_vPutBackOldGeometricObjects(void);
void fn_vTakeControlOfLipChannel(tdstEngineObject *p_stObject, ubiU16 uwChannel);
void fn_vLooseControlOfLipChannel(tdstEngineObject *p_stObject, ubiU16 uwChannel);
void fn_vStdGameAlloc(tdstEngineObject *p_stObject);
void fn_vStdGameDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vStdGameFree(tdstEngineObject *p_stObject);
void fn_vCollSetAlloc(tdstEngineObject *p_stObject);
void fn_vCollSetInit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vCollSetDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vCollSetFree(tdstEngineObject *p_stObject);
void fn_v_DynamicAlloc(tdstDynam *p_stDynam, ubiS32 eDynamicSize, ubiU8 bReport, ubiU8 bAlways);
void fn_vDynamAlloc(tdstEngineObject *p_stObject);
void fn_vDynamDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vDynamFree(tdstEngineObject *p_stObject);
void fn_vSectInfoAlloc(tdstEngineObject *p_stObject);
void fn_vSectInfoDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vSectInfoInitForSingleCharacter(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stPosition);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithMap(tdstCollSet *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithProjectile(tdstCollSet *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithSecondaryCharacter(tdstCollSet *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithMainCharacter(tdstCollSet *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithOtherSectors(tdstCollSet *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionZdeWithProjectile(tdstCollSet *p_stCollSet);
void fn_vCollSetSetCharacterNoCollisionWithMap(tdstCollSet *p_stCollSet, ubiU8 bNoCollision);
void fn_vCollSetSetCharacterNoCollisionWithSecondaryCharacter(tdstCollSet *p_stCollSet, ubiU8 bNoCollision);
void fn_vCollSetSetCharacterNoCollisionWithMainCharacter(tdstCollSet *p_stCollSet, ubiU8 bNoCollision);
void fn_vCollSetSetCharacterNoCollisionWithOtherSectors(tdstCollSet *p_stCollSet, ubiU8 bNoCollision);
void fn_vCollSetSetCharacterNoCollisionWithProjectile(tdstCollSet *p_stCollSet, ubiU8 bNoCollision);
void fn_vCollSetSetCharacterNoCollisionZdeWithProjectile(tdstCollSet *p_stCollSet, ubiU8 bNoCollision);
ubiU8 fn_bGetCharacterForceCollisionWhenNotMoving(HIE_tdstSuperObject *hCharacter);
ubiU8 fn_ucCollSetGetCollComputeFrequency(tdstCollSet *p_stCollSet);
ubiU8 fn_ucCollSetGetCollComputeFrequencySO(HIE_tdstSuperObject *hCharacter);
void fn_vCollSetSetCollComputeFrequency(tdstCollSet *p_stCollSet, ubiU8 ucFrequency);
ubiU8 fn_ucCollSetGetColliderPriority(tdstCollSet *p_stCollSet);
void fn_vCollSetSetColliderPriority(tdstCollSet *p_stCollSet, ubiU8 ucPriority);
ubiU8 fn_ucCollSetGetColliderType(tdstCollSet *p_stCollSet);
void fn_vCollSetSetColliderType(tdstCollSet *p_stCollSet, ubiU8 ucType);
HIE_tdstSuperObject *fn_stCollSetGetColliderActor(tdstCollSet *p_stCollSet, ubiS16 wIndex);
MTH3D_tdstVector fn_stCollSetGetColliderVector(tdstCollSet *p_stCollSet, ubiS16 wIndex);
MTH_tdxReal fn_xCollSetGetColliderReal(tdstCollSet *p_stCollSet, ubiS16 wIndex);
void fn_vCollSetSetColliderActor(tdstCollSet *p_stCollSet, ubiS16 wIndex, HIE_tdstSuperObject *hActor);
void fn_vCollSetSetColliderVector(tdstCollSet *p_stCollSet, ubiS16 wIndex, MTH3D_tdstVector *p_stVector);
void fn_vCollSetSetColliderReal(tdstCollSet *p_stCollSet, ubiS16 wIndex, MTH_tdxReal xValue);
tdstZoneSet *fn_hGetCurrentZoneSetOfType(ubiU8 ucType, tdstCollSet *p_stCollSet);
void fn_vSetCurrentZoneSetOfType(ubiU8 ucType, tdstCollSet *p_stCollSet, tdstZoneSet *hZoneSet);
tdstCollSet *fn_h_CollSetRealAlloc(void);
ubiU8 fn_eGetEngineMode(void);
void fn_vChangeEngineMode(ubiU8 eMode);
ubiU8 fn_bIsEngineInPause(void);
ubiU8 EngineIsFrozen(void);
void fn_vSetEngineInPaused(void);
void fn_vResetEngineFromPaused(void);
void fn_vSnifThePlayerIsDead(void);
void fn_vInitEngineStruct(void);
void fn_vFirstInitEngineClock(void);
void fn_vInitFrameLenght(void);
void fn_vStopEngineClock(void);
void fn_vStartEngineClock(void);
void fn_vSaveEngineClock(void);
void fn_vLoadEngineClock(void);
void fn_vEngineReadInput(void);
void fnIncDeltaTime(void);
HIE_tdstSuperObject *fn_hGetDebugCamera(int iNb);
char *fn_p_szGetLevelName(void);
char *fn_p_szGetNextLevelName(void);
char *fn_p_szGetFirstLevelName(void);
ubiU8 fn_bIsNextLevelNameValid(void);
void fn_vFreeNextLevelName(void);
ubiS32 fn_lGetSubMapNumber(void);
ubiU8 fn_bIsLoadInProgress(void);
void fn_vSetLoadIsInProgress(ubiU8 bInProgress);
ubiU8 fn_bIsTransitionInProgress(void);
ubiU8 fn_bIsTransitionRunning(void);
void fn_vStopTransition(void);
void fn_vSetDoTransition(ubiU8 bDo);
ubiU8 fn_bDoTransition(void);
void fn_vSetLevelHadTransitionMemory(ubiU8 bHad);
ubiU8 fn_bLevelHadTransitionMemory(void);
void fn_vSetLevelHasTransitionMemory(ubiU8 bHas);
ubiU8 fn_bLevelHasTransitionMemory(void);
void fn_vSetTransitionBloc(ubiS32 lBloc);
ubiS32 fn_lGetTransitionBloc(void);
ubiU8 fn_bScriptTransitionDeallocationCondition(void);
void fn_vSetGLIDisplayFlag(ubiU32 *p_ulFlags, ubiU32 ulWhich, ubiU8 bSet);
void fn_vSetDisplayFlag(ubiU32 ulWhich, ubiU8 bSet);
void fn_vReputGameViewportCamera(void);
void fn_vChangeDetailsValue(ubiU32 ulValue);
void fn_vAskToDisplayVignette(char *p_szName);
void fn_vSetCinemascopeRatio(ubiU32 ulRatio);
void fn_vToggleCinemascope(int iOn);
void fn_vInitAndRegisterAllScriptSections(void);
void fn_vDesInitDeadLoop(void);
void fn_vLastDesinitEngine(void);
ubiS16 fn_wBbDeclareVariable2Monitor(void *p_vVariable, ubiU32 ulSize, char *p_szName, ubiU8 ucType);
ubiU8 fn_bBbStopMonitoring(ubiU32 ulIndex);
HIE_tdstSuperObject *fn_h_StandardGameGetSuperObject(tdstStandardGame *p_stStdGame);
void fn_vStandardGameSetSuperObject(tdstStandardGame *p_stStdGame, HIE_tdstSuperObject *hSO);
ubiU8 fn_ucStdGameCheckValidity(HIE_tdstSuperObject *hSO);
ubiU8 fn_bStandardGameIsAPlatform(HIE_tdstSuperObject *hSO);
ubiU8 fn_ucStandardGameGetTransparencyZoneMaxSO(HIE_tdstSuperObject *hSO);
ubiU8 fn_ucStandardGameGetTransparencyZoneMinSO(HIE_tdstSuperObject *hSO);
ubiU32 fn_ulStandardGameGetCustomBitsSO(HIE_tdstSuperObject *hSO);
void fn_vStandardGameSetCustomBitsSO(HIE_tdstSuperObject *hSO, ubiU32 ulBits);
MTH_tdxReal fn_xStandardGameGetCustomFloatSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex);
void fn_vStandardGameSetCustomFloatSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex, MTH_tdxReal xValue);
ubiS32 fn_lStandardGameGetCustomLongSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex);
void fn_vStandardGameSetCustomLongSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex, ubiS32 lValue);
void fn_vStandardGameGetCustomVectorSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex, MTH3D_tdstVector *p_stVector);
ubiU32 fn_ulGetCapabilities(tdstEngineObject *p_stObject);
void fn_vSetCapabilities(tdstEngineObject *p_stObject, ubiU32 ulCapabilities);
void fn_vAddCapabilities(tdstEngineObject *p_stObject, ubiU32 ulCapabilities);
void fn_vSubCapabilities(tdstEngineObject *p_stObject, ubiU32 ulCapabilities);
ubiU8 fn_ucGetHitPoints(tdstEngineObject *p_stObject);
ubiU8 fn_ucGetHitPointsMax(tdstEngineObject *p_stObject);
void fn_vAddHitPoints(tdstEngineObject *p_stObject, ubiU8 ucHitPoints);
ubiU8 fn_ucSubHitPoints(tdstEngineObject *p_stObject, ubiU8 ucHitPoints);
void fn_vAddHitPointsMax(tdstEngineObject *p_stObject, ubiU8 ucHitPoints);
ubiU8 fn_ucSubHitPointsMax(tdstEngineObject *p_stObject, ubiU8 ucHitPoints);
void fn_vSetHitPointsMax(tdstEngineObject *p_stObject, ubiU8 ucHitPointsMax);
void fn_vSetHitPointsMaxToInitValue(tdstEngineObject *p_stObject);
void fn_vSetHitPointsMaxToMaxValue(tdstEngineObject *p_stObject);
void fn_vSetHitPoints(tdstEngineObject *p_stObject, ubiU8 ucHitPoints);
void fn_vSetHitPointsInit(tdstEngineObject *p_stObject, ubiU8 ucHitPoints);
void fn_vSetHitPointsToInitValue(tdstEngineObject *p_stObject);
void fn_vSetHitPointsToMaxValue(tdstEngineObject *p_stObject);
DNM_stDynamics *fn_p_stDynamGetDynamics(tdstDynam *p_stDynam);
DNM_stDynamics *fn_p_stDynamGetDynamicsSO(HIE_tdstSuperObject *hSO);
void fn_vDynamSetUsedMechanics(tdstDynam *p_stDynam, ubiU32 eMechanics);
ubiU16 fn_uwGetNbEngineFrameSinceLastMechEvent(HIE_tdstSuperObject *hSO);
ubiU8 fn_ucGetStateCustomBits(tdstState *h_State);
void *fn_hGetStateMechanicsIdCard(tdstState *h_State);
ubiU8 fn_scGetSpeedInState(tdstState *h_State);
void fn_vSetSpeedInState(tdstState *h_State, signed char scSpeed);
void fn_vSetRepeatAnimationInState(tdstState *h_State, ubiU8 ucRepeat);
void fn_vSetNextStateInState(tdstState *h_State, tdstState *h_NextState);
tdstState *fn_hGetNextStateInState(tdstState *h_State);
ubiU8 fn_ucGetLinkingTypeInTransition(tdstTransition *h_Transition);
ubiU8 fn_bObjectTableHasZde(tdstObjectsTablesList *p_stTable);
void *fn_d_hGetInitObjectsTable(tdstObjectsTablesList *p_stTable);
ubiU16 fn_uwGetObjectTableNumberOfelements(tdstObjectsTablesList *p_stTable);
ubiU8 fn_bGetFamilyProperty(tdstFamilyList *h_Family, ubiU8 ucProperty);
void *fn_hGetObjectsTableOfFamilyByIndex(tdstFamilyList *h_Family, ubiS16 wIndex);
void *fn_vGetBoundingVolumeOfFamily(tdstFamilyList *h_Family);
ubiU8 fn_bIsInFix(tdstEngineObject *p_stObject);
void fn_vPushAllocModeAccordingToEngineObject(tdstEngineObject *p_stObject);
void fn_vPushAllocModeAccordingToObject(void *hObject);
void fn_vChangeCapabilities(tdstEngineObject *p_stObject, ubiU32 ulCapabilities, ubiS32 lMode);
void fn_vStandardGameSetCustomVectorSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex, MTH3D_tdstVector *p_stVector);
void fn_v_DynamicFree(tdstDynam *p_stDynam);
void *fn_h_GetCurrentDNMIdCard(HIE_tdstSuperObject *hSO);
void fn_vSuperObjectSetLastCollidedCharacter(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hCharacter);
HIE_tdstSuperObject *fn_hSuperObjectGetLastCollidedCharacter(HIE_tdstSuperObject *hSO);
void fn_vReputCharacterSuperObjectAtTheWorld(HIE_tdstSuperObject *hSO);
void fn_vPlayEvent(tdstEvent *p_stEvent, ubiU8 ucMode, HIE_tdstSuperObject *hSO);
void fn_vDesInitAllSubEvents(HIE_tdstSuperObject *hSO, tdstSubAnimInUse *p_stSubAnim);
void fn_vPlayLastSubEventsBeforeRestart(HIE_tdstSuperObject *hSO, tdstSubAnimInUse *p_stSubAnim);
void fn_vPlaySubEventsSinceLastOneNoLoop(HIE_tdstSuperObject *hSO, tdstSubAnimInUse *p_stSubAnim);
void fn_vPlayLastEventsBeforeRestart(HIE_tdstSuperObject *hSO);
void fn_vPlayEventsSinceLastOneNoLoop(HIE_tdstSuperObject *hSO);
void fn_vPlaySoundInGameMenu2D(ubiU32 ulSound);
void fn_vDeinitSoundInGameMenu2D(ubiU32 bResume);
void fn_vDecreaseGrad(void);
void fn_vIncreaseGrad(void);
void fn_vResetAllKeyRedef(void);
void fn_vSetRedefPadValue(int iRedef, ubiS16 swValue);
ubiS16 fn_swGetRedefPadValue(int iRedef);
void fn_vSetRedefKeyValue(int iRedef, ubiS16 swValue);
ubiS16 fn_swGetRedefKeyValue(int iRedef);
void fn_vInitInGameMenu2D(void);
void fn_vDesInitAlbumPage(void);
void fn_vChangeAreYouSureValue(void);
int fn_GetAreYouSureValue(void);
void SetAreYouSureValue(int iValue);
void fn_vReinitSpriteScale(void);
void fn_vXorEncrypt(ubiU8 *p_ucBuffer, int iLength, int iStep);
ubiS32 fn_b_ObjectAlreadyTreatedWithSPO(int iNb, void **a_pvObjects, void *p_vObject);
ubiU32 fn_uiReturnBppFromD3DFORMAT(ubiS32 eFormat);
void *fn_hGetVisualMaterialFromIndex(ubiU16 uwIndex);
ubiU32 GrassFX_bInProgress(void);
void GrassFx_vSetCurrentGrass(void *hElement);
ubiS32 MSWay_fn_lGetCurrentIndexInPath(tdstMSWay *p_stMSWay);
ubiS32 MSWay_fn_lGetFirstIndexInPath(tdstMSWay *p_stMSWay);
ubiS32 MSWay_fn_lGetLastIndexInPath(tdstMSWay *p_stMSWay);
ubiS32 MSWay_fn_lGetNumberWayPointInPath(tdstMSWay *p_stMSWay);
ubiS32 MSWay_fn_lSetCurrentIndexInPath(tdstMSWay *p_stMSWay, ubiS32 lIndex);
ubiS32 MSWay_fn_lIncrementCurrentIndexInPath(tdstMSWay *p_stMSWay, int iIncrement);
WP_tdstWayPoint *MSWay_fn_hGetWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex);
ubiS32 MSWay_fn_lLookForWPInMSWay(tdstMSWay *p_stMSWay, WP_tdstWayPoint *hWayPoint);
ubiU32 MSWay_fn_ulGetCapsForNextWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex);
ubiS32 MSWay_fn_lChangeCapsForNextWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex, ubiU32 ulCapabilities, ubiS32 lMode);
ubiS32 MSWay_fn_lGetWeightForNextWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex);
ubiS32 MSWay_fn_lChangeWeightForNextWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex, ubiS32 lWeight);
void MSWay_fn_vSetPath(tdstMSWay *p_stMSWay, WP_tdstGraph *hPath, char bIsCircular);
void MSWay_fn_vDesinitPath(tdstMSWay *p_stMSWay);
void fn_vMSWayDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vMSWayInit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vMSWayAlloc(tdstEngineObject *p_stObject);
ubiU8 fn_bMSLightGetPulse(tdstMSLight *p_stMSLight);
void fn_vMSLightSetPulse(tdstMSLight *p_stMSLight, ubiU8 bPulsing, MTH_tdxReal xStep, MTH_tdxReal xMaxRange);
ubiU8 fn_bMSLightGetGiroPhare(tdstMSLight *p_stMSLight);
void fn_vMSLightSetGiroPhare(tdstMSLight *p_stMSLight, ubiU8 bGiroPhare, MTH_tdxReal xStep);
ubiU8 fn_bMSLightGetLocalLight(tdstMSLight *p_stMSLight);
void fn_vMSLightSetLocalLight(tdstMSLight *p_stMSLight, ubiU8 bLocal);
ubiU8 fn_bMSLightGetOnlyLocalLight(tdstMSLight *p_stMSLight);
void fn_vMSLightSetOnlyLocalLight(tdstMSLight *p_stMSLight, ubiU8 bOnlyLocal);
GLI_tdstLight *fn_p_stMSLightGetLight(tdstMSLight *p_stMSLight);
SECT_tdstListOfDNMLights *fn_hMSLightGetLightNodeInSector(tdstMSLight *p_stMSLight);
ubiU8 fn_ucMSLightGetOnOff(tdstMSLight *p_stMSLight);
void fn_vMSLightSetOnOff(tdstMSLight *p_stMSLight, ubiU8 ucOnOff);
void fn_vMSLightSetNearFar(tdstMSLight *p_stMSLight, MTH_tdxReal xNear, MTH_tdxReal xFar);
void fn_vMSLightSetTypeOfLight(tdstMSLight *p_stMSLight, ubiS32 lType);
void fn_vMSLightSetColorRGBA(tdstMSLight *p_stMSLight, MTH_tdxReal xR, MTH_tdxReal xG, MTH_tdxReal xB, MTH_tdxReal xA);
void fn_vMSLightSetLittleAlpha(tdstMSLight *p_stMSLight, MTH_tdxReal xLittleAlpha);
void fn_vMSLightSetBigAlpha(tdstMSLight *p_stMSLight, MTH_tdxReal xBigAlpha);
void fn_vMSLightSetRLIParameter(tdstMSLight *p_stMSLight, ubiS32 lNbRLI, ubiS32 lFirst, ubiS32 lSecond, ubiS32 lBlendPercent);
ubiU8 fn_ucGetNumberOfRLIFromCharacter(HIE_tdstSuperObject *hSO, ubiU8 *p_ucFirst, ubiU8 *p_ucSecond, MTH_tdxReal *p_xBlend);
void fn_vLightDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vLightFree(tdstEngineObject *p_stObject);
void fn_vLightAlloc(tdstEngineObject *p_stObject);
ubiS32 fn_xMSSoundGetBackGroundDistance(tdstMSSound *p_stMSSound);
void fn_vMSSoundSetSaturationDistance(tdstMSSound *p_stMSSound, ubiS32 lDistance);
void fn_vMSSoundSetBackGroundDistance(tdstMSSound *p_stMSSound, ubiS32 lDistance);
void fn_vMSSoundSetMechaCharacter(tdstMSSound *p_stMSSound, HIE_tdstSuperObject *hCharacter);
void fn_vMSSoundDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vMSSoundInit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vMSSoundFree(tdstEngineObject *p_stObject);
void fn_vMSSoundAlloc(tdstEngineObject *p_stObject);
void fn_vAddMicro(tdstEngineObject *p_stObject);
void fn_vDeleteMicro(tdstEngineObject *p_stObject);
void fn_vRemoveAllMicros(void);
void fn_vMicroSetActivationFlag(tdstEngineObject *p_stObject, tdstMicro *p_stMicro, ubiU8 bActive);
tdstEngineObject *fn_hReturnHandleMicroFromIndex(ubiS32 lMicro);
ubiU8 fn_bGetMicroPosition(ubiS32 lMicro, MTH3D_tdstVector *p_stPosition);
ubiS32 fn_rGetMicroCoordinateX(ubiS32 lMicro);
ubiS32 fn_rGetMicroCoordinateY(ubiS32 lMicro);
ubiS32 fn_rGetMicroCoordinateZ(ubiS32 lMicro);
ubiU8 fn_bGetMicroTangent(ubiS32 lMicro, MTH3D_tdstVector *p_stTangent);
ubiU8 fn_bGetMicroNormal(ubiS32 lMicro, MTH3D_tdstVector *p_stNormal);
ubiU8 fn_bGetMicroVelocity(ubiS32 lMicro, MTH3D_tdstVector *p_stVelocity);
ubiS32 fn_rGetMicroVelocityX(ubiS32 lMicro);
ubiS32 fn_rGetMicroVelocityY(ubiS32 lMicro);
ubiS32 fn_rGetMicroVelocityZ(ubiS32 lMicro);
ubiS32 fn_rGetMicroTangentX(ubiS32 lMicro);
ubiS32 fn_rGetMicroTangentY(ubiS32 lMicro);
ubiS32 fn_rGetMicroTangentZ(ubiS32 lMicro);
ubiS32 fn_rGetMicroNormalX(ubiS32 lMicro);
ubiS32 fn_rGetMicroNormalY(ubiS32 lMicro);
ubiS32 fn_rGetMicroNormalZ(ubiS32 lMicro);
void fn_vMicroDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vMicroInit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vMicroAlloc(tdstEngineObject *p_stObject);
void fn_vRemoveObjectInSectorList(HIE_tdstSuperObject *hCharacter);
void fn_vInsertObjectInSectorList(HIE_tdstSuperObject *hSector, HIE_tdstSuperObject *hCharacter);
void fn_vInitAllObjectsWhenPlayerDead(void);
void fn_vForceReinitAllObjects(void);
void fn_vInitAllObjectsWhenMapJustLoaded(void);
void fn_vDesactiveAnObject(tdstEngineObject *p_stObject);
tdstEngineObject *fn_p_stFreeEngineObject(tdstEngineObject *p_stObject);
void fn_vInitOneObject(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vDesinitOneObject(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vKillEngineObjectOrAlwaysByPointer(tdstEngineObject *p_stObject);
HIE_tdstSuperObject *fn_p_stFreeEngineSuperObject(HIE_tdstSuperObject *hSO);
void fn_vRemoveWorldSectInfo(void);
void fn_vPlugMicroOnSO(HIE_tdstSuperObject *hSO);
void InitArrayOfDynamicFunction(tdfnDynamicFunction *a_pfnFunctions, void *p_stDynamics);
void fn_vLastDesinitFamilyStructure(void);
void fn_vFirstInitObjectTypeStructure(void);
char *fn_szFindPersonalTypeNameOfPersonalType(ubiS32 lPersonalType);
ubiU8 fn_ucFindPersonalIdOfPersonalType(ubiS32 lPersonalType);
ubiU8 fn_ucFindFamilyIdOfFamilyType(ubiS32 lFamilyType);
void fn_vCopyObjectFromObjectTabletoAnother(tdstObjectsTablesList *p_stDst, tdstObjectsTablesList *p_stSrc, ubiU16 uwDstIndex, ubiU16 uwSrcIndex);
void fn_h_TmpStateFree(tdstState *h_State);
ubiU8 fn_hIfExistProhibitedState(tdstState *h_State, tdstState *h_Target);
tdstTransition *fn_hIfExistTransitionalWithTargetState(tdstState *h_State, tdstState *h_Target);
void fn_vUpdateSPOFlagsOfChannelForActivation(HIE_tdstSuperObject *hSO, ubiU8 bActive);
void fn_vTakeControlOfChannel(tdstEngineObject *p_stObject, ubiU16 uwChannel, ubiU8 bControlled);
void fn_vActivateChannel(HIE_tdstSuperObject *hSO, ubiU16 uwChannel, ubiU8 bActive);
void fn_vFreeCSOList(tdstAChannel **p_hList);
void fn_vInitCSOList(tdstAChannel **p_hList, ubiU32 ulNb);
ubiS32 fn_hMorphListIndex(tdstMorphList *hList, ubiU16 uwChannel);
void *fn_hGetMorphedObjectInChannel(tdstMorphList *hList, ubiU16 uwChannel);
void fn_vInitMorphList(tdstMorphList **p_hList);
ubiU8 fn_bObjectTypeAnimationLinkBis(ubiS32 lParam1, ubiS32 lUnused, ubiS32 lParam2);
ubiS32 fn_s32ObjectTypeAnimationVX(ubiS32 lParam);
ubiS32 fn_s32ObjectTypeAnimationVY(ubiS32 lParam);
ubiS32 fn_s32ObjectTypeAnimationVZ(ubiS32 lParam);
void fn_vFreeTransitionAllocatedMemory(void);
void fn_vFreeLevelAllowedMemory(void);
void fn_vFreeMorphList(tdstMorphList **p_hList);
ubiU32 fn_ulR3GetEnvNbCage(ubiU32 ulEnv);
void fn_vR3SetEnvNbCage(ubiU32 ulEnv, ubiU32 ulNbCage);
ubiU32 fn_ulR3GetEnvScore(ubiU32 ulEnv);
ubiU32 fn_ulR3GetEnvScoreWithRevisit(ubiU32 ulEnv);
void fn_vR3SetEnvScoreWithRevisit(ubiU32 ulEnv, ubiU32 ulScore);
void fn_vR3SetCurrentEnvNumber(ubiS32 lEnv);
void fn_vR3ReInitScore(void);
void fn_vR3SetNbCineOpen(ubiU32 ulNb);
void fn_vR3SetNbBonusOpen(ubiU32 ulNb);
void fn_vR3SetEndOfGame(ubiU32 ulEndOfGame);
void fn_v_TranslateMechanicsImmediateTeleportation(void *p_stDynamics, MTH3D_tdstVector *p_stDelta);
void fn_v_TranslateOneSpoImmediateTeleportation(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stDelta);
void fn_v_TranslateOneCharacterWithMechanicsImmediateTeleportation(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stDelta);
void fn_v_TranslateOneCharacterImmediateTeleportation(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stDelta);
void fn_v_TranslateOneWaypointImmediateTeleportation(WP_tdstWayPoint *hWP, MTH3D_tdstVector *p_stDelta);
void fn_v_RotateOneSpoLinkedToOneSPO(HIE_tdstSuperObject *hSO, MAT_tdstTransformation *p_stRotation);
void fn_v_RotateOneCharacterLinkedToOneSPO(HIE_tdstSuperObject *hSO, MAT_tdstTransformation *p_stRotation);
void fn_v_RotateOneWayPointLinkedToOneSPO(WP_tdstWayPoint *hWP, MAT_tdstTransformation *p_stRotation);
void fn_v_SetRotationMechanicsImmediateTeleportation(void *p_stDynamics, HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ, MTH3D_tdstVector *p_stK);
void fn_v_SetRotationOneCharacterImmediateTeleportation(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ, MTH3D_tdstVector *p_stK);
void fn_vReinitSOLTranslation(tdstSuperObjectLinks *p_stLinks);
void fn_vReinitSOLRotation(tdstSuperObjectLinks *p_stLinks);
void fn_vReinitSOL(tdstSuperObjectLinks *p_stLinks);
void fn_v_TranslateSOL(tdstSuperObjectLinks *p_stLinks, MTH3D_tdstVector *p_stDelta);
ubiS32 fn_lGetZdxListNumberOfElements(ubiU8 ucType, HIE_tdstSuperObject *hCharacter);
COL_tdstCollideObject *fn_hGetCollideZdxOfTypeAtIndex(ubiU8 ucType, ubiU16 uwIndex, HIE_tdstSuperObject *hCharacter);
COL_tdstCollideObject *fn_hIsThisZoneActive(HIE_tdstSuperObject *hCharacter, ubiU8 ucType, ubiU8 ucIndex);
GMT_tdstGameMaterial *fn_hIsTypeExistsInGeoObj(COL_tdstCollideObject *p_stGeoObj, ubiU16 uwType);
ubiU8 fn_bIsThisZdeInClashWithCharacterZdeOfTypes(COL_tdstCollideObject *p_stZde, MAT_tdstTransformation *p_stMatrix, HIE_tdstSuperObject *hCharacter, ubiU16 uwType);
ubiU8 fn_bThisTypeFromOneVsThisTypeFromTwo(HIE_tdstSuperObject *hCharacter1, ubiU16 uwType1, HIE_tdstSuperObject *hCharacter2, ubiU16 uwType2);
ubiU8 fn_bThisZdeFromOneVsThisZdeFromTwo(HIE_tdstSuperObject *hCharacter1, ubiU8 ucZdx1, ubiU8 ucParam1, HIE_tdstSuperObject *hCharacter2, ubiU8 ucZdx2, ubiU8 ucParam2);
ubiU8 fn_bThisZdeFromOneVsAllZdeFromTwo(HIE_tdstSuperObject *hCharacter1, ubiU8 ucZdx1, ubiU8 ucParam1, HIE_tdstSuperObject *hCharacter2, ubiU16 uwType);
void fn_vGetAllCharacterInContactWithThisGeoObj(HIE_tdstSuperObject *hCharacter, COL_tdstCollideObject *p_stGeoObj, MAT_tdstTransformation *p_stMatrix, HIE_tdstSuperObject **a_hList, ubiU16 uwType, ubiS32 lMax, ubiS32 *p_lCount);
void fn_vGetAllCharactersInContactWithThisModuleZde(HIE_tdstSuperObject *hCharacter, ubiU8 ucChannel, HIE_tdstSuperObject **a_hList, ubiU16 uwType, ubiS32 lMax, ubiS32 *p_lCount);
void fn_vGetAllCharactersInContactWithThisZde(HIE_tdstSuperObject *hCharacter, ubiU8 bModule, ubiU8 ucZde, HIE_tdstSuperObject **a_hList, ubiU16 *p_uwNb, ubiU16 uwType);
void fn_vThisTypeVsThisType(HIE_tdstSuperObject *hCharacter, ubiU16 uwType1, ubiU16 uwType2, HIE_tdstSuperObject **a_hList, ubiU16 *p_uwNb);
ubiU8 fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(HIE_tdstSuperObject *hCharacter1, ubiU8 ucZdx, ubiU8 ucParam, HIE_tdstSuperObject *hCharacter2);
ubiU8 fn_bIsCharacterTWODetectedByCharacterOne(HIE_tdstSuperObject *hCharacter1, HIE_tdstSuperObject *hCharacter2);
void fn_vDetectAllObjectsInThisModule(HIE_tdstSuperObject *hCharacter, COL_tdstCollideObject *p_stGeoObj, MAT_tdstTransformation *p_stMatrix, HIE_tdstSuperObject **a_hList, ubiS32 lMax, ubiS32 *p_lCount);
void fn_vGetAllObjectsInZdd(HIE_tdstSuperObject *hCharacter, ubiU8 bModule, ubiU8 ucZdd, HIE_tdstSuperObject **a_hList, ubiU16 *p_uwNb);
COL_tdstCollideObject *fn_hStaticMakeOneObjectFromManyZdx(ubiU8 ucType, HIE_tdstSuperObject *hCharacter);
COL_tdstCollideObject *fn_hMakeOneObjectFromManyZdx(ubiU8 ucType, HIE_tdstSuperObject *hCharacter);
void fn_vFirstTimeInitCollisionGeometricObject(void);
/* </prototypes> */

#endif
