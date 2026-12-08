/*
 * ino_ffb.c — module INO (lot systeme) : effets de retour de force (DirectInput du portage). Globales :
 * src/ino/globals.tsv.
 */
#include "ino.h"
#include "../platform/r3_port.h"

#define INO_C_ulDIEFF_POLAR_OBJECTOFFSETS 0x22 /* DIEFF_POLAR | DIEFF_OBJECTOFFSETS */
#define INO_C_ulDI_FFNOMINALMAX 10000
#define INO_C_ulDIEB_NOTRIGGER 0xffffffffu
#define INO_C_ulPreCreatedUnknown40 20

extern ubiU32 INO_g_a2_ulFFBAxes[2];
extern ubiS32 INO_g_a2_lFFBDirection[2];

/* Indice de la description du périphérique (INO_C_lMaxDevices si absent) */
static ubiS16 INO_fn_swFindDeviceDesc(stDevice *p_stDevice)
{
    ubiS16 swIndex;

    for (swIndex = 0; swIndex < INO_C_lMaxDevices && INO_g_a_stDeviceDesc[swIndex].hDevice != p_stDevice; swIndex++)
        ;
    return swIndex;
}

/* Périphérique présent et doté du retour de force ? */
static ubiU8 INO_fn_bHasForceFeedback(stDevice *p_stDevice)
{
    return p_stDevice != NULL && p_stDevice->p_stCaps->bForceFeedback != 0;
}

/* 0x130ed0 — libère les effets du périphérique arrivés à leur fin avant ulTime */
void INO_fn_vForceFeedBackRunTime(ubiU32 ulTime, stDevice *p_stDevice)
{
    INO_tdstFFBEffect *p_stEffect;
    ubiS16 swIndex, swEffect;

    if (!INO_fn_bHasForceFeedback(p_stDevice))
        return;
    swIndex = INO_fn_swFindDeviceDesc(p_stDevice);
    if (swIndex == INO_C_lMaxDevices)
        return;
    for (swEffect = 0; swEffect < INO_C_lNbFFBEffects; swEffect++) {
        p_stEffect = &INO_g_a_stDeviceDesc[swIndex].a3_stEffect[swEffect];
        if (p_stEffect->ulEndTime < ulTime && p_stEffect->p_stEffect != NULL) {
            p_stEffect->p_stEffect->p_stVtbl->p_fnRelease(p_stEffect->p_stEffect);
            p_stEffect->p_stEffect = NULL;
        }
    }
}

/* Envoie la commande ulCommand à chaque périphérique à retour de force, jusqu'au premier échec ; rend le code
 * du dernier envoi (0 : tous réussis) */
static ubiS32 INO_fn_lSendCommandToAllDevices(ubiU32 ulCommand)
{
    ubiS32 lResult = 0;
    ubiS8 scIndex;

    for (scIndex = 0; scIndex < INO_C_lMaxDevices && lResult == 0; scIndex++) {
        INO_tdstDeviceDesc *p_stDesc = &INO_g_a_stDeviceDesc[scIndex];

        if (p_stDesc->hDevice != NULL && p_stDesc->hDevice->p_stCaps->bForceFeedback != 0)
            lResult = p_stDesc->p_stDIDevice->p_stVtbl->p_fnSendForceFeedbackCommand(p_stDesc->p_stDIDevice,
                                                                                    ulCommand);
    }
    return lResult;
}

/* 0x131000 */
void INO_fn_vResumeAllFFBEffectForAllDevice(ubiU32 ulTime)
{
    INO_fn_lSendCommandToAllDevices(INO_C_ulDISFFC_CONTINUE);
}

/* 0x1310d0 — met en pause ; en cas d'échec, arrête plutôt les effets de tous les périphériques */
void INO_fn_vPauseAllFFBEffectForAllDevice(ubiU32 ulTime)
{
    ubiS8 scIndex, scEffect;

    if (INO_fn_lSendCommandToAllDevices(INO_C_ulDISFFC_PAUSE) == 0)
        return;
    for (scIndex = 0; scIndex < INO_C_lMaxDevices; scIndex++) {
        stDevice *p_stDevice = INO_g_a_stDeviceDesc[scIndex].hDevice;

        if (!INO_fn_bHasForceFeedback(p_stDevice))
            continue;
        for (scEffect = 0; scEffect < INO_C_lNbFFBEffects; scEffect++)
            INO_fn_vStopFFBEffect(ulTime, p_stDevice, scEffect);
    }
}

/* 0x131550 — arrête et libère l'effet scEffect (0 à 2) */
void INO_fn_vStopFFBEffect(ubiU32 ulTime, stDevice *p_stDevice, ubiS8 scEffect)
{
    INO_tdstFFBEffect *p_stEffect;
    ubiS16 swIndex;

    if (!INO_fn_bHasForceFeedback(p_stDevice) || scEffect == -1 || !(scEffect < INO_C_lNbFFBEffects))
        return;
    swIndex = INO_fn_swFindDeviceDesc(p_stDevice);
    if (swIndex == INO_C_lMaxDevices)
        return;
    p_stEffect = &INO_g_a_stDeviceDesc[swIndex].a3_stEffect[scEffect];
    p_stEffect->ulEndTime = 0;
    if (p_stEffect->p_stEffect == NULL)
        return;
    if (p_stEffect->p_stEffect->p_stVtbl->p_fnStop(p_stEffect->p_stEffect) < 0)
        return;
    if (p_stEffect->p_stEffect->p_stVtbl->p_fnRelease(p_stEffect->p_stEffect) < 0)
        return;
    p_stEffect->p_stEffect = NULL;
}

/* Effet précréé scEffect (0 à 19) du périphérique, NULL si absent */
static INO_tdstDIEffectObject *INO_fn_p_stGetPreCreatedEffect(stDevice *p_stDevice, ubiS8 scEffect)
{
    ubiS16 swIndex;

    if (!INO_fn_bHasForceFeedback(p_stDevice) || scEffect == -1 || !(scEffect < INO_C_lNbPreCreatedEffects))
        return NULL;
    swIndex = INO_fn_swFindDeviceDesc(p_stDevice);
    if (swIndex == INO_C_lMaxDevices)
        return NULL;
    return INO_g_a_stDeviceDesc[swIndex].a20_stPreCreatedEffect[scEffect].p_stEffect;
}

/* 0x131bd0 */
void INO_fn_vStopPreCreatedFFBEffect(ubiU32 ulTime, stDevice *p_stDevice, ubiS8 scEffect)
{
    INO_tdstDIEffectObject *p_stEffect = INO_fn_p_stGetPreCreatedEffect(p_stDevice, scEffect);

    if (p_stEffect != NULL)
        p_stEffect->p_stVtbl->p_fnStop(p_stEffect);
}

/* 0x131ce0 — lance l'effet une fois */
void INO_fn_vStartPreCreatedFFBEffect(ubiU32 ulTime, stDevice *p_stDevice, ubiS8 scEffect)
{
    INO_tdstDIEffectObject *p_stEffect = INO_fn_p_stGetPreCreatedEffect(p_stDevice, scEffect);

    if (p_stEffect != NULL)
        p_stEffect->p_stVtbl->p_fnStart(p_stEffect, 1, 1);
}

/* Libère l'effet précréé et remet sa description à l'état initial (force constante, deux axes, polaire) */
static void INO_fn_vResetPreCreatedEffect(INO_tdstFFBEffect *p_stEffect)
{
    if (p_stEffect->p_stEffect != NULL)
        p_stEffect->p_stEffect->p_stVtbl->p_fnRelease(p_stEffect->p_stEffect);
    p_stEffect->p_stEffect = NULL;
    p_stEffect->ulEndTime = 0;
    p_stEffect->ulUnknown40 = INO_C_ulPreCreatedUnknown40;
    p_stEffect->stEffect.ulSize = sizeof(INO_tdstDIEffect);
    p_stEffect->stEffect.ulFlags = INO_C_ulDIEFF_POLAR_OBJECTOFFSETS;
    p_stEffect->stEffect.ulSamplePeriod = 0;
    p_stEffect->stEffect.ulGain = INO_C_ulDI_FFNOMINALMAX;
    p_stEffect->stEffect.ulTriggerButton = INO_C_ulDIEB_NOTRIGGER;
    p_stEffect->stEffect.ulTriggerRepeatInterval = 0;
    p_stEffect->stEffect.ulNbAxes = 2;
    p_stEffect->stEffect.a_ulAxes = INO_g_a2_ulFFBAxes;
    p_stEffect->stEffect.a_lDirection = INO_g_a2_lFFBDirection;
    p_stEffect->stEffect.ulTypeSpecificParamsSize = sizeof(p_stEffect->lMagnitude);
    p_stEffect->stEffect.p_vTypeSpecificParams = &p_stEffect->lMagnitude;
    p_stEffect->stEffect.ulStartDelay = 0;
}

/* 0x131df0 */
void INO_fn_vDeleteAllPreCreatedConstantFFBEffectForAllDevices(void)
{
    ubiS16 swIndex, swEffect;

    for (swIndex = 0; swIndex < INO_C_lMaxDevices; swIndex++)
        for (swEffect = 0; swEffect < INO_C_lNbPreCreatedEffects; swEffect++)
            INO_fn_vResetPreCreatedEffect(&INO_g_a_stDeviceDesc[swIndex].a20_stPreCreatedEffect[swEffect]);
}

/* 0x131f30 */
void INO_fn_vDeleteAllPreCreatedConstantFFBEffectForDevice(stDevice *p_stDevice)
{
    ubiS16 swIndex, swEffect;

    if (!INO_fn_bHasForceFeedback(p_stDevice))
        return;
    swIndex = INO_fn_swFindDeviceDesc(p_stDevice);
    if (swIndex == INO_C_lMaxDevices)
        return;
    for (swEffect = 0; swEffect < INO_C_lNbPreCreatedEffects; swEffect++)
        INO_fn_vResetPreCreatedEffect(&INO_g_a_stDeviceDesc[swIndex].a20_stPreCreatedEffect[swEffect]);
}

/* 0x1320c0 */
void INO_fn_vDeletePreCreatedConstantFFBEffect(stDevice *p_stDevice, ubiS8 scEffect)
{
    ubiS16 swIndex;

    if (!INO_fn_bHasForceFeedback(p_stDevice) || scEffect == -1 || !(scEffect < INO_C_lNbPreCreatedEffects))
        return;
    swIndex = INO_fn_swFindDeviceDesc(p_stDevice);
    if (swIndex == INO_C_lMaxDevices)
        return;
    INO_fn_vResetPreCreatedEffect(&INO_g_a_stDeviceDesc[swIndex].a20_stPreCreatedEffect[scEffect]);
}
