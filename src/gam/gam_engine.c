/*
 * gam_engine.c — module GAM : état de chargement du moteur.
 * Globales : src/platform/r3_globals.tsv.
 * EN: gam_engine.c — GAM module: engine loading state.
 * Globals: src/platform/r3_globals.tsv.
 */
#include "gam.h"

/* Modes de chargement du moteur (GAM_g_ulEngineLoadingMode) | EN: Engine loading modes (GAM_g_ulEngineLoadingMode) */
#define GAM_C_ulLoadingFix 0          /* chargement de la partie fixe (fix.lvl) | EN: loading of the fix (fix.lvl) */
#define GAM_C_ulLoadingTransition 2   /* chargement d'un niveau avec transition
                                       * EN: loading of a level with transition */

extern ubiU32 GAM_g_ulEngineLoadingMode;
extern char GAM_g_szVignetteCntName[];   /* "Vignette.cnt" */
#ifdef R3_NATIVE
char GAM_g_szVignetteCntName[] = "Vignette.cnt";   /* constante de la section de code (code:0x29c5c7)
                                                    * EN: code section constant (code:0x29c5c7) */
#endif

/* 0x197340 */
ACP_tdxBool GAM_fn_bIsEngineInFixMode(void)
{
    return GAM_g_ulEngineLoadingMode == GAM_C_ulLoadingFix;
}

/* 0x1972f0 */
ACP_tdxBool GAM_fn_bIsEngineInTransitionMode(void)
{
    return GAM_g_ulEngineLoadingMode == GAM_C_ulLoadingTransition;
}

/* 0x197380 */
ubiU16 GAM_fn_uwGetEngineLoading(void)
{
    return (ubiU16)GAM_g_ulEngineLoadingMode;
}

/* 0x196930 : nom du fichier des vignettes de chargement | EN: name of the loading vignettes file */
char *GAM_fn_p_szGetVignettesCntNameUsed(void)
{
    return GAM_g_szVignetteCntName;
}

/* ---- Modes de chargement et canal mémoire courant ---- | EN: ---- Loading modes and current memory channel ---- */

#define GAM_C_ulLoadingLevel 1        /* chargement d'un niveau | EN: loading of a level */
#define GAM_C_lTransitionBloc2 1      /* fn_lGetTransitionBloc : second bloc de transition
                                       * EN: fn_lGetTransitionBloc: second transition block */

extern ubiU16 GAM_g_uwLoadingLevelFlags;
extern ubiU32 GAM_g_ulAllocModeStackIndex;
extern ubiU32 GAM_g_a_ulAllocModeStack[];
extern ubiU8 GAM_g_bTransitionMemoryAvailable;

/* 0x196e30 : vrai si un des bits demandés est levé (nommée « v » mais renvoie un booléen)
 * EN: true if one of the requested bits is set (named "v" but returns a boolean) */
ACP_tdxBool GAM_fn_vGetLoadingLevel(ubiU32 ulMask)
{
    return (GAM_g_uwLoadingLevelFlags & ulMask) != 0;
}

/* 0x197170 : passe en mode transition (si la mémoire de transition existe)
 * EN: switches to transition mode (if the transition memory exists) */
void GAM_fn_vSetEngineInTransitionMode(void)
{
    if (GAM_g_bTransitionMemoryAvailable == 0)
        return;
    GAM_g_ulEngineLoadingMode = GAM_C_ulLoadingTransition;
    if (fn_lGetTransitionBloc() == GAM_C_lTransitionBloc2) {
        HMU_fn_vSetMemoriesInTransition2Mode();
        GLI_vSignalCurrentMemoryChannel(HMU_fn_ucGetTransition2NormalMemoryBlock());
    } else {
        HMU_fn_vSetMemoriesInTransition1Mode();
        GLI_vSignalCurrentMemoryChannel(HMU_fn_ucGetTransition1NormalMemoryBlock());
    }
}

/* 0x197210 */
void GAM_fn_vSetEngineInLevelMode(void)
{
    GAM_g_ulEngineLoadingMode = GAM_C_ulLoadingLevel;
    HMU_fn_vSetMemoriesInLevelMode();
    GLI_vSignalCurrentMemoryChannel(HMU_fn_ucGetLevelNormalMemoryBlock());
}

/* 0x197280 */
void GAM_fn_vSetEngineInFixMode(void)
{
    GAM_g_ulEngineLoadingMode = GAM_C_ulLoadingFix;
    HMU_fn_vSetMemoriesInFixMode();
    GLI_vSignalCurrentMemoryChannel(HMU_fn_ucGetFixNormalMemoryBlock());
}

/* Passe dans le mode demandé s'il diffère du mode courant (code recopié en ligne dans l'original)
 * EN: Switches to the requested mode if it differs from the current mode (code copied inline in the original) */
static void GAM_fn_vChangeLoadingMode(ubiU32 ulMode)
{
    if (GAM_g_ulEngineLoadingMode == ulMode)
        return;
    switch (ulMode) {
    case GAM_C_ulLoadingFix:
        GAM_fn_vSetEngineInFixMode();
        break;
    case GAM_C_ulLoadingLevel:
        GAM_fn_vSetEngineInLevelMode();
        break;
    case GAM_C_ulLoadingTransition:
        GAM_fn_vSetEngineInTransitionMode();
        break;
    default:
        break;
    }
}

/* 0x196f40 : revient au mode de chargement empilé | EN: returns to the stacked loading mode */
void GAM_fn_vPopAllocMode(void)
{
    ubiU32 ulIndex = GAM_g_ulAllocModeStackIndex - 1;

    GAM_g_ulAllocModeStackIndex = ulIndex;
    GAM_fn_vChangeLoadingMode(GAM_g_a_ulAllocModeStack[ulIndex] & 0xffff);
}

/* 0x197050 : empile le mode courant et passe dans le mode demandé
 * EN: pushes the current mode and switches to the requested mode */
void GAM_fn_vPushAllocMode(ubiU32 eMode)
{
    ubiU32 ulIndex = GAM_g_ulAllocModeStackIndex;

    GAM_g_ulAllocModeStackIndex = ulIndex + 1;
    GAM_g_a_ulAllocModeStack[ulIndex] = GAM_g_ulEngineLoadingMode;
    GAM_fn_vChangeLoadingMode(eMode & 0xffff);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU32 GAM_g_a_ulAllocModeStack[19];   /* données+0x24b650 */
ubiU8 GAM_g_bTransitionMemoryAvailable;   /* données+0x2558e5 */
ubiU32 GAM_g_ulAllocModeStackIndex;   /* données+0x24b648 */
ubiU32 GAM_g_ulEngineLoadingMode;   /* données+0x4560 */
ubiU16 GAM_g_uwLoadingLevelFlags;   /* données+0x24b69c */
#endif /* R3_NATIVE */
