/*
 * port/sound/common/r3snd_res.h — résolution d'un événement de son (docs/son_banques.md §4) :
 *   événement (genre 1) → ressource (genre 3) : son (langue), tirage aléatoire (ou silence), commutateur (matériau),
 *   programme (thème) → données d'un son (CPCWaveFileIdObj), gain en dB, boucle, facteur de lecture.
 * Bibliothèque C standard seulement. Tirages par un générateur propre (reproductible, R3SR_vSeed).
 */
#ifndef R3SND_RES_H
#define R3SND_RES_H

#include <stdint.h>

#include "r3snd_bank.h"

typedef struct R3SR_EventDesc {
    int32_t lType;                        /* type d'usnd (0 jouer, 1 arrêter…) */
    float xSemaphore;
    uint32_t ulResId;                     /* mot bas de la ressource (genre 3) */
    uint8_t bIsTheme;                     /* ressource = programme « OnIsTheme » */
    uint8_t bLoop;                        /* au moins un son atteignable boucle */
} R3SR_EventDesc;

/* Description d'un événement (genre 1, mot bas) ; 0 si inconnu */
int R3SR_bDescribeEvent(uint32_t ulEventId, R3SR_EventDesc *p_stDesc);

typedef struct R3SR_Sound {
    const R3SB_Object *p_stWave;          /* CPCWaveFileIdObj ; NULL : silence (tirage « rien », ressource vide) */
    const R3SB_Object *p_stWavRes;        /* CPCWavResData choisi */
    float xGainDb;                        /* son + données + aléatoire */
    float xPitch;                         /* facteur de lecture (aléa de l'événement) */
    uint8_t bLoop;
    uint8_t bTheme;                       /* ressource programme : première partie, en boucle (repli de l'étape 1) */
    const R3SB_Object *p_stProgram;       /* programme du thème (r3snd_theme : parties enchaînées par le dorsal) */
} R3SR_Sound;

/* Langue des voix (« fr », « en », « de », « es », « it ») : choix dans les sons multilingues */
void R3SR_vSetLanguage(const char *szCode);
const char *R3SR_szGetLanguage(void);
void R3SR_vSeed(uint32_t ulSeed);

/* Ressource (genre 3, mot bas) jouée par un événement ; lSwitch : valeur du commutateur (0 : défaut) ;
 * xEventRandom : aléa de l'événement (0 : aucun). 1 si résolu (éventuellement en silence), 0 si inconnue. */
int R3SR_bResolve(uint32_t ulResId, int32_t lSwitch, float xEventRandom, R3SR_Sound *p_stOut);

/* Même chose pour un événement : sa ressource et son aléa. */
int R3SR_bResolveEvent(uint32_t ulEventId, int32_t lSwitch, R3SR_Sound *p_stOut);

#endif
