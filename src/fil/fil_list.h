/*
 * fil_list.h — module FIL : corps des fonctions de liste de fichiers, partagés par FIL et SAV2.
 * Le banc différentiel relie tout appel non défini dans un objet à l'original, même si un autre objet du lot
 * le définit (symbole en double) : SAV2 utilise donc ces corps en ligne au lieu d'appeler les fonctions FIL.
 *
 * EN: fil_list.h — FIL module: bodies of the file list functions, shared by FIL and SAV2.
 * The differential test bench links any call not defined in an object to the original, even if another object
 * of the batch defines it (duplicate symbol): SAV2 therefore uses these inline bodies instead of calling the
 * FIL functions.
 */
#ifndef R3_FIL_LIST_H
#define R3_FIL_LIST_H

#include "fil.h"

#define FIL_C_ucListMemoryChannel 1     /* canal mémoire de HMU (supposé) | EN: HMU memory channel (assumed) */

static inline ubiU32 FIL_M_ulGetNumberOfFiles(FIL_tdstFileNameList_ *p_stList)
{
    return p_stList->ulNumberOfFiles;
}

/* retire un élément de sa liste et le libère (nom compris)
 * EN: removes an element from its list and frees it (name included) */
static inline void FIL_M_vDestroyOnElementInFileNameList(FIL_tdstFileNameListElement_ *p_stElement)
{
    FIL_tdstFileNameList_ *p_stList;

    if (p_stElement->p_stNext != NULL)
        p_stElement->p_stNext->p_stPrev = p_stElement->p_stPrev;
    if (p_stElement->p_stPrev != NULL)
        p_stElement->p_stPrev->p_stNext = p_stElement->p_stNext;
    p_stList = p_stElement->p_stFather;
    if (p_stList != NULL) {
        p_stList->ulNumberOfFiles--;
        if (p_stElement->p_stFather->p_stFirst == p_stElement)
            p_stElement->p_stFather->p_stFirst = p_stElement->p_stNext;
        if (p_stElement->p_stFather->p_stLast == p_stElement)
            p_stElement->p_stFather->p_stLast = p_stElement->p_stPrev;
    }
    p_stElement->p_stNext = NULL;
    p_stElement->p_stPrev = NULL;
    p_stElement->p_stFather = NULL;
    HMU_fn_vFree((void **)&p_stElement->p_szFileName, FIL_C_ucListMemoryChannel);
    HMU_fn_vFree((void **)&p_stElement, FIL_C_ucListMemoryChannel);
}

/* détruit la liste et tous ses éléments | EN: destroys the list and all its elements */
static inline void FIL_M_vDestroySearchedFile(FIL_tdstFileNameList_ *p_stList)
{
    FIL_tdstFileNameListElement_ *p_stElement = p_stList->p_stFirst;
    FIL_tdstFileNameListElement_ *p_stNext = p_stElement != NULL ? p_stElement->p_stNext : NULL;

    while (p_stElement != NULL) {
        FIL_M_vDestroyOnElementInFileNameList(p_stElement);
        p_stElement = p_stNext;
        p_stNext = p_stNext != NULL ? p_stNext->p_stNext : NULL;
    }
    HMU_fn_vFree((void **)&p_stList, FIL_C_ucListMemoryChannel);
}

#endif
