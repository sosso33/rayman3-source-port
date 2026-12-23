/*
 * ray.h — module RAY : calcul de la radiosité précalculée (couleurs par sommet RLI et lightmaps « U ») de tous
 * les objets physiques des secteurs.
 * EN: ray.h — RAY module: computing the precomputed radiosity (RLI per-vertex colors and "U" lightmaps) of all
 * physical objects of the sectors.
 */
#ifndef R3_RAY_H
#define R3_RAY_H

#include "../platform/r3_base.h"
#include "../hie/hie.h"
#include "../gli/gli.h"

/* Types de super-objet (ulTypeOfLinkedObject) | EN: Superobject types (ulTypeOfLinkedObject) */
#define RAY_C_ulTypeSector 4
#define RAY_C_ulTypeMaskIPO 0x60              /* objet physique instancié (supposé : IPO et IPO 2)
                                               * EN: instantiated physical object (assumed: IPO and IPO 2) */

/* Bit de GLI_ucGetObjectLighted : la lumière éclaire le décor statique (supposé)
 * EN: Bit of GLI_ucGetObjectLighted: the light illuminates the static scenery (assumed) */
#define RAY_C_ucLightLightsStatic 0x01

/* Vue du secteur (SECT_tdstSector de src/sect/sect.h, qui ne peut pas être inclus avec gli.h)
 * EN: View of the sector (SECT_tdstSector of src/sect/sect.h, which cannot be included along with gli.h) */
typedef struct RAY_tdstStaticLightNode {
    GLI_tdstLight *hLight;                    /* +0x00 */
    struct RAY_tdstStaticLightNode *hNext;    /* +0x04 */
} RAY_tdstStaticLightNode;

typedef struct RAY_tdstSector {
    ubiU8 aCharacters00[0x0c];                /* +0x00 liste des personnages | EN: +0x00 list of characters */
    RAY_tdstStaticLightNode *hFirstStaticLight; /* +0x0c */
    RAY_tdstStaticLightNode *hLastStaticLight;  /* +0x10 */
    ubiS32 lNbStaticLights;                   /* +0x14 */
} RAY_tdstSector;
R3_CHECK_OFFSET(RAY_tdstSector, lNbStaticLights, 0x14);

/* ---- fonctions d'autres modules déjà recompilées sans prototype utilisable ici ----
 * EN: ---- functions of other modules already rewritten with no usable prototype here ---- */
void HIE_fn_vInvalidateAllGlobalMatrices(void);
/* src/isi/isi.h ne peut pas être inclus avec gli.h (GEO_tdstColor défini deux fois) : prototypes repris
 * EN: src/isi/isi.h cannot be included along with gli.h (GEO_tdstColor defined twice): prototypes repeated */
typedef struct ISI_tdstColor ISI_tdstColor;
ISI_tdstColor *ISI_ColGEOToISI(ISI_tdstColor *d_stDst, GEO_tdstColor *d_stSrc, ubiU32 ulNb);
GEO_tdstColor *ISI_ColISIToGEO(GEO_tdstColor *d_stDst, ISI_tdstColor *d_stSrc, ubiU32 ulNb);
void *ISI_fn_dGetVertexRLILODLightMapU(void *hISI, ubiS16 xLOD);
ISI_tdstColor *ISI_fn_dGetVertexRLILOD(void *hISI, ubiS16 xLOD);
ubiS16 ISI_fn_xGetNbVertexRLILOD(void *hISI, ubiS16 xLOD);

/* ---- fonctions d'autres modules pas encore recompilées ----
 * EN: ---- functions of other modules not yet rewritten ---- */
void HIE_fn_vPushMatrix(HIE_tdstSuperObject *hSO);
ACP_tdxBool HIE_fn_bPopMatrix(void);
ACP_tdxBool HIE_fn_bLoadIdentity(void);
void GLI_vResetTableOfActiveLightsForChar(char cReset);
void GLI_vClearListOfLightInViewport(GLD_tdstViewportAttributes *p_stVpt);
void GLI_vAddLightToViewport(GLD_tdstViewportAttributes *p_stVpt, GLI_tdstLight *p_stLight);
void *IPO_fn_hGetPhysicalObject(void *hIPO);
void *IPO_fn_hGetRadiosity(void *hIPO);
void IPO_fn_vSetRadiosity(void *hIPO, void *hISI);
void IPO_fn_vSetRadiosityToArray(void *hIPO, char cParam);
GEO_tdstVisualSet *PO_fn_hGetVisualSet(void *hPO);
void *ISI_fn_hCreateISI(ubiS16 xNbLOD);
void ISI_fn_hCreateISILOD(void *hISI, ubiS16 xLOD, ubiS16 xNbVertex);
void ISI_fn_pCreateISILODLightMapU(void *hISI, ubiS16 xLOD, ubiS16 xNbVertex);
void WaterFx_vReinitObject(GEO_tdstGeometricObject *p_stObj);

/* ---- fonctions du module ---- | EN: ---- module functions ---- */
void RAY_vComputeAllSectorRec(HIE_tdstSuperObject *hSO, int iParam);
void RAY_vComputeAllIPOInSector(HIE_tdstSuperObject *hSO, int iParam);
void RAY_vComputeAllLightMapUInSector(HIE_tdstSuperObject *hSO, int bComputeLightMaps);
void RAY_vComputeGEOLighMaps(GEO_tdstColor *d_stColors, float *d_xLightMapU, ubiS16 xNb);

#endif
