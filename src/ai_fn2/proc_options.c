/*
 * proc_options.c — procédures de l'IA du menu des options : touches (texte d'une entrée, attente d'une nouvelle
 * touche, échange, valeur par défaut) et niveau de détail.
 * EN: proc_options.c — AI procedures of the options menu: keys (text of an entry, waiting for a new key, swap,
 * default value) and level of detail.
 */
#include "ai_fn2.h"
#include "../platform/r3_port.h"

#define AI_C_eProcOptionDetails 162           /* niveau de détail | EN: level of detail */
#define AI_C_eProcOptionNextValue 163         /* valeur suivante de l'entrée | EN: next value of the entry */
#define AI_C_eProcOptionSwapActions 164       /* échange les touches de deux entrées
                                               * EN: swaps the keys of two entries */
#define AI_C_eProcOptionKeyName 165           /* nom de la touche d'une entrée, copié dans un texte
                                               * EN: name of an entry's key, copied into a text */
#define AI_C_eProcOptionWaitKey 166           /* attend une nouvelle touche pour l'entrée
                                               * EN: waits for a new key for the entry */
#define AI_C_eProcOptionDefault 167           /* touche par défaut | EN: default key */

char *IPT_fn_szGetStringOf(void *p_stEntry);
void IPT_fn_vResetIPTValueToDefault(void *p_stEntry);
void IPT_fn_vReadInput(ubiU32 ulTime);
ubiU8 IPT_fn_bChangeIPTValue(void *p_stEntry, ubiU8 ucMode);
ubiU8 IPT_fn_bModifyIPTAction(void *p_stEntry, void *p_stNewAction);
void fn_vChangeDetailsValue(ubiU32 ulValue);

/* 0x61a20 — procédures 162 à 167 des options | EN: options procedures 162 to 167 */
tdstNodeInterpret *fn_p_stOptionChangerProc(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstGetSetParam stParam;
    void *p_stEntry;
    char *szText;
    ubiU8 ucMode;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    switch (eProcId) {
    case AI_C_eProcOptionKeyName:
        szText = fn_szGetStringFromTextOrStringParam(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        strcpy(szText, IPT_fn_szGetStringOf(stParam.uParam.pValue));
        break;
    case AI_C_eProcOptionWaitKey:
        p_stEntry = stParam.uParam.pValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucMode = (ubiU8)stParam.uParam.lValue;
        IPT_fn_vReadInput(GAM_g_stEngineStructure.ulCurrentTimerCount);
        while (!IPT_fn_bChangeIPTValue(p_stEntry, ucMode))
            IPT_fn_vReadInput(GAM_g_stEngineStructure.ulCurrentTimerCount);
        break;
    case AI_C_eProcOptionDefault:
        IPT_fn_vResetIPTValueToDefault(stParam.uParam.pValue);
        break;
    case AI_C_eProcOptionSwapActions:
        p_stEntry = stParam.uParam.pValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        IPT_fn_bModifyIPTAction(p_stEntry, stParam.uParam.pValue);
        break;
    case AI_C_eProcOptionNextValue:
        IPT_fn_bChangeIPTValue(stParam.uParam.pValue, 1);
        break;
    case AI_C_eProcOptionDetails:
        fn_vChangeDetailsValue((ubiU32)stParam.uParam.lValue);
        break;
    default:
        break;
    }
    return p_stNode;
}
