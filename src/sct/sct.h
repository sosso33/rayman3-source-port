/*
 * sct.h — module SCT : affichage des secteurs (envoi au viewport, portails, miroirs) et changement de secteur.
 * Secteurs : SECT_tdstSector de src/sect/sect.h (lecture seule).
 */
#ifndef R3_SCT_H
#define R3_SCT_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../hie/hie.h"
#include "../sect/sect.h"
#include "../col/col.h"

/* Nœud des listes d'interaction graphique d'un secteur (stListOfSectorsInGraphicInteraction, +0x24) :
 * le super-objet du secteur voisin est à +4, le suivant à +8 (à déplacer dans src/sect) */
typedef struct SCT_tdstGraphicInteractionNode {
    void *pUnknown00;                                 /* +0x00 */
    HIE_tdstSuperObject *hSector;                     /* +0x04 */
    struct SCT_tdstGraphicInteractionNode *pNext;     /* +0x08 */
} SCT_tdstGraphicInteractionNode;

/* Nœud des listes d'interaction de collision (stListOfSectorsInCollisionInteraction, +0x30) :
 * super-objet à +0, suivant à +4 (à déplacer dans src/sect) */
typedef struct SCT_tdstCollisionInteractionNode {
    HIE_tdstSuperObject *hSector;                     /* +0x00 */
    struct SCT_tdstCollisionInteractionNode *pNext;   /* +0x04 */
} SCT_tdstCollisionInteractionNode;

/* Vue des listes d'interaction d'un secteur : ancres (premier, dernier, nombre) (à déplacer dans src/sect) */
typedef struct SCT_tdstSectorInteractions {
    ubiU8 aUnknown00[0x24];
    SCT_tdstGraphicInteractionNode *hFirstGraphic;    /* +0x24 */
    SCT_tdstGraphicInteractionNode *hLastGraphic;     /* +0x28 */
    ubiS32 lNbGraphic;                                /* +0x2c */
    SCT_tdstCollisionInteractionNode *hFirstCollision; /* +0x30 */
    SCT_tdstCollisionInteractionNode *hLastCollision; /* +0x34 */
    ubiS32 lNbCollision;                              /* +0x38 */
} SCT_tdstSectorInteractions;
R3_CHECK_OFFSET(SCT_tdstSectorInteractions, lNbGraphic, 0x2c);
R3_CHECK_OFFSET(SCT_tdstSectorInteractions, lNbCollision, 0x38);

/* Bits de lDrawModeMask (HIE_tdstSuperObject +0x2c) */
#define SCT_C_DrawMask_NoMirror 0x10000000        /* pas de miroir dans le secteur (supposé) */
#define SCT_C_DrawMask_Visible 0x00200000         /* personnage affiché (supposé) */
#define SCT_C_DrawMask_Lighted 0x00008000         /* éclairé par les lumières statiques (supposé) */
/* Bit de ulTypeOfLinkedObject : portail */
#define SCT_C_Type_Portal 0x40
/* Bit de ulFlags : secteur toujours envoyé (supposé) */
#define SCT_C_Flag_AlwaysSendStatic 0x800
/* Bit des « custom bits » du jeu standard : personnage toujours affiché (supposé) */
#define SCT_C_CustomBit_AlwaysDisplay 0x00100000
/* Bits de GLI_ucGetObjectLighted */
#define SCT_C_ucLightLightsObjects 0x02
#define SCT_C_ucLightIsCartoon 0x04

/* ---- fonctions d'autres modules déjà recompilées sans prototype dans leur en-tête ---- */
void GEO_xReinitZFarTransparencyLevel(void);
void GEO_vSetZFarTransparencyZone(MTH_tdxReal xZone);
void GEO_vSetZFar(MTH_tdxReal xZFar);

/* ---- fonctions d'autres modules pas encore recompilées ---- */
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

/* ---- fonctions du module ---- */
void SCT_fn_vDoPreClippingForPortal(HIE_tdstSuperObject *hSO);

#endif
