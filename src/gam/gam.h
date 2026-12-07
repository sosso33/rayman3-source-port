/*
 * gam.h — module GAM (objets moteur des acteurs, liens de super-objets, événements).
 * Dispositions d'après les accès du code ; seuls les champs utilisés par les fonctions recompilées sont nommés.
 */
#ifndef R3_GAM_H
#define R3_GAM_H

#include "../platform/r3_base.h"
#include "../hie/hie.h"

/* Nombre maximal de joueurs en multi-écran */
#define GAM_C_ucMaxNumberOfPlayers 4

/* Informations de secteur d'un acteur (template struct_tdstSectInfo_, confirmé par le code) */
typedef struct GAM_tdstSectInfo {
    HIE_tdstSuperObject *hCurrentSector;      /* +0x00 secteur où se trouve l'acteur */
    void *hNodeInSector;                      /* +0x04 */
    MTH3D_tdstVector stPreviousPosition;      /* +0x08 */
    HIE_tdstSuperObject *hSectorSynchroCharacter; /* +0x14 */
} GAM_tdstSectInfo;
R3_CHECK_OFFSET(GAM_tdstSectInfo, hSectorSynchroCharacter, 0x14);

/* Objet moteur d'un acteur (template tdstEngineObject, confirmé par le code : h_CollSet +0x14, h_SectInfo +0x20) */
typedef struct tdstEngineObject {
    void *h_3dData;                           /* +0x00 */
    void *h_StandardGame;                     /* +0x04 */
    void *h_Dynam;                            /* +0x08 */
    void *h_Brain;                            /* +0x0c */
    void *h_Cineinfo;                         /* +0x10 */
    struct tdstCollSet *h_CollSet;            /* +0x14 (voir src/cs/cs.h) */
    void *h_MSWay;                            /* +0x18 */
    void *h_MSLight;                          /* +0x1c */
    GAM_tdstSectInfo *h_SectInfo;             /* +0x20 */
    void *h_Micro;                            /* +0x24 */
    void *h_MSSound;                          /* +0x28 */
} tdstEngineObject;
R3_CHECK_OFFSET(tdstEngineObject, h_CollSet, 0x14);
R3_CHECK_OFFSET(tdstEngineObject, h_SectInfo, 0x20);

/* Liens d'un super-objet « plate-forme » vers les objets qui lui sont attachés.
 * Écart avec le template tdstSuperObjectLinks : le template met MAT_tdstTransformation sur 0x50 octets (eType et
 * la matrice tous deux à +0) ; d'après le code (nombre lu à +0x58, tableau à +0x60), elle fait 0x54 octets et
 * tous les champs suivants sont décalés de +4 par rapport au template. */
typedef struct tdstSuperObjectLinks {
    void *h_SPORef;                           /* +0x00 */
    ubiU8 a_ucPOS_SPO_Init[0x54];             /* +0x04 MAT_tdstTransformation (type + matrice 4x4 + échelle) */
    ubiU32 ulNbLinkedObjects;                 /* +0x58 */
    ubiU32 ulNbLinksAllocated;                /* +0x5c */
    void **d_hLinkedObj;                      /* +0x60 objets liés */
    void *d_eTypeOfLinkedObj;                 /* +0x64 */
    void *d_stPOS_InitOfLinkedObj;            /* +0x68 */
    void *d_ePersistenceOfLinkedObj;          /* +0x6c */
} tdstSuperObjectLinks;
R3_CHECK_OFFSET(tdstSuperObjectLinks, ulNbLinkedObjects, 0x58);
R3_CHECK_OFFSET(tdstSuperObjectLinks, d_hLinkedObj, 0x60);

/* Description d'un événement (pas de template ; champs d'après le code) */
typedef struct GAM_tdstEventDescription {
    ubiU8 aUnknown00[4];                      /* +0x00 non utilisé ici */
    ubiU8 ucTypeOfEvent;                      /* +0x04 */
    ubiU8 ucUnknown05;                        /* +0x05 non utilisé ici */
    ubiU8 ucFirstCall;                        /* +0x06 */
} GAM_tdstEventDescription;
R3_CHECK_OFFSET(GAM_tdstEventDescription, ucFirstCall, 0x06);

typedef struct tdstEvent {
    GAM_tdstEventDescription *p_stDescription; /* +0x00 */
} tdstEvent;

/* ---- Structure moteur (g_stEngineStructure) : vue partielle, champs lus par le code recompilé ---- */

/* Attributs d'une fenêtre de rendu (112 octets ; vue partielle de GLD_tdstViewportAttributes — à déplacer dans
 * src/gld) */
typedef struct GAM_tdstViewportAttributes {
    ubiU8 aUnknown00[8];
    ubiU32 ulWidth;                           /* +0x08 largeur en pixels */
    ubiU32 ulHeight;                          /* +0x0c hauteur en pixels */
    ubiU8 aUnknown10[0x38 - 0x10];
    ubiU32 ulLeftInPix;                       /* +0x38 rectangle de découpe (supposé) */
    ubiU32 ulTopInPix;                        /* +0x3c */
    ubiU32 ulRightInPix;                      /* +0x40 */
    ubiU32 ulBottomInPix;                     /* +0x44 */
    ubiU8 aUnknown48[0x70 - 0x48];
} GAM_tdstViewportAttributes;
R3_CHECK_OFFSET(GAM_tdstViewportAttributes, ulHeight, 0x0c);
R3_CHECK_OFFSET(GAM_tdstViewportAttributes, ulBottomInPix, 0x44);
_Static_assert(sizeof(GAM_tdstViewportAttributes) == 0x70, "GAM_tdstViewportAttributes");

#define GAM_C_lMaxViewport 5

#define GAM_C_lMaxDemos 30
#define GAM_C_lDemoNameLength 12

typedef struct GAM_tdstEngineStructure {
    ubiU8 aUnknown000[0x60];
    ubiS32 lMirrorParam;                      /* +0x060 transmis à l'affichage des secteurs (rôle inconnu) */
    ubiS32 lActivityCounter;                  /* +0x064 compteur comparé (sur 8 bits) au compteur des secteurs
                                                 (supposé) */
    ubiU8 aUnknown068[4];
    ubiU32 ulFFBDevices;                      /* +0x06c manettes à retour de force (supposé) */
    ubiU8 aUnknown070[0xd4 - 0x70];
    ubiU8 ucNumberOfPlayers;                  /* +0x0d4 joueurs en multi-écran */
    ubiU8 ucNumberOfColumns;                  /* +0x0d5 */
    ubiU8 aUnknown0d6[2];
    HIE_tdstSuperObject *a_hMainPlayer[GAM_C_ucMaxNumberOfPlayers]; /* +0x0d8 joueur de chaque fenêtre */
    ubiS16 swDisplayDevice;                   /* +0x0e8 périphérique d'affichage */
    ubiS16 a_swViewport[GAM_C_lMaxViewport];  /* +0x0ea fenêtres de rendu du jeu */
    GAM_tdstViewportAttributes a_stViewportAttributes[GAM_C_lMaxViewport]; /* +0x0f4 */
    ubiU8 aUnknown324[0x338 - 0x324];
    ubiS16 a_swSecondViewport[GAM_C_ucMaxNumberOfPlayers]; /* +0x338 secondes fenêtres de rendu (supposé) */
    ubiU8 aUnknown340[4];
    GAM_tdstViewportAttributes stFixViewportAttributes; /* +0x344 fenêtre par défaut des textes (supposé) */
    ubiU8 aUnknown3b4[0x59c - 0x3b4];
    ubiU32 a_ulViewportState[GAM_C_lMaxViewport]; /* +0x59c remis à 0 à la création des fenêtres (supposé) */
    ubiU8 aUnknown5b0[0x610 - 0x5b0];
    HIE_tdstSuperObject *hDebugCamera;        /* +0x610 caméra de mise au point (supposé) */
    ubiU32 bSamePlayerInAllViewports;         /* +0x614 non nul : toutes les fenêtres suivent le premier joueur
                                                 (supposé) */
    ubiU8 aUnknown618[0x1863 - 0x618];
    char a_szDemoName[GAM_C_lMaxDemos][GAM_C_lDemoNameLength];      /* +0x1863 */
    char a_szDemoLevelName[GAM_C_lMaxDemos][GAM_C_lDemoNameLength]; /* +0x19cb */
    ubiU8 ucNumberOfDemos;                    /* +0x1b33 */
    ubiU8 aUnknown1b34[0x1b54 - 0x1b34];
    struct CINE_tdstCineList_ *p_stCineList;  /* +0x1b54 liste des cinématiques (voir src/cine) */
} GAM_tdstEngineStructure;
R3_CHECK_OFFSET(GAM_tdstEngineStructure, ucNumberOfPlayers, 0xd4);
R3_CHECK_OFFSET(GAM_tdstEngineStructure, a_hMainPlayer, 0xd8);
R3_CHECK_OFFSET(GAM_tdstEngineStructure, swDisplayDevice, 0xe8);
R3_CHECK_OFFSET(GAM_tdstEngineStructure, a_stViewportAttributes, 0xf4);
R3_CHECK_OFFSET(GAM_tdstEngineStructure, a_swSecondViewport, 0x338);
R3_CHECK_OFFSET(GAM_tdstEngineStructure, a_ulViewportState, 0x59c);
R3_CHECK_OFFSET(GAM_tdstEngineStructure, bSamePlayerInAllViewports, 0x614);
R3_CHECK_OFFSET(GAM_tdstEngineStructure, stFixViewportAttributes, 0x344);
R3_CHECK_OFFSET(GAM_tdstEngineStructure, hDebugCamera, 0x610);
R3_CHECK_OFFSET(GAM_tdstEngineStructure, a_szDemoLevelName, 0x19cb);
R3_CHECK_OFFSET(GAM_tdstEngineStructure, ucNumberOfDemos, 0x1b33);
R3_CHECK_OFFSET(GAM_tdstEngineStructure, p_stCineList, 0x1b54);

extern GAM_tdstEngineStructure GAM_g_stEngineStructure;

ubiS32 GAM_AlreadyReferencedInSOLinks(tdstSuperObjectLinks *p_stLinks, void *hObject);
ubiU8 GAM_MultiVP_fn_ucGetMaxNumberOfPlayers(void);
HIE_tdstSuperObject *GAM_fn_hGetCurrentSector(HIE_tdstSuperObject *hCharacter);
ubiU8 GAM_fn_ucGetFirstCallOfEvent(tdstEvent *p_stEvent);
ubiU8 GAM_fn_ucGetTypeOfEvent(tdstEvent *p_stEvent);

/* ---- Fonctions d'autres modules pas encore recompilées ---- */
ubiS32 fn_lGetTransitionBloc(void);
void HMU_fn_vSetMemoriesInFixMode(void);
void HMU_fn_vSetMemoriesInLevelMode(void);
void HMU_fn_vSetMemoriesInTransition1Mode(void);
void HMU_fn_vSetMemoriesInTransition2Mode(void);
ubiU8 HMU_fn_ucGetFixNormalMemoryBlock(void);
ubiU8 HMU_fn_ucGetLevelNormalMemoryBlock(void);
ubiU8 HMU_fn_ucGetTransition1NormalMemoryBlock(void);
ubiU8 HMU_fn_ucGetTransition2NormalMemoryBlock(void);
void GLI_vSignalCurrentMemoryChannel(ubiU8 ucChannel);

#endif
