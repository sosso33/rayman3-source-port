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
 *
 * EN: port/sound/r3_sound.h — sound layer of the port: what an audio backend receives.
 *
 * The game talks to Ubisoft's sound engine ("usnd", C++ of the Mac port) through the SND_… C interface and a few
 * C++ methods (src/snd/snd.h). Project decision: usnd is NOT decompiled. port/glue/snd.c (game side)
 * reimplements the part of it visible to the game — actor types, actors, channels, sound handles, semaphores,
 * volume lines, jingles, music theme, microphones — and hands this interface whatever actually touches sound:
 * reading banks, event descriptions, voices, volumes, 3D position, listeners. Catalog: docs/son_usnd.md.
 *
 * Backends (port/sound/<R3_SOUND>/, chosen by tools/native/build.sh):
 *   null    : silence; consistent state (a voice is "playing" until the next update, or for
 *             R3_SOUND_NULL_MS milliseconds);
 *   sdl3    : SDL3 audio, software mixer; banks and decoders in port/sound/common/ (standard C only,
 *             reusable by another backend).
 * No code outside a backend calls an audio API.
 *
 * Compatible additions of 2026-12-10 (the glue may ignore them: sensible defaults): R3SND_SetLanguage,
 * R3SND_StopVoiceMode (soft stop), R3SND_StopAll; clarified contract of R3SND_LoadBank (absent: 0 without error)
 * and of the "drivers" folder.
 *
 * General contract:
 *   - all functions are called by the game thread (main thread or transition thread, never at the same
 *     time: the glue serializes with its lock); a backend that mixes in its own thread protects itself;
 *   - volumes are in decibels (0: full volume; -100: silence), like usnd's volume modifiers;
 *   - positions are in world units (meters), game coordinate system (Z up);
 *   - a backend may ignore whatever it cannot do, but must keep R3SND_VoiceState consistent: the game
 *     (AI, cinematics, jingles, semaphores) waits for sounds to end.
 */
#ifndef R3_SOUND_H
#define R3_SOUND_H

#include <stdint.h>

/* ---- Initialisation ---- | EN: ---- Initialization ---- */
typedef struct R3SND_InitParams {
    uint32_t ulSampleRate;          /* 44100 dans l'original | EN: 44100 in the original */
    uint32_t ulChannels;            /* 2 */
    uint32_t ulBitsPerSample;       /* 16 */
} R3SND_InitParams;

/* Capacités du dorsal : la colle n'interroge pas le jeu (positions, vitesses, micros) si personne n'en a besoin
 * EN: Backend capabilities: the glue does not query the game (positions, velocities, mics) if nobody needs them */
typedef struct R3SND_Caps {
    uint8_t bWants3D;               /* positions et vitesses des objets, micros (auditeurs)
                                     * EN: object positions and velocities, microphones (listeners) */
    uint8_t bWantsMarkers;          /* marqueurs (phonèmes de synchronisation des lèvres, marqueurs musicaux)
                                     * EN: markers (lip-sync phonemes, music markers) */
} R3SND_Caps;

int R3SND_Init(const R3SND_InitParams *p_stParams);   /* 1 si le dorsal produit du son (0 : silence, sans erreur)
                                                       * EN: 1 if the backend produces sound (0: silence, without
                                                       * error) */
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
 * Data/GAMEDATABIN/World/Sound), essayé au premier BeginDataLoad ; absent (PC) : sans erreur.
 *
 * EN: ---- Data: folders, loading, banks ----
 * Paths are the game's (Windows style: "…\World\Sound\"); the backend translates them (port/r3_path.h) and
 * opens files case-insensitively.
 * Sequence of a level load: BeginDataLoad("Rayman3"), LoadBank(…)…, FinishLoad(…), EndDataLoad.
 * LoadBank receives logical names ("fixe", "trans\swamp_60", and names with no file: "12", "I34"):
 * a missing bank returns 0 WITHOUT error or message (the game ignores the result). A loaded bank is put on
 * hold; FinishLoad(group) files the pending banks into the group ("fixe", "transit1", "GAME");
 * UnloadBank(group) dismantles the group.
 * "drivers" folder (drivers\themeprog.hxc, theme manager, always loaded by usnd): it is not under
 * World\Sound; fixed rule of the backend: <data folder>\..\..\..\drivers (Data/drivers next to
 * Data/GAMEDATABIN/World/Sound), tried at the first BeginDataLoad; absent (PC): no error. */
void R3SND_AddDataDirectory(const char *szGamePath);
void R3SND_ClearDataDirectories(void);
int R3SND_BeginDataLoad(const char *szProject);       /* index du projet (« Rayman3 ») ; 1 si réussi
                                                       * EN: project index ("Rayman3"); 1 on success */
int R3SND_LoadBank(const char *szBank);               /* 1 si la banque est chargée (ou déjà là)
                                                       * EN: 1 if the bank is loaded (or already there) */
void R3SND_FinishLoad(const char *szBank);            /* fin du chargement des banques demandées
                                                       * EN: end of loading of the requested banks */
int R3SND_UnloadBank(const char *szBank);
void R3SND_EndDataLoad(void);                         /* caches de chargement vidés | EN: loading caches emptied */

/* ---- Événements ----
 * Un événement (CEventResData d'usnd) est désigné par l'identifiant que portent les données du jeu (CUUID de
 * genre 1). Le dorsal, qui lit les banques, le décrit ; un identifiant inconnu rend 0 (le jeu reçoit alors NULL).
 * EN: ---- Events ----
 * An event (usnd's CEventResData) is designated by the identifier carried by the game data (CUUID of
 * kind 1). The backend, which reads the banks, describes it; an unknown identifier returns 0 (the game then
 * receives NULL). */
enum {
    R3SND_EVT_PLAY = 0,             /* jouer (0, 2, 3, 4, 6 : variantes de lecture dans usnd)
                                     * EN: play (0, 2, 3, 4, 6: playback variants in usnd) */
    R3SND_EVT_STOP = 1,             /* arrêter la ressource sur le canal de l'objet
                                     * EN: stop the resource on the object's channel */
    R3SND_EVT_STOP_ALL = 5          /* arrêter tous les sons | EN: stop all sounds */
};
typedef struct R3SND_EventInfo {
    int32_t lType;                  /* R3SND_EVT_… (valeur d'usnd telle quelle : 0 à 6 ; 7 et plus : sans effet)
                                     * EN: R3SND_EVT_… (usnd value as is: 0 to 6; 7 and above: no effect) */
    float xSemaphore;               /* numéro de sémaphore (0 : aucun) | EN: semaphore number (0: none) */
    uint32_t ulResId;               /* ressource jouée ou arrêtée (son, flux, conteneur aléatoire, commutateur…)
                                     * EN: resource played or stopped (sound, stream, random container, switch…) */
    uint8_t bIsTheme;               /* thème musical (propriété « OnIsTheme ») : retenu par SND_fn_vSaveLastTheme
                                     * EN: music theme ("OnIsTheme" property): remembered by SND_fn_vSaveLastTheme */
    uint8_t bLoop;                  /* boucle (renseignement ; la fin d'une boucle n'arrive que par un arrêt)
                                     * EN: loop (informational; the end of a loop only comes through a stop) */
} R3SND_EventInfo;
int R3SND_GetEventInfo(uint32_t ulEventId, R3SND_EventInfo *p_stInfo);

/* Langue des voix (sons multilingues) : code ISO à 2 lettres « fr », « en », « de », « es », « it ». Sans appel :
 * variable R3_SOUND_LANG, sinon « en ». Le jeu donne « 00 » anglais, « 01 » français… (CMacGame::GetLanguageCode) :
 * la colle traduit. Vaut pour les voix lancées ensuite.
 * EN: Voice language (multilingual sounds): 2-letter ISO code "fr", "en", "de", "es", "it". Without a call:
 * R3_SOUND_LANG variable, otherwise "en". The game gives "00" English, "01" French…
 * (CMacGame::GetLanguageCode): the glue translates. Applies to voices started afterwards. */
void R3SND_SetLanguage(const char *szIsoCode);

/* ---- Lignes de volume (bus) ----
 * Chaque type d'objet sonore du jeu (bruitages, voix, musique, ambiance, menu) joue sur une ligne de volume ;
 * l'interface du jeu règle une ligne de 0 à 127, la colle la convertit en décibels (table du jeu
 * SND_g_a_xIntToDecibel) et applique l'atténuation des jingles.
 * EN: ---- Volume lines (buses) ----
 * Each type of sound object in the game (effects, voices, music, ambience, menu) plays on a volume line;
 * the game UI sets a line from 0 to 127, the glue converts it to decibels (game table
 * SND_g_a_xIntToDecibel) and applies jingle attenuation. */
void R3SND_SetBusVolume(int32_t lBus, float xDecibel);

/* ---- Voix ---- | EN: ---- Voices ---- */
typedef uint32_t R3SND_Voice;       /* 0 : aucune | EN: 0: none */
typedef struct R3SND_Vec3 {
    float xX, xY, xZ;
} R3SND_Vec3;
typedef struct R3SND_Voice3D {
    R3SND_Vec3 stPosition;
    R3SND_Vec3 stVelocity;
    float xRollOffStart;            /* distance de début d'atténuation (saturation)
                                     * EN: distance where attenuation starts (saturation) */
    float xRollOffEnd;              /* distance de silence | EN: silence distance */
    uint8_t bAudible;               /* faux : objet hors de portée du micro (secteurs sans interaction sonore)
                                     * EN: false: object out of the microphone's reach (sectors with no sound
                                     * interaction) */
    uint8_t ucReverb;
    float xRollOffMinGain;          /* gain (linéaire) au-delà de xRollOffEnd : plancher de l'atténuation de l'objet
                                       (int2dB(ucRollOffFlag) d'usnd ; 0 : silence, valeur par défaut)
                                       EN: (linear) gain beyond xRollOffEnd: floor of the object's attenuation
                                       (usnd's int2dB(ucRollOffFlag); 0: silence, default value) */
} R3SND_Voice3D;
/* Atténuation par la distance et panoramique : comme usnd (CWavResObj::f_vSet2DParams, 0x26cd30), le dorsal ne les
 * applique qu'aux sons dont la ressource (CPCWavResData) porte le drapeau 8 (volume) ou 0x10 (panoramique). Les
 * répliques de cinématique sans drapeau 8 (VD_IN17_Murf…, 0x16) s'entendent donc à plein volume à toute distance.
 * EN: Distance attenuation and panning: like usnd (CWavResObj::f_vSet2DParams, 0x26cd30), the backend applies them
 * only to sounds whose resource (CPCWavResData) carries flag 8 (volume) or 0x10 (panning). Cinematic lines
 * without flag 8 (VD_IN17_Murf…, 0x16) are therefore heard at full volume at any distance. */
typedef struct R3SND_PlayDesc {
    uint32_t ulEventId;
    uint32_t ulResId;
    int32_t lBus;                   /* ligne de volume du type d'objet | EN: volume line of the object type */
    int32_t lPriority;              /* priorité de la requête (0 partout dans le jeu)
                                     * EN: request priority (0 everywhere in the game) */
    int32_t lSwitch;                /* valeur de commutateur (matériau sonore du sol…) pour les ressources à choix
                                     * EN: switch value (ground sound material…) for resources with choices */
    float xPitchCoef;               /* coefficient de vitesse de l'objet (1.0 : normal)
                                     * EN: object's speed coefficient (1.0: normal) */
    uint8_t b3D;                    /* son attaché à un objet (sinon : son « plat », musique, menu…)
                                     * EN: sound attached to an object (otherwise: "flat" sound, music, menu…) */
    R3SND_Voice3D st3D;             /* position initiale si b3D | EN: initial position if b3D */
} R3SND_PlayDesc;
R3SND_Voice R3SND_Play(const R3SND_PlayDesc *p_stDesc);   /* 0 si la voix n'a pas pu être créée
                                                           * EN: 0 if the voice could not be created */
void R3SND_StopVoice(R3SND_Voice hVoice);           /* = R3SND_StopVoiceMode(h, R3SND_STOP_IMMEDIATE) */
enum {
    R3SND_STOP_IMMEDIATE = 0,       /* fin tout de suite pour le jeu (le dorsal peut fondre en quelques ms)
                                     * EN: ends right away for the game (the backend may fade over a few ms) */
    R3SND_STOP_SOFT = 1             /* fin musicale : thème (OnStop, partie de sortie) ou fondu ; la voix reste « en
                                       cours » jusqu'à sa vraie fin
                                       EN: musical ending: theme (OnStop, outro part) or fade; the voice stays
                                       "playing"
                                       until its real end */
};
void R3SND_StopVoiceMode(R3SND_Voice hVoice, int32_t lMode);
void R3SND_StopAll(void);                             /* arrêt général (ReInit du thème, SND_fn_vKillAllObjectSound)
                                                       * EN: general stop (theme ReInit, SND_fn_vKillAllObjectSound) */
void R3SND_PauseVoice(R3SND_Voice hVoice, int bPause);
void R3SND_SetVoice3D(R3SND_Voice hVoice, const R3SND_Voice3D *p_st3D);

enum {
    R3SND_VOICE_ENDED = 0,          /* finie, arrêtée ou inconnue | EN: finished, stopped or unknown */
    R3SND_VOICE_PLAYING = 1,
    R3SND_VOICE_PAUSED = 2
};
int R3SND_VoiceState(R3SND_Voice hVoice);

/* ---- Auditeurs (micros du jeu) ---- | EN: ---- Listeners (game microphones) ---- */
typedef struct R3SND_Listener {
    R3SND_Vec3 stPosition, stVelocity, stFront, stUp;
} R3SND_Listener;
void R3SND_SetListenerCount(int32_t lCount);
void R3SND_SetListener(int32_t lIndex, const R3SND_Listener *p_stListener);
void R3SND_SetPan(int bPanOn);                        /* panoramique (CMicroManager::fs_vSetPanOn)
                                                       * EN: panning (CMicroManager::fs_vSetPanOn) */

/* ---- Image ----
 * Appelée une fois par image du jeu (SND_fn_vSynchroSound) et quand la colle doit appliquer tout de suite une pause
 * ou une reprise : le dorsal y fait avancer l'état de ses voix.
 * EN: ---- Frame ----
 * Called once per game frame (SND_fn_vSynchroSound) and when the glue must apply a pause or resume right
 * away: the backend advances the state of its voices there. */
void R3SND_Update(void);

/* Marqueurs rencontrés depuis l'appel précédent (si bWantsMarkers), dans l'ordre : rend 0 quand il n'y en a plus.
 * Repères des sons (docs/son_banques.md §3.3), rendus quand la position de lecture les passe :
 *   - MUSIC : repère d'une partie du thème audible (le gestionnaire de thème, drivers/themeprog, les reçoit par
 *     SetAllSyncMarkers et range l'étiquette dans sMarker) ; szLabel = étiquette (« 1 », « 2 », « Mback001 »…). La
 *     colle la range dans les emplacements du jeu comme CMusicMarkerNotifTarget::fv_vVarChanged ;
 *   - PHONEME : repère d'une lettre d'un son hors thème (dialogues : A à F) ; lValue = la lettre (lèvres) ;
 *   - OTHER : autre repère d'un son hors thème (« 1 » au début et « 2 » à la fin des dialogues) ; szLabel.
 *
 * EN: Markers encountered since the previous call (if bWantsMarkers), in order: returns 0 when there are no more.
 * Sound cue points (docs/son_banques.md §3.3), returned when the playback position passes them:
 *   - MUSIC: cue point of a part of the audible theme (the theme manager, drivers/themeprog, receives them through
 *     SetAllSyncMarkers and stores the label in sMarker); szLabel = label ("1", "2", "Mback001"…). The
 *     glue stores it in the game's slots like CMusicMarkerNotifTarget::fv_vVarChanged;
 *   - PHONEME: cue point of a letter of a non-theme sound (dialogue: A to F); lValue = the letter (lips);
 *   - OTHER: other cue point of a non-theme sound ("1" at the start and "2" at the end of dialogues); szLabel. */
enum {
    R3SND_MARKER_PHONEME = 0,       /* lèvres : lValue = caractère du phonème | EN: lips: lValue = phoneme character */
    R3SND_MARKER_MUSIC = 1,         /* musique : szLabel = étiquette du repère | EN: music: szLabel = cue point label */
    R3SND_MARKER_OTHER = 2          /* autre repère hors thème : szLabel | EN: other non-theme cue point: szLabel */
};
#define R3SND_C_lMarkerLabel 32
typedef struct R3SND_Marker {
    int32_t lKind;
    R3SND_Voice hVoice;
    int32_t lValue;
    char szLabel[R3SND_C_lMarkerLabel];  /* terminée par 0 | EN: 0-terminated */
} R3SND_Marker;
int R3SND_PollMarker(R3SND_Marker *p_stMarker);

/* ---- Flux PCM (son des vidéos, port/video/) ----
 * Échantillons 16 bits signés entrelacés, à la fréquence et au nombre de voies donnés ; le dorsal les convertit et
 * les mélange au reste. R3SND_StreamQueued rend le nombre d'images (échantillons par voie) poussées et pas encore
 * jouées : l'appelant en tire l'horloge de la vidéo. Un dorsal sans sortie rend 0 à l'ouverture (l'appelant suit
 * alors l'horloge du système). Ajout compatible du 2026-12-11.
 *
 * EN: ---- PCM streams (video sound, port/video/) ----
 * Interleaved signed 16-bit samples, at the given rate and channel count; the backend converts them and
 * mixes them with the rest. R3SND_StreamQueued returns the number of frames (samples per channel) pushed and not
 * yet played: the caller derives the video clock from it. A backend without output returns 0 at open (the caller
 * then follows the system clock). Compatible addition of 2026-12-11. */
typedef uint32_t R3SND_Stream;      /* 0 : aucun | EN: 0: none */
R3SND_Stream R3SND_StreamOpen(uint32_t ulSampleRate, uint32_t ulChannels);
int R3SND_StreamPush(R3SND_Stream hStream, const int16_t *a_wSamples, uint32_t ulFrames);   /* 1 si accepté
                                                                                             * EN: 1 if accepted */
uint32_t R3SND_StreamQueued(R3SND_Stream hStream);
void R3SND_StreamSetVolume(R3SND_Stream hStream, float xDecibel);
void R3SND_StreamPause(R3SND_Stream hStream, int bPause);
void R3SND_StreamClose(R3SND_Stream hStream);

#endif
