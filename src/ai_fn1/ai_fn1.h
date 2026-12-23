/*
 * ai_fn1.h — lot AI n° 1 : mots-clés, conditions, fonctions et procédures de l'IA (scripts des personnages) et
 * leurs aides (Toby, recherche de persos, méta-actions…). Globales : src/ai_fn1/globals.tsv.
 *
 * Conventions des scripts : une condition, une fonction ou une procédure reçoit le nœud qui suit le sien
 * (p_stNode) ; son identifiant est donc p_stNode[-1].lParam. Les arguments sont évalués par fn_p_stEvalTree,
 * qui rend le nœud suivant. Un « perso » dans une valeur de l'IA est un objet moteur (tdstEngineObject *).
 *
 * EN: ai_fn1.h — AI batch no. 1: AI keywords, conditions, functions and procedures (character scripts) and
 * their helpers (Toby, character search, meta-actions…). Globals: src/ai_fn1/globals.tsv.
 *
 * Script conventions: a condition, a function or a procedure receives the node that follows its own
 * (p_stNode); its identifier is therefore p_stNode[-1].lParam. The arguments are evaluated by fn_p_stEvalTree,
 * which returns the next node. A "character" in an AI value is an engine object (tdstEngineObject *).
 */
#ifndef R3_AI_FN1_H
#define R3_AI_FN1_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../hie/hie.h"
#include "../ai/ai.h"
#include "../mec/mec.h"
#include "../gam/gam_object.h"
#include "../gam/gam_engine_struct.h"
#include "../wp/wp_types.h"

/* ---------------------------------------------------------------------------------------------------------
 * Types propres à ce lot (les types partagés sont dans src/ai/ai.h, src/gam, src/dnm, src/wp…)
 * ---------------------------------------------------------------------------------------------------------
 * EN: ---------------------------------------------------------------------------------------------------------
 * Types specific to this batch (shared types are in src/ai/ai.h, src/gam, src/dnm, src/wp…)
 * --------------------------------------------------------------------------------------------------------- */

/* Mots-clés (lParam d'un nœud de type AI_C_ucNodeTypeKeyWord)
 * EN: Keywords (lParam of a node of type AI_C_ucNodeTypeKeyWord) */
#define AI_C_lKeyWordIf 0
#define AI_C_lKeyWordIfNot 1
#define AI_C_lKeyWordIfDebug 14
#define AI_C_lKeyWordIfNotU64 15
#define AI_C_lKeyWordThen 17               /* supposé : sauté derrière un « si » faux
                                            * EN: assumed: skipped behind a false "if" */
#define AI_C_lKeyWordWhile 34
#define AI_C_lKeyWordEndWhile 36

/* Erreur signalée pour un identifiant inattendu (supposé)
 * EN: Error reported for an unexpected identifier (assumed) */
#define AI_C_uwErrorUnknownId 43
#define AI_C_uwErrorUnknownFunctionId 39
#define AI_C_uwErrorUnknownProcedureId 40

#define AI_C_ulCustomBitsTooFarMask 0x004c0000u    /* bits des données standard qui autorisent le test « trop loin »
                                                    * EN: bits of the standard data that allow the "too far" test */
#define AI_C_ucMiscFlagTooFar 0x80u


/* ulCurrSurfaceState (noms supposés) | EN: ulCurrSurfaceState (assumed names) */
#define AI_C_ulSurfaceGround 0x00000001u
#define AI_C_ulSurfaceWall 0x00000004u
#define AI_C_ulSurfaceCeiling 0x00000010u
#define AI_C_ulSurfaceWater 0x00000040u
#define AI_C_ulSurfaceCharacter 0x00010000u

/* Valeur absolue par les bits (l'original efface le bit de signe en mémoire)
 * EN: Absolute value through the bits (the original clears the sign bit in memory) */
#define M_Abs(x) R3_BitsFloat(R3_FloatBits(x) & 0x7FFFFFFFu)
#define AI_C_xNullEpsilon 9.999999747378752e-06f

/* Emplacement de marqueur de musique (40 octets ; 48 en natif). Rempli par CMusicMarkerNotifTarget::fv_vVarChanged
 * (0x1e6ab0) quand le gestionnaire de thème change sMarker : nom = préfixe des marqueurs reçus (strnicmp)
 * EN: Music marker slot (40 bytes; 48 on native). Filled by CMusicMarkerNotifTarget::fv_vVarChanged
 * (0x1e6ab0) when the theme manager changes sMarker: name = prefix of the received markers (strnicmp) */
typedef struct AI_tdstMusicMarkerSlot {
    char szName[0x20];                             /* +0x00 nom de l'emplacement (préfixe des marqueurs)
                                                    * EN: +0x00 slot name (marker prefix) */
    char *szMarker;                                /* +0x20 tampon : dernier marqueur reçu
                                                    * EN: +0x20 buffer: last marker received */
    ubiS32 lSize;                                  /* +0x24 taille du tampon | EN: +0x24 buffer size */
} AI_tdstMusicMarkerSlot;
R3_CHECK_OFFSET(AI_tdstMusicMarkerSlot, szMarker, 0x20);
R3_CHECK_OFFSET(AI_tdstMusicMarkerSlot, lSize, 0x24);

/* Objet de collision (COL_tdstCollideObject, vue partielle)
 * EN: Collision object (COL_tdstCollideObject, partial view) */
typedef struct AI_tdstCollideObject {
    ubiU8 aUnknown00[8];
    MTH3D_tdstVector *d_stListOfPoints;            /* +0x08 */
    ubiS16 *d_xListOfElementsTypes;                /* +0x0c */
} AI_tdstCollideObject;

/* Cinématique (vue partielle) | EN: Cinematic (partial view) */
typedef struct AI_tdstCine {
#ifndef R3_NATIVE
    ubiU8 aUnknown00[0x1c];
#else
    /* natif : même début que CINE_tdstCine_ (src/cine/cine.h : ancre des acteurs, maillon de liste, lancée) ; avec
     * 0x1c octets, l'événement tombait dans la moitié haute de p_stNext, que la remise à 0 tronquait
     * EN: native: same start as CINE_tdstCine_ (src/cine/cine.h: actor anchor, list link, started); with
     * 0x1c bytes, the event fell into the high half of p_stNext, which the reset to 0 truncated */
    void *a2_pvUnknown00[2];
    ubiS32 lUnknown08;
    void *a3_pvUnknown0c[3];
    ubiU8 a4_ucUnknown18[4];
#endif
    ubiS32 lGeneratedEvent;                        /* +0x1c événement généré (supposé) = CINE_tdstCine_.ulUnknown1c
                                                    * EN: +0x1c generated event (assumed) =
                                                    * CINE_tdstCine_.ulUnknown1c */
} AI_tdstCine;

/* Méta-action (20 octets) | EN: Meta-action (20 bytes) */
typedef struct AI_tdstMetaActionEntry {
    void *p_fnInit;                                /* +0x00 */
    void *p_fnFunction;                            /* +0x04 */
    char szTypeInParam[12];                        /* +0x08 */
} AI_tdstMetaActionEntry;

/* Distances d'atténuation d'un son (virgule fixe 16.16) | EN: Attenuation distances of a sound (16.16 fixed point) */
typedef struct AI_tdstRollOffParam {
    ubiS32 lSaturationDistance;
    ubiS32 lBackGroundDistance;
} AI_tdstRollOffParam;

/* Gestionnaire de chargement (tdstLoaderHandler, contenu inconnu : 64 octets réservés comme dans l'original)
 * EN: Load manager (tdstLoaderHandler, content unknown: 64 bytes reserved as in the original) */
typedef struct AI_tdstLoaderHandler {
    ubiU8 aUnknown[64];
} AI_tdstLoaderHandler;


/* Secteur (SECT_tdstSector, vue partielle) — voir sect.h | EN: Sector (SECT_tdstSector, partial view) — see sect.h */
typedef struct AI_tdstSectorListNode {
    ubiU8 aUnknown00[4];
    HIE_tdstSuperObject *hSector;                  /* +0x04 */
    struct AI_tdstSectorListNode *p_stNext;        /* +0x08 */
} AI_tdstSectorListNode;
typedef struct AI_tdstCharacterListNode {
    HIE_tdstSuperObject *hCharacter;               /* +0x00 */
    struct AI_tdstCharacterListNode *p_stNext;     /* +0x04 */
} AI_tdstCharacterListNode;
/* Ancre LST2 (premier, dernier, nombre) des listes du secteur que ces fonctions ne parcourent pas : typée pour que
 * la disposition native suive celle de SECT_tdstSector (pointeurs de 8 octets)
 * EN: LST2 anchor (first, last, count) of the sector lists that these functions do not traverse: typed so that
 * the native layout follows that of SECT_tdstSector (8-byte pointers) */
typedef struct AI_tdstSectorAnchor {
    void *p_vFirst;
    void *p_vLast;
    ubiS32 lNumber;
} AI_tdstSectorAnchor;
/* Champs typés comme SECT_tdstSector (src/sect/sect.h) : une vue aux octets inconnus (ancien aUnknown04[0x20],
 * aUnknown30[]) gardait les décalages 32 bits en natif, où le nombre de voisins graphiques et leur liste étaient lus
 * dans l'ancre des lumières statiques
 * EN: Fields typed like SECT_tdstSector (src/sect/sect.h): a view with unknown bytes (old aUnknown04[0x20],
 * aUnknown30[]) kept the 32-bit offsets on native, where the number of graphic neighbors and their list were read
 * in the anchor of the static lights */
typedef struct AI_tdstSector {
    AI_tdstCharacterListNode *p_stFirstCharacter;  /* +0x00 stListOfCharacters */
    void *p_vLastCharacter;                        /* +0x04 */
    ubiS32 lNbCharacters;                          /* +0x08 */
    AI_tdstSectorAnchor stStaticLights;            /* +0x0c */
    AI_tdstSectorAnchor stDNMLights;               /* +0x18 */
    AI_tdstSectorListNode *p_stFirstGraphicNeighbour; /* +0x24 stListOfSectorsInGraphicInteraction */
    AI_tdstSectorListNode *p_stLastGraphicNeighbour;  /* +0x28 */
    ubiS32 lNbGraphicNeighbours;                      /* +0x2c */
    AI_tdstSectorAnchor a_stInteractions[4];       /* +0x30 collision, activité, son, événements sonores
                                                    * EN: +0x30 collision, activity, sound, sound events */
    MTH3D_tdstVector stMinPoint;                   /* +0x60 */
    MTH3D_tdstVector stMaxPoint;                   /* +0x6c */
    MTH_tdxReal xZFar;                             /* +0x78 */
    ubiU8 aUnknown7c[4];                           /* +0x7c */
    void *pSkyVisualMaterial;                      /* +0x80 */
    ubiU8 aUnknown84[4];                           /* +0x84 */
    HIE_tdstSuperObject *h_PreviousSectorInList;   /* +0x88 */
    HIE_tdstSuperObject *h_NextSectorInList;       /* +0x8c */
    ubiU8 aUnknown90[0x9c - 0x90];                 /* +0x90 (entiers et octets) | EN: +0x90 (integers and bytes) */
    ubiS32 lTransitionSectorId;                    /* +0x9c (supposé) | EN: +0x9c (assumed) */
} AI_tdstSector;
R3_CHECK_OFFSET(AI_tdstSector, lNbGraphicNeighbours, 0x2c);
R3_CHECK_OFFSET(AI_tdstSector, lTransitionSectorId, 0x9c);
R3_CHECK_OFFSET(AI_tdstSector, lTransitionSectorId, 0x9c);


/* Toby : rubans de segments (5 au plus), tracés avec un matériau commun
 * EN: Toby: segment ribbons (5 at most), drawn with a common material */
typedef struct AI_tdstTobySegment {
    MTH4D_tdstVector stA;                          /* +0x00 (w = 1) */
    MTH4D_tdstVector stB;                          /* +0x10 (w = 1) */
} AI_tdstTobySegment;
typedef struct AI_tdstToby {
    ubiU32 ulNbAllocated;                          /* +0x00 */
    ubiU32 ulNbUsed;                               /* +0x04 */
    MTH_tdxReal xTransparency;                     /* +0x08 */
    AI_tdstTobySegment *d_stSegments;              /* +0x0c */
} AI_tdstToby;
#define AI_C_ulNbToby 5

/* Pile des boucles « tant que » (12 octets par niveau) | EN: Stack of the "while" loops (12 bytes per level) */
typedef struct AI_tdstWhileLoop {
    tdstNodeInterpret *p_stBody;                   /* +0x00 premier nœud du corps | EN: +0x00 first node of the body */
    tdstNodeInterpret *p_stWhile;                  /* +0x04 nœud du mot-clé | EN: +0x04 node of the keyword */
    tdstNodeInterpret *p_stCondition;              /* +0x08 */
} AI_tdstWhileLoop;

/* ---------------------------------------------------------------------------------------------------------
 * Fonctions appelées (autres modules ; l'original est appelé si elles ne sont pas recompilées ici)
 * ---------------------------------------------------------------------------------------------------------
 * EN: ---------------------------------------------------------------------------------------------------------
 * Called functions (other modules; the original is called if they are not rewritten here)
 * --------------------------------------------------------------------------------------------------------- */
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);
void HMU_fn_vFree(void **p_p_vBlock, ubiU8 ucChannel);

tdstNodeInterpret *fn_p_stSwapNextParameter(tdstNodeInterpret *p_stNode);
tdstNodeInterpret *fn_p_stSkipThisArgument(tdstNodeInterpret *p_stNode);
tdstNodeInterpret *fn_p_stIntelligenceEvalTreeEngine(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                     tdstGetSetParam *p_stParam);
tdstNodeInterpret *fn_p_stOperatorGetPerso(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                           HIE_tdstSuperObject **p_hPerso);
void fn_vGetUltraOperatorPerso(ubiU8 ucOperator, HIE_tdstSuperObject *hSO, HIE_tdstSuperObject **p_hPerso);
void fn_vOnAIErm_M_UpdateLastError(ubiU16 uwError, char *szMessage);
ubiU8 fn_ucSetDsgVar(ubiU8 ucVar, ubiU8 ucIndex, AI_tdstMind *p_stMind, tdstGetSetParam *p_stParam);

void *MC_fn_hGetFirstMainCharNode(void);
HIE_tdstSuperObject *MC_fn_hGetCharacterInMainCharacterNode(void *hNode);
HIE_tdstSuperObject *fn_h_StandardGameGetSuperObject(tdstStandardGame *p_stStdGame);
ACP_tdxBool GAM_fn_bIsCharacterActive(HIE_tdstSuperObject *hSO);
ubiU32 fn_ulGetCapabilities(tdstEngineObject *p_stEngineObject);
DNM_stDynamics *fn_p_stDynamGetDynamics(tdstDynam *p_stDynam);

/* Le résultat de ces fonctions est rangé tel quel (mot entier) par l'original : rendu ici sur 32 bits
 * EN: The result of these functions is stored as is (whole word) by the original: returned here on 32 bits */
ACP_tdxBool SND_fn_bIsTypePlayingSound(ubiS32 lTypeId);
ACP_tdxBool SND_fn_bGetStereoSound(void);
ACP_tdxBool SAV2_LastError(void);
ubiU8 fn_bTestCustomBitSubAnim(HIE_tdstSuperObject *hSO, ubiU32 ulA, ubiU32 ulB);
ubiU8 fn_bTestSubAnim(HIE_tdstSuperObject *hSO, ubiU32 ulSubAnim);
ubiU8 fn_bTestSubAnimNearEnd(HIE_tdstSuperObject *hSO, ubiU32 ulSubAnim);
ACP_tdxBool PLA_fn_bTestIfActorIsInSmoothAnim(HIE_tdstSuperObject *hSO);
ACP_tdxBool PLA_fn_bTestIfEndOfAnim(HIE_tdstSuperObject *hSO);
ACP_tdxBool PLA_fn_bTestIfEndOfAction(HIE_tdstSuperObject *hSO);
ACP_tdxBool PLA_fn_bTestCurrentAction(HIE_tdstSuperObject *hSO, void *hAction);
ubiU8 fn_ucGetStateCustomBits(void *hState);
ACP_tdxBool PLA_fn_bTestNewState(HIE_tdstSuperObject *hSO, void *hState);
DNM_tdstReport *fn_pstGetDNMReport(HIE_tdstSuperObject *hSO);
char *fn_szGetStringFromTextOrStringParam(tdstGetSetParam *p_stParam);
void *CINE_fn_pFindCine(char *szName);
ubiU8 CINE_fn_bIsCinePlaying(void *p_stCine);
ubiU8 SAV2_fn_bIsExist(char *szName);
ubiU8 IPT_fn_bIsValidJoystick(ubiU8 ucJoystick);
ubiU8 fn_bGetIfCharacterIsInAlwaysActiveCharacterList(HIE_tdstSuperObject *hSO);
ubiU8 fn_bGetIfCharacterIsInAlwaysActiveCharacterListAndDynamicallyActived(HIE_tdstSuperObject *hSO);
ubiS8 IPO_fn_bRLITransitionInProgress(void);
ubiU8 fn_ucIsAlwaysGeneratedByMe(HIE_tdstSuperObject *hAlways, HIE_tdstSuperObject *hGenerator);
ubiU8 fn_b3dDataGetUserEventFlag(tdst3dData *p_st3dData, ubiU8 ucEvent, MAT_tdstTransformation *p_stMatrix);
ubiU8 fn_ucMSLightGetOnOff(void *p_stMSLight);
ubiU8 fn_bMSLightGetPulse(void *p_stMSLight);
ubiU8 fn_bMSLightGetGiroPhare(void *p_stMSLight);
HIE_tdstSuperObject *GAM_fn_hGetCurrentSector(HIE_tdstSuperObject *hSO);
void fn_vGetCenterOfBoundingVolume(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stCenter);
ubiU8 fn_ucCollSetGetColliderPriority(void *p_stCollSet);
void fn_vCollSetSetColliderPriority(void *p_stCollSet, ubiU8 ucPriority);
ubiU16 fn_uwGetNbEngineFrameSinceLastMechEvent(HIE_tdstSuperObject *hSO);
ubiS8 fn_bFindPersoInList(void *p_stList, HIE_tdstSuperObject *hPerso);
ubiS8 fn_bFindModelInList(void *p_stList, void *p_stModel);
ubiS8 fn_bFindFamilyInList(void *p_stList, void *p_stFamily);
HIE_tdstSuperObject *MEC_fn_hGetFatherActor(HIE_tdstSuperObject *hSO);
ubiU8 fn_bThisZdeFromOneVsThisZdeFromTwo(HIE_tdstSuperObject *hSO1, ubiU8 ucType1, ubiU8 ucZde1,
                                         HIE_tdstSuperObject *hSO2, ubiU8 ucType2, ubiU8 ucZde2);
ubiU8 fn_bThisZdeFromOneVsAllZdeFromTwo(HIE_tdstSuperObject *hSO1, ubiU8 ucType1, ubiU8 ucZde1,
                                        HIE_tdstSuperObject *hSO2, ubiU16 uwType2);
ubiU8 fn_bThisTypeFromOneVsThisTypeFromTwo(HIE_tdstSuperObject *hSO1, GMT_tdxMask xMask1,
                                           HIE_tdstSuperObject *hSO2, GMT_tdxMask xMask2);
ubiU8 fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(HIE_tdstSuperObject *hSO1, ubiU8 ucType, ubiU8 ucZdd,
                                                       HIE_tdstSuperObject *hSO2);
ubiU8 fn_bIsCharacterTWODetectedByCharacterOne(HIE_tdstSuperObject *hSO1, HIE_tdstSuperObject *hSO2);
ubiU8 fn_ucAtLeastOnePersoInZdd(HIE_tdstSuperObject *hSO, ubiU8 ucType, ubiS16 wZdd);
ubiU8 IPT_fn_bIsValidated(void *p_stEntry);
ubiU8 IPT_fn_bIsJustValidated(void *p_stEntry);
ubiU8 IPT_fn_bIsInvalidated(void *p_stEntry);
ubiU8 IPT_fn_bIsJustInvalidated(void *p_stEntry);
ubiU8 IPT_fn_bIsValidatedPadButton(ubiU8 ucPad, ubiU8 ucButton);
ubiU8 IPT_fn_bIsInvalidatedPadButton(ubiU8 ucPad, ubiU8 ucButton);
ubiU8 IPT_fn_bIsJustValidatedPadButton(ubiU8 ucPad, ubiU8 ucButton);
ubiU8 IPT_fn_bIsJustInvalidatedPadButton(ubiU8 ucPad, ubiU8 ucButton);
ubiS32 SND_fn_iGetNbMusicMarkerSlots(void);
AI_tdstMusicMarkerSlot *SND_fn_p_stGetMusicMarkerSlots(void);
ubiU8 SND_fn_bIsSoundPlaying(R3_uintptr_t lRefEvt);   /* SND_tduRefEvt : pointeur en natif
                                                       * EN: SND_tduRefEvt: pointer on native */
ubiS32 SND_fn_s32GetVolumeLineSound(ubiS32 lLine);
ubiS32 SND_fn_s32GetSoundHandleState(R3_intptr_t lIndice, ubiS32 lType, ubiS32 lHandle);
ubiS32 SND_fn_hGetCurrentSoundHandle(void);
ubiS32 AGO3_dwGetLastHandle(void);
ACP_tdxBool WAT_bTestCaps(void *p_vParam);
ACP_tdxBool GLI_DX8_fn_bLightReflectionTestCaps(void *p_vParam);
void GLI_vSinusEffetOn3DVertex(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc);
ubiS16 fn_wBbDeclareVariable2Monitor(void *p_vAddress, ubiU32 ulSize, char *szName, ubiU8 ucType);
void SAV2_fn_xGetASingleValue(char *szName, void *p_vValue);
void SAV2_fn_vDeletePipelineElement(char *szName);
void SAV2_fn_xGetAValueAtIndex(char *szName, ubiU32 ulIndex, void *p_vValue);
ubiU8 SAV2_fn_ucGetNumberOfExistingSave(void);
void IPT_fn_vGetGlobalVectorForPadNumber(ubiU8 ucPad, MTH3D_tdstVector *p_stVector);
ubiS16 IPT_fn_vGetHAxisForPadNumber(ubiU8 ucPad);
ubiS16 IPT_fn_wGetVAxisForPadNumber(ubiU8 ucPad);
MTH_tdxReal IPT_fn_xGetAnalogForceForPadNumber(ubiU8 ucPad);
MTH_tdxReal IPT_fn_xGetTrueAnalogForceForPadNumber(ubiU8 ucPad);
MTH_tdxReal IPT_fn_xGetRotationAngleForPadNumber(ubiU8 ucPad);
ubiS32 IPT_fn_xGetSectorForPadNumber(ubiU8 ucPad);
ubiU8 IPO_fn_ucGetRLITableIndex(char *szName);
void *MC_fn_hGetNextMainCharNode(void *hNode);
ubiU8 fn_ucGetDsgVar(ubiU8 ucVar, ubiU8 ucIndex, AI_tdstMind *p_stMind, tdstGetSetParam *p_stParam);
ubiU8 GAM_MultiVP_fn_ucGetNumberOfPlayers(void);
ubiU8 GAM_MultiVP_fn_ucGetMaxNumberOfPlayers(void);
ubiU8 GAM_MultiVP_fn_vGetViewPortFromPlayer(HIE_tdstSuperObject *hSO);
void fn_vReinitAIWithFlags(AI_tdstMind *p_stMind, ubiS32 eInitFlags);
ubiS32 fn_lGetSubMapNumber(void);
ubiU32 fn_ulGetNumberOfAlwaysBelongingToMe(HIE_tdstSuperObject *hSO);
ubiU8 fn_ucIsAnAlwaysModel(tdstEngineObject *p_stModel);
HIE_tdstSuperObject *fn_p_stAllocateAlways(ubiS32 lModelType, HIE_tdstSuperObject *hFather,
                                           HIE_tdstSuperObject *hGenerator, ubiU16 uwAction,
                                           MAT_tdstTransformation *p_stMatrix);
ubiU32 IPT_fn_ulGetUniqueValueForHandle(void *p_stEntry);
/* numéro de manette : ubiU8 dans l'original, qui passe le mot entier issu de fctiwz
 * EN: gamepad number: ubiU8 in the original, which passes the whole word coming from fctiwz */
void IPT_fn_vGetJoystickAxesForPadNumber2(ubiS32 lPad, void **p_p_stAxisH, void **p_p_stAxisV);
void IPT_fn_vGetJoystickAxesForPadNumber(ubiS32 lPad, void **p_p_stAxisH, void **p_p_stAxisV);
MTH_tdxReal IPT_fn_xGetAnalogicValue(void *p_stEntry);
ubiU8 IPT_fn_ucGetFirstValidJoystick(void);
HIE_tdstSuperObject *fn_p_stGetPersoInList(void *p_stList, ubiU8 ucIndex);
ubiU8 fn_ucGetHitPoints(tdstEngineObject *p_stPerso);
void fn_vAddHitPoints(tdstEngineObject *p_stPerso, ubiU8 ucValue);
ubiU8 fn_ucSubHitPoints(tdstEngineObject *p_stPerso, ubiU8 ucValue);
ubiU8 fn_ucGetHitPointsMax(tdstEngineObject *p_stPerso);
void fn_vAddHitPointsMax(tdstEngineObject *p_stPerso, ubiU8 ucValue);
ubiU8 fn_ucSubHitPointsMax(tdstEngineObject *p_stPerso, ubiU8 ucValue);
ubiS32 RND_fn_lGetLongRandomValue(ubiU32 ulChannel, ubiS32 lMin, ubiS32 lMax);
void MAT_fn_vInvertRotation(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc);
void WP_fnv_WayPoint_ComputeLocation(WP_tdstWayPoint *p_stWayPoint, MTH3D_tdstVector *p_stLocation);
MTH_tdxReal WP_fnx_WayPoint_GetRadius(WP_tdstWayPoint *hWP);
WP_tdstGraph *WPG_fn_hGetNearestGraph(MTH3D_tdstVector *p_stPosition);
MTH_tdxReal fn_xComputeDirectionAngle(MTH3D_tdstVector *p_stVector);
MTH_tdxReal fn_xRealModuloAround(MTH_tdxReal xMin, MTH_tdxReal xMax, MTH_tdxReal xValue);
MTH_tdxReal fn_xComputeBestEcartDirectionAngle(MTH_tdxReal xAngle1, MTH_tdxReal xAngle2);
MTH_tdxReal fn_xDistanceBetweenPersoAndWP(HIE_tdstSuperObject *hSO, void *p_stWayPoint);
MTH_tdxReal fn_xExtendedDistanceBetweenPerso(HIE_tdstSuperObject *hSO1, HIE_tdstSuperObject *hSO2, ubiU8 ucMode);
ubiU32 fn_ulR3GetEnvNbCage(ubiU32 ulEnv);
ubiU32 fn_ulR3GetEnvScoreWithRevisit(ubiU32 ulEnv);
void fn_vInitLoaderHandler(AI_tdstLoaderHandler *p_stLoaderHandler);
ubiS32 fn_xMSSoundGetSaturationDistance(void *p_stMSSound);
ubiS32 fn_xMSSoundGetBackGroundDistance(void *p_stMSSound);
ubiS32 GLI_fn_lGetBrightness(void);
ubiS32 GLI_fn_lGetDisplayModeDescription(ubiS32 lMode, char *szName);
ubiS32 GLI_lIsDisplayModeAvailable(ubiS32 lMode);
ubiS32 GLI_fn_iSaveCurrentDisplayMode(void);
ubiS32 GLI_fn_lGetCurrentDisplayMode(void);
ubiS32 GLI_fn_lGetNumberOfDisplayModes(void);
char *IPT_fn_szGetStringOf(void *p_stEntry);
MTH_tdxReal fn_xStandardGameGetCustomFloatSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex);
ubiS32 fn_lStandardGameGetCustomLongSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex);
void fn_vStandardGameGetCustomVectorSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex, MTH3D_tdstVector *p_stVector);
ubiU8 fn_ucCollSetGetCollComputeFrequency(void *p_stCollSet);
ubiU8 CS_fn_eGetPrivilegedActivationZone(ubiU8 ucZoneType, void *p_stCollSet, ubiS16 wIndex);
ubiS32 fn_lGetActionParamlValue(ubiU8 ucParam, HIE_tdstSuperObject *hSO);
void fn_vSetActionParamlValue(ubiU8 ucParam, HIE_tdstSuperObject *hSO, ubiS32 lValue);
void *fn_xGetActionParamStateValue(ubiU8 ucParam, HIE_tdstSuperObject *hSO);
void fn_vSetActionParamStateValue(ubiU8 ucParam, HIE_tdstSuperObject *hSO, void *hState);
tdstNodeInterpret *fn_p_stDefaultActionInit(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode);
ubiU8 PLA_fn_bSetNewState(HIE_tdstSuperObject *hSO, void *hState, ubiU8 ucA, ubiU8 ucB, ubiU8 ucC, ubiU32 ulD,
                          MTH_tdxReal xE, ubiU8 ucF);
void fn_vLooseControlOfLipChannel(tdstEngineObject *p_stPerso, ubiU16 uwChannel);
void *SND_fn_pstGetLastEventForObjectTypeSound(ubiS32 lType);
void GAM_fn_vSaveBlockEventSlotMemory(void *p_stBlockEvent, ubiS32 lSlot);
void *GAM_p_stGetBlockEventSlotMemory(ubiS32 lSlot);
/* uRefEvt : union de 4 octets passée par valeur (dans un registre)
 * EN: uRefEvt: 4-byte union passed by value (in a register) */
ubiS32 SND_fn_s32SendRequestSemaphoreSound(ubiS32 lIndice, R3_intptr_t lA, R3_intptr_t lB, ubiS32 lType, void *uRefEvt,
                                           ubiS32 lC, void (*p_fnCallback)(ubiS32));
void fn_vMSSoundSetSaturationDistance(void *p_stMSSound, ubiS32 lDistance);
void fn_vMSSoundSetBackGroundDistance(void *p_stMSSound, ubiS32 lDistance);
void SND_fn_vSetDefaultRollOff(AI_tdstRollOffParam *p_stRollOff);
void GAM_fn_vSetVolumeSound(ubiS32 lVolume);
void GAM_fn_vSetVolumeVoice(ubiS32 lVolume);
void GAM_fn_vSetVolumeMusic(ubiS32 lVolume);
void GAM_fn_vSetVolumeAmbiance(ubiS32 lVolume);
void GAM_fn_vSetVolumeMenu(ubiS32 lVolume);
void SND_fn_vSetVolumeLineSound(ubiS32 lLine, ubiS32 lVolume);
void fn_vMSSoundSetMechaCharacter(void *p_stMSSound, HIE_tdstSuperObject *hSO);
void fn_vMicroSetActivationFlag(tdstEngineObject *p_stPerso, void *p_stMicro, ubiU8 ucFlag);
void SND_fn_vSaveLastTheme(void);
ACP_tdxBool SND_fn_bGetLastTheme(void **p_uRefEvt);
ubiS32 SND_fn_s32SendRequestSound(R3_intptr_t lIndice, R3_intptr_t lA, ubiS32 lType, void *uRefEvt, ubiS32 lB,
                                  void (*p_fnCallback)(ubiS32));
ubiS32 SND_fn_s32AddSemaphoreSound(ubiS32 lA, ubiS32 lB);
ACP_tdxBool SND_fn_bRemoveSemaphoreSound(ubiS32 lA);
char *FON_fn_szGetTextPointerForHandle(ubiS32 lHandle);
ubiU8 SND_fn_bLoadBank(const char *szBank);
ubiU8 SND_fn_bUnloadBank(const char *szBank);
void SND_fn_vResumeSound(void);
void SND_fn_vResumeAllObjectTypeSound(ubiS32 lType);
void SND_fn_vPauseSound(void);
void SND_fn_vPauseAllObjectTypeSound(ubiS32 lType);
void SND_fn_vKillAllObjectTypeSound(ubiS32 lType);
void ActivateInGameMenu2D(void);
void ActivateInGameMenu2DStart(void);
void ActivateInGameMenu2DPhoto(void);
void ActivateInGameMenu2DBonus(ubiS32 iBonus);
void GLI_vSetSFXOption(ubiU32 ulOption, ubiS32 iValue);
void WAT_vGenerateSplash(MTH3D_tdstVector *p_stPosition, MTH_tdxReal xForce, ubiU32 ulNumber);
void WAT_vGenerateImpulse(MTH3D_tdstVector *p_stPosition);
void WAT_vSetRandomImpulseGeneration(ubiS32 iOn, ubiU32 ulValue);
ubiU8 fn_bBbStopMonitoring(ubiU32 ulMonitor);
ubiU8 fn_bBbStartMonitoring(ubiU32 ulMonitor);
void GAM_fn_vSetActorToLoad(void *p_stPerso);
void GAM_fn_vSetFamilyToLoad(void *p_stFamily);
void IPT_fn_vStartPreCreatedFFBEffect(ubiU32 ulTime, ubiU8 ucPad, ubiS8 cEffect);
void IPT_fn_vStopPreCreatedFFBEffect(ubiU32 ulTime, ubiU8 ucPad, ubiS8 cEffect);
void IPT_fn_vStopAllConstantFFBEffectForDevice(ubiU32 ulTime, ubiU8 ucPad);
void IPT_fn_vStopAllConstantFFBEffectForAllDevices(ubiU32 ulTime);
void IPT_fn_vPauseAllConstantFFBEffectForAllDevices(ubiU32 ulTime);
void IPT_fn_vResumeAllConstantFFBEffectForAllDevices(ubiU32 ulTime);
void IPT_fn_vDeletePreCreatedConstantFFBEffect(ubiU8 ucPad, ubiS8 cEffect);
void IPT_fn_vDeleteAllPreCreatedConstantFFBEffectForDevice(ubiU8 ucPad);
void IPT_fn_vDeleteAllPreCreatedConstantFFBEffectForAllDevices(void);
void IPT_fn_vStopFFBEffect(ubiU32 ulTime, ubiU8 ucPad, ubiS8 cEffect);
void GAM_fn_vSetObjectSectorSynchro(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hSynchro);
void fn_vSetUnusedTextures(void *p_stPerso);
void fn_vSetGameDataPath(char *szPath);
void GAM_fn_vSetLoadingLevel(char *szLevel);
void fn_vStopEngineCinematics(void *p_stCine);
void fn_vLaunchEngineCinematics(void *p_stCine);
ubiS32 Erm_fn_iMessageBox(char *szText, char *szTitle, ubiU32 ulStyle);
void fn_vStopTransition(void);
void IPO_fn_vSetChangeOfRLITable(ubiS8 cTable, ubiU32 ulValue, ubiS8 cMode);
void IPO_fn_vSetAddRLITable(ubiS8 cTable, ubiU32 ulValue, MTH_tdxReal xValue);
void IPO_fn_vSetRLITransitionsBlocking(ubiS8 cBlocking);
HIE_tdstSuperObject *fn_h_SectInfoGetCurrentSector(void *p_stSectInfo);
void COL_vGetMinMaxPointOfIndexedAlignedBox(void *p_stCollideObject, ubiS16 wElement, ubiS16 wBox, ubiS16 *p_wMin,
                                            ubiS16 *p_wMax);
void COL_vGetPointOfObject(void *p_stCollideObject, MTH3D_tdstVector *p_stPoint, ubiS16 wIndex);
void COL_fn_vGetInfoFromGeometricSphere(MTH3D_tdstVector *p_stCenter, MTH_tdxReal *p_xRadius, void *p_stCollideObject);
void *PCS_fn_hGetZdeGeoObjOfPhysicalCollSet(void *p_stCollSet);
void *PCS_fn_hGetZddGeoObjOfPhysicalCollSet(void *p_stCollSet);
void *PCS_fn_hGetZdrGeoObjOfPhysicalCollSet(void *p_stCollSet);
void *PCS_fn_hGetZdmGeoObjOfPhysicalCollSet(void *p_stCollSet);
ubiS32 fn_lGetZdxListNumberOfElements(ubiU8 ucZdxType, HIE_tdstSuperObject *hSO);
void *fn_hGetCollideZdxOfTypeAtIndex(ubiU8 ucZdxType, ubiU16 uwIndex, HIE_tdstSuperObject *hSO);
void *fn_hIsTypeExistsInGeoObj(void *p_stCollideObject, ubiU16 uwType);
ubiU32 fn_hIsThisZoneActive(HIE_tdstSuperObject *hSO, ubiU8 ucZdxType, ubiU8 ucIndex);
void *PO_fn_hGetCollideSet(void *p_stPhysicalObject);
ubiS32 GAM_fn_lGetNbPersoActive(void);
ubiU16 PLA_fn_uwGetNbFrameInCurrAnim(HIE_tdstSuperObject *hSO);
void fn_vGetScrollSpeedMatCollided(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stSpeed, ubiU32 ulA, ubiS32 lB);
HIE_tdstSuperObject *fn_hSuperObjectGetLastCollidedCharacter(HIE_tdstSuperObject *hSO);
ubiU8 fn_ucAtLeastOnePersoInZde(HIE_tdstSuperObject *hSO, ubiU8 ucType, ubiS16 wZde, ubiU16 uwMask);

/* Rendus sur 8 bits (l'original ne garde que l'octet bas)
 * EN: Returned on 8 bits (the original keeps only the low byte) */
ubiU8 fn_bIsLoadInProgress(void);
ubiU8 IPT_fn_bAButtonPadJustPressed(void);
ubiU8 IPT_fn_bAKeyJustPressed(void);
ubiU8 IPT_fn_bIsJoystickControlAvailable(void);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithMap(void *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithProjectile(void *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithSecondaryCharacter(void *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithMainCharacter(void *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithOtherSectors(void *p_stCollSet);

/* Distance en nœuds entre deux nœuds (division tronquée, comme srawi/addze de l'original)
 * EN: Distance in nodes between two nodes (truncated division, like the original's srawi/addze) */
static inline ubiS32 fn_lNodeDistance(tdstNodeInterpret *p_stTo, tdstNodeInterpret *p_stFrom)
{
    return (ubiS32)((char *)p_stTo - (char *)p_stFrom) / (ubiS32)sizeof(tdstNodeInterpret);
}

/* Nœud qui suit l'argument p_stArgument de p_stOwner (mot-clé ou nœud) ; le saut est mémorisé dans p_stOwner
 * EN: Node that follows argument p_stArgument of p_stOwner (keyword or node); the skip is memorized in p_stOwner */
static inline tdstNodeInterpret *fn_p_stSkipArgumentCached(tdstNodeInterpret *p_stOwner, tdstNodeInterpret *p_stArgument)
{
    tdstNodeInterpret *p_stNext;
    ubiU16 uwSkip = p_stOwner->uwNodeToSkip;

    if (uwSkip != 0)
        return p_stOwner + uwSkip;
    p_stNext = fn_p_stSwapNextParameter(p_stArgument);
    p_stOwner->uwNodeToSkip = (ubiU16)fn_lNodeDistance(p_stNext, p_stOwner);
    return p_stNext;
}

/* ---------------------------------------------------------------------------------------------------------
 * Fonctions de ce lot
 * ---------------------------------------------------------------------------------------------------------
 * EN: ---------------------------------------------------------------------------------------------------------
 * Functions of this batch
 * --------------------------------------------------------------------------------------------------------- */
void Toby_AddSegment(ubiU32 ulToby, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB);
void Toby_Allocate(ubiU32 ulToby, ubiU32 ulNbSegments);
void Toby_SetTransparency(ubiU32 ulToby, MTH_tdxReal xTransparency);
void Toby_SetMaterial(ubiU32 ulToby, void *hMaterial);
void Toby_Destroy(ubiU32 ulToby);
void Toby_DestroyAll(void);

void *fn_p_fn_pGetKeyWordFunctionPtr(ubiS32 eKeyWordId);
tdstNodeInterpret *fn_p_stSkipWhile(tdstNodeInterpret *p_stWhile);
ubiU8 fn_ucGetConditionUltraOperator(ubiS32 eCondId);
ubiU8 fn_ucGetFunctionUltraOperator(ubiS32 eFuncId);
ubiU8 fn_ucGetProcedureUltraOperator(ubiS32 eProcId);
ubiU8 fn_vGetZoneCenter(void *p_stCollideObject, MTH3D_tdstVector *p_stCenter);
void fn_vInternGetZDxCenter(HIE_tdstSuperObject *hSO, ubiU16 uwType, ubiU8 ucZdxType, ubiU8 ucGlobal,
                            MTH3D_tdstVector *p_stCenter);
HIE_tdstSuperObject *fn_hGetNearestActorInSectorWithAnyCustombit(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hSector,
                                                                ubiU32 ulMask, ubiS32 eFuncId);
ubiS32 fn_iGetActiveMainActors(HIE_tdstSuperObject **a4_hActors);
void fn_vReinitActors(HIE_tdstSuperObject *hSO);
ubiS32 fn_lAddColor(ubiS32 lColorA, ubiS32 lColorB);
ACP_tdxBool fn_bPerso1Point1IntersectPerso2Point2(HIE_tdstSuperObject *hSO1, MTH3D_tdstVector *p_stPoint1,
                                                  HIE_tdstSuperObject *hSO2, MTH3D_tdstVector *p_stPoint2);

#endif
