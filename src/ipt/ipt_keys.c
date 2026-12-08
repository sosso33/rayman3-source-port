/*
 * ipt_keys.c — module IPT (lot jeu) : caractère tapé, recherche d'une action par nom, évaluation des mots-clés
 * composés (non, ou, et, séquence) et d'une action, remise à zéro des entrées.
 * Globales : src/ipt/globals.tsv.
 */
#include "ipt.h"
#include "../ino/ino.h"
#include "../platform/r3_port.h"

typedef ubiU8 (*IPT_tdfnKeyWordValid)(IPT_tdstKeyWordElement *p_stKeyWord);

/* Rappel appelé après la remise à zéro des entrées (vue partielle, rôle supposé) */
typedef struct IPT_tdstResetHook {
    ubiU32 ulUnknown00;
    ubiU32 bInhibited;                        /* +0x04 non nul : pas de rappel (supposé) */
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
 * code inconnu : erreur signalée, faux. Rend le registre r3 de la fonction appelée tel quel. */
static ubiU32 IPT_fn_ulEvalKeyWord(IPT_tdstKeyWordElement *p_stKeyWord)
{
    IPT_tdfnKeyWordValid p_fnValid = IPT_g_a_fnKeyWordValid[p_stKeyWord->uParam.swValue & 0xff];

    if (p_fnValid != NULL)
        return p_fnValid(p_stKeyWord);
    Erm_fn_ClearLastError(0);
    Erm_fn_v_UpdateLastError(14, IPT_g_ucErmModuleId, 0, IPT_C_ulErrUnknownKeyWord, -1, 255, 255, NULL);
    return 0;
}

/* Caractère de la dernière touche du clavier */
static char IPT_fn_cGetKeyboardAscii(void)
{
    return (char)INO_M_p_stKeyboardState(IPT_g_stInput.a_stSlot[IPT_C_lKeyboardSlot].hDevice)->swAscii;
}

/* 0x13fab0 — caractère tapé s'il fait partie de szValidKeys, 0 sinon */
char IPT_fn_cGetValidAsciiKey(char *szValidKeys)
{
    char cKey = IPT_fn_cGetKeyboardAscii();

    if (strchr(szValidKeys, cKey) == NULL)
        cKey = 0;
    return cKey;
}

/* 0x13ed30 — caractère tapé : Échap, Entrée et retour arrière toujours, les autres s'ils sont admis */
ubiU8 IPT_fn_ucScanForAnASCIIKey(void)
{
    char cKey = IPT_fn_cGetKeyboardAscii();

    if (cKey == IPT_C_cEscape || cKey == IPT_C_cReturn || cKey == IPT_C_cBackSpace)
        return (ubiU8)cKey;
    if (strchr(IPT_g_szValidAsciiKeys, cKey) == NULL)
        cKey = 0;
    return (ubiU8)cKey;
}

/* 0x13fd80 — action d'entrée de nom szName (la dernière trouvée), NULL si aucune */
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

/* 0x13e110 — non : le mot-clé suivant est faux */
ubiU8 IPT_fn_bIsKeyWordValid_Not(IPT_tdstKeyWordElement *p_stKeyWord)
{
    ubiU32 ulResult;

    IPT_g_p_stCurrentKeyWord = p_stKeyWord + 1;
    ulResult = IPT_fn_ulEvalKeyWord(p_stKeyWord + 1);
    return (ubiU8)ulResult == 0;
}

/* 0x13e200 — ou des deux mots-clés suivants (tous deux évalués) */
ubiU8 IPT_fn_bIsKeyWordValid_Or(IPT_tdstKeyWordElement *p_stKeyWord)
{
    ubiU32 ulFirst, ulSecond;

    IPT_g_p_stCurrentKeyWord = p_stKeyWord + 1;
    ulFirst = IPT_fn_ulEvalKeyWord(p_stKeyWord + 1);
    ulSecond = IPT_fn_ulEvalKeyWord(IPT_g_p_stCurrentKeyWord);
    return (((ubiU8)ulFirst == 1) | ((ubiU8)ulSecond == 1)) != 0;
}

/* 0x13e380 — et des deux mots-clés suivants (tous deux évalués) */
ubiU8 IPT_fn_bIsKeyWordValid_And(IPT_tdstKeyWordElement *p_stKeyWord)
{
    ubiU32 ulFirst, ulSecond;

    IPT_g_p_stCurrentKeyWord = p_stKeyWord + 1;
    ulFirst = IPT_fn_ulEvalKeyWord(p_stKeyWord + 1);
    ulSecond = IPT_fn_ulEvalKeyWord(IPT_g_p_stCurrentKeyWord);
    return (((ubiU8)ulFirst == 1) & ((ubiU8)ulSecond == 1)) != 0;
}

/* 0x13b8d0 — séquence : les N mots-clés suivants (N : paramètre 1) tant qu'ils sont vrais */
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

/* 0x13e500 — évalue la condition d'une action (valeur analogique remise à 0) */
ubiU8 IPT_fn_bIsEntryActionValid(IPT_tdstEntryElement *hEntry)
{
    IPT_g_hCurrentEntry = hEntry;
    hEntry->xAnalogicValue = 0.0f;
    IPT_g_p_stCurrentKeyWord = hEntry->d_stKeyWordElementArray;
    if (hEntry->d_stKeyWordElementArray == NULL)
        return 0;
    return (ubiU8)IPT_fn_ulEvalKeyWord(hEntry->d_stKeyWordElementArray);
}

/* 0x13fe90 — toutes les actions désactivées, axes et forces des manettes à zéro */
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
