/*
 * functions7.c — fonctions de l'IA (suite) : tableaux de booléens, valeurs personnalisées, fréquences de
 * calcul, zones d'activation, hiérarchie, super-objets heurtés.
 * EN: functions7.c — AI functions (continued): boolean arrays, custom values, computation
 * frequencies, activation zones, hierarchy, superobjects hit.
 */
#include "ai_fn1.h"

#define M_FuncId(p_stNode) ((p_stNode)[-1].lParam)


static void fn_vSetInteger(tdstGetSetParam *p_stParam, ubiS32 lValue)
{
    p_stParam->uParam.lValue = lValue;
    p_stParam->eType = AI_C_eGetSetTypeBoolean;
}

static void fn_vSetFrequency(tdstGetSetParam *p_stParam, ubiU8 ucValue)
{
    p_stParam->uParam.lValue = ucValue;
    p_stParam->eType = AI_C_eGetSetTypeFrequency;
}

/* 0x40a80 — tableau de booléens rangé dans une variable de conception (mots de 32 bits) : bit n (340, n à
 * partir de 1) ; nombre de bits posés entre n1 et n2 inclus (341)
 * EN: boolean array stored in a design variable (32-bit words): bit n (340, n starting
 * at 1); number of bits set between n1 and n2 inclusive (341) */
tdstNodeInterpret *fn_p_GetBooleanInArray(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                          tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    AI_tdstMind *p_stMind;
    ubiU8 bOtherPerso = p_stNode->ucType == 2;
    ubiU8 ucVar;
    ubiU32 ulFirst, ulFirstWord, ulFirstBit;
    ubiU32 ulLast, ulLastWord, ulLastBit;
    ubiU32 ulWord, ulBit, ulFrom, ulTo, ulCount;

    if (bOtherPerso)
        p_stNode = fn_p_stOperatorGetPerso(hSO, p_stNode + 1, &hPerso);
    if (!bOtherPerso)
        hPerso = hSO;
    ucVar = (ubiU8)p_stNode->lParam;
    p_stMind = M_hEngineObject(hPerso)->h_Brain->p_stMind;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode + 1, p_stParam);
    ulFirst = p_stParam->uParam.lValue - 1;
    p_stParam->uParam.lValue = 0;
    ulFirstWord = ulFirst >> 5;
    ulFirstBit = ulFirst & 31;
    p_stParam->eType = AI_C_eGetSetTypeBoolean;
    switch (eFuncId) {
    case 340:
        if (fn_ucGetDsgVar(ucVar, (ubiU8)ulFirstWord, p_stMind, p_stParam) == 1)
            fn_vSetInteger(p_stParam, (p_stParam->uParam.lValue & (1u << ulFirstBit)) != 0);
        return p_stNode;
    case 341:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        ulLast = p_stParam->uParam.lValue - 1;
        ulLastWord = ulLast >> 5;
        ulLastBit = ulLast & 31;
        ulCount = 0;
        for (ulWord = ulFirstWord; ulWord <= ulLastWord; ulWord++) {
            if (fn_ucGetDsgVar(ucVar, (ubiU8)ulWord, p_stMind, p_stParam) != 1)
                continue;
            ulFrom = ulWord == ulFirstWord ? ulFirstBit : 0;
            ulTo = ulWord == ulLastWord ? ulLastBit : 31;
            for (ulBit = ulFrom; ulBit <= ulTo; ulBit++) {
                if (p_stParam->uParam.lValue & (1u << ulBit))
                    ulCount++;
            }
        }
        fn_vSetInteger(p_stParam, ulCount);
        return p_stNode;
    }
    fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownFunctionId, NULL);
    return p_stNode;
}

/* 0x41090 — valeurs personnalisées des données standard du perso : réel (343), entier (344), vecteur (345)
 * EN: custom values of the character's standard data: float (343), integer (344), vector (345) */
tdstNodeInterpret *fn_p_GetCustomValuesFunc(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                            tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    tdstGetSetParam stIndex;
    MTH3D_tdstVector stVector;
    ubiS32 lIndex;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId), hSO, &hPerso);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stIndex);
    lIndex = (ubiS16)stIndex.uParam.lValue;
    switch (eFuncId) {
    case 343:
        p_stParam->uParam.xValue = fn_xStandardGameGetCustomFloatSO(hPerso, lIndex);
        p_stParam->eType = AI_C_eGetSetTypeReal;
        return p_stNode;
    case 344:
        fn_vSetInteger(p_stParam, fn_lStandardGameGetCustomLongSO(hPerso, lIndex));
        return p_stNode;
    case 345:
        fn_vStandardGameGetCustomVectorSO(hPerso, lIndex, &stVector);
        R3_CopyWord(&p_stParam->uParam.stVector.xX, &stVector.xX);
        R3_CopyWord(&p_stParam->uParam.stVector.xY, &stVector.xY);
        R3_CopyWord(&p_stParam->uParam.stVector.xZ, &stVector.xZ);
        p_stParam->eType = AI_C_eGetSetTypeVector;
        return p_stNode;
    }
    fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownFunctionId, NULL);
    return p_stNode;
}

/* 0x41220 — fréquences de calcul du perso : collisions (337), données 3D +0x156 (338), +0x16a (339) ; 1 sans
 * données 3D
 * EN: computation frequencies of the character: collisions (337), 3D data +0x156 (338), +0x16a (339); 1 without
 * 3D data */
tdstNodeInterpret *fn_p_GetComputationFrequency(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    tdst3dData *p_st3dData;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId), hSO, &hPerso);
    switch (eFuncId) {
    case 337:
        fn_vSetFrequency(p_stParam, fn_ucCollSetGetCollComputeFrequency(M_hEngineObject(hPerso)->h_CollSet));
        return p_stNode;
    case 338:
        p_st3dData = M_hEngineObject(hPerso)->h_3dData;
        fn_vSetFrequency(p_stParam, p_st3dData != NULL ? p_st3dData->ucBrainComputationFrequency : 1);
        return p_stNode;
    case 339:
        p_st3dData = M_hEngineObject(hPerso)->h_3dData;
        fn_vSetFrequency(p_stParam, p_st3dData != NULL ? p_st3dData->ucLightComputationFrequency : 1);
        return p_stNode;
    }
    fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownFunctionId, NULL);
    return p_stNode;
}

/* 0x413c0 — zone d'activation privilégiée n (n à partir de 1) des zones de type 0 à 3 (333 à 336)
 * EN: privileged activation zone n (n starting at 1) of the zones of type 0 to 3 (333 to 336) */
tdstNodeInterpret *fn_p_GetPriviligedActivationZdx(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                   tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    tdstGetSetParam stIndex;
    void *p_stCollSet;
    ubiS16 wIndex;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId), hSO, &hPerso);
    p_stCollSet = M_hEngineObject(hPerso)->h_CollSet;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stIndex);
    wIndex = (ubiS16)(stIndex.uParam.lValue - 1);
    if (eFuncId >= 333 && eFuncId <= 336) {
        fn_vSetInteger(p_stParam, CS_fn_eGetPrivilegedActivationZone((ubiU8)(eFuncId - 333), p_stCollSet, wIndex));
        return p_stNode;
    }
    fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownFunctionId, NULL);
    return p_stNode;
}

/* 0x415b0 — premier acteur parmi les pères du perso (332) ; rien si le perso n'a pas de mécanique
 * EN: first actor among the parents of the character (332); nothing if the character has no mechanics */
tdstNodeInterpret *fn_p_GetHierarchyLink(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                         tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    HIE_tdstSuperObject *hFather;
    void *p_stDynam;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId), hSO, &hPerso);
    p_stDynam = M_hEngineObject(hPerso)->h_Dynam;
    if (p_stDynam == NULL || fn_p_stDynamGetDynamics(p_stDynam) == NULL)
        return p_stNode;
    fn_p_stDynamGetDynamics(p_stDynam);
    if (eFuncId != 332) {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownFunctionId, NULL);
        return p_stNode;
    }
    hFather = hPerso;
    do {
        hFather = hFather->hFather;
    } while (hFather != NULL && hFather->ulTypeOfLinkedObject != HIE_C_ulActor);
    if (hFather == NULL)
        AI_M_vSetNullRefParam(p_stParam);
    else
        p_stParam->uParam.pValue = hFather->ulTypeOfLinkedObject == HIE_C_ulActor ? hFather->hLinkedObject : NULL;
    p_stParam->eType = AI_C_eGetSetTypePerso;
    return p_stNode;
}

/* 0x41730 — super-objet heurté au sol (63), au mur (64), au plafond (65) par un perso sans mécanique
 * (ultra-opérateur de la fonction 63) ; rien si le perso a une mécanique
 * EN: superobject hit on the ground (63), on the wall (64), on the ceiling (65) by a character without mechanics
 * (ultra-operator of function 63); nothing if the character has mechanics */
tdstNodeInterpret *fn_p_GetCollidedSPO(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                       tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hPerso;
    HIE_tdstSuperObject *hCollided = NULL;
    DNM_tdstReport *p_stReport;
    ubiU32 ulState;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(63), hSO, &hPerso);
    if (M_hEngineObject(hPerso)->h_Dynam == NULL)
        return p_stNode;
    p_stReport = fn_pstGetDNMReport(hPerso);
    if (p_stReport != NULL) {
        switch (M_FuncId(p_stNode)) {
        case 63:
            ulState = p_stReport->m_ulCurrSurfaceState;
            if ((ulState & AI_C_ulSurfaceGround) == AI_C_ulSurfaceGround)
                hCollided = p_stReport->m_stGround.mp_stSupObj;
            break;
        case 64:
            ulState = p_stReport->m_ulCurrSurfaceState;
            if ((ulState & AI_C_ulSurfaceWall) == AI_C_ulSurfaceWall)
                hCollided = p_stReport->m_stWall.mp_stSupObj;
            break;
        case 65:
            ulState = p_stReport->m_ulCurrSurfaceState;
            if ((ulState & AI_C_ulSurfaceCeiling) == AI_C_ulSurfaceCeiling)
                hCollided = p_stReport->m_stCeil.mp_stSupObj;
            break;
        }
    }
    p_stParam->uParam.pValue = hCollided;
    p_stParam->eType = AI_C_eGetSetTypeSuperObject;
    return p_stNode;
}
