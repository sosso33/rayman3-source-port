/*
 * gam_sound.c — module GAM (vague 7) : types d'objets sonores du jeu et leurs lignes de volume.
 * Globales : src/gam/globals.tsv.
 * EN: gam_sound.c — GAM module (wave 7): sound object types of the game and their volume lines.
 * Globals: src/gam/globals.tsv.
 */
#include "gam.h"
#include "../platform/r3_port.h"

#define GAM_C_lNbObjectSoundCallbacks 15
#define GAM_C_lVolumeMax 127
#define GAM_C_ulBlockEventSlotsCleared 40     /* octets remis à zéro dans GAM_g_a_p_stBlockEventSlot (10 emplacements)
                                               * EN: bytes reset to zero in GAM_g_a_p_stBlockEventSlot (10 slots) */

/* Fonctions de rappel d'un type d'objet sonore (_tdstAllRetObjectSound : position, vitesse… ; 60 octets)
 * EN: Callback functions of a sound object type (_tdstAllRetObjectSound: position, speed…; 60 bytes) */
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

/* Copie des fonctions de rappel (l'original passe des copies faites sur la pile)
 * EN: Copy of the callback functions (the original passes copies made on the stack) */
static void GAM_fn_vCopyRetObjectSound(GAM_tdstRetObjectSound *p_stDst, const GAM_tdstRetObjectSound *p_stSrc)
{
    ubiS32 lI;

    for (lI = 0; lI < GAM_C_lNbObjectSoundCallbacks; lI++)
        p_stDst->a_p_fnCallback[lI] = p_stSrc->a_p_fnCallback[lI];
}

/* Crée la ligne de volume *p_lLine (au maximum) et le type d'objet sonore *p_lType qui l'utilise
 * EN: Creates volume line *p_lLine (at maximum) and the sound object type *p_lType that uses it */
static void GAM_fn_vAddSoundType(ubiS32 *p_lLine, ubiS32 *p_lType, const GAM_tdstRetObjectSound *p_stCallbacks)
{
    *p_lLine = SND_fn_s32AddVolumeLineSound();
    *p_lType = SND_fn_lAddObjectTypeSound2(p_stCallbacks, *p_lLine);
    SND_fn_vSetVolumeLineSound(*p_lLine, GAM_C_lVolumeMax);
}

/* 0x1aff60 — types d'objets sonores du jeu. Les couples ligne / type sont croisés par rapport à leurs noms
 * (ligne « bruitages » pour le type « voix », etc.), et le type « menu » reprend les rappels du troisième jeu :
 * reproduit tel quel (noms des globales supposés)
 * EN: sound object types of the game. The line / type pairs are crossed relative to their names ("sound effects"
 * line for the "voice" type, etc.), and the "menu" type reuses the callbacks of the third game: reproduced
 * as is (names of the globals assumed) */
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

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
extern char r3n_fn_bObjectPositionNull[] __asm__(R3_ASM_NAME("fn_bObjectPositionNull"));
extern char r3n_fn_bObjectTypeAmbianceInfo[] __asm__(R3_ASM_NAME("fn_bObjectTypeAmbianceInfo"));
extern char r3n_fn_bObjectTypeAnimationInfo[] __asm__(R3_ASM_NAME("fn_bObjectTypeAnimationInfo"));
extern char r3n_fn_bObjectTypeAnimationLink[] __asm__(R3_ASM_NAME("fn_bObjectTypeAnimationLink"));
extern char r3n_fn_bObjectTypeAnimationLinkBis[] __asm__(R3_ASM_NAME("fn_bObjectTypeAnimationLinkBis"));
extern char r3n_fn_bObjectTypeAnimationPosition[] __asm__(R3_ASM_NAME("fn_bObjectTypeAnimationPosition"));
extern char r3n_fn_bObjectTypeAnimationRollOff[] __asm__(R3_ASM_NAME("fn_bObjectTypeAnimationRollOff"));
extern char r3n_fn_bObjectTypeAnimationVelocity[] __asm__(R3_ASM_NAME("fn_bObjectTypeAnimationVelocity"));
extern char r3n_fn_bObjectTypeMusicInfo[] __asm__(R3_ASM_NAME("fn_bObjectTypeMusicInfo"));
extern char r3n_fn_bObjectTypeVoiceInfo[] __asm__(R3_ASM_NAME("fn_bObjectTypeVoiceInfo"));
extern char r3n_fn_bRetObjectRollOffNull[] __asm__(R3_ASM_NAME("fn_bRetObjectRollOffNull"));
extern char r3n_fn_s32ObjectTypeAnimationExtraCoef[] __asm__(R3_ASM_NAME("fn_s32ObjectTypeAnimationExtraCoef"));
extern char r3n_fn_s32ObjectTypeAnimationSwitch[] __asm__(R3_ASM_NAME("fn_s32ObjectTypeAnimationSwitch"));
extern char r3n_fn_s32ObjectTypeAnimationVX[] __asm__(R3_ASM_NAME("fn_s32ObjectTypeAnimationVX"));
extern char r3n_fn_s32ObjectTypeAnimationVY[] __asm__(R3_ASM_NAME("fn_s32ObjectTypeAnimationVY"));
extern char r3n_fn_s32ObjectTypeAnimationVZ[] __asm__(R3_ASM_NAME("fn_s32ObjectTypeAnimationVZ"));
extern char r3n_fn_s32ObjectTypeAnimationX[] __asm__(R3_ASM_NAME("fn_s32ObjectTypeAnimationX"));
extern char r3n_fn_s32ObjectTypeAnimationY[] __asm__(R3_ASM_NAME("fn_s32ObjectTypeAnimationY"));
extern char r3n_fn_s32ObjectTypeAnimationZ[] __asm__(R3_ASM_NAME("fn_s32ObjectTypeAnimationZ"));
void *GAM_g_a_p_stBlockEventSlot[22];   /* données+0x255d48 */
GAM_tdstRetObjectSound GAM_g_a_stObjectSoundCallbacks[4] = {{{(void *)r3n_fn_s32ObjectTypeAnimationX, (void *)r3n_fn_s32ObjectTypeAnimationY, (void *)r3n_fn_s32ObjectTypeAnimationZ, (void *)r3n_fn_s32ObjectTypeAnimationVX, (void *)r3n_fn_s32ObjectTypeAnimationVY, (void *)r3n_fn_s32ObjectTypeAnimationVZ, 0 /* code+0x1b1700 fn_u8RetObjectReverbNull : pas en C */, (void *)r3n_fn_s32ObjectTypeAnimationExtraCoef, (void *)r3n_fn_s32ObjectTypeAnimationSwitch, (void *)r3n_fn_bObjectTypeAnimationLink, (void *)r3n_fn_bObjectTypeAnimationPosition, (void *)r3n_fn_bObjectTypeAnimationVelocity, (void *)r3n_fn_bObjectTypeAnimationLinkBis, (void *)r3n_fn_bObjectTypeAnimationRollOff, (void *)r3n_fn_bObjectTypeAnimationInfo}}, {{(void *)r3n_fn_s32ObjectTypeAnimationX, (void *)r3n_fn_s32ObjectTypeAnimationY, (void *)r3n_fn_s32ObjectTypeAnimationZ, (void *)r3n_fn_s32ObjectTypeAnimationVX, (void *)r3n_fn_s32ObjectTypeAnimationVY, (void *)r3n_fn_s32ObjectTypeAnimationVZ, 0 /* code+0x1b1700 fn_u8RetObjectReverbNull : pas en C */, (void *)r3n_fn_s32ObjectTypeAnimationExtraCoef, (void *)r3n_fn_s32ObjectTypeAnimationSwitch, (void *)r3n_fn_bObjectTypeAnimationLink, (void *)r3n_fn_bObjectTypeAnimationPosition, (void *)r3n_fn_bObjectTypeAnimationVelocity, (void *)r3n_fn_bObjectTypeAnimationLinkBis, (void *)r3n_fn_bObjectTypeAnimationRollOff, (void *)r3n_fn_bObjectTypeVoiceInfo}}, {{0 /* code+0x1b1740 fn_s32RetObjectCoordinateNull : pas en C */, 0 /* code+0x1b1740 fn_s32RetObjectCoordinateNull : pas en C */, 0 /* code+0x1b1740 fn_s32RetObjectCoordinateNull : pas en C */, 0 /* code+0x1b1740 fn_s32RetObjectCoordinateNull : pas en C */, 0 /* code+0x1b1740 fn_s32RetObjectCoordinateNull : pas en C */, 0 /* code+0x1b1740 fn_s32RetObjectCoordinateNull : pas en C */, 0 /* code+0x1b1700 fn_u8RetObjectReverbNull : pas en C */, 0 /* code+0x1b1680 fn_vRetObjectExtraCoefNull : pas en C */, 0 /* code+0x1b1640 fn_s32RetObjectSwitchNull : pas en C */, 0 /* code+0x1b1600 fn_bRetObjectLinkNull : pas en C */, (void *)r3n_fn_bObjectPositionNull, (void *)r3n_fn_bObjectPositionNull, 0 /* code+0x1b1550 fn_bRetObjectLinkBisNull : pas en C */, (void *)r3n_fn_bRetObjectRollOffNull, (void *)r3n_fn_bObjectTypeMusicInfo}}, {{0 /* code+0x1b1740 fn_s32RetObjectCoordinateNull : pas en C */, 0 /* code+0x1b1740 fn_s32RetObjectCoordinateNull : pas en C */, 0 /* code+0x1b1740 fn_s32RetObjectCoordinateNull : pas en C */, 0 /* code+0x1b1740 fn_s32RetObjectCoordinateNull : pas en C */, 0 /* code+0x1b1740 fn_s32RetObjectCoordinateNull : pas en C */, 0 /* code+0x1b1740 fn_s32RetObjectCoordinateNull : pas en C */, 0 /* code+0x1b1700 fn_u8RetObjectReverbNull : pas en C */, 0 /* code+0x1b1680 fn_vRetObjectExtraCoefNull : pas en C */, 0 /* code+0x1b1640 fn_s32RetObjectSwitchNull : pas en C */, 0 /* code+0x1b1600 fn_bRetObjectLinkNull : pas en C */, (void *)r3n_fn_bObjectPositionNull, (void *)r3n_fn_bObjectPositionNull, 0 /* code+0x1b1550 fn_bRetObjectLinkBisNull : pas en C */, (void *)r3n_fn_bRetObjectRollOffNull, (void *)r3n_fn_bObjectTypeAmbianceInfo}}};   /* données+0x12158 */
#endif /* R3_NATIVE */
