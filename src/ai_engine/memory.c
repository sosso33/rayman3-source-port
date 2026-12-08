/*
 * memory.c — allocation de la mémoire du moteur (fonctions sans préfixe du gestionnaire Mmg) : libération
 * générique, libération dans un bloc statique (liste de zones libres triée par adresse, zones voisines fusionnées),
 * allocation et réallocation dynamiques (GlobalAlloc).
 *
 * Une zone allouée est précédée d'un mot : sa taille en mots, en-tête compris. Une zone libre d'un bloc garde ce
 * mot et range dans le mot suivant l'adresse de la zone libre suivante. Types : src/mmg/mmg.h.
 */
#include "ai_engine.h"
#include "../mmg/mmg.h"

/* Erreurs signalées à Erm (supposées d'après les numéros) */
#define Mmg_C_uwErrorFatalLast 29
#define Mmg_C_uwErrorMisaligned 3
#define Mmg_C_uwErrorAllocFailed 32
#define Mmg_C_uwErrorFreeInStaticBlock 44

#define C_ulAllocFlags 0                      /* GlobalAlloc : GMEM_FIXED */

/* Zone libre d'un bloc */
typedef struct tdstFreeZone {
    ubiU32 ulNbWords;                         /* +0x00 taille en mots, en-tête compris */
    struct tdstFreeZone *p_stNext;            /* +0x04 zone libre suivante (adresse croissante) */
} tdstFreeZone;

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

/* memcpy de CodeWarrior : tailles 1, 2, 4 et 8 copiées directement, les autres par BlockMoveData */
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

/* 0x15bfa0 — libère une zone : dans le bloc courant du canal, ou par GlobalFree en mode dynamique */
void fn_vGenFree(void *p_vPointer, ubiU8 ucChannel)
{
    if (Mmg_g_p_stCurrentModeInfo[ucChannel].ucBlockId != Mmg_C_ucDynamicBlock) {
        fn_vStaFree(p_vPointer, ucChannel);
        return;
    }
    EnterCriticalSection(M_p_stCriticalSection());
    GlobalFree((ubiU32 *)p_vPointer - 1);
    LeaveCriticalSection(M_p_stCriticalSection());
}

/* 0x15cb20 — rend une zone au bloc courant du canal : insérée dans la liste des zones libres et fusionnée avec
 * ses voisines. Une zone déjà libre ou une liste qui boucle : abandon (sans quitter la section critique, comme
 * l'original). */
void fn_vStaFree(void *p_vPointer, ubiU8 ucChannel)
{
    tdstBlockInfoPriv *p_stBlock = Mmg_g_p_stCurrentModeInfo[ucChannel].p_stBlock;
    tdstFreeZone *p_stZone = (tdstFreeZone *)((ubiU32 *)p_vPointer - 1);
    tdstFreeZone *p_stPrev;
    tdstFreeZone *p_stNext;
    tdstFreeZone *p_stAfter;
    ubiU32 ulPrevSize;

    if (p_stBlock->p_cFirstFree == Mmg_C_p_cNoBlock)
        fn_vMmgError(Mmg_C_uwErrorFreeInStaticBlock);
    EnterCriticalSection(M_p_stCriticalSection());
    p_stNext = (tdstFreeZone *)p_stBlock->p_cFirstFree;
    p_stPrev = p_stNext;
    while (p_stNext != NULL && (ubiU32)p_stNext < (ubiU32)p_vPointer) {
        p_stAfter = p_stNext->p_stNext;
        p_stPrev = p_stNext;
        if (p_stNext == p_stAfter)
            return;
        if (p_stNext == p_stZone)
            return;
        p_stNext = p_stAfter;
    }
    if (p_stPrev == p_stNext) {
        /* nouvelle première zone libre */
        if ((ubiU32 *)p_stZone + p_stZone->ulNbWords == (ubiU32 *)p_stNext) {
            p_stZone->ulNbWords += p_stNext->ulNbWords;
            p_stZone->p_stNext = p_stNext->p_stNext;
        } else {
            p_stZone->p_stNext = p_stNext;
        }
        p_stBlock->p_cFirstFree = (char *)p_stZone;
    } else {
        if ((ubiU32 *)p_stZone + p_stZone->ulNbWords == (ubiU32 *)p_stNext) {
            p_stZone->ulNbWords += p_stNext->ulNbWords;
            p_stZone->p_stNext = p_stNext->p_stNext;
        } else {
            p_stZone->p_stNext = p_stPrev->p_stNext;
        }
        ulPrevSize = p_stPrev->ulNbWords;
        if ((ubiU32 *)p_stPrev + ulPrevSize == (ubiU32 *)p_stZone) {
            p_stPrev->ulNbWords = ulPrevSize + p_stZone->ulNbWords;
            p_stPrev->p_stNext = p_stZone->p_stNext;
        } else {
            p_stPrev->p_stNext = p_stZone;
        }
    }
    LeaveCriticalSection(M_p_stCriticalSection());
}

/* 0x15d3a0 — allocation dynamique (taille arrondie au mot, plus un mot d'en-tête) ; NULL pour une taille nulle
 * ou un échec */
void *fn_p_vDynAlloc(ubiU32 ulSize, ubiU8 ucChannel)
{
    ubiU32 ulNbWords;
    ubiU32 *p_ulZone;
    ubiU32 ulAligned;

    (void)ucChannel;
    if (ulSize == 0)
        return NULL;
    EnterCriticalSection(M_p_stCriticalSection());
    if (ulSize & 3)
        ulSize = (ulSize & ~3u) + 4;
    ulNbWords = (ulSize >> 2) + 1;
    p_ulZone = (ubiU32 *)GlobalAlloc(C_ulAllocFlags, ulNbWords << 2);
    ulAligned = (ubiU32)p_ulZone;
    if (ulAligned & 3)
        ulAligned = (ulAligned & ~3u) + 4;
    if ((ubiU32)p_ulZone != ulAligned)
        fn_vMmgError(Mmg_C_uwErrorMisaligned);
    if (p_ulZone == NULL) {
        fn_vMmgError(Mmg_C_uwErrorAllocFailed);
        LeaveCriticalSection(M_p_stCriticalSection());
        return NULL;
    }
    *p_ulZone = ulNbWords;
    LeaveCriticalSection(M_p_stCriticalSection());
    return p_ulZone + 1;
}

/* Libère l'ancienne zone d'une réallocation (section critique imbriquée, comme l'original) */
static void fn_vDynFreeHeader(ubiU32 *p_ulHeader)
{
    EnterCriticalSection(M_p_stCriticalSection());
    GlobalFree(p_ulHeader);
    LeaveCriticalSection(M_p_stCriticalSection());
    LeaveCriticalSection(M_p_stCriticalSection());
}

/* 0x15d120 — réallocation dynamique : taille nulle = libération ; même nombre de mots = même zone ; sinon
 * nouvelle zone, copie et libération de l'ancienne. Pour une zone réduite, l'original demande (taille - 1) * 4
 * octets (sic) et copie la nouvelle taille. */
void *fn_p_vDynRealloc(void *p_vPointer, ubiU32 ulSize, ubiU8 ucChannel)
{
    ubiU32 *p_ulHeader;
    ubiS32 lDiff;
    void *p_vNew;

    EnterCriticalSection(M_p_stCriticalSection());
    if (ulSize == 0) {
        fn_vDynFreeHeader((ubiU32 *)p_vPointer - 1);
        return NULL;
    }
    if (ulSize & 3)
        ulSize = (ulSize & ~3u) + 4;
    p_ulHeader = (ubiU32 *)p_vPointer - 1;
    lDiff = (ubiS32)(*p_ulHeader - ((ulSize >> 2) + 1));
    if (lDiff == 0) {
        LeaveCriticalSection(M_p_stCriticalSection());
        return p_vPointer;
    }
    if (lDiff > 0) {
        p_vNew = fn_p_vDynAlloc(((ulSize & ~3u) - 1) << 2, ucChannel);
        fn_vCopyMemory(p_vNew, p_vPointer, (ubiS32)((*p_ulHeader - lDiff - 1) << 2));
    } else {
        p_vNew = fn_p_vDynAlloc((ulSize >> 2) << 2, ucChannel);
        fn_vCopyMemory(p_vNew, p_vPointer, (ubiS32)((*p_ulHeader - 1) << 2));
    }
    fn_vDynFreeHeader(p_ulHeader);
    return p_vNew;
}
