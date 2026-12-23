/*
 * zdx.h — module ZDX (zones de détection des acteurs).
 * EN: zdx.h — ZDX module (detection zones of actors).
 */
#ifndef R3_ZDX_H
#define R3_ZDX_H

#include "../platform/r3_base.h"
#include "../hie/hie.h"
#include "../mat/mat.h"
#include "../gam/gam_object.h"

void *ZDX_fn_hGetGeoObjOfTypeAndMatrixFromZdxInfos(HIE_tdstSuperObject *hSO, ubiU8 ucType, ubiU8 bFromChannel,
                                                   ubiU8 ucIndex, MAT_tdstTransformation **p_p_stMatrix);

/* fonctions d'autres modules | EN: functions of other modules */
void *PO_fn_hGetCollideSet(void *hPO);
void *PCS_fn_hGetGeoObjOfPhysicalCollSet(ubiU8 ucType, void *hCollSet);
void *fn_hIsThisZoneActive(HIE_tdstSuperObject *hSO, ubiU8 ucType, ubiU8 ucIndex);

#endif
