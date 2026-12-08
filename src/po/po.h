/*
 * po.h — module PO (objet physique : ensemble visuel, ensemble de collision, volume englobant visuel).
 * Disposition d'après les accès du code (src/mor/mor.h en a une vue plus détaillée, propre au morphing).
 */
#ifndef R3_PO_H
#define R3_PO_H

#include "../platform/r3_base.h"

typedef struct PO_tdstPhysicalObject {
    void *hVisualSet;                         /* +0x00 ensemble visuel (niveaux de détail) */
    void *hCollideSet;                        /* +0x04 ensemble de collision */
    void *hVisualBoundingVolume;              /* +0x08 volume englobant visuel */
} PO_tdstPhysicalObject;
R3_CHECK_OFFSET(PO_tdstPhysicalObject, hVisualBoundingVolume, 0x08);

void *PO_fn_hGetVisualSet(PO_tdstPhysicalObject *p_stPhysicalObject);
void *PO_fn_hGetCollideSet(PO_tdstPhysicalObject *p_stPhysicalObject);
void *PO_fn_hGetVisualBoundingVolume(PO_tdstPhysicalObject *p_stPhysicalObject);

#endif
