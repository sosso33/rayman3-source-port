/*
 * demo.h — module DEMO (enregistrement et lecture des démos).
 * Dispositions d'après les accès du code.
 */
#ifndef R3_DEMO_H
#define R3_DEMO_H

#include "../platform/r3_base.h"
#include "../gam/gam.h"

/* Vues partielles des états et familles d'acteurs (à déplacer dans src/pla) */
typedef struct DEMO_tdstState_ {
    struct DEMO_tdstState_ *hNextState;       /* +0x00 état suivant de la famille */
} DEMO_tdstState_;

typedef struct DEMO_tdstFamily_ {
    ubiU8 aHeader[0x10];
    DEMO_tdstState_ *hFirstState;             /* +0x10 liste ancrée des états : premier, */
    DEMO_tdstState_ *hLastState;              /* +0x14 dernier, */
    ubiS32 lNumberOfStates;                   /* +0x18 nombre */
} DEMO_tdstFamily_;
R3_CHECK_OFFSET(DEMO_tdstFamily_, lNumberOfStates, 0x18);

typedef struct DEMO_tdst3dData_ {
    ubiU8 aUnknown00[0x14];
    DEMO_tdstFamily_ *h_Family;               /* +0x14 */
} DEMO_tdst3dData_;
R3_CHECK_OFFSET(DEMO_tdst3dData_, h_Family, 0x14);

void DEMO_fn_vDesInitGame(void);
DEMO_tdstState_ *DEMO_fn_hGetSOStateFromIndex(HIE_tdstSuperObject *hSO, ubiS32 lIndex);
void DEMO_fn_vSetTestInputDuringDemo(ubiS32 lTest);
void DEMO_fn_vLoadDemoIfNeeded(void);
void DEMO_fn_vCloseFirstInit(void);
void DEMO_fn_vAllocateMemory(void);

/* Fonctions du module pas encore recompilées */
void DEMO_fn_vLoadFromFile(char *p_szFileName);

/* Fonctions d'autres modules pas encore recompilées */
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucBlock);

#endif
