/*
 * dnm.h — module DNM (dynamique des acteurs : cartes d'identité, mécanique de base).
 * Structures (DNM_stDynamics, compte rendu, obstacles) : dnm_types.h.
 * EN: dnm.h — DNM module (actor dynamics: identity cards, base mechanics).
 * Structures (DNM_stDynamics, report, obstacles): dnm_types.h.
 */
#ifndef R3_DNM_H
#define R3_DNM_H

#include "../mec/mec.h"

/* Types de carte d'identité (premier mot de la carte) — nom supposé
 * EN: Identity card types (first word of the card) — assumed name */
#define DNM_C_lIdCardBase 1

/* m_ulCurrSurfaceState : contact avec un personnage (nom supposé)
 * EN: m_ulCurrSurfaceState: contact with a character (assumed name) */
#define DNM_C_ulSurfaceStateCharacter 0x00000080u

ubiS32 DNM_fn_eIdentityCardGetType(void *p_stIdCard);
void DNM_fn_vChangeIdCard(DNM_stDynamics *p_stDyn, void *p_stIdCard);
void DNM_fn_vInitBaseMechanic(DNM_stDynamics *p_stDyn);
void DNM_fn_vSetHangingLimit(DNM_stDynamics *p_stDyn, MTH_tdxReal xLimit);
DNM_tdstReport *DNM_p_stReportDefaultInit(DNM_tdstReport *p_stReport);
MTH_tdxReal DNM_fn_xDynamicsCameraAngleParsing(MTH_tdxReal xSpeed, MTH_tdxReal xRate, MTH_tdxReal xInertia,
                                              MTH_tdxReal xAngle, MTH_tdxReal xLast, char bNoParsing,
                                              char bNoInertia);
void DNM_fn_vDynamicsCopyClone(DNM_stDynamics *p_stDst, DNM_stDynamics *p_stSrc);
void DNM_fn_vDynamicsInitDefault(DNM_stDynamics *p_stDyn);
void DNM_fn_vInitDynamic(DNM_stDynamics *p_stDyn, void *p_vIdCard);
void DNM_fn_vDynamicsTakeCareOfLastMove(MTH3D_tdstVector *p_stMove, MTH3D_tdstVector *p_stLastMove,
                                        MTH_tdxReal xRatio);

/* Vague 5 : mécanique des caméras | EN: Wave 5: camera mechanics */
void DNM_fn_vDynamicsCameraPositionParsing(MTH_tdxReal xSpeed, MTH_tdxReal xIncreaseSpeed, MTH_tdxReal xDecreaseSpeed,
                                           MTH_tdxReal xLastSpeed, ubiS8 cNoParsing, ubiS8 cNoInertia,
                                           MTH3D_tdstVector *p_stCurrent, MTH3D_tdstVector *p_stMove,
                                           MTH3D_tdstVector *p_stOut, MTH3D_tdstVector *p_stMoveOut);
DNM_stDynamics *DNM_p_stDynamicsCameraParsing(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO,
                                              DNM_tdstParsingDatas *p_stParsing, void *p_vUnused, MTH_tdxReal xDT);
DNM_stDynamics *DNM_p_stDynamicsCameraMechanics(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO,
                                                DNM_tdstParsingDatas *p_stParsing, void *p_vData, MTH_tdxReal xDT);
DNM_stMecObstacle *DNM_p_stObstacleCameraObstacle(DNM_stMecObstacle *p_stObstacle, DNM_stDynamics *p_stDyn,
                                                  DNM_tdstParsingDatas *p_stParsing, HIE_tdstSuperObject *hSO,
                                                  MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stNewPos,
                                                  MTH_tdxReal xDT);

#endif
