/*
 * champs.c — champs du moteur lus ou écrits par l'IA (« perso.champ ») : manette courante (secteur, angle,
 * forces, axes, vecteur global), axe Z absolu, vitesse. Chaque fonction rend 1 (champ traité).
 * EN: champs.c — engine fields read or written by the AI ("perso.field"): current gamepad (sector, angle,
 * forces, axes, global vector), absolute Z axis, speed. Each function returns 1 (field handled).
 */
#include "ai_fn2.h"
#include "../platform/r3_port.h"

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
 * dans des pointeurs nuls, puis lit le « vecteur » à l'adresse 0 (mémoire basse du Mac)
 * EN: absolute axis (three identical copies): the original requests the rotation vectors into null pointers,
 * then reads the "vector" at address 0 (Mac low memory) */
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

/* 0x6be80 — vitesse de la mécanique (vecteur nul sans mécanique)
 * EN: speed from the mechanics (null vector without mechanics) */
ubiU8 fn_ucGetFieldSpeed(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    void *p_stDynam = M_hEngineObject(hSO)->h_Dynam;
    DNM_stDynamics *p_stDynamics;

    p_stParam->eType = AI_C_eGetSetTypeVector;
    if (p_stDynam != NULL) {
        p_stDynamics = fn_p_stDynamGetDynamics(p_stDynam);
        if (p_stDynamics != NULL) {
            /* vitesse précédente (+0x3c en 32 bits) : par le champ, le décalage change en natif
             * EN: previous speed (+0x3c in 32-bit): by field, the offset changes in native */
            p_stParam->uParam.stVector.xX = p_stDynamics->m_stPreviousSpeed.xX;
            p_stParam->uParam.stVector.xY = p_stDynamics->m_stPreviousSpeed.xY;
            p_stParam->uParam.stVector.xZ = p_stDynamics->m_stPreviousSpeed.xZ;
            return AI_C_ucFieldDone;
        }
    }
    p_stParam->uParam.stVector.xX = 0.0f;
    p_stParam->uParam.stVector.xY = 0.0f;
    p_stParam->uParam.stVector.xZ = 0.0f;
    return AI_C_ucFieldDone;
}

/* ---- Lecture générique d'un champ, vitesse et orientation ----
 * EN: ---- Generic read of a field, speed and orientation ---- */

typedef ubiU8 (*AI_tdfnFieldGet)(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam);
typedef void (*AI_tdfnFieldTypeGet)(tdstGetSetParam *p_stParam);

/* 0x741a0 — lit le champ eFieldId du perso dans p_stParam (valeur remise à zéro d'abord) ; si la lecture rend 1,
 * la fonction du type du champ complète la valeur. Rend le résultat de la lecture.
 * EN: reads field eFieldId of the character into p_stParam (value reset to zero first); if the read returns 1,
 * the function of the field's type completes the value. Returns the read result. */
ubiU8 fn_ucGetFieldValue(ubiS32 eFieldId, HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    ubiS32 eFieldType = fn_eGetEngineFieldType(eFieldId);
    AI_tdfnFieldGet p_fnGet = (AI_tdfnFieldGet)fn_p_fn_pGetFieldGetFunctionPtr(eFieldId);
    AI_tdfnFieldTypeGet p_fnTypeGet = (AI_tdfnFieldTypeGet)fn_p_fn_pGetFieldTypeGetFunctionPtr(eFieldType);
    ubiS8 cResult;

    memset(p_stParam, 0, sizeof(p_stParam->uParam.stVector));
    p_stParam->eType = 0;
    cResult = (ubiS8)p_fnGet(hSO, p_stParam);
    if (cResult == AI_C_ucFieldDone)
        p_fnTypeGet(p_stParam);
    return (ubiU8)cResult;
}

/* 0x6bd90 — norme de la vitesse (vitesse précédente de la mécanique ; 0 sans mécanique)
 * EN: magnitude of the speed (previous speed of the mechanics; 0 without mechanics) */
ubiU8 fn_ucGetFieldNormSpeed(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    tdstDynam *p_stDynam = M_hEngineObject(hSO)->h_Dynam;
    DNM_stDynamics *p_stDynamics;
    MTH3D_tdstVector *p_stSpeed;

    p_stParam->eType = AI_C_eGetSetTypeReal;
    if (p_stDynam != NULL && (p_stDynamics = fn_p_stDynamGetDynamics(p_stDynam)) != NULL) {
        p_stSpeed = &p_stDynamics->m_stPreviousSpeed;
        p_stParam->uParam.xValue = (MTH_tdxReal)sqrt(p_stSpeed->xZ * p_stSpeed->xZ +
                                                     (p_stSpeed->xX * p_stSpeed->xX + p_stSpeed->xY * p_stSpeed->xY));
        return AI_C_ucFieldDone;
    }
    p_stParam->uParam.xValue = 0.0f;
    return AI_C_ucFieldDone;
}

/* 0x6bf60 — orientation : direction normée de la position du perso vers le point (0, -1, 0) de son repère
 * EN: orientation: normalized direction from the character's position to point (0, -1, 0) of its frame */
ubiU8 fn_ucGetFieldOrientation(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    MTH3D_tdstVector stDir = {0.0f, -1.0f, 0.0f};
    MTH3D_tdstVector stPos;
    MTH_tdxReal xInvNorm;

    MAT_fn_vApplyOnVertex(&stDir, AI_M_hGlobalMatrix(hSO), &stDir);
    stPos = *AI_M_pstTranslation(AI_M_hGlobalMatrix(hSO));
    stDir.xX = stDir.xX - stPos.xX;
    stDir.xY = stDir.xY - stPos.xY;
    stDir.xZ = stDir.xZ - stPos.xZ;
    xInvNorm = 1.0f / (MTH_tdxReal)sqrt(stDir.xZ * stDir.xZ + (stDir.xX * stDir.xX + stDir.xY * stDir.xY));
    stDir.xX = stDir.xX * xInvNorm;
    stDir.xY = xInvNorm * stDir.xY;
    stDir.xZ = xInvNorm * stDir.xZ;
    p_stParam->uParam.stVector = stDir;
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return AI_C_ucFieldDone;
}
