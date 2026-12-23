/*
 * proc_custom.c — procédures de l'IA : communication de collision (« collider »), couleur des textes, valeurs
 * et bits personnalisés d'un acteur, rotation autour de l'axe Z.
 * EN: proc_custom.c — AI procedures: collision communication ("collider"), text color, custom values and bits
 * of an actor, rotation around the Z axis.
 */
#include "ai_fn2.h"

#define AI_C_lNbColliderSlots 2
#define AI_C_eProcColliderType 254
#define AI_C_eProcColliderActor 255
#define AI_C_eProcColliderVector 256
#define AI_C_eProcColliderReal 257
#define AI_C_xColorScale 255.0f
#define AI_C_eProcCustomFloat 191
#define AI_C_eProcCustomLong 192
#define AI_C_eProcCustomVector 193
#define AI_C_eProcCustomBit 188               /* bit n° (à partir de 1) des custom bits puis des AI custom bits
                                               * EN: bit no. (from 1) of the custom bits then of the AI custom bits */
#define AI_C_eProcCustomBitsMask 189          /* bits masqués des custom bits | EN: masked bits of the custom bits */
#define AI_C_eProcAICustomBitsMask 190        /* bits masqués des AI custom bits
                                               * EN: masked bits of the AI custom bits */
#define AI_C_eProcTurnPerSecond 145           /* angle en degrés par seconde (multiplié par la durée de la trame)
                                               * EN: angle in degrees per second (multiplied by the frame duration) */
#define AI_C_eProcTurn 146                    /* angle en degrés | EN: angle in degrees */
#define AI_C_xDegToRad 0.01745329238474369f
#define AI_C_xMilli 0.0010000000474974513f

/* 0x64970 — remet à zéro la communication de collision du personnage (type, priorité, acteurs, vecteurs,
 * réels)
 * EN: resets the character's collision communication to zero (type, priority, actors, vectors, floats) */
tdstNodeInterpret *fn_p_stCollideReinitCommunicationProc(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    HIE_tdstSuperObject *hPerso = hSO;
    void *p_stCollSet;
    MTH3D_tdstVector stZero;
    ubiS16 i;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetProcedureUltraOperator(p_stNode[-1].lParam), hSO, &hPerso);
    p_stCollSet = M_hEngineObject(hPerso)->h_CollSet;
    fn_vCollSetSetColliderType(p_stCollSet, 0);
    fn_vCollSetSetColliderPriority(p_stCollSet, 0);
    for (i = 0; i < AI_C_lNbColliderSlots; i++)
        fn_vCollSetSetColliderActor(p_stCollSet, i, NULL);
    for (i = 0; i < AI_C_lNbColliderSlots; i++) {
        stZero.xX = 0.0f;
        stZero.xY = 0.0f;
        stZero.xZ = 0.0f;
        fn_vCollSetSetColliderVector(p_stCollSet, i, &stZero);
    }
    for (i = 0; i < AI_C_lNbColliderSlots; i++)
        fn_vCollSetSetColliderReal(p_stCollSet, i, 0.0f);
    return p_stNode;
}

/* 0x64af0 — communication de collision (arguments : priorité, puis type (254) ou n° et acteur, vecteur ou
 * réel (255..257)) ; ignorée si la priorité est inférieure à la priorité courante
 * EN: collision communication (arguments: priority, then type (254) or no. and actor, vector or float
 * (255..257)); ignored if the priority is lower than the current priority */
tdstNodeInterpret *fn_p_stCollideCommunicationProc(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = hSO;
    void *p_stCollSet;
    ubiU8 ucPriority;
    ubiS16 wSlot = -1;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetProcedureUltraOperator(eProcId), hSO, &hPerso);
    p_stCollSet = M_hEngineObject(hPerso)->h_CollSet;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ucPriority = (ubiU8)stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (eProcId < AI_C_eProcColliderType || eProcId > AI_C_eProcColliderReal)
        return p_stNode;
    if (eProcId != AI_C_eProcColliderType) {
        wSlot = (ubiS16)stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    }
    if (p_stCollSet == NULL)
        return p_stNode;
    if (ucPriority < (ubiU8)fn_ucCollSetGetColliderPriority(p_stCollSet))
        return p_stNode;
    fn_vCollSetSetColliderPriority(p_stCollSet, ucPriority);
    switch (eProcId) {
    case AI_C_eProcColliderType:
        fn_vCollSetSetColliderType(p_stCollSet, (ubiU8)stParam.uParam.lValue);
        break;
    case AI_C_eProcColliderActor:
        fn_vCollSetSetColliderActor(p_stCollSet, wSlot,
                                    stParam.uParam.hSuperObject != NULL ? AI_fn_hGetParamSuperObject(&stParam) : NULL);
        break;
    case AI_C_eProcColliderVector:
        fn_vCollSetSetColliderVector(p_stCollSet, wSlot, &stParam.uParam.stVector);
        break;
    case AI_C_eProcColliderReal:
        fn_vCollSetSetColliderReal(p_stCollSet, wSlot, AI_fn_xGetRealParam(&stParam));
        break;
    }
    return p_stNode;
}

/* 0x65410 — couleur par défaut des textes (trois entiers de 0 à 255)
 * EN: default text color (three integers from 0 to 255) */
tdstNodeInterpret *fn_p_stChangeTextDefaultColor(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    MTH_tdxReal xRed, xGreen;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xRed = (MTH_tdxReal)stParam.uParam.lValue / AI_C_xColorScale;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xGreen = (MTH_tdxReal)stParam.uParam.lValue / AI_C_xColorScale;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    TXT_ChangeDefaultColor(xRed, xGreen, (MTH_tdxReal)stParam.uParam.lValue / AI_C_xColorScale);
    return p_stNode;
}

/* 0x65580 — valeur personnalisée n° (premier argument) d'un acteur : réel (191), entier (192), vecteur (193)
 * EN: custom value no. (first argument) of an actor: float (191), integer (192), vector (193) */
tdstNodeInterpret *fn_p_stCustomValuesProc(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    ubiS32 lIndex;
    MTH3D_tdstVector stVector;

    if (eProcId < AI_C_eProcCustomFloat || eProcId > AI_C_eProcCustomVector)
        return p_stNode;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lIndex = (ubiS16)stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    switch (eProcId) {
    case AI_C_eProcCustomFloat:
        fn_vStandardGameSetCustomFloatSO(hPerso, lIndex, stParam.uParam.xValue);
        break;
    case AI_C_eProcCustomLong:
        fn_vStandardGameSetCustomLongSO(hPerso, lIndex, stParam.uParam.lValue);
        break;
    case AI_C_eProcCustomVector:
        stVector.xX = stParam.uParam.stVector.xX;
        stVector.xY = stParam.uParam.stVector.xY;
        stVector.xZ = stParam.uParam.stVector.xZ;
        fn_vStandardGameSetCustomVectorSO(hPerso, lIndex, &stVector);
        break;
    }
    return p_stNode;
}

/* 0x65740 — bits personnalisés : un bit (188 ; n° 1 à 32 : custom bits, au-delà : AI custom bits) ou les bits
 * d'un masque (189 : custom bits, 190 : AI custom bits)
 * EN: custom bits: one bit (188; no. 1 to 32: custom bits, above: AI custom bits) or the bits of a mask (189:
 * custom bits, 190: AI custom bits) */
tdstNodeInterpret *fn_p_stCustomBitsProc(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    tdstStandardGame *p_stStdGame = AI_fn_p_vReadNow((void *const *)&M_hEngineObject(hPerso)->h_StandardGame);
    ubiS32 lBit;
    ubiU32 ulMask, ulBits, *p_ulBits;
    ubiU8 bValue;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (eProcId == AI_C_eProcCustomBit) {
        lBit = (ubiS16)(stParam.uParam.lValue - 1);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        bValue = stParam.uParam.lValue != 0;
        if (lBit < 32) {
            ulMask = AI_fn_ulShiftLeft(1, lBit);
            p_ulBits = &p_stStdGame->ulCustomBits;
        } else {
            ulMask = AI_fn_ulShiftLeft(1, lBit - 32);
            p_ulBits = &p_stStdGame->ulAICustomBits;
        }
        *p_ulBits = bValue ? (*p_ulBits | ulMask) : (*p_ulBits & ~ulMask);
    } else if (eProcId == AI_C_eProcCustomBitsMask || eProcId == AI_C_eProcAICustomBitsMask) {
        ulMask = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_ulBits = eProcId == AI_C_eProcCustomBitsMask ? &p_stStdGame->ulCustomBits : &p_stStdGame->ulAICustomBits;
        ulBits = *p_ulBits;
        *p_ulBits = (ulBits & ~ulMask) | (stParam.uParam.lValue & ulMask);
    }
    return p_stNode;
}

/* 0x658f0 — rotation du personnage autour de l'axe Z (degrés ; 145 : par seconde)
 * EN: rotation of the character around the Z axis (degrees; 145: per second) */
tdstNodeInterpret *fn_p_stTurnProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    void *p_stDynam, *p_stDynamics;
    MTH_tdxReal xAngle;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xAngle = AI_fn_xGetRealParam(&stParam);
    p_stDynam = M_hEngineObject(hPerso)->h_Dynam;
    if (p_stDynam == NULL)
        return p_stNode;
    p_stDynamics = fn_p_stDynamGetDynamics(p_stDynam);
    if (p_stDynamics == NULL)
        return p_stNode;
    if (eProcId == AI_C_eProcTurnPerSecond) {
        xAngle = xAngle * AI_C_xDegToRad;
        xAngle = xAngle * (AI_C_xMilli * (MTH_tdxReal)GAM_g_stEngineStructure.ulUsefulDeltaTime);
        MEC_vTurnAroundZAxis(p_stDynamics, xAngle);
    } else if (eProcId == AI_C_eProcTurn) {
        MEC_vTurnAroundZAxis(p_stDynamics, xAngle * AI_C_xDegToRad);
    }
    return p_stNode;
}
