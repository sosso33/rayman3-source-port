/*
 * keywords.c — mots-clés des scripts : si / sinon / tant que, acteur principal.
 * EN: keywords.c — script keywords: if / else / while, main actor.
 */
#include "ai_fn1.h"

extern void *AI_g_a_fnKeyWordTable[];                 /* fonctions des mots-clés, par identifiant (zone du TOC)
                                                       * EN: keyword functions, by identifier (TOC area) */
extern ubiS32 AI_g_lWhileDepth;                       /* nombre de boucles « tant que » en cours
                                                       * EN: number of "while" loops in progress */
extern AI_tdstWhileLoop AI_g_a_stWhileStack[];         /* pile des boucles « tant que » (50 niveaux)
                                                        * EN: stack of the "while" loops (50 levels) */
extern ubiU8 AI_g_ucIfFrameCounter;                    /* compteur qui cadence les « si » une trame sur 2^n (supposé)
                                                        * EN: counter that paces the "if" one frame in 2^n (assumed) */
extern ubiS8 AI_g_bSkipIfNotU64;                       /* blocs « si pas U64 » sautés (supposé)
                                                        * EN: "if not U64" blocks skipped (assumed) */
extern ubiS8 AI_g_bSkipIfDebug;                        /* blocs « si debug » sautés (supposé ; zone du TOC)
                                                        * EN: "if debug" blocks skipped (assumed; TOC area) */

/* 0x31ea0 */
void *fn_p_fn_pGetKeyWordFunctionPtr(ubiS32 eKeyWordId)
{
    return AI_g_a_fnKeyWordTable[eKeyWordId];
}

/* 0x32210 — fin de boucle : réévalue la condition de la boucle en cours ; vraie, on repart au début du corps,
 * sinon la boucle est dépilée
 * EN: end of loop: reevaluates the condition of the current loop; true, start again at the beginning of the body,
 * otherwise the loop is popped */
tdstNodeInterpret *fn_p_stEndWhileKeyWord(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                          tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stCondition;
    AI_tdstWhileLoop *p_stLoop;

    (void)p_stParam;
    if (AI_g_lWhileDepth == 0)
        return p_stNode;
    p_stLoop = &AI_g_a_stWhileStack[AI_g_lWhileDepth - 1];
    fn_p_stEvalTree(hSO, p_stLoop->p_stCondition, &stCondition);
    if (stCondition.uParam.lValue != 0)
        return p_stLoop->p_stBody;
    AI_g_lWhileDepth = AI_g_lWhileDepth - 1;
    return p_stNode;
}

/* 0x32310 0x32ae0 — début de bloc : évaluation ordinaire | EN: start of block: ordinary evaluation */
tdstNodeInterpret *fn_p_stBeginWhileKeyWord(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                            tdstGetSetParam *p_stParam)
{
    return fn_p_stIntelligenceEvalTreeEngine(hSO, p_stNode, p_stParam);
}

/* 0x324c0 — nœud qui suit le « fin tant que » correspondant (boucles imbriquées comptées) ; le saut est
 * mémorisé dans le nœud du « tant que »
 * EN: node that follows the matching "end while" (nested loops counted); the skip is
 * memorized in the node of the "while" */
tdstNodeInterpret *fn_p_stSkipWhile(tdstNodeInterpret *p_stWhile)
{
    tdstNodeInterpret *p_stNode = p_stWhile;
    ubiS32 lDepth = 0;
    ubiU16 uwSkip = p_stWhile->uwNodeToSkip;

    if (uwSkip != 0)
        return p_stWhile + uwSkip;
    for (; p_stNode->ucType != AI_C_ucNodeTypeEndTree; p_stNode++) {
        if (p_stNode->ucType != AI_C_ucNodeTypeKeyWord)
            continue;
        if (p_stNode->lParam == AI_C_lKeyWordWhile) {
            lDepth++;
        } else if (p_stNode->lParam == AI_C_lKeyWordEndWhile) {
            if (--lDepth <= 0) {
                p_stNode++;
                break;
            }
        }
    }
    p_stWhile->uwNodeToSkip = (ubiU16)fn_lNodeDistance(p_stNode, p_stWhile);
    return p_stNode;
}

/* 0x323a0 — « tant que » : condition fausse, on saute la boucle ; vraie, la boucle est empilée
 * EN: "while": condition false, the loop is skipped; true, the loop is pushed */
tdstNodeInterpret *fn_p_stWhileKeyWord(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                       tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stCondition = {0};
    AI_tdstWhileLoop *p_stLoop = &AI_g_a_stWhileStack[AI_g_lWhileDepth];
    tdstNodeInterpret *p_stBody;

    p_stLoop->p_stWhile = p_stNode - 1;
    p_stLoop->p_stCondition = p_stNode;
    p_stBody = fn_p_stEvalTree(hSO, p_stNode, &stCondition);
    if (stCondition.uParam.lValue == 0)
        return fn_p_stSkipWhile(p_stNode - 1);
    p_stLoop->p_stBody = p_stBody;
    AI_g_lWhileDepth = AI_g_lWhileDepth + 1;
    p_stParam->uParam.lValue = 0;
    p_stParam->eType = AI_C_eGetSetTypeProcedure;
    return p_stBody;
}

/* 0x32580 — « si » et ses variantes : si non (1), si une trame sur 2^n (2 à 7), et leur négation (8 à 13).
 * Une trame sautée rend faux sans évaluer la condition. Faux : on saute le bloc « alors » (et le mot-clé de
 * fin de bloc qui le suit à la même profondeur).
 * EN: "if" and its variants: if not (1), if one frame in 2^n (2 to 7), and their negation (8 to 13).
 * A skipped frame returns false without evaluating the condition. False: the "then" block is skipped (and the
 * end-of-block keyword that follows it at the same depth). */
tdstNodeInterpret *fn_p_stIfKeyWord(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                    tdstGetSetParam *p_stParam)
{
    tdstNodeInterpret *p_stIf = p_stNode - 1;
    tdstNodeInterpret *p_stNext = p_stNode;
    ubiS8 bNot = 0;
    ubiS8 cMasked;
    ubiS32 lKind = p_stIf->lParam;

    if (lKind == AI_C_lKeyWordIf) {
        p_stNext = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    } else if ((ubiU32)lKind <= 13) {
        switch (lKind) {
        case AI_C_lKeyWordIfNot:
            p_stNext = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
            p_stParam->uParam.lValue = p_stParam->uParam.lValue == 0;
            goto L_Result;
        case 8: case 9: case 10: case 11: case 12: case 13:
            bNot = 1;
            lKind -= 6;
            /* fall through */
        default:
            /* lKind de 2 à 7 : une trame sur 2^(lKind - 1) | EN: lKind from 2 to 7: one frame in 2^(lKind - 1) */
            cMasked = (ubiS8)(AI_g_ucIfFrameCounter & ((1u << (lKind - 1)) - 1));
            break;
        }
        if (cMasked != 0) {
            p_stParam->uParam.lValue = 0;
            p_stNext = fn_p_stSkipArgumentCached(p_stNode, p_stNode);
        } else {
            p_stNext = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
            if (bNot)
                p_stParam->uParam.lValue = p_stParam->uParam.lValue == 0;
        }
    }
L_Result:
    if (p_stParam->uParam.lValue != 0) {
        p_stNext++;
    } else {
        if (p_stNext->ucType != AI_C_ucNodeTypeEndTree)
            p_stNext = fn_p_stSkipArgumentCached(p_stIf, p_stNext + 1);
        if (p_stNext->ucDepth == p_stIf->ucDepth && p_stNext->ucType == AI_C_ucNodeTypeKeyWord
            && p_stNext->lParam == AI_C_lKeyWordThen)
            p_stNext++;
    }
    p_stParam->uParam.lValue = 0;
    p_stParam->eType = AI_C_eGetSetTypeProcedure;
    return p_stNext;
}

/* 0x327f0 — « si pas U64 » : bloc sauté quand AI_g_bSkipIfNotU64 est posé
 * EN: "if not U64": block skipped when AI_g_bSkipIfNotU64 is set */
tdstNodeInterpret *fn_p_stIfNotU64(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                   tdstGetSetParam *p_stParam)
{
    (void)hSO;
    if (p_stNode[-1].lParam == AI_C_lKeyWordIfNotU64 && AI_g_bSkipIfNotU64 != 0)
        p_stNode = fn_p_stSkipArgumentCached(p_stNode - 1, p_stNode);
    p_stParam->uParam.lValue = 0;
    p_stParam->eType = AI_C_eGetSetTypeProcedure;
    return p_stNode;
}

/* 0x32900 — « si debug » : bloc sauté quand AI_g_bSkipIfDebug est posé
 * EN: "if debug": block skipped when AI_g_bSkipIfDebug is set */
tdstNodeInterpret *fn_p_stIfDebug(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                  tdstGetSetParam *p_stParam)
{
    (void)hSO;
    if (p_stNode[-1].lParam == AI_C_lKeyWordIfDebug && AI_g_bSkipIfDebug != 0)
        p_stNode = fn_p_stSkipArgumentCached(p_stNode - 1, p_stNode);
    p_stParam->uParam.lValue = 0;
    p_stParam->eType = AI_C_eGetSetTypeProcedure;
    return p_stNode;
}

/* 0x32a10 — « sinon » atteint après un bloc « alors » exécuté : on saute le bloc « sinon »
 * EN: "else" reached after an executed "then" block: the "else" block is skipped */
tdstNodeInterpret *fn_p_stElseKeyWord(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                      tdstGetSetParam *p_stParam)
{
    (void)hSO;
    (void)p_stParam;
    return fn_p_stSkipArgumentCached(p_stNode - 1, p_stNode);
}

/* 0x33180 — acteur principal (objet moteur, ou 0 si le premier personnage principal n'est pas un acteur)
 * EN: main actor (engine object, or 0 if the first main character is not an actor) */
tdstNodeInterpret *fn_p_stMainActorKeyWord(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                           tdstGetSetParam *p_stParam)
{
    void *hMainActor = NULL;

    (void)hSO;
    if (MC_fn_hGetCharacterInMainCharacterNode(MC_fn_hGetFirstMainCharNode())->ulTypeOfLinkedObject == HIE_C_ulActor)
        hMainActor = MC_fn_hGetCharacterInMainCharacterNode(MC_fn_hGetFirstMainCharNode())->hLinkedObject;
    p_stParam->uParam.pValue = hMainActor;
    p_stParam->eType = AI_C_eGetSetTypePerso;
    return p_stNode;
}

/* ---- Mots-clés de valeur nulle : la valeur typée est rendue, on reste sur le nœud suivant le mot-clé ----
 * EN: ---- Null value keywords: the typed value is returned, we stay on the node following the keyword ---- */

/* 0x32b70 — pas de matériau visuel (« NoVMT ») : matériau visuel nul. Nommée à tort NoGraph avant la correction
 * de la table des fonctions (le vrai fn_p_stNoGraphKeyWord est en 0x32c70)
 * EN: no visual material ("NoVMT"): null visual material. Wrongly named NoGraph before the fix of
 * the function table (the real fn_p_stNoGraphKeyWord is at 0x32c70) */
tdstNodeInterpret *fn_p_stNoVMTKeyWord(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    AI_M_vSetNullRefParam(p_stParam);
    p_stParam->eType = AI_C_eGetSetTypeVisualMaterial;
    return p_stNode;
}

/* 0x32bf0 — pas de matériau de jeu (« NoGMT ») : matériau de jeu nul
 * EN: no game material ("NoGMT"): null game material */
tdstNodeInterpret *fn_p_stNoGMTKeyWord(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    AI_M_vSetNullRefParam(p_stParam);
    p_stParam->eType = AI_C_eGetSetTypeGameMaterial;
    return p_stNode;
}

/* 0x32c70 — pas de graphe : graphe nul | EN: no graph: null graph */
tdstNodeInterpret *fn_p_stNoGraphKeyWord(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    AI_M_vSetNullRefParam(p_stParam);
    p_stParam->eType = AI_C_eGetSetTypeGraph;
    return p_stNode;
}

/* 0x32d00 — capacités nulles | EN: no abilities */
tdstNodeInterpret *fn_p_stCapsNullKeyWord(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    p_stParam->uParam.lValue = 0;
    p_stParam->eType = AI_C_eGetSetTypeCapability;
    return p_stNode;
}

/* 0x32d90 — texte vide (identifiant -1) | EN: empty text (identifier -1) */
tdstNodeInterpret *fn_p_stEmptyTextKeyWord(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    p_stParam->uParam.lValue = -1;
    p_stParam->eType = AI_C_eGetSetTypeText;
    return p_stNode;
}

/* 0x32e20 — aucun point de passage | EN: no waypoint */
tdstNodeInterpret *fn_p_stNowhereKeyWord(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    AI_M_vSetNullRefParam(p_stParam);
    p_stParam->eType = AI_C_eGetSetTypeWayPointRef;
    return p_stNode;
}

/* 0x32eb0 — aucun perso | EN: no character */
tdstNodeInterpret *fn_p_stNobodyKeyWord(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    AI_M_vSetNullRefParam(p_stParam);
    p_stParam->eType = AI_C_eGetSetTypePerso;
    return p_stNode;
}

/* 0x32f40 — aucun événement sonore | EN: no sound event */
tdstNodeInterpret *fn_p_stNoSoundEventKeyWord(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    AI_M_vSetNullRefParam(p_stParam);
    p_stParam->eType = AI_C_eGetSetTypeSoundEvent;
    return p_stNode;
}

/* 0x33060 — aucun super-objet | EN: no superobject */
tdstNodeInterpret *fn_p_stNoSuperObjectKeyWord(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    AI_M_vSetNullRefParam(p_stParam);
    p_stParam->eType = AI_C_eGetSetTypeSuperObject;
    return p_stNode;
}

/* 0x330f0 — aucune entrée | EN: no input */
tdstNodeInterpret *fn_p_stNoInputKeyWord(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    AI_M_vSetNullRefParam(p_stParam);
    p_stParam->eType = AI_C_eGetSetTypeButton;
    return p_stNode;
}

/* 0x33300 — aucune action | EN: no action */
tdstNodeInterpret *fn_p_stNoActionKeyWord(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    AI_M_vSetNullRefParam(p_stParam);
    p_stParam->eType = AI_C_eGetSetTypeAction;
    return p_stNode;
}

/* 0x32fd0 — aucun lien de super-objets | EN: no superobject link */
tdstNodeInterpret *fn_p_stNoSOLinksWord(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    AI_M_vSetNullRefParam(p_stParam);
    p_stParam->eType = AI_C_eGetSetTypeSOLinks;
    return p_stNode;
}

/* 0x33260 — le perso lui-même (objet moteur, ou 0 si le super-objet n'est pas un acteur)
 * EN: the character itself (engine object, or 0 if the superobject is not an actor) */
tdstNodeInterpret *fn_p_stMeKeyWord(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam)
{
    p_stParam->uParam.pValue = hSO->ulTypeOfLinkedObject == HIE_C_ulActor ? hSO->hLinkedObject : NULL;
    p_stParam->eType = AI_C_eGetSetTypePerso;
    return p_stNode;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
extern char r3n_fn_p_stBeginWhileKeyWord[] __asm__(R3_ASM_NAME("fn_p_stBeginWhileKeyWord"));
extern char r3n_fn_p_stCapsNullKeyWord[] __asm__(R3_ASM_NAME("fn_p_stCapsNullKeyWord"));
extern char r3n_fn_p_stElseKeyWord[] __asm__(R3_ASM_NAME("fn_p_stElseKeyWord"));
extern char r3n_fn_p_stEmptyTextKeyWord[] __asm__(R3_ASM_NAME("fn_p_stEmptyTextKeyWord"));
extern char r3n_fn_p_stEndWhileKeyWord[] __asm__(R3_ASM_NAME("fn_p_stEndWhileKeyWord"));
extern char r3n_fn_p_stEngineGotoKeyWord[] __asm__(R3_ASM_NAME("fn_p_stEngineGotoKeyWord"));
extern char r3n_fn_p_stIfDebug[] __asm__(R3_ASM_NAME("fn_p_stIfDebug"));
extern char r3n_fn_p_stIfKeyWord[] __asm__(R3_ASM_NAME("fn_p_stIfKeyWord"));
extern char r3n_fn_p_stIfNotU64[] __asm__(R3_ASM_NAME("fn_p_stIfNotU64"));
extern char r3n_fn_p_stMainActorKeyWord[] __asm__(R3_ASM_NAME("fn_p_stMainActorKeyWord"));
extern char r3n_fn_p_stMeKeyWord[] __asm__(R3_ASM_NAME("fn_p_stMeKeyWord"));
extern char r3n_fn_p_stNoActionKeyWord[] __asm__(R3_ASM_NAME("fn_p_stNoActionKeyWord"));
extern char r3n_fn_p_stNoGMTKeyWord[] __asm__(R3_ASM_NAME("fn_p_stNoGMTKeyWord"));
extern char r3n_fn_p_stNoGraphKeyWord[] __asm__(R3_ASM_NAME("fn_p_stNoGraphKeyWord"));
extern char r3n_fn_p_stNoInputKeyWord[] __asm__(R3_ASM_NAME("fn_p_stNoInputKeyWord"));
extern char r3n_fn_p_stNoSOLinksWord[] __asm__(R3_ASM_NAME("fn_p_stNoSOLinksWord"));
extern char r3n_fn_p_stNoSoundEventKeyWord[] __asm__(R3_ASM_NAME("fn_p_stNoSoundEventKeyWord"));
extern char r3n_fn_p_stNoSuperObjectKeyWord[] __asm__(R3_ASM_NAME("fn_p_stNoSuperObjectKeyWord"));
extern char r3n_fn_p_stNoVMTKeyWord[] __asm__(R3_ASM_NAME("fn_p_stNoVMTKeyWord"));
extern char r3n_fn_p_stNobodyKeyWord[] __asm__(R3_ASM_NAME("fn_p_stNobodyKeyWord"));
extern char r3n_fn_p_stNowhereKeyWord[] __asm__(R3_ASM_NAME("fn_p_stNowhereKeyWord"));
extern char r3n_fn_p_stWhileKeyWord[] __asm__(R3_ASM_NAME("fn_p_stWhileKeyWord"));
void *AI_g_a_fnKeyWordTable[37] = {(void *)r3n_fn_p_stIfKeyWord, (void *)r3n_fn_p_stIfKeyWord, (void *)r3n_fn_p_stIfKeyWord, (void *)r3n_fn_p_stIfKeyWord, (void *)r3n_fn_p_stIfKeyWord, (void *)r3n_fn_p_stIfKeyWord, (void *)r3n_fn_p_stIfKeyWord, (void *)r3n_fn_p_stIfKeyWord, (void *)r3n_fn_p_stIfKeyWord, (void *)r3n_fn_p_stIfKeyWord, (void *)r3n_fn_p_stIfKeyWord, (void *)r3n_fn_p_stIfKeyWord, (void *)r3n_fn_p_stIfKeyWord, (void *)r3n_fn_p_stIfKeyWord, (void *)r3n_fn_p_stIfDebug, (void *)r3n_fn_p_stIfNotU64, (void *)r3n_fn_p_stBeginWhileKeyWord /* fn_p_stThenKeyWord : même code */, (void *)r3n_fn_p_stElseKeyWord, (void *)r3n_fn_p_stEngineGotoKeyWord, (void *)r3n_fn_p_stMeKeyWord, (void *)r3n_fn_p_stMainActorKeyWord, (void *)r3n_fn_p_stNobodyKeyWord, (void *)r3n_fn_p_stNoInputKeyWord, (void *)r3n_fn_p_stNoSoundEventKeyWord, (void *)r3n_fn_p_stNoSoundEventKeyWord, (void *)r3n_fn_p_stNoSuperObjectKeyWord, (void *)r3n_fn_p_stNowhereKeyWord, (void *)r3n_fn_p_stNoSOLinksWord, (void *)r3n_fn_p_stEmptyTextKeyWord, (void *)r3n_fn_p_stCapsNullKeyWord, (void *)r3n_fn_p_stNoGraphKeyWord, (void *)r3n_fn_p_stNoActionKeyWord, (void *)r3n_fn_p_stNoGMTKeyWord, (void *)r3n_fn_p_stNoVMTKeyWord, (void *)r3n_fn_p_stWhileKeyWord, (void *)r3n_fn_p_stBeginWhileKeyWord, (void *)r3n_fn_p_stEndWhileKeyWord};   /* données+0xb588 */
AI_tdstWhileLoop AI_g_a_stWhileStack[50];   /* données+0x16b5f0 */
ubiS8 AI_g_bSkipIfDebug = 1;   /* données+0xb61c */
ubiS8 AI_g_bSkipIfNotU64;   /* données+0x16b84c */
ubiS32 AI_g_lWhileDepth;   /* données+0x16b848 */
ubiU8 AI_g_ucIfFrameCounter;   /* données+0x255bac */
#endif /* R3_NATIVE */
