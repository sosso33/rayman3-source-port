/*
 * hie_subdiv_v7.c — drapeau de subdivision des objets physiques de toute une hiérarchie.
 * EN: hie_subdiv_v7.c — subdivision flag of the physical objects of a whole hierarchy.
 */
#include "hie.h"
#include "../geo/geo.h"
#include "../gli/gli.h"
#include "../po/po.h"

#define HIE_C_Flag_Subdivision 0x00000400u     /* objet subdivisé à l'affichage (supposé)
                                                * EN: object subdivided at display (assumed) */
#define HIE_C_xSubdivisionMinPoints 52        /* au-delà de 52 points, l'objet est subdivisé (supposé)
                                               * EN: beyond 52 points, the object is subdivided (assumed) */

/* 0x1d06e0 — pose le drapeau de subdivision sur le super-objet et toute sa descendance (l'original déroule trois
 * niveaux de récursion ; le résultat est le même)
 * EN: set the subdivision flag on the superobject and all its descendants (the original unrolls three
 * levels of recursion; the result is the same) */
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
     * point)
     * EN: sic: flag set in all cases, which cancels the previous choice (probably a debugging
     * leftover) */
    hSO->ulFlags |= HIE_C_Flag_Subdivision;
    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
        fn_vAddSubdivisionToAll(hChild);
}
