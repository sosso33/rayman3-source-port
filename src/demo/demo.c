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
tdstState *DEMO_fn_hGetSOStateFromIndex(HIE_tdstSuperObject *hSO, ubiS32 lIndex)
{
    tdstEngineObject *p_stEngine = (tdstEngineObject *)hSO->hLinkedObject;
    tdstFamilyList *p_stFamily = p_stEngine->h_3dData->h_Family;
    tdstState *hState;
    ubiS32 i;

    if (lIndex >= p_stFamily->lNbStates)
        return NULL;
    hState = p_stFamily->hFirstState;
    for (i = 0; i < lIndex; i++)
        hState = hState->hNextBrother;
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

/* ===================================================================================================== *
 * Demande de démo, niveau de fin de démo, préparation de la lecture (lot jeu)
 * ===================================================================================================== */
#include "../platform/r3_port.h"

extern tdstEngineStructure GAM_g_stEngineStructure;
extern ubiU16 CAM_g_uwEngineMode;           /* mode des démos (nom donné par src/cam ; 2 : lecture) */
extern ubiS32 DEMO_g_lReadMode;
extern ubiU32 DEMO_g_ulReadPosition;
extern void *DEMO_g_p_vReadPointer;
extern ubiU32 DEMO_g_ulFrameCounter;
extern ubiU32 DEMO_g_ulStartTime;
extern char DEMO_g_szPlayDemo[];             /* "PLAY DEMO\n" (section de code) */

#define DEMO_C_uwModeRead 2
#define DEMO_C_ulMapNameSize 20

/* 0x19b4e0 */
void DEMO_fn_vAskToLoadDemo(char *szName)
{
    strcpy(DEMO_g_szDemoFileName, szName);
    DEMO_g_uwLoadDemoRequested = 1;
}

/* 0x19b380 — niveau à charger à la fin de la démo (20 caractères au plus ; la globale de cette adresse porte le
 * nom DEMO_g_ucDemoBufferState, à revoir) */
void DEMO_fn_vSetMapToLoadWhenDemoFinished(char *szName)
{
    char *szMap = (char *)&DEMO_g_ucDemoBufferState;

    strncpy(szMap, szName, DEMO_C_ulMapNameSize);
    szMap[DEMO_C_ulMapNameSize - 1] = '\0';
}

/* 0x19b770 — passe en lecture ; lMode nul : relecture depuis le début du tampon (position, horloge) */
void DEMO_fn_vPrepareForRead(ubiS32 lMode)
{
    CAM_g_uwEngineMode = DEMO_C_uwModeRead;
    if (lMode != 0) {
        DEMO_g_lReadMode = lMode;
        return;
    }
    DEMO_g_ulReadPosition = 0;
    DEMO_g_p_vReadPointer = DEMO_g_p_vDemoBuffer;
    OutputDebugStringA(DEMO_g_szPlayDemo);
    DEMO_g_ulFrameCounter = 0;
    DEMO_g_ulStartTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
}
