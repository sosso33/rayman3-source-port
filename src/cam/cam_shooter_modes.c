/*
 * cam_shooter_modes.c — modes de la caméra « shooter » (CAM_Shooter : src/ai_interp/cam_shooter.h) appelés à chaque
 * trame par les procédures fn_p_…Mode : visée latérale bloquée (fn_StrafeLockMode), dos (fn_BackMode), Mario
 * (fn_MarioMode).
 * Globales : src/cam/globals.tsv.
 *
 * EN: cam_shooter_modes.c — modes of the "shooter" camera (CAM_Shooter: src/ai_interp/cam_shooter.h) called
 * each frame by the fn_p_…Mode procedures: strafe lock (fn_StrafeLockMode), back (fn_BackMode), Mario
 * (fn_MarioMode).
 * Globals: src/cam/globals.tsv.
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
extern MTH3D_tdstVector AI_g_stCollideRayNormal;   /* point touché par fn_CollisionRayCast (nul : rien)
                                                    * EN: point hit by fn_CollisionRayCast (null: nothing) */
extern void *AI_g_ulCollideRayResultA;             /* matériau touché (supposé) | EN: hit material (assumed) */
extern ubiS32 CSH_g_lJoyX, CSH_g_lJoyY, CSH_g_lJoy2X, CSH_g_lJoy2Y;
extern ubiS32 CSH_g_bJoyXActive, CSH_g_bJoyYActive, CSH_g_bJoy2XActive, CSH_g_bJoy2YActive;

/* Résultats des modes | EN: Results of the modes */
#define CSH_C_lModeDone 0
#define CSH_C_lModeInactive 2

/* Procédures de paramètres de la caméra (fn_ChangeCameraRealParameter : 572 + rang du champ réel de
 * tdstInternalStructurCineinfo, src/cam/cam.c ; fn_ChangeCameraVectorParameter : 570 et 571)
 * EN: Camera parameter procedures (fn_ChangeCameraRealParameter: 572 + rank of the float field of
 * tdstInternalStructurCineinfo, src/cam/cam.c; fn_ChangeCameraVectorParameter: 570 and 571) */
#define CSH_C_eProcShiftTarget 570
#define CSH_C_eProcShiftPos 571
#define CSH_C_eProcDistMin 572
#define CSH_C_eProcDistMax 573
#define CSH_C_eProcAlpha 576
#define CSH_C_eProcShiftAlpha 577
#define CSH_C_eProcTheta 578
#define CSH_C_eProcLinSpeed 580
#define CSH_C_eProcAngSpeed 583
#define CSH_C_eProcTgtSpeed 586

#define CSH_C_lDeadZone 25                 /* zone morte des axes des joysticks | EN: dead zone of the stick axes */
#define CSH_C_xJoyRange 75.0f              /* course utile au-delà de la zone morte
                                            * EN: useful range beyond the dead zone */
#define CSH_C_dJoyAngleFactor 0.45
#define CSH_C_xResetDistance 1.0f          /* hTarget à moins de cette distance de la variable [4][1] : réinitialisation
                                            * EN: hTarget less than this distance from variable [4][1]:
                                            * reinitialization */
#define CSH_C_xStrafeHeight (-0.8f)
#define CSH_C_xStrafeHeightFactor 1.2f
#define CSH_C_xThetaOffset 0.15000000596046448f
#define CSH_C_dMinAngleStep 0.001          /* pas d'angle minimal par ms (supposé)
                                            * EN: minimum angle step per ms (assumed) */
#define CSH_C_xAimHeight 1.0f              /* hauteur de la visée au-dessus des persos
                                            * EN: height of the aim above the characters */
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

/* Drapeaux (uwIAFlags / uwDNMFlags) touchés ici | EN: Flags (uwIAFlags / uwDNMFlags) touched here */
#define CSH_C_uwIAFlagForceRefAxis 0x4000u
#define CSH_C_uwIAFlag80 0x0080u
#define CSH_C_uwDNMFlag04 0x0004u
#define CSH_C_uwDNMFlag08 0x0008u
#define CSH_C_uwDNMFlag20 0x0020u

#define CSH_M_pDsg(p, k, i) ((p)->a_a_pDsgVar[k][i])
/* Pointeur rangé sur 32 bits dans un paramètre réel (indices 10 et 11 : fn_p_GetViewFinderVMT)
 * EN: Pointer stored on 32 bits in a float parameter (indices 10 and 11: fn_p_GetViewFinderVMT) */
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

/* Le comportement en cours de l'intelligence du perso est-il p_stComport ? (fn_ACT_IsInComport en ligne)
 * EN: Is the current behavior of the character's intelligence p_stComport? (fn_ACT_IsInComport inline) */
static int CSH_fn_bIsInComport(tdstIntelligence *p_stIntell, tdstComport *p_stComport)
{
    return p_stIntell != NULL ? p_stIntell->p_stCurrentComport == p_stComport : 0;
}

/* Hors de la zone morte ? | EN: Outside the dead zone? */
static ubiU8 CSH_fn_bOutOfDeadZone(ubiS32 lAxis)
{
    return lAxis < -CSH_C_lDeadZone || lAxis > CSH_C_lDeadZone;
}

/* Angle voulu d'après un axe de joystick : ±0.45 · ((|axe| − 25) / 75)², du signe opposé à l'axe
 * EN: Wanted angle from a stick axis: ±0.45 · ((|axis| − 25) / 75)², with the opposite sign to the axis */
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

/* Rapproche *p_xAngle de xWanted d'au plus xStep | EN: Brings *p_xAngle closer to xWanted by at most xStep */
static void CSH_fn_vMoveAngle(MTH_tdxReal *p_xAngle, MTH_tdxReal xWanted, MTH_tdxReal xStep)
{
    MTH_tdxReal xCurrent = *p_xAngle;
    MTH_tdxReal xDiff = xCurrent - xWanted;

    if (__builtin_fabsf(xDiff) < xStep)
        *p_xAngle = xWanted;
    else
        *p_xAngle = xCurrent + (xDiff >= 0.0f ? -xStep : xStep);
}

/* Direction horizontale de la caméra : arrière de hTarget à plat, normalisé (relu s'il est nul)
 * EN: Horizontal direction of the camera: back of hTarget flattened, normalized (re-read if it is null) */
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

/* Norme d'après MTH_M_xSqrOpt (carrés y, x, puis z) | EN: Magnitude per MTH_M_xSqrOpt (squares y, x, then z) */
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
 * *p_xDistance, retient sa distance (au point origine + décalage) et le point touché
 * EN: Ray from the origin toward the offset: if an obstacle (other than the viewfinder material) is closer than
 * *p_xDistance, retains its distance (to point origin + offset) and the hit point */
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
    if (p_stShooter->p_vViewFinderVMT != NULL
        && AI_g_ulCollideRayResultA == ((void **)p_stShooter->p_vViewFinderVMT)[1])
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
 * vitesse ralentie dans les virages. Rend 2 si le mode n'est pas actif (variable de conception [3][0]).
 * EN: "strafe lock" mode: the camera stays behind hTarget (or in line with the aimed character), the second
 * stick's axes offset it in angle; viewfinder on screen; distance reduced against walls and speed slowed in
 * turns. Returns 2 if the mode is not active (design variable [3][0]). */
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

    /* réinitialisation demandée (variable [3][3]) quand hTarget est arrivé à la position [4][1]
     * EN: reinitialization requested (variable [3][3]) when hTarget has arrived at position [4][1] */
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
            p_stShooter->lLastInputTime = 0;
            *(ubiS8 *)CSH_M_pDsg(p_stShooter, 3, 3) = 0;
        }
    }

    p_stShooter->xDefaultTheta = CSH_M_xParam(0);
    p_stShooter->xMinTheta = CSH_C_xStrafeHeight;
    p_stShooter->xMaxTheta = CSH_C_xStrafeHeightFactor;
    p_stShooter->xWantedDistance = CSH_M_xParam(1);
    p_stShooter->xRetainedDistance = CSH_M_xParam(1);

    /* axes des joysticks (variables de conception [0][0…3]) | EN: stick axes (design variables [0][0…3]) */
    CSH_g_lJoyX = *(ubiS32 *)CSH_M_pDsg(p_stShooter, 0, 0);
    CSH_g_lJoyY = *(ubiS32 *)CSH_M_pDsg(p_stShooter, 0, 1);
    lJoy2X = p_stShooter->a_ulFlags228[CSH_C_lFlag11] != 0 ? 0 : *(ubiS32 *)CSH_M_pDsg(p_stShooter, 0, 2);
    CSH_g_lJoy2X = lJoy2X;
    CSH_g_lJoy2Y = *(ubiS32 *)CSH_M_pDsg(p_stShooter, 0, 3);
    CSH_g_bJoyXActive = CSH_fn_bOutOfDeadZone(CSH_g_lJoyX);
    CSH_g_bJoyYActive = CSH_fn_bOutOfDeadZone(CSH_g_lJoyY);
    if (p_stShooter->bCurvedJoystick != 0) {
        CSH_g_bJoy2XActive = lJoy2X != 0;
        CSH_g_bJoy2YActive = CSH_g_lJoy2Y != 0;
    } else {
        CSH_g_bJoy2XActive = CSH_fn_bOutOfDeadZone(lJoy2X);
        CSH_g_bJoy2YActive = CSH_fn_bOutOfDeadZone(CSH_g_lJoy2Y);
    }

    /* direction de la caméra : du perso visé (variable [2][0], si [3][1]) vers hTarget, angle thêta d'après sa
     * hauteur ; sinon arrière de hTarget
     * EN: camera direction: from the aimed character (variable [2][0], if [3][1]) toward hTarget, theta angle
     * according to its height; otherwise back of hTarget */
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
            fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcTheta, 0, 1,
                                         CSH_C_xThetaOffset + xSign * __builtin_fabsf(xAngle));
            CSH_fn_vFlatBackDirection(p_stShooter);
        } else {
            CSH_fn_vFlatBackDirection(p_stShooter);
            fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcTheta, 0, 1, CSH_C_xThetaOffset);
        }
    } else {
        p_stShooter->hAimedPerso = NULL;
        CSH_fn_vFlatBackDirection(p_stShooter);
        fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcTheta, 0, 1, CSH_C_xThetaOffset);
    }

    /* axes de référence imposés : direction et verticale | EN: forced reference axes: direction and vertical */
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

    /* décalages d'angle par le second joystick, d'un pas borné par la vitesse (variable [1][0])
     * EN: angle offsets from the second stick, by a step bounded by the speed (variable [1][0]) */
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
     * hTarget, tournée des décalages d'angle
     * EN: aimed point: above hTarget; camera position (crosshair) along the axis of the aimed character or in front
     * of
     * hTarget, rotated by the angle offsets */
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
            /* distance à plat (la composante verticale est remplacée par 0)
             * EN: horizontal distance (the vertical component is replaced by 0) */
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
    /* viseur : position à l'écran ; hors de l'écran (ou derrière), icône cachée et visée de hTarget
     * EN: crosshair: screen position; off screen (or behind), icon hidden and hTarget's aim */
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
        float a_xMin[3], a_xMax[3];   /* coins de l'icône du viseur (seuls x et y servent)
                                       * EN: crosshair icon corners (only x and y are used) */

        a_xMax[0] = p_stShooter->stViewportCoord.xX;
        a_xMax[1] = p_stShooter->stViewportCoord.xY;
        a_xMax[2] = p_stShooter->stViewportCoord.xZ;
        a_xMin[2] = 0.0f;
        a_xMax[0] = a_xMax[0] + p_stShooter->xIconHalfWidth;
        a_xMin[0] = p_stShooter->stViewportCoord.xX - p_stShooter->xIconHalfWidth;
        a_xMax[1] = a_xMax[1] + p_stShooter->xIconHalfHeight;
        a_xMin[1] = p_stShooter->stViewportCoord.xY - p_stShooter->xIconHalfHeight;
        AGO_vSetIcon(p_stShooter->lIconViewport, p_stShooter->lIconIndex, a_xMin, a_xMax, CSH_C_xIconAlpha,
                     CSH_M_pParamPointer(11));
    }

    /* hors des deux comportements (variables 0x1fc, 0x20c), distance réduite quand thêta est sous le thêta par
     * défaut (xDefaultTheta)
     * EN: outside the two behaviors (variables 0x1fc, 0x20c), distance reduced when theta is below the default
     * theta (xDefaultTheta) */
    p_stShooter->xTheta = CSH_g_p_stCurrentCineInfo->hCurrent->xAngleTheta;
    p_stIntell = AI_M_p_stMind(p_stShooter->hTarget)->p_stIntelligence;
    if (!CSH_fn_bIsInComport(p_stIntell, p_stShooter->hComport1fc)
        && !CSH_fn_bIsInComport(p_stIntell, p_stShooter->hComport20c)
        && p_stShooter->xTheta < p_stShooter->xDefaultTheta) {
        MTH_tdxReal xLimit = R3_FMA(p_stShooter->xWantedDistance - CSH_C_xMinSpeed,
                                    (p_stShooter->xTheta - p_stShooter->xMinTheta)
                                        / (p_stShooter->xDefaultTheta - p_stShooter->xMinTheta),
                                    CSH_C_xMinSpeed);

        if (p_stShooter->xRetainedDistance > xLimit)
            p_stShooter->xRetainedDistance = xLimit;
    }

    /* murs : rayons de part et d'autre de l'horizon de la caméra ; distance limitée au mur le plus proche
     * EN: walls: rays on either side of the camera's horizon; distance limited to the nearest wall */
    fn_GetPersoSighting(&stSight, p_stShooter->hTarget);
    p_stShooter->xShiftAngle = fn_xAngleVectorXOY(&p_stShooter->stShiftDirection, &stSight);
    xDistance = p_stShooter->xRetainedDistance;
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
        p_stShooter->xRetainedDistance = xDistance;
        if (xDistance < CSH_C_xCloseWallDistance) {
            CSH_fn_vSetDNMFlag(1, 1, CSH_C_uwDNMFlag04);
            CSH_fn_vSetDNMFlag(1, 1, CSH_C_uwDNMFlag20);
        }
    }

    /* virage : hTarget ne regarde plus dans l'axe de la caméra (hors des deux comportements)
     * EN: turn: hTarget no longer looks along the camera axis (outside the two behaviors) */
    fn_GetPersoSighting(&stSight, p_stShooter->hTarget);
    p_stShooter->xShiftAngle = fn_xAngleVectorXOY(&p_stShooter->stShiftDirection, &stSight);
    if (__builtin_fabsf(p_stShooter->xShiftAngle) > CSH_C_dTurnAngle) {
        p_stIntell = AI_M_p_stMind(p_stShooter->hTarget)->p_stIntelligence;
        if (!CSH_fn_bIsInComport(p_stIntell, p_stShooter->hComport20c)
            && !CSH_fn_bIsInComport(p_stIntell, p_stShooter->hComport1fc)) {
            p_stShooter->a_ulFlags228[CSH_C_lFlag9] = 1;
            p_stShooter->xTurnStartDistance = p_stShooter->xRetainedDistance;
        }
    }
    if (p_stShooter->a_ulFlags228[CSH_C_lFlag9] != 0) {
        MTH_tdxReal xAbsAngle, xLimit;

        fn_GetPersoNegativeSighting(&p_stShooter->stDirection, p_stShooter->hTarget);
        xAbsAngle = __builtin_fabsf(p_stShooter->xShiftAngle);
        fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcAngSpeed, 1, 1, CSH_C_xTurnAngularSpeed);
        fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcLinSpeed, 1, 1,
                                     CSH_C_xTurnAngularSpeed);
        fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcTgtSpeed, 1, 1, CSH_C_xTurnAngularSpeed);
        CSH_fn_vSetIAFlag(1, 1, CSH_C_uwIAFlag80);
        CSH_fn_vSetDNMFlag(0, 1, CSH_C_uwDNMFlag08);
        if (xAbsAngle > CSH_C_xHalfPi) {
            xLimit = R3_FMA((xAbsAngle - CSH_C_xHalfPi) / CSH_C_xHalfPi,
                            p_stShooter->xTurnStartDistance - CSH_C_xTurnMinSpeed,
                            CSH_C_xTurnMinSpeed);
            if (p_stShooter->xRetainedDistance > xLimit)
                p_stShooter->xRetainedDistance = xLimit;
        } else if (xAbsAngle > CSH_C_dTurnAngle) {
            xLimit = R3_FMA((xAbsAngle - CSH_C_xHalfPi) / CSH_C_xHalfPi,
                            p_stShooter->xWantedDistance - CSH_C_xTurnMinSpeed,
                            CSH_C_xTurnMinSpeed);
            if (p_stShooter->xRetainedDistance > xLimit)
                p_stShooter->xRetainedDistance = xLimit;
        } else {
            p_stShooter->a_ulFlags228[CSH_C_lFlag9] = 0;
        }
    }
    fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcDistMin, 0, 1, p_stShooter->xRetainedDistance);
    fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcDistMax, 0, 1, p_stShooter->xRetainedDistance);
    return CSH_C_lModeDone;
}

/* ===================================================================================================== *
 * Vague 8 : mode « dos » (fn_BackMode)
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Wave 8: "back" mode (fn_BackMode)
 * ===================================================================================================== */

ubiU8 fn_bCollideWithGround(HIE_tdstSuperObject *hSO);
HIE_tdstSuperObject *fn_pGetMainActorFromSkin(CAM_Shooter *p_stShooter, HIE_tdstSuperObject *hSkin);
void fn_ChangeCameraVectorParameter(tdstCineinfo *p_stCineInfo, ubiU32 eProcedure, ubiS32 lFlags, ubiS32 lMode,
                                    MTH3D_tdstVector *p_stValue);
ubiU8 INT_fn_bIntersectSemiAxeWithSphere(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                        MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius, ubiU8 *p_bFromInside,
                                        MTH_tdxReal *p_xT, MTH3D_tdstVector *p_stHit, MTH3D_tdstVector *p_stNormal);
ubiS32 fn_BackMode(CAM_Shooter *p_stShooter);

extern HIE_tdstSuperObject *AI_g_ulCollideRayResultB;   /* perso touché par fn_CollisionRayCast (NULL : aucun)
                                                         * EN: character hit by fn_CollisionRayCast (NULL: none) */

#define CSH_C_ulTypeActor 2                /* ulTypeOfLinkedObject d'un perso
                                            * EN: ulTypeOfLinkedObject of a character */
#define CSH_C_ulRayFlagCharacters 2        /* fn_CollisionRayCast : les persos arrêtent aussi le rayon (supposé)
                                            * EN: fn_CollisionRayCast: characters also stop the ray (assumed) */
#define CSH_C_ulComportDelay 1000          /* ms */
#define CSH_C_ulComportDelay2 2000
#define CSH_C_xSlowTargetSpeed 0.1f
#define CSH_C_xComportLinSpeedSlow 8.0f
#define CSH_C_xComportLinSpeedFast 16.0f
#define CSH_C_xComportAngSpeedSlow 1.0f
#define CSH_C_xComportAngSpeedFast 2.0f
#define CSH_C_lJoyCurveShift 12            /* décalage de l'axe avant la courbe quadratique (joystick à courbe)
                                            * EN: axis offset before the quadratic curve (curved joystick) */
#define CSH_C_dJoyThetaDivisor 11000.0
#define CSH_C_dJoyAlphaDivisor 13000.0
#define CSH_C_xAimRayLength 200.0f         /* longueur du rayon de visée | EN: length of the aiming ray */
#define CSH_C_xActorSphereRadius 2.0f      /* sphère de visée autour des acteurs principaux
                                            * EN: aiming sphere around the main actors */
#define CSH_C_xViewportJump 3.0f           /* en deçà, le viseur ne rattrape que la moitié de l'écart
                                            * EN: below this, the crosshair only makes up half of the gap */
#define CSH_C_dViewportSmoothing 0.5
#define CSH_C_xShiftSpeedLimit 4.0f        /* en dessous de cette distance, la position est relevée
                                            * EN: below this distance, the position is raised */
#define CSH_C_xShiftSpeedDivisor 3.0f
#define CSH_C_xJoyFastTurn 400.0f          /* second axe au-delà : position imposée, rotation rapide
                                            * EN: second axis beyond this: forced position, fast rotation */
#define CSH_C_xFastTurnSpeed 290.0f

/* Le comportement en cours du perso suivi est-il hComport ?
 * EN: Is the followed character's current behavior hComport? */
static int CSH_fn_bTargetIsInComport(CAM_Shooter *p_stShooter, tdstComport *hComport)
{
    return CSH_fn_bIsInComport(AI_M_p_stMind(p_stShooter->hTarget)->p_stIntelligence, hComport);
}

/* Variable de conception [2][1] : acteur principal visé | EN: Design variable [2][1]: aimed main actor */
#define CSH_M_phAimedActor(p) ((HIE_tdstSuperObject **)CSH_M_pDsg(p, 2, 1))
/* Variable de conception [4][0] : direction de visée | EN: Design variable [4][0]: aiming direction */
#define CSH_M_p_stAimDirection(p) ((MTH3D_tdstVector *)CSH_M_pDsg(p, 4, 0))

/* Réinitialisation de la caméra quand hTarget est arrivé à la position [4][1] (variable [3][3])
 * EN: Camera reset when hTarget has reached position [4][1] (variable [3][3]) */
static void CSH_fn_vBackResetIfArrived(CAM_Shooter *p_stShooter)
{
    MTH3D_tdstVector *p_stPos, *p_stWanted;

    if (*(ubiS8 *)CSH_M_pDsg(p_stShooter, 3, 3) == 0)
        return;
    p_stPos = p_stShooter->p_stTargetPosition;
    p_stWanted = (MTH3D_tdstVector *)CSH_M_pDsg(p_stShooter, 4, 1);
    if (!(CSH_fn_xNormSqrOpt(p_stPos->xX - p_stWanted->xX, p_stPos->xY - p_stWanted->xY,
                             p_stPos->xZ - p_stWanted->xZ) < CSH_C_xResetDistance))
        return;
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
    p_stShooter->lLastInputTime = 0;
    *(ubiS8 *)CSH_M_pDsg(p_stShooter, 3, 3) = 0;
}

/* Axes des joysticks (variables de conception [0][0…3]) et leur activité (zone morte, sauf pour le second joystick
 * d'une manette à courbe, bCurvedJoystick)
 * EN: Joystick axes (design variables [0][0…3]) and their activity (dead zone, except for the second joystick
 * of a curved gamepad, bCurvedJoystick) */
static void CSH_fn_vBackReadJoysticks(CAM_Shooter *p_stShooter)
{
    ubiS32 lJoy2X;

    CSH_g_lJoyX = *(ubiS32 *)CSH_M_pDsg(p_stShooter, 0, 0);
    CSH_g_lJoyY = *(ubiS32 *)CSH_M_pDsg(p_stShooter, 0, 1);
    lJoy2X = p_stShooter->a_ulFlags228[CSH_C_lFlag11] != 0 ? 0 : *(ubiS32 *)CSH_M_pDsg(p_stShooter, 0, 2);
    CSH_g_lJoy2X = lJoy2X;
    CSH_g_lJoy2Y = *(ubiS32 *)CSH_M_pDsg(p_stShooter, 0, 3);
    CSH_g_bJoyXActive = CSH_fn_bOutOfDeadZone(CSH_g_lJoyX);
    CSH_g_bJoyYActive = CSH_fn_bOutOfDeadZone(CSH_g_lJoyY);
    if (p_stShooter->bCurvedJoystick != 0) {
        CSH_g_bJoy2XActive = lJoy2X != 0;
        CSH_g_bJoy2YActive = CSH_g_lJoy2Y != 0;
    } else {
        CSH_g_bJoy2XActive = CSH_fn_bOutOfDeadZone(lJoy2X);
        CSH_g_bJoy2YActive = CSH_fn_bOutOfDeadZone(CSH_g_lJoy2Y);
    }
}

/* Comportement hComport1fc (et les deux secondes qui suivent sa fin, ou une seconde au sol) : distances
 * propres ; à l'entrée, l'heure est notée ; pendant la première seconde, vitesses selon celle de la cible
 * EN: Behavior hComport1fc (and the two seconds following its end, or one second on the ground): its own
 * distances; on entry, the time is recorded; during the first second, speeds follow that of the target */
static void CSH_fn_vBackComportSpeeds(CAM_Shooter *p_stShooter)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;

    if (CSH_fn_bTargetIsInComport(p_stShooter, p_stShooter->hComport1fc)) {
        p_stShooter->xDefaultTheta = CSH_M_xParam(4);
        p_stShooter->xWantedDistance = CSH_M_xParam(5);
        p_stShooter->xRetainedDistance = CSH_M_xParam(5);
        if (p_stShooter->bInComport1fc == 0) {
            p_stShooter->bInComport1fc = 1;
            p_stShooter->ulComportTime = p_stEngine->ulCurrentTimerCount;
            p_stShooter->a_ulFlags228[1] = 1;
        } else if (p_stEngine->ulCurrentTimerCount - p_stShooter->ulComportTime < CSH_C_ulComportDelay) {
            MTH3D_tdstVector *p_stSpeed = p_stShooter->p_stTargetSpeed;
            MTH_tdxReal xSpeed = (MTH_tdxReal)sqrt(p_stSpeed->xZ * p_stSpeed->xZ +
                                                   (p_stSpeed->xX * p_stSpeed->xX + p_stSpeed->xY * p_stSpeed->xY));

            if (xSpeed < CSH_C_xSlowTargetSpeed) {
                fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcLinSpeed, 1, 1,
                                             CSH_C_xComportLinSpeedSlow);
                fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcAngSpeed, 1, 1,
                                             CSH_C_xComportAngSpeedSlow);
            } else {
                fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcLinSpeed, 1, 1,
                                             CSH_C_xComportLinSpeedFast);
                fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcAngSpeed, 1, 1,
                                             CSH_C_xComportAngSpeedFast);
            }
        }
    } else if (p_stShooter->bInComport1fc != 0) {
        p_stShooter->bInComport1fc = 0;
        p_stShooter->ulComportTime = p_stEngine->ulCurrentTimerCount;
        p_stShooter->xDefaultTheta = CSH_M_xParam(4);
        p_stShooter->xRetainedDistance = CSH_M_xParam(5);
        p_stShooter->xWantedDistance = CSH_M_xParam(5);
    } else if (p_stEngine->ulCurrentTimerCount - p_stShooter->ulComportTime < CSH_C_ulComportDelay &&
               fn_bCollideWithGround(p_stShooter->hSecondTarget) != 0) {
        p_stShooter->xDefaultTheta = CSH_M_xParam(4);
        p_stShooter->xRetainedDistance = CSH_M_xParam(5);
        p_stShooter->xWantedDistance = CSH_M_xParam(5);
    } else if (p_stEngine->ulCurrentTimerCount - p_stShooter->ulComportTime < CSH_C_ulComportDelay2 &&
               CSH_fn_bTargetIsInComport(p_stShooter, p_stShooter->hComport210)) {
        fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcLinSpeed, 1, 1,
                                     CSH_C_xComportLinSpeedFast);
        fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcAngSpeed, 1, 1,
                                     CSH_C_xComportAngSpeedSlow);
    }
}

/* Pas d'un axe du second joystick, pour la durée de la trame : manette à courbe (bCurvedJoystick) : axe × durée /
 * xDivisor ; sinon ((axe ∓ 12) × durée / dDivisor)², du signe de l'axe
 * EN: Step of one second-joystick axis, for the frame duration: curved gamepad (bCurvedJoystick): axis × duration /
 * xDivisor; otherwise ((axis ∓ 12) × duration / dDivisor)², with the sign of the axis */
static MTH_tdxReal CSH_fn_xBackJoyStep(ubiS32 lAxis, MTH_tdxReal xDivisor, double dDivisor, ubiU8 bCurve)
{
    MTH_tdxReal xDelta = (MTH_tdxReal)GAM_g_stEngineStructure.ulUsefulDeltaTime;
    MTH_tdxReal xT;

    if (bCurve)
        return (MTH_tdxReal)lAxis * xDelta / xDivisor;
    if (lAxis < 0) {
        xT = (MTH_tdxReal)((MTH_tdxReal)(lAxis + CSH_C_lJoyCurveShift) * xDelta / dDivisor);
        return xT * -xT;
    }
    xT = (MTH_tdxReal)((MTH_tdxReal)(lAxis - CSH_C_lJoyCurveShift) * xDelta / dDivisor);
    return xT * xT;
}

/* Second axe vertical : décalage de l'angle thêta (xThetaOffset, borné par xMinTheta et xMaxTheta), sauf en
 * poussant vers le haut sous un plafond ; variable [3][2] : thêta remis à la distance
 * EN: Second vertical axis: offset of the theta angle (xThetaOffset, bounded by xMinTheta and xMaxTheta), except
 * when pushing up under a ceiling; variable [3][2]: theta reset to the distance */
static void CSH_fn_vBackJoyTheta(CAM_Shooter *p_stShooter)
{
    ubiS8 cLock = *(ubiS8 *)CSH_M_pDsg(p_stShooter, 3, 2);
    MTH_tdxReal xDelta;

    if (CSH_g_bJoy2YActive != 0 &&
        (CSH_g_lJoy2Y <= 0 || (CSH_fn_bIsNull(p_stShooter->stUpRayHit.xX) && CSH_fn_bIsNull(p_stShooter->stUpRayHit.xY) &&
                               CSH_fn_bIsNull(p_stShooter->stUpRayHit.xZ))) &&
        cLock == 0) {
        if (p_stShooter->bCurvedJoystick != 0)
            xDelta = -(MTH_tdxReal)CSH_g_lJoy2Y * (MTH_tdxReal)GAM_g_stEngineStructure.ulUsefulDeltaTime /
                     CSH_M_xParam(9);
        else
            xDelta = CSH_fn_xBackJoyStep(CSH_g_lJoy2Y, 0.0f, CSH_C_dJoyThetaDivisor, 0);
        p_stShooter->xThetaOffset = p_stShooter->xThetaOffset - xDelta;
        p_stShooter->xAngle = p_stShooter->xDefaultTheta + p_stShooter->xThetaOffset;
        if (p_stShooter->xAngle > p_stShooter->xMaxTheta) {
            p_stShooter->xAngle = p_stShooter->xMaxTheta;
            p_stShooter->xThetaOffset = p_stShooter->xMaxTheta - p_stShooter->xDefaultTheta;
        } else if (p_stShooter->xAngle < p_stShooter->xMinTheta) {
            p_stShooter->xAngle = p_stShooter->xMinTheta;
            p_stShooter->xThetaOffset = p_stShooter->xMinTheta - p_stShooter->xDefaultTheta;
        }
    } else if (cLock != 0) {
        p_stShooter->xTheta = p_stShooter->xDefaultTheta;
        p_stShooter->xAngle = p_stShooter->xDefaultTheta;
        p_stShooter->xThetaOffset = 0.0f;
    }
}

/* Second axe horizontal (seulement dans les comportements hComport20c et hComport1fc) : angle alpha
 * (xAlpha) dans [-1, 1] ; ailleurs remis à 0
 * EN: Second horizontal axis (only in behaviors hComport20c and hComport1fc): alpha angle
 * (xAlpha) in [-1, 1]; reset to 0 elsewhere */
static void CSH_fn_vBackJoyAlpha(CAM_Shooter *p_stShooter)
{
    MTH_tdxReal xValue;

    if (!CSH_fn_bTargetIsInComport(p_stShooter, p_stShooter->hComport20c) &&
        !CSH_fn_bTargetIsInComport(p_stShooter, p_stShooter->hComport1fc)) {
        p_stShooter->xAlpha = 0.0f;
        return;
    }
    if (CSH_g_bJoy2XActive == 0) {
        if (p_stShooter->bCurvedJoystick == 0)
            p_stShooter->xAlpha = 0.0f;
        return;
    }
    xValue = p_stShooter->xAlpha - CSH_fn_xBackJoyStep(CSH_g_lJoy2X, CSH_M_xParam(8), CSH_C_dJoyAlphaDivisor,
                                                            p_stShooter->bCurvedJoystick != 0);
    p_stShooter->xAlpha = xValue;
    if (xValue > 1.0f)
        p_stShooter->xAlpha = 1.0f;
    else if (xValue < -1.0f)
        p_stShooter->xAlpha = -1.0f;
}

/* Perso touché par le rayon de visée : la caméra vise sa position relevée de 1 ; l'acteur principal dont il est
 * l'apparence devient l'acteur visé (le résultat du rayon est relu à chaque fois, comme l'original)
 * EN: Character hit by the aiming ray: the camera aims at its position raised by 1; the main actor whose
 * appearance it is becomes the aimed actor (the ray result is reread each time, like the original) */
static void CSH_fn_vBackAimAtHitActor(CAM_Shooter *p_stShooter)
{
    R3_CopyWord(&p_stShooter->stCameraPosition.xX,
                &MAT_fn_p_stGetTranslation_Handle(AI_g_ulCollideRayResultB->hGlobalMatrix)->xX);
    R3_CopyWord(&p_stShooter->stCameraPosition.xY,
                &MAT_fn_p_stGetTranslation_Handle(AI_g_ulCollideRayResultB->hGlobalMatrix)->xY);
    R3_CopyWord(&p_stShooter->stCameraPosition.xZ,
                &MAT_fn_p_stGetTranslation_Handle(AI_g_ulCollideRayResultB->hGlobalMatrix)->xZ);
    p_stShooter->stCameraPosition.xZ = p_stShooter->stCameraPosition.xZ + CSH_C_xAimHeight;
    *CSH_M_phAimedActor(p_stShooter) = fn_pGetMainActorFromSkin(p_stShooter, AI_g_ulCollideRayResultB);
}

static void CSH_fn_vCopyRayHit(MTH3D_tdstVector *p_stDst)
{
    R3_CopyWord(&p_stDst->xX, &AI_g_stCollideRayNormal.xX);
    R3_CopyWord(&p_stDst->xY, &AI_g_stCollideRayNormal.xY);
    R3_CopyWord(&p_stDst->xZ, &AI_g_stCollideRayNormal.xZ);
}

/* Le rayon a touché le décor : l'acteur principal dont la sphère (rayon 2, au-dessus de lui) coupe le rayon le
 * plus près de l'origine, avant le décor, devient la visée. Rend 1 si un acteur est retenu.
 * EN: The ray hit the scenery: the main actor whose sphere (radius 2, above it) cuts the ray closest to the
 * origin, before the scenery, becomes the aim. Returns 1 if an actor is selected. */
static ubiU8 CSH_fn_bBackAimAtActorSphere(CAM_Shooter *p_stShooter, MTH3D_tdstVector *p_stOrigin,
                                          MTH3D_tdstVector *p_stDir)
{
    MTH3D_tdstVector stCenter, stHit, stNormal;
    MTH_tdxReal xBest, xDist, xX, xY, xZ, xT;
    ubiU8 bInside, bFound = 0;
    ubiS32 i;

    xBest = CSH_fn_xNormSqrOpt(p_stOrigin->xX - AI_g_stCollideRayNormal.xX,
                               p_stOrigin->xY - AI_g_stCollideRayNormal.xY,
                               p_stOrigin->xZ - AI_g_stCollideRayNormal.xZ);
    for (i = 0; i < p_stShooter->wNbMainActors; i++) {
        xX = MAT_fn_p_stGetTranslation_Handle(p_stShooter->a_hMainActor[i]->hGlobalMatrix)->xX;
        xY = MAT_fn_p_stGetTranslation_Handle(p_stShooter->a_hMainActor[i]->hGlobalMatrix)->xY;
        xZ = MAT_fn_p_stGetTranslation_Handle(p_stShooter->a_hMainActor[i]->hGlobalMatrix)->xZ;
        stCenter.xX = xX + CSH_g_stUpAxis.xX;
        stCenter.xY = xY + CSH_g_stUpAxis.xY;
        stCenter.xZ = xZ + CSH_g_stUpAxis.xZ;
        if (!INT_fn_bIntersectSemiAxeWithSphere(p_stOrigin, p_stDir, &stCenter, CSH_C_xActorSphereRadius, &bInside,
                                                &xT, &stHit, &stNormal))
            continue;
        xDist = CSH_fn_xNormSqrOpt(p_stOrigin->xX - stHit.xX, p_stOrigin->xY - stHit.xY, p_stOrigin->xZ - stHit.xZ);
        if (xDist < xBest) {
            xBest = xDist;
            bFound = 1;
            R3_CopyWord(&p_stShooter->stCameraPosition.xX, &stHit.xX);
            R3_CopyWord(&p_stShooter->stCameraPosition.xY, &stHit.xY);
            R3_CopyWord(&p_stShooter->stCameraPosition.xZ, &stHit.xZ);
            *CSH_M_phAimedActor(p_stShooter) = p_stShooter->a_hMainActor[i];
        }
    }
    return bFound;
}

/* Direction de visée (variable [4][0]) : de l'origine du rayon vers le point visé, unitaire ; puis particule et
 * icône du viseur (matériaux selon qu'un acteur est visé)
 * EN: Aiming direction (variable [4][0]): from the ray origin to the aimed point, unit length; then crosshair
 * particle and icon (materials depend on whether an actor is aimed at) */
static void CSH_fn_vBackAimDirectionAndIcon(CAM_Shooter *p_stShooter, MTH3D_tdstVector *p_stOrigin, float *a_xMin,
                                            float *a_xMax, ubiU8 bFound)
{
    MTH3D_tdstVector stDir;
    MTH_tdxReal xInv;

    stDir.xY = p_stShooter->stCameraPosition.xY - p_stOrigin->xY;
    stDir.xX = p_stShooter->stCameraPosition.xX - p_stOrigin->xX;
    stDir.xZ = p_stShooter->stCameraPosition.xZ - p_stOrigin->xZ;
    xInv = 1.0f / CSH_fn_xNormSqrOpt(stDir.xX, stDir.xY, stDir.xZ);
    CSH_M_p_stAimDirection(p_stShooter)->xX = xInv * stDir.xX;
    CSH_M_p_stAimDirection(p_stShooter)->xY = xInv * stDir.xY;
    CSH_M_p_stAimDirection(p_stShooter)->xZ = xInv * stDir.xZ;
    if (bFound) {
        AGO_vAddParticle(CSH_C_ulAgoParticleAim, (MTH3D_tdstVector *)&CSH_M_xParam(18),
                         (MTH3D_tdstVector *)&CSH_M_xParam(21), CSH_M_pParamPointer(10), 0.0f);
        AGO_vSetIcon(p_stShooter->lIconViewport, p_stShooter->lIconIndex, a_xMin, a_xMax, CSH_C_xIconAlpha,
                     CSH_M_pParamPointer(11));
    } else {
        AGO_vAddParticle(CSH_C_ulAgoParticleAim, (MTH3D_tdstVector *)&CSH_M_xParam(12),
                         (MTH3D_tdstVector *)&CSH_M_xParam(15), CSH_M_pParamPointer(10), 0.0f);
        AGO_vSetIcon(p_stShooter->lIconViewport, p_stShooter->lIconIndex, a_xMin, a_xMax, CSH_C_xIconAlpha,
                     CSH_M_pParamPointer(10));
    }
}

/* Visée à la manette à courbe : rayon de 200 depuis le dessus de hTarget, dans la direction de stShiftDirection
 * à plat, relevée de xDefaultTheta + l'angle vertical de stShiftDirection ; le viseur à l'écran est lissé
 * EN: Aiming with the curved gamepad: ray of 200 from above hTarget, in the horizontal direction of
 * stShiftDirection, raised by xDefaultTheta + the vertical angle of stShiftDirection; the on-screen crosshair is
 * smoothed */
static void CSH_fn_vBackAimCurve(CAM_Shooter *p_stShooter)
{
    MTH3D_tdstVector stDir, stOrigin, stVC, *p_stPos;
    MTH_tdxReal xInv, xDX, xDY, xDZ, xA;
    float a_xMax[3];
    ubiU8 bFound = 0;

    R3_CopyWord(&stDir.xX, &p_stShooter->stShiftDirection.xX);
    R3_CopyWord(&stDir.xY, &p_stShooter->stShiftDirection.xY);
    stDir.xZ = 0.0f;
    xA = fn_xAngleVectorVertical(&p_stShooter->stShiftDirection, &stDir);
    stDir.xZ = p_stShooter->xDefaultTheta + xA;
    p_stPos = p_stShooter->p_stTargetPosition;
    stOrigin.xY = p_stPos->xY + CSH_g_stUpAxis.xY;
    stOrigin.xX = p_stPos->xX + CSH_g_stUpAxis.xX;
    stOrigin.xZ = p_stPos->xZ + CSH_g_stUpAxis.xZ;
    xInv = CSH_C_xAimRayLength / CSH_fn_xNormSqrOpt(stDir.xX, stDir.xY, stDir.xZ);
    stDir.xX = stDir.xX * xInv;
    stDir.xY = xInv * stDir.xY;
    stDir.xZ = xInv * stDir.xZ;
    *CSH_M_phAimedActor(p_stShooter) = NULL;
    fn_CollisionRayCast(p_stShooter->hCamera, &stOrigin, &stDir,
                        p_stShooter->bAimRayHitsCharacters != 0 ? CSH_C_ulRayFlagCharacters : 0);
    if (AI_g_ulCollideRayResultB != NULL) {
        if (AI_g_ulCollideRayResultB->ulTypeOfLinkedObject == CSH_C_ulTypeActor &&
            AI_g_ulCollideRayResultB != p_stShooter->hSecondTarget) {
            CSH_fn_vBackAimAtHitActor(p_stShooter);
            bFound = 1;
        } else {
            CSH_fn_vCopyRayHit(&p_stShooter->stCameraPosition);
            if (p_stShooter->bAimRayHitsCharacters == 0)
                bFound = CSH_fn_bBackAimAtActorSphere(p_stShooter, &stOrigin, &stDir);
        }
    } else {
        p_stShooter->stCameraPosition.xX = stOrigin.xX + stDir.xX;
        p_stShooter->stCameraPosition.xY = stOrigin.xY + stDir.xY;
        p_stShooter->stCameraPosition.xZ = stOrigin.xZ + stDir.xZ;
        fn_GetPersoSighting(CSH_M_p_stAimDirection(p_stShooter), p_stShooter->hTarget);
    }

    /* viseur : position à l'écran ; un écart de plus de 3 est rattrapé d'un coup, un écart plus petit de moitié
     * (d'un coup si la moitié est sous 0,5)
     * EN: crosshair: screen position; a gap greater than 3 is closed at once, a smaller gap by half
     * (at once if the half is below 0.5) */
    fn_vGetViewportCoordAntibug(&stVC, &p_stShooter->stCameraPosition,
                                (GLD_tdstViewportAttributes_ *)p_stShooter->p_stViewport);
    xDY = stVC.xY - p_stShooter->stViewportCoord.xY;
    xDX = stVC.xX - p_stShooter->stViewportCoord.xX;
    xDZ = stVC.xZ - p_stShooter->stViewportCoord.xZ;
    if (CSH_fn_xNormSqrOpt(xDX, xDY, xDZ) > CSH_C_xViewportJump) {
        R3_CopyWord(&p_stShooter->stViewportCoord.xX, &stVC.xX);
        R3_CopyWord(&p_stShooter->stViewportCoord.xY, &stVC.xY);
        R3_CopyWord(&p_stShooter->stViewportCoord.xZ, &stVC.xZ);
    } else {
        xDY = (MTH_tdxReal)(CSH_C_dViewportSmoothing * xDY);
        xDX = (MTH_tdxReal)(CSH_C_dViewportSmoothing * xDX);
        xDZ = (MTH_tdxReal)(CSH_C_dViewportSmoothing * xDZ);
        if ((double)CSH_fn_xNormSqrOpt(xDX, xDY, xDZ) < CSH_C_dViewportSmoothing) {
            R3_CopyWord(&p_stShooter->stViewportCoord.xX, &stVC.xX);
            R3_CopyWord(&p_stShooter->stViewportCoord.xY, &stVC.xY);
            R3_CopyWord(&p_stShooter->stViewportCoord.xZ, &stVC.xZ);
        } else {
            p_stShooter->stViewportCoord.xX = p_stShooter->stViewportCoord.xX + xDX;
            p_stShooter->stViewportCoord.xY = p_stShooter->stViewportCoord.xY + xDY;
            p_stShooter->stViewportCoord.xZ = p_stShooter->stViewportCoord.xZ + xDZ;
        }
    }
    /* icône : coin haut gauche d'après la position non lissée stVC, coin bas droit d'après la position lissée
     * (sic : les deux coins devaient sans doute partir de la même position)
     * EN: icon: top left corner from the unsmoothed position stVC, bottom right corner from the smoothed position
     * (sic: both corners were probably meant to start from the same position) */
    R3_CopyWord(&a_xMax[0], &p_stShooter->stViewportCoord.xX);
    R3_CopyWord(&a_xMax[1], &p_stShooter->stViewportCoord.xY);
    R3_CopyWord(&a_xMax[2], &p_stShooter->stViewportCoord.xZ);
    stVC.xX = stVC.xX - p_stShooter->xIconHalfWidth;
    a_xMax[0] = a_xMax[0] + p_stShooter->xIconHalfWidth;
    stVC.xY = stVC.xY - p_stShooter->xIconHalfHeight;
    a_xMax[1] = a_xMax[1] + p_stShooter->xIconHalfHeight;
    CSH_fn_vBackAimDirectionAndIcon(p_stShooter, &stOrigin, &stVC.xX, a_xMax, bFound);
}

/* Visée ordinaire : rayon de 200 depuis le dessus de hTarget, dans sa direction de visée relevée de
 * xDefaultTheta - xAngle ; viseur à l'écran sans lissage
 * EN: Ordinary aiming: ray of 200 from above hTarget, in its aiming direction raised by
 * xDefaultTheta - xAngle; on-screen crosshair without smoothing */
static void CSH_fn_vBackAimDefault(CAM_Shooter *p_stShooter)
{
    MTH3D_tdstVector stDir, stOrigin, *p_stPos;
    MTH_tdxReal xInv;
    float a_xMin[3], a_xMax[3];
    ubiU8 bFound = 0;

    fn_GetPersoSighting(&stDir, p_stShooter->hTarget);
    stDir.xZ = p_stShooter->xDefaultTheta - p_stShooter->xAngle;
    p_stPos = p_stShooter->p_stTargetPosition;
    stOrigin.xY = p_stPos->xY + CSH_g_stUpAxis.xY;
    stOrigin.xX = p_stPos->xX + CSH_g_stUpAxis.xX;
    stOrigin.xZ = p_stPos->xZ + CSH_g_stUpAxis.xZ;
    xInv = CSH_C_xAimRayLength / CSH_fn_xNormSqrOpt(stDir.xX, stDir.xY, stDir.xZ);
    stDir.xX = stDir.xX * xInv;
    stDir.xY = xInv * stDir.xY;
    stDir.xZ = xInv * stDir.xZ;
    fn_CollisionRayCast(p_stShooter->hCamera, &stOrigin, &stDir, CSH_C_ulRayFlagCharacters);
    if (AI_g_ulCollideRayResultB != NULL) {
        if (AI_g_ulCollideRayResultB->ulTypeOfLinkedObject == CSH_C_ulTypeActor &&
            AI_g_ulCollideRayResultB != p_stShooter->hSecondTarget) {
            CSH_fn_vBackAimAtHitActor(p_stShooter);
            bFound = 1;
        } else {
            CSH_fn_vCopyRayHit(&p_stShooter->stCameraPosition);
            *CSH_M_phAimedActor(p_stShooter) = NULL;
        }
    } else {
        p_stShooter->stCameraPosition.xX = stOrigin.xX + stDir.xX;
        p_stShooter->stCameraPosition.xY = stOrigin.xY + stDir.xY;
        p_stShooter->stCameraPosition.xZ = stOrigin.xZ + stDir.xZ;
        fn_GetPersoSighting(CSH_M_p_stAimDirection(p_stShooter), p_stShooter->hTarget);
        *CSH_M_phAimedActor(p_stShooter) = NULL;
    }
    fn_vGetViewportCoordAntibug((MTH3D_tdstVector *)a_xMin, &p_stShooter->stCameraPosition,
                                (GLD_tdstViewportAttributes_ *)p_stShooter->p_stViewport);
    R3_CopyWord(&a_xMax[0], &a_xMin[0]);
    R3_CopyWord(&a_xMax[1], &a_xMin[1]);
    R3_CopyWord(&a_xMax[2], &a_xMin[2]);
    a_xMin[0] = a_xMin[0] - p_stShooter->xIconHalfWidth;
    a_xMax[0] = a_xMax[0] + p_stShooter->xIconHalfWidth;
    a_xMin[1] = a_xMin[1] - p_stShooter->xIconHalfHeight;
    a_xMax[1] = a_xMax[1] + p_stShooter->xIconHalfHeight;
    CSH_fn_vBackAimDirectionAndIcon(p_stShooter, &stOrigin, a_xMin, a_xMax, bFound);
}

/* Virage : hTarget ne regarde plus dans l'axe de stShiftDirection (hors des deux comportements) ; la distance
 * est réduite pendant le virage (même calcul que fn_StrafeLockMode)
 * EN: Turn: hTarget no longer looks along the axis of stShiftDirection (outside the two behaviors); the distance
 * is reduced during the turn (same computation as fn_StrafeLockMode) */
static void CSH_fn_vBackTurn(CAM_Shooter *p_stShooter)
{
    MTH3D_tdstVector stSight;
    MTH_tdxReal xAbsAngle, xLimit;

    fn_GetPersoSighting(&stSight, p_stShooter->hTarget);
    p_stShooter->xShiftAngle = fn_xAngleVectorXOY(&p_stShooter->stShiftDirection, &stSight);
    if (__builtin_fabsf(p_stShooter->xShiftAngle) > CSH_C_dTurnAngle &&
        !CSH_fn_bTargetIsInComport(p_stShooter, p_stShooter->hComport20c) &&
        !CSH_fn_bTargetIsInComport(p_stShooter, p_stShooter->hComport1fc)) {
        p_stShooter->a_ulFlags228[CSH_C_lFlag9] = 1;
        p_stShooter->xTurnStartDistance = p_stShooter->xRetainedDistance;
    }
    if (p_stShooter->a_ulFlags228[CSH_C_lFlag9] == 0)
        return;
    fn_GetPersoNegativeSighting(&p_stShooter->stDirection, p_stShooter->hTarget);
    xAbsAngle = __builtin_fabsf(p_stShooter->xShiftAngle);
    fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcAngSpeed, 1, 1, CSH_C_xTurnAngularSpeed);
    fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcLinSpeed, 1, 1, CSH_C_xTurnAngularSpeed);
    fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcTgtSpeed, 1, 1, CSH_C_xTurnAngularSpeed);
    CSH_fn_vSetIAFlag(1, 1, CSH_C_uwIAFlag80);
    CSH_fn_vSetDNMFlag(0, 1, CSH_C_uwDNMFlag08);
    if (xAbsAngle > CSH_C_xHalfPi) {
        xLimit = R3_FMA((xAbsAngle - CSH_C_xHalfPi) / CSH_C_xHalfPi,
                        p_stShooter->xTurnStartDistance - CSH_C_xTurnMinSpeed,
                        CSH_C_xTurnMinSpeed);
        if (p_stShooter->xRetainedDistance > xLimit)
            p_stShooter->xRetainedDistance = xLimit;
    } else if (xAbsAngle > CSH_C_dTurnAngle) {
        xLimit = R3_FMA((xAbsAngle - CSH_C_xHalfPi) / CSH_C_xHalfPi,
                        p_stShooter->xWantedDistance - CSH_C_xTurnMinSpeed,
                        CSH_C_xTurnMinSpeed);
        if (p_stShooter->xRetainedDistance > xLimit)
            p_stShooter->xRetainedDistance = xLimit;
    } else {
        p_stShooter->a_ulFlags228[CSH_C_lFlag9] = 0;
    }
}

/* Murs : rayons de part et d'autre de l'horizon de la caméra ; distance limitée au mur le plus proche (même
 * calcul que fn_StrafeLockMode)
 * EN: Walls: rays on either side of the camera's horizon; distance limited to the nearest wall (same
 * computation as fn_StrafeLockMode) */
static void CSH_fn_vBackWalls(CAM_Shooter *p_stShooter)
{
    MTH3D_tdstVector stBack, stHit, stOrigin, stHorizon;
    MTH_tdxReal xDistance = p_stShooter->xRetainedDistance;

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
    stHorizon.xY = CSH_C_xHorizonFactor * stHorizon.xY;
    stHorizon.xX = stHorizon.xX * CSH_C_xHorizonFactor;
    stHorizon.xZ = CSH_C_xHorizonFactor * stHorizon.xZ;
    CSH_fn_vCastWallRay(p_stShooter, &stOrigin, &stHorizon, &stBack, &xDistance, &stHit);
    stHorizon.xX = -stHorizon.xX;
    stHorizon.xY = -stHorizon.xY;
    stHorizon.xZ = -stHorizon.xZ;
    CSH_fn_vCastWallRay(p_stShooter, &stOrigin, &stHorizon, &stBack, &xDistance, &stHit);
    if (MTH_M_bEqualZeroOpt(stHit.xX) && MTH_M_bEqualZeroOpt(stHit.xY) && MTH_M_bEqualZeroOpt(stHit.xZ))
        return;
    xDistance = xDistance - CSH_C_xWallMargin;
    if (xDistance < CSH_C_xMinWallDistance)
        xDistance = CSH_C_xMinWallDistance;
    p_stShooter->xRetainedDistance = xDistance;
    if (xDistance < CSH_C_xCloseWallDistance) {
        CSH_fn_vSetDNMFlag(1, 1, CSH_C_uwDNMFlag04);
        CSH_fn_vSetDNMFlag(1, 1, CSH_C_uwDNMFlag20);
    }
}

/* Second axe horizontal poussé à fond (manette à courbe) : position imposée, tournée autour de hTarget des
 * angles thêta et alpha
 * EN: Second horizontal axis pushed fully (curved gamepad): forced position, rotated around hTarget by the
 * theta and alpha angles */
static void CSH_fn_vBackFastTurn(CAM_Shooter *p_stShooter)
{
    MTH3D_tdstVector stPos, stBack, stHorizon, *p_stTarget, *p_stShift;
    tdstCineinfo *p_stCI;

    fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcAngSpeed, 1, 1, CSH_C_xFastTurnSpeed);
    fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcLinSpeed, 1, 1, CSH_C_xFastTurnSpeed);
    p_stTarget = p_stShooter->p_stTargetPosition;
    p_stShift = &CSH_g_p_stCurrentCineInfo->hWork->stShiftPos;
    stPos.xY = p_stTarget->xY + p_stShift->xY;
    stPos.xX = p_stTarget->xX + p_stShift->xX;
    stPos.xZ = p_stTarget->xZ + p_stShift->xZ;
    fn_GetPersoNegativeSighting(&stBack, p_stShooter->hTarget);
    fn_GetPersoHorizon(&stHorizon, p_stShooter->hTarget);
    stBack.xY = p_stShooter->xRetainedDistance * stBack.xY;
    stBack.xX = stBack.xX * p_stShooter->xRetainedDistance;
    stBack.xZ = p_stShooter->xRetainedDistance * stBack.xZ;
    fn_RotateVectorByAngle(&stBack, p_stShooter->xTheta, &stHorizon);
    fn_RotateVectorByAngle(&stBack, p_stShooter->xAlpha, &CSH_g_stUpAxis);
    stPos.xX = stPos.xX + stBack.xX;
    stPos.xY = stPos.xY + stBack.xY;
    stPos.xZ = stPos.xZ + stBack.xZ;
    R3_CopyWord(&p_stShooter->p_stCineInfo->stForcePosition.xX, &stPos.xX);
    R3_CopyWord(&p_stShooter->p_stCineInfo->stForcePosition.xY, &stPos.xY);
    R3_CopyWord(&p_stShooter->p_stCineInfo->stForcePosition.xZ, &stPos.xZ);
    p_stCI = p_stShooter->p_stCineInfo;
    CAM_fn_vSetResetInternalFlag(p_stCI, &p_stCI->hCurrent->uwIAFlags, &p_stCI->hVisibility->uwIAFlags,
                                 &p_stCI->hWork->uwIAFlags, 1, 1, CAM_C_uwIAFlag_ForcePosition);
}

/* 0x867a0 — mode « dos » : la caméra suit hTarget par derrière (distances propres dans le comportement
 * hComport1fc), le second joystick décale les angles thêta et alpha ; viseur : rayon de visée depuis hTarget,
 * acteur principal visé ; distance réduite contre les murs et dans les virages. Rend toujours 0.
 * EN: "back" mode: the camera follows hTarget from behind (its own distances in behavior
 * hComport1fc), the second joystick offsets the theta and alpha angles; crosshair: aiming ray from hTarget,
 * aimed main actor; distance reduced against walls and in turns. Always returns 0. */
ubiS32 fn_BackMode(CAM_Shooter *p_stShooter)
{
    tdstCineinfo *p_stCI;
    MTH_tdxReal xLimit;

    CSH_fn_vBackResetIfArrived(p_stShooter);
    fn_GetPersoSighting(&p_stShooter->stShiftDirection, p_stShooter->hCamera);
    CSH_fn_vBackReadJoysticks(p_stShooter);
    p_stShooter->xDefaultTheta = CSH_M_xParam(0);
    p_stShooter->xMinTheta = CSH_C_xStrafeHeight;
    p_stShooter->xMaxTheta = CSH_C_xStrafeHeightFactor;
    p_stShooter->xWantedDistance = CSH_M_xParam(1);
    p_stShooter->xRetainedDistance = CSH_M_xParam(1);
    CSH_fn_vBackComportSpeeds(p_stShooter);

    /* axes de référence imposés : arrière de hTarget et verticale
     * EN: forced reference axes: back of hTarget and vertical */
    fn_GetPersoNegativeSighting(&p_stShooter->stDirection, p_stShooter->hTarget);
    p_stCI = CSH_g_p_stCurrentCineInfo;
    R3_CopyWord(&p_stCI->stForceRefAxisY.xX, &p_stShooter->stDirection.xX);
    R3_CopyWord(&p_stCI->stForceRefAxisY.xY, &p_stShooter->stDirection.xY);
    R3_CopyWord(&p_stCI->stForceRefAxisY.xZ, &p_stShooter->stDirection.xZ);
    R3_CopyWord(&p_stCI->stForceRefAxisZ.xX, &CSH_g_stUpAxis.xX);
    R3_CopyWord(&p_stCI->stForceRefAxisZ.xY, &CSH_g_stUpAxis.xY);
    R3_CopyWord(&p_stCI->stForceRefAxisZ.xZ, &CSH_g_stUpAxis.xZ);
    CAM_fn_vSetResetInternalFlag(p_stCI, &p_stCI->hCurrent->uwIAFlags, &p_stCI->hVisibility->uwIAFlags,
                                 &p_stCI->hWork->uwIAFlags, 0, 1, CSH_C_uwIAFlagForceRefAxis);

    /* plafond au-dessus de la caméra | EN: ceiling above the camera */
    fn_CollisionRayCast(p_stShooter->hCamera, p_stShooter->p_stCameraRealPosition, &CSH_g_stUpAxis, 0);
    CSH_fn_vCopyRayHit(&p_stShooter->stUpRayHit);

    CSH_fn_vBackJoyTheta(p_stShooter);
    p_stShooter->lLastJoy2Y = CSH_g_lJoy2Y;
    CSH_fn_vBackJoyAlpha(p_stShooter);
    if (p_stShooter->bCurvedJoystick != 0)
        CSH_fn_vBackAimCurve(p_stShooter);
    else
        CSH_fn_vBackAimDefault(p_stShooter);
    p_stShooter->xTheta = p_stShooter->xAngle;
    if (p_stShooter->bCurvedJoystick == 0)
        CSH_fn_vBackTurn(p_stShooter);
    CSH_fn_vBackWalls(p_stShooter);

    /* hors des deux comportements, distance réduite quand thêta est sous xDefaultTheta
     * EN: outside the two behaviors, distance reduced when theta is below xDefaultTheta */
    if (!CSH_fn_bTargetIsInComport(p_stShooter, p_stShooter->hComport1fc) &&
        !CSH_fn_bTargetIsInComport(p_stShooter, p_stShooter->hComport20c) &&
        p_stShooter->xTheta < p_stShooter->xDefaultTheta) {
        xLimit = R3_FMA(p_stShooter->xWantedDistance - CSH_C_xMinSpeed,
                        (p_stShooter->xTheta - p_stShooter->xMinTheta) /
                            (p_stShooter->xDefaultTheta - p_stShooter->xMinTheta),
                        CSH_C_xMinSpeed);
        if (p_stShooter->xRetainedDistance > xLimit)
            p_stShooter->xRetainedDistance = xLimit;
    }
    /* caméra rapprochée contre un sol en pente : position relevée
     * EN: camera brought close against sloping ground: position raised */
    if (p_stShooter->xRetainedDistance < CSH_C_xShiftSpeedLimit && p_stShooter->stLastObstacleNormal.xZ > 0.0f) {
        MTH3D_tdstVector stShift;
        MTH3D_tdstVector *p_stShift = &CSH_g_p_stCurrentCineInfo->hCurrent->stShiftPos;
        MTH_tdxReal xRaise = (CSH_C_xShiftSpeedLimit - p_stShooter->xRetainedDistance) / CSH_C_xShiftSpeedDivisor;

        stShift.xX = p_stShift->xX;
        stShift.xY = p_stShift->xY;
        stShift.xZ = p_stShift->xZ + xRaise;
        fn_ChangeCameraVectorParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcShiftPos, 1, 1, &stShift);
    }
    fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcDistMin, 0, 1, p_stShooter->xRetainedDistance);
    fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcDistMax, 0, 1, p_stShooter->xRetainedDistance);
    fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcTheta, 0, 1, p_stShooter->xTheta);
    fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcAlpha, 0, 1, p_stShooter->xAlpha);
    if (p_stShooter->bCurvedJoystick != 0 && __builtin_fabsf((MTH_tdxReal)CSH_g_lJoy2X) > CSH_C_xJoyFastTurn)
        CSH_fn_vBackFastTurn(p_stShooter);
    return CSH_C_lModeDone;
}

/* ===================================================================================================== *
 * Vague 9 : mode « Mario » (fn_MarioMode)
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Wave 9: "Mario" mode (fn_MarioMode)
 * ===================================================================================================== */

void fn_GetPersoBanking(MTH3D_tdstVector *p_stBanking, HIE_tdstSuperObject *hSO);
void fn_GetTheoreticalPosition(MTH3D_tdstVector *p_stPosition, CAM_Shooter *p_stShooter, ubiU32 ulWork);
void fn_GetTheoreticalPosition_UsingRealPosition(MTH3D_tdstVector *p_stPosition, CAM_Shooter *p_stShooter,
                                                 ubiU32 ulWork);
void fn_GetAbsoluteShiftTarget(CAM_Shooter *p_stShooter, MTH3D_tdstVector *p_stShift);
void fn_CreateRaycastDirection(CAM_Shooter *p_stShooter, MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc,
                               MTH3D_tdstVector *p_stUnused);
ubiU8 fn_bIsObstacle(CAM_Shooter *p_stShooter);
ubiU8 fn_IsVerticalWall(CAM_Shooter *p_stShooter);
void fn_PutCameraAgainstWall(CAM_Shooter *p_stShooter, MTH3D_tdstVector *p_stUnused, MTH_tdxReal xDistance);
ubiU8 fn_ACT_IsInComport(HIE_tdstSuperObject *hSO, tdstComport *p_stComport);
ubiU8 GAM_MultiVP_fn_ucGetNumberOfPlayers(void);
ubiS32 fn_MarioMode(CAM_Shooter *p_stShooter);

/* Résultat : la visée latérale bloquée est demandée (variable [3][0]), le mode doit changer (supposé)
 * EN: Result: the blocked side view is requested (variable [3][0]), the mode must change (assumed) */
#define CSH_C_lModeToStrafeLock 3

/* Indices de a_ulFlags228 lus ou écrits par fn_MarioMode (rôles supposés)
 * EN: a_ulFlags228 indices read or written by fn_MarioMode (assumed roles) */
#define CSH_C_lFlagBehind 0          /* la caméra revient (ou est) derrière hTarget
                                      * EN: the camera returns (or is) behind hTarget */
#define CSH_C_lFlagGoBehind 1        /* demande de retour derrière hTarget | EN: request to return behind hTarget */
#define CSH_C_lFlagIdle 2            /* retour demandé faute d'action aux joysticks
                                      * EN: return requested for lack of joystick action */
#define CSH_C_lFlagRayHit 3          /* un des deux rayons contre les murs a touché
                                      * EN: one of the two wall rays hit */
#define CSH_C_lFlagKeepDirection 5   /* direction de la caméra gardée (pas recalée sur la caméra au repos)
                                      * EN: camera direction kept (not realigned on the camera at rest) */
#define CSH_C_lFlag6 6               /* (rôle inconnu) avec le drapeau 7 : thêta adapté au mur
                                      * EN: (unknown role) with flag 7: theta adapted to the wall */
#define CSH_C_lFlagNoAutoSpeed 9     /* vitesse angulaire non réglée d'après la distance
                                      * EN: angular speed not set from the distance */
#define CSH_C_lFlagLowTheta 10       /* thêta par défaut forcé à 0,1 hors du comportement hComport1fc
                                      * EN: default theta forced to 0.1 outside behavior hComport1fc */
#define CSH_C_lFlagFalling 12

#define CSH_C_xMarioThetaMin (-0.6f)
#define CSH_C_xMarioThetaMax 1.2999999523162842f
#define CSH_C_xLowTheta 0.10000000149011612f
#define CSH_C_dFallSpeed (-0.2)              /* vitesse verticale de chute (hTarget hors du sol)
                                              * EN: vertical fall speed (hTarget off the ground) */
#define CSH_C_dFallSpeedFactor 1.1
#define CSH_C_lMarioDeadZone 25
#define CSH_C_dMinShiftDelta 0.01
#define CSH_C_xShiftMinAngle 0.1745329350233078f /* 10° */
#define CSH_C_xShiftMaxAngle 2.967059850692749f  /* 170° */
#define CSH_C_xShiftTargetZ (-0.5f)
#define CSH_C_xShiftTargetZFront (-2.0f)
#define CSH_C_xQuarterPi 0.7853981852531433f
#define CSH_C_x3QuarterPi 2.356194496154785f
#define CSH_C_x5SixthPi 2.6179938316345215f
#define CSH_C_xPi 3.1415927410125732f
#define CSH_C_dShiftTargetDivisor 1.7
#define CSH_C_xThetaDamping 0.5f
#define CSH_C_dThetaZero 0.05
#define CSH_C_dThetaJoyDivisor 13000.0
#define CSH_C_xJoy2Shift 12.0f
#define CSH_C_lJoy2Shift 12
#define CSH_C_dTurnJoyFactor (-2.5e-05)
#define CSH_C_xTurnJoyAngSpeed 6.0f
#define CSH_C_xTurnJoyLinSpeed 67.0f
#define CSH_C_xGroundTurnAngle 1.9634954929351807f /* 5π/8 */
#define CSH_C_dTargetHeightComport 3.5
#define CSH_C_dTargetHeight 1.5
#define CSH_C_dDotLimit 0.95
#define CSH_C_xRayAngle 0.6435009837150574f       /* ≈ 36,87° (atan(3/4)) | EN: ≈ 36.87° (atan(3/4)) */
#define CSH_C_dMinTargetSpeed 0.1
#define CSH_C_lJoyUpLimit 25
#define CSH_C_dBehindAngle 0.1
#define CSH_C_xIdleShiftAlpha 3.200000047683716f
#define CSH_C_dFlatThetaDistance 0.5
#define CSH_C_xMinTheta 0.20000000298023224f
#define CSH_C_dDistanceLow 4.5                     /* distance à thêta minimal | EN: distance at minimum theta */
#define CSH_C_xDistanceHigh 2.0f                   /* distance à thêta maximal | EN: distance at maximum theta */
#define CSH_C_dDistanceJump 0.2
#define CSH_C_xJumpSpeed 180.0f
#define CSH_C_xAngSpeedDivisor 10.0f
#define CSH_C_dAngSpeedFactor 3.5
#define CSH_C_xAngSpeedMax 3.5f
#define CSH_C_xAngSpeedMin 1.0f
#define CSH_C_xMinusHalfPi (-1.5707963705062866f)
#define CSH_C_xIconAlphaNoTarget 140.0f
#define CSH_C_ulRayFlagGCube 1               /* fn_CollisionRayCast en version GameCube (supposé)
                                              * EN: fn_CollisionRayCast in the GameCube version (assumed) */

static void CSH_fn_vCopyVector(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc)
{
    R3_CopyWord(&p_stDst->xX, &p_stSrc->xX);
    R3_CopyWord(&p_stDst->xY, &p_stSrc->xY);
    R3_CopyWord(&p_stDst->xZ, &p_stSrc->xZ);
}

static int CSH_fn_bIsZeroOpt(MTH3D_tdstVector *p_stV)
{
    return MTH_M_bEqualZeroOpt(p_stV->xX) && MTH_M_bEqualZeroOpt(p_stV->xY) && MTH_M_bEqualZeroOpt(p_stV->xZ);
}

/* *p_stDst = *p_stSrc rendu unitaire (norme d'après MTH_M_xSqrOpt)
 * EN: *p_stDst = *p_stSrc made unit length (norm from MTH_M_xSqrOpt) */
static void CSH_fn_vNormalizeTo(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc)
{
    MTH_tdxReal xInv = 1.0f / CSH_fn_xNormSqrOpt(p_stSrc->xX, p_stSrc->xY, p_stSrc->xZ);

    p_stDst->xX = xInv * p_stSrc->xX;
    p_stDst->xY = xInv * p_stSrc->xY;
    p_stDst->xZ = xInv * p_stSrc->xZ;
}

/* Norme de la vitesse de hTarget (carrés directs) | EN: Norm of hTarget's speed (direct squares) */
static MTH_tdxReal CSH_fn_xTargetSpeed(CAM_Shooter *p_stShooter)
{
    MTH3D_tdstVector *p_stSpeed = p_stShooter->p_stTargetSpeed;

    return (MTH_tdxReal)sqrt(p_stSpeed->xZ * p_stSpeed->xZ + (p_stSpeed->xX * p_stSpeed->xX
                                                              + p_stSpeed->xY * p_stSpeed->xY));
}

/* Décalage voulu au second joystick (stJoyShift) : horizontale de la caméra × axe X, inclinaison × axe Y (au-delà
 * de la zone morte), rendu unitaire s'il n'est pas nul
 * EN: Offset wanted by the second joystick (stJoyShift): camera horizontal × X axis, tilt × Y axis (beyond the
 * dead zone), made unit length if nonzero */
static void CSH_fn_vMarioJoyShift(CAM_Shooter *p_stShooter)
{
    MTH3D_tdstVector stHorizon, stBanking;
    MTH_tdxReal xH, xV;
    ubiS32 lAxis;

    if (CSH_g_bJoy2XActive != 0) {
        lAxis = CSH_g_lJoy2X;
        xH = (MTH_tdxReal)(lAxis < 0 ? lAxis + CSH_C_lMarioDeadZone : lAxis - CSH_C_lMarioDeadZone);
    } else {
        xH = 0.0f;
    }
    if (CSH_g_bJoy2YActive != 0) {
        lAxis = CSH_g_lJoy2Y;
        xV = (MTH_tdxReal)(lAxis < 0 ? CSH_C_lMarioDeadZone - lAxis : -CSH_C_lMarioDeadZone - lAxis);
    } else {
        xV = 0.0f;
    }
    fn_GetPersoHorizon(&stHorizon, p_stShooter->hCamera);
    stHorizon.xX = stHorizon.xX * xH;
    stHorizon.xY = xH * stHorizon.xY;
    stHorizon.xZ = xH * stHorizon.xZ;
    fn_GetPersoBanking(&stBanking, p_stShooter->hCamera);
    stBanking.xX = stBanking.xX * xV;
    stBanking.xY = xV * stBanking.xY;
    stBanking.xZ = xV * stBanking.xZ;
    p_stShooter->stJoyShift.xX = stHorizon.xX + stBanking.xX;
    p_stShooter->stJoyShift.xY = stHorizon.xY + stBanking.xY;
    p_stShooter->stJoyShift.xZ = stHorizon.xZ + stBanking.xZ;
    if (!CSH_fn_bIsZeroOpt(&p_stShooter->stJoyShift))
        CSH_fn_vNormalizeTo(&p_stShooter->stJoyShift, &p_stShooter->stJoyShift);
}

/* Variation de direction (stShiftDelta) : derrière hTarget, horizontale de la caméra (opposée si l'angle de
 * décalage est positif) ; sinon variation de stShiftDirection depuis la trame précédente, unitaire (nulle sous
 * 0,01)
 * EN: Direction change (stShiftDelta): behind hTarget, camera horizontal (opposite if the offset angle is
 * positive); otherwise change of stShiftDirection since the previous frame, unit length (zero below 0.01) */
static void CSH_fn_vMarioShiftDelta(CAM_Shooter *p_stShooter)
{
    MTH3D_tdstVector *p_stDelta = &p_stShooter->stShiftDelta;

    if (p_stShooter->a_ulFlags228[CSH_C_lFlagBehind] != 0) {
        fn_GetPersoHorizon(p_stDelta, p_stShooter->hCamera);
        if (p_stShooter->xShiftAngle > 0.0f) {
            p_stDelta->xX = -p_stDelta->xX;
            p_stDelta->xY = -p_stDelta->xY;
            p_stDelta->xZ = -p_stDelta->xZ;
        }
        return;
    }
    p_stDelta->xX = p_stShooter->stLastShiftDirection.xX - p_stShooter->stShiftDirection.xX;
    p_stDelta->xY = p_stShooter->stLastShiftDirection.xY - p_stShooter->stShiftDirection.xY;
    p_stDelta->xZ = p_stShooter->stLastShiftDirection.xZ - p_stShooter->stShiftDirection.xZ;
    if ((double)CSH_fn_xNormSqrOpt(p_stDelta->xX, p_stDelta->xY, p_stDelta->xZ) > CSH_C_dMinShiftDelta) {
        CSH_fn_vNormalizeTo(p_stDelta, p_stDelta);
    } else {
        p_stDelta->xX = 0.0f;
        p_stDelta->xY = 0.0f;
        p_stDelta->xZ = 0.0f;
    }
}

/* Comportement hComport1fc : distance propre (paramètre 5) ; sinon thêta forcé bas (drapeau 10), ou en chute
 * (hors du sol, vitesse verticale sous -0,2) vitesses de la caméra d'après celle de hTarget
 * EN: Behavior hComport1fc: its own distance (parameter 5); otherwise theta forced low (flag 10), or when
 * falling (off the ground, vertical speed below -0.2) camera speeds follow that of hTarget */
static void CSH_fn_vMarioComport(CAM_Shooter *p_stShooter)
{
    if (CSH_fn_bTargetIsInComport(p_stShooter, p_stShooter->hComport1fc)) {
        p_stShooter->xWantedDistance = CSH_M_xParam(5);
        p_stShooter->xRetainedDistance = CSH_M_xParam(5);
        if (p_stShooter->bInComport1fc == 0) {
            p_stShooter->bInComport1fc = 1;
            p_stShooter->a_ulFlags228[CSH_C_lFlagGoBehind] = 1;
        }
        return;
    }
    p_stShooter->bInComport1fc = 0;
    if (p_stShooter->a_ulFlags228[CSH_C_lFlagLowTheta] != 0) {
        CSH_fn_vSetIAFlag(1, 1, CSH_C_uwIAFlag80);
        p_stShooter->xDefaultTheta = CSH_C_xLowTheta;
        CSH_g_bJoy2YActive = 0;
    } else if (fn_bCollideWithGround(p_stShooter->hSecondTarget) == 0
               && p_stShooter->p_stTargetSpeed->xZ < CSH_C_dFallSpeed
               /* (toujours vrai ici : déjà testé plus haut) | EN: (always true here: already tested above) */
               && !CSH_fn_bTargetIsInComport(p_stShooter, p_stShooter->hComport1fc)) {
        MTH_tdxReal xSpeed;

        CSH_fn_vSetIAFlag(1, 1, CSH_C_uwIAFlag80);
        CSH_fn_vSetDNMFlag(1, 1, CSH_C_uwDNMFlag20);
        CSH_fn_vSetDNMFlag(1, 1, 0x0002u);
        xSpeed = (MTH_tdxReal)(CSH_C_dFallSpeedFactor * CSH_fn_xTargetSpeed(p_stShooter));
        fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcLinSpeed, 1, 1, xSpeed);
        fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcTgtSpeed, 1, 1, xSpeed);
    } else {
        p_stShooter->a_ulFlags228[CSH_C_lFlagFalling] = 0;
    }
}

/* Décalage de la cible (procédure 570) dans les virages : selon l'angle entre la visée de hTarget et la direction
 * vers la caméra (version GameCube) ou l'angle de décalage, proportionnel à la vitesse de hTarget
 * EN: Target offset (procedure 570) in turns: according to the angle between hTarget's aim and the direction to
 * the camera (GameCube version) or the offset angle, proportional to hTarget's speed */
static void CSH_fn_vMarioShiftTarget(CAM_Shooter *p_stShooter)
{
    MTH3D_tdstVector stSight, stShift;
    MTH_tdxReal xAbs, xA, xSpeed;

    fn_GetPersoSighting(&stSight, p_stShooter->hTarget);
    p_stShooter->xShiftAngle = fn_xAngleVectorXOY(&p_stShooter->stShiftDirection, &stSight);
    xAbs = __builtin_fabsf(p_stShooter->xShiftAngle);
    if (CSH_g_lGCubeVersion != 0) {
        MTH3D_tdstVector stToCamera, stSight2;
        MTH3D_tdstVector *p_stReal = p_stShooter->p_stCameraRealPosition;
        MTH3D_tdstVector *p_stTarget = p_stShooter->p_stTargetPosition;

        stToCamera.xY = p_stReal->xY - p_stTarget->xY;
        stToCamera.xZ = p_stReal->xZ - p_stTarget->xZ;
        stToCamera.xX = p_stReal->xX - p_stTarget->xX;
        fn_GetPersoSighting(&stSight2, p_stShooter->hTarget);
        xA = __builtin_fabsf(fn_xAngleVectorXOY(&stSight2, &stToCamera));
        if (!(xA < CSH_C_xShiftMinAngle) && !(xA > CSH_C_xShiftMaxAngle)) {
            xSpeed = CSH_fn_xTargetSpeed(p_stShooter);
            stShift.xX = 0.0f;
            stShift.xZ = CSH_C_xShiftTargetZ;
            if (xA < CSH_C_xHalfPi)
                stShift.xY = -(xA - CSH_C_xQuarterPi) * xSpeed / CSH_C_xHalfPi;
            else
                stShift.xY = -(CSH_C_x5SixthPi - xA) * xSpeed / CSH_C_xHalfPi;
            fn_ChangeCameraVectorParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcShiftTarget, 1, 1, &stShift);
        } else if (xA < CSH_C_xQuarterPi) {
            stShift.xX = 0.0f;
            stShift.xY = 0.0f;
            stShift.xZ = CSH_C_xShiftTargetZFront;
            fn_ChangeCameraVectorParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcShiftTarget, 1, 1, &stShift);
        }
    } else if (xAbs > CSH_C_xQuarterPi && xAbs < CSH_C_x3QuarterPi) {
        stShift.xX = 0.0f;
        stShift.xZ = 0.0f;
        xA = __builtin_fabsf(xAbs - CSH_C_xHalfPi);
        xSpeed = CSH_fn_xTargetSpeed(p_stShooter);
        stShift.xY = (MTH_tdxReal)((double)(-(CSH_C_xQuarterPi - xA) * xSpeed) / CSH_C_dShiftTargetDivisor);
        fn_ChangeCameraVectorParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcShiftTarget, 1, 1, &stShift);
    }
}

/* Thêta au second axe vertical (hors version GameCube) : décalage xThetaOffset amorti au repos, piloté par l'axe
 * sinon ; xAngle = thêta par défaut + décalage, borné par xMinTheta et xMaxTheta
 * EN: Theta on the second vertical axis (except GameCube version): offset xThetaOffset damped at rest, driven by
 * the axis otherwise; xAngle = default theta + offset, bounded by xMinTheta and xMaxTheta */
static void CSH_fn_vMarioJoyTheta(CAM_Shooter *p_stShooter)
{
    if (p_stShooter->bLockJoyTheta == 0) {
        MTH_tdxReal xTheta = p_stShooter->xDefaultTheta;

        if (CSH_g_bJoy2YActive == 0) {
            MTH_tdxReal xOffset = p_stShooter->xThetaOffset * CSH_C_xThetaDamping;

            p_stShooter->xThetaOffset = xOffset;
            if (__builtin_fabsf(xOffset) < CSH_C_dThetaZero) {
                p_stShooter->xThetaOffset = 0.0f;
                p_stShooter->xAngle = xTheta;
            } else {
                p_stShooter->xAngle = xTheta + p_stShooter->xThetaOffset;
            }
        } else {
            MTH_tdxReal xAxis = (MTH_tdxReal)CSH_g_lJoy2Y;
            MTH_tdxReal xDelta = (MTH_tdxReal)GAM_g_stEngineStructure.ulUsefulDeltaTime;
            MTH_tdxReal xStep, xOffset;

            xStep = xDelta * (xAxis < 0.0f ? CSH_C_xJoy2Shift + xAxis : xAxis - CSH_C_xJoy2Shift);
            xStep = (MTH_tdxReal)((double)xStep / CSH_C_dThetaJoyDivisor);
            xOffset = -R3_FMS(xStep, __builtin_fabsf(xStep), p_stShooter->xThetaOffset);
            p_stShooter->xThetaOffset = xOffset;
            p_stShooter->xAngle = xTheta + xOffset;
        }
    }
    if (p_stShooter->xAngle > p_stShooter->xMaxTheta) {
        p_stShooter->xAngle = p_stShooter->xMaxTheta;
        p_stShooter->xThetaOffset = p_stShooter->xMaxTheta - p_stShooter->xDefaultTheta;
    } else if (p_stShooter->xAngle < p_stShooter->xMinTheta) {
        p_stShooter->xAngle = p_stShooter->xMinTheta;
        p_stShooter->xThetaOffset = p_stShooter->xMinTheta - p_stShooter->xDefaultTheta;
    }
}

/* Second axe horizontal (caméra pas derrière hTarget) : la direction tourne autour de la verticale ; au repos,
 * sans le drapeau 5, direction = arrière de la caméra à plat
 * EN: Second horizontal axis (camera not behind hTarget): the direction rotates around the vertical; at rest,
 * without flag 5, direction = horizontal back of the camera */
static void CSH_fn_vMarioJoyTurn(CAM_Shooter *p_stShooter)
{
    MTH3D_tdstVector *p_stDir = &p_stShooter->stDirection;

    if (CSH_g_bJoy2XActive != 0) {
        ubiS32 lAxis;
        double dDelta;

        CSH_fn_vSetIAFlag(1, 1, CSH_C_uwIAFlag80);
        CSH_fn_vSetDNMFlag(1, 0, CSH_C_uwDNMFlag04);
        fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcAngSpeed, 1, 1, CSH_C_xTurnJoyAngSpeed);
        fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcLinSpeed, 1, 1, CSH_C_xTurnJoyLinSpeed);
        p_stShooter->lLastInputTime = 0;
        dDelta = (double)GAM_g_stEngineStructure.ulUsefulDeltaTime;
        lAxis = CSH_g_lJoy2X;
        lAxis = lAxis > 0 ? lAxis - CSH_C_lJoy2Shift : lAxis + CSH_C_lJoy2Shift;
        fn_RotateVectorByAngle(p_stDir, (MTH_tdxReal)(dDelta * (CSH_C_dTurnJoyFactor * (double)lAxis)),
                               &CSH_g_stUpAxis);
        return;
    }
    if (p_stShooter->a_ulFlags228[CSH_C_lFlagKeepDirection] != 0)
        return;
    fn_GetPersoNegativeSighting(p_stDir, p_stShooter->hCamera);
    p_stDir->xZ = 0.0f;
    if (CSH_fn_bIsNull(p_stDir->xX) && CSH_fn_bIsNull(p_stDir->xY) && CSH_fn_bIsNull(p_stDir->xZ)) {
        fn_GetPersoNegativeSighting(p_stDir, p_stShooter->hTarget);
    } else {
        MTH_tdxReal xInv = 1.0f / (MTH_tdxReal)sqrt(p_stDir->xZ * p_stDir->xZ + (p_stDir->xX * p_stDir->xX
                                                                                 + p_stDir->xY * p_stDir->xY));
        p_stDir->xX = xInv * p_stDir->xX;
        p_stDir->xY = xInv * p_stDir->xY;
        p_stDir->xZ = xInv * p_stDir->xZ;
    }
}

/* Horizontales des deux rayons contre les murs : horizontale de la caméra tournée autour de stShiftDirection
 * de l'angle vertical du décalage (en quarts de tour) ± 0,6435 ; doublées en hauteur à deux joueurs
 * EN: Horizontals of the two wall rays: camera horizontal rotated around stShiftDirection by the vertical angle
 * of the offset (in quarter turns) ± 0.6435; height doubled with two players */
static void CSH_fn_vMarioRayHorizons(CAM_Shooter *p_stShooter, MTH3D_tdstVector *p_stDir, MTH3D_tdstVector *p_stHorizon)
{
    MTH_tdxReal xQ;

    p_stShooter->lQuarterTurns = R3_FloatToS32(fn_xAngleVectorVertical(p_stDir, p_stHorizon) / CSH_C_xHalfPi);
    xQ = CSH_C_xHalfPi * (MTH_tdxReal)p_stShooter->lQuarterTurns;
    CSH_fn_vCopyVector(&p_stShooter->a_stRayHorizon[0], p_stHorizon);
    CSH_fn_vCopyVector(&p_stShooter->a_stRayHorizon[1], p_stHorizon);
    if (xQ < 0.0f) {
        fn_RotateVectorByAngle(&p_stShooter->a_stRayHorizon[0], xQ - CSH_C_xRayAngle, &p_stShooter->stShiftDirection);
        fn_RotateVectorByAngle(&p_stShooter->a_stRayHorizon[1], CSH_C_xRayAngle + xQ, &p_stShooter->stShiftDirection);
    } else {
        fn_RotateVectorByAngle(&p_stShooter->a_stRayHorizon[0], CSH_C_xRayAngle + xQ, &p_stShooter->stShiftDirection);
        fn_RotateVectorByAngle(&p_stShooter->a_stRayHorizon[1], xQ - CSH_C_xRayAngle, &p_stShooter->stShiftDirection);
    }
    if (GAM_MultiVP_fn_ucGetNumberOfPlayers() == 2) {
        p_stShooter->a_stRayHorizon[1].xZ = p_stShooter->a_stRayHorizon[1].xZ + p_stShooter->a_stRayHorizon[1].xZ;
        p_stShooter->a_stRayHorizon[0].xZ = p_stShooter->a_stRayHorizon[0].xZ + p_stShooter->a_stRayHorizon[0].xZ;
    }
}

/* Deux rayons de la cible vers la position théorique : le plus court qui touche est retenu (origine stRayOrigin,
 * direction stRayDirection, normale et point de l'obstacle) ; drapeau 3 : un rayon a touché
 * EN: Two rays from the target to the theoretical position: the shortest one that hits is kept (origin
 * stRayOrigin, direction stRayDirection, obstacle normal and point); flag 3: a ray hit */
static void CSH_fn_vMarioCastRays(CAM_Shooter *p_stShooter, MTH3D_tdstVector *p_stTarget, MTH3D_tdstVector *p_stDiff)
{
    MTH3D_tdstVector stDir1, stDir2, stOrigin1, stOrigin2;
    MTH_tdxReal xDist1, xDist2;
    ubiU8 bHit1, bHit2;

    fn_CreateRaycastDirection(p_stShooter, &stDir1, p_stDiff, &p_stShooter->a_stRayHorizon[0]);
    fn_CreateRaycastDirection(p_stShooter, &stDir2, p_stDiff, &p_stShooter->a_stRayHorizon[1]);
    CSH_fn_vCopyVector(&stOrigin1, p_stTarget);
    fn_CollisionRayCast(p_stShooter->hCamera, &stOrigin1, &stDir1, 0);
    bHit1 = CSH_fn_bRayHit();
    xDist1 = CSH_fn_xNormSqrOpt(stOrigin1.xX - AI_g_stCollideRayNormal.xX, stOrigin1.xY - AI_g_stCollideRayNormal.xY,
                                stOrigin1.xZ - AI_g_stCollideRayNormal.xZ);
    CSH_fn_vCopyVector(&p_stShooter->stLastObstacleNormal, &CSH_g_stObstacleNormal);
    CSH_fn_vCopyVector(&p_stShooter->stLastObstacleHit, &AI_g_stCollideRayNormal);
    CSH_fn_vCopyVector(&stOrigin2, p_stTarget);
    fn_CollisionRayCast(p_stShooter->hCamera, &stOrigin2, &stDir2, 0);
    xDist2 = CSH_fn_xNormSqrOpt(stOrigin2.xX - AI_g_stCollideRayNormal.xX, stOrigin2.xY - AI_g_stCollideRayNormal.xY,
                                stOrigin2.xZ - AI_g_stCollideRayNormal.xZ);
    bHit2 = CSH_fn_bRayHit();
    p_stShooter->a_ulFlags228[CSH_C_lFlagRayHit] = bHit1 || bHit2;
    if ((xDist1 > xDist2 || !bHit1) && bHit2) {
        CSH_fn_vCopyVector(&p_stShooter->stLastObstacleNormal, &CSH_g_stObstacleNormal);
        CSH_fn_vCopyVector(&p_stShooter->stLastObstacleHit, &AI_g_stCollideRayNormal);
        CSH_fn_vCopyVector(&p_stShooter->stRayDirection, &stDir2);
        CSH_fn_vCopyVector(&p_stShooter->stRayOrigin, &stOrigin2);
    } else {
        CSH_fn_vCopyVector(&p_stShooter->stRayOrigin, &stOrigin1);
        CSH_fn_vCopyVector(&p_stShooter->stRayDirection, &stDir1);
    }
}

/* Plus de mur : retour derrière hTarget demandé s'il n'est pas en cours (drapeau 0)
 * EN: No more wall: return behind hTarget requested if not already in progress (flag 0) */
static void CSH_fn_vMarioLeaveWall(CAM_Shooter *p_stShooter)
{
    if (p_stShooter->a_ulFlags228[CSH_C_lFlagBehind] == 0)
        p_stShooter->a_ulFlags228[CSH_C_lFlagGoBehind] = 1;
    p_stShooter->a_ulFlags228[CSH_C_lFlagAgainstWall] = 0;
}

/* Un rayon a touché : rayon de retour depuis l'obstacle ; la caméra est rapprochée du mur
 * (fn_PutCameraAgainstWall, distance projetée), sauf si elle s'en éloigne (mur vertical et hTarget en mouvement,
 * ou plus rien derrière hTarget)
 * EN: A ray hit: return ray from the obstacle; the camera is brought closer to the wall
 * (fn_PutCameraAgainstWall, projected distance), unless it is moving away from it (vertical wall and hTarget
 * moving, or nothing left behind hTarget) */
static void CSH_fn_vMarioWall(CAM_Shooter *p_stShooter, MTH3D_tdstVector *p_stTarget)
{
    MTH3D_tdstVector stV, stBack;
    MTH_tdxReal xLength, xAngle;

    stV.xY = p_stTarget->xY - p_stShooter->stLastObstacleHit.xY;
    stV.xZ = p_stTarget->xZ - p_stShooter->stLastObstacleHit.xZ;
    stV.xX = p_stTarget->xX - p_stShooter->stLastObstacleHit.xX;
    xAngle = CSH_C_xPi - fn_xAngleVectorVertical(&p_stShooter->stRayDirection, &p_stShooter->stShiftDirection);
    xLength = CSH_fn_xNormSqrOpt(stV.xX, stV.xY, stV.xZ);
    xLength = xLength * (MTH_tdxReal)cos(MTH_M_xAbs(xAngle));
    stV.xY = p_stShooter->stRayOrigin.xY + p_stShooter->stRayDirection.xY;
    stV.xZ = p_stShooter->stRayOrigin.xZ + p_stShooter->stRayDirection.xZ;
    stV.xX = p_stShooter->stRayOrigin.xX + p_stShooter->stRayDirection.xX;
    stBack.xX = -p_stShooter->stRayDirection.xX;
    stBack.xY = -p_stShooter->stRayDirection.xY;
    stBack.xZ = -p_stShooter->stRayDirection.xZ;
    fn_CollisionRayCast(p_stShooter->hCamera, &stV, &stBack, 0);
    if (fn_bIsObstacle(p_stShooter) == 0 || CSH_g_bJoy2XActive != 0) {
        fn_PutCameraAgainstWall(p_stShooter, p_stTarget, xLength);
        return;
    }
    if (fn_IsVerticalWall(p_stShooter) != 0) {
        MTH3D_tdstVector *p_stSpeed = p_stShooter->p_stTargetSpeed;

        if ((double)CSH_fn_xNormSqrOpt(p_stSpeed->xX, p_stSpeed->xY, p_stSpeed->xZ) > CSH_C_dMinTargetSpeed)
            CSH_fn_vMarioLeaveWall(p_stShooter);
        else
            fn_PutCameraAgainstWall(p_stShooter, p_stTarget, xLength);
        return;
    }
    /* (résultat inutilisé, comme l'écart du point touché à la caméra que l'original calcule ici)
     * EN: (unused result, like the gap from the hit point to the camera that the original computes here) */
    (void)MTH_M_xAbs(fn_xAngleVectorVertical(&CSH_g_stObstacleNormal, &CSH_g_stUpAxis));
    if (CSH_g_lJoy2Y > CSH_C_lJoyUpLimit || p_stShooter->a_ulFlags228[CSH_C_lFlagAgainstWall] != 0) {
        fn_PutCameraAgainstWall(p_stShooter, p_stTarget, xLength);
        return;
    }
    fn_GetPersoNegativeSighting(&stBack, p_stShooter->hTarget);
    stBack.xX = stBack.xX * p_stShooter->xWantedDistance;
    stBack.xY = p_stShooter->xWantedDistance * stBack.xY;
    stBack.xZ = p_stShooter->xWantedDistance * stBack.xZ;
    fn_CollisionRayCast(p_stShooter->hCamera, p_stTarget, &stBack, 0);
    if (!CSH_fn_bRayHit())
        CSH_fn_vMarioLeaveWall(p_stShooter);
    else
        fn_PutCameraAgainstWall(p_stShooter, p_stTarget, xLength);
}

/* Murs : point visé (cible + décalage, relevé de 1,5 ou 3,5 dans les comportements), rayons, rapprochement
 * EN: Walls: aimed point (target + offset, raised by 1.5 or 3.5 in the behaviors), rays, moving closer */
static void CSH_fn_vMarioWalls(CAM_Shooter *p_stShooter)
{
    MTH3D_tdstVector stTarget, stShift, stDiff, stDir, stHorizon;
    ubiU8 bComport = 0, bTurn;

    fn_GetTheoreticalPosition(&p_stShooter->stTheoreticalPosition, p_stShooter, 0);
    CSH_fn_vCopyVector(&stTarget, p_stShooter->p_stTargetPosition);
    fn_GetAbsoluteShiftTarget(p_stShooter, &stShift);
    stTarget.xY = stShift.xY + stTarget.xY;
    stTarget.xZ = stShift.xZ + stTarget.xZ;
    stTarget.xX = stTarget.xX + stShift.xX;
    if (fn_ACT_IsInComport(p_stShooter->hTarget, p_stShooter->hComport20c) != 0
        || fn_ACT_IsInComport(p_stShooter->hTarget, p_stShooter->hComport1fc) != 0)
        bComport = 1;
    stTarget.xZ = (MTH_tdxReal)((double)stTarget.xZ + (bComport ? CSH_C_dTargetHeightComport : CSH_C_dTargetHeight));
    if (p_stShooter->a_ulFlags228[CSH_C_lFlagBehind] != 0 && p_stShooter->a_ulFlags228[CSH_C_lFlagAgainstWall] == 0) {
        MTH3D_tdstVector stReal;

        fn_GetTheoreticalPosition_UsingRealPosition(&stReal, p_stShooter, 0);
        stDiff.xX = stReal.xX - stTarget.xX;
        stDiff.xY = stReal.xY - stTarget.xY;
        stDiff.xZ = stReal.xZ - stTarget.xZ;
    } else {
        stDiff.xY = p_stShooter->stTheoreticalPosition.xY - stTarget.xY;
        stDiff.xZ = p_stShooter->stTheoreticalPosition.xZ - stTarget.xZ;
        stDiff.xX = p_stShooter->stTheoreticalPosition.xX - stTarget.xX;
    }

    /* direction du décalage voulu (joystick, sinon variation de direction) : les horizontales des rayons ne
     * suivent que si elle n'est pas presque dans l'axe de stShiftDirection
     * EN: direction of the wanted offset (joystick, otherwise direction change): the ray horizontals only
     * follow if it is not almost along the axis of stShiftDirection */
    if (!CSH_fn_bIsZeroOpt(&p_stShooter->stJoyShift)) {
        CSH_fn_vNormalizeTo(&stDir, &p_stShooter->stJoyShift);
        bTurn = 1;
    } else if (!CSH_fn_bIsZeroOpt(&p_stShooter->stShiftDelta)) {
        CSH_fn_vNormalizeTo(&stDir, &p_stShooter->stShiftDelta);
        bTurn = 1;
    } else {
        stDir.xX = 0.0f;
        stDir.xY = 0.0f;
        stDir.xZ = 0.0f;
        bTurn = 0;
    }
    if (bTurn)
        bTurn = (double)MTH_M_xAbs(MTH3D_M_xDotProductVectorORG(&stDir, &p_stShooter->stShiftDirection))
                < CSH_C_dDotLimit;
    fn_GetPersoHorizon(&stHorizon, p_stShooter->hCamera);
    if (p_stShooter->a_ulFlags228[CSH_C_lFlagAgainstWall] == 0 && bTurn)
        CSH_fn_vMarioRayHorizons(p_stShooter, &stDir, &stHorizon);

    CSH_fn_vMarioCastRays(p_stShooter, &stTarget, &stDiff);
    if (p_stShooter->a_ulFlags228[CSH_C_lFlagRayHit] != 0)
        CSH_fn_vMarioWall(p_stShooter, &stTarget);
    else
        p_stShooter->a_ulFlags228[CSH_C_lFlagAgainstWall] = 0;
}

/* Retour derrière hTarget : sans action aux joysticks pendant CSH_g_xGCubeDistance ms (ou variable [3][2]),
 * demandé ; la caméra tourne jusqu'à être dans l'axe (à 0,1 près)
 * EN: Return behind hTarget: with no joystick action for CSH_g_xGCubeDistance ms (or variable [3][2]),
 * requested; the camera rotates until aligned (within 0.1) */
static void CSH_fn_vMarioGoBehind(CAM_Shooter *p_stShooter)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    MTH3D_tdstVector stBack;

    if (CSH_g_bJoyXActive != 0 || CSH_g_bJoyYActive != 0 || CSH_g_bJoy2XActive != 0 || CSH_g_bJoy2YActive != 0) {
        p_stShooter->lLastInputTime = p_stEngine->ulCurrentTimerCount;
    } else {
        ubiU32 ulTimer = p_stEngine->ulCurrentTimerCount;

        if ((MTH_tdxReal)(ubiU32)(ulTimer - p_stShooter->lLastInputTime) > CSH_g_xGCubeDistance
            || *(ubiS8 *)CSH_M_pDsg(p_stShooter, 3, 2) != 0) {
            p_stShooter->lLastInputTime = ulTimer;
            p_stShooter->a_ulFlags228[CSH_C_lFlagIdle] = 1;
            p_stShooter->a_ulFlags228[CSH_C_lFlagGoBehind] = 1;
        } else if (CSH_fn_bTargetIsInComport(p_stShooter, p_stShooter->hComport1fc)) {
            fn_GetPersoNegativeSighting(&p_stShooter->stDirection, p_stShooter->hTarget);
        }
    }

    if (p_stShooter->a_ulFlags228[CSH_C_lFlagGoBehind] != 0) {
        if (p_stShooter->a_ulFlags228[CSH_C_lFlagBehind] == 0) {
            p_stShooter->a_ulFlags228[CSH_C_lFlagBehind] = 1;
            fn_GetPersoNegativeSighting(&p_stShooter->stDirection, p_stShooter->hTarget);
        }
        fn_GetPersoNegativeSighting(&stBack, p_stShooter->hCamera);
        if ((double)__builtin_fabsf(fn_xAngleVectorXOY(&stBack, &p_stShooter->stDirection)) > CSH_C_dBehindAngle
            && p_stShooter->a_ulFlags228[CSH_C_lFlagKeepDirection] == 0) {
            CSH_fn_vSetIAFlag(1, 1, CSH_C_uwIAFlag80);
            CSH_fn_vSetDNMFlag(1, 1, CSH_C_uwDNMFlag08);
        } else {
            p_stShooter->a_ulFlags228[CSH_C_lFlagIdle] = 0;
            p_stShooter->a_ulFlags228[CSH_C_lFlagBehind] = 0;
            p_stShooter->a_ulFlags228[CSH_C_lFlagGoBehind] = 0;
        }
    } else if (CSH_g_bJoy2XActive == 0 && p_stShooter->a_ulFlags228[CSH_C_lFlagBehind] == 0
               && p_stShooter->a_ulFlags228[CSH_C_lFlagNoAutoSpeed] == 0) {
        fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcShiftAlpha, 1, 1, CSH_C_xIdleShiftAlpha);
    }
}

/* Thêta retenu (xTheta) : xAngle hors des drapeaux 6 et 7 (mur) ; sinon, sous le thêta par défaut, angle vertical
 * de la cible vers la position théorique (si elle est à moins de 0,5) ou dernier thêta + écart, au moins 0,2 ;
 * au-dessus, le plus grand de xAngle et du dernier thêta
 * EN: Selected theta (xTheta): xAngle without flags 6 and 7 (wall); otherwise, below the default theta,
 * vertical angle from the target to the theoretical position (if it is less than 0.5 away) or last theta +
 * difference, at least 0.2; above it, the larger of xAngle and the last theta */
static void CSH_fn_vMarioTheta(CAM_Shooter *p_stShooter)
{
    if (p_stShooter->a_ulFlags228[CSH_C_lFlag6] == 0 && p_stShooter->a_ulFlags228[CSH_C_lFlagAgainstWall] == 0) {
        p_stShooter->xTheta = p_stShooter->xAngle;
        return;
    }
    if (p_stShooter->xAngle < p_stShooter->xDefaultTheta) {
        MTH3D_tdstVector *p_stTarget = p_stShooter->p_stTargetPosition;
        tdstInternalStructurCineinfo *p_stCurrent = CSH_g_p_stCurrentCineInfo->hCurrent;
        MTH3D_tdstVector stV, stFlat;

        stV.xY = p_stTarget->xY + p_stCurrent->stShiftPos.xY;
        stV.xX = p_stTarget->xX + p_stCurrent->stShiftPos.xX;
        stV.xZ = p_stTarget->xZ + p_stCurrent->stShiftPos.xZ;
        stV.xY = p_stShooter->stTheoreticalPosition.xY - stV.xY;
        stV.xX = p_stShooter->stTheoreticalPosition.xX - stV.xX;
        stV.xZ = p_stShooter->stTheoreticalPosition.xZ - stV.xZ;
        if ((double)(MTH_tdxReal)sqrt(stV.xZ * stV.xZ + (stV.xX * stV.xX + stV.xY * stV.xY))
            < CSH_C_dFlatThetaDistance) {
            stFlat.xX = stV.xX;
            stFlat.xY = stV.xY;
            stFlat.xZ = 0.0f;
            p_stShooter->xTheta = fn_xAngleVectorVertical(&stV, &stFlat);
        } else {
            p_stShooter->xTheta = (p_stShooter->xWallAngle + p_stShooter->xAngle) - p_stShooter->xDefaultTheta;
        }
        if (p_stShooter->xTheta < CSH_C_xMinTheta)
            p_stShooter->xTheta = CSH_C_xMinTheta;
    } else {
        p_stShooter->xTheta =
            p_stShooter->xAngle > p_stShooter->xWallAngle ? p_stShooter->xAngle : p_stShooter->xWallAngle;
    }
    p_stShooter->xWallAngle = p_stShooter->xTheta;
}

/* Distance retenue d'après thêta : de 4,5 (thêta minimal) à xWantedDistance (thêta par défaut) puis à 2 (thêta
 * maximal), jamais au-delà de xWantedDistance
 * EN: Distance selected from theta: from 4.5 (minimum theta) to xWantedDistance (default theta) then to 2 (maximum
 * theta), never beyond xWantedDistance */
static void CSH_fn_vMarioDistance(CAM_Shooter *p_stShooter)
{
    MTH_tdxReal xTheta = p_stShooter->xDefaultTheta;
    MTH_tdxReal xAngle = p_stShooter->xAngle;
    MTH_tdxReal xLimit;

    if (xAngle < xTheta) {
        MTH_tdxReal xMinTheta = p_stShooter->xMinTheta;

        xLimit = (MTH_tdxReal)(CSH_C_dDistanceLow + (((double)p_stShooter->xWantedDistance - CSH_C_dDistanceLow)
                                                     * (double)(xAngle - xMinTheta)) / (double)(xTheta - xMinTheta));
    } else {
        MTH_tdxReal xMax = p_stShooter->xMaxTheta;

        xLimit = CSH_C_xDistanceHigh
                 + ((p_stShooter->xWantedDistance - CSH_C_xDistanceHigh) * (xAngle - xMax)) / (xTheta - xMax);
    }
    xLimit = p_stShooter->xWantedDistance - xLimit >= 0.0f ? xLimit : p_stShooter->xWantedDistance;
    if (p_stShooter->xRetainedDistance > xLimit)
        p_stShooter->xRetainedDistance = xLimit;
}

/* Paramètres de la caméra : thêta, axes imposés, distances ; saut de distance (ou mur) : vitesses rapides ;
 * vitesse angulaire d'après la distance (3,5 si un second axe est actif)
 * EN: Camera parameters: theta, forced axes, distances; distance jump (or wall): fast speeds;
 * angular speed from the distance (3.5 if a second axis is active) */
static void CSH_fn_vMarioSetParameters(CAM_Shooter *p_stShooter)
{
    tdstCineinfo *p_stCI;

    fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcTheta, 0, 1, p_stShooter->xTheta);
    p_stCI = CSH_g_p_stCurrentCineInfo;
    CSH_fn_vCopyVector(&p_stCI->stForceRefAxisY, &p_stShooter->stDirection);
    CSH_fn_vCopyVector(&p_stCI->stForceRefAxisZ, &CSH_g_stUpAxis);
    CAM_fn_vSetResetInternalFlag(p_stCI, &p_stCI->hCurrent->uwIAFlags, &p_stCI->hVisibility->uwIAFlags,
                                 &p_stCI->hWork->uwIAFlags, 0, 1, CSH_C_uwIAFlagForceRefAxis);
    fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcDistMin, 0, 1, p_stShooter->xRetainedDistance);
    fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcDistMax, 0, 1, p_stShooter->xRetainedDistance);
    if ((double)__builtin_fabsf(p_stShooter->xRetainedDistance - p_stShooter->xLastDistance) > CSH_C_dDistanceJump
        || p_stShooter->a_ulFlags228[CSH_C_lFlagAgainstWall] != 0) {
        CSH_fn_vSetIAFlag(1, 1, CSH_C_uwIAFlag80);
        fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcLinSpeed, 1, 1, CSH_C_xJumpSpeed);
        fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcTgtSpeed, 1, 1, CSH_C_xJumpSpeed);
    }
    p_stShooter->xLastDistance = p_stShooter->xRetainedDistance;
    if (p_stShooter->a_ulFlags228[CSH_C_lFlagNoAutoSpeed] == 0) {
        MTH_tdxReal xSpeed = (MTH_tdxReal)sqrt(p_stShooter->xRetainedDistance / CSH_C_xAngSpeedDivisor);

        xSpeed = (MTH_tdxReal)(CSH_C_dAngSpeedFactor * xSpeed);
        if (xSpeed > CSH_C_dAngSpeedFactor || CSH_g_bJoy2XActive != 0 || CSH_g_bJoy2YActive != 0)
            xSpeed = CSH_C_xAngSpeedMax;
        else if (xSpeed < CSH_C_xAngSpeedMin)
            xSpeed = CSH_C_xAngSpeedMin;
        fn_ChangeCameraRealParameter(CSH_g_p_stCurrentCineInfo, CSH_C_eProcAngSpeed, 0, 1, xSpeed);
    }
}

/* Viseur : rayon de 200 depuis le dessus de hTarget dans sa visée relevée de xDefaultTheta - xAngle ; perso touché
 * (acteur visé), point touché ou bout du rayon ; direction de visée (variable [4][0]), particule et icône
 * EN: Crosshair: ray of 200 from above hTarget in its aim raised by xDefaultTheta - xAngle; character hit
 * (aimed actor), hit point or end of ray; aiming direction (variable [4][0]), particle and icon */
static void CSH_fn_vMarioAim(CAM_Shooter *p_stShooter)
{
    MTH3D_tdstVector stDir, stOrigin, stVC, stD;
    float a_xMax[3];
    ubiU8 bFound = 0;

    fn_GetPersoSighting(&stDir, p_stShooter->hTarget);
    stDir.xZ = p_stShooter->xDefaultTheta - p_stShooter->xAngle;
    stDir.xX = stDir.xX * CSH_C_xAimRayLength;
    stDir.xY = CSH_C_xAimRayLength * stDir.xY;
    stDir.xZ = CSH_C_xAimRayLength * stDir.xZ;
    CSH_fn_vCopyVector(&stOrigin, p_stShooter->p_stTargetPosition);
    stOrigin.xZ = stOrigin.xZ + CSH_C_xAimHeight;
    fn_CollisionRayCast(p_stShooter->hCamera, &stOrigin, &stDir,
                        CSH_g_lGCubeVersion != 0 ? CSH_C_ulRayFlagGCube : CSH_C_ulRayFlagCharacters);
    if (AI_g_ulCollideRayResultB != NULL) {
        if (AI_g_ulCollideRayResultB->ulTypeOfLinkedObject == CSH_C_ulTypeActor
            && AI_g_ulCollideRayResultB != p_stShooter->hSecondTarget) {
            CSH_fn_vBackAimAtHitActor(p_stShooter);
            bFound = 1;
        } else {
            CSH_fn_vCopyRayHit(&p_stShooter->stCameraPosition);
            *CSH_M_phAimedActor(p_stShooter) = NULL;
        }
    } else {
        p_stShooter->stCameraPosition.xX = stOrigin.xX + stDir.xX;
        p_stShooter->stCameraPosition.xY = stOrigin.xY + stDir.xY;
        p_stShooter->stCameraPosition.xZ = stOrigin.xZ + stDir.xZ;
        *CSH_M_phAimedActor(p_stShooter) = NULL;
    }

    /* viseur à l'écran ; hors de l'écran, icône cachée et visée de hTarget
     * EN: on-screen crosshair; off screen, icon hidden and hTarget's aim */
    fn_vGetViewportCoordAntibug(&stVC, &p_stShooter->stCameraPosition,
                                (GLD_tdstViewportAttributes_ *)p_stShooter->p_stViewport);
    if (stVC.xX < CSH_C_xViewportMin || stVC.xX > CSH_C_xViewportMax || stVC.xY < 0.0f) {
        stVC.xX = CSH_C_xIconHidden;
        stVC.xY = CSH_C_xIconHidden;
        stVC.xZ = 0.0f;
        fn_GetPersoSighting(CSH_M_p_stAimDirection(p_stShooter), p_stShooter->hTarget);
    } else {
        MTH_tdxReal xInv;

        stD.xY = p_stShooter->stCameraPosition.xY - stOrigin.xY;
        stD.xZ = p_stShooter->stCameraPosition.xZ - stOrigin.xZ;
        stD.xX = p_stShooter->stCameraPosition.xX - stOrigin.xX;
        xInv = 1.0f / CSH_fn_xNormSqrOpt(stD.xX, stD.xY, stD.xZ);
        CSH_M_p_stAimDirection(p_stShooter)->xX = xInv * stD.xX;
        CSH_M_p_stAimDirection(p_stShooter)->xY = xInv * stD.xY;
        CSH_M_p_stAimDirection(p_stShooter)->xZ = xInv * stD.xZ;
    }
    R3_CopyWord(&a_xMax[0], &stVC.xX);
    R3_CopyWord(&a_xMax[1], &stVC.xY);
    R3_CopyWord(&a_xMax[2], &stVC.xZ);
    stVC.xX = stVC.xX - p_stShooter->xIconHalfWidth;
    a_xMax[0] = a_xMax[0] + p_stShooter->xIconHalfWidth;
    stVC.xY = stVC.xY - p_stShooter->xIconHalfHeight;
    a_xMax[1] = a_xMax[1] + p_stShooter->xIconHalfHeight;
    if (bFound) {
        AGO_vAddParticle(CSH_C_ulAgoParticleAim, (MTH3D_tdstVector *)&CSH_M_xParam(18),
                         (MTH3D_tdstVector *)&CSH_M_xParam(21), CSH_M_pParamPointer(10), 0.0f);
        AGO_vSetIcon(p_stShooter->lIconViewport, p_stShooter->lIconIndex, &stVC.xX, a_xMax, CSH_C_xIconAlpha,
                     CSH_M_pParamPointer(11));
    } else {
        AGO_vAddParticle(CSH_C_ulAgoParticleAim, (MTH3D_tdstVector *)&CSH_M_xParam(12),
                         (MTH3D_tdstVector *)&CSH_M_xParam(15), CSH_M_pParamPointer(10), 0.0f);
        AGO_vSetIcon(p_stShooter->lIconViewport, p_stShooter->lIconIndex, &stVC.xX, a_xMax, CSH_C_xIconAlphaNoTarget,
                     CSH_M_pParamPointer(10));
    }
}

/* 0x83aa0 — mode « Mario » : caméra libre derrière hTarget ; le second joystick décale la position (et thêta,
 * la direction), rayons contre les murs de part et d'autre, retour derrière hTarget au repos, distance et
 * vitesses d'après thêta ; viseur (hTarget regardant vers la caméra : icône cachée). Rend 3 si la visée latérale
 * bloquée est demandée (variable [3][0]), 0 sinon.
 * EN: "Mario" mode: free camera behind hTarget; the second joystick offsets the position (and theta,
 * the direction), rays against the walls on either side, return behind hTarget at rest, distance and
 * speeds from theta; crosshair (hTarget looking toward the camera: icon hidden). Returns 3 if the blocked
 * side view is requested (variable [3][0]), 0 otherwise. */
ubiS32 fn_MarioMode(CAM_Shooter *p_stShooter)
{
    CSH_fn_vBackResetIfArrived(p_stShooter);
    if (*(ubiS8 *)CSH_M_pDsg(p_stShooter, 3, 0) != 0 && p_stShooter->a_ulFlags228[CSH_C_lFlag11] == 0)
        return CSH_C_lModeToStrafeLock;
    CSH_fn_vBackReadJoysticks(p_stShooter);
    p_stShooter->xDefaultTheta = CSH_M_xParam(2);
    p_stShooter->xMinTheta = CSH_C_xMarioThetaMin;
    p_stShooter->xMaxTheta = CSH_C_xMarioThetaMax;
    p_stShooter->xWantedDistance = CSH_M_xParam(3);
    p_stShooter->xRetainedDistance = CSH_M_xParam(3);
    fn_GetPersoSighting(&p_stShooter->stShiftDirection, p_stShooter->hCamera);
    CSH_fn_vMarioJoyShift(p_stShooter);
    CSH_fn_vMarioShiftDelta(p_stShooter);
    CSH_fn_vMarioComport(p_stShooter);
    CSH_fn_vMarioShiftTarget(p_stShooter);
    if (CSH_g_lGCubeVersion == 0)
        CSH_fn_vMarioJoyTheta(p_stShooter);
    if (p_stShooter->a_ulFlags228[CSH_C_lFlagBehind] == 0)
        CSH_fn_vMarioJoyTurn(p_stShooter);
    if (fn_bCollideWithGround(p_stShooter->hSecondTarget) != 0
        && __builtin_fabsf(p_stShooter->xShiftAngle) > CSH_C_xGroundTurnAngle)
        CSH_fn_vSetIAFlag(1, 1, CSH_C_uwIAFlag80);
    CSH_fn_vMarioWalls(p_stShooter);
    CSH_fn_vMarioGoBehind(p_stShooter);
    CSH_fn_vMarioTheta(p_stShooter);
    CSH_fn_vMarioDistance(p_stShooter);
    CSH_fn_vMarioSetParameters(p_stShooter);
    if (p_stShooter->xShiftAngle < CSH_C_xMinusHalfPi || p_stShooter->xShiftAngle > CSH_C_xHalfPi) {
        AGO_vSetIcon(p_stShooter->lIconViewport, p_stShooter->lIconIndex, &CSH_g_stUpAxis.xX, &CSH_g_stUpAxis.xX, 0.0f,
                     CSH_M_pParamPointer(11));
        fn_GetPersoSighting(CSH_M_p_stAimDirection(p_stShooter), p_stShooter->hTarget);
    } else {
        CSH_fn_vMarioAim(p_stShooter);
    }
    CSH_fn_vCopyVector(&p_stShooter->stLastCameraRealPosition, p_stShooter->p_stCameraRealPosition);
    CSH_fn_vCopyVector(&p_stShooter->stLastShiftDirection, &p_stShooter->stShiftDirection);
    return CSH_C_lModeDone;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiS32 CSH_g_bJoyXActive, CSH_g_bJoyYActive, CSH_g_bJoy2XActive, CSH_g_bJoy2YActive;   /* données+0x1701c8 */
ubiS32 CSH_g_lJoyX, CSH_g_lJoyY, CSH_g_lJoy2X, CSH_g_lJoy2Y;   /* données+0x1701bc */
#endif /* R3_NATIVE */
