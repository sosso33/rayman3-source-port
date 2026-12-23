/*
 * tools/sound/sndtest.c — test autonome du dorsal de son SDL3 (port/sound/sdl3/) et de la partie commune
 * (port/sound/common/), sans le jeu et sans haut-parleur.
 *
 * Construction et lancement : tools/sound/sndtest.sh SORTIE [DOSSIER_SON] (voir ce script).
 * Usage : sndtest DOSSIER_SON REFERENCES SORTIE [--pc]      mixage hors ligne (R3_SOUND_SDL3_OFFLINE=1)
 *         sndtest DOSSIER_SON - - --dummy                    périphérique SDL « dummy » (SDL_AUDIO_DRIVER=dummy)
 *   DOSSIER_SON : …/GAMEDATABIN/World/Sound (Mac) ou …/Gamedatabin/World/Sound (PC) ;
 *   REFERENCES  : WAV écrits par « hxread.py extraire » (décodage de référence) ;
 *   SORTIE      : WAV du mixage et des sons isolés.
 *
 * Vérifie, par l'interface r3_sound.h :
 *   - chargement des banques (fixe, transition, niveau ; noms sans fichier ignorés ; casse) et événements ;
 *   - sons isolés (PCM 11 et 22 kHz, mono et stéréo ; ADPCM mono et stéréo M/S ; multilingue fr/en) : les
 *     échantillons rendus aux positions entières égalent la référence de hxread.py au gain près ;
 *   - durées (fin de voix à l'échantillon près), boucle sans trou, pause, arrêt, repères (phonèmes) ;
 *   - tirage aléatoire et commutateur ; thème (parties enchaînées par le programme) ; marqueurs musicaux du thème
 *     audible (étiquettes, rythme) ;
 *   - mixage d'une liste d'événements avec 3D : pas de saturation.
 * Code de sortie : nombre d'échecs.
 *
 * EN: tools/sound/sndtest.c — standalone test of the SDL3 sound backend (port/sound/sdl3/) and of the common part
 * (port/sound/common/), without the game and without a speaker.
 *
 * Build and launch: tools/sound/sndtest.sh OUTPUT [SOUND_DIR] (see that script).
 * Usage: sndtest SOUND_DIR REFERENCES OUTPUT [--pc]        offline mix (R3_SOUND_SDL3_OFFLINE=1)
 *        sndtest SOUND_DIR - - --dummy                     SDL "dummy" device (SDL_AUDIO_DRIVER=dummy)
 *   SOUND_DIR  : …/GAMEDATABIN/World/Sound (Mac) or …/Gamedatabin/World/Sound (PC);
 *   REFERENCES : WAV written by "hxread.py extraire" (reference decoding);
 *   OUTPUT     : WAV of the mix and of the isolated sounds.
 *
 * Checks, through the r3_sound.h interface:
 *   - loading of the banks (fix, transition, level; names without a file ignored; case) and events;
 *   - isolated sounds (11 and 22 kHz PCM, mono and stereo; mono and M/S stereo ADPCM; fr/en multilingual): the
 *     samples rendered at integer positions equal the hxread.py reference up to the gain;
 *   - durations (voice end to the sample), gapless loop, pause, stop, markers (phonemes);
 *   - random draw and switch; theme (parts chained by the program); music markers of the audible theme (labels,
 *     rhythm);
 *   - mix of a list of events with 3D: no saturation.
 * Exit code: number of failures.
 */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "sound/r3_sound.h"
#include "sound/common/r3snd_bank.h"
#include "sound/common/r3snd_res.h"
#include "sound/sdl3/r3_sound_sdl3.h"

/* profileur du portage (port/r3_prof.c), appelé par le dorsal : sans effet dans ce test
 * EN: port profiler (port/r3_prof.c), called by the backend: no effect in this test */
void R3PROF_Begin(int iZone) { (void)iZone; }
void R3PROF_End(int iZone) { (void)iZone; }
void (*R3PROF_p_fnSetSoundBlock)(int lFrames);

#define RATE 44100

static int g_iFails, g_iChecks;
static const char *g_szRefDir, *g_szOutDir;

/* le dorsal traduit les chemins du jeu par port/r3_path.c ; ici les chemins sont déjà ceux de l'hôte
 * EN: the backend translates the game paths with port/r3_path.c; here the paths are already the host's */
int R3_bHostPath(const char *szGamePath, char *szHost, size_t ulHost)
{
    (void)szGamePath; (void)szHost; (void)ulHost;
    return 0;
}

static void check(int bOk, const char *szFmt, ...)
{
    va_list ap;

    g_iChecks++;
    if (!bOk)
        g_iFails++;
    printf("  [%s] ", bOk ? "ok" : "ÉCHEC");
    va_start(ap, szFmt);
    vprintf(szFmt, ap);
    va_end(ap);
    printf("\n");
}

/* ---- WAV ---- */
static int16_t *read_wav(const char *szPath, int *p_iCh, int *p_iRate, long *p_lFrames)
{
    FILE *f = fopen(szPath, "rb");
    uint8_t h[12], ch[8];
    int16_t *p_wData = NULL;

    *p_lFrames = 0;
    if (f == NULL)
        return NULL;
    if (fread(h, 1, 12, f) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) {
        fclose(f);
        return NULL;
    }
    while (fread(ch, 1, 8, f) == 8) {
        uint32_t n = ch[4] | ch[5] << 8 | ch[6] << 16 | (uint32_t)ch[7] << 24;

        if (!memcmp(ch, "fmt ", 4)) {
            uint8_t fm[16];

            if (fread(fm, 1, 16, f) != 16)
                break;
            *p_iCh = fm[2] | fm[3] << 8;
            *p_iRate = (int)(fm[4] | fm[5] << 8 | fm[6] << 16 | (uint32_t)fm[7] << 24);
            fseek(f, (long)(n - 16 + (n & 1)), SEEK_CUR);
        } else if (!memcmp(ch, "data", 4)) {
            uint32_t i;
            uint8_t *b = malloc(n);

            p_wData = malloc(n + 2);
            if (b == NULL || p_wData == NULL || fread(b, 1, n, f) != n) {
                free(b);
                free(p_wData);
                p_wData = NULL;
                break;
            }
            for (i = 0; i + 1 < n; i += 2)
                p_wData[i / 2] = (int16_t)(b[i] | b[i + 1] << 8);
            free(b);
            *p_lFrames = (long)(n / 2u / (uint32_t)*p_iCh);
            break;
        } else
            fseek(f, (long)(n + (n & 1)), SEEK_CUR);
    }
    fclose(f);
    return p_wData;
}

static void put32(FILE *f, uint32_t v)
{
    uint8_t b[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)};
    fwrite(b, 1, 4, f);
}

static void put16(FILE *f, uint16_t v)
{
    uint8_t b[2] = {(uint8_t)v, (uint8_t)(v >> 8)};
    fwrite(b, 1, 2, f);
}

/* mixage flottant → WAV 16 bits ; rend le nombre d'échantillons écrêtés
 * EN: float mix → 16-bit WAV; returns the number of clipped samples */
static long write_mix(const char *szName, const float *p_x, long lFrames)
{
    char szPath[1024];
    FILE *f;
    long i, lClip = 0;

    snprintf(szPath, sizeof szPath, "%s/%s", g_szOutDir, szName);
    f = fopen(szPath, "wb");
    if (f == NULL)
        return -1;
    fwrite("RIFF", 1, 4, f);
    put32(f, 36u + (uint32_t)lFrames * 4u);
    fwrite("WAVEfmt ", 1, 8, f);
    put32(f, 16);
    put16(f, 1);
    put16(f, 2);
    put32(f, RATE);
    put32(f, RATE * 4);
    put16(f, 4);
    put16(f, 16);
    fwrite("data", 1, 4, f);
    put32(f, (uint32_t)lFrames * 4u);
    for (i = 0; i < 2 * lFrames; i++) {
        float x = p_x[i] * 32768.0f;

        if (x >= 32767.0f || x <= -32768.0f)
            lClip++;
        x = x > 32767.0f ? 32767.0f : (x < -32768.0f ? -32768.0f : x);
        put16(f, (uint16_t)(int16_t)lrintf(x));
    }
    fclose(f);
    return lClip;
}

/* ---- aides ---- | EN: ---- helpers ---- */
static R3SND_Voice play(uint32_t ulEvent, int32_t lBus, int32_t lSwitch)
{
    R3SND_EventInfo stInfo;
    R3SND_PlayDesc d;

    if (!R3SND_GetEventInfo(ulEvent, &stInfo))
        return 0;
    memset(&d, 0, sizeof d);
    d.ulEventId = ulEvent;
    d.ulResId = stInfo.ulResId;
    d.lBus = lBus;
    d.lSwitch = lSwitch;
    d.xPitchCoef = 1.0f;
    d.st3D.bAudible = 1;
    return R3SND_Play(&d);
}

/* rend jusqu'à la fin de la voix (au plus lMax images) ; *p_lEnd : images rendues quand elle finit
 * EN: renders until the end of the voice (at most lMax frames); *p_lEnd: frames rendered when it ends */
static float *render_until_end(R3SND_Voice h, long lMax, long *p_lEnd)
{
    float *p_x = calloc((size_t)lMax * 2u, sizeof(float));
    long n = 0;

    *p_lEnd = -1;
    while (n < lMax) {
        R3SND_SDL3_lRender(p_x + 2 * n, 1);
        n++;
        if (R3SND_VoiceState(h) == R3SND_VOICE_ENDED) {
            *p_lEnd = n;
            break;
        }
    }
    return p_x;
}

/* compare le rendu aux échantillons de référence (pas = 44100 / fréquence, entier), gain en dB
 * EN: compares the render with the reference samples (step = 44100 / frequency, integer), gain in dB */
static void compare_isolated(const char *szLabel, uint32_t ulEvent, const char *szRef, float xGainDb, long lExtraFrames)
{
    int iCh = 0, iRate = 0;
    long lFrames, lEnd, k, lStep, lExpected;
    int16_t *p_wRef;
    char szPath[1024];
    float *p_x, xGain;
    double dMaxErr = 0.0, dPeak = 0.0;
    R3SND_Voice h;
    R3SR_Sound stSnd;

    /* gain attendu : son + données (dB) lus dans la banque ; xGainDb : valeur relevée par hxread.py (contrôle)
     * EN: expected gain: sound + data (dB) read in the bank; xGainDb: value read by hxread.py (check) */
    if (R3SR_bResolveEvent(ulEvent, 0, &stSnd) && fabsf(stSnd.xGainDb - xGainDb) > 0.005f)
        printf("  (gain de la banque %.3f dB, attendu %.3f dB)\n", stSnd.xGainDb, xGainDb);
    xGainDb = stSnd.xGainDb;
    xGain = powf(10.0f, xGainDb / 20.0f);

    printf("%s (%s)\n", szLabel, szRef);
    snprintf(szPath, sizeof szPath, "%s/%s", g_szRefDir, szRef);
    p_wRef = read_wav(szPath, &iCh, &iRate, &lFrames);
    if (p_wRef == NULL) {
        check(0, "référence %s illisible", szPath);
        return;
    }
    lStep = RATE / iRate;
    lExpected = lFrames * lStep;
    h = play(ulEvent, 0, 0);
    check(h != 0, "voix créée (événement %08x)", ulEvent);
    if (h == 0) {
        free(p_wRef);
        return;
    }
    p_x = render_until_end(h, lExpected + lExtraFrames + 4096, &lEnd);
    for (k = 0; k < lFrames && k * lStep < lExpected; k++) {
        int c;

        for (c = 0; c < 2; c++) {
            double xRef = (double)p_wRef[k * iCh + (iCh == 2 ? c : 0)] * xGain;
            double xOut = (double)p_x[2 * k * lStep + c] * 32768.0;
            double e = fabs(xOut - xRef);

            if (e > dMaxErr)
                dMaxErr = e;
            if (fabs(xOut) > dPeak)
                dPeak = fabs(xOut);
        }
    }
    check(dMaxErr < 0.01, "%ld échantillons × %d can. à %d Hz : écart maximal à la référence × %.3f dB = %.6f "
          "(unités int16)", lFrames, iCh, iRate, xGainDb, dMaxErr);
    check(lEnd == lExpected, "durée : fin de voix après %ld images (attendu %ld = %.3f s)", lEnd, lExpected,
          (double)lExpected / RATE);
    check(dPeak < 32767.0, "crête %.0f (pas de saturation)", dPeak);
    {
        char szName[256];

        snprintf(szName, sizeof szName, "isole_%s", szRef);
        write_mix(szName, p_x, lEnd > 0 ? lEnd : lExpected);
    }
    free(p_x);
    free(p_wRef);
}

/* ---- tests ---- */
static void test_banks(const char *szDir, int bPC)
{
    uint32_t ulBanks, ulObjects;
    R3SND_EventInfo stInfo;

    printf("Banques (%s)\n", bPC ? "PC" : "Mac");
    R3SND_ClearDataDirectories();
    R3SND_AddDataDirectory(szDir);
    check(R3SND_BeginDataLoad("Rayman3") == 1, "début de chargement");
    R3SB_vStats(&ulBanks, NULL, NULL);
    check(bPC ? ulBanks == 0 : ulBanks == 1, "drivers/themeprog.hxc : %s (%u banque)",
          ulBanks ? "chargé" : "absent, sans erreur", ulBanks);
    check(R3SND_LoadBank("fixe") == 1, "LoadBank(\"fixe\")");
    R3SND_FinishLoad("fixe");
    check(R3SND_LoadBank("trans\\swamp_60") == 1, "LoadBank(\"trans\\\\swamp_60\") (casse : %s)",
          bPC ? "trans/SWAMP_60.HXC" : "TRANS/SWAMP_60.HXC");
    R3SND_FinishLoad("transit1");
    check(R3SND_LoadBank("menu_00") == 1, "LoadBank(\"menu_00\")");
    check(R3SND_LoadBank("12") == 0 && R3SND_LoadBank("I34") == 0, "noms sans fichier (« 12 », « I34 ») : 0");
    R3SND_FinishLoad("GAME");
    R3SND_EndDataLoad();
    R3SB_vStats(&ulBanks, &ulObjects, NULL);
    printf("  %u banques, %u objets\n", ulBanks, ulObjects);
    check(R3SND_GetEventInfo(0x000b0000, &stInfo) && stInfo.lType == 0 && stInfo.xSemaphore == 8.0f
          && stInfo.ulResId == 0x000b0000 && stInfo.bLoop, "Play_RSb_Helico01 : jouer, sémaphore 8, boucle");
    check(R3SND_GetEventInfo(0x000b0001, &stInfo) && stInfo.lType == 1 && stInfo.ulResId == 0x000b0000,
          "Stop_RSb_Helico01 : arrêter, même ressource");
    check(!R3SND_GetEventInfo(0xdeadbeefu, &stInfo), "événement inconnu : 0");
    check(R3SND_GetEventInfo(0x0047002f, &stInfo), "événement de niveau (MENU_00 : Play_VD_ME00_Murf_01_01)");
    check(R3SND_UnloadBank("GAME") == 1 && !R3SND_GetEventInfo(0x0047002f, &stInfo), "UnloadBank(\"GAME\") : oublié");
    check(R3SND_GetEventInfo(0x000b0000, &stInfo), "fixe toujours là");
    R3SND_LoadBank("menu_00");
    R3SND_LoadBank("ballmap");
    R3SND_FinishLoad("GAME");
}

static void test_loop_pause_stop(void)
{
    int iCh, iRate;
    long lFrames, k, n, lBad = 0;
    char szPath[1024];
    int16_t *p_wRef;
    float *p_x;
    R3SND_Voice h;

    printf("Boucle, pause, arrêt (Play_RSb_Helico01, PCM 22 050 Hz, bouclé)\n");
    snprintf(szPath, sizeof szPath, "%s/RSb_Helico01.wav", g_szRefDir);
    p_wRef = read_wav(szPath, &iCh, &iRate, &lFrames);
    if (p_wRef == NULL) {
        check(0, "référence illisible");
        return;
    }
    h = play(0x000b0000, 0, 0);
    n = 2 * (3 * lFrames + 10);
    p_x = calloc((size_t)n * 2u, sizeof(float));
    R3SND_SDL3_lRender(p_x, n);
    for (k = 0; k < n / 2; k++)
        if (fabs((double)p_x[4 * k] * 32768.0 - p_wRef[k % lFrames]) > 0.01)
            lBad++;
    check(lBad == 0 && R3SND_VoiceState(h) == R3SND_VOICE_PLAYING,
          "3 tours et plus (%ld images source, %ld par tour) : sans trou ni écart (%ld écarts), toujours en cours",
          n / 2, lFrames, lBad);
    /* pause : rien n'avance, rien n'est rendu ; reprise au même échantillon
     * EN: pause: nothing advances, nothing is rendered; resumption at the same sample */
    R3SND_PauseVoice(h, 1);
    memset(p_x, 0, (size_t)n * 2u * sizeof(float));
    R3SND_SDL3_lRender(p_x, 1000);
    lBad = 0;
    for (k = 0; k < 2000; k++)
        lBad += p_x[k] != 0.0f;
    check(lBad == 0 && R3SND_VoiceState(h) == R3SND_VOICE_PAUSED, "pause : silence, état « en pause »");
    R3SND_PauseVoice(h, 0);
    R3SND_SDL3_lRender(p_x, 2);
    k = n / 2;                               /* position source attendue après la reprise
                                              * EN: source position expected after the resumption */
    check(fabs((double)p_x[0] * 32768.0 - p_wRef[k % lFrames]) < 0.01, "reprise au même échantillon");
    R3SND_StopVoice(h);
    check(R3SND_VoiceState(h) == R3SND_VOICE_ENDED, "arrêt : fini pour le jeu tout de suite");
    R3SND_SDL3_lRender(p_x, 300);
    R3SND_Update();
    check(R3SND_SDL3_iActiveVoices() == 0, "fondu d'arrêt fini en moins de 300 images");
    /* arrêt doux : en cours pendant le fondu (0,5 s) | EN: soft stop: ongoing during the fade (0.5 s) */
    h = play(0x000b0000, 0, 0);
    R3SND_StopVoiceMode(h, R3SND_STOP_SOFT);
    R3SND_SDL3_lRender(p_x, RATE / 4);
    check(R3SND_VoiceState(h) == R3SND_VOICE_PLAYING, "arrêt doux : encore en cours à 0,25 s");
    R3SND_SDL3_lRender(p_x, RATE / 4 + 10);
    check(R3SND_VoiceState(h) == R3SND_VOICE_ENDED, "arrêt doux : fini à 0,5 s");
    R3SND_Update();
    free(p_x);
    free(p_wRef);
}

static void test_markers(void)
{
    R3SND_Marker m;
    R3SND_Voice h;
    long lEnd;
    float *p_x;
    int nPh = 0, nOther = 0;
    char szSeq[64] = "";

    printf("Repères (Play_VD_ME00_Murf_01_01, dialogue, 17 repères dont 15 phonèmes A–F)\n");
    while (R3SND_PollMarker(&m))
        ;
    h = play(0x0047002f, 0, 0);
    p_x = render_until_end(h, 4 * RATE, &lEnd);
    while (R3SND_PollMarker(&m)) {
        if (m.lKind == R3SND_MARKER_PHONEME && m.hVoice == h) {
            if (nPh < 16) {
                size_t l = strlen(szSeq);
                szSeq[l] = (char)m.lValue;
                szSeq[l + 1] = '\0';
            }
            nPh++;
        } else
            nOther++;
    }
    check(nPh == 15 && nOther == 2, "%d phonèmes rendus (%s…), %d autres repères (« 1 » au début, « 2 » à la fin ; attendu 15 et 2)", nPh, szSeq, nOther);
    free(p_x);
    R3SND_Update();
}

static void test_random_switch(void)
{
    const R3SB_Object *o = R3SB_p_stFind(3, 0x000d0041);
    int a_iCount[8] = {0}, iSilent = 0, i, j;
    R3SR_Sound s;

    printf("Aléatoire et commutateur\n");
    if (o == NULL || o->lClass != R3SB_CLS_RANDOM) {
        check(0, "aléatoire 3:000d0041 absent");
        return;
    }
    for (i = 0; i < 3000; i++) {
        R3SR_bResolve(0x000d0041, 0, 0.0f, &s);
        if (s.p_stWavRes == NULL) {
            iSilent++;
            continue;
        }
        for (j = 0; j < (int)o->u.stRandom.ulNbItems && j < 8; j++)
            if (s.p_stWavRes->stId.ulLo == o->u.stRandom.a_stItems[j].stRes.ulLo) {
                a_iCount[j]++;
                break;
            }
    }
    printf("  silence %.0f %% : tiré %.1f %%\n", 100.0 * o->u.stRandom.xNone, iSilent / 30.0);
    {
        int bOk = fabs(iSilent / 3000.0 - o->u.stRandom.xNone) < 0.04;

        for (j = 0; j < (int)o->u.stRandom.ulNbItems && j < 8; j++) {
            printf("  élément %d poids %.2f : tiré %.1f %%\n", j, o->u.stRandom.a_stItems[j].xWeight, a_iCount[j] / 30.0);
            bOk &= fabs(a_iCount[j] / 3000.0 - o->u.stRandom.a_stItems[j].xWeight) < 0.04;
        }
        check(bOk, "tirage pondéré conforme aux poids (à 4 points près)");
    }
    o = R3SB_p_stFind(3, 0x000c004c);
    if (o == NULL || o->lClass != R3SB_CLS_SWITCH) {
        check(0, "commutateur 3:000c004c absent");
        return;
    }
    {
        const R3SB_Item *p_stItem = &o->u.stSwitch.a_stItems[3];
        const R3SB_Item *p_stDef = NULL;
        R3SR_Sound s2;

        for (i = 0; i < (int)o->u.stSwitch.ulNbItems; i++)
            if (o->u.stSwitch.a_stItems[i].ulValue == o->u.stSwitch.ulDefault)
                p_stDef = &o->u.stSwitch.a_stItems[i];
        R3SR_bResolve(0x000c004c, (int32_t)p_stItem->ulValue, 0.0f, &s);
        R3SR_bResolve(0x000c004c, 9999, 0.0f, &s2);
        check(s.p_stWavRes != NULL && s.p_stWavRes->stId.ulLo == p_stItem->stRes.ulLo,
              "commutateur : valeur %u → ressource %08x", p_stItem->ulValue, p_stItem->stRes.ulLo);
        check(p_stDef != NULL && s2.p_stWavRes != NULL && s2.p_stWavRes->stId.ulLo == p_stDef->stRes.ulLo,
              "commutateur : valeur inconnue → défaut %u", o->u.stSwitch.ulDefault);
    }
}

static void render_frames(float *p_x, long n)
{
    long k;

    for (k = 0; k < n; k += 735) {           /* une image de jeu (60 i/s) : la partie suivante est préparée
                                              * EN: one game frame (60 fps): the next part is prepared */
        R3SND_SDL3_lRender(p_x + 2 * k, n - k < 735 ? n - k : 735);
        R3SND_Update();
    }
}

static void test_theme(void)
{
    R3SND_EventInfo stInfo;
    R3SND_Voice h;
    float *p_x;
    long k;
    double e = 0, xAB = 0, xAA = 0, xBB = 0;

    printf("Thèmes (programme GetNextPart exécuté, parties enchaînées)\n");
    check(R3SND_GetEventInfo(0x003b002f, &stInfo) && stInfo.bIsTheme && !stInfo.bLoop, "événement de thème (bIsTheme)");
    /* BALLMAP Play_MVt_Rm_01SnipeA : modèle à une partie et compteur (1) : jouée une fois, 8,6 s
     * EN: BALLMAP Play_MVt_Rm_01SnipeA: model with one part and counter (1): played once, 8.6 s */
    h = play(0x003b002f, 2, 0);
    p_x = calloc((size_t)RATE * 20u * 2u, sizeof(float));
    render_frames(p_x, RATE * 12);
    for (k = RATE * 4; k < RATE * 5; k++)
        e += (double)p_x[2 * k] * p_x[2 * k];
    check(e > 0.0 && R3SND_VoiceState(h) == R3SND_VOICE_ENDED,
          "MVt_Rm_01SnipeA (une partie, compteur 1) : audible à 4 s, fini à 12 s (partie de 8,6 s jouée une fois)");
    R3SND_StopVoice(h);
    /* MENUMAP Play_MIt_Mur_01Flight : introduction de 1,16 s puis 26 parties (états 2 à 27, retour à 2)
     * EN: MENUMAP Play_MIt_Mur_01Flight: 1.16 s intro then 26 parts (states 2 to 27, back to 2) */
    R3SND_LoadBank("menumap");
    R3SND_FinishLoad("THEMETEST");
    h = play(0x005b0000, 2, 0);
    render_frames(p_x, RATE * 20);
    for (k = RATE / 10; k < RATE / 10 + RATE; k++) {
        double a = p_x[2 * k], b = p_x[2 * (k + 51195)];   /* 1,16 s plus loin (25 471 images à 22 050 Hz)
                                                            * EN: 1.16 s further (25,471 frames at 22,050 Hz) */

        xAB += a * b;
        xAA += a * a;
        xBB += b * b;
    }
    e = 0;
    for (k = RATE * 19; k < RATE * 20; k++)
        e += (double)p_x[2 * k] * p_x[2 * k];
    check(R3SND_VoiceState(h) == R3SND_VOICE_PLAYING && e > 0.0, "MIt_Mur_01Flight : en cours et audible à 20 s");
    check(xAA > 0 && xBB > 0 && fabs(xAB / sqrt(xAA * xBB)) < 0.5,
          "MIt_Mur_01Flight : après l'introduction (1,16 s), une autre partie (corrélation %.2f)",
          xAA > 0 && xBB > 0 ? xAB / sqrt(xAA * xBB) : 0.0);
    R3SND_StopVoice(h);
    R3SND_SDL3_lRender(p_x, 512);
    R3SND_Update();
    /* gestionnaire de thème : un seul thème audible. Le même thème demandé deux fois (début d'Intro_10 : boucle
     * d'initialisation du niveau puis IA) : le second attend le fondu du premier (GetFadeLength 10 : 11 pas de
     * 100 ms), puis part ; arrêter le thème audible abandonne aussi celui qui attend (OnStop).
     * EN: theme manager: a single audible theme. The same theme requested twice (start of Intro_10: level
     * initialization loop then AI): the second waits for the fade of the first (GetFadeLength 10: 11 steps of
     * 100 ms), then starts; stopping the audible theme also drops the waiting one (OnStop). */
    {
        R3SND_Voice h1 = play(0x005b0000, 2, 0), h2 = play(0x005b0000, 2, 0), h3;

        render_frames(p_x, RATE / 2);
        check(R3SND_SDL3_iActiveVoices() == 1 && R3SND_VoiceState(h1) == R3SND_VOICE_PLAYING
                  && R3SND_VoiceState(h2) == R3SND_VOICE_PLAYING,
              "deux thèmes demandés : une seule voix mixée à 0,5 s, les deux « en cours » pour le jeu (%d voix)",
              R3SND_SDL3_iActiveVoices());
        render_frames(p_x, RATE);
        check(R3SND_SDL3_iActiveVoices() == 1 && R3SND_VoiceState(h1) == R3SND_VOICE_ENDED
                  && R3SND_VoiceState(h2) == R3SND_VOICE_PLAYING,
              "fondu (1,1 s) : le premier thème fini, le second audible à 1,5 s");
        h3 = play(0x005b0000, 2, 0);
        render_frames(p_x, RATE / 4);
        R3SND_StopVoice(h3);
        render_frames(p_x, RATE / 4);
        check(R3SND_SDL3_iActiveVoices() == 0 && R3SND_VoiceState(h2) == R3SND_VOICE_ENDED
                  && R3SND_VoiceState(h3) == R3SND_VOICE_ENDED,
              "arrêt du thème en attente pendant le fondu : plus aucun thème (OnStop)");
    }
    R3SND_UnloadBank("THEMETEST");
    free(p_x);
}

/* Partie de sortie (GetOutroPart) : SWAMP_60, événement 0x000a0024 → thème 0x000a0104 (17 parties, sortie
 * 0x000a0165). À l'arrêt : fini pour le jeu, la partie en cours va à son terme puis la sortie joue, puis plus rien ;
 * un thème demandé pendant la sortie attend sa fin (OnEndOutro).
 * EN: Outro part (GetOutroPart): SWAMP_60, event 0x000a0024 → theme 0x000a0104 (17 parts, outro 0x000a0165). At
 * stop: finished for the game, the current part runs to its end then the outro plays, then nothing more; a theme
 * requested during the outro waits for its end (OnEndOutro). */
static void test_theme_outro(void)
{
    R3SND_Voice h, h2;
    float *p_x = calloc((size_t)RATE * 2u * 2u, sizeof(float));   /* 2 s stéréo | EN: 2 s stereo */
    double e = 0;
    long k, lTenths;

    printf("Thème : partie de sortie (GetOutroPart)\n");
    R3SND_LoadBank("swamp_60");
    R3SND_FinishLoad("OUTROTEST");
    /* 1. sortie seule : durée jusqu'au silence | EN: 1. outro alone: duration until silence */
    h = play(0x000a0024, 2, 0);
    check(h != 0, "Swamp_60 0x000a0024 : thème lancé");
    render_frames(p_x, RATE * 2);
    R3SND_StopVoice(h);
    check(R3SND_VoiceState(h) == R3SND_VOICE_ENDED && R3SND_SDL3_iActiveVoices() == 1,
          "arrêté : fini pour le jeu, encore mixé (%d voix)", R3SND_SDL3_iActiveVoices());
    render_frames(p_x, RATE / 2);
    for (k = 0; k < RATE / 2; k++)
        e += (double)p_x[2 * k] * p_x[2 * k];
    check(e > 0.0, "audible 0,5 s après l'arrêt (la partie en cours continue)");
    for (lTenths = 5; lTenths < 1200 && R3SND_SDL3_iActiveVoices() > 0; lTenths++)
        render_frames(p_x, RATE / 10);
    check(lTenths < 1200, "partie en cours puis sortie jouées, puis silence : %.1f s après l'arrêt",
          (double)lTenths / 10.0);
    /* 2. thème demandé pendant la sortie : il attend sa fin
     * EN: 2. theme requested during the outro: it waits for its end */
    h = play(0x000a0024, 2, 0);
    render_frames(p_x, RATE * 2);
    R3SND_StopVoice(h);
    render_frames(p_x, RATE / 2);
    h2 = play(0x000a0024, 2, 0);
    render_frames(p_x, RATE / 10);
    check(R3SND_SDL3_iActiveVoices() == 1 && R3SND_VoiceState(h2) == R3SND_VOICE_PLAYING,
          "thème demandé pendant la sortie : « en cours » pour le jeu, en attente (une seule voix mixée)");
    for (k = 6; k < lTenths + 10; k++)
        render_frames(p_x, RATE / 10);
    render_frames(p_x, RATE);
    e = 0;
    for (k = 0; k < RATE; k++)
        e += (double)p_x[2 * k] * p_x[2 * k];
    check(R3SND_VoiceState(h2) == R3SND_VOICE_PLAYING && R3SND_SDL3_iActiveVoices() == 1 && e > 0.0,
          "après la sortie : le thème en attente est parti et s'entend");
    R3SND_StopAll();
    render_frames(p_x, RATE / 10);
    R3SND_UnloadBank("OUTROTEST");
    free(p_x);
}

/* Marqueurs musicaux : MENU_00 Play_MG_Skate (0x0065000f, parties MG_Skate_0?Ska* de 0,92 s, repères « MbackNNN »
 * en 0 et vers le milieu) : rendus comme sMarker, étiquette comprise, au rythme de la lecture ; un thème en attente
 * n'en rend aucun avant son départ.
 * EN: Music markers: MENU_00 Play_MG_Skate (0x0065000f, parts MG_Skate_0?Ska* of 0.92 s, markers "MbackNNN" at 0
 * and around the middle): rendered as sMarker, label included, at playback pace; a waiting theme renders none
 * before it starts. */
static void test_theme_markers(void)
{
    R3SND_Marker m;
    R3SND_Voice h, h2;
    float *p_x = calloc(735u * 2u, sizeof(float));
    long k, lFirst = -1, lLast = -1, lH2First = -1, lHEnd = -1;
    int nMusic = 0, nOther = 0, nBadLabel = 0, nForeign = 0;

    printf("Marqueurs musicaux (MENU_00 Play_MG_Skate, repères MbackNNN toutes les 0,46 s)\n");
    R3SND_LoadBank("menu_00");
    R3SND_FinishLoad("MARKTEST");
    while (R3SND_PollMarker(&m))
        ;
    h = play(0x0065000f, 2, 0);
    check(h != 0, "Play_MG_Skate lancé");
    for (k = 0; k < RATE * 8; k += 735) {
        R3SND_SDL3_lRender(p_x, 735);
        R3SND_Update();
        while (R3SND_PollMarker(&m)) {
            if (m.lKind != R3SND_MARKER_MUSIC) {
                nOther++;
                continue;
            }
            if (m.hVoice != h)
                nForeign++;
            if (strncmp(m.szLabel, "Mback", 5) != 0)
                nBadLabel++;
            if (lFirst < 0)
                lFirst = k;
            lLast = k;
            nMusic++;
        }
    }
    check(nMusic >= 16 && nOther == 0 && nForeign == 0 && nBadLabel == 0,
          "%d marqueurs musicaux en 8 s (attendu 17 ou 18), %d autres, %d d'une autre voix, %d sans « Mback »", nMusic,
          nOther, nForeign, nBadLabel);
    if (nMusic > 1) {
        double x = (double)(lLast - lFirst) / (double)(nMusic - 1) / (double)RATE;

        check(x > 0.40 && x < 0.50, "intervalle moyen %.3f s (attendu ≈ 0,46 s)", x);
    }
    /* thème demandé pendant le premier : en attente (fin de partie ou fondu), muet ; ses repères viennent après
     * EN: theme requested during the first: waiting (end of part or fade), silent; its markers come after */
    h2 = play(0x0065000f, 2, 0);
    for (k = 0; k < RATE * 3; k += 735) {
        R3SND_SDL3_lRender(p_x, 735);
        R3SND_Update();
        if (lHEnd < 0 && R3SND_VoiceState(h) == R3SND_VOICE_ENDED)
            lHEnd = k;
        while (R3SND_PollMarker(&m))
            if (m.lKind == R3SND_MARKER_MUSIC && m.hVoice == h2 && lH2First < 0)
                lH2First = k;
    }
    check(lHEnd >= 0 && lH2First >= lHEnd, "thème en attente : premier marqueur à %.2f s, après la fin du premier "
          "thème (%.2f s)", (double)lH2First / RATE, (double)lHEnd / RATE);
    R3SND_StopVoice(h2);
    R3SND_SDL3_lRender(p_x, 512);
    R3SND_Update();
    while (R3SND_PollMarker(&m))
        ;
    R3SND_UnloadBank("MARKTEST");
    free(p_x);
}

/* 3D seule : hélice à 6 m à droite (balance), puis à 36 m (atténuation à mi-chemin de 8 → 64 m), puis inaudible
 * EN: 3D alone: propeller at 6 m to the right (pan), then at 36 m (attenuation halfway from 8 → 64 m), then
 * inaudible */
static double energy(const float *p_x, long n, int c)
{
    double e = 0;
    long k;

    for (k = 0; k < n; k++)
        e += (double)p_x[2 * k + c] * p_x[2 * k + c];
    return e;
}

static void test_3d(void)
{
    R3SND_Listener stL;
    R3SND_EventInfo stInfo;
    R3SND_PlayDesc d;
    R3SND_Voice h;
    float *p_x = calloc(RATE * 2u, sizeof(float));
    double eL, eR, eNear, eFar;

    printf("3D (Play_RSb_Slide01, drapeaux 0x1d, auditeur à l'origine, avant +Y, haut +Z)\n");
    memset(&stL, 0, sizeof stL);
    stL.stFront.xY = 1.0f;
    stL.stUp.xZ = 1.0f;
    R3SND_SetListener(0, &stL);
    R3SND_SetListenerCount(1);
    R3SND_GetEventInfo(0x000b0014, &stInfo);
    memset(&d, 0, sizeof d);
    d.ulEventId = 0x000b0014;
    d.ulResId = stInfo.ulResId;
    d.xPitchCoef = 1.0f;
    d.b3D = 1;
    d.st3D.bAudible = 1;
    d.st3D.stPosition.xX = 6.0f;
    d.st3D.xRollOffStart = 8.0f;
    d.st3D.xRollOffEnd = 64.0f;
    h = R3SND_Play(&d);
    R3SND_SDL3_lRender(p_x, RATE / 2);
    eL = energy(p_x, RATE / 2, 0);
    eR = energy(p_x, RATE / 2, 1);
    check(eL < 1e-9 && eR > 0, "à droite (6 m, dans la saturation) : gauche %.2g, droite %.3g", eL, eR);
    R3SND_SetPan(0);
    R3SND_Update();
    R3SND_SDL3_lRender(p_x, RATE / 2);
    eL = energy(p_x + RATE / 4 * 2, RATE / 4, 0);
    eR = energy(p_x + RATE / 4 * 2, RATE / 4, 1);
    check(fabs(eL - eR) < 1e-6 * eR, "panoramique coupé (R3SND_SetPan(0)) : G = D");
    R3SND_SetPan(1);
    /* mesures sur des départs identiques (le son n'est pas stationnaire) : 2 m puis 36 m devant
     * EN: measurements on identical starts (the sound is not stationary): 2 m then 36 m ahead */
    R3SND_StopVoice(h);
    R3SND_SDL3_lRender(p_x, 512);
    d.st3D.stPosition.xX = 0.0f;
    d.st3D.stPosition.xY = 2.0f;
    h = R3SND_Play(&d);
    R3SND_SDL3_lRender(p_x, RATE / 2);
    eNear = energy(p_x + RATE / 4 * 2, RATE / 4, 1);
    R3SND_StopVoice(h);
    R3SND_SDL3_lRender(p_x, 512);
    d.st3D.stPosition.xY = 36.0f;
    h = R3SND_Play(&d);
    R3SND_SDL3_lRender(p_x, RATE / 2);
    eFar = energy(p_x + RATE / 4 * 2, RATE / 4, 1);
    check(fabs(eFar / eNear - 0.25) < 0.02, "36 m devant : énergie × %.3f (gain 0,5 → 0,25 attendu)", eFar / eNear);
    d.st3D.bAudible = 0;
    R3SND_SetVoice3D(h, &d.st3D);
    R3SND_SDL3_lRender(p_x, RATE / 2);
    check(energy(p_x + RATE / 4 * 2, RATE / 4, 1) == 0.0 && R3SND_VoiceState(h) == R3SND_VOICE_PLAYING,
          "hors de portée (bAudible = 0) : muet mais toujours en cours");
    /* plancher de l'objet (int2dB de ucRollOffFlag) : gain 0,5 au-delà de la distance de fond
     * EN: floor of the object (int2dB of ucRollOffFlag): gain 0.5 beyond the far distance */
    d.st3D.bAudible = 1;
    d.st3D.stPosition.xY = 100.0f;
    d.st3D.xRollOffMinGain = 0.5f;
    R3SND_StopVoice(h);
    R3SND_SDL3_lRender(p_x, 512);
    h = R3SND_Play(&d);
    R3SND_SDL3_lRender(p_x, RATE / 2);
    eFar = energy(p_x + RATE / 4 * 2, RATE / 4, 1);
    check(fabs(eFar / eNear - 0.25) < 0.02, "100 m, plancher 0,5 : énergie × %.3f (0,25 attendu)", eFar / eNear);
    d.st3D.xRollOffMinGain = 0.0f;
    R3SND_StopVoice(h);
    R3SND_SDL3_lRender(p_x, 512);
    /* son sans drapeau 8 (RSb_Helico01, 0x15) : ni atténuation par la distance (CWavResObj::f_vSet2DParams)
     * EN: sound without flag 8 (RSb_Helico01, 0x15): no distance attenuation (CWavResObj::f_vSet2DParams) */
    R3SND_GetEventInfo(0x000b0000, &stInfo);
    d.ulEventId = 0x000b0000;
    d.ulResId = stInfo.ulResId;
    d.st3D.stPosition.xX = 0.0f;
    d.st3D.stPosition.xY = 2.0f;
    h = R3SND_Play(&d);
    R3SND_SDL3_lRender(p_x, RATE / 2);
    eNear = energy(p_x + RATE / 4 * 2, RATE / 4, 1);
    R3SND_StopVoice(h);
    R3SND_SDL3_lRender(p_x, 512);
    d.st3D.stPosition.xY = 100.0f;
    h = R3SND_Play(&d);
    R3SND_SDL3_lRender(p_x, RATE / 2);
    eFar = energy(p_x + RATE / 4 * 2, RATE / 4, 1);
    check(eNear > 0 && fabs(eFar / eNear - 1.0) < 0.02, "sans drapeau 8 (0x15), 100 m : énergie × %.3f (1 attendu)",
          eNear > 0 ? eFar / eNear : 0.0);
    R3SND_StopVoice(h);
    R3SND_SDL3_lRender(p_x, 512);
    R3SND_SetListenerCount(0);
    R3SND_Update();
    free(p_x);
}

static void test_mix(void)
{
    static const struct {
        uint32_t ulEvent;
        int32_t lBus;
        float xStart;                         /* s */
        int b3D;
        float xX;
        const char *szName;
    } a_stList[] = {
        {0x003b002f, 2, 0.0f, 0, 0, "thème MVt_Rm_01SnipeA (musique)"},
        {0x000b0000, 0, 0.5f, 1, 6.0f, "RSb_Helico01 (boucle, 3D à droite, 6 m)"},
        {0x000d0004, 1, 1.0f, 0, 0, "VOr_RmPant01 (aléatoire)"},
        {0x000c0000, 0, 1.5f, 1, -3.0f, "SWs_RmRight (commutateur, 3D à gauche)"},
        {0x000d0046, 1, 2.0f, 0, 0, "VO_RmSpeWin02 (multilingue)"},
        {0x003b003d, 2, 3.0f, 0, 0, "MJ_RmDeath01 (jingle ADPCM stéréo)"},
        {0x00550002, 0, 4.0f, 0, 0, "OI_ForceFistCan (PCM stéréo, OI_WheelFistCan)"},
        {0x0047002f, 1, 6.0f, 0, 0, "VD_ME00_Murf_01_01 (dialogue)"},
        {0x00550000, 4, 9.0f, 0, 0, "OI_PickUp01"},
    };
    const long lTotal = RATE * 14;
    float *p_x = calloc((size_t)lTotal * 2u, sizeof(float));
    R3SND_Listener stL;
    R3SND_Voice a_h[16];
    size_t i;
    long t = 0, lClip;
    double xPeak = 0.0;
    int b;

    printf("Mixage d'une liste d'événements (14 s, bus à -3 dB, 3D)\n");
    for (b = 0; b < 5; b++)
        R3SND_SetBusVolume(b, -3.0f);
    memset(&stL, 0, sizeof stL);
    stL.stFront.xY = 1.0f;
    stL.stUp.xZ = 1.0f;
    R3SND_SetListener(0, &stL);
    R3SND_SetListenerCount(1);
    for (i = 0; i < sizeof a_stList / sizeof a_stList[0]; i++) {
        long lAt = (long)(a_stList[i].xStart * RATE);
        R3SND_EventInfo stInfo;
        R3SND_PlayDesc d;

        R3SND_SDL3_lRender(p_x + 2 * t, lAt - t);
        R3SND_Update();
        t = lAt;
        R3SND_GetEventInfo(a_stList[i].ulEvent, &stInfo);
        memset(&d, 0, sizeof d);
        d.ulEventId = a_stList[i].ulEvent;
        d.ulResId = stInfo.ulResId;
        d.lBus = a_stList[i].lBus;
        d.lSwitch = 5;
        d.xPitchCoef = 1.0f;
        d.b3D = (uint8_t)a_stList[i].b3D;
        d.st3D.bAudible = 1;
        d.st3D.stPosition.xX = a_stList[i].xX;
        d.st3D.stPosition.xY = 2.0f;
        d.st3D.xRollOffStart = 8.0f;
        d.st3D.xRollOffEnd = 64.0f;
        a_h[i] = R3SND_Play(&d);
        printf("  %5.1f s  %-45s voix %s\n", a_stList[i].xStart, a_stList[i].szName, a_h[i] ? "créée" : "REFUSÉE");
        g_iChecks++;
        if (!a_h[i])
            g_iFails++;
    }
    while (t < lTotal) {
        long n = lTotal - t > 4410 ? 4410 : lTotal - t;

        R3SND_SDL3_lRender(p_x + 2 * t, n);
        R3SND_Update();
        t += n;
    }
    for (t = 0; t < 2 * lTotal; t++)
        if (fabs(p_x[t]) > xPeak)
            xPeak = fabs(p_x[t]);
    lClip = write_mix("mixage.wav", p_x, lTotal);
    check(lClip == 0 && xPeak < 1.0, "pas de saturation : crête %.3f (%.1f dBFS), %ld échantillons écrêtés", xPeak,
          20.0 * log10(xPeak > 0 ? xPeak : 1e-9), lClip);
    check(R3SND_VoiceState(a_h[1]) == R3SND_VOICE_PLAYING && R3SND_VoiceState(a_h[0]) == R3SND_VOICE_ENDED,
          "boucle encore en cours à 14 s, thème d'une partie (8,6 s) fini");
    check(R3SND_VoiceState(a_h[8]) == R3SND_VOICE_ENDED, "OI_PickUp01 (1,19 s) fini à 14 s");
    R3SND_StopAll();
    R3SND_SDL3_lRender(p_x, 512);
    R3SND_Update();
    check(R3SND_SDL3_iActiveVoices() == 0, "arrêt général : plus aucune voix");
    for (b = 0; b < 5; b++)
        R3SND_SetBusVolume(b, 0.0f);
    R3SND_SetListenerCount(0);
    free(p_x);
}

static int test_dummy(const char *szDir)
{
    R3SND_InitParams p = {44100, 2, 16};
    R3SND_Voice h;
    uint64_t t0, t1;
    int iOk;

    printf("Périphérique SDL « %s » (sans haut-parleur)\n", getenv("SDL_AUDIO_DRIVER") ? getenv("SDL_AUDIO_DRIVER") : "?");
    iOk = R3SND_Init(&p);
    check(iOk == 1, "R3SND_Init : périphérique ouvert");
    R3SND_AddDataDirectory(szDir);
    R3SND_BeginDataLoad("Rayman3");
    R3SND_LoadBank("fixe");
    R3SND_FinishLoad("fixe");
    t0 = SDL_GetTicksNS();
    h = play(0x00550000, 0, 0);                /* OI_PickUp01 : 26 284 images à 22 050 Hz = 1,192 s
                                                * EN: OI_PickUp01: 26,284 frames at 22,050 Hz = 1.192 s */
    while (R3SND_VoiceState(h) != R3SND_VOICE_ENDED && SDL_GetTicksNS() - t0 < 5000000000ull) {
        R3SND_Update();
        SDL_Delay(5);
    }
    t1 = SDL_GetTicksNS();
    check(R3SND_VoiceState(h) == R3SND_VOICE_ENDED, "voix finie par le rappel audio en %.3f s (son : 1,192 s)",
          (double)(t1 - t0) / 1e9);
    R3SND_Shutdown();
    printf("%d vérifications, %d échecs\n", g_iChecks, g_iFails);
    return g_iFails;
}

int main(int argc, char **argv)
{
    R3SND_InitParams p = {44100, 2, 16};
    int bPC = argc > 4 && strcmp(argv[4], "--pc") == 0;

    if (argc < 4) {
        fprintf(stderr, "usage : sndtest DOSSIER_SON REFERENCES SORTIE [--pc|--dummy]\n");
        return 2;
    }
    if (argc > 4 && strcmp(argv[4], "--dummy") == 0)
        return test_dummy(argv[1]);
    g_szRefDir = argv[2];
    g_szOutDir = argv[3];
    setenv("R3_SOUND_SDL3_OFFLINE", "1", 1);
    setenv("R3_SOUND_LANG", "fr", 1);
    check(R3SND_Init(&p) == 0, "R3SND_Init hors ligne (0 : aucun périphérique)");
    test_banks(argv[1], bPC);
    compare_isolated("Son PCM mono 11 025 Hz", 0x000b0033, "RS_HelicoStart01.wav", 0.0f, 0);
    compare_isolated("Son PCM stéréo 22 050 Hz", 0x00550002, "OI_WheelFistCan.wav", 0.0f, 0);
    compare_isolated("Son ADPCM stéréo M/S 22 050 Hz, -3,03 dB", 0x003b003d, "MJ_RmDeath01.wav", -3.03f, 0);
    compare_isolated("Voix ADPCM mono, multilingue (fr)", 0x000d0046, "VO_RmSpeWin02_fr.wav", -3.03f, 0);
    R3SND_SetLanguage("en");
    compare_isolated("Voix ADPCM mono, multilingue (en)", 0x000d0046, "VO_RmSpeWin02_en.wav", -3.03f, 0);
    R3SND_SetLanguage("fr");
    R3SND_Update();
    test_loop_pause_stop();
    test_markers();
    test_random_switch();
    test_theme();
    test_theme_outro();
    test_theme_markers();
    test_3d();
    test_mix();
    R3SND_Shutdown();
    printf("%d vérifications, %d échecs\n", g_iChecks, g_iFails);
    return g_iFails;
}
