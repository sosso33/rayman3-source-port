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

/* ===================================================================================================== *
 * Persos du fixe, déchargements du fixe, des transitions et des familles du niveau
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
extern char PLD_g_szSoundBankFix[];          /* "fixe" (section de code) */
/* Chaînes de la section de code (passées telles quelles à la bibliothèque : même adresse que l'original) */
extern char PLD_g_szFmtDecimal[];            /* "%d" */
extern char PLD_g_szMultiPlayerSuffix[];     /* "MP" */
extern char PLD_g_szFmtConcat[];             /* "%s%s" */
extern char PLD_g_szGameData[];              /* "GAMEDATA" */
extern char PLD_g_szBinDirectory[];          /* "BIN" */
extern char PLD_g_szFmtPath[];               /* "%s\\%s" */
extern char PLD_g_szFmtLanguage[];           /* "Texts/%s" */
extern char PLD_g_szFmtKeyFrames[];          /* "%sKf" */
extern char PLD_g_szFmtLvlKeyFrames[];       /* "%s/%sKf" */
extern char PLD_g_szFixKeyFrames[];          /* "FixKf" */
extern char PLD_g_szFmtString[];             /* "%s" */
extern char PLD_g_szFmtVertexBuffer[];       /* "%s\\%s_vb" */
extern char PLD_g_szFmtTransition[];         /* "%s\\transit" */
extern char PLD_g_szFix[];                   /* "fix" */
extern PLD_tdstBinaryInfo PLD_g_stBinaryInfo;
extern PLD_tdfnAreaName PLD_g_a_fnAreaName[];
extern char PLD_g_szDataDirectory[];
extern char PLD_g_szFileName[];
extern ubiU8 PLD_g_bUseDataPaths;
extern char DPT_g_a_cDataPaths[];

#define PLD_C_ucFamilyPropertyLoaded 1      /* propriété de famille testée avant de décharger ses animations
                                               (supposé) */
#define PLD_C_ucOptionalHasSoundBank 0x02   /* tdstStandardGame.ucOptional : le perso a sa banque de sons
                                               (supposé) */
#define PLD_C_ulTextureTableSize 4096       /* GLI_g_a_p_stTextures et GLI_g_a_ulTextureChannel : 1024 mots */
#define PLD_C_ulLoadingLevelMultiPlayer 2   /* masque de GAM_fn_vGetLoadingLevel : niveau multijoueur (supposé) */

/* 0x1606c0 — remet chaque perso du fixe à sa matrice initiale (matrice de l'objet et matrice globale) */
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

/* 0x160790 — décharge le fixe : zone de mémoire, ombres, banque de sons ; le niveau suivant devient courant */
void PLD_fn_vUnLoadFix(void)
{
    MNC_fn_pcUnLoadArea(PLD_C_ulFixArea);
    SHW_fn_vDesInitShadow(GAM_g_stEngineStructure.swDisplayDevice);
    SND_fn_bUnloadBank(PLD_g_szSoundBankFix);
    strcpy(GAM_g_stEngineStructure.szLevelName, GAM_g_stEngineStructure.szNextLevelName);
    if (PLD_g_p_vFixMemory != NULL)
        HMU_fn_vFree(&PLD_g_p_vFixMemory, 1);
}

/* 0x160830 — décharge la transition courante (mémoire, textures, banque de sons « transit1/2 », zone). Pendant
 * une transition, les tables de textures sont échangées avec la copie de la transition le temps du nettoyage. */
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
        lBloc = (lBloc == 1) + 1;           /* l'autre bloc */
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
 * familles chargées */
void PLD_fn_vUnLoadLevelFamilies(void)
{
    HIE_tdstSuperObject *hChild;
    tdstStandardGame *p_stStdGame;
    tdstFamilyList *hFamily;
    ubiU8 ucPersonalId;
    ubiU8 ucBank;

    for (hChild = GAM_g_hDynamicWorld->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
        if (hChild->ulTypeOfLinkedObject != 2)    /* perso */
            continue;
        p_stStdGame = M_hStdGame(hChild);
        if (!(p_stStdGame->ucOptional & PLD_C_ucOptionalHasSoundBank))
            continue;
        ucPersonalId = fn_ucFindPersonalIdOfPersonalType(p_stStdGame->otObjectPersonalType);
        if (GAM_fn_bIsActorToLoad(ucPersonalId)) {
            sprintf(PLD_g_szActorSoundBank + 1, PLD_g_szFmtDecimal, ucPersonalId);
            SND_fn_bUnloadBank(PLD_g_szActorSoundBank);
        }
    }
    for (hFamily = GAM_g_stEngineStructure.hFirstFamily; hFamily != NULL; hFamily = hFamily->hNextBrother) {
        if (!fn_bGetFamilyProperty(hFamily, PLD_C_ucFamilyPropertyLoaded))
            continue;
        ucBank = hFamily->ucStorageBank;
        /* première donnée parallèle de la banque (emplacement 0) */
        if (PLD_g_a_ulAnimBankSlotData[(PLD_C_lNbBankSlots - 1) * PLD_C_lMaxAnimBanks + ucBank] != 0) {
            PLD_fn_vClearAnimationsBanks(ucBank, 1);
            MNC_fn_pcUnLoadArea(ucBank + PLD_C_ulFirstFamilyArea);
        }
    }
}

/* Copie à la façon de CodeWarrior : tailles 1, 2, 4 et 8 en une lecture, les autres par BlockMoveData */
static void PLD_fn_vCopyBlock(void *p_vDst, const void *p_vSrc, ubiS32 lSize)
{
    switch (lSize) {
    case 1: *(ubiU8 *)p_vDst = *(const ubiU8 *)p_vSrc; break;
    case 2: *(ubiU16 *)p_vDst = *(const ubiU16 *)p_vSrc; break;
    case 4: *(ubiU32 *)p_vDst = *(const ubiU32 *)p_vSrc; break;
    case 8:
        ((ubiU32 *)p_vDst)[0] = ((const ubiU32 *)p_vSrc)[0];
        ((ubiU32 *)p_vDst)[1] = ((const ubiU32 *)p_vSrc)[1];
        break;
    default: R3_MemMove(p_vDst, p_vSrc, (R3_size_t)lSize); break;
    }
}

/* 0x162630 — lit lCount banques d'animations à partir de lFirst dans le tampon *p_pcBuffer (avancé) : les
 * emplacements, puis un mot par emplacement occupé (données parallèles) */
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
            if (p_stBank->a_stSlot[lSlot].p_vData != NULL) {
                /* les 13 tableaux parallèles sont rangés en ordre inverse des emplacements */
                PLD_g_a_ulAnimBankSlotData[(PLD_C_lNbBankSlots - 1 - lSlot) * PLD_C_lMaxAnimBanks + lBank] =
                    *(ubiU32 *)*p_pcBuffer;
                *p_pcBuffer += 4;
            }
        }
    }
}

/* ===================================================================================================== *
 * Noms de fichiers du chargement (tampon commun PLD_g_szFileName)
 * ===================================================================================================== */

/* 0x163fa0 — chemin complet du fichier de la zone eArea : « <données>BIN\<nom> » (« MP » ajouté au nom en
 * multijoueur) */
char *PLD_szLocationFromAreaId(ubiS32 eArea, char *szName)
{
    char szLocalName[256];
    char *szAreaName;

    szAreaName = PLD_g_a_fnAreaName[eArea](szName);
    if (GAM_fn_vGetLoadingLevel(PLD_C_ulLoadingLevelMultiPlayer))
        strcat(szAreaName, PLD_g_szMultiPlayerSuffix);
    strcpy(szLocalName, szAreaName);
    sprintf(PLD_g_szDataDirectory, PLD_g_szFmtConcat, PLD_g_bUseDataPaths ? DPT_g_a_cDataPaths : PLD_g_szGameData, PLD_g_szBinDirectory);
    sprintf(PLD_g_szFileName, PLD_g_szFmtPath, PLD_g_szDataDirectory, szLocalName);
    return PLD_g_szFileName;
}

/* 0x1640c0 */
char *PLD_szLanguageName(char *szName)
{
    sprintf(PLD_g_szFileName, PLD_g_szFmtLanguage, szName);
    return PLD_g_szFileName;
}

/* 0x164130 */
char *PLD_szKeyFramesName(char *szName)
{
    sprintf(PLD_g_szFileName, PLD_g_szFmtKeyFrames, szName, szName);
    return PLD_g_szFileName;
}

/* 0x1641b0 */
char *PLD_szLvlKeyFramesName(char *szName)
{
    sprintf(PLD_g_szFileName, PLD_g_szFmtLvlKeyFrames, szName, szName);
    return PLD_g_szFileName;
}

/* 0x164230 */
char *PLD_szFixKeyFramesName(char *szName)
{
    (void)szName;
    return strcpy(PLD_g_szFileName, PLD_g_szFixKeyFrames);
}

/* 0x164290 */
char *PLD_szAnimationName(char *szName)
{
    sprintf(PLD_g_szFileName, PLD_g_szFmtString, szName);
    return PLD_g_szFileName;
}

/* 0x164300 */
char *PLD_szVertexBufferName(char *szName)
{
    sprintf(PLD_g_szFileName, PLD_g_szFmtVertexBuffer, szName, szName);
    return PLD_g_szFileName;
}

/* 0x164380 */
char *PLD_szTransitionName(char *szName)
{
    sprintf(PLD_g_szFileName, PLD_g_szFmtTransition, szName);
    return PLD_g_szFileName;
}

/* 0x1643f0 */
char *PLD_szLevelName(char *szName)
{
    sprintf(PLD_g_szFileName, PLD_g_szFmtPath, szName, szName);
    return PLD_g_szFileName;
}

/* 0x164460 */
char *PLD_szFixName(char *szName)
{
    (void)szName;
    return strcpy(PLD_g_szFileName, PLD_g_szFix);
}
