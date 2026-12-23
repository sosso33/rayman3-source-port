/*
 * ipt_keywords.c — module IPT (lot systeme) : évaluation des mots-clés élémentaires (touches, séquences, souris,
 * manettes : boutons, directions, axes, norme, angle).
 *
 * Chaque fonction reçoit le mot-clé (code) ; ses paramètres sont les mots-clés suivants. IPT_g_p_stCurrentKeyWord
 * avance sur chaque paramètre lu, puis d'un cran de plus en sortant (mot-clé suivant). Un bouton n'est valide
 * que si son compteur (a_ucCounter, a_ucKeyCounter) est entre les bornes ucMin/ucMaxCounterInput du dernier
 * paramètre. Les fonctions qui calculent une valeur analogique la rangent dans l'action en cours
 * (IPT_g_hCurrentEntry->xAnalogicValue). Globales : src/ipt/globals.tsv.
 *
 * EN: ipt_keywords.c — IPT module (systeme batch): evaluation of elementary keywords (keys, sequences, mouse,
 * gamepads: buttons, directions, axes, norm, angle).
 *
 * Each function receives the keyword (code); its parameters are the following keywords.
 * IPT_g_p_stCurrentKeyWord advances on each parameter read, then by one more step on exit (next keyword). A
 * button is valid only if its counter (a_ucCounter, a_ucKeyCounter) is between the bounds
 * ucMin/ucMaxCounterInput of the last parameter. Functions that compute an analog value store it in the
 * current action (IPT_g_hCurrentEntry->xAnalogicValue). Globals: src/ipt/globals.tsv.
 */
#include "ipt.h"
#include "../ino/ino.h"
#include "../platform/r3_port.h"

#define IPT_M_xAbs(x) __builtin_fabsf(x)

#define IPT_C_xZero 0.0f
#define IPT_C_xMouseRange 1023.0f            /* amplitude d'un déplacement brut de la souris
                                              * EN: amplitude of a raw mouse movement */
#define IPT_C_xPercent 100.0f
#define IPT_C_xTen 10.0f
#define IPT_C_xQuarterPi 0.7853981852531433f
#define IPT_C_xRadToDeg 57.295780181884766f
#define IPT_C_xAngleEpsilon 0.0010000000474974513f
#define IPT_C_xAxeDeadZone 35.0f             /* zone morte des axes (en %) de IPT_fn_bIsKeyWordValid_JoystickAxeValue
                                              * EN: axis dead zone (in %) of IPT_fn_bIsKeyWordValid_JoystickAxeValue */
#define IPT_C_xAxeScale 1.5399999618530273f  /* 100 / (100 - 35) arrondi | EN: 100 / (100 - 35) rounded */

/* Codes de bouton de la souris (paramètre des mots-clés souris)
 * EN: Mouse button codes (parameter of the mouse keywords) */
#define IPT_C_swMouseButton1 3
#define IPT_C_swMouseButton2 4
#define IPT_C_swMouseButton3 6
#define IPT_C_swMouseButton1Or2 7
#define IPT_C_swMouseButton1And2 8

/* Axes des mots-clés de manette : codes 4 à 11 (axe 0 à 7) ; les axes 2 et 5 passent par les réglages
 * EN: Axes of the gamepad keywords: codes 4 to 11 (axis 0 to 7); axes 2 and 5 go through the settings */
#define IPT_C_swFirstAxisCode 4

extern IPT_tdstEntryElement *IPT_g_hCurrentEntry;
extern ubiU32 IPT_g_ulSequenceCounter;
extern MTH_tdxReal IPT_g_a46_xDiagonalCorrection[46];
extern ubiS32 GAM_g_lIniOption10ba4;         /* axe réel de l'axe 2 (-1 : aucun)
                                              * EN: actual axis of axis 2 (-1: none) */
extern ubiS32 GAM_g_lIniOption10ba8;         /* axe réel de l'axe 5 (-1 : aucun)
                                              * EN: actual axis of axis 5 (-1: none) */

#define IPT_C_lMouseSlot IPT_C_lExtraSlot

/* Le compteur est-il entre les bornes du mot-clé ? | EN: Is the counter between the keyword's bounds? */
static ubiU8 IPT_fn_bCounterInRange(ubiU8 ucCounter, IPT_tdstKeyWordElement *p_stKeyWord)
{
    return ucCounter >= p_stKeyWord->ucMinCounterInput && ucCounter <= p_stKeyWord->ucMaxCounterInput;
}

/* ---- Clavier ---- | EN: ---- Keyboard ---- */

/* Touche swKey enfoncée à la lecture courante (bCurrent) ou précédente
 * EN: Key swKey pressed on the current (bCurrent) or previous read */
static ubiU8 IPT_fn_ucKeyState(ubiS16 swKey, ubiU8 bCurrent)
{
    INO_tdstKeyboardState *p_stState =
        INO_M_p_stKeyboardState(IPT_g_stInput.a_stSlot[IPT_C_lKeyboardSlot].hDevice);
    ubiS16 swBuffer = p_stState->swCurrentBuffer;

    if (!bCurrent)
        swBuffer = (ubiS16)(1 - swBuffer);
    return p_stState->a2_256_ucKeys[swBuffer][swKey];
}

/* 0x13de90 — touche enfoncée | EN: key pressed */
ubiU8 IPT_fn_bIsKeyWordValid_KeyPressed(IPT_tdstKeyWordElement *p_stKeyWord)
{
    IPT_tdstKeyWordElement *p_stParam = p_stKeyWord + 1;
    ubiU8 bResult = 0;
    ubiS16 swKey;

    IPT_g_p_stCurrentKeyWord = p_stParam;
    swKey = p_stParam->uParam.swValue;
    if (IPT_fn_ucKeyState(swKey, 1) != 0)
        bResult = IPT_fn_bCounterInRange(IPT_g_stInput.a_ucKeyCounter[swKey], p_stParam);
    IPT_g_p_stCurrentKeyWord++;
    return bResult;
}

/* 0x13ddb0 — touche relâchée | EN: key released */
ubiU8 IPT_fn_bIsKeyWordValid_KeyReleased(IPT_tdstKeyWordElement *p_stKeyWord)
{
    IPT_tdstKeyWordElement *p_stParam = p_stKeyWord + 1;
    ubiU8 bResult = 0;
    ubiS16 swKey;

    IPT_g_p_stCurrentKeyWord = p_stParam;
    swKey = p_stParam->uParam.swValue;
    if (IPT_fn_ucKeyState(swKey, 1) == 0)
        bResult = IPT_fn_bCounterInRange(IPT_g_stInput.a_ucKeyCounter[swKey], p_stParam);
    IPT_g_p_stCurrentKeyWord++;
    return bResult;
}

/* 0x13e040 — touche enfoncée à cette lecture et pas à la précédente
 * EN: key pressed on this read and not on the previous one */
ubiU8 IPT_fn_bIsKeyWordValid_KeyJustPressed(IPT_tdstKeyWordElement *p_stKeyWord)
{
    IPT_tdstKeyWordElement *p_stParam = p_stKeyWord + 1;
    ubiU8 bResult = 0;
    ubiS16 swKey;

    IPT_g_p_stCurrentKeyWord = p_stParam;
    swKey = p_stParam->uParam.swValue;
    if (IPT_fn_ucKeyState(swKey, 1) != 0 && IPT_fn_ucKeyState(swKey, 0) == 0)
        bResult = 1;
    IPT_g_p_stCurrentKeyWord++;
    return bResult;
}

/* 0x13df70 — touche relâchée à cette lecture | EN: key released on this read */
ubiU8 IPT_fn_bIsKeyWordValid_KeyJustReleased(IPT_tdstKeyWordElement *p_stKeyWord)
{
    IPT_tdstKeyWordElement *p_stParam = p_stKeyWord + 1;
    ubiU8 bResult = 0;
    ubiS16 swKey;

    IPT_g_p_stCurrentKeyWord = p_stParam;
    swKey = p_stParam->uParam.swValue;
    if (IPT_fn_ucKeyState(swKey, 1) == 0 && IPT_fn_ucKeyState(swKey, 0) != 0)
        bResult = 1;
    IPT_g_p_stCurrentKeyWord++;
    return bResult;
}

/* ---- Séquences : l'événement courant de la séquence doit venir du bon périphérique, avec la bonne touche ----
 * EN: ---- Sequences: the current event of the sequence must come from the right device, with the right key ---- */

/* Événement courant de la séquence conforme ? (p_stParam : touche et bornes du compteur)
 * EN: Does the current sequence event match? (p_stParam: key and counter bounds) */
static ubiU8 IPT_fn_bSequenceEventValid(IPT_tdstSequenceEvent *p_stEvent, ubiS32 lSlot, ubiU8 ucState)
{
    ubiU8 bResult = 0;

    if (lSlot == p_stEvent->ucSlot && p_stEvent->ucState == ucState
        && IPT_g_p_stCurrentKeyWord->uParam.swValue == p_stEvent->swKey
        && p_stEvent->ucCounter >= IPT_g_p_stCurrentKeyWord->ucMinCounterInput
        && p_stEvent->ucCounter <= IPT_g_p_stCurrentKeyWord->ucMaxCounterInput)
        bResult = 1;
    return bResult;
}

/* Séquence au clavier : paramètre 1 = touche | EN: Keyboard sequence: parameter 1 = key */
static ubiU8 IPT_fn_bSequenceKey(IPT_tdstKeyWordElement *p_stKeyWord, ubiU8 ucState)
{
    IPT_tdstSequenceEvent *p_stEvent;
    ubiU8 bResult;

    p_stEvent = &IPT_g_stInput.d_stSequence[IPT_g_ulSequenceCounter];
    IPT_g_p_stCurrentKeyWord = p_stKeyWord + 1;
    bResult = IPT_fn_bSequenceEventValid(p_stEvent, IPT_C_lKeyboardSlot, ucState);
    IPT_g_p_stCurrentKeyWord++;
    IPT_g_ulSequenceCounter++;
    return bResult;
}

/* Séquence à la manette : paramètre 1 = manette, paramètre 2 = bouton
 * EN: Gamepad sequence: parameter 1 = gamepad, parameter 2 = button */
static ubiU8 IPT_fn_bSequencePad(IPT_tdstKeyWordElement *p_stKeyWord, ubiU8 ucState)
{
    IPT_tdstKeyWordElement *p_stParam = p_stKeyWord + 1;
    IPT_tdstSequenceEvent *p_stEvent;
    ubiS16 swPad;
    ubiU8 bResult;

    IPT_g_p_stCurrentKeyWord = p_stParam;
    p_stEvent = &IPT_g_stInput.d_stSequence[IPT_g_ulSequenceCounter];
    swPad = p_stParam->uParam.swValue;
    IPT_g_p_stCurrentKeyWord = p_stParam + 1;
    bResult = IPT_fn_bSequenceEventValid(p_stEvent, swPad + IPT_C_lFirstPadSlot, ucState);
    IPT_g_p_stCurrentKeyWord++;
    IPT_g_ulSequenceCounter++;
    return bResult;
}

/* 0x13b7a0 */
ubiU8 IPT_fn_bIsKeyWordValid_SequenceKey(IPT_tdstKeyWordElement *p_stKeyWord)
{
    return IPT_fn_bSequenceKey(p_stKeyWord, IPT_C_ucSequenceOld);
}

/* 0x13b660 */
ubiU8 IPT_fn_bIsKeyWordValid_SequenceKeyEnd(IPT_tdstKeyWordElement *p_stKeyWord)
{
    return IPT_fn_bSequenceKey(p_stKeyWord, IPT_C_ucSequenceJustReleased);
}

/* 0x13b520 */
ubiU8 IPT_fn_bIsKeyWordValid_SequencePad(IPT_tdstKeyWordElement *p_stKeyWord)
{
    return IPT_fn_bSequencePad(p_stKeyWord, IPT_C_ucSequenceOld);
}

/* 0x13b3d0 */
ubiU8 IPT_fn_bIsKeyWordValid_SequencePadEnd(IPT_tdstKeyWordElement *p_stKeyWord)
{
    return IPT_fn_bSequencePad(p_stKeyWord, IPT_C_ucSequenceJustReleased);
}

/* ---- Souris (emplacement IPT_C_lMouseSlot ; faux si INO_g_lMouseAvailable est nul) ----
 * EN: ---- Mouse (slot IPT_C_lMouseSlot; false if INO_g_lMouseAvailable is zero) ---- */

/* Boutons de la souris à la lecture précédente (historique circulaire)
 * EN: Mouse buttons on the previous read (circular history) */
static ubiU32 IPT_fn_ulMousePreviousButtons(stDevice *p_stDevice)
{
    ubiS32 lIndex = p_stDevice->swHistoricIndex + p_stDevice->swHistoricSize - 1;
    INO_tdstMouseHistoric *d_stHistoric = (INO_tdstMouseHistoric *)(void *)p_stDevice->d_stHistoric;

    return d_stHistoric[lIndex % p_stDevice->swHistoricSize].ulButtons;
}

/* Bouton de masque ulMask relâché à cette lecture | EN: Button of mask ulMask released on this read */
static ubiU8 IPT_fn_bMouseJustReleased(stDevice *p_stDevice, ubiU32 ulButtons, ubiU32 ulMask)
{
    ubiU8 bResult = 0;

    if ((ulButtons & ulMask) == 0 && (IPT_fn_ulMousePreviousButtons(p_stDevice) & ulMask) != 0)
        bResult = 1;
    return bResult;
}

/* 0x13ab10 — bouton de la souris enfoncé | EN: mouse button pressed */
ubiU8 IPT_fn_bIsKeyWordValid_MousePressed(IPT_tdstKeyWordElement *p_stKeyWord)
{
    IPT_tdstKeyWordElement *p_stParam;
    ubiU8 ucState;
    stDevice *p_stDevice;
    ubiU32 ulButtons;
    ubiU32 ulPressed = 0;
    ubiU8 bResult = 0;
    ubiU16 uwButton;

    if (INO_g_lMouseAvailable == 0) {
        IPT_g_p_stCurrentKeyWord = p_stKeyWord + 2;
        return 0;
    }
    ucState = IPT_g_stInput.a_stSlot[IPT_C_lMouseSlot].ucState;
    p_stParam = p_stKeyWord + 1;
    IPT_g_p_stCurrentKeyWord = p_stParam;
    p_stDevice = IPT_g_stInput.a_stSlot[IPT_C_lMouseSlot].hDevice;
    if (ucState == IPT_C_ucSlotActive) {
        uwButton = (ubiU16)p_stParam->uParam.swValue;
        switch (uwButton) {
        case IPT_C_swMouseButton1:
            ulPressed = INO_M_p_stMouseState(p_stDevice)->ulButtons & 1;
            break;
        case IPT_C_swMouseButton2:
            ulPressed = INO_M_p_stMouseState(p_stDevice)->ulButtons & 2;
            break;
        case 5:
            ulPressed = 0;
            break;
        case IPT_C_swMouseButton3:
            ulPressed = INO_M_p_stMouseState(p_stDevice)->ulButtons & 4;
            break;
        case IPT_C_swMouseButton1Or2:
            ulButtons = INO_M_p_stMouseState(p_stDevice)->ulButtons;
            ulPressed = (ulButtons & 1) || (ulButtons & 2);
            break;
        case IPT_C_swMouseButton1And2:
            ulButtons = INO_M_p_stMouseState(p_stDevice)->ulButtons;
            ulPressed = (ulButtons & 1) && (ulButtons & 2);
            break;
        }
        if (ulPressed != 0)
            bResult = IPT_fn_bCounterInRange(IPT_g_stInput.a_stSlot[IPT_C_lMouseSlot].a_ucCounter[uwButton],
                                             p_stParam);
    }
    IPT_g_p_stCurrentKeyWord++;
    return bResult == 1;
}

/* 0x13acc0 — bouton de la souris relâché à cette lecture | EN: mouse button released on this read */
ubiU8 IPT_fn_bIsKeyWordValid_MouseJustReleased(IPT_tdstKeyWordElement *p_stKeyWord)
{
    IPT_tdstKeyWordElement *p_stParam;
    ubiU8 ucState;
    stDevice *p_stDevice;
    ubiU32 ulButtons;
    ubiU8 bReleased = 0;
    ubiU8 bResult = 0;
    ubiU16 uwButton;

    if (INO_g_lMouseAvailable == 0) {
        IPT_g_p_stCurrentKeyWord = p_stKeyWord + 2;
        return 0;
    }
    ucState = IPT_g_stInput.a_stSlot[IPT_C_lMouseSlot].ucState;
    p_stParam = p_stKeyWord + 1;
    IPT_g_p_stCurrentKeyWord = p_stParam;
    p_stDevice = IPT_g_stInput.a_stSlot[IPT_C_lMouseSlot].hDevice;
    if (ucState == IPT_C_ucSlotActive) {
        uwButton = (ubiU16)p_stParam->uParam.swValue;
        switch (uwButton) {
        case IPT_C_swMouseButton1:
            bReleased = IPT_fn_bMouseJustReleased(p_stDevice, INO_M_p_stMouseState(p_stDevice)->ulButtons, 1);
            break;
        case IPT_C_swMouseButton2:
            bReleased = IPT_fn_bMouseJustReleased(p_stDevice, INO_M_p_stMouseState(p_stDevice)->ulButtons, 2);
            break;
        case 5:
        case IPT_C_swMouseButton3:
            bReleased = 0;
            break;
        case IPT_C_swMouseButton1Or2:
            ulButtons = INO_M_p_stMouseState(p_stDevice)->ulButtons;
            bReleased = IPT_fn_bMouseJustReleased(p_stDevice, ulButtons, 1)
                        || IPT_fn_bMouseJustReleased(p_stDevice, ulButtons, 2);
            break;
        case IPT_C_swMouseButton1And2:
            ulButtons = INO_M_p_stMouseState(p_stDevice)->ulButtons;
            bReleased = IPT_fn_bMouseJustReleased(p_stDevice, ulButtons, 1)
                        && IPT_fn_bMouseJustReleased(p_stDevice, ulButtons, 2);
            break;
        }
        if (bReleased != 0)
            bResult = IPT_fn_bCounterInRange(IPT_g_stInput.a_stSlot[IPT_C_lMouseSlot].a_ucCounter[uwButton],
                                             p_stParam);
    }
    IPT_g_p_stCurrentKeyWord++;
    return bResult != 0;
}

/* 0x13aff0 — jamais vrai ; souris indisponible : saute les paramètres (souris disponible :
 * IPT_g_p_stCurrentKeyWord ne bouge pas, comme dans l'original)
 * EN: never true; mouse unavailable: skips the parameters (mouse available:
 * IPT_g_p_stCurrentKeyWord does not move, as in the original) */
ubiU8 IPT_fn_bIsKeyWordValid_MouseJustPressed(IPT_tdstKeyWordElement *p_stKeyWord)
{
    if (INO_g_lMouseAvailable == 0)
        IPT_g_p_stCurrentKeyWord = p_stKeyWord + 2;
    return 0;
}

/* Déplacement brut de la souris sur l'axe lAxis, ramené à [-1, 1]
 * EN: Raw mouse movement on axis lAxis, brought to [-1, 1] */
static MTH_tdxReal IPT_fn_xMouseAxis(stDevice *p_stDevice, ubiS32 lAxis)
{
    return (MTH_tdxReal)INO_M_p_stMouseState(p_stDevice)->a_lAxis[lAxis] / IPT_C_xMouseRange;
}

/* 0x13b080 — la souris a bougé sur l'axe (paramètre 1 : 0 = X, 1 = Y) ; valeur analogique : 100 × la position
 * du pointeur sur cet axe (0 si rien)
 * EN: the mouse moved on the axis (parameter 1: 0 = X, 1 = Y); analog value: 100 × the position
 * of the pointer on this axis (0 if nothing) */
ubiU8 IPT_fn_bIsKeyWordValid_MouseAxePosition(IPT_tdstKeyWordElement *p_stKeyWord)
{
    IPT_tdstKeyWordElement *p_stParam;
    MTH_tdxReal xPosition = IPT_C_xZero;
    ubiU8 bResult = 0;
    ubiU8 ucState;
    stDevice *p_stDevice;
    ubiS16 swAxis;

    if (INO_g_lMouseAvailable == 0) {
        IPT_g_p_stCurrentKeyWord = p_stKeyWord + 4;
        return 0;
    }
    p_stParam = p_stKeyWord + 1;
    ucState = IPT_g_stInput.a_stSlot[IPT_C_lMouseSlot].ucState;
    IPT_g_p_stCurrentKeyWord = p_stParam;
    p_stDevice = IPT_g_stInput.a_stSlot[IPT_C_lMouseSlot].hDevice;
    swAxis = p_stParam->uParam.swValue;
    IPT_g_p_stCurrentKeyWord = p_stParam + 2;
    if (ucState == IPT_C_ucSlotActive) {
        if (swAxis == 1) {
            MTH_tdxReal xMove = IPT_fn_xMouseAxis(p_stDevice, 1);
            xPosition = INO_M_p_stMouseState(p_stDevice)->xY;
            if (IPT_C_xZero != xMove)
                bResult = 1;
        } else if (swAxis == 0) {
            MTH_tdxReal xMove = IPT_fn_xMouseAxis(p_stDevice, 0);
            xPosition = INO_M_p_stMouseState(p_stDevice)->xX;
            if (IPT_C_xZero != xMove)
                bResult = 1;
        }
    }
    IPT_g_hCurrentEntry->xAnalogicValue = IPT_C_xPercent * xPosition;
    IPT_g_p_stCurrentKeyWord++;
    return bResult;
}

/* 0x13b200 — déplacement de la souris sur l'axe (paramètre 1 : 0 à 2), en %, entre les paramètres 2 et 3 ;
 * valeur analogique : 10 × ce pourcentage
 * EN: mouse movement on the axis (parameter 1: 0 to 2), in %, between parameters 2 and 3;
 * analog value: 10 × this percentage */
ubiU8 IPT_fn_bIsKeyWordValid_MouseAxeValue(IPT_tdstKeyWordElement *p_stKeyWord)
{
    IPT_tdstKeyWordElement *p_stParam;
    MTH_tdxReal xValue = IPT_C_xZero;
    ubiU8 bResult = 0;
    ubiU8 ucState;
    stDevice *p_stDevice;
    ubiS16 swAxis, swMin, swMax;
    ubiS32 lValue;

    if (INO_g_lMouseAvailable == 0) {
        IPT_g_p_stCurrentKeyWord = p_stKeyWord + 4;
        return 0;
    }
    p_stParam = p_stKeyWord + 1;
    ucState = IPT_g_stInput.a_stSlot[IPT_C_lMouseSlot].ucState;
    IPT_g_p_stCurrentKeyWord = p_stParam;
    p_stDevice = IPT_g_stInput.a_stSlot[IPT_C_lMouseSlot].hDevice;
    swAxis = p_stParam[0].uParam.swValue;
    IPT_g_p_stCurrentKeyWord = p_stParam + 1;
    swMin = p_stParam[1].uParam.swValue;
    IPT_g_p_stCurrentKeyWord = p_stParam + 2;
    swMax = p_stParam[2].uParam.swValue;
    if (ucState == IPT_C_ucSlotActive && swAxis >= 0 && swAxis <= 2)
        xValue = IPT_fn_xMouseAxis(p_stDevice, swAxis);
    xValue = IPT_C_xPercent * xValue;
    lValue = R3_FloatToS32(xValue);
    if (lValue >= swMin && lValue <= swMax)
        bResult = 1;
    if (bResult == 1)
        IPT_g_hCurrentEntry->xAnalogicValue = IPT_C_xTen * xValue;
    IPT_g_p_stCurrentKeyWord++;
    return bResult;
}

/* ---- Manettes (paramètre 1 : manette n, emplacement n + 2) ----
 * EN: ---- Gamepads (parameter 1: gamepad n, slot n + 2) ---- */

/* Direction (codes 0 à 3) ou boutons (codes 12 à 43) enfoncés (bPressed) ou relâchés ? Le compteur est celui de
 * l'emplacement swPad. bReadStateFirst : l'état de la manette est lu avant le choix du code (mots-clés « Pad »)
 * EN: Direction (codes 0 to 3) or buttons (codes 12 to 43) pressed (bPressed) or released? The counter is that
 * of
 * slot swPad. bReadStateFirst: the gamepad state is read before the code is chosen ("Pad" keywords) */
static ubiU8 IPT_fn_bPadButton(ubiS16 swPad, stDevice *p_stDevice, IPT_tdstKeyWordElement *p_stParam,
                               ubiU8 bPressed, ubiU8 bReadStateFirst)
{
    INO_tdstJoyState *p_stState = NULL;
    ubiU16 uwDirections = 0;
    ubiS16 swButton = p_stParam->uParam.swValue;
    ubiU32 ulMask;
    ubiU8 bDown;

    if (bReadStateFirst) {
        p_stState = p_stDevice->p_stState;
        uwDirections = p_stState->uwDirections;
    }
    switch (swButton) {
    case IPT_C_swJoyDirUp:
        ulMask = INO_C_uwDirUp;
        break;
    case IPT_C_swJoyDirDown:
        ulMask = INO_C_uwDirDown;
        break;
    case IPT_C_swJoyDirLeft:
        ulMask = INO_C_uwDirLeft;
        break;
    case IPT_C_swJoyDirRight:
        ulMask = INO_C_uwDirRight;
        break;
    default:
        if (swButton < IPT_C_swFirstPadButton || swButton > IPT_C_swLastPadButton)
            return 0;
        if (!bReadStateFirst)
            p_stState = p_stDevice->p_stState;
        ulMask = IPT_g_a_ulJoyButtonMask[swButton - IPT_C_swFirstPadButton];
        bDown = ulMask == (ulMask & p_stState->ulButtons);
        if (bDown != bPressed)
            return 0;
        return IPT_fn_bCounterInRange(IPT_g_stInput.a_stSlot[swPad].a_ucCounter[swButton], p_stParam);
    }
    if (!bReadStateFirst)
        uwDirections = p_stDevice->p_stState->uwDirections;
    bDown = (uwDirections & ulMask) != 0;
    if (bDown != bPressed)
        return 0;
    return IPT_fn_bCounterInRange(IPT_g_stInput.a_stSlot[swPad].a_ucCounter[swButton], p_stParam);
}

/* Mots-clés « bouton de manette » : paramètre 2 = direction ou bouton
 * EN: "Gamepad button" keywords: parameter 2 = direction or button */
static ubiU8 IPT_fn_bJoyButtonKeyWord(IPT_tdstKeyWordElement *p_stKeyWord, ubiU8 bPressed, ubiU8 bReadStateFirst)
{
    IPT_tdstKeyWordElement *p_stParam = p_stKeyWord + 1;
    IPT_tdstDeviceSlot *p_stSlot;
    ubiU8 bResult = 0;
    ubiS16 swPad;

    IPT_g_p_stCurrentKeyWord = p_stParam;
    swPad = p_stParam->uParam.swValue;
    IPT_g_p_stCurrentKeyWord = p_stParam + 1;
    p_stSlot = &IPT_g_stInput.a_stSlot[swPad + IPT_C_lFirstPadSlot];
    if (p_stSlot->ucState == IPT_C_ucSlotActive)
        bResult = IPT_fn_bPadButton(swPad, p_stSlot->hDevice, p_stParam + 1, bPressed, bReadStateFirst);
    IPT_g_p_stCurrentKeyWord++;
    return bResult;
}

/* 0x13bf10 */
ubiU8 IPT_fn_bIsKeyWordValid_JoystickOrPadPressed(IPT_tdstKeyWordElement *p_stKeyWord)
{
    return IPT_fn_bJoyButtonKeyWord(p_stKeyWord, 1, 0);
}

/* 0x13bcc0 */
ubiU8 IPT_fn_bIsKeyWordValid_JoystickOrPadReleased(IPT_tdstKeyWordElement *p_stKeyWord)
{
    return IPT_fn_bJoyButtonKeyWord(p_stKeyWord, 0, 0);
}

/* 0x13d820 */
ubiU8 IPT_fn_bIsKeyWordValid_PadPressed(IPT_tdstKeyWordElement *p_stKeyWord)
{
    return IPT_fn_bJoyButtonKeyWord(p_stKeyWord, 1, 1);
}

/* 0x13d5e0 */
ubiU8 IPT_fn_bIsKeyWordValid_PadReleased(IPT_tdstKeyWordElement *p_stKeyWord)
{
    return IPT_fn_bJoyButtonKeyWord(p_stKeyWord, 0, 1);
}

/* Mots-clés « bouton de manette » seuls : boutons 44 à 75 | EN: "Gamepad button" only keywords: buttons 44 to 75 */
static ubiU8 IPT_fn_bJoyOnlyButtonKeyWord(IPT_tdstKeyWordElement *p_stKeyWord, ubiU8 bPressed)
{
    IPT_tdstKeyWordElement *p_stParam = p_stKeyWord + 1;
    IPT_tdstDeviceSlot *p_stSlot;
    ubiU8 bResult = 0;
    ubiS16 swPad, swButton;
    ubiU32 ulMask;
    ubiU8 bDown;

    IPT_g_p_stCurrentKeyWord = p_stParam;
    swPad = p_stParam->uParam.swValue;
    IPT_g_p_stCurrentKeyWord = p_stParam + 1;
    p_stSlot = &IPT_g_stInput.a_stSlot[swPad + IPT_C_lFirstPadSlot];
    if (p_stSlot->ucState == IPT_C_ucSlotActive) {
        swButton = p_stParam[1].uParam.swValue;
        if (swButton >= IPT_C_swFirstJoyButton && swButton <= IPT_C_swLastJoyButton) {
            ulMask = IPT_g_a_ulJoyButtonMask[swButton - IPT_C_swFirstJoyButton];
            bDown = ulMask == (ulMask & p_stSlot->hDevice->p_stState->ulButtons);
            if (bDown == bPressed)
                bResult = IPT_fn_bCounterInRange(IPT_g_stInput.a_stSlot[swPad].a_ucCounter[swButton], p_stParam + 1);
        }
    }
    IPT_g_p_stCurrentKeyWord++;
    return bResult;
}

/* 0x13c600 */
ubiU8 IPT_fn_bIsKeyWordValid_JoystickPressed(IPT_tdstKeyWordElement *p_stKeyWord)
{
    return IPT_fn_bJoyOnlyButtonKeyWord(p_stKeyWord, 1);
}

/* 0x13c4e0 */
ubiU8 IPT_fn_bIsKeyWordValid_JoystickReleased(IPT_tdstKeyWordElement *p_stKeyWord)
{
    return IPT_fn_bJoyOnlyButtonKeyWord(p_stKeyWord, 0);
}

/* Position de l'axe de code swCode (4 à 11 : axe 0 à 7, les axes 2 et 5 d'après les réglages) ; 0 sinon
 * EN: Position of the axis of code swCode (4 to 11: axis 0 to 7, axes 2 and 5 from the settings); 0 otherwise */
static MTH_tdxReal IPT_fn_xGetJoyAxis(stDevice *p_stDevice, ubiS16 swCode)
{
    ubiS32 lAxis;

    switch (swCode - IPT_C_swFirstAxisCode) {
    case 0:
        return INO_M_fGetJoyPos(p_stDevice, 0);
    case 1:
        return INO_M_fGetJoyPos(p_stDevice, 1);
    case 2:
        lAxis = GAM_g_lIniOption10ba4;
        if (lAxis == -1)
            return IPT_C_xZero;
        return INO_M_fGetJoyPos(p_stDevice, lAxis);
    case 3:
        return INO_M_fGetJoyPos(p_stDevice, 3);
    case 4:
        return INO_M_fGetJoyPos(p_stDevice, 4);
    case 5:
        lAxis = GAM_g_lIniOption10ba8;
        if (lAxis == -1)
            return IPT_C_xZero;
        return INO_M_fGetJoyPos(p_stDevice, lAxis);
    case 6:
        return INO_M_fGetJoyPos(p_stDevice, 6);
    case 7:
        return INO_M_fGetJoyPos(p_stDevice, 7);
    }
    return IPT_C_xZero;
}

/* Paramètres d'un mot-clé de valeur à deux axes : manette, axe X, axe Y, bornes min et max
 * EN: Parameters of a two-axis value keyword: gamepad, X axis, Y axis, min and max bounds */
typedef struct IPT_tdstTwoAxesParams {
    stDevice *p_stDevice;
    ubiU8 bActive;
    ubiS16 swAxisX, swAxisY, swMin, swMax;
} IPT_tdstTwoAxesParams;

static void IPT_fn_vReadTwoAxesParams(IPT_tdstKeyWordElement *p_stKeyWord, IPT_tdstTwoAxesParams *p_stParams)
{
    IPT_tdstKeyWordElement *p_stParam = p_stKeyWord + 1;
    IPT_tdstDeviceSlot *p_stSlot;

    IPT_g_p_stCurrentKeyWord = p_stParam;
    p_stSlot = &IPT_g_stInput.a_stSlot[p_stParam[0].uParam.swValue + IPT_C_lFirstPadSlot];
    IPT_g_p_stCurrentKeyWord = p_stParam + 1;
    p_stParams->swAxisX = p_stParam[1].uParam.swValue;
    p_stParams->bActive = p_stSlot->ucState == IPT_C_ucSlotActive;
    p_stParams->p_stDevice = p_stSlot->hDevice;
    IPT_g_p_stCurrentKeyWord = p_stParam + 2;
    p_stParams->swAxisY = p_stParam[2].uParam.swValue;
    IPT_g_p_stCurrentKeyWord = p_stParam + 3;
    p_stParams->swMin = p_stParam[3].uParam.swValue;
    IPT_g_p_stCurrentKeyWord = p_stParam + 4;
    p_stParams->swMax = p_stParam[4].uParam.swValue;
}

/* Valeur dans les bornes : rangée dans l'action en cours | EN: Value within the bounds: stored in the current action */
static ubiU8 IPT_fn_bStoreIfInRange(MTH_tdxReal xValue, ubiS16 swMin, ubiS16 swMax)
{
    ubiS32 lValue = R3_FloatToS32(xValue);
    ubiU8 bResult = 0;

    if (lValue >= swMin && lValue <= swMax)
        bResult = 1;
    if (bResult == 1)
        IPT_g_hCurrentEntry->xAnalogicValue = xValue;
    return bResult;
}

/* 0x13cd40 — norme du vecteur des deux axes, en % | EN: norm of the vector of the two axes, in % */
ubiU8 IPT_fn_bIsKeyWordValid_JoystickTrueNormValue(IPT_tdstKeyWordElement *p_stKeyWord)
{
    IPT_tdstTwoAxesParams stParams;
    MTH_tdxReal xX, xY, xNorm;
    ubiU8 bResult = 0;

    IPT_fn_vReadTwoAxesParams(p_stKeyWord, &stParams);
    if (stParams.bActive) {
        xX = IPT_fn_xGetJoyAxis(stParams.p_stDevice, stParams.swAxisX);
        xY = IPT_fn_xGetJoyAxis(stParams.p_stDevice, stParams.swAxisY);
        xNorm = IPT_C_xPercent * (MTH_tdxReal)sqrt((double)R3_FMA(xX, xX, xY * xY));
        bResult = IPT_fn_bStoreIfInRange(xNorm, stParams.swMin, stParams.swMax);
    }
    IPT_g_p_stCurrentKeyWord++;
    return bResult;
}

/* 0x13c980 — norme corrigée : divisée par 1 / cos de l'écart à la diagonale (le carré des axes des manettes
 * devient un disque), bornée à [0, 100]
 * EN: corrected norm: divided by 1 / cos of the angle to the diagonal (the square of the gamepad axes
 * becomes a disc), clamped to [0, 100] */
ubiU8 IPT_fn_bIsKeyWordValid_JoystickCorrectedNormValue(IPT_tdstKeyWordElement *p_stKeyWord)
{
    IPT_tdstTwoAxesParams stParams;
    MTH_tdxReal xX, xY, xNorm, xAngle, xPositive, xValue;
    ubiU8 bResult = 0;

    IPT_fn_vReadTwoAxesParams(p_stKeyWord, &stParams);
    if (stParams.bActive) {
        xX = IPT_fn_xGetJoyAxis(stParams.p_stDevice, stParams.swAxisX);
        xY = IPT_fn_xGetJoyAxis(stParams.p_stDevice, stParams.swAxisY);
        xNorm = IPT_C_xPercent * (MTH_tdxReal)sqrt((double)R3_FMA(xX, xX, xY * xY));
        xAngle = (MTH_tdxReal)atan2((double)IPT_M_xAbs(xY), (double)IPT_M_xAbs(xX));
        xAngle = IPT_C_xRadToDeg * (IPT_C_xQuarterPi - IPT_M_xAbs(xAngle - IPT_C_xQuarterPi));
        xNorm = xNorm / IPT_g_a46_xDiagonalCorrection[R3_FloatToS32(xAngle)];
        xPositive = (IPT_C_xZero > xNorm) ? IPT_C_xZero : xNorm;
        xValue = (IPT_C_xPercent < xPositive) ? IPT_C_xPercent : ((IPT_C_xZero > xNorm) ? IPT_C_xZero : xNorm);
        bResult = IPT_fn_bStoreIfInRange(xValue, stParams.swMin, stParams.swMax);
    }
    IPT_g_p_stCurrentKeyWord++;
    return bResult;
}

/* 0x13d060 — angle du vecteur des deux axes, en degrés (0 au centre)
 * EN: angle of the vector of the two axes, in degrees (0 at the center) */
ubiU8 IPT_fn_bIsKeyWordValid_JoystickAngularValue(IPT_tdstKeyWordElement *p_stKeyWord)
{
    IPT_tdstTwoAxesParams stParams;
    MTH_tdxReal xX, xY, xAngle;
    ubiU8 bResult = 0;

    IPT_fn_vReadTwoAxesParams(p_stKeyWord, &stParams);
    if (stParams.bActive) {
        xX = IPT_fn_xGetJoyAxis(stParams.p_stDevice, stParams.swAxisX);
        xY = IPT_fn_xGetJoyAxis(stParams.p_stDevice, stParams.swAxisY);
        if (xY > -IPT_C_xAngleEpsilon && xY < IPT_C_xAngleEpsilon && xX > -IPT_C_xAngleEpsilon
            && xX < IPT_C_xAngleEpsilon)
            xAngle = IPT_C_xZero;
        else
            xAngle = IPT_C_xRadToDeg * (MTH_tdxReal)atan2((double)xY, (double)xX);
        bResult = IPT_fn_bStoreIfInRange(xAngle, stParams.swMin, stParams.swMax);
    }
    IPT_g_p_stCurrentKeyWord++;
    return bResult;
}

/* 0x13d3b0 — position d'un axe en %, entre les bornes ; valeur analogique sans la zone morte de 35 %, ramenée à
 * [-100, 100]
 * EN: position of an axis in %, between the bounds; analog value without the 35% dead zone, brought back to
 * [-100, 100] */
ubiU8 IPT_fn_bIsKeyWordValid_JoystickAxeValue(IPT_tdstKeyWordElement *p_stKeyWord)
{
    IPT_tdstKeyWordElement *p_stParam = p_stKeyWord + 1;
    IPT_tdstDeviceSlot *p_stSlot;
    MTH_tdxReal xValue, xAnalog;
    ubiS16 swAxis, swMin, swMax;
    ubiS32 lValue;
    ubiU8 bResult = 0;

    IPT_g_p_stCurrentKeyWord = p_stParam;
    p_stSlot = &IPT_g_stInput.a_stSlot[p_stParam[0].uParam.swValue + IPT_C_lFirstPadSlot];
    IPT_g_p_stCurrentKeyWord = p_stParam + 1;
    swAxis = p_stParam[1].uParam.swValue;
    IPT_g_p_stCurrentKeyWord = p_stParam + 2;
    swMin = p_stParam[2].uParam.swValue;
    IPT_g_p_stCurrentKeyWord = p_stParam + 3;
    swMax = p_stParam[3].uParam.swValue;
    if (p_stSlot->ucState == IPT_C_ucSlotActive) {
        xValue = IPT_C_xPercent * IPT_fn_xGetJoyAxis(p_stSlot->hDevice, swAxis);
        lValue = R3_FloatToS32(xValue);
        if (lValue >= swMin && lValue <= swMax)
            bResult = 1;
        if (bResult == 1) {
            IPT_g_hCurrentEntry->xAnalogicValue = xValue;
            xAnalog = IPT_g_hCurrentEntry->xAnalogicValue;
            if (xAnalog > IPT_C_xZero) {
                if (xAnalog < IPT_C_xAxeDeadZone)
                    IPT_g_hCurrentEntry->xAnalogicValue = IPT_C_xZero;
                else
                    IPT_g_hCurrentEntry->xAnalogicValue = IPT_C_xAxeScale * (xAnalog - IPT_C_xAxeDeadZone);
            } else if (xAnalog > -IPT_C_xAxeDeadZone) {
                IPT_g_hCurrentEntry->xAnalogicValue = IPT_C_xZero;
            } else {
                IPT_g_hCurrentEntry->xAnalogicValue = IPT_C_xAxeScale * (IPT_C_xAxeDeadZone + xAnalog);
            }
        }
    }
    IPT_g_p_stCurrentKeyWord++;
    return bResult;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
MTH_tdxReal IPT_g_a46_xDiagonalCorrection[46] = {0x1.0000000000000p+0f, 0x1.0010300000000p+0f, 0x1.0040b00000000p+0f, 0x1.00917e0000000p+0f, 0x1.0102680000000p+0f, 0x1.01934e0000000p+0f, 0x1.0243fe0000000p+0f, 0x1.0314220000000p+0f, 0x1.04039a0000000p+0f, 0x1.0511e00000000p+0f, 0x1.063eb00000000p+0f, 0x1.0789940000000p+0f, 0x1.08f2280000000p+0f, 0x1.0a77e60000000p+0f, 0x1.0c1a580000000p+0f, 0x1.0dd90a0000000p+0f, 0x1.0fb3420000000p+0f, 0x1.11a89c0000000p+0f, 0x1.13b8700000000p+0f, 0x1.15e2260000000p+0f, 0x1.18253a0000000p+0f, 0x1.1a80f20000000p+0f, 0x1.1cf4b60000000p+0f, 0x1.1f80020000000p+0f, 0x1.22221c0000000p+0f, 0x1.24da800000000p+0f, 0x1.27a8720000000p+0f, 0x1.2a8b6e0000000p+0f, 0x1.2d82dc0000000p+0f, 0x1.308e040000000p+0f, 0x1.33ac720000000p+0f, 0x1.36dd8c0000000p+0f, 0x1.3a20ac0000000p+0f, 0x1.3d755c0000000p+0f, 0x1.40daf40000000p+0f, 0x1.4451120000000p+0f, 0x1.47d70a0000000p+0f, 0x1.4b6c6a0000000p+0f, 0x1.4f10ba0000000p+0f, 0x1.52c3860000000p+0f, 0x1.5684380000000p+0f, 0x1.5a527a0000000p+0f, 0x1.5e2dc60000000p+0f, 0x1.6215ba0000000p+0f, 0x1.6609dc0000000p+0f, 0x1.6a09ee0000000p+0f};   /* données+0x10bb0 */
#endif /* R3_NATIVE */
