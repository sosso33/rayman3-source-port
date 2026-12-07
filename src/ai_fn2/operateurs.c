/*
 * operateurs.c — opérateurs de l'IA (« perso. », conversion de modèle, affectation, champs, vecteurs) et
 * tables des champs.
 */
#include "ai_fn2.h"

/* 0x69490 — conversion vers un modèle : le second argument (acteur) est rendu comme objet moteur (nul si ce
 * n'est pas un acteur) */
tdstNodeInterpret *fn_p_stModelCastOperator(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                            tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stParam = {{0}, 0};
    HIE_tdstSuperObject *hActor;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hActor = AI_fn_hGetParamSuperObject(&stParam);
    if (hActor == NULL)
        p_stParam->uParam.lValue = 0;
    else if (hActor->ulTypeOfLinkedObject == HIE_C_ulActor)
        p_stParam->uParam.lValue = (ubiS32)hActor->hLinkedObject;
    else
        p_stParam->uParam.lValue = 0;
    p_stParam->eType = AI_C_eGetSetTypePerso;
    return p_stNode;
}

/* 0x695a0 — « perso. » : mémorise le personnage (sauf le super-objet courant) puis évalue la suite pour lui */
tdstNodeInterpret *fn_p_stUltraOperator(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                        tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stParam = {{0}, 0};
    HIE_tdstSuperObject *hPerso;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hPerso = AI_fn_hGetParamSuperObject(&stParam);
    AI_g_hUltraOperatorPerso = hSO != hPerso ? hPerso : NULL;
    return fn_p_stEvalTree(hSO, p_stNode, p_stParam);
}

/* 0x6aea0 — type d'un champ du moteur */
ubiS32 fn_eGetEngineFieldType(ubiS32 eFieldId)
{
    return AI_g_a_stFieldTable[eFieldId].eType;
}

/* 0x6ade0 — fonction d'écriture d'un champ du moteur */
void *fn_p_fn_pGetFieldSetFunctionPtr(ubiS32 eFieldId)
{
    return AI_g_a_stFieldTable[eFieldId].p_fnSet;
}

/* 0x6aef0 — fonction d'écriture d'un type de champ */
void *fn_p_fn_pGetFieldTypeSetFunctionPtr(ubiS32 eFieldTypeId)
{
    return AI_g_a_stFieldTypeTable[eFieldTypeId].p_fnSet;
}

#define AI_C_eOpVectorX 14                    /* composantes d'un vecteur */
#define AI_C_eOpVectorY 15
#define AI_C_eOpVectorZ 16
#define AI_C_eOpVectorAdd 17
#define AI_C_eOpVectorSub 18
#define AI_C_eOpVectorNeg 19
#define AI_C_eOpVectorMul 20                  /* vecteur × réel */
#define AI_C_eOpVectorDiv 21                  /* vecteur / réel */
#define AI_C_eOpScalarAdd 0
#define AI_C_eOpScalarSub 1
#define AI_C_eOpScalarMul 2
#define AI_C_eOpScalarDiv 3
#define AI_C_eOpScalarNeg 4                   /* 0 - argument */
#define AI_C_eOpScalarMod 5
#define AI_C_eOpDot 26                        /* « . » imbriqué : non évalué */
#define AI_C_ucNodeTypeField 9                /* champ du moteur (supposé) */
#define AI_C_ucNodeTypeDsgVarRef 11           /* variable du concepteur (supposé) */
#define AI_C_uwErmFieldNotFound 34            /* erreur de l'IA : champ illisible (supposé) */
#define AI_C_xMinDivisor 1.1754950514715197e-38f /* plus petit réel normalisé */

/* Division entière comme divw du 7447A : résultat 0 si le quotient est indéfini */
static ubiS32 fn_lDivw(ubiS32 lA, ubiS32 lB)
{
    if (lB == 0 || (lA == (ubiS32)0x80000000u && lB == -1))
        return 0;
    return lA / lB;
}

/* Valeur absolue par le bit de signe (stockée puis relue comme l'original) */
static MTH_tdxReal fn_xAbs(MTH_tdxReal xValue)
{
    return R3_BitsFloat(R3_FloatBits(xValue) & 0x7fffffffu);
}

/* 0x6a1e0 — composante x (14), y (15) ou z (16) d'un vecteur */
tdstNodeInterpret *fn_p_stVectorDotOperator(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                            tdstGetSetParam *p_stParam)
{
    ubiS32 eOpId = p_stNode[-1].lParam;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    if (p_stParam->eType != AI_C_eGetSetTypeVector)
        return p_stNode;
    switch (eOpId) {
    case AI_C_eOpVectorX:
        p_stParam->eType = AI_C_eGetSetTypeReal;
        break;
    case AI_C_eOpVectorY:
        p_stParam->uParam.xValue = p_stParam->uParam.stVector.xY;
        p_stParam->eType = AI_C_eGetSetTypeReal;
        break;
    case AI_C_eOpVectorZ:
        p_stParam->uParam.xValue = p_stParam->uParam.stVector.xZ;
        p_stParam->eType = AI_C_eGetSetTypeReal;
        break;
    }
    return p_stNode;
}

/* 0x6a300 — « acteur.variable » ou « acteur.champ » : lecture pour l'acteur du premier argument */
tdstNodeInterpret *fn_p_stDotOperator(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                      tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stParam = {{0}, 0};
    HIE_tdstSuperObject *hActor;
    tdstNodeInterpret *p_stNext;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hActor = AI_fn_hGetParamSuperObject(&stParam);
    p_stNext = p_stNode;
    switch (p_stNode->ucType) {
    case AI_C_ucNodeTypeDsgVarRef:
        p_stNext = p_stNode + 1;
        fn_ucGetDsgVar((ubiU8)p_stNode->lParam, 0, AI_M_hEngineObject(hActor)->h_Brain->p_stMind, p_stParam);
        break;
    case AI_C_ucNodeTypeField:
        p_stNext = p_stNode + 1;
        if ((ubiU8)fn_ucGetFieldValue(p_stNode->lParam, hActor, p_stParam) != 0)
            fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmFieldNotFound, NULL);
        break;
    case AI_C_ucNodeTypeOperator:
        if (p_stNode->lParam != AI_C_eOpDot)
            p_stNext = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        break;
    }
    return p_stNext;
}

/* 0x6a460 — élément n° (argument) d'une variable tableau, éventuellement d'un autre acteur (« perso. ») */
tdstNodeInterpret *fn_p_stArrayOperator(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                        tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stParam = {{0}, 0};
    HIE_tdstSuperObject *hPerso = hSO;
    ubiU8 ucDsgVar;

    if (p_stNode->ucType == AI_C_ucNodeTypeOperator) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode + 1, &stParam);
        hPerso = AI_fn_hGetParamSuperObject(&stParam);
    }
    ucDsgVar = (ubiU8)p_stNode->lParam;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode + 1, p_stParam);
    fn_ucGetDsgVar(ucDsgVar, (ubiU8)p_stParam->uParam.lValue, AI_M_hEngineObject(hPerso)->h_Brain->p_stMind,
                   p_stParam);
    return p_stNode;
}

/* 0x6a660 — opérations sur les vecteurs : somme (17), différence (18), opposé (19, un seul argument) ;
 * autre : vecteur nul */
tdstNodeInterpret *fn_p_stVectorOperator(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                         tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stA = {{0}, 0};
    tdstGetSetParam stB = {{0}, 0};
    ubiS32 eOpId = p_stNode[-1].lParam;
    MTH3D_tdstVector *p_stB = NULL;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stA);
    if (eOpId != AI_C_eOpVectorNeg) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stB);
        p_stB = &stB.uParam.stVector;
    }
    p_stParam->eType = AI_C_eGetSetTypeVector;
    switch (eOpId) {
    case AI_C_eOpVectorAdd:
        p_stParam->uParam.stVector.xX = stA.uParam.stVector.xX + p_stB->xX;
        p_stParam->uParam.stVector.xY = stA.uParam.stVector.xY + p_stB->xY;
        p_stParam->uParam.stVector.xZ = stA.uParam.stVector.xZ + p_stB->xZ;
        break;
    case AI_C_eOpVectorSub:
        p_stParam->uParam.stVector.xX = stA.uParam.stVector.xX - p_stB->xX;
        p_stParam->uParam.stVector.xY = stA.uParam.stVector.xY - p_stB->xY;
        p_stParam->uParam.stVector.xZ = stA.uParam.stVector.xZ - p_stB->xZ;
        break;
    case AI_C_eOpVectorNeg:
        /* changement du bit de signe, mot à mot */
        p_stParam->uParam.stVector.xX = R3_BitsFloat(R3_FloatBits(stA.uParam.stVector.xX) ^ 0x80000000u);
        p_stParam->uParam.stVector.xY = R3_BitsFloat(R3_FloatBits(stA.uParam.stVector.xY) ^ 0x80000000u);
        p_stParam->uParam.stVector.xZ = R3_BitsFloat(R3_FloatBits(stA.uParam.stVector.xZ) ^ 0x80000000u);
        break;
    default:
        p_stParam->uParam.stVector.xX = 0.0f;
        p_stParam->uParam.stVector.xY = 0.0f;
        p_stParam->uParam.stVector.xZ = 0.0f;
        break;
    }
    return p_stNode;
}

/* 0x6a810 — vecteur × réel (20) ou vecteur / réel (21, vecteur nul si |réel| n'est pas au-dessus du plus petit
 * réel normalisé) ; le vecteur peut être l'un ou l'autre argument */
tdstNodeInterpret *fn_p_stVectorScalarOperator(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                               tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stA = {{0}, 0};
    tdstGetSetParam stB = {{0}, 0};
    ubiS32 eOpId = p_stNode[-1].lParam;
    MTH3D_tdstVector *p_stVector;
    MTH_tdxReal xScalar;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stA);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stB);
    if (stA.eType == AI_C_eGetSetTypeVector) {
        p_stVector = &stA.uParam.stVector;
        xScalar = AI_fn_xGetRealParam(&stB);
    } else {
        p_stVector = &stB.uParam.stVector;
        xScalar = AI_fn_xGetRealParam(&stA);
    }
    p_stParam->eType = AI_C_eGetSetTypeVector;
    if (eOpId == AI_C_eOpVectorMul) {
        p_stParam->uParam.stVector.xX = xScalar * p_stVector->xX;
        p_stParam->uParam.stVector.xY = xScalar * p_stVector->xY;
        p_stParam->uParam.stVector.xZ = xScalar * p_stVector->xZ;
    } else if (eOpId == AI_C_eOpVectorDiv && fn_xAbs(xScalar) > AI_C_xMinDivisor) {
        p_stParam->uParam.stVector.xX = p_stVector->xX / xScalar;
        p_stParam->uParam.stVector.xY = p_stVector->xY / xScalar;
        p_stParam->uParam.stVector.xZ = p_stVector->xZ / xScalar;
    } else {
        p_stParam->uParam.stVector.xX = 0.0f;
        p_stParam->uParam.stVector.xY = 0.0f;
        p_stParam->uParam.stVector.xZ = 0.0f;
    }
    return p_stNode;
}

/* 0x6aa20 — opérations sur les nombres (entiers, ou réels si l'un des deux l'est) : somme, différence,
 * produit, quotient (0 si le diviseur est nul), opposé, reste ; multiplication ou division d'un zéro : le
 * second argument est sauté */
tdstNodeInterpret *fn_p_stScalarOperator(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                         tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stB = {{0}, 0};
    ubiS32 eOpId = p_stNode[-1].lParam;
    ubiU8 bFloat;

    if (eOpId == AI_C_eOpScalarNeg) {
        p_stParam->uParam.lValue = 0;
        p_stParam->eType = AI_C_eGetSetTypeInteger;
    } else {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        if ((eOpId == AI_C_eOpScalarMul || eOpId == AI_C_eOpScalarDiv) &&
            (R3_FloatBits(AI_fn_xGetRealParam(p_stParam)) & 0x7fffffffu) == 0)
            return fn_p_stSkipThisArgument(p_stNode);
    }
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stB);
    bFloat = (ubiU8)fn_ucAreThereFloatIfYesConvertThem(p_stParam, &stB);
    switch (eOpId) {
    case AI_C_eOpScalarMod:
        p_stParam->uParam.lValue = p_stParam->uParam.lValue -
                                   fn_lDivw(p_stParam->uParam.lValue, stB.uParam.lValue) * stB.uParam.lValue;
        p_stParam->eType = AI_C_eGetSetTypeInteger;
        break;
    case AI_C_eOpScalarAdd:
        if (bFloat) {
            p_stParam->uParam.xValue = p_stParam->uParam.xValue + stB.uParam.xValue;
            p_stParam->eType = AI_C_eGetSetTypeReal;
        } else {
            p_stParam->uParam.lValue = p_stParam->uParam.lValue + stB.uParam.lValue;
            p_stParam->eType = AI_C_eGetSetTypeInteger;
        }
        break;
    case AI_C_eOpScalarSub:
    case AI_C_eOpScalarNeg:
        if (bFloat) {
            p_stParam->uParam.xValue = p_stParam->uParam.xValue - stB.uParam.xValue;
            p_stParam->eType = AI_C_eGetSetTypeReal;
        } else {
            p_stParam->uParam.lValue = p_stParam->uParam.lValue - stB.uParam.lValue;
            p_stParam->eType = AI_C_eGetSetTypeInteger;
        }
        break;
    case AI_C_eOpScalarMul:
        if (bFloat) {
            p_stParam->uParam.xValue = p_stParam->uParam.xValue * stB.uParam.xValue;
            p_stParam->eType = AI_C_eGetSetTypeReal;
        } else {
            p_stParam->uParam.lValue = p_stParam->uParam.lValue * stB.uParam.lValue;
            p_stParam->eType = AI_C_eGetSetTypeInteger;
        }
        break;
    case AI_C_eOpScalarDiv:
        if (bFloat ? fn_xAbs(stB.uParam.xValue) > AI_C_xMinDivisor : stB.uParam.lValue != 0) {
            if (bFloat) {
                p_stParam->uParam.xValue = p_stParam->uParam.xValue / stB.uParam.xValue;
                p_stParam->eType = AI_C_eGetSetTypeReal;
            } else {
                p_stParam->uParam.lValue = fn_lDivw(p_stParam->uParam.lValue, stB.uParam.lValue);
                p_stParam->eType = AI_C_eGetSetTypeInteger;
            }
        } else {
            p_stParam->uParam.lValue = 0;
            p_stParam->eType = AI_C_eGetSetTypeInteger;
        }
        break;
    default:
        p_stParam->uParam.lValue = 0;
        p_stParam->eType = AI_C_eGetSetTypeInteger;
        break;
    }
    return p_stNode;
}

/* 0x6ae40 — fonction de lecture d'un champ du moteur */
void *fn_p_fn_pGetFieldGetFunctionPtr(ubiS32 eFieldId)
{
    return AI_g_a_stFieldTable[eFieldId].p_fnGet;
}

/* 0x6af50 — fonction de lecture d'un type de champ */
void *fn_p_fn_pGetFieldTypeGetFunctionPtr(ubiS32 eFieldTypeId)
{
    return AI_g_a_stFieldTypeTable[eFieldTypeId].p_fnGet;
}

/* 0x6c5e0 — type de valeur d'une variable du concepteur selon son type */
ubiS32 fn_GetDsgVarType(ubiS32 eDsgVarTypeId)
{
    return AI_g_a_stDsgVarTypeTable[eDsgVarTypeId].eGetSetType;
}
