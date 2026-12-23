/*
 * spo.c — module SPO : table des objets superposés (globales de HIE, src/hie/globals.tsv).
 * EN: spo.c — SPO module: table of superimposed objects (HIE globals, src/hie/globals.tsv).
 */
#include "spo.h"
#include "../hie/hie_int.h"

/* 0x1d3380 : vide la table des objets superposés : chaque objet perd ses drapeaux « superposé » et « non
 * sélectionnable » ; nombres (courant et mis de côté) et niveau remis à zéro
 * EN: empties the table of superimposed objects: each object loses its "superimposed" and "not selectable"
 * flags; counts (current and set aside) and level reset to zero */
void SPO_ReinitSuperimposedArray(void)
{
    ubiS16 wNb = HIE_g_wNbSuperImposedObjects;
    ubiS16 i;

    for (i = 0; i < wNb; i++)
        HIE_g_a_hSuperImposedObjects[i]->ulFlags &= ~(HIE_C_Flag_SuperImposed | HIE_C_Flag_NotPickable);
    HIE_g_wNbSuperImposedObjects = 0;
    HIE_g_ucSuperImposedLevel = 0;
    HIE_g_wNbSavedSuperImposedObjects = 0;
}
