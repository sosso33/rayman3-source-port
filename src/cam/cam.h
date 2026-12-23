/*
 * cam.h — module CAM (caméras : informations de cinématique de caméra, transparence des objets masquants).
 *
 * Dispositions : templates struct_tdstCineinfo_ et struct_tdstInternalStructurCineinfo_ (énumérations sur
 * 4 octets, voir docs/decompilation.md), confirmées par le code. Structures sans template (CAM_tdstUpdateCamera, constantes
 * des caméras) d'après les accès ; les champs au rôle deviné sont marqués « supposé ».
 *
 * EN: cam.h — CAM module (cameras: camera cinematics information, transparency of occluding objects).
 *
 * Layouts: templates struct_tdstCineinfo_ and struct_tdstInternalStructurCineinfo_ (4-byte enumerations,
 * see docs/decompilation.md), confirmed by the code. Structures without a template (CAM_tdstUpdateCamera, camera
 * constants) from the accesses; fields with a guessed role are marked "assumed".
 */
#ifndef R3_CAM_H
#define R3_CAM_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../hie/hie.h"
#include "../mat/mat.h"
#include "../mec/mec.h"
#include "../cs/cs.h"
#include "../sect/sect.h"
#include "../ai/ai.h"
#include "cam_types.h"

/* Informations de caméra (tdstCineinfo, tdstInternalStructurCineinfo) : cam_types.h
 * EN: Camera information (tdstCineinfo, tdstInternalStructurCineinfo): cam_types.h */

/* ---- Vues partielles de structures d'autres modules ----
 * EN: ---- Partial views of structures from other modules ---- */


#define DNM_C_ulSurfaceStateOnGround 0x1u  /* (supposé) */
#define CAM_C_ulEndFlagCanDoBestPos 0x01000000u /* ulEndFlags de l'acteur visé : la caméra peut chercher sa meilleure position (supposé)
                                                 * EN: ulEndFlags of the aimed actor: the camera may look for its
                                                 * better position (assumed) */

/* Données de la mécanique de caméra dans DNM_stDynamics.m_stExternalDatas (+0x200, template tdstMACDPID) —
 * à déplacer dans src/dnm. Rôles d'après CAM_fn_vSendParametersToParsing (supposés).
 * EN: Camera mechanics data in DNM_stDynamics.m_stExternalDatas (+0x200, template tdstMACDPID) — to be moved
 * into src/dnm. Roles from CAM_fn_vSendParametersToParsing (assumed). */
typedef struct CAM_tdstCameraMechanics_ {
    MTH_tdxReal xAngleTheta;              /* +0x00 */
    MTH3D_tdstVector stTarget;            /* +0x04 */
    MTH3D_tdstVector stMove;              /* +0x10 position calculée - position de la caméra
                                           * EN: +0x10 computed position - camera position */
    MTH_tdxReal xTargetSpeed;             /* +0x1c */
    MTH_tdxReal xTargetIncreaseSpeed;     /* +0x20 */
    MTH_tdxReal xTargetDecreaseSpeed;     /* +0x24 */
    ubiU8 aUnknown28[0x38 - 0x28];
    MTH_tdxReal xLinearSpeed;             /* +0x38 */
    MTH_tdxReal xLinearIncreaseSpeed;     /* +0x3c */
    MTH_tdxReal xLinearDecreaseSpeed;     /* +0x40 */
    ubiU8 aUnknown44[4];
    MTH_tdxReal xAngularSpeed;            /* +0x48 */
    MTH_tdxReal xAngularIncreaseSpeed;    /* +0x4c */
    MTH_tdxReal xAngularDecreaseSpeed;    /* +0x50 */
    ubiU8 ucUnknown54;
    ubiU8 ucPad55;
    ubiU16 uwDNMFlags;                    /* +0x56 */
    MTH3D_tdstVector stReferencePoint;    /* +0x58 */
    MTH_tdxReal xPositionTurnDivisor;     /* +0x64 divise la rotation du déplacement (1 : aucun effet)
                                           * EN: +0x64 divides the rotation of the displacement (1: no effect) */
    MTH3D_tdstVector stRefAxisZ;          /* +0x68 */
    MTH_tdxReal xTargetTurnDivisor;       /* +0x74 idem pour le point visé | EN: +0x74 same for the target point */
    ubiU8 bUnknown78;                     /* +0x78 */
} CAM_tdstCameraMechanics_;
R3_CHECK_OFFSET(CAM_tdstCameraMechanics_, xLinearSpeed, 0x38);
R3_CHECK_OFFSET(CAM_tdstCameraMechanics_, uwDNMFlags, 0x56);
R3_CHECK_OFFSET(CAM_tdstCameraMechanics_, xTargetTurnDivisor, 0x74);

/* uwDNMFlags (rôles inconnus ; 0x40 : la caméra prend le secteur de l'acteur visé)
 * EN: uwDNMFlags (unknown roles; 0x40: the camera takes the sector of the aimed actor) */
#define CAM_C_uwDNMFlag_01 0x0001u
#define CAM_C_uwDNMFlag_02 0x0002u
#define CAM_C_uwDNMFlag_04 0x0004u
#define CAM_C_uwDNMFlag_08 0x0008u
#define CAM_C_uwDNMFlag_10 0x0010u
#define CAM_C_uwDNMFlag_20 0x0020u
#define CAM_C_uwDNMFlag_TargetSector 0x0040u
#define CAM_C_uwDNMFlag_80 0x0080u


#define DNM_C_ulEndFlagNoPlatform 0x4u    /* ulEndFlags : pas de père (plate-forme) à suivre (supposé)
                                           * EN: ulEndFlags: no parent (platform) to follow (assumed) */

#define CAM_C_ulCustomBitCameraObstacle 0x02000000u /* (supposé) l'acteur bloque la vue de la caméra
                                                     * EN: (assumed) the actor blocks the camera's view */

/* Informations de caméra du super-objet (objet moteur : src/gam/gam_object.h)
 * EN: Camera information of the superobject (engine object: src/gam/gam_object.h) */
#define CAM_M_hCineinfo(hSO) (M_hEngineObject(hSO)->h_Cineinfo)

typedef struct GLI_tdstCamera_ GLI_tdstCamera;
#define CAM_C_lMaxViewport 4                /* index de viewport valides : 0 … 4 | EN: valid viewport indices: 0 … 4 */

/* Structure moteur (GAM_g_stEngineStructure, tdstViewportManagement, tdstNodeCamera) : src/gam/gam_engine_struct.h
 * EN: Engine structure (GAM_g_stEngineStructure, tdstViewportManagement, tdstNodeCamera):
 * src/gam/gam_engine_struct.h */

/* ---- Structure de mise à jour d'une caméra (208 octets, sur la pile ; remplie par
 * CAM_fn_vInitCameraStructure) ----
 * EN: ---- Update structure of a camera (208 bytes, on the stack; filled by
 * CAM_fn_vInitCameraStructure) ---- */
typedef struct CAM_tdstUpdateCamera {
    DNM_tdstReport *p_stReport;          /* +0x00 */
    DNM_stDynamics *p_stDynamics;         /* +0x04 */
    tdstCineinfo *p_stCineinfo;           /* +0x08 */
    tdstInternalStructurCineinfo *hWork;  /* +0x0c */
    tdstInternalStructurCineinfo *hCurrent; /* +0x10 */
    tdstInternalStructurCineinfo *hInit;  /* +0x14 */
    tdstInternalStructurCineinfo *hVisibility; /* +0x18 */
    HIE_tdstSuperObject *hCamera;         /* +0x1c */
    MTH3D_tdstVector stCameraPos;         /* +0x20 */
    MTH3D_tdstVector stMovePos;           /* +0x2c position calculée (supposé)
                                           * EN: +0x2c computed position (assumed) */
    MTH3D_tdstVector stRealWantedPos;     /* +0x38 position voulue réelle (CAM_fn_vComputeRealWantedPos)
                                           * EN: +0x38 real wanted position (CAM_fn_vComputeRealWantedPos) */
    MTH3D_tdstVector stReferenceRealPoint; /* +0x44 point de référence exact (acteur visé + décalage)
                                            * EN: +0x44 exact reference point (aimed actor + offset) */
    MTH3D_tdstVector stReferencePoint;    /* +0x50 point de référence (position moyenne si elle s'applique)
                                           * EN: +0x50 reference point (average position if it applies) */
    MTH3D_tdstVector stSecondRealPoint;   /* +0x5c même chose pour le second acteur visé
                                           * EN: +0x5c same thing for the second aimed actor */
    MTH3D_tdstVector stSecondPoint;       /* +0x68 */
    ubiS8 bAlphaBounded;                  /* +0x74 l'angle alpha a été borné (supposé)
                                           * EN: +0x74 the alpha angle was bounded (assumed) */
    ubiU8 aUnknown75[3];
    MTH_tdxReal xBoundedAlpha;            /* +0x78 alpha borné (supposé) | EN: +0x78 bounded alpha (assumed) */
    MTH_tdxReal xAlphaGap;                /* +0x7c écart signé entre alpha borné et alpha calculé
                                           * EN: +0x7c signed difference between bounded alpha and computed alpha */
    ubiS8 bKeepInertia;                   /* +0x80 nul : la mécanique repart sans inertie (supposé)
                                           * EN: +0x80 zero: the mechanics restarts without inertia (assumed) */
    MTH3D_tdstVector stTargetAverageSpeed; /* +0x84 vitesse moyenne de la cible
                                            * EN: +0x84 average speed of the target */
    ubiU8 bTargetMoving;                  /* +0x90 stTargetMove dépasse xMovingSpeedThreshold
                                           * EN: +0x90 stTargetMove exceeds xMovingSpeedThreshold */
    MTH3D_tdstVector stTargetMove;        /* +0x94 déplacement de la cible | EN: +0x94 displacement of the target */
    MTH3D_tdstVector stTarget;            /* +0xa0 cible | EN: +0xa0 target */
    MTH3D_tdstVector stMove;              /* +0xac transmis à la mécanique | EN: +0xac passed to the mechanics */
    MTH3D_tdstVector stRefAxisZ;          /* +0xb8 axe de référence (supposé) | EN: +0xb8 reference axis (assumed) */
    MTH_tdxReal xLinearSpeed;             /* +0xc4 transmis à la mécanique (supposé)
                                           * EN: +0xc4 passed to the mechanics (assumed) */
    MTH_tdxReal xAngularSpeed;            /* +0xc8 (supposé) | EN: +0xc8 (assumed) */
    MTH_tdxReal xTargetSpeed;             /* +0xcc (supposé) | EN: +0xcc (assumed) */
} CAM_tdstUpdateCamera;
R3_CHECK_OFFSET(CAM_tdstUpdateCamera, stMovePos, 0x2c);
R3_CHECK_OFFSET(CAM_tdstUpdateCamera, stReferencePoint, 0x50);
R3_CHECK_OFFSET(CAM_tdstUpdateCamera, bAlphaBounded, 0x74);
R3_CHECK_OFFSET(CAM_tdstUpdateCamera, xAlphaGap, 0x7c);
R3_CHECK_OFFSET(CAM_tdstUpdateCamera, stTarget, 0xa0);
R3_CHECK_OFFSET(CAM_tdstUpdateCamera, stRefAxisZ, 0xb8);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(CAM_tdstUpdateCamera) == 0xd0, "CAM_tdstUpdateCamera");
#endif

/* ---- Constantes des caméras (128 octets, CAM_g_stCameraConstants ; copie de sauvegarde juste avant) ----
 * Indexées par CAM_fn_p_stChangeConstants : réels 1 … 16 en +0x00, entiers courts 17 … 22 en +0x40, réels
 * 30 … 38 en +0x4c, 41 … 43 en +0x70, drapeaux (39 : poser/retirer, 40 : retirer) en +0x7c.
 * EN: ---- Camera constants (128 bytes, CAM_g_stCameraConstants; backup copy just before) ----
 * Indexed by CAM_fn_p_stChangeConstants: floats 1 … 16 at +0x00, short integers 17 … 22 at +0x40, floats
 * 30 … 38 at +0x4c, 41 … 43 at +0x70, flags (39: set/remove, 40: remove) at +0x7c. */
typedef struct CAM_tdstCameraConstants {
    MTH_tdxReal xSegmentParamA;           /* +0x00 faisceau de segments du test de position voulue (supposé)
                                           * EN: +0x00 bundle of segments of the wanted position test (assumed) */
    MTH_tdxReal xSegmentParamB;           /* +0x04 */
    MTH_tdxReal xSegmentParam1;           /* +0x08 passés à CAM_fn_cSendMultiSegment
                                           * EN: +0x08 passed to CAM_fn_cSendMultiSegment */
    MTH_tdxReal xSegmentParam2;           /* +0x0c */
    MTH_tdxReal xConst5;                  /* +0x10 constante 5 (rôle inconnu) | EN: +0x10 constant 5 (unknown role) */
    MTH_tdxReal xConst6;                  /* +0x14 constante 6 (rôle inconnu) | EN: +0x14 constant 6 (unknown role) */
    MTH_tdxReal xAveragePosTime;          /* +0x18 durée de la moyenne de position de l'acteur visé (supposé)
                                           * EN: +0x18 duration of the position average of the aimed actor (assumed) */
    MTH_tdxReal xAverageSpeedTime;        /* +0x1c durée de la moyenne de vitesse de l'acteur visé (supposé)
                                           * EN: +0x1c duration of the speed average of the aimed actor (assumed) */
    MTH_tdxReal xConst9;                  /* +0x20 constante 9 (rôle inconnu) | EN: +0x20 constant 9 (unknown role) */
    MTH_tdxReal xMovingSpeedThreshold;    /* +0x24 vitesse au-delà de laquelle l'acteur bouge (supposé)
                                           * EN: +0x24 speed above which the actor is moving (assumed) */
    MTH_tdxReal xTurningSpeedThreshold;   /* +0x28 vitesse angulaire au-delà de laquelle l'acteur tourne
                                           * EN: +0x28 angular speed above which the actor is turning */
    MTH_tdxReal xConst12;                 /* +0x2c constante 12 (rôle inconnu) | EN: +0x2c constant 12 (unknown role) */
    MTH_tdxReal xConst13;                 /* +0x30 constante 13 (rôle inconnu) | EN: +0x30 constant 13 (unknown role) */
    MTH_tdxReal xEqualPosEpsilon;         /* +0x34 tolérance de comparaison de deux positions (supposé)
                                           * EN: +0x34 tolerance for comparing two positions (assumed) */
    MTH_tdxReal xMinDistMargin;           /* +0x38 marge ajoutée à la distance minimale (supposé)
                                           * EN: +0x38 margin added to the minimum distance (assumed) */
    MTH_tdxReal xConst16;                 /* +0x3c constante 16 (rôle inconnu) | EN: +0x3c constant 16 (unknown role) */
    ubiS16 swNbSegmentsA;                 /* +0x40 nombre de segments du faisceau A (supposé)
                                           * EN: +0x40 number of segments of bundle A (assumed) */
    ubiS16 swNbSegments;                  /* +0x42 (supposé) | EN: +0x42 (assumed) */
    ubiS16 swConst19;                     /* +0x44 constante 19 (rôle inconnu) | EN: +0x44 constant 19 (unknown role) */
    ubiS16 swBetterPosDelay;              /* +0x46 délai avant de chercher une meilleure position, en milliers (supposé)
                                           * EN: +0x46 delay before looking for a better position, in thousands
                                           * (assumed) */
    ubiS16 swVisFailureDelay;             /* +0x48 durée minimale de la contrainte après échec de visibilité, en
                                             milliers de trames (supposé)
                                             EN: +0x48 minimum duration of the constraint after visibility failure,
                                             in
                                             thousands of frames (assumed) */
    ubiS16 swConst22;                     /* +0x4a constante 22 (rôle inconnu) | EN: +0x4a constant 22 (unknown role) */
    MTH_tdxReal a9_xConst30[9];           /* +0x4c constantes 30 à 38 (rôles inconnus)
                                           * EN: +0x4c constants 30 to 38 (unknown roles) */
    MTH_tdxReal xMaxAngleGap;             /* +0x70 écart d'angle au-delà duquel l'angle borné se rapproche par pas (supposé)
                                           * EN: +0x70 angle difference beyond which the bounded angle gets closer by
                                           * steps (assumed) */
    MTH_tdxReal xPositionTurnDivisor;     /* +0x74 recopié dans la mécanique (+0x64)
                                           * EN: +0x74 copied into the mechanics (+0x64) */
    MTH_tdxReal xTargetTurnDivisor;       /* +0x78 recopié dans la mécanique (+0x74)
                                           * EN: +0x78 copied into the mechanics (+0x74) */
    ubiS16 swFlags;                       /* +0x7c CAM_C_swConstFlag… */
    ubiU8 aUnknown7e[2];
} CAM_tdstCameraConstants;
R3_CHECK_OFFSET(CAM_tdstCameraConstants, xTurningSpeedThreshold, 0x28);
R3_CHECK_OFFSET(CAM_tdstCameraConstants, swNbSegments, 0x42);
R3_CHECK_OFFSET(CAM_tdstCameraConstants, xMaxAngleGap, 0x70);
R3_CHECK_OFFSET(CAM_tdstCameraConstants, swFlags, 0x7c);
_Static_assert(sizeof(CAM_tdstCameraConstants) == 128, "CAM_tdstCameraConstants");
#define CAM_C_swConstFlag_CutAngleOnGround 0x0001 /* coupure d'angle permise même au contact (supposé)
                                                   * EN: angle cut allowed even on contact (assumed) */
#define CAM_C_swConstFlag_0004 0x0004
#define CAM_C_swConstFlag_NoBetterPos 0x0020 /* (supposé) */

/* ---- Globales du module (src/cam/globals.tsv) ---- | EN: ---- Module globals (src/cam/globals.tsv) ---- */
extern CAM_tdstCameraConstants CAM_g_stCameraConstants;
extern CAM_tdstCameraConstants CAM_g_stSavedCameraConstants;
extern ubiS8 CAM_g_bNoDynChangeTheta;
extern ubiS8 CAM_g_bForceAxis;
extern ubiS8 CAM_g_bTestStaticWorld;
extern ubiU8 GAM_g_ucModuleId;
extern ubiU16 CAM_g_uwEngineMode;
extern DNM_stMecObstacle *CAM_g_d_stCollisionObstacles;
extern tdstInternalStructurCineinfo CAM_g_stWantedInternal;
extern ubiU8 CAM_g_bVisFailureBeforeBetterPos;

/* ---- Fonctions recompilées ---- | EN: ---- Rewritten functions ---- */
ACP_tdxBool CAM_fn_bCineInfoGetIsDebugCamera(tdstInternalStructurCineinfo *p_stInternal);
ACP_tdxBool CAM_fn_bEqualVectorWithEpsilon(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, MTH_tdxReal xEpsilon);
ACP_tdxBool CAM_fn_bGetLightComputation(tdstCineinfo *p_stCineInfo);
ACP_tdxBool CAM_fn_bGetMirrorFlag(tdstCineinfo *p_stCineInfo);
ACP_tdxBool CAM_fn_bSuperObjectIsACamera(HIE_tdstSuperObject *hSO);
char CAM_fn_cCineInfoGetChannel(tdstInternalStructurCineinfo *p_stInternal);
HIE_tdstSuperObject *CAM_fn_hCineInfoGetSuperObjectTargeted(tdstInternalStructurCineinfo *p_stInternal);
ubiU8 CAM_fn_ucGetTransparencyFlag(tdstCineinfo *p_stCineInfo);
void CAM_fn_vCineInfoSetSuperObjectTargeted(tdstInternalStructurCineinfo *p_stInternal, HIE_tdstSuperObject *hSO);
void CAM_fn_vComputeProjection(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stVector, MTH3D_tdstVector *p_stNormal);
void CAM_fn_vResetArrayOfTransparentSuperObject(tdstCineinfo *p_stCineInfo);
void CAM_fn_vRestoreTransparencyOnSuperObject(tdstCineinfo *p_stCineInfo);
void CAM_fn_vSetLightComputation(tdstCineinfo *p_stCineInfo, ubiU8 bOn);
void CAM_fn_vSetMirrorFlag(tdstCineinfo *p_stCineInfo, ubiU8 bOn);
void CAM_fn_vSetTransparencyFlag(tdstCineinfo *p_stCineInfo, ubiU8 ucFlag);
MTH_tdxReal CAM_fn_xSetAngleInInterval02Pi(MTH_tdxReal xAngle);
MTH_tdxReal CAM_fn_xSetAngleInIntervalPiPi(MTH_tdxReal xAngle);
void *CAM_memcpy(void *p_vDst, void *p_vSrc, ubiS32 lSize);

/* ---- Fonctions d'autres modules pas encore recompilées ----
 * Celles qui rendent un octet sont déclarées rendre un mot : l'original peut laisser les bits de poids fort
 * quelconques, et l'appelant d'origine les élimine lui-même (extsb, clrlwi). Le code les convertit.
 * EN: ---- Functions from other modules not yet rewritten ----
 * Those that return a byte are declared as returning a word: the original may leave the high-order bits
 * arbitrary, and the original caller discards them itself (extsb, clrlwi). The code converts them. */
ubiU8 fn_ucGetFunctionUltraOperator(ubiS32 eFuncId);
ubiU8 fn_ucGetProcedureUltraOperator(ubiS32 eProcedureId);
void fn_vGetUltraOperatorPerso(ubiU8 ucOperator, HIE_tdstSuperObject *hSO, HIE_tdstSuperObject **p_hPerso);
tdstNodeInterpret *fn_p_stEvalTree(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam);
DNM_stDynamics *fn_p_stDynamGetDynamics(tdstDynam *p_stDynam);
DNM_tdstParsingDatas *fn_p_stDynamGetParsingDatas(tdstDynam *p_stDynam);
DNM_tdstReport *fn_pstGetDNMReport(HIE_tdstSuperObject *hSO);
HIE_tdstSuperObject *fn_h_SectInfoGetCurrentSector(void *p_stSectInfo);
char fn_cGetSectorCameraType(HIE_tdstSuperObject *hSector);
ubiU8 fn_bIsInFix(tdstEngineObject *p_stObject);
ubiU8 fn_bLevelHasTransitionMemory(void);
ubiS32 fn_lGetTransitionBloc(void);
void fn_vSectInfoInitForSingleCharacter(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stPos);
void fn_vGetViewportCoordinates(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc,
                                GLD_tdstViewportAttributes_ *p_stViewport);
void fn_vGetPersoSightAxisSystem(tdstCineinfo *p_stCineinfo, MTH3D_tdstVector *p_stSight,
                                 MTH3D_tdstVector *p_stFirst, MTH3D_tdstVector *p_stSecond);
void Erm_fn_ClearLastError(ubiU32 ulChannel);
void Erm_fn_v_UpdateLastError(ubiU16 uwModuleId, ubiU8 ucModuleId, ubiU32 ulChannel, ubiU16 uwErrorId,
                              ubiS32 lDebugLevel, ubiU8 ucOpenInfoWindow, ubiU8 ucStopForDebug, char *szMessage);
MTH_tdxReal GLI_xCreateCamera(GLI_tdstCamera **p_hCamera, ubiS32 lMode);
MTH_tdxReal GLI_xSetCameraAspectAndRatio(GLI_tdstCamera *p_stCam, MTH_tdxReal xAspect, MTH_tdxReal xRatio);
ubiS16 GLI_xSetViewportCamera(ubiS16 swDevice, ubiS16 swViewport, GLI_tdstCamera *p_stCam);
void HMU_fn_vSetMemoriesInTransition1Mode(void);
void HMU_fn_vSetMemoriesInTransition2Mode(void);
void HMU_fn_vSetMemoriesInLevelMode(void);
void GAM_fn_vSetEngineInLevelMode(void);
void MAT_fn_vGetRotationVectors(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stX, MTH3D_tdstVector *p_stY,
                                MTH3D_tdstVector *p_stZ);
void MAT_fn_vSetRotationVectors(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stX, MTH3D_tdstVector *p_stY,
                                MTH3D_tdstVector *p_stZ);
/* CAM, pas encore recompilées | EN: CAM, not yet rewritten */
void CAM_fn_vInitCompleteCineinfo(tdstCineinfo *p_stCineinfo);
void CAM_fn_vSetCineinfoWorkFromCurrent(tdstCineinfo *p_stCineinfo);
void CAM_fn_vSetCineinfoCurrentFromVisibility(tdstCineinfo *p_stCineinfo);
void CAM_fn_vInitCameraStructure(HIE_tdstSuperObject *hCamera, CAM_tdstUpdateCamera *p_stUpdate);
void CAM_fn_vComputeCineinfoWorkForAPosition(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stPos);
void CAM_fn_vComputeMovePos(CAM_tdstUpdateCamera *p_stUpdate);
ubiS32 CAM_fn_cDynChangeTheta(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stPos);
void CAM_fn_vComputeRealWantedPos(CAM_tdstUpdateCamera *p_stUpdate);
ubiS32 CAM_fn_cFindNewGoodIdealPos(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stPos, ubiS8 cFlags);
ubiS32 CAM_fn_cIsWantedPosIncorrect(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stPos, ubiS8 cFlags);
ubiS32 CAM_fn_cSendMultiSegment(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB,
                              MTH_tdxReal x1, MTH_tdxReal x2, ubiS32 lNb, tdstCineinfo *p_stCineinfo);
ubiS32 CAM_fn_cCanResetConstraintMoveVisFailure(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stPos);
void CAM_fn_vConstraintMoveAfterVisFailure(CAM_tdstUpdateCamera *p_stUpdate);
void CAM_fn_vComputeCameraSystemAxis(DNM_stDynamics *p_stDynamics, HIE_tdstSuperObject *hCamera,
                                     MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stTarget,
                                     MTH3D_tdstVector *p_stX, MTH3D_tdstVector *p_stY, MTH3D_tdstVector *p_stZ);
void CAM_fn_vLoadCameraConstants(void);
ubiS8 CAM_fn_cSendSegmentInDynamicWorld(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, HIE_tdstSuperObject *hSector,
                                        HIE_tdstSuperObject *hCamera, tdstCineinfo *p_stCineinfo);
ubiS32 COL_lHaveITakeSThgIntoTheMug(DNM_stMecObstacle *a_stObstacles, HIE_tdstSuperObject *hCharacter,
                                    MAT_tdstTransformation *p_stT1, MAT_tdstTransformation *p_stT0);
void fn_vSectInfoSetCurrentSector(void *p_stSectInfo, HIE_tdstSuperObject *hSector);
ubiS32 CAM_fn_cConstraintMoveCutTestAngle(CAM_tdstUpdateCamera *p_stUpdate, MTH_tdxReal xAngle);
void MEC_fn_vUpdateSpeed(HIE_tdstSuperObject *hSO);
void CAM_fn_vRemindSpeed(tdstCineinfo *p_stCineinfo, DNM_tdstMove *p_stMove);
void CAM_fn_vRemindPos(tdstCineinfo *p_stCineinfo, DNM_tdstMove *p_stMove);
void CAM_fn_vRemindTime(tdstCineinfo *p_stCineinfo, MTH_tdxReal xTime);
void CAM_fn_vUpdateGeneralCamera(CAM_tdstUpdateCamera *p_stUpdate);
void CAM_fn_vSendParametersToParsing(CAM_tdstUpdateCamera *p_stUpdate);
void MAT_fn_vRotateVector(MTH3D_tdstVector *p_stDst, MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stSrc);
void CAM_fn_vSetCineinfoWorkFromVisibility(tdstCineinfo *p_stCineinfo);
void CAM_fn_vComputeTargetedPersoPos(CAM_tdstUpdateCamera *p_stUpdate, HIE_tdstSuperObject *hPerso,
                                     MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stRealPos);
MTH_tdxReal CAM_fn_xComputeHorizontalAngle(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, MTH3D_tdstVector *p_stRef);
MTH_tdxReal CAM_fn_xComputeVerticalAngle(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, MTH3D_tdstVector *p_stRef);
void fn_vInitAveragePositionDatasIfNecessary(tdstCineinfo *p_stCineinfo);
void *MC_fn_hGetFirstMainCharNode(void);
HIE_tdstSuperObject *MC_fn_hGetCharacterInMainCharacterNode(void *hNode);
void GAM_fn_vChangeCharacterForMicro(HIE_tdstSuperObject *hSO);
void CAM_fn_vChangeAVectorParameter(tdstCineinfo *p_stCineinfo, MTH3D_tdstVector *p_stInit, MTH3D_tdstVector *p_stCurrent,
                                    MTH3D_tdstVector *p_stVisibility, MTH3D_tdstVector *p_stWork, ubiS32 lMode,
                                    ubiS32 lHow, MTH3D_tdstVector *p_stValue);
void CAM_fn_vComputeAnglesBetweenTwoVectors(tdstInternalStructurCineinfo *p_stInternal, MTH3D_tdstVector *p_stA,
                                            MTH3D_tdstVector *p_stB, MTH_tdxReal *p_xAlpha, MTH_tdxReal *p_xTheta,
                                            MTH3D_tdstVector *p_stRefAxisZ);
void CAM_fn_vBoundAngleWithTolerance(CAM_tdstUpdateCamera *p_stUpdate, MTH_tdxReal *p_xAngle, MTH_tdxReal *p_xBounded,
                                     MTH_tdxReal *p_xOther, MTH_tdxReal xWanted, MTH_tdxReal xShift);
void CAM_fn_vSetCineinfoVisibilityFromCurrent(tdstCineinfo *p_stCineinfo);
void CAM_fn_vUpdateTargetPosition(tdstCineinfo *p_stCineinfo);
void CAM_fn_vActualizeAViewport(ubiS32 lViewport);
HIE_tdstSuperObject *fn_h_StandardGameGetSuperObject(tdstStandardGame *p_stStdGame);
void fn_vOnAIErm_M_UpdateLastError(ubiU16 uwError, char *szMessage);
void fn_vTreatCameraHierarchy(HIE_tdstSuperObject *hCamera, ubiU8 bActive);
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);

/* ---- Fonctions de ce lot ---- | EN: ---- Functions of this batch ---- */
HIE_tdstSuperObject *CAM_fn_hGetActiveCamera(ubiS32 lViewport);
void CAM_fn_vAssignCameraToAViewport(ubiS32 lViewport, HIE_tdstSuperObject *hCamera);
void CAM_fn_vReInitCameras(void);
void CAM_fn_vActivateCamera(tdstCineinfo *p_stCineinfo, ubiS32 lMode, ubiU8 bActive);
void CAM_fn_vForceCameraPos(HIE_tdstSuperObject *hCamera, MTH3D_tdstVector *p_stPos);
void CAM_fn_vForceCameraTgt(HIE_tdstSuperObject *hCamera, MTH3D_tdstVector *p_stTarget, MTH3D_tdstVector *p_stRefAxisZ);
void CAM_fn_vMakeAsNewIdealPosition(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stPos);
void CAM_fn_vForceFailureVisibility(CAM_tdstUpdateCamera *p_stUpdate);
void CAM_fn_vComputeFailureVisibility(CAM_tdstUpdateCamera *p_stUpdate);
void CAM_fn_vComputeReferencePoint(CAM_tdstUpdateCamera *p_stUpdate);
void CAM_fn_vComputeTarget(CAM_tdstUpdateCamera *p_stUpdate);
void CAM_fn_vComputeMovePosWithDynTheta(CAM_tdstUpdateCamera *p_stUpdate);
void CAM_fn_vConstraintMoveCutAngles(CAM_tdstUpdateCamera *p_stUpdate);

/* Fonctions recompilées (vague 4) | EN: Rewritten functions (wave 4) */
void CAM_fn_vRemindTime(tdstCineinfo *p_stCineinfo, MTH_tdxReal xTime);
void CAM_fn_vCineinfoCopyClone(tdstEngineObject *p_stDst, tdstEngineObject *p_stSrc);
ACP_tdxBool CAM_fn_bPersoIsMoving(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stSpeed);
void CAM_fn_vComputeCineinfoWorkForAPosition(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stPosition);
void CAM_fn_vRotateCameraAxis(MTH3D_tdstVector *p_stV, MTH_tdxReal xAlpha, MTH_tdxReal xTheta,
                              MTH3D_tdstVector *p_stAxis);
void CAM_fn_vComputeRealWantedPos(CAM_tdstUpdateCamera *p_stUpdate);
ubiS8 CAM_fn_cCameraCantGoFailure(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB);
ubiS32 CAM_fnc_IsDirectionCorrect(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stDir, MTH_tdxReal xAngle,
                                  MTH_tdxReal xLimit, ubiS8 cFlags);
void CAM_fn_vTestBadDistance(CAM_tdstUpdateCamera *p_stUpdate);
void CAM_fn_vActualizeAViewport(ubiS32 lViewport);
void CAM_fn_vLoadCameraConstants(void);
void CAM_fn_vComputeRefAxis(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stAxis);
/* pas encore recompilées | EN: not yet rewritten */
void GLI_fn_vSetCameraMirrorMode(GLI_tdstCamera *p_stCam, ubiU8 ucMirrored);
void GLI_xGetCameraAspectAndRatio(GLI_tdstCamera *p_stCam, MTH_tdxReal *p_xAspect, MTH_tdxReal *p_xRatio);
double GLI_xSetCameraMatrix(GLI_tdstCamera *p_stCam, MAT_tdstTransformation *p_stMatrix);
ubiS16 GLI_xAdjustCameraToViewport(ubiS16 hDev, ubiS16 hVpt, GLI_tdstCamera *p_stCam);
void GEO_fn_vComputeCameraParametersForCulling(GLD_tdstViewportAttributes *p_stVpt, MTH_tdxReal xZFar);

/* ---- Vague 5 ---- | EN: ---- Wave 5 ---- */
/* Direction candidate d'une nouvelle position idéale (CAM_g_a_stPositionCandidates, 16 octets)
 * EN: Candidate direction of a new ideal position (CAM_g_a_stPositionCandidates, 16 bytes) */
typedef struct CAM_tdstPositionCandidate {
    MTH3D_tdstVector stDir;               /* +0x00 direction depuis le point de référence
                                           * EN: +0x00 direction from the reference point */
    MTH_tdxReal xPound;                   /* +0x0c poids (clé du tri ; supposé)
                                           * EN: +0x0c weight (sort key; assumed) */
} CAM_tdstPositionCandidate;
#define CAM_C_lMaxPositionCandidates 256
extern CAM_tdstPositionCandidate CAM_g_a_stPositionCandidates[CAM_C_lMaxPositionCandidates];
extern ubiU16 CAM_g_uwNbPositionCandidates;

int CAM_fni_ComparePositions(const void *p_vA, const void *p_vB);
ubiU32 CAM_fn_ulCineinfoSizeOf(void);
MTH_tdxReal Cam_fn_xComputeProjectionRail(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB);
MTH_tdxReal CAM_fnx_ComputePosPound(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stDir);
ubiS8 CAM_fn_cFindCorrectPosWithDir(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stDir,
                                    MTH3D_tdstVector *p_stPos, ubiS8 cFlags);
tdstNodeInterpret *CAM_fn_p_stIs(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult);
tdstNodeInterpret *CAM_fn_p_stSetIAFlags(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode);
tdstNodeInterpret *CAM_fn_p_stSetDNMFlags(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode);
tdstNodeInterpret *CAM_fn_p_stGetRealParameter(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                               tdstGetSetParam *p_stParam);
tdstNodeInterpret *CAM_fn_p_stChangeRealParameter(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode);
void Cam_fn_vComputeMovingOnRail(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stOut, MTH3D_tdstVector *p_stA,
                                 MTH3D_tdstVector *p_stB, MTH_tdxReal xDist);
tdstNodeInterpret *CAM_fn_p_stUpdatePosition2(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode);
tdstNodeInterpret *CAM_fn_p_stForceMovingOnRail(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode);
extern ubiS32 CAM_g_lRailDirection;

#endif
