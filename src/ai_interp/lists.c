/*
 * lists.c — listes de persos de l'IA (tdstList) : recherche, ajout, suppression, opérations ensemblistes, tris,
 * remplissage par les zones de contact. Globales : src/ai_interp/globals.tsv.
 * EN: lists.c — AI character lists (tdstList): search, add, remove, set operations, sorts, filling from contact
 * zones. Globals: src/ai_interp/globals.tsv.
 */
#include "ai_interp.h"

extern HIE_tdstSuperObject *AI_g_a_hPersoBuffer[];
extern ubiU8 AI_g_ucErmModuleId;

void fn_vGetAllCharactersInContactWithThisZde(HIE_tdstSuperObject *hSO, ubiU8 ucZdeType, ubiU8 ucZdeId,
                                              HIE_tdstSuperObject **d_hResult, ubiU16 *p_uwNbResult,
                                              ubiU16 uwOtherType);
void fn_vGetAllObjectsInZdd(HIE_tdstSuperObject *hSO, ubiU8 ucZddType, ubiU8 ucZddId,
                            HIE_tdstSuperObject **d_hResult, ubiU16 *p_uwNbResult);
void fn_vThisTypeVsThisType(HIE_tdstSuperObject *hSO, ubiU16 uwType1, ubiU16 uwType2,
                            HIE_tdstSuperObject **d_hResult, ubiU16 *p_uwNbResult);

/* Ajout en fin de liste (code de fn_vPutInList recopié en ligne partout par le compilateur d'origine)
 * EN: Append at the end of a list (code of fn_vPutInList copied inline everywhere by the original compiler) */
static void fn_vPushInList(tdstList *p_stList, HIE_tdstSuperObject *hPerso)
{
    AI_M_Materialize(hPerso);                /* lu même si la liste est pleine | EN: read even if the list is full */
    if (p_stList->ucNbElements < p_stList->ucMaxElements)
        p_stList->d_hElements[p_stList->ucNbElements++] = hPerso;
    else
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmListFull, NULL);
}

/* 0x78910 — signale une erreur de l'IA au gestionnaire d'erreurs | EN: reports an AI error to the error manager */
void fn_vOnAIErm_M_UpdateLastError(ubiU16 uwErrorNumber, char *szMessage)
{
    Erm_fn_v_UpdateLastError(AI_C_uwErmModuleAI, AI_g_ucErmModuleId, 0, uwErrorNumber, -1, 255, 255, szMessage);
}

/* 0x785f0 — ajoute le perso en fin de liste (erreur si la liste est pleine)
 * EN: adds the character at the end of the list (error if the list is full) */
void fn_vPutInList(tdstList *p_stList, HIE_tdstSuperObject *hPerso)
{
    fn_vPushInList(p_stList, hPerso);
}

/* 0x772b0 — perso à la position donnée (AI_C_ucLastPositionInList : le dernier), NULL hors de la liste
 * EN: character at the given position (AI_C_ucLastPositionInList: the last), NULL outside the list */
HIE_tdstSuperObject *fn_p_stGetPersoInList(tdstList *p_stList, ubiU8 ucPosition)
{
    ubiU8 ucNb = p_stList->ucNbElements;

    if (ucNb == 0)
        return NULL;
    if (!(ucPosition < ucNb) && ucPosition != AI_C_ucLastPositionInList)
        return NULL;
    if (ucPosition == AI_C_ucLastPositionInList)
        return p_stList->d_hElements[ucNb - 1];
    return p_stList->d_hElements[ucPosition];
}

/* 0x78360 — le perso est-il dans la liste ? | EN: is the character in the list? */
ubiS8 fn_bFindPersoInList(tdstList *p_stList, HIE_tdstSuperObject *hPerso)
{
    ubiU8 ucNb = p_stList->ucNbElements;
    ubiU8 i;

    if (ucNb == 0)
        return 0;
    for (i = 0; i < ucNb; i++)
        if (p_stList->d_hElements[i] == hPerso)
            break;
    return i < ucNb;
}

/* 0x782b0 — un perso de la liste a-t-il ce modèle d'IA ? | EN: does a character of the list have this AI model? */
ubiS8 fn_bFindModelInList(tdstList *p_stList, AI_tdstAIModel *p_stModel)
{
    ubiU8 ucNb = p_stList->ucNbElements;
    ubiU8 i;

    if (ucNb == 0)
        return 0;
    for (i = 0; i < ucNb; i++)
        if (AI_M_p_stMind(p_stList->d_hElements[i])->p_stAIModel == p_stModel)
            break;
    return i < ucNb;
}

/* 0x78200 — un perso de la liste est-il de cette famille ? | EN: is a character of the list of this family? */
ubiS8 fn_bFindFamilyInList(tdstList *p_stList, tdstFamilyList *hFamily)
{
    ubiU8 ucNb = p_stList->ucNbElements;
    ubiU8 i;

    if (ucNb == 0)
        return 0;
    for (i = 0; i < ucNb; i++)
        if (M_hEngineObject(p_stList->d_hElements[i])->h_3dData->h_Family == hFamily)
            break;
    return i < ucNb;
}

/* 0x77350 — au moins un perso en contact avec cette zone de détection ?
 * EN: at least one character in contact with this detection zone? */
ubiU8 fn_ucAtLeastOnePersoInZde(HIE_tdstSuperObject *hSO, ubiU8 ucZdeType, ubiS16 wZdeId, ubiU16 uwOtherType)
{
    ubiU16 uwNb = 1;                         /* on n'en demande qu'un | EN: only one is requested */

    fn_vGetAllCharactersInContactWithThisZde(hSO, ucZdeType, (ubiU8)wZdeId, AI_g_a_hPersoBuffer, &uwNb,
                                             uwOtherType);
    return uwNb != 0;
}

/* 0x773f0 — au moins un objet dans cette zone de détection de décor ?
 * EN: at least one object in this scenery detection zone? */
ubiU8 fn_ucAtLeastOnePersoInZdd(HIE_tdstSuperObject *hSO, ubiU8 ucZddType, ubiS16 wZddId)
{
    ubiU16 uwNb = 1;

    fn_vGetAllObjectsInZdd(hSO, ucZddType, (ubiU8)wZddId, AI_g_a_hPersoBuffer, &uwNb);
    return uwNb != 0;
}

/* Recopie dans la liste (vidée d'abord) les persos trouvés dans AI_g_a_hPersoBuffer
 * EN: Copies into the list (emptied first) the characters found in AI_g_a_hPersoBuffer */
static void fn_vFillListFromBuffer(tdstList *p_stList, ubiU16 uwNb)
{
    ubiU16 i;

    for (i = 0; i < uwNb; i++)
        fn_vPushInList(p_stList, AI_g_a_hPersoBuffer[i]);
}

/* 0x77480 — la liste reçoit les persos dont la zone du type uwType1 touche une zone du type uwType2
 * EN: the list receives the characters whose zone of type uwType1 touches a zone of type uwType2 */
void fn_vAffectTypeZdeWithTypeZdeInList(tdstList *p_stList, HIE_tdstSuperObject *hSO, ubiU16 uwType1,
                                        ubiU16 uwType2)
{
    ubiU16 uwNb;

    p_stList->ucNbElements = 0;
    uwNb = p_stList->ucMaxElements;
    fn_vThisTypeVsThisType(hSO, uwType1, uwType2, AI_g_a_hPersoBuffer, &uwNb);
    fn_vFillListFromBuffer(p_stList, uwNb);
}

/* 0x776c0 — la liste reçoit les objets dans la zone de détection de décor
 * EN: the list receives the objects in the scenery detection zone */
void fn_vAffectZddInList(tdstList *p_stList, HIE_tdstSuperObject *hSO, ubiU8 ucZddType, ubiS16 wZddId)
{
    ubiU16 uwNb;

    p_stList->ucNbElements = 0;
    uwNb = p_stList->ucMaxElements;
    fn_vGetAllObjectsInZdd(hSO, ucZddType, (ubiU8)wZddId, AI_g_a_hPersoBuffer, &uwNb);
    fn_vFillListFromBuffer(p_stList, uwNb);
}

/* 0x775a0 — la liste reçoit les persos en contact avec la zone de détection
 * EN: the list receives the characters in contact with the detection zone */
void fn_vAffectZdeInList(tdstList *p_stList, HIE_tdstSuperObject *hSO, ubiU8 ucZdeType, ubiS16 wZdeId,
                         ubiU16 uwOtherType)
{
    ubiU16 uwNb;

    p_stList->ucNbElements = 0;
    uwNb = p_stList->ucMaxElements;
    fn_vGetAllCharactersInContactWithThisZde(hSO, ucZdeType, (ubiU8)wZdeId, AI_g_a_hPersoBuffer, &uwNb,
                                             uwOtherType);
    fn_vFillListFromBuffer(p_stList, uwNb);
}

/* Position de hPerso parmi les ucNb premiers éléments, ou ucNb (comme l'original, l'élément à la position
 * trouvée est relu ensuite, même à ucNb : voir les appelants)
 * EN: Position of hPerso among the first ucNb elements, or ucNb (like the original, the element at the found
 * position is re-read afterwards, even at ucNb: see the callers) */
static ubiU8 fn_ucSearchInList(tdstList *p_stList, ubiU8 ucNb, HIE_tdstSuperObject *hPerso)
{
    ubiU8 i;

    for (i = 0; i < ucNb; i++)
        if (p_stList->d_hElements[i] == hPerso)
            break;
    return i;
}

/* 0x777d0 — ajoute à la première liste les persos de la seconde qu'elle n'a pas encore
 * EN: adds to the first list the characters of the second that it does not have yet */
void fn_vAddList(tdstList *p_stDst, tdstList *p_stSrc)
{
    ubiU8 ucNbInit = p_stDst->ucNbElements;  /* seuls les éléments d'origine sont comparés
                                              * EN: only the original elements are compared */
    ubiU8 i, j;

    for (i = 0; i < p_stSrc->ucNbElements; i++) {
        HIE_tdstSuperObject *hPerso = p_stSrc->d_hElements[i];
        j = fn_ucSearchInList(p_stDst, ucNbInit, hPerso);
        if (p_stDst->d_hElements[j] != hPerso)
            fn_vPushInList(p_stDst, hPerso);
    }
}

/* 0x77b40 — p_stDst reçoit A puis les persos de B absents de A
 * EN: p_stDst receives A then the characters of B missing from A */
void fn_vUnionList(tdstList *p_stDst, tdstList *p_stA, tdstList *p_stB)
{
    ubiU8 i, j;

    for (i = 0; i < p_stA->ucNbElements; i++)
        fn_vPushInList(p_stDst, p_stA->d_hElements[i]);
    for (i = 0; i < p_stB->ucNbElements; i++) {
        HIE_tdstSuperObject *hPerso = p_stB->d_hElements[i];
        j = fn_ucSearchInList(p_stA, p_stA->ucNbElements, hPerso);
        if (p_stA->d_hElements[j] != hPerso)
            fn_vPushInList(p_stDst, hPerso);
    }
}

/* 0x77a20 — p_stDst reçoit les persos de A présents dans B | EN: p_stDst receives the characters of A present in B */
void fn_vInterList(tdstList *p_stDst, tdstList *p_stA, tdstList *p_stB)
{
    ubiU8 i, j;

    for (i = 0; i < p_stA->ucNbElements; i++) {
        HIE_tdstSuperObject *hPerso = p_stA->d_hElements[i];
        ubiU8 ucNbB = p_stB->ucNbElements;
        AI_M_Materialize(hPerso);            /* lu même si B est vide | EN: read even if B is empty */
        for (j = 0; j < ucNbB; j++) {
            if (p_stB->d_hElements[j] == hPerso) {
                fn_vPushInList(p_stDst, hPerso);
                break;
            }
        }
    }
}

/* 0x778f0 — p_stDst reçoit les persos de A absents de B | EN: p_stDst receives the characters of A missing from B */
void fn_vDiffList(tdstList *p_stDst, tdstList *p_stA, tdstList *p_stB)
{
    ubiU8 i, j;

    for (i = 0; i < p_stA->ucNbElements; i++) {
        HIE_tdstSuperObject *hPerso = p_stA->d_hElements[i];
        j = fn_ucSearchInList(p_stB, p_stB->ucNbElements, hPerso);
        if (p_stB->d_hElements[j] != hPerso)
            fn_vPushInList(p_stDst, hPerso);
    }
}

/* 0x78410 — insère le perso à la position donnée (au plus juste après le dernier)
 * EN: inserts the character at the given position (at most just after the last) */
void fn_vInsertPersoAtPositionInList(tdstList *p_stList, HIE_tdstSuperObject *hPerso, ubiU8 ucPosition)
{
    ubiU8 ucNb = p_stList->ucNbElements;
    ubiU8 i;

    if (ucNb + 1 <= (ubiS32)ucPosition)
        ucPosition = (ubiU8)(ucNb + 1);
    if (!(ucNb < p_stList->ucMaxElements)) {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmListFull, NULL);
        return;
    }
    for (i = ucNb; i > ucPosition; i--)
        p_stList->d_hElements[i] = p_stList->d_hElements[i - 1];
    p_stList->d_hElements[ucPosition] = hPerso;
    p_stList->ucNbElements++;
}

/* Retire l'élément ucPosition en décalant les suivants
 * EN: Removes element ucPosition by shifting the following ones */
static void fn_vRemoveAtPosition(tdstList *p_stList, ubiU8 ucPosition)
{
    ubiU8 i;

    for (i = ucPosition; (ubiS32)i <= p_stList->ucNbElements - 2; i++)
        p_stList->d_hElements[i] = p_stList->d_hElements[i + 1];
    p_stList->ucNbElements--;
}

/* 0x78010 — retire le perso à la position donnée (AI_C_ucLastPositionInList : le dernier)
 * EN: removes the character at the given position (AI_C_ucLastPositionInList: the last) */
void fn_vDeletePersoAtPositionInList(tdstList *p_stList, ubiU8 ucPosition)
{
    if (ucPosition == AI_C_ucLastPositionInList)
        ucPosition = (ubiU8)(p_stList->ucNbElements - 1);
    if ((ubiS32)ucPosition > p_stList->ucNbElements - 1) {
        Erm_fn_v_UpdateLastError(AI_C_uwErmModuleAI, AI_g_ucErmModuleId, 0, AI_C_uwErmBadListPosition, -1, 255,
                                 255, NULL);
        return;
    }
    fn_vRemoveAtPosition(p_stList, ucPosition);
}

/* 0x78110 — retire le perso de la liste ; rend 1 s'il y était
 * EN: removes the character from the list; returns 1 if it was there */
ubiS8 fn_bFindPersoAndDeleteInList(tdstList *p_stList, HIE_tdstSuperObject *hPerso)
{
    ubiU8 i = fn_ucSearchInList(p_stList, p_stList->ucNbElements, hPerso);

    if (p_stList->d_hElements[i] != hPerso)
        return 0;
    fn_vRemoveAtPosition(p_stList, i);
    return 1;
}

#define AI_C_xSortMinValue (-3.4028220466166163e+38f) /* 0xff7ffff8 */
#define AI_C_xSortMaxValue 3.4028220466166163e+38f    /* 0x7f7ffff8 */

/* 0x76ec0 — trie la liste selon la valeur de l'expression p_stNode évaluée pour chaque perso (croissant si
 * cIncreasing est non nul), puis la tronque à ucMaxNb éléments. Tri par sélection fidèle à l'original : l'extrême
 * courant n'est pas remis à zéro d'un passage à l'autre, et la valeur à la place choisie est écrasée au lieu
 * d'être échangée. Rend le nœud qui suit l'expression.
 * EN: sorts the list according to the value of expression p_stNode evaluated for each character (ascending if
 * cIncreasing is non-zero), then truncates it to ucMaxNb elements. Selection sort faithful to the original:
 * the current extreme is not reset from one pass to the next, and the value at the chosen place is
 * overwritten instead of being swapped. Returns the node that follows the expression. */
tdstNodeInterpret *fn_p_stListSort(tdstList *p_stList, ubiU8 ucMaxNb, char cIncreasing, tdstNodeInterpret *p_stNode)
{
    tdstNodeInterpret *p_stNext = p_stNode;
    HIE_tdstSuperObject **p_hPerso = p_stList->d_hElements;
    MTH_tdxReal *d_xValue = HMU_fn_p_vMalloc(p_stList->ucNbElements, 1); /* (taille en octets : sic)
                                                                          * EN: (size in bytes: sic) */
    MTH_tdxReal *p_xValue = d_xValue;
    MTH_tdxReal xBest;
    tdstGetSetParam stParam;
    ubiU8 ucNb, i, j, ucBest = 0;

    for (; p_hPerso < p_stList->d_hElements + p_stList->ucNbElements; p_hPerso++, p_xValue++) {
        p_stNext = fn_p_stEvalTree(*p_hPerso, p_stNode, &stParam);
        if (stParam.eType == AI_C_eGetSetTypeReal)
            *p_xValue = stParam.uParam.xValue;
        else
            *p_xValue = (MTH_tdxReal)stParam.uParam.lValue;
    }

    xBest = cIncreasing != 0 ? AI_C_xSortMaxValue : AI_C_xSortMinValue;
    for (i = 0;; i++) {
        ucNb = p_stList->ucNbElements;
        if (!((ubiS32)i < ucNb - 1) || !(i < ucMaxNb))
            break;
        for (j = i; j < ucNb; j++) {
            if (cIncreasing != 0 ? d_xValue[j] < xBest : d_xValue[j] > xBest) {
                xBest = d_xValue[j];
                ucBest = j;
            }
        }
        d_xValue[ucBest] = d_xValue[i];
        {
            HIE_tdstSuperObject *hTmp = p_stList->d_hElements[ucBest];
            p_stList->d_hElements[ucBest] = p_stList->d_hElements[i];
            p_stList->d_hElements[i] = hTmp;
        }
    }
    if (ucNb > ucMaxNb)
        ucNb = ucMaxNb;
    p_stList->ucNbElements = ucNb;
    HMU_fn_vFree((void **)&d_xValue, 1);
    return p_stNext;
}

/* 0x77eb0 — ne garde dans la liste que les persos de la famille donnée
 * EN: keeps in the list only the characters of the given family */
void fn_vSortListByFamily(tdstList *p_stList, tdstFamilyList *hFamily)
{
    HIE_tdstSuperObject **d_hKept = HMU_fn_p_vMalloc(p_stList->ucNbElements, 1); /* (taille en octets : sic)
                                                                                  * EN: (size in bytes: sic) */
    ubiU8 ucNbKept = 0, i;

    for (i = 0; i < p_stList->ucNbElements; i++) {
        HIE_tdstSuperObject *hPerso = p_stList->d_hElements[i];
        if (M_hEngineObject(hPerso)->h_3dData->h_Family == hFamily)
            d_hKept[ucNbKept++] = hPerso;
    }
    p_stList->ucNbElements = 0;
    for (i = 0; i < ucNbKept; i++)
        fn_vPushInList(p_stList, d_hKept[i]);
    HMU_fn_vFree((void **)&d_hKept, 1);
}

/* 0x77cd0 — ne garde dans la liste que les persos (dotés d'un cerveau) du modèle d'IA donné
 * EN: keeps in the list only the characters (with a brain) of the given AI model */
void fn_vSortListByModel(tdstList *p_stList, AI_tdstAIModel *p_stModel)
{
    HIE_tdstSuperObject **d_hKept = HMU_fn_p_vMalloc(p_stList->ucNbElements, 1); /* (taille en octets : sic)
                                                                                  * EN: (size in bytes: sic) */
    HIE_tdstSuperObject *hPerso;
    ubiU8 ucNbKept = 0, i, ucPos = 0;

    for (hPerso = fn_p_stGetPersoInList(p_stList, 0); hPerso != NULL;
         hPerso = fn_p_stGetPersoInList(p_stList, ++ucPos)) {
        tdstBrain *p_stBrain = M_hEngineObject(hPerso)->h_Brain;
        if (p_stBrain != NULL && p_stBrain->p_stMind->p_stAIModel == p_stModel)
            d_hKept[ucNbKept++] = hPerso;
    }
    p_stList->ucNbElements = 0;
    for (i = 0; i < ucNbKept; i++)
        fn_vPushInList(p_stList, d_hKept[i]);
    HMU_fn_vFree((void **)&d_hKept, 1);
}

/* 0x77130 — filtre la liste : garde les persos pour lesquels le nœud p_stNode (évalué pour chacun) ne vaut pas
 * cValue. Fidèle à l'original : la liste de travail n'a que son nombre d'éléments initialisé ; sa capacité et
 * son tableau sont ce qui se trouve dans la pile (garder un perso est donc une erreur « liste pleine » quand la
 * capacité lue vaut 0), et elle est recopiée sur la liste (nombre × 4 + 8 octets). Rend le nœud suivant la
 * dernière évaluation.
 *
 * EN: filters the list: keeps the characters for which node p_stNode (evaluated for each) is not cValue.
 * Faithful to the original: the work list only has its number of elements initialized; its capacity and its
 * array are whatever is on the stack (keeping a character is therefore a "list full" error when the capacity
 * read is 0), and it is copied over the list (number × 4 + 8 bytes). Returns the node following the last
 * evaluation. */
tdstNodeInterpret *fn_p_stListSelect(tdstList *p_stList, char cValue, tdstNodeInterpret *p_stNode)
{
    tdstNodeInterpret *p_stCondition = p_stNode;
    HIE_tdstSuperObject **p_hElement = p_stList->d_hElements;
    tdstGetSetParam stParam;
    tdstList stKept;

    stKept.ucNbElements = 0;
    __asm__ volatile("" : : "r"(&stKept) : "memory");    /* le reste de stKept : contenu de la pile
                                                          * EN: the rest of stKept: stack content */
    for (; p_hElement < p_stList->d_hElements + p_stList->ucNbElements; p_hElement++) {
        p_stNode = fn_p_stEvalTree(*p_hElement, p_stCondition, &stParam);
        if ((char)stParam.uParam.lValue == cValue)
            continue;
        if (stKept.ucNbElements < stKept.ucMaxElements)
            stKept.d_hElements[stKept.ucNbElements++] = *p_hElement;
        else
            fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmListFull, NULL);
    }
    /* (n × 4 + 8 sur la cible d'origine ; en natif, taille des pointeurs et de tdstList, pour recopier au moins
     * toute la liste)
     * EN: (n × 4 + 8 on the original target; in native, size of the pointers and of tdstList, to copy at least the
     * whole list) */
    AI_M_vCopyBySize(p_stList, &stKept,
                     (ubiS32)(stKept.ucNbElements * sizeof(HIE_tdstSuperObject *) + sizeof(tdstList)));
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
HIE_tdstSuperObject *AI_g_a_hPersoBuffer[256];   /* données+0x16fd08 */
#endif /* R3_NATIVE */
