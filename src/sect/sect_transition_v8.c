/*
 * sect_transition_v8.c — vague 8 : vidage du secteur de transition (changement de niveau avec mémoire de
 * transition) : les personnages qui ne sont pas dans la partie fixe sont désactivés et retirés de la liste.
 * Globales : SND_g_lObjectTypeVoice (src/cine/globals.tsv).
 *
 * EN: sect_transition_v8.c — wave 8: emptying the transition sector (level change with transition memory): the
 * characters that are not in the fix part are deactivated and removed from the list.
 * Globals: SND_g_lObjectTypeVoice (src/cine/globals.tsv).
 */
#include "sect.h"
#include "../platform/r3_port.h"
#include <stdint.h>
#include "../gam/gam_object.h"

extern ubiS32 SND_g_lObjectTypeVoice;

ubiU8 fn_bIsInFix(tdstEngineObject *p_stObject);
HIE_tdstSuperObject *fn_h_StandardGameGetSuperObject(tdstStandardGame *p_stStandardGame);
void PLA_fn_vDesInitAllChildOfCharacter(HIE_tdstSuperObject *hSO, tdstEngineObject *p_stObject);
void fn_vInitOneObject(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void SND_fn_vKillObjectSound2(R3_intptr_t lObject, ubiS32 lType);

#define SECT_C_ulTypeActor 2                       /* ulTypeOfLinkedObject d'un personnage
                                                    * EN: ulTypeOfLinkedObject of a character */
/* ucMiscFlags du jeu standard (rôles supposés) | EN: ucMiscFlags of the standard game (roles assumed) */
#define SECT_C_ucMiscFlagDesactivated 0x01         /* perso déjà désactivé | EN: character already deactivated */
#define SECT_C_ucMiscFlag02 0x02
#define SECT_C_ucMiscFlagZdeInClashTest 0x04
/* eInitFlagWhenDeadOrTaken */
#define SECT_C_ucInitWhenDeadOrTaken1 1            /* réinitialisé tout de suite (supposé)
                                                    * EN: reinitialized right away (assumed) */
#define SECT_C_ucInitWhenDeadOrTaken5 5
#define SECT_C_eObjectInitDeadOrTaken 4            /* tdeObjectTreeInit passé à fn_vInitOneObject (supposé)
                                                    * EN: tdeObjectTreeInit passed to fn_vInitOneObject (assumed) */

/* Retire un maillon de la liste des personnages de son secteur et efface ses liens
 * EN: Removes a link from its sector's character list and clears its links */
static void SECT_fn_vIsolateCharListNode(SECT_tdstListOfSOCharacters *hNode)
{
    if (hNode->hNextBrother != NULL)
        hNode->hNextBrother->hPrevBrother = hNode->hPrevBrother;
    if (hNode->hPrevBrother != NULL)
        hNode->hPrevBrother->hNextBrother = hNode->hNextBrother;
    if (hNode->hFather != NULL) {
        hNode->hFather->lNumberOfElements--;
        if (hNode->hFather->hFirstElement == hNode)
            hNode->hFather->hFirstElement = hNode->hNextBrother;
        if (hNode->hFather->hLastElement == hNode)
            hNode->hFather->hLastElement = hNode->hPrevBrother;
    }
    hNode->hNextBrother = NULL;
    hNode->hPrevBrother = NULL;
    hNode->hFather = NULL;
}

static tdstEngineObject *SECT_fn_p_stActorObject(HIE_tdstSuperObject *hSO)
{
    return hSO->ulTypeOfLinkedObject == SECT_C_ulTypeActor ? (tdstEngineObject *)hSO->hLinkedObject : NULL;
}

/* 0x1b4b70 — parcourt les personnages du secteur : ceux de la partie fixe restent ; les autres sont désactivés
 * (fils désinitialisés, drapeaux de mort, réinitialisation immédiate pour le type 1, voix coupée) puis retirés de
 * la liste (le maillon est retiré au tour suivant, après la lecture de son suivant)
 * EN: traverses the sector's characters: those of the fix part stay; the others are deactivated (children
 * deinitialized, death flags, immediate reinitialization for type 1, voice cut) then removed from the list
 * (the link is removed on the next pass, after its next one is read) */
void fn_vRemoveCharactersFromTransitionSector(HIE_tdstSuperObject *hSector)
{
    SECT_tdstListOfSOCharacters *hNode, *hToRemove = NULL;
    HIE_tdstSuperObject *hCharacter;
    tdstEngineObject *p_stObject;
    tdstStandardGame *p_stStdGame;
    ubiU8 ucFlags;

    for (hNode = SECT_M_Sector(hSector)->stListOfCharacters.hFirstElement; hNode != NULL;
         hNode = hNode->hNextBrother) {
        if (hToRemove != NULL)
            SECT_fn_vIsolateCharListNode(hToRemove);
        hCharacter = hNode->hPointerOfCharacter;
        hToRemove = hNode;
        if (fn_bIsInFix(SECT_fn_p_stActorObject(hCharacter))) {
            hToRemove = NULL;
            continue;
        }
        p_stObject = SECT_fn_p_stActorObject(hCharacter);
        PLA_fn_vDesInitAllChildOfCharacter(fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame), p_stObject);
        p_stStdGame = p_stObject->h_StandardGame;
        ucFlags = p_stStdGame->ucMiscFlags;
        if (!(ucFlags & SECT_C_ucMiscFlagDesactivated)) {
            p_stStdGame->ucMiscFlags = ucFlags | SECT_C_ucMiscFlagDesactivated;
            p_stStdGame = p_stObject->h_StandardGame;
            if (p_stStdGame->eInitFlagWhenDeadOrTaken == SECT_C_ucInitWhenDeadOrTaken5)
                p_stStdGame->ucMiscFlags &= (ubiU8)~SECT_C_ucMiscFlag02;
            else
                p_stStdGame->ucMiscFlags |= SECT_C_ucMiscFlag02;
            p_stStdGame = p_stObject->h_StandardGame;
            if (p_stStdGame->eInitFlagWhenDeadOrTaken == SECT_C_ucInitWhenDeadOrTaken1)
                fn_vInitOneObject(p_stObject, SECT_C_eObjectInitDeadOrTaken);
            else
                p_stStdGame->ucMiscFlags &= (ubiU8)~SECT_C_ucMiscFlagZdeInClashTest;
        }
        /* le moteur son identifie l'objet par l'adresse de son super-objet, sur 32 bits
         * EN: the sound engine identifies the object by the address of its superobject, on 32 bits */
        SND_fn_vKillObjectSound2((R3_intptr_t)fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame),
                                 SND_g_lObjectTypeVoice);
    }
    if (hToRemove != NULL)
        SECT_fn_vIsolateCharListNode(hToRemove);
}
