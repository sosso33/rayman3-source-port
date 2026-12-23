/*
 * mots_cles.c — mots-clés de boucle de l'IA : « boucle n fois » (89) … « fin de boucle » (90), « sortir ».
 * Les boucles en cours sont empilées dans trois tables indexées par AI_g_lLoopDepth : nœud du mot-clé,
 * premier nœud du corps, nombre de tours.
 *
 * EN: mots_cles.c — AI loop keywords: "loop n times" (89) … "end loop" (90), "break".
 * Running loops are stacked in three tables indexed by AI_g_lLoopDepth: keyword node, first node of the
 * body, number of iterations.
 */
#include "ai_fn2.h"

/* Les « mots-clés » de boucle sont des procédures (nœuds de type AI_C_ucNodeTypeProcedure)
 * EN: The loop "keywords" are procedures (nodes of type AI_C_ucNodeTypeProcedure) */
#define AI_C_lKeyWordLoop 89                  /* début de boucle | EN: start of loop */
#define AI_C_lKeyWordEndLoop 90               /* fin de boucle | EN: end of loop */

/* 0x52040 — rend le nœud qui suit la fin de la boucle commencée au mot-clé p_stLoop ; la distance est
 * mémorisée dans le nœud du mot-clé (+4) au premier passage
 * EN: returns the node that follows the end of the loop started at keyword p_stLoop; the distance is stored
 * in the keyword node (+4) on the first pass */
tdstNodeInterpret *fn_p_stSkipLoop(tdstNodeInterpret *p_stLoop)
{
    tdstNodeInterpret *p_stNode = p_stLoop;
    ubiS32 lNested = 0;

    if (p_stLoop->uwNodeToSkip != 0)
        return p_stLoop + p_stLoop->uwNodeToSkip;
    while (p_stNode->ucType != AI_C_ucNodeTypeEndTree) {
        if (p_stNode->ucType == AI_C_ucNodeTypeProcedure) {
            if (p_stNode->lParam == AI_C_lKeyWordLoop) {
                lNested++;
            } else if (p_stNode->lParam == AI_C_lKeyWordEndLoop) {
                if (--lNested <= 0) {
                    p_stNode++;
                    break;
                }
            }
        }
        p_stNode++;
    }
    p_stLoop->uwNodeToSkip = (ubiU16)(p_stNode - p_stLoop);
    return p_stNode;
}

/* 0x51dd0 — sort de n + 1 boucles (n borné au nombre de boucles en cours moins un)
 * EN: breaks out of n + 1 loops (n capped at the number of running loops minus one) */
tdstNodeInterpret *fn_p_stBreakKeyword(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 lDepth, lNbLevels;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lDepth = AI_g_lLoopDepth;
    lNbLevels = stParam.uParam.lValue;
    if (lDepth < 1)
        return p_stNode;
    if (lNbLevels > lDepth - 1)
        lNbLevels = lDepth - 1;
    p_stNode = fn_p_stSkipLoop(AI_g_a_p_stLoopStart[lDepth - lNbLevels - 1]);
    AI_g_lLoopDepth -= lNbLevels + 1;
    return p_stNode;
}

/* 0x51f60 — début de boucle : le nombre de tours est évalué ; zéro tour : saut après la fin de boucle
 * EN: start of loop: the number of iterations is evaluated; zero iterations: jump past the end of loop */
tdstNodeInterpret *fn_p_stLoopKeyWord(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    tdstNodeInterpret *p_stKeyWord = p_stNode - 1;
    ubiS32 lDepth;

    AI_g_a_p_stLoopStart[AI_g_lLoopDepth] = p_stKeyWord;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lDepth = AI_g_lLoopDepth;
    AI_g_a_lLoopCount[lDepth] = stParam.uParam.lValue;
    if (stParam.uParam.lValue == 0)
        return fn_p_stSkipLoop(p_stKeyWord);
    AI_g_lLoopDepth = lDepth + 1;
    AI_g_a_p_stLoopBody[lDepth] = p_stNode;
    return p_stNode;
}

/* 0x51eb0 — fin de boucle « n fois » : un tour de moins ; s'il en reste, on repart au début du corps, sinon la
 * boucle est dépilée
 * EN: end of "n times" loop: one iteration less; if some remain, restart at the beginning of the body,
 * otherwise the loop is popped */
tdstNodeInterpret *fn_p_stEndLoopKeyWord(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 lDepth = AI_g_lLoopDepth;

    (void)hSO;
    if (lDepth == 0)
        return p_stNode;
    if (--AI_g_a_lLoopCount[lDepth - 1] > 0)
        return AI_g_a_p_stLoopBody[lDepth - 1];
    AI_g_lLoopDepth = lDepth - 1;
    return p_stNode;
}
