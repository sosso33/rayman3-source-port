/*
 * mec_mechanics_v8.c — module MEC, mécanique de base d'un acteur pour une image (vague 8) :
 * MEC_p_stDynamicsBaseMechanics (vitesses, déplacement, gestion des obstacles selon le mode, plate-forme, compte
 * rendu), gestion au sol ; vague 12 : nage (MEC_fn_vSwimObstacleManagement) et réponse de la collision de base
 * (MEC_fn_vCollideBaseMechanic).
 *
 * Noms des bits : ceux de mec.h quand ils existent, sinon ci-dessous (supposés d'après l'usage).
 *
 * EN: mec_mechanics_v8.c — MEC module, basic mechanics of an actor for one frame (wave 8):
 * MEC_p_stDynamicsBaseMechanics (speeds, movement, obstacle handling according to mode, platform, report),
 * ground handling; wave 12: swimming (MEC_fn_vSwimObstacleManagement) and basic collision response
 * (MEC_fn_vCollideBaseMechanic).
 *
 * Bit names: those of mec.h when they exist, otherwise below (assumed from usage).
 */
#include "mec.h"
#include "../platform/r3_port.h"
#include "../gam/gam_engine_struct.h"

/* ulFlags */
#define MEC_C_ulFlagSetFrameTranslation 0x00000001u /* déplacement de l'animation appliqué tel quel
                                                     * EN: animation movement applied as is */
#define MEC_C_ulFlagBaseCollision 0x00000002u       /* collision « de base » (MEC_fn_vBaseObstacleManagement)
                                                     * EN: "basic" collision (MEC_fn_vBaseObstacleManagement) */
#define MEC_C_ulFlagGravity 0x00000004u
#define MEC_C_ulFlagTilt 0x00000008u                /* inclinaison (MEC_fn_vAddTiltSpeed)
                                                     * EN: tilt (MEC_fn_vAddTiltSpeed) */
#define MEC_C_ulFlagGroundCollision 0x00000020u     /* collision au sol (MEC_fn_vGroundObstacleManagement)
                                                     * EN: ground collision (MEC_fn_vGroundObstacleManagement) */
#define MEC_C_ulFlagSpeedLimit 0x00000200u
#define MEC_C_ulFlagStream 0x00000800u              /* courant (m_xStreamPriority 0 : avant l'inertie, 1 : après)
                                                     * EN: current (m_xStreamPriority 0: before inertia, 1: after) */
#define MEC_C_ulFlagAdjustScale 0x00002000u
#define MEC_C_ulFlagsImpose (DNM_C_ulFlagImposeX | DNM_C_ulFlagImposeY | DNM_C_ulFlagImposeZ)
#define MEC_C_ulFlagsPropose (DNM_C_ulFlagProposeX | DNM_C_ulFlagProposeY | DNM_C_ulFlagProposeZ)
#define MEC_C_ulFlagsAdd (DNM_C_ulFlagAddX | DNM_C_ulFlagAddY | DNM_C_ulFlagAddZ)
#define MEC_C_ulFlagsClearedAfterFrame 0x03FFC000u  /* demandes de vitesse de l'image (bits 14 à 25)
                                                     * EN: speed requests of the frame (bits 14 to 25) */
#define MEC_C_ulFlagGiCollision 0x00000010u         /* collision plafond « Gi » (DNM_C_ulFlagCollideGi de mec.c)
                                                     * EN: "Gi" ceiling collision (DNM_C_ulFlagCollideGi of mec.c) */
#define MEC_C_ulFlagClimbCollision 0x00000040u      /* escalade (DNM_C_ulFlagCollideClimb de mec.c)
                                                     * EN: climbing (DNM_C_ulFlagCollideClimb of mec.c) */
/* ulEndFlags */
#define MEC_C_ulEndFlagCollide 0x00000002u          /* collision active (compteur m_cCollideCounter)
                                                     * EN: collision active (counter m_cCollideCounter) */
#define MEC_C_ulEndFlagPlatform 0x00000004u         /* matrices de plate-forme tenues (m_stComplexMatrix1/2)
                                                     * EN: platform matrices maintained (m_stComplexMatrix1/2) */
#define MEC_C_ulEndFlagCancelTilt 0x00000010u
#define MEC_C_ulEndFlagsClearedBeforeMove 0x00000060u
#define MEC_C_ulEndFlagReset 0x00000080u            /* matrices reprises de l'acteur (première image, supposé)
                                                     * EN: matrices taken from the actor (first frame, assumed) */
#define MEC_C_ulEndFlagOnlyBaseCollision 0x00000200u /* mécanique réduite : vitesse précédente et collision de base
                                                      * EN: reduced mechanics: previous speed and basic collision */
#define MEC_C_ulEndFlagKeepScale 0x00001000u
#define MEC_C_ulEndFlagBit13 0x00002000u            /* posé à chaque image (rôle inconnu)
                                                     * EN: set on every frame (unknown role) */
#define MEC_C_ulEndFlagSwim 0x00100000u
#define MEC_C_ulEndFlagSlide 0x00020000u            /* le sol fait glisser (MEC_fn_xGetSlide non nul)
                                                     * EN: the ground causes sliding (MEC_fn_xGetSlide non-zero) */
#define MEC_C_ulEndFlagMatrixChanged 0x01000000u    /* matrice de l'acteur réécrite cette image
                                                     * EN: actor's matrix rewritten this frame */
#define MEC_C_ulEndFlagBit27 0x08000000u
/* compte rendu | EN: report */
#define MEC_C_ulSurfaceStateCharacter 0x00000080u
#define MEC_C_ulSurfaceStateWasCharacter 0x00010000u /* état courant d'une image où l'acteur touchait un perso
                                                      * EN: current state of a frame in which the actor was touching
                                                      * a character */
#define MEC_C_ulCustomBitRefreshHierarchy 0x00000002u
#define MEC_C_ulCollideStateGroundBit 0x00000001u
#define MEC_C_lImposeRotationFromFlags (-1)         /* MEC_fn_vPlatformUpdate : lire ulFlags au moment du choix
                                                     * EN: MEC_fn_vPlatformUpdate: read ulFlags at the moment of the
                                                     * choice */
#define MEC_C_lBackFaceCounterMax 10
#define MEC_C_ucFrequencyEveryFrame 1

#define MEC_C_xZero 0.0f
#define MEC_C_xOne 1.0f
#define MEC_C_xScaleEpsilon 0.0010000000474974513f

extern ubiS32 MEC_g_bGravityAfterSpeeds;
extern ubiU8 MEC_g_ucUnknown1ef1b8;
extern MTH_tdxReal MEC_g_xClimbSpeedLimit;
extern MTH_tdxReal MEC_g_xMechanicParam327;
extern MTH_tdxReal MEC_g_xMechanicParam328;

ACP_tdxBool fn_bGetCharacterForceCollisionWhenNotMoving(HIE_tdstSuperObject *hSO);
ubiU8 fn_ucCollSetGetCollComputeFrequencySO(HIE_tdstSuperObject *hCharacter);
void MEC_fn_vTranslateMatrixOff(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stTranslation);
void MEC_fn_vGroundObstacleManagement(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MTH_tdxReal xDT);
void MEC_fn_vSwimObstacleManagement(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MTH_tdxReal xDT);

#define MEC_M_Translation(p_stT) ((p_stT)->stTransformMatrix.stCol_3)

/* |x| par le bit de signe | EN: |x| via the sign bit */
static inline MTH_tdxReal MEC_M_xAbsBits(MTH_tdxReal x)
{
    return R3_BitsFloat(R3_FloatBits(x) & 0x7FFFFFFFu);
}

/* Copie mot à mot d'un vecteur | EN: Word-by-word copy of a vector */
static void MEC_fn_vCopyWords(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc)
{
    R3_CopyWord(&p_stDst->xX, &p_stSrc->xX);
    R3_CopyWord(&p_stDst->xY, &p_stSrc->xY);
    R3_CopyWord(&p_stDst->xZ, &p_stSrc->xZ);
}

/* Collision de base, en lNb sous-pas (MEC_fn_vSlowMode … MEC_fn_vNormalMode)
 * EN: Basic collision, in lNb substeps (MEC_fn_vSlowMode … MEC_fn_vNormalMode) */
static void MEC_fn_vBaseCollisionSteps(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MTH_tdxReal xDT)
{
    ubiS32 lNb, i;

    lNb = MEC_fn_lComputeCall(p_stDyn, hSO, xDT, MEC_g_xMechanicParam327);
    MEC_fn_vSlowMode(p_stDyn, lNb);
    MEC_fn_vBaseObstacleManagement(p_stDyn, hSO, xDT);
    for (i = 1; i < lNb; i++) {
        MEC_fn_vRepeatMove(p_stDyn);
        MEC_fn_vBaseObstacleManagement(p_stDyn, hSO, xDT);
    }
    MEC_fn_vNormalMode(p_stDyn, lNb);
}

/* Si la collision est calculée moins d'une image sur deux, la translation de collision est la position courante
 * EN: If collision is computed less than one frame out of two, the collision translation is the current
 * position */
static void MEC_fn_vKeepCollisionTranslation(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO)
{
    if (fn_ucCollSetGetCollComputeFrequencySO(hSO) > MEC_C_ucFrequencyEveryFrame)
        MEC_fn_vCopyWords(&p_stDyn->m_stCollisionTranslation,
                          (MTH3D_tdstVector *)&MEC_M_Translation(&p_stDyn->m_stCurrentMatrix));
}

/* Gestion des obstacles selon le mode : plafond « Gi », escalade (arrêt sous la vitesse limite), sol (sous-pas),
 * nage, collision de base
 * EN: Obstacle handling according to mode: "Gi" ceiling, climbing (stop below the limit speed), ground
 * (substeps), swimming, basic collision */
static void MEC_fn_vObstacleManagement(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MTH_tdxReal xDT)
{
    ubiU32 ulFlags = p_stDyn->ulFlags;

    if (ulFlags & MEC_C_ulFlagGiCollision) {
        MEC_fn_vGiObstacleManagement(p_stDyn, hSO, xDT);
    } else if (ulFlags & MEC_C_ulFlagClimbCollision) {
        MTH3D_tdstVector *p_stSpeed = &p_stDyn->m_stPreviousSpeed;
        MAT_tdstTransformation *p_stCur = &p_stDyn->m_stCurrentMatrix;

        MEC_fn_vClimbObstacleManagement(p_stDyn, hSO, xDT);
        if ((MTH_tdxReal)sqrt(p_stSpeed->xZ * p_stSpeed->xZ + (p_stSpeed->xX * p_stSpeed->xX
                                                                + p_stSpeed->xY * p_stSpeed->xY))
            < MEC_g_xClimbSpeedLimit) {
            /* trop lent : l'acteur reste sur place | EN: too slow: the actor stays in place */
            if (p_stCur->eType == MAT_C_ucIdentityMatrix)
                p_stCur->eType = MAT_C_ucTranslation;
            MEC_fn_vCopyWords((MTH3D_tdstVector *)&MEC_M_Translation(p_stCur),
                              (MTH3D_tdstVector *)&MEC_M_Translation(&p_stDyn->m_stPreviousMatrix));
            MEC_M_Translation(p_stCur).xW = MEC_C_xOne;
            p_stSpeed->xX = MEC_C_xZero;
            p_stSpeed->xY = MEC_C_xZero;
            p_stSpeed->xZ = MEC_C_xZero;
        }
    } else if (ulFlags & MEC_C_ulFlagGroundCollision) {
        ubiS32 lNb, i;

        lNb = MEC_fn_lComputeCall(p_stDyn, hSO, xDT, MEC_g_xMechanicParam328);
        MEC_fn_vSlowMode(p_stDyn, lNb);
        MEC_fn_vGroundObstacleManagement(p_stDyn, hSO, xDT);
        for (i = 1; i < lNb; i++) {
            MEC_g_lWallSlideMode = 0;
            MEC_fn_vRepeatMove(p_stDyn);
            MEC_fn_vGroundObstacleManagement(p_stDyn, hSO, xDT);
        }
        MEC_fn_vNormalMode(p_stDyn, lNb);
    } else if (p_stDyn->ulEndFlags & MEC_C_ulEndFlagSwim) {
        MEC_fn_vSwimObstacleManagement(p_stDyn, hSO, xDT);
    } else if (ulFlags & MEC_C_ulFlagBaseCollision) {
        MEC_fn_vBaseCollisionSteps(p_stDyn, hSO, xDT);
    }
}

/* Matrice de l'acteur déplacée : hiérarchie rafraîchie ; une plate-forme met à jour les acteurs qu'elle porte
 * (avec l'inverse de la matrice de départ si la rotation est imposée — lImposeRotation, ou ulFlags lu après le
 * rafraîchissement —, sinon l'inverse de la matrice de
 * référence, calculé au besoin) ; un objet au bit personnalisé 0x2 rafraîchit seulement sa hiérarchie
 * EN: Actor's matrix moved: hierarchy refreshed; a platform updates the actors it carries
 * (with the inverse of the starting matrix if the rotation is imposed — lImposeRotation, or ulFlags read
 * after
 * the refresh —, otherwise the inverse of the reference matrix, computed if needed); an object with custom
 * bit 0x2 only refreshes its hierarchy */
static void MEC_fn_vPlatformUpdate(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, ubiS32 lImposeRotation,
                                   MAT_tdstTransformation *p_stStart, MAT_tdstTransformation *p_stRef,
                                   MAT_tdstTransformation *p_stInvRef)
{
    MAT_tdstTransformation stInvStart;
    MAT_tdstTransformation *p_stInv;

    if (fn_bStandardGameIsAPlatform(hSO)) {
        if (MAT_fn_bAreEquivalent(&p_stDyn->m_stPreviousMatrix, &p_stDyn->m_stCurrentMatrix))
            return;
        HIE_fn_vRefreshHierarchy(hSO);
        if (lImposeRotation == MEC_C_lImposeRotationFromFlags)
            lImposeRotation = (p_stDyn->ulFlags & DNM_C_ulFlagImposeRotation) ? 1 : 0;
        if (lImposeRotation != 0) {
            p_stInv = &stInvStart;
            MAT_fn_vInvert(p_stInv, p_stStart);
        } else {
            if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagComputeInverse) {
                MAT_fn_vInvert(p_stInvRef, p_stRef);
                p_stDyn->ulEndFlags &= ~DNM_C_ulEndFlagComputeInverse;
            }
            p_stInv = p_stInvRef;
        }
        MEC_fn_vUpdatePlatform(p_stDyn, hSO, p_stStart, p_stInv);
    } else if (fn_ulStandardGameGetCustomBitsSO(hSO) & MEC_C_ulCustomBitRefreshHierarchy) {
        if (!MAT_fn_bAreEquivalent(&p_stDyn->m_stPreviousMatrix, &p_stDyn->m_stCurrentMatrix))
            HIE_fn_vRefreshHierarchy(hSO);
    }
}

/* Vitesses de l'image (passe unique) : déplacement de l'animation, vitesses proposées, courant, inertie,
 * gravité, vitesses imposées et ajoutées, rotation imposée, limite de vitesse ; puis translation d'inertie
 * EN: Speeds of the frame (single pass): animation movement, proposed speeds, current, inertia,
 * gravity, imposed and added speeds, imposed rotation, speed limit; then inertia translation */
static void MEC_fn_vComputeFrameSpeeds(DNM_stDynamics *p_stDyn, MTH_tdxReal xDT, MAT_tdstTransformation *p_stRef,
                                       MAT_tdstTransformation *p_stInvRef, MAT_tdstTransformation *p_stComplex2)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    ubiS32 lPass;

    for (lPass = 0; lPass < 1; lPass++) {
        if (p_stDyn->ulFlags & MEC_C_ulFlagSetFrameTranslation) {
            MTH_tdxReal xRatio = xDT / p_stEngine->xFrameLength;

            p_stDyn->m_stSpeedAnim.xX = xRatio * p_stDyn->m_stSpeedAnim.xX;
            p_stDyn->m_stSpeedAnim.xY = xRatio * p_stDyn->m_stSpeedAnim.xY;
            p_stDyn->m_stSpeedAnim.xZ = xRatio * p_stDyn->m_stSpeedAnim.xZ;
            MEC_fn_vSetInitialFrameTranslation(p_stDyn, &p_stDyn->m_stSpeedAnim);
        }
        if (p_stDyn->ulFlags & MEC_C_ulFlagsPropose)
            MEC_fn_vProposeSpeed(p_stDyn, xDT, p_stRef, p_stInvRef);
        if ((p_stDyn->ulFlags & MEC_C_ulFlagStream) && p_stDyn->m_xStreamPriority == MEC_C_xZero)
            MEC_fn_vAddStream(p_stDyn, xDT, 1);
        MEC_fn_vInertia(p_stDyn, xDT, p_stRef, p_stInvRef);
        if (MEC_g_bGravityAfterSpeeds == 0) {
            if (p_stDyn->ulFlags & MEC_C_ulFlagGravity)
                MEC_fn_vGravitySpeed(p_stDyn, xDT);
        } else if ((p_stDyn->ulFlags & MEC_C_ulFlagGravity) && !(p_stDyn->ulEndFlags & DNM_C_ulEndFlagNoGravity)) {
            /* chute appliquée directement à la position | EN: fall applied directly to the position */
            MTH_tdxReal xZ = MEC_M_Translation(&p_stDyn->m_stPreviousMatrix).xZ
                             + p_stDyn->m_stPreviousSpeed.xZ * xDT;

            if (p_stDyn->m_stCurrentMatrix.eType == MAT_C_ucIdentityMatrix)
                p_stDyn->m_stCurrentMatrix.eType = MAT_C_ucTranslation;
            MEC_M_Translation(&p_stDyn->m_stCurrentMatrix).xZ = xZ;
        }
        if (p_stDyn->ulFlags & MEC_C_ulFlagsImpose) {
            MEC_fn_vImposeSpeed(p_stDyn, xDT, p_stRef, p_stInvRef);
            if (MEC_g_bGravityAfterSpeeds != 0 && lPass != 0 && !(p_stDyn->ulEndFlags & DNM_C_ulEndFlagNoGravity)) {
                /* jamais exécuté : une seule passe | EN: never executed: a single pass */
                MTH_tdxReal xZ = MEC_M_Translation(&p_stDyn->m_stPreviousMatrix).xZ
                                 + p_stDyn->m_stPreviousSpeed.xZ * xDT;

                if (p_stDyn->m_stCurrentMatrix.eType == MAT_C_ucIdentityMatrix)
                    p_stDyn->m_stCurrentMatrix.eType = MAT_C_ucTranslation;
                MEC_M_Translation(&p_stDyn->m_stCurrentMatrix).xZ = xZ;
            }
        }
        if (MEC_g_bGravityAfterSpeeds != 0) {
            MEC_fn_vComputeSpeed(p_stDyn, xDT);
            if (p_stDyn->ulFlags & MEC_C_ulFlagGravity)
                MEC_fn_vGravitySpeed(p_stDyn, xDT);
        }
        if (p_stDyn->ulFlags & MEC_C_ulFlagsAdd)
            MEC_fn_vAddSpeed(p_stDyn, xDT, p_stRef, p_stInvRef);
        if (p_stDyn->ulFlags & DNM_C_ulFlagImposeRotation) {
            MEC_fn_vImposeRotation(p_stDyn);
            MEC_fn_vAdditionnalTranslation(p_stDyn);
        } else if (p_stDyn->ulFlags & DNM_C_ulFlagImposeTranslation) {
            MEC_fn_vAdditionnalTranslation(p_stDyn);
        }
        if ((p_stDyn->ulFlags & MEC_C_ulFlagStream) && p_stDyn->m_xStreamPriority == MEC_C_xOne)
            MEC_fn_vAddStream(p_stDyn, xDT, 0);
        if (p_stDyn->ulFlags & MEC_C_ulFlagSpeedLimit)
            MEC_fn_vSpeedLimit(p_stDyn, xDT, p_stRef, p_stInvRef);
        MEC_fn_vComputeSpeed(p_stDyn, xDT);
        if (p_stDyn->ulEndFlags & MEC_C_ulEndFlagCollide)
            MEC_fn_vComputeInertiaTranslation(p_stDyn, xDT);
        if (p_stDyn->ulEndFlags & MEC_C_ulEndFlagPlatform)
            R3_MemMove(p_stComplex2, &p_stDyn->m_stPreviousMatrix, sizeof(MAT_tdstTransformation));
        R3_MemMove(&p_stDyn->m_stPreviousMatrix, &p_stDyn->m_stCurrentMatrix, sizeof(MAT_tdstTransformation));
        if ((R3_FloatBits(p_stDyn->m_stPreviousSpeed.xX) & 0x7FFFFFFFu) == 0
            && (R3_FloatBits(p_stDyn->m_stPreviousSpeed.xY) & 0x7FFFFFFFu) == 0
            && (R3_FloatBits(p_stDyn->m_stPreviousSpeed.xZ) & 0x7FFFFFFFu) == 0)
            lPass = 1;
    }
}

/* Mécanique réduite (ulEndFlags 0x200) : déplacement = vitesse précédente, vitesses et rotation imposées,
 * collision de base ; matrice de l'acteur et plate-forme mises à jour
 * EN: Reduced mechanics (ulEndFlags 0x200): movement = previous speed, imposed speeds and rotation,
 * basic collision; actor's matrix and platform updated */
static void MEC_fn_vOnlyBaseMechanics(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MTH_tdxReal xDT,
                                      MAT_tdstTransformation *p_stGlobal, MAT_tdstTransformation *p_stStart,
                                      MAT_tdstTransformation *p_stRef, MAT_tdstTransformation *p_stInvRef)
{
    MTH3D_tdstVector stMove;
    ACP_tdxBool bImposeRotation;

    stMove.xY = xDT * p_stDyn->m_stPreviousSpeed.xY;
    stMove.xX = xDT * p_stDyn->m_stPreviousSpeed.xX;
    stMove.xZ = xDT * p_stDyn->m_stPreviousSpeed.xZ;
    bImposeRotation = (p_stDyn->ulFlags & DNM_C_ulFlagImposeRotation) ? 1 : 0;
    MEC_fn_vSetInitialFrameTranslation(p_stDyn, &stMove);
    R3_MemMove(p_stStart, &p_stDyn->m_stPreviousMatrix, sizeof(MAT_tdstTransformation));
    if (p_stDyn->ulFlags & MEC_C_ulFlagsImpose) {
        MEC_fn_vImposeSpeed(p_stDyn, xDT, p_stRef, p_stInvRef);
        p_stDyn->ulFlags &= ~MEC_C_ulFlagsImpose;
    }
    if (bImposeRotation) {
        MEC_fn_vImposeRotation(p_stDyn);
        p_stDyn->ulFlags &= ~DNM_C_ulFlagImposeRotation;
    }
    if (p_stDyn->ulFlags & MEC_C_ulFlagBaseCollision) {
        if (p_stDyn->ulEndFlags & MEC_C_ulEndFlagCollide) {
            if (--p_stDyn->m_cCollideCounter == 0) {
                MEC_fn_vBaseCollisionSteps(p_stDyn, hSO, xDT);
                MEC_fn_vKeepCollisionTranslation(p_stDyn, hSO);
            }
        } else {
            MEC_fn_vBaseCollisionSteps(p_stDyn, hSO, xDT);
        }
    }
    MEC_fn_vComputeSpeed(p_stDyn, xDT);
    MEC_fn_vCorrectMatrix(p_stDyn, &p_stDyn->m_stCurrentMatrix);
    if (!MAT_fn_bAreEquivalent(p_stGlobal, &p_stDyn->m_stCurrentMatrix)) {
        R3_MemMove(p_stGlobal, &p_stDyn->m_stCurrentMatrix, sizeof(MAT_tdstTransformation));
        HIE_fn_vComputeNewRelativeMatrix(hSO);
    }
    MEC_fn_vPlatformUpdate(p_stDyn, hSO, bImposeRotation, p_stStart, p_stRef, p_stInvRef);
    MEC_fn_vInitMatrix(p_stDyn);
    MEC_fn_vFillCollisionReport(p_stDyn);
}

/* Début de l'image : matrices reprises de l'acteur (courante, précédente, de plate-forme), échelle, vitesse nulle
 * EN: Start of frame: matrices taken from the actor (current, previous, platform), scale, zero speed */
static void MEC_fn_vResetFromActor(DNM_stDynamics *p_stDyn, MAT_tdstTransformation *p_stGlobal,
                                   MAT_tdstTransformation *p_stComplex2, MAT_tdstTransformation *p_stComplex1)
{
    R3_MemMove(&p_stDyn->m_stCurrentMatrix, p_stGlobal, sizeof(MAT_tdstTransformation));
    R3_MemMove(&p_stDyn->m_stPreviousMatrix, p_stGlobal, sizeof(MAT_tdstTransformation));
    if (p_stDyn->ulEndFlags & MEC_C_ulEndFlagPlatform) {
        R3_MemMove(p_stComplex2, p_stGlobal, sizeof(MAT_tdstTransformation));
        R3_MemMove(p_stComplex1, p_stGlobal, sizeof(MAT_tdstTransformation));
    }
    if (p_stDyn->ulEndFlags & MEC_C_ulEndFlagCollide)
        MEC_fn_vCopyWords(&p_stDyn->m_stCollisionTranslation,
                          (MTH3D_tdstVector *)&MEC_M_Translation(&p_stDyn->m_stCurrentMatrix));
    if (!(p_stDyn->ulEndFlags & MEC_C_ulEndFlagKeepScale)) {
        MTH3D_tdstVector stScale;

        MAT_fn_vGetScale(p_stGlobal, &stScale);
        p_stDyn->m_stScale.xX = stScale.xX;
        p_stDyn->m_stScale.xY = stScale.xY;
        p_stDyn->m_stScale.xZ = stScale.xZ;
    }
    p_stDyn->m_stPreviousSpeed.xX = MEC_C_xZero;
    p_stDyn->m_stPreviousSpeed.xY = MEC_C_xZero;
    p_stDyn->m_stPreviousSpeed.xZ = MEC_C_xZero;
    p_stDyn->ulEndFlags &= ~MEC_C_ulEndFlagReset;
}

/* 0x14c500 — mécanique de base de l'acteur hSO pour une image de durée xDT. Rend p_stDyn.
 * Hors mécanique réduite : vitesses de l'image, déplacement, gestion des obstacles (si la collision est due cette
 * image, ou si l'acteur bouge, est sur une plate-forme ou force la collision), limite de position, plate-forme,
 * matrice de l'acteur, compte rendu (vitesse et position absolues), remise à zéro des demandes de l'image
 * EN: basic mechanics of actor hSO for a frame of duration xDT. Returns p_stDyn.
 * Outside reduced mechanics: speeds of the frame, movement, obstacle handling (if collision is due this
 * frame, or if the actor moves, is on a platform or forces collision), position limit, platform,
 * actor's matrix, report (absolute speed and position), reset of the frame's requests */
DNM_stDynamics *MEC_p_stDynamicsBaseMechanics(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO,
                                              DNM_tdstParsingDatas *p_stParsing, void *p_vUnused, MTH_tdxReal xDT)
{
    MAT_tdstTransformation *p_stCur = &p_stDyn->m_stCurrentMatrix;
    MAT_tdstTransformation *p_stPrev = &p_stDyn->m_stPreviousMatrix;
    MAT_tdstTransformation *p_stComplex2 = NULL;
    MAT_tdstTransformation *p_stComplex1 = NULL;
    MAT_tdstTransformation *p_stGlobal;
    MAT_tdstTransformation stStart;            /* matrice précédente au début de l'image
                                                * EN: previous matrix at the start of the frame */
    MAT_tdstTransformation stSavedComplex2;
    MAT_tdstTransformation stRef;              /* repère des vitesses locales (précédente, rotation imposée)
                                                * EN: frame of the local speeds (previous, imposed rotation) */
    MAT_tdstTransformation stInvRef;           /* son inverse, calculé à la demande
                                                * EN: its inverse, computed on demand */
    DNM_tdstReport *p_stReport = NULL;
    MTH3D_tdstVector stLimitPosition;
    MTH3D_tdstVector stTranslation;
    MTH_tdxReal xFrameDT;
    ubiS32 lCounter;
    ubiU8 bNeedCollide;
    ubiU8 bOnPlatform = 0;
    ubiU8 bPlatformMoved = 0;

    (void)p_stParsing;
    (void)p_vUnused;
    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagReportCharacter) {
        p_stReport = p_stDyn->m_pstReport;
        if (p_stReport->m_ulCurrSurfaceState & MEC_C_ulSurfaceStateCharacter)
            p_stReport->m_ulCurrSurfaceState = MEC_C_ulSurfaceStateWasCharacter;
        else
            p_stReport->m_ulCurrSurfaceState = 0;
    }
    p_stDyn->ulEndFlags = ((p_stDyn->ulEndFlags | MEC_C_ulEndFlagBit13) & ~MEC_C_ulEndFlagMatrixChanged)
                          & ~MEC_C_ulEndFlagBit27;
    if (!fn_bGetCharacterForceCollisionWhenNotMoving(hSO) && MEC_fn_bNoMove(p_stDyn)
        && !(p_stDyn->ulEndFlags & MEC_C_ulEndFlagReset) && !(p_stDyn->ulEndFlags & MEC_C_ulEndFlagKeepScale))
        return p_stDyn;

    xFrameDT = xDT / MEC_C_xOne;
    if (p_stDyn->ulEndFlags & MEC_C_ulEndFlagPlatform) {
        p_stComplex2 = &p_stDyn->m_stComplexMatrix2;
        p_stComplex1 = &p_stDyn->m_stComplexMatrix1;
    }
    MAT_fn_vSetIdentity(&stStart);
    MAT_fn_vSetIdentity(&stSavedComplex2);
    p_stGlobal = (MAT_tdstTransformation *)hSO->hGlobalMatrix;
    MAT_fn_vSetIdentity(&stRef);
    p_stDyn->ulEndFlags |= DNM_C_ulEndFlagComputeInverse;
    lCounter = MEC_g_lBackFaceCounter;
    MEC_g_stCollideState.ulFlags = 0;
    MEC_g_lWallSlideMode = 0;
    MEC_g_ucUnknown1ef1b8 = 0;
    if (lCounter < MEC_C_lBackFaceCounterMax)
        MEC_g_lBackFaceCounter = lCounter + 1;
    if (p_stDyn->ulEndFlags & MEC_C_ulEndFlagReset)
        MEC_fn_vResetFromActor(p_stDyn, p_stGlobal, p_stComplex2, p_stComplex1);
    if ((p_stDyn->ulEndFlags & MEC_C_ulEndFlagCancelTilt) && (p_stDyn->ulEndFlags & MEC_C_ulEndFlagPlatform))
        MEC_fn_vCancelTilt(p_stDyn);
    R3_MemMove(&stRef, p_stPrev, sizeof(MAT_tdstTransformation));
    if (p_stDyn->ulFlags & DNM_C_ulFlagImposeRotation)
        MAT_fn_vSetRotationMatrix(&stRef, &p_stDyn->m_stImposeRotationMatrix);
    if ((p_stDyn->ulEndFlags & MEC_C_ulEndFlagCollide) && (ubiS8)p_stDyn->m_cCollideCounter <= 0)
        p_stDyn->m_cCollideCounter = fn_ucCollSetGetCollComputeFrequencySO(hSO);

    if (p_stDyn->ulEndFlags & MEC_C_ulEndFlagOnlyBaseCollision) {
        MEC_fn_vOnlyBaseMechanics(p_stDyn, hSO, xDT, p_stGlobal, &stStart, &stRef, &stInvRef);
        return p_stDyn;
    }

    MEC_fn_vCopyWords(&stLimitPosition, (MTH3D_tdstVector *)&MEC_M_Translation(p_stPrev));
    R3_MemMove(&stStart, p_stPrev, sizeof(MAT_tdstTransformation));
    if (p_stDyn->ulEndFlags & MEC_C_ulEndFlagPlatform)
        R3_MemMove(&stSavedComplex2, p_stComplex2, sizeof(MAT_tdstTransformation));
    p_stDyn->ulEndFlags &= ~MEC_C_ulEndFlagsClearedBeforeMove;
    if (p_stDyn->ulFlags & MEC_C_ulFlagAdjustScale) {
        if (!(MEC_M_xAbsBits(p_stDyn->m_stScale.xX - MEC_C_xOne) < MEC_C_xScaleEpsilon
              && MEC_M_xAbsBits(p_stDyn->m_stScale.xY - MEC_C_xOne) < MEC_C_xScaleEpsilon
              && MEC_M_xAbsBits(p_stDyn->m_stScale.xZ - MEC_C_xOne) < MEC_C_xScaleEpsilon))
            MEC_fn_vAdjustScaleData(p_stDyn, &stRef, &stInvRef);
    }
    p_stDyn->m_stSpeedAnim.xX = GAM_g_stEngineStructure.xFrameLength * p_stDyn->m_stSpeedAnim.xX;
    p_stDyn->m_stSpeedAnim.xY = GAM_g_stEngineStructure.xFrameLength * p_stDyn->m_stSpeedAnim.xY;
    p_stDyn->m_stSpeedAnim.xZ = GAM_g_stEngineStructure.xFrameLength * p_stDyn->m_stSpeedAnim.xZ;
    MAT_fn_vRotateVector(&p_stDyn->m_stSpeedAnim, p_stCur, &p_stDyn->m_stSpeedAnim);
    p_stDyn->m_stAddTranslation.xX = p_stDyn->m_stAddTranslation.xX / MEC_C_xOne;
    p_stDyn->m_stAddTranslation.xY = p_stDyn->m_stAddTranslation.xY / MEC_C_xOne;
    p_stDyn->m_stAddTranslation.xZ = p_stDyn->m_stAddTranslation.xZ / MEC_C_xOne;
    MEC_fn_vTranslateMatrixOn(p_stDyn, &stTranslation);
    MEC_fn_vComputeFrameSpeeds(p_stDyn, xFrameDT, &stRef, &stInvRef, p_stComplex2);
    if (p_stDyn->ulEndFlags & MEC_C_ulEndFlagPlatform)
        R3_MemMove(p_stComplex2, &stSavedComplex2, sizeof(MAT_tdstTransformation));
    R3_MemMove(p_stPrev, &stStart, sizeof(MAT_tdstTransformation));
    MEC_fn_vTranslateMatrixOff(p_stDyn, &stTranslation);
    MEC_fn_vAdjustSpeed(p_stDyn, xDT);
    if (p_stDyn->ulFlags & MEC_C_ulFlagTilt)
        MEC_fn_vAddTiltSpeed(p_stDyn, xDT);

    /* gestion des obstacles | EN: obstacle handling */
    bNeedCollide = MEC_fn_bDynamicsNeedCollide(p_stDyn);
    if (p_stDyn->ulEndFlags & MEC_C_ulEndFlagPlatform)
        bOnPlatform = (p_stDyn->m_hPlatform != NULL) ? 1 : 0;
    p_stDyn->ulEndFlags &= ~DNM_C_ulEndFlagNoGravity;
    if (p_stDyn->ulEndFlags & MEC_C_ulEndFlagCollide) {
        if (--p_stDyn->m_cCollideCounter == 0) {
            if (bNeedCollide != 0 || bOnPlatform != 0 || fn_bGetCharacterForceCollisionWhenNotMoving(hSO))
                MEC_fn_vObstacleManagement(p_stDyn, hSO, xDT);
            MEC_fn_vKeepCollisionTranslation(p_stDyn, hSO);
        } else {
            if (p_stDyn->ulFlags & MEC_C_ulFlagGroundCollision)
                MEC_fn_vGroundGuess(p_stDyn, xDT);
            if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagReportCharacter)
                p_stReport->m_ulCurrSurfaceState = p_stReport->m_ulPrevSurfaceState;
        }
    } else if (bNeedCollide != 0 || fn_bGetCharacterForceCollisionWhenNotMoving(hSO)) {
        MEC_fn_vObstacleManagement(p_stDyn, hSO, xDT);
    }

    MEC_fn_vPositionLimit(p_stDyn, &stLimitPosition);
    if (p_stDyn->ulEndFlags & MEC_C_ulEndFlagPlatform)
        bPlatformMoved = (ubiU8)MEC_fn_vBasePlatformManagement(p_stDyn, hSO);
    MEC_fn_vCorrectMatrix(p_stDyn, p_stCur);
    if ((p_stDyn->ulEndFlags & MEC_C_ulEndFlagPlatform) && (p_stDyn->ulEndFlags & DNM_C_ulEndFlagReportCharacter)) {
        MTH3D_tdstVector stSpeed;
        MTH3D_tdstVector stAxis;

        stSpeed.xX = (MEC_M_Translation(p_stCur).xX - MEC_M_Translation(p_stComplex1).xX) / xDT;
        stSpeed.xY = (MEC_M_Translation(p_stCur).xY - MEC_M_Translation(p_stComplex1).xY) / xDT;
        stSpeed.xZ = (MEC_M_Translation(p_stCur).xZ - MEC_M_Translation(p_stComplex1).xZ) / xDT;
        MAT_fn_vGetRotationVectorBaseJ(p_stComplex1, &stAxis);
        R3_CopyWord(&p_stDyn->m_pstReport->m_stAbsoluteCurrSpeed.m_stLinear.xX, &stSpeed.xX);
        R3_CopyWord(&p_stDyn->m_pstReport->m_stAbsoluteCurrSpeed.m_stLinear.xY, &stSpeed.xY);
        R3_CopyWord(&p_stDyn->m_pstReport->m_stAbsoluteCurrSpeed.m_stLinear.xZ, &stSpeed.xZ);
        p_stDyn->m_pstReport->m_stAbsoluteCurrSpeed.m_xAngle = MEC_C_xOne;
        R3_CopyWord(&p_stDyn->m_pstReport->m_stAbsoluteCurrSpeed.m_stAxis.xX, &stAxis.xX);
        R3_CopyWord(&p_stDyn->m_pstReport->m_stAbsoluteCurrSpeed.m_stAxis.xY, &stAxis.xY);
        R3_CopyWord(&p_stDyn->m_pstReport->m_stAbsoluteCurrSpeed.m_stAxis.xZ, &stAxis.xZ);
    }
    if (!MAT_fn_bAreEquivalent(p_stGlobal, p_stCur) || bPlatformMoved != 0) {
        R3_MemMove(p_stGlobal, p_stCur, sizeof(MAT_tdstTransformation));
        HIE_fn_vComputeNewRelativeMatrix(hSO);
        p_stDyn->ulEndFlags |= MEC_C_ulEndFlagMatrixChanged;
    }
    MEC_fn_vPlatformUpdate(p_stDyn, hSO, MEC_C_lImposeRotationFromFlags, &stStart, &stRef, &stInvRef);
    MEC_fn_vInitMatrix(p_stDyn);
    if ((p_stDyn->ulEndFlags & MEC_C_ulEndFlagPlatform) && (p_stDyn->ulEndFlags & DNM_C_ulEndFlagReportCharacter)) {
        MTH3D_tdstVector *p_stPos = (MTH3D_tdstVector *)&MEC_M_Translation(p_stCur);

        R3_CopyWord(&p_stDyn->m_pstReport->m_stAbsoluteCurrPosition.m_stLinear.xX, &p_stPos->xX);
        R3_CopyWord(&p_stDyn->m_pstReport->m_stAbsoluteCurrPosition.m_stLinear.xY, &p_stPos->xY);
        R3_CopyWord(&p_stDyn->m_pstReport->m_stAbsoluteCurrPosition.m_stLinear.xZ, &p_stPos->xZ);
        p_stDyn->m_pstReport->m_stAbsoluteCurrPosition.m_xAngle = MEC_C_xZero;
        p_stDyn->m_pstReport->m_stAbsoluteCurrPosition.m_stAxis.xX = MEC_C_xZero;
        p_stDyn->m_pstReport->m_stAbsoluteCurrPosition.m_stAxis.xY = MEC_C_xZero;
        p_stDyn->m_pstReport->m_stAbsoluteCurrPosition.m_stAxis.xZ = MEC_C_xZero;
    }
    MEC_fn_vFillCollisionReport(p_stDyn);
    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagReportCharacter)
        p_stReport->m_ulPrevSurfaceState = p_stReport->m_ulCurrSurfaceState; /* p_stReport du début (sic : NULL si
                                                                                 le bit a été posé entre-temps)
                                                                                 EN: p_stReport from the start (sic: NULL if
                                                                                 the bit was set in the meantime) */

    /* demandes de l'image remises à zéro | EN: requests of the frame reset */
    p_stDyn->m_ucNbFrame = 1;
    p_stDyn->m_stImposeSpeed.xX = MEC_C_xZero;
    p_stDyn->m_stImposeSpeed.xY = MEC_C_xZero;
    p_stDyn->m_stImposeSpeed.xZ = MEC_C_xZero;
    p_stDyn->m_stProposeSpeed.xX = MEC_C_xZero;
    p_stDyn->m_stProposeSpeed.xY = MEC_C_xZero;
    p_stDyn->m_stProposeSpeed.xZ = MEC_C_xZero;
    p_stDyn->m_stSpeedAnim.xX = MEC_C_xZero;
    p_stDyn->m_stSpeedAnim.xY = MEC_C_xZero;
    p_stDyn->m_stSpeedAnim.xZ = MEC_C_xZero;
    p_stDyn->m_stAddTranslation.xX = MEC_C_xZero;
    p_stDyn->m_stAddTranslation.xY = MEC_C_xZero;
    p_stDyn->m_stAddTranslation.xZ = MEC_C_xZero;
    p_stDyn->ulFlags = p_stDyn->ulFlags & ~MEC_C_ulFlagsClearedAfterFrame & ~DNM_C_ulFlagImposeRotation
                       & ~DNM_C_ulFlagImposeTranslation;
    {
        ubiU32 ulEndFlags = p_stDyn->ulEndFlags;

        p_stDyn->ulEndFlags = ulEndFlags & ~MEC_C_ulEndFlagCancelTilt & ~MEC_C_ulEndFlagKeepScale;
        if (ulEndFlags & MEC_C_ulEndFlagCollide) {
            if (MEC_g_stCollideState.ulFlags != 0)
                p_stDyn->m_xPreviousSlide = MEC_fn_xGetSlide(p_stDyn, &MEC_g_stCollideState.stLastObstacle);
            else
                p_stDyn->m_xPreviousSlide = MEC_C_xZero;
        }
    }
    if ((MEC_g_stCollideState.ulFlags & MEC_C_ulCollideStateGroundBit) == MEC_C_ulCollideStateGroundBit
        && MEC_fn_xGetSlide(p_stDyn, &MEC_g_stCollideState.stGround) != MEC_C_xZero)
        p_stDyn->ulEndFlags |= MEC_C_ulEndFlagSlide;
    else
        p_stDyn->ulEndFlags &= ~MEC_C_ulEndFlagSlide;
    if (p_stDyn->ulEndFlags & MEC_C_ulEndFlagCollide) {
        p_stDyn->m_stAddSpeed.xX = MEC_C_xZero;
        p_stDyn->m_stAddSpeed.xY = MEC_C_xZero;
        p_stDyn->m_stAddSpeed.xZ = MEC_C_xZero;
        p_stDyn->m_stStreamSpeed.xX = MEC_C_xZero;
        p_stDyn->m_stStreamSpeed.xY = MEC_C_xZero;
        p_stDyn->m_stStreamSpeed.xZ = MEC_C_xZero;
    }
    return p_stDyn;
}

/* ==== Gestion des obstacles au sol (MEC_fn_vGroundObstacleManagement) ====================================
 * EN: ==== Ground obstacle handling (MEC_fn_vGroundObstacleManagement) ======================================= */

#define MEC_C_ulEndFlagCollisionPending 0x00000010u /* gestion de base en cours (voir mec.c)
                                                     * EN: basic handling in progress (see mec.c) */
#define MEC_C_ulEndFlagCollideObstacle 0x00010000u
#define MEC_C_ulEndFlagFallOnEdge 0x00000040u       /* (DNM_C_ulEndFlagFalling de mec.c)
                                                     * EN: (DNM_C_ulEndFlagFalling of mec.c) */
#define MEC_C_ulEndFlagKeepHorizontalMove 0x00200000u /* sans sol ni mur : le déplacement projeté est gardé
                                                       * EN: without ground or wall: the projected movement is kept */
#define MEC_C_ulEndFlagLanding 0x00800000u          /* l'acteur vient de prendre pied (supposé)
                                                     * EN: the actor has just landed on its feet (assumed) */
#define MEC_C_ulEndFlagGroundCollided 0x02000000u   /* collision traitée par la gestion au sol (supposé)
                                                     * EN: collision processed by the ground handling (assumed) */
#define MEC_C_ulSurfaceStateOnGround 0x00000004u    /* m_ulPrevSurfaceState : déjà au sol (supposé)
                                                     * EN: m_ulPrevSurfaceState: already on the ground (assumed) */
#define MEC_C_ulObsFlagActor 0x00000002u
#define MEC_C_ulCustomBitCarryActor 0x04000000u     /* père porteur : un plafond acteur est ignoré (supposé)
                                                     * EN: carrying parent: an actor ceiling is ignored (assumed) */
#define MEC_C_lMaxGroundRecursion 3                 /* au-delà, la position de départ est gardée
                                                     * EN: beyond this, the starting position is kept */
#define MEC_C_lMaxObstacles 75                      /* taille de la table des obstacles
                                                     * EN: size of the obstacle array */
#define MEC_C_xGroundEpsilon 0.0010000000474974513f
#define MEC_C_xBigMove 0.699999988079071f           /* déplacement « important » (0,7)
                                                     * EN: "significant" movement (0.7) */
#define MEC_C_xTinyMove 1.000000013351432e-10f
#define MEC_C_xGroundMinStep 0.3499999940395355f    /* écart minimal au sol (0,35)
                                                     * EN: minimum distance to the ground (0.35) */
#define MEC_C_xFarDistance 3.4028220466166163e+38f  /* distance de départ pour le mur le plus proche
                                                     * EN: initial distance for the closest wall */

extern DNM_stMecObstacle *CAM_g_d_stCollisionObstacles;

/* |v| < ε sur les trois composantes (par le bit de signe) | EN: |v| < ε on the three components (by the sign bit) */
static ACP_tdxBool MEC_fn_bNearlyNullVector(MTH3D_tdstVector *p_stV)
{
    ubiU8 bXY = 0, bXYZ = 0;

    if (MEC_M_xAbsBits(p_stV->xX) < MEC_C_xGroundEpsilon && MEC_M_xAbsBits(p_stV->xY) < MEC_C_xGroundEpsilon)
        bXY = 1;
    if (bXY != 0 && MEC_M_xAbsBits(p_stV->xZ) < MEC_C_xGroundEpsilon)
        bXYZ = 1;
    return bXYZ;
}

/* Identité devenue translation, translation = p_stV (mots), W = 1
 * EN: Identity turned into translation, translation = p_stV (words), W = 1 */
static void MEC_fn_vSetTranslationWords(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stV)
{
    if (p_stT->eType == MAT_C_ucIdentityMatrix)
        p_stT->eType = MAT_C_ucTranslation;
    MEC_fn_vCopyWords((MTH3D_tdstVector *)&MEC_M_Translation(p_stT), p_stV);
    MEC_M_Translation(p_stT).xW = MEC_C_xOne;
}

/* p_stOut = translation de p_stT + p_stV | EN: p_stOut = translation of p_stT + p_stV */
static void MEC_fn_vTranslationPlus(MTH3D_tdstVector *p_stOut, MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stV)
{
    p_stOut->xY = MEC_M_Translation(p_stT).xY + p_stV->xY;
    p_stOut->xZ = MEC_M_Translation(p_stT).xZ + p_stV->xZ;
    p_stOut->xX = MEC_M_Translation(p_stT).xX + p_stV->xX;
}

/* Collision entre p_stA et p_stB, faces arrière et obstacles sans translation écartés ; rend vrai s'il y en a
 * EN: Collision between p_stA and p_stB, back faces and obstacles without translation discarded; returns true
 * if
 * there are any */
static ACP_tdxBool MEC_fn_bGroundCollide(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MAT_tdstTransformation *p_stA,
                                         MAT_tdstTransformation *p_stB, ubiS32 *p_lNbObs)
{
    if (!MEC_fn_bCollision(p_lNbObs, CAM_g_d_stCollisionObstacles, p_stDyn, hSO, p_stA, p_stB, 1))
        return 0;
    MEC_fn_vDeleteBaseBackFace(*p_lNbObs, CAM_g_d_stCollisionObstacles, p_stDyn);
    MEC_fn_vDeleteNullTranslationObstacle(*p_lNbObs, CAM_g_d_stCollisionObstacles);
    return 1;
}

/* Sur place : collision du point de départ avec lui-même ; s'il y a des obstacles, le départ est dégagé
 * EN: In place: collision of the start point with itself; if there are obstacles, the start is cleared out */
static void MEC_fn_vGroundFreeStart(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MAT_tdstTransformation *p_stFrom,
                                    MTH3D_tdstVector *p_stAdjust)
{
    ubiS32 lNbObs;

    if (MEC_fn_bGroundCollide(p_stDyn, hSO, p_stFrom, p_stFrom, &lNbObs)) {
        MEC_fn_vComputeAdjustVector(p_stAdjust, p_stDyn, lNbObs, CAM_g_d_stCollisionObstacles, lNbObs);
        MAT_fn_vTranslate(p_stFrom, p_stAdjust);
    }
}

/* Obstacle acteur dont le père (non principal) porte le bit 0x04000000
 * EN: Actor obstacle whose parent (non-main) carries bit 0x04000000 */
static ACP_tdxBool MEC_fn_bCarriedActorObstacle(DNM_stMecObstacle *p_stObs, DNM_stMecObstacle *p_stCharGround)
{
    HIE_tdstSuperObject *hActor;

    if ((p_stObs->m_ulFlags & MEC_C_ulObsFlagActor) != MEC_C_ulObsFlagActor || p_stCharGround != NULL)
        return 0;
    hActor = p_stObs->m_hSupObj;
    if (hActor == NULL || MEC_fn_bMainActor(hActor))
        return 0;
    return (fn_ulStandardGameGetCustomBitsSO(MEC_fn_hGetFatherActor(hActor)) & MEC_C_ulCustomBitCarryActor)
           == MEC_C_ulCustomBitCarryActor;
}

/* Ni sol ni mur : l'acteur tombe. Grand déplacement vers le bas selon la normale : la cible pressée contre le sol
 * est gardée ; déplacement projeté gardé si demandé ; au-delà du premier appel, la position de départ
 * EN: Neither ground nor wall: the actor falls. Large downward movement along the normal: the target pressed
 * against the ground is kept; projected movement kept if asked; beyond the first call, the starting
 * position */
static void MEC_fn_vGroundNoSupport(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stNormalPart,
                                    MAT_tdstTransformation *p_stTarget, MAT_tdstTransformation *p_stFrom,
                                    MTH3D_tdstVector *p_stProj, MTH_tdxReal xDT)
{
    MAT_tdstTransformation *p_stCur = &p_stDyn->m_stCurrentMatrix;

    p_stDyn->ulEndFlags |= MEC_C_ulEndFlagGroundCollided;
    if ((MTH_tdxReal)sqrt(p_stNormalPart->xZ * p_stNormalPart->xZ
                          + (p_stNormalPart->xX * p_stNormalPart->xX + p_stNormalPart->xY * p_stNormalPart->xY))
            > MEC_C_xBigMove
        && p_stNormalPart->xZ < MEC_C_xZero)
        R3_MemMove(p_stCur, p_stTarget, sizeof(MAT_tdstTransformation));
    if (p_stDyn->ulEndFlags & MEC_C_ulEndFlagKeepHorizontalMove) {
        MTH3D_tdstVector stPos;

        MEC_fn_vTranslationPlus(&stPos, p_stFrom, p_stProj);
        MAT_fn_vSetTranslation(p_stCur, &stPos);
    }
    if (MEC_g_lWallSlideMode > 1) {
        MEC_M_Translation(p_stCur).xX = MEC_M_Translation(p_stFrom).xX;
        MEC_M_Translation(p_stCur).xY = MEC_M_Translation(p_stFrom).xY;
        MEC_M_Translation(p_stCur).xZ = MEC_M_Translation(p_stFrom).xZ;
        MEC_M_Translation(p_stCur).xW = MEC_M_Translation(p_stFrom).xW;
    }
    p_stDyn->ulEndFlags &= ~MEC_C_ulEndFlagCollideObstacle;
    MEC_fn_vComputeSpeed(p_stDyn, xDT);
}

/* Après le glissement le long d'un mur : s'il reste un déplacement, on recommence ; sinon la position courante
 * reprend p_stPos
 * EN: After sliding along a wall: if some movement remains, start over; otherwise the current position
 * takes back p_stPos */
static void MEC_fn_vGroundAfterWall(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stOut,
                                    MTH3D_tdstVector *p_stPos, MTH_tdxReal xDT)
{
    if (!MEC_fn_bNearlyNullVector(p_stOut))
        MEC_fn_vGroundObstacleManagement(p_stDyn, hSO, xDT);
    else
        MEC_fn_vSetTranslationWords(&p_stDyn->m_stCurrentMatrix, p_stPos);
}

/* Sol et acteur porté par le sol (premier appel) : l'acteur suit la translation de l'obstacle acteur (moins sa
 * composante selon la normale du sol, à 1 mm près), dégagé des obstacles ; puis on recommence s'il bougeait
 * EN: Ground and actor carried by the ground (first call): the actor follows the translation of the actor
 * obstacle
 * (minus its component along the ground normal, within 1 mm), cleared of the obstacles; then start over if
 * it
 * was moving */
static void MEC_fn_vGroundOnActor(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MAT_tdstTransformation *p_stFrom,
                                  DNM_stMecObstacle *p_stGround, MTH3D_tdstVector *p_stMove, MTH3D_tdstVector *p_stAdjust,
                                  MTH_tdxReal xDT)
{
    MAT_tdstTransformation *p_stCur = &p_stDyn->m_stCurrentMatrix;
    DNM_stMecObstacle *p_stActor = NULL, *p_stObs;
    MTH3D_tdstVector stNormal, stPos;
    ubiS32 lNbObs, i;

    p_stDyn->ulEndFlags |= MEC_C_ulEndFlagGroundCollided;
    MEC_fn_vCopyWords(&stNormal, &p_stGround->m_stNorm);
    if (MEC_fn_bGroundCollide(p_stDyn, hSO, p_stFrom, p_stFrom, &lNbObs)) {
        p_stObs = CAM_g_d_stCollisionObstacles;
        for (i = 0; i < lNbObs && p_stActor == NULL; i++, p_stObs++) {
            if (p_stObs->m_xType != DNM_C_xObsDeleted
                && (p_stObs->m_ulFlags & MEC_C_ulObsFlagActor) == MEC_C_ulObsFlagActor)
                p_stActor = p_stObs;
        }
        if (p_stActor != NULL) {
            MTH_tdxReal xDot = R3_FMA(p_stActor->m_stTranslation.xZ, stNormal.xZ,
                                      R3_FMA(p_stActor->m_stTranslation.xX, stNormal.xX,
                                             p_stActor->m_stTranslation.xY * stNormal.xY))
                               - MEC_C_xGroundEpsilon;
            MTH3D_tdstVector stT;

            stT.xX = p_stActor->m_stTranslation.xX - xDot * stNormal.xX;
            stT.xY = p_stActor->m_stTranslation.xY - xDot * stNormal.xY;
            stT.xZ = p_stActor->m_stTranslation.xZ - xDot * stNormal.xZ;
            stPos.xX = MEC_M_Translation(p_stFrom).xX + stT.xX;
            stPos.xY = MEC_M_Translation(p_stFrom).xY + stT.xY;
            stPos.xZ = MEC_M_Translation(p_stFrom).xZ + stT.xZ;
            MAT_fn_vSetTranslation(p_stCur, &stPos);
            if (MEC_fn_bGroundCollide(p_stDyn, hSO, p_stFrom, p_stCur, &lNbObs)) {
                MEC_fn_vComputeAdjustVector(p_stAdjust, p_stDyn, lNbObs, CAM_g_d_stCollisionObstacles, lNbObs);
                MEC_fn_vTranslationPlus(&stPos, p_stCur, p_stAdjust);
                MAT_fn_vSetTranslation(p_stFrom, &stPos);
                MEC_fn_vTranslationPlus(&stPos, p_stFrom, p_stMove);
                MAT_fn_vSetTranslation(p_stCur, &stPos);
            }
        }
    }
    if (!MEC_fn_bNearlyNullVector(p_stMove))
        MEC_fn_vGroundObstacleManagement(p_stDyn, hSO, xDT);
}

/* Sol et mur : glissement le long du mur à partir du point de départ ; sur une plate-forme, dégagement des
 * obstacles (plafonds acteurs portés écartés)
 * EN: Ground and wall: slide along the wall from the start point; on a platform, clearing of the
 * obstacles (carried actor ceilings discarded) */
static void MEC_fn_vGroundAndWall(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MAT_tdstTransformation *p_stFrom,
                                  DNM_stMecObstacle *p_stGround, DNM_stMecObstacle *p_stWall,
                                  DNM_stMecObstacle *p_stCharGround, MTH3D_tdstVector *p_stMove,
                                  MTH3D_tdstVector *p_stAdjust, MTH_tdxReal xDT)
{
    MAT_tdstTransformation *p_stCur = &p_stDyn->m_stCurrentMatrix;
    MTH3D_tdstVector stPos, stOut;
    ubiU32 ulEndFlags = p_stDyn->ulEndFlags;
    ubiS32 lNbObs, j;

    if ((ulEndFlags & MEC_C_ulEndFlagLanding) && (ulEndFlags & DNM_C_ulEndFlagReportCharacter)
        && (p_stDyn->m_pstReport->m_ulPrevSurfaceState & MEC_C_ulSurfaceStateOnGround) != MEC_C_ulSurfaceStateOnGround)
        p_stDyn->ulEndFlags = ulEndFlags & ~MEC_C_ulEndFlagLanding;
    p_stDyn->ulEndFlags |= MEC_C_ulEndFlagGroundCollided;
    MEC_fn_vCopyWords(&stPos, (MTH3D_tdstVector *)&MEC_M_Translation(p_stFrom));
    MEC_fn_vSetTranslationWords(p_stCur, &stPos);
    MEC_fn_vWallObstacleManagement(&stOut, p_stDyn, p_stMove, &p_stGround->m_stNorm, &p_stWall->m_stNorm, xDT, 0);
    if (!(p_stDyn->ulEndFlags & MEC_C_ulEndFlagPlatform) || p_stDyn->m_hPlatform == NULL) {
        MEC_fn_vGroundAfterWall(p_stDyn, hSO, &stOut, &stPos, xDT);
        MEC_fn_vComputeSpeed(p_stDyn, xDT);
        return;
    }
    if (MEC_fn_bGroundCollide(p_stDyn, hSO, p_stCur, p_stCur, &lNbObs)) {
        for (j = 0; j < lNbObs; j++) {
            DNM_stMecObstacle *p_stObs = &CAM_g_d_stCollisionObstacles[j];

            if (p_stObs->m_xType != DNM_C_xObsDeleted && MEC_fn_bCarriedActorObstacle(p_stObs, p_stCharGround)
                && MEC_fn_bCeilObstacle(p_stDyn, p_stObs))
                p_stObs->m_xType = DNM_C_xObsDeleted;
        }
        MEC_fn_vComputeAdjustVector(p_stAdjust, p_stDyn, lNbObs, CAM_g_d_stCollisionObstacles, lNbObs);
        MAT_fn_vTranslate(p_stCur, p_stAdjust);
    }
    MEC_fn_vComputeSpeed(p_stDyn, xDT);
}

/* Mur sans sol : ajustements sur les obstacles de la descente et sur ceux du déplacement horizontal (ce dernier
 * retiré du premier s'il le contient en partie), puis glissement le long du mur
 * EN: Wall without ground: adjustments on the obstacles of the descent and on those of the horizontal movement
 * (the
 * latter removed from the former if it contains part of it), then slide along the wall */
static void MEC_fn_vWallWithoutGround(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MAT_tdstTransformation *p_stFrom,
                                      MAT_tdstTransformation *p_stTarget, DNM_stMecObstacle *p_stWall,
                                      MTH3D_tdstVector *p_stNormal, MTH3D_tdstVector *p_stMove,
                                      MTH3D_tdstVector *p_stAdjust, ubiS32 lNbObs, ubiS32 lNbHoriz, MTH_tdxReal xDT)
{
    MTH3D_tdstVector stAdjust2, stPos, stOut;
    ubiU8 bAdd = 1;

    MEC_fn_vComputeAdjustVector(p_stAdjust, p_stDyn, lNbObs - lNbHoriz, &CAM_g_d_stCollisionObstacles[lNbHoriz],
                                lNbObs - lNbHoriz);
    if (lNbHoriz != 0) {
        MEC_fn_vComputeAdjustVector(&stAdjust2, p_stDyn, lNbHoriz, CAM_g_d_stCollisionObstacles, lNbHoriz);
    } else {
        stAdjust2.xX = MEC_C_xZero;
        stAdjust2.xY = MEC_C_xZero;
        stAdjust2.xZ = MEC_C_xZero;
    }
    if (lNbHoriz != 0 && !MEC_fn_bNearlyNullVector(p_stAdjust) && !MEC_fn_bNearlyNullVector(&stAdjust2))
        bAdd = 0;
    if (bAdd) {
        p_stAdjust->xY = p_stAdjust->xY + stAdjust2.xY;
        p_stAdjust->xZ = p_stAdjust->xZ + stAdjust2.xZ;
        p_stAdjust->xX = p_stAdjust->xX + stAdjust2.xX;
    } else {
        MTH_tdxReal xInv = MEC_C_xOne / (MTH_tdxReal)sqrt(stAdjust2.xZ * stAdjust2.xZ
                                                           + (stAdjust2.xX * stAdjust2.xX
                                                              + stAdjust2.xY * stAdjust2.xY));
        MTH3D_tdstVector stU;
        MTH_tdxReal xDot;

        stU.xY = xInv * stAdjust2.xY;
        stU.xX = xInv * stAdjust2.xX;
        stU.xZ = xInv * stAdjust2.xZ;
        xDot = R3_FMA(p_stAdjust->xZ, stU.xZ, R3_FMA(p_stAdjust->xX, stU.xX, p_stAdjust->xY * stU.xY));
        if (xDot < (MTH_tdxReal)sqrt(stAdjust2.xZ * stAdjust2.xZ
                                     + (stAdjust2.xX * stAdjust2.xX + stAdjust2.xY * stAdjust2.xY))) {
            p_stAdjust->xY = (p_stAdjust->xY - xDot * stU.xY) + stAdjust2.xY;
            p_stAdjust->xZ = (p_stAdjust->xZ - xDot * stU.xZ) + stAdjust2.xZ;
            p_stAdjust->xX = (p_stAdjust->xX - stU.xX * xDot) + stAdjust2.xX;
        }
    }
    MEC_fn_vTranslationPlus(&stPos, p_stTarget, p_stAdjust);
    p_stMove->xY = p_stMove->xY - (stPos.xY - MEC_M_Translation(p_stFrom).xY);
    p_stMove->xX = p_stMove->xX - (stPos.xX - MEC_M_Translation(p_stFrom).xX);
    p_stMove->xZ = p_stMove->xZ - (stPos.xZ - MEC_M_Translation(p_stFrom).xZ);
    p_stDyn->ulEndFlags |= MEC_C_ulEndFlagGroundCollided;
    MEC_fn_vSetTranslationWords(&p_stDyn->m_stCurrentMatrix, &stPos);
    MEC_fn_vWallObstacleManagement(&stOut, p_stDyn, p_stMove, p_stNormal, &p_stWall->m_stNorm, xDT, 0);
    MEC_fn_vGroundAfterWall(p_stDyn, hSO, &stOut, &stPos, xDT);
    MEC_fn_vComputeSpeed(p_stDyn, xDT);
}

/* Sol seul : l'acteur suit le sol (cible pressée + translation du sol) ; le départ en est déduit (moins le
 * déplacement projeté). Premier appel, compte rendu, l'acteur n'était pas au sol : il prend pied
 * EN: Ground only: the actor follows the ground (pressed target + ground translation); the start is deduced
 * from it
 * (minus the projected movement). First call, report, the actor was not on the ground: it lands on its feet */
static void MEC_fn_vFollowGround(DNM_stDynamics *p_stDyn, MAT_tdstTransformation *p_stFrom,
                                 MAT_tdstTransformation *p_stTarget, DNM_stMecObstacle *p_stGround,
                                 MTH3D_tdstVector *p_stProj, MTH_tdxReal xDT)
{
    MAT_tdstTransformation *p_stCur = &p_stDyn->m_stCurrentMatrix;
    MTH3D_tdstVector stPos;

    stPos.xY = MEC_M_Translation(p_stTarget).xY + p_stGround->m_stTranslation.xY;
    stPos.xZ = MEC_M_Translation(p_stTarget).xZ + p_stGround->m_stTranslation.xZ;
    stPos.xX = MEC_M_Translation(p_stTarget).xX + p_stGround->m_stTranslation.xX;
    MEC_fn_vSetTranslationWords(p_stCur, &stPos);
    stPos.xY = MEC_M_Translation(p_stCur).xY - p_stProj->xY;
    stPos.xZ = MEC_M_Translation(p_stCur).xZ - p_stProj->xZ;
    stPos.xX = MEC_M_Translation(p_stCur).xX - p_stProj->xX;
    MEC_fn_vSetTranslationWords(p_stFrom, &stPos);
    if (MEC_g_lWallSlideMode == 1 && (p_stDyn->ulEndFlags & DNM_C_ulEndFlagReportCharacter)
        && (p_stDyn->m_pstReport->m_ulPrevSurfaceState & MEC_C_ulSurfaceStateOnGround) != MEC_C_ulSurfaceStateOnGround)
        p_stDyn->ulEndFlags |= MEC_C_ulEndFlagLanding;
    MEC_fn_vComputeSpeed(p_stDyn, xDT);
}

/* 0x14ea30 — gestion des obstacles d'un acteur au sol (appel récursif tant qu'il reste un déplacement ; au-delà de
 * 3 appels, compteur MEC_g_lWallSlideMode, la position de départ est gardée). Le déplacement de l'image est
 * projeté sur le plan du sol (normale du sol du compte rendu, à défaut Z) ; deux collisions : déplacement projeté
 * horizontal (seuls les murs gardés), puis descente d'une position relevée (pente × déplacement, au moins 0,35)
 * vers une position pressée contre le sol. Selon le sol retenu (MEC_fn_pSelectGround) et le mur le plus proche :
 * suivre le sol, glisser le long du mur, suivre un acteur porteur, ou tomber
 *
 * EN: obstacle handling of an actor on the ground (recursive call as long as some movement remains; beyond
 * 3 calls, counter MEC_g_lWallSlideMode, the starting position is kept). The frame's movement is
 * projected onto the ground plane (ground normal of the report, failing that Z); two collisions: horizontal
 * projected movement (only walls kept), then descent from a raised position (slope × movement, at least
 * 0.35)
 * to a position pressed against the ground. According to the retained ground (MEC_fn_pSelectGround) and the
 * closest wall: follow the ground, slide along the wall, follow a carrying actor, or fall */
void MEC_fn_vGroundObstacleManagement(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MTH_tdxReal xDT)
{
    MAT_tdstTransformation *p_stCur = &p_stDyn->m_stCurrentMatrix;
    MAT_tdstTransformation *p_stFrom;
    MAT_tdstTransformation stFromCollision;     /* départ à la translation de collision
                                                 * EN: start at the collision translation */
    MAT_tdstTransformation stTarget;            /* cible : départ + déplacement projeté, pressée contre le sol
                                                 * EN: target: start + projected movement, pressed against the ground */
    MAT_tdstTransformation stRaised;            /* départ + déplacement projeté, relevé
                                                 * EN: start + projected movement, raised */
    MTH3D_tdstVector stUp = { MEC_C_xZero, MEC_C_xZero, MEC_C_xOne };
    MTH3D_tdstVector stAdjust = { MEC_C_xZero, MEC_C_xZero, MEC_C_xZero };
    MTH3D_tdstVector stMove, stProj, stNormalPart, stDirection, stPos, stV;
    MTH3D_tdstVector *p_stNormal;
    MTH_tdxReal xSlope = p_stDyn->m_xSlopeLimit;
    MTH_tdxReal xMinusSlope = -xSlope;
    MTH_tdxReal xBestDist = MEC_C_xFarDistance;
    MTH_tdxReal xLen, xDot, xDown, xStep;
    DNM_tdstObstacle *p_stReportGround = NULL;
    DNM_stMecObstacle *p_stGround, *p_stWall = NULL, *p_stCharGround = NULL, *p_stObs;
    ubiS32 lNbObs, lNbHoriz, lReportIndex = 0, i, j;
    ubiU8 bFirst, bStep;

    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagReportCharacter)
        p_stReportGround = &p_stDyn->m_pstReport->m_stGround;
    R3_MemMove(&stTarget, p_stCur, sizeof(MAT_tdstTransformation));
    R3_MemMove(&stRaised, &p_stDyn->m_stPreviousMatrix, sizeof(MAT_tdstTransformation));
    if (fn_ucCollSetGetCollComputeFrequencySO(hSO) > MEC_C_ucFrequencyEveryFrame) {
        p_stFrom = &stFromCollision;
        R3_MemMove(p_stFrom, &p_stDyn->m_stPreviousMatrix, sizeof(MAT_tdstTransformation));
        if (p_stFrom->eType == MAT_C_ucIdentityMatrix)
            p_stFrom->eType = MAT_C_ucTranslation;
        MEC_fn_vCopyWords((MTH3D_tdstVector *)&MEC_M_Translation(p_stFrom), &p_stDyn->m_stCollisionTranslation);
        MEC_M_Translation(p_stFrom).xW = MEC_C_xOne;
    } else {
        p_stFrom = &p_stDyn->m_stPreviousMatrix;
    }
    stMove.xY = MEC_M_Translation(p_stCur).xY - MEC_M_Translation(p_stFrom).xY;
    stMove.xZ = MEC_M_Translation(p_stCur).xZ - MEC_M_Translation(p_stFrom).xZ;
    stMove.xX = MEC_M_Translation(p_stCur).xX - MEC_M_Translation(p_stFrom).xX;
    if ((p_stDyn->ulEndFlags & MEC_C_ulEndFlagCollisionPending) && MEC_g_lWallSlideMode == 0)
        MEC_fn_vGroundFreeStart(p_stDyn, hSO, p_stFrom, &stAdjust);
    if (++MEC_g_lWallSlideMode > MEC_C_lMaxGroundRecursion) {
        p_stDyn->ulEndFlags |= MEC_C_ulEndFlagGroundCollided;
        MEC_fn_vGroundFreeStart(p_stDyn, hSO, p_stFrom, &stAdjust);
        MEC_fn_vSetTranslationWords(p_stCur, (MTH3D_tdstVector *)&MEC_M_Translation(p_stFrom));
        p_stDyn->m_stPreviousSpeed.xX = MEC_C_xZero;
        p_stDyn->m_stPreviousSpeed.xY = MEC_C_xZero;
        p_stDyn->m_stPreviousSpeed.xZ = MEC_C_xZero;
        return;
    }

    /* normale du sol du compte rendu (sauf pendant une gestion de base, ou si elle est nulle), à défaut Z
     * EN: ground normal of the report (except during a basic handling, or if it is zero), failing that Z */
    p_stNormal = &stUp;
    if (p_stReportGround != NULL && !(p_stDyn->ulEndFlags & MEC_C_ulEndFlagCollisionPending)) {
        p_stNormal = &p_stReportGround->m_stNorm;
        if ((R3_FloatBits(p_stNormal->xX) & 0x7FFFFFFFu) == 0 && (R3_FloatBits(p_stNormal->xY) & 0x7FFFFFFFu) == 0
            && (R3_FloatBits(p_stNormal->xZ) & 0x7FFFFFFFu) == 0)
            p_stNormal = &stUp;
    }
    xDot = R3_FMA(stMove.xZ, p_stNormal->xZ, R3_FMA(stMove.xX, p_stNormal->xX, stMove.xY * p_stNormal->xY));
    stNormalPart.xX = xDot * p_stNormal->xX;
    stNormalPart.xY = xDot * p_stNormal->xY;
    stNormalPart.xZ = xDot * p_stNormal->xZ;
    stProj.xX = stMove.xX - stNormalPart.xX;
    stProj.xY = stMove.xY - stNormalPart.xY;
    stProj.xZ = stMove.xZ - stNormalPart.xZ;
    xLen = (MTH_tdxReal)sqrt(stProj.xZ * stProj.xZ + (stProj.xX * stProj.xX + stProj.xY * stProj.xY));
    if (MEC_g_lWallSlideMode == 1) {
        ubiU8 bMoving = 1;

        if (!(xLen > MEC_C_xBigMove) && !(p_stDyn->ulEndFlags & MEC_C_ulEndFlagGroundCollided))
            bMoving = 0;
        MEC_g_ucUnknown1ef1b8 = (bMoving != 0 || (p_stDyn->ulEndFlags & MEC_C_ulEndFlagCollisionPending)) ? 1 : 0;
        p_stDyn->ulEndFlags &= ~MEC_C_ulEndFlagGroundCollided;
    } else if (MEC_g_ucUnknown1ef1b8 == 0 && (p_stDyn->ulEndFlags & MEC_C_ulEndFlagGroundCollided)) {
        MEC_g_ucUnknown1ef1b8 = 1;
    }

    /* direction du déplacement pour les marches : relative à la plate-forme si l'acteur en a une
     * EN: movement direction for steps: relative to the platform if the actor has one */
    if ((p_stDyn->ulEndFlags & MEC_C_ulEndFlagPlatform) && p_stDyn->m_hPlatform != NULL) {
        MAT_tdstTransformation *p_stPlat = &p_stDyn->m_stComplexMatrix1;
        MTH_tdxReal xDot2;

        stDirection.xY = MEC_M_Translation(p_stCur).xY - MEC_M_Translation(p_stPlat).xY;
        stDirection.xZ = MEC_M_Translation(p_stCur).xZ - MEC_M_Translation(p_stPlat).xZ;
        stDirection.xX = MEC_M_Translation(p_stCur).xX - MEC_M_Translation(p_stPlat).xX;
        xDot2 = R3_FMA(stDirection.xZ, p_stNormal->xZ,
                       R3_FMA(stDirection.xX, p_stNormal->xX, stDirection.xY * p_stNormal->xY));
        stV.xX = xDot2 * p_stNormal->xX;
        stV.xY = xDot2 * p_stNormal->xY;
        stV.xZ = xDot2 * p_stNormal->xZ;
        stDirection.xX = stDirection.xX - stV.xX;
        stDirection.xY = stDirection.xY - stV.xY;
        stDirection.xZ = stDirection.xZ - stV.xZ;
    } else {
        MEC_fn_vCopyWords(&stDirection, &stProj);
    }

    /* déplacement projeté négligeable mais composante selon la normale : gestion de base
     * EN: projected movement negligible but component along the normal: basic handling */
    if (xLen < MEC_C_xTinyMove
        && (MTH_tdxReal)sqrt(stNormalPart.xZ * stNormalPart.xZ
                             + (stNormalPart.xX * stNormalPart.xX + stNormalPart.xY * stNormalPart.xY))
               > MEC_C_xTinyMove
        && (!(p_stDyn->ulEndFlags & MEC_C_ulEndFlagPlatform) || p_stDyn->m_hPlatform == NULL)
        && !(p_stDyn->ulEndFlags & MEC_C_ulEndFlagCollisionPending)) {
        MEC_fn_vBaseObstacleManagement(p_stDyn, hSO, xDT);
        p_stDyn->ulEndFlags &= ~MEC_C_ulEndFlagCollisionPending;
        if ((MEC_g_stCollideState.ulFlags & MEC_C_ulCollideStateGroundBit)
            && MEC_fn_xGetSlide(p_stDyn, &MEC_g_stCollideState.stGround) == MEC_C_xZero)
            p_stDyn->ulEndFlags |= DNM_C_ulEndFlagNoGravity;
        return;
    }

    /* cible pressée contre le sol : départ + déplacement projeté, descendu de pente × longueur (au moins 0,35 ;
     * pendant une gestion de base, au plus la chute de l'image)
     * EN: target pressed against the ground: start + projected movement, lowered by slope × length (at least 0.35;
     * during a basic handling, at most the frame's fall) */
    xDown = xMinusSlope * xLen;
    if (xDown > -MEC_C_xGroundMinStep)
        xDown = -MEC_C_xGroundMinStep;
    if (p_stDyn->ulEndFlags & MEC_C_ulEndFlagCollisionPending) {
        MTH_tdxReal xFall = p_stDyn->m_stPreviousSpeed.xZ * xDT;

        if (xDown > xFall)
            xDown = xFall;
    }
    MEC_fn_vSetTranslationWords(&stTarget, (MTH3D_tdstVector *)&MEC_M_Translation(p_stFrom));
    MEC_M_Translation(&stTarget).xX = MEC_M_Translation(&stTarget).xX + stProj.xX;
    MEC_M_Translation(&stTarget).xY = MEC_M_Translation(&stTarget).xY + stProj.xY;
    MEC_M_Translation(&stTarget).xZ = MEC_M_Translation(&stTarget).xZ + stProj.xZ;
    stV.xY = xDown * p_stNormal->xY;
    stV.xX = xDown * p_stNormal->xX;
    stV.xZ = xDown * p_stNormal->xZ;
    MAT_fn_vTranslate(&stTarget, &stV);

    /* déplacement projeté horizontal : seuls les murs comptent
     * EN: horizontal projected movement: only the walls count */
    lNbHoriz = 0;
    MEC_fn_vTranslationPlus(&stPos, p_stFrom, &stProj);
    MAT_fn_vSetTranslation(&stRaised, &stPos);
    if (MEC_fn_bCollision(&lNbHoriz, CAM_g_d_stCollisionObstacles, p_stDyn, hSO, p_stFrom, &stRaised, 1)) {
        for (i = 0; i < lNbHoriz; i++) {
            p_stObs = &CAM_g_d_stCollisionObstacles[i];
            if (p_stObs->m_xType != DNM_C_xObsDeleted && !MEC_fn_bWallNormal(p_stDyn, &p_stObs->m_stNorm))
                p_stObs->m_xType = DNM_C_xObsDeleted;
        }
        MEC_fn_vReportCollision(p_stDyn, hSO, lNbHoriz, CAM_g_d_stCollisionObstacles, lNbHoriz);
    }

    /* descente de la position relevée vers la cible (obstacles rangés après ceux du déplacement horizontal)
     * EN: descent from the raised position to the target (obstacles stored after those of the horizontal movement) */
    xStep = xSlope * xLen;
    if (xStep < MEC_C_xGroundMinStep)
        xStep = MEC_C_xGroundMinStep;
    MEC_fn_vTranslationPlus(&stPos, p_stFrom, &stProj);
    MAT_fn_vSetTranslation(&stRaised, &stPos);
    stV.xY = xStep * p_stNormal->xY;
    stV.xX = xStep * p_stNormal->xX;
    stV.xZ = xStep * p_stNormal->xZ;
    MAT_fn_vTranslate(&stRaised, &stV);
    MEC_g_lMaxNbObstacles = MEC_C_lMaxObstacles - lNbHoriz;
    MEC_fn_bCollision(&lNbObs, &CAM_g_d_stCollisionObstacles[lNbHoriz], p_stDyn, hSO, &stRaised, &stTarget, 1);
    MEC_g_lMaxNbObstacles = MEC_C_lMaxObstacles;
    lNbObs = lNbObs + lNbHoriz;
    if (lNbObs == 0) {
        MEC_fn_vGroundNoSupport(p_stDyn, &stNormalPart, &stTarget, p_stFrom, &stProj, xDT);
        return;
    }

    /* sol retenu, marche, arêtes, obstacles écartés | EN: retained ground, step, edges, discarded obstacles */
    p_stGround = MEC_fn_pSelectGround(p_stDyn, lNbObs - lNbHoriz, &CAM_g_d_stCollisionObstacles[lNbHoriz], &stProj,
                                      &bFirst);
    if (p_stGround != NULL)
        bStep = MEC_fn_bDetectStep(p_stDyn, lNbObs - lNbHoriz, &CAM_g_d_stCollisionObstacles[lNbHoriz], p_stGround,
                                   &stDirection);
    else
        bStep = 0;
    if (bStep == 0 && MEC_g_lWallSlideMode == 1)
        MEC_fn_vEdgeAnalysis(p_stDyn, lNbObs - lNbHoriz, &CAM_g_d_stCollisionObstacles[lNbHoriz], p_stGround);
    if (bFirst != 0)
        MEC_fn_vDeleteWallEdge(lNbObs, CAM_g_d_stCollisionObstacles, p_stDyn);
    MEC_fn_vDeleteUnderGroundWall(lNbObs, CAM_g_d_stCollisionObstacles, p_stDyn, p_stGround);
    MEC_fn_vDeleteOnGroundBackFace(lNbObs, CAM_g_d_stCollisionObstacles, p_stDyn, &stDirection, p_stGround);
    if (MEC_fn_bMainActor(hSO) && MEC_g_lWallSlideMode == 1)
        MEC_fn_vCrashAnalysis(p_stDyn, lNbObs, CAM_g_d_stCollisionObstacles);
    if (lNbHoriz != 0) {
        for (i = 0; i < lNbHoriz; i++) {
            p_stObs = &CAM_g_d_stCollisionObstacles[i];
            if (p_stObs->m_xType != DNM_C_xObsDeleted && p_stObs->m_xRate < MEC_C_xZero)
                MEC_fn_bGroundNormal(p_stDyn, &p_stObs->m_stNorm); /* résultat non utilisé | EN: result not used */
        }
    }
    /* mur le plus proche (distance horizontale du contact au départ ; à défaut, premier obstacle ni sol ni mur) ;
     * acteur porté (plafond acteur écarté au premier appel)
     * EN: closest wall (horizontal distance from the contact to the start; failing that, first obstacle neither
     * ground
     * nor wall); carried actor (actor ceiling discarded on the first call) */
    for (j = 0; j < lNbObs; j++) {
        p_stObs = &CAM_g_d_stCollisionObstacles[j];
        if (p_stObs->m_xType == DNM_C_xObsDeleted)
            continue;
        if (MEC_fn_bGroundNormal(p_stDyn, &p_stObs->m_stNorm)) {
            if (p_stGround == p_stObs)
                lReportIndex = j;
            continue;
        }
        if (MEC_fn_bCarriedActorObstacle(p_stObs, p_stCharGround)) {
            if (!MEC_fn_bGroundNormal(p_stDyn, &p_stObs->m_stNorm))
                p_stCharGround = p_stObs;
            if (MEC_fn_bCeilObstacle(p_stDyn, p_stObs) && MEC_g_lWallSlideMode == 1)
                p_stObs->m_xType = DNM_C_xObsDeleted;
        }
        if (MEC_fn_bWallNormal(p_stDyn, &p_stObs->m_stNorm)) {
            MTH_tdxReal xDist;

            stV.xY = p_stObs->m_stContact.xY - MEC_M_Translation(p_stFrom).xY;
            stV.xX = p_stObs->m_stContact.xX - MEC_M_Translation(p_stFrom).xX;
            xDist = stV.xX * stV.xX + stV.xY * stV.xY;
            if (xDist < xBestDist) {
                xBestDist = xDist;
                p_stWall = p_stObs;
                lReportIndex = j;
            }
        } else if (p_stWall == NULL) {
            p_stWall = p_stObs;
            lReportIndex = j;
        }
    }
    MEC_fn_vReportCollision(p_stDyn, hSO, lNbObs - lNbHoriz, &CAM_g_d_stCollisionObstacles[lNbHoriz], lReportIndex);

    if ((p_stDyn->ulEndFlags & MEC_C_ulEndFlagFallOnEdge) && (p_stDyn->ulEndFlags & MEC_C_ulEndFlagKeepHorizontalMove)
        && p_stWall == NULL) {
        MEC_fn_vTranslationPlus(&stPos, p_stFrom, &stProj);
        MAT_fn_vSetTranslation(p_stCur, &stPos);
        MEC_fn_vComputeSpeed(p_stDyn, xDT);
        return;
    }
    if (p_stGround == NULL) {
        if (p_stWall != NULL)
            MEC_fn_vWallWithoutGround(p_stDyn, hSO, p_stFrom, &stTarget, p_stWall, p_stNormal, &stMove, &stAdjust,
                                      lNbObs, lNbHoriz, xDT);
        else
            MEC_fn_vGroundNoSupport(p_stDyn, &stNormalPart, &stTarget, p_stFrom, &stProj, xDT);
        return;
    }
    if (MEC_fn_xGetSlide(p_stDyn, p_stGround) == MEC_C_xZero)
        p_stDyn->ulEndFlags |= DNM_C_ulEndFlagNoGravity;
    if (p_stWall == NULL) {
        MEC_fn_vFollowGround(p_stDyn, p_stFrom, &stTarget, p_stGround, &stProj, xDT);
    } else if (p_stCharGround != NULL && MEC_g_lWallSlideMode == 1) {
        MEC_fn_vGroundOnActor(p_stDyn, hSO, p_stFrom, p_stGround, &stMove, &stAdjust, xDT);
        MEC_fn_vComputeSpeed(p_stDyn, xDT);
    } else {
        MEC_fn_vGroundAndWall(p_stDyn, hSO, p_stFrom, p_stGround, p_stWall, p_stCharGround, &stMove, &stAdjust, xDT);
    }
}

/* ===================================================================================================== *
 * Vague 12 : nage (MEC_fn_vSwimObstacleManagement) et réponse de la collision de base
 * (MEC_fn_vCollideBaseMechanic). Les deux partagent la même réponse : vitesse = glissement × composante
 * tangentielle + rebond × déplacement réfléchi, sur la normale de l'obstacle (ou la moyenne des normales).
 * =====================================================================================================
 *
 * EN: ===================================================================================================== *
 * Wave 12: swimming (MEC_fn_vSwimObstacleManagement) and basic collision response
 * (MEC_fn_vCollideBaseMechanic). Both share the same response: speed = slide × tangential
 * component + rebound × reflected movement, on the obstacle's normal (or the average of the normals).
 * ===================================================================================================== */

#define MEC_C_xSwimDepth 1.2000000476837158f        /* sous la surface de l'eau (MEC_g_xBackFaceHeight - 1,2)
                                                     * EN: below the water surface (MEC_g_xBackFaceHeight - 1.2) */
#define MEC_C_xSwimFrontalCos -0.8659999966621399f  /* nage droit dans l'obstacle (cos 150°) : arrêt
                                                     * EN: swims straight into the obstacle (cos 150°): stop */
#define MEC_C_xSwimBackCos -0.41999998688697815f    /* obstacle franchement opposé au déplacement (supposé)
                                                     * EN: obstacle clearly opposed to the movement (assumed) */
#define MEC_C_xMinusOne -1.0f
#define MEC_C_ulCollideStateWater 0x00000040u       /* MEC_g_stCollideState : l'acteur touche une eau
                                                     * EN: MEC_g_stCollideState: the actor touches a water */
#define MEC_C_ulEndFlagKeepEdges 0x00400000u        /* transmis à MEC_fn_bCollision (DNM_C_ulEndFlagKeepEdges)
                                                     * EN: passed to MEC_fn_bCollision (DNM_C_ulEndFlagKeepEdges) */
#define MEC_C_ulFlagWallKeepFall 0x00000100u        /* ulFlags : contre un mur, la vitesse garde la chute de
                                                       l'image (supposé)
                                                       EN: ulFlags: against a wall, the speed keeps the fall of
                                                       the frame (assumed) */
#define GMT_C_xIdWater 0x4000                       /* même bit que GMT_C_xIdBackFaceKept de mec.c : surface
                                                       d'eau quand les deux matériaux le portent (supposé)
                                                       EN: same bit as GMT_C_xIdBackFaceKept of mec.c: water
                                                       surface when both materials carry it (assumed) */

extern ubiS32 MEC_g_bWallSpeedAnyRatio;

/* Le matériau de jeu a-t-il un matériau de collision portant le bit d'eau ? (faux si le matériau est invalide)
 * EN: Does the game material have a collision material carrying the water bit? (false if the material is
 * invalid) */
static inline ACP_tdxBool MEC_M_bWaterMaterial(GMT_tdstGameMaterial *hGameMat)
{
    GMT_tdstCollideMaterial *hCollideMat = hGameMat->hCollideMaterial;

    return hCollideMat != GMT_C_InvalidCollideMaterial && (hCollideMat->xIdentifier & GMT_C_xIdWater) == GMT_C_xIdWater;
}

/* Surface d'eau : matériau touché puis matériau de l'acteur portent le bit d'eau
 * EN: Water surface: touched material then actor's material carry the water bit */
static inline ACP_tdxBool MEC_M_bWaterObstacle(DNM_stMecObstacle *p_stObs)
{
    return MEC_M_bWaterMaterial(p_stObs->m_hCollidedMaterial) && MEC_M_bWaterMaterial(p_stObs->m_hMyMaterial);
}

/* x vaut-il ±0 ? (test sur les bits) | EN: is x ±0? (test on the bits) */
static inline ACP_tdxBool MEC_M_bIsZeroBits(MTH_tdxReal x)
{
    return (R3_FloatBits(x) & 0x7FFFFFFFu) == 0;
}

/* Obstacle de type 7 ou 8 (test sur 16 bits non signés, comme l'original)
 * EN: Obstacle of type 7 or 8 (test on unsigned 16 bits, like the original) */
static inline ACP_tdxBool MEC_M_bIsType7Or8(ubiS16 xType)
{
    return (ubiU16)(xType - DNM_C_xObsType7) <= 1;
}

/* Normale moyenne (normée) des obstacles gardés ; NULL si elle est nulle
 * EN: Average normal (normalized) of the kept obstacles; NULL if it is zero */
static MTH3D_tdstVector *MEC_fn_pAverageNormal(MTH3D_tdstVector *p_stAverage, ubiS32 *p_lNbObs,
                                               DNM_stMecObstacle *a_stObs)
{
    MTH_tdxReal xInv;
    ubiS32 i;

    for (i = 0; i < *p_lNbObs; i++) {
        if (a_stObs[i].m_xType == DNM_C_xObsDeleted)
            continue;
        p_stAverage->xY = p_stAverage->xY + a_stObs[i].m_stNorm.xY;
        p_stAverage->xZ = p_stAverage->xZ + a_stObs[i].m_stNorm.xZ;
        p_stAverage->xX = p_stAverage->xX + a_stObs[i].m_stNorm.xX;
    }
    if (MEC_M_bIsZeroBits(p_stAverage->xX) && MEC_M_bIsZeroBits(p_stAverage->xY) && MEC_M_bIsZeroBits(p_stAverage->xZ))
        return NULL;
    xInv = MEC_C_xOne / (MTH_tdxReal)sqrt(p_stAverage->xZ * p_stAverage->xZ
                                          + (p_stAverage->xX * p_stAverage->xX + p_stAverage->xY * p_stAverage->xY));
    p_stAverage->xX = xInv * p_stAverage->xX;
    p_stAverage->xY = xInv * p_stAverage->xY;
    p_stAverage->xZ = xInv * p_stAverage->xZ;
    return p_stAverage;
}

/* Réponse à l'obstacle de normale p_stNormal : déplacement de l'image (*p_stMove, de longueur *p_xLen, direction
 * normée *p_stDir si elle n'est pas nulle) et vitesse *p_stSpeed = glissement × partie tangentielle + rebond ×
 * déplacement réfléchi
 * EN: Response to the obstacle of normal p_stNormal: movement of the frame (*p_stMove, of length *p_xLen,
 * normalized direction *p_stDir if it is not zero) and speed *p_stSpeed = slide × tangential part + rebound
 * ×
 * reflected movement */
static void MEC_fn_vBounceSpeed(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stNormal, MTH_tdxReal xSlide,
                                MTH_tdxReal xRebound, MTH3D_tdstVector *p_stMove, MTH_tdxReal *p_xLen,
                                MTH3D_tdstVector *p_stDir, MTH3D_tdstVector *p_stSpeed)
{
    MAT_tdstTransformation *p_stPrev = &p_stDyn->m_stPreviousMatrix, *p_stCur = &p_stDyn->m_stCurrentMatrix;
    MTH3D_tdstVector stTangent, stReflected;
    MTH_tdxReal xMinusDot, xInv;

    p_stMove->xX = MEC_M_Translation(p_stCur).xX - MEC_M_Translation(p_stPrev).xX;
    p_stMove->xY = MEC_M_Translation(p_stCur).xY - MEC_M_Translation(p_stPrev).xY;
    p_stMove->xZ = MEC_M_Translation(p_stCur).xZ - MEC_M_Translation(p_stPrev).xZ;
    *p_xLen = (MTH_tdxReal)sqrt(p_stMove->xZ * p_stMove->xZ + (p_stMove->xX * p_stMove->xX + p_stMove->xY * p_stMove->xY));
    xMinusDot = -R3_FMA(p_stMove->xZ, p_stNormal->xZ,
                        R3_FMA(p_stMove->xX, p_stNormal->xX, p_stMove->xY * p_stNormal->xY));
    stTangent.xX = p_stMove->xX + p_stNormal->xX * xMinusDot;
    stTangent.xY = p_stMove->xY + p_stNormal->xY * xMinusDot;
    stTangent.xZ = p_stMove->xZ + p_stNormal->xZ * xMinusDot;
    stReflected.xX = stTangent.xX + p_stNormal->xX * xMinusDot;
    stReflected.xY = stTangent.xY + p_stNormal->xY * xMinusDot;
    stReflected.xZ = stTangent.xZ + p_stNormal->xZ * xMinusDot;
    p_stSpeed->xX = xSlide * stTangent.xX + xRebound * stReflected.xX;
    p_stSpeed->xY = xSlide * stTangent.xY + xRebound * stReflected.xY;
    p_stSpeed->xZ = xSlide * stTangent.xZ + xRebound * stReflected.xZ;
    /* l'original teste ici si la vitesse est presque nulle sans utiliser le résultat : seule la racine reste
     * EN: here the original tests whether the speed is nearly zero without using the result: only the root remains */
    sqrt(p_stSpeed->xZ * p_stSpeed->xZ + (p_stSpeed->xX * p_stSpeed->xX + p_stSpeed->xY * p_stSpeed->xY));
    if (!MEC_fn_bNearlyNullVector(p_stMove)) {
        xInv = MEC_C_xOne / *p_xLen;
        p_stDir->xX = xInv * p_stMove->xX;
        p_stDir->xY = xInv * p_stMove->xY;
        p_stDir->xZ = xInv * p_stMove->xZ;
    }
}

/* Vitesse rendue horizontale, de même longueur (près de la surface de l'eau)
 * EN: Speed made horizontal, of the same length (near the water surface) */
static void MEC_fn_vHorizontalSpeed(MTH3D_tdstVector *p_stV)
{
    MTH_tdxReal xLen, xInv;

    xLen = (MTH_tdxReal)sqrt(p_stV->xZ * p_stV->xZ + (p_stV->xX * p_stV->xX + p_stV->xY * p_stV->xY));
    p_stV->xZ = MEC_C_xZero;
    if (MEC_fn_bNearlyNullVector(p_stV))
        return;
    xInv = MEC_C_xOne / (MTH_tdxReal)sqrt(p_stV->xZ * p_stV->xZ + (p_stV->xX * p_stV->xX + p_stV->xY * p_stV->xY));
    p_stV->xX = (p_stV->xX * xInv) * xLen;
    p_stV->xY = xLen * (xInv * p_stV->xY);
    p_stV->xZ = xLen * (xInv * p_stV->xZ);
}

/* Matrice précédente remplacée (si la collision n'est pas calculée à chaque image) par une copie dont la
 * translation est celle de collision
 * EN: Previous matrix replaced (if collision is not computed every frame) by a copy whose
 * translation is the collision one */
static MAT_tdstTransformation *MEC_fn_pCollisionFrom(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO,
                                                     MAT_tdstTransformation *p_stCopy)
{
    if (fn_ucCollSetGetCollComputeFrequencySO(hSO) > MEC_C_ucFrequencyEveryFrame) {
        R3_MemMove(p_stCopy, &p_stDyn->m_stPreviousMatrix, sizeof(MAT_tdstTransformation));
        MEC_fn_vSetTranslationWords(p_stCopy, &p_stDyn->m_stCollisionTranslation);
        return p_stCopy;
    }
    return &p_stDyn->m_stPreviousMatrix;
}

/* Index de l'obstacle du compte rendu (et du calcul du dégagement) : le dernier du premier obstacle gardé, du sol
 * (s'il existe) et de la première eau (0 s'il n'y en a pas)
 * EN: Index of the obstacle of the report (and of the clearing computation): the last of the first kept
 * obstacle,
 * the ground (if any) and the first water (0 if there is none) */
static ubiS32 MEC_fn_lReportIndex(ubiS32 lFirst, DNM_stMecObstacle *p_stGround, ubiS32 lGround, ubiS32 lWater)
{
    if (p_stGround != NULL && lGround > lFirst)
        lFirst = lGround;
    if (lWater > lFirst)
        lFirst = lWater;
    return lFirst;
}

/* 0x14daa0 — gestion des obstacles d'un acteur qui nage. Collision entre la position précédente et la courante :
 * - aucune : sous la surface d'une eau vue récemment (MEC_g_lBackFaceCounter < 10), l'acteur est maintenu à
 *   1,2 sous la surface ;
 * - un sol hors de l'eau : gestion au sol ;
 * - sinon réponse glissement/rebond sur la normale du premier obstacle (moyenne des normales si tous sont de
 *   type 7 ou 8, et alors arrêt si l'acteur nage droit dessus) ; près de la surface, la position est ramenée
 *   sous celle-ci et la vitesse rendue horizontale. S'il n'y a aucun obstacle de type 7 ou 8, une seconde
 *   collision qui rencontre un obstacle (autre que l'eau) de normale différente annule le déplacement.
 *
 * EN: obstacle handling of a swimming actor. Collision between the previous position and the current one:
 * - none: under the surface of a recently seen water (MEC_g_lBackFaceCounter < 10), the actor is held
 *   1.2 below the surface;
 * - a ground out of the water: ground handling;
 * - otherwise slide/rebound response on the normal of the first obstacle (average of the normals if all are
 * of
 *   type 7 or 8, and then stop if the actor swims straight at it); near the surface, the position is
 * brought
 *   back below it and the speed made horizontal. If there is no obstacle of type 7 or 8, a second
 *   collision that meets an obstacle (other than water) with a different normal cancels the movement. */
void MEC_fn_vSwimObstacleManagement(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, MTH_tdxReal xDT)
{
    MAT_tdstTransformation *p_stCur = &p_stDyn->m_stCurrentMatrix;
    MAT_tdstTransformation *p_stPrev, *p_stPlatform = NULL;
    MAT_tdstTransformation stFromCollision;
    MTH3D_tdstVector stAverage = { MEC_C_xZero, MEC_C_xZero, MEC_C_xZero };
    MTH3D_tdstVector stAdjust = { MEC_C_xZero, MEC_C_xZero, MEC_C_xZero };
    MTH3D_tdstVector stDir = { MEC_C_xZero, MEC_C_xZero, MEC_C_xZero };
    MTH3D_tdstVector stMove, stSpeed, stPos, stNewPos, stV, stFirstNormal;
    MTH3D_tdstVector *p_stNormal;
    MTH_tdxReal xSlide, xRebound, xLen, xRate, xHeight, xFactor;
    DNM_stMecObstacle *p_stGround = NULL, *p_stFirst = NULL, *p_stObs, *a_stObs;
    ubiS32 lNbObs, lGroundIndex = 0, lFirstIndex = 0, lWaterIndex = 0, i;
    ubiU8 bAllType78 = 1, bSomeType78 = 0, bWaterMaterial = 0, bAboveSurface = 0;

    p_stPrev = MEC_fn_pCollisionFrom(p_stDyn, hSO, &stFromCollision);
    if (!MEC_fn_bCollision(&lNbObs, CAM_g_d_stCollisionObstacles, p_stDyn, hSO, p_stPrev, p_stCur,
                           (p_stDyn->ulEndFlags & MEC_C_ulEndFlagKeepEdges) ? 1 : 0)) {
        /* aucun obstacle : maintenu sous la surface d'une eau vue récemment
         * EN: no obstacle: held below the surface of a recently seen water */
        p_stDyn->ulEndFlags &= ~MEC_C_ulEndFlagCollideObstacle;
        if (MEC_g_lBackFaceCounter < MEC_C_lBackFaceCounterMax) {
            xHeight = MEC_g_xBackFaceHeight - MEC_C_xSwimDepth;
            if (MEC_M_Translation(p_stCur).xZ > xHeight) {
                stV.xX = MEC_C_xZero;
                stV.xY = MEC_C_xZero;
                stV.xZ = xHeight - MEC_M_Translation(p_stCur).xZ;
                MAT_fn_vTranslate(p_stCur, &stV);
            }
        }
        return;
    }
    p_stPrev = &p_stDyn->m_stPreviousMatrix;
    if (p_stDyn->ulEndFlags & MEC_C_ulEndFlagPlatform)
        p_stPlatform = &p_stDyn->m_stComplexMatrix1;

    /* un sol hors de l'eau : gestion au sol | EN: a ground out of the water: ground handling */
    for (i = 0; i < lNbObs && p_stGround == NULL; i++) {
        p_stObs = &CAM_g_d_stCollisionObstacles[i];
        if (p_stObs->m_xType != DNM_C_xObsDeleted && MEC_fn_bGroundNormal(p_stDyn, &p_stObs->m_stNorm)) {
            p_stGround = p_stObs;
            lGroundIndex = i;
        }
    }
    if (p_stGround != NULL && (MEC_g_stCollideState.ulFlags & MEC_C_ulCollideStateWater) != MEC_C_ulCollideStateWater) {
        MEC_fn_vGroundObstacleManagement(p_stDyn, hSO, xDT);
        MEC_g_stCollideState.ulFlags &= ~MEC_C_ulCollideStateWater;
        return;
    }

    /* premier obstacle gardé ; eau, types 7 et 8 | EN: first kept obstacle; water, types 7 and 8 */
    a_stObs = CAM_g_d_stCollisionObstacles;
    for (i = 0; i < lNbObs && p_stFirst == NULL; i++) {
        if (a_stObs[i].m_xType != DNM_C_xObsDeleted) {
            p_stFirst = &a_stObs[i];
            lFirstIndex = i;
        }
    }
    for (i = 0; i < lNbObs; i++) {
        p_stObs = &a_stObs[i];
        if (MEC_M_bWaterMaterial(p_stObs->m_hCollidedMaterial))
            bWaterMaterial = 1;                 /* même pour un obstacle écarté | EN: even for a discarded obstacle */
        if (p_stObs->m_xType == DNM_C_xObsDeleted)
            continue;
        if (MEC_M_bWaterObstacle(p_stObs) && lWaterIndex == 0)
            lWaterIndex = i;
        if (MEC_M_bIsType7Or8(p_stObs->m_xType))
            bSomeType78 = 1;
        else
            bAllType78 = 0;
    }
    if (p_stFirst == NULL)
        return;
    lFirstIndex = MEC_fn_lReportIndex(lFirstIndex, p_stGround, lGroundIndex, lWaterIndex);
    MEC_fn_vReportCollision(p_stDyn, hSO, lNbObs, a_stObs, lFirstIndex);
    p_stNormal = &p_stFirst->m_stNorm;
    if (bAllType78 && MEC_fn_pAverageNormal(&stAverage, &lNbObs, CAM_g_d_stCollisionObstacles) != NULL)
        p_stNormal = &stAverage;

    xSlide = MEC_fn_xGetSlide(p_stDyn, p_stFirst);
    xRebound = MEC_fn_xGetRebound(p_stDyn, p_stFirst);
    MEC_fn_vBounceSpeed(p_stDyn, p_stNormal, xSlide, xRebound, &stMove, &xLen, &stDir, &stSpeed);

    /* nage droit dans la paroi : la position précédente est gardée, la vitesse annulée
     * EN: swims straight into the side: the previous position is kept, the speed cancelled */
    if (bAllType78
        && R3_FMA(p_stNormal->xZ, stDir.xZ, R3_FMA(p_stNormal->xX, stDir.xX, p_stNormal->xY * stDir.xY))
               < MEC_C_xSwimFrontalCos) {
        MEC_fn_vSetTranslationWords(p_stCur, (MTH3D_tdstVector *)&MEC_M_Translation(p_stPrev));
        p_stDyn->m_stPreviousSpeed.xX = MEC_C_xZero;
        p_stDyn->m_stPreviousSpeed.xY = MEC_C_xZero;
        p_stDyn->m_stPreviousSpeed.xZ = MEC_C_xZero;
        return;
    }

    /* position dégagée des obstacles ; au-dessus de la surface d'une eau vue récemment, ramenée sous celle-ci
     * (le long de l'obstacle s'il n'est pas l'eau)
     * EN: position cleared of the obstacles; above the surface of a recently seen water, brought back below it
     * (along the obstacle if it is not the water) */
    xRate = p_stFirst->m_xRate;
    MEC_fn_vComputeAdjustVector(&stAdjust, p_stDyn, lNbObs, CAM_g_d_stCollisionObstacles, lFirstIndex);
    stPos.xY = MEC_M_Translation(p_stCur).xY + stAdjust.xY;
    stPos.xZ = MEC_M_Translation(p_stCur).xZ + stAdjust.xZ;
    stPos.xX = MEC_M_Translation(p_stCur).xX + stAdjust.xX;
    if (MEC_g_lBackFaceCounter < MEC_C_lBackFaceCounterMax) {
        xHeight = MEC_g_xBackFaceHeight - MEC_C_xSwimDepth;
        if (stPos.xZ > xHeight) {
            bAboveSurface = 1;
            stV.xX = MEC_C_xZero;
            stV.xY = MEC_C_xZero;
            stV.xZ = xHeight - stPos.xZ;
            if (!MEC_M_bWaterObstacle(p_stFirst)) {
                /* Z projeté sur le plan de l'obstacle, mis à l'échelle de la hauteur à rattraper
                 * EN: Z projected onto the obstacle plane, scaled to the height to make up */
                MTH3D_tdstVector *p_stN = &p_stFirst->m_stNorm;
                MTH3D_tdstVector stUp = { MEC_C_xZero, MEC_C_xZero, MEC_C_xOne };
                MTH_tdxReal xDot, xNorm, xInv;

                xDot = R3_FMA(p_stN->xZ, stUp.xZ, R3_FMA(p_stN->xX, stUp.xX, p_stN->xY * stUp.xY));
                stV.xX = stUp.xX - xDot * p_stN->xX;
                stV.xY = stUp.xY - xDot * p_stN->xY;
                stV.xZ = stUp.xZ - xDot * p_stN->xZ;
                xNorm = (MTH_tdxReal)sqrt(stV.xZ * stV.xZ + (stV.xX * stV.xX + stV.xY * stV.xY));
                if (!MEC_M_bIsZeroBits(xNorm)) {
                    MTH_tdxReal xK;

                    xInv = MEC_C_xOne / xNorm;
                    xK = (xHeight - stPos.xZ) * (xInv * xInv);
                    stV.xX = stV.xX * xK;
                    stV.xY = stV.xY * xK;
                    stV.xZ = stV.xZ * xK;
                } else {
                    stV.xX = MEC_C_xZero;
                    stV.xY = MEC_C_xZero;
                    stV.xZ = xHeight - stPos.xZ;
                }
            }
            stPos.xZ = stPos.xZ + stV.xZ;
            stPos.xY = stPos.xY + stV.xY;
            stPos.xX = stPos.xX + stV.xX;
        }
    }

    /* vitesse de la fin de l'image (après l'instant du choc), horizontale près de l'eau
     * EN: speed of the end of the frame (after the impact instant), horizontal near the water */
    xFactor = (xRate < MEC_C_xZero) ? MEC_C_xZero : MEC_C_xOne - xRate;
    stV.xX = xFactor * stSpeed.xX;
    stV.xY = xFactor * stSpeed.xY;
    stV.xZ = xFactor * stSpeed.xZ;
    if (bAboveSurface || bWaterMaterial)
        MEC_fn_vHorizontalSpeed(&stV);
    stNewPos.xX = stPos.xX + stV.xX;
    stNewPos.xY = stPos.xY + stV.xY;
    stNewPos.xZ = stPos.xZ + stV.xZ;
    MEC_fn_vCopyWords(&stPos, (MTH3D_tdstVector *)&MEC_M_Translation(p_stPrev));   /* position précédente
                                                                                    * EN: previous position */
    MEC_fn_vSetTranslationWords(p_stCur, &stNewPos);
    if (p_stDyn->ulEndFlags & MEC_C_ulEndFlagPlatform)
        MEC_fn_vSetTranslationWords(p_stPlatform, (MTH3D_tdstVector *)&MEC_M_Translation(p_stPrev));

    /* aucun obstacle de type 7 ou 8 : un obstacle (autre que l'eau) de normale différente sur le nouveau trajet
     * annule le déplacement
     * EN: no obstacle of type 7 or 8: an obstacle (other than water) with a different normal on the new path
     * cancels the movement */
    MEC_fn_vCopyWords(&stFirstNormal, &p_stFirst->m_stNorm);
    if (!bSomeType78 && MEC_fn_bCollision(&lNbObs, CAM_g_d_stCollisionObstacles, p_stDyn, hSO, p_stPrev, p_stCur, 0)) {
        for (i = 0; i < lNbObs; i++) {
            p_stObs = &CAM_g_d_stCollisionObstacles[i];
            if (p_stObs->m_xType == DNM_C_xObsDeleted || MEC_M_bWaterObstacle(p_stObs))
                continue;
            stV.xX = stFirstNormal.xX - p_stObs->m_stNorm.xX;
            stV.xY = stFirstNormal.xY - p_stObs->m_stNorm.xY;
            stV.xZ = stFirstNormal.xZ - p_stObs->m_stNorm.xZ;
            if (!MEC_fn_bNearlyNullVector(&stV)) {
                MEC_fn_vSetTranslationWords(p_stCur, &stPos);
                MEC_fn_vCopyWords((MTH3D_tdstVector *)&MEC_M_Translation(p_stPrev), &stPos);
            }
        }
    }
    MEC_fn_vComputeSpeed(p_stDyn, xDT);
}

/* Premier appel de la collision de base : si l'acteur est porté par un acteur (obstacle acteur dont le père
 * porte le bit 0x04000000) et touche un obstacle acteur sur place, il suit la translation de cet obstacle
 * (dégagé des obstacles) en gardant son déplacement, puis la gestion de base recommence. Rend vrai si c'est le
 * cas (*p_lNbObs est réécrit par la collision, même sans obstacle)
 * EN: First call of the basic collision: if the actor is carried by an actor (actor obstacle whose parent
 * carries bit 0x04000000) and touches an actor obstacle in place, it follows the translation of this
 * obstacle
 * (cleared of the obstacles) while keeping its movement, then the basic handling starts over. Returns true
 * if
 * this is the case (*p_lNbObs is rewritten by the collision, even without an obstacle) */
static ACP_tdxBool MEC_fn_bBaseFollowCarrier(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, ubiS32 *p_lNbObs,
                                             DNM_stMecObstacle *a_stObs, MTH_tdxReal xDT)
{
    MAT_tdstTransformation *p_stPrev = &p_stDyn->m_stPreviousMatrix, *p_stCur = &p_stDyn->m_stCurrentMatrix;
    DNM_stMecObstacle *p_stCarrier = NULL, *p_stActor = NULL, *p_stObs;
    MTH3D_tdstVector stMove, stAdjust, stT;
    ubiS32 lNbObs, i;

    for (i = 0, p_stObs = a_stObs; i < *p_lNbObs && p_stCarrier == NULL; i++, p_stObs++) {
        if (p_stObs->m_xType != DNM_C_xObsDeleted && MEC_fn_bCarriedActorObstacle(p_stObs, NULL))
            p_stCarrier = p_stObs;
    }
    if (p_stCarrier == NULL)
        return 0;
    if (!MEC_fn_bCollision(p_lNbObs, CAM_g_d_stCollisionObstacles, p_stDyn, hSO, p_stPrev, p_stPrev, 1))
        return 0;
    MEC_fn_vDeleteBaseBackFace(*p_lNbObs, CAM_g_d_stCollisionObstacles, p_stDyn);
    MEC_fn_vDeleteNullTranslationObstacle(*p_lNbObs, CAM_g_d_stCollisionObstacles);
    lNbObs = *p_lNbObs;
    for (i = 0, p_stObs = CAM_g_d_stCollisionObstacles; i < lNbObs && p_stActor == NULL; i++, p_stObs++) {
        if (p_stObs->m_xType != DNM_C_xObsDeleted && (p_stObs->m_ulFlags & MEC_C_ulObsFlagActor) == MEC_C_ulObsFlagActor)
            p_stActor = p_stObs;
    }
    if (p_stActor != NULL) {
        MEC_fn_vCopyWords(&stT, &p_stActor->m_stTranslation);
        stMove.xX = MEC_M_Translation(p_stCur).xX - MEC_M_Translation(p_stPrev).xX;
        stMove.xY = MEC_M_Translation(p_stCur).xY - MEC_M_Translation(p_stPrev).xY;
        stMove.xZ = MEC_M_Translation(p_stCur).xZ - MEC_M_Translation(p_stPrev).xZ;
        MEC_M_Translation(p_stCur).xX = MEC_M_Translation(p_stPrev).xX + stT.xX;
        MEC_M_Translation(p_stCur).xY = MEC_M_Translation(p_stPrev).xY + stT.xY;
        MEC_M_Translation(p_stCur).xZ = MEC_M_Translation(p_stPrev).xZ + stT.xZ;
        if (MEC_fn_bCollision(p_lNbObs, CAM_g_d_stCollisionObstacles, p_stDyn, hSO, p_stPrev, p_stCur, 1)) {
            MTH_tdxReal xX, xY, xZ;

            MEC_fn_vDeleteBaseBackFace(*p_lNbObs, CAM_g_d_stCollisionObstacles, p_stDyn);
            MEC_fn_vDeleteNullTranslationObstacle(*p_lNbObs, CAM_g_d_stCollisionObstacles);
            MEC_fn_vComputeAdjustVector(&stAdjust, p_stDyn, *p_lNbObs, CAM_g_d_stCollisionObstacles, *p_lNbObs);
            xX = MEC_M_Translation(p_stCur).xX + stAdjust.xX;
            xY = MEC_M_Translation(p_stCur).xY + stAdjust.xY;
            xZ = MEC_M_Translation(p_stCur).xZ + stAdjust.xZ;
            MEC_M_Translation(p_stPrev).xX = xX;
            MEC_M_Translation(p_stPrev).xY = xY;
            MEC_M_Translation(p_stPrev).xZ = xZ;
            MEC_M_Translation(p_stCur).xX = xX + stMove.xX;
            MEC_M_Translation(p_stCur).xY = xY + stMove.xY;
            MEC_M_Translation(p_stCur).xZ = xZ + stMove.xZ;
        } else {
            MEC_M_Translation(p_stPrev).xX = MEC_M_Translation(p_stCur).xX - stMove.xX;
            MEC_M_Translation(p_stPrev).xY = MEC_M_Translation(p_stCur).xY - stMove.xY;
            MEC_M_Translation(p_stPrev).xZ = MEC_M_Translation(p_stCur).xZ - stMove.xZ;
        }
    }
    MEC_fn_vBaseObstacleManagement(p_stDyn, hSO, xDT);      /* en ligne dans l'original | EN: inline in the original */
    return 1;
}

/* Contre une paroi (ni sol ni plafond), vitesse ajustée pour garder la chute de l'image : mise à l'échelle si
 * le rapport est au plus 1 ; sinon, dans le repère (normale A, horizontale B = Z × A, C = A × B), la composante
 * selon C est choisie pour que la vitesse ait la composante Z du déplacement
 * EN: Against a side (neither ground nor ceiling), speed adjusted to keep the fall of the frame: scaled if
 * the ratio is at most 1; otherwise, in the frame (normal A, horizontal B = Z × A, C = A × B), the
 * component
 * along C is chosen so that the speed has the Z component of the movement */
static void MEC_fn_vWallKeepFall(MTH3D_tdstVector *p_stSpeed, MTH3D_tdstVector *p_stNormal, MTH3D_tdstVector *p_stUp,
                                 MTH_tdxReal xMoveZ)
{
    MTH3D_tdstVector stA, stB, stC;
    MTH_tdxReal xRatio, xK, xDotA, xDotB;

    xRatio = xMoveZ / p_stSpeed->xZ;
    if (MEC_g_bWallSpeedAnyRatio == 0 && !(xRatio > MEC_C_xMinusOne))
        return;
    if (!(xRatio > MEC_C_xOne)) {
        p_stSpeed->xX = p_stSpeed->xX * xRatio;
        p_stSpeed->xY = p_stSpeed->xY * xRatio;
        p_stSpeed->xZ = p_stSpeed->xZ * xRatio;
        return;
    }
    MEC_fn_vCopyWords(&stA, p_stNormal);
    stB.xX = R3_FMS(p_stUp->xY, stA.xZ, p_stUp->xZ * stA.xY);
    stB.xY = R3_FMS(p_stUp->xZ, stA.xX, p_stUp->xX * stA.xZ);
    stB.xZ = R3_FMS(p_stUp->xX, stA.xY, p_stUp->xY * stA.xX);
    stC.xX = R3_FMS(stA.xY, stB.xZ, stA.xZ * stB.xY);
    stC.xY = R3_FMS(stA.xZ, stB.xX, stA.xX * stB.xZ);
    stC.xZ = R3_FMS(stA.xX, stB.xY, stA.xY * stB.xX);
    xK = xMoveZ / stC.xZ;
    xDotB = R3_FMA(p_stSpeed->xZ, stB.xZ, R3_FMA(p_stSpeed->xX, stB.xX, p_stSpeed->xY * stB.xY));
    xDotA = R3_FMA(p_stSpeed->xZ, stA.xZ, R3_FMA(p_stSpeed->xX, stA.xX, p_stSpeed->xY * stA.xY));
    p_stSpeed->xX = (xDotB * stB.xX + xK * stC.xX) + xDotA * stA.xX;
    p_stSpeed->xY = (xDotB * stB.xY + xK * stC.xY) + xDotA * stA.xY;
    p_stSpeed->xZ = (xDotB * stB.xZ + xK * stC.xZ) + xDotA * stA.xZ;
}

/* 0x152bb0 — réponse de la mécanique de base aux lNbObs obstacles a_stObs (appel récursif par
 * MEC_fn_vBaseObstacleManagement ; profondeur comptée par MEC_g_lWallSlideMode). Au premier appel, un acteur
 * porté suit son porteur. Au bord d'une chute, les sols sont écartés ; un sol (pas de l'eau) touché pendant la
 * nage hors de l'état « eau » passe la main à la gestion au sol. Sinon : normale de réponse (premier obstacle ;
 * si tous sont de type 7 ou 8, moyenne des normales, et sur un sol l'obstacle le plus en face de son contact),
 * vitesse glissement/rebond, position dégagée (gardée pendant la nage contre un obstacle de type 7 ou 8 opposé
 * au déplacement), au plus le rayon de la zone par image, maintenue sous la surface de l'eau pendant la nage ;
 * la matrice précédente est la courante moins la vitesse.
 *
 * EN: response of the basic mechanics to the lNbObs obstacles a_stObs (recursive call by
 * MEC_fn_vBaseObstacleManagement; depth counted by MEC_g_lWallSlideMode). On the first call, a carried
 * actor follows its carrier. At the edge of a fall, the grounds are discarded; a ground (not water) touched
 * while swimming outside the "water" state hands over to the ground handling. Otherwise: response normal
 * (first obstacle; if all are of type 7 or 8, average of the normals, and on a ground the obstacle most
 * facing
 * its contact), slide/rebound speed, cleared position (kept while swimming against an obstacle of type 7 or
 * 8
 * opposed to the movement), at most the zone radius per frame, held below the water surface while swimming;
 * the previous matrix is the current one minus the speed. */
void MEC_fn_vCollideBaseMechanic(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO, ubiS32 lNbObs,
                                 DNM_stMecObstacle *a_stObs, MTH_tdxReal xDT)
{
    MAT_tdstTransformation *p_stPrev = &p_stDyn->m_stPreviousMatrix, *p_stCur = &p_stDyn->m_stCurrentMatrix;
    MAT_tdstTransformation *p_stPlatform = NULL;
    MTH3D_tdstVector stAverage = { MEC_C_xZero, MEC_C_xZero, MEC_C_xZero };
    MTH3D_tdstVector stDir = { MEC_C_xZero, MEC_C_xZero, MEC_C_xZero };
    MTH3D_tdstVector stAdjust = { MEC_C_xZero, MEC_C_xZero, MEC_C_xZero };
    MTH3D_tdstVector stUp = { MEC_C_xZero, MEC_C_xZero, MEC_C_xOne };
    MTH3D_tdstVector stMove, stSpeed, stPos, stNewPos, stV;
    MTH3D_tdstVector *p_stNormal;
    MTH_tdxReal xSlide, xRebound, xLen, xRate, xDotUp, xFactor, xBestDot = MEC_C_xMinusOne;
    DNM_stMecObstacle *p_stFirst = NULL, *p_stGround = NULL, *p_stObs;
    ubiS32 lFirstIndex = 0, lGroundIndex = 0, lWaterIndex = 0, i;
    ubiU8 bAllType78, bWallLike = 0, bGround, bAboveSurface = 0;

    if (p_stDyn->ulEndFlags & MEC_C_ulEndFlagPlatform)
        p_stPlatform = &p_stDyn->m_stComplexMatrix1;
    if (++MEC_g_lWallSlideMode == 1 && MEC_fn_bBaseFollowCarrier(p_stDyn, hSO, &lNbObs, a_stObs, xDT))
        return;

    /* au bord d'une chute, les sols sont écartés ; sinon premier sol qui n'est pas de l'eau
     * EN: at the edge of a fall, the grounds are discarded; otherwise first ground that is not water */
    if (p_stDyn->ulEndFlags & MEC_C_ulEndFlagFallOnEdge) {
        for (i = 0, p_stObs = a_stObs; i < lNbObs; i++, p_stObs++) {
            if (p_stObs->m_xType != DNM_C_xObsDeleted && MEC_fn_bGroundNormal(p_stDyn, &p_stObs->m_stNorm))
                p_stObs->m_xType = DNM_C_xObsDeleted;
        }
    } else {
        for (i = 0, p_stObs = a_stObs; i < lNbObs && p_stGround == NULL; i++, p_stObs++) {
            if (p_stObs->m_xType != DNM_C_xObsDeleted && !MEC_M_bWaterObstacle(p_stObs)
                && MEC_fn_bGroundNormal(p_stDyn, &p_stObs->m_stNorm)) {
                p_stGround = p_stObs;
                lGroundIndex = i;
            }
        }
    }
    if (p_stGround != NULL && (p_stDyn->ulEndFlags & MEC_C_ulEndFlagSwim)
        && (MEC_g_stCollideState.ulFlags & MEC_C_ulCollideStateWater) != MEC_C_ulCollideStateWater) {
        MEC_fn_vGroundObstacleManagement(p_stDyn, hSO, xDT);
        MEC_g_stCollideState.ulFlags &= ~MEC_C_ulCollideStateWater;
        return;
    }

    /* premier obstacle gardé, première eau, types 7 et 8 | EN: first kept obstacle, first water, types 7 and 8 */
    for (i = 0; i < lNbObs && p_stFirst == NULL; i++) {
        if (a_stObs[i].m_xType != DNM_C_xObsDeleted) {
            p_stFirst = &a_stObs[i];
            lFirstIndex = i;
        }
    }
    bAllType78 = 1;
    for (i = 0, p_stObs = a_stObs; i < lNbObs; i++, p_stObs++) {
        if (p_stObs->m_xType == DNM_C_xObsDeleted)
            continue;
        if (MEC_M_bWaterObstacle(p_stObs) && lWaterIndex == 0)
            lWaterIndex = i;
        if (!MEC_M_bIsType7Or8(p_stObs->m_xType))
            bAllType78 = 0;
    }
    if (p_stFirst == NULL)
        return;
    lFirstIndex = MEC_fn_lReportIndex(lFirstIndex, p_stGround, lGroundIndex, lWaterIndex);
    MEC_fn_vReportCollision(p_stDyn, hSO, lNbObs, a_stObs, lFirstIndex);

    /* normale de réponse ; moyenne de sol (et sol touché de type 7 ou 8, s'il y en a un) : l'obstacle le plus en
     * face de son contact (centre de la zone de collision au départ → contact, plus le déplacement de la zone)
     * EN: response normal; ground average (and touched ground of type 7 or 8, if there is one): the obstacle most
     * facing its contact (collision zone center at start → contact, plus the zone's movement) */
    p_stNormal = &p_stFirst->m_stNorm;
    if (bAllType78 && !(p_stDyn->ulEndFlags & MEC_C_ulEndFlagFallOnEdge)) {
        if (MEC_fn_pAverageNormal(&stAverage, &lNbObs, a_stObs) != NULL)
            p_stNormal = &stAverage;
        if (MEC_fn_bGroundNormal(p_stDyn, p_stNormal)
            && (p_stGround == NULL || MEC_M_bIsType7Or8(p_stGround->m_xType))) {
            for (i = 0, p_stObs = a_stObs; i < lNbObs; i++, p_stObs++) {
                MTH_tdxReal xDot;

                if (p_stObs->m_xType == DNM_C_xObsDeleted)
                    continue;
                stV.xX = (p_stObs->m_stContact.xX - p_stObs->m_stZoneCenter.xX) + p_stObs->m_stZoneMove.xX;
                stV.xY = (p_stObs->m_stContact.xY - p_stObs->m_stZoneCenter.xY) + p_stObs->m_stZoneMove.xY;
                stV.xZ = (p_stObs->m_stContact.xZ - p_stObs->m_stZoneCenter.xZ) + p_stObs->m_stZoneMove.xZ;
                if (!MEC_fn_bNearlyNullVector(&stV)) {
                    MTH_tdxReal xInv = MEC_C_xOne / (MTH_tdxReal)sqrt(stV.xZ * stV.xZ
                                                                      + (stV.xX * stV.xX + stV.xY * stV.xY));

                    stV.xX = stV.xX * xInv;
                    stV.xY = xInv * stV.xY;
                    stV.xZ = xInv * stV.xZ;
                }
                xDot = R3_FMA(stV.xZ, p_stObs->m_stNorm.xZ,
                              R3_FMA(stV.xX, p_stObs->m_stNorm.xX, stV.xY * p_stObs->m_stNorm.xY));
                if (xDot > xBestDot) {
                    xBestDot = xDot;
                    p_stNormal = &p_stObs->m_stNorm;
                }
            }
        }
    }

    /* vitesse glissement/rebond ; contre une paroi, garde la chute de l'image
     * EN: slide/rebound speed; against a side, keeps the fall of the frame */
    xSlide = MEC_fn_xGetSlide(p_stDyn, p_stFirst);
    xRebound = MEC_fn_xGetRebound(p_stDyn, p_stFirst);
    xDotUp = R3_FMA(p_stNormal->xZ, stUp.xZ, R3_FMA(p_stNormal->xX, stUp.xX, p_stNormal->xY * stUp.xY));
    if (!(xDotUp < -p_stDyn->m_xCosSlope) && !(xDotUp > p_stDyn->m_xCosSlope))
        bWallLike = 1;
    bGround = !(xDotUp < p_stDyn->m_xCosSlope);
    MEC_fn_vBounceSpeed(p_stDyn, p_stNormal, xSlide, xRebound, &stMove, &xLen, &stDir, &stSpeed);
    if ((p_stDyn->ulFlags & MEC_C_ulFlagWallKeepFall) && !bGround && bWallLike && stSpeed.xZ != MEC_C_xZero)
        MEC_fn_vWallKeepFall(&stSpeed, p_stNormal, &stUp, stMove.xZ);

    /* position dégagée des obstacles (sans relèvement si demandé) ; pendant la nage, gardée contre un obstacle
     * de type 7 ou 8 opposé au déplacement, et maintenue sous la surface de l'eau
     * EN: position cleared of the obstacles (without raising if asked); while swimming, kept against an obstacle
     * of type 7 or 8 opposed to the movement, and held below the water surface */
    xRate = p_stFirst->m_xRate;
    MEC_fn_vComputeAdjustVector(&stAdjust, p_stDyn, lNbObs, a_stObs, lFirstIndex);
    if (p_stDyn->ulEndFlags & MEC_C_ulEndFlagKeepEdges)
        stAdjust.xZ = MEC_C_xZero;
    if ((p_stDyn->ulEndFlags & MEC_C_ulEndFlagSwim) && MEC_M_bIsType7Or8(p_stFirst->m_xType)
        && p_stFirst->m_xRate < MEC_C_xZero
        && R3_FMA(p_stNormal->xZ, stDir.xZ, R3_FMA(p_stNormal->xX, stDir.xX, p_stNormal->xY * stDir.xY))
               < MEC_C_xSwimBackCos) {
        MEC_fn_vCopyWords(&stPos, (MTH3D_tdstVector *)&MEC_M_Translation(p_stPrev));
    } else {
        stPos.xY = MEC_M_Translation(p_stCur).xY + stAdjust.xY;
        stPos.xZ = MEC_M_Translation(p_stCur).xZ + stAdjust.xZ;
        stPos.xX = MEC_M_Translation(p_stCur).xX + stAdjust.xX;
    }
    if ((p_stDyn->ulEndFlags & MEC_C_ulEndFlagSwim) && stPos.xZ > MEC_g_xBackFaceHeight - MEC_C_xSwimDepth) {
        bAboveSurface = 1;
        stPos.xZ = MEC_M_Translation(p_stPrev).xZ;
    }

    /* vitesse de la fin de l'image, au plus le rayon de la zone de collision ; horizontale sous la surface
     * EN: speed of the end of the frame, at most the collision zone radius; horizontal below the surface */
    xFactor = (xRate < MEC_C_xZero) ? MEC_C_xZero : MEC_C_xOne - xRate;
    stV.xX = xFactor * stSpeed.xX;
    stV.xY = xFactor * stSpeed.xY;
    stV.xZ = xFactor * stSpeed.xZ;
    if ((MTH_tdxReal)sqrt(stV.xZ * stV.xZ + (stV.xX * stV.xX + stV.xY * stV.xY)) > p_stFirst->m_xZoneRadius) {
        MTH_tdxReal xInv = MEC_C_xOne / (MTH_tdxReal)sqrt(stV.xZ * stV.xZ + (stV.xX * stV.xX + stV.xY * stV.xY));
        MTH_tdxReal xRadius = p_stFirst->m_xZoneRadius;

        stV.xX = (stV.xX * xInv) * xRadius;
        stV.xY = xRadius * (xInv * stV.xY);
        stV.xZ = xRadius * (xInv * stV.xZ);
    }
    if (bAboveSurface)
        MEC_fn_vHorizontalSpeed(&stV);
    stNewPos.xX = stPos.xX + stV.xX;
    stNewPos.xY = stPos.xY + stV.xY;
    stNewPos.xZ = stPos.xZ + stV.xZ;

    /* rebond sur un sol en s'en éloignant, ou un sol touché alors que le premier obstacle n'en est pas un :
     * position dégagée sans la vitesse (sauf au bord d'une chute) ; sinon position dégagée plus la vitesse
     * EN: rebound on a ground while moving away from it, or a ground touched when the first obstacle is not one:
     * position cleared without the speed (except at the edge of a fall); otherwise cleared position plus the
     * speed */
    if (((R3_FMA(p_stNormal->xZ, stNewPos.xZ - MEC_M_Translation(p_stPrev).xZ,
                 R3_FMA(p_stNormal->xX, stNewPos.xX - MEC_M_Translation(p_stPrev).xX,
                        p_stNormal->xY * (stNewPos.xY - MEC_M_Translation(p_stPrev).xY)))
              > MEC_C_xGroundEpsilon
          && bGround && xRebound > MEC_C_xZero)
         || (p_stGround != NULL && !MEC_fn_bGroundNormal(p_stDyn, &p_stFirst->m_stNorm)))
        && !(p_stDyn->ulEndFlags & MEC_C_ulEndFlagFallOnEdge))
        MEC_fn_vSetTranslationWords(p_stCur, &stPos);
    else
        MEC_fn_vSetTranslationWords(p_stCur, &stNewPos);

    /* la matrice précédente est la courante moins la vitesse
     * EN: the previous matrix is the current one minus the speed */
    stV.xY = MEC_M_Translation(p_stCur).xY - stSpeed.xY;
    stV.xZ = MEC_M_Translation(p_stCur).xZ - stSpeed.xZ;
    stV.xX = MEC_M_Translation(p_stCur).xX - stSpeed.xX;
    MEC_fn_vSetTranslationWords(p_stPrev, &stV);
    if (p_stDyn->ulEndFlags & MEC_C_ulEndFlagPlatform)
        MEC_fn_vSetTranslationWords(p_stPlatform, (MTH3D_tdstVector *)&MEC_M_Translation(p_stPrev));
    MEC_fn_vComputeSpeed(p_stDyn, xDT);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiS32 MEC_g_bGravityAfterSpeeds;   /* données+0x1ef18c */
ubiS32 MEC_g_bWallSpeedAnyRatio = 1;   /* données+0x10e94 */
ubiU8 MEC_g_ucUnknown1ef1b8;   /* données+0x1ef1b8 */
MTH_tdxReal MEC_g_xClimbSpeedLimit = 0x1.6666660000000p-1f;   /* données+0x10e88 */
#endif /* R3_NATIVE */
