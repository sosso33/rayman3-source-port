/*
 * cam.h — module CAM (caméras : informations de cinématique de caméra, transparence des objets masquants).
 *
 * Dispositions : templates struct_tdstCineinfo_ et struct_tdstInternalStructurCineinfo_ (énumérations sur
 * 4 octets, voir README), confirmées par le code. Structures sans template (CAM_tdstUpdateCamera, constantes
 * des caméras) d'après les accès ; les champs au rôle deviné sont marqués « supposé ».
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

/* ---- Paramètres de caméra (template struct_tdstInternalStructurCineinfo_, confirmé par le code) ---- */

/* uwIAFlags (noms supposés : d'après les drapeaux d'IA des caméras de Rayman 2,
 * sauf 0x1000 … 0x4000, nommés d'après CAM_fn_p_stSetForce) */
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
#define CAM_C_uwIAFlag_ForceTarget 0x1000u   /* cible imposée (stForceTarget) : posé par CAM_fn_p_stSetForce */
#define CAM_C_uwIAFlag_ForcePosition 0x2000u /* position imposée (stForcePosition) */
#define CAM_C_uwIAFlag_ForceAxis 0x4000u     /* axes imposés (stForceRefAxisY/Z) */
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
    char cChannel;                      /* +0x78 (comparé à 255 non signé) */
    ubiU8 bIsActive;                    /* +0x79 */
    ubiU8 bDebugCamera;                 /* +0x7a */
} tdstInternalStructurCineinfo;
R3_CHECK_OFFSET(tdstInternalStructurCineinfo, xZMax, 0x64);
R3_CHECK_OFFSET(tdstInternalStructurCineinfo, hSuperObjectTargeted, 0x68);
R3_CHECK_OFFSET(tdstInternalStructurCineinfo, eTypeOfViewport, 0x74);
R3_CHECK_OFFSET(tdstInternalStructurCineinfo, cChannel, 0x78);
R3_CHECK_OFFSET(tdstInternalStructurCineinfo, bDebugCamera, 0x7a);

#define CAM_C_lTypeOfViewportInvalid (-1)   /* eTypeOfViewport d'une caméra activée sans viewport */

/* ---- Données de travail de la caméra (template struct_tdstCineinfo_, confirmé par le code) ---- */

/* Objet masquant la caméra, rendu transparent (état d'origine à restaurer) */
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
#define CAM_C_lStateNewIdealPos 1           /* nouvelle position idéale retenue (supposé) */
#define CAM_C_lStateVisFailure 2            /* position idéale imposée après un échec de visibilité (supposé) */

/* ucVolIAFlags (bits volatils) */
#define CAM_C_ucVolIAFlag_Work 0x01         /* les paramètres de travail (hWork) priment sur hCurrent (supposé) */
#define CAM_C_ucVolIAFlag_02 0x02
/* ucPerIAFlags (bits permanents) */
#define CAM_C_ucPerIAFlag_ShowInfo 0x01
#define CAM_C_ucPerIAFlag_Visibility 0x02   /* hVisibility en vigueur (supposé) */
#define CAM_C_ucPerIAFlag_NewIdealPos 0x04  /* position idéale imposée (supposé) */
#define CAM_C_ucPerIAFlag_VisFailure 0x08   /* contrainte de déplacement après échec de visibilité (supposé) */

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

/* ---- Vues partielles de structures d'autres modules ---- */

/* Compte rendu de la mécanique (template DNM_tdstReport) — à déplacer dans src/dnm */
typedef struct DNM_tdstObstacle_ {
    MTH_tdxReal m_xRate;                  /* +0x00 */
    MTH3D_tdstVector m_stNorm;            /* +0x04 */
    MTH3D_tdstVector m_stContact;         /* +0x10 */
    void *hMyMaterial;                    /* +0x1c */
    void *hCollidedMaterial;              /* +0x20 */
    HIE_tdstSuperObject *mp_stSupObj;     /* +0x24 */
} DNM_tdstObstacle_;

typedef struct DNM_tdstMove_ {
    MTH3D_tdstVector m_stLinear;          /* +0x00 */
    MTH_tdxReal m_xAngle;                 /* +0x0c rotation : angle */
    MTH3D_tdstVector m_stAxis;            /* +0x10 rotation : axe */
} DNM_tdstMove_;

typedef struct DNM_tdstReport_ {
    ubiU32 m_ulPrevSurfaceState;          /* +0x000 */
    ubiU32 m_ulCurrSurfaceState;          /* +0x004 bit 0 : au sol (supposé) */
    DNM_tdstObstacle_ m_stObstacle;       /* +0x008 */
    DNM_tdstObstacle_ m_stGround;         /* +0x030 */
    DNM_tdstObstacle_ m_stWall;           /* +0x058 */
    DNM_tdstObstacle_ m_stCharacter;      /* +0x080 */
    DNM_tdstObstacle_ m_stWater;          /* +0x0a8 */
    DNM_tdstObstacle_ m_stCeil;           /* +0x0d0 */
    DNM_tdstMove_ m_stAbsolutePrevSpeed;  /* +0x0f8 */
    DNM_tdstMove_ m_stAbsoluteCurrSpeed;  /* +0x114 */
    DNM_tdstMove_ m_stAbsolutePrevPosition; /* +0x130 */
    DNM_tdstMove_ m_stAbsoluteCurrPosition; /* +0x14c */
    ubiS8 m_cBitField;                    /* +0x168 */
} DNM_tdstReport_;
R3_CHECK_OFFSET(DNM_tdstReport_, m_stGround.m_stNorm, 0x34);
R3_CHECK_OFFSET(DNM_tdstReport_, m_stAbsoluteCurrSpeed.m_xAngle, 0x120);
R3_CHECK_OFFSET(DNM_tdstReport_, m_stAbsolutePrevPosition, 0x130);
R3_CHECK_OFFSET(DNM_tdstReport_, m_cBitField, 0x168);

#define DNM_C_ulSurfaceStateOnGround 0x1u  /* (supposé) */
#define CAM_C_ulEndFlagCanDoBestPos 0x01000000u /* ulEndFlags de l'acteur visé : la caméra peut chercher sa meilleure position (supposé) */

/* Bloc de mécanique d'un acteur (template struct_tdstDynam_) — à déplacer dans src/dnm */
typedef struct CAM_tdstDynam_ {
    DNM_stDynamics *p_stDynamics;         /* +0x00 */
    void *p_stParsingDatas;               /* +0x04 */
    ubiS32 eUsedMechanics;                /* +0x08 */
} CAM_tdstDynam_;

/* Données de la mécanique de caméra dans DNM_stDynamics.m_stExternalDatas (+0x200, template tdstMACDPID) —
 * à déplacer dans src/dnm. Rôles d'après CAM_fn_vSendParametersToParsing (supposés). */
typedef struct CAM_tdstCameraMechanics_ {
    MTH_tdxReal xAngleTheta;              /* +0x00 */
    MTH3D_tdstVector stTarget;            /* +0x04 */
    MTH3D_tdstVector stUnknown10;         /* +0x10 */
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
    MTH_tdxReal xUnknown64;               /* +0x64 */
    MTH3D_tdstVector stRefAxisZ;          /* +0x68 */
    MTH_tdxReal xUnknown74;               /* +0x74 */
    ubiU8 bUnknown78;                     /* +0x78 */
} CAM_tdstCameraMechanics_;
R3_CHECK_OFFSET(CAM_tdstCameraMechanics_, xLinearSpeed, 0x38);
R3_CHECK_OFFSET(CAM_tdstCameraMechanics_, uwDNMFlags, 0x56);
R3_CHECK_OFFSET(CAM_tdstCameraMechanics_, xUnknown74, 0x74);

/* uwDNMFlags (rôles inconnus ; 0x40 : la caméra prend le secteur de l'acteur visé) */
#define CAM_C_uwDNMFlag_01 0x0001u
#define CAM_C_uwDNMFlag_02 0x0002u
#define CAM_C_uwDNMFlag_04 0x0004u
#define CAM_C_uwDNMFlag_08 0x0008u
#define CAM_C_uwDNMFlag_10 0x0010u
#define CAM_C_uwDNMFlag_20 0x0020u
#define CAM_C_uwDNMFlag_TargetSector 0x0040u
#define CAM_C_uwDNMFlag_80 0x0080u

/* Données de pilotage de la mécanique d'une caméra (template DNM_tdstParsingDatas) — à déplacer dans src/dnm */
typedef struct DNM_tdstParsingDatas_ {
    MTH3D_tdstVector stPosition;          /* +0x00 */
    MTH_tdxReal xOutAlpha;                /* +0x0c */
    MTH3D_tdstVector stVector;            /* +0x10 cible de la caméra */
} DNM_tdstParsingDatas_;

#define DNM_C_ulEndFlagNoPlatform 0x4u    /* ulEndFlags : pas de père (plate-forme) à suivre (supposé) */

/* Données de jeu standard d'un acteur (template struct_tdstStandardGame_) — à déplacer dans src/gam */
typedef struct CAM_tdstStandardGame_ {
    ubiU8 aOtherFields[0x20];             /* +0x00 non utilisés ici */
    ubiU32 ulCustomBits;                  /* +0x20 */
} CAM_tdstStandardGame_;
#define CAM_C_ulCustomBitCameraObstacle 0x02000000u /* (supposé) l'acteur bloque la vue de la caméra */

/* Canal d'animation (template tdstAChannel, 140 octets) — à déplacer dans src/pla */
typedef struct CAM_tdstAChannel_ {
    HIE_tdstSuperObject *hSupObject;      /* +0x00 */
    ubiU8 aOtherFields[136];
} CAM_tdstAChannel_;

/* Données 3D d'un acteur (template tdst3dData) — à déplacer dans src/pla */
typedef struct CAM_tdst3dData_ {
    ubiU8 aOtherFields[0x94];
    CAM_tdstAChannel_ *hArrayOfChannels;  /* +0x94 */
} CAM_tdst3dData_;

/* Objet moteur d'un acteur (template tdstEngineObject) — à déplacer dans src/gam */
typedef struct CAM_tdstEngineObject_ {
    CAM_tdst3dData_ *h_3dData;            /* +0x00 */
    CAM_tdstStandardGame_ *h_StandardGame; /* +0x04 */
    CAM_tdstDynam_ *h_Dynam;              /* +0x08 */
    void *h_Brain;                        /* +0x0c */
    tdstCineinfo *hCineInfo;              /* +0x10 non nul pour une caméra */
    tdstCollSet *h_CollSet;               /* +0x14 */
    void *h_MSWay;                        /* +0x18 */
    void *h_MSLight;                      /* +0x1c */
    void *h_SectInfo;                     /* +0x20 */
} CAM_tdstEngineObject_;

#define CAM_M_hEngineObject(hSO) ((CAM_tdstEngineObject_ *)(hSO)->hLinkedObject)
#define CAM_M_hCineinfo(hSO) (CAM_M_hEngineObject(hSO)->hCineInfo)

/* Viewports (template tdstViewportManagement) */
typedef struct GLI_tdstCamera_ GLI_tdstCamera;
typedef struct tdstViewportManagement {
    HIE_tdstSuperObject *hCamera;         /* +0x00 */
    HIE_tdstSuperObject *hTempCamera;     /* +0x04 */
    GLI_tdstCamera *p_stCamera;           /* +0x08 */
    ubiU8 bValid;                         /* +0x0c */
} tdstViewportManagement;
#define CAM_C_lMaxViewport 4                /* index de viewport valides : 0 … 4 */

/* Attributs d'un viewport (112 octets) — à déplacer dans src/gld */
typedef struct GLD_tdstViewportAttributes_ {
    ubiU8 aData[112];
} GLD_tdstViewportAttributes_;

/* Structure moteur (g_stEngineStructure), seulement les champs utilisés ici — à déplacer dans src/gam */
/* Maillon de la liste des caméras (LST2) */
typedef struct CAM_tdstCameraNode CAM_tdstCameraNode;
typedef struct CAM_tdstCameraList {
    CAM_tdstCameraNode *hFirstElement;    /* +0x00 */
    CAM_tdstCameraNode *hLastElement;     /* +0x04 */
    ubiS32 lNumberOfElements;             /* +0x08 */
} CAM_tdstCameraList;
struct CAM_tdstCameraNode {
    HIE_tdstSuperObject *hCamera;         /* +0x00 */
    CAM_tdstCameraNode *hNextBrother;     /* +0x04 */
    CAM_tdstCameraNode *hPrevBrother;     /* +0x08 */
    CAM_tdstCameraList *hFather;          /* +0x0c */
};

typedef struct CAM_tdstEngineStructure_ {
    ubiU8 aOther000[0xb4];
    ubiU32 ulDeltaTime;                   /* +0x0b4 durée de la trame (supposé) */
    ubiU8 aOther0b8[0xbc - 0xb8];
    MTH_tdxReal xTimeFactor;              /* +0x0bc facteur de durée (supposé) */
    ubiU8 aOther0c0[0xe8 - 0xc0];
    ubiS16 swDisplayDevice;               /* +0x0e8 (supposé) */
    ubiS16 a_swViewport[CAM_C_lMaxViewport + 1]; /* +0x0ea (supposé) */
    GLD_tdstViewportAttributes_ a_stViewportAttributes[CAM_C_lMaxViewport + 1]; /* +0x0f4 */
    GLI_tdstCamera *a_hViewportCamera[CAM_C_lMaxViewport + 1]; /* +0x324 */
    ubiU8 aOther338[0x5d8 - 0x338];
    tdstViewportManagement *d_stViewportManagement; /* +0x5d8 */
    CAM_tdstCameraList stCameraList;      /* +0x5dc caméras du niveau */
    ubiU8 aOther5e8[0x610 - 0x5e8];
    HIE_tdstSuperObject *hProtectedCamera; /* +0x610 caméra jamais désactivée par un changement de viewport (supposé) */
    ubiU8 aOther614[0x1b3e - 0x614];
    ubiU8 ucCameraMode;                   /* +0x1b3e (supposé) */
} CAM_tdstEngineStructure_;
R3_CHECK_OFFSET(CAM_tdstEngineStructure_, a_swViewport, 0xea);
R3_CHECK_OFFSET(CAM_tdstEngineStructure_, a_stViewportAttributes, 0xf4);
R3_CHECK_OFFSET(CAM_tdstEngineStructure_, a_hViewportCamera, 0x324);
R3_CHECK_OFFSET(CAM_tdstEngineStructure_, ulDeltaTime, 0xb4);
R3_CHECK_OFFSET(CAM_tdstEngineStructure_, xTimeFactor, 0xbc);
R3_CHECK_OFFSET(CAM_tdstEngineStructure_, hProtectedCamera, 0x610);
R3_CHECK_OFFSET(CAM_tdstEngineStructure_, d_stViewportManagement, 0x5d8);
R3_CHECK_OFFSET(CAM_tdstEngineStructure_, stCameraList, 0x5dc);
R3_CHECK_OFFSET(CAM_tdstEngineStructure_, ucCameraMode, 0x1b3e);

/* ---- Interprète de l'IA : types dans src/ai/ai.h ---- */
#include "../ai/ai.h"
#define CAM_C_lGetSetTypeInteger 6        /* (supposé) */
#define CAM_C_lGetSetTypeVector 21        /* (supposé) */
#define CAM_C_lGetSetTypePerso 11         /* objet moteur d'un acteur (supposé) */

/* ---- Structure de mise à jour d'une caméra (208 octets, sur la pile ; remplie par
 * CAM_fn_vInitCameraStructure) ---- */
typedef struct CAM_tdstUpdateCamera {
    DNM_tdstReport_ *p_stReport;          /* +0x00 */
    DNM_stDynamics *p_stDynamics;         /* +0x04 */
    tdstCineinfo *p_stCineinfo;           /* +0x08 */
    tdstInternalStructurCineinfo *hWork;  /* +0x0c */
    tdstInternalStructurCineinfo *hCurrent; /* +0x10 */
    tdstInternalStructurCineinfo *hInit;  /* +0x14 */
    tdstInternalStructurCineinfo *hVisibility; /* +0x18 */
    HIE_tdstSuperObject *hCamera;         /* +0x1c */
    MTH3D_tdstVector stCameraPos;         /* +0x20 */
    MTH3D_tdstVector stMovePos;           /* +0x2c position calculée (supposé) */
    ubiU8 aUnknown38[0x44 - 0x38];
    MTH3D_tdstVector stReferenceRealPoint; /* +0x44 point de référence exact (acteur visé + décalage) */
    MTH3D_tdstVector stReferencePoint;    /* +0x50 point de référence (position moyenne si elle s'applique) */
    MTH3D_tdstVector stSecondRealPoint;   /* +0x5c même chose pour le second acteur visé */
    MTH3D_tdstVector stSecondPoint;       /* +0x68 */
    ubiS8 bAlphaBounded;                  /* +0x74 l'angle alpha a été borné (supposé) */
    ubiU8 aUnknown75[3];
    MTH_tdxReal xBoundedAlpha;            /* +0x78 alpha borné (supposé) */
    MTH_tdxReal xAlphaGap;                /* +0x7c écart signé entre alpha borné et alpha calculé */
    ubiS8 bKeepInertia;                   /* +0x80 nul : la mécanique repart sans inertie (supposé) */
    MTH3D_tdstVector stUnknown84;         /* +0x84 */
    ubiU8 bUnknown90;                     /* +0x90 */
    MTH3D_tdstVector stUnknown94;         /* +0x94 */
    MTH3D_tdstVector stTarget;            /* +0xa0 cible */
    MTH3D_tdstVector stUnknownAc;         /* +0xac transmis à la mécanique */
    MTH3D_tdstVector stRefAxisZ;          /* +0xb8 axe de référence (supposé) */
    MTH_tdxReal xLinearSpeed;             /* +0xc4 transmis à la mécanique (supposé) */
    MTH_tdxReal xAngularSpeed;            /* +0xc8 (supposé) */
    MTH_tdxReal xTargetSpeed;             /* +0xcc (supposé) */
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
 * 30 … 38 en +0x4c, 41 … 43 en +0x70, drapeaux (39 : poser/retirer, 40 : retirer) en +0x7c. */
typedef struct CAM_tdstCameraConstants {
    ubiU8 aUnknown00[8];
    MTH_tdxReal xSegmentParam1;           /* +0x08 passés à CAM_fn_cSendMultiSegment */
    MTH_tdxReal xSegmentParam2;           /* +0x0c */
    ubiU8 aUnknown10[0x18 - 0x10];
    MTH_tdxReal xAveragePosTime;          /* +0x18 durée de la moyenne de position de l'acteur visé (supposé) */
    ubiU8 aUnknown1c[0x28 - 0x1c];
    MTH_tdxReal xTurningSpeedThreshold;   /* +0x28 vitesse angulaire au-delà de laquelle l'acteur tourne */
    ubiU8 aUnknown2c[0x42 - 0x2c];
    ubiS16 swNbSegments;                  /* +0x42 (supposé) */
    ubiU8 aUnknown44[2];
    ubiS16 swBetterPosDelay;              /* +0x46 délai avant de chercher une meilleure position, en milliers (supposé) */
    ubiU8 aUnknown48[0x70 - 0x48];
    MTH_tdxReal xMaxAngleGap;             /* +0x70 écart d'angle au-delà duquel l'angle borné se rapproche par pas (supposé) */
    MTH_tdxReal xMechanicsUnknown64;      /* +0x74 recopié dans la mécanique (+0x64) */
    MTH_tdxReal xMechanicsUnknown74;      /* +0x78 recopié dans la mécanique (+0x74) */
    ubiS16 swFlags;                       /* +0x7c CAM_C_swConstFlag… */
    ubiU8 aUnknown7e[2];
} CAM_tdstCameraConstants;
R3_CHECK_OFFSET(CAM_tdstCameraConstants, xTurningSpeedThreshold, 0x28);
R3_CHECK_OFFSET(CAM_tdstCameraConstants, swNbSegments, 0x42);
R3_CHECK_OFFSET(CAM_tdstCameraConstants, xMaxAngleGap, 0x70);
R3_CHECK_OFFSET(CAM_tdstCameraConstants, swFlags, 0x7c);
_Static_assert(sizeof(CAM_tdstCameraConstants) == 128, "CAM_tdstCameraConstants");
#define CAM_C_swConstFlag_CutAngleOnGround 0x0001 /* coupure d'angle permise même au contact (supposé) */
#define CAM_C_swConstFlag_0004 0x0004
#define CAM_C_swConstFlag_NoBetterPos 0x0020 /* (supposé) */

/* ---- Globales du module (src/cam/globals.tsv) ---- */
extern CAM_tdstEngineStructure_ CAM_g_stEngineStructure;
extern CAM_tdstCameraConstants CAM_g_stCameraConstants;
extern CAM_tdstCameraConstants CAM_g_stSavedCameraConstants;
extern ubiS8 CAM_g_bNoDynChangeTheta;
extern ubiS8 CAM_g_bForceAxis;
extern ubiS8 CAM_g_bTestStaticWorld;
extern ubiU8 CAM_g_ucErmModuleId;
extern ubiU16 CAM_g_uwEngineMode;
extern DNM_stMecObstacle *CAM_g_d_stCollisionObstacles;
extern tdstInternalStructurCineinfo CAM_g_stWantedInternal;
extern ubiU8 CAM_g_bVisFailureBeforeBetterPos;

/* ---- Fonctions recompilées ---- */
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
 * quelconques, et l'appelant d'origine les élimine lui-même (extsb, clrlwi). Le code les convertit. */
ubiU32 fn_ucGetFunctionUltraOperator(ubiS32 eFuncId);
ubiU32 fn_ucGetProcedureUltraOperator(ubiS32 eProcedureId);
void fn_vGetUltraOperatorPerso(ubiU8 ucOperator, HIE_tdstSuperObject *hSO, HIE_tdstSuperObject **p_hPerso);
tdstNodeInterpret *fn_p_stEvalTree(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam);
DNM_stDynamics *fn_p_stDynamGetDynamics(CAM_tdstDynam_ *p_stDynam);
DNM_tdstParsingDatas_ *fn_p_stDynamGetParsingDatas(CAM_tdstDynam_ *p_stDynam);
DNM_tdstReport_ *fn_pstGetDNMReport(HIE_tdstSuperObject *hSO);
HIE_tdstSuperObject *fn_h_SectInfoGetCurrentSector(void *p_stSectInfo);
ubiS32 fn_cGetSectorCameraType(HIE_tdstSuperObject *hSector);
ubiU32 fn_bIsInFix(CAM_tdstEngineObject_ *p_stObject);
ubiU32 fn_bLevelHasTransitionMemory(void);
ubiS32 fn_lGetTransitionBloc(void);
void fn_vSectInfoInitForSingleCharacter(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stPos);
void fn_vGetViewportCoordinates(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc,
                                GLD_tdstViewportAttributes_ *p_stViewport);
void fn_vGetPersoSightAxisSystem(tdstCineinfo *p_stCineinfo, MTH3D_tdstVector *p_stSight,
                                 MTH3D_tdstVector *p_stFirst, MTH3D_tdstVector *p_stSecond);
void Erm_fn_ClearLastError(ubiU32 ulChannel);
void Erm_fn_v_UpdateLastError(ubiU16 uwModuleId, ubiU8 ucModuleId, ubiU32 ulChannel, ubiU16 uwErrorId,
                              ubiS32 lDebugLevel, ubiU8 ucOpenInfoWindow, ubiU8 ucStopForDebug, char *szMessage);
ubiS32 GLI_xCreateCamera(GLI_tdstCamera **p_hCamera, ubiS32 lMode);
MTH_tdxReal GLI_xSetCameraAspectAndRatio(GLI_tdstCamera *p_stCam, MTH_tdxReal xAspect, MTH_tdxReal xRatio);
ubiS32 GLI_xSetViewportCamera(ubiS16 swDevice, ubiS16 swViewport, GLI_tdstCamera *p_stCam);
void HMU_fn_vSetMemoriesInTransition1Mode(void);
void HMU_fn_vSetMemoriesInTransition2Mode(void);
void HMU_fn_vSetMemoriesInLevelMode(void);
void GAM_fn_vSetEngineInLevelMode(void);
void MAT_fn_vGetRotationVectors(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stX, MTH3D_tdstVector *p_stY,
                                MTH3D_tdstVector *p_stZ);
void MAT_fn_vSetRotationVectors(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stX, MTH3D_tdstVector *p_stY,
                                MTH3D_tdstVector *p_stZ);
/* CAM, pas encore recompilées */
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
void CAM_fn_vRemindSpeed(tdstCineinfo *p_stCineinfo, DNM_tdstMove_ *p_stMove);
void CAM_fn_vRemindPos(tdstCineinfo *p_stCineinfo, DNM_tdstMove_ *p_stMove);
void CAM_fn_vRemindTime(tdstCineinfo *p_stCineinfo, MTH_tdxReal xTime);
void CAM_fn_vUpdateGeneralCamera(CAM_tdstUpdateCamera *p_stUpdate);
void CAM_fn_vSendParametersToParsing(CAM_tdstUpdateCamera *p_stUpdate);
void MAT_fn_vRotateVector(MTH3D_tdstVector *p_stDst, MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stSrc);
void CAM_fn_vSetCineinfoWorkFromVisibility(tdstCineinfo *p_stCineinfo);
void CAM_fn_vComputeTargetedPersoPos(CAM_tdstUpdateCamera *p_stUpdate, HIE_tdstSuperObject *hPerso,
                                     MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stRealPos);
double CAM_fn_xComputeHorizontalAngle(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, MTH3D_tdstVector *p_stRef);
double CAM_fn_xComputeVerticalAngle(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, MTH3D_tdstVector *p_stRef);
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
HIE_tdstSuperObject *fn_h_StandardGameGetSuperObject(CAM_tdstStandardGame_ *p_stStdGame);
void fn_vOnAIErm_M_UpdateLastError(ubiU16 uwError, char *szMessage);
void fn_vTreatCameraHierarchy(HIE_tdstSuperObject *hCamera, ubiU8 bActive);
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);

/* ---- Fonctions de ce lot ---- */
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

#endif
