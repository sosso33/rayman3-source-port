/*
 * port/sound/common/r3snd_bank.h — lecteur des banques de sons de Rayman 3 (conteneur .hxc d'usnd / Hxaudio).
 *
 * Commun à tous les dorsals audio : bibliothèque C standard seulement (aucune API audio, aucun appel système).
 * Format : docs/son_banques.md (référence : tools/sound/hxread.py).
 *
 *   - banques chargées par nom de fichier, rangées dans des groupes (« fixe », « transit1 », « GAME »…) comme les
 *     CBankDesc d'usnd : R3SB_lLoadBank met la banque en attente, R3SB_vFinishLoad(groupe) la range dans le groupe,
 *     R3SB_bUnloadGroup défait le groupe ; une banque peut appartenir à plusieurs groupes (comptée) ;
 *   - table globale (genre, mot bas) → objet pour les événements (genre 1) et les ressources (genre 3), et uuid
 *     complet → objet pour les données des sons (CPCWaveFileIdObj, identifiants de 64 bits) ;
 *   - données des sons dans Data.hos / Data.hst (« DATA.HOS », « ..\DATA.HST » : chemin relatif au dossier de la
 *     banque) lues à la demande, gardées dans un cache compté (R3SB_p_ucAcquireWave / R3SB_vReleaseWave) ;
 *   - noms de fichiers sans tenir compte de la casse (Mac en majuscules, PC en casse mélangée) : par un résolveur
 *     fourni par le dorsal (R3SB_vSetResolver ; le dorsal SDL3 parcourt les dossiers), sinon par essais de casses
 *     (tel quel, majuscules, minuscules, initiale majuscule).
 *
 * Fil : toutes les fonctions sont appelées par un seul fil à la fois (le fil du jeu) ; les tampons rendus par
 * R3SB_p_ucAcquireWave restent valables jusqu'à R3SB_vReleaseWave et peuvent être lus par un autre fil.
 */
#ifndef R3SND_BANK_H
#define R3SND_BANK_H

#include <stddef.h>
#include <stdint.h>

typedef struct R3SB_UUID {
    uint32_t ulHi;                       /* genre : 1 événement, 3 ressource ; aléatoire pour les données */
    uint32_t ulLo;                       /* groupe << 16 | rang */
} R3SB_UUID;

enum {
    R3SB_CLS_UNKNOWN = 0,
    R3SB_CLS_EVENT,                      /* CEventResData */
    R3SB_CLS_WAVRES,                     /* CPCWavResData : « son » */
    R3SB_CLS_RANDOM,                     /* CRandomResData */
    R3SB_CLS_SWITCH,                     /* CSwitchResData */
    R3SB_CLS_WAVEFILE,                   /* CPCWaveFileIdObj : données d'un son */
    R3SB_CLS_PROGRAM,                    /* CProgramResData : programme de la machine virtuelle (thèmes) */
    R3SB_CLS_ACTOR                       /* CActorResData */
};

enum {
    R3SB_WAVRES_LOOP = 1,                /* drapeaux de CPCWavResData */
    R3SB_WAVRES_MULTILANG = 2,
    R3SB_WAVRES_3DVOLUME = 8,            /* f_vSet2DParams (0x26cd30) : volume 3D (distance, micros) appliqué */
    R3SB_WAVRES_3DPAN = 0x10,            /* panoramique 3D appliqué */
    R3SB_WAVRES_3DPITCH = 0x20           /* hauteur 3D (Doppler) appliquée */
};

enum {
    R3SB_CODEC_PCM = 1,                  /* PCM 16 bits petit-boutiste (Data.hos) */
    R3SB_CODEC_UBIADPCM = 2              /* Ubi ADPCM 4 bits (Data.hst) */
};

typedef struct R3SB_Event {
    const char *szName;
    uint32_t ulType;                     /* 0 jouer, 1 arrêter (2 à 6 : absents des données) */
    R3SB_UUID stRes;
    float xRandom;                       /* aléa : facteur de lecture 1 ± aléa */
    float xSemaphore;
    float xF20, xF24;
} R3SB_Event;

typedef struct R3SB_Lang {
    char szCode[4];                      /* « de », « en », « es », « fr », « it » */
    R3SB_UUID stWave;
} R3SB_Lang;

typedef struct R3SB_WavRes {
    const char *szName;
    float xVolumeDb;
    float xF38, xF1c;
    uint8_t ucFlags;                     /* R3SB_WAVRES_… ; 4, 8, 0x10, 0x20 : voir la doc */
    R3SB_UUID stWave;                    /* données par défaut */
    uint32_t ulNbLangs;
    R3SB_Lang *a_stLangs;
} R3SB_WavRes;

typedef struct R3SB_Item {
    float xWeight;                       /* aléatoire : poids */
    uint32_t ulValue;                    /* commutateur : valeur */
    R3SB_UUID stRes;
} R3SB_Item;

typedef struct R3SB_Random {
    float xF04;                          /* 0, ou -3,04 (sans doute un volume en dB) */
    float xNone;                         /* part de silence */
    uint32_t ulNbItems;
    R3SB_Item *a_stItems;
} R3SB_Random;

typedef struct R3SB_Switch {
    uint32_t ulSwitch;                   /* n° de commutateur (1 : matériau) */
    uint32_t ulDefault;
    uint32_t ulNbItems;
    R3SB_Item *a_stItems;
} R3SB_Switch;

typedef struct R3SB_Marker {
    uint32_t ulSample;                   /* position en échantillons (par canal) */
    char szLabel[24];
} R3SB_Marker;

typedef struct R3SB_WaveFile {
    float xVolumeDb;
    uint8_t ucFlags;                     /* 1 externe, 2 flux */
    uint16_t uwCodec;                    /* R3SB_CODEC_… */
    uint16_t uwChannels;
    uint32_t ulRate;
    int32_t lFile;                       /* fichier externe (index interne), -1 : données dans la banque */
    uint32_t ulOffset, ulSize;           /* bloc « data » : décalage dans le fichier externe (ou la banque), taille */
    uint32_t ulFrames;                   /* échantillons par canal (ump3, sinon calculé ; 0 si inconnu) */
    uint32_t ulNbMarkers;
    R3SB_Marker *a_stMarkers;
} R3SB_WaveFile;

typedef struct R3SB_Program {
    const uint8_t *p_ucCode;             /* octets après version (en-tête de 26 mots, byte-code, chaînes) */
    uint32_t ulSize;
    uint8_t bIsTheme;                    /* contient le gestionnaire « OnIsTheme » */
} R3SB_Program;

typedef struct R3SB_Object {
    R3SB_UUID stId;
    int32_t lClass;                      /* R3SB_CLS_… */
    struct R3SB_Bank *p_stBank;
    uint32_t ulNbLinks;                  /* liens de l'index (parties d'un thème…) */
    R3SB_UUID *a_stLinks;
    union {
        R3SB_Event stEvent;
        R3SB_WavRes stWavRes;
        R3SB_Random stRandom;
        R3SB_Switch stSwitch;
        R3SB_WaveFile stWave;
        R3SB_Program stProgram;
    } u;
    struct R3SB_Object *p_stNextHash;
} R3SB_Object;

/* Résolveur de chemins sans casse : szRel est relatif à szDir, séparé par « \ » ou « / », peut contenir « .. ».
 * Rend 1 et le chemin de l'hôte dans szOut si le fichier existe. */
typedef int (*R3SB_tdfnResolve)(const char *szDir, const char *szRel, char *szOut, size_t ulOut);
void R3SB_vSetResolver(R3SB_tdfnResolve p_fnResolve);
int R3SB_bResolve(const char *szDir, const char *szRel, char *szOut, size_t ulOut);

/* Dossiers de recherche des banques (chemins de l'hôte), dans l'ordre */
void R3SB_vAddDirectory(const char *szHostDir);
void R3SB_vClearDirectories(void);
int R3SB_bDirectory(uint32_t ulIndex, char *szOut, size_t ulOut);   /* 0 au-delà du dernier */

/* Banque « nom » (sans extension : « fixe », « trans\swamp_60 » ; ou avec « .hxc ») cherchée dans les dossiers :
 * 1 si chargée (ou déjà là) et mise en attente du prochain R3SB_vFinishLoad ; 0 sans erreur si absente ;
 * -1 si le fichier est illisible ou mal formé (message sur stderr). */
int R3SB_lLoadBank(const char *szName);
int R3SB_lLoadBankFile(const char *szHostPath);       /* même chose, chemin de l'hôte direct */
void R3SB_vFinishLoad(const char *szGroup);           /* banques en attente → groupe */
int R3SB_bUnloadGroup(const char *szGroup);           /* 1 si le groupe existait */
void R3SB_vUnloadAll(void);

/* Objets : genre 1 (événement) ou 3 (ressource) par mot bas ; données par uuid complet. NULL si absent. */
const R3SB_Object *R3SB_p_stFind(uint32_t ulHi, uint32_t ulLo);
const R3SB_Object *R3SB_p_stFindId(R3SB_UUID stId);

/* Données d'un son (bloc « data », PCM ou ADPCM), lues au besoin et gardées dans un cache compté.
 * NULL si illisible. Chaque Acquire réussi appelle un Release. */
const uint8_t *R3SB_p_ucAcquireWave(const R3SB_Object *p_stWave, uint32_t *p_ulSize);
void R3SB_vReleaseWave(const uint8_t *p_ucData);
void R3SB_vSetCacheLimit(size_t ulBytes);             /* données non utilisées gardées jusqu'à cette taille */

/* Comptes pour les tests : banques, objets, octets du cache */
void R3SB_vStats(uint32_t *p_ulBanks, uint32_t *p_ulObjects, size_t *p_ulCacheBytes);

#endif
