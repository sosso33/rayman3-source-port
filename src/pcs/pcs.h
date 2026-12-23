/*
 * pcs.h — module PCS (ensembles de collision physiques : un objet géométrique par type de zone).
 * Pas de template ; disposition d'après les accès du code (ordre ZDM, ZDD, ZDE, ZDR).
 * EN: pcs.h — PCS module (physical collision sets: one geometric object per zone type).
 * No template; layout based on the code's accesses (order ZDM, ZDD, ZDE, ZDR).
 */
#ifndef R3_PCS_H
#define R3_PCS_H

#include "../platform/r3_base.h"
#include "../geo/geo.h"
#include "../cs/cs.h"

typedef struct tdstPhysicalCollSet {
    GEO_tdstGeometricObject *hZdmGeoObj;  /* +0x00 */
    GEO_tdstGeometricObject *hZddGeoObj;  /* +0x04 */
    GEO_tdstGeometricObject *hZdeGeoObj;  /* +0x08 */
    GEO_tdstGeometricObject *hZdrGeoObj;  /* +0x0c */
} tdstPhysicalCollSet;
R3_CHECK_OFFSET(tdstPhysicalCollSet, hZdrGeoObj, 0x0c);

GEO_tdstGeometricObject *PCS_fn_hGetGeoObjOfPhysicalCollSet(ubiU8 ucType, tdstPhysicalCollSet *p_stPCS);
GEO_tdstGeometricObject *PCS_fn_hGetZddGeoObjOfPhysicalCollSet(tdstPhysicalCollSet *p_stPCS);
GEO_tdstGeometricObject *PCS_fn_hGetZdeGeoObjOfPhysicalCollSet(tdstPhysicalCollSet *p_stPCS);
GEO_tdstGeometricObject *PCS_fn_hGetZdmGeoObjOfPhysicalCollSet(tdstPhysicalCollSet *p_stPCS);
GEO_tdstGeometricObject *PCS_fn_hGetZdrGeoObjOfPhysicalCollSet(tdstPhysicalCollSet *p_stPCS);

#endif
