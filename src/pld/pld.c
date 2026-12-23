/*
 * pld.c — module PLD : déchargement d'un niveau, effacement de banques d'animations.
 * Globales : src/pld/globals.tsv.
 * EN: pld.c — PLD module: unloading a level, clearing animation banks.
 * Globals: src/pld/globals.tsv.
 */
#include "pld.h"

extern PLD_tdstLevelObjectList PLD_g_stLevelObjectList;
extern void *PLD_g_a_ulAnimBankSlotData[];   /* [13][100], parcouru à plat (index de banque non borné)
                                              * EN: [13][100], traversed flat (bank index not bounded) */
extern PLD_tdstAnimBank PLD_g_a_stAnimBank[];

#define PLD_C_ulLevelArea 1

/* 0x1609d0 : décharge la banque de sons du jeu, la mémoire et la zone du niveau, puis remet à zéro les objets
 * de la liste (couples de hiérarchie courants effacés)
 * EN: unloads the game's sound bank, the memory and the level area, then resets the objects of the list
 * (current hierarchy pairs cleared) */
void PLD_fn_vUnLoadLevel(void)
{
    ubiU32 i;

    SND_fn_bUnloadBank("GAME");
    HMU_fn_vDeleteLevelMemories();
    MNC_fn_pcUnLoadArea(PLD_C_ulLevelArea);
    for (i = 0; i < PLD_g_stLevelObjectList.ulNumber; i++) {
        PLD_g_stLevelObjectList.a_hObject[i]->h_3dData->p_stCurrentHieCouples = NULL;
        PLD_g_stLevelObjectList.a_hObject[i]->h_3dData->wCurrentHieNbCouples = 0;
    }
}

/* 0x1624b0 : vide lCount banques à partir de lFirst | EN: empties lCount banks starting from lFirst */
void PLD_fn_vClearAnimationsBanks(ubiS32 lFirst, ubiS32 lCount)
{
    ubiU32 ulBank = (ubiU32)lFirst;
    ubiU32 ulLeft = (ubiU32)lCount;
    ubiS32 l;

    if (lFirst >= (ubiS32)((ubiU32)lFirst + (ubiU32)lCount))
        return;
    do {
        for (l = 0; l < PLD_C_lNbBankSlots; l++) {
            PLD_g_a_stAnimBank[ulBank].a_stSlot[l].ulStackSize = 0;
            PLD_g_a_ulAnimBankSlotData[(ubiU32)l * PLD_C_lMaxAnimBanks + ulBank] = NULL;
        }
        ulBank++;
    } while (--ulLeft != 0);
}

/* ===================================================================================================== *
 * Persos du fixe, déchargements du fixe, des transitions et des familles du niveau
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Fix characters, unloading of the fix, of transitions and of level families
 * ===================================================================================================== */

extern tdstEngineStructure GAM_g_stEngineStructure;
extern HIE_tdstSuperObject *GAM_g_hDynamicWorld;
extern ubiU32 PLD_g_ulNbFixCharacters;
extern PLD_tdstFixCharacterPosition PLD_g_a_stFixCharacterPosition[];
extern void *PLD_g_p_vFixMemory;
extern void *GLI_g_a_p_stTextures[];
extern ubiU32 GLI_g_a_ulTextureChannel[];
extern void *PLD_g_a_p_stSavedTextures[];
extern ubiU32 PLD_g_a_ulSavedTextureChannel[];
extern char PLD_g_szActorSoundBank[];
extern PLD_tdstBinaryInfo PLD_g_stBinaryInfo;
extern PLD_tdfnAreaName PLD_g_a_fnAreaName[];
extern char PLD_g_szDataDirectory[];
extern char PLD_g_szFileName[];
extern ubiU8 PLD_g_bUseDataPaths;
extern char DPT_g_a_cDataPaths[];

#define PLD_C_ucFamilyPropertyLoaded 1      /* propriété de famille testée avant de décharger ses animations
                                               (supposé)
                                               EN: family property tested before unloading its animations
                                               (assumed) */
#define PLD_C_ucOptionalHasSoundBank 0x02   /* tdstStandardGame.ucOptional : le perso a sa banque de sons
                                               (supposé)
                                               EN: tdstStandardGame.ucOptional: the character has its sound bank
                                               (assumed) */
#define PLD_C_ulTextureTableSize 4096       /* GLI_g_a_p_stTextures et GLI_g_a_ulTextureChannel : 1024 mots
                                             * EN: GLI_g_a_p_stTextures and GLI_g_a_ulTextureChannel: 1024 words */
#define PLD_C_ulLoadingLevelMultiPlayer 2   /* masque de GAM_fn_vGetLoadingLevel : niveau multijoueur (supposé)
                                             * EN: mask of GAM_fn_vGetLoadingLevel: multiplayer level (assumed) */

/* 0x1606c0 — remet chaque perso du fixe à sa matrice initiale (matrice de l'objet et matrice globale)
 * EN: puts each fix character back to its initial matrix (object matrix and global matrix) */
void PLD_fn_vReinitPositionOfFixCharacters(void)
{
    PLD_tdstFixCharacterPosition *p_stEntry = PLD_g_a_stFixCharacterPosition;
    ubiU32 i;

    for (i = 0; i < PLD_g_ulNbFixCharacters; i++) {
        R3_MemMove(&M_hEngineObject(p_stEntry->hSuperObject)->h_3dData->stGLIObjectMatrix, &p_stEntry->stMatrix,
                   sizeof(MAT_tdstTransformation));
        R3_MemMove(p_stEntry->hSuperObject->hGlobalMatrix, &p_stEntry->stMatrix, sizeof(MAT_tdstTransformation));
        p_stEntry++;
    }
}

/* 0x160790 — décharge le fixe : zone de mémoire, ombres, banque de sons ; le niveau suivant devient courant
 * EN: unloads the fix: memory area, shadows, sound bank; the next level becomes current */
void PLD_fn_vUnLoadFix(void)
{
    MNC_fn_pcUnLoadArea(PLD_C_ulFixArea);
    SHW_fn_vDesInitShadow(GAM_g_stEngineStructure.swDisplayDevice);
    SND_fn_bUnloadBank("fixe");
    strcpy(GAM_g_stEngineStructure.szLevelName, GAM_g_stEngineStructure.szNextLevelName);
    if (PLD_g_p_vFixMemory != NULL)
        HMU_fn_vFree(&PLD_g_p_vFixMemory, 1);
}

/* 0x160830 — décharge la transition courante (mémoire, textures, banque de sons « transit1/2 », zone). Pendant
 * une transition, les tables de textures sont échangées avec la copie de la transition le temps du nettoyage.
 * EN: unloads the current transition (memory, textures, "transit1/2" sound bank, area). During a transition,
 * the texture tables are swapped with the transition's copy for the time of the cleanup. */
void PLD_fn_vUnLoadTransition(void)
{
    char szBank[9] = "transit ";
    void *a_p_stTextures[PLD_C_ulTextureTableSize / 4];
    ubiU32 a_ulChannel[PLD_C_ulTextureTableSize / 4];
    ubiS32 lBloc;
    ubiU32 ulArea;

    lBloc = fn_lGetTransitionBloc();
    if (fn_bDoTransition()) {
        R3_MemMove(a_p_stTextures, GLI_g_a_p_stTextures, PLD_C_ulTextureTableSize);
        R3_MemMove(a_ulChannel, GLI_g_a_ulTextureChannel, PLD_C_ulTextureTableSize);
        R3_MemMove(GLI_g_a_p_stTextures, PLD_g_a_p_stSavedTextures, PLD_C_ulTextureTableSize);
        R3_MemMove(GLI_g_a_ulTextureChannel, PLD_g_a_ulSavedTextureChannel, PLD_C_ulTextureTableSize);
    }
    if (fn_bDoTransition())
        lBloc = (lBloc == 1) + 1;           /* l'autre bloc | EN: the other block */
    ulArea = (lBloc == 2) ? PLD_C_ulTransition1Area : PLD_C_ulTransition2Area;
    if (lBloc == 2) {
        GLI_TEX_vKillMemoryChannel(HMU_fn_ucGetTransition1NormalMemoryBlock());
        HMU_fn_vDeleteTransition1Memories();
    } else {
        GLI_TEX_vKillMemoryChannel(HMU_fn_ucGetTransition2NormalMemoryBlock());
        HMU_fn_vDeleteTransition2Memories();
    }
    szBank[7] = (char)((ubiS8)lBloc + '0');
    SND_fn_bUnloadBank(szBank);
    MNC_fn_pcUnLoadArea(ulArea);
    if (fn_bDoTransition()) {
        R3_MemMove(GLI_g_a_p_stTextures, a_p_stTextures, PLD_C_ulTextureTableSize);
        R3_MemMove(GLI_g_a_ulTextureChannel, a_ulChannel, PLD_C_ulTextureTableSize);
    }
}

/* 0x160a80 — décharge les banques de sons des acteurs chargés du niveau, puis les banques d'animations des
 * familles chargées
 * EN: unloads the sound banks of the loaded actors of the level, then the animation banks of the loaded
 * families */
void PLD_fn_vUnLoadLevelFamilies(void)
{
    HIE_tdstSuperObject *hChild;
    tdstStandardGame *p_stStdGame;
    tdstFamilyList *hFamily;
    ubiU8 ucPersonalId;
    ubiU8 ucBank;

    for (hChild = GAM_g_hDynamicWorld->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
        if (hChild->ulTypeOfLinkedObject != 2)    /* perso | EN: character */
            continue;
        p_stStdGame = M_hStdGame(hChild);
        if (!(p_stStdGame->ucOptional & PLD_C_ucOptionalHasSoundBank))
            continue;
        ucPersonalId = fn_ucFindPersonalIdOfPersonalType(p_stStdGame->otObjectPersonalType);
        if (GAM_fn_bIsActorToLoad(ucPersonalId)) {
            sprintf(PLD_g_szActorSoundBank + 1, "%d", ucPersonalId);
            SND_fn_bUnloadBank(PLD_g_szActorSoundBank);
        }
    }
    for (hFamily = GAM_g_stEngineStructure.hFirstFamily; hFamily != NULL; hFamily = hFamily->hNextBrother) {
        if (!fn_bGetFamilyProperty(hFamily, PLD_C_ucFamilyPropertyLoaded))
            continue;
        ucBank = hFamily->ucStorageBank;
        /* première donnée parallèle de la banque (emplacement 0) | EN: first parallel data item of the bank (slot 0) */
        if (PLD_g_a_ulAnimBankSlotData[(PLD_C_lNbBankSlots - 1) * PLD_C_lMaxAnimBanks + ucBank] != 0) {
            PLD_fn_vClearAnimationsBanks(ucBank, 1);
            MNC_fn_pcUnLoadArea(ucBank + PLD_C_ulFirstFamilyArea);
        }
    }
}

/* 0x162630 — lit lCount banques d'animations à partir de lFirst dans le tampon *p_pcBuffer (avancé) : les
 * emplacements, puis un mot par emplacement occupé (données parallèles)
 * EN: reads lCount animation banks starting from lFirst into buffer *p_pcBuffer (advanced): the slots, then one
 * word per occupied slot (parallel data) */
void PLD_fn_vReadAnimationsBanks(char **p_pcBuffer, ubiS32 lFirst, ubiS32 lCount)
{
    PLD_tdstAnimBank *p_stBank = &PLD_g_a_stAnimBank[lFirst];
    ubiS32 lSize;
    ubiS32 lBank;
    ubiS32 lSlot;

    if (p_stBank != NULL)
        PLD_fn_vCopyBlock(p_stBank, *p_pcBuffer,
                          (ubiS32)PLD_g_stBinaryInfo.uwAnimBankSlotSize * (lCount * PLD_C_lNbBankSlots));
    lSize = (ubiS32)PLD_g_stBinaryInfo.uwAnimBankSlotSize * (lCount * PLD_C_lNbBankSlots);
    *p_pcBuffer += lSize;
    for (lBank = lFirst; lBank < lFirst + lCount; lBank++, p_stBank++) {
        for (lSlot = 0; lSlot < PLD_C_lNbBankSlots; lSlot++) {
            if (p_stBank->a_stSlot[lSlot].ulStackSize != 0) {
                /* les 13 tableaux parallèles sont rangés en ordre inverse des emplacements (pointeur de 32 bits
                 * du fichier : à traduire par le chargeur natif)
                 * EN: the 13 parallel arrays are stored in reverse order of the slots (32-bit pointer of the file:
                 * to be
                 * translated by the native loader) */
#ifndef R3_NATIVE
                PLD_g_a_ulAnimBankSlotData[(PLD_C_lNbBankSlots - 1 - lSlot) * PLD_C_lMaxAnimBanks + lBank] =
                    *(void **)*p_pcBuffer;
                *p_pcBuffer += 4;
#else
                PLD_g_a_ulAnimBankSlotData[(PLD_C_lNbBankSlots - 1 - lSlot) * PLD_C_lMaxAnimBanks + lBank] =
                    PLD_fn_pvReadPointer(p_pcBuffer);   /* avance de 4 | EN: advances by 4 */
#endif
            }
        }
    }
}

/* ===================================================================================================== *
 * Noms de fichiers du chargement (tampon commun PLD_g_szFileName)
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * File names of the loading (common buffer PLD_g_szFileName)
 * ===================================================================================================== */

/* 0x163fa0 — chemin complet du fichier de la zone eArea : « <données>BIN\<nom> » (« MP » ajouté au nom en
 * multijoueur)
 * EN: full path of the file of area eArea: "<data>BIN\<name>" ("MP" appended to the name in multiplayer) */
char *PLD_szLocationFromAreaId(ubiS32 eArea, char *szName)
{
    char szLocalName[256];
    char *szAreaName;

    szAreaName = PLD_g_a_fnAreaName[eArea](szName);
    if (GAM_fn_vGetLoadingLevel(PLD_C_ulLoadingLevelMultiPlayer))
        strcat(szAreaName, "MP");
    strcpy(szLocalName, szAreaName);
    sprintf(PLD_g_szDataDirectory, "%s%s", PLD_g_bUseDataPaths ? DPT_g_a_cDataPaths : "GAMEDATA", "BIN");
    sprintf(PLD_g_szFileName, "%s\\%s", PLD_g_szDataDirectory, szLocalName);
    return PLD_g_szFileName;
}

/* 0x1640c0 */
char *PLD_szLanguageName(char *szName)
{
    sprintf(PLD_g_szFileName, "Texts/%s", szName);
    return PLD_g_szFileName;
}

/* 0x164130 */
char *PLD_szKeyFramesName(char *szName)
{
    sprintf(PLD_g_szFileName, "%sKf", szName, szName);
    return PLD_g_szFileName;
}

/* 0x1641b0 */
char *PLD_szLvlKeyFramesName(char *szName)
{
    sprintf(PLD_g_szFileName, "%s/%sKf", szName, szName);
    return PLD_g_szFileName;
}

/* 0x164230 */
char *PLD_szFixKeyFramesName(char *szName)
{
    (void)szName;
    return strcpy(PLD_g_szFileName, "FixKf");
}

/* 0x164290 */
char *PLD_szAnimationName(char *szName)
{
    sprintf(PLD_g_szFileName, "%s", szName);
    return PLD_g_szFileName;
}

/* 0x164300 */
char *PLD_szVertexBufferName(char *szName)
{
    sprintf(PLD_g_szFileName, "%s\\%s_vb", szName, szName);
    return PLD_g_szFileName;
}

/* 0x164380 */
char *PLD_szTransitionName(char *szName)
{
    sprintf(PLD_g_szFileName, "%s\\transit", szName);
    return PLD_g_szFileName;
}

/* 0x1643f0 */
char *PLD_szLevelName(char *szName)
{
    sprintf(PLD_g_szFileName, "%s\\%s", szName, szName);
    return PLD_g_szFileName;
}

/* 0x164460 */
char *PLD_szFixName(char *szName)
{
    (void)szName;
    return strcpy(PLD_g_szFileName, "fix");
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
extern char r3n_PLD_szFixKeyFramesName[] __asm__(R3_ASM_NAME("PLD_szFixKeyFramesName"));
extern char r3n_PLD_szFixName[] __asm__(R3_ASM_NAME("PLD_szFixName"));
extern char r3n_PLD_szKeyFramesName[] __asm__(R3_ASM_NAME("PLD_szKeyFramesName"));
extern char r3n_PLD_szLevelName[] __asm__(R3_ASM_NAME("PLD_szLevelName"));
extern char r3n_PLD_szLvlKeyFramesName[] __asm__(R3_ASM_NAME("PLD_szLvlKeyFramesName"));
extern char r3n_PLD_szTransitionName[] __asm__(R3_ASM_NAME("PLD_szTransitionName"));
extern char r3n_PLD_szVertexBufferName[] __asm__(R3_ASM_NAME("PLD_szVertexBufferName"));
void *GLI_g_a_p_stTextures[1024];   /* données+0x1dfb38 */
ubiU32 GLI_g_a_ulTextureChannel[1024];   /* données+0x1deb38 */
PLD_tdfnAreaName PLD_g_a_fnAreaName[14] = {(void *)r3n_PLD_szFixName, (void *)r3n_PLD_szLevelName, (void *)r3n_PLD_szTransitionName, (void *)r3n_PLD_szTransitionName, (void *)r3n_PLD_szVertexBufferName, (void *)r3n_PLD_szFixKeyFramesName, (void *)r3n_PLD_szLvlKeyFramesName, (void *)r3n_PLD_szKeyFramesName, (void *)r3n_PLD_szKeyFramesName, (void *)r3n_PLD_szKeyFramesName, (void *)r3n_PLD_szKeyFramesName, (void *)r3n_PLD_szKeyFramesName, (void *)r3n_PLD_szKeyFramesName, (void *)r3n_PLD_szKeyFramesName};   /* données+0x117f8 */
void *PLD_g_a_p_stSavedTextures[1024];   /* données+0x1f76d8 */
PLD_tdstAnimBank PLD_g_a_stAnimBank[100];   /* données+0x210808 */
PLD_tdstFixCharacterPosition PLD_g_a_stFixCharacterPosition[32];   /* données+0x1f5a70 */
void *PLD_g_a_ulAnimBankSlotData[1300];   /* données+0x20f3b8 */
ubiU32 PLD_g_a_ulSavedTextureChannel[1024];   /* données+0x1f66d8 */
ubiU8 PLD_g_bUseDataPaths;   /* données+0x1f87f0 */
void *PLD_g_p_vFixMemory;   /* données+0x1f66bc */
PLD_tdstBinaryInfo PLD_g_stBinaryInfo = {{0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 128, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 44, 0, 0, 0, 0, 0, 0, 0, 164, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 24, 0, 0, 0, 0, 0, 0, 1, 180, 0, 0, 0, 0, 0, 0, 1, 144, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 20, 0, 0, 0, 0, 0, 0, 0, 100, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 1, 32, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 40, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 52, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 38, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 60, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 20, 0, 0, 0, 0, 0, 0, 0, 24, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 92, 0, 0, 0, 0, 0, 0, 0, 76, 0, 0, 0, 0, 0, 0, 0, 76, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 56, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 112, 0, 0, 0, 0, 0, 0, 0, 44, 0, 0, 0, 0, 0, 0, 0, 36, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 1, 136, 0, 0, 0, 0, 0, 0, 0, 204, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 72, 0, 0, 0, 0, 0, 0, 0, 24, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 24, 0, 0, 0, 0, 0, 0, 0, 6, 0, 0, 0, 0, 0, 0, 0, 6, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 36, 0, 0, 0, 0, 0, 0, 0, 32, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 80, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0}, 0xcu, {0, 0, 0, 0, 0, 0, 0, 36, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 36, 0, 0, 0, 0, 0, 0, 0, 6, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 100, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 1, 76, 0, 0, 0, 0, 0, 0, 1, 212, 0, 0, 0, 0, 0, 0, 3, 40, 0, 0, 0, 0, 0, 0, 1, 76, 0, 0, 0, 0, 0, 0, 0, 136, 0, 0, 0, 0, 0, 0, 1, 84, 0, 0, 0, 0, 0, 0, 1, 108, 0, 0, 0, 0, 0, 0, 0, 40, 0, 0, 0, 0, 0, 0, 0, 28, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 124, 0, 0, 0, 0, 0, 0, 0, 28, 0, 0, 0, 0, 0, 0, 0, 28, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 6, 0, 0, 0, 0, 0, 0}, 0x100u, {0}, 0x1adcu, {0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 1, 36, 0, 0, 0, 0, 0, 0, 0, 32, 0, 0, 0, 0, 0, 0}, 0x1u, {0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 20, 0, 0, 0, 0, 0, 0, 0, 24, 0, 0, 0, 0, 0, 0, 1, 16, 0, 0, 0, 0, 0, 0, 0, 28, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 32, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 24, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 104, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 96, 0, 0, 0, 0, 0, 0, 0, 20, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 124, 0, 0, 0, 0, 0, 0, 2, 88, 0, 0, 0, 0, 0, 0, 0, 20, 0, 0, 0, 0, 0, 0, 0, 224, 0, 0, 0, 0, 0, 0, 0, 36, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 80, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 24, 0, 0, 0, 0, 0, 0, 0, 44, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 28, 0, 0, 0, 0, 0, 0, 0, 24, 0, 0, 0, 0, 0, 0, 0, 24, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 64, 0, 0, 0, 0, 0, 0, 0, 24, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 20, 0, 0, 0, 0, 0, 0}, 0x14u, {0, 0, 0, 0, 0, 0, 0, 60, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 14, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 14, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0}, 0x1cu, {0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 20, 0, 0, 0, 0, 0, 0}, 0x24u, {0, 0, 0, 0, 0, 0, 0, 20, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0}, 0x14u, {0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 40, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 220, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0}, 0xcu, {0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0}, 0xcu, {0, 0, 0, 0, 0, 0, 0, 20, 0, 0, 0, 0, 0, 0}, 0xcu, {0, 0, 0, 0, 0, 0, 0, 20, 0, 0, 0, 0, 0, 0, 0, 6, 0, 0, 0, 0, 0, 0}, 0xdcu, {0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0}, 0x8u, {0, 0, 0, 0, 0, 0, 0, 24, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 72, 0, 0, 0, 0, 0, 0, 0, 42, 0, 0, 0, 0, 0, 0, 0, 64, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0}, 0x54u, {0, 0, 0, 0, 0, 0, 0, 14, 0, 0, 0, 0, 0, 0, 0, 6, 0, 0, 0, 0, 0, 0}, 0x12b2u, {0}, 0x18u, {0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 112, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 52, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 40, 0, 0, 0, 0, 0, 0}, 0x4u};   /* données+0x10fa0 */
PLD_tdstLevelObjectList PLD_g_stLevelObjectList;   /* données+0x24efb8 */
char PLD_g_szActorSoundBank[8] = {73, 0, 0, 0, 0, 0, 0, 0};   /* données+0x11734 */
char PLD_g_szDataDirectory[256];   /* données+0x1f86f0 */
char PLD_g_szFileName[256];   /* données+0x1f87f8 */
ubiU32 PLD_g_ulNbFixCharacters;   /* données+0x1f5a6c */
#endif /* R3_NATIVE */
