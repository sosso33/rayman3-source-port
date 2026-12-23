/*
 * conditions3.c — conditions de l'IA (suite) : zones de détection de perso (ZDD), boutons, booléens,
 * comparaisons.
 * EN: conditions3.c — AI conditions (continued): character detection zones (ZDD), buttons, booleans,
 * comparisons.
 */
#include "ai_fn1.h"

#define M_CondId(p_stNode) ((p_stNode)[-1].lParam)
#define M_SuperObjectOfPerso(lValue) \
    fn_h_StandardGameGetSuperObject(((tdstEngineObject *)(lValue))->h_StandardGame)

/* Opérateurs de comparaison (identifiants de condition) | EN: Comparison operators (condition identifiers) */
#define AI_C_lCondEqual 4
#define AI_C_lCondDifferent 5
#define AI_C_lCondLesser 6
#define AI_C_lCondGreater 7
#define AI_C_lCondLesserOrEqual 8
#define AI_C_lCondGreaterOrEqual 9


/* Numéro de manette ou de bouton : au-delà de 15, 0 | EN: Gamepad or button number: above 15, 0 */
#define M_PadNumber(lValue) ((ubiU8)(lValue) > 15 ? 0 : (ubiU8)(lValue))

/* 0x37630 — ZDD : le perso 2 est-il détecté par la ZDD donnée du perso 1 (10, 11 : type 0/1), par une ZDD
 * quelconque du perso 1 (12) ; au moins un perso dans la ZDD donnée (13, 14 : type 0/1)
 * EN: ZDD: is character 2 detected by the given ZDD of character 1 (10, 11: type 0/1), by any
 * ZDD of character 1 (12); at least one character in the given ZDD (13, 14: type 0/1) */
tdstNodeInterpret *fn_p_stZDDCondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    ubiS32 eCondId = M_CondId(p_stNode);
    tdstGetSetParam stParam;
    HIE_tdstSuperObject *hPerso1;
    HIE_tdstSuperObject *hPerso2;
    ubiU8 ucType;
    ubiU8 ucZdd;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hPerso1 = M_SuperObjectOfPerso(stParam.uParam.pValue);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    switch (eCondId) {
    case 10:
    case 11:
        ucType = eCondId != 10;
        ucZdd = (ubiU8)stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        hPerso2 = M_SuperObjectOfPerso(stParam.uParam.pValue);
        if (hPerso1 != NULL)
            *p_lResult = fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(hPerso1, ucType, ucZdd, hPerso2);
        else
            *p_lResult = 0;
        return p_stNode;
    case 12:
        hPerso2 = M_SuperObjectOfPerso(stParam.uParam.pValue);
        if (hPerso1 != NULL && hPerso2 != NULL)
            *p_lResult = fn_bIsCharacterTWODetectedByCharacterOne(hPerso1, hPerso2);
        else
            *p_lResult = 0;
        return p_stNode;
    case 13:
    case 14:
        ucType = eCondId != 13;
        ucZdd = (ubiU8)stParam.uParam.lValue;
        if (hPerso1 != NULL)
            *p_lResult = fn_ucAtLeastOnePersoInZdd(hPerso1, ucType, ucZdd);
        else
            *p_lResult = 0;
        return p_stNode;
    }
    *p_lResult = 0;
    return p_stNode;
}

/* 0x37820 — entrées : validée (45), juste validée (46), invalidée (47), juste invalidée (48) ; bouton de
 * manette validé (145), invalidé (146), juste validé (147), juste invalidé (148)
 * EN: inputs: validated (45), just validated (46), invalidated (47), just invalidated (48); gamepad
 * button validated (145), invalidated (146), just validated (147), just invalidated (148) */
tdstNodeInterpret *fn_p_stButtonCondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    tdstGetSetParam stParam;
    ubiU8 ucPad;
    ubiU8 ucButton;

    switch (M_CondId(p_stNode)) {
    case 45:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        *p_lResult = IPT_fn_bIsValidated((void *)stParam.uParam.pValue);
        return p_stNode;
    case 46:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        *p_lResult = IPT_fn_bIsJustValidated((void *)stParam.uParam.pValue);
        return p_stNode;
    case 47:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        *p_lResult = IPT_fn_bIsInvalidated((void *)stParam.uParam.pValue);
        return p_stNode;
    case 48:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        *p_lResult = IPT_fn_bIsJustInvalidated((void *)stParam.uParam.pValue);
        return p_stNode;
    case 145:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucPad = M_PadNumber(stParam.uParam.lValue);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucButton = M_PadNumber(stParam.uParam.lValue);
        *p_lResult = IPT_fn_bIsValidatedPadButton(ucPad, ucButton);
        return p_stNode;
    case 146:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucPad = M_PadNumber(stParam.uParam.lValue);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucButton = M_PadNumber(stParam.uParam.lValue);
        *p_lResult = IPT_fn_bIsInvalidatedPadButton(ucPad, ucButton);
        return p_stNode;
    case 147:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucPad = M_PadNumber(stParam.uParam.lValue);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucButton = M_PadNumber(stParam.uParam.lValue);
        *p_lResult = IPT_fn_bIsJustValidatedPadButton(ucPad, ucButton);
        return p_stNode;
    case 148:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucPad = M_PadNumber(stParam.uParam.lValue);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucButton = M_PadNumber(stParam.uParam.lValue);
        *p_lResult = IPT_fn_bIsJustInvalidatedPadButton(ucPad, ucButton);
        return p_stNode;
    }
    *p_lResult = 0;
    return p_stNode;
}

/* 0x37b30 — et (0), ou (1) paresseux : le second argument n'est évalué que s'il le faut (sinon sauté) ;
 * non (2) ; ou exclusif (3) : compare *p_lResult avant et après l'évaluation du second argument (qui va dans
 * une variable locale : toujours faux, sauf si l'évaluation écrit dans *p_lResult)
 * EN: and (0), or (1), lazy: the second argument is evaluated only if needed (otherwise skipped);
 * not (2); exclusive or (3): compares *p_lResult before and after the evaluation of the second argument (which
 * goes into a local variable: always false, unless the evaluation writes into *p_lResult) */
tdstNodeInterpret *fn_p_stBooleanCondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    ubiS32 eCondId = M_CondId(p_stNode);
    tdstGetSetParam stParam;
    ubiS32 lFirst;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    *p_lResult = stParam.uParam.lValue;
    switch (eCondId) {
    case 0:
        if (*p_lResult != 0) {
            p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
            *p_lResult = stParam.uParam.lValue;
        } else {
            p_stNode = fn_p_stSkipArgumentCached(p_stNode, p_stNode);
        }
        return p_stNode;
    case 1:
        if (*p_lResult == 0) {
            p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
            *p_lResult = stParam.uParam.lValue;
        } else {
            p_stNode = fn_p_stSkipArgumentCached(p_stNode, p_stNode);
        }
        return p_stNode;
    case 2:
        *p_lResult = *p_lResult == 0;
        return p_stNode;
    case 3:
        lFirst = *p_lResult;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        *p_lResult = (lFirst ^ *p_lResult) != 0;
        return p_stNode;
    }
    *p_lResult = 0;
    return p_stNode;
}

/* Comparaison de deux réels selon l'opérateur (NaN : seuls « différent », « <= » et « >= » sont vrais, ces
 * deux derniers étant calculés comme « non > » et « non < »)
 * EN: Comparison of two floats according to the operator (NaN: only "different", "<=" and ">=" are true, the
 * last two being computed as "not >" and "not <") */
static ubiS32 fn_lCompareReals(ubiS32 eCondId, MTH_tdxReal xA, MTH_tdxReal xB)
{
    switch (eCondId) {
    case AI_C_lCondEqual: return xA == xB;
    case AI_C_lCondDifferent: return !(xA == xB);
    case AI_C_lCondLesser: return xA < xB;
    case AI_C_lCondGreater: return xA > xB;
    case AI_C_lCondLesserOrEqual: return !(xA > xB);
    case AI_C_lCondGreaterOrEqual: return !(xA < xB);
    }
    return 0;
}

/* 0x37d20 — comparaisons (4 à 9) : entiers signés, réels, ou vecteurs (égal, différent seulement). Types
 * différents : comparaison en réels (un entier est converti, sauf le second si le premier est réel, qui est
 * toujours lu comme entier)
 * EN: comparisons (4 to 9): signed integers, floats, or vectors (equal, different only). Different
 * types: comparison as floats (an integer is converted, except the second if the first is a float, which is
 * always read as an integer) */
tdstNodeInterpret *fn_p_stComparisonCondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                              ubiS32 *p_lResult)
{
    tdstGetSetParam stA = {{0}, 0};
    tdstGetSetParam stB = {{0}, 0};
    ubiS32 eCondId = M_CondId(p_stNode);
    MTH_tdxReal xA, xB;
    ubiS32 lA, lB;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stA);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stB);
    if (stA.eType == stB.eType) {
        if (stA.eType == AI_C_eGetSetTypeReal) {
            xA = stA.uParam.xValue;
            xB = stB.uParam.xValue;
        } else if (stA.eType == AI_C_eGetSetTypeVector) {
            switch (eCondId) {
            case AI_C_lCondEqual:
                *p_lResult = (ubiU8)(stA.uParam.stVector.xX == stB.uParam.stVector.xX
                                     && stA.uParam.stVector.xY == stB.uParam.stVector.xY
                                     && stA.uParam.stVector.xZ == stB.uParam.stVector.xZ);
                break;
            case AI_C_lCondDifferent:
                *p_lResult = (ubiU8)!(stA.uParam.stVector.xX == stB.uParam.stVector.xX
                                      && stA.uParam.stVector.xY == stB.uParam.stVector.xY
                                      && stA.uParam.stVector.xZ == stB.uParam.stVector.xZ);
                break;
            default:
                *p_lResult = 0;
                break;
            }
            return p_stNode;
        } else {
            lA = stA.uParam.lValue;
            lB = stB.uParam.lValue;
            switch (eCondId) {
            case AI_C_lCondEqual: *p_lResult = lB == lA; break;
            case AI_C_lCondDifferent: *p_lResult = lA != lB; break;
            case AI_C_lCondLesser: *p_lResult = lA < lB; break;
            case AI_C_lCondGreater: *p_lResult = lA > lB; break;
            case AI_C_lCondLesserOrEqual: *p_lResult = (ubiU8)(lA <= lB); break;
            case AI_C_lCondGreaterOrEqual: *p_lResult = (ubiU8)(lA >= lB); break;
            default: *p_lResult = 0; break;
            }
            return p_stNode;
        }
    } else if (stA.eType == AI_C_eGetSetTypeReal) {
        xA = stA.uParam.xValue;
        xB = (MTH_tdxReal)stB.uParam.lValue;
    } else {
        xA = (MTH_tdxReal)stA.uParam.lValue;
        if (stB.eType == AI_C_eGetSetTypeReal)
            xB = stB.uParam.xValue;
        else
            xB = (MTH_tdxReal)stB.uParam.lValue;
    }
    *p_lResult = fn_lCompareReals(eCondId, xA, xB);
    return p_stNode;
}
