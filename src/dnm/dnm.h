/*
 * dnm.h — module DNM (dynamique des acteurs : cartes d'identité, mécanique de base).
 * Les structures DNM_stDynamics et DNM_stMecObstacle sont pour l'instant définies dans src/mec/mec.h.
 */
#ifndef R3_DNM_H
#define R3_DNM_H

#include "../mec/mec.h"

/* Types de carte d'identité (premier mot de la carte) — nom supposé */
#define DNM_C_lIdCardBase 1

/* Obstacle tel que rangé dans le compte rendu (DNM_tdstObstacle, 0x28 octets, template confirmé) */
typedef struct DNM_tdstObstacle {
    MTH_tdxReal m_xRate;                        /* +0x00 */
    MTH3D_tdstVector m_stNorm;                  /* +0x04 */
    MTH3D_tdstVector m_stContact;               /* +0x10 */
    GMT_tdstGameMaterial *hMyMaterial;          /* +0x1c */
    GMT_tdstGameMaterial *hCollidedMaterial;    /* +0x20 */
    HIE_tdstSuperObject *mp_stSupObj;           /* +0x24 */
} DNM_tdstObstacle;

/* Compte rendu de la mécanique (DNM_stDynamics.m_pstReport) — seuls les champs utilisés sont détaillés */
typedef struct DNM_tdstReport {
    ubiU32 m_ulPrevSurfaceState;                /* +0x00 */
    ubiU32 m_ulCurrSurfaceState;                /* +0x04 DNM_C_ulSurfaceState… */
    DNM_tdstObstacle m_stObstacle;              /* +0x08 */
    DNM_tdstObstacle m_stGround;                /* +0x30 */
    DNM_tdstObstacle m_stWall;                  /* +0x58 */
    DNM_tdstObstacle m_stCharacter;             /* +0x80 */
    DNM_tdstObstacle m_stWater;                 /* +0xa8 */
    DNM_tdstObstacle m_stCeil;                  /* +0xd0 */
} DNM_tdstReport;
R3_CHECK_OFFSET(DNM_tdstReport, m_stCharacter, 0x80);
R3_CHECK_OFFSET(DNM_tdstReport, m_stCeil, 0xd0);

/* m_ulCurrSurfaceState : contact avec un personnage (nom supposé) */
#define DNM_C_ulSurfaceStateCharacter 0x00000080u

ubiS32 DNM_fn_eIdentityCardGetType(void *p_stIdCard);
void DNM_fn_vChangeIdCard(DNM_stDynamics *p_stDyn, void *p_stIdCard);
void DNM_fn_vInitBaseMechanic(DNM_stDynamics *p_stDyn);
void DNM_fn_vSetHangingLimit(DNM_stDynamics *p_stDyn, MTH_tdxReal xLimit);
/* fonctions de ce module pas encore recompilées */
void DNM_fn_vInitDynamic(DNM_stDynamics *p_stDyn, void *p_stIdCard);
void DNM_fn_vDynamicsInitDefault(DNM_stDynamics *p_stDyn);

#endif
