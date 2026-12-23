/*
 * port/dinput8.c — DirectInput 8 vu par le jeu (src/ino), servi par l'interface de l'hôte (port/host/r3_host.h).
 *
 * Le jeu parle à des objets COM du portage Mac (IndirectX) : premier mot = table des méthodes, aux places décrites
 * par src/ino/ino.h (en-tête de deux mots propre à CodeWarrior, puis QueryInterface, AddRef, Release…). Les tables
 * ci-dessous gardent ces places (rang = décalage 32 bits / 4) avec des pointeurs natifs.
 *
 * Appareils : un clavier, une souris, et une manette par manette de l'hôte (DI8DEVTYPE_GAMEPAD), avec retour de
 * force si elle sait vibrer (force constante → vibration de l'hôte). Formats de données : seuls c_dfDIKeyboard,
 * c_dfDIMouse et c_dfDIJoystick (états de 256, 16 et 80 octets), reconnus à leur adresse.
 *
 * EN: port/dinput8.c — DirectInput 8 as seen by the game (src/ino), served by the host interface
 * (port/host/r3_host.h).
 *
 * The game talks to COM objects of the Mac port (IndirectX): first word = method table, at the slots described
 * by src/ino/ino.h (two-word header specific to CodeWarrior, then QueryInterface, AddRef, Release…). The tables
 * below keep these slots (index = 32-bit offset / 4) with native pointers.
 *
 * Devices: a keyboard, a mouse, and one gamepad per host gamepad (DI8DEVTYPE_GAMEPAD), with force feedback if
 * it can rumble (constant force → host rumble). Data formats: only c_dfDIKeyboard, c_dfDIMouse and
 * c_dfDIJoystick (states of 256, 16 and 80 bytes), recognized by their address.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "host/r3_host.h"

#define R3_DI_OK 0
#define R3_DIERR_GENERIC ((int32_t)0x80004005)
#define R3_DIERR_INVALIDPARAM ((int32_t)0x80070057)
#define R3_DIERR_NOTFOUND ((int32_t)0x80070002)
#define R3_DIENUM_STOP 0

#define R3_DI8DEVTYPE_MOUSE 0x12
#define R3_DI8DEVTYPE_KEYBOARD 0x13
#define R3_DI8DEVTYPE_GAMEPAD 0x15
#define R3_DIDC_ATTACHED 0x1u
#define R3_DIDC_FORCEFEEDBACK 0x100u
#define R3_DIEFT_CONSTANTFORCE 0x1u
#define R3_DIPROP_RANGE 4
#define R3_DIPROP_DEADZONE 5
#define R3_DISFFC_STOPALL 0x02
#define R3_DISFFC_PAUSE 0x04
#define R3_DISFFC_CONTINUE 0x08

/* ---- Données importées (GUID, formats) : lues par le jeu par leur entrée du TOC (R3_IMP_…) ----
 * EN: ---- Imported data (GUIDs, formats): read by the game through their TOC entry (R3_IMP_…) ---- */
const uint8_t R3_IMP_IID_IDirectInput8A[16] = {0x30, 0x80, 0x79, 0xBF, 0x3A, 0x48, 0xA2, 0x4D,
                                               0xAA, 0x99, 0x5D, 0x64, 0xED, 0x36, 0x97, 0x00};
const uint8_t R3_IMP_GUID_ConstantForce[16] = {0x40, 0xDC, 0x23, 0x13, 0x7A, 0x30, 0xCF, 0x11,
                                               0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00};
const uint32_t R3_IMP_c_dfDIKeyboard[6] = {24, 16, 2, 256, 256, 0};
const uint32_t R3_IMP_c_dfDIMouse[6] = {24, 16, 2, 16, 7, 0};
const uint32_t R3_IMP_c_dfDIJoystick[6] = {24, 16, 1, 80, 44, 0};

static const uint8_t r3_a16_ucGuidKeyboard[16] = {0x80, 0xE8, 0x6F, 0x6F, 0xB6, 0xD9, 0xCF, 0x11,
                                                  0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00};
static const uint8_t r3_a16_ucGuidMouse[16] = {0xE0, 0xA4, 0x2E, 0x6F, 0xB6, 0xD9, 0xCF, 0x11,
                                               0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00};

/* ---- Effet de force constante ---- | EN: ---- Constant force effect ---- */
typedef struct r3_tdstDIEffect {     /* = INO_tdstDIEffectObject */
    void **p_pvVtbl;
    int iPad;
    int32_t lMagnitude;
    uint32_t ulDurationMs;
} r3_tdstDIEffect;

/* DIEFFECT et DICONSTANTFORCE (src/ino/ino.h, INO_tdstDIEffect ; pointeurs natifs)
 * EN: DIEFFECT and DICONSTANTFORCE (src/ino/ino.h, INO_tdstDIEffect; native pointers) */
typedef struct r3_tdstDIEFFECT {
    uint32_t ulSize, ulFlags, ulDuration, ulSamplePeriod, ulGain, ulTriggerButton, ulTriggerRepeatInterval, ulNbAxes;
    uint32_t *a_ulAxes;
    int32_t *a_lDirection;
    void *p_stEnvelope;
    uint32_t ulTypeSpecificParamsSize;
    void *p_vTypeSpecificParams;
    uint32_t ulStartDelay;
} r3_tdstDIEFFECT;

static int32_t r3_lEffectStart(r3_tdstDIEffect *e, uint32_t ulIterations, uint32_t ulFlags)
{
    (void)ulIterations; (void)ulFlags;
    R3HOST_PadRumble(e->iPad, e->lMagnitude, e->ulDurationMs);
    return R3_DI_OK;
}
static int32_t r3_lEffectStop(r3_tdstDIEffect *e)
{
    R3HOST_PadRumbleStop(e->iPad);
    return R3_DI_OK;
}
static uint32_t r3_ulEffectRelease(r3_tdstDIEffect *e)
{
    R3HOST_PadRumbleStop(e->iPad);
    free(e);
    return 0;
}
static void *r3_a15_pvEffectVtbl[15];

/* ---- Appareils ---- | EN: ---- Devices ---- */
typedef enum { R3_eDevKeyboard, R3_eDevMouse, R3_eDevPad } r3_tdeDevKind;

typedef struct r3_tdstDIDevice {     /* = INO_tdstDIDeviceObject */
    void **p_pvVtbl;
    r3_tdeDevKind eKind;
    int iPad;
    int32_t lRangeMin, lRangeMax;    /* DIPROP_RANGE des axes (défaut DirectInput : 0 à 65535)
                                      * EN: DIPROP_RANGE of the axes (DirectInput default: 0 to 65535) */
    uint32_t ulDeadZone;             /* DIPROP_DEADZONE, sur 10000 | EN: DIPROP_DEADZONE, out of 10000 */
    int bAcquired;
} r3_tdstDIDevice;

typedef struct r3_tdstDIDEVCAPS {
    uint32_t ulSize, ulFlags, ulDevType, ulAxes, ulButtons, ulPOVs;
    uint32_t ulFFSamplePeriod, ulFFMinTimeResolution, ulFirmwareRevision, ulHardwareRevision, ulFFDriverVersion;
} r3_tdstDIDEVCAPS;

static uint32_t r3_ulDevRelease(r3_tdstDIDevice *d) { free(d); return 0; }

static int32_t r3_lDevGetCapabilities(r3_tdstDIDevice *d, r3_tdstDIDEVCAPS *p_stCaps)
{
    uint32_t ulSize = p_stCaps->ulSize;
    r3_tdstDIDEVCAPS st;
    memset(&st, 0, sizeof st);
    st.ulSize = ulSize;
    st.ulFlags = R3_DIDC_ATTACHED;
    switch (d->eKind) {
    case R3_eDevKeyboard:
        st.ulDevType = R3_DI8DEVTYPE_KEYBOARD;
        st.ulButtons = 128;
        break;
    case R3_eDevMouse:
        st.ulDevType = R3_DI8DEVTYPE_MOUSE;
        st.ulAxes = 3;
        st.ulButtons = 3;
        break;
    case R3_eDevPad:
        if (d->iPad >= R3HOST_PadCount())
            st.ulFlags = 0;                           /* débranchée | EN: unplugged */
        st.ulDevType = R3_DI8DEVTYPE_GAMEPAD;
        st.ulAxes = (uint32_t)R3HOST_PadNbAxes(d->iPad);
        st.ulButtons = (uint32_t)R3HOST_PadNbButtons(d->iPad);
        st.ulPOVs = 1;
        if (R3HOST_PadHasForceFeedback(d->iPad))
            st.ulFlags |= R3_DIDC_FORCEFEEDBACK;
        break;
    }
    memcpy(p_stCaps, &st, ulSize < sizeof st ? ulSize : sizeof st);
    return R3_DI_OK;
}

/* DIPROPHEADER (taille, taille de l'en-tête, objet, manière), puis DIPROPRANGE (min, max) ou DIPROPDWORD
 * EN: DIPROPHEADER (size, header size, object, how), then DIPROPRANGE (min, max) or DIPROPDWORD */
static int32_t r3_lDevGetProperty(r3_tdstDIDevice *d, uint32_t ulProperty, uint32_t *p_ulHeader)
{
    if (ulProperty == R3_DIPROP_RANGE) {
        p_ulHeader[4] = (uint32_t)d->lRangeMin;
        p_ulHeader[5] = (uint32_t)d->lRangeMax;
        return R3_DI_OK;
    }
    if (ulProperty == R3_DIPROP_DEADZONE) {
        p_ulHeader[4] = d->ulDeadZone;
        return R3_DI_OK;
    }
    return R3_DIERR_INVALIDPARAM;
}

static int32_t r3_lDevSetProperty(r3_tdstDIDevice *d, uint32_t ulProperty, const uint32_t *p_ulHeader)
{
    if (ulProperty == R3_DIPROP_RANGE) {
        d->lRangeMin = (int32_t)p_ulHeader[4];
        d->lRangeMax = (int32_t)p_ulHeader[5];
        return R3_DI_OK;
    }
    if (ulProperty == R3_DIPROP_DEADZONE) {
        d->ulDeadZone = p_ulHeader[4];
        return R3_DI_OK;
    }
    return R3_DI_OK;                                  /* propriétés sans effet ici
                                                       * EN: properties with no effect here */
}

static int32_t r3_lDevAcquire(r3_tdstDIDevice *d)
{
    d->bAcquired = 1;
    if (d->eKind == R3_eDevMouse)
        R3HOST_MouseSetCaptured(1);
    return R3_DI_OK;
}

static int32_t r3_lDevUnacquire(r3_tdstDIDevice *d)
{
    d->bAcquired = 0;
    if (d->eKind == R3_eDevMouse)
        R3HOST_MouseSetCaptured(0);
    return R3_DI_OK;
}

/* Axe de l'hôte (-32768 à 32767) → plage DirectInput de l'appareil, zone morte comprise
 * EN: Host axis (-32768 to 32767) → the device's DirectInput range, dead zone included */
static int32_t r3_lAxis(const r3_tdstDIDevice *d, int32_t lRaw)
{
    int64_t llSpan = (int64_t)d->lRangeMax - d->lRangeMin;
    if (d->ulDeadZone && (lRaw < 0 ? -lRaw : lRaw) * 10000 / 32768 < (int32_t)d->ulDeadZone)
        lRaw = 0;
    return (int32_t)(d->lRangeMin + ((int64_t)lRaw + 32768) * llSpan / 65535);
}

typedef struct r3_tdstDIJOYSTATE {
    int32_t lX, lY, lZ, lRx, lRy, lRz, a2_lSlider[2];
    uint32_t a4_ulPOV[4];
    uint8_t a32_ucButtons[32];
} r3_tdstDIJOYSTATE;

typedef struct r3_tdstDIMOUSESTATE {
    int32_t lX, lY, lZ;
    uint8_t a4_ucButtons[4];
} r3_tdstDIMOUSESTATE;

static int32_t r3_lDevGetDeviceState(r3_tdstDIDevice *d, uint32_t ulSize, void *p_vData)
{
    switch (d->eKind) {
    case R3_eDevKeyboard: {
        uint8_t a256_ucKeys[256];
        R3HOST_KeyboardState(a256_ucKeys);
        memcpy(p_vData, a256_ucKeys, ulSize < 256 ? ulSize : 256);
        return R3_DI_OK;
    }
    case R3_eDevMouse: {
        r3_tdstDIMOUSESTATE st;
        uint32_t ulButtons = R3HOST_MouseButtons();
        memset(&st, 0, sizeof st);
        R3HOST_MouseRelative(&st.lX, &st.lY, &st.lZ);
        for (int i = 0; i < 3; i++)
            st.a4_ucButtons[i] = (ulButtons >> i & 1) ? 0x80 : 0;
        memcpy(p_vData, &st, ulSize < sizeof st ? ulSize : sizeof st);
        return R3_DI_OK;
    }
    case R3_eDevPad: {
        R3HOST_PadState stPad;
        r3_tdstDIJOYSTATE st;
        int32_t *a_lAxes = &st.lX;
        if (d->iPad >= R3HOST_PadCount())
            return R3_DIERR_GENERIC;
        R3HOST_PadGetState(d->iPad, &stPad);
        memset(&st, 0, sizeof st);
        for (int a = 0; a < 6; a++)
            a_lAxes[a] = r3_lAxis(d, stPad.a6_lAxes[a]);
        st.a4_ulPOV[0] = (uint32_t)stPad.lPov;
        st.a4_ulPOV[1] = st.a4_ulPOV[2] = st.a4_ulPOV[3] = 0xFFFFFFFFu;
        for (int b = 0; b < 32; b++)
            st.a32_ucButtons[b] = (stPad.ulButtons >> b & 1) ? 0x80 : 0;
        memcpy(p_vData, &st, ulSize < sizeof st ? ulSize : sizeof st);
        return R3_DI_OK;
    }
    }
    return R3_DIERR_GENERIC;
}

static int32_t r3_lDevSetDataFormat(r3_tdstDIDevice *d, const void *p_stFormat)
{
    const void *p_vExpected = d->eKind == R3_eDevKeyboard ? (const void *)R3_IMP_c_dfDIKeyboard
                              : d->eKind == R3_eDevMouse  ? (const void *)R3_IMP_c_dfDIMouse
                                                          : (const void *)R3_IMP_c_dfDIJoystick;
    return p_stFormat == p_vExpected ? R3_DI_OK : R3_DIERR_INVALIDPARAM;
}

static int32_t r3_lDevSetCooperativeLevel(r3_tdstDIDevice *d, void *hWnd, uint32_t ulFlags)
{
    (void)d; (void)hWnd; (void)ulFlags;
    return R3_DI_OK;
}

static int32_t r3_lDevCreateEffect(r3_tdstDIDevice *d, const void *p_stGUID, r3_tdstDIEFFECT *p_stEffect,
                                   r3_tdstDIEffect **p_p_stOut, void *p_vOuter)
{
    r3_tdstDIEffect *e;
    (void)p_vOuter;
    if (d->eKind != R3_eDevPad || memcmp(p_stGUID, R3_IMP_GUID_ConstantForce, 16) != 0)
        return R3_DIERR_INVALIDPARAM;
    e = calloc(1, sizeof *e);
    e->p_pvVtbl = r3_a15_pvEffectVtbl;
    e->iPad = d->iPad;
    if (p_stEffect) {
        /* DICONSTANTFORCE : lMagnitude ; DIEFFECT.dwGain sur 10000 ; durée en µs (INFINITE : jusqu'à l'arrêt)
         * EN: DICONSTANTFORCE: lMagnitude; DIEFFECT.dwGain out of 10000; duration in µs (INFINITE: until stopped) */
        int32_t lMag = p_stEffect->p_vTypeSpecificParams ? *(const int32_t *)p_stEffect->p_vTypeSpecificParams : 0;
        e->lMagnitude = (int32_t)((int64_t)lMag * (p_stEffect->ulGain ? p_stEffect->ulGain : 10000) / 10000);
        e->ulDurationMs = p_stEffect->ulDuration == 0xFFFFFFFFu ? 0 : p_stEffect->ulDuration / 1000u;
    }
    *p_p_stOut = e;
    return R3_DI_OK;
}

typedef struct r3_tdstDIEFFECTINFOA {
    uint32_t ulSize;
    uint8_t a16_ucGuid[16];
    uint32_t ulEffType, ulStaticParams, ulDynamicParams;
    char szName[260];
} r3_tdstDIEFFECTINFOA;

static int32_t r3_lDevEnumEffects(r3_tdstDIDevice *d, int32_t (*p_fnCallback)(const void *, void *), void *p_vRef,
                                  uint32_t ulEffType)
{
    r3_tdstDIEFFECTINFOA st;
    if (d->eKind != R3_eDevPad || !R3HOST_PadHasForceFeedback(d->iPad))
        return R3_DI_OK;
    if (ulEffType != 0 && (ulEffType & 0xFF) != R3_DIEFT_CONSTANTFORCE)
        return R3_DI_OK;
    memset(&st, 0, sizeof st);
    st.ulSize = sizeof st;
    memcpy(st.a16_ucGuid, R3_IMP_GUID_ConstantForce, 16);
    st.ulEffType = R3_DIEFT_CONSTANTFORCE;
    strcpy(st.szName, "Constant Force");
    p_fnCallback(&st, p_vRef);
    return R3_DI_OK;
}

static int32_t r3_lDevSendForceFeedbackCommand(r3_tdstDIDevice *d, uint32_t ulCommand)
{
    if (d->eKind == R3_eDevPad && (ulCommand & (R3_DISFFC_STOPALL | R3_DISFFC_PAUSE)))
        R3HOST_PadRumbleStop(d->iPad);
    return R3_DI_OK;
}

static int32_t r3_lDevPoll(r3_tdstDIDevice *d) { (void)d; return R3_DI_OK; }
static int32_t r3_lNotImplemented(void) { return R3_DIERR_GENERIC; }
static uint32_t r3_ulAddRef(void) { return 1; }

static void *r3_a29_pvDeviceVtbl[29];

static r3_tdstDIDevice *r3_p_stNewDevice(r3_tdeDevKind eKind, int iPad)
{
    r3_tdstDIDevice *d = calloc(1, sizeof *d);
    d->p_pvVtbl = r3_a29_pvDeviceVtbl;
    d->eKind = eKind;
    d->iPad = iPad;
    d->lRangeMin = 0;
    d->lRangeMax = 65535;
    return d;
}

/* ---- IDirectInput8 ---- */
typedef struct r3_tdstDirectInput {
    void **p_pvVtbl;
} r3_tdstDirectInput;

typedef struct r3_tdstDIDEVICEINSTANCEA {   /* src/ino/ino_ffb.c, INO_tdstDIDeviceInstance (580 octets)
                                             * EN: src/ino/ino_ffb.c, INO_tdstDIDeviceInstance (580 bytes) */
    uint32_t ulSize;
    uint8_t a16_ucGuidInstance[16], a16_ucGuidProduct[16];
    uint32_t ulDevType;
    char szInstanceName[260], szProductName[260];
    uint8_t a16_ucGuidFFDriver[16];
    uint16_t uwUsagePage, uwUsage;
} r3_tdstDIDEVICEINSTANCEA;

static int32_t r3_lCreateDevice(r3_tdstDirectInput *p_stThis, const uint8_t *p_ucGUID, r3_tdstDIDevice **p_p_stDevice,
                                void *p_vOuter)
{
    (void)p_stThis; (void)p_vOuter;
    if (memcmp(p_ucGUID, r3_a16_ucGuidKeyboard, 16) == 0)
        *p_p_stDevice = r3_p_stNewDevice(R3_eDevKeyboard, -1);
    else if (memcmp(p_ucGUID, r3_a16_ucGuidMouse, 16) == 0)
        *p_p_stDevice = r3_p_stNewDevice(R3_eDevMouse, -1);
    else {
        for (int i = 0; i < R3HOST_PadCount(); i++) {
            uint8_t a16_ucGuid[16];
            R3HOST_PadGuid(i, a16_ucGuid);
            if (memcmp(p_ucGUID, a16_ucGuid, 16) == 0) {
                *p_p_stDevice = r3_p_stNewDevice(R3_eDevPad, i);
                return R3_DI_OK;
            }
        }
        *p_p_stDevice = NULL;
        return R3_DIERR_NOTFOUND;
    }
    return R3_DI_OK;
}

static int r3_bEnumOne(int32_t (*p_fnCallback)(const void *, void *), void *p_vRef, const uint8_t *p_ucGuid,
                       uint32_t ulDevType, const char *szName)
{
    r3_tdstDIDEVICEINSTANCEA st;
    memset(&st, 0, sizeof st);
    st.ulSize = sizeof st;
    memcpy(st.a16_ucGuidInstance, p_ucGuid, 16);
    memcpy(st.a16_ucGuidProduct, p_ucGuid, 16);
    st.ulDevType = ulDevType;
    strncpy(st.szInstanceName, szName, sizeof st.szInstanceName - 1);
    strncpy(st.szProductName, szName, sizeof st.szProductName - 1);
    return p_fnCallback(&st, p_vRef) != R3_DIENUM_STOP;
}

static int32_t r3_lEnumDevices(r3_tdstDirectInput *p_stThis, uint32_t ulDevType,
                               int32_t (*p_fnCallback)(const void *, void *), void *p_vRef, uint32_t ulFlags)
{
    (void)p_stThis; (void)ulDevType; (void)ulFlags;
    if (!r3_bEnumOne(p_fnCallback, p_vRef, r3_a16_ucGuidKeyboard, R3_DI8DEVTYPE_KEYBOARD, "Keyboard"))
        return R3_DI_OK;
    if (!r3_bEnumOne(p_fnCallback, p_vRef, r3_a16_ucGuidMouse, R3_DI8DEVTYPE_MOUSE, "Mouse"))
        return R3_DI_OK;
    for (int i = 0; i < R3HOST_PadCount(); i++) {
        uint8_t a16_ucGuid[16];
        R3HOST_PadGuid(i, a16_ucGuid);
        if (!r3_bEnumOne(p_fnCallback, p_vRef, a16_ucGuid, R3_DI8DEVTYPE_GAMEPAD, R3HOST_PadName(i)))
            break;
    }
    return R3_DI_OK;
}

static uint32_t r3_ulDIRelease(r3_tdstDirectInput *p_stThis) { (void)p_stThis; return 0; }
static void *r3_a8_pvDIVtbl[8];
static r3_tdstDirectInput r3_stDirectInput = {r3_a8_pvDIVtbl};

static void r3_vInitVtables(void)
{
    if (r3_a8_pvDIVtbl[4])
        return;
    /* IDirectInput8 : 2 QueryInterface, 3 AddRef, 4 Release, 6 CreateDevice, 7 EnumDevices
     * EN: IDirectInput8: 2 QueryInterface, 3 AddRef, 4 Release, 6 CreateDevice, 7 EnumDevices */
    r3_a8_pvDIVtbl[2] = (void *)r3_lNotImplemented;
    r3_a8_pvDIVtbl[3] = (void *)r3_ulAddRef;
    r3_a8_pvDIVtbl[4] = (void *)r3_ulDIRelease;
    r3_a8_pvDIVtbl[6] = (void *)r3_lCreateDevice;
    r3_a8_pvDIVtbl[7] = (void *)r3_lEnumDevices;
    /* IDirectInputDevice8 (rangs = décalages de src/ino/ino.h / 4)
     * EN: IDirectInputDevice8 (indices = offsets of src/ino/ino.h / 4) */
    for (int i = 0; i < 29; i++)
        r3_a29_pvDeviceVtbl[i] = (void *)r3_lNotImplemented;
    r3_a29_pvDeviceVtbl[3] = (void *)r3_ulAddRef;
    r3_a29_pvDeviceVtbl[4] = (void *)r3_ulDevRelease;
    r3_a29_pvDeviceVtbl[6] = (void *)r3_lDevGetCapabilities;
    r3_a29_pvDeviceVtbl[8] = (void *)r3_lDevGetProperty;
    r3_a29_pvDeviceVtbl[9] = (void *)r3_lDevSetProperty;
    r3_a29_pvDeviceVtbl[10] = (void *)r3_lDevAcquire;
    r3_a29_pvDeviceVtbl[11] = (void *)r3_lDevUnacquire;
    r3_a29_pvDeviceVtbl[12] = (void *)r3_lDevGetDeviceState;
    r3_a29_pvDeviceVtbl[14] = (void *)r3_lDevSetDataFormat;
    r3_a29_pvDeviceVtbl[16] = (void *)r3_lDevSetCooperativeLevel;
    r3_a29_pvDeviceVtbl[21] = (void *)r3_lDevCreateEffect;
    r3_a29_pvDeviceVtbl[22] = (void *)r3_lDevEnumEffects;
    r3_a29_pvDeviceVtbl[25] = (void *)r3_lDevSendForceFeedbackCommand;
    r3_a29_pvDeviceVtbl[28] = (void *)r3_lDevPoll;
    /* IDirectInputEffect : 10 Start, 11 Stop, 14 Release | EN: IDirectInputEffect: 10 Start, 11 Stop, 14 Release */
    for (int i = 0; i < 15; i++)
        r3_a15_pvEffectVtbl[i] = (void *)r3_lNotImplemented;
    r3_a15_pvEffectVtbl[10] = (void *)r3_lEffectStart;
    r3_a15_pvEffectVtbl[11] = (void *)r3_lEffectStop;
    r3_a15_pvEffectVtbl[14] = (void *)r3_ulEffectRelease;
}

int32_t DirectInput8Create(void *hInstance, uint32_t ulVersion, const void *p_stRefIID, void **p_p_vOut, void *p_vOuter)
{
    (void)hInstance; (void)ulVersion; (void)p_vOuter;
    if (memcmp(p_stRefIID, R3_IMP_IID_IDirectInput8A, 16) != 0)
        return R3_DIERR_INVALIDPARAM;
    r3_vInitVtables();
    *p_p_vOut = &r3_stDirectInput;
    return R3_DI_OK;
}
