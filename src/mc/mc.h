/*
 * mc.h — module MC (personnages principaux). Disposition : template struct_tdstNodeMainCharacter_, confirmée par
 * le code.
 * EN: mc.h — MC module (main characters). Layout: template struct_tdstNodeMainCharacter_, confirmed by
 * the code.
 */
#ifndef R3_MC_H
#define R3_MC_H

#include "../platform/r3_base.h"
#include "../hie/hie.h"
#include "../gam/gam_engine_struct.h"

typedef struct tdstNodeMainCharacter tdstNodeMainCharacter;

struct tdstNodeMainCharacter {
    HIE_tdstSuperObject *hNewCharacterForTheNextFrame; /* +0x00 personnage qui prendra la main à la trame suivante
                                                        * EN: +0x00 character that will take over at the next frame */
    HIE_tdstSuperObject *hCharacter;                   /* +0x04 personnage principal actuel
                                                        * EN: +0x04 current main character */
    tdstNodeMainCharacter *hNextBrother;               /* +0x08 */
    tdstNodeMainCharacter *hPrevBrother;               /* +0x0c */
    void *hFather;                                     /* +0x10 */
};
R3_CHECK_OFFSET(tdstNodeMainCharacter, hFather, 0x10);

/* Ancre de la liste (LST2) des personnages principaux : tdstEngineStructure.a_pvList604, recopiée du répertoire
 * du niveau ou de la zone de transition (PLD_M_vReadStruct, uwList604Size = 12) ; MC_fn_hGetFirstMainCharNode lit
 * hFirstElement. Dans les zones, le hFather d'un nœud désigne l'ancre du répertoire. Type décrit pour le chargeur
 * natif (tools/loader/schema), non utilisé par le code.
 * EN: Anchor of the list (LST2) of main characters: tdstEngineStructure.a_pvList604, copied from the directory
 * of the level or transition zone (PLD_M_vReadStruct, uwList604Size = 12); MC_fn_hGetFirstMainCharNode
 * reads
 * hFirstElement. In the zones, a node's hFather designates the directory's anchor. Type described for the
 * native loader (tools/loader/schema), not used by the code. */
typedef struct tdstAnchorToNodeMainCharacter {
    tdstNodeMainCharacter *hFirstElement;     /* +0x00 */
    tdstNodeMainCharacter *hLastElement;      /* +0x04 */
    ubiS32 lNumberOfElements;                 /* +0x08 */
} tdstAnchorToNodeMainCharacter;

void MC_fn_vSetCharacterInMainCharacterNode(tdstNodeMainCharacter *p_stNode, HIE_tdstSuperObject *hCharacter);
void MC_fn_vSetNewMainCharacter(tdstNodeMainCharacter *p_stNode, HIE_tdstSuperObject *hCharacter);
tdstNodeMainCharacter *MC_fn_hGetFirstMainCharNode(void);
ubiU8 MC_fn_ucIsCharacterInMainCharacterList(HIE_tdstSuperObject *hCharacter);

#endif
