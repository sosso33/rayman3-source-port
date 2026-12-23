/*
 * memory.c — allocation de la mémoire du moteur (fonctions sans préfixe du gestionnaire Mmg) : libération
 * générique, libération dans un bloc statique (liste de zones libres triée par adresse, zones voisines fusionnées),
 * allocation et réallocation dynamiques (GlobalAlloc).
 *
 * Une zone allouée est précédée d'un mot : sa taille en mots, en-tête compris. Une zone libre d'un bloc garde ce
 * mot et range dans le mot suivant l'adresse de la zone libre suivante. Le mot (Mmg_tdxWord) fait 4 octets sur
 * l'original et la taille d'un pointeur en natif 64 bits. Types : src/mmg/mmg.h.
 *
 * EN: memory.c — allocation of engine memory (unprefixed functions of the Mmg manager): generic release,
 * release within a static block (list of free areas sorted by address, neighboring areas merged),
 * dynamic allocation and reallocation (GlobalAlloc).
 *
 * An allocated area is preceded by a word: its size in words, header included. A free area of a block keeps this
 * word and stores in the next word the address of the next free area. The word (Mmg_tdxWord) is 4 bytes on
 * the original and the size of a pointer on 64-bit native. Types: src/mmg/mmg.h.
 */
#include "ai_engine.h"
#include "../mmg/mmg.h"

/* Erreurs signalées à Erm (supposées d'après les numéros) | EN: Errors reported to Erm (assumed from the numbers) */
#define Mmg_C_uwErrorFatalLast 29
#define Mmg_C_uwErrorMisaligned 3
#define Mmg_C_uwErrorAllocFailed 32
#define Mmg_C_uwErrorFreeInStaticBlock 44

#define C_ulAllocFlags 0                      /* GlobalAlloc : GMEM_FIXED | EN: GlobalAlloc: GMEM_FIXED */

extern Mmg_tdstCurrentMode *Mmg_g_p_stCurrentModeInfo;
extern Mmg_tdstChannels Mmg_g_stChannels;
extern ubiU8 Mmg_g_ucModuleId;

void fn_vStaFree(void *p_vPointer, ubiU8 ucChannel);
void *fn_p_vDynAlloc(ubiU32 ulSize, ubiU8 ucChannel);

#define M_p_stCriticalSection() ((R3_CRITICAL_SECTION *)Mmg_g_stChannels.stCriticalSection)

static void fn_vMmgError(ubiU16 uwError)
{
    Erm_fn_v_UpdateLastError(Mmg_C_uwErrorFatalLast, Mmg_g_ucModuleId, 0, uwError, -1, 255, 255, NULL);
}

/* memcpy de CodeWarrior : tailles 1, 2, 4 et 8 copiées directement, les autres par BlockMoveData
 * EN: CodeWarrior memcpy: sizes 1, 2, 4 and 8 copied directly, the others through BlockMoveData */
static void fn_vCopyMemory(void *p_vDst, const void *p_vSrc, ubiS32 lSize)
{
    switch (lSize) {
    case 1:
        *(ubiU8 *)p_vDst = *(const ubiU8 *)p_vSrc;
        break;
    case 2:
        *(ubiU16 *)p_vDst = *(const ubiU16 *)p_vSrc;
        break;
    case 4:
        *(ubiU32 *)p_vDst = *(const ubiU32 *)p_vSrc;
        break;
    case 8:
        *(unsigned long long *)p_vDst = *(const unsigned long long *)p_vSrc;
        break;
    default:
        R3_MemMove(p_vDst, p_vSrc, (ubiU32)lSize);
        break;
    }
}

/* 0x15bfa0 — libère une zone : dans le bloc courant du canal, ou par GlobalFree en mode dynamique
 * EN: frees an area: in the current block of the channel, or through GlobalFree in dynamic mode */
void fn_vGenFree(void *p_vPointer, ubiU8 ucChannel)
{
    if (Mmg_g_p_stCurrentModeInfo[ucChannel].ucBlockId != Mmg_C_ucDynamicBlock) {
        fn_vStaFree(p_vPointer, ucChannel);
        return;
    }
    EnterCriticalSection(M_p_stCriticalSection());
    GlobalFree(Mmg_M_p_stZoneOf(p_vPointer));
    LeaveCriticalSection(M_p_stCriticalSection());
}

/* 0x15cb20 — rend une zone au bloc courant du canal : insérée dans la liste des zones libres et fusionnée avec
 * ses voisines. Une zone déjà libre ou une liste qui boucle : abandon (sans quitter la section critique, comme
 * l'original).
 * EN: returns an area to the current block of the channel: inserted into the list of free areas and merged with
 * its neighbors. An area already free or a looping list: abort (without leaving the critical section, like
 * the original). */
void fn_vStaFree(void *p_vPointer, ubiU8 ucChannel)
{
    tdstBlockInfoPriv *p_stBlock = Mmg_g_p_stCurrentModeInfo[ucChannel].p_stBlock;
    tdstFreeZone *p_stZone = Mmg_M_p_stZoneOf(p_vPointer);
    tdstFreeZone *p_stPrev;
    tdstFreeZone *p_stNext;
    tdstFreeZone *p_stAfter;
    ubiU32 ulPrevSize;

    if (p_stBlock->p_cFirstFree == Mmg_C_p_cNoBlock)
        fn_vMmgError(Mmg_C_uwErrorFreeInStaticBlock);
    EnterCriticalSection(M_p_stCriticalSection());
    p_stNext = (tdstFreeZone *)p_stBlock->p_cFirstFree;
    p_stPrev = p_stNext;
    while (p_stNext != NULL && (R3_uintptr_t)p_stNext < (R3_uintptr_t)p_vPointer) {
        p_stAfter = p_stNext->p_stNext;
        p_stPrev = p_stNext;
        if (p_stNext == p_stAfter)
            return;
        if (p_stNext == p_stZone)
            return;
        p_stNext = p_stAfter;
    }
    if (p_stPrev == p_stNext) {
        /* nouvelle première zone libre | EN: new first free area */
        if ((Mmg_tdxWord *)p_stZone + p_stZone->ulNbWords == (Mmg_tdxWord *)p_stNext) {
            p_stZone->ulNbWords += p_stNext->ulNbWords;
            p_stZone->p_stNext = p_stNext->p_stNext;
        } else {
            p_stZone->p_stNext = p_stNext;
        }
        p_stBlock->p_cFirstFree = (char *)p_stZone;
    } else {
        if ((Mmg_tdxWord *)p_stZone + p_stZone->ulNbWords == (Mmg_tdxWord *)p_stNext) {
            p_stZone->ulNbWords += p_stNext->ulNbWords;
            p_stZone->p_stNext = p_stNext->p_stNext;
        } else {
            p_stZone->p_stNext = p_stPrev->p_stNext;
        }
        ulPrevSize = p_stPrev->ulNbWords;
        if ((Mmg_tdxWord *)p_stPrev + ulPrevSize == (Mmg_tdxWord *)p_stZone) {
            p_stPrev->ulNbWords = ulPrevSize + p_stZone->ulNbWords;
            p_stPrev->p_stNext = p_stZone->p_stNext;
        } else {
            p_stPrev->p_stNext = p_stZone;
        }
    }
    LeaveCriticalSection(M_p_stCriticalSection());
}

/* 0x15d3a0 — allocation dynamique (taille arrondie au mot, plus un mot d'en-tête) ; NULL pour une taille nulle
 * ou un échec
 * EN: dynamic allocation (size rounded to the word, plus one header word); NULL for a zero size
 * or a failure */
void *fn_p_vDynAlloc(ubiU32 ulSize, ubiU8 ucChannel)
{
    ubiU32 ulNbWords;
    Mmg_tdxWord *p_ulZone;
    R3_uintptr_t ulAligned;

    (void)ucChannel;
    if (ulSize == 0)
        return NULL;
    EnterCriticalSection(M_p_stCriticalSection());
    if (ulSize & Mmg_C_ulWordMask)
        ulSize = (ulSize & ~Mmg_C_ulWordMask) + Mmg_C_ulWordSize;
    ulNbWords = (ulSize / Mmg_C_ulWordSize) + 1;
    p_ulZone = (Mmg_tdxWord *)GlobalAlloc(C_ulAllocFlags, ulNbWords * Mmg_C_ulWordSize);
    ulAligned = (R3_uintptr_t)p_ulZone;
    if (ulAligned & Mmg_C_ulWordMask)
        ulAligned = (ulAligned & ~(R3_uintptr_t)Mmg_C_ulWordMask) + Mmg_C_ulWordSize;
    if ((R3_uintptr_t)p_ulZone != ulAligned)
        fn_vMmgError(Mmg_C_uwErrorMisaligned);
    if (p_ulZone == NULL) {
        fn_vMmgError(Mmg_C_uwErrorAllocFailed);
        LeaveCriticalSection(M_p_stCriticalSection());
        return NULL;
    }
    ((tdstFreeZone *)p_ulZone)->ulNbWords = ulNbWords;
    LeaveCriticalSection(M_p_stCriticalSection());
    return p_ulZone + 1;
}

/* Libère l'ancienne zone d'une réallocation (section critique imbriquée, comme l'original)
 * EN: Frees the old area of a reallocation (nested critical section, like the original) */
static void fn_vDynFreeHeader(tdstFreeZone *p_stHeader)
{
    EnterCriticalSection(M_p_stCriticalSection());
    GlobalFree(p_stHeader);
    LeaveCriticalSection(M_p_stCriticalSection());
    LeaveCriticalSection(M_p_stCriticalSection());
}

/* 0x15d120 — réallocation dynamique : taille nulle = libération ; même nombre de mots = même zone ; sinon
 * nouvelle zone, copie et libération de l'ancienne. Pour une zone réduite, l'original demande (taille - 1) * 4
 * octets (sic) et copie la nouvelle taille.
 * EN: dynamic reallocation: zero size = release; same number of words = same area; otherwise
 * new area, copy and release of the old one. For a shrunk area, the original requests (size - 1) * 4
 * bytes (sic) and copies the new size. */
void *fn_p_vDynRealloc(void *p_vPointer, ubiU32 ulSize, ubiU8 ucChannel)
{
    tdstFreeZone *p_stHeader;
    ubiS32 lDiff;
    void *p_vNew;

    EnterCriticalSection(M_p_stCriticalSection());
    if (ulSize == 0) {
        fn_vDynFreeHeader(Mmg_M_p_stZoneOf(p_vPointer));
        return NULL;
    }
    if (ulSize & Mmg_C_ulWordMask)
        ulSize = (ulSize & ~Mmg_C_ulWordMask) + Mmg_C_ulWordSize;
    p_stHeader = Mmg_M_p_stZoneOf(p_vPointer);
    lDiff = (ubiS32)(p_stHeader->ulNbWords - ((ulSize / Mmg_C_ulWordSize) + 1));
    if (lDiff == 0) {
        LeaveCriticalSection(M_p_stCriticalSection());
        return p_vPointer;
    }
    if (lDiff > 0) {
        p_vNew = fn_p_vDynAlloc(((ulSize & ~Mmg_C_ulWordMask) - 1) * Mmg_C_ulWordSize, ucChannel);
        fn_vCopyMemory(p_vNew, p_vPointer, (ubiS32)((p_stHeader->ulNbWords - lDiff - 1) * Mmg_C_ulWordSize));
    } else {
        p_vNew = fn_p_vDynAlloc((ulSize / Mmg_C_ulWordSize) * Mmg_C_ulWordSize, ucChannel);
        fn_vCopyMemory(p_vNew, p_vPointer, (ubiS32)((p_stHeader->ulNbWords - 1) * Mmg_C_ulWordSize));
    }
    fn_vDynFreeHeader(p_stHeader);
    return p_vNew;
}

/* ---- Blocs statiques et réallocation dans un bloc ----
 * EN: ---- Static blocks and reallocation within a block ---- */

#define Mmg_C_uwErrorZoneOutOfBlock 23        /* zone libre hors du bloc (liste abîmée, supposé)
                                               * EN: free area outside the block (damaged list, assumed) */
#define Mmg_C_uwErrorNotEnoughSpace 35        /* plus de place dans le bloc | EN: no more room in the block */
#define Mmg_C_uwErrorMarkOverwritten 28       /* marque de fin écrasée (débordement d'une zone, supposé)
                                               * EN: end mark overwritten (overflow of an area, assumed) */
#define Mmg_C_uwErrorBadAlignment 27          /* taille mal alignée (supposé) | EN: misaligned size (assumed) */
#define Mmg_C_uwErrorReallocInStaticBlock 44
#define Mmg_C_ucHeaderAlignment 1             /* octets de l'en-tête d'un bloc statique : +1 alignement,
                                               * EN: bytes of the header of a static block: +1 alignment, */
#define Mmg_C_ucHeaderMode 2                  /* +2 mode */
#define Mmg_C_ucModeCheckAlignment 0x04       /* bits du mode d'un bloc statique (supposés)
                                               * EN: bits of the mode of a static block (assumed) */
#define Mmg_C_ucModeCheckMark 0x08
#define Mmg_C_ucFillByte 0xAA
#define Mmg_C_ulMinFreeWords 4                /* reste plus petit : laissé dans la zone allouée
                                               * EN: smaller remainder: left in the allocated area */

extern ubiU8 Mmg_g_bAllocationErrorEnabled;

/* Marque de fin d'un bloc statique, dans l'ordre de la mémoire du PowerPC (mot 0xE123456E)
 * EN: End mark of a static block, in PowerPC memory order (word 0xE123456E) */
static const ubiU8 Mmg_a4_ucEndMark[4] = {0xE1, 0x23, 0x45, 0x6E};

/* Arrondit ulSize au multiple de ucAlignment (puissance de 2) supérieur
 * EN: Rounds ulSize up to the next multiple of ucAlignment (power of 2) */
static ubiU32 fn_ulAlignSize(ubiU32 ulSize, ubiU8 ucAlignment)
{
    ubiU32 ulMask = (ubiU32)ucAlignment - 1;

    if (ulSize & ulMask)
        ulSize = ucAlignment + (ulSize & ~ulMask);
    return ulSize;
}

/* Met à jour le dernier octet utilisé du bloc si la zone p_stZone (en-tête compris) va plus loin
 * EN: Updates the last used byte of the block if area p_stZone (header included) goes further */
static void fn_vUpdateMaxMem(tdstBlockInfoPriv *p_stBlock, tdstFreeZone *p_stZone, ubiU32 ulNbWords)
{
    char *p_cLast = (char *)p_stZone + (ulNbWords * Mmg_C_ulWordSize) - 1;

    if (!((R3_uintptr_t)p_cLast < (R3_uintptr_t)p_stBlock->p_cMaxMem))
        p_stBlock->p_cMaxMem = p_cLast;
}

/* 0x15cce0 — alloue ulSize octets dans le bloc courant du canal. Bloc à zones libres : première zone assez grande
 * (taille arrondie au mot plus un mot d'en-tête ; un reste de moins de 4 mots reste dans la zone). Bloc statique :
 * à la suite du dernier octet utilisé (taille alignée), avec contrôle et repose de la marque de fin selon le mode
 * du bloc. NULL pour une taille nulle ou sans place.
 * EN: allocates ulSize bytes in the current block of the channel. Block with free areas: first area large enough
 * (size rounded to the word plus one header word; a remainder of less than 4 words stays in the area). Static
 * block: after the last used byte (aligned size), with check and rewriting of the end mark according to the mode
 * of the block. NULL for a zero size or without room. */
void *fn_p_vStaAlloc(ubiU32 ulSize, ubiU8 ucChannel)
{
    tdstBlockInfoPriv *p_stBlock = Mmg_g_p_stCurrentModeInfo[ucChannel].p_stBlock;
    ubiU8 *p_ucHeader;
    char *p_cOldMax;
    ubiU32 ulAvailable;

    if (ulSize == 0)
        return NULL;
    EnterCriticalSection(M_p_stCriticalSection());

    if (p_stBlock->p_cFirstFree != Mmg_C_p_cNoBlock) {
        /* bloc à zones libres | EN: block with free areas */
        tdstFreeZone *p_stZone, *p_stPrev, *p_stRest;
        ubiU32 ulNbWords, ulRest;
        ubiU8 bFound = 0;

        if (ulSize & Mmg_C_ulWordMask)
            ulSize = (ulSize & ~Mmg_C_ulWordMask) + Mmg_C_ulWordSize;
        ulNbWords = (ulSize / Mmg_C_ulWordSize) + 1;
        p_stZone = (tdstFreeZone *)p_stBlock->p_cFirstFree;
        p_stPrev = p_stZone;
        while (p_stZone != NULL && bFound == 0) {
            if ((R3_uintptr_t)p_stZone < (R3_uintptr_t)p_stBlock->p_cBeginBlock ||
                (R3_uintptr_t)p_stZone > (R3_uintptr_t)p_stBlock->p_cEndBlock)
                fn_vMmgError(Mmg_C_uwErrorZoneOutOfBlock);
            if (p_stZone->ulNbWords >= ulNbWords) {
                bFound = 255;
            } else {
                p_stPrev = p_stZone;
                p_stZone = p_stZone->p_stNext;
            }
        }
        if (bFound == 0) {
            if (Mmg_g_bAllocationErrorEnabled)
                fn_vMmgError(Mmg_C_uwErrorNotEnoughSpace);
            LeaveCriticalSection(M_p_stCriticalSection());
            return NULL;
        }
        ulRest = p_stZone->ulNbWords - ulNbWords;
        p_stZone->ulNbWords = ulRest;
        if (ulRest < Mmg_C_ulMinFreeWords) {
            /* zone prise entière | EN: area taken whole */
            ulNbWords += ulRest;
            if (p_stZone == p_stPrev)
                p_stBlock->p_cFirstFree = (char *)p_stZone->p_stNext;
            else
                p_stPrev->p_stNext = p_stZone->p_stNext;
        } else {
            /* le reste devient une zone libre | EN: the remainder becomes a free area */
            p_stRest = (tdstFreeZone *)((Mmg_tdxWord *)p_stZone + ulNbWords);
            p_stRest->ulNbWords = ulRest;
            p_stRest->p_stNext = p_stZone->p_stNext;
            if ((char *)p_stZone == p_stBlock->p_cFirstFree)
                p_stBlock->p_cFirstFree = (char *)p_stRest;
            else
                p_stPrev->p_stNext = p_stRest;
        }
        p_stZone->ulNbWords = ulNbWords;
        fn_vUpdateMaxMem(p_stBlock, p_stZone, ulNbWords);
        LeaveCriticalSection(M_p_stCriticalSection());
        return (Mmg_tdxWord *)p_stZone + 1;
    }

    /* bloc statique | EN: static block */
    p_ucHeader = (ubiU8 *)p_stBlock->p_cBeginBlock;
    ulSize = fn_ulAlignSize(ulSize, p_ucHeader[Mmg_C_ucHeaderAlignment]);
    ulAvailable = (ubiU32)(p_stBlock->p_cEndBlock - p_stBlock->p_cMaxMem);
    if (ulSize > ulAvailable) {
        if (Mmg_g_bAllocationErrorEnabled)
            fn_vMmgError(Mmg_C_uwErrorNotEnoughSpace);
        LeaveCriticalSection(M_p_stCriticalSection());
        return NULL;
    }
    if ((p_ucHeader[Mmg_C_ucHeaderMode] & Mmg_C_ucModeCheckMark) && ulAvailable >= 4) {
        /* la marque de fin doit être intacte | EN: the end mark must be intact */
        ubiU8 *p_ucByte = (ubiU8 *)p_stBlock->p_cMaxMem + 1;
        ubiU8 *p_ucEnd = p_ucByte + 4;
        const ubiU8 *p_ucMark = Mmg_a4_ucEndMark;

        if ((R3_uintptr_t)p_ucByte < (R3_uintptr_t)p_ucEnd)
            while (p_ucByte != p_ucEnd && *p_ucByte == *p_ucMark) {
                p_ucByte++;
                p_ucMark++;
            }
        if (p_ucByte != p_ucEnd)
            fn_vMmgError(Mmg_C_uwErrorMarkOverwritten);
    }
    if (p_ucHeader[Mmg_C_ucHeaderMode] & Mmg_C_ucBlockModeFill) {
        /* efface l'ancienne marque (4 octets, sans dépasser le bloc)
         * EN: erases the old mark (4 bytes, without going past the block) */
        ubiU8 *p_ucFill;

        for (p_ucFill = (ubiU8 *)p_stBlock->p_cMaxMem + 1;
             (R3_uintptr_t)p_ucFill <= (R3_uintptr_t)p_stBlock->p_cMaxMem + 4 &&
             !((R3_uintptr_t)p_ucFill > (R3_uintptr_t)p_stBlock->p_cEndBlock);
             p_ucFill++)
            *p_ucFill = Mmg_C_ucFillByte;
    }
    if (p_ucHeader[Mmg_C_ucHeaderMode] & Mmg_C_ucModeCheckAlignment) {
        ubiU32 ulRequested = ulSize;

        ulSize = fn_ulAlignSize(ulSize, p_ucHeader[Mmg_C_ucHeaderAlignment]);
        if (ulRequested != ulSize)
            fn_vMmgError(Mmg_C_uwErrorBadAlignment);
    }
    p_cOldMax = p_stBlock->p_cMaxMem;
    p_stBlock->p_cMaxMem = p_cOldMax + ulSize;
    if ((ubiU32)(p_stBlock->p_cEndBlock - (p_cOldMax + ulSize)) >= 4) {
        /* nouvelle marque de fin | EN: new end mark */
        ubiU8 *p_ucByte = (ubiU8 *)(p_cOldMax + ulSize) + 1;
        ubiU8 *p_ucEnd = p_ucByte + 4;
        const ubiU8 *p_ucMark = Mmg_a4_ucEndMark;

        if ((R3_uintptr_t)p_ucByte < (R3_uintptr_t)p_ucEnd)
            while (p_ucByte != p_ucEnd)
                *p_ucByte++ = *p_ucMark++;
    }
    LeaveCriticalSection(M_p_stCriticalSection());
    return p_cOldMax + 1;
}

/* Lien vers la zone libre p_stNew : depuis p_stLinkOwner, ou depuis le début de la liste si p_stLinkOwner est
 * p_stCompare (aucune zone libre avant)
 * EN: Link to free area p_stNew: from p_stLinkOwner, or from the start of the list if p_stLinkOwner is
 * p_stCompare (no free area before) */
static void fn_vLinkFreeZone(tdstBlockInfoPriv *p_stBlock, tdstFreeZone *p_stLinkOwner, tdstFreeZone *p_stCompare,
                             tdstFreeZone *p_stNew)
{
    if (p_stLinkOwner != p_stCompare)
        p_stLinkOwner->p_stNext = p_stNew;
    else
        p_stBlock->p_cFirstFree = (char *)p_stNew;
}

/* Fusionne la zone libre p_stFree avec p_stNext si elles se touchent
 * EN: Merges free area p_stFree with p_stNext if they touch */
static void fn_vMergeWithNext(tdstFreeZone *p_stFree, tdstFreeZone *p_stNext)
{
    ubiU32 ulNbWords = p_stFree->ulNbWords;

    if ((Mmg_tdxWord *)p_stFree + ulNbWords == (Mmg_tdxWord *)p_stNext) {
        p_stFree->ulNbWords = ulNbWords + p_stNext->ulNbWords;
        p_stFree->p_stNext = p_stNext->p_stNext;
    }
}

/* Nouvelle zone (en-tête p_stZone, ulNbWords mots) : taille, dernier octet utilisé, sortie de la section
 * critique ; rend p_vResult
 * EN: New area (header p_stZone, ulNbWords words): size, last used byte, leaving the critical
 * section; returns p_vResult */
static void *fn_p_vEndRealloc(tdstBlockInfoPriv *p_stBlock, tdstFreeZone *p_stZone, ubiU32 ulNbWords,
                              void *p_vResult)
{
    p_stZone->ulNbWords = ulNbWords;
    fn_vUpdateMaxMem(p_stBlock, p_stZone, ulNbWords);
    LeaveCriticalSection(M_p_stCriticalSection());
    return p_vResult;
}

/* Réallocation par une nouvelle zone : allocation, copie de ulCopySize octets, libération de l'ancienne
 * EN: Reallocation through a new area: allocation, copy of ulCopySize bytes, release of the old one */
static void *fn_p_vReallocElsewhere(tdstBlockInfoPriv *p_stBlock, void *p_vPointer, ubiU32 ulAllocSize,
                                    ubiU32 ulCopySize, ubiU8 ucChannel, ubiU8 bCheckNull)
{
    void *p_vNew = fn_p_vStaAlloc(ulAllocSize, ucChannel);

    if (bCheckNull && p_vNew == NULL) {
        LeaveCriticalSection(M_p_stCriticalSection());
        return NULL;
    }
    fn_vCopyMemory(p_vNew, p_vPointer,
                   (ubiS32)(bCheckNull ? (Mmg_M_p_stZoneOf(p_vPointer)->ulNbWords - 1) * Mmg_C_ulWordSize : ulCopySize));
    fn_vStaFree(p_vPointer, ucChannel);
    fn_vUpdateMaxMem(p_stBlock, Mmg_M_p_stZoneOf(p_vNew), Mmg_M_p_stZoneOf(p_vNew)->ulNbWords);
    LeaveCriticalSection(M_p_stCriticalSection());
    return p_vNew;
}

/* 0x15c0c0 — réalloue une zone d'un bloc à zones libres (erreur pour un bloc statique) : taille nulle =
 * libération ; zone libre plus bas assez grande : déplacement ; sinon la zone glisse dans une zone libre voisine
 * d'en dessous (même taille ou réduite), rend sa fin (réduite), s'étend sur ses voisines libres (agrandie), ou
 * déménage dans une nouvelle zone.
 * EN: reallocates an area of a block with free areas (error for a static block): zero size =
 * release; large enough free area lower down: move; otherwise the area slides into a neighboring free area
 * below (same size or shrunk), gives back its end (shrunk), extends over its free neighbors (enlarged), or
 * moves to a new area. */
void *fn_p_vStaRealloc(void *p_vPointer, ubiU32 ulSize, ubiU8 ucChannel)
{
    tdstBlockInfoPriv *p_stBlock = Mmg_g_p_stCurrentModeInfo[ucChannel].p_stBlock;
    tdstFreeZone *p_stHeader = Mmg_M_p_stZoneOf(p_vPointer);
    tdstFreeZone *p_stFirst, *p_stSearch, *p_stNext, *p_stPrev, *p_stPrevPrev, *p_stNew;
    ubiU32 ulNbWords, ulOldWords, ulPrevWords;
    ubiS32 lDelta;
    ubiU8 bFound = 0;

    if (p_stBlock->p_cFirstFree == Mmg_C_p_cNoBlock)
        fn_vMmgError(Mmg_C_uwErrorReallocInStaticBlock);
    EnterCriticalSection(M_p_stCriticalSection());
    if (ulSize == 0) {
        fn_vStaFree(p_vPointer, ucChannel);
        LeaveCriticalSection(M_p_stCriticalSection());
        return NULL;
    }
    if (ulSize & Mmg_C_ulWordMask)
        ulSize = (ulSize & ~Mmg_C_ulWordMask) + Mmg_C_ulWordSize;
    p_stFirst = (tdstFreeZone *)p_stBlock->p_cFirstFree;
    ulOldWords = p_stHeader->ulNbWords;
    ulNbWords = (ulSize / Mmg_C_ulWordSize) + 1;
    lDelta = (ubiS32)(ulOldWords - ulNbWords);

    /* zone libre assez grande avant la zone : déplacement (copie de la nouvelle taille, sic)
     * EN: large enough free area before the area: move (copy of the new size, sic) */
    for (p_stSearch = p_stFirst;
         p_stSearch != NULL && (R3_uintptr_t)p_stSearch < (R3_uintptr_t)p_stHeader && bFound == 0;) {
        if (p_stSearch->ulNbWords >= ulNbWords)
            bFound = 255;
        else
            p_stSearch = p_stSearch->p_stNext;
    }
    if (bFound != 0)
        return fn_p_vReallocElsewhere(p_stBlock, p_vPointer, (ulNbWords - 1) * Mmg_C_ulWordSize,
                                      (ulNbWords - 1) * Mmg_C_ulWordSize, ucChannel, 0);

    /* zones libres qui encadrent la zone | EN: free areas surrounding the area */
    p_stNext = p_stFirst;
    p_stPrev = p_stFirst;
    p_stPrevPrev = p_stFirst;
    while (p_stNext != NULL && (R3_uintptr_t)p_stNext < (R3_uintptr_t)p_vPointer) {
        p_stPrevPrev = p_stPrev;
        p_stPrev = p_stNext;
        p_stNext = p_stNext->p_stNext;
    }

    if (lDelta == 0 && p_stPrev != NULL && (Mmg_tdxWord *)p_stPrev + p_stPrev->ulNbWords == (Mmg_tdxWord *)p_stHeader) {
        /* même taille, zone libre juste en dessous : la zone y descend, la zone libre passe au-dessus
         * EN: same size, free area just below: the area moves down into it, the free area goes above */
        ubiU32 ulPrevSize = p_stPrev->ulNbWords;

        p_stNew = (tdstFreeZone *)((Mmg_tdxWord *)p_stHeader + ulOldWords - ulPrevSize);
        fn_vCopyMemory(p_stPrev, p_stHeader, (ubiS32)((ulOldWords - lDelta) * Mmg_C_ulWordSize));
        p_stNew->p_stNext = p_stNext;
        p_stNew->ulNbWords = (ubiU32)(((char *)p_vPointer - (char *)p_stPrev) / (R3_intptr_t)Mmg_C_ulWordSize - 1);
        fn_vLinkFreeZone(p_stBlock, p_stPrevPrev, p_stPrev, p_stNew);
        fn_vMergeWithNext(p_stNew, p_stNext);
        return fn_p_vEndRealloc(p_stBlock, p_stPrev, ulNbWords, (Mmg_tdxWord *)p_stPrev + 1);
    }

    if (lDelta > 0) {
        /* zone réduite | EN: shrunk area */
        tdstFreeZone *p_stZone = p_stHeader;
        tdstFreeZone *p_stEnd;

        if (p_stPrev != NULL && (Mmg_tdxWord *)p_stPrev + p_stPrev->ulNbWords == (Mmg_tdxWord *)p_stHeader) {
            /* descend dans la zone libre d'en dessous, qui passe au-dessus (agrandie de lDelta mots)
             * EN: moves down into the free area below, which goes above (enlarged by lDelta words) */
            ubiU32 ulPrevSize = p_stPrev->ulNbWords;

            p_stNew = (tdstFreeZone *)((Mmg_tdxWord *)p_stHeader + ulOldWords - lDelta - ulPrevSize);
            fn_vCopyMemory(p_stPrev, p_stHeader, (ubiS32)((ulOldWords - lDelta) * Mmg_C_ulWordSize));
            p_stNew->p_stNext = p_stNext;
            p_stZone = p_stPrev;
            p_stNew->ulNbWords =
                (ubiU32)(((char *)p_vPointer - (char *)p_stPrev) / (R3_intptr_t)Mmg_C_ulWordSize + lDelta - 1);
            fn_vLinkFreeZone(p_stBlock, p_stPrevPrev, p_stPrev, p_stNew);
            fn_vMergeWithNext(p_stNew, p_stNext);
            return fn_p_vEndRealloc(p_stBlock, p_stZone, ulNbWords, (Mmg_tdxWord *)p_stZone + 1);
        }
        p_stEnd = (tdstFreeZone *)((Mmg_tdxWord *)p_stHeader + ulOldWords);
        p_stNew = (tdstFreeZone *)((Mmg_tdxWord *)p_stEnd - lDelta);
        if (p_stEnd == p_stNext) {
            /* la fin rendue rejoint la zone libre d'au-dessus | EN: the released end joins the free area above */
            p_stNew->ulNbWords = (ubiU32)lDelta + p_stNext->ulNbWords;
            p_stNew->p_stNext = p_stNext->p_stNext;
            fn_vLinkFreeZone(p_stBlock, p_stPrev, p_stNext, p_stNew);
        } else {
            if (lDelta < (ubiS32)Mmg_C_ulMinFreeWords) {
                LeaveCriticalSection(M_p_stCriticalSection());
                return p_vPointer;
            }
            p_stNew->ulNbWords = (ubiU32)lDelta;
            p_stNew->p_stNext = p_stNext;
            fn_vLinkFreeZone(p_stBlock, p_stPrev, p_stNext, p_stNew);
        }
        return fn_p_vEndRealloc(p_stBlock, p_stZone, ulNbWords, (Mmg_tdxWord *)p_stZone + 1);
    }

    if (lDelta >= 0) {
        LeaveCriticalSection(M_p_stCriticalSection());
        return p_vPointer;
    }

    /* zone agrandie de ulGrow mots. Si p_stPrev est nul, l'original lit sa taille à l'adresse 0 : la page 0 de
     * Mac OS ne fait pas de faute, la zone n'est alors (presque sûrement) pas voisine ; le C ne la lit pas.
     * EN: area enlarged by ulGrow words. If p_stPrev is null, the original reads its size at address 0: page 0 of
     * Mac OS does not fault, the area is then (almost surely) not a neighbor; the C does not read it. */
    {
        ubiU32 ulGrow = (ubiU32)-lDelta;
        ubiU8 bPrevAdjacent;
        ubiU32 ulRest;

        ulPrevWords = p_stPrev != NULL ? p_stPrev->ulNbWords : 0;
        bPrevAdjacent = p_stPrev != NULL && (Mmg_tdxWord *)p_stPrev + ulPrevWords == (Mmg_tdxWord *)p_stHeader;
        if (bPrevAdjacent && ulPrevWords >= ulGrow) {
            /* la zone libre d'en dessous suffit : la zone y descend
             * EN: the free area below is enough: the area moves down into it */
            ulRest = ulPrevWords - ulGrow;
            p_stPrev->ulNbWords = ulRest;
            if (ulRest < Mmg_C_ulMinFreeWords) {
                ulNbWords += ulRest;
                fn_vLinkFreeZone(p_stBlock, p_stPrevPrev, p_stPrev, p_stNext);
                fn_vCopyMemory(p_stPrev, p_stHeader, (ubiS32)(p_stHeader->ulNbWords * Mmg_C_ulWordSize));
            } else {
                ubiU32 ulCopyWords = p_stHeader->ulNbWords;

                p_stNew = (tdstFreeZone *)((Mmg_tdxWord *)p_stPrev + ulCopyWords + ulGrow);
                fn_vCopyMemory(p_stPrev, p_stHeader, (ubiS32)(ulCopyWords * Mmg_C_ulWordSize));
                p_stNew->ulNbWords = ulPrevWords - ulGrow;
                p_stNew->p_stNext = p_stNext;
                fn_vLinkFreeZone(p_stBlock, p_stPrevPrev, p_stPrev, p_stNew);
                fn_vMergeWithNext(p_stNew, p_stNext);
            }
            return fn_p_vEndRealloc(p_stBlock, p_stPrev, ulNbWords, (Mmg_tdxWord *)p_stPrev + 1);
        }
        if ((Mmg_tdxWord *)p_stHeader + ulOldWords == (Mmg_tdxWord *)p_stNext && bPrevAdjacent &&
            ulPrevWords + p_stNext->ulNbWords >= ulGrow) {
            /* les deux zones libres voisines ensemble suffisent : la zone descend et s'étend
             * EN: the two neighboring free areas together are enough: the area moves down and extends */
            tdstFreeZone *p_stAfter;

            ulRest = ulPrevWords + p_stNext->ulNbWords - ulGrow;
            p_stAfter = p_stNext->p_stNext;
            p_stPrev->ulNbWords = ulRest;
            if (ulRest < Mmg_C_ulMinFreeWords) {
                ulNbWords += ulRest;
                fn_vLinkFreeZone(p_stBlock, p_stPrevPrev, p_stPrev, p_stNext->p_stNext);
                fn_vCopyMemory(p_stPrev, p_stHeader, (ubiS32)(p_stHeader->ulNbWords * Mmg_C_ulWordSize));
            } else {
                ubiU32 ulCopyWords = p_stHeader->ulNbWords;

                p_stNew = (tdstFreeZone *)((Mmg_tdxWord *)p_stPrev + ulCopyWords + ulGrow);
                fn_vCopyMemory(p_stPrev, p_stHeader, (ubiS32)(ulCopyWords * Mmg_C_ulWordSize));
                p_stNew->ulNbWords = ulRest;
                p_stNew->p_stNext = p_stAfter;
                fn_vLinkFreeZone(p_stBlock, p_stPrevPrev, p_stPrev, p_stNew);
            }
            return fn_p_vEndRealloc(p_stBlock, p_stPrev, ulNbWords, (Mmg_tdxWord *)p_stPrev + 1);
        }
        if ((Mmg_tdxWord *)p_stHeader + ulOldWords == (Mmg_tdxWord *)p_stNext && p_stNext->ulNbWords >= ulGrow) {
            /* la zone libre d'au-dessus suffit : la zone s'étend sur place
             * EN: the free area above is enough: the area extends in place */
            ulRest = p_stNext->ulNbWords - ulGrow;
            p_stNext->ulNbWords = ulRest;
            if (ulRest < Mmg_C_ulMinFreeWords) {
                ulNbWords += ulRest;
                fn_vLinkFreeZone(p_stBlock, p_stPrev, p_stNext, p_stNext->p_stNext);
            } else {
                tdstFreeZone *p_stAfter = p_stNext->p_stNext;

                p_stNew = (tdstFreeZone *)((Mmg_tdxWord *)p_stNext + ulGrow);
                p_stNew->ulNbWords = ulRest;
                p_stNew->p_stNext = p_stAfter;
                fn_vLinkFreeZone(p_stBlock, p_stPrev, p_stNext, p_stNew);
            }
            return fn_p_vEndRealloc(p_stBlock, p_stHeader, ulNbWords, p_vPointer);
        }
        /* nouvelle zone (copie de l'ancienne taille) | EN: new area (copy of the old size) */
        return fn_p_vReallocElsewhere(p_stBlock, p_vPointer, (ulNbWords - 1) * Mmg_C_ulWordSize, 0, ucChannel, 1);
    }
}
