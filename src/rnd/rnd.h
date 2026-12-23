/*
 * rnd.h — module RND : tables de nombres aléatoires précalculées, une position de lecture par canal.
 * EN: rnd.h — RND module: tables of precomputed random numbers, one read position per channel.
 */
#ifndef R3_RND_H
#define R3_RND_H

#include "../platform/r3_base.h"

#define RND_C_ulMaxChannels 50

/* Table aléatoire (RND_g_stRandomStructure) | EN: Random table (RND_g_stRandomStructure) */
typedef struct RND_tdstRandomStructure {
    ubiU32 ulSizeOfTable;                     /* +0x00 nombre de valeurs de la table
                                               * EN: +0x00 number of values in the table */
    ubiU32 a_ulIndex[RND_C_ulMaxChannels];    /* +0x04 position de lecture de chaque canal
                                               * EN: +0x04 read position of each channel */
    ubiU32 ulNumberOfChannels;                /* +0xcc canaux réservés | EN: +0xcc reserved channels */
    ubiU32 ulMaxValueInTable;                 /* +0xd0 plus grande valeur de la table
                                               * EN: +0xd0 largest value of the table */
    MTH_tdxReal xInvMaxValueInTable;          /* +0xd4 1 / ulMaxValueInTable (supposé)
                                               * EN: +0xd4 1 / ulMaxValueInTable (assumed) */
    ubiU32 *p_ulTable;                        /* +0xd8 valeurs | EN: +0xd8 values */
} RND_tdstRandomStructure;
R3_CHECK_OFFSET(RND_tdstRandomStructure, ulNumberOfChannels, 0xcc);
R3_CHECK_OFFSET(RND_tdstRandomStructure, p_ulTable, 0xd8);

MTH_tdxReal RND_fn_xGetRealRandomValue(ubiU32 ulChannel, MTH_tdxReal xMin, MTH_tdxReal xMax);
ubiS32 RND_fn_lGetLongRandomValue(ubiU32 ulChannel, ubiS32 lMin, ubiS32 lMax);
void RDN_fn_vSetRandomSeed(ubiU32 ulChannel, ubiS32 lSeed);
ubiS32 RND_fn_hReserveANewHandleIndex(void);
void RND_fn_vFirstInitRandom(void);

/* --- fonctions d'autres modules --- | EN: --- functions of other modules --- */
void Erm_fn_ClearLastError(ubiU32 ulChannel);
void Erm_fn_v_UpdateLastError(ubiU16 uwModuleId, ubiU8 ucChannel, ubiU32 ulErrorNumber, ubiU16 uwSeverity,
                              ubiS32 lDebugLevel, ubiU8 ucTypeOfError, ubiU8 ucMode, char *szMessage);
ubiU8 Erm_fn_ucInitErrMsg(void);

#endif
