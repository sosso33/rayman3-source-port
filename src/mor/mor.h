/*
 * mor.h — module MOR (morphing : interpolation d'un objet physique vers un autre, par canal d'acteur).
 *
 * Les tâches de morphing sont rangées dans un tableau global de 50 entrées de 168 octets (aucun template) :
 * disposition d'après les accès du code, noms supposés.
 *
 * EN: mor.h — MOR module (morphing: interpolation of a physical object toward another, per actor channel).
 *
 * The morph tasks are stored in a global array of 50 entries of 168 bytes (no template): layout based on
 * the code's accesses, names assumed.
 */
#ifndef R3_MOR_H
#define R3_MOR_H

#include "../platform/r3_base.h"
#include "../hie/hie.h"
#include "../pla/pla.h"
#include "../geo/geo.h"

#define MOR_C_lMaxMorphTasks 50
#define MOR_C_lMaxMorphVectors 10

/* Types de morphing (ucMorphType) | EN: Morph types (ucMorphType) */
#define MOR_C_ucMorphTypeKeepMorphing 3 /* supposé : le canal reste « morphé » même hors intervalle
                                         * EN: assumed: the channel stays "morphed" even out of range */
#define MOR_C_ucMorphType2 5            /* morphing par MOR_fn_vMorphTo2 | EN: morphing by MOR_fn_vMorphTo2 */

/* Objet physique (PO_tdstPhysicalObject), seul le premier champ — à déplacer dans src/po
 * EN: Physical object (PO_tdstPhysicalObject), first field only — to be moved to src/po */
typedef struct MOR_tdstVisualSet_ {
    MTH_tdxReal xLastDistance;            /* +0x00 supposé | EN: +0x00 assumed */
    ubiS16 xNbLodDefinitions;             /* +0x04 */
    ubiU8 aPad06[2];
    MTH_tdxReal *d_xThresholdTable;       /* +0x08 distances de changement de niveau
                                           * EN: +0x08 level switching distances */
    void **d_p_stLodDefinitions;          /* +0x0c objets géométriques | EN: +0x0c geometric objects */
} MOR_tdstVisualSet_;

/* Volume englobant (seul le rayon, supposé, est lu ici)
 * EN: Bounding volume (only the radius, assumed, is read here) */
typedef struct MOR_tdstBoundingVolume_ {
    ubiU8 aUnknown00[0x0c];
    MTH_tdxReal xRadius;                  /* +0x0c supposé | EN: +0x0c assumed */
} MOR_tdstBoundingVolume_;

typedef struct MOR_tdstPhysicalObject_ {
    MOR_tdstVisualSet_ *hVisualSet;       /* +0x00 */
    void *hCollideSet;                    /* +0x04 supposé | EN: +0x04 assumed */
    MOR_tdstBoundingVolume_ *hVisualBoundingVolume;  /* +0x08 supposé | EN: +0x08 assumed */
    MOR_tdstBoundingVolume_ *hCollideBoundingVolume; /* +0x0c supposé ; peut être nul
                                                      * EN: +0x0c assumed; may be null */
} MOR_tdstPhysicalObject_;

/* Objet géométrique (GEO_tdstGeometricObject), seul le nombre de points — vue partielle de src/geo/geo.h
 * EN: Geometric object (GEO_tdstGeometricObject), point count only — partial view of src/geo/geo.h */
#ifndef R3_NATIVE
typedef struct MOR_tdstGeometricObject_ {
    ubiU8 aUnknown00[0x24];
    ubiS16 xNbPoints;                     /* +0x24 */
} MOR_tdstGeometricObject_;
#else
/* natif : la vue aux décalages 32 bits lisait le nombre de points dans la moitié haute d'un pointeur (+0x24) ; les
 * contrôles de MOR_fn_xMorphing et MOR_fn_xPrepareMorph comparaient donc des adresses
 * EN: native: the view with 32-bit offsets read the point count in the upper half of a pointer (+0x24); the
 * checks of MOR_fn_xMorphing and MOR_fn_xPrepareMorph were therefore comparing addresses */
typedef GEO_tdstGeometricObject MOR_tdstGeometricObject_;
#endif

/* Objet d'arrivée de MOR_fn_vMorphTo2 : liste de déplacements de points (pas de template ; noms supposés)
 * EN: End object of MOR_fn_vMorphTo2: list of point displacements (no template; names assumed) */
typedef struct MOR_tdstPointDelta {
    ubiS16 xPointIndex;                   /* +0x00 point déplacé | EN: +0x00 displaced point */
    ubiU8 aPad02[2];
    MTH3D_tdstVector stDelta;             /* +0x04 déplacement pour une valeur de 1
                                           * EN: +0x04 displacement for a value of 1 */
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
 * le chargeur apprend à reconnaître ces objets.
 *
 * EN: Native: the object is designated by d_p_stLodDefinitions, which the loader translates as a
 * GEO_tdstGeometricObject; its three words occupy the first three pointers there (8 bytes each): the first
 * word (a relocated pointer: the start geometric object), the number of displacements (non-relocated word,
 * zero-extended), the displacement array (4-byte words put back in host order: the 16-bit index is read at
 * +0). To be revisited if the loader learns to recognize these objects. */
typedef struct MOR_tdstDeltaObject {
    void *p_vUnknown00;
    union {
        ubiU32 ulNbDeltas;
        void *p_vNbDeltasWord;
    };
    MOR_tdstPointDelta *d_stDeltas;
} MOR_tdstDeltaObject;
#endif

/* Tâche de morphing | EN: Morph task */
typedef struct MOR_stMorphStruct {
    ubiU8 bUsed;                          /* +0x00 tâche en cours | EN: +0x00 task running */
    HIE_tdstSuperObject *hCharacter;      /* +0x04 acteur | EN: +0x04 actor */
    ubiS16 xStartObjectIndex;             /* +0x08 index (table d'objets) de l'objet de départ
                                           * EN: +0x08 index (object table) of the start object */
    ubiS16 a_xEndObjectIndex[MOR_C_lMaxMorphVectors]; /* +0x0a index des objets d'arrivée de chaque étape
                                                       * EN: +0x0a indices of the end objects of each step */
    ubiU8 ucMorphType;                    /* +0x1e */
    ubiU8 aUnknown1f;
    ubiS32 lUnknown20;                    /* +0x20 paramètre de MOR_fn_xPrepareMorph (rôle inconnu)
                                           * EN: +0x20 parameter of MOR_fn_xPrepareMorph (role unknown) */
    ubiS16 xChannel;                      /* +0x24 canal de l'acteur | EN: +0x24 actor channel */
    ubiU8 ucNbMorphVectors;               /* +0x26 */
    ubiU8 aUnknown27;
    MTH_tdxReal a_xStart[MOR_C_lMaxMorphVectors];   /* +0x28 valeur de départ de chaque étape (supposé)
                                                     * EN: +0x28 start value of each step (assumed) */
    MTH_tdxReal a_xEnd[MOR_C_lMaxMorphVectors];     /* +0x50 valeur d'arrivée | EN: +0x50 end value */
    MTH_tdxReal a_xCurrent[MOR_C_lMaxMorphVectors]; /* +0x78 valeur courante (part de a_xStart)
                                                     * EN: +0x78 current value (starts from a_xStart) */
    MOR_tdstPhysicalObject_ *hStartObject; /* +0xa0 objet de départ | EN: +0xa0 start object */
    MOR_tdstPhysicalObject_ *hMorphedObject; /* +0xa4 objet interpolé, placé dans la hiérarchie
                                              * EN: +0xa4 interpolated object, placed in the hierarchy */
} MOR_stMorphStruct;
R3_CHECK_OFFSET(MOR_stMorphStruct, ucMorphType, 0x1e);
R3_CHECK_OFFSET(MOR_stMorphStruct, xChannel, 0x24);
R3_CHECK_OFFSET(MOR_stMorphStruct, a_xCurrent, 0x78);
R3_CHECK_OFFSET(MOR_stMorphStruct, lUnknown20, 0x20);
R3_CHECK_OFFSET(MOR_stMorphStruct, hMorphedObject, 0xa4);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(MOR_stMorphStruct) == 168, "MOR_stMorphStruct");
#endif

/* Types de super-objet écrits par MOR (ulTypeOfLinkedObject)
 * EN: Superobject types written by MOR (ulTypeOfLinkedObject) */
#define MOR_C_ulTypePO 8          /* supposé : objet physique | EN: assumed: physical object */
#define MOR_C_ulTypeEmpty 1       /* supposé : super-objet vide | EN: assumed: empty superobject */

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
/* Fonctions d'autres modules pas encore recompilées | EN: Functions of other modules not yet rewritten */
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
