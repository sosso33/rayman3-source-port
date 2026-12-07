/*
 * gam_viewport.c — module GAM : fenêtres de rendu du jeu et joueurs en multi-écran, tables du chargement
 * (acteurs, familles), acteurs déplacés, emplacements d'événements sonores, positions des sous-cartes.
 * Globales : src/gam/globals.tsv.
 */
#include "gam.h"

/* Liste d'identifiants (types d'acteurs ou familles) à charger */
#define GAM_C_lMaxIdsToLoad 16
typedef struct GAM_tdstIdsToLoad {
    ubiU8 a_ucId[GAM_C_lMaxIdsToLoad];        /* +0x00 (le nombre n'est pas borné par le code) */
    ubiU32 ulNumber;                          /* +0x10 */
} GAM_tdstIdsToLoad;
R3_CHECK_OFFSET(GAM_tdstIdsToLoad, ulNumber, 0x10);

/* Position de sous-carte (liste chaînée) */
typedef struct GAM_tdstSubMapPosition {
    ubiS32 lKey;                              /* +0x00 (carte << 16) + sous-carte */
    void *hPosition;                          /* +0x04 */
    struct GAM_tdstSubMapPosition *p_stNext;  /* +0x08 */
} GAM_tdstSubMapPosition;

#define GAM_C_ucMaxMovedOnes 150

typedef struct GLI_tdstCamera_ GLI_tdstCamera_;
typedef struct tdstFamilyList_ {
    ubiU8 aUnknown00[0x0c];
    ubiS32 lFamilyType;                       /* +0x0c */
} tdstFamilyList_;
typedef struct GAM_tdstStandardGameView {
    ubiU8 aUnknown00[8];
    ubiS32 lPersonalType;                     /* +0x08 */
} GAM_tdstStandardGameView;
typedef struct tdstInternalStructurCineinfo_ tdstInternalStructurCineinfo_;
typedef struct GAM_tdstCineinfoView {
    ubiU8 aUnknown00[4];
    tdstInternalStructurCineinfo_ *p_stCurrent; /* +0x04 */
} GAM_tdstCineinfoView;
typedef struct tdstNodeMainCharacter_ tdstNodeMainCharacter_;

extern GAM_tdstIdsToLoad GAM_g_stActorsToLoad;
extern GAM_tdstIdsToLoad GAM_g_stFamiliesToLoad;
extern ubiU8 GAM_g_ucNbMovedOnes;
extern MTH3D_tdstVector GAM_g_a_stMovedOnePosition[GAM_C_ucMaxMovedOnes];
extern HIE_tdstSuperObject *GAM_g_a_hMovedOne[GAM_C_ucMaxMovedOnes];
extern void *GAM_g_a_p_stBlockEventSlot[];
extern GAM_tdstSubMapPosition *GAM_g_p_stFirstSubMapPosition;

ACP_tdxBool GLI_xGetViewportCamera(ubiS16 hDev, ubiS16 hVpt, GLI_tdstCamera_ **p_p_stCamera);
ACP_tdxBool GLI_xAdjustCameraToViewport(ubiS16 hDev, ubiS16 hVpt, GLI_tdstCamera_ *p_stCamera);
ACP_tdxBool GLD_bDeleteViewport(ubiS16 hDev, ubiS16 hVpt);
void fn_vCreateViewPort(ubiU8 ucViewport);
HIE_tdstSuperObject *CAM_fn_hGetActiveCamera(ubiS32 lViewport);
void CAM_fn_vCineInfoSetSuperObjectTargeted(tdstInternalStructurCineinfo_ *p_stCineinfo, HIE_tdstSuperObject *hTarget);
tdstNodeMainCharacter_ *MC_fn_hGetFirstMainCharNode(void);
tdstNodeMainCharacter_ *MC_fn_hGetNextMainCharNode(tdstNodeMainCharacter_ *hNode);
HIE_tdstSuperObject *MC_fn_hGetCharacterInMainCharacterNode(tdstNodeMainCharacter_ *hNode);
ubiU8 fn_ucFindPersonalIdOfPersonalType(ubiS32 lPersonalType);
ubiU8 fn_ucFindFamilyIdOfFamilyType(ubiS32 lFamilyType);

/* 0x1b1800 : recale les caméras de toutes les fenêtres de jeu sur leur taille */
void GAM_fn_vActualizeAllGameViewportSize(void)
{
    GAM_tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    GLI_tdstCamera_ *p_stCamera = NULL;   /* même emplacement d'une fenêtre à l'autre, comme l'original */
    ubiU8 i;

    for (i = 0; i < p_stEngine->ucNumberOfPlayers; i++) {
        GLI_xGetViewportCamera(p_stEngine->swDisplayDevice, p_stEngine->a_swViewport[i], &p_stCamera);
        if (p_stCamera != NULL)
            GLI_xAdjustCameraToViewport(p_stEngine->swDisplayDevice, p_stEngine->a_swViewport[i], p_stCamera);
        GLI_xGetViewportCamera(p_stEngine->swDisplayDevice, p_stEngine->a_swSecondViewport[i], &p_stCamera);
        if (p_stCamera != NULL)
            GLI_xAdjustCameraToViewport(p_stEngine->swDisplayDevice, p_stEngine->a_swSecondViewport[i],
                                        p_stCamera);
    }
}

/* 0x1b1d50 */
void GAM_fn_vDestroyGameDeviceAndViewPorts(void)
{
    ubiU8 i;

    for (i = 0; i < GAM_C_ucMaxNumberOfPlayers; i++)
        GLD_bDeleteViewport(GAM_g_stEngineStructure.swDisplayDevice, GAM_g_stEngineStructure.a_swSecondViewport[i]);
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

/* 0x1b2b30 : associe un joueur principal à chaque fenêtre (et le donne pour cible à sa caméra) */
void GAM_MultiVP_fn_vAutoAssociateMainPlayersForViewPorts(void)
{
    GAM_tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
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

                CAM_fn_vCineInfoSetSuperObjectTargeted(((GAM_tdstCineinfoView *)p_stCamObject->h_Cineinfo)->p_stCurrent,
                                                       hPlayer);
            }
            p_stEngine->a_hMainPlayer[i] = hPlayer;
        }
        if (p_stEngine->bSamePlayerInAllViewports == 0)
            hNode = MC_fn_hGetNextMainCharNode(hNode);
    }
}

/* 0x1b2d90 : fenêtre (à partir de 1) du joueur, 0 s'il n'en a pas (le premier emplacement est toujours lu) */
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

/* Recherche d'un identifiant dans une liste à charger */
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
 * recherche d'identifiant, comme l'original) */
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
    GAM_tdstStandardGameView *p_stStdGame = (GAM_tdstStandardGameView *)p_stObject->h_StandardGame;

    GAM_fn_vAddIdToList(&GAM_g_stActorsToLoad, fn_ucFindPersonalIdOfPersonalType(p_stStdGame->lPersonalType));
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
void GAM_fn_vSetFamilyToLoad(tdstFamilyList_ *p_stFamily)
{
    GAM_fn_vAddIdToList(&GAM_g_stFamiliesToLoad, fn_ucFindFamilyIdOfFamilyType(p_stFamily->lFamilyType));
}

/* 0x1b33f0 */
void GAM_fn_vInitFamiliesToLoad(void)
{
    GAM_g_stFamiliesToLoad.ulNumber = 0;
}

/* 0x1b7a50 : position mémorisée d'un acteur déplacé */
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

/* 0x1a5980 : position associée à (carte, sous-carte), NULL si inconnue */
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

/* ---- Affichage d'une trame dans la fenêtre d'un joueur ---- */

/* Vue partielle d'un secteur : liste des lumières statiques (à déplacer : voir src/sect) */
typedef struct GAM_tdstLightNode {
    struct GLI_tdstLight_ *p_stLight;         /* +0x00 */
    struct GAM_tdstLightNode *p_stNext;       /* +0x04 */
} GAM_tdstLightNode;
typedef struct GAM_tdstSectorView {
    ubiU8 aUnknown00[0x0c];
    GAM_tdstLightNode *p_stFirstStaticLight;  /* +0x0c */
} GAM_tdstSectorView;
typedef struct GAM_tdstColor {
    MTH_tdxReal xR, xG, xB, xA;
} GAM_tdstColor;
typedef struct GLI_tdstLight_ GLI_tdstLight_;
typedef struct GLD_tdstDevice_ GLD_tdstDevice_;
typedef struct tdstCineinfo_ tdstCineinfo_;

#define GAM_C_lLightTypeBackground 6       /* lumière qui donne la couleur de fond (supposé) */
#define GAM_C_ucErrWriteToViewport 42      /* code d'erreur (supposé) */

extern ubiU8 GAM_g_ucModuleId;
extern ubiU8 GAM_g_bSkipSkyDisplay;

ACP_tdxBool GLD_bBeginWriteToDevice(ubiS16 hDev);
ACP_tdxBool GLD_bEndWriteToDevice(ubiS16 hDev, GAM_tdstViewportAttributes *p_stVpt);
ACP_tdxBool GLD_bRequestWriteToViewport(ubiS16 hDev, ubiS16 hVpt, GAM_tdstViewportAttributes *p_stVpt,
                                        ubiS32 *p_lCanWrite);
ACP_tdxBool GLD_bSetBackgroundColorForDevice(ubiS16 hDev, ubiU32 ulColor);
void GLI_fn_vReInitDynamicShadows(void);
void GLI_xClearViewingList(void);
void GLI_xSendListToViewport(GAM_tdstViewportAttributes *p_stVpt);
void GLI_fn_vDisplayShadowVolume(GAM_tdstViewportAttributes *p_stVpt);
void CHEAP_DisplayAllAuras(GAM_tdstViewportAttributes *p_stVpt);
ubiS32 GLI_lGetLightType(GLI_tdstLight_ *p_stLight);
void GLI_xGetLightBackgroundColor(GLI_tdstLight_ *p_stLight, GAM_tdstColor *p_stColor);
ubiS16 fn_hGetGLDDevice(ubiU32 ulIndex);
void Erm_fn_ClearLastError(ubiU32 ulChannel);
void Erm_fn_v_UpdateLastError(ubiU16 uwErrType, ubiU8 ucModuleId, ubiU32 ulErrNumber, ubiU16 uwMessage,
                              ubiS32 lDebugInfo, ubiU8 ucChannel, ubiU8 ucMessageType, char *p_szText);
void GEO_fn_vMorphAddInMainLoop(void);
HIE_tdstSuperObject *fn_h_SectInfoGetCurrentSector(GAM_tdstSectInfo *p_stSectInfo);
void CAM_fn_vApplyTransparencyOnSuperObject(tdstCineinfo_ *p_stCineinfo);
void CAM_fn_vRestoreTransparencyOnSuperObject(tdstCineinfo_ *p_stCineinfo);
void IPO_fn_vFrameInitForRLITables(void);
void IPO_fn_vFrameEndForRLITables(void);
void SHW_fn_vInitShadowCounter(void);
void SCT_fn_vSendSectorWhereIAmToViewportWithMirror(MTH3D_tdstVector *p_stCameraPos, ubiS16 hDev, ubiS16 hVpt,
                                                    GAM_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *hSector,
                                                    ubiS32 lParam);
ACP_tdxBool fn_bDisplaySky(HIE_tdstSuperObject *hSector, HIE_tdstSuperObject *hCamera,
                           GAM_tdstViewportAttributes *p_stVpt);
void HIE_fn_vInitMatrixStack(void);

/* Couleur de fond du périphérique d'après la première lumière « de fond » du secteur */
static void GAM_fn_vSetBackgroundFromSector(HIE_tdstSuperObject *hSector)
{
    GAM_tdstLightNode *p_stNode;

    for (p_stNode = ((GAM_tdstSectorView *)hSector->hLinkedObject)->p_stFirstStaticLight; p_stNode != NULL;
         p_stNode = p_stNode->p_stNext) {
        GAM_tdstColor stColor;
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
 * 0xffd80 : blr seul) sont omises. */
ubiS8 GAM_MultiVP_fn_bWriteFrameToViewPort(ubiU8 ucViewport)
{
    GAM_tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    GAM_tdstViewportAttributes *p_stVpt = &p_stEngine->a_stViewportAttributes[ucViewport];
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
    p_stTranslation = (MTH3D_tdstVector *)((ubiU8 *)hCamera->hGlobalMatrix + 0x34);  /* translation de la matrice */
    R3_CopyWord(&stCameraPos.xX, &p_stTranslation->xX);
    R3_CopyWord(&stCameraPos.xY, &p_stTranslation->xY);
    R3_CopyWord(&stCameraPos.xZ, &p_stTranslation->xZ);
    p_stCamObject = (tdstEngineObject *)hCamera->hLinkedObject;
    hSector = fn_h_SectInfoGetCurrentSector(p_stCamObject->h_SectInfo);
    CAM_fn_vApplyTransparencyOnSuperObject((tdstCineinfo_ *)((tdstEngineObject *)hCamera->hLinkedObject)->h_Cineinfo);
    GAM_fn_vSetBackgroundFromSector(hSector);

    IPO_fn_vFrameInitForRLITables();
    SHW_fn_vInitShadowCounter();
    SCT_fn_vSendSectorWhereIAmToViewportWithMirror(&stCameraPos, p_stEngine->swDisplayDevice,
                                                   p_stEngine->a_swViewport[ucViewport], p_stVpt, hSector,
                                                   p_stEngine->lMirrorParam);
    IPO_fn_vFrameEndForRLITables();
    CAM_fn_vRestoreTransparencyOnSuperObject((tdstCineinfo_ *)((tdstEngineObject *)hCamera->hLinkedObject)->h_Cineinfo);
    if (GAM_g_bSkipSkyDisplay == 0)
        fn_bDisplaySky(hSector, hCamera, p_stVpt);
    GLI_xSendListToViewport(p_stVpt);
    GLI_xClearViewingList();
    HIE_fn_vInitMatrixStack();
    GLI_fn_vDisplayShadowVolume(p_stVpt);
    CHEAP_DisplayAllAuras(p_stVpt);
    GLD_bEndWriteToDevice(p_stEngine->swDisplayDevice, p_stVpt);
    return cResult;
}
