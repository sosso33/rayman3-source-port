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
 *
 * EN: port/sound/common/r3snd_bank.h — reader of the Rayman 3 sound banks (.hxc container of usnd / Hxaudio).
 *
 * Common to all audio backends: standard C library only (no audio API, no system call).
 * Format: docs/son_banques.md (reference: tools/sound/hxread.py).
 *
 *   - banks loaded by file name, stored in groups ("fixe", "transit1", "GAME"…) like the CBankDesc of usnd:
 *     R3SB_lLoadBank puts the bank on hold, R3SB_vFinishLoad(group) stores it in the group,
 *     R3SB_bUnloadGroup dismantles the group; a bank may belong to several groups (counted);
 *   - global table (kind, low word) → object for events (kind 1) and resources (kind 3), and full uuid →
 *     object for sound data (CPCWaveFileIdObj, 64-bit identifiers);
 *   - sound data in Data.hos / Data.hst ("DATA.HOS", "..\DATA.HST": path relative to the bank's directory)
 *     read on demand, kept in a counted cache (R3SB_p_ucAcquireWave / R3SB_vReleaseWave);
 *   - file names case-insensitively (Mac in uppercase, PC in mixed case): through a resolver provided by the
 *     backend (R3SB_vSetResolver; the SDL3 backend walks the directories), otherwise by trying cases (as is,
 *     uppercase, lowercase, capitalized).
 *
 * Thread: all functions are called by a single thread at a time (the game thread); the buffers returned by
 * R3SB_p_ucAcquireWave remain valid until R3SB_vReleaseWave and may be read by another thread.
 */
#ifndef R3SND_BANK_H
#define R3SND_BANK_H

#include <stddef.h>
#include <stdint.h>

typedef struct R3SB_UUID {
    uint32_t ulHi;                       /* genre : 1 événement, 3 ressource ; aléatoire pour les données
                                          * EN: kind: 1 event, 3 resource; random for data */
    uint32_t ulLo;                       /* groupe << 16 | rang | EN: group << 16 | index */
} R3SB_UUID;

enum {
    R3SB_CLS_UNKNOWN = 0,
    R3SB_CLS_EVENT,                      /* CEventResData */
    R3SB_CLS_WAVRES,                     /* CPCWavResData : « son » | EN: CPCWavResData: "sound" */
    R3SB_CLS_RANDOM,                     /* CRandomResData */
    R3SB_CLS_SWITCH,                     /* CSwitchResData */
    R3SB_CLS_WAVEFILE,                   /* CPCWaveFileIdObj : données d'un son
                                          * EN: CPCWaveFileIdObj: data of a sound */
    R3SB_CLS_PROGRAM,                    /* CProgramResData : programme de la machine virtuelle (thèmes)
                                          * EN: CProgramResData: virtual machine program (themes) */
    R3SB_CLS_ACTOR                       /* CActorResData */
};

enum {
    R3SB_WAVRES_LOOP = 1,                /* drapeaux de CPCWavResData | EN: flags of CPCWavResData */
    R3SB_WAVRES_MULTILANG = 2,
    R3SB_WAVRES_3DVOLUME = 8,            /* f_vSet2DParams (0x26cd30) : volume 3D (distance, micros) appliqué
                                          * EN: f_vSet2DParams (0x26cd30): 3D volume (distance, microphones) applied */
    R3SB_WAVRES_3DPAN = 0x10,            /* panoramique 3D appliqué | EN: 3D panning applied */
    R3SB_WAVRES_3DPITCH = 0x20           /* hauteur 3D (Doppler) appliquée | EN: 3D pitch (Doppler) applied */
};

enum {
    R3SB_CODEC_PCM = 1,                  /* PCM 16 bits petit-boutiste (Data.hos)
                                          * EN: 16-bit little-endian PCM (Data.hos) */
    R3SB_CODEC_UBIADPCM = 2              /* Ubi ADPCM 4 bits (Data.hst) | EN: 4-bit Ubi ADPCM (Data.hst) */
};

typedef struct R3SB_Event {
    const char *szName;
    uint32_t ulType;                     /* 0 jouer, 1 arrêter (2 à 6 : absents des données)
                                          * EN: 0 play, 1 stop (2 to 6: absent from the data) */
    R3SB_UUID stRes;
    float xRandom;                       /* aléa : facteur de lecture 1 ± aléa
                                          * EN: random spread: playback factor 1 ± spread */
    float xSemaphore;
    float xF20, xF24;
} R3SB_Event;

typedef struct R3SB_Lang {
    char szCode[4];                      /* « de », « en », « es », « fr », « it » | EN: "de", "en", "es", "fr", "it" */
    R3SB_UUID stWave;
} R3SB_Lang;

typedef struct R3SB_WavRes {
    const char *szName;
    float xVolumeDb;
    float xF38, xF1c;
    uint8_t ucFlags;                     /* R3SB_WAVRES_… ; 4, 8, 0x10, 0x20 : voir la doc
                                          * EN: R3SB_WAVRES_…; 4, 8, 0x10, 0x20: see the doc */
    R3SB_UUID stWave;                    /* données par défaut | EN: default data */
    uint32_t ulNbLangs;
    R3SB_Lang *a_stLangs;
} R3SB_WavRes;

typedef struct R3SB_Item {
    float xWeight;                       /* aléatoire : poids | EN: random: weight */
    uint32_t ulValue;                    /* commutateur : valeur | EN: switch: value */
    R3SB_UUID stRes;
} R3SB_Item;

typedef struct R3SB_Random {
    float xF04;                          /* 0, ou -3,04 (sans doute un volume en dB)
                                          * EN: 0, or -3.04 (probably a volume in dB) */
    float xNone;                         /* part de silence | EN: share of silence */
    uint32_t ulNbItems;
    R3SB_Item *a_stItems;
} R3SB_Random;

typedef struct R3SB_Switch {
    uint32_t ulSwitch;                   /* n° de commutateur (1 : matériau) | EN: switch number (1: material) */
    uint32_t ulDefault;
    uint32_t ulNbItems;
    R3SB_Item *a_stItems;
} R3SB_Switch;

typedef struct R3SB_Marker {
    uint32_t ulSample;                   /* position en échantillons (par canal)
                                          * EN: position in samples (per channel) */
    char szLabel[24];
} R3SB_Marker;

typedef struct R3SB_WaveFile {
    float xVolumeDb;
    uint8_t ucFlags;                     /* 1 externe, 2 flux | EN: 1 external, 2 stream */
    uint16_t uwCodec;                    /* R3SB_CODEC_… */
    uint16_t uwChannels;
    uint32_t ulRate;
    int32_t lFile;                       /* fichier externe (index interne), -1 : données dans la banque
                                          * EN: external file (internal index), -1: data in the bank */
    uint32_t ulOffset, ulSize;           /* bloc « data » : décalage dans le fichier externe (ou la banque), taille
                                          * EN: "data" chunk: offset in the external file (or the bank), size */
    uint32_t ulFrames;                   /* échantillons par canal (ump3, sinon calculé ; 0 si inconnu)
                                          * EN: samples per channel (ump3, otherwise computed; 0 if unknown) */
    uint32_t ulNbMarkers;
    R3SB_Marker *a_stMarkers;
} R3SB_WaveFile;

typedef struct R3SB_Program {
    const uint8_t *p_ucCode;             /* octets après version (en-tête de 26 mots, byte-code, chaînes)
                                          * EN: bytes after version (26-word header, byte code, strings) */
    uint32_t ulSize;
    uint8_t bIsTheme;                    /* contient le gestionnaire « OnIsTheme »
                                          * EN: contains the "OnIsTheme" handler */
} R3SB_Program;

typedef struct R3SB_Object {
    R3SB_UUID stId;
    int32_t lClass;                      /* R3SB_CLS_… */
    struct R3SB_Bank *p_stBank;
    uint32_t ulNbLinks;                  /* liens de l'index (parties d'un thème…)
                                          * EN: index links (parts of a theme…) */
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
 * Rend 1 et le chemin de l'hôte dans szOut si le fichier existe.
 * EN: Case-insensitive path resolver: szRel is relative to szDir, separated by "\" or "/", may contain "..".
 * Returns 1 and the host path in szOut if the file exists. */
typedef int (*R3SB_tdfnResolve)(const char *szDir, const char *szRel, char *szOut, size_t ulOut);
void R3SB_vSetResolver(R3SB_tdfnResolve p_fnResolve);
int R3SB_bResolve(const char *szDir, const char *szRel, char *szOut, size_t ulOut);

/* Dossiers de recherche des banques (chemins de l'hôte), dans l'ordre
 * EN: Bank search directories (host paths), in order */
void R3SB_vAddDirectory(const char *szHostDir);
void R3SB_vClearDirectories(void);
int R3SB_bDirectory(uint32_t ulIndex, char *szOut, size_t ulOut);   /* 0 au-delà du dernier | EN: 0 past the last one */

/* Banque « nom » (sans extension : « fixe », « trans\swamp_60 » ; ou avec « .hxc ») cherchée dans les dossiers :
 * 1 si chargée (ou déjà là) et mise en attente du prochain R3SB_vFinishLoad ; 0 sans erreur si absente ;
 * -1 si le fichier est illisible ou mal formé (message sur stderr).
 * EN: Bank "name" (without extension: "fixe", "trans\swamp_60"; or with ".hxc") searched for in the directories: 1
 * if loaded (or already there) and put on hold for the next R3SB_vFinishLoad; 0 without error if absent; -1 if
 * the file is unreadable or malformed (message on stderr). */
int R3SB_lLoadBank(const char *szName);
int R3SB_lLoadBankFile(const char *szHostPath);       /* même chose, chemin de l'hôte direct
                                                       * EN: same thing, direct host path */
void R3SB_vFinishLoad(const char *szGroup);           /* banques en attente → groupe | EN: banks on hold → group */
int R3SB_bUnloadGroup(const char *szGroup);           /* 1 si le groupe existait | EN: 1 if the group existed */
void R3SB_vUnloadAll(void);

/* Objets : genre 1 (événement) ou 3 (ressource) par mot bas ; données par uuid complet. NULL si absent.
 * EN: Objects: kind 1 (event) or 3 (resource) by low word; data by full uuid. NULL if absent. */
const R3SB_Object *R3SB_p_stFind(uint32_t ulHi, uint32_t ulLo);
const R3SB_Object *R3SB_p_stFindId(R3SB_UUID stId);

/* Données d'un son (bloc « data », PCM ou ADPCM), lues au besoin et gardées dans un cache compté.
 * NULL si illisible. Chaque Acquire réussi appelle un Release.
 * EN: Data of a sound ("data" chunk, PCM or ADPCM), read as needed and kept in a counted cache. NULL if unreadable.
 * Each successful Acquire calls for a Release. */
const uint8_t *R3SB_p_ucAcquireWave(const R3SB_Object *p_stWave, uint32_t *p_ulSize);
void R3SB_vReleaseWave(const uint8_t *p_ucData);
void R3SB_vSetCacheLimit(size_t ulBytes);             /* données non utilisées gardées jusqu'à cette taille
                                                       * EN: unused data kept up to this size */

/* Comptes pour les tests : banques, objets, octets du cache | EN: Counts for tests: banks, objects, cache bytes */
void R3SB_vStats(uint32_t *p_ulBanks, uint32_t *p_ulObjects, size_t *p_ulCacheBytes);

#endif
