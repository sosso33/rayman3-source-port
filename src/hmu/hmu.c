/*
 * hmu.c — module HMU : création, destruction et choix des blocs de mémoire par phase de chargement.
 * Globales : src/hmu/globals.tsv. Chaque fonction publique travaille en section critique.
 */
#include "hmu.h"

/* Paramètres passés à Mmg_fn_vInitSpecificBlock pour tous les blocs HMU */
#define HMU_C_ulMaxNbFree 0x18600           /* 99 840 : nombre maximal de zones libres (supposé) */
#define HMU_C_ucAlignment 4
#define HMU_C_ucModeNormal 13               /* mode d'un bloc normal (supposé) */
#define HMU_C_ucModeTemp 12                 /* mode d'un bloc temporaire ou binaire (supposé) */

extern ubiU8 HMU_g_bIsInitialized;
extern ubiU8 HMU_g_ucModuleId;              /* identifiant du module auprès de Mmg/Erm */
extern HMU_tdstMemoryInfo HMU_g_stMemoryInfo;
extern tdstBlockInfoPriv *Mmg_g_a_p_stBlocksInfoOfModule[]; /* descriptions des blocs, par module */

/* 0x130c10 */
ACP_tdxBool HMU_fn_bIsInitialized(void)
{
    return HMU_g_bIsInitialized;
}

/* 0x130490 : bloc des allocations temporaires courantes */
ubiU8 HMU_fn_ucGetActualTempMemoryBlockUsed(void)
{
    ubiU8 ucBlock;

    HMU_fn_vEnterCriticalSection();
    ucBlock = (ubiU8)HMU_g_stMemoryInfo.ulActualTempBlock;
    HMU_fn_vLeaveCriticalSection();
    return ucBlock;
}

/* 0x130510 : bloc des allocations normales courantes */
ubiU8 HMU_fn_ucGetActualNormalMemoryBlockUsed(void)
{
    ubiU8 ucBlock;

    HMU_fn_vEnterCriticalSection();
    ucBlock = (ubiU8)HMU_g_stMemoryInfo.ulActualNormalBlock;
    HMU_fn_vLeaveCriticalSection();
    return ucBlock;
}

/* Les numéros de blocs normaux sont des constantes ; l'original passe quand même par la section critique. */

/* 0x12fd60 */
ubiU8 HMU_fn_ucGetTransition2NormalMemoryBlock(void)
{
    HMU_fn_vEnterCriticalSection();
    HMU_fn_vLeaveCriticalSection();
    return HMU_C_ucBlockTransition2Normal;
}

/* 0x12fdd0 */
ubiU8 HMU_fn_ucGetTransition1NormalMemoryBlock(void)
{
    HMU_fn_vEnterCriticalSection();
    HMU_fn_vLeaveCriticalSection();
    return HMU_C_ucBlockTransition1Normal;
}

/* 0x1303c0 */
ubiU8 HMU_fn_ucGetLevelNormalMemoryBlock(void)
{
    HMU_fn_vEnterCriticalSection();
    HMU_fn_vLeaveCriticalSection();
    return HMU_C_ucBlockLevelNormal;
}

/* 0x130430 */
ubiU8 HMU_fn_ucGetFixNormalMemoryBlock(void)
{
    HMU_fn_vEnterCriticalSection();
    HMU_fn_vLeaveCriticalSection();
    return HMU_C_ucBlockFixNormal;
}

/* 0x130590 */
void HMU_fn_vSetActualTempMemoryBlock(ubiU8 ucBlock)
{
    HMU_fn_vEnterCriticalSection();
    HMU_g_stMemoryInfo.ulActualTempBlock = ucBlock;
    HMU_fn_vLeaveCriticalSection();
}

/* 0x130610 */
void HMU_fn_vSetActualNormalMemoryBlock(ubiU8 ucBlock)
{
    HMU_fn_vEnterCriticalSection();
    HMU_g_stMemoryInfo.ulActualNormalBlock = ucBlock;
    HMU_fn_vLeaveCriticalSection();
}

/* Choisit les blocs normal et temporaire courants */
static void HMU_fn_vSetActualBlocks(ubiU32 ulNormalBlock, ubiU32 ulTempBlock)
{
    HMU_tdstMemoryInfo *p_stInfo = &HMU_g_stMemoryInfo;

    HMU_fn_vEnterCriticalSection();
    p_stInfo->ulActualNormalBlock = ulNormalBlock;
    p_stInfo->ulActualTempBlock = ulTempBlock;
    HMU_fn_vLeaveCriticalSection();
}

/* 0x12fc40 : mode binaire : seul le bloc normal change */
void HMU_fn_vSetMemoriesInBinaryMode(void)
{
    HMU_fn_vEnterCriticalSection();
    HMU_g_stMemoryInfo.ulActualNormalBlock = HMU_C_ucBlockBinary;
    HMU_fn_vLeaveCriticalSection();
}

/* 0x12fe40 */
void HMU_fn_vSetMemoriesInTransition2Mode(void)
{
    HMU_fn_vSetActualBlocks(HMU_C_ucBlockTransition2Normal, HMU_C_ucBlockTransition2Temp);
}

/* 0x12fec0 */
void HMU_fn_vSetMemoriesInTransition1Mode(void)
{
    HMU_fn_vSetActualBlocks(HMU_C_ucBlockTransition1Normal, HMU_C_ucBlockTransition1Temp);
}

/* 0x130690 */
void HMU_fn_vSetMemoriesInLevelMode(void)
{
    HMU_fn_vSetActualBlocks(HMU_C_ucBlockLevelNormal, HMU_C_ucBlockLevelTemp);
}

/* 0x130710 */
void HMU_fn_vSetMemoriesInFixMode(void)
{
    HMU_fn_vSetActualBlocks(HMU_C_ucBlockFixNormal, HMU_C_ucBlockFixTemp);
}

/* Crée le bloc Mmg ucBlock de ulSize octets et le marque créé */
static void HMU_fn_vInitBlock(ubiU8 ucBlock, ubiU32 ulSize, ubiU8 ucMode)
{
    ubiU8 ucModuleId;

    HMU_fn_vEnterCriticalSection();
    ucModuleId = HMU_g_ucModuleId;
    Mmg_fn_vInitSpecificBlock(ucBlock, ucModuleId, Mmg_g_a_p_stBlocksInfoOfModule[ucModuleId], ulSize,
                              HMU_C_ulMaxNbFree, HMU_C_ucAlignment, ucMode);
    HMU_g_stMemoryInfo.a_ucBlockFlag[ucBlock] = 0;
    HMU_g_stMemoryInfo.a_bBlockCreated[ucBlock] = 1;
    HMU_fn_vLeaveCriticalSection();
}

/* Détruit les blocs normal et temporaire d'une phase */
static void HMU_fn_vDeleteBlocks(ubiU8 ucNormalBlock, ubiU8 ucTempBlock)
{
    ubiU8 ucModuleId;

    HMU_fn_vEnterCriticalSection();
    ucModuleId = HMU_g_ucModuleId;
    Mmg_fn_vDeleteBlock(ucNormalBlock, ucModuleId, Mmg_g_a_p_stBlocksInfoOfModule[ucModuleId]);
    ucModuleId = HMU_g_ucModuleId;
    HMU_g_stMemoryInfo.a_bBlockCreated[ucNormalBlock] = 0;
    Mmg_fn_vDeleteBlock(ucTempBlock, ucModuleId, Mmg_g_a_p_stBlocksInfoOfModule[ucModuleId]);
    HMU_g_stMemoryInfo.a_bBlockCreated[ucTempBlock] = 0;
    HMU_fn_vLeaveCriticalSection();
}

/* 0x12fcb0 */
void HMU_fn_vInitBinaryMemory(ubiU32 ulSize)
{
    HMU_fn_vInitBlock(HMU_C_ucBlockBinary, ulSize, HMU_C_ucModeTemp);
}

/* 0x1300c0 */
void HMU_fn_vInitTempTransition2Memory(ubiU32 ulSize)
{
    HMU_fn_vInitBlock(HMU_C_ucBlockTransition2Temp, ulSize, HMU_C_ucModeTemp);
}

/* 0x130180 */
void HMU_fn_vInitNormalTransition2Memory(ubiU32 ulSize)
{
    HMU_fn_vInitBlock(HMU_C_ucBlockTransition2Normal, ulSize, HMU_C_ucModeNormal);
}

/* 0x130240 */
void HMU_fn_vInitTempTransition1Memory(ubiU32 ulSize)
{
    HMU_fn_vInitBlock(HMU_C_ucBlockTransition1Temp, ulSize, HMU_C_ucModeTemp);
}

/* 0x130300 */
void HMU_fn_vInitNormalTransition1Memory(ubiU32 ulSize)
{
    HMU_fn_vInitBlock(HMU_C_ucBlockTransition1Normal, ulSize, HMU_C_ucModeNormal);
}

/* 0x130850 */
void HMU_fn_vInitTempLevelMemory(ubiU32 ulSize)
{
    HMU_fn_vInitBlock(HMU_C_ucBlockLevelTemp, ulSize, HMU_C_ucModeTemp);
}

/* 0x130900 */
void HMU_fn_vInitNormalLevelMemory(ubiU32 ulSize)
{
    HMU_fn_vInitBlock(HMU_C_ucBlockLevelNormal, ulSize, HMU_C_ucModeNormal);
}

/* 0x1309c0 */
void HMU_fn_vInitTempFixMemory(ubiU32 ulSize)
{
    HMU_fn_vInitBlock(HMU_C_ucBlockFixTemp, ulSize, HMU_C_ucModeTemp);
}

/* 0x130a70 */
void HMU_fn_vInitNormalFixMemory(ubiU32 ulSize)
{
    HMU_fn_vInitBlock(HMU_C_ucBlockFixNormal, ulSize, HMU_C_ucModeNormal);
}

/* 0x12ff40 */
void HMU_fn_vDeleteTransition2Memories(void)
{
    HMU_fn_vDeleteBlocks(HMU_C_ucBlockTransition2Normal, HMU_C_ucBlockTransition2Temp);
}

/* 0x130000 */
void HMU_fn_vDeleteTransition1Memories(void)
{
    HMU_fn_vDeleteBlocks(HMU_C_ucBlockTransition1Normal, HMU_C_ucBlockTransition1Temp);
}

/* 0x130790 */
void HMU_fn_vDeleteLevelMemories(void)
{
    HMU_fn_vDeleteBlocks(HMU_C_ucBlockLevelNormal, HMU_C_ucBlockLevelTemp);
}
