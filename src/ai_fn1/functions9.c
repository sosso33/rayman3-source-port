/*
 * functions9.c — petites conditions, fonctions et procédures de l'IA : constantes, état du moteur (langues, durée
 * de trame, démo), inversion des axes de la manette, mode de jeu, sons.
 * Globales : src/ai_fn1/globals.tsv.
 */
#include "ai_fn1.h"

extern char AI_g_szEmptyText[];               /* chaîne vide rendue par la fonction 241 (zone du TOC) */
extern ubiS32 SAV2_g_bVarsNeedToBeSet;        /* drapeau consommé par la fonction 238 (supposé ; zone du TOC) */
extern ubiS32 IPT_g_lPadInvertAxis0;         /* inversion de l'axe 0 de la manette (supposé) */
extern ubiS32 IPT_g_lPadInvertAxis1;         /* inversion de l'axe 1 de la manette (supposé) */
extern ubiU16 GAM_g_uwLoadingLevelFlags;

/* Identifiants (p_stNode[-1].lParam) des fonctions et procédures à plusieurs entrées */
#define AI_C_eCondScreen 72                   /* condition 72 vraie, 71 fausse */
#define AI_C_eFuncScreen 441
#define AI_C_eFuncMC 442
#define AI_C_eFuncPadInversionAxis1 111
#define AI_C_eFuncPadInversionAxis0 112
#define AI_C_eFuncSAV2DoVarsNeedToBeSet 238
#define AI_C_eFuncEmptyText 241
#define AI_C_eProcGameModeA 816               /* bit 0 posé, bit 1 effacé (supposé : mode de jeu normal) */
#define AI_C_eProcGameModeB 817               /* bit 1 posé, bit 0 effacé */

#define AI_C_lScreenFunctionValue 60          /* valeur rendue par la fonction 441 (supposé : images par seconde) */
#define AI_C_lProtectionValue 97512           /* valeur rendue par la fonction de protection n° 3 */
#define AI_C_xDopplerFactorScale 65536.0f     /* facteur Doppler en virgule fixe 16.16 */

#define GAM_C_uwLoadingModeA 0x1u
#define GAM_C_uwLoadingModeB 0x2u

void SND_fn_vSetMusicFadeOut(MTH_tdxReal xFadeOut);
void SND_fn_vSetStereoSound(ubiS32 bStereo);
void SND_fn_vSetDopplerFactorSound(ubiS32 lFactor);

/* ---- Conditions ---- */

/* 0x336b0 — toujours vraie */
tdstNodeInterpret *fn_p_stDummyCondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    (void)hSO;
    *p_lResult = 1;
    return p_stNode;
}

/* 0x33d00 — une démo est en cours (supposé ; octet +0x1b39 de la structure moteur, nommé bWorldMapActive) */
tdstNodeInterpret *fn_p_stDemoCondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    (void)hSO;
    *p_lResult = GAM_g_stEngineStructure.bWorldMapActive;
    return p_stNode;
}

/* 0x35630 — conditions d'écran : 72 vraie, 71 (et toute autre) fausse */
tdstNodeInterpret *fn_p_stScreenCondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    (void)hSO;
    *p_lResult = p_stNode[-1].lParam == AI_C_eCondScreen;
    return p_stNode;
}

/* ---- Fonctions ---- */

/* 0x392d0 — fonction 442 : 0 ; un autre identifiant ne rend rien */
tdstNodeInterpret *fn_p_stMCFunc(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    if (p_stNode[-1].lParam == AI_C_eFuncMC) {
        p_stParam->uParam.lValue = 0;
        p_stParam->eType = AI_C_eGetSetTypeInteger;
    }
    return p_stNode;
}

/* 0x39360 — fonction 441 : 60 ; un autre identifiant ne rend rien */
tdstNodeInterpret *fn_p_stScreenFunctions(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                          tdstGetSetParam *p_stParam)
{
    (void)hSO;
    if (p_stNode[-1].lParam == AI_C_eFuncScreen) {
        p_stParam->uParam.lValue = AI_C_lScreenFunctionValue;
        p_stParam->eType = AI_C_eGetSetTypeInteger;
    }
    return p_stNode;
}

/* 0x3a470 — durée d'une trame */
tdstNodeInterpret *fn_p_stGetFrameLength(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                         tdstGetSetParam *p_stParam)
{
    (void)hSO;
    p_stParam->uParam.xValue = GAM_g_stEngineStructure.xFrameLength;
    p_stParam->eType = AI_C_eGetSetTypeReal;
    return p_stNode;
}

/* 0x3b160 — fonction de protection n° 3 : constante */
tdstNodeInterpret *fn_p_stProtFunction_3(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                         tdstGetSetParam *p_stParam)
{
    (void)hSO;
    p_stParam->uParam.lValue = AI_C_lProtectionValue;
    p_stParam->eType = AI_C_eGetSetTypeTime;
    return p_stNode;
}

/* 0x3e880 — position absolue du perso (translation de sa matrice globale, relue pour chaque composante) */
tdstNodeInterpret *fn_p_stGetMyAbsolutePosition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                tdstGetSetParam *p_stParam)
{
    R3_CopyWord(&p_stParam->uParam.stVector.xX,
                &((MAT_tdstTransformation *)hSO->hGlobalMatrix)->stTransformMatrix.stCol_3.xX);
    R3_CopyWord(&p_stParam->uParam.stVector.xY,
                &((MAT_tdstTransformation *)hSO->hGlobalMatrix)->stTransformMatrix.stCol_3.xY);
    R3_CopyWord(&p_stParam->uParam.stVector.xZ,
                &((MAT_tdstTransformation *)hSO->hGlobalMatrix)->stTransformMatrix.stCol_3.xZ);
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return p_stNode;
}

/* 0x40130 — options vidéo : toujours 1 */
tdstNodeInterpret *fn_p_stGetVideoOptions(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                          tdstGetSetParam *p_stParam)
{
    (void)hSO;
    p_stParam->uParam.lValue = 1;
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode;
}

/* 0x40920 — pilotes disponibles : toujours 0 */
tdstNodeInterpret *fn_p_stGetDriversAvailable(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                              tdstGetSetParam *p_stParam)
{
    (void)hSO;
    p_stParam->uParam.lValue = 0;
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode;
}

/* 0x40800 — nombre de langues */
tdstNodeInterpret *fn_p_stGetNbLanguages(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                         tdstGetSetParam *p_stParam)
{
    (void)hSO;
    p_stParam->uParam.lValue = GAM_g_stEngineStructure.ucNbLanguages;
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode;
}

/* 0x40890 — langue courante */
tdstNodeInterpret *fn_p_stGetCurrentLanguageId(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                               tdstGetSetParam *p_stParam)
{
    (void)hSO;
    p_stParam->uParam.lValue = GAM_g_stEngineStructure.ucCurrentLanguage;
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode;
}

/* 0x44620 — durée utile de la trame (ms), en réel */
tdstNodeInterpret *fn_p_stGetDTFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                        tdstGetSetParam *p_stParam)
{
    (void)hSO;
    p_stParam->uParam.xValue = (MTH_tdxReal)GAM_g_stEngineStructure.ulUsefulDeltaTime;
    p_stParam->eType = AI_C_eGetSetTypeReal;
    return p_stNode;
}

/* 0x446d0 — fonction 241 : texte vide ; un autre identifiant ne rend rien */
tdstNodeInterpret *fn_p_stEmptyText(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                    tdstGetSetParam *p_stParam)
{
    (void)hSO;
    if (p_stNode[-1].lParam == AI_C_eFuncEmptyText) {
        p_stParam->uParam.pValue = AI_g_szEmptyText;
        p_stParam->eType = AI_C_eGetSetTypeString;
    }
    return p_stNode;
}

/* 0x44880 — fonction 238 : rend le drapeau « variables à fixer » de SAV2 et le remet à zéro (0 pour un autre
 * identifiant) */
tdstNodeInterpret *fn_p_stSAV2_DoVarsNeedToBeSet(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                 tdstGetSetParam *p_stParam)
{
    ubiS32 bNeedToBeSet = 0;

    (void)hSO;
    if (p_stNode[-1].lParam == AI_C_eFuncSAV2DoVarsNeedToBeSet) {
        bNeedToBeSet = SAV2_g_bVarsNeedToBeSet;
        SAV2_g_bVarsNeedToBeSet = 0;
    }
    p_stParam->uParam.lValue = bNeedToBeSet;
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode;
}

/* 0x38b10 — inversion d'un axe de la manette : -1 si inversé, 1 sinon (111 : axe 1, 112 : axe 0) */
tdstNodeInterpret *fn_p_st_GetPadInversions(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                            tdstGetSetParam *p_stParam)
{
    (void)hSO;
    switch (p_stNode[-1].lParam) {
    case AI_C_eFuncPadInversionAxis1:
        p_stParam->uParam.xValue = IPT_g_lPadInvertAxis1 != 0 ? -1.0f : 1.0f;
        p_stParam->eType = AI_C_eGetSetTypeReal;
        break;
    case AI_C_eFuncPadInversionAxis0:
        p_stParam->uParam.xValue = IPT_g_lPadInvertAxis0 != 0 ? -1.0f : 1.0f;
        p_stParam->eType = AI_C_eGetSetTypeReal;
        break;
    }
    return p_stNode;
}

/* ---- Procédures ---- */

/* 0x4f560 — mode de jeu : 816 pose le bit 0 des drapeaux de chargement et efface le bit 1, 817 l'inverse */
tdstNodeInterpret *fn_p_stSetGameMode(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    (void)hSO;
    switch (p_stNode[-1].lParam) {
    case AI_C_eProcGameModeA:
        GAM_g_uwLoadingLevelFlags = (ubiU16)((GAM_g_uwLoadingLevelFlags & ~GAM_C_uwLoadingModeB) | GAM_C_uwLoadingModeA);
        break;
    case AI_C_eProcGameModeB:
        GAM_g_uwLoadingLevelFlags = (ubiU16)((GAM_g_uwLoadingLevelFlags & ~GAM_C_uwLoadingModeA) | GAM_C_uwLoadingModeB);
        break;
    }
    return p_stNode;
}

/* 0x4c6b0 — fondu de sortie de la musique précédente */
tdstNodeInterpret *fn_p_stSetPrevMusicFadeOut(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    /* non initialisé dans l'original ; fn_p_stEvalTree peut en lire le contenu de départ (voir
     * fn_p_stCode4LitCentreZDx) */
    tdstGetSetParam stArg = {0};

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    SND_fn_vSetMusicFadeOut(stArg.uParam.xValue);
    return p_stNode;
}

/* 0x4c750 — son stéréo ou mono */
tdstNodeInterpret *fn_p_stSetInStereoMode(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stArg = {0};          /* voir fn_p_stSetPrevMusicFadeOut */

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    SND_fn_vSetStereoSound((ubiU8)stArg.uParam.lValue);
    return p_stNode;
}

/* 0x4c7f0 — facteur de l'effet Doppler (réel converti en virgule fixe 16.16) */
tdstNodeInterpret *fn_p_stSetDopplerEffect(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stArg = {0};          /* voir fn_p_stSetPrevMusicFadeOut */

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    SND_fn_vSetDopplerFactorSound(R3_FloatToS32(AI_C_xDopplerFactorScale * stArg.uParam.xValue));
    return p_stNode;
}

/* ---- Retour de force ---- */

#define AI_C_eFuncFFBPreCreate 134            /* effet constant créé d'avance (3 vecteurs : 6 réels) */
#define AI_C_eFuncFFBCreateAndLaunch 135
#define AI_C_eFuncFFBStopWithFade 136
#define AI_C_ucMaxFFBPad 15                   /* numéro de manette ramené à 0 au-delà */
#define AI_C_cFFBError -1

char IPT_fn_cPreCreateConstantFFBEffect(ubiU8 ucPad, MTH_tdxReal x1, MTH_tdxReal x2, MTH_tdxReal x3, MTH_tdxReal x4,
                                        MTH_tdxReal x5, MTH_tdxReal x6);
char IPT_fn_cCreateAndLaunchConstantFFBEffect(ubiU32 ulTime, ubiU8 ucPad, MTH_tdxReal x1, MTH_tdxReal x2,
                                              MTH_tdxReal x3, MTH_tdxReal x4, MTH_tdxReal x5, MTH_tdxReal x6);
char IPT_fn_cStopFFBEffectWithFade(ubiU32 ulTime, ubiU8 ucPad, ubiS8 scEffect, MTH_tdxReal xA, MTH_tdxReal xB);

/* 0x39400 — retour de force de la manette (argument 1) : création d'un effet constant (134), création et
 * lancement (135), arrêt en fondu (136) ; chaque vecteur donne deux réels (x, y). Rend le résultat d'IPT
 * (-1 pour un autre identifiant). */
tdstNodeInterpret *fn_p_stFFBFunctions(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                       tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    ubiU32 ulTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
    tdstGetSetParam stArg = {0};          /* non initialisé dans l'original (voir fn_p_stCode4LitCentreZDx) */
    MTH_tdxReal x1, x2, x3, x4;
    ubiS8 cResult = AI_C_cFFBError;
    ubiS8 cEffect;
    ubiU8 ucPad;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    ucPad = (ubiU8)stArg.uParam.lValue;
    if (ucPad > AI_C_ucMaxFFBPad)
        ucPad = 0;
    switch (eFuncId) {
    case AI_C_eFuncFFBPreCreate:
    case AI_C_eFuncFFBCreateAndLaunch:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        x1 = stArg.uParam.stVector.xX;
        x2 = stArg.uParam.stVector.xY;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        x3 = stArg.uParam.stVector.xX;
        x4 = stArg.uParam.stVector.xY;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        if (eFuncId == AI_C_eFuncFFBPreCreate)
            cResult = IPT_fn_cPreCreateConstantFFBEffect(ucPad, x1, x2, x3, x4, stArg.uParam.stVector.xX,
                                                         stArg.uParam.stVector.xY);
        else
            cResult = IPT_fn_cCreateAndLaunchConstantFFBEffect(ulTime, ucPad, x1, x2, x3, x4,
                                                               stArg.uParam.stVector.xX, stArg.uParam.stVector.xY);
        break;
    case AI_C_eFuncFFBStopWithFade:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        cEffect = (ubiS8)stArg.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        cResult = IPT_fn_cStopFFBEffectWithFade(ulTime, ucPad, cEffect, stArg.uParam.stVector.xX,
                                                stArg.uParam.stVector.xY);
        break;
    }
    p_stParam->uParam.lValue = cResult;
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
char AI_g_szEmptyText[4];   /* données+0x4444 */
ubiS32 IPT_g_lPadInvertAxis0;   /* données+0x257274 */
ubiS32 IPT_g_lPadInvertAxis1;   /* données+0x257278 */
ubiS32 SAV2_g_bVarsNeedToBeSet = 1;   /* données+0x443c */
#endif /* R3_NATIVE */
