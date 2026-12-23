/*
 * gam_viewport.c — module GAM : fenêtres de rendu du jeu et joueurs en multi-écran, tables du chargement
 * (acteurs, familles), acteurs déplacés, emplacements d'événements sonores, positions des sous-cartes.
 * Globales : src/gam/globals.tsv.
 *
 * EN: gam_viewport.c — GAM module: game rendering viewports and multi-screen players, loading tables (actors,
 * families), moved actors, sound event slots, submap positions.
 * Globals: src/gam/globals.tsv.
 */
#include "gam.h"
#include "../geo/geo.h"
#include "../cam/cam_types.h"
#include "../platform/r3_port.h"

/* Liste d'identifiants (types d'acteurs ou familles) à charger
 * EN: List of identifiers (actor types or families) to load */
#define GAM_C_lMaxIdsToLoad 16
typedef struct GAM_tdstIdsToLoad {
    ubiU8 a_ucId[GAM_C_lMaxIdsToLoad];        /* +0x00 (le nombre n'est pas borné par le code)
                                               * EN: +0x00 (the count is not bounded by the code) */
    ubiU32 ulNumber;                          /* +0x10 */
} GAM_tdstIdsToLoad;
R3_CHECK_OFFSET(GAM_tdstIdsToLoad, ulNumber, 0x10);

/* Position de sous-carte (liste chaînée) | EN: Submap position (linked list) */
typedef struct GAM_tdstSubMapPosition {
    ubiS32 lKey;                              /* +0x00 (carte << 16) + sous-carte | EN: +0x00 (map << 16) + submap */
    void *hPosition;                          /* +0x04 */
    struct GAM_tdstSubMapPosition *p_stNext;  /* +0x08 */
} GAM_tdstSubMapPosition;

#define GAM_C_ucMaxMovedOnes 150

typedef struct GLI_tdstCamera_ GLI_tdstCamera_;
typedef struct tdstNodeMainCharacter_ tdstNodeMainCharacter_;

extern GAM_tdstIdsToLoad GAM_g_stActorsToLoad;
extern GAM_tdstIdsToLoad GAM_g_stFamiliesToLoad;
extern ubiU8 GAM_g_ucNbMovedOnes;
extern MTH3D_tdstVector GAM_g_a_stMovedOnePosition[GAM_C_ucMaxMovedOnes];
extern HIE_tdstSuperObject *GAM_g_a_hMovedOne[GAM_C_ucMaxMovedOnes];
extern void *GAM_g_a_p_stBlockEventSlot[];
extern GAM_tdstSubMapPosition *GAM_g_p_stFirstSubMapPosition;

ACP_tdxBool GLI_xGetViewportCamera(ubiS16 hDev, ubiS16 hVpt, GLI_tdstCamera_ **p_p_stCamera);
ubiS16 GLI_xAdjustCameraToViewport(ubiS16 hDev, ubiS16 hVpt, GLI_tdstCamera_ *p_stCamera);
ACP_tdxBool GLD_bDeleteViewport(ubiS16 hDev, ubiS16 hVpt);
void fn_vCreateViewPort(ubiU8 ucViewport);
HIE_tdstSuperObject *CAM_fn_hGetActiveCamera(ubiS32 lViewport);
void CAM_fn_vCineInfoSetSuperObjectTargeted(tdstInternalStructurCineinfo *p_stCineinfo, HIE_tdstSuperObject *hTarget);
tdstNodeMainCharacter_ *MC_fn_hGetFirstMainCharNode(void);
tdstNodeMainCharacter_ *MC_fn_hGetNextMainCharNode(tdstNodeMainCharacter_ *hNode);
HIE_tdstSuperObject *MC_fn_hGetCharacterInMainCharacterNode(tdstNodeMainCharacter_ *hNode);
ubiU8 fn_ucFindPersonalIdOfPersonalType(ubiS32 lPersonalType);
ubiU8 fn_ucFindFamilyIdOfFamilyType(ubiS32 lFamilyType);

/* 0x1b1800 : recale les caméras de toutes les fenêtres de jeu sur leur taille
 * EN: realigns the cameras of all game viewports on their size */
void GAM_fn_vActualizeAllGameViewportSize(void)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    GLI_tdstCamera_ *p_stCamera = NULL;   /* même emplacement d'une fenêtre à l'autre, comme l'original
                                           * EN: same slot from one viewport to another, like the original */
    ubiU8 i;

    for (i = 0; i < p_stEngine->ucNumberOfPlayers; i++) {
        GLI_xGetViewportCamera(p_stEngine->swDisplayDevice, p_stEngine->a_swViewport[i], &p_stCamera);
        if (p_stCamera != NULL)
            GLI_xAdjustCameraToViewport(p_stEngine->swDisplayDevice, p_stEngine->a_swViewport[i], p_stCamera);
        GLI_xGetViewportCamera(p_stEngine->swDisplayDevice, p_stEngine->a_swFixViewport[i], &p_stCamera);
        if (p_stCamera != NULL)
            GLI_xAdjustCameraToViewport(p_stEngine->swDisplayDevice, p_stEngine->a_swFixViewport[i],
                                        p_stCamera);
    }
}

/* 0x1b1d50 */
void GAM_fn_vDestroyGameDeviceAndViewPorts(void)
{
    ubiU8 i;

    for (i = 0; i < GAM_C_ucMaxNumberOfPlayers; i++)
        GLD_bDeleteViewport(GAM_g_stEngineStructure.swDisplayDevice, GAM_g_stEngineStructure.a_swFixViewport[i]);
}

/* 0x1b21e0 */
void GAM_fn_vCreateGameDeviceAndViewPorts(void)
{
    ubiU8 i;

    for (i = 0; i < GAM_C_ucMaxNumberOfPlayers; i++) {
        GAM_g_stEngineStructure.a_ulViewportState[i] = 0;
        fn_vCreateViewPort(i);
    }
    GAM_g_stEngineStructure.a_ulViewportState[GAM_C_ucMaxNumberOfPlayers] = 0;
    fn_vCreateViewPort(GAM_C_ucMaxNumberOfPlayers);
}

/* 0x1b2b30 : associe un joueur principal à chaque fenêtre (et le donne pour cible à sa caméra)
 * EN: associates a main player with each viewport (and gives it as target to its camera) */
void GAM_MultiVP_fn_vAutoAssociateMainPlayersForViewPorts(void)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    tdstNodeMainCharacter_ *hNode = MC_fn_hGetFirstMainCharNode();
    ubiU8 i;

    for (i = 0; i < p_stEngine->ucNumberOfPlayers; i++) {
        HIE_tdstSuperObject *hPlayer, *hCamera;

        if (hNode == NULL)
            break;
        hPlayer = MC_fn_hGetCharacterInMainCharacterNode(hNode);
        if (i <= p_stEngine->ucNumberOfPlayers) {
            hCamera = CAM_fn_hGetActiveCamera(i);
            if (hCamera != NULL) {
                tdstEngineObject *p_stCamObject = (tdstEngineObject *)hCamera->hLinkedObject;

                CAM_fn_vCineInfoSetSuperObjectTargeted(p_stCamObject->h_Cineinfo->hCurrent,
                                                       hPlayer);
            }
            p_stEngine->a_hMainPlayer[i] = hPlayer;
        }
        if (p_stEngine->bSamePlayerInAllViewports == 0)
            hNode = MC_fn_hGetNextMainCharNode(hNode);
    }
}

/* 0x1b2d90 : fenêtre (à partir de 1) du joueur, 0 s'il n'en a pas (le premier emplacement est toujours lu)
 * EN: viewport (from 1) of the player, 0 if it has none (the first slot is always read) */
ubiU8 GAM_MultiVP_fn_vGetViewPortFromPlayer(HIE_tdstSuperObject *hPlayer)
{
    ubiU8 ucNb = GAM_g_stEngineStructure.ucNumberOfPlayers;
    ubiS32 i = 0;

    do {
        if (GAM_g_stEngineStructure.a_hMainPlayer[i] == hPlayer)
            return (ubiU8)(i + 1);
        i++;
    } while (i < ucNb);
    return 0;
}

/* 0x1b2fd0 */
ubiU8 GAM_MultiVP_fn_ucGetNumberOfColumns(void)
{
    return GAM_g_stEngineStructure.ucNumberOfColumns;
}

/* 0x1b3070 */
ubiU8 GAM_MultiVP_fn_ucGetNumberOfPlayers(void)
{
    return GAM_g_stEngineStructure.ucNumberOfPlayers;
}

/* Recherche d'un identifiant dans une liste à charger | EN: Search of an identifier in a list to load */
static ACP_tdxBool GAM_fn_bIsIdInList(GAM_tdstIdsToLoad *p_stList, ubiU8 ucId)
{
    ubiU32 ulNumber = p_stList->ulNumber;
    ubiU8 *p_ucId = p_stList->a_ucId;
    ACP_tdxBool bFound = 0;
    ubiU32 i = 0;

    while (!bFound && i < ulNumber) {
        bFound = (*p_ucId++ == ucId);
        i++;
    }
    return bFound;
}

/* Ajoute un identifiant s'il n'y est pas encore (la valeur écrite est l'octet faible du résultat de la
 * recherche d'identifiant, comme l'original)
 * EN: Adds an identifier if not there yet (the value written is the low byte of the result of the identifier
 * search, like the original) */
static void GAM_fn_vAddIdToList(GAM_tdstIdsToLoad *p_stList, ubiU8 ucId)
{
    ubiU32 ulNumber = p_stList->ulNumber;
    ubiU8 *p_ucId = p_stList->a_ucId;
    ubiU32 i;

    for (i = 0; i < ulNumber; i++, p_ucId++) {
        if (*p_ucId == ucId)
            return;
    }
    ulNumber = p_stList->ulNumber;
    p_stList->ulNumber = ulNumber + 1;
    p_stList->a_ucId[ulNumber] = ucId;
}

/* 0x1b3140 */
ACP_tdxBool GAM_fn_bIsActorToLoad(ubiU8 ucPersonalId)
{
    return GAM_fn_bIsIdInList(&GAM_g_stActorsToLoad, ucPersonalId);
}

/* 0x1b31c0 */
void GAM_fn_vSetActorToLoad(tdstEngineObject *p_stObject)
{
    tdstStandardGame *p_stStdGame = p_stObject->h_StandardGame;

    GAM_fn_vAddIdToList(&GAM_g_stActorsToLoad, fn_ucFindPersonalIdOfPersonalType(p_stStdGame->otObjectPersonalType));
}

/* 0x1b3280 */
void GAM_fn_vInitActorsToLoad(void)
{
    GAM_g_stActorsToLoad.ulNumber = 0;
}

/* 0x1b32c0 */
ACP_tdxBool GAM_fn_bIsFamilyToLoad(ubiU8 ucFamilyId)
{
    return GAM_fn_bIsIdInList(&GAM_g_stFamiliesToLoad, ucFamilyId);
}

/* 0x1b3340 */
void GAM_fn_vSetFamilyToLoad(tdstFamilyList *p_stFamily)
{
    GAM_fn_vAddIdToList(&GAM_g_stFamiliesToLoad, fn_ucFindFamilyIdOfFamilyType(p_stFamily->otObjectFamilyType));
}

/* 0x1b33f0 */
void GAM_fn_vInitFamiliesToLoad(void)
{
    GAM_g_stFamiliesToLoad.ulNumber = 0;
}

/* 0x1b7a50 : position mémorisée d'un acteur déplacé | EN: memorized position of a moved actor */
ACP_tdxBool GAM_fn_bIsMovedOne(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stPosition)
{
    ubiU8 ucNb = GAM_g_ucNbMovedOnes;
    ubiU8 i;

    for (i = 0; i < ucNb; i++) {
        if (GAM_g_a_hMovedOne[i] == hSO) {
            MTH3D_tdstVector *p_stSaved = &GAM_g_a_stMovedOnePosition[i];

            R3_CopyWord(&p_stPosition->xX, &p_stSaved->xX);
            R3_CopyWord(&p_stPosition->xY, &p_stSaved->xY);
            R3_CopyWord(&p_stPosition->xZ, &p_stSaved->xZ);
            return 1;
        }
    }
    return 0;
}

/* 0x1b7b20 */
void GAM_fn_vAddMovedOneToTable(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stPosition)
{
    ubiU8 ucNb = GAM_g_ucNbMovedOnes;
    MTH3D_tdstVector *p_stSaved;

    if (ucNb >= GAM_C_ucMaxMovedOnes)
        return;
    GAM_g_a_hMovedOne[ucNb] = hSO;
    p_stSaved = &GAM_g_a_stMovedOnePosition[ucNb];
    R3_CopyWord(&p_stSaved->xX, &p_stPosition->xX);
    R3_CopyWord(&p_stSaved->xY, &p_stPosition->xY);
    R3_CopyWord(&p_stSaved->xZ, &p_stPosition->xZ);
    GAM_g_ucNbMovedOnes = ucNb + 1;
}

/* 0x1b7bd0 */
void GAM_fn_vInitTableOfMovedOnes(void)
{
    GAM_g_ucNbMovedOnes = 0;
}

/* 0x1afeb0 */
void *GAM_p_stGetBlockEventSlotMemory(ubiS32 lSlot)
{
    return GAM_g_a_p_stBlockEventSlot[lSlot];
}

/* 0x1aff00 */
void GAM_fn_vSaveBlockEventSlotMemory(void *p_stBlockEvent, ubiS32 lSlot)
{
    GAM_g_a_p_stBlockEventSlot[lSlot] = p_stBlockEvent;
}

/* 0x1a5980 : position associée à (carte, sous-carte), NULL si inconnue
 * EN: position associated with (map, submap), NULL if unknown */
void *GAM_fn_hGetSubMapPosition(ubiS32 lMap, ubiS32 lSubMap)
{
    ubiS32 lKey = (ubiS32)(((ubiU32)lMap << 16) + ((ubiU32)lSubMap & 0xffff));
    GAM_tdstSubMapPosition *p_stPos;

    for (p_stPos = GAM_g_p_stFirstSubMapPosition; p_stPos != NULL; p_stPos = p_stPos->p_stNext) {
        if (p_stPos->lKey == lKey)
            return p_stPos->hPosition;
    }
    return NULL;
}

/* ---- Affichage d'une trame dans la fenêtre d'un joueur ----
 * EN: ---- Display of a frame in a player's viewport ---- */

/* Vue partielle d'un secteur : liste des lumières statiques (à déplacer : voir src/sect)
 * EN: Partial view of a sector: list of static lights (to be moved: see src/sect) */
typedef struct GAM_tdstLightNode {
    struct GLI_tdstLight_ *p_stLight;         /* +0x00 */
    struct GAM_tdstLightNode *p_stNext;       /* +0x04 */
} GAM_tdstLightNode;
typedef struct GAM_tdstSectorView {
#ifndef R3_NATIVE
    ubiU8 aUnknown00[0x0c];
#else
    struct { void *hFirst, *hLast; ubiS32 lNumber; } stCharacters00; /* ancre de SECT_tdstSector (natif : 24 octets)
                                                                      * EN: anchor of SECT_tdstSector (native: 24 bytes) */
#endif
    GAM_tdstLightNode *p_stFirstStaticLight;  /* +0x0c */
} GAM_tdstSectorView;
typedef struct GLI_tdstLight_ GLI_tdstLight_;
typedef struct GLD_tdstDevice_ GLD_tdstDevice_;

#define GAM_C_lLightTypeBackground 6       /* lumière qui donne la couleur de fond (supposé)
                                            * EN: light that gives the background color (assumed) */
#define GAM_C_ucErrWriteToViewport 42      /* code d'erreur (supposé) | EN: error code (assumed) */

extern ubiU8 GAM_g_ucModuleId;
extern ubiU8 SCT_g_bOnlySpecialCharacters;   /* non nul (menus) : ciel non affiché
                                              * EN: nonzero (menus): sky not displayed */

ACP_tdxBool GLD_bBeginWriteToDevice(ubiS16 hDev);
ACP_tdxBool GLD_bEndWriteToDevice(ubiS16 hDev, GLD_tdstViewportAttributes *p_stVpt);
ACP_tdxBool GLD_bRequestWriteToViewport(ubiS16 hDev, ubiS16 hVpt, GLD_tdstViewportAttributes *p_stVpt,
                                        ubiS32 *p_lCanWrite);
ACP_tdxBool GLD_bSetBackgroundColorForDevice(ubiS16 hDev, ubiU32 ulColor);
void GLI_fn_vReInitDynamicShadows(void);
void GLI_xClearViewingList(void);
void GLI_xSendListToViewport(GLD_tdstViewportAttributes *p_stVpt);
void GLI_fn_vDisplayShadowVolume(GLD_tdstViewportAttributes *p_stVpt);
void CHEAP_DisplayAllAuras(GLD_tdstViewportAttributes *p_stVpt);
ubiS32 GLI_lGetLightType(GLI_tdstLight_ *p_stLight);
void GLI_xGetLightBackgroundColor(GLI_tdstLight_ *p_stLight, GEO_tdstColor *p_stColor);
ubiS16 fn_hGetGLDDevice(ubiU32 ulIndex);
void Erm_fn_ClearLastError(ubiU32 ulChannel);
void Erm_fn_v_UpdateLastError(ubiU16 uwErrType, ubiU8 ucModuleId, ubiU32 ulErrNumber, ubiU16 uwMessage,
                              ubiS32 lDebugInfo, ubiU8 ucChannel, ubiU8 ucMessageType, char *p_szText);
void GEO_fn_vMorphAddInMainLoop(void);
HIE_tdstSuperObject *fn_h_SectInfoGetCurrentSector(tdstSectInfo *p_stSectInfo);
void CAM_fn_vApplyTransparencyOnSuperObject(tdstCineinfo *p_stCineinfo);
void CAM_fn_vRestoreTransparencyOnSuperObject(tdstCineinfo *p_stCineinfo);
void IPO_fn_vFrameInitForRLITables(void);
void IPO_fn_vFrameEndForRLITables(void);
void SHW_fn_vInitShadowCounter(void);
void SCT_fn_vSendSectorWhereIAmToViewportWithMirror(MTH3D_tdstVector *p_stCameraPos, ubiS16 hDev, ubiS16 hVpt,
                                                    GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *hSector,
                                                    ubiS32 lParam);
ACP_tdxBool fn_bDisplaySky(HIE_tdstSuperObject *hSector, HIE_tdstSuperObject *hCamera,
                           GLD_tdstViewportAttributes *p_stVpt);
void HIE_fn_vInitMatrixStack(void);

/* Couleur de fond du périphérique d'après la première lumière « de fond » du secteur
 * EN: Background color of the device from the first "background" light of the sector */
static void GAM_fn_vSetBackgroundFromSector(HIE_tdstSuperObject *hSector)
{
    GAM_tdstLightNode *p_stNode;

    for (p_stNode = ((GAM_tdstSectorView *)hSector->hLinkedObject)->p_stFirstStaticLight; p_stNode != NULL;
         p_stNode = p_stNode->p_stNext) {
        GEO_tdstColor stColor;
        ubiS16 hDev;
        ubiU32 ulRed, ulGreen, ulBlue;

        if ((GLI_lGetLightType(p_stNode->p_stLight) & 0xffff) != GAM_C_lLightTypeBackground)
            continue;
        GLI_xGetLightBackgroundColor(p_stNode->p_stLight, &stColor);
        hDev = fn_hGetGLDDevice(0);
        ulGreen = (ubiU32)R3_FloatToS32(255.0f * stColor.xG);
        ulRed = (ubiU32)R3_FloatToS32(255.0f * stColor.xR);
        ulBlue = (ubiU32)R3_FloatToS32(255.0f * stColor.xB);
        GLD_bSetBackgroundColorForDevice(hDev, ((ulBlue & 0xff) << 16) | ((ulGreen & 0xff) << 8) | (ulRed & 0xff));
        return;
    }
}

/* 0x19d5d0 : affiche la trame dans la fenêtre du joueur ucViewport. Renvoie 1 si c'est fait, 0 si la
 * fenêtre est refusée, -1 si elle n'est pas prête. Trois fonctions vides appelées par l'original (0x105890,
 * 0xffd80 : blr seul) sont omises.
 * EN: displays the frame in the window of player ucViewport. Returns 1 if done, 0 if the window is refused, -1
 * if it is not ready. Three empty functions called by the original (0x105890, 0xffd80: blr only) are omitted. */
ubiS8 GAM_MultiVP_fn_bWriteFrameToViewPort(ubiU8 ucViewport)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    GLD_tdstViewportAttributes *p_stVpt = &p_stEngine->a_stViewportAttributes[ucViewport];
    HIE_tdstSuperObject *hCamera, *hSector;
    tdstEngineObject *p_stCamObject;
    MTH3D_tdstVector stCameraPos, *p_stTranslation;
    ubiS32 lCanWrite = 0;
    ubiS8 cResult = 1;

    GLD_bBeginWriteToDevice(p_stEngine->swDisplayDevice);
    GLI_fn_vReInitDynamicShadows();
    GLI_xClearViewingList();
    if (!GLD_bRequestWriteToViewport(p_stEngine->swDisplayDevice, p_stEngine->a_swViewport[ucViewport], p_stVpt,
                                     &lCanWrite)) {
        Erm_fn_ClearLastError(0);
        Erm_fn_v_UpdateLastError(48, GAM_g_ucModuleId, 0, GAM_C_ucErrWriteToViewport, -1, 255, 255, NULL);
        cResult = 0;
    }
    if (lCanWrite == 0 || cResult != 1)
        return cResult == 1 ? -1 : cResult;

    GEO_fn_vMorphAddInMainLoop();
    hCamera = CAM_fn_hGetActiveCamera(ucViewport);
    p_stTranslation = (MTH3D_tdstVector *)((ubiU8 *)hCamera->hGlobalMatrix + 0x34);  /* translation de la matrice
                                                                                      * EN: translation of the matrix */
    R3_CopyWord(&stCameraPos.xX, &p_stTranslation->xX);
    R3_CopyWord(&stCameraPos.xY, &p_stTranslation->xY);
    R3_CopyWord(&stCameraPos.xZ, &p_stTranslation->xZ);
    p_stCamObject = (tdstEngineObject *)hCamera->hLinkedObject;
    hSector = fn_h_SectInfoGetCurrentSector(p_stCamObject->h_SectInfo);
    CAM_fn_vApplyTransparencyOnSuperObject(M_hEngineObject(hCamera)->h_Cineinfo);
    GAM_fn_vSetBackgroundFromSector(hSector);

    IPO_fn_vFrameInitForRLITables();
    SHW_fn_vInitShadowCounter();
    SCT_fn_vSendSectorWhereIAmToViewportWithMirror(&stCameraPos, p_stEngine->swDisplayDevice,
                                                   p_stEngine->a_swViewport[ucViewport], p_stVpt, hSector,
                                                   p_stEngine->ulDisplayFlags);
    IPO_fn_vFrameEndForRLITables();
    CAM_fn_vRestoreTransparencyOnSuperObject(M_hEngineObject(hCamera)->h_Cineinfo);
    if (SCT_g_bOnlySpecialCharacters == 0)
        fn_bDisplaySky(hSector, hCamera, p_stVpt);
    GLI_xSendListToViewport(p_stVpt);
    GLI_xClearViewingList();
    HIE_fn_vInitMatrixStack();
    GLI_fn_vDisplayShadowVolume(p_stVpt);
    CHEAP_DisplayAllAuras(p_stVpt);
    GLD_bEndWriteToDevice(p_stEngine->swDisplayDevice, p_stVpt);
    return cResult;
}

/* ======================================================================================================
 * Multi-écran : disposition des fenêtres (lot systeme)
 * ======================================================================================================
 * EN: ======================================================================================================
 * Multi-screen: viewport layout (systeme batch)
 * ====================================================================================================== */

#define GAM_C_xFullPercent 100.0f
#define GAM_C_ulFullPercent 100
#define GAM_C_ucStretchedViewports 1          /* ucAspectRatio : fenêtres étirées sur tout l'écran (supposé)
                                               * EN: ucAspectRatio: viewports stretched over the whole screen
                                               * (assumed) */
#define GAM_C_ulChangeSize 1                  /* modes de fn_vChangeViewPortPercent
                                               * EN: modes of fn_vChangeViewPortPercent */
#define GAM_C_ulChangeMode3 3                 /* (rôle inconnu : dernier paramètre 360)
                                               * EN: (unknown role: last parameter 360) */
#define GAM_C_ulChangePosition 5
#define GAM_C_ulInfinite 0xffffffffu

void fn_vChangeViewPortPercent(ubiU8 ucViewport, ubiU32 bMainViewport, ubiU32 ulMode, ubiU32 ulWidth,
                               ubiU32 ulHeight, ubiU32 ulUnused6, ubiU32 ulUnused7, ubiU32 ulUnused8,
                               ubiU32 ulUnused9, ubiS32 lX, ubiS32 lY);
ACP_tdxBool GLD_bSetViewportPosition(ubiS16 hDev, ubiS16 hVpt, GLD_tdstViewportAttributes *p_stVpt);
void GAM_MultiVP_fn_vAdjustViewPortSizeAndPosition(ubiU8 ucNbPlayers, ubiU8 ucNbColumns);
void GAM_MultiVP_fn_vInvertOneVP(ubiU8 bMainViewports, ubiU8 ucViewport1, ubiU8 ucViewport2);

/* Taille (en %) puis position (en %) de la fenêtre principale (bMain = 1) ou fixe (0)
 * EN: Size (in %) then position (in %) of the main (bMain = 1) or fixed (0) viewport */
static void GAM_fn_vSetViewportPercent(ubiU8 ucViewport, ubiU32 bMain, ubiU32 ulWidth, ubiU32 ulHeight, ubiS32 lX,
                                       ubiS32 lY)
{
    fn_vChangeViewPortPercent(ucViewport, bMain, GAM_C_ulChangeSize, ulWidth, ulHeight, 0, 0, 0, 0, 0, 0);
    fn_vChangeViewPortPercent(ucViewport, bMain, GAM_C_ulChangePosition, 0, 0, 0, 0, 0, 0, lX, lY);
}

/* 0x1b2490 — même taille et même position pour les deux fenêtres (fixe puis principale) de ucViewport
 * EN: same size and same position for both viewports (fixed then main) of ucViewport */
void GAM_MultiVP_fn_vChangeOneVPSizeAndPositionPercent(ubiU8 ucViewport, ubiU32 *a2_ulSize, ubiU32 *a2_ulPosition)
{
    ubiS32 i;

    for (i = 0; i < 2; i++) {
        fn_vChangeViewPortPercent(ucViewport, i, GAM_C_ulChangeSize, a2_ulSize[0], a2_ulSize[1], 0, 0, 0, 0, 0, 0);
        fn_vChangeViewPortPercent(ucViewport, i, GAM_C_ulChangePosition, 0, 0, 0, 0, 0, 0, a2_ulPosition[0],
                                  a2_ulPosition[1]);
    }
}

/* 0x1b25b0 — répartit ucNbPlayers fenêtres sur ucNbColumns colonnes : cases étirées (ucAspectRatio = 1) ou
 * carrées et centrées ; si toutes les fenêtres suivent le même joueur, la première occupe tout l'écran
 * EN: distributes ucNbPlayers viewports over ucNbColumns columns: cells stretched (ucAspectRatio = 1) or square
 * and centered; if all viewports follow the same player, the first takes the whole screen */
void GAM_MultiVP_fn_vAdjustViewPortSizeAndPosition(ubiU8 ucNbPlayers, ubiU8 ucNbColumns)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    ubiU8 ucNbRows = (ubiU8)(ucNbPlayers / ucNbColumns);
    ubiU16 uwWidth, uwHeight, uwFirstX = 0, uwFirstY = 0, uwX, uwY;
    ubiU8 i;

    if (ucNbPlayers % ucNbColumns != 0)
        ucNbRows = (ubiU8)(ucNbRows + 1);
    if (p_stEngine->ucAspectRatio == GAM_C_ucStretchedViewports) {
        uwWidth = (ubiU16)R3_FloatToS32(GAM_C_xFullPercent / (MTH_tdxReal)ucNbColumns);
        uwHeight = (ubiU16)R3_FloatToS32(GAM_C_xFullPercent / (MTH_tdxReal)ucNbRows);
    } else if (ucNbRows > ucNbColumns) {
        uwHeight = (ubiU16)R3_FloatToS32(GAM_C_xFullPercent / (MTH_tdxReal)ucNbRows);
        uwWidth = uwHeight;
        uwFirstX = (ubiU16)((ubiS32)(GAM_C_ulFullPercent - uwHeight * ucNbColumns) / 2);
    } else {
        uwWidth = (ubiU16)R3_FloatToS32(GAM_C_xFullPercent / (MTH_tdxReal)ucNbColumns);
        uwHeight = uwWidth;
        uwFirstY = (ubiU16)((ubiS32)(GAM_C_ulFullPercent - uwWidth * ucNbRows) / 2);
    }

    uwY = uwFirstY;
    uwX = uwFirstX;
    for (i = 0; i < ucNbPlayers; i++) {
        GAM_fn_vSetViewportPercent(i, 1, uwWidth, uwHeight, uwX, uwY);
        GAM_fn_vSetViewportPercent(i, 0, uwWidth, uwHeight, uwX, uwY);
        if ((i + 1) % ucNbColumns != 0) {
            uwX = (ubiU16)(uwX + uwWidth);
        } else {
            uwY = (ubiU16)(uwY + uwHeight);
            uwX = uwFirstX;
        }
    }

    if (p_stEngine->bSamePlayerInAllViewports != 0) {
        fn_vChangeViewPortPercent(0, 1, GAM_C_ulChangeSize, GAM_C_ulFullPercent, GAM_C_ulFullPercent, 0, 0, 0, 0,
                                  0, 0);
        fn_vChangeViewPortPercent(0, 0, GAM_C_ulChangeSize, GAM_C_ulFullPercent, GAM_C_ulFullPercent, 0, 0, 0, 0,
                                  0, 0);
        fn_vChangeViewPortPercent(1, 1, GAM_C_ulChangeMode3, 0, 0, 0, 0, 0, 0, 0, 360);
        fn_vChangeViewPortPercent(1, 1, GAM_C_ulChangeSize, 25, 25, 0, 0, 0, 0, 0, 0);
    }
}

/* Nombre de joueurs entre 1 et GAM_C_ucMaxNumberOfPlayers, colonnes au moins 1, puis disposition
 * EN: Number of players between 1 and GAM_C_ucMaxNumberOfPlayers, columns at least 1, then layout */
static void GAM_fn_vSetPlayersAndColumns(ubiU8 ucNbPlayers, ubiU8 ucNbColumns)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    ubiU8 ucPlayers = (ubiU8)(ucNbPlayers < 1 ? 1 : ucNbPlayers);
    ubiU8 ucColumns = (ubiU8)(ucNbColumns < 1 ? 1 : ucNbColumns);

    p_stEngine->ucNumberOfPlayers = ucPlayers > GAM_C_ucMaxNumberOfPlayers ? GAM_C_ucMaxNumberOfPlayers : ucPlayers;
    p_stEngine->ucNumberOfColumns = ucColumns;
    GAM_MultiVP_fn_vAdjustViewPortSizeAndPosition(p_stEngine->ucNumberOfPlayers, ucColumns);
}

/* 0x1b2990 — début du mode multijoueur : plus de joueur associé ; disposition (deux fenêtres l'une sous l'autre
 * si toutes suivent le même joueur), puis association des joueurs principaux
 * EN: start of multiplayer mode: no more associated players; layout (two viewports one above the other if all
 * follow the same player), then association of the main players */
void GAM_MultiVP_fn_vInitMultiPlayerMode(void)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    ubiU32 bSamePlayer = p_stEngine->bSamePlayerInAllViewports;
    ubiS32 i;

    for (i = 0; i < GAM_C_ucMaxNumberOfPlayers; i++)
        p_stEngine->a_hMainPlayer[i] = NULL;
    if (bSamePlayer == 0) {
        GAM_fn_vSetPlayersAndColumns(p_stEngine->ucNumberOfPlayers, p_stEngine->ucNumberOfColumns);
    } else {
        p_stEngine->ucNumberOfColumns = 1;
        p_stEngine->ucNumberOfPlayers = 2;
        GAM_MultiVP_fn_vAdjustViewPortSizeAndPosition(2, 1);
    }
    /* même boucle que GAM_MultiVP_fn_vAutoAssociateMainPlayersForViewPorts (recopiée dans l'original)
     * EN: same loop as GAM_MultiVP_fn_vAutoAssociateMainPlayersForViewPorts (copied in the original) */
    GAM_MultiVP_fn_vAutoAssociateMainPlayersForViewPorts();
}

/* 0x1b22a0 — échange les positions de deux fenêtres principales (bMainViewports = 1) ou fixes, et recale leurs
 * caméras ; sous le sémaphore de dessin
 * EN: swaps the positions of two main (bMainViewports = 1) or fixed viewports, and realigns their cameras; under
 * the drawing semaphore */
void GAM_MultiVP_fn_vInvertOneVP(ubiU8 bMainViewports, ubiU8 ucViewport1, ubiU8 ucViewport2)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    GLI_tdstCamera_ *p_stCamera1 = NULL;     /* non initialisés dans l'original (nuls au banc)
                                              * EN: uninitialized in the original (zero on the test bench) */
    GLI_tdstCamera_ *p_stCamera2 = NULL;
    GLD_tdstViewportAttributes stAttributes1, stAttributes2;
    ubiS16 *a_swViewport;

    WaitForSingleObject(p_stEngine->hDrawSemaphore, GAM_C_ulInfinite);
    a_swViewport = bMainViewports == 1 ? p_stEngine->a_swViewport : p_stEngine->a_swFixViewport;
    GLI_xGetViewportCamera(p_stEngine->swDisplayDevice, a_swViewport[ucViewport1], &p_stCamera1);
    GLI_xGetViewportCamera(p_stEngine->swDisplayDevice, a_swViewport[ucViewport2], &p_stCamera2);
    if (p_stCamera1 != NULL && p_stCamera2 != NULL) {
        GLD_bGetViewportAttributes(p_stEngine->swDisplayDevice, a_swViewport[ucViewport1], &stAttributes1);
        GLD_bGetViewportAttributes(p_stEngine->swDisplayDevice, a_swViewport[ucViewport2], &stAttributes2);
        GLD_bSetViewportPosition(p_stEngine->swDisplayDevice, a_swViewport[ucViewport1], &stAttributes2);
        GLI_xAdjustCameraToViewport(p_stEngine->swDisplayDevice, a_swViewport[ucViewport1], p_stCamera1);
        GLD_bSetViewportPosition(p_stEngine->swDisplayDevice, a_swViewport[ucViewport2], &stAttributes1);
        GLI_xAdjustCameraToViewport(p_stEngine->swDisplayDevice, a_swViewport[ucViewport2], p_stCamera2);
    }
    ReleaseSemaphore(p_stEngine->hDrawSemaphore, 1, NULL);
}

/* 0x1b2c50 — échange deux fenêtres (principales et fixes) | EN: swaps two viewports (main and fixed) */
void GAM_MultiVP_fn_vInvertViewPorts(ubiU8 ucViewport1, ubiU8 ucViewport2)
{
    ubiU8 ucNb = GAM_g_stEngineStructure.ucNumberOfPlayers;

    if (ucViewport1 < ucNb && ucViewport2 < ucNb && ucViewport1 != ucViewport2) {
        GAM_MultiVP_fn_vInvertOneVP(0, ucViewport1, ucViewport2);
        GAM_MultiVP_fn_vInvertOneVP(1, ucViewport1, ucViewport2);
    }
}

/* 0x1b2d10 */
void GAM_MultiVP_fn_vSetAspectRatio(ubiU8 ucAspectRatio)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;

    if (ucAspectRatio != p_stEngine->ucAspectRatio) {
        p_stEngine->ucAspectRatio = ucAspectRatio;
        GAM_MultiVP_fn_vAdjustViewPortSizeAndPosition(p_stEngine->ucNumberOfPlayers, p_stEngine->ucNumberOfColumns);
    }
}

/* 0x1b2e40 — joueur suivi par la fenêtre (et cible de sa caméra)
 * EN: player followed by the viewport (and target of its camera) */
void GAM_MultiVP_fn_vSetPlayerForViewPort(ubiU8 ucViewport, HIE_tdstSuperObject *hPlayer)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    HIE_tdstSuperObject *hCamera;

    if (ucViewport > p_stEngine->ucNumberOfPlayers)
        return;
    hCamera = CAM_fn_hGetActiveCamera(ucViewport);
    if (hCamera != NULL) {
        tdstEngineObject *p_stCamObject = (tdstEngineObject *)hCamera->hLinkedObject;

        CAM_fn_vCineInfoSetSuperObjectTargeted(p_stCamObject->h_Cineinfo->hCurrent, hPlayer);
    }
    p_stEngine->a_hMainPlayer[ucViewport] = hPlayer;
}

/* 0x1b2f10 */
void GAM_MultiVP_fn_vSetNumberOfPlayers(ubiU8 ucNbPlayers, ubiU8 ucNbColumns)
{
    GAM_fn_vSetPlayersAndColumns(ucNbPlayers, ucNbColumns);
}

/* ==== Lot affsys =====================================================================================
 * EN: ==== affsys batch ================================================================================== */

extern ubiU32 GLI_g_bDrawTransparentSpritesNow;
extern ubiS8 GAM_g_cMapNumberToShow;
extern char GAM_g_a_szBinarizedLevelNames[][30];
extern ubiU8 GAM_g_ucModuleId;

void GLI_xSendListToViewport(GLD_tdstViewportAttributes *p_stVpt);
ACP_tdxBool GLD_bWriteToViewportFinished(ubiS16 hDev, ubiS16 hVpt);
void AGO_vProcessAllParts(GLD_tdstViewportAttributes *p_stVpt);
void AGO_vReDisplayAllParts(GLD_tdstViewportAttributes *p_stVpt);
void CAM_vDisplayInfo(void);
void TXT_vAfficheSimple(GLD_tdstViewportAttributes *p_stVpt, char *p_szText, MTH_tdxReal xX, MTH_tdxReal xY,
                        MTH_tdxReal xZ);
void Erm_fn_ClearLastError(ubiU32 ulChannel);
void Erm_fn_v_UpdateLastError(ubiU16 uwModuleError, ubiU8 ucModuleId, ubiU32 ulUnknown, ubiU16 uwError,
                              ubiS32 lUnknown, ubiU8 ucUnknown1, ubiU8 ucUnknown2, char *szMessage);

#define GAM_C_uwErmModuleError 48
#define GAM_C_uwErrWriteToViewportFinished 43
#define GAM_C_xMapInfoX 30.0f
#define GAM_C_xMapInfoY 40.0f

/* 0x19d440 : dessine la fenêtre ucViewport : listes d'affichage (deux fois), fin d'écriture, particules (calculées
 * pour la première fenêtre, seulement redessinées pour les autres) avec les sprites transparents dessinés tout de
 * suite, liste restante, informations de caméra et carte demandée par les touches de mise au point
 * EN: draws viewport ucViewport: display lists (twice), end of writing, particles (computed for the first
 * viewport, only redrawn for the others) with the transparent sprites drawn right away, remaining list,
 * camera information and map requested by the debug keys */
void GAM_MultiVP_fn_vDisplayAllInOneViewPort(ubiU8 ucViewport)
{
    GLD_tdstViewportAttributes *p_stVpt = &GAM_g_stEngineStructure.a_stViewportAttributes[ucViewport];
    char szText[128];

    R3_PROF_BEGIN(LISTES);
    GLI_xSendListToViewport(p_stVpt);
    GLI_xSendListToViewport(p_stVpt);
    R3_PROF_END(LISTES);
    if (!GLD_bWriteToViewportFinished(GAM_g_stEngineStructure.swDisplayDevice,
                                      GAM_g_stEngineStructure.a_swViewport[ucViewport])) {
        Erm_fn_ClearLastError(0);
        Erm_fn_v_UpdateLastError(GAM_C_uwErmModuleError, GAM_g_ucModuleId, 0, GAM_C_uwErrWriteToViewportFinished, -1,
                                 255, 255, NULL);
    }
    GLI_g_bDrawTransparentSpritesNow = 1;
    R3_PROF_BEGIN(PARTICULES);
    if (ucViewport == 0)
        AGO_vProcessAllParts(p_stVpt);
    else
        AGO_vReDisplayAllParts(p_stVpt);
    R3_PROF_END(PARTICULES);
    GLI_g_bDrawTransparentSpritesNow = 0;
    R3_PROF_BEGIN(LISTES);
    GLI_xSendListToViewport(p_stVpt);
    R3_PROF_END(LISTES);
    CAM_vDisplayInfo();
    if (GAM_g_cMapNumberToShow > -1) {
        char *szName = GAM_g_a_szBinarizedLevelNames[GAM_g_cMapNumberToShow];

        if (szName[0] == 0)
            sprintf(szText, "Map number %i not available", (int)GAM_g_cMapNumberToShow);
        else
            sprintf(szText, "Change To Map : %s", szName);
        TXT_vAfficheSimple(p_stVpt, szText, GAM_C_xMapInfoX, GAM_C_xMapInfoY, 0.0f);
    }
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
HIE_tdstSuperObject *GAM_g_a_hMovedOne[GAM_C_ucMaxMovedOnes];   /* données+0x256520 */
MTH3D_tdstVector GAM_g_a_stMovedOnePosition[GAM_C_ucMaxMovedOnes];   /* données+0x255e18 */
GAM_tdstSubMapPosition *GAM_g_p_stFirstSubMapPosition;   /* données+0x255784 */
GAM_tdstIdsToLoad GAM_g_stActorsToLoad;   /* données+0x255da0 */
GAM_tdstIdsToLoad GAM_g_stFamiliesToLoad;   /* données+0x255db4 */
ubiU8 GAM_g_ucNbMovedOnes;   /* données+0x255e14 */
#endif /* R3_NATIVE */
