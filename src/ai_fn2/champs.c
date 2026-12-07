/*
 * champs.c — champs du moteur lus ou écrits par l'IA (« perso.champ ») : manette courante (secteur, angle,
 * forces, axes, vecteur global), axe Z absolu, vitesse. Chaque fonction rend 1 (champ traité).
 */
#include "ai_fn2.h"

#define AI_C_ucFieldDone 1

/* 0x6b290 */
ubiU8 fn_ucSetFieldPadSector(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    IPT_fn_vSetSectorForPadNumber(AI_g_ucCurrentPadNumber, p_stParam->uParam.lValue);
    return AI_C_ucFieldDone;
}

/* 0x6b320 */
ubiU8 fn_ucGetFieldPadSector(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    p_stParam->uParam.lValue = IPT_fn_xGetSectorForPadNumber(AI_g_ucCurrentPadNumber);
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return AI_C_ucFieldDone;
}

/* 0x6b3c0 */
ubiU8 fn_ucSetFieldPadRotationAngle(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    IPT_fn_vSetRotationAngleForPadNumber(AI_g_ucCurrentPadNumber, p_stParam->uParam.xValue);
    return AI_C_ucFieldDone;
}

/* 0x6b450 */
ubiU8 fn_ucGetFieldPadRotationAngle(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    p_stParam->uParam.xValue = IPT_fn_xGetRotationAngleForPadNumber(AI_g_ucCurrentPadNumber);
    p_stParam->eType = AI_C_eGetSetTypeReal;
    return AI_C_ucFieldDone;
}

/* 0x6b500 */
ubiU8 fn_ucSetFieldPadTrueAnalogForce(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    IPT_fn_vSetTrueAnalogForceForPadNumber(AI_g_ucCurrentPadNumber, p_stParam->uParam.xValue);
    return AI_C_ucFieldDone;
}

/* 0x6b590 */
ubiU8 fn_ucGetFieldPadTrueAnalogForce(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    p_stParam->uParam.xValue = IPT_fn_xGetTrueAnalogForceForPadNumber(AI_g_ucCurrentPadNumber);
    p_stParam->eType = AI_C_eGetSetTypeReal;
    return AI_C_ucFieldDone;
}

/* 0x6b640 */
ubiU8 fn_ucSetFieldPadAnalogForce(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    IPT_fn_vSetAnalogForceForPadNumber(AI_g_ucCurrentPadNumber, p_stParam->uParam.xValue);
    return AI_C_ucFieldDone;
}

/* 0x6b6d0 */
ubiU8 fn_ucGetFieldPadAnalogForce(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    p_stParam->uParam.xValue = IPT_fn_xGetAnalogForceForPadNumber(AI_g_ucCurrentPadNumber);
    p_stParam->eType = AI_C_eGetSetTypeReal;
    return AI_C_ucFieldDone;
}

/* 0x6b770 */
ubiU8 fn_ucSetFieldPadVerticalAxis(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    IPT_fn_vSetVAxisForPadNumber(AI_g_ucCurrentPadNumber, (ubiS16)p_stParam->uParam.lValue);
    return AI_C_ucFieldDone;
}

/* 0x6b800 */
ubiU8 fn_ucGetFieldPadVerticalAxis(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    p_stParam->uParam.lValue = (ubiS16)IPT_fn_wGetVAxisForPadNumber(AI_g_ucCurrentPadNumber);
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return AI_C_ucFieldDone;
}

/* 0x6b8b0 */
ubiU8 fn_ucSetFieldPadHorizontalAxis(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    IPT_fn_vSetHAxisForPadNumber(AI_g_ucCurrentPadNumber, (ubiS16)p_stParam->uParam.lValue);
    return AI_C_ucFieldDone;
}

/* 0x6b950 */
ubiU8 fn_ucGetFieldPadHorizontalAxis(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    p_stParam->uParam.lValue = (ubiS16)IPT_fn_vGetHAxisForPadNumber(AI_g_ucCurrentPadNumber);
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return AI_C_ucFieldDone;
}

/* 0x6ba00 */
ubiU8 fn_ucSetFieldPadGlobalVector(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    IPT_fn_vSetGlobalVectorForPadNumber(AI_g_ucCurrentPadNumber, &p_stParam->uParam.stVector);
    return AI_C_ucFieldDone;
}

/* 0x6ba90 */
ubiU8 fn_ucGetFieldPadGlobalVector(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    MTH3D_tdstVector stVector = {0, 0, 0};

    (void)hSO;
    IPT_fn_vGetGlobalVectorForPadNumber(AI_g_ucCurrentPadNumber, &stVector);
    R3_CopyWord(&p_stParam->uParam.stVector.xX, &stVector.xX);
    R3_CopyWord(&p_stParam->uParam.stVector.xY, &stVector.xY);
    R3_CopyWord(&p_stParam->uParam.stVector.xZ, &stVector.xZ);
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return AI_C_ucFieldDone;
}

/* 0x6bb50 0x6bc10 0x6bcd0 — axe absolu (trois copies identiques) : l'original demande les vecteurs de rotation
 * dans des pointeurs nuls, puis lit le « vecteur » à l'adresse 0 (mémoire basse du Mac) */
ubiU8 fn_ucGetFieldAbsoluteAxisZ(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    const volatile ubiU32 *p_ulLowMemory = (const volatile ubiU32 *)0;
    ubiU32 *p_ulDst = (ubiU32 *)&p_stParam->uParam.stVector;

    MAT_fn_vGetRotationVectors(AI_M_hGlobalMatrix(hSO), NULL, NULL, NULL);
    p_ulDst[0] = p_ulLowMemory[0];
    p_ulDst[1] = p_ulLowMemory[1];
    p_ulDst[2] = p_ulLowMemory[2];
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return AI_C_ucFieldDone;
}

/* 0x6be80 — vitesse de la mécanique (vecteur nul sans mécanique) */
ubiU8 fn_ucGetFieldSpeed(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    void *p_stDynam = AI_M_hEngineObject(hSO)->h_Dynam;
    MTH_tdxReal *p_xSpeed;

    p_stParam->eType = AI_C_eGetSetTypeVector;
    if (p_stDynam != NULL) {
        p_xSpeed = (MTH_tdxReal *)fn_p_stDynamGetDynamics(p_stDynam);
        if (p_xSpeed != NULL) {
            p_stParam->uParam.stVector.xX = p_xSpeed[15];   /* +0x3c vitesse (supposé) */
            p_stParam->uParam.stVector.xY = p_xSpeed[16];
            p_stParam->uParam.stVector.xZ = p_xSpeed[17];
            return AI_C_ucFieldDone;
        }
    }
    p_stParam->uParam.stVector.xX = 0.0f;
    p_stParam->uParam.stVector.xY = 0.0f;
    p_stParam->uParam.stVector.xZ = 0.0f;
    return AI_C_ucFieldDone;
}
