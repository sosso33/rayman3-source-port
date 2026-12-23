/*
 * points.c — fonctions de l'IA des points de magie (entiers) et des points d'air (réels) du joueur :
 * lecture, ajout, retrait, borné par le maximum et par 0 ; opérations sur les vecteurs.
 * EN: points.c — AI functions for the player's magic points (integers) and air points (floats): read, add,
 * remove, bounded by the maximum and by 0; operations on vectors.
 */
#include "ai_fn2.h"
#include "../platform/r3_port.h"

#define AI_C_eFuncMagicGet 142
#define AI_C_eFuncMagicGetMax 143
#define AI_C_eFuncMagicAdd 144
#define AI_C_eFuncMagicAddMax 145
#define AI_C_eFuncMagicSub 146
#define AI_C_eFuncMagicSubMax 147
#define AI_C_eFuncAirGet 148
#define AI_C_eFuncAirGetMax 149
#define AI_C_eFuncAirAdd 150
#define AI_C_eFuncAirAddMax 151
#define AI_C_eFuncAirSub 152
#define AI_C_eFuncAirSubMax 153

/* Valeur entière d'un argument (réel tronqué) | EN: Integer value of an argument (float truncated) */
static ubiS32 fn_lArgToInt(tdstGetSetParam *p_stParam)
{
    return p_stParam->eType == AI_C_eGetSetTypeReal ? R3_FloatToS32(p_stParam->uParam.xValue)
                                                     : p_stParam->uParam.lValue;
}

/* Valeur réelle d'un argument (entier converti) | EN: Float value of an argument (integer converted) */
static MTH_tdxReal fn_xArgToReal(tdstGetSetParam *p_stParam)
{
    return p_stParam->eType == AI_C_eGetSetTypeReal ? p_stParam->uParam.xValue
                                                     : (MTH_tdxReal)p_stParam->uParam.lValue;
}

/* 0x49310 — fonctions 142 à 147 : points de magie (lire, maximum ; ajouter, borné par le maximum ; augmenter le
 * maximum ; retirer, borné par 0 ; diminuer le maximum, borné par 0). Rien pour un autre identifiant.
 * EN: functions 142 to 147: magic points (read, maximum; add, capped at the maximum; increase the maximum;
 * remove, floored at 0; decrease the maximum, floored at 0). Nothing for another identifier. */
tdstNodeInterpret *fn_p_stCode4PointsDeMagie(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                             tdstGetSetParam *p_stParam)
{
    AI_tdstMagicAndAirPoints_ *p_stPoints = &AI_g_stMagicAndAirPoints;
    tdstGetSetParam stArg;
    ubiS32 lValue, lResult;

    switch (p_stNode[-1].lParam) {
    case AI_C_eFuncMagicGet:
        lResult = p_stPoints->lMagicPoints;
        break;
    case AI_C_eFuncMagicGetMax:
        lResult = p_stPoints->lMagicPointsMax;
        break;
    case AI_C_eFuncMagicAdd:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        lValue = fn_lArgToInt(&stArg);
        lResult = p_stPoints->lMagicPointsMax;
        p_stPoints->lMagicPoints = p_stPoints->lMagicPoints + lValue;
        if (p_stPoints->lMagicPoints > lResult)
            p_stPoints->lMagicPoints = lResult;
        lResult = p_stPoints->lMagicPoints;
        break;
    case AI_C_eFuncMagicAddMax:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        lResult = p_stPoints->lMagicPointsMax + fn_lArgToInt(&stArg);
        p_stPoints->lMagicPointsMax = lResult;
        break;
    case AI_C_eFuncMagicSub:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        p_stPoints->lMagicPoints = p_stPoints->lMagicPoints - fn_lArgToInt(&stArg);
        if (p_stPoints->lMagicPoints < 0)
            p_stPoints->lMagicPoints = 0;
        lResult = p_stPoints->lMagicPoints;
        break;
    case AI_C_eFuncMagicSubMax:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        p_stPoints->lMagicPointsMax = p_stPoints->lMagicPointsMax - fn_lArgToInt(&stArg);
        if (p_stPoints->lMagicPointsMax < 0)
            p_stPoints->lMagicPointsMax = 0;
        lResult = p_stPoints->lMagicPointsMax;
        break;
    default:
        return p_stNode;
    }
    p_stParam->uParam.lValue = lResult;
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode;
}

/* 0x49550 — fonctions 148 à 153 : points d'air, mêmes opérations en réels (le maximum diminué abaisse aussi les
 * points d'air au-dessus de lui)
 * EN: functions 148 to 153: air points, same operations in floats (a decreased maximum also lowers the air
 * points above it) */
tdstNodeInterpret *fn_p_stCode4PointsDair(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                          tdstGetSetParam *p_stParam)
{
    AI_tdstMagicAndAirPoints_ *p_stPoints = &AI_g_stMagicAndAirPoints;
    MTH_tdxReal xSign = 1.0f;
    tdstGetSetParam stArg;
    MTH_tdxReal xResult;

    switch (p_stNode[-1].lParam) {
    case AI_C_eFuncAirGet:
        xResult = p_stPoints->xAirPoints;
        break;
    case AI_C_eFuncAirGetMax:
        xResult = p_stPoints->xAirPointsMax;
        break;
    case AI_C_eFuncAirSub:
        xSign = -1.0f;
        /* suite commune avec l'ajout | EN: continuation shared with the addition */
    case AI_C_eFuncAirAdd:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        xResult = p_stPoints->xAirPoints + xSign * fn_xArgToReal(&stArg);
        if (xResult > p_stPoints->xAirPointsMax)
            xResult = p_stPoints->xAirPointsMax;
        else if (xResult < 0.0f)
            xResult = 0.0f;
        p_stPoints->xAirPoints = xResult;
        break;
    case AI_C_eFuncAirSubMax:
        xSign = -1.0f;
        /* suite commune avec l'augmentation | EN: continuation shared with the increase */
    case AI_C_eFuncAirAddMax:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        xResult = p_stPoints->xAirPointsMax + xSign * fn_xArgToReal(&stArg);
        if (xResult < 0.0f)
            xResult = 0.0f;
        if (xResult < p_stPoints->xAirPoints)
            p_stPoints->xAirPoints = xResult;
        p_stPoints->xAirPointsMax = xResult;
        break;
    default:
        return p_stNode;
    }
    p_stParam->uParam.xValue = xResult;
    p_stParam->eType = AI_C_eGetSetTypeReal;
    return p_stNode;
}

#define AI_C_eFuncVectorCross 220             /* produit vectoriel | EN: cross product */
#define AI_C_eFuncVectorNormalize 221         /* vecteur normé (inchangé s'il est presque nul)
                                               * EN: normalized vector (unchanged if nearly null) */
#define AI_C_uwErmBadFunctionId 39            /* erreur de l'IA : identifiant de fonction inattendu (supposé)
                                               * EN: AI error: unexpected function identifier (assumed) */
#define AI_C_xVectorNullEpsilon 9.999999717180685e-10f

/* 0x45ca0 — fonctions 220 (produit vectoriel de deux vecteurs) et 221 (vecteur normé)
 * EN: functions 220 (cross product of two vectors) and 221 (normalized vector) */
tdstNodeInterpret *fn_p_stVectorOperations(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                           tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    MTH3D_tdstVector *p_stV = &p_stParam->uParam.stVector;
    MTH3D_tdstVector stA;
    MTH_tdxReal xInvNorm;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    if (eFuncId == AI_C_eFuncVectorCross) {
        stA = *p_stV;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        {
            MTH_tdxReal xBX = p_stV->xX, xBY = p_stV->xY, xBZ = p_stV->xZ;

            p_stV->xX = R3_FMS(stA.xY, xBZ, stA.xZ * xBY);
            p_stV->xY = R3_FMS(stA.xZ, xBX, stA.xX * xBZ);
            p_stV->xZ = R3_FMS(stA.xX, xBY, stA.xY * xBX);
        }
    } else if (eFuncId == AI_C_eFuncVectorNormalize) {
        if (__builtin_fabsf(p_stV->xX) < AI_C_xVectorNullEpsilon && __builtin_fabsf(p_stV->xY) < AI_C_xVectorNullEpsilon &&
            __builtin_fabsf(p_stV->xZ) < AI_C_xVectorNullEpsilon)
            return p_stNode;
        xInvNorm = 1.0f / (MTH_tdxReal)sqrt(p_stV->xZ * p_stV->xZ + (p_stV->xX * p_stV->xX + p_stV->xY * p_stV->xY));
        p_stV->xX = xInvNorm * p_stV->xX;
        p_stV->xY = xInvNorm * p_stV->xY;
        p_stV->xZ = xInvNorm * p_stV->xZ;
    } else {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmBadFunctionId, NULL);
    }
    return p_stNode;
}
