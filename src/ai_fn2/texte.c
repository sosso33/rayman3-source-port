/*
 * texte.c — fonctions et procédures de l'IA sur les textes : conversion en entier, comparaison, nombre de
 * lignes, recherche sans casse ; trace de mise au point.
 * EN: texte.c — AI functions and procedures on texts: conversion to integer, comparison, number of lines,
 * case-insensitive search; debugging trace.
 */
#include "ai_fn2.h"
#include "../platform/r3_port.h"
#include "../ai_interp/msl_locale.h"

#define AI_C_eFuncTextNbLines 122             /* nombre de lignes d'un texte (supposé)
                                               * EN: number of lines of a text (assumed) */
#define AI_C_eFuncTextCompare 240             /* comparaison de deux textes sans casse
                                               * EN: case-insensitive comparison of two texts */
#define AI_C_uwErmBadId 40                    /* erreur de l'IA : identifiant inattendu (supposé)
                                               * EN: AI error: unexpected identifier (assumed) */
#define AI_C_szTextLineBreak "\\l"            /* saut de ligne dans les textes du jeu
                                               * EN: line break in the game's texts */

extern ubiS32 AI_g_bTraceOn;

/* 0x40670 — fonction : entier écrit dans un texte (atoi) | EN: function: integer written in a text (atoi) */
tdstNodeInterpret *fn_p_stTextToInt(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stText;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stText);
    p_stParam->uParam.lValue = atoi(fn_szGetStringFromTextOrStringParam(&stText));
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode;
}

/* 0x44760 — fonction 240 : comparaison sans casse de deux textes (résultat de stricmp ; 0 pour un autre
 * identifiant, arguments non évalués)
 * EN: function 240: case-insensitive comparison of two texts (result of stricmp; 0 for another identifier,
 * arguments not evaluated) */
tdstNodeInterpret *fn_p_stTextComparison(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                         tdstGetSetParam *p_stParam)
{
    ubiS32 lResult = 0;
    char *szA;

    if (p_stNode[-1].lParam == AI_C_eFuncTextCompare) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        szA = fn_szGetStringFromTextOrStringParam(p_stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lResult = stricmp(szA, fn_szGetStringFromTextOrStringParam(p_stParam));
    }
    p_stParam->uParam.lValue = lResult;
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode;
}

/* 0x39880 — fonction 122 : nombre de lignes d'un texte (sauts « \l » + 1) ; rien pour un autre identifiant
 * EN: function 122: number of lines of a text ("\l" breaks + 1); nothing for another identifier */
tdstNodeInterpret *fn_p_st_TXT_Function(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                        tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stText;
    char *szText, *p_cCursor;
    ubiS32 lNbBreaks = 0;

    if (p_stNode[-1].lParam != AI_C_eFuncTextNbLines)
        return p_stNode;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stText);
    szText = fn_szGetStringFromTextOrStringParam(&stText);
    p_cCursor = szText;
    while (p_cCursor != NULL) {
        p_cCursor = strstr(p_cCursor, AI_C_szTextLineBreak);
        if (p_cCursor == NULL)
            break;
        lNbBreaks++;
        p_cCursor += strlen(AI_C_szTextLineBreak);
        if ((ubiU32)(p_cCursor - szText) >= strlen(szText))
            p_cCursor = NULL;
    }
    p_stParam->uParam.lValue = lNbBreaks + 1;
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode;
}

/* 0x172430 — recherche de szSearched dans szString sans tenir compte de la casse. Version simple de l'original :
 * après un échec la comparaison reprend au caractère suivant sans revenir en arrière, et le résultat vaut
 * szString si la correspondance commence au premier caractère. NULL si rien n'est trouvé.
 * EN: case-insensitive search for szSearched in szString. Simple version of the original: after a failure the
 * comparison resumes at the next character without going back, and the result is szString if the match
 * starts at the first character. NULL if nothing is found. */
char *stristr(const char *szString, const char *szSearched)
{
    const MSL_tdstCtypeComponent *p_stCtype = MSL_g_p_stCurrentLocale->p_stCtypeComponent;
    const char *p_cString = szString, *p_cSearched = szSearched;
    const char *p_cFound = szString;
    int iA, iB;

    while (*p_cString != 0 && *p_cSearched != 0) {
        iB = MSL_M_iToLower(p_stCtype, (ubiS8)*p_cSearched);
        iA = MSL_M_iToLower(p_stCtype, (ubiS8)*p_cString);
        if (iA == iB) {
            if (p_cFound == NULL)
                p_cFound = p_cString;
            p_cSearched++;
        } else {
            p_cSearched = szSearched;
            p_cFound = NULL;
        }
        p_cString++;
    }
    return *p_cSearched == 0 ? (char *)p_cFound : NULL;
}

/* 0x66120 — procédure de trace : affiche la valeur entière (ou réelle tronquée) si la trace est active
 * EN: trace procedure: displays the integer value (or truncated float) if the trace is active */
tdstNodeInterpret *fn_p_stTraceProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stValue;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stValue);
    if (AI_g_bTraceOn != 0)
        printf("trace %d\n", stValue.eType == AI_C_eGetSetTypeReal ? R3_FloatToS32(stValue.uParam.xValue)
                                                                 : stValue.uParam.lValue);
    return p_stNode;
}

/* 0x661f0 — procédure vide : sans effet, rend le nœud tel quel (aucun argument lu)
 * EN: empty procedure: no effect, returns the node as is (no argument read) */
tdstNodeInterpret *fn_p_stNoneProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    (void)hSO;
    return p_stNode;
}

#define AI_C_eProcChangeCaractere 533         /* change une lettre d'un texte affiché
                                               * EN: changes one letter of a displayed text */
#define AI_C_cTextFormatStart '/'             /* codes de mise en forme en tête de texte : « /…: »
                                               * EN: formatting codes at the start of a text: "/…:" */
#define AI_C_cTextFormatEnd ':'


void TFMT_vChangeLetter(HIE_tdstSuperObject *hSO, ubiU8 ucIndex, ubiU8 ucLetter);

/* Valeur entière d'un argument (réel tronqué) | EN: Integer value of an argument (float truncated) */
static ubiS32 fn_lParamToInt(tdstGetSetParam *p_stParam)
{
    return p_stParam->eType == AI_C_eGetSetTypeReal ? R3_FloatToS32(p_stParam->uParam.xValue)
                                                     : p_stParam->uParam.lValue;
}

/* 0x64e80 — procédure : écrit un entier (réel tronqué) en décimal dans un texte
 * EN: procedure: writes an integer (truncated float) in decimal into a text */
tdstNodeInterpret *fn_p_stIntToText(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;
    char *szText;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    szText = fn_szGetStringFromTextOrStringParam(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    itoa(fn_lParamToInt(&stParam), szText, 10);
    return p_stNode;
}

/* 0x64d10 — procédure : écrit un réel dans un texte avec n décimales (format « %.nf » construit d'abord)
 * EN: procedure: writes a float into a text with n decimals ("%.nf" format built first) */
tdstNodeInterpret *fn_p_stRealToText(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;
    char szFormat[16];
    char *szText;
    MTH_tdxReal xValue;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    szText = fn_szGetStringFromTextOrStringParam(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xValue = stParam.eType == AI_C_eGetSetTypeReal ? stParam.uParam.xValue : (MTH_tdxReal)stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    sprintf(szFormat, "%%.%uf", fn_lParamToInt(&stParam));
    sprintf(szText, szFormat, (double)xValue);
    return p_stNode;
}

/* 0x5ab30 — procédure 533 : remplace la lettre n (comptée après les codes de mise en forme « /…: » du début ; la
 * dernière lettre si n dépasse) d'un texte, et la lettre affichée par le perso
 * EN: procedure 533: replaces letter n (counted after the "/…:" formatting codes at the start; the last letter
 * if n exceeds) of a text, and the letter displayed by the character */
tdstNodeInterpret *fn_p_stCode4ChangeCaractere(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstGetSetParam stParam;
    tdstEngineObject *p_stPerso;
    char *szText;
    ubiU8 ucIndex, ucLetter;
    ubiS32 lLength, lPos;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stPerso = (tdstEngineObject *)stParam.uParam.pValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    szText = fn_szGetStringFromTextOrStringParam(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ucIndex = (ubiU8)stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ucLetter = (ubiU8)stParam.uParam.lValue;
    if (eProcId != AI_C_eProcChangeCaractere || szText == NULL)
        return p_stNode;
    lLength = (ubiS32)strlen(szText);
    lPos = 0;
    while (szText[lPos++] == AI_C_cTextFormatStart) {
        while (szText[lPos++] != AI_C_cTextFormatEnd) {
        }
    }
    lPos = lPos + ucIndex - 1;
    if (lPos > lLength)
        szText[lLength - 1] = (char)ucLetter;
    else
        szText[lPos] = (char)ucLetter;
    TFMT_vChangeLetter(fn_h_StandardGameGetSuperObject(p_stPerso->h_StandardGame), ucIndex, ucLetter);
    return p_stNode;
}

/* ---- Formatage de textes (534 : concaténation ; 535 : date et heure) ----
 * EN: ---- Text formatting (534: concatenation; 535: date and time) ---- */

#define AI_C_eProcConcatTexts 534
#define AI_C_eProcFormatDate 535
#define AI_C_szTextEmpty "\\0"                /* texte « vide » des scripts : rien à concaténer
                                               * EN: "empty" text of the scripts: nothing to concatenate */
#define AI_C_cTextFormatField '%'

/* Champs d'une valeur « date » de l'IA (entier non signé, interprété deux fois : en jours et en millisecondes)
 * EN: Fields of an AI "date" value (unsigned integer, interpreted two ways: in days and in milliseconds) */
typedef struct AI_tdstDateFields {
    ubiU32 ulYear;                            /* valeur / 372 (12 mois de 31) | EN: value / 372 (12 months of 31) */
    ubiU32 ulMonth;                           /* (valeur / 31) % 12 | EN: (value / 31) % 12 */
    ubiU32 ulDay;                             /* valeur % 31 | EN: value % 31 */
    ubiU32 ulHours;                           /* (valeur / 1000) / 3600, sans modulo 24
                                               * EN: (value / 1000) / 3600, without modulo 24 */
    ubiU32 ulMinutes;                         /* ((valeur / 1000) % 3600) / 60 | EN: ((value / 1000) % 3600) / 60 */
    ubiU32 ulSeconds;                         /* (valeur / 1000) % 60 | EN: (value / 1000) % 60 */
    ubiU32 ulMilliseconds;                    /* valeur % 1000 | EN: value % 1000 */
} AI_tdstDateFields;

static void fn_vSplitDate(ubiU32 ulValue, AI_tdstDateFields *p_stFields)
{
    ubiU32 ulSeconds = ulValue / 1000;
    ubiU32 ulDays = ulValue / 31;

    p_stFields->ulYear = ulValue / 372;
    p_stFields->ulMonth = ulDays % 12;
    p_stFields->ulDay = ulValue % 31;
    p_stFields->ulHours = ulSeconds / 3600;
    p_stFields->ulMinutes = (ulSeconds - p_stFields->ulHours * 3600) / 60;
    p_stFields->ulSeconds = ulSeconds % 60;
    p_stFields->ulMilliseconds = ulValue % 1000;
}

static ubiU8 fn_bIsLetter(char cChar, char cLower)
{
    return cChar == cLower || cChar == cLower - ('a' - 'A');
}

/* Écrit ulValue avec szFormat et en recopie lNbChars caractères (à partir de lFirst) sur le champ « %… ».
 * Tampon de 8 octets dans l'original : un nombre plus long y débordait sur l'argument évalué (plus lu ensuite)
 * EN: Writes ulValue with szFormat and copies lNbChars characters of it (from lFirst) onto the "%…" field.
 * 8-byte buffer in the original: a longer number overflowed there onto the evaluated argument (not read
 * afterwards) */
static void fn_vWriteField(char *szField, const char *szFormat, ubiU32 ulValue, ubiS32 lFirst, ubiS32 lNbChars)
{
    char a_cBuffer[16];
    ubiS32 i;

    sprintf(a_cBuffer, szFormat, ulValue);
    for (i = 0; i < lNbChars; i++)
        szField[i] = a_cBuffer[lFirst + i];
}

/* Remplace sur place les champs « %… » d'un texte : %yyy (année sur 4 chiffres, suivi de 3 lettres y),
 * %y (année sur 2 chiffres), %n (mois), %d (jour), %h, %m, %s, %ii (millisecondes sur 3 chiffres), %i (sur 2).
 * Les chiffres écrasent le « % » et les lettres du champ.
 * EN: Replaces in place the "%…" fields of a text: %yyy (4-digit year, followed by 3 letters y), %y (2-digit
 * year), %n (month), %d (day), %h, %m, %s, %ii (milliseconds on 3 digits), %i (on 2).
 * The digits overwrite the "%" and the letters of the field. */
static void fn_vFormatDateText(char *szText, const AI_tdstDateFields *p_stFields)
{
    char cField;

    for (; *szText != '\0'; szText++) {
        if (*szText != AI_C_cTextFormatField)
            continue;
        if (fn_bIsLetter(szText[1], 'y') && fn_bIsLetter(szText[2], 'y') && fn_bIsLetter(szText[3], 'y'))
            fn_vWriteField(szText, "%04d", p_stFields->ulYear, 0, 4);
        cField = szText[1];                   /* relu : le champ précédent a pu l'écraser
                                               * EN: re-read: the previous field may have overwritten it */
        if (fn_bIsLetter(cField, 'y'))
            fn_vWriteField(szText, "%04d", p_stFields->ulYear, 2, 2);
        else if (fn_bIsLetter(cField, 'n'))
            fn_vWriteField(szText, "%02d", p_stFields->ulMonth, 0, 2);
        else if (fn_bIsLetter(cField, 'd'))
            fn_vWriteField(szText, "%02d", p_stFields->ulDay, 0, 2);
        else if (fn_bIsLetter(cField, 'h'))
            fn_vWriteField(szText, "%02d", p_stFields->ulHours, 0, 2);
        else if (fn_bIsLetter(cField, 'm'))
            fn_vWriteField(szText, "%02d", p_stFields->ulMinutes, 0, 2);
        else if (fn_bIsLetter(cField, 's'))
            fn_vWriteField(szText, "%02d", p_stFields->ulSeconds, 0, 2);
        else if (fn_bIsLetter(cField, 'i') && fn_bIsLetter(szText[2], 'i'))
            fn_vWriteField(szText, "%03d", p_stFields->ulMilliseconds, 0, 3);
        else if (fn_bIsLetter(cField, 'i'))
            fn_vWriteField(szText, "%02d", p_stFields->ulMilliseconds, 0, 2);
    }
}

/* 0x5acb0 — formatage de textes : 534 : texte 3 = texte 1 + texte 2 (sauf si le texte 2 est « \0 ») ;
 * 535 : texte 3 = texte 1 dont les champs « %… » reçoivent la date de l'argument 2
 * EN: text formatting: 534: text 3 = text 1 + text 2 (unless text 2 is "\0"); 535: text 3 = text 1 whose "%…"
 * fields receive the date of argument 2 */
tdstNodeInterpret *fn_p_stCode4FormateTexte(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    AI_tdstDateFields stFields;
    char a_cBuffer[272];                      /* place disponible dans la pile de l'original
                                               * EN: room available in the original's stack */
    char *szFirst, *szSecond, *szDst;
    ubiU32 ulDate;

    switch (p_stNode[-1].lParam) {
    case AI_C_eProcConcatTexts:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        szFirst = fn_szGetStringFromTextOrStringParam(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        szSecond = fn_szGetStringFromTextOrStringParam(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        szDst = fn_szGetStringFromTextOrStringParam(&stParam);
        strcpy(a_cBuffer, szFirst);
        if (strcmpi(szSecond, AI_C_szTextEmpty) != 0)
            strcat(a_cBuffer, szSecond);
        strcpy(szDst, a_cBuffer);
        break;
    case AI_C_eProcFormatDate:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        szFirst = fn_szGetStringFromTextOrStringParam(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ulDate = (ubiU32)stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        szDst = fn_szGetStringFromTextOrStringParam(&stParam);
        strcpy(szDst, szFirst);
        fn_vSplitDate(ulDate, &stFields);
        fn_vFormatDateText(szDst, &stFields);
        break;
    }
    return p_stNode;
}

#define AI_C_eProcShellExecute 397

/* 0x5ba70 — procédure 397 : ouvre un document ou lance un programme (ShellExecute)
 * EN: procedure 397: opens a document or launches a program (ShellExecute) */
tdstNodeInterpret *fn_p_stShellExecuteProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;

    if (p_stNode[-1].lParam != AI_C_eProcShellExecute) {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmBadId, NULL);
        return p_stNode;
    }
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ShellExecuteA(NULL, NULL, fn_szGetStringFromTextOrStringParam(&stParam), NULL, NULL, 0);
    return p_stNode;
}

/* ---- Édition de chaînes, texte formaté ---- | EN: ---- String editing, formatted text ---- */

#define AI_C_eProcStringInsertChar 266        /* insère un caractère à une position
                                               * EN: inserts a character at a position */
#define AI_C_eProcStringReplaceChar 267       /* remplace le caractère d'une position
                                               * EN: replaces the character of a position */
#define AI_C_eProcStringDeleteChar 268        /* supprime le caractère d'une position
                                               * EN: removes the character of a position */
#define AI_C_eProcSetLanguage 269             /* langue courante, écrite dans le fichier ini
                                               * EN: current language, written into the ini file */
#define AI_C_eProcTextFormat1 264             /* texte formaté à un argument | EN: formatted text with one argument */
#define AI_C_eProcTextFormat2 265             /* à deux arguments | EN: with two arguments */
#define AI_C_lTextFormatBufferSize 200
#define AI_C_lTextFormatNumberSize 24

void GAM_fn_vWriteStringInUbiIniFile(char *szSection, char *szKey, char *szValue);

/* Copie de lSize octets qui se recouvrent peut-être, telle que CodeWarrior la développe : 1, 2, 4 ou 8 octets d'un
 * coup (lecture puis écriture), sinon BlockMoveData
 * EN: Copy of lSize bytes that may overlap, as CodeWarrior expands it: 1, 2, 4 or 8 bytes in one go (read
 * then write), otherwise BlockMoveData */
static inline void AI_fn_vMoveBySize(void *p_vDst, const void *p_vSrc, ubiS32 lSize)
{
    switch (lSize) {
    case 1:
        *(ubiU8 *)p_vDst = *(const ubiU8 *)p_vSrc;
        break;
    case 2:
        *(ubiU16 *)p_vDst = *(const ubiU16 *)p_vSrc;
        break;
    case 4:
        *(ubiU32 *)p_vDst = *(const ubiU32 *)p_vSrc;
        break;
    case 8:
        *(unsigned long long *)p_vDst = *(const unsigned long long *)p_vSrc;
        break;
    default:
        R3_MemMove(p_vDst, p_vSrc, (unsigned long)lSize);
        break;
    }
}

/* 0x64f70 — édition d'une chaîne (argument 1) : insertion (266), remplacement (267) ou suppression (268) du
 * caractère à la position donnée (argument 2) ; 269 : choix de la langue (argument 1), mémorisée dans le
 * fichier ini
 * EN: editing a string (argument 1): insertion (266), replacement (267) or removal (268) of the character at
 * the given position (argument 2); 269: choice of the language (argument 1), stored in the ini file */
tdstNodeInterpret *fn_p_stStringProc(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstGetSetParam stArg = {0};          /* non initialisé dans l'original (voir fn_p_stCode4LitCentreZDx)
                                           * EN: uninitialized in the original (see fn_p_stCode4LitCentreZDx) */
    char *szString = NULL;
    char *p_cChar;
    ubiS16 wLength = 0;
    ubiS16 wPosition;
    ubiS16 wChar;
    ubiU8 ucLanguage;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    if (eProcId != AI_C_eProcSetLanguage) {
        szString = fn_szGetStringFromTextOrStringParam(&stArg);
        if (szString != NULL)
            wLength = (ubiS16)strlen(szString);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    }
    wPosition = (ubiS16)stArg.uParam.lValue;
    switch (eProcId) {
    case AI_C_eProcStringInsertChar:
    case AI_C_eProcStringReplaceChar:
        if (wPosition < 0 || wPosition > wLength)
            break;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        p_cChar = szString + wPosition;
        wChar = (ubiS16)stArg.uParam.lValue;
        if (eProcId == AI_C_eProcStringInsertChar)
            AI_fn_vMoveBySize(p_cChar + 1, p_cChar, wLength - wPosition + 1);
        *p_cChar = (char)wChar;
        break;
    case AI_C_eProcStringDeleteChar:
        if (wPosition < 0 || !(wPosition < wLength))
            break;
        p_cChar = szString + wPosition;
        AI_fn_vMoveBySize(p_cChar, p_cChar + 1, wLength - wPosition);
        break;
    case AI_C_eProcSetLanguage:
        ucLanguage = (ubiU8)wPosition;
        GAM_g_stEngineStructure.ucCurrentLanguage = (ubiU8)wPosition;
        GAM_fn_vWriteStringInUbiIniFile("Rayman3", "Language",
                                        (char *)&GAM_g_stEngineStructure.d_stLanguages[ucLanguage]);
        break;
    }
    return p_stNode;
}

/* 0x651e0 — texte formaté : la chaîne de format (argument 2) reçoit à chaque « % » (suivi d'un caractère sauté)
 * la valeur d'un argument suivant (entier « %d », réel « %.3f », chaîne ou texte) ; 264 : un argument, 265 :
 * deux ; le résultat est recopié dans la chaîne de l'argument 1
 * EN: formatted text: the format string (argument 2) receives at each "%" (followed by a skipped character) the
 * value of a following argument (integer "%d", float "%.3f", string or text); 264: one argument, 265: two;
 * the result is copied into the string of argument 1 */
tdstNodeInterpret *fn_p_stCreateTextWithFormat(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiU8 ucNbArgs = 0;
    tdstGetSetParam stArg = {0};          /* non initialisé dans l'original (voir fn_p_stCode4LitCentreZDx)
                                           * EN: uninitialized in the original (see fn_p_stCode4LitCentreZDx) */
    char a_cNumber[AI_C_lTextFormatNumberSize];
    char a_cResult[AI_C_lTextFormatBufferSize];
    char *szDest, *szFormat, *p_cPercent;
    ubiU8 ucArg;

    switch (p_stNode[-1].lParam) {
    case AI_C_eProcTextFormat1:
        ucNbArgs = 1;
        break;
    case AI_C_eProcTextFormat2:
        ucNbArgs = 2;
        break;
    }
    a_cResult[0] = '\0';
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    szDest = fn_szGetStringFromTextOrStringParam(&stArg);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    szFormat = fn_szGetStringFromTextOrStringParam(&stArg);
    for (ucArg = 0; ucArg < ucNbArgs; ucArg++) {
        p_cPercent = strstr(szFormat, "%");
        strncat(a_cResult, szFormat, (R3_size_t)(p_cPercent - szFormat));
        szFormat = p_cPercent + 2;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        switch (stArg.eType) {
        case AI_C_eGetSetTypeInteger:
            sprintf(a_cNumber, "%d", stArg.uParam.lValue);
            strcat(a_cResult, a_cNumber);
            break;
        case AI_C_eGetSetTypeReal:
            sprintf(a_cNumber, "%.3f", (double)stArg.uParam.xValue);
            strcat(a_cResult, a_cNumber);
            break;
        case AI_C_eGetSetTypeString:
        case AI_C_eGetSetTypeText:
            strcat(a_cResult, fn_szGetStringFromTextOrStringParam(&stArg));
            break;
        }
    }
    strcpy(szDest, a_cResult);
    return p_stNode;
}

/* ---- Table d'objets construite d'après un texte, texte mis en forme par des modules ----
 * EN: ---- Object table built from a text, text laid out by modules ---- */

#define AI_C_eProcBuildObjectTableFromText 111 /* table d'objets du perso remplie d'après les lettres d'un texte
                                                * EN: character's object table filled according to the letters of a
                                                * text */
#define AI_C_eProcPositionModulesFromText 112  /* modules du perso placés selon un texte (TFMT)
                                                * EN: character's modules placed according to a text (TFMT) */
#define AI_C_cFirstTableCharacter ' '          /* le caractère ' ' est l'objet 0 de la table source
                                                * EN: the character ' ' is object 0 of the source table */
#define AI_C_lTfmtStatusWords 12               /* stTfmtStatus : 0x30 octets (src/tfmt/tfmt.h, qui ne s'inclut pas
                                                  avec ai_fn2.h)
                                                  EN: stTfmtStatus: 0x30 bytes (src/tfmt/tfmt.h, which cannot be
                                                  included together with ai_fn2.h) */

struct stTfmtStatus;
struct stTfmtLineResults;
ubiS16 TFMT_wPositionModulesAccordingToText(struct stTfmtStatus *p_stStatus, HIE_tdstSuperObject *hSO, char *szText,
                                            ubiS32 lFirst, ubiS32 lLast, MTH_tdxReal xWidth,
                                            struct stTfmtLineResults *p_stLines, ubiS16 wLine);
ubiU16 fn_uwGetObjectTableNumberOfelements(tdstObjectsTablesList *p_stTable);
void fn_vCopyObjectFromObjectTabletoAnother(tdstObjectsTablesList *p_stDst, tdstObjectsTablesList *p_stSrc,
                                            ubiU16 uwDstIndex, ubiU16 uwSrcIndex);

/* 0x66e90 — 111 : la table d'objets courante du perso reçoit, pour chaque lettre du texte (argument 2, en
 * majuscule), l'objet de la table source (argument 1) de rang « lettre - ' ' » (0 hors de la table), puis l'objet
 * 0 jusqu'au bout ; 112 : modules du perso placés d'après le texte (argument 1), avec une largeur (argument 2) et
 * les bornes (arguments 3 et 4, la première ramenée à 0 si négative)
 * EN: 111: the character's current object table receives, for each letter of the text (argument 2, uppercased),
 * the object of the source table (argument 1) of rank "letter - ' '" (0 outside the table), then object 0
 * up to the end; 112: character's modules placed according to the text (argument 1), with a width
 * (argument 2) and the bounds (arguments 3 and 4, the first brought to 0 if negative) */
tdstNodeInterpret *fn_p_stBuildObjectTableFromTableAndStringProcedure(HIE_tdstSuperObject *hSO,
                                                                      tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstGetSetParam stArg = {0};          /* non initialisé dans l'original (voir fn_p_stCode4LitCentreZDx)
                                           * EN: uninitialized in the original (see fn_p_stCode4LitCentreZDx) */
    ubiU32 a_ulStatus[AI_C_lTfmtStatusWords];
    tdstObjectsTablesList *p_stDst, *p_stSrc;
    MSL_tdstLocale *p_stLocale;
    char *szText;
    MTH_tdxReal xWidth;
    ubiS32 lFirst, lLast, lIndex;
    ubiS16 wNbDst, wNbSrc, wObject;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    switch (eProcId) {
    case AI_C_eProcPositionModulesFromText:
        szText = fn_szGetStringFromTextOrStringParam(&stArg);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        xWidth = AI_fn_xGetRealParam(&stArg);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        lFirst = AI_fn_lGetIntegerParam(&stArg);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        lLast = AI_fn_lGetIntegerParam(&stArg);
        if (lFirst < 0)
            lFirst = 0;
        TFMT_wPositionModulesAccordingToText((struct stTfmtStatus *)a_ulStatus, hSO, szText, lFirst, lLast, xWidth,
                                             NULL, -1);
        return p_stNode;
    case AI_C_eProcBuildObjectTableFromText:
        p_stDst = M_hEngineObject(hSO)->h_3dData->h_CurrentObjectsTable;
        p_stSrc = (tdstObjectsTablesList *)stArg.uParam.pValue;
        lIndex = 0;
        wNbDst = (ubiS16)fn_uwGetObjectTableNumberOfelements(p_stDst);
        wNbSrc = (ubiS16)fn_uwGetObjectTableNumberOfelements(p_stSrc);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        szText = fn_szGetStringFromTextOrStringParam(&stArg);
        p_stLocale = MSL_g_p_stCurrentLocale;
        for (; *szText != '\0' && (ubiS16)lIndex < wNbDst; szText++, lIndex++) {
            wObject = (ubiS16)(MSL_M_iToUpper(p_stLocale->p_stCtypeComponent, (ubiS8)*szText) -
                               AI_C_cFirstTableCharacter);
            if (wObject < 0 || !(wObject < wNbSrc))
                wObject = 0;
            fn_vCopyObjectFromObjectTabletoAnother(p_stDst, p_stSrc, (ubiU16)lIndex, (ubiU16)wObject);
        }
        for (; (ubiS16)lIndex < wNbDst; lIndex++)
            fn_vCopyObjectFromObjectTabletoAnother(p_stDst, p_stSrc, (ubiU16)lIndex, 0);
        return p_stNode;
    }
    return p_stNode;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiS32 AI_g_bTraceOn;   /* données+0x4450 */
#endif /* R3_NATIVE */
