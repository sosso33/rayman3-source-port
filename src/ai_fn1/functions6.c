/*
 * functions6.c — fonctions de l'IA (suite) : opérations sur les entiers, variables exécutables, données
 * standard, sons du perso, affichage, textes.
 */
#include "ai_fn1.h"

#define M_FuncId(p_stNode) ((p_stNode)[-1].lParam)

extern char GAM_g_szRootDirectory[];   /* répertoire racine du jeu ou du CD (chaîne ; supposé) */
extern char AI_g_szDisplayModeName[];      /* tampon du nom du mode d'affichage */

/* Fonction rangée dans une variable de conception (vecteur de transition dans la mémoire de l'IA) */
typedef ubiS32 (*AI_tdfnExecuteVariable)(void *p_vVariable, AI_tdstLoaderHandler *p_stLoaderHandler);

static void fn_vSetInteger(tdstGetSetParam *p_stParam, ubiS32 lValue)
{
    p_stParam->uParam.lValue = lValue;
    p_stParam->eType = AI_C_eGetSetTypeBoolean;
}

static void fn_vSetString(tdstGetSetParam *p_stParam, char *szValue)
{
    p_stParam->uParam.lValue = (ubiS32)szValue;
    p_stParam->eType = AI_C_eGetSetTypeString;
}

/* Valeur entière d'un paramètre : un réel est tronqué */
static ubiS32 fn_lGetParamAsInteger(tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        return R3_FloatToS32(p_stParam->uParam.xValue);
    return p_stParam->uParam.lValue;
}

/* Adresse de la variable de conception d'un perso (soi-même, ou un perso donné par un opérateur), plus 8 ;
 * *p_p_stNode est avancé au nœud de la variable (non consommé) */
static void *fn_p_vGetDsgVarAddressPlus8(HIE_tdstSuperObject *hSO, tdstNodeInterpret **p_p_stNode,
                                         HIE_tdstSuperObject **p_hPerso)
{
    tdstDsgMem *p_stDsgMem;
    ubiU8 bOtherPerso = (*p_p_stNode)->ucType == 2;

    if (bOtherPerso)
        *p_p_stNode = fn_p_stOperatorGetPerso(hSO, *p_p_stNode + 1, p_hPerso);
    if (!bOtherPerso)
        *p_hPerso = hSO;
    p_stDsgMem = M_hEngineObject(*p_hPerso)->h_Brain->p_stMind->p_stDsgMem;
    return p_stDsgMem->p_cDsgMemBuffer
           + ((*p_stDsgMem->p_p_stDsgVar)->p_stDsgVarInfo[(ubiU8)(*p_p_stNode)->lParam].ulOffsetInDsgMem + 8);
}

/* 0x3f8a0 — complément binaire */
tdstNodeInterpret *fn_p_stComputeNot(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                     tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stParam;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stParam->uParam.lValue = ~stParam.uParam.lValue;
    p_stParam->eType = AI_C_eGetSetTypeTime;
    return p_stNode;
}

/* 0x3fab0 — clé de protection : toujours 0 (l'argument est évalué) */
tdstNodeInterpret *fn_p_stComputeProtectKey(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                            tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hPerso;
    tdstGetSetParam stParam;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(M_FuncId(p_stNode)), hSO, &hPerso);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    fn_vSetInteger(p_stParam, 0);
    return p_stNode;
}

/* 0x3fba0 — exécute la fonction rangée dans une variable de conception (365) sur une autre variable ; si le
 * troisième argument est non nul, la seconde variable reçoit d'abord GAM_g_szRootDirectory. Fonction
 * absente (premier octet nul) : les deux arguments suivants sont sautés, résultat 0. */
tdstNodeInterpret *fn_p_ExecuteVariable(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                        tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hPerso1;
    HIE_tdstSuperObject *hPerso2;
    AI_tdstLoaderHandler stLoaderHandler;
    AI_tdfnExecuteVariable p_fnFunction;
    ubiU8 *p_ucVariable;
    ubiS32 lResult = 0;

    if (M_FuncId(p_stNode) == 365) {
        p_fnFunction = (AI_tdfnExecuteVariable)fn_p_vGetDsgVarAddressPlus8(hSO, &p_stNode, &hPerso1);
        p_stNode++;
        if (*(ubiU8 *)p_fnFunction == 0) {
            p_stNode = fn_p_stSkipThisArgument(fn_p_stSkipThisArgument(p_stNode));
        } else {
            p_ucVariable = (ubiU8 *)fn_p_vGetDsgVarAddressPlus8(hSO, &p_stNode, &hPerso2);
            fn_vInitLoaderHandler(&stLoaderHandler);
            p_stNode = fn_p_stEvalTree(hSO, p_stNode + 1, p_stParam);
            if (fn_lGetParamAsInteger(p_stParam) != 0)
                *p_ucVariable = (ubiU8)GAM_g_szRootDirectory[0];   /* premier octet du répertoire racine (rôle de cette lecture inconnu) */
            lResult = p_fnFunction(p_ucVariable, &stLoaderHandler);
        }
    }
    fn_vSetInteger(p_stParam, lResult);
    return p_stNode;
}

/* 0x3fdd0 — trame courante de l'animation du perso (364 ; 0 sans données 3D) */
tdstNodeInterpret *fn_p_stGetCurrentFrame(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                          tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    tdst3dData *p_st3dData;
    ubiS32 lFrame = 0;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId), hSO, &hPerso);
    p_st3dData = M_hEngineObject(hPerso)->h_3dData;
    if (p_st3dData != NULL) {
        if (eFuncId == 364)
            lFrame = (ubiU16)R3_FloatToS32(p_st3dData->xCurrentFrame);
        else
            fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownFunctionId, NULL);
    }
    fn_vSetInteger(p_stParam, lFrame);
    return p_stNode;
}

/* 0x3fee0 — limites des données standard du perso : 361 (octet +0x37), 362 (+0x2a), 363 (+0x2b) */
tdstNodeInterpret *fn_p_stGetStdGameLimit(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                          tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    tdstStandardGame *p_stStdGame;
    ubiS32 lValue = 0;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId), hSO, &hPerso);
    p_stStdGame = M_hEngineObject(hPerso)->h_StandardGame;
    if (p_stStdGame != NULL) {
        switch (eFuncId) {
        case 361: lValue = p_stStdGame->ucTooFarLimit; break;
        case 362: lValue = p_stStdGame->ucTransparencyZoneMin; break;
        case 363: lValue = p_stStdGame->ucTransparencyZoneMax; break;
        default: fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownFunctionId, NULL); break;
        }
    }
    fn_vSetInteger(p_stParam, lValue);
    return p_stNode;
}

/* 0x40010 — distances du son du perso (partie entière d'un réel à virgule fixe 16.16) : saturation (359),
 * fond (360) */
tdstNodeInterpret *fn_p_stGetMSSoundValues(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                           tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    void *p_stMSSound;
    ubiS32 lValue = 0;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId), hSO, &hPerso);
    p_stMSSound = M_hEngineObject(hPerso)->h_MSSound;
    if (p_stMSSound != NULL) {
        if (eFuncId == 359)
            lValue = fn_xMSSoundGetSaturationDistance(p_stMSSound) >> 16;
        else if (eFuncId == 360)
            lValue = fn_xMSSoundGetBackGroundDistance(p_stMSSound) >> 16;
        else
            fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownFunctionId, NULL);
    }
    fn_vSetInteger(p_stParam, lValue);
    return p_stNode;
}

/* 0x401c0 */
tdstNodeInterpret *fn_p_stGetBrightness(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                        tdstGetSetParam *p_stParam)
{
    (void)hSO;
    fn_vSetInteger(p_stParam, GLI_fn_lGetBrightness());
    return p_stNode;
}

/* 0x40280 — nom du mode d'affichage donné (dans un tampon global) */
tdstNodeInterpret *fn_p_stGetNameResolution(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                            tdstGetSetParam *p_stParam)
{
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    GLI_fn_lGetDisplayModeDescription(p_stParam->uParam.lValue, AI_g_szDisplayModeName);
    fn_vSetString(p_stParam, AI_g_szDisplayModeName);
    return p_stNode;
}

/* 0x40360 */
tdstNodeInterpret *fn_p_stIsDisplayModeAvailable(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                 tdstGetSetParam *p_stParam)
{
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    fn_vSetInteger(p_stParam, GLI_lIsDisplayModeAvailable(p_stParam->uParam.lValue));
    return p_stNode;
}

/* 0x40430 */
tdstNodeInterpret *fn_p_stSaveCurrentResolution(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                tdstGetSetParam *p_stParam)
{
    (void)hSO;
    fn_vSetInteger(p_stParam, GLI_fn_iSaveCurrentDisplayMode());
    return p_stNode;
}

/* 0x404f0 */
tdstNodeInterpret *fn_p_stGetCurrentResolution(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                               tdstGetSetParam *p_stParam)
{
    (void)hSO;
    fn_vSetInteger(p_stParam, GLI_fn_lGetCurrentDisplayMode());
    return p_stNode;
}

/* 0x405b0 */
tdstNodeInterpret *fn_p_stGetNbAvailableResolution(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                   tdstGetSetParam *p_stParam)
{
    (void)hSO;
    fn_vSetInteger(p_stParam, GLI_fn_lGetNumberOfDisplayModes());
    return p_stNode;
}

/* 0x40740 — nom de la langue n (entrées de 40 octets, nom à +20, dans la table du moteur) */
tdstNodeInterpret *fn_p_stGetLanguageText(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                          tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stIndex;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stIndex);
    fn_vSetString(p_stParam, GAM_g_stEngineStructure.d_stLanguages[stIndex.uParam.lValue].szName);
    return p_stNode;
}

/* 0x409b0 — nom de l'entrée (bouton) donnée */
tdstNodeInterpret *fn_p_stGetButtonName(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                        tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stEntry;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stEntry);
    fn_vSetString(p_stParam, IPT_fn_szGetStringOf((void *)stEntry.uParam.lValue));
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
char AI_g_szDisplayModeName[88];   /* données+0x16b8e0 */
#endif /* R3_NATIVE */
