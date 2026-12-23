/*
 * mec.c — module MEC : mécanique des acteurs (fonctions feuilles) : vitesses, translations, limites de
 * position, lien à une plate-forme, et tri des obstacles trouvés par la collision (un obstacle écarté prend
 * le type DNM_C_xObsDeleted).
 *
 * Classement d'une normale selon sa composante Z et le cosinus de la pente limite (m_xCosSlope, relu à chaque
 * test comme dans l'original) : sol si Nz >= cos, plafond si Nz <= -cos, mur entre les deux. L'opposé de cos
 * est obtenu en inversant le bit de signe (l'original passe par la mémoire).
 *
 * EN: mec.c — MEC module: actor mechanics (leaf functions): speeds, translations, position
 * limits, link to a platform, and sorting of the obstacles found by collision (a discarded obstacle takes
 * the type DNM_C_xObsDeleted).
 *
 * Classification of a normal by its Z component and the cosine of the limit slope (m_xCosSlope, reread at
 * each test as in the original): ground if Nz >= cos, ceiling if Nz <= -cos, wall in between. The negation
 * of cos is obtained by flipping the sign bit (the original goes through memory).
 */
#include "mec.h"
#include "../platform/r3_port.h"
#include "../gam/gam_engine_struct.h"
#include "../gam/gam_object.h"
#include "../dnm/dnm.h"

/* Fonctions et globales d'autres modules (déclarées ici et non dans l'en-tête partagé)
 * EN: Functions and globals of other modules (declared here and not in the shared header) */
void MAT_fn_vInitTransformationAndType(MAT_tdstTransformation *p_stT, ubiS32 eType, MTH3D_tdstVector *p_stI,
                                       MTH3D_tdstVector *p_stJ, MTH3D_tdstVector *p_stK,
                                       MTH3D_tdstVector *p_stTranslation);
ubiU8 fn_ucCollSetGetCollComputeFrequencySO(HIE_tdstSuperObject *hCharacter);
extern DNM_stMecObstacle *CAM_g_d_stCollisionObstacles;
ACP_tdxBool GAM_fn_bIsMovedOne(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stPosition);
void MAT_fn_vGetRotationVectors(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stX, MTH3D_tdstVector *p_stY,
                                MTH3D_tdstVector *p_stZ);
void COL_fn_vResetNbCollidedEdges(void);
ubiS32 COL_lHaveITakeSThgIntoTheMug(DNM_stMecObstacle *a_stObstacles, HIE_tdstSuperObject *hCharacter,
                                    MAT_tdstTransformation *p_stT1, MAT_tdstTransformation *p_stT0);
int COL_fn_iNbCollidedEdges(void);
void COL_fn_vGetCollidedEgde(int lIndex, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, int *p_lInfo);
ubiU8 fn_bIsOneEdgeInCommon(int lIndex1, int lIndex2);
ubiU8 fn_bIsTheSameCollidedEdge(int lIndex, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, int *p_lInfo);
void MEC_fn_vCollideBaseMechanic(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, ubiS32 lNbObs,
                                 DNM_stMecObstacle *a_stObs, MTH_tdxReal xDT);

#define MEC_C_xZero 0.0f
#define MEC_C_xOne 1.0f
#define MEC_C_xMinusOne -1.0f
#define MEC_C_xNullTranslation 0.0010000000474974513f   /* translation considérée nulle en dessous
                                                         * EN: translation considered zero below this */
#define MEC_C_xHangingTolerance 0.004999999888241291f   /* 0.005 */
#define MEC_C_xMaxStepHeight 0.30000001192092896f       /* 0.3 : hauteur maximale d'une marche
                                                         * EN: 0.3: maximum height of a step */
#define MEC_C_xCeilFacingGround 0.699999988079071f      /* 0.7 */
#define MEC_C_xHuge 0x1.fffff0p+127f                    /* 3.402822e38 (0x7f7ffff8), « +infini » de départ
                                                         * EN: 3.402822e38 (0x7f7ffff8), initial "+infinity" */

/* -x par le bit de signe | EN: -x by the sign bit */
static inline MTH_tdxReal MEC_M_xNeg(MTH_tdxReal x)
{
    return R3_BitsFloat(R3_FloatBits(x) ^ 0x80000000u);
}

/* |x| par le bit de signe | EN: |x| via the sign bit */
static inline MTH_tdxReal MEC_M_xAbs(MTH_tdxReal x)
{
    return R3_BitsFloat(R3_FloatBits(x) & 0x7FFFFFFFu);
}

/* x vaut-il ±0 ? (test sur les bits) | EN: is x ±0? (test on the bits) */
static inline ACP_tdxBool MEC_M_bIsZero(MTH_tdxReal x)
{
    return (R3_FloatBits(x) & 0x7FFFFFFFu) == 0;
}

/* La normale (de composante Z xNz) est-elle celle d'un mur ?
 * EN: Is the normal (of Z component xNz) that of a wall? */
static inline ACP_tdxBool MEC_M_bIsWall(DNM_stDynamics *p_stDyn, MTH_tdxReal xNz)
{
    MTH_tdxReal xCos = p_stDyn->m_xCosSlope;

    return xNz > MEC_M_xNeg(xCos) && xNz < xCos;
}

/* Obstacle de type 7 ou 8 ; test sur 16 bits non signés, comme l'original
 * EN: Obstacle of type 7 or 8; test on unsigned 16 bits, like the original */
static inline ACP_tdxBool MEC_M_bIsType7Or8(ubiS16 xType)
{
    return (ubiU16)(xType - DNM_C_xObsType7) <= 1;
}

/* Le matériau de collision porte-t-il tous les bits xBits ? (faux si le matériau est invalide)
 * EN: Does the collision material carry all the bits xBits? (false if the material is invalid) */
static inline ACP_tdxBool MEC_M_bCollideMaterialHas(GMT_tdstCollideMaterial *hCollideMat, GMT_tdxMask xBits)
{
    return hCollideMat != GMT_C_InvalidCollideMaterial && (hCollideMat->xIdentifier & xBits) == xBits;
}

/* Conversion en entier par troncature, avec la saturation du PowerPC (fctiwz)
 * EN: Conversion to integer by truncation, with the PowerPC saturation (fctiwz) */
#define MEC_M_lTruncate(x) R3_FloatToS32(x)

/* Une transformation identité devient une translation (avant d'en écrire la translation)
 * EN: An identity transform becomes a translation (before its translation is written) */
static inline void MEC_M_IdentityBecomesTranslation(MAT_tdstTransformation *p_stT)
{
    if (p_stT->eType == MAT_C_ucIdentityMatrix)
        p_stT->eType = MAT_C_ucTranslation;
}

#define MEC_M_Translation(p_stT) ((p_stT)->stTransformMatrix.stCol_3)

/* 0x15b6d0 : l'obstacle est-il un plafond ? | EN: is the obstacle a ceiling? */
ACP_tdxBool MEC_fn_bCeilObstacle(DNM_stDynamics *p_stDyn, DNM_stMecObstacle *p_stObs)
{
    MTH_tdxReal xCos = p_stDyn->m_xCosSlope;

    return p_stObs->m_stNorm.xZ < MEC_M_xNeg(xCos);
}

/* 0x159f50 : détection d'une marche dans la liste des obstacles. Parcourt les obstacles : un mur qui touche au
 * même point que l'obstacle de référence et fait face à la direction du déplacement arme la détection ; un sol
 * situé moins de 0,3 plus haut que la référence (à un autre point), rencontré après la référence elle-même,
 * la confirme. Seulement pour une référence de type 7 ou 8.
 * EN: detection of a step in the obstacle list. Goes through the obstacles: a wall that touches at the
 * same point as the reference obstacle and faces the movement direction arms the detection; a ground
 * located less than 0.3 higher than the reference (at another point), met after the reference itself,
 * confirms it. Only for a reference of type 7 or 8. */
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

/* 0x15b750 : la normale est-elle celle d'un sol ? (vrai aussi pour une composante NaN)
 * EN: is the normal that of a ground? (also true for a NaN component) */
ACP_tdxBool MEC_fn_bGroundNormal(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stNormal)
{
    return !(p_stNormal->xZ < p_stDyn->m_xCosSlope);
}

/* 0x1585b0 : l'acteur est-il immobile ? Vitesse précédente nulle, aucun mouvement imposé, et pas posé sur une
 * plate-forme. Les tests sont faits dans l'ordre de l'original (les lectures s'arrêtent au premier échec).
 * EN: is the actor motionless? Zero previous speed, no imposed movement, and not resting on a
 * platform. The tests are done in the original's order (reads stop at the first failure). */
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

/* 0x15b7c0 : la normale est-elle celle d'un mur ? | EN: is the normal that of a wall? */
ACP_tdxBool MEC_fn_bWallNormal(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stNormal)
{
    MTH_tdxReal xCos = p_stDyn->m_xCosSlope;
    MTH_tdxReal xNz = p_stNormal->xZ;

    return xNz > MEC_M_xNeg(xCos) && xNz < xCos;
}

/* 0x1589c0 : premier acteur en remontant la hiérarchie depuis hSO (lui compris) ; NULL s'il n'y en a pas
 * EN: first actor going up the hierarchy from hSO (itself included); NULL if there is none */
HIE_tdstSuperObject *MEC_fn_hGetFatherActor(HIE_tdstSuperObject *hSO)
{
    while (hSO->ulTypeOfLinkedObject != HIE_C_ulActor) {
        hSO = hSO->hFather;
        if (hSO == NULL)
            return NULL;
    }
    return hSO;
}

/* 0x1565c0 : ajoute la translation additionnelle à la position courante
 * EN: adds the additional translation to the current position */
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

/* 0x159a80 : applique l'échelle de l'acteur au vecteur, composante par composante
 * EN: applies the actor's scale to the vector, component by component */
void MEC_fn_vAdjustScaleVector(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stVector)
{
    p_stVector->xX = p_stVector->xX * p_stDyn->m_stScale.xX;
    p_stVector->xY = p_stVector->xY * p_stDyn->m_stScale.xY;
    p_stVector->xZ = p_stVector->xZ * p_stDyn->m_stScale.xZ;
}

/* 0x158760 : translation d'inertie = déplacement dû au courant (atténué par le glissement précédent si la
 * priorité du courant n'est pas 1) + translation additionnelle
 * EN: inertia translation = movement due to the current (attenuated by the previous slide if the
 * current's priority is not 1) + additional translation */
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

/* 0x159eb0 : vitesse = (position courante - position précédente) / durée
 * EN: speed = (current position - previous position) / duration */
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
 * Le résultat est écrit puis relu (la destination peut recouvrir la mécanique).
 * EN: movement due to the current during xDT, attenuated by the previous slide if bSlide.
 * The result is written then reread (the destination may overlap the mechanics). */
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
 * monte, plafonds, et murs orientés dans le sens du déplacement
 * EN: discards back faces: obstacles whose material is one-sided "Gi" and whose normal
 * goes up, ceilings, and walls facing the movement direction */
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
            /* produit scalaire avec (0, 0, 1) : l'original le calcule en entier (produits par 0 et 1 compris)
             * EN: dot product with (0, 0, 1): the original computes it in full (products by 0 and 1 included) */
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
 * plate-forme s'il y en a).
 * EN: for a hanging actor, keeps only the possible holds. First looks for the lowest ground;
 * then discards the grounds, obstacles of type 7 or 8, those with m_xRate > 1, and those that are not
 * above the plane of this ground (or, without ground, not higher than the hanging limit, relative to the
 * platform if there is one). */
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
            /* hauteur de l'obstacle au-dessus du plan du sol | EN: height of the obstacle above the ground plane */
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

/* 0x158d00 : écarte les sols dont le matériau propre ne collisionne pas au sol
 * EN: discards the grounds whose own material does not collide as ground */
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

/* 0x158a30 : écarte les obstacles dont la translation est nulle (moins de 0,001 sur chaque axe)
 * EN: discards obstacles whose translation is zero (less than 0.001 on each axis) */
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
 * tournés vers le sol p_stGround (cosinus >= 0,7)
 * EN: actor on the ground: discards walls facing the movement direction or located in front of the previous
 * position (contact point moved back by the zone radius along the ground normal), and ceilings
 * turned toward ground p_stGround (cosine >= 0.7) */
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
 * aussi haut que p_stGround, à défaut p_stGround lui-même ; la normale est toujours celle de p_stGround.
 * EN: discards walls located under the ground. The reference point is the first ground of type 7 or 8 at most
 * as high as p_stGround, failing that p_stGround itself; the normal is always that of p_stGround. */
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
     * que le compilateur la garde : l'original la fait toujours, faute mémoire comprise)
     * EN: reference point copied by its bits before the loop, even if the list is empty (volatile read so
     * that the compiler keeps it: the original always does it, memory fault included) */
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
 * initialisé qu'une fois pour toute la liste ; dès qu'un tel voisin a été trouvé, plus aucun mur n'est écarté.
 * EN: discards type 8 walls (unless marked to be kept) that have no other wall of type 7 or 8 at the
 * same contact point (within 0.001). Flaw of the original preserved: the "to discard" indicator is
 * initialized only once for the whole list; as soon as such a neighbor has been found, no more walls are
 * discarded. */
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

/* 0x157430 : chute libre sur Z pendant xDT : z = z précédent + (vz précédente - g xDT) xDT
 * EN: free fall on Z during xDT: z = previous z + (previous vz - g xDT) xDT */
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
 * position précédente = courante - lNbFrame × (courante - précédente), vitesse précédente × lNbFrame.
 * EN: return to normal pace after a slowdown of lNbFrame frames (inverse of MEC_fn_vSlowMode):
 * previous position = current - lNbFrame × (current - previous), previous speed × lNbFrame. */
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

/* fsel du PowerPC : (xTest >= 0) ? xIfPositive : xElse (xElse si xTest est NaN)
 * EN: PowerPC fsel: (xTest >= 0) ? xIfPositive : xElse (xElse if xTest is NaN) */
static inline MTH_tdxReal MEC_M_xSelect(MTH_tdxReal xTest, MTH_tdxReal xIfPositive, MTH_tdxReal xElse)
{
    return xTest >= 0.0f ? xIfPositive : xElse;
}

/* Un axe de MEC_fn_vPositionLimit : si la limite a été franchie pendant l'image (min <= limite < max entre
 * positions précédente et courante), la position courante prend la valeur *p_xLimitPosition.
 * EN: One axis of MEC_fn_vPositionLimit: if the limit was crossed during the frame (min <= limit < max between
 * previous and current positions), the current position takes the value *p_xLimitPosition. */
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
 * la valeur donnée dans p_stLimitPosition
 * EN: per-axis position limits (if enabled): an axis that crossed its limit during the frame takes
 * the value given in p_stLimitPosition */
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

/* 0x1597c0 : arrondit chaque composante à un multiple de xStep (troncature vers 0)
 * EN: rounds each component to a multiple of xStep (truncation toward 0) */
void MEC_fn_vRoundVector(MTH3D_tdstVector *p_stVector, MTH_tdxReal xStep)
{
    p_stVector->xX = (MTH_tdxReal)MEC_M_lTruncate(p_stVector->xX / xStep) * xStep;
    p_stVector->xY = (MTH_tdxReal)MEC_M_lTruncate(p_stVector->xY / xStep) * xStep;
    p_stVector->xZ = (MTH_tdxReal)MEC_M_lTruncate(p_stVector->xZ / xStep) * xStep;
}

/* 0x157ce0 : attache le super-objet de l'acteur à la plate-forme (retiré de sa hiérarchie, ajouté comme dernier
 * fils de la plate-forme), sauf si l'acteur l'interdit. Isolement identique à HIE_fn_vIsolate ; l'original le
 * fait une seconde fois, sans effet (liens déjà nuls), non reproduit.
 * EN: attaches the actor's superobject to the platform (removed from its hierarchy, added as last
 * child of the platform), unless the actor forbids it. Isolation identical to HIE_fn_vIsolate; the original
 * does it a second time, with no effect (links already null), not reproduced. */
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
 * et la vitesse précédente est divisée d'autant
 * EN: slowdown over lNbFrame frames: the current position advances only by 1/lNbFrame of the movement,
 * and the previous speed is divided accordingly */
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
 * avec p_stTranslation relu (il peut recouvrir la mécanique).
 * EN: recenters the frame: the integer part of the previous position is returned in
 * p_stTranslation and subtracted from the current and previous positions. The previous position is
 * corrected
 * with p_stTranslation reread (it may overlap the mechanics). */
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
 * coefficient, sinon 0
 * EN: rebound coefficient: the actor's if there is an obstacle and the actor has its own
 * coefficient, otherwise 0 */
MTH_tdxReal MEC_fn_xGetRebound(DNM_stDynamics *p_stDyn, DNM_stMecObstacle *p_stObs)
{
    if (p_stObs != NULL && (p_stDyn->ulFlags & DNM_C_ulFlagOwnSlideAndRebound))
        return p_stDyn->m_xRebound;
    return MEC_C_xZero;
}

/* 0x15b520 : coefficient de glissement, même règle que MEC_fn_xGetRebound
 * EN: slide coefficient, same rule as MEC_fn_xGetRebound */
MTH_tdxReal MEC_fn_xGetSlide(DNM_stDynamics *p_stDyn, DNM_stMecObstacle *p_stObs)
{
    if (p_stObs != NULL && (p_stDyn->ulFlags & DNM_C_ulFlagOwnSlideAndRebound))
        return p_stDyn->m_xSlide;
    return MEC_C_xZero;
}

/* 0x14c300 : impose la matrice de rotation (trois colonnes I, J, K), sauf si la mécanique est verrouillée
 * EN: sets the rotation matrix (three columns I, J, K), unless the mechanics is locked */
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
 * Le drapeau est posé avant la lecture de la cible (elle peut recouvrir la mécanique).
 * EN: sets the position: additional translation = target - current position, speed cancelled.
 * The flag is set before the target is read (it may overlap the mechanics). */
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

/* ---- Fonctions avec appels (vague 2) ---- | EN: ---- Functions with calls (wave 2) ---- */

/* Bits personnalisés d'un acteur (fn_ulStandardGameGetCustomBitsSO) — noms supposés
 * EN: Custom bits of an actor (fn_ulStandardGameGetCustomBitsSO) — assumed names */
#define MEC_C_ulCustomBitMainActor 0x80000000u
#define MEC_C_ulCustomBitCanNotBeCrashed 0x00000040u

/* translation d'une transformation (colonne 3, vue comme un vecteur 3D)
 * EN: translation of a transform (column 3, seen as a 3D vector) */
#define MEC_M_p_stPos(p_stT) ((MTH3D_tdstVector *)&(p_stT)->stTransformMatrix.stCol_3)

/* 0x1586f0 : l'acteur est-il l'acteur principal ? (bit de poids fort de ses bits personnalisés)
 * EN: is the actor the main actor? (most significant bit of its custom bits) */
ACP_tdxBool MEC_fn_bMainActor(HIE_tdstSuperObject *hSO)
{
    return (fn_ulStandardGameGetCustomBitsSO(hSO) & MEC_C_ulCustomBitMainActor) != 0;
}

/* 0x158930 0x159b10 : décale la position courante | EN: shifts the current position */
void MEC_fn_vSetInitialFrameTranslation(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stTranslation)
{
    MAT_fn_vTranslate(&p_stDyn->m_stCurrentMatrix, p_stTranslation);
}

/* 0x156640 : applique la rotation imposée à la matrice courante
 * EN: applies the imposed rotation to the current matrix */
void MEC_fn_vImposeRotation(DNM_stDynamics *p_stDyn)
{
    MAT_fn_vSetRotationMatrix(&p_stDyn->m_stCurrentMatrix, &p_stDyn->m_stImposeRotationMatrix);
}

/* 0x157c30 : attache à la plate-forme, et interdit l'attache automatique
 * EN: attaches to the platform, and forbids automatic attachment */
void MEC_fn_vForcePlatformLink(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hPlatform)
{
    MEC_fn_vSetPlatformLink(p_stDyn, hSO, hPlatform);
    p_stDyn->ulFlags |= DNM_C_ulFlagNoPlatformLink;
}

/* 0x15b5a0 : la collision est nécessaire si l'acteur a bougé depuis l'image précédente
 * EN: collision is needed if the actor has moved since the previous frame */
ACP_tdxBool MEC_fn_bDynamicsNeedCollide(DNM_stDynamics *p_stDyn)
{
    return !MAT_fn_bAreEquivalent(&p_stDyn->m_stCurrentMatrix, &p_stDyn->m_stPreviousMatrix);
}

/* 0x157b90 : détache l'acteur de sa plate-forme et le remet dans le monde. Le test suit l'effacement du
 * drapeau : il est toujours vrai (comme dans l'original).
 * EN: detaches the actor from its platform and puts it back in the world. The test follows the clearing of the
 * flag: it is always true (as in the original). */
void MEC_fn_vFreePlatformLink(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO)
{
    p_stDyn->ulFlags &= ~DNM_C_ulFlagNoPlatformLink;
    if (!(p_stDyn->ulFlags & DNM_C_ulFlagNoPlatformLink)) {
        p_stDyn->m_hPlatform = NULL;
        fn_vReputCharacterSuperObjectAtTheWorld(hSO);
    }
}

/* 0x159d40 : renormalise la matrice et lui rend l'échelle de l'acteur
 * EN: renormalizes the matrix and gives it back the actor's scale */
void MEC_fn_vCorrectMatrix(DNM_stDynamics *p_stDyn, MAT_tdstTransformation *p_stT)
{
    MAT_fn_vNormalize(p_stT);
    MAT_fn_vSetScale(p_stT, &p_stDyn->m_stScale);
}

/* 0x15b620 : l'obstacle peut-il écraser l'acteur ? Il faut un super-objet ; on remonte à l'acteur père
 * (éventuellement aucun : NULL est alors passé tel quel) et on teste son bit « ne peut pas être écrasé ».
 * EN: can the obstacle crush the actor? A superobject is required; we go up to the parent actor
 * (possibly none: NULL is then passed as is) and test its "cannot be crushed" bit. */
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

/* 0x1566b0 : ajoute à la position courante le déplacement dû au courant pendant xDT
 * EN: adds to the current position the movement due to the current during xDT */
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
 * plate-forme hSO
 * EN: recomputes the absolute matrix of each child actor (with a base identity card) of
 * platform hSO */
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
 * courante avance encore de (courante - précédente)
 * EN: redoes the movement of the last frame: the previous position takes the current one, and the
 * current one advances again by (current - previous) */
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
 * position courante) ; annule l'inclinaison s'il y en a une. Rien si la mécanique est verrouillée.
 * EN: sets the rotation of p_stT, and the translation (as additional translation relative to the
 * current position); cancels the tilt if there is one. Nothing if the mechanics is locked. */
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
 * sous la position le long de l'axe K ; la position est ensuite rétablie
 * EN: cancels the tilt: rotation of -angle around Y, around the point located xTiltOrigin
 * below the position along axis K; the position is then restored */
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
 * de son côté (normale opposée, matériaux échangés)
 * EN: reports the impact to the touched actor (if it asks for this report): "character" obstacle seen
 * from its side (opposite normal, materials swapped) */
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
 * si l'un des deux est un acteur capable de l'écraser
 * EN: is the actor crushed? First ground and first ceiling among the retained obstacles: it is
 * if either is an actor capable of crushing it */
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

/* Le vecteur a-t-il une composante non nulle ? (test sur les bits, ±0 compté nul)
 * EN: Does the vector have a non-zero component? (test on the bits, ±0 counted as zero) */
static inline ACP_tdxBool MEC_M_bVectorNotNull(MTH3D_tdstVector *p_stV)
{
    return !MEC_M_bIsZero(p_stV->xX) || !MEC_M_bIsZero(p_stV->xY) || !MEC_M_bIsZero(p_stV->xZ);
}

/* Passage dans le repère local : p_stInv = inverse de p_stRef (recalculé si demandé), puis rotation
 * EN: Transformation into the local frame: p_stInv = inverse of p_stRef (recomputed if asked), then rotation */
static void MEC_fn_vToLocal(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stV, MAT_tdstTransformation *p_stRef,
                            MAT_tdstTransformation *p_stInv)
{
    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagComputeInverse) {
        MAT_fn_vInvert(p_stInv, p_stRef);
        p_stDyn->ulEndFlags &= ~DNM_C_ulEndFlagComputeInverse;
    }
    MAT_fn_vRotateVector(p_stV, p_stInv, p_stV);
}

/* La position courante devient précédente + déplacement (copie par mots, W = 1)
 * EN: The current position becomes previous + movement (word copy, W = 1) */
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
 * reçoit la vitesse × xDT (bAdd : s'y ajoute) ; puis retour au repère global.
 * EN: Per-axis speed (proposed, imposed or added): the frame's movement (current - previous) is
 * transformed into local frame p_stA (inverse in p_stB) unless the speed is absolute; each enabled axis
 * receives speed × xDT (bAdd: adds to it); then back to the global frame. */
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

/* 0x156760 : vitesse proposée | EN: proposed speed */
void MEC_fn_vProposeSpeed(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT, MAT_tdstTransformation *p_stA,
                          MAT_tdstTransformation *p_stB)
{
    MEC_fn_vApplySpeed(p_stDyn, xDT, p_stA, p_stB, &p_stDyn->m_stProposeSpeed, DNM_C_ulFlagProposeAbsolute,
                       DNM_C_ulFlagProposeX, DNM_C_ulFlagProposeY, DNM_C_ulFlagProposeZ, 0);
}

/* 0x156c60 : vitesse imposée | EN: imposed speed */
void MEC_fn_vImposeSpeed(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT, MAT_tdstTransformation *p_stA,
                         MAT_tdstTransformation *p_stB)
{
    MEC_fn_vApplySpeed(p_stDyn, xDT, p_stA, p_stB, &p_stDyn->m_stImposeSpeed, DNM_C_ulFlagImposeAbsolute,
                       DNM_C_ulFlagImposeX, DNM_C_ulFlagImposeY, DNM_C_ulFlagImposeZ, 0);
}

/* 0x1569d0 : vitesse ajoutée | EN: added speed */
void MEC_fn_vAddSpeed(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT, MAT_tdstTransformation *p_stA,
                      MAT_tdstTransformation *p_stB)
{
    MEC_fn_vApplySpeed(p_stDyn, xDT, p_stA, p_stB, &p_stDyn->m_stAddSpeed, DNM_C_ulFlagAddAbsolute,
                       DNM_C_ulFlagAddX, DNM_C_ulFlagAddY, DNM_C_ulFlagAddZ, 1);
}

/* Pas d'arrondi de l'inertie selon la fréquence d'images (1 / xDT) : interpolation entre 1e-6 (à 60 Hz)
 * et 1e-4 (à 200 Hz), sur un intervalle de 140
 * EN: Rounding step of inertia according to the frame rate (1 / xDT): interpolation between 1e-6 (at 60 Hz)
 * and 1e-4 (at 200 Hz), over an interval of 140 */
#define MEC_C_xInertiaStepLow 9.999999974752427e-07f
#define MEC_C_xInertiaStepHigh 9.999999747378752e-05f
#define MEC_C_xInertiaFreqLow 60.0f
#define MEC_C_xInertiaFreqHigh 200.0f
#define MEC_C_xInertiaFreqRange 140.0f

/* 0x1574c0 : inertie par axe dans le repère local p_stA (inverse p_stB) : déplacement =
 * fait + coeff × (inertiel - fait), où « inertiel » prolonge la vitesse précédente (moins la translation
 * d'inertie, sauf drapeau) ; arrondi, puis appliqué à partir de la position précédente.
 * EN: per-axis inertia in local frame p_stA (inverse p_stB): movement =
 * done + coeff × (inertial - done), where "inertial" extends the previous speed (minus the inertia
 * translation, unless flag); rounded, then applied from the previous position. */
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
 * × glissement précédent) si l'acteur glisse
 * EN: actor's inertia (inertia coefficients), then slide (slide coefficients
 * × previous slide) if the actor slides */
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

/* Signe de x : 0 pour ±0, sinon ±1 (sur les bits) | EN: Sign of x: 0 for ±0, otherwise ±1 (on the bits) */
static inline MTH_tdxReal MEC_M_xSign(MTH_tdxReal x)
{
    ubiU32 ulBits = R3_FloatBits(x);

    if ((ulBits & 0x7FFFFFFFu) == 0)
        return MEC_C_xZero;
    return R3_BitsFloat((ulBits & 0x80000000u) | 0x3F800000u);
}

/* 0x156170 : limite le déplacement de l'image, axe par axe dans le repère local p_stA (inverse p_stB), à la
 * vitesse maximale × xDT
 * EN: limits the frame's movement, axis by axis in local frame p_stA (inverse p_stB), to
 * maximum speed × xDT */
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
 * dépend du type de vitesse).
 * EN: Applies the actor's scale to a vector stored in the mechanics, if needed in the local frame
 * (p_stInv on the way in, p_stRef on the way back). The two frame flags are those of the original (only the
 * way in depends on the speed type). */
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
 * p_stB) puis aux vitesses imposée, proposée et ajoutée
 * EN: applies the actor's scale to the frame's movement (in local frame p_stA, inverse
 * p_stB) then to the imposed, proposed and added speeds */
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

/* n · v, fusions de l'original : n.z v.z + (n.x v.x + n.y v.y)
 * EN: n · v, fusions of the original: n.z v.z + (n.x v.x + n.y v.y) */
static inline MTH_tdxReal MEC_M_xDot(MTH3D_tdstVector *p_stN, MTH3D_tdstVector *p_stV)
{
    return R3_FMA(p_stN->xZ, p_stV->xZ, R3_FMA(p_stN->xX, p_stV->xX, p_stN->xY * p_stV->xY));
}

/* 0x159160 : acteur qui grimpe : écarte les faces dont la normale s'oppose à son axe J (à -0,9848 près pour
 * une face « grimpable » à une face, -0,95 sinon) et, pour les autres, celles qui regardent dans le sens du
 * déplacement p_stDirection
 * EN: climbing actor: discards the faces whose normal opposes its axis J (within -0.9848 for
 * a one-sided "climbable" face, -0.95 otherwise) and, for the others, those that look in the
 * movement direction p_stDirection */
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

/* Drapeau de MEC_g_stCollideState.ulFlags : un obstacle a été trouvé (supposé)
 * EN: Flag of MEC_g_stCollideState.ulFlags: an obstacle was found (assumed) */
#define MEC_C_ulCollideStateObstacle 0x00010000u

/* 0x157e90 : gestion de base des plates-formes (acteur à carte d'identité de base). Si la collision a trouvé
 * un obstacle (plafond, mur ou sol selon le mode de l'acteur) appartenant à un acteur plate-forme, l'acteur
 * s'y attache (en quittant l'éventuelle autre plate-forme) ; sans obstacle, il quitte sa plate-forme.
 * Renvoie vrai si le lien a changé.
 * EN: basic platform handling (actor with a base identity card). If collision found
 * an obstacle (ceiling, wall or ground according to the actor's mode) belonging to a platform actor, the
 * actor attaches to it (leaving any other platform); without an obstacle, it leaves its platform.
 * Returns true if the link has changed. */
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
    /* pas (ou plus) de plate-forme sous l'acteur | EN: no (or no more) platform under the actor */
    if (p_stDyn->m_hPlatform == NULL)
        return 0;
    if (!(p_stDyn->ulFlags & DNM_C_ulFlagNoPlatformLink)) {
        p_stDyn->m_hPlatform = NULL;
        fn_vReputCharacterSuperObjectAtTheWorld(hSO);
    }
    return 1;
}

/* ---- vague 4 ---- | EN: ---- wave 4 ---- */

#define MEC_C_xMinScale 0.0f                     /* borne inférieure du coefficient
                                                  * EN: lower bound of the coefficient */
#define MEC_C_xRefFrameLength 0.01666666753590107f /* durée de trame de référence : 1/60 s
                                                    * EN: reference frame duration: 1/60 s */
#define MEC_C_xFrameRate 60.0f
#define MEC_C_xFrameEpsilon 0.0010000000474974513f

/* 0x1596f0 : coefficient (supposé : d'inertie) ramené dans [borne, 1] par 1 - (1 - x)⁴ s'il est inférieur à 1 ;
 * avec bFrameRate, et si la durée de trame diffère de 1/60 s, élevé à la puissance 60 × durée
 * EN: coefficient (assumed: of inertia) brought into [bound, 1] by 1 - (1 - x)⁴ if it is less than 1;
 * with bFrameRate, and if the frame duration differs from 1/60 s, raised to the power 60 × duration */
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
 * d'abord sauvegardées dans les matrices du bloc complexe)
 * EN: start of frame: the current matrix becomes the previous one (tilted actor: both are
 * first saved in the matrices of the complex block) */
void MEC_fn_vInitMatrix(DNM_stDynamics *p_stDyn)
{
    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagTilted) {
        R3_MemMove(&p_stDyn->m_stComplexMatrix2, &p_stDyn->m_stPreviousMatrix, sizeof(MAT_tdstTransformation));
        R3_MemMove(&p_stDyn->m_stComplexMatrix1, &p_stDyn->m_stCurrentMatrix, sizeof(MAT_tdstTransformation));
    }
    R3_MemMove(&p_stDyn->m_stPreviousMatrix, &p_stDyn->m_stCurrentMatrix, sizeof(MAT_tdstTransformation));
}

#define DNM_C_ulEndFlagActorMatrixImposed 0x01000000u /* matrice de l'acteur imposée (supposé)
                                                       * EN: actor's matrix imposed (assumed) */

/* 0x14be10 : la matrice globale du super-objet devient la matrice courante et précédente de sa dynamique
 * (et celles du bloc complexe si l'acteur est incliné) ; vitesse précédente nulle
 * EN: the superobject's global matrix becomes the current and previous matrix of its dynamics
 * (and those of the complex block if the actor is tilted); zero previous speed */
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

#define MEC_C_xCallUnit 0.699999988079071f   /* longueur de référence d'un appel (supposé)
                                              * EN: reference length of a call (assumed) */
#define MEC_C_xCallMinMove 0.5f              /* déplacement à partir duquel un second appel est fait (supposé)
                                              * EN: movement from which a second call is made (assumed) */
#define MEC_C_lCallMaxFrames 4               /* au-delà de 4 trames de durée : second appel possible
                                              * EN: beyond 4 frame durations: second call possible */
#define MEC_C_ulCustomBitSubdivide 0x80000000u /* bit personnalisé : découpage selon la longueur (supposé)
                                                * EN: custom bit: splitting according to length (assumed) */

/* 0x14b7b0 : vitesse angulaire absolue du compte rendu (personnage incliné qui a un compte rendu) : angle
 * signé (autour de Z) entre le vecteur J de la matrice précédente et l'axe mémorisé ; l'axe devient Z
 * EN: absolute angular speed of the report (tilted character that has a report): signed
 * angle (around Z) between vector J of the previous matrix and the memorized axis; the axis becomes Z */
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
    /* cosinus borné à [-1, 1] | EN: cosine clamped to [-1, 1] */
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

/* Longueur du déplacement de la trame (translation courante - précédente)
 * EN: Length of the frame's movement (current - previous translation) */
static MTH_tdxReal MEC_fn_xFrameMoveLength(MTH_tdxReal xDX, MTH_tdxReal xDY, MTH_tdxReal xDZ)
{
    return (MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY)));
}

/* 0x14d8a0 : nombre d'appels de la mécanique pour la trame (supposé). Bit personnalisé posé : 1 + xRate ×
 * longueur du déplacement / 0,7 (tronqué) ; sinon 1, ou 2 si la durée dépasse 4 trames et que le déplacement
 * dépasse 0,5.
 * EN: number of calls of the mechanics for the frame (assumed). Custom bit set: 1 + xRate ×
 * movement length / 0.7 (truncated); otherwise 1, or 2 if the duration exceeds 4 frames and the movement
 * exceeds 0.5. */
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

/* Translation imposée à une transformation (une identité devient une translation), W = 1
 * EN: Translation imposed on a transform (an identity becomes a translation), W = 1 */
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
 * matrice relative recalculée, vitesses et translations additionnelles remises à zéro.
 * EN: places the actor at *p_stTranslation. Locked mechanics: global matrix only; otherwise
 * current and previous matrices (and those of the complex block), the current one copied into the global.
 * Then
 * relative matrix recomputed, speeds and additional translations reset. */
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

#define DNM_C_ulFlagTurnPositive 0x00000008u /* rotation directe autour de Z (sinon autour de -Z) (supposé)
                                              * EN: direct rotation around Z (otherwise around -Z) (assumed) */

/* Translation remise (une identité devient une translation), W = 1
 * EN: Translation reset (an identity becomes a translation), W = 1 */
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
 * (translation gardée). Rien si la mécanique est verrouillée ou l'angle nul.
 * EN: rotates the actor's current matrix by xAngle around the vertical axis, in place
 * (translation kept). Nothing if the mechanics is locked or the angle zero. */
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

/* Bits de MEC_g_stCollideState.ulFlags et de m_ulCurrSurfaceState du compte rendu (noms supposés)
 * EN: Bits of MEC_g_stCollideState.ulFlags and of m_ulCurrSurfaceState of the report (assumed names) */
#define MEC_C_ulCollideStateGround 0x00000001u
#define MEC_C_ulCollideStateWall 0x00000004u
#define MEC_C_ulCollideStateCeil 0x00000010u
#define MEC_C_ulCollideStateWater 0x00000040u

/* Obstacle du compte rendu := début de l'obstacle de collision (40 octets)
 * EN: Report obstacle := beginning of the collision obstacle (40 bytes) */
static void MEC_fn_vReportObstacle(DNM_tdstObstacle *p_stDst, DNM_stMecObstacle *p_stSrc)
{
    R3_MemMove(p_stDst, p_stSrc, sizeof(DNM_tdstObstacle));
}

/* 0x154f10 : recopie les obstacles trouvés par la collision dans le compte rendu de l'acteur (s'il en a un),
 * avec les bits d'état de surface correspondants
 * EN: copies the obstacles found by collision into the actor's report (if it has one),
 * with the corresponding surface state bits */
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
 * à la projection de la vitesse précédente × xDT (direction nulle si le déplacement est quasi nul)
 * EN: the frame's movement (current - previous translation) is brought back, in its direction,
 * to the projection of previous speed × xDT (zero direction if the movement is nearly zero) */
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

/* ======== Vague 5 ======== | EN: ======== Wave 5 ======== */

/* 0x14c220 : compose la matrice courante avec une rotation relative (repère de l'acteur), seulement si
 * DNM_C_ulEndFlagMechanicsLocked n'est pas posé ; annule ensuite l'inclinaison si elle est en cours
 * EN: composes the current matrix with a relative rotation (actor's frame), only if
 * DNM_C_ulEndFlagMechanicsLocked is not set; then cancels the tilt if it is in progress */
void MEC_vImposeRelativeRotation(DNM_stDynamics *p_stDyn, MTH3D_tdstMatrix *p_stRotation)
{
    MAT_tdstTransformation stRotation;

    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagMechanicsLocked)
        return;
    MAT_fn_vInitTransformationAndType(&stRotation, MAT_C_ucRotation, &p_stRotation->stCol_0, &p_stRotation->stCol_1,
                                      &p_stRotation->stCol_2, NULL);
    MAT_fn_vCompose(&p_stDyn->m_stCurrentMatrix, &p_stDyn->m_stCurrentMatrix, &stRotation);
    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagTilted)
        MEC_fn_vCancelTilt(p_stDyn);
}

#define MEC_C_xRateMin 0.0f   /* instant de choc en deçà duquel l'obstacle n'a pas de translation
                               * EN: impact instant below which the obstacle has no translation */

/* 0x15b2f0 : pour chaque obstacle retenu, translation de collision. Choc au-delà de la fin du déplacement
 * (instant > 1) : instant ramené à 1 et contact recalculé au bord de la zone (centre + rayon × direction du
 * déplacement). Sinon (instant >= 0) : translation = (1 - instant) × p_stMove.
 * EN: for each retained obstacle, collision translation. Impact beyond the end of the movement
 * (instant > 1): instant brought back to 1 and contact recomputed at the edge of the zone (center + radius
 * ×
 * movement direction). Otherwise (instant >= 0): translation = (1 - instant) × p_stMove. */
void MEC_fn_vComputeCollisionTranslation(ubiS32 lNbObs, DNM_stMecObstacle *a_stObs, MTH3D_tdstVector *p_stMove)
{
    DNM_stMecObstacle *p_stObs = a_stObs;
    MTH3D_tdstVector *p_stDir, stContact;
    MTH_tdxReal xRate, xInv;
    ubiS32 i;

    for (i = 0; i < lNbObs; i++, p_stObs++) {
        if (p_stObs->m_xType == DNM_C_xObsDeleted)
            continue;
        xRate = p_stObs->m_xRate;
        if (xRate > MEC_C_xOne) {
            p_stObs->m_xRate = MEC_C_xOne;
            p_stDir = &p_stObs->m_stZoneMove;
            xInv = MEC_C_xOne / (MTH_tdxReal)sqrt((double)(p_stDir->xZ * p_stDir->xZ
                                                          + (p_stDir->xX * p_stDir->xX + p_stDir->xY * p_stDir->xY)));
            stContact.xX = xInv * p_stDir->xX * p_stObs->m_xZoneRadius + p_stObs->m_stZoneCenter.xX;
            stContact.xY = p_stObs->m_xZoneRadius * (xInv * p_stDir->xY) + p_stObs->m_stZoneCenter.xY;
            stContact.xZ = p_stObs->m_xZoneRadius * (xInv * p_stDir->xZ) + p_stObs->m_stZoneCenter.xZ;
            p_stObs->m_stContact = stContact;
        } else if (!(xRate < MEC_C_xRateMin)) {
            p_stObs->m_stTranslation.xX = (MEC_C_xOne - xRate) * p_stMove->xX;
            p_stObs->m_stTranslation.xY = (MEC_C_xOne - p_stObs->m_xRate) * p_stMove->xY;
            p_stObs->m_stTranslation.xZ = (MEC_C_xOne - p_stObs->m_xRate) * p_stMove->xZ;
        }
    }
}

/* 0x14e880 : devine le sol : s'il y a une normale de sol, le déplacement de la trame perd sa composante selon
 * cette normale (position = précédente + déplacement projeté sur le plan du sol), puis la vitesse est
 * recalculée
 * EN: guesses the ground: if there is a ground normal, the frame's movement loses its component along
 * this normal (position = previous + movement projected onto the ground plane), then the speed is
 * recomputed */
void MEC_fn_vGroundGuess(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT)
{
    MTH3D_tdstVector *p_stN = &p_stDyn->m_stGroundNormal;
    MTH4D_tdstVector *p_stCur = &p_stDyn->m_stCurrentMatrix.stTransformMatrix.stCol_3;
    MTH4D_tdstVector *p_stPrev = &p_stDyn->m_stPreviousMatrix.stTransformMatrix.stCol_3;
    MTH_tdxReal xDX, xDY, xDZ, xDot, xInv;
    MTH3D_tdstVector stNew;

    if (MEC_M_bIsZero(p_stN->xX) && MEC_M_bIsZero(p_stN->xY) && MEC_M_bIsZero(p_stN->xZ))
        return;
    xDY = p_stCur->xY - p_stPrev->xY;
    xDX = p_stCur->xX - p_stPrev->xX;
    xDZ = p_stCur->xZ - p_stPrev->xZ;
    xDot = R3_FMA(xDZ, p_stN->xZ, R3_FMA(xDX, p_stN->xX, xDY * p_stN->xY));
    xInv = MEC_C_xOne / (MTH_tdxReal)sqrt((double)(p_stN->xZ * p_stN->xZ + (p_stN->xX * p_stN->xX
                                                                            + p_stN->xY * p_stN->xY)));
    xDX = xDX - xInv * p_stN->xX * xDot;
    xDY = xDY - xInv * p_stN->xY * xDot;
    xDZ = xDZ - xInv * p_stN->xZ * xDot;
    stNew.xX = p_stPrev->xX + xDX;
    stNew.xY = p_stPrev->xY + xDY;
    stNew.xZ = p_stPrev->xZ + xDZ;
    MEC_fn_vRestoreTranslation(&p_stDyn->m_stCurrentMatrix, &stNew);
    MEC_fn_vComputeSpeed(p_stDyn, xDT);
}

#define MEC_C_xOrientPivotHeight 0.699999988079071f   /* hauteur du point de pivot sur l'axe K (supposé)
                                                       * EN: height of the pivot point on axis K (assumed) */

/* 0x152490 : oriente l'acteur : J = p_stDirection, I = J × Z normalisé, K = I × J ; la rotation se fait autour
 * d'un point situé à 0,7 sur l'ancien axe K (translation compensée), puis l'échelle est réappliquée
 * EN: orients the actor: J = p_stDirection, I = J × Z normalized, K = I × J; the rotation is made around
 * a point located at 0.7 on the old axis K (translation compensated), then the scale is reapplied */
void MEC_fn_vOrient(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stDirection)
{
    MAT_tdstTransformation *p_stCur = &p_stDyn->m_stCurrentMatrix;
    MTH3D_tdstVector stI, stJ, stK, stMove;
    MTH_tdxReal xPivotX, xPivotY, xPivotZ, xInv;

    MAT_fn_vGetRotationVectorBaseK(p_stCur, &stK);
    R3_CopyWord(&stJ.xX, &p_stDirection->xX);
    R3_CopyWord(&stJ.xY, &p_stDirection->xY);
    R3_CopyWord(&stJ.xZ, &p_stDirection->xZ);
    xPivotX = MEC_C_xOrientPivotHeight * stK.xX;
    xPivotY = MEC_C_xOrientPivotHeight * stK.xY;
    xPivotZ = MEC_C_xOrientPivotHeight * stK.xZ;
    /* I = J × (0, 0, 1), écrit avec les zéros comme l'original
     * EN: I = J × (0, 0, 1), written with the zeros like the original */
    stI.xZ = R3_FMS(stJ.xX, MEC_C_xZero, stJ.xY * MEC_C_xZero);
    stI.xX = R3_FMS(stJ.xY, MEC_C_xOne, stJ.xZ * MEC_C_xZero);
    stI.xY = -R3_FMS(stJ.xX, MEC_C_xOne, stJ.xZ * MEC_C_xZero);
    xInv = MEC_C_xOne / (MTH_tdxReal)sqrt((double)(stI.xZ * stI.xZ + (stI.xX * stI.xX + stI.xY * stI.xY)));
    stI.xX = stI.xX * xInv;
    stI.xY = xInv * stI.xY;
    stI.xZ = xInv * stI.xZ;
    stK.xY = R3_FMS(stI.xZ, stJ.xX, stI.xX * stJ.xZ);
    stK.xZ = R3_FMS(stI.xX, stJ.xY, stI.xY * stJ.xX);
    stK.xX = R3_FMS(stI.xY, stJ.xZ, stI.xZ * stJ.xY);
    stMove.xY = xPivotY - MEC_C_xOrientPivotHeight * stK.xY;
    stMove.xZ = xPivotZ - MEC_C_xOrientPivotHeight * stK.xZ;
    stMove.xX = xPivotX - MEC_C_xOrientPivotHeight * stK.xX;
    MAT_fn_vTranslate(p_stCur, &stMove);
    MAT_fn_vInitTransformationAndType(p_stCur, MAT_C_ucRotation, &stI, &stJ, &stK,
                                      (MTH3D_tdstVector *)&p_stCur->stTransformMatrix.stCol_3);
    MAT_fn_vSetScale(p_stCur, &p_stDyn->m_stScale);
}

#define MEC_C_ulEndFlagCollisionPending 0x00000010u   /* posé pendant le traitement des obstacles (supposé)
                                                       * EN: set while obstacles are processed (assumed) */
#define MEC_C_ulEndFlagCollideObstacle 0x00010000u    /* retiré s'il n'y a aucune collision (supposé)
                                                       * EN: removed if there is no collision (assumed) */
#define MEC_C_ulEndFlagCollisionBit22 0x00400000u     /* transmis à MEC_fn_bCollision (rôle inconnu)
                                                       * EN: passed to MEC_fn_bCollision (unknown role) */

/* 0x152310 : gestion des obstacles de la mécanique de base : collision entre la matrice précédente et la
 * courante (si la collision n'est pas calculée à chaque trame, la matrice précédente est remplacée par une
 * copie dont la translation est celle de collision), puis analyse des arêtes et réponse de la mécanique
 * EN: obstacle handling of the basic mechanics: collision between the previous matrix and the
 * current one (if collision is not computed every frame, the previous matrix is replaced by a
 * copy whose translation is the collision one), then edge analysis and response of the mechanics */
void MEC_fn_vBaseObstacleManagement(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MTH_tdxReal xDT)
{
    MAT_tdstTransformation stPrevious, *p_stPrevious;
    ubiS32 lNbObs;

    p_stDyn->ulEndFlags |= MEC_C_ulEndFlagCollisionPending;
    if ((ubiU8)fn_ucCollSetGetCollComputeFrequencySO(hSO) > 1) {
        p_stPrevious = &stPrevious;
        R3_MemMove(&stPrevious, &p_stDyn->m_stPreviousMatrix, sizeof(MAT_tdstTransformation));
        if (stPrevious.eType == MAT_C_ucIdentityMatrix)
            stPrevious.eType = MAT_C_ucTranslation;
        R3_CopyWord(&stPrevious.stTransformMatrix.stCol_3.xX, &p_stDyn->m_stCollisionTranslation.xX);
        R3_CopyWord(&stPrevious.stTransformMatrix.stCol_3.xY, &p_stDyn->m_stCollisionTranslation.xY);
        R3_CopyWord(&stPrevious.stTransformMatrix.stCol_3.xZ, &p_stDyn->m_stCollisionTranslation.xZ);
        stPrevious.stTransformMatrix.stCol_3.xW = MEC_C_xOne;
    } else {
        p_stPrevious = &p_stDyn->m_stPreviousMatrix;
    }
    if (MEC_fn_bCollision(&lNbObs, CAM_g_d_stCollisionObstacles, p_stDyn, hSO, p_stPrevious,
                          &p_stDyn->m_stCurrentMatrix,
                          (p_stDyn->ulEndFlags & MEC_C_ulEndFlagCollisionBit22) ? 1 : 0)) {
        MEC_fn_vEdgeAnalysis(p_stDyn, lNbObs, CAM_g_d_stCollisionObstacles, NULL);
        MEC_fn_vCollideBaseMechanic(p_stDyn, hSO, lNbObs, CAM_g_d_stCollisionObstacles, xDT);
    } else {
        p_stDyn->ulEndFlags &= ~MEC_C_ulEndFlagCollideObstacle;
    }
}

/* 0x14b9d0 : tourne l'acteur pour que son axe J soit opposé à p_stDirection (axe K gardé) : J = -dir normé,
 * I = J × K, J recalculé = K × I ; rien si la mécanique est verrouillée ou la direction nulle
 * EN: turns the actor so that its axis J is opposite to p_stDirection (axis K kept): J = -normalized dir,
 * I = J × K, J recomputed = K × I; nothing if the mechanics is locked or the direction zero */
void MEC_vTurnAbsolute(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stDirection)
{
    MAT_tdstTransformation *p_stCur = &p_stDyn->m_stCurrentMatrix;
    MTH3D_tdstMatrix stRot;
    MTH3D_tdstVector *p_stI = &stRot.stCol_0, *p_stJ = &stRot.stCol_1, *p_stK = &stRot.stCol_2;
    MTH_tdxReal xInv, xIx, xIy, xIz;

    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagMechanicsLocked)
        return;
    if (MEC_M_bIsZero(p_stDirection->xX) && MEC_M_bIsZero(p_stDirection->xY) && MEC_M_bIsZero(p_stDirection->xZ))
        return;
    MAT_fn_vGetRotationMatrix(p_stCur, &stRot);
    xInv = MEC_C_xOne / (MTH_tdxReal)sqrt((double)(p_stDirection->xZ * p_stDirection->xZ
                                                  + (p_stDirection->xX * p_stDirection->xX
                                                     + p_stDirection->xY * p_stDirection->xY)));
    p_stJ->xX = MEC_M_xNeg(xInv * p_stDirection->xX);
    p_stJ->xY = MEC_M_xNeg(xInv * p_stDirection->xY);
    p_stJ->xZ = MEC_M_xNeg(xInv * p_stDirection->xZ);
    xIy = R3_FMS(p_stJ->xZ, p_stK->xX, p_stJ->xX * p_stK->xZ);
    xIz = R3_FMS(p_stJ->xX, p_stK->xY, p_stJ->xY * p_stK->xX);
    xIx = R3_FMS(p_stJ->xY, p_stK->xZ, p_stJ->xZ * p_stK->xY);
    p_stI->xY = xIy;
    p_stI->xX = xIx;
    p_stI->xZ = xIz;
    p_stJ->xX = R3_FMS(p_stK->xY, xIz, p_stK->xZ * xIy);
    p_stJ->xY = R3_FMS(p_stK->xZ, xIx, p_stK->xX * xIz);
    p_stJ->xZ = R3_FMS(p_stK->xX, xIy, p_stK->xY * xIx);
    MAT_fn_vInitTransformationAndType(p_stCur, MAT_C_ucRotation, p_stI, p_stJ, p_stK,
                                      (MTH3D_tdstVector *)&p_stCur->stTransformMatrix.stCol_3);
    MAT_fn_vSetScale(p_stCur, &p_stDyn->m_stScale);
    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagTilted)
        MEC_fn_vCancelTilt(p_stDyn);
}

#define DNM_C_ulEndFlagFirstGround 0x00000010u   /* ulEndFlags : le premier sol trouvé déjà atteint suffit (supposé)
                                                  * EN: ulEndFlags: the first ground found already reached is enough
                                                  * (assumed) */
#define MEC_C_xGroundRateMiddle 0.5f            /* instant de choc préféré pour le choix du sol
                                                 * EN: preferred impact instant for the choice of ground */
#define MEC_C_xGroundMinHeight 0.30000001192092896f /* écart de hauteur minimal entre deux sols (0,3)
                                                     * EN: minimum height difference between two grounds (0.3) */
#define MEC_C_xGroundMaxSlopeDot 0.0010000000474974513f

/* 0x15a190 : choisit le sol parmi les obstacles : le premier sol, puis tout sol plus bas d'au moins 0,3,
 * dans le sens du déplacement, dont la normale s'écarte peu de celle du sol retenu et dont l'instant de choc
 * est plus proche de 0,5 ; *p_bFirst reste à 1 si le premier sol est gardé
 * EN: chooses the ground among the obstacles: the first ground, then any ground lower by at least 0.3,
 * in the movement direction, whose normal differs little from that of the retained ground and whose impact
 * instant is closer to 0.5; *p_bFirst stays at 1 if the first ground is kept */
DNM_stMecObstacle *MEC_fn_pSelectGround(DNM_stDynamics *p_stDyn, ubiS32 lNbObs, DNM_stMecObstacle *a_stObs,
                                        MTH3D_tdstVector *p_stDirection, ubiU8 *p_bFirst)
{
    DNM_stMecObstacle *p_stObs = a_stObs, *p_stGround = NULL;
    MTH_tdxReal xBestGap = MEC_C_xZero, xHeight, xLength, xHyp, xCos, xLimit, xGap;
    ubiS32 i;

    *p_bFirst = 1;
    for (i = 0; i < lNbObs; i++, p_stObs++) {
        if (p_stObs->m_xType == DNM_C_xObsDeleted)
            continue;
        if (p_stObs->m_stNorm.xZ < p_stDyn->m_xCosSlope)
            continue;
        if (p_stGround == NULL) {
            p_stGround = p_stObs;
            if ((p_stDyn->ulEndFlags & DNM_C_ulEndFlagFirstGround) && !(p_stObs->m_xRate < MEC_C_xZero))
                return p_stObs;
            xBestGap = MEC_M_xAbs(p_stObs->m_xRate - MEC_C_xGroundRateMiddle);
            continue;
        }
        xHeight = p_stGround->m_stContact.xZ - p_stObs->m_stContact.xZ;
        if (!(xHeight > MEC_C_xGroundMinHeight))
            continue;
        if (!(R3_FMA(p_stDirection->xZ, p_stObs->m_stNorm.xZ,
                     R3_FMA(p_stDirection->xX, p_stObs->m_stNorm.xX, p_stDirection->xY * p_stObs->m_stNorm.xY))
              < MEC_C_xGroundMaxSlopeDot))
            continue;
        xLength = (MTH_tdxReal)sqrt((double)(p_stDirection->xZ * p_stDirection->xZ
                                             + (p_stDirection->xX * p_stDirection->xX
                                                + p_stDirection->xY * p_stDirection->xY)));
        xHeight = MEC_M_xAbs(xHeight);
        xHyp = (MTH_tdxReal)sqrt((double)(xLength * xLength + xHeight * xHeight));
        xCos = R3_FMA(p_stGround->m_stNorm.xZ, p_stObs->m_stNorm.xZ,
                      R3_FMA(p_stGround->m_stNorm.xX, p_stObs->m_stNorm.xX,
                             p_stGround->m_stNorm.xY * p_stObs->m_stNorm.xY));
        xLimit = MEC_M_bIsZero(xHyp) ? MEC_C_xOne : xLength / xHyp;
        if (!(xCos > xLimit))
            continue;
        xGap = MEC_M_xAbs(p_stObs->m_xRate - MEC_C_xGroundRateMiddle);
        if (xGap < xBestGap) {
            xBestGap = xGap;
            p_stGround = p_stObs;
            *p_bFirst = 0;
        }
    }
    return p_stGround;
}

#define MEC_C_xTiltDivisor 10.0f

/* 0x157040 : inclinaison de l'acteur selon sa vitesse : l'angle d'inclinaison tend (inertie) vers
 * intensité × vitesse × (I précédent · J courant) / 10 ; la matrice courante tourne de la variation autour de
 * l'axe Y, autour d'un pivot situé à m_xTiltOrigin sur l'axe K (translation conservée)
 * EN: tilt of the actor according to its speed: the tilt angle tends (inertia) toward
 * intensity × speed × (previous I · current J) / 10; the current matrix rotates by the variation around
 * axis Y, around a pivot located at m_xTiltOrigin on axis K (translation preserved) */
void MEC_fn_vAddTiltSpeed(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT)
{
    MAT_tdstTransformation *p_stCur = &p_stDyn->m_stCurrentMatrix;
    MTH_tdxReal xInertia = p_stDyn->m_xTiltInertia;
    MTH3D_tdstVector stI, stJ, stK, stAxis, stSaved, stPivot, stNew;
    MTH_tdxReal xDot, xSpeed, xAngle, xDelta;
    MTH3D_tdstVector *p_stS = &p_stDyn->m_stPreviousSpeed;

    (void)xDT;
    MAT_fn_vGetRotationVectorBaseI(&p_stDyn->m_stPreviousMatrix, &stI);
    MAT_fn_vGetRotationVectorBaseJ(p_stCur, &stJ);
    MAT_fn_vGetRotationVectorBaseK(p_stCur, &stK);
    xDot = R3_FMA(stI.xZ, stJ.xZ, R3_FMA(stI.xX, stJ.xX, stI.xY * stJ.xY));
    xSpeed = (MTH_tdxReal)sqrt((double)(p_stS->xZ * p_stS->xZ + (p_stS->xX * p_stS->xX + p_stS->xY * p_stS->xY)));
    xAngle = R3_FMA(p_stDyn->m_xTiltAngle, xInertia,
                    xDot * p_stDyn->m_xTiltIntensity * xSpeed / MEC_C_xTiltDivisor * (MEC_C_xOne - xInertia));
    xDelta = xAngle - p_stDyn->m_xTiltAngle;
    if (MEC_C_xZero == xDelta)
        return;
    p_stDyn->m_xTiltAngle = xAngle;
    stAxis.xX = MEC_C_xZero;
    stAxis.xY = MEC_C_xOne;
    stAxis.xZ = MEC_C_xZero;
    R3_CopyWord(&stSaved.xX, &p_stCur->stTransformMatrix.stCol_3.xX);
    R3_CopyWord(&stSaved.xY, &p_stCur->stTransformMatrix.stCol_3.xY);
    R3_CopyWord(&stSaved.xZ, &p_stCur->stTransformMatrix.stCol_3.xZ);
    stPivot.xX = p_stDyn->m_xTiltOrigin * stK.xX;
    stPivot.xY = p_stDyn->m_xTiltOrigin * stK.xY;
    stPivot.xZ = p_stDyn->m_xTiltOrigin * stK.xZ;
    MEC_fn_vRestoreTranslation(p_stCur, &stPivot);
    MAT_fn_vRotateAroundAxis(p_stCur, &stAxis, xDelta);
    stNew.xX = stSaved.xX + (p_stCur->stTransformMatrix.stCol_3.xX - stPivot.xX);
    stNew.xY = stSaved.xY + (p_stCur->stTransformMatrix.stCol_3.xY - stPivot.xY);
    stNew.xZ = stSaved.xZ + (p_stCur->stTransformMatrix.stCol_3.xZ - stPivot.xZ);
    MEC_fn_vRestoreTranslation(p_stCur, &stNew);
}

/* Le matériau de jeu a-t-il un matériau de collision portant les bits xBits ?
 * EN: Does the game material have a collision material carrying the bits xBits? */
static inline ACP_tdxBool MEC_M_bGameMaterialHas(GMT_tdstGameMaterial *hGameMat, GMT_tdxMask xBits)
{
    return MEC_M_bCollideMaterialHas(hGameMat->hCollideMaterial, xBits);
}

#define GMT_C_xIdBackFaceKept 0x4000           /* bit d'identifiant : face arrière gardée (supposé)
                                                * EN: identifier bit: back face kept (assumed) */
#define DNM_C_ulEndFlagKeepEdges 0x00400000u   /* ulEndFlags : ne pas écarter les arêtes (supposé)
                                                * EN: ulEndFlags: do not discard edges (assumed) */
#define MEC_C_xMovedWallCos 0.949999988079071f
#define MEC_C_xBackFaceDot 0.7070000171661377f
#define MEC_C_xEdgeCos 0.9847999811172485f
#define MEC_C_xRateUnknown -1.0f               /* instant de choc « inconnu » (supposé)
                                                * EN: "unknown" impact instant (assumed) */

/* Les trois composantes sont-elles inférieures à 0,001 en valeur absolue ?
 * EN: Are all three components below 0.001 in absolute value? */
static inline ACP_tdxBool MEC_M_bNearlyNull(MTH3D_tdstVector *p_stV)
{
    return MEC_M_xAbs(p_stV->xX) < MEC_C_xNullTranslation && MEC_M_xAbs(p_stV->xY) < MEC_C_xNullTranslation
           && MEC_M_xAbs(p_stV->xZ) < MEC_C_xNullTranslation;
}

/* 0x158dd0 : écarte les faces arrière (sauf si les deux matériaux gardent leur face arrière) : face dont la
 * normale suit la direction du déplacement de la zone (cos > 0,707) ; pour un obstacle déplacé, seulement
 * les murs ; sans DNM_C_ulEndFlagKeepEdges, zone de rayon nul et arêtes (contact vu du centre de la zone
 * presque aligné sur la normale)
 * EN: discards back faces (unless both materials keep their back face): face whose
 * normal follows the movement direction of the zone (cos > 0.707); for a moved obstacle, only
 * the walls; without DNM_C_ulEndFlagKeepEdges, zone of zero radius and edges (contact seen from the zone
 * center almost aligned with the normal) */
void MEC_fn_vDeleteBaseBackFace(ubiS32 lNbObs, DNM_stMecObstacle *a_stObs, DNM_stDynamics *p_stDyn)
{
    DNM_stMecObstacle *p_stObs = a_stObs;
    MTH3D_tdstVector stMoved, stDir, stV;
    MTH_tdxReal xInv, xNz, xDot;
    ubiS32 i;

    for (i = 0; i < lNbObs; i++, p_stObs++) {
        if (p_stObs->m_xType == DNM_C_xObsDeleted)
            continue;
        if (MEC_M_bGameMaterialHas(p_stObs->m_hCollidedMaterial, GMT_C_xIdBackFaceKept)
            && MEC_M_bGameMaterialHas(p_stObs->m_hMyMaterial, GMT_C_xIdBackFaceKept))
            continue;
        if (GAM_fn_bIsMovedOne(p_stObs->m_hSupObj, &stMoved)
            && !(p_stObs->m_stNorm.xZ < MEC_C_xMovedWallCos && p_stObs->m_stNorm.xZ > -MEC_C_xMovedWallCos))
            continue;
        if (MEC_M_bNearlyNull(&p_stObs->m_stZoneMove)) {
            stDir.xX = stDir.xY = stDir.xZ = MEC_C_xZero;
        } else {
            xInv = MEC_C_xOne / (MTH_tdxReal)sqrt((double)(p_stObs->m_stZoneMove.xZ * p_stObs->m_stZoneMove.xZ
                                                          + (p_stObs->m_stZoneMove.xX * p_stObs->m_stZoneMove.xX
                                                             + p_stObs->m_stZoneMove.xY * p_stObs->m_stZoneMove.xY)));
            stDir.xX = xInv * p_stObs->m_stZoneMove.xX;
            stDir.xY = xInv * p_stObs->m_stZoneMove.xY;
            stDir.xZ = xInv * p_stObs->m_stZoneMove.xZ;
        }
        xNz = p_stObs->m_stNorm.xZ;
        if (R3_FMA(xNz, stDir.xZ, R3_FMA(p_stObs->m_stNorm.xX, stDir.xX, p_stObs->m_stNorm.xY * stDir.xY))
            > MEC_C_xBackFaceDot) {
            p_stObs->m_xType = DNM_C_xObsDeleted;
            continue;
        }
        if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagKeepEdges)
            continue;
        if (MEC_M_bIsZero(p_stObs->m_xZoneRadius)) {
            p_stObs->m_xType = DNM_C_xObsDeleted;
            continue;
        }
        if (MEC_C_xRateUnknown == p_stObs->m_xRate && !(xNz < -MEC_C_xEdgeCos))
            continue;
        stV.xX = (p_stObs->m_stContact.xX - p_stObs->m_stZoneCenter.xX) + p_stObs->m_stZoneMove.xX;
        stV.xY = (p_stObs->m_stContact.xY - p_stObs->m_stZoneCenter.xY) + p_stObs->m_stZoneMove.xY;
        stV.xZ = (p_stObs->m_stContact.xZ - p_stObs->m_stZoneCenter.xZ) + p_stObs->m_stZoneMove.xZ;
        xInv = MEC_C_xOne / (MTH_tdxReal)sqrt((double)(stV.xZ * stV.xZ + (stV.xX * stV.xX + stV.xY * stV.xY)));
        stV.xY = stV.xY * xInv;
        stV.xX = stV.xX * xInv;
        stV.xZ = stV.xZ * xInv;
        xNz = p_stObs->m_stNorm.xZ;
        xDot = R3_FMA(xNz, stV.xZ, R3_FMA(p_stObs->m_stNorm.xX, stV.xX, p_stObs->m_stNorm.xY * stV.xY));
        if (xDot > MEC_C_xEdgeCos || (xNz < -MEC_C_xEdgeCos && xDot > MEC_C_xZero))
            p_stObs->m_xType = DNM_C_xObsDeleted;
    }
}

/* Redresse la matrice : axe K vertical, J = J horizontal normé, I = J × K normé (produits écrits avec les zéros
 * et les uns, comme l'original) ; échelle réappliquée
 * EN: Straightens the matrix: axis K vertical, J = horizontal J normalized, I = J × K normalized (products
 * written
 * with the zeros and ones, like the original); scale reapplied */
static void MEC_fn_vMakeUprightV5(DNM_stDynamics *p_stDyn, MAT_tdstTransformation *p_stT)
{
    MTH3D_tdstVector stI, stJ, stK;
    MTH_tdxReal xInv, xJx, xJy, xJz, xIx, xIy, xIz;

    MAT_fn_vGetRotationVectors(p_stT, &stI, &stJ, &stK);
    stJ.xZ = MEC_C_xZero;
    xInv = MEC_C_xOne / (MTH_tdxReal)sqrt((double)(MEC_C_xZero * MEC_C_xZero + (stJ.xX * stJ.xX + stJ.xY * stJ.xY)));
    stK.xX = MEC_C_xZero;
    stK.xY = MEC_C_xZero;
    stK.xZ = MEC_C_xOne;
    xJx = stJ.xX * xInv;
    xJz = xInv * stJ.xZ;
    xJy = xInv * stJ.xY;
    stJ.xX = xJx;
    stJ.xY = xJy;
    stJ.xZ = xJz;
    xIy = R3_FMS(xJz, MEC_C_xZero, xJx * MEC_C_xOne);
    xIx = R3_FMS(xJy, MEC_C_xOne, xJz * MEC_C_xZero);
    xIz = R3_FMS(xJx, MEC_C_xZero, xJy * MEC_C_xZero);
    xInv = MEC_C_xOne / (MTH_tdxReal)sqrt((double)(xIz * xIz + (xIx * xIx + xIy * xIy)));
    stI.xX = xIx * xInv;
    stI.xY = xInv * xIy;
    stI.xZ = xInv * xIz;
    MAT_fn_vInitTransformationAndType(p_stT, MAT_C_ucRotation, &stI, &stJ, &stK,
                                      (MTH3D_tdstVector *)&p_stT->stTransformMatrix.stCol_3);
    MAT_fn_vSetScale(p_stT, &p_stDyn->m_stScale);
}

#define DNM_C_ulFlagKeepTiltOnPlatform 0x00001000u   /* ulFlags : garder l'orientation de la plate-forme (supposé)
                                                      * EN: ulFlags: keep the platform's orientation (assumed) */

/* 0x1577d0 : l'acteur porté suit sa plate-forme : matrices précédente et courante composées avec le
 * déplacement de la plate-forme (p_stPlatform × p_stB) ; si la rotation de la plate-forme a changé (p_stA
 * différente de p_stPlatform) et sans DNM_C_ulFlagKeepTiltOnPlatform, les deux matrices sont redressées.
 * La matrice globale du super-objet reçoit la matrice courante.
 * EN: the carried actor follows its platform: previous and current matrices composed with the
 * platform's movement (p_stPlatform × p_stB); if the platform's rotation has changed (p_stA
 * different from p_stPlatform) and without DNM_C_ulFlagKeepTiltOnPlatform, both matrices are straightened.
 * The superobject's global matrix receives the current matrix. */
void MEC_fn_vDynamicComputeAbsoluteMatrix(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO,
                                          MAT_tdstTransformation *p_stA, MAT_tdstTransformation *p_stB,
                                          MAT_tdstTransformation *p_stPlatformMatrix)
{
    MAT_tdstTransformation stMove;

    MAT_fn_vCompose(&stMove, p_stPlatformMatrix, p_stB);
    /* l'original calcule ici (0, 0, z courant - z du contact) dans une variable jamais utilisée
     * EN: here the original computes (0, 0, current z - contact z) into a variable that is never used */
    MAT_fn_vCompose(&p_stDyn->m_stPreviousMatrix, &stMove, &p_stDyn->m_stPreviousMatrix);
    MAT_fn_vCompose(&p_stDyn->m_stCurrentMatrix, &stMove, &p_stDyn->m_stCurrentMatrix);
    if (!(p_stDyn->ulFlags & DNM_C_ulFlagKeepTiltOnPlatform) && !MAT_fn_bAreRotationEquivalent(p_stA, p_stPlatformMatrix)) {
        MEC_fn_vMakeUprightV5(p_stDyn, &p_stDyn->m_stPreviousMatrix);
        MEC_fn_vMakeUprightV5(p_stDyn, &p_stDyn->m_stCurrentMatrix);
    }
    R3_MemMove(hSO->hGlobalMatrix, &p_stDyn->m_stCurrentMatrix, sizeof(MAT_tdstTransformation));
    HIE_fn_vComputeNewRelativeMatrix(hSO);
}

#include "../ai/ai.h"

/* Bits d'identifiant de matériau de collision utilisés par MEC_fn_bCollision (noms supposés)
 * EN: Collision material identifier bits used by MEC_fn_bCollision (assumed names) */
#define GMT_C_xIdActorSide 0x0008        /* matériau de l'acteur : face « acteur »
                                          * EN: actor's material: "actor" face */
#define GMT_C_xIdGroundOnly 0x0004       /* matériau touché : sol pour un acteur
                                          * EN: touched material: ground for an actor */
#define GMT_C_xIdSpecial 0x8000          /* matériau touché : comportement selon les bits suivants
                                          * EN: touched material: behavior according to the following bits */
#define GMT_C_xIdSpecialMaskOther 0x1F88 /* autres bits : obstacle signalé puis gardé
                                          * EN: other bits: obstacle reported then kept */
#define MEC_C_xWallZMove 0.029999999329447746f
#define DNM_C_ulFlagCollideClimb 0x00000040u  /* ulFlags : collision avec les matériaux 0x40 (supposé)
                                               * EN: ulFlags: collision with materials 0x40 (assumed) */
#define DNM_C_ulFlagCollideGi 0x00000010u     /* ulFlags : collision avec les matériaux 0x20 (supposé)
                                               * EN: ulFlags: collision with materials 0x20 (assumed) */

/* Avertissement de la mécanique (cerveau de l'objet moteur) : l'obstacle signalé est-il gardé ?
 * EN: Warning from the mechanics (engine object's brain): is the reported obstacle kept? */
static inline ubiU8 MEC_fn_ucWarnMechanicsV5(HIE_tdstSuperObject *hSO)
{
    return M_hEngineObject(hSO)->h_Brain->bWarnMechanicsFlag;
}

/* 0x155740 : collision de l'acteur entre deux matrices. Remplit a_stObs (*p_lNbObs obstacles), écarte les
 * obstacles sans effet, calcule les translations de collision ; les obstacles gardés sont signalés selon
 * leurs matériaux, et les sols de face « acteur » sont fusionnés en un seul (contact moyen) signalé à la fin.
 * Rend 1 si au moins un obstacle est gardé.
 * EN: collision of the actor between two matrices. Fills a_stObs (*p_lNbObs obstacles), discards the
 * obstacles with no effect, computes the collision translations; the kept obstacles are reported according
 * to
 * their materials, and the "actor" face grounds are merged into one (average contact) reported at the end.
 * Returns 1 if at least one obstacle is kept. */
ACP_tdxBool MEC_fn_bCollision(ubiS32 *p_lNbObs, DNM_stMecObstacle *a_stObs, DNM_stDynamics *p_stDyn,
                              HIE_tdstSuperObject *hSO, MAT_tdstTransformation *p_stPrevious,
                              MAT_tdstTransformation *p_stCurrent, ubiU8 bKeepEdges)
{
    DNM_stMecObstacle *p_stObs, stGround;
    GMT_tdstCollideMaterial *hCollideMat;
    MTH3D_tdstVector stMove, stJ, stV;
    MTH_tdxReal xDot, xNb;
    ACP_tdxBool bResult = 0, bReported = 0;
    ubiU8 bKeep;
    ubiS32 lNbGrounds = 0, i;

    *p_lNbObs = 0;
    COL_fn_vResetNbCollidedEdges();
    *p_lNbObs = COL_lHaveITakeSThgIntoTheMug(a_stObs, hSO, p_stPrevious, p_stCurrent);
    stMove.xY = p_stDyn->m_stCurrentMatrix.stTransformMatrix.stCol_3.xY - p_stDyn->m_stPreviousMatrix.stTransformMatrix.stCol_3.xY;
    stMove.xZ = p_stDyn->m_stCurrentMatrix.stTransformMatrix.stCol_3.xZ - p_stDyn->m_stPreviousMatrix.stTransformMatrix.stCol_3.xZ;
    stMove.xX = p_stDyn->m_stCurrentMatrix.stTransformMatrix.stCol_3.xX - p_stDyn->m_stPreviousMatrix.stTransformMatrix.stCol_3.xX;
    MEC_g_stFrameMove.xY = stMove.xY;
    MEC_g_stFrameMove.xZ = stMove.xZ;
    MEC_g_stFrameMove.xX = stMove.xX;
    MEC_fn_EdgeAnalysisForCliff(p_stDyn, *p_lNbObs, a_stObs);
    if (!bKeepEdges)
        MEC_fn_vDeleteBaseBackFace(*p_lNbObs, a_stObs, p_stDyn);
    MEC_fn_vDeleteNoCollidedGroundFace(*p_lNbObs, a_stObs, p_stDyn);
    if (!(*p_lNbObs > 0))
        return 0;
    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagKeepEdges)
        MEC_fn_vDeleteHangingObstacle(*p_lNbObs, a_stObs, p_stDyn);
    stMove.xY = p_stPrevious->stTransformMatrix.stCol_3.xY - p_stCurrent->stTransformMatrix.stCol_3.xY;
    stMove.xZ = p_stPrevious->stTransformMatrix.stCol_3.xZ - p_stCurrent->stTransformMatrix.stCol_3.xZ;
    stMove.xX = p_stPrevious->stTransformMatrix.stCol_3.xX - p_stCurrent->stTransformMatrix.stCol_3.xX;
    MEC_fn_vComputeCollisionTranslation(*p_lNbObs, a_stObs, &stMove);
    MAT_fn_vGetRotationVectorBaseJ((MAT_tdstTransformation *)hSO->hGlobalMatrix, &stJ);   /* résultat inutilisé
                                                                                           * EN: unused result */
    for (i = 0, p_stObs = a_stObs; i < *p_lNbObs; i++, p_stObs++) {
        if (p_stObs->m_xType == DNM_C_xObsDeleted)
            continue;
        bKeep = 1;
        if (MEC_M_bGameMaterialHas(p_stObs->m_hMyMaterial, GMT_C_xIdActorSide)) {
            /* face « acteur » : les sols sont cumulés | EN: "actor" face: the grounds are accumulated */
            bKeep = 0;
            if (MEC_M_bGameMaterialHas(p_stObs->m_hCollidedMaterial, GMT_C_xIdGroundOnly)
                && MEC_fn_bGroundNormal(p_stDyn, &p_stObs->m_stNorm) && p_stObs->m_xType != DNM_C_xObsType7
                && p_stObs->m_xType != DNM_C_xObsType8) {
                if (lNbGrounds == 0) {
                    R3_MemMove(&stGround, p_stObs, sizeof(DNM_stMecObstacle));
                } else {
                    stV.xY = stGround.m_stContact.xY + p_stObs->m_stContact.xY;
                    stV.xZ = stGround.m_stContact.xZ + p_stObs->m_stContact.xZ;
                    stV.xX = stGround.m_stContact.xX + p_stObs->m_stContact.xX;
                    stGround.m_stContact = stV;
                }
                lNbGrounds++;
            }
        } else if (MEC_M_bGameMaterialHas(p_stObs->m_hCollidedMaterial, GMT_C_xIdBackFaceKept)) {
            MEC_g_xBackFaceHeight = p_stObs->m_stContact.xZ;
            MEC_g_lBackFaceCounter = 0;
            if (!MEC_M_bGameMaterialHas(p_stObs->m_hMyMaterial, GMT_C_xIdBackFaceKept) || bReported) {
                bKeep = 0;
            } else {
                if (MEC_M_xAbs(p_stObs->m_stZoneMove.xZ) > MEC_C_xWallZMove)
                    xDot = R3_FMA(p_stObs->m_stNorm.xZ, p_stObs->m_stZoneMove.xZ,
                                  R3_FMA(p_stObs->m_stNorm.xX, p_stObs->m_stZoneMove.xX,
                                         p_stObs->m_stNorm.xY * p_stObs->m_stZoneMove.xY));
                else {
                    stV.xY = (p_stObs->m_stContact.xY - p_stObs->m_stZoneCenter.xY) + p_stObs->m_stZoneMove.xY;
                    stV.xX = (p_stObs->m_stContact.xX - p_stObs->m_stZoneCenter.xX) + p_stObs->m_stZoneMove.xX;
                    stV.xZ = (p_stObs->m_stContact.xZ - p_stObs->m_stZoneCenter.xZ) + p_stObs->m_stZoneMove.xZ;
                    xDot = R3_FMA(p_stObs->m_stNorm.xZ, stV.xZ,
                                  R3_FMA(p_stObs->m_stNorm.xX, stV.xX, p_stObs->m_stNorm.xY * stV.xY));
                }
                /* déplacement contre la face (> 0,03 en Z : produit scalaire < 0 ; sinon <= 0) : signalé
                 * EN: movement against the face (> 0.03 in Z: dot product < 0; otherwise <= 0): reported */
                if (MEC_M_xAbs(p_stObs->m_stZoneMove.xZ) > MEC_C_xWallZMove ? xDot < MEC_C_xZero
                                                                             : !(xDot > MEC_C_xZero)) {
                    MEC_fn_vReportCollision(p_stDyn, hSO, 1, p_stObs, 0);
                    bReported = 1;
                    bKeep = MEC_fn_ucWarnMechanicsV5(hSO);
                } else {
                    bKeep = 0;
                }
                if (p_stObs->m_stNorm.xZ > MEC_C_xZero)
                    bKeep = 0;
            }
        } else {
            hCollideMat = p_stObs->m_hCollidedMaterial->hCollideMaterial;
            if (MEC_M_bCollideMaterialHas(hCollideMat, GMT_C_xIdSpecial)) {
                if (MEC_M_bCollideMaterialHas(hCollideMat, GMT_C_xIdClimb)) {
                    bKeep = (p_stDyn->ulFlags & DNM_C_ulFlagCollideClimb) ? 1 : 0;
                } else if (MEC_M_bCollideMaterialHas(hCollideMat, GMT_C_xIdGi)) {
                    bKeep = (p_stDyn->ulFlags & DNM_C_ulFlagCollideGi) ? 1 : 0;
                } else {
                    bKeep = 0;
                    if (hCollideMat != GMT_C_InvalidCollideMaterial
                        && MEC_C_xZero != (MTH_tdxReal)(ubiS32)(hCollideMat->xIdentifier & GMT_C_xIdSpecialMaskOther))
                        MEC_fn_vReportCollision(p_stDyn, hSO, 1, p_stObs, 0);
                }
            }
        }
        if (!bKeep)   /* « bf eq » : écarté si nul (lu à l'envers avant la vague 8)
                       * EN: "bf eq": discarded if zero (read backwards before wave 8) */
            p_stObs->m_xType = DNM_C_xObsDeleted;
        else
            bResult = 1;
    }
    if (lNbGrounds != 0) {
        xNb = (MTH_tdxReal)lNbGrounds;
        stGround.m_stContact.xX = stGround.m_stContact.xX / xNb;
        stGround.m_stContact.xY = stGround.m_stContact.xY / xNb;
        stGround.m_stContact.xZ = stGround.m_stContact.xZ / xNb;
        MEC_fn_vReportCollision(p_stDyn, hSO, 1, &stGround, 0);
    }
    return bResult;
}

/* Garde un obstacle dans un emplacement de l'état de collision : le premier rencontré, puis un obstacle
 * d'un autre type à la place d'un obstacle de type 7 ou 8
 * EN: Keeps an obstacle in a slot of the collision state: the first one met, then an obstacle
 * of another type in place of an obstacle of type 7 or 8 */
static void MEC_fn_vKeepObstacleV5(DNM_stMecObstacle *p_stSlot, DNM_stMecObstacle *p_stObs, ubiU8 *p_bHave,
                                   ubiU8 *p_bReplaceable, ubiU8 bType78)
{
    if (!*p_bHave) {
        R3_MemMove(p_stSlot, p_stObs, sizeof(DNM_stMecObstacle));
        *p_bReplaceable = bType78;
        *p_bHave = 1;
    } else if (*p_bReplaceable && !bType78) {
        R3_MemMove(p_stSlot, p_stObs, sizeof(DNM_stMecObstacle));
        *p_bReplaceable = 0;
    }
}

#define MEC_C_xReportFirstRate 2.0f          /* instant initial : aucun obstacle encore vu
                                              * EN: initial instant: no obstacle seen yet */
#define DNM_C_ulObsFlagActorMask 0x00000009u /* m_ulFlags : 0x1 | 0x8 ensemble = acteur aussi (supposé)
                                              * EN: m_ulFlags: 0x1 | 0x8 together = actor too (assumed) */
#define GMT_C_xIdSlideGround 0x0001          /* sol marqué glissant (supposé) | EN: ground marked slippery (assumed) */
#define DNM_C_ulEndFlagSlideGround 0x08000000u

/* 0x155090 : signale les obstacles (à partir du rang lFirst, tant qu'ils ont le même instant de choc) dans
 * l'état de collision : dernier obstacle, acteur, eau (faces arrière gardées des deux côtés), sinon sol, mur ou
 * plafond selon la normale ; puis bits d'état et normales de sol et de mur de la dynamique
 * EN: reports the obstacles (from index lFirst, as long as they have the same impact instant) into
 * the collision state: last obstacle, actor, water (back faces kept on both sides), otherwise ground, wall
 * or
 * ceiling according to the normal; then state bits and ground and wall normals of the dynamics */
void MEC_fn_vReportCollision(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, ubiS32 lNbObs, DNM_stMecObstacle *a_stObs,
                             ubiS32 lFirst)
{
    MEC_tdstCollideState *p_stState = &MEC_g_stCollideState;
    DNM_stMecObstacle *p_stObs = a_stObs;
    GMT_tdstCollideMaterial *hCollideMat;
    MTH_tdxReal xRate = MEC_C_xReportFirstRate, xNz, xCos;
    ubiU8 bStop = 0, bLast = 0, bObstacle = 0, bWater = 0, bGround = 0, bWall = 0, bCeil = 0;
    ubiU8 bLastR = 0, bObstacleR = 0, bWaterR = 0, bGroundR = 0, bWallR = 0, bCeilR = 0, b78;
    ubiS32 i;

    for (i = 0; i < lNbObs && !bStop; i++, p_stObs++) {
        if (p_stObs->m_xType == DNM_C_xObsDeleted)
            continue;
        if (i > lFirst && xRate != p_stObs->m_xRate) {
            bStop = 1;
            continue;
        }
        b78 = MEC_M_bIsType7Or8(p_stObs->m_xType);
        xRate = p_stObs->m_xRate;
        MEC_fn_vKeepObstacleV5(&p_stState->stLastObstacle, p_stObs, &bLast, &bLastR, b78);
        if ((p_stObs->m_ulFlags & DNM_C_ulObsFlagActor) == DNM_C_ulObsFlagActor
            || (p_stObs->m_ulFlags & DNM_C_ulObsFlagActorMask) == DNM_C_ulObsFlagActorMask)
            MEC_fn_vKeepObstacleV5(&p_stState->stObstacle, p_stObs, &bObstacle, &bObstacleR, b78);
        hCollideMat = p_stObs->m_hCollidedMaterial->hCollideMaterial;
        if (MEC_M_bCollideMaterialHas(hCollideMat, GMT_C_xIdBackFaceKept)
            && MEC_M_bGameMaterialHas(p_stObs->m_hMyMaterial, GMT_C_xIdBackFaceKept)) {
            MEC_fn_vKeepObstacleV5(&p_stState->stWater, p_stObs, &bWater, &bWaterR, b78);
            continue;
        }
        /* produit scalaire avec (0, 0, 1), calculé en entier comme l'original
         * EN: dot product with (0, 0, 1), computed in full like the original */
        xNz = R3_FMA(p_stObs->m_stNorm.xZ, MEC_C_xOne,
                     R3_FMA(p_stObs->m_stNorm.xX, MEC_C_xZero, p_stObs->m_stNorm.xY * MEC_C_xZero));
        xCos = p_stDyn->m_xCosSlope;
        if (xNz > xCos) {
            if (MEC_M_bCollideMaterialHas(hCollideMat, GMT_C_xIdSlideGround))
                p_stDyn->ulEndFlags |= DNM_C_ulEndFlagSlideGround;
            MEC_fn_vKeepObstacleV5(&p_stState->stGround, p_stObs, &bGround, &bGroundR, b78);
        } else if (xNz > R3_BitsFloat(R3_FloatBits(xCos) + 0x80000000u)) {
            MEC_fn_vKeepObstacleV5(&p_stState->stWall, p_stObs, &bWall, &bWallR, b78);
        } else {
            MEC_fn_vKeepObstacleV5(&p_stState->stCeil, p_stObs, &bCeil, &bCeilR, b78);
        }
    }
    if (bObstacle) {
        MEC_g_stCollideState.ulFlags |= MEC_C_ulCollideStateObstacle;
        MEC_fn_vReportCollideActor(hSO, &p_stState->stObstacle);
    }
    if (bWater)
        MEC_g_stCollideState.ulFlags |= MEC_C_ulCollideStateWater;
    if (bGround) {
        MEC_g_stCollideState.ulFlags |= MEC_C_ulCollideStateGround;
        if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagOnGround) {
            R3_CopyWord(&p_stDyn->m_stGroundNormal.xX, &p_stState->stGround.m_stNorm.xX);
            R3_CopyWord(&p_stDyn->m_stGroundNormal.xY, &p_stState->stGround.m_stNorm.xY);
            R3_CopyWord(&p_stDyn->m_stGroundNormal.xZ, &p_stState->stGround.m_stNorm.xZ);
        }
    }
    if (bWall) {
        MEC_g_stCollideState.ulFlags |= MEC_C_ulCollideStateWall;
        if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagOnGround) {
            R3_CopyWord(&p_stDyn->m_stWallNormal.xX, &p_stState->stWall.m_stNorm.xX);
            R3_CopyWord(&p_stDyn->m_stWallNormal.xY, &p_stState->stWall.m_stNorm.xY);
            R3_CopyWord(&p_stDyn->m_stWallNormal.xZ, &p_stState->stWall.m_stNorm.xZ);
        }
    }
    if (bCeil)
        MEC_g_stCollideState.ulFlags |= MEC_C_ulCollideStateCeil;
}

#define DNM_C_ulEndFlagIgnoreClimbGi 0x00000100u  /* ulEndFlags : écarter les obstacles de matériau 0x10 + 0x08 (supposé)
                                                   * EN: ulEndFlags: discard obstacles of material 0x10 + 0x08
                                                   * (assumed) */
#define GMT_C_xIdCliffIgnored (0x0010 | 0x0008)
#define MEC_C_xCliffMaxFrameDot -0.699999988079071f

/* Un obstacle de sol (normale au-dessus de la pente limite) ?
 * EN: A ground obstacle (normal above the limit slope)? */
static inline ACP_tdxBool MEC_M_bIsGround(DNM_stDynamics *p_stDyn, DNM_stMecObstacle *p_stObs)
{
    return !(p_stObs->m_stNorm.xZ < p_stDyn->m_xCosSlope);
}

/* 0x15a3f0 : analyse des arêtes pour le bord d'une falaise : si un sol touché par une arête partage cette
 * arête avec un obstacle de type 8 (bord) orienté vers l'extérieur et que l'acteur ne recule pas, les sols
 * qui ont une arête en commun avec ce bord sont écartés (rend 1). Rend 0 sinon (seul obstacle déjà sol, trop
 * d'obstacles, ou sol « acteur »).
 * EN: edge analysis for the rim of a cliff: if a ground touched by an edge shares this
 * edge with an obstacle of type 8 (rim) facing outward and the actor is not moving back, the grounds
 * that have an edge in common with this rim are discarded (returns 1). Returns 0 otherwise (only obstacle
 * already ground, too many obstacles, or "actor" ground). */
ubiS32 MEC_fn_EdgeAnalysisForCliff(DNM_stDynamics *p_stDyn, ubiS32 lNbObs, DNM_stMecObstacle *a_stObs)
{
    DNM_stMecObstacle *p_stObs, *p_stOther;
    GMT_tdstCollideMaterial *hCollideMat;
    MTH3D_tdstVector stA, stB;
    MTH_tdxReal xNz, xCos;
    int lInfo;
    ubiS32 i, k, j, lEdge = 0;
    ACP_tdxBool bFound = 0, bWall;

    if (MEC_g_lCliffAnalysisCounter++, lNbObs == 0)
        return 0;
    if (lNbObs == 1 && MEC_M_bIsType7Or8(a_stObs->m_xType) && MEC_M_bIsGround(p_stDyn, a_stObs)) {
        MEC_g_lCliffAnalysisCounter = 0;
        return 0;
    }
    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagIgnoreClimbGi) {
        for (i = 0, p_stObs = a_stObs; i < lNbObs; i++, p_stObs++) {
            if (p_stObs->m_hCollidedMaterial == NULL)
                continue;
            hCollideMat = p_stObs->m_hCollidedMaterial->hCollideMaterial;
            if (hCollideMat == GMT_C_InvalidCollideMaterial || hCollideMat == NULL)
                continue;
            if ((GMT_fn_hGetCollideMaterialIdentifier(hCollideMat) & 0x0010)
                && (GMT_fn_hGetCollideMaterialIdentifier(hCollideMat) & 0x0008))
                p_stObs->m_xType = DNM_C_xObsDeleted;
        }
    }
    if (!(lNbObs < MEC_g_lMaxNbObstacles)) {
        printf("***************************************************************\n");
        printf("WARNING COLLISION :\n");
        printf("Too much collision : %d; number of collided edges : %d\n", lNbObs, COL_fn_iNbCollidedEdges());
        printf("***************************************************************\n");
        return 0;
    }
    for (i = 0, p_stObs = a_stObs; i < lNbObs; i++, p_stObs++) {
        if (!MEC_M_bGameMaterialHas(p_stObs->m_hMyMaterial, GMT_C_xIdActorSide) && !MEC_M_bIsType7Or8(p_stObs->m_xType)
            && MEC_M_bIsGround(p_stDyn, p_stObs))
            return 0;
    }
    for (k = 0; k < COL_fn_iNbCollidedEdges(); k++) {
        COL_fn_vGetCollidedEgde(k, &stA, &stB, &lInfo);
        if (!(lInfo < lNbObs)) {
            printf("*****************************************************************\n");
            printf("WARNING COLLISION :\n");
            printf("Edge collide Index is too big : %d; number of collision : %d\n", lInfo, lNbObs);
            printf("*****************************************************************\n");
            continue;
        }
        p_stObs = a_stObs + lInfo;
        if (p_stObs->m_ulFlags == 0 || MEC_M_bGameMaterialHas(p_stObs->m_hMyMaterial, GMT_C_xIdActorSide)
            || !MEC_M_bIsGround(p_stDyn, p_stObs))
            continue;
        for (j = 0; j < COL_fn_iNbCollidedEdges(); j++) {
            if (j == k || !fn_bIsTheSameCollidedEdge(j, &stA, &stB, &lInfo))
                continue;
            p_stOther = a_stObs + lInfo;
            if (MEC_M_bGameMaterialHas(p_stObs->m_hMyMaterial, GMT_C_xIdActorSide))
                continue;
            xCos = p_stDyn->m_xCosSlope;
            xNz = p_stOther->m_stNorm.xZ;
            bWall = xNz > R3_BitsFloat(R3_FloatBits(xCos) + 0x80000000u) && xNz < xCos;
            /* vague 10 : condition inversée corrigée (bf eq après clrlwi. : le test Nz < 0 n'est fait que si
             * l'obstacle n'est PAS un mur ; greffe de MEC_fn_bCollision sur Wood_11)
             * EN: wave 10: inverted condition fixed (bf eq after clrlwi.: the Nz < 0 test is only done if
             * the obstacle is NOT a wall; graft of MEC_fn_bCollision on Wood_11) */
            if (!bWall && !(xNz < MEC_C_xZero))
                continue;
            if (p_stOther->m_xType != DNM_C_xObsType8)
                continue;
            /* le bord est-il tourné vers l'extérieur (normale horizontale vers le centre de la zone) ?
             * EN: is the rim facing outward (horizontal normal toward the zone center)? */
            stA.xY = p_stOther->m_stZoneCenter.xY - p_stOther->m_stContact.xY;
            stA.xZ = p_stOther->m_stZoneCenter.xZ - p_stOther->m_stContact.xZ;
            stA.xX = p_stOther->m_stZoneCenter.xX - p_stOther->m_stContact.xX;
            if (MEC_C_xZero == p_stOther->m_stNorm.xX && MEC_C_xZero == p_stOther->m_stNorm.xY)
                continue;
            R3_CopyWord(&stB.xX, &p_stOther->m_stNorm.xX);
            R3_CopyWord(&stB.xY, &p_stOther->m_stNorm.xY);
            R3_CopyWord(&stB.xZ, &p_stOther->m_stNorm.xZ);
            stB.xZ = MEC_C_xZero;
            if (!(R3_FMA(stA.xZ, stB.xZ, R3_FMA(stA.xX, stB.xX, stA.xY * stB.xY)) > MEC_C_xZero))
                continue;
            if (MEC_M_bIsZero(MEC_g_stFrameMove.xX) && MEC_M_bIsZero(MEC_g_stFrameMove.xY)
                && MEC_M_bIsZero(MEC_g_stFrameMove.xZ)) {
                lEdge = j;
                bFound = 1;
            } else if (R3_FMA(MEC_g_stFrameMove.xZ, stB.xZ,
                              R3_FMA(MEC_g_stFrameMove.xX, stB.xX, MEC_g_stFrameMove.xY * stB.xY))
                       > MEC_C_xCliffMaxFrameDot) {
                lEdge = j;
                bFound = 1;
            } else {
                p_stObs->m_stContact.xX = p_stObs->m_stZoneCenter.xX;
                p_stObs->m_stContact.xY = p_stObs->m_stZoneCenter.xY;
            }
            break;
        }
        if (!bFound)
            continue;
        MEC_g_lCliffAnalysisCounter = 0;
        for (j = 0; j < COL_fn_iNbCollidedEdges(); j++) {
            COL_fn_vGetCollidedEgde(j, &stA, &stB, &lInfo);
            p_stOther = a_stObs + lInfo;
            if (MEC_M_bIsGround(p_stDyn, p_stOther) && fn_bIsOneEdgeInCommon(lEdge, j))
                p_stOther->m_xType = DNM_C_xObsDeleted;
        }
        return 1;
    }
    return 0;
}

#define MEC_C_xWallSlideCos 0.9271799921989441f
#define MEC_C_xWallSlideRange 0.07282000780105591f   /* 1 - MEC_C_xWallSlideCos */
#define MEC_C_xWallPushRatio 0.009999999776482582f

/* Vecteur nul à 0,001 près (lecture dans l'ordre x, y, z) | EN: Zero vector within 0.001 (read in order x, y, z) */
static inline ACP_tdxBool MEC_M_bNearlyNullV(MTH_tdxReal x, MTH_tdxReal y, MTH_tdxReal z)
{
    return MEC_M_xAbs(x) < MEC_C_xNullTranslation && MEC_M_xAbs(y) < MEC_C_xNullTranslation
           && MEC_M_xAbs(z) < MEC_C_xNullTranslation;
}

/* 0x152690 : glissement le long d'un mur : le déplacement *p_stMove est projeté sur l'horizontale du mur
 * W = normale × haut (normée). Avec bSlide et le mode MEC_g_lWallSlideMode, la longueur glissée est celle du
 * déplacement (signe de la projection), atténuée quand on arrive presque de face. Une poussée de 1 % de la
 * longueur selon *p_stUp est ajoutée, et la matrice courante est translatée de *p_stOut.
 * EN: slide along a wall: movement *p_stMove is projected onto the horizontal of the wall
 * W = normal × up (normalized). With bSlide and mode MEC_g_lWallSlideMode, the slid length is that of the
 * movement (sign of the projection), attenuated when arriving almost head-on. A push of 1% of the
 * length along *p_stUp is added, and the current matrix is translated by *p_stOut. */
void MEC_fn_vWallObstacleManagement(MTH3D_tdstVector *p_stOut, DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stMove,
                                    MTH3D_tdstVector *p_stNormal, MTH3D_tdstVector *p_stUp, MTH_tdxReal xDT,
                                    ubiU8 bSlide)
{
    MTH_tdxReal xWx, xWy, xWz, xInv, xDot, xMx, xMy, xMz, xFacing, xSign, xLength, xUx, xUy, xUz, xPx, xPy, xPz;

    (void)xDT;
    if (MEC_M_bNearlyNull(p_stMove)) {
        p_stOut->xX = p_stOut->xY = p_stOut->xZ = MEC_C_xZero;
        return;
    }
    xWx = R3_FMS(p_stNormal->xY, p_stUp->xZ, p_stNormal->xZ * p_stUp->xY);
    xWz = R3_FMS(p_stNormal->xX, p_stUp->xY, p_stNormal->xY * p_stUp->xX);
    xWy = R3_FMS(p_stNormal->xZ, p_stUp->xX, p_stNormal->xX * p_stUp->xZ);
    if (MEC_M_bNearlyNullV(xWx, xWy, xWz)) {
        p_stOut->xX = p_stOut->xY = p_stOut->xZ = MEC_C_xZero;
        return;
    }
    xInv = MEC_C_xOne / (MTH_tdxReal)sqrt((double)(xWz * xWz + (xWx * xWx + xWy * xWy)));
    xWy = xWy * xInv;
    xWx = xWx * xInv;
    xWz = xWz * xInv;
    xDot = R3_FMA(xWz, p_stMove->xZ, R3_FMA(xWx, p_stMove->xX, xWy * p_stMove->xY));
    if (bSlide && MEC_g_lWallSlideMode == 1) {
        if (MEC_M_bNearlyNull(p_stMove)) {
            xMx = xMy = xMz = MEC_C_xZero;
        } else {
            xInv = MEC_C_xOne / (MTH_tdxReal)sqrt((double)(p_stMove->xZ * p_stMove->xZ
                                                          + (p_stMove->xX * p_stMove->xX + p_stMove->xY * p_stMove->xY)));
            xMx = xInv * p_stMove->xX;
            xMy = xInv * p_stMove->xY;
            xMz = xInv * p_stMove->xZ;
        }
        xFacing = MEC_M_xNeg(R3_FMA(xMz, p_stUp->xZ, R3_FMA(xMx, p_stUp->xX, xMy * p_stUp->xY)));
        /* signe de la projection (0 si elle est nulle) | EN: sign of the projection (0 if it is zero) */
        if (MEC_M_bIsZero(xDot))
            xSign = MEC_C_xZero;
        else
            xSign = R3_BitsFloat((R3_FloatBits(xDot) & 0x80000000u) | 0x3F800000u);
        xLength = (MTH_tdxReal)sqrt((double)(p_stMove->xZ * p_stMove->xZ
                                             + (p_stMove->xX * p_stMove->xX + p_stMove->xY * p_stMove->xY)))
                  * xSign;
        if (xFacing > MEC_C_xWallSlideCos)
            xLength = xLength * ((MEC_C_xOne - xFacing) / MEC_C_xWallSlideRange);
    } else {
        xLength = xDot;
    }
    p_stOut->xX = xLength * xWx;
    p_stOut->xY = xLength * xWy;
    p_stOut->xZ = xLength * xWz;
    xUx = p_stUp->xX;
    xUy = p_stUp->xY;
    xUz = p_stUp->xZ;
    /* poussée selon l'axe haut : la longueur de *p_stOut est recalculée pour chaque composante
     * EN: push along the up axis: the length of *p_stOut is recomputed for each component */
    xPx = xUx * (MEC_C_xWallPushRatio * (MTH_tdxReal)sqrt((double)(p_stOut->xZ * p_stOut->xZ
                                                                   + (p_stOut->xX * p_stOut->xX + p_stOut->xY * p_stOut->xY))));
    xPy = xUy * (MEC_C_xWallPushRatio * (MTH_tdxReal)sqrt((double)(p_stOut->xZ * p_stOut->xZ
                                                                   + (p_stOut->xX * p_stOut->xX + p_stOut->xY * p_stOut->xY))));
    xPz = xUz * (MEC_C_xWallPushRatio * (MTH_tdxReal)sqrt((double)(p_stOut->xZ * p_stOut->xZ
                                                                   + (p_stOut->xX * p_stOut->xX + p_stOut->xY * p_stOut->xY))));
    p_stOut->xX = p_stOut->xX + xPx;
    p_stOut->xY = p_stOut->xY + xPy;
    p_stOut->xZ = p_stOut->xZ + xPz;
    MAT_fn_vTranslate(&p_stDyn->m_stCurrentMatrix, p_stOut);
}

#define MEC_C_xAdjustDamping 0.9900000095367432f
#define MEC_C_xWaterAdjust 0.009999999776482582f
#define MEC_C_ulObsFlagPass1 0x00000001u         /* m_ulFlags : obstacle traité au premier passage (supposé)
                                                  * EN: m_ulFlags: obstacle processed on the first pass (assumed) */

/* 0x1548e0 : vecteur d'ajustement de la position (*p_stOut) à partir des translations de collision des
 * obstacles (×0,99), en deux passages (bits 1 puis 2 de m_ulFlags) : la première translation est prise
 * telle quelle, les suivantes ajoutent leur composante hors de la direction déjà retenue. Au-delà de lFirst,
 * seuls les obstacles d'instant négatif comptent ; au second passage, l'obstacle d'un personnage principal
 * arrête tout si MEC_g_bStopAtMainActor. Une eau éventuelle (première rencontrée) recale le vecteur sur sa
 * surface. Rend 0 si deux translations se sont opposées (« v » dans le nom, mais un résultat est rendu).
 *
 * EN: position adjustment vector (*p_stOut) from the collision translations of the
 * obstacles (×0.99), in two passes (bits 1 then 2 of m_ulFlags): the first translation is taken
 * as is, the following ones add their component outside the direction already retained. Beyond lFirst,
 * only obstacles with a negative instant count; on the second pass, a main character's obstacle
 * stops everything if MEC_g_bStopAtMainActor. A water, if any (first met), readjusts the vector onto its
 * surface. Returns 0 if two translations opposed each other ("v" in the name, but a result is returned). */
ACP_tdxBool MEC_fn_vComputeAdjustVector(MTH3D_tdstVector *p_stOut, DNM_stDynamics *p_stDyn, ubiS32 lNbObs,
                                        DNM_stMecObstacle *a_stObs, ubiS32 lFirst)
{
    DNM_stMecObstacle *p_stObs, *p_stWater = NULL;
    HIE_tdstSuperObject *hActor;
    MTH3D_tdstVector stT, stDir, stN;
    MTH_tdxReal xOutX, xInv, xDot;
    ACP_tdxBool bFirstDone = 0, bOpposed = 0, bContinue;
    ubiU32 ulPass;
    ubiS32 i;

    (void)p_stDyn;
    p_stOut->xX = p_stOut->xY = p_stOut->xZ = MEC_C_xZero;
    for (i = 0, p_stObs = a_stObs; i < lNbObs && p_stWater == NULL; i++, p_stObs++) {
        if (p_stObs->m_xType != DNM_C_xObsDeleted
            && MEC_M_bGameMaterialHas(p_stObs->m_hCollidedMaterial, GMT_C_xIdBackFaceKept)
            && MEC_M_bGameMaterialHas(p_stObs->m_hMyMaterial, GMT_C_xIdBackFaceKept))
            p_stWater = p_stObs;
    }
    for (ulPass = 1; ulPass <= 2; ulPass++) {
        bContinue = 1;
        for (i = 0, p_stObs = a_stObs; i < lNbObs && bContinue; i++, p_stObs++) {
            if ((ulPass & p_stObs->m_ulFlags) != ulPass)
                continue;
            for (hActor = p_stObs->m_hSupObj; hActor != NULL && hActor->ulTypeOfLinkedObject != HIE_C_ulActor;
                 hActor = hActor->hFather)
                ;
            if (ulPass == 2 && MEC_g_bStopAtMainActor != 0 && (hActor == NULL || MEC_fn_bMainActor(hActor))) {
                bContinue = 0;
                continue;
            }
            if (i > lFirst && !(p_stObs->m_xRate < MEC_C_xZero))
                continue;
            if (p_stObs->m_xType == DNM_C_xObsDeleted)
                continue;
            if (MEC_M_bGameMaterialHas(p_stObs->m_hCollidedMaterial, GMT_C_xIdBackFaceKept)
                && MEC_M_bGameMaterialHas(p_stObs->m_hMyMaterial, GMT_C_xIdBackFaceKept))
                continue;
            if (!bFirstDone) {
                bFirstDone = 1;
                R3_CopyWord(&p_stOut->xX, &p_stObs->m_stTranslation.xX);
                R3_CopyWord(&p_stOut->xY, &p_stObs->m_stTranslation.xY);
                R3_CopyWord(&p_stOut->xZ, &p_stObs->m_stTranslation.xZ);
                stT.xX = MEC_C_xAdjustDamping * p_stOut->xX;
                stT.xY = MEC_C_xAdjustDamping * p_stOut->xY;
                stT.xZ = MEC_C_xAdjustDamping * p_stOut->xZ;
                *p_stOut = stT;
                continue;
            }
            xOutX = p_stOut->xX;
            R3_CopyWord(&stT.xX, &p_stObs->m_stTranslation.xX);
            R3_CopyWord(&stT.xY, &p_stObs->m_stTranslation.xY);
            R3_CopyWord(&stT.xZ, &p_stObs->m_stTranslation.xZ);
            stT.xY = MEC_C_xAdjustDamping * stT.xY;
            stT.xX = stT.xX * MEC_C_xAdjustDamping;
            stT.xZ = MEC_C_xAdjustDamping * stT.xZ;
            if (MEC_M_bNearlyNullV(xOutX, p_stOut->xY, p_stOut->xZ)) {
                R3_CopyWord(&stDir.xX, &p_stOut->xX);
                R3_CopyWord(&stDir.xY, &p_stOut->xY);
                R3_CopyWord(&stDir.xZ, &p_stOut->xZ);
            } else {
                xInv = MEC_C_xOne / (MTH_tdxReal)sqrt((double)(p_stOut->xZ * p_stOut->xZ
                                                              + (p_stOut->xX * p_stOut->xX + p_stOut->xY * p_stOut->xY)));
                stDir.xX = xInv * p_stOut->xX;
                stDir.xY = xInv * p_stOut->xY;
                stDir.xZ = xInv * p_stOut->xZ;
            }
            xDot = R3_FMA(stDir.xZ, stT.xZ, R3_FMA(stDir.xX, stT.xX, stDir.xY * stT.xY));
            if (xDot > MEC_C_xZero) {
                if (!(xDot < (MTH_tdxReal)sqrt((double)(p_stOut->xZ * p_stOut->xZ
                                                        + (p_stOut->xX * p_stOut->xX + p_stOut->xY * p_stOut->xY))))) {
                    R3_CopyWord(&p_stOut->xX, &stT.xX);
                    R3_CopyWord(&p_stOut->xY, &stT.xY);
                    R3_CopyWord(&p_stOut->xZ, &stT.xZ);
                    continue;
                }
            } else {
                bOpposed = 1;
                if (ulPass != 1)
                    continue;
            }
            stT.xX = p_stOut->xX + (stT.xX - xDot * stDir.xX);
            stT.xY = p_stOut->xY + (stT.xY - xDot * stDir.xY);
            stT.xZ = p_stOut->xZ + (stT.xZ - xDot * stDir.xZ);
            *p_stOut = stT;
        }
    }
    if (p_stWater != NULL) {
        xInv = MEC_C_xOne / (MTH_tdxReal)sqrt((double)(p_stWater->m_stNorm.xZ * p_stWater->m_stNorm.xZ
                                                      + (p_stWater->m_stNorm.xX * p_stWater->m_stNorm.xX
                                                         + p_stWater->m_stNorm.xY * p_stWater->m_stNorm.xY)));
        stN.xY = xInv * p_stWater->m_stNorm.xY;
        stN.xX = xInv * p_stWater->m_stNorm.xX;
        stN.xZ = xInv * p_stWater->m_stNorm.xZ;
        xDot = R3_FMA(stN.xZ, p_stOut->xZ, R3_FMA(stN.xX, p_stOut->xX, stN.xY * p_stOut->xY)) - MEC_C_xWaterAdjust;
        stT.xX = p_stOut->xX - xDot * stN.xX;
        stT.xY = p_stOut->xY - xDot * stN.xY;
        stT.xZ = p_stOut->xZ - xDot * stN.xZ;
        *p_stOut = stT;
        stT.xX = stT.xX + p_stWater->m_stTranslation.xX;
        stT.xY = stT.xY + p_stWater->m_stTranslation.xY;
        stT.xZ = stT.xZ + p_stWater->m_stTranslation.xZ;
        *p_stOut = stT;
    }
    return !bOpposed;
}

#define DNM_C_ulEndFlagFalling 0x00000040u      /* ulEndFlags : l'acteur bascule au bord (supposé)
                                                 * EN: ulEndFlags: the actor tips over at the edge (assumed) */
#define DNM_C_ulEndFlagNoFall 0x00000100u       /* ulEndFlags : pas de chute au bord (supposé)
                                                 * EN: ulEndFlags: no fall at the edge (assumed) */
#define DNM_C_ulObsFlagNoEdge 0x00000004u       /* m_ulFlags : obstacle sans analyse d'arête (supposé)
                                                 * EN: m_ulFlags: obstacle without edge analysis (assumed) */
#define MEC_C_xEdgeSlideMin 0.5f
#define MEC_C_xEdgeSameNormal 0.7070000171661377f
#define MEC_C_xEdgeMaxDirZ 0.9847999811172485f
#define MEC_C_lEdgeMinFrames 10                 /* trames d'analyse avant de basculer sans bord de type 8
                                                 * EN: analysis frames before tipping without a type 8 rim */

/* Les deux points sont-ils confondus à 0,001 près ? | EN: Are the two points coincident within 0.001? */
static inline ACP_tdxBool MEC_M_bSamePoint(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB)
{
    return MEC_M_bNearlyNullV(p_stA->xX - p_stB->xX, p_stA->xY - p_stB->xY, p_stA->xZ - p_stB->xZ);
}

/* 0x154150 : l'acteur posé sur une arête (obstacle de référence, sol de type 7 ou 8 ; à défaut le premier sol
 * de ce type) doit-il basculer ? Conditions : pas d'autre sol au même point (au plus un), aucun sol d'un autre
 * type, les murs ne le retiennent pas, la direction centre de zone -> contact n'est pas verticale. La
 * translation de chute (m_stFallTranslation) est alors le rayon de la zone dans cette direction horizontale.
 * EN: must the actor resting on an edge (reference obstacle, ground of type 7 or 8; failing that the first
 * ground of this type) tip over? Conditions: no other ground at the same point (one at most), no ground of
 * another type, the walls do not hold it back, the direction zone center -> contact is not vertical. The
 * fall translation (m_stFallTranslation) is then the zone radius in this horizontal direction. */
void MEC_fn_vEdgeAnalysis(DNM_stDynamics *p_stDyn, ubiS32 lNbObs, DNM_stMecObstacle *a_stObs,
                          DNM_stMecObstacle *p_stRefObs)
{
    DNM_stMecObstacle *p_stObs, *p_stEdge = NULL;
    MTH3D_tdstVector stContact, stDir, stE;
    MTH_tdxReal xInv, xSx, xSy, xSz, xRadius;
    ACP_tdxBool bEdge = 0;
    ubiS32 i, lNbSamePoint = 0;

    p_stDyn->ulEndFlags &= ~DNM_C_ulEndFlagFalling;
    if (p_stRefObs == NULL) {
        for (i = 0, p_stObs = a_stObs; i < lNbObs && p_stRefObs == NULL; i++, p_stObs++) {
            if (p_stObs->m_xType == DNM_C_xObsDeleted || !MEC_fn_bGroundNormal(p_stDyn, &p_stObs->m_stNorm))
                continue;
            if (!MEC_M_bIsType7Or8(p_stObs->m_xType))
                return;
            p_stRefObs = p_stObs;
        }
        if (p_stRefObs == NULL)
            return;
    } else if (!MEC_M_bIsType7Or8(p_stRefObs->m_xType)) {
        return;
    }
    if ((p_stRefObs->m_ulFlags & DNM_C_ulObsFlagNoEdge) == DNM_C_ulObsFlagNoEdge)
        return;
    R3_CopyWord(&stContact.xX, &p_stRefObs->m_stContact.xX);
    R3_CopyWord(&stContact.xY, &p_stRefObs->m_stContact.xY);
    R3_CopyWord(&stContact.xZ, &p_stRefObs->m_stContact.xZ);
    stDir.xY = (p_stRefObs->m_stZoneCenter.xY + p_stRefObs->m_stTranslation.xY) - stContact.xY;
    stDir.xX = (p_stRefObs->m_stZoneCenter.xX + p_stRefObs->m_stTranslation.xX) - stContact.xX;
    stDir.xZ = (p_stRefObs->m_stZoneCenter.xZ + p_stRefObs->m_stTranslation.xZ) - stContact.xZ;
    xInv = MEC_C_xOne / (MTH_tdxReal)sqrt((double)(stDir.xZ * stDir.xZ + (stDir.xX * stDir.xX + stDir.xY * stDir.xY)));
    stDir.xX = stDir.xX * xInv;
    stDir.xY = xInv * stDir.xY;
    stDir.xZ = xInv * stDir.xZ;
    for (i = 0, p_stObs = a_stObs; i < lNbObs; i++, p_stObs++) {
        if (p_stObs == p_stRefObs || p_stObs->m_xType == DNM_C_xObsDeleted)
            continue;
        if (MEC_fn_bGroundNormal(p_stDyn, &p_stObs->m_stNorm)) {
            if (!MEC_M_bIsType7Or8(p_stObs->m_xType))
                return;
            if (MEC_M_bSamePoint(&stContact, &p_stObs->m_stContact))
                lNbSamePoint++;
            continue;
        }
        if (p_stObs->m_xType == DNM_C_xObsType8) {
            if (!MEC_M_bSamePoint(&stContact, &p_stObs->m_stContact))
                continue;
            if (p_stDyn->m_xPreviousSlide > MEC_C_xEdgeSlideMin
                && R3_FMA(p_stRefObs->m_stNorm.xZ, p_stObs->m_stNorm.xZ,
                          R3_FMA(p_stRefObs->m_stNorm.xX, p_stObs->m_stNorm.xX,
                                 p_stRefObs->m_stNorm.xY * p_stObs->m_stNorm.xY))
                       > MEC_C_xEdgeSameNormal)
                return;
            if (p_stEdge == NULL
                && R3_FMA(p_stObs->m_stNorm.xZ, stDir.xZ,
                          R3_FMA(p_stObs->m_stNorm.xX, stDir.xX, p_stObs->m_stNorm.xY * stDir.xY))
                       > MEC_C_xZero) {
                p_stEdge = p_stObs;
                bEdge = 1;
            }
            continue;
        }
        if (MEC_fn_bWallNormal(p_stDyn, &p_stObs->m_stNorm) && p_stObs->m_xType != DNM_C_xObsType7) {
            stE.xY = stContact.xY - p_stObs->m_stContact.xY;
            stE.xX = stContact.xX - p_stObs->m_stContact.xX;
            stE.xZ = stContact.xZ - p_stObs->m_stContact.xZ;
            if (R3_FMA(p_stRefObs->m_stNorm.xZ, stE.xZ,
                       R3_FMA(p_stRefObs->m_stNorm.xX, stE.xX, p_stRefObs->m_stNorm.xY * stE.xY))
                    < MEC_C_xZero
                && R3_FMA(p_stObs->m_stNorm.xZ, stE.xZ,
                          R3_FMA(p_stObs->m_stNorm.xX, stE.xX, p_stObs->m_stNorm.xY * stE.xY))
                       < -MEC_C_xNullTranslation)
                return;
        }
    }
    if (!(lNbSamePoint < 2))
        return;
    if (bEdge) {
        xSx = p_stRefObs->m_stNorm.xX + p_stEdge->m_stNorm.xX;
        xSy = p_stRefObs->m_stNorm.xY + p_stEdge->m_stNorm.xY;
        xSz = p_stRefObs->m_stNorm.xZ + p_stEdge->m_stNorm.xZ;
        if (!MEC_M_bNearlyNullV(xSx, xSy, xSz)) {
            xInv = MEC_C_xOne / (MTH_tdxReal)sqrt((double)(xSz * xSz + (xSx * xSx + xSy * xSy)));
            xSy = xSy * xInv;
            xSx = xSx * xInv;
            xSz = xSz * xInv;
            if (R3_FMA(stDir.xZ, xSz, R3_FMA(stDir.xX, xSx, stDir.xY * xSy)) < MEC_C_xZero)
                return;
        }
    }
    if (!(stDir.xZ < MEC_C_xEdgeMaxDirZ))
        return;
    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagNoFall)
        return;
    if (!bEdge && !(MEC_g_lCliffAnalysisCounter < MEC_C_lEdgeMinFrames))
        return;
    p_stDyn->ulEndFlags |= DNM_C_ulEndFlagFalling;
    MEC_g_lCliffAnalysisCounter = 0;
    if (!(p_stDyn->ulEndFlags & DNM_C_ulEndFlagOnPlatform))
        return;
    xRadius = p_stRefObs->m_xZoneRadius;
    stDir.xZ = MEC_C_xZero;
    if (!MEC_M_bNearlyNull(&stDir)) {
        xInv = MEC_C_xOne / (MTH_tdxReal)sqrt((double)(stDir.xZ * stDir.xZ + (stDir.xX * stDir.xX + stDir.xY * stDir.xY)));
        stE.xX = stDir.xX * xInv * xRadius;
        stE.xY = xRadius * (xInv * stDir.xY);
        stE.xZ = xRadius * (xInv * stDir.xZ);
        stDir = stE;
    } else {
        stDir.xX = stDir.xY = stDir.xZ = MEC_C_xZero;
    }
    R3_CopyWord(&p_stDyn->m_stFallTranslation.xX, &stDir.xX);
    R3_CopyWord(&p_stDyn->m_stFallTranslation.xY, &stDir.xY);
    R3_CopyWord(&p_stDyn->m_stFallTranslation.xZ, &stDir.xZ);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
extern char r3n_COL_g_a_stStaticObstacles[] __asm__(R3_ASM_NAME("COL_g_a_stStaticObstacles"));
DNM_stMecObstacle *CAM_g_d_stCollisionObstacles = (void *)r3n_COL_g_a_stStaticObstacles;   /* données+0x10e98 */
ubiU8 MEC_g_bStopAtMainActor = 0x1u;   /* données+0x10e9c */
ubiS32 MEC_g_lBackFaceCounter;   /* données+0x1ef1e8 */
ubiS32 MEC_g_lCliffAnalysisCounter;   /* données+0x1ef1d8 */
ubiS32 MEC_g_lWallSlideMode;   /* données+0x1ef1bc */
MEC_tdstCollideState MEC_g_stCollideState;   /* données+0x1eeee8 */
MTH3D_tdstVector MEC_g_stFrameMove;   /* données+0x1ef1dc */
MTH_tdxReal MEC_g_xBackFaceHeight;   /* données+0x1ef1ec */
#endif /* R3_NATIVE */
