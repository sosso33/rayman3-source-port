/*
 * cvector_v14.c — classe C++ C_Vector du jeu (16 octets : X, Y, Z, W ; AGO3_tdstCVector, src/ago/ago.h), vague 14
 * (lot derniers). Noms décorés gardés comme noms C : les appelants (src/ago/ago3_init_*_v13.c) les passent par
 * pointeur à __construct_array / __destroy_arr.
 */
#include "ago.h"
#include "../platform/r3_port.h"

#define AGO3_C_wDtorDelete 0                  /* drapeau du destructeur CodeWarrior : > 0 : libérer l'objet */

/* 0x243d0 __ct__8C_VectorFv : constructeur vide (composantes non initialisées). Rend this. */
void *__ct__8C_VectorFv(void *p_vThis)
{
    return p_vThis;
}

/* 0x24120 __dt__8C_VectorFv : destructeur ; libère l'objet si wFlags > 0. Rend this. */
void *__dt__8C_VectorFv(void *p_vThis, ubiS16 wFlags)
{
    if (p_vThis != NULL && wFlags > AGO3_C_wDtorDelete)
        R3_Delete(p_vThis);
    return p_vThis;
}
