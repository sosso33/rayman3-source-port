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

/* 0x1afc80 : premier nœud de la liste des personnages principaux (ancre de la structure moteur, +0x604) */
tdstNodeMainCharacter *MC_fn_hGetFirstMainCharNode(void)
{
    return (tdstNodeMainCharacter *)GAM_g_stEngineStructure.a_pvList604[0];
}

/* 0x1afda0 : le personnage est-il celui d'un nœud de la liste des personnages principaux ? */
ubiU8 MC_fn_ucIsCharacterInMainCharacterList(HIE_tdstSuperObject *hCharacter)
{
    tdstNodeMainCharacter *p_stNode;

    for (p_stNode = MC_fn_hGetFirstMainCharNode(); p_stNode != NULL; p_stNode = p_stNode->hNextBrother) {
        if (p_stNode->hCharacter == hCharacter)
            return 1;
    }
    return 0;
}
