/*
 * texte.c — fonctions et procédures de l'IA sur les textes : conversion en entier, comparaison, nombre de
 * lignes, recherche sans casse ; trace de mise au point.
 */
#include "ai_fn2.h"
#include "../platform/r3_port.h"
#include "../ai_interp/msl_locale.h"

#define AI_C_eFuncTextNbLines 122             /* nombre de lignes d'un texte (supposé) */
#define AI_C_eFuncTextCompare 240             /* comparaison de deux textes sans casse */
#define AI_C_uwErmBadId 40                    /* erreur de l'IA : identifiant inattendu (supposé) */
#define AI_C_szTextLineBreak "\\l"            /* saut de ligne dans les textes du jeu */

extern ubiS32 AI_g_bTraceOn;
extern char AI_g_szTraceFormat[];         /* "trace %d\n" */

/* 0x40670 — fonction : entier écrit dans un texte (atoi) */
tdstNodeInterpret *fn_p_stTextToInt(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stText;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stText);
    p_stParam->uParam.lValue = atoi(fn_szGetStringFromTextOrStringParam(&stText));
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode;
}

/* 0x44760 — fonction 240 : comparaison sans casse de deux textes (résultat de stricmp ; 0 pour un autre
 * identifiant, arguments non évalués) */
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

/* 0x39880 — fonction 122 : nombre de lignes d'un texte (sauts « \l » + 1) ; rien pour un autre identifiant */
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
 * szString si la correspondance commence au premier caractère. NULL si rien n'est trouvé. */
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

/* 0x66120 — procédure de trace : affiche la valeur entière (ou réelle tronquée) si la trace est active */
tdstNodeInterpret *fn_p_stTraceProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stValue;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stValue);
    if (AI_g_bTraceOn != 0)
        printf(AI_g_szTraceFormat, stValue.eType == AI_C_eGetSetTypeReal ? R3_FloatToS32(stValue.uParam.xValue)
                                                                 : stValue.uParam.lValue);
    return p_stNode;
}

#define AI_C_eProcChangeCaractere 533         /* change une lettre d'un texte affiché */
#define AI_C_cTextFormatStart '/'             /* codes de mise en forme en tête de texte : « /…: » */
#define AI_C_cTextFormatEnd ':'

extern char AI_g_szPrecisionFormat[];          /* "%%.%uf" */

void TFMT_vChangeLetter(HIE_tdstSuperObject *hSO, ubiU8 ucIndex, ubiU8 ucLetter);

/* Valeur entière d'un argument (réel tronqué) */
static ubiS32 fn_lParamToInt(tdstGetSetParam *p_stParam)
{
    return p_stParam->eType == AI_C_eGetSetTypeReal ? R3_FloatToS32(p_stParam->uParam.xValue)
                                                     : p_stParam->uParam.lValue;
}

/* 0x64e80 — procédure : écrit un entier (réel tronqué) en décimal dans un texte */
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

/* 0x64d10 — procédure : écrit un réel dans un texte avec n décimales (format « %.nf » construit d'abord) */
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
    sprintf(szFormat, AI_g_szPrecisionFormat, fn_lParamToInt(&stParam));
    sprintf(szText, szFormat, (double)xValue);
    return p_stNode;
}

/* 0x5ab30 — procédure 533 : remplace la lettre n (comptée après les codes de mise en forme « /…: » du début ; la
 * dernière lettre si n dépasse) d'un texte, et la lettre affichée par le perso */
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

#define AI_C_eProcShellExecute 397

/* 0x5ba70 — procédure 397 : ouvre un document ou lance un programme (ShellExecute) */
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
