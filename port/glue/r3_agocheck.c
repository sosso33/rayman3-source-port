/*
 * r3_agocheck.c : mise au point (natif seulement) du tas AGO2_MEM (blocs à poignées des particules AGO2 et des objets
 * AGO3, src/ago/ago2.c). Rien ne change dans le comportement du jeu.
 *
 * R3_AGO_CHECK=1 : à chaque passage de AGO_vProcessAllParts (avant et après chaque étape AGO2/AGO3), vérifie la table
 * AGO2_g_a_stMemBlocks : nombre de blocs, blocs dans le tas, alignés, sans recouvrement, en-têtes (poignée, taille)
 * intacts ; zones libres dans le tas ; poignées d'AGO3_g_a_ulPartHandles toutes retrouvées. À la première
 * incohérence : l'étape, la trame, le bloc fautif et le bloc qui le précède en mémoire (classe AGO3 d'après sa table
 * de méthodes, ou particule AGO2), puis plus rien (une seule fois).
 *
 * Construction ASan (CC=…cc_asan*.sh) : en plus, le tas est empoisonné hors des données des blocs (en-têtes, reste
 * d'arrondi, zones libres) ; un débordement d'objet dans le tas est alors signalé par ASan à l'écriture.
 *
 * EN: r3_agocheck.c: debugging (native only) of the AGO2_MEM heap (handle blocks of AGO2 particles and AGO3
 * objects, src/ago/ago2.c). Nothing changes in the game's behavior.
 *
 * R3_AGO_CHECK=1: at each pass of AGO_vProcessAllParts (before and after each AGO2/AGO3 step), checks the
 * AGO2_g_a_stMemBlocks table: number of blocks, blocks within the heap, aligned, without overlap, headers
 * (handle, size) intact; free areas within the heap; handles of AGO3_g_a_ulPartHandles all found. At the first
 * inconsistency: the step, the frame, the faulty block and the block preceding it in memory (AGO3 class from
 * its method table, or AGO2 particle), then nothing more (only once).
 *
 * ASan build (CC=…cc_asan*.sh): in addition, the heap is poisoned outside block data (headers, rounding
 * remainder, free areas); an object overflow within the heap is then reported by ASan at the write.
 */
#include "../../src/ago/ago.h"
#include "r3_dladdr.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char *getenv(const char *);

extern AGO2_tdstMemBlock AGO2_g_a_stMemBlocks[];
extern ubiU8 AGO2_g_a_ucMemHeap[];
extern AGO2_tdstFreeZone AGO2_g_a_stFreeZones[];
extern ubiU32 AGO2_g_ulNbFreeZones;
extern ubiU32 AGO2_g_ulNbMemBlocks;
extern ubiU32 AGO3_g_a_ulPartHandles[];
extern AGO2_tdstPart AGO2_g_a_stParts[];
extern ubiU32 AGO2_g_ulNbParts;
extern void *AGO3_g_p_vTurningFistSmoke;

#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#define R3N_AGO_ASAN 1
#endif
#endif
#if defined(__SANITIZE_ADDRESS__) && !defined(R3N_AGO_ASAN)
#define R3N_AGO_ASAN 1
#endif

/* ---- tailles demandées (par poignée, pour l'empoisonnement ASan) ----
 * EN: ---- requested sizes (per handle, for ASan poisoning) ---- */
#define R3N_C_ulNbSizes 65536u
static struct {
    ubiU32 ulHandle, ulSize;
} R3N_g_a_stAgoSizes[R3N_C_ulNbSizes];

/* appelé par AGO2_MEM_Alloc (natif) : taille demandée du bloc de la poignée
 * EN: called by AGO2_MEM_Alloc (native): requested size of the handle's block */
void R3N_fn_vAgoMemNoteAlloc(ubiU32 ulHandle, ubiU32 ulSize)
{
    R3N_g_a_stAgoSizes[ulHandle % R3N_C_ulNbSizes].ulHandle = ulHandle;
    R3N_g_a_stAgoSizes[ulHandle % R3N_C_ulNbSizes].ulSize = ulSize;
}

#ifdef R3N_AGO_ASAN
void __asan_poison_memory_region(void const volatile *addr, size_t size);
void __asan_unpoison_memory_region(void const volatile *addr, size_t size);

/* tout le tas accessible (avant une recopie de blocs ou un memset de l'allocateur)
 * EN: whole heap accessible (before a block copy or a memset by the allocator) */
void R3N_fn_vAgoMemUnpoison(void)
{
    __asan_unpoison_memory_region(AGO2_g_a_ucMemHeap, AGO2_C_ulMemHeapSize);
}

/* seules les données demandées des blocs restent accessibles
 * EN: only the requested data of the blocks remains accessible */
void R3N_fn_vAgoMemRepoison(void)
{
    ubiU32 i;

    __asan_poison_memory_region(AGO2_g_a_ucMemHeap, AGO2_C_ulMemHeapSize);
    for (i = 0; i < AGO2_g_ulNbMemBlocks && i < AGO2_C_ulMaxMemBlocks; i++) {
        AGO2_tdstMemBlock *p_stBlock = &AGO2_g_a_stMemBlocks[i];
        ubiU32 ulData = p_stBlock->ulSize - AGO2_C_ulMemBlockHeaderSize;
        ubiU32 k = p_stBlock->ulHandle % R3N_C_ulNbSizes;

        if (p_stBlock->p_ucBlock < AGO2_g_a_ucMemHeap ||
            p_stBlock->p_ucBlock + p_stBlock->ulSize > AGO2_g_a_ucMemHeap + AGO2_C_ulMemHeapSize)
            continue;
        if (R3N_g_a_stAgoSizes[k].ulHandle == p_stBlock->ulHandle && R3N_g_a_stAgoSizes[k].ulSize <= ulData)
            ulData = R3N_g_a_stAgoSizes[k].ulSize;
        __asan_unpoison_memory_region(p_stBlock->p_ucBlock + AGO2_C_ulMemBlockHeaderSize, ulData);
    }
}
#else
void R3N_fn_vAgoMemUnpoison(void) {}
void R3N_fn_vAgoMemRepoison(void) {}
#endif

/* ---- vérification de la table des blocs ---- | EN: ---- checking the block table ---- */

static int R3N_g_lAgoCheck = -1;   /* -1 : R3_AGO_CHECK pas encore lu | EN: -1: R3_AGO_CHECK not yet read */
static unsigned long R3N_g_ulNbShrinks;

/* appelé à la fin d'AGO2_MEM_Shrink (natif) : les blocs ont pu bouger, tout pointeur gardé sur eux est périmé
 * EN: called at the end of AGO2_MEM_Shrink (native): blocks may have moved, any saved pointer to them is stale */
void R3N_fn_vAgoMemNoteShrink(void)
{
    R3N_g_ulNbShrinks++;
    if (R3N_g_lAgoCheck > 0)
        printf("[agocheck] compactage n°%lu du tas, trame %u (%u blocs)\n", R3N_g_ulNbShrinks,
               GAM_g_stEngineStructure.ulTrameNumber, AGO2_g_ulNbMemBlocks);
}
static int R3N_g_bAgoReported;
static unsigned long R3N_g_ulAgoPasses;

#define R3N_NOASAN __attribute__((no_sanitize("address")))

/* table de méthodes connue (symbole AGO3_g_stVtbl…) ; cache des adresses déjà vues
 * EN: known method table (symbol AGO3_g_stVtbl…); cache of addresses already seen */
static const void *R3N_g_a_p_vGoodVtbl[64];
static int R3N_g_lNbGoodVtbl;
static int R3N_fn_bIsAgo3VTable(const void *p_vVTable)
{
    Dl_info stInfo;
    int i;

    for (i = 0; i < R3N_g_lNbGoodVtbl; i++)
        if (R3N_g_a_p_vGoodVtbl[i] == p_vVTable)
            return 1;
    if (!dladdr(p_vVTable, &stInfo) || stInfo.dli_sname == NULL || stInfo.dli_saddr != p_vVTable
        || strstr(stInfo.dli_sname, "AGO3_g_stVtbl") == NULL)
        return 0;
    if (R3N_g_lNbGoodVtbl < 64)
        R3N_g_a_p_vGoodVtbl[R3N_g_lNbGoodVtbl++] = p_vVTable;
    return 1;
}

/* dernière table de méthodes valide vue pour chaque emplacement AGO3 (poignée, table)
 * EN: last valid method table seen for each AGO3 slot (handle, table) */
static struct {
    ubiU32 ulHandle;
    const void *p_vVTable;
} R3N_g_a_stLastGood[AGO3_C_ulMaxParts];

/* description d'un bloc : objet AGO3 (classe d'après sa table) ou particules d'un groupe AGO2
 * EN: description of a block: AGO3 object (class from its table) or particles of an AGO2 group */
R3N_NOASAN static void R3N_fn_vDescribeBlock(char *szOut, size_t ulLen, ubiU32 ulHandle, ubiU8 *p_ucData)
{
    ubiU32 i;

    for (i = 0; i < AGO3_C_ulMaxParts; i++) {
        if (AGO3_g_a_ulPartHandles[i] == ulHandle && ulHandle != 0) {
            AGO3_tdstObject *p_stObject = (AGO3_tdstObject *)p_ucData;
            Dl_info stInfo;

            if (p_ucData >= AGO2_g_a_ucMemHeap && p_ucData + sizeof(*p_stObject) <= AGO2_g_a_ucMemHeap + AGO2_C_ulMemHeapSize
                && dladdr(p_stObject->p_stVTable, &stInfo) && stInfo.dli_sname != NULL)
                snprintf(szOut, ulLen, "AGO3 emplacement %u, table %s", i, stInfo.dli_sname);
            else
                snprintf(szOut, ulLen, "AGO3 emplacement %u, table %p", i, (void *)p_stObject->p_stVTable);
            return;
        }
    }
    for (i = 0; i < AGO2_g_ulNbParts && i < 310; i++) {
        if (AGO2_g_a_stParts[i].ulMemHandle == ulHandle && ulHandle != 0) {
            snprintf(szOut, ulLen, "AGO2 groupe %u, type %u, %d particules", i, AGO2_g_a_stParts[i].ulType,
                     (int)AGO2_g_a_stParts[i].lNbParticles);
            return;
        }
    }
    snprintf(szOut, ulLen, "propriétaire inconnu (bloc d'étincelles AGO3 ou poignée perdue)");
}

static int R3N_fn_lCompareBlocks(const void *p_vA, const void *p_vB)
{
    const AGO2_tdstMemBlock *p_stA = *(AGO2_tdstMemBlock *const *)p_vA, *p_stB = *(AGO2_tdstMemBlock *const *)p_vB;
    return p_stA->p_ucBlock < p_stB->p_ucBlock ? -1 : p_stA->p_ucBlock > p_stB->p_ucBlock;
}

R3N_NOASAN static void R3N_fn_vReport(const char *szWhere, const char *szWhat, AGO2_tdstMemBlock *p_stBad,
                           AGO2_tdstMemBlock *p_stPrev)
{
    char szDesc[160];

    R3N_g_bAgoReported = 1;
    printf("[agocheck] INCOHÉRENCE %s, trame %u (passage %lu) : %s\n", szWhere,
           GAM_g_stEngineStructure.ulTrameNumber, R3N_g_ulAgoPasses, szWhat);
    if (p_stBad != NULL) {
        ubiU8 *p_ucBlock = p_stBad->p_ucBlock;
        int bIn = p_ucBlock >= AGO2_g_a_ucMemHeap && p_ucBlock + 16 <= AGO2_g_a_ucMemHeap + AGO2_C_ulMemHeapSize;

        R3N_fn_vDescribeBlock(szDesc, sizeof(szDesc), p_stBad->ulHandle, bIn ? p_ucBlock + 16 : NULL);
        printf("[agocheck]   bloc n°%ld poignée %u taille %u adresse %p (tas +0x%lx) : %s\n",
               (long)(p_stBad - AGO2_g_a_stMemBlocks), p_stBad->ulHandle, p_stBad->ulSize, (void *)p_ucBlock,
               (long)(p_ucBlock - AGO2_g_a_ucMemHeap), szDesc);
        if (bIn)
            printf("[agocheck]   en-tête : %08x %08x %08x %08x\n", ((ubiU32 *)p_ucBlock)[0], ((ubiU32 *)p_ucBlock)[1],
                   ((ubiU32 *)p_ucBlock)[2], ((ubiU32 *)p_ucBlock)[3]);
    }
    if (p_stPrev != NULL) {
        ubiU32 k = p_stPrev->ulHandle % R3N_C_ulNbSizes;

        R3N_fn_vDescribeBlock(szDesc, sizeof(szDesc), p_stPrev->ulHandle, p_stPrev->p_ucBlock + 16);
        printf("[agocheck]   bloc précédent en mémoire : poignée %u taille %u (demandé %u) tas +0x%lx : %s\n",
               p_stPrev->ulHandle, p_stPrev->ulSize,
               R3N_g_a_stAgoSizes[k].ulHandle == p_stPrev->ulHandle ? R3N_g_a_stAgoSizes[k].ulSize : 0,
               (long)(p_stPrev->p_ucBlock - AGO2_g_a_ucMemHeap), szDesc);
    }
    fflush(stdout);
}

/* appelé au début d'AGO2_MEM_FreeFromHandle (natif) : libération du bloc d'un objet AGO3 encore inscrit et vivant
 * (pas marqué mort), hors AGO3_vInit : poignée périmée gardée ailleurs (signalé avec l'appelant, R3_AGO_CHECK=1)
 * EN: called at the start of AGO2_MEM_FreeFromHandle (native): freeing the block of an AGO3 object still registered
 * and alive (not marked dead), outside AGO3_vInit: stale handle kept elsewhere (reported with the caller,
 * R3_AGO_CHECK=1) */
R3N_NOASAN void R3N_fn_vAgoMemNoteFree(ubiU32 ulHandle, void *p_vCaller)
{
    ubiU32 i, j;

    if (R3N_g_lAgoCheck <= 0 || ulHandle == 0)
        return;
    for (i = 0; i < AGO3_C_ulMaxParts && AGO3_g_a_ulPartHandles[i] != ulHandle; i++)
        ;
    if (i == AGO3_C_ulMaxParts)
        return;
    for (j = 0; j < AGO2_g_ulNbMemBlocks && AGO2_g_a_stMemBlocks[j].ulHandle != ulHandle; j++)
        ;
    if (j < AGO2_g_ulNbMemBlocks) {
        AGO3_tdstObject *p_stObject = (AGO3_tdstObject *)(AGO2_g_a_stMemBlocks[j].p_ucBlock + 16);
        Dl_info stCaller, stClass;

        if (p_stObject->bDead != 0)
            return;
        if (dladdr(p_vCaller, &stCaller) && stCaller.dli_sname != NULL && strcmp(stCaller.dli_sname, "AGO3_vInit") == 0)
            return;   /* remise à zéro du module (changement de niveau) | EN: module reset (level change) */
        printf("[agocheck] libération du bloc de l'objet AGO3 vivant %s (poignée %u, emplacement %u), trame %u, "
               "par %s+0x%lx\n",
               dladdr(p_stObject->p_stVTable, &stClass) && stClass.dli_sname ? stClass.dli_sname : "?", ulHandle, i,
               GAM_g_stEngineStructure.ulTrameNumber,
               dladdr(p_vCaller, &stCaller) && stCaller.dli_sname ? stCaller.dli_sname : "?",
               dladdr(p_vCaller, &stCaller) ? (long)((char *)p_vCaller - (char *)stCaller.dli_saddr) : 0L);
        fflush(stdout);
    }
}

/* ---- R3_AGO_TEST=fist : essai du débordement des fumées des poings ----
 * Dès qu'un matériau de particule est disponible : une AGO3_FistSmoke (type 16) du côté 1 (taille négative), suivie
 * de 80 AGO3_ScoreDisplay (type 27, délai de 30 s) placées juste derrière elle dans le tas ; puis un sprite de fumée
 * par trame pendant 70 trames (l'objet ne meurt pas tant qu'il a des sprites) : les sprites 50 à 63 du côté 1 sont
 * écrits hors de l'objet (bogue de l'original, indices modulo 64), sur les ScoreDisplay voisins ; le parcours de
 * Process (modulo 50) part ensuite au-delà. Corrigé en natif (indices modulo 50) : rien ne doit être signalé.
 *
 * EN: ---- R3_AGO_TEST=fist: trial of the fist smoke overflow ----
 * As soon as a particle material is available: an AGO3_FistSmoke (type 16) of side 1 (negative size), followed
 * by 80 AGO3_ScoreDisplay (type 27, 30 s delay) placed right behind it in the heap; then one smoke sprite per
 * frame for 70 frames (the object does not die as long as it has sprites): sprites 50 to 63 of side 1 are
 * written outside the object (bug of the original, indices modulo 64), onto the neighboring ScoreDisplays; the
 * Process loop (modulo 50) then goes beyond. Fixed in native (indices modulo 50): nothing should be reported. */
extern AGO_tdstPart AGO_g_a_stParts[];
extern ubiU32 AGO_g_ulNbParts;
extern MTH3D_tdstVector AGO_g_stMainCharPosition;
void AGO3_vAddPart(ubiU32 ulType, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2, void *p_stMaterial,
                   MTH_tdxReal xSize, MTH3D_tdstVector *p_stPos3, MTH3D_tdstVector *p_stPos4, void *p_stMaterial2,
                   MTH_tdxReal xSize2);

static void R3N_fn_vAgoTestFist(void)
{
    static int lStep = -1;
    static void *p_vMaterial;
    MTH3D_tdstVector stPos, stDir = {1.0f, 0.0f, 0.0f}, stFade = {1.0f, 30.0f, 1.0f};
    ubiU32 i;

    static int iWanted = -1;                   /* R3_AGO_TEST lu une fois (appelé à chaque trame)
                                                * EN: R3_AGO_TEST read once (called every frame) */
    if (iWanted < 0) {
        const char *s = getenv("R3_AGO_TEST");
        iWanted = s != NULL && strcmp(s, "fist") == 0;
    }
    if (!iWanted)
        return;
    if (lStep < 0) {
        if (GAM_g_stEngineStructure.eEngineMode != 9)
            return;
        for (i = 0; i < AGO_g_ulNbParts && p_vMaterial == NULL; i++)
            p_vMaterial = AGO_g_a_stParts[i].p_stMaterial;
        if (p_vMaterial == NULL)
            return;
        lStep = 0;
        printf("[agotest] fumée de poing côté 1 + 80 ScoreDisplay, trame %u\n", GAM_g_stEngineStructure.ulTrameNumber);
    }
    if (lStep >= 70)
        return;
    stPos = AGO_g_stMainCharPosition;
    stPos.xZ += 2.0f;
    stPos.xX += 0.05f * (MTH_tdxReal)lStep;
    AGO3_vAddPart(16, &stPos, &stDir, p_vMaterial, -1.0f, NULL, NULL, NULL, 0.0f);
    if (lStep == 0)
        for (i = 0; i < 80; i++)
            AGO3_vAddPart(27, &stPos, &stFade, p_vMaterial, 10.0f, NULL, NULL, NULL, 0.0f);
    lStep++;
    if (lStep == 70)
        printf("[agotest] 70 sprites de fumée ajoutés, trame %u\n", GAM_g_stEngineStructure.ulTrameNumber);
}

/* appelé par AGO_vProcessAllParts (natif) avant et après chaque étape
 * EN: called by AGO_vProcessAllParts (native) before and after each step */
R3N_NOASAN void R3N_fn_vAgoMemCheck(const char *szWhere)
{
    static AGO2_tdstMemBlock *a_p_stSorted[AGO2_C_ulMaxMemBlocks];
    ubiU8 *p_ucHeapEnd = AGO2_g_a_ucMemHeap + AGO2_C_ulMemHeapSize;
    ubiU32 ulNb, i, j;
    char szWhat[200];

    if (R3N_g_lAgoCheck < 0) {
        const char *s = getenv("R3_AGO_CHECK");
        R3N_g_lAgoCheck = s != NULL && *s != '0';
        if (R3N_g_lAgoCheck)
            printf("[agocheck] vérification du tas AGO2_MEM à chaque étape d'AGO_vProcessAllParts\n");
    }
    if (szWhere[0] == 'a' && szWhere[1] == 'v')   /* « avant AGO2_vProcessAllParts » : une fois par trame
                                                   * EN: "before AGO2_vProcessAllParts": once per frame */
        R3N_fn_vAgoTestFist();
    if (!R3N_g_lAgoCheck || R3N_g_bAgoReported)
        return;
    R3N_g_ulAgoPasses++;
    ulNb = AGO2_g_ulNbMemBlocks;
    if (ulNb > AGO2_C_ulMaxMemBlocks) {
        snprintf(szWhat, sizeof(szWhat), "AGO2_g_ulNbMemBlocks = %u", ulNb);
        R3N_fn_vReport(szWhere, szWhat, NULL, NULL);
        return;
    }
    if (AGO2_g_ulNbFreeZones > 1002) {
        snprintf(szWhat, sizeof(szWhat), "AGO2_g_ulNbFreeZones = %u", AGO2_g_ulNbFreeZones);
        R3N_fn_vReport(szWhere, szWhat, NULL, NULL);
        return;
    }
    for (i = 0; i < ulNb; i++)
        a_p_stSorted[i] = &AGO2_g_a_stMemBlocks[i];
    qsort(a_p_stSorted, ulNb, sizeof(a_p_stSorted[0]), R3N_fn_lCompareBlocks);
    for (j = 0; j < ulNb; j++) {
        AGO2_tdstMemBlock *p_stBlock = a_p_stSorted[j], *p_stPrev = j ? a_p_stSorted[j - 1] : NULL;
        ubiU8 *p_ucBlock = p_stBlock->p_ucBlock;

        if (p_ucBlock < AGO2_g_a_ucMemHeap || p_ucBlock >= p_ucHeapEnd || ((uintptr_t)p_ucBlock & 15) != 0
            || p_stBlock->ulSize < 16 || (p_stBlock->ulSize & 15) != 0 || p_stBlock->ulSize > AGO2_C_ulMemHeapSize
            || p_ucBlock + p_stBlock->ulSize > p_ucHeapEnd) {
            snprintf(szWhat, sizeof(szWhat), "descripteur faux (adresse %p, taille %u)", (void *)p_ucBlock,
                     p_stBlock->ulSize);
            R3N_fn_vReport(szWhere, szWhat, p_stBlock, NULL);
            return;
        }
        if (p_stPrev != NULL && p_stPrev->p_ucBlock + p_stPrev->ulSize > p_ucBlock) {
            R3N_fn_vReport(szWhere, "blocs qui se recouvrent", p_stBlock, p_stPrev);
            return;
        }
        if (((ubiU32 *)p_ucBlock)[0] != p_stBlock->ulHandle || ((ubiU32 *)p_ucBlock)[1] != p_stBlock->ulSize) {
            R3N_fn_vReport(szWhere, "en-tête écrasé (débordement du bloc précédent ?)", p_stBlock, p_stPrev);
            return;
        }
    }
    for (i = 0; i < AGO2_g_ulNbFreeZones; i++) {
        AGO2_tdstFreeZone *p_stZone = &AGO2_g_a_stFreeZones[i];

        if (p_stZone->p_ucStart < AGO2_g_a_ucMemHeap || p_stZone->p_ucEnd > p_ucHeapEnd
            || p_stZone->p_ucStart > p_stZone->p_ucEnd
            || (ubiU32)(p_stZone->p_ucEnd - p_stZone->p_ucStart) != p_stZone->ulSize) {
            snprintf(szWhat, sizeof(szWhat), "zone libre %u fausse (%p à %p, %u octets)", i,
                     (void *)p_stZone->p_ucStart, (void *)p_stZone->p_ucEnd, p_stZone->ulSize);
            R3N_fn_vReport(szWhere, szWhat, NULL, NULL);
            return;
        }
    }
    if (AGO3_g_p_vTurningFistSmoke != NULL) {   /* pointeur (et non poignée) gardé d'une trame à l'autre
                                                 * EN: pointer (not handle) kept from one frame to the next */
        for (j = 0; j < ulNb && AGO2_g_a_stMemBlocks[j].p_ucBlock + AGO2_C_ulMemBlockHeaderSize
                                    != (ubiU8 *)AGO3_g_p_vTurningFistSmoke; j++)
            ;
        if (j == ulNb) {
            snprintf(szWhat, sizeof(szWhat), "AGO3_g_p_vTurningFistSmoke (%p, tas +0x%lx) ne désigne plus un bloc",
                     AGO3_g_p_vTurningFistSmoke, (long)((ubiU8 *)AGO3_g_p_vTurningFistSmoke - AGO2_g_a_ucMemHeap));
            R3N_fn_vReport(szWhere, szWhat, NULL, NULL);
            return;
        }
    }
    for (i = 0; i < AGO3_C_ulMaxParts; i++) {
        ubiU32 ulHandle = AGO3_g_a_ulPartHandles[i];

        if (ulHandle == 0)
            continue;
        for (j = 0; j < ulNb && AGO2_g_a_stMemBlocks[j].ulHandle != ulHandle; j++)
            ;
        if (j == ulNb) {
            snprintf(szWhat, sizeof(szWhat), "poignée AGO3 %u (emplacement %u) sans bloc", ulHandle, i);
            R3N_fn_vReport(szWhere, szWhat, NULL, NULL);
            return;
        }
        {
            AGO2_tdstMemBlock *p_stBlock = &AGO2_g_a_stMemBlocks[j];
            AGO3_tdstObject *p_stObject = (AGO3_tdstObject *)(p_stBlock->p_ucBlock + AGO2_C_ulMemBlockHeaderSize);

            if (!R3N_fn_bIsAgo3VTable(p_stObject->p_stVTable)) {
                Dl_info stInfo;
                const ubiU32 *p_ulWords = (const ubiU32 *)p_stObject;
                AGO2_tdstMemBlock *p_stPrev = NULL;
                ubiU32 k;

                for (k = 0; k < ulNb; k++)   /* bloc qui précède en mémoire | EN: block preceding in memory */
                    if (a_p_stSorted[k] == p_stBlock && k > 0)
                        p_stPrev = a_p_stSorted[k - 1];
                snprintf(szWhat, sizeof(szWhat), "table de méthodes AGO3 fausse (%p) emplacement %u ; avant : %s",
                         (void *)p_stObject->p_stVTable, i,
                         R3N_g_a_stLastGood[i].ulHandle == ulHandle && dladdr(R3N_g_a_stLastGood[i].p_vVTable, &stInfo)
                                 && stInfo.dli_sname != NULL
                             ? stInfo.dli_sname
                             : "?");
                R3N_fn_vReport(szWhere, szWhat, p_stBlock, p_stPrev);
                for (k = 0; k < 16; k++)
                    printf("%s%08x%s", k % 8 ? " " : (k ? "[agocheck]   objet +0x20 : " : "[agocheck]   objet +0x00 : "),
                           p_ulWords[k], k % 8 == 7 ? "\n" : "");
                fflush(stdout);
                return;
            }
            R3N_g_a_stLastGood[i].ulHandle = ulHandle;
            R3N_g_a_stLastGood[i].p_vVTable = p_stObject->p_stVTable;
        }
    }
    if (R3N_g_ulAgoPasses % 3000 == 0) {   /* bilan périodique : objets AGO3 vivants par classe, blocs
                                            * EN: periodic summary: live AGO3 objects per class, blocks */
        int a_lCount[64] = {0}, k;

        for (i = 0; i < AGO3_C_ulMaxParts; i++)
            if (AGO3_g_a_ulPartHandles[i] != 0)
                for (k = 0; k < R3N_g_lNbGoodVtbl; k++)
                    if (R3N_g_a_p_vGoodVtbl[k] == R3N_g_a_stLastGood[i].p_vVTable)
                        a_lCount[k]++;
        printf("[agocheck] trame %u : %u blocs, %u zones libres, %lu compactages ;", GAM_g_stEngineStructure.ulTrameNumber,
               ulNb, AGO2_g_ulNbFreeZones, R3N_g_ulNbShrinks);
        for (k = 0; k < R3N_g_lNbGoodVtbl; k++) {
            Dl_info stInfo;
            if (a_lCount[k] && dladdr(R3N_g_a_p_vGoodVtbl[k], &stInfo) && stInfo.dli_sname)
                printf(" %s %d", stInfo.dli_sname + (stInfo.dli_sname[0] == '_') + 13, a_lCount[k]);
        }
        printf("\n");
        fflush(stdout);
    }
}
