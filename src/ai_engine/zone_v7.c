/*
 * zone_v7.c — réunion des zones actives (ZDx) d'un perso en un seul objet de collision.
 * EN: zone_v7.c — merging of the active zones (ZDx) of a character into a single collision object.
 */
#include "ai_engine.h"

#define C_lMaxMergedZones 10
#define C_uwNoZone 0xffffu
/* Privilège d'une zone d'activation (CS_tdeZonePrivilege de src/cs/cs.h)
 * EN: Privilege of an activation zone (CS_tdeZonePrivilege of src/cs/cs.h) */
#define C_ucZoneNotPrivileged 0               /* zone retenue si elle est dans l'ensemble des zones actives
                                               * EN: zone retained if it is in the set of active zones */
#define C_ucZonePrivilegedActivated 1         /* zone toujours retenue | EN: zone always retained */
#define C_ucZonePrivilegeUnknown 3            /* valeur prise à défaut d'ensemble de collision
                                               * EN: value taken in the absence of a collision set */

COL_tdstCollideObject *COL_fn_hTransformTableOfObjectInOneObjectForGAM(COL_tdstCollideObject *hDst,
                                                                    COL_tdstCollideObject **a_hObjects,
                                                                    ubiS16 xNbObjects);

/* Objet de collision de la zone uwIndex de la liste des zones de ce type
 * EN: Collision object of zone uwIndex of the zone list of this type */
static COL_tdstCollideObject *fn_hZdxOfIndex(ubiU8 ucType, HIE_tdstSuperObject *hSO, ubiU16 uwIndex)
{
    tdstZdxListNode *p_stNode = ((tdstZdxList *)CS_fn_hGetZdxList(ucType, hSO))->hFirstElement;
    ubiU16 uwI;

    for (uwI = 0; uwI < uwIndex; uwI++)
        p_stNode = p_stNode->hNextBrother;
    return p_stNode->hGeoObj;
}

/* 0x1bb490 — réunit dans hCollideObject les zones de type ucType du perso hSO : les zones de l'ensemble des zones
 * actives, ou, si l'ensemble de collision a des zones d'activation privilégiées, les zones toujours actives et
 * celles de l'ensemble (10 au plus) ; rend hCollideObject
 * EN: gathers into hCollideObject the zones of type ucType of character hSO: the zones of the set of active
 * zones, or, if the collision set has privileged activation zones, the always active zones and
 * those of the set (10 at most); returns hCollideObject */
COL_tdstCollideObject *fn_hMakeOneObjectFromManyOthers(ubiU8 ucType, HIE_tdstSuperObject *hSO,
                                                       COL_tdstCollideObject *hCollideObject)
{
    COL_tdstCollideObject *a_hZones[C_lMaxMergedZones];
    ubiS16 xNbZones = 0;
    tdstZoneSet *p_stZoneSet;
    tdstZoneSetNode *p_stNode;
    ACP_tdxBool bNoPrivilege;

    p_stZoneSet = M_hEngineObject(hSO)->h_CollSet != NULL
                      ? fn_hGetCurrentZoneSetOfType(ucType, M_hEngineObject(hSO)->h_CollSet)
                      : NULL;
    bNoPrivilege = M_hEngineObject(hSO)->h_CollSet != NULL
                       ? CS_fn_ulGetPrivilegedActivationZoneInCollSet(ucType, M_hEngineObject(hSO)->h_CollSet) == 0
                       : 1;
    if (bNoPrivilege) {
        if (p_stZoneSet == NULL)
            goto end;
        for (p_stNode = p_stZoneSet->hFirstElement; p_stNode != NULL; p_stNode = p_stNode->hNextBrother) {
            COL_tdstCollideObject *hZone = fn_hZdxOfIndex(ucType, hSO, p_stNode->uwZdxIndex);

            if (hZone != NULL && xNbZones < C_lMaxMergedZones)
                a_hZones[xNbZones++] = hZone;
        }
    } else {
        ubiS16 wI = 0;
        ubiU16 uwNextActive;
        tdstZdxList *p_stList;

        p_stNode = p_stZoneSet != NULL ? p_stZoneSet->hFirstElement : NULL;
        uwNextActive = p_stNode == NULL ? C_uwNoZone : p_stNode->uwZdxIndex;
        while (p_stList = (tdstZdxList *)CS_fn_hGetZdxList(ucType, hSO),
               wI < (p_stList == NULL ? 0 : p_stList->lNumberOfElements)) {
            ubiU8 ePrivilege = M_hEngineObject(hSO)->h_CollSet != NULL
                                   ? (ubiU8)CS_fn_eGetPrivilegedActivationZone(ucType, M_hEngineObject(hSO)->h_CollSet,
                                                                                wI)
                                   : C_ucZonePrivilegeUnknown;

            if (ePrivilege == C_ucZonePrivilegedActivated
                || (ePrivilege == C_ucZoneNotPrivileged && (ubiS32)uwNextActive == wI)) {
                COL_tdstCollideObject *hZone = fn_hZdxOfIndex(ucType, hSO, (ubiU16)wI);

                if (hZone != NULL && xNbZones < C_lMaxMergedZones)
                    a_hZones[xNbZones++] = hZone;
            }
            wI++;
            if (p_stNode != NULL && (ubiS32)uwNextActive < wI) {
                p_stNode = p_stNode->hNextBrother;
                uwNextActive = p_stNode == NULL ? C_uwNoZone : p_stNode->uwZdxIndex;
            }
        }
    }
end:
    COL_fn_hTransformTableOfObjectInOneObjectForGAM(hCollideObject, a_hZones, xNbZones);
    return hCollideObject;
}
