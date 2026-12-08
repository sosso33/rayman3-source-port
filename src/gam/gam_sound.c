/*
 * gam_sound.c — module GAM (vague 7) : types d'objets sonores du jeu et leurs lignes de volume.
 * Globales : src/gam/globals.tsv.
 */
#include "gam.h"
#include "../platform/r3_port.h"

#define GAM_C_lNbObjectSoundCallbacks 15
#define GAM_C_lVolumeMax 127
#define GAM_C_ulBlockEventSlotsCleared 40     /* octets remis à zéro dans GAM_g_a_p_stBlockEventSlot (10 emplacements) */

/* Fonctions de rappel d'un type d'objet sonore (_tdstAllRetObjectSound : position, vitesse… ; 60 octets) */
typedef struct GAM_tdstRetObjectSound {
    void *a_p_fnCallback[GAM_C_lNbObjectSoundCallbacks];
} GAM_tdstRetObjectSound;

extern GAM_tdstRetObjectSound GAM_g_a_stObjectSoundCallbacks[4];
extern void *GAM_g_a_p_stBlockEventSlot[];
extern ubiS32 GAM_g_lSoundLineSound;
extern ubiS32 GAM_g_lSoundLineVoice;
extern ubiS32 GAM_g_lSoundLineMusic;
extern ubiS32 GAM_g_lSoundLineMenu;
extern ubiS32 GAM_g_lSoundLineAmbiance;
extern ubiS32 SND_g_lObjectTypeVoice;
extern ubiS32 SND_g_lObjectTypeSound;
extern ubiS32 SND_g_lObjectTypeAmbiance;
extern ubiS32 SND_g_lObjectTypeMenu;
extern ubiS32 SND_g_lObjectTypeMusic;

ubiS32 SND_fn_s32AddVolumeLineSound(void);
ubiS32 SND_fn_lAddObjectTypeSound2(const void *p_stRetObjectSound, ubiS32 lTypeId);
void SND_fn_vSetVolumeLineSound(ubiS32 lLine, ubiS32 lVolume);

/* Copie des fonctions de rappel (l'original passe des copies faites sur la pile) */
static void GAM_fn_vCopyRetObjectSound(GAM_tdstRetObjectSound *p_stDst, const GAM_tdstRetObjectSound *p_stSrc)
{
    ubiS32 lI;

    for (lI = 0; lI < GAM_C_lNbObjectSoundCallbacks; lI++)
        p_stDst->a_p_fnCallback[lI] = p_stSrc->a_p_fnCallback[lI];
}

/* Crée la ligne de volume *p_lLine (au maximum) et le type d'objet sonore *p_lType qui l'utilise */
static void GAM_fn_vAddSoundType(ubiS32 *p_lLine, ubiS32 *p_lType, const GAM_tdstRetObjectSound *p_stCallbacks)
{
    *p_lLine = SND_fn_s32AddVolumeLineSound();
    *p_lType = SND_fn_lAddObjectTypeSound2(p_stCallbacks, *p_lLine);
    SND_fn_vSetVolumeLineSound(*p_lLine, GAM_C_lVolumeMax);
}

/* 0x1aff60 — types d'objets sonores du jeu. Les couples ligne / type sont croisés par rapport à leurs noms
 * (ligne « bruitages » pour le type « voix », etc.), et le type « menu » reprend les rappels du troisième jeu :
 * reproduit tel quel (noms des globales supposés) */
ubiU8 GAM_fn_bInitSoundTypes(void)
{
    GAM_tdstRetObjectSound a_stCallbacks[4];
    ubiS32 lI;

    for (lI = 0; lI < 4; lI++)
        GAM_fn_vCopyRetObjectSound(&a_stCallbacks[lI], &GAM_g_a_stObjectSoundCallbacks[lI]);
    GAM_fn_vAddSoundType(&GAM_g_lSoundLineSound, &SND_g_lObjectTypeVoice, &a_stCallbacks[0]);
    GAM_fn_vAddSoundType(&GAM_g_lSoundLineVoice, &SND_g_lObjectTypeSound, &a_stCallbacks[1]);
    GAM_fn_vAddSoundType(&GAM_g_lSoundLineMusic, &SND_g_lObjectTypeAmbiance, &a_stCallbacks[2]);
    GAM_fn_vAddSoundType(&GAM_g_lSoundLineMenu, &SND_g_lObjectTypeMenu, &a_stCallbacks[2]);
    GAM_fn_vAddSoundType(&GAM_g_lSoundLineAmbiance, &SND_g_lObjectTypeMusic, &a_stCallbacks[3]);
    memset(GAM_g_a_p_stBlockEventSlot, 0, GAM_C_ulBlockEventSlotsCleared);
    return 1;
}
