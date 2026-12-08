/*
 * hie_subdiv_v7.c — drapeau de subdivision des objets physiques de toute une hiérarchie.
 */
#include "hie.h"
#include "../geo/geo.h"
#include "../gli/gli.h"
#include "../po/po.h"

#define HIE_C_Flag_Subdivision 0x00000400u     /* objet subdivisé à l'affichage (supposé) */
#define HIE_C_xSubdivisionMinPoints 52        /* au-delà de 52 points, l'objet est subdivisé (supposé) */

/* 0x1d06e0 — pose le drapeau de subdivision sur le super-objet et toute sa descendance (l'original déroule trois
 * niveaux de récursion ; le résultat est le même) */
void fn_vAddSubdivisionToAll(HIE_tdstSuperObject *hSO)
{
    HIE_tdstSuperObject *hChild;

    if ((ubiS32)HIE_fn_ulGetSuperObjectType(hSO) == HIE_C_ulPhysicalObject) {
        GEO_tdstVisualSet *p_stVisualSet = (GEO_tdstVisualSet *)((PO_tdstPhysicalObject *)hSO->hLinkedObject)->hVisualSet;

        if (p_stVisualSet->xType == GEO_C_xVisualSetLOD) {
            GEO_tdstGeometricObject *p_stGeo = (GEO_tdstGeometricObject *)p_stVisualSet->d_p_stLodDefinitions[0];

            if (p_stGeo->xNbPoints > HIE_C_xSubdivisionMinPoints)
                hSO->ulFlags |= HIE_C_Flag_Subdivision;
            else
                hSO->ulFlags &= ~HIE_C_Flag_Subdivision;
        }
    }
    /* sic : drapeau posé dans tous les cas, ce qui annule le choix précédent (sans doute un reste de mise au
     * point) */
    hSO->ulFlags |= HIE_C_Flag_Subdivision;
    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
        fn_vAddSubdivisionToAll(hChild);
}
