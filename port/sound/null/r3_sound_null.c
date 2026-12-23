/*
 * port/sound/null/r3_sound_null.c — dorsal de son « null » : rien n'est entendu, mais l'état des voix est tenu.
 *
 * Choix (docs/son_usnd.md, « Dorsal null ») : une voix demandée est « en cours » jusqu'à la mise à jour suivante
 * (R3SND_Update, appelée par SND_fn_vSynchroSound au début de l'image suivante), puis finie. Le jeu voit donc le
 * son en cours pendant l'image où il l'a demandé (un test fait juste après la requête réussit, comme avec usnd où
 * la lecture est différée), et fini ensuite : rien n'attend indéfiniment la fin d'un son (IA, cinématiques,
 * sémaphores, jingles). Une voix en pause n'avance pas. R3_SOUND_NULL_MS=n donne à chaque voix une durée de n ms
 * (temps de jeu hors pause) pour éprouver les attentes ; R3_SOUND_STATS=1 affiche des comptes à l'arrêt.
 *
 * Les événements sont tous déclarés « jouer », sans sémaphore, ressource = identifiant de l'événement : le jeu
 * reçoit des événements bien formés et toute la mécanique de la colle (poignées, canaux, sémaphores, jingles) sert.
 *
 * EN: port/sound/null/r3_sound_null.c — "null" sound backend: nothing is heard, but voice state is maintained.
 *
 * Choice (docs/son_usnd.md, "Dorsal null"): a requested voice is "playing" until the next update
 * (R3SND_Update, called by SND_fn_vSynchroSound at the start of the next frame), then finished. So the game sees
 * the sound playing during the frame where it requested it (a test made right after the request succeeds, as with
 * usnd where playback is deferred), and finished afterwards: nothing waits forever for the end of a sound (AI,
 * cinematics, semaphores, jingles). A paused voice does not advance. R3_SOUND_NULL_MS=n gives each voice a
 * duration of n ms (game time excluding pause) to exercise the waits; R3_SOUND_STATS=1 prints counts at shutdown.
 *
 * Events are all declared "play", with no semaphore, resource = event identifier: the game
 * receives well-formed events and all the glue machinery (handles, channels, semaphores, jingles) is used.
 */
#include <stdio.h>
#include <stdlib.h>

#include "../r3_sound.h"
#include "../../sys/r3_sys.h"

#define R3SN_C_lNbVoices 1024u                   /* voix simultanées au plus (au-delà : requête refusée)
                                                  * EN: max simultaneous voices (beyond: request refused) */

typedef struct r3sn_tdstVoice {
    uint32_t ulGeneration;
    uint8_t ucState;                             /* R3SND_VOICE_… */
    uint64_t ullElapsedUs;                       /* temps joué (hors pause) | EN: time played (excluding pause) */
    uint64_t ullLastUs;                          /* dernier instant compté | EN: last instant counted */
} r3sn_tdstVoice;

static r3sn_tdstVoice r3sn_a_stVoices[R3SN_C_lNbVoices];
static uint32_t r3sn_ulNextSlot;
static uint64_t r3sn_ullDurationUs;
static struct {
    uint64_t ullPlays, ullRefused, ullStops, ullUpdates, ullBanks;
} r3sn_stStats;

int R3SND_Init(const R3SND_InitParams *p_stParams)
{
    const char *szMs = getenv("R3_SOUND_NULL_MS");

    (void)p_stParams;
    r3sn_ullDurationUs = szMs != NULL ? (uint64_t)strtoul(szMs, NULL, 10) * 1000u : 0;
    return 0;                                    /* silence, sans erreur | EN: silence, no error */
}

void R3SND_Shutdown(void)
{
    if (getenv("R3_SOUND_STATS"))
        fprintf(stderr, "[son null] %llu voix jouées, %llu refusées, %llu arrêtées, %llu mises à jour, "
                        "%llu banques\n",
                (unsigned long long)r3sn_stStats.ullPlays, (unsigned long long)r3sn_stStats.ullRefused,
                (unsigned long long)r3sn_stStats.ullStops, (unsigned long long)r3sn_stStats.ullUpdates,
                (unsigned long long)r3sn_stStats.ullBanks);
}

void R3SND_GetCaps(R3SND_Caps *p_stCaps)
{
    p_stCaps->bWants3D = 0;
    p_stCaps->bWantsMarkers = 0;
}

void R3SND_AddDataDirectory(const char *szGamePath) { (void)szGamePath; }
void R3SND_ClearDataDirectories(void) {}
int R3SND_BeginDataLoad(const char *szProject) { (void)szProject; return 1; }
int R3SND_LoadBank(const char *szBank)
{
    (void)szBank;
    r3sn_stStats.ullBanks++;
    return 1;
}
void R3SND_FinishLoad(const char *szBank) { (void)szBank; }
int R3SND_UnloadBank(const char *szBank) { (void)szBank; return 1; }
void R3SND_EndDataLoad(void) {}

int R3SND_GetEventInfo(uint32_t ulEventId, R3SND_EventInfo *p_stInfo)
{
    p_stInfo->lType = R3SND_EVT_PLAY;
    p_stInfo->xSemaphore = 0.0f;
    p_stInfo->ulResId = ulEventId;
    p_stInfo->bIsTheme = 0;
    p_stInfo->bLoop = 0;
    return 1;
}

void R3SND_SetBusVolume(int32_t lBus, float xDecibel) { (void)lBus; (void)xDecibel; }

/* Poignée : numéro d'emplacement + 1 sur 10 bits, génération au-dessus (une poignée périmée ne désigne rien)
 * EN: Handle: slot number + 1 on 10 bits, generation above (a stale handle designates nothing) */
static r3sn_tdstVoice *r3sn_p_stFind(R3SND_Voice hVoice)
{
    uint32_t ulSlot = (hVoice & 0x3FFu) - 1u;
    r3sn_tdstVoice *p_stVoice;

    if (hVoice == 0 || ulSlot >= R3SN_C_lNbVoices)
        return NULL;
    p_stVoice = &r3sn_a_stVoices[ulSlot];
    if (p_stVoice->ucState == R3SND_VOICE_ENDED || p_stVoice->ulGeneration != (hVoice >> 10))
        return NULL;
    return p_stVoice;
}

R3SND_Voice R3SND_Play(const R3SND_PlayDesc *p_stDesc)
{
    uint32_t i;

    (void)p_stDesc;
    for (i = 0; i < R3SN_C_lNbVoices; i++) {
        uint32_t ulSlot = (r3sn_ulNextSlot + i) % R3SN_C_lNbVoices;
        r3sn_tdstVoice *p_stVoice = &r3sn_a_stVoices[ulSlot];

        if (p_stVoice->ucState != R3SND_VOICE_ENDED)
            continue;
        p_stVoice->ulGeneration = (p_stVoice->ulGeneration + 1u) & 0x3FFFFFu;
        if (p_stVoice->ulGeneration == 0)
            p_stVoice->ulGeneration = 1;
        p_stVoice->ucState = R3SND_VOICE_PLAYING;
        p_stVoice->ullElapsedUs = 0;
        p_stVoice->ullLastUs = R3SYS_TimeMonotonicUs();
        r3sn_ulNextSlot = ulSlot + 1u;
        r3sn_stStats.ullPlays++;
        return (p_stVoice->ulGeneration << 10) | (ulSlot + 1u);
    }
    r3sn_stStats.ullRefused++;
    return 0;
}

void R3SND_StopVoice(R3SND_Voice hVoice)
{
    r3sn_tdstVoice *p_stVoice = r3sn_p_stFind(hVoice);

    if (p_stVoice != NULL) {
        p_stVoice->ucState = R3SND_VOICE_ENDED;
        r3sn_stStats.ullStops++;
    }
}

void R3SND_StopVoiceMode(R3SND_Voice hVoice, int32_t lMode)
{
    (void)lMode;                                 /* doux ou immédiat : même chose en silence
                                                  * EN: soft or immediate: same thing in silence */
    R3SND_StopVoice(hVoice);
}

void R3SND_StopAll(void)
{
    uint32_t i;

    for (i = 0; i < R3SN_C_lNbVoices; i++)
        if (r3sn_a_stVoices[i].ucState != R3SND_VOICE_ENDED) {
            r3sn_a_stVoices[i].ucState = R3SND_VOICE_ENDED;
            r3sn_stStats.ullStops++;
        }
}

void R3SND_SetLanguage(const char *szIsoCode) { (void)szIsoCode; }

void R3SND_PauseVoice(R3SND_Voice hVoice, int bPause)
{
    r3sn_tdstVoice *p_stVoice = r3sn_p_stFind(hVoice);

    uint64_t ullNow = R3SYS_TimeMonotonicUs();

    if (p_stVoice == NULL)
        return;
    if (p_stVoice->ucState == R3SND_VOICE_PLAYING)
        p_stVoice->ullElapsedUs += ullNow - p_stVoice->ullLastUs;
    p_stVoice->ullLastUs = ullNow;
    p_stVoice->ucState = bPause ? R3SND_VOICE_PAUSED : R3SND_VOICE_PLAYING;
}

void R3SND_SetVoice3D(R3SND_Voice hVoice, const R3SND_Voice3D *p_st3D) { (void)hVoice; (void)p_st3D; }

int R3SND_VoiceState(R3SND_Voice hVoice)
{
    r3sn_tdstVoice *p_stVoice = r3sn_p_stFind(hVoice);

    return p_stVoice != NULL ? p_stVoice->ucState : R3SND_VOICE_ENDED;
}

void R3SND_SetListenerCount(int32_t lCount) { (void)lCount; }
void R3SND_SetListener(int32_t lIndex, const R3SND_Listener *p_stListener) { (void)lIndex; (void)p_stListener; }
void R3SND_SetPan(int bPanOn) { (void)bPanOn; }

/* Les voix en cours finissent : tout de suite (durée nulle), ou au bout de R3_SOUND_NULL_MS de temps joué
 * EN: Playing voices finish: right away (zero duration), or after R3_SOUND_NULL_MS of time played */
void R3SND_Update(void)
{
    uint64_t ullNow = R3SYS_TimeMonotonicUs();
    uint32_t i;

    r3sn_stStats.ullUpdates++;
    for (i = 0; i < R3SN_C_lNbVoices; i++) {
        r3sn_tdstVoice *p_stVoice = &r3sn_a_stVoices[i];

        if (p_stVoice->ucState != R3SND_VOICE_PLAYING)
            continue;
        p_stVoice->ullElapsedUs += ullNow - p_stVoice->ullLastUs;
        p_stVoice->ullLastUs = ullNow;
        if (p_stVoice->ullElapsedUs >= r3sn_ullDurationUs)
            p_stVoice->ucState = R3SND_VOICE_ENDED;
    }
}

int R3SND_PollMarker(R3SND_Marker *p_stMarker)
{
    (void)p_stMarker;
    return 0;
}

/* ---- Flux PCM : pas de sortie (l'appelant suit l'horloge du système) ----
 * EN: ---- PCM streams: no output (the caller follows the system clock) ---- */
R3SND_Stream R3SND_StreamOpen(uint32_t ulSampleRate, uint32_t ulChannels) { (void)ulSampleRate; (void)ulChannels; return 0; }
int R3SND_StreamPush(R3SND_Stream hStream, const int16_t *a_wSamples, uint32_t ulFrames)
{
    (void)hStream; (void)a_wSamples; (void)ulFrames;
    return 0;
}
uint32_t R3SND_StreamQueued(R3SND_Stream hStream) { (void)hStream; return 0; }
void R3SND_StreamSetVolume(R3SND_Stream hStream, float xDecibel) { (void)hStream; (void)xDecibel; }
void R3SND_StreamPause(R3SND_Stream hStream, int bPause) { (void)hStream; (void)bPause; }
void R3SND_StreamClose(R3SND_Stream hStream) { (void)hStream; }
