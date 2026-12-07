/*
 * pld.c — module PLD : déchargement d'un niveau, effacement de banques d'animations.
 * Globales : src/pld/globals.tsv.
 */
#include "pld.h"

extern char PLD_g_szSoundBankGame[];   /* "GAME" */
extern PLD_tdstLevelObjectList PLD_g_stLevelObjectList;
extern ubiU32 PLD_g_a_ulAnimBankSlotData[];   /* [13][100], parcouru à plat (index de banque non borné) */
extern PLD_tdstAnimBank PLD_g_a_stAnimBank[];

#define PLD_C_ulLevelArea 1

/* 0x1609d0 : décharge la banque de sons du jeu, la mémoire et la zone du niveau, puis remet à zéro les objets
 * de la liste */
void PLD_fn_vUnLoadLevel(void)
{
    ubiU32 i;

    SND_fn_bUnloadBank(PLD_g_szSoundBankGame);
    HMU_fn_vDeleteLevelMemories();
    MNC_fn_pcUnLoadArea(PLD_C_ulLevelArea);
    for (i = 0; i < PLD_g_stLevelObjectList.ulNumber; i++) {
        (*PLD_g_stLevelObjectList.a_hObject[i])->ulLevelData = 0;
        (*PLD_g_stLevelObjectList.a_hObject[i])->uwLevelState = 0;
    }
}

/* 0x1624b0 : vide lCount banques à partir de lFirst */
void PLD_fn_vClearAnimationsBanks(ubiS32 lFirst, ubiS32 lCount)
{
    ubiU32 ulBank = (ubiU32)lFirst;
    ubiU32 ulLeft = (ubiU32)lCount;
    ubiS32 l;

    if (lFirst >= (ubiS32)((ubiU32)lFirst + (ubiU32)lCount))
        return;
    do {
        for (l = 0; l < PLD_C_lNbBankSlots; l++) {
            PLD_g_a_stAnimBank[ulBank].a_stSlot[l].p_vData = NULL;
            PLD_g_a_ulAnimBankSlotData[(ubiU32)l * PLD_C_lMaxAnimBanks + ulBank] = 0;
        }
        ulBank++;
    } while (--ulLeft != 0);
}
