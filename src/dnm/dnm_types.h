/*
 * dnm_types.h — module DNM : structures de la mécanique des acteurs (bloc tdstDynam.p_stDynamics de l'objet
 * moteur), compte rendu de collision, obstacles. Seulement des types.
 *
 * Écart avec les templates (le code fait foi) : DNM_tdstDynamicsBaseBlock contient deux MAT_tdstTransformation,
 * qui font 0x54 octets et non 0x50 (voir mat.h). D'où, par rapport au template : m_stCurrentMatrix en +0xcc
 * (et non +0xc8), m_stImposeRotationMatrix en +0x120, bloc avancé en +0x14c (et non +0x144), bloc complexe
 * en +0x1d4, m_hPlatform en +0x27c. Vérifié par les accès : type de la matrice courante en +0xcc, translation
 * courante en +0x100, translation précédente en +0xac, plate-forme en +0x27c.
 * DNM_stMecObstacle n'a pas de template : disposition déduite des accès (taille 0x68).
 *
 * EN: dnm_types.h — DNM module: structures of actor mechanics (block tdstDynam.p_stDynamics of the engine
 * object), collision report, obstacles. Types only.
 *
 * Difference from the templates (the code is authoritative): DNM_tdstDynamicsBaseBlock contains two
 * MAT_tdstTransformation, which are 0x54 bytes and not 0x50 (see mat.h). Hence, relative to the template:
 * m_stCurrentMatrix at +0xcc (and not +0xc8), m_stImposeRotationMatrix at +0x120, advanced block at +0x14c
 * (and not +0x144), complex block at +0x1d4, m_hPlatform at +0x27c. Verified by the accesses: type of the
 * current matrix at +0xcc, current translation at +0x100, previous translation at +0xac, platform at +0x27c.
 * DNM_stMecObstacle has no template: layout deduced from the accesses (size 0x68).
 */
#ifndef R3_DNM_TYPES_H
#define R3_DNM_TYPES_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../mat/mat.h"
#include "../hie/hie.h"

typedef struct GMT_tdstGameMaterial GMT_tdstGameMaterial;    /* src/gmt/gmt.h */

/* Bloc de mécanique d'un acteur (DNM_tdstDynamicsBaseBlock + AdvancedBlock + ComplexBlock, à plat)
 * EN: Mechanics block of an actor (DNM_tdstDynamicsBaseBlock + AdvancedBlock + ComplexBlock, flattened) */
typedef struct DNM_stDynamics {
    /* bloc de base | EN: base block */
    ubiS32 m_lObjectType;                       /* +0x000 */
    void *m_pCurrentIdCard;                     /* +0x004 */
    ubiU32 ulFlags;                             /* +0x008 DNM_C_ulFlag… */
    ubiU32 ulEndFlags;                          /* +0x00c DNM_C_ulEndFlag… */
    MTH_tdxReal m_xGravity;                     /* +0x010 */
    MTH_tdxReal m_xSlopeLimit;                  /* +0x014 */
    MTH_tdxReal m_xCosSlope;                    /* +0x018 cosinus de la pente limite : sol si Nz >= cos
                                                 * EN: +0x018 cosine of the slope limit: ground if Nz >= cos */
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
    struct DNM_tdstReport *m_pstReport;         /* +0x148 compte rendu (alloué à la demande)
                                                 * EN: +0x148 report (allocated on demand) */
    /* bloc avancé (+0x14c) | EN: advanced block (+0x14c) */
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
    /* bloc complexe (+0x1d4) | EN: complex block (+0x1d4) */
    MTH_tdxReal m_xTiltIntensity;               /* +0x1d4 */
    MTH_tdxReal m_xTiltInertia;                 /* +0x1d8 */
    MTH_tdxReal m_xTiltOrigin;                  /* +0x1dc */
    MTH_tdxReal m_xTiltAngle;                   /* +0x1e0 */
    MTH_tdxReal m_xHangingLimit;                /* +0x1e4 */
    MTH3D_tdstVector m_stContact;               /* +0x1e8 */
    MTH3D_tdstVector m_stFallTranslation;       /* +0x1f4 */
    ubiU8 m_stExternalDatas[0x7c];              /* +0x200 tdstMACDPID (non utilisé ici)
                                                 * EN: +0x200 tdstMACDPID (not used here) */
    HIE_tdstSuperObject *m_hPlatform;           /* +0x27c */
    MAT_tdstTransformation m_stComplexMatrix1;  /* +0x280 (bloc complexe, rôle inconnu)
                                                 * EN: +0x280 (complex block, unknown role) */
    MAT_tdstTransformation m_stComplexMatrix2;  /* +0x2d4 */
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
R3_CHECK_OFFSET(DNM_stDynamics, m_stComplexMatrix2, 0x2d4);

/* Obstacle rencontré pendant la collision (taille 0x68) | EN: Obstacle encountered during collision (size 0x68) */
typedef struct DNM_stMecObstacle {
    MTH_tdxReal m_xRate;                        /* +0x00 instant du choc (0 … 1) | EN: +0x00 impact instant (0 … 1) */
    MTH3D_tdstVector m_stNorm;                  /* +0x04 normale de la face | EN: +0x04 face normal */
    MTH3D_tdstVector m_stContact;               /* +0x10 point de contact | EN: +0x10 contact point */
    GMT_tdstGameMaterial *m_hMyMaterial;        /* +0x1c */
    GMT_tdstGameMaterial *m_hCollidedMaterial;  /* +0x20 */
    HIE_tdstSuperObject *m_hSupObj;             /* +0x24 supposé | EN: +0x24 assumed */
    ubiU32 m_ulFlags;                           /* +0x28 DNM_C_ulObsFlag… */
    ubiS16 m_xOtherType;                        /* +0x2c non utilisé ici | EN: +0x2c not used here */
    ubiS16 m_xType;                             /* +0x2e DNM_C_xObs… ; DNM_C_xObsDeleted = écarté
                                                 * EN: +0x2e DNM_C_xObs… ; DNM_C_xObsDeleted = discarded */
    MTH3D_tdstVector m_stTranslation;           /* +0x30 */
    MTH3D_tdstVector m_stZoneMove;              /* +0x3c déplacement de la zone de collision (supposé)
                                                 * EN: +0x3c displacement of the collision zone (assumed) */
    MTH3D_tdstVector m_stZoneCenter;            /* +0x48 centre de la zone de collision au départ (supposé)
                                                 * EN: +0x48 center of the collision zone at the start (assumed) */
    MTH_tdxReal m_xZoneRadius;                  /* +0x54 rayon de la zone de collision (nom supposé)
                                                 * EN: +0x54 radius of the collision zone (assumed name) */
    MTH_tdxReal xValue58;                       /* +0x58 rôle inconnu (COL_g_xObstacleInitValue58)
                                                 * EN: +0x58 unknown role (COL_g_xObstacleInitValue58) */
    MTH_tdxReal xValue5c;                       /* +0x5c rôle inconnu (COL_g_xObstacleInitValue5c)
                                                 * EN: +0x5c unknown role (COL_g_xObstacleInitValue5c) */
    ubiU8 aUnknown60[8];                        /* +0x60 */
} DNM_stMecObstacle;
R3_CHECK_OFFSET(DNM_stMecObstacle, m_hCollidedMaterial, 0x20);
R3_CHECK_OFFSET(DNM_stMecObstacle, m_ulFlags, 0x28);
R3_CHECK_OFFSET(DNM_stMecObstacle, m_xType, 0x2e);
R3_CHECK_OFFSET(DNM_stMecObstacle, m_stTranslation, 0x30);
R3_CHECK_OFFSET(DNM_stMecObstacle, m_xZoneRadius, 0x54);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(DNM_stMecObstacle) == 0x68, "DNM_stMecObstacle");
#endif

/* Obstacle tel que rangé dans le compte rendu (DNM_tdstObstacle, 0x28 octets, template confirmé)
 * EN: Obstacle as stored in the report (DNM_tdstObstacle, 0x28 bytes, template confirmed) */
typedef struct DNM_tdstObstacle {
    MTH_tdxReal m_xRate;                        /* +0x00 */
    MTH3D_tdstVector m_stNorm;                  /* +0x04 */
    MTH3D_tdstVector m_stContact;               /* +0x10 */
    GMT_tdstGameMaterial *hMyMaterial;          /* +0x1c */
    GMT_tdstGameMaterial *hCollidedMaterial;    /* +0x20 */
    HIE_tdstSuperObject *mp_stSupObj;           /* +0x24 */
} DNM_tdstObstacle;

/* Mouvement (vitesse ou position : translation et rotation)
 * EN: Movement (speed or position: translation and rotation) */
typedef struct DNM_tdstMove {
    MTH3D_tdstVector m_stLinear;                /* +0x00 */
    MTH_tdxReal m_xAngle;                       /* +0x0c rotation : angle | EN: +0x0c rotation: angle */
    MTH3D_tdstVector m_stAxis;                  /* +0x10 rotation : axe | EN: +0x10 rotation: axis */
} DNM_tdstMove;

/* Compte rendu de la mécanique (DNM_stDynamics.m_pstReport, template DNM_tdstReport)
 * EN: Mechanics report (DNM_stDynamics.m_pstReport, template DNM_tdstReport) */
typedef struct DNM_tdstReport {
    ubiU32 m_ulPrevSurfaceState;                /* +0x00 */
    ubiU32 m_ulCurrSurfaceState;                /* +0x04 DNM_C_ulSurfaceState… */
    DNM_tdstObstacle m_stObstacle;              /* +0x08 */
    DNM_tdstObstacle m_stGround;                /* +0x30 */
    DNM_tdstObstacle m_stWall;                  /* +0x58 */
    DNM_tdstObstacle m_stCharacter;             /* +0x80 */
    DNM_tdstObstacle m_stWater;                 /* +0xa8 */
    DNM_tdstObstacle m_stCeil;                  /* +0xd0 */
    DNM_tdstMove m_stAbsolutePrevSpeed;         /* +0xf8 */
    DNM_tdstMove m_stAbsoluteCurrSpeed;         /* +0x114 */
    DNM_tdstMove m_stAbsolutePrevPosition;      /* +0x130 */
    DNM_tdstMove m_stAbsoluteCurrPosition;      /* +0x14c */
    ubiS8 m_cBitField;                          /* +0x168 */
} DNM_tdstReport;
R3_CHECK_OFFSET(DNM_tdstReport, m_stCharacter, 0x80);
R3_CHECK_OFFSET(DNM_tdstReport, m_stCeil, 0xd0);

R3_CHECK_OFFSET(DNM_tdstReport, m_stAbsoluteCurrSpeed.m_xAngle, 0x120);
R3_CHECK_OFFSET(DNM_tdstReport, m_cBitField, 0x168);

/* Données de pilotage de la mécanique d'une caméra (template DNM_tdstParsingDatas)
 * EN: Control data of a camera's mechanics (template DNM_tdstParsingDatas) */
typedef struct DNM_tdstParsingDatas {
    MTH3D_tdstVector stPosition;          /* +0x00 */
    MTH_tdxReal xOutAlpha;                /* +0x0c */
    MTH3D_tdstVector stVector;            /* +0x10 cible de la caméra | EN: +0x10 camera target */
} DNM_tdstParsingDatas;

#endif
