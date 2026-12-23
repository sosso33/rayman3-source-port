/*
 * operateurs.c — opérateurs de l'IA (« perso. », conversion de modèle, affectation, champs, vecteurs) et
 * tables des champs.
 * EN: operateurs.c — AI operators ("perso.", model conversion, assignment, fields, vectors) and field tables.
 */
#include "ai_fn2.h"

/* 0x69490 — conversion vers un modèle : le second argument (acteur) est rendu comme objet moteur (nul si ce
 * n'est pas un acteur)
 * EN: conversion to a model: the second argument (actor) is returned as an engine object (null if it is not an
 * actor) */
tdstNodeInterpret *fn_p_stModelCastOperator(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                            tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stParam = {{0}, 0};
    HIE_tdstSuperObject *hActor;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hActor = AI_fn_hGetParamSuperObject(&stParam);
    if (hActor == NULL)
        p_stParam->uParam.pValue = NULL;
    else if (hActor->ulTypeOfLinkedObject == HIE_C_ulActor)
        p_stParam->uParam.pValue = hActor->hLinkedObject;
    else
        p_stParam->uParam.pValue = NULL;
    p_stParam->eType = AI_C_eGetSetTypePerso;
    return p_stNode;
}

/* 0x695a0 — « perso. » : mémorise le personnage (sauf le super-objet courant) puis évalue la suite pour lui
 * EN: "perso.": stores the character (except the current superobject) then evaluates the rest for it */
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

/* 0x6aea0 — type d'un champ du moteur | EN: type of an engine field */
ubiS32 fn_eGetEngineFieldType(ubiS32 eFieldId)
{
    return AI_g_a_stFieldTable[eFieldId].eType;
}

/* 0x6ade0 — fonction d'écriture d'un champ du moteur | EN: write function of an engine field */
void *fn_p_fn_pGetFieldSetFunctionPtr(ubiS32 eFieldId)
{
    return AI_g_a_stFieldTable[eFieldId].p_fnSet;
}

/* 0x6aef0 — fonction d'écriture d'un type de champ | EN: write function of a field type */
void *fn_p_fn_pGetFieldTypeSetFunctionPtr(ubiS32 eFieldTypeId)
{
    return AI_g_a_stFieldTypeTable[eFieldTypeId].p_fnSet;
}

#define AI_C_eOpVectorX 14                    /* composantes d'un vecteur | EN: components of a vector */
#define AI_C_eOpVectorY 15
#define AI_C_eOpVectorZ 16
#define AI_C_eOpVectorAdd 17
#define AI_C_eOpVectorSub 18
#define AI_C_eOpVectorNeg 19
#define AI_C_eOpVectorMul 20                  /* vecteur × réel | EN: vector × float */
#define AI_C_eOpVectorDiv 21                  /* vecteur / réel | EN: vector / float */
#define AI_C_eOpScalarAdd 0
#define AI_C_eOpScalarSub 1
#define AI_C_eOpScalarMul 2
#define AI_C_eOpScalarDiv 3
#define AI_C_eOpScalarNeg 4                   /* 0 - argument */
#define AI_C_eOpScalarMod 5
#define AI_C_eOpDot 26                        /* « . » imbriqué : non évalué | EN: nested ".": not evaluated */
#define AI_C_uwErmFieldNotFound 34            /* erreur de l'IA : champ illisible (supposé)
                                               * EN: AI error: unreadable field (assumed) */
#define AI_C_xMinDivisor 1.1754950514715197e-38f /* plus petit réel normalisé | EN: smallest normalized float */

/* Division entière comme divw du 7447A : résultat 0 si le quotient est indéfini
 * EN: Integer division like the 7447A's divw: result 0 if the quotient is undefined */
static ubiS32 fn_lDivw(ubiS32 lA, ubiS32 lB)
{
    if (lB == 0 || (lA == (ubiS32)0x80000000u && lB == -1))
        return 0;
    return lA / lB;
}

/* Valeur absolue par le bit de signe (stockée puis relue comme l'original)
 * EN: Absolute value through the sign bit (stored then re-read like the original) */
static MTH_tdxReal fn_xAbs(MTH_tdxReal xValue)
{
    return R3_BitsFloat(R3_FloatBits(xValue) & 0x7fffffffu);
}

/* 0x6a1e0 — composante x (14), y (15) ou z (16) d'un vecteur | EN: x (14), y (15) or z (16) component of a vector */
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

/* 0x6a300 — « acteur.variable » ou « acteur.champ » : lecture pour l'acteur du premier argument
 * EN: "actor.variable" or "actor.field": read for the actor of the first argument */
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
        fn_ucGetDsgVar((ubiU8)p_stNode->lParam, 0, M_hEngineObject(hActor)->h_Brain->p_stMind, p_stParam);
        break;
    case AI_C_ucNodeTypeField:
        p_stNext = p_stNode + 1;
        /* original (0x6a390 : clrlwi. r0,r3,24 ; bf eq) : erreur quand la lecture du champ rend 0 (le C avait le test
         * inversé jusqu'à la vague 20)
         * EN: original (0x6a390: clrlwi. r0,r3,24 ; bf eq): error when the field read returns 0 (the C had the test
         * reversed until wave 20) */
        if ((ubiU8)fn_ucGetFieldValue(p_stNode->lParam, hActor, p_stParam) == 0)
            fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmFieldNotFound, NULL);
        break;
    case AI_C_ucNodeTypeOperator:
        if (p_stNode->lParam != AI_C_eOpDot)
            p_stNext = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        break;
    }
    return p_stNext;
}

/* 0x6a460 — élément n° (argument) d'une variable tableau, éventuellement d'un autre acteur (« perso. »)
 * EN: element no. (argument) of an array variable, possibly of another actor ("perso.") */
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
    fn_ucGetDsgVar(ucDsgVar, (ubiU8)p_stParam->uParam.lValue, M_hEngineObject(hPerso)->h_Brain->p_stMind,
                   p_stParam);
    return p_stNode;
}

/* 0x6a660 — opérations sur les vecteurs : somme (17), différence (18), opposé (19, un seul argument) ;
 * autre : vecteur nul
 * EN: vector operations: sum (17), difference (18), opposite (19, a single argument); other: null vector */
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
        /* changement du bit de signe, mot à mot | EN: sign bit flip, word by word */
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
 * réel normalisé) ; le vecteur peut être l'un ou l'autre argument
 * EN: vector × float (20) or vector / float (21, null vector if |float| is not above the smallest normalized
 * float); the vector can be either argument */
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
 * second argument est sauté
 * EN: operations on numbers (integers, or floats if either one is): sum, difference, product, quotient (0 if
 * the divisor is zero), opposite, remainder; multiplication or division of a zero: the second argument is
 * skipped */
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

/* 0x6ae40 — fonction de lecture d'un champ du moteur | EN: read function of an engine field */
void *fn_p_fn_pGetFieldGetFunctionPtr(ubiS32 eFieldId)
{
    return AI_g_a_stFieldTable[eFieldId].p_fnGet;
}

/* 0x6af50 — fonction de lecture d'un type de champ | EN: read function of a field type */
void *fn_p_fn_pGetFieldTypeGetFunctionPtr(ubiS32 eFieldTypeId)
{
    return AI_g_a_stFieldTypeTable[eFieldTypeId].p_fnGet;
}

/* 0x6c5e0 — type de valeur d'une variable du concepteur selon son type
 * EN: value type of a designer variable according to its type */
ubiS32 fn_GetDsgVarType(ubiS32 eDsgVarTypeId)
{
    return AI_g_a_stDsgVarTypeTable[eDsgVarTypeId].eGetSetType;
}

/* ---- Affectation ---- | EN: ---- Assignment ---- */

#define AI_C_eOpAffectAdd 6                   /* « += » */
#define AI_C_eOpAffectSub 7                   /* « -= » */
#define AI_C_eOpAffectMul 8                   /* « *= » */
#define AI_C_eOpAffectDiv 9                   /* « /= » */
#define AI_C_eOpAffectIncrement 10            /* « ++ » */
#define AI_C_eOpAffectDecrement 11            /* « -- » */
#define AI_C_eOpAffect 12                     /* « = » */
#define AI_C_eOpUltraPerso 13                 /* « perso. » | EN: "perso." */
#define AI_C_eOpAffectSetX 22                 /* composante x, y, z d'un vecteur remplacée par un réel
                                               * EN: x, y, z component of a vector replaced by a float */
#define AI_C_eOpAffectSetY 23
#define AI_C_eOpAffectSetZ 24
#define AI_C_eOpAffectArray 28                /* liste de valeurs rangées dans un tableau
                                               * EN: list of values stored in an array */
#define AI_C_ucNodeTypeModelRef 41            /* référence à un modèle : rangée comme comportement (supposé)
                                               * EN: reference to a model: stored as a behavior (assumed) */
#define AI_C_ulDefaultField 20                /* champ par défaut (jamais utilisé seul)
                                               * EN: default field (never used alone) */
#define AI_C_ucNoDsgVar 255
#define AI_M_p_stMindOf(hSO) (M_hEngineObject(hSO)->h_Brain->p_stMind)

#ifdef R3_NATIVE /* mise au point : port/glue/r3_fieldtrace.c (R3_TRACE_FIELD=1 ; toujours avant l'erreur)
                  * EN: debugging: port/glue/r3_fieldtrace.c (R3_TRACE_FIELD=1; always before the error) */
void R3N_fn_vTraceField(const char *szOp, ubiS32 eField, ubiS32 lResult, HIE_tdstSuperObject *hSO,
                        HIE_tdstSuperObject *hTarget, const tdstGetSetParam *p_stParam, const void *p_vNode,
                        int bError);
#define AI_M_vTraceField(szOp, eField, lResult, hTarget, p_stValue, bError) \
    R3N_fn_vTraceField(szOp, eField, lResult, hSO, hTarget, p_stValue, p_stNode, bError)
#else
#define AI_M_vTraceField(szOp, eField, lResult, hTarget, p_stValue, bError) ((void)0)
#endif

/* Genre du calcul (selon la cible et l'opérande)
 * EN: Kind of the computation (depending on the target and the operand) */
#define AI_C_ucAffectScalar 0                 /* entiers ou réels | EN: integers or floats */
#define AI_C_ucAffectVectorScalar 1           /* vecteur et réel (ou composante)
                                               * EN: vector and float (or component) */
#define AI_C_ucAffectVectorVector 2           /* deux vecteurs | EN: two vectors */

ubiU32 fn_ucGetTreeNbParam(tdstNodeInterpret *p_stNode);
ubiU8 fn_ucSetFieldValue(ubiS32 eFieldId, HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam);

/* Réel d'une valeur (un entier est converti) | EN: Float of a value (an integer is converted) */
static inline MTH_tdxReal AI_fn_xAffectReal(const tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        return p_stParam->uParam.xValue;
    return (MTH_tdxReal)p_stParam->uParam.lValue;
}

/* Vecteur nul dont la composante ucComp (1 x, 2 y, 3 z) vaut xValue
 * EN: Null vector whose component ucComp (1 x, 2 y, 3 z) is xValue */
static inline void AI_fn_vComponentVector(tdstGetSetParam *p_stParam, ubiU8 ucComp, MTH_tdxReal xValue)
{
    p_stParam->uParam.stVector.xX = 0.0f;
    p_stParam->uParam.stVector.xY = 0.0f;
    p_stParam->uParam.stVector.xZ = 0.0f;
    switch (ucComp) {
    case 1:
        p_stParam->uParam.stVector.xX = xValue;
        break;
    case 2:
        p_stParam->uParam.stVector.xY = xValue;
        break;
    case 3:
        p_stParam->uParam.stVector.xZ = xValue;
        break;
    }
    p_stParam->eType = AI_C_eGetSetTypeVector;
}

static inline void AI_fn_vCopyVectorWordsTo(tdstGetSetParam *p_stDst, const tdstGetSetParam *p_stSrc)
{
    R3_CopyWord(&p_stDst->uParam.stVector.xX, &p_stSrc->uParam.stVector.xX);
    R3_CopyWord(&p_stDst->uParam.stVector.xY, &p_stSrc->uParam.stVector.xY);
    R3_CopyWord(&p_stDst->uParam.stVector.xZ, &p_stSrc->uParam.stVector.xZ);
}

/* 0x697a0 — affectation (« = », « += », « -= », « *= », « /= », « ++ », « -- », composante x/y/z, liste dans un
 * tableau) d'une variable de conception ou d'un champ du moteur, éventuellement d'un autre perso (« perso. »),
 * d'un élément de tableau ou d'une composante de vecteur (« .x », « .y », « .z ») ; la valeur rendue est vide
 * EN: assignment ("=", "+=", "-=", "*=", "/=", "++", "--", x/y/z component, list into an array) of a design
 * variable or an engine field, possibly of another character ("perso."), of an array element or a vector
 * component (".x", ".y", ".z"); the returned value is empty */
tdstNodeInterpret *fn_p_stAffectOperator(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                         tdstGetSetParam *p_stParam)
{
    ubiS32 eOp = p_stNode[-1].lParam;
    ubiU8 ucType = p_stNode->ucType;
    HIE_tdstSuperObject *hTarget = hSO;
    ubiS32 eField = AI_C_ulDefaultField;
    ubiU8 ucDsgVar = AI_C_ucNoDsgVar;
    ubiU8 ucIndex = 0;
    ubiU8 ucComp = 0;
    ubiU8 ucNbValues = 0;
    ubiU8 ucMode, bFloat;
    /* non initialisés dans l'original (voir fn_p_stCode4LitCentreZDx)
     * EN: uninitialized in the original (see fn_p_stCode4LitCentreZDx) */
    tdstGetSetParam stOperand = {0}, stCurrent = {0}, stPerso = {0};
    const MTH3D_tdstVector *p_stOperand;
    MTH_tdxReal xScalar;

    if (eOp == AI_C_eOpAffectArray)
        ucNbValues = (ubiU8)(fn_ucGetTreeNbParam(p_stNode) - 1);
    /* cible « … .x / .y / .z » | EN: target "… .x / .y / .z" */
    if (ucType == AI_C_ucNodeTypeOperator) {
        switch (p_stNode->lParam) {
        case AI_C_eOpVectorX:
            ucComp = 1;
            break;
        case AI_C_eOpVectorY:
            ucComp = 2;
            break;
        case AI_C_eOpVectorZ:
            ucComp = 3;
            break;
        }
        if (ucComp != 0) {
            ucType = p_stNode[1].ucType;
            p_stNode++;
        }
    }
    /* cible « perso.variable » ou élément de tableau « tableau[i] » (éventuellement d'un autre perso)
     * EN: target "perso.variable" or array element "array[i]" (possibly of another character) */
    if (ucType == AI_C_ucNodeTypeOperator) {
        if (p_stNode->lParam == AI_C_eOpUltraPerso) {
            p_stNode = fn_p_stEvalTree(hSO, p_stNode + 1, &stPerso);
            hTarget = AI_fn_hGetParamSuperObject(&stPerso);
            ucType = p_stNode->ucType;
        } else {
            ucType = p_stNode[1].ucType;
            p_stNode++;
            if (ucType == AI_C_ucNodeTypeOperator && p_stNode->lParam == AI_C_eOpUltraPerso) {
                p_stNode = fn_p_stEvalTree(hSO, p_stNode + 1, &stPerso);
                hTarget = AI_fn_hGetParamSuperObject(&stPerso);
            }
            ucDsgVar = (ubiU8)p_stNode->lParam;
            ucType = AI_C_ucNodeTypeOperator;
            p_stNode++;
        }
    }
    if (ucType == AI_C_ucNodeTypeDsgVarRef) {
        ucDsgVar = (ubiU8)p_stNode->lParam;
        p_stNode++;
    } else if (ucType == AI_C_ucNodeTypeField) {
        eField = p_stNode->lParam;
        p_stNode++;
    } else if (ucType == AI_C_ucNodeTypeOperator) {
        /* indice de l'élément du tableau | EN: index of the array element */
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        ucIndex = (ubiU8)AI_fn_lGetIntegerParam(p_stParam);
        ucType = AI_C_ucNodeTypeDsgVarRef;
    }

    if (eOp == AI_C_eOpAffect) {
        if (ucComp != 0) {
            if (ucType == AI_C_ucNodeTypeDsgVarRef) {
                fn_ucGetDsgVar(ucDsgVar, ucIndex, AI_M_p_stMindOf(hTarget), p_stParam);
            } else if (ucType == AI_C_ucNodeTypeField) {
                ubiU8 ucRes = fn_ucGetFieldValue(eField, hTarget, p_stParam);
                AI_M_vTraceField("lecture", eField, ucRes, hTarget, p_stParam, ucRes == 0);
                if (ucRes == 0)   /* erreur si la lecture rend 0 (0x69994, 0x69b20 : bf eq)
                                   * EN: error if the read returns 0 (0x69994, 0x69b20: bf eq) */
                    fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmFieldNotFound, NULL);
            }
            p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stOperand);
            xScalar = AI_fn_xAffectReal(&stOperand);
            switch (ucComp) {
            case 1:
                p_stParam->uParam.stVector.xX = xScalar;
                break;
            case 2:
                p_stParam->uParam.stVector.xY = xScalar;
                break;
            case 3:
                p_stParam->uParam.stVector.xZ = xScalar;
                break;
            }
        } else if (p_stNode->ucType == AI_C_ucNodeTypeModelRef) {
            p_stParam->eType = AI_C_eGetSetTypeComport;
            p_stParam->uParam.pValue = p_stNode->pParam;   /* référence au comportement (pointeur en natif)
                                                            * EN: reference to the behavior (pointer in native) */
            p_stNode++;
        } else {
            p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        }
    } else if (eOp == AI_C_eOpAffectArray) {
        for (; ucNbValues != 0; ucNbValues--, ucIndex++) {
            p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
            fn_ucSetDsgVar(ucDsgVar, ucIndex, AI_M_p_stMindOf(hTarget), p_stParam);
        }
        p_stParam->uParam.lValue = 0;
        p_stParam->eType = AI_C_eGetSetTypeProcedure;
        return p_stNode;
    } else {
        /* valeur actuelle de la cible | EN: current value of the target */
        if (ucType == AI_C_ucNodeTypeDsgVarRef) {
            fn_ucGetDsgVar(ucDsgVar, ucIndex, AI_M_p_stMindOf(hTarget), &stCurrent);
        } else if (ucType == AI_C_ucNodeTypeField) {
            ubiU8 ucRes = fn_ucGetFieldValue(eField, hTarget, &stCurrent);
            AI_M_vTraceField("lecture", eField, ucRes, hTarget, &stCurrent, ucRes == 0);
            if (ucRes == 0)   /* erreur si la lecture rend 0 (0x69994, 0x69b20 : bf eq)
                               * EN: error if the read returns 0 (0x69994, 0x69b20: bf eq) */
                fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmFieldNotFound, NULL);
        }
        /* opérande : 1 pour « ++ » et « -- », sinon l'argument ; ramené à un vecteur pour une composante
         * EN: operand: 1 for "++" and "--", otherwise the argument; reduced to a vector for a component */
        if (eOp == AI_C_eOpAffectDecrement || eOp == AI_C_eOpAffectIncrement) {
            if (ucComp != 0) {
                AI_fn_vComponentVector(&stOperand, ucComp, 1.0f);
            } else {
                stOperand.uParam.lValue = 1;
                stOperand.eType = AI_C_eGetSetTypeInteger;
            }
        } else {
            p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stOperand);
            if (ucComp != 0)
                AI_fn_vComponentVector(&stOperand, ucComp, AI_fn_xAffectReal(&stOperand));
        }
        if (stCurrent.eType == AI_C_eGetSetTypeVector) {
            if (stOperand.eType == AI_C_eGetSetTypeVector) {
                ucMode = AI_C_ucAffectVectorVector;
            } else if ((ubiU32)(eOp - AI_C_eOpAffectSetX) <= 2 || (ubiU32)(eOp - AI_C_eOpAffectMul) <= 1 ||
                       ucComp != 0) {
                ucMode = AI_C_ucAffectVectorScalar;
            } else {
                stOperand.uParam.stVector.xX = 0.0f;
                stOperand.uParam.stVector.xY = 0.0f;
                stOperand.uParam.stVector.xZ = 0.0f;
                ucMode = AI_C_ucAffectVectorVector;
            }
        } else {
            ucMode = AI_C_ucAffectScalar;
            if (stOperand.eType == AI_C_eGetSetTypeVector) {
                stOperand.eType = AI_C_eGetSetTypeReal;
                stOperand.uParam.xValue = 0.0f;
            }
        }
        if (ucMode != AI_C_ucAffectScalar) {
            /* vecteur : réel opérande (vecteur × réel) ou vecteur opérande (le pointeur est nul dans le premier
             * cas : l'original lit alors l'adresse 0 pour une composante)
             * EN: vector: float operand (vector × float) or vector operand (the pointer is null in the first case:
             * the
             * original then reads address 0 for a component) */
            p_stParam->eType = AI_C_eGetSetTypeVector;
            xScalar = 0.0f;
            p_stOperand = NULL;
            if (ucMode == AI_C_ucAffectVectorScalar) {
                xScalar = AI_fn_xAffectReal(&stOperand);
                AI_fn_vCopyVectorWordsTo(p_stParam, &stCurrent);
            } else {
                p_stOperand = &stOperand.uParam.stVector;
            }
            switch (eOp) {
            case AI_C_eOpAffectSetX:
                p_stParam->uParam.stVector.xX = xScalar;
                break;
            case AI_C_eOpAffectSetY:
                p_stParam->uParam.stVector.xY = xScalar;
                break;
            case AI_C_eOpAffectSetZ:
                p_stParam->uParam.stVector.xZ = xScalar;
                break;
            case AI_C_eOpAffectMul:
                if (ucComp == 0) {
                    p_stParam->uParam.stVector.xX = xScalar * stCurrent.uParam.stVector.xX;
                    p_stParam->uParam.stVector.xY = xScalar * stCurrent.uParam.stVector.xY;
                    p_stParam->uParam.stVector.xZ = xScalar * stCurrent.uParam.stVector.xZ;
                    break;
                }
                AI_fn_vCopyVectorWordsTo(p_stParam, &stCurrent);
                switch (ucComp) {
                case 1:
                    p_stParam->uParam.stVector.xX = stCurrent.uParam.stVector.xX * p_stOperand->xX;
                    break;
                case 2:
                    p_stParam->uParam.stVector.xY = stCurrent.uParam.stVector.xY * p_stOperand->xY;
                    break;
                case 3:
                    p_stParam->uParam.stVector.xZ = stCurrent.uParam.stVector.xZ * p_stOperand->xZ;
                    break;
                }
                break;
            case AI_C_eOpAffectDiv:
                if (ucComp == 0) {
                    p_stParam->uParam.stVector.xX = stCurrent.uParam.stVector.xX / xScalar;
                    p_stParam->uParam.stVector.xY = stCurrent.uParam.stVector.xY / xScalar;
                    p_stParam->uParam.stVector.xZ = stCurrent.uParam.stVector.xZ / xScalar;
                    break;
                }
                AI_fn_vCopyVectorWordsTo(p_stParam, &stCurrent);
                switch (ucComp) {
                case 1:
                    p_stParam->uParam.stVector.xX = stCurrent.uParam.stVector.xX / p_stOperand->xX;
                    break;
                case 2:
                    p_stParam->uParam.stVector.xY = stCurrent.uParam.stVector.xY / p_stOperand->xY;
                    break;
                case 3:
                    p_stParam->uParam.stVector.xZ = stCurrent.uParam.stVector.xZ / p_stOperand->xZ;
                    break;
                }
                break;
            case AI_C_eOpAffectAdd:
            case AI_C_eOpAffectIncrement:
                p_stParam->uParam.stVector.xX = stCurrent.uParam.stVector.xX + p_stOperand->xX;
                p_stParam->uParam.stVector.xY = stCurrent.uParam.stVector.xY + p_stOperand->xY;
                p_stParam->uParam.stVector.xZ = stCurrent.uParam.stVector.xZ + p_stOperand->xZ;
                break;
            case AI_C_eOpAffectSub:
            case AI_C_eOpAffectDecrement:
                p_stParam->uParam.stVector.xX = stCurrent.uParam.stVector.xX - p_stOperand->xX;
                p_stParam->uParam.stVector.xY = stCurrent.uParam.stVector.xY - p_stOperand->xY;
                p_stParam->uParam.stVector.xZ = stCurrent.uParam.stVector.xZ - p_stOperand->xZ;
                break;
            default:
                p_stParam->uParam.stVector.xX = 0.0f;
                p_stParam->uParam.stVector.xY = 0.0f;
                p_stParam->uParam.stVector.xZ = 0.0f;
                break;
            }
        } else {
            bFloat = (ubiU8)fn_ucAreThereFloatIfYesConvertThem(&stOperand, &stCurrent);
            p_stParam->uParam.lValue = 0;
            p_stParam->eType = AI_C_eGetSetTypeInteger;
            switch (eOp) {
            case AI_C_eOpAffectAdd:
            case AI_C_eOpAffectIncrement:
                if (bFloat) {
                    p_stParam->uParam.xValue = stCurrent.uParam.xValue + stOperand.uParam.xValue;
                    p_stParam->eType = AI_C_eGetSetTypeReal;
                } else {
                    p_stParam->uParam.lValue = stCurrent.uParam.lValue + stOperand.uParam.lValue;
                    p_stParam->eType = AI_C_eGetSetTypeInteger;
                }
                break;
            case AI_C_eOpAffectSub:
            case AI_C_eOpAffectDecrement:
                if (bFloat) {
                    p_stParam->uParam.xValue = stCurrent.uParam.xValue - stOperand.uParam.xValue;
                    p_stParam->eType = AI_C_eGetSetTypeReal;
                } else {
                    p_stParam->uParam.lValue = stCurrent.uParam.lValue - stOperand.uParam.lValue;
                    p_stParam->eType = AI_C_eGetSetTypeInteger;
                }
                break;
            case AI_C_eOpAffectMul:
                if (bFloat) {
                    p_stParam->uParam.xValue = stCurrent.uParam.xValue * stOperand.uParam.xValue;
                    p_stParam->eType = AI_C_eGetSetTypeReal;
                } else {
                    p_stParam->uParam.lValue = stCurrent.uParam.lValue * stOperand.uParam.lValue;
                    p_stParam->eType = AI_C_eGetSetTypeInteger;
                }
                break;
            case AI_C_eOpAffectDiv:
                /* division ignorée si le diviseur est nul (réel : en deçà du plus petit réel normalisé)
                 * EN: division skipped if the divisor is zero (float: below the smallest normalized float) */
                if (bFloat ? !(fn_xAbs(stOperand.uParam.xValue) > AI_C_xMinDivisor) : stOperand.uParam.lValue == 0)
                    break;
                if (bFloat) {
                    p_stParam->uParam.xValue = stCurrent.uParam.xValue / stOperand.uParam.xValue;
                    p_stParam->eType = AI_C_eGetSetTypeReal;
                } else {
                    p_stParam->uParam.lValue = fn_lDivw(stCurrent.uParam.lValue, stOperand.uParam.lValue);
                    p_stParam->eType = AI_C_eGetSetTypeInteger;
                }
                break;
            }
        }
    }
    /* écriture de la cible | EN: write of the target */
    if (ucType == AI_C_ucNodeTypeDsgVarRef) {
        fn_ucSetDsgVar(ucDsgVar, ucIndex, AI_M_p_stMindOf(hTarget), p_stParam);
    } else if (ucType == AI_C_ucNodeTypeField) {
        ubiU8 ucRes = fn_ucSetFieldValue(eField, hTarget, p_stParam);
        AI_M_vTraceField("ecriture", eField, ucRes, hTarget, p_stParam, ucRes == 0);
        /* original (0x6a12c : clrlwi. r0,r3,24 ; bf eq) : erreur quand l'écriture rend 0 (champ en lecture seule).
         * Le C avait le test inversé : toute écriture réussie d'un champ (manette, ombre) était une erreur fatale
         * EN: original (0x6a12c: clrlwi. r0,r3,24 ; bf eq): error when the write returns 0 (read-only field).
         * The C had the test reversed: every successful write of a field (gamepad, shadow) was a fatal error */
        if (ucRes == 0)
            fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmFieldNotFound, NULL);
    }
    p_stParam->uParam.lValue = 0;
    p_stParam->eType = AI_C_eGetSetTypeProcedure;
    return p_stNode;
}
