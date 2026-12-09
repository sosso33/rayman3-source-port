/*
 * port/sound/r3_sound.h — couche de son du portage : ce que reçoit un dorsal audio.
 *
 * Le jeu parle au moteur de son d'Ubisoft (« usnd », C++ du portage Mac) par l'interface C SND_… et quelques
 * méthodes C++ (src/snd/snd.h). Décision du projet : usnd n'est PAS décompilé. port/glue/snd.c (côté jeu) en
 * reprend la partie visible du jeu — types d'acteurs, acteurs, canaux, poignées de sons, sémaphores, lignes de
 * volume, jingles, thème musical, micros — et confie à cette interface ce qui touche réellement au son : lecture des
 * banques, description des événements, voix, volumes, position 3D, auditeurs. Catalogue : docs/son_usnd.md.
 *
 * Dorsals (port/sound/<R3_SOUND>/, choisi par tools/native/build.sh) :
 *   null    : silence ; état cohérent (une voix est « en cours » jusqu'à la mise à jour suivante, ou pendant
 *             R3_SOUND_NULL_MS millisecondes) ;
 *   à venir : SDL3 audio (ou une autre bibliothèque) avec un lecteur des banques du jeu.
 * Aucun code hors d'un dorsal n'appelle une API audio.
 *
 * Contrat général :
 *   - toutes les fonctions sont appelées par le fil du jeu (fil principal ou fil de transition, jamais en même
 *     temps : la colle sérialise par son verrou) ; un dorsal qui mixe dans son propre fil se protège lui-même ;
 *   - les volumes sont en décibels (0 : plein volume ; -100 : silence), comme les modificateurs de volume d'usnd ;
 *   - les positions sont en unités du monde (mètres), repère du jeu (Z vers le haut) ;
 *   - un dorsal peut ignorer tout ce qu'il ne sait pas faire, mais doit garder R3SND_VoiceState cohérent : le jeu
 *     (IA, cinématiques, jingles, sémaphores) attend la fin des sons.
 */
#ifndef R3_SOUND_H
#define R3_SOUND_H

#include <stdint.h>

/* ---- Initialisation ---- */
typedef struct R3SND_InitParams {
    uint32_t ulSampleRate;          /* 44100 dans l'original */
    uint32_t ulChannels;            /* 2 */
    uint32_t ulBitsPerSample;       /* 16 */
} R3SND_InitParams;

/* Capacités du dorsal : la colle n'interroge pas le jeu (positions, vitesses, micros) si personne n'en a besoin */
typedef struct R3SND_Caps {
    uint8_t bWants3D;               /* positions et vitesses des objets, micros (auditeurs) */
    uint8_t bWantsMarkers;          /* marqueurs (phonèmes de synchronisation des lèvres, marqueurs musicaux) */
} R3SND_Caps;

int R3SND_Init(const R3SND_InitParams *p_stParams);   /* 1 si le dorsal produit du son (0 : silence, sans erreur) */
void R3SND_Shutdown(void);
void R3SND_GetCaps(R3SND_Caps *p_stCaps);

/* ---- Données : dossiers, chargement, banques ----
 * Les chemins sont ceux du jeu (à la Windows : « …\World\Sound\ ») ; le dorsal les traduit (port/r3_path.h).
 * Séquence d'un chargement de niveau : BeginDataLoad(« Rayman3 »), LoadBank(…)…, FinishLoad(…), EndDataLoad. */
void R3SND_AddDataDirectory(const char *szGamePath);
void R3SND_ClearDataDirectories(void);
int R3SND_BeginDataLoad(const char *szProject);       /* index du projet (« Rayman3 ») ; 1 si réussi */
int R3SND_LoadBank(const char *szBank);               /* 1 si la banque est chargée (ou déjà là) */
void R3SND_FinishLoad(const char *szBank);            /* fin du chargement des banques demandées */
int R3SND_UnloadBank(const char *szBank);
void R3SND_EndDataLoad(void);                         /* caches de chargement vidés */

/* ---- Événements ----
 * Un événement (CEventResData d'usnd) est désigné par l'identifiant que portent les données du jeu (CUUID de
 * genre 1). Le dorsal, qui lit les banques, le décrit ; un identifiant inconnu rend 0 (le jeu reçoit alors NULL). */
enum {
    R3SND_EVT_PLAY = 0,             /* jouer (0, 2, 3, 4, 6 : variantes de lecture dans usnd) */
    R3SND_EVT_STOP = 1,             /* arrêter la ressource sur le canal de l'objet */
    R3SND_EVT_STOP_ALL = 5          /* arrêter tous les sons */
};
typedef struct R3SND_EventInfo {
    int32_t lType;                  /* R3SND_EVT_… (valeur d'usnd telle quelle : 0 à 6 ; 7 et plus : sans effet) */
    float xSemaphore;               /* numéro de sémaphore (0 : aucun) */
    uint32_t ulResId;               /* ressource jouée ou arrêtée (son, flux, conteneur aléatoire, commutateur…) */
    uint8_t bIsTheme;               /* thème musical (propriété « OnIsTheme ») : retenu par SND_fn_vSaveLastTheme */
    uint8_t bLoop;                  /* boucle (renseignement ; la fin d'une boucle n'arrive que par un arrêt) */
} R3SND_EventInfo;
int R3SND_GetEventInfo(uint32_t ulEventId, R3SND_EventInfo *p_stInfo);

/* ---- Lignes de volume (bus) ----
 * Chaque type d'objet sonore du jeu (bruitages, voix, musique, ambiance, menu) joue sur une ligne de volume ;
 * l'interface du jeu règle une ligne de 0 à 127, la colle la convertit en décibels (table du jeu
 * SND_g_a_xIntToDecibel) et applique l'atténuation des jingles. */
void R3SND_SetBusVolume(int32_t lBus, float xDecibel);

/* ---- Voix ---- */
typedef uint32_t R3SND_Voice;       /* 0 : aucune */
typedef struct R3SND_Vec3 {
    float xX, xY, xZ;
} R3SND_Vec3;
typedef struct R3SND_Voice3D {
    R3SND_Vec3 stPosition;
    R3SND_Vec3 stVelocity;
    float xRollOffStart;            /* distance de début d'atténuation (saturation) */
    float xRollOffEnd;              /* distance de silence */
    uint8_t bAudible;               /* faux : objet hors de portée du micro (secteurs sans interaction sonore) */
    uint8_t ucReverb;
} R3SND_Voice3D;
typedef struct R3SND_PlayDesc {
    uint32_t ulEventId;
    uint32_t ulResId;
    int32_t lBus;                   /* ligne de volume du type d'objet */
    int32_t lPriority;              /* priorité de la requête (0 partout dans le jeu) */
    int32_t lSwitch;                /* valeur de commutateur (matériau sonore du sol…) pour les ressources à choix */
    float xPitchCoef;               /* coefficient de vitesse de l'objet (1.0 : normal) */
    uint8_t b3D;                    /* son attaché à un objet (sinon : son « plat », musique, menu…) */
    R3SND_Voice3D st3D;             /* position initiale si b3D */
} R3SND_PlayDesc;
R3SND_Voice R3SND_Play(const R3SND_PlayDesc *p_stDesc);   /* 0 si la voix n'a pas pu être créée */
void R3SND_StopVoice(R3SND_Voice hVoice);
void R3SND_PauseVoice(R3SND_Voice hVoice, int bPause);
void R3SND_SetVoice3D(R3SND_Voice hVoice, const R3SND_Voice3D *p_st3D);

enum {
    R3SND_VOICE_ENDED = 0,          /* finie, arrêtée ou inconnue */
    R3SND_VOICE_PLAYING = 1,
    R3SND_VOICE_PAUSED = 2
};
int R3SND_VoiceState(R3SND_Voice hVoice);

/* ---- Auditeurs (micros du jeu) ---- */
typedef struct R3SND_Listener {
    R3SND_Vec3 stPosition, stVelocity, stFront, stUp;
} R3SND_Listener;
void R3SND_SetListenerCount(int32_t lCount);
void R3SND_SetListener(int32_t lIndex, const R3SND_Listener *p_stListener);
void R3SND_SetPan(int bPanOn);                        /* panoramique (CMicroManager::fs_vSetPanOn) */

/* ---- Image ----
 * Appelée une fois par image du jeu (SND_fn_vSynchroSound) et quand la colle doit appliquer tout de suite une pause
 * ou une reprise : le dorsal y fait avancer l'état de ses voix. */
void R3SND_Update(void);

/* Marqueurs rencontrés depuis l'appel précédent (si bWantsMarkers) : rend 0 quand il n'y en a plus. */
enum {
    R3SND_MARKER_PHONEME = 0,       /* lèvres : lValue = caractère du phonème */
    R3SND_MARKER_MUSIC = 1          /* musique : lSlot = emplacement, lValue = marqueur */
};
typedef struct R3SND_Marker {
    int32_t lKind;
    R3SND_Voice hVoice;
    int32_t lSlot;
    int32_t lValue;
} R3SND_Marker;
int R3SND_PollMarker(R3SND_Marker *p_stMarker);

#endif
