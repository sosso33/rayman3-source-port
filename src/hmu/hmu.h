/*
 * hmu.h — module HMU (gestionnaire de mémoire du moteur : blocs de la mémoire Mmg par phase de chargement).
 *
 * HMU découpe la mémoire en blocs Mmg numérotés (HMU_C_ucBlock…) : pour chaque phase (partie fixe, niveau,
 * transitions 1 et 2), un bloc « normal » (données durables) et un bloc « temporaire » ; plus un bloc pour les
 * données binaires. Les allocations courantes vont dans le bloc normal ou temporaire « actuel ».
 * Disposition d'après les accès du code.
 *
 * EN: hmu.h — HMU module (engine memory manager: blocks of the Mmg memory per loading phase).
 *
 * HMU splits memory into numbered Mmg blocks (HMU_C_ucBlock…): for each phase (fixed part, level,
 * transitions 1 and 2), a "normal" block (durable data) and a "temporary" block; plus one block for
 * binary data. Current allocations go into the "current" normal or temporary block.
 * Layout according to the code's accesses.
 */
#ifndef R3_HMU_H
#define R3_HMU_H

#include "../platform/r3_base.h"
#include "../platform/r3_port.h"
#include "../mmg/mmg.h"
#include "../erm/erm.h"

/* Numéros des blocs Mmg gérés par HMU | EN: Numbers of the Mmg blocks managed by HMU */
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

/* État du gestionnaire (HMU_g_stMemoryInfo, 0x40 octets) | EN: Manager state (HMU_g_stMemoryInfo, 0x40 bytes) */
typedef struct HMU_tdstMemoryInfo {
    ubiU32 ulActualNormalBlock;               /* +0x00 bloc des allocations normales courantes
                                               * EN: +0x00 block of the current normal allocations */
    ubiU32 ulActualTempBlock;                 /* +0x04 bloc des allocations temporaires courantes
                                               * EN: +0x04 block of the current temporary allocations */
    ubiU8 a_ucBlockFlag[HMU_C_ucNbBlocks];    /* +0x08 rôle inconnu : remis à 0 à la création du bloc
                                               * EN: +0x08 role unknown: reset to 0 when the block is created */
    ubiU8 a_bBlockCreated[HMU_C_ucNbBlocks];  /* +0x11 bloc créé (1 après Init…Memory, 0 après Delete…)
                                               * EN: +0x11 block created (1 after Init…Memory, 0 after Delete…) */
    ubiU8 aPad1a[2];                          /* +0x1a */
    ubiU32 a_ulNbAllocations[HMU_C_ucNbBlocks]; /* +0x1c allocations vivantes par bloc (supposé : décrémenté par HMU_fn_vFree)
                                                 * EN: +0x1c live allocations per block (assumed: decremented by
                                                 * HMU_fn_vFree) */
} HMU_tdstMemoryInfo;
R3_CHECK_OFFSET(HMU_tdstMemoryInfo, a_bBlockCreated, 0x11);
R3_CHECK_OFFSET(HMU_tdstMemoryInfo, a_ulNbAllocations, 0x1c);

/* Table des blocs du son alloués par malloc tant que HMU n'est pas initialisé (HMU_g_a_p_vSndBlocks)
 * EN: Table of sound blocks allocated by malloc as long as HMU is not initialized (HMU_g_a_p_vSndBlocks) */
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

void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 bTemporary);
void *HMU_fn_p_vRealloc(void *p_vBlock, ubiU32 ulSize, ubiU8 bTemporary);
void HMU_fn_vFree(void **p_p_vBlock, ubiU8 bTemporary);
void HMU_fn_vFirstInit(void);
ubiU8 HMU_fn_ucGetActualNormalMemoryBlockUsed(void);

/* --- fonctions d'autres modules (Mmg et Erm : src/mmg/mmg.h, src/erm/erm.h ; reste de Mmg : ai_interp) ---
 * EN: --- functions of other modules (Mmg and Erm: src/mmg/mmg.h, src/erm/erm.h; rest of Mmg: ai_interp) --- */
void Mmg_fn_vWhereIs(void *p_vAddress, ubiU16 *p_uwBlockId, void **p_p_vBegin);
void Mmg_fn_vEnableAllocationError(void);
void Mmg_fn_vDisableAllocationError(void);
void *fn_p_vGenAlloc(ubiU32 ulSize, ubiU8 ucChannel);
void *fn_p_vGenRealloc(void *p_vBlock, ubiU32 ulSize, ubiU8 ucChannel);
void fn_vGenFree(void *p_vBlock, ubiU8 ucChannel);
ubiU8 Erm_fn_ucInitErrMsg(void);

#endif
