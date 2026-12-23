/*
 * sol.h — module SOL (rôle inconnu : entrées rattachées à un super-objet, table de la structure moteur).
 * EN: sol.h — SOL module (role unknown: entries attached to a superobject, table of the engine structure).
 */
#ifndef R3_SOL_H
#define R3_SOL_H

#include "../platform/r3_base.h"
#include "../hie/hie.h"
#include "../gam/gam_engine_struct.h"

/* Entrée SOL : seul le premier champ est connu | EN: SOL entry: only the first field is known */
typedef struct SOL_tdstSOL_ {
    HIE_tdstSuperObject *hSuperObject; /* +0x00 */
} SOL_tdstSOL;

SOL_tdstSOL *SOL_SearchSOLFromSPO(HIE_tdstSuperObject *hSO);

#endif
