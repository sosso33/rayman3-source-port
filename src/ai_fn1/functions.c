/*
 * functions.c — fonctions de l'IA : fn_p_stXxx(hSO, p_stNode, p_stParam) rend une valeur dans *p_stParam et le
 * nœud qui suit ses arguments. Son, options, sauvegarde, manettes, éclairage.
 * EN: functions.c — AI functions: fn_p_stXxx(hSO, p_stNode, p_stParam) returns a value in *p_stParam and the
 * node that follows its arguments. Sound, options, save, gamepads, lighting.
 */
#include "ai_fn1.h"

#define M_FuncId(p_stNode) ((p_stNode)[-1].lParam)

extern AI_tdstFunctionTableEntry AI_g_a_stFunctionTable[];
extern ubiS32 SND_g_lObjectTypeVoice;
extern ubiS32 SND_g_lObjectTypeSound;
extern ubiS32 SND_g_lObjectTypeMenu;
extern ubiS32 SND_g_lObjectTypeAmbiance;
extern ubiS32 SND_g_lObjectTypeMusic;
extern ubiS32 GAM_g_lSoundLineVoice;
extern ubiS32 GAM_g_lSoundLineSound;
extern ubiS32 GAM_g_lSoundLineMusic;
extern ubiS32 GAM_g_lSoundLineAmbiance;
extern ubiS32 GAM_g_lSoundLineMenu;

/* Valeur entière d'un paramètre : un réel est tronqué | EN: Integer value of a parameter: a float is truncated */
static ubiS32 fn_lGetParamAsInteger(tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        return R3_FloatToS32(p_stParam->uParam.xValue);
    return p_stParam->uParam.lValue;
}

static void fn_vSetInteger(tdstGetSetParam *p_stParam, ubiS32 lValue)
{
    p_stParam->uParam.lValue = lValue;
    p_stParam->eType = AI_C_eGetSetTypeBoolean;
}

/* 0x38320 — marqueur de l'emplacement de musique n (436 ; n de 1 au nombre d'emplacements)
 * EN: marker of music slot n (436; n from 1 to the number of slots) */
tdstNodeInterpret *fn_p_stMusicMarkerSlotControlFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                         tdstGetSetParam *p_stParam)
{
    ubiS32 lSlot;

    if (M_FuncId(p_stNode) != 436) {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownFunctionId, NULL);
        return p_stNode;
    }
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    lSlot = fn_lGetParamAsInteger(p_stParam) - 1;
    if (lSlot < SND_fn_iGetNbMusicMarkerSlots() && lSlot >= 0) {
        p_stParam->uParam.pValue = SND_fn_p_stGetMusicMarkerSlots()[lSlot].szMarker;
        p_stParam->eType = AI_C_eGetSetTypeString;
    }
    return p_stNode;
}

/* 0x38460 */
tdstNodeInterpret *fn_p_stIsSoundPlaying(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                         tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stEvent;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stEvent);
    /* la référence d'événement est un pointeur en natif : pValue (lValue tronquait l'adresse ; même lwz en 32 bits)
     * EN: the event reference is a pointer on native: pValue (lValue truncated the address; same lwz on 32 bits) */
    fn_vSetInteger(p_stParam, SND_fn_bIsSoundPlaying((R3_uintptr_t)stEvent.uParam.pValue));
    return p_stNode;
}

/* 0x38530 — volume d'une ligne de son : bruitages (430), voix (431), musique (432), ambiance (433), menus (434)
 * EN: volume of a sound line: sound effects (430), voices (431), music (432), ambience (433), menus (434) */
tdstNodeInterpret *fn_p_stOptionGetTypeVolume(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                              tdstGetSetParam *p_stParam)
{
    ubiS32 lLine;

    (void)hSO;
    switch (M_FuncId(p_stNode)) {
    case 430: lLine = GAM_g_lSoundLineSound; break;
    case 431: lLine = GAM_g_lSoundLineVoice; break;
    case 432: lLine = GAM_g_lSoundLineMusic; break;
    case 433: lLine = GAM_g_lSoundLineAmbiance; break;
    case 434: lLine = GAM_g_lSoundLineMenu; break;
    default: lLine = -1; break;
    }
    fn_vSetInteger(p_stParam, SND_fn_s32GetVolumeLineSound(lLine));
    return p_stNode;
}

/* 0x38660 — état d'un son (poignée donnée) d'un type : voix (425), bruitage (426), ambiance (427),
 * musique (428), menus (429, supposé)
 * EN: state of a sound (given handle) of a type: voice (425), sound effect (426), ambience (427),
 * music (428), menus (429, assumed) */
tdstNodeInterpret *fn_p_stOptionGetHandleState(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                               tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stHandle;
    ubiS32 lType;

    switch (M_FuncId(p_stNode)) {
    case 425: lType = SND_g_lObjectTypeVoice; break;
    case 426: lType = SND_g_lObjectTypeSound; break;
    case 427: lType = SND_g_lObjectTypeAmbiance; break;
    case 428: lType = SND_g_lObjectTypeMusic; break;
    case 429: lType = SND_g_lObjectTypeMenu; break;
    default: lType = -1; break;
    }
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stHandle);
    fn_vSetInteger(p_stParam, SND_fn_s32GetSoundHandleState((R3_intptr_t)hSO, lType, stHandle.uParam.lValue));
    return p_stNode;
}

/* 0x387c0 */
tdstNodeInterpret *fn_p_stOptionGetHandle(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                          tdstGetSetParam *p_stParam)
{
    (void)hSO;
    fn_vSetInteger(p_stParam, SND_fn_hGetCurrentSoundHandle());
    return p_stNode;
}

/* 0x38970 — « ultra-opérateur » de la fonction (octet de drapeaux de la table des fonctions)
 * EN: "ultra-operator" of the function (flag byte of the function table) */
ubiU8 fn_ucGetFunctionUltraOperator(ubiS32 eFuncId)
{
    return AI_g_a_stFunctionTable[eFuncId].ucFlags;
}

/* 0x38a50 */
tdstNodeInterpret *fn_p_st_AGO_GetHandle(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                         tdstGetSetParam *p_stParam)
{
    (void)hSO;
    fn_vSetInteger(p_stParam, AGO3_dwGetLastHandle());
    return p_stNode;
}

/* 0x38c00 — formatage de la carte mémoire : sans objet (rend 0)
 * EN: memory card formatting: not applicable (returns 0) */
tdstNodeInterpret *fn_p_st_FormatMC(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                    tdstGetSetParam *p_stParam)
{
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    fn_vSetInteger(p_stParam, 0);
    return p_stNode;
}

/* 0x38cb0 — carte mémoire valide : rend la valeur de l'argument
 * EN: memory card valid: returns the value of the argument */
tdstNodeInterpret *fn_p_stIsMcValid(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                    tdstGetSetParam *p_stParam)
{
    return fn_p_stEvalTree(hSO, p_stNode, p_stParam);
}

/* 0x38d40 */
tdstNodeInterpret *fn_p_st_SFX_IsWaterCirclesPossible(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                      tdstGetSetParam *p_stParam)
{
    (void)hSO;
    fn_vSetInteger(p_stParam, (ubiS32)WAT_bTestCaps(NULL));
    return p_stNode;
}

/* 0x38e10 */
tdstNodeInterpret *fn_p_st_SFX_IsLightReflectionPossible(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                         tdstGetSetParam *p_stParam)
{
    (void)hSO;
    fn_vSetInteger(p_stParam, (ubiS32)GLI_DX8_fn_bLightReflectionTestCaps(NULL));
    return p_stNode;
}

/* 0x39080 — position déformée par l'effet sinusoïdal | EN: position deformed by the sine effect */
tdstNodeInterpret *fn_p_st_SinusEffect_GetPosition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                   tdstGetSetParam *p_stParam)
{
    MTH3D_tdstVector stPosition;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    stPosition.xX = p_stParam->uParam.stVector.xX;
    stPosition.xY = p_stParam->uParam.stVector.xY;
    stPosition.xZ = p_stParam->uParam.stVector.xZ;
    GLI_vSinusEffetOn3DVertex(&stPosition, &stPosition);
    R3_CopyWord(&p_stParam->uParam.stVector.xX, &stPosition.xX);
    R3_CopyWord(&p_stParam->uParam.stVector.xY, &stPosition.xY);
    R3_CopyWord(&p_stParam->uParam.stVector.xZ, &stPosition.xZ);
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return p_stNode;
}

/* 0x39180 — déclare au moniteur la variable de conception donnée (de soi-même ou d'un perso donné), sous le nom
 * donné ; rend l'identifiant du moniteur
 * EN: declares to the monitor the given design variable (of oneself or of a given character), under the given
 * name; returns the identifier of the monitor */
tdstNodeInterpret *fn_p_stMonitoringSetVariable(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hPerso;
    tdstGetSetParam stName;
    tdstDsgMem *p_stDsgMem;
    ubiU8 bOtherPerso;
    ubiU8 ucVar;
    char *szName;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stName);
    szName = fn_szGetStringFromTextOrStringParam(&stName);
    bOtherPerso = p_stNode->ucType == 2;
    if (bOtherPerso)
        p_stNode = fn_p_stOperatorGetPerso(hSO, p_stNode + 1, &hPerso);
    if (!bOtherPerso)
        hPerso = hSO;
    ucVar = (ubiU8)p_stNode->lParam;
    p_stDsgMem = M_hEngineObject(hPerso)->h_Brain->p_stMind->p_stDsgMem;
    fn_vSetInteger(p_stParam,
                   fn_wBbDeclareVariable2Monitor(p_stDsgMem->p_cDsgMemBuffer
                                                     + (*p_stDsgMem->p_p_stDsgVar)->p_stDsgVarInfo[ucVar].ulOffsetInDsgMem,
                                                 4, szName, 1));
    return p_stNode + 1;
}

/* 0x39630 — identifiant de transition du secteur de la caméra protégée
 * EN: transition identifier of the sector of the protected camera */
tdstNodeInterpret *fn_p_stGetTransitionSectorIDFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                        tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hSector = GAM_fn_hGetCurrentSector(GAM_g_stEngineStructure.hDebugCamera);

    (void)hSO;
    fn_vSetInteger(p_stParam, ((AI_tdstSector *)hSector->hLinkedObject)->lTransitionSectorId);
    return p_stNode;
}

/* 0x39710 — sauvegarde : valeur unique (128, l'élément est ensuite retiré), valeur d'indice donné (129),
 * nombre de sauvegardes (130)
 * EN: save: single value (128, the element is then removed), value of given index (129),
 * number of saves (130) */
tdstNodeInterpret *fn_p_stSAV2SaveFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                           tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    tdstGetSetParam stParam;
    char *szName = NULL;

    if (eFuncId != 130) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        szName = fn_szGetStringFromTextOrStringParam(&stParam);
    }
    switch (eFuncId) {
    case 128:
        SAV2_fn_xGetASingleValue(szName, p_stParam);
        SAV2_fn_vDeletePipelineElement(szName);
        break;
    case 129:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        SAV2_fn_xGetAValueAtIndex(szName, fn_lGetParamAsInteger(&stParam), p_stParam);
        break;
    case 130:
        fn_vSetInteger(p_stParam, SAV2_fn_ucGetNumberOfExistingSave());
        break;
    }
    return p_stNode;
}

/* 0x399c0 — manette n (au-delà de 15 : 0) : vecteur global (114), axes horizontal (115) et vertical (116),
 * force analogique (117), vraie force (118), angle (119), secteur (120)
 * EN: gamepad n (above 15: 0): global vector (114), horizontal (115) and vertical (116) axes,
 * analog force (117), true force (118), angle (119), sector (120) */
tdstNodeInterpret *fn_p_st_PAD2_Function(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                         tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    tdstGetSetParam stPad;
    MTH3D_tdstVector stVector;
    ubiU8 ucPad;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stPad);
    ucPad = (ubiU8)stPad.uParam.lValue;
    if (ucPad > 15)
        ucPad = 0;
    switch (eFuncId) {
    case 114:
        IPT_fn_vGetGlobalVectorForPadNumber(ucPad, &stVector);
        R3_CopyWord(&p_stParam->uParam.stVector.xX, &stVector.xX);
        R3_CopyWord(&p_stParam->uParam.stVector.xY, &stVector.xY);
        R3_CopyWord(&p_stParam->uParam.stVector.xZ, &stVector.xZ);
        p_stParam->eType = AI_C_eGetSetTypeVector;
        break;
    case 115:
        fn_vSetInteger(p_stParam, IPT_fn_vGetHAxisForPadNumber(ucPad));
        break;
    case 116:
        fn_vSetInteger(p_stParam, IPT_fn_wGetVAxisForPadNumber(ucPad));
        break;
    case 117:
        p_stParam->uParam.xValue = IPT_fn_xGetAnalogForceForPadNumber(ucPad);
        p_stParam->eType = AI_C_eGetSetTypeReal;
        break;
    case 118:
        p_stParam->uParam.xValue = IPT_fn_xGetTrueAnalogForceForPadNumber(ucPad);
        p_stParam->eType = AI_C_eGetSetTypeReal;
        break;
    case 119:
        p_stParam->uParam.xValue = IPT_fn_xGetRotationAngleForPadNumber(ucPad);
        p_stParam->eType = AI_C_eGetSetTypeReal;
        break;
    case 120:
        fn_vSetInteger(p_stParam, IPT_fn_xGetSectorForPadNumber(ucPad));
        break;
    }
    return p_stNode;
}

/* 0x39b60 — indice de la table d'éclairage (RLI) nommée (113) | EN: index of the named lighting (RLI) table (113) */
tdstNodeInterpret *fn_p_st_RLIFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                       tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stName;

    if (M_FuncId(p_stNode) != 113)
        return p_stNode;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stName);
    fn_vSetInteger(p_stParam, IPO_fn_ucGetRLITableIndex(fn_szGetStringFromTextOrStringParam(&stName)));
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
ubiS32 SND_g_lObjectTypeMenu = -1;   /* données+0x12138 */
#endif /* R3_NATIVE */
