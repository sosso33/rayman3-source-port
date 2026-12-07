/*
 * pld.h — module PLD (chargement et déchargement des niveaux, banques d'animations).
 * Dispositions d'après les accès du code.
 */
#ifndef R3_PLD_H
#define R3_PLD_H

#include "../platform/r3_base.h"

#define PLD_C_lMaxAnimBanks 100        /* supposé : taille des tableaux parallèles */
#define PLD_C_lNbBankSlots 13          /* emplacements par banque */

/* Emplacement d'une banque d'animations (20 octets, seul le champ +8 est lu ici) */
typedef struct PLD_tdstAnimSlot {
    ubiU8 aUnknown00[8];
    void *p_vData;                            /* +0x08 */
    ubiU8 aUnknown0c[8];
} PLD_tdstAnimSlot;

typedef struct PLD_tdstAnimBank {
    PLD_tdstAnimSlot a_stSlot[PLD_C_lNbBankSlots]; /* 13 × 20 = 260 octets */
} PLD_tdstAnimBank;
_Static_assert(sizeof(PLD_tdstAnimBank) == 260, "PLD_tdstAnimBank");

/* Objet du niveau remis à zéro au déchargement (vue partielle, rôle supposé) */
typedef struct PLD_tdstLevelObject {
    ubiU8 aUnknown00[0x7c];
    ubiU32 ulLevelData;                       /* +0x7c */
    ubiU16 uwLevelState;                      /* +0x80 */
} PLD_tdstLevelObject;
R3_CHECK_OFFSET(PLD_tdstLevelObject, uwLevelState, 0x80);

typedef struct PLD_tdstLevelObjectList {
    ubiU32 ulNumber;                          /* +0x00 */
    PLD_tdstLevelObject **a_hObject[];        /* +0x04 (taille : ulNumber) */
} PLD_tdstLevelObjectList;

void PLD_fn_vUnLoadLevel(void);
void PLD_fn_vClearAnimationsBanks(ubiS32 lFirst, ubiS32 lCount);

/* Fonctions d'autres modules pas encore recompilées */
ubiU8 SND_fn_bUnloadBank(const char *p_szBank);
void HMU_fn_vDeleteLevelMemories(void);
char *MNC_fn_pcUnLoadArea(ubiU32 ulArea);

#endif
