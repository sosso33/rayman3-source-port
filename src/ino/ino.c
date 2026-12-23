/*
 * ino.c — module INO : axes, directions, historique des états, périphériques, retour de force.
 * Globales : src/ino/globals.tsv (et src/ipt/globals.tsv pour IPT_g_stInput).
 * Commentaire avant chaque fonction : décalages des copies d'origine dans la section de code du fragment Mac.
 *
 * EN: ino.c — INO module: axes, directions, state history, devices, force feedback.
 * Globals: src/ino/globals.tsv (and src/ipt/globals.tsv for IPT_g_stInput).
 * Comment before each function: offsets of the original copies in the code section of the Mac fragment.
 */
#include "ino.h"
#include "../ipt/ipt.h"

/* Opposé d'un entier sur 32 bits avec débordement (neg du PowerPC : -0x80000000 reste 0x80000000)
 * EN: Negation of a 32-bit integer with overflow (PowerPC neg: -0x80000000 stays 0x80000000) */
static ubiS32 INO_fn_lNegate(ubiS32 lValue)
{
    return (ubiS32)(0u - (ubiU32)lValue);
}

/* Index dans l'historique de l'état d'il y a swAge lectures (reste de la division signée, comme l'original)
 * EN: Index in the history of the state from swAge reads ago (remainder of signed division, like the original) */
static ubiS32 INO_fn_lHistoricIndex(stDevice *p_stDevice, ubiS16 swAge)
{
    ubiS32 lSize = p_stDevice->swHistoricSize;

    return (p_stDevice->swHistoricIndex - swAge + lSize) % lSize;
}

/* 0x135a20 : position de l'axe rapportée à son amplitude (0 si l'amplitude n'est pas positive)
 * EN: axis position relative to its amplitude (0 if the amplitude is not positive) */
float INO_M_fGetJoyPos(stDevice *p_stDevice, ubiS32 lAxis)
{
    float fRange = (float)p_stDevice->p_stCaps->a_stAxis[lAxis].lRange;

    if (!(fRange > 0.0f))
        return 0.0f;
    return (float)p_stDevice->p_stState->a_lAxis[lAxis] / fRange;
}

/* 0x135ac0 : boutons d'il y a swAge lectures | EN: buttons from swAge reads ago */
ubiU32 INO_fn_ulJoyPreviousButtons(stDevice *p_stDevice, ubiS16 swAge)
{
    return p_stDevice->d_stHistoric[INO_fn_lHistoricIndex(p_stDevice, swAge)].ulButtons;
}

/* 0x135b30 : directions d'il y a swAge lectures | EN: directions from swAge reads ago */
ubiU16 INO_fn_uwJoyPreviousDirections(stDevice *p_stDevice, ubiS16 swAge)
{
    return p_stDevice->d_stHistoric[INO_fn_lHistoricIndex(p_stDevice, swAge)].uwDirections;
}

/* 0x134a30 : ajoute l'état courant à l'historique circulaire. Les champs de la manette sont relus après chaque
 * écriture dans l'historique, comme l'original (les zones peuvent se recouvrir).
 * EN: adds the current state to the circular history. The gamepad fields are reread after each
 * write to the history, like the original (the areas may overlap). */
void INO_fn_vActualizeHistoricJoystick(stDevice *p_stDevice)
{
    INO_tdstJoyState *p_stState = p_stDevice->p_stState;
    INO_tdstJoyHistoric *d_stHistoric = p_stDevice->d_stHistoric;
    ubiS16 swIndex;

    if (p_stDevice->swHistoricCount == 0) {
        d_stHistoric[0].ulTime = p_stDevice->ulTime;
        d_stHistoric[0].ulButtons = p_stState->ulButtons;
        d_stHistoric[0].uwDirections = p_stState->uwDirections;
        p_stDevice->swHistoricCount = 1;
        return;
    }
    swIndex = p_stDevice->swHistoricIndex + 1;
    p_stDevice->swHistoricIndex = swIndex;
    if (swIndex == p_stDevice->swHistoricSize)
        p_stDevice->swHistoricIndex = 0;
    if (p_stDevice->swHistoricCount != p_stDevice->swHistoricSize)
        p_stDevice->swHistoricCount = p_stDevice->swHistoricCount + 1;
    d_stHistoric[p_stDevice->swHistoricIndex].ulTime = p_stDevice->ulTime;
    d_stHistoric[p_stDevice->swHistoricIndex].ulButtons = p_stState->ulButtons;
    d_stHistoric[p_stDevice->swHistoricIndex].uwDirections = p_stState->uwDirections;
}

/* 0x134b30 : bits de direction d'après la position des trois axes et leur zone morte
 * EN: direction bits from the position of the three axes and their dead zone */
void INO_fn_vUpDateDirectionJoystick(stDevice *p_stDevice)
{
    INO_tdstJoyState *p_stState = p_stDevice->p_stState;
    INO_tdstJoyCaps *p_stCaps = p_stDevice->p_stCaps;
    ubiS32 lDeadZone;

    p_stState->uwDirections = 0;

    lDeadZone = p_stCaps->a_stAxis[0].lDeadZone;
    if (p_stState->a_lAxis[0] < INO_fn_lNegate(lDeadZone))
        p_stState->uwDirections |= INO_C_uwDirLeft;
    else if (p_stState->a_lAxis[0] > lDeadZone)
        p_stState->uwDirections |= INO_C_uwDirRight;

    lDeadZone = p_stCaps->a_stAxis[1].lDeadZone;
    if (p_stState->a_lAxis[1] > lDeadZone)
        p_stState->uwDirections |= INO_C_uwDirDown;
    else if (p_stState->a_lAxis[1] < INO_fn_lNegate(lDeadZone))
        p_stState->uwDirections |= INO_C_uwDirUp;

    lDeadZone = p_stCaps->a_stAxis[2].lDeadZone;
    if (p_stState->a_lAxis[2] < INO_fn_lNegate(lDeadZone))
        p_stState->uwDirections |= INO_C_uwDirAxis3Minus;
    else if (p_stState->a_lAxis[2] > lDeadZone)
        p_stState->uwDirections |= INO_C_uwDirAxis3Plus;
}

/* ==== Périphériques : activation, lecture, historique du clavier et de la souris, retour de force,
 * raccordement d'une manette à un emplacement d'IPT.
 * EN: ==== Devices: activation, reading, keyboard and mouse history, force feedback,
 * linking a gamepad to an IPT slot. */
/* Gestionnaire d'erreurs : code d'erreur du module INO et erreurs signalées
 * EN: Error handler: INO module error code and reported errors */
#define INO_C_uwErmModuleError 6
#define INO_C_uwErrNotInitialized 4

#define INO_C_uwTypeJoystickToCreate 20   /* type demandé par INO_fn_hConnectThisDevice
                                           * EN: type requested by INO_fn_hConnectThisDevice */
#define INO_C_uwTypeMouse 18
#define INO_C_swJoystickHistoricSize 2
#define INO_C_xFFBMagnitudeScale 10000.0f /* force d'un effet : 10000 = 1 | EN: force of an effect: 10000 = 1 */
#define IPT_C_scDefaultAxisMin (-50)       /* bornes par défaut des axes d'une manette raccordée
                                            * EN: default bounds of the axes of a linked gamepad */
#define IPT_C_scDefaultAxisMax 50

/* Ajoute un élément à l'historique circulaire et renvoie son index (champs relus après chaque écriture, comme
 * l'original)
 * EN: Adds an element to the circular history and returns its index (fields reread after each write, like
 * the original) */
static ubiS16 INO_fn_swNextHistoricIndex(stDevice *p_stDevice)
{
    ubiS16 swIndex = p_stDevice->swHistoricIndex + 1;

    p_stDevice->swHistoricIndex = swIndex;
    if (swIndex == p_stDevice->swHistoricSize)
        p_stDevice->swHistoricIndex = 0;
    if (p_stDevice->swHistoricCount != p_stDevice->swHistoricSize)
        p_stDevice->swHistoricCount = p_stDevice->swHistoricCount + 1;
    return p_stDevice->swHistoricIndex;
}

/* 0x1348b0 */
void INO_fn_vUpdateLastError(ubiU16 uwError)
{
    Erm_fn_v_UpdateLastError(INO_C_uwErmModuleError, INO_g_ucErmModuleId, 0, uwError, -1, 255, 255, NULL);
}

/* 0x133780 : marque actif un périphérique créé par INO (le test d'initialisation est fait deux fois)
 * EN: marks as active a device created by INO (the initialization test is done twice) */
ubiS16 INO_fn_wActivateDevice(stDevice *p_stDevice)
{
    if (!INO_fn_bCheckInit())
        return 0;
    if (!INO_fn_bCheckInit() || p_stDevice == NULL || !INO_fn_bIsCreatedDevice(p_stDevice))
        return 0;
    p_stDevice->p_stState->ucFlags |= INO_C_ucStateActive;
    return 1;
}

/* 0x133540 */
ubiS16 INO_fn_wDeactivateDevice(stDevice *p_stDevice)
{
    if (!INO_fn_bCheckInit())
        return 0;
    if (!INO_fn_bCheckInit() || p_stDevice == NULL || !INO_fn_bIsCreatedDevice(p_stDevice))
        return 0;
    p_stDevice->p_stState->ucFlags &= (ubiU8)~INO_C_ucStateActive;
    return 1;
}

/* 0x133b30 */
ubiS16 INO_fn_wInvalidateHandle(stDevice **p_hDevice)
{
    if (!INO_fn_bCheckInit())
        return 0;
    *p_hDevice = NULL;
    return 1;
}

/* 0x134930 */
ubiU32 INO_fn_ulGetMonkeyValue(void)
{
    return INO_g_ulMonkeyValue;
}

/* 0x134970 */
void INO_fn_vSetMonkeyValue(ubiU32 ulValue)
{
    INO_g_ulMonkeyValue = ulValue;
}

/* 0x137c80 */
stDevice *INO_fn_hCreateMouseDevice(ubiS16 swHistoricSize)
{
    if (INO_g_lMouseAvailable == 0)
        return NULL;
    return INO_fn_hCreateDevice(INO_C_uwTypeMouse, swHistoricSize);
}

/* 0x134680 : libère tous les périphériques | EN: frees all devices */
void INO_fn_vRelease(void)
{
    ubiS32 i;

    if (INO_g_swInitDone != 0) {
        for (i = 0; i < INO_C_lMaxDevices; i++) {
            if (INO_g_a_hDevice[i] != NULL)
                INO_fn_wReleaseDevice(INO_g_a_hDevice[i]);
        }
        INO_fn_vReleaseAllDevices();
    }
    INO_g_swInitDone = 0;
}

/* ---- Lecture | EN: ---- Reading */

/* 0x1355b0 : lecture (réelle ou simulée) puis directions et historique
 * EN: read (real or simulated) then directions and history */
ubiS16 INO_fn_wReadJoystick(stDevice *p_stDevice)
{
    ubiS16 swResult;

    if ((INO_fn_ulGetMonkeyValue() & INO_C_ulMonkeyJoystick) == INO_C_ulMonkeyJoystick)
        swResult = INO_fn_wReadJoystickMonkey(p_stDevice);
    else
        swResult = INO_fn_wRealReadJoystick(p_stDevice);
    if (swResult != 0) {
        INO_fn_vUpDateDirectionJoystick(p_stDevice);
        INO_fn_vActualizeHistoricJoystick(p_stDevice);
    }
    return swResult;
}

/* 0x1362d0 : lecture du clavier ; en lecture simulée, on bascule seulement de tampon
 * EN: keyboard read; in simulated read, only the buffer is switched */
ubiS16 INO_fn_wReadKeyboard(stDevice *p_stDevice)
{
    ubiS16 swResult;

    if ((INO_fn_ulGetMonkeyValue() & INO_C_ulMonkeyKeyboard) == INO_C_ulMonkeyKeyboard) {
        INO_tdstKeyboardState *p_stState = INO_M_p_stKeyboardState(p_stDevice);
        p_stState->ucFlags |= INO_C_ucStateRead;
        INO_M_p_stKeyboardState(p_stDevice)->ucFlags &= (ubiU8)~INO_C_ucStateError;
        p_stDevice->ulTime = p_stDevice->ulTime + 1;
        p_stState->swCurrentBuffer = (ubiS16)(1 - p_stState->swCurrentBuffer);
        swResult = 1;
    } else {
        swResult = INO_fn_wRealReadKeyboard(p_stDevice);
    }
    if (swResult != 0)
        INO_fn_wUpdataDataForKeyBoard(p_stDevice);
    return swResult;
}

/* 0x137770 : lecture de la souris (une lecture réelle avec un bouton enfoncé arrête la lecture simulée), puis
 * historique
 * EN: mouse read (a real read with a button pressed stops the simulated read), then
 * history */
ubiS16 INO_fn_wReadMouse(stDevice *p_stDevice)
{
    ubiS16 swResult;

    if (INO_fn_ulGetMonkeyValue() != 0 && INO_fn_ulGetMonkeyValue() != 1) {
        INO_fn_wRealReadMouse(p_stDevice);
        if (p_stDevice->p_stState->ulButtons != 0)
            INO_fn_vSetMonkeyValue(1);
    }
    if ((INO_fn_ulGetMonkeyValue() & INO_C_ulMonkeyMouse) == INO_C_ulMonkeyMouse)
        swResult = INO_fn_wReadMonkeyMouse(p_stDevice);
    else
        swResult = INO_fn_wRealReadMouse(p_stDevice);
    if (swResult != 0) {
        INO_tdstJoyState *p_stState;
        INO_tdstMouseHistoric *d_stHistoric;
        ubiS16 swCount;

        INO_fn_vActualizeDeviceValueMouse(p_stDevice);
        swCount = p_stDevice->swHistoricCount;
        p_stState = p_stDevice->p_stState;
        d_stHistoric = (INO_tdstMouseHistoric *)(void *)p_stDevice->d_stHistoric;
        if (swCount == 0) {
            d_stHistoric[0].ulTime = p_stDevice->ulTime;
            d_stHistoric[0].ulButtons = p_stState->ulButtons;
            p_stDevice->swHistoricCount = 1;
        } else {
            INO_fn_swNextHistoricIndex(p_stDevice);
            d_stHistoric[p_stDevice->swHistoricIndex].ulTime = p_stDevice->ulTime;
            d_stHistoric[p_stDevice->swHistoricIndex].ulButtons = p_stState->ulButtons;
        }
    }
    return swResult;
}

/* 0x135c30 : après une lecture du clavier : dernière touche enfoncée et son caractère (ajouté aux caractères
 * tapés), touches enfoncées dans l'historique si l'état d'une touche a changé
 * EN: after a keyboard read: last key pressed and its character (added to the typed
 * characters), keys pressed into the history if the state of a key changed */
ubiS16 INO_fn_wUpdataDataForKeyBoard(stDevice *p_stDevice)
{
    INO_tdstKeyboardState *p_stState = INO_M_p_stKeyboardState(p_stDevice);
    INO_tdstKeyboardHistoric *d_stHistoric = (INO_tdstKeyboardHistoric *)(void *)p_stDevice->d_stHistoric;
    ubiS32 lBuffer = p_stState->swCurrentBuffer;
    ubiU8 *d_ucNow = p_stState->a2_256_ucKeys[lBuffer];
    ubiU8 *d_ucBefore = p_stState->a2_256_ucKeys[1 - lBuffer];
    ubiS16 a8_swPressed[INO_C_lMaxKeysInHistoric];
    ubiS16 swChanged = 0, swNewKey = 0, swNbPressed = 0;
    ubiU16 i;

    for (i = 0; i < INO_g_uwNbKeys; i++) {
        ubiU16 uwKey = INO_g_a_uwKeyCodes[i];
        ubiU8 ucNow = d_ucNow[uwKey];
        if (ucNow != d_ucBefore[uwKey]) {
            swChanged = 1;
            if (ucNow != 0) {
                p_stState->swLastKey = (ubiS16)uwKey;
                swNewKey = 1;
            }
        }
        if (swNbPressed < INO_C_lMaxKeysInHistoric && d_ucNow[uwKey] != 0)
            a8_swPressed[swNbPressed++] = (ubiS16)uwKey;
    }

    if (swNewKey != 0) {
        ubiS16 swAscii = INO_fn_wDikToAscii(p_stState->swLastKey, p_stDevice);
        p_stState->swAscii = swAscii;
        if (swAscii != 0) {
            if (p_stState->swNbTyped == INO_C_lTypedBufferSize) {
                /* tampon plein : on décale et on met le caractère à la fin
                 * EN: buffer full: shift and put the character at the end */
                ubiU16 j;
                for (j = 0; j < INO_C_lTypedBufferSize - 1; j++)
                    p_stState->a32_cTyped[j] = p_stState->a32_cTyped[j + 1];
                p_stState->a32_cTyped[INO_C_lTypedBufferSize - 1] = (char)p_stState->swAscii;
            } else {
                p_stState->a32_cTyped[p_stState->swNbTyped] = (char)swAscii;
                p_stState->swNbTyped = p_stState->swNbTyped + 1;
            }
        }
    } else {
        p_stState->swAscii = 0;
    }

    if (p_stDevice->swHistoricCount == 0) {
        d_stHistoric[0].ulTime = p_stDevice->ulTime;
        d_stHistoric[0].swNbKeys = 0;
        p_stDevice->swHistoricCount = 1;
        swChanged = 0;
    } else if (swChanged != 0) {
        ubiS16 k;
        INO_fn_swNextHistoricIndex(p_stDevice);
        d_stHistoric[p_stDevice->swHistoricIndex].ulTime = p_stDevice->ulTime;
        d_stHistoric[p_stDevice->swHistoricIndex].swNbKeys = 0;
        for (k = 0; k < swNbPressed; k++)
            d_stHistoric[p_stDevice->swHistoricIndex].a8_swKeys[k] = a8_swPressed[k];
        d_stHistoric[p_stDevice->swHistoricIndex].swNbKeys = swNbPressed;
    }
    p_stState->swChanged = swChanged;
    return 1;
}

/* ---- Raccordement d'une manette (emplacement lPad d'IPT) | EN: ---- Linking a gamepad (IPT slot lPad) */

/* 0x140260 : crée la manette lPad ; si elle est présente, l'emplacement d'IPT est réinitialisé (actions des axes
 * et des boutons aussi, sauf si ulKeepActions), sinon elle est aussitôt libérée
 * EN: creates gamepad lPad; if it is present, the IPT slot is reset (axis and button actions
 * too, unless ulKeepActions), otherwise it is immediately freed */
stDevice *INO_fn_hConnectThisDevice(ubiS32 lPad, ubiU32 ulKeepActions)
{
    stDevice *p_stDevice = INO_fn_hCreateDevice(INO_C_uwTypeJoystickToCreate, INO_C_swJoystickHistoricSize);
    IPT_tdstDeviceSlot *p_stSlot;
    ubiS32 i;

    if (p_stDevice == NULL)
        return NULL;
    if ((p_stDevice->p_stState->ucFlags & INO_C_ucStateConnected) == 0) {
        INO_fn_wReleaseDevice(p_stDevice);
        return p_stDevice;
    }
    p_stSlot = &IPT_g_stInput.a_stSlot[IPT_C_lFirstPadSlot + lPad];
    p_stSlot->hDevice = p_stDevice;
    p_stSlot->ucState = IPT_C_ucSlotActive;
    p_stSlot->scMinAxeX = IPT_C_scDefaultAxisMin;
    p_stSlot->scMaxAxeX = IPT_C_scDefaultAxisMax;
    p_stSlot->scMinAxeY = IPT_C_scDefaultAxisMin;
    p_stSlot->scMaxAxeY = IPT_C_scDefaultAxisMax;
    p_stSlot->scCenterX = 0;
    p_stSlot->scCenterY = 0;
    /* vague 10 : condition inversée corrigée (relue sur l'assembleur, 0x1402e8 : bf eq = ulKeepActions non nul →
     * actions gardées)
     * EN: wave 10: inverted condition fixed (reread in the assembly, 0x1402e8: bf eq = ulKeepActions non-zero →
     * actions kept) */
    if (ulKeepActions == 0) {
        p_stSlot->hJoyAxeX = NULL;
        p_stSlot->hJoyAxeY = NULL;
    }
    p_stSlot->hKeyLeft = NULL;
    p_stSlot->hKeyRight = NULL;
    p_stSlot->hKeyUp = NULL;
    p_stSlot->hKeyDown = NULL;
    p_stSlot->hKeySpeed = NULL;
    p_stSlot->bKeyboardCancelInertia = 0;
    if (ulKeepActions == 0) {   /* vague 10 : idem (0x140318) | EN: wave 10: same (0x140318) */
        for (i = 0; i < IPT_C_lNbPadButtons; i++) {
            p_stSlot->a_hKeyButton[i] = NULL;
            p_stSlot->a_hPadButton[i] = NULL;
        }
    }
    IPT_g_stInput.ucJoystickState = IPT_C_ucSlotActive;
    return p_stDevice;
}

/* ---- Retour de force | EN: ---- Force feedback */

/* 0x131220 : arrête l'effet scEffect en le relançant avec une atténuation (rend le numéro du nouvel effet, -1 si
 * impossible)
 * EN: stops effect scEffect by restarting it with an attenuation (returns the number of the new effect, -1 if
 * impossible) */
char INO_fn_cStopFFBEffectWithFade(ubiU32 ulTime, stDevice *p_stDevice, ubiS8 scEffect, MTH_tdxReal xFadeIn,
                                   MTH_tdxReal xFadeOut)
{
    MTH_tdxReal xMagnitude;
    char cResult;
    ubiS16 i;

    if (p_stDevice == NULL || p_stDevice->p_stCaps->bForceFeedback == 0)
        return -1;
    if (scEffect == -1 || scEffect >= INO_C_lNbFFBEffects)
        return -1;
    for (i = 0; i < INO_C_lMaxDevices; i++) {
        if (INO_g_a_stDeviceDesc[i].hDevice == p_stDevice)
            break;
    }
    if (i == INO_C_lMaxDevices)
        return -1;
    xMagnitude = (MTH_tdxReal)INO_g_a_stDeviceDesc[i].a3_stEffect[scEffect].lMagnitude / INO_C_xFFBMagnitudeScale;
    cResult = INO_fn_cCreateAndLaunchConstantFFBEffect(ulTime, p_stDevice, xMagnitude, 0.0f, xMagnitude, 0.0f, xFadeIn,
                                                      xFadeOut);
    INO_fn_vStopFFBEffect(ulTime, p_stDevice, scEffect);
    return cResult;
}

/* Arrête les effets d'un périphérique à retour de force | EN: Stops the effects of a force-feedback device */
static void INO_fn_vStopAllEffects(ubiU32 ulTime, stDevice *p_stDevice)
{
    ubiS8 scEffect;

    for (scEffect = 0; scEffect < INO_C_lNbFFBEffects; scEffect++)
        INO_fn_vStopFFBEffect(ulTime, p_stDevice, scEffect);
}

/* 0x1313b0 */
void INO_fn_vStopAllFFBEffectForAllDevice(ubiU32 ulTime)
{
    ubiS8 i;

    for (i = 0; i < INO_C_lMaxDevices; i++) {
        stDevice *p_stDevice = INO_g_a_stDeviceDesc[i].hDevice;
        if (p_stDevice != NULL && p_stDevice->p_stCaps->bForceFeedback != 0)
            INO_fn_vStopAllEffects(ulTime, p_stDevice);
    }
}

/* 0x131490 */
void INO_fn_vStopAllFFBEffectForDevice(ubiU32 ulTime, stDevice *p_stDevice)
{
    if (p_stDevice == NULL || p_stDevice->p_stCaps->bForceFeedback == 0)
        return;
    INO_fn_vStopAllEffects(ulTime, p_stDevice);
}

/* ===================================================================================================== *
 * Nombre de périphériques, lecture de tous les périphériques, souris et fenêtre d'affichage (lot jeu)
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Number of devices, reading all devices, mouse and display window (game batch)
 * ===================================================================================================== */
#include "../gld/gld.h"
#include "../platform/r3_port.h"

extern ubiU8 GLD_g_ucErmModuleId;

#define INO_C_uwErrMouseBadGLDDevice 9
#define INO_C_uwErrMouseNoGLDAttributes 10
#define INO_C_ulErrNotInitialized 4
#define INO_C_swReadAndTestConnection 1

/* 0x132c60 — nombre de périphériques disponibles du type demandé (INO_C_uwTypeAnyJoystick : toutes les
 * manettes) ; 0 si DirectInput n'est pas créé
 * EN: number of available devices of the requested type (INO_C_uwTypeAnyJoystick: all
 * gamepads); 0 if DirectInput is not created */
ubiS16 INO_fn_wGetNbDevices(ubiU16 uwType)
{
    INO_tdstDeviceDesc *p_stDesc = INO_g_a_stDeviceDesc;
    ubiS16 swCount = 0;
    ubiS16 i;
    ubiU8 ucType;

    if (INO_g_p_stDirectInput == NULL)
        return 0;
    for (i = 0; i < INO_C_lMaxDevices; i++, p_stDesc++) {
        ucType = (ubiU8)p_stDesc->ulType;
        if (uwType == INO_C_uwTypeAnyJoystick) {
            if (ucType >= INO_C_ucFirstJoystickType && ucType <= INO_C_ucLastJoystickType)
                swCount++;
        } else if (uwType == ucType) {
            swCount++;
        }
    }
    return swCount;
}

/* 0x1339c0 — lit tous les périphériques actifs du type demandé (swMode 1 : connexion testée d'abord) ; vrai si
 * toutes les lectures ont réussi
 * EN: reads all active devices of the requested type (swMode 1: connection tested first); true if
 * all reads succeeded */
ubiS16 INO_fn_wReadAllDevices(ubiU16 uwType, ubiS16 swMode)
{
    ubiS16 swResult = 1;
    stDevice *p_stDevice;
    ubiS32 i;

    if (INO_g_swInitDone == 0) {
        Erm_fn_v_UpdateLastError(6, INO_g_ucErmModuleId, 0, INO_C_ulErrNotInitialized, -1, 255, 255, NULL);
        return 0;
    }
    for (i = 0; i < INO_C_lMaxDevices; i++) {
        p_stDevice = INO_g_a_hDevice[i];
        if (p_stDevice == NULL || uwType != p_stDevice->uwType)
            continue;
        if (!(p_stDevice->p_stState->ucFlags & INO_C_ucStateActive))
            continue;
        if (swMode == INO_C_swReadAndTestConnection)
            INO_fn_wIsConnected(p_stDevice);
        p_stDevice = INO_g_a_hDevice[i];
        if (p_stDevice->p_stState->ucFlags & INO_C_ucStateConnected)
            swResult = (ubiS16)(swResult & p_stDevice->p_fnRead(p_stDevice));
        if (Erm_fn_uwCheckError(INO_g_ucErmModuleId, 0))
            Erm_fn_ClearLastError(0);
    }
    return swResult;
}

/* 0x137b50 — associe la souris au périphérique d'affichage swGLDDevice (pointeur ramené en haut à gauche)
 * EN: associates the mouse with display device swGLDDevice (pointer moved back to the top left) */
ubiS16 INO_fn_wLinkMouseWithGLD(stDevice *p_stDevice, ubiS16 swGLDDevice)
{
    INO_tdstMouseState *p_stState = INO_M_p_stMouseState(p_stDevice);
    GLD_tdstDeviceAttributes stAttributes;

    if (GLD_bIsDeviceHandleValid(swGLDDevice) == 0) {
        INO_fn_vUpdateLastError(INO_C_uwErrMouseBadGLDDevice);
        return 0;
    }
    if (GLD_bGetDeviceAttributes(swGLDDevice, &stAttributes) == 0) {
        if (Erm_fn_uwCheckError(GLD_g_ucErmModuleId, 0))
            Erm_fn_ClearLastError(0);
        INO_fn_vUpdateLastError(INO_C_uwErrMouseNoGLDAttributes);
        return 0;
    }
    INO_M_p_stMouseState(p_stDevice)->ucFlags |= INO_C_ucStateLinkedToGLD;
    p_stState->swGLDDevice = swGLDDevice;
    p_stState->xUnknown2c = 1.0f;
    p_stState->xSensitivity = 1.0f;
    p_stState->xX = 0.0f;
    p_stState->xY = 0.0f;
    SetCursorPos(0, 0);
    return 1;
}

/* Position du pointeur sur un axe, rapportée à la taille de la fenêtre et bornée à [0, 1]
 * EN: Pointer position on one axis, relative to the window size and clamped to [0, 1] */
static void INO_fn_vSetMouseAxis(MTH_tdxReal *p_xAxis, ubiS32 lOffset, ubiU32 ulSize)
{
    *p_xAxis = (MTH_tdxReal)lOffset / (MTH_tdxReal)(ulSize - 1);
    if (*p_xAxis < 0.0f)
        *p_xAxis = 0.0f;
    if (*p_xAxis > 1.0f)
        *p_xAxis = 1.0f;
}

/* 0x136e80 — position de la souris dans la fenêtre d'affichage associée
 * EN: mouse position in the associated display window */
void INO_fn_vActualizeDeviceValueMouse(stDevice *p_stDevice)
{
    INO_tdstMouseState *p_stState = INO_M_p_stMouseState(p_stDevice);
    GLD_tdstDeviceAttributes stAttributes;
    ubiS32 a2_lCursor[2];

    if (!(p_stState->ucFlags & INO_C_ucStateLinkedToGLD))
        return;
    if (GLD_bGetDeviceAttributes(p_stState->swGLDDevice, &stAttributes) == 0 || GetCursorPos(a2_lCursor) == 0) {
        if (Erm_fn_uwCheckError(GLD_g_ucErmModuleId, 0))
            Erm_fn_ClearLastError(0);
        INO_fn_vUpdateLastError(INO_C_uwErrMouseNoGLDAttributes);
        return;
    }
    /* l'original divise x par le champ +4 et y par le champ +0 des attributs
     * EN: the original divides x by field +4 and y by field +0 of the attributes */
    INO_fn_vSetMouseAxis(&p_stState->xX, a2_lCursor[0] - stAttributes.lWindowLeft, stAttributes.ulHeight);
    INO_fn_vSetMouseAxis(&p_stState->xY, a2_lCursor[1] - stAttributes.lWindowTop, stAttributes.ulWidth);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU8 GLD_g_ucErmModuleId = 0xffu;   /* données+0x133c4 */
struct stDevice *INO_g_a_hDevice[INO_C_lMaxDevices];   /* données+0x1ee908 */
INO_tdstDeviceDesc INO_g_a_stDeviceDesc[INO_C_lMaxDevices];   /* données+0x1e1c80 */
ubiU16 INO_g_a_uwKeyCodes[256];   /* données+0x1ee9b0 */
ubiS32 INO_g_lMouseAvailable;   /* données+0x1eecd8 */
INO_tdstDirectInputObject *INO_g_p_stDirectInput;   /* données+0x1ee8e0 */
ubiS16 INO_g_swInitDone;   /* données+0x1ee958 */
ubiS16 INO_g_swNbDevices;   /* données+0x1ee904 */
ubiU8 INO_g_ucErmModuleId = 0xffu;   /* données+0x133c9 */
ubiU32 INO_g_ulMonkeyValue;   /* données+0x1ee900 */
ubiU16 INO_g_uwNbKeys;   /* données+0x1ee9a8 */
#endif /* R3_NATIVE */
