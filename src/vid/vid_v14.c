/*
 * vid_v14.c — VIDSPE, vague 14 (lot derniers) : fonctions vides de la version Mac (le pilote vidéo du PC n'y a pas
 * d'équivalent : la lecture passe par CQuickTimeUtilities::PlayMovie, voir VIDSPE_fn_vPlayVideoNow).
 */
#include "vid.h"

void VIDSPE_fn_vVideoGainFocus(void);
void SAM_fn_vUDebug(const char *szFormat, ...);

/* 0x16f730 — reprise du focus : rien sur Mac */
void VIDSPE_fn_vVideoGainFocus(void)
{
}

/* 0x170470 — qualité des vidéos : rien sur Mac (paramètres ignorés) */
void VIDSPE_fn_vSetVideoQuality(ubiU8 ucQuality, ubiU8 ucAutoAdjust)
{
    (void)ucQuality;
    (void)ucAutoAdjust;
}

/* 0x1705b0 — première initialisation du pilote vidéo : rien sur Mac */
void VIDSPE_fn_vFirstInitVideoDriver(void)
{
}

/* 0x170240 UDebug__13SamsUtilitiesFe (SamsUtilities::UDebug, statique) : message de débogage, vide dans la version
 * livrée (l'original range seulement ses arguments dans la zone de paramètres) */
void SAM_fn_vUDebug(const char *szFormat, ...)
{
    (void)szFormat;
}
