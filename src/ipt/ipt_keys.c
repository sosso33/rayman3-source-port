/*
 * ipt_keys.c — module IPT (lot jeu) : caractère tapé, recherche d'une action par nom, évaluation des mots-clés
 * composés (non, ou, et, séquence) et d'une action, remise à zéro des entrées.
 * Globales : src/ipt/globals.tsv.
 *
 * EN: ipt_keys.c — IPT module (game batch): typed character, search of an action by name, evaluation of
 * compound
 * keywords (not, or, and, sequence) and of an action, reset of the inputs.
 * Globals: src/ipt/globals.tsv.
 */
#include "ipt.h"
#include "../ino/ino.h"
#include "../platform/r3_port.h"

typedef ubiU8 (*IPT_tdfnKeyWordValid)(IPT_tdstKeyWordElement *p_stKeyWord);

/* Rappel appelé après la remise à zéro des entrées (vue partielle, rôle supposé)
 * EN: Callback called after the inputs are reset (partial view, assumed role) */
typedef struct IPT_tdstResetHook {
    ubiU32 ulUnknown00;
    ubiU32 bInhibited;                        /* +0x04 non nul : pas de rappel (supposé)
                                               * EN: +0x04 non-zero: no callback (assumed) */
    ubiU32 ulUnknown08;
    void (*p_fnCallback)(void);               /* +0x0c */
} IPT_tdstResetHook;

extern IPT_tdstInput IPT_g_stInput;
extern IPT_tdstKeyWordElement *IPT_g_p_stCurrentKeyWord;
extern ubiU8 IPT_g_ucErmModuleId;
extern IPT_tdfnKeyWordValid IPT_g_a_fnKeyWordValid[];
extern IPT_tdstEntryElement *IPT_g_hCurrentEntry;
extern ubiU32 IPT_g_ulSequenceCounter;
extern char *IPT_g_szValidAsciiKeys;
extern IPT_tdstResetHook IPT_g_stResetHook;

#define IPT_C_ulErrUnknownKeyWord 12
#define IPT_C_cEscape 27
#define IPT_C_cReturn 13
#define IPT_C_cBackSpace 8

void Erm_fn_ClearLastError(ubiU32 ulChannel);
void Erm_fn_v_UpdateLastError(ubiU16 uwModuleId, ubiU8 ucChannel, ubiU32 ulErrorNumber, ubiU16 uwSeverity,
                              ubiS32 lDebugLevel, ubiU8 ucTypeOfError, ubiU8 ucMode, char *szMessage);
char IPT_fn_cGetValidAsciiKey(char *szValidKeys);
ubiU8 IPT_fn_ucScanForAnASCIIKey(void);
IPT_tdstEntryElement *IPT_fn_hGetEntryActionHandleForOptions(char *szName);
ubiU8 IPT_fn_bIsKeyWordValid_Not(IPT_tdstKeyWordElement *p_stKeyWord);
ubiU8 IPT_fn_bIsKeyWordValid_Or(IPT_tdstKeyWordElement *p_stKeyWord);
ubiU8 IPT_fn_bIsKeyWordValid_And(IPT_tdstKeyWordElement *p_stKeyWord);
ubiU8 IPT_fn_bIsKeyWordValid_Sequence(IPT_tdstKeyWordElement *p_stKeyWord);
ubiU8 IPT_fn_bIsEntryActionValid(IPT_tdstEntryElement *hEntry);
void IPT_fn_vResetInputEntry(void);

/* Évalue le mot-clé p_stKeyWord par la table des mots-clés (indexée par l'octet de poids faible du code) ;
 * code inconnu : erreur signalée, faux. Rend le registre r3 de la fonction appelée tel quel.
 * EN: Evaluates keyword p_stKeyWord through the keyword table (indexed by the low byte of the code);
 * unknown code: error reported, false. Returns register r3 of the called function as is. */
static ubiU32 IPT_fn_ulEvalKeyWord(IPT_tdstKeyWordElement *p_stKeyWord)
{
    IPT_tdfnKeyWordValid p_fnValid = IPT_g_a_fnKeyWordValid[p_stKeyWord->uParam.swValue & 0xff];

    if (p_fnValid != NULL)
        return p_fnValid(p_stKeyWord);
    Erm_fn_ClearLastError(0);
    Erm_fn_v_UpdateLastError(14, IPT_g_ucErmModuleId, 0, IPT_C_ulErrUnknownKeyWord, -1, 255, 255, NULL);
    return 0;
}

/* Caractère de la dernière touche du clavier | EN: Character of the last keyboard key */
static char IPT_fn_cGetKeyboardAscii(void)
{
    return (char)INO_M_p_stKeyboardState(IPT_g_stInput.a_stSlot[IPT_C_lKeyboardSlot].hDevice)->swAscii;
}

/* 0x13fab0 — caractère tapé s'il fait partie de szValidKeys, 0 sinon
 * EN: typed character if it is part of szValidKeys, 0 otherwise */
char IPT_fn_cGetValidAsciiKey(char *szValidKeys)
{
    char cKey = IPT_fn_cGetKeyboardAscii();

    if (strchr(szValidKeys, cKey) == NULL)
        cKey = 0;
    return cKey;
}

/* 0x13ed30 — caractère tapé : Échap, Entrée et retour arrière toujours, les autres s'ils sont admis
 * EN: typed character: Escape, Enter and Backspace always, the others if they are allowed */
ubiU8 IPT_fn_ucScanForAnASCIIKey(void)
{
    char cKey = IPT_fn_cGetKeyboardAscii();

    if (cKey == IPT_C_cEscape || cKey == IPT_C_cReturn || cKey == IPT_C_cBackSpace)
        return (ubiU8)cKey;
    if (strchr(IPT_g_szValidAsciiKeys, cKey) == NULL)
        cKey = 0;
    return (ubiU8)cKey;
}

/* 0x13fd80 — action d'entrée de nom szName (la dernière trouvée), NULL si aucune
 * EN: input action named szName (the last one found), NULL if none */
IPT_tdstEntryElement *IPT_fn_hGetEntryActionHandleForOptions(char *szName)
{
    IPT_tdstEntryElement *hFound = NULL;
    ubiU32 i;

    for (i = 0; i < IPT_g_stInput.ulNumberOfEntryElement; i++) {
        if (IPT_g_stInput.d_stEntryElementArray[i].p_szEntryName != NULL
            && stricmp(IPT_g_stInput.d_stEntryElementArray[i].p_szEntryName, szName) == 0)
            hFound = &IPT_g_stInput.d_stEntryElementArray[i];
    }
    return hFound;
}

/* 0x13e110 — non : le mot-clé suivant est faux | EN: not: the next keyword is false */
ubiU8 IPT_fn_bIsKeyWordValid_Not(IPT_tdstKeyWordElement *p_stKeyWord)
{
    ubiU32 ulResult;

    IPT_g_p_stCurrentKeyWord = p_stKeyWord + 1;
    ulResult = IPT_fn_ulEvalKeyWord(p_stKeyWord + 1);
    return (ubiU8)ulResult == 0;
}

/* 0x13e200 — ou des deux mots-clés suivants (tous deux évalués)
 * EN: or of the two following keywords (both evaluated) */
ubiU8 IPT_fn_bIsKeyWordValid_Or(IPT_tdstKeyWordElement *p_stKeyWord)
{
    ubiU32 ulFirst, ulSecond;

    IPT_g_p_stCurrentKeyWord = p_stKeyWord + 1;
    ulFirst = IPT_fn_ulEvalKeyWord(p_stKeyWord + 1);
    ulSecond = IPT_fn_ulEvalKeyWord(IPT_g_p_stCurrentKeyWord);
    return (((ubiU8)ulFirst == 1) | ((ubiU8)ulSecond == 1)) != 0;
}

/* 0x13e380 — et des deux mots-clés suivants (tous deux évalués)
 * EN: and of the two following keywords (both evaluated) */
ubiU8 IPT_fn_bIsKeyWordValid_And(IPT_tdstKeyWordElement *p_stKeyWord)
{
    ubiU32 ulFirst, ulSecond;

    IPT_g_p_stCurrentKeyWord = p_stKeyWord + 1;
    ulFirst = IPT_fn_ulEvalKeyWord(p_stKeyWord + 1);
    ulSecond = IPT_fn_ulEvalKeyWord(IPT_g_p_stCurrentKeyWord);
    return (((ubiU8)ulFirst == 1) & ((ubiU8)ulSecond == 1)) != 0;
}

/* 0x13b8d0 — séquence : les N mots-clés suivants (N : paramètre 1) tant qu'ils sont vrais
 * EN: sequence: the following N keywords (N: parameter 1) as long as they are true */
ubiU8 IPT_fn_bIsKeyWordValid_Sequence(IPT_tdstKeyWordElement *p_stKeyWord)
{
    ubiU8 bValid = 1;
    ubiU32 i = 0;
    ubiU32 ulResult;

    IPT_g_p_stCurrentKeyWord = p_stKeyWord + 2;
    IPT_g_ulSequenceCounter = 0;
    while (bValid && i < p_stKeyWord[1].uParam.ulBits) {
        ulResult = IPT_fn_ulEvalKeyWord(IPT_g_p_stCurrentKeyWord);
        i++;
        bValid &= ((ubiU8)ulResult == 1);
    }
    return bValid;
}

/* 0x13e500 — évalue la condition d'une action (valeur analogique remise à 0)
 * EN: evaluates the condition of an action (analog value reset to 0) */
ubiU8 IPT_fn_bIsEntryActionValid(IPT_tdstEntryElement *hEntry)
{
    IPT_g_hCurrentEntry = hEntry;
    hEntry->xAnalogicValue = 0.0f;
    IPT_g_p_stCurrentKeyWord = hEntry->d_stKeyWordElementArray;
    if (hEntry->d_stKeyWordElementArray == NULL)
        return 0;
    return (ubiU8)IPT_fn_ulEvalKeyWord(hEntry->d_stKeyWordElementArray);
}

/* 0x13fe90 — toutes les actions désactivées, axes et forces des manettes à zéro
 * EN: all actions deactivated, gamepad axes and forces at zero */
void IPT_fn_vResetInputEntry(void)
{
    IPT_tdstDeviceSlot *p_stSlot;
    ubiU32 i;

    for (i = 0; i < IPT_g_stInput.ulNumberOfEntryElement; i++) {
        IPT_g_stInput.d_stEntryElementArray[i].lState = IPT_C_lStateDesactivated;
        IPT_g_stInput.d_stEntryElementArray[i].xAnalogicValue = 0.0f;
    }
    for (i = 0; i < IPT_C_lNbDeviceSlots; i++) {
        p_stSlot = &IPT_g_stInput.a_stSlot[i];
        p_stSlot->swHAxis = 0;
        p_stSlot->swVAxis = 0;
        p_stSlot->xAnalogForce = 0.0f;
        p_stSlot->xRotationAngle = 0.0f;
        p_stSlot->xTrueAnalogForce = 0.0f;
        p_stSlot->lSector = 0;
    }
    if (IPT_g_stResetHook.bInhibited == 0)
        IPT_g_stResetHook.p_fnCallback();
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
extern char r3n_IPT_fn_bIsKeyWordValid_ActionInvalidated[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_ActionInvalidated"));
extern char r3n_IPT_fn_bIsKeyWordValid_ActionJustInvalidated[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_ActionJustInvalidated"));
extern char r3n_IPT_fn_bIsKeyWordValid_ActionJustValidated[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_ActionJustValidated"));
extern char r3n_IPT_fn_bIsKeyWordValid_ActionValidated[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_ActionValidated"));
extern char r3n_IPT_fn_bIsKeyWordValid_And[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_And"));
extern char r3n_IPT_fn_bIsKeyWordValid_JoystickAngularValue[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_JoystickAngularValue"));
extern char r3n_IPT_fn_bIsKeyWordValid_JoystickAxeValue[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_JoystickAxeValue"));
extern char r3n_IPT_fn_bIsKeyWordValid_JoystickCorrectedNormValue[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_JoystickCorrectedNormValue"));
extern char r3n_IPT_fn_bIsKeyWordValid_JoystickJustPressed[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_JoystickJustPressed"));
extern char r3n_IPT_fn_bIsKeyWordValid_JoystickJustReleased[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_JoystickJustReleased"));
extern char r3n_IPT_fn_bIsKeyWordValid_JoystickOrPadJustPressed[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_JoystickOrPadJustPressed"));
extern char r3n_IPT_fn_bIsKeyWordValid_JoystickOrPadJustReleased[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_JoystickOrPadJustReleased"));
extern char r3n_IPT_fn_bIsKeyWordValid_JoystickOrPadPressed[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_JoystickOrPadPressed"));
extern char r3n_IPT_fn_bIsKeyWordValid_JoystickOrPadReleased[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_JoystickOrPadReleased"));
extern char r3n_IPT_fn_bIsKeyWordValid_JoystickPressed[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_JoystickPressed"));
extern char r3n_IPT_fn_bIsKeyWordValid_JoystickReleased[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_JoystickReleased"));
extern char r3n_IPT_fn_bIsKeyWordValid_JoystickTrueNormValue[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_JoystickTrueNormValue"));
extern char r3n_IPT_fn_bIsKeyWordValid_KeyJustPressed[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_KeyJustPressed"));
extern char r3n_IPT_fn_bIsKeyWordValid_KeyJustReleased[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_KeyJustReleased"));
extern char r3n_IPT_fn_bIsKeyWordValid_KeyPressed[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_KeyPressed"));
extern char r3n_IPT_fn_bIsKeyWordValid_KeyReleased[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_KeyReleased"));
extern char r3n_IPT_fn_bIsKeyWordValid_MouseAxePosition[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_MouseAxePosition"));
extern char r3n_IPT_fn_bIsKeyWordValid_MouseAxeValue[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_MouseAxeValue"));
extern char r3n_IPT_fn_bIsKeyWordValid_MouseJustPressed[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_MouseJustPressed"));
extern char r3n_IPT_fn_bIsKeyWordValid_MouseJustReleased[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_MouseJustReleased"));
extern char r3n_IPT_fn_bIsKeyWordValid_MousePressed[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_MousePressed"));
extern char r3n_IPT_fn_bIsKeyWordValid_Not[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_Not"));
extern char r3n_IPT_fn_bIsKeyWordValid_Or[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_Or"));
extern char r3n_IPT_fn_bIsKeyWordValid_PadPressed[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_PadPressed"));
extern char r3n_IPT_fn_bIsKeyWordValid_PadReleased[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_PadReleased"));
extern char r3n_IPT_fn_bIsKeyWordValid_Sequence[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_Sequence"));
extern char r3n_IPT_fn_bIsKeyWordValid_SequenceKey[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_SequenceKey"));
extern char r3n_IPT_fn_bIsKeyWordValid_SequenceKeyEnd[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_SequenceKeyEnd"));
extern char r3n_IPT_fn_bIsKeyWordValid_SequencePad[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_SequencePad"));
extern char r3n_IPT_fn_bIsKeyWordValid_SequencePadEnd[] __asm__(R3_ASM_NAME("IPT_fn_bIsKeyWordValid_SequencePadEnd"));
extern char r3n_IPT_fn_vResetInputEntry[] __asm__(R3_ASM_NAME("IPT_fn_vResetInputEntry"));
IPT_tdfnKeyWordValid IPT_g_a_fnKeyWordValid[46] = {0, (void *)r3n_IPT_fn_bIsKeyWordValid_And, (void *)r3n_IPT_fn_bIsKeyWordValid_Or, (void *)r3n_IPT_fn_bIsKeyWordValid_Not, (void *)r3n_IPT_fn_bIsKeyWordValid_KeyJustPressed, (void *)r3n_IPT_fn_bIsKeyWordValid_KeyJustReleased, (void *)r3n_IPT_fn_bIsKeyWordValid_KeyPressed, (void *)r3n_IPT_fn_bIsKeyWordValid_KeyReleased, (void *)r3n_IPT_fn_bIsKeyWordValid_ActionJustValidated, (void *)r3n_IPT_fn_bIsKeyWordValid_ActionJustInvalidated, (void *)r3n_IPT_fn_bIsKeyWordValid_ActionValidated, (void *)r3n_IPT_fn_bIsKeyWordValid_ActionInvalidated, (void *)r3n_IPT_fn_bIsKeyWordValid_JoystickOrPadJustPressed /* IPT_fn_bIsKeyWordValid_PadJustPressed : même code */, (void *)r3n_IPT_fn_bIsKeyWordValid_JoystickOrPadJustReleased /* IPT_fn_bIsKeyWordValid_PadJustReleased : même code */, (void *)r3n_IPT_fn_bIsKeyWordValid_PadPressed, (void *)r3n_IPT_fn_bIsKeyWordValid_PadReleased, (void *)r3n_IPT_fn_bIsKeyWordValid_JoystickAxeValue, (void *)r3n_IPT_fn_bIsKeyWordValid_JoystickAngularValue, (void *)r3n_IPT_fn_bIsKeyWordValid_JoystickTrueNormValue, (void *)r3n_IPT_fn_bIsKeyWordValid_JoystickCorrectedNormValue, (void *)r3n_IPT_fn_bIsKeyWordValid_JoystickJustPressed, (void *)r3n_IPT_fn_bIsKeyWordValid_JoystickJustReleased, (void *)r3n_IPT_fn_bIsKeyWordValid_JoystickPressed, (void *)r3n_IPT_fn_bIsKeyWordValid_JoystickReleased, (void *)r3n_IPT_fn_bIsKeyWordValid_JoystickOrPadJustPressed, (void *)r3n_IPT_fn_bIsKeyWordValid_JoystickOrPadJustReleased, (void *)r3n_IPT_fn_bIsKeyWordValid_JoystickOrPadPressed, (void *)r3n_IPT_fn_bIsKeyWordValid_JoystickOrPadReleased, (void *)r3n_IPT_fn_bIsKeyWordValid_MouseAxeValue, (void *)r3n_IPT_fn_bIsKeyWordValid_MouseAxePosition, (void *)r3n_IPT_fn_bIsKeyWordValid_MouseJustPressed, (void *)r3n_IPT_fn_bIsKeyWordValid_MouseJustReleased, (void *)r3n_IPT_fn_bIsKeyWordValid_MousePressed, (void *)r3n_IPT_fn_bIsKeyWordValid_Sequence, (void *)r3n_IPT_fn_bIsKeyWordValid_SequenceKey, (void *)r3n_IPT_fn_bIsKeyWordValid_SequenceKeyEnd, (void *)r3n_IPT_fn_bIsKeyWordValid_SequencePad, (void *)r3n_IPT_fn_bIsKeyWordValid_SequencePadEnd, (void *)0xffffffffu /* mot non relogé */, (void *)0xffffffffu /* mot non relogé */, (void *)0xffffffffu /* mot non relogé */, (void *)0xffff0000u /* mot non relogé */, (void *)0x1u /* mot non relogé */, (void *)"ubiU32" /* chaîne de la section de code, code+0x29e5e5 */, (void *)0x5u /* mot non relogé */};   /* données+0x13328 */
IPT_tdstEntryElement *IPT_g_hCurrentEntry;   /* données+0x1eedc4 */
IPT_tdstKeyWordElement *IPT_g_p_stCurrentKeyWord;   /* données+0x1eedc0 */
IPT_tdstInput IPT_g_stInput;   /* données+0x2770b0 */
IPT_tdstResetHook IPT_g_stResetHook = {0xd4f70933u, 0x4u, 0x84u, (void *)r3n_IPT_fn_vResetInputEntry};   /* données+0x10d4c */
char *IPT_g_szValidAsciiKeys = (void *)"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz" /* chaîne de la section de code, code+0x29b260 */;   /* données+0x10dd0 */
ubiU8 IPT_g_ucErmModuleId = 0xffu;   /* données+0x133ca */
ubiU32 IPT_g_ulSequenceCounter;   /* données+0x1eedbc */
#endif /* R3_NATIVE */
