/*
 * port/sound/sdl3/r3_sound_sdl3.c — dorsal de son SDL3 (étape 1) : banques du jeu, voix mixées en logiciel.
 *
 * Commun au Mac et à la PS Vita (SDL3 réduite au son, tools/native/build_sdl3_vita.sh ; pilote sceAudioOut, port BGM
 * à 44,1 kHz, flottants convertis en 16 bits par SDL). Fichiers : couche système (R3SYS), pas le système de fichiers
 * de SDL.
 * Données et décodage : port/sound/common/ (r3snd_bank, r3snd_dec, r3snd_res ; C standard). Seul ce fichier appelle
 * SDL. Sortie : flux SDL_AudioStream d'un périphérique (SDL_OpenAudioDeviceStream), flottants 32 bits stéréo à
 * 44,1 kHz, rempli par un rappel dans le fil audio de SDL.
 *
 * Mixeur :
 *   - une voix = un décodeur en flux (PCM ou Ubi ADPCM) sur les octets compressés gardés en mémoire (cache compté
 *     de r3snd_bank, lu dans le fil du jeu au départ de la voix) ;
 *   - rééchantillonnage linéaire vers 44,1 kHz (11 025, 22 050 ou 44 100 Hz dans les données) avec le facteur de
 *     lecture (aléa de l'événement × coefficient de l'objet) ; aux positions entières, l'échantillon source est
 *     rendu tel quel ;
 *   - gain = son (dB) × bus (dB, R3SND_SetBusVolume) × 3D (atténuation linéaire entre les distances de
 *     l'objet, balance d'après la direction vue de l'auditeur le plus proche, coupée par R3SND_SetPan(0)) ;
 *     changements de gain lissés sur un bloc ; arrêt immédiat fondu en 256 échantillons (5,8 ms), arrêt doux en
 *     0,5 s ;
 *   - boucles sans trou (le décodeur repart au début) ; repères des sons (phonèmes A–F, marqueurs musicaux)
 *     remontés par R3SND_PollMarker quand la lecture les passe.
 * Fils : un verrou SDL protège les voix, le bus et la file des repères ; aucune entrée-sortie ni allocation dans le
 * rappel audio. Les données d'une voix finie sont rendues au cache dans R3SND_Update (fil du jeu).
 *
 * Thèmes musicaux (programmes de la machine virtuelle d'usnd, docs/son_banques.md §4.3) : le gestionnaire
 * GetNextPart du thème est exécuté par port/sound/common/r3snd_theme ; la voix du thème joue ses parties l'une après
 * l'autre, sans trou (DoTransition du gestionnaire de thème) : le fil du jeu prépare la partie suivante
 * (R3SND_Update) et le mixeur la prend à la fin de la partie en cours. Gestionnaire de thème (drivers/themeprog,
 * SetNewTheme / OnTimer / OnEndPart / OnStop) : un seul thème audible. Un thème demandé pendant qu'un autre joue
 * attend ; selon le type de transition de la partie en cours (GetNextPart), l'ancien thème est fondu (minuterie de
 * 100 ms, GetFadeLength pas, volume baissé de (5/n · pas)² dB, puis arrêt et départ du nouveau) ou s'arrête à la fin
 * de sa partie, le nouveau prenant la suite sans trou. Arrêter l'un des deux arrête le thème audible (OnStop). Volume
 * du thème : GetThemeVolume. Marqueurs : les repères des parties du thème audible (fondu compris) sont rendus au jeu
 * comme sMarker (R3SND_MARKER_MUSIC, étiquette), quand la lecture les passe ; un thème en attente n'en rend aucun
 * avant son départ. Partie de sortie (GetOutroPart, 8 thèmes sur 803) : à l'arrêt du thème audible, la partie en
 * cours va à son terme puis la sortie suit sans trou (OnOutro) ; fini pour le jeu dès l'arrêt ; un thème demandé
 * pendant la sortie attend sa fin (OnEndOutro).
 * Programme illisible par la VM : première partie en boucle.
 *
 * EN: port/sound/sdl3/r3_sound_sdl3.c — SDL3 sound backend (step 1): game banks, voices mixed in software.
 *
 * Common to Mac and PS Vita (SDL3 reduced to sound, tools/native/build_sdl3_vita.sh; sceAudioOut driver, BGM port
 * at 44.1 kHz, floats converted to 16-bit by SDL). Files: system layer (R3SYS), not SDL's
 * file system.
 * Data and decoding: port/sound/common/ (r3snd_bank, r3snd_dec, r3snd_res; standard C). Only this file calls
 * SDL. Output: SDL_AudioStream of a device (SDL_OpenAudioDeviceStream), 32-bit stereo floats at
 * 44.1 kHz, filled by a callback in SDL's audio thread.
 *
 * Mixer:
 *   - a voice = a streaming decoder (PCM or Ubi ADPCM) over the compressed bytes kept in memory (refcounted
 *     cache of r3snd_bank, read in the game thread when the voice starts);
 *   - linear resampling to 44.1 kHz (11 025, 22 050 or 44 100 Hz in the data) with the playback factor
 *     (event randomness × object coefficient); at integer positions, the source sample is
 *     output as is;
 *   - gain = sound (dB) × bus (dB, R3SND_SetBusVolume) × 3D (linear attenuation between the object's
 *     distances, balance from the direction seen by the nearest listener, disabled by R3SND_SetPan(0));
 *     gain changes smoothed over one block; immediate stop faded over 256 samples (5.8 ms), soft stop over
 *     0.5 s;
 *   - gapless loops (the decoder restarts from the beginning); sound cue points (phonemes A–F, music markers)
 *     reported through R3SND_PollMarker when playback passes them.
 * Threads: an SDL lock protects the voices, the buses and the cue point queue; no I/O or allocation in the
 * audio callback. The data of a finished voice is returned to the cache in R3SND_Update (game thread).
 *
 * Music themes (programs of usnd's virtual machine, docs/son_banques.md §4.3): the theme's GetNextPart
 * handler is executed by port/sound/common/r3snd_theme; the theme voice plays its parts one after
 * another, without a gap (the theme manager's DoTransition): the game thread prepares the next part
 * (R3SND_Update) and the mixer takes it at the end of the current part. Theme manager (drivers/themeprog,
 * SetNewTheme / OnTimer / OnEndPart / OnStop): only one audible theme. A theme requested while another is playing
 * waits; depending on the transition type of the current part (GetNextPart), the old theme is faded (100 ms
 * timer, GetFadeLength steps, volume lowered by (5/n · step)² dB, then stop and start of the new one) or stops at
 * the end of its part, the new one following without a gap. Stopping either of them stops the audible theme
 * (OnStop). Theme volume: GetThemeVolume. Markers: the cue points of the parts of the audible theme (including
 * during a fade) are returned to the game as sMarker (R3SND_MARKER_MUSIC, label), when playback passes them; a
 * waiting theme returns none before it starts. Outro part (GetOutroPart, 8 themes out of 803): when the audible
 * theme is stopped, the current part runs to its end then the outro follows without a gap (OnOutro); finished for
 * the game as soon as it is stopped; a theme requested during the outro waits for its end (OnEndOutro).
 * Program unreadable by the VM: first part looped.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <SDL3/SDL.h>

#include "../r3_sound.h"
#include "../../r3_path.h"
#include "../../sys/r3_sys.h"
#include "../../r3_prof.h"
#include "../common/r3snd_bank.h"
#include "../common/r3snd_dec.h"
#include "../common/r3snd_res.h"
#include "../common/r3snd_theme.h"
#include "r3_sound_sdl3.h"

/* R3_SOUND_STATS lu une fois (consulté à chaque départ de voix)
 * EN: R3_SOUND_STATS read once (consulted at every voice start) */
static int r3s3_bStats(void)
{
    static int iOn = -1;
    if (iOn < 0)
        iOn = getenv("R3_SOUND_STATS") != NULL;
    return iOn;
}

#define R3S3_C_lNbVoices 128
#define R3S3_C_lNbBuses 32
#define R3S3_C_lSrcChunk 256                 /* images source décodées d'un coup | EN: source frames decoded at once */
#define R3S3_C_lMixBlock 512                 /* images de sortie par passe du mixeur
                                              * EN: output frames per mixer pass */
#define R3S3_C_lNbListeners 8
#define R3S3_C_lMarkerQueue 256
#define R3S3_C_lStopFade 256                 /* arrêt immédiat : fondu de 256 images
                                              * EN: immediate stop: 256-frame fade */
#define R3S3_C_xSoftFadeSec 0.5f             /* arrêt doux | EN: soft stop */
#define R3S3_C_ulPath 1024

/* partie de thème préparée par le fil du jeu, prise par le mixeur
 * EN: theme part prepared by the game thread, taken by the mixer */
typedef struct r3s3_tdstPart {
    uint8_t bReady;
    uint8_t bLoop;
    uint32_t ulChannels;
    const uint8_t *p_ucData;                 /* référence du cache | EN: cache reference */
    R3SD_Decoder stDec;
    double dStep;
    float xGain;
    R3SB_Marker *a_stMarkers;
    uint32_t ulNbMarkers;
    int32_t lTransition;                     /* GetNextPart : 0 fondu, 1 fin de partie
                                              * EN: GetNextPart: 0 fade, 1 end of part */
} r3s3_tdstPart;

typedef struct r3s3_tdstVoice {
    uint32_t ulGeneration;
    uint8_t ucState;                         /* vu par le jeu : R3SND_VOICE_… | EN: seen by the game: R3SND_VOICE_… */
    uint8_t bMixing;                         /* le mixeur la lit encore (fondu d'arrêt compris)
                                              * EN: the mixer is still reading it (including the stop fade) */
    uint8_t bSilent;                         /* tirage « rien » : finie à la mise à jour suivante
                                              * EN: "nothing" draw: finished at the next update */
    uint8_t bLoop;
    uint8_t bSoftStop;                       /* arrêt doux : « en cours » jusqu'à la fin du fondu
                                              * EN: soft stop: "playing" until the end of the fade */
    uint32_t ulChannels;
    int32_t lBus;
    const uint8_t *p_ucData;                 /* référence du cache (rendue par le fil du jeu)
                                              * EN: cache reference (released by the game thread) */
    R3SD_Decoder stDec;
    double dStep, dFrac;
    int16_t a_wA[2], a_wB[2];                /* images source n (A) et n+1 (B) | EN: source frames n (A) and n+1 (B) */
    uint32_t ulA, ulB;                       /* leurs indices dans la passe courante
                                              * EN: their indices in the current pass */
    uint8_t bBValid;
    int16_t a_wSrc[R3S3_C_lSrcChunk * 2];
    uint32_t ulSrcLen, ulSrcPos;
    float xGain;                             /* son, linéaire | EN: sound, linear */
    float xPanL, xPanR;                      /* 3D et balance (fil du jeu) | EN: 3D and balance (game thread) */
    float xCurL, xCurR;                      /* gains appliqués (lissage) | EN: applied gains (smoothing) */
    float xFade, xFadeStep;                  /* arrêt | EN: stop */
    uint8_t b3D;
    uint8_t ucResFlags;                      /* drapeaux du son choisi (R3SB_WAVRES_3D… : volume, panoramique)
                                              * EN: flags of the chosen sound (R3SB_WAVRES_3D…: volume, panning) */
    R3SND_Voice3D st3D;
    R3SB_Marker *a_stMarkers;                /* copie (la banque peut être déchargée)
                                              * EN: copy (the bank may be unloaded) */
    uint32_t ulNbMarkers, ulNextMarker;
    uint32_t ulEventId;
    /* thème | EN: theme */
    uint8_t bTheme;                          /* parties enchaînées | EN: chained parts */
    uint8_t bThemeEnd;                       /* plus de partie (fin du programme ou VM en échec)
                                              * EN: no more parts (end of program or VM failure) */
    int32_t lSwitch;
    float xPitchCoef;
    R3ST_Theme stTheme;                      /* fil du jeu seulement | EN: game thread only */
    r3s3_tdstPart stNext;
    const uint8_t *p_ucOldData;              /* partie finie : rendue au cache par le fil du jeu
                                              * EN: finished part: returned to the cache by the game thread */
    R3SB_Marker *a_stOldMarkers;
    uint32_t ulParts;
    /* gestionnaire de thème | EN: theme manager */
    int32_t lTransition;                     /* transition de la partie en cours | EN: transition of the current part */
    uint8_t bThemeWait;                      /* thème demandé, en attente du départ de l'ancien (préparé, muet)
                                              * EN: requested theme, waiting for the old one to leave (prepared,
                                              * muted) */
    uint8_t bThemeFading;                    /* fondu vers le thème en attente | EN: fade toward the waiting theme */
    uint8_t bHandoverAtEnd;                  /* le thème en attente part à la fin de la partie en cours
                                              * EN: the waiting theme starts at the end of the current part */
    uint32_t ulFadeFrames;
    int32_t lFadeSteps;
    float xThemeGain;                        /* GetThemeVolume (linéaire) | EN: GetThemeVolume (linear) */
    float xMgrGain;                          /* gain du gestionnaire : volume du thème × fondu (1 hors thème)
                                              * EN: manager gain: theme volume × fade (1 for non-themes) */
} r3s3_tdstVoice;

static r3s3_tdstVoice r3s3_a_stVoices[R3S3_C_lNbVoices];
static uint32_t r3s3_ulNextSlot;
static float r3s3_a_xBus[R3S3_C_lNbBuses];
static R3SND_Listener r3s3_a_stListeners[R3S3_C_lNbListeners];
static int32_t r3s3_lNbListeners;
static uint8_t r3s3_bPanOn = 1, r3s3_b3DDirty;
static R3SND_Marker r3s3_a_stMarkers[R3S3_C_lMarkerQueue];
static uint32_t r3s3_ulMarkerHead, r3s3_ulMarkerTail;
static SDL_Mutex *r3s3_p_stMutex;
static SDL_AudioStream *r3s3_p_stStream;
static uint8_t r3s3_bOffline, r3s3_bInit, r3s3_bDriversTried, r3s3_bAudioSub;
static uint64_t r3s3_ullLastTicksNs;
static uint32_t r3s3_ulRate = 44100;
static R3SND_Caps r3s3_stCaps;
/* gestionnaire de thème : voix du thème audible et du thème en attente (indice, génération ; -1 : aucune)
 * EN: theme manager: voices of the audible theme and of the waiting theme (index, generation; -1: none) */
static int32_t r3s3_lThemeCur = -1, r3s3_lThemeNext = -1;
static uint8_t r3s3_bThemeEndedLog;          /* fin naturelle d'un thème sans successeur (fil audio → R3SND_Update)
                                              * EN: natural end of a theme with no successor (audio thread →
                                              * R3SND_Update) */
static uint32_t r3s3_ulThemeEndedId;
static uint32_t r3s3_ulThemeCurGen, r3s3_ulThemeNextGen;
static int32_t r3s3_lThemeOutro = -1;       /* thème arrêté qui finit sa partie puis joue sa sortie (GetOutroPart)
                                             * EN: stopped theme that finishes its part then plays its outro
                                             * (GetOutroPart) */
static uint32_t r3s3_ulThemeOutroGen;
static struct {
    uint64_t ullPlays, ullRefused, ullSilent, ullStops, ullFrames, ullMarkers, ullUnknown;
} r3s3_stStats;

/* Images mixées par prise du verrou (au plus R3S3_C_lMixBlock) : R3_SOUND_MIXBLOCK, réglage « blocN » du banc
 * EN: Frames mixed per lock acquisition (at most R3S3_C_lMixBlock): R3_SOUND_MIXBLOCK, test bench setting "blocN" */
static volatile int r3s3_lMixBlock = R3S3_C_lMixBlock;

static void r3s3_vSetMixBlock(int lFrames)
{
    r3s3_lMixBlock = lFrames < 32 ? 32 : lFrames > R3S3_C_lMixBlock ? R3S3_C_lMixBlock : lFrames;
}

/* Verrou du mixeur ; l'attente du fil du jeu (mixage en cours sur le fil audio) est mesurée par le profileur
 * EN: Mixer lock; the game thread's wait (mixing in progress on the audio thread) is measured by the profiler */
static void r3s3_vLock(void)
{
    if (r3s3_p_stMutex == NULL || SDL_TryLockMutex(r3s3_p_stMutex))
        return;
    R3PROF_Begin(R3PROF_SON_VERROU);
    SDL_LockMutex(r3s3_p_stMutex);
    R3PROF_End(R3PROF_SON_VERROU);
}

static void r3s3_vUnlock(void)
{
    if (r3s3_p_stMutex != NULL)
        SDL_UnlockMutex(r3s3_p_stMutex);
}

static float r3s3_xDbToLin(float xDb)
{
    return xDb <= -99.0f ? 0.0f : powf(10.0f, xDb / 20.0f);
}

/* ============================================================================================================
 * Chemins sans casse (résolveur de r3snd_bank) : couche système (R3SYS), composant par composant
 * ============================================================================================================
 * EN: ============================================================================================================
 * Case-insensitive paths (r3snd_bank resolver): system layer (R3SYS), component by component
 * ============================================================================================================ */
static int r3s3_bComponent(char *szCur, size_t ulCur, const char *szComp)
{
    char szTry[R3S3_C_ulPath];
    R3SYS_Stat stStat;
    R3SYS_Dir *p_stDir;
    const char *szName;
    int bIsDir, bFound = 0;

    snprintf(szTry, sizeof szTry, "%s/%s", szCur, szComp);
    R3SYS_PathStat(szTry, &stStat);
    if (stStat.bExists) {
        snprintf(szCur, ulCur, "%s", szTry);
        return 1;
    }
    if ((p_stDir = R3SYS_DirOpen(szCur)) == NULL)
        return 0;
    while (!bFound && (szName = R3SYS_DirNext(p_stDir, &bIsDir)) != NULL) {
        if (strcasecmp(szName, szComp) == 0) {
            snprintf(szTry, sizeof szTry, "%s/%s", szCur, szName);
            bFound = 1;
        }
    }
    R3SYS_DirClose(p_stDir);
    if (bFound)
        snprintf(szCur, ulCur, "%s", szTry);
    return bFound;
}

static int r3s3_bResolve(const char *szDir, const char *szRel, char *szOut, size_t ulOut)
{
    char szCur[R3S3_C_ulPath];
    const char *p = szRel;
    size_t ulLen;
    R3SYS_Stat stStat;

    snprintf(szCur, sizeof szCur, "%s", szDir);
    ulLen = strlen(szCur);
    while (ulLen > 1 && (szCur[ulLen - 1] == '/' || szCur[ulLen - 1] == '\\'))
        szCur[--ulLen] = '\0';
    while (*p != '\0') {
        char szComp[256];
        size_t n = strcspn(p, "\\/");

        if (n > 0 && n < sizeof szComp) {
            memcpy(szComp, p, n);
            szComp[n] = '\0';
            if (strcmp(szComp, "..") == 0) {
                char *s = strrchr(szCur, '/');

                if (s != NULL && s != szCur)
                    *s = '\0';
            } else if (strcmp(szComp, ".") != 0 && !r3s3_bComponent(szCur, sizeof szCur, szComp))
                return 0;
        }
        p += n;
        if (*p != '\0')
            p++;
    }
    R3SYS_PathStat(szCur, &stStat);
    if (!stStat.bExists || stStat.bIsDir)
        return 0;
    snprintf(szOut, ulOut, "%s", szCur);
    return 1;
}

/* ============================================================================================================
 * Mixeur (verrou pris)
 * ============================================================================================================
 * EN: ============================================================================================================
 * Mixer (lock held)
 * ============================================================================================================ */
static void r3s3_vPushMarker(r3s3_tdstVoice *v, const R3SB_Marker *m)
{
    R3SND_Marker *e;
    uint32_t ulNext = (r3s3_ulMarkerHead + 1u) % R3S3_C_lMarkerQueue;
    const char *s = m->szLabel;
    int bPhoneme = s[0] != '\0' && s[1] == '\0' && ((s[0] >= 'A' && s[0] <= 'Z') || (s[0] >= 'a' && s[0] <= 'z'));
    size_t n = strlen(s);

    if (ulNext == r3s3_ulMarkerTail)
        return;                              /* file pleine : repère perdu | EN: queue full: cue point lost */
    e = &r3s3_a_stMarkers[r3s3_ulMarkerHead];
    memset(e, 0, sizeof *e);
    e->hVoice = (R3SND_Voice)((v->ulGeneration << 10) | (uint32_t)(v - r3s3_a_stVoices + 1));
    if (n >= sizeof e->szLabel)
        n = sizeof e->szLabel - 1u;
    memcpy(e->szLabel, s, n);
    /* thème : le gestionnaire (themeprog, SetAllSyncMarkers(hOnMarker)) range chaque repère de la partie jouée dans
     * sMarker, quelle que soit l'étiquette ; hors thème : phonèmes des dialogues (A à F), autres repères à part
     * EN: theme: the manager (themeprog, SetAllSyncMarkers(hOnMarker)) stores each cue point of the part played in
     * sMarker, whatever the label; non-theme: dialogue phonemes (A to F), other cue points apart */
    if (v->bTheme)
        e->lKind = R3SND_MARKER_MUSIC;
    else if (bPhoneme) {
        e->lKind = R3SND_MARKER_PHONEME;     /* dialogues : A à F (lèvres) | EN: dialogue: A to F (lips) */
        e->lValue = (int32_t)(unsigned char)s[0];
    } else
        e->lKind = R3SND_MARKER_OTHER;
    r3s3_ulMarkerHead = ulNext;
    r3s3_stStats.ullMarkers++;
}

static void r3s3_vCheckMarkers(r3s3_tdstVoice *v)
{
    while (v->ulNextMarker < v->ulNbMarkers && v->a_stMarkers[v->ulNextMarker].ulSample <= v->ulA)
        r3s3_vPushMarker(v, &v->a_stMarkers[v->ulNextMarker++]);
}

/* image source suivante → p_wOut ; fait boucler ; 0 à la fin. *p_bWrapped : repartie du début.
 * EN: next source frame → p_wOut; handles looping; 0 at the end. *p_bWrapped: restarted from the beginning. */
static int r3s3_bFetch(r3s3_tdstVoice *v, int16_t *p_wOut, int *p_bWrapped)
{
    uint32_t c;

    *p_bWrapped = 0;
    if (v->ulSrcPos >= v->ulSrcLen) {
        long n = R3SD_lRead(&v->stDec, v->a_wSrc, R3S3_C_lSrcChunk);

        if (n <= 0 && v->bLoop && v->stDec.lError == 0 && v->stDec.ulFramePos > 0) {
            R3SD_vRewind(&v->stDec);
            *p_bWrapped = 1;
            n = R3SD_lRead(&v->stDec, v->a_wSrc, R3S3_C_lSrcChunk);
        }
        /* thème : partie suivante enchaînée sans trou (l'ancienne est rendue au cache par le fil du jeu)
         * EN: theme: next part chained without a gap (the old one is returned to the cache by the game thread) */
        while (n <= 0 && v->bTheme && !v->bHandoverAtEnd && v->stNext.bReady && v->p_ucOldData == NULL
               && v->a_stOldMarkers == NULL) {
            v->p_ucOldData = v->p_ucData;
            v->a_stOldMarkers = v->a_stMarkers;
            v->p_ucData = v->stNext.p_ucData;
            v->stDec = v->stNext.stDec;
            v->ulChannels = v->stNext.ulChannels;
            v->dStep = v->stNext.dStep;
            v->xGain = v->stNext.xGain;
            v->bLoop = v->stNext.bLoop;
            v->a_stMarkers = v->stNext.a_stMarkers;
            v->ulNbMarkers = v->stNext.ulNbMarkers;
            v->ulNextMarker = 0;
            v->lTransition = v->stNext.lTransition;
            memset(&v->stNext, 0, sizeof v->stNext);
            v->ulParts++;
            *p_bWrapped = 1;
            n = R3SD_lRead(&v->stDec, v->a_wSrc, R3S3_C_lSrcChunk);
        }
        if (n <= 0 && v->bTheme && (!v->bThemeEnd || v->stNext.bReady) && !v->bHandoverAtEnd) {
            /* partie finie avant que le fil du jeu ait préparé la suivante (ou rendu l'ancienne) : le thème n'est pas
             * fini (OnEndPart demanderait la partie suivante), silence le temps d'une image du jeu. Sans cela, une
             * partie très courte (005b0131 de MIt_Con_01ExploInB, Intro_20 : 10 images) arrêtait la musique.
             * EN: part finished before the game thread had prepared the next one (or released the old one): the
             * theme is not
             * over (OnEndPart would request the next part), silence for one game frame. Without this, a very
             * short part (005b0131 of MIt_Con_01ExploInB, Intro_20: 10 frames) stopped the music. */
            for (c = 0; c < v->ulChannels; c++)
                p_wOut[c] = 0;
            v->ulSrcPos = v->ulSrcLen = 0;
            return 1;
        }
        if (n <= 0)
            return 0;
        v->ulSrcLen = (uint32_t)n;
        v->ulSrcPos = 0;
    }
    for (c = 0; c < v->ulChannels; c++)
        p_wOut[c] = v->a_wSrc[v->ulSrcPos * v->ulChannels + c];
    v->ulSrcPos++;
    return 1;
}

/* A ← B, B ← image suivante ; 0 si A dépasse la fin (voix finie)
 * EN: A ← B, B ← next frame; 0 if A goes past the end (voice finished) */
static int r3s3_bAdvance(r3s3_tdstVoice *v)
{
    int bWrapped;

    if (!v->bBValid)
        return 0;
    v->a_wA[0] = v->a_wB[0];
    v->a_wA[1] = v->a_wB[1];
    if (v->ulB < v->ulA)
        v->ulNextMarker = 0;                 /* boucle : repères relus | EN: loop: cue points read again */
    v->ulA = v->ulB;
    r3s3_vCheckMarkers(v);
    v->bBValid = (uint8_t)r3s3_bFetch(v, v->a_wB, &bWrapped);
    if (!v->bBValid) {
        v->a_wB[0] = v->a_wA[0];
        v->a_wB[1] = v->a_wA[1];
    } else
        v->ulB = bWrapped ? 0u : v->ulA + 1u;
    return 1;
}

static r3s3_tdstVoice *r3s3_p_stThemeVoice(int32_t lSlot, uint32_t ulGen)
{
    r3s3_tdstVoice *v;

    if (lSlot < 0 || lSlot >= R3S3_C_lNbVoices)
        return NULL;
    v = &r3s3_a_stVoices[lSlot];
    return (v->ulGeneration == ulGen && v->ucState != R3SND_VOICE_ENDED) ? v : NULL;
}

/* Le thème en attente devient le thème audible (OnEndFade, OnEndPart avec m_bThemeChanged)
 * EN: The waiting theme becomes the audible theme (OnEndFade, OnEndPart with m_bThemeChanged) */
static void r3s3_vThemeStartNext(void)
{
    r3s3_tdstVoice *n = r3s3_p_stThemeVoice(r3s3_lThemeNext, r3s3_ulThemeNextGen);

    r3s3_lThemeCur = -1;
    if (n != NULL && n->bThemeWait) {
        n->bThemeWait = 0;
        n->bMixing = 1;
        r3s3_lThemeCur = r3s3_lThemeNext;
        r3s3_ulThemeCurGen = r3s3_ulThemeNextGen;
        if (r3s3_bStats())
            fprintf(stderr, "[son sdl3] thème %08x : départ (relève)\n", n->ulEventId);
    }
    r3s3_lThemeNext = -1;
}

/* Thème en sortie (fini pour le jeu, encore mixé) | EN: Theme in its outro (finished for the game, still mixed) */
static r3s3_tdstVoice *r3s3_p_stOutroVoice(void)
{
    r3s3_tdstVoice *v;

    if (r3s3_lThemeOutro < 0)
        return NULL;
    v = &r3s3_a_stVoices[r3s3_lThemeOutro];
    return (v->ulGeneration == r3s3_ulThemeOutroGen && v->bMixing) ? v : NULL;
}

static void r3s3_vEndVoice(r3s3_tdstVoice *v)
{
    v->bMixing = 0;
    v->ucState = R3SND_VOICE_ENDED;
    if (r3s3_lThemeOutro == (int32_t)(v - r3s3_a_stVoices) && r3s3_ulThemeOutroGen == v->ulGeneration) {
        r3s3_lThemeOutro = -1;               /* OnEndOutro : un thème demandé pendant la sortie part maintenant
                                              * EN: OnEndOutro: a theme requested during the outro starts now */
        if (r3s3_lThemeCur < 0)
            r3s3_vThemeStartNext();
        return;
    }
    if (v->bTheme && r3s3_lThemeCur == (int32_t)(v - r3s3_a_stVoices) && r3s3_ulThemeCurGen == v->ulGeneration) {
        r3s3_bThemeEndedLog = (uint8_t)(r3s3_p_stThemeVoice(r3s3_lThemeNext, r3s3_ulThemeNextGen) == NULL);
        r3s3_ulThemeEndedId = v->ulEventId;
        r3s3_vThemeStartNext();              /* fin de partie (ou du thème) : le thème en attente prend la suite
                                              * EN: end of part (or of theme): the waiting theme takes over */
    }
}

/* Minuterie du fondu entre thèmes (OnTimer, toutes les 100 ms) : au pas j (j ≥ 1), volume baissé de
 * (5/n · (j − 1))² dB ; au pas n + 1, l'ancien thème s'arrête et le nouveau part (OnEndFade).
 * EN: Timer of the fade between themes (OnTimer, every 100 ms): at step j (j ≥ 1), volume lowered by
 * (5/n · (j − 1))² dB; at step n + 1, the old theme stops and the new one starts (OnEndFade). */
static void r3s3_vThemeTick(int n)
{
    r3s3_tdstVoice *c = r3s3_p_stThemeVoice(r3s3_lThemeCur, r3s3_ulThemeCurGen);
    uint32_t ulTick = r3s3_ulRate / 10u, j;

    if (c == NULL || !c->bThemeFading || c->ucState == R3SND_VOICE_PAUSED || ulTick == 0)
        return;
    c->ulFadeFrames += (uint32_t)n;
    j = c->ulFadeFrames / ulTick;
    if ((int32_t)j >= c->lFadeSteps + 1) {
        c->bThemeFading = 0;
        c->ucState = R3SND_VOICE_ENDED;      /* m_oCurrentPart.Stop() : quelques ms de fondu
                                              * EN: m_oCurrentPart.Stop(): a few ms of fade */
        c->xFadeStep = 1.0f / (float)R3S3_C_lStopFade;
        r3s3_vThemeStartNext();
    } else {
        float xStep = j >= 1u ? 5.0f / (float)c->lFadeSteps * (float)(j - 1u) : 0.0f;

        c->xMgrGain = c->xThemeGain * r3s3_xDbToLin(-xStep * xStep);
    }
}

static void r3s3_vMixVoice(r3s3_tdstVoice *v, float *p_xOut, int n)
{
    float xBus = (v->lBus >= 0 && v->lBus < R3S3_C_lNbBuses) ? r3s3_a_xBus[v->lBus] : 1.0f;
    float xTL = v->xGain * v->xMgrGain * xBus * v->xPanL, xTR = v->xGain * v->xMgrGain * xBus * v->xPanR;
    float xDL = (xTL - v->xCurL) / (float)n, xDR = (xTR - v->xCurR) / (float)n;
    int i;

    for (i = 0; i < n; i++) {
        float xFrac = (float)v->dFrac, xL, xR, xGL, xGR;

        if (v->ulChannels == 1) {
            xL = xR = ((float)v->a_wA[0] + ((float)v->a_wB[0] - (float)v->a_wA[0]) * xFrac) * (1.0f / 32768.0f);
        } else {
            xL = ((float)v->a_wA[0] + ((float)v->a_wB[0] - (float)v->a_wA[0]) * xFrac) * (1.0f / 32768.0f);
            xR = ((float)v->a_wA[1] + ((float)v->a_wB[1] - (float)v->a_wA[1]) * xFrac) * (1.0f / 32768.0f);
        }
        v->xCurL += xDL;
        v->xCurR += xDR;
        xGL = (i == n - 1 ? xTL : v->xCurL) * v->xFade;
        xGR = (i == n - 1 ? xTR : v->xCurR) * v->xFade;
        p_xOut[2 * i] += xL * xGL;
        p_xOut[2 * i + 1] += xR * xGR;
        if (v->xFadeStep > 0.0f) {
            v->xFade -= v->xFadeStep;
            if (v->xFade <= 0.0f) {
                r3s3_vEndVoice(v);
                return;
            }
        }
        v->dFrac += v->dStep;
        while (v->dFrac >= 1.0) {
            v->dFrac -= 1.0;
            if (!r3s3_bAdvance(v)) {
                /* fin naturelle : repères posés sur la fin du son (« 2 » des dialogues, à la dernière position)
                 * EN: natural end: cue points placed at the end of the sound ("2" of dialogues, at the last
                 * position) */
                while (v->ulNextMarker < v->ulNbMarkers && v->a_stMarkers[v->ulNextMarker].ulSample <= v->ulA + 1u)
                    r3s3_vPushMarker(v, &v->a_stMarkers[v->ulNextMarker++]);
                r3s3_vEndVoice(v);
                return;
            }
        }
    }
    v->xCurL = xTL;
    v->xCurR = xTR;
}

static void r3s3_vMix(float *p_xOut, int n)
{
    int i;

    memset(p_xOut, 0, (size_t)n * 2u * sizeof(float));
    r3s3_vThemeTick(n);
    for (i = 0; i < R3S3_C_lNbVoices; i++) {
        r3s3_tdstVoice *v = &r3s3_a_stVoices[i];

        if (v->bMixing && v->ucState != R3SND_VOICE_PAUSED)
            r3s3_vMixVoice(v, p_xOut, n);
    }
    r3s3_stStats.ullFrames += (uint64_t)n;
}

static void SDLCALL r3s3_vCallback(void *p_vUser, SDL_AudioStream *p_stStream, int iAdditional, int iTotal)
{
    float a_xBuf[R3S3_C_lMixBlock * 2];

    (void)p_vUser;
    (void)iTotal;
    while (iAdditional > 0) {
        int n = iAdditional / (int)(2 * sizeof(float));

        if (n <= 0)
            n = 1;
        if (n > r3s3_lMixBlock)
            n = r3s3_lMixBlock;
        r3s3_vLock();
        r3s3_vMix(a_xBuf, n);
        r3s3_vUnlock();
        SDL_PutAudioStreamData(p_stStream, a_xBuf, n * (int)(2 * sizeof(float)));
        iAdditional -= n * (int)(2 * sizeof(float));
    }
}

long R3SND_SDL3_lRender(float *p_xOut, long lFrames)
{
    long lDone = 0;

    if (!r3s3_bOffline)
        return 0;
    while (lDone < lFrames) {
        int n = (int)(lFrames - lDone > R3S3_C_lMixBlock ? R3S3_C_lMixBlock : lFrames - lDone);

        r3s3_vLock();
        r3s3_vMix(p_xOut + 2 * lDone, n);
        r3s3_vUnlock();
        lDone += n;
    }
    return lFrames;
}

int R3SND_SDL3_iActiveVoices(void)
{
    int i, n = 0;

    r3s3_vLock();
    for (i = 0; i < R3S3_C_lNbVoices; i++)
        n += r3s3_a_stVoices[i].bMixing;
    r3s3_vUnlock();
    return n;
}

static int r3s3_bTrace3D(void)
{
    static int iTrace = -1;

    if (iTrace < 0) {
        const char *sz = getenv("R3_SOUND_TRACE");

        iTrace = sz != NULL && sz[0] != '\0' && sz[0] != '0';
    }
    return iTrace;
}

/* ============================================================================================================
 * 3D (fil du jeu, verrou pris)
 * ============================================================================================================
 * EN: ============================================================================================================
 * 3D (game thread, lock held)
 * ============================================================================================================ */
static void r3s3_vCompute3D(r3s3_tdstVoice *v)
{
    const R3SND_Voice3D *s = &v->st3D;
    const R3SND_Listener *l = NULL;
    float xBest = 0.0f, dx, dy, dz, xDist, xAtt, xMin, xPan = 0.0f;
    int32_t i;

    v->xPanL = v->xPanR = 1.0f;
    if (!v->b3D)
        return;
    if (!s->bAudible) {
        v->xPanL = v->xPanR = 0.0f;
        return;
    }
    for (i = 0; i < r3s3_lNbListeners; i++) {
        const R3SND_Listener *c = &r3s3_a_stListeners[i];
        float d2;

        dx = s->stPosition.xX - c->stPosition.xX;
        dy = s->stPosition.xY - c->stPosition.xY;
        dz = s->stPosition.xZ - c->stPosition.xZ;
        d2 = dx * dx + dy * dy + dz * dz;
        if (l == NULL || d2 < xBest) {
            l = c;
            xBest = d2;
        }
    }
    if (l == NULL)
        return;                              /* aucun micro : son plat | EN: no microphone: flat sound */
    xDist = sqrtf(xBest);
    /* CRolloffParam::f_fGetVolumeFromDistance (0x235160) : plein volume jusqu'à la saturation, plancher
     * (int2dB du drapeau de l'objet) au-delà du fond, entre les deux linéaire dans l'échelle 0..127 du jeu
     * (SND_g_a_xIntToDecibel, à peu près linéaire en amplitude)
     * EN: CRolloffParam::f_fGetVolumeFromDistance (0x235160): full volume up to saturation, floor
     * (int2dB of the object's flag) beyond the far end, linear in between on the game's 0..127 scale
     * (SND_g_a_xIntToDecibel, roughly linear in amplitude) */
    xMin = s->xRollOffMinGain < 0.0f ? 0.0f : (s->xRollOffMinGain > 1.0f ? 1.0f : s->xRollOffMinGain);
    if (!(v->ucResFlags & R3SB_WAVRES_3DVOLUME))
        xAtt = 1.0f;                         /* son sans volume 3D (répliques VD_… 0x6 / 0x16)
                                              * EN: sound without 3D volume (VD_… lines 0x6 / 0x16) */
    else if (xDist <= s->xRollOffStart)
        xAtt = 1.0f;
    else if (xDist >= s->xRollOffEnd || s->xRollOffEnd <= s->xRollOffStart)
        xAtt = xMin;
    else
        xAtt = xMin + (1.0f - xMin) * (1.0f - (xDist - s->xRollOffStart) / (s->xRollOffEnd - s->xRollOffStart));
    if (r3s3_bPanOn && (v->ucResFlags & R3SB_WAVRES_3DPAN) && xDist > 1e-3f) {
        /* droite = avant × haut | EN: right = forward × up */
        float rx = l->stFront.xY * l->stUp.xZ - l->stFront.xZ * l->stUp.xY;
        float ry = l->stFront.xZ * l->stUp.xX - l->stFront.xX * l->stUp.xZ;
        float rz = l->stFront.xX * l->stUp.xY - l->stFront.xY * l->stUp.xX;
        float rn = sqrtf(rx * rx + ry * ry + rz * rz);

        if (rn > 1e-6f) {
            dx = s->stPosition.xX - l->stPosition.xX;
            dy = s->stPosition.xY - l->stPosition.xY;
            dz = s->stPosition.xZ - l->stPosition.xZ;
            xPan = (dx * rx + dy * ry + dz * rz) / (rn * xDist);
            xPan = xPan < -1.0f ? -1.0f : (xPan > 1.0f ? 1.0f : xPan);
        }
    }
    v->xPanL = xAtt * (xPan > 0.0f ? 1.0f - xPan : 1.0f);
    v->xPanR = xAtt * (xPan < 0.0f ? 1.0f + xPan : 1.0f);
}

/* ============================================================================================================
 * Interface r3_sound.h
 * ============================================================================================================
 * EN: ============================================================================================================
 * r3_sound.h interface
 * ============================================================================================================ */
static void r3s3_vClosePcmStreams(void);

/* Sortie du programme sans R3SND_Shutdown (fin du banc d'essai par exit, sortie de secours) : le fil audio de SDL
 * mixait encore pendant que le système démontait le processus (PS Vita, test12 : arrêt sur accès aux données dans
 * R3SD_lRead, appelé par r3s3_bFetch, à la fin du banc). Les flux sont fermés d'abord, ce qui arrête ce fil.
 * EN: Program exit without R3SND_Shutdown (test bench ending via exit, emergency exit): SDL's audio thread was still
 * mixing while the system tore down the process (PS Vita, test12: data access abort in
 * R3SD_lRead, called by r3s3_bFetch, at the end of the bench). Streams are closed first, which stops that thread. */
static void r3s3_vAtExit(void)
{
    if (!r3s3_bInit)
        return;
    r3s3_vClosePcmStreams();
    if (r3s3_p_stStream != NULL) {
        SDL_DestroyAudioStream(r3s3_p_stStream);
        r3s3_p_stStream = NULL;
    }
    if (r3s3_bAudioSub) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        r3s3_bAudioSub = 0;
    }
}

int R3SND_Init(const R3SND_InitParams *p_stParams)
{
    static int s_bAtExit;
    const char *s;
    int i;

    if (r3s3_bInit)
        return r3s3_p_stStream != NULL;
    r3s3_bInit = 1;
    if (!s_bAtExit) {
        s_bAtExit = 1;
        atexit(r3s3_vAtExit);
    }
    for (i = 0; i < R3S3_C_lNbBuses; i++)
        r3s3_a_xBus[i] = 1.0f;
    if (p_stParams != NULL && p_stParams->ulSampleRate >= 8000)
        r3s3_ulRate = p_stParams->ulSampleRate;
    R3SB_vSetResolver(r3s3_bResolve);
    s = getenv("R3_SOUND_LANG");
    R3SR_vSetLanguage(s != NULL ? s : "en");
    s = getenv("R3_SOUND_3D");               /* 3D par défaut ; R3_SOUND_3D=0 : sons plats
                                              * EN: 3D by default; R3_SOUND_3D=0: flat sounds */
    r3s3_stCaps.bWants3D = (uint8_t)(s == NULL || *s == '\0' || *s != '0');
    r3s3_stCaps.bWantsMarkers = 1;
    r3s3_p_stMutex = SDL_CreateMutex();
    {
        extern void (*R3PROF_p_fnSetSoundBlock)(int lFrames);   /* port/r3_prof.c : réglages du banc
                                                                 * EN: port/r3_prof.c: test bench settings */

        R3PROF_p_fnSetSoundBlock = r3s3_vSetMixBlock;
        s = getenv("R3_SOUND_MIXBLOCK");
        if (s != NULL && *s != '\0')
            r3s3_vSetMixBlock(atoi(s));
    }
    s = getenv("R3_SOUND_SDL3_OFFLINE");
    if (s != NULL && *s != '\0' && *s != '0') {
        r3s3_bOffline = 1;
        return 0;
    }
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        fprintf(stderr, "[son sdl3] audio indisponible : %s (mixage dans le vide)\n", SDL_GetError());
    } else {
        SDL_AudioSpec stSpec;

        r3s3_bAudioSub = 1;
        stSpec.format = SDL_AUDIO_F32;
        stSpec.channels = 2;
        stSpec.freq = (int)r3s3_ulRate;
        r3s3_p_stStream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &stSpec, r3s3_vCallback, NULL);
        if (r3s3_p_stStream == NULL)
            fprintf(stderr, "[son sdl3] périphérique non ouvert : %s (mixage dans le vide)\n", SDL_GetError());
        else
            SDL_ResumeAudioStreamDevice(r3s3_p_stStream);
    }
    r3s3_ullLastTicksNs = SDL_GetTicksNS();
    return r3s3_p_stStream != NULL;
}

static void r3s3_vReleaseVoiceData(void);

void R3SND_Shutdown(void)
{
    int i;

    if (!r3s3_bInit)
        return;
    r3s3_vClosePcmStreams();
    if (r3s3_p_stStream != NULL) {
        SDL_DestroyAudioStream(r3s3_p_stStream);
        r3s3_p_stStream = NULL;
    }
    if (r3s3_bAudioSub) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        r3s3_bAudioSub = 0;
    }
    for (i = 0; i < R3S3_C_lNbVoices; i++)
        r3s3_vEndVoice(&r3s3_a_stVoices[i]);
    r3s3_vReleaseVoiceData();
    R3SB_vUnloadAll();
    if (r3s3_bStats())
        fprintf(stderr, "[son sdl3] %llu voix jouées (%llu silencieuses), %llu refusées, %llu événements inconnus, "
                        "%llu arrêts, %llu images mixées, %llu repères\n",
                (unsigned long long)r3s3_stStats.ullPlays, (unsigned long long)r3s3_stStats.ullSilent,
                (unsigned long long)r3s3_stStats.ullRefused, (unsigned long long)r3s3_stStats.ullUnknown,
                (unsigned long long)r3s3_stStats.ullStops, (unsigned long long)r3s3_stStats.ullFrames,
                (unsigned long long)r3s3_stStats.ullMarkers);
    if (r3s3_p_stMutex != NULL) {
        SDL_DestroyMutex(r3s3_p_stMutex);
        r3s3_p_stMutex = NULL;
    }
    r3s3_bInit = 0;
    r3s3_bOffline = 0;
    r3s3_bDriversTried = 0;
}

void R3SND_GetCaps(R3SND_Caps *p_stCaps)
{
    *p_stCaps = r3s3_stCaps;
}

/* ---- Données ---- | EN: ---- Data ---- */
void R3SND_AddDataDirectory(const char *szGamePath)
{
    char szHost[R3S3_C_ulPath];

    if (szGamePath == NULL)
        return;
    if (!R3_bHostPath(szGamePath, szHost, sizeof szHost))
        snprintf(szHost, sizeof szHost, "%s", szGamePath);
    R3SB_vAddDirectory(szHost);
}

void R3SND_ClearDataDirectories(void)
{
    R3SB_vClearDirectories();
}

/* drivers\themeprog.hxc : <données>\..\..\..\drivers (voir r3_sound.h) ; groupe permanent « drivers »
 * EN: drivers\themeprog.hxc: <data>\..\..\..\drivers (see r3_sound.h); permanent group "drivers" */
static void r3s3_vLoadDrivers(void)
{
    static const char *const a_szRel[] = {"..\\..\\..\\drivers\\themeprog.hxc", "drivers\\themeprog.hxc"};
    char szDir[R3S3_C_ulPath], szPath[R3S3_C_ulPath];
    size_t k;

    r3s3_bDriversTried = 1;
    for (k = 0; k < sizeof a_szRel / sizeof a_szRel[0]; k++) {
        uint32_t i;

        for (i = 0; R3SB_bDirectory(i, szDir, sizeof szDir); i++) {
            if (R3SB_bResolve(szDir, a_szRel[k], szPath, sizeof szPath) && R3SB_lLoadBankFile(szPath) > 0) {
                R3SB_vFinishLoad("drivers");
                return;
            }
        }
    }
}

int R3SND_BeginDataLoad(const char *szProject)
{
    (void)szProject;
    if (!r3s3_bDriversTried)
        r3s3_vLoadDrivers();
    return 1;
}

int R3SND_LoadBank(const char *szBank)
{
    return R3SB_lLoadBank(szBank) > 0;
}

void R3SND_FinishLoad(const char *szBank)
{
    R3SB_vFinishLoad(szBank != NULL ? szBank : "");
}

int R3SND_UnloadBank(const char *szBank)
{
    return szBank != NULL && R3SB_bUnloadGroup(szBank);
}

void R3SND_EndDataLoad(void) {}

/* ---- Événements ---- | EN: ---- Events ---- */
int R3SND_GetEventInfo(uint32_t ulEventId, R3SND_EventInfo *p_stInfo)
{
    R3SR_EventDesc stDesc;

    if (!R3SR_bDescribeEvent(ulEventId, &stDesc))
        return 0;
    p_stInfo->lType = stDesc.lType;
    p_stInfo->xSemaphore = stDesc.xSemaphore;
    p_stInfo->ulResId = stDesc.ulResId;
    p_stInfo->bIsTheme = stDesc.bIsTheme;
    p_stInfo->bLoop = stDesc.bLoop;
    return 1;
}

void R3SND_SetLanguage(const char *szIsoCode)
{
    R3SR_vSetLanguage(szIsoCode);
}

void R3SND_SetBusVolume(int32_t lBus, float xDecibel)
{
    if (lBus < 0 || lBus >= R3S3_C_lNbBuses)
        return;
    r3s3_vLock();
    r3s3_a_xBus[lBus] = r3s3_xDbToLin(xDecibel);
    r3s3_vUnlock();
}

/* ---- Voix ---- | EN: ---- Voices ---- */
static r3s3_tdstVoice *r3s3_p_stFind(R3SND_Voice hVoice)
{
    uint32_t ulSlot = (hVoice & 0x3FFu) - 1u;
    r3s3_tdstVoice *v;

    if (hVoice == 0 || ulSlot >= R3S3_C_lNbVoices)
        return NULL;
    v = &r3s3_a_stVoices[ulSlot];
    if (v->ulGeneration != (hVoice >> 10))
        return NULL;
    return v;
}

/* Données des voix finies rendues au cache (fil du jeu)
 * EN: Data of finished voices returned to the cache (game thread) */
static void r3s3_vReleaseVoiceData(void)
{
    const uint8_t *a_p_ucFree[3 * R3S3_C_lNbVoices];
    R3SB_Marker *a_p_stMarkers[3 * R3S3_C_lNbVoices];
    int i, n = 0;

    r3s3_vLock();
    for (i = 0; i < R3S3_C_lNbVoices; i++) {
        r3s3_tdstVoice *v = &r3s3_a_stVoices[i];

        if (v->p_ucOldData != NULL || v->a_stOldMarkers != NULL) {   /* partie de thème finie
                                                                      * EN: finished theme part */
            a_p_ucFree[n] = v->p_ucOldData;
            a_p_stMarkers[n++] = v->a_stOldMarkers;
            v->p_ucOldData = NULL;
            v->a_stOldMarkers = NULL;
        }
        if (!v->bMixing && v->ucState == R3SND_VOICE_ENDED) {
            if (v->p_ucData != NULL || v->a_stMarkers != NULL) {
                a_p_ucFree[n] = v->p_ucData;
                a_p_stMarkers[n++] = v->a_stMarkers;
                v->p_ucData = NULL;
                v->a_stMarkers = NULL;
                v->ulNbMarkers = 0;
            }
            if (v->stNext.p_ucData != NULL || v->stNext.a_stMarkers != NULL) {
                a_p_ucFree[n] = v->stNext.p_ucData;
                a_p_stMarkers[n++] = v->stNext.a_stMarkers;
            }
            /* stNext (8 Ko avec le tampon du décodeur) n'est lu au-delà de ces champs que prêt : effacée une fois,
             * pas à chaque image pour chaque voix finie (1 Mo par image pour 128 voix, ~1 ms sur PS Vita)
             * EN: stNext (8 KB with the decoder buffer) is read beyond these fields only when ready: cleared once,
             * not every frame for every finished voice (1 MB per frame for 128 voices, ~1 ms on PS Vita) */
            if (v->stNext.bReady || v->stNext.p_ucData != NULL || v->stNext.a_stMarkers != NULL)
                memset(&v->stNext, 0, sizeof v->stNext);
            v->bTheme = 0;
        }
    }
    r3s3_vUnlock();
    for (i = 0; i < n; i++) {
        if (a_p_ucFree[i] != NULL)
            R3SB_vReleaseWave(a_p_ucFree[i]);
        free(a_p_stMarkers[i]);
    }
}

/* ---- Thèmes (fil du jeu) ---- | EN: ---- Themes (game thread) ---- */
static void r3s3_vFreePart(r3s3_tdstPart *p)
{
    if (p->p_ucData != NULL)
        R3SB_vReleaseWave(p->p_ucData);
    free(p->a_stMarkers);
    memset(p, 0, sizeof *p);
}

/* Données d'une partie prêtes pour le mixeur (sans verrou) ; 0 : silence ou format refusé
 * EN: Data of a part ready for the mixer (without lock); 0: silence or format refused */
static int r3s3_bPreparePart(const R3SR_Sound *s, float xPitchCoef, r3s3_tdstPart *p)
{
    const R3SB_WaveFile *w;
    uint32_t ulSize = 0;

    memset(p, 0, sizeof *p);
    if (s->p_stWave == NULL)
        return 0;
    w = &s->p_stWave->u.stWave;
    if (w->uwChannels < 1 || w->uwChannels > 2 || w->ulRate == 0)
        return 0;
    p->p_ucData = R3SB_p_ucAcquireWave(s->p_stWave, &ulSize);
    if (p->p_ucData == NULL || !R3SD_bOpen(&p->stDec, w->uwCodec, w->uwChannels, p->p_ucData, ulSize)) {
        r3s3_vFreePart(p);
        return 0;
    }
    if (w->ulNbMarkers > 0 && (p->a_stMarkers = malloc(w->ulNbMarkers * sizeof *p->a_stMarkers)) != NULL) {
        memcpy(p->a_stMarkers, w->a_stMarkers, w->ulNbMarkers * sizeof *p->a_stMarkers);
        p->ulNbMarkers = w->ulNbMarkers;
    }
    p->ulChannels = w->uwChannels;
    p->bLoop = s->bLoop;
    p->dStep = (double)w->ulRate * (double)(s->xPitch * (xPitchCoef > 0.0f ? xPitchCoef : 1.0f)) / (double)r3s3_ulRate;
    p->xGain = r3s3_xDbToLin(s->xGainDb);
    p->bReady = 1;
    return 1;
}

/* Partie suivante audible du thème (les tirages « rien » sont passés) ; 0 : fin du thème ou VM en échec.
 * *p_lTransition : type de transition rendu par GetNextPart avec cette partie.
 * EN: Next audible part of the theme ("nothing" draws are skipped); 0: end of theme or VM failure.
 * *p_lTransition: transition type returned by GetNextPart with this part. */
static int r3s3_bThemeSound(R3ST_Theme *t, int32_t lSwitch, R3SR_Sound *p_stSnd, int32_t *p_lTransition)
{
    int k;

    for (k = 0; k < 64; k++) {
        uint32_t ulRes;

        if (!R3ST_bNextPart(t, &ulRes, p_lTransition) || ulRes == 0)
            return 0;
        if (R3SR_bResolve(ulRes, lSwitch, 0.0f, p_stSnd) && p_stSnd->p_stWave != NULL)
            return 1;
    }
    return 0;
}

static int r3s3_bThemeNext(R3ST_Theme *t, int32_t lSwitch, float xPitchCoef, r3s3_tdstPart *p)
{
    R3SR_Sound stSnd;
    int32_t lTransition = 0;
    int k;

    for (k = 0; k < 64; k++) {
        if (!r3s3_bThemeSound(t, lSwitch, &stSnd, &lTransition))
            return 0;
        if (r3s3_bPreparePart(&stSnd, xPitchCoef, p)) {
            p->lTransition = lTransition;
            return 1;
        }
    }
    return 0;
}

/* Prépare la partie suivante des thèmes en cours (après r3s3_vReleaseVoiceData : la partie finie est rendue)
 * EN: Prepares the next part of the current themes (after r3s3_vReleaseVoiceData: the finished part is released) */
static void r3s3_vFeedThemes(void)
{
    int i;

    for (i = 0; i < R3S3_C_lNbVoices; i++) {
        r3s3_tdstVoice *v = &r3s3_a_stVoices[i];
        r3s3_tdstPart stPart;
        uint32_t ulGeneration;
        int bNeed, bGot;

        r3s3_vLock();
        bNeed = v->bTheme && !v->bThemeEnd && v->bMixing && !v->stNext.bReady && v->p_ucOldData == NULL
                && v->a_stOldMarkers == NULL;
        ulGeneration = v->ulGeneration;
        r3s3_vUnlock();
        if (!bNeed)
            continue;
        bGot = r3s3_bThemeNext(&v->stTheme, v->lSwitch, v->xPitchCoef, &stPart);   /* stTheme : fil du jeu
                                                                                    * EN: stTheme: game thread */
        r3s3_vLock();
        if (v->ulGeneration == ulGeneration && v->bMixing && v->bTheme) {
            if (bGot) {
                v->stNext = stPart;
                bGot = 0;
            } else
                v->bThemeEnd = 1;
        }
        r3s3_vUnlock();
        if (bGot)
            r3s3_vFreePart(&stPart);
        if (r3s3_bStats())
            fprintf(stderr, "[son sdl3] %.2f s : thème %08x, partie %u préparée%s\n", (double)SDL_GetTicks() / 1000.0,
                    v->ulEventId, v->stTheme.ulParts, v->bThemeEnd ? " (fin du thème)" : "");
    }
}

/* SetNewTheme (verrou pris) : v, nouveau thème prêt à jouer. Sans thème audible, il part ; sinon il attend : en
 * fondu (transition 0 de la partie en cours, sauf fondu déjà lancé), ou à la fin de la partie en cours (1). Un thème
 * qui attendait déjà est remplacé (fini pour le jeu : m_oNextTheme oublié).
 * EN: SetNewTheme (lock held): v, new theme ready to play. With no audible theme, it starts; otherwise it waits:
 * with
 * a fade (transition 0 of the current part, unless a fade is already running), or for the end of the current part
 * (1). A theme that was already waiting is replaced (finished for the game: m_oNextTheme forgotten). */
static void r3s3_vThemeSetNew(r3s3_tdstVoice *v)
{
    r3s3_tdstVoice *c = r3s3_p_stThemeVoice(r3s3_lThemeCur, r3s3_ulThemeCurGen);
    r3s3_tdstVoice *o = r3s3_p_stThemeVoice(r3s3_lThemeNext, r3s3_ulThemeNextGen);
    int32_t lSlot = (int32_t)(v - r3s3_a_stVoices);

    if ((c == NULL || !c->bMixing) && r3s3_p_stOutroVoice() != NULL) {
        /* sortie d'un thème arrêté en cours : le nouveau thème attend sa fin (OnEndOutro)
         * EN: outro of a stopped theme in progress: the new theme waits for its end (OnEndOutro) */
        if (o != NULL && o != v && o->bThemeWait)
            o->ucState = R3SND_VOICE_ENDED;
        r3s3_lThemeCur = -1;
        v->bMixing = 0;
        v->bThemeWait = 1;
        r3s3_lThemeNext = lSlot;
        r3s3_ulThemeNextGen = v->ulGeneration;
        return;
    }
    if (c == NULL || !c->bMixing) {
        r3s3_lThemeCur = lSlot;
        r3s3_ulThemeCurGen = v->ulGeneration;
        return;
    }
    if (o != NULL && o != v && o->bThemeWait)
        o->ucState = R3SND_VOICE_ENDED;      /* données rendues par r3s3_vReleaseVoiceData
                                              * EN: data released by r3s3_vReleaseVoiceData */
    v->bMixing = 0;
    v->bThemeWait = 1;
    r3s3_lThemeNext = lSlot;
    r3s3_ulThemeNextGen = v->ulGeneration;
    if (c->bThemeFading || c->bHandoverAtEnd)
        return;                              /* changement déjà en cours : seul le thème suivant change
                                              * EN: change already in progress: only the next theme changes */
    if (c->lTransition == 0) {
        c->bThemeFading = 1;
        c->ulFadeFrames = 0;
    } else
        c->bHandoverAtEnd = 1;
    if (r3s3_bStats())
        fprintf(stderr, "[son sdl3] thème %08x en attente (%s du thème %08x)\n", v->ulEventId,
                c->lTransition == 0 ? "fondu" : "fin de partie", c->ulEventId);
}

R3SND_Voice R3SND_Play(const R3SND_PlayDesc *p_stDesc)
{
    const R3SB_Object *p_stEvent = R3SB_p_stFind(1, p_stDesc->ulEventId);
    float xRandom = (p_stEvent != NULL && p_stEvent->lClass == R3SB_CLS_EVENT && p_stEvent->u.stEvent.ulType != 1)
                        ? p_stEvent->u.stEvent.xRandom : 0.0f;
    const R3SB_WaveFile *w = NULL;
    const uint8_t *p_ucData = NULL;
    uint32_t ulSize = 0, i, ulSlot = 0;
    R3SB_Marker *a_stMarkers = NULL;
    R3SR_Sound stSnd;
    r3s3_tdstVoice *v = NULL;
    float xPitch;
    static R3ST_Theme stTheme;               /* fil du jeu | EN: game thread */
    r3s3_tdstPart stNext;
    int bTheme = 0;
    int32_t lTransition = 0, lFadeSteps = 10;
    float xThemeGain = 1.0f;

    memset(&stNext, 0, sizeof stNext);
    if (!R3SR_bResolve(p_stDesc->ulResId, p_stDesc->lSwitch, xRandom, &stSnd)) {
        r3s3_stStats.ullUnknown++;
        return 0;
    }
    r3s3_vReleaseVoiceData();
    /* thème : première partie rendue par le programme, la suivante préparée tout de suite
     * EN: theme: first part returned by the program, the next one prepared right away */
    if (stSnd.bTheme && stSnd.p_stProgram != NULL && R3ST_bOpen(&stTheme, stSnd.p_stProgram)) {
        R3SR_Sound stPart;

        if (r3s3_bThemeSound(&stTheme, p_stDesc->lSwitch, &stPart, &lTransition)) {
            stPart.xPitch = stSnd.xPitch;
            stSnd = stPart;
            bTheme = 1;
            lFadeSteps = R3ST_lFadeLength(&stTheme);
            xThemeGain = r3s3_xDbToLin(R3ST_xThemeVolume(&stTheme));
            if (!stSnd.bLoop)
                r3s3_bThemeNext(&stTheme, p_stDesc->lSwitch, p_stDesc->xPitchCoef, &stNext);
        }
        if (r3s3_bStats())
            fprintf(stderr, "[son sdl3] thème %08x : %s\n", p_stDesc->ulEventId,
                    bTheme ? "parties enchaînées par le programme" : "programme sans partie (silence)");
        if (!bTheme)
            stSnd.p_stWave = NULL;
    }
    if (stSnd.p_stWave != NULL) {
        w = &stSnd.p_stWave->u.stWave;
        p_ucData = R3SB_p_ucAcquireWave(stSnd.p_stWave, &ulSize);
        if (p_ucData == NULL || w->uwChannels < 1 || w->uwChannels > 2 || w->ulRate == 0) {
            if (p_ucData != NULL)
                R3SB_vReleaseWave(p_ucData);
            p_ucData = NULL;
            w = NULL;                        /* illisible : voix silencieuse | EN: unreadable: silent voice */
        } else if (w->ulNbMarkers > 0 && (a_stMarkers = malloc(w->ulNbMarkers * sizeof *a_stMarkers)) != NULL)
            memcpy(a_stMarkers, w->a_stMarkers, w->ulNbMarkers * sizeof *a_stMarkers);
    }
    r3s3_vLock();
    for (i = 0; i < R3S3_C_lNbVoices; i++) {
        ulSlot = (r3s3_ulNextSlot + i) % R3S3_C_lNbVoices;
        if (r3s3_a_stVoices[ulSlot].ucState == R3SND_VOICE_ENDED && !r3s3_a_stVoices[ulSlot].bMixing
            && r3s3_a_stVoices[ulSlot].p_ucData == NULL && r3s3_a_stVoices[ulSlot].p_ucOldData == NULL
            && r3s3_a_stVoices[ulSlot].stNext.p_ucData == NULL) {
            v = &r3s3_a_stVoices[ulSlot];
            break;
        }
    }
    if (v == NULL) {
        r3s3_vUnlock();
        r3s3_stStats.ullRefused++;
        if (p_ucData != NULL)
            R3SB_vReleaseWave(p_ucData);
        free(a_stMarkers);
        r3s3_vFreePart(&stNext);
        return 0;
    }
    {
        uint32_t ulGeneration = (v->ulGeneration + 1u) & 0x3FFFFFu;

        memset(v, 0, sizeof *v);
        v->ulGeneration = ulGeneration ? ulGeneration : 1u;
    }
    r3s3_ulNextSlot = ulSlot + 1u;
    v->ulEventId = p_stDesc->ulEventId;
    v->lBus = p_stDesc->lBus;
    v->b3D = p_stDesc->b3D;
    v->ucResFlags = stSnd.p_stWavRes != NULL && stSnd.p_stWavRes->lClass == R3SB_CLS_WAVRES
                        ? stSnd.p_stWavRes->u.stWavRes.ucFlags
                        : (uint8_t)(R3SB_WAVRES_3DVOLUME | R3SB_WAVRES_3DPAN);
    v->st3D = p_stDesc->st3D;
    v->ucState = R3SND_VOICE_PLAYING;
    v->xFade = 1.0f;
    v->xMgrGain = 1.0f;
    v->xThemeGain = 1.0f;
    r3s3_stStats.ullPlays++;
    if (w == NULL || !R3SD_bOpen(&v->stDec, w->uwCodec, w->uwChannels, p_ucData, ulSize)) {
        v->bSilent = 1;                      /* tirage « rien », ressource vide ou format refusé
                                              * EN: "nothing" draw, empty resource or format refused */
        r3s3_stStats.ullSilent++;
        v->p_ucData = p_ucData;
        v->a_stMarkers = a_stMarkers;
        v->stNext = stNext;                  /* rendue avec la voix | EN: released with the voice */
        r3s3_vUnlock();
        return (v->ulGeneration << 10) | (ulSlot + 1u);
    }
    v->p_ucData = p_ucData;
    v->a_stMarkers = a_stMarkers;
    v->ulNbMarkers = a_stMarkers != NULL ? w->ulNbMarkers : 0;
    v->ulChannels = w->uwChannels;
    v->bLoop = stSnd.bLoop;
    xPitch = stSnd.xPitch * (p_stDesc->xPitchCoef > 0.0f ? p_stDesc->xPitchCoef : 1.0f);
    v->dStep = (double)w->ulRate * (double)xPitch / (double)r3s3_ulRate;
    v->xGain = r3s3_xDbToLin(stSnd.xGainDb);
    r3s3_vCompute3D(v);
    if (v->b3D && r3s3_bTrace3D()) {
        /* R3_SOUND_TRACE=1 : gains 3D au départ de chaque son positionné
         * EN: R3_SOUND_TRACE=1: 3D gains at the start of each positioned sound */
        const R3SND_Voice3D *s3 = &v->st3D;
        float xNear = -1.0f;
        R3SND_Vec3 stMic = {0.0f, 0.0f, 0.0f};

        for (i = 0; i < (uint32_t)r3s3_lNbListeners; i++) {
            const R3SND_Listener *c = &r3s3_a_stListeners[i];
            float dx = s3->stPosition.xX - c->stPosition.xX, dy = s3->stPosition.xY - c->stPosition.xY;
            float dz = s3->stPosition.xZ - c->stPosition.xZ, d = sqrtf(dx * dx + dy * dy + dz * dz);

            if (xNear < 0.0f || d < xNear) {
                xNear = d;
                stMic = c->stPosition;
            }
        }
        printf("[son sdl3] 3D évt %08x drapeaux %#x audible %d micros %d distance %.1f atténuation %.1f..%.1f "
               "plancher %.2f -> gains %.2f %.2f (objet %.1f %.1f %.1f, micro %.1f %.1f %.1f)\n", v->ulEventId,
               v->ucResFlags, s3->bAudible, (int)r3s3_lNbListeners, xNear, s3->xRollOffStart, s3->xRollOffEnd,
               s3->xRollOffMinGain, v->xPanL, v->xPanR, s3->stPosition.xX, s3->stPosition.xY, s3->stPosition.xZ,
               stMic.xX, stMic.xY, stMic.xZ);
    }
    {
        float xBus = (v->lBus >= 0 && v->lBus < R3S3_C_lNbBuses) ? r3s3_a_xBus[v->lBus] : 1.0f;
        int bWrapped;

        v->xCurL = v->xGain * xBus * v->xPanL;
        v->xCurR = v->xGain * xBus * v->xPanR;
        /* première image (A) et suivante (B) | EN: first frame (A) and next (B) */
        if (bTheme) {
            v->bTheme = 1;
            v->bThemeEnd = (uint8_t)!stNext.bReady;
            v->lSwitch = p_stDesc->lSwitch;
            v->xPitchCoef = p_stDesc->xPitchCoef;
            v->stTheme = stTheme;
            v->stNext = stNext;
            v->ulParts = 1;
            v->lTransition = lTransition;
            v->lFadeSteps = lFadeSteps > 0 ? lFadeSteps : 10;
            v->xThemeGain = v->xMgrGain = xThemeGain;
        } else
            v->stNext = stNext;
        if (!r3s3_bFetch(v, v->a_wA, &bWrapped)) {
            v->bSilent = 1;
            r3s3_vUnlock();
            return (v->ulGeneration << 10) | (ulSlot + 1u);
        }
        v->ulA = 0;
        v->bBValid = (uint8_t)r3s3_bFetch(v, v->a_wB, &bWrapped);
        v->ulB = bWrapped ? 0u : 1u;
        if (!v->bBValid) {
            v->a_wB[0] = v->a_wA[0];
            v->a_wB[1] = v->a_wA[1];
        }
    }
    v->bMixing = 1;
    if (bTheme)
        r3s3_vThemeSetNew(v);
    if (v->bMixing)
        r3s3_vCheckMarkers(v);               /* repères en 0 ; thème en attente : à son départ (r3s3_bAdvance)
                                              * EN: cue points at 0; waiting theme: when it starts (r3s3_bAdvance) */
    r3s3_vUnlock();
    return (v->ulGeneration << 10) | (ulSlot + 1u);
}

/* OnStop du gestionnaire, thème audible seul : s'il a une partie de sortie (GetOutroPart), sa partie en cours va à
 * son terme, la sortie suit sans trou (OnOutro, DoTransition), puis la voix finit (OnEndOutro). Le thème est fini
 * pour le jeu dès maintenant. Rend 1 si la sortie est engagée (verrou non pris à l'appel).
 * EN: Manager's OnStop, audible theme only: if it has an outro part (GetOutroPart), its current part runs to its
 * end, the outro follows without a gap (OnOutro, DoTransition), then the voice finishes (OnEndOutro). The theme
 * is finished for the game from now on. Returns 1 if the outro is engaged (lock not held on call). */
static int r3s3_bThemeOutro(R3SND_Voice hVoice)
{
    r3s3_tdstVoice *v, *c;
    r3s3_tdstPart stPart, stOld;
    R3SR_Sound stSnd;
    uint32_t ulRes = 0, ulGeneration;
    int32_t lSwitch;
    float xPitchCoef;
    int bOk = 0;

    r3s3_vLock();
    v = r3s3_p_stFind(hVoice);
    c = r3s3_p_stThemeVoice(r3s3_lThemeCur, r3s3_ulThemeCurGen);
    if (v == NULL || v != c || !v->bTheme || !v->bMixing || v->ucState == R3SND_VOICE_PAUSED
        || r3s3_p_stThemeVoice(r3s3_lThemeNext, r3s3_ulThemeNextGen) != NULL) {
        r3s3_vUnlock();
        return 0;
    }
    ulGeneration = v->ulGeneration;
    lSwitch = v->lSwitch;
    xPitchCoef = v->xPitchCoef;
    r3s3_vUnlock();
    /* stTheme : fil du jeu ; données de la sortie préparées sans verrou
     * EN: stTheme: game thread; outro data prepared without lock */
    if (!R3ST_bOutroPart(&v->stTheme, &ulRes) || ulRes == 0 || !R3SR_bResolve(ulRes, lSwitch, 0.0f, &stSnd)
        || stSnd.p_stWave == NULL || !r3s3_bPreparePart(&stSnd, xPitchCoef, &stPart))
        return 0;
    stPart.bLoop = 0;
    memset(&stOld, 0, sizeof stOld);
    r3s3_vLock();
    if (v->ulGeneration == ulGeneration && v->bMixing && v == r3s3_p_stThemeVoice(r3s3_lThemeCur, r3s3_ulThemeCurGen)) {
        stOld = v->stNext;                   /* partie suivante déjà préparée : remplacée par la sortie
                                              * EN: next part already prepared: replaced by the outro */
        v->stNext = stPart;
        v->stNext.lTransition = 1;
        v->bThemeEnd = 1;                    /* rien après la sortie | EN: nothing after the outro */
        v->bLoop = 0;                        /* la partie en cours doit finir | EN: the current part must finish */
        v->bThemeFading = v->bHandoverAtEnd = 0;
        v->xMgrGain = v->xThemeGain;         /* fondu en cours annulé (OnStop : KillTimer)
                                              * EN: fade in progress cancelled (OnStop: KillTimer) */
        v->ucState = R3SND_VOICE_ENDED;      /* fini pour le jeu, encore mixé (pas de fondu d'arrêt)
                                              * EN: finished for the game, still mixed (no stop fade) */
        r3s3_lThemeCur = -1;
        r3s3_lThemeOutro = (int32_t)(v - r3s3_a_stVoices);
        r3s3_ulThemeOutroGen = v->ulGeneration;
        r3s3_stStats.ullStops++;
        bOk = 1;
    } else
        stOld = stPart;
    r3s3_vUnlock();
    r3s3_vFreePart(&stOld);
    if (bOk && r3s3_bStats())
        fprintf(stderr, "[son sdl3] thème %08x arrêté : partie de sortie %08x après la partie en cours\n",
                v->ulEventId, ulRes);
    return bOk;
}

void R3SND_StopVoiceMode(R3SND_Voice hVoice, int32_t lMode)
{
    r3s3_tdstVoice *v;

    if (r3s3_bThemeOutro(hVoice))
        return;
    r3s3_vLock();
    v = r3s3_p_stFind(hVoice);
    if (v != NULL && v->ucState != R3SND_VOICE_ENDED && v->bTheme) {
        /* OnStop du gestionnaire : arrêter le thème en attente ou l'audible arrête l'audible ; l'attente est
         * abandonnée (m_oNextTheme jamais joué)
         * EN: Manager's OnStop: stopping the waiting theme or the audible one stops the audible one; the wait is
         * abandoned (m_oNextTheme never played) */
        r3s3_tdstVoice *c = r3s3_p_stThemeVoice(r3s3_lThemeCur, r3s3_ulThemeCurGen);
        r3s3_tdstVoice *n = r3s3_p_stThemeVoice(r3s3_lThemeNext, r3s3_ulThemeNextGen);

        if (v == n || (v == c && n != NULL)) {
            if (n != NULL)
                n->ucState = R3SND_VOICE_ENDED;
            r3s3_lThemeNext = -1;
            if (c != NULL && c != v) {
                c->bThemeFading = c->bHandoverAtEnd = 0;
                c->ucState = R3SND_VOICE_ENDED;
                c->xFadeStep = 1.0f / (float)R3S3_C_lStopFade;
            }
        }
        if (v == c)
            r3s3_lThemeCur = -1;
    }
    if (v != NULL && v->ucState != R3SND_VOICE_ENDED) {
        r3s3_stStats.ullStops++;
        if (v->bTheme && r3s3_bStats())
            fprintf(stderr, "[son sdl3] thème %08x arrêté (%s) après %u parties\n", v->ulEventId,
                    lMode == R3SND_STOP_SOFT ? "doux" : "immédiat", v->ulParts);
        if (!v->bMixing)
            v->ucState = R3SND_VOICE_ENDED;
        else if (lMode == R3SND_STOP_SOFT) {
            if (!v->bSoftStop) {
                v->bSoftStop = 1;
                v->ucState = R3SND_VOICE_PLAYING;
                v->xFadeStep = 1.0f / (R3S3_C_xSoftFadeSec * (float)r3s3_ulRate);
            }
        } else {
            v->ucState = R3SND_VOICE_ENDED;  /* fini pour le jeu ; quelques ms de fondu
                                              * EN: finished for the game; a few ms of fade */
            v->xFadeStep = 1.0f / (float)R3S3_C_lStopFade;
        }
    }
    r3s3_vUnlock();
}

void R3SND_StopVoice(R3SND_Voice hVoice)
{
    R3SND_StopVoiceMode(hVoice, R3SND_STOP_IMMEDIATE);
}

void R3SND_StopAll(void)
{
    int i;

    r3s3_vLock();
    r3s3_lThemeCur = r3s3_lThemeNext = -1;
    for (i = 0; i < R3S3_C_lNbVoices; i++) {
        r3s3_tdstVoice *v = &r3s3_a_stVoices[i];

        if (v->ucState != R3SND_VOICE_ENDED || v->bMixing) {
            if (v->bTheme && r3s3_bStats())
                fprintf(stderr, "[son sdl3] thème %08x arrêté (arrêt général) après %u parties\n", v->ulEventId,
                        v->ulParts);
            v->ucState = R3SND_VOICE_ENDED;
            if (v->bMixing && v->xFadeStep < 1.0f / (float)R3S3_C_lStopFade)
                v->xFadeStep = 1.0f / (float)R3S3_C_lStopFade;
        }
    }
    r3s3_vUnlock();
}

void R3SND_PauseVoice(R3SND_Voice hVoice, int bPause)
{
    r3s3_tdstVoice *v;

    r3s3_vLock();
    v = r3s3_p_stFind(hVoice);
    if (v != NULL && v->ucState != R3SND_VOICE_ENDED) {
        if (v->bTheme && r3s3_bStats())
            fprintf(stderr, "[son sdl3] thème %08x %s\n", v->ulEventId, bPause ? "en pause" : "repris");
        v->ucState = bPause ? R3SND_VOICE_PAUSED : R3SND_VOICE_PLAYING;
    }
    r3s3_vUnlock();
}

void R3SND_SetVoice3D(R3SND_Voice hVoice, const R3SND_Voice3D *p_st3D)
{
    r3s3_tdstVoice *v;

    r3s3_vLock();
    v = r3s3_p_stFind(hVoice);
    if (v != NULL && v->ucState != R3SND_VOICE_ENDED) {
        v->st3D = *p_st3D;
        r3s3_vCompute3D(v);
    }
    r3s3_vUnlock();
}

int R3SND_VoiceState(R3SND_Voice hVoice)
{
    r3s3_tdstVoice *v;
    int iState = R3SND_VOICE_ENDED;

    r3s3_vLock();
    v = r3s3_p_stFind(hVoice);
    if (v != NULL)
        iState = v->ucState;
    r3s3_vUnlock();
    return iState;
}

/* ---- Auditeurs ---- | EN: ---- Listeners ---- */
void R3SND_SetListenerCount(int32_t lCount)
{
    r3s3_vLock();
    r3s3_lNbListeners = lCount < 0 ? 0 : (lCount > R3S3_C_lNbListeners ? R3S3_C_lNbListeners : lCount);
    r3s3_b3DDirty = 1;
    r3s3_vUnlock();
}

void R3SND_SetListener(int32_t lIndex, const R3SND_Listener *p_stListener)
{
    if (lIndex < 0 || lIndex >= R3S3_C_lNbListeners)
        return;
    r3s3_vLock();
    r3s3_a_stListeners[lIndex] = *p_stListener;
    r3s3_b3DDirty = 1;
    r3s3_vUnlock();
}

void R3SND_SetPan(int bPanOn)
{
    r3s3_vLock();
    r3s3_bPanOn = (uint8_t)(bPanOn != 0);
    r3s3_b3DDirty = 1;
    r3s3_vUnlock();
}

/* ---- Image ---- | EN: ---- Frame ---- */
void R3SND_Update(void)
{
    int i;

    /* sans périphérique (et hors mode hors ligne) : mixage dans le vide au rythme de l'horloge
     * EN: with no device (and outside offline mode): mixing into the void at the pace of the clock */
    if (r3s3_bInit && !r3s3_bOffline && r3s3_p_stStream == NULL) {
        uint64_t ullNow = SDL_GetTicksNS();
        uint64_t ullFrames = (ullNow - r3s3_ullLastTicksNs) * r3s3_ulRate / 1000000000u;
        float a_xBuf[R3S3_C_lMixBlock * 2];

        if (ullFrames > r3s3_ulRate)
            ullFrames = r3s3_ulRate;         /* au plus 1 s d'un coup (pause du jeu, débogueur)
                                              * EN: at most 1 s at once (game pause, debugger) */
        r3s3_ullLastTicksNs += ullFrames * 1000000000u / r3s3_ulRate;
        if (ullNow - r3s3_ullLastTicksNs > 1000000000u)
            r3s3_ullLastTicksNs = ullNow;
        while (ullFrames > 0) {
            int n = ullFrames > (uint64_t)r3s3_lMixBlock ? r3s3_lMixBlock : (int)ullFrames;

            r3s3_vLock();
            r3s3_vMix(a_xBuf, n);
            r3s3_vUnlock();
            ullFrames -= (uint64_t)n;
        }
    }
    r3s3_vLock();
    for (i = 0; i < R3S3_C_lNbVoices; i++) {
        r3s3_tdstVoice *v = &r3s3_a_stVoices[i];

        if (v->bSilent && v->ucState != R3SND_VOICE_ENDED && v->ucState != R3SND_VOICE_PAUSED)
            v->ucState = R3SND_VOICE_ENDED;
        else if (r3s3_b3DDirty && v->bMixing)
            r3s3_vCompute3D(v);
    }
    r3s3_b3DDirty = 0;
    if (r3s3_bThemeEndedLog) {
        r3s3_bThemeEndedLog = 0;
        if (r3s3_bStats())
            fprintf(stderr, "[son sdl3] %.2f s : thème %08x fini (plus de partie), aucun thème en attente\n",
                    (double)SDL_GetTicks() / 1000.0, r3s3_ulThemeEndedId);
    }
    r3s3_vUnlock();
    r3s3_vReleaseVoiceData();
    r3s3_vFeedThemes();
}

int R3SND_PollMarker(R3SND_Marker *p_stMarker)
{
    int bGot = 0;

    r3s3_vLock();
    if (r3s3_ulMarkerTail != r3s3_ulMarkerHead) {
        *p_stMarker = r3s3_a_stMarkers[r3s3_ulMarkerTail];
        r3s3_ulMarkerTail = (r3s3_ulMarkerTail + 1u) % R3S3_C_lMarkerQueue;
        bGot = 1;
    }
    r3s3_vUnlock();
    return bGot;
}

/* ============================================================================================================
 * Flux PCM (vidéos) : SDL_AudioStream liés à un périphérique logique à eux (le périphérique du mixage du jeu, ouvert
 * par SDL_OpenAudioDeviceStream, refuse tout autre flux) ; SDL mélange les deux à la sortie. Ouvert au premier flux,
 * même avant R3SND_Init (vidéos du démarrage), fermé avec le dernier.
 * ============================================================================================================
 *
 * EN: ============================================================================================================
 * PCM streams (videos): SDL_AudioStreams bound to a logical device of their own (the game mixing device, opened
 * by SDL_OpenAudioDeviceStream, refuses any other stream); SDL mixes the two at output. Opened at the first stream,
 * even before R3SND_Init (startup videos), closed with the last one.
 * ============================================================================================================ */
#define R3S3_C_lNbPcmStreams 4
typedef struct r3s3_tdstPcmStream {
    SDL_AudioStream *p_stStream;
    uint32_t ulChannels;
} r3s3_tdstPcmStream;
static r3s3_tdstPcmStream r3s3_a_stPcm[R3S3_C_lNbPcmStreams];
static SDL_AudioDeviceID r3s3_ulPcmDevice;
static int r3s3_bPcmAudioSub;

static r3s3_tdstPcmStream *r3s3_p_stPcm(R3SND_Stream h)
{
    if (h == 0 || h > R3S3_C_lNbPcmStreams || r3s3_a_stPcm[h - 1].p_stStream == NULL)
        return NULL;
    return &r3s3_a_stPcm[h - 1];
}

static void r3s3_vPcmDeviceRelease(void)
{
    for (int i = 0; i < R3S3_C_lNbPcmStreams; i++)
        if (r3s3_a_stPcm[i].p_stStream != NULL)
            return;
    if (r3s3_ulPcmDevice != 0) {
        SDL_CloseAudioDevice(r3s3_ulPcmDevice);
        r3s3_ulPcmDevice = 0;
    }
    if (r3s3_bPcmAudioSub) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        r3s3_bPcmAudioSub = 0;
    }
}

R3SND_Stream R3SND_StreamOpen(uint32_t ulSampleRate, uint32_t ulChannels)
{
    SDL_AudioSpec stSrc, stDst;
    int i;

    if (r3s3_bOffline || ulSampleRate < 1000 || ulChannels == 0 || ulChannels > 8)
        return 0;
    for (i = 0; i < R3S3_C_lNbPcmStreams && r3s3_a_stPcm[i].p_stStream != NULL; i++)
        ;
    if (i == R3S3_C_lNbPcmStreams)
        return 0;
    if (r3s3_ulPcmDevice == 0) {
        if (!r3s3_bPcmAudioSub) {
            if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
                fprintf(stderr, "[son sdl3] audio indisponible pour les vidéos : %s\n", SDL_GetError());
                return 0;
            }
            r3s3_bPcmAudioSub = 1;
        }
        r3s3_ulPcmDevice = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL);
        if (r3s3_ulPcmDevice == 0) {
            fprintf(stderr, "[son sdl3] périphérique des vidéos non ouvert : %s\n", SDL_GetError());
            r3s3_vPcmDeviceRelease();
            return 0;
        }
    }
    if (!SDL_GetAudioDeviceFormat(r3s3_ulPcmDevice, &stDst, NULL)) {
        r3s3_vPcmDeviceRelease();
        return 0;
    }
    stSrc.format = SDL_AUDIO_S16;
    stSrc.channels = (int)ulChannels;
    stSrc.freq = (int)ulSampleRate;
    r3s3_a_stPcm[i].p_stStream = SDL_CreateAudioStream(&stSrc, &stDst);
    if (r3s3_a_stPcm[i].p_stStream == NULL) {
        r3s3_vPcmDeviceRelease();
        return 0;
    }
    if (!SDL_BindAudioStream(r3s3_ulPcmDevice, r3s3_a_stPcm[i].p_stStream)) {
        fprintf(stderr, "[son sdl3] flux PCM non lié : %s\n", SDL_GetError());
        SDL_DestroyAudioStream(r3s3_a_stPcm[i].p_stStream);
        r3s3_a_stPcm[i].p_stStream = NULL;
        r3s3_vPcmDeviceRelease();
        return 0;
    }
    r3s3_a_stPcm[i].ulChannels = ulChannels;
    return (R3SND_Stream)(i + 1);
}

int R3SND_StreamPush(R3SND_Stream hStream, const int16_t *a_wSamples, uint32_t ulFrames)
{
    r3s3_tdstPcmStream *p = r3s3_p_stPcm(hStream);
    if (p == NULL || ulFrames == 0)
        return 0;
    return SDL_PutAudioStreamData(p->p_stStream, a_wSamples, (int)(ulFrames * p->ulChannels * 2));
}

uint32_t R3SND_StreamQueued(R3SND_Stream hStream)
{
    r3s3_tdstPcmStream *p = r3s3_p_stPcm(hStream);
    int iBytes;
    if (p == NULL)
        return 0;
    iBytes = SDL_GetAudioStreamQueued(p->p_stStream);
    return iBytes > 0 ? (uint32_t)iBytes / (p->ulChannels * 2) : 0;
}

void R3SND_StreamSetVolume(R3SND_Stream hStream, float xDecibel)
{
    r3s3_tdstPcmStream *p = r3s3_p_stPcm(hStream);
    if (p != NULL)
        SDL_SetAudioStreamGain(p->p_stStream, xDecibel <= -100.0f ? 0.0f : powf(10.0f, xDecibel / 20.0f));
}

void R3SND_StreamPause(R3SND_Stream hStream, int bPause)
{
    r3s3_tdstPcmStream *p = r3s3_p_stPcm(hStream);
    if (p == NULL)
        return;
    if (bPause)
        SDL_UnbindAudioStream(p->p_stStream);
    else
        SDL_BindAudioStream(r3s3_ulPcmDevice, p->p_stStream);
}

void R3SND_StreamClose(R3SND_Stream hStream)
{
    r3s3_tdstPcmStream *p = r3s3_p_stPcm(hStream);
    if (p == NULL)
        return;
    SDL_DestroyAudioStream(p->p_stStream);   /* délié par SDL | EN: unbound by SDL */
    p->p_stStream = NULL;
    r3s3_vPcmDeviceRelease();
}

static void r3s3_vClosePcmStreams(void)
{
    for (int i = 0; i < R3S3_C_lNbPcmStreams; i++)
        R3SND_StreamClose((R3SND_Stream)(i + 1));
}
