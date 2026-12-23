/*
 * ipt.c — module IPT : état des actions, évaluation des mots-clés, noms des touches, redéfinition des touches.
 * Globales : src/ipt/globals.tsv.
 * Commentaire avant chaque fonction : décalages des copies d'origine dans la section de code du fragment Mac.
 *
 * EN: ipt.c — IPT module: action states, keyword evaluation, key names, key redefinition.
 * Globals: src/ipt/globals.tsv.
 * Comment before each function: offsets of the original copies in the code section of the Mac fragment.
 */
#include "ipt.h"
#include "../ino/ino.h"

/* Mots-clés dont la combinaison se résume par une « valeur unique » (code + un ou deux paramètres)
 * EN: Keywords whose combination is summed up by a "unique value" (code + one or two parameters) */
static ACP_tdxBool IPT_fn_bHasUniqueValue(ubiS16 swKeyWord)
{
    switch (swKeyWord) {
    case IPT_M_swKeyWord(3): case IPT_M_swKeyWord(4): case IPT_M_swKeyWord(5): case IPT_M_swKeyWord(6):
    case IPT_M_swKeyWord(11): case IPT_M_swKeyWord(12): case IPT_M_swKeyWord(13): case IPT_M_swKeyWord(14):
    case IPT_M_swKeyWord(19): case IPT_M_swKeyWord(20): case IPT_M_swKeyWord(21): case IPT_M_swKeyWord(22):
    case IPT_M_swKeyWord(23): case IPT_M_swKeyWord(24): case IPT_M_swKeyWord(25): case IPT_M_swKeyWord(26):
    case IPT_M_swKeyWord(29): case IPT_M_swKeyWord(30): case IPT_M_swKeyWord(31):
        return 1;
    default:
        return 0;
    }
}

/* 0x139f80 : action invalidée (une action absente compte comme invalidée)
 * EN: action invalidated (a missing action counts as invalidated) */
ubiU8 IPT_fn_bIsInvalidated(IPT_tdstEntryElement *hEntry)
{
    return hEntry == NULL || hEntry->lState < 0;
}

/* 0x139ff0 */
ubiU8 IPT_fn_bIsJustInvalidated(IPT_tdstEntryElement *hEntry)
{
    return hEntry != NULL && hEntry->lState == IPT_C_lStateJustInvalidated;
}

/* 0x13a0d0 */
ubiU8 IPT_fn_bIsJustValidated(IPT_tdstEntryElement *hEntry)
{
    return hEntry != NULL && hEntry->lState == IPT_C_lStateJustValidated;
}

/* 0x13a060 */
ubiU8 IPT_fn_bIsValidated(IPT_tdstEntryElement *hEntry)
{
    return hEntry != NULL && hEntry->lState > 0;
}

/* 0x13f6e0 : remplace l'action référencée par le premier mot-clé « action validée » de la suite ; 0 s'il n'y en a
 * pas
 * EN: replaces the referenced action with the first "validated action" keyword of the sequence; 0 if there is
 * none */
ubiU8 IPT_fn_bModifyIPTAction(IPT_tdstEntryElement *hEntry, IPT_tdstEntryElement *hNewAction)
{
    ubiS32 lNb = (ubiS32)hEntry->ulNumberOfKeyWordElement;
    ubiS32 i;

    for (i = 0; i < lNb; i++) {
        if (hEntry->d_stKeyWordElementArray[i].uParam.swValue == IPT_C_swKeyWordActionValidated) {
            hEntry->d_stKeyWordElementArray[i + 1].uParam.hEntry = hNewAction;
            return 1;
        }
    }
    return 0;
}

/* 0x13f660 : touche d'une action redéfinissable (0 si la combinaison n'est pas une touche)
 * EN: key of a redefinable action (0 if the combination is not a key) */
ubiS16 IPT_fn_swGetRedefKeyValue(IPT_tdstEntryElement *hEntry)
{
    IPT_tdstKeyWordElement *d_stKeyWord = hEntry->d_stKeyWordElementArray;
    ubiS16 swKeyWord = d_stKeyWord[0].uParam.swValue;

    if (swKeyWord == IPT_C_swKeyWordKeyPressed)
        return d_stKeyWord[1].uParam.swValue;
    if (swKeyWord == IPT_C_swKeyWordKeyWithModifier)
        return d_stKeyWord[2].uParam.swValue;
    return 0;
}

/* 0x13f5f0 */
void IPT_fn_vSetRedefKeyValue(IPT_tdstEntryElement *hEntry, ubiS16 swKey)
{
    IPT_tdstKeyWordElement *d_stKeyWord = hEntry->d_stKeyWordElementArray;
    ubiS16 swKeyWord = d_stKeyWord[0].uParam.swValue;

    if (swKeyWord == IPT_C_swKeyWordKeyPressed)
        d_stKeyWord[1].uParam.swValue = swKey;
    else if (swKeyWord == IPT_C_swKeyWordKeyWithModifier)
        d_stKeyWord[2].uParam.swValue = swKey;
}

/* 0x13ef20 : résume la combinaison en un mot (pour la sauvegarde des touches) : numéro du mot-clé sur l'octet
 * fort, puis le ou les paramètres. Les paramètres sont combinés étendus avec leur signe, comme l'original.
 * EN: sums up the combination in one word (for saving the keys): keyword number in the high
 * byte, then the parameter(s). Parameters are combined sign-extended, like the original. */
ubiU32 IPT_fn_ulGetUniqueValueForHandle(IPT_tdstEntryElement *hEntry)
{
    IPT_tdstKeyWordElement *p_stKeyWord;
    ubiS16 swKeyWord;
    ubiU32 ulValue;

    if (hEntry == NULL)
        return IPT_C_ulNoUniqueValue;
    p_stKeyWord = hEntry->d_stKeyWordElementArray;
    swKeyWord = p_stKeyWord->uParam.swValue;
    if (!IPT_fn_bHasUniqueValue(swKeyWord))
        return IPT_C_ulNoUniqueValue;
    ulValue = (ubiU32)(swKeyWord - IPT_C_swKeyWordBase) << 24;
    p_stKeyWord++;
    if (hEntry->ulNumberOfKeyWordElement == 3) {
        ulValue |= (ubiU32)(ubiS32)p_stKeyWord->uParam.swValue << 16;
        p_stKeyWord++;
    }
    return ulValue | (ubiU32)(ubiS32)p_stKeyWord->uParam.swValue;
}

/* 0x13ede0 : réciproque de IPT_fn_ulGetUniqueValueForHandle (ignorée pour 0, la valeur « pas de touche » ou une
 * combinaison d'un autre genre)
 * EN: inverse of IPT_fn_ulGetUniqueValueForHandle (ignored for 0, the "no key" value or a
 * combination of another kind) */
void IPT_fn_vSetUniqueValueForHandle(IPT_tdstEntryElement *hEntry, ubiU32 ulValue)
{
    IPT_tdstKeyWordElement *p_stKeyWord;

    if (hEntry == NULL || ulValue == 0 || ulValue == IPT_C_ulNoUniqueValue)
        return;
    p_stKeyWord = hEntry->d_stKeyWordElementArray;
    if (!IPT_fn_bHasUniqueValue(p_stKeyWord->uParam.swValue))
        return;
    p_stKeyWord->uParam.swValue = (ubiS16)((ulValue >> 24) + IPT_C_swKeyWordBase);
    p_stKeyWord++;
    if (hEntry->ulNumberOfKeyWordElement == 3) {
        p_stKeyWord->uParam.swValue = (ubiS16)((ulValue >> 16) & 0xff);
        p_stKeyWord++;
    }
    p_stKeyWord->uParam.swValue = (ubiS16)ulValue;
}

/* 0x13fb40 */
void IPT_fn_vDesactivateEntryElement(IPT_tdstEntryElement *hEntry)
{
    if (hEntry == NULL)
        return;
    hEntry->bIsActivate = 0;
    hEntry->lState = IPT_C_lStateDesactivated;
}

/* 0x13f1e0 : rend à chaque mot-clé sa valeur par défaut (le nombre et le tableau sont relus à chaque tour)
 * EN: gives each keyword back its default value (the count and the array are reread on each iteration) */
void IPT_fn_vResetIPTValueToDefault(IPT_tdstEntryElement *hEntry)
{
    ubiU32 i;

    for (i = 0; i < hEntry->ulNumberOfKeyWordElement; i++) {
        IPT_tdstKeyWordElement *p_stKeyWord = &hEntry->d_stKeyWordElementArray[i];
        p_stKeyWord->uParam = p_stKeyWord->uParamDefault;   /* union entière (pointeur compris en 64 bits)
                                                             * EN: integer union (pointer included on 64 bits) */
    }
}

/* 0x139f10 : valeur analogique de l'action (0 pour une action absente)
 * EN: analog value of the action (0 for a missing action) */
MTH_tdxReal IPT_fn_xGetAnalogicValue(IPT_tdstEntryElement *hEntry)
{
    if (hEntry == NULL)
        return 0.0f;
    return hEntry->xAnalogicValue;
}

/* ==== Évaluation des mots-clés de manette et d'action, noms des touches, recherche et redéfinition des
 * actions, activation des actions. Évaluation d'un mot-clé : la fonction reçoit le mot-clé (code), lit ses
 * paramètres dans les éléments suivants et laisse IPT_g_p_stCurrentKeyWord sur l'élément qui suit son dernier
 * paramètre.
 * EN: ==== Evaluation of gamepad and action keywords, key names, search and redefinition of
 * actions, action activation. Evaluating a keyword: the function receives the keyword (code), reads its
 * parameters in the following elements and leaves IPT_g_p_stCurrentKeyWord on the element that follows its
 * last parameter. */
/* Numéro d'une action dans le tableau des actions dont l'activation est toujours refusée (supposé : actions
 * réservées au menu)
 * EN: Number of an action in the array of actions whose activation is always refused (assumed: actions
 * reserved for the menu) */
#define IPT_C_lFirstLockedEntry 5
#define IPT_C_lSecondLockedEntry 6

/* Touche « Échap » (code de clavier DirectInput 1) : annule la redéfinition
 * EN: "Escape" key (DirectInput keyboard code 1): cancels the redefinition */
#define IPT_C_swKeyEscape 1

/* Modes de IPT_fn_bChangeIPTValue quand la nouvelle touche est déjà prise par une autre action (supposés)
 * EN: Modes of IPT_fn_bChangeIPTValue when the new key is already taken by another action (assumed) */
#define IPT_C_ucChangeAlways 0      /* accepter sans rien vérifier | EN: accept without checking anything */
#define IPT_C_ucChangeSwap 1        /* l'autre action reçoit l'ancienne touche
                                     * EN: the other action receives the old key */
#define IPT_C_ucChangeIfFree 2      /* refuser | EN: refuse */
#define IPT_C_ucChangeUnassign 3    /* l'autre action perd sa touche (255) | EN: the other action loses its key (255) */
#define IPT_C_swNoKey 255

#define IPT_M_p_stSlotOfPad(lPad) (&IPT_g_stInput.a_stSlot[IPT_C_lFirstPadSlot + (lPad)])

/* ---- Mots-clés d'action : un paramètre, l'action testée
 * EN: ---- Action keywords: one parameter, the action tested */

/* 0x13ba00 */
ubiU8 IPT_fn_bIsKeyWordValid_ActionInvalidated(IPT_tdstKeyWordElement *p_stKeyWord)
{
    IPT_tdstKeyWordElement *p_stAction = p_stKeyWord + 1;
    ubiU8 bResult;

    IPT_g_p_stCurrentKeyWord = p_stAction;
    bResult = IPT_fn_bIsInvalidated(p_stAction->uParam.hEntry);
    IPT_g_p_stCurrentKeyWord = IPT_g_p_stCurrentKeyWord + 1;
    return bResult == 1;
}

/* 0x13bab0 */
ubiU8 IPT_fn_bIsKeyWordValid_ActionJustInvalidated(IPT_tdstKeyWordElement *p_stKeyWord)
{
    IPT_tdstKeyWordElement *p_stAction = p_stKeyWord + 1;
    ubiU8 bResult;

    IPT_g_p_stCurrentKeyWord = p_stAction;
    bResult = IPT_fn_bIsJustInvalidated(p_stAction->uParam.hEntry);
    IPT_g_p_stCurrentKeyWord = IPT_g_p_stCurrentKeyWord + 1;
    return bResult == 1;
}

/* 0x13bb60 */
ubiU8 IPT_fn_bIsKeyWordValid_ActionValidated(IPT_tdstKeyWordElement *p_stKeyWord)
{
    IPT_tdstKeyWordElement *p_stAction = p_stKeyWord + 1;
    ubiU8 bResult;

    IPT_g_p_stCurrentKeyWord = p_stAction;
    bResult = IPT_fn_bIsValidated(p_stAction->uParam.hEntry);
    IPT_g_p_stCurrentKeyWord = IPT_g_p_stCurrentKeyWord + 1;
    return bResult == 1;
}

/* 0x13bc10 */
ubiU8 IPT_fn_bIsKeyWordValid_ActionJustValidated(IPT_tdstKeyWordElement *p_stKeyWord)
{
    IPT_tdstKeyWordElement *p_stAction = p_stKeyWord + 1;
    ubiU8 bResult;

    IPT_g_p_stCurrentKeyWord = p_stAction;
    bResult = IPT_fn_bIsJustValidated(p_stAction->uParam.hEntry);
    IPT_g_p_stCurrentKeyWord = IPT_g_p_stCurrentKeyWord + 1;
    return bResult == 1;
}

/* ---- Mots-clés de manette : paramètre 1 = manette, paramètre 2 = direction ou bouton
 * EN: ---- Gamepad keywords: parameter 1 = gamepad, parameter 2 = direction or button */

/* Bouton enfoncé (bPressed) ou relâché à l'instant : comparaison de l'état courant et de la lecture
 * précédente
 * EN: Button just pressed (bPressed) or released: comparison of the current state and the previous
 * read */
static ubiU8 IPT_fn_bJoyButtonEdge(stDevice *p_stDevice, ubiU32 ulMask, ubiU8 bPressed)
{
    ubiU8 bNow = (ulMask & p_stDevice->p_stState->ulButtons) == ulMask;

    if (bNow != bPressed)
        return 0;
    return ((ulMask & INO_fn_ulJoyPreviousButtons(p_stDevice, 1)) == ulMask) != bPressed;
}

/* Directions et boutons 12 à 43 | EN: Directions and buttons 12 to 43 */
static ubiU8 IPT_fn_bJoystickOrPadEdge(IPT_tdstKeyWordElement *p_stKeyWord, ubiU8 bPressed)
{
    IPT_tdstKeyWordElement *p_stPad = p_stKeyWord + 1;
    IPT_tdstDeviceSlot *p_stSlot;
    stDevice *p_stDevice;
    ubiU8 bResult = 0;

    IPT_g_p_stCurrentKeyWord = p_stPad;
    p_stSlot = IPT_M_p_stSlotOfPad(p_stPad->uParam.swValue);
    IPT_g_p_stCurrentKeyWord = p_stPad + 1;
    p_stDevice = p_stSlot->hDevice;
    if (p_stSlot->ucState == IPT_C_ucSlotActive) {
        INO_tdstJoyState *p_stState = p_stDevice->p_stState;
        ubiU16 uwPrevious = INO_fn_uwJoyPreviousDirections(p_stDevice, 1);
        ubiS16 swCode = IPT_g_p_stCurrentKeyWord->uParam.swValue;
        ubiU16 uwChanged = bPressed ? (ubiU16)(p_stState->uwDirections & ~uwPrevious)
                                    : (ubiU16)(uwPrevious & ~p_stState->uwDirections);

        switch (swCode) {
        case IPT_C_swJoyDirUp:
            bResult = (uwChanged & INO_C_uwDirUp) != 0;
            break;
        case IPT_C_swJoyDirDown:
            bResult = (uwChanged & INO_C_uwDirDown) != 0;
            break;
        case IPT_C_swJoyDirLeft:
            bResult = (uwChanged & INO_C_uwDirLeft) != 0;
            break;
        case IPT_C_swJoyDirRight:
            bResult = (uwChanged & INO_C_uwDirRight) != 0;
            break;
        default:
            if (swCode >= IPT_C_swFirstPadButton && swCode <= IPT_C_swLastPadButton)
                bResult = IPT_fn_bJoyButtonEdge(
                    p_stDevice, IPT_g_a_ulJoyButtonMask[swCode - IPT_C_swFirstPadButton], bPressed);
            break;
        }
    }
    IPT_g_p_stCurrentKeyWord = IPT_g_p_stCurrentKeyWord + 1;
    return bResult;
}

/* 0x13c160 0x13da50 */
ubiU8 IPT_fn_bIsKeyWordValid_JoystickOrPadJustReleased(IPT_tdstKeyWordElement *p_stKeyWord)
{
    return IPT_fn_bJoystickOrPadEdge(p_stKeyWord, 0);
}

/* 0x13c320 0x13dc00 */
ubiU8 IPT_fn_bIsKeyWordValid_JoystickOrPadJustPressed(IPT_tdstKeyWordElement *p_stKeyWord)
{
    return IPT_fn_bJoystickOrPadEdge(p_stKeyWord, 1);
}

/* Boutons 44 à 75 seulement | EN: Buttons 44 to 75 only */
static ubiU8 IPT_fn_bJoystickEdge(IPT_tdstKeyWordElement *p_stKeyWord, ubiU8 bPressed)
{
    IPT_tdstKeyWordElement *p_stPad = p_stKeyWord + 1;
    IPT_tdstKeyWordElement *p_stButton = p_stPad + 1;
    IPT_tdstDeviceSlot *p_stSlot;
    ubiU8 bResult = 0;

    IPT_g_p_stCurrentKeyWord = p_stPad;
    p_stSlot = IPT_M_p_stSlotOfPad(p_stPad->uParam.swValue);
    IPT_g_p_stCurrentKeyWord = p_stButton;
    if (p_stSlot->ucState == IPT_C_ucSlotActive) {
        ubiS16 swCode = p_stButton->uParam.swValue;
        if (swCode >= IPT_C_swFirstJoyButton && swCode <= IPT_C_swLastJoyButton)
            bResult = IPT_fn_bJoyButtonEdge(p_stSlot->hDevice,
                                            IPT_g_a_ulJoyButtonMask[swCode - IPT_C_swFirstJoyButton], bPressed);
    }
    IPT_g_p_stCurrentKeyWord = IPT_g_p_stCurrentKeyWord + 1;
    return bResult;
}

/* 0x13c720 */
ubiU8 IPT_fn_bIsKeyWordValid_JoystickJustReleased(IPT_tdstKeyWordElement *p_stKeyWord)
{
    return IPT_fn_bJoystickEdge(p_stKeyWord, 0);
}

/* 0x13c850 */
ubiU8 IPT_fn_bIsKeyWordValid_JoystickJustPressed(IPT_tdstKeyWordElement *p_stKeyWord)
{
    return IPT_fn_bJoystickEdge(p_stKeyWord, 1);
}

/* 0x139d60 : un bouton d'une manette au moins (emplacements 2 à 18) vient d'être enfoncé
 * EN: a button of at least one gamepad (slots 2 to 18) has just been pressed */
ubiU8 IPT_fn_bAButtonPadJustPressed(void)
{
    ubiS32 lSlot, lButton;

    if (IPT_g_stInput.ucJoystickState != IPT_C_ucSlotActive)
        return 0;
    for (lSlot = IPT_C_lFirstPadSlot; lSlot < IPT_C_lNbDeviceSlots; lSlot++) {
        stDevice *p_stDevice = IPT_g_stInput.a_stSlot[lSlot].hDevice;
        for (lButton = 0; lButton < IPT_C_lNbJoyButtons; lButton++) {
            if (IPT_fn_bJoyButtonEdge(p_stDevice, IPT_g_a_ulJoyButtonMask[lButton], 1))
                return 1;
        }
    }
    return 0;
}

/* ---- Clavier et noms des touches | EN: ---- Keyboard and key names */

/* Touche enfoncée à la lecture courante et relâchée à la précédente
 * EN: Key pressed on the current read and released on the previous one */
static ubiU8 IPT_fn_bKeyJustPressed(INO_tdstKeyboardState *p_stKeyboard, ubiS32 lBuffer, ubiS32 lKey)
{
    return p_stKeyboard->a2_256_ucKeys[lBuffer][lKey] != 0 && p_stKeyboard->a2_256_ucKeys[1 - lBuffer][lKey] == 0;
}

/* Nom d'une touche dans la table des noms (NULL si elle n'y est pas)
 * EN: Name of a key in the name table (NULL if it is not there) */
static IPT_tdstKeyName *IPT_fn_p_stFindKeyName(IPT_tdstKeyName *d_stNames, ubiU16 uwKey)
{
    IPT_tdstKeyName *p_stName = d_stNames;

    while (p_stName->uwKey != IPT_C_uwEndOfKeyNames && p_stName->uwKey != uwKey)
        p_stName++;
    return p_stName->uwKey == IPT_C_uwEndOfKeyNames ? NULL : p_stName;
}

/* 0x139e40 : une touche de la liste, qui a un nom, vient d'être enfoncée
 * EN: a key of the list, which has a name, has just been pressed */
ubiU8 IPT_fn_bAKeyJustPressed(void)
{
    stDevice *p_stKeyboard = IPT_g_stInput.a_stSlot[IPT_C_lKeyboardSlot].hDevice;
    IPT_tdstKeyName *d_stNames = IPT_g_d_stKeyNames;
    IPT_tdstKeyToTest *p_stKey;

    for (p_stKey = IPT_g_a_stKeysToTest; p_stKey->swKey != -1; p_stKey++) {
        INO_tdstKeyboardState *p_stState = INO_M_p_stKeyboardState(p_stKeyboard);
        if (IPT_fn_bKeyJustPressed(p_stState, p_stState->swCurrentBuffer, p_stKey->swKey)
            && IPT_fn_p_stFindKeyName(d_stNames, (ubiU16)p_stKey->swKey) != NULL)
            return 1;
    }
    return 0;
}

/* 0x13f060 : nom de la touche d'une action « touche » ou « touche avec modificateur » (NULL sinon)
 * EN: name of the key of a "key" or "key with modifier" action (NULL otherwise) */
char *IPT_fn_szGetStringOf(IPT_tdstEntryElement *hEntry)
{
    IPT_tdstKeyWordElement *d_stKeyWord = hEntry->d_stKeyWordElementArray;
    ubiS16 swKeyWord = d_stKeyWord[0].uParam.swValue;
    IPT_tdstKeyName *p_stName;

    if (swKeyWord == IPT_C_swKeyWordKeyPressed) {
        p_stName = IPT_fn_p_stFindKeyName(IPT_g_d_stKeyNames, (ubiU16)d_stKeyWord[1].uParam.swValue);
        if (p_stName == NULL)
            return NULL;
        return IPT_g_stInput.ucKeyNameColumn == 1 ? p_stName->szName : p_stName->szOtherName;
    }
    if (swKeyWord == IPT_C_swKeyWordKeyWithModifier) {
        p_stName = IPT_fn_p_stFindKeyName(IPT_g_d_stKeyNames, (ubiU16)(d_stKeyWord[2].uParam.swValue | 0x8000));
        return p_stName == NULL ? NULL : p_stName->szName;
    }
    return NULL;
}

/* 0x1417a0 : touche QWERTY correspondant à une touche AZERTY (inchangée si absente de la table)
 * EN: QWERTY key corresponding to an AZERTY key (unchanged if absent from the table) */
ubiS16 IPT_fn_swConvertAZERTYtoQWERTY(ubiS16 swKey)
{
    IPT_tdstKeyConversion *p_stConv = IPT_g_a_stAzertyToQwerty;

    while (p_stConv->swAzerty != -1 && p_stConv->swAzerty != swKey)
        p_stConv++;
    if (p_stConv->swAzerty == -1)
        return swKey;
    return p_stConv->swQwerty;
}

/* ---- Recherche et redéfinition des actions | EN: ---- Search and redefinition of actions */

/* 0x13f7a0 : dernière action nommée dont la combinaison est « touche swParam2 » (swKeyWord = touche) ou
 * « manette swParam1, bouton swParam2 » (swKeyWord = touche avec modificateur)
 * EN: last named action whose combination is "key swParam2" (swKeyWord = key) or
 * "gamepad swParam1, button swParam2" (swKeyWord = key with modifier) */
IPT_tdstEntryElement *IPT_fn_hSearchElementInOptionWithKeyWord(ubiS16 swKeyWord, ubiS16 swParam1, ubiS16 swParam2)
{
    ubiU32 ulNb = IPT_g_stInput.ulNumberOfEntryElement;
    IPT_tdstEntryElement *p_stEntry = IPT_g_stInput.d_stEntryElementArray;
    IPT_tdstEntryElement *hFound = NULL;
    ubiU32 i;

    for (i = 0; i < ulNb; i++, p_stEntry++) {
        IPT_tdstKeyWordElement *d_stKeyWord;
        if (p_stEntry->p_szEntryName == NULL)
            continue;
        if (swKeyWord == IPT_C_swKeyWordKeyPressed) {
            d_stKeyWord = p_stEntry->d_stKeyWordElementArray;
            if (d_stKeyWord[0].uParam.swValue == IPT_C_swKeyWordKeyPressed
                && d_stKeyWord[1].uParam.swValue == swParam2)
                hFound = p_stEntry;
        } else if (swKeyWord == IPT_C_swKeyWordKeyWithModifier) {
            d_stKeyWord = p_stEntry->d_stKeyWordElementArray;
            if (d_stKeyWord[0].uParam.swValue == IPT_C_swKeyWordKeyWithModifier
                && d_stKeyWord[1].uParam.swValue == swParam1 && d_stKeyWord[2].uParam.swValue == swParam2)
                hFound = p_stEntry;
        }
    }
    return hFound;
}

/* Conflit avec l'action hOther qui utilise déjà la nouvelle valeur du paramètre lParam : 1 si la redéfinition
 * de hEntry (mots-clés d_stKeyWord) est acceptée
 * EN: Conflict with action hOther which already uses the new value of parameter lParam: 1 if the redefinition
 * of hEntry (keywords d_stKeyWord) is accepted */
static ubiU8 IPT_fn_bResolveConflict(ubiU8 ucMode, IPT_tdstEntryElement *hEntry, IPT_tdstKeyWordElement *d_stKeyWord,
                                     IPT_tdstEntryElement *hOther, ubiS32 lParam)
{
    ubiU8 bOtherIsFree = hOther == NULL || hOther == hEntry;

    switch (ucMode) {
    case IPT_C_ucChangeAlways:
        return 1;
    case IPT_C_ucChangeIfFree:
        return bOtherIsFree;
    case IPT_C_ucChangeSwap:
        if (!bOtherIsFree)
            hOther->d_stKeyWordElementArray[lParam].uParam.swValue = d_stKeyWord[lParam].uParam.swValue;
        return 1;
    case IPT_C_ucChangeUnassign:
        if (!bOtherIsFree)
            hOther->d_stKeyWordElementArray[lParam].uParam.swValue = IPT_C_swNoKey;
        return 1;
    default:
        return 0;
    }
}

/* 0x13f270 : redéfinition interactive d'une action d'après la touche (ou le bouton) enfoncé à l'instant. 1 si
 * la saisie est terminée (nouvelle valeur prise, ou Échap)
 * EN: interactive redefinition of an action from the key (or button) just pressed. 1 if
 * input is finished (new value taken, or Escape) */
ubiU8 IPT_fn_bChangeIPTValue(IPT_tdstEntryElement *hEntry, ubiU8 ucMode)
{
    stDevice *p_stKeyboardDevice = IPT_g_stInput.a_stSlot[IPT_C_lKeyboardSlot].hDevice;
    INO_tdstKeyboardState *p_stKeyboard;
    IPT_tdstKeyWordElement *d_stKeyWord;
    IPT_tdstEntryElement *hOther;
    ubiS32 lBuffer;
    ubiS16 swKeyWord;

    if (hEntry == NULL)
        return 0;
    p_stKeyboard = INO_M_p_stKeyboardState(p_stKeyboardDevice);
    d_stKeyWord = hEntry->d_stKeyWordElementArray;
    lBuffer = p_stKeyboard->swCurrentBuffer;
    if (IPT_fn_bKeyJustPressed(p_stKeyboard, lBuffer, IPT_C_swKeyEscape))
        return 1;

    swKeyWord = d_stKeyWord[0].uParam.swValue;
    if (swKeyWord == IPT_C_swKeyWordKeyPressed) {
        /* nouvelle touche : la première de la liste enfoncée à l'instant, si elle a un nom
         * EN: new key: the first of the list just pressed, if it has a name */
        IPT_tdstKeyToTest *p_stKey = IPT_g_a_stKeysToTest;
        while (p_stKey->swKey != -1 && !IPT_fn_bKeyJustPressed(p_stKeyboard, lBuffer, p_stKey->swKey))
            p_stKey++;
        if (p_stKey->swKey == -1)
            return 0;
        {
            IPT_tdstKeyName *p_stName = IPT_fn_p_stFindKeyName(IPT_g_d_stKeyNames, (ubiU16)p_stKey->swKey);
            if (p_stName == NULL || p_stName->szName == NULL)
                return 0;
        }
        hOther = IPT_fn_hSearchElementInOptionWithKeyWord(IPT_C_swKeyWordKeyPressed, 0, p_stKey->swKey);
        if (!IPT_fn_bResolveConflict(ucMode, hEntry, d_stKeyWord, hOther, 1))
            return 0;
        d_stKeyWord[1].uParam.swValue = p_stKey->swKey;
        return 1;
    }
    if (swKeyWord == IPT_C_swKeyWordKeyWithModifier) {
        /* nouveau bouton : le premier bouton de la manette (paramètre 1) enfoncé à l'instant
         * EN: new button: the first button of the gamepad (parameter 1) just pressed */
        ubiS16 swPad = d_stKeyWord[1].uParam.swValue;
        stDevice *p_stPad = IPT_M_p_stSlotOfPad(swPad)->hDevice;
        ubiU32 ulButton;
        IPT_tdstJoyButtonCode *p_stCode;

        if (p_stPad == NULL)
            return 0;
        for (ulButton = IPT_C_swFirstPadButton; ulButton <= IPT_C_swLastPadButton; ulButton++) {
            ubiU32 ulMask = IPT_g_a_ulJoyButtonMask[ulButton - IPT_C_swFirstPadButton];
            if ((ulMask & p_stPad->p_stState->ulButtons) == ulMask
                && (ulMask & INO_fn_ulJoyPreviousButtons(p_stPad, 1)) != ulMask)
                break;
        }
        if (ulButton > IPT_C_swLastPadButton)
            return 0;
        p_stCode = &IPT_g_a_stJoyButtonCodes[ulButton];
        hOther = IPT_fn_hSearchElementInOptionWithKeyWord(IPT_C_swKeyWordKeyWithModifier, swPad, p_stCode->swCode);
        if (!IPT_fn_bResolveConflict(ucMode, hEntry, d_stKeyWord, hOther, 2))
            return 0;
        d_stKeyWord[2].uParam.swValue = p_stCode->swCode;
        return 1;
    }
    return 0;
}

/* ---- Activation des actions | EN: ---- Action activation */

/* Active une action (les deux actions verrouillées restent inactives) ; son état repart de « désactivée »
 * EN: Activates an action (the two locked actions stay inactive); its state restarts from "deactivated" */
static void IPT_fn_vActivateOne(IPT_tdstEntryElement *hEntry, IPT_tdstEntryElement *d_stEntries)
{
    if (hEntry == &d_stEntries[IPT_C_lFirstLockedEntry] || hEntry == &d_stEntries[IPT_C_lSecondLockedEntry]) {
        hEntry->bIsActivate = 0;
        hEntry->lState = IPT_C_lStateDesactivated;
    } else if (hEntry != NULL) {
        hEntry->bIsActivate = 1;
        hEntry->lState = IPT_C_lStateDesactivated;
    }
}

/* 0x13fbb0 */
void IPT_fn_vActivateEntryElement(IPT_tdstEntryElement *hEntry)
{
    IPT_fn_vActivateOne(hEntry, IPT_g_stInput.d_stEntryElementArray);
}

/* 0x13fc50 : le nombre d'actions est relu à chaque tour, pas le tableau
 * EN: the number of actions is reread on each iteration, not the array */
void IPT_fn_vDesactivateAllEntryElements(void)
{
    IPT_tdstEntryElement *p_stEntry = IPT_g_stInput.d_stEntryElementArray;
    ubiU32 i;

    for (i = 0; i < IPT_g_stInput.ulNumberOfEntryElement; i++, p_stEntry++) {
        if (p_stEntry != NULL) {
            p_stEntry->bIsActivate = 0;
            p_stEntry->lState = IPT_C_lStateDesactivated;
        }
    }
}

/* 0x13fcd0 : le nombre d'actions et le tableau (pour les actions verrouillées) sont relus à chaque tour
 * EN: the number of actions and the array (for the locked actions) are reread on each iteration */
void IPT_fn_vActivateAllEntryElements(void)
{
    IPT_tdstEntryElement *p_stEntry = IPT_g_stInput.d_stEntryElementArray;
    ubiU32 i;

    for (i = 0; i < IPT_g_stInput.ulNumberOfEntryElement; i++, p_stEntry++)
        IPT_fn_vActivateOne(p_stEntry, IPT_g_stInput.d_stEntryElementArray);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
IPT_tdstKeyConversion IPT_g_a_stAzertyToQwerty[8] = {{16, 30}, {17, 44}, {30, 16}, {39, 51}, {44, 17}, {50, 39}, {51, 50}, {-1, -1}};   /* données+0x12ca0 */
IPT_tdstJoyButtonCode IPT_g_a_stJoyButtonCodes[76] = {{(void *)"PadUp" /* chaîne de la section de code, code+0x29dfd2 */}, {(void *)"PadDown" /* chaîne de la section de code, code+0x29dfd8 */, 1}, {(void *)"PadLeft" /* chaîne de la section de code, code+0x29dfe0 */, 2}, {(void *)"PadRight" /* chaîne de la section de code, code+0x29dfe8 */, 3}, {(void *)"PadXValue" /* chaîne de la section de code, code+0x29dff1 */, 4}, {(void *)"PadYValue" /* chaîne de la section de code, code+0x29dffb */, 5}, {(void *)"PadZValue" /* chaîne de la section de code, code+0x29e005 */, 6}, {(void *)"PadRValue" /* chaîne de la section de code, code+0x29e00f */, 7}, {(void *)"PadUValue" /* chaîne de la section de code, code+0x29e019 */, 8}, {(void *)"PadVValue" /* chaîne de la section de code, code+0x29e023 */, 9}, {(void *)"PadS0Value" /* chaîne de la section de code, code+0x29e02d */, 10}, {(void *)"PadS1Value" /* chaîne de la section de code, code+0x29e038 */, 11}, {(void *)"PadButton0" /* chaîne de la section de code, code+0x29e043 */, 12}, {(void *)"PadButton1" /* chaîne de la section de code, code+0x29e04e */, 13}, {(void *)"PadButton2" /* chaîne de la section de code, code+0x29e059 */, 14}, {(void *)"PadButton3" /* chaîne de la section de code, code+0x29e064 */, 15}, {(void *)"PadButton4" /* chaîne de la section de code, code+0x29e06f */, 16}, {(void *)"PadButton5" /* chaîne de la section de code, code+0x29e07a */, 17}, {(void *)"PadButton6" /* chaîne de la section de code, code+0x29e085 */, 18}, {(void *)"PadButton7" /* chaîne de la section de code, code+0x29e090 */, 19}, {(void *)"PadButton8" /* chaîne de la section de code, code+0x29e09b */, 20}, {(void *)"PadButton9" /* chaîne de la section de code, code+0x29e0a6 */, 21}, {(void *)"PadButton10" /* chaîne de la section de code, code+0x29e0b1 */, 22}, {(void *)"PadButton11" /* chaîne de la section de code, code+0x29e0bd */, 23}, {(void *)"PadButton12" /* chaîne de la section de code, code+0x29e0c9 */, 24}, {(void *)"PadButton13" /* chaîne de la section de code, code+0x29e0d5 */, 25}, {(void *)"PadButton14" /* chaîne de la section de code, code+0x29e0e1 */, 26}, {(void *)"PadButton15" /* chaîne de la section de code, code+0x29e0ed */, 27}, {(void *)"PadButton16" /* chaîne de la section de code, code+0x29e0f9 */, 28}, {(void *)"PadButton17" /* chaîne de la section de code, code+0x29e105 */, 29}, {(void *)"PadButton18" /* chaîne de la section de code, code+0x29e111 */, 30}, {(void *)"PadButton19" /* chaîne de la section de code, code+0x29e11d */, 31}, {(void *)"PadButton20" /* chaîne de la section de code, code+0x29e129 */, 32}, {(void *)"PadButton21" /* chaîne de la section de code, code+0x29e135 */, 33}, {(void *)"PadButton22" /* chaîne de la section de code, code+0x29e141 */, 34}, {(void *)"PadButton23" /* chaîne de la section de code, code+0x29e14d */, 35}, {(void *)"PadButton24" /* chaîne de la section de code, code+0x29e159 */, 36}, {(void *)"PadButton25" /* chaîne de la section de code, code+0x29e165 */, 37}, {(void *)"PadButton26" /* chaîne de la section de code, code+0x29e171 */, 38}, {(void *)"PadButton27" /* chaîne de la section de code, code+0x29e17d */, 39}, {(void *)"PadButton28" /* chaîne de la section de code, code+0x29e189 */, 40}, {(void *)"PadButton29" /* chaîne de la section de code, code+0x29e195 */, 41}, {(void *)"PadButton30" /* chaîne de la section de code, code+0x29e1a1 */, 42}, {(void *)"PadButton31" /* chaîne de la section de code, code+0x29e1ad */, 43}, {(void *)"JoyButton0" /* chaîne de la section de code, code+0x29e1b9 */, 44}, {(void *)"JoyButton1" /* chaîne de la section de code, code+0x29e1c4 */, 45}, {(void *)"JoyButton2" /* chaîne de la section de code, code+0x29e1cf */, 46}, {(void *)"JoyButton3" /* chaîne de la section de code, code+0x29e1da */, 47}, {(void *)"JoyButton4" /* chaîne de la section de code, code+0x29e1e5 */, 48}, {(void *)"JoyButton5" /* chaîne de la section de code, code+0x29e1f0 */, 49}, {(void *)"JoyButton6" /* chaîne de la section de code, code+0x29e1fb */, 50}, {(void *)"JoyButton7" /* chaîne de la section de code, code+0x29e206 */, 51}, {(void *)"JoyButton8" /* chaîne de la section de code, code+0x29e211 */, 52}, {(void *)"JoyButton9" /* chaîne de la section de code, code+0x29e21c */, 53}, {(void *)"JoyButton10" /* chaîne de la section de code, code+0x29e227 */, 54}, {(void *)"JoyButton11" /* chaîne de la section de code, code+0x29e233 */, 55}, {(void *)"JoyButton12" /* chaîne de la section de code, code+0x29e23f */, 56}, {(void *)"JoyButton13" /* chaîne de la section de code, code+0x29e24b */, 57}, {(void *)"JoyButton14" /* chaîne de la section de code, code+0x29e257 */, 58}, {(void *)"JoyButton15" /* chaîne de la section de code, code+0x29e263 */, 59}, {(void *)"JoyButton16" /* chaîne de la section de code, code+0x29e26f */, 60}, {(void *)"JoyButton17" /* chaîne de la section de code, code+0x29e27b */, 61}, {(void *)"JoyButton18" /* chaîne de la section de code, code+0x29e287 */, 62}, {(void *)"JoyButton19" /* chaîne de la section de code, code+0x29e293 */, 63}, {(void *)"JoyButton20" /* chaîne de la section de code, code+0x29e29f */, 64}, {(void *)"JoyButton21" /* chaîne de la section de code, code+0x29e2ab */, 65}, {(void *)"JoyButton22" /* chaîne de la section de code, code+0x29e2b7 */, 66}, {(void *)"JoyButton23" /* chaîne de la section de code, code+0x29e2c3 */, 67}, {(void *)"JoyButton24" /* chaîne de la section de code, code+0x29e2cf */, 68}, {(void *)"JoyButton25" /* chaîne de la section de code, code+0x29e2db */, 69}, {(void *)"JoyButton26" /* chaîne de la section de code, code+0x29e2e7 */, 70}, {(void *)"JoyButton27" /* chaîne de la section de code, code+0x29e2f3 */, 71}, {(void *)"JoyButton28" /* chaîne de la section de code, code+0x29e2ff */, 72}, {(void *)"JoyButton29" /* chaîne de la section de code, code+0x29e30b */, 73}, {(void *)"JoyButton30" /* chaîne de la section de code, code+0x29e317 */, 74}, {(void *)"JoyButton31" /* chaîne de la section de code, code+0x29e323 */, 75}};   /* données+0x12ff8 */
IPT_tdstKeyToTest IPT_g_a_stKeysToTest[103] = {{0 /* code+0x29de4b ? : pas en C */, 41}, {(void *)"1" /* chaîne de la section de code, code+0x29de4d */, 2}, {(void *)"2" /* chaîne de la section de code, code+0x29de4f */, 3}, {(void *)"3" /* chaîne de la section de code, code+0x29de51 */, 4}, {(void *)"4" /* chaîne de la section de code, code+0x29de53 */, 5}, {(void *)"5" /* chaîne de la section de code, code+0x29de55 */, 6}, {(void *)"6" /* chaîne de la section de code, code+0x29de57 */, 7}, {(void *)"7" /* chaîne de la section de code, code+0x29de59 */, 8}, {(void *)"8" /* chaîne de la section de code, code+0x29de5b */, 9}, {(void *)"9" /* chaîne de la section de code, code+0x29de5d */, 10}, {(void *)"0" /* chaîne de la section de code, code+0x29de5f */, 11}, {(void *)")" /* chaîne de la section de code, code+0x29de61 */, 12}, {(void *)"=" /* chaîne de la section de code, code+0x29de63 */, 13}, {(void *)"A" /* chaîne de la section de code, code+0x29de65 */, 16}, {(void *)"Z" /* chaîne de la section de code, code+0x29de67 */, 17}, {(void *)"E" /* chaîne de la section de code, code+0x29de69 */, 18}, {(void *)"R" /* chaîne de la section de code, code+0x29de6b */, 19}, {(void *)"T" /* chaîne de la section de code, code+0x29de6d */, 20}, {(void *)"Y" /* chaîne de la section de code, code+0x29de6f */, 21}, {(void *)"U" /* chaîne de la section de code, code+0x29de71 */, 22}, {(void *)"I" /* chaîne de la section de code, code+0x29de73 */, 23}, {(void *)"O" /* chaîne de la section de code, code+0x29de75 */, 24}, {(void *)"P" /* chaîne de la section de code, code+0x29de77 */, 25}, {(void *)"^" /* chaîne de la section de code, code+0x29de79 */, 26}, {(void *)"$" /* chaîne de la section de code, code+0x29de7b */, 27}, {(void *)"Q" /* chaîne de la section de code, code+0x29de7d */, 30}, {(void *)"S" /* chaîne de la section de code, code+0x29de7f */, 31}, {(void *)"D" /* chaîne de la section de code, code+0x29de81 */, 32}, {(void *)"F" /* chaîne de la section de code, code+0x29de83 */, 33}, {(void *)"G" /* chaîne de la section de code, code+0x29de85 */, 34}, {(void *)"H" /* chaîne de la section de code, code+0x29de87 */, 35}, {(void *)"J" /* chaîne de la section de code, code+0x29de89 */, 36}, {(void *)"K" /* chaîne de la section de code, code+0x29de8b */, 37}, {(void *)"L" /* chaîne de la section de code, code+0x29de8d */, 38}, {(void *)"M" /* chaîne de la section de code, code+0x29de8f */, 39}, {(void *)"%" /* chaîne de la section de code, code+0x29de91 */, 40}, {(void *)"*" /* chaîne de la section de code, code+0x29de93 */, 43}, {(void *)"<" /* chaîne de la section de code, code+0x29de95 */, 86}, {(void *)"W" /* chaîne de la section de code, code+0x29de97 */, 44}, {(void *)"X" /* chaîne de la section de code, code+0x29de99 */, 45}, {(void *)"C" /* chaîne de la section de code, code+0x29de9b */, 46}, {(void *)"V" /* chaîne de la section de code, code+0x29de9d */, 47}, {(void *)"B" /* chaîne de la section de code, code+0x29de9f */, 48}, {(void *)"N" /* chaîne de la section de code, code+0x29dea1 */, 49}, {(void *)"," /* chaîne de la section de code, code+0x29dea3 */, 50}, {(void *)";" /* chaîne de la section de code, code+0x29dea5 */, 51}, {(void *)":" /* chaîne de la section de code, code+0x29dea7 */, 52}, {(void *)"!" /* chaîne de la section de code, code+0x29dea9 */, 53}, {(void *)"F1" /* chaîne de la section de code, code+0x29deab */, 59}, {(void *)"F2" /* chaîne de la section de code, code+0x29deae */, 60}, {(void *)"F3" /* chaîne de la section de code, code+0x29deb1 */, 61}, {(void *)"F4" /* chaîne de la section de code, code+0x29deb4 */, 62}, {(void *)"F5" /* chaîne de la section de code, code+0x29deb7 */, 63}, {(void *)"F6" /* chaîne de la section de code, code+0x29deba */, 64}, {(void *)"F7" /* chaîne de la section de code, code+0x29debd */, 65}, {(void *)"F8" /* chaîne de la section de code, code+0x29dec0 */, 66}, {(void *)"F9" /* chaîne de la section de code, code+0x29dec3 */, 67}, {(void *)"F10" /* chaîne de la section de code, code+0x29dec6 */, 68}, {(void *)"F11" /* chaîne de la section de code, code+0x29deca */, 87}, {(void *)"F12" /* chaîne de la section de code, code+0x29dece */, 88}, {(void *)"PrintScreen" /* chaîne de la section de code, code+0x29ded2 */, 183}, {(void *)"Scroll" /* chaîne de la section de code, code+0x29dede */, 70}, {(void *)"Pause" /* chaîne de la section de code, code+0x29dee5 */, 105}, {(void *)" " /* chaîne de la section de code, code+0x29deeb */, 57}, {(void *)"Esc" /* chaîne de la section de code, code+0x29deed */, 1}, {(void *)"Tab" /* chaîne de la section de code, code+0x29def1 */, 15}, {(void *)"Caps" /* chaîne de la section de code, code+0x29def5 */, 58}, {(void *)"LeftShift" /* chaîne de la section de code, code+0x29defa */, 42}, {(void *)"RightShift" /* chaîne de la section de code, code+0x29df04 */, 54}, {(void *)"LeftCtrl" /* chaîne de la section de code, code+0x29df0f */, 29}, {(void *)"RightCtrl" /* chaîne de la section de code, code+0x29df18 */, 157}, {(void *)"LeftAlt" /* chaîne de la section de code, code+0x29df22 */, 56}, {(void *)"RightAlt" /* chaîne de la section de code, code+0x29df2a */, 184}, {(void *)"Enter" /* chaîne de la section de code, code+0x29df33 */, 28}, {(void *)"Back" /* chaîne de la section de code, code+0x29df39 */, 14}, {(void *)"Ins" /* chaîne de la section de code, code+0x29df3e */, 210}, {(void *)"Del" /* chaîne de la section de code, code+0x29df42 */, 211}, {(void *)"Home" /* chaîne de la section de code, code+0x29df46 */, 199}, {(void *)"End" /* chaîne de la section de code, code+0x29df4b */, 207}, {(void *)"Prior" /* chaîne de la section de code, code+0x29df4f */, 201}, {(void *)"Next" /* chaîne de la section de code, code+0x29df55 */, 209}, {(void *)"Up" /* chaîne de la section de code, code+0x29df5a */, 200}, {(void *)"Down" /* chaîne de la section de code, code+0x29df5d */, 208}, {(void *)"Left" /* chaîne de la section de code, code+0x29df62 */, 203}, {(void *)"Right" /* chaîne de la section de code, code+0x29df67 */, 205}, {(void *)"VerrNum" /* chaîne de la section de code, code+0x29df6d */, 197}, {(void *)"Pad/" /* chaîne de la section de code, code+0x29df75 */, 181}, {(void *)"Pad*" /* chaîne de la section de code, code+0x29df7a */, 55}, {(void *)"Pad-" /* chaîne de la section de code, code+0x29df7f */, 74}, {(void *)"Pad+" /* chaîne de la section de code, code+0x29df84 */, 78}, {(void *)"Pad." /* chaîne de la section de code, code+0x29df89 */, 83}, {(void *)"Pad0" /* chaîne de la section de code, code+0x29df8e */, 82}, {(void *)"Pad1" /* chaîne de la section de code, code+0x29df93 */, 79}, {(void *)"Pad2" /* chaîne de la section de code, code+0x29df98 */, 80}, {(void *)"Pad3" /* chaîne de la section de code, code+0x29df9d */, 81}, {(void *)"Pad4" /* chaîne de la section de code, code+0x29dfa2 */, 75}, {(void *)"Pad5" /* chaîne de la section de code, code+0x29dfa7 */, 76}, {(void *)"Pad6" /* chaîne de la section de code, code+0x29dfac */, 77}, {(void *)"Pad7" /* chaîne de la section de code, code+0x29dfb1 */, 71}, {(void *)"Pad8" /* chaîne de la section de code, code+0x29dfb6 */, 72}, {(void *)"Pad9" /* chaîne de la section de code, code+0x29dfbb */, 73}, {(void *)"PadEnter" /* chaîne de la section de code, code+0x29dfc0 */, 156}, {(void *)"--Last--" /* chaîne de la section de code, code+0x29dfc9 */, -1}};   /* données+0x12cc0 */
ubiU32 IPT_g_a_ulJoyButtonMask[IPT_C_lNbJoyButtons] = {0x1u, 0x2u, 0x4u, 0x8u, 0x10u, 0x20u, 0x40u, 0x80u, 0x100u, 0x200u, 0x400u, 0x800u, 0x1000u, 0x2000u, 0x4000u, 0x8000u, 0x10000u, 0x20000u, 0x40000u, 0x80000u, 0x100000u, 0x200000u, 0x400000u, 0x800000u, 0x1000000u, 0x2000000u, 0x4000000u, 0x8000000u, 0x10000000u, 0x20000000u, 0x40000000u, 0x80000000u};   /* données+0x132a8 */
ubiU8 IPT_g_bIsEnabled = 0x1u;   /* données+0x10d48 */
#endif /* R3_NATIVE */
