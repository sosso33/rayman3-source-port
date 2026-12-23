/*
 * po.c — module PO : accès aux champs d'un objet physique.
 * EN: po.c — PO module: access to the fields of a physical object.
 */
#include "po.h"

/* 0x1645f0 */
void *PO_fn_hGetVisualSet(PO_tdstPhysicalObject *p_stPhysicalObject)
{
    return p_stPhysicalObject->hVisualSet;
}

/* 0x1645a0 */
void *PO_fn_hGetCollideSet(PO_tdstPhysicalObject *p_stPhysicalObject)
{
    return p_stPhysicalObject->hCollideSet;
}

/* 0x164540 */
void *PO_fn_hGetVisualBoundingVolume(PO_tdstPhysicalObject *p_stPhysicalObject)
{
    return p_stPhysicalObject->hVisualBoundingVolume;
}
