/*
 * sect.h — module SECT (secteurs).
 *
 * Disposition de SECT_tdstSector d'après le code. Le template du portage Mac compte chaque liste ancrée
 * (stListOfStaticLights, stListOfSectorsIn…Interaction, stListOfSoundEvent) pour un seul pointeur, alors
 * qu'une ancre LST2 (premier, dernier, nombre) fait 12 octets : tout ce qui suit la liste des personnages
 * y est décalé. Code : liste des lumières dynamiques à +0x18 (template : +0x10), bornes à +0x60 / +0x6c
 * (template : +0x30), xVirtual +0x7c (+0x4c), h_NextSectorInList +0x8c (+0x5c), cCurrentActivity +0x98
 * (+0x68), cWantedActivity +0x99 (+0x69). cCurrentActivity et cWantedActivity sont lus signés (extsb) :
 * ubiS8 (le template dit ubiU8).
 *
 * EN: sect.h — SECT module (sectors).
 *
 * Layout of SECT_tdstSector based on the code. The Mac port template counts each anchored list
 * (stListOfStaticLights, stListOfSectorsIn…Interaction, stListOfSoundEvent) as a single pointer, whereas an
 * LST2 anchor (first, last, count) is 12 bytes: everything following the character list is shifted there.
 * Code: dynamic light list at +0x18 (template: +0x10), bounds at +0x60 / +0x6c (template: +0x30), xVirtual
 * +0x7c (+0x4c), h_NextSectorInList +0x8c (+0x5c), cCurrentActivity +0x98 (+0x68), cWantedActivity +0x99
 * (+0x69). cCurrentActivity and cWantedActivity are read signed (extsb): ubiS8 (the template says ubiU8).
 */
#ifndef R3_SECT_H
#define R3_SECT_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../hie/hie.h"
#include "../geo/geo.h"

/* défini dans src/gli/gli.h (même étiquette) | EN: defined in src/gli/gli.h (same tag) */
typedef struct GLI_tdstLight GLI_tdstLight;

typedef struct SECT_tdstListOfSOCharacters SECT_tdstListOfSOCharacters;
typedef struct SECT_tdstListOfDNMLights SECT_tdstListOfDNMLights;

/* Ancres LST2 (liste doublement chaînée avec père) | EN: LST2 anchors (doubly linked list with father) */
typedef struct SECT_tdstAnchorOfSOCharacters {
    SECT_tdstListOfSOCharacters *hFirstElement;      /* +0x00 */
    SECT_tdstListOfSOCharacters *hLastElement;       /* +0x04 */
    ubiS32 lNumberOfElements;                        /* +0x08 */
} SECT_tdstAnchorOfSOCharacters;

typedef struct SECT_tdstAnchorOfDNMLights {
    SECT_tdstListOfDNMLights *hFirstElement;         /* +0x00 */
    SECT_tdstListOfDNMLights *hLastElement;          /* +0x04 */
    ubiS32 lNumberOfElements;                        /* +0x08 */
} SECT_tdstAnchorOfDNMLights;

struct SECT_tdstListOfSOCharacters {
    HIE_tdstSuperObject *hPointerOfCharacter;        /* +0x00 */
    SECT_tdstListOfSOCharacters *hNextBrother;       /* +0x04 */
    SECT_tdstListOfSOCharacters *hPrevBrother;       /* +0x08 */
    SECT_tdstAnchorOfSOCharacters *hFather;          /* +0x0c */
};
R3_CHECK_OFFSET(SECT_tdstListOfSOCharacters, hFather, 0x0c);

struct SECT_tdstListOfDNMLights {
    GLI_tdstLight *hDNMLights;                       /* +0x00 */
    SECT_tdstListOfDNMLights *hNextBrother;          /* +0x04 */
    SECT_tdstListOfDNMLights *hPrevBrother;          /* +0x08 */
    SECT_tdstAnchorOfDNMLights *hFather;             /* +0x0c */
};
R3_CHECK_OFFSET(SECT_tdstListOfDNMLights, hFather, 0x0c);

/* Liste statique des lumières d'un secteur (stListOfStaticLights) : nœuds de 8 octets (lumière, suivant), sans
 * précédent ni père, comme les autres listes statiques du secteur. Lecture : SECT_fn_vSendFogToViewport,
 * SCT_fn_vSendSectorToViewportDynamic (seuls +0x00 et +0x04 sont lus) ; dans les données, chaque nœud est suivi
 * de 8 octets par le suivant (ou par sa lumière, GLI_tdstLight, quand elle est rangée juste après).
 * EN: Static list of a sector's lights (stListOfStaticLights): 8-byte nodes (light, next), with no previous or
 * father, like the other static lists of the sector. Reading: SECT_fn_vSendFogToViewport,
 * SCT_fn_vSendSectorToViewportDynamic (only +0x00 and +0x04 are read); in the data, each node is followed
 * by 8 bytes by the next one (or by its light, GLI_tdstLight, when it is stored right after). */
typedef struct SECT_tdstStaticLightNode {
    GLI_tdstLight *hLight;                           /* +0x00 */
    struct SECT_tdstStaticLightNode *hNextBrother;   /* +0x04 */
} SECT_tdstStaticLightNode;
R3_CHECK_OFFSET(SECT_tdstStaticLightNode, hNextBrother, 0x04);

typedef struct SECT_tdstAnchorOfStaticLights {
    SECT_tdstStaticLightNode *hFirstElement;         /* +0x00 */
    SECT_tdstStaticLightNode *hLastElement;          /* +0x04 */
    ubiS32 lNumberOfElements;                        /* +0x08 */
} SECT_tdstAnchorOfStaticLights;

/* Nœud des listes d'interaction graphique d'un secteur (stListOfSectorsInGraphicInteraction, +0x24) :
 * le super-objet du secteur voisin est à +4, le suivant à +8
 * EN: Node of a sector's graphic interaction lists (stListOfSectorsInGraphicInteraction, +0x24): the
 * superobject of the neighboring sector is at +4, the next one at +8 */
typedef struct SCT_tdstGraphicInteractionNode {
    ubiU8 aUnknown00[2];                              /* +0x00 */
    ubiU8 ucInteractionType;                          /* +0x02 type d'interaction (supposé ; 2 : fin du
                                                         parcours dans fn_vComputeCollideResult)
                                                         EN: +0x02 interaction type (assumed; 2: end of the
                                                         traversal in fn_vComputeCollideResult) */
    ubiU8 ucUnknown03;                                /* +0x03 */
    HIE_tdstSuperObject *hSector;                     /* +0x04 */
    struct SCT_tdstGraphicInteractionNode *pNext;     /* +0x08 */
} SCT_tdstGraphicInteractionNode;

/* Nœud des listes d'interaction de collision et d'activité (stListOfSectorsInCollisionInteraction,
 * stListOfSectorsInActivityInteraction) : super-objet du secteur voisin, suivant
 * EN: Node of the collision and activity interaction lists (stListOfSectorsInCollisionInteraction,
 * stListOfSectorsInActivityInteraction): superobject of the neighboring sector, next */
typedef struct SECT_tdstSectorInteractionNode {
    HIE_tdstSuperObject *hSector;                    /* +0x00 */
    struct SECT_tdstSectorInteractionNode *hNextBrother; /* +0x04 */
} SECT_tdstSectorInteractionNode;

/* Ancre de ces listes (premier, dernier, nombre) | EN: Anchor of these lists (first, last, count) */
typedef struct SECT_tdstAnchorOfSectorInteractions {
    SECT_tdstSectorInteractionNode *hFirstElement;   /* +0x00 */
    SECT_tdstSectorInteractionNode *hLastElement;    /* +0x04 */
    ubiS32 lNumberOfElements;                        /* +0x08 */
} SECT_tdstAnchorOfSectorInteractions;

/* Nœud de la liste d'interaction sonore (stListOfSectorsInSoundInteraction)
 * EN: Node of the sound interaction list (stListOfSectorsInSoundInteraction) */
typedef struct SECT_tdstSoundInteractionNode {
    HIE_tdstSuperObject *hSector;                    /* +0x00 */
    ubiS32 lVolume;                                  /* +0x04 nul : secteur inaudible (supposé)
                                                      * EN: +0x04 zero: sector inaudible (assumed) */
    struct SECT_tdstSoundInteractionNode *hNextBrother; /* +0x08 */
} SECT_tdstSoundInteractionNode;

typedef struct SECT_tdstAnchorOfSoundInteractions {
    SECT_tdstSoundInteractionNode *hFirstElement;    /* +0x00 */
    SECT_tdstSoundInteractionNode *hLastElement;     /* +0x04 */
    ubiU32 ulNumberOfElements;                       /* +0x08 */
} SECT_tdstAnchorOfSoundInteractions;

/* Nœud de la liste des événements sonores (stListOfSoundEvent)
 * EN: Node of the sound event list (stListOfSoundEvent) */
typedef struct SECT_tdstSoundEventNode {
    HIE_tdstSuperObject *hSectorFrom;                /* +0x00 secteur d'où l'on vient (NULL : tous)
                                                      * EN: +0x00 sector we come from (NULL: all) */
    union {                                          /* +0x04 identifiant dans le fichier, adresse de l'événement
                                                        sonore après la retouche du chargement
                                                        (SND_fn_pstGetBlockEventFromId, d_ulSoundEventOffsets)
                                                        EN: +0x04 identifier in the file, address of the sound
                                                        event after the loading touch-up
                                                        (SND_fn_pstGetBlockEventFromId, d_ulSoundEventOffsets) */
        ubiS32 lSoundEvent;
        void *hSoundEvent;
    };
    struct SECT_tdstSoundEventNode *hNextBrother;    /* +0x08 */
} SECT_tdstSoundEventNode;

typedef struct SECT_tdstAnchorOfSoundEvents {
    SECT_tdstSoundEventNode *hFirstElement;          /* +0x00 */
    SECT_tdstSoundEventNode *hLastElement;           /* +0x04 */
    ubiS32 lNumberOfElements;                        /* +0x08 */
} SECT_tdstAnchorOfSoundEvents;

/* Les listes de +0x30 à +0x60 sont des ancres typées (st…Interactions, stSoundEvents) ; les noms d'origine
 * (tableaux de 12 octets) restent en union le temps que les modules qui les convertissent encore à la main (ai_engine,
 * cam, col, gam, hie, soundobj) passent aux champs typés.
 * EN: The lists from +0x30 to +0x60 are typed anchors (st…Interactions, stSoundEvents); the original names
 * (12-byte arrays) remain in a union until the modules that still convert them by hand (ai_engine, cam,
 * col, gam, hie, soundobj) move to the typed fields. */
typedef struct SECT_tdstSector {
    SECT_tdstAnchorOfSOCharacters stListOfCharacters;  /* +0x00 */
    SECT_tdstAnchorOfStaticLights stListOfStaticLights; /* +0x0c ancre de liste statique (nœuds de 8 octets)
                                                         * EN: +0x0c static list anchor (8-byte nodes) */
    SECT_tdstAnchorOfDNMLights stListOfDNMLights;    /* +0x18 */
    SCT_tdstGraphicInteractionNode *hFirstGraphicInteraction; /* +0x24 ancre stListOfSectorsInGraphicInteraction
                                                               * EN: +0x24 anchor stListOfSectorsInGraphicInteraction */
    SCT_tdstGraphicInteractionNode *hLastGraphicInteraction;  /* +0x28 */
    ubiS32 lNbGraphicInteraction;                    /* +0x2c */
    union {
        SECT_tdstAnchorOfSectorInteractions stCollisionInteractions; /* +0x30 */
        ubiU8 stListOfSectorsInCollisionInteraction[12];
    };
    union {
        SECT_tdstAnchorOfSectorInteractions stActivityInteractions;  /* +0x3c */
        ubiU8 stListOfSectorsInActivityInteraction[12];
    };
    union {
        SECT_tdstAnchorOfSoundInteractions stSoundInteractions;      /* +0x48 */
        ubiU8 stListOfSectorsInSoundInteraction[12];
    };
    union {
        SECT_tdstAnchorOfSoundEvents stSoundEvents;                  /* +0x54 */
        ubiU8 stListOfSoundEvent[12];
    };
    MTH3D_tdstVector stMinPoint;                     /* +0x60 stMinMaxPoints[0] */
    MTH3D_tdstVector stMaxPoint;                     /* +0x6c stMinMaxPoints[1] */
    MTH_tdxReal xZFar;                               /* +0x78 */
    ubiU8 xVirtual;                                  /* +0x7c */
    ubiU8 cCameraType;                               /* +0x7d */
    ubiU8 cCounter;                                  /* +0x7e */
    ubiU8 cPriority;                                 /* +0x7f */
    void *pSkyVisualMaterial;                        /* +0x80 */
    ubiU8 FogIntensity;                              /* +0x84 */
    ubiU8 aAlign85[3];                               /* alignement | EN: alignment */
    HIE_tdstSuperObject *h_PreviousSectorInList;     /* +0x88 */
    HIE_tdstSuperObject *h_NextSectorInList;         /* +0x8c */
    ubiS32 lModifierMulIntensity;                    /* +0x90 */
    ubiS32 lModifierAddIntensity;                    /* +0x94 */
    ubiS8 cCurrentActivity;                          /* +0x98 */
    ubiS8 cWantedActivity;                           /* +0x99 */
    ubiU8 ucInList;                                  /* +0x9a */
    ubiU8 ucAlign9b;                                 /* alignement | EN: alignment */
    ubiS32 lTransitionValue;                         /* +0x9c mis de côté dans GAM_g_lTransitionSectorValue
                                                        (fn_vInitTransitionHierarchy ; rôle inconnu)
                                                        EN: +0x9c set aside in GAM_g_lTransitionSectorValue
                                                        (fn_vInitTransitionHierarchy; role unknown) */
    union {                                          /* +0xa0 musique de la transition (fn_vInitTransitionHierarchy :
                                                        SND_fn_s32SendRequestSound) : identifiant dans le fichier
                                                        (0xffffffff : aucune), adresse de l'événement sonore après la
                                                        retouche du chargement (SND_fn_pstGetBlockEventFromId,
                                                        d_ulSoundEventOffsets)

                                                        EN: +0xa0 transition music (fn_vInitTransitionHierarchy:
                                                        SND_fn_s32SendRequestSound): identifier in the file
                                                        (0xffffffff: none), address of the sound event after the
                                                        loading touch-up (SND_fn_pstGetBlockEventFromId,
                                                        d_ulSoundEventOffsets) */
        ubiS32 lMusicEvent;
        void *hMusicEvent;
    };
} SECT_tdstSector;
R3_CHECK_OFFSET(SECT_tdstSector, stListOfDNMLights, 0x18);
R3_CHECK_OFFSET(SECT_tdstSector, stCollisionInteractions, 0x30);
R3_CHECK_OFFSET(SECT_tdstSector, stActivityInteractions, 0x3c);
R3_CHECK_OFFSET(SECT_tdstSector, stSoundInteractions, 0x48);
R3_CHECK_OFFSET(SECT_tdstSector, stSoundEvents, 0x54);
R3_CHECK_OFFSET(SECT_tdstSector, stMinPoint, 0x60);
R3_CHECK_OFFSET(SECT_tdstSector, stMaxPoint, 0x6c);
R3_CHECK_OFFSET(SECT_tdstSector, xVirtual, 0x7c);
R3_CHECK_OFFSET(SECT_tdstSector, h_NextSectorInList, 0x8c);
R3_CHECK_OFFSET(SECT_tdstSector, cCurrentActivity, 0x98);
R3_CHECK_OFFSET(SECT_tdstSector, cWantedActivity, 0x99);
R3_CHECK_OFFSET(SECT_tdstSector, lTransitionValue, 0x9c);
R3_CHECK_OFFSET(SECT_tdstSector, lMusicEvent, 0xa0);

/* Le super-objet d'un secteur pointe vers son SECT_tdstSector (hLinkedObject)
 * EN: The superobject of a sector points to its SECT_tdstSector (hLinkedObject) */
#define SECT_M_Sector(hSO) ((SECT_tdstSector *)(hSO)->hLinkedObject)

ACP_tdxBool SECT_fn_bIsInBorderBox(MTH3D_tdstVector *p_stPoint, SECT_tdstSector *p_stSector);
ACP_tdxBool SECT_fn_bIsSectorNewlyActive(HIE_tdstSuperObject *hSO);
ACP_tdxBool SECT_fn_bIsSectorNewlyInactive(HIE_tdstSuperObject *hSO);
ACP_tdxBool SECT_fn_bIsThisSectorVirtual(HIE_tdstSuperObject *hSO);
HIE_tdstSuperObject *SECT_fn_hGetActiveSectorListNext(HIE_tdstSuperObject *hSO);
MTH3D_tdstVector *SECT_fn_p_stGetMaxPointInBorder(SECT_tdstSector *p_stSector);
MTH3D_tdstVector *SECT_fn_p_stGetMinPointInBorder(SECT_tdstSector *p_stSector);
void SECT_fn_vActivateSector(HIE_tdstSuperObject *hSO);
void SECT_fn_vDesactivateSector(HIE_tdstSuperObject *hSO);
void SECT_fn_vAddHeadCharListNode(HIE_tdstSuperObject *hSO, SECT_tdstListOfSOCharacters *hNode);
void SECT_fn_vAddTailCharListNode(HIE_tdstSuperObject *hSO, SECT_tdstListOfSOCharacters *hNode);
void SECT_fn_vAddTailDNMLightsListNode(HIE_tdstSuperObject *hSO, SECT_tdstListOfDNMLights *hNode);
void SECT_fn_vIsolateDNMLightsListNode(SECT_tdstListOfDNMLights *hNode);
void SECT_fn_vSetHandleOfLightsInDNMLightsList(SECT_tdstListOfDNMLights *hNode, GLI_tdstLight *hLight);
void SECT_fn_vGetCenterOfBorder(SECT_tdstSector *p_stSector, MTH3D_tdstVector *p_stCenter);
void SECT_fn_vGetMaxPointInBorder(SECT_tdstSector *p_stSector, MTH3D_tdstVector *p_stPoint);
void SECT_fn_vGetMinPointInBorder(SECT_tdstSector *p_stSector, MTH3D_tdstVector *p_stPoint);

/* ---- Fonctions d'autres modules pas encore recompilées (ou dont l'en-tête est incompatible) ----
 * EN: ---- Functions of other modules not yet rewritten (or whose header is incompatible) ---- */

/* à déplacer dans src/gld | EN: to be moved to src/gld */
typedef struct GLD_tdstViewportAttributes_ GLD_tdstViewportAttributes;

/* Couleur RVBA : GEO_tdstColor (src/geo/geo.h) ; sect.h et gli.h s'incluent ensemble
 * EN: RGBA color: GEO_tdstColor (src/geo/geo.h); sect.h and gli.h can be included together */
typedef GEO_tdstColor SECT_tdstColor;

void GLI_vFogOn(void);
void GLI_vFogOff(void);
void GLI_vSetFog2(MTH_tdxReal xBlendNear, MTH_tdxReal xNear, MTH_tdxReal xBlendFar, MTH_tdxReal xFar,
                  MTH_tdxReal xInfinite, SECT_tdstColor *p_stColor);
ubiS32 GLI_lGetLightType(GLI_tdstLight *p_stLight);
void GLI_xGetLightColor(GLI_tdstLight *p_stLight, SECT_tdstColor *p_stColor);
MTH_tdxReal GLI_fn_xFogGetInfinite(GLI_tdstLight *p_stLight);
MTH_tdxReal GLI_fn_xFogGetFar(GLI_tdstLight *p_stLight);
MTH_tdxReal GLI_fn_xFogGetBlendFar(GLI_tdstLight *p_stLight);
MTH_tdxReal GLI_fn_xFogGetNear(GLI_tdstLight *p_stLight);
MTH_tdxReal GLI_fn_xFogGetBlendNear(GLI_tdstLight *p_stLight);
ubiU8 GLI_ucGetObjectLighted(GLI_tdstLight *p_stLight);
void GLI_vAddCartoonLight(GLI_tdstLight *p_stLight);
void GLI_vAddLightToViewport(GLD_tdstViewportAttributes *p_stVpt, GLI_tdstLight *p_stLight);
void GLI_vSendAGOLightsToViewport(GLD_tdstViewportAttributes *p_stVpt);
ACP_tdxBool fn_bIsTransitionInProgress(void);
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);

/* ---- SECT (vague 2) ---- | EN: ---- SECT (wave 2) ---- */
void SECT_fnvInitGlobalsForActivity(void);
HIE_tdstSuperObject *SECT_fn_hGetActiveSectorListHead(void);
void SECT_fn_vRemoveSectorFromList(HIE_tdstSuperObject *hSO);
void SECT_fn_vAddSectorInList(HIE_tdstSuperObject *hSO);
void SECT_fn_vInitActivationSector(HIE_tdstSuperObject *hFatherSector);
HIE_tdstSuperObject *SECT_fn_hResolveSectorNextActivity(HIE_tdstSuperObject *hSO);
ubiS8 SECT_fn_cSetWantedActivity(HIE_tdstSuperObject *hSO, ubiS8 cActivity);
SECT_tdstListOfDNMLights *SECT_fn_hCreateElementLstDNMLights(void);
void SECT_fn_vSendFogToViewport(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *hSO);
void SECT_fn_vSendDynamicLightsFromWhereIAmToViewport(GLD_tdstViewportAttributes *p_stVpt,
                                                      HIE_tdstSuperObject *hSO);

#endif
