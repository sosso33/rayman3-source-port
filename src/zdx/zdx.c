/*
 * zdx.c — module ZDX : objets géométriques des zones de détection.
 * EN: zdx.c — ZDX module: geometric objects of the detection zones.
 */
#include "zdx.h"

#define ZDX_C_ulTypeMaskWithZones 0x00000018u /* types de super-objet qui portent eux-mêmes leurs zones (supposé)
                                               * EN: superobject types that carry their zones themselves (assumed) */
#define ZDX_C_uwSecondChannelOffset 0x8000u   /* décalage de l'indice du canal de rechange (tel quel)
                                               * EN: offset of the spare channel index (as is) */

/* 0x1bc810 : objet géométrique de zone de type ucType et matrice associée. bFromChannel : zone de l'objet
 * physique du super-objet du canal ucIndex de l'acteur (ou, si ce super-objet ne porte pas de zones, de celui
 * du canal ucIndex + 0x8000) ; matrice : globale du super-objet du canal ucIndex. Sinon : zone ucIndex - 1 de
 * l'acteur si elle est active, et matrice globale de l'acteur. NULL si rien n'est trouvé.
 * EN: zone geometric object of type ucType and associated matrix. bFromChannel: zone of the physical object of
 * the superobject of channel ucIndex of the actor (or, if that superobject carries no zones, of that of
 * channel ucIndex + 0x8000); matrix: global of the superobject of channel ucIndex. Otherwise: zone
 * ucIndex - 1 of the actor if it is active, and global matrix of the actor. NULL if nothing is found. */
void *ZDX_fn_hGetGeoObjOfTypeAndMatrixFromZdxInfos(HIE_tdstSuperObject *hSO, ubiU8 ucType, ubiU8 bFromChannel,
                                                   ubiU8 ucIndex, MAT_tdstTransformation **p_p_stMatrix)
{
    tdstAChannel *a_stChannels;
    HIE_tdstSuperObject *hChannelSO, *hZoneSO;
    void *hCollSet, *hResult;

    if (!bFromChannel) {
        hResult = fn_hIsThisZoneActive(hSO, ucType, (ubiU8)(ucIndex - 1));
        if (hResult == NULL)
            return NULL;
        *p_p_stMatrix = (MAT_tdstTransformation *)hSO->hGlobalMatrix;
        return hResult;
    }
    a_stChannels = M_hEngineObject(hSO)->h_3dData->hArrayOfChannels;
    hChannelSO = (a_stChannels != NULL) ? a_stChannels[ucIndex].hSuperObject : NULL;
    if (hChannelSO == NULL)
        return NULL;
    hZoneSO = hChannelSO;
    if (!(hChannelSO->ulTypeOfLinkedObject & ZDX_C_ulTypeMaskWithZones)) {
        hZoneSO = (a_stChannels != NULL)
                      ? a_stChannels[(ubiU16)(ucIndex + ZDX_C_uwSecondChannelOffset)].hSuperObject
                      : NULL;
        if (hZoneSO == NULL)
            return NULL;
    }
    hCollSet = PO_fn_hGetCollideSet(hZoneSO->hLinkedObject);
    if (hCollSet == NULL)
        return NULL;
    hResult = PCS_fn_hGetGeoObjOfPhysicalCollSet(ucType, hCollSet);
    if (hResult == NULL)
        return NULL;
    *p_p_stMatrix = (MAT_tdstTransformation *)hChannelSO->hGlobalMatrix;
    return hResult;
}
