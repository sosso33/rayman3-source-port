/*
 * morph_list_v7.c — liste de morphing d'un personnage (tdstMorphList, src/gam/gam_object.h) : maillons triés par
 * canal croissant, chacun associant un canal à une tâche de morphing (src/mor).
 * EN: morph_list_v7.c — morphing list of a character (tdstMorphList, src/gam/gam_object.h): links sorted by
 * increasing channel, each associating a channel with a morphing task (src/mor).
 */
#include "ai_engine.h"

#define C_ucMorphListBlock 1                  /* bloc de mémoire HMU des maillons | EN: HMU memory block of the links */

/* Détache un maillon de sa liste (recopie en ligne de la macro LST2 dans l'original)
 * EN: Detaches a link from its list (inline copy of the LST2 macro in the original) */
static void fn_vMorphElementIsolate(tdstMorphElement *hElement)
{
    if (hElement->hNextBrother != NULL)
        hElement->hNextBrother->hPrevBrother = hElement->hPrevBrother;
    if (hElement->hPrevBrother != NULL)
        hElement->hPrevBrother->hNextBrother = hElement->hNextBrother;
    if (hElement->hFather != NULL) {
        hElement->hFather->lNumberOfElements--;
        if (hElement->hFather->hFirstElement == hElement)
            hElement->hFather->hFirstElement = hElement->hNextBrother;
        if (hElement->hFather->hLastElement == hElement)
            hElement->hFather->hLastElement = hElement->hPrevBrother;
    }
}

/* Nouveau maillon (canal, tâche), détaché | EN: New link (channel, task), detached */
static tdstMorphElement *fn_hNewMorphElement(ubiU16 uwChannel, ubiS16 wIndex)
{
    tdstMorphElement *hNew = (tdstMorphElement *)HMU_fn_p_vMalloc(sizeof(tdstMorphElement), C_ucMorphListBlock);

    hNew->hNextBrother = NULL;
    hNew->hPrevBrother = NULL;
    hNew->hFather = NULL;
    hNew->uwChannel = uwChannel;
    hNew->wIndex = wIndex;
    fn_vMorphElementIsolate(hNew);
    hNew->hPrevBrother = NULL;
    hNew->hFather = NULL;
    return hNew;
}

/* 0x1a8660 — retire et libère le maillon du canal uwChannel (s'il existe et que la liste n'est pas vide)
 * EN: removes and frees the link of channel uwChannel (if it exists and the list is not empty) */
void fn_vRemoveChannelFromMorphList(tdstMorphList *hList, ubiU16 uwChannel)
{
    tdstMorphElement *hElement;
    tdstMorphElement *hNext;

    if (hList == NULL)
        return;
    hElement = hList->hFirstElement;
    hNext = hElement != NULL ? hElement->hNextBrother : NULL;
    while (hElement != NULL) {
        if (hElement->uwChannel == uwChannel) {
            void *p_vBlock;

            if (hList->lNumberOfElements == 0)
                return;
            fn_vMorphElementIsolate(hElement);
            hElement->hNextBrother = NULL;
            hElement->hPrevBrother = NULL;
            hElement->hFather = NULL;
            p_vBlock = hElement;
            HMU_fn_vFree(&p_vBlock, C_ucMorphListBlock);
            return;
        }
        hElement = hNext;
        hNext = hNext != NULL ? hNext->hNextBrother : NULL;
    }
}

/* 0x1a87e0 — associe la tâche wIndex au canal uwChannel : maillon existant mis à jour, sinon nouveau maillon
 * inséré à sa place (ordre croissant des canaux)
 * EN: associates task wIndex with channel uwChannel: existing link updated, otherwise new link
 * inserted in its place (increasing channel order) */
void fn_vPutMorphElementInChannel(tdstMorphList *hList, ubiU16 uwChannel, ubiS16 wIndex)
{
    tdstMorphElement *hElement;
    tdstMorphElement *hNew;

    if (hList == NULL)
        return;
    for (hElement = hList->hFirstElement; hElement != NULL; hElement = hElement->hNextBrother) {
        if (hElement->uwChannel == uwChannel) {
            hElement->wIndex = wIndex;
            break;
        }
        if (hElement->uwChannel > uwChannel)
            break;
    }

    if (hElement == NULL) {
        /* en queue | EN: at the tail */
        hNew = fn_hNewMorphElement(uwChannel, wIndex);
        hNew->hNextBrother = NULL;
        hNew->hPrevBrother = hList->hLastElement;
        hNew->hFather = hList;
        if (hList->hFirstElement == NULL)
            hList->hFirstElement = hNew;
        else
            hList->hLastElement->hNextBrother = hNew;
        hList->hLastElement = hNew;
        hList->lNumberOfElements++;
        return;
    }
    if (hElement->uwChannel == uwChannel)
        return;

    /* avant hElement (macro LST2 d'insertion avant un maillon, tests de l'original compris)
     * EN: before hElement (LST2 macro for insertion before a link, including the original's tests) */
    hNew = fn_hNewMorphElement(uwChannel, wIndex);
    hNew->hNextBrother = hElement;
    hNew->hPrevBrother = hElement->hPrevBrother;
    if (hElement->hPrevBrother != NULL) {
        hElement->hPrevBrother->hNextBrother = hNew;
        hNew->hFather = hElement->hPrevBrother->hFather;
    } else {
        hElement->hFather->hFirstElement = hNew;
    }
    if (hElement != NULL) {
        hElement->hPrevBrother = hNew;
        hNew->hFather = hElement->hFather;
    } else {
        hElement->hPrevBrother->hFather->hLastElement = hNew;
    }
    hNew->hFather->lNumberOfElements++;
}
