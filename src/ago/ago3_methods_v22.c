/*
 * ago3_methods_v22.c — AGO3, vague 22 : méthodes virtuelles communes des classes C++ AGO3 (base AGO3_Part et
 * méthodes de même code partagées par plusieurs classes), appelées par leur table (AGO3_vProcessAll,
 * AGO3_vDisplayAll, AGO3_vKill, destruction des objets ; src/ago/ago2.c). Les méthodes propres à une classe sont
 * écrites à côté de sa structure et de son Init (ago3_init_a_v13.c, ago3_init_b_v13.c).
 *
 * Noms C : AGO3_<Classe>_v<Méthode>, this : void * en premier paramètre (comme les Init).
 */
#include "ago.h"
#include "../platform/r3_port.h"

/* 0x31060 0x31450 0x31540 0x316b0 DesInit__9AGO3_PartFv (aussi Display__15AGO3_TransitionFP27GLD_tdstViewportAttributes_,
 * Display__24AGO3_DigitalScoreDisplayFP27GLD_tdstViewportAttributes_, Display__16AGO3_ScrollMatUVFP27…) : ne fait
 * rien. Le compteur à chiffres et le message de transition sont dessinés hors de la table (AGO3_DisplayDigitalScore,
 * AGO3_DisplayTransitionMessage). */
void AGO3_Part_vDoNothing(void *p_vThis)
{
    (void)p_vThis;
}

/* 0x22300 Kill_Enabled__9AGO3_PartFv : l'objet accepte toujours de mourir */
ubiU32 AGO3_Part_ulKillEnabled(void *p_vThis)
{
    (void)p_vThis;
    return 1;
}

/* 0x31630 Kill_Enabled__19AGO3_HurricaneUpperFv : la tornade refuse de mourir par AGO3_vKill */
ubiU32 AGO3_HurricaneUpper_ulKillEnabled(void *p_vThis)
{
    (void)p_vThis;
    return 0;
}

/* 0x30f90 0x258d0 0x2fae0 0x302c0 0x314a0 0x315a0 0x31670 Process__9AGO3_PartFv (aussi Process d'AGO3_OrientedTarget,
 * AGO3_BeamWithUVs, AGO3_Target, AGO3_Chain, DesInit d'AGO3_OrientedTarget et d'AGO3_LightExplosion) : objet d'une
 * seule trame, marqué mort (détruit par AGO3_vBurryDiedParts ; l'effet est recréé chaque trame par l'IA) */
void AGO3_Part_vProcess(void *p_vThis)
{
    ((AGO3_tdstObject *)p_vThis)->bDead = 1;
}

#define AGO3_C_xPartSpriteSize 1.0f
#define AGO3_C_ulPartSpriteFlags 1

/* 0x30fd0 Display__9AGO3_PartFP27GLD_tdstViewportAttributes_ : sprite d'une unité au point de l'objet */
void AGO3_Part_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstObject *p_stThis = (AGO3_tdstObject *)p_vThis;

    GLI_vDrawWorldSprite(&p_stThis->stPosition.xX, p_stThis->p_stMaterial, AGO3_C_xPartSpriteSize,
                         AGO3_C_xPartSpriteSize, p_stVpt, AGO3_C_ulPartSpriteFlags);
}

extern ubiU32 AGO3_g_ulLinkChainComputingHandle;
extern ubiU32 AGO3_g_ulTransitionHandle;
extern ubiU32 AGO3_g_ulSnowEffectHandle;
extern ubiU32 AGO3_g_ulSwirlingBubblesHandle;

/* 0x222b0 DesInit__23AGO3_LinkChainComputingFv : objet unique oublié et marqué mort */
void AGO3_LinkChainComputing_vDesInit(void *p_vThis)
{
    AGO3_g_ulLinkChainComputingHandle = 0;
    ((AGO3_tdstObject *)p_vThis)->bDead = 1;
}

/* 0x31400 DesInit__15AGO3_TransitionFv : idem pour la transition */
void AGO3_Transition_vDesInit(void *p_vThis)
{
    AGO3_g_ulTransitionHandle = 0;
    ((AGO3_tdstObject *)p_vThis)->bDead = 1;
}

/* 0x314e0 DesInit__25AGO3_Snowboard_SnowEffectFv : idem pour l'effet de neige (poignée jamais posée ailleurs dans
 * le code, supposé) */
void AGO3_SnowboardSnowEffect_vDesInit(void *p_vThis)
{
    AGO3_g_ulSnowEffectHandle = 0;
    ((AGO3_tdstObject *)p_vThis)->bDead = 1;
}

/* 0x315e0 DesInit__20AGO3_SwirlingBubblesFv : idem pour les bulles */
void AGO3_SwirlingBubbles_vDesInit(void *p_vThis)
{
    AGO3_g_ulSwirlingBubblesHandle = 0;
    ((AGO3_tdstObject *)p_vThis)->bDead = 1;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU32 AGO3_g_ulLinkChainComputingHandle;   /* données+0x169340 */
ubiU32 AGO3_g_ulSnowEffectHandle;   /* données+0x169348 */
ubiU32 AGO3_g_ulSwirlingBubblesHandle;   /* données+0x1694f8 */
#endif /* R3_NATIVE */
