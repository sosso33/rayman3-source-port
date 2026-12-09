/*
 * mc.h — module MC (personnages principaux). Disposition : template struct_tdstNodeMainCharacter_, confirmée par
 * le code.
 */
#ifndef R3_MC_H
#define R3_MC_H

#include "../platform/r3_base.h"
#include "../hie/hie.h"
#include "../gam/gam_engine_struct.h"

typedef struct tdstNodeMainCharacter tdstNodeMainCharacter;

struct tdstNodeMainCharacter {
    HIE_tdstSuperObject *hNewCharacterForTheNextFrame; /* +0x00 personnage qui prendra la main à la trame suivante */
    HIE_tdstSuperObject *hCharacter;                   /* +0x04 personnage principal actuel */
    tdstNodeMainCharacter *hNextBrother;               /* +0x08 */
    tdstNodeMainCharacter *hPrevBrother;               /* +0x0c */
    void *hFather;                                     /* +0x10 */
};
R3_CHECK_OFFSET(tdstNodeMainCharacter, hFather, 0x10);

/* Ancre de la liste (LST2) des personnages principaux : tdstEngineStructure.a_pvList604, recopiée du répertoire
 * du niveau ou de la zone de transition (PLD_M_vReadStruct, uwList604Size = 12) ; MC_fn_hGetFirstMainCharNode lit
 * hFirstElement. Dans les zones, le hFather d'un nœud désigne l'ancre du répertoire. Type décrit pour le chargeur
 * natif (tools/loader/schema), non utilisé par le code. */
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
