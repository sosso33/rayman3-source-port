/*
 * blocs_objet.c — blocs de l'objet moteur d'un perso (données 3D, jeu standard, mécanique, ensemble de
 * collision, chemin, lumière, son) : copie d'un perso vers son clone, initialisations.
 * Les fonctions de copie reçoivent (destination, source).
 *
 * EN: blocs_objet.c — blocks of a character's engine object (3D data, standard game, mechanics, collision set,
 * path, light, sound): copy from a character to its clone, initializations.
 * The copy functions receive (destination, source).
 */
#include "ai_interp.h"
#include "../platform/r3_port.h"
#include "../cs/cs_types.h"

/* Types d'initialisation de l'arbre des objets (tdeObjectTreeInit ; noms supposés, d'après Rayman 2)
 * EN: Initialization types of the object tree (tdeObjectTreeInit; assumed names, after Rayman 2) */
#define AI_C_eOTI_WhenGameStart 0
#define AI_C_eOTI_MapLoaded 1
#define AI_C_eOTI_ReinitTheMap 2
#define AI_C_eOTI_LoadSavedGame 3
#define AI_C_eOTI_PlayerDead 4
#define AI_C_eOTI_AlwaysCreated 5

#define AI_C_lMSWayNoIndex (-1)               /* chemin : pas de point courant | EN: path: no current point */
#define AI_C_eObjectInitLast 5                /* types d'initialisation 0 à 4 : mécanique réinitialisée
                                               * EN: initialization types 0 to 4: mechanics reset */

extern ubiU8 DNM_g_bNoMechanicInit;

void fn_vPushAllocModeAccordingToEngineObject(tdstEngineObject *p_stObject);
void GAM_fn_vPopAllocMode(void);
void DNM_fn_vInitBaseMechanic(DNM_stDynamics *p_stDynamics);
ubiU8 fn_bScriptTransitionDeallocationCondition(void);
void WPG_fn_vDestroy(WP_tdstGraph *hGraph);
void GLI_vCopyLight(struct GLI_tdstLight *p_stDst, struct GLI_tdstLight *p_stSrc);
void Erm_fn_ClearLastError(ubiU32 ulChannel);
void GLI_vStoreLightForInit(struct GLI_tdstLight *p_stLight, ubiU16 uwFlags);
ubiU8 SAI_fn_bInsertMTHVectorInTable(void *p_vData, ubiU16 uwFlags);
ubiU8 SAI_fn_bInsertCharInTable(void *p_vData, ubiU16 uwFlags);
ubiU8 SAI_fn_bInsertMTHRealInTable(void *p_vData, ubiU16 uwFlags);
ubiS32 GLI_lGetLightType(struct GLI_tdstLight *p_stLight);
void *fn_pCreateSphere(MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ, MTH_tdxReal xRadius);
void *fn_pCreateCone(MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ, MTH_tdxReal xSize);
HIE_tdstSuperObject *fn_h_StandardGameGetSuperObject(tdstStandardGame *p_stStandardGame);
double GLI_xSetLightMatrix(struct GLI_tdstLight *p_stLight, MAT_tdstTransformation *p_stMatrix);

ubiU8 fn_ucIsAnAlwaysObject(tdstEngineObject *p_stObject);
void HMU_fn_vFree(void **p_p_vBlock, ubiU8 ucChannel);
void fn_v_DynamicAlloc(tdstDynam *p_stDynam, ubiS32 eDynamicSize, ubiU8 bReport, ubiU8 bAlways);
void DNM_fn_vDynamicsCopyClone(DNM_stDynamics *p_stDst, DNM_stDynamics *p_stSrc);

ubiU8 fn_ucIsAnAlwaysModel(tdstEngineObject *p_stObject);
ubiU8 fn_bIsInFix(tdstEngineObject *p_stObject);
ubiU8 SAI_fn_bInsertBoolInTable(void *p_vData, ubiU8 bValue, ubiU16 uwFlags);
void fn_vSectInfoInitForSingleCharacter(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stPosition);

HIE_tdstSuperObject *SECT_fn_hResearchInWhatSectorIAm(HIE_tdstSuperObject *hFatherSector, MTH3D_tdstVector *p_stPoint);
HIE_tdstSuperObject *HIE_fn_hGetChildNumber(HIE_tdstSuperObject *hSO, ubiS32 lIndex);
void SECT_fn_vSetCharacterPointerInCharacterList(SECT_tdstListOfSOCharacters *hNode, HIE_tdstSuperObject *hSO);
void SECT_fn_vIsolateCharListNode(SECT_tdstListOfSOCharacters *hNode);
void SECT_fn_vAddHeadCharListNode(HIE_tdstSuperObject *hSector, SECT_tdstListOfSOCharacters *hNode);
void SECT_fn_vAddTailCharListNode(HIE_tdstSuperObject *hSector, SECT_tdstListOfSOCharacters *hNode);
struct GLI_tdstLight *fn_p_stMSLightGetLight(tdstMSLight *p_stMSLight);
SECT_tdstListOfDNMLights *fn_hMSLightGetLightNodeInSector(tdstMSLight *p_stMSLight);
void SECT_fn_vSetHandleOfLightsInDNMLightsList(SECT_tdstListOfDNMLights *hNode, struct GLI_tdstLight *hLight);
ubiU8 fn_bMSLightGetLocalLight(tdstMSLight *p_stMSLight);
ubiU8 fn_bMSLightGetOnlyLocalLight(tdstMSLight *p_stMSLight);
void SECT_fn_vIsolateDNMLightsListNode(SECT_tdstListOfDNMLights *hNode);
void SECT_fn_vAddTailDNMLightsListNode(HIE_tdstSuperObject *hSector, SECT_tdstListOfDNMLights *hNode);

extern ubiU8 GAM_g_ucModuleId;
extern HIE_tdstSuperObject *GAM_g_hSectorWorld;

/* Contrôles communs des blocs de l'objet moteur (comme src/ai_engine) : erreur 14 sans objet moteur, 15 sans
 * bloc ; le bloc est lu même sans objet moteur
 * EN: Common checks of the engine object's blocks (like src/ai_engine): error 14 without an engine object, 15
 * without a block; the block is read even without an engine object */
#define AI_C_uwErmCallerEngineObject 48
#define AI_C_uwErmErrorNoEngineObject 14
#define AI_C_uwErmErrorNoBlock 15

static void fn_vEngineObjectError(ubiU16 uwError)
{
    Erm_fn_ClearLastError(0);
    Erm_fn_v_UpdateLastError(AI_C_uwErmCallerEngineObject, GAM_g_ucModuleId, 0, uwError, -1, 255, 255, NULL);
}

static void fn_vCheckBlock(tdstEngineObject *p_stObject, void *const *p_hBlock)
{
    if (p_stObject == NULL)
        fn_vEngineObjectError(AI_C_uwErmErrorNoEngineObject);
    if (*p_hBlock == NULL)
        fn_vEngineObjectError(AI_C_uwErmErrorNoBlock);
}

/* Tailles copiées par les fonctions de clonage : celles des structures (32 bits : 68, 16, 100 et 436 octets dans
 * l'original). En natif les pointeurs font 8 octets et ces tailles codées en dur ne copiaient qu'un début de bloc
 * (ensemble de collision : ni les zones courantes ZDM/ZDR, ni les zones privilégiées, ni les drapeaux).
 * EN: Sizes copied by the cloning functions: those of the structures (32-bit: 68, 16, 100 and 436 bytes in the
 * original). In native, pointers are 8 bytes and these hardcoded sizes only copied the beginning of a block
 * (collision set: neither the current ZDM/ZDR zones, nor the preferred zones, nor the flags). */
#define AI_C_ulCollSetCopySize __builtin_offsetof(tdstCollSet, a_hColliderActors)   /* zones à drapeaux, pas les collisionneurs
                                                                                     * EN: zones with flags, not the colliders */
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(AI_C_ulCollSetCopySize == 68, "copie de tdstCollSet");
_Static_assert(sizeof(tdstMSSound) == 16, "tdstMSSound");
_Static_assert(sizeof(tdstStandardGame) == 100, "tdstStandardGame");
_Static_assert(sizeof(tdst3dData) == 436, "tdst3dData");
#endif

/* 0x181fc0 — copie l'ensemble de collision jusqu'aux drapeaux (+0x44 en 32 bits), sans les collisionneurs
 * EN: copies the collision set up to the flags (+0x44 in 32-bit), without the colliders */
void fn_vCollSetCopyClone(tdstEngineObject *p_stDst, tdstEngineObject *p_stSrc)
{
    R3_MemMove(p_stDst->h_CollSet, p_stSrc->h_CollSet, AI_C_ulCollSetCopySize);
}

/* 0x1868f0 */
void fn_vMSSoundCopyClone(tdstEngineObject *p_stDst, tdstEngineObject *p_stSrc)
{
    R3_MemMove(p_stDst->h_MSSound, p_stSrc->h_MSSound, sizeof(tdstMSSound));
}

/* 0x189b00 */
void fn_vStdGameCopyClone(tdstEngineObject *p_stDst, tdstEngineObject *p_stSrc)
{
    R3_MemMove(p_stDst->h_StandardGame, p_stSrc->h_StandardGame, sizeof(tdstStandardGame));
}

/* 0x17d750 — copie les données 3D en gardant les tableaux propres au clone (canaux, éléments 3D, morphing)
 * EN: copies the 3D data while keeping the clone's own arrays (channels, 3D elements, morphing) */
void fn_v3dDataCopyClone(tdstEngineObject *p_stDst, tdstEngineObject *p_stSrc)
{
    tdst3dData *p_stDst3d = p_stDst->h_3dData;
    tdstAChannel *hArrayOfChannels = p_stDst3d->hArrayOfChannels;
    tdstElement3d *p_stArrayOfElts3d = p_stDst3d->p_stArrayOfElts3d;
    tdstAChannel *hFirstActiveChannel = p_stDst3d->hFirstActiveChannel;
    tdstMorphList *hMorphChannelList = p_stDst3d->hMorphChannelList;
    ubiU16 wSizeOfArrayOfElts3d = p_stDst3d->wSizeOfArrayOfElts3d;

    R3_MemMove(p_stDst3d, p_stSrc->h_3dData, sizeof(tdst3dData));
    p_stDst->h_3dData->hArrayOfChannels = hArrayOfChannels;
    p_stDst->h_3dData->p_stArrayOfElts3d = p_stArrayOfElts3d;
    p_stDst->h_3dData->hFirstActiveChannel = hFirstActiveChannel;
    p_stDst->h_3dData->hMorphChannelList = hMorphChannelList;
    p_stDst->h_3dData->wSizeOfArrayOfElts3d = wSizeOfArrayOfElts3d;
}

/* 0x185bf0 — copie la lumière en gardant la lumière GLI (recopiée à part) et le maillon de secteur du clone
 * EN: copies the light while keeping the GLI light (copied separately) and the clone's sector link */
void fn_vLightCopyClone(tdstEngineObject *p_stDst, tdstEngineObject *p_stSrc)
{
    tdstMSLight *p_stDstLight = p_stDst->h_MSLight;
    struct GLI_tdstLight *p_stLight = p_stDstLight->p_stLight;
    SECT_tdstListOfDNMLights *hLightInSector = p_stDstLight->hLightInSector;

    R3_MemMove(p_stDstLight, p_stSrc->h_MSLight, sizeof(tdstMSLight));
    p_stDst->h_MSLight->p_stLight = p_stLight;
    GLI_vCopyLight(p_stDst->h_MSLight->p_stLight, p_stSrc->h_MSLight->p_stLight);
    p_stDst->h_MSLight->hLightInSector = hLightInSector;
}

/* Oublie le chemin (graphe détruit si la désallocation est permise) : MSWay_fn_vDesinitPath développé
 * EN: Forgets the path (graph destroyed if deallocation is allowed): MSWay_fn_vDesinitPath expanded */
static void fn_vDesinitPath(tdstMSWay *p_stMSWay)
{
    if (p_stMSWay == NULL)
        return;
    if (fn_bScriptTransitionDeallocationCondition() && p_stMSWay->m_hPath != NULL)
        WPG_fn_vDestroy(p_stMSWay->m_hPath);
    p_stMSWay->m_hPath = NULL;
    p_stMSWay->m_lIndex = AI_C_lMSWayNoIndex;
    p_stMSWay->m_bIsCircular = 0;
}

/* 0x187970 — chemin du clone : oublié, recopié, puis oublié à nouveau (le chemin copié est donc perdu, et son
 * graphe détruit si la désallocation est permise ; fidèle à l'original)
 * EN: path of the clone: forgotten, copied, then forgotten again (the copied path is therefore lost, and its
 * graph destroyed if deallocation is allowed; faithful to the original) */
void fn_vMSWayCopyClone(tdstEngineObject *p_stDst, tdstEngineObject *p_stSrc)
{
    fn_vDesinitPath(p_stDst->h_MSWay);
    R3_MemMove(p_stDst->h_MSWay, p_stSrc->h_MSWay, sizeof(tdstMSWay));
    fn_vDesinitPath(p_stDst->h_MSWay);
}

/* 0x182b30 — initialisations 0 à 4 : mécanique de base et données de lecture remises à zéro, sauf si
 * DNM_g_bNoMechanicInit
 * EN: initializations 0 to 4: basic mechanics and read data reset to zero, unless DNM_g_bNoMechanicInit */
void fn_vDynamInit(tdstEngineObject *p_stObject, ubiS32 eObjectInit)
{
    fn_vPushAllocModeAccordingToEngineObject(p_stObject);
    if (eObjectInit >= 0 && eObjectInit < AI_C_eObjectInitLast && (ubiS8)DNM_g_bNoMechanicInit == 0) {
        DNM_fn_vInitBaseMechanic(p_stObject->h_Dynam->p_stDynamics);
        memset(p_stObject->h_Dynam->p_stParsingDatas, 0, 28);
    }
    GAM_fn_vPopAllocMode();
}

#define AI_C_uwSaiLightFlags 50               /* drapeaux de sauvegarde des valeurs de la lumière
                                               * EN: save flags of the light's values */
#define AI_C_lLightTypeSpot 3                 /* type de lumière GLI « spot » (supposé) : cône
                                               * EN: GLI light type "spot" (assumed): cone */
#define AI_C_xLightSphereRadius 0.2f
#define AI_C_xLightConeSize 1.0f

/* 0x185dc0 — initialisation de la lumière du perso : à la première (1), valeurs sauvegardées ; à 0 et 1,
 * forme visible (cône pour un spot, sphère sinon) ; de 0 à 5, matrice de la lumière = inverse de la rotation
 * locale du perso
 * EN: initialization of the character's light: on the first (1), values saved; at 0 and 1, visible shape (cone
 * for a spot, sphere otherwise); from 0 to 5, light matrix = inverse of the character's local rotation */
void fn_vLightInit(tdstEngineObject *p_stObject, ubiS32 eObjectInit)
{
    tdstMSLight *p_stLight;
    HIE_tdstSuperObject *hSO;
    MAT_tdstTransformation stMatrix;

    fn_vCheckBlock(p_stObject, (void *const *)&p_stObject->h_MSLight);
    if (eObjectInit < 0 || eObjectInit >= 6)
        return;
    if (eObjectInit <= 1) {
        if (eObjectInit == 1) {
            p_stLight = p_stObject->h_MSLight;
            GLI_vStoreLightForInit(p_stLight->p_stLight, AI_C_uwSaiLightFlags);
            SAI_fn_bInsertMTHVectorInTable(&p_stLight->stOffsetVect, AI_C_uwSaiLightFlags);
            SAI_fn_bInsertMTHVectorInTable(&p_stLight->stAngle, AI_C_uwSaiLightFlags);
            SAI_fn_bInsertCharInTable(&p_stLight->bPulsing, AI_C_uwSaiLightFlags);
            SAI_fn_bInsertMTHRealInTable(&p_stLight->xStepPulse, AI_C_uwSaiLightFlags);
            SAI_fn_bInsertMTHRealInTable(&p_stLight->xMaxRangePulse, AI_C_uwSaiLightFlags);
            SAI_fn_bInsertCharInTable(&p_stLight->bLocalLight, AI_C_uwSaiLightFlags);
            SAI_fn_bInsertCharInTable(&p_stLight->bOnlyLocalLight, AI_C_uwSaiLightFlags);
            SAI_fn_bInsertCharInTable(&p_stLight->bGiroPhare, AI_C_uwSaiLightFlags);
            SAI_fn_bInsertMTHRealInTable(&p_stLight->xStepGiro, AI_C_uwSaiLightFlags);
            SAI_fn_bInsertMTHRealInTable(&p_stLight->xGiroAngle, AI_C_uwSaiLightFlags);
        }
        if ((ubiU16)GLI_lGetLightType(p_stObject->h_MSLight->p_stLight) == AI_C_lLightTypeSpot) {
            p_stLight = p_stObject->h_MSLight;
            p_stObject->h_MSLight->p_stVisuLight = fn_pCreateCone(p_stLight->stOffsetVect.xX, p_stLight->stOffsetVect.xY,
                                                                  p_stLight->stOffsetVect.xZ, AI_C_xLightConeSize);
        } else {
            p_stLight = p_stObject->h_MSLight;
            p_stObject->h_MSLight->p_stVisuLight = fn_pCreateSphere(p_stLight->stOffsetVect.xX, p_stLight->stOffsetVect.xY,
                                                                    p_stLight->stOffsetVect.xZ, AI_C_xLightSphereRadius);
        }
    }
    hSO = fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame);
    if (hSO == NULL)
        return;
    MAT_fn_vInvertRotation(&stMatrix, (MAT_tdstTransformation *)hSO->hLocalMatrix);
    MAT_fn_vNormalize(&stMatrix);
    GLI_xSetLightMatrix(p_stObject->h_MSLight->p_stLight, &stMatrix);
}

/* Drapeaux de taille et d'allocation de la mécanique (DNM_stDynamics.ulEndFlags ; noms supposés)
 * EN: Size and allocation flags of the mechanics (DNM_stDynamics.ulEndFlags; assumed names) */
#define AI_C_ulDynamicsSizeBase 0x00000001u
#define AI_C_ulDynamicsSizeAdvanced 0x00000002u
#define AI_C_ulDynamicsSizeComplex 0x00000004u
#define AI_C_ulDynamicsReport 0x00004000u      /* compte rendu alloué | EN: report allocated */
#define AI_C_ulDynamicsOwnMemory 0x00040000u   /* mécanique allouée pour un objet « always »
                                                * EN: mechanics allocated for an "always" object */
#define AI_C_ucDynamicsReportShift 14
#define AI_C_eDynamicSizeBase 0
#define AI_C_eDynamicSizeAdvanced 1
#define AI_C_eDynamicSizeComplex 2

/* 0x1827b0 — mécanique du clone : réallouée si sa taille ou la présence du compte rendu diffère de la source,
 * puis copiée (mécanique, données de lecture, mécanique utilisée)
 * EN: mechanics of the clone: reallocated if its size or the presence of the report differs from the source,
 * then copied (mechanics, read data, mechanics used) */
void fn_vDynamCopyClone(tdstEngineObject *p_stDst, tdstEngineObject *p_stSrc)
{
    tdstDynam *p_stSrcDynam = p_stSrc->h_Dynam;
    tdstDynam *p_stDstDynam = p_stDst->h_Dynam;
    DNM_stDynamics *p_stSrcDynamics = p_stSrcDynam->p_stDynamics;
    DNM_stDynamics *p_stDstDynamics = p_stDstDynam->p_stDynamics;
    DNM_stDynamics *p_stOld;
    ubiU8 bRealloc = 1, bAlways;
    ubiU32 ulSrcFlags;
    ubiS32 eSize;

    AI_M_Materialize(p_stDstDynamics);     /* lue par l'original avant le test
                                            * EN: read by the original before the test */
    if (p_stSrcDynamics == NULL)
        return;
    bAlways = fn_ucIsAnAlwaysObject(p_stDst);
    ulSrcFlags = p_stSrcDynamics->ulEndFlags;
    if (ulSrcFlags & AI_C_ulDynamicsSizeComplex)
        eSize = AI_C_eDynamicSizeComplex;
    else if (ulSrcFlags & AI_C_ulDynamicsSizeAdvanced)
        eSize = AI_C_eDynamicSizeAdvanced;
    else
        eSize = AI_C_eDynamicSizeBase;

    if (p_stDstDynamics != NULL) {
        if (eSize == AI_C_eDynamicSizeAdvanced)
            bRealloc = (p_stDstDynamics->ulEndFlags & AI_C_ulDynamicsSizeAdvanced) == 0;
        else if (eSize == AI_C_eDynamicSizeBase)
            bRealloc = (p_stDstDynamics->ulEndFlags & AI_C_ulDynamicsSizeBase) == 0;
        else
            bRealloc = (p_stDstDynamics->ulEndFlags & AI_C_ulDynamicsSizeComplex) == 0;
        if (((ulSrcFlags >> AI_C_ucDynamicsReportShift) & 1) !=
            ((p_stDstDynamics->ulEndFlags >> AI_C_ucDynamicsReportShift) & 1))
            bRealloc = 1;
        if (bRealloc) {
            p_stOld = p_stDstDynam->p_stDynamics;
            if (p_stOld != NULL) {
                if (p_stOld->ulEndFlags & AI_C_ulDynamicsOwnMemory) {
                    if (p_stOld->ulEndFlags & AI_C_ulDynamicsReport)
                        HMU_fn_vFree((void **)&p_stOld->m_pstReport, 1);
                    HMU_fn_vFree((void **)&p_stOld, 1);
                }
                p_stDstDynam->p_stDynamics = NULL;
            }
        }
    }
    if (bRealloc)
        fn_v_DynamicAlloc(p_stDstDynam, eSize,
                          (ubiU8)((p_stSrcDynamics->ulEndFlags >> AI_C_ucDynamicsReportShift) & 1), bAlways);
    DNM_fn_vDynamicsCopyClone(p_stDstDynam->p_stDynamics, p_stSrcDynam->p_stDynamics);
    R3_MemMove(p_stDstDynam->p_stParsingDatas, p_stSrcDynam->p_stParsingDatas, 28);
    p_stDstDynam->eUsedMechanics = p_stSrcDynam->eUsedMechanics;
    if (bAlways)
        p_stDstDynam->p_stDynamics->ulEndFlags |= AI_C_ulDynamicsOwnMemory;
    else
        p_stDstDynam->p_stDynamics->ulEndFlags &= ~AI_C_ulDynamicsOwnMemory;
}

/* Jeu standard : bits de ucMiscFlags et de ulCustomBits utilisés ici (noms supposés)
 * EN: Standard game: bits of ucMiscFlags and ulCustomBits used here (assumed names) */
#define AI_C_ucMiscFlagDesactivated 0x01
#define AI_C_ucMiscFlagOutOfZone 0x02
#define AI_C_ucMiscFlagNoSaveInit 0x08        /* valeurs initiales déjà figées | EN: initial values already frozen */
#define AI_C_ucMiscFlagsSaved 0x07            /* bits repris de ucSaveMiscFlags | EN: bits taken from ucSaveMiscFlags */
#define AI_C_ulCustomBitKeepHitPoints 0x80000000u /* points de vie gardés d'une carte à l'autre (supposé)
                                                   * EN: hit points kept from one map to the next (assumed) */
#define AI_C_ucInitFlagAlways 5               /* eInitFlagWhenDeadOrTaken : toujours réinitialisé (supposé)
                                               * EN: eInitFlagWhenDeadOrTaken: always reinitialized (assumed) */
#define AI_C_uwSaiStdGameFlags 512
#define AI_C_uwSaiHitPointsFlags 128

/* Repositionne le perso dans son secteur d'après sa matrice globale
 * EN: Repositions the character in its sector according to its global matrix */
static void fn_vStdGameReinitSector(tdstEngineObject *p_stObject)
{
    MTH3D_tdstVector stPosition =
        *(MTH3D_tdstVector *)&p_stObject->h_3dData->p_stGLIObjectAbsoluteMatrix->stTransformMatrix.stCol_3;

    fn_vSectInfoInitForSingleCharacter(
        p_stObject->h_StandardGame != NULL ? p_stObject->h_StandardGame->h_SuperObject : NULL, &stPosition);
}

/* 0x189d70 — initialisation du jeu standard selon le type d'initialisation : bits personnalisés repris,
 * activation, secteur, valeurs sauvegardées (points de vie, drapeaux)
 * EN: initialization of the standard game according to the initialization type: custom bits restored,
 * activation, sector, saved values (hit points, flags) */
void fn_vStdGameInit(tdstEngineObject *p_stObject, ubiS32 eObjectInit)
{
    tdstStandardGame *p_stStdGame;
    ubiU8 ucMisc;

    fn_vCheckBlock(p_stObject, (void *const *)&p_stObject->h_StandardGame);
    p_stObject->h_StandardGame->ulLastTrame = 0;
    fn_ucIsAnAlwaysObject(p_stObject);
    if (eObjectInit == AI_C_eOTI_ReinitTheMap || eObjectInit == AI_C_eOTI_PlayerDead ||
        (eObjectInit == AI_C_eOTI_MapLoaded && fn_bIsInFix(p_stObject))) {
        p_stObject->h_StandardGame->ulCustomBits = p_stObject->h_StandardGame->ulSaveCustomBits;
        p_stObject->h_StandardGame->ulAICustomBits = p_stObject->h_StandardGame->ulSaveAICustomBits;
    }

    switch (eObjectInit) {
    case AI_C_eOTI_ReinitTheMap:
        if (fn_ucIsAnAlwaysModel(p_stObject))
            break;
        p_stObject->h_StandardGame->ucMiscFlags &= ~AI_C_ucMiscFlagDesactivated;
        p_stObject->h_StandardGame->ucMiscFlags |= AI_C_ucMiscFlagOutOfZone;
        fn_vStdGameReinitSector(p_stObject);
        break;
    case AI_C_eOTI_AlwaysCreated:
        if (fn_ucIsAnAlwaysModel(p_stObject))
            break;
        p_stObject->h_StandardGame->ucMiscFlags |= AI_C_ucMiscFlagOutOfZone;
        fn_vStdGameReinitSector(p_stObject);
        break;
    case AI_C_eOTI_PlayerDead:
        if (fn_ucIsAnAlwaysModel(p_stObject))
            break;
        p_stStdGame = p_stObject->h_StandardGame;
        ucMisc = p_stStdGame->ucMiscFlags;
        if ((ucMisc & AI_C_ucMiscFlagDesactivated) && !(ucMisc & AI_C_ucMiscFlagOutOfZone))
            break;
        p_stStdGame->ucMiscFlags &= ~AI_C_ucMiscFlagDesactivated;
        p_stObject->h_StandardGame->ucMiscFlags |= AI_C_ucMiscFlagOutOfZone;
        fn_vStdGameReinitSector(p_stObject);
        break;
    case AI_C_eOTI_LoadSavedGame:
        if (fn_ucIsAnAlwaysModel(p_stObject))
            break;
        p_stStdGame = p_stObject->h_StandardGame;
        if (p_stStdGame->eInitFlagWhenDeadOrTaken == AI_C_ucInitFlagAlways) {
            ucMisc = p_stStdGame->ucMiscFlags;
            if (ucMisc & AI_C_ucMiscFlagDesactivated)
                p_stStdGame->ucMiscFlags = ucMisc | AI_C_ucMiscFlagOutOfZone;
            else
                p_stStdGame->ucMiscFlags = ucMisc & ~AI_C_ucMiscFlagOutOfZone;
        }
        fn_vStdGameReinitSector(p_stObject);
        break;
    case AI_C_eOTI_MapLoaded:
        if (p_stObject->h_StandardGame->eInitFlagWhenDeadOrTaken == AI_C_ucInitFlagAlways)
            SAI_fn_bInsertBoolInTable(&p_stObject->h_StandardGame->ucMiscFlags, 1, AI_C_uwSaiStdGameFlags);
        p_stObject->h_StandardGame->ucMiscFlags |= AI_C_ucMiscFlagOutOfZone;
        p_stStdGame = p_stObject->h_StandardGame;
        if (p_stStdGame->ulCustomBits & AI_C_ulCustomBitKeepHitPoints) {
            SAI_fn_bInsertCharInTable(&p_stStdGame->ucHitPoints, AI_C_uwSaiHitPointsFlags);
            SAI_fn_bInsertCharInTable(&p_stStdGame->ucHitPointsMax, AI_C_uwSaiHitPointsFlags);
            SAI_fn_bInsertCharInTable(&p_stStdGame->ucHitPointsMaxMax, AI_C_uwSaiHitPointsFlags);
        }
        /* suite commune avec l'initialisation de début de partie
         * EN: continuation shared with the start-of-game initialization */
    case AI_C_eOTI_WhenGameStart:
        p_stStdGame = p_stObject->h_StandardGame;
        if (p_stStdGame->ucMiscFlags & AI_C_ucMiscFlagNoSaveInit)
            break;
        p_stStdGame->ucSaveHitPoints = p_stStdGame->ucHitPoints;
        p_stStdGame->ucSaveHitPointsMax = p_stStdGame->ucHitPointsMax;
        p_stStdGame->ucSaveMiscFlags = p_stStdGame->ucMiscFlags & AI_C_ucMiscFlagsSaved;
        p_stStdGame->ulSaveCustomBits = p_stStdGame->ulCustomBits;
        p_stStdGame->ulSaveAICustomBits = p_stStdGame->ulAICustomBits;
        break;
    default:
        break;
    }

    /* points de vie initiaux ; drapeaux initiaux | EN: initial hit points; initial flags */
    p_stStdGame = p_stObject->h_StandardGame;
    if (p_stStdGame->ulCustomBits & AI_C_ulCustomBitKeepHitPoints) {
        if (eObjectInit == AI_C_eOTI_WhenGameStart)
            p_stStdGame->ucHitPoints = p_stStdGame->ucSaveHitPoints;
    } else if (eObjectInit == AI_C_eOTI_ReinitTheMap || eObjectInit == AI_C_eOTI_PlayerDead ||
               eObjectInit == AI_C_eOTI_WhenGameStart) {
        p_stStdGame->ucHitPoints = p_stStdGame->ucSaveHitPoints;
    }
    if (eObjectInit == AI_C_eOTI_ReinitTheMap || eObjectInit == AI_C_eOTI_MapLoaded)
        p_stStdGame->ucMiscFlags = (p_stStdGame->ucMiscFlags & ~AI_C_ucMiscFlagsSaved) | p_stStdGame->ucSaveMiscFlags;
}

#define AI_C_ulSOFlagOnlyLocalLight 0x00020000u /* drapeau du super-objet : éclairé par sa seule lumière (supposé)
                                                 * EN: superobject flag: lit by its own light only (assumed) */

/* Lumière du perso dans son secteur : drapeau « seulement sa lumière » du super-objet, ou maillon de la liste des
 * lumières déplacé dans le secteur
 * EN: Character's light in its sector: "only its light" flag of the superobject, or link of the light list moved
 * into the sector */
static void fn_vSectInfoPlaceLight(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hSector)
{
    tdstMSLight *p_stMSLight = M_hEngineObject(hSO)->h_MSLight;

    if (p_stMSLight == NULL)
        return;
    if (fn_bMSLightGetLocalLight(p_stMSLight)) {
        if (fn_bMSLightGetOnlyLocalLight(p_stMSLight))
            hSO->ulFlags |= AI_C_ulSOFlagOnlyLocalLight;
        else
            hSO->ulFlags &= ~AI_C_ulSOFlagOnlyLocalLight;
    } else {
        SECT_fn_vIsolateDNMLightsListNode(fn_hMSLightGetLightNodeInSector(p_stMSLight));
        SECT_fn_vAddTailDNMLightsListNode(hSector, fn_hMSLightGetLightNodeInSector(p_stMSLight));
    }
}

/* Lumière GLI du perso rangée dans son maillon de liste des lumières
 * EN: Character's GLI light stored in its light list link */
static void fn_vSectInfoSetLightHandle(HIE_tdstSuperObject *hSO)
{
    tdstMSLight *p_stMSLight = M_hEngineObject(hSO)->h_MSLight;
    struct GLI_tdstLight *p_stLight;

    if (p_stMSLight == NULL)
        return;
    p_stLight = fn_p_stMSLightGetLight(p_stMSLight);
    SECT_fn_vSetHandleOfLightsInDNMLightsList(fn_hMSLightGetLightNodeInSector(p_stMSLight), p_stLight);
}

/* Maillon du perso inséré dans la liste des persos du secteur (en tête pour une plate-forme)
 * EN: Character's link inserted into the sector's character list (at the head for a platform) */
static void fn_vSectInfoInsertInSector(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hSector)
{
    tdstSectInfo *p_stSectInfo = M_hEngineObject(hSO)->h_SectInfo;

    SECT_fn_vIsolateCharListNode(p_stSectInfo->hNodeInSector);
    if (M_hEngineObject(hSO)->h_StandardGame->ucPlatFormType != 0)
        SECT_fn_vAddHeadCharListNode(hSector, p_stSectInfo->hNodeInSector);
    else
        SECT_fn_vAddTailCharListNode(hSector, p_stSectInfo->hNodeInSector);
}

/* 0x188da0 — secteur du perso : recherché d'après sa position (dernier secteur à défaut) aux initialisations 1
 * à 4 (oublié d'abord à la première), gardé à la mort du joueur (5) ; listes de persos et de lumières du secteur,
 * position précédente
 * EN: character's sector: searched according to its position (last sector failing that) at initializations 1 to
 * 4 (forgotten first on the first one), kept on player death (5); sector's character and light lists,
 * previous position */
void fn_vSectInfoInit(tdstEngineObject *p_stObject, ubiS32 eObjectInit)
{
    HIE_tdstSuperObject **p_hSectorWorld = &GAM_g_hSectorWorld;
    HIE_tdstSuperObject *hSO, *hSector;
    tdstSectInfo *p_stSectInfo;
    MTH3D_tdstVector *p_stPos;

    fn_vPushAllocModeAccordingToEngineObject(p_stObject);
    fn_vCheckBlock(p_stObject, (void *const *)&p_stObject->h_SectInfo);
    if (eObjectInit == AI_C_eOTI_AlwaysCreated) {
        if (fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame) != NULL) {
            p_stObject->h_SectInfo->hSectorSynchroCharacter = NULL;
            hSO = fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame);
            p_stPos = (MTH3D_tdstVector *)&((MAT_tdstTransformation *)hSO->hGlobalMatrix)->stTransformMatrix.stCol_3;
            hSector = p_stObject->h_SectInfo->hCurrentSector;
            fn_vSectInfoInsertInSector(hSO, hSector);
            fn_vSectInfoPlaceLight(hSO, hSector);
            SECT_fn_vSetCharacterPointerInCharacterList(p_stObject->h_SectInfo->hNodeInSector, hSO);
            R3_CopyWord(&p_stObject->h_SectInfo->stPreviousPosition.xX, &p_stPos->xX);
            R3_CopyWord(&p_stObject->h_SectInfo->stPreviousPosition.xY, &p_stPos->xY);
            R3_CopyWord(&p_stObject->h_SectInfo->stPreviousPosition.xZ, &p_stPos->xZ);
            fn_vSectInfoSetLightHandle(hSO);
        }
    } else if (eObjectInit >= AI_C_eOTI_MapLoaded && eObjectInit < AI_C_eOTI_AlwaysCreated) {
        if (eObjectInit == AI_C_eOTI_MapLoaded)
            p_stObject->h_SectInfo->hCurrentSector = NULL;
        if (fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame) != NULL) {
            p_stObject->h_SectInfo->hSectorSynchroCharacter = NULL;
            p_stPos = (MTH3D_tdstVector *)&p_stObject->h_3dData->stGLIObjectMatrix.stTransformMatrix.stCol_3;
            hSO = fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame);
            p_stSectInfo = M_hEngineObject(hSO)->h_SectInfo;
            hSector = SECT_fn_hResearchInWhatSectorIAm(*p_hSectorWorld, p_stPos);
            if (hSector == NULL)
                hSector = HIE_fn_hGetChildNumber(*p_hSectorWorld, (*p_hSectorWorld)->lNumberOfElements - 1);
            p_stSectInfo->hCurrentSector = hSector;
            SECT_fn_vSetCharacterPointerInCharacterList(p_stSectInfo->hNodeInSector, hSO);
            fn_vSectInfoSetLightHandle(hSO);
            hSector = p_stSectInfo->hCurrentSector;
            fn_vSectInfoInsertInSector(hSO, hSector);
            fn_vSectInfoPlaceLight(hSO, hSector);
            R3_CopyWord(&p_stObject->h_SectInfo->stPreviousPosition.xX, &p_stPos->xX);
            R3_CopyWord(&p_stObject->h_SectInfo->stPreviousPosition.xY, &p_stPos->xY);
            R3_CopyWord(&p_stObject->h_SectInfo->stPreviousPosition.xZ, &p_stPos->xZ);
        }
    }
    GAM_fn_vPopAllocMode();
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU8 DNM_g_bNoMechanicInit;   /* données+0x255dc8 */
#endif /* R3_NATIVE */
