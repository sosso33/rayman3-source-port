/*
 * ipt_pad.c — module IPT : emplacements de périphériques, réglages des manettes, retour de force.
 * Globales : src/ipt/globals.tsv. Commentaire avant chaque fonction : décalages des copies d'origine.
 * EN: ipt_pad.c — IPT module: device slots, gamepad settings, force feedback.
 * Globals: src/ipt/globals.tsv. Comment before each function: offsets of the original copies.
 */
#include "ipt.h"
#include "../ino/ino.h"

/* Emplacement de la manette ucPad (les deux premiers emplacements sont ceux du clavier et d'un autre
 * périphérique)
 * EN: Slot of gamepad ucPad (the first two slots are those of the keyboard and another
 * device) */
#define IPT_M_p_stPadSlot(lPad) (&IPT_g_stInput.a_stSlot[IPT_C_lFirstPadSlot + (lPad)])

/* 0x13fe50 */
ubiU8 IPT_fn_bIsEnabled(void)
{
    return IPT_g_bIsEnabled;
}

/* ---- Retour de force : relais vers INO avec le périphérique de la manette
 * EN: ---- Force feedback: relay to INO with the gamepad's device */

/* 0x13e720 */
void IPT_fn_vResumeAllConstantFFBEffectForAllDevices(ubiU32 ulTime)
{
    INO_fn_vResumeAllFFBEffectForAllDevice(ulTime);
}

/* 0x13e790 */
void IPT_fn_vPauseAllConstantFFBEffectForAllDevices(ubiU32 ulTime)
{
    INO_fn_vPauseAllFFBEffectForAllDevice(ulTime);
}

/* 0x13e800 */
char IPT_fn_cStopFFBEffectWithFade(ubiU32 ulTime, ubiU8 ucPad, ubiS8 scEffect, MTH_tdxReal xA, MTH_tdxReal xB)
{
    return INO_fn_cStopFFBEffectWithFade(ulTime, IPT_M_p_stPadSlot(ucPad)->hDevice, scEffect, xA, xB);
}

/* 0x13e870 */
void IPT_fn_vStopAllConstantFFBEffectForAllDevices(ubiU32 ulTime)
{
    INO_fn_vStopAllFFBEffectForAllDevice(ulTime);
}

/* 0x13e8e0 */
void IPT_fn_vStopAllConstantFFBEffectForDevice(ubiU32 ulTime, ubiU8 ucPad)
{
    INO_fn_vStopAllFFBEffectForDevice(ulTime, IPT_M_p_stPadSlot(ucPad)->hDevice);
}

/* 0x13e960 */
void IPT_fn_vStopFFBEffect(ubiU32 ulTime, ubiU8 ucPad, ubiS8 scEffect)
{
    INO_fn_vStopFFBEffect(ulTime, IPT_M_p_stPadSlot(ucPad)->hDevice, scEffect);
}

/* 0x13ea50 */
void IPT_fn_vStopPreCreatedFFBEffect(ubiU32 ulTime, ubiU8 ucPad, ubiS8 scEffect)
{
    INO_fn_vStopPreCreatedFFBEffect(ulTime, IPT_M_p_stPadSlot(ucPad)->hDevice, scEffect);
}

/* 0x13eac0 */
void IPT_fn_vStartPreCreatedFFBEffect(ubiU32 ulTime, ubiU8 ucPad, ubiS8 scEffect)
{
    INO_fn_vStartPreCreatedFFBEffect(ulTime, IPT_M_p_stPadSlot(ucPad)->hDevice, scEffect);
}

/* 0x13eb30 */
void IPT_fn_vDeleteAllPreCreatedConstantFFBEffectForAllDevices(void)
{
    INO_fn_vDeleteAllPreCreatedConstantFFBEffectForAllDevices();
}

/* 0x13eba0 */
void IPT_fn_vDeleteAllPreCreatedConstantFFBEffectForDevice(ubiU8 ucPad)
{
    INO_fn_vDeleteAllPreCreatedConstantFFBEffectForDevice(IPT_M_p_stPadSlot(ucPad)->hDevice);
}

/* 0x13ec30 */
void IPT_fn_vDeletePreCreatedConstantFFBEffect(ubiU8 ucPad, ubiS8 scEffect)
{
    INO_fn_vDeletePreCreatedConstantFFBEffect(IPT_M_p_stPadSlot(ucPad)->hDevice, scEffect);
}

/* 0x13e680 : retour de force de chaque périphérique (emplacements 1 à 18), sauf à la date 0
 * EN: force feedback of each device (slots 1 to 18), except at date 0 */
void IPT_fn_vForceFeedBackRunTime(ubiU32 ulTime)
{
    ubiU32 i;

    if (ulTime == 0)
        return;
    for (i = 1; i < IPT_C_lNbDeviceSlots; i++)
        INO_fn_vForceFeedBackRunTime(ulTime, IPT_g_stInput.a_stSlot[i].hDevice);
}

/* ---- Réglages des manettes | EN: ---- Gamepad settings */

/* 0x140500 */
void IPT_fn_vGetJoystickAxesForPadNumber2(ubiU8 ucPad, IPT_tdstEntryElement **p_hAxeX, IPT_tdstEntryElement **p_hAxeY)
{
    IPT_tdstDeviceSlot *p_stSlot = IPT_M_p_stPadSlot(ucPad);

    *p_hAxeX = p_stSlot->hJoyAxeX2;
    *p_hAxeY = p_stSlot->hJoyAxeY2;
}

/* 0x1405a0 */
void IPT_fn_vSetJoystickAxesForPadNumber2(ubiU8 ucPad, IPT_tdstEntryElement *hAxeX, IPT_tdstEntryElement *hAxeY,
                                          IPT_tdstEntryElement *hAxeX2, IPT_tdstEntryElement *hAxeY2)
{
    IPT_tdstDeviceSlot *p_stSlot = IPT_M_p_stPadSlot(ucPad);

    p_stSlot->hJoyAxeX = hAxeX;
    p_stSlot->hJoyAxeY = hAxeY;
    p_stSlot->hJoyAxeX2 = hAxeX2;
    p_stSlot->hJoyAxeY2 = hAxeY2;
}

/* 0x1409a0 */
void IPT_fn_vSetKeyAndPadButtonForPadNumber(ubiU8 ucPad, ubiU8 ucButton, IPT_tdstEntryElement *hKey,
                                            IPT_tdstEntryElement *hPadButton)
{
    IPT_tdstDeviceSlot *p_stSlot = IPT_M_p_stPadSlot(ucPad);

    p_stSlot->a_hKeyButton[ucButton] = hKey;
    p_stSlot->a_hPadButton[ucButton] = hPadButton;
}

/* 0x140a40 */
ubiS32 IPT_fn_xGetSectorForPadNumber(ubiU8 ucPad)
{
    return IPT_M_p_stPadSlot(ucPad)->lSector;
}

/* 0x140a90 */
void IPT_fn_vSetSectorForPadNumber(ubiU8 ucPad, ubiS32 lSector)
{
    IPT_M_p_stPadSlot(ucPad)->lSector = lSector;
}

/* 0x140ae0 */
MTH_tdxReal IPT_fn_xGetRotationAngleForPadNumber(ubiU8 ucPad)
{
    return IPT_M_p_stPadSlot(ucPad)->xRotationAngle;
}

/* 0x140b40 */
void IPT_fn_vSetRotationAngleForPadNumber(ubiU8 ucPad, MTH_tdxReal xAngle)
{
    IPT_M_p_stPadSlot(ucPad)->xRotationAngle = xAngle;
}

/* 0x140ba0 */
MTH_tdxReal IPT_fn_xGetTrueAnalogForceForPadNumber(ubiU8 ucPad)
{
    return IPT_M_p_stPadSlot(ucPad)->xTrueAnalogForce;
}

/* 0x140c00 */
void IPT_fn_vSetTrueAnalogForceForPadNumber(ubiU8 ucPad, MTH_tdxReal xForce)
{
    IPT_M_p_stPadSlot(ucPad)->xTrueAnalogForce = xForce;
}

/* 0x140c60 */
MTH_tdxReal IPT_fn_xGetAnalogForceForPadNumber(ubiU8 ucPad)
{
    return IPT_M_p_stPadSlot(ucPad)->xAnalogForce;
}

/* 0x140cc0 */
void IPT_fn_vSetAnalogForceForPadNumber(ubiU8 ucPad, MTH_tdxReal xForce)
{
    IPT_M_p_stPadSlot(ucPad)->xAnalogForce = xForce;
}

/* 0x140d20 */
ubiS16 IPT_fn_wGetVAxisForPadNumber(ubiU8 ucPad)
{
    return IPT_M_p_stPadSlot(ucPad)->swVAxis;
}

/* 0x140d70 */
void IPT_fn_vSetVAxisForPadNumber(ubiU8 ucPad, ubiS16 swAxis)
{
    IPT_M_p_stPadSlot(ucPad)->swVAxis = swAxis;
}

/* 0x140dc0 : malgré son préfixe « v », renvoie l'axe horizontal
 * EN: despite its "v" prefix, returns the horizontal axis */
ubiS16 IPT_fn_vGetHAxisForPadNumber(ubiU8 ucPad)
{
    return IPT_M_p_stPadSlot(ucPad)->swHAxis;
}

/* 0x140e10 */
void IPT_fn_vSetHAxisForPadNumber(ubiU8 ucPad, ubiS16 swAxis)
{
    IPT_M_p_stPadSlot(ucPad)->swHAxis = swAxis;
}

/* 0x140e60 */
void IPT_fn_vGetGlobalVectorForPadNumber(ubiU8 ucPad, MTH3D_tdstVector *p_stVector)
{
    IPT_tdstDeviceSlot *p_stSlot = IPT_M_p_stPadSlot(ucPad);

    p_stVector->xX = p_stSlot->stGlobalVector.xX;
    p_stVector->xY = p_stSlot->stGlobalVector.xY;
    p_stVector->xZ = p_stSlot->stGlobalVector.xZ;
}

/* 0x140ee0 */
void IPT_fn_vSetGlobalVectorForPadNumber(ubiU8 ucPad, MTH3D_tdstVector *p_stVector)
{
    IPT_tdstDeviceSlot *p_stSlot = IPT_M_p_stPadSlot(ucPad);

    p_stSlot->stGlobalVector.xX = p_stVector->xX;
    p_stSlot->stGlobalVector.xY = p_stVector->xY;
    p_stSlot->stGlobalVector.xZ = p_stVector->xZ;
}

/* 0x140f60 : toutes les valeurs de sortie de la manette | EN: all the output values of the gamepad */
void IPT_fn_vSetAllOutputValueForPadNumber(ubiU8 ucPad, MTH3D_tdstVector *p_stVector, ubiS16 swHAxis, ubiS16 swVAxis,
                                           MTH_tdxReal xAnalogForce, MTH_tdxReal xTrueAnalogForce,
                                           MTH_tdxReal xRotationAngle, ubiS32 lSector)
{
    IPT_tdstDeviceSlot *p_stSlot = IPT_M_p_stPadSlot(ucPad);

    p_stSlot->stGlobalVector.xX = p_stVector->xX;
    p_stSlot->stGlobalVector.xY = p_stVector->xY;
    p_stSlot->stGlobalVector.xZ = p_stVector->xZ;
    p_stSlot->swHAxis = swHAxis;
    p_stSlot->swVAxis = swVAxis;
    p_stSlot->xAnalogForce = xAnalogForce;
    p_stSlot->xTrueAnalogForce = xTrueAnalogForce;
    p_stSlot->xRotationAngle = xRotationAngle;
    p_stSlot->lSector = lSector;
}

/* 0x141000 */
void IPT_fn_vSetCenterForPadNumber(ubiU8 ucPad, ubiS8 scX, ubiS8 scY)
{
    IPT_tdstDeviceSlot *p_stSlot = IPT_M_p_stPadSlot(ucPad);

    p_stSlot->scCenterX = scX;
    p_stSlot->scCenterY = scY;
}

/* 0x141060 */
void IPT_fn_vSetMinMaxAxeYForPadNumber(ubiU8 ucPad, ubiS8 scMin, ubiS8 scMax)
{
    IPT_tdstDeviceSlot *p_stSlot = IPT_M_p_stPadSlot(ucPad);

    p_stSlot->scMinAxeY = scMin;
    p_stSlot->scMaxAxeY = scMax;
}

/* 0x1410c0 */
void IPT_fn_vSetMinMaxAxeXForPadNumber(ubiU8 ucPad, ubiS8 scMin, ubiS8 scMax)
{
    IPT_tdstDeviceSlot *p_stSlot = IPT_M_p_stPadSlot(ucPad);

    p_stSlot->scMinAxeX = scMin;
    p_stSlot->scMaxAxeX = scMax;
}

/* 0x141120 */
void IPT_fn_vGetCenterForPadNumber(ubiU8 ucPad, ubiS8 *p_scX, ubiS8 *p_scY)
{
    IPT_tdstDeviceSlot *p_stSlot = IPT_M_p_stPadSlot(ucPad);

    *p_scX = p_stSlot->scCenterX;
    *p_scY = p_stSlot->scCenterY;
}

/* 0x141180 */
void IPT_fn_vGetMinMaxAxeYForPadNumber(ubiU8 ucPad, ubiS8 *p_scMin, ubiS8 *p_scMax)
{
    IPT_tdstDeviceSlot *p_stSlot = IPT_M_p_stPadSlot(ucPad);

    *p_scMin = p_stSlot->scMinAxeY;
    *p_scMax = p_stSlot->scMaxAxeY;
}

/* 0x1411f0 */
void IPT_fn_vGetMinMaxAxeXForPadNumber(ubiU8 ucPad, ubiS8 *p_scMin, ubiS8 *p_scMax)
{
    IPT_tdstDeviceSlot *p_stSlot = IPT_M_p_stPadSlot(ucPad);

    *p_scMin = p_stSlot->scMinAxeX;
    *p_scMax = p_stSlot->scMaxAxeX;
}

/* 0x141260 */
ubiU8 IPT_fn_bGetKeyboardCancelInertiaForPadNumber(ubiU8 ucPad)
{
    return IPT_M_p_stPadSlot(ucPad)->bKeyboardCancelInertia;
}

/* 0x1412c0 */
void IPT_fn_vGetKeyboardAxesForPadNumber(ubiU8 ucPad, IPT_tdstEntryElement **p_hUp, IPT_tdstEntryElement **p_hDown,
                                         IPT_tdstEntryElement **p_hLeft, IPT_tdstEntryElement **p_hRight,
                                         IPT_tdstEntryElement **p_hSpeed)
{
    IPT_tdstDeviceSlot *p_stSlot = IPT_M_p_stPadSlot(ucPad);

    *p_hLeft = p_stSlot->hKeyLeft;
    *p_hRight = p_stSlot->hKeyRight;
    *p_hUp = p_stSlot->hKeyUp;
    *p_hDown = p_stSlot->hKeyDown;
    *p_hSpeed = p_stSlot->hKeySpeed;
}

/* 0x1413c0 */
void IPT_fn_vGetJoystickAxesForPadNumber(ubiU8 ucPad, IPT_tdstEntryElement **p_hAxeX, IPT_tdstEntryElement **p_hAxeY)
{
    IPT_tdstDeviceSlot *p_stSlot = IPT_M_p_stPadSlot(ucPad);

    *p_hAxeX = p_stSlot->hJoyAxeX;
    *p_hAxeY = p_stSlot->hJoyAxeY;
}

/* 0x141460 */
void IPT_fn_vSetKeyboardCancelInertiaForPadNumber(ubiU8 ucPad, ubiU8 bCancel)
{
    IPT_M_p_stPadSlot(ucPad)->bKeyboardCancelInertia = bCancel;
}

/* 0x1414c0 */
void IPT_fn_vSetKeyboardAxesForPadNumber(ubiU8 ucPad, IPT_tdstEntryElement *hUp, IPT_tdstEntryElement *hDown,
                                         IPT_tdstEntryElement *hLeft, IPT_tdstEntryElement *hRight,
                                         IPT_tdstEntryElement *hSpeed)
{
    IPT_tdstDeviceSlot *p_stSlot = IPT_M_p_stPadSlot(ucPad);

    p_stSlot->hKeyLeft = hLeft;
    p_stSlot->hKeyRight = hRight;
    p_stSlot->hKeyUp = hUp;
    p_stSlot->hKeyDown = hDown;
    p_stSlot->hKeySpeed = hSpeed;
}

/* 0x1415a0 */
void IPT_fn_vSetJoystickAxesForPadNumber(ubiU8 ucPad, IPT_tdstEntryElement *hAxeX, IPT_tdstEntryElement *hAxeY)
{
    IPT_tdstDeviceSlot *p_stSlot = IPT_M_p_stPadSlot(ucPad);

    p_stSlot->hJoyAxeX = hAxeX;
    p_stSlot->hJoyAxeY = hAxeY;
}

/* 0x141630 */
ubiU8 IPT_fn_bIsValidJoystick(ubiU8 ucPad)
{
    return IPT_M_p_stPadSlot(ucPad)->ucState == IPT_C_ucSlotActive;
}

/* 0x141690 : première manette active (255 s'il n'y en a pas) | EN: first active gamepad (255 if there is none) */
ubiU8 IPT_fn_ucGetFirstValidJoystick(void)
{
    ubiU8 ucPad = 255;
    ubiU32 lSlot;

    for (lSlot = IPT_C_lFirstPadSlot; lSlot < IPT_C_lFirstPadSlot + IPT_C_lNbPads && ucPad == 255; lSlot++) {
        if (IPT_g_stInput.a_stSlot[lSlot].ucState == IPT_C_ucSlotActive)
            ucPad = (ubiU8)(lSlot - IPT_C_lFirstPadSlot);
    }
    return ucPad;
}

/* ---- Boutons « touche ou bouton de manette » : les deux actions associées à un bouton
 * EN: ---- "Key or gamepad button" buttons: the two actions associated with a button */

/* 0x140660 : les deux actions existent et sont invalidées | EN: both actions exist and are invalidated */
ubiU8 IPT_fn_bIsInvalidatedPadButton(ubiU8 ucPad, ubiU8 ucButton)
{
    IPT_tdstDeviceSlot *p_stSlot = IPT_M_p_stPadSlot(ucPad);
    IPT_tdstEntryElement *hKey = p_stSlot->a_hKeyButton[ucButton];
    IPT_tdstEntryElement *hPadButton = p_stSlot->a_hPadButton[ucButton];

    return hKey != NULL && hKey->lState < 0 && hPadButton != NULL && hPadButton->lState < 0;
}

/* 0x1406f0 : les deux invalidées, l'une à l'instant (une seule action : celle-ci invalidée à l'instant)
 * EN: both invalidated, one just now (a single action: this one invalidated just now) */
ubiU8 IPT_fn_bIsJustInvalidatedPadButton(ubiU8 ucPad, ubiU8 ucButton)
{
    IPT_tdstDeviceSlot *p_stSlot = IPT_M_p_stPadSlot(ucPad);
    IPT_tdstEntryElement *hKey = p_stSlot->a_hKeyButton[ucButton];
    IPT_tdstEntryElement *hPadButton = p_stSlot->a_hPadButton[ucButton];
    ubiS32 lKeyState;

    if (hKey != NULL && hPadButton != NULL) {
        lKeyState = hKey->lState;
        if (lKeyState == IPT_C_lStateJustInvalidated && hPadButton->lState < 0)
            return 1;
        return lKeyState < 0 && hPadButton->lState == IPT_C_lStateJustInvalidated;
    }
    if (hKey != NULL)
        return hKey->lState == IPT_C_lStateJustInvalidated;
    if (hPadButton != NULL)
        return hPadButton->lState == IPT_C_lStateJustInvalidated;
    return 0;
}

/* 0x140800 : l'une des deux actions est validée | EN: one of the two actions is validated */
ubiU8 IPT_fn_bIsValidatedPadButton(ubiU8 ucPad, ubiU8 ucButton)
{
    IPT_tdstDeviceSlot *p_stSlot = IPT_M_p_stPadSlot(ucPad);
    IPT_tdstEntryElement *hKey = p_stSlot->a_hKeyButton[ucButton];
    IPT_tdstEntryElement *hPadButton = p_stSlot->a_hPadButton[ucButton];

    return (hKey != NULL && hKey->lState > 0) || (hPadButton != NULL && hPadButton->lState > 0);
}

/* 0x140890 : l'une validée à l'instant, l'autre pas validée (une seule action : celle-ci validée à l'instant)
 * EN: one validated just now, the other not validated (a single action: this one validated just now) */
ubiU8 IPT_fn_bIsJustValidatedPadButton(ubiU8 ucPad, ubiU8 ucButton)
{
    IPT_tdstDeviceSlot *p_stSlot = IPT_M_p_stPadSlot(ucPad);
    IPT_tdstEntryElement *hKey = p_stSlot->a_hKeyButton[ucButton];
    IPT_tdstEntryElement *hPadButton = p_stSlot->a_hPadButton[ucButton];
    ubiS32 lKeyState;

    if (hKey != NULL && hPadButton != NULL) {
        lKeyState = hKey->lState;
        if (lKeyState == IPT_C_lStateJustValidated && hPadButton->lState < 1)
            return 1;
        return lKeyState < 1 && hPadButton->lState == IPT_C_lStateJustValidated;
    }
    if (hKey != NULL)
        return hKey->lState == IPT_C_lStateJustValidated;
    if (hPadButton != NULL)
        return hPadButton->lState == IPT_C_lStateJustValidated;
    return 0;
}

/* ---- Activation des manettes | EN: ---- Gamepad activation */

/* 0x13f890 : active les manettes présentes mais désactivées | EN: activates the gamepads present but deactivated */
void IPT_fn_vActiveJoystickControl(void)
{
    ubiU32 lSlot;

    for (lSlot = IPT_C_lFirstPadSlot; lSlot < IPT_C_lFirstPadSlot + IPT_C_lNbPads; lSlot++) {
        IPT_tdstDeviceSlot *p_stSlot = &IPT_g_stInput.a_stSlot[lSlot];
        if (p_stSlot->ucState == IPT_C_ucSlotDesactivated) {
            p_stSlot->ucState = IPT_C_ucSlotActive;
            INO_fn_wActivateDevice(p_stSlot->hDevice);
        }
    }
}

/* 0x13f930 : désactive les manettes actives | EN: deactivates the active gamepads */
void IPT_fn_vDesactiveJoystickAndPadControl(void)
{
    ubiU32 lSlot;

    for (lSlot = IPT_C_lFirstPadSlot; lSlot < IPT_C_lFirstPadSlot + IPT_C_lNbPads; lSlot++) {
        IPT_tdstDeviceSlot *p_stSlot = &IPT_g_stInput.a_stSlot[lSlot];
        if (p_stSlot->ucState == IPT_C_ucSlotActive) {
            p_stSlot->ucState = IPT_C_ucSlotDesactivated;
            INO_fn_wDeactivateDevice(p_stSlot->hDevice);
        }
    }
}

/* 0x13f9e0 : une manette au moins est présente (active ou non) | EN: at least one gamepad is present (active or not) */
ubiU8 IPT_fn_bIsJoystickControlAvailable(void)
{
    ubiU8 bAvailable = 0;
    ubiU32 lSlot;

    for (lSlot = IPT_C_lFirstPadSlot; lSlot < IPT_C_lFirstPadSlot + IPT_C_lNbPads; lSlot++) {
        ubiU8 ucState = IPT_g_stInput.a_stSlot[lSlot].ucState;
        if (ucState == IPT_C_ucSlotDesactivated || ucState == IPT_C_ucSlotActive)
            bAvailable = 1;
    }
    return bAvailable;
}

/* ---- Initialisation | EN: ---- Initialization */

/* 0x140010 : libère les effets de retour de force et les périphériques
 * EN: frees the force feedback effects and the devices */
void IPT_fn_vDesinitInput(void)
{
    ubiS32 lSlot;

    INO_fn_vDeleteAllPreCreatedConstantFFBEffectForAllDevices();
    for (lSlot = 0; lSlot < IPT_C_lNbDeviceSlots; lSlot++)
        INO_fn_wInvalidateHandle(&IPT_g_stInput.a_stSlot[lSlot].hDevice);
    INO_fn_vRelease();
}

/* 0x140410 : enregistre le module auprès du gestionnaire d'erreurs, une seule fois
 * EN: registers the module with the error handler, only once */
void IPT_fn_vFirstInitInput(void)
{
    if (IPT_g_ucErmModuleId == 255)
        IPT_g_ucErmModuleId = Erm_fn_ucInitErrMsg();
}

/* 0x13e9d0 */
char IPT_fn_cCreateAndLaunchConstantFFBEffect(ubiU32 ulTime, ubiU8 ucPad, MTH_tdxReal x1, MTH_tdxReal x2,
                                              MTH_tdxReal x3, MTH_tdxReal x4, MTH_tdxReal x5, MTH_tdxReal x6)
{
    return INO_fn_cCreateAndLaunchConstantFFBEffect(ulTime, IPT_M_p_stPadSlot(ucPad)->hDevice, x1, x2, x3, x4, x5,
                                                    x6);
}

/* 0x13ecb0 */
char IPT_fn_cPreCreateConstantFFBEffect(ubiU8 ucPad, MTH_tdxReal x1, MTH_tdxReal x2, MTH_tdxReal x3, MTH_tdxReal x4,
                                        MTH_tdxReal x5, MTH_tdxReal x6)
{
    return INO_fn_cPreCreateConstantFFBEffect(IPT_M_p_stPadSlot(ucPad)->hDevice, x1, x2, x3, x4, x5, x6);
}
