/*
 * mc.c — module MC : nœuds de personnage principal.
 */
#include "mc.h"

/* 0x1afd20 : change immédiatement le personnage du nœud */
void MC_fn_vSetCharacterInMainCharacterNode(tdstNodeMainCharacter *p_stNode, HIE_tdstSuperObject *hCharacter)
{
    p_stNode->hCharacter = hCharacter;
}

/* 0x1afbb0 : programme le changement de personnage pour la trame suivante */
void MC_fn_vSetNewMainCharacter(tdstNodeMainCharacter *p_stNode, HIE_tdstSuperObject *hCharacter)
{
    p_stNode->hNewCharacterForTheNextFrame = hCharacter;
}
