/*
 * anim_geo.h — déformations des objets géométriques animés (squelettes, « skinning ») et objets géométriques
 * remplacés pendant le calcul d'une animation (A3D_g_a_stPlayanimTempGeo). Dispositions d'après les accès de
 * fn_vComputeGeometricJobs (0x18e930), fn_vComputeDeformation (0x18eeb0), fn_vGetDeformationInfoForChannel
 * (0x18f2b0) et fn_vPutBackOldGeometricObjects (0x18f3f0) ; noms marqués « supposé » d'après l'usage.
 */
#ifndef R3_ANIM_GEO_H
#define R3_ANIM_GEO_H

#include "ai_engine.h"

/* ---- Liens de déformation d'une animation (template tdstPLA_Deformation ; tableau trié par canal) ---- */

/* Lien de déformation (8 octets) : l'os uwBone du canal uwChannel suit le canal uwLinkedChannel */
typedef struct tdstPLA_DeformationElement {
    ubiU16 uwChannel;                         /* +0x00 canal déformé */
    ubiU16 uwBone;                            /* +0x02 os (indice dans GEO_tdstElementDeformationSetInfo) */
    ubiU16 uwLinkedChannel;                   /* +0x04 canal dont la matrice globale place l'os */
    ubiU8 aUnknown06[2];
} tdstPLA_DeformationElement;
_Static_assert(sizeof(tdstPLA_DeformationElement) == 8, "tdstPLA_DeformationElement");

/* Liens de déformation d'un canal : nombre et premier (tdst3dData.a2_stDeformation a la même forme pour toute
 * l'animation) */
typedef struct tdstPLA_Deformation {
    ubiU32 ulNumber;                          /* +0x00 */
    tdstPLA_DeformationElement *p_stFirst;    /* +0x04 */
} tdstPLA_Deformation;

/* ---- Élément « ensemble de déformation » d'un objet géométrique (type GEO_C_xElementDeformationSet) ---- */
#define GEO_C_xElementDeformationSet 13

/* Poids d'un os sur un point (4 octets) */
#define GEO_C_uwFullWeight 0xFFFFu            /* point entièrement porté par un seul os */
typedef struct GEO_tdstDeformationWeight {
    ubiU16 uwWeight;                          /* +0x00 sur 65 535 */
    ubiU8 ucBone;                             /* +0x02 os, compté à partir de 1 */
    ubiU8 ucPad03;
} GEO_tdstDeformationWeight;

/* Point déformé (8 octets) */
typedef struct GEO_tdstDeformationPoint {
    GEO_tdstDeformationWeight *d_stWeights;   /* +0x00 */
    ubiS16 xPoint;                            /* +0x04 indice du point dans l'objet */
    ubiU8 ucNbWeights;                        /* +0x06 */
    ubiU8 ucPad07;
} GEO_tdstDeformationPoint;

/* Os (56 octets) : position de repos dans le repère de l'objet */
typedef struct GEO_tdstDeformationBone {
    MTH3D_tdstVector stTranslation;           /* +0x00 */
    MTH3D_tdstMatrix stMatrix;                /* +0x0c */
    ubiU8 aUnknown30[4];
    ubiU16 uwInvert;                          /* +0x34 non nul : l'inverse de la matrice du canal est calculé
                                                 (A3D_g_a_stDeformationBones[].stInvChannelMatrix, supposé) */
    ubiU8 aPad36[2];
} GEO_tdstDeformationBone;
R3_CHECK_OFFSET(GEO_tdstDeformationBone, uwInvert, 0x34);
_Static_assert(sizeof(GEO_tdstDeformationBone) == 56, "GEO_tdstDeformationBone");

typedef struct GEO_tdstElementDeformationSetInfo {
    GEO_tdstDeformationPoint *d_stPoints;     /* +0x00 */
    GEO_tdstDeformationBone *d_stBones;       /* +0x04 */
    ubiS16 xNbPoints;                         /* +0x08 */
    ubiU8 ucNbBones;                          /* +0x0a */
} GEO_tdstElementDeformationSetInfo;
R3_CHECK_OFFSET(GEO_tdstElementDeformationSetInfo, ucNbBones, 0x0a);

/* ---- Os calculés pour l'objet en cours (A3D_g_a_stDeformationBones, 256 octets chacun) ---- */
#define A3D_C_ulNbDeformationBones 64         /* le tableau précède A3D_g_a_stPlayanimTempGeo de 16 Ko */
typedef struct tdstA3dDeformationBone {
    ubiU8 bValid;                             /* +0x000 os placé à cette trame */
    ubiU8 aPad01[3];
    MAT_tdstTransformation stMatrix;          /* +0x004 repos → position animée, dans le repère de l'objet */
    MAT_tdstTransformation stInvChannelMatrix; /* +0x058 inverse de stChannelMatrix (si uwInvert) */
    MAT_tdstTransformation stChannelMatrix;   /* +0x0ac canal lié, dans le repère du canal déformé */
} tdstA3dDeformationBone;
R3_CHECK_OFFSET(tdstA3dDeformationBone, stInvChannelMatrix, 0x58);
R3_CHECK_OFFSET(tdstA3dDeformationBone, stChannelMatrix, 0xac);
_Static_assert(sizeof(tdstA3dDeformationBone) == 256, "tdstA3dDeformationBone");

/* ---- Objets géométriques remplacés pendant une animation (244 octets) ----
 * L'objet physique du super-objet d'un canal (et son jeu visuel) est recopié ici ; la copie ne garde qu'un niveau
 * de détail : la copie de l'objet géométrique, dont les points (et normales) sont pris dans
 * A3D_g_a_stPlayanimTempPoints puis déformés. fn_vPutBackOldGeometricObjects remet l'objet physique d'origine. */
#define A3D_C_ulNbPlayanimTempGeo 256         /* le tableau finit à GAM_g_p_stCurrent3dData */

/* Jeu visuel (24 octets) et objet physique (16 octets) : mêmes dispositions que GEO_tdstVisualSet
 * (src/gli/gli.h) et PO_tdstPhysicalObject (src/po/po.h, qui s'arrête à +0x0c), en-têtes qui ne s'incluent pas
 * avec ai_engine.h (déclarations contradictoires) */
typedef struct tdstPlayanimVisualSet {
    MTH_tdxReal xLastDistance;                /* +0x00 */
    ubiS16 xNbLodDefinitions;                 /* +0x04 */
    ubiS16 xType;                             /* +0x06 */
    MTH_tdxReal *d_xThresholdsTable;          /* +0x08 */
    GEO_tdstGeometricObject **d_p_stLodDefinitions; /* +0x0c */
    void **d_hRLI;                            /* +0x10 */
    ubiS32 lNumberOfRLI;                      /* +0x14 */
} tdstPlayanimVisualSet;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(tdstPlayanimVisualSet) == 24, "tdstPlayanimVisualSet");
#endif

/* Niveau de détail d'un jeu visuel dont xType n'est pas GEO_C_xVisualSetLOD (xType 1 dans les zones) :
 * d_p_stLodDefinitions[i] désigne ce descripteur, dont GLI_vGetVisualSetLOD (src/gli/gli.c) ne lit que le premier
 * champ. La suite d'après les zones (fixe, intro_15 : 47 descripteurs, indices croissants, aucun mot relogé dans les
 * points) : points de l'objet remplacés (supposé). Types décrits pour le chargeur natif, non utilisés par le code. */
typedef struct tdstPlayanimPatchPoint {
    ubiU16 uwIndex;                           /* +0x00 indice du point (croissant) */
    ubiU8 aPad02[2];
    MTH3D_tdstVector stPoint;                 /* +0x04 */
} tdstPlayanimPatchPoint;

typedef struct tdstPlayanimLodPatch {
    GEO_tdstGeometricObject *hObject;         /* +0x00 objet du niveau (GLI_vGetVisualSetLOD) */
    ubiU32 ulNbPoints;                        /* +0x04 (supposé) */
    tdstPlayanimPatchPoint *d_stPoints;       /* +0x08 ulNbPoints points (supposé) */
} tdstPlayanimLodPatch;

typedef struct tdstPlayanimPhysicalObject {
    tdstPlayanimVisualSet *hVisualSet;        /* +0x00 */
    void *hCollideSet;                        /* +0x04 */
    void *hVisualBoundingVolume;              /* +0x08 */
    void *hCollideBoundingVolume;             /* +0x0c (supposé) */
} tdstPlayanimPhysicalObject;

typedef struct tdstPlayanimTempGeo {
    GEO_tdstGeometricObject a2_stGeo[2];      /* +0x00 copie de l'objet géométrique ([1] : jamais rempli) */
    GEO_tdstGeometricObject *a2_hLod[2];      /* +0xb8 niveaux de détail de la copie du jeu visuel */
    tdstPlayanimPhysicalObject **p_hDestination; /* +0xc0 &hLinkedObject du super-objet du canal */
    tdstPlayanimPhysicalObject *hOriginal;    /* +0xc4 objet physique d'origine */
    tdstPlayanimPhysicalObject stPO;          /* +0xc8 copie de l'objet physique (hVisualSet : &stVisualSet) */
    tdstPlayanimVisualSet stVisualSet;        /* +0xd8 copie du jeu visuel (un seul niveau : a2_hLod) */
    HIE_tdstSuperObject *hSuperObject;        /* +0xf0 personnage animé */
} tdstPlayanimTempGeo;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
R3_CHECK_OFFSET(tdstPlayanimTempGeo, a2_hLod, 0xb8);
R3_CHECK_OFFSET(tdstPlayanimTempGeo, p_hDestination, 0xc0);
R3_CHECK_OFFSET(tdstPlayanimTempGeo, stPO, 0xc8);
R3_CHECK_OFFSET(tdstPlayanimTempGeo, stVisualSet, 0xd8);
R3_CHECK_OFFSET(tdstPlayanimTempGeo, hSuperObject, 0xf0);
_Static_assert(sizeof(tdstPlayanimTempGeo) == 244, "tdstPlayanimTempGeo");
#endif

/* Premier niveau de détail du jeu visuel d'un objet physique */
#define M_hPlayanimGeoOfPO(hPO) ((hPO)->hVisualSet->d_p_stLodDefinitions[0])

extern tdstPlayanimTempGeo A3D_g_a_stPlayanimTempGeo[A3D_C_ulNbPlayanimTempGeo];
extern ubiU32 A3D_g_ulNbPlayanimTempGeo;
extern ubiU32 A3D_g_ulPlayanimTempGeo2;
extern MTH3D_tdstVector A3D_g_a_stPlayanimTempPoints[];
extern tdstA3dDeformationBone A3D_g_a_stDeformationBones[A3D_C_ulNbDeformationBones];

void fn_vGetDeformationInfoForChannel(ubiU32 ulChannel, tdstPLA_Deformation *p_stDeformation);
void fn_vComputeDeformation(GEO_tdstGeometricObject *p_stGeo, ubiU32 ulNbPoints, ubiU32 ulChannel,
                            tdstPLA_Deformation *p_stDeformation, GEO_tdstElementDeformationSetInfo *p_stSet,
                            int bNormals);

#endif
