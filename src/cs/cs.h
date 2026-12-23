/*
 * cs.h — module CS (ensembles de collision des acteurs : zones ZDD, ZDE, ZDM, ZDR et leurs activations).
 * Types (ensemble de collision, zones, listes d'activation) : cs_types.h.
 * EN: cs.h — CS module (actor collision sets: ZDD, ZDE, ZDM, ZDR zones and their activations).
 * Types (collision set, zones, activation lists): cs_types.h.
 */
#ifndef R3_CS_H
#define R3_CS_H

#include "../platform/r3_base.h"
#include "../hie/hie.h"
#include "../gam/gam.h"
#include "cs_types.h"

/* État « privilégié » d'une zone : 2 bits par zone dans ulFB…PriviligedZones (noms supposés)
 * EN: "Privileged" state of a zone: 2 bits per zone in ulFB…PriviligedZones (assumed names) */
typedef enum CS_tdeZonePrivilege {
    CS_C_eZoneNotPrivileged = 0,
    CS_C_eZonePrivilegedActivated = 1,
    CS_C_eZonePrivilegedDesactivated = 2,
    CS_C_eZonePrivilegeUnknown = 3       /* valeur du champ sans signification connue
                                          * EN: field value with no known meaning */
} CS_tdeZonePrivilege;

#define CS_C_ulZonePrivilegeMask 3u       /* masque des 2 bits d'une zone | EN: mask of the 2 bits of a zone */

CS_tdeZonePrivilege CS_fn_eGetPrivilegedActivationZone(ubiU8 ucType, tdstCollSet *p_stCollSet, ubiS16 wZone);
void *CS_fn_hGetActivationList(ubiU8 ucType, HIE_tdstSuperObject *hCharacter);
void *CS_fn_hGetZdxList(ubiU8 ucType, HIE_tdstSuperObject *hCharacter);
ubiU8 CS_fn_ucGetCharacterPriority(tdstCollSet *p_stCollSet);
ubiU32 CS_fn_ulGetPrivilegedActivationZoneInCollSet(ubiU8 ucType, tdstCollSet *p_stCollSet);
void CS_fn_vSetCharacterPriority(tdstCollSet *p_stCollSet, ubiU8 ucPriority);
void CS_fn_vSetPrivilegedActivationZone(ubiU8 ucType, tdstCollSet *p_stCollSet, ubiS16 wZone, ubiU8 ucPrivilege);

#endif
