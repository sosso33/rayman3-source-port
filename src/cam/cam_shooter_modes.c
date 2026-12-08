/*
 * cam_shooter_modes.c — modes de la caméra « shooter » (CAM_Shooter : src/ai_interp/cam_shooter.h) appelés à chaque
 * trame par les procédures fn_p_…Mode : visée latérale bloquée (fn_StrafeLockMode).
 * Globales : src/cam/globals.tsv.
 */
#include "../ai_interp/cam_shooter.h"
#include "../gam/gam_engine_struct.h"
#include "../platform/r3_port.h"
#include <stdint.h>

void fn_GetPersoSighting(MTH3D_tdstVector *p_stSighting, HIE_tdstSuperObject *hSO);
void fn_GetPersoNegativeSighting(MTH3D_tdstVector *p_stSighting, HIE_tdstSuperObject *hSO);
void fn_GetPersoHorizon(MTH3D_tdstVector *p_stHorizon, HIE_tdstSuperObject *hSO);
void fn_CollisionRayCast(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stOrigin, MTH3D_tdstVector *p_stDirection,
                         ubiU32 ulFlags);
void AGO_vSetIcon(int iViewport, int iIndex, float *p_xPos1, float *p_xPos2, float xAlpha, void *p_vMaterial);
void AGO_vAddParticle(ubiU32 ulType, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, void *p_vData,
                      MTH_tdxReal xSize);
MTH3D_tdstVector *MAT_fn_p_stGetTranslation_Handle(MAT_tdstTransformation *p_stT);
void fn_vGetViewportCoordAntibug(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc,
                                 GLD_tdstViewportAttributes_ *p_stViewport);
void fn_RotateVectorByAngle(MTH3D_tdstVector *p_stVector, MTH_tdxReal xAngle, MTH3D_tdstVector *p_stAxis);
void CAM_fn_vSetResetInternalFlag(tdstCineinfo *p_stCineinfo, ubiU16 *p_uwCurrent, ubiU16 *p_uwVisibility,
                                  ubiU16 *p_uwWork, ubiS32 lMode, ubiS32 lSet, ubiU16 uwFlags);
void fn_ChangeCameraRealParameter(tdstCineinfo *p_stCineInfo, ubiU32 eProcedure, ubiS32 lMode, ubiS32 lHow,
                                  MTH_tdxReal xValue);
void fn_ForceRefAxis(tdstCineinfo *p_stCineInfo, ubiS32 lMode, ubiS32 lSet, MTH3D_tdstVector *p_stAxisY,
                     MTH3D_tdstVector *p_stAxisZ);
void fn_ChangeTargetPerso(tdstCineinfo *p_stCineInfo, HIE_tdstSuperObject *hTarget);
ubiU8 fn_bIsValidObject(HIE_tdstSuperObject *hSO);
void fn_InitMarioMode(CAM_Shooter *p_stShooter);
void fn_InitBackMode(CAM_Shooter *p_stShooter);
void fn_InitStrafeLockMode(CAM_Shooter *p_stShooter);
MTH_tdxReal fn_xAngleVectorVertical(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB);
MTH_tdxReal fn_xAngleVectorXOY(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB);

extern MTH3D_tdstVector CSH_g_stUpAxis;
extern MTH3D_tdstVector AI_g_stCollideRayNormal;   /* point touché par fn_CollisionRayCast (nul : rien) */
extern ubiU32 AI_g_ulCollideRayResultA;            /* matériau touché (supposé) */
extern ubiS32 CSH_g_lJoyX, CSH_g_lJoyY, CSH_g_lJoy2X, CSH_g_lJoy2Y;
extern ubiS32 CSH_g_bJoyXActive, CSH_g_bJoyYActive, CSH_g_bJoy2XActive, CSH_g_bJoy2YActive;

/* Résultats des modes */
#define CSH_C_lModeDone 0
#define CSH_C_lModeInactive 2

/* Procédures de paramètres réels de la caméra (fn_ChangeCameraRealParameter ; noms d'après cam_shooter.c) */
#define CSH_C_eProcLinearSpeed 572
#define CSH_C_eProcTargetSpeed 573
#define CSH_C_eProcAngleAlpha 578
#define CSH_C_eProcAngularSpeed580 580   /* (rôle inconnu) */
#define CSH_C_eProcAngular583 583        /* (rôle inconnu) */
#define CSH_C_eProcAngular586 586        /* (rôle inconnu) */

#define CSH_C_lDeadZone 25                 /* zone morte des axes des joysticks */
#define CSH_C_xJoyRange 75.0f              /* course utile au-delà de la zone morte */
#define CSH_C_dJoyAngleFactor 0.45
#define CSH_C_xResetDistance 1.0f          /* hTarget à moins de cette distance de la variable [4][1] : réinitialisation */
#define CSH_C_xStrafeHeight (-0.8f)
#define CSH_C_xStrafeHeightFactor 1.2f
#define CSH_C_xAlphaOffset 0.15000000596046448f
#define CSH_C_dMinAngleStep 0.001          /* pas d'angle minimal par ms (supposé) */
#define CSH_C_xAimHeight 1.0f              /* hauteur de la visée au-dessus des persos */
#define CSH_C_xSightDistance 5.0f
#define CSH_C_xViewportMin (-5.0f)
#define CSH_C_xViewportMax 105.0f
#define CSH_C_xIconHidden (-300.0f)
#define CSH_C_xIconAlpha 255.0f
#define CSH_C_xMinSpeed 3.0f
#define CSH_C_dRayHeight 1.5
#define CSH_C_xHorizonFactor 0.699999988079071f
#define CSH_C_xWallMargin 0.6000000238418579f
#define CSH_C_xMinWallDistance 1.2999999523162842f
#define CSH_C_xCloseWallDistance 2.0f
#define CSH_C_dTurnAngle 0.2
#define CSH_C_xTurnAngularSpeed 180.0f
#define CSH_C_xHalfPi 1.5707963705062866f
#define CSH_C_xTurnMinSpeed 6.0f
#define CSH_C_ulAgoParticleAim 50

/* Drapeaux (uwIAFlags / uwDNMFlags) touchés ici */
#define CSH_C_uwIAFlagForceRefAxis 0x4000u
#define CSH_C_uwIAFlag80 0x0080u
#define CSH_C_uwDNMFlag04 0x0004u
#define CSH_C_uwDNMFlag08 0x0008u
#define CSH_C_uwDNMFlag20 0x0020u

#define CSH_M_pDsg(p, k, i) ((p)->a_a_pDsgVar[k][i])
/* Pointeur rangé sur 32 bits dans un paramètre réel (indices 10 et 11 : fn_p_GetViewFinderVMT) */
#define CSH_M_pParamPointer(i) ((void *)(uintptr_t)*(ubiU32 *)&CSH_M_xParam(i))

static void CSH_fn_vSetDNMFlag(ubiS32 lMode, ubiS32 lSet, ubiU16 uwFlag)
{
    tdstCineinfo *p_stCI = CSH_g_p_stCurrentCineInfo;

    CAM_fn_vSetResetInternalFlag(p_stCI, &p_stCI->hCurrent->uwDNMFlags, &p_stCI->hVisibility->uwDNMFlags,
                                 &p_stCI->hWork->uwDNMFlags, lMode, lSet, uwFlag);
}

static void CSH_fn_vSetIAFlag(ubiS32 lMode, ubiS32 lSet, ubiU16 uwFlag)
{
    tdstCineinfo *p_stCI = CSH_g_p_stCurrentCineInfo;

    CAM_fn_vSetResetInternalFlag(p_stCI, &p_stCI->hCurrent->uwIAFlags, &p_stCI->hVisibility->uwIAFlags,
                                 &p_stCI->hWork->uwIAFlags, lMode, lSet, uwFlag);
}

static int CSH_fn_bIsNull(MTH_tdxReal x)
{
    return (R3_FloatBits(x) & 0x7fffffffu) == 0;
}

/* Le comportement en cours de l'intelligence du perso est-il p_stComport ? (fn_ACT_IsInComport en ligne) */
static int CSH_fn_bIsInComport(tdstIntelligence *p_stIntell, tdstComport *p_stComport)
{
    return p_stIntell != NULL ? p_stIntell->p_stCurrentComport == p_stComport : 0;
}

/* Hors de la zone morte ? */
static ubiU8 CSH_fn_bOutOfDeadZone(ubiS32 lAxis)
{
    return lAxis < -CSH_C_lDeadZone || lAxis > CSH_C_lDeadZone;
}

/* Angle voulu d'après un axe de joystick : ±0.45 · ((|axe| − 25) / 75)², du signe opposé à l'axe */
static MTH_tdxReal CSH_fn_xJoyAngle(ubiS32 lAxis)
{
    MTH_tdxReal xT;

    if (lAxis < -CSH_C_lDeadZone) {
        xT = (MTH_tdxReal)(lAxis + CSH_C_lDeadZone) / CSH_C_xJoyRange;
        return (MTH_tdxReal)(CSH_C_dJoyAngleFactor * (xT * xT));
    }
    if (lAxis > CSH_C_lDeadZone) {
        xT = (MTH_tdxReal)(lAxis - CSH_C_lDeadZone) / CSH_C_xJoyRange;
        return (MTH_tdxReal)(CSH_C_dJoyAngleFactor * (-xT * xT));
    }
    return 0.0f;
}

/* Rapproche *p_xAngle de xWanted d'au plus xStep */
static void CSH_fn_vMoveAngle(MTH_tdxReal *p_xAngle, MTH_tdxReal xWanted, MTH_tdxReal xStep)
{
    MTH_tdxReal xCurrent = *p_xAngle;
    MTH_tdxReal xDiff = xCurrent - xWanted;

    if (__builtin_fabsf(xDiff) < xStep)
        *p_xAngle = xWanted;
    else
        *p_xAngle = xCurrent + (xDiff >= 0.0f ? -xStep : xStep);
}

/* Direction horizontale de la caméra : arrière de hTarget à plat, normalisé (relu s'il est nul) */
static void CSH_fn_vFlatBackDirection(CAM_Shooter *p_stShooter)
{
    MTH3D_tdstVector stBack;

    fn_GetPersoNegativeSighting(&stBack, p_stShooter->hTarget);
    stBack.xZ = 0.0f;
    if (CSH_fn_bIsNull(stBack.xX) && CSH_fn_bIsNull(stBack.xY) && CSH_fn_bIsNull(stBack.xZ)) {
        fn_GetPersoNegativeSighting(&stBack, p_stShooter->hTarget);
    } else {
        MTH_tdxReal xInv = 1.0f / (MTH_tdxReal)sqrt(stBack.xZ * stBack.xZ + (stBack.xX * stBack.xX
                                                                            + stBack.xY * stBack.xY));
        p_stShooter->stDirection.xX = xInv * stBack.xX;
        p_stShooter->stDirection.xY = xInv * stBack.xY;
        p_stShooter->stDirection.xZ = xInv * stBack.xZ;
    }
}

/* Norme d'après MTH_M_xSqrOpt (carrés y, x, puis z) */
static MTH_tdxReal CSH_fn_xNormSqrOpt(MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ)
{
    MTH_tdxReal xSum = MTH_M_xSqrOpt(xY);

    xSum = MTH_M_xSqrOpt(xX) + xSum;
    return (MTH_tdxReal)sqrt(MTH_M_xSqrOpt(xZ) + xSum);
}

static int CSH_fn_bRayHit(void)
{
    return !(MTH_M_bEqualZeroOpt(AI_g_stCollideRayNormal.xX) && MTH_M_bEqualZeroOpt(AI_g_stCollideRayNormal.xY)
             && MTH_M_bEqualZeroOpt(AI_g_stCollideRayNormal.xZ));
}

/* Rayon de l'origine vers le décalage : si un obstacle (autre que le matériau du viseur) est plus proche que
 * *p_xDistance, retient sa distance (au point origine + décalage) et le point touché */
static void CSH_fn_vCastWallRay(CAM_Shooter *p_stShooter, MTH3D_tdstVector *p_stOrigin, MTH3D_tdstVector *p_stOffset,
                                MTH3D_tdstVector *p_stBack, MTH_tdxReal *p_xDistance, MTH3D_tdstVector *p_stHit)
{
    MTH3D_tdstVector stDir;
    MTH_tdxReal xDist;

    stDir.xX = p_stOffset->xX - p_stBack->xX;
    stDir.xY = p_stOffset->xY - p_stBack->xY;
    stDir.xZ = p_stOffset->xZ - p_stBack->xZ;
    fn_CollisionRayCast(p_stShooter->hCamera, p_stOrigin, &stDir, 0);
    if (!CSH_fn_bRayHit())
        return;
    if (p_stShooter->lViewFinderVMT != 0
        && AI_g_ulCollideRayResultA == ((ubiU32 *)(uintptr_t)p_stShooter->lViewFinderVMT)[1])
        return;
    xDist = CSH_fn_xNormSqrOpt((AI_g_stCollideRayNormal.xX - p_stOffset->xX) - p_stOrigin->xX,
                               (AI_g_stCollideRayNormal.xY - p_stOffset->xY) - p_stOrigin->xY,
                               (AI_g_stCollideRayNormal.xZ - p_stOffset->xZ) - p_stOrigin->xZ);
    if (xDist < *p_xDistance) {
        *p_xDistance = xDist;
        R3_CopyWord(&p_stHit->xX, &AI_g_stCollideRayNormal.xX);
        R3_CopyWord(&p_stHit->xY, &AI_g_stCollideRayNormal.xY);
        R3_CopyWord(&p_stHit->xZ, &AI_g_stCollideRayNormal.xZ);
    }
}

/* 0x819d0 — mode « visée latérale bloquée » : la caméra reste derrière hTarget (ou dans l'axe du perso visé),
 * les axes du second joystick la décalent en angle ; viseur à l'écran ; distance réduite contre les murs et
 * vitesse ralentie dans les virages. Rend 2 si le mode n'est pas actif (variable de conception [3][0]). */
ubiS32 fn_StrafeLockMode(CAM_Shooter *p_stShooter)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    MTH3D_tdstVector stTarget, stOffset, stSight, stHorizon, stOrigin, stBack, stHit;
    MTH_tdxReal xDistance;
    ubiS32 lJoy2X;
    ubiU8 bAimed;
    tdstIntelligence *p_stIntell;

    fn_GetPersoSighting(&p_stShooter->stShiftDirection, p_stShooter->hCamera);
    if (*(ubiS8 *)CSH_M_pDsg(p_stShooter, 3, 0) == 0)
        return CSH_C_lModeInactive;

    /* réinitialisation demandée (variable [3][3]) quand hTarget est arrivé à la position [4][1] */
    if (*(ubiS8 *)CSH_M_pDsg(p_stShooter, 3, 3) != 0) {
        MTH3D_tdstVector *p_stPos = p_stShooter->p_stTargetPosition;
        MTH3D_tdstVector *p_stWanted = (MTH3D_tdstVector *)CSH_M_pDsg(p_stShooter, 4, 1);

        if (CSH_fn_xNormSqrOpt(p_stPos->xX - p_stWanted->xX, p_stPos->xY - p_stWanted->xY,
                               p_stPos->xZ - p_stWanted->xZ) < CSH_C_xResetDistance) {
            CAM_fn_vInitCompleteCineinfo(CSH_g_p_stCurrentCineInfo);
            fn_ChangeTargetPerso(CSH_g_p_stCurrentCineInfo, p_stShooter->hTarget);
            switch (p_stShooter->ucMode) {
            case CSH_C_ucModeMario:
                fn_InitMarioMode(p_stShooter);
                break;
            case CSH_C_ucModeBack:
                fn_InitBackMode(p_stShooter);
                break;
            case CSH_C_ucModeStrafeLock:
                fn_InitStrafeLockMode(p_stShooter);
                break;
            default:
                break;
            }
            fn_GetPersoNegativeSighting(&p_stShooter->stDirection, p_stShooter->hTarget);
            fn_ForceRefAxis(CSH_g_p_stCurrentCineInfo, 0, 1, &p_stShooter->stDirection, &CSH_g_stUpAxis);
            p_stShooter->lUnknown268 = 0;
            *(ubiS8 *)CSH_M_pDsg(p_stShooter, 3, 3) = 0;
        }
    }

    p_stShooter->xDistance = CSH_M_xParam(0);
    p_stShooter->xHeight = CSH_C_xStrafeHeight;
    p_stShooter->xHeightFactor = CSH_C_xStrafeHeightFactor;
    p_stShooter->xSpeed = CSH_M_xParam(1);
    p_stShooter->xSpeed2 = CSH_M_xParam(1);

    /* axes des joysticks (variables de conception [0][0…3]) */
    CSH_g_lJoyX = *(ubiS32 *)CSH_M_pDsg(p_stShooter, 0, 0);
    CSH_g_lJoyY = *(ubiS32 *)CSH_M_pDsg(p_stShooter, 0, 1);
    lJoy2X = p_stShooter->a_ulFlags228[CSH_C_lFlag11] != 0 ? 0 : *(ubiS32 *)CSH_M_pDsg(p_stShooter, 0, 2);
    CSH_g_lJoy2X = lJoy2X;
    CSH_g_lJoy2Y = *(ubiS32 *)CSH_M_pDsg(p_stShooter, 0, 3);
    CSH_g_bJoyXActive = CSH_fn_bOutOfDeadZone(CSH_g_lJoyX);
    CSH_g_bJoyYActive = CSH_fn_bOutOfDeadZone(CSH_g_lJoyY);
    if (p_stShooter->lUnknown220 != 0) {
        CSH_g_bJoy2XActive = lJoy2X != 0;
        CSH_g_bJoy2YActive = CSH_g_lJoy2Y != 0;
    } else {
        CSH_g_bJoy2XActive = CSH_fn_bOutOfDeadZone(lJoy2X);
        CSH_g_bJoy2YActive = CSH_fn_bOutOfDeadZone(CSH_g_lJoy2Y);
    }

    /* direction de la caméra : du perso visé (variable [2][0], si [3][1]) vers hTarget, angle alpha d'après sa
     * hauteur ; sinon arrière de hTarget */
    if (*(ubiS8 *)CSH_M_pDsg(p_stShooter, 3, 1) != 0) {
        p_stShooter->hAimedPerso = *(HIE_tdstSuperObject **)CSH_M_pDsg(p_stShooter, 2, 0);
        if (fn_bIsValidObject(p_stShooter->hAimedPerso) != 0) {
            MTH3D_tdstVector *p_stAimed =
                (MTH3D_tdstVector *)&((MAT_tdstTransformation *)p_stShooter->hAimedPerso->hGlobalMatrix)
                    ->stTransformMatrix.stCol_3;
            MTH3D_tdstVector *p_stPos = p_stShooter->p_stTargetPosition;
            MTH3D_tdstVector stToTarget, stFlat;
            MTH_tdxReal xAngle, xSign;

            stToTarget.xY = p_stPos->xY - p_stAimed->xY;
            stToTarget.xZ = p_stPos->xZ - p_stAimed->xZ;
            stToTarget.xX = p_stPos->xX - p_stAimed->xX;
            stFlat.xX = stToTarget.xX;
            stFlat.xY = stToTarget.xY;
            stFlat.xZ = 0.0f;
            xAngle = fn_xAngleVectorVertical(&stToTarget, &stFlat);
            xSign = CSH_fn_bIsNull(stToTarget.xZ)
                        ? 0.0f
                        : R3_BitsFloat((R3_FloatBits(stToTarget.xZ) & 0x80000000u) | 0x3f800000u);
            fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcAngleAlpha, 0, 1,
                                         CSH_C_xAlphaOffset + xSign * __builtin_fabsf(xAngle));
            CSH_fn_vFlatBackDirection(p_stShooter);
        } else {
            CSH_fn_vFlatBackDirection(p_stShooter);
            fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcAngleAlpha, 0, 1, CSH_C_xAlphaOffset);
        }
    } else {
        p_stShooter->hAimedPerso = NULL;
        CSH_fn_vFlatBackDirection(p_stShooter);
        fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcAngleAlpha, 0, 1, CSH_C_xAlphaOffset);
    }

    /* axes de référence imposés : direction et verticale */
    {
        tdstCineinfo *p_stCI = CSH_g_p_stCurrentCineInfo;

        R3_CopyWord(&p_stCI->stForceRefAxisY.xX, &p_stShooter->stDirection.xX);
        R3_CopyWord(&p_stCI->stForceRefAxisY.xY, &p_stShooter->stDirection.xY);
        R3_CopyWord(&p_stCI->stForceRefAxisY.xZ, &p_stShooter->stDirection.xZ);
        R3_CopyWord(&p_stCI->stForceRefAxisZ.xX, &CSH_g_stUpAxis.xX);
        R3_CopyWord(&p_stCI->stForceRefAxisZ.xY, &CSH_g_stUpAxis.xY);
        R3_CopyWord(&p_stCI->stForceRefAxisZ.xZ, &CSH_g_stUpAxis.xZ);
    }
    CSH_fn_vSetIAFlag(0, 1, CSH_C_uwIAFlagForceRefAxis);

    /* décalages d'angle par le second joystick, d'un pas borné par la vitesse (variable [1][0]) */
    if (CSH_g_lGCubeVersion == 0) {
        MTH_tdxReal *p_xSpeed = (MTH_tdxReal *)CSH_M_pDsg(p_stShooter, 1, 0);
        MTH_tdxReal xStep;

        if (p_xSpeed != NULL) {
            xStep = *p_xSpeed * (MTH_tdxReal)p_stEngine->ulUsefulDeltaTime;
            if (0.0f == xStep)
                xStep = (MTH_tdxReal)(CSH_C_dMinAngleStep * (MTH_tdxReal)p_stEngine->ulUsefulDeltaTime);
        } else {
            xStep = (MTH_tdxReal)(CSH_C_dMinAngleStep * (MTH_tdxReal)p_stEngine->ulUsefulDeltaTime);
        }
        {
            MTH_tdxReal xWantedV = CSH_fn_xJoyAngle(CSH_g_lJoy2Y);
            MTH_tdxReal xWantedH = CSH_fn_xJoyAngle(CSH_g_lJoy2X);

            CSH_fn_vMoveAngle(&p_stShooter->xAngleOffsetH, xWantedH, xStep);
            CSH_fn_vMoveAngle(&p_stShooter->xAngleOffsetV, xWantedV, xStep);
        }
    }

    /* point visé : au-dessus de hTarget ; position de la caméra (viseur) dans l'axe du perso visé ou devant
     * hTarget, tournée des décalages d'angle */
    R3_CopyWord(&stTarget.xX, &p_stShooter->p_stTargetPosition->xX);
    R3_CopyWord(&stTarget.xY, &p_stShooter->p_stTargetPosition->xY);
    R3_CopyWord(&stTarget.xZ, &p_stShooter->p_stTargetPosition->xZ);
    stTarget.xZ = stTarget.xZ + CSH_C_xAimHeight;
    bAimed = *(ubiS8 *)CSH_M_pDsg(p_stShooter, 3, 1) != 0;
    if (bAimed) {
        p_stShooter->hAimedPerso = *(HIE_tdstSuperObject **)CSH_M_pDsg(p_stShooter, 2, 0);
        if (fn_bIsValidObject(p_stShooter->hAimedPerso) != 0) {
            MTH3D_tdstVector stAimed;
            MTH_tdxReal xFlatDistance;

            AGO_vAddParticle(CSH_C_ulAgoParticleAim, (MTH3D_tdstVector *)&CSH_M_xParam(18),
                             (MTH3D_tdstVector *)&CSH_M_xParam(21), CSH_M_pParamPointer(10), 0.0f);
            R3_CopyWord(&stAimed.xX, &MAT_fn_p_stGetTranslation_Handle(p_stShooter->hAimedPerso->hGlobalMatrix)->xX);
            R3_CopyWord(&stAimed.xY, &MAT_fn_p_stGetTranslation_Handle(p_stShooter->hAimedPerso->hGlobalMatrix)->xY);
            R3_CopyWord(&stAimed.xZ, &MAT_fn_p_stGetTranslation_Handle(p_stShooter->hAimedPerso->hGlobalMatrix)->xZ);
            stOffset.xX = stAimed.xX - stTarget.xX;
            stAimed.xZ = stAimed.xZ + CSH_C_xAimHeight;
            /* distance à plat (la composante verticale est remplacée par 0) */
            xFlatDistance = CSH_fn_xNormSqrOpt(stOffset.xX, stAimed.xY - stTarget.xY, 0.0f);
            fn_GetPersoSighting(&stSight, p_stShooter->hTarget);
            stOffset.xX = xFlatDistance * stSight.xX;
            stOffset.xY = xFlatDistance * stSight.xY;
            stOffset.xZ = stAimed.xZ - stTarget.xZ;
        } else {
            AGO_vAddParticle(CSH_C_ulAgoParticleAim, (MTH3D_tdstVector *)&CSH_M_xParam(12),
                             (MTH3D_tdstVector *)&CSH_M_xParam(15), CSH_M_pParamPointer(10), 0.0f);
            goto L_Viewport;
        }
    } else {
        AGO_vAddParticle(CSH_C_ulAgoParticleAim, (MTH3D_tdstVector *)&CSH_M_xParam(12),
                         (MTH3D_tdstVector *)&CSH_M_xParam(15), CSH_M_pParamPointer(10), 0.0f);
        fn_GetPersoSighting(&stOffset, p_stShooter->hTarget);
    }
    if (p_stShooter->xAngleOffsetH != 0.0f)
        fn_RotateVectorByAngle(&stOffset, p_stShooter->xAngleOffsetH, &CSH_g_stUpAxis);
    if (p_stShooter->xAngleOffsetV != 0.0f) {
        fn_GetPersoHorizon(&stHorizon, p_stShooter->hCamera);
        fn_RotateVectorByAngle(&stOffset, p_stShooter->xAngleOffsetV, &stHorizon);
    }
    if (!bAimed) {
        stOffset.xX = stOffset.xX * CSH_C_xSightDistance;
        stOffset.xY = CSH_C_xSightDistance * stOffset.xY;
        stOffset.xZ = CSH_C_xSightDistance * stOffset.xZ;
    }
    p_stShooter->stCameraPosition.xX = stTarget.xX + stOffset.xX;
    p_stShooter->stCameraPosition.xY = stTarget.xY + stOffset.xY;
    p_stShooter->stCameraPosition.xZ = stTarget.xZ + stOffset.xZ;

L_Viewport:
    /* viseur : position à l'écran ; hors de l'écran (ou derrière), icône cachée et visée de hTarget */
    fn_vGetViewportCoordAntibug(&p_stShooter->stViewportCoord, &p_stShooter->stCameraPosition,
                                (GLD_tdstViewportAttributes_ *)p_stShooter->p_stViewport);
    if (p_stShooter->stViewportCoord.xX < CSH_C_xViewportMin || p_stShooter->stViewportCoord.xX > CSH_C_xViewportMax
        || p_stShooter->stViewportCoord.xY < 0.0f) {
        p_stShooter->stViewportCoord.xX = CSH_C_xIconHidden;
        p_stShooter->stViewportCoord.xY = CSH_C_xIconHidden;
        p_stShooter->stViewportCoord.xZ = 0.0f;
        fn_GetPersoSighting((MTH3D_tdstVector *)CSH_M_pDsg(p_stShooter, 4, 0), p_stShooter->hTarget);
    } else {
        MTH_tdxReal xDX, xDY, xDZ, xInv;

        xDY = p_stShooter->stCameraPosition.xY - stTarget.xY;
        xDZ = p_stShooter->stCameraPosition.xZ - stTarget.xZ;
        xDX = p_stShooter->stCameraPosition.xX - stTarget.xX;
        xInv = 1.0f / CSH_fn_xNormSqrOpt(xDX, xDY, xDZ);
        ((MTH3D_tdstVector *)CSH_M_pDsg(p_stShooter, 4, 0))->xX = xInv * xDX;
        ((MTH3D_tdstVector *)CSH_M_pDsg(p_stShooter, 4, 0))->xY = xInv * xDY;
        ((MTH3D_tdstVector *)CSH_M_pDsg(p_stShooter, 4, 0))->xZ = xInv * xDZ;
    }
    {
        float a_xMin[3], a_xMax[3];   /* coins de l'icône du viseur (seuls x et y servent) */

        a_xMax[0] = p_stShooter->stViewportCoord.xX;
        a_xMax[1] = p_stShooter->stViewportCoord.xY;
        a_xMax[2] = p_stShooter->stViewportCoord.xZ;
        a_xMin[2] = 0.0f;
        a_xMax[0] = a_xMax[0] + p_stShooter->xUnknown2a4;
        a_xMin[0] = p_stShooter->stViewportCoord.xX - p_stShooter->xUnknown2a4;
        a_xMax[1] = a_xMax[1] + p_stShooter->xUnknown2a8;
        a_xMin[1] = p_stShooter->stViewportCoord.xY - p_stShooter->xUnknown2a8;
        AGO_vSetIcon(p_stShooter->lUnknown27c, p_stShooter->lUnknown278, a_xMin, a_xMax, CSH_C_xIconAlpha,
                     CSH_M_pParamPointer(11));
    }

    /* hors des deux comportements (variables 0x1fc, 0x20c), vitesse réduite quand theta est sous la distance */
    p_stShooter->xUnknown1c8 = CSH_g_p_stCurrentCineInfo->hCurrent->xAngleTheta;
    p_stIntell = AI_M_p_stMind(p_stShooter->hTarget)->p_stIntelligence;
    if (!CSH_fn_bIsInComport(p_stIntell, p_stShooter->hComport1fc)
        && !CSH_fn_bIsInComport(p_stIntell, p_stShooter->hComport20c)
        && p_stShooter->xUnknown1c8 < p_stShooter->xDistance) {
        MTH_tdxReal xLimit = R3_FMA(p_stShooter->xSpeed - CSH_C_xMinSpeed,
                                    (p_stShooter->xUnknown1c8 - p_stShooter->xHeight)
                                        / (p_stShooter->xDistance - p_stShooter->xHeight),
                                    CSH_C_xMinSpeed);

        if (p_stShooter->xSpeed2 > xLimit)
            p_stShooter->xSpeed2 = xLimit;
    }

    /* murs : rayons de part et d'autre de l'horizon de la caméra ; distance limitée au mur le plus proche */
    fn_GetPersoSighting(&stSight, p_stShooter->hTarget);
    p_stShooter->xShiftAngle = fn_xAngleVectorXOY(&p_stShooter->stShiftDirection, &stSight);
    xDistance = p_stShooter->xSpeed2;
    stBack.xX = xDistance * p_stShooter->stShiftDirection.xX;
    stBack.xY = xDistance * p_stShooter->stShiftDirection.xY;
    stBack.xZ = xDistance * p_stShooter->stShiftDirection.xZ;
    stHit.xX = 0.0f;
    stHit.xY = 0.0f;
    stHit.xZ = 0.0f;
    stOrigin.xX = p_stShooter->p_stTargetPosition->xX;
    stOrigin.xY = p_stShooter->p_stTargetPosition->xY;
    stOrigin.xZ = (MTH_tdxReal)(CSH_C_dRayHeight + p_stShooter->p_stTargetPosition->xZ);
    fn_GetPersoHorizon(&stHorizon, p_stShooter->hCamera);
    stHorizon.xX = stHorizon.xX * CSH_C_xHorizonFactor;
    stHorizon.xY = CSH_C_xHorizonFactor * stHorizon.xY;
    stHorizon.xZ = CSH_C_xHorizonFactor * stHorizon.xZ;
    CSH_fn_vCastWallRay(p_stShooter, &stOrigin, &stHorizon, &stBack, &xDistance, &stHit);
    stHorizon.xX = -stHorizon.xX;
    stHorizon.xY = -stHorizon.xY;
    stHorizon.xZ = -stHorizon.xZ;
    CSH_fn_vCastWallRay(p_stShooter, &stOrigin, &stHorizon, &stBack, &xDistance, &stHit);
    if (!(MTH_M_bEqualZeroOpt(stHit.xX) && MTH_M_bEqualZeroOpt(stHit.xY) && MTH_M_bEqualZeroOpt(stHit.xZ))) {
        xDistance = xDistance - CSH_C_xWallMargin;
        if (xDistance < CSH_C_xMinWallDistance)
            xDistance = CSH_C_xMinWallDistance;
        p_stShooter->xSpeed2 = xDistance;
        if (xDistance < CSH_C_xCloseWallDistance) {
            CSH_fn_vSetDNMFlag(1, 1, CSH_C_uwDNMFlag04);
            CSH_fn_vSetDNMFlag(1, 1, CSH_C_uwDNMFlag20);
        }
    }

    /* virage : hTarget ne regarde plus dans l'axe de la caméra (hors des deux comportements) */
    fn_GetPersoSighting(&stSight, p_stShooter->hTarget);
    p_stShooter->xShiftAngle = fn_xAngleVectorXOY(&p_stShooter->stShiftDirection, &stSight);
    if (__builtin_fabsf(p_stShooter->xShiftAngle) > CSH_C_dTurnAngle) {
        p_stIntell = AI_M_p_stMind(p_stShooter->hTarget)->p_stIntelligence;
        if (!CSH_fn_bIsInComport(p_stIntell, p_stShooter->hComport20c)
            && !CSH_fn_bIsInComport(p_stIntell, p_stShooter->hComport1fc)) {
            p_stShooter->a_ulFlags228[CSH_C_lFlag9] = 1;
            p_stShooter->xUnknown260 = p_stShooter->xSpeed2;
        }
    }
    if (p_stShooter->a_ulFlags228[CSH_C_lFlag9] != 0) {
        MTH_tdxReal xAbsAngle, xLimit;

        fn_GetPersoNegativeSighting(&p_stShooter->stDirection, p_stShooter->hTarget);
        xAbsAngle = __builtin_fabsf(p_stShooter->xShiftAngle);
        fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcAngular583, 1, 1, CSH_C_xTurnAngularSpeed);
        fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcAngularSpeed580, 1, 1,
                                     CSH_C_xTurnAngularSpeed);
        fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcAngular586, 1, 1, CSH_C_xTurnAngularSpeed);
        CSH_fn_vSetIAFlag(1, 1, CSH_C_uwIAFlag80);
        CSH_fn_vSetDNMFlag(0, 1, CSH_C_uwDNMFlag08);
        if (xAbsAngle > CSH_C_xHalfPi) {
            xLimit = R3_FMA((xAbsAngle - CSH_C_xHalfPi) / CSH_C_xHalfPi, p_stShooter->xUnknown260 - CSH_C_xTurnMinSpeed,
                            CSH_C_xTurnMinSpeed);
            if (p_stShooter->xSpeed2 > xLimit)
                p_stShooter->xSpeed2 = xLimit;
        } else if (xAbsAngle > CSH_C_dTurnAngle) {
            xLimit = R3_FMA((xAbsAngle - CSH_C_xHalfPi) / CSH_C_xHalfPi, p_stShooter->xSpeed - CSH_C_xTurnMinSpeed,
                            CSH_C_xTurnMinSpeed);
            if (p_stShooter->xSpeed2 > xLimit)
                p_stShooter->xSpeed2 = xLimit;
        } else {
            p_stShooter->a_ulFlags228[CSH_C_lFlag9] = 0;
        }
    }
    fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcLinearSpeed, 0, 1, p_stShooter->xSpeed2);
    fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcTargetSpeed, 0, 1, p_stShooter->xSpeed2);
    return CSH_C_lModeDone;
}
