/*
 * cam_shooter.h — types de la caméra « shooter » (CSH) partagés : structure CAM_Shooter (une par fenêtre de
 * rendu), paramètres communs, globales. Code : src/ai_interp/cam_shooter.c ; procédures d'initialisation de l'IA
 * (fn_p_Init…Mode) : src/ai_fn*.
 */
#ifndef CAM_SHOOTER_H
#define CAM_SHOOTER_H
#include "ai_interp.h"
#include "../cam/cam.h"

/* Caméra shooter (684 octets ; une par fenêtre de rendu). Champs nommés d'après les accès ; rôles « supposés »
 * quand ils sont devinés. */
#define CSH_C_lMaxMainActors 4
#define CSH_C_lNbDsgVarKinds 5
#define CSH_C_lNbDsgVarsPerKind 5
#define CSH_C_lNbFlags 13
typedef struct CAM_Shooter {
    char *a_a_pDsgVar[CSH_C_lNbDsgVarKinds][CSH_C_lNbDsgVarsPerKind]; /* +0x000 variables de conception
                                                                         inscrites (fn_p_RegisterDesignVar) */
    HIE_tdstSuperObject *hCamera;          /* +0x064 super-objet de la caméra (perso de l'ultra-opérateur) */
    HIE_tdstSuperObject *hTarget;          /* +0x068 perso suivi (premier argument de InitCamShooter) */
    HIE_tdstSuperObject *hSecondTarget;    /* +0x06c second perso (supposé) */
    ubiU8 aUnknown070[4];
    HIE_tdstSuperObject *a_hMainActor[CSH_C_lMaxMainActors]; /* +0x074 */
    HIE_tdstSuperObject *a_hSkin[CSH_C_lMaxMainActors];      /* +0x084 apparence de chaque acteur */
    ubiS16 wNbMainActors;                  /* +0x094 */
    ubiU8 aUnknown096[2];
    GLD_tdstViewportAttributes *p_stViewport; /* +0x098 attributs de la fenêtre de rendu de la caméra */
    tdstCineinfo *p_stCineInfo;            /* +0x09c informations de caméra */
    HIE_tdstSuperObject *hAimedPerso;      /* +0x0a0 perso visé en visée latérale (supposé) */
    MTH3D_tdstVector *p_stTargetPosition;  /* +0x0a4 position suivie (translation de hTarget) */
    MTH3D_tdstVector *p_stTargetSpeed;     /* +0x0a8 vitesse de hTarget (dynamique), supposé */
    MTH3D_tdstVector stUnknown0ac;         /* +0x0ac (-0.5, 0, 1.4) à l'initialisation */
    MTH3D_tdstVector stCameraPosition;     /* +0x0b8 position de la caméra (supposé) */
    MTH3D_tdstVector stViewportCoord;      /* +0x0c4 position de la caméra dans la fenêtre (%, fn_StrafeLockMode) */
    MTH3D_tdstVector stDirection;          /* +0x0d0 direction de la caméra vers la cible (supposé) */
    ubiU8 aUnknown0dc[0xe8 - 0xdc];
    MTH3D_tdstVector stLastObstacleNormal; /* +0x0e8 (supposé) */
    MTH3D_tdstVector stLastObstacleHit;    /* +0x0f4 point touché par le rayon retenu contre les murs (fn_MarioMode) */
    MTH3D_tdstVector a_stRayHorizon[2];    /* +0x100, +0x10c horizontales tournées de part et d'autre de
                                              stShiftDirection (fn_MarioMode, supposé) */
    ubiU8 aUnknown118[0x13c - 0x118];
    MTH3D_tdstVector stTheoreticalPosition; /* +0x13c position théorique de la caméra (fn_MarioMode) */
    MTH3D_tdstVector stLastCameraRealPosition; /* +0x148 position réelle de la trame précédente (fn_MarioMode) */
    MTH3D_tdstVector stJoyShift;           /* +0x154 décalage voulu au second joystick, unitaire (fn_MarioMode) */
    MTH3D_tdstVector stShiftDelta;         /* +0x160 variation de stShiftDirection, unitaire (fn_MarioMode) */
    MTH_tdxReal xUnknown16c;               /* +0x16c */
    MTH_tdxReal xUnknown170;               /* +0x170 */
    ubiU8 aUnknown174[0x180 - 0x174];
    MTH_tdxReal xUnknown180;               /* +0x180 */
    MTH3D_tdstVector stRayOrigin;          /* +0x184 origine des rayons contre les murs (supposé) */
    MTH3D_tdstVector stUnknown190;         /* +0x190 */
    MTH3D_tdstVector stShiftDirection;     /* +0x19c (supposé) */
    MTH3D_tdstVector stLastShiftDirection; /* +0x1a8 stShiftDirection de la trame précédente (fn_MarioMode) */
    MTH3D_tdstVector *p_stCameraRealPosition; /* +0x1b4 translation de la matrice de hCamera */
    ubiS32 lQuarterTurns;                  /* +0x1b8 angle vertical du décalage en quarts de tour (fn_MarioMode) */
    /* Les noms de xDistance, xHeight, xHeightFactor, xSpeed et xSpeed2 sont trompeurs : xDistance est l'angle
     * thêta par défaut (procédure 578), xHeight et xHeightFactor ses bornes, xSpeed la distance voulue et xSpeed2
     * la distance retenue (procédures 572 et 573 : distances minimale et maximale) */
    MTH_tdxReal xDistance;                 /* +0x1bc thêta par défaut */
    MTH_tdxReal xHeight;                   /* +0x1c0 thêta minimal */
    MTH_tdxReal xHeightFactor;             /* +0x1c4 thêta maximal */
    MTH_tdxReal xUnknown1c8;               /* +0x1c8 (= xDistance à l'initialisation des modes) */
    MTH_tdxReal xAngle;                    /* +0x1cc angle autour de l'axe horizontal (supposé) */
    MTH_tdxReal xUnknown1d0;               /* +0x1d0 */
    MTH_tdxReal xWallAngle;                /* +0x1d4 angle contre un mur (fn_PutCameraAgainstWall, supposé) */
    MTH_tdxReal xUnknown1d8;               /* +0x1d8 */
    MTH_tdxReal xSpeed;                    /* +0x1dc distance voulue */
    MTH_tdxReal xSpeed2;                   /* +0x1e0 distance retenue (murs, virages) */
    MTH_tdxReal xLastDistance;             /* +0x1e4 xSpeed2 de la trame précédente (fn_MarioMode) */
    MTH_tdxReal xShiftAngle;               /* +0x1e8 angle horizontal entre stShiftDirection et la visée de hTarget */
    ubiU8 aUnknown1ec[4];
    MTH_tdxReal xAngleOffsetH;             /* +0x1f0 décalage d'angle horizontal (second joystick, supposé) */
    MTH_tdxReal xAngleOffsetV;             /* +0x1f4 décalage d'angle vertical (supposé) */
    ubiU8 aUnknown1f8[4];
    tdstComport *hComport1fc;              /* +0x1fc comportements de l'acteur principal (rôles inconnus) */
    tdstComport *hComport200;              /* +0x200 */
    tdstComport *hComport204;              /* +0x204 */
    ubiU8 aUnknown208[4];
    tdstComport *hComport20c;              /* +0x20c */
    tdstComport *hComport210;              /* +0x210 */
    ubiU8 aUnknown214[4];
    tdstComport *hComport218;              /* +0x218 */
    ubiU32 ulFlag21c;                      /* +0x21c */
    ubiS32 lUnknown220;                    /* +0x220 (quatrième argument de InitCamShooter) */
    ubiS32 lUnknown224;                    /* +0x224 non nul : thêta n'est plus réglé au joystick (fn_MarioMode) */
    ubiU32 a_ulFlags228[CSH_C_lNbFlags];   /* +0x228 … +0x258 (CSH_C_lFlag…) */
    ubiS32 lUnknown25c;                    /* +0x25c (cinquième argument de InitCamShooter) */
    MTH_tdxReal xUnknown260;               /* +0x260 */
    ubiU32 ulComportTime;                  /* +0x264 heure du moteur à l'entrée ou à la sortie du comportement
                                              hComport1fc (fn_BackMode) */
    ubiS32 lUnknown268;                    /* +0x268 remis à 0 à la réinitialisation de fn_StrafeLockMode */
    ubiU8 aUnknown26c[0x278 - 0x26c];
    ubiS32 lUnknown278;                    /* +0x278 (troisième argument de InitCamShooter) */
    ubiS32 lUnknown27c;                    /* +0x27c 0 à un joueur, sinon type de fenêtre + 1 (supposé) */
    ubiU8 ucMode;                          /* +0x280 CSH_C_ucMode… */
    ubiU8 aUnknown281[0x284 - 0x281];
    MTH3D_tdstVector stUpRayHit;           /* +0x284 point touché par le rayon vertical de fn_BackMode (nul : rien) */
    ubiS32 lUnknown290;                    /* +0x290 */
    ubiU8 aUnknown294[4];
    ubiS32 lUnknown298;                    /* +0x298 */
    ubiU8 aUnknown29c[4];
    void *p_vViewFinderVMT;                /* +0x2a0 copie du paramètre 10 (fn_p_GetViewFinderVMT) : matériau dont
                                              le mot +4 est comparé au matériau touché (cam_shooter_modes.c) */
    MTH_tdxReal xUnknown2a4;               /* +0x2a4 */
    MTH_tdxReal xUnknown2a8;               /* +0x2a8 */
} CAM_Shooter;
R3_CHECK_OFFSET(CAM_Shooter, hCamera, 0x64);
R3_CHECK_OFFSET(CAM_Shooter, wNbMainActors, 0x94);
R3_CHECK_OFFSET(CAM_Shooter, p_stViewport, 0x98);
R3_CHECK_OFFSET(CAM_Shooter, stUnknown0ac, 0xac);
R3_CHECK_OFFSET(CAM_Shooter, stLastObstacleNormal, 0xe8);
R3_CHECK_OFFSET(CAM_Shooter, stLastObstacleHit, 0xf4);
R3_CHECK_OFFSET(CAM_Shooter, stTheoreticalPosition, 0x13c);
R3_CHECK_OFFSET(CAM_Shooter, stShiftDelta, 0x160);
R3_CHECK_OFFSET(CAM_Shooter, xUnknown16c, 0x16c);
R3_CHECK_OFFSET(CAM_Shooter, lQuarterTurns, 0x1b8);
R3_CHECK_OFFSET(CAM_Shooter, xLastDistance, 0x1e4);
R3_CHECK_OFFSET(CAM_Shooter, lUnknown224, 0x224);
R3_CHECK_OFFSET(CAM_Shooter, stRayOrigin, 0x184);
R3_CHECK_OFFSET(CAM_Shooter, stShiftDirection, 0x19c);
R3_CHECK_OFFSET(CAM_Shooter, p_stCameraRealPosition, 0x1b4);
R3_CHECK_OFFSET(CAM_Shooter, xSpeed2, 0x1e0);
R3_CHECK_OFFSET(CAM_Shooter, xAngleOffsetV, 0x1f4);
R3_CHECK_OFFSET(CAM_Shooter, lUnknown268, 0x268);
R3_CHECK_OFFSET(CAM_Shooter, a_ulFlags228, 0x228);
R3_CHECK_OFFSET(CAM_Shooter, lUnknown25c, 0x25c);
R3_CHECK_OFFSET(CAM_Shooter, ucMode, 0x280);
R3_CHECK_OFFSET(CAM_Shooter, stUpRayHit, 0x284);
R3_CHECK_OFFSET(CAM_Shooter, ulComportTime, 0x264);
R3_CHECK_OFFSET(CAM_Shooter, p_vViewFinderVMT, 0x2a0);

/* Indices de a_ulFlags228 (rôles supposés) */
#define CSH_C_lFlagAgainstWall 7             /* +0x244 la caméra a été rapprochée par un mur */
#define CSH_C_lFlag9 9                       /* +0x24c */
#define CSH_C_lFlag11 11                     /* +0x254 */

/* ucMode */
#define CSH_C_ucModeBack 1
#define CSH_C_ucModeMario 2
#define CSH_C_ucModeStrafeLock 3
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
#if !defined(__SIZEOF_POINTER__) || __SIZEOF_POINTER__ != 4
    void *p_vViewFinderVMT;                /* natif : le paramètre 10 est un pointeur (matériau du viseur), qui ne
                                              tient pas dans la case d'un réel */
#endif
} CSH_tdstParams;
#define CSH_M_xParam(i) (((MTH_tdxReal *)&CSH_g_stParams)[i])
/* Paramètre 10 (fn_p_GetViewFinderVMT) : l'original range le pointeur dans la case du réel n° 10 */
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
#define CSH_M_p_vViewFinderVMT (*(void **)&CSH_M_xParam(10))
#else
#define CSH_M_p_vViewFinderVMT (CSH_g_stParams.p_vViewFinderVMT)
#endif

extern tdstCineinfo *CSH_g_p_stCurrentCineInfo;
extern CAM_Shooter CSH_g_a_stShooter[];
extern CSH_tdstParams CSH_g_stParams;
extern ubiS32 CSH_g_lGCubeVersion;
extern MTH_tdxReal CSH_g_a_xSquareDistances[4];
extern MTH_tdxReal CSH_g_xGCubeDistance;
extern MTH3D_tdstVector CSH_g_stObstacleNormal;

#endif /* CAM_SHOOTER_H */
