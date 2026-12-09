/*
 * mec_obstacles_v7.c — module MEC, grandes fonctions de gestion des obstacles (vague 7) : plafond « Gi »
 * (MEC_fn_vGiObstacleManagement), escalade, sol, et mécanique de base.
 */
#include "mec.h"
#include "../platform/r3_port.h"
#include "../gam/gam_object.h"
#include <stddef.h>
#include <stdint.h>

extern DNM_stMecObstacle *CAM_g_d_stCollisionObstacles;

#define MEC_C_xZero 0.0f
#define MEC_C_xOne 1.0f
#define MEC_C_xNullTranslation 0.0010000000474974513f   /* translation considérée nulle en dessous */
#define MEC_C_xGiMinStep 0.3499999940395355f            /* décollement minimal du plafond (supposé) */
#define MEC_C_xGiWallCos 0.7070000171661377f            /* mur : normale à moins de 45° de l'opposée du plafond */
#define MEC_C_xGiWallMinDepth -0.009999999776482582f    /* mur au-dessous du contact du plafond, à 1 cm près */
#define MEC_C_lGiMaxRecursion 5                         /* au-delà, la position précédente est gardée */
#define MEC_C_lGiAdjustMinRecursion 2
#define MEC_C_ulEndFlagCollisionPending 0x00000010u   /* (voir mec.c) */
#define MEC_C_ulEndFlagCollideObstacle 0x00010000u

/* |x| par le bit de signe */
static inline MTH_tdxReal MEC_M_xAbs(MTH_tdxReal x)
{
    return R3_BitsFloat(R3_FloatBits(x) & 0x7FFFFFFFu);
}

/* x vaut-il ±0 ? (test sur les bits) */
static inline ACP_tdxBool MEC_M_bIsZeroBits(MTH_tdxReal x)
{
    return (R3_FloatBits(x) & 0x7FFFFFFFu) == 0;
}

/* Obstacle de type 7 ou 8 ; test sur 16 bits non signés, comme l'original */
static inline ACP_tdxBool MEC_M_bIsType7Or8(ubiS16 xType)
{
    return (ubiU16)(xType - DNM_C_xObsType7) <= 1;
}

/* Le matériau de collision porte-t-il tous les bits xBits ? (faux si le matériau est invalide) */
static inline ACP_tdxBool MEC_M_bCollideMaterialHas(GMT_tdstCollideMaterial *hCollideMat, GMT_tdxMask xBits)
{
    return hCollideMat != GMT_C_InvalidCollideMaterial && (hCollideMat->xIdentifier & xBits) == xBits;
}

/* Une transformation identité devient une translation (avant d'en écrire la translation) */
static inline void MEC_M_IdentityBecomesTranslation(MAT_tdstTransformation *p_stT)
{
    if (p_stT->eType == MAT_C_ucIdentityMatrix)
        p_stT->eType = MAT_C_ucTranslation;
}

#define MEC_M_Translation(p_stT) ((p_stT)->stTransformMatrix.stCol_3)

/* Écrit la translation (W = 1) de p_stT (identité : devient une translation) ; mots bruts */
static void MEC_fn_vSetTranslationWords(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stV)
{
    MEC_M_IdentityBecomesTranslation(p_stT);
    R3_CopyWord(&MEC_M_Translation(p_stT).xX, &p_stV->xX);
    R3_CopyWord(&MEC_M_Translation(p_stT).xY, &p_stV->xY);
    R3_CopyWord(&MEC_M_Translation(p_stT).xZ, &p_stV->xZ);
    MEC_M_Translation(p_stT).xW = MEC_C_xOne;
}

/* La position courante reprend la précédente (le déplacement de l'image est annulé) */
static void MEC_fn_vCancelMove(DNM_stDynamics *p_stDyn)
{
    MEC_fn_vSetTranslationWords(&p_stDyn->m_stCurrentMatrix,
                                (MTH3D_tdstVector *)&MEC_M_Translation(&p_stDyn->m_stPreviousMatrix));
}

/* Vitesse précédente nulle */
static inline void MEC_fn_vResetPreviousSpeed(DNM_stDynamics *p_stDyn)
{
    p_stDyn->m_stPreviousSpeed.xX = MEC_C_xZero;
    p_stDyn->m_stPreviousSpeed.xY = MEC_C_xZero;
    p_stDyn->m_stPreviousSpeed.xZ = MEC_C_xZero;
}

/* Fin d'une gestion d'obstacles sans réponse : collision signalée (si aucune gestion de base n'est en cours :
 * « bf eq » sur le bit 0x10, corrigé en vague 8) et, si l'acteur veut le compte rendu, l'état de surface courant
 * reprend le précédent */
static void MEC_fn_vEndWithoutResponse(DNM_stDynamics *p_stDyn)
{
    if (!(p_stDyn->ulEndFlags & MEC_C_ulEndFlagCollisionPending))
        p_stDyn->ulEndFlags |= MEC_C_ulEndFlagCollideObstacle;
    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagReportCharacter)
        p_stDyn->m_pstReport->m_ulCurrSurfaceState = p_stDyn->m_pstReport->m_ulPrevSurfaceState;
}

/* Pas de collision : la matrice courante reprend la précédente, vitesse nulle */
static void MEC_fn_vGiNoCollision(DNM_stDynamics *p_stDyn)
{
    R3_MemMove(&p_stDyn->m_stCurrentMatrix, &p_stDyn->m_stPreviousMatrix, sizeof(MAT_tdstTransformation));
    MEC_fn_vResetPreviousSpeed(p_stDyn);
    MEC_fn_vEndWithoutResponse(p_stDyn);
}

/* Position courante = position cible + ajustement calculé sur les obstacles (à partir du rang lFirst) ; le
 * déplacement *p_stMove perd ce qui a été fait, et la position précédente devient la courante */
static void MEC_fn_vGiAdjust(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stTarget, MTH3D_tdstVector *p_stMove,
                             ubiS32 lNbObs, ubiS32 lFirst)
{
    MTH3D_tdstVector stAdjust, stPos;
    MTH_tdxReal xDX, xDY, xDZ;
    MAT_tdstTransformation *p_stCur = &p_stDyn->m_stCurrentMatrix;
    MAT_tdstTransformation *p_stPrev = &p_stDyn->m_stPreviousMatrix;

    MEC_fn_vComputeAdjustVector(&stAdjust, p_stDyn, lNbObs, CAM_g_d_stCollisionObstacles, lFirst);
    stPos.xY = p_stTarget->xY + stAdjust.xY;
    stPos.xZ = p_stTarget->xZ + stAdjust.xZ;
    stPos.xX = p_stTarget->xX + stAdjust.xX;
    MEC_fn_vSetTranslationWords(p_stCur, &stPos);
    xDY = MEC_M_Translation(p_stCur).xY - MEC_M_Translation(p_stPrev).xY;
    xDZ = MEC_M_Translation(p_stCur).xZ - MEC_M_Translation(p_stPrev).xZ;
    xDX = MEC_M_Translation(p_stCur).xX - MEC_M_Translation(p_stPrev).xX;
    p_stMove->xY = p_stMove->xY - xDY;
    p_stMove->xX = p_stMove->xX - xDX;
    p_stMove->xZ = p_stMove->xZ - xDZ;
    MEC_fn_vSetTranslationWords(p_stPrev, (MTH3D_tdstVector *)&MEC_M_Translation(p_stCur));
}

/* Glissement le long du mur p_stWall (sous le plafond de normale p_stCeilNormal) : s'il reste un déplacement, la
 * gestion recommence ; sinon la position précédente est gardée. Puis vitesse recalculée. */
static void MEC_fn_vGiSlide(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stMove,
                            MTH3D_tdstVector *p_stCeilNormal, DNM_stMecObstacle *p_stWall, MTH_tdxReal xDT)
{
    MTH3D_tdstVector stOut;

    MEC_fn_vWallObstacleManagement(&stOut, p_stDyn, p_stMove, p_stCeilNormal, &p_stWall->m_stNorm, xDT, 0);
    if (!(MEC_M_xAbs(stOut.xX) < MEC_C_xNullTranslation && MEC_M_xAbs(stOut.xY) < MEC_C_xNullTranslation
          && MEC_M_xAbs(stOut.xZ) < MEC_C_xNullTranslation)) {
        MEC_fn_vGiObstacleManagement(p_stDyn, hSO, xDT);
        MEC_fn_vComputeSpeed(p_stDyn, xDT);
        return;
    }
    MEC_fn_vCancelMove(p_stDyn);
    MEC_fn_vComputeSpeed(p_stDyn, xDT);
}

/* 0x1515d0 : gestion des obstacles d'un acteur accroché à un plafond « Gi ». Le déplacement de l'image est
 * projeté sur le plan du plafond (normale du plafond du compte rendu, à défaut Z) ; la collision est faite entre
 * la position projetée décollée du plafond et la position projetée plaquée contre lui. Parmi les obstacles
 * gardés : le premier plafond « Gi » à une face (p_stCeil), puis un mur sous lui (p_stWall). Plafond seul : la
 * position suit sa translation de collision ; mur : glissement le long du mur (avec ajustement si le choc est
 * antérieur à l'image) ; rien : la matrice précédente est gardée. Au-delà de 5 appels (compteur
 * MEC_g_lWallSlideMode, jamais décrémenté ici), la position précédente est gardée. */
void MEC_fn_vGiObstacleManagement(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MTH_tdxReal xDT)
{
    MAT_tdstTransformation *p_stCur = &p_stDyn->m_stCurrentMatrix;
    MAT_tdstTransformation *p_stPrev = &p_stDyn->m_stPreviousMatrix;
    MAT_tdstTransformation stFrom, stTo;
    MTH3D_tdstVector stUp = { MEC_C_xZero, MEC_C_xZero, MEC_C_xOne };
    MTH3D_tdstVector stMove, stOffset, stTarget, stProj, stD;
    MTH3D_tdstVector *p_stNormal, *p_stContact;
    MTH_tdxReal xSlopeLimit = p_stDyn->m_xSlopeLimit, xStep, xDot, xPrevX, xPrevY, xPrevZ;
    DNM_stMecObstacle *p_stCeil = NULL, *p_stWall = NULL, *p_stObs;
    DNM_tdstObstacle *p_stReportCeil;
    ubiS32 lNbObs, i, j, lNbSame = 0;
    ubiU8 bOtherCeil = 0;

    R3_MemMove(&stTo, p_stCur, sizeof(MAT_tdstTransformation));
    R3_MemMove(&stFrom, p_stCur, sizeof(MAT_tdstTransformation));
    stMove.xY = MEC_M_Translation(p_stCur).xY - MEC_M_Translation(p_stPrev).xY;
    stMove.xZ = MEC_M_Translation(p_stCur).xZ - MEC_M_Translation(p_stPrev).xZ;
    stMove.xX = MEC_M_Translation(p_stCur).xX - MEC_M_Translation(p_stPrev).xX;
    if (++MEC_g_lWallSlideMode > MEC_C_lGiMaxRecursion) {
        MEC_fn_vCancelMove(p_stDyn);
        MEC_fn_vResetPreviousSpeed(p_stDyn);
        return;
    }

    /* écart au plafond : pente limite × longueur du déplacement, au moins 0,35 */
    xStep = xSlopeLimit * (MTH_tdxReal)sqrt((double)(stMove.xZ * stMove.xZ
                                                     + (stMove.xX * stMove.xX + stMove.xY * stMove.xY)));
    if (xStep < MEC_C_xGiMinStep)
        xStep = MEC_C_xGiMinStep;
    /* normale et contact du plafond du compte rendu (l'original teste &m_stCeil, non nul sauf compte rendu à
     * l'adresse -0xd0) */
    p_stReportCeil = (DNM_tdstObstacle *)((uintptr_t)p_stDyn->m_pstReport + offsetof(DNM_tdstReport, m_stCeil));
    p_stContact = NULL;
    if (p_stReportCeil != NULL) {
        p_stNormal = &p_stReportCeil->m_stNorm;
        p_stContact = &p_stReportCeil->m_stContact;
    } else {
        p_stNormal = &stUp;
    }

    stOffset.xY = xStep * p_stNormal->xY;
    stOffset.xX = xStep * p_stNormal->xX;
    xDot = stMove.xZ * p_stNormal->xZ + (stMove.xX * p_stNormal->xX + stMove.xY * p_stNormal->xY);
    stOffset.xZ = xStep * p_stNormal->xZ;
    stProj.xX = stMove.xX - p_stNormal->xX * xDot;
    stProj.xY = stMove.xY - p_stNormal->xY * xDot;
    stProj.xZ = stMove.xZ - p_stNormal->xZ * xDot;
    xPrevY = MEC_M_Translation(p_stPrev).xY;
    xPrevZ = MEC_M_Translation(p_stPrev).xZ;
    xPrevX = MEC_M_Translation(p_stPrev).xX;
    stTarget.xX = (xPrevX + stProj.xX) + stOffset.xX;
    stTarget.xY = (xPrevY + stProj.xY) + stOffset.xY;
    stTarget.xZ = (xPrevZ + stProj.xZ) + stOffset.xZ;
    MEC_fn_vSetTranslationWords(&stFrom, &stTarget);
    /* position projetée plaquée contre le plafond (translation précédente relue) */
    stTarget.xY = (MEC_M_Translation(p_stPrev).xY + stProj.xY) - stOffset.xY;
    stTarget.xX = (MEC_M_Translation(p_stPrev).xX + stProj.xX) - stOffset.xX;
    stTarget.xZ = (MEC_M_Translation(p_stPrev).xZ + stProj.xZ) - stOffset.xZ;
    MEC_fn_vSetTranslationWords(&stTo, &stTarget);

    if (!MEC_fn_bCollision(&lNbObs, CAM_g_d_stCollisionObstacles, p_stDyn, hSO, &stFrom, &stTo, 1)) {
        MEC_fn_vGiNoCollision(p_stDyn);
        return;
    }
    MEC_fn_vDeleteGiBackFace(lNbObs, CAM_g_d_stCollisionObstacles, p_stDyn, &stMove);

    /* premier plafond « Gi » à une face ; bOtherCeil : un plafond de ce genre n'est pas de type 7 ou 8 */
    for (i = 0; i < lNbObs && (p_stCeil == NULL || !bOtherCeil); i++) {
        p_stObs = &CAM_g_d_stCollisionObstacles[i];
        if (p_stObs->m_xType == DNM_C_xObsDeleted)
            continue;
        if (!MEC_M_bCollideMaterialHas(p_stObs->m_hCollidedMaterial->hCollideMaterial, GMT_C_xIdGi))
            continue;
        if (MEC_M_bCollideMaterialHas(p_stObs->m_hCollidedMaterial->hCollideMaterial, GMT_C_xIdGiTwoSided))
            continue;
        if (!MEC_fn_bCeilObstacle(p_stDyn, p_stObs))
            continue;
        if (p_stCeil == NULL)
            p_stCeil = p_stObs;
        if (!MEC_M_bIsType7Or8(p_stObs->m_xType))
            bOtherCeil = 1;
    }
    if (p_stCeil != NULL) {
        p_stNormal = &p_stCeil->m_stNorm;
        p_stContact = &p_stCeil->m_stContact;
    }

    /* premier mur (pas un plafond « Gi » à une face) qui fait face au plafond et passe sous son contact */
    for (j = 0, p_stObs = CAM_g_d_stCollisionObstacles; j < lNbObs && p_stWall == NULL; j++, p_stObs++) {
        if (p_stObs->m_xType == DNM_C_xObsDeleted)
            continue;
        if (MEC_M_bCollideMaterialHas(p_stObs->m_hCollidedMaterial->hCollideMaterial, GMT_C_xIdGi)
            && !MEC_M_bCollideMaterialHas(p_stObs->m_hCollidedMaterial->hCollideMaterial, GMT_C_xIdGiTwoSided))
            continue;
        if (!(R3_FMA(p_stObs->m_stNorm.xZ, p_stNormal->xZ,
                     R3_FMA(p_stObs->m_stNorm.xX, p_stNormal->xX, p_stObs->m_stNorm.xY * p_stNormal->xY))
              < MEC_C_xGiWallCos))
            continue;
        stD.xY = p_stObs->m_stContact.xY - p_stContact->xY;
        stD.xX = p_stObs->m_stContact.xX - p_stContact->xX;
        stD.xZ = p_stObs->m_stContact.xZ - p_stContact->xZ;
        if (R3_FMA(stD.xZ, p_stNormal->xZ, R3_FMA(stD.xX, p_stNormal->xX, stD.xY * p_stNormal->xY))
            > MEC_C_xGiWallMinDepth)
            p_stWall = p_stObs;
    }
    if (p_stWall != NULL && j > i)
        i = j;
    MEC_fn_vReportCollision(p_stDyn, hSO, lNbObs, CAM_g_d_stCollisionObstacles, i - 1);

    /* plafond de type 7 ou 8 seul (aucun plafond d'un autre type, pas de mur) touché en un seul point : l'acteur
     * reste en place. Vague 10 : test de type inversé corrigé (bt eq : la suite n'est faite que si le type EST 7
     * ou 8) ; ce n'était pas un bloc inatteignable */
    if (p_stCeil != NULL && MEC_M_bIsType7Or8(p_stCeil->m_xType) && p_stWall == NULL && !bOtherCeil) {
        ubiS32 lCount = lNbObs;

        for (p_stObs = CAM_g_d_stCollisionObstacles; lCount > 0; lCount--, p_stObs++) {
            if (p_stObs->m_xType == DNM_C_xObsDeleted)
                continue;
            stD.xX = p_stContact->xX - p_stObs->m_stContact.xX;
            stD.xY = p_stContact->xY - p_stObs->m_stContact.xY;
            stD.xZ = p_stContact->xZ - p_stObs->m_stContact.xZ;
            if (MEC_M_xAbs(stD.xX) < MEC_C_xNullTranslation && MEC_M_xAbs(stD.xY) < MEC_C_xNullTranslation
                && MEC_M_xAbs(stD.xZ) < MEC_C_xNullTranslation)
                lNbSame++;
        }
        if (lNbSame == 1 && (p_stCeil->m_ulFlags & DNM_C_ulObsFlagKeepWall) != DNM_C_ulObsFlagKeepWall) {
            if (!(p_stDyn->ulEndFlags & MEC_C_ulEndFlagCollisionPending))
                p_stDyn->ulEndFlags |= MEC_C_ulEndFlagCollideObstacle;
            MEC_fn_vCancelMove(p_stDyn);
            MEC_fn_vResetPreviousSpeed(p_stDyn);
            if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagReportCharacter)
                p_stDyn->m_pstReport->m_ulCurrSurfaceState = p_stDyn->m_pstReport->m_ulPrevSurfaceState;
            return;
        }
    }

    if (p_stCeil != NULL) {
        if (p_stWall == NULL) {
            /* plafond seul : la position plaquée suit sa translation de collision */
            stTarget.xY = MEC_M_Translation(&stTo).xY + p_stCeil->m_stTranslation.xY;
            stTarget.xZ = MEC_M_Translation(&stTo).xZ + p_stCeil->m_stTranslation.xZ;
            stTarget.xX = MEC_M_Translation(&stTo).xX + p_stCeil->m_stTranslation.xX;
            MEC_fn_vSetTranslationWords(p_stCur, &stTarget);
            MEC_fn_vComputeSpeed(p_stDyn, xDT);
            return;
        }
        if (p_stWall->m_xRate < MEC_C_xZero && MEC_g_lWallSlideMode > MEC_C_lGiAdjustMinRecursion)
            MEC_fn_vGiAdjust(p_stDyn, (MTH3D_tdstVector *)&MEC_M_Translation(&stTo), &stMove, lNbObs, i);
        else
            MEC_fn_vCancelMove(p_stDyn);
        MEC_fn_vGiSlide(p_stDyn, hSO, &stMove, &p_stCeil->m_stNorm, p_stWall, xDT);
        return;
    }
    if (p_stWall == NULL) {
        MEC_fn_vGiNoCollision(p_stDyn);
        return;
    }
    if (p_stWall->m_xRate < MEC_C_xZero)
        MEC_fn_vGiAdjust(p_stDyn, (MTH3D_tdstVector *)&MEC_M_Translation(&stTo), &stMove, lNbObs, i);
    else
        MEC_fn_vCancelMove(p_stDyn);
    MEC_fn_vGiSlide(p_stDyn, hSO, &stMove, p_stNormal, p_stWall, xDT);
}

/* ======================================================================================================
 * Escalade
 * ====================================================================================================== */

#define MEC_C_xClimbAngle 1.0471975803375244f          /* 60° : écart au mur = tan 60° × déplacement */
#define MEC_C_xClimbStickStep 0.75f                    /* écart au mur d'un acteur déjà collé (supposé) */
#define MEC_C_xClimbWallCos 0.7070000171661377f
#define MEC_C_xClimbWallMinDepth 0.10000000149011612f
#define MEC_C_lClimbMaxRecursion 3
#define MEC_C_ulSurfaceStateGround 0x00000001u          /* m_ulPrevSurfaceState bit 0 : au sol (supposé) */

extern MTH3D_tdstVector MEC_g_stClimbSlideDirection;

/* Vecteur presque nul (moins de 0,001 sur chaque axe) */
static inline ACP_tdxBool MEC_M_bNearlyNull(MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ)
{
    return MEC_M_xAbs(xX) < MEC_C_xNullTranslation && MEC_M_xAbs(xY) < MEC_C_xNullTranslation
           && MEC_M_xAbs(xZ) < MEC_C_xNullTranslation;
}

/* Matériau « escalade » à une face */
static inline ACP_tdxBool MEC_M_bClimbOneSided(DNM_stMecObstacle *p_stObs)
{
    return MEC_M_bCollideMaterialHas(p_stObs->m_hCollidedMaterial->hCollideMaterial, GMT_C_xIdClimb)
           && !MEC_M_bCollideMaterialHas(p_stObs->m_hCollidedMaterial->hCollideMaterial, GMT_C_xIdGiTwoSided);
}

/* Produit scalaire y, puis x, puis z (deux fmadds) */
static inline MTH_tdxReal MEC_M_xDotFma(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB)
{
    return R3_FMA(p_stA->xZ, p_stB->xZ, R3_FMA(p_stA->xX, p_stB->xX, p_stA->xY * p_stB->xY));
}

/* Pas de collision (escalade) : la matrice courante reprend la précédente, vitesse nulle, collision signalée */
static void MEC_fn_vClimbNoCollision(DNM_stDynamics *p_stDyn)
{
    R3_MemMove(&p_stDyn->m_stCurrentMatrix, &p_stDyn->m_stPreviousMatrix, sizeof(MAT_tdstTransformation));
    MEC_fn_vResetPreviousSpeed(p_stDyn);
    p_stDyn->ulEndFlags |= MEC_C_ulEndFlagCollideObstacle;
    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagReportCharacter)
        p_stDyn->m_pstReport->m_ulCurrSurfaceState = p_stDyn->m_pstReport->m_ulPrevSurfaceState;
}

/* Position courante = p_stTarget + translation de collision de p_stObs */
static void MEC_fn_vFollowObstacle(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stTarget, DNM_stMecObstacle *p_stObs)
{
    MTH3D_tdstVector stPos;

    stPos.xY = p_stTarget->xY + p_stObs->m_stTranslation.xY;
    stPos.xZ = p_stTarget->xZ + p_stObs->m_stTranslation.xZ;
    stPos.xX = p_stTarget->xX + p_stObs->m_stTranslation.xX;
    MEC_fn_vSetTranslationWords(&p_stDyn->m_stCurrentMatrix, &stPos);
}

/* 0x150330 : gestion des obstacles d'un acteur qui grimpe (matériau « escalade »). Le déplacement de l'image est
 * projeté sur le plan du mur (normale de mur de la dynamique) ; la collision est faite entre la position projetée
 * écartée du mur et la position projetée plaquée contre lui. Parmi les obstacles : le premier mur d'escalade à
 * une face (p_stWall), le premier sol (signalé), puis l'obstacle (p_stBlock) le plus opposé à la direction du
 * déplacement qui fait face au mur et le dépasse. Mur seul : l'acteur le suit (sa normale devient la normale de
 * mur) ; mur et obstacle : glissement ; obstacle seul : ajustement et glissement le long de lui. Au-delà de 3
 * appels (compteur MEC_g_lWallSlideMode), la position précédente est gardée. */
void MEC_fn_vClimbObstacleManagement(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MTH_tdxReal xDT)
{
    MAT_tdstTransformation *p_stCur = &p_stDyn->m_stCurrentMatrix;
    MAT_tdstTransformation *p_stPrev = &p_stDyn->m_stPreviousMatrix;
    MAT_tdstTransformation stFrom, stTo;
    MTH3D_tdstVector *p_stNormal = &p_stDyn->m_stWallNormal;
    MTH3D_tdstVector stMove, stProj, stDir, stOffset, stTarget, stJ, stAdjust, stPos, stD, stOut;
    MTH_tdxReal xTan60, xStep, xDot, xInv, xBest = MEC_C_xZero, xDX, xDY, xDZ;
    DNM_stMecObstacle *p_stWall = NULL, *p_stBlock = NULL, *p_stGround = NULL, *p_stObs;
    ubiS32 lNbObs, i, j, k = 0, m;
    ubiU8 bStop;
    volatile MTH_tdxReal xUnusedLength;

    xTan60 = (MTH_tdxReal)tan((double)MEC_C_xClimbAngle);
    if ((p_stDyn->ulEndFlags & MEC_C_ulEndFlagCollisionPending)
        && !(MEC_M_bIsZeroBits(p_stNormal->xX) && MEC_M_bIsZeroBits(p_stNormal->xY)
             && MEC_M_bIsZeroBits(p_stNormal->xZ)))
        MEC_fn_vOrient(p_stDyn, p_stNormal);
    R3_MemMove(&stTo, p_stCur, sizeof(MAT_tdstTransformation));
    R3_MemMove(&stFrom, p_stCur, sizeof(MAT_tdstTransformation));
    stMove.xX = MEC_M_Translation(p_stCur).xX - MEC_M_Translation(p_stPrev).xX;
    stMove.xY = MEC_M_Translation(p_stCur).xY - MEC_M_Translation(p_stPrev).xY;
    stMove.xZ = MEC_M_Translation(p_stCur).xZ - MEC_M_Translation(p_stPrev).xZ;
    /* longueur calculée mais inutilisée */
    if (!MEC_M_bNearlyNull(stMove.xX, stMove.xY, stMove.xZ))
        xUnusedLength = (MTH_tdxReal)sqrt((double)(stMove.xZ * stMove.xZ
                                                   + (stMove.xX * stMove.xX + stMove.xY * stMove.xY)));
    if (++MEC_g_lWallSlideMode > MEC_C_lClimbMaxRecursion) {
        MEC_fn_vCancelMove(p_stDyn);
        MEC_fn_vResetPreviousSpeed(p_stDyn);
        return;
    }
    MAT_fn_vGetRotationVectorBaseJ(p_stCur, &stJ);

    /* déplacement projeté sur le plan du mur */
    xDot = stMove.xZ * p_stNormal->xZ + (stMove.xX * p_stNormal->xX + stMove.xY * p_stNormal->xY);
    stProj.xX = stMove.xX - p_stNormal->xX * xDot;
    stProj.xY = stMove.xY - p_stNormal->xY * xDot;
    stProj.xZ = stMove.xZ - p_stNormal->xZ * xDot;
    if (MEC_g_lWallSlideMode == 1) {
        R3_CopyWord(&MEC_g_stClimbSlideDirection.xX, &stProj.xX);
        R3_CopyWord(&MEC_g_stClimbSlideDirection.xY, &stProj.xY);
        R3_CopyWord(&MEC_g_stClimbSlideDirection.xZ, &stProj.xZ);
    }
    if (MEC_M_bNearlyNull(stProj.xX, stProj.xY, stProj.xZ)) {
        stDir.xX = stDir.xY = stDir.xZ = MEC_C_xZero;
    } else {
        xInv = MEC_C_xOne / (MTH_tdxReal)sqrt((double)(stProj.xZ * stProj.xZ
                                                       + (stProj.xX * stProj.xX + stProj.xY * stProj.xY)));
        stDir.xX = xInv * stProj.xX;
        stDir.xY = xInv * stProj.xY;
        stDir.xZ = xInv * stProj.xZ;
    }
    /* écart au mur : fixe si l'acteur y est déjà collé, sinon tan 60° × déplacement ; au moins 0,35 */
    if (p_stDyn->ulEndFlags & MEC_C_ulEndFlagCollisionPending)
        xStep = MEC_C_xClimbStickStep;
    else
        xStep = xTan60 * (MTH_tdxReal)sqrt((double)(stProj.xZ * stProj.xZ
                                                    + (stProj.xX * stProj.xX + stProj.xY * stProj.xY)));
    if (xStep < MEC_C_xGiMinStep)
        xStep = MEC_C_xGiMinStep;
    stOffset.xY = xStep * p_stNormal->xY;
    stOffset.xZ = xStep * p_stNormal->xZ;
    stOffset.xX = xStep * p_stNormal->xX;
    stTarget.xY = (MEC_M_Translation(p_stPrev).xY + stProj.xY) + stOffset.xY;
    stTarget.xZ = (MEC_M_Translation(p_stPrev).xZ + stProj.xZ) + stOffset.xZ;
    stTarget.xX = (MEC_M_Translation(p_stPrev).xX + stProj.xX) + stOffset.xX;
    MEC_fn_vSetTranslationWords(&stFrom, &stTarget);
    stTarget.xY = (MEC_M_Translation(p_stPrev).xY + stProj.xY) - stOffset.xY;
    stTarget.xZ = (MEC_M_Translation(p_stPrev).xZ + stProj.xZ) - stOffset.xZ;
    stTarget.xX = (MEC_M_Translation(p_stPrev).xX + stProj.xX) - stOffset.xX;
    MEC_fn_vSetTranslationWords(&stTo, &stTarget);

    if (!MEC_fn_bCollision(&lNbObs, CAM_g_d_stCollisionObstacles, p_stDyn, hSO, &stFrom, &stTo, 1)) {
        MEC_fn_vClimbNoCollision(p_stDyn);
        return;
    }
    MEC_fn_vDeleteClimbBackFace(lNbObs, CAM_g_d_stCollisionObstacles, p_stDyn, &stDir);

    /* premier mur d'escalade à une face */
    for (i = 0; i < lNbObs && p_stWall == NULL; i++) {
        p_stObs = &CAM_g_d_stCollisionObstacles[i];
        if (p_stObs->m_xType == DNM_C_xObsDeleted)
            continue;
        if (!MEC_M_bClimbOneSided(p_stObs))
            continue;
        if (MEC_fn_bWallNormal(p_stDyn, &p_stObs->m_stNorm))
            p_stWall = p_stObs;
    }
    /* premier sol, signalé */
    for (j = 0; j < lNbObs && p_stGround == NULL; j++) {
        p_stObs = &CAM_g_d_stCollisionObstacles[j];
        if (p_stObs->m_xType == DNM_C_xObsDeleted)
            continue;
        if (MEC_fn_bGroundNormal(p_stDyn, &p_stObs->m_stNorm)) {
            p_stGround = p_stObs;
            MEC_fn_vReportCollision(p_stDyn, hSO, 1, p_stObs, 0);
        }
    }
    /* obstacle face au mur, qui le dépasse, le plus opposé à la direction du déplacement ; un mur d'escalade à
     * une face arrête la recherche sans obstacle */
    if (p_stWall != NULL) {
        bStop = 0;
        for (k = 0, p_stObs = CAM_g_d_stCollisionObstacles; k < lNbObs && !bStop; k++, p_stObs++) {
            if (p_stObs->m_xType == DNM_C_xObsDeleted)
                continue;
            if (!(MEC_M_xDotFma(&p_stObs->m_stNorm, &p_stWall->m_stNorm) < MEC_C_xClimbWallCos))
                continue;
            stD.xY = p_stObs->m_stContact.xY - p_stWall->m_stContact.xY;
            stD.xX = p_stObs->m_stContact.xX - p_stWall->m_stContact.xX;
            stD.xZ = p_stObs->m_stContact.xZ - p_stWall->m_stContact.xZ;
            if (!(MEC_M_xDotFma(&stD, &p_stWall->m_stNorm) > MEC_C_xClimbWallMinDepth))
                continue;
            xDot = MEC_M_xDotFma(&stDir, &p_stObs->m_stNorm);
            if (MEC_M_bClimbOneSided(p_stObs)) {
                p_stBlock = NULL;
                bStop = 1;
            } else if (xDot < xBest) {
                xBest = xDot;
                p_stBlock = p_stObs;
            }
        }
    }
    /* sic : test sans effet (l'obstacle retenu n'est jamais un mur d'escalade à une face) ; voulu sans doute :
     * écarter un obstacle non perpendiculaire au mur */
    if (p_stBlock != NULL && MEC_M_bClimbOneSided(p_stBlock) && MEC_fn_bWallNormal(p_stDyn, &p_stBlock->m_stNorm)
        && !(MEC_C_xZero == MEC_M_xDotFma(&p_stBlock->m_stNorm, &p_stWall->m_stNorm)))
        p_stBlock = NULL;

    /* déplacement vers le bas d'un acteur qui n'était pas au sol et n'est pas collé au mur : un sol (pas « Gi »
     * à deux faces) l'arrête */
    if ((p_stDyn->ulEndFlags & DNM_C_ulEndFlagReportCharacter)
        && (p_stDyn->m_pstReport->m_ulPrevSurfaceState & MEC_C_ulSurfaceStateGround) != MEC_C_ulSurfaceStateGround
        && !(p_stDyn->ulEndFlags & MEC_C_ulEndFlagCollisionPending) && stProj.xZ < MEC_C_xZero) {
        for (m = 0; m < lNbObs; m++) {
            p_stObs = &CAM_g_d_stCollisionObstacles[m];
            if (p_stObs->m_xType == DNM_C_xObsDeleted)
                continue;
            if (MEC_M_bCollideMaterialHas(p_stObs->m_hCollidedMaterial->hCollideMaterial, GMT_C_xIdGiTwoSided))
                continue;
            if (!MEC_fn_bGroundNormal(p_stDyn, &p_stObs->m_stNorm))
                continue;
            MEC_fn_vCancelMove(p_stDyn);
            MEC_fn_vResetPreviousSpeed(p_stDyn);
            p_stDyn->ulEndFlags |= MEC_C_ulEndFlagCollideObstacle;
            MEC_fn_vReportCollision(p_stDyn, hSO, lNbObs, CAM_g_d_stCollisionObstacles, k - 1);
            return;
        }
    }

    if (p_stBlock != NULL && k > j)
        j = k;
    MEC_fn_vReportCollision(p_stDyn, hSO, lNbObs, CAM_g_d_stCollisionObstacles, j - 1);

    if (p_stWall != NULL) {
        R3_CopyWord(&p_stNormal->xX, &p_stWall->m_stNorm.xX);
        R3_CopyWord(&p_stNormal->xY, &p_stWall->m_stNorm.xY);
        R3_CopyWord(&p_stNormal->xZ, &p_stWall->m_stNorm.xZ);
        if (p_stBlock == NULL) {
            /* le mur seul : suivre sa translation de collision (mur de type 7 ou 8 : celle du premier mur d'un autre
             * type). Vague 10 : conditions de type 7/8 inversées corrigées ici, dans la recherche et pour
             * l'orientation finale (bf eq : saut quand le type EST 7 ou 8 ; greffe sur Wood_11) */
            if (!MEC_M_bIsType7Or8(p_stWall->m_xType)) {
                MEC_fn_vFollowObstacle(p_stDyn, (MTH3D_tdstVector *)&MEC_M_Translation(&stTo), p_stWall);
            } else {
                for (m = 0; m < lNbObs && p_stBlock == NULL; m++) {
                    p_stObs = &CAM_g_d_stCollisionObstacles[m];
                    if (p_stObs->m_xType == DNM_C_xObsDeleted)
                        continue;
                    if (!MEC_fn_bWallNormal(p_stDyn, &p_stObs->m_stNorm))
                        continue;
                    if (!MEC_M_bIsType7Or8(p_stObs->m_xType))
                        p_stBlock = p_stObs;
                }
                MEC_fn_vFollowObstacle(p_stDyn, (MTH3D_tdstVector *)&MEC_M_Translation(&stTo),
                                       p_stBlock != NULL ? p_stBlock : p_stWall);
            }
        } else {
            /* mur et obstacle : ajustement (sans sa composante selon le mur, plus la translation du mur) si le choc
             * est antérieur à l'image, puis glissement le long de l'obstacle */
            if (p_stBlock->m_xRate < MEC_C_xZero
                && (MEC_g_lWallSlideMode > 2 || (p_stDyn->ulEndFlags & MEC_C_ulEndFlagCollisionPending))) {
                MEC_fn_vComputeAdjustVector(&stAdjust, p_stDyn, lNbObs, CAM_g_d_stCollisionObstacles, j - 1);
                xDot = R3_FMA(stAdjust.xZ, p_stWall->m_stNorm.xZ,
                              R3_FMA(stAdjust.xX, p_stWall->m_stNorm.xX, stAdjust.xY * p_stWall->m_stNorm.xY));
                stAdjust.xX = stAdjust.xX - xDot * p_stWall->m_stNorm.xX;
                stAdjust.xY = stAdjust.xY - xDot * p_stWall->m_stNorm.xY;
                stAdjust.xZ = stAdjust.xZ - xDot * p_stWall->m_stNorm.xZ;
                stAdjust.xY = stAdjust.xY + p_stWall->m_stTranslation.xY;
                stAdjust.xZ = stAdjust.xZ + p_stWall->m_stTranslation.xZ;
                stAdjust.xX = stAdjust.xX + p_stWall->m_stTranslation.xX;
                stPos.xY = MEC_M_Translation(&stTo).xY + stAdjust.xY;
                stPos.xZ = MEC_M_Translation(&stTo).xZ + stAdjust.xZ;
                stPos.xX = MEC_M_Translation(&stTo).xX + stAdjust.xX;
                xDY = stPos.xY - MEC_M_Translation(p_stPrev).xY;
                xDZ = stPos.xZ - MEC_M_Translation(p_stPrev).xZ;
                xDX = stPos.xX - MEC_M_Translation(p_stPrev).xX;
                stMove.xY = stMove.xY - xDY;
                stMove.xZ = stMove.xZ - xDZ;
                stMove.xX = stMove.xX - xDX;
            } else {
                R3_CopyWord(&stPos.xX, &MEC_M_Translation(p_stPrev).xX);
                R3_CopyWord(&stPos.xY, &MEC_M_Translation(p_stPrev).xY);
                R3_CopyWord(&stPos.xZ, &MEC_M_Translation(p_stPrev).xZ);
            }
            MEC_fn_vSetTranslationWords(p_stCur, &stPos);
            MEC_fn_vWallObstacleManagement(&stOut, p_stDyn, &stMove, &p_stWall->m_stNorm, &p_stBlock->m_stNorm, xDT, 1);
            xDot = R3_FMA(MEC_g_stClimbSlideDirection.xZ, stOut.xZ,
                          R3_FMA(MEC_g_stClimbSlideDirection.xX, stOut.xX, MEC_g_stClimbSlideDirection.xY * stOut.xY));
            if (!MEC_M_bNearlyNull(stOut.xX, stOut.xY, stOut.xZ) && !(xDot < MEC_C_xZero)) {
                MEC_fn_vClimbObstacleManagement(p_stDyn, hSO, xDT);
                MEC_fn_vComputeSpeed(p_stDyn, xDT);
                return;
            }
            MEC_fn_vSetTranslationWords(p_stCur, &stPos);
        }
    } else {
        if (p_stBlock == NULL) {
            MEC_fn_vClimbNoCollision(p_stDyn);
            return;
        }
        /* sic : p_stBlock n'est cherché que si un mur a été trouvé : branche inatteignable */
        MEC_fn_vComputeAdjustVector(&stAdjust, p_stDyn, lNbObs, CAM_g_d_stCollisionObstacles, j);
        stPos.xY = MEC_M_Translation(&stTo).xY + stAdjust.xY;
        stPos.xZ = MEC_M_Translation(&stTo).xZ + stAdjust.xZ;
        stPos.xX = MEC_M_Translation(&stTo).xX + stAdjust.xX;
        xDY = stPos.xY - MEC_M_Translation(p_stPrev).xY;
        xDZ = stPos.xZ - MEC_M_Translation(p_stPrev).xZ;
        xDX = stPos.xX - MEC_M_Translation(p_stPrev).xX;
        stMove.xY = stMove.xY - xDY;
        stMove.xX = stMove.xX - xDX;
        stMove.xZ = stMove.xZ - xDZ;
        MEC_fn_vSetTranslationWords(p_stCur, &stPos);
        MEC_fn_vWallObstacleManagement(&stOut, p_stDyn, &stMove, &stJ, &p_stBlock->m_stNorm, xDT, 1);
        xDot = R3_FMA(MEC_g_stClimbSlideDirection.xZ, stOut.xZ,
                      R3_FMA(MEC_g_stClimbSlideDirection.xX, stOut.xX, MEC_g_stClimbSlideDirection.xY * stOut.xY));
        if (xDot < MEC_C_xZero) {
            MEC_fn_vCancelMove(p_stDyn);
            MEC_fn_vResetPreviousSpeed(p_stDyn);
            return;
        }
        if (!MEC_M_bNearlyNull(stOut.xX, stOut.xY, stOut.xZ)) {
            MEC_fn_vClimbObstacleManagement(p_stDyn, hSO, xDT);
            MEC_fn_vComputeSpeed(p_stDyn, xDT);
            return;
        }
        MEC_fn_vSetTranslationWords(p_stCur, &stPos);
    }

    /* mur qui n'est pas de type 7 ou 8 : l'acteur s'oriente face à lui si sa normale n'est pas déjà son axe J */
    if (p_stWall != NULL && !MEC_M_bIsType7Or8(p_stWall->m_xType)) {
        stD.xX = p_stWall->m_stNorm.xX - stJ.xX;
        stD.xY = p_stWall->m_stNorm.xY - stJ.xY;
        stD.xZ = p_stWall->m_stNorm.xZ - stJ.xZ;
        if (!MEC_M_bNearlyNull(stD.xX, stD.xY, stD.xZ))
            MEC_fn_vOrient(p_stDyn, &p_stWall->m_stNorm);
    }
    MEC_fn_vComputeSpeed(p_stDyn, xDT);
    (void)xUnusedLength;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
MTH3D_tdstVector MEC_g_stClimbSlideDirection;   /* données+0x1ef1ac */
#endif /* R3_NATIVE */
