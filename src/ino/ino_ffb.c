/*
 * ino_ffb.c — module INO (lot systeme) : effets de retour de force (DirectInput du portage). Globales :
 * src/ino/globals.tsv.
 * EN: ino_ffb.c — INO module (systeme batch): force-feedback effects (DirectInput of the port). Globals:
 * src/ino/globals.tsv.
 */
#include "ino.h"
#include "../platform/r3_port.h"

#define INO_C_ulDIEFF_POLAR_OBJECTOFFSETS 0x22 /* DIEFF_POLAR | DIEFF_OBJECTOFFSETS */
#define INO_C_ulDI_FFNOMINALMAX 10000
#define INO_C_ulDIEB_NOTRIGGER 0xffffffffu
#define INO_C_ulPreCreatedEnvelopeSize 20

extern ubiU32 INO_g_a2_ulFFBAxes[2];
extern ubiS32 INO_g_a2_lFFBDirection[2];

/* Indice de la description du périphérique (INO_C_lMaxDevices si absent)
 * EN: Index of the device description (INO_C_lMaxDevices if absent) */
static ubiS16 INO_fn_swFindDeviceDesc(stDevice *p_stDevice)
{
    ubiS16 swIndex;

    for (swIndex = 0; swIndex < INO_C_lMaxDevices && INO_g_a_stDeviceDesc[swIndex].hDevice != p_stDevice; swIndex++)
        ;
    return swIndex;
}

/* Périphérique présent et doté du retour de force ? | EN: Device present and equipped with force feedback? */
static ubiU8 INO_fn_bHasForceFeedback(stDevice *p_stDevice)
{
    return p_stDevice != NULL && p_stDevice->p_stCaps->bForceFeedback != 0;
}

/* 0x130ed0 — libère les effets du périphérique arrivés à leur fin avant ulTime
 * EN: frees the device effects that reached their end before ulTime */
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
 * du dernier envoi (0 : tous réussis)
 * EN: Sends command ulCommand to each force-feedback device, until the first failure; returns the code of
 * the last send (0: all succeeded) */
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

/* 0x1310d0 — met en pause ; en cas d'échec, arrête plutôt les effets de tous les périphériques
 * EN: pauses; on failure, stops the effects of all devices instead */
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

/* 0x131550 — arrête et libère l'effet scEffect (0 à 2) | EN: stops and frees effect scEffect (0 to 2) */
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

/* Effet précréé scEffect (0 à 19) du périphérique, NULL si absent
 * EN: Precreated effect scEffect (0 to 19) of the device, NULL if absent */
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

/* 0x131ce0 — lance l'effet une fois | EN: starts the effect once */
void INO_fn_vStartPreCreatedFFBEffect(ubiU32 ulTime, stDevice *p_stDevice, ubiS8 scEffect)
{
    INO_tdstDIEffectObject *p_stEffect = INO_fn_p_stGetPreCreatedEffect(p_stDevice, scEffect);

    if (p_stEffect != NULL)
        p_stEffect->p_stVtbl->p_fnStart(p_stEffect, 1, 1);
}

/* Libère l'effet précréé et remet sa description à l'état initial (force constante, deux axes, polaire)
 * EN: Frees the precreated effect and resets its description to the initial state (constant force, two axes,
 * polar) */
static void INO_fn_vResetPreCreatedEffect(INO_tdstFFBEffect *p_stEffect)
{
    if (p_stEffect->p_stEffect != NULL)
        p_stEffect->p_stEffect->p_stVtbl->p_fnRelease(p_stEffect->p_stEffect);
    p_stEffect->p_stEffect = NULL;
    p_stEffect->ulEndTime = 0;
    p_stEffect->ulEnvelopeSize = INO_C_ulPreCreatedEnvelopeSize;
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

/* ======================================================================================================
 * Vague 11 : création des effets de force constante, initialisation de DirectInput
 * ======================================================================================================
 * EN: ======================================================================================================
 * Wave 11: creation of constant force effects, DirectInput initialization
 * ====================================================================================================== */

/* Données importées du portage IndirectX, lues par leur entrée du TOC (le banc ne relie pas les données
 * importées) : une version native les remplacera par les GUID eux-mêmes
 * EN: Data imported from the IndirectX port, read through their TOC entry (the test bench does not link
 * imported
 * data): a native version will replace them with the GUIDs themselves */
extern const void *INO_g_p_vIIDDirectInput8;
extern const void *INO_g_p_vGUIDConstantForce;
extern ubiU16 INO_g_uwNbDeviceDesc;
extern ubiU32 INO_g_ulDirectInputVersion;
extern void *INO_g_hWnd;
extern void *INO_g_hInstance;

ubiS32 fn_bEnumDeviceCallback(const void *p_stInstance, void *p_vRef);
ubiS16 INO_fn_wInitAllDevices(void *hInstance, void *hWnd);

#define INO_C_xMagnitudeScale 10000.0f     /* DI_FFNOMINALMAX */
#define INO_C_xMilliseconds 1000.0f
#define INO_C_xMicroseconds 1000000.0f
#define INO_C_ulInfinite 0xFFFFFFFFu       /* INFINITE */
#define INO_C_ulDirectInputVersion 0x800
#define INO_C_ulDI8DevClassAll 0           /* DI8DEVCLASS_ALL */
#define INO_C_ulDIEDFL_AllDevices 0        /* DIEDFL_ALLDEVICES */
#define INO_C_uwErrCreate 2                /* DirectInput8Create a échoué (supposé)
                                            * EN: DirectInput8Create failed (assumed) */

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature (même code que AGO_fn_ulFloatToU32, src/ago)
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation (same code as AGO_fn_ulFloatToU32, src/ago) */
static ubiU32 INO_fn_ulFloatToU32(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* Niveau ramené dans [0, 1] (en double) ; une valeur de 2 ou plus perd d'abord 2
 * EN: Level brought into [0, 1] (in double); a value of 2 or more first loses 2 */
static MTH_tdxReal INO_fn_xClampLevel(MTH_tdxReal xLevel)
{
    double dLevel = xLevel < 2.0f ? (double)xLevel : (double)xLevel - 2.0;

    if (1.0 < dLevel)
        return 1.0f;
    if (0.0 > dLevel)
        return 0.0f;
    return (MTH_tdxReal)dLevel;
}

/* Paramètres de l'effet de force constante : niveau d'attaque xAttack, force xMagnitude, durée xDuration
 * (secondes, négative : sans fin), niveau de fin xFade, montée et descente (secondes) ; l'effet précédent de
 * l'emplacement est libéré, puis l'effet est créé. Rend le résultat de CreateEffect.
 * EN: Parameters of the constant force effect: attack level xAttack, force xMagnitude, duration xDuration
 * (seconds, negative: endless), end level xFade, rise and fall (seconds); the previous effect of the
 * slot is freed, then the effect is created. Returns the result of CreateEffect. */
static ubiS32 INO_fn_lCreateConstantEffect(INO_tdstDeviceDesc *p_stDesc, INO_tdstFFBEffect *p_stEffect,
                                           MTH_tdxReal xAttack, MTH_tdxReal xMagnitude, MTH_tdxReal xDuration,
                                           MTH_tdxReal xFade, MTH_tdxReal xFadeIn, MTH_tdxReal xFadeOut)
{
    if (p_stEffect->p_stEffect != NULL) {
        p_stEffect->p_stEffect->p_stVtbl->p_fnRelease(p_stEffect->p_stEffect);
        p_stEffect->p_stEffect = NULL;
    }
    p_stEffect->lMagnitude = R3_FloatToS32(INO_C_xMagnitudeScale * xMagnitude);
    if (xFadeIn != 0.0f || xFadeOut != 0.0f) {
        p_stEffect->ulAttackLevel = INO_fn_ulFloatToU32(INO_C_xMagnitudeScale * xAttack);
        p_stEffect->ulAttackTime = INO_fn_ulFloatToU32(INO_C_xMicroseconds * xFadeIn);
        if (xDuration < 0.0f) {
            p_stEffect->ulFadeLevel = 0;
            p_stEffect->ulFadeTime = 0;
        } else {
            p_stEffect->ulFadeLevel = INO_fn_ulFloatToU32(INO_C_xMagnitudeScale * xFade);
            p_stEffect->ulFadeTime = INO_fn_ulFloatToU32(INO_C_xMicroseconds * xFadeOut);
        }
    }
    if (xDuration < 0.0f)
        p_stEffect->stEffect.ulDuration = INO_C_ulInfinite;
    else
        p_stEffect->stEffect.ulDuration = INO_fn_ulFloatToU32(INO_C_xMicroseconds * (xDuration + (xFadeIn + xFadeOut)));
    if (xFadeIn != 0.0f || xFadeOut != 0.0f)
        p_stEffect->stEffect.p_stEnvelope = &p_stEffect->ulEnvelopeSize;
    else
        p_stEffect->stEffect.p_stEnvelope = NULL;
    return p_stDesc->p_stDIDevice->p_stVtbl->p_fnCreateEffect(p_stDesc->p_stDIDevice, INO_g_p_vGUIDConstantForce,
                                                             &p_stEffect->stEffect, &p_stEffect->p_stEffect, NULL);
}

/* 0x131690 — crée et lance un effet de force constante dans le premier des trois emplacements terminé à
 * ulTime ; rend l'emplacement, -1 en cas d'échec
 * EN: creates and starts a constant force effect in the first of the three slots finished at
 * ulTime; returns the slot, -1 on failure */
char INO_fn_cCreateAndLaunchConstantFFBEffect(ubiU32 ulTime, stDevice *p_stDevice, MTH_tdxReal x1, MTH_tdxReal x2,
                                              MTH_tdxReal x3, MTH_tdxReal x4, MTH_tdxReal x5, MTH_tdxReal x6)
{
    INO_tdstFFBEffect *p_stEffect;
    MTH_tdxReal xAttack, xMagnitude, xFade, xFadeIn, xFadeOut;
    ubiS16 swIndex, swEffect, swFree = -1;
    ubiS32 lResult;

    if (!INO_fn_bHasForceFeedback(p_stDevice))
        return -1;
    swIndex = INO_fn_swFindDeviceDesc(p_stDevice);
    if (swIndex == INO_C_lMaxDevices)
        return -1;
    for (swEffect = 0; swEffect < INO_C_lNbFFBEffects && swFree == -1; swEffect++) {
        if (INO_g_a_stDeviceDesc[swIndex].a3_stEffect[swEffect].ulEndTime < ulTime)
            swFree = swEffect;
    }
    if (swFree == -1)
        return -1;
    p_stEffect = &INO_g_a_stDeviceDesc[swIndex].a3_stEffect[swFree];
    xAttack = INO_fn_xClampLevel(x1);
    xFadeIn = 0.0f > x2 ? 0.0f : x2;
    xMagnitude = INO_fn_xClampLevel(x3);
    xFade = INO_fn_xClampLevel(x5);
    xFadeOut = 0.0f > x6 ? 0.0f : x6;
    if (x4 < 0.0f)
        p_stEffect->ulEndTime = INO_C_ulInfinite;
    else
        p_stEffect->ulEndTime =
            INO_fn_ulFloatToU32(R3_FMA(INO_C_xMilliseconds, x4 + (xFadeIn + xFadeOut), (MTH_tdxReal)ulTime));
    lResult = INO_fn_lCreateConstantEffect(&INO_g_a_stDeviceDesc[swIndex], p_stEffect, xAttack, xMagnitude, x4, xFade,
                                           xFadeIn, xFadeOut);
    if (lResult >= 0)
        lResult = p_stEffect->p_stEffect->p_stVtbl->p_fnStart(p_stEffect->p_stEffect, 1, 1);
    if (lResult < 0) {
        p_stEffect->ulEndTime = 0;
        return -1;
    }
    return (char)swFree;
}

/* 0x132240 — prépare (sans le lancer) un effet de force constante dans le premier des vingt emplacements
 * libres ; rend l'emplacement, -1 en cas d'échec
 * EN: prepares (without starting it) a constant force effect in the first free one of the twenty
 * slots; returns the slot, -1 on failure */
char INO_fn_cPreCreateConstantFFBEffect(stDevice *p_stDevice, MTH_tdxReal x1, MTH_tdxReal x2, MTH_tdxReal x3,
                                        MTH_tdxReal x4, MTH_tdxReal x5, MTH_tdxReal x6)
{
    INO_tdstFFBEffect *p_stEffect;
    MTH_tdxReal xAttack, xMagnitude, xFade, xFadeIn, xFadeOut;
    ubiS16 swIndex, swEffect, swFree = -1;

    if (!INO_fn_bHasForceFeedback(p_stDevice))
        return -1;
    swIndex = INO_fn_swFindDeviceDesc(p_stDevice);
    if (swIndex == INO_C_lMaxDevices)
        return -1;
    for (swEffect = 0; swEffect < INO_C_lNbPreCreatedEffects && swFree == -1; swEffect++) {
        if (INO_g_a_stDeviceDesc[swIndex].a20_stPreCreatedEffect[swEffect].ulEndTime == 0)
            swFree = swEffect;
    }
    if (swFree == -1)
        return -1;
    p_stEffect = &INO_g_a_stDeviceDesc[swIndex].a20_stPreCreatedEffect[swFree];
    p_stEffect->ulEndTime = INO_C_ulInfinite;   /* emplacement pris | EN: slot taken */
    xAttack = INO_fn_xClampLevel(x1);
    xFadeIn = 0.0f > x2 ? 0.0f : x2;
    xMagnitude = INO_fn_xClampLevel(x3);
    xFade = INO_fn_xClampLevel(x5);
    xFadeOut = 0.0f > x6 ? 0.0f : x6;
    if (INO_fn_lCreateConstantEffect(&INO_g_a_stDeviceDesc[swIndex], p_stEffect, xAttack, xMagnitude, x4, xFade,
                                     xFadeIn, xFadeOut) < 0) {
        p_stEffect->ulEndTime = 0;
        return -1;
    }
    return (char)swFree;
}

/* Description d'un périphérique énuméré (DIDEVICEINSTANCEA, 580 octets : début de INO_tdstDeviceDesc)
 * EN: Description of an enumerated device (DIDEVICEINSTANCEA, 580 bytes: beginning of INO_tdstDeviceDesc) */
typedef struct INO_tdstDIDeviceInstance {
    ubiU32 ulSize;                    /* +0x000 */
    ubiU8 a16_ucGuidInstance[16];     /* +0x004 */
    ubiU8 a16_ucGuidProduct[16];      /* +0x014 */
    ubiU32 ulDevType;                 /* +0x024 type (octet de poids faible) et sous-type
                                       * EN: +0x024 type (low byte) and subtype */
    char szInstanceName[260];         /* +0x028 */
    char szProductName[260];          /* +0x12c */
    ubiU8 a16_ucGuidFFDriver[16];     /* +0x230 */
    ubiU16 uwUsagePage;               /* +0x240 */
    ubiU16 uwUsage;                   /* +0x242 */
} INO_tdstDIDeviceInstance;
_Static_assert(sizeof(INO_tdstDIDeviceInstance) == 580, "DIDEVICEINSTANCEA");
R3_CHECK_OFFSET(INO_tdstDeviceDesc, p_stDIDevice, sizeof(INO_tdstDIDeviceInstance));

/* Types DirectInput 8 de l'octet 0 de dwDevType (DI8DEVTYPE_…)
 * EN: DirectInput 8 types of byte 0 of dwDevType (DI8DEVTYPE_…) */
#define INO_C_ucDI8DevTypeMouse 0x12
#define INO_C_ucDI8DevTypeKeyboard 0x13
#define INO_C_ucDI8DevTypeJoystick 0x14    /* 0x14 à 0x17 : manette, pavé, volant, manche à balai
                                            * EN: to 0x17: gamepad, pad, wheel, joystick */
#define INO_C_ucDI8DevTypeFlight 0x17
#define INO_C_ulDISCL_NonExclusiveForeground 6 /* DISCL_NONEXCLUSIVE | DISCL_FOREGROUND */
#define INO_C_ulDISCL_ExclusiveForeground 5    /* DISCL_EXCLUSIVE | DISCL_FOREGROUND */
#define INO_C_lDIENUM_STOP 0
#define INO_C_lDIENUM_CONTINUE 1

/* Formats de données de DirectInput (c_dfDIMouse…), données importées lues par leur entrée du TOC
 * EN: DirectInput data formats (c_dfDIMouse…), imported data read through their TOC entry */
extern const void *INO_g_p_vDataFormatMouse;
extern const void *INO_g_p_vDataFormatKeyboard;
extern const void *INO_g_p_vDataFormatJoystick;

/* 0x1332e0 — rappel de l'énumération des périphériques : crée le périphérique DirectInput (souris, clavier ou
 * manette), lui donne son format de données et son niveau de coopération avec la fenêtre du jeu, puis range sa
 * description et l'objet dans INO_g_a_stDeviceDesc. Rend 1 (continuer) si le périphérique est gardé, 0 (arrêter
 * l'énumération) sinon. Un périphérique d'un autre type est créé mais jamais libéré (sic : fuite, Release
 * oublié).
 *
 * EN: device enumeration callback: creates the DirectInput device (mouse, keyboard or
 * gamepad), gives it its data format and cooperative level with the game window, then stores its
 * description and the object in INO_g_a_stDeviceDesc. Returns 1 (continue) if the device is kept, 0 (stop
 * the enumeration) otherwise. A device of another type is created but never freed (sic: leak, Release
 * forgotten). */
ubiS32 fn_bEnumDeviceCallback(const void *p_stInstance, void *p_vRef)
{
    const INO_tdstDIDeviceInstance *p_stInst = (const INO_tdstDIDeviceInstance *)p_stInstance;
    INO_tdstDIDeviceObject *p_stDI;
    const void *p_vFormat;
    ubiU32 ulCoopFlags;
    ubiU8 ucType;

    (void)p_vRef;
    if (INO_g_p_stDirectInput->p_stVtbl->p_fnCreateDevice(INO_g_p_stDirectInput, p_stInst->a16_ucGuidInstance, &p_stDI,
                                                         NULL) != 0)
        return INO_C_lDIENUM_STOP;
    ucType = (ubiU8)p_stInst->ulDevType;
    if (ucType == INO_C_ucDI8DevTypeKeyboard) {
        p_vFormat = INO_g_p_vDataFormatKeyboard;
        ulCoopFlags = INO_C_ulDISCL_NonExclusiveForeground;
    } else if (ucType == INO_C_ucDI8DevTypeMouse) {
        p_vFormat = INO_g_p_vDataFormatMouse;
        ulCoopFlags = INO_C_ulDISCL_NonExclusiveForeground;
    } else if (ucType >= INO_C_ucDI8DevTypeJoystick && ucType <= INO_C_ucDI8DevTypeFlight) {
        p_vFormat = INO_g_p_vDataFormatJoystick;
        ulCoopFlags = INO_C_ulDISCL_ExclusiveForeground;
    } else {
        return INO_C_lDIENUM_STOP;
    }
    p_stDI->p_stVtbl->p_fnUnacquire(p_stDI);
    if (p_stDI->p_stVtbl->p_fnSetDataFormat(p_stDI, p_vFormat) != 0) {
        p_stDI->p_stVtbl->p_fnRelease(p_stDI);
        return INO_C_lDIENUM_STOP;
    }
    if (p_stDI->p_stVtbl->p_fnSetCooperativeLevel(p_stDI, INO_g_hWnd, ulCoopFlags) != 0) {
        p_stDI->p_stVtbl->p_fnRelease(p_stDI);
        return INO_C_lDIENUM_STOP;
    }
    R3_MemMove(&INO_g_a_stDeviceDesc[(ubiS16)INO_g_uwNbDeviceDesc], p_stInst, sizeof(INO_tdstDIDeviceInstance));
    INO_g_a_stDeviceDesc[(ubiS16)INO_g_uwNbDeviceDesc].p_stDIDevice = p_stDI;
    INO_g_uwNbDeviceDesc = (ubiU16)((ubiS16)INO_g_uwNbDeviceDesc + 1);
    return INO_C_lDIENUM_CONTINUE;
}

/* 0x133140 — crée l'objet DirectInput 8 (s'il n'existe pas déjà) et énumère les périphériques ; 1 si tout a
 * réussi. Échec de la création : erreur 2, objet et version remis à 0.
 * EN: creates the DirectInput 8 object (if it does not already exist) and enumerates the devices; 1 if
 * everything
 * succeeded. Creation failure: error 2, object and version reset to 0. */
ubiS16 INO_fn_wInitAllDevices(void *hInstance, void *hWnd)
{
    ubiS32 lResult;

    if (INO_g_p_stDirectInput != NULL)
        return 1;
    INO_g_uwNbDeviceDesc = 0;
    lResult = DirectInput8Create(hInstance, INO_C_ulDirectInputVersion, INO_g_p_vIIDDirectInput8,
                                 (void **)&INO_g_p_stDirectInput, NULL);
    INO_g_ulDirectInputVersion = INO_C_ulDirectInputVersion;
    /* l'original distingue DIERR_BETADIRECTINPUTVERSION, DIERR_OLDDIRECTINPUTVERSION, E_INVALIDARG… : tous des
     * échecs ; seul DI_OK réussit
     * EN: the original distinguishes DIERR_BETADIRECTINPUTVERSION, DIERR_OLDDIRECTINPUTVERSION, E_INVALIDARG…: all
     * failures; only DI_OK succeeds */
    if (lResult != 0) {
        INO_g_p_stDirectInput = NULL;
        INO_g_ulDirectInputVersion = 0;
        INO_fn_vUpdateLastError(INO_C_uwErrCreate);
        return 0;
    }
    INO_g_hInstance = hInstance;
    INO_g_hWnd = hWnd;
    memset(INO_g_a_stDeviceDesc, 0, sizeof(INO_g_a_stDeviceDesc));
    return INO_g_p_stDirectInput->p_stVtbl->p_fnEnumDevices(INO_g_p_stDirectInput, INO_C_ulDI8DevClassAll,
                                                           (void *)fn_bEnumDeviceCallback, NULL,
                                                           INO_C_ulDIEDFL_AllDevices) == 0;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
extern char r3n_R3_IMP_GUID_ConstantForce[] __asm__(R3_ASM_NAME("R3_IMP_GUID_ConstantForce"));
extern char r3n_R3_IMP_IID_IDirectInput8A[] __asm__(R3_ASM_NAME("R3_IMP_IID_IDirectInput8A"));
extern char r3n_R3_IMP_c_dfDIJoystick[] __asm__(R3_ASM_NAME("R3_IMP_c_dfDIJoystick"));
extern char r3n_R3_IMP_c_dfDIKeyboard[] __asm__(R3_ASM_NAME("R3_IMP_c_dfDIKeyboard"));
extern char r3n_R3_IMP_c_dfDIMouse[] __asm__(R3_ASM_NAME("R3_IMP_c_dfDIMouse"));
void *INO_g_hInstance;   /* données+0x1ee8dc */
void *INO_g_hWnd;   /* données+0x1ee8d8 */
const void *INO_g_p_vDataFormatJoystick = (void *)r3n_R3_IMP_c_dfDIJoystick;   /* données+0x115c */
const void *INO_g_p_vDataFormatKeyboard = (void *)r3n_R3_IMP_c_dfDIKeyboard;   /* données+0x1160 */
const void *INO_g_p_vDataFormatMouse = (void *)r3n_R3_IMP_c_dfDIMouse;   /* données+0x1164 */
const void *INO_g_p_vGUIDConstantForce = (void *)r3n_R3_IMP_GUID_ConstantForce;   /* données+0x11a4 */
const void *INO_g_p_vIIDDirectInput8 = (void *)r3n_R3_IMP_IID_IDirectInput8A;   /* données+0x1174 */
ubiU16 INO_g_uwNbDeviceDesc;   /* données+0x1e1c78 */
#endif /* R3_NATIVE */
