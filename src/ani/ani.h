/*
 * ani.h — module ANI (gel des animations d'un acteur). Types : src/gam/gam_object.h ; fonctions de PLA :
 * src/pla/pla.h.
 * EN: ani.h — ANI module (freezing an actor's animations). Types: src/gam/gam_object.h; PLA functions:
 * src/pla/pla.h.
 */
#ifndef R3_ANI_H
#define R3_ANI_H

#include "../pla/pla.h"

void ANI_fn_vUnFreeze(HIE_tdstSuperObject *hSO);
void ANI_fn_vFreeze(HIE_tdstSuperObject *hSO);

#endif
