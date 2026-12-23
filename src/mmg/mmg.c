/*
 * mmg.c — module Mmg : inscription des modules, canaux, mode d'allocation, création et destruction des blocs.
 * Globales : src/mmg/globals.tsv (et src/ai_interp/globals.tsv pour celles déjà nommées par l'IA).
 * EN: mmg.c — Mmg module: registration of modules, channels, allocation mode, creation and destruction of
 * blocks.
 * Globals: src/mmg/globals.tsv (and src/ai_interp/globals.tsv for those already named by the AI).
 */
#include "mmg.h"

#define Mmg_C_ucMaxModules 255               /* entrées de MMG_g_a_p_stBlockInfoPriv remises à zéro
                                              * EN: entries of MMG_g_a_p_stBlockInfoPriv reset to zero */
#define Mmg_C_uwErrorFatalLast 29            /* premier argument de Erm_fn_v_UpdateLastError pour Mmg (supposé)
                                              * EN: first argument of Erm_fn_v_UpdateLastError for Mmg (assumed) */
#define Mmg_C_uwErrorMisaligned 2            /* GlobalAlloc a rendu une adresse mal alignée (supposé)
                                              * EN: GlobalAlloc returned a misaligned address (assumed) */
#define Mmg_C_uwErrorNotEnoughMemory 31      /* GlobalAlloc a échoué (supposé) | EN: GlobalAlloc failed (assumed) */
/* remplissage de débogage d'un bloc dynamique (un mot ; 0xAAAAAAAA sur l'original)
 * EN: debug fill of a dynamic block (one word; 0xAAAAAAAA on the original) */
#define Mmg_C_ulFillWord ((Mmg_tdxWord)0xAAAAAAAAAAAAAAAAull)
#define Mmg_C_ucFillByte 0xAA                /* remplissage de débogage d'un bloc statique
                                              * EN: debug fill of a static block */

extern tdstBlockInfoPriv *MMG_g_a_p_stBlockInfoPriv[];
extern ubiU8 Mmg_g_a_ucNbBlocksOfModule[];
extern Mmg_tdstCurrentMode *Mmg_g_p_stCurrentModeInfo;
extern Mmg_tdstChannels Mmg_g_stChannels;
extern ubiU8 Mmg_g_ucModuleId;

/* 0x15b970 — inscrit les blocs du module ucModuleId : table de ucNbBlocks descriptions, toutes « absentes »
 * EN: registers the blocks of module ucModuleId: table of ucNbBlocks descriptions, all "absent" */
void Mmg_fn_v_InitMmg(ubiU8 ucModuleId, ubiU8 ucNbBlocks, ubiU32 ulUnused)
{
    tdstBlockInfoPriv *p_stBlock;
    ubiU8 i;

    if (ucNbBlocks == 0)
        return;
    p_stBlock = (tdstBlockInfoPriv *)GlobalAlloc(0, ucNbBlocks * sizeof(tdstBlockInfoPriv));
    MMG_g_a_p_stBlockInfoPriv[ucModuleId] = p_stBlock;
    for (i = 0; i < ucNbBlocks; i++, p_stBlock++)
        p_stBlock->p_cBeginBlock = Mmg_C_p_cNoBlock;
    Mmg_g_a_ucNbBlocksOfModule[ucModuleId] = ucNbBlocks;
}

/* 0x15ba90 — première initialisation : modes et canaux pour ucMaxChannels canaux, aucun module inscrit
 * EN: first initialization: modes and channels for ucMaxChannels channels, no module registered */
void Mmg_fn_vFirstInitMmgModule(ubiU8 ucMaxChannels)
{
    ubiU8 i;

    Mmg_g_p_stCurrentModeInfo = (Mmg_tdstCurrentMode *)GlobalAlloc(0, ucMaxChannels * sizeof(Mmg_tdstCurrentMode));
    Mmg_g_stChannels.p_stChannel = (Mmg_tdstChannel *)GlobalAlloc(0, ucMaxChannels * sizeof(Mmg_tdstChannel));
    Mmg_g_stChannels.ucMaxChannels = ucMaxChannels;
    Mmg_g_stChannels.ucNbChannels = 1;
    for (i = 0; i < Mmg_C_ucMaxModules; i++)
        MMG_g_a_p_stBlockInfoPriv[i] = NULL;
    InitializeCriticalSection((R3_CRITICAL_SECTION *)Mmg_g_stChannels.stCriticalSection);
}

/* 0x15bbc0 — les allocations suivantes du canal ucChannel iront dans le bloc ucBlockId du module ucModuleId
 * EN: the following allocations of channel ucChannel will go into block ucBlockId of module ucModuleId */
void Mmg_fn_v_SetModeAlloc(ubiU8 ucModuleId, ubiU8 ucBlockId, ubiU8 ucChannel)
{
    Mmg_g_p_stCurrentModeInfo[ucChannel].ucBlockId = ucBlockId;
    Mmg_g_p_stCurrentModeInfo[ucChannel].ucModuleId = ucModuleId;
    if (ucBlockId != Mmg_C_ucDynamicBlock)
        Mmg_g_p_stCurrentModeInfo[ucChannel].p_stBlock = &MMG_g_a_p_stBlockInfoPriv[ucModuleId][ucBlockId];
}

/* 0x15bc40 — canal du fil ulThreadId : cherché parmi les entrées libres (ucUnknown04 nul) à partir de 1 ; sinon
 * inscrit dans la première entrée qui arrête la recherche (le nombre de canaux augmente si c'est la dernière)
 * EN: channel of thread ulThreadId: searched among the free entries (ucUnknown04 zero) from 1; otherwise
 * registered in the first entry that stops the search (the channel count increases if it is the last one) */
ubiU8 Mmg_fn_ucGiveChannelId(ubiU32 ulThreadId, ubiU8 ucUnknown)
{
    ubiU8 ucChannel = 1;
    ubiU8 bFound = 0;
    Mmg_tdstChannel *p_stChannel = Mmg_g_stChannels.p_stChannel + 1;   /* lu avant la section critique
                                                                        * EN: read before the critical section */
    ubiU8 ucNbChannels;
    ubiU8 ucUnknown04;

    EnterCriticalSection((R3_CRITICAL_SECTION *)Mmg_g_stChannels.stCriticalSection);
    ucNbChannels = Mmg_g_stChannels.ucNbChannels;
    while (ucChannel < ucNbChannels && bFound == 0 && (ucUnknown04 = p_stChannel->ucUnknown04) == 0) {
        if (p_stChannel->ulThreadId == ulThreadId && ucUnknown04 == ucUnknown) {
            bFound = 255;
        } else {
            ucChannel++;
            p_stChannel++;
        }
    }
    if (bFound != 0) {
        LeaveCriticalSection((R3_CRITICAL_SECTION *)Mmg_g_stChannels.stCriticalSection);
        return ucChannel;
    }
    p_stChannel->ulThreadId = ulThreadId;
    p_stChannel->ucUnknown04 = ucUnknown;
    if (ucChannel == Mmg_g_stChannels.ucNbChannels)
        Mmg_g_stChannels.ucNbChannels = (ubiU8)(Mmg_g_stChannels.ucNbChannels + 1);
    LeaveCriticalSection((R3_CRITICAL_SECTION *)Mmg_g_stChannels.stCriticalSection);
    return ucChannel;
}

/* 0x15d4f0 — rend la mémoire du bloc et le marque absent | EN: releases the block's memory and marks it absent */
void Mmg_fn_vDeleteBlock(ubiU8 ucBlockId, ubiU8 ucModuleId, tdstBlockInfoPriv *p_stBlocksInfo)
{
    GlobalFree(p_stBlocksInfo[ucBlockId].p_cBeginBlock);
    p_stBlocksInfo[ucBlockId].p_cBeginBlock = Mmg_C_p_cNoBlock;
}

/* Arrondit ulValue (taille ou adresse) au multiple de ucAlignment supérieur (ulMask = ucAlignment - 1,
 * puissance de 2)
 * EN: Rounds ulValue (size or address) up to the next multiple of ucAlignment (ulMask = ucAlignment - 1,
 * power of 2) */
static R3_uintptr_t Mmg_fn_ulAlignUp(R3_uintptr_t ulValue, ubiU8 ucAlignment, R3_uintptr_t ulMask)
{
    if (ulValue & ulMask)
        ulValue = ucAlignment + (ulValue & ~ulMask);
    return ulValue;
}

/* 0x15d580 — crée le bloc ucBlockId : GlobalAlloc de la taille arrondie, puis en-tête selon le mode.
 * Bloc dynamique : une seule zone libre (taille en mots, suivante nulle) au début ; bloc statique : en-tête de
 * 3 octets (décalage, alignement, mode) et marque 0xE123456E après le premier octet libre
 * EN: creates block ucBlockId: GlobalAlloc of the rounded size, then header according to the mode.
 * Dynamic block: a single free area (size in words, next one null) at the start; static block: 3-byte
 * header
 * (offset, alignment, mode) and mark 0xE123456E after the first free byte */
void Mmg_fn_vInitSpecificBlock(ubiU8 ucBlockId, ubiU8 ucModuleId, tdstBlockInfoPriv *p_stBlocksInfo,
                               ubiU32 ulSize, ubiU32 ulMaxNbFree, ubiU8 ucAlignment, ubiU8 ucMode)
{
    tdstBlockInfoPriv *p_stBlock = &p_stBlocksInfo[ucBlockId];
    ubiU8 bStatic = ucMode & Mmg_C_ucBlockModeStatic;
    ubiU8 ucAlign;
    ubiU32 ulMask;
    char *p_cBlock;

    if (bStatic == 0) {
        ucAlign = (ubiU8)Mmg_C_ulWordSize;
    } else {
        ucAlign = ucAlignment;
        ulSize = (ubiU32)Mmg_fn_ulAlignUp(ulSize, ucAlignment, (ubiU32)ucAlignment - 1);
        ulSize += 3;
    }
    ulMask = (ubiU32)ucAlign - 1;
    ulSize = (ubiU32)Mmg_fn_ulAlignUp(ulSize, ucAlign, ulMask);

    p_cBlock = (char *)GlobalAlloc(0, ulSize);
    if ((R3_uintptr_t)p_cBlock != Mmg_fn_ulAlignUp((R3_uintptr_t)p_cBlock, ucAlign, ulMask))
        Erm_fn_v_UpdateLastError(Mmg_C_uwErrorFatalLast, Mmg_g_ucModuleId, 0, Mmg_C_uwErrorMisaligned, -1, 255, 255,
                                 NULL);
    if (p_cBlock == NULL) {
        Erm_fn_v_UpdateLastError(Mmg_C_uwErrorFatalLast, Mmg_g_ucModuleId, 0, Mmg_C_uwErrorNotEnoughMemory, -1, 255,
                                 255, NULL);
        return;
    }

    p_stBlock->p_cBeginBlock = p_cBlock;
    p_stBlock->p_cEndBlock = p_cBlock + ulSize - 1;

    if (bStatic == 0) {
        Mmg_tdxWord *p_ulFill;

        p_stBlock->p_cFirstFree = p_cBlock;
        p_stBlock->p_cMaxMem = p_cBlock;
        ((tdstFreeZone *)p_cBlock)->ulNbWords = ulSize / Mmg_C_ulWordSize;   /* zone libre : taille en mots
                                                                              * EN: free area: size in words */
        ((tdstFreeZone *)p_cBlock)->p_stNext = NULL;                         /* zone libre suivante
                                                                              * EN: next free area */
        if ((ucMode & Mmg_C_ucBlockModeFill) == 0)
            return;
        /* sic : 2 mots retirés, mais le remplissage commence au 5e mot (déborde de 2 mots, comme l'original)
         * EN: sic: 2 words removed, but the fill starts at the 5th word (overflows by 2 words, like the original) */
        ulSize -= (ubiU32)(ucAlign * 2) & 0x1fe;
        for (p_ulFill = (Mmg_tdxWord *)p_cBlock + 4; ulSize != 0; ulSize -= ucAlign, p_ulFill++)
            *p_ulFill = Mmg_C_ulFillWord;
    } else {
        char *p_cFill;
        ubiU8 ucOffset;

        p_stBlock->p_cMaxMem = p_cBlock + 3;
        p_stBlock->p_cMaxMem = (char *)Mmg_fn_ulAlignUp((R3_uintptr_t)(p_cBlock + 3), ucAlign, ulMask) - 1;
        p_stBlock->p_cFirstFree = Mmg_C_p_cNoBlock;
        if (ucMode & Mmg_C_ucBlockModeFill) {
            for (p_cFill = p_stBlock->p_cMaxMem + 1; !(p_cFill > p_stBlock->p_cEndBlock); p_cFill++)
                *p_cFill = (char)Mmg_C_ucFillByte;
        }
        /* en-tête : décalage du premier octet utilisable, alignement, mode
         * EN: header: offset of the first usable byte, alignment, mode */
        ucOffset = 3;
        if (ulMask & 3)
            ucOffset = (ubiU8)(ucAlign + (~ulMask & 3));
        p_cBlock = p_stBlock->p_cBeginBlock;
        p_cBlock[0] = (char)ucOffset;
        p_cBlock[1] = (char)ucAlign;
        p_cBlock[2] = (char)ucMode;
        if ((ubiU32)(p_stBlock->p_cEndBlock - p_stBlock->p_cMaxMem) < 4)
            return;
        /* marque de fin (mot 0xE123456E recopié octet par octet, dans l'ordre de la mémoire du PowerPC)
         * EN: end mark (word 0xE123456E copied byte by byte, in PowerPC memory order) */
        p_cFill = p_stBlock->p_cMaxMem + 1;
        p_cFill[0] = (char)0xE1;
        p_cFill[1] = (char)0x23;
        p_cFill[2] = (char)0x45;
        p_cFill[3] = (char)0x6E;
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
tdstBlockInfoPriv *MMG_g_a_p_stBlockInfoPriv[256];   /* données+0x274c3c */
Mmg_tdstChannels Mmg_g_stChannels;   /* données+0x274b18 */
ubiU8 Mmg_g_ucModuleId = 0xffu;   /* données+0x133c6 */
#endif /* R3_NATIVE */
