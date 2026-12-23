/*
 * ino_dev.c — module INO, lot affsys : périphériques DirectInput (portage IndirectX) : initialisation, lecture
 * des caractéristiques (boutons, axes, retour de force), destruction, conversion d'une touche en caractère.
 * Les méthodes DirectInput sont appelées par leurs tables (INO_tdstDIDeviceVtbl, INO_tdstDirectInputVtbl : ino.h).
 * Globales : src/ino/globals.tsv.
 *
 * EN: ino_dev.c — INO module, affsys batch: DirectInput devices (IndirectX port): initialization, reading of
 * characteristics (buttons, axes, force feedback), destruction, conversion of a key to a character.
 * DirectInput methods are called through their tables (INO_tdstDIDeviceVtbl, INO_tdstDirectInputVtbl:
 * ino.h).
 * Globals: src/ino/globals.tsv.
 */
#include "ino.h"
#include "../platform/r3_port.h"

/* ---- Structures de DirectInput 8 (dinput.h) ---- | EN: ---- DirectInput 8 structures (dinput.h) ---- */

/* DIDEVCAPS (44 octets) ; DIDEVCAPS_DX3 en est le début (24 octets)
 * EN: DIDEVCAPS (44 bytes); DIDEVCAPS_DX3 is its beginning (24 bytes) */
typedef struct INO_tdstDIDevCaps {
    ubiU32 ulSize;                    /* +0x00 */
    ubiU32 ulFlags;                   /* +0x04 DIDC_… */
    ubiU32 ulDevType;                 /* +0x08 type (octet 0) et sous-type (octet 1)
                                       * EN: +0x08 type (byte 0) and subtype (byte 1) */
    ubiU32 ulAxes;                    /* +0x0c */
    ubiU32 ulButtons;                 /* +0x10 */
    ubiU32 ulPOVs;                    /* +0x14 */
    ubiU32 ulFFSamplePeriod;          /* +0x18 (DIDEVCAPS seulement) | EN: +0x18 (DIDEVCAPS only) */
    ubiU32 ulFFMinTimeResolution;
    ubiU32 ulFirmwareRevision;
    ubiU32 ulHardwareRevision;
    ubiU32 ulFFDriverVersion;         /* +0x28 */
} INO_tdstDIDevCaps;
_Static_assert(sizeof(INO_tdstDIDevCaps) == 44, "DIDEVCAPS");

/* DIPROPHEADER suivi d'un DWORD (DIPROPDWORD) ou d'un intervalle (DIPROPRANGE)
 * EN: DIPROPHEADER followed by a DWORD (DIPROPDWORD) or a range (DIPROPRANGE) */
typedef struct INO_tdstDIPropRange {
    ubiU32 ulSize;                    /* +0x00 */
    ubiU32 ulHeaderSize;              /* +0x04 */
    ubiU32 ulObj;                     /* +0x08 */
    ubiU32 ulHow;                     /* +0x0c */
    ubiS32 lMin;                      /* +0x10 (DIPROPDWORD : dwData) | EN: +0x10 (DIPROPDWORD: dwData) */
    ubiS32 lMax;                      /* +0x14 */
} INO_tdstDIPropRange;

#define INO_C_ulDIDevCapsDX3Size 24
#define INO_C_ulDIDevCapsSize 44
#define INO_C_ulDirectInputVersionDX3 0x0300
#define INO_C_ulDIDC_ATTACHED 0x00000001u
#define INO_C_ulDIDC_FORCEFEEDBACK 0x00000100u
#define INO_C_ulDIEFT_CONSTANTFORCE 0x00000001u
#define INO_C_ulDIPROP_RANGE 4
#define INO_C_ulDIPROP_DEADZONE 5
#define INO_C_ulDIPH_DEVICE 0
#define INO_C_ulDIPH_BYOFFSET 1
#define INO_C_ulDIPropHeaderSize 16
#define INO_C_ulDIPropDwordSize 20
#define INO_C_ulDIPropRangeSize 24
#define INO_C_ulJoystickDeadZone 1000          /* 10 % de l'amplitude | EN: 10% of the range */
#define INO_C_ulDIEFF_CARTESIAN_OBJECTOFFSETS 0x22
#define INO_C_ulDI_FFNOMINALMAX 10000
#define INO_C_ulFFBEffectUnknown40 20

#define INO_C_lDIERR_OBJECTNOTFOUND ((ubiS32)0x80070002)
#define INO_C_lDIERR_INPUTLOST ((ubiS32)0x8007001E)
#define INO_C_lDIERR_NOTINITIALIZED ((ubiS32)0x80000003)   /* (supposé) */

/* Types de périphérique du moteur (stDevice.uwType) | EN: Engine device types (stDevice.uwType) */
#define INO_C_uwTypeMouseDevice 18
#define INO_C_uwTypeKeyboardDevice 19
#define INO_C_uwTypeJoystickDevice 20

/* Types DirectInput 8 (DI8DEVTYPE_…, octet 0 de dwDevType)
 * EN: DirectInput 8 types (DI8DEVTYPE_…, byte 0 of dwDevType) */
#define INO_C_ucDI8DevTypeJoystick 0x14
#define INO_C_ucDI8DevTypeGamepad 0x15
#define INO_C_ucDI8DevTypeDriving 0x16
#define INO_C_ucDI8DevTypeFlight 0x17
#define INO_C_ucDI8DevType1stPerson 0x18

/* Erreurs signalées (INO_fn_vUpdateLastError) | EN: Reported errors (INO_fn_vUpdateLastError) */
#define INO_C_uwErrDirectInput 3
#define INO_C_uwErrCaps 8
#define INO_C_uwErmModuleErrorDev 6
#define INO_C_uwErrNotInit 4
#define INO_C_uwErrTooManyDevices 5
#define INO_C_uwErrUnknownDevice 7


#define VK_SHIFT 0x10
#define VK_CONTROL 0x11
#define VK_MENU 0x12
#define VK_CAPITAL 0x14
#define VK_NUMLOCK 0x90
#define VK_F1 0x70
#define VK_F24 0x87
#define DIK_LSHIFT 0x2a
#define DIK_RSHIFT 0x36
#define DIK_LCONTROL 0x1d
#define DIK_RCONTROL 0x9d
#define DIK_LMENU 0x38
#define DIK_RMENU 0xb8
#define DIK_NUMPAD7 0x47
#define DIK_DECIMAL 0x53
#define DIK_DIVIDE 0xb5

/* ---- Globales ---- | EN: ---- Globals ---- */
extern INO_tdstDIDevCaps INO_g_stDIDevCapsDX3;
extern INO_tdstDIDevCaps INO_g_stDIDevCaps;
extern ubiU32 INO_g_ulDirectInputVersion;
extern ubiS16 INO_g_swMmgInitDone;
extern ubiS16 INO_g_swErmInitDone;
extern ubiU32 INO_g_ulUnknown1ee8fc;
extern ubiU8 INO_g_a256_ucKeyState[256];
extern void *INO_g_hKeyboardLayout;
extern ubiU8 INO_g_a256_ucNumPadVirtualKey[256];
extern ubiU8 Mmg_g_ucModuleId;
extern ubiU32 INO_g_a2_ulFFBAxes[2];
extern ubiS32 INO_g_a2_lFFBDirection[2];

/* ---- Fonctions d'autres modules (ou de INO) appelées ----
 * EN: ---- Functions of other modules (or of INO) called ---- */
ubiU8 Erm_fn_ucInitErrMsg(void);
void Mmg_fn_v_InitMmg(ubiU8 ucModuleId, ubiU8 ucNbBlocks, ubiU32 ulUnused);
void Mmg_fn_v_SetModeAlloc(ubiU8 ucModuleId, ubiU8 ucBlockId, ubiU8 ucChannel);
void fn_vGenFree(void *p_vBlock, ubiU8 ucChannel);
void *fn_p_vGenAlloc(ubiU32 ulSize, ubiU8 ucChannel);
ubiS16 INO_fn_wInitAllDevices(void *hInstance, void *hWnd);
ubiS16 INO_fn_wInitJoystickCaps(stDevice *p_stDevice);
ubiS16 INO_fn_wInitKeyboardCaps(stDevice *p_stDevice);
ubiS16 INO_fn_wInitMouseCaps(stDevice *p_stDevice);
ubiU32 INO_fn_wFillDeviceCaps(stDevice *p_stDevice);
ubiS16 INO_fn_wDestroyDevice(stDevice *p_stDevice);
ubiS32 INO_fn_bEnumEffectsProc(const void *p_stEffectInfo, void *p_vRef);

#define INO_C_ulMmgModuleSize 100000        /* taille passée à Mmg_fn_v_InitMmg | EN: size passed to Mmg_fn_v_InitMmg */
#define INO_C_ucMmgNbBlocks 4

/* Rang de la description du périphérique (INO_C_lMaxDevices s'il n'en a pas)
 * EN: Index of the device description (INO_C_lMaxDevices if it has none) */
static ubiS16 INO_fn_wFindDesc(stDevice *p_stDevice)
{
    INO_tdstDeviceDesc *p_stDesc = INO_g_a_stDeviceDesc;
    ubiS16 i;

    for (i = 0; i < INO_C_lMaxDevices; i++, p_stDesc++)
        if (p_stDesc->hDevice == p_stDevice)
            break;
    return i;
}

/* 0x132c00 : rappel de l'énumération des effets : il en existe au moins un
 * EN: effect enumeration callback: at least one exists */
ubiS32 INO_fn_bEnumEffectsProc(const void *p_stEffectInfo, void *p_vRef)
{
    (void)p_stEffectInfo;
    *(ubiU32 *)p_vRef = 1;
    return 0;                         /* DIENUM_STOP */
}

/* 0x132710 : le périphérique est-il branché ? (drapeau INO_C_ucStateConnected mis à jour)
 * EN: is the device plugged in? (flag INO_C_ucStateConnected updated) */
ubiS16 INO_fn_wIsConnected(stDevice *p_stDevice)
{
    INO_tdstDIDevCaps *p_stCaps = &INO_g_stDIDevCapsDX3;
    INO_tdstDIDeviceObject *p_stDI;
    ubiS16 i = INO_fn_wFindDesc(p_stDevice);

    if (i == INO_C_lMaxDevices)
        return 0;
    memset(p_stCaps, 0, INO_C_ulDIDevCapsDX3Size);
    p_stCaps->ulSize = INO_C_ulDIDevCapsDX3Size;
    p_stDI = INO_g_a_stDeviceDesc[i].p_stDIDevice;
    if (p_stDI->p_stVtbl->p_fnGetCapabilities(p_stDI, p_stCaps) == 0) {
        if (p_stCaps->ulFlags & INO_C_ulDIDC_ATTACHED) {
            p_stDevice->p_stState->ucFlags |= INO_C_ucStateConnected;
            return 1;
        }
        p_stDevice->p_stState->ucFlags &= (ubiU8)~INO_C_ucStateConnected;
    }
    return 0;
}

/* 0x132d20 : libère tous les périphériques DirectInput décrits, puis DirectInput lui-même. Chaque périphérique
 * est libéré (Release) avant d'être désacquis (Unacquire) : sic, l'ordre inverse était sans doute voulu
 * EN: frees all described DirectInput devices, then DirectInput itself. Each device
 * is freed (Release) before being unacquired (Unacquire): sic, the reverse order was probably intended */
void INO_fn_vReleaseAllDevices(void)
{
    INO_tdstDeviceDesc *p_stDesc;
    ubiS32 k, j;

    if (INO_g_p_stDirectInput == NULL)
        return;
    for (k = 0, p_stDesc = INO_g_a_stDeviceDesc; k < INO_C_lMaxDevices; k++, p_stDesc++) {
        if (p_stDesc->hDevice == NULL)
            continue;
        p_stDesc->p_stDIDevice->p_stVtbl->p_fnRelease(p_stDesc->p_stDIDevice);
        for (j = 0; j < INO_C_lMaxDevices; j++) {
            if (INO_g_a_stDeviceDesc[j].hDevice == p_stDesc->hDevice) {
                INO_tdstDIDeviceObject *p_stDI = INO_g_a_stDeviceDesc[j].p_stDIDevice;

                p_stDI->p_stVtbl->p_fnUnacquire(p_stDI);
                memset(&INO_g_a_stDeviceDesc[j], 0, sizeof(INO_tdstDeviceDesc));
                break;
            }
        }
    }
    INO_g_p_stDirectInput->p_stVtbl->p_fnRelease(INO_g_p_stDirectInput);
    INO_g_p_stDirectInput = NULL;
}

/* 0x132e40 : désacquiert le périphérique DirectInput du périphérique et efface sa description
 * EN: unacquires the device's DirectInput device and clears its description */
ubiS16 INO_fn_wDestroyDevice(stDevice *p_stDevice)
{
    ubiS32 j;

    for (j = 0; j < INO_C_lMaxDevices; j++) {
        if (INO_g_a_stDeviceDesc[j].hDevice == p_stDevice) {
            INO_tdstDIDeviceObject *p_stDI = INO_g_a_stDeviceDesc[j].p_stDIDevice;

            p_stDI->p_stVtbl->p_fnUnacquire(p_stDI);
            memset(&INO_g_a_stDeviceDesc[j], 0, sizeof(INO_tdstDeviceDesc));
            return 1;
        }
    }
    return 0;
}

/* Libère un bloc du module INO (canal 0) ; erreur de mémoire effacée
 * EN: Frees a block of the INO module (channel 0); memory error cleared */
static void INO_fn_vFreeBlock(void *p_vBlock)
{
    Mmg_fn_v_SetModeAlloc(INO_g_ucErmModuleId, 255, 0);
    fn_vGenFree(p_vBlock, 0);
    if (Erm_fn_uwCheckError(Mmg_g_ucModuleId, 0) != 0)
        Erm_fn_ClearLastError(0);
}

/* 0x133c00 : retire le périphérique de la liste, le détruit et libère son état, ses caractéristiques, son
 * historique et lui-même
 * EN: removes the device from the list, destroys it and frees its state, characteristics,
 * history and itself */
ubiS16 INO_fn_wReleaseDevice(stDevice *p_stDevice)
{
    ubiS32 i;
    void *p_vBlock;

    if (INO_g_swInitDone == 0) {
        Erm_fn_v_UpdateLastError(INO_C_uwErmModuleErrorDev, INO_g_ucErmModuleId, 0, INO_C_uwErrNotInit, -1, 255, 255,
                                 NULL);
        return 0;
    }
    for (i = 0; i < INO_C_lMaxDevices; i++) {
        if (INO_g_a_hDevice[i] == p_stDevice) {
            INO_g_a_hDevice[i] = NULL;
            break;
        }
    }
    if (i == INO_C_lMaxDevices) {
        Erm_fn_v_UpdateLastError(INO_C_uwErmModuleErrorDev, INO_g_ucErmModuleId, 0, INO_C_uwErrUnknownDevice, -1, 255,
                                 255, NULL);
        return 0;
    }
    INO_fn_wDestroyDevice(p_stDevice);
    INO_g_a_hDevice[i] = NULL;
    p_vBlock = p_stDevice->p_stState;
    INO_fn_vFreeBlock(p_vBlock);
    p_vBlock = p_stDevice->p_stCaps;
    INO_fn_vFreeBlock(p_vBlock);
    p_vBlock = p_stDevice->d_stHistoric;
    INO_fn_vFreeBlock(p_vBlock);
    INO_fn_vFreeBlock(p_stDevice);
    INO_g_swNbDevices--;
    return 1;
}

/* 0x136c30 : caractère de la touche swKey (code DIK) d'après la disposition du clavier, les touches Maj, Ctrl, Alt
 * enfoncées et le verrouillage des majuscules ; pavé numérique d'après la table des touches virtuelles si le
 * verrouillage numérique est actif. 0 pour les touches sans caractère (Maj, Ctrl, Alt, verrouillages, F1-F24)
 * EN: character of key swKey (DIK code) according to the keyboard layout, the Shift, Ctrl, Alt keys
 * pressed and caps lock; numeric keypad from the virtual key table if
 * num lock is active. 0 for keys without a character (Shift, Ctrl, Alt, locks, F1-F24) */
ubiS16 INO_fn_wDikToAscii(ubiS16 swKey, stDevice *p_stDevice)
{
    INO_tdstKeyboardState *p_stState;
    ubiU8 *p_ucKeys;
    ubiU32 ulVirtualKey;
    ubiU16 uwChar;
    ubiS32 lResult;

    if (((swKey > DIK_NUMPAD7 - 1 && swKey < DIK_DECIMAL + 1) || swKey == DIK_DIVIDE)
        && (GetKeyState(VK_NUMLOCK) & 1) != 0)
        ulVirtualKey = INO_g_a256_ucNumPadVirtualKey[swKey];
    else
        ulVirtualKey = MapVirtualKeyExA((ubiU32)(ubiS32)swKey, 1, INO_g_hKeyboardLayout);
    if (ulVirtualKey == 0 || ulVirtualKey == VK_CAPITAL || ulVirtualKey - VK_NUMLOCK <= 1
        || ulVirtualKey - VK_SHIFT <= 2 || (ulVirtualKey >= VK_F1 && ulVirtualKey <= VK_F24))
        return 0;
    p_stState = INO_M_p_stKeyboardState(p_stDevice);
    p_ucKeys = p_stState->a2_256_ucKeys[p_stState->swCurrentBuffer];
    INO_g_a256_ucKeyState[VK_SHIFT] = (p_ucKeys[DIK_LSHIFT] | p_ucKeys[DIK_RSHIFT]) & 0x80;
    INO_g_a256_ucKeyState[VK_CONTROL] = (p_ucKeys[DIK_LCONTROL] | p_ucKeys[DIK_RCONTROL]) & 0x80;
    INO_g_a256_ucKeyState[VK_MENU] = (p_ucKeys[DIK_LMENU] | p_ucKeys[DIK_RMENU]) & 0x80;
    INO_g_a256_ucKeyState[VK_CAPITAL] = GetKeyState(VK_CAPITAL) & 1;
    lResult = ToAsciiEx(ulVirtualKey, (ubiU32)(ubiS32)swKey, INO_g_a256_ucKeyState, &uwChar, 0,
                        INO_g_hKeyboardLayout);
    if (lResult == 1)
        return (ubiS16)(ubiU8)uwChar;
    if (lResult == 0 || lResult == 2)
        return 0;
    return (ubiS16)lResult;
}

/* 0x134720 : initialisation du module (une fois) : gestionnaires d'erreurs et de mémoire, liste des périphériques
 * vidée, DirectInput et descriptions des périphériques, graine du hasard
 * EN: module initialization (once): error and memory handlers, device list
 * emptied, DirectInput and device descriptions, random seed */
ubiS16 INO_fn_wInit(void *hInstance, void *hWnd)
{
    ubiS32 i;

    if (INO_g_swInitDone != 0)
        return 1;
    if (INO_g_swErmInitDone == 0) {
        if (INO_g_ucErmModuleId == 255)
            INO_g_ucErmModuleId = Erm_fn_ucInitErrMsg();
        INO_g_swErmInitDone = 1;
    }
    if (INO_g_swMmgInitDone == 0) {
        Mmg_fn_v_InitMmg(INO_g_ucErmModuleId, INO_C_ucMmgNbBlocks, INO_C_ulMmgModuleSize);
        INO_g_swMmgInitDone = 1;
    }
    for (i = INO_C_lMaxDevices - 1; i >= 0; i--)
        INO_g_a_hDevice[i] = NULL;
    if (INO_fn_wInitAllDevices(hInstance, hWnd) == 0)
        return 0;
    INO_g_swInitDone = 1;
    srand((unsigned int)time(NULL));
    INO_g_ulUnknown1ee8fc = 0;
    return 1;
}

/* 0x132f10 : associe le périphérique à la première description libre de son type (manettes : types 20 à 23),
 * choisit sa fonction de lecture, lit ses caractéristiques et l'acquiert. Rend le rang de la description, -1 en
 * cas d'échec
 * EN: associates the device with the first free description of its type (gamepads: types 20 to 23),
 * chooses its read function, reads its characteristics and acquires it. Returns the description index, -1
 * on
 * failure */
ubiS16 INO_fn_wInitDevice(stDevice *p_stDevice)
{
    INO_tdstDeviceDesc *p_stDesc = INO_g_a_stDeviceDesc;
    ubiS16 i;
    ubiS16 swResult = 0;

    for (i = 0; i < INO_C_lMaxDevices; i++, p_stDesc++) {
        ubiU32 ulType;
        ubiU8 ucDescType;
        ubiS32 bMatch = 0;
        INO_tdstDIDeviceObject *p_stDI;
        ubiS32 lHr;

        if (p_stDesc->hDevice != NULL)
            continue;
        ulType = p_stDevice->uwType;
        ucDescType = (ubiU8)p_stDesc->ulType;
        if (ulType == INO_C_uwTypeAnyJoystick) {
            if ((ubiU32)(ucDescType - INO_C_ucDI8DevTypeJoystick) <= 1 || ucDescType == INO_C_ucDI8DevTypeFlight
                || ucDescType == INO_C_ucDI8DevTypeDriving)
                bMatch = 1;
        } else if (ucDescType == ulType) {
            bMatch = 1;
        }
        if (!bMatch)
            continue;
        INO_g_a_stDeviceDesc[i].hDevice = p_stDevice;
        switch (p_stDevice->uwType) {
        case INO_C_uwTypeJoystickDevice:
            p_stDevice->p_fnRead = INO_fn_wReadJoystick;
            swResult = INO_fn_wInitJoystickCaps(p_stDevice);
            break;
        case INO_C_uwTypeKeyboardDevice:
            p_stDevice->p_fnRead = INO_fn_wReadKeyboard;
            swResult = INO_fn_wInitKeyboardCaps(p_stDevice);
            break;
        case INO_C_uwTypeMouseDevice:
            p_stDevice->p_fnRead = INO_fn_wReadMouse;
            swResult = INO_fn_wInitMouseCaps(p_stDevice);
            break;
        default:
            break;
        }
        if (swResult == 0) {
            INO_fn_vUpdateLastError(INO_C_uwErrCaps);
            return -1;
        }
        p_stDI = INO_g_a_stDeviceDesc[i].p_stDIDevice;
        lHr = p_stDI->p_stVtbl->p_fnAcquire(p_stDI);
        if (lHr == INO_C_lDIERR_INPUTLOST) {
            p_stDevice->p_stState->ucFlags &= (ubiU8)~INO_C_ucStateRead;
        } else if (lHr > INO_C_lDIERR_INPUTLOST) {
            if (lHr >= 0 && lHr < 2)
                p_stDevice->p_stState->ucFlags |= INO_C_ucStateRead;
        } else if (lHr == INO_C_lDIERR_NOTINITIALIZED) {
            p_stDevice->p_stState->ucFlags &= (ubiU8)~INO_C_ucStateRead;
            INO_fn_vUpdateLastError(INO_C_uwErrDirectInput);
            return -1;
        }
        return i;
    }
    return -1;
}

/* Effet de retour de force de force constante, prêt à créer (direction et axes communs, gain nominal)
 * EN: Constant force feedback effect, ready to create (common direction and axes, nominal gain) */
static void INO_fn_vInitFFBEffect(INO_tdstFFBEffect *p_stEffect)
{
    p_stEffect->ulEndTime = 0;
    p_stEffect->ulUnknown40 = INO_C_ulFFBEffectUnknown40;
    p_stEffect->stEffect.ulSize = sizeof(INO_tdstDIEffect);
    p_stEffect->stEffect.ulFlags = INO_C_ulDIEFF_CARTESIAN_OBJECTOFFSETS;
    p_stEffect->stEffect.ulSamplePeriod = 0;
    p_stEffect->stEffect.ulGain = INO_C_ulDI_FFNOMINALMAX;
    p_stEffect->stEffect.ulTriggerButton = 0xFFFFFFFFu;    /* DIEB_NOTRIGGER */
    p_stEffect->stEffect.ulTriggerRepeatInterval = 0;
    p_stEffect->stEffect.ulNbAxes = 2;
    p_stEffect->stEffect.a_ulAxes = INO_g_a2_ulFFBAxes;
    p_stEffect->stEffect.a_lDirection = INO_g_a2_lFFBDirection;
    p_stEffect->stEffect.ulTypeSpecificParamsSize = sizeof(ubiS32);
    p_stEffect->stEffect.p_vTypeSpecificParams = &p_stEffect->lMagnitude;
    p_stEffect->stEffect.ulStartDelay = 0;
}

/* 0x132850 : acquiert le périphérique et lit ses caractéristiques DirectInput (DIDEVCAPS, ou DIDEVCAPS_DX3 sous
 * DirectInput 3) : branchement, boutons, axes et chapeaux (manettes), retour de force (effets préparés). Rend
 * DIDEVCAPS.dwDevType sur 32 bits (le « w » du nom est trompeur : l'appelant lit le sous-type, octet 1), 0 en cas
 * d'échec
 * EN: acquires the device and reads its DirectInput characteristics (DIDEVCAPS, or DIDEVCAPS_DX3 under
 * DirectInput 3): connection, buttons, axes and hats (gamepads), force feedback (effects prepared). Returns
 * DIDEVCAPS.dwDevType on 32 bits (the "w" in the name is misleading: the caller reads the subtype, byte 1),
 * 0 on failure */
ubiU32 INO_fn_wFillDeviceCaps(stDevice *p_stDevice)
{
    INO_tdstJoyCaps *p_stCaps = p_stDevice->p_stCaps;
    INO_tdstDIDevCaps *p_stDX3 = &INO_g_stDIDevCapsDX3;
    INO_tdstDIDevCaps *p_stFull = &INO_g_stDIDevCaps;
    INO_tdstDeviceDesc *p_stDesc;
    ubiS16 i = INO_fn_wFindDesc(p_stDevice);
    ubiS32 lHr;

    if (i == INO_C_lMaxDevices)
        return 0;
    p_stDesc = &INO_g_a_stDeviceDesc[i];
    p_stDesc->p_stDIDevice->p_stVtbl->p_fnAcquire(p_stDesc->p_stDIDevice);
    if (INO_g_ulDirectInputVersion == INO_C_ulDirectInputVersionDX3) {
        memset(p_stDX3, 0, INO_C_ulDIDevCapsDX3Size);
        p_stDX3->ulSize = INO_C_ulDIDevCapsDX3Size;
        lHr = p_stDesc->p_stDIDevice->p_stVtbl->p_fnGetCapabilities(p_stDesc->p_stDIDevice, p_stDX3);
    } else {
        memset(p_stFull, 0, INO_C_ulDIDevCapsSize);
        p_stFull->ulSize = INO_C_ulDIDevCapsSize;
        lHr = p_stDesc->p_stDIDevice->p_stVtbl->p_fnGetCapabilities(p_stDesc->p_stDIDevice, p_stFull);
    }
    if (lHr != 0) {
        p_stDevice->p_stState->ucFlags &= (ubiU8)~INO_C_ucStateConnected;
        p_stDevice->p_stState->ucFlags &= (ubiU8)~INO_C_ucStateRead;
        INO_fn_vUpdateLastError(INO_C_uwErrCaps);
        return 0;
    }
    if (INO_g_ulDirectInputVersion == INO_C_ulDirectInputVersionDX3) {
        if (p_stDX3->ulFlags & INO_C_ulDIDC_ATTACHED)
            p_stDevice->p_stState->ucFlags |= INO_C_ucStateConnected;
        p_stCaps->ucNbButtons = (ubiU8)p_stDX3->ulButtons;
        switch (p_stDevice->uwType) {
        case INO_C_uwTypeJoystickDevice:
            p_stCaps->ucNbPOVs = (ubiU8)p_stDX3->ulPOVs;
            p_stCaps->ucNbAxes = (ubiU8)p_stDX3->ulAxes;
            break;
        case INO_C_uwTypeMouseDevice:
            p_stCaps->ucNbAxes = (ubiU8)p_stDX3->ulAxes;
            break;
        default:
            break;
        }
        return p_stDX3->ulDevType;
    }
    if (p_stFull->ulFlags & INO_C_ulDIDC_ATTACHED)
        p_stDevice->p_stState->ucFlags |= INO_C_ucStateConnected;
    p_stCaps->ucNbButtons = (ubiU8)p_stFull->ulButtons;
    p_stCaps->bForceFeedback = 0;
    if (p_stFull->ulFlags & INO_C_ulDIDC_FORCEFEEDBACK) {
        ubiU32 ulHasEffect = 0;

        lHr = p_stDesc->p_stDIDevice->p_stVtbl->p_fnEnumEffects(p_stDesc->p_stDIDevice, INO_fn_bEnumEffectsProc,
                                                                 &ulHasEffect, INO_C_ulDIEFT_CONSTANTFORCE);
        if (lHr >= 0) {
            ubiS32 k;

            p_stCaps->bForceFeedback = (ubiU8)ulHasEffect;
            for (k = 0; k < INO_C_lNbFFBEffects; k++)
                INO_fn_vInitFFBEffect(&INO_g_a_stDeviceDesc[i].a3_stEffect[k]);
            for (k = 0; k < INO_C_lNbPreCreatedEffects; k++)
                INO_fn_vInitFFBEffect(&INO_g_a_stDeviceDesc[i].a20_stPreCreatedEffect[k]);
        }
    }
    if (p_stDevice->uwType == INO_C_uwTypeJoystickDevice) {
        p_stCaps->ucNbAxes = (ubiU8)p_stFull->ulAxes;
        p_stCaps->ucNbPOVs = (ubiU8)p_stFull->ulPOVs;
    }
    return p_stFull->ulDevType;
}

/* Lit l'intervalle de l'axe (DIPROP_RANGE) ; 1 : lu, 0 : axe absent, -1 : erreur
 * EN: Reads the axis range (DIPROP_RANGE); 1: read, 0: axis absent, -1: error */
static ubiS32 INO_fn_lGetAxisRange(INO_tdstDIDeviceObject *p_stDI, ubiU32 ulOffset, INO_tdstDIPropRange *p_stRange)
{
    ubiS32 lHr;

    p_stRange->ulSize = INO_C_ulDIPropRangeSize;
    p_stRange->ulHeaderSize = INO_C_ulDIPropHeaderSize;
    p_stRange->ulHow = INO_C_ulDIPH_BYOFFSET;
    p_stRange->ulObj = ulOffset;
    lHr = p_stDI->p_stVtbl->p_fnGetProperty(p_stDI, INO_C_ulDIPROP_RANGE, p_stRange);
    if (lHr == INO_C_lDIERR_OBJECTNOTFOUND)
        return 0;
    return lHr == 0 ? 1 : -1;
}

/* 0x1378e0 : souris : caractéristiques, sous-type, centre et demi-amplitude des trois axes (X, Y, molette) ;
 * désactivée à la création
 * EN: mouse: characteristics, subtype, center and half-range of the three axes (X, Y, wheel);
 * deactivated at creation */
ubiS16 INO_fn_wInitMouseCaps(stDevice *p_stDevice)
{
    static const ubiU32 a4_ulAxisOffsets[4] = {0, 4, 8, 0};   /* DIMOFS_X, DIMOFS_Y, DIMOFS_Z */
    INO_tdstJoyCaps *p_stCaps = p_stDevice->p_stCaps;
    INO_tdstDIPropRange stRange;
    ubiU32 ulDevType;
    ubiS16 i = INO_fn_wFindDesc(p_stDevice);
    ubiS16 k;

    if (i == INO_C_lMaxDevices)
        return 0;
    ulDevType = INO_fn_wFillDeviceCaps(p_stDevice);
    if (ulDevType == 0)
        return 0;
    switch ((ulDevType >> 8) & 0xff) {          /* DI8DEVTYPEMOUSE_… */
    case 2: p_stDevice->uwSubType = 0x400; break;
    case 3: p_stDevice->uwSubType = 0x600; break;
    case 4: p_stDevice->uwSubType = 0x700; break;
    case 5: p_stDevice->uwSubType = 0x500; break;
    default: p_stDevice->uwSubType = 0; break;
    }
    for (k = 0; k < 3; k++) {
        ubiS32 lRead = INO_fn_lGetAxisRange(INO_g_a_stDeviceDesc[i].p_stDIDevice, a4_ulAxisOffsets[k], &stRange);

        if (lRead < 0) {
            INO_fn_vUpdateLastError(INO_C_uwErrDirectInput);
            return 0;
        }
        if (lRead > 0) {
            ubiS32 lCenter = (stRange.lMin + stRange.lMax) >> 1;

            p_stCaps->a_stAxis[k].lCenter = lCenter;
            p_stCaps->a_stAxis[k].lRange = stRange.lMax - lCenter;
            p_stCaps->ulAxesMask |= 1u << k;
        }
    }
    p_stDevice->p_stState->ucFlags &= (ubiU8)~INO_C_ucStateActive;
    return 1;
}

/* Sous-type du moteur d'une manette : n pour un sous-type DirectInput de 1 à ulMax - 1, 0 sinon
 * EN: Engine subtype of a gamepad: n for a DirectInput subtype from 1 to ulMax - 1, 0 otherwise */
static ubiU16 INO_fn_uwJoySubType(ubiS32 lSubType, ubiS32 lMax, ubiU16 uwValue)
{
    return (lSubType < lMax && lSubType >= 1) ? uwValue : 0;
}

/* 0x135660 : manette : zone morte de 10 %, caractéristiques, sous-type, centre, demi-amplitude et zone morte (moitié
 * de la demi-amplitude) des huit axes
 * EN: gamepad: 10% dead zone, characteristics, subtype, center, half-range and dead zone (half
 * of the half-range) of the eight axes */
ubiS16 INO_fn_wInitJoystickCaps(stDevice *p_stDevice)
{
    static const ubiU32 a8_ulAxisOffsets[INO_C_lNbCapsAxes] = {0, 4, 8, 12, 16, 20, 24, 28};   /* DIJOFS_… */
    INO_tdstJoyCaps *p_stCaps = p_stDevice->p_stCaps;
    INO_tdstDIPropRange stDeadZone;
    INO_tdstDIPropRange stRange;
    INO_tdstDIDeviceObject *p_stDI;
    ubiU32 ulDevType;
    ubiS32 lSubType;
    ubiS16 i = INO_fn_wFindDesc(p_stDevice);
    ubiS16 k;

    if (i == INO_C_lMaxDevices)
        return 0;
    stDeadZone.ulSize = INO_C_ulDIPropDwordSize;
    stDeadZone.ulHeaderSize = INO_C_ulDIPropHeaderSize;
    stDeadZone.ulObj = 0;
    stDeadZone.ulHow = INO_C_ulDIPH_DEVICE;
    stDeadZone.lMin = INO_C_ulJoystickDeadZone;
    p_stDI = INO_g_a_stDeviceDesc[i].p_stDIDevice;
    p_stDI->p_stVtbl->p_fnSetProperty(p_stDI, INO_C_ulDIPROP_DEADZONE, &stDeadZone);
    ulDevType = INO_fn_wFillDeviceCaps(p_stDevice);
    if (ulDevType == 0)
        return 0;
    lSubType = (ubiS32)((ulDevType >> 8) & 0xff);
    switch (ulDevType & 0xff) {
    case INO_C_ucDI8DevTypeJoystick:
    case INO_C_ucDI8DevTypeGamepad:
        p_stDevice->uwSubType = INO_fn_uwJoySubType(lSubType, 3, 0x200);
        break;
    case INO_C_ucDI8DevTypeDriving:
        p_stDevice->uwSubType = INO_fn_uwJoySubType(lSubType, 6, 0x300);
        break;
    case INO_C_ucDI8DevTypeFlight:
        p_stDevice->uwSubType = INO_fn_uwJoySubType(lSubType, 3, 0x100);
        break;
    default:
        p_stDevice->uwSubType = 0;
        break;
    }
    for (k = 0; k < INO_C_lNbCapsAxes; k++) {
        ubiS32 lRead = INO_fn_lGetAxisRange(INO_g_a_stDeviceDesc[i].p_stDIDevice, a8_ulAxisOffsets[k], &stRange);

        if (lRead < 0) {
            INO_fn_vUpdateLastError(INO_C_uwErrDirectInput);
            return 0;
        }
        if (lRead > 0) {
            ubiS32 lRange;

            p_stCaps->a_stAxis[k].lCenter = (stRange.lMax + stRange.lMin) >> 1;
            lRange = (stRange.lMax - stRange.lMin) >> 1;
            p_stCaps->a_stAxis[k].lRange = lRange;
            p_stCaps->a_stAxis[k].lDeadZone = lRange >> 1;
            p_stCaps->ulAxesMask |= 1u << k;
        }
    }
    return 1;
}

/* ---- Création ---- | EN: ---- Creation ---- */

#define INO_C_uwErrMemory 1
#define INO_C_uwCreateActivatedTypes 19     /* types (masque) activés dès la création (supposé)
                                             * EN: types (mask) activated as soon as created (assumed) */

/* Bloc du module INO (canal 0) ; NULL et erreur de mémoire signalée si l'allocation a échoué
 * EN: INO module block (channel 0); NULL and memory error reported if the allocation failed */
static void *INO_fn_pvAllocBlock(ubiU32 ulSize)
{
    void *p_vBlock;

    Mmg_fn_v_SetModeAlloc(INO_g_ucErmModuleId, 255, 0);
    p_vBlock = fn_p_vGenAlloc(ulSize, 0);
    if (Erm_fn_uwCheckError(Mmg_g_ucModuleId, 0) != 0) {
        Erm_fn_ClearLastError(0);
        Erm_fn_v_UpdateLastError(INO_C_uwErmModuleErrorDev, INO_g_ucErmModuleId, 0, INO_C_uwErrMemory, -1, 255, 255,
                                 NULL);
        p_vBlock = NULL;
    }
    return p_vBlock;
}

static void INO_fn_vMemoryError(void)
{
    Erm_fn_v_UpdateLastError(INO_C_uwErmModuleErrorDev, INO_g_ucErmModuleId, 0, INO_C_uwErrMemory, -1, 255, 255, NULL);
}

/* 0x133e50 : crée un périphérique du type demandé (souris 18, clavier 19, manette 20) avec un historique de
 * swHistoricSize états : caractéristiques, état et historique alloués, description DirectInput associée ; activé
 * si son type a un bit commun avec 19. NULL en cas d'échec (le périphérique n'est pas libéré pour un type
 * inconnu, ni l'historique si l'association échoue : sic)
 * EN: creates a device of the requested type (mouse 18, keyboard 19, gamepad 20) with a history of
 * swHistoricSize states: characteristics, state and history allocated, DirectInput description associated;
 * activated if its type has a bit in common with 19. NULL on failure (the device is not freed for an
 * unknown
 * type, nor the history if the association fails: sic) */
stDevice *INO_fn_hCreateDevice(ubiU16 uwType, ubiS16 swHistoricSize)
{
    stDevice *p_stDevice;
    ubiU32 ulCapsSize, ulStateSize, ulHistoricElementSize, ulHistoricSize;
    void *p_vBlock;
    ubiS16 i;

    if (!INO_fn_bCheckInit())
        return NULL;
    if (INO_g_swNbDevices == INO_C_lMaxDevices) {
        Erm_fn_v_UpdateLastError(INO_C_uwErmModuleErrorDev, INO_g_ucErmModuleId, 0, INO_C_uwErrTooManyDevices, -1, 255,
                                 255, NULL);
        return NULL;
    }
    p_stDevice = (stDevice *)INO_fn_pvAllocBlock(sizeof(stDevice));
    if (p_stDevice == NULL) {
        INO_fn_vMemoryError();
        return NULL;
    }
    p_stDevice->uwType = uwType;
    switch (uwType) {
    case INO_C_uwTypeKeyboardDevice:
        ulCapsSize = 12;
        ulStateSize = sizeof(INO_tdstKeyboardState);
        ulHistoricElementSize = sizeof(INO_tdstKeyboardHistoric);
        break;
    case INO_C_uwTypeJoystickDevice:
        ulCapsSize = 108;
#ifndef R3_NATIVE
        ulStateSize = 44;
#else
        ulStateSize = sizeof(INO_tdstJoyState) > 44 ? sizeof(INO_tdstJoyState) : 44;
#endif
        ulHistoricElementSize = sizeof(INO_tdstJoyHistoric);
        break;
    case INO_C_uwTypeMouseDevice:
        ulCapsSize = 108;
#ifndef R3_NATIVE
        ulStateSize = 64;
#else
        ulStateSize = sizeof(INO_tdstMouseState) > 64 ? sizeof(INO_tdstMouseState) : 64;   /* natif : pointeur de fonction de 8 octets
                                                                                            * EN: native: 8-byte function pointer */
#endif
        ulHistoricElementSize = sizeof(INO_tdstMouseHistoric);
        break;
    default:
        return NULL;
    }
    p_vBlock = INO_fn_pvAllocBlock(ulCapsSize);
    p_stDevice->p_stCaps = (INO_tdstJoyCaps *)p_vBlock;
    if (p_vBlock == NULL) {
        INO_fn_vMemoryError();
        INO_fn_vFreeBlock(p_stDevice);
        return NULL;
    }
    memset(p_vBlock, 0, ulCapsSize);
    p_vBlock = INO_fn_pvAllocBlock(ulStateSize);
    p_stDevice->p_stState = (INO_tdstJoyState *)p_vBlock;
    if (p_vBlock == NULL) {
        INO_fn_vMemoryError();
        p_vBlock = p_stDevice->p_stCaps;
        INO_fn_vFreeBlock(p_vBlock);
        INO_fn_vFreeBlock(p_stDevice);
        return NULL;
    }
    memset(p_vBlock, 0, ulStateSize);
    ulHistoricSize = ulHistoricElementSize * swHistoricSize;
    p_vBlock = INO_fn_pvAllocBlock(ulHistoricSize);
    p_stDevice->d_stHistoric = (INO_tdstJoyHistoric *)p_vBlock;
    if (p_vBlock == NULL) {
        INO_fn_vMemoryError();
        p_vBlock = p_stDevice->p_stState;
        INO_fn_vFreeBlock(p_vBlock);
        p_vBlock = p_stDevice->p_stCaps;
        INO_fn_vFreeBlock(p_vBlock);
        INO_fn_vFreeBlock(p_stDevice);
        return NULL;
    }
    p_stDevice->swHistoricSize = swHistoricSize;
    p_stDevice->swHistoricIndex = 0;
    p_stDevice->swHistoricCount = 0;
    memset(p_stDevice->d_stHistoric, 0, ulHistoricSize);
    p_stDevice->ulTime = 0;
    i = INO_fn_wInitDevice(p_stDevice);
    if (i == -1) {
        p_vBlock = p_stDevice->p_stState;
        INO_fn_vFreeBlock(p_vBlock);
        p_vBlock = p_stDevice->p_stCaps;
        INO_fn_vFreeBlock(p_vBlock);
        INO_fn_vFreeBlock(p_stDevice);
        return NULL;
    }
    INO_g_a_hDevice[i] = p_stDevice;
    INO_g_swNbDevices++;
    /* activation (INO_fn_wActivateDevice en ligne : test d'initialisation fait deux fois)
     * EN: activation (INO_fn_wActivateDevice inline: initialization test done twice) */
    if ((uwType & INO_C_uwCreateActivatedTypes) != 0 && INO_fn_bCheckInit()) {
        if (INO_fn_bCheckInit() && p_stDevice != NULL && INO_fn_bIsCreatedDevice(p_stDevice))
            p_stDevice->p_stState->ucFlags |= INO_C_ucStateActive;
    }
    return p_stDevice;
}

/* ---- Lecture des périphériques ---- | EN: ---- Reading the devices ---- */

#define INO_C_lDIERR_NOTACQUIRED ((ubiS32)0x8007000C)
#define INO_C_lDIERR_NOTINITIALIZED2 ((ubiS32)0x80000009)   /* (supposé) */
#define INO_C_lDI_BUFFEROVERFLOWBIS ((ubiS32)0x8000000A)    /* lecture acceptée malgré cette valeur (supposé)
                                                             * EN: read accepted despite this value (assumed) */
#define INO_C_ulDIJoyStateSize 80
#define INO_C_ulDIMouseStateSize 16
#define INO_C_ulKeyboardStateSize 256
#define INO_C_lMouseAxisMax 1023
#define INO_C_dMouseScale 5.0

/* DIJOYSTATE (80 octets) | EN: DIJOYSTATE (80 bytes) */
typedef struct INO_tdstDIJoyState {
    ubiS32 lX, lY, lZ;                /* +0x00 */
    ubiS32 lRx, lRy, lRz;             /* +0x0c */
    ubiS32 a2_lSlider[2];             /* +0x18 */
    ubiU32 a4_ulPOV[4];               /* +0x20 */
    ubiU8 a32_ucButtons[32];          /* +0x30 */
} INO_tdstDIJoyState;
_Static_assert(sizeof(INO_tdstDIJoyState) == 80, "DIJOYSTATE");

/* DIMOUSESTATE (16 octets) | EN: DIMOUSESTATE (16 bytes) */
typedef struct INO_tdstDIMouseState {
    ubiS32 a3_lAxis[3];               /* +0x00 X, Y, molette | EN: +0x00 X, Y, wheel */
    ubiU8 a4_ucButtons[4];            /* +0x0c */
} INO_tdstDIMouseState;

/* Description DirectInput du périphérique ; NULL et erreur 7 s'il n'en a pas
 * EN: DirectInput description of the device; NULL and error 7 if it has none */
static INO_tdstDIDeviceObject *INO_fn_p_stGetDIDevice(stDevice *p_stDevice)
{
    ubiS16 i = INO_fn_wFindDesc(p_stDevice);

    if (i == INO_C_lMaxDevices) {
        INO_fn_vUpdateLastError(INO_C_uwErrUnknownDevice);
        return NULL;
    }
    return INO_g_a_stDeviceDesc[i].p_stDIDevice;
}

/* Faut-il (ré)acquérir le périphérique ? (pas acquis, ou erreur à la lecture précédente)
 * EN: Must the device be (re)acquired? (not acquired, or error on the previous read) */
static ubiS32 INO_fn_bMustAcquire(ubiU8 ucFlags)
{
    return (ucFlags & INO_C_ucStateRead) == 0 || (ucFlags & INO_C_ucStateError) != 0;
}

/* Résultat d'Acquire : 1 acquis, 0 perdu ou non acquis (rien à faire), -1 erreur
 * EN: Result of Acquire: 1 acquired, 0 lost or not acquired (nothing to do), -1 error */
static ubiS32 INO_fn_lAcquireResult(ubiS32 lHr)
{
    if (lHr == INO_C_lDIERR_INPUTLOST)
        return 0;
    if (lHr > INO_C_lDIERR_INPUTLOST)
        return (lHr >= 0 && lHr < 2) ? 1 : -1;
    if (lHr == INO_C_lDIERR_NOTACQUIRED || lHr == INO_C_lDIERR_NOTINITIALIZED2)
        return 0;
    return -1;
}

/* Résultat de GetDeviceState : 1 lu, 0 perdu ou non acquis, -1 erreur
 * EN: Result of GetDeviceState: 1 read, 0 lost or not acquired, -1 error */
static ubiS32 INO_fn_lReadResult(ubiS32 lHr)
{
    if (lHr == INO_C_lDIERR_INPUTLOST || lHr == INO_C_lDIERR_NOTACQUIRED)
        return 0;
    if (lHr == 0 || lHr == INO_C_lDI_BUFFEROVERFLOWBIS)
        return 1;
    return -1;
}

/* 0x134c30 : lit la manette (acquise au besoin, interrogée par Poll) : deux premiers axes rapportés à leur centre,
 * boutons. 1 si la lecture a réussi
 * EN: reads the gamepad (acquired if needed, queried by Poll): first two axes relative to their center,
 * buttons. 1 if the read succeeded */
ubiS16 INO_fn_wRealReadJoystick(stDevice *p_stDevice)
{
    INO_tdstJoyState *p_stState = p_stDevice->p_stState;
    INO_tdstJoyCaps *p_stCaps = p_stDevice->p_stCaps;
    INO_tdstDIDeviceObject *p_stDI;
    INO_tdstDIJoyState stJoy;
    ubiS32 lHr, lResult;
    ubiS16 b;

    if ((p_stState->ucFlags & INO_C_ucStateConnected) == 0)
        return 0;
    p_stDI = INO_fn_p_stGetDIDevice(p_stDevice);
    if (p_stDI == NULL)
        return 0;
    if (INO_fn_bMustAcquire(p_stState->ucFlags)) {
        lResult = INO_fn_lAcquireResult(p_stDI->p_stVtbl->p_fnAcquire(p_stDI));
        if (lResult == 0)
            return 0;
        if (lResult < 0) {
            p_stState->ucFlags = (ubiU8)(p_stState->ucFlags & ~INO_C_ucStateRead) | INO_C_ucStateError;
            return 0;
        }
        p_stState->ucFlags = (ubiU8)(p_stState->ucFlags | INO_C_ucStateRead) & ~INO_C_ucStateError;
    }
    /* Poll */
    lHr = p_stDI->p_stVtbl->p_fnPoll(p_stDI);
    if (lHr == INO_C_lDIERR_INPUTLOST || lHr == INO_C_lDIERR_NOTACQUIRED) {
        p_stState->ucFlags &= (ubiU8)~INO_C_ucStateRead;
        return 0;
    }
    if (!(lHr > INO_C_lDIERR_INPUTLOST && lHr >= 0 && lHr < 2)) {
        p_stState->ucFlags = (ubiU8)(p_stState->ucFlags & ~INO_C_ucStateRead) | INO_C_ucStateError;
        return 0;
    }
    lResult = INO_fn_lReadResult(p_stDI->p_stVtbl->p_fnGetDeviceState(p_stDI, INO_C_ulDIJoyStateSize, &stJoy));
    if (lResult == 0) {
        p_stState->ucFlags &= (ubiU8)~INO_C_ucStateRead;
        return 0;
    }
    if (lResult < 0) {
        p_stState->ucFlags = (ubiU8)(p_stState->ucFlags | INO_C_ucStateError) & ~INO_C_ucStateRead;
        return 0;
    }
    p_stState->a_lAxis[0] = stJoy.lX - p_stCaps->a_stAxis[0].lCenter;
    p_stState->a_lAxis[1] = stJoy.lY - p_stCaps->a_stAxis[1].lCenter;
#ifdef R3_NATIVE
    /* Portage : axes 2 à 5 (Z, Rx, Ry, Rz) aussi. L'IA de la caméra lit à chaque image Action_Pad0_AxeZ et
     * Action_Pad0_AxeV (axes 2 et 5 d'IPT, réglages GAM_g_lIniOption10ba4/10ba8 : stick droit d'une manette PC),
     * mais cette version Mac ne remplissait que X et Y : le stick droit ne tournait pas la caméra.
     * EN: Port: axes 2 to 5 (Z, Rx, Ry, Rz) too. The camera AI reads Action_Pad0_AxeZ and
     * Action_Pad0_AxeV every frame (IPT axes 2 and 5, settings GAM_g_lIniOption10ba4/10ba8: right stick of a PC
     * gamepad), but this Mac version only filled X and Y: the right stick did not turn the camera. */
    p_stState->a_lAxis[2] = stJoy.lZ - p_stCaps->a_stAxis[2].lCenter;
    p_stState->a3_lOtherAxis[0] = stJoy.lRx - p_stCaps->a_stAxis[3].lCenter;
    p_stState->a3_lOtherAxis[1] = stJoy.lRy - p_stCaps->a_stAxis[4].lCenter;
    p_stState->a3_lOtherAxis[2] = stJoy.lRz - p_stCaps->a_stAxis[5].lCenter;
#endif
    p_stState->ulButtons = 0;
    for (b = 0; b < p_stDevice->p_stCaps->ucNbButtons; b++)
        if (stJoy.a32_ucButtons[b] & 0x80)
            p_stState->ulButtons |= 1u << b;
    return 1;
}

/* 0x136030 : lit le clavier dans l'autre tampon de touches (acquis au besoin). 1 si la lecture a réussi
 * EN: reads the keyboard into the other key buffer (acquired if needed). 1 if the read succeeded */
ubiS16 INO_fn_wRealReadKeyboard(stDevice *p_stDevice)
{
    INO_tdstKeyboardState *p_stState = INO_M_p_stKeyboardState(p_stDevice);
    INO_tdstDIDeviceObject *p_stDI;
    ubiU8 *p_ucKeys;
    ubiS32 lResult;

    if ((p_stState->ucFlags & INO_C_ucStateConnected) == 0)
        return 0;
    p_stDI = INO_fn_p_stGetDIDevice(p_stDevice);
    if (p_stDI == NULL)
        return 0;
    p_stDevice->ulTime++;
    p_stState->swCurrentBuffer = 1 - p_stState->swCurrentBuffer;
    p_ucKeys = p_stState->a2_256_ucKeys[p_stState->swCurrentBuffer];
    if (INO_fn_bMustAcquire(p_stState->ucFlags)) {
        lResult = INO_fn_lAcquireResult(p_stDI->p_stVtbl->p_fnAcquire(p_stDI));
        if (lResult == 0)
            return 0;
        if (lResult < 0) {
            p_stDevice->p_stState->ucFlags &= (ubiU8)~INO_C_ucStateRead;
            p_stDevice->p_stState->ucFlags |= INO_C_ucStateError;
            INO_fn_vUpdateLastError(INO_C_uwErrDirectInput);
            return 0;
        }
        p_stDevice->p_stState->ucFlags |= INO_C_ucStateRead;
        p_stDevice->p_stState->ucFlags &= (ubiU8)~INO_C_ucStateError;
    }
    lResult = INO_fn_lReadResult(p_stDI->p_stVtbl->p_fnGetDeviceState(p_stDI, INO_C_ulKeyboardStateSize, p_ucKeys));
    if (lResult == 0) {
        p_stDevice->p_stState->ucFlags &= (ubiU8)~INO_C_ucStateRead;
        return 0;
    }
    if (lResult < 0) {
        INO_fn_vUpdateLastError(INO_C_uwErrDirectInput);
        p_stDevice->p_stState->ucFlags |= INO_C_ucStateError;
        p_stDevice->p_stState->ucFlags &= (ubiU8)~INO_C_ucStateRead;
        return 0;
    }
    return 1;
}

/* Déplacement d'un axe de la souris : multiplié par 5 × la sensibilité (supposé), tronqué, borné à ±1023
 * EN: Movement of a mouse axis: multiplied by 5 × the sensitivity (assumed), truncated, clamped to ±1023 */
static ubiS32 INO_fn_lMouseAxis(stDevice *p_stDevice, ubiS32 lRaw)
{
    MTH_tdxReal xScale = (MTH_tdxReal)(INO_C_dMouseScale * (double)INO_M_p_stMouseState(p_stDevice)->xUnknown3c);
    ubiS32 lValue = R3_FloatToS32((MTH_tdxReal)lRaw * xScale);
    ubiS32 lClamped = lValue > INO_C_lMouseAxisMax ? INO_C_lMouseAxisMax : lValue;

    if (lClamped < -INO_C_lMouseAxisMax)
        return -INO_C_lMouseAxisMax;
    return lClamped;
}

/* 0x137040 : lit la souris (acquise au besoin) : déplacements mis à l'échelle et bornés, boutons. 1 si la lecture
 * a réussi
 * EN: reads the mouse (acquired if needed): movements scaled and clamped, buttons. 1 if the read
 * succeeded */
ubiS16 INO_fn_wRealReadMouse(stDevice *p_stDevice)
{
    INO_tdstMouseState *p_stState = INO_M_p_stMouseState(p_stDevice);
    INO_tdstDIDeviceObject *p_stDI;
    INO_tdstDIMouseState stMouse;
    ubiS32 lResult;
    ubiS16 b;

    if ((p_stState->ucFlags & INO_C_ucStateConnected) == 0)
        return 0;
    p_stDI = INO_fn_p_stGetDIDevice(p_stDevice);
    if (p_stDI == NULL)
        return 0;
    if (INO_fn_bMustAcquire(p_stState->ucFlags)) {
        lResult = INO_fn_lAcquireResult(p_stDI->p_stVtbl->p_fnAcquire(p_stDI));
        if (lResult == 0)
            return 0;
        if (lResult < 0) {
            p_stState->ucFlags = (ubiU8)(p_stState->ucFlags | INO_C_ucStateError) & ~INO_C_ucStateRead;
            INO_fn_vUpdateLastError(INO_C_uwErrDirectInput);
            return 0;
        }
        p_stState->ucFlags = (ubiU8)(p_stState->ucFlags | INO_C_ucStateRead) & ~INO_C_ucStateError;
    }
    lResult = INO_fn_lReadResult(p_stDI->p_stVtbl->p_fnGetDeviceState(p_stDI, INO_C_ulDIMouseStateSize, &stMouse));
    if (lResult == 0) {
        p_stState->ucFlags &= (ubiU8)~INO_C_ucStateRead;
        return 0;
    }
    if (lResult < 0) {
        p_stState->ucFlags = (ubiU8)(p_stState->ucFlags | INO_C_ucStateError) & ~INO_C_ucStateRead;
        INO_fn_vUpdateLastError(INO_C_uwErrDirectInput);
        return 0;
    }
    p_stState->a_lAxis[0] = INO_fn_lMouseAxis(p_stDevice, stMouse.a3_lAxis[0]);
    p_stState->a_lAxis[1] = INO_fn_lMouseAxis(p_stDevice, stMouse.a3_lAxis[1]);
    p_stState->a_lAxis[2] = INO_fn_lMouseAxis(p_stDevice, stMouse.a3_lAxis[2]);
    p_stState->ulButtons = 0;
    for (b = 0; b < p_stDevice->p_stCaps->ucNbButtons; b++)
        if (stMouse.a4_ucButtons[b] & 0x80)
            p_stState->ulButtons |= 1u << b;
    return 1;
}

/* ==== Vague 7 : caractéristiques du clavier ==============================================================
 * EN: ==== Wave 7: keyboard characteristics ================================================================= */

#define INO_C_uwMaxKeyCodes 128               /* au-delà de 127 touches, plus d'ajout
                                               * EN: beyond 127 keys, no more additions */
#define INO_C_swFirstScanKey 1                /* codes DIK 1 à 87 examinés d'office
                                               * EN: DIK codes 1 to 87 always examined */
#define INO_C_swLastScanKey 88
#define INO_C_swDikQ 0x10                     /* touche Q (QWERTY), A en AZERTY | EN: Q key (QWERTY), A in AZERTY */
#define INO_C_ulLoadLayoutActivate 1          /* KLF_ACTIVATE */

extern char INO_g_szKeyboardLayoutName[];

/* Touches DIK étendues examinées en plus de 1 à 87 (pavé numérique, flèches, Windows…)
 * EN: Extended DIK keys examined in addition to 1 to 87 (numeric keypad, arrows, Windows…) */
static const ubiU16 INO_c_a_uwExtraKeys[] = {
    105, 156, 157, 181, 183, 184, 199, 197, 200, 201, 203, 205, 207, 208, 209, 210, 211, 219, 220, 221,
};

/* Touches DIK du pavé numérique et touche virtuelle correspondante (VK_NUMPAD0… VK_DECIMAL)
 * EN: Numeric keypad DIK keys and corresponding virtual key (VK_NUMPAD0… VK_DECIMAL) */
static const ubiU8 INO_c_a2_ucNumPad[][2] = {
    {82, 96}, {79, 97}, {80, 98}, {81, 99}, {75, 100}, {76, 101}, {77, 102}, {71, 103}, {72, 104},
    {73, 105}, {181, 111}, {55, 106}, {74, 109}, {78, 107}, {83, 110},
};

/* Ajoute la touche swKey à la liste des touches examinées (si elle n'y est pas et s'il reste de la place)
 * EN: Adds key swKey to the list of examined keys (if not already there and there is room left) */
static void INO_fn_vAddKeyCode(ubiS16 swKey)
{
    ubiU16 uwNbKeys = INO_g_uwNbKeys;
    ubiS16 swI;

    if (uwNbKeys >= INO_C_uwMaxKeyCodes)
        return;
    for (swI = 0; swI < (ubiS32)uwNbKeys; swI++)
        if (swKey == (ubiS32)INO_g_a_uwKeyCodes[swI])
            return;
    INO_g_a_uwKeyCodes[uwNbKeys] = (ubiU16)swKey;
    INO_g_uwNbKeys = (ubiU16)(INO_g_uwNbKeys + 1);
}

/* 0x1363b0 — clavier : touches examinées, disposition du clavier, pavé numérique ; repère un clavier AZERTY
 * (la touche Q physique donne « a ») ; 0 si le périphérique n'est pas connu ou si ses caractéristiques ne se
 * lisent pas
 * EN: keyboard: examined keys, keyboard layout, numeric keypad; detects an AZERTY keyboard
 * (the physical Q key gives "a"); 0 if the device is unknown or if its characteristics cannot be
 * read */
ubiS16 INO_fn_wInitKeyboardCaps(stDevice *p_stDevice)
{
    ubiS16 swI;
    ubiU32 ulI;
    ubiU8 ucChar;

    for (swI = 0; swI < INO_C_lMaxDevices; swI++)
        if (INO_g_a_stDeviceDesc[swI].hDevice == p_stDevice)
            break;
    if (swI == INO_C_lMaxDevices)
        return 0;
    if (INO_fn_wFillDeviceCaps(p_stDevice) == 0)
        return 0;
    memset(INO_g_a_uwKeyCodes, 0, 256);
    INO_g_uwNbKeys = 0;
    GetKeyboardLayoutNameA(INO_g_szKeyboardLayoutName);
    INO_g_hKeyboardLayout = LoadKeyboardLayoutA(INO_g_szKeyboardLayoutName, INO_C_ulLoadLayoutActivate);
    for (swI = INO_C_swFirstScanKey; swI < INO_C_swLastScanKey; swI++)
        INO_fn_vAddKeyCode(swI);
    for (ulI = 0; ulI < sizeof(INO_c_a_uwExtraKeys) / sizeof(INO_c_a_uwExtraKeys[0]); ulI++)
        INO_fn_vAddKeyCode((ubiS16)INO_c_a_uwExtraKeys[ulI]);
    for (ulI = 0; ulI < sizeof(INO_c_a2_ucNumPad) / sizeof(INO_c_a2_ucNumPad[0]); ulI++)
        INO_g_a256_ucNumPadVirtualKey[INO_c_a2_ucNumPad[ulI][0]] = INO_c_a2_ucNumPad[ulI][1];
    ucChar = (ubiU8)INO_fn_wDikToAscii(INO_C_swDikQ, p_stDevice);
    if (ucChar == 'a' || ucChar == 'A')
        ((INO_tdstKeyboardCaps *)p_stDevice->p_stCaps)->swLayout = 1;
    else
        ((INO_tdstKeyboardCaps *)p_stDevice->p_stCaps)->swLayout = 0;
    return 1;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU8 INO_g_a256_ucKeyState[256];   /* données+0x1eebb0 */
ubiU8 INO_g_a256_ucNumPadVirtualKey[256];   /* données+0x1eeab0 */
ubiS32 INO_g_a2_lFFBDirection[2];   /* données+0x1e1c70 */
ubiU32 INO_g_a2_ulFFBAxes[2] = {0, 0x4u};   /* données+0x10b98 */
void *INO_g_hKeyboardLayout;   /* données+0x1eecb0 */
INO_tdstDIDevCaps INO_g_stDIDevCaps;   /* données+0x1ee8a8 */
INO_tdstDIDevCaps INO_g_stDIDevCapsDX3;   /* données+0x1ee890 */
ubiS16 INO_g_swErmInitDone;   /* données+0x1ee95c */
ubiS16 INO_g_swMmgInitDone;   /* données+0x1ee95a */
char INO_g_szKeyboardLayoutName[9];   /* données+0x1eecb4 */
ubiU32 INO_g_ulDirectInputVersion;   /* données+0x1ee8d4 */
ubiU32 INO_g_ulUnknown1ee8fc;   /* données+0x1ee8fc */
#endif /* R3_NATIVE */
