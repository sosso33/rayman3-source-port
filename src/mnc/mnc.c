/*
 * mnc.c — module MNC : chargement d'une zone binaire (.lvl) d'un bloc, relogement de ses pointeurs (.ptr),
 * déchargement (restauration des pointeurs écrits dans les autres zones).
 * Globales : src/mnc/globals.tsv.
 *
 * EN: mnc.c — MNC module: loading of a binary area (.lvl) in one block, relocation of its pointers (.ptr),
 * unloading (restoration of the pointers written into the other areas).
 * Globals: src/mnc/globals.tsv.
 */
#include "mnc.h"

extern MNC_tdstAreaPointers MNC_g_a_stAreaPointers[];
extern char *MNC_g_a_pvAreaEnd[];
extern char *MNC_g_a_pvAreaBegin[];
extern ubiU32 MNC_g_ulLastChecksum;
/* Répertoire du CD (supposé) : l'adresse est enregistrée sous ce nom par src/ai_fn1 (un seul nom par adresse)
 * EN: CD directory (assumed): the address is recorded under this name by src/ai_fn1 (a single name per address) */
extern char GAM_g_szRootDirectory[];   /* répertoire racine du jeu ou du CD (chaîne ; supposé)
                                        * EN: root directory of the game or CD (string; assumed) */
#define MNC_C_lOpenMode 0x8002              /* mode de _open : binaire, lecture et écriture
                                             * EN: _open mode: binary, read and write */
#define MNC_C_ulInsertCdStyle 0x40035       /* style de la boîte « insérer le CD »
                                             * EN: style of the "insert the CD" box */
#define MNC_C_iMessageBoxCancel 2           /* réponse qui quitte le jeu | EN: answer that quits the game */

/* 0x15e870 — allocateur par défaut : bloc normal de HMU | EN: default allocator: HMU normal block */
void *MNC_fn_pvDefaultAllocator(ubiU32 ulSize)
{
    return HMU_fn_p_vMalloc(ulSize, 0);
}

/* 0x15e810 */
void MNC_fn_vDefaultDeallocator(void *p_vBlock)
{
    HMU_fn_vFree(&p_vBlock, 0);
}

/* Zone désignée par une entrée du .ptr : les zones de transition 2 et 3 suivent le bloc de transition courant
 * EN: Area designated by a .ptr entry: transition areas 2 and 3 follow the current transition block */
static ubiU32 MNC_fn_ulResolveArea(ubiU32 ulArea)
{
    if (ulArea == MNC_C_ulTransition1Area || ulArea == MNC_C_ulTransition2Area)
        ulArea = ulArea + 2 - (ubiU32)fn_lGetTransitionBloc();
    return ulArea;
}

#ifndef R3_NATIVE
/* 0x15d9d0 — décharge une zone : restaure les pointeurs qu'elle avait écrits ailleurs (seulement ceux qui
 * désignent encore la zone, quand le niveau a une mémoire de transition), puis libère la zone et sa table
 * EN: unloads an area: restores the pointers it had written elsewhere (only those that
 * still point to the area, when the level has a transition memory), then frees the area and its table */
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

#endif /* !R3_NATIVE */

/* 0x15d8e0 — décharge une zone avec le désallocateur par défaut. Malgré son nom, ne rend rien (r3 : reste du
 * dernier appel).
 * EN: unloads an area with the default deallocator. Despite its name, returns nothing (r3: leftover of the
 * last call). */
void MNC_fn_pcUnLoadArea(ubiU32 ulArea)
{
    HMU_fn_vSetMemoriesInBinaryMode();
    MNC_fn_vUnLoadAreaWithDeallocator(ulArea, MNC_fn_vDefaultDeallocator);
}

#ifdef R3_NATIVE
void R3_vFatalMissingDataFile(const char *szGameFile);   /* port/win32_window.c */
#endif

/* Ouvre szFile, sinon le même nom dans le répertoire du CD, en insistant tant que le fichier manque :
 * bAskForCd : boîte « insérer le CD » (Annuler quitte le jeu), sinon nouveau contrôle du CD
 * EN: Opens szFile, otherwise the same name in the CD directory, insisting as long as the file is missing:
 * bAskForCd: "insert the CD" box (Cancel quits the game), otherwise new check of the CD */
static ubiS32 MNC_fn_hOpenAreaFile(char *szFile, ACP_tdxBool bAskForCd)
{
    char szName[256];
    ubiS32 hFile;

    hFile = _open(szFile, MNC_C_lOpenMode);
    if (hFile == -1) {
        strcpy(szName, szFile);
        sprintf(szFile, "%s\\%s", GAM_g_szRootDirectory, szName);
        hFile = _open(szFile, MNC_C_lOpenMode);
#ifdef R3_NATIVE
        /* portage : pas de CD à attendre (l'original boucle ici sans fin, en relisant Ubi.ini) ; message, puis fin
         * EN: port: no CD to wait for (the original loops here forever, rereading Ubi.ini); message, then end */
        if (hFile == -1)
            R3_vFatalMissingDataFile(szFile);
#endif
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

#ifndef R3_NATIVE
/* 0x15dbb0 — charge la zone ulArea depuis « szName.lvl » (premier mot : nombre de pointeurs écrits ailleurs),
 * calcule sa somme de contrôle, puis reloge ses pointeurs d'après « szName.ptr ». Rend le début de la zone.
 * EN: loads area ulArea from "szName.lvl" (first word: number of pointers written elsewhere),
 * computes its checksum, then relocates its pointers according to "szName.ptr". Returns the start of the
 * area. */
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

    /* somme de contrôle : mots, puis octets restants | EN: checksum: words, then remaining bytes */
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
     * (avertissements laissés exprès, voir docs/portage_natif.md)
     * EN: pointers internal to the loaded area: the start of the designated area is added to them.
     * 64-bit: relocation on 32-bit words of the file; the native loader will translate the structures
     * (warnings left on purpose, see docs/portage_natif.md) */
    p_stPatched = MNC_g_a_stAreaPointers[ulArea].d_stPointers;
    ulNbInternal = *(ubiU32 *)p_vPtrFile;
    p_stInternal = (MNC_tdstPtrInternal *)((ubiU32 *)p_vPtrFile + 1);
    p_stExternal = (MNC_tdstPtrExternal *)(p_stInternal + ulNbInternal);
    for (i = 0; i < ulNbInternal; i++, p_stInternal++) {
        p_cArea = MNC_g_a_pvAreaBegin[ulArea];
        p_ulPointer = (ubiU32 *)(p_cArea + p_stInternal->ulOffset);
        *p_ulPointer += (ubiU32)MNC_g_a_pvAreaBegin[MNC_fn_ulResolveArea(p_stInternal->ulTargetArea)];
    }
    /* pointeurs écrits dans les autres zones : ancienne valeur mise de côté pour le déchargement
     * EN: pointers written into the other areas: old value set aside for unloading */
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

#else /* R3_NATIVE */
/* ---------------------------------------------------------------------------------------------------------------- *
 * Natif : les zones sont traduites par le chargeur C (port/loader, colle port/glue/r3_zones.c) au lieu d'être
 * relogées en place. Le niveau et sa transition sont traduits ensemble (la transition est typée par les pointeurs
 * du niveau) : la demande de la zone de transition, qui vient la première (PLD_fn_vLoadLevel), charge aussi le
 * niveau dont PLD a donné le nom (MNC_fn_vSetLevelAreaName) ; la demande du niveau rend alors la zone déjà prête.
 * Les fichiers sont lus ici (mêmes ouvertures que l'original), le chargeur n'en garde qu'une copie.
 * ----------------------------------------------------------------------------------------------------------------
 *
 * EN:
 * ---------------------------------------------------------------------------------------------------------------- *
 * Native: the areas are translated by the C loader (port/loader, glue port/glue/r3_zones.c) instead of
 * being
 * relocated in place. The level and its transition are translated together (the transition is typed by the
 * level's pointers): the request for the transition area, which comes first (PLD_fn_vLoadLevel), also loads
 * the
 * level whose name PLD has given (MNC_fn_vSetLevelAreaName); the level request then returns the area
 * already
 * ready. The files are read here (same opens as the original), the loader only keeps a copy of them.
 * ---------------------------------------------------------------------------------------------------------------- */
char *R3N_fn_pcLoadFixArea(const void *p_vLvl, ubiU32 ulLvlSize, const void *p_vPtr, ubiU32 ulPtrSize,
                           ubiU32 *p_ulSize, ubiU32 *p_ulChecksum);
ubiU8 R3N_fn_bLoadLevelAreas(const void *p_vLvl, ubiU32 ulLvlSize, const void *p_vPtr, ubiU32 ulPtrSize,
                             const void *p_vTrLvl, ubiU32 ulTrLvlSize, const void *p_vTrPtr, ubiU32 ulTrPtrSize);
char *R3N_fn_pcAreaBuffer(ubiU32 ulZone, ubiU32 *p_ulSize, ubiU32 *p_ulChecksum);
void R3N_fn_vUnLoadLevelAreas(void);
void R3N_fn_vUnLoadFixArea(void);

static char MNC_g_szNativeLevelName[256];
static ubiU8 MNC_g_bNativeLevelReady;

void MNC_fn_vSetLevelAreaName(const char *szName)
{
    strcpy(MNC_g_szNativeLevelName, szName);
}

/* Lit « szName.ext » en entier (tampon de HMU_fn_p_vMalloc, à libérer) ; *p_ulSize : taille (0 : fichier vide)
 * EN: Reads "szName.ext" in full (buffer from HMU_fn_p_vMalloc, to be freed); *p_ulSize: size (0: empty file) */
static void *MNC_fn_pvReadWholeFile(char *szName, const char *szExt, ubiU32 *p_ulSize, ACP_tdxBool bAskForCd)
{
    char szFile[256];
    ubiS32 hFile;
    ubiS32 lSize;
    void *p_vData;

    strcpy(szFile, szName);
    strcat(szFile, szExt);
    GAM_fn_vEnterTransitionCriticalSection();
    hFile = MNC_fn_hOpenAreaFile(szFile, bAskForCd);
    GAM_fn_vLeaveTransitionCriticalSection();
    lSize = __msl_filelength(hFile);
    *p_ulSize = lSize > 0 ? (ubiU32)lSize : 0;
    p_vData = HMU_fn_p_vMalloc(*p_ulSize + 4, 0);
    if (*p_ulSize != 0 && _read(hFile, p_vData, *p_ulSize) != lSize)
        *p_ulSize = 0;
    _close(hFile);
    return p_vData;
}

/* Zone du chargeur pour une zone de MNC : 0 fixe, 1 niveau, 2 transition (zones 2 et 3)
 * EN: Loader area for an MNC area: 0 fix, 1 level, 2 transition (areas 2 and 3) */
static ubiU32 MNC_fn_ulNativeZone(ubiU32 ulArea)
{
    return ulArea == MNC_C_ulFixArea ? 0 : (ulArea == MNC_C_ulTransition1Area || ulArea == MNC_C_ulTransition2Area) ? 2 : 1;
}

static char *MNC_fn_pcSetNativeArea(ubiU32 ulArea)
{
    ubiU32 ulSize = 0;
    ubiU32 ulSum = 0;
    char *p_cArea = R3N_fn_pcAreaBuffer(MNC_fn_ulNativeZone(ulArea), &ulSize, &ulSum);

    MNC_g_a_pvAreaBegin[ulArea] = p_cArea;
    MNC_g_a_pvAreaEnd[ulArea] = p_cArea != NULL ? p_cArea + ulSize : NULL;
    MNC_g_a_stAreaPointers[ulArea].d_stPointers = NULL;   /* pointeurs externes : tenus par le chargeur
                                                           * EN: external pointers: held by the loader */
    MNC_g_a_stAreaPointers[ulArea].ulNumberOfPointers = 0;
    if (p_cArea != NULL)
        MNC_g_ulLastChecksum = ulSum;
    return p_cArea;
}

char *MNC_fn_pcLoadAreaWithAllocator(char *szName, ubiU32 ulArea, MNC_tdfnAllocator p_fnAllocator)
{
    void *p_vLvl, *p_vPtr = NULL, *p_vTrLvl = NULL, *p_vTrPtr = NULL;
    ubiU32 ulLvl, ulPtr = 0, ulTrLvl = 0, ulTrPtr = 0, ulSize, ulSum;
    ubiU32 ulZone = MNC_fn_ulNativeZone(ulArea);
    ubiU8 bOk;
    char *p_cArea;

    (void)p_fnAllocator;
    GAM_fn_vEnterTransitionCriticalSection();
    fn_TestTheCDLabel();
    GAM_fn_vLeaveTransitionCriticalSection();
    MNC_g_a_pvAreaEnd[ulArea] = NULL;
    if (ulArea > MNC_C_ulTransition2Area) {
        printf("[mnc] zone %u (%s): not handled by the native loader\n", (unsigned)ulArea, szName);
        return NULL;
    }
    if (ulZone == 1 && MNC_g_bNativeLevelReady) {   /* traduite avec la transition
                                                     * EN: translated with the transition */
        MNC_g_bNativeLevelReady = 0;
        return MNC_fn_pcSetNativeArea(ulArea);
    }
    HMU_fn_vSetMemoriesInBinaryMode();
    if (ulZone == 0) {
        p_vLvl = MNC_fn_pvReadWholeFile(szName, ".lvl", &ulLvl, 0);
        if (ulLvl <= 4) {
            HMU_fn_vFree(&p_vLvl, 0);
            return NULL;
        }
        p_vPtr = MNC_fn_pvReadWholeFile(szName, ".ptr", &ulPtr, 1);
        p_cArea = R3N_fn_pcLoadFixArea(p_vLvl, ulLvl, p_vPtr, ulPtr, &ulSize, &ulSum);
        HMU_fn_vFree(&p_vLvl, 0);
        HMU_fn_vFree(&p_vPtr, 0);
        if (p_cArea == NULL)
            return NULL;
        return MNC_fn_pcSetNativeArea(ulArea);
    }
    /* transition (puis le niveau, nom donné par PLD), ou niveau seul
     * EN: transition (then the level, name given by PLD), or level alone */
    if (ulZone == 2) {
        p_vTrLvl = MNC_fn_pvReadWholeFile(szName, ".lvl", &ulTrLvl, 0);
        if (ulTrLvl > 4)
            p_vTrPtr = MNC_fn_pvReadWholeFile(szName, ".ptr", &ulTrPtr, 1);
        p_vLvl = MNC_fn_pvReadWholeFile(MNC_g_szNativeLevelName, ".lvl", &ulLvl, 0);
        p_vPtr = MNC_fn_pvReadWholeFile(MNC_g_szNativeLevelName, ".ptr", &ulPtr, 1);
    } else {
        p_vLvl = MNC_fn_pvReadWholeFile(szName, ".lvl", &ulLvl, 0);
        p_vPtr = MNC_fn_pvReadWholeFile(szName, ".ptr", &ulPtr, 1);
    }
    bOk = R3N_fn_bLoadLevelAreas(p_vLvl, ulLvl, p_vPtr, ulPtr, p_vTrLvl, ulTrLvl, p_vTrPtr, ulTrPtr);
    HMU_fn_vFree(&p_vLvl, 0);
    HMU_fn_vFree(&p_vPtr, 0);
    if (p_vTrLvl != NULL)
        HMU_fn_vFree(&p_vTrLvl, 0);
    if (p_vTrPtr != NULL)
        HMU_fn_vFree(&p_vTrPtr, 0);
    if (!bOk)
        return NULL;
    if (ulZone == 2) {
        MNC_g_bNativeLevelReady = 1;
        if (ulTrLvl <= 4)
            return NULL;
    }
    return MNC_fn_pcSetNativeArea(ulArea);
}

/* Déchargement : niveau et transition ensemble (pointeurs externes restaurés par le chargeur) ; la demande de la
 * zone de transition seule ne fait qu'oublier ses limites
 * EN: Unloading: level and transition together (external pointers restored by the loader); the request for the
 * transition area alone only forgets its bounds */
void MNC_fn_vUnLoadAreaWithDeallocator(ubiU32 ulArea, MNC_tdfnDeallocator p_fnDeallocator)
{
    (void)p_fnDeallocator;
    if (ulArea == MNC_C_ulFixArea)
        R3N_fn_vUnLoadFixArea();
    else if (MNC_fn_ulNativeZone(ulArea) == 1 && ulArea <= MNC_C_ulTransition2Area)
        R3N_fn_vUnLoadLevelAreas();
    MNC_g_a_pvAreaBegin[ulArea] = NULL;
    MNC_g_a_pvAreaEnd[ulArea] = NULL;
    MNC_g_a_stAreaPointers[ulArea].d_stPointers = NULL;
}
#endif /* R3_NATIVE */

/* 0x15d950 — charge une zone avec l'allocateur par défaut | EN: loads an area with the default allocator */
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
