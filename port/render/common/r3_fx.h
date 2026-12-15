/*
 * port/render/common/r3_fx.h — passes d'effets du portage (améliorations, plan_ameliorations.md §5.2), écrites sur
 * la couche de rendu (r3_render.h) seulement : valables pour tous les dorsals.
 *
 * Briques : cibles de rendu tenues ici, quad plein écran à 4 lectures pondérées (le filtre commun aux effets de la
 * Xbox de 2003 : glow, miroirs flous ; docs/xbox_rendu.md), dessiné par le pipeline fixe (4 étages, facteur de
 * texture, « multiplier puis ajouter »). Sans effet actif, rien n'est créé ni dessiné.
 */
#ifndef R3_FX_H
#define R3_FX_H

#include "../r3_render.h"

/* ---- Filtre à 4 lectures ----
 * Dessine sur la cible courante (cible et fenêtre posées par l'appelant, taille ulDstW × ulDstH) un quad plein écran
 * dont chaque point vaut la moyenne de 4 lectures bilinéaires de hSrc (ulSrcW × ulSrcH), décalées de
 * a4_2_fOffset[i] points de la source, multipliée par fWeight (0 à 1). eBlend : R3FX_REPLACE (la cible prend la
 * valeur) ou R3FX_ADD (la valeur s'ajoute). L'état des dessins suivants est à reposer par l'appelant. */
enum { R3FX_REPLACE, R3FX_ADD };
void R3FX_vFilter4(R3REN_Texture hSrc, uint32_t ulSrcW, uint32_t ulSrcH, uint32_t ulDstW, uint32_t ulDstH,
                   const float a4_2_fOffset[4][2], float fWeight, int eBlend);

/* ---- Glow de la Xbox (docs/xbox_rendu.md §3) ----
 * Sources : objets lumineux redessinés dans un tampon de la taille du tampon arrière, qui partage sa profondeur
 * (R3REN_CAP_SHAREDEPTH ; sinon tampon à profondeur propre : sources jamais cachées). R3FX_bGlowBeginSource pose
 * ce tampon comme cible (effacé au premier usage de l'image) ; l'appelant dessine puis remet sa cible.
 * R3FX_vGlowCompose, juste avant la présentation, sur le tampon arrière : flou en 320 × 240 à l'échelle et ajout,
 * avec l'intensité qui scintille autour de fIntensity (± fAmplitude) ; rien s'il n'y a pas eu de source.
 * Rend 0 si le glow ne peut pas se faire (cibles refusées). */
int R3FX_bGlowBeginSource(uint32_t ulBackW, uint32_t ulBackH);
void R3FX_vGlowCompose(float fIntensity, float fAmplitude, int bPaused);
/* ---- Reflets flous de la Xbox (docs/xbox_rendu.md §5) ----
 * R3FX_bMirrorBegin : le secteur vu dans un miroir sera dessiné dans une image à part (taille et profondeur du
 * tampon arrière si R3REN_CAP_SHAREDEPTH, sinon profondeur propre effacée), effacée à ulClearColor ; l'appelant
 * garde sa fenêtre. R3FX_vMirrorEnd : cette image recopiée sur le tampon arrière (cible 0) par le filtre « Mirrors »
 * (le point et trois points à 1,5 point de la Xbox, à 120°), qui la remplace. Rend 0 si la cible est refusée. */
int R3FX_bMirrorBegin(uint32_t ulBackW, uint32_t ulBackH, uint32_t ulClearColor);
void R3FX_vMirrorEnd(void);

/* ---- Gouttes sur l'objectif de la Xbox (effect1, docs/xbox_rendu.md §4.2) ----
 * À appeler une fois par image, avant la présentation, sur le tampon arrière (cible 0, taille ulBackW × ulBackH) :
 * mise à jour des 60 gouttes (hors pause ; renaissance tant que le nombre de gouttes vivantes reste sous
 * ulRainDrops × 60 / 100), copie de l'image (R3REN_CAP_COPYBACKBUFFER) et dessin des gouttes qui la déforment.
 * Sans copie possible, rien n'est dessiné. */
void R3FX_vDropsFrame(uint32_t ulBackW, uint32_t ulBackH, uint32_t ulRainDrops, int bPaused);

/* ---- Filtres d'écran de la Xbox (docs/xbox_rendu.md §4.3) ----
 * L'image en cours est recopiée puis redessinée par le filtre ucOp (R3REN_TOP_XBOX_…), qui la remplace ; rien si le
 * dorsal ne sait pas (R3REN_CAP_XBOXFILTERS, R3REN_CAP_COPYBACKBUFFER). */
void R3FX_vScreenFilter(uint32_t ulBackW, uint32_t ulBackH, uint8_t ucOp);

void R3FX_vShutdown(void);

#endif
