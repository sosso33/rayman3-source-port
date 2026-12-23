/*
 * dnm.c — module DNM : cartes d'identité et petites fonctions de la dynamique.
 * EN: dnm.c — DNM module: identity cards and small functions of the dynamics.
 */
#include "dnm.h"
#include "../platform/r3_port.h"

/* 0x14b6f0 : type d'une carte d'identité (premier mot) | EN: type of an identity card (first word) */
ubiS32 DNM_fn_eIdentityCardGetType(void *p_stIdCard)
{
    return *(ubiS32 *)p_stIdCard;
}

/* 0x14a730 : change la carte d'identité de l'acteur (une carte de base réinitialise d'abord la dynamique)
 * EN: changes the actor's identity card (a base card first reinitializes the dynamics) */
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

/* 0x14b960 : limite de suspension ; relative à la hauteur de la plate-forme s'il y en a une
 * EN: suspension limit; relative to the height of the platform if there is one */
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

/* ---- vague 4 ---- | EN: ---- wave 4 ---- */

#define DNM_C_xAngleEpsilon 0.0010000000474974513f /* écart minimal de l'angle (supposé)
                                                    * EN: minimum difference of the angle (assumed) */

/* 0x14b5f0 : compte rendu remis à zéro ; le renvoie | EN: report reset to zero; returns it */
DNM_tdstReport *DNM_p_stReportDefaultInit(DNM_tdstReport *p_stReport)
{
    memset(p_stReport, 0, sizeof(DNM_tdstReport));
    return p_stReport;
}

/* 0x1497f0 : nouvel angle de la caméra, limité (rôles des paramètres supposés). Sans limite (bNoParsing) ou
 * angle visé quasi nul : xAngle tel quel. Sinon le plus petit de xAngle et xSpeed (fsel), puis, sauf
 * bNoInertia, borné par xAngle / xInertia (si xAngle < xSpeed × xInertia) et par xLast + xSpeed / xRate.
 * EN: new angle of the camera, limited (parameter roles assumed). Without limit (bNoParsing) or nearly zero
 * aimed angle: xAngle as is. Otherwise the smaller of xAngle and xSpeed (fsel), then, unless bNoInertia,
 * bounded by xAngle / xInertia (if xAngle < xSpeed × xInertia) and by xLast + xSpeed / xRate. */
MTH_tdxReal DNM_fn_xDynamicsCameraAngleParsing(MTH_tdxReal xSpeed, MTH_tdxReal xRate, MTH_tdxReal xInertia,
                                              MTH_tdxReal xAngle, MTH_tdxReal xLast, char bNoParsing,
                                              char bNoInertia)
{
    MTH_tdxReal xResult, xBound;

    if (bNoParsing != 0 || xAngle < DNM_C_xAngleEpsilon)
        return xAngle;
    xResult = (xSpeed - xAngle >= 0.0f) ? xAngle : xSpeed;
    if (bNoInertia != 0)
        return xResult;
    if (xAngle < xSpeed * xInertia) {
        xBound = xAngle / xInertia;
        if (xResult > xBound)
            xResult = xBound;
    }
    xBound = xLast + xSpeed / xRate;
    if (xResult > xBound)
        xResult = xBound;
    return xResult;
}

/* ulEndFlags : blocs présents dans la structure de dynamique et compte rendu alloué (noms supposés ; mêmes
 * bits que DNM_C_ulEndFlagOnGround, DNM_C_ulEndFlagTilted et DNM_C_ulEndFlagReportCharacter de mec.h)
 * EN: ulEndFlags: blocks present in the dynamics structure and report allocated (assumed names; same bits as
 * DNM_C_ulEndFlagOnGround, DNM_C_ulEndFlagTilted and DNM_C_ulEndFlagReportCharacter in mec.h) */
#define DNM_C_ulEndFlagAdvancedBlock 0x00000002u
#define DNM_C_ulEndFlagComplexBlock 0x00000004u
#define DNM_C_ulEndFlagHasReport 0x00004000u
#define DNM_C_ulEndFlagsKeptOnInit 0x0004400Fu /* bits gardés par DNM_fn_vDynamicsInitDefault
                                                * EN: bits kept by DNM_fn_vDynamicsInitDefault */
#define DNM_C_ulEndFlagDefault 0x00000080u
/* tailles de la structure selon les blocs présents | EN: structure sizes according to the blocks present */
#ifndef R3_NATIVE
#define DNM_C_ulSizeBase 332        /* 0x14c */
#define DNM_C_ulSizeAdvanced 468    /* 0x1d4 */
#define DNM_C_ulSizeComplex 808     /* 0x328 */
#else
/* natif : bornes des blocs dans la disposition native (pointeurs de 8 octets)
 * EN: native: block bounds in the native layout (8-byte pointers) */
#define DNM_C_ulSizeBase __builtin_offsetof(DNM_stDynamics, m_xInertiaX)
#define DNM_C_ulSizeAdvanced __builtin_offsetof(DNM_stDynamics, m_xTiltIntensity)
#define DNM_C_ulSizeComplex sizeof(DNM_stDynamics)
#endif

/* Taille de la structure de dynamique d'après ses blocs | EN: Size of the dynamics structure from its blocks */
static ubiU32 DNM_fn_ulDynamicsSize(ubiU32 ulEndFlags)
{
    if (ulEndFlags & DNM_C_ulEndFlagComplexBlock)
        return DNM_C_ulSizeComplex;
    if (ulEndFlags & DNM_C_ulEndFlagAdvancedBlock)
        return DNM_C_ulSizeAdvanced;
    return DNM_C_ulSizeBase;
}

/* 0x14a600 : copie la dynamique p_stSrc dans p_stDst (blocs présents dans la source), en gardant le compte
 * rendu de la destination, dans lequel est recopié celui de la source si elle en a un
 * EN: copies dynamics p_stSrc into p_stDst (blocks present in the source), keeping the destination's report,
 * into which the source's one is copied if it has one */
void DNM_fn_vDynamicsCopyClone(DNM_stDynamics *p_stDst, DNM_stDynamics *p_stSrc)
{
    struct DNM_tdstReport *p_stReport = NULL;

    if (p_stDst->ulEndFlags & DNM_C_ulEndFlagHasReport)
        p_stReport = p_stDst->m_pstReport;
    R3_MemMove(p_stDst, p_stSrc, DNM_fn_ulDynamicsSize(p_stSrc->ulEndFlags));
    if (p_stReport != NULL) {
        p_stDst->m_pstReport = p_stReport;
        if (p_stSrc->ulEndFlags & DNM_C_ulEndFlagHasReport)
            R3_MemMove(p_stReport, p_stSrc->m_pstReport, sizeof(DNM_tdstReport));
    }
}

/* 0x14ac50 : dynamique remise à zéro (blocs présents et compte rendu gardés), une trame, facteur de courant 1,
 * pas de plate-forme ; l'état de collision global est vidé avant et après
 * EN: dynamics reset to zero (blocks present and report kept), one frame, current factor 1, no platform; the
 * global collision state is cleared before and after */
void DNM_fn_vDynamicsInitDefault(DNM_stDynamics *p_stDyn)
{
    struct DNM_tdstReport *p_stReport = NULL;
    ubiU32 ulKept;

    memset(&MEC_g_stCollideState, 0, sizeof(MEC_g_stCollideState));
    p_stDyn->ulFlags = 0;
    ulKept = p_stDyn->ulEndFlags & DNM_C_ulEndFlagsKeptOnInit;
    p_stDyn->ulEndFlags = ulKept;
    if (ulKept & DNM_C_ulEndFlagHasReport) {
        p_stReport = p_stDyn->m_pstReport;
        DNM_p_stReportDefaultInit(p_stReport);
    }
    memset(p_stDyn, 0, DNM_fn_ulDynamicsSize(p_stDyn->ulEndFlags));
    p_stDyn->ulEndFlags = ulKept;
    if (p_stReport != NULL)
        p_stDyn->m_pstReport = p_stReport;
    p_stDyn->ulEndFlags |= DNM_C_ulEndFlagDefault;
    p_stDyn->m_ucNbFrame = 1;
    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagAdvancedBlock)
        p_stDyn->m_xStreamFactor = 1.0f;
    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagComplexBlock)
        p_stDyn->m_hPlatform = NULL;
    memset(&MEC_g_stCollideState, 0, sizeof(MEC_g_stCollideState));
}

/* Carte d'identité de la mécanique de base (premier mot : type ; noms d'après la dynamique, supposés)
 * EN: Identity card of the base mechanics (first word: type; names after the dynamics, assumed) */
typedef struct DNM_tdstMecBaseIdCard {
    ubiS32 eType;                    /* +0x00 DNM_C_lIdCardBase */
    ubiU32 ulFlags;                  /* +0x04 */
    MTH_tdxReal xGravity;            /* +0x08 */
    MTH_tdxReal xSlide;              /* +0x0c */
    MTH_tdxReal xRebound;            /* +0x10 */
    MTH_tdxReal xSlopeLimit;         /* +0x14 */
    MTH_tdxReal xInertiaX;           /* +0x18 */
    MTH_tdxReal xInertiaY;           /* +0x1c */
    MTH_tdxReal xInertiaZ;           /* +0x20 */
    MTH_tdxReal xTiltIntensity;      /* +0x24 */
    MTH_tdxReal xTiltInertia;        /* +0x28 */
    MTH_tdxReal xTiltOrigin;         /* +0x2c */
    MTH3D_tdstVector stMaxSpeed;     /* +0x30 */
} DNM_tdstMecBaseIdCard;
R3_CHECK_OFFSET(DNM_tdstMecBaseIdCard, stMaxSpeed, 0x30);

/* Bits de la carte d'identité et bits correspondants de la dynamique (dans l'ordre de l'original)
 * EN: Identity card bits and corresponding dynamics bits (in the original's order) */
typedef struct DNM_tdstIdCardBit {
    ubiU32 ulCardBit;
    ACP_tdxBool bEndFlags;           /* bit de ulEndFlags (sinon de ulFlags)
                                      * EN: bit of ulEndFlags (otherwise of ulFlags) */
    ubiU32 ulDynBit;
} DNM_tdstIdCardBit;

static const DNM_tdstIdCardBit DNM_a_stIdCardBits[] = {
    { 0x00000001u, 0, 0x00000001u }, { 0x00000002u, 0, 0x00000002u }, { 0x00000004u, 0, 0x00000004u },
    { 0x00000008u, 0, 0x00000008u }, { 0x00000010u, 0, 0x00000010u }, { 0x00000020u, 0, 0x00000020u },
    { 0x00000040u, 0, 0x00000040u }, { 0x00000080u, 1, 0x00000100u }, { 0x00000100u, 1, 0x00000200u },
    { 0x00020000u, 1, 0x00100000u }, { 0x00000200u, 0, 0x00000080u }, { 0x00000400u, 0, 0x00000100u },
    { 0x00000800u, 0, 0x00000200u }, { 0x00001000u, 0, 0x00000400u }, { 0x00002000u, 0, 0x00000800u },
    { 0x00004000u, 0, 0x00001000u }, { 0x00008000u, 0, 0x00002000u },
};

#define DNM_C_ulEndFlagInitSet 0x00000010u     /* posé par DNM_fn_vInitDynamic (supposé)
                                                * EN: set by DNM_fn_vInitDynamic (assumed) */
#define DNM_C_ulEndFlagsInitCleared 0x02200000u /* effacés par DNM_fn_vInitDynamic (supposé)
                                                 * EN: cleared by DNM_fn_vInitDynamic (assumed) */

/* 0x14a7c0 : initialise la dynamique d'après une carte d'identité de base : drapeaux recopiés bit à bit,
 * gravité, pente limite (et son cosinus 1 / √(1 + pente²)), puis bloc avancé (glissement, rebond, inerties,
 * vitesse maximale, translation de collision := translation courante) ou bloc complexe (inclinaison)
 * EN: initializes the dynamics from a base identity card: flags copied bit by bit, gravity, slope limit (and its
 * cosine 1 / √(1 + slope²)), then advanced block (sliding, bounce, inertias, maximum speed, collision
 * translation := current translation) or complex block (tilt) */
void DNM_fn_vInitDynamic(DNM_stDynamics *p_stDyn, void *p_vIdCard)
{
    DNM_tdstMecBaseIdCard *p_stCard = (DNM_tdstMecBaseIdCard *)p_vIdCard;
    MTH4D_tdstVector *p_stCurrentTranslation = &p_stDyn->m_stCurrentMatrix.stTransformMatrix.stCol_3;
    MTH_tdxReal xSlope;
    ubiU32 i;

    for (i = 0; i < sizeof(DNM_a_stIdCardBits) / sizeof(DNM_a_stIdCardBits[0]); i++) {
        ubiU32 *p_ulDest = DNM_a_stIdCardBits[i].bEndFlags ? &p_stDyn->ulEndFlags : &p_stDyn->ulFlags;

        if (p_stCard->ulFlags & DNM_a_stIdCardBits[i].ulCardBit)
            *p_ulDest |= DNM_a_stIdCardBits[i].ulDynBit;
        else
            *p_ulDest &= ~DNM_a_stIdCardBits[i].ulDynBit;
    }
    p_stDyn->m_xGravity = p_stCard->xGravity;
    xSlope = p_stCard->xSlopeLimit;
    p_stDyn->m_xSlopeLimit = xSlope;
    p_stDyn->ulEndFlags = (p_stDyn->ulEndFlags | DNM_C_ulEndFlagInitSet) & ~DNM_C_ulEndFlagsInitCleared;
    p_stDyn->m_xCosSlope = (MTH_tdxReal)sqrt((double)(1.0f / (1.0f + xSlope * xSlope)));
    if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagAdvancedBlock) {
        p_stDyn->m_xSlide = p_stCard->xSlide;
        p_stDyn->m_xRebound = p_stCard->xRebound;
        p_stDyn->m_xInertiaX = p_stCard->xInertiaX;
        p_stDyn->m_xInertiaY = p_stCard->xInertiaY;
        p_stDyn->m_xInertiaZ = p_stCard->xInertiaZ;
        R3_CopyWord(&p_stDyn->m_stMaxSpeed.xX, &p_stCard->stMaxSpeed.xX);
        R3_CopyWord(&p_stDyn->m_stMaxSpeed.xY, &p_stCard->stMaxSpeed.xY);
        R3_CopyWord(&p_stDyn->m_stMaxSpeed.xZ, &p_stCard->stMaxSpeed.xZ);
        R3_CopyWord(&p_stDyn->m_stCollisionTranslation.xX, &p_stCurrentTranslation->xX);
        R3_CopyWord(&p_stDyn->m_stCollisionTranslation.xY, &p_stCurrentTranslation->xY);
        R3_CopyWord(&p_stDyn->m_stCollisionTranslation.xZ, &p_stCurrentTranslation->xZ);
    } else if (p_stDyn->ulEndFlags & DNM_C_ulEndFlagComplexBlock) {
        p_stDyn->m_xTiltIntensity = p_stCard->xTiltIntensity;
        p_stDyn->m_xTiltInertia = p_stCard->xTiltInertia;
        p_stDyn->m_xTiltOrigin = p_stCard->xTiltOrigin;
    }
}

#define DNM_C_xMinLastMove 0.10000000149011612f /* longueur minimale des deux déplacements (supposé)
                                                 * EN: minimum length of the two displacements (assumed) */

/* Longueur d'un vecteur (z² + (x² + y²)) | EN: Length of a vector (z² + (x² + y²)) */
static MTH_tdxReal DNM_fn_xNorm(MTH3D_tdstVector *p_stV)
{
    return (MTH_tdxReal)sqrt((double)(p_stV->xZ * p_stV->xZ + (p_stV->xX * p_stV->xX + p_stV->xY * p_stV->xY)));
}

/* 0x149b50 : le déplacement *p_stMove est tourné de la fraction 1 / xRatio de la rotation qui amène la
 * direction de *p_stLastMove sur la sienne (longueur gardée). Rien si xRatio vaut 1, n'est pas positif, ou
 * si l'un des déplacements est trop court.
 * EN: displacement *p_stMove is rotated by fraction 1 / xRatio of the rotation that brings the direction of
 * *p_stLastMove onto its own (length kept). Nothing if xRatio is 1, is not positive, or if one of the
 * displacements is too short. */
void DNM_fn_vDynamicsTakeCareOfLastMove(MTH3D_tdstVector *p_stMove, MTH3D_tdstVector *p_stLastMove,
                                        MTH_tdxReal xRatio)
{
    MTH_stRotation stRotation;
    MTH3D_tdstVector stDir, stLastDir;
    MTH_tdxReal xNorm, xLastNorm, xInv;

    if (1.0f == xRatio)
        return;
    xNorm = DNM_fn_xNorm(p_stMove);
    xLastNorm = DNM_fn_xNorm(p_stLastMove);
    if (!(xNorm > DNM_C_xMinLastMove) || !(xLastNorm > DNM_C_xMinLastMove) || !(xRatio > 0.0f))
        return;
    xInv = 1.0f / xNorm;
    stDir.xX = xInv * p_stMove->xX;
    stDir.xY = xInv * p_stMove->xY;
    stDir.xZ = xInv * p_stMove->xZ;
    xInv = 1.0f / xLastNorm;
    stLastDir.xX = xInv * p_stLastMove->xX;
    stLastDir.xY = xInv * p_stLastMove->xY;
    stLastDir.xZ = xInv * p_stLastMove->xZ;
    MTH_p_stRotationComputeRotationWith2Vectors(&stRotation, &stLastDir, &stDir);
    stRotation.xAngle = stRotation.xAngle / xRatio;
    MTH_p_stRotationMulVector(&stRotation, &stLastDir, &stDir);
    xInv = 1.0f / DNM_fn_xNorm(&stDir);
    stDir.xX = stDir.xX * xInv;
    stDir.xY = xInv * stDir.xY;
    stDir.xZ = xInv * stDir.xZ;
    p_stMove->xX = xNorm * stDir.xX;
    p_stMove->xY = xNorm * stDir.xY;
    p_stMove->xZ = xNorm * stDir.xZ;
}

/* ======== Vague 5 : mécanique des caméras ======== | EN: ======== Wave 5: camera mechanics ======== */
#include "../cam/cam.h"

#define DNM_C_xZero 0.0f
#define DNM_C_xOne 1.0f
#define DNM_C_xCamEpsilon 0.0010000000474974513f

/* Paramètres de la mécanique de caméra rangés dans le bloc externe de la dynamique
 * EN: Camera mechanics parameters stored in the external block of the dynamics */
#define DNM_M_p_stCameraMechanics(p_stDyn) ((CAM_tdstCameraMechanics_ *)(p_stDyn)->m_stExternalDatas)

/* x vaut-il ±0 ? (test sur les bits) | EN: is x ±0? (test on the bits) */
static inline ACP_tdxBool DNM_M_bIsZero(MTH_tdxReal x)
{
    return (R3_FloatBits(x) & 0x7FFFFFFFu) == 0;
}

/* |x| par le bit de signe | EN: |x| via the sign bit */
static inline MTH_tdxReal DNM_M_xAbs(MTH_tdxReal x)
{
    return R3_BitsFloat(R3_FloatBits(x) & 0x7FFFFFFFu);
}

static inline MTH_tdxReal DNM_M_xNorm(MTH3D_tdstVector *p_stV)
{
    return (MTH_tdxReal)sqrt((double)(p_stV->xZ * p_stV->xZ + (p_stV->xX * p_stV->xX + p_stV->xY * p_stV->xY)));
}

/* Copie mot à mot d'un vecteur (l'original ne passe pas par les registres flottants)
 * EN: Word-for-word copy of a vector (the original does not go through the float registers) */
static inline void DNM_M_CopyVector(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc)
{
    R3_CopyWord(&p_stDst->xX, &p_stSrc->xX);
    R3_CopyWord(&p_stDst->xY, &p_stSrc->xY);
    R3_CopyWord(&p_stDst->xZ, &p_stSrc->xZ);
}

/* *p_stDst = *p_stA + *p_stB, les six composantes lues avant d'écrire (les vecteurs peuvent se recouvrir)
 * EN: *p_stDst = *p_stA + *p_stB, all six components read before writing (the vectors may overlap) */
static inline void DNM_M_AddVectors(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB)
{
    MTH3D_tdstVector stSum;

    stSum.xX = p_stA->xX + p_stB->xX;
    stSum.xY = p_stA->xY + p_stB->xY;
    stSum.xZ = p_stA->xZ + p_stB->xZ;
    *p_stDst = stSum;
}

/* 0x1498a0 : déplacement linéaire d'une caméra pour une trame. Sans pilotage (cNoParsing) ou pour un
 * déplacement quasi nul : *p_stOut = *p_stCurrent + *p_stMove. Vitesse nulle : la caméra reste sur place et
 * *p_stMove est annulé. Sinon le déplacement est ramené à la plus petite des longueurs : xSpeed ; sans
 * cNoInertia, longueur / xDecreaseSpeed (freinage à l'approche, si le déplacement est court) et
 * xLastSpeed + xSpeed / xIncreaseSpeed (accélération) ; *p_stMoveOut reçoit le déplacement retenu.
 *
 * EN: linear displacement of a camera for one frame. Without control (cNoParsing) or for a nearly zero
 * displacement: *p_stOut = *p_stCurrent + *p_stMove. Zero speed: the camera stays in place and *p_stMove is
 * cancelled. Otherwise the displacement is reduced to the smallest of the lengths: xSpeed; without
 * cNoInertia, length / xDecreaseSpeed (braking on approach, if the displacement is short) and
 * xLastSpeed + xSpeed / xIncreaseSpeed (acceleration); *p_stMoveOut receives the chosen displacement. */
void DNM_fn_vDynamicsCameraPositionParsing(MTH_tdxReal xSpeed, MTH_tdxReal xIncreaseSpeed, MTH_tdxReal xDecreaseSpeed,
                                           MTH_tdxReal xLastSpeed, ubiS8 cNoParsing, ubiS8 cNoInertia,
                                           MTH3D_tdstVector *p_stCurrent, MTH3D_tdstVector *p_stMove,
                                           MTH3D_tdstVector *p_stOut, MTH3D_tdstVector *p_stMoveOut)
{
    MTH_tdxReal xLength = DNM_M_xNorm(p_stMove);
    MTH_tdxReal xWanted = xLength, xBrake, xAccel, xRatio;
    MTH3D_tdstVector stScaled;
    ACP_tdxBool bLimited = 0;

    if (cNoParsing || !(xLength > DNM_C_xCamEpsilon)) {
        DNM_M_AddVectors(p_stOut, p_stCurrent, p_stMove);
        DNM_M_CopyVector(p_stMoveOut, p_stMove);
        return;
    }
    if (DNM_M_bIsZero(xSpeed)) {
        DNM_M_CopyVector(p_stOut, p_stCurrent);
        p_stMove->xX = DNM_C_xZero;
        p_stMove->xY = DNM_C_xZero;
        p_stMove->xZ = DNM_C_xZero;
        return;
    }
    DNM_M_CopyVector(p_stMoveOut, p_stMove);
    if (xLength > xSpeed) {
        xWanted = xSpeed;
        bLimited = 1;
    }
    if (!cNoInertia) {
        if (!DNM_M_bIsZero(xDecreaseSpeed) && xLength < xSpeed * xDecreaseSpeed) {
            xBrake = xLength / xDecreaseSpeed;
            if (xBrake > DNM_C_xCamEpsilon && xBrake < xWanted) {
                bLimited = 1;
                xWanted = xBrake;
            }
        }
        if (!DNM_M_bIsZero(xIncreaseSpeed)) {
            xAccel = xLastSpeed + xSpeed / xIncreaseSpeed;
            if (xWanted > xAccel) {
                bLimited = 1;
                xWanted = xAccel;
            }
        }
    }
    if (bLimited) {
        xRatio = xWanted / xLength;
        stScaled.xX = p_stMoveOut->xX * xRatio;
        stScaled.xY = p_stMoveOut->xY * xRatio;
        stScaled.xZ = p_stMoveOut->xZ * xRatio;
        *p_stMoveOut = stScaled;
    }
    DNM_M_AddVectors(p_stOut, p_stCurrent, p_stMoveOut);
}

/* 0x149110 : pilotage d'une caméra pour une trame (rend p_stDyn). Position : déplacement linéaire limité
 * (bits 0x01/0x02 de uwDNMFlags), puis, sauf avec le bit 0x04, rotation autour du point de référence
 * (vitesse angulaire, bit 0x08 : sans inertie), puis prise en compte du déplacement précédent (sauf bits
 * 0x01 et 0x04 ensemble). Cible : avec le bit 0x80, devant la caméra (-J) ; sinon déplacement limité vers
 * stTarget (bits 0x10/0x20).
 *
 * EN: control of a camera for one frame (returns p_stDyn). Position: limited linear displacement (bits 0x01/0x02
 * of uwDNMFlags), then, except with bit 0x04, rotation around the reference point (angular speed, bit 0x08:
 * without inertia), then the previous displacement is taken into account (except bits 0x01 and 0x04
 * together). Target: with bit 0x80, in front of the camera (-J); otherwise limited displacement toward
 * stTarget (bits 0x10/0x20). */
DNM_stDynamics *DNM_p_stDynamicsCameraParsing(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO,
                                              DNM_tdstParsingDatas *p_stParsing, void *p_vUnused, MTH_tdxReal xDT)
{
    CAM_tdstCameraMechanics_ *p_stCam = DNM_M_p_stCameraMechanics(p_stDyn);
    MAT_tdstTransformation *p_stGlobal = (MAT_tdstTransformation *)hSO->hGlobalMatrix;
    DNM_tdstReport *p_stReport = p_stDyn->m_pstReport;
    MTH3D_tdstVector stCurrent, stMove, stMoveOut, stA, stB, stJ, stZero;
    MTH_stRotation stRotation;
    MTH_tdxReal xSpeed, xAngularSpeed, xLength, xInv, xAngle;
    ubiU16 uwFlags;
    ACP_tdxBool bFlatXY, bNull;

    (void)p_vUnused;
    DNM_M_CopyVector(&stCurrent, (MTH3D_tdstVector *)&p_stGlobal->stTransformMatrix.stCol_3);
    DNM_M_CopyVector(&stMove, &p_stCam->stMove);
    xSpeed = p_stCam->xLinearSpeed * xDT;
    DNM_M_CopyVector(&stA, &p_stReport->m_stAbsolutePrevSpeed.m_stLinear);
    DNM_M_CopyVector(&stB, &p_stParsing->stPosition);
    uwFlags = p_stCam->uwDNMFlags;
    DNM_fn_vDynamicsCameraPositionParsing(xSpeed, p_stCam->xLinearIncreaseSpeed, p_stCam->xLinearDecreaseSpeed,
                                          DNM_M_xNorm(&stA), (ubiS8)(uwFlags & CAM_C_uwDNMFlag_01),
                                          (ubiS8)(uwFlags & CAM_C_uwDNMFlag_02), &stCurrent, &stMove, &stB, &stMoveOut);
    DNM_M_CopyVector(&p_stParsing->stPosition, &stB);

    if (!(p_stCam->uwDNMFlags & CAM_C_uwDNMFlag_04)) {
        /* rotation autour du point de référence : de (référence - position courante) vers
         * (référence - nouvelle position)
         * EN: rotation around the reference point: from (reference - current position) to
         * (reference - new position) */
        bFlatXY = 0;
        bNull = 0;
        xAngularSpeed = p_stCam->xAngularSpeed * xDT;
        stA.xX = p_stCam->stReferencePoint.xX - stCurrent.xX;
        stA.xY = p_stCam->stReferencePoint.xY - stCurrent.xY;
        stA.xZ = p_stCam->stReferencePoint.xZ - stCurrent.xZ;
        if (DNM_M_xAbs(stA.xX) < DNM_C_xCamEpsilon && DNM_M_xAbs(stA.xY) < DNM_C_xCamEpsilon)
            bFlatXY = 1;
        if (bFlatXY && DNM_M_xAbs(stA.xZ) < DNM_C_xCamEpsilon)
            bNull = 1;
        if (!bNull) {
            xInv = DNM_C_xOne / DNM_M_xNorm(&stA);
            stA.xX = stA.xX * xInv;
            stA.xY = xInv * stA.xY;
            stA.xZ = xInv * stA.xZ;
        }
        DNM_M_CopyVector(&stB, &p_stCam->stReferencePoint);
        stB.xX = stB.xX - p_stParsing->stPosition.xX;
        stB.xY = stB.xY - p_stParsing->stPosition.xY;
        stB.xZ = stB.xZ - p_stParsing->stPosition.xZ;
        xLength = DNM_M_xNorm(&stB);
        if (!DNM_M_bIsZero(xLength)) {
            xInv = DNM_C_xOne / xLength;
            stB.xX = stB.xX * xInv;
            stB.xY = xInv * stB.xY;
            stB.xZ = xInv * stB.xZ;
        }
        MTH_p_stRotationComputeRotationWith2Vectors(&stRotation, &stA, &stB);
        uwFlags = p_stCam->uwDNMFlags;
        xAngle = DNM_fn_xDynamicsCameraAngleParsing(xAngularSpeed, p_stCam->xAngularIncreaseSpeed,
                                                    p_stCam->xAngularDecreaseSpeed, stRotation.xAngle,
                                                    p_stParsing->xOutAlpha, (char)(uwFlags & CAM_C_uwDNMFlag_04),
                                                    (char)(uwFlags & CAM_C_uwDNMFlag_08));
        p_stParsing->xOutAlpha = xAngle;
        if (xAngle != DNM_C_xZero) {
            stRotation.xAngle = xAngle;
            MTH_p_stRotationMulVector(&stRotation, &stA, &stA);
        }
        stA.xY = xLength * stA.xY;
        stA.xX = stA.xX * xLength;
        stA.xZ = xLength * stA.xZ;
        stA.xX = R3_BitsFloat(R3_FloatBits(stA.xX) ^ 0x80000000u);
        stA.xY = R3_BitsFloat(R3_FloatBits(stA.xY) ^ 0x80000000u);
        stA.xZ = R3_BitsFloat(R3_FloatBits(stA.xZ) ^ 0x80000000u);
        p_stParsing->stPosition.xX = stA.xX + p_stCam->stReferencePoint.xX;
        p_stParsing->stPosition.xY = stA.xY + p_stCam->stReferencePoint.xY;
        p_stParsing->stPosition.xZ = stA.xZ + p_stCam->stReferencePoint.xZ;
    }

    uwFlags = p_stCam->uwDNMFlags;
    if (!(uwFlags & CAM_C_uwDNMFlag_01) || !(uwFlags & CAM_C_uwDNMFlag_04)) {
        stA.xY = p_stParsing->stPosition.xY - stCurrent.xY;
        stA.xZ = p_stParsing->stPosition.xZ - stCurrent.xZ;
        stA.xX = p_stParsing->stPosition.xX - stCurrent.xX;
        DNM_fn_vDynamicsTakeCareOfLastMove(&stA, &p_stReport->m_stAbsolutePrevSpeed.m_stLinear,
                                           p_stCam->xPositionTurnDivisor);
        p_stParsing->stPosition.xX = stA.xX + stCurrent.xX;
        p_stParsing->stPosition.xY = stA.xY + stCurrent.xY;
        p_stParsing->stPosition.xZ = stA.xZ + stCurrent.xZ;
    }

    uwFlags = p_stCam->uwDNMFlags;
    if (uwFlags & CAM_C_uwDNMFlag_80) {
        /* cible : un pas devant la caméra | EN: target: one step in front of the camera */
        MAT_fn_vGetRotationVectorBaseJ(p_stGlobal, &stJ);
        stJ.xX = R3_BitsFloat(R3_FloatBits(stJ.xX) ^ 0x80000000u);
        stJ.xY = R3_BitsFloat(R3_FloatBits(stJ.xY) ^ 0x80000000u);
        stJ.xZ = R3_BitsFloat(R3_FloatBits(stJ.xZ) ^ 0x80000000u);
        DNM_M_CopyVector(&stA, (MTH3D_tdstVector *)&p_stGlobal->stTransformMatrix.stCol_3);
        p_stParsing->stVector.xX = stJ.xX + stA.xX;
        p_stParsing->stVector.xY = stJ.xY + stA.xY;
        p_stParsing->stVector.xZ = stJ.xZ + stA.xZ;
        stZero.xX = DNM_C_xZero;
        stZero.xY = DNM_C_xZero;
        stZero.xZ = DNM_C_xZero;
        DNM_M_CopyVector(&p_stReport->m_stAbsolutePrevPosition.m_stLinear, &stZero);
    } else {
        DNM_M_CopyVector(&stCurrent, &p_stParsing->stVector);
        stMove.xY = p_stCam->stTarget.xY - stCurrent.xY;
        stMove.xX = p_stCam->stTarget.xX - stCurrent.xX;
        stMove.xZ = p_stCam->stTarget.xZ - stCurrent.xZ;
        xSpeed = p_stCam->xTargetSpeed * xDT;
        DNM_M_CopyVector(&stA, &p_stReport->m_stAbsolutePrevPosition.m_stLinear);
        DNM_M_CopyVector(&stB, &p_stParsing->stVector);
        DNM_fn_vDynamicsCameraPositionParsing(xSpeed, p_stCam->xTargetIncreaseSpeed, p_stCam->xTargetDecreaseSpeed,
                                              DNM_M_xNorm(&stA), (ubiS8)(uwFlags & CAM_C_uwDNMFlag_10),
                                              (ubiS8)(uwFlags & CAM_C_uwDNMFlag_20), &stCurrent, &stMove, &stB,
                                              &stMoveOut);
        DNM_fn_vDynamicsTakeCareOfLastMove(&stMoveOut, &p_stReport->m_stAbsolutePrevPosition.m_stLinear,
                                           p_stCam->xTargetTurnDivisor);
        p_stParsing->stVector.xX = stMoveOut.xX + stCurrent.xX;
        p_stParsing->stVector.xY = stMoveOut.xY + stCurrent.xY;
        p_stParsing->stVector.xZ = stMoveOut.xZ + stCurrent.xZ;
        DNM_M_CopyVector(&p_stReport->m_stAbsolutePrevPosition.m_stLinear, &stMoveOut);
    }
    return p_stDyn;
}

/* 0x147550 : mécanique d'une caméra pour une trame : pilotage, puis obstacles (NULL rendu par
 * DNM_p_stObstacleCameraObstacle : rien de plus, rend NULL), puis matrices locale et globale de la caméra
 * (axes recalculés sans le bit 0x80). Rend p_stDyn.
 * EN: mechanics of a camera for one frame: control, then obstacles (NULL returned by
 * DNM_p_stObstacleCameraObstacle: nothing more, returns NULL), then local and global matrices of the camera
 * (axes recomputed without bit 0x80). Returns p_stDyn. */
DNM_stDynamics *DNM_p_stDynamicsCameraMechanics(DNM_stDynamics *p_stDyn, HIE_tdstSuperObject *hSO,
                                                DNM_tdstParsingDatas *p_stParsing, void *p_vData, MTH_tdxReal xDT)
{
    CAM_tdstCameraMechanics_ *p_stCam = DNM_M_p_stCameraMechanics(p_stDyn);
    DNM_stMecObstacle stObstacle;
    MTH3D_tdstVector stPos, stNewPos, stTarget, stX, stY, stZ;
    MAT_tdstTransformation *p_stLocal;

    DNM_p_stDynamicsCameraParsing(p_stDyn, hSO, p_stParsing, p_vData, xDT);
    DNM_M_CopyVector(&stPos, &p_stParsing->stPosition);
    if (DNM_p_stObstacleCameraObstacle(&stObstacle, p_stDyn, p_stParsing, hSO, &stPos, &stNewPos, xDT) == NULL)
        return NULL;
    DNM_M_CopyVector(&p_stParsing->stPosition, &stPos);
    DNM_M_CopyVector(&stTarget, &p_stParsing->stVector);
    p_stLocal = (MAT_tdstTransformation *)hSO->hLocalMatrix;
    if (!(p_stCam->uwDNMFlags & CAM_C_uwDNMFlag_80)) {
        DNM_M_CopyVector(&stZ, &p_stCam->stRefAxisZ);
        CAM_fn_vComputeCameraSystemAxis(p_stDyn, hSO, &stNewPos, &stTarget, &stX, &stY, &stZ);
        MAT_fn_vSetRotationVectors(p_stLocal, &stX, &stY, &stZ);
    }
    if (p_stLocal->eType == MAT_C_ucIdentityMatrix)
        p_stLocal->eType = MAT_C_ucTranslation;
    DNM_M_CopyVector((MTH3D_tdstVector *)&p_stLocal->stTransformMatrix.stCol_3, &stNewPos);
    p_stLocal->stTransformMatrix.stCol_3.xW = DNM_C_xOne;
    R3_MemMove(hSO->hGlobalMatrix, p_stLocal, sizeof(MAT_tdstTransformation));
    if (p_stDyn == NULL)
        return NULL;
    DNM_M_CopyVector(&p_stParsing->stVector, &stTarget);
    return p_stDyn;
}

/* ======== Vague 6 : obstacles de la caméra ======== | EN: ======== Wave 6: camera obstacles ======== */

ubiS32 CAM_lHaveITakeSThgIntoTheMug(DNM_stMecObstacle *p_stObstacle, HIE_tdstSuperObject *hCamera,
                                    MAT_tdstTransformation *p_stStart, MAT_tdstTransformation *p_stEnd);

#define DNM_C_xCamStopDist 0.019999999552965164f  /* écart de position considéré comme nul ; marge aux murs
                                                   * EN: position difference considered zero; wall margin */
#define DNM_C_xCamFaceWallDot (-0.699999988079071f)
#define DNM_C_xCamBackRefDot 0.699999988079071f
#define DNM_C_xCamSlideAngle 0.5235987901687622f  /* 30° */
#define DNM_C_xCamReverseAngle 2.6179938316345215f /* 150° */
#define DNM_C_lCamMaxNormals 5                    /* normales (et arêtes) d'obstacles retenues au plus
                                                   * EN: obstacle normals (and edges) kept at most */
#define DNM_C_ulSurfaceStateCameraObstacle 4u     /* m_ulCurrSurfaceState : obstacle rencontré (supposé)
                                                   * EN: m_ulCurrSurfaceState: obstacle encountered (assumed) */
#define DNM_C_cReportBitCollision 0x01            /* m_cBitField : collision pendant la trame (supposé)
                                                   * EN: m_cBitField: collision during the frame (assumed) */
#define DNM_C_cReportBitFaceWall 0x02             /* m_cBitField : face à un mur / coincée (supposé)
                                                   * EN: m_cBitField: facing a wall / stuck (assumed) */
#define DNM_C_uwCamFlagNoObstacle 0x0040u         /* uwDNMFlags : pas de collision | EN: uwDNMFlags: no collision */
#define DNM_C_uwCamFlagStopIfNoMove 0x0100u       /* uwDNMFlags : rien à faire si la position ne change pas
                                                   * EN: uwDNMFlags: nothing to do if the position does not change */

/* Le vecteur est-il presque nul (|x|, |y|, |z| < 0,001, testés dans cet ordre) ?
 * EN: Is the vector nearly zero (|x|, |y|, |z| < 0.001, tested in this order)? */
static ACP_tdxBool DNM_fn_bCamNearZero(MTH3D_tdstVector *p_stV)
{
    return DNM_M_xAbs(p_stV->xX) < DNM_C_xCamEpsilon && DNM_M_xAbs(p_stV->xY) < DNM_C_xCamEpsilon
           && DNM_M_xAbs(p_stV->xZ) < DNM_C_xCamEpsilon;
}

/* p_stV := p_stV / |p_stV| (sans test) | EN: p_stV := p_stV / |p_stV| (no test) */
static void DNM_fn_vCamNormalize(MTH3D_tdstVector *p_stV)
{
    MTH_tdxReal xInv = DNM_C_xOne / DNM_M_xNorm(p_stV);

    p_stV->xX = xInv * p_stV->xX;
    p_stV->xY = xInv * p_stV->xY;
    p_stV->xZ = xInv * p_stV->xZ;
}

/* Écart entre deux positions : | |dx| + (|dy| + |dz|) | < 0,02 ?
 * EN: Difference between two positions: | |dx| + (|dy| + |dz|) | < 0.02? */
static ACP_tdxBool DNM_fn_bCamSamePos(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB)
{
    MTH_tdxReal xDX = p_stA->xX - p_stB->xX, xDY = p_stA->xY - p_stB->xY, xDZ = p_stA->xZ - p_stB->xZ;

    return DNM_M_xAbs(DNM_M_xAbs(xDX) + (DNM_M_xAbs(xDY) + DNM_M_xAbs(xDZ))) < DNM_C_xCamStopDist;
}

/* Le vecteur est-il déjà dans la table (égalité exacte des trois composantes) ?
 * EN: Is the vector already in the table (exact equality of the three components)? */
static ACP_tdxBool DNM_fn_bCamInTable(MTH3D_tdstVector *p_stV, MTH3D_tdstVector *a_stTable, ubiU32 ulNb)
{
    ubiU32 i;

    for (i = 0; i < ulNb; i++)
        if (p_stV->xX == a_stTable[i].xX && p_stV->xY == a_stTable[i].xY && p_stV->xZ == a_stTable[i].xZ)
            return 1;
    return 0;
}

/* Place la translation d'une matrice de travail (une identité devient une translation)
 * EN: Places the translation of a working matrix (an identity becomes a translation) */
static void DNM_fn_vCamSetMatrixPos(MAT_tdstTransformation *p_stMatrix, MTH3D_tdstVector *p_stPos)
{
    if (p_stMatrix->eType == MAT_C_ucIdentityMatrix)
        p_stMatrix->eType = MAT_C_ucTranslation;
    DNM_M_CopyVector((MTH3D_tdstVector *)&p_stMatrix->stTransformMatrix.stCol_3, p_stPos);
    p_stMatrix->stTransformMatrix.stCol_3.xW = DNM_C_xOne;
}

/* 0x147b80 : déplace la caméra de sa position (matrice globale de hSO) vers *p_stPos en glissant sur les
 * obstacles : à chaque choc, la caméra avance jusqu'au point de contact, puis le reste du trajet est projeté
 * sur le plan de l'obstacle (ou, après deux obstacles différents, sur leur arête) ; cinq normales ou arêtes au
 * plus. Résultat dans *p_stNewPos ; compte rendu de la mécanique (choc, face au mur, vitesse) et angle entre
 * point de référence et caméra (p_stParsing->xOutAlpha) mis à jour. xDT n'est pas lu. Rend p_stObstacle.
 *
 * EN: moves the camera from its position (global matrix of hSO) toward *p_stPos, sliding on the obstacles: at
 * each impact, the camera advances to the contact point, then the rest of the path is projected onto the
 * plane of the obstacle (or, after two different obstacles, onto their edge); five normals or edges at most.
 * Result in *p_stNewPos; mechanics report (impact, facing wall, speed) and angle between reference point and
 * camera (p_stParsing->xOutAlpha) updated. xDT is not read. Returns p_stObstacle. */
DNM_stMecObstacle *DNM_p_stObstacleCameraObstacle(DNM_stMecObstacle *p_stObstacle, DNM_stDynamics *p_stDyn,
                                                  DNM_tdstParsingDatas *p_stParsing, HIE_tdstSuperObject *hSO,
                                                  MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stNewPos,
                                                  MTH_tdxReal xDT)
{
    CAM_tdstCameraMechanics_ *p_stCam = DNM_M_p_stCameraMechanics(p_stDyn);
    DNM_tdstReport *p_stReport = p_stDyn->m_pstReport;
    MTH3D_tdstVector *p_stCamPos = (MTH3D_tdstVector *)&((MAT_tdstTransformation *)hSO->hGlobalMatrix)
                                       ->stTransformMatrix.stCol_3;
    MTH3D_tdstVector a_stNormals[DNM_C_lCamMaxNormals], a_stEdges[DNM_C_lCamMaxNormals];
    MTH3D_tdstVector stStart, stCur, stWanted, stDir, stNormal, stSlideNormal, stHit, stTmp, stRest, stOff;
    MAT_tdstTransformation stCurMatrix, stWantedMatrix;
    MTH_stRotation stRot;
    ubiU32 ulNbNormals = 0, ulNbEdges = 0;
    ACP_tdxBool bReverse = 0, bKnown;
    MTH_tdxReal xLen, xRate, xDot, xInv, xScale, xAlpha;

    (void)xDT;
    DNM_M_CopyVector(&stStart, p_stCamPos);
    DNM_M_CopyVector(&stCur, p_stCamPos);
    DNM_M_CopyVector(&stWanted, p_stPos);
    /* direction du dernier déplacement de la caméra (normée sauf si presque nulle)
     * EN: direction of the camera's last displacement (normalized unless nearly zero) */
    DNM_M_CopyVector(&stDir, &p_stReport->m_stAbsolutePrevSpeed.m_stLinear);
    if (!DNM_fn_bCamNearZero(&stDir))
        DNM_fn_vCamNormalize(&stDir);
    p_stReport->m_cBitField &= (ubiS8)~DNM_C_cReportBitCollision;
    p_stReport->m_ulCurrSurfaceState = 0;

    if (p_stCam->uwDNMFlags & DNM_C_uwCamFlagNoObstacle) {
        DNM_M_CopyVector(&stCur, p_stPos);
        goto l_End;
    }
    MAT_fn_vSetIdentity(&stCurMatrix);
    MAT_fn_vSetIdentity(&stWantedMatrix);
    if (DNM_fn_bCamSamePos(&stCur, &stWanted) && (p_stCam->uwDNMFlags & DNM_C_uwCamFlagStopIfNoMove))
        goto l_End;

    do {
        DNM_fn_vCamSetMatrixPos(&stCurMatrix, &stCur);
        DNM_fn_vCamSetMatrixPos(&stWantedMatrix, &stWanted);
        if (CAM_lHaveITakeSThgIntoTheMug(p_stObstacle, hSO, &stCurMatrix, &stWantedMatrix) <= 0) {
            DNM_M_CopyVector(&stCur, &stWanted);
            goto l_End;
        }
        DNM_M_CopyVector(&p_stReport->m_stObstacle.m_stNorm, &p_stObstacle->m_stNorm);
        DNM_M_CopyVector(&stNormal, &p_stObstacle->m_stNorm);

        /* caméra face au mur, le point de référence derrière elle : bit « face au mur »
         * EN: camera facing the wall, the reference point behind it: "facing wall" bit */
        stTmp.xX = p_stPos->xX - stStart.xX;
        stTmp.xY = p_stPos->xY - stStart.xY;
        stTmp.xZ = p_stPos->xZ - stStart.xZ;
        xLen = DNM_M_xNorm(&stTmp);
        if (!(p_stReport->m_cBitField & DNM_C_cReportBitCollision) && !DNM_M_bIsZero(xLen)) {
            p_stReport->m_cBitField &= (ubiS8)~DNM_C_cReportBitFaceWall;
            xDot = R3_FMA(stTmp.xZ, stNormal.xZ, R3_FMA(stTmp.xX, stNormal.xX, stTmp.xY * stNormal.xY)) / xLen;
            if (xDot < DNM_C_xCamFaceWallDot) {
                xInv = DNM_C_xOne / xLen;
                stOff.xX = p_stCam->stReferencePoint.xX - stStart.xX;
                stOff.xY = p_stCam->stReferencePoint.xY - stStart.xY;
                stOff.xZ = p_stCam->stReferencePoint.xZ - stStart.xZ;
                stTmp.xX = xInv * stTmp.xX;
                stTmp.xY = xInv * stTmp.xY;
                stTmp.xZ = xInv * stTmp.xZ;
                DNM_fn_vCamNormalize(&stOff);
                if (R3_FMA(stTmp.xZ, stOff.xZ, R3_FMA(stTmp.xX, stOff.xX, stTmp.xY * stOff.xY))
                    > DNM_C_xCamBackRefDot)
                    p_stReport->m_cBitField |= DNM_C_cReportBitFaceWall;
            }
        }
        p_stReport->m_cBitField |= DNM_C_cReportBitCollision;
        p_stReport->m_ulCurrSurfaceState = DNM_C_ulSurfaceStateCameraObstacle;

        /* déjà dans l'obstacle : ressort le long de la translation de dégagement, au-delà de la marge
         * EN: already inside the obstacle: comes out along the release translation, beyond the margin */
        xRate = p_stObstacle->m_xRate;
        if (xRate < DNM_C_xZero) {
            p_stReport->m_cBitField |= DNM_C_cReportBitCollision;
            xLen = DNM_M_xNorm(&p_stObstacle->m_stTranslation);
            xInv = DNM_C_xOne / xLen;
            xScale = xLen + DNM_C_xCamStopDist;
            stCur.xX = xInv * p_stObstacle->m_stTranslation.xX * xScale + stWanted.xX;
            stCur.xY = xInv * p_stObstacle->m_stTranslation.xY * xScale + stWanted.xY;
            stCur.xZ = xInv * p_stObstacle->m_stTranslation.xZ * xScale + stWanted.xZ;
            goto l_End;
        }

        /* point du choc | EN: impact point */
        stHit.xX = xRate * (stWanted.xX - stCur.xX) + stCur.xX;
        stHit.xY = xRate * (stWanted.xY - stCur.xY) + stCur.xY;
        stHit.xZ = xRate * (stWanted.xZ - stCur.xZ) + stCur.xZ;
        bKnown = DNM_fn_bCamInTable(&stNormal, a_stNormals, ulNbNormals);
        if (!bKnown) {
            if (ulNbNormals == DNM_C_lCamMaxNormals) {
                DNM_M_CopyVector(&stCur, &stStart);
                goto l_End;
            }
            DNM_M_CopyVector(&a_stNormals[ulNbNormals], &stNormal);
            ulNbNormals++;
            /* normale de glissement : du point de contact vers le point du choc, sauf si trop inclinée
             * EN: sliding normal: from the contact point to the impact point, unless too steep */
            stSlideNormal.xX = stHit.xX - p_stObstacle->m_stContact.xX;
            stSlideNormal.xY = stHit.xY - p_stObstacle->m_stContact.xY;
            stSlideNormal.xZ = stHit.xZ - p_stObstacle->m_stContact.xZ;
            DNM_fn_vCamNormalize(&stSlideNormal);
            MTH_p_stRotationComputeRotationWith2Vectors(&stRot, &stSlideNormal, &stNormal);
            if (stRot.xAngle < DNM_C_xCamSlideAngle)
                DNM_M_CopyVector(&stSlideNormal, &stNormal);
            /* avance jusqu'au point du choc moins la marge | EN: advances to the impact point minus the margin */
            stTmp.xX = stHit.xX - stCur.xX;
            stTmp.xY = stHit.xY - stCur.xY;
            stTmp.xZ = stHit.xZ - stCur.xZ;
            if (!DNM_fn_bCamNearZero(&stTmp)) {
                xLen = DNM_M_xNorm(&stTmp);
                xScale = xLen - DNM_C_xCamStopDist;
                if (xScale < DNM_C_xZero) {
                    stTmp.xX = DNM_C_xZero;
                    stTmp.xY = DNM_C_xZero;
                    stTmp.xZ = DNM_C_xZero;
                } else {
                    xScale = xScale / xLen;
                    stTmp.xX = stTmp.xX * xScale;
                    stTmp.xY = stTmp.xY * xScale;
                    stTmp.xZ = stTmp.xZ * xScale;
                }
                stCur.xX = stCur.xX + stTmp.xX;
                stCur.xY = stCur.xY + stTmp.xY;
                stCur.xZ = stCur.xZ + stTmp.xZ;
            }
            /* reste du trajet projeté sur le plan de glissement ; s'il repart à l'opposé du dernier
             * déplacement (plus de 150°), la caméra est bloquée
             * EN: rest of the path projected onto the sliding plane; if it goes back opposite to the last
             * displacement
             * (more than 150°), the camera is blocked */
            stRest.xX = p_stPos->xX - stCur.xX;
            stRest.xY = p_stPos->xY - stCur.xY;
            stRest.xZ = p_stPos->xZ - stCur.xZ;
            MTH_fn_vVectorPlaneProjection(&stRest, &stRest, &stSlideNormal, &stSlideNormal);
            if (!DNM_fn_bCamNearZero(&stDir) && !DNM_fn_bCamNearZero(&stRest)) {
                DNM_M_CopyVector(&stTmp, &stRest);
                DNM_fn_vCamNormalize(&stTmp);
                MTH_p_stRotationComputeRotationWith2Vectors(&stRot, &stTmp, &stDir);
                if (stRot.xAngle > DNM_C_xCamReverseAngle)
                    bReverse = 1;
            }
        }
        if (bReverse || bKnown) {
            /* deuxième obstacle (ou bloquée) : glissement sur l'arête des deux derniers plans
             * EN: second obstacle (or blocked): sliding on the edge of the last two planes */
            if (ulNbNormals <= 1
                || (stNormal.xX == a_stNormals[ulNbNormals - 1].xX && stNormal.xY == a_stNormals[ulNbNormals - 1].xY
                    && stNormal.xZ == a_stNormals[ulNbNormals - 1].xZ)
                || ulNbEdges == DNM_C_lCamMaxNormals) {
                p_stReport->m_cBitField |= DNM_C_cReportBitFaceWall;
                goto l_End;
            }
            stRest.xX = p_stPos->xX - stCur.xX;
            stRest.xY = p_stPos->xY - stCur.xY;
            stRest.xZ = p_stPos->xZ - stCur.xZ;
            /* arête = dernière normale retenue × normale du choc, normée
             * EN: edge = last kept normal × impact normal, normalized */
            stTmp.xY = R3_FMS(a_stNormals[ulNbNormals - 1].xZ, stNormal.xX,
                              a_stNormals[ulNbNormals - 1].xX * stNormal.xZ);
            stTmp.xZ = R3_FMS(a_stNormals[ulNbNormals - 1].xX, stNormal.xY,
                              a_stNormals[ulNbNormals - 1].xY * stNormal.xX);
            stTmp.xX = R3_FMS(a_stNormals[ulNbNormals - 1].xY, stNormal.xZ,
                              a_stNormals[ulNbNormals - 1].xZ * stNormal.xY);
            DNM_fn_vCamNormalize(&stTmp);
            if (DNM_fn_bCamInTable(&stTmp, a_stEdges, ulNbEdges))
                goto l_End;
            DNM_M_CopyVector(&a_stEdges[ulNbEdges], &stTmp);
            ulNbEdges++;
            /* reste du trajet le long de l'arête : composante sur l'arête
             * EN: rest of the path along the edge: component on the edge */
            MTH_fn_vVectorPlaneProjection(&stOff, &stRest, &stTmp, &stTmp);
            stRest.xX = stRest.xX - stOff.xX;
            stRest.xY = stRest.xY - stOff.xY;
            stRest.xZ = stRest.xZ - stOff.xZ;
        }

        /* nouvelle position voulue et nouvelle direction | EN: new wanted position and new direction */
        if (DNM_M_bIsZero(stRest.xX) && DNM_M_bIsZero(stRest.xY) && DNM_M_bIsZero(stRest.xZ)) {
            stDir.xX = DNM_C_xZero;
            stDir.xY = DNM_C_xZero;
            stDir.xZ = DNM_C_xZero;
        } else {
            stWanted.xX = stCur.xX + stRest.xX;
            stWanted.xY = stCur.xY + stRest.xY;
            stWanted.xZ = stCur.xZ + stRest.xZ;
            xInv = DNM_C_xOne / DNM_M_xNorm(&stRest);
            stDir.xX = xInv * stRest.xX;
            stDir.xY = xInv * stRest.xY;
            stDir.xZ = xInv * stRest.xZ;
        }
    } while (!DNM_fn_bCamSamePos(&stCur, &stWanted));

l_End:
    /* déplacement de la trame ; angle entre les directions du point de référence vu du départ et de l'arrivée
     * EN: frame displacement; angle between the directions of the reference point seen from start and arrival */
    stTmp.xX = stCur.xX - stStart.xX;
    stTmp.xY = stCur.xY - stStart.xY;
    stTmp.xZ = stCur.xZ - stStart.xZ;
    DNM_M_CopyVector(&p_stReport->m_stAbsolutePrevSpeed.m_stLinear, &stTmp);
    xAlpha = DNM_C_xZero;
    stTmp.xX = p_stCam->stReferencePoint.xX - stStart.xX;
    stTmp.xY = p_stCam->stReferencePoint.xY - stStart.xY;
    stTmp.xZ = p_stCam->stReferencePoint.xZ - stStart.xZ;
    if (!DNM_fn_bCamNearZero(&stTmp)) {
        DNM_fn_vCamNormalize(&stTmp);
        stOff.xX = p_stCam->stReferencePoint.xX - stCur.xX;
        stOff.xY = p_stCam->stReferencePoint.xY - stCur.xY;
        stOff.xZ = p_stCam->stReferencePoint.xZ - stCur.xZ;
        if (!DNM_fn_bCamNearZero(&stOff)) {
            DNM_fn_vCamNormalize(&stOff);
            MTH_p_stRotationComputeRotationWith2Vectors(&stRot, &stTmp, &stOff);
            xAlpha = stRot.xAngle;
        }
    }
    p_stParsing->xOutAlpha = xAlpha;
    DNM_M_CopyVector(p_stNewPos, &stCur);
    return p_stObstacle;
}
