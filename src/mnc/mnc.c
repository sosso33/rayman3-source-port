/*
 * mnc.c — module MNC : chargement d'une zone binaire (.lvl) d'un bloc, relogement de ses pointeurs (.ptr),
 * déchargement (restauration des pointeurs écrits dans les autres zones).
 * Globales : src/mnc/globals.tsv.
 */
#include "mnc.h"

extern MNC_tdstAreaPointers MNC_g_a_stAreaPointers[];
extern char *MNC_g_a_pvAreaEnd[];
extern char *MNC_g_a_pvAreaBegin[];
extern ubiU32 MNC_g_ulLastChecksum;
/* Répertoire du CD (supposé) : l'adresse est enregistrée sous ce nom par src/ai_fn1 (un seul nom par adresse) */
extern char GAM_g_szRootDirectory[];   /* répertoire racine du jeu ou du CD (chaîne ; supposé) */
#define MNC_C_lOpenMode 0x8002              /* mode de _open : binaire, lecture et écriture */
#define MNC_C_ulInsertCdStyle 0x40035       /* style de la boîte « insérer le CD » */
#define MNC_C_iMessageBoxCancel 2           /* réponse qui quitte le jeu */

/* 0x15e870 — allocateur par défaut : bloc normal de HMU */
void *MNC_fn_pvDefaultAllocator(ubiU32 ulSize)
{
    return HMU_fn_p_vMalloc(ulSize, 0);
}

/* 0x15e810 */
void MNC_fn_vDefaultDeallocator(void *p_vBlock)
{
    HMU_fn_vFree(&p_vBlock, 0);
}

/* Zone désignée par une entrée du .ptr : les zones de transition 2 et 3 suivent le bloc de transition courant */
static ubiU32 MNC_fn_ulResolveArea(ubiU32 ulArea)
{
    if (ulArea == MNC_C_ulTransition1Area || ulArea == MNC_C_ulTransition2Area)
        ulArea = ulArea + 2 - (ubiU32)fn_lGetTransitionBloc();
    return ulArea;
}

/* 0x15d9d0 — décharge une zone : restaure les pointeurs qu'elle avait écrits ailleurs (seulement ceux qui
 * désignent encore la zone, quand le niveau a une mémoire de transition), puis libère la zone et sa table */
void MNC_fn_vUnLoadAreaWithDeallocator(ubiU32 ulArea, MNC_tdfnDeallocator p_fnDeallocator)
{
    MNC_tdstAreaPointers *p_stArea = &MNC_g_a_stAreaPointers[ulArea];
    MNC_tdstPatchedPointer *p_stPointer = p_stArea->d_stPointers;
    ubiU32 ulNumber = p_stArea->ulNumberOfPointers;
    ubiU32 i;
    ubiU32 ulValue;

    if (ulArea == MNC_C_ulArea4 || ulArea == MNC_C_ulFixArea || !fn_bLevelHasTransitionMemory()) {
        for (i = 0; i < ulNumber; i++, p_stPointer++)
            *p_stPointer->p_ulAddress = p_stPointer->ulOldValue;
    } else {
        for (i = 0; i < ulNumber; i++, p_stPointer++) {
            ulValue = *p_stPointer->p_ulAddress;
            if (ulValue >= (ubiU32)MNC_g_a_pvAreaBegin[ulArea] && ulValue <= (ubiU32)MNC_g_a_pvAreaEnd[ulArea])
                *p_stPointer->p_ulAddress = p_stPointer->ulOldValue;
        }
    }
    p_fnDeallocator(MNC_g_a_pvAreaBegin[ulArea]);
    if (p_stArea->d_stPointers != NULL)
        p_fnDeallocator(p_stArea->d_stPointers);
    MNC_g_a_pvAreaBegin[ulArea] = NULL;
    p_stArea->d_stPointers = NULL;
}

/* 0x15d8e0 — décharge une zone avec le désallocateur par défaut. Malgré son nom, ne rend rien (r3 : reste du
 * dernier appel). */
void MNC_fn_pcUnLoadArea(ubiU32 ulArea)
{
    HMU_fn_vSetMemoriesInBinaryMode();
    MNC_fn_vUnLoadAreaWithDeallocator(ulArea, MNC_fn_vDefaultDeallocator);
}

/* Ouvre szFile, sinon le même nom dans le répertoire du CD, en insistant tant que le fichier manque :
 * bAskForCd : boîte « insérer le CD » (Annuler quitte le jeu), sinon nouveau contrôle du CD */
static ubiS32 MNC_fn_hOpenAreaFile(char *szFile, ACP_tdxBool bAskForCd)
{
    char szName[256];
    ubiS32 hFile;

    hFile = _open(szFile, MNC_C_lOpenMode);
    if (hFile == -1) {
        strcpy(szName, szFile);
        sprintf(szFile, "%s\\%s", GAM_g_szRootDirectory, szName);
        hFile = _open(szFile, MNC_C_lOpenMode);
        while (hFile == -1) {
            if (bAskForCd) {
                if (Erm_fn_iMessageBox("Please insert the CD", "Please insert the CD", MNC_C_ulInsertCdStyle)
                    == MNC_C_iMessageBoxCancel)
                    exit(-1);
            } else {
                fn_TestTheCDLabel();
            }
            hFile = _open(szFile, MNC_C_lOpenMode);
        }
    }
    return hFile;
}

/* 0x15dbb0 — charge la zone ulArea depuis « szName.lvl » (premier mot : nombre de pointeurs écrits ailleurs),
 * calcule sa somme de contrôle, puis reloge ses pointeurs d'après « szName.ptr ». Rend le début de la zone. */
char *MNC_fn_pcLoadAreaWithAllocator(char *szName, ubiU32 ulArea, MNC_tdfnAllocator p_fnAllocator)
{
    char szFile[256];
    ubiU32 ulNbExternal;
    void *p_vPtrFile;
    ubiS32 hFile;
    ubiS32 lSize;
    ubiU32 ulSum;
    ubiU32 i;
    ubiU32 *p_ulWord;
    ubiU8 *p_ucByte;
    char *p_cArea;
    MNC_tdstPtrInternal *p_stInternal;
    MNC_tdstPtrExternal *p_stExternal;
    MNC_tdstPatchedPointer *p_stPatched;
    ubiU32 ulNbInternal;
    ubiU32 *p_ulPointer;

    GAM_fn_vEnterTransitionCriticalSection();
    fn_TestTheCDLabel();
    MNC_g_a_pvAreaEnd[ulArea] = NULL;
    strcpy(szFile, szName);
    strcat(szFile, ".lvl");
    hFile = MNC_fn_hOpenAreaFile(szFile, 0);
    GAM_fn_vLeaveTransitionCriticalSection();
    if (__msl_filelength(hFile) <= 4) {
        _close(hFile);
        return NULL;
    }
    if ((ubiU32)_read(hFile, &ulNbExternal, 4) != 4)
        return NULL;
    lSize = __msl_filelength(hFile) - 4;
    HMU_fn_vSetMemoriesInBinaryMode();
    p_cArea = p_fnAllocator((ubiU32)lSize);
    MNC_g_a_pvAreaBegin[ulArea] = p_cArea;
    MNC_g_a_pvAreaEnd[ulArea] = p_cArea + lSize;
    if (ulNbExternal == 0)
        MNC_g_a_stAreaPointers[ulArea].d_stPointers = NULL;
    else
        MNC_g_a_stAreaPointers[ulArea].d_stPointers = p_fnAllocator(ulNbExternal * sizeof(MNC_tdstPatchedPointer));
    MNC_g_a_stAreaPointers[ulArea].ulNumberOfPointers = ulNbExternal;
    if (lSize != _read(hFile, MNC_g_a_pvAreaBegin[ulArea], (ubiU32)lSize))
        return NULL;
    _close(hFile);

    /* somme de contrôle : mots, puis octets restants */
    ulSum = 0;
    p_ulWord = (ubiU32 *)MNC_g_a_pvAreaBegin[ulArea];
    for (i = 0; i < (ubiU32)lSize >> 2; i++)
        ulSum += *p_ulWord++;
    p_ucByte = (ubiU8 *)p_ulWord;
    for (i = 0; i < ((ubiU32)lSize & 3); i++)
        ulSum += *p_ucByte++;
    MNC_g_ulLastChecksum = ulSum;

    strcpy(szFile, szName);
    strcat(szFile, ".ptr");
    GAM_fn_vEnterTransitionCriticalSection();
    hFile = MNC_fn_hOpenAreaFile(szFile, 1);
    GAM_fn_vLeaveTransitionCriticalSection();
    lSize = __msl_filelength(hFile);
    p_vPtrFile = HMU_fn_p_vMalloc((ubiU32)lSize, 0);
    if (lSize != _read(hFile, p_vPtrFile, (ubiU32)lSize))
        return NULL;
    _close(hFile);

    /* pointeurs internes à la zone chargée : on y ajoute le début de la zone désignée.
     * 64 bits : relogement sur des mots de 32 bits du fichier ; le chargeur natif traduira les structures
     * (avertissements laissés exprès, voir docs/portage_natif.md) */
    p_stPatched = MNC_g_a_stAreaPointers[ulArea].d_stPointers;
    ulNbInternal = *(ubiU32 *)p_vPtrFile;
    p_stInternal = (MNC_tdstPtrInternal *)((ubiU32 *)p_vPtrFile + 1);
    p_stExternal = (MNC_tdstPtrExternal *)(p_stInternal + ulNbInternal);
    for (i = 0; i < ulNbInternal; i++, p_stInternal++) {
        p_cArea = MNC_g_a_pvAreaBegin[ulArea];
        p_ulPointer = (ubiU32 *)(p_cArea + p_stInternal->ulOffset);
        *p_ulPointer += (ubiU32)MNC_g_a_pvAreaBegin[MNC_fn_ulResolveArea(p_stInternal->ulTargetArea)];
    }
    /* pointeurs écrits dans les autres zones : ancienne valeur mise de côté pour le déchargement */
    for (i = 0; i < ulNbExternal; i++, p_stExternal++) {
        p_ulPointer = (ubiU32 *)(MNC_g_a_pvAreaBegin[MNC_fn_ulResolveArea(p_stExternal->ulArea)]
                                 + p_stExternal->ulOffset);
        p_stPatched->p_ulAddress = p_ulPointer;
        p_stPatched->ulOldValue = *p_ulPointer;
        p_stPatched++;
        *p_ulPointer = (ubiU32)(MNC_g_a_pvAreaBegin[MNC_fn_ulResolveArea(p_stExternal->ulTargetArea)]
                                + p_stExternal->ulTargetOffset);
    }
    HMU_fn_vFree(&p_vPtrFile, 0);
    return MNC_g_a_pvAreaBegin[ulArea];
}

/* 0x15d950 — charge une zone avec l'allocateur par défaut */
char *MNC_fn_pcLoadArea(char *szName, ubiU32 ulArea)
{
    HMU_fn_vSetMemoriesInBinaryMode();
    return MNC_fn_pcLoadAreaWithAllocator(szName, ulArea, MNC_fn_pvDefaultAllocator);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
char *MNC_g_a_pvAreaBegin[250];   /* données+0x1f0550 */
char *MNC_g_a_pvAreaEnd[250];   /* données+0x1ef998 */
MNC_tdstAreaPointers MNC_g_a_stAreaPointers[250];   /* données+0x1efd80 */
ubiU32 MNC_g_ulLastChecksum;   /* données+0x44d4 */
#endif /* R3_NATIVE */
