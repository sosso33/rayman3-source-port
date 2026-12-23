/*
 * port/sound/common/r3snd_dec.h — décodeurs en flux des sons de Rayman 3 : PCM 16 bits (Data.hos) et Ubi ADPCM
 * 4 bits (Data.hst, classe TAdpcm d'usnd). Bibliothèque C standard seulement.
 *
 * Le décodeur ADPCM reprend tools/sound/ubiadpcm.c (identique bit à bit au code d'origine émulé) mais décode une
 * sous-trame (1 536 codes) à la fois : l'état est gardé entre deux lectures, la mémoire est fixe et le coût est
 * réparti sur la lecture. Les octets compressés sont en mémoire (R3SB_p_ucAcquireWave) : aucune entrée-sortie ici,
 * le décodeur peut tourner dans le fil audio.
 *
 * Sortie : int16 entrelacés (canaux du son : 1 ou 2). Pour l'ADPCM stéréo M/S, G = sat(M + S), D = sat(M − S).
 *
 * EN: port/sound/common/r3snd_dec.h — streaming decoders of the Rayman 3 sounds: 16-bit PCM (Data.hos) and 4-bit
 * Ubi ADPCM (Data.hst, TAdpcm class of usnd). Standard C library only.
 *
 * The ADPCM decoder takes up tools/sound/ubiadpcm.c (bit-for-bit identical to the emulated original code) but
 * decodes one subframe (1536 codes) at a time: the state is kept between two reads, memory is fixed and the
 * cost is spread over playback. The compressed bytes are in memory (R3SB_p_ucAcquireWave): no I/O here, the
 * decoder can run in the audio thread.
 *
 * Output: interleaved int16 (channels of the sound: 1 or 2). For M/S stereo ADPCM, L = sat(M + S),
 * R = sat(M − S).
 */
#ifndef R3SND_DEC_H
#define R3SND_DEC_H

#include <stdint.h>

#define R3SD_C_ulMaxCodes 4096u           /* codes par sous-trame admis (1 536 dans les données)
                                           * EN: allowed codes per subframe (1536 in the data) */

typedef struct R3SD_AdpcmState {
    int32_t lStep, lSez1, lSez2;
    int16_t wA1, wA2, a_wB[4], wSr1, wSr2, a_wDq[5];
} R3SD_AdpcmState;

typedef struct R3SD_Decoder {
    int32_t lCodec;                       /* R3SB_CODEC_PCM ou R3SB_CODEC_UBIADPCM
                                           * EN: R3SB_CODEC_PCM or R3SB_CODEC_UBIADPCM */
    uint32_t ulChannels;
    const uint8_t *p_ucData;
    uint32_t ulSize;
    uint32_t ulFrames;                    /* échantillons par canal | EN: samples per channel */
    uint32_t ulFramePos;                  /* prochain échantillon rendu (par canal)
                                           * EN: next sample returned (per channel) */
    /* ADPCM */
    uint32_t ulNbSub, ulLastCodes, ulCodesPerSub, ulSubPerFrame, bMidSide;
    uint32_t ulSub;                       /* prochaine sous-trame | EN: next subframe */
    uint32_t ulBytePos;                   /* position dans le bloc | EN: position in the chunk */
    R3SD_AdpcmState a_stState[2];
    int16_t a_wFirst[2];
    int16_t a_wBuf[R3SD_C_ulMaxCodes];    /* sous-trame décodée (valeurs entrelacées)
                                           * EN: decoded subframe (interleaved values) */
    uint32_t ulBufLen, ulBufPos;          /* en valeurs | EN: in values */
    int32_t lError;
} R3SD_Decoder;

/* Ouvre un bloc « data » ; 1 si le format est admis. ulChannels : celui de « fmt » (vérifié pour l'ADPCM).
 * EN: Opens a "data" chunk; 1 if the format is supported. ulChannels: that of "fmt" (checked for ADPCM). */
int R3SD_bOpen(R3SD_Decoder *p_stDec, int32_t lCodec, uint32_t ulChannels, const uint8_t *p_ucData, uint32_t ulSize);
void R3SD_vRewind(R3SD_Decoder *p_stDec);
/* Rend jusqu'à lFrames échantillons par canal (entrelacés) ; moins à la fin du son, 0 ensuite (ou en erreur).
 * EN: Returns up to lFrames samples per channel (interleaved); fewer at the end of the sound, 0 afterwards (or on
 * error). */
long R3SD_lRead(R3SD_Decoder *p_stDec, int16_t *p_wOut, long lFrames);

/* Décodage complet (tests, référence) : rend le nombre de valeurs écrites ou < 0.
 * EN: Full decoding (tests, reference): returns the number of values written or < 0. */
long R3SD_lDecodeAll(int32_t lCodec, uint32_t ulChannels, const uint8_t *p_ucData, uint32_t ulSize, int16_t *p_wOut,
                     long lCap);

#endif
