/*
 * hmu.h — module HMU (gestionnaire de mémoire du moteur : blocs de la mémoire Mmg par phase de chargement).
 *
 * HMU découpe la mémoire en blocs Mmg numérotés (HMU_C_ucBlock…) : pour chaque phase (partie fixe, niveau,
 * transitions 1 et 2), un bloc « normal » (données durables) et un bloc « temporaire » ; plus un bloc pour les
 * données binaires. Les allocations courantes vont dans le bloc normal ou temporaire « actuel ».
 * Disposition d'après les accès du code.
 */
#ifndef R3_HMU_H
#define R3_HMU_H

#include "../platform/r3_base.h"
#include "../platform/r3_port.h"

/* Numéros des blocs Mmg gérés par HMU */
#define HMU_C_ucBlockFixNormal 0
#define HMU_C_ucBlockFixTemp 1
#define HMU_C_ucBlockLevelNormal 2
#define HMU_C_ucBlockLevelTemp 3
#define HMU_C_ucBlockTransition1Normal 4
#define HMU_C_ucBlockTransition1Temp 5
#define HMU_C_ucBlockTransition2Normal 6
#define HMU_C_ucBlockTransition2Temp 7
#define HMU_C_ucBlockBinary 8
#define HMU_C_ucNbBlocks 9

/* État du gestionnaire (HMU_g_stMemoryInfo, 0x40 octets) */
typedef struct HMU_tdstMemoryInfo {
    ubiU32 ulActualNormalBlock;               /* +0x00 bloc des allocations normales courantes */
    ubiU32 ulActualTempBlock;                 /* +0x04 bloc des allocations temporaires courantes */
    ubiU8 a_ucBlockFlag[HMU_C_ucNbBlocks];    /* +0x08 rôle inconnu : remis à 0 à la création du bloc */
    ubiU8 a_bBlockCreated[HMU_C_ucNbBlocks];  /* +0x11 bloc créé (1 après Init…Memory, 0 après Delete…) */
    ubiU8 aPad1a[2];                          /* +0x1a */
    ubiU32 a_ulNbAllocations[HMU_C_ucNbBlocks]; /* +0x1c allocations vivantes par bloc (supposé : décrémenté par HMU_fn_vFree) */
} HMU_tdstMemoryInfo;
R3_CHECK_OFFSET(HMU_tdstMemoryInfo, a_bBlockCreated, 0x11);
R3_CHECK_OFFSET(HMU_tdstMemoryInfo, a_ulNbAllocations, 0x1c);

/* Description d'un bloc dans le gestionnaire Mmg (opaque ici) */
typedef struct tdstBlockInfoPriv tdstBlockInfoPriv;

/* Table des blocs du son alloués par malloc tant que HMU n'est pas initialisé (HMU_g_a_p_vSndBlocks) */
#define HMU_C_ulNbSndBlocks 1000

void HMU_fn_vEnterCriticalSection(void);
void HMU_fn_vLeaveCriticalSection(void);
void HMU_fn_vCreateCriticalSection(void);
void *HMU_fn_pvSndMalloc(ubiU32 ulSize);
void *HMU_fn_p_vSndRealloc(void *p_vBlock, ubiU32 ulSize);
void HMU_fn_vSndFree(void **p_p_vBlock);
ubiU8 HMU_fn_ucGetActualTempMemoryBlockUsed(void);
void HMU_fn_vSetActualTempMemoryBlock(ubiU8 ucBlock);
ACP_tdxBool HMU_fn_bIsInitialized(void);

/* --- fonctions HMU pas encore recompilées (appellent du code sans nom de Mmg) --- */
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);
void *HMU_fn_p_vRealloc(void *p_vBlock, ubiU32 ulSize, ubiU8 ucChannel);
void HMU_fn_vFree(void **p_p_vBlock, ubiU8 ucChannel);

/* --- fonctions d'autres modules pas encore recompilées --- */
void Mmg_fn_vInitSpecificBlock(ubiU8 ucBlockId, ubiU8 ucModuleId, tdstBlockInfoPriv *p_stBlocksInfo,
                               ubiU32 ulSize, ubiU32 ulMaxNbFree, ubiU8 ucAlignment, ubiU8 ucMode);
void Mmg_fn_vWhereIs(void *p_vAddress, ubiU16 *p_uwBlockId, void **p_p_vBegin);
void Erm_fn_ClearLastError(ubiU32 ulChannel);
void Erm_fn_v_UpdateLastError(ubiU16 uwModuleId, ubiU8 ucChannel, ubiU32 ulErrorNumber, ubiU16 uwSeverity,
                              ubiS32 lDebugLevel, ubiU8 ucTypeOfError, ubiU8 ucMode, char *szMessage);
void Mmg_fn_vDeleteBlock(ubiU8 ucBlockId, ubiU8 ucModuleId, tdstBlockInfoPriv *p_stBlocksInfo);

#endif
