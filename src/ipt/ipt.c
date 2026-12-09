/*
 * ipt.c — module IPT : état des actions, évaluation des mots-clés, noms des touches, redéfinition des touches.
 * Globales : src/ipt/globals.tsv.
 * Commentaire avant chaque fonction : décalages des copies d'origine dans la section de code du fragment Mac.
 */
#include "ipt.h"
#include "../ino/ino.h"

/* Mots-clés dont la combinaison se résume par une « valeur unique » (code + un ou deux paramètres) */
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

/* 0x139f80 : action invalidée (une action absente compte comme invalidée) */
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
 * pas */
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

/* 0x13f660 : touche d'une action redéfinissable (0 si la combinaison n'est pas une touche) */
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
 * fort, puis le ou les paramètres. Les paramètres sont combinés étendus avec leur signe, comme l'original. */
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
 * combinaison d'un autre genre) */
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

/* 0x13f1e0 : rend à chaque mot-clé sa valeur par défaut (le nombre et le tableau sont relus à chaque tour) */
void IPT_fn_vResetIPTValueToDefault(IPT_tdstEntryElement *hEntry)
{
    ubiU32 i;

    for (i = 0; i < hEntry->ulNumberOfKeyWordElement; i++) {
        IPT_tdstKeyWordElement *p_stKeyWord = &hEntry->d_stKeyWordElementArray[i];
        p_stKeyWord->uParam = p_stKeyWord->uParamDefault;   /* union entière (pointeur compris en 64 bits) */
    }
}

/* 0x139f10 : valeur analogique de l'action (0 pour une action absente) */
MTH_tdxReal IPT_fn_xGetAnalogicValue(IPT_tdstEntryElement *hEntry)
{
    if (hEntry == NULL)
        return 0.0f;
    return hEntry->xAnalogicValue;
}

/* ==== Évaluation des mots-clés de manette et d'action, noms des touches, recherche et redéfinition des
 * actions, activation des actions. Évaluation d'un mot-clé : la fonction reçoit le mot-clé (code), lit ses
 * paramètres dans les éléments suivants et laisse IPT_g_p_stCurrentKeyWord sur l'élément qui suit son dernier
 * paramètre. */
/* Numéro d'une action dans le tableau des actions dont l'activation est toujours refusée (supposé : actions
 * réservées au menu) */
#define IPT_C_lFirstLockedEntry 5
#define IPT_C_lSecondLockedEntry 6

/* Touche « Échap » (code de clavier DirectInput 1) : annule la redéfinition */
#define IPT_C_swKeyEscape 1

/* Modes de IPT_fn_bChangeIPTValue quand la nouvelle touche est déjà prise par une autre action (supposés) */
#define IPT_C_ucChangeAlways 0      /* accepter sans rien vérifier */
#define IPT_C_ucChangeSwap 1        /* l'autre action reçoit l'ancienne touche */
#define IPT_C_ucChangeIfFree 2      /* refuser */
#define IPT_C_ucChangeUnassign 3    /* l'autre action perd sa touche (255) */
#define IPT_C_swNoKey 255

#define IPT_M_p_stSlotOfPad(lPad) (&IPT_g_stInput.a_stSlot[IPT_C_lFirstPadSlot + (lPad)])

/* ---- Mots-clés d'action : un paramètre, l'action testée */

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

/* ---- Mots-clés de manette : paramètre 1 = manette, paramètre 2 = direction ou bouton */

/* Bouton enfoncé (bPressed) ou relâché à l'instant : comparaison de l'état courant et de la lecture
 * précédente */
static ubiU8 IPT_fn_bJoyButtonEdge(stDevice *p_stDevice, ubiU32 ulMask, ubiU8 bPressed)
{
    ubiU8 bNow = (ulMask & p_stDevice->p_stState->ulButtons) == ulMask;

    if (bNow != bPressed)
        return 0;
    return ((ulMask & INO_fn_ulJoyPreviousButtons(p_stDevice, 1)) == ulMask) != bPressed;
}

/* Directions et boutons 12 à 43 */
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

/* Boutons 44 à 75 seulement */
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

/* 0x139d60 : un bouton d'une manette au moins (emplacements 2 à 18) vient d'être enfoncé */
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

/* ---- Clavier et noms des touches */

/* Touche enfoncée à la lecture courante et relâchée à la précédente */
static ubiU8 IPT_fn_bKeyJustPressed(INO_tdstKeyboardState *p_stKeyboard, ubiS32 lBuffer, ubiS32 lKey)
{
    return p_stKeyboard->a2_256_ucKeys[lBuffer][lKey] != 0 && p_stKeyboard->a2_256_ucKeys[1 - lBuffer][lKey] == 0;
}

/* Nom d'une touche dans la table des noms (NULL si elle n'y est pas) */
static IPT_tdstKeyName *IPT_fn_p_stFindKeyName(IPT_tdstKeyName *d_stNames, ubiU16 uwKey)
{
    IPT_tdstKeyName *p_stName = d_stNames;

    while (p_stName->uwKey != IPT_C_uwEndOfKeyNames && p_stName->uwKey != uwKey)
        p_stName++;
    return p_stName->uwKey == IPT_C_uwEndOfKeyNames ? NULL : p_stName;
}

/* 0x139e40 : une touche de la liste, qui a un nom, vient d'être enfoncée */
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

/* 0x13f060 : nom de la touche d'une action « touche » ou « touche avec modificateur » (NULL sinon) */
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

/* 0x1417a0 : touche QWERTY correspondant à une touche AZERTY (inchangée si absente de la table) */
ubiS16 IPT_fn_swConvertAZERTYtoQWERTY(ubiS16 swKey)
{
    IPT_tdstKeyConversion *p_stConv = IPT_g_a_stAzertyToQwerty;

    while (p_stConv->swAzerty != -1 && p_stConv->swAzerty != swKey)
        p_stConv++;
    if (p_stConv->swAzerty == -1)
        return swKey;
    return p_stConv->swQwerty;
}

/* ---- Recherche et redéfinition des actions */

/* 0x13f7a0 : dernière action nommée dont la combinaison est « touche swParam2 » (swKeyWord = touche) ou
 * « manette swParam1, bouton swParam2 » (swKeyWord = touche avec modificateur) */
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
 * de hEntry (mots-clés d_stKeyWord) est acceptée */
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
 * la saisie est terminée (nouvelle valeur prise, ou Échap) */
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
        /* nouvelle touche : la première de la liste enfoncée à l'instant, si elle a un nom */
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
        /* nouveau bouton : le premier bouton de la manette (paramètre 1) enfoncé à l'instant */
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

/* ---- Activation des actions */

/* Active une action (les deux actions verrouillées restent inactives) ; son état repart de « désactivée » */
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

/* 0x13fc50 : le nombre d'actions est relu à chaque tour, pas le tableau */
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

/* 0x13fcd0 : le nombre d'actions et le tableau (pour les actions verrouillées) sont relus à chaque tour */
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
IPT_tdstJoyButtonCode IPT_g_a_stJoyButtonCodes[76];   /* données+0x12ff8 */
IPT_tdstKeyToTest IPT_g_a_stKeysToTest[103];   /* données+0x12cc0 */
ubiU32 IPT_g_a_ulJoyButtonMask[IPT_C_lNbJoyButtons] = {0x1u, 0x2u, 0x4u, 0x8u, 0x10u, 0x20u, 0x40u, 0x80u, 0x100u, 0x200u, 0x400u, 0x800u, 0x1000u, 0x2000u, 0x4000u, 0x8000u, 0x10000u, 0x20000u, 0x40000u, 0x80000u, 0x100000u, 0x200000u, 0x400000u, 0x800000u, 0x1000000u, 0x2000000u, 0x4000000u, 0x8000000u, 0x10000000u, 0x20000000u, 0x40000000u, 0x80000000u};   /* données+0x132a8 */
ubiU8 IPT_g_bIsEnabled = 0x1u;   /* données+0x10d48 */
#endif /* R3_NATIVE */
