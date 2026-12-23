/*
 * protection.c — fonctions et procédures de l'IA liées à la protection contre la copie (supposé) : lecture de
 * mots du code chargé (à un décalage de la base du module), opérations entières sur ces mots, somme de leurs
 * carrés dans une variable du concepteur.
 *
 * EN: protection.c — AI functions and procedures related to copy protection (assumed): reading of words of the
 * loaded code (at an offset from the module base), integer operations on these words, sum of their squares in
 * a designer variable.
 */
#include "ai_fn2.h"
#include "../platform/r3_port.h"

#define AI_C_eFuncIntXor 367                  /* 367 à 374 : opérations entières sur deux arguments
                                               * EN: 367 to 374: integer operations on two arguments */
#define AI_C_eFuncIntAnd 368
#define AI_C_eFuncIntOr 369
#define AI_C_eFuncIntNone 370                 /* résultat nul | EN: zero result */
#define AI_C_eFuncIntDivide 371               /* division non signée | EN: unsigned division */
#define AI_C_eFuncIntMultiply 372
#define AI_C_eFuncIntAdd 373
#define AI_C_eFuncIntSubtract 374
#define AI_C_eFuncReadModuleWord 375          /* mot lu à un décalage de la base du module
                                               * EN: word read at an offset from the module base */
#define AI_C_eProcAddSquareOfModuleWord 396
#define AI_C_uwErmBadId 40                    /* erreur de l'IA : identifiant inattendu (supposé)
                                               * EN: AI error: unexpected identifier (assumed) */
#define AI_C_eGetSetTypeULong 7               /* entier non signé (même valeur que AI_C_eGetSetTypeTime)
                                               * EN: unsigned integer (same value as AI_C_eGetSetTypeTime) */

/* 0x3f950 — fonction 375 : mot du module à un décalage ; fonctions 367 à 374 : ou exclusif, et, ou, (rien),
 * division non signée, produit, somme, différence de deux entiers
 * EN: function 375: word of the module at an offset; functions 367 to 374: exclusive or, and, or, (nothing),
 * unsigned division, product, sum, difference of two integers */
tdstNodeInterpret *fn_p_stComputeXor(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    ubiU32 ulResult = 0, ulA, ulB;
    char *p_cModule = (char *)GetModuleHandleA(NULL);
    tdstGetSetParam stA, stB;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stA);
    ulA = (ubiU32)stA.uParam.lValue;
    if (eFuncId == AI_C_eFuncReadModuleWord) {
        ulResult = *(ubiU32 *)(p_cModule + ulA);
    } else {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stB);
        ulB = (ubiU32)stB.uParam.lValue;
        switch (eFuncId) {
        case AI_C_eFuncIntXor:
            ulResult = ulA ^ ulB;
            break;
        case AI_C_eFuncIntAnd:
            ulResult = ulA & ulB;
            break;
        case AI_C_eFuncIntOr:
            ulResult = ulA | ulB;
            break;
        case AI_C_eFuncIntDivide:
            ulResult = ulA / ulB;           /* divwu : division par zéro non définie, comme l'original
                                             * EN: divwu: division by zero undefined, like the original */
            break;
        case AI_C_eFuncIntMultiply:
            ulResult = ulA * ulB;
            break;
        case AI_C_eFuncIntAdd:
            ulResult = ulA + ulB;
            break;
        case AI_C_eFuncIntSubtract:
            ulResult = ulA - ulB;
            break;
        default:
            break;
        }
    }
    p_stParam->uParam.lValue = (ubiS32)ulResult;
    p_stParam->eType = AI_C_eGetSetTypeULong;
    return p_stNode;
}

/* 0x5bb60 — procédure 396 : ajoute le carré (64 bits) du mot du module lu au décalage donné à la variable du
 * concepteur désignée, vue comme un entier de 64 bits (deux premiers mots d'un vecteur)
 * EN: procedure 396: adds the square (64 bits) of the module word read at the given offset to the designated
 * designer variable, seen as a 64-bit integer (first two words of a vector) */
tdstNodeInterpret *fn_p_stMiscProtectProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;
    char *p_cModule = (char *)GetModuleHandleA(NULL);
    HIE_tdstSuperObject *hPerso = NULL;    /* pile à zéro du banc si l'opérateur ne l'écrit pas
                                            * EN: test bench's zeroed stack if the operator does not write it */
    tdstGetSetParam stParam;
    ubiU32 a3_ulOld[3];
    unsigned long long ullSum;
    AI_tdstMind *p_stMind;
    ubiU32 ulWord;
    ubiU8 ucVar;

    if (eProcId != AI_C_eProcAddSquareOfModuleWord) {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmBadId, NULL);
        return p_stNode;
    }
    p_stNode = AI_fn_p_stGetDsgVarRefPerso(hSO, p_stNode, &hPerso);
    ucVar = (ubiU8)p_stNode->lParam;
    p_stNode++;
    p_stMind = M_hEngineObject(hPerso)->h_Brain->p_stMind;
    if ((ubiU8)fn_ucGetDsgVar(ucVar, 0, p_stMind, &stParam) != 1)
        return p_stNode;
    a3_ulOld[0] = ((ubiU32 *)&stParam.uParam)[0];
    a3_ulOld[1] = ((ubiU32 *)&stParam.uParam)[1];
    a3_ulOld[2] = ((ubiU32 *)&stParam.uParam)[2];
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulWord = *(ubiU32 *)(p_cModule + stParam.uParam.lValue);
    ullSum = (((unsigned long long)a3_ulOld[0] << 32) | a3_ulOld[1]) + (unsigned long long)ulWord * ulWord;
    ((ubiU32 *)&stParam.uParam)[0] = (ubiU32)(ullSum >> 32);
    ((ubiU32 *)&stParam.uParam)[1] = (ubiU32)ullSum;
    ((ubiU32 *)&stParam.uParam)[2] = a3_ulOld[2];
    stParam.eType = AI_C_eGetSetTypeVector;
    fn_ucSetDsgVar(ucVar, 0, p_stMind, &stParam);
    return p_stNode;
}
