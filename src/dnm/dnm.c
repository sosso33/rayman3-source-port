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
