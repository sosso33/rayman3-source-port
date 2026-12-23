/*
 * proc_perso.c — procédures de l'IA sur un personnage : changement d'action, orientation, éclairage interne,
 * sous-routines, vitesse discrète, ombres, contour, sous-animations, cinémascope.
 * EN: proc_perso.c — AI procedures on a character: action change, orientation, internal lighting, subroutines,
 * discrete speed, shadows, outline, sub-animations, cinemascope.
 */
#include "ai_fn2.h"

#define AI_C_uwErmProcedureNotFound 39        /* erreur de l'IA : identifiant de procédure inattendu (supposé)
                                               * EN: AI error: unexpected procedure identifier (assumed) */
#define AI_C_ucProcedureReturnStateRefused 2  /* changement d'état refusé (supposé)
                                               * EN: state change refused (assumed) */

#define AI_C_eProcChangeActionWithTransition 78 /* 78 : transition demandée (supposé)
                                                 * EN: 78: transition requested (assumed) */
#define AI_C_eProcChangeActionWithParam 80    /* 80 : un argument octet de plus | EN: 80: one more byte argument */
#define AI_C_eProcChangeActionFrameFirst 81   /* 81..84 : un entier de plus | EN: 81..84: one more integer */
#define AI_C_eProcChangeActionFrameReal 85    /* 85..88 : un entier et un réel de plus
                                               * EN: 85..88: one more integer and one more float */
#define AI_C_eProcChangeAction867 867         /* un entier, mode 1 | EN: one integer, mode 1 */
#define AI_C_eProcChangeAction868 868         /* un entier, mode 2 | EN: one integer, mode 2 */
#define AI_C_eProcChangeAction869 869         /* un entier, drapeau AI_g_bChangeActionFlag pendant l'appel
                                               * EN: one integer, flag AI_g_bChangeActionFlag during the call */
#define AI_C_eProcTurnToPoint 147             /* vers un point exprimé dans le repère d'un acteur
                                               * EN: toward a point expressed in an actor's frame */
#define AI_C_eProcTurnToPerso 148             /* vers un acteur | EN: toward an actor */
#define AI_C_eProcToggleCinemascopeOn 565
#define AI_C_eProcToggleCinemascopeOff 566
#define AI_C_eProcSetCinemascopeRatio 567
#define AI_C_eProcILStatus 563
#define AI_C_eProcILColors 564
#define AI_C_eProcSetDiscreetSpeed 458
#define AI_C_eProcPS2SetLanguage 560
#define AI_C_eProcShadowRecLevel 557
#define AI_C_eProcShadowClosed 558
#define AI_C_eProcShadowDynamic 559
#define AI_C_eProcOutlinePerso 465
#define AI_C_eProcOutlineSO 466
#define AI_C_eProcSubAnimAdd 550
#define AI_C_eProcSubAnimAddFrame 551
#define AI_C_eProcSubAnimAddMode 552
#define AI_C_eProcSubAnimAddFrameMode3 553
#define AI_C_eProcSubAnimRemove 554
#define AI_C_eProcSubAnimCustomBit 555
#define AI_C_eProcSubAnimStopAtEnd 556

#define AI_C_ulDsgVarTypeComport 10           /* variable de type comportement / macro (supposé)
                                               * EN: variable of behavior / macro type (assumed) */
#define AI_C_ulDrawMaskDynShadow 0x200u       /* bit de lDrawModeMask : ombre dynamique (supposé)
                                               * EN: bit of lDrawModeMask: dynamic shadow (assumed) */

/* Changement de mécanique après un changement d'état réussi : carte d'identité de l'état, si elle diffère
 * EN: Change of mechanics after a successful state change: identity card of the state, if it differs */
static void fn_vUpdateMechanicsIdCard(HIE_tdstSuperObject *hPerso, tdstState *p_stState)
{
    void *p_stDynam = M_hEngineObject(hPerso)->h_Dynam;
    DNM_stDynamics *p_stDynamics;
    void *p_stIdCard;

    if (p_stDynam == NULL)
        return;
    p_stDynamics = fn_p_stDynamGetDynamics(p_stDynam);
    if (p_stDynamics == NULL)
        return;
    p_stIdCard = fn_hGetStateMechanicsIdCard(p_stState);
    if (p_stIdCard != p_stDynamics->m_pCurrentIdCard)   /* +0x04 : carte d'identité courante
                                                         * EN: +0x04: current identity card */
        DNM_fn_vChangeIdCard(p_stDynamics, p_stIdCard);
}

/* 0x53530 — passe à un état choisi au hasard parmi ceux de l'action ; échec : la procédure le signale
 * EN: switches to a state chosen at random among those of the action; failure: the procedure signals it */
tdstNodeInterpret *fn_p_stChangeActionRandomProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    tdstState *p_stState;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stState = (tdstState *)stParam.uParam.pValue;
    if ((ubiU8)PLA_fn_bSetNewStateWithRandom(hSO, p_stState) != 0)
        fn_vUpdateMechanicsIdCard(hSO, p_stState);
    else
        fn_vSetProcedureActionReturn(AI_C_ucProcedureReturnStateRefused);
    return p_stNode;
}

/* 0x53640 — change l'état (action) du personnage de l'ultra-opérateur, avec arguments selon la variante
 * EN: changes the state (action) of the ultra-operator's character, with arguments according to the variant */
tdstNodeInterpret *fn_p_stChangeActionProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    ubiU8 *p_bFlag = &AI_g_bChangeActionFlag;
    MTH_tdxReal xFrame = 0.0f;
    ubiU32 ulFrame = 0;
    ubiU8 ucMode = 0, ucParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    tdstState *p_stState;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stState = (tdstState *)stParam.uParam.pValue;
    if (eProcId == AI_C_eProcChangeAction869 ||
        (eProcId >= AI_C_eProcChangeActionFrameFirst && eProcId < AI_C_eProcChangeActionFrameReal)) {
        if (eProcId == AI_C_eProcChangeAction869)
            *p_bFlag = 1;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ulFrame = stParam.uParam.lValue;
    } else if (eProcId >= AI_C_eProcChangeActionFrameReal && eProcId < AI_C_eProcChangeActionFrameReal + 4) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ulFrame = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        xFrame = stParam.uParam.xValue;
    } else if (eProcId == AI_C_eProcChangeAction867) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ulFrame = stParam.uParam.lValue;
        ucMode = 1;
    } else if (eProcId == AI_C_eProcChangeAction868) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ulFrame = stParam.uParam.lValue;
        ucMode = 2;
    }
    if (eProcId == AI_C_eProcChangeActionWithParam) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucParam = (ubiU8)stParam.uParam.lValue;
    } else {
        ucParam = 0;
    }
    if ((ubiU8)PLA_fn_bSetNewState(hPerso, p_stState, eProcId == AI_C_eProcChangeActionWithTransition, ucParam, 0,
                                   ulFrame, xFrame, ucMode) != 0)
        fn_vUpdateMechanicsIdCard(hPerso, p_stState);
    else
        fn_vSetProcedureActionReturn(AI_C_ucProcedureReturnStateRefused);
    *p_bFlag = 0;
    return p_stNode;
}

/* 0x538a0 — tourne le personnage vers un acteur (148) ou vers un point du repère d'un acteur (147)
 * EN: turns the character toward an actor (148) or toward a point of an actor's frame (147) */
tdstNodeInterpret *fn_p_stTurnPersoProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    HIE_tdstSuperObject *hTarget;
    void *p_stDynam, *p_stDynamics;
    MTH3D_tdstVector stPersoPos, stDirection;
    MTH_tdxReal xX, xY;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hTarget = AI_fn_hGetParamSuperObject(&stParam);
    p_stDynam = M_hEngineObject(hPerso)->h_Dynam;
    if (p_stDynam == NULL)
        return p_stNode;
    p_stDynamics = fn_p_stDynamGetDynamics(p_stDynam);
    if (p_stDynamics == NULL)
        return p_stNode;
    R3_CopyWord(&stPersoPos.xX, &AI_M_pstTranslation(AI_M_hGlobalMatrix(hPerso))->xX);
    R3_CopyWord(&stPersoPos.xY, &AI_M_pstTranslation(AI_M_hGlobalMatrix(hPerso))->xY);
    R3_CopyWord(&stPersoPos.xZ, &AI_M_pstTranslation(AI_M_hGlobalMatrix(hPerso))->xZ);
    if (eProcId == AI_C_eProcTurnToPoint) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        xX = AI_fn_xGetRealParam(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        xY = AI_fn_xGetRealParam(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        stDirection.xX = xX;
        stDirection.xY = xY;
        stDirection.xZ = AI_fn_xGetRealParam(&stParam);
        MAT_fn_vApplyOnVertex(&stDirection, AI_M_hGlobalMatrix(hTarget), &stDirection);
    } else if (eProcId == AI_C_eProcTurnToPerso) {
        MTH3D_tdstVector *p_stTargetPos = AI_M_pstTranslation(AI_M_hGlobalMatrix(hTarget));

        R3_CopyWord(&stDirection.xX, &p_stTargetPos->xX);
        R3_CopyWord(&stDirection.xY, &p_stTargetPos->xY);
        R3_CopyWord(&stDirection.xZ, &p_stTargetPos->xZ);
    } else {
        return p_stNode;
    }
    stDirection.xY = stDirection.xY - stPersoPos.xY;
    stDirection.xZ = stDirection.xZ - stPersoPos.xZ;
    stDirection.xX = stDirection.xX - stPersoPos.xX;
    MEC_vTurnAbsolute(p_stDynamics, &stDirection);
    return p_stNode;
}

/* 0x55060 — rapport du cinémascope (567) ; l'erreur « procédure inattendue » est toujours signalée
 * EN: cinemascope ratio (567); the "unexpected procedure" error is always reported */
tdstNodeInterpret *fn_p_stSetCinemascopeRatio(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (eProcId == AI_C_eProcSetCinemascopeRatio)
        fn_vSetCinemascopeRatio(stParam.uParam.lValue);
    fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmProcedureNotFound, NULL);
    return p_stNode;
}

/* 0x55120 — cinémascope actif (565) ou non (566) | EN: cinemascope active (565) or not (566) */
tdstNodeInterpret *fn_p_stToggleCinemascope(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    (void)hSO;
    switch (p_stNode[-1].lParam) {
    case AI_C_eProcToggleCinemascopeOn:
        fn_vToggleCinemascope(1);
        break;
    case AI_C_eProcToggleCinemascopeOff:
        fn_vToggleCinemascope(0);
        break;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmProcedureNotFound, NULL);
        break;
    }
    return p_stNode;
}

/* Copie d'un vecteur composante par composante (lfs / stfs)
 * EN: Component-by-component copy of a vector (lfs / stfs) */
static void fn_vCopyVector(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc)
{
    p_stDst->xX = p_stSrc->xX;
    p_stDst->xY = p_stSrc->xY;
    p_stDst->xZ = p_stSrc->xZ;
}

/* 0x551f0 — éclairage interne du personnage : état (563) ou couleurs ambiante, direction et couleur de la
 * lumière parallèle (564)
 * EN: internal lighting of the character: state (563) or ambient colors, direction and color of the parallel
 * light (564) */
tdstNodeInterpret *fn_p_stCode4InternalLights(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);

    switch (eProcId) {
    case AI_C_eProcILStatus:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        hPerso->lIL_Status = stParam.uParam.lValue;
        break;
    case AI_C_eProcILColors:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vCopyVector(&hPerso->stIL_AmbientColor, &stParam.uParam.stVector);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vCopyVector(&hPerso->stIL_ParallelDirection, &stParam.uParam.stVector);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vCopyVector(&hPerso->stIL_ParallelColor, &stParam.uParam.stVector);
        break;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmProcedureNotFound, NULL);
        break;
    }
    return p_stNode;
}

/* 0x553a0 — appelle la macro rangée dans une variable du concepteur de type comportement, si elle fait
 * partie des macros du modèle ; sinon saute la référence
 * EN: calls the macro stored in a designer variable of behavior type, if it is one of the model's macros;
 * otherwise skips the reference */
tdstNodeInterpret *fn_p_stCallSubRoutine(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiU8 ucType = p_stNode->ucType;
    HIE_tdstSuperObject *hPerso;
    AI_tdstMind *p_stMind;
    tdstDsgVarInfo *p_stInfo;
    void *p_vVar;
    tdstMacro *p_stMacro;
    tdstListOfMacro *p_stList;
    ubiU8 i, ucNb;

    if (ucType != AI_C_ucNodeTypeDsgVarRef)
        return p_stNode + 1;
    /* (la forme « perso.variable », type 2, est prévue par le code mais exclue par le test précédent)
     * EN: (the "perso.variable" form, type 2, is provided for by the code but excluded by the preceding test) */
    hPerso = hSO;
    p_stMind = M_hEngineObject(hPerso)->h_Brain->p_stMind;
    p_stInfo = AI_fn_p_stGetDsgVarInfo(p_stMind->p_stDsgMem, p_stNode->lParam);
    if (p_stInfo->eDsgVarTypeId != AI_C_ulDsgVarTypeComport)
        return p_stNode + 2;
    p_vVar = p_stMind->p_stDsgMem->p_cDsgMemBuffer + p_stInfo->ulOffsetInDsgMem;
    fn_ucGetDsgVarComport(p_vVar, (ubiU8)p_stNode->lParam, &stParam);
    p_stMacro = *(tdstMacro **)p_vVar;
    p_stList = p_stMind->p_stAIModel->p_stListOfMacro;
    ucNb = p_stList->ucNbMacro;
    for (i = 0; i < ucNb; i++) {
        if (&p_stList->p_stMacro[i] == p_stMacro)
            return fn_p_stEvalSubRoutine(hSO, p_stNode, &stParam, p_stMacro);
    }
    return p_stNode + 2;
}

/* 0x55540 — vitesse discrète (458) | EN: discrete speed (458) */
tdstNodeInterpret *fn_p_stSetDiscreetSpeed(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdst3dData *p_st3dData = AI_fn_p_stRead3dData(AI_fn_hGetProcedurePerso(hSO, eProcId));

    if (eProcId == AI_C_eProcSetDiscreetSpeed) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_st3dData->bDiscreetSpeed = (ubiU8)stParam.uParam.lValue;
    } else {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmProcedureNotFound, NULL);
    }
    return p_stNode;
}

/* 0x55640 — langue (version PS2) : argument évalué, sans effet
 * EN: language (PS2 version): argument evaluated, no effect */
tdstNodeInterpret *fn_p_stPS2SetLanguageProc(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};

    if (p_stNode[-1].lParam == AI_C_eProcPS2SetLanguage)
        return fn_p_stEvalTree(hSO, p_stNode, &stParam);
    fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmProcedureNotFound, NULL);
    return p_stNode;
}

/* 0x556f0 — ombre : niveau de récursion (557, au moins 1), fermeture (558), ombre dynamique (559)
 * EN: shadow: recursion level (557, at least 1), closing (558), dynamic shadow (559) */
tdstNodeInterpret *fn_p_stSHWSetDynShadow(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    tdst3dData *p_st3dData = AI_fn_p_stRead3dData(hPerso);
    ubiU8 ucValue;

    switch (eProcId) {
    case AI_C_eProcShadowRecLevel:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucValue = (ubiU8)stParam.uParam.lValue;
        p_st3dData->ucShadowRecLevel = ucValue < 1 ? 1 : ucValue;
        break;
    case AI_C_eProcShadowClosed:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_st3dData->ucIsShadowClosed = (ubiU8)stParam.uParam.lValue;
        break;
    case AI_C_eProcShadowDynamic:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        if ((ubiU8)stParam.uParam.lValue != 0)
            hPerso->lDrawModeMask |= AI_C_ulDrawMaskDynShadow;
        else
            hPerso->lDrawModeMask &= ~AI_C_ulDrawMaskDynShadow;
        break;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmProcedureNotFound, NULL);
        break;
    }
    return p_stNode;
}

/* 0x55890 — contour d'un personnage (465 : ultra-opérateur ; 466 : super-objet en argument) : mode, puis
 * couleur rouge, vert, bleu
 * EN: outline of a character (465: ultra-operator; 466: superobject as argument): mode, then red, green, blue
 * color */
tdstNodeInterpret *fn_p_stSetOutlineMode(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = NULL;
    ubiU8 ucMode;
    ubiU32 ulRed, ulGreen;

    if (eProcId == AI_C_eProcOutlinePerso) {
        fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetProcedureUltraOperator(eProcId), hSO, &hPerso);
    } else if (eProcId == AI_C_eProcOutlineSO) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        hPerso = stParam.uParam.hSuperObject;
    } else {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmProcedureNotFound, NULL);
        return p_stNode;
    }
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ucMode = (ubiU8)stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulRed = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulGreen = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    HIE_fn_SO_vSetOutLineMode(hPerso, ucMode, (ubiU32)stParam.uParam.lValue | (ulRed << 16 | ulGreen << 8));
    return p_stNode;
}

/* 0x55a10 — exclut un acteur des recherches (supposé) | EN: excludes an actor from searches (assumed) */
tdstNodeInterpret *fn_p_stSetCharacterMaskedForResearch(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    fn_vSetCharacterMaskedForResearch(AI_fn_hGetParamSuperObject(&stParam));
    return p_stNode;
}

/* 0x55dc0 — sous-animations du personnage (premier argument : numéro de la sous-animation)
 * EN: sub-animations of the character (first argument: sub-animation number) */
tdstNodeInterpret *fn_p_stSubAnimProc(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    ubiU32 ulSubAnim, ulArg;
    ubiU8 bFlag;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulSubAnim = stParam.uParam.lValue;
    switch (eProcId) {
    case AI_C_eProcSubAnimAdd:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        bFlag = stParam.uParam.lValue != 0;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vAddSubAnimation(hPerso, ulSubAnim, bFlag, stParam.uParam.lValue, 0, 0.0f);
        break;
    case AI_C_eProcSubAnimAddMode:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        bFlag = stParam.uParam.lValue != 0;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ulArg = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vAddSubAnimation(hPerso, ulSubAnim, bFlag, ulArg, (ubiU8)stParam.uParam.lValue, 0.0f);
        break;
    case AI_C_eProcSubAnimAddFrame:
    case AI_C_eProcSubAnimAddFrameMode3:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        bFlag = stParam.uParam.lValue != 0;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ulArg = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vAddSubAnimation(hPerso, ulSubAnim, bFlag, ulArg, eProcId == AI_C_eProcSubAnimAddFrame ? 0 : 3,
                            stParam.uParam.xValue);
        break;
    case AI_C_eProcSubAnimRemove:
        fn_vRemoveSubAnimation(hPerso, ulSubAnim);
        break;
    case AI_C_eProcSubAnimStopAtEnd:
        fn_vStopSubAnimationAtEnd(hPerso, ulSubAnim);
        break;
    case AI_C_eProcSubAnimCustomBit:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ulArg = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vSetCustombitSubAnim(hPerso, ulSubAnim, ulArg, stParam.uParam.lValue);
        break;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmProcedureNotFound, NULL);
        break;
    }
    return p_stNode;
}
