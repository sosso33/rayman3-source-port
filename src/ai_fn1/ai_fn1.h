/*
 * ai_fn1.h — lot AI n° 1 : mots-clés, conditions, fonctions et procédures de l'IA (scripts des personnages) et
 * leurs aides (Toby, recherche de persos, méta-actions…). Globales : src/ai_fn1/globals.tsv.
 *
 * Conventions des scripts : une condition, une fonction ou une procédure reçoit le nœud qui suit le sien
 * (p_stNode) ; son identifiant est donc p_stNode[-1].lParam. Les arguments sont évalués par fn_p_stEvalTree,
 * qui rend le nœud suivant. Un « perso » dans une valeur de l'IA est un objet moteur (tdstEngineObject *).
 */
#ifndef R3_AI_FN1_H
#define R3_AI_FN1_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../hie/hie.h"
#include "../ai/ai.h"
#include "../mec/mec.h"

/* ---------------------------------------------------------------------------------------------------------
 * Vues partielles (à déplacer : fusion avec les définitions des autres modules)
 * --------------------------------------------------------------------------------------------------------- */

/* Nœud de l'arbre vu en entier (à déplacer : à fusionner dans tdstNodeInterpret de ai.h, dont aUnknown04 cache
 * ces deux champs) */
typedef struct AI_tdstNodeInterpretFull {
    ubiS32 lParam;                        /* +0x00 */
    ubiU16 uwNodeToSkip;                  /* +0x04 nombre de nœuds à sauter, mémorisé au premier saut (0 : inconnu) */
    ubiU8 ucDepth;                        /* +0x06 profondeur du nœud dans l'arbre */
    ubiU8 ucType;                         /* +0x07 */
} AI_tdstNodeInterpretFull;
R3_CHECK_OFFSET(AI_tdstNodeInterpretFull, ucDepth, 6);
#define M_NodeFull(p) ((AI_tdstNodeInterpretFull *)(p))

/* Types de nœud (ucType, supposés d'après l'usage) */
#define AI_C_ucNodeKeyWord 0
#define AI_C_ucNodeEndTree 8

/* Mots-clés (lParam d'un nœud de type AI_C_ucNodeKeyWord) */
#define AI_C_lKeyWordIf 0
#define AI_C_lKeyWordIfNot 1
#define AI_C_lKeyWordIfDebug 14
#define AI_C_lKeyWordIfNotU64 15
#define AI_C_lKeyWordThen 17               /* supposé : sauté derrière un « si » faux */
#define AI_C_lKeyWordWhile 34
#define AI_C_lKeyWordEndWhile 36

/* Types de valeur (tdstGetSetParam.eType, supposés) */
#define AI_C_eGetSetTypePerso 11
#define AI_C_eGetSetTypeReal 8
#define AI_C_eGetSetTypeString 9      /* chaîne (ou marqueur de musique : même type, supposé) */
#define AI_C_eGetSetTypeVector 21
#define AI_C_eGetSetTypeColor 40
#define AI_C_eGetSetTypeTime 7
#define AI_C_eGetSetTypeCollideMask 26
#define AI_C_eGetSetTypeGameMaterial 38

/* Erreur signalée pour un identifiant inattendu (supposé) */
#define AI_C_uwErrorUnknownId 43
#define AI_C_uwErrorUnknownFunctionId 39
#define AI_C_uwErrorUnknownProcedureId 40

/* Objet moteur d'un acteur (template tdstEngineObject) — à déplacer (même disposition que gam.h) */
typedef struct AI_tdstEngineObject {
    struct AI_tdst3dData *h_3dData;                /* +0x00 */
    struct AI_tdstStandardGame *h_StandardGame;    /* +0x04 */
    void *h_Dynam;                                 /* +0x08 tdstDynam * */
    struct AI_tdstBrain *h_Brain;                  /* +0x0c */
    void *h_Cineinfo;                              /* +0x10 */
    void *h_CollSet;                               /* +0x14 tdstCollSet * */
    void *h_MSWay;                                 /* +0x18 */
    void *h_MSLight;                               /* +0x1c */
    void *h_SectInfo;                              /* +0x20 */
    void *h_Micro;                                 /* +0x24 */
    void *h_MSSound;                               /* +0x28 */
} AI_tdstEngineObject;
R3_CHECK_OFFSET(AI_tdstEngineObject, h_MSSound, 0x28);

/* Données 3D (template tdst3dData) — à déplacer (voir pla.h) */
typedef struct AI_tdst3dData {
    ubiU8 aUnknown00[4];
    void *h_CurrentState;                          /* +0x04 tdstState * (état courant) */
    ubiU32 ulUnknown08;                            /* +0x08 remis à 0 au début d'une action */
    ubiU8 aUnknown0c[8];
    void *h_Family;                                /* +0x14 */
    ubiU8 aUnknown18[0x70 - 0x18];
    MTH_tdxReal xCurrentFrame;                     /* +0x70 trame courante de l'animation (supposé) */
    ubiU8 aUnknown74[0x9c - 0x74];
    struct AI_tdstChildObjectNode *p_stFirstChildObject; /* +0x9c objets attachés (supposé) */
    ubiU8 aUnknowna0[0x156 - 0xa0];
    ubiU8 ucFrequency156;                          /* +0x156 fréquence de calcul (fonction 338) */
    ubiU8 aUnknown157[0x16a - 0x157];
    ubiU8 ucFrequency16a;                          /* +0x16a fréquence de calcul (fonction 339) */
} AI_tdst3dData;
R3_CHECK_OFFSET(AI_tdst3dData, ucFrequency16a, 0x16a);
R3_CHECK_OFFSET(AI_tdst3dData, xCurrentFrame, 0x70);
R3_CHECK_OFFSET(AI_tdst3dData, h_Family, 0x14);

/* Données de jeu standard (template tdstStandardGame) — à déplacer */
typedef struct AI_tdstStandardGame {
    ubiS32 lObjectFamilyType;                      /* +0x00 (-1 : perso non valide ; supposé) */
    ubiS32 lModelType;                             /* +0x04 (modèle d'un perso « toujours » ; supposé) */
    ubiU8 aUnknown08[0xc];
    void *hHandled;                                /* +0x14 comparé à LNK_g_stEngineStructure.hStandardGameHandled */
    ubiU8 aUnknown18[4];
    ubiU8 ucTractionFactor;                        /* +0x1c (supposé) */
    ubiU8 aUnknown1d[3];
    ubiU32 ulCustomBits;                           /* +0x20 */
    ubiU32 ulAICustomBits;                         /* +0x24 bits 32 à 63 (supposé) */
    ubiU8 aUnknown28[1];
    ubiU8 ucMiscFlags;                             /* +0x29 bit 7 : trop loin (supposé) */
    ubiU8 ucLimit2a;                               /* +0x2a limite rendue par la fonction 362 */
    ubiU8 ucLimit2b;                               /* +0x2b limite rendue par la fonction 363 */
    ubiU8 aUnknown2c[0xb];
    ubiU8 ucLimit37;                               /* +0x37 limite rendue par la fonction 361 */
} AI_tdstStandardGame;
R3_CHECK_OFFSET(AI_tdstStandardGame, ucLimit37, 0x37);
R3_CHECK_OFFSET(AI_tdstStandardGame, ulCustomBits, 0x20);
R3_CHECK_OFFSET(AI_tdstStandardGame, ucMiscFlags, 0x29);
#define AI_C_ulCustomBitsTooFarMask 0x004c0000u    /* bits des données standard qui autorisent le test « trop loin » */
#define AI_C_ucMiscFlagTooFar 0x80u

/* Cerveau et esprit (templates tdstBrain, AI_tdstMind) — à déplacer */
typedef struct AI_tdstMind {
    void *p_stAIModel;                             /* +0x00 */
    struct AI_tdstIntelligence *p_stIntelligence;  /* +0x04 */
    struct AI_tdstIntelligence *p_stReflex;        /* +0x08 */
    struct AI_tdstDsgMem *p_stDsgMem;              /* +0x0c */
} AI_tdstMind;
typedef struct AI_tdstBrain {
    AI_tdstMind *p_stMind;                         /* +0x00 */
    GMT_tdstGameMaterial *hLastCollidedGoThroughMaterial; /* +0x04 */
    ubiU8 ucUnknown08;
    ubiU8 ucActive;                                /* +0x09 cerveau actif (supposé) */
} AI_tdstBrain;


/* Compte rendu de collision de la mécanique (DNM_tdstReport) — à déplacer dans src/dnm */
typedef struct AI_tdstReportObstacle {
    MTH_tdxReal xRate;                             /* +0x00 */
    MTH3D_tdstVector stNorm;                       /* +0x04 */
    MTH3D_tdstVector stContact;                    /* +0x10 */
    GMT_tdstGameMaterial *hMyMaterial;             /* +0x1c */
    GMT_tdstGameMaterial *hCollidedMaterial;       /* +0x20 */
    HIE_tdstSuperObject *hSupObj;                  /* +0x24 */
} AI_tdstReportObstacle;
typedef struct AI_tdstDNMReport {
    ubiU32 ulPrevSurfaceState;                     /* +0x00 */
    ubiU32 ulCurrSurfaceState;                     /* +0x04 AI_C_ulSurface… */
    AI_tdstReportObstacle stObstacle;              /* +0x08 */
    AI_tdstReportObstacle stGround;                /* +0x30 */
    AI_tdstReportObstacle stWall;                  /* +0x58 */
    AI_tdstReportObstacle stCharacter;             /* +0x80 */
    AI_tdstReportObstacle stWater;                 /* +0xa8 */
    AI_tdstReportObstacle stCeil;                  /* +0xd0 */
} AI_tdstDNMReport;
R3_CHECK_OFFSET(AI_tdstDNMReport, stCharacter.hSupObj, 0xa4);
R3_CHECK_OFFSET(AI_tdstDNMReport, stCeil.hCollidedMaterial, 0xf0);
/* ulCurrSurfaceState (noms supposés) */
#define AI_C_ulSurfaceGround 0x00000001u
#define AI_C_ulSurfaceWall 0x00000004u
#define AI_C_ulSurfaceCeiling 0x00000010u
#define AI_C_ulSurfaceWater 0x00000040u
#define AI_C_ulSurfaceCharacter 0x00010000u

/* Point de passage (WP_tdstWayPoint, vue partielle) */
typedef struct AI_tdstWayPoint {
    MTH3D_tdstVector stVertex;                     /* +0x00 */
    MTH_tdxReal xRadius;                           /* +0x0c */
    HIE_tdstSuperObject *hSuperObject;             /* +0x10 point attaché à un super-objet : position calculée */
} AI_tdstWayPoint;

/* Valeur absolue par les bits (l'original efface le bit de signe en mémoire) */
#define M_Abs(x) R3_BitsFloat(R3_FloatBits(x) & 0x7FFFFFFFu)
#define AI_C_xNullEpsilon 9.999999747378752e-06f

/* Esprit : modèle, intelligence et réflexe (la vue AI_tdstMind ci-dessus en est le début) */
typedef struct AI_tdstIntelligence {
    ubiU8 aUnknown00[8];
    void *p_stCurrentComport;                      /* +0x08 comportement en cours (supposé) */
} AI_tdstIntelligence;

/* Couleur des scripts : 4 composantes d'un octet (0 à 100), dans l'ordre de la mémoire */
typedef struct AI_tdstColor {
    ubiU8 a4_ucComponent[4];
} AI_tdstColor;

/* Variables de conception (« designer variables ») : description et mémoire */
typedef struct AI_tdstDsgVarInfo {
    ubiU32 ulOffsetInDsgMem;                       /* +0x00 */
    ubiU8 aUnknown04[0xc];
} AI_tdstDsgVarInfo;
typedef struct AI_tdstDsgVar {
    void *p_cDsgMemDefaultInit;                    /* +0x00 (supposé) */
    AI_tdstDsgVarInfo *a_stDsgVarInfo;             /* +0x04 */
} AI_tdstDsgVar;
typedef struct AI_tdstDsgMem {
    AI_tdstDsgVar **pp_stDsgVar;                   /* +0x00 */
    void *p_cDsgMemInit;                           /* +0x04 (supposé) */
    char *p_cDsgMemBuffer;                         /* +0x08 */
} AI_tdstDsgMem;

/* Emplacement de marqueur de musique (40 octets) */
typedef struct AI_tdstMusicMarkerSlot {
    ubiU8 aUnknown00[0x20];
    ubiS32 lMarker;                                /* +0x20 */
    ubiU8 aUnknown24[4];
} AI_tdstMusicMarkerSlot;

/* Objet attaché aux données 3D (supposé) */
typedef struct AI_tdstChildObjectNode {
    HIE_tdstSuperObject *hChild;                   /* +0x00 */
    ubiU8 aUnknown04[4];
    struct AI_tdstChildObjectNode *p_stNext;       /* +0x08 */
} AI_tdstChildObjectNode;

/* Objet de collision (COL_tdstCollideObject, vue partielle) */
typedef struct AI_tdstCollideObject {
    ubiU8 aUnknown00[8];
    MTH3D_tdstVector *d_stListOfPoints;            /* +0x08 */
    ubiS16 *d_xListOfElementsTypes;                /* +0x0c */
} AI_tdstCollideObject;

/* Cinématique (vue partielle) */
typedef struct AI_tdstCine {
    ubiU8 aUnknown00[0x1c];
    ubiS32 lGeneratedEvent;                        /* +0x1c événement généré (supposé) */
} AI_tdstCine;

/* Liste de types de points de passage (clé, valeur) */
typedef struct AI_tdstTypeOfWP {
    struct AI_tdstTypeOfWP *p_stNext;              /* +0x00 */
    ubiU8 aUnknown04[8];
    ubiU32 ulKey;                                  /* +0x0c */
    ubiS32 lValue;                                 /* +0x10 */
} AI_tdstTypeOfWP;
typedef struct AI_tdstTypeOfWPList {
    AI_tdstTypeOfWP *p_stFirst;                    /* +0x00 */
} AI_tdstTypeOfWPList;

/* Méta-action (20 octets) */
typedef struct AI_tdstMetaActionEntry {
    void *p_fnInit;                                /* +0x00 */
    void *p_fnFunction;                            /* +0x04 */
    char szTypeInParam[12];                        /* +0x08 */
} AI_tdstMetaActionEntry;

/* Famille (vue partielle) */
typedef struct AI_tdstFamily {
    ubiU8 aUnknown00[0x44];
    ubiS32 lLipsChannel;                           /* +0x44 canal des lèvres (-1 : aucun ; supposé) */
} AI_tdstFamily;

/* Distances d'atténuation d'un son (virgule fixe 16.16) */
typedef struct AI_tdstRollOffParam {
    ubiS32 lSaturationDistance;
    ubiS32 lBackGroundDistance;
} AI_tdstRollOffParam;

/* Langue (40 octets ; nom à +20) */
typedef struct AI_tdstLanguage {
    ubiU8 aUnknown00[20];
    char szName[20];                               /* +0x14 */
} AI_tdstLanguage;

/* Gestionnaire de chargement (tdstLoaderHandler, contenu inconnu : 64 octets réservés comme dans l'original) */
typedef struct AI_tdstLoaderHandler {
    ubiU8 aUnknown[64];
} AI_tdstLoaderHandler;

/* Structure du moteur (g_stEngineStructure, vue partielle) — à déplacer (cinq noms pour la même adresse) */
typedef struct AI_tdstEngineStructure {
    ubiU8 ucEngineMode;                            /* +0x00 (9 : supposé « changement de niveau ») */
    ubiU8 aUnknown01[0x63];
    void *hStandardGameHandled;                    /* +0x64 comparé à +0x14 des données standard (supposé) */
    ubiU8 aUnknown68[4];
    ubiU32 ulCurrentTime;                          /* +0x6c */
    ubiU8 aUnknown70[0xb4 - 0x70];
    ubiU32 ulFrameLength;                          /* +0xb4 durée de la trame (supposé) */
    ubiU8 aUnknownb8[4];
    MTH_tdxReal xTimeScale;                        /* +0xbc (supposé) */
    ubiU8 aUnknownc0[0x610 - 0xc0];
    HIE_tdstSuperObject *hProtectedCamera;         /* +0x610 (voir cam.h) */
    ubiU8 aUnknown614[4];
    struct AI_tdstLanguage *d_stLanguages;         /* +0x618 langues (40 octets chacune) */
    ubiU8 aUnknown61c[0x1b38 - 0x61c];
    ubiU8 ucUnknown1b38;                           /* +0x1b38 rendu par la fonction 80 (rôle inconnu) */
} AI_tdstEngineStructure;
R3_CHECK_OFFSET(AI_tdstEngineStructure, hProtectedCamera, 0x610);
R3_CHECK_OFFSET(AI_tdstEngineStructure, xTimeScale, 0xbc);
R3_CHECK_OFFSET(AI_tdstEngineStructure, ulCurrentTime, 0x6c);
extern AI_tdstEngineStructure LNK_g_stEngineStructure;

/* Secteur (SECT_tdstSector, vue partielle) — voir sect.h */
typedef struct AI_tdstSectorListNode {
    ubiU8 aUnknown00[4];
    HIE_tdstSuperObject *hSector;                  /* +0x04 */
    struct AI_tdstSectorListNode *p_stNext;        /* +0x08 */
} AI_tdstSectorListNode;
typedef struct AI_tdstCharacterListNode {
    HIE_tdstSuperObject *hCharacter;               /* +0x00 */
    struct AI_tdstCharacterListNode *p_stNext;     /* +0x04 */
} AI_tdstCharacterListNode;
typedef struct AI_tdstSector {
    AI_tdstCharacterListNode *p_stFirstCharacter;  /* +0x00 stListOfCharacters */
    ubiU8 aUnknown04[0x20];
    AI_tdstSectorListNode *p_stFirstGraphicNeighbour; /* +0x24 stListOfSectorsInGraphicInteraction */
    AI_tdstSectorListNode *p_stLastGraphicNeighbour;  /* +0x28 */
    ubiS32 lNbGraphicNeighbours;                      /* +0x2c */
    ubiU8 aUnknown30[0x9c - 0x30];
    ubiS32 lTransitionSectorId;                       /* +0x9c (supposé) */
} AI_tdstSector;
R3_CHECK_OFFSET(AI_tdstSector, lTransitionSectorId, 0x9c);

#define M_EngineObject(hSO) ((AI_tdstEngineObject *)(hSO)->hLinkedObject)

/* Toby : rubans de segments (5 au plus), tracés avec un matériau commun */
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

/* Pile des boucles « tant que » (12 octets par niveau) */
typedef struct AI_tdstWhileLoop {
    tdstNodeInterpret *p_stBody;                   /* +0x00 premier nœud du corps */
    tdstNodeInterpret *p_stWhile;                  /* +0x04 nœud du mot-clé */
    tdstNodeInterpret *p_stCondition;              /* +0x08 */
} AI_tdstWhileLoop;

/* ---------------------------------------------------------------------------------------------------------
 * Fonctions appelées (autres modules ; l'original est appelé si elles ne sont pas recompilées ici)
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
HIE_tdstSuperObject *fn_h_StandardGameGetSuperObject(AI_tdstStandardGame *p_stStdGame);
ACP_tdxBool GAM_fn_bIsCharacterActive(HIE_tdstSuperObject *hSO);
ubiU32 fn_ulGetCapabilities(AI_tdstEngineObject *p_stEngineObject);
DNM_stDynamics *fn_p_stDynamGetDynamics(void *p_stDynam);

/* Le résultat de ces fonctions est rangé tel quel (mot entier) par l'original : rendu ici sur 32 bits */
ubiU32 SND_fn_bIsTypePlayingSound(ubiS32 lTypeId);
ubiU32 SND_fn_bGetStereoSound(void);
ubiU32 SAV2_LastError(void);
ubiU32 fn_bTestCustomBitSubAnim(HIE_tdstSuperObject *hSO, ubiU32 ulA, ubiU32 ulB);
ubiU32 fn_bTestSubAnim(HIE_tdstSuperObject *hSO, ubiU32 ulSubAnim);
ubiU32 fn_bTestSubAnimNearEnd(HIE_tdstSuperObject *hSO, ubiU32 ulSubAnim);
ubiU32 PLA_fn_bTestIfActorIsInSmoothAnim(HIE_tdstSuperObject *hSO);
ubiU32 PLA_fn_bTestIfEndOfAnim(HIE_tdstSuperObject *hSO);
ubiU32 PLA_fn_bTestIfEndOfAction(HIE_tdstSuperObject *hSO);
ubiU32 PLA_fn_bTestCurrentAction(HIE_tdstSuperObject *hSO, void *hAction);
ubiU8 fn_ucGetStateCustomBits(void *hState);
ubiU32 PLA_fn_bTestNewState(HIE_tdstSuperObject *hSO, void *hState);
AI_tdstDNMReport *fn_pstGetDNMReport(HIE_tdstSuperObject *hSO);
char *fn_szGetStringFromTextOrStringParam(tdstGetSetParam *p_stParam);
void *CINE_fn_pFindCine(char *szName);
ubiU8 CINE_fn_bIsCinePlaying(void *p_stCine);
ubiU8 SAV2_fn_bIsExist(char *szName);
ubiU8 IPT_fn_bIsValidJoystick(ubiU8 ucJoystick);
ubiU8 fn_bGetIfCharacterIsInAlwaysActiveCharacterList(HIE_tdstSuperObject *hSO);
ubiU8 fn_bGetIfCharacterIsInAlwaysActiveCharacterListAndDynamicallyActived(HIE_tdstSuperObject *hSO);
ubiS8 IPO_fn_bRLITransitionInProgress(void);
ubiU8 fn_ucIsAlwaysGeneratedByMe(HIE_tdstSuperObject *hAlways, HIE_tdstSuperObject *hGenerator);
ubiU32 fn_b3dDataGetUserEventFlag(AI_tdst3dData *p_st3dData, ubiU8 ucEvent, MAT_tdstTransformation *p_stMatrix);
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
ubiU8 SND_fn_bIsSoundPlaying(ubiS32 lRefEvt);
ubiS32 SND_fn_s32GetVolumeLineSound(ubiS32 lLine);
ubiS32 SND_fn_s32GetSoundHandleState(ubiS32 lIndice, ubiS32 lType, ubiS32 lHandle);
ubiS32 SND_fn_hGetCurrentSoundHandle(void);
ubiS32 AGO3_dwGetLastHandle(void);
ubiU32 WAT_bTestCaps(void *p_vParam);
ubiU32 GLI_DX8_fn_bLightReflectionTestCaps(void *p_vParam);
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
ubiU8 fn_ucIsAnAlwaysModel(AI_tdstEngineObject *p_stModel);
HIE_tdstSuperObject *fn_p_stAllocateAlways(ubiS32 lModelType, HIE_tdstSuperObject *hFather,
                                           HIE_tdstSuperObject *hGenerator, ubiU16 uwAction,
                                           MAT_tdstTransformation *p_stMatrix);
ubiU32 IPT_fn_ulGetUniqueValueForHandle(void *p_stEntry);
/* numéro de manette : ubiU8 dans l'original, qui passe le mot entier issu de fctiwz */
void IPT_fn_vGetJoystickAxesForPadNumber2(ubiS32 lPad, void **p_p_stAxisH, void **p_p_stAxisV);
void IPT_fn_vGetJoystickAxesForPadNumber(ubiS32 lPad, void **p_p_stAxisH, void **p_p_stAxisV);
MTH_tdxReal IPT_fn_xGetAnalogicValue(void *p_stEntry);
ubiU8 IPT_fn_ucGetFirstValidJoystick(void);
HIE_tdstSuperObject *fn_p_stGetPersoInList(void *p_stList, ubiU8 ucIndex);
ubiU8 fn_ucGetHitPoints(AI_tdstEngineObject *p_stPerso);
void fn_vAddHitPoints(AI_tdstEngineObject *p_stPerso, ubiU8 ucValue);
ubiU8 fn_ucSubHitPoints(AI_tdstEngineObject *p_stPerso, ubiU8 ucValue);
ubiU8 fn_ucGetHitPointsMax(AI_tdstEngineObject *p_stPerso);
void fn_vAddHitPointsMax(AI_tdstEngineObject *p_stPerso, ubiU8 ucValue);
ubiU8 fn_ucSubHitPointsMax(AI_tdstEngineObject *p_stPerso, ubiU8 ucValue);
ubiS32 RND_fn_lGetLongRandomValue(ubiU32 ulChannel, ubiS32 lMin, ubiS32 lMax);
void MAT_fn_vInvertRotation(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc);
void WP_fnv_WayPoint_ComputeLocation(AI_tdstWayPoint *p_stWayPoint, MTH3D_tdstVector *p_stLocation);
MTH_tdxReal WP_fnx_WayPoint_GetRadius(void *p_stWayPoint);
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
void fn_vLooseControlOfLipChannel(AI_tdstEngineObject *p_stPerso, ubiU16 uwChannel);
void *SND_fn_pstGetLastEventForObjectTypeSound(ubiS32 lType);
void GAM_fn_vSaveBlockEventSlotMemory(void *p_stBlockEvent, ubiS32 lSlot);
void *GAM_p_stGetBlockEventSlotMemory(ubiS32 lSlot);
/* uRefEvt : union de 4 octets passée par valeur (dans un registre) */
ubiS32 SND_fn_s32SendRequestSemaphoreSound(ubiS32 lIndice, ubiS32 lA, ubiS32 lB, ubiS32 lType, void *uRefEvt,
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
void fn_vMicroSetActivationFlag(AI_tdstEngineObject *p_stPerso, void *p_stMicro, ubiU8 ucFlag);
void SND_fn_vSaveLastTheme(void);
ubiS32 SND_fn_bGetLastTheme(void **p_uRefEvt);
ubiS32 SND_fn_s32SendRequestSound(ubiS32 lIndice, ubiS32 lA, ubiS32 lType, void *uRefEvt, ubiS32 lB,
                                  void (*p_fnCallback)(ubiS32));
ubiS32 SND_fn_s32AddSemaphoreSound(ubiS32 lA, ubiS32 lB);
ubiS32 SND_fn_bRemoveSemaphoreSound(ubiS32 lA);
char *FON_fn_szGetTextPointerForHandle(ubiS32 lHandle);
ubiS32 SND_fn_bLoadBank(const char *szBank);
ubiS32 SND_fn_bUnloadBank(const char *szBank);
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
void *WPG_fn_hGetNearestGraph(MTH3D_tdstVector *p_stPosition);
HIE_tdstSuperObject *fn_hSuperObjectGetLastCollidedCharacter(HIE_tdstSuperObject *hSO);
ubiU8 fn_ucAtLeastOnePersoInZde(HIE_tdstSuperObject *hSO, ubiU8 ucType, ubiS16 wZde, ubiU16 uwMask);

/* Rendus sur 8 bits (l'original ne garde que l'octet bas) */
ubiU8 fn_bIsLoadInProgress(void);
ubiU8 IPT_fn_bAButtonPadJustPressed(void);
ubiU8 IPT_fn_bAKeyJustPressed(void);
ubiU8 IPT_fn_bIsJoystickControlAvailable(void);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithMap(void *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithProjectile(void *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithSecondaryCharacter(void *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithMainCharacter(void *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithOtherSectors(void *p_stCollSet);

/* Distance en nœuds entre deux nœuds (division tronquée, comme srawi/addze de l'original) */
static inline ubiS32 fn_lNodeDistance(tdstNodeInterpret *p_stTo, tdstNodeInterpret *p_stFrom)
{
    return (ubiS32)((char *)p_stTo - (char *)p_stFrom) / (ubiS32)sizeof(tdstNodeInterpret);
}

/* Nœud qui suit l'argument p_stArgument de p_stOwner (mot-clé ou nœud) ; le saut est mémorisé dans p_stOwner */
static inline tdstNodeInterpret *fn_p_stSkipArgumentCached(tdstNodeInterpret *p_stOwner, tdstNodeInterpret *p_stArgument)
{
    tdstNodeInterpret *p_stNext;
    ubiU16 uwSkip = M_NodeFull(p_stOwner)->uwNodeToSkip;

    if (uwSkip != 0)
        return p_stOwner + uwSkip;
    p_stNext = fn_p_stSwapNextParameter(p_stArgument);
    M_NodeFull(p_stOwner)->uwNodeToSkip = (ubiU16)fn_lNodeDistance(p_stNext, p_stOwner);
    return p_stNext;
}

/* ---------------------------------------------------------------------------------------------------------
 * Fonctions de ce lot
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
