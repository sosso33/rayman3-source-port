/*
 * pcs.c — module PCS : objets géométriques d'un ensemble de collision physique.
 * Les accesseurs par type ont aussi une copie dans le fichier de MC (deuxième décalage).
 * EN: pcs.c — PCS module: geometric objects of a physical collision set.
 * The per-type accessors also have a copy in the MC file (second offset).
 */
#include "pcs.h"

/* 0x1601a0 : objet géométrique des zones d'un type (NULL pour un type inconnu)
 * EN: geometric object of the zones of a type (NULL for an unknown type) */
GEO_tdstGeometricObject *PCS_fn_hGetGeoObjOfPhysicalCollSet(ubiU8 ucType, tdstPhysicalCollSet *p_stPCS)
{
    switch (ucType) {
    case C_ucType_Zdd: return p_stPCS->hZddGeoObj;
    case C_ucType_Zde: return p_stPCS->hZdeGeoObj;
    case C_ucType_Zdm: return p_stPCS->hZdmGeoObj;
    case C_ucType_Zdr: return p_stPCS->hZdrGeoObj;
    default: return NULL;
    }
}

/* 0x160370 0x1afcc0 */
GEO_tdstGeometricObject *PCS_fn_hGetZddGeoObjOfPhysicalCollSet(tdstPhysicalCollSet *p_stPCS)
{
    return p_stPCS->hZddGeoObj;
}

/* 0x160310 0x1afc20 */
GEO_tdstGeometricObject *PCS_fn_hGetZdeGeoObjOfPhysicalCollSet(tdstPhysicalCollSet *p_stPCS)
{
    return p_stPCS->hZdeGeoObj;
}

/* 0x160250 0x1afb50 */
GEO_tdstGeometricObject *PCS_fn_hGetZdmGeoObjOfPhysicalCollSet(tdstPhysicalCollSet *p_stPCS)
{
    return p_stPCS->hZdmGeoObj;
}

/* 0x1602b0 */
GEO_tdstGeometricObject *PCS_fn_hGetZdrGeoObjOfPhysicalCollSet(tdstPhysicalCollSet *p_stPCS)
{
    return p_stPCS->hZdrGeoObj;
}
