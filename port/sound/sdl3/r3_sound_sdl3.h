/*
 * port/sound/sdl3/r3_sound_sdl3.h — extensions du dorsal SDL3 pour les tests (tools/sound/sndtest.c).
 *
 * Mode hors ligne : R3_SOUND_SDL3_OFFLINE=1 avant R3SND_Init. Aucun périphérique n'est ouvert ; le mixage est
 * tiré par R3SND_SDL3_lRender (même mixeur que le rappel de SDL). Sans ce mode, si aucun périphérique ne s'ouvre,
 * le dorsal mixe dans le vide au rythme de l'horloge à chaque R3SND_Update : les voix finissent quand même.
 *
 * Variables d'environnement du dorsal :
 *   R3_SOUND_SDL3_OFFLINE=1  mode hors ligne (ci-dessus) ;
 *   R3_SOUND_LANG=fr         langue des voix au départ (« en » sinon) ;
 *   R3_SOUND_3D=1            demande la 3D à la colle (positions des objets par les rappels du jeu ; désactivé par
 *                            défaut : les superobjets tronqués à 32 bits plantent en 64 bits, docs/son_usnd.md) ;
 *   R3_SOUND_STATS=1         comptes à l'arrêt ; parties de thème préparées, pauses et arrêts des thèmes.
 */
#ifndef R3_SOUND_SDL3_H
#define R3_SOUND_SDL3_H

/* Mixe lFrames images stéréo (flottants entrelacés, ±1) ; rend lFrames, ou 0 hors du mode hors ligne. */
long R3SND_SDL3_lRender(float *p_xOut, long lFrames);

/* Nombre de voix en cours de mixage (tests) */
int R3SND_SDL3_iActiveVoices(void);

#endif
