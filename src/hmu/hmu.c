/*
 * hmu.c — module HMU : création, destruction et choix des blocs de mémoire par phase de chargement.
 * Globales : src/hmu/globals.tsv. Chaque fonction publique travaille en section critique.
 * EN: hmu.c — HMU module: creation, destruction and choice of memory blocks per loading phase.
 * Globals: src/hmu/globals.tsv. Each public function works in a critical section.
 */
#include "hmu.h"

/* Paramètres passés à Mmg_fn_vInitSpecificBlock pour tous les blocs HMU
 * EN: Parameters passed to Mmg_fn_vInitSpecificBlock for all HMU blocks */
#define HMU_C_ulMaxNbFree 0x18600           /* 99 840 : nombre maximal de zones libres (supposé)
                                             * EN: 99,840: maximum number of free areas (assumed) */
/* 4 sur l'original ; en natif, taille d'un pointeur (données des blocs alignées)
 * EN: 4 on the original; in native, size of a pointer (block data aligned) */
#define HMU_C_ucAlignment ((ubiU8)sizeof(void *))
#define HMU_C_ucModeNormal 13               /* mode d'un bloc normal (supposé) | EN: mode of a normal block (assumed) */
#define HMU_C_ucModeTemp 12                 /* mode d'un bloc temporaire ou binaire (supposé)
                                             * EN: mode of a temporary or binary block (assumed) */

extern ubiU8 HMU_g_bIsInitialized;
extern ubiU8 HMU_g_ucModuleId;              /* identifiant du module auprès de Mmg/Erm
                                             * EN: module identifier with Mmg/Erm */
extern HMU_tdstMemoryInfo HMU_g_stMemoryInfo;
extern tdstBlockInfoPriv *MMG_g_a_p_stBlockInfoPriv[]; /* descriptions des blocs, par module
                                                        * EN: block descriptions, per module */

/* 0x130c10 */
ACP_tdxBool HMU_fn_bIsInitialized(void)
{
    return HMU_g_bIsInitialized;
}

/* 0x130490 : bloc des allocations temporaires courantes | EN: block of the current temporary allocations */
ubiU8 HMU_fn_ucGetActualTempMemoryBlockUsed(void)
{
    ubiU8 ucBlock;

    HMU_fn_vEnterCriticalSection();
    ucBlock = (ubiU8)HMU_g_stMemoryInfo.ulActualTempBlock;
    HMU_fn_vLeaveCriticalSection();
    return ucBlock;
}

/* 0x130510 : bloc des allocations normales courantes | EN: block of the current normal allocations */
ubiU8 HMU_fn_ucGetActualNormalMemoryBlockUsed(void)
{
    ubiU8 ucBlock;

    HMU_fn_vEnterCriticalSection();
    ucBlock = (ubiU8)HMU_g_stMemoryInfo.ulActualNormalBlock;
    HMU_fn_vLeaveCriticalSection();
    return ucBlock;
}

/* Les numéros de blocs normaux sont des constantes ; l'original passe quand même par la section critique.
 * EN: The normal block numbers are constants; the original still goes through the critical section. */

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

/* Choisit les blocs normal et temporaire courants | EN: Choose the current normal and temporary blocks */
static void HMU_fn_vSetActualBlocks(ubiU32 ulNormalBlock, ubiU32 ulTempBlock)
{
    HMU_tdstMemoryInfo *p_stInfo = &HMU_g_stMemoryInfo;

    HMU_fn_vEnterCriticalSection();
    p_stInfo->ulActualNormalBlock = ulNormalBlock;
    p_stInfo->ulActualTempBlock = ulTempBlock;
    HMU_fn_vLeaveCriticalSection();
}

/* 0x12fc40 : mode binaire : seul le bloc normal change | EN: binary mode: only the normal block changes */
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

/* Crée le bloc Mmg ucBlock de ulSize octets et le marque créé
 * EN: Create Mmg block ucBlock of ulSize bytes and mark it created */
static void HMU_fn_vInitBlock(ubiU8 ucBlock, ubiU32 ulSize, ubiU8 ucMode)
{
    ubiU8 ucModuleId;

    HMU_fn_vEnterCriticalSection();
    ucModuleId = HMU_g_ucModuleId;
    Mmg_fn_vInitSpecificBlock(ucBlock, ucModuleId, MMG_g_a_p_stBlockInfoPriv[ucModuleId], ulSize,
                              HMU_C_ulMaxNbFree, HMU_C_ucAlignment, ucMode);
    HMU_g_stMemoryInfo.a_ucBlockFlag[ucBlock] = 0;
    HMU_g_stMemoryInfo.a_bBlockCreated[ucBlock] = 1;
    HMU_fn_vLeaveCriticalSection();
}

/* Détruit les blocs normal et temporaire d'une phase | EN: Destroy the normal and temporary blocks of a phase */
static void HMU_fn_vDeleteBlocks(ubiU8 ucNormalBlock, ubiU8 ucTempBlock)
{
    ubiU8 ucModuleId;

    HMU_fn_vEnterCriticalSection();
    ucModuleId = HMU_g_ucModuleId;
    Mmg_fn_vDeleteBlock(ucNormalBlock, ucModuleId, MMG_g_a_p_stBlockInfoPriv[ucModuleId]);
    ucModuleId = HMU_g_ucModuleId;
    HMU_g_stMemoryInfo.a_bBlockCreated[ucNormalBlock] = 0;
    Mmg_fn_vDeleteBlock(ucTempBlock, ucModuleId, MMG_g_a_p_stBlockInfoPriv[ucModuleId]);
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

/* ======================================================================================================
 * Section critique et blocs du son
 * ======================================================================================================
 * EN: ======================================================================================================
 * Critical section and sound blocks
 * ====================================================================================================== */

#define HMU_C_ulErrSndTableFull 9           /* numéro d'erreur Erm : HMU_g_a_p_vSndBlocks plein (supposé)
                                             * EN: Erm error number: HMU_g_a_p_vSndBlocks full (assumed) */

extern R3_CRITICAL_SECTION HMU_g_stCriticalSection;
extern ubiU8 HMU_g_bCriticalSectionCreated;
extern void *HMU_g_a_p_vSndBlocks[HMU_C_ulNbSndBlocks];
extern ubiU32 HMU_g_ulSndBlocksMaxIndex;
extern ubiU8 HMU_g_bSndBlocksToClear;

/* 0x130dd0 — initialise la section critique une seule fois | EN: initialize the critical section only once */
void HMU_fn_vCreateCriticalSection(void)
{
    if (HMU_g_bCriticalSectionCreated == 0) {
        InitializeCriticalSection(&HMU_g_stCriticalSection);
        HMU_g_bCriticalSectionCreated = 1;
    }
}

/* 0x130d30 — entre en section critique (la crée au premier appel)
 * EN: enter the critical section (creates it on the first call) */
void HMU_fn_vEnterCriticalSection(void)
{
    if (HMU_g_bCriticalSectionCreated == 0) {
        InitializeCriticalSection(&HMU_g_stCriticalSection);
        HMU_g_bCriticalSectionCreated = 1;
    }
    EnterCriticalSection(&HMU_g_stCriticalSection);
}

/* 0x130cd0 */
void HMU_fn_vLeaveCriticalSection(void)
{
    LeaveCriticalSection(&HMU_g_stCriticalSection);
}

/* 0x12f4f0 — allocation pour le son : par malloc (rangé dans HMU_g_a_p_vSndBlocks) tant que HMU n'est pas
 * initialisé, sinon dans le bloc temporaire 1
 * EN: allocation for sound: through malloc (stored in HMU_g_a_p_vSndBlocks) as long as HMU is not
 * initialized, otherwise in temporary block 1 */
void *HMU_fn_pvSndMalloc(ubiU32 ulSize)
{
    void *p_vBlock;
    ubiU32 ulIndex;
    ubiU8 ucSavedBlock;

    HMU_fn_vEnterCriticalSection();
    if (HMU_g_bSndBlocksToClear != 0) {
        memset(HMU_g_a_p_vSndBlocks, 0, sizeof(HMU_g_a_p_vSndBlocks));
        HMU_g_ulSndBlocksMaxIndex = 0;
        HMU_g_bSndBlocksToClear = 0;
    }
    if (!HMU_fn_bIsInitialized()) {
        p_vBlock = malloc(ulSize);
        for (ulIndex = 0; ulIndex < HMU_C_ulNbSndBlocks && HMU_g_a_p_vSndBlocks[ulIndex] != NULL; ulIndex++)
            ;
        if (ulIndex != HMU_C_ulNbSndBlocks) {
            HMU_g_a_p_vSndBlocks[ulIndex] = p_vBlock;
            if (ulIndex > HMU_g_ulSndBlocksMaxIndex)
                HMU_g_ulSndBlocksMaxIndex = ulIndex;
        } else {
            /* table pleine : le bloc reste alloué, mais n'est pas suivi
             * EN: table full: the block stays allocated, but is not tracked */
            Erm_fn_ClearLastError(0);
            Erm_fn_v_UpdateLastError(10, HMU_g_ucModuleId, 0, HMU_C_ulErrSndTableFull, -1, 255, 255, NULL);
        }
    } else {
        ucSavedBlock = HMU_fn_ucGetActualTempMemoryBlockUsed();
        HMU_fn_vSetActualTempMemoryBlock(HMU_C_ucBlockFixTemp);
        p_vBlock = HMU_fn_p_vMalloc(ulSize, 1);
        HMU_fn_vSetActualTempMemoryBlock(ucSavedBlock);
    }
    HMU_fn_vLeaveCriticalSection();
    return p_vBlock;
}

/* 0x12f2a0 — réallocation pour le son. Un bloc hors de Mmg cherché dans HMU_g_a_p_vSndBlocks est réalloué par
 * realloc ; dans ce cas, la fonction rend la main SANS quitter la section critique (comme l'original)
 * EN: reallocation for sound. A block outside Mmg looked up in HMU_g_a_p_vSndBlocks is reallocated by
 * realloc; in that case, the function returns WITHOUT leaving the critical section (like the original) */
void *HMU_fn_p_vSndRealloc(void *p_vBlock, ubiU32 ulSize)
{
    void *p_vNewBlock = NULL;
    ubiU16 uwBlockId;
    void *p_vBegin;
    ubiU32 ulIndex;
    ubiU8 ucSavedBlock;

    HMU_fn_vEnterCriticalSection();
    Mmg_fn_vWhereIs(p_vBlock, &uwBlockId, &p_vBegin);
    if (!HMU_fn_bIsInitialized() || uwBlockId == 0xFFFF) {
        for (ulIndex = 0; ulIndex <= HMU_g_ulSndBlocksMaxIndex; ulIndex++) {
            if (HMU_g_a_p_vSndBlocks[ulIndex] == p_vBlock) {
                p_vNewBlock = realloc(p_vBlock, ulSize);
                HMU_g_a_p_vSndBlocks[ulIndex] = p_vNewBlock;
                return p_vNewBlock;
            }
        }
    }
    if (HMU_fn_bIsInitialized()) {
        ucSavedBlock = HMU_fn_ucGetActualTempMemoryBlockUsed();
        HMU_fn_vSetActualTempMemoryBlock(HMU_C_ucBlockFixTemp);
        p_vNewBlock = HMU_fn_p_vRealloc(p_vBlock, ulSize, 1);
        HMU_fn_vSetActualTempMemoryBlock(ucSavedBlock);
    }
    HMU_fn_vLeaveCriticalSection();
    return p_vNewBlock;
}

/* 0x12f3d0 — libération pour le son : free si le bloc est dans HMU_g_a_p_vSndBlocks, HMU_fn_vFree sinon ;
 * *p_p_vBlock mis à NULL
 * EN: release for sound: free if the block is in HMU_g_a_p_vSndBlocks, HMU_fn_vFree otherwise;
 * *p_p_vBlock set to NULL */
void HMU_fn_vSndFree(void **p_p_vBlock)
{
    ACP_tdxBool bFreed = 0;
    ubiU16 uwBlockId;
    void *p_vBegin;
    ubiU32 ulIndex;
    ubiU8 ucSavedBlock;

    HMU_fn_vEnterCriticalSection();
    Mmg_fn_vWhereIs(*p_p_vBlock, &uwBlockId, &p_vBegin);
    if (!HMU_fn_bIsInitialized() || uwBlockId == 0xFFFF) {
        for (ulIndex = 0; ulIndex <= HMU_g_ulSndBlocksMaxIndex && !bFreed; ulIndex++) {
            if (HMU_g_a_p_vSndBlocks[ulIndex] == *p_p_vBlock) {
                free(*p_p_vBlock);
                *p_p_vBlock = NULL;
                bFreed = 1;
                HMU_g_a_p_vSndBlocks[ulIndex] = NULL;
            }
        }
    }
    if (HMU_fn_bIsInitialized() && !bFreed) {
        ucSavedBlock = HMU_fn_ucGetActualTempMemoryBlockUsed();
        HMU_fn_vSetActualTempMemoryBlock(HMU_C_ucBlockFixTemp);
        HMU_fn_vFree(p_p_vBlock, 1);
        HMU_fn_vSetActualTempMemoryBlock(ucSavedBlock);
    }
    HMU_fn_vLeaveCriticalSection();
}

/* ======================================================================================================
 * Allocation, réallocation, libération ; initialisation
 * ======================================================================================================
 * EN: ======================================================================================================
 * Allocation, reallocation, release; initialization
 * ====================================================================================================== */

#define HMU_C_uwFatalErrorLast 10           /* erreurs HMU de numéro inférieur : fatales (Erm)
                                             * EN: HMU errors with a lower number: fatal (Erm) */
#define HMU_C_uwErrNullSize 4               /* allocation de taille nulle (supposé)
                                             * EN: zero-size allocation (assumed) */
#define HMU_C_uwErrReallocNullSize 5        /* réallocation à la taille nulle (supposé)
                                             * EN: reallocation to zero size (assumed) */
#define HMU_C_uwErrTempAndDynamicFull 6     /* bloc temporaire plein et allocation dynamique impossible (supposé)
                                             * EN: temporary block full and dynamic allocation impossible (assumed) */
#define HMU_C_uwErrNormalFull 8             /* bloc normal plein (supposé) | EN: normal block full (assumed) */
#define HMU_C_ucNbMmgBlocks 9               /* blocs inscrits auprès de Mmg | EN: blocks registered with Mmg */
#define HMU_C_ulMmgUnused 100000            /* troisième argument de Mmg_fn_v_InitMmg (inutilisé)
                                             * EN: third argument of Mmg_fn_v_InitMmg (unused) */

/* Signale l'erreur uwError de HMU sur le canal 0 | EN: Report HMU error uwError on channel 0 */
static void HMU_fn_vError(ubiU16 uwError)
{
    Erm_fn_ClearLastError(0);
    Erm_fn_v_UpdateLastError(HMU_C_uwFatalErrorLast, HMU_g_ucModuleId, 0, uwError, -1, 255, 255, NULL);
}

/* 0x12f9f0 — alloue ulSize octets dans le bloc normal ou temporaire courant. Bloc temporaire plein : le bloc est
 * marqué débordé et l'allocation se fait en mémoire dynamique. La mémoire normale est remise à zéro
 * EN: allocate ulSize bytes in the current normal or temporary block. Temporary block full: the block is
 * marked overflowed and the allocation is made in dynamic memory. Normal memory is zeroed */
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 bTemporary)
{
    void *p_vBlock;
    ubiU8 ucBlock;

    HMU_fn_vEnterCriticalSection();
    if (bTemporary)
        ucBlock = HMU_fn_ucGetActualTempMemoryBlockUsed();
    else
        ucBlock = HMU_fn_ucGetActualNormalMemoryBlockUsed();
    if (ulSize == 0)
        HMU_fn_vError(HMU_C_uwErrNullSize);
    if (bTemporary)
        Mmg_fn_vDisableAllocationError();
    Mmg_fn_v_SetModeAlloc(HMU_g_ucModuleId, ucBlock, 0);
    p_vBlock = fn_p_vGenAlloc(ulSize, 0);
    if (p_vBlock == NULL) {
        if (bTemporary) {
            if (HMU_g_stMemoryInfo.a_ucBlockFlag[ucBlock] == 0)
                HMU_g_stMemoryInfo.a_ucBlockFlag[ucBlock] = 1;
            Mmg_fn_v_SetModeAlloc(HMU_g_ucModuleId, Mmg_C_ucDynamicBlock, 0);
            p_vBlock = fn_p_vGenAlloc(ulSize, 0);
            if (p_vBlock == NULL)
                HMU_fn_vError(HMU_C_uwErrTempAndDynamicFull);
        } else {
            HMU_fn_vError(HMU_C_uwErrNormalFull);
        }
    }
    Mmg_fn_vEnableAllocationError();
    if (!bTemporary && p_vBlock != NULL)
        memset(p_vBlock, 0, ulSize);
    HMU_g_stMemoryInfo.a_ulNbAllocations[ucBlock]++;
    HMU_fn_vLeaveCriticalSection();
    return p_vBlock;
}

/* 0x12f670 — libère *p_p_vBlock (rien si HMU n'est pas initialisé, ou si son bloc a été détruit) et le met à NULL.
 * Un bloc hors des blocs Mmg est compté dans le bloc courant (normal ou temporaire)
 * EN: free *p_p_vBlock (nothing if HMU is not initialized, or if its block has been destroyed) and set it to NULL.
 * A block outside the Mmg blocks is counted in the current block (normal or temporary) */
void HMU_fn_vFree(void **p_p_vBlock, ubiU8 bTemporary)
{
    ubiU16 uwBlockId;
    void *p_vBegin;
    ubiU8 ucBlock;

    HMU_fn_vEnterCriticalSection();
    if (!HMU_fn_bIsInitialized()) {
        HMU_fn_vLeaveCriticalSection();
        return;
    }
    Mmg_fn_vWhereIs(*p_p_vBlock, &uwBlockId, &p_vBegin);
    if (uwBlockId == 0xFFFF) {
        if (bTemporary)
            ucBlock = HMU_fn_ucGetActualTempMemoryBlockUsed();
        else
            ucBlock = HMU_fn_ucGetActualNormalMemoryBlockUsed();
        Mmg_fn_v_SetModeAlloc(HMU_g_ucModuleId, Mmg_C_ucDynamicBlock, 0);
    } else {
        ucBlock = (ubiU8)uwBlockId;
        if (HMU_g_stMemoryInfo.a_bBlockCreated[ucBlock] == 0) {
            HMU_fn_vLeaveCriticalSection();
            return;
        }
        Mmg_fn_v_SetModeAlloc(HMU_g_ucModuleId, ucBlock, 0);
    }
    HMU_g_stMemoryInfo.a_ulNbAllocations[ucBlock]--;
    fn_vGenFree(*p_p_vBlock, 0);
    *p_p_vBlock = NULL;
    HMU_fn_vLeaveCriticalSection();
}

/* 0x12f7b0 — réalloue p_vBlock dans son bloc. Échec (ou bloc hors Mmg) en mémoire temporaire : nouveau bloc en
 * mémoire dynamique, l'ancien contenu y est recopié sur ulSize octets (l'ancien bloc n'est pas libéré)
 * EN: reallocate p_vBlock in its block. Failure (or block outside Mmg) in temporary memory: new block in
 * dynamic memory, the old content is copied into it over ulSize bytes (the old block is not freed) */
void *HMU_fn_p_vRealloc(void *p_vBlock, ubiU32 ulSize, ubiU8 bTemporary)
{
    void *p_vNewBlock = NULL;
    ubiU16 uwBlockId;
    void *p_vBegin;
    ubiU8 ucBlock;

    HMU_fn_vEnterCriticalSection();
    if (ulSize == 0)
        HMU_fn_vError(HMU_C_uwErrReallocNullSize);
    Mmg_fn_vWhereIs(p_vBlock, &uwBlockId, &p_vBegin);
    if (uwBlockId != 0xFFFF) {
        ucBlock = (ubiU8)uwBlockId;
        if (bTemporary)
            Mmg_fn_vDisableAllocationError();
        Mmg_fn_v_SetModeAlloc(HMU_g_ucModuleId, ucBlock, 0);
        p_vNewBlock = fn_p_vGenRealloc(p_vBlock, ulSize, 0);
    } else if (bTemporary) {
        ucBlock = HMU_fn_ucGetActualTempMemoryBlockUsed();
    } else {
        ucBlock = HMU_fn_ucGetActualNormalMemoryBlockUsed();
    }
    if (p_vNewBlock == NULL) {
        if (bTemporary) {
            if (HMU_g_stMemoryInfo.a_ucBlockFlag[ucBlock] == 0)
                HMU_g_stMemoryInfo.a_ucBlockFlag[ucBlock] = 1;
            Mmg_fn_v_SetModeAlloc(HMU_g_ucModuleId, Mmg_C_ucDynamicBlock, 0);
            p_vNewBlock = fn_p_vGenAlloc(ulSize, 0);
            if (p_vNewBlock == NULL) {
                HMU_fn_vError(HMU_C_uwErrTempAndDynamicFull);
            } else {
                switch (ulSize) {
                case 1:
                    *(ubiU8 *)p_vNewBlock = *(ubiU8 *)p_vBlock;
                    break;
                case 4:
                    *(ubiU32 *)p_vNewBlock = *(ubiU32 *)p_vBlock;
                    break;
                case 2:
                    *(ubiU16 *)p_vNewBlock = *(ubiU16 *)p_vBlock;
                    break;
                case 8:
                    *(double *)p_vNewBlock = *(double *)p_vBlock;   /* lfd / stfd : copie des bits
                                                                     * EN: lfd / stfd: bit copy */
                    break;
                default:
                    R3_MemMove(p_vNewBlock, p_vBlock, ulSize);
                    break;
                }
            }
        } else {
            HMU_fn_vError(HMU_C_uwErrNormalFull);
        }
    }
    Mmg_fn_vEnableAllocationError();
    HMU_fn_vLeaveCriticalSection();
    return p_vNewBlock;
}

/* 0x130b20 — première initialisation : inscription auprès d'Erm et de Mmg (9 blocs), blocs courants fixes,
 * aucun bloc créé
 * EN: first initialization: registration with Erm and Mmg (9 blocks), fixed current blocks,
 * no block created */
void HMU_fn_vFirstInit(void)
{
    ubiU8 i;

    HMU_fn_vCreateCriticalSection();
    HMU_fn_vEnterCriticalSection();
    if (HMU_g_ucModuleId == 255)
        HMU_g_ucModuleId = Erm_fn_ucInitErrMsg();
    Mmg_fn_v_InitMmg(HMU_g_ucModuleId, HMU_C_ucNbMmgBlocks, HMU_C_ulMmgUnused);
    Mmg_fn_vCheckAlignmentValidity();
    HMU_g_stMemoryInfo.ulActualNormalBlock = HMU_C_ucBlockFixNormal;
    HMU_g_stMemoryInfo.ulActualTempBlock = HMU_C_ucBlockFixTemp;
    for (i = 0; i < HMU_C_ucNbBlocks; i++) {
        HMU_g_stMemoryInfo.a_ucBlockFlag[i] = 0;
        HMU_g_stMemoryInfo.a_bBlockCreated[i] = 0;
    }
    HMU_g_bIsInitialized = 1;
    HMU_fn_vLeaveCriticalSection();
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
void *HMU_g_a_p_vSndBlocks[HMU_C_ulNbSndBlocks];   /* données+0x1e0c60 */
ubiU8 HMU_g_bCriticalSectionCreated;   /* données+0x1e1c50 */
ubiU8 HMU_g_bIsInitialized;   /* données+0x1e1c18 */
ubiU8 HMU_g_bSndBlocksToClear = 0x1u;   /* données+0x44d0 */
R3_CRITICAL_SECTION HMU_g_stCriticalSection;   /* données+0x1e1c38 */
HMU_tdstMemoryInfo HMU_g_stMemoryInfo;   /* données+0x274ad8 */
ubiU8 HMU_g_ucModuleId = 0xffu;   /* données+0x133c7 */
ubiU32 HMU_g_ulSndBlocksMaxIndex;   /* données+0x1e0c58 */
#endif /* R3_NATIVE */
