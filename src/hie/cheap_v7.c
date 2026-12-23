/*
 * cheap_v7.c — fausses instances (« cheap characters », src/hie/hie.h) : auras (lot moteur, vague 7).
 * EN: cheap_v7.c — fake instances ("cheap characters", src/hie/hie.h): auras (moteur batch, wave 7).
 */
#include "hie.h"
#include "../gld/gld.h"
#include "../platform/r3_port.h"

#define CHEAP_C_xRandMax 32767.0f
#define CHEAP_C_xAlphaScale 255.0f

extern ubiU32 HIE_g_ulFakeInstanceCondition;
extern ubiU32 HIE_g_ulNbCheapCharacterLists;
extern tdstCheapCharacterList HIE_g_a_stCheapCharacterLists[];

void GLI_vSetGlobalAlpha(MTH_tdxReal xAlpha);
ubiU8 GLI_vDrawWorldSprite(MTH_tdxReal *p_xPoint, void *p_vMaterial, MTH_tdxReal xSizeX, MTH_tdxReal xSizeY,
                          GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulParam);

/* Valeur tirée autour de xCenter : xCenter + (-xAmplitude + 2 xAmplitude rand() / 32767)
 * EN: Value drawn around xCenter: xCenter + (-xAmplitude + 2 xAmplitude rand() / 32767) */
static MTH_tdxReal CHEAP_fn_xJitter(MTH_tdxReal xCenter, MTH_tdxReal xAmplitude)
{
    MTH_tdxReal xRand = (MTH_tdxReal)rand();

    return xCenter + (-xAmplitude + ((xAmplitude + xAmplitude) * xRand) / CHEAP_C_xRandMax);
}

/* 0xec320 — aura de chaque fausse instance active des listes qui en ont une à envoyer (taille et transparence
 * tirées au hasard autour des valeurs de la liste)
 * EN: aura of each active fake instance of the lists that have one to send (size and transparency
 * drawn at random around the list values) */
void CHEAP_DisplayAllAuras(GLD_tdstViewportAttributes *p_stVpt)
{
    tdstCheapCharacterList *p_stList;
    ubiU32 ulList, ulI;
    MTH_tdxReal xSizeX, xSizeY;

    if (HIE_g_ulFakeInstanceCondition != 0)
        return;
    for (ulList = 0, p_stList = HIE_g_a_stCheapCharacterLists; ulList < HIE_g_ulNbCheapCharacterLists;
         ulList++, p_stList++) {
        if (p_stList->hAuraMaterial == NULL || p_stList->bSentThisFrame == 0)
            continue;
        p_stList->bSentThisFrame = 0;
        for (ulI = 0; ulI < p_stList->ulNbInstances; ulI++) {
            if (p_stList->a_stInstances[ulI].cActive == 0)
                continue;
            xSizeX = CHEAP_fn_xJitter(p_stList->stAuraColor.xX, p_stList->xAuraA);
            xSizeY = CHEAP_fn_xJitter(p_stList->stAuraColor.xY, p_stList->xAuraA);
            GLI_vSetGlobalAlpha(CHEAP_C_xAlphaScale * CHEAP_fn_xJitter(p_stList->stAuraColor.xZ, p_stList->xAuraB));
            GLI_vDrawWorldSprite(&p_stList->a_stInstances[ulI].stPosition.xX, p_stList->hAuraMaterial, xSizeX, xSizeY,
                                 p_stVpt, 1);
        }
    }
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
tdstCheapCharacterList HIE_g_a_stCheapCharacterLists[10];   /* données+0x16bd90 */
ubiU32 HIE_g_ulFakeInstanceCondition;   /* données+0x1f89e0 */
ubiU32 HIE_g_ulNbCheapCharacterLists;   /* données+0x16bd8c */
#endif /* R3_NATIVE */
