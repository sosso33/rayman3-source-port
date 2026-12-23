/*
 * cam_shooter.h — types de la caméra « shooter » (CSH) partagés : structure CAM_Shooter (une par fenêtre de
 * rendu), paramètres communs, globales. Code : src/ai_interp/cam_shooter.c ; procédures d'initialisation de l'IA
 * (fn_p_Init…Mode) : src/ai_fn*.
 *
 * EN: cam_shooter.h — shared types of the "shooter" camera (CSH): CAM_Shooter structure (one per render
 * window), common parameters, globals. Code: src/ai_interp/cam_shooter.c; AI initialization procedures
 * (fn_p_Init…Mode): src/ai_fn*.
 */
#ifndef CAM_SHOOTER_H
#define CAM_SHOOTER_H
#include "ai_interp.h"
#include "../cam/cam.h"

/* Caméra shooter (684 octets ; une par fenêtre de rendu). Champs nommés d'après les accès ; rôles « supposés »
 * quand ils sont devinés.
 * EN: Shooter camera (684 bytes; one per render window). Fields named after the accesses; roles "assumed" when
 * they are guessed. */
#define CSH_C_lMaxMainActors 4
#define CSH_C_lNbDsgVarKinds 5
#define CSH_C_lNbDsgVarsPerKind 5
#define CSH_C_lNbFlags 13
typedef struct CAM_Shooter {
    char *a_a_pDsgVar[CSH_C_lNbDsgVarKinds][CSH_C_lNbDsgVarsPerKind]; /* +0x000 variables de conception
                                                                         inscrites (fn_p_RegisterDesignVar)
                                                                         EN: +0x000 registered design
                                                                         variables (fn_p_RegisterDesignVar) */
    HIE_tdstSuperObject *hCamera;          /* +0x064 super-objet de la caméra (perso de l'ultra-opérateur)
                                            * EN: +0x064 superobject of the camera (character of the ultra-operator) */
    HIE_tdstSuperObject *hTarget;          /* +0x068 perso suivi (premier argument de InitCamShooter)
                                            * EN: +0x068 followed character (first argument of InitCamShooter) */
    HIE_tdstSuperObject *hSecondTarget;    /* +0x06c second perso (supposé) | EN: +0x06c second character (assumed) */
    ubiU8 aUnknown070[4];
    HIE_tdstSuperObject *a_hMainActor[CSH_C_lMaxMainActors]; /* +0x074 */
    HIE_tdstSuperObject *a_hSkin[CSH_C_lMaxMainActors];      /* +0x084 apparence de chaque acteur
                                                              * EN: +0x084 appearance of each actor */
    ubiS16 wNbMainActors;                  /* +0x094 */
    ubiU8 aUnknown096[2];
    GLD_tdstViewportAttributes *p_stViewport; /* +0x098 attributs de la fenêtre de rendu de la caméra
                                               * EN: +0x098 attributes of the camera's render window */
    tdstCineinfo *p_stCineInfo;            /* +0x09c informations de caméra | EN: +0x09c camera information */
    HIE_tdstSuperObject *hAimedPerso;      /* +0x0a0 perso visé en visée latérale (supposé)
                                            * EN: +0x0a0 character aimed at in strafe aiming (assumed) */
    MTH3D_tdstVector *p_stTargetPosition;  /* +0x0a4 position suivie (translation de hTarget)
                                            * EN: +0x0a4 followed position (translation of hTarget) */
    MTH3D_tdstVector *p_stTargetSpeed;     /* +0x0a8 vitesse de hTarget (dynamique), supposé
                                            * EN: +0x0a8 speed of hTarget (dynamics), assumed */
    MTH3D_tdstVector stUnknown0ac;         /* +0x0ac (-0.5, 0, 1.4) à l'initialisation
                                            * EN: +0x0ac (-0.5, 0, 1.4) at initialization */
    MTH3D_tdstVector stCameraPosition;     /* +0x0b8 position de la caméra (supposé)
                                            * EN: +0x0b8 position of the camera (assumed) */
    MTH3D_tdstVector stViewportCoord;      /* +0x0c4 position de la caméra dans la fenêtre (%, fn_StrafeLockMode)
                                            * EN: +0x0c4 position of the camera in the window (%, fn_StrafeLockMode) */
    MTH3D_tdstVector stDirection;          /* +0x0d0 direction de la caméra vers la cible (supposé)
                                            * EN: +0x0d0 direction from the camera to the target (assumed) */
    ubiU8 aUnknown0dc[0xe8 - 0xdc];
    MTH3D_tdstVector stLastObstacleNormal; /* +0x0e8 (supposé) | EN: +0x0e8 (assumed) */
    MTH3D_tdstVector stLastObstacleHit;    /* +0x0f4 point touché par le rayon retenu contre les murs (fn_MarioMode)
                                            * EN: +0x0f4 point hit by the ray retained against walls (fn_MarioMode) */
    MTH3D_tdstVector a_stRayHorizon[2];    /* +0x100, +0x10c horizontales tournées de part et d'autre de
                                              stShiftDirection (fn_MarioMode, supposé)
                                              EN: +0x100, +0x10c horizontals rotated on either side of
                                              stShiftDirection (fn_MarioMode, assumed) */
    ubiU8 aUnknown118[0x13c - 0x118];
    MTH3D_tdstVector stTheoreticalPosition; /* +0x13c position théorique de la caméra (fn_MarioMode)
                                             * EN: +0x13c theoretical position of the camera (fn_MarioMode) */
    MTH3D_tdstVector stLastCameraRealPosition; /* +0x148 position réelle de la trame précédente (fn_MarioMode)
                                                * EN: +0x148 real position of the previous frame (fn_MarioMode) */
    MTH3D_tdstVector stJoyShift;           /* +0x154 décalage voulu au second joystick, unitaire (fn_MarioMode)
                                            * EN: +0x154 offset wanted on the second stick, unit length
                                            * (fn_MarioMode) */
    MTH3D_tdstVector stShiftDelta;         /* +0x160 variation de stShiftDirection, unitaire (fn_MarioMode)
                                            * EN: +0x160 variation of stShiftDirection, unit length (fn_MarioMode) */
    MTH_tdxReal xUnknown16c;               /* +0x16c */
    MTH_tdxReal xUnknown170;               /* +0x170 */
    ubiU8 aUnknown174[0x180 - 0x174];
    MTH_tdxReal xUnknown180;               /* +0x180 */
    MTH3D_tdstVector stRayOrigin;          /* +0x184 origine des rayons contre les murs (supposé)
                                            * EN: +0x184 origin of the rays against walls (assumed) */
    MTH3D_tdstVector stRayDirection;       /* +0x190 direction du rayon lancé de stRayOrigin
                                            * EN: +0x190 direction of the ray cast from stRayOrigin */
    MTH3D_tdstVector stShiftDirection;     /* +0x19c (supposé) | EN: +0x19c (assumed) */
    MTH3D_tdstVector stLastShiftDirection; /* +0x1a8 stShiftDirection de la trame précédente (fn_MarioMode)
                                            * EN: +0x1a8 stShiftDirection of the previous frame (fn_MarioMode) */
    MTH3D_tdstVector *p_stCameraRealPosition; /* +0x1b4 translation de la matrice de hCamera
                                               * EN: +0x1b4 translation of hCamera's matrix */
    ubiS32 lQuarterTurns;                  /* +0x1b8 angle vertical du décalage en quarts de tour (fn_MarioMode)
                                            * EN: +0x1b8 vertical angle of the offset in quarter turns (fn_MarioMode) */
    /* xDefaultTheta : procédure 578 ; xRetainedDistance : procédures 572 et 573 (distances minimale et maximale)
     * EN: xDefaultTheta: procedure 578; xRetainedDistance: procedures 572 and 573 (minimum and maximum distances) */
    MTH_tdxReal xDefaultTheta;             /* +0x1bc thêta par défaut | EN: +0x1bc default theta */
    MTH_tdxReal xMinTheta;                 /* +0x1c0 thêta minimal | EN: +0x1c0 minimum theta */
    MTH_tdxReal xMaxTheta;                 /* +0x1c4 thêta maximal | EN: +0x1c4 maximum theta */
    MTH_tdxReal xTheta;                    /* +0x1c8 thêta retenu, envoyé à la caméra (procédure Theta)
                                            * EN: +0x1c8 retained theta, sent to the camera (Theta procedure) */
    MTH_tdxReal xAngle;                    /* +0x1cc angle autour de l'axe horizontal (supposé)
                                            * EN: +0x1cc angle around the horizontal axis (assumed) */
    MTH_tdxReal xThetaOffset;              /* +0x1d0 décalage de thêta réglé au second joystick
                                            * EN: +0x1d0 theta offset set with the second stick */
    MTH_tdxReal xWallAngle;                /* +0x1d4 angle contre un mur (fn_PutCameraAgainstWall, supposé)
                                            * EN: +0x1d4 angle against a wall (fn_PutCameraAgainstWall, assumed) */
    MTH_tdxReal xAlpha;                    /* +0x1d8 alpha envoyé à la caméra, de -1 à 1
                                            * EN: +0x1d8 alpha sent to the camera, from -1 to 1 */
    MTH_tdxReal xWantedDistance;           /* +0x1dc distance voulue | EN: +0x1dc wanted distance */
    MTH_tdxReal xRetainedDistance;         /* +0x1e0 distance retenue (murs, virages)
                                            * EN: +0x1e0 retained distance (walls, turns) */
    MTH_tdxReal xLastDistance;             /* +0x1e4 xRetainedDistance de la trame précédente (fn_MarioMode)
                                            * EN: +0x1e4 xRetainedDistance of the previous frame (fn_MarioMode) */
    MTH_tdxReal xShiftAngle;               /* +0x1e8 angle horizontal entre stShiftDirection et la visée de hTarget
                                            * EN: +0x1e8 horizontal angle between stShiftDirection and hTarget's aim */
    ubiU8 aUnknown1ec[4];
    MTH_tdxReal xAngleOffsetH;             /* +0x1f0 décalage d'angle horizontal (second joystick, supposé)
                                            * EN: +0x1f0 horizontal angle offset (second stick, assumed) */
    MTH_tdxReal xAngleOffsetV;             /* +0x1f4 décalage d'angle vertical (supposé)
                                            * EN: +0x1f4 vertical angle offset (assumed) */
    ubiU8 aUnknown1f8[4];
    tdstComport *hComport1fc;              /* +0x1fc comportements de l'acteur principal (rôles inconnus)
                                            * EN: +0x1fc behaviors of the main actor (unknown roles) */
    tdstComport *hComport200;              /* +0x200 */
    tdstComport *hComport204;              /* +0x204 */
    ubiU8 aUnknown208[4];
    tdstComport *hComport20c;              /* +0x20c */
    tdstComport *hComport210;              /* +0x210 */
    ubiU8 aUnknown214[4];
    tdstComport *hComport218;              /* +0x218 */
    ubiU32 bInComport1fc;                  /* +0x21c hTarget est dans le comportement hComport1fc
                                            * EN: +0x21c hTarget is in behavior hComport1fc */
    ubiS32 bCurvedJoystick;                /* +0x220 manette à courbe (4e argument de InitCamShooter)
                                            * EN: +0x220 curved gamepad response (4th argument of InitCamShooter) */
    ubiS32 bLockJoyTheta;                  /* +0x224 non nul : thêta n'est plus réglé au joystick (fn_MarioMode)
                                            * EN: +0x224 non-zero: theta is no longer adjusted with the stick
                                            * (fn_MarioMode) */
    ubiU32 a_ulFlags228[CSH_C_lNbFlags];   /* +0x228 … +0x258 (CSH_C_lFlag…) */
    ubiS32 bAimRayHitsCharacters;          /* +0x25c le rayon de visée touche les persos (5e argument
                                            * de InitCamShooter)
                                            * EN: +0x25c the aiming ray hits characters (5th argument
                                            * of InitCamShooter) */
    MTH_tdxReal xTurnStartDistance;        /* +0x260 xRetainedDistance au début du demi-tour
                                            * EN: +0x260 xRetainedDistance at the start of the U-turn */
    ubiU32 ulComportTime;                  /* +0x264 heure du moteur à l'entrée ou à la sortie du comportement
                                              hComport1fc (fn_BackMode)
                                              EN: +0x264 engine time on entering or leaving behavior
                                              hComport1fc (fn_BackMode) */
    ubiS32 lLastInputTime;                 /* +0x268 heure de la dernière action au joystick (fn_MarioMode)
                                            * EN: +0x268 time of the last stick action (fn_MarioMode) */
    ubiU8 aUnknown26c[0x278 - 0x26c];
    ubiS32 lIconIndex;                     /* +0x278 icône du viseur (AGO_vSetIcon ; 3e argument
                                            * de InitCamShooter)
                                            * EN: +0x278 crosshair icon (AGO_vSetIcon; 3rd argument
                                            * of InitCamShooter) */
    ubiS32 lIconViewport;                  /* +0x27c 0 à un joueur, sinon type de fenêtre + 1 (supposé)
                                            * EN: +0x27c 0 with one player, otherwise window type + 1 (assumed) */
    ubiU8 ucMode;                          /* +0x280 CSH_C_ucMode… */
    ubiU8 aUnknown281[0x284 - 0x281];
    MTH3D_tdstVector stUpRayHit;           /* +0x284 point touché par le rayon vertical de fn_BackMode (nul : rien)
                                            * EN: +0x284 point hit by the vertical ray of fn_BackMode (null: nothing) */
    ubiS32 lLastJoy2Y;                     /* +0x290 CSH_g_lJoy2Y de la trame précédente
                                            * EN: +0x290 CSH_g_lJoy2Y of the previous frame */
    ubiU8 aUnknown294[4];
    ubiS32 lUnknown298;                    /* +0x298 */
    ubiU8 aUnknown29c[4];
    void *p_vViewFinderVMT;                /* +0x2a0 copie du paramètre 10 (fn_p_GetViewFinderVMT) : matériau dont
                                              le mot +4 est comparé au matériau touché (cam_shooter_modes.c)
                                              EN: +0x2a0 copy of parameter 10 (fn_p_GetViewFinderVMT): material whose
                                              word +4 is compared to the hit material (cam_shooter_modes.c) */
    MTH_tdxReal xIconHalfWidth;            /* +0x2a4 demi-largeur du viseur à l'écran
                                            * EN: +0x2a4 half-width of the on-screen crosshair */
    MTH_tdxReal xIconHalfHeight;           /* +0x2a8 demi-hauteur | EN: +0x2a8 half-height */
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
R3_CHECK_OFFSET(CAM_Shooter, bLockJoyTheta, 0x224);
R3_CHECK_OFFSET(CAM_Shooter, stRayOrigin, 0x184);
R3_CHECK_OFFSET(CAM_Shooter, stShiftDirection, 0x19c);
R3_CHECK_OFFSET(CAM_Shooter, p_stCameraRealPosition, 0x1b4);
R3_CHECK_OFFSET(CAM_Shooter, xRetainedDistance, 0x1e0);
R3_CHECK_OFFSET(CAM_Shooter, xAngleOffsetV, 0x1f4);
R3_CHECK_OFFSET(CAM_Shooter, lLastInputTime, 0x268);
R3_CHECK_OFFSET(CAM_Shooter, a_ulFlags228, 0x228);
R3_CHECK_OFFSET(CAM_Shooter, bAimRayHitsCharacters, 0x25c);
R3_CHECK_OFFSET(CAM_Shooter, ucMode, 0x280);
R3_CHECK_OFFSET(CAM_Shooter, stUpRayHit, 0x284);
R3_CHECK_OFFSET(CAM_Shooter, ulComportTime, 0x264);
R3_CHECK_OFFSET(CAM_Shooter, p_vViewFinderVMT, 0x2a0);

/* Indices de a_ulFlags228 (rôles supposés) | EN: Indices of a_ulFlags228 (assumed roles) */
#define CSH_C_lFlagAgainstWall 7             /* +0x244 la caméra a été rapprochée par un mur
                                              * EN: +0x244 the camera was brought closer by a wall */
#define CSH_C_lFlag9 9                       /* +0x24c */
#define CSH_C_lFlag11 11                     /* +0x254 */

/* ucMode */
#define CSH_C_ucModeBack 1
#define CSH_C_ucModeMario 2
#define CSH_C_ucModeStrafeLock 3
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(CAM_Shooter) == 684, "CAM_Shooter");
#endif

/* Paramètres communs des caméras shooter | EN: Common parameters of the shooter cameras */
typedef struct CSH_tdstParams {
    MTH_tdxReal xDefaultDistance;          /* +0x00 */
    MTH_tdxReal xDefaultSpeed;             /* +0x04 */
    MTH_tdxReal xMarioDistance;            /* +0x08 */
    MTH_tdxReal xMarioSpeed;               /* +0x0c */
    MTH_tdxReal a_xValues[20];             /* +0x10 (indices 4 à 23) | EN: +0x10 (indices 4 to 23) */
#if !defined(__SIZEOF_POINTER__) || __SIZEOF_POINTER__ != 4
    void *p_vViewFinderVMT;                /* natif : le paramètre 10 est un pointeur (matériau du viseur), qui ne
                                              tient pas dans la case d'un réel
                                              EN: native: parameter 10 is a pointer (viewfinder material), which does
                                              not fit in a float's slot */
#endif
} CSH_tdstParams;
#define CSH_M_xParam(i) (((MTH_tdxReal *)&CSH_g_stParams)[i])
/* Paramètre 10 (fn_p_GetViewFinderVMT) : l'original range le pointeur dans la case du réel n° 10
 * EN: Parameter 10 (fn_p_GetViewFinderVMT): the original stores the pointer in the slot of float no. 10 */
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
