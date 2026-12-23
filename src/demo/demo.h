/*
 * demo.h — module DEMO (enregistrement et lecture des démos).
 * Dispositions d'après les accès du code.
 * EN: demo.h — DEMO module (demo recording and playback).
 * Layouts from the code's accesses.
 */
#ifndef R3_DEMO_H
#define R3_DEMO_H

#include "../platform/r3_base.h"
#include "../gam/gam.h"

/* Transformation compressée d'une démo (42 octets) : type, puis matrice (4 colonnes) et échelle en demi-flottants
 * (signe, exposant sur 5 bits biaisé de 15, mantisse sur 10 bits) ; lue dans l'ordre des octets de l'hôte
 * EN: Compressed transformation of a demo (42 bytes): type, then matrix (4 columns) and scale as half floats
 * (sign, 5-bit exponent biased by 15, 10-bit mantissa); read in host byte order */
typedef struct tdstDemoCompressedTransform {
    ubiU16 uwType;                            /* +0x00 type de MAT_tdstTransformation
                                               * EN: +0x00 type of MAT_tdstTransformation */
    ubiS16 a4_a4_wMatrix[4][4];               /* +0x02 colonnes 0 à 3 (X, Y, Z, W)
                                               * EN: +0x02 columns 0 to 3 (X, Y, Z, W) */
    ubiS16 a4_wScale[4];                      /* +0x22 */
} tdstDemoCompressedTransform;
_Static_assert(sizeof(tdstDemoCompressedTransform) == 42, "tdstDemoCompressedTransform");

/* Persos de la démo : liste simple, le rang d'un perso est sa position
 * EN: Demo characters: singly linked list, the rank of a character is its position */
typedef struct DEMO_tdstSONode {
    struct DEMO_tdstSONode *p_stNext;         /* +0x00 */
    HIE_tdstSuperObject *hSO;                 /* +0x04 */
    ubiU32 ulUnknown08;
    MTH3D_tdstVector stPosition;              /* +0x0c dernière position lue | EN: +0x0c last position read */
    tdstDemoCompressedTransform stTransform;  /* +0x18 dernière transformation lue
                                               * EN: +0x18 last transformation read */
    ubiS16 wState;                            /* +0x42 dernier état lu (rang ; 32767 : état courant ; négatif :
                                                 état intermédiaire)
                                                 EN: +0x42 last state read (rank; 32767: current state; negative:
                                                 intermediate state) */
    ubiU16 uwFrame;                           /* +0x44 dernière image lue | EN: +0x44 last frame read */
    ubiU8 ucUnknown46;
    ubiU8 ucTransparency;                     /* +0x47 dernière transparence lue (255 : opaque)
                                               * EN: +0x47 last transparency read (255: opaque) */
} DEMO_tdstSONode;
R3_CHECK_OFFSET(DEMO_tdstSONode, stTransform, 0x18);
R3_CHECK_OFFSET(DEMO_tdstSONode, wState, 0x42);
R3_CHECK_OFFSET(DEMO_tdstSONode, ucTransparency, 0x47);

typedef struct DEMO_tdstSOList {
    DEMO_tdstSONode *p_stFirst;               /* +0x00 */
    DEMO_tdstSONode *p_stLast;                /* +0x04 dernier maillon (relevé dans les niveaux ; non lu)
                                               * EN: +0x04 last link (found in the levels; not read) */
    ubiU32 ulNbNodes;                         /* +0x08 nombre de maillons (idem) | EN: +0x08 number of links (same) */
} DEMO_tdstSOList;
R3_CHECK_OFFSET(DEMO_tdstSOList, ulNbNodes, 0x08);

void DEMO_fn_vDesInitGame(void);
tdstState *DEMO_fn_hGetSOStateFromIndex(HIE_tdstSuperObject *hSO, ubiS32 lIndex);
void DEMO_fn_vSetTestInputDuringDemo(ubiS32 lTest);
void DEMO_fn_vLoadDemoIfNeeded(void);
void DEMO_fn_vCloseFirstInit(void);
void DEMO_fn_vAllocateMemory(void);

void DEMO_fn_vReadAndChangeActivationDesactivation(HIE_tdstSuperObject *hSO);
void fn_vDecompressTransform(MAT_tdstTransformation *p_stT, tdstDemoCompressedTransform *p_stCT);
void fn_vDemoReadCompressedTransform(tdstDemoCompressedTransform *p_stCT);
ubiU32 DEMO_fn_bUpdateDynamicHierarchy(void);
void DEMO_fn_vGetACompleteCharacterPosition(HIE_tdstSuperObject *hSO);

/* Fonctions du module pas encore recompilées | EN: Functions of the module not yet rewritten */
void DEMO_fn_vLoadFromFile(char *p_szFileName);

/* Fonctions d'autres modules pas encore recompilées | EN: Functions of other modules not yet rewritten */
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucBlock);

#endif
