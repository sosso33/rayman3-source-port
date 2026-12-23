/*
 * port/sound/common/r3snd_theme.h — thèmes musicaux : exécution du gestionnaire « GetNextPart » des programmes de
 * thème (CProgramResData « OnIsTheme », docs/son_banques.md §4.3) par une petite machine virtuelle.
 *
 * Portée (étape 2, minimum) : la section d'initialisation et le gestionnaire GetNextPart, tels qu'ils sortent du
 * modèle commun aux 803 thèmes des données (Mac et PC) : affectations, comparaisons entières, sauts, pile, uuid
 * de ressource et création d'un objet son (appel intégré 4). Le gestionnaire de thème lui-même (themeprog.hxc :
 * fondus entre thèmes, partie de sortie, marqueurs) n'est pas exécuté : le dorsal en reprend la logique (un seul
 * thème audible ; au changement, fondu ou fin de la partie en cours ; parties enchaînées sans trou comme
 * DoTransition) à l'aide de GetNextPart, GetFadeLength et GetThemeVolume, exécutés ici. Un opcode inconnu fait
 * échouer le thème (le dorsal retombe sur la première partie en boucle).
 * Bibliothèque C standard seulement.
 *
 * EN: port/sound/common/r3snd_theme.h — music themes: execution of the "GetNextPart" handler of theme
 * programs (CProgramResData "OnIsTheme", docs/son_banques.md §4.3) by a small virtual machine.
 *
 * Scope (step 2, minimum): the initialization section and the GetNextPart handler, as they come out of the
 * template shared by the 803 themes in the data (Mac and PC): assignments, integer comparisons, jumps, stack,
 * resource uuid and creation of a sound object (built-in call 4). The theme manager itself (themeprog.hxc:
 * crossfades between themes, outro part, markers) is not executed: the backend reimplements its logic (only one
 * audible theme; on a change, fade or end of the current part; parts chained without a gap like
 * DoTransition) using GetNextPart, GetFadeLength and GetThemeVolume, executed here. An unknown opcode makes
 * the theme fail (the backend falls back to the first part, looped).
 * C standard library only.
 */
#ifndef R3SND_THEME_H
#define R3SND_THEME_H

#include <stdint.h>

#include "r3snd_bank.h"

#define R3ST_C_lGlobals 256

typedef struct R3ST_Theme {
    const uint8_t *p_ucCode;              /* byte-code (après l'en-tête de 26 mots et le préfixe de 8 octets)
                                           * EN: byte-code (after the 26-word header and the 8-byte prefix) */
    uint32_t ulCodeSize;
    uint32_t ulNextOff, ulNextLen;        /* gestionnaire GetNextPart | EN: GetNextPart handler */
    uint32_t ulFadeOff, ulFadeLen;        /* GetFadeLength (0 : absent) | EN: GetFadeLength (0: absent) */
    uint32_t ulVolOff, ulVolLen;          /* GetThemeVolume (0 : absent) | EN: GetThemeVolume (0: absent) */
    uint32_t ulOutroOff, ulOutroLen;      /* GetOutroPart (0 : absent) | EN: GetOutroPart (0: absent) */
    uint32_t ulGlobals;
    uint8_t a_ucGlobals[R3ST_C_lGlobals];
    uint32_t ulParts;                     /* parties rendues | EN: parts returned */
    uint8_t bOk;
} R3ST_Theme;

/* Prépare le thème (section d'initialisation exécutée) ; 0 si le programme n'est pas lisible par la VM.
 * EN: Prepares the theme (initialization section executed); 0 if the program cannot be read by the VM. */
int R3ST_bOpen(R3ST_Theme *p_stTheme, const R3SB_Object *p_stProgram);

/* Partie suivante : 1 et *p_ulResId (mot bas de la ressource, genre 3 ; 0 : fin du thème), *p_lTransition
 * (0 : fondu, 1 : fin de partie) ; 0 si la VM échoue (opcode inconnu, débordement).
 * EN: Next part: 1 and *p_ulResId (low word of the resource, kind 3; 0: end of theme), *p_lTransition
 * (0: fade, 1: end of part); 0 if the VM fails (unknown opcode, overflow). */
int R3ST_bNextPart(R3ST_Theme *p_stTheme, uint32_t *p_ulResId, int32_t *p_lTransition);

/* Durée du fondu vers un autre thème, en dixièmes de seconde (GetFadeLength ; 10 si absent ou illisible).
 * EN: Duration of the fade to another theme, in tenths of a second (GetFadeLength; 10 if absent or unreadable). */
int32_t R3ST_lFadeLength(R3ST_Theme *p_stTheme);

/* Partie de sortie (GetOutroPart) : 1 et *p_ulResId (mot bas de la ressource ; 0 : pas de sortie, cas de 795 des
 * 803 thèmes) ; 0 si absent ou illisible.
 * EN: Outro part (GetOutroPart): 1 and *p_ulResId (low word of the resource; 0: no outro, the case for 795 of
 * the 803 themes); 0 if absent or unreadable. */
int R3ST_bOutroPart(R3ST_Theme *p_stTheme, uint32_t *p_ulResId);

/* Volume du thème en dB (GetThemeVolume ; 0 si absent ou illisible).
 * EN: Theme volume in dB (GetThemeVolume; 0 if absent or unreadable). */
float R3ST_xThemeVolume(R3ST_Theme *p_stTheme);

#endif
