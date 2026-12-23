/*
 * ubiadpcm.c — décodeur de référence de l'ADPCM Ubisoft 4 bits (classe TAdpcm d'usnd, Rayman 3, Data.hst).
 *
 * Reprise de my_g721_dec_mac_nonASM (0x210370), unpack_input_mac (0x210220), Decoder (0x20f900) et
 * GetDataSample (0x20e680) du fragment Mac 1.0.2 ; tables relevées dans ses données (0x1b278…0x1b538).
 * Format : docs/son_banques.md. Ce fichier sert à tools/sound/hxread.py (ctypes) et de base au dorsal SDL3.
 *
 * Bloc « data » : en-tête de 48 octets, puis des trames de N sous-trames (N = subframes_per_frame) ; chaque trame
 * commence par un en-tête de 52 octets par canal (état du codeur) ; chaque sous-trame contient
 * codes × 4 / 8 + 1 octets. Tout est petit-boutiste.
 *
 * EN: ubiadpcm.c — reference decoder of Ubisoft's 4-bit ADPCM (usnd's TAdpcm class, Rayman 3, Data.hst).
 *
 * Ported from my_g721_dec_mac_nonASM (0x210370), unpack_input_mac (0x210220), Decoder (0x20f900) and
 * GetDataSample (0x20e680) of the Mac 1.0.2 fragment; tables read in its data (0x1b278…0x1b538).
 * Format: docs/son_banques.md. This file serves tools/sound/hxread.py (ctypes) and as a base for the SDL3
 * backend.
 *
 * "data" block: 48-byte header, then frames of N subframes (N = subframes_per_frame); each frame starts with a
 * 52-byte header per channel (encoder state); each subframe contains codes × 4 / 8 + 1 bytes. Everything is
 * little-endian.
 */
#include <stdint.h>
#include <string.h>

typedef struct UBIADPCM_tdstState {
    int32_t lStep, lSez1, lSez2;
    int16_t wA1, wA2, a_wB[4], wSr1, wSr2, a_wDq[5];
} UBIADPCM_tdstState;

static const int32_t g_a_lStep4[9] = {-100000000, 8, 269, 425, 545, 645, 745, 850, -1536};
static const int32_t g_a_lAdapt4[9] = {-1536, 2314, 5243, 8192, 14336, 25354, 45445, 143626, -100000000};
static const int32_t g_a_lMant[33] = {1024, 1031, 1053, 1076, 1099, 1123, 1148, 1172, 1198, 1224, 1251, 1278, 1306,
                                      1334, 1363, 1393, 1423, 1454, 1485, 1518, 1551, 1584, 1619, 1654, 1690, 1726,
                                      1764, 1802, 1841, 1881, 1922, 1964, 2007};

static uint32_t u32le(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
static int16_t s16le(const uint8_t *p) { return (int16_t)(p[0] | (p[1] << 8)); }
static int sgn(int32_t x) { return x < 0 ? -1 : 1; }

static void LoadState(UBIADPCM_tdstState *s, const uint8_t *h)
{
    int i;
    s->lStep = (int32_t)u32le(h + 4); s->lSez1 = (int32_t)u32le(h + 8); s->lSez2 = (int32_t)u32le(h + 12);
    s->wA1 = s16le(h + 16); s->wA2 = s16le(h + 18);
    for (i = 0; i < 4; i++) s->a_wB[i] = s16le(h + 24 + 2 * i);
    s->wSr1 = s16le(h + 32); s->wSr2 = s16le(h + 34);
    for (i = 0; i < 5; i++) s->a_wDq[i] = s16le(h + 40 + 2 * i);
}

/* même état que l'en-tête (le 5e dq n'est pas toujours écrit par le codeur : il n'est pas comparé)
 * EN: same state as the header (the 5th dq is not always written by the encoder: it is not compared) */
static int SameState(const UBIADPCM_tdstState *a, const UBIADPCM_tdstState *b)
{
    return a->lStep == b->lStep && a->lSez1 == b->lSez1 && a->lSez2 == b->lSez2 && a->wA1 == b->wA1 &&
           a->wA2 == b->wA2 && !memcmp(a->a_wB, b->a_wB, sizeof a->a_wB) && a->wSr1 == b->wSr1 &&
           a->wSr2 == b->wSr2 && !memcmp(a->a_wDq, b->a_wDq, 4 * sizeof(int16_t));
}

/* un code de 4 bits → un échantillon (valeur entière ; l'appelant la tronque à 16 bits)
 * EN: a 4-bit code → a sample (integer value; the caller truncates it to 16 bits) */
static int32_t DecodeCode(int iCode, UBIADPCM_tdstState *s)
{
    int d = iCode - 7, ad = d < 0 ? -d : d, k;
    int32_t se = (s->wA1 * s->wSr1 + s->wA2 * s->wSr2) >> 10;
    int32_t sez = (s->a_wB[0] * s->a_wDq[0] + s->a_wB[1] * s->a_wDq[1] + s->a_wB[2] * s->a_wDq[2] +
                   s->a_wB[3] * s->a_wDq[3]) >> 10;
    int32_t y = s->lStep + g_a_lStep4[ad], e = y >> 8, dq = 0, sr, st, p;
    if (e > 0) {
        int32_t m = (y - (e << 8)) >> 3;
        dq = d >= 0 ? (g_a_lMant[m] << e) >> 10 : ((2 << (e - 1)) * -g_a_lMant[m]) >> 10;
    }
    sr = sez + dq + se;
    st = (s->lStep * 246 + g_a_lAdapt4[ad]) >> 8;
    s->lStep = st < 271 ? 271 : (st > 2560 ? 2560 : st);
    p = (int16_t)dq + sez;
    memmove(s->a_wDq + 1, s->a_wDq, 4 * sizeof(int16_t));
    s->a_wDq[0] = (int16_t)dq;
    s->wSr2 = s->wSr1; s->wSr1 = (int16_t)sr;
    if (p != 0) {
        int pk0 = sgn(p), pk1 = sgn(s->a_wDq[1] + s->lSez1), r25 = sgn(s->a_wDq[0] + sez), pk2 = sgn(s->a_wDq[2] + s->lSez2);
        int32_t fa1;
        s->wA1 = (int16_t)((255 * s->wA1 + 3072 * pk1 * pk0) >> 8);
        fa1 = 4 * s->wA1; fa1 = fa1 < -2048 ? -2048 : (fa1 > 2048 ? 2048 : fa1);
        s->wA2 = (int16_t)((254 * s->wA2 + 2 * ((pk0 << 10) * pk2 - pk1 * (fa1 * r25))) >> 8);
    } else {
        s->wA1 = (int16_t)((255 * s->wA1) >> 8); s->wA2 = (int16_t)((254 * s->wA2) >> 8);
    }
    if (s->wA2 > 768) s->wA2 = 768; else if (s->wA2 < -768) s->wA2 = -768;
    if (s->wA1 > 960 - s->wA2) s->wA1 = (int16_t)(960 - s->wA2);   /* borne basse de l'original : sans effet
                                                                    * EN: low bound of the original: no effect */
    s->lSez2 = s->lSez1; s->lSez1 = sez;
    for (k = 0; k < 4; k++) {
        int32_t v = 255 * s->a_wB[k] + (sgn(s->a_wDq[0]) << 11) * sgn(s->a_wDq[k + 1]);
        v = v > 32767 ? 32767 : (v < -32768 ? -32768 : v);
        s->a_wB[k] = (int16_t)(v >> 8);
    }
    return sr;
}

/* codes d'une sous-trame : mots de 32 bits petit-boutistes lus depuis le bit de poids fort ; un mot final de r
 * octets est pris dans les r octets de poids fort du mot de 4 octets qui commence là (lecture permise par l'octet
 * de réserve), puis les octets suivants tels quels ; lAvail : octets de la sous-trame (au-delà : zéros).
 * EN: codes of a subframe: little-endian 32-bit words read from the most significant bit; a final word of r bytes
 * is taken from the r most significant bytes of the 4-byte word starting there (read allowed by the spare
 * byte), then the following bytes as is; lAvail: bytes of the subframe (beyond: zeros). */
static void Unpack(const uint8_t *pIn, long lAvail, int nCodes, uint8_t *a_ucCodes)
{
    long nb = (long)nCodes * 4 >> 3, full = nb & ~3L, i, p = 0;
    uint8_t stream[2048 + 8];
    uint8_t w[4];
    int j;
    for (i = 0; i < full; i += 4)
        for (j = 0; j < 4; j++) stream[p++] = pIn[i + 3 - j];
    if (nb > full) {
        for (j = 0; j < 4; j++) w[j] = (full + j < lAvail) ? pIn[full + j] : 0;
        for (j = 0; j < nb - full; j++) stream[p++] = w[3 - j];
    }
    /* au-delà : octets bruts (dernier code d'un nombre impair de codes)
     * EN: beyond: raw bytes (last code of an odd number of codes) */
    for (j = 0; j < 4; j++) stream[p++] = (nb + j < lAvail) ? pIn[nb + j] : 0;
    for (i = 0; i < nCodes; i++) a_ucCodes[i] = (i & 1) ? (stream[i >> 1] & 15) : (stream[i >> 1] >> 4);
}

/* Décode un bloc entier. Rend le nombre d'int16 écrits (échantillons × canaux) ou < 0 ; *p_lMismatch : nombre
 * d'en-têtes de trame (après le premier) différents de l'état du décodeur.
 * EN: Decodes a whole block. Returns the number of int16 written (samples × channels) or < 0; *p_lMismatch: number
 * of frame headers (after the first) differing from the decoder state. */
long UBIADPCM_lDecode(const uint8_t *pData, long lSize, int16_t *pOut, long lCap, long *p_lMismatch)
{
    uint32_t ulSig, ulSamples, ulSub, ulLast, ulCps, ulSpf, ulMidSide, ulBits, ulMode, ulCh, i, c, n;
    UBIADPCM_tdstState a_stState[2], stTmp;
    int16_t a_wFirst[2] = {0, 0};
    uint8_t a_ucCodes[4096];
    long p = 48, lOut = 0;
    if (lSize < 48) return -1;
    ulSig = u32le(pData); ulSamples = u32le(pData + 4); ulSub = u32le(pData + 8); ulLast = u32le(pData + 12);
    ulCps = u32le(pData + 16); ulSpf = u32le(pData + 20); ulMidSide = u32le(pData + 28); ulBits = u32le(pData + 36);
    ulMode = u32le(pData + 40); ulCh = u32le(pData + 44);
    (void)ulSamples;
    if (ulSig != 8 || ulBits != 4 || ulMode != 1 || ulCh < 1 || ulCh > 2 || ulCps > 4096 || ulSpf == 0) return -2;
    if (p_lMismatch) *p_lMismatch = 0;
    for (i = 0; i < ulSub; i++) {
        long nb;
        if (i % ulSpf == 0) {
            if (p + 52 * (long)ulCh > lSize) return -3;
            for (c = 0; c < ulCh; c++) {
                if (i == 0) {
                    LoadState(&a_stState[c], pData + p + 52 * c);
                    a_wFirst[c] = (int16_t)u32le(pData + p + 52 * c + 8);
                } else if (p_lMismatch) {
                    LoadState(&stTmp, pData + p + 52 * c);
                    if (!SameState(&stTmp, &a_stState[c])) ++*p_lMismatch;
                }
            }
            p += 52 * ulCh;
        }
        n = i < ulSub - 1 ? ulCps : ulLast;
        nb = ((long)n * 4 >> 3) + 1;
        if (p + nb - 1 > lSize) return -4;
        Unpack(pData + p, nb, (int)n, a_ucCodes);   /* au-delà de la sous-trame : zéros (l original lit un reste de tampon)
                                                     * EN: beyond the subframe: zeros (the original reads a buffer
                                                     * leftover) */
        p += nb;
        if (lOut + (long)n > lCap) return -5;
        if (ulCh == 1) {
            for (c = 0; c < n; c++) pOut[lOut++] = (int16_t)DecodeCode(a_ucCodes[c], &a_stState[0]);
        } else {
            for (c = 0; c + 1 < n; c += 2) {
                int32_t m = (int16_t)DecodeCode(a_ucCodes[c], &a_stState[0]);
                int32_t sd = (int16_t)DecodeCode(a_ucCodes[c + 1], &a_stState[1]);
                int32_t l = ulMidSide ? m + sd : m, r = ulMidSide ? m - sd : sd;
                pOut[lOut++] = (int16_t)(l > 32767 ? 32767 : (l < -32768 ? -32768 : l));
                pOut[lOut++] = (int16_t)(r > 32767 ? 32767 : (r < -32768 ? -32768 : r));
            }
        }
    }
    for (c = 0; c < ulCh && (long)c < lOut; c++) pOut[c] = a_wFirst[c];
    return lOut;
}

/* Contrôles de vraisemblance (hxread.py mesure) : a_dOut = {saturés (±32767/-32768), crête, efficace,
 * rapport d'énergie de la différence première sur l'énergie du signal (≈ 2 pour un bruit blanc, bien plus petit
 * pour un son réel échantillonné largement)}, canal par canal puis cumulé.
 * EN: Plausibility checks (hxread.py mesure): a_dOut = {saturated (±32767/-32768), peak, RMS, ratio of the energy
 * of the first difference to the energy of the signal (≈ 2 for white noise, much smaller for a real,
 * oversampled sound)}, channel by channel then cumulated. */
void UBIADPCM_vStats(const int16_t *pS, long lN, int iCh, double *a_dOut)
{
    double e = 0, ed = 0;
    long i, sat = 0;
    int peak = 0;
    for (i = 0; i < lN; i++) {
        int v = pS[i], a = v < 0 ? -v : v;
        if (v >= 32767 || v <= -32768) sat++;
        if (a > peak) peak = a;
        e += (double)v * v;
        if (i >= iCh) { double d = (double)v - pS[i - iCh]; ed += d * d; }
    }
    a_dOut[0] = (double)sat; a_dOut[1] = peak; a_dOut[2] = lN ? __builtin_sqrt(e / lN) : 0; a_dOut[3] = e > 0 ? ed / e : 0;
}
