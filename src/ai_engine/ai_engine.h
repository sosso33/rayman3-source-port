/*
 * ai_engine.h — fonctions du moteur de jeu côté personnages, appelées par l'IA (fonctions sans préfixe) :
 * ensembles de collision et zones (ZDx), persos toujours actifs (« always »), capacités, points de vie, états,
 * micros, lumières et sons des personnages, chemins (MSWay), indicateurs du moteur, scores de Rayman 3.
 *
 * Types partagés : objet moteur et blocs (src/gam/gam_object.h), structure moteur (src/gam/gam_engine_struct.h),
 * ensemble de collision et zones (src/cs/cs_types.h), mécanique (src/dnm/dnm_types.h). Ci-dessous, les types
 * propres à ce lot (tables d'animation A3D…), d'après les accès du code.
 *
 * EN: ai_engine.h — game engine functions on the character side, called by the AI (functions without prefix):
 * collision sets and zones (ZDx), always-active characters ("always"), abilities, hit points, states,
 * microphones, character lights and sounds, paths (MSWay), engine indicators, Rayman 3 scores.
 *
 * Shared types: engine object and blocks (src/gam/gam_object.h), engine structure (src/gam/gam_engine_struct.h),
 * collision set and zones (src/cs/cs_types.h), mechanics (src/dnm/dnm_types.h). Below, the types specific
 * to this batch (A3D animation tables…), according to the accesses in the code.
 */
#ifndef R3_AI_ENGINE_H
#define R3_AI_ENGINE_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../hie/hie.h"
#include "../mat/mat.h"
#include "../col/col.h"
#include "../mec/mec.h"
#include "../wp/wp.h"
#include "../tmr/tmr.h"
#include "../sect/sect.h"
#include "../geo/geo.h"
#include "../gam/gam_object.h"
#include "../cam/cam_types.h"
#include "../cs/cs_types.h"
#include "../gam/gam_engine_struct.h"

/* ======================================================================================================
 * Objet moteur d'un personnage et ses blocs : types dans src/gam/gam_object.h
 * ======================================================================================================
 * EN: ======================================================================================================
 * Engine object of a character and its blocks: types in src/gam/gam_object.h
 * ====================================================================================================== */

/* Bits de tdstStandardGame.ucMiscFlags | EN: Bits of tdstStandardGame.ucMiscFlags */
#define C_ucMiscFlag_ZdeInClashTest 0x04       /* zones ZDE testées contre les autres persos (supposé)
                                                * EN: ZDE zones tested against the other characters (assumed) */
#define C_ucMiscFlag_AlwaysObject 0x10         /* objet « always » (généré) | EN: "always" object (generated) */
#define C_ucMiscFlag_AlwaysActive 0x40         /* dans la liste des persos toujours actifs
                                                * EN: in the list of always-active characters */

#define C_lNbCustomValues 2

/* ======================================================================================================
 * Animations 3D (tables chargées par PLA/PLD ; vues d'après le code)
 * ======================================================================================================
 * EN: ======================================================================================================
 * 3D animations (tables loaded by PLA/PLD; views according to the code)
 * ====================================================================================================== */

typedef struct tdstA3dHierarchy {
    ubiU16 uwChild;
    ubiU16 uwFather;
} tdstA3dHierarchy;

typedef struct tdstA3dQuaternion {
    ubiS16 a_wValues[4];
} tdstA3dQuaternion;

/* Entrée de la table A3D (60 octets ; vue partielle) | EN: A3D table entry (60 bytes; partial view) */
typedef struct tdstA3dGeneral {
    ubiU8 aUnknown00[0x0e];
    ubiU16 uwNbChannels;                      /* +0x0e canaux de l'animation | EN: +0x0e channels of the animation */
    ubiU16 uwNbFramesInLoop;                  /* +0x10 longueur d'un tour (bouclage de la dernière clé sur la
                                                 première, supposé)
                                                 EN: +0x10 length of one cycle (looping of the last key onto the
                                                 first, assumed) */
    ubiU8 aUnknown12[0x1c - 0x12];
    ubiU16 uwStartFrame;                      /* +0x1c première trame (supposé) | EN: +0x1c first frame (assumed) */
    ubiU8 aUnknown1e[0x28 - 0x1e];
    ubiU16 uwNbMorphData;                     /* +0x28 tâches de morphing de l'animation (triées : canal, trame)
                                               * EN: +0x28 morphing tasks of the animation (sorted: channel, frame) */
    ubiU8 aUnknown2a[0x34 - 0x2a];
    ubiU16 uwFirstFrame;                      /* +0x34 indice de la première trame dans A3D_g_p_stFrames
                                               * EN: +0x34 index of the first frame in A3D_g_p_stFrames */
    ubiU16 uwFirstChannel;                    /* +0x36 indice du premier canal dans A3D_g_p_stChannels
                                               * EN: +0x36 index of the first channel in A3D_g_p_stChannels */
    ubiU8 aUnknown38[0x3a - 0x38];
    ubiU16 uwFirstMorphData;                  /* +0x3a indice de la première entrée (38 octets) dans A3D_g_p_vTable384
                                                 (PLA_fn_bDoAnimPlayerForCharacter)
                                                 EN: +0x3a index of the first entry (38 bytes) in A3D_g_p_vTable384
                                                 (PLA_fn_bDoAnimPlayerForCharacter) */
} tdstA3dGeneral;
R3_CHECK_OFFSET(tdstA3dGeneral, uwNbChannels, 0x0e);
R3_CHECK_OFFSET(tdstA3dGeneral, uwFirstFrame, 0x34);
_Static_assert(sizeof(tdstA3dGeneral) == 60, "tdstA3dGeneral");

/* Entrée de la table des animations intermédiaires (16 octets) : passage d'une trame de l'animation de départ à
 * une trame de l'animation d'arrivée
 * EN: Entry of the intermediate animation table (16 bytes): transition from a frame of the start animation to
 * a frame of the end animation */
typedef struct tdstA3dTransition {
    ubiU16 uwA3dIndexFrom;                    /* +0x00 animation de départ (table A3D)
                                               * EN: +0x00 start animation (A3D table) */
    ubiU16 uwA3dIndexTo;                      /* +0x02 animation d'arrivée | EN: +0x02 end animation */
    ubiU16 uwFrameInPrevAnim;                 /* +0x04 trame de départ | EN: +0x04 start frame */
    ubiU16 uwFrameInNextAnim;                 /* +0x06 trame d'arrivée | EN: +0x06 end frame */
    ubiU16 uwNbMorphTasks;                    /* +0x08 tâches de morphing de l'animation intermédiaire
                                               * EN: +0x08 morphing tasks of the intermediate animation */
    ubiU16 uwNoSpeed;                         /* +0x0a AI_g_bChangeActionFlag à la création : vitesses angulaire
                                                 et linéaire nulles pendant la transition
                                                 EN: +0x0a AI_g_bChangeActionFlag at creation: zero angular
                                                 and linear velocities during the transition */
    MTH_tdxReal xCurve;                       /* +0x0c courbure de l'interpolation
                                               * EN: +0x0c curvature of the interpolation */
} tdstA3dTransition;
R3_CHECK_OFFSET(tdstA3dTransition, xCurve, 0x0c);
_Static_assert(sizeof(tdstA3dTransition) == 16, "tdstA3dTransition");

/* Trame d'une animation (14 octets) | EN: Frame of an animation (14 bytes) */
typedef struct tdstA3dFrame {
    ubiU16 uwAngularSpeed;                    /* +0x00 quaternion de vitesse angulaire (0xFFFF : aucun)
                                               * EN: +0x00 angular velocity quaternion (0xFFFF: none) */
    ubiU16 uwLinearSpeed;                     /* +0x02 vecteur de vitesse linéaire (0xFFFF : aucun)
                                               * EN: +0x02 linear velocity vector (0xFFFF: none) */
    ubiU16 uwNbHierarchies;                   /* +0x04 couples de la hiérarchie | EN: +0x04 hierarchy pairs */
    ubiU16 uwFirstHierarchy;                  /* +0x06 */
    ubiU16 uwNbDeformations;                  /* +0x08 */
    ubiU16 uwFirstDeformation;                /* +0x0a indice dans A3D_g_p_stDeformations
                                               * EN: +0x0a index into A3D_g_p_stDeformations */
    ubiU16 uwNTTOOffset;                      /* +0x0c décalage de la trame dans les objets des canaux
                                                 (A3D_g_p_uwChannelNTTO[canal.uwFirstNTTO + uwNTTOOffset])
                                                 EN: +0x0c offset of the frame in the channel objects
                                                 (A3D_g_p_uwChannelNTTO[canal.uwFirstNTTO + uwNTTOOffset]) */
} tdstA3dFrame;
R3_CHECK_OFFSET(tdstA3dFrame, uwNTTOOffset, 0x0c);
_Static_assert(sizeof(tdstA3dFrame) == 14, "tdstA3dFrame");

/* Canal d'une animation (16 octets ; vue partielle) | EN: Channel of an animation (16 bytes; partial view) */
typedef struct tdstA3dChannel {
    ubiU8 aUnknown00[2];
    ubiU16 uwChannelId;                       /* +0x02 canal du perso (tdstAChannel ; 0xFFFF : aucun)
                                               * EN: +0x02 character channel (tdstAChannel; 0xFFFF: none) */
    ubiU16 uwTranslation;                     /* +0x04 vecteur de translation de base (A3D_g_p_stVectors)
                                               * EN: +0x04 base translation vector (A3D_g_p_stVectors) */
    ubiU16 uwFirstNTTO;                       /* +0x06 premier objet du canal dans A3D_g_p_uwChannelNTTO
                                               * EN: +0x06 first object of the channel in A3D_g_p_uwChannelNTTO */
    ubiU32 ulFirstKeyFrame;                   /* +0x08 clé en vigueur à chaque trame : A3D_g_p_ulChannelKeyFrames
                                                 [ulFirstKeyFrame + trame]
                                                 EN: +0x08 key in effect at each frame: A3D_g_p_ulChannelKeyFrames
                                                 [ulFirstKeyFrame + trame] */
    ubiU8 aUnknown0c[4];
} tdstA3dChannel;
R3_CHECK_OFFSET(tdstA3dChannel, ulFirstKeyFrame, 0x08);
_Static_assert(sizeof(tdstA3dChannel) == 16, "tdstA3dChannel");

/* Bits de tdstA3dKeyFrame.uwFlags | EN: Bits of tdstA3dKeyFrame.uwFlags */
#define C_uwA3dKeyScaleQuatNoInterpol 0x0002  /* repère d'échelle de la clé pris tel quel (supposé)
                                               * EN: scale frame of the key taken as is (assumed) */
#define C_uwA3dKeyIdentityQuat 0x0010         /* orientation : quaternion identité
                                               * EN: orientation: identity quaternion */
#define C_uwA3dKeyIdentityScaleQuat 0x0020    /* repère d'échelle : quaternion identité
                                               * EN: scale frame: identity quaternion */
#define C_uwA3dKeyScaleOnly 0x0040            /* (supposé) avec C_uwA3dKeyNoInterpol : échelle sans repère
                                               * EN: (assumed) with C_uwA3dKeyNoInterpol: scale without frame */
#define C_uwA3dKeyLast 0x0080                 /* dernière clé du canal | EN: last key of the channel */
#define C_uwA3dKeyLoop 0x0200                 /* dernière clé : interpoler vers la première (bouclage)
                                               * EN: last key: interpolate towards the first (looping) */
#define C_uwA3dKeyNoInterpol 0x2000           /* pas d'interpolation vers la clé suivante (supposé)
                                               * EN: no interpolation towards the next key (assumed) */

/* Clé d'un canal (14 octets) | EN: Key of a channel (14 bytes) */
typedef struct tdstA3dKeyFrame {
    ubiU16 uwFrame;                           /* +0x00 trame de la clé | EN: +0x00 frame of the key */
    ubiU16 uwFlags;                           /* +0x02 C_uwA3dKey… */
    ubiU16 uwQuaternion;                      /* +0x04 orientation (A3D_g_p_stQuaternions) */
    ubiU16 uwScaleQuaternion;                 /* +0x06 repère de l'échelle quelconque (quaternion)
                                               * EN: +0x06 frame of the arbitrary scale (quaternion) */
    ubiU16 uwScale;                           /* +0x08 vecteur d'échelle (A3D_g_p_stVectors)
                                               * EN: +0x08 scale vector (A3D_g_p_stVectors) */
    ubiU16 uwTranslation;                     /* +0x0a translation (A3D_g_p_stVectors) */
    ubiS16 wCurve;                            /* +0x0c courbure de l'interpolation (en 1/8192)
                                               * EN: +0x0c curvature of the interpolation (in 1/8192) */
} tdstA3dKeyFrame;
_Static_assert(sizeof(tdstA3dKeyFrame) == 14, "tdstA3dKeyFrame");

/* Objet d'un canal à une trame (« NTTO », 6 octets) | EN: Object of a channel at a frame ("NTTO", 6 bytes) */
#define C_uwA3dNTTOFlag800 0x0800             /* (rôle inconnu ; lu par les appels à fn_v_MergePositions)
                                               * EN: (role unknown; read by the calls to fn_v_MergePositions) */
typedef struct tdstA3dNTTO {
    ubiU16 uwFlags;                           /* +0x00 octet bas : type de l'objet
                                               * EN: +0x00 low byte: type of the object */
    ubiU16 uwObjectIndex;                     /* +0x02 objet dans la table d'objets
                                               * EN: +0x02 object in the object table */
    ubiU8 ucByte4;                            /* +0x04 (rôle inconnu) | EN: +0x04 (role unknown) */
    ubiU8 ucPad5;
} tdstA3dNTTO;
_Static_assert(sizeof(tdstA3dNTTO) == 6, "tdstA3dNTTO");

/* Déformation (8 octets ; contenu non lu ici : canal, os, canal lié, voir tdstPLA_DeformationElement d'anim_geo.h)
 * EN: Deformation (8 bytes; content not read here: channel, bone, linked channel, see tdstPLA_DeformationElement
 * of anim_geo.h) */
typedef struct tdstA3dDeformation {
    ubiU8 aUnknown00[8];
} tdstA3dDeformation;

/* Position interpolée d'un canal (60 octets ; tdstAChannel.a_stInterpolatedPositions en contient deux)
 * EN: Interpolated position of a channel (60 bytes; tdstAChannel.a_stInterpolatedPositions contains two) */
typedef struct tdstInterpolatedPosition {
    MTH_tdxReal a4_xQuaternion[4];            /* +0x00 orientation */
    MTH_tdxReal a4_xScaleQuaternion[4];       /* +0x10 repère de l'échelle quelconque
                                               * EN: +0x10 frame of the arbitrary scale */
    MTH3D_tdstVector stTranslation;           /* +0x20 */
    MTH3D_tdstVector stScale;                 /* +0x2c */
    MTH_tdxReal xWeight;                      /* +0x38 poids dans le mélange des positions
                                               * EN: +0x38 weight in the position blend */
} tdstInterpolatedPosition;
_Static_assert(sizeof(tdstInterpolatedPosition) == 60, "tdstInterpolatedPosition");
#define M_a_stInterpolatedPositions(p_stChannel) \
    ((tdstInterpolatedPosition *)(p_stChannel)->a_stInterpolatedPositions)

/* Trame courante calculée (même disposition que tdst3dData.stFrame3d, +0xa0)
 * EN: Computed current frame (same layout as tdst3dData.stFrame3d, +0xa0) */
typedef struct tdstFrame3d {
    tdstElement3d *p_stArrayOfElts3d;         /* +0x00 */
    MTH_tdxReal (*p_stAngularSpeedMatrix)[3]; /* +0x04 alloué à la demande (36 octets)
                                               * EN: +0x04 allocated on demand (36 bytes) */
    MTH3D_tdstVector *p_stLinearSpeedVector;  /* +0x08 */
    ubiU32 ulNbHierarchies;                   /* +0x0c */
    tdstA3dHierarchy *p_stHierarchies;        /* +0x10 */
    ubiU32 ulNbDeformations;                  /* +0x14 */
    tdstA3dDeformation *p_stDeformations;     /* +0x18 */
    tdstAnim3d *p_stAnim;                     /* +0x1c */
    ubiU16 uwFrameNumber;                     /* +0x20 */
    ubiU8 ucMatrixUpdated;                    /* +0x22 */
    ubiU8 ucCacheEntry;                       /* +0x23 */
} tdstFrame3d;
R3_CHECK_OFFSET(tdstFrame3d, p_stAnim, 0x1c);
R3_CHECK_OFFSET(tdstFrame3d, ucMatrixUpdated, 0x22);

/* Tâche de morphing d'une animation intermédiaire (38 octets ; vue partielle)
 * EN: Morphing task of an intermediate animation (38 bytes; partial view) */
typedef struct tdstInterAnimMorph {
    ubiU16 uwChannel;                         /* +0x00 canal (indice dans l'animation)
                                               * EN: +0x00 channel (index in the animation) */
    ubiU16 uwFrame;                           /* +0x02 trame de l'animation intermédiaire
                                               * EN: +0x02 frame of the intermediate animation */
    ubiU8 ucActive;                           /* +0x04 1 */
    ubiU8 aUnknown05[3];
    ubiU16 uwObjectIndex;                     /* +0x08 objet d'arrivée | EN: +0x08 end object */
    ubiU8 aUnknown0a[0x1c - 0x0a];
    ubiU8 ucPercent;                          /* +0x1c avancement (pour cent) | EN: +0x1c progress (percent) */
    ubiU8 aUnknown1d[38 - 0x1d];
} tdstInterAnimMorph;
_Static_assert(sizeof(tdstInterAnimMorph) == 38, "tdstInterAnimMorph");


/* Tables A3D de la banque courante (fn_vChangeStorageBank)
 * EN: A3D tables of the current bank (fn_vChangeStorageBank) */
extern tdstA3dGeneral *A3D_g_p_stGeneral;
extern tdstA3dFrame *A3D_g_p_stFrames;
extern tdstA3dHierarchy *A3D_g_p_stHierarchies;
extern tdstA3dQuaternion *A3D_g_p_stQuaternions;
extern MTH3D_tdstVector *A3D_g_p_stVectors;
extern tdstA3dDeformation *A3D_g_p_stDeformations;
extern tdstA3dKeyFrame *A3D_g_p_stKeyFrames;
extern ubiU32 *A3D_g_p_ulChannelKeyFrames;
extern ubiU16 *A3D_g_p_uwChannelNTTO;
extern tdstA3dChannel *A3D_g_p_stChannels;
extern tdstA3dNTTO *A3D_g_p_stNTTO;

/* ======================================================================================================
 * Menu 2D (M2D)
 * ======================================================================================================
 * EN: ======================================================================================================
 * 2D menu (M2D)
 * ====================================================================================================== */
#define M2D_C_lNbEntriesMax 50

/* Page du menu (2672 octets ; vue partielle) | EN: Menu page (2672 bytes; partial view) */
typedef struct tdstMenuPage {
    struct GLI_tdstMaterial_ *p_stTitleIcon;  /* +0x00 icône à droite du titre (DrawTitle ; NULL : aucune)
                                               * EN: +0x00 icon to the right of the title (DrawTitle; NULL: none) */
    ubiS32 lPageType;                         /* +0x04 */
    char szTitle[50];                         /* +0x08 titre (vide : pas de titre)
                                               * EN: +0x08 title (empty: no title) */
    char a_szEntries[M2D_C_lNbEntriesMax][50]; /* +0x3a texte de chaque ligne | EN: +0x3a text of each line */
    signed char a_cGrayed[M2D_C_lNbEntriesMax]; /* +0x9fe ligne grisée (non sélectionnable)
                                                 * EN: +0x9fe grayed line (not selectable) */
    signed char a_cValues[M2D_C_lNbEntriesMax]; /* +0xa30 valeur de la ligne (choix courant)
                                                 * EN: +0xa30 value of the line (current choice) */
    ubiU8 aPadA62[2];
    ubiU32 ulNbLines;                         /* +0xa64 lignes affichées | EN: +0xa64 lines displayed */
    ubiU32 ulNbEntries;                       /* +0xa68 lignes de la page (au-delà de ulNbLines : défilement)
                                               * EN: +0xa68 lines of the page (beyond ulNbLines: scrolling) */
    ubiU32 ulFirstEntry;                      /* +0xa6c première ligne affichée (défilement)
                                               * EN: +0xa6c first line displayed (scrolling) */
} tdstMenuPage;
R3_CHECK_OFFSET(tdstMenuPage, a_cValues, 0xa30);
R3_CHECK_OFFSET(tdstMenuPage, ulFirstEntry, 0xa6c);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(tdstMenuPage) == 2672, "tdstMenuPage");
#endif

extern tdstMenuPage M2D_g_a_stPages[];

/* Nom d'une photo (52 octets) ; le même tableau sert aussi à la liste des sauvegardes (fn_vInitLoadPage : nom en +8,
 * date en +0x10, champs +0, +0x2c et +0x30)
 * EN: Name of a photo (52 bytes); the same array is also used for the list of saves (fn_vInitLoadPage: name at +8,
 * date at +0x10, fields +0, +0x2c and +0x30) */
typedef struct tdstSnapShotName {
    ubiS32 lAge;                              /* +0x00 sauvegarde : secondes depuis la date de la première (clé du tri)
                                               * EN: +0x00 save: seconds since the date of the first one (sort key) */
    ubiU8 aUnknown04[4];
    char szShortName[8];                      /* +0x08 */
    char szFileName[28];                      /* +0x10 (sauvegarde : sa date, ctime)
                                               * EN: +0x10 (save: its date, ctime) */
    ubiU32 ulScore;                           /* +0x2c sauvegarde : score total (en-tête +4)
                                               * EN: +0x2c save: total score (header +4) */
    ubiU32 ulNbCages;                         /* +0x30 sauvegarde : cages libérées (en-tête +0)
                                               * EN: +0x30 save: cages freed (header +0) */
} tdstSnapShotName;
R3_CHECK_OFFSET(tdstSnapShotName, ulScore, 0x2c);
_Static_assert(sizeof(tdstSnapShotName) == 52, "tdstSnapShotName");

extern tdstSnapShotName GAM_g_a_stSnapShotNames[];

/* ======================================================================================================
 * Divers
 * ======================================================================================================
 * EN: ======================================================================================================
 * Miscellaneous
 * ====================================================================================================== */

typedef void *(*tdfnDynamicFunction)(void *p_stDynamics, HIE_tdstSuperObject *hSO, void *p_stParsingDatas,
                                     void *p_vParam, MTH_tdxReal xParam);

/* Structure moteur (GAM_g_stEngineStructure) : src/gam/gam_engine_struct.h
 * EN: Engine structure (GAM_g_stEngineStructure): src/gam/gam_engine_struct.h */
extern tdstAlways GAM_g_stAlways;

/* ======================================================================================================
 * Fonctions d'autres modules (recompilées ou non)
 * ======================================================================================================
 * EN: ======================================================================================================
 * Functions of other modules (rewritten or not)
 * ====================================================================================================== */
ubiS16 GLI_xGetLightState(GLI_tdstLight *p_stLight, ubiS32 *p_lOnOff);
void GLI_xSetLightState(GLI_tdstLight *p_stLight, ubiS32 lOnOff);
void GLI_vSetLightType(GLI_tdstLight *p_stLight, ubiU16 uwType);
void GLI_vSetLightNearFar(GLI_tdstLight *p_stLight, MTH_tdxReal xNear, MTH_tdxReal xFar);
void SND_fn_vResetLastMarker(void);
void Erm_fn_ClearLastError(ubiU32 ulChannel);
extern ubiU8 GAM_g_ucModuleId;
void VIG_fn_vFreeVignette(void);
void VIG_fn_vLoadVignetteInStructure(char *p_szName);
void TXT_fn_vLoadInit(void);
void AGO_vInit(void);
HIE_tdstSuperObject *fn_h_SectInfoGetCurrentSector(void *hSectInfo);
void *CS_fn_hGetZdxList(ubiU8 ucType, HIE_tdstSuperObject *hCharacter); /* tdstZdxList* */
ubiU32 CS_fn_ulGetPrivilegedActivationZoneInCollSet(ubiU8 ucType, tdstCollSet *p_stCollSet);
ubiU32 CS_fn_eGetPrivilegedActivationZone(ubiU8 ucType, tdstCollSet *p_stCollSet, ubiS16 wZone);
void *PO_fn_hGetCollideSet(void *hPO);
COL_tdstCollideObject *PCS_fn_hGetZdeGeoObjOfPhysicalCollSet(void *p_stPCS);
COL_tdstCollideObject *PCS_fn_hGetZddGeoObjOfPhysicalCollSet(void *p_stPCS);
ubiU8 GMT_fn_xMultipleTestCollideIdentifierFromGameMaterial(GMT_tdstGameMaterial *hMaterial, ubiU16 uwType);
void COL_vGetGameMaterialOfIndexedTriangles(COL_tdstCollideObject *p_stObj, ubiS16 xElem,
                                            GMT_tdstGameMaterial **p_hMaterial);
ubiS32 COL_lGetIndexedSphereNbSpheres(COL_tdstCollideObject *p_stObj, ubiS16 xElem);
GMT_tdstGameMaterial *COL_hGetGameMaterialOfIndexedSphere(COL_tdstCollideObject *p_stObj, ubiS16 xElem,
                                                          ubiS16 xIndex);
GMT_tdstGameMaterial *COL_hGetGameMaterialOfIndexedAlignedBox(COL_tdstCollideObject *p_stObj, ubiS16 xElem,
                                                              ubiS16 xIndex);
COL_tdstCollideObject *ZDX_fn_hGetGeoObjOfTypeAndMatrixFromZdxInfos(HIE_tdstSuperObject *hCharacter, ubiU8 ucType,
                                                                    ubiU8 ucZdxIndex, ubiU8 ucParam,
                                                                    MAT_tdstTransformation **p_hMatrix);

/* Fonctions de ce lot pas (encore) écrites | EN: Functions of this batch not (yet) written */
void fn_vDestructAllFatherSonLinks(void);
void fn_vKillAllAlways(void);
HIE_tdstSuperObject *fn_p_stAllocateAlways(ubiS32 lModel, HIE_tdstSuperObject *hFather,
                                           HIE_tdstSuperObject *hGenerator, ubiU16 uwAction,
                                           MAT_tdstTransformation *p_stMatrix);
COL_tdstCollideObject *fn_hMakeOneObjectFromManyOthers(ubiU8 ucType, HIE_tdstSuperObject *hCharacter,
                                                       COL_tdstCollideObject *p_stObject);
ubiU8 fn_bObjectTypeAnimationLink(R3_intptr_t lParam1, ubiS32 lParam2);
void fn_vAddMicro(tdstEngineObject *p_stObject);
void fn_vDeleteMicro(tdstEngineObject *p_stObject);

/* ======================================================================================================
 * Contrôles communs des fonctions d'allocation, d'initialisation, de désinitialisation et de libération des
 * blocs de l'objet moteur : erreur 14 sans objet moteur, 15 sans bloc, 13 si le bloc existe déjà à l'allocation
 * ======================================================================================================
 * EN: ======================================================================================================
 * Common checks of the allocation, initialization, deinitialization and release functions of the
 * engine object blocks: error 14 without engine object, 15 without block, 13 if the block already exists
 * at allocation
 * ====================================================================================================== */
#define C_uwErmCallerEngineObject 48
#define C_uwErmErrorAlreadyAllocated 13       /* (supposé) */
#define C_uwErmErrorNoEngineObject 14         /* (supposé) */
#define C_uwErmErrorNoBlock 15                /* (supposé) */

/* Erreur du gestionnaire Erm, précédée de l'effacement de la dernière erreur
 * EN: Erm manager error, preceded by clearing the last error */
static inline void fn_vEngineObjectError(ubiU16 uwError)
{
    Erm_fn_ClearLastError(0);
    Erm_fn_v_UpdateLastError(C_uwErmCallerEngineObject, GAM_g_ucModuleId, 0, uwError, -1, 255, 255, NULL);
}

/* Contrôles communs : objet moteur présent, bloc présent (ou absent pour une allocation)
 * EN: Common checks: engine object present, block present (or absent for an allocation) */
static inline void fn_vCheckBlock(tdstEngineObject *p_stObject, void *const *p_hBlock)
{
    if (p_stObject == NULL)
        fn_vEngineObjectError(C_uwErmErrorNoEngineObject);
    if (*p_hBlock == NULL)
        fn_vEngineObjectError(C_uwErmErrorNoBlock);
}

static inline void fn_vCheckBlockForAlloc(tdstEngineObject *p_stObject, void *const *p_hBlock)
{
    if (p_stObject == NULL)
        fn_vEngineObjectError(C_uwErmErrorNoEngineObject);
    if (*p_hBlock != NULL)
        fn_vEngineObjectError(C_uwErmErrorAlreadyAllocated);
}

/* ======================================================================================================
 * Fonctions de ce module (liste régénérée d'après les définitions)
 * ======================================================================================================
 * EN: ======================================================================================================
 * Functions of this module (list regenerated from the definitions)
 * ====================================================================================================== */
/* <prototypes> */
ubiS32 fn_bHadToCorrectActivationList(tdstCsaList *hList, ubiS32 lNbStates);
void fn_vCorrectAllActivationLists(tdstEngineObject *p_stObject);
void fn_vUpdateCurrentActivationForCharacter(HIE_tdstSuperObject *hCharacter);
tdstAlwaysActiveCharacter *fn_hGetFirstAlwaysActiveCharNode(void);
tdstAlwaysActiveCharacter *fn_hGetNextAlwaysActiveCharNode(tdstAlwaysActiveCharacter *hNode, ubiU8 bOnlyDynamic);
ubiU8 fn_bGetIfCharacterIsInAlwaysActiveCharacterList(HIE_tdstSuperObject *hCharacter);
ubiU8 fn_bGetIfCharacterIsInAlwaysActiveCharacterListAndDynamicallyActived(HIE_tdstSuperObject *hCharacter);
void fn_vChangeDynamicAlwaysActiveState(HIE_tdstSuperObject *hCharacter, ubiU8 bActive);
void fn_vReInitAllMiscFlagForAlwaysActiveState(void);
void fn_vReInitAllDynamicAlwaysActiveState(void);
ubiU8 fn_ucIsAnAlwaysObject(tdstEngineObject *p_stObject);
ubiU8 fn_ucIsAnAlwaysModel(tdstEngineObject *p_stObject);
ubiU8 fn_ucIsAlwaysGeneratedByMe(HIE_tdstSuperObject *hAlways, HIE_tdstSuperObject *hGenerator);
ubiU32 fn_ulGetNumberOfAlwaysBelongingToMe(HIE_tdstSuperObject *hGenerator);
void fn_vClearUnusedAlwaysInDemoMode(void);
void fn_vKillAllAlwaysInNonActiveSectors(void);
void fn_vInitAlwaysModel(ubiU32 eObjectInit);
void fn_vKillAllAlwaysModel(void);
void fn_vKillAlwaysByPersonalType(ubiS32 lPersonalType);
void fn_vLastDesinitAlwaysStructure(void);
HIE_tdstSuperObject *fn_p_stDemoAllocateAlways(ubiS32 lModel, HIE_tdstSuperObject *hFather, HIE_tdstSuperObject *hGenerator, ubiU16 uwAction, MAT_tdstTransformation *p_stMatrix, ubiS16 wDemoIndex);
tdstA3dGeneral *fn_p_GetA3dGENERAL(ubiU16 uwIndex, ubiU32 ulUnused);
tdstA3dTransition *fn_p_GetA3dGENERALForTransitions(ubiU16 uwIndex);
tdstA3dTransition *fn_p_stFindFreeMergeA3dGeneral(ubiU16 *p_uwIndex);
void fn_vReleaseMergeA3dGeneral(ubiU16 uwIndex);
ubiU16 fn_uwGetFrameInNextAnimForIntermAnim(tdstAnim3d *p_stAnim);
void fn_vDeleteIntermediateAnimation(tdstAnim3d *p_stAnim);
void fn_vSetStackSize(ubiU32 ulBank, ubiU16 uwSlot, ubiU32 ulSize);
void fn_v_InitInterpol(void);
tdstA3dHierarchy *fn_p_stGetHierarchy(tdstAnim3d *p_stAnim, ubiU16 uwFrame, ubiU32 *p_ulNb);
MTH3D_tdstMatrix *fn_p_stGetAngularSpeedMatrix(tdstAnim3d *p_stAnim, ubiU16 uwFrame, MTH3D_tdstMatrix *p_stMatrix);
MTH3D_tdstVector *fn_p_stGetLinearSpeedVector(tdstAnim3d *p_stAnim, ubiU16 uwFrame);
void fn_v_ExpandQuat(MTH_tdxReal *p_xQuat, ubiS16 *p_wCompressed);
void fn_v_QuatToMatrix(MTH_tdxReal (*a_xMatrix)[3], MTH_tdxReal *p_xQuat);
MTH_tdxReal fn_xRModulus(MTH_tdxReal xValue, MTH_tdxReal xModulus);
void fn_vClearPlayanimTempGeometricObjects(void);
void fn_vPutBackOldGeometricObjects(void);
void fn_vTakeControlOfLipChannel(tdstEngineObject *p_stObject, ubiU16 uwChannel);
void fn_vLooseControlOfLipChannel(tdstEngineObject *p_stObject, ubiU16 uwChannel);
void fn_vStdGameAlloc(tdstEngineObject *p_stObject);
void fn_vStdGameDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vStdGameFree(tdstEngineObject *p_stObject);
void fn_vCollSetAlloc(tdstEngineObject *p_stObject);
void fn_vCollSetInit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vCollSetDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vCollSetFree(tdstEngineObject *p_stObject);
void fn_v_DynamicAlloc(tdstDynam *p_stDynam, ubiS32 eDynamicSize, ubiU8 bReport, ubiU8 bAlways);
void fn_vDynamAlloc(tdstEngineObject *p_stObject);
void fn_vDynamDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vDynamFree(tdstEngineObject *p_stObject);
void fn_vSectInfoAlloc(tdstEngineObject *p_stObject);
void fn_vSectInfoDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vSectInfoInitForSingleCharacter(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stPosition);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithMap(tdstCollSet *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithProjectile(tdstCollSet *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithSecondaryCharacter(tdstCollSet *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithMainCharacter(tdstCollSet *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithOtherSectors(tdstCollSet *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionZdeWithProjectile(tdstCollSet *p_stCollSet);
void fn_vCollSetSetCharacterNoCollisionWithMap(tdstCollSet *p_stCollSet, ubiU8 bNoCollision);
void fn_vCollSetSetCharacterNoCollisionWithSecondaryCharacter(tdstCollSet *p_stCollSet, ubiU8 bNoCollision);
void fn_vCollSetSetCharacterNoCollisionWithMainCharacter(tdstCollSet *p_stCollSet, ubiU8 bNoCollision);
void fn_vCollSetSetCharacterNoCollisionWithOtherSectors(tdstCollSet *p_stCollSet, ubiU8 bNoCollision);
void fn_vCollSetSetCharacterNoCollisionWithProjectile(tdstCollSet *p_stCollSet, ubiU8 bNoCollision);
void fn_vCollSetSetCharacterNoCollisionZdeWithProjectile(tdstCollSet *p_stCollSet, ubiU8 bNoCollision);
ubiU8 fn_bGetCharacterForceCollisionWhenNotMoving(HIE_tdstSuperObject *hCharacter);
ubiU8 fn_ucCollSetGetCollComputeFrequency(tdstCollSet *p_stCollSet);
ubiU8 fn_ucCollSetGetCollComputeFrequencySO(HIE_tdstSuperObject *hCharacter);
void fn_vCollSetSetCollComputeFrequency(tdstCollSet *p_stCollSet, ubiU8 ucFrequency);
ubiU8 fn_ucCollSetGetColliderPriority(tdstCollSet *p_stCollSet);
void fn_vCollSetSetColliderPriority(tdstCollSet *p_stCollSet, ubiU8 ucPriority);
ubiU8 fn_ucCollSetGetColliderType(tdstCollSet *p_stCollSet);
void fn_vCollSetSetColliderType(tdstCollSet *p_stCollSet, ubiU8 ucType);
HIE_tdstSuperObject *fn_stCollSetGetColliderActor(tdstCollSet *p_stCollSet, ubiS16 wIndex);
MTH3D_tdstVector fn_stCollSetGetColliderVector(tdstCollSet *p_stCollSet, ubiS16 wIndex);
MTH_tdxReal fn_xCollSetGetColliderReal(tdstCollSet *p_stCollSet, ubiS16 wIndex);
void fn_vCollSetSetColliderActor(tdstCollSet *p_stCollSet, ubiS16 wIndex, HIE_tdstSuperObject *hActor);
void fn_vCollSetSetColliderVector(tdstCollSet *p_stCollSet, ubiS16 wIndex, MTH3D_tdstVector *p_stVector);
void fn_vCollSetSetColliderReal(tdstCollSet *p_stCollSet, ubiS16 wIndex, MTH_tdxReal xValue);
tdstZoneSet *fn_hGetCurrentZoneSetOfType(ubiU8 ucType, tdstCollSet *p_stCollSet);
void fn_vSetCurrentZoneSetOfType(ubiU8 ucType, tdstCollSet *p_stCollSet, tdstZoneSet *hZoneSet);
tdstCollSet *fn_h_CollSetRealAlloc(void);
ubiU8 fn_eGetEngineMode(void);
void fn_vChangeEngineMode(ubiU8 eMode);
ubiU8 fn_bIsEngineInPause(void);
ubiU8 EngineIsFrozen(void);
void fn_vSetEngineInPaused(void);
void fn_vResetEngineFromPaused(void);
void fn_vSnifThePlayerIsDead(void);
void fn_vInitEngineStruct(void);
void fn_vFirstInitEngineClock(void);
void fn_vInitFrameLenght(void);
void fn_vStopEngineClock(void);
void fn_vStartEngineClock(void);
void fn_vSaveEngineClock(void);
void fn_vLoadEngineClock(void);
void fn_vEngineReadInput(void);
void fnIncDeltaTime(void);
HIE_tdstSuperObject *fn_hGetDebugCamera(int iNb);
char *fn_p_szGetLevelName(void);
char *fn_p_szGetNextLevelName(void);
char *fn_p_szGetFirstLevelName(void);
ubiU8 fn_bIsNextLevelNameValid(void);
void fn_vFreeNextLevelName(void);
ubiS32 fn_lGetSubMapNumber(void);
ubiU8 fn_bIsLoadInProgress(void);
void fn_vSetLoadIsInProgress(ubiU8 bInProgress);
ubiU8 fn_bIsTransitionInProgress(void);
ubiU8 fn_bIsTransitionRunning(void);
void fn_vStopTransition(void);
void fn_vSetDoTransition(ubiU8 bDo);
ubiU8 fn_bDoTransition(void);
void fn_vSetLevelHadTransitionMemory(ubiU8 bHad);
ubiU8 fn_bLevelHadTransitionMemory(void);
void fn_vSetLevelHasTransitionMemory(ubiU8 bHas);
ubiU8 fn_bLevelHasTransitionMemory(void);
void fn_vSetTransitionBloc(ubiS32 lBloc);
ubiS32 fn_lGetTransitionBloc(void);
ubiU8 fn_bScriptTransitionDeallocationCondition(void);
void fn_vSetGLIDisplayFlag(ubiU32 *p_ulFlags, ubiU32 ulWhich, ubiU8 bSet);
void fn_vSetDisplayFlag(ubiU32 ulWhich, ubiU8 bSet);
void fn_vReputGameViewportCamera(void);
void fn_vChangeDetailsValue(ubiU32 ulValue);
void fn_vAskToDisplayVignette(char *p_szName);
void fn_vSetCinemascopeRatio(ubiU32 ulRatio);
void fn_vToggleCinemascope(int iOn);
void fn_vInitAndRegisterAllScriptSections(void);
void fn_vDesInitDeadLoop(void);
void fn_vLastDesinitEngine(void);
ubiS16 fn_wBbDeclareVariable2Monitor(void *p_vVariable, ubiU32 ulSize, char *p_szName, ubiU8 ucType);
ubiU8 fn_bBbStopMonitoring(ubiU32 ulIndex);
HIE_tdstSuperObject *fn_h_StandardGameGetSuperObject(tdstStandardGame *p_stStdGame);
void fn_vStandardGameSetSuperObject(tdstStandardGame *p_stStdGame, HIE_tdstSuperObject *hSO);
ubiU8 fn_ucStdGameCheckValidity(HIE_tdstSuperObject *hSO);
ubiU8 fn_bStandardGameIsAPlatform(HIE_tdstSuperObject *hSO);
ubiU8 fn_ucStandardGameGetTransparencyZoneMaxSO(HIE_tdstSuperObject *hSO);
ubiU8 fn_ucStandardGameGetTransparencyZoneMinSO(HIE_tdstSuperObject *hSO);
ubiU32 fn_ulStandardGameGetCustomBitsSO(HIE_tdstSuperObject *hSO);
void fn_vStandardGameSetCustomBitsSO(HIE_tdstSuperObject *hSO, ubiU32 ulBits);
MTH_tdxReal fn_xStandardGameGetCustomFloatSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex);
void fn_vStandardGameSetCustomFloatSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex, MTH_tdxReal xValue);
ubiS32 fn_lStandardGameGetCustomLongSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex);
void fn_vStandardGameSetCustomLongSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex, ubiS32 lValue);
void fn_vStandardGameGetCustomVectorSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex, MTH3D_tdstVector *p_stVector);
ubiU32 fn_ulGetCapabilities(tdstEngineObject *p_stObject);
void fn_vSetCapabilities(tdstEngineObject *p_stObject, ubiU32 ulCapabilities);
void fn_vAddCapabilities(tdstEngineObject *p_stObject, ubiU32 ulCapabilities);
void fn_vSubCapabilities(tdstEngineObject *p_stObject, ubiU32 ulCapabilities);
ubiU8 fn_ucGetHitPoints(tdstEngineObject *p_stObject);
ubiU8 fn_ucGetHitPointsMax(tdstEngineObject *p_stObject);
void fn_vAddHitPoints(tdstEngineObject *p_stObject, ubiU8 ucHitPoints);
ubiU8 fn_ucSubHitPoints(tdstEngineObject *p_stObject, ubiU8 ucHitPoints);
void fn_vAddHitPointsMax(tdstEngineObject *p_stObject, ubiU8 ucHitPoints);
ubiU8 fn_ucSubHitPointsMax(tdstEngineObject *p_stObject, ubiU8 ucHitPoints);
void fn_vSetHitPointsMax(tdstEngineObject *p_stObject, ubiU8 ucHitPointsMax);
void fn_vSetHitPointsMaxToInitValue(tdstEngineObject *p_stObject);
void fn_vSetHitPointsMaxToMaxValue(tdstEngineObject *p_stObject);
void fn_vSetHitPoints(tdstEngineObject *p_stObject, ubiU8 ucHitPoints);
void fn_vSetHitPointsInit(tdstEngineObject *p_stObject, ubiU8 ucHitPoints);
void fn_vSetHitPointsToInitValue(tdstEngineObject *p_stObject);
void fn_vSetHitPointsToMaxValue(tdstEngineObject *p_stObject);
DNM_stDynamics *fn_p_stDynamGetDynamics(tdstDynam *p_stDynam);
DNM_stDynamics *fn_p_stDynamGetDynamicsSO(HIE_tdstSuperObject *hSO);
void fn_vDynamSetUsedMechanics(tdstDynam *p_stDynam, ubiU32 eMechanics);
ubiU16 fn_uwGetNbEngineFrameSinceLastMechEvent(HIE_tdstSuperObject *hSO);
ubiU8 fn_ucGetStateCustomBits(tdstState *h_State);
void *fn_hGetStateMechanicsIdCard(tdstState *h_State);
ubiU8 fn_scGetSpeedInState(tdstState *h_State);
void fn_vSetSpeedInState(tdstState *h_State, signed char scSpeed);
void fn_vSetRepeatAnimationInState(tdstState *h_State, ubiU8 ucRepeat);
void fn_vSetNextStateInState(tdstState *h_State, tdstState *h_NextState);
tdstState *fn_hGetNextStateInState(tdstState *h_State);
ubiU8 fn_ucGetLinkingTypeInTransition(tdstTransition *h_Transition);
ubiU8 fn_bObjectTableHasZde(tdstObjectsTablesList *p_stTable);
void *fn_d_hGetInitObjectsTable(tdstObjectsTablesList *p_stTable);
ubiU16 fn_uwGetObjectTableNumberOfelements(tdstObjectsTablesList *p_stTable);
ubiU8 fn_bGetFamilyProperty(tdstFamilyList *h_Family, ubiU8 ucProperty);
void *fn_hGetObjectsTableOfFamilyByIndex(tdstFamilyList *h_Family, ubiS16 wIndex);
void *fn_vGetBoundingVolumeOfFamily(tdstFamilyList *h_Family);
ubiU8 fn_bIsInFix(tdstEngineObject *p_stObject);
void fn_vPushAllocModeAccordingToEngineObject(tdstEngineObject *p_stObject);
void fn_vPushAllocModeAccordingToObject(void *hObject);
void fn_vChangeCapabilities(tdstEngineObject *p_stObject, ubiU32 ulCapabilities, ubiS32 lMode);
void fn_vStandardGameSetCustomVectorSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex, MTH3D_tdstVector *p_stVector);
void fn_v_DynamicFree(tdstDynam *p_stDynam);
void *fn_h_GetCurrentDNMIdCard(HIE_tdstSuperObject *hSO);
void fn_vSuperObjectSetLastCollidedCharacter(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hCharacter);
HIE_tdstSuperObject *fn_hSuperObjectGetLastCollidedCharacter(HIE_tdstSuperObject *hSO);
void fn_vReputCharacterSuperObjectAtTheWorld(HIE_tdstSuperObject *hSO);
void fn_vPlayEvent(tdstEvent *p_stEvent, ubiU8 ucMode, HIE_tdstSuperObject *hSO);
void fn_vDesInitAllSubEvents(HIE_tdstSuperObject *hSO, tdstSubAnimInUse *p_stSubAnim);
void fn_vPlayLastSubEventsBeforeRestart(HIE_tdstSuperObject *hSO, tdstSubAnimInUse *p_stSubAnim);
void fn_vPlaySubEventsSinceLastOneNoLoop(HIE_tdstSuperObject *hSO, tdstSubAnimInUse *p_stSubAnim);
void fn_vPlayLastEventsBeforeRestart(HIE_tdstSuperObject *hSO);
void fn_vPlayEventsSinceLastOneNoLoop(HIE_tdstSuperObject *hSO);
void fn_vPlaySoundInGameMenu2D(ubiU32 ulSound);
void fn_vDeinitSoundInGameMenu2D(ubiU32 bResume);
void fn_vDecreaseGrad(void);
void fn_vIncreaseGrad(void);
void fn_vResetAllKeyRedef(void);
void fn_vSetRedefPadValue(int iRedef, ubiS16 swValue);
ubiS16 fn_swGetRedefPadValue(int iRedef);
void fn_vSetRedefKeyValue(int iRedef, ubiS16 swValue);
ubiS16 fn_swGetRedefKeyValue(int iRedef);
void fn_vInitInGameMenu2D(void);
void fn_vDesInitAlbumPage(void);
void fn_vChangeAreYouSureValue(void);
int fn_GetAreYouSureValue(void);
void SetAreYouSureValue(int iValue);
void fn_vReinitSpriteScale(void);
void fn_vXorEncrypt(ubiU8 *p_ucBuffer, int iLength, int iStep);
ubiS32 fn_b_ObjectAlreadyTreatedWithSPO(int iNb, void **a_pvObjects, void *p_vObject);
ubiU32 fn_uiReturnBppFromD3DFORMAT(ubiS32 eFormat);
void *fn_hGetVisualMaterialFromIndex(ubiU16 uwIndex);
ubiU32 GrassFX_bInProgress(void);
void GrassFx_vSetCurrentGrass(void *hElement);
ubiS32 MSWay_fn_lGetCurrentIndexInPath(tdstMSWay *p_stMSWay);
ubiS32 MSWay_fn_lGetFirstIndexInPath(tdstMSWay *p_stMSWay);
ubiS32 MSWay_fn_lGetLastIndexInPath(tdstMSWay *p_stMSWay);
ubiS32 MSWay_fn_lGetNumberWayPointInPath(tdstMSWay *p_stMSWay);
ubiS32 MSWay_fn_lSetCurrentIndexInPath(tdstMSWay *p_stMSWay, ubiS32 lIndex);
ubiS32 MSWay_fn_lIncrementCurrentIndexInPath(tdstMSWay *p_stMSWay, int iIncrement);
WP_tdstWayPoint *MSWay_fn_hGetWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex);
ubiS32 MSWay_fn_lLookForWPInMSWay(tdstMSWay *p_stMSWay, WP_tdstWayPoint *hWayPoint);
ubiU32 MSWay_fn_ulGetCapsForNextWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex);
ubiS32 MSWay_fn_lChangeCapsForNextWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex, ubiU32 ulCapabilities, ubiS32 lMode);
ubiS32 MSWay_fn_lGetWeightForNextWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex);
ubiS32 MSWay_fn_lChangeWeightForNextWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex, ubiS32 lWeight);
void MSWay_fn_vSetPath(tdstMSWay *p_stMSWay, WP_tdstGraph *hPath, char bIsCircular);
void MSWay_fn_vDesinitPath(tdstMSWay *p_stMSWay);
void fn_vMSWayDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vMSWayInit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vMSWayAlloc(tdstEngineObject *p_stObject);
ubiU8 fn_bMSLightGetPulse(tdstMSLight *p_stMSLight);
void fn_vMSLightSetPulse(tdstMSLight *p_stMSLight, ubiU8 bPulsing, MTH_tdxReal xStep, MTH_tdxReal xMaxRange);
ubiU8 fn_bMSLightGetGiroPhare(tdstMSLight *p_stMSLight);
void fn_vMSLightSetGiroPhare(tdstMSLight *p_stMSLight, ubiU8 bGiroPhare, MTH_tdxReal xStep);
ubiU8 fn_bMSLightGetLocalLight(tdstMSLight *p_stMSLight);
void fn_vMSLightSetLocalLight(tdstMSLight *p_stMSLight, ubiU8 bLocal);
ubiU8 fn_bMSLightGetOnlyLocalLight(tdstMSLight *p_stMSLight);
void fn_vMSLightSetOnlyLocalLight(tdstMSLight *p_stMSLight, ubiU8 bOnlyLocal);
GLI_tdstLight *fn_p_stMSLightGetLight(tdstMSLight *p_stMSLight);
SECT_tdstListOfDNMLights *fn_hMSLightGetLightNodeInSector(tdstMSLight *p_stMSLight);
ubiU8 fn_ucMSLightGetOnOff(tdstMSLight *p_stMSLight);
void fn_vMSLightSetOnOff(tdstMSLight *p_stMSLight, ubiU8 ucOnOff);
void fn_vMSLightSetNearFar(tdstMSLight *p_stMSLight, MTH_tdxReal xNear, MTH_tdxReal xFar);
void fn_vMSLightSetTypeOfLight(tdstMSLight *p_stMSLight, ubiS32 lType);
void fn_vMSLightSetColorRGBA(tdstMSLight *p_stMSLight, MTH_tdxReal xR, MTH_tdxReal xG, MTH_tdxReal xB, MTH_tdxReal xA);
void fn_vMSLightSetLittleAlpha(tdstMSLight *p_stMSLight, MTH_tdxReal xLittleAlpha);
void fn_vMSLightSetBigAlpha(tdstMSLight *p_stMSLight, MTH_tdxReal xBigAlpha);
void fn_vMSLightSetRLIParameter(tdstMSLight *p_stMSLight, ubiS32 lNbRLI, ubiS32 lFirst, ubiS32 lSecond, ubiS32 lBlendPercent);
ubiU8 fn_ucGetNumberOfRLIFromCharacter(HIE_tdstSuperObject *hSO, ubiU8 *p_ucFirst, ubiU8 *p_ucSecond, MTH_tdxReal *p_xBlend);
void fn_vLightDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vLightFree(tdstEngineObject *p_stObject);
void fn_vLightAlloc(tdstEngineObject *p_stObject);
ubiS32 fn_xMSSoundGetBackGroundDistance(tdstMSSound *p_stMSSound);
void fn_vMSSoundSetSaturationDistance(tdstMSSound *p_stMSSound, ubiS32 lDistance);
void fn_vMSSoundSetBackGroundDistance(tdstMSSound *p_stMSSound, ubiS32 lDistance);
void fn_vMSSoundSetMechaCharacter(tdstMSSound *p_stMSSound, HIE_tdstSuperObject *hCharacter);
void fn_vMSSoundDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vMSSoundInit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vMSSoundFree(tdstEngineObject *p_stObject);
void fn_vMSSoundAlloc(tdstEngineObject *p_stObject);
void fn_vAddMicro(tdstEngineObject *p_stObject);
void fn_vDeleteMicro(tdstEngineObject *p_stObject);
void fn_vRemoveAllMicros(void);
void fn_vMicroSetActivationFlag(tdstEngineObject *p_stObject, tdstMicro *p_stMicro, ubiU8 bActive);
tdstEngineObject *fn_hReturnHandleMicroFromIndex(ubiS32 lMicro);
ubiU8 fn_bGetMicroPosition(ubiS32 lMicro, MTH3D_tdstVector *p_stPosition);
ubiS32 fn_rGetMicroCoordinateX(ubiS32 lMicro);
ubiS32 fn_rGetMicroCoordinateY(ubiS32 lMicro);
ubiS32 fn_rGetMicroCoordinateZ(ubiS32 lMicro);
ubiU8 fn_bGetMicroTangent(ubiS32 lMicro, MTH3D_tdstVector *p_stTangent);
ubiU8 fn_bGetMicroNormal(ubiS32 lMicro, MTH3D_tdstVector *p_stNormal);
ubiU8 fn_bGetMicroVelocity(ubiS32 lMicro, MTH3D_tdstVector *p_stVelocity);
ubiS32 fn_rGetMicroVelocityX(ubiS32 lMicro);
ubiS32 fn_rGetMicroVelocityY(ubiS32 lMicro);
ubiS32 fn_rGetMicroVelocityZ(ubiS32 lMicro);
ubiS32 fn_rGetMicroTangentX(ubiS32 lMicro);
ubiS32 fn_rGetMicroTangentY(ubiS32 lMicro);
ubiS32 fn_rGetMicroTangentZ(ubiS32 lMicro);
ubiS32 fn_rGetMicroNormalX(ubiS32 lMicro);
ubiS32 fn_rGetMicroNormalY(ubiS32 lMicro);
ubiS32 fn_rGetMicroNormalZ(ubiS32 lMicro);
void fn_vMicroDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vMicroInit(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vMicroAlloc(tdstEngineObject *p_stObject);
void fn_vRemoveObjectInSectorList(HIE_tdstSuperObject *hCharacter);
void fn_vInsertObjectInSectorList(HIE_tdstSuperObject *hSector, HIE_tdstSuperObject *hCharacter);
void fn_vInitAllObjectsWhenPlayerDead(void);
void fn_vForceReinitAllObjects(void);
void fn_vInitAllObjectsWhenMapJustLoaded(void);
void fn_vDesactiveAnObject(tdstEngineObject *p_stObject);
tdstEngineObject *fn_p_stFreeEngineObject(tdstEngineObject *p_stObject);
void fn_vInitOneObject(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vDesinitOneObject(tdstEngineObject *p_stObject, ubiU32 eObjectInit);
void fn_vKillEngineObjectOrAlwaysByPointer(tdstEngineObject *p_stObject);
HIE_tdstSuperObject *fn_p_stFreeEngineSuperObject(HIE_tdstSuperObject *hSO);
void fn_vRemoveWorldSectInfo(void);
void fn_vPlugMicroOnSO(HIE_tdstSuperObject *hSO);
void InitArrayOfDynamicFunction(tdfnDynamicFunction *a_pfnFunctions, void *p_stDynamics);
void fn_vLastDesinitFamilyStructure(void);
void fn_vFirstInitObjectTypeStructure(void);
char *fn_szFindPersonalTypeNameOfPersonalType(ubiS32 lPersonalType);
ubiU8 fn_ucFindPersonalIdOfPersonalType(ubiS32 lPersonalType);
ubiU8 fn_ucFindFamilyIdOfFamilyType(ubiS32 lFamilyType);
void fn_vCopyObjectFromObjectTabletoAnother(tdstObjectsTablesList *p_stDst, tdstObjectsTablesList *p_stSrc, ubiU16 uwDstIndex, ubiU16 uwSrcIndex);
void fn_h_TmpStateFree(tdstState *h_State);
ubiU8 fn_hIfExistProhibitedState(tdstState *h_State, tdstState *h_Target);
tdstTransition *fn_hIfExistTransitionalWithTargetState(tdstState *h_State, tdstState *h_Target);
void fn_vUpdateSPOFlagsOfChannelForActivation(HIE_tdstSuperObject *hSO, ubiU8 bActive);
void fn_vTakeControlOfChannel(tdstEngineObject *p_stObject, ubiU16 uwChannel, ubiU8 bControlled);
void fn_vActivateChannel(HIE_tdstSuperObject *hSO, ubiU16 uwChannel, ubiU8 bActive);
void fn_vFreeCSOList(tdstAChannel **p_hList);
void fn_vInitCSOList(tdstAChannel **p_hList, ubiU32 ulNb);
ubiS32 fn_hMorphListIndex(tdstMorphList *hList, ubiU16 uwChannel);
void fn_vRemoveChannelFromMorphList(tdstMorphList *hList, ubiU16 uwChannel);
void fn_vPutMorphElementInChannel(tdstMorphList *hList, ubiU16 uwChannel, ubiS16 wIndex);
void *fn_hGetMorphedObjectInChannel(tdstMorphList *hList, ubiU16 uwChannel);
void fn_vInitMorphList(tdstMorphList **p_hList);
ubiU8 fn_bObjectTypeAnimationLinkBis(R3_intptr_t lParam1, ubiS32 lUnused, ubiS32 lParam2);
ubiS32 fn_s32ObjectTypeAnimationVX(R3_intptr_t lParam);
ubiS32 fn_s32ObjectTypeAnimationVY(R3_intptr_t lParam);
ubiS32 fn_s32ObjectTypeAnimationVZ(R3_intptr_t lParam);
void fn_vFreeTransitionAllocatedMemory(void);
void fn_vFreeLevelAllowedMemory(void);
void fn_vFreeMorphList(tdstMorphList **p_hList);
ubiU32 fn_ulR3GetEnvNbCage(ubiU32 ulEnv);
void fn_vR3SetEnvNbCage(ubiU32 ulEnv, ubiU32 ulNbCage);
ubiU32 fn_ulR3GetEnvScore(ubiU32 ulEnv);
ubiU32 fn_ulR3GetEnvScoreWithRevisit(ubiU32 ulEnv);
void fn_vR3SetEnvScoreWithRevisit(ubiU32 ulEnv, ubiU32 ulScore);
void fn_vR3SetCurrentEnvNumber(ubiS32 lEnv);
void fn_vR3ReInitScore(void);
void fn_vR3SetNbCineOpen(ubiU32 ulNb);
void fn_vR3SetNbBonusOpen(ubiU32 ulNb);
void fn_vR3SetEndOfGame(ubiU32 ulEndOfGame);
void fn_v_TranslateMechanicsImmediateTeleportation(void *p_stDynamics, MTH3D_tdstVector *p_stDelta);
void fn_v_TranslateOneSpoImmediateTeleportation(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stDelta);
void fn_v_TranslateOneCharacterWithMechanicsImmediateTeleportation(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stDelta);
void fn_v_TranslateOneCharacterImmediateTeleportation(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stDelta);
void fn_v_TranslateOneWaypointImmediateTeleportation(WP_tdstWayPoint *hWP, MTH3D_tdstVector *p_stDelta);
void fn_v_RotateOneSpoLinkedToOneSPO(HIE_tdstSuperObject *hSO, MAT_tdstTransformation *p_stRotation);
void fn_v_RotateOneCharacterLinkedToOneSPO(HIE_tdstSuperObject *hSO, MAT_tdstTransformation *p_stRotation);
void fn_v_RotateOneWayPointLinkedToOneSPO(WP_tdstWayPoint *hWP, MAT_tdstTransformation *p_stRotation);
void fn_v_SetRotationMechanicsImmediateTeleportation(void *p_stDynamics, HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ, MTH3D_tdstVector *p_stK);
void fn_v_SetRotationOneCharacterImmediateTeleportation(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ, MTH3D_tdstVector *p_stK);
void fn_vReinitSOLTranslation(tdstSuperObjectLinks *p_stLinks);
void fn_vReinitSOLRotation(tdstSuperObjectLinks *p_stLinks);
void fn_vReinitSOL(tdstSuperObjectLinks *p_stLinks);
void fn_v_TranslateSOL(tdstSuperObjectLinks *p_stLinks, MTH3D_tdstVector *p_stDelta);
ubiS32 fn_lGetZdxListNumberOfElements(ubiU8 ucType, HIE_tdstSuperObject *hCharacter);
COL_tdstCollideObject *fn_hGetCollideZdxOfTypeAtIndex(ubiU8 ucType, ubiU16 uwIndex, HIE_tdstSuperObject *hCharacter);
COL_tdstCollideObject *fn_hIsThisZoneActive(HIE_tdstSuperObject *hCharacter, ubiU8 ucType, ubiU8 ucIndex);
GMT_tdstGameMaterial *fn_hIsTypeExistsInGeoObj(COL_tdstCollideObject *p_stGeoObj, ubiU16 uwType);
ubiU8 fn_bIsThisZdeInClashWithCharacterZdeOfTypes(COL_tdstCollideObject *p_stZde, MAT_tdstTransformation *p_stMatrix, HIE_tdstSuperObject *hCharacter, ubiU16 uwType);
ubiU8 fn_bThisTypeFromOneVsThisTypeFromTwo(HIE_tdstSuperObject *hCharacter1, ubiU16 uwType1, HIE_tdstSuperObject *hCharacter2, ubiU16 uwType2);
ubiU8 fn_bThisZdeFromOneVsThisZdeFromTwo(HIE_tdstSuperObject *hCharacter1, ubiU8 ucZdx1, ubiU8 ucParam1, HIE_tdstSuperObject *hCharacter2, ubiU8 ucZdx2, ubiU8 ucParam2);
ubiU8 fn_bThisZdeFromOneVsAllZdeFromTwo(HIE_tdstSuperObject *hCharacter1, ubiU8 ucZdx1, ubiU8 ucParam1, HIE_tdstSuperObject *hCharacter2, ubiU16 uwType);
void fn_vGetAllCharacterInContactWithThisGeoObj(HIE_tdstSuperObject *hCharacter, COL_tdstCollideObject *p_stGeoObj, MAT_tdstTransformation *p_stMatrix, HIE_tdstSuperObject **a_hList, ubiU16 uwType, ubiS32 lMax, ubiS32 *p_lCount);
void fn_vGetAllCharactersInContactWithThisModuleZde(HIE_tdstSuperObject *hCharacter, ubiU8 ucChannel, HIE_tdstSuperObject **a_hList, ubiU16 uwType, ubiS32 lMax, ubiS32 *p_lCount);
void fn_vGetAllCharactersInContactWithThisZde(HIE_tdstSuperObject *hCharacter, ubiU8 bModule, ubiU8 ucZde, HIE_tdstSuperObject **a_hList, ubiU16 *p_uwNb, ubiU16 uwType);
void fn_vThisTypeVsThisType(HIE_tdstSuperObject *hCharacter, ubiU16 uwType1, ubiU16 uwType2, HIE_tdstSuperObject **a_hList, ubiU16 *p_uwNb);
ubiU8 fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(HIE_tdstSuperObject *hCharacter1, ubiU8 ucZdx, ubiU8 ucParam, HIE_tdstSuperObject *hCharacter2);
ubiU8 fn_bIsCharacterTWODetectedByCharacterOne(HIE_tdstSuperObject *hCharacter1, HIE_tdstSuperObject *hCharacter2);
void fn_vDetectAllObjectsInThisModule(HIE_tdstSuperObject *hCharacter, COL_tdstCollideObject *p_stGeoObj, MAT_tdstTransformation *p_stMatrix, HIE_tdstSuperObject **a_hList, ubiS32 lMax, ubiS32 *p_lCount);
void fn_vGetAllObjectsInZdd(HIE_tdstSuperObject *hCharacter, ubiU8 bModule, ubiU8 ucZdd, HIE_tdstSuperObject **a_hList, ubiU16 *p_uwNb);
COL_tdstCollideObject *fn_hStaticMakeOneObjectFromManyZdx(ubiU8 ucType, HIE_tdstSuperObject *hCharacter);
COL_tdstCollideObject *fn_hMakeOneObjectFromManyZdx(ubiU8 ucType, HIE_tdstSuperObject *hCharacter);
void fn_vFirstTimeInitCollisionGeometricObject(void);
void fn_v_QuatSlerp(MTH_tdxReal *p_xDst, MTH_tdxReal *p_xQ1, MTH_tdxReal *p_xQ2, MTH_tdxReal xT);
void fn_v_InterpolBetweenKeys(tdstA3dKeyFrame *p_stKey, tdstA3dKeyFrame *p_stNext, tdstA3dChannel *p_stChannel, tdstInterpolatedPosition *p_stPos, ubiU16 uwUnused, MTH_tdxReal xT);
void fn_v_MergePositions(tdstA3dChannel *p_stChannel, tdstAChannel *p_stAChannel, ubiU8 ucKeepBase);
void fn_vComputeFinalFrameMatrixForInterAnim(HIE_tdstSuperObject *hSO, tdstAnim3d *p_stAnim, MTH_tdxReal xFrame);
void fn_vComputeFinalFrameMatrix(HIE_tdstSuperObject *hSO, tdstAnim3d *p_stAnim, MTH_tdxReal xFrame);
void fn_vUpdateFrameForInterAnim(void *hSO, tdstFrame3d *p_stFrame3d, tdstAnim3d *p_stAnim, ubiU16 uwFrame);
void fn_vUpdateFrame(void *hSO, tdstFrame3d *p_stFrame3d, tdstAnim3d *p_stAnim, ubiU16 uwFrame);
void fn_vUpdateFrameForSubAnim(void *hSO, tdstFrame3d *p_stFrame3d, tdstAnim3d *p_stAnim, ubiU16 uwFrame, ubiU8 ucParam);
void fn_vUpdateFrameMatrix(void *hSO, tdstFrame3d *p_stFrame3d, tdstAnim3d *p_stAnim, MTH_tdxReal xFrame, ubiU8 ucForce, tdstAChannel *a_stAChannels);
void fn_vUpdateFrameMatrixForSubAnim(void *hSO, tdstFrame3d *p_stFrame3d, tdstAnim3d *p_stAnim, MTH_tdxReal xFrame, tdstAChannel *a_stAChannels, ubiU8 ucUnused, ubiU8 ucFade);
void fn_vUpdateFrameMatrixForInterAnim(void *hSO, tdstFrame3d *p_stFrame3d, tdstAnim3d *p_stAnim, MTH_tdxReal xFrame, ubiU8 ucForce, tdstAChannel *a_stAChannels);
MTH3D_tdstVector *fn_p_stGetLinearSpeedVectorForInterAnim(tdstAnim3d *p_stAnim, ubiU16 uwFrame);
ubiU8 fn_bTestSamePosition(tdstAnim3d *p_stAnim1, tdstAnim3d *p_stAnim2, ubiU16 uwFrame1, ubiU16 uwFrame2);
tdstAnim3d *fn_p_stCreateIntermediateAnimation(tdstAnim3d *p_stAnim1, tdstAnim3d *p_stAnim2, ubiU16 uwFrame1, ubiU16 uwFrame2, ubiU32 ulNbFrames, MTH_tdxReal xCurve);
tdstState *fn_hMergeAnimForInterpolation(tdstAnim3d *p_stAnim, ubiU16 uwFrame, tdstState *p_stState, ubiU16 uwFrame2, HIE_tdstSuperObject *hSO, ubiU32 ulNbFrames, MTH_tdxReal xCurve);
void fn_vInitSoundInGameMenu2D(ubiU32 ulPause);
void fn_vUpdateVolumeLineGameMenu2D(ubiU32 ulLine, ubiU32 ulValue, ubiU32 ulMax);
void ChangeWaitForPressAKeyToRedef(void);
int fn_iAppendKey(ubiU8 *p_ucBuffer, int iLength, const ubiU8 *p_ucKey, int iBits);
void fn_vEncrypt(ubiU8 *p_ucBuffer, int iLength);
void fn_vEncodeKey(ubiU8 *p_szCode, ubiU32 ulScore, ubiU32 ulNbCages, ubiU32 ulKey);
void fn_vPreviousSelection(void);
void fn_vNextSelection(void);
void fn_vPreviousSelectionNoWrap(void);
void fn_vNextSelectionNoWrap(void);
void fn_vReinitGrayedEntries(int iPage);
void fn_vChangeCurrentValue(signed char cValue);
void DesinitGameMenu2D(void);
void fn_vSetStereoGameMenu2D(ubiU32 ulStereo);
void fn_vUpdatePlayerGameName(void);
void fn_vValidateAllOption(void);
void fnInvertPad(void);
void fn_vChangeCurrentSelectedChar(void);
void fn_vGenFree(void *p_vPointer, ubiU8 ucChannel);
void fn_vStaFree(void *p_vPointer, ubiU8 ucChannel);
void *fn_p_vDynAlloc(ubiU32 ulSize, ubiU8 ucChannel);
void *fn_p_vDynRealloc(void *p_vPointer, ubiU32 ulSize, ubiU8 ucChannel);
void *fn_p_vStaAlloc(ubiU32 ulSize, ubiU8 ucChannel);
void *fn_p_vStaRealloc(void *p_vPointer, ubiU32 ulSize, ubiU8 ucChannel);
void fn_vAnimeBeginPage(void);
void fn_vAnimeEndPage(void);
void fn_vUpdateSelectedTextSize(void);
void fn_vDraw2DSelectedSpriteWithPercentAndUVs(GLD_tdstViewportAttributes *p_stVpt, MTH_tdxReal xX1, MTH_tdxReal xY1, MTH_tdxReal xX2, MTH_tdxReal xY2, MTH_tdxReal xU1, MTH_tdxReal xU2, MTH_tdxReal xV1, MTH_tdxReal xV2, struct GLI_tdstMaterial_ *p_stMaterial);
void fn_vDrawRecapPage(void);
void ActivateInGameMenu2D(void);
void ActivateInGameMenu2DStart(void);
void ActivateInGameMenu2DBonus(int iBonusType);
void ReturnFromSubMenu(void);
void fn_vSpecificManageMenu2D(void);
/* </prototypes> */

#endif
