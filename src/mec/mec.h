/*
 * mec.h — module MEC (mécanique des acteurs : vitesses, limites, tri des obstacles de collision).
 *
 * Structures du module DNM (DNM_stDynamics, DNM_stMecObstacle) : src/dnm/dnm_types.h.
 *
 * EN: mec.h — MEC module (actor mechanics: speeds, limits, sorting of collision obstacles).
 *
 * Structures of the DNM module (DNM_stDynamics, DNM_stMecObstacle): src/dnm/dnm_types.h.
 */
#ifndef R3_MEC_H
#define R3_MEC_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../mat/mat.h"
#include "../hie/hie.h"
#include "../gmt/gmt.h"
#include "../dnm/dnm_types.h"

/* DNM_stDynamics, DNM_stMecObstacle, compte rendu : src/dnm/dnm_types.h
 * EN: DNM_stDynamics, DNM_stMecObstacle, report: src/dnm/dnm_types.h */

/* ulFlags (noms supposés, d'après l'usage) | EN: ulFlags (assumed names, from usage) */
#define DNM_C_ulFlagImposeTranslation 0x80000000u   /* posé par MEC_vImposeTranslation
                                                     * EN: set by MEC_vImposeTranslation */
#define DNM_C_ulFlagNoPlatformLink 0x40000000u      /* l'acteur ne peut pas être attaché à une plate-forme
                                                     * EN: the actor cannot be attached to a platform */
#define DNM_C_ulFlagImposeRotation 0x20000000u      /* posé par MEC_vImposeRotationVector
                                                     * EN: set by MEC_vImposeRotationVector */
#define DNM_C_ulFlagLimitZ 0x10000000u              /* position limitée selon Z (m_stLimit.xZ)
                                                     * EN: position limited along Z (m_stLimit.xZ) */
#define DNM_C_ulFlagLimitY 0x08000000u
#define DNM_C_ulFlagLimitX 0x04000000u
#define DNM_C_ulFlagsLimit (DNM_C_ulFlagLimitX | DNM_C_ulFlagLimitY | DNM_C_ulFlagLimitZ)
#define DNM_C_ulFlagOwnSlideAndRebound 0x00000080u  /* glissement/rebond propres à l'acteur (nom supposé)
                                                     * EN: actor's own slide/rebound (assumed name) */
/* drapeaux qui, posés, empêchent de considérer l'acteur immobile (rôle exact inconnu)
 * EN: flags that, when set, prevent the actor from being considered motionless (exact role unknown) */
#define DNM_C_ulFlagsMoving1 (0x00000004u | 0x00000001u | 0x000E0000u | 0x00700000u)
#define DNM_C_ulFlagsMovingOnGround (0x00000400u | 0x00000800u | 0x03800000u)

/* ulEndFlags (noms supposés) | EN: ulEndFlags (assumed names) */
#define DNM_C_ulEndFlagMechanicsLocked 0x00000080u  /* rotation et translation imposées ignorées
                                                     * EN: imposed rotation and translation ignored */
#define DNM_C_ulEndFlagNoGravity 0x00008000u
#define DNM_C_ulEndFlagOnPlatform 0x00000004u
#define DNM_C_ulEndFlagOnGround 0x00000002u


/* m_xType : 7 et 8 sont traités ensemble par le tri des obstacles (rôle exact inconnu) ; 99 = écarté
 * EN: m_xType: 7 and 8 are treated together by the obstacle sorting (exact role unknown); 99 = discarded */
#define DNM_C_xObsType7 7
#define DNM_C_xObsType8 8
#define DNM_C_xObsDeleted 99
/* m_ulFlags */
#define DNM_C_ulObsFlagKeepWall 0x00000004u         /* mur à ne pas écarter (nom supposé)
                                                     * EN: wall not to be discarded (assumed name) */

/* Bits d'identifiant de matériau de collision (GMT_tdxMask) utilisés ici — noms supposés
 * EN: Collision material identifier bits (GMT_tdxMask) used here — assumed names */
#define GMT_C_xIdNoGroundCollision 0x0010
#define GMT_C_xIdGi 0x0020
#define GMT_C_xIdGiTwoSided 0x8000
#define GMT_C_xIdClimb 0x0040

ACP_tdxBool MEC_fn_bCeilObstacle(DNM_stDynamics *p_stDyn, DNM_stMecObstacle *p_stObs);
ACP_tdxBool MEC_fn_bDetectStep(DNM_stDynamics *p_stDyn, ubiS32 lNbObs, DNM_stMecObstacle *a_stObs,
                               DNM_stMecObstacle *p_stRefObs, MTH3D_tdstVector *p_stDirection);
ACP_tdxBool MEC_fn_bGroundNormal(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stNormal);
ACP_tdxBool MEC_fn_bNoMove(DNM_stDynamics *p_stDyn);
ACP_tdxBool MEC_fn_bWallNormal(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stNormal);
HIE_tdstSuperObject *MEC_fn_hGetFatherActor(HIE_tdstSuperObject *hSO);
void MEC_fn_vAdditionnalTranslation(DNM_stDynamics *p_stDyn);
void MEC_fn_vAdjustScaleVector(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stVector);
void MEC_fn_vComputeInertiaTranslation(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT);
void MEC_fn_vComputeSpeed(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT);
void MEC_fn_vComputeStream(MTH3D_tdstVector *p_stStream, DNM_stDynamics *p_stDyn, MTH_tdxReal xDT, ubiU8 bSlide);
void MEC_fn_vDeleteGiBackFace(ubiS32 lNbObs, DNM_stMecObstacle *a_stObs, DNM_stDynamics *p_stDyn,
                              MTH3D_tdstVector *p_stDirection);
void MEC_fn_vDeleteHangingObstacle(ubiS32 lNbObs, DNM_stMecObstacle *a_stObs, DNM_stDynamics *p_stDyn);
void MEC_fn_vDeleteNoCollidedGroundFace(ubiS32 lNbObs, DNM_stMecObstacle *a_stObs, DNM_stDynamics *p_stDyn);
void MEC_fn_vDeleteNullTranslationObstacle(ubiS32 lNbObs, DNM_stMecObstacle *a_stObs);
void MEC_fn_vDeleteOnGroundBackFace(ubiS32 lNbObs, DNM_stMecObstacle *a_stObs, DNM_stDynamics *p_stDyn,
                                    MTH3D_tdstVector *p_stDirection, DNM_stMecObstacle *p_stGround);
void MEC_fn_vDeleteUnderGroundWall(ubiS32 lNbObs, DNM_stMecObstacle *a_stObs, DNM_stDynamics *p_stDyn,
                                   DNM_stMecObstacle *p_stGround);
void MEC_fn_vDeleteWallEdge(ubiS32 lNbObs, DNM_stMecObstacle *a_stObs, DNM_stDynamics *p_stDyn);
void MEC_fn_vGravitySpeed(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT);
void MEC_fn_vNormalMode(DNM_stDynamics *p_stDyn, ubiS32 lNbFrame);
void MEC_fn_vPositionLimit(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stLimitPosition);
void MEC_fn_vRoundVector(MTH3D_tdstVector *p_stVector, MTH_tdxReal xStep);
void MEC_fn_vSetPlatformLink(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hPlatform);
void MEC_fn_vSlowMode(DNM_stDynamics *p_stDyn, ubiS32 lNbFrame);
void MEC_fn_vTranslateMatrixOn(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stTranslation);
MTH_tdxReal MEC_fn_xGetRebound(DNM_stDynamics *p_stDyn, DNM_stMecObstacle *p_stObs);
MTH_tdxReal MEC_fn_xGetSlide(DNM_stDynamics *p_stDyn, DNM_stMecObstacle *p_stObs);
void MEC_vImposeRotationVector(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ,
                               MTH3D_tdstVector *p_stK);
void MEC_vImposeTranslation(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stTranslation);

/* ulEndFlags (suite, noms supposés) | EN: ulEndFlags (continued, assumed names) */
#define DNM_C_ulEndFlagCrashed 0x00080000u        /* écrasé entre un sol et un plafond
                                                   * EN: crushed between a ground and a ceiling */
#define DNM_C_ulEndFlagReportCharacter 0x00004000u /* veut le compte rendu des personnages touchés
                                                    * EN: wants the report of the touched characters */
#define DNM_C_ulEndFlagTilted 0x00000004u         /* même bit que DNM_C_ulEndFlagOnPlatform : inclinaison à annuler
                                                   * EN: same bit as DNM_C_ulEndFlagOnPlatform: tilt to be cancelled */
#define DNM_C_ulEndFlagComputeInverse 0x00000800u  /* l'inverse de la matrice de repère est à recalculer
                                                    * EN: the inverse of the reference matrix must be recomputed */
#define DNM_C_ulEndFlagNoInertiaCorrection 0x00000010u /* ne pas retirer la translation d'inertie (supposé)
                                                        * EN: do not remove the inertia translation (assumed) */
#define DNM_C_ulEndFlagSlideActive 0x00020000u    /* glissement en cours (supposé) | EN: slide in progress (assumed) */

/* ulFlags (suite, noms supposés) : vitesses par axe, exprimées dans le repère local sauf si « absolue »
 * EN: ulFlags (continued, assumed names): per-axis speeds, expressed in the local frame unless "absolute" */
#define DNM_C_ulFlagImposeX 0x00020000u
#define DNM_C_ulFlagImposeY 0x00040000u
#define DNM_C_ulFlagImposeZ 0x00080000u
#define DNM_C_ulFlagImposeAbsolute 0x00004000u
#define DNM_C_ulFlagProposeX 0x00100000u
#define DNM_C_ulFlagProposeY 0x00200000u
#define DNM_C_ulFlagProposeZ 0x00400000u
#define DNM_C_ulFlagProposeAbsolute 0x00008000u
#define DNM_C_ulFlagAddX 0x00800000u
#define DNM_C_ulFlagAddY 0x01000000u
#define DNM_C_ulFlagAddZ 0x02000000u
#define DNM_C_ulFlagAddAbsolute 0x00010000u
#define DNM_C_ulFlagInertia 0x00000400u
#define DNM_C_ulFlagSlide 0x00000020u
#define DNM_C_ulFlagPlatformOnCeil 0x00000010u    /* l'acteur s'accroche aux plates-formes par un plafond
                                                   * EN: the actor clings to platforms by a ceiling */
#define DNM_C_ulFlagPlatformOnWall 0x00000040u    /* … par un mur | EN: … by a wall */

/* m_ulFlags d'un obstacle (suite) | EN: m_ulFlags of an obstacle (continued) */
#define DNM_C_ulObsFlagActor 0x00000002u          /* l'obstacle est un acteur (nom supposé)
                                                   * EN: the obstacle is an actor (assumed name) */

/* État de la collision de l'acteur en cours de traitement (globale, disposition partielle supposée)
 * EN: Collision state of the actor being processed (global, partial assumed layout) */
typedef struct MEC_tdstCollideState {
    ubiU32 ulFlags;                             /* +0x000 MEC_C_ulCollideState… */
    DNM_stMecObstacle stLastObstacle;           /* +0x004 dernier obstacle (recopié dans le compte rendu)
                                                 * EN: +0x004 last obstacle (copied into the report) */
    DNM_stMecObstacle stGround;                 /* +0x06c sol (bit 0x1) | EN: +0x06c ground (bit 0x1) */
    DNM_stMecObstacle stWall;                   /* +0x0d4 mur (bit 0x4) | EN: +0x0d4 wall (bit 0x4) */
    DNM_stMecObstacle stObstacle;               /* +0x13c obstacle retenu (personnage, bit 0x10000)
                                                 * EN: +0x13c retained obstacle (character, bit 0x10000) */
    DNM_stMecObstacle stWater;                  /* +0x1a4 eau (bit 0x40, supposé)
                                                 * EN: +0x1a4 water (bit 0x40, assumed) */
    DNM_stMecObstacle stCeil;                   /* +0x20c plafond (bit 0x10) ; taille totale d'après
                                                   DNM_fn_vDynamicsInitDefault (memset de 0x274)
                                                   EN: +0x20c ceiling (bit 0x10); total size from
                                                   DNM_fn_vDynamicsInitDefault (memset of 0x274) */
} MEC_tdstCollideState;
R3_CHECK_OFFSET(MEC_tdstCollideState, stObstacle, 0x13c);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(MEC_tdstCollideState) == 0x274, "MEC_tdstCollideState");
#endif
extern MEC_tdstCollideState MEC_g_stCollideState;

/* Fonctions avec appels (mec.c) | EN: Functions with calls (mec.c) */
void MEC_fn_vDeleteClimbBackFace(ubiS32 lNbObs, DNM_stMecObstacle *a_stObs, DNM_stDynamics *p_stDyn,
                                 MTH3D_tdstVector *p_stDirection);
ACP_tdxBool MEC_fn_vBasePlatformManagement(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO);
ACP_tdxBool MEC_fn_bMainActor(HIE_tdstSuperObject *hSO);
ACP_tdxBool MEC_fn_bCanCrashActor(DNM_stMecObstacle *p_stObs);
ACP_tdxBool MEC_fn_bDynamicsNeedCollide(DNM_stDynamics *p_stDyn);
void MEC_fn_vSetInitialFrameTranslation(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stTranslation);
void MEC_fn_vImposeRotation(DNM_stDynamics *p_stDyn);
void MEC_fn_vForcePlatformLink(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hPlatform);
void MEC_fn_vFreePlatformLink(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO);
void MEC_fn_vCorrectMatrix(DNM_stDynamics *p_stDyn, MAT_tdstTransformation *p_stT);
void MEC_fn_vAddStream(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT, ubiU8 bSlide);
void MEC_fn_vUpdatePlatform(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MAT_tdstTransformation *p_stA,
                            MAT_tdstTransformation *p_stB);
void MEC_fn_vRepeatMove(DNM_stDynamics *p_stDyn);
void MEC_vImposeRotationMatrix(DNM_stDynamics *p_stDyn, MAT_tdstTransformation *p_stT);
void MEC_fn_vCancelTilt(DNM_stDynamics *p_stDyn);
void MEC_fn_vReportCollideActor(HIE_tdstSuperObject *hSO, DNM_stMecObstacle *p_stObs);
void MEC_fn_vCrashAnalysis(DNM_stDynamics *p_stDyn, ubiS32 lNbObs, DNM_stMecObstacle *a_stObs);
void MEC_fn_vProposeSpeed(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT, MAT_tdstTransformation *p_stA,
                          MAT_tdstTransformation *p_stB);
void MEC_fn_vImposeSpeed(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT, MAT_tdstTransformation *p_stA,
                         MAT_tdstTransformation *p_stB);
void MEC_fn_vAddSpeed(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT, MAT_tdstTransformation *p_stA,
                      MAT_tdstTransformation *p_stB);
void MEC_fn_vInertiaCoeff(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT, MTH_tdxReal xCoeffX, MTH_tdxReal xCoeffY,
                          MTH_tdxReal xCoeffZ, MAT_tdstTransformation *p_stA, MAT_tdstTransformation *p_stB);
void MEC_fn_vSpeedLimit(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT, MAT_tdstTransformation *p_stA,
                        MAT_tdstTransformation *p_stB);
void MEC_fn_vAdjustScaleData(DNM_stDynamics *p_stDyn, MAT_tdstTransformation *p_stA, MAT_tdstTransformation *p_stB);
void MEC_fn_vInertia(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT, MAT_tdstTransformation *p_stA,
                     MAT_tdstTransformation *p_stB);

MTH_tdxReal MEC_fn_xConvertScale(MTH_tdxReal xValue, ubiU8 bFrameRate);
void MEC_fn_vInitMatrix(DNM_stDynamics *p_stDyn);
void MEC_fn_vImposeActorMatrix(HIE_tdstSuperObject *hSO);
void MEC_fn_vUpdateSpeed(HIE_tdstSuperObject *hSO);
void MEC_vTurnAroundZAxis(DNM_stDynamics *p_stDyn, MTH_tdxReal xAngle);
void MEC_fn_vFillCollisionReport(DNM_stDynamics *p_stDyn);
void MEC_fn_vAdjustSpeed(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT);
ubiS32 MEC_fn_lComputeCall(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MTH_tdxReal xDT, MTH_tdxReal xRate);
void MEC_vInitTranslation(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stTranslation);
/* fonctions d'autres modules pas encore recompilées | EN: functions of other modules not yet rewritten */
struct tdstDynam;
DNM_stDynamics *fn_p_stDynamGetDynamics(struct tdstDynam *p_stDynam);
ACP_tdxBool fn_bStandardGameIsAPlatform(HIE_tdstSuperObject *hSO);
ubiU32 fn_ulStandardGameGetCustomBitsSO(HIE_tdstSuperObject *hSO);
DNM_stDynamics *fn_p_stDynamGetDynamicsSO(HIE_tdstSuperObject *hSO);
void fn_vReputCharacterSuperObjectAtTheWorld(HIE_tdstSuperObject *hSO);
void MEC_fn_vDynamicComputeAbsoluteMatrix(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO,
                                          MAT_tdstTransformation *p_stA, MAT_tdstTransformation *p_stB,
                                          MAT_tdstTransformation *p_stPlatformMatrix);

/* Vague 5 | EN: Wave 5 */
void MEC_vImposeRelativeRotation(DNM_stDynamics *p_stDyn, MTH3D_tdstMatrix *p_stRotation);
void MEC_fn_vComputeCollisionTranslation(ubiS32 lNbObs, DNM_stMecObstacle *a_stObs, MTH3D_tdstVector *p_stMove);
void MEC_fn_vGroundGuess(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT);
void MEC_fn_vOrient(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stDirection);
void MEC_fn_vBaseObstacleManagement(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MTH_tdxReal xDT);
ACP_tdxBool MEC_fn_bCollision(ubiS32 *p_lNbObs, DNM_stMecObstacle *a_stObs, DNM_stDynamics *p_stDyn,
                              HIE_tdstSuperObject *hSO, MAT_tdstTransformation *p_stPrevious,
                              MAT_tdstTransformation *p_stCurrent, ubiU8 bFlag);
void MEC_fn_vEdgeAnalysis(DNM_stDynamics *p_stDyn, ubiS32 lNbObs, DNM_stMecObstacle *a_stObs,
                          DNM_stMecObstacle *p_stRefObs);
void MEC_vTurnAbsolute(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stDirection);
DNM_stMecObstacle *MEC_fn_pSelectGround(DNM_stDynamics *p_stDyn, ubiS32 lNbObs, DNM_stMecObstacle *a_stObs,
                                        MTH3D_tdstVector *p_stDirection, ubiU8 *p_bFirst);
void MEC_fn_vAddTiltSpeed(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT);
void MEC_fn_vDeleteBaseBackFace(ubiS32 lNbObs, DNM_stMecObstacle *a_stObs, DNM_stDynamics *p_stDyn);
extern MTH3D_tdstVector MEC_g_stFrameMove;
extern ubiS32 MEC_g_lBackFaceCounter;
extern MTH_tdxReal MEC_g_xBackFaceHeight;
void MEC_fn_vReportCollision(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, ubiS32 lFlag, DNM_stMecObstacle *p_stObs,
                             ubiS32 lUnused);
ubiS32 MEC_fn_EdgeAnalysisForCliff(DNM_stDynamics *p_stDyn, ubiS32 lNbObs, DNM_stMecObstacle *a_stObs);
extern ubiS32 MEC_g_lCliffAnalysisCounter;
extern ubiS32 MEC_g_lMaxNbObstacles;
extern ubiS32 MEC_g_lWallSlideMode;
void MEC_fn_vWallObstacleManagement(MTH3D_tdstVector *p_stOut, DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stMove,
                                    MTH3D_tdstVector *p_stNormal, MTH3D_tdstVector *p_stUp, MTH_tdxReal xDT,
                                    ubiU8 bSlide);
extern ubiU8 MEC_g_bStopAtMainActor;
ACP_tdxBool MEC_fn_vComputeAdjustVector(MTH3D_tdstVector *p_stOut, DNM_stDynamics *p_stDyn, ubiS32 lNbObs,
                                        DNM_stMecObstacle *a_stObs, ubiS32 lFirst);
/* Vague 7 (mec_obstacles_v7.c) | EN: Wave 7 (mec_obstacles_v7.c) */
void MEC_fn_vGiObstacleManagement(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MTH_tdxReal xDT);
void MEC_fn_vClimbObstacleManagement(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MTH_tdxReal xDT);
/* Vague 12 (mec_mechanics_v8.c) | EN: Wave 12 (mec_mechanics_v8.c) */
void MEC_fn_vSwimObstacleManagement(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MTH_tdxReal xDT);
void MEC_fn_vCollideBaseMechanic(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, ubiS32 lNbObs,
                                 DNM_stMecObstacle *a_stObs, MTH_tdxReal xDT);

#endif
