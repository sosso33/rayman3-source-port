/*
 * demo.c — module DEMO : état du lecteur de démos, recherche d'un état d'acteur par son rang.
 * Globales : src/demo/globals.tsv.
 */
#include "demo.h"

extern char DEMO_g_szDemoFileName[];
extern ubiU8 DEMO_g_ucDemoBufferState;
extern ubiS32 DEMO_g_lTestInputDuringDemo;
extern ubiU16 DEMO_g_uwLoadDemoRequested;
extern ubiU16 DEMO_g_uwFirstInitDone;
extern ubiS32 DEMO_g_lGameInitialized;
extern void *DEMO_g_p_vDemoBuffer;

#define DEMO_C_ulDemoBufferSize 0x1f4000
#define DEMO_C_ucMemoryBlockDemo 1      /* bloc mémoire de HMU (supposé) */

/* 0x198270 */
void DEMO_fn_vDesInitGame(void)
{
    DEMO_g_lGameInitialized = 0;
}

/* 0x19b2c0 : état de rang lIndex dans la famille de l'acteur (NULL hors de la liste ; rang <= 0 : premier) */
DEMO_tdstState_ *DEMO_fn_hGetSOStateFromIndex(HIE_tdstSuperObject *hSO, ubiS32 lIndex)
{
    tdstEngineObject *p_stEngine = (tdstEngineObject *)hSO->hLinkedObject;
    DEMO_tdstFamily_ *p_stFamily = ((DEMO_tdst3dData_ *)p_stEngine->h_3dData)->h_Family;
    DEMO_tdstState_ *hState;
    ubiS32 i;

    if (lIndex >= p_stFamily->lNumberOfStates)
        return NULL;
    hState = p_stFamily->hFirstState;
    for (i = 0; i < lIndex; i++)
        hState = hState->hNextState;
    return hState;
}

/* 0x19b410 */
void DEMO_fn_vSetTestInputDuringDemo(ubiS32 lTest)
{
    DEMO_g_lTestInputDuringDemo = lTest;
}

/* 0x19b460 */
void DEMO_fn_vLoadDemoIfNeeded(void)
{
    if (DEMO_g_uwLoadDemoRequested == 0)
        return;
    DEMO_fn_vLoadFromFile(DEMO_g_szDemoFileName);
    DEMO_g_uwLoadDemoRequested = 0;
}

/* 0x19b730 */
void DEMO_fn_vCloseFirstInit(void)
{
    DEMO_g_uwFirstInitDone = 0;
}

/* 0x19b830 */
void DEMO_fn_vAllocateMemory(void)
{
    DEMO_g_p_vDemoBuffer = HMU_fn_p_vMalloc(DEMO_C_ulDemoBufferSize, DEMO_C_ucMemoryBlockDemo);
    DEMO_g_ucDemoBufferState = 0;
}
