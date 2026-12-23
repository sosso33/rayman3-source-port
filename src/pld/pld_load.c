/*
 * pld_load.c — module PLD : chargement d'un niveau (zones de transition et du niveau, tables du moteur, textures,
 * persos du fixe, banques d'animations et de sons).
 * Globales : src/pld/globals.tsv (et celles des autres modules, déclarées ci-dessous).
 *
 * Le chargeur lit les zones avec un curseur : mots isolés (PLD_fn_ulReadLong / PLD_fn_pvReadPointer), blocs
 * décrits dans pld.h (PLD_tdst…), et structures incluses copiées avec les tailles de PLD_g_stBinaryInfo.
 *
 * EN: pld_load.c — PLD module: loading a level (transition and level areas, engine tables, textures, fix
 * characters, animation and sound banks).
 * Globals: src/pld/globals.tsv (and those of the other modules, declared below).
 *
 * The loader reads the areas with a cursor: isolated words (PLD_fn_ulReadLong / PLD_fn_pvReadPointer),
 * blocks described in pld.h (PLD_tdst…), and embedded structures copied with the sizes of
 * PLD_g_stBinaryInfo.
 */
#include "pld.h"
#include "../gli/gli.h"
#include "../vig/vig.h"
#include <stdint.h>

/* --- globales d'autres modules --- | EN: --- globals of other modules --- */
extern ubiU32 GAM_g_ulNbLevelsLoaded;
extern PLD_tdstLevelObjectList PLD_g_stLevelObjectList;
extern void *PLD_g_p_vFixMemory;
extern void *PLD_g_a_ulAnimBankSlotData[];
extern PLD_tdstBinaryInfo PLD_g_stBinaryInfo;
extern ubiU32 PLD_g_ulNbFixCharacters;
extern PLD_tdstFixCharacterPosition PLD_g_a_stFixCharacterPosition[];
extern void *PLD_g_a_p_stSavedTextures[];
extern ubiU32 PLD_g_a_ulSavedTextureChannel[];
extern char PLD_g_szActorSoundBank[];
extern ubiU32 PLD_g_ulFixChecksum;
extern ubiU32 PLD_g_ulEngineDataClass;
extern char *PLD_g_p_cLevelDate;
extern char *PLD_g_p_cLastFamilyAnimArea;
extern char PLD_g_szTransitSoundBank[];
extern char PLD_g_szFamilySoundBank[];
extern void *COL_g_p_vNbOctreeFaceStamps;
extern void *GAM_g_p_vUnknown278d10;

extern HIE_tdstSuperObject *GAM_g_hDynamicWorld;
extern HIE_tdstSuperObject *GAM_g_hInactiveDynamicWorld;
extern HIE_tdstSuperObject *GAM_g_hSectorWorld;
extern HIE_tdstSuperObject *IPO_g_hRootSuperObject;
extern HIE_tdstSuperObject *GAM_g_hTransitionDynamicWorld;
extern HIE_tdstSuperObject *GAM_g_hTransitionRootSuperObject;
extern HIE_tdstSuperObject *GAM_g_hTransitionInactiveDynamicWorld;
extern HIE_tdstSuperObject *GAM_g_hTransitionSectorWorld;
extern HIE_tdstSuperObject *GAM_g_hMainCharacter;
extern ubiS32 GAM_g_lNbTransitionCharacters;
extern HIE_tdstSuperObject *GAM_g_a_hTransitionCharacters[];
extern tdstViewportManagement *GAM_g_d_stTransitionViewportManagement;
extern void *GAM_g_a_pvTransitionList604[3];
extern struct CINE_tdstCineList_ *GAM_g_p_stTransitionCineList;
extern struct GAM_tdstSubMapPosition *GAM_g_p_stFirstSubMapPosition;
extern tdstAlways GAM_g_stAlways;
extern struct tdstObjectType GAM_g_stObjectTypes;
extern struct COL_tdstCollideObject *GAM_g_hZdxObject;
extern struct COL_tdstCollideObject *GAM_g_hStaticZdxObject;
extern ubiU8 GAM_g_bFreezeEngineAtReinit;
extern ubiU8 GAM_g_bAmbianceSoundActive;
extern void *GAM_g_p_stAmbianceBlockEvent;
extern ubiU8 IPO_g_ucNbRLITables;
extern ubiS32 *COL_g_d_lOctreeFaceStamp;
extern struct DEMO_tdstSOList *DEMO_g_p_stSOList;
extern SAI_tdstInternalStructure SAI_g_stInternalStructure;
extern VIG_tdstVignetteStructure VIG_g_stVignetteStructure;

extern GLI_tdstInternalGlobalValues *GLI_BIG_GLOBALS;
extern GLI_tdstTexture *GLI_g_p_stLightMapTexture;
extern GLI_tdstTexture *GLI_g_a_p_stTextures[];
extern ubiU32 GLI_g_a_ulTextureChannel[];
extern ubiU32 GLI_g_ulNbVisualMaterials;
extern void **GLI_g_d_hVisualMaterials;
extern ubiS32 GLI_g_lNbTransitionObjects;
extern ubiU8 *GLI_g_d_ucTransitionObjectsFlags;
extern GEO_tdstGeometricObject **GLI_g_d_p_stTransitionObjects;
extern void **GLI_g_d_p_vTransitionObjectsParams;
extern ubiS32 GLI_g_lNbGeometricInArray;
extern GEO_tdstGeometricObject **GLI_g_d_p_stGeometricArray;
extern ubiU8 *GLI_g_d_ucGeometricArrayFlags;

/* --- fonctions d'autres modules (fn_bLevelHasTransitionMemory, fn_bLevelHadTransitionMemory et
 *     GLI_vSignalCurrentMemoryChannel : prototypes de gli.h ; leur résultat n'est testé que sur 8 bits) ---
 * EN: --- functions of other modules (fn_bLevelHasTransitionMemory, fn_bLevelHadTransitionMemory and
 *     GLI_vSignalCurrentMemoryChannel: prototypes from gli.h; their result is only tested on 8 bits) --- */
void fn_vSetLevelHasTransitionMemory(ubiU8 bHas);
void HMU_fn_vInitNormalLevelMemory(ubiU32 ulSize);
void HMU_fn_vInitTempLevelMemory(ubiU32 ulSize);
void HMU_fn_vSetMemoriesInLevelMode(void);
ubiU8 HMU_fn_ucGetLevelNormalMemoryBlock(void);
void HMU_fn_vInitNormalTransition1Memory(ubiU32 ulSize);
void HMU_fn_vInitTempTransition1Memory(ubiU32 ulSize);
void HMU_fn_vInitNormalTransition2Memory(ubiU32 ulSize);
void HMU_fn_vInitTempTransition2Memory(ubiU32 ulSize);
void VIG_fn_vDisplayVignette(ubiU8 bDisplay);
void VIG_fn_vAddBarToVignette(void);
void VIG_fn_vAddToProgressBar(ubiU32 ulAdd);
void VIG_fn_vRefreshActualVignette(void);
void GLI_vUpdateInfoForLMOnTransparentFaces(GLI_tdstTexture *p_stTexture);
HIE_tdstSuperObject *HIE_fn_hForceGetSuperObjectNextBrother(HIE_tdstSuperObject *hSO);
void fn_v3dDataInitValueSAI(tdst3dData *p_st3dData);
ubiU8 SND_fn_bInitDataLoadSnd(const char *szName);
ubiU8 SND_fn_bLoadBank(const char *szBank);
void SND_fn_vFinishLoad(const char *szBank);
void *SND_fn_pstGetBlockEventFromId(ubiU32 ulId);
ubiU8 SND_fn_bDesInitDataLoadSnd(void);
char *fn_p_szGetLevelName(void);
ubiU8 fn_ucFindFamilyIdOfFamilyType(ubiS32 lFamilyType);
ACP_tdxBool GAM_fn_bIsFamilyToLoad(ubiU8 ucFamilyId);
void GAM_fn_vInitFamiliesToLoad(void);
void GAM_fn_vSetFamilyToLoad(tdstFamilyList *hFamily);
char *fn_szFindPersonalTypeNameOfPersonalType(ubiS32 lPersonalType);

#define PLD_C_ulLevelArea 1
#define PLD_C_lTextureTableLength 1024     /* GLI_g_a_p_stTextures, GLI_g_a_ulTextureChannel */
#define PLD_C_ulLevelNormalMemorySize 0x100000
#define PLD_C_ulLevelTempMemorySize 0x480000
#define PLD_C_ulTransitionNormalMemorySize 50000
#define PLD_C_ulTransitionTempMemorySize 102400
#define PLD_C_lVignetteNameOffset 1024      /* chemin de la vignette : seconde moitié de szVignetteName (supposé)
                                             * EN: loading picture path: second half of szVignetteName (assumed) */
#define PLD_C_lVignettePathLength 1024      /* _MAX_PATH de la couche Macdoze (260 sur PC)
                                             * EN: _MAX_PATH of the Macdoze layer (260 on PC) */
#define PLD_C_ucOptionalLoadSoundBank 0x01  /* tdstStandardGame.ucOptional : charger la banque de sons du perso
                                               (supposé ; le déchargement teste le bit 0x02)
                                               EN: tdstStandardGame.ucOptional: load the character's sound bank
                                               (assumed; unloading tests bit 0x02) */
#define PLD_C_ucFamilyPropertyLoaded 1      /* propriété de famille testée avant de charger ses animations
                                               (supposé, comme au déchargement)
                                               EN: family property tested before loading its animations
                                               (assumed, as on unloading) */
#define PLD_C_lAnimAreaHeaderSize 44     /* en-tête d'une zone de banque d'animations, sauté (date, supposé)
                                          * EN: header of an animation bank area, skipped (date, assumed) */
#define PLD_C_lFirstFixAnimBank 1           /* banques d'animations du fixe : 1 à 4
                                             * EN: animation banks of the fix: 1 to 4 */
#define PLD_C_lNbFixAnimBanks 4
/* Barre de progression de la vignette : position en 640 × 480, couleurs en 1/255
 * EN: Progress bar of the loading picture: position in 640 × 480, colors in 1/255 */
#define PLD_C_ulBarLeft 151
#define PLD_C_ulBarTop 412
#define PLD_C_ulBarRight 501
#define PLD_C_ulBarBottom 429
#define PLD_C_ulBarMaxValue 3

/* ===================================================================================================== *
 * Étapes du chargement
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Loading steps
 * ===================================================================================================== */

/* Niveau sans mémoire de transition au chargement précédent : restaure les liens de hiérarchie des objets de
 * PLD_g_stLevelObjectList mis de côté dans PLD_g_p_vFixMemory
 * EN: Level without transition memory at the previous loading: restores the hierarchy links of the objects of
 * PLD_g_stLevelObjectList set aside in PLD_g_p_vFixMemory */
static void PLD_fn_vRestoreLevelObjectLinks(void)
{
    HIE_tdstSuperObject *hSO;
    ubiU32 i;

    for (i = 0; i < PLD_g_stLevelObjectList.ulNumber; i++) {
        hSO = PLD_g_stLevelObjectList.a_hObject[i]->h_StandardGame->h_SuperObject;
        if (hSO != NULL)
            R3_MemMove(&hSO->hFirstElement, (char *)PLD_g_p_vFixMemory + i * PLD_C_ulSavedLinksSize,
                       PLD_C_ulSavedLinksSize);
    }
}

/* Zone de transition (chargée) : tables du moteur, vers les globales du monde courant si le niveau précédent
 * n'avait pas de mémoire de transition, sinon vers celles de la transition
 * EN: Transition area (loaded): engine tables, into the globals of the current world if the previous level had
 * no transition memory, otherwise into those of the transition */
static void PLD_fn_vReadTransitionArea(char *p_cCursor)
{
    PLD_tdstTransitionWorlds *p_stWorlds;
    PLD_tdstTransitionObjects *p_stObjects;

    if (!(ubiU8)fn_bLevelHadTransitionMemory()) {
        GAM_g_stEngineStructure.d_stViewportManagement = PLD_fn_pvReadPointer(&p_cCursor);
        PLD_M_vReadStructN(p_cCursor, GAM_g_stEngineStructure.a_pvList604, uwList604Size,
                           sizeof(GAM_g_stEngineStructure.a_pvList604));
        p_stWorlds = (PLD_tdstTransitionWorlds *)PLD_M_pvAtCursor(p_cCursor);
        GLI_g_p_stLightMapTexture = p_stWorlds->p_stLightMapTexture;
        GLI_BIG_GLOBALS->p_stTexture5a594 = p_stWorlds->p_stTexture5a594;
        GAM_g_hDynamicWorld = p_stWorlds->hDynamicWorld;
        IPO_g_hRootSuperObject = p_stWorlds->hRootSuperObject;
        GAM_g_hTransitionDynamicWorld = p_stWorlds->hTransitionDynamicWorld;
        GAM_g_hInactiveDynamicWorld = p_stWorlds->hInactiveDynamicWorld;
    } else {
        GAM_g_d_stTransitionViewportManagement = PLD_fn_pvReadPointer(&p_cCursor);
        PLD_M_vReadStructN(p_cCursor, GAM_g_a_pvTransitionList604, uwList604Size, 3 * sizeof(void *));
        p_stWorlds = (PLD_tdstTransitionWorlds *)PLD_M_pvAtCursor(p_cCursor);
        GLI_g_p_stLightMapTexture = p_stWorlds->p_stLightMapTexture;
        GLI_BIG_GLOBALS->p_stTexture5a594 = p_stWorlds->p_stTexture5a594;
        GAM_g_hTransitionRootSuperObject = p_stWorlds->hRootSuperObject;
        GAM_g_hTransitionDynamicWorld = p_stWorlds->hTransitionDynamicWorld;
        GAM_g_hTransitionInactiveDynamicWorld = p_stWorlds->hInactiveDynamicWorld;
    }
    p_cCursor += PLD_M_lFileSizeOf(PLD_tdstTransitionWorlds);
    p_stObjects = (PLD_tdstTransitionObjects *)PLD_M_pvAtCursor(p_cCursor);
    GLI_g_lNbTransitionObjects = p_stObjects->lNbObjects;
    GLI_g_d_ucTransitionObjectsFlags = p_stObjects->d_ucFlags;
    GLI_g_d_p_stTransitionObjects = p_stObjects->d_p_stObjects;
    GLI_g_d_p_vTransitionObjectsParams = p_stObjects->d_p_vParams;
}

/* Affiche la vignette de chargement et prépare sa barre de progression
 * EN: Displays the loading picture and prepares its progress bar */
static void PLD_fn_vShowLoadingVignette(char *szVignette)
{
    VIG_tdstVignetteStructure *p_stVig = &VIG_g_stVignetteStructure;
    ubiS32 lWidth, lHeight;
    ubiS32 l;

    VIG_fn_vLoadVignetteInStructure(szVignette);
    VIG_fn_vDisplayVignette(1);
    lWidth = p_stVig->lWidth;
    lHeight = p_stVig->lHeight;
    p_stVig->stBarOutlineColor.xR = 0.0f;
    p_stVig->stBarOutlineColor.xG = 0.0f;
    p_stVig->stBarOutlineColor.xB = 0.0f;
    p_stVig->stBarOutlineColor.xA = 0.5882353186607361f;        /* 150 / 255 */
    p_stVig->stBarInsideColor.xR = 0.0f;
    p_stVig->stBarInsideColor.xG = 0.0f;
    p_stVig->stBarInsideColor.xB = 0.0f;
    p_stVig->stBarInsideColor.xA = 0.0f;
    for (l = VIG_C_lCornerTopLeft; l <= VIG_C_lCornerTopRight; l++) {
        p_stVig->a_stBarCornerColor[l].xR = 0.1921568661928177f; /* 49 / 255 */
        p_stVig->a_stBarCornerColor[l].xG = 0.5843137502670288f; /* 149 / 255 */
        p_stVig->a_stBarCornerColor[l].xB = 0.7450980544090271f; /* 190 / 255 */
        p_stVig->a_stBarCornerColor[l].xA = 0.0f;
    }
    for (l = VIG_C_lCornerBottomLeft; l <= VIG_C_lCornerBottomRight; l++) {
        p_stVig->a_stBarCornerColor[l].xR = 0.13725490868091583f; /* 35 / 255 */
        p_stVig->a_stBarCornerColor[l].xG = 0.2705882489681244f;  /* 69 / 255 */
        p_stVig->a_stBarCornerColor[l].xB = 0.30980393290519714f; /* 79 / 255 */
        p_stVig->a_stBarCornerColor[l].xA = 0.0f;
    }
    p_stVig->ulBarDrawnPos = 0;
    p_stVig->ulBarCurrentValue = 0;
    /* produits sur 32 bits, divisions non signées | EN: 32-bit products, unsigned divisions */
    p_stVig->ulBarLeft = (ubiU32)(lWidth * (ubiS32)PLD_C_ulBarLeft) / 640;
    p_stVig->ulBarTop = (ubiU32)(lHeight * (ubiS32)PLD_C_ulBarTop) / 480;
    p_stVig->ulBarRight = (ubiU32)(lWidth * (ubiS32)PLD_C_ulBarRight) / 640;
    p_stVig->ulBarBottom = (ubiU32)(lHeight * (ubiS32)PLD_C_ulBarBottom) / 480;
    p_stVig->ulBarMaxValue = PLD_C_ulBarMaxValue;
    p_stVig->ulBarAccumulatedValue = 0;
    VIG_fn_vAddBarToVignette();
    p_stVig->bLoaded = 1;
    VIG_fn_vAddToProgressBar(1);
    VIG_fn_vRefreshActualVignette();
}

/* Table des textures : les ulNbFixTextures premières restent (fixe), les autres sont lues dans la zone, puis
 * leurs canaux mémoire (ceux des deux blocs de transition deviennent le bloc de transition à venir)
 * EN: Texture table: the first ulNbFixTextures stay (fix), the others are read in the area, then their memory
 * channels (those of the two transition blocks become the upcoming transition block) */
static void PLD_fn_vReadTextures(char **p_pcCursor)
{
    ubiU32 ulNbFixTextures;
    ubiU32 ulChannel;
    ubiU8 ucTransitionBlock;
    ubiU32 i;

    ulNbFixTextures = PLD_fn_ulReadLong(p_pcCursor);
    for (i = ulNbFixTextures; i < PLD_C_lTextureTableLength; i++)
        GLI_g_a_p_stTextures[i] = NULL;
    for (i = ulNbFixTextures; i < PLD_C_lTextureTableLength; i++)
        GLI_g_a_p_stTextures[i] = PLD_fn_pvReadPointer(p_pcCursor);
    if (fn_lGetTransitionBloc() == 1)
        ucTransitionBlock = HMU_fn_ucGetTransition2NormalMemoryBlock();
    else
        ucTransitionBlock = HMU_fn_ucGetTransition1NormalMemoryBlock();
    for (i = ulNbFixTextures; i < PLD_C_lTextureTableLength; i++) {
        ulChannel = PLD_fn_ulReadLong(p_pcCursor);
        if (ulChannel == HMU_fn_ucGetTransition1NormalMemoryBlock() ||
            ulChannel == HMU_fn_ucGetTransition2NormalMemoryBlock())
            GLI_g_a_ulTextureChannel[i] = ucTransitionBlock;
        else
            GLI_g_a_ulTextureChannel[i] = ulChannel;
    }
}

/* Mondes du niveau : vers la transition si le niveau précédent avait une mémoire de transition ; sinon, avec
 * une mémoire de transition, seul le monde des secteurs est pris
 * EN: Worlds of the level: to the transition if the previous level had a transition memory; otherwise, with a
 * transition memory, only the sector world is taken */
static void PLD_fn_vReadLevelWorlds(char **p_pcCursor)
{
    PLD_tdstLevelWorlds *p_stWorlds = (PLD_tdstLevelWorlds *)PLD_M_pvAtCursor(*p_pcCursor);

    if ((ubiU8)fn_bLevelHadTransitionMemory()) {
        GAM_g_hTransitionSectorWorld = p_stWorlds->hSectorWorld;
    } else if (!(ubiU8)fn_bLevelHasTransitionMemory()) {
        IPO_g_hRootSuperObject = p_stWorlds->hRootSuperObject;
        GAM_g_hDynamicWorld = p_stWorlds->hDynamicWorld;
        GAM_g_hInactiveDynamicWorld = p_stWorlds->hInactiveDynamicWorld;
        GAM_g_hSectorWorld = p_stWorlds->hSectorWorld;
    } else {
        GAM_g_hSectorWorld = p_stWorlds->hSectorWorld;
    }
    *p_pcCursor += PLD_M_lFileSizeOf(PLD_tdstLevelWorlds);
}

/* Persos du fixe : super-objet, matrice initiale, drapeaux et transparence
 * EN: Fix characters: superobject, initial matrix, flags and transparency */
static void PLD_fn_vReadFixCharacters(char **p_pcCursor)
{
    PLD_tdstFixCharacterPosition *p_stEntry;
    PLD_tdstFixCharacterTail *p_stTail;
    ubiU32 i;

    DEMO_g_p_stSOList = PLD_fn_pvReadPointer(p_pcCursor);
    PLD_g_ulNbFixCharacters = PLD_fn_ulReadLong(p_pcCursor);
    for (i = 0; i < PLD_g_ulNbFixCharacters; i++) {
        p_stEntry = &PLD_g_a_stFixCharacterPosition[i];
        p_stEntry->hSuperObject = PLD_fn_pvReadPointer(p_pcCursor);
        PLD_M_vReadStruct(*p_pcCursor, &p_stEntry->stMatrix, uwTransformationSize);
        p_stTail = (PLD_tdstFixCharacterTail *)PLD_M_pvAtCursor(*p_pcCursor);
        p_stEntry->ulFlags = p_stTail->ulFlags;
        p_stEntry->ucTransparency = p_stTail->ucTransparency;
        *p_pcCursor += PLD_M_lFileSizeOf(PLD_tdstFixCharacterTail);
    }
}

/* Remet chaque perso du fixe à sa matrice initiale, ses drapeaux et sa transparence. Un super-objet qui n'est
 * pas un perso donnerait un objet moteur nul, lu quand même (forme de la macro de l'original).
 * EN: Puts each fix character back to its initial matrix, its flags and its transparency. A superobject that is
 * not a character would give a null engine object, read anyway (form of the original's macro). */
static void PLD_fn_vApplyFixCharacterPositions(void)
{
    PLD_tdstFixCharacterPosition *p_stEntry;
    HIE_tdstSuperObject *hSO;
    tdstEngineObject *p_stEngineObject;
    ubiU8 ucTransparency;
    ubiU32 i;

    for (i = 0; i < PLD_g_ulNbFixCharacters; i++) {
        p_stEntry = &PLD_g_a_stFixCharacterPosition[i];
        R3_MemMove(&M_hEngineObject(p_stEntry->hSuperObject)->h_3dData->stGLIObjectMatrix, &p_stEntry->stMatrix,
                   sizeof(MAT_tdstTransformation));
        p_stEntry->hSuperObject->ulFlags = p_stEntry->ulFlags;
        p_stEntry->hSuperObject->fTransparenceLevel = (MTH_tdxReal)p_stEntry->ucTransparency;
        hSO = p_stEntry->hSuperObject;
        ucTransparency = p_stEntry->ucTransparency;
        p_stEngineObject = (hSO->ulTypeOfLinkedObject == HIE_C_ulActor) ? M_hEngineObject(hSO) : NULL;
        p_stEngineObject->h_3dData->ucTransparency = ucTransparency;
    }
}

/* Retire hSO de son père et l'ajoute en dernier fils de hFather (forme en ligne de l'original)
 * EN: Removes hSO from its parent and adds it as last child of hFather (inline form of the original) */
static void PLD_fn_vMoveToLastChild(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hFather)
{
    if (hSO->hNextBrother != NULL)
        hSO->hNextBrother->hPrevBrother = hSO->hPrevBrother;
    if (hSO->hPrevBrother != NULL)
        hSO->hPrevBrother->hNextBrother = hSO->hNextBrother;
    if (hSO->hFather != NULL) {
        hSO->hFather->lNumberOfElements--;
        if (hSO->hFather->hFirstElement == hSO)
            hSO->hFather->hFirstElement = hSO->hNextBrother;
        if (hSO->hFather->hLastElement == hSO)
            hSO->hFather->hLastElement = hSO->hPrevBrother;
    }
    hSO->hPrevBrother = NULL;
    hSO->hFather = NULL;
    hSO->hNextBrother = NULL;
    hSO->hPrevBrother = hFather->hLastElement;
    hSO->hFather = hFather;
    if (hFather->hFirstElement == NULL)
        hFather->hFirstElement = hSO;
    else
        hFather->hLastElement->hNextBrother = hSO;
    hFather->hLastElement = hSO;
    hFather->lNumberOfElements++;
}

/* Entrée dans la transition : les persos du monde dynamique passent dans celui de la transition (et sont
 * notés dans GAM_g_a_hTransitionCharacters), qui devient le monde dynamique. Le frère suivant est demandé même
 * après le dernier, comme l'original.
 * EN: Entry into the transition: the characters of the dynamic world move into that of the transition (and are
 * noted in GAM_g_a_hTransitionCharacters), which becomes the dynamic world. The next sibling is requested
 * even after the last one, like the original. */
static void PLD_fn_vMoveCharactersToTransitionWorld(void)
{
    HIE_tdstSuperObject *hSO;
    HIE_tdstSuperObject *hNext;
    HIE_tdstSuperObject *hTransitionWorld;

    GAM_g_lNbTransitionCharacters = 0;
    hSO = GAM_g_hDynamicWorld->hFirstElement;
    hNext = HIE_fn_hForceGetSuperObjectNextBrother(hSO);
    while (hSO != NULL) {
        if (hSO->ulTypeOfLinkedObject == HIE_C_ulActor) {
            hTransitionWorld = GAM_g_hTransitionDynamicWorld;
            GAM_g_a_hTransitionCharacters[GAM_g_lNbTransitionCharacters++] = hSO;
            PLD_fn_vMoveToLastChild(hSO, hTransitionWorld);
        }
        hSO = hNext;
        hNext = HIE_fn_hForceGetSuperObjectNextBrother(hNext);
    }
    GAM_g_hDynamicWorld = GAM_g_hTransitionDynamicWorld;
}

/* Niveau à mémoire de transition après un niveau qui en avait une : les persos du fixe dont le cerveau n'est
 * pas actif pendant la transition reprennent leur matrice initiale ; valeurs SAI de leurs données 3D
 * réinitialisées
 * EN: Level with transition memory after a level that had one: the fix characters whose brain is not active
 * during the transition get back their initial matrix; SAI values of their 3D data reinitialized */
static void PLD_fn_vResetFixCharactersAfterTransition(void)
{
    PLD_tdstFixCharacterPosition *p_stEntry;
    tdstEngineObject *p_stEngineObject;
    tdstBrain *p_stBrain;
    ubiU32 i;

    for (i = 0; i < PLD_g_ulNbFixCharacters; i++) {
        p_stEntry = &PLD_g_a_stFixCharacterPosition[i];
        p_stEngineObject = M_hEngineObject(p_stEntry->hSuperObject);
        p_stBrain = p_stEngineObject->h_Brain;
        if (p_stBrain != NULL && !p_stBrain->bActiveDuringTransition)
            R3_MemMove(&p_stEngineObject->h_3dData->stGLIObjectMatrix, &p_stEntry->stMatrix,
                       sizeof(MAT_tdstTransformation));
        fn_v3dDataInitValueSAI(M_hEngineObject(PLD_g_a_stFixCharacterPosition[i].hSuperObject)->h_3dData);
    }
}

/* Banques de sons et d'animations des familles chargées, puis banques de sons des acteurs du monde dynamique
 * EN: Sound and animation banks of the loaded families, then sound banks of the actors of the dynamic world */
static void PLD_fn_vLoadFamiliesAndActors(void)
{
    char szAnimName[32];
    tdstFamilyList *hFamily;
    HIE_tdstSuperObject *hSO;
    char *p_cArea;
    ubiU8 ucId;
    ubiU8 ucBank;

    for (hFamily = GAM_g_stEngineStructure.hFirstFamily; hFamily != NULL; hFamily = hFamily->hNextBrother) {
        if (!fn_bGetFamilyProperty(hFamily, PLD_C_ucFamilyPropertyLoaded))
            continue;
        ucId = fn_ucFindFamilyIdOfFamilyType(hFamily->otObjectFamilyType);
        if (PLD_g_a_ulAnimBankSlotData[(PLD_C_lNbBankSlots - 1) * PLD_C_lMaxAnimBanks + hFamily->ucStorageBank] == 0)
            GAM_fn_bIsFamilyToLoad(ucId);   /* résultat ignoré | EN: result ignored */
    }
    GAM_fn_vInitFamiliesToLoad();
    for (hFamily = GAM_g_stEngineStructure.hFirstFamily; hFamily != NULL; hFamily = hFamily->hNextBrother) {
        if (fn_bGetFamilyProperty(hFamily, PLD_C_ucFamilyPropertyLoaded))
            GAM_fn_vSetFamilyToLoad(hFamily);
    }
    for (hFamily = GAM_g_stEngineStructure.hFirstFamily; hFamily != NULL; hFamily = hFamily->hNextBrother) {
        if (!fn_bGetFamilyProperty(hFamily, PLD_C_ucFamilyPropertyLoaded))
            continue;
        ucId = fn_ucFindFamilyIdOfFamilyType(hFamily->otObjectFamilyType);
        if (PLD_g_a_ulAnimBankSlotData[(PLD_C_lNbBankSlots - 1) * PLD_C_lMaxAnimBanks + hFamily->ucStorageBank] != 0)
            continue;
        if (!GAM_fn_bIsFamilyToLoad(ucId))
            continue;
        sprintf(szAnimName, "Anim\\ani%d", ucId);
        ucBank = hFamily->ucStorageBank;
        p_cArea = PLD_fn_pcLoadAreaOf(ucBank + PLD_C_ulFirstFamilyArea, szAnimName);
        if (p_cArea != NULL) {
            PLD_g_p_cLastFamilyAnimArea = p_cArea;
            p_cArea += PLD_C_lAnimAreaHeaderSize;
            PLD_fn_vReadAnimationsBanks(&p_cArea, ucBank, 1);
        }
        sprintf(PLD_g_szFamilySoundBank, "%d", ucId);
        SND_fn_bLoadBank(PLD_g_szFamilySoundBank);
    }

    for (hSO = GAM_g_hDynamicWorld->hFirstElement; hSO != NULL; hSO = hSO->hNextBrother) {
        if (hSO->ulTypeOfLinkedObject != HIE_C_ulActor)
            continue;
        if (!(M_hStdGame(hSO)->ucOptional & PLD_C_ucOptionalLoadSoundBank))
            continue;
        ucId = fn_ucFindPersonalIdOfPersonalType(M_hStdGame(hSO)->otObjectPersonalType);
        printf("dyn. inst. %s (%3d) \n", fn_szFindPersonalTypeNameOfPersonalType(M_hStdGame(hSO)->otObjectPersonalType),
               ucId);
        if (GAM_fn_bIsActorToLoad(ucId)) {
            printf("loading !\n");
            sprintf(PLD_g_szActorSoundBank + 1, "%d", ucId);
            SND_fn_bLoadBank(PLD_g_szActorSoundBank);
        }
    }
}

/* ===================================================================================================== *
 * Matériaux après le chargement binaire (module GLI ; rangé ici : seul le chargeur l'appelle)
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Materials after the binary loading (GLI module; placed here: only the loader calls it)
 * ===================================================================================================== */

#define GLI_C_ucScrollRotate 0x08             /* c_Flags : rotation des coordonnées de texture (supposé)
                                               * EN: c_Flags: rotation of texture coordinates (assumed) */
#define GLI_C_ucNextStageUsed 0x40            /* c_Flags : l'étage suivant est utilisé (supposé)
                                               * EN: c_Flags: the next stage is used (assumed) */
#define GLI_C_xPi 3.1415927410125732f

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature.
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation. */
static ubiU32 PLD_fn_ulFloatToU32(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* 0x176f10 — convertit le défilement des étages de texture lus dans le fichier : vitesses U et V (xPosU, xPosV),
 * angle en demi-tours (xSinAngle) ; les champs « courants » du fichier disent si c'est un décalage fixe (0) ou un
 * défilement (non nul). Les étages sont parcourus tant que le précédent signale un étage suivant (au plus 4).
 * EN: converts the scrolling of the texture stages read in the file: U and V speeds (xPosU, xPosV), angle in
 * half-turns (xSinAngle); the "current" fields of the file say whether it is a fixed offset (0) or a
 * scrolling (nonzero). The stages are traversed as long as the previous one signals a next stage (at most
 * 4). */
void fn_vInitMaterialAfterBinaryLoad(GLI_tdstMaterial *p_stMaterial)
{
    GLI_tdstMultiTextureMaterial *p_stStage;
    MTH_tdxReal xSpeedU, xSpeedV, xAngle;
    ubiU32 ulScrollU, ulScrollV, ulRotate;
    MTH_tdxReal xSin;
    ubiS32 l;

    for (l = 0; l < GLI_C_lNbMaxTextureStages; l++) {
        p_stStage = &p_stMaterial->a_stMultiMaterial[l];
        xSpeedU = p_stStage->xPosU;
        ulScrollU = PLD_fn_ulFloatToU32(p_stStage->xCurrentPosU);
        xSpeedV = p_stStage->xPosV;
        ulScrollV = PLD_fn_ulFloatToU32(p_stStage->xCurrentPosV);
        ulRotate = PLD_fn_ulFloatToU32(p_stStage->xCosAngle);
        xAngle = p_stStage->xSinAngle;
        p_stStage->xPosU = 0.0f;
        p_stStage->xCurrentPosU = 0.0f;
        p_stStage->xPosV = 0.0f;
        p_stStage->xCurrentPosV = 0.0f;
        p_stStage->xCosAngle = 1.0f;
        p_stStage->xSinAngle = 0.0f;
        if (xSpeedU != 0.0f) {
            if ((MTH_tdxReal)ulScrollU != 0.0f)
                p_stStage->c_Flags |= GLI_C_ucScrollU;
            else
                p_stStage->c_Flags |= GLI_C_ucShift;
            p_stStage->xCurrentPosU = xSpeedU;
            p_stStage->xPosU = xSpeedU;
        }
        if (xSpeedV != 0.0f) {
            if ((MTH_tdxReal)ulScrollV != 0.0f)
                p_stStage->c_Flags |= GLI_C_ucScrollV;
            else
                p_stStage->c_Flags |= GLI_C_ucShift;
            p_stStage->xCurrentPosV = xSpeedV;
            p_stStage->xPosV = xSpeedV;
        }
        if (xAngle != 0.0f) {
            xAngle *= GLI_C_xPi;
            xSin = (MTH_tdxReal)sin((double)xAngle);
            p_stStage->xSinAngle = xSin;
            if (xSin != 0.0f) {
                if ((MTH_tdxReal)ulRotate != 0.0f) {
                    /* rotation continue : angle et angle double | EN: continuous rotation: angle and double angle */
                    p_stStage->xCurrentCosAngle = 1.0f;
                    p_stStage->xCurrentSinAngle = 0.0f;
                    p_stStage->xCosAngle = (MTH_tdxReal)cos((double)xAngle);
                    p_stStage->xSinAngle = (MTH_tdxReal)sin((double)xAngle);
                    xAngle *= 2.0f;
                    p_stStage->xCosDoubleAngle = (MTH_tdxReal)cos((double)xAngle);
                    p_stStage->xSinDoubleAngle = (MTH_tdxReal)sin((double)xAngle);
                    p_stStage->c_Flags |= GLI_C_ucScrollRotate;
                } else {
                    /* rotation fixe | EN: fixed rotation */
                    p_stStage->xCosAngle = (MTH_tdxReal)cos((double)xAngle);
                    p_stStage->xCurrentCosAngle = p_stStage->xCosAngle;
                    p_stStage->xCurrentSinAngle = p_stStage->xSinAngle;
                    p_stStage->c_Flags |= GLI_C_ucShift;
                }
            }
        }
        if (!(p_stStage->c_Flags & GLI_C_ucNextStageUsed))
            break;
    }
}

/* ===================================================================================================== *
 * Chargement du niveau
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Loading the level
 * ===================================================================================================== */

/* 0x160bb0 — charge le niveau szLevelName : zone de transition (si elle existe) et zone du niveau, tables du
 * moteur, vignette, textures, persos du fixe, banques d'animations et de sons, événements sonores
 * EN: loads level szLevelName: transition area (if it exists) and level area, engine tables, loading picture,
 * textures, fix characters, animation and sound banks, sound events */
void PLD_fn_vLoadLevel(char *szLevelName)
{
    char szMessage[256];
    char szTransitionBank[1024];
    char szLevelBank[1024];
    char *p_cTransition;
    char *p_cLevel;
    char *p_cCursor;
    char *p_cAnimBanks;
    PLD_tdstLevelHeader *p_stHeader;
    PLD_tdstLevelCharacters *p_stCharacters;
    PLD_tdstLevelMisc *p_stMisc;
    PLD_tdstLevelTransitionObjects *p_stObjects;
    ubiU32 ulAmbianceId;
    ubiU32 ulNbTransitionEvents;
    ubiU32 ulNbEvents;
    ubiU32 *d_ulEventOffsets;
    PLD_tduSoundEventSlot *p_uSlot;
    ubiU32 i;

    GAM_g_ulNbLevelsLoaded++;
    if (!(ubiU8)fn_bLevelHadTransitionMemory())
        PLD_fn_vRestoreLevelObjectLinks();
    GAM_g_hTransitionDynamicWorld = NULL;
    GAM_g_hTransitionRootSuperObject = NULL;
    GLI_g_d_ucGeometricArrayFlags = GLI_g_d_ucTransitionObjectsFlags;
    GLI_g_d_p_stGeometricArray = GLI_g_d_p_stTransitionObjects;
    GAM_g_hTransitionInactiveDynamicWorld = NULL;
    GLI_g_lNbGeometricInArray = GLI_g_lNbTransitionObjects;

    /* zone de transition | EN: transition area */
#ifdef R3_NATIVE
    /* le chargeur natif traduit le niveau et sa transition ensemble : nom du niveau donné d'avance à MNC
     * EN: the native loader translates the level and its transition together: level name given to MNC in advance */
    MNC_fn_vSetLevelAreaName(PLD_szLocationFromAreaId(PLD_C_ulLevelArea, szLevelName));
#endif
    p_cTransition = PLD_fn_pcLoadAreaOf(PLD_C_ulTransition1Area, szLevelName);
    if (p_cTransition != NULL) {
        fn_vSetLevelHasTransitionMemory(1);
        PLD_fn_vReadTransitionArea(p_cTransition);
    } else {
        fn_vSetLevelHasTransitionMemory(0);
    }

    /* zone du niveau : en-tête, mémoires | EN: level area: header, memories */
    p_cLevel = PLD_fn_pcLoadAreaOf(PLD_C_ulLevelArea, szLevelName);
    p_stHeader = (PLD_tdstLevelHeader *)p_cLevel;
    if (p_stHeader->ulFixChecksum != PLD_g_ulFixChecksum)
        printf("level checksum doesn't match with fix checksum !!!\n");
    if (p_stHeader->ulDataClass != PLD_g_ulEngineDataClass) {
        sprintf(szMessage, "level data class (%08x) does not match engine class (%08x)", p_stHeader->ulDataClass,
                PLD_g_ulEngineDataClass);
        MessageBoxA(NULL, szMessage, "error", 0);
    }
    PLD_g_p_cLevelDate = p_stHeader->a_cDate;
    HMU_fn_vInitNormalLevelMemory(PLD_C_ulLevelNormalMemorySize);
    HMU_fn_vSetMemoriesInLevelMode();
    GLI_vSignalCurrentMemoryChannel(HMU_fn_ucGetLevelNormalMemoryBlock());
    HMU_fn_vInitTempLevelMemory(PLD_C_ulLevelTempMemorySize);   /* p_stHeader->ulTempMemorySize ignoré
                                                                 * EN: p_stHeader->ulTempMemorySize ignored */
    if (p_stHeader->bTransitionMemory != 0) {
        if (fn_lGetTransitionBloc() == 1) {
            HMU_fn_vInitNormalTransition2Memory(PLD_C_ulTransitionNormalMemorySize);
            HMU_fn_vInitTempTransition2Memory(PLD_C_ulTransitionTempMemorySize);
        } else {
            HMU_fn_vInitNormalTransition1Memory(PLD_C_ulTransitionNormalMemorySize);
            HMU_fn_vInitTempTransition1Memory(PLD_C_ulTransitionTempMemorySize);
        }
    }
    p_cCursor = p_cLevel + PLD_M_lFileSizeOf(PLD_tdstLevelHeader);

    /* vignette | EN: loading picture */
#ifndef R3_NATIVE
    PLD_fn_vCopyBlock(&VIG_g_stVignetteStructure.szVignetteName[PLD_C_lVignetteNameOffset], p_cCursor,
                      (ubiS32)PLD_g_stBinaryInfo.uwCharSize * PLD_C_lVignettePathLength);
    p_cCursor += (ubiS32)PLD_g_stBinaryInfo.uwCharSize * PLD_C_lVignettePathLength;
#else
    /* chemin de 1 024 octets (Mac) ou 260 (PC) selon les données
     * EN: path of 1,024 bytes (Mac) or 260 (PC) depending on the data */
    PLD_fn_vCopyBlock(&VIG_g_stVignetteStructure.szVignetteName[PLD_C_lVignetteNameOffset], p_cCursor,
                      (ubiS32)PLD_g_stBinaryInfo.uwCharSize * (ubiS32)R3N_fn_ulLevelPathSize());
    p_cCursor += (ubiS32)PLD_g_stBinaryInfo.uwCharSize * (ubiS32)R3N_fn_ulLevelPathSize();
#endif
    if (!(ubiU8)fn_bLevelHadTransitionMemory())
        PLD_fn_vShowLoadingVignette(&VIG_g_stVignetteStructure.szVignetteName[PLD_C_lVignetteNameOffset]);

    GAM_g_bFreezeEngineAtReinit = (ubiU8)PLD_fn_ulReadLong(&p_cCursor);

    /* textures (celles du niveau précédent mises de côté pendant une transition)
     * EN: textures (those of the previous level set aside during a transition) */
    if (fn_bDoTransition()) {
        R3_MemMove(PLD_g_a_p_stSavedTextures, GLI_g_a_p_stTextures, PLD_C_lTextureTableLength * sizeof(void *));
        R3_MemMove(PLD_g_a_ulSavedTextureChannel, GLI_g_a_ulTextureChannel,
                   PLD_C_lTextureTableLength * sizeof(ubiU32));
    }
    PLD_fn_vReadTextures(&p_cCursor);
    if (!(ubiU8)fn_bLevelHasTransitionMemory())
        GLI_g_p_stLightMapTexture = PLD_fn_pvReadPointer(&p_cCursor);
    if (!(ubiU8)fn_bLevelHasTransitionMemory())
        GLI_BIG_GLOBALS->p_stTexture5a594 = PLD_fn_pvReadPointer(&p_cCursor);
    GLI_vUpdateInfoForLMOnTransparentFaces(GLI_g_p_stLightMapTexture);

    /* mondes, tables du moteur | EN: worlds, engine tables */
    PLD_fn_vReadLevelWorlds(&p_cCursor);
    GAM_g_p_stFirstSubMapPosition = PLD_fn_pvReadPointer(&p_cCursor);
    PLD_M_vReadStruct(p_cCursor, &GAM_g_stAlways, uwAlwaysSize);
    #ifndef R3_NATIVE
    PLD_M_vReadStruct(p_cCursor, &GAM_g_stObjectTypes, uwObjectTypesSize);
#else
    {   /* tdstObjectType (src/ai_engine/objects.c) : trois ancres (premier, dernier, nombre)
         * EN: tdstObjectType (src/ai_engine/objects.c): three anchors (first, last, count) */
        typedef struct { void *hFirst; void *hLast; ubiS32 lNumber; } PLD_tdstNativeAnchor;
        PLD_M_vReadStructN(p_cCursor, &GAM_g_stObjectTypes, uwObjectTypesSize, 3 * sizeof(PLD_tdstNativeAnchor));
    }
#endif
    p_stCharacters = (PLD_tdstLevelCharacters *)PLD_M_pvAtCursor(p_cCursor);
    GAM_g_p_vUnknown278d10 = p_stCharacters->p_vUnknown00;
    GAM_g_hMainCharacter = p_stCharacters->hMainCharacter;
    GAM_g_hZdxObject = p_stCharacters->hZdxObject;
    GAM_g_hStaticZdxObject = p_stCharacters->hStaticZdxObject;
    p_cCursor += PLD_M_lFileSizeOf(PLD_tdstLevelCharacters);
    if (!(ubiU8)fn_bLevelHasTransitionMemory())
        GAM_g_stEngineStructure.d_stViewportManagement = PLD_fn_pvReadPointer(&p_cCursor);
    p_cCursor += PLD_g_stBinaryInfo.uwSkippedListSize;
    PLD_M_vReadStructN(p_cCursor, &GAM_g_stEngineStructure.hFirstFamily, uwFamilyListSize,
                       sizeof(tdstAnchorToFamilyList));
    PLD_M_vReadStructN(p_cCursor, &GAM_g_stEngineStructure.hFirstAlwaysActiveCharacter, uwAlwaysActiveListSize,
                       sizeof(tdstAnchorToAlwaysActiveCharacter));
    if (!(ubiU8)fn_bLevelHasTransitionMemory())
        PLD_M_vReadStructN(p_cCursor, GAM_g_stEngineStructure.a_pvList604, uwList604Size,
                           sizeof(GAM_g_stEngineStructure.a_pvList604));
    if ((ubiU8)fn_bLevelHadTransitionMemory())
        (void)PLD_fn_pvReadPointer(&p_cCursor);     /* caméra de mise au point ignorée | EN: debug camera ignored */
    else
        GAM_g_stEngineStructure.hDebugCamera = PLD_fn_pvReadPointer(&p_cCursor);

    p_stMisc = (PLD_tdstLevelMisc *)PLD_M_pvAtCursor(p_cCursor);
    GAM_g_stEngineStructure.ulUnknown1b40 = p_stMisc->ulUnknown1b40;
    GAM_g_stEngineStructure.ulNbSOL = p_stMisc->ulNbSOL;
    GAM_g_stEngineStructure.d_p_stSOL = p_stMisc->d_p_stSOL;
    GAM_g_p_stTransitionCineList = p_stMisc->p_stTransitionCineList;
    GAM_g_stEngineStructure.ucUnknown1b35 = p_stMisc->ucUnknown1b35;
    IPO_g_ucNbRLITables = p_stMisc->ucNbRLITables;
    COL_g_d_lOctreeFaceStamp = p_stMisc->d_lOctreeFaceStamp;
    COL_g_p_vNbOctreeFaceStamps = (void *)(uintptr_t)p_stMisc->ulNbOctreeFaceStamps;
    GAM_g_hZdxObject = p_stMisc->hZdxObject;
    GAM_g_hStaticZdxObject = p_stMisc->hStaticZdxObject;
    d_ulEventOffsets = p_stMisc->d_ulSoundEventOffsets;
    ulNbTransitionEvents = p_stMisc->ulNbTransitionSoundEvents;
    ulNbEvents = p_stMisc->ulNbLevelSoundEvents + ulNbTransitionEvents;
    ulAmbianceId = p_stMisc->ulAmbianceSoundEventId;
    p_cCursor += PLD_M_lFileSizeOf(PLD_tdstLevelMisc);
    PLD_M_vReadStruct(p_cCursor, &SAI_g_stInternalStructure, uwSaiInternalSize);

    if (!(ubiU8)fn_bLevelHasTransitionMemory()) {
        p_stObjects = (PLD_tdstLevelTransitionObjects *)PLD_M_pvAtCursor(p_cCursor);
        GLI_g_lNbTransitionObjects = p_stObjects->lNbObjects;
        GLI_g_d_p_stTransitionObjects = p_stObjects->d_p_stObjects;
        GLI_g_d_p_vTransitionObjectsParams = p_stObjects->d_p_vParams;
        GLI_g_d_ucTransitionObjectsFlags = p_stObjects->d_ucFlags;
        p_cCursor += PLD_M_lFileSizeOf(PLD_tdstLevelTransitionObjects);
    }

    /* matériaux visuels | EN: visual materials */
    GLI_g_ulNbVisualMaterials = PLD_fn_ulReadLong(&p_cCursor);
    GLI_g_d_hVisualMaterials = PLD_fn_pvReadPointer(&p_cCursor);
    for (i = 0; i < GLI_g_ulNbVisualMaterials; i++)
        fn_vInitMaterialAfterBinaryLoad(GLI_g_d_hVisualMaterials[i]);

    /* persos du fixe | EN: fix characters */
    PLD_fn_vReadFixCharacters(&p_cCursor);
    if ((ubiU8)fn_bLevelHasTransitionMemory() == 1) {
        if (!(ubiU8)fn_bLevelHadTransitionMemory()) {
            PLD_fn_vMoveCharactersToTransitionWorld();
            PLD_fn_vApplyFixCharacterPositions();
        } else {
            PLD_fn_vResetFixCharactersAfterTransition();
        }
    } else {
        PLD_fn_vApplyFixCharacterPositions();
    }

    /* banques d'animations du fixe, sons | EN: animation banks of the fix, sounds */
    p_cAnimBanks = PLD_fn_pvReadPointer(&p_cCursor);
    PLD_fn_vReadAnimationsBanks(&p_cAnimBanks, PLD_C_lFirstFixAnimBank, PLD_C_lNbFixAnimBanks);
    SND_fn_bInitDataLoadSnd("Rayman3");
    strcpy(szTransitionBank, "trans\\");
    strcat(szTransitionBank, fn_p_szGetLevelName());
    SND_fn_bLoadBank(szTransitionBank);
    PLD_g_szTransitSoundBank[7] = (char)((ubiS8)fn_lGetTransitionBloc() + '0');
    SND_fn_vFinishLoad(PLD_g_szTransitSoundBank);
    strcpy(szLevelBank, fn_p_szGetLevelName());
    strrchr(szLevelBank, 0);                       /* résultat ignoré | EN: result ignored */
    SND_fn_bLoadBank(szLevelBank);
    PLD_fn_vLoadFamiliesAndActors();
    SND_fn_vFinishLoad("GAME");

    /* événements sonores : identifiants remplacés par leurs adresses, dans la zone de transition puis dans
     * celle du niveau (décalages non relogés de d_ulEventOffsets)
     * EN: sound events: identifiers replaced by their addresses, in the transition area then in that of the level
     * (non-relocated offsets of d_ulEventOffsets) */
    GAM_g_p_stAmbianceBlockEvent = SND_fn_pstGetBlockEventFromId(ulAmbianceId);
    GAM_g_bAmbianceSoundActive = GAM_g_p_stAmbianceBlockEvent != NULL;
#ifndef R3_NATIVE
    for (i = 0; i < ulNbTransitionEvents; i++) {
        p_uSlot = (PLD_tduSoundEventSlot *)((uintptr_t)p_cTransition + d_ulEventOffsets[i]);
        p_uSlot->p_stBlockEvent = SND_fn_pstGetBlockEventFromId(p_uSlot->ulId);
    }
    for (i = ulNbTransitionEvents; i < ulNbEvents; i++) {
        p_uSlot = (PLD_tduSoundEventSlot *)((uintptr_t)p_cLevel + d_ulEventOffsets[i]);
        p_uSlot->p_stBlockEvent = SND_fn_pstGetBlockEventFromId(p_uSlot->ulId);
    }
#else
    (void)p_uSlot; (void)d_ulEventOffsets; (void)ulNbEvents;
    R3N_fn_vResolveSoundEvents(PLD_C_ulLevelArea);   /* transition comprise (r3l_sound_events)
                                                      * EN: transition included (r3l_sound_events) */
#endif

    if (!(ubiU8)fn_bLevelHadTransitionMemory())
        VIG_fn_vAddToProgressBar(1);
    HMU_fn_vSetMemoriesInLevelMode();
    GLI_vSignalCurrentMemoryChannel(HMU_fn_ucGetLevelNormalMemoryBlock());
    if (!fn_bDoTransition())
        GAM_g_stEngineStructure.p_stCineList = GAM_g_p_stTransitionCineList;
    SND_fn_bDesInitDataLoadSnd();
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
void *COL_g_p_vNbOctreeFaceStamps;   /* données+0x185db8 */
void *GAM_g_p_vUnknown278d10;   /* données+0x278d10 */
GLI_tdstInternalGlobalValues *GLI_BIG_GLOBALS;   /* données+0x1dc84 */
GEO_tdstGeometricObject **GLI_g_d_p_stGeometricArray;   /* données+0x1f66d0 */
ubiU8 *GLI_g_d_ucGeometricArrayFlags;   /* données+0x1f66d4 */
ubiU8 *GLI_g_d_ucTransitionObjectsFlags;   /* données+0x19b260 */
ubiS32 GLI_g_lNbGeometricInArray;   /* données+0x1f66cc */
ubiU8 IPO_g_ucNbRLITables;   /* données+0x1eed70 */
char *PLD_g_p_cLastFamilyAnimArea;   /* données+0x1f66c0 */
char *PLD_g_p_cLevelDate;   /* données+0x1f66c4 */
char PLD_g_szFamilySoundBank[4];   /* données+0x44e0 */
char PLD_g_szTransitSoundBank[12] = {116, 114, 97, 110, 115, 105, 116, 32, 0, 0, 0, 0};   /* données+0x117c0 */
ubiU32 PLD_g_ulFixChecksum;   /* données+0x1f66b0 */
#endif /* R3_NATIVE */
