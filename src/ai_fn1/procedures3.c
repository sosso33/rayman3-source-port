/*
 * procedures3.c — procédures de l'IA (suite) : eau, Toby, moniteur, chargements, retour de force, portails,
 * secteurs, cinématiques, cerveau, éclairage (RLI).
 * EN: procedures3.c — AI procedures (continued): water, Toby, monitor, loadings, force feedback, portals,
 * sectors, cinematics, brain, lighting (RLI).
 */
#include "ai_fn1.h"

#define M_ProcId(p_stNode) ((p_stNode)[-1].lParam)
#define M_SuperObjectOfPerso(lValue) \
    fn_h_StandardGameGetSuperObject(((tdstEngineObject *)(lValue))->h_StandardGame)

#define AI_C_ulCinematicErrorBoxStyle 0x40030u

extern ubiS32 AI_g_lScreenFrequency;        /* 50 ou 60 (Hz, supposé) ; zone du TOC
                                             * EN: 50 or 60 (Hz, assumed); TOC area */
extern ubiS32 AI_g_bGameDataPathSet;

/* Valeur entière d'un paramètre : un réel est tronqué | EN: Integer value of a parameter: a float is truncated */
static ubiS32 fn_lGetParamAsInteger(tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        return R3_FloatToS32(p_stParam->uParam.xValue);
    return p_stParam->uParam.lValue;
}

/* Valeur réelle d'un paramètre : un entier est converti | EN: Float value of a parameter: an integer is converted */
static MTH_tdxReal fn_xGetParamAsReal(tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        return p_stParam->uParam.xValue;
    return (MTH_tdxReal)p_stParam->uParam.lValue;
}

/* 0x4dd50 — génération aléatoire d'impulsions sur l'eau | EN: random generation of impulses on the water */
tdstNodeInterpret *fn_p_stWaterEffect_SetRandomPerturbationGeneration(HIE_tdstSuperObject *hSO,
                                                                     tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;
    ubiS32 lOn;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lOn = fn_lGetParamAsInteger(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    WAT_vSetRandomImpulseGeneration(lOn, fn_lGetParamAsInteger(&stParam));
    return p_stNode;
}

/* 0x4de70 — valeur courante prise comme valeur initiale : sans effet ici, seul l'argument perso est lu
 * EN: current value taken as initial value: no effect here, only the character argument is read */
tdstNodeInterpret *fn_p_stSetCurrentValueAsInit(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    HIE_tdstSuperObject *hPerso;
    HIE_tdstSuperObject *hTarget;
    ubiU8 bOtherPerso;

    fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(M_ProcId(p_stNode)), hSO, &hPerso);
    bOtherPerso = p_stNode->ucType == 2;
    if (bOtherPerso)
        p_stNode = fn_p_stOperatorGetPerso(hSO, p_stNode + 1, &hTarget);
    if (!bOtherPerso)
        hTarget = hSO;
    return p_stNode + 1;
}

/* 0x4df60 — démo (834) : l'argument est évalué | EN: demo (834): the argument is evaluated */
tdstNodeInterpret *fn_p_stDemoProc(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;

    if (M_ProcId(p_stNode) == 834)
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    return p_stNode;
}

/* 0x4dff0 — temps ralenti (833) : l'argument est évalué | EN: slowed time (833): the argument is evaluated */
tdstNodeInterpret *fn_p_stBulletTimeProc(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;

    if (M_ProcId(p_stNode) == 833)
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    return p_stNode;
}

/* 0x4e090 — carte mémoire (832) : l'argument est évalué | EN: memory card (832): the argument is evaluated */
tdstNodeInterpret *fn_p_stMCProc(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;

    if (M_ProcId(p_stNode) == 832)
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    return p_stNode;
}

/* 0x4e120 — fréquence de l'écran (831) : 50 si la valeur vaut 50, sinon 60
 * EN: screen frequency (831): 50 if the value is 50, otherwise 60 */
tdstNodeInterpret *fn_p_stScreenProc(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;

    if (M_ProcId(p_stNode) == 831) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        AI_g_lScreenFrequency = stParam.uParam.lValue == 50 ? 50 : 60;
    }
    return p_stNode;
}

/* 0x4e1e0 — chaîne de la carte mémoire : sans effet ici (arguments évalués, chaîne lue)
 * EN: memory card string: no effect here (arguments evaluated, string read) */
tdstNodeInterpret *fn_p_stAddMemoryCardString(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    fn_szGetStringFromTextOrStringParam(&stParam);
    return p_stNode;
}

/* 0x4e310 */
tdstNodeInterpret *fn_p_stTobySetMaterial(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;
    ubiS32 lToby;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lToby = fn_lGetParamAsInteger(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    Toby_SetMaterial(lToby, (void *)stParam.uParam.pValue);
    return p_stNode;
}

/* 0x4e3f0 */
tdstNodeInterpret *fn_p_stTobyDestroy(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    Toby_Destroy(fn_lGetParamAsInteger(&stParam));
    return p_stNode;
}

/* 0x4e4a0 — la transparence est lue comme réel, quel que soit son type
 * EN: the transparency is read as a float, whatever its type */
tdstNodeInterpret *fn_p_stTobySetTransparency(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;
    ubiS32 lToby;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lToby = fn_lGetParamAsInteger(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    Toby_SetTransparency(lToby, stParam.uParam.xValue);
    return p_stNode;
}

/* 0x4e580 */
tdstNodeInterpret *fn_p_stAddSegmentToToby(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;
    MTH3D_tdstVector stA, stB;
    ubiS32 lToby;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lToby = fn_lGetParamAsInteger(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    stA.xX = stParam.uParam.stVector.xX;
    stA.xY = stParam.uParam.stVector.xY;
    stA.xZ = stParam.uParam.stVector.xZ;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    stB.xX = stParam.uParam.stVector.xX;
    stB.xY = stParam.uParam.stVector.xY;
    stB.xZ = stParam.uParam.stVector.xZ;
    Toby_AddSegment(lToby, &stA, &stB);
    return p_stNode;
}

/* 0x4e6a0 */
tdstNodeInterpret *fn_p_stCreateToby(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;
    ubiS32 lToby;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lToby = fn_lGetParamAsInteger(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    Toby_Allocate(lToby, fn_lGetParamAsInteger(&stParam));
    return p_stNode;
}

/* 0x4e7a0 */
tdstNodeInterpret *fn_p_stMonitoringStop(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    fn_bBbStopMonitoring(fn_lGetParamAsInteger(&stParam));
    return p_stNode;
}

/* 0x4e860 */
tdstNodeInterpret *fn_p_stMonitoringStart(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    fn_bBbStartMonitoring(fn_lGetParamAsInteger(&stParam));
    return p_stNode;
}

/* 0x4e920 — acteur à charger (821) | EN: actor to load (821) */
tdstNodeInterpret *fn_p_stHandleActorDynamicLoad(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = M_ProcId(p_stNode);
    tdstGetSetParam stParam;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (eProcId == 821)
        GAM_fn_vSetActorToLoad((void *)stParam.uParam.pValue);
    return p_stNode;
}

/* 0x4e9d0 — famille à charger (820) | EN: family to load (820) */
tdstNodeInterpret *fn_p_stHandleFamilyDynamicLoad(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = M_ProcId(p_stNode);
    tdstGetSetParam stParam;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (eProcId == 820)
        GAM_fn_vSetFamilyToLoad((void *)stParam.uParam.pValue);
    return p_stNode;
}

/* 0x4ea80 — retour de force (740 à 749) ; la manette (au-delà de 15 : 0) est le premier argument, sauf pour les
 * procédures qui valent pour toutes les manettes (743, 744, 745, 748)
 * EN: force feedback (740 to 749); the gamepad (above 15: 0) is the first argument, except for the
 * procedures that apply to all gamepads (743, 744, 745, 748) */
tdstNodeInterpret *fn_p_stFFBProcedures(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiU32 ulTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
    ubiS32 eProcId = M_ProcId(p_stNode);
    tdstGetSetParam stParam;
    ubiU8 ucPad = 0;

    if (eProcId != 748 && eProcId != 743 && eProcId != 744 && eProcId != 745) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucPad = (ubiU8)stParam.uParam.lValue;
        if (ucPad > 15)
            ucPad = 0;
    }
    switch (eProcId) {
    case 740:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        IPT_fn_vStartPreCreatedFFBEffect(ulTime, ucPad, (ubiS8)stParam.uParam.lValue);
        break;
    case 741:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        IPT_fn_vStopPreCreatedFFBEffect(ulTime, ucPad, (ubiS8)stParam.uParam.lValue);
        break;
    case 742:
        IPT_fn_vStopAllConstantFFBEffectForDevice(ulTime, ucPad);
        break;
    case 743:
        IPT_fn_vStopAllConstantFFBEffectForAllDevices(ulTime);
        break;
    case 744:
        IPT_fn_vPauseAllConstantFFBEffectForAllDevices(ulTime);
        break;
    case 745:
        IPT_fn_vResumeAllConstantFFBEffectForAllDevices(ulTime);
        break;
    case 746:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        IPT_fn_vDeletePreCreatedConstantFFBEffect(ucPad, (ubiS8)stParam.uParam.lValue);
        break;
    case 747:
        IPT_fn_vDeleteAllPreCreatedConstantFFBEffectForDevice(ucPad);
        break;
    case 748:
        IPT_fn_vDeleteAllPreCreatedConstantFFBEffectForAllDevices();
        break;
    case 749:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        IPT_fn_vStopFFBEffect(ulTime, ucPad, (ubiS8)stParam.uParam.lValue);
        break;
    }
    return p_stNode;
}

/* 0x4ecf0 — active (735 : 64) ou désactive (736 : 32) le portail donné (premier mot ; valeurs supposées)
 * EN: activates (735: 64) or deactivates (736: 32) the given portal (first word; values assumed) */
tdstNodeInterpret *fn_p_stPortalActivationProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = M_ProcId(p_stNode);
    tdstGetSetParam stParam;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (eProcId == 735)
        *(ubiS32 *)stParam.uParam.pValue = 64;
    else if (eProcId == 736)
        *(ubiS32 *)stParam.uParam.pValue = 32;
    return p_stNode;
}

/* 0x4edc0 — synchronisation de secteur du perso : sur le perso donné (733), aucune (734)
 * EN: sector synchronization of the character: on the given character (733), none (734) */
tdstNodeInterpret *fn_p_stSCT_UltraProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = M_ProcId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    tdstGetSetParam stParam;

    fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcId), hSO, &hPerso);
    if (eProcId == 733) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        GAM_fn_vSetObjectSectorSynchro(hPerso, M_SuperObjectOfPerso(stParam.uParam.pValue));
    } else if (eProcId == 734) {
        GAM_fn_vSetObjectSectorSynchro(hPerso, NULL);
    }
    return p_stNode;
}

/* 0x4f4b0 — textures du perso donné inutilisées (818) | EN: textures of the given character unused (818) */
tdstNodeInterpret *fn_p_stDoNotLoadTextures(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = M_ProcId(p_stNode);
    tdstGetSetParam stParam;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (eProcId == 818)
        fn_vSetUnusedTextures((void *)stParam.uParam.pValue);
    return p_stNode;
}

/* 0x4f610 — chemin des données du jeu (713) | EN: game data path (713) */
tdstNodeInterpret *fn_p_stDataPath(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;

    if (M_ProcId(p_stNode) != 713)
        return p_stNode;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    fn_vSetGameDataPath(fn_szGetStringFromTextOrStringParam(&stParam));
    AI_g_bGameDataPathSet = 1;
    return p_stNode;
}

/* 0x4f6d0 — niveau de chargement (712) : "S" (1), "M" (2), aucun sinon
 * EN: loading level (712): "S" (1), "M" (2), none otherwise */
tdstNodeInterpret *fn_p_stLoadingLevel(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;

    if (M_ProcId(p_stNode) != 712)
        return p_stNode;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    switch ((ubiS8)fn_lGetParamAsInteger(&stParam)) {
    case 1: GAM_fn_vSetLoadingLevel("S"); break;
    case 2: GAM_fn_vSetLoadingLevel("M"); break;
    default: GAM_fn_vSetLoadingLevel(NULL); break;
    }
    return p_stNode;
}

/* 0x4f7f0 — cinématique nommée : lancement (710 ; message d'erreur si elle n'existe pas), arrêt (711)
 * EN: named cinematic: start (710; error message if it does not exist), stop (711) */
tdstNodeInterpret *fn_p_stStartCine(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = M_ProcId(p_stNode);
    tdstGetSetParam stParam;
    void *p_stCine;

    if (eProcId == 711) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_stCine = CINE_fn_pFindCine(fn_szGetStringFromTextOrStringParam(&stParam));
        if (p_stCine != NULL)
            fn_vStopEngineCinematics(p_stCine);
    } else if (eProcId == 710) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_stCine = CINE_fn_pFindCine(fn_szGetStringFromTextOrStringParam(&stParam));
        if (p_stCine != NULL)
            fn_vLaunchEngineCinematics(p_stCine);
        else
            Erm_fn_iMessageBox("Try to start an undefined cinematic", "Cinematic error", AI_C_ulCinematicErrorBoxStyle);
    }
    return p_stNode;
}

/* 0x4f910 */
tdstNodeInterpret *fn_p_stEndTransitionProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    (void)hSO;
    fn_vStopTransition();
    return p_stNode;
}

/* 0x4f9a0 — affichage d'un segment (708) : sans effet ici, les trois arguments sont évalués
 * EN: display of a segment (708): no effect here, the three arguments are evaluated */
tdstNodeInterpret *fn_p_stDisplaySegment(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;

    if (M_ProcId(p_stNode) != 708)
        return p_stNode;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    return fn_p_stEvalTree(hSO, p_stNode, &stParam);
}

/* 0x4fa60 — active (706) ou désactive (707) le cerveau du perso (octet +9 ; supposé)
 * EN: activates (706) or deactivates (707) the brain of the character (byte +9; assumed) */
tdstNodeInterpret *fn_p_stBrainActivationProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = M_ProcId(p_stNode);
    tdstBrain *p_stBrain = M_hEngineObject(hSO)->h_Brain;
    tdstGetSetParam stParam;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (eProcId == 706)
        p_stBrain->bActiveDuringTransition = 1;
    else if (eProcId == 707)
        p_stBrain->bActiveDuringTransition = 0;
    return p_stNode;
}

/* 0x4fb40 — attente de la synchronisation verticale (705) : l'argument est évalué
 * EN: wait for vertical sync (705): the argument is evaluated */
tdstNodeInterpret *fn_p_stSetVSyncWait(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;

    if (M_ProcId(p_stNode) == 705)
        return fn_p_stEvalTree(hSO, p_stNode, &stParam);
    return p_stNode;
}

/* 0x4fdb0 — éclairage (RLI) : changement de table (698), ajout de table (699), transitions bloquantes (700)
 * EN: lighting (RLI): table change (698), table addition (699), blocking transitions (700) */
tdstNodeInterpret *fn_p_stRLIProcedure2(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = M_ProcId(p_stNode);
    tdstGetSetParam stParam;
    ubiU8 ucTable;
    ubiS32 lValue;

    switch (eProcId) {
    case 698:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucTable = (ubiU8)fn_lGetParamAsInteger(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lValue = fn_lGetParamAsInteger(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        IPO_fn_vSetChangeOfRLITable((ubiS8)ucTable, lValue, (ubiS8)(ubiU8)fn_lGetParamAsInteger(&stParam));
        break;
    case 699:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucTable = (ubiU8)fn_lGetParamAsInteger(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lValue = fn_lGetParamAsInteger(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        IPO_fn_vSetAddRLITable((ubiS8)ucTable, lValue, fn_xGetParamAsReal(&stParam));
        break;
    case 700:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        IPO_fn_vSetRLITransitionsBlocking((ubiS8)(ubiU8)fn_lGetParamAsInteger(&stParam));
        break;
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
ubiS32 AI_g_bGameDataPathSet;   /* données+0x1f0968 */
ubiS32 AI_g_lScreenFrequency = 50;   /* données+0xcab0 */
#endif /* R3_NATIVE */
