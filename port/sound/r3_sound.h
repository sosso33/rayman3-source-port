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
 *   sdl3    : SDL3 audio, mixeur logiciel ; banques et décodeurs dans port/sound/common/ (C standard seulement,
 *             réutilisables par un autre dorsal).
 * Aucun code hors d'un dorsal n'appelle une API audio.
 *
 * Ajouts compatibles du 2026-12-10 (la colle peut les ignorer : valeurs par défaut sensées) : R3SND_SetLanguage,
 * R3SND_StopVoiceMode (arrêt doux), R3SND_StopAll ; contrat précisé de R3SND_LoadBank (absente : 0 sans erreur) et
 * du dossier « drivers ».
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
 * Les chemins sont ceux du jeu (à la Windows : « …\World\Sound\ ») ; le dorsal les traduit (port/r3_path.h) et
 * ouvre les fichiers sans tenir compte de la casse.
 * Séquence d'un chargement de niveau : BeginDataLoad(« Rayman3 »), LoadBank(…)…, FinishLoad(…), EndDataLoad.
 * LoadBank reçoit des noms logiques (« fixe », « trans\swamp_60 », et des noms sans fichier : « 12 », « I34 ») :
 * une banque absente rend 0 SANS erreur ni message (le jeu ignore le résultat). Une banque chargée est mise en
 * attente ; FinishLoad(groupe) range les banques en attente dans le groupe (« fixe », « transit1 », « GAME ») ;
 * UnloadBank(groupe) défait le groupe.
 * Dossier « drivers » (drivers\themeprog.hxc, gestionnaire de thème, toujours chargé par usnd) : il n'est pas sous
 * World\Sound ; règle fixe du dorsal : <dossier de données>\..\..\..\drivers (Data/drivers à côté de
 * Data/GAMEDATABIN/World/Sound), essayé au premier BeginDataLoad ; absent (PC) : sans erreur. */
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

/* Langue des voix (sons multilingues) : code ISO à 2 lettres « fr », « en », « de », « es », « it ». Sans appel :
 * variable R3_SOUND_LANG, sinon « en ». Le jeu donne « 00 » anglais, « 01 » français… (CMacGame::GetLanguageCode) :
 * la colle traduit. Vaut pour les voix lancées ensuite. */
void R3SND_SetLanguage(const char *szIsoCode);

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
    float xRollOffMinGain;          /* gain (linéaire) au-delà de xRollOffEnd : plancher de l'atténuation de l'objet
                                       (int2dB(ucRollOffFlag) d'usnd ; 0 : silence, valeur par défaut) */
} R3SND_Voice3D;
/* Atténuation par la distance et panoramique : comme usnd (CWavResObj::f_vSet2DParams, 0x26cd30), le dorsal ne les
 * applique qu'aux sons dont la ressource (CPCWavResData) porte le drapeau 8 (volume) ou 0x10 (panoramique). Les
 * répliques de cinématique sans drapeau 8 (VD_IN17_Murf…, 0x16) s'entendent donc à plein volume à toute distance. */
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
void R3SND_StopVoice(R3SND_Voice hVoice);           /* = R3SND_StopVoiceMode(h, R3SND_STOP_IMMEDIATE) */
enum {
    R3SND_STOP_IMMEDIATE = 0,       /* fin tout de suite pour le jeu (le dorsal peut fondre en quelques ms) */
    R3SND_STOP_SOFT = 1             /* fin musicale : thème (OnStop, partie de sortie) ou fondu ; la voix reste « en
                                       cours » jusqu'à sa vraie fin */
};
void R3SND_StopVoiceMode(R3SND_Voice hVoice, int32_t lMode);
void R3SND_StopAll(void);                             /* arrêt général (ReInit du thème, SND_fn_vKillAllObjectSound) */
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

/* Marqueurs rencontrés depuis l'appel précédent (si bWantsMarkers), dans l'ordre : rend 0 quand il n'y en a plus.
 * Repères des sons (docs/son_banques.md §3.3), rendus quand la position de lecture les passe :
 *   - MUSIC : repère d'une partie du thème audible (le gestionnaire de thème, drivers/themeprog, les reçoit par
 *     SetAllSyncMarkers et range l'étiquette dans sMarker) ; szLabel = étiquette (« 1 », « 2 », « Mback001 »…). La
 *     colle la range dans les emplacements du jeu comme CMusicMarkerNotifTarget::fv_vVarChanged ;
 *   - PHONEME : repère d'une lettre d'un son hors thème (dialogues : A à F) ; lValue = la lettre (lèvres) ;
 *   - OTHER : autre repère d'un son hors thème (« 1 » au début et « 2 » à la fin des dialogues) ; szLabel. */
enum {
    R3SND_MARKER_PHONEME = 0,       /* lèvres : lValue = caractère du phonème */
    R3SND_MARKER_MUSIC = 1,         /* musique : szLabel = étiquette du repère */
    R3SND_MARKER_OTHER = 2          /* autre repère hors thème : szLabel */
};
#define R3SND_C_lMarkerLabel 32
typedef struct R3SND_Marker {
    int32_t lKind;
    R3SND_Voice hVoice;
    int32_t lValue;
    char szLabel[R3SND_C_lMarkerLabel];  /* terminée par 0 */
} R3SND_Marker;
int R3SND_PollMarker(R3SND_Marker *p_stMarker);

/* ---- Flux PCM (son des vidéos, port/video/) ----
 * Échantillons 16 bits signés entrelacés, à la fréquence et au nombre de voies donnés ; le dorsal les convertit et
 * les mélange au reste. R3SND_StreamQueued rend le nombre d'images (échantillons par voie) poussées et pas encore
 * jouées : l'appelant en tire l'horloge de la vidéo. Un dorsal sans sortie rend 0 à l'ouverture (l'appelant suit
 * alors l'horloge du système). Ajout compatible du 2026-12-11. */
typedef uint32_t R3SND_Stream;      /* 0 : aucun */
R3SND_Stream R3SND_StreamOpen(uint32_t ulSampleRate, uint32_t ulChannels);
int R3SND_StreamPush(R3SND_Stream hStream, const int16_t *a_wSamples, uint32_t ulFrames);   /* 1 si accepté */
uint32_t R3SND_StreamQueued(R3SND_Stream hStream);
void R3SND_StreamSetVolume(R3SND_Stream hStream, float xDecibel);
void R3SND_StreamPause(R3SND_Stream hStream, int bPause);
void R3SND_StreamClose(R3SND_Stream hStream);

#endif
