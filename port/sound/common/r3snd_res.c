/*
 * port/sound/common/r3snd_res.c — résolution des événements (voir r3snd_res.h).
 *
 * Reprise de CEventResData::mfn_bPlay (0x1e4aa0) pour ce qui est relu : commutateur résolu par sa valeur (sinon la
 * valeur par défaut), aléa tiré comme 1 + aléa × (2·rand() − 32767) / 32767 (au moins 1e-7) et appliqué comme
 * facteur de lecture (hauteur : incertain, voir docs/son_banques.md §8). Tirage pondéré d'un aléatoire avec sa part
 * de silence. Volume : son (CPCWavResData) + données (CPCWaveFileIdObj) + premier flottant de l'aléatoire (−3,04 dB
 * sur 83 objets ; sens supposé).
 *
 * EN: port/sound/common/r3snd_res.c — event resolution (see r3snd_res.h).
 *
 * Takes up CEventResData::mfn_bPlay (0x1e4aa0) as far as it has been read: switch resolved by its value
 * (otherwise the default value), random spread drawn as 1 + spread × (2·rand() − 32767) / 32767 (at least 1e-7)
 * and applied as playback factor (pitch: uncertain, see docs/son_banques.md §8). Weighted draw of a random one
 * with its share of silence. Volume: sound (CPCWavResData) + data (CPCWaveFileIdObj) + first float of the
 * random one (−3.04 dB on 83 objects; meaning assumed).
 */
#include <string.h>

#include "r3snd_res.h"

#define R3SR_C_lMaxDepth 8

static char r3sr_szLanguage[4] = "en";
static uint32_t r3sr_ulRand = 0x2545F491u;

void R3SR_vSetLanguage(const char *szCode)
{
    if (szCode != NULL && szCode[0] != '\0' && szCode[1] != '\0') {
        r3sr_szLanguage[0] = (char)(szCode[0] | 0x20);
        r3sr_szLanguage[1] = (char)(szCode[1] | 0x20);
        r3sr_szLanguage[2] = '\0';
    }
}

const char *R3SR_szGetLanguage(void)
{
    return r3sr_szLanguage;
}

void R3SR_vSeed(uint32_t ulSeed)
{
    r3sr_ulRand = ulSeed ? ulSeed : 1u;
}

/* 0..32767, comme rand() de la bibliothèque de l'original | EN: 0..32767, like rand() of the original's library */
static int32_t r3sr_lRand(void)
{
    r3sr_ulRand = r3sr_ulRand * 1103515245u + 12345u;
    return (int32_t)((r3sr_ulRand >> 16) & 0x7FFFu);
}

static const R3SB_Object *r3sr_p_stRes(R3SB_UUID stId)
{
    return R3SB_p_stFindId(stId);
}

static int r3sr_bLoops(const R3SB_Object *o, int iDepth)
{
    uint32_t i;

    if (o == NULL || iDepth > R3SR_C_lMaxDepth)
        return 0;
    switch (o->lClass) {
    case R3SB_CLS_WAVRES:
        return (o->u.stWavRes.ucFlags & R3SB_WAVRES_LOOP) != 0;
    case R3SB_CLS_RANDOM:
        for (i = 0; i < o->u.stRandom.ulNbItems; i++)
            if (r3sr_bLoops(r3sr_p_stRes(o->u.stRandom.a_stItems[i].stRes), iDepth + 1))
                return 1;
        return 0;
    case R3SB_CLS_SWITCH:
        for (i = 0; i < o->u.stSwitch.ulNbItems; i++)
            if (r3sr_bLoops(r3sr_p_stRes(o->u.stSwitch.a_stItems[i].stRes), iDepth + 1))
                return 1;
        return 0;
    default:
        return 0;                         /* thème : sa fin n'arrive que par un arrêt
                                           * EN: theme: it only ends by a stop */
    }
}

int R3SR_bDescribeEvent(uint32_t ulEventId, R3SR_EventDesc *p_stDesc)
{
    const R3SB_Object *o = R3SB_p_stFind(1, ulEventId), *r;

    if (o == NULL || o->lClass != R3SB_CLS_EVENT)
        return 0;
    memset(p_stDesc, 0, sizeof *p_stDesc);
    p_stDesc->lType = (int32_t)o->u.stEvent.ulType;
    p_stDesc->xSemaphore = o->u.stEvent.xSemaphore;
    p_stDesc->ulResId = o->u.stEvent.stRes.ulLo;
    r = r3sr_p_stRes(o->u.stEvent.stRes);
    p_stDesc->bIsTheme = (uint8_t)(r != NULL && r->lClass == R3SB_CLS_PROGRAM && r->u.stProgram.bIsTheme);
    p_stDesc->bLoop = (uint8_t)r3sr_bLoops(r, 0);
    return 1;
}

static int r3sr_bResolveObj(const R3SB_Object *o, int32_t lSwitch, R3SR_Sound *p_stOut, int iDepth)
{
    uint32_t i;

    if (o == NULL || iDepth > R3SR_C_lMaxDepth)
        return 0;
    switch (o->lClass) {
    case R3SB_CLS_WAVRES: {
        const R3SB_WavRes *w = &o->u.stWavRes;
        R3SB_UUID stWave = w->stWave;
        const R3SB_Object *p_stWave;

        for (i = 0; i < w->ulNbLangs; i++)
            if (strcmp(w->a_stLangs[i].szCode, r3sr_szLanguage) == 0) {
                stWave = w->a_stLangs[i].stWave;
                break;
            }
        p_stWave = R3SB_p_stFindId(stWave);
        if (p_stWave == NULL || p_stWave->lClass != R3SB_CLS_WAVEFILE)
            return 0;
        p_stOut->p_stWavRes = o;
        p_stOut->p_stWave = p_stWave;
        p_stOut->xGainDb += w->xVolumeDb + p_stWave->u.stWave.xVolumeDb;
        p_stOut->bLoop = (uint8_t)(p_stOut->bLoop || (w->ucFlags & R3SB_WAVRES_LOOP));
        return 1;
    }
    case R3SB_CLS_RANDOM: {
        const R3SB_Random *r = &o->u.stRandom;
        float xTotal = r->xNone > 0.0f ? r->xNone : 0.0f, xPick;

        for (i = 0; i < r->ulNbItems; i++)
            if (r->a_stItems[i].xWeight > 0.0f)
                xTotal += r->a_stItems[i].xWeight;
        p_stOut->xGainDb += r->xF04;
        if (xTotal <= 0.0f || r->ulNbItems == 0)
            return 1;                     /* silence */
        xPick = (float)r3sr_lRand() / 32768.0f * xTotal;
        if (r->xNone > 0.0f) {
            if (xPick < r->xNone)
                return 1;                 /* tirage « rien » | EN: "nothing" draw */
            xPick -= r->xNone;
        }
        for (i = 0; i < r->ulNbItems; i++) {
            float w = r->a_stItems[i].xWeight > 0.0f ? r->a_stItems[i].xWeight : 0.0f;

            if (xPick < w || i == r->ulNbItems - 1)
                return r3sr_bResolveObj(r3sr_p_stRes(r->a_stItems[i].stRes), lSwitch, p_stOut, iDepth + 1);
            xPick -= w;
        }
        return 1;
    }
    case R3SB_CLS_SWITCH: {
        const R3SB_Switch *s = &o->u.stSwitch;
        const R3SB_Item *p_stDefault = NULL;

        for (i = 0; i < s->ulNbItems; i++) {
            if ((int32_t)s->a_stItems[i].ulValue == lSwitch)
                return r3sr_bResolveObj(r3sr_p_stRes(s->a_stItems[i].stRes), lSwitch, p_stOut, iDepth + 1);
            if (s->a_stItems[i].ulValue == s->ulDefault)
                p_stDefault = &s->a_stItems[i];
        }
        if (p_stDefault == NULL && s->ulNbItems > 0)
            p_stDefault = &s->a_stItems[0];
        return p_stDefault != NULL ? r3sr_bResolveObj(r3sr_p_stRes(p_stDefault->stRes), lSwitch, p_stOut, iDepth + 1)
                                   : 1;
    }
    case R3SB_CLS_PROGRAM:
        /* Repli : la première partie (premier lien de l'index) en boucle, jusqu'à l'arrêt ; sans partie : silence.
         * Le dorsal qui sait exécuter le programme (r3snd_theme) part de p_stProgram et enchaîne les parties.
         * EN: Fallback: the first part (first link of the index) looping, until stopped; without a part: silence. A
         * backend
         * that can execute the program (r3snd_theme) starts from p_stProgram and chains the parts. */
        p_stOut->bTheme = 1;
        if (p_stOut->p_stProgram == NULL)
            p_stOut->p_stProgram = o;
        if (o->ulNbLinks == 0)
            return 1;
        if (!r3sr_bResolveObj(r3sr_p_stRes(o->a_stLinks[0]), lSwitch, p_stOut, iDepth + 1))
            return 1;
        p_stOut->bLoop = 1;
        return 1;
    default:
        return 0;
    }
}

int R3SR_bResolve(uint32_t ulResId, int32_t lSwitch, float xEventRandom, R3SR_Sound *p_stOut)
{
    memset(p_stOut, 0, sizeof *p_stOut);
    p_stOut->xPitch = 1.0f;
    if (xEventRandom != 0.0f) {
        float x = 1.0f + xEventRandom * (float)(2 * r3sr_lRand() - 32767) / 32767.0f;

        p_stOut->xPitch = x < 1e-7f ? 1e-7f : x;
    }
    if (!r3sr_bResolveObj(R3SB_p_stFind(3, ulResId), lSwitch, p_stOut, 0)) {
        p_stOut->p_stWave = NULL;
        return 0;
    }
    return 1;
}

int R3SR_bResolveEvent(uint32_t ulEventId, int32_t lSwitch, R3SR_Sound *p_stOut)
{
    const R3SB_Object *o = R3SB_p_stFind(1, ulEventId);

    if (o == NULL || o->lClass != R3SB_CLS_EVENT)
        return 0;
    return R3SR_bResolve(o->u.stEvent.stRes.ulLo, lSwitch, o->u.stEvent.ulType == 0 ? o->u.stEvent.xRandom : 0.0f,
                         p_stOut);
}
