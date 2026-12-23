/*
 * engine_object.c — objet moteur d'un personnage : bloc de jeu standard (capacités, points de vie, valeurs
 * personnalisées, transparence), dynamique, états d'animation.
 * EN: engine_object.c — engine object of a character: standard game block (abilities, hit points, custom
 * values, transparency), dynamics, animation states.
 */
#include "ai_engine.h"

#define C_ucDefaultTransparencyZoneMin 70
#define C_ucDefaultTransparencyZoneMax 80
#define C_ucPlatFormTypePlatform 1

/* ---- Jeu standard ---- | EN: ---- Standard game ---- */

/* 0x189a90 */
HIE_tdstSuperObject *fn_h_StandardGameGetSuperObject(tdstStandardGame *p_stStdGame)
{
    if (p_stStdGame == NULL)
        return NULL;
    return p_stStdGame->h_SuperObject;
}

/* 0x189a10 — rattache le bloc à son super-objet ; la matrice globale du super-objet devient la matrice
 * absolue de l'objet GLI des données 3D
 * EN: attaches the block to its superobject; the global matrix of the superobject becomes the absolute
 * matrix of the GLI object of the 3D data */
void fn_vStandardGameSetSuperObject(tdstStandardGame *p_stStdGame, HIE_tdstSuperObject *hSO)
{
    p_stStdGame->h_SuperObject = hSO;
    if (hSO == NULL)
        return;
    M_hEngineObject(hSO)->h_3dData->p_stGLIObjectAbsoluteMatrix = hSO->hGlobalMatrix;
}

/* 0x189410 — vrai si le personnage a un bloc de jeu standard | EN: true if the character has a standard game block */
ubiU8 fn_ucStdGameCheckValidity(HIE_tdstSuperObject *hSO)
{
    return M_hStdGame(hSO) != NULL;
}

/* 0x1898e0 */
ubiU8 fn_bStandardGameIsAPlatform(HIE_tdstSuperObject *hSO)
{
    return M_hStdGame(hSO)->ucPlatFormType == C_ucPlatFormTypePlatform;
}

/* 0x1897e0 */
ubiU8 fn_ucStandardGameGetTransparencyZoneMaxSO(HIE_tdstSuperObject *hSO)
{
    tdstStandardGame *p_stStdGame = M_hStdGame(hSO);

    if (p_stStdGame == NULL)
        return C_ucDefaultTransparencyZoneMax;
    return p_stStdGame->ucTransparencyZoneMax;
}

/* 0x189860 */
ubiU8 fn_ucStandardGameGetTransparencyZoneMinSO(HIE_tdstSuperObject *hSO)
{
    tdstStandardGame *p_stStdGame = M_hStdGame(hSO);

    if (p_stStdGame == NULL)
        return C_ucDefaultTransparencyZoneMin;
    return p_stStdGame->ucTransparencyZoneMin;
}

/* 0x1899b0 */
ubiU32 fn_ulStandardGameGetCustomBitsSO(HIE_tdstSuperObject *hSO)
{
    return M_hStdGame(hSO)->ulCustomBits;
}

/* 0x189950 */
void fn_vStandardGameSetCustomBitsSO(HIE_tdstSuperObject *hSO, ubiU32 ulBits)
{
    M_hStdGame(hSO)->ulCustomBits = ulBits;
}

/* 0x189750 — réel personnalisé d'indice lIndex (0 hors de [0, 2[)
 * EN: custom float of index lIndex (0 outside [0, 2[) */
MTH_tdxReal fn_xStandardGameGetCustomFloatSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex)
{
    if (lIndex >= C_lNbCustomValues || lIndex < 0)
        return 0.0f;
    return M_hStdGame(hSO)->a_xCustomFloats[lIndex];
}

/* 0x1896d0 */
void fn_vStandardGameSetCustomFloatSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex, MTH_tdxReal xValue)
{
    if (lIndex >= C_lNbCustomValues || lIndex < 0)
        return;
    M_hStdGame(hSO)->a_xCustomFloats[lIndex] = xValue;
}

/* 0x189650 */
ubiS32 fn_lStandardGameGetCustomLongSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex)
{
    if (lIndex >= C_lNbCustomValues || lIndex < 0)
        return 0;
    return M_hStdGame(hSO)->a_lCustomLongs[lIndex];
}

/* 0x1895d0 */
void fn_vStandardGameSetCustomLongSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex, ubiS32 lValue)
{
    if (lIndex >= C_lNbCustomValues || lIndex < 0)
        return;
    M_hStdGame(hSO)->a_lCustomLongs[lIndex] = lValue;
}

/* 0x189520 — copie (mot à mot) du vecteur personnalisé d'indice lIndex
 * EN: copy (word by word) of the custom vector of index lIndex */
void fn_vStandardGameGetCustomVectorSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex, MTH3D_tdstVector *p_stVector)
{
    MTH3D_tdstVector *p_stSrc;

    if (lIndex >= C_lNbCustomValues || lIndex < 0 || p_stVector == NULL)
        return;
    p_stSrc = &M_hStdGame(hSO)->a_stCustomVectors[lIndex];
    R3_CopyWord(&p_stVector->xX, &p_stSrc->xX);
    R3_CopyWord(&p_stVector->xY, &p_stSrc->xY);
    R3_CopyWord(&p_stVector->xZ, &p_stSrc->xZ);
}

/* ---- Capacités ---- | EN: ---- Abilities ---- */

/* 0x1a8390 */
ubiU32 fn_ulGetCapabilities(tdstEngineObject *p_stObject)
{
    return p_stObject->h_StandardGame->ulCapabilities;
}

/* 0x1a83e0 */
void fn_vSetCapabilities(tdstEngineObject *p_stObject, ubiU32 ulCapabilities)
{
    p_stObject->h_StandardGame->ulCapabilities = ulCapabilities;
}

/* 0x1a8330 */
void fn_vAddCapabilities(tdstEngineObject *p_stObject, ubiU32 ulCapabilities)
{
    p_stObject->h_StandardGame->ulCapabilities |= ulCapabilities;
}

/* 0x1a82d0 */
void fn_vSubCapabilities(tdstEngineObject *p_stObject, ubiU32 ulCapabilities)
{
    ubiU32 ulOld = p_stObject->h_StandardGame->ulCapabilities;

    p_stObject->h_StandardGame->ulCapabilities = ulOld - (ulOld & ulCapabilities);
}

/* ---- Points de vie ---- | EN: ---- Hit points ---- */

/* 0x1ae440 */
ubiU8 fn_ucGetHitPoints(tdstEngineObject *p_stObject)
{
    return p_stObject->h_StandardGame->ucHitPoints;
}

/* 0x1ae200 */
ubiU8 fn_ucGetHitPointsMax(tdstEngineObject *p_stObject)
{
    return p_stObject->h_StandardGame->ucHitPointsMax;
}

/* 0x1ae2d0 — ajoute des points de vie, sans dépasser le maximum | EN: adds hit points, without exceeding the maximum */
void fn_vAddHitPoints(tdstEngineObject *p_stObject, ubiU8 ucHitPoints)
{
    tdstStandardGame *p_stStdGame = p_stObject->h_StandardGame;
    ubiS32 lNew = ucHitPoints + p_stStdGame->ucHitPoints;

    if (lNew > p_stStdGame->ucHitPointsMax)
        p_stStdGame->ucHitPoints = p_stStdGame->ucHitPointsMax;
    else
        p_stStdGame->ucHitPoints = (ubiU8)lNew;
}

/* 0x1ae250 — retire des points de vie (pas en dessous de 0) ; rend les points restants
 * EN: removes hit points (not below 0); returns the remaining points */
ubiU8 fn_ucSubHitPoints(tdstEngineObject *p_stObject, ubiU8 ucHitPoints)
{
    tdstStandardGame *p_stStdGame = p_stObject->h_StandardGame;

    if (p_stStdGame->ucHitPoints - ucHitPoints > 0)
        p_stStdGame->ucHitPoints = (ubiU8)(p_stStdGame->ucHitPoints - ucHitPoints);
    else
        p_stStdGame->ucHitPoints = 0;
    return p_stObject->h_StandardGame->ucHitPoints;
}

/* 0x1ae0e0 — augmente le maximum de points de vie, sans dépasser le maximum absolu
 * EN: increases the maximum hit points, without exceeding the absolute maximum */
void fn_vAddHitPointsMax(tdstEngineObject *p_stObject, ubiU8 ucHitPoints)
{
    tdstStandardGame *p_stStdGame = p_stObject->h_StandardGame;
    ubiS32 lNew = ucHitPoints + p_stStdGame->ucHitPointsMax;

    if (lNew > p_stStdGame->ucHitPointsMaxMax)
        p_stStdGame->ucHitPointsMax = p_stStdGame->ucHitPointsMaxMax;
    else
        p_stStdGame->ucHitPointsMax = (ubiU8)lNew;
}

/* 0x1ae040 — diminue le maximum de points de vie (pas en dessous de 0), puis ramène les points de vie sous le
 * nouveau maximum ; rend le nouveau maximum
 * EN: decreases the maximum hit points (not below 0), then brings the hit points back under the
 * new maximum; returns the new maximum */
ubiU8 fn_ucSubHitPointsMax(tdstEngineObject *p_stObject, ubiU8 ucHitPoints)
{
    tdstStandardGame *p_stStdGame = p_stObject->h_StandardGame;

    if (p_stStdGame->ucHitPointsMax - ucHitPoints > 0)
        p_stStdGame->ucHitPointsMax = (ubiU8)(p_stStdGame->ucHitPointsMax - ucHitPoints);
    else
        p_stStdGame->ucHitPointsMax = 0;

    p_stStdGame = p_stObject->h_StandardGame;
    if (p_stStdGame->ucHitPoints > p_stStdGame->ucHitPointsMax)
        p_stStdGame->ucHitPoints = p_stStdGame->ucHitPointsMax;
    return p_stObject->h_StandardGame->ucHitPointsMax;
}

/* 0x1ae1b0 */
void fn_vSetHitPointsMax(tdstEngineObject *p_stObject, ubiU8 ucHitPointsMax)
{
    p_stObject->h_StandardGame->ucHitPointsMax = ucHitPointsMax;
}

/* 0x189b90 */
void fn_vSetHitPointsMaxToInitValue(tdstEngineObject *p_stObject)
{
    tdstStandardGame *p_stStdGame = p_stObject->h_StandardGame;

    p_stStdGame->ucHitPointsMax = p_stStdGame->ucSaveHitPointsMax;
}

/* 0x1ae150 */
void fn_vSetHitPointsMaxToMaxValue(tdstEngineObject *p_stObject)
{
    tdstStandardGame *p_stStdGame = p_stObject->h_StandardGame;

    p_stStdGame->ucHitPointsMax = p_stStdGame->ucHitPointsMaxMax;
}

/* 0x1ae3a0 */
void fn_vSetHitPoints(tdstEngineObject *p_stObject, ubiU8 ucHitPoints)
{
    p_stObject->h_StandardGame->ucHitPoints = ucHitPoints;
}

/* 0x1ae3f0 */
void fn_vSetHitPointsInit(tdstEngineObject *p_stObject, ubiU8 ucHitPoints)
{
    p_stObject->h_StandardGame->ucSaveHitPoints = ucHitPoints;
}

/* 0x189bf0 */
void fn_vSetHitPointsToInitValue(tdstEngineObject *p_stObject)
{
    tdstStandardGame *p_stStdGame = p_stObject->h_StandardGame;

    p_stStdGame->ucHitPoints = p_stStdGame->ucSaveHitPoints;
}

/* 0x1ae340 */
void fn_vSetHitPointsToMaxValue(tdstEngineObject *p_stObject)
{
    tdstStandardGame *p_stStdGame = p_stObject->h_StandardGame;

    p_stStdGame->ucHitPoints = p_stStdGame->ucHitPointsMax;
}

/* ---- Dynamique ---- | EN: ---- Dynamics ---- */

/* 0x182760 0x1887d0 0x3a310 0x1868a0 0x67a80 0x1d3a20 0x1d3b20 0x1d5ec0 0x1d5ff0 0x1dbf10 0x1dbfe0 0x1dd1b0
 * 0x1dd2c0 0x1e3d20 0x1e85c0 0x1e90e0 0x1eb3c0 0x1ebf80 0x1ef010 0x1ef120 0x1f15c0 0x1f1e60 0x214ac0 0x215960
 * 0x2192f0 0x21aee0 0x21c480 0x21c5d0 0x21ed50 0x21ee80 0x225200 0x2253a0 0x2279f0 0x229040 0x22bf30 0x22ce30
 * 0x22cfc0 0x22f0e0 0x22f210 0x232a70 0x232bf0 0x2380d0 0x238de0 0x23a220 0x23a320 0x23ecd0 0x23fa30 0x2425e0
 * 0x242730 0x247100 0x247230 0x248820 0x248920 0x24e9e0 0x24f060 0x255870 0x255a30 0x25af10 0x25b050 0x25d530
 * 0x25d700 0x264c00 0x264d00 0x26acd0 0x26adc0 0x280300 0x283fc0 0x284c20 0x289f60 0x28a070 — premier mot de la
 * structure (code partagé par de nombreuses fonctions d'accès)
 *
 * EN: first word of the
 * structure (code shared by many accessor functions) */
DNM_stDynamics *fn_p_stDynamGetDynamics(tdstDynam *p_stDynam)
{
    return p_stDynam->p_stDynamics;
}

/* 0x182640 — dynamique du personnage (nul sans objet moteur ou sans bloc de dynamique)
 * EN: dynamics of the character (null without an engine object or without a dynamics block) */
DNM_stDynamics *fn_p_stDynamGetDynamicsSO(HIE_tdstSuperObject *hSO)
{
    tdstEngineObject *p_stObject = M_hEngineObject(hSO);

    if (p_stObject == NULL || p_stObject->h_Dynam == NULL)
        return NULL;
    return p_stObject->h_Dynam->p_stDynamics;
}

/* 0x1826b0 0x23d260 */
void fn_vDynamSetUsedMechanics(tdstDynam *p_stDynam, ubiU32 eMechanics)
{
    p_stDynam->eUsedMechanics = eMechanics;
}

/* 0x1952b0 */
ubiU16 fn_uwGetNbEngineFrameSinceLastMechEvent(HIE_tdstSuperObject *hSO)
{
    return M_hEngineObject(hSO)->h_3dData->uwNbEngineFrameSinceLastMechEvent;
}

/* ---- États ---- | EN: ---- States ---- */

/* 0x1b7f80 */
ubiU8 fn_ucGetStateCustomBits(tdstState *h_State)
{
    return h_State->ucCustomBits;
}

/* 0x1b7fd0 */
void *fn_hGetStateMechanicsIdCard(tdstState *h_State)
{
    return h_State->h_LinkedMechanicsIdCard;
}

/* 0x1b8060 — vitesse (char signé) rendue sans extension de signe, comme l'original
 * EN: speed (signed char) returned without sign extension, like the original */
ubiU8 fn_scGetSpeedInState(tdstState *h_State)
{
    return (ubiU8)h_State->scSpeedAnim;
}

/* 0x1b8020 */
void fn_vSetSpeedInState(tdstState *h_State, signed char scSpeed)
{
    h_State->scSpeedAnim = scSpeed;
}

/* 0x1b80a0 */
void fn_vSetRepeatAnimationInState(tdstState *h_State, ubiU8 ucRepeat)
{
    h_State->ucRepeatAnimation = ucRepeat;
}

/* 0x1b80f0 */
void fn_vSetNextStateInState(tdstState *h_State, tdstState *h_NextState)
{
    h_State->h_NextState = h_NextState;
}

/* 0x1b8140 */
tdstState *fn_hGetNextStateInState(tdstState *h_State)
{
    return h_State->h_NextState;
}

/* 0x1b7ee0 0x1db080 */
ubiU8 fn_ucGetLinkingTypeInTransition(tdstTransition *h_Transition)
{
    return h_Transition->ucLinkingType;
}

/* ---- Tables d'objets et familles ---- | EN: ---- Object tables and families ---- */

/* 0x1b5430 — vrai si la table d'objets contient des zones ZDE | EN: true if the object table contains ZDE zones */
ubiU8 fn_bObjectTableHasZde(tdstObjectsTablesList *p_stTable)
{
    return (p_stTable->wZDxUsed & C_wZDxUsed_Zde) != 0;
}

/* 0x1b5480 0x1b7f30 0x1d4c90 0x1d75e0 0x1dcd90 0x1de550 0x1e9830 0x1ec740 0x1f0330 0x1f2f80 0x216370 0x21b5c0
 * 0x21de50 0x220280 0x226d90 0x22a040 0x22e8d0 0x2305f0 0x234430 0x2396a0 0x23b430 0x23d210 0x240340 0x243ca0
 * 0x2485f0 0x249a50 0x252d60 0x257640 0x25c6f0 0x25f4b0 0x265f30 0x26bd90 0x280990 0x2853c0 0x28b1f0 */
void *fn_d_hGetInitObjectsTable(tdstObjectsTablesList *p_stTable)
{
    return p_stTable->d_stInitObjectsTable;
}

/* 0x1b55b0 */
ubiU16 fn_uwGetObjectTableNumberOfelements(tdstObjectsTablesList *p_stTable)
{
    if (p_stTable == NULL)
        return 0;
    return p_stTable->wNumberOfElement;
}

/* 0x1aba40 */
ubiU8 fn_bGetFamilyProperty(tdstFamilyList *h_Family, ubiU8 ucProperty)
{
    return h_Family->ucProperties & ucProperty;
}

/* 0x1aba90 — table d'objets d'indice wIndex de la famille (liste chaînée par le premier mot ; pas de contrôle)
 * EN: object table of index wIndex of the family (list linked through the first word; no check) */
void *fn_hGetObjectsTableOfFamilyByIndex(tdstFamilyList *h_Family, ubiS16 wIndex)
{
    void **p_hTable = (void **)h_Family->hFirstObjectsTable;
    ubiS16 wI;

    for (wI = 0; wI < wIndex; wI++)
        p_hTable = (void **)*p_hTable;
    return p_hTable;
}

/* 0x1abb10 */
void *fn_vGetBoundingVolumeOfFamily(tdstFamilyList *h_Family)
{
    return h_Family->hBoundingVolume;
}

/* ---- Objets du fixe, mode d'allocation ---- | EN: ---- Objects of the fix, allocation mode ---- */

/* Liste des objets moteur chargés avec le fixe (PLD_g_stLevelObjectList, vue de src/pld)
 * EN: List of the engine objects loaded with the fix (PLD_g_stLevelObjectList, view of src/pld) */
typedef struct tdstFixObjectList {
    ubiU32 ulNumber;                          /* +0x00 */
#ifndef R3_NATIVE
    tdstEngineObject *a_hObject[1];           /* +0x04 (taille : ulNumber) | EN: +0x04 (size: ulNumber) */
#else
    /* taille réelle de la globale (PLD_tdstLevelObjectList, src/pld/pld.h) : déclarée [1], GCC (PS Vita) bornait la
     * boucle de fn_bIsInFix au seul premier objet, et la caméra du fixe (rang 1) était détruite au changement de
     * niveau puis réinitialisée sans dynamique
     * EN: actual size of the global (PLD_tdstLevelObjectList, src/pld/pld.h): declared [1], GCC (PS Vita) limited
     * the
     * loop of fn_bIsInFix to the first object only, and the camera of the fix (rank 1) was destroyed on level
     * change then reinitialized without dynamics */
    tdstEngineObject *a_hObject[20];          /* +0x04 (taille : ulNumber) | EN: +0x04 (size: ulNumber) */
#endif
} tdstFixObjectList;

extern tdstFixObjectList PLD_g_stLevelObjectList;

ubiU16 GAM_fn_uwGetEngineLoading(void);


#define C_eLoadingModeFix 0                   /* mode de chargement du fixe (supposé)
                                               * EN: load mode of the fix (assumed) */

/* 0x189180 — l'objet moteur fait-il partie du fixe ? | EN: is the engine object part of the fix? */
ubiU8 fn_bIsInFix(tdstEngineObject *p_stObject)
{
    ubiU32 ulI;

    for (ulI = 0; ulI < PLD_g_stLevelObjectList.ulNumber; ulI++)
        if (PLD_g_stLevelObjectList.a_hObject[ulI] == p_stObject)
            return 1;
    return 0;
}

/* 0x1a5b40 — empile le mode d'allocation : fixe pour un objet du fixe, mode de chargement courant sinon
 * EN: pushes the allocation mode: fix for an object of the fix, current load mode otherwise */
void fn_vPushAllocModeAccordingToEngineObject(tdstEngineObject *p_stObject)
{
    ubiU16 uwLoading = GAM_fn_uwGetEngineLoading();

    if (fn_bIsInFix(p_stObject))
        GAM_fn_vPushAllocMode(C_eLoadingModeFix);
    else
        GAM_fn_vPushAllocMode(uwLoading);
}

/* 0x1a5a80 — même chose pour un super-objet quelconque (objet moteur seulement pour un acteur ; fixe s'il est
 * nul)
 * EN: same for any superobject (engine object only for an actor; fix if it is
 * null) */
void fn_vPushAllocModeAccordingToObject(void *hObject)
{
    HIE_tdstSuperObject *hSO = (HIE_tdstSuperObject *)hObject;
    tdstEngineObject *p_stObject;
    ubiU16 uwLoading;

    if (hSO == NULL) {
        GAM_fn_vPushAllocMode(C_eLoadingModeFix);
        return;
    }
    p_stObject = hSO->ulTypeOfLinkedObject == HIE_C_ulActor ? M_hEngineObject(hSO) : NULL;
    uwLoading = GAM_fn_uwGetEngineLoading();
    if (fn_bIsInFix(p_stObject))
        GAM_fn_vPushAllocMode(C_eLoadingModeFix);
    else
        GAM_fn_vPushAllocMode(uwLoading);
}

/* ---- Suite : capacités, dynamique, dernier personnage touché ----
 * EN: ---- Continued: abilities, dynamics, last character touched ---- */

#define C_lCapsModeAdd 0
#define C_lCapsModeSet 1
#define C_lCapsModeAdd2 2                     /* (même effet que 0) | EN: (same effect as 0) */
#define C_lCapsModeSet2 3                     /* (même effet que 1) | EN: (same effect as 1) */
#define C_lCapsModeSub 4
#define C_lCapsModeClear 5


#define C_ulDynEndFlag_OwnsDynamics 0x00040000u /* la dynamique a été allouée ici (supposé)
                                                 * EN: the dynamics was allocated here (assumed) */
#define C_ulDynEndFlag_OwnsReport 0x00004000u /* le compte rendu aussi (supposé) | EN: the report too (assumed) */
#define C_ulSurfaceStateCharacter 0x00010000u   /* m_ulCurrSurfaceState : contact avec un personnage (supposé)
                                                 * EN: m_ulCurrSurfaceState: contact with a character (assumed) */

extern HIE_tdstSuperObject *GAM_g_hDynamicWorld;

void HMU_fn_vFree(void **p_pvPointer, ubiU8 ucChannel);

/* 0x1a8210 — change les capacités selon lMode : 0 et 2 ajoutent, 1 et 3 remplacent, 4 retirent, 5 effacent
 * EN: changes the abilities according to lMode: 0 and 2 add, 1 and 3 replace, 4 removes, 5 clears */
void fn_vChangeCapabilities(tdstEngineObject *p_stObject, ubiU32 ulCapabilities, ubiS32 lMode)
{
    switch (lMode) {
    case C_lCapsModeAdd:
    case C_lCapsModeAdd2:
        fn_vAddCapabilities(p_stObject, ulCapabilities);
        break;
    case C_lCapsModeSet:
    case C_lCapsModeSet2:
        fn_vSetCapabilities(p_stObject, ulCapabilities);
        break;
    case C_lCapsModeSub:
        fn_vSubCapabilities(p_stObject, ulCapabilities);
        break;
    case C_lCapsModeClear:
        fn_vSetCapabilities(p_stObject, 0);
        break;
    }
}

/* 0x189470 — copie (mot à mot) dans le vecteur personnalisé d'indice lIndex
 * EN: copy (word by word) into the custom vector of index lIndex */
void fn_vStandardGameSetCustomVectorSO(HIE_tdstSuperObject *hSO, ubiS32 lIndex, MTH3D_tdstVector *p_stVector)
{
    MTH3D_tdstVector *p_stDst;

    if (lIndex >= C_lNbCustomValues || lIndex < 0 || p_stVector == NULL)
        return;
    p_stDst = &M_hStdGame(hSO)->a_stCustomVectors[lIndex];
    R3_CopyWord(&p_stDst->xX, &p_stVector->xX);
    R3_CopyWord(&p_stDst->xY, &p_stVector->xY);
    R3_CopyWord(&p_stDst->xZ, &p_stVector->xZ);
}

/* 0x182d30 — libère la dynamique (et son compte rendu) si elle a été allouée ici
 * EN: frees the dynamics (and its report) if it was allocated here */
void fn_v_DynamicFree(tdstDynam *p_stDynam)
{
    DNM_stDynamics *p_stDynamics = p_stDynam->p_stDynamics;

    if (p_stDynamics == NULL)
        return;
    if (p_stDynamics->ulEndFlags & C_ulDynEndFlag_OwnsDynamics) {
        if (p_stDynamics->ulEndFlags & C_ulDynEndFlag_OwnsReport)
            HMU_fn_vFree((void **)&p_stDynamics->m_pstReport, 1);
        HMU_fn_vFree((void **)&p_stDynamics, 1);
    }
    p_stDynam->p_stDynamics = NULL;
}

/* 0x1aea90 — carte d'identité de la mécanique de l'état courant
 * EN: identity card of the mechanics of the current state */
void *fn_h_GetCurrentDNMIdCard(HIE_tdstSuperObject *hSO)
{
    tdstState *h_State = M_hEngineObject(hSO)->h_3dData->h_CurrentState;

    if (h_State == NULL)
        return NULL;
    return fn_hGetStateMechanicsIdCard(h_State);
}

/* Compte rendu de la mécanique du personnage (nul s'il n'en a pas)
 * EN: Report of the character's mechanics (null if it has none) */
static DNM_tdstReport *fn_p_stGetDynReport(HIE_tdstSuperObject *hSO)
{
    tdstDynam *p_stDynam = M_hEngineObject(hSO)->h_Dynam;
    DNM_stDynamics *p_stDynamics;

    if (p_stDynam == NULL)
        return NULL;
    p_stDynamics = fn_p_stDynamGetDynamics(p_stDynam);
    if (p_stDynamics == NULL)
        return NULL;
    return p_stDynamics->m_pstReport;
}

/* 0x1aecc0 — personnage touché ; sans personnage, l'état « contact avec un personnage » est retiré
 * EN: character touched; without a character, the state "contact with a character" is removed */
void fn_vSuperObjectSetLastCollidedCharacter(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hCharacter)
{
    DNM_tdstReport *p_stReport = fn_p_stGetDynReport(hSO);

    if (p_stReport == NULL)
        return;
    p_stReport->m_stCharacter.mp_stSupObj = hCharacter;
    if (hCharacter == NULL)
        p_stReport->m_ulCurrSurfaceState &= ~C_ulSurfaceStateCharacter;
}

/* 0x1aebc0 — dernier personnage touché : premier acteur en remontant la hiérarchie depuis l'objet touché ; un
 * acteur sans jeu standard est oublié
 * EN: last character touched: first actor going up the hierarchy from the touched object; an
 * actor without standard game is forgotten */
HIE_tdstSuperObject *fn_hSuperObjectGetLastCollidedCharacter(HIE_tdstSuperObject *hSO)
{
    DNM_tdstReport *p_stReport = fn_p_stGetDynReport(hSO);
    HIE_tdstSuperObject *hCharacter;

    if (p_stReport == NULL)
        return NULL;
    hCharacter = p_stReport->m_stCharacter.mp_stSupObj;
    while (hCharacter != NULL && hCharacter->ulTypeOfLinkedObject != HIE_C_ulActor)
        hCharacter = hCharacter->hFather;
    if (hCharacter == NULL)
        return NULL;
    if (M_hStdGame(hCharacter) == NULL) {
        p_stReport->m_stCharacter.mp_stSupObj = NULL;
        return NULL;
    }
    return hCharacter;
}

/* 0x1ad080 — rattache le personnage au monde dynamique (en tête s'il est une plate-forme)
 * EN: attaches the character to the dynamic world (at the head if it is a platform) */
void fn_vReputCharacterSuperObjectAtTheWorld(HIE_tdstSuperObject *hSO)
{
    HIE_fn_vChangeFather(hSO, GAM_g_hDynamicWorld, M_hStdGame(hSO)->ucPlatFormType);
}
