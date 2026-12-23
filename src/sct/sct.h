/*
 * sct.h — module SCT : affichage des secteurs (envoi au viewport, portails, miroirs) et changement de secteur.
 * Secteurs : SECT_tdstSector de src/sect/sect.h (lecture seule).
 * EN: sct.h — SCT module: display of sectors (sending to the viewport, portals, mirrors) and sector change.
 * Sectors: SECT_tdstSector of src/sect/sect.h (read only).
 */
#ifndef R3_SCT_H
#define R3_SCT_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../hie/hie.h"
#include "../sect/sect.h"
#include "../col/col.h"
#include "../geo/geo.h"

/* Nœud des listes d'interaction graphique : SCT_tdstGraphicInteractionNode (src/sect/sect.h)
 * EN: Node of the graphic interaction lists: SCT_tdstGraphicInteractionNode (src/sect/sect.h) */

/* Nœud des listes d'interaction de collision (stListOfSectorsInCollisionInteraction, +0x30) :
 * super-objet à +0, suivant à +4 (à déplacer dans src/sect)
 * EN: Node of the collision interaction lists (stListOfSectorsInCollisionInteraction, +0x30): superobject at
 * +0, next at +4 (to be moved to src/sect) */
typedef struct SCT_tdstCollisionInteractionNode {
    HIE_tdstSuperObject *hSector;                     /* +0x00 */
    struct SCT_tdstCollisionInteractionNode *pNext;   /* +0x04 */
} SCT_tdstCollisionInteractionNode;

/* Vue des listes d'interaction d'un secteur : ancres (premier, dernier, nombre) (à déplacer dans src/sect)
 * EN: View of a sector's interaction lists: anchors (first, last, count) (to be moved to src/sect) */
typedef struct SCT_tdstSectorInteractions {
#ifndef R3_NATIVE
    ubiU8 aUnknown00[0x24];
#else
    struct { void *hFirst, *hLast; ubiS32 lNumber; } a_stAnchors00[3]; /* ancres de SECT_tdstSector (natif : pointeurs
                                                 de 8 octets, mêmes décalages que src/sect/sect.h)
                                                 EN: anchors of SECT_tdstSector (native: 8-byte
                                                 pointers, same offsets as src/sect/sect.h) */
#endif
    SCT_tdstGraphicInteractionNode *hFirstGraphic;    /* +0x24 */
    SCT_tdstGraphicInteractionNode *hLastGraphic;     /* +0x28 */
    ubiS32 lNbGraphic;                                /* +0x2c */
    SCT_tdstCollisionInteractionNode *hFirstCollision; /* +0x30 */
    SCT_tdstCollisionInteractionNode *hLastCollision; /* +0x34 */
    ubiS32 lNbCollision;                              /* +0x38 */
} SCT_tdstSectorInteractions;
R3_CHECK_OFFSET(SCT_tdstSectorInteractions, lNbGraphic, 0x2c);
R3_CHECK_OFFSET(SCT_tdstSectorInteractions, lNbCollision, 0x38);

/* Bits de lDrawModeMask (HIE_tdstSuperObject +0x2c) | EN: Bits of lDrawModeMask (HIE_tdstSuperObject +0x2c) */
#define SCT_C_DrawMask_NoMirror 0x10000000        /* pas de miroir dans le secteur (supposé)
                                                   * EN: no mirror in the sector (assumed) */
#define SCT_C_DrawMask_Visible 0x00200000         /* personnage affiché (supposé) | EN: character displayed (assumed) */
#define SCT_C_DrawMask_Lighted 0x00008000         /* éclairé par les lumières statiques (supposé)
                                                   * EN: lit by the static lights (assumed) */
/* Bit de ulTypeOfLinkedObject : portail | EN: Bit of ulTypeOfLinkedObject: portal */
#define SCT_C_Type_Portal 0x40
/* Bit de ulFlags : secteur toujours envoyé (supposé) | EN: Bit of ulFlags: sector always sent (assumed) */
#define SCT_C_Flag_AlwaysSendStatic 0x800
/* Bit des « custom bits » du jeu standard : personnage toujours affiché (supposé)
 * EN: Bit of the standard game's "custom bits": character always displayed (assumed) */
#define SCT_C_CustomBit_AlwaysDisplay 0x00100000
/* Bits de GLI_ucGetObjectLighted | EN: Bits of GLI_ucGetObjectLighted */
#define SCT_C_ucLightLightsObjects 0x02
#define SCT_C_ucLightIsCartoon 0x04

/* ---- fonctions d'autres modules déjà recompilées sans prototype dans leur en-tête ----
 * EN: ---- functions of other modules already rewritten without a prototype in their header ---- */
void GEO_xReinitZFarTransparencyLevel(void);
void GEO_vSetZFarTransparencyZone(MTH_tdxReal xZone);
void GEO_vSetZFar(MTH_tdxReal xZFar);

/* ---- fonctions d'autres modules pas encore recompilées ----
 * EN: ---- functions of other modules not yet rewritten ---- */
void GLI_vResetTableOfActiveLightsForChar(char cReset);
void GLI_vPopLightsInViewport(GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulNbLights);
MTH_tdxReal fn_xGetSectorZFar(HIE_tdstSuperObject *hSector);
ubiU32 fn_ulStandardGameGetCustomBitsSO(HIE_tdstSuperObject *hSO);
void HIE_fn_vSendCharacterToViewport(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *hSO,
                                     ubiS32 lDrawMask, ubiS32 lParam);
void SHW_fn_vDrawShadow(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *hSO,
                        HIE_tdstSuperObject *hSector, ubiS32 lDrawMask);
ubiS32 GEO_lCullingBox(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stMin, MTH3D_tdstVector *p_stMax,
                       ubiS32 lParam);
void HIE_fn_vSendStaticWorldToViewport(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *hSO,
                                       ubiS32 lDrawMask, ubiS32 lCulling);
void SCT_fn_vPreClippingForOnePortal(HIE_tdstSuperObject *hPortal);
void HIE_fn_hFindAllMirrorsInHierarchy(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *hSO,
                                       HIE_tdstSuperObject **a_hMirrorSO, void **a_hMirrorGeo, ubiS16 *p_wNb,
                                       ubiS16 wMax);
ubiU8 Erm_fn_ucInitErrMsg(void);
HIE_tdstSuperObject *SECT_fn_hResearchInWhatSectorIAm(HIE_tdstSuperObject *hFatherSector, MTH3D_tdstVector *p_stPoint);

/* Jeu visuel (vue partielle de GEO_tdstVisualSet de src/gli/gli.h, qui ne s'inclut pas avec sect.h)
 * EN: Visual set (partial view of GEO_tdstVisualSet of src/gli/gli.h, which cannot be included along with
 * sect.h) */
typedef struct SCT_tdstVisualSetView_ {
    ubiU8 aUnknown00[6];
    ubiS16 xType;                                     /* +0x06 0 : niveaux de détail | EN: +0x06 0: levels of detail */
    ubiU8 aUnknown08[4];
    GEO_tdstGeometricObject **d_p_stLodDefinitions;   /* +0x0c */
} SCT_tdstVisualSetView_;

void *fn_hGetPortalCamera(void *hIPO);
HIE_tdstSuperObject *GAM_fn_hGetCurrentSector(HIE_tdstSuperObject *hCharacter);
void *IPO_fn_hGetPhysicalObject(void *hIPO);
SCT_tdstVisualSetView_ *PO_fn_hGetVisualSet(void *hPO);
ubiS32 GEO_lGetIndexedTriangleNbFaces(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem);
void GEO_vGetFaceOfIndexedTriangles(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xFace, ubiS16 *p_xA,
                                    ubiS16 *p_xB, ubiS16 *p_xC);
void GEO_vSetElementVisibleInPortalFlag(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiU8 ucFlag);
void GEO_vGetPointOfObject(GEO_tdstGeometricObject *p_stObj, MTH3D_tdstVector *p_stPoint, ubiS16 xIndex);

/* ---- fonctions du module ---- | EN: ---- module functions ---- */
void SCT_fn_vDoPreClippingForPortal(HIE_tdstSuperObject *hSO);
void SCT_fn_vFindAllMirrorsInVisibleSector(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *hSector,
                                           HIE_tdstSuperObject **a_hMirrorSO, void **a_hMirrorGeo,
                                           HIE_tdstSuperObject **a_hMirrorSector, ubiS16 *p_wNbMirrors);
void SCT_fn_vGetSymMatrixOfCameraInMirror(MAT_tdstTransformation *p_stMatrix, MAT_tdstTransformation *p_stResult,
                                          MTH3D_tdstVector *p_stPosition, MTH3D_tdstVector *p_stNormal,
                                          MTH3D_tdstVector *p_stPlanePoint);
void SCT_fn_vSendSectorWhereIAmToViewportWithMirror(MTH3D_tdstVector *p_stCameraPos, ubiS16 swDevice,
                                                    ubiS16 swViewport, GLD_tdstViewportAttributes *p_stVpt,
                                                    HIE_tdstSuperObject *hSector, ubiS32 lDrawMask);

#endif
