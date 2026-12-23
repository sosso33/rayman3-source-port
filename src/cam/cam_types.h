/*
 * cam_types.h — module CAM : informations de caméra d'un objet moteur (bloc tdstEngineObject.h_Cineinfo) :
 * paramètres (tdstInternalStructurCineinfo) et données de travail (tdstCineinfo).
 * Seulement des types : inclus par les modules qui lisent les informations de caméra sans les fonctions de CAM.
 * Dispositions : templates struct_tdstCineinfo_ et struct_tdstInternalStructurCineinfo_ (énumérations sur
 * 4 octets, voir docs/decompilation.md), confirmées par le code.
 *
 * EN: cam_types.h — CAM module: camera information of an engine object (block tdstEngineObject.h_Cineinfo):
 * parameters (tdstInternalStructurCineinfo) and working data (tdstCineinfo).
 * Types only: included by modules that read camera information without the CAM functions.
 * Layouts: templates struct_tdstCineinfo_ and struct_tdstInternalStructurCineinfo_ (4-byte enumerations,
 * see docs/decompilation.md), confirmed by the code.
 */
#ifndef R3_CAM_TYPES_H
#define R3_CAM_TYPES_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../hie/hie.h"

/* ---- Paramètres de caméra (template struct_tdstInternalStructurCineinfo_, confirmé par le code) ----
 * EN: ---- Camera parameters (template struct_tdstInternalStructurCineinfo_, confirmed by the code) ---- */

/* uwIAFlags (noms supposés : d'après les drapeaux d'IA des caméras de Rayman 2,
 * sauf 0x1000 … 0x4000, nommés d'après CAM_fn_p_stSetForce)
 * EN: uwIAFlags (assumed names: after the AI flags of the Rayman 2 cameras,
 * except 0x1000 … 0x4000, named after CAM_fn_p_stSetForce) */
#define CAM_C_uwIAFlag_NoDynamicTarget 0x0001u
#define CAM_C_uwIAFlag_NoAverageMoveTgtPerso 0x0002u
#define CAM_C_uwIAFlag_NoParseCutAngle 0x0004u
#define CAM_C_uwIAFlag_NoVisibility 0x0008u
#define CAM_C_uwIAFlag_NoVisibilityWithDynHie 0x0010u
#define CAM_C_uwIAFlag_NoDynChangeTheta 0x0020u
#define CAM_C_uwIAFlag_NoShiftUntilPosReached 0x0040u
#define CAM_C_uwIAFlag_NoDynSpeed 0x0080u
#define CAM_C_uwIAFlag_NoLinearParsing 0x0100u
#define CAM_C_uwIAFlag_NoLinearInertia 0x0200u
#define CAM_C_uwIAFlag_NoAngularParsing 0x0400u
#define CAM_C_uwIAFlag_NoAngularInertia 0x0800u
#define CAM_C_uwIAFlag_ForceTarget 0x1000u   /* cible imposée (stForceTarget) : posé par CAM_fn_p_stSetForce
                                              * EN: forced target (stForceTarget): set by CAM_fn_p_stSetForce */
#define CAM_C_uwIAFlag_ForcePosition 0x2000u /* position imposée (stForcePosition)
                                              * EN: forced position (stForcePosition) */
#define CAM_C_uwIAFlag_ForceAxis 0x4000u     /* axes imposés (stForceRefAxisY/Z)
                                              * EN: forced axes (stForceRefAxisY/Z) */
#define CAM_C_uwIAFlag_FixedOrientation 0x8000u

typedef struct tdstInternalStructurCineinfo {
    MTH3D_tdstVector stShiftTarget;     /* +0x00 */
    MTH3D_tdstVector stShiftPos;        /* +0x0c */
    MTH_tdxReal xDistMin;               /* +0x18 */
    MTH_tdxReal xDistMax;               /* +0x1c */
    MTH_tdxReal xBoundDistMin;          /* +0x20 */
    MTH_tdxReal xBoundDistMax;          /* +0x24 */
    MTH_tdxReal xAngleAlpha;            /* +0x28 */
    MTH_tdxReal xAngleShiftAlpha;       /* +0x2c */
    MTH_tdxReal xAngleTheta;            /* +0x30 */
    MTH_tdxReal xAngleShiftTheta;       /* +0x34 */
    MTH_tdxReal xLinearSpeed;           /* +0x38 */
    MTH_tdxReal xLinearIncreaseSpeed;   /* +0x3c */
    MTH_tdxReal xLinearDecreaseSpeed;   /* +0x40 */
    MTH_tdxReal xAngularSpeed;          /* +0x44 */
    MTH_tdxReal xAngularIncreaseSpeed;  /* +0x48 */
    MTH_tdxReal xAngularDecreaseSpeed;  /* +0x4c */
    MTH_tdxReal xTargetSpeed;           /* +0x50 */
    MTH_tdxReal xTargetIncreaseSpeed;   /* +0x54 */
    MTH_tdxReal xTargetDecreaseSpeed;   /* +0x58 */
    MTH_tdxReal xFocal;                 /* +0x5c */
    MTH_tdxReal xZMin;                  /* +0x60 */
    MTH_tdxReal xZMax;                  /* +0x64 */
    HIE_tdstSuperObject *hSuperObjectTargeted;       /* +0x68 */
    HIE_tdstSuperObject *hSecondSuperObjectTargeted; /* +0x6c */
    ubiU16 uwDNMFlags;                  /* +0x70 */
    ubiU16 uwIAFlags;                   /* +0x72 CAM_C_uwIAFlag… */
    ubiS32 eTypeOfViewport;             /* +0x74 */
    char cChannel;                      /* +0x78 (comparé à 255 non signé) | EN: +0x78 (compared unsigned to 255) */
    ubiU8 bIsActive;                    /* +0x79 */
    ubiU8 bDebugCamera;                 /* +0x7a */
} tdstInternalStructurCineinfo;
R3_CHECK_OFFSET(tdstInternalStructurCineinfo, xZMax, 0x64);
R3_CHECK_OFFSET(tdstInternalStructurCineinfo, hSuperObjectTargeted, 0x68);
R3_CHECK_OFFSET(tdstInternalStructurCineinfo, eTypeOfViewport, 0x74);
R3_CHECK_OFFSET(tdstInternalStructurCineinfo, cChannel, 0x78);
R3_CHECK_OFFSET(tdstInternalStructurCineinfo, bDebugCamera, 0x7a);

#define CAM_C_lTypeOfViewportInvalid (-1)   /* eTypeOfViewport d'une caméra activée sans viewport
                                             * EN: eTypeOfViewport of a camera activated without a viewport */

/* ---- Données de travail de la caméra (template struct_tdstCineinfo_, confirmé par le code) ----
 * EN: ---- Camera working data (template struct_tdstCineinfo_, confirmed by the code) ---- */

/* Objet masquant la caméra, rendu transparent (état d'origine à restaurer)
 * EN: Object hiding the camera, made transparent (original state to restore) */
typedef struct tdstTransparentSuperObjectForCamera {
    HIE_tdstSuperObject *hSuperObject;  /* +0x00 */
    ubiS32 lInitialDrawMask;            /* +0x04 */
    float fInitialTransparenceLevel;    /* +0x08 */
    float fCurrentTransparencyLevel;    /* +0x0c */
    ubiU8 bIncrease;                    /* +0x10 */
} tdstTransparentSuperObjectForCamera;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(tdstTransparentSuperObjectForCamera) == 20, "tdstTransparentSuperObjectForCamera");
#endif

#define CAM_C_xMaxTransparentSuperObject 10
#define CAM_C_lNbAveragePositions 8

typedef struct tdstAveragePosition {
    MTH3D_tdstVector a_CheckedSpeed[CAM_C_lNbAveragePositions]; /* +0x00 */
    MTH3D_tdstVector a_CheckedPos[CAM_C_lNbAveragePositions];   /* +0x60 */
    MTH_tdxReal a_CheckedTime[CAM_C_lNbAveragePositions];       /* +0xc0 */
} tdstAveragePosition;

typedef struct tdstSightAxisSystem {
    MTH3D_tdstVector SightAxis;               /* +0x00 */
    MTH3D_tdstVector FirstComplementaryAxis;  /* +0x0c */
    MTH3D_tdstVector SecondComplementaryAxis; /* +0x18 */
} tdstSightAxisSystem;

/* eState */
#define CAM_C_lStateNormal 0
#define CAM_C_lStateNewIdealPos 1           /* nouvelle position idéale retenue (supposé)
                                             * EN: new ideal position kept (assumed) */
#define CAM_C_lStateVisFailure 2            /* position idéale imposée après un échec de visibilité (supposé)
                                             * EN: ideal position forced after a visibility failure (assumed) */

/* ucVolIAFlags (bits volatils) | EN: ucVolIAFlags (volatile bits) */
#define CAM_C_ucVolIAFlag_Work 0x01         /* les paramètres de travail (hWork) priment sur hCurrent (supposé)
                                             * EN: the working parameters (hWork) take precedence over hCurrent
                                             * (assumed) */
#define CAM_C_ucVolIAFlag_02 0x02
/* ucPerIAFlags (bits permanents) | EN: ucPerIAFlags (permanent bits) */
#define CAM_C_ucPerIAFlag_ShowInfo 0x01
#define CAM_C_ucPerIAFlag_Visibility 0x02   /* hVisibility en vigueur (supposé) | EN: hVisibility in effect (assumed) */
#define CAM_C_ucPerIAFlag_NewIdealPos 0x04  /* position idéale imposée (supposé)
                                             * EN: ideal position forced (assumed) */
#define CAM_C_ucPerIAFlag_VisFailure 0x08   /* contrainte de déplacement après échec de visibilité (supposé)
                                             * EN: movement constraint after visibility failure (assumed) */

/* cLastCutAngleSens */
#define CAM_C_cCutAngleNone 0
#define CAM_C_cCutAngleDisabled (-2)
#define CAM_C_cCutAngleMinus (-1)
#define CAM_C_cCutAnglePlus 1

typedef struct tdstCineinfo {
    tdstInternalStructurCineinfo *hInit;       /* +0x000 */
    tdstInternalStructurCineinfo *hCurrent;    /* +0x004 */
    tdstInternalStructurCineinfo *hVisibility; /* +0x008 */
    tdstInternalStructurCineinfo *hWork;       /* +0x00c */
    MTH3D_tdstVector stLastFailedOrigin;  /* +0x010 */
    MTH3D_tdstVector stLastFailedWanted;  /* +0x01c */
    MTH3D_tdstVector stForceTarget;       /* +0x028 */
    MTH3D_tdstVector stForcePosition;     /* +0x034 */
    MTH3D_tdstVector stForceRefAxisY;     /* +0x040 */
    MTH3D_tdstVector stForceRefAxisZ;     /* +0x04c */
    MTH_tdxReal xApexRatio;               /* +0x058 */
    MTH_tdxReal xLastDeltaCut;            /* +0x05c */
    ubiS32 eState;                        /* +0x060 CAM_C_lState… */
    MTH_tdxReal xCounter1;                /* +0x064 */
    MTH_tdxReal xCounter2;                /* +0x068 */
    MTH_tdxReal xCounter3;                /* +0x06c */
    MTH_tdxReal xCounter4;                /* +0x070 */
    ubiU8 ucVolIAFlags;                   /* +0x074 */
    ubiU8 ucPerIAFlags;                   /* +0x075 */
    ubiS8 cLastCutAngleSens;              /* +0x076 */
    tdstAveragePosition AveragePosition;  /* +0x078 */
    tdstSightAxisSystem stSightAxisSystem; /* +0x158 */
    ubiU8 bCanDoBestPos;                  /* +0x17c */
    tdstTransparentSuperObjectForCamera a10_stTransparentSuperObjectForCamera[CAM_C_xMaxTransparentSuperObject]; /* +0x180 */
    ubiS16 xNumberOfTransparentSuperObjectForCamera; /* +0x248 */
    float fTransparency;                  /* +0x24c */
    float fTransparencySpeed;             /* +0x250 */
    ubiU8 ucTransparencyFlag;             /* +0x254 */
    ubiU8 bCameraIsMirrored;              /* +0x255 */
    ubiU8 bLightComputation;              /* +0x256 */
} tdstCineinfo;
R3_CHECK_OFFSET(tdstCineinfo, eState, 0x60);
R3_CHECK_OFFSET(tdstCineinfo, cLastCutAngleSens, 0x76);
R3_CHECK_OFFSET(tdstCineinfo, AveragePosition, 0x78);
R3_CHECK_OFFSET(tdstCineinfo, stSightAxisSystem, 0x158);
R3_CHECK_OFFSET(tdstCineinfo, bCanDoBestPos, 0x17c);
R3_CHECK_OFFSET(tdstCineinfo, a10_stTransparentSuperObjectForCamera, 0x180);
R3_CHECK_OFFSET(tdstCineinfo, xNumberOfTransparentSuperObjectForCamera, 0x248);
R3_CHECK_OFFSET(tdstCineinfo, ucTransparencyFlag, 0x254);
R3_CHECK_OFFSET(tdstCineinfo, bLightComputation, 0x256);

#endif
