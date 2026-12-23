/*
 * game.c — moteur côté jeu (lot jeu) : demandes de sauvegarde, premier niveau, fil et début de transition,
 * matrices des objets dynamiques, informations des types d'objets sonores, volumes en décibels.
 * Globales : src/ai_engine/globals.tsv.
 *
 * EN: game.c — game side of the engine (game batch): save requests, first level, transition thread and start,
 * matrices of the dynamic objects, sound object type information, volumes in decibels.
 * Globals: src/ai_engine/globals.tsv.
 */
#include "ai_engine.h"
#include "anim_geo.h"
#include "../platform/r3_port.h"

extern tdstEngineStructure GAM_g_stEngineStructure;
extern HIE_tdstSuperObject *GAM_g_hSectorWorld;
extern char GAM_g_szSaveRequestName[];
extern ubiU8 GAM_g_a_ucDynSpoMatrices[];
extern ubiU32 GAM_g_ulNbDynSpoMatrices;
extern void *GAM_g_hTransitionThread;
extern ubiU32 GAM_g_ulTransitionThreadId;
extern R3_CRITICAL_SECTION GAM_g_stTransitionCriticalSection;
extern ubiU8 GAM_g_bTransitionInProgress;
extern ubiU8 GAM_g_bTransitionRunning;
extern ubiU8 GAM_g_bLoadInProgress;
extern ubiU8 GAM_g_bTransitionEnded;
extern ubiU8 GAM_g_bTransitionStarted;
extern MTH_tdxReal SND_g_a_xIntToDecibel[];
#define GAM_C_ulDynSpoMatricesSize 26400
#define GAM_C_lThreadPriorityAboveNormal 1
#define GAM_C_ulCreateSuspended 4
#define SND_C_lMaxVolume 127

void fn_vSaveOneDynSpoMatrix(HIE_tdstSuperObject *hSuperObject);
void fn_vOneTrameThread(void *p_vParameter);

/* 0x19e360 — retient le nom de la sauvegarde à écrire | EN: remembers the name of the save to write */
void fn_vRequestSaveAllOnDisk(char *szName)
{
    strcpy(GAM_g_szSaveRequestName, szName);
}

/* 0x197e80 */
void fn_vSetFirstLevelName(char *szName)
{
    strcpy(GAM_g_stEngineStructure.szFirstLevelName, szName);
}

/* 0x1b0390 — description d'un type d'objet sonore « ambiance » (pour l'éditeur)
 * EN: description of an "ambience" sound object type (for the editor) */
ACP_tdxBool fn_bObjectTypeAmbianceInfo(ubiS32 lObjectType, ubiS32 lUnused, char *szBuffer, ubiS32 lSize)
{
    sprintf(szBuffer, "Object type ambiance n\xb0 %d\n", lObjectType);
    return 1;
}

/* 0x1b0400 — idem, « musique » | EN: same, "music" */
ACP_tdxBool fn_bObjectTypeMusicInfo(ubiS32 lObjectType, ubiS32 lUnused, char *szBuffer, ubiS32 lSize)
{
    sprintf(szBuffer, "Object type music n\xb0 %d\n", lObjectType);
    return 1;
}

/* 0x1edbb0 — objet sonore fantôme : chaîne « Nul string » ; vrai si strncpy rend un pointeur non nul
 * EN: phantom sound object: string "Nul string"; true if strncpy returns a non-null pointer */
ACP_tdxBool fn_bGhostObjectInfo(ubiS32 lObjectType, ubiS32 lUnused, char *szBuffer, ubiS32 lSize)
{
    return strncpy(szBuffer, "Nul string", (R3_size_t)lSize) != NULL;
}

/* 0x1f41d0 — volume (0 à 127, borné) en décibels | EN: volume (0 to 127, clamped) in decibels */
MTH_tdxReal int2dB(ubiS32 lVolume)
{
    if (lVolume < 0)
        lVolume = 0;
    if (lVolume > SND_C_lMaxVolume)
        lVolume = SND_C_lMaxVolume;
    return SND_g_a_xIntToDecibel[lVolume];
}

/* 0x1a4d50 — met de côté les matrices des objets dynamiques de tous les secteurs
 * EN: sets aside the matrices of the dynamic objects of all sectors */
void fn_vSaveDynSpoMatrix(void)
{
    memset(GAM_g_a_ucDynSpoMatrices, 0, GAM_C_ulDynSpoMatricesSize);
    GAM_g_ulNbDynSpoMatrices = 0;
    fn_vSaveOneDynSpoMatrix(GAM_g_hSectorWorld);
}

/* 0x1a5f50 — lance la transition : drapeaux, puis reprise du fil de transition
 * EN: starts the transition: flags, then resumption of the transition thread */
void fn_vBeginTransition(void)
{
    GAM_g_bTransitionInProgress = 1;
    GAM_g_bTransitionRunning = 1;
    GAM_g_bLoadInProgress = 1;
    GAM_g_bTransitionEnded = 0;
    GAM_g_bTransitionStarted = 1;
    ResumeThread(GAM_g_hTransitionThread);
}

/* 0x1a64a0 — section critique et fil de transition (créé suspendu, priorité au-dessus de la normale)
 * EN: critical section and transition thread (created suspended, above-normal priority) */
void fn_vCreateTransitionThread(void)
{
    InitializeCriticalSection(&GAM_g_stTransitionCriticalSection);
    GAM_g_hTransitionThread = CreateThread(NULL, 0, fn_vOneTrameThread, NULL, GAM_C_ulCreateSuspended,
                                           &GAM_g_ulTransitionThreadId);
    SetThreadPriority(GAM_g_hTransitionThread, GAM_C_lThreadPriorityAboveNormal);
}

/* ===================================================================================================== *
 * Répertoires des sons, texte d'un modificateur de volume, déformations d'un canal
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Sound directories, text of a volume modifier, deformations of a channel
 * ===================================================================================================== */

/* tdstPLA_Deformation, tdstPLA_DeformationElement : anim_geo.h
 * EN: tdstPLA_Deformation, tdstPLA_DeformationElement: anim_geo.h */

extern char GAM_g_szSoundDataPath[];
extern char DPT_g_a_cDataPaths[];
extern tdst3dData *GAM_g_p_stCurrent3dData;

#define SND_C_lMinModifierStringSize 46
#define GAM_C_ulCwdSize 1024

ACP_tdxBool SND_fn_bAddDataDirectory(const char *szDirectory);

/* 0x1a3e20 — répertoires des sons : celui de l'option (sinon le répertoire courant), puis
 * « <données>BIN\World\Sound\ »
 * EN: sound directories: that of the option (otherwise the current directory), then
 * "<data>BIN\World\Sound\" */
void fn_vInitSoundDirectories(void)
{
    char szPath[1024];
    char szCurrentDirectory[GAM_C_ulCwdSize];

    getcwd(szCurrentDirectory, GAM_C_ulCwdSize);
    if (GAM_g_szSoundDataPath[0] != '\0')
        SND_fn_bAddDataDirectory(GAM_g_szSoundDataPath);
    else
        SND_fn_bAddDataDirectory(szCurrentDirectory);
    sprintf(szPath, "%s%s\\World\\Sound", DPT_g_a_cDataPaths, "BIN");
    strcat(szPath, "\\");
    SND_fn_bAddDataDirectory(szPath);
}

/* 0x1f3e10 — description d'un modificateur de volume (si le tampon fait au moins 46 octets) ; le format est
 * recopié sur la pile
 * EN: description of a volume modifier (if the buffer is at least 46 bytes); the format is
 * copied onto the stack */
ACP_tdxBool fn_bGetVolumeLineModifierString(ubiS32 lModifier, char *szBuffer, ubiS32 lSize)
{
    char szFormat[26];
    ACP_tdxBool bLongEnough = lSize >= SND_C_lMinModifierStringSize;
    ubiS32 i;

    for (i = 0; i < 26; i++)
        szFormat[i] = "volume line modifier = %d"[i];
    if (bLongEnough)
        sprintf(szBuffer, szFormat, lModifier);
    return bLongEnough;
}

/* 0x18f2b0 — déformations du canal ulChannel dans l'animation en cours de calcul (tableau trié par canal)
 * EN: deformations of channel ulChannel in the animation being computed (array sorted by channel) */
void fn_vGetDeformationInfoForChannel(ubiU32 ulChannel, tdstPLA_Deformation *p_stDeformation)
{
    tdstPLA_DeformationElement *d_stElements;
    ubiU32 i;

    p_stDeformation->p_stFirst = NULL;
    p_stDeformation->ulNumber = 0;
    for (i = 0; i < (ubiU32)(R3_uintptr_t)GAM_g_p_stCurrent3dData->a2_stDeformation[0]; i++) {
        d_stElements = (tdstPLA_DeformationElement *)GAM_g_p_stCurrent3dData->a2_stDeformation[1];
        if (ulChannel == d_stElements[i].uwChannel) {
            p_stDeformation->p_stFirst = &d_stElements[i];
            for (; i < (ubiU32)(R3_uintptr_t)GAM_g_p_stCurrent3dData->a2_stDeformation[0]; i++) {
                d_stElements = (tdstPLA_DeformationElement *)GAM_g_p_stCurrent3dData->a2_stDeformation[1];
                if (ulChannel != d_stElements[i].uwChannel)
                    return;
                p_stDeformation->ulNumber++;
            }
            return;
        }
        if (d_stElements[i].uwChannel > ulChannel)
            return;
    }
}

/* ===================================================================================================== *
 * Photos d'écran (album) : photo suivante ou précédente
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Screenshots (album): next or previous photo
 * ===================================================================================================== */

/* Nom d'une photo (tdstSnapShotName) : ai_engine.h | EN: Name of a photo (tdstSnapShotName): ai_engine.h */

extern ubiS32 GAM_g_lCurrentSnapShot;
extern ubiS32 GAM_g_lLastSnapShot;

#define GAM_C_lNoSnapShot (-1)

/* 0x1a5230 — chemin de la photo courante (bStay nul : passe d'abord à la suivante, en boucle) ; -1 sans photo
 * EN: path of the current photo (zero bStay: first moves to the next, looping); -1 without a photo */
ubiS32 fn_lFindNextSnappedPicture(char *szPath, ubiS32 bStay)
{
    ubiS32 lCurrent;

    if (GAM_g_lCurrentSnapShot == GAM_C_lNoSnapShot)
        return GAM_C_lNoSnapShot;
    if (bStay == 0) {
        GAM_g_lCurrentSnapShot++;
        if (GAM_g_lCurrentSnapShot > GAM_g_lLastSnapShot)
            GAM_g_lCurrentSnapShot = 0;
    }
    lCurrent = GAM_g_lCurrentSnapShot;
    strcpy(szPath, "SnapShot\\");
    strcat(szPath, GAM_g_a_stSnapShotNames[GAM_g_lCurrentSnapShot].szFileName);
    return lCurrent;
}

/* 0x1a5320 — idem vers la précédente | EN: same toward the previous one */
ubiS32 fn_lFindPreviousSnappedPicture(char *szPath, ubiS32 bStay)
{
    if (GAM_g_lCurrentSnapShot == GAM_C_lNoSnapShot)
        return GAM_C_lNoSnapShot;
    if (bStay == 0) {
        GAM_g_lCurrentSnapShot--;
        if (GAM_g_lCurrentSnapShot == -1)
            GAM_g_lCurrentSnapShot = GAM_g_lLastSnapShot;
    }
    strcpy(szPath, "SnapShot\\");
    strcat(szPath, GAM_g_a_stSnapShotNames[GAM_g_lCurrentSnapShot].szFileName);
    return GAM_g_lCurrentSnapShot;
}

/* ===================================================================================================== *
 * Vitesses de l'animation vers la mécanique, manette au hasard, échange d'objets d'une table
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Animation velocities to the mechanics, random gamepad, swapping objects of a table
 * ===================================================================================================== */

extern ubiS32 GAM_g_lRandomPadX;
extern ubiS32 GAM_g_lRandomPadY;

#define GAM_C_xRandMax 32767.0f

MTH3D_tdstVector *PLA_fn_stGetLinearSpeedVector(HIE_tdstSuperObject *hSO, MTH_tdxReal xDeltaTime);
void *PLA_fn_stGetAngularSpeedMatrix(HIE_tdstSuperObject *hSO, MTH_tdxReal xDeltaTime);
/* MEC_vImposeRelativeRotation : src/mec/mec.h | EN: MEC_vImposeRelativeRotation: src/mec/mec.h */

/* 0x1ae980 — la vitesse linéaire de l'animation devient la vitesse d'animation de la mécanique ; la rotation de
 * l'animation lui est imposée
 * EN: the linear velocity of the animation becomes the animation velocity of the mechanics; the rotation of
 * the animation is forced on it */
void fn_vTransferSpeedInformationPLA_DNM(HIE_tdstSuperObject *hSO, MTH_tdxReal xDeltaTime)
{
    DNM_stDynamics *p_stDynamics;
    MTH3D_tdstVector *p_stSpeed;
    void *p_stRotation;

    if (M_hEngineObject(hSO)->h_Dynam == NULL)
        return;
    p_stDynamics = fn_p_stDynamGetDynamics(M_hEngineObject(hSO)->h_Dynam);
    if (p_stDynamics == NULL)
        return;
    p_stSpeed = PLA_fn_stGetLinearSpeedVector(hSO, xDeltaTime);
    p_stRotation = PLA_fn_stGetAngularSpeedMatrix(hSO, xDeltaTime);
    if (p_stSpeed != NULL) {
        R3_CopyWord(&p_stDynamics->m_stSpeedAnim.xX, &p_stSpeed->xX);
        R3_CopyWord(&p_stDynamics->m_stSpeedAnim.xY, &p_stSpeed->xY);
        R3_CopyWord(&p_stDynamics->m_stSpeedAnim.xZ, &p_stSpeed->xZ);
    }
    if (p_stRotation != NULL)
        MEC_vImposeRelativeRotation(p_stDynamics, (MTH3D_tdstMatrix *)p_stRotation);
}

/* 0x1af570 — position de la manette simulée multipliée par un facteur au hasard entre 0 et 2
 * EN: position of the simulated gamepad multiplied by a random factor between 0 and 2 */
void fnRandomPad(void)
{
    MTH_tdxReal xFactor = (MTH_tdxReal)(rand() * 2) / GAM_C_xRandMax;
    ubiS32 lX = GAM_g_lRandomPadX;
    ubiS32 lY = GAM_g_lRandomPadY;

    GAM_g_lRandomPadX = R3_FloatToS32((MTH_tdxReal)lX * xFactor);
    GAM_g_lRandomPadY = R3_FloatToS32((MTH_tdxReal)lY * xFactor);
}

/* 0x1b5710 — échange deux objets de la table d'objets courante du perso
 * EN: swaps two objects of the character's current object table */
void fn_vExchangeTwoObjectsInCurrentObjectsTable(HIE_tdstSuperObject *hSO, ubiU16 uwFirst, ubiU16 uwSecond)
{
    tdstObjectsTableElement stTemp;

    if (M_hEngineObject(hSO)->h_3dData->h_CurrentObjectsTable == NULL)
        return;
    R3_MemMove(&stTemp, &M_hEngineObject(hSO)->h_3dData->h_CurrentObjectsTable->d_stObjectsTable[uwSecond],
               sizeof(tdstObjectsTableElement));
    R3_MemMove(&M_hEngineObject(hSO)->h_3dData->h_CurrentObjectsTable->d_stObjectsTable[uwSecond],
               &M_hEngineObject(hSO)->h_3dData->h_CurrentObjectsTable->d_stObjectsTable[uwFirst],
               sizeof(tdstObjectsTableElement));
    R3_MemMove(&M_hEngineObject(hSO)->h_3dData->h_CurrentObjectsTable->d_stObjectsTable[uwFirst], &stTemp,
               sizeof(tdstObjectsTableElement));
}

/* ===================================================================================================== *
 * Phonèmes, nom affiché d'une touche, banques d'animations
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Phonemes, displayed name of a key, animation banks
 * ===================================================================================================== */

/* Valeur de synchronisation labiale d'une famille (16 octets) | EN: Lip sync value of a family (16 bytes) */
typedef struct tdstLipsSynchValue {
    ubiS8 cPhonem;                            /* +0x00 (char signé de CodeWarrior)
                                               * EN: +0x00 (CodeWarrior signed char) */
    ubiU8 aPad01[3];
    MTH3D_tdstVector stVector;                /* +0x04 */
} tdstLipsSynchValue;

typedef struct tdstAnimBankSlotWords {
    ubiU32 a5_ulWord[5];                      /* emplacement de banque d'animations (20 octets, voir src/pld)
                                               * EN: animation bank slot (20 bytes, see src/pld) */
} tdstAnimBankSlotWords;

extern char *M2D_g_szUnknownKey;             /* "???" */
extern char M2D_g_szKeyUp[];                 /* "\\f1:u" */
extern char M2D_g_szKeyDown[];               /* "\\f1:d" */
extern char M2D_g_szKeyLeft[];               /* "\\f1:l" */
extern char M2D_g_szKeyRight[];              /* "\\f1:r" */
extern tdstAnimBankSlotWords PLD_g_a_stAnimBank[];

#define C_cPhonemEndOfText 50
#define C_lNbAnimBanks 100
#define C_lNbAnimBankSlots 13

void SND_fn_vResetLastMarker(void);
char *IPT_fn_szGetStringOf(void *p_stEntry);

/* 0x1af9b0 — vecteur de la bouche pour le phonème cPhonem ; inconnu : (1, 1, 1), et le phonème de fin (50)
 * efface le dernier marqueur et rend faux
 * EN: mouth vector for phoneme cPhonem; unknown: (1, 1, 1), and the end phoneme (50)
 * clears the last marker and returns false */
ACP_tdxBool fn_bGetVectorFromPhonem(MTH3D_tdstVector *p_stVector, ubiS8 cPhonem, tdstFamilyList *hFamily)
{
    ubiU32 i;

    for (i = 0; i < hFamily->ulNumberLipSynchValues; i++) {
        if (cPhonem == ((tdstLipsSynchValue *)hFamily->ax_stLipsSynchValues)[i].cPhonem) {
            p_stVector->xX = ((tdstLipsSynchValue *)hFamily->ax_stLipsSynchValues)[i].stVector.xX;
            p_stVector->xY = ((tdstLipsSynchValue *)hFamily->ax_stLipsSynchValues)[i].stVector.xY;
            p_stVector->xZ = ((tdstLipsSynchValue *)hFamily->ax_stLipsSynchValues)[i].stVector.xZ;
            return 1;
        }
    }
    p_stVector->xX = 1.0f;
    p_stVector->xY = 1.0f;
    p_stVector->xZ = 1.0f;
    if (cPhonem == C_cPhonemEndOfText) {
        SND_fn_vResetLastMarker();
        return 0;
    }
    return 1;
}

/* 0x1c9320 — nom d'une touche (hEntry : IPT_tdstEntryElement*) pour le menu ; flèches remplacées par leurs
 * symboles
 * EN: name of a key (hEntry: IPT_tdstEntryElement*) for the menu; arrows replaced by their
 * symbols */
char *fn_szGetStringOfKey(void *hEntry)
{
    char *szName = IPT_fn_szGetStringOf(hEntry);

    if (szName == NULL)
        return M2D_g_szUnknownKey;
    if (stricmp(szName, "Up") == 0)
        return M2D_g_szKeyUp;
    if (stricmp(szName, "Down") == 0)
        return M2D_g_szKeyDown;
    if (stricmp(szName, "Left") == 0)
        return M2D_g_szKeyLeft;
    if (stricmp(szName, "Right") == 0)
        return M2D_g_szKeyRight;
    return szName;
}

/* 0x18e320 — vide les 13 emplacements des 100 banques d'animations
 * EN: empties the 13 slots of the 100 animation banks */
void fn_vResetAllAnimStacks(void)
{
    tdstAnimBankSlotWords *p_stSlot;
    ubiS32 lBank;
    ubiS32 lSlot;
    ubiS32 lWord;

    for (lBank = 0; lBank < C_lNbAnimBanks; lBank++) {
        p_stSlot = &PLD_g_a_stAnimBank[lBank * C_lNbAnimBankSlots];
        for (lSlot = 0; lSlot < C_lNbAnimBankSlots; lSlot++)
            for (lWord = 0; lWord < 5; lWord++)
                p_stSlot[lSlot].a5_ulWord[lWord] = 0;
    }
}

/* Album des photos (menu 2D, vue partielle) | EN: Photo album (2D menu, partial view) */
typedef struct tdstM2DAlbum {
    MTH_tdxReal xScroll;                      /* +0x000 remis à 0 au passage à la photo précédente (supposé)
                                               * EN: +0x000 reset to 0 when moving to the previous photo (assumed) */
    ubiU32 bScrollToNext;                     /* +0x004 défilement vers la photo suivante en cours (supposé)
                                               * EN: +0x004 scrolling to the next photo in progress (assumed) */
    ubiU32 bScrollToPrevious;                 /* +0x008 */
    char szPath[1024];                        /* +0x00c chemin de la photo courante
                                               * EN: +0x00c path of the current photo */
    ubiS32 lScrollCounter;                    /* +0x40c */
} tdstM2DAlbum;

extern tdstM2DAlbum M2D_g_stAlbum;
extern void *M2D_g_a_hAlbumSnapShots[2];

ACP_tdxBool GLI_bLoadSnapShotTexture(char *szPath, void **p_hMaterial);

/* 0x1c6620 — passe à la photo suivante (texture chargée dans la seconde place de l'album)
 * EN: moves to the next photo (texture loaded into the second slot of the album) */
void fn_vNextSnapShot(void)
{
    if (M2D_g_stAlbum.bScrollToNext == 0 && M2D_g_stAlbum.bScrollToPrevious == 0) {
        if (fn_lFindNextSnappedPicture(M2D_g_stAlbum.szPath, 0) == GAM_C_lNoSnapShot)
            return;
        GLI_bLoadSnapShotTexture(M2D_g_stAlbum.szPath, &M2D_g_a_hAlbumSnapShots[1]);
        M2D_g_stAlbum.bScrollToNext = 1;
        M2D_g_stAlbum.lScrollCounter++;
        return;
    }
    if (++M2D_g_stAlbum.lScrollCounter != 0)
        return;
    fn_lFindNextSnappedPicture(M2D_g_stAlbum.szPath, 0);
    M2D_g_stAlbum.bScrollToPrevious = 0;
    M2D_g_stAlbum.bScrollToNext = 1;
    M2D_g_stAlbum.lScrollCounter++;
}

/* 0x1c6710 — passe à la photo précédente (les deux textures de l'album échangées, la nouvelle en première
 * place)
 * EN: moves to the previous photo (the two textures of the album swapped, the new one in the first
 * slot) */
void fn_vPreviousSnapShot(void)
{
    void *hTemp;

    if (M2D_g_stAlbum.bScrollToNext == 0 && M2D_g_stAlbum.bScrollToPrevious == 0) {
        if (fn_lFindPreviousSnappedPicture(M2D_g_stAlbum.szPath, 0) == GAM_C_lNoSnapShot)
            return;
        hTemp = M2D_g_a_hAlbumSnapShots[1];
        M2D_g_a_hAlbumSnapShots[1] = M2D_g_a_hAlbumSnapShots[0];
        M2D_g_a_hAlbumSnapShots[0] = hTemp;
        GLI_bLoadSnapShotTexture(M2D_g_stAlbum.szPath, &M2D_g_a_hAlbumSnapShots[0]);
        M2D_g_stAlbum.bScrollToPrevious = 1;
        M2D_g_stAlbum.lScrollCounter--;
        M2D_g_stAlbum.xScroll = 0.0f;
        return;
    }
    if (--M2D_g_stAlbum.lScrollCounter != 0)
        return;
    fn_lFindPreviousSnappedPicture(M2D_g_stAlbum.szPath, 0);
    M2D_g_stAlbum.bScrollToPrevious = 1;
    M2D_g_stAlbum.bScrollToNext = 0;
    M2D_g_stAlbum.lScrollCounter--;
}

/* ===================================================================================================== *
 * Initialisation du moteur au lancement de l'application, rapport d'aspect d'une fenêtre de rendu
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Engine initialization at application launch, aspect ratio of a render window
 * ===================================================================================================== */

extern ubiU8 GAM_g_ucModuleId;

#define GAM_C_ulFixNormalMemorySize 0x96000
#define GAM_C_ulFixTempMemorySize 0xC00000
#define GAM_C_ulBinaryMemorySize 0x1200000
#define GAM_C_ucEngineModeInitApplication 1
#define GAM_C_ulViewportModeGame 1           /* fenêtre du jeu (sinon : fenêtre des objets fixes)
                                              * EN: game window (otherwise: fixed objects window) */

void HMU_fn_vFirstInit(void);
ubiU8 Erm_fn_ucInitErrMsg(void);
void fn_vComputeTempDataPath(void);
void GAM_fn_vReadUbiIniFileForGame(void);
void GAM_fn_vInitLoadingLevels(void);
void GAM_fn_vTreatExeParameters(void);
void GEO_xInitGEOError(void);
void IPT_fn_vFirstInitInput(void);
void RND_fn_vFirstInitRandom(void);
void CMP_fn_vFirstInit(void);
void SAI_fn_vFirstInit(void);
void FIL_fn_vFirstInit(void);
void FON_fn_vFirstInit(void);
void AI_fn_vFirstInit(void);
void MAT_fn_vFirstInit(void);
void SCT_fn_vFirstInit(void);
void VID_fn_vFirstInit(void);
void VIG_fn_vFirstInit(void);
void SAV2_fn_vFirstInit(void);
void fn_vInitAndRegisterAllScriptSections(void);
void HMU_fn_vInitNormalFixMemory(ubiU32 ulSize);
void HMU_fn_vSetMemoriesInFixMode(void);
ubiU8 HMU_fn_ucGetFixNormalMemoryBlock(void);
void GLI_vSignalCurrentMemoryChannel(ubiU8 ucChannel);
void HMU_fn_vInitTempFixMemory(ubiU32 ulSize);
void HMU_fn_vInitBinaryMemory(ubiU32 ulSize);
void GAM_fn_vSetEngineInFixMode(void);
ubiU32 GLI_xGetViewportCamera(ubiS16 swDevice, ubiS16 swViewport, struct GLI_tdstCamera_ **p_hCamera);
MTH_tdxReal GLI_xSetCameraRatio(struct GLI_tdstCamera_ *hCamera, MTH_tdxReal xRatio);
ubiS16 GLI_xAdjustCameraToViewport(ubiS16 swDevice, ubiS16 swViewport, struct GLI_tdstCamera_ *hCamera);

/* 0x1a32f0 — premières initialisations de tous les modules et des mémoires du fixe
 * EN: first initializations of all the modules and of the fix memories */
void fn_vInitEngineWhenInitApplication(void)
{
    HMU_fn_vFirstInit();
    if (GAM_g_ucModuleId == 255)
        GAM_g_ucModuleId = Erm_fn_ucInitErrMsg();
    fn_vComputeTempDataPath();
    GAM_fn_vReadUbiIniFileForGame();
    GAM_fn_vInitLoadingLevels();
    GAM_fn_vTreatExeParameters();
    GAM_g_stEngineStructure.eEngineMode = GAM_C_ucEngineModeInitApplication;
    GEO_xInitGEOError();
    IPT_fn_vFirstInitInput();
    RND_fn_vFirstInitRandom();
    CMP_fn_vFirstInit();
    SAI_fn_vFirstInit();
    FIL_fn_vFirstInit();
    FON_fn_vFirstInit();
    AI_fn_vFirstInit();
    MAT_fn_vFirstInit();
    SCT_fn_vFirstInit();
    VID_fn_vFirstInit();
    VIG_fn_vFirstInit();
    SAV2_fn_vFirstInit();
    fn_vInitAndRegisterAllScriptSections();
    HMU_fn_vInitNormalFixMemory(GAM_C_ulFixNormalMemorySize);
    HMU_fn_vSetMemoriesInFixMode();
    GLI_vSignalCurrentMemoryChannel(HMU_fn_ucGetFixNormalMemoryBlock());
    HMU_fn_vInitTempFixMemory(GAM_C_ulFixTempMemorySize);
    HMU_fn_vInitBinaryMemory(GAM_C_ulBinaryMemorySize);
    GAM_fn_vSetEngineInFixMode();
}

/* 0x1b1900 — rapport d'aspect de la caméra d'une fenêtre de rendu (du jeu ou des objets fixes), sous le
 * sémaphore de l'affichage
 * EN: aspect ratio of the camera of a render window (game or fixed objects), under the
 * display semaphore */
void fn_vChangeViewportRatio(ubiU8 ucViewport, ubiU32 ulMode, MTH_tdxReal xRatio)
{
    struct GLI_tdstCamera_ *hCamera;
    ubiS16 *p_swViewport;

    WaitForSingleObject(GAM_g_stEngineStructure.hDrawSemaphore, 0xFFFFFFFFu);
    if (ulMode == GAM_C_ulViewportModeGame)
        p_swViewport = &GAM_g_stEngineStructure.a_swViewport[ucViewport];
    else
        p_swViewport = &GAM_g_stEngineStructure.a_swFixViewport[ucViewport];
    GLI_xGetViewportCamera(GAM_g_stEngineStructure.swDisplayDevice, *p_swViewport, &hCamera);
    if (hCamera != NULL) {
        GLI_xSetCameraRatio(hCamera, xRatio);
        GLI_xAdjustCameraToViewport(GAM_g_stEngineStructure.swDisplayDevice, *p_swViewport, hCamera);
    }
    ReleaseSemaphore(GAM_g_stEngineStructure.hDrawSemaphore, 1, NULL);
}

/* ===================================================================================================== *
 * Niveaux binarisés présents sur le disque
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Binarized levels present on the disk
 * ===================================================================================================== */

#define GAM_C_ulLevelNameSize 30
#define GAM_C_ulFileAttributeDirectory 0x10
#define GAM_M_hInvalidFind ((void *)-1)

extern ubiU8 GAM_g_ucNbBinarizedLevels;
extern char GAM_g_a_szBinarizedLevelNames[][GAM_C_ulLevelNameSize];
extern char GAM_g_szRootDirectory[];   /* répertoire racine du jeu ou du CD (chaîne ; supposé)
                                        * EN: root directory of the game or CD (string; assumed) */

/* 0x1a2850 — noms des répertoires de niveaux de GAMEDATAbin (sauf « world » et ceux qui commencent par « . »)
 * EN: names of the level directories of GAMEDATAbin (except "world" and those starting with ".") */
void fn_vFillLevelNameArrayWithBinarizedLevels(void)
{
    char szPattern[256];
    R3_WIN32_FIND_DATAA stFound;
    void *hFind;
    ubiS32 bFound;
    ubiU8 ucIndex;

    GAM_g_ucNbBinarizedLevels = 0;
    sprintf(szPattern, "%s\\GAMEDATAbin\\*.*", GAM_g_szRootDirectory);
    hFind = FindFirstFileA(szPattern, &stFound);
    bFound = hFind != GAM_M_hInvalidFind;
    while (bFound != 0) {
        if ((stFound.ulFileAttributes & GAM_C_ulFileAttributeDirectory) && stFound.szFileName[0] != '.'
            && stricmp(stFound.szFileName, "world") != 0) {
            ucIndex = GAM_g_ucNbBinarizedLevels;
            GAM_g_ucNbBinarizedLevels = ucIndex + 1;
            strcpy(GAM_g_a_szBinarizedLevelNames[ucIndex], stFound.szFileName);
        }
        bFound = FindNextFileA(hFind, &stFound);
    }
    FindClose(hFind);
}

/* ===================================================================================================== *
 * Rotations d'une matrice autour des axes
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Rotations of a matrix around the axes
 * ===================================================================================================== */

#define GAM_C_xTrigEpsilon 9.99999975e-05f  /* sinus ou cosinus plus petit en valeur absolue : 0
                                             * EN: sine or cosine smaller in absolute value: 0 */

/* Cosinus et sinus de xAngle, mis à 0 s'ils sont presque nuls
 * EN: Cosine and sine of xAngle, set to 0 if nearly zero */
static void fn_vGetCosSin(MTH_tdxReal xAngle, MTH_tdxReal *p_xCos, MTH_tdxReal *p_xSin)
{
    MTH_tdxReal xCos = (MTH_tdxReal)cos((double)xAngle);
    MTH_tdxReal xSin = (MTH_tdxReal)sin((double)xAngle);

    if (__builtin_fabsf(xCos) < GAM_C_xTrigEpsilon)
        xCos = 0.0f;
    if (__builtin_fabsf(xSin) < GAM_C_xTrigEpsilon)
        xSin = 0.0f;
    *p_xCos = xCos;
    *p_xSin = xSin;
}

/* p_stMatrix = p_stMatrix × rotation de repère (I, J, K) | EN: p_stMatrix = p_stMatrix × frame rotation (I, J, K) */
static void fn_vTurnMatrix(MAT_tdstTransformation *p_stMatrix, MAT_tdstTransformation *p_stRotation,
                           MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ, MTH3D_tdstVector *p_stK)
{
    MAT_fn_vSetRotationVectors(p_stRotation, p_stI, p_stJ, p_stK);
    MAT_fn_vCompose(p_stMatrix, p_stMatrix, p_stRotation);
}

/* 0x1bb130 — tourne la matrice de xAngle autour de X | EN: rotates the matrix by xAngle around X */
void fn_vTurnMatrixX(MAT_tdstTransformation *p_stMatrix, MTH_tdxReal xAngle)
{
    MAT_tdstTransformation stRotation;
    MTH3D_tdstVector stI, stJ, stK;
    MTH_tdxReal xCos, xSin;

    MAT_fn_vSetIdentity(&stRotation);
    fn_vGetCosSin(xAngle, &xCos, &xSin);
    stI.xX = 1.0f; stI.xY = 0.0f; stI.xZ = 0.0f;
    stJ.xX = 0.0f; stJ.xY = xCos; stJ.xZ = xSin;
    stK.xX = 0.0f; stK.xY = -xSin; stK.xZ = xCos;
    fn_vTurnMatrix(p_stMatrix, &stRotation, &stI, &stJ, &stK);
}

/* 0x1bafd0 — autour de Y | EN: around Y */
void fn_vTurnMatrixY(MAT_tdstTransformation *p_stMatrix, MTH_tdxReal xAngle)
{
    MAT_tdstTransformation stRotation;
    MTH3D_tdstVector stI, stJ, stK;
    MTH_tdxReal xCos, xSin;

    MAT_fn_vSetIdentity(&stRotation);
    fn_vGetCosSin(xAngle, &xCos, &xSin);
    stI.xX = xCos; stI.xY = 0.0f; stI.xZ = -xSin;
    stJ.xX = 0.0f; stJ.xY = 1.0f; stJ.xZ = 0.0f;
    stK.xX = xSin; stK.xY = 0.0f; stK.xZ = xCos;
    fn_vTurnMatrix(p_stMatrix, &stRotation, &stI, &stJ, &stK);
}

/* 0x1bae70 — autour de Z | EN: around Z */
void fn_vTurnMatrixZ(MAT_tdstTransformation *p_stMatrix, MTH_tdxReal xAngle)
{
    MAT_tdstTransformation stRotation;
    MTH3D_tdstVector stI, stJ, stK;
    MTH_tdxReal xCos, xSin;

    MAT_fn_vSetIdentity(&stRotation);
    fn_vGetCosSin(xAngle, &xCos, &xSin);
    stI.xX = xCos; stI.xY = xSin; stI.xZ = 0.0f;
    stJ.xX = -xSin; stJ.xY = xCos; stJ.xZ = 0.0f;
    stK.xX = 0.0f; stK.xY = 0.0f; stK.xZ = 1.0f;
    fn_vTurnMatrix(p_stMatrix, &stRotation, &stI, &stJ, &stK);
}

/* ===================================================================================================== *
 * Informations sonores d'un objet (éditeur de sons) : atténuation, voix
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Sound information of an object (sound editor): attenuation, voice
 * ===================================================================================================== */

/* Atténuation avec la distance (_RollOffParam : deux mots et un octet)
 * EN: Attenuation with distance (_RollOffParam: two words and one byte) */
typedef struct tdstRollOffParam {
    ubiU32 ulSaturationDistance;              /* +0x00 copié tel quel | EN: +0x00 copied as is */
    ubiU32 ulBackGroundDistance;              /* +0x04 */
    ubiU8 ucFlag;                             /* +0x08 */
} tdstRollOffParam;


#define SND_C_lNoObject 0
#define SND_C_lGhostObject (-1)

void SND_fn_vGetDefaultRollOff(tdstRollOffParam *p_stRollOff);

/* Premier perso en remontant la hiérarchie depuis l'objet sonore (NULL pour 0 ou -1)
 * EN: First character going up the hierarchy from the sound object (NULL for 0 or -1) */
static HIE_tdstSuperObject *fn_hFindSoundCharacter(R3_intptr_t lObject)
{
    HIE_tdstSuperObject *hSO;

    if (lObject == SND_C_lNoObject || lObject == SND_C_lGhostObject)
        return NULL;
    for (hSO = (HIE_tdstSuperObject *)lObject; hSO != NULL; hSO = hSO->hFather)
        if (hSO->ulTypeOfLinkedObject == 2)
            return hSO;
    return NULL;
}

/* 0x1b0760 — atténuation du son d'un objet : celle de son perso, sinon celle par défaut ; faux sans perso
 * EN: attenuation of an object's sound: that of its character, otherwise the default one; false without a character */
ACP_tdxBool fn_bObjectTypeAnimationRollOff(R3_intptr_t lObject, ubiS32 lUnused, tdstRollOffParam *p_stRollOff)
{
    HIE_tdstSuperObject *hCharacter = fn_hFindSoundCharacter(lObject);
    tdstMSSound *p_stMSSound;

    if (hCharacter == NULL)
        return 0;
    p_stMSSound = M_hEngineObject(hCharacter)->h_MSSound;
    if (p_stMSSound != NULL) {
        p_stRollOff->ulSaturationDistance = (ubiU32)p_stMSSound->lSaturationDistance;
        p_stRollOff->ulBackGroundDistance = (ubiU32)p_stMSSound->lBackGroundDistance;
        p_stRollOff->ucFlag = p_stMSSound->ucRollOffFlag;
    } else {
        SND_fn_vGetDefaultRollOff(p_stRollOff);
    }
    return 1;
}

/* 0x1b0470 — description d'une voix : « Ghost Object », ou « Lips: » suivi de « Always » pour un objet
 * « always »
 * EN: description of a voice: "Ghost Object", or "Lips:" followed by "Always" for an "always"
 * object */
ACP_tdxBool fn_bObjectTypeVoiceInfo(R3_intptr_t lObject, ubiS32 lUnused, char *szBuffer, ubiS32 lSize)
{
    HIE_tdstSuperObject *hCharacter;
    tdstEngineObject *p_stObject;
    char *szSuffix;

    if (lObject == SND_C_lGhostObject)
        return strncpy(szBuffer, "Ghost Object", (R3_size_t)lSize) != NULL;
    hCharacter = fn_hFindSoundCharacter(lObject);
    if (hCharacter == NULL)
        return 0;
    p_stObject = M_hEngineObject(hCharacter);
    if (strncpy(szBuffer, "Lips:", (R3_size_t)lSize) == NULL)
        return 0;
    if (((HIE_tdstSuperObject *)lObject)->ulTypeOfLinkedObject != 2)
        return 0;
    szSuffix = "Always";
    if (!fn_ucIsAnAlwaysObject(p_stObject))
        szSuffix = "";
    return strncat(szBuffer, szSuffix, (R3_size_t)(lSize - (ubiS32)strlen(szBuffer))) != NULL;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
char GAM_g_a_szBinarizedLevelNames[100][GAM_C_ulLevelNameSize];   /* données+0x24c618 */
_Alignas(8) ubiU8 GAM_g_a_ucDynSpoMatrices[300 * 96];   /* données+0x24f010 ; natif : 300 entrées de 96 octets (pointeur de 8 octets, alignement), 26 400 octets dans l'original */
ubiU8 GAM_g_bTransitionEnded;   /* données+0x255a3d */
ubiU8 GAM_g_bTransitionStarted;   /* données+0x255a40 */
ubiS32 GAM_g_lCurrentSnapShot = -1;   /* données+0x120f8 */
ubiS32 GAM_g_lLastSnapShot = -1;   /* données+0x120fc */
ubiS32 GAM_g_lRandomPadX;   /* données+0x16f684 */
ubiS32 GAM_g_lRandomPadY;   /* données+0x16f680 */
char GAM_g_szSoundDataPath[256];   /* données+0x24b6b0 */
ubiU8 GAM_g_ucNbBinarizedLevels;   /* données+0x24d7ac */
ubiU32 GAM_g_ulNbDynSpoMatrices;   /* données+0x24f00c */
ubiU32 GAM_g_ulTransitionThreadId;   /* données+0x2558c0 */
void *M2D_g_a_hAlbumSnapShots[2];   /* données+0x2572d8 */
tdstM2DAlbum M2D_g_stAlbum;   /* données+0x26f9b8 */
char M2D_g_szKeyDown[8] = {92, 102, 49, 58, 100, 0, 0, 0};   /* données+0x1264c */
char M2D_g_szKeyLeft[8] = {92, 102, 49, 58, 108, 0, 0, 0};   /* données+0x1265c */
char M2D_g_szKeyRight[8] = {92, 102, 49, 58, 114, 0, 0, 0};   /* données+0x12654 */
char M2D_g_szKeyUp[8] = {92, 102, 49, 58, 117, 0, 0, 0};   /* données+0x12644 */
char *M2D_g_szUnknownKey = (void *)"???" /* chaîne de la section de code, code+0x29d458 */;   /* données+0x1263c */
MTH_tdxReal SND_g_a_xIntToDecibel[128] = {-0x1.9000000000000p+6f, -0x1.5147ae0000000p+5f, -0x1.228f5c0000000p+5f, -0x1.06b8520000000p+5f, -0x1.e5999a0000000p+4f, -0x1.c68f5c0000000p+4f, -0x1.ad1eb80000000p+4f, -0x1.97851e0000000p+4f, -0x1.84f5c20000000p+4f, -0x1.7451ec0000000p+4f, -0x1.65999a0000000p+4f, -0x1.5851ec0000000p+4f, -0x1.4c00000000000p+4f, -0x1.40cccc0000000p+4f, -0x1.3666660000000p+4f, -0x1.2ccccc0000000p+4f, -0x1.23ae140000000p+4f, -0x1.1b33340000000p+4f, -0x1.1333340000000p+4f, -0x1.0b851e0000000p+4f, -0x1.0451ec0000000p+4f, -0x1.fae1480000000p+3f, -0x1.edc2900000000p+3f, -0x1.e147ae0000000p+3f, -0x1.d570a40000000p+3f, -0x1.c9eb860000000p+3f, -0x1.beb8520000000p+3f, -0x1.b428f60000000p+3f, -0x1.a9eb860000000p+3f, -0x1.a000000000000p+3f, -0x1.96b8520000000p+3f, -0x1.8d70a40000000p+3f, -0x1.847ae20000000p+3f, -0x1.7bd70a0000000p+3f, -0x1.7333340000000p+3f, -0x1.6b33340000000p+3f, -0x1.6333340000000p+3f, -0x1.5b851e0000000p+3f, -0x1.5428f60000000p+3f, -0x1.4ccccc0000000p+3f, -0x1.4570a40000000p+3f, -0x1.3eb8520000000p+3f, -0x1.37ae140000000p+3f, -0x1.3147ae0000000p+3f, -0x1.2ae1480000000p+3f, -0x1.247ae20000000p+3f, -0x1.1e147a0000000p+3f, -0x1.1800000000000p+3f, -0x1.123d700000000p+3f, -0x1.0c7ae20000000p+3f, -0x1.06b8520000000p+3f, -0x1.0147ae0000000p+3f, -0x1.f70a3e0000000p+2f, -0x1.eccccc0000000p+2f, -0x1.e1eb860000000p+2f, -0x1.d7ae140000000p+2f, -0x1.cd70a40000000p+2f, -0x1.c3d70a0000000p+2f, -0x1.b9999a0000000p+2f, -0x1.b000000000000p+2f, -0x1.a666660000000p+2f, -0x1.9d70a40000000p+2f, -0x1.947ae20000000p+2f, -0x1.8b851e0000000p+2f, -0x1.828f5c0000000p+2f, -0x1.79999a0000000p+2f, -0x1.7147ae0000000p+2f, -0x1.6851ec0000000p+2f, -0x1.6000000000000p+2f, -0x1.57ae140000000p+2f, -0x1.5000000000000p+2f, -0x1.47ae140000000p+2f, -0x1.4000000000000p+2f, -0x1.3851ec0000000p+2f, -0x1.30a3d80000000p+2f, -0x1.28f5c20000000p+2f, -0x1.2147ae0000000p+2f, -0x1.1a3d700000000p+2f, -0x1.128f5c0000000p+2f, -0x1.0b851e0000000p+2f, -0x1.047ae20000000p+2f, -0x1.fae1480000000p+1f, -0x1.eccccc0000000p+1f, -0x1.e000000000000p+1f, -0x1.d1eb860000000p+1f, -0x1.c51eb80000000p+1f, -0x1.b70a3e0000000p+1f, -0x1.aa3d700000000p+1f, -0x1.9d70a40000000p+1f, -0x1.90a3d80000000p+1f, -0x1.83d70a0000000p+1f, -0x1.7851ec0000000p+1f, -0x1.6b851e0000000p+1f, -0x1.5eb8520000000p+1f, -0x1.5333340000000p+1f, -0x1.47ae140000000p+1f, -0x1.3c28f60000000p+1f, -0x1.2f5c280000000p+1f, -0x1.23d70a0000000p+1f, -0x1.1851ec0000000p+1f, -0x1.0e147a0000000p+1f, -0x1.028f5c0000000p+1f, -0x1.ee147a0000000p+0f, -0x1.d9999a0000000p+0f, -0x1.c28f5c0000000p+0f, -0x1.ae147a0000000p+0f, -0x1.970a3e0000000p+0f, -0x1.828f5c0000000p+0f, -0x1.6e147a0000000p+0f, -0x1.59999a0000000p+0f, -0x1.451eb80000000p+0f, -0x1.30a3d80000000p+0f, -0x1.1c28f60000000p+0f, -0x1.07ae140000000p+0f, -0x1.e666660000000p-1f, -0x1.bd70a40000000p-1f, -0x1.99999a0000000p-1f, -0x1.70a3d80000000p-1f, -0x1.4ccccc0000000p-1f, -0x1.23d70a0000000p-1f, -0x1.0000000000000p-1f, -0x1.b851ec0000000p-2f, -0x1.6666660000000p-2f, -0x1.1eb8520000000p-2f, -0x1.ae147a0000000p-3f, -0x1.1eb8520000000p-3f, -0x1.1eb8520000000p-4f};   /* données+0x12960 */
#endif /* R3_NATIVE */
