/*
 * functions10.c — fonctions de l'IA (suite) : fonctions « PS2 » (codes divers : protection, ombre, menus, site
 * web du jeu).
 * EN: functions10.c — AI functions (continued): "PS2" functions (miscellaneous codes: protection, shadow, menus,
 * game website).
 */
#include "ai_fn1.h"
#include "../platform/r3_port.h"

ubiS32 fn_vNomALaCon(void);
void fn_vNomALaCon2(void);
ubiS32 fn_vNomALaCon3(void);
ubiU8 SHW_bDidCharacterHaveAShadowLastFrame(HIE_tdstSuperObject *hSO);
void M2D_fn_vForbidExitFromMenu(void);
ubiU32 M2D_fn_ulGetRevisitEnvironmentNumber(void);
void M2D_fn_vDisplayEndOfGameRecapPage(void);

extern ubiS32 GAM_g_lProtectionExpected;
extern ubiS32 AI_g_lPS2Value4000;
extern HIE_tdstSuperObject *AI_g_hLastSpoFlagPerso;

#define AI_C_eFuncPS2_235 235                 /* argument évalué, rend 0 | EN: argument evaluated, returns 0 */
#define AI_C_eFuncPS2_236 236                 /* rend 0 | EN: returns 0 */
#define AI_C_eFuncPS2 237                     /* code, deux arguments (évalués, non utilisés)
                                               * EN: code, two arguments (evaluated, not used) */
#define AI_C_eFuncPS2_440 440                 /* argument évalué, rend 0 | EN: argument evaluated, returns 0 */

/* Codes de la fonction 237 (rôles supposés) | EN: Codes of function 237 (roles assumed) */
#define AI_C_ulPS2MaxCode 1807000u            /* au-delà : 0 | EN: above: 0 */
#define AI_C_lPS2Shadow 1000                  /* le perso du dernier drapeau SPO avait une ombre
                                               * EN: the character of the last SPO flag had a shadow */
#define AI_C_lPS2Zero1530 1530
#define AI_C_lPS2One1531 1531
#define AI_C_lPS2Protection 1532              /* contrôle de la protection contre la copie
                                               * EN: copy protection check */
#define AI_C_lPS2One1612 1612
#define AI_C_lPS2One1615 1615
#define AI_C_lPS2WebSite 2101                 /* ouvre le site du jeu dans le navigateur
                                               * EN: opens the game website in the browser */
#define AI_C_lPS2Value4000 4000
#define AI_C_lPS2One4001 4001
#define AI_C_lPS2One6000 6000
#define AI_C_lPS2ForbidExit 6001
#define AI_C_lPS2RevisitEnv 6002
#define AI_C_lPS2EndOfGameRecap 6003
#define AI_C_lProtectionMargin 0x00E76C88     /* taille du fichier de protection < attendue + marge
                                               * EN: size of the protection file < expected + margin */

#define AI_C_hKeyClassesRoot ((void *)0x80000000u)
#define AI_C_ulKeyQueryValue 1
#define AI_C_lSwShow 5
#define AI_C_ulShellExecuteOk 32              /* ShellExecute rend une valeur > 32 en cas de succès
                                               * EN: ShellExecute returns a value > 32 on success */
#define AI_C_lRegValueSize 260
#define AI_C_szWebSite "www.raymanzone.com"

/* Valeur par défaut d'une clé de HKEY_CLASSES_ROOT recopiée dans szDst ; rend le code d'erreur d'ouverture
 * EN: Default value of a key of HKEY_CLASSES_ROOT copied into szDst; returns the open error code */
static ubiS32 fn_lReadClassKey(const char *szKey, char *szDst, char *szValue)
{
    void *hKey;
    ubiS32 lSize, lError;

    lError = RegOpenKeyExA(AI_C_hKeyClassesRoot, szKey, 0, AI_C_ulKeyQueryValue, &hKey);
    if (lError == 0) {
        lSize = AI_C_lRegValueSize;
        RegQueryValueA(hKey, NULL, szValue, &lSize);
        lstrcpyA(szDst, szValue);
        RegCloseKey(hKey);
    }
    return lError;
}

/* Le site du jeu : par ShellExecute, sinon par la commande d'ouverture des pages .htm (registre)
 * EN: The game website: through ShellExecute, otherwise through the open command of .htm pages (registry) */
static void fn_vOpenWebSite(void)
{
    char a_cValue1[AI_C_lRegValueSize], a_cValue2[AI_C_lRegValueSize], a_cCommand[528];
    char *p_cEnd;

    if ((R3_uintptr_t)ShellExecuteA(NULL, "open", AI_C_szWebSite, NULL, NULL, AI_C_lSwShow) > AI_C_ulShellExecuteOk)
        return;
    if (fn_lReadClassKey(".htm", a_cCommand, a_cValue1) != 0)
        return;
    lstrcatA(a_cCommand, "\\shell\\open\\command");
    if (fn_lReadClassKey(a_cCommand, a_cCommand, a_cValue2) != 0)
        return;
    /* l'adresse remplace « "%1" » ou « %1 », sinon s'ajoute à la place du dernier caractère
     * EN: the address replaces ""%1"" or "%1", otherwise is appended in place of the last character */
    p_cEnd = strstr(a_cCommand, "\"%1\"");
    if (p_cEnd != NULL) {
        *p_cEnd = '\0';
    } else {
        p_cEnd = strstr(a_cCommand, "%1");
        if (p_cEnd != NULL)
            *p_cEnd = '\0';
        else
            p_cEnd = a_cCommand + (lstrlenA(a_cCommand) - 1);
    }
    lstrcatA(p_cEnd, " ");
    lstrcatA(p_cEnd, AI_C_szWebSite);
    WinExec(a_cCommand, AI_C_lSwShow);
}

/* Fonction 237 : valeur du code | EN: Function 237: value of the code */
static ubiS32 fn_lPS2Code(ubiU32 ulCode)
{
    ubiS32 lValue;

    if (ulCode > AI_C_ulPS2MaxCode)
        return 0;
    switch ((ubiS32)ulCode) {
    case AI_C_lPS2Shadow:
        return SHW_bDidCharacterHaveAShadowLastFrame(AI_g_hLastSpoFlagPerso);
    case AI_C_lPS2Zero1530:
        return 0;
    case AI_C_lPS2One1531:
    case AI_C_lPS2One1612:
    case AI_C_lPS2One1615:
    case AI_C_lPS2One4001:
    case AI_C_lPS2One6000:
        return 1;
    case AI_C_lPS2Protection:
        if (fn_vNomALaCon() == 0)
            return 0;
        fn_vNomALaCon2();
        return fn_vNomALaCon3() < GAM_g_lProtectionExpected + AI_C_lProtectionMargin;
    case AI_C_lPS2WebSite:
        fn_vOpenWebSite();
        return 0;
    case AI_C_lPS2Value4000:
        lValue = AI_g_lPS2Value4000;
        AI_g_lPS2Value4000 = 0;
        return lValue;
    case AI_C_lPS2ForbidExit:
        M2D_fn_vForbidExitFromMenu();
        return 0;
    case AI_C_lPS2RevisitEnv:
        return (ubiS32)M2D_fn_ulGetRevisitEnvironmentNumber();
    case AI_C_lPS2EndOfGameRecap:
        M2D_fn_vDisplayEndOfGameRecapPage();
        return 0;
    }
    return 0;
}

/* 0x44930 — fonctions « PS2 » (235, 236, 237, 440) : entier ; autre identifiant : rien (résultat inchangé)
 * EN: "PS2" functions (235, 236, 237, 440): integer; other identifier: nothing (result unchanged) */
tdstNodeInterpret *fn_p_stFunctPS2(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    ubiS32 lResult;
    ubiU32 ulCode;

    switch (p_stNode[-1].lParam) {
    case AI_C_eFuncPS2_235:
    case AI_C_eFuncPS2_440:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lResult = 0;
        break;
    case AI_C_eFuncPS2_236:
        lResult = 0;
        break;
    case AI_C_eFuncPS2:
        /* arguments évalués dans le résultat lui-même | EN: arguments evaluated into the result itself */
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        ulCode = (ubiU32)p_stParam->uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lResult = fn_lPS2Code(ulCode);
        break;
    default:
        return p_stNode;
    }
    p_stParam->uParam.lValue = lResult;
    p_stParam->eType = AI_C_eGetSetTypeInteger;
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
HIE_tdstSuperObject *AI_g_hLastSpoFlagPerso;   /* données+0x16b934 */
ubiS32 AI_g_lPS2Value4000 = 1;   /* données+0x4438 */
#endif /* R3_NATIVE */
