/*
 * mec.c — module MEC : mécanique des acteurs (fonctions feuilles) : vitesses, translations, limites de
 * position, lien à une plate-forme, et tri des obstacles trouvés par la collision (un obstacle écarté prend
 * le type DNM_C_xObsDeleted).
 *
 * Classement d'une normale selon sa composante Z et le cosinus de la pente limite (m_xCosSlope, relu à chaque
 * test comme dans l'original) : sol si Nz >= cos, plafond si Nz <= -cos, mur entre les deux. L'opposé de cos
 * est obtenu en inversant le bit de signe (l'original passe par la mémoire).
 */
#include "mec.h"
#include "../platform/r3_port.h"
#include "../gam/gam_engine_struct.h"
#include "../gam/gam_object.h"
#include "../dnm/dnm.h"

#define MEC_C_xZero 0.0f
#define MEC_C_xOne 1.0f
#define MEC_C_xMinusOne -1.0f
#define MEC_C_xNullTranslation 0.0010000000474974513f   /* translation considérée nulle en dessous */
#define MEC_C_xHangingTolerance 0.004999999888241291f   /* 0.005 */
#define MEC_C_xMaxStepHeight 0.30000001192092896f       /* 0.3 : hauteur maximale d'une marche */
#define MEC_C_xCeilFacingGround 0.699999988079071f      /* 0.7 */
#define MEC_C_xHuge 0x1.fffff0p+127f                    /* 3.402822e38 (0x7f7ffff8), « +infini » de départ */

/* -x par le bit de signe */
static inline MTH_tdxReal MEC_M_xNeg(MTH_tdxReal x)
{
    return R3_BitsFloat(R3_FloatBits(x) ^ 0x80000000u);
}

/* |x| par le bit de signe */
static inline MTH_tdxReal MEC_M_xAbs(MTH_tdxReal x)
{
    return R3_BitsFloat(R3_FloatBits(x) & 0x7FFFFFFFu);
}

/* x vaut-il ±0 ? (test sur les bits) */
static inline ACP_tdxBool MEC_M_bIsZero(MTH_tdxReal x)
{
    return (R3_FloatBits(x) & 0x7FFFFFFFu) == 0;
}

/* La normale (de composante Z xNz) est-elle celle d'un mur ? */
static inline ACP_tdxBool MEC_M_bIsWall(DNM_stDynamics *p_stDyn, MTH_tdxReal xNz)
{
    MTH_tdxReal xCos = p_stDyn->m_xCosSlope;

    return xNz > MEC_M_xNeg(xCos) && xNz < xCos;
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

/* Conversion en entier par troncature, avec la saturation du PowerPC (fctiwz) */
#define MEC_M_lTruncate(x) R3_FloatToS32(x)

/* Une transformation identité devient une translation (avant d'en écrire la translation) */
static inline void MEC_M_IdentityBecomesTranslation(MAT_tdstTransformation *p_stT)
{
    if (p_stT->eType == MAT_C_ucIdentityMatrix)
        p_stT->eType = MAT_C_ucTranslation;
}

#define MEC_M_Translation(p_stT) ((p_stT)->stTransformMatrix.stCol_3)

/* 0x15b6d0 : l'obstacle est-il un plafond ? */
ACP_tdxBool MEC_fn_bCeilObstacle(DNM_stDynamics *p_stDyn, DNM_stMecObstacle *p_stObs)
{
    MTH_tdxReal xCos = p_stDyn->m_xCosSlope;

    return p_stObs->m_stNorm.xZ < MEC_M_xNeg(xCos);
}

/* 0x159f50 : détection d'une marche dans la liste des obstacles. Parcourt les obstacles : un mur qui touche au
 * même point que l'obstacle de référence et fait face à la direction du déplacement arme la détection ; un sol
 * situé moins de 0,3 plus haut que la référence (à un autre point), rencontré après la référence elle-même,
 * la confirme. Seulement pour une référence de type 7 ou 8. */
ACP_tdxBool MEC_fn_bDetectStep(DNM_stDynamics *p_stDyn, ubiS32 lNbObs, DNM_stMecObstacle *a_stObs,
                               DNM_stMecObstacle *p_stRefObs, MTH3D_tdstVector *p_stDirection)
{
    ACP_tdxBool bStep = 0, bFacingWall = 0, bRefSeen = 0;
    DNM_stMecObstacle *p_stObs = a_stObs;
    MTH_tdxReal xNz, xDX, xDY, xDZ;
    ubiS32 i;

    if (!MEC_M_bIsType7Or8(p_stRefObs->m_xType))
        return 0;
    for (i = 0; i < lNbObs; i++, p_stObs++) {
        if (p_stObs->m_xType == DNM_C_xObsDeleted)
            continue;
        if (p_stObs == p_stRefObs) {
            bRefSeen = 1;
            continue;
        }
        xNz = p_stObs->m_stNorm.xZ;
        if (MEC_M_bIsWall(p_stDyn, xNz)) {
            xDX = p_stRefObs->m_stContact.xX - p_stObs->m_stContact.xX;
            xDY = p_stRefObs->m_stContact.xY - p_stObs->m_stContact.xY;
            xDZ = p_stRefObs->m_stContact.xZ - p_stObs->m_stContact.xZ;
            if (MEC_M_bIsZero(xDX) && MEC_M_bIsZero(xDY) && MEC_M_bIsZero(xDZ)
                && R3_FMA(p_stObs->m_stNorm.xZ, p_stDirection->xZ,
                          R3_FMA(p_stObs->m_stNorm.xX, p_stDirection->xX, p_stObs->m_stNorm.xY * p_stDirection->xY))
                       < MEC_C_xZero)
                bFacingWall = 1;
        } else if (!(xNz < p_stDyn->m_xCosSlope)) {
            xDZ = p_stRefObs->m_stContact.xZ - p_stObs->m_stContact.xZ;
            xDX = p_stRefObs->m_stContact.xX - p_stObs->m_stContact.xX;
            xDY = p_stRefObs->m_stContact.xY - p_stObs->m_stContact.xY;
            if (xDZ < MEC_C_xMaxStepHeight && !(MEC_M_bIsZero(xDX) && MEC_M_bIsZero(xDY) && MEC_M_bIsZero(xDZ))
                && bFacingWall && bRefSeen) {
                bStep = 1;
                bFacingWall = 0;
            }
        }
    }
    return bStep;
}

/* 0x15b750 : la normale est-elle celle d'un sol ? (vrai aussi pour une composante NaN) */
ACP_tdxBool MEC_fn_bGroundNormal(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stNormal)
{
    return !(p_stNormal->xZ < p_stDyn->m_xCosSlope);
}

/* 0x1585b0 : l'acteur est-il immobile ? Vitesse précédente nulle, aucun mouvement imposé, et pas posé sur une
 * plate-forme. Les tests sont faits dans l'ordre de l'original (les lectures s'arrêtent au premier échec). */
ACP_tdxBool MEC_fn_bNoMove(DNM_stDynamics *p_stDyn)
{
    ubiU32 ulFlags, ulEndFlags;

    if (!MEC_M_bIsZero(p_stDyn->m_stPreviousSpeed.xX) || !MEC_M_bIsZero(p_stDyn->m_stPreviousSpeed.xY)
        || !MEC_M_bIsZero(p_stDyn->m_stPreviousSpeed.xZ))
        return 0;
    ulFlags = p_stDyn->ulFlags;
    if (ulFlags & (DNM_C_ulFlagsMoving1 | DNM_C_ulFlagImposeRotation))
        return 0;
    ulEndFlags = p_stDyn->ulEndFlags;
    if ((ulEndFlags & DNM_C_ulEndFlagOnGround) && (ulFlags & DNM_C_ulFlagsMovingOnGround))
        return 0;
    if ((ulEndFlags & DNM_C_ulEndFlagOnPlatform) && p_stDyn->m_hPlatform != NULL)
        return 0;
    return 1;
}

/* 0x15b7c0 : la normale est-elle celle d'un mur ? */
ACP_tdxBool MEC_fn_bWallNormal(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stNormal)
{
    MTH_tdxReal xCos = p_stDyn->m_xCosSlope;
    MTH_tdxReal xNz = p_stNormal->xZ;

    return xNz > MEC_M_xNeg(xCos) && xNz < xCos;
}

/* 0x1589c0 : premier acteur en remontant la hiérarchie depuis hSO (lui compris) ; NULL s'il n'y en a pas */
HIE_tdstSuperObject *MEC_fn_hGetFatherActor(HIE_tdstSuperObject *hSO)
{
    while (hSO->ulTypeOfLinkedObject != HIE_C_ulActor) {
        hSO = hSO->hFather;
        if (hSO == NULL)
            return NULL;
    }
    return hSO;
}

/* 0x1565c0 : ajoute la translation additionnelle à la position courante */
void MEC_fn_vAdditionnalTranslation(DNM_stDynamics *p_stDyn)
{
    MTH3D_tdstVector *p_stPos = (MTH3D_tdstVector *)&MEC_M_Translation(&p_stDyn->m_stCurrentMatrix);
    MTH_tdxReal xX = p_stPos->xX + p_stDyn->m_stAddTranslation.xX;
    MTH_tdxReal xY = p_stPos->xY + p_stDyn->m_stAddTranslation.xY;
    MTH_tdxReal xZ = p_stPos->xZ + p_stDyn->m_stAddTranslation.xZ;

    p_stPos->xX = xX;
    p_stPos->xY = xY;
    p_stPos->xZ = xZ;
}

/* 0x159a80 : applique l'échelle de l'acteur au vecteur, composante par composante */
void MEC_fn_vAdjustScaleVector(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stVector)
{
    p_stVector->xX = p_stVector->xX * p_stDyn->m_stScale.xX;
    p_stVector->xY = p_stVector->xY * p_stDyn->m_stScale.xY;
    p_stVector->xZ = p_stVector->xZ * p_stDyn->m_stScale.xZ;
}

/* 0x158760 : translation d'inertie = déplacement dû au courant (atténué par le glissement précédent si la
 * priorité du courant n'est pas 1) + translation additionnelle */
void MEC_fn_vComputeInertiaTranslation(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT)
{
    MTH_tdxReal xStream = xDT * p_stDyn->m_xStreamFactor;
    MTH_tdxReal xX = xStream * p_stDyn->m_stStreamSpeed.xX;
    MTH_tdxReal xY = xStream * p_stDyn->m_stStreamSpeed.xY;
    MTH_tdxReal xZ = xStream * p_stDyn->m_stStreamSpeed.xZ;

    if (p_stDyn->m_xStreamPriority != MEC_C_xOne) {
        xX = xX * p_stDyn->m_xPreviousSlide;
        xY = p_stDyn->m_xPreviousSlide * xY;
        xZ = p_stDyn->m_xPreviousSlide * xZ;
    }
    xX = xX + p_stDyn->m_stAddTranslation.xX;
    xY = xY + p_stDyn->m_stAddTranslation.xY;
    xZ = xZ + p_stDyn->m_stAddTranslation.xZ;
    p_stDyn->m_stInertiaTranslation.xX = xX;
    p_stDyn->m_stInertiaTranslation.xY = xY;
    p_stDyn->m_stInertiaTranslation.xZ = xZ;
}

/* 0x159eb0 : vitesse = (position courante - position précédente) / durée */
void MEC_fn_vComputeSpeed(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT)
{
    MTH3D_tdstVector *p_stCur = (MTH3D_tdstVector *)&MEC_M_Translation(&p_stDyn->m_stCurrentMatrix);
    MTH3D_tdstVector *p_stPrev = (MTH3D_tdstVector *)&MEC_M_Translation(&p_stDyn->m_stPreviousMatrix);
    MTH_tdxReal xX = p_stCur->xX - p_stPrev->xX;
    MTH_tdxReal xY = p_stCur->xY - p_stPrev->xY;
    MTH_tdxReal xZ = p_stCur->xZ - p_stPrev->xZ;

    p_stDyn->m_stPreviousSpeed.xX = xX / xDT;
    p_stDyn->m_stPreviousSpeed.xY = xY / xDT;
    p_stDyn->m_stPreviousSpeed.xZ = xZ / xDT;
}

/* 0x158870 : déplacement dû au courant pendant xDT, atténué par le glissement précédent si bSlide.
 * Le résultat est écrit puis relu (la destination peut recouvrir la mécanique). */
void MEC_fn_vComputeStream(MTH3D_tdstVector *p_stStream, DNM_stDynamics *p_stDyn, MTH_tdxReal xDT, ubiU8 bSlide)
{
    MTH_tdxReal xStream = xDT * p_stDyn->m_xStreamFactor;
    MTH_tdxReal xX, xY, xZ;

    xX = xStream * p_stDyn->m_stStreamSpeed.xX;
    xY = xStream * p_stDyn->m_stStreamSpeed.xY;
    xZ = xStream * p_stDyn->m_stStreamSpeed.xZ;
    p_stStream->xX = xX;
    p_stStream->xY = xY;
    p_stStream->xZ = xZ;
    if (bSlide) {
        xX = p_stStream->xX;
        xY = p_stStream->xY;
        xZ = p_stStream->xZ;
        p_stStream->xX = p_stDyn->m_xPreviousSlide * xX;
        p_stStream->xY = p_stDyn->m_xPreviousSlide * xY;
        p_stStream->xZ = p_stDyn->m_xPreviousSlide * xZ;
    }
}

/* 0x159320 : écarte les faces arrière : obstacles dont le matériau est « Gi » à une face et dont la normale
 * monte, plafonds, et murs orientés dans le sens du déplacement */
void MEC_fn_vDeleteGiBackFace(ubiS32 lNbObs, DNM_stMecObstacle *a_stObs, DNM_stDynamics *p_stDyn,
                              MTH3D_tdstVector *p_stDirection)
{
    DNM_stMecObstacle *p_stObs = a_stObs;
    GMT_tdstCollideMaterial *hCollideMat;
    MTH_tdxReal xNz, xDot;
    ubiS32 i;

    for (i = 0; i < lNbObs; i++, p_stObs++) {
        if (p_stObs->m_xType == DNM_C_xObsDeleted)
            continue;
        hCollideMat = p_stObs->m_hCollidedMaterial->hCollideMaterial;
        if (MEC_M_bCollideMaterialHas(hCollideMat, GMT_C_xIdGi)
            && !MEC_M_bCollideMaterialHas(hCollideMat, GMT_C_xIdGiTwoSided)) {
            /* produit scalaire avec (0, 0, 1) : l'original le calcule en entier (produits par 0 et 1 compris) */
            xDot = R3_FMA(p_stObs->m_stNorm.xZ, MEC_C_xOne,
                          R3_FMA(p_stObs->m_stNorm.xX, MEC_C_xZero, p_stObs->m_stNorm.xY * MEC_C_xZero));
            if (xDot > MEC_C_xZero)
                p_stObs->m_xType = DNM_C_xObsDeleted;
            continue;
        }
        xNz = p_stObs->m_stNorm.xZ;
        if (xNz < MEC_M_xNeg(p_stDyn->m_xCosSlope)) {
            p_stObs->m_xType = DNM_C_xObsDeleted;
            continue;
        }
        if (!MEC_M_bIsWall(p_stDyn, xNz))
            continue;
        xDot = R3_FMA(xNz, p_stDirection->xZ,
                      R3_FMA(p_stObs->m_stNorm.xX, p_stDirection->xX, p_stObs->m_stNorm.xY * p_stDirection->xY));
        if (xDot > MEC_C_xZero)
            p_stObs->m_xType = DNM_C_xObsDeleted;
    }
}

/* 0x158b40 : pour un acteur suspendu, ne garde que les prises possibles. Cherche d'abord le sol le plus bas ;
 * puis écarte les sols, les obstacles de type 7 ou 8, ceux avec m_xRate > 1, et ceux qui ne sont pas
 * au-dessus du plan de ce sol (ou, sans sol, pas plus hauts que la limite de suspension, relative à la
 * plate-forme s'il y en a). */
void MEC_fn_vDeleteHangingObstacle(ubiS32 lNbObs, DNM_stMecObstacle *a_stObs, DNM_stDynamics *p_stDyn)
{
    DNM_stMecObstacle *p_stObs, *p_stLowestGround = NULL;
    MTH_tdxReal xLowestZ = MEC_C_xHuge, xLimitZ, xDot;
    ubiS32 i;

    for (i = 0, p_stObs = a_stObs; i < lNbObs; i++, p_stObs++) {
        if (p_stObs->m_xType == DNM_C_xObsDeleted || p_stObs->m_stNorm.xZ < p_stDyn->m_xCosSlope)
            continue;
        if (p_stObs->m_stContact.xZ < xLowestZ) {
            p_stLowestGround = p_stObs;
            xLowestZ = p_stObs->m_stContact.xZ;
        }
    }
    if (p_stDyn->m_hPlatform != NULL)
        xLimitZ = p_stDyn->m_xHangingLimit
                  + MEC_M_Translation((MAT_tdstTransformation *)p_stDyn->m_hPlatform->hGlobalMatrix).xZ;
    else
        xLimitZ = p_stDyn->m_xHangingLimit;

    for (i = 0, p_stObs = a_stObs; i < lNbObs; i++, p_stObs++) {
        if (p_stObs->m_xType == DNM_C_xObsDeleted)
            continue;
        if (!(p_stObs->m_stNorm.xZ < p_stDyn->m_xCosSlope) || p_stObs->m_xRate > MEC_C_xOne
            || MEC_M_bIsType7Or8(p_stObs->m_xType)) {
            p_stObs->m_xType = DNM_C_xObsDeleted;
            continue;
        }
        if (p_stLowestGround != NULL) {
            /* hauteur de l'obstacle au-dessus du plan du sol */
            xDot = R3_FMA(p_stLowestGround->m_stNorm.xZ, p_stObs->m_stContact.xZ - p_stLowestGround->m_stContact.xZ,
                          R3_FMA(p_stLowestGround->m_stNorm.xX,
                                 p_stObs->m_stContact.xX - p_stLowestGround->m_stContact.xX,
                                 p_stLowestGround->m_stNorm.xY
                                     * (p_stObs->m_stContact.xY - p_stLowestGround->m_stContact.xY)));
            if (xDot < MEC_C_xHangingTolerance)
                p_stObs->m_xType = DNM_C_xObsDeleted;
        } else if (!(p_stObs->m_stContact.xZ > xLimitZ)) {
            p_stObs->m_xType = DNM_C_xObsDeleted;
        }
    }
}

/* 0x158d00 : écarte les sols dont le matériau propre ne collisionne pas au sol */
void MEC_fn_vDeleteNoCollidedGroundFace(ubiS32 lNbObs, DNM_stMecObstacle *a_stObs, DNM_stDynamics *p_stDyn)
{
    DNM_stMecObstacle *p_stObs = a_stObs;
    ubiS32 i;

    for (i = 0; i < lNbObs; i++, p_stObs++) {
        if (p_stObs->m_xType == DNM_C_xObsDeleted || p_stObs->m_stNorm.xZ < p_stDyn->m_xCosSlope)
            continue;
        if (MEC_M_bCollideMaterialHas(p_stObs->m_hMyMaterial->hCollideMaterial, GMT_C_xIdNoGroundCollision))
            p_stObs->m_xType = DNM_C_xObsDeleted;
    }
}

/* 0x158a30 : écarte les obstacles dont la translation est nulle (moins de 0,001 sur chaque axe) */
void MEC_fn_vDeleteNullTranslationObstacle(ubiS32 lNbObs, DNM_stMecObstacle *a_stObs)
{
    DNM_stMecObstacle *p_stObs = a_stObs;
    ubiS32 i;

    for (i = 0; i < lNbObs; i++, p_stObs++) {
        if (p_stObs->m_xType == DNM_C_xObsDeleted)
            continue;
        if (MEC_M_xAbs(p_stObs->m_stTranslation.xX) < MEC_C_xNullTranslation
            && MEC_M_xAbs(p_stObs->m_stTranslation.xY) < MEC_C_xNullTranslation
            && MEC_M_xAbs(p_stObs->m_stTranslation.xZ) < MEC_C_xNullTranslation)
            p_stObs->m_xType = DNM_C_xObsDeleted;
    }
}

/* 0x1594f0 : acteur au sol : écarte les murs orientés dans le sens du déplacement ou situés devant la position
 * précédente (point de contact reculé du rayon de la zone le long de la normale du sol), et les plafonds
 * tournés vers le sol p_stGround (cosinus >= 0,7) */
void MEC_fn_vDeleteOnGroundBackFace(ubiS32 lNbObs, DNM_stMecObstacle *a_stObs, DNM_stDynamics *p_stDyn,
                                    MTH3D_tdstVector *p_stDirection, DNM_stMecObstacle *p_stGround)
{
    MTH3D_tdstVector *p_stPrevPos = (MTH3D_tdstVector *)&MEC_M_Translation(&p_stDyn->m_stPreviousMatrix);
    DNM_stMecObstacle *p_stObs = a_stObs;
    MTH_tdxReal xNx, xNy, xNz, xRadius, xDX, xDY, xDZ, xDot;
    ubiS32 i;

    for (i = 0; i < lNbObs; i++, p_stObs++) {
        if (p_stObs->m_xType == DNM_C_xObsDeleted)
            continue;
        xNz = p_stObs->m_stNorm.xZ;
        if (MEC_M_bIsWall(p_stDyn, xNz)) {
            xNx = p_stObs->m_stNorm.xX;
            xNy = p_stObs->m_stNorm.xY;
            xDot = R3_FMA(xNz, p_stDirection->xZ, R3_FMA(xNx, p_stDirection->xX, xNy * p_stDirection->xY));
            if (xDot > MEC_C_xZero) {
                p_stObs->m_xType = DNM_C_xObsDeleted;
                continue;
            }
            xRadius = p_stObs->m_xZoneRadius;
            xDY = (p_stObs->m_stContact.xY - p_stPrevPos->xY) - xRadius * p_stDyn->m_stGroundNormal.xY;
            xDX = (p_stObs->m_stContact.xX - p_stPrevPos->xX) - xRadius * p_stDyn->m_stGroundNormal.xX;
            xDZ = (p_stObs->m_stContact.xZ - p_stPrevPos->xZ) - xRadius * p_stDyn->m_stGroundNormal.xZ;
            if (R3_FMA(xNz, xDZ, R3_FMA(xNx, xDX, xNy * xDY)) > MEC_C_xZero)
                p_stObs->m_xType = DNM_C_xObsDeleted;
        } else if (xNz < p_stDyn->m_xCosSlope && p_stGround != NULL) {
            xDot = R3_FMA(p_stGround->m_stNorm.xZ, p_stObs->m_stContact.xZ - p_stGround->m_stContact.xZ,
                          R3_FMA(p_stGround->m_stNorm.xX, p_stObs->m_stContact.xX - p_stGround->m_stContact.xX,
                                 p_stGround->m_stNorm.xY * (p_stObs->m_stContact.xY - p_stGround->m_stContact.xY)));
            if (xDot < MEC_C_xCeilFacingGround)
                p_stObs->m_xType = DNM_C_xObsDeleted;
        }
    }
}

/* 0x15aeb0 : écarte les murs situés sous le sol. Le point de référence est le premier sol de type 7 ou 8 au plus
 * aussi haut que p_stGround, à défaut p_stGround lui-même ; la normale est toujours celle de p_stGround. */
void MEC_fn_vDeleteUnderGroundWall(ubiS32 lNbObs, DNM_stMecObstacle *a_stObs, DNM_stDynamics *p_stDyn,
                                   DNM_stMecObstacle *p_stGround)
{
    DNM_stMecObstacle *p_stObs, *p_stLowerGround = NULL;
    MTH3D_tdstVector *p_stRefContact;
    MTH_tdxReal xRefX, xRefY, xRefZ, xDX, xDY, xDZ;
    ubiS32 i;

    if (p_stGround == NULL)
        return;
    for (i = 0, p_stObs = a_stObs; i < lNbObs && p_stLowerGround == NULL; i++, p_stObs++) {
        if (p_stObs->m_xType == DNM_C_xObsDeleted || p_stObs->m_stNorm.xZ < p_stDyn->m_xCosSlope
            || !MEC_M_bIsType7Or8(p_stObs->m_xType))
            continue;
        if (!(p_stObs->m_stContact.xZ > p_stGround->m_stContact.xZ))
            p_stLowerGround = p_stObs;
    }
    /* point de référence copié par ses bits avant la boucle, même si la liste est vide (lecture volatile pour
     * que le compilateur la garde : l'original la fait toujours, faute mémoire comprise) */
    p_stRefContact = p_stLowerGround != NULL ? &p_stLowerGround->m_stContact : &p_stGround->m_stContact;
    xRefX = R3_BitsFloat(*(volatile ubiU32 *)&p_stRefContact->xX);
    xRefY = R3_BitsFloat(*(volatile ubiU32 *)&p_stRefContact->xY);
    xRefZ = R3_BitsFloat(*(volatile ubiU32 *)&p_stRefContact->xZ);

    for (i = 0, p_stObs = a_stObs; i < lNbObs; i++, p_stObs++) {
        if (p_stObs->m_xType == DNM_C_xObsDeleted || !MEC_M_bIsWall(p_stDyn, p_stObs->m_stNorm.xZ))
            continue;
        xDY = p_stObs->m_stContact.xY - xRefY;
        xDX = p_stObs->m_stContact.xX - xRefX;
        xDZ = p_stObs->m_stContact.xZ - xRefZ;
        if (!(R3_FMA(xDZ, p_stGround->m_stNorm.xZ, R3_FMA(xDX, p_stGround->m_stNorm.xX, xDY * p_stGround->m_stNorm.xY))
              > MEC_C_xZero))
            p_stObs->m_xType = DNM_C_xObsDeleted;
    }
}

/* 0x15b0b0 : écarte les murs de type 8 (sauf marqués à garder) qui n'ont pas d'autre mur de type 7 ou 8 au
 * même point de contact (à 0,001 près). Défaut de l'original conservé : l'indicateur « à écarter » n'est
 * initialisé qu'une fois pour toute la liste ; dès qu'un tel voisin a été trouvé, plus aucun mur n'est écarté. */
void MEC_fn_vDeleteWallEdge(ubiS32 lNbObs, DNM_stMecObstacle *a_stObs, DNM_stDynamics *p_stDyn)
{
    ACP_tdxBool bDelete = 1;
    DNM_stMecObstacle *p_stWall, *p_stOther;
    MTH_tdxReal xDX, xDY, xDZ;
    ubiS32 i, j;

    for (i = 0, p_stWall = a_stObs; i < lNbObs; i++, p_stWall++) {
        if (p_stWall->m_xType == DNM_C_xObsDeleted || !MEC_M_bIsWall(p_stDyn, p_stWall->m_stNorm.xZ)
            || p_stWall->m_xType != DNM_C_xObsType8
            || (p_stWall->m_ulFlags & DNM_C_ulObsFlagKeepWall) == DNM_C_ulObsFlagKeepWall)
            continue;
        for (j = 0, p_stOther = a_stObs; j < lNbObs; j++, p_stOther++) {
            if (j == i || p_stOther->m_xType == DNM_C_xObsDeleted || !MEC_M_bIsType7Or8(p_stOther->m_xType)
                || !MEC_M_bIsWall(p_stDyn, p_stOther->m_stNorm.xZ))
                continue;
            xDX = p_stWall->m_stContact.xX - p_stOther->m_stContact.xX;
            xDY = p_stWall->m_stContact.xY - p_stOther->m_stContact.xY;
            xDZ = p_stWall->m_stContact.xZ - p_stOther->m_stContact.xZ;
            if (MEC_M_xAbs(xDX) < MEC_C_xNullTranslation && MEC_M_xAbs(xDY) < MEC_C_xNullTranslation
                && MEC_M_xAbs(xDZ) < MEC_C_xNullTranslation)
                bDelete = 0;
        }
        if (bDelete)
            p_stWall->m_xType = DNM_C_xObsDeleted;
    }
}

/* 0x157430 : chute libre sur Z pendant xDT : z = z précédent + (vz précédente - g xDT) xDT */
void MEC_fn_vGravitySpeed(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT)
{
    MTH_tdxReal xGravity = p_stDyn->m_xGravity;
    MTH_tdxReal xZ;

    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagNoGravity)
        return;
    xZ = ((xGravity * MEC_C_xMinusOne) * xDT + p_stDyn->m_stPreviousSpeed.xZ) * xDT;
    xZ = MEC_M_Translation(&p_stDyn->m_stPreviousMatrix).xZ + xZ;
    MEC_M_IdentityBecomesTranslation(&p_stDyn->m_stCurrentMatrix);
    MEC_M_Translation(&p_stDyn->m_stCurrentMatrix).xZ = xZ;
}

/* 0x158330 : retour au pas normal après un ralenti de lNbFrame images (inverse de MEC_fn_vSlowMode) :
 * position précédente = courante - lNbFrame × (courante - précédente), vitesse précédente × lNbFrame. */
void MEC_fn_vNormalMode(DNM_stDynamics *p_stDyn, ubiS32 lNbFrame)
{
    MTH3D_tdstVector *p_stCur = (MTH3D_tdstVector *)&MEC_M_Translation(&p_stDyn->m_stCurrentMatrix);
    MTH4D_tdstVector *p_stPrev = &MEC_M_Translation(&p_stDyn->m_stPreviousMatrix);
    MTH_tdxReal xNbFrame = (MTH_tdxReal)lNbFrame;
    MTH_tdxReal xCurX = p_stCur->xX, xCurY = p_stCur->xY, xCurZ = p_stCur->xZ;
    MTH_tdxReal xX = xCurX - (xCurX - p_stPrev->xX) * xNbFrame;
    MTH_tdxReal xY = xCurY - (xCurY - p_stPrev->xY) * xNbFrame;
    MTH_tdxReal xZ = xCurZ - (xCurZ - p_stPrev->xZ) * xNbFrame;
    MTH_tdxReal xSX, xSY, xSZ;

    MEC_M_IdentityBecomesTranslation(&p_stDyn->m_stPreviousMatrix);
    p_stPrev->xX = xX;
    p_stPrev->xY = xY;
    p_stPrev->xZ = xZ;
    p_stPrev->xW = MEC_C_xOne;
    xSX = xNbFrame * p_stDyn->m_stPreviousSpeed.xX;
    xSY = xNbFrame * p_stDyn->m_stPreviousSpeed.xY;
    xSZ = xNbFrame * p_stDyn->m_stPreviousSpeed.xZ;
    p_stDyn->m_stPreviousSpeed.xX = xSX;
    p_stDyn->m_stPreviousSpeed.xY = xSY;
    p_stDyn->m_stPreviousSpeed.xZ = xSZ;
}

/* fsel du PowerPC : (xTest >= 0) ? xIfPositive : xElse (xElse si xTest est NaN) */
static inline MTH_tdxReal MEC_M_xSelect(MTH_tdxReal xTest, MTH_tdxReal xIfPositive, MTH_tdxReal xElse)
{
    return xTest >= 0.0f ? xIfPositive : xElse;
}

/* Un axe de MEC_fn_vPositionLimit : si la limite a été franchie pendant l'image (min <= limite < max entre
 * positions précédente et courante), la position courante prend la valeur *p_xLimitPosition. */
static inline void MEC_fn_vLimitAxis(DNM_stDynamics *p_stDyn, MTH_tdxReal *p_xCur, MTH_tdxReal xPrev,
                                     MTH_tdxReal xLimit, MTH_tdxReal *p_xLimitPosition)
{
    MTH_tdxReal xCur = *p_xCur;
    MTH_tdxReal xMin = MEC_M_xSelect(xPrev - xCur, xCur, xPrev);
    MTH_tdxReal xMax = MEC_M_xSelect(xCur - xPrev, xCur, xPrev);
    MTH_tdxReal xNew;

    if (xMin > xLimit || !(xLimit < xMax))
        return;
    xNew = *p_xLimitPosition;
    MEC_M_IdentityBecomesTranslation(&p_stDyn->m_stCurrentMatrix);
    *p_xCur = xNew;
}

/* 0x156460 : limites de position par axe (si activées) : un axe qui a franchi sa limite pendant l'image prend
 * la valeur donnée dans p_stLimitPosition */
void MEC_fn_vPositionLimit(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stLimitPosition)
{
    MTH4D_tdstVector *p_stCur = &MEC_M_Translation(&p_stDyn->m_stCurrentMatrix);
    MTH4D_tdstVector *p_stPrev = &MEC_M_Translation(&p_stDyn->m_stPreviousMatrix);

    if (!(p_stDyn->ulFlags & DNM_C_ulFlagsLimit))
        return;
    if (p_stDyn->ulFlags & DNM_C_ulFlagLimitX)
        MEC_fn_vLimitAxis(p_stDyn, &p_stCur->xX, p_stPrev->xX, p_stDyn->m_stLimit.xX, &p_stLimitPosition->xX);
    if (p_stDyn->ulFlags & DNM_C_ulFlagLimitY)
        MEC_fn_vLimitAxis(p_stDyn, &p_stCur->xY, p_stPrev->xY, p_stDyn->m_stLimit.xY, &p_stLimitPosition->xY);
    if (p_stDyn->ulFlags & DNM_C_ulFlagLimitZ)
        MEC_fn_vLimitAxis(p_stDyn, &p_stCur->xZ, p_stPrev->xZ, p_stDyn->m_stLimit.xZ, &p_stLimitPosition->xZ);
}

/* 0x1597c0 : arrondit chaque composante à un multiple de xStep (troncature vers 0) */
void MEC_fn_vRoundVector(MTH3D_tdstVector *p_stVector, MTH_tdxReal xStep)
{
    p_stVector->xX = (MTH_tdxReal)MEC_M_lTruncate(p_stVector->xX / xStep) * xStep;
    p_stVector->xY = (MTH_tdxReal)MEC_M_lTruncate(p_stVector->xY / xStep) * xStep;
    p_stVector->xZ = (MTH_tdxReal)MEC_M_lTruncate(p_stVector->xZ / xStep) * xStep;
}

/* 0x157ce0 : attache le super-objet de l'acteur à la plate-forme (retiré de sa hiérarchie, ajouté comme dernier
 * fils de la plate-forme), sauf si l'acteur l'interdit. Isolement identique à HIE_fn_vIsolate ; l'original le
 * fait une seconde fois, sans effet (liens déjà nuls), non reproduit. */
void MEC_fn_vSetPlatformLink(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hPlatform)
{
    if (p_stDyn->ulFlags & DNM_C_ulFlagNoPlatformLink)
        return;
    p_stDyn->m_hPlatform = hPlatform;

    if (hSO->hNextBrother != NULL)
        hSO->hNextBrother->hPrevBrother = hSO->hPrevBrother;
    if (hSO->hPrevBrother != NULL)
        hSO->hPrevBrother->hNextBrother = hSO->hNextBrother;
    if (hSO->hFather != NULL) {
        hSO->hFather->lNumberOfElements--;
        if (hSO->hFather->hFirstElement == hSO)
            hSO->hFather->hFirstElement = hSO->hNextBrother;
        if (hSO->hFather->hLastElement == hSO)
            hSO->hFather->hLastElement = hSO->hPrevBrother;
    }
    hSO->hNextBrother = NULL;
    hSO->hPrevBrother = NULL;
    hSO->hFather = NULL;

    hSO->hPrevBrother = hPlatform->hLastElement;
    hSO->hFather = hPlatform;
    if (hPlatform->hFirstElement == NULL)
        hPlatform->hFirstElement = hSO;
    else
        hPlatform->hLastElement->hNextBrother = hSO;
    hPlatform->hLastElement = hSO;
    hPlatform->lNumberOfElements++;
}

/* 0x1584a0 : ralenti sur lNbFrame images : la position courante n'avance que de 1/lNbFrame du déplacement,
 * et la vitesse précédente est divisée d'autant */
void MEC_fn_vSlowMode(DNM_stDynamics *p_stDyn, ubiS32 lNbFrame)
{
    MTH4D_tdstVector *p_stCur = &MEC_M_Translation(&p_stDyn->m_stCurrentMatrix);
    MTH4D_tdstVector *p_stPrev = &MEC_M_Translation(&p_stDyn->m_stPreviousMatrix);
    MTH_tdxReal xRatio = MEC_C_xOne / (MTH_tdxReal)lNbFrame;
    MTH_tdxReal xX = p_stPrev->xX + (p_stCur->xX - p_stPrev->xX) * xRatio;
    MTH_tdxReal xY = p_stPrev->xY + (p_stCur->xY - p_stPrev->xY) * xRatio;
    MTH_tdxReal xZ = p_stPrev->xZ + (p_stCur->xZ - p_stPrev->xZ) * xRatio;
    MTH_tdxReal xSX, xSY, xSZ;

    MEC_M_IdentityBecomesTranslation(&p_stDyn->m_stCurrentMatrix);
    p_stCur->xX = xX;
    p_stCur->xY = xY;
    p_stCur->xZ = xZ;
    p_stCur->xW = MEC_C_xOne;
    xSX = xRatio * p_stDyn->m_stPreviousSpeed.xX;
    xSY = xRatio * p_stDyn->m_stPreviousSpeed.xY;
    xSZ = xRatio * p_stDyn->m_stPreviousSpeed.xZ;
    p_stDyn->m_stPreviousSpeed.xX = xSX;
    p_stDyn->m_stPreviousSpeed.xY = xSY;
    p_stDyn->m_stPreviousSpeed.xZ = xSZ;
}

/* 0x159b90 : recentre le repère : la partie entière de la position précédente est rendue dans
 * p_stTranslation et retranchée des positions courante et précédente. La position précédente est corrigée
 * avec p_stTranslation relu (il peut recouvrir la mécanique). */
void MEC_fn_vTranslateMatrixOn(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stTranslation)
{
    MTH4D_tdstVector *p_stCur = &MEC_M_Translation(&p_stDyn->m_stCurrentMatrix);
    MTH4D_tdstVector *p_stPrev = &MEC_M_Translation(&p_stDyn->m_stPreviousMatrix);
    MTH_tdxReal xIntX = (MTH_tdxReal)MEC_M_lTruncate(p_stPrev->xX);
    MTH_tdxReal xIntY = (MTH_tdxReal)MEC_M_lTruncate(p_stPrev->xY);
    MTH_tdxReal xIntZ = (MTH_tdxReal)MEC_M_lTruncate(p_stPrev->xZ);
    MTH_tdxReal xX, xY, xZ;

    p_stTranslation->xX = xIntX;
    p_stTranslation->xY = xIntY;
    p_stTranslation->xZ = xIntZ;

    xZ = p_stCur->xZ - xIntZ;
    xY = p_stCur->xY - xIntY;
    xX = p_stCur->xX - xIntX;
    MEC_M_IdentityBecomesTranslation(&p_stDyn->m_stCurrentMatrix);
    p_stCur->xX = xX;
    p_stCur->xY = xY;
    p_stCur->xZ = xZ;
    p_stCur->xW = MEC_C_xOne;

    xY = p_stPrev->xY - p_stTranslation->xY;
    xZ = p_stPrev->xZ - p_stTranslation->xZ;
    xX = p_stPrev->xX - p_stTranslation->xX;
    MEC_M_IdentityBecomesTranslation(&p_stDyn->m_stPreviousMatrix);
    p_stPrev->xX = xX;
    p_stPrev->xY = xY;
    p_stPrev->xZ = xZ;
    p_stPrev->xW = MEC_C_xOne;
}

/* 0x15b4a0 : coefficient de rebond : celui de l'acteur s'il y a un obstacle et que l'acteur a son propre
 * coefficient, sinon 0 */
MTH_tdxReal MEC_fn_xGetRebound(DNM_stDynamics *p_stDyn, DNM_stMecObstacle *p_stObs)
{
    if (p_stObs != NULL && (p_stDyn->ulFlags & DNM_C_ulFlagOwnSlideAndRebound))
        return p_stDyn->m_xRebound;
    return MEC_C_xZero;
}

/* 0x15b520 : coefficient de glissement, même règle que MEC_fn_xGetRebound */
MTH_tdxReal MEC_fn_xGetSlide(DNM_stDynamics *p_stDyn, DNM_stMecObstacle *p_stObs)
{
    if (p_stObs != NULL && (p_stDyn->ulFlags & DNM_C_ulFlagOwnSlideAndRebound))
        return p_stDyn->m_xSlide;
    return MEC_C_xZero;
}

/* 0x14c300 : impose la matrice de rotation (trois colonnes I, J, K), sauf si la mécanique est verrouillée */
void MEC_vImposeRotationVector(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ,
                               MTH3D_tdstVector *p_stK)
{
    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagMechanicsLocked)
        return;
    p_stDyn->m_stImposeRotationMatrix.stCol_0.xX = p_stI->xX;
    p_stDyn->m_stImposeRotationMatrix.stCol_0.xY = p_stI->xY;
    p_stDyn->m_stImposeRotationMatrix.stCol_0.xZ = p_stI->xZ;
    p_stDyn->m_stImposeRotationMatrix.stCol_1.xX = p_stJ->xX;
    p_stDyn->m_stImposeRotationMatrix.stCol_1.xY = p_stJ->xY;
    p_stDyn->m_stImposeRotationMatrix.stCol_1.xZ = p_stJ->xZ;
    p_stDyn->m_stImposeRotationMatrix.stCol_2.xX = p_stK->xX;
    p_stDyn->m_stImposeRotationMatrix.stCol_2.xY = p_stK->xY;
    p_stDyn->m_stImposeRotationMatrix.stCol_2.xZ = p_stK->xZ;
    p_stDyn->ulFlags |= DNM_C_ulFlagImposeRotation;
}

/* 0x14c150 : impose la position : translation additionnelle = cible - position courante, vitesse annulée.
 * Le drapeau est posé avant la lecture de la cible (elle peut recouvrir la mécanique). */
void MEC_vImposeTranslation(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stTranslation)
{
    MTH4D_tdstVector *p_stCur = &MEC_M_Translation(&p_stDyn->m_stCurrentMatrix);
    MTH_tdxReal xX, xY, xZ;

    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagMechanicsLocked)
        return;
    p_stDyn->ulFlags |= DNM_C_ulFlagImposeTranslation;
    xX = p_stTranslation->xX - p_stCur->xX;
    xY = p_stTranslation->xY - p_stCur->xY;
    xZ = p_stTranslation->xZ - p_stCur->xZ;
    p_stDyn->m_stAddTranslation.xX = xX;
    p_stDyn->m_stAddTranslation.xY = xY;
    p_stDyn->m_stAddTranslation.xZ = xZ;
    p_stDyn->m_stPreviousSpeed.xX = MEC_C_xZero;
    p_stDyn->m_stPreviousSpeed.xY = MEC_C_xZero;
    p_stDyn->m_stPreviousSpeed.xZ = MEC_C_xZero;
}

/* ---- Fonctions avec appels (vague 2) ---- */

/* Bits personnalisés d'un acteur (fn_ulStandardGameGetCustomBitsSO) — noms supposés */
#define MEC_C_ulCustomBitMainActor 0x80000000u
#define MEC_C_ulCustomBitCanNotBeCrashed 0x00000040u

/* translation d'une transformation (colonne 3, vue comme un vecteur 3D) */
#define MEC_M_p_stPos(p_stT) ((MTH3D_tdstVector *)&(p_stT)->stTransformMatrix.stCol_3)

/* 0x1586f0 : l'acteur est-il l'acteur principal ? (bit de poids fort de ses bits personnalisés) */
ACP_tdxBool MEC_fn_bMainActor(HIE_tdstSuperObject *hSO)
{
    return (fn_ulStandardGameGetCustomBitsSO(hSO) & MEC_C_ulCustomBitMainActor) != 0;
}

/* 0x158930 0x159b10 : décale la position courante */
void MEC_fn_vSetInitialFrameTranslation(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stTranslation)
{
    MAT_fn_vTranslate(&p_stDyn->m_stCurrentMatrix, p_stTranslation);
}

/* 0x156640 : applique la rotation imposée à la matrice courante */
void MEC_fn_vImposeRotation(DNM_stDynamics *p_stDyn)
{
    MAT_fn_vSetRotationMatrix(&p_stDyn->m_stCurrentMatrix, &p_stDyn->m_stImposeRotationMatrix);
}

/* 0x157c30 : attache à la plate-forme, et interdit l'attache automatique */
void MEC_fn_vForcePlatformLink(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hPlatform)
{
    MEC_fn_vSetPlatformLink(p_stDyn, hSO, hPlatform);
    p_stDyn->ulFlags |= DNM_C_ulFlagNoPlatformLink;
}

/* 0x15b5a0 : la collision est nécessaire si l'acteur a bougé depuis l'image précédente */
ACP_tdxBool MEC_fn_bDynamicsNeedCollide(DNM_stDynamics *p_stDyn)
{
    return !MAT_fn_bAreEquivalent(&p_stDyn->m_stCurrentMatrix, &p_stDyn->m_stPreviousMatrix);
}

/* 0x157b90 : détache l'acteur de sa plate-forme et le remet dans le monde. Le test suit l'effacement du
 * drapeau : il est toujours vrai (comme dans l'original). */
void MEC_fn_vFreePlatformLink(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO)
{
    p_stDyn->ulFlags &= ~DNM_C_ulFlagNoPlatformLink;
    if (!(p_stDyn->ulFlags & DNM_C_ulFlagNoPlatformLink)) {
        p_stDyn->m_hPlatform = NULL;
        fn_vReputCharacterSuperObjectAtTheWorld(hSO);
    }
}

/* 0x159d40 : renormalise la matrice et lui rend l'échelle de l'acteur */
void MEC_fn_vCorrectMatrix(DNM_stDynamics *p_stDyn, MAT_tdstTransformation *p_stT)
{
    MAT_fn_vNormalize(p_stT);
    MAT_fn_vSetScale(p_stT, &p_stDyn->m_stScale);
}

/* 0x15b620 : l'obstacle peut-il écraser l'acteur ? Il faut un super-objet ; on remonte à l'acteur père
 * (éventuellement aucun : NULL est alors passé tel quel) et on teste son bit « ne peut pas être écrasé ». */
ACP_tdxBool MEC_fn_bCanCrashActor(DNM_stMecObstacle *p_stObs)
{
    HIE_tdstSuperObject *hSO = p_stObs->m_hSupObj;

    if (hSO == NULL)
        return 0;
    while (hSO->ulTypeOfLinkedObject != HIE_C_ulActor) {
        hSO = hSO->hFather;
        if (hSO == NULL)
            break;
    }
    return !(fn_ulStandardGameGetCustomBitsSO(hSO) & MEC_C_ulCustomBitCanNotBeCrashed);
}

/* 0x1566b0 : ajoute à la position courante le déplacement dû au courant pendant xDT */
void MEC_fn_vAddStream(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT, ubiU8 bSlide)
{
    MTH3D_tdstVector stStream;
    MTH3D_tdstVector *p_stPos = MEC_M_p_stPos(&p_stDyn->m_stCurrentMatrix);

    MEC_fn_vComputeStream(&stStream, p_stDyn, xDT, bSlide);
    p_stPos->xX = p_stPos->xX + stStream.xX;
    p_stPos->xY = p_stPos->xY + stStream.xY;
    p_stPos->xZ = p_stPos->xZ + stStream.xZ;
}

/* 0x1580c0 : recalcule la matrice absolue de chaque acteur fils (à carte d'identité de base) de la
 * plate-forme hSO */
void MEC_fn_vUpdatePlatform(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MAT_tdstTransformation *p_stA,
                            MAT_tdstTransformation *p_stB)
{
    MAT_tdstTransformation *p_stPlatformMatrix = &p_stDyn->m_stCurrentMatrix;
    HIE_tdstSuperObject *hChild;

    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
        DNM_stDynamics *p_stChildDyn;

        if (hChild->ulTypeOfLinkedObject != HIE_C_ulActor)
            continue;
        p_stChildDyn = fn_p_stDynamGetDynamicsSO(hChild);
        if (p_stChildDyn == NULL || p_stChildDyn->m_pCurrentIdCard == NULL)
            continue;
        if (DNM_fn_eIdentityCardGetType(p_stChildDyn->m_pCurrentIdCard) != DNM_C_lIdCardBase)
            continue;
        MEC_fn_vDynamicComputeAbsoluteMatrix(p_stChildDyn, hChild, p_stA, p_stB, p_stPlatformMatrix);
    }
}

/* 0x158260 : refait le déplacement de la dernière image : la position précédente prend la courante, et la
 * courante avance encore de (courante - précédente) */
void MEC_fn_vRepeatMove(DNM_stDynamics *p_stDyn)
{
    MAT_tdstTransformation *p_stCur = &p_stDyn->m_stCurrentMatrix;
    MAT_tdstTransformation *p_stPrev = &p_stDyn->m_stPreviousMatrix;
    MTH3D_tdstVector stMove;

    stMove.xY = MEC_M_p_stPos(p_stCur)->xY - MEC_M_p_stPos(p_stPrev)->xY;
    stMove.xZ = MEC_M_p_stPos(p_stCur)->xZ - MEC_M_p_stPos(p_stPrev)->xZ;
    stMove.xX = MEC_M_p_stPos(p_stCur)->xX - MEC_M_p_stPos(p_stPrev)->xX;
    MEC_M_IdentityBecomesTranslation(p_stPrev);
    R3_CopyWord(&MEC_M_p_stPos(p_stPrev)->xX, &MEC_M_p_stPos(p_stCur)->xX);
    R3_CopyWord(&MEC_M_p_stPos(p_stPrev)->xY, &MEC_M_p_stPos(p_stCur)->xY);
    R3_CopyWord(&MEC_M_p_stPos(p_stPrev)->xZ, &MEC_M_p_stPos(p_stCur)->xZ);
    p_stPrev->stTransformMatrix.stCol_3.xW = MEC_C_xOne;
    MAT_fn_vTranslate(p_stCur, &stMove);
}

/* 0x14c3e0 : impose la rotation de p_stT, et la translation (en translation additionnelle relative à la
 * position courante) ; annule l'inclinaison s'il y en a une. Rien si la mécanique est verrouillée. */
void MEC_vImposeRotationMatrix(DNM_stDynamics *p_stDyn, MAT_tdstTransformation *p_stT)
{
    MTH3D_tdstVector *p_stPos;

    if (p_stDyn == NULL || (p_stDyn->ulEndFlags & DNM_C_ulEndFlagMechanicsLocked))
        return;
    p_stDyn->ulFlags |= DNM_C_ulFlagImposeRotation;
    MAT_fn_vGetRotationMatrix(p_stT, &p_stDyn->m_stImposeRotationMatrix);
    p_stPos = MEC_M_p_stPos(&p_stDyn->m_stCurrentMatrix);
    p_stDyn->m_stAddTranslation.xX = MEC_M_p_stPos(p_stT)->xX - p_stPos->xX;
    p_stDyn->m_stAddTranslation.xY = MEC_M_p_stPos(p_stT)->xY - p_stPos->xY;
    p_stDyn->m_stAddTranslation.xZ = MEC_M_p_stPos(p_stT)->xZ - p_stPos->xZ;
    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagTilted)
        MEC_fn_vCancelTilt(p_stDyn);
}

/* 0x156ed0 : annule l'inclinaison : rotation de -angle autour de Y, autour du point situé à xTiltOrigin
 * sous la position le long de l'axe K ; la position est ensuite rétablie */
void MEC_fn_vCancelTilt(DNM_stDynamics *p_stDyn)
{
    MTH_tdxReal xAngle = p_stDyn->m_xTiltAngle;
    MAT_tdstTransformation *p_stT;
    MTH3D_tdstVector stK, stAxis, stSavedPos;
    MTH3D_tdstVector *p_stPos;
    MTH_tdxReal xOrigin;

    if (MEC_C_xZero == xAngle)
        return;
    p_stT = &p_stDyn->m_stCurrentMatrix;
    MAT_fn_vGetRotationVectorBaseK(p_stT, &stK);
    stAxis.xX = MEC_C_xZero;
    stAxis.xY = MEC_C_xOne;
    stAxis.xZ = MEC_C_xZero;
    xOrigin = p_stDyn->m_xTiltOrigin;
    p_stPos = MEC_M_p_stPos(p_stT);
    stSavedPos = *p_stPos;
    p_stPos->xX = p_stPos->xX - xOrigin * stK.xX;
    p_stPos->xY = p_stPos->xY - xOrigin * stK.xY;
    p_stPos->xZ = p_stPos->xZ - xOrigin * stK.xZ;
    MAT_fn_vRotateAroundAxis(p_stT, &stAxis, MEC_M_xNeg(xAngle));
    MEC_M_IdentityBecomesTranslation(p_stT);
    R3_CopyWord(&p_stPos->xX, &stSavedPos.xX);
    R3_CopyWord(&p_stPos->xY, &stSavedPos.xY);
    R3_CopyWord(&p_stPos->xZ, &stSavedPos.xZ);
    p_stT->stTransformMatrix.stCol_3.xW = MEC_C_xOne;
    p_stDyn->m_xTiltAngle = MEC_C_xZero;
}

/* 0x155600 : signale le choc à l'acteur touché (s'il demande ce compte rendu) : obstacle « personnage » vu
 * de son côté (normale opposée, matériaux échangés) */
void MEC_fn_vReportCollideActor(HIE_tdstSuperObject *hSO, DNM_stMecObstacle *p_stObs)
{
    DNM_stDynamics *p_stOther;
    DNM_tdstReport *p_stReport;
    DNM_tdstObstacle *p_stChar;

    if (p_stObs->m_hSupObj == NULL)
        return;
    p_stOther = fn_p_stDynamGetDynamicsSO(MEC_fn_hGetFatherActor(p_stObs->m_hSupObj));
    if (p_stOther == NULL || !(p_stOther->ulEndFlags & DNM_C_ulEndFlagReportCharacter))
        return;
    (p_stOther->m_pstReport)->m_ulCurrSurfaceState |= DNM_C_ulSurfaceStateCharacter;
    p_stReport = p_stOther->m_pstReport;
    p_stChar = &p_stReport->m_stCharacter;
    p_stChar->m_xRate = MEC_C_xZero;
    p_stChar->m_stNorm.xX = MEC_M_xNeg(p_stObs->m_stNorm.xX);
    p_stChar->m_stNorm.xY = MEC_M_xNeg(p_stObs->m_stNorm.xY);
    p_stChar->m_stNorm.xZ = MEC_M_xNeg(p_stObs->m_stNorm.xZ);
    R3_CopyWord(&p_stChar->m_stContact.xX, &p_stObs->m_stContact.xX);
    R3_CopyWord(&p_stChar->m_stContact.xY, &p_stObs->m_stContact.xY);
    R3_CopyWord(&p_stChar->m_stContact.xZ, &p_stObs->m_stContact.xZ);
    p_stChar->mp_stSupObj = hSO;
    p_stChar->hCollidedMaterial = p_stObs->m_hMyMaterial;
    p_stChar->hMyMaterial = p_stObs->m_hCollidedMaterial;
}

/* 0x153ff0 : l'acteur est-il écrasé ? Premier sol et premier plafond parmi les obstacles retenus : il l'est
 * si l'un des deux est un acteur capable de l'écraser */
void MEC_fn_vCrashAnalysis(DNM_stDynamics *p_stDyn, ubiS32 lNbObs, DNM_stMecObstacle *a_stObs)
{
    DNM_stMecObstacle *p_stGround = NULL;
    DNM_stMecObstacle *p_stCeil = NULL;
    DNM_stMecObstacle *p_stObs = a_stObs;
    ubiS32 i;

    p_stDyn->ulEndFlags &= ~DNM_C_ulEndFlagCrashed;
    for (i = 0; i < lNbObs; i++, p_stObs++) {
        if (p_stObs->m_xType == DNM_C_xObsDeleted)
            continue;
        if (p_stGround == NULL && MEC_fn_bGroundNormal(p_stDyn, &p_stObs->m_stNorm))
            p_stGround = p_stObs;
        if (p_stCeil == NULL && MEC_fn_bCeilObstacle(p_stDyn, p_stObs))
            p_stCeil = p_stObs;
    }
    if (p_stCeil == NULL || p_stGround == NULL)
        return;
    if (((p_stGround->m_ulFlags & DNM_C_ulObsFlagActor) && MEC_fn_bCanCrashActor(p_stGround))
        || ((p_stCeil->m_ulFlags & DNM_C_ulObsFlagActor) && MEC_fn_bCanCrashActor(p_stCeil)))
        p_stDyn->ulEndFlags |= DNM_C_ulEndFlagCrashed;
}

/* Le vecteur a-t-il une composante non nulle ? (test sur les bits, ±0 compté nul) */
static inline ACP_tdxBool MEC_M_bVectorNotNull(MTH3D_tdstVector *p_stV)
{
    return !MEC_M_bIsZero(p_stV->xX) || !MEC_M_bIsZero(p_stV->xY) || !MEC_M_bIsZero(p_stV->xZ);
}

/* Passage dans le repère local : p_stInv = inverse de p_stRef (recalculé si demandé), puis rotation */
static void MEC_fn_vToLocal(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stV, MAT_tdstTransformation *p_stRef,
                            MAT_tdstTransformation *p_stInv)
{
    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagComputeInverse) {
        MAT_fn_vInvert(p_stInv, p_stRef);
        p_stDyn->ulEndFlags &= ~DNM_C_ulEndFlagComputeInverse;
    }
    MAT_fn_vRotateVector(p_stV, p_stInv, p_stV);
}

/* La position courante devient précédente + déplacement (copie par mots, W = 1) */
static void MEC_fn_vMoveFromPrevious(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stMove)
{
    MTH3D_tdstVector *p_stPrev = MEC_M_p_stPos(&p_stDyn->m_stPreviousMatrix);
    MTH3D_tdstVector stNew;

    stNew.xY = p_stPrev->xY + p_stMove->xY;
    stNew.xZ = p_stPrev->xZ + p_stMove->xZ;
    stNew.xX = p_stPrev->xX + p_stMove->xX;
    MEC_M_IdentityBecomesTranslation(&p_stDyn->m_stCurrentMatrix);
    R3_CopyWord(&MEC_M_p_stPos(&p_stDyn->m_stCurrentMatrix)->xX, &stNew.xX);
    R3_CopyWord(&MEC_M_p_stPos(&p_stDyn->m_stCurrentMatrix)->xY, &stNew.xY);
    R3_CopyWord(&MEC_M_p_stPos(&p_stDyn->m_stCurrentMatrix)->xZ, &stNew.xZ);
    p_stDyn->m_stCurrentMatrix.stTransformMatrix.stCol_3.xW = MEC_C_xOne;
}

/* Vitesse par axe (proposée, imposée ou ajoutée) : le déplacement de l'image (courante - précédente) est
 * passé dans le repère local p_stA (inverse dans p_stB) sauf si la vitesse est absolue ; chaque axe activé
 * reçoit la vitesse × xDT (bAdd : s'y ajoute) ; puis retour au repère global. */
static inline void MEC_fn_vApplySpeed(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT, MAT_tdstTransformation *p_stA,
                                      MAT_tdstTransformation *p_stB, MTH3D_tdstVector *p_stSpeed,
                                      ubiU32 ulAbsolute, ubiU32 ulAxisX, ubiU32 ulAxisY, ubiU32 ulAxisZ,
                                      ACP_tdxBool bAdd)
{
    MTH3D_tdstVector *p_stCur = MEC_M_p_stPos(&p_stDyn->m_stCurrentMatrix);
    MTH3D_tdstVector *p_stPrev = MEC_M_p_stPos(&p_stDyn->m_stPreviousMatrix);
    MTH3D_tdstVector stMove;
    MTH_tdxReal xSx, xSy, xSz;

    stMove.xY = p_stCur->xY - p_stPrev->xY;
    stMove.xZ = p_stCur->xZ - p_stPrev->xZ;
    stMove.xX = p_stCur->xX - p_stPrev->xX;
    xSx = xDT * p_stSpeed->xX;
    xSy = xDT * p_stSpeed->xY;
    xSz = xDT * p_stSpeed->xZ;
    if (!(p_stDyn->ulFlags & ulAbsolute) && MEC_M_bVectorNotNull(&stMove))
        MEC_fn_vToLocal(p_stDyn, &stMove, p_stA, p_stB);
    if (p_stDyn->ulFlags & ulAxisX)
        stMove.xX = bAdd ? stMove.xX + xSx : xSx;
    if (p_stDyn->ulFlags & ulAxisY)
        stMove.xY = bAdd ? stMove.xY + xSy : xSy;
    if (p_stDyn->ulFlags & ulAxisZ)
        stMove.xZ = bAdd ? stMove.xZ + xSz : xSz;
    if (!(p_stDyn->ulFlags & ulAbsolute) && MEC_M_bVectorNotNull(&stMove))
        MAT_fn_vRotateVector(&stMove, p_stA, &stMove);
    MEC_fn_vMoveFromPrevious(p_stDyn, &stMove);
}

/* 0x156760 : vitesse proposée */
void MEC_fn_vProposeSpeed(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT, MAT_tdstTransformation *p_stA,
                          MAT_tdstTransformation *p_stB)
{
    MEC_fn_vApplySpeed(p_stDyn, xDT, p_stA, p_stB, &p_stDyn->m_stProposeSpeed, DNM_C_ulFlagProposeAbsolute,
                       DNM_C_ulFlagProposeX, DNM_C_ulFlagProposeY, DNM_C_ulFlagProposeZ, 0);
}

/* 0x156c60 : vitesse imposée */
void MEC_fn_vImposeSpeed(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT, MAT_tdstTransformation *p_stA,
                         MAT_tdstTransformation *p_stB)
{
    MEC_fn_vApplySpeed(p_stDyn, xDT, p_stA, p_stB, &p_stDyn->m_stImposeSpeed, DNM_C_ulFlagImposeAbsolute,
                       DNM_C_ulFlagImposeX, DNM_C_ulFlagImposeY, DNM_C_ulFlagImposeZ, 0);
}

/* 0x1569d0 : vitesse ajoutée */
void MEC_fn_vAddSpeed(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT, MAT_tdstTransformation *p_stA,
                      MAT_tdstTransformation *p_stB)
{
    MEC_fn_vApplySpeed(p_stDyn, xDT, p_stA, p_stB, &p_stDyn->m_stAddSpeed, DNM_C_ulFlagAddAbsolute,
                       DNM_C_ulFlagAddX, DNM_C_ulFlagAddY, DNM_C_ulFlagAddZ, 1);
}

/* Pas d'arrondi de l'inertie selon la fréquence d'images (1 / xDT) : interpolation entre 1e-6 (à 60 Hz)
 * et 1e-4 (à 200 Hz), sur un intervalle de 140 */
#define MEC_C_xInertiaStepLow 9.999999974752427e-07f
#define MEC_C_xInertiaStepHigh 9.999999747378752e-05f
#define MEC_C_xInertiaFreqLow 60.0f
#define MEC_C_xInertiaFreqHigh 200.0f
#define MEC_C_xInertiaFreqRange 140.0f

/* 0x1574c0 : inertie par axe dans le repère local p_stA (inverse p_stB) : déplacement =
 * fait + coeff × (inertiel - fait), où « inertiel » prolonge la vitesse précédente (moins la translation
 * d'inertie, sauf drapeau) ; arrondi, puis appliqué à partir de la position précédente. */
void MEC_fn_vInertiaCoeff(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT, MTH_tdxReal xCoeffX, MTH_tdxReal xCoeffY,
                          MTH_tdxReal xCoeffZ, MAT_tdstTransformation *p_stA, MAT_tdstTransformation *p_stB)
{
    MTH3D_tdstVector *p_stCur = MEC_M_p_stPos(&p_stDyn->m_stCurrentMatrix);
    MTH3D_tdstVector *p_stPrev = MEC_M_p_stPos(&p_stDyn->m_stPreviousMatrix);
    MTH3D_tdstVector stMove, stInertia, stResult;
    MTH_tdxReal xFreq;

    stMove.xY = p_stCur->xY - p_stPrev->xY;
    stMove.xZ = p_stCur->xZ - p_stPrev->xZ;
    stMove.xX = p_stCur->xX - p_stPrev->xX;
    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagComputeInverse) {
        MAT_fn_vInvert(p_stB, p_stA);
        p_stDyn->ulEndFlags &= ~DNM_C_ulEndFlagComputeInverse;
    }
    stInertia.xY = xDT * p_stDyn->m_stPreviousSpeed.xY;
    stInertia.xZ = xDT * p_stDyn->m_stPreviousSpeed.xZ;
    stInertia.xX = xDT * p_stDyn->m_stPreviousSpeed.xX;
    if (!(p_stDyn->ulEndFlags & DNM_C_ulEndFlagNoInertiaCorrection)) {
        stInertia.xY = stInertia.xY - p_stDyn->m_stInertiaTranslation.xY;
        stInertia.xZ = stInertia.xZ - p_stDyn->m_stInertiaTranslation.xZ;
        stInertia.xX = stInertia.xX - p_stDyn->m_stInertiaTranslation.xX;
    }
    MAT_fn_vRotateVector(&stMove, p_stB, &stMove);
    MAT_fn_vRotateVector(&stInertia, p_stB, &stInertia);
    xFreq = MEC_C_xOne / xDT;
    stResult.xY = R3_FMA(xCoeffY, stInertia.xY - stMove.xY, stMove.xY);
    stResult.xZ = R3_FMA(xCoeffZ, stInertia.xZ - stMove.xZ, stMove.xZ);
    stResult.xX = R3_FMA(xCoeffX, stInertia.xX - stMove.xX, stMove.xX);
    MAT_fn_vRotateVector(&stResult, p_stA, &stResult);
    MEC_fn_vRoundVector(&stResult,
                        (MEC_C_xInertiaStepLow * (xFreq - MEC_C_xInertiaFreqLow)) / MEC_C_xInertiaFreqRange
                            + (MEC_C_xInertiaStepHigh * (MEC_C_xInertiaFreqHigh - xFreq)) / MEC_C_xInertiaFreqRange);
    MEC_fn_vMoveFromPrevious(p_stDyn, &stResult);
}

/* 0x1572a0 : inertie de l'acteur (coefficients d'inertie), puis glissement (coefficients de glissement
 * × glissement précédent) si l'acteur glisse */
void MEC_fn_vInertia(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT, MAT_tdstTransformation *p_stA,
                     MAT_tdstTransformation *p_stB)
{
    if (p_stDyn->ulFlags & DNM_C_ulFlagInertia) {
        MTH_tdxReal xCx = MEC_fn_xConvertScale(p_stDyn->m_xInertiaX, 1);
        MTH_tdxReal xCy = MEC_fn_xConvertScale(p_stDyn->m_xInertiaY, 1);
        MTH_tdxReal xCz = MEC_fn_xConvertScale(p_stDyn->m_xInertiaZ, 1);

        MEC_fn_vInertiaCoeff(p_stDyn, xDT, xCx, xCy, xCz, p_stA, p_stB);
    }
    if ((p_stDyn->ulFlags & DNM_C_ulFlagSlide) && (p_stDyn->ulEndFlags & DNM_C_ulEndFlagSlideActive)) {
        MTH_tdxReal xSlide = MEC_fn_xConvertScale(p_stDyn->m_xPreviousSlide, 1);
        MTH_tdxReal xCx = xSlide * MEC_fn_xConvertScale(p_stDyn->m_xSlideFactorX, 0);
        MTH_tdxReal xCy = xSlide * MEC_fn_xConvertScale(p_stDyn->m_xSlideFactorY, 0);
        MTH_tdxReal xCz = xSlide * MEC_fn_xConvertScale(p_stDyn->m_xSlideFactorZ, 0);

        MEC_fn_vInertiaCoeff(p_stDyn, xDT, xCx, xCy, xCz, p_stA, p_stB);
    }
}

/* Signe de x : 0 pour ±0, sinon ±1 (sur les bits) */
static inline MTH_tdxReal MEC_M_xSign(MTH_tdxReal x)
{
    ubiU32 ulBits = R3_FloatBits(x);

    if ((ulBits & 0x7FFFFFFFu) == 0)
        return MEC_C_xZero;
    return R3_BitsFloat((ulBits & 0x80000000u) | 0x3F800000u);
}

/* 0x156170 : limite le déplacement de l'image, axe par axe dans le repère local p_stA (inverse p_stB), à la
 * vitesse maximale × xDT */
void MEC_fn_vSpeedLimit(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT, MAT_tdstTransformation *p_stA,
                        MAT_tdstTransformation *p_stB)
{
    MTH3D_tdstVector *p_stCur = MEC_M_p_stPos(&p_stDyn->m_stCurrentMatrix);
    MTH3D_tdstVector *p_stPrev = MEC_M_p_stPos(&p_stDyn->m_stPreviousMatrix);
    MTH3D_tdstVector stMove, stLimit, stResult;

    stMove.xY = p_stCur->xY - p_stPrev->xY;
    stMove.xZ = p_stCur->xZ - p_stPrev->xZ;
    stMove.xX = p_stCur->xX - p_stPrev->xX;
    MEC_fn_vToLocal(p_stDyn, &stMove, p_stA, p_stB);
    stLimit.xX = p_stDyn->m_stMaxSpeed.xX * xDT;
    stLimit.xY = xDT * p_stDyn->m_stMaxSpeed.xY;
    stLimit.xZ = xDT * p_stDyn->m_stMaxSpeed.xZ;
    stResult = stMove;
    if (MEC_M_xAbs(stMove.xX) > stLimit.xX)
        stResult.xX = stLimit.xX * MEC_M_xSign(stMove.xX);
    if (MEC_M_xAbs(stMove.xY) > stLimit.xY)
        stResult.xY = stLimit.xY * MEC_M_xSign(stMove.xY);
    if (MEC_M_xAbs(stMove.xZ) > stLimit.xZ)
        stResult.xZ = stLimit.xZ * MEC_M_xSign(stMove.xZ);
    MAT_fn_vRotateVector(&stResult, p_stA, &stResult);
    MEC_fn_vMoveFromPrevious(p_stDyn, &stResult);
}

/* Applique l'échelle de l'acteur à un vecteur rangé dans la mécanique, au besoin dans le repère local
 * (p_stInv à l'aller, p_stRef au retour). Les deux drapeaux de repère sont ceux de l'original (seul l'aller
 * dépend du type de vitesse). */
static void MEC_fn_vAdjustScaleStored(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stStored, ubiU32 ulFlagIn,
                                      MAT_tdstTransformation *p_stRef, MAT_tdstTransformation *p_stInv)
{
    MTH3D_tdstVector stV;

    R3_CopyWord(&stV.xX, &p_stStored->xX);
    R3_CopyWord(&stV.xY, &p_stStored->xY);
    R3_CopyWord(&stV.xZ, &p_stStored->xZ);
    if (p_stDyn->ulFlags & ulFlagIn)
        MAT_fn_vRotateVector(&stV, p_stInv, &stV);
    MEC_fn_vAdjustScaleVector(p_stDyn, &stV);
    if (p_stDyn->ulFlags & DNM_C_ulFlagImposeAbsolute)
        MAT_fn_vRotateVector(&stV, p_stRef, &stV);
    R3_CopyWord(&p_stStored->xX, &stV.xX);
    R3_CopyWord(&p_stStored->xY, &stV.xY);
    R3_CopyWord(&p_stStored->xZ, &stV.xZ);
}

/* 0x155e70 : applique l'échelle de l'acteur au déplacement de l'image (dans le repère local p_stA, inverse
 * p_stB) puis aux vitesses imposée, proposée et ajoutée */
void MEC_fn_vAdjustScaleData(DNM_stDynamics *p_stDyn, MAT_tdstTransformation *p_stA, MAT_tdstTransformation *p_stB)
{
    MTH3D_tdstVector *p_stCur, *p_stPrev;
    MTH3D_tdstVector stMove;

    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagComputeInverse) {
        MAT_fn_vInvert(p_stB, p_stA);
        p_stDyn->ulEndFlags &= ~DNM_C_ulEndFlagComputeInverse;
    }
    p_stCur = MEC_M_p_stPos(&p_stDyn->m_stCurrentMatrix);
    p_stPrev = MEC_M_p_stPos(&p_stDyn->m_stPreviousMatrix);
    stMove.xY = p_stCur->xY - p_stPrev->xY;
    stMove.xZ = p_stCur->xZ - p_stPrev->xZ;
    stMove.xX = p_stCur->xX - p_stPrev->xX;
    MAT_fn_vRotateVector(&stMove, p_stB, &stMove);
    MEC_fn_vAdjustScaleVector(p_stDyn, &stMove);
    MAT_fn_vRotateVector(&stMove, p_stA, &stMove);
    MEC_fn_vMoveFromPrevious(p_stDyn, &stMove);
    MEC_fn_vAdjustScaleStored(p_stDyn, &p_stDyn->m_stImposeSpeed, DNM_C_ulFlagImposeAbsolute, p_stA, p_stB);
    MEC_fn_vAdjustScaleStored(p_stDyn, &p_stDyn->m_stProposeSpeed, DNM_C_ulFlagProposeAbsolute, p_stA, p_stB);
    MEC_fn_vAdjustScaleStored(p_stDyn, &p_stDyn->m_stAddSpeed, DNM_C_ulFlagAddAbsolute, p_stA, p_stB);
}

#define MEC_C_xClimbBackFaceCos -0.9847999811172485f   /* ≈ cos 170° */
#define MEC_C_xBackFaceCos -0.949999988079071f         /* -0.95 */

/* n · v, fusions de l'original : n.z v.z + (n.x v.x + n.y v.y) */
static inline MTH_tdxReal MEC_M_xDot(MTH3D_tdstVector *p_stN, MTH3D_tdstVector *p_stV)
{
    return R3_FMA(p_stN->xZ, p_stV->xZ, R3_FMA(p_stN->xX, p_stV->xX, p_stN->xY * p_stV->xY));
}

/* 0x159160 : acteur qui grimpe : écarte les faces dont la normale s'oppose à son axe J (à -0,9848 près pour
 * une face « grimpable » à une face, -0,95 sinon) et, pour les autres, celles qui regardent dans le sens du
 * déplacement p_stDirection */
void MEC_fn_vDeleteClimbBackFace(ubiS32 lNbObs, DNM_stMecObstacle *a_stObs, DNM_stDynamics *p_stDyn,
                                 MTH3D_tdstVector *p_stDirection)
{
    DNM_stMecObstacle *p_stObs = a_stObs;
    ubiS32 i;

    for (i = 0; i < lNbObs; i++, p_stObs++) {
        MTH3D_tdstVector stJ;
        MTH3D_tdstVector stNorm;
        GMT_tdstCollideMaterial *hCollideMat;
        MTH_tdxReal xDotJ;

        if (p_stObs->m_xType == DNM_C_xObsDeleted)
            continue;
        MAT_fn_vGetRotationVectorBaseJ(&p_stDyn->m_stCurrentMatrix, &stJ);
        stNorm = p_stObs->m_stNorm;
        hCollideMat = p_stObs->m_hCollidedMaterial->hCollideMaterial;
        xDotJ = MEC_M_xDot(&stNorm, &stJ);
        if (MEC_M_bCollideMaterialHas(hCollideMat, GMT_C_xIdClimb)
            && !MEC_M_bCollideMaterialHas(hCollideMat, GMT_C_xIdGiTwoSided)) {
            if (xDotJ < MEC_C_xClimbBackFaceCos)
                p_stObs->m_xType = DNM_C_xObsDeleted;
        } else if (xDotJ < MEC_C_xBackFaceCos) {
            p_stObs->m_xType = DNM_C_xObsDeleted;
        } else if (MEC_M_xDot(&stNorm, p_stDirection) > MEC_C_xNullTranslation) {
            p_stObs->m_xType = DNM_C_xObsDeleted;
        }
    }
}

/* Drapeau de MEC_g_stCollideState.ulFlags : un obstacle a été trouvé (supposé) */
#define MEC_C_ulCollideStateObstacle 0x00010000u

/* 0x157e90 : gestion de base des plates-formes (acteur à carte d'identité de base). Si la collision a trouvé
 * un obstacle (plafond, mur ou sol selon le mode de l'acteur) appartenant à un acteur plate-forme, l'acteur
 * s'y attache (en quittant l'éventuelle autre plate-forme) ; sans obstacle, il quitte sa plate-forme.
 * Renvoie vrai si le lien a changé. */
ACP_tdxBool MEC_fn_vBasePlatformManagement(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO)
{
    MEC_tdstCollideState *p_stState = &MEC_g_stCollideState;
    ACP_tdxBool bBaseCard = 0;

    if (p_stDyn->m_pCurrentIdCard != NULL && DNM_fn_eIdentityCardGetType(p_stDyn->m_pCurrentIdCard) == DNM_C_lIdCardBase)
        bBaseCard = 1;
    if (!bBaseCard)
        return 0;
    if (p_stState->ulFlags & MEC_C_ulCollideStateObstacle) {
        ubiU32 ulFlags = p_stDyn->ulFlags;
        DNM_stMecObstacle *p_stObs = &p_stState->stObstacle;
        HIE_tdstSuperObject *hActor = p_stObs->m_hSupObj;

        if (ulFlags & DNM_C_ulFlagPlatformOnCeil) {
            if (!MEC_fn_bCeilObstacle(p_stDyn, p_stObs))
                return 0;
        } else if (ulFlags & DNM_C_ulFlagPlatformOnWall) {
            if (!MEC_fn_bWallNormal(p_stDyn, &p_stObs->m_stNorm))
                return 0;
        } else if (!MEC_fn_bGroundNormal(p_stDyn, &p_stObs->m_stNorm)) {
            return 0;
        }
        if (hActor != NULL && (hActor = MEC_fn_hGetFatherActor(hActor)) != NULL
            && fn_bStandardGameIsAPlatform(hActor)) {
            if (fn_bStandardGameIsAPlatform(hSO))
                return 0;
            if (p_stDyn->m_hPlatform != NULL) {
                if (p_stDyn->m_hPlatform == hActor)
                    return 0;
                if (!(p_stDyn->ulFlags & DNM_C_ulFlagNoPlatformLink)) {
                    p_stDyn->m_hPlatform = NULL;
                    fn_vReputCharacterSuperObjectAtTheWorld(hSO);
                }
            }
            MEC_fn_vSetPlatformLink(p_stDyn, hSO, hActor);
            return 1;
        }
    }
    /* pas (ou plus) de plate-forme sous l'acteur */
    if (p_stDyn->m_hPlatform == NULL)
        return 0;
    if (!(p_stDyn->ulFlags & DNM_C_ulFlagNoPlatformLink)) {
        p_stDyn->m_hPlatform = NULL;
        fn_vReputCharacterSuperObjectAtTheWorld(hSO);
    }
    return 1;
}

/* ---- vague 4 ---- */

#define MEC_C_xMinScale 0.0f                     /* borne inférieure du coefficient */
#define MEC_C_xRefFrameLength 0.01666666753590107f /* durée de trame de référence : 1/60 s */
#define MEC_C_xFrameRate 60.0f
#define MEC_C_xFrameEpsilon 0.0010000000474974513f

/* 0x1596f0 : coefficient (supposé : d'inertie) ramené dans [borne, 1] par 1 - (1 - x)⁴ s'il est inférieur à 1 ;
 * avec bFrameRate, et si la durée de trame diffère de 1/60 s, élevé à la puissance 60 × durée */
MTH_tdxReal MEC_fn_xConvertScale(MTH_tdxReal xValue, ubiU8 bFrameRate)
{
    MTH_tdxReal xFrame, xComp;

    if (xValue < MEC_C_xOne) {
        if (xValue > MEC_C_xMinScale) {
            xComp = MEC_C_xOne - xValue;
            xComp = xComp * xComp;
            xComp = xComp * xComp;
            xValue = MEC_C_xOne - xComp;
        } else {
            xValue = MEC_C_xMinScale;
        }
    }
    if (bFrameRate) {
        xFrame = GAM_g_stEngineStructure.xFrameLength;
        if (__builtin_fabsf(xFrame - MEC_C_xRefFrameLength) > MEC_C_xFrameEpsilon)
            xValue = (MTH_tdxReal)pow((double)xValue, (double)(MEC_C_xFrameRate * xFrame));
    }
    return xValue;
}

/* 0x159de0 : début de trame : la matrice courante devient la précédente (acteur incliné : les deux sont
 * d'abord sauvegardées dans les matrices du bloc complexe) */
void MEC_fn_vInitMatrix(DNM_stDynamics *p_stDyn)
{
    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagTilted) {
        R3_MemMove(&p_stDyn->m_stComplexMatrix2, &p_stDyn->m_stPreviousMatrix, sizeof(MAT_tdstTransformation));
        R3_MemMove(&p_stDyn->m_stComplexMatrix1, &p_stDyn->m_stCurrentMatrix, sizeof(MAT_tdstTransformation));
    }
    R3_MemMove(&p_stDyn->m_stPreviousMatrix, &p_stDyn->m_stCurrentMatrix, sizeof(MAT_tdstTransformation));
}

#define DNM_C_ulEndFlagActorMatrixImposed 0x01000000u /* matrice de l'acteur imposée (supposé) */

/* 0x14be10 : la matrice globale du super-objet devient la matrice courante et précédente de sa dynamique
 * (et celles du bloc complexe si l'acteur est incliné) ; vitesse précédente nulle */
void MEC_fn_vImposeActorMatrix(HIE_tdstSuperObject *hSO)
{
    DNM_stDynamics *p_stDyn = fn_p_stDynamGetDynamicsSO(hSO);
    MAT_tdstTransformation *p_stMatrix;

    if (p_stDyn == NULL)
        return;
    p_stMatrix = (MAT_tdstTransformation *)hSO->hGlobalMatrix;
    R3_MemMove(&p_stDyn->m_stCurrentMatrix, p_stMatrix, sizeof(MAT_tdstTransformation));
    R3_MemMove(&p_stDyn->m_stPreviousMatrix, p_stMatrix, sizeof(MAT_tdstTransformation));
    p_stDyn->m_stPreviousSpeed = (MTH3D_tdstVector){ 0.0f, 0.0f, 0.0f };
    p_stDyn->ulEndFlags |= DNM_C_ulEndFlagActorMatrixImposed;
    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagTilted) {
        R3_MemMove(&p_stDyn->m_stComplexMatrix1, p_stMatrix, sizeof(MAT_tdstTransformation));
        R3_MemMove(&p_stDyn->m_stComplexMatrix2, p_stMatrix, sizeof(MAT_tdstTransformation));
    }
}

#define MEC_C_xCallUnit 0.699999988079071f   /* longueur de référence d'un appel (supposé) */
#define MEC_C_xCallMinMove 0.5f              /* déplacement à partir duquel un second appel est fait (supposé) */
#define MEC_C_lCallMaxFrames 4               /* au-delà de 4 trames de durée : second appel possible */
#define MEC_C_ulCustomBitSubdivide 0x80000000u /* bit personnalisé : découpage selon la longueur (supposé) */

/* 0x14b7b0 : vitesse angulaire absolue du compte rendu (personnage incliné qui a un compte rendu) : angle
 * signé (autour de Z) entre le vecteur J de la matrice précédente et l'axe mémorisé ; l'axe devient Z */
void MEC_fn_vUpdateSpeed(HIE_tdstSuperObject *hSO)
{
    tdstDynam *p_stDynam = M_hEngineObject(hSO)->h_Dynam;
    DNM_stDynamics *p_stDyn;
    DNM_tdstMove *p_stSpeed;
    MTH3D_tdstVector stJ, stAxis;
    MTH_tdxReal xCos, xSin, xClamped, xAngle;

    if (p_stDynam == NULL)
        return;
    p_stDyn = fn_p_stDynamGetDynamics(p_stDynam);
    if (!(p_stDyn->ulEndFlags & DNM_C_ulEndFlagTilted) || !(p_stDyn->ulEndFlags & DNM_C_ulEndFlagReportCharacter))
        return;
    MAT_fn_vGetRotationVectorBaseJ(&p_stDyn->m_stPreviousMatrix, &stJ);
    p_stSpeed = &p_stDyn->m_pstReport->m_stAbsoluteCurrSpeed;
    R3_CopyWord(&stAxis.xX, &p_stSpeed->m_stAxis.xX);
    R3_CopyWord(&stAxis.xY, &p_stSpeed->m_stAxis.xY);
    R3_CopyWord(&stAxis.xZ, &p_stSpeed->m_stAxis.xZ);
    xCos = R3_FMA(stAxis.xZ, stJ.xZ, R3_FMA(stAxis.xX, stJ.xX, stAxis.xY * stJ.xY));
    xSin = R3_FMS(stAxis.xX, stJ.xY, stAxis.xY * stJ.xX);
    /* cosinus borné à [-1, 1] */
    xClamped = (xCos > MEC_C_xMinusOne) ? xCos : MEC_C_xMinusOne;
    if (!(xClamped < MEC_C_xOne))
        xCos = MEC_C_xOne;
    else if (!(xCos > MEC_C_xMinusOne))
        xCos = MEC_C_xMinusOne;
    if (xSin > MEC_C_xZero)
        xAngle = (MTH_tdxReal)acos((double)xCos);
    else
        xAngle = -(MTH_tdxReal)acos((double)xCos);
    p_stSpeed->m_xAngle = xAngle;
    p_stSpeed->m_stAxis = (MTH3D_tdstVector){ MEC_C_xZero, MEC_C_xZero, MEC_C_xOne };
}

/* Longueur du déplacement de la trame (translation courante - précédente) */
static MTH_tdxReal MEC_fn_xFrameMoveLength(MTH_tdxReal xDX, MTH_tdxReal xDY, MTH_tdxReal xDZ)
{
    return (MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY)));
}

/* 0x14d8a0 : nombre d'appels de la mécanique pour la trame (supposé). Bit personnalisé posé : 1 + xRate ×
 * longueur du déplacement / 0,7 (tronqué) ; sinon 1, ou 2 si la durée dépasse 4 trames et que le déplacement
 * dépasse 0,5. */
ubiS32 MEC_fn_lComputeCall(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MTH_tdxReal xDT, MTH_tdxReal xRate)
{
    MTH4D_tdstVector *p_stCur = &p_stDyn->m_stCurrentMatrix.stTransformMatrix.stCol_3;
    MTH4D_tdstVector *p_stPrev = &p_stDyn->m_stPreviousMatrix.stTransformMatrix.stCol_3;
    MTH_tdxReal xDX = p_stCur->xX - p_stPrev->xX;
    MTH_tdxReal xDY = p_stCur->xY - p_stPrev->xY;
    MTH_tdxReal xDZ = p_stCur->xZ - p_stPrev->xZ;
    ubiS32 lNbCall;

    if ((fn_ulStandardGameGetCustomBitsSO(hSO) & MEC_C_ulCustomBitSubdivide) == MEC_C_ulCustomBitSubdivide) {
        MTH_tdxReal xRatio = MEC_fn_xFrameMoveLength(xDX, xDY, xDZ) / MEC_C_xCallUnit;

        return R3_FloatToS32(R3_FMA(xRate, xRatio, MEC_C_xOne));
    }
    lNbCall = 1;
    if (R3_FloatToS32((MTH_tdxReal)ceil((double)(xDT / GAM_g_stEngineStructure.xFrameLength))) > MEC_C_lCallMaxFrames
        && MEC_fn_xFrameMoveLength(xDX, xDY, xDZ) > MEC_C_xCallMinMove)
        lNbCall = 2;
    return lNbCall;
}

/* Translation imposée à une transformation (une identité devient une translation), W = 1 */
static void MEC_fn_vSetMatrixTranslation(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stTranslation)
{
    if (p_stT->eType == MAT_C_ucIdentityMatrix)
        p_stT->eType = MAT_C_ucTranslation;
    R3_CopyWord(&p_stT->stTransformMatrix.stCol_3.xX, &p_stTranslation->xX);
    R3_CopyWord(&p_stT->stTransformMatrix.stCol_3.xY, &p_stTranslation->xY);
    R3_CopyWord(&p_stT->stTransformMatrix.stCol_3.xZ, &p_stTranslation->xZ);
    p_stT->stTransformMatrix.stCol_3.xW = MEC_C_xOne;
}

/* 0x14bf20 : place l'acteur en *p_stTranslation. Mécanique verrouillée : matrice globale seule ; sinon
 * matrices courante et précédente (et celles du bloc complexe), la courante recopiée dans la globale. Puis
 * matrice relative recalculée, vitesses et translations additionnelles remises à zéro. */
void MEC_vInitTranslation(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stTranslation)
{
    MAT_tdstTransformation *p_stGlobal;

    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagMechanicsLocked) {
        MEC_fn_vSetMatrixTranslation((MAT_tdstTransformation *)hSO->hGlobalMatrix, p_stTranslation);
    } else {
        p_stGlobal = (MAT_tdstTransformation *)hSO->hGlobalMatrix;
        MEC_fn_vSetMatrixTranslation(&p_stDyn->m_stCurrentMatrix, p_stTranslation);
        MEC_fn_vSetMatrixTranslation(&p_stDyn->m_stPreviousMatrix, p_stTranslation);
        R3_MemMove(p_stGlobal, &p_stDyn->m_stCurrentMatrix, sizeof(MAT_tdstTransformation));
        if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagTilted) {
            MEC_fn_vSetMatrixTranslation(&p_stDyn->m_stComplexMatrix1, p_stTranslation);
            MEC_fn_vSetMatrixTranslation(&p_stDyn->m_stComplexMatrix2, p_stTranslation);
        }
    }
    HIE_fn_vComputeNewRelativeMatrix(hSO);
    p_stDyn->m_stPreviousSpeed = (MTH3D_tdstVector){ MEC_C_xZero, MEC_C_xZero, MEC_C_xZero };
    p_stDyn->m_stAddTranslation = (MTH3D_tdstVector){ MEC_C_xZero, MEC_C_xZero, MEC_C_xZero };
    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagOnGround)
        p_stDyn->m_stInertiaTranslation = (MTH3D_tdstVector){ MEC_C_xZero, MEC_C_xZero, MEC_C_xZero };
}

#define DNM_C_ulFlagTurnPositive 0x00000008u /* rotation directe autour de Z (sinon autour de -Z) (supposé) */

/* Translation remise (une identité devient une translation), W = 1 */
static void MEC_fn_vRestoreTranslation(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stSaved)
{
    if (p_stT->eType == MAT_C_ucIdentityMatrix)
        p_stT->eType = MAT_C_ucTranslation;
    R3_CopyWord(&p_stT->stTransformMatrix.stCol_3.xX, &p_stSaved->xX);
    R3_CopyWord(&p_stT->stTransformMatrix.stCol_3.xY, &p_stSaved->xY);
    R3_CopyWord(&p_stT->stTransformMatrix.stCol_3.xZ, &p_stSaved->xZ);
    p_stT->stTransformMatrix.stCol_3.xW = MEC_C_xOne;
}

/* 0x14bc20 : fait tourner la matrice courante de l'acteur de xAngle autour de l'axe vertical, sur place
 * (translation gardée). Rien si la mécanique est verrouillée ou l'angle nul. */
void MEC_vTurnAroundZAxis(DNM_stDynamics *p_stDyn, MTH_tdxReal xAngle)
{
    MAT_tdstTransformation *p_stCurrent = &p_stDyn->m_stCurrentMatrix;
    MAT_tdstTransformation stRotation;
    MTH3D_tdstVector stTranslation, stI, stJ, stK, stAxis;
    MTH_tdxReal xCos, xSin;

    if ((p_stDyn->ulEndFlags & DNM_C_ulEndFlagMechanicsLocked) || xAngle == MEC_C_xZero)
        return;
    if (p_stDyn->ulFlags & DNM_C_ulFlagTurnPositive) {
        xCos = (MTH_tdxReal)cos((double)xAngle);
        xSin = (MTH_tdxReal)sin((double)xAngle);
        R3_CopyWord(&stTranslation.xX, &p_stCurrent->stTransformMatrix.stCol_3.xX);
        R3_CopyWord(&stTranslation.xY, &p_stCurrent->stTransformMatrix.stCol_3.xY);
        R3_CopyWord(&stTranslation.xZ, &p_stCurrent->stTransformMatrix.stCol_3.xZ);
        MAT_fn_vSetIdentity(&stRotation);
        stI = (MTH3D_tdstVector){ xCos, xSin, MEC_C_xZero };
        stJ = (MTH3D_tdstVector){ -xSin, xCos, MEC_C_xZero };
        stK = (MTH3D_tdstVector){ MEC_C_xZero, MEC_C_xZero, MEC_C_xOne };
        MAT_fn_vSetRotationVectors(&stRotation, &stI, &stJ, &stK);
        MAT_fn_vCompose(p_stCurrent, &stRotation, p_stCurrent);
    } else {
        R3_CopyWord(&stTranslation.xX, &p_stCurrent->stTransformMatrix.stCol_3.xX);
        R3_CopyWord(&stTranslation.xY, &p_stCurrent->stTransformMatrix.stCol_3.xY);
        R3_CopyWord(&stTranslation.xZ, &p_stCurrent->stTransformMatrix.stCol_3.xZ);
        stAxis = (MTH3D_tdstVector){ MEC_C_xZero, MEC_C_xZero, MEC_C_xMinusOne };
        MAT_fn_vRotateAroundAxis(p_stCurrent, &stAxis, xAngle);
    }
    MEC_fn_vRestoreTranslation(p_stCurrent, &stTranslation);
}

/* Bits de MEC_g_stCollideState.ulFlags et de m_ulCurrSurfaceState du compte rendu (noms supposés) */
#define MEC_C_ulCollideStateGround 0x00000001u
#define MEC_C_ulCollideStateWall 0x00000004u
#define MEC_C_ulCollideStateCeil 0x00000010u
#define MEC_C_ulCollideStateWater 0x00000040u

/* Obstacle du compte rendu := début de l'obstacle de collision (40 octets) */
static void MEC_fn_vReportObstacle(DNM_tdstObstacle *p_stDst, DNM_stMecObstacle *p_stSrc)
{
    R3_MemMove(p_stDst, p_stSrc, sizeof(DNM_tdstObstacle));
}

/* 0x154f10 : recopie les obstacles trouvés par la collision dans le compte rendu de l'acteur (s'il en a un),
 * avec les bits d'état de surface correspondants */
void MEC_fn_vFillCollisionReport(DNM_stDynamics *p_stDyn)
{
    MEC_tdstCollideState *p_stState = &MEC_g_stCollideState;
    DNM_tdstReport *p_stReport;

    if (!(p_stDyn->ulEndFlags & DNM_C_ulEndFlagReportCharacter) || p_stState->ulFlags == 0)
        return;
    p_stReport = p_stDyn->m_pstReport;
    MEC_fn_vReportObstacle(&p_stReport->m_stObstacle, &p_stState->stLastObstacle);
    if (p_stState->ulFlags & MEC_C_ulCollideStateObstacle) {
        p_stReport->m_ulCurrSurfaceState |= MEC_C_ulCollideStateObstacle;
        MEC_fn_vReportObstacle(&p_stReport->m_stCharacter, &p_stState->stObstacle);
    }
    if (p_stState->ulFlags & MEC_C_ulCollideStateWater) {
        p_stReport->m_ulCurrSurfaceState |= MEC_C_ulCollideStateWater;
        MEC_fn_vReportObstacle(&p_stReport->m_stWater, &p_stState->stWater);
    }
    if (p_stState->ulFlags & MEC_C_ulCollideStateGround) {
        p_stReport->m_ulCurrSurfaceState |= MEC_C_ulCollideStateGround;
        MEC_fn_vReportObstacle(&p_stReport->m_stGround, &p_stState->stGround);
    }
    if (p_stState->ulFlags & MEC_C_ulCollideStateWall) {
        p_stReport->m_ulCurrSurfaceState |= MEC_C_ulCollideStateWall;
        MEC_fn_vReportObstacle(&p_stReport->m_stWall, &p_stState->stWall);
    }
    if (p_stState->ulFlags & MEC_C_ulCollideStateCeil) {
        p_stReport->m_ulCurrSurfaceState |= MEC_C_ulCollideStateCeil;
        MEC_fn_vReportObstacle(&p_stReport->m_stCeil, &p_stState->stCeil);
    }
}

#define MEC_C_xMoveEpsilon 0.0010000000474974513f

/* 0x1598a0 : le déplacement de la trame (translation courante - précédente) est ramené, dans sa direction,
 * à la projection de la vitesse précédente × xDT (direction nulle si le déplacement est quasi nul) */
void MEC_fn_vAdjustSpeed(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT)
{
    MTH4D_tdstVector *p_stCur = &p_stDyn->m_stCurrentMatrix.stTransformMatrix.stCol_3;
    MTH4D_tdstVector *p_stPrev = &p_stDyn->m_stPreviousMatrix.stTransformMatrix.stCol_3;
    MTH3D_tdstVector *p_stSpeed = &p_stDyn->m_stPreviousSpeed;
    MTH_tdxReal xDX = p_stCur->xX - p_stPrev->xX;
    MTH_tdxReal xDY = p_stCur->xY - p_stPrev->xY;
    MTH_tdxReal xDZ = p_stCur->xZ - p_stPrev->xZ;
    MTH_tdxReal xInv, xK;
    MTH3D_tdstVector stNew;

    if (__builtin_fabsf(xDX) < MEC_C_xMoveEpsilon && __builtin_fabsf(xDY) < MEC_C_xMoveEpsilon
        && __builtin_fabsf(xDZ) < MEC_C_xMoveEpsilon) {
        xDX = xDY = xDZ = MEC_C_xZero;
    } else {
        xInv = MEC_C_xOne / (MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY)));
        xDX = xDX * xInv;
        xDY = xDY * xInv;
        xDZ = xDZ * xInv;
    }
    xK = R3_FMA(xDZ, p_stSpeed->xZ, R3_FMA(xDX, p_stSpeed->xX, xDY * p_stSpeed->xY)) * xDT;
    xDX = xDX * xK;
    xDY = xDY * xK;
    xDZ = xDZ * xK;
    stNew.xX = p_stPrev->xX + xDX;
    stNew.xY = p_stPrev->xY + xDY;
    stNew.xZ = p_stPrev->xZ + xDZ;
    MEC_fn_vRestoreTranslation(&p_stDyn->m_stCurrentMatrix, &stNew);
}
