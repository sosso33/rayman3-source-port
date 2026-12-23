/*
 * port/render/common/r3_fx.h — passes d'effets du portage (améliorations, plan_ameliorations.md §5.2), écrites sur
 * la couche de rendu (r3_render.h) seulement : valables pour tous les dorsals.
 *
 * Briques : cibles de rendu tenues ici, quad plein écran à 4 lectures pondérées (le filtre commun aux effets de la
 * Xbox de 2003 : glow, miroirs flous ; docs/xbox_rendu.md), dessiné par le pipeline fixe (4 étages, facteur de
 * texture, « multiplier puis ajouter »). Sans effet actif, rien n'est créé ni dessiné.
 *
 * EN: port/render/common/r3_fx.h — effect passes of the port (enhancements, plan_ameliorations.md §5.2), written on
 * the render layer (r3_render.h) only: valid for all backends.
 *
 * Building blocks: render targets held here, full-screen quad with 4 weighted reads (the filter common to the
 * effects of the 2003 Xbox: glow, blurred mirrors; docs/xbox_rendu.md), drawn by the fixed pipeline (4 stages,
 * texture factor, "multiply then add"). Without an active effect, nothing is created or drawn.
 */
#ifndef R3_FX_H
#define R3_FX_H

#include "../r3_render.h"

/* ---- Filtre à 4 lectures ----
 * Dessine sur la cible courante (cible et fenêtre posées par l'appelant, taille ulDstW × ulDstH) un quad plein écran
 * dont chaque point vaut la moyenne de 4 lectures bilinéaires de hSrc (ulSrcW × ulSrcH), décalées de
 * a4_2_fOffset[i] points de la source, multipliée par fWeight (0 à 1). eBlend : R3FX_REPLACE (la cible prend la
 * valeur) ou R3FX_ADD (la valeur s'ajoute). L'état des dessins suivants est à reposer par l'appelant.
 *
 * EN: ---- 4-read filter ----
 * Draws on the current target (target and viewport set by the caller, size ulDstW × ulDstH) a full-screen quad
 * whose every pixel is the average of 4 bilinear reads of hSrc (ulSrcW × ulSrcH), offset by a4_2_fOffset[i]
 * source pixels, multiplied by fWeight (0 to 1). eBlend: R3FX_REPLACE (the target takes the value) or R3FX_ADD
 * (the value is added). The state of the following draws must be set again by the caller. */
enum { R3FX_REPLACE, R3FX_ADD };
void R3FX_vFilter4(R3REN_Texture hSrc, uint32_t ulSrcW, uint32_t ulSrcH, uint32_t ulDstW, uint32_t ulDstH,
                   const float a4_2_fOffset[4][2], float fWeight, int eBlend);

/* ---- Glow de la Xbox (docs/xbox_rendu.md §3) ----
 * Sources : objets lumineux redessinés dans un tampon de la taille du tampon arrière, qui partage sa profondeur
 * (R3REN_CAP_SHAREDEPTH ; sinon tampon à profondeur propre : sources jamais cachées). R3FX_bGlowBeginSource pose
 * ce tampon comme cible (effacé au premier usage de l'image) ; l'appelant dessine puis remet sa cible.
 * R3FX_vGlowCompose, juste avant la présentation, sur le tampon arrière : flou en 320 × 240 à l'échelle et ajout,
 * avec l'intensité qui scintille autour de fIntensity (± fAmplitude) ; rien s'il n'y a pas eu de source.
 * Rend 0 si le glow ne peut pas se faire (cibles refusées).
 *
 * EN: ---- Xbox glow (docs/xbox_rendu.md §3) ----
 * Sources: glowing objects redrawn into a buffer the size of the back buffer, which shares its depth
 * (R3REN_CAP_SHAREDEPTH; otherwise a buffer with its own depth: sources never hidden). R3FX_bGlowBeginSource
 * sets this buffer as target (cleared at the first use of the frame); the caller draws then restores its target.
 * R3FX_vGlowCompose, just before presentation, on the back buffer: blur at a scaled 320 × 240 and add, with the
 * intensity flickering around fIntensity (± fAmplitude); nothing if there was no source. Returns 0 if the glow
 * cannot be done (targets refused). */
int R3FX_bGlowBeginSource(uint32_t ulBackW, uint32_t ulBackH);
void R3FX_vGlowCompose(float fIntensity, float fAmplitude, int bPaused);
/* ---- Reflets flous de la Xbox (docs/xbox_rendu.md §5) ----
 * R3FX_bMirrorBegin : le secteur vu dans un miroir sera dessiné dans une image à part (taille et profondeur du
 * tampon arrière si R3REN_CAP_SHAREDEPTH, sinon profondeur propre effacée), effacée à ulClearColor ; l'appelant
 * garde sa fenêtre. R3FX_vMirrorEnd : cette image recopiée sur le tampon arrière (cible 0) par le filtre « Mirrors »
 * (le point et trois points à 1,5 point de la Xbox, à 120°), qui la remplace. Rend 0 si la cible est refusée.
 *
 * EN: ---- Xbox blurred reflections (docs/xbox_rendu.md §5) ----
 * R3FX_bMirrorBegin: the sector seen in a mirror will be drawn into a separate image (size and depth of the back
 * buffer if R3REN_CAP_SHAREDEPTH, otherwise its own cleared depth), cleared to ulClearColor; the caller keeps
 * its viewport. R3FX_vMirrorEnd: this image copied onto the back buffer (target 0) through the "Mirrors" filter
 * (the pixel and three pixels at 1.5 Xbox pixels, at 120°), which replaces it. Returns 0 if the target is
 * refused. */
int R3FX_bMirrorBegin(uint32_t ulBackW, uint32_t ulBackH, uint32_t ulClearColor);
void R3FX_vMirrorEnd(void);

/* ---- Gouttes sur l'objectif de la Xbox (effect1, docs/xbox_rendu.md §4.2) ----
 * À appeler une fois par image, avant la présentation, sur le tampon arrière (cible 0, taille ulBackW × ulBackH) :
 * mise à jour des 60 gouttes (hors pause ; renaissance tant que le nombre de gouttes vivantes reste sous
 * ulRainDrops × 60 / 100), copie de l'image (R3REN_CAP_COPYBACKBUFFER) et dessin des gouttes qui la déforment.
 * Sans copie possible, rien n'est dessiné.
 *
 * EN: ---- Xbox lens drops (effect1, docs/xbox_rendu.md §4.2) ----
 * To be called once per frame, before presentation, on the back buffer (target 0, size ulBackW × ulBackH):
 * update of the 60 drops (when not paused; rebirth as long as the number of live drops stays below
 * ulRainDrops × 60 / 100), copy of the image (R3REN_CAP_COPYBACKBUFFER) and drawing of the drops that distort
 * it. Without a possible copy, nothing is drawn. */
void R3FX_vDropsFrame(uint32_t ulBackW, uint32_t ulBackH, uint32_t ulRainDrops, int bPaused);

/* ---- Filtres d'écran de la Xbox (docs/xbox_rendu.md §4.3) ----
 * L'image en cours est recopiée puis redessinée par le filtre ucOp (R3REN_TOP_XBOX_…), qui la remplace ; rien si le
 * dorsal ne sait pas (R3REN_CAP_XBOXFILTERS, R3REN_CAP_COPYBACKBUFFER).
 * EN: ---- Xbox screen filters (docs/xbox_rendu.md §4.3) ----
 * The current image is copied then redrawn through filter ucOp (R3REN_TOP_XBOX_…), which replaces it; nothing
 * if the backend cannot (R3REN_CAP_XBOXFILTERS, R3REN_CAP_COPYBACKBUFFER). */
void R3FX_vScreenFilter(uint32_t ulBackW, uint32_t ulBackH, uint8_t ucOp);

void R3FX_vShutdown(void);

#endif
