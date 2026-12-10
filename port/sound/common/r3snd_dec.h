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
 */
#ifndef R3SND_DEC_H
#define R3SND_DEC_H

#include <stdint.h>

#define R3SD_C_ulMaxCodes 4096u           /* codes par sous-trame admis (1 536 dans les données) */

typedef struct R3SD_AdpcmState {
    int32_t lStep, lSez1, lSez2;
    int16_t wA1, wA2, a_wB[4], wSr1, wSr2, a_wDq[5];
} R3SD_AdpcmState;

typedef struct R3SD_Decoder {
    int32_t lCodec;                       /* R3SB_CODEC_PCM ou R3SB_CODEC_UBIADPCM */
    uint32_t ulChannels;
    const uint8_t *p_ucData;
    uint32_t ulSize;
    uint32_t ulFrames;                    /* échantillons par canal */
    uint32_t ulFramePos;                  /* prochain échantillon rendu (par canal) */
    /* ADPCM */
    uint32_t ulNbSub, ulLastCodes, ulCodesPerSub, ulSubPerFrame, bMidSide;
    uint32_t ulSub;                       /* prochaine sous-trame */
    uint32_t ulBytePos;                   /* position dans le bloc */
    R3SD_AdpcmState a_stState[2];
    int16_t a_wFirst[2];
    int16_t a_wBuf[R3SD_C_ulMaxCodes];    /* sous-trame décodée (valeurs entrelacées) */
    uint32_t ulBufLen, ulBufPos;          /* en valeurs */
    int32_t lError;
} R3SD_Decoder;

/* Ouvre un bloc « data » ; 1 si le format est admis. ulChannels : celui de « fmt » (vérifié pour l'ADPCM). */
int R3SD_bOpen(R3SD_Decoder *p_stDec, int32_t lCodec, uint32_t ulChannels, const uint8_t *p_ucData, uint32_t ulSize);
void R3SD_vRewind(R3SD_Decoder *p_stDec);
/* Rend jusqu'à lFrames échantillons par canal (entrelacés) ; moins à la fin du son, 0 ensuite (ou en erreur). */
long R3SD_lRead(R3SD_Decoder *p_stDec, int16_t *p_wOut, long lFrames);

/* Décodage complet (tests, référence) : rend le nombre de valeurs écrites ou < 0. */
long R3SD_lDecodeAll(int32_t lCodec, uint32_t ulChannels, const uint8_t *p_ucData, uint32_t ulSize, int16_t *p_wOut,
                     long lCap);

#endif
