/*
 * perso.c — aides de l'IA sur un perso : lancer de rayon de collision, contact avec le sol, axes du perso.
 * Globales : src/ai_interp/globals.tsv.
 * EN: perso.c — AI helpers on a character: collision ray cast, ground contact, axes of the character.
 * Globals: src/ai_interp/globals.tsv.
 */
#include "ai_interp.h"

/* Paramètres du lancer de rayon lus par fn_vComputeCollideResult
 * EN: Parameters of the ray cast read by fn_vComputeCollideResult */
extern MTH3D_tdstVector AI_g_stCollideRayOrigin;
extern MTH3D_tdstVector AI_g_stCollideRayDirection;
extern ubiU32 AI_g_ulCollideRayFlags;
extern ubiU32 AI_g_ulCollideRayTime;
extern void *AI_g_ulCollideRayResultA;
extern HIE_tdstSuperObject *AI_g_ulCollideRayResultB;

void fn_vComputeCollideResult(HIE_tdstSuperObject *hSO);
DNM_tdstReport *fn_pstGetDNMReport(HIE_tdstSuperObject *hSO);
DNM_stDynamics *fn_p_stDynamGetDynamics(tdstDynam *p_stDynam);

/* DNM_stDynamics.ulFlags */
#define AI_C_ulDynamicsBanking 0x8           /* inclinaison dans les virages (supposé) | EN: lean in turns (assumed) */

/* DNM_tdstReport.m_ulCurrSurfaceState */
#define AI_C_ulSurfaceStateGround 0x1

/* 0x72640 — lance un rayon depuis p_stOrigin dans la direction p_stDirection pour le perso
 * EN: casts a ray from p_stOrigin in direction p_stDirection for the character */
void fn_CollisionRayCast(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stOrigin, MTH3D_tdstVector *p_stDirection,
                         ubiU32 ulFlags)
{
    ubiU32 ulTime = GAM_g_stEngineStructure.ulCurrentTimerCount;

    R3_CopyWord(&AI_g_stCollideRayOrigin.xX, &p_stOrigin->xX);
    R3_CopyWord(&AI_g_stCollideRayOrigin.xY, &p_stOrigin->xY);
    R3_CopyWord(&AI_g_stCollideRayOrigin.xZ, &p_stOrigin->xZ);
    R3_CopyWord(&AI_g_stCollideRayDirection.xX, &p_stDirection->xX);
    R3_CopyWord(&AI_g_stCollideRayDirection.xY, &p_stDirection->xY);
    R3_CopyWord(&AI_g_stCollideRayDirection.xZ, &p_stDirection->xZ);
    AI_g_ulCollideRayFlags = ulFlags;
    AI_g_ulCollideRayTime = ulTime;
    AI_g_ulCollideRayResultB = NULL;
    AI_g_ulCollideRayResultA = NULL;
    fn_vComputeCollideResult(hSO);
}

/* 0x72ff0 — le perso touche-t-il le sol (d'après sa mécanique) ?
 * EN: is the character touching the ground (according to its mechanics)? */
ubiU8 fn_bCollideWithGround(HIE_tdstSuperObject *hSO)
{
    DNM_tdstReport *p_stReport = fn_pstGetDNMReport(hSO);

    if (p_stReport == NULL)
        return 0;
    return (p_stReport->m_ulCurrSurfaceState & AI_C_ulSurfaceStateGround) != 0;
}

/* 0x73080 — axe vertical du perso (troisième axe de sa matrice globale) ; le vecteur reçoit d'abord (0, 0, 1) ou
 * (0, 0, 0) selon l'inclinaison de la mécanique
 * EN: vertical axis of the character (third axis of its global matrix); the vector first receives (0, 0, 1) or
 * (0, 0, 0) depending on the lean of the mechanics */
void fn_GetPersoBanking(MTH3D_tdstVector *p_stBanking, HIE_tdstSuperObject *hSO)
{
    MAT_tdstTransformation *p_stGlobal;
    tdstDynam *p_stDynam;
    MTH3D_tdstVector stI, stJ;

    HIE_fn_vUpdateGlobalMatrix(hSO);
    p_stDynam = M_hEngineObject(hSO)->h_Dynam;
    p_stGlobal = hSO->hGlobalMatrix;
    if (p_stDynam != NULL) {
        DNM_stDynamics *p_stDynamics = fn_p_stDynamGetDynamics(p_stDynam);
        if (p_stDynamics != NULL && (p_stDynamics->ulFlags & AI_C_ulDynamicsBanking)) {
            p_stBanking->xX = 0.0f;
            p_stBanking->xY = 0.0f;
            p_stBanking->xZ = 1.0f;
        } else {
            p_stBanking->xX = 0.0f;
            p_stBanking->xY = 0.0f;
            p_stBanking->xZ = 0.0f;
        }
    }
    MAT_fn_vGetRotationVectors(p_stGlobal, &stI, &stJ, p_stBanking);
}

/* 0x73190 — axe de côté du perso (premier axe de sa matrice globale mise à jour)
 * EN: side axis of the character (first axis of its updated global matrix) */
void fn_GetPersoHorizon(MTH3D_tdstVector *p_stHorizon, HIE_tdstSuperObject *hSO)
{
    HIE_fn_vUpdateGlobalMatrix(hSO);
    MAT_fn_vGetRotationVectorBaseI(hSO->hGlobalMatrix, p_stHorizon);
}

/* 0x73230 — second axe de la matrice globale (vers l'arrière du perso)
 * EN: second axis of the global matrix (toward the back of the character) */
void fn_GetPersoNegativeSighting(MTH3D_tdstVector *p_stSighting, HIE_tdstSuperObject *hSO)
{
    MAT_fn_vGetRotationVectorBaseJ(hSO->hGlobalMatrix, p_stSighting);
}

/* 0x732c0 — direction du regard du perso : opposé du second axe (signe inversé bit à bit)
 * EN: look direction of the character: opposite of the second axis (sign inverted bit by bit) */
void fn_GetPersoSighting(MTH3D_tdstVector *p_stSighting, HIE_tdstSuperObject *hSO)
{
    ubiU32 *p_ulWord = (ubiU32 *)p_stSighting;

    MAT_fn_vGetRotationVectorBaseJ(hSO->hGlobalMatrix, p_stSighting);
    p_ulWord[0] ^= 0x80000000u;
    p_ulWord[1] ^= 0x80000000u;
    p_ulWord[2] ^= 0x80000000u;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
void *AI_g_ulCollideRayResultA;   /* données+0x16ba70 */
#endif /* R3_NATIVE */
