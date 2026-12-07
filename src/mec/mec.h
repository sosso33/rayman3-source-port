/*
 * mec.h — module MEC (mécanique des acteurs : vitesses, limites, tri des obstacles de collision).
 *
 * Structures du module DNM (pas encore d'en-tête) — à déplacer dans src/dnm.
 * Écart avec les templates (le code fait foi) : DNM_tdstDynamicsBaseBlock contient deux MAT_tdstTransformation,
 * qui font 0x54 octets et non 0x50 (voir mat.h). D'où, par rapport au template : m_stCurrentMatrix en +0xcc
 * (et non +0xc8), m_stImposeRotationMatrix en +0x120, bloc avancé en +0x14c (et non +0x144), bloc complexe
 * en +0x1d4, m_hPlatform en +0x27c. Vérifié par les accès : type de la matrice courante en +0xcc, translation
 * courante en +0x100, translation précédente en +0xac, plate-forme en +0x27c.
 * DNM_stMecObstacle n'a pas de template : disposition déduite des accès (taille 0x68).
 */
#ifndef R3_MEC_H
#define R3_MEC_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../mat/mat.h"
#include "../hie/hie.h"
#include "../gmt/gmt.h"

/* Bloc de mécanique d'un acteur (DNM_tdstDynamicsBaseBlock + AdvancedBlock + ComplexBlock, à plat) */
typedef struct DNM_stDynamics {
    /* bloc de base */
    ubiS32 m_lObjectType;                       /* +0x000 */
    void *m_pCurrentIdCard;                     /* +0x004 */
    ubiU32 ulFlags;                             /* +0x008 DNM_C_ulFlag… */
    ubiU32 ulEndFlags;                          /* +0x00c DNM_C_ulEndFlag… */
    MTH_tdxReal m_xGravity;                     /* +0x010 */
    MTH_tdxReal m_xSlopeLimit;                  /* +0x014 */
    MTH_tdxReal m_xCosSlope;                    /* +0x018 cosinus de la pente limite : sol si Nz >= cos */
    MTH_tdxReal m_xSlide;                       /* +0x01c */
    MTH_tdxReal m_xRebound;                     /* +0x020 */
    MTH3D_tdstVector m_stImposeSpeed;           /* +0x024 */
    MTH3D_tdstVector m_stProposeSpeed;          /* +0x030 */
    MTH3D_tdstVector m_stPreviousSpeed;         /* +0x03c */
    MTH3D_tdstVector m_stScale;                 /* +0x048 */
    MTH3D_tdstVector m_stSpeedAnim;             /* +0x054 */
    MTH3D_tdstVector m_stSafeTranslation;       /* +0x060 */
    MTH3D_tdstVector m_stAddTranslation;        /* +0x06c */
    MAT_tdstTransformation m_stPreviousMatrix;  /* +0x078 */
    MAT_tdstTransformation m_stCurrentMatrix;   /* +0x0cc */
    MTH3D_tdstMatrix m_stImposeRotationMatrix;  /* +0x120 */
    ubiU8 m_ucNbFrame;                          /* +0x144 */
    void *m_pstReport;                          /* +0x148 */
    /* bloc avancé (+0x14c) */
    MTH_tdxReal m_xInertiaX;                    /* +0x14c */
    MTH_tdxReal m_xInertiaY;                    /* +0x150 */
    MTH_tdxReal m_xInertiaZ;                    /* +0x154 */
    MTH_tdxReal m_xStreamPriority;              /* +0x158 */
    MTH_tdxReal m_xStreamFactor;                /* +0x15c */
    MTH_tdxReal m_xSlideFactorX;                /* +0x160 */
    MTH_tdxReal m_xSlideFactorY;                /* +0x164 */
    MTH_tdxReal m_xSlideFactorZ;                /* +0x168 */
    MTH_tdxReal m_xPreviousSlide;               /* +0x16c */
    MTH3D_tdstVector m_stMaxSpeed;              /* +0x170 */
    MTH3D_tdstVector m_stStreamSpeed;           /* +0x17c */
    MTH3D_tdstVector m_stAddSpeed;              /* +0x188 */
    MTH3D_tdstVector m_stLimit;                 /* +0x194 */
    MTH3D_tdstVector m_stCollisionTranslation;  /* +0x1a0 */
    MTH3D_tdstVector m_stInertiaTranslation;    /* +0x1ac */
    MTH3D_tdstVector m_stGroundNormal;          /* +0x1b8 */
    MTH3D_tdstVector m_stWallNormal;            /* +0x1c4 */
    ubiU8 m_cCollideCounter;                    /* +0x1d0 */
    /* bloc complexe (+0x1d4) */
    MTH_tdxReal m_xTiltIntensity;               /* +0x1d4 */
    MTH_tdxReal m_xTiltInertia;                 /* +0x1d8 */
    MTH_tdxReal m_xTiltOrigin;                  /* +0x1dc */
    MTH_tdxReal m_xTiltAngle;                   /* +0x1e0 */
    MTH_tdxReal m_xHangingLimit;                /* +0x1e4 */
    MTH3D_tdstVector m_stContact;               /* +0x1e8 */
    MTH3D_tdstVector m_stFallTranslation;       /* +0x1f4 */
    ubiU8 m_stExternalDatas[0x7c];              /* +0x200 tdstMACDPID (non utilisé ici) */
    HIE_tdstSuperObject *m_hPlatform;           /* +0x27c */
} DNM_stDynamics;
R3_CHECK_OFFSET(DNM_stDynamics, m_xCosSlope, 0x18);
R3_CHECK_OFFSET(DNM_stDynamics, m_stPreviousSpeed, 0x3c);
R3_CHECK_OFFSET(DNM_stDynamics, m_stAddTranslation, 0x6c);
R3_CHECK_OFFSET(DNM_stDynamics, m_stPreviousMatrix, 0x78);
R3_CHECK_OFFSET(DNM_stDynamics, m_stCurrentMatrix, 0xcc);
R3_CHECK_OFFSET(DNM_stDynamics, m_stImposeRotationMatrix, 0x120);
R3_CHECK_OFFSET(DNM_stDynamics, m_xStreamPriority, 0x158);
R3_CHECK_OFFSET(DNM_stDynamics, m_xPreviousSlide, 0x16c);
R3_CHECK_OFFSET(DNM_stDynamics, m_stStreamSpeed, 0x17c);
R3_CHECK_OFFSET(DNM_stDynamics, m_stLimit, 0x194);
R3_CHECK_OFFSET(DNM_stDynamics, m_stInertiaTranslation, 0x1ac);
R3_CHECK_OFFSET(DNM_stDynamics, m_stGroundNormal, 0x1b8);
R3_CHECK_OFFSET(DNM_stDynamics, m_xHangingLimit, 0x1e4);
R3_CHECK_OFFSET(DNM_stDynamics, m_hPlatform, 0x27c);

/* ulFlags (noms supposés, d'après l'usage) */
#define DNM_C_ulFlagImposeTranslation 0x80000000u   /* posé par MEC_vImposeTranslation */
#define DNM_C_ulFlagNoPlatformLink 0x40000000u      /* l'acteur ne peut pas être attaché à une plate-forme */
#define DNM_C_ulFlagImposeRotation 0x20000000u      /* posé par MEC_vImposeRotationVector */
#define DNM_C_ulFlagLimitZ 0x10000000u              /* position limitée selon Z (m_stLimit.xZ) */
#define DNM_C_ulFlagLimitY 0x08000000u
#define DNM_C_ulFlagLimitX 0x04000000u
#define DNM_C_ulFlagsLimit (DNM_C_ulFlagLimitX | DNM_C_ulFlagLimitY | DNM_C_ulFlagLimitZ)
#define DNM_C_ulFlagOwnSlideAndRebound 0x00000080u  /* glissement/rebond propres à l'acteur (nom supposé) */
/* drapeaux qui, posés, empêchent de considérer l'acteur immobile (rôle exact inconnu) */
#define DNM_C_ulFlagsMoving1 (0x00000004u | 0x00000001u | 0x000E0000u | 0x00700000u)
#define DNM_C_ulFlagsMovingOnGround (0x00000400u | 0x00000800u | 0x03800000u)

/* ulEndFlags (noms supposés) */
#define DNM_C_ulEndFlagMechanicsLocked 0x00000080u  /* rotation et translation imposées ignorées */
#define DNM_C_ulEndFlagNoGravity 0x00008000u
#define DNM_C_ulEndFlagOnPlatform 0x00000004u
#define DNM_C_ulEndFlagOnGround 0x00000002u

/* Obstacle rencontré pendant la collision (taille 0x68) */
typedef struct DNM_stMecObstacle {
    MTH_tdxReal m_xRate;                        /* +0x00 instant du choc (0 … 1) */
    MTH3D_tdstVector m_stNorm;                  /* +0x04 normale de la face */
    MTH3D_tdstVector m_stContact;               /* +0x10 point de contact */
    GMT_tdstGameMaterial *m_hMyMaterial;        /* +0x1c */
    GMT_tdstGameMaterial *m_hCollidedMaterial;  /* +0x20 */
    HIE_tdstSuperObject *m_hSupObj;             /* +0x24 supposé */
    ubiU32 m_ulFlags;                           /* +0x28 DNM_C_ulObsFlag… */
    ubiS16 m_xOtherType;                        /* +0x2c non utilisé ici */
    ubiS16 m_xType;                             /* +0x2e DNM_C_xObs… ; DNM_C_xObsDeleted = écarté */
    MTH3D_tdstVector m_stTranslation;           /* +0x30 */
    ubiU8 aOtherFields[0x18];                   /* +0x3c non utilisés ici */
    MTH_tdxReal m_xZoneRadius;                  /* +0x54 rayon de la zone de collision (nom supposé) */
    ubiU8 aOtherFields2[0x10];                  /* +0x58 non utilisés ici */
} DNM_stMecObstacle;
R3_CHECK_OFFSET(DNM_stMecObstacle, m_hCollidedMaterial, 0x20);
R3_CHECK_OFFSET(DNM_stMecObstacle, m_ulFlags, 0x28);
R3_CHECK_OFFSET(DNM_stMecObstacle, m_xType, 0x2e);
R3_CHECK_OFFSET(DNM_stMecObstacle, m_stTranslation, 0x30);
R3_CHECK_OFFSET(DNM_stMecObstacle, m_xZoneRadius, 0x54);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(DNM_stMecObstacle) == 0x68, "DNM_stMecObstacle");
#endif

/* m_xType : 7 et 8 sont traités ensemble par le tri des obstacles (rôle exact inconnu) ; 99 = écarté */
#define DNM_C_xObsType7 7
#define DNM_C_xObsType8 8
#define DNM_C_xObsDeleted 99
/* m_ulFlags */
#define DNM_C_ulObsFlagKeepWall 0x00000004u         /* mur à ne pas écarter (nom supposé) */

/* Bits d'identifiant de matériau de collision (GMT_tdxMask) utilisés ici — noms supposés */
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

/* ulEndFlags (suite, noms supposés) */
#define DNM_C_ulEndFlagCrashed 0x00080000u        /* écrasé entre un sol et un plafond */
#define DNM_C_ulEndFlagReportCharacter 0x00004000u /* veut le compte rendu des personnages touchés */
#define DNM_C_ulEndFlagTilted 0x00000004u         /* même bit que DNM_C_ulEndFlagOnPlatform : inclinaison à annuler */
#define DNM_C_ulEndFlagComputeInverse 0x00000800u  /* l'inverse de la matrice de repère est à recalculer */
#define DNM_C_ulEndFlagNoInertiaCorrection 0x00000010u /* ne pas retirer la translation d'inertie (supposé) */
#define DNM_C_ulEndFlagSlideActive 0x00020000u    /* glissement en cours (supposé) */

/* ulFlags (suite, noms supposés) : vitesses par axe, exprimées dans le repère local sauf si « absolue » */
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
#define DNM_C_ulFlagPlatformOnCeil 0x00000010u    /* l'acteur s'accroche aux plates-formes par un plafond */
#define DNM_C_ulFlagPlatformOnWall 0x00000040u    /* … par un mur */

/* m_ulFlags d'un obstacle (suite) */
#define DNM_C_ulObsFlagActor 0x00000002u          /* l'obstacle est un acteur (nom supposé) */

/* État de la collision de l'acteur en cours de traitement (globale, disposition partielle supposée) */
typedef struct MEC_tdstCollideState {
    ubiU32 ulFlags;                             /* +0x000 MEC_C_ulCollideState… */
    ubiU8 aUnknown004[0x138];
    DNM_stMecObstacle stObstacle;               /* +0x13c obstacle retenu */
} MEC_tdstCollideState;
R3_CHECK_OFFSET(MEC_tdstCollideState, stObstacle, 0x13c);
extern MEC_tdstCollideState MEC_g_stCollideState;

/* Fonctions avec appels (mec.c) */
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

/* fonctions d'autres modules pas encore recompilées */
MTH_tdxReal MEC_fn_xConvertScale(MTH_tdxReal xValue, ubiU8 bInverse);
ACP_tdxBool fn_bStandardGameIsAPlatform(HIE_tdstSuperObject *hSO);
ubiU32 fn_ulStandardGameGetCustomBitsSO(HIE_tdstSuperObject *hSO);
DNM_stDynamics *fn_p_stDynamGetDynamicsSO(HIE_tdstSuperObject *hSO);
void fn_vReputCharacterSuperObjectAtTheWorld(HIE_tdstSuperObject *hSO);
void MEC_fn_vDynamicComputeAbsoluteMatrix(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO,
                                          MAT_tdstTransformation *p_stA, MAT_tdstTransformation *p_stB,
                                          MAT_tdstTransformation *p_stPlatformMatrix);

#endif
