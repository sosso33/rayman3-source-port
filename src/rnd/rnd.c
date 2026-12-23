/*
 * rnd.c — module RND : lecture des tables aléatoires par canal, graine, réservation des canaux.
 * Globales : src/rnd/globals.tsv.
 * EN: rnd.c — RND module: reading of random tables by channel, seed, reservation of channels.
 * Globals: src/rnd/globals.tsv.
 */
#include "rnd.h"

extern RND_tdstRandomStructure RND_g_stRandomStructure;
extern ubiU32 RND_g_ulRandomShift;
extern ubiU8 RND_g_ucModuleId;

#define RND_C_ulShiftModulo 255             /* pas supplémentaire : RND_g_ulRandomShift modulo 255
                                             * EN: additional step: RND_g_ulRandomShift modulo 255 */
#define RND_C_ulErrTooManyChannels 5

/* Avance la position du canal : 1 + (RND_g_ulRandomShift mod 255), retour au début en fin de table
 * EN: Advances the channel position: 1 + (RND_g_ulRandomShift mod 255), back to the start at the end of table */
static ubiU32 RND_fn_ulNextValue(ubiU32 ulChannel)
{
    ubiU32 *p_ulIndex = &RND_g_stRandomStructure.a_ulIndex[ulChannel];
    ubiU32 ulIndex = *p_ulIndex;
    ubiU32 ulValue = RND_g_stRandomStructure.p_ulTable[ulIndex];
    ubiU32 ulNext = ulIndex + 1 + RND_g_ulRandomShift % RND_C_ulShiftModulo;   /* lu avant l'écriture
                                                                                * EN: read before the write */

    *p_ulIndex = ulNext;
    /* taille relue après l'écriture, comme l'original (lecture volatile : sinon clang la lit avant, le canal
     * pouvant désigner n'importe quel mot de la structure)
     * EN: size reread after the write, like the original (volatile read: otherwise clang reads it before, since the
     * channel may designate any word of the structure) */
    if (ulNext >= *(volatile ubiU32 *)&RND_g_stRandomStructure.ulSizeOfTable)
        *p_ulIndex = 0;
    return ulValue;
}

/* 0x1646c0 — réel aléatoire de [xMin, xMax] | EN: random float in [xMin, xMax] */
MTH_tdxReal RND_fn_xGetRealRandomValue(ubiU32 ulChannel, MTH_tdxReal xMin, MTH_tdxReal xMax)
{
    MTH_tdxReal xRange = xMax - xMin;
    MTH_tdxReal xInvMax = RND_g_stRandomStructure.xInvMaxValueInTable; /* lu avant d'avancer le canal
                                                                        * EN: read before advancing the channel */
    MTH_tdxReal xValue = (MTH_tdxReal)RND_fn_ulNextValue(ulChannel);

    return R3_FMA(xInvMax, xRange * xValue, xMin);
}

/* 0x164790 0x164840 — entier aléatoire de [lMin, lMax] | EN: random integer in [lMin, lMax] */
ubiS32 RND_fn_lGetLongRandomValue(ubiU32 ulChannel, ubiS32 lMin, ubiS32 lMax)
{
    ubiU32 ulRange = (ubiU32)(lMax + 1 - lMin);
    ubiU32 ulDivisor = RND_g_stRandomStructure.ulMaxValueInTable + 1;
    ubiU32 ulValue = RND_fn_ulNextValue(ulChannel);

    return lMin + (ubiS32)(ulRange * ulValue / ulDivisor);
}

/* 0x164900 — place le canal à la position lSeed (modulo la taille de la table ; 0 si négative)
 * EN: sets the channel to position lSeed (modulo the table size; 0 if negative) */
void RDN_fn_vSetRandomSeed(ubiU32 ulChannel, ubiS32 lSeed)
{
    ubiU32 ulIndex;

    if (lSeed < 0)
        ulIndex = 0;
    else
        ulIndex = (ubiU32)lSeed % RND_g_stRandomStructure.ulSizeOfTable;
    RND_g_stRandomStructure.a_ulIndex[ulChannel] = ulIndex;
}

/* 0x164970 — réserve un canal (erreur signalée au-delà de RND_C_ulMaxChannels, sans refus)
 * EN: reserves a channel (error signaled beyond RND_C_ulMaxChannels, without refusal) */
ubiS32 RND_fn_hReserveANewHandleIndex(void)
{
    if (RND_g_stRandomStructure.ulNumberOfChannels > RND_C_ulMaxChannels) {
        Erm_fn_ClearLastError(0);
        Erm_fn_v_UpdateLastError(7, RND_g_ucModuleId, 0, RND_C_ulErrTooManyChannels, -1, 255, 255, NULL);
    }
    return (ubiS32)RND_g_stRandomStructure.ulNumberOfChannels++;
}

/* 0x164a20 */
void RND_fn_vFirstInitRandom(void)
{
    if (RND_g_ucModuleId == 255)
        RND_g_ucModuleId = Erm_fn_ucInitErrMsg();
    RND_g_stRandomStructure.ulNumberOfChannels = 0;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
RND_tdstRandomStructure RND_g_stRandomStructure;   /* données+0x275070 */
ubiU8 RND_g_ucModuleId = 0xffu;   /* données+0x11b5c */
ubiU32 RND_g_ulRandomShift;   /* données+0x1f8928 */
#endif /* R3_NATIVE */
