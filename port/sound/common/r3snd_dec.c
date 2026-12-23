/*
 * port/sound/common/r3snd_dec.c — décodeurs PCM et Ubi ADPCM en flux (voir r3snd_dec.h, docs/son_banques.md §3).
 *
 * Partie ADPCM reprise de tools/sound/ubiadpcm.c : my_g721_dec_mac_nonASM (0x210370), unpack_input_mac (0x210220),
 * Decoder (0x20f900) et GetDataSample (0x20e680) du fragment Mac 1.0.2.
 *
 * EN: port/sound/common/r3snd_dec.c — streaming PCM and Ubi ADPCM decoders (see r3snd_dec.h,
 * docs/son_banques.md §3).
 *
 * ADPCM part taken from tools/sound/ubiadpcm.c: my_g721_dec_mac_nonASM (0x210370), unpack_input_mac (0x210220),
 * Decoder (0x20f900) and GetDataSample (0x20e680) of the Mac 1.0.2 fragment.
 */
#include <string.h>

#include "r3snd_bank.h"
#include "r3snd_dec.h"

static const int32_t r3sd_a_lStep4[9] = {-100000000, 8, 269, 425, 545, 645, 745, 850, -1536};
static const int32_t r3sd_a_lAdapt4[9] = {-1536, 2314, 5243, 8192, 14336, 25354, 45445, 143626, -100000000};
static const int32_t r3sd_a_lMant[33] = {1024, 1031, 1053, 1076, 1099, 1123, 1148, 1172, 1198, 1224, 1251,
                                         1278, 1306, 1334, 1363, 1393, 1423, 1454, 1485, 1518, 1551, 1584,
                                         1619, 1654, 1690, 1726, 1764, 1802, 1841, 1881, 1922, 1964, 2007};

static uint32_t r3sd_ulLe32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int16_t r3sd_wLe16(const uint8_t *p)
{
    return (int16_t)(uint16_t)(p[0] | (p[1] << 8));
}

static int r3sd_iSign(int32_t x)
{
    return x < 0 ? -1 : 1;
}

/* état d'un canal : copie de l'en-tête de canal de 52 octets
 * EN: state of a channel: copy of the 52-byte channel header */
static void r3sd_vLoadState(R3SD_AdpcmState *s, const uint8_t *h)
{
    int i;

    s->lStep = (int32_t)r3sd_ulLe32(h + 4);
    s->lSez1 = (int32_t)r3sd_ulLe32(h + 8);
    s->lSez2 = (int32_t)r3sd_ulLe32(h + 12);
    s->wA1 = r3sd_wLe16(h + 16);
    s->wA2 = r3sd_wLe16(h + 18);
    for (i = 0; i < 4; i++)
        s->a_wB[i] = r3sd_wLe16(h + 24 + 2 * i);
    s->wSr1 = r3sd_wLe16(h + 32);
    s->wSr2 = r3sd_wLe16(h + 34);
    for (i = 0; i < 5; i++)
        s->a_wDq[i] = r3sd_wLe16(h + 40 + 2 * i);
}

/* un code de 4 bits → un échantillon (valeur entière ; l'appelant la tronque à 16 bits)
 * EN: a 4-bit code → a sample (integer value; the caller truncates it to 16 bits) */
static int32_t r3sd_lDecodeCode(int iCode, R3SD_AdpcmState *s)
{
    int d = iCode - 7, ad = d < 0 ? -d : d, k;
    int32_t se = (s->wA1 * s->wSr1 + s->wA2 * s->wSr2) >> 10;
    int32_t sez = (s->a_wB[0] * s->a_wDq[0] + s->a_wB[1] * s->a_wDq[1] + s->a_wB[2] * s->a_wDq[2]
                   + s->a_wB[3] * s->a_wDq[3]) >> 10;
    int32_t y = s->lStep + r3sd_a_lStep4[ad], e = y >> 8, dq = 0, sr, st, p;

    if (e > 0) {
        int32_t m = (y - (e << 8)) >> 3;

        dq = d >= 0 ? (r3sd_a_lMant[m] << e) >> 10 : ((2 << (e - 1)) * -r3sd_a_lMant[m]) >> 10;
    }
    sr = sez + dq + se;
    st = (s->lStep * 246 + r3sd_a_lAdapt4[ad]) >> 8;
    s->lStep = st < 271 ? 271 : (st > 2560 ? 2560 : st);
    p = (int16_t)dq + sez;
    memmove(s->a_wDq + 1, s->a_wDq, 4 * sizeof(int16_t));
    s->a_wDq[0] = (int16_t)dq;
    s->wSr2 = s->wSr1;
    s->wSr1 = (int16_t)sr;
    if (p != 0) {
        int pk0 = r3sd_iSign(p), pk1 = r3sd_iSign(s->a_wDq[1] + s->lSez1), r25 = r3sd_iSign(s->a_wDq[0] + sez);
        int pk2 = r3sd_iSign(s->a_wDq[2] + s->lSez2);
        int32_t fa1;

        s->wA1 = (int16_t)((255 * s->wA1 + 3072 * pk1 * pk0) >> 8);
        fa1 = 4 * s->wA1;
        fa1 = fa1 < -2048 ? -2048 : (fa1 > 2048 ? 2048 : fa1);
        s->wA2 = (int16_t)((254 * s->wA2 + 2 * ((pk0 * 1024) * pk2 - pk1 * (fa1 * r25))) >> 8);
    } else {
        s->wA1 = (int16_t)((255 * s->wA1) >> 8);
        s->wA2 = (int16_t)((254 * s->wA2) >> 8);
    }
    if (s->wA2 > 768)
        s->wA2 = 768;
    else if (s->wA2 < -768)
        s->wA2 = -768;
    if (s->wA1 > 960 - s->wA2)
        s->wA1 = (int16_t)(960 - s->wA2);   /* borne basse de l'original : sans effet
                                             * EN: low bound of the original: no effect */
    s->lSez2 = s->lSez1;
    s->lSez1 = sez;
    for (k = 0; k < 4; k++) {
        int32_t v = 255 * s->a_wB[k] + (r3sd_iSign(s->a_wDq[0]) * 2048) * r3sd_iSign(s->a_wDq[k + 1]);

        v = v > 32767 ? 32767 : (v < -32768 ? -32768 : v);
        s->a_wB[k] = (int16_t)(v >> 8);
    }
    return sr;
}

/* codes d'une sous-trame (unpack_input_mac) : mots de 32 bits petit-boutistes lus depuis le bit de poids fort ;
 * mot final incomplet pris dans les octets de poids fort du mot de 4 octets qui commence là, puis octets bruts ;
 * lAvail : octets lisibles (au-delà : zéros ; l'original lit un reste de tampon)
 * EN: codes of a subframe (unpack_input_mac): little-endian 32-bit words read from the most significant bit;
 * incomplete final word taken from the high-order bytes of the 4-byte word that starts there, then raw bytes;
 * lAvail: readable bytes (beyond: zeros; the original reads a buffer leftover) */
static void r3sd_vUnpack(const uint8_t *pIn, long lAvail, int nCodes, uint8_t *a_ucCodes)
{
    long nb = (long)nCodes * 4 >> 3, full = nb & ~3L, i, p = 0;
    uint8_t stream[R3SD_C_ulMaxCodes / 2 + 16];
    uint8_t w[4];
    int j;

    for (i = 0; i < full; i += 4)
        for (j = 0; j < 4; j++)
            stream[p++] = pIn[i + 3 - j];
    if (nb > full) {
        for (j = 0; j < 4; j++)
            w[j] = (full + j < lAvail) ? pIn[full + j] : 0;
        for (j = 0; j < nb - full; j++)
            stream[p++] = w[3 - j];
    }
    for (j = 0; j < 4; j++)
        stream[p++] = (nb + j < lAvail) ? pIn[nb + j] : 0;
    for (i = 0; i < nCodes; i++)
        a_ucCodes[i] = (uint8_t)((i & 1) ? (stream[i >> 1] & 15) : (stream[i >> 1] >> 4));
}

/* sous-trame suivante → a_wBuf ; 0 à la fin ou en erreur | EN: next subframe → a_wBuf; 0 at the end or on error */
static int r3sd_bNextSubframe(R3SD_Decoder *d)
{
    uint8_t a_ucCodes[R3SD_C_ulMaxCodes];
    uint32_t n, c, i = d->ulSub;
    long nb, lAvail;

    d->ulBufLen = d->ulBufPos = 0;
    if (d->lError || i >= d->ulNbSub)
        return 0;
    if (i % d->ulSubPerFrame == 0) {
        /* en-tête de trame : état du codeur ; chargé seulement pour la première (les suivants : points de reprise)
         * EN: frame header: codec state; loaded only for the first (the following ones: restart points) */
        if ((uint64_t)d->ulBytePos + 52u * d->ulChannels > d->ulSize) {
            d->lError = -3;
            return 0;
        }
        if (i == 0)
            for (c = 0; c < d->ulChannels; c++) {
                r3sd_vLoadState(&d->a_stState[c], d->p_ucData + d->ulBytePos + 52 * c);
                d->a_wFirst[c] = (int16_t)r3sd_ulLe32(d->p_ucData + d->ulBytePos + 52 * c + 8);
            }
        d->ulBytePos += 52u * d->ulChannels;
    }
    n = i < d->ulNbSub - 1 ? d->ulCodesPerSub : d->ulLastCodes;
    if (n > R3SD_C_ulMaxCodes) {
        d->lError = -2;
        return 0;
    }
    nb = ((long)n * 4 >> 3) + 1;
    if ((long)d->ulBytePos + nb - 1 > (long)d->ulSize) {
        d->lError = -4;
        return 0;
    }
    lAvail = (long)d->ulSize - (long)d->ulBytePos;
    r3sd_vUnpack(d->p_ucData + d->ulBytePos, lAvail < nb ? lAvail : nb, (int)n, a_ucCodes);
    d->ulBytePos += (uint32_t)nb;
    if (d->ulChannels == 1) {
        for (c = 0; c < n; c++)
            d->a_wBuf[d->ulBufLen++] = (int16_t)r3sd_lDecodeCode(a_ucCodes[c], &d->a_stState[0]);
    } else {
        for (c = 0; c + 1 < n; c += 2) {
            int32_t m = (int16_t)r3sd_lDecodeCode(a_ucCodes[c], &d->a_stState[0]);
            int32_t sd = (int16_t)r3sd_lDecodeCode(a_ucCodes[c + 1], &d->a_stState[1]);
            int32_t l = d->bMidSide ? m + sd : m, r = d->bMidSide ? m - sd : sd;

            d->a_wBuf[d->ulBufLen++] = (int16_t)(l > 32767 ? 32767 : (l < -32768 ? -32768 : l));
            d->a_wBuf[d->ulBufLen++] = (int16_t)(r > 32767 ? 32767 : (r < -32768 ? -32768 : r));
        }
    }
    /* GetDataSample : 1er échantillon de chaque canal remplacé par le mot +8 du premier en-tête
     * EN: GetDataSample: 1st sample of each channel replaced by word +8 of the first header */
    if (i == 0)
        for (c = 0; c < d->ulChannels && c < d->ulBufLen; c++)
            d->a_wBuf[c] = d->a_wFirst[c];
    d->ulSub++;
    return 1;
}

void R3SD_vRewind(R3SD_Decoder *d)
{
    d->ulFramePos = 0;
    d->ulSub = 0;
    d->ulBytePos = 48;
    d->ulBufLen = d->ulBufPos = 0;
}

int R3SD_bOpen(R3SD_Decoder *d, int32_t lCodec, uint32_t ulChannels, const uint8_t *p_ucData, uint32_t ulSize)
{
    memset(d, 0, sizeof *d);
    d->lCodec = lCodec;
    d->p_ucData = p_ucData;
    d->ulSize = ulSize;
    d->ulChannels = ulChannels;
    if (p_ucData == NULL || ulChannels < 1 || ulChannels > 2)
        return 0;
    if (lCodec == R3SB_CODEC_PCM) {
        d->ulFrames = ulSize / (2u * ulChannels);
        return 1;
    }
    if (lCodec != R3SB_CODEC_UBIADPCM || ulSize < 48)
        return 0;
    /* en-tête de 48 octets : signature 8, valeurs, sous-trames, codes de la dernière, codes par sous-trame,
     * sous-trames par trame, …, M/S (+0x1c), …, bits (+0x24), mode (+0x28), canaux (+0x2c)
     * EN: 48-byte header: signature 8, values, subframes, codes of the last one, codes per subframe, subframes per
     * frame, …, M/S (+0x1c), …, bits (+0x24), mode (+0x28), channels (+0x2c) */
    if (r3sd_ulLe32(p_ucData) != 8 || r3sd_ulLe32(p_ucData + 36) != 4 || r3sd_ulLe32(p_ucData + 40) != 1
        || r3sd_ulLe32(p_ucData + 44) != ulChannels)
        return 0;
    d->ulFrames = r3sd_ulLe32(p_ucData + 4) / ulChannels;
    d->ulNbSub = r3sd_ulLe32(p_ucData + 8);
    d->ulLastCodes = r3sd_ulLe32(p_ucData + 12);
    d->ulCodesPerSub = r3sd_ulLe32(p_ucData + 16);
    d->ulSubPerFrame = r3sd_ulLe32(p_ucData + 20);
    d->bMidSide = r3sd_ulLe32(p_ucData + 28);
    if (d->ulSubPerFrame == 0 || d->ulCodesPerSub > R3SD_C_ulMaxCodes || d->ulLastCodes > R3SD_C_ulMaxCodes)
        return 0;
    R3SD_vRewind(d);
    return 1;
}

long R3SD_lRead(R3SD_Decoder *d, int16_t *p_wOut, long lFrames)
{
    long lDone = 0;
    uint32_t ch = d->ulChannels;

    if (d->lCodec == R3SB_CODEC_PCM) {
        long lLeft = (long)d->ulFrames - (long)d->ulFramePos, i;
        const uint8_t *p;

        if (lFrames > lLeft)
            lFrames = lLeft;
        if (lFrames <= 0)
            return 0;
        p = d->p_ucData + (size_t)d->ulFramePos * 2u * ch;
        for (i = 0; i < lFrames * (long)ch; i++)
            p_wOut[i] = r3sd_wLe16(p + 2 * i);
        d->ulFramePos += (uint32_t)lFrames;
        return lFrames;
    }
    while (lDone < lFrames) {
        uint32_t ulAvail, ulTake;

        if (d->ulBufPos >= d->ulBufLen && !r3sd_bNextSubframe(d))
            break;
        ulAvail = (d->ulBufLen - d->ulBufPos) / ch;
        ulTake = (uint32_t)(lFrames - lDone) < ulAvail ? (uint32_t)(lFrames - lDone) : ulAvail;
        memcpy(p_wOut + lDone * (long)ch, d->a_wBuf + d->ulBufPos, (size_t)ulTake * ch * sizeof(int16_t));
        d->ulBufPos += ulTake * ch;
        lDone += ulTake;
    }
    d->ulFramePos += (uint32_t)lDone;
    return lDone;
}

long R3SD_lDecodeAll(int32_t lCodec, uint32_t ulChannels, const uint8_t *p_ucData, uint32_t ulSize, int16_t *p_wOut,
                     long lCap)
{
    static R3SD_Decoder s_stDec;          /* gros tampon : pas sur la pile | EN: large buffer: not on the stack */
    long lTotal = 0, n;

    if (!R3SD_bOpen(&s_stDec, lCodec, ulChannels, p_ucData, ulSize))
        return -1;
    while ((n = R3SD_lRead(&s_stDec, p_wOut + lTotal, (lCap - lTotal) / (long)ulChannels)) > 0)
        lTotal += n * (long)ulChannels;
    return s_stDec.lError ? s_stDec.lError : lTotal;
}
