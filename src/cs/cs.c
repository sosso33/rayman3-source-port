/*
 * cs.c — module CS : accès aux listes de zones et aux zones « privilégiées » d'un ensemble de collision.
 * Commentaire avant chaque fonction : décalages des copies d'origine dans la section de code du fragment Mac.
 * EN: cs.c — CS module: access to zone lists and to the "privileged" zones of a collision set.
 * Comment before each function: offsets of the original copies in the code section of the Mac fragment.
 */
#include "cs.h"

/* Champ des zones privilégiées pour un type de zone ; NULL si le type est inconnu.
 * EN: Field of the privileged zones for a zone type; NULL if the type is unknown. */
static ubiU32 *CS_fn_p_ulPrivilegedZones(ubiU8 ucType, tdstCollSet *p_stCollSet)
{
    switch (ucType) {
    case C_ucType_Zdd: return &p_stCollSet->ulFBZddPriviligedZones;
    case C_ucType_Zde: return &p_stCollSet->ulFBZdePriviligedZones;
    case C_ucType_Zdm: return &p_stCollSet->ulFBZdmPriviligedZones;
    case C_ucType_Zdr: return &p_stCollSet->ulFBZdrPriviligedZones;
    default: return NULL;
    }
}

/* Décalages comme slw/srw du PowerPC : seuls les 6 bits faibles comptent, 32 et plus donnent 0 (cas d'un numéro
 * de zone hors limites ; en C, un tel décalage serait indéfini).
 * EN: Shifts like PowerPC slw/srw: only the low 6 bits count, 32 and more give 0 (case of an out-of-range zone
 * number; in C, such a shift would be undefined). */
static ubiU32 CS_fn_ulShiftLeft(ubiU32 ulValue, ubiS32 lShift)
{
    lShift &= 0x3f;
    return lShift < 32 ? ulValue << lShift : 0;
}

static ubiU32 CS_fn_ulShiftRight(ubiU32 ulValue, ubiS32 lShift)
{
    lShift &= 0x3f;
    return lShift < 32 ? ulValue >> lShift : 0;
}

/* Position des 2 bits de la zone wZone (calculée sur 16 bits signés, comme l'original)
 * EN: Position of the 2 bits of zone wZone (computed on signed 16 bits, like the original) */
static ubiS32 CS_fn_lZoneShift(ubiS16 wZone)
{
    return (ubiS16)(wZone * 2);
}

/* 0x180e40 : bits « privilégiés » de toutes les zones d'un type (0 pour un type inconnu)
 * EN: "privileged" bits of all zones of a type (0 for an unknown type) */
ubiU32 CS_fn_ulGetPrivilegedActivationZoneInCollSet(ubiU8 ucType, tdstCollSet *p_stCollSet)
{
    ubiU32 *p_ulZones = CS_fn_p_ulPrivilegedZones(ucType, p_stCollSet);

    return p_ulZones != NULL ? *p_ulZones : 0;
}

/* 0x180bc0 : état privilégié de la zone wZone ; « non privilégiée » si aucun bit n'est posé pour ce type
 * EN: privileged state of zone wZone; "not privileged" if no bit is set for this type */
CS_tdeZonePrivilege CS_fn_eGetPrivilegedActivationZone(ubiU8 ucType, tdstCollSet *p_stCollSet, ubiS16 wZone)
{
    ubiU32 ulZones = CS_fn_ulGetPrivilegedActivationZoneInCollSet(ucType, p_stCollSet);
    ubiS32 lShift;
    ubiU8 ucBits;

    if (ulZones == 0)
        return CS_C_eZoneNotPrivileged;
    lShift = CS_fn_lZoneShift(wZone);
    ucBits = (ubiU8)CS_fn_ulShiftRight(ulZones & CS_fn_ulShiftLeft(CS_C_ulZonePrivilegeMask, lShift), lShift);
    switch (ucBits) {
    case 0: return CS_C_eZoneNotPrivileged;
    case 1: return CS_C_eZonePrivilegedActivated;
    case 2: return CS_C_eZonePrivilegedDesactivated;
    default: return CS_C_eZonePrivilegeUnknown;
    }
}

/* 0x180cd0 : fixe l'état privilégié de la zone wZone (valeur 3 ou plus : champ réécrit inchangé ; type inconnu :
 * rien n'est écrit)
 * EN: sets the privileged state of zone wZone (value 3 or more: field rewritten unchanged; unknown type:
 * nothing is written) */
void CS_fn_vSetPrivilegedActivationZone(ubiU8 ucType, tdstCollSet *p_stCollSet, ubiS16 wZone, ubiU8 ucPrivilege)
{
    ubiS32 lShift = CS_fn_lZoneShift(wZone);
    ubiU32 *p_ulZones = CS_fn_p_ulPrivilegedZones(ucType, p_stCollSet);
    ubiU32 ulZones = p_ulZones != NULL ? *p_ulZones : 0;
    ubiU32 ulCleared = ulZones & ~CS_fn_ulShiftLeft(CS_C_ulZonePrivilegeMask, lShift);

    switch (ucPrivilege) {
    case CS_C_eZoneNotPrivileged:
        ulZones = ulCleared;
        break;
    case CS_C_eZonePrivilegedActivated:
        ulZones = ulCleared | CS_fn_ulShiftLeft(CS_C_eZonePrivilegedActivated, lShift);
        break;
    case CS_C_eZonePrivilegedDesactivated:
        ulZones = ulCleared | CS_fn_ulShiftLeft(CS_C_eZonePrivilegedDesactivated, lShift);
        break;
    default:
        break;
    }
    if (p_ulZones != NULL)
        *p_ulZones = ulZones;
}

/* 0x181a00 : liste d'activation des zones d'un type pour un acteur (NULL si pas d'acteur ou pas de collision)
 * EN: activation list of the zones of a type for an actor (NULL if no actor or no collision) */
void *CS_fn_hGetActivationList(ubiU8 ucType, HIE_tdstSuperObject *hCharacter)
{
    tdstCollSet *p_stCollSet = NULL;

    if (hCharacter != NULL)
        p_stCollSet = M_hEngineObject(hCharacter)->h_CollSet;
    if (p_stCollSet == NULL)
        return NULL;
    switch (ucType) {
    case C_ucType_Zdd: return p_stCollSet->hZddActivationList;
    case C_ucType_Zde: return p_stCollSet->hZdeActivationList;
    case C_ucType_Zdm: return p_stCollSet->hZdmActivationList;
    case C_ucType_Zdr: return p_stCollSet->hZdrActivationList;
    default: return NULL;
    }
}

/* 0x181ad0 : liste des zones d'un type pour un acteur (l'acteur doit exister ; NULL s'il n'a pas de collision)
 * EN: list of the zones of a type for an actor (the actor must exist; NULL if it has no collision) */
void *CS_fn_hGetZdxList(ubiU8 ucType, HIE_tdstSuperObject *hCharacter)
{
    tdstCollSet *p_stCollSet = M_hEngineObject(hCharacter)->h_CollSet;

    if (p_stCollSet == NULL)
        return NULL;
    switch (ucType) {
    case C_ucType_Zdd: return p_stCollSet->hZddList;
    case C_ucType_Zde: return p_stCollSet->hZdeList;
    case C_ucType_Zdm: return p_stCollSet->hZdmList;
    case C_ucType_Zdr: return p_stCollSet->hZdrList;
    default: return NULL;
    }
}

/* 0x1819b0 */
ubiU8 CS_fn_ucGetCharacterPriority(tdstCollSet *p_stCollSet)
{
    return p_stCollSet->ucCharacterPriority;
}

/* 0x181960 */
void CS_fn_vSetCharacterPriority(tdstCollSet *p_stCollSet, ubiU8 ucPriority)
{
    p_stCollSet->ucCharacterPriority = ucPriority;
}
