/*
 * perso.c — aides de l'IA sur un perso : lancer de rayon de collision, contact avec le sol, axes du perso.
 * Globales : src/ai_interp/globals.tsv.
 */
#include "ai_interp.h"

/* Paramètres du lancer de rayon lus par fn_vComputeCollideResult */
extern MTH3D_tdstVector AI_g_stCollideRayOrigin;
extern MTH3D_tdstVector AI_g_stCollideRayDirection;
extern ubiU32 AI_g_ulCollideRayFlags;
extern ubiU32 AI_g_ulCollideRayTime;
extern ubiU32 AI_g_ulCollideRayResultA;
extern ubiU32 AI_g_ulCollideRayResultB;

void fn_vComputeCollideResult(HIE_tdstSuperObject *hSO);
void *fn_pstGetDNMReport(HIE_tdstSuperObject *hSO);
void *fn_p_stDynamGetDynamics(void *p_stDynam);

/* Mécanique d'un perso (vue partielle de DNM_stDynamics) */
typedef struct AI_tdstDynamicsView {
    ubiU8 aUnknown00[8];
    ubiU32 ulFlags;                        /* +0x08 */
} AI_tdstDynamicsView;
#define AI_C_ulDynamicsBanking 0x8           /* inclinaison dans les virages (supposé) */

/* Compte rendu de la mécanique (vue partielle) */
typedef struct AI_tdstReportView {
    ubiU32 ulPrevSurfaceState;             /* +0x00 */
    ubiU32 ulCurrSurfaceState;             /* +0x04 bit 0 : au sol (supposé) */
} AI_tdstReportView;
#define AI_C_ulSurfaceStateGround 0x1

/* 0x72640 — lance un rayon depuis p_stOrigin dans la direction p_stDirection pour le perso */
void fn_CollisionRayCast(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stOrigin, MTH3D_tdstVector *p_stDirection,
                         ubiU32 ulFlags)
{
    ubiU32 ulTime = AI_g_stEngineStructure.ulCurrentTimerCount;

    R3_CopyWord(&AI_g_stCollideRayOrigin.xX, &p_stOrigin->xX);
    R3_CopyWord(&AI_g_stCollideRayOrigin.xY, &p_stOrigin->xY);
    R3_CopyWord(&AI_g_stCollideRayOrigin.xZ, &p_stOrigin->xZ);
    R3_CopyWord(&AI_g_stCollideRayDirection.xX, &p_stDirection->xX);
    R3_CopyWord(&AI_g_stCollideRayDirection.xY, &p_stDirection->xY);
    R3_CopyWord(&AI_g_stCollideRayDirection.xZ, &p_stDirection->xZ);
    AI_g_ulCollideRayFlags = ulFlags;
    AI_g_ulCollideRayTime = ulTime;
    AI_g_ulCollideRayResultB = 0;
    AI_g_ulCollideRayResultA = 0;
    fn_vComputeCollideResult(hSO);
}

/* 0x72ff0 — le perso touche-t-il le sol (d'après sa mécanique) ? */
ubiU8 fn_bCollideWithGround(HIE_tdstSuperObject *hSO)
{
    AI_tdstReportView *p_stReport = fn_pstGetDNMReport(hSO);

    if (p_stReport == NULL)
        return 0;
    return (p_stReport->ulCurrSurfaceState & AI_C_ulSurfaceStateGround) != 0;
}

/* 0x73080 — axe vertical du perso (troisième axe de sa matrice globale) ; le vecteur reçoit d'abord (0, 0, 1) ou
 * (0, 0, 0) selon l'inclinaison de la mécanique */
void fn_GetPersoBanking(MTH3D_tdstVector *p_stBanking, HIE_tdstSuperObject *hSO)
{
    MAT_tdstTransformation *p_stGlobal;
    void *p_stDynam;
    MTH3D_tdstVector stI, stJ;

    HIE_fn_vUpdateGlobalMatrix(hSO);
    p_stDynam = AI_M_p_stEngineObject(hSO)->h_Dynam;
    p_stGlobal = hSO->hGlobalMatrix;
    if (p_stDynam != NULL) {
        AI_tdstDynamicsView *p_stDynamics = fn_p_stDynamGetDynamics(p_stDynam);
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

/* 0x73190 — axe de côté du perso (premier axe de sa matrice globale mise à jour) */
void fn_GetPersoHorizon(MTH3D_tdstVector *p_stHorizon, HIE_tdstSuperObject *hSO)
{
    HIE_fn_vUpdateGlobalMatrix(hSO);
    MAT_fn_vGetRotationVectorBaseI(hSO->hGlobalMatrix, p_stHorizon);
}

/* 0x73230 — second axe de la matrice globale (vers l'arrière du perso) */
void fn_GetPersoNegativeSighting(MTH3D_tdstVector *p_stSighting, HIE_tdstSuperObject *hSO)
{
    MAT_fn_vGetRotationVectorBaseJ(hSO->hGlobalMatrix, p_stSighting);
}

/* 0x732c0 — direction du regard du perso : opposé du second axe (signe inversé bit à bit) */
void fn_GetPersoSighting(MTH3D_tdstVector *p_stSighting, HIE_tdstSuperObject *hSO)
{
    ubiU32 *p_ulWord = (ubiU32 *)p_stSighting;

    MAT_fn_vGetRotationVectorBaseJ(hSO->hGlobalMatrix, p_stSighting);
    p_ulWord[0] ^= 0x80000000u;
    p_ulWord[1] ^= 0x80000000u;
    p_ulWord[2] ^= 0x80000000u;
}
