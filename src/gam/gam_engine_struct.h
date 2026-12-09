/*
 * gam_engine_struct.h — module GAM : structure moteur (g_stEngineStructure, données+0x275558, nommée
 * GAM_g_stEngineStructure) : mode du moteur, niveaux, horloge, joueurs et fenêtres de rendu, caméras, familles,
 * persos toujours actifs, démos, carte du monde.
 *
 * Seulement des types : inclus par tous les modules qui lisent la structure moteur. Disposition d'après le code
 * (pas de template) ; champs au rôle deviné marqués « supposé ». Taille : au moins 0x1b58 octets.
 */
#ifndef R3_GAM_ENGINE_STRUCT_H
#define R3_GAM_ENGINE_STRUCT_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../hie/hie.h"
#include "../mat/mat.h"
#include "../tmr/tmr.h"
#include "../gld/gld.h"
#include "gam_object.h"

struct GLI_tdstCamera_;                               /* src/gli/gli.h */
struct WPG_tdstListOfGraphs;                          /* src/wp/wp.h */
struct CINE_tdstCineList_;                            /* src/cine/cine.h */

/* Nombre maximal de joueurs en multi-écran */
#define GAM_C_ucMaxNumberOfPlayers 4
/* Fenêtres de rendu du jeu (indices 0 à 4 ; 4 : objets superposés) */
#define GAM_C_lMaxViewport 5

#define GAM_C_lMaxDemos 30
#define GAM_C_lDemoNameLength 12
#define C_lLevelNameLength 30
#define C_lNbEngineClockCounters 15

/* Gestion d'une fenêtre de rendu par les caméras (template tdstViewportManagement) */
typedef struct tdstViewportManagement {
    HIE_tdstSuperObject *hCamera;             /* +0x00 */
    HIE_tdstSuperObject *hTempCamera;         /* +0x04 */
    struct GLI_tdstCamera_ *p_stCamera;       /* +0x08 */
    ubiU8 bValid;                             /* +0x0c */
} tdstViewportManagement;

/* Maillon de la liste des caméras du niveau (template tdstNodeCamera, LST2) */
typedef struct tdstNodeCamera tdstNodeCamera;
typedef struct tdstNodeCameraList {
    tdstNodeCamera *hFirstElement;            /* +0x00 */
    tdstNodeCamera *hLastElement;             /* +0x04 */
    ubiS32 lNumberOfElements;                 /* +0x08 */
} tdstNodeCameraList;
struct tdstNodeCamera {
    HIE_tdstSuperObject *hCamera;             /* +0x00 (template p_stSuperObjectCamera) */
    tdstNodeCamera *hNextBrother;             /* +0x04 */
    tdstNodeCamera *hPrevBrother;             /* +0x08 */
    tdstNodeCameraList *hFather;              /* +0x0c */
};

/* Langue (40 octets ; nom à +0x14) */
typedef struct GAM_tdstLanguage {
    char szLanguage[20];                      /* +0x00 nom anglais (« English », « French »…), comparé au code de
                                                 langue du portage Mac par PLD_fn_vLoadFix */
    char szName[20];                          /* +0x14 */
} GAM_tdstLanguage;

typedef struct tdstEngineStructure {
    ubiU8 eEngineMode;                        /* +0x000 (9 : changement de niveau, supposé) */
    char szLevelName[C_lLevelNameLength];     /* +0x001 */
    char szNextLevelName[C_lLevelNameLength]; /* +0x01f */
    char szFirstLevelName[C_lLevelNameLength]; /* +0x03d */
    ubiU8 bNoInputRead;                       /* +0x05b non nul : fn_vEngineReadInput ne lit rien (supposé) */
    ubiU8 ucUnknown05c;                       /* +0x05c 255 à l'initialisation */
    ubiU8 aUnknown05d[0x60 - 0x5d];
    ubiU32 ulDisplayFlags;                    /* +0x060 drapeaux d'affichage (fn_vSetDisplayFlag), transmis à
                                                 l'affichage des secteurs */
    ubiU32 ulTrameNumber;                     /* +0x064 numéro de la trame (1 au démarrage de l'horloge ; comparé
                                                 à tdstStandardGame.ulLastTrame et au compteur des secteurs) */
    ubiS16 wEngineTimer;                      /* +0x068 chronomètre du moteur (TMR) */
    ubiU8 aUnknown06a[2];
    ubiU32 ulCurrentTimerCount;               /* +0x06c heure du moteur en ms */
    ubiU32 ulDeltaTimerCount;                 /* +0x070 (ajouté à l'heure courante, supposé) */
    ubiS32 lUnknown074;                       /* +0x074 mis à 1 au démarrage de l'horloge */
    ubiU32 a_ulClockCounters[C_lNbEngineClockCounters]; /* +0x078 remis à zéro au démarrage de l'horloge */
    ubiU32 ulUsefulDeltaTime;                 /* +0x0b4 durée de la trame en ms */
    ubiU32 ulPauseTime;                       /* +0x0b8 heure mise de côté pendant la pause */
    MTH_tdxReal xFrameLength;                 /* +0x0bc durée d'une trame (facteur de durée, supposé) */
    _stTimerCount stLastCount;                /* +0x0c0 compteur au dernier démarrage */
    _stTimerCount stSavedCount;               /* +0x0c8 compteur mis de côté pendant la pause */
    ubiU32 ulTicksPerMilliSecond;             /* +0x0d0 */
    ubiU8 ucNumberOfPlayers;                  /* +0x0d4 joueurs en multi-écran */
    ubiU8 ucNumberOfColumns;                  /* +0x0d5 */
    ubiU8 ucUnknown0d6;                       /* +0x0d6 */
    ubiU8 ucPad0d7;
    HIE_tdstSuperObject *a_hMainPlayer[GAM_C_ucMaxNumberOfPlayers]; /* +0x0d8 joueur de chaque fenêtre */
    ubiS16 swDisplayDevice;                   /* +0x0e8 périphérique d'affichage */
    ubiS16 a_swViewport[GAM_C_lMaxViewport];  /* +0x0ea fenêtres de rendu du jeu */
    GLD_tdstViewportAttributes a_stViewportAttributes[GAM_C_lMaxViewport]; /* +0x0f4 */
    struct GLI_tdstCamera_ *a_hViewportCamera[GAM_C_lMaxViewport]; /* +0x324 caméra de chaque fenêtre */
    ubiS16 a_swFixViewport[GAM_C_ucMaxNumberOfPlayers]; /* +0x338 fenêtres des objets fixes (supposé) */
    ubiU8 aUnknown340[4];
    GLD_tdstViewportAttributes a_stFixViewportAttributes[GAM_C_lMaxViewport]; /* +0x344 fenêtres des objets fixes
                                                 et superposés ([4] : objets superposés, supposé) */
    GLD_tdstSpecificAttributes a_stFixViewportSpecific[GAM_C_lMaxViewport]; /* +0x574 partie propre au pilote
                                                 des fenêtres des objets fixes */
    union {
        struct GLI_tdstCamera_ *a_hFixViewportCamera[GAM_C_lMaxViewport]; /* +0x59c caméra GLI de chaque fenêtre
                                                 des objets fixes (créée par fn_vCreateViewPort si nulle) */
        struct GLI_tdstCamera_ *a_ulViewportState[GAM_C_lMaxViewport]; /* ancien nom (remis à 0 à la création) */
    };
    GLD_tdstSpecificAttributes a_stViewportSpecific[GAM_C_lMaxViewport]; /* +0x5b0 partie propre au pilote des
                                                 fenêtres du jeu */
    tdstViewportManagement *d_stViewportManagement; /* +0x5d8 */
    tdstNodeCameraList stCameraList;          /* +0x5dc caméras du niveau */
    void *hDrawSemaphore;                     /* +0x5e8 */
    tdstFamilyList *hFirstFamily;             /* +0x5ec familles chargées (ancre : premier, dernier, nombre) */
    tdstFamilyList *hLastFamily;              /* +0x5f0 */
    ubiS32 lNbFamilies;                       /* +0x5f4 */
    tdstAlwaysActiveCharacter *hFirstAlwaysActiveCharacter; /* +0x5f8 persos toujours actifs (ancre) */
    tdstAlwaysActiveCharacter *hLastAlwaysActiveCharacter; /* +0x5fc */
    ubiS32 lNbAlwaysActiveCharacters;         /* +0x600 */
    void *a_pvList604[3];                     /* +0x604 ancre d'une liste (rôle inconnu) */
    HIE_tdstSuperObject *hDebugCamera;        /* +0x610 caméra de mise au point (GAM_fn_vCheckIfDebugCamera) ;
                                                 jamais désactivée par un changement de fenêtre */
    union {
        ubiU32 bSamePlayerInAllViewports;     /* +0x614 non nul : toutes les fenêtres suivent le premier joueur
                                                 (supposé) */
        HIE_tdstSuperObject *hMainCamera;     /* +0x614 lu comme une caméra par fn_vReinitTheMap : assignée à la
                                                 fenêtre 0 et recopiée dans hDebugCamera (vague 7 ; les deux lectures
                                                 sont à réconcilier) */
    };
    GAM_tdstLanguage *d_stLanguages;          /* +0x618 langues */
    struct FIL_tdstFileNameList_ *p_stLevelList; /* +0x61c niveaux disponibles (GAM_fn_vCreateListOfLevel) */
    MAT_tdstTransformation stMatrix620;       /* +0x620 remise à l'identité à la mort du joueur */
    MAT_tdstTransformation stMatrix674;       /* +0x674 idem */
    ubiS32 lSubMapNumber;                     /* +0x6c8 */
    ubiU8 bEngineIsInPaused;                  /* +0x6cc */
    ubiU8 aUnknown6cd[0x6cf - 0x6cd];
    char a_szLevelName[150][C_lLevelNameLength]; /* +0x6cf noms des niveaux (vague 7 : premier caractère testé
                                                 par fn_vAnalyse3DOSSpecialInputActions ; supposé) */
    char a_szDemoName[GAM_C_lMaxDemos][GAM_C_lDemoNameLength];      /* +0x1863 */
    char a_szDemoLevelName[GAM_C_lMaxDemos][GAM_C_lDemoNameLength]; /* +0x19cb */
    ubiU8 ucNumberOfDemos;                    /* +0x1b33 */
    ubiU8 ucNbLevelNames;                     /* +0x1b34 (vague 7 : plus de 1 : la touche de choix de carte part
                                                 de la carte 0 ; supposé) */
    ubiU8 ucUnknown1b35;                      /* +0x1b35 lu dans le niveau (PLD_fn_vLoadLevel ; rôle inconnu) */
    ubiU8 ucWorldMapValueA;                   /* +0x1b36 valeurs de la carte du monde (rôle inconnu ; remises à 0 à
                                                 l'initialisation) */
    ubiU8 ucWorldMapValueB;                   /* +0x1b37 */
    ubiU8 ucWorldMapFlag;                     /* +0x1b38 */
    ubiU8 bWorldMapActive;                    /* +0x1b39 (supposé) */
    ubiU8 ucCurrentLanguage;                  /* +0x1b3a */
    ubiU8 ucNbLanguages;                      /* +0x1b3b nombre de langues (fn_p_stGetNbLanguages) */
    ubiU8 bEngineFrozen;                      /* +0x1b3c tant qu'il est non nul, la pause masque les jauges */
    ubiU8 ucUnknown1b3d;                      /* +0x1b3d remis à 0 à la mort du joueur */
    ubiU8 ucCameraMode;                       /* +0x1b3e (supposé) */
    ubiU8 ucImportanceLimit;                  /* +0x1b3f un acteur d'importance (tdstStandardGame.ucImportance)
                                                 supérieure n'entre pas dans la hiérarchie dynamique (supposé) */
    ubiU32 ulUnknown1b40;                     /* +0x1b40 lu dans le niveau (PLD_fn_vLoadLevel ; rôle inconnu) */
    ubiU32 ulNbSOL;                           /* +0x1b44 nombre d'entrées de d_p_stSOL (SOL_SearchSOLFromSPO) */
    ubiU8 aUnknown1b48[0x1b4c - 0x1b48];
    struct SOL_tdstSOL_ **d_p_stSOL;          /* +0x1b4c table des SOL (rôle inconnu ; premier champ : leur
                                                 super-objet) */
    struct WPG_tdstListOfGraphs *hListOfGraphs; /* +0x1b50 graphes du niveau */
    struct CINE_tdstCineList_ *p_stCineList;  /* +0x1b54 liste des cinématiques */
} tdstEngineStructure;
R3_CHECK_OFFSET(tdstEngineStructure, szNextLevelName, 0x1f);
R3_CHECK_OFFSET(tdstEngineStructure, szFirstLevelName, 0x3d);
R3_CHECK_OFFSET(tdstEngineStructure, ulDisplayFlags, 0x60);
R3_CHECK_OFFSET(tdstEngineStructure, ulTrameNumber, 0x64);
R3_CHECK_OFFSET(tdstEngineStructure, wEngineTimer, 0x68);
R3_CHECK_OFFSET(tdstEngineStructure, ulCurrentTimerCount, 0x6c);
R3_CHECK_OFFSET(tdstEngineStructure, a_ulClockCounters, 0x78);
R3_CHECK_OFFSET(tdstEngineStructure, ulUsefulDeltaTime, 0xb4);
R3_CHECK_OFFSET(tdstEngineStructure, xFrameLength, 0xbc);
R3_CHECK_OFFSET(tdstEngineStructure, ulTicksPerMilliSecond, 0xd0);
R3_CHECK_OFFSET(tdstEngineStructure, ucNumberOfPlayers, 0xd4);
R3_CHECK_OFFSET(tdstEngineStructure, a_hMainPlayer, 0xd8);
R3_CHECK_OFFSET(tdstEngineStructure, swDisplayDevice, 0xe8);
R3_CHECK_OFFSET(tdstEngineStructure, a_swViewport, 0xea);
R3_CHECK_OFFSET(tdstEngineStructure, a_stViewportAttributes, 0xf4);
R3_CHECK_OFFSET(tdstEngineStructure, a_hViewportCamera, 0x324);
R3_CHECK_OFFSET(tdstEngineStructure, a_swFixViewport, 0x338);
R3_CHECK_OFFSET(tdstEngineStructure, a_stFixViewportAttributes, 0x344);
R3_CHECK_OFFSET(tdstEngineStructure, a_stFixViewportAttributes[4].ulHeight, 0x50c);
R3_CHECK_OFFSET(tdstEngineStructure, a_ulViewportState, 0x59c);
R3_CHECK_OFFSET(tdstEngineStructure, a_stFixViewportSpecific, 0x574);
R3_CHECK_OFFSET(tdstEngineStructure, a_stViewportSpecific, 0x5b0);
R3_CHECK_OFFSET(tdstEngineStructure, d_stViewportManagement, 0x5d8);
R3_CHECK_OFFSET(tdstEngineStructure, stCameraList, 0x5dc);
R3_CHECK_OFFSET(tdstEngineStructure, hFirstFamily, 0x5ec);
R3_CHECK_OFFSET(tdstEngineStructure, hFirstAlwaysActiveCharacter, 0x5f8);
R3_CHECK_OFFSET(tdstEngineStructure, a_pvList604, 0x604);
R3_CHECK_OFFSET(tdstEngineStructure, hDebugCamera, 0x610);
R3_CHECK_OFFSET(tdstEngineStructure, d_stLanguages, 0x618);
R3_CHECK_OFFSET(tdstEngineStructure, stMatrix620, 0x620);
R3_CHECK_OFFSET(tdstEngineStructure, lSubMapNumber, 0x6c8);
R3_CHECK_OFFSET(tdstEngineStructure, a_szDemoLevelName, 0x19cb);
R3_CHECK_OFFSET(tdstEngineStructure, a_szLevelName, 0x6cf);
R3_CHECK_OFFSET(tdstEngineStructure, a_szDemoName, 0x1863);
R3_CHECK_OFFSET(tdstEngineStructure, ucNbLevelNames, 0x1b34);
R3_CHECK_OFFSET(tdstEngineStructure, ucNumberOfDemos, 0x1b33);
R3_CHECK_OFFSET(tdstEngineStructure, ucWorldMapValueA, 0x1b36);
R3_CHECK_OFFSET(tdstEngineStructure, bWorldMapActive, 0x1b39);
R3_CHECK_OFFSET(tdstEngineStructure, ucCurrentLanguage, 0x1b3a);
R3_CHECK_OFFSET(tdstEngineStructure, bEngineFrozen, 0x1b3c);
R3_CHECK_OFFSET(tdstEngineStructure, ucCameraMode, 0x1b3e);
R3_CHECK_OFFSET(tdstEngineStructure, ucUnknown1b35, 0x1b35);
R3_CHECK_OFFSET(tdstEngineStructure, ulUnknown1b40, 0x1b40);
R3_CHECK_OFFSET(tdstEngineStructure, ulNbSOL, 0x1b44);
R3_CHECK_OFFSET(tdstEngineStructure, d_p_stSOL, 0x1b4c);
R3_CHECK_OFFSET(tdstEngineStructure, hListOfGraphs, 0x1b50);
R3_CHECK_OFFSET(tdstEngineStructure, p_stCineList, 0x1b54);

extern tdstEngineStructure GAM_g_stEngineStructure;

#endif
