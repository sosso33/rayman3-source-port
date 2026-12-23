/*
 * po.h — module PO (objet physique : ensemble visuel, ensemble de collision, volume englobant visuel).
 * Disposition d'après les accès du code, 16 octets (src/mor/mor.h en a une vue plus détaillée, propre au morphing).
 * EN: po.h — PO module (physical object: visual set, collision set, visual bounding volume).
 * Layout based on the code's accesses, 16 bytes (src/mor/mor.h has a more detailed view, specific to
 * morphing).
 */
#ifndef R3_PO_H
#define R3_PO_H

#include "../platform/r3_base.h"

typedef struct PO_tdstPhysicalObject {
    void *hVisualSet;                         /* +0x00 ensemble visuel (niveaux de détail)
                                               * EN: +0x00 visual set (levels of detail) */
    void *hCollideSet;                        /* +0x04 ensemble de collision | EN: +0x04 collision set */
    void *hVisualBoundingVolume;              /* +0x08 volume englobant visuel | EN: +0x08 visual bounding volume */
    void *hCollideBoundingVolume;             /* +0x0c volume englobant de collision, peut être nul (MOR_fn_… de
                                                 src/mor/mor.c lit son rayon ; tdstPlayanimPhysicalObject, 16 octets)
                                                 EN: +0x0c collision bounding volume, may be null (MOR_fn_… of
                                                 src/mor/mor.c reads its radius; tdstPlayanimPhysicalObject, 16
                                                 bytes) */
} PO_tdstPhysicalObject;
R3_CHECK_OFFSET(PO_tdstPhysicalObject, hVisualBoundingVolume, 0x08);
R3_CHECK_OFFSET(PO_tdstPhysicalObject, hCollideBoundingVolume, 0x0c);

void *PO_fn_hGetVisualSet(PO_tdstPhysicalObject *p_stPhysicalObject);
void *PO_fn_hGetCollideSet(PO_tdstPhysicalObject *p_stPhysicalObject);
void *PO_fn_hGetVisualBoundingVolume(PO_tdstPhysicalObject *p_stPhysicalObject);

#endif
