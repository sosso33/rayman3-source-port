/*
 * functions4.c — fonctions de l'IA (suite) : points de vie, calculs sur les réels et les entiers, repères.
 * EN: functions4.c — AI functions (continued): hit points, computations on floats and integers, frames.
 */
#include "ai_fn1.h"

#define M_FuncId(p_stNode) ((p_stNode)[-1].lParam)

static void fn_vSetInteger(tdstGetSetParam *p_stParam, ubiS32 lValue)
{
    p_stParam->uParam.lValue = lValue;
    p_stParam->eType = AI_C_eGetSetTypeBoolean;
}

static void fn_vSetReal(tdstGetSetParam *p_stParam, MTH_tdxReal xValue)
{
    p_stParam->uParam.xValue = xValue;
    p_stParam->eType = AI_C_eGetSetTypeReal;
}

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

/* 0x3bc20 — points de vie du perso donné : lecture (46), ajout (47), retrait (48) ; maximum : lecture (49),
 * ajout (50), retrait (51). Rend la nouvelle valeur.
 * EN: hit points of the given character: read (46), add (47), remove (48); maximum: read (49),
 * add (50), remove (51). Returns the new value. */
tdstNodeInterpret *fn_p_stHitPointsAndHitPointsMaxFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                           tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    tdstEngineObject *p_stPerso;
    ubiU8 ucValue;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    p_stPerso = (tdstEngineObject *)p_stParam->uParam.pValue;
    switch (eFuncId) {
    case 46:
        ucValue = fn_ucGetHitPoints(p_stPerso);
        break;
    case 47:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        fn_vAddHitPoints(p_stPerso, (ubiU8)fn_lGetParamAsInteger(p_stParam));
        ucValue = fn_ucGetHitPoints(p_stPerso);
        break;
    case 48:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        ucValue = fn_ucSubHitPoints(p_stPerso, (ubiU8)fn_lGetParamAsInteger(p_stParam));
        break;
    case 49:
        ucValue = fn_ucGetHitPointsMax(p_stPerso);
        break;
    case 50:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        fn_vAddHitPointsMax(p_stPerso, (ubiU8)fn_lGetParamAsInteger(p_stParam));
        ucValue = fn_ucGetHitPointsMax(p_stPerso);
        break;
    case 51:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        ucValue = fn_ucSubHitPointsMax(p_stPerso, (ubiU8)fn_lGetParamAsInteger(p_stParam));
        break;
    default:
        ucValue = 0;
        break;
    }
    fn_vSetInteger(p_stParam, ucValue);
    return p_stNode;
}

/* 0x3be90 — c + (a - c) * b^n, n = durée de la trame / (1000 * échelle de temps) arrondie (1 à 5 ; sinon 6)
 * EN: c + (a - c) * b^n, n = frame duration / (1000 * time scale) rounded (1 to 5; otherwise 6) */
tdstNodeInterpret *fn_p_stRealFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                       tdstGetSetParam *p_stParam)
{
    MTH_tdxReal xA, xB, xC, xPower;
    ubiS32 lExponent;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    xA = fn_xGetParamAsReal(p_stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    xB = fn_xGetParamAsReal(p_stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    xC = fn_xGetParamAsReal(p_stParam);
    /* fdivs d'un entier non signé (en double) par un réel : une seule division, arrondie en simple
     * EN: fdivs of an unsigned integer (in double) by a float: a single division, rounded to single */
    lExponent = R3_FloatToS32(0.5f + (MTH_tdxReal)((double)GAM_g_stEngineStructure.ulUsefulDeltaTime
                                                    / (double)(1000.0f * GAM_g_stEngineStructure.xFrameLength)));
    switch (lExponent) {
    case 1: xPower = xB; break;
    case 2: xPower = xB * xB; break;
    case 3: xPower = xB * (xB * xB); break;
    case 4: xPower = xB * xB; xPower = xPower * xPower; break;
    case 5: xPower = xB * xB; xPower = xPower * xPower; xPower = xB * xPower; break;
    default: xPower = xB * (xB * xB); xPower = xPower * xPower; break;
    }
    xA = xA - xC;
    fn_vSetReal(p_stParam, xPower * xA + xC);
    return p_stNode;
}

/* 0x3c7b0 — vecteur donné ramené dans le repère du perso (rotation inverse de sa matrice globale)
 * EN: given vector brought into the frame of the character (inverse rotation of its global matrix) */
tdstNodeInterpret *fn_p_stGlobalToLocal(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                        tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hPerso;
    MAT_tdstTransformation stInverse;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(M_FuncId(p_stNode)), hSO, &hPerso);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    MAT_fn_vInvertRotation(&stInverse, (MAT_tdstTransformation *)hPerso->hGlobalMatrix);
    MAT_fn_vApplyOnVector(&p_stParam->uParam.stVector, &stInverse, &p_stParam->uParam.stVector);
    return p_stNode;
}

/* 0x3c930 — vecteur donné du repère du perso vers le repère global (rotation de sa matrice globale)
 * EN: given vector from the character frame to the global frame (rotation of its global matrix) */
tdstNodeInterpret *fn_p_stLocalToGlobal(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                        tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hPerso;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(M_FuncId(p_stNode)), hSO, &hPerso);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    MAT_fn_vRotateVector(&p_stParam->uParam.stVector, (MAT_tdstTransformation *)hPerso->hGlobalMatrix,
                         &p_stParam->uParam.stVector);
    return p_stNode;
}

/* 0x3cef0 — valeur absolue (bit de signe effacé) | EN: absolute value (sign bit cleared) */
tdstNodeInterpret *fn_p_stMathAbsoluteValue(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                            tdstGetSetParam *p_stParam)
{
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    fn_vSetReal(p_stParam, R3_BitsFloat(R3_FloatBits(fn_xGetParamAsReal(p_stParam)) & 0x7FFFFFFFu));
    return p_stNode;
}

/* 0x3cff0 — entier : tirage aléatoire entre les deux valeurs (23), sinon la valeur elle-même
 * EN: integer: random draw between the two values (23), otherwise the value itself */
tdstNodeInterpret *fn_p_stMathFunctionInt(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                          tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    ubiS32 lMin;
    ubiS32 lResult;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    lMin = fn_lGetParamAsInteger(p_stParam);
    lResult = lMin;
    if (eFuncId == 23) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lResult = RND_fn_lGetLongRandomValue(0, lMin, fn_lGetParamAsInteger(p_stParam));
    }
    fn_vSetInteger(p_stParam, lResult);
    return p_stNode;
}

/* 0x3d140 — réel conditionnel : selon la comparaison des deux premiers arguments (< 39, > 40, == 41, <= 42,
 * >= 43 ; <= et >= calculés comme « non > » et « non < ») ou selon l'octet bas du premier (44), rend le
 * troisième argument (le quatrième est sauté) ou le quatrième (le troisième est sauté)
 * EN: conditional float: according to the comparison of the first two arguments (< 39, > 40, == 41, <= 42,
 * >= 43; <= and >= computed as "not >" and "not <") or according to the low byte of the first (44), returns the
 * third argument (the fourth is skipped) or the fourth (the third is skipped) */
tdstNodeInterpret *fn_p_stMathTernarReal(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                         tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    MTH_tdxReal xA, xB, xResult;
    ubiU8 bCondition;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    if (eFuncId == 44) {
        bCondition = (ubiU8)p_stParam->uParam.lValue;
    } else {
        xA = fn_xGetParamAsReal(p_stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        xB = fn_xGetParamAsReal(p_stParam);
        switch (eFuncId) {
        case 39: bCondition = xA < xB; break;
        case 40: bCondition = xA > xB; break;
        case 41: bCondition = xA == xB; break;
        case 42: bCondition = !(xA > xB); break;
        case 43: bCondition = !(xA < xB); break;
        default: bCondition = 0; break;
        }
    }
    if (bCondition) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        xResult = fn_xGetParamAsReal(p_stParam);
        p_stNode = fn_p_stSkipThisArgument(p_stNode);
    } else {
        p_stNode = fn_p_stSkipThisArgument(p_stNode);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        xResult = fn_xGetParamAsReal(p_stParam);
    }
    fn_vSetReal(p_stParam, xResult);
    return p_stNode;
}
