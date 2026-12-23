/*
 * tri_v11.c — fonctions de comparaison passées à qsort par fn_p_stSortArray (tableaux de variables de conception
 * d'entiers et de réels), et fonctions vides de l'IA. Vague 11.
 *
 * Les quatre comparaisons rendent -1 quand le SECOND élément précède le premier dans l'ordre demandé, sinon 1 s'ils
 * diffèrent et 0 s'ils sont égaux (forme exacte de l'original : un NaN donne 1).
 *
 * EN: tri_v11.c — comparison functions passed to qsort by fn_p_stSortArray (design variable arrays of integers
 * and floats), and empty AI functions. Wave 11.
 *
 * The four comparisons return -1 when the SECOND element precedes the first in the requested order,
 * otherwise 1 if they differ and 0 if they are equal (exact form of the original: a NaN gives 1).
 */
#include "ai_interp.h"

/* 0x589a0 — ordre décroissant des réels (-1 si *p_vB < *p_vA) | EN: descending order of floats (-1 if *p_vB < *p_vA) */
int fni_CompareFloatLess(const void *p_vA, const void *p_vB)
{
    MTH_tdxReal xA = *(const MTH_tdxReal *)p_vA;
    MTH_tdxReal xB = *(const MTH_tdxReal *)p_vB;

    if (xB < xA)
        return -1;
    return xB != xA;
}

/* 0x58a00 — ordre croissant des réels (-1 si *p_vB > *p_vA) | EN: ascending order of floats (-1 if *p_vB > *p_vA) */
int fni_CompareFloatGreater(const void *p_vA, const void *p_vB)
{
    MTH_tdxReal xA = *(const MTH_tdxReal *)p_vA;
    MTH_tdxReal xB = *(const MTH_tdxReal *)p_vB;

    if (xB > xA)
        return -1;
    return xB != xA;
}

/* 0x58a70 — ordre croissant des entiers (-1 si *p_vB > *p_vA)
 * EN: ascending order of integers (-1 if *p_vB > *p_vA) */
int fni_CompareIntegerGreater(const void *p_vA, const void *p_vB)
{
    ubiS32 lA = *(const ubiS32 *)p_vA;
    ubiS32 lB = *(const ubiS32 *)p_vB;

    if (lB > lA)
        return -1;
    return lB != lA;
}

/* 0x58ae0 — ordre décroissant des entiers (-1 si *p_vB < *p_vA)
 * EN: descending order of integers (-1 if *p_vB < *p_vA) */
int fni_CompareIntegerLess(const void *p_vA, const void *p_vB)
{
    ubiS32 lA = *(const ubiS32 *)p_vA;
    ubiS32 lB = *(const ubiS32 *)p_vB;

    if (lB < lA)
        return -1;
    return lB != lA;
}

/* 0x71d90 — seconde passe du chargement d'un esprit : vide dans cette version
 * EN: second pass of a mind's loading: empty in this version */
void fn_vSecondPassOfMindLoading(AI_tdstMind *p_stMind, ubiU8 bInFix, ubiU32 eObjectInit)
{
    (void)p_stMind;
    (void)bInFix;
    (void)eObjectInit;
}

/* 0x72590 — recherche des comportements inutilisés (outil de mise au point) : vide dans cette version
 * EN: search for unused behaviors (debugging tool): empty in this version */
void fn_vTestUnusedComport(void)
{
}
