/*
 * demo.h — module DEMO (enregistrement et lecture des démos).
 * Dispositions d'après les accès du code.
 */
#ifndef R3_DEMO_H
#define R3_DEMO_H

#include "../platform/r3_base.h"
#include "../gam/gam.h"

void DEMO_fn_vDesInitGame(void);
tdstState *DEMO_fn_hGetSOStateFromIndex(HIE_tdstSuperObject *hSO, ubiS32 lIndex);
void DEMO_fn_vSetTestInputDuringDemo(ubiS32 lTest);
void DEMO_fn_vLoadDemoIfNeeded(void);
void DEMO_fn_vCloseFirstInit(void);
void DEMO_fn_vAllocateMemory(void);

/* Fonctions du module pas encore recompilées */
void DEMO_fn_vLoadFromFile(char *p_szFileName);

/* Fonctions d'autres modules pas encore recompilées */
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucBlock);

#endif
