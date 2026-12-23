/*
 * port/sound/common/r3snd_res.h — résolution d'un événement de son (docs/son_banques.md §4) :
 *   événement (genre 1) → ressource (genre 3) : son (langue), tirage aléatoire (ou silence), commutateur (matériau),
 *   programme (thème) → données d'un son (CPCWaveFileIdObj), gain en dB, boucle, facteur de lecture.
 * Bibliothèque C standard seulement. Tirages par un générateur propre (reproductible, R3SR_vSeed).
 *
 * EN: port/sound/common/r3snd_res.h — resolution of a sound event (docs/son_banques.md §4):
 *   event (kind 1) → resource (kind 3): sound (language), random draw (or silence), switch (material), program
 *   (theme) → data of a sound (CPCWaveFileIdObj), gain in dB, loop, playback factor.
 * Standard C library only. Draws by its own generator (reproducible, R3SR_vSeed).
 */
#ifndef R3SND_RES_H
#define R3SND_RES_H

#include <stdint.h>

#include "r3snd_bank.h"

typedef struct R3SR_EventDesc {
    int32_t lType;                        /* type d'usnd (0 jouer, 1 arrêter…) | EN: usnd type (0 play, 1 stop…) */
    float xSemaphore;
    uint32_t ulResId;                     /* mot bas de la ressource (genre 3)
                                           * EN: low word of the resource (kind 3) */
    uint8_t bIsTheme;                     /* ressource = programme « OnIsTheme » | EN: resource = "OnIsTheme" program */
    uint8_t bLoop;                        /* au moins un son atteignable boucle
                                           * EN: at least one reachable sound loops */
} R3SR_EventDesc;

/* Description d'un événement (genre 1, mot bas) ; 0 si inconnu
 * EN: Description of an event (kind 1, low word); 0 if unknown */
int R3SR_bDescribeEvent(uint32_t ulEventId, R3SR_EventDesc *p_stDesc);

typedef struct R3SR_Sound {
    const R3SB_Object *p_stWave;          /* CPCWaveFileIdObj ; NULL : silence (tirage « rien », ressource vide)
                                           * EN: CPCWaveFileIdObj; NULL: silence ("nothing" draw, empty resource) */
    const R3SB_Object *p_stWavRes;        /* CPCWavResData choisi | EN: chosen CPCWavResData */
    float xGainDb;                        /* son + données + aléatoire | EN: sound + data + random */
    float xPitch;                         /* facteur de lecture (aléa de l'événement)
                                           * EN: playback factor (random spread of the event) */
    uint8_t bLoop;
    uint8_t bTheme;                       /* ressource programme : première partie, en boucle (repli de l'étape 1)
                                           * EN: program resource: first part, looped (step 1 fallback) */
    const R3SB_Object *p_stProgram;       /* programme du thème (r3snd_theme : parties enchaînées par le dorsal)
                                           * EN: theme program (r3snd_theme: parts chained by the backend) */
} R3SR_Sound;

/* Langue des voix (« fr », « en », « de », « es », « it ») : choix dans les sons multilingues
 * EN: Voice language ("fr", "en", "de", "es", "it"): choice among multilingual sounds */
void R3SR_vSetLanguage(const char *szCode);
const char *R3SR_szGetLanguage(void);
void R3SR_vSeed(uint32_t ulSeed);

/* Ressource (genre 3, mot bas) jouée par un événement ; lSwitch : valeur du commutateur (0 : défaut) ;
 * xEventRandom : aléa de l'événement (0 : aucun). 1 si résolu (éventuellement en silence), 0 si inconnue.
 * EN: Resource (kind 3, low word) played by an event; lSwitch: switch value (0: default);
 * xEventRandom: the event's randomness (0: none). 1 if resolved (possibly to silence), 0 if unknown. */
int R3SR_bResolve(uint32_t ulResId, int32_t lSwitch, float xEventRandom, R3SR_Sound *p_stOut);

/* Même chose pour un événement : sa ressource et son aléa. | EN: Same for an event: its resource and its randomness. */
int R3SR_bResolveEvent(uint32_t ulEventId, int32_t lSwitch, R3SR_Sound *p_stOut);

#endif
