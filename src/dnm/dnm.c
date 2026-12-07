/*
 * dnm.c — module DNM : cartes d'identité et petites fonctions de la dynamique.
 */
#include "dnm.h"

/* 0x14b6f0 : type d'une carte d'identité (premier mot) */
ubiS32 DNM_fn_eIdentityCardGetType(void *p_stIdCard)
{
    return *(ubiS32 *)p_stIdCard;
}

/* 0x14a730 : change la carte d'identité de l'acteur (une carte de base réinitialise d'abord la dynamique) */
void DNM_fn_vChangeIdCard(DNM_stDynamics *p_stDyn, void *p_stIdCard)
{
    if (*(ubiS32 *)p_stIdCard == DNM_C_lIdCardBase)
        DNM_fn_vInitDynamic(p_stDyn, p_stIdCard);
    p_stDyn->m_pCurrentIdCard = p_stIdCard;
}

/* 0x14abf0 */
void DNM_fn_vInitBaseMechanic(DNM_stDynamics *p_stDyn)
{
    DNM_fn_vDynamicsInitDefault(p_stDyn);
}

/* 0x14b960 : limite de suspension ; relative à la hauteur de la plate-forme s'il y en a une */
void DNM_fn_vSetHangingLimit(DNM_stDynamics *p_stDyn, MTH_tdxReal xLimit)
{
    HIE_tdstSuperObject *hPlatform = p_stDyn->m_hPlatform;

    if (hPlatform != NULL) {
        MAT_tdstTransformation *p_stGlobal = (MAT_tdstTransformation *)hPlatform->hGlobalMatrix;
        p_stDyn->m_xHangingLimit = xLimit - p_stGlobal->stTransformMatrix.stCol_3.xZ;
    } else {
        p_stDyn->m_xHangingLimit = xLimit;
    }
}
