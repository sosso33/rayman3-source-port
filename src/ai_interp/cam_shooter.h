/*
 * cam_shooter.h — types de la caméra « shooter » (CSH) partagés : structure CAM_Shooter (une par fenêtre de
 * rendu), paramètres communs, globales. Code : src/ai_interp/cam_shooter.c ; procédures d'initialisation de l'IA
 * (fn_p_Init…Mode) : src/ai_fn*.
 */
#ifndef CAM_SHOOTER_H
#define CAM_SHOOTER_H
#include "ai_interp.h"
#include "../cam/cam.h"

/* Caméra shooter (684 octets ; une par fenêtre de rendu) — vue partielle */
#define CSH_C_lMaxMainActors 4
#define CSH_C_lNbDsgVarKinds 5
#define CSH_C_lNbDsgVarsPerKind 5
typedef struct CAM_Shooter {
    char *a_a_pDsgVar[CSH_C_lNbDsgVarKinds][CSH_C_lNbDsgVarsPerKind]; /* +0x000 variables de conception
                                                                         inscrites (fn_p_RegisterDesignVar) */
    ubiU8 aUnknown064[0x74 - 0x64];
    HIE_tdstSuperObject *a_hMainActor[CSH_C_lMaxMainActors]; /* +0x074 */
    HIE_tdstSuperObject *a_hSkin[CSH_C_lMaxMainActors];      /* +0x084 apparence de chaque acteur */
    ubiS16 wNbMainActors;                  /* +0x094 */
    ubiU8 aUnknown096[0xa4 - 0x96];
    MTH3D_tdstVector *p_stTargetPosition;  /* +0x0a4 position suivie (supposé) */
    ubiU8 aUnknown0a8[0xb8 - 0xa8];
    MTH3D_tdstVector stCameraPosition;     /* +0x0b8 position de la caméra (supposé) */
    ubiU8 aUnknown0c4[0xd0 - 0xc4];
    MTH3D_tdstVector stDirection;          /* +0x0d0 direction de la caméra vers la cible (supposé) */
    ubiU8 aUnknown0dc[0xe8 - 0xdc];
    MTH3D_tdstVector stLastObstacleNormal; /* +0x0e8 (supposé) */
    ubiU8 aUnknown0f4[0x19c - 0xf4];
    MTH3D_tdstVector stShiftDirection;     /* +0x19c (supposé) */
    ubiU8 aUnknown1a8[0x1bc - 0x1a8];
    MTH_tdxReal xDistance;                 /* +0x1bc */
    MTH_tdxReal xHeight;                   /* +0x1c0 */
    MTH_tdxReal xHeightFactor;             /* +0x1c4 */
    ubiU8 aUnknown1c8[0x1cc - 0x1c8];
    MTH_tdxReal xAngle;                    /* +0x1cc angle autour de l'axe horizontal (supposé) */
    ubiU8 aUnknown1d0[0x1dc - 0x1d0];
    MTH_tdxReal xSpeed;                    /* +0x1dc */
    MTH_tdxReal xSpeed2;                   /* +0x1e0 */
    ubiU8 aUnknown1e4[0x1fc - 0x1e4];
    tdstComport *hComport1fc;              /* +0x1fc comportements de l'acteur principal (rôles inconnus) */
    tdstComport *hComport200;              /* +0x200 */
    tdstComport *hComport204;              /* +0x204 */
    ubiU8 aUnknown208[4];
    tdstComport *hComport20c;              /* +0x20c */
    tdstComport *hComport210;              /* +0x210 */
    ubiU8 aUnknown214[4];
    tdstComport *hComport218;              /* +0x218 */
    ubiU32 ulFlag21c;                      /* +0x21c */
    ubiU8 aUnknown220[0x228 - 0x220];
    ubiU32 a_ulFlags228[13];               /* +0x228 … +0x258 */
    ubiU8 aUnknown25c[684 - 0x25c];
} CAM_Shooter;
R3_CHECK_OFFSET(CAM_Shooter, wNbMainActors, 0x94);
R3_CHECK_OFFSET(CAM_Shooter, stLastObstacleNormal, 0xe8);
R3_CHECK_OFFSET(CAM_Shooter, stShiftDirection, 0x19c);
R3_CHECK_OFFSET(CAM_Shooter, xSpeed2, 0x1e0);
R3_CHECK_OFFSET(CAM_Shooter, a_ulFlags228, 0x228);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(CAM_Shooter) == 684, "CAM_Shooter");
#endif

/* Paramètres communs des caméras shooter */
typedef struct CSH_tdstParams {
    MTH_tdxReal xDefaultDistance;          /* +0x00 */
    MTH_tdxReal xDefaultSpeed;             /* +0x04 */
    MTH_tdxReal xMarioDistance;            /* +0x08 */
    MTH_tdxReal xMarioSpeed;               /* +0x0c */
    MTH_tdxReal a_xValues[20];             /* +0x10 (indices 4 à 23) */
} CSH_tdstParams;
#define CSH_M_xParam(i) (((MTH_tdxReal *)&CSH_g_stParams)[i])

extern tdstCineinfo *CSH_g_p_stCurrentCineInfo;
extern CAM_Shooter CSH_g_a_stShooter[];
extern CSH_tdstParams CSH_g_stParams;
extern ubiS32 CSH_g_lGCubeVersion;
extern MTH_tdxReal CSH_g_a_xSquareDistances[4];
extern MTH_tdxReal CSH_g_xGCubeDistance;
extern MTH3D_tdstVector CSH_g_stObstacleNormal;

#endif /* CAM_SHOOTER_H */
