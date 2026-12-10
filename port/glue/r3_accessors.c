/*
 * port/glue/r3_accessors.c — accesseurs du jeu que l'original partage avec une fonction de même code (alias
 * d'édition de liens de tools/native/gen_aliases.py : même assembleur PowerPC, donc même décalage 32 bits). En natif
 * les structures n'ont plus la même disposition (pointeurs de 8 octets) : un alias lirait un entier de 4 octets là
 * où il faut un pointeur, ou un autre champ. Chaque fonction est écrite ici avec son vrai type ; définie, elle n'est
 * plus reliée par alias. Décalage 32 bits de l'original entre crochets.
 */
#include "../../src/gam/gam_object.h"
#include "../../src/mc/mc.h"

/* [tdstState +0x04] (alias de fn_xMSSoundGetBackGroundDistance) */
tdstAnim3d *fn_p_stGetAnimInState(tdstState *hState)
{
    return hState->p_stAnim;
}

/* [tdstState +0x04] (alias de fn_vMSSoundSetBackGroundDistance) */
void fn_vSetAnimInState(tdstState *hState, tdstAnim3d *p_stAnim)
{
    hState->p_stAnim = p_stAnim;
}

/* [tdstAnim3d +0x04] : la trame et la table d'objets ne servent pas (alias de fn_xMSSoundGetBackGroundDistance) */
tdstEvent *fn_p_GetEventsAddress(tdstAnim3d *p_stAnim, ubiU32 ulFrame, tdstObjectsTablesList *p_stTable)
{
    (void)ulFrame;
    (void)p_stTable;
    return (tdstEvent *)p_stAnim->p_stEvents;
}

/* [tdstDynam +0x04] (alias de fn_xMSSoundGetBackGroundDistance) */
void *fn_p_stDynamGetParsingDatas(tdstDynam *p_stDynam)
{
    return p_stDynam->p_stParsingDatas;
}

/* [tdstSectInfo +0x00] (alias de fn_vMSSoundSetSaturationDistance) */
void fn_vSectInfoSetCurrentSector(void *p_stSectInfo, HIE_tdstSuperObject *hSector)
{
    ((tdstSectInfo *)p_stSectInfo)->hCurrentSector = hSector;
}

/* [tdstMSSound +0x00] (alias de fn_p_stDynamGetDynamics) */
ubiS32 fn_xMSSoundGetSaturationDistance(void *p_stMSSound)
{
    return ((tdstMSSound *)p_stMSSound)->lSaturationDistance;
}

/* [tdstTransition +0x08] (alias de fn_d_hGetInitObjectsTable) */
tdstState *fn_hGetStateToGoInTransition(tdstTransition *hTransition)
{
    return hTransition->h_StateToGo;
}

/* [tdstMSSound +0x0c] (alias de fn_hGetPortalCamera) */
HIE_tdstSuperObject *fn_hMSSoundGetMechaCharacter(tdstMSSound *p_stMSSound)
{
    return p_stMSSound->hMechaCharacter;
}

/* [tdstAlwaysActiveCharacter +0x0c] (alias de fn_hGetPortalCamera) */
HIE_tdstSuperObject *fn_hGetCharacterInAlwaysActiveCharacterNode(tdstAlwaysActiveCharacter *hNode)
{
    return hNode->hAlwActSuperObject;
}

/* [tdstNodeMainCharacter +0x04, +0x00, +0x08] (alias des accesseurs de PCS) */
HIE_tdstSuperObject *MC_fn_hGetCharacterInMainCharacterNode(tdstNodeMainCharacter *hNode)
{
    return hNode->hCharacter;
}

HIE_tdstSuperObject *MC_fn_hGetNewMainCharacter(void *hNode)
{
    return ((tdstNodeMainCharacter *)hNode)->hNewCharacterForTheNextFrame;
}

tdstNodeMainCharacter *MC_fn_hGetNextMainCharNode(tdstNodeMainCharacter *hNode)
{
    return hNode->hNextBrother;
}
