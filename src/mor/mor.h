/*
 * mor.h — module MOR (morphing : interpolation d'un objet physique vers un autre, par canal d'acteur).
 *
 * Les tâches de morphing sont rangées dans un tableau global de 50 entrées de 168 octets (aucun template) :
 * disposition d'après les accès du code, noms supposés.
 */
#ifndef R3_MOR_H
#define R3_MOR_H

#include "../platform/r3_base.h"
#include "../hie/hie.h"
#include "../pla/pla.h"
#include "../geo/geo.h"

#define MOR_C_lMaxMorphTasks 50
#define MOR_C_lMaxMorphVectors 10

/* Types de morphing (ucMorphType) */
#define MOR_C_ucMorphTypeKeepMorphing 3 /* supposé : le canal reste « morphé » même hors intervalle */
#define MOR_C_ucMorphType2 5            /* morphing par MOR_fn_vMorphTo2 */

/* Objet physique (PO_tdstPhysicalObject), seul le premier champ — à déplacer dans src/po */
typedef struct MOR_tdstVisualSet_ {
    MTH_tdxReal xLastDistance;            /* +0x00 supposé */
    ubiS16 xNbLodDefinitions;             /* +0x04 */
    ubiU8 aPad06[2];
    MTH_tdxReal *d_xThresholdTable;       /* +0x08 distances de changement de niveau */
    void **d_p_stLodDefinitions;          /* +0x0c objets géométriques */
} MOR_tdstVisualSet_;

/* Volume englobant (seul le rayon, supposé, est lu ici) */
typedef struct MOR_tdstBoundingVolume_ {
    ubiU8 aUnknown00[0x0c];
    MTH_tdxReal xRadius;                  /* +0x0c supposé */
} MOR_tdstBoundingVolume_;

typedef struct MOR_tdstPhysicalObject_ {
    MOR_tdstVisualSet_ *hVisualSet;       /* +0x00 */
    void *hCollideSet;                    /* +0x04 supposé */
    MOR_tdstBoundingVolume_ *hVisualBoundingVolume;  /* +0x08 supposé */
    MOR_tdstBoundingVolume_ *hCollideBoundingVolume; /* +0x0c supposé ; peut être nul */
} MOR_tdstPhysicalObject_;

/* Objet géométrique (GEO_tdstGeometricObject), seul le nombre de points — vue partielle de src/geo/geo.h */
#ifndef R3_NATIVE
typedef struct MOR_tdstGeometricObject_ {
    ubiU8 aUnknown00[0x24];
    ubiS16 xNbPoints;                     /* +0x24 */
} MOR_tdstGeometricObject_;
#else
/* natif : la vue aux décalages 32 bits lisait le nombre de points dans la moitié haute d'un pointeur (+0x24) ; les
 * contrôles de MOR_fn_xMorphing et MOR_fn_xPrepareMorph comparaient donc des adresses */
typedef GEO_tdstGeometricObject MOR_tdstGeometricObject_;
#endif

/* Objet d'arrivée de MOR_fn_vMorphTo2 : liste de déplacements de points (pas de template ; noms supposés) */
typedef struct MOR_tdstPointDelta {
    ubiS16 xPointIndex;                   /* +0x00 point déplacé */
    ubiU8 aPad02[2];
    MTH3D_tdstVector stDelta;             /* +0x04 déplacement pour une valeur de 1 */
} MOR_tdstPointDelta;

#ifndef R3_NATIVE
typedef struct MOR_tdstDeltaObject {
    ubiU8 aUnknown00[4];
    ubiU32 ulNbDeltas;                    /* +0x04 */
    MOR_tdstPointDelta *d_stDeltas;       /* +0x08 */
} MOR_tdstDeltaObject;
#else
/* Natif : l'objet est désigné par d_p_stLodDefinitions, que le chargeur traduit comme un GEO_tdstGeometricObject ;
 * ses trois mots y occupent les trois premiers pointeurs (8 octets chacun) : le premier mot (un pointeur relogé :
 * l'objet géométrique de départ), le nombre de déplacements (mot non relogé, étendu par zéros), le tableau des
 * déplacements (mots de 4 octets remis dans l'ordre de l'hôte : l'indice de 16 bits se lit en +0). À reprendre si
 * le chargeur apprend à reconnaître ces objets. */
typedef struct MOR_tdstDeltaObject {
    void *p_vUnknown00;
    union {
        ubiU32 ulNbDeltas;
        void *p_vNbDeltasWord;
    };
    MOR_tdstPointDelta *d_stDeltas;
} MOR_tdstDeltaObject;
#endif

/* Tâche de morphing */
typedef struct MOR_stMorphStruct {
    ubiU8 bUsed;                          /* +0x00 tâche en cours */
    HIE_tdstSuperObject *hCharacter;      /* +0x04 acteur */
    ubiS16 xStartObjectIndex;             /* +0x08 index (table d'objets) de l'objet de départ */
    ubiS16 a_xEndObjectIndex[MOR_C_lMaxMorphVectors]; /* +0x0a index des objets d'arrivée de chaque étape */
    ubiU8 ucMorphType;                    /* +0x1e */
    ubiU8 aUnknown1f;
    ubiS32 lUnknown20;                    /* +0x20 paramètre de MOR_fn_xPrepareMorph (rôle inconnu) */
    ubiS16 xChannel;                      /* +0x24 canal de l'acteur */
    ubiU8 ucNbMorphVectors;               /* +0x26 */
    ubiU8 aUnknown27;
    MTH_tdxReal a_xStart[MOR_C_lMaxMorphVectors];   /* +0x28 valeur de départ de chaque étape (supposé) */
    MTH_tdxReal a_xEnd[MOR_C_lMaxMorphVectors];     /* +0x50 valeur d'arrivée */
    MTH_tdxReal a_xCurrent[MOR_C_lMaxMorphVectors]; /* +0x78 valeur courante (part de a_xStart) */
    MOR_tdstPhysicalObject_ *hStartObject; /* +0xa0 objet de départ */
    MOR_tdstPhysicalObject_ *hMorphedObject; /* +0xa4 objet interpolé, placé dans la hiérarchie */
} MOR_stMorphStruct;
R3_CHECK_OFFSET(MOR_stMorphStruct, ucMorphType, 0x1e);
R3_CHECK_OFFSET(MOR_stMorphStruct, xChannel, 0x24);
R3_CHECK_OFFSET(MOR_stMorphStruct, a_xCurrent, 0x78);
R3_CHECK_OFFSET(MOR_stMorphStruct, lUnknown20, 0x20);
R3_CHECK_OFFSET(MOR_stMorphStruct, hMorphedObject, 0xa4);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(MOR_stMorphStruct) == 168, "MOR_stMorphStruct");
#endif

/* Types de super-objet écrits par MOR (ulTypeOfLinkedObject) */
#define MOR_C_ulTypePO 8          /* supposé : objet physique */
#define MOR_C_ulTypeEmpty 1       /* supposé : super-objet vide */

extern MOR_stMorphStruct MOR_g_a_stMorphTasks[MOR_C_lMaxMorphTasks];
void MOR_fn_vRemoveAllMorphedObjects(void);
struct GEO_tdstGeometricObject;
void GLI_DRV_vFreeVertexBuffersForElementsInObject(struct GEO_tdstGeometricObject *hGeo, ubiS32 lMode);

void MOR_fn_vDeletePhysicalObject(MOR_tdstPhysicalObject_ *hPO);
ACP_tdxBool MOR_fn_bRemoveMorphedObjectFromHierarchy(HIE_tdstSuperObject *hSO, MOR_tdstPhysicalObject_ *hOld,
                                                    MOR_tdstPhysicalObject_ *hNew);
void MOR_fn_vRemoveMorph2(HIE_tdstSuperObject *hCharacter);
void MOR_fn_vDoMorph(ubiS16 xTask);
MOR_tdstPhysicalObject_ *MOR_fn_hGetMorphedObject(ubiS16 xTask);
ubiS32 MOR_fn_xGetMorphTaskIndex(HIE_tdstSuperObject *hCharacter, ubiS16 xChannel);
ACP_tdxBool MOR_fn_bIsCharacterMorphed(HIE_tdstSuperObject *hCharacter);
ACP_tdxBool MOR_fn_bIsChannelMorphed(HIE_tdstSuperObject *hCharacter, ubiS16 xChannel);
ubiS32 MOR_fn_xStopMorph(HIE_tdstSuperObject *hCharacter, ubiS16 xChannel);
ubiS32 MOR_fn_xPrepareMorph(HIE_tdstSuperObject *hCharacter, ubiS16 xStartObject, ubiS16 *d_xEndObjects,
                            ubiU8 ucNbSteps, ubiS32 lUnknown, MTH_tdxReal *d_xStart, MTH_tdxReal *d_xEnd,
                            ubiU8 ucMorphType, ubiS16 xChannel);

void MOR_fn_vDeleteGeometricObject(void **p_hGeometricObject);
/* Fonctions d'autres modules pas encore recompilées */
void MOR_fn_vMorphTo(MOR_stMorphStruct *p_stTask);
void MOR_fn_vMorphTo2(MOR_stMorphStruct *p_stTask);
ubiS32 fn_hMorphListIndex(void *hMorphChannelList, ubiU16 uwChannel);
void fn_vRemoveChannelFromMorphList(void *hMorphChannelList, ubiU16 uwChannel);
void fn_vPushAllocModeAccordingToObject(void *p_vObject);
void GAM_fn_vPopAllocMode(void);
ubiS32 GLI_lGetVisualSetNumbertOfLOD(MOR_tdstVisualSet_ *hVisualSet);
void *GLI_hGetVisualSetGeometricForADistance(MOR_tdstVisualSet_ *hVisualSet, MTH_tdxReal xDistance);
MOR_tdstVisualSet_ *GLI_p_stCreateTMPVisualSet(ubiS32 lNbLod);
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucBlockId);
GEO_tdstGeometricObject *MOR_fn_xCopyGeometricObjectForMorph(GEO_tdstGeometricObject *hGeometricObject);
void GEO_vCreateTMPGeometricObject(GEO_tdstGeometricObject **p_p_stObj, ubiS16 xNbPoints, ubiS16 xNbElements);
void GEO_vCreateTMPGeometricObjectWithEdges(GEO_tdstGeometricObject **p_p_stObj, ubiS16 xNbPoints,
                                            ubiS16 xNbElements, ubiS16 xNbEdges);
ubiU8 GLI_DX8_bDuplicateVertexBuffersForElementsInObject(GEO_tdstGeometricObject *p_stDst,
                                                         GEO_tdstGeometricObject *p_stSrc);
void fn_vPutMorphElementInChannel(void *hMorphChannelList, ubiU16 uwChannel, ubiS16 xTask);
void GLI_vApplyChangesToObjectVertices(GEO_tdstGeometricObject *p_stObj, ubiU8 ucFlags);
ubiS32 MOR_fn_xMorphing(HIE_tdstSuperObject *hCharacter, ubiS16 xStartObject, ubiS16 *d_xEndObjects,
                        ubiU8 ucNbSteps, MTH_tdxReal *d_xValues, ubiS16 xChannel, ubiU8 ucMorphType);
ubiS32 MOR_fn_xMorphing2(HIE_tdstSuperObject *hCharacter, ubiS16 xStartObject, ubiS16 *d_xEndObjects,
                         ubiU8 ucNbSteps, MTH_tdxReal *d_xValues, ubiS16 xChannel, ubiU8 ucMorphType);
void GEO_fn_vMorphAddInMainLoop(void);

#endif
