/*
 * cs.h — module CS (ensembles de collision des acteurs : zones ZDD, ZDE, ZDM, ZDR et leurs activations).
 * Disposition : template tdstCollSet, confirmée par les accès du code.
 */
#ifndef R3_CS_H
#define R3_CS_H

#include "../platform/r3_base.h"
#include "../hie/hie.h"
#include "../gam/gam.h"

/* Types de zone (paramètre ucType, partagé avec PCS) */
#define C_ucType_Zdd 0      /* zones de détection de collision avec le décor (dynamique) */
#define C_ucType_Zdm 1      /* zones de détection du module (mouvement) */
#define C_ucType_Zde 2      /* zones de détection entre acteurs */
#define C_ucType_Zdr 3      /* zones de réception */

/* État « privilégié » d'une zone : 2 bits par zone dans ulFB…PriviligedZones (noms supposés) */
typedef enum CS_tdeZonePrivilege {
    CS_C_eZoneNotPrivileged = 0,
    CS_C_eZonePrivilegedActivated = 1,
    CS_C_eZonePrivilegedDesactivated = 2,
    CS_C_eZonePrivilegeUnknown = 3       /* valeur du champ sans signification connue */
} CS_tdeZonePrivilege;

#define CS_C_ulZonePrivilegeMask 3u       /* masque des 2 bits d'une zone */

typedef struct tdstCollSet {
    void *hZddList;                       /* +0x00 tdstZdxList* */
    void *hZdeList;                       /* +0x04 */
    void *hZdmList;                       /* +0x08 */
    void *hZdrList;                       /* +0x0c */
    void *hZddActivationList;             /* +0x10 tdstCsaList* */
    void *hZdeActivationList;             /* +0x14 */
    void *hZdmActivationList;             /* +0x18 */
    void *hZdrActivationList;             /* +0x1c */
    void *hZddCurrentActivation;          /* +0x20 */
    void *hZdeCurrentActivation;          /* +0x24 */
    void *hZdrCurrentActivation;          /* +0x28 */
    void *hZdmCurrentActivation;          /* +0x2c */
    ubiU32 ulFBZddPriviligedZones;        /* +0x30 */
    ubiU32 ulFBZdePriviligedZones;        /* +0x34 */
    ubiU32 ulFBZdmPriviligedZones;        /* +0x38 */
    ubiU32 ulFBZdrPriviligedZones;        /* +0x3c */
    ubiU8 ucCollComputeFrequency;         /* +0x40 */
    ubiU8 ucCharacterPriority;            /* +0x41 */
    ubiU8 ucCollisionFlag;                /* +0x42 */
} tdstCollSet;
R3_CHECK_OFFSET(tdstCollSet, hZdrActivationList, 0x1c);
R3_CHECK_OFFSET(tdstCollSet, ulFBZddPriviligedZones, 0x30);
R3_CHECK_OFFSET(tdstCollSet, ucCharacterPriority, 0x41);

CS_tdeZonePrivilege CS_fn_eGetPrivilegedActivationZone(ubiU8 ucType, tdstCollSet *p_stCollSet, ubiS16 wZone);
void *CS_fn_hGetActivationList(ubiU8 ucType, HIE_tdstSuperObject *hCharacter);
void *CS_fn_hGetZdxList(ubiU8 ucType, HIE_tdstSuperObject *hCharacter);
ubiU8 CS_fn_ucGetCharacterPriority(tdstCollSet *p_stCollSet);
ubiU32 CS_fn_ulGetPrivilegedActivationZoneInCollSet(ubiU8 ucType, tdstCollSet *p_stCollSet);
void CS_fn_vSetCharacterPriority(tdstCollSet *p_stCollSet, ubiU8 ucPriority);
void CS_fn_vSetPrivilegedActivationZone(ubiU8 ucType, tdstCollSet *p_stCollSet, ubiS16 wZone, ubiU8 ucPrivilege);

#endif
