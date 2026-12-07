/*
 * dnm.h — module DNM (dynamique des acteurs : cartes d'identité, mécanique de base).
 * Structures (DNM_stDynamics, compte rendu, obstacles) : dnm_types.h.
 */
#ifndef R3_DNM_H
#define R3_DNM_H

#include "../mec/mec.h"

/* Types de carte d'identité (premier mot de la carte) — nom supposé */
#define DNM_C_lIdCardBase 1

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
