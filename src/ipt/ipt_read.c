/*
 * ipt_read.c — module IPT (lot systeme) : lecture des périphériques, compteurs des touches et boutons, séquences,
 * état des actions ; initialisation des périphériques. Globales : src/ipt/globals.tsv.
 * EN: ipt_read.c — IPT module (systeme batch): device reading, key and button counters, sequences,
 * action states; device initialization. Globals: src/ipt/globals.tsv.
 */
#include "ipt.h"
#include "../ino/ino.h"
#include "../platform/r3_port.h"

#define IPT_C_swEndOfKeysToTest (-1)
#define IPT_C_ucCounterMax 255
#define IPT_C_lFirstButtonCode 12            /* boutons des manettes : codes 12 à 74 dans IPT_fn_vActualizeHistoric
                                              * EN: gamepad buttons: codes 12 to 74 in IPT_fn_vActualizeHistoric */
#define IPT_C_lEndButtonCode 75
#define IPT_C_lLastPadSlot 17
#define IPT_C_uwTypeKeyboard 19              /* type INO du clavier | EN: INO type of the keyboard */
#define IPT_C_swHistoricSize 2               /* taille de l'historique des périphériques créés ici
                                              * EN: history size of the devices created here */

extern IPT_tdstEntryElement *IPT_g_hCurrentEntry;

ubiS16 IPT_fn_swConvertAZERTYtoQWERTY(ubiS16 swKey);
ubiU8 IPT_fn_bIsEntryActionValid(IPT_tdstEntryElement *hEntry);
void IPT_fn_vForceFeedBackRunTime(ubiU32 ulTime);
ubiS16 INO_fn_wInit(void *hInstance, void *hWnd);

/* Compteur plus un, plafonné à 255 | EN: Counter plus one, capped at 255 */
static void IPT_fn_vIncrementCounter(ubiU8 *p_ucCounter)
{
    ubiS32 lCounter = *p_ucCounter + 1;

    *p_ucCounter = (ubiU8)(lCounter > IPT_C_ucCounterMax ? IPT_C_ucCounterMax : lCounter);
}

/* Nouvel événement de séquence (enfoncé) | EN: New sequence event (pressed) */
static void IPT_fn_vNewSequenceEvent(IPT_tdstSequenceEvent *p_stEvent, ubiU8 ucSlot, ubiS16 swKey)
{
    p_stEvent->ucState = IPT_C_ucSequenceHeld;
    p_stEvent->ucSlot = ucSlot;
    p_stEvent->swKey = swKey;
    p_stEvent->ucCounter = 0;
}

/* Le bouton ou la direction de code swKey de la manette est-il enfoncé ?
 * EN: Is the button or direction of code swKey of the gamepad pressed? */
static ubiU8 IPT_fn_bPadKeyDown(stDevice *p_stDevice, ubiS16 swKey)
{
    ubiU32 ulMask;

    if (swKey == IPT_C_swJoyDirUp && (p_stDevice->p_stState->uwDirections & INO_C_uwDirUp))
        return 1;
    if (swKey == IPT_C_swJoyDirDown && (p_stDevice->p_stState->uwDirections & INO_C_uwDirDown))
        return 1;
    if (swKey == IPT_C_swJoyDirLeft && (p_stDevice->p_stState->uwDirections & INO_C_uwDirLeft))
        return 1;
    if (swKey == IPT_C_swJoyDirRight && (p_stDevice->p_stState->uwDirections & INO_C_uwDirRight))
        return 1;
    if (swKey < IPT_C_swFirstPadButton || swKey > IPT_C_swLastPadButton)
        return 0;
    ulMask = IPT_g_a_ulJoyButtonMask[swKey - IPT_C_swFirstPadButton];
    return ulMask == (ulMask & p_stDevice->p_stState->ulButtons);
}

/* Événement enfoncé -> relâché -> ancien | EN: Event pressed -> released -> old */
static void IPT_fn_vAgeSequenceEvent(IPT_tdstSequenceEvent *p_stEvent, ubiU8 ucState)
{
    if (ucState == IPT_C_ucSequenceHeld)
        p_stEvent->ucState = IPT_C_ucSequenceJustReleased;
    else if (ucState == IPT_C_ucSequenceJustReleased)
        p_stEvent->ucState = IPT_C_ucSequenceOld;
}

/* 0x13a400 — après une lecture : compteurs des touches (IPT_g_a_stKeysToTest), puis, sans nouvelle touche, des
 * directions et boutons des manettes (remis à 0 à l'appui et au relâchement, plus un à chaque lecture). La
 * première touche ou le premier bouton enfoncé à cette lecture devient le nouvel événement de tête des séquences.
 * Enfin, les événements des séquences encore enfoncés voient leur compteur augmenter, les autres vieillissent
 * EN: after a read: counters of the keys (IPT_g_a_stKeysToTest), then, without a new key, of the gamepad
 * directions and buttons (reset to 0 on press and release, plus one on each read). The
 * first key or button pressed on this read becomes the new head event of the sequences.
 * Finally, the counters of sequence events still pressed increase, the others age */
void IPT_fn_vActualizeHistoric(void)
{
    IPT_tdstSequenceEvent stEvent = { 0 }; /* l'octet de bourrage est recopié tel quel par l'original (non
                                            * initialisé ; nul au banc)
                                            * EN: the padding byte is copied as is by the original (not
                                            * initialized; zero on the test bench) */
    ubiU8 bNewEvent = 0;
    stDevice *p_stKeyboard;
    IPT_tdstKeyToTest *p_stKey;
    ubiS32 lSlot, lIndex;

    stEvent.ucState = IPT_C_ucSequenceHeld;
    p_stKeyboard = IPT_g_stInput.a_stSlot[IPT_C_lKeyboardSlot].hDevice;
    for (p_stKey = IPT_g_a_stKeysToTest; p_stKey->swKey != IPT_C_swEndOfKeysToTest; p_stKey++) {
        INO_tdstKeyboardState *p_stState = INO_M_p_stKeyboardState(p_stKeyboard);
        ubiS16 swKey = p_stKey->swKey;
        ubiS16 swBuffer = p_stState->swCurrentBuffer;
        ubiU8 ucDown = p_stState->a2_256_ucKeys[swBuffer][swKey];

        if (ucDown != 0 && p_stState->a2_256_ucKeys[1 - swBuffer][swKey] == 0) {
            ubiU8 ucKeyNameColumn = IPT_g_stInput.ucKeyNameColumn;

            stEvent.ucState = IPT_C_ucSequenceHeld;
            stEvent.ucSlot = IPT_C_lKeyboardSlot;
            bNewEvent = 1;
            if (ucKeyNameColumn == 1)
                stEvent.swKey = p_stKey->swKey;
            else
                stEvent.swKey = IPT_fn_swConvertAZERTYtoQWERTY(p_stKey->swKey);
            stEvent.ucCounter = 0;
            IPT_g_stInput.a_ucKeyCounter[p_stKey->swKey] = 0;
        } else if (ucDown == 0 && p_stState->a2_256_ucKeys[1 - swBuffer][swKey] != 0) {
            IPT_g_stInput.a_ucKeyCounter[swKey] = 0;
        }
        IPT_fn_vIncrementCounter(&IPT_g_stInput.a_ucKeyCounter[p_stKey->swKey]);
    }

    if (bNewEvent == 0 && IPT_g_stInput.ucJoystickState == 2) {
        for (lSlot = IPT_C_lFirstPadSlot; bNewEvent == 0 && lSlot < IPT_C_lNbDeviceSlots; lSlot++) {
            IPT_tdstDeviceSlot *p_stSlot = &IPT_g_stInput.a_stSlot[lSlot];
            ubiU8 *a_ucCounter = IPT_g_stInput.a_stSlot[lSlot - IPT_C_lFirstPadSlot].a_ucCounter;
            stDevice *p_stDevice;
            ubiU16 uwPrevious, uwReleased, uwPressed;
            ubiU32 *p_ulMask;
            IPT_tdstJoyButtonCode *p_stCode;

            if (p_stSlot->ucState != IPT_C_ucSlotActive)
                continue;
            p_stDevice = p_stSlot->hDevice;
            if (p_stDevice->uwType != INO_C_uwTypeAnyJoystick)
                continue;
            uwPrevious = INO_fn_uwJoyPreviousDirections(p_stDevice, 1);
            uwReleased = uwPrevious & ~p_stDevice->p_stState->uwDirections;
            uwPrevious = INO_fn_uwJoyPreviousDirections(p_stDevice, 1);
            uwPressed = p_stDevice->p_stState->uwDirections & ~uwPrevious;

            if (uwPressed & INO_C_uwDirUp) {
                IPT_fn_vNewSequenceEvent(&stEvent, (ubiU8)lSlot, IPT_C_swJoyDirUp);
                bNewEvent = 1;
                a_ucCounter[IPT_C_swJoyDirUp] = 0;
            } else if (uwReleased & INO_C_uwDirUp) {
                a_ucCounter[IPT_C_swJoyDirUp] = 0;
            }
            IPT_fn_vIncrementCounter(&a_ucCounter[IPT_C_swJoyDirUp]);
            if (uwPressed & INO_C_uwDirDown) {
                IPT_fn_vNewSequenceEvent(&stEvent, (ubiU8)lSlot, IPT_C_swJoyDirDown);
                bNewEvent = 1;
                a_ucCounter[IPT_C_swJoyDirDown] = 0;
            } else if (uwReleased & INO_C_uwDirDown) {
                a_ucCounter[IPT_C_swJoyDirDown] = 0;
            }
            IPT_fn_vIncrementCounter(&a_ucCounter[IPT_C_swJoyDirDown]);
            if (uwPressed & INO_C_uwDirLeft) {
                IPT_fn_vNewSequenceEvent(&stEvent, (ubiU8)lSlot, IPT_C_swJoyDirLeft);
                bNewEvent = 1;
                a_ucCounter[IPT_C_swJoyDirLeft] = 0;
            } else if (uwReleased & INO_C_uwDirLeft) {
                a_ucCounter[IPT_C_swJoyDirLeft] = 0;
            }
            IPT_fn_vIncrementCounter(&a_ucCounter[IPT_C_swJoyDirLeft]);
            if (uwPressed & INO_C_uwDirRight) {
                IPT_fn_vNewSequenceEvent(&stEvent, (ubiU8)lSlot, IPT_C_swJoyDirRight);
                bNewEvent = 1;
                a_ucCounter[IPT_C_swJoyDirRight] = 0;
            } else if (uwReleased & INO_C_uwDirRight) {
                a_ucCounter[IPT_C_swJoyDirRight] = 0;
            }
            IPT_fn_vIncrementCounter(&a_ucCounter[IPT_C_swJoyDirRight]);

            /* sic : boutons 12 à 74, masque d'indice code - 12 : lus au-delà des 32 masques de la table (comme
             * l'original) ; la table des codes a 76 entrées (codes 0 à 75), sa lecture reste dans les bornes
             * EN: sic: buttons 12 to 74, mask at index code - 12: read beyond the 32 masks of the table (like
             * the original); the code table has 76 entries (codes 0 to 75), reading it stays within bounds */
            p_ulMask = IPT_g_a_ulJoyButtonMask;
            p_stCode = &IPT_g_a_stJoyButtonCodes[IPT_C_lFirstButtonCode];
            for (lIndex = IPT_C_lFirstButtonCode; bNewEvent == 0 && lIndex < IPT_C_lEndButtonCode;
                 lIndex++, p_ulMask++, p_stCode++) {
                ubiU32 ulMask = *p_ulMask;

                if (ulMask == (ulMask & p_stDevice->p_stState->ulButtons)
                    && ulMask != (ulMask & INO_fn_ulJoyPreviousButtons(p_stDevice, 1))) {
                    ubiS16 swCode = p_stCode->swCode;

                    IPT_fn_vNewSequenceEvent(&stEvent, (ubiU8)lSlot, swCode);
                    bNewEvent = 1;
                    a_ucCounter[swCode] = 0;
                } else {
                    ulMask = *p_ulMask;
                    if (ulMask != (ulMask & p_stDevice->p_stState->ulButtons)
                        && ulMask == (ulMask & INO_fn_ulJoyPreviousButtons(p_stDevice, 1)))
                        a_ucCounter[p_stCode->swCode] = 0;
                }
                IPT_fn_vIncrementCounter(&a_ucCounter[p_stCode->swCode]);
            }
        }
    }

    if (bNewEvent) {
        for (lIndex = IPT_g_stInput.swNbSequenceEvents - 1; lIndex > 0; lIndex--)
            R3_MemMove(&IPT_g_stInput.d_stSequence[lIndex], &IPT_g_stInput.d_stSequence[lIndex - 1],
                       sizeof(IPT_tdstSequenceEvent));
        R3_MemMove(IPT_g_stInput.d_stSequence, &stEvent, sizeof(IPT_tdstSequenceEvent));
    }

    for (lIndex = 0; lIndex < IPT_g_stInput.swNbSequenceEvents; lIndex++) {
        IPT_tdstSequenceEvent *p_stEvent = &IPT_g_stInput.d_stSequence[lIndex];
        ubiU8 ucSlot = p_stEvent->ucSlot;
        ubiU8 ucState;

        if (ucSlot == IPT_C_lKeyboardSlot && p_stEvent->ucState == IPT_C_ucSequenceHeld) {
            INO_tdstKeyboardState *p_stState = INO_M_p_stKeyboardState(p_stKeyboard);

            if (p_stState->a2_256_ucKeys[p_stState->swCurrentBuffer][p_stEvent->swKey] != 0) {
                IPT_fn_vIncrementCounter(&p_stEvent->ucCounter);
                continue;
            }
        }
        if (ucSlot >= IPT_C_lFirstPadSlot && ucSlot <= IPT_C_lLastPadSlot
            && (ucState = p_stEvent->ucState) == IPT_C_ucSequenceHeld) {
            if (IPT_fn_bPadKeyDown(IPT_g_stInput.a_stSlot[ucSlot].hDevice, p_stEvent->swKey))
                IPT_fn_vIncrementCounter(&p_stEvent->ucCounter);
            else
                IPT_fn_vAgeSequenceEvent(p_stEvent, ucState);
        } else {
            IPT_fn_vAgeSequenceEvent(p_stEvent, p_stEvent->ucState);
        }
    }
}

/* 0x13a140 — lit les manettes, le clavier et la souris actifs ; si une lecture a eu lieu et que les entrées sont
 * autorisées, met à jour l'historique et l'état de chaque action activée (1 : vient d'être validée, plus un tant
 * qu'elle l'est ; -1 : vient d'être invalidée, moins un ensuite). Puis le retour de force
 * EN: reads the active gamepads, keyboard and mouse; if a read took place and inputs are
 * allowed, updates the history and the state of each activated action (1: has just been validated, plus one
 * while it stays so; -1: has just been invalidated, minus one afterward). Then force feedback */
void IPT_fn_vReadInput(ubiU32 ulTime)
{
    ubiU8 bRead = 0;
    stDevice *p_stDevice;
    IPT_tdstEntryElement *hEntry;
    ubiU32 ulIndex;
    ubiU8 bValid;

    if (IPT_g_stInput.ucJoystickState == 2 && INO_fn_wReadAllDevices(INO_C_uwTypeAnyJoystick, 2) != 0)
        bRead = 1;
    if (IPT_g_stInput.a_stSlot[IPT_C_lKeyboardSlot].ucState == IPT_C_ucSlotActive) {
        p_stDevice = IPT_g_stInput.a_stSlot[IPT_C_lKeyboardSlot].hDevice;
        if (p_stDevice->p_fnRead(p_stDevice) != 0)
            bRead = 1;
    }
    if (INO_g_lMouseAvailable != 0 && IPT_g_stInput.a_stSlot[IPT_C_lExtraSlot].ucState == IPT_C_ucSlotActive) {
        p_stDevice = IPT_g_stInput.a_stSlot[IPT_C_lExtraSlot].hDevice;
        if (p_stDevice->p_fnRead(p_stDevice) != 0)
            bRead = 1;
    }
    if (!IPT_fn_bIsEnabled())
        return;
    if (bRead == 1) {
        IPT_fn_vActualizeHistoric();
        IPT_g_stInput.bOneActionValidated = 0;
        for (ulIndex = 0; ulIndex < IPT_g_stInput.ulNumberOfEntryElement; ulIndex++) {
            hEntry = &IPT_g_stInput.d_stEntryElementArray[ulIndex];
            if (hEntry->bIsActivate != 1)
                continue;
            bValid = IPT_fn_bIsEntryActionValid(hEntry);
            IPT_g_stInput.bOneActionValidated |= bValid;
            if (bValid == 1 && IPT_fn_bIsValidated(hEntry))
                hEntry->lState++;
            else if (bValid == 0 && IPT_fn_bIsInvalidated(hEntry))
                hEntry->lState--;
            else if (bValid == 0 && IPT_fn_bIsValidated(hEntry))
                hEntry->lState = IPT_C_lStateJustInvalidated;
            else if (bValid == 1 && IPT_fn_bIsInvalidated(hEntry))
                hEntry->lState = IPT_C_lStateJustValidated;
        }
    }
    IPT_fn_vForceFeedBackRunTime(ulTime);
}

/* 0x1400a0 — initialise INO, crée le clavier (emplacement 1), connecte les manettes, puis la souris
 * (emplacement 18, associée au périphérique d'affichage swGLDDevice)
 * EN: initializes INO, creates the keyboard (slot 1), connects the gamepads, then the mouse
 * (slot 18, associated with display device swGLDDevice) */
void IPT_fn_vInitDevices(void *hInstance, void *hWnd, ubiS16 swGLDDevice)
{
    stDevice *p_stDevice;
    INO_tdstMouseState *p_stMouseState;
    ubiS32 lSlot, lPad;

    if (INO_fn_wInit(hInstance, hWnd) == 0)
        return;
    p_stDevice = INO_fn_hCreateDevice(IPT_C_uwTypeKeyboard, IPT_C_swHistoricSize);
    if (p_stDevice != NULL) {
        IPT_g_stInput.a_stSlot[IPT_C_lKeyboardSlot].hDevice = p_stDevice;
        IPT_g_stInput.a_stSlot[IPT_C_lKeyboardSlot].ucState = IPT_C_ucSlotActive;
        IPT_g_stInput.ucKeyNameColumn =
            ((INO_tdstKeyboardCaps *)(void *)p_stDevice->p_stCaps)->swLayout != 0 ? 1 : 2;
    }
    IPT_g_stInput.ucJoystickState = 1;
    /* l'original vide aussi l'octet d'un 20e emplacement, qui est le premier compteur de touche
     * EN: the original also clears the byte of a 20th slot, which is the first key counter */
    IPT_g_stInput.a_ucKeyCounter[0] = 0;
    for (lSlot = IPT_C_lExtraSlot; lSlot >= IPT_C_lFirstPadSlot; lSlot--)
        IPT_g_stInput.a_stSlot[lSlot].ucState = IPT_C_ucSlotEmpty;
    for (lPad = 0; lPad < INO_fn_wGetNbDevices(INO_C_uwTypeAnyJoystick); lPad++)
        INO_fn_hConnectThisDevice(lPad, 0);
    p_stDevice = IPT_g_stInput.a_stSlot[IPT_C_lExtraSlot].hDevice;
    INO_g_lMouseAvailable = 1;
    if (p_stDevice != NULL)
        return;
    p_stDevice = INO_fn_hCreateMouseDevice(IPT_C_swHistoricSize);
    if (p_stDevice == NULL)
        return;
    p_stMouseState = INO_M_p_stMouseState(p_stDevice);
    if ((p_stMouseState->ucFlags & INO_C_ucStateConnected) == 0)
        return;
    IPT_g_stInput.a_stSlot[IPT_C_lExtraSlot].hDevice = p_stDevice;
    IPT_g_stInput.a_stSlot[IPT_C_lExtraSlot].ucState = IPT_C_ucSlotActive;
    p_stMouseState->p_fnLinkWithGLD = INO_fn_wLinkMouseWithGLD;
    INO_M_p_stMouseState(p_stDevice)->p_fnLinkWithGLD(p_stDevice, swGLDDevice);
}
