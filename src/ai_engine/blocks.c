/*
 * blocks.c — allocation, initialisation, désinitialisation et libération des blocs de l'objet moteur : jeu
 * standard, ensemble de collision, dynamique, informations de secteur.
 * EN: blocks.c — allocation, initialization, deinitialization and release of the engine object blocks: standard
 * game, collision set, dynamics, sector information.
 */
#include "ai_engine.h"

#define C_uwSaiFlagsCollSet 19                /* drapeaux SAI des valeurs de l'ensemble de collision
                                               * EN: SAI flags of the collision set values */
#define C_uwSaiFlagsMiscFlags 512             /* drapeaux SAI des drapeaux divers du jeu standard
                                               * EN: SAI flags of the standard game misc flags */
#define C_uwSaiFlagsHitPoints 128             /* drapeaux SAI des points de vie du personnage principal
                                               * EN: SAI flags of the main character's hit points */

#define C_ucInitFlagDefaultOutOfZone 5        /* eInitFlagWhenOutOfZone à la création (supposé)
                                               * EN: eInitFlagWhenOutOfZone at creation (assumed) */
#define C_ucInitFlagDefaultDeadOrTaken 2      /* eInitFlagWhenDeadOrTaken à la création (supposé)
                                               * EN: eInitFlagWhenDeadOrTaken at creation (assumed) */
#define C_ucInitFlagSaveMiscFlags 5           /* eInitFlagWhenDeadOrTaken : drapeaux divers sauvegardés (supposé)
                                               * EN: eInitFlagWhenDeadOrTaken: saved misc flags (assumed) */
#define C_ucDefaultTooFarLimit 70
#define C_ucMiscFlagsSavedMask 0x07           /* drapeaux divers recopiés dans ucSaveMiscFlags
                                               * EN: misc flags copied into ucSaveMiscFlags */

/* Tailles des structures de dynamique selon eDynamicSize (base, avancée, complexe)
 * EN: Sizes of the dynamics structures according to eDynamicSize (base, advanced, complex) */
#ifndef R3_NATIVE
#define C_ulDynamicsBaseSize 332
#define C_ulDynamicsAdvancedSize 468
#define C_ulDynamicsComplexSize 808
#define C_ulDynamicsReportSize 364
#else
/* natif : DNM_stDynamics et DNM_tdstReport ont des pointeurs (blocs décalés) ; mêmes bornes de blocs que dnm.c
 * EN: native: DNM_stDynamics and DNM_tdstReport have pointers (offset blocks); same block bounds as dnm.c */
#define C_ulDynamicsBaseSize __builtin_offsetof(DNM_stDynamics, m_xInertiaX)
#define C_ulDynamicsAdvancedSize __builtin_offsetof(DNM_stDynamics, m_xTiltIntensity)
#define C_ulDynamicsComplexSize sizeof(DNM_stDynamics)
#define C_ulDynamicsReportSize sizeof(DNM_tdstReport)
#endif
#define C_ulDynEndFlag_SizeMask 0x00000007u    /* type de la dynamique (1, 3 ou 7)
                                                * EN: type of the dynamics (1, 3 or 7) */
#define C_ulDynEndFlag_Base 0x00000001u
#define C_ulDynEndFlag_Advanced 0x00000003u
#define C_ulDynEndFlag_Complex 0x00000007u
#define C_ulDynEndFlag_HasReport 0x00004000u   /* un compte rendu a été alloué | EN: a report was allocated */
#define C_ulDynEndFlag_Always 0x00040000u      /* allouée pour un objet « always » (canal 1)
                                                * EN: allocated for an "always" object (channel 1) */

/* Vue de la dynamique (DNM_stDynamics) | EN: View of the dynamics (DNM_stDynamics) */

ubiU8 SAI_fn_bInsertCharInTable(void *p_vData, ubiU16 uwFlags);
ubiU8 SAI_fn_bRemoveValueFromTable(void *p_vData, ubiU16 uwFlags);
void *MC_fn_hGetFirstMainCharNode(void);
HIE_tdstSuperObject *MC_fn_hGetCharacterInMainCharacterNode(void *hNode);
HIE_tdstSuperObject *SECT_fn_hResearchInWhatSectorIAm(HIE_tdstSuperObject *hFatherSector, MTH3D_tdstVector *p_stPoint);
void SECT_fn_vSetCharacterPointerInCharacterList(SECT_tdstListOfSOCharacters *hNode, HIE_tdstSuperObject *hSO);
SECT_tdstListOfSOCharacters *SECT_fn_hCreateElementLstCharacter(void);
void SECT_fn_vIsolateCharListNode(SECT_tdstListOfSOCharacters *hNode);

extern HIE_tdstSuperObject *GAM_g_hSectorWorld;

/* ---- Jeu standard ---- | EN: ---- Standard game ---- */

/* 0x18a310 — crée le bloc de jeu standard avec ses valeurs par défaut (et leurs copies de réinitialisation)
 * EN: creates the standard game block with its default values (and their reinitialization copies) */
void fn_vStdGameAlloc(tdstEngineObject *p_stObject)
{
    tdstStandardGame *p_stStdGame;

    fn_vCheckBlockForAlloc(p_stObject, (void *const *)&p_stObject->h_StandardGame);
#ifndef R3_NATIVE
    p_stStdGame = (tdstStandardGame *)HMU_fn_p_vMalloc(100, 0);
#else
    p_stStdGame = (tdstStandardGame *)HMU_fn_p_vMalloc(sizeof(tdstStandardGame), 0);   /* natif : 112 octets
                                                                                        * EN: native: 112 bytes */
#endif
    p_stStdGame->ulAICustomBits = 0;
    p_stStdGame->ucTransparencyZoneMin = 70;
    p_stStdGame->ucTransparencyZoneMax = 80;
    p_stStdGame->ucMiscFlags = (ubiU8)((p_stStdGame->ucMiscFlags & ~0x01) | 0x02);
    p_stStdGame->ucHitPoints = 0;
    p_stStdGame->ucHitPointsMax = 0;
    p_stStdGame->ucTooFarLimit = C_ucDefaultTooFarLimit;
    p_stStdGame->eInitFlagWhenOutOfZone = C_ucInitFlagDefaultOutOfZone;
    p_stStdGame->eInitFlagWhenDeadOrTaken = C_ucInitFlagDefaultDeadOrTaken;
    p_stObject->h_StandardGame = p_stStdGame;
    p_stStdGame->ucSaveHitPoints = p_stStdGame->ucHitPoints;
    p_stStdGame->ucSaveHitPointsMax = p_stStdGame->ucHitPointsMax;
    p_stStdGame->ucSaveMiscFlags = p_stStdGame->ucMiscFlags & C_ucMiscFlagsSavedMask;
    p_stStdGame->ulSaveCustomBits = p_stStdGame->ulCustomBits;
    p_stStdGame->ulSaveAICustomBits = p_stStdGame->ulAICustomBits;
}

/* 0x189c50 — aux désinitialisations 1 à 5, retire le drapeau divers 0x02
 * EN: on deinitializations 1 to 5, removes misc flag 0x02 */
void fn_vStdGameDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit)
{
    fn_vCheckBlock(p_stObject, (void *const *)&p_stObject->h_StandardGame);
    if ((ubiS32)eObjectInit >= 6 || (ubiS32)eObjectInit < 1)
        return;
    p_stObject->h_StandardGame->ucMiscFlags &= (ubiU8)~0x02;
}

/* 0x18a1e0 — retire les valeurs sauvegardées du bloc (points de vie : seulement pour le personnage principal)
 * EN: removes the saved values of the block (hit points: only for the main character) */
void fn_vStdGameFree(tdstEngineObject *p_stObject)
{
    tdstStandardGame *p_stStdGame;

    fn_vCheckBlock(p_stObject, (void *const *)&p_stObject->h_StandardGame);
    p_stStdGame = p_stObject->h_StandardGame;
    if (p_stStdGame->eInitFlagWhenDeadOrTaken == C_ucInitFlagSaveMiscFlags)
        SAI_fn_bRemoveValueFromTable(&p_stStdGame->ucMiscFlags, C_uwSaiFlagsMiscFlags);
    if (p_stObject != M_hEngineObject(MC_fn_hGetCharacterInMainCharacterNode(MC_fn_hGetFirstMainCharNode())))
        return;
    p_stStdGame = p_stObject->h_StandardGame;
    SAI_fn_bRemoveValueFromTable(&p_stStdGame->ucHitPoints, C_uwSaiFlagsHitPoints);
    SAI_fn_bRemoveValueFromTable(&p_stStdGame->ucHitPointsMax, C_uwSaiFlagsHitPoints);
    SAI_fn_bRemoveValueFromTable(&p_stStdGame->ucHitPointsMaxMax, C_uwSaiFlagsHitPoints);
}

/* ---- Ensemble de collision ---- | EN: ---- Collision set ---- */

/* 0x182480 */
void fn_vCollSetAlloc(tdstEngineObject *p_stObject)
{
    tdstCollSet *p_stCollSet;

    fn_vCheckBlockForAlloc(p_stObject, (void *const *)&p_stObject->h_CollSet);
    p_stCollSet = fn_h_CollSetRealAlloc();
    p_stObject->h_CollSet = p_stCollSet;
    SAI_fn_bInsertCharInTable(&p_stCollSet->ucCollisionFlag, C_uwSaiFlagsCollSet);
    SAI_fn_bInsertCharInTable(&p_stCollSet->ucCollComputeFrequency, C_uwSaiFlagsCollSet);
}

/* Remise à zéro de la priorité du collisionneur et des zones privilégiées
 * EN: Reset of the collider priority and of the privileged zones */
static void fn_vCollSetReset(tdstEngineObject *p_stObject)
{
    p_stObject->h_CollSet->ucColliderPriority = 0;
    p_stObject->h_CollSet->ulFBZddPriviligedZones = 0;
    p_stObject->h_CollSet->ulFBZdePriviligedZones = 0;
    p_stObject->h_CollSet->ulFBZdmPriviligedZones = 0;
    p_stObject->h_CollSet->ulFBZdrPriviligedZones = 0;
}

/* 0x182140 — initialisations 0, 1 et 3 : valeurs sauvegardées et remise à zéro ; 2 et 4 : remise à zéro
 * EN: initializations 0, 1 and 3: saved values and reset; 2 and 4: reset */
void fn_vCollSetInit(tdstEngineObject *p_stObject, ubiU32 eObjectInit)
{
    fn_vCheckBlock(p_stObject, (void *const *)&p_stObject->h_CollSet);
    switch ((ubiS32)eObjectInit) {
    case 0:
    case 1:
    case 3:
        SAI_fn_bInsertCharInTable(&p_stObject->h_CollSet->ucCollisionFlag, C_uwSaiFlagsCollSet);
        SAI_fn_bInsertCharInTable(&p_stObject->h_CollSet->ucCollComputeFrequency, C_uwSaiFlagsCollSet);
        fn_vCollSetReset(p_stObject);
        break;
    case 2:
    case 4:
        fn_vCollSetReset(p_stObject);
        break;
    }
}

/* 0x182050 */
void fn_vCollSetDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit)
{
    fn_vCheckBlock(p_stObject, (void *const *)&p_stObject->h_CollSet);
}

/* 0x1822e0 */
void fn_vCollSetFree(tdstEngineObject *p_stObject)
{
    tdstCollSet *p_stCollSet;

    fn_vCheckBlock(p_stObject, (void *const *)&p_stObject->h_CollSet);
    p_stCollSet = p_stObject->h_CollSet;
    SAI_fn_bRemoveValueFromTable(&p_stCollSet->ucCollisionFlag, C_uwSaiFlagsCollSet);
    SAI_fn_bRemoveValueFromTable(&p_stCollSet->ucCollComputeFrequency, C_uwSaiFlagsCollSet);
}

/* ---- Dynamique ---- | EN: ---- Dynamics ---- */

/* 0x182de0 — alloue la dynamique de la taille demandée (0 : base, 1 : avancée, 2 : complexe), dans le canal des
 * objets « always » si bAlways, avec un compte rendu si bReport
 * EN: allocates the dynamics of the requested size (0: base, 1: advanced, 2: complex), in the channel of the
 * "always" objects if bAlways, with a report if bReport */
void fn_v_DynamicAlloc(tdstDynam *p_stDynam, ubiS32 eDynamicSize, ubiU8 bReport, ubiU8 bAlways)
{
    DNM_stDynamics *p_stDynamics = NULL;
    ubiU8 ucChannel = bAlways ? 1 : 0;
    ubiU32 ulFlags;

    switch (eDynamicSize) {
    case 0:
        p_stDynamics = (DNM_stDynamics *)HMU_fn_p_vMalloc(C_ulDynamicsBaseSize, ucChannel);
        p_stDynamics->ulEndFlags = (p_stDynamics->ulEndFlags & ~C_ulDynEndFlag_SizeMask) | C_ulDynEndFlag_Base;
        break;
    case 1:
        p_stDynamics = (DNM_stDynamics *)HMU_fn_p_vMalloc(C_ulDynamicsAdvancedSize, ucChannel);
        p_stDynamics->ulEndFlags = (p_stDynamics->ulEndFlags & ~C_ulDynEndFlag_SizeMask) | C_ulDynEndFlag_Advanced;
        break;
    case 2:
        p_stDynamics = (DNM_stDynamics *)HMU_fn_p_vMalloc(C_ulDynamicsComplexSize, ucChannel);
        p_stDynamics->ulEndFlags |= C_ulDynEndFlag_Complex;
        break;
    }
    p_stDynam->p_stDynamics = p_stDynamics;
    if (bAlways)
        ulFlags = p_stDynamics->ulEndFlags | C_ulDynEndFlag_Always;
    else
        ulFlags = p_stDynamics->ulEndFlags & ~C_ulDynEndFlag_Always;
    p_stDynamics->ulEndFlags = ulFlags;
    if (bReport)
        p_stDynamics->m_pstReport = HMU_fn_p_vMalloc(C_ulDynamicsReportSize, ucChannel);
    else
        p_stDynamics->m_pstReport = NULL;
    if (bReport)
        p_stDynamics->ulEndFlags |= C_ulDynEndFlag_HasReport;
    else
        p_stDynamics->ulEndFlags &= ~C_ulDynEndFlag_HasReport;
}

/* 0x183030 — crée le bloc de dynamique (dynamique de base, sans compte rendu)
 * EN: creates the dynamics block (base dynamics, without report) */
void fn_vDynamAlloc(tdstEngineObject *p_stObject)
{
    tdstDynam *p_stDynam;

    fn_vCheckBlockForAlloc(p_stObject, (void *const *)&p_stObject->h_Dynam);
    p_stDynam = (tdstDynam *)HMU_fn_p_vMalloc(sizeof(tdstDynam), 0);
    p_stDynam->p_stParsingDatas = HMU_fn_p_vMalloc(28, 0);
    p_stObject->h_Dynam = p_stDynam;
    fn_v_DynamicAlloc(p_stObject->h_Dynam, 0, 0, fn_ucIsAnAlwaysObject(p_stObject));
}

/* 0x1829c0 — à la désinitialisation 1, libère la dynamique d'un objet « always »
 * EN: on deinitialization 1, frees the dynamics of an "always" object */
void fn_vDynamDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit)
{
    DNM_stDynamics *p_stDynamics;

    fn_vCheckBlock(p_stObject, (void *const *)&p_stObject->h_Dynam);
    if ((ubiS32)eObjectInit != 1)
        return;
    p_stDynamics = p_stObject->h_Dynam->p_stDynamics;
    if (p_stDynamics == NULL || !(p_stDynamics->ulEndFlags & C_ulDynEndFlag_Always))
        return;
    fn_v_DynamicFree(p_stObject->h_Dynam);
}

/* 0x182c10 */
void fn_vDynamFree(tdstEngineObject *p_stObject)
{
    fn_vCheckBlock(p_stObject, (void *const *)&p_stObject->h_Dynam);
    fn_v_DynamicFree(p_stObject->h_Dynam);
}

/* ---- Informations de secteur ---- | EN: ---- Sector information ---- */

/* 0x189250 */
void fn_vSectInfoAlloc(tdstEngineObject *p_stObject)
{
    tdstSectInfo *p_stSectInfo;

    fn_vCheckBlockForAlloc(p_stObject, (void *const *)&p_stObject->h_SectInfo);
    p_stSectInfo = (tdstSectInfo *)HMU_fn_p_vMalloc(sizeof(tdstSectInfo), 0);
    p_stSectInfo->hNodeInSector = SECT_fn_hCreateElementLstCharacter();
    p_stObject->h_SectInfo = p_stSectInfo;
}

/* 0x188c40 — aux désinitialisations 1 à 5, retire le personnage des listes de son secteur
 * EN: on deinitializations 1 to 5, removes the character from the lists of its sector */
void fn_vSectInfoDesinit(tdstEngineObject *p_stObject, ubiU32 eObjectInit)
{
    HIE_tdstSuperObject *hSO;

    fn_vCheckBlock(p_stObject, (void *const *)&p_stObject->h_SectInfo);
    if ((ubiS32)eObjectInit >= 6 || (ubiS32)eObjectInit < 1)
        return;
    if (fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame) == NULL)
        return;
    hSO = fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame);
    fn_vRemoveObjectInSectorList(hSO);
}

/* 0x188a10 — place le personnage dans le secteur où se trouve le point (le dernier secteur à défaut)
 * EN: places the character in the sector where the point is (the last sector failing that) */
void fn_vSectInfoInitForSingleCharacter(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stPosition)
{
    tdstSectInfo *p_stSectInfo = M_hEngineObject(hSO)->h_SectInfo;
    HIE_tdstSuperObject *hSector;
    tdstMSLight *p_stMSLight;

    hSector = SECT_fn_hResearchInWhatSectorIAm(GAM_g_hSectorWorld, p_stPosition);
    if (hSector == NULL)
        hSector = HIE_fn_hGetChildNumber(GAM_g_hSectorWorld, GAM_g_hSectorWorld->lNumberOfElements - 1);
    p_stSectInfo->hCurrentSector = hSector;
    SECT_fn_vSetCharacterPointerInCharacterList(p_stSectInfo->hNodeInSector, hSO);
    p_stMSLight = M_hEngineObject(hSO)->h_MSLight;
    if (p_stMSLight != NULL) {
        GLI_tdstLight *p_stLight = fn_p_stMSLightGetLight(p_stMSLight);

        SECT_fn_vSetHandleOfLightsInDNMLightsList(fn_hMSLightGetLightNodeInSector(p_stMSLight), p_stLight);
    }
    fn_vInsertObjectInSectorList(p_stSectInfo->hCurrentSector, hSO);
}
