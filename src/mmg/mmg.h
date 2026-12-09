/*
 * mmg.h — module Mmg (gestionnaire de mémoire bas niveau d'ACP) : blocs de mémoire de chaque module, canaux
 * (fils d'exécution) et mode d'allocation courant de chaque canal.
 *
 * Chaque module qui s'inscrit (Mmg_fn_v_InitMmg) reçoit une table de descriptions de blocs (16 octets chacune) ;
 * un bloc est créé par Mmg_fn_vInitSpecificBlock (GlobalAlloc), détruit par Mmg_fn_vDeleteBlock. Le mode
 * d'allocation d'un canal (Mmg_fn_v_SetModeAlloc) dit dans quel bloc de quel module vont les allocations
 * suivantes (bloc 255 : allocation dynamique). Disposition d'après les accès du code.
 * Le reste du module (Mmg_fn_vWhereIs, fn_p_vGenAlloc…) est dans src/ai_interp/misc.c (vue partielle
 * Mmg_tdstBlockInfo / Mmg_tdstModeInfo des mêmes structures).
 */
#ifndef R3_MMG_H
#define R3_MMG_H

#include "../platform/r3_base.h"
#include "../platform/r3_port.h"

/* Description d'un bloc (16 octets) */
typedef struct tdstBlockInfoPriv {
    char *p_cBeginBlock;                     /* +0x00 début (0xffffffff : bloc absent) */
    char *p_cEndBlock;                       /* +0x04 dernier octet du bloc */
    char *p_cFirstFree;                      /* +0x08 bloc dynamique : première zone libre ; statique : 0xffffffff */
    char *p_cMaxMem;                         /* +0x0c bloc statique : dernier octet utilisé (supposé) */
} tdstBlockInfoPriv;
R3_CHECK_OFFSET(tdstBlockInfoPriv, p_cMaxMem, 0x0c);

#define Mmg_C_p_cNoBlock ((char *)0xffffffff)

/* « Mot » des allocateurs Mmg : unité des tailles (en-tête et zones libres comptés en mots) et de l'alignement
 * minimal. 4 octets sur l'original (même code PowerPC) ; en natif 64 bits, taille d'un pointeur, pour que le lien
 * vers la zone libre suivante tienne dans un mot et que les données restent alignées sur 8. */
typedef R3_uintptr_t Mmg_tdxWord;
#define Mmg_C_ulWordSize ((ubiU32)sizeof(Mmg_tdxWord))
#define Mmg_C_ulWordMask (Mmg_C_ulWordSize - 1)

/* Zone libre d'un bloc dynamique (deux mots). Une zone allouée garde le premier mot (ulNbWords) comme en-tête et
 * ses données commencent au mot suivant. */
typedef struct tdstFreeZone {
    ubiU32 ulNbWords;                         /* +0x00 taille en mots, en-tête compris (début du mot) */
    struct tdstFreeZone *p_stNext;            /* +0x04 (64 bits : +0x08) zone libre suivante (adresse croissante) */
} tdstFreeZone;
R3_CHECK_OFFSET(tdstFreeZone, p_stNext, 0x04);

/* En-tête (un mot) de la zone allouée dont les données commencent en p */
#define Mmg_M_p_stZoneOf(p) ((tdstFreeZone *)((Mmg_tdxWord *)(p) - 1))

/* Mode d'allocation d'un canal (8 octets) */
typedef struct Mmg_tdstCurrentMode {
    ubiU8 ucModuleId;                        /* +0x00 */
    ubiU8 ucBlockId;                         /* +0x01 Mmg_C_ucDynamicBlock : allocation dynamique */
    ubiU8 aPad02[2];
    tdstBlockInfoPriv *p_stBlock;            /* +0x04 bloc courant (non mis à jour en mode dynamique) */
} Mmg_tdstCurrentMode;
R3_CHECK_OFFSET(Mmg_tdstCurrentMode, p_stBlock, 0x04);

#define Mmg_C_ucDynamicBlock 255

/* Canal (fil d'exécution) inscrit (8 octets) */
typedef struct Mmg_tdstChannel {
    ubiU32 ulThreadId;                       /* +0x00 */
    ubiU8 ucUnknown04;                       /* +0x04 deuxième argument de Mmg_fn_ucGiveChannelId (rôle inconnu) */
    ubiU8 aPad05[3];
} Mmg_tdstChannel;

/* Table des canaux (Mmg_g_stChannels, 0x20 octets) */
typedef struct Mmg_tdstChannels {
    ubiU8 ucNbChannels;                      /* +0x00 canaux utilisés (le canal 0 est réservé) */
    ubiU8 ucMaxChannels;                     /* +0x01 */
    ubiU8 aPad02[2];
    Mmg_tdstChannel *p_stChannel;            /* +0x04 */
    ubiU8 stCriticalSection[0x18];           /* +0x08 R3_CRITICAL_SECTION */
} Mmg_tdstChannels;
R3_CHECK_OFFSET(Mmg_tdstChannels, stCriticalSection, 0x08);

/* Mode de création d'un bloc (dernier argument de Mmg_fn_vInitSpecificBlock) */
#define Mmg_C_ucBlockModeStatic 0x01         /* bloc statique aligné, sans zones libres (supposé) */
#define Mmg_C_ucBlockModeFill 0x02           /* remplit le bloc neuf de 0xAA (débogage) */

void Mmg_fn_v_InitMmg(ubiU8 ucModuleId, ubiU8 ucNbBlocks, ubiU32 ulUnused);
void Mmg_fn_vFirstInitMmgModule(ubiU8 ucMaxChannels);
void Mmg_fn_v_SetModeAlloc(ubiU8 ucModuleId, ubiU8 ucBlockId, ubiU8 ucChannel);
ubiU8 Mmg_fn_ucGiveChannelId(ubiU32 ulThreadId, ubiU8 ucUnknown);
void Mmg_fn_vDeleteBlock(ubiU8 ucBlockId, ubiU8 ucModuleId, tdstBlockInfoPriv *p_stBlocksInfo);
void Mmg_fn_vInitSpecificBlock(ubiU8 ucBlockId, ubiU8 ucModuleId, tdstBlockInfoPriv *p_stBlocksInfo,
                               ubiU32 ulSize, ubiU32 ulMaxNbFree, ubiU8 ucAlignment, ubiU8 ucMode);

/* 0x15d820 — vide dans cette version. Nom d'après la table de traceback, absent de build/functions.tsv (le banc
 * ne peut ni la tester ni l'appeler) : écrite ici, en ligne */
static inline void Mmg_fn_vCheckAlignmentValidity(void)
{
}

/* --- autres modules --- */
void Erm_fn_v_UpdateLastError(ubiU16 uwFatalErrorLast, ubiU8 ucModuleId, ubiU32 ulChannel, ubiU16 uwErrorNumber,
                              ubiS32 lDebugLevel, ubiU8 ucOpenInfoWindow, ubiU8 ucStopForDebug,
                              char *szPersonalMsg);

#endif
