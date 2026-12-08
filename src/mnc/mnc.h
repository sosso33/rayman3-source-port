/*
 * mnc.h — module MNC : zones de mémoire chargées d'un bloc depuis les fichiers binaires (.lvl) et pointeurs
 * relogés d'après le fichier .ptr associé.
 */
#ifndef R3_MNC_H
#define R3_MNC_H

#include "../platform/r3_base.h"
#include "../platform/r3_port.h"

#define MNC_C_ulFixArea 0
#define MNC_C_ulTransition1Area 2           /* zones 2 et 3 : relogées d'après le bloc de transition courant */
#define MNC_C_ulTransition2Area 3
#define MNC_C_ulArea4 4                     /* zone toujours restaurée entièrement (rôle inconnu) */

/* Pointeur d'une autre zone écrit dans la zone : adresse et ancienne valeur, restaurée au déchargement */
typedef struct MNC_tdstPatchedPointer {
    ubiU32 *p_ulAddress;                      /* +0x00 */
    ubiU32 ulOldValue;                        /* +0x04 */
} MNC_tdstPatchedPointer;

typedef struct MNC_tdstAreaPointers {
    MNC_tdstPatchedPointer *d_stPointers;     /* +0x00 */
    ubiU32 ulNumberOfPointers;                /* +0x04 */
} MNC_tdstAreaPointers;

/* Entrées du fichier .ptr */
typedef struct MNC_tdstPtrInternal {          /* pointeur interne à la zone chargée */
    ubiU32 ulTargetArea;                      /* +0x00 zone désignée */
    ubiU32 ulOffset;                          /* +0x04 position du pointeur dans la zone chargée */
} MNC_tdstPtrInternal;

typedef struct MNC_tdstPtrExternal {          /* pointeur écrit dans une autre zone */
    ubiU32 ulOffset;                          /* +0x00 position du pointeur */
    ubiU32 ulArea;                            /* +0x04 zone qui le contient */
    ubiU32 ulTargetOffset;                    /* +0x08 valeur, relative à la zone désignée */
    ubiU32 ulTargetArea;                      /* +0x0c */
} MNC_tdstPtrExternal;

typedef void *(*MNC_tdfnAllocator)(ubiU32 ulSize);
typedef void (*MNC_tdfnDeallocator)(void *p_vBlock);

void *MNC_fn_pvDefaultAllocator(ubiU32 ulSize);
void MNC_fn_vDefaultDeallocator(void *p_vBlock);
void MNC_fn_vUnLoadAreaWithDeallocator(ubiU32 ulArea, MNC_tdfnDeallocator p_fnDeallocator);
void MNC_fn_pcUnLoadArea(ubiU32 ulArea);
char *MNC_fn_pcLoadAreaWithAllocator(char *szName, ubiU32 ulArea, MNC_tdfnAllocator p_fnAllocator);
char *MNC_fn_pcLoadArea(char *szName, ubiU32 ulArea);

/* --- fonctions d'autres modules --- */
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 bTemp);
void HMU_fn_vFree(void **p_p_vBlock, ubiU8 ucChannel);
void HMU_fn_vSetMemoriesInBinaryMode(void);
ubiU8 fn_bLevelHasTransitionMemory(void);
ubiS32 fn_lGetTransitionBloc(void);
void GAM_fn_vEnterTransitionCriticalSection(void);
void GAM_fn_vLeaveTransitionCriticalSection(void);
void fn_TestTheCDLabel(void);
ubiS32 Erm_fn_iMessageBox(char *szText, char *szTitle, ubiU32 ulStyle);

#endif
