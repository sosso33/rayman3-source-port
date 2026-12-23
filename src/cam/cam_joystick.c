/*
 * cam_joystick.c — procédure de l'IA « ReadAnalogJoystickMario » : lecture du joystick (ou des touches de
 * direction) d'une manette, ramenée au repère de la caméra du perso de l'ultra-opérateur, et rangée dans les
 * sorties de la manette (IPT_fn_vSetAllOutputValueForPadNumber).
 * Globales : src/cam/globals.tsv.
 *
 * EN: cam_joystick.c — AI procedure "ReadAnalogJoystickMario": reads the stick (or direction keys) of a
 * gamepad, brought into the frame of the camera of the ultra-operator's character, and stored in the
 * gamepad outputs (IPT_fn_vSetAllOutputValueForPadNumber).
 * Globals: src/cam/globals.tsv.
 */
#include "cam.h"
#include "../ipt/ipt.h"
#include "../gam/gam_engine_struct.h"
#include "../platform/r3_port.h"

void GAM_fn_vCheckIfDebugCamera(HIE_tdstSuperObject **p_hCamera);
void IPT_fn_vGetJoystickAxesForPadNumber(ubiU8 ucPad, IPT_tdstEntryElement **p_hAxeX, IPT_tdstEntryElement **p_hAxeY);
void IPT_fn_vGetKeyboardAxesForPadNumber(ubiU8 ucPad, IPT_tdstEntryElement **p_hUp, IPT_tdstEntryElement **p_hDown,
                                         IPT_tdstEntryElement **p_hLeft, IPT_tdstEntryElement **p_hRight,
                                         IPT_tdstEntryElement **p_hSpeed);
void IPT_fn_vGetMinMaxAxeXForPadNumber(ubiU8 ucPad, ubiS8 *p_scMin, ubiS8 *p_scMax);
void IPT_fn_vGetMinMaxAxeYForPadNumber(ubiU8 ucPad, ubiS8 *p_scMin, ubiS8 *p_scMax);
void IPT_fn_vSetMinMaxAxeXForPadNumber(ubiU8 ucPad, ubiS8 scMin, ubiS8 scMax);
void IPT_fn_vSetMinMaxAxeYForPadNumber(ubiU8 ucPad, ubiS8 scMin, ubiS8 scMax);
void IPT_fn_vGetCenterForPadNumber(ubiU8 ucPad, ubiS8 *p_scX, ubiS8 *p_scY);
ubiU8 IPT_fn_bGetKeyboardCancelInertiaForPadNumber(ubiU8 ucPad);
MTH_tdxReal IPT_fn_xGetAnalogForceForPadNumber(ubiU8 ucPad);
void IPT_fn_vSetAllOutputValueForPadNumber(ubiU8 ucPad, MTH3D_tdstVector *p_stVector, ubiS16 swHAxis, ubiS16 swVAxis,
                                           MTH_tdxReal xAnalogForce, MTH_tdxReal xTrueAnalogForce,
                                           MTH_tdxReal xRotationAngle, ubiS32 lSector);
void MAT_fn_vGetRotationVectors(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ,
                                MTH3D_tdstVector *p_stK);
void MAT_fn_vGetRotationVectorBaseJ(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stJ);
void MAT_fn_vGetRotationVectorBaseK(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stK);
void MAT_fn_vSetZRotation(MAT_tdstTransformation *p_stT, MTH_tdxReal xAngle);
void MAT_fn_vComposeWithoutTranslation(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stA,
                                       MAT_tdstTransformation *p_stB);
void HIE_fn_vComputeNewRelativeMatrix(HIE_tdstSuperObject *hSO);
DNM_stDynamics *fn_p_stDynamGetDynamics(tdstDynam *p_stDynam);
void MEC_vImposeRotationMatrix(DNM_stDynamics *p_stDyn, MAT_tdstTransformation *p_stT);

typedef void (*tdfnCheatFunction)(void);
extern tdfnCheatFunction AI_g_a_p_fnCheatFunctions[];
extern ubiU8 AI_g_ucCurrentPadNumber;
extern ubiS32 GAM_g_lRandomPadX;
extern ubiS32 GAM_g_lRandomPadY;
extern MTH_tdxReal AI_g_a_xKeyboardPadX[];
extern MTH_tdxReal AI_g_a_xKeyboardPadY[];

#define AI_C_lCheatRandomPad 3            /* AI_g_a_p_fnCheatFunctions[3] : fnRandomPad
                                           * EN: AI_g_a_p_fnCheatFunctions[3]: fnRandomPad */
#define JOY_C_ucMaxPad 15
#define JOY_C_xKeyboardAxis 100.0f         /* valeur d'une touche de direction | EN: value of a direction key */
#define JOY_C_xWalkFactor 0.5f             /* touche « marcher » : moitié de la course
                                            * EN: "walk" key: half of the range */
#define JOY_C_xInertiaWalk 0.949999988079071f
#define JOY_C_xInertiaRun 0.6000000238418579f
#define JOY_C_xDiagonal 0.7071067690849304f
#define JOY_C_xMaxSquareNorm 8100.0f       /* course maximale : 90 au carré | EN: maximum range: 90 squared */
#define JOY_C_xDegToRad 0.01745329238474369f
#define JOY_C_xRadToDeg 57.295780181884766f
#define JOY_C_xVerticalCos 0.800000011920929f
#define JOY_C_xAlignExponent 0.3
#define JOY_C_xAlignFactor 1.5f
#define JOY_C_xTurnPerMs 9.999999747378752e-05f
#define JOY_C_lModeOff 0
#define JOY_C_lModeVertical 2              /* axes de la caméra (vertical) ; sinon déplacement au sol
                                            * EN: camera axes (vertical); otherwise movement on the ground */

/* Directions rendues dans lSector | EN: Directions returned in lSector */
#define JOY_C_lSectorNone 0
#define JOY_C_lSectorUp 1
#define JOY_C_lSectorRight 2
#define JOY_C_lSectorDown 3
#define JOY_C_lSectorLeft 4

static MTH_tdxReal JOY_fn_xParamToReal(tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        return p_stParam->uParam.xValue;
    return (MTH_tdxReal)p_stParam->uParam.lValue;
}

static int JOY_fn_bIsNull(MTH_tdxReal x)
{
    return (R3_FloatBits(x) & 0x7fffffffu) == 0;
}

static int JOY_fn_bIsNullVector(const MTH3D_tdstVector *p_stV)
{
    return JOY_fn_bIsNull(p_stV->xX) && JOY_fn_bIsNull(p_stV->xY) && JOY_fn_bIsNull(p_stV->xZ);
}

static MTH_tdxReal JOY_fn_xNorm(const MTH3D_tdstVector *p_stV)
{
    return (MTH_tdxReal)sqrt(p_stV->xZ * p_stV->xZ + (p_stV->xX * p_stV->xX + p_stV->xY * p_stV->xY));
}

/* Normalise (sans test de nullité) | EN: Normalizes (without a zero test) */
static void JOY_fn_vNormalize(MTH3D_tdstVector *p_stV)
{
    MTH_tdxReal xInv = 1.0f / JOY_fn_xNorm(p_stV);

    p_stV->xX = p_stV->xX * xInv;
    p_stV->xY = xInv * p_stV->xY;
    p_stV->xZ = xInv * p_stV->xZ;
}

/* Facteur d'inertie élevé au nombre de trames écoulées (1 à 3 ; au-delà, ou 0 et moins : puissance 4)
 * EN: Inertia factor raised to the number of elapsed frames (1 to 3; beyond, or 0 and below: power 4) */
static MTH_tdxReal JOY_fn_xPowFrames(MTH_tdxReal x, ubiS32 lNbFrames)
{
    switch (lNbFrames) {
    case 1:
        return x;
    case 2:
        return x * x;
    case 3:
        return x * (x * x);
    default:
        return (x * x) * (x * x);
    }
}

/* Signe de x (±1, 0 si x est ±0) | EN: Sign of x (±1, 0 if x is ±0) */
static MTH_tdxReal JOY_fn_xSign(MTH_tdxReal x)
{
    if (!JOY_fn_bIsNull(x))
        return R3_BitsFloat((R3_FloatBits(x) & 0x80000000u) | 0x3f800000u);
    return 0.0f;
}

/* min(1, 1.5 · |xCos|^0.3) (la puissance est recalculée quand elle sert)
 * EN: min(1, 1.5 · |xCos|^0.3) (the power is recomputed when it is used) */
static MTH_tdxReal JOY_fn_xAlignFactor(MTH_tdxReal xCos)
{
    if (1.0f < JOY_C_xAlignFactor * (MTH_tdxReal)pow(__builtin_fabsf(xCos), JOY_C_xAlignExponent))
        return 1.0f;
    return JOY_C_xAlignFactor * (MTH_tdxReal)pow(__builtin_fabsf(xCos), JOY_C_xAlignExponent);
}

/* Passe le vecteur (x avant, y : composante sur l'axe Q, z : sur up) dans le repère (Q, Q × up, up)
 * EN: Brings the vector (x forward, y: component on the Q axis, z: on up) into the (Q, Q × up, up) frame */
static void JOY_fn_vToGroundFrame(MTH3D_tdstVector *p_stVec, MTH3D_tdstVector *p_stQ, MTH3D_tdstVector *p_stUp)
{
    MTH3D_tdstVector stR, stV;

    JOY_fn_vNormalize(p_stQ);
    stR.xX = R3_FMS(p_stQ->xY, p_stUp->xZ, p_stQ->xZ * p_stUp->xY);
    stR.xY = R3_FMS(p_stQ->xZ, p_stUp->xX, p_stQ->xX * p_stUp->xZ);
    stR.xZ = R3_FMS(p_stQ->xX, p_stUp->xY, p_stQ->xY * p_stUp->xX);
    stV = *p_stVec;
    p_stVec->xX = R3_FMA(p_stUp->xX, stV.xZ, R3_FMA(stR.xX, stV.xX, p_stQ->xX * stV.xY));
    p_stVec->xY = R3_FMA(p_stUp->xY, stV.xZ, R3_FMA(stR.xY, stV.xX, p_stQ->xY * stV.xY));
    p_stVec->xZ = R3_FMA(p_stUp->xZ, stV.xZ, R3_FMA(stR.xZ, stV.xX, p_stQ->xZ * stV.xY));
}

/* 0x5d0e0 — procédure : lit le joystick analogique de la manette (argument 1) ou, si une touche de direction est
 * enfoncée, le clavier (avec inertie et touche « marcher ») ; arguments suivants : seuil, angle maximal de
 * rotation (degrés), vitesse de rotation, inertie, mode (0 : rien, 2 : repère de la caméra, sinon au sol, le perso
 * tourne vers la direction), rotation autorisée, calcul de la direction (secteur). Le vecteur obtenu, les axes, les
 * forces et l'angle sont rangés dans les sorties de la manette.
 *
 * EN: procedure: reads the analog stick of the gamepad (argument 1) or, if a direction key is pressed, the
 * keyboard (with inertia and "walk" key); following arguments: threshold, maximum rotation angle (degrees),
 * rotation speed, inertia, mode (0: nothing, 2: camera frame, otherwise on the ground, the character turns
 * toward the direction), rotation allowed, computation of the direction (sector). The resulting vector, the
 * axes, the forces and the angle are stored in the gamepad outputs. */
tdstNodeInterpret *fn_p_stReadAnalogJoystickMario(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    HIE_tdstSuperObject *hPerso = NULL;   /* pile à zéro du banc si l'ultra-opérateur ne l'écrit pas
                                           * EN: test bench's zeroed stack if the ultra-operator does not write it */
    tdstCineinfo *p_stCineInfo;
    tdstGetSetParam stParam;
    IPT_tdstEntryElement *hAxeX, *hAxeY, *hUp, *hDown, *hLeft, *hRight, *hWalk;
    ubiS8 scMinX, scMaxX, scMinY, scMaxY, scCenterX, scCenterY;
    ubiU8 bCancelInertia, bKeyboard = 0;
    ubiU8 ucPad;
    ubiS32 lPad, lMode, lRotate, lSector, lNbFrames, lDeltaTime;
    ubiS32 lH, lV;
    MTH_tdxReal xThreshold, xMaxAngle, xTurnSpeed, xInertia;
    MTH_tdxReal xKeyX = 0.0f, xKeyY = 0.0f;
    MTH_tdxReal xForce, xTrueForce, xAngle = 0.0f;
    MTH3D_tdstVector stVec;
    tdstNodeInterpret *p_stNext;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetProcedureUltraOperator(p_stNode[-1].lParam), hSO, &hPerso);
    GAM_fn_vCheckIfDebugCamera(&hPerso);
    p_stCineInfo = M_hEngineObject(hPerso)->h_Cineinfo;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lPad = R3_FloatToS32(JOY_fn_xParamToReal(&stParam));
    AI_g_ucCurrentPadNumber = (ubiU8)lPad;
    if ((ubiU8)lPad > JOY_C_ucMaxPad)
        lPad = 0;
    ucPad = (ubiU8)lPad;
    IPT_fn_vGetJoystickAxesForPadNumber(ucPad, &hAxeX, &hAxeY);
    IPT_fn_vGetKeyboardAxesForPadNumber(ucPad, &hLeft, &hRight, &hUp, &hDown, &hWalk);
    IPT_fn_vGetMinMaxAxeXForPadNumber(ucPad, &scMinX, &scMaxX);
    IPT_fn_vGetMinMaxAxeYForPadNumber(ucPad, &scMinY, &scMaxY);
    IPT_fn_vGetCenterForPadNumber(ucPad, &scCenterX, &scCenterY);
    bCancelInertia = IPT_fn_bGetKeyboardCancelInertiaForPadNumber(ucPad);

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xThreshold = JOY_fn_xParamToReal(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xMaxAngle = JOY_C_xDegToRad * JOY_fn_xParamToReal(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xTurnSpeed = JOY_fn_xParamToReal(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xInertia = JOY_fn_xParamToReal(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lMode = stParam.eType == AI_C_eGetSetTypeReal ? R3_FloatToS32(stParam.uParam.xValue) : stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lRotate = stParam.uParam.lValue;
    p_stNext = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lSector = stParam.uParam.lValue;

    if (lMode == JOY_C_lModeOff) {
        lH = lV = 0;
        lSector = JOY_C_lSectorNone;
        xForce = xTrueForce = xAngle = 0.0f;
        stVec.xZ = 0.0f;
        stVec.xY = 0.0f;
        stVec.xX = 0.0f;
        goto L_Output;
    }

    lDeltaTime = (ubiS32)p_stEngine->ulUsefulDeltaTime;
    lNbFrames = R3_FloatToS32(0.5f + (MTH_tdxReal)lDeltaTime / (1000.0f * p_stEngine->xFrameLength));

    /* touches de direction | EN: direction keys */
    if (hUp != NULL && IPT_fn_bIsValidated(hUp)) {
        bKeyboard = 1;
        xKeyY = xKeyY + -JOY_C_xKeyboardAxis;
    }
    if (hDown != NULL && IPT_fn_bIsValidated(hDown)) {
        bKeyboard = 1;
        xKeyY = xKeyY + JOY_C_xKeyboardAxis;
    }
    if (hRight != NULL && IPT_fn_bIsValidated(hRight)) {
        bKeyboard = 1;
        xKeyX = CAM_fn_bGetMirrorFlag(p_stCineInfo) ? -JOY_C_xKeyboardAxis : JOY_C_xKeyboardAxis;
    }
    if (hLeft != NULL && IPT_fn_bIsValidated(hLeft)) {
        bKeyboard = 1;
        xKeyX = CAM_fn_bGetMirrorFlag(p_stCineInfo) ? JOY_C_xKeyboardAxis + xKeyX : -JOY_C_xKeyboardAxis + xKeyX;
    }
    if (bKeyboard) {
        MTH_tdxReal xKeyInertia;

        if (hWalk != NULL && IPT_fn_bIsValidated(hWalk)) {
            xKeyX = xKeyX * JOY_C_xWalkFactor;
            xKeyY = xKeyY * JOY_C_xWalkFactor;
            xKeyInertia = JOY_C_xInertiaWalk;
        } else {
            xKeyInertia = JOY_C_xInertiaRun;
        }
        if (xKeyX != 0.0f && xKeyY != 0.0f) {
            xKeyX = xKeyX * JOY_C_xDiagonal;
            xKeyY = xKeyY * JOY_C_xDiagonal;
        }
        if (!bCancelInertia) {
            MTH_tdxReal xF = JOY_fn_xPowFrames(xKeyInertia, lNbFrames);

            xKeyX = R3_FMA(xF, AI_g_a_xKeyboardPadX[ucPad] - xKeyX, xKeyX);
            xKeyY = R3_FMA(xF, AI_g_a_xKeyboardPadY[ucPad] - xKeyY, xKeyY);
        }
        lH = R3_FloatToS32(xKeyX);
        lV = R3_FloatToS32(xKeyY);
    } else {
        lH = hAxeX != NULL ? R3_FloatToS32(IPT_fn_xGetAnalogicValue(hAxeX)) : 0;
        lV = hAxeY != NULL ? R3_FloatToS32(IPT_fn_xGetAnalogicValue(hAxeY)) : 0;
        if (CAM_fn_bGetMirrorFlag(p_stCineInfo))
            lH = -lH;
    }
    AI_g_a_xKeyboardPadX[ucPad] = xKeyX;
    AI_g_a_xKeyboardPadY[ucPad] = xKeyY;
    if (lMode == JOY_C_lModeVertical) {
        xTurnSpeed = 0.0f;
        lRotate = 0;
    }

    if (!bKeyboard) {
        /* étalonnage du joystick : bornes élargies aux valeurs lues, puis valeurs ramenées à ±100 autour du
         * centre
         * EN: stick calibration: bounds widened to the values read, then values brought to ±100 around the center */
        if ((ubiS16)lV > scMaxY)
            scMaxY = (ubiS8)lV;
        else if ((ubiS16)lV < scMinY)
            scMinY = (ubiS8)lV;
        if ((ubiS16)lH > scMaxX)
            scMaxX = (ubiS8)lH;
        else if ((ubiS16)lH < scMinX)
            scMinX = (ubiS8)lH;
        IPT_fn_vSetMinMaxAxeXForPadNumber(ucPad, scMinX, scMaxX);
        IPT_fn_vSetMinMaxAxeYForPadNumber(ucPad, scMinY, scMaxY);
        lH = lH - scCenterX;
        lV = lV - scCenterY;
        if (lH > 0)
            lH = (lH * 100) / (scMaxX - scCenterX);
        else if (lH < 0)
            lH = (lH * -100) / (scMinX - scCenterX);
        if (lV > 0)
            lV = (lV * 100) / (scMaxY - scCenterY);
        else if (lV < 0)
            lV = (lV * -100) / (scMinY - scCenterY);
        GAM_g_lRandomPadX = lH;
        GAM_g_lRandomPadY = lV;
        /* sic : les deux codes de triche appellent fnRandomPad ([3]) ; le second (+0x08) devait sans doute
         * appeler fnInvertPad ([2])
         * EN: sic: both cheat codes call fnRandomPad ([3]); the second (+0x08) was probably meant to call
         * fnInvertPad
         * ([2]) */
        if (AI_g_stCheatCodes.bCheat678 != 0)
            AI_g_a_p_fnCheatFunctions[AI_C_lCheatRandomPad]();
        if (AI_g_stCheatCodes.bCheat677 != 0)
            AI_g_a_p_fnCheatFunctions[AI_C_lCheatRandomPad]();
        lH = GAM_g_lRandomPadX;
        lV = GAM_g_lRandomPadY;
        {
            MTH_tdxReal xSquare = (MTH_tdxReal)(lH * lH + lV * lV);

            if (xSquare > JOY_C_xMaxSquareNorm) {
                MTH_tdxReal xNorm = (MTH_tdxReal)sqrt(xSquare);

                lH = R3_FloatToS32((MTH_tdxReal)(lH * 100) / xNorm);
                lV = R3_FloatToS32((MTH_tdxReal)(lV * 100) / xNorm);
            }
        }
    }

    stVec.xX = (MTH_tdxReal)(-lH);
    if (lMode == JOY_C_lModeVertical) {
        stVec.xY = 0.0f;
        stVec.xZ = (MTH_tdxReal)(-lV);
    } else {
        stVec.xZ = 0.0f;
        stVec.xY = (MTH_tdxReal)lV;
    }
    xTrueForce = JOY_fn_xNorm(&stVec);
    {
        MTH_tdxReal xPadForce = IPT_fn_xGetAnalogForceForPadNumber(ucPad);

        if (!(xTrueForce > xThreshold)) {
            xTrueForce = 0.0f;
            lRotate = 0;
            stVec.xZ = 0.0f;
            stVec.xY = 0.0f;
            stVec.xX = 0.0f;
        }
        if (xInertia > 0.0f) {
            xForce = R3_FMA(JOY_fn_xPowFrames(xInertia, lNbFrames), xPadForce - xTrueForce, xTrueForce);
            if (xForce - xTrueForce > xThreshold) {
                lRotate = 0;
                stVec.xZ = 0.0f;
                stVec.xY = 0.0f;
                stVec.xX = 0.0f;
            }
        } else {
            xForce = xTrueForce;
        }
    }
    if (xForce < xThreshold) {
        lH = lV = 0;
        lSector = JOY_C_lSectorNone;
        xAngle = 0.0f;
        stVec.xZ = 0.0f;
        stVec.xY = 0.0f;
        stVec.xX = 0.0f;
        goto L_Output;
    }

    if (lMode == JOY_C_lModeVertical) {
        /* repère de la caméra : chaque axe pondéré par son alignement avec celui du perso
         * EN: camera frame: each axis weighted by its alignment with the character's */
        MTH3D_tdstVector stI, stJ, stK, stCamI, stCamJ, stCamK;
        MTH_tdxReal xCos, xFactorX, xFactorZ, xX, xZ;

        if (!JOY_fn_bIsNullVector(&stVec)) {
            MTH_tdxReal xInv = 1.0f / JOY_fn_xNorm(&stVec);

            stVec.xX = stVec.xX * xInv;
            stVec.xY = xInv * stVec.xY;
            stVec.xZ = xInv * stVec.xZ;
            stVec.xX = stVec.xX * xForce;
            stVec.xY = xForce * stVec.xY;
            stVec.xZ = xForce * stVec.xZ;
        }
        MAT_fn_vGetRotationVectors(hSO->hGlobalMatrix, &stI, &stJ, &stK);
        MAT_fn_vGetRotationVectors(hPerso->hGlobalMatrix, &stCamI, &stCamJ, &stCamK);
        xCos = R3_FMA(stI.xZ, stCamI.xZ, R3_FMA(stI.xX, stCamI.xX, stI.xY * stCamI.xY));
        xFactorX = JOY_fn_xSign(xCos) * JOY_fn_xAlignFactor(xCos);
        xCos = R3_FMA(stK.xZ, stCamK.xZ, R3_FMA(stK.xX, stCamK.xX, stK.xY * stCamK.xY));
        xFactorZ = JOY_fn_xSign(xCos) * JOY_fn_xAlignFactor(xCos);
        xX = xFactorX * stVec.xX;
        xZ = xFactorZ * stVec.xZ;
        xAngle = 0.0f;
        stVec.xY = stI.xY * xX + stK.xY * xZ;
        stVec.xZ = stI.xZ * xX + stK.xZ * xZ;
        stVec.xX = stI.xX * xX + stK.xX * xZ;
    } else {
        /* au sol : direction horizontale vers le perso suivi par la caméra (ou axe de la caméra)
         * EN: on the ground: horizontal direction toward the character followed by the camera (or camera axis) */
        MTH3D_tdstVector stUp = { 0.0f, 0.0f, 1.0f };
        MTH3D_tdstVector stQ, stJ, stN;
        MAT_tdstTransformation *p_stCamMatrix = hPerso->hGlobalMatrix;
        MAT_tdstTransformation *p_stMatrix = hSO->hGlobalMatrix;
        ubiU8 bNull;
        MTH_tdxReal xCos, xSin;

        stQ.xX = p_stCamMatrix->stTransformMatrix.stCol_3.xX - p_stMatrix->stTransformMatrix.stCol_3.xX;
        stQ.xY = p_stCamMatrix->stTransformMatrix.stCol_3.xY - p_stMatrix->stTransformMatrix.stCol_3.xY;
        stQ.xZ = p_stCamMatrix->stTransformMatrix.stCol_3.xZ - p_stMatrix->stTransformMatrix.stCol_3.xZ;
        if (JOY_fn_bIsNullVector(&stQ)) {
            bNull = 1;
        } else {
            bNull = 0;
            JOY_fn_vNormalize(&stQ);
        }
        if (bNull || lV < 0 || __builtin_fabsf(stQ.xZ) > JOY_C_xVerticalCos) {
            /* axe J de la caméra (K s'il est vertical), à plat
             * EN: J axis of the camera (K if it is vertical), flattened */
            MAT_fn_vGetRotationVectorBaseJ(hPerso->hGlobalMatrix, &stQ);
            stQ.xZ = 0.0f;
            if (JOY_fn_bIsNullVector(&stQ)) {
                MAT_fn_vGetRotationVectorBaseK(hPerso->hGlobalMatrix, &stQ);
                stQ.xZ = 0.0f;
            }
        } else {
            /* direction du perso vers la caméra, à plat | EN: direction from the character to the camera, flattened */
            stQ.xZ = 0.0f;
            if (JOY_fn_bIsNullVector(&stQ)) {
                MAT_fn_vGetRotationVectorBaseK(hPerso->hGlobalMatrix, &stQ);
                stQ.xZ = 0.0f;
                if (JOY_fn_bIsNullVector(&stQ))
                    goto L_Output;
            }
        }
        JOY_fn_vToGroundFrame(&stVec, &stQ, &stUp);
        if (JOY_fn_bIsNullVector(&stVec))
            goto L_Output;
        {
            MTH_tdxReal xInv = 1.0f / JOY_fn_xNorm(&stVec);

            stVec.xX = stVec.xX * xInv;
            stVec.xY = xInv * stVec.xY;
            stVec.xZ = xInv * stVec.xZ;
        }
        /* angle entre la direction voulue et l'avant du perso (-J, à plat)
         * EN: angle between the wanted direction and the front of the character (-J, flattened) */
        MAT_fn_vGetRotationVectorBaseJ(hSO->hGlobalMatrix, &stJ);
        stN.xX = -stJ.xX;
        stN.xY = -stJ.xY;
        stN.xZ = 0.0f;
        if (JOY_fn_bIsNullVector(&stN))
            goto L_Output;
        {
            MTH_tdxReal xInv = 1.0f / JOY_fn_xNorm(&stN);

            stN.xY = xInv * stN.xY;
            stN.xX = stN.xX * xInv;
            stN.xZ = xInv * stN.xZ;
        }
        xCos = R3_FMA(stN.xZ, stVec.xZ, R3_FMA(stN.xX, stVec.xX, stN.xY * stVec.xY));
        if (xCos > 1.0f)
            xCos = 1.0f;
        else if (xCos < -1.0f)
            xCos = -1.0f;
        xAngle = (MTH_tdxReal)acos(xCos);
        xSin = R3_FMS(stN.xX, stVec.xY, stN.xY * stVec.xX);
        if (xSin < 0.0f)
            xAngle = -xAngle;
        stVec.xX = xForce * stVec.xX;
        stVec.xY = xForce * stVec.xY;
        stVec.xZ = xForce * stVec.xZ;
        if (lRotate != 0 && !JOY_fn_bIsNull(xTurnSpeed)) {
            /* le perso tourne vers la direction, d'un angle borné par la vitesse de rotation
             * EN: the character turns toward the direction, by an angle bounded by the rotation speed */
            MTH_tdxReal xTurn = (JOY_C_xTurnPerMs * (MTH_tdxReal)lDeltaTime) * (xTurnSpeed * (xAngle * xForce));

            xTurn = (__builtin_fabsf(xAngle) - __builtin_fabsf(xTurn) >= 0.0f) ? xTurn : xAngle;
            if (__builtin_fabsf(xTurn) > xMaxAngle && !JOY_fn_bIsNull(xTrueForce) && lRotate == 1) {
                MAT_tdstTransformation *p_stPersoMatrix = hSO->hGlobalMatrix;
                tdstDynam *p_stDynam = M_hEngineObject(hSO)->h_Dynam;

                if (p_stPersoMatrix != NULL) {
                    MAT_tdstTransformation stRotation;

                    MAT_fn_vSetZRotation(&stRotation, xTurn);
                    MAT_fn_vComposeWithoutTranslation(p_stPersoMatrix, &stRotation, p_stPersoMatrix);
                    HIE_fn_vComputeNewRelativeMatrix(hSO);
                    if (p_stDynam != NULL && fn_p_stDynamGetDynamics(p_stDynam) != NULL)
                        MEC_vImposeRotationMatrix(fn_p_stDynamGetDynamics(p_stDynam), p_stPersoMatrix);
                }
            }
        }
        xAngle = xAngle * JOY_C_xRadToDeg;
    }

    /* direction principale (secteur) | EN: main direction (sector) */
    if (lSector != 0) {
        if (lMode == JOY_C_lModeVertical) {
            if (lH > lV)
                lSector = lH > -lV ? JOY_C_lSectorRight : JOY_C_lSectorUp;
            else
                lSector = lH > -lV ? JOY_C_lSectorDown : JOY_C_lSectorLeft;
        } else {
            MTH_tdxReal xAbs = __builtin_fabsf(xAngle);

            if (!(xAbs > 45.0f))
                lSector = JOY_C_lSectorUp;
            else if (!(xAbs < 135.0f))
                lSector = JOY_C_lSectorDown;
            else if (xAngle > 0.0f)
                lSector = JOY_C_lSectorLeft;
            else
                lSector = JOY_C_lSectorRight;
        }
    }

L_Output:
    IPT_fn_vSetAllOutputValueForPadNumber(ucPad, &stVec, (ubiS16)lH, (ubiS16)lV, xForce, xTrueForce, xAngle, lSector);
    return p_stNext;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
MTH_tdxReal AI_g_a_xKeyboardPadX[16];   /* données+0x16f370 */
MTH_tdxReal AI_g_a_xKeyboardPadY[16];   /* données+0x16f330 */
ubiU8 AI_g_ucCurrentPadNumber;   /* données+0x16faf0 */
#endif /* R3_NATIVE */
