/*
 * dnm.c — module DNM : cartes d'identité et petites fonctions de la dynamique.
 */
#include "dnm.h"
#include "../platform/r3_port.h"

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

/* ---- vague 4 ---- */

#define DNM_C_xAngleEpsilon 0.0010000000474974513f /* écart minimal de l'angle (supposé) */

/* 0x14b5f0 : compte rendu remis à zéro ; le renvoie */
DNM_tdstReport *DNM_p_stReportDefaultInit(DNM_tdstReport *p_stReport)
{
    memset(p_stReport, 0, sizeof(DNM_tdstReport));
    return p_stReport;
}

/* 0x1497f0 : nouvel angle de la caméra, limité (rôles des paramètres supposés). Sans limite (bNoParsing) ou
 * angle visé quasi nul : xAngle tel quel. Sinon le plus petit de xAngle et xSpeed (fsel), puis, sauf
 * bNoInertia, borné par xAngle / xInertia (si xAngle < xSpeed × xInertia) et par xLast + xSpeed / xRate. */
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
 * bits que DNM_C_ulEndFlagOnGround, DNM_C_ulEndFlagTilted et DNM_C_ulEndFlagReportCharacter de mec.h) */
#define DNM_C_ulEndFlagAdvancedBlock 0x00000002u
#define DNM_C_ulEndFlagComplexBlock 0x00000004u
#define DNM_C_ulEndFlagHasReport 0x00004000u
#define DNM_C_ulEndFlagsKeptOnInit 0x0004400Fu /* bits gardés par DNM_fn_vDynamicsInitDefault */
#define DNM_C_ulEndFlagDefault 0x00000080u
/* tailles de la structure selon les blocs présents */
#define DNM_C_ulSizeBase 332        /* 0x14c */
#define DNM_C_ulSizeAdvanced 468    /* 0x1d4 */
#define DNM_C_ulSizeComplex 808     /* 0x328 */

/* Taille de la structure de dynamique d'après ses blocs */
static ubiU32 DNM_fn_ulDynamicsSize(ubiU32 ulEndFlags)
{
    if (ulEndFlags & DNM_C_ulEndFlagComplexBlock)
        return DNM_C_ulSizeComplex;
    if (ulEndFlags & DNM_C_ulEndFlagAdvancedBlock)
        return DNM_C_ulSizeAdvanced;
    return DNM_C_ulSizeBase;
}

/* 0x14a600 : copie la dynamique p_stSrc dans p_stDst (blocs présents dans la source), en gardant le compte
 * rendu de la destination, dans lequel est recopié celui de la source si elle en a un */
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
 * pas de plate-forme ; l'état de collision global est vidé avant et après */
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

/* Carte d'identité de la mécanique de base (premier mot : type ; noms d'après la dynamique, supposés) */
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

/* Bits de la carte d'identité et bits correspondants de la dynamique (dans l'ordre de l'original) */
typedef struct DNM_tdstIdCardBit {
    ubiU32 ulCardBit;
    ACP_tdxBool bEndFlags;           /* bit de ulEndFlags (sinon de ulFlags) */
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

#define DNM_C_ulEndFlagInitSet 0x00000010u     /* posé par DNM_fn_vInitDynamic (supposé) */
#define DNM_C_ulEndFlagsInitCleared 0x02200000u /* effacés par DNM_fn_vInitDynamic (supposé) */

/* 0x14a7c0 : initialise la dynamique d'après une carte d'identité de base : drapeaux recopiés bit à bit,
 * gravité, pente limite (et son cosinus 1 / √(1 + pente²)), puis bloc avancé (glissement, rebond, inerties,
 * vitesse maximale, translation de collision := translation courante) ou bloc complexe (inclinaison) */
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

#define DNM_C_xMinLastMove 0.10000000149011612f /* longueur minimale des deux déplacements (supposé) */

/* Longueur d'un vecteur (z² + (x² + y²)) */
static MTH_tdxReal DNM_fn_xNorm(MTH3D_tdstVector *p_stV)
{
    return (MTH_tdxReal)sqrt((double)(p_stV->xZ * p_stV->xZ + (p_stV->xX * p_stV->xX + p_stV->xY * p_stV->xY)));
}

/* 0x149b50 : le déplacement *p_stMove est tourné de la fraction 1 / xRatio de la rotation qui amène la
 * direction de *p_stLastMove sur la sienne (longueur gardée). Rien si xRatio vaut 1, n'est pas positif, ou
 * si l'un des déplacements est trop court. */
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

/* ======== Vague 5 : mécanique des caméras ======== */
#include "../cam/cam.h"

#define DNM_C_xZero 0.0f
#define DNM_C_xOne 1.0f
#define DNM_C_xCamEpsilon 0.0010000000474974513f

/* Paramètres de la mécanique de caméra rangés dans le bloc externe de la dynamique */
#define DNM_M_p_stCameraMechanics(p_stDyn) ((CAM_tdstCameraMechanics_ *)(p_stDyn)->m_stExternalDatas)

/* x vaut-il ±0 ? (test sur les bits) */
static inline ACP_tdxBool DNM_M_bIsZero(MTH_tdxReal x)
{
    return (R3_FloatBits(x) & 0x7FFFFFFFu) == 0;
}

/* |x| par le bit de signe */
static inline MTH_tdxReal DNM_M_xAbs(MTH_tdxReal x)
{
    return R3_BitsFloat(R3_FloatBits(x) & 0x7FFFFFFFu);
}

static inline MTH_tdxReal DNM_M_xNorm(MTH3D_tdstVector *p_stV)
{
    return (MTH_tdxReal)sqrt((double)(p_stV->xZ * p_stV->xZ + (p_stV->xX * p_stV->xX + p_stV->xY * p_stV->xY)));
}

/* Copie mot à mot d'un vecteur (l'original ne passe pas par les registres flottants) */
static inline void DNM_M_CopyVector(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc)
{
    R3_CopyWord(&p_stDst->xX, &p_stSrc->xX);
    R3_CopyWord(&p_stDst->xY, &p_stSrc->xY);
    R3_CopyWord(&p_stDst->xZ, &p_stSrc->xZ);
}

/* *p_stDst = *p_stA + *p_stB, les six composantes lues avant d'écrire (les vecteurs peuvent se recouvrir) */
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
 * xLastSpeed + xSpeed / xIncreaseSpeed (accélération) ; *p_stMoveOut reçoit le déplacement retenu. */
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
    DNM_M_CopyVector(&stMove, &p_stCam->stUnknown10);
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
         * (référence - nouvelle position) */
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
        DNM_fn_vDynamicsTakeCareOfLastMove(&stA, &p_stReport->m_stAbsolutePrevSpeed.m_stLinear, p_stCam->xUnknown64);
        p_stParsing->stPosition.xX = stA.xX + stCurrent.xX;
        p_stParsing->stPosition.xY = stA.xY + stCurrent.xY;
        p_stParsing->stPosition.xZ = stA.xZ + stCurrent.xZ;
    }

    uwFlags = p_stCam->uwDNMFlags;
    if (uwFlags & CAM_C_uwDNMFlag_80) {
        /* cible : un pas devant la caméra */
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
                                           p_stCam->xUnknown74);
        p_stParsing->stVector.xX = stMoveOut.xX + stCurrent.xX;
        p_stParsing->stVector.xY = stMoveOut.xY + stCurrent.xY;
        p_stParsing->stVector.xZ = stMoveOut.xZ + stCurrent.xZ;
        DNM_M_CopyVector(&p_stReport->m_stAbsolutePrevPosition.m_stLinear, &stMoveOut);
    }
    return p_stDyn;
}

/* 0x147550 : mécanique d'une caméra pour une trame : pilotage, puis obstacles (NULL rendu par
 * DNM_p_stObstacleCameraObstacle : rien de plus, rend NULL), puis matrices locale et globale de la caméra
 * (axes recalculés sans le bit 0x80). Rend p_stDyn. */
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
