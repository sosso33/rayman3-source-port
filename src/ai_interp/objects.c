/*
 * objects.c — création, initialisation et destruction des parties « données 3D » et « cerveau » des objets
 * moteur des persos. Globales : src/ai_interp/globals.tsv.
 * EN: objects.c — creation, initialization and destruction of the "3D data" and "brain" parts of the
 * characters' engine objects. Globals: src/ai_interp/globals.tsv.
 */
#include "ai_interp.h"

extern ubiU8 GAM_g_ucModuleId;

void Erm_fn_ClearLastError(ubiU32 ulChannel);
void MAT_fn_vSetIdentity(MAT_tdstTransformation *p_stT);
ubiS32 RND_fn_lGetLongRandomValue(ubiU32 ulChannel, ubiS32 lMin, ubiS32 lMax);
ubiU8 SAI_fn_bRemoveValueFromTable(void *p_vData, ubiU16 uwFlags);
void PLA_fn_vDesInitAllChildOfCharacter(HIE_tdstSuperObject *hSO, tdstEngineObject *p_stEngineObject);
void fn_vFreeMorphList(tdstMorphList **p_hMorphList);
HIE_tdstSuperObject *fn_h_StandardGameGetSuperObject(void *p_stStdGame);
void fn_vSimulateMindAllocationFromAnotherMind(AI_tdstMind *p_stMind1, AI_tdstMind *p_stMind2);
void fn_v3dDataSetBrainComputationFrequency(tdst3dData *p_st3dData, ubiU8 ucFrequency);
void fn_v3dDataSetLightComputationFrequency(tdst3dData *p_st3dData, ubiU8 ucFrequency);
AI_tdstMind *fn_pstAllocMind(void);

/* Erreurs du module GAM (Erm) | EN: Errors of the GAM module (Erm) */
#define GAM_C_uwErmCaller 48                 /* identifiant d'appelant (supposé) | EN: caller identifier (assumed) */
#define GAM_C_uwErmAlreadyAllocated 13
#define GAM_C_uwErmNullEngineObject 14
#define GAM_C_uwErmNotAllocated 15

/* Types d'initialisation d'un objet (tdeObjectTreeInit) | EN: Initialization types of an object (tdeObjectTreeInit) */
#define OTI_C_eReinitTheMap 1                /* (supposé) */

#define AI_C_ulUninitialized 0xcdcdcdcdu      /* motif « non initialisé » | EN: "uninitialized" pattern */
#define AI_C_xDefaultShadowScale 1.0f
#define AI_C_xDefaultSHWHeight 0.2f
#define AI_C_xDefaultDistNoInterpol 30.0f
#define AI_C_xDefaultDistNoMorphing 10.0f
#define AI_C_xDefaultDistNoDEnv 50.0f
#define AI_C_ucDefaultShadowRecLevel 5
#define AI_C_uwSAIFlagsObjectMatrix 50

static void fn_vGameError(ubiU16 uwError)
{
    Erm_fn_ClearLastError(0);
    Erm_fn_v_UpdateLastError(GAM_C_uwErmCaller, GAM_g_ucModuleId, 0, uwError, -1, 255, 255, NULL);
}

/* Libère toutes les animations secondaires en cours (sans désinitialiser leurs événements)
 * EN: Frees all running secondary animations (without deinitializing their events) */
static void fn_vFreeAllSubAnimInUse(tdstEngineObject *p_stEngineObject)
{
    tdstSubAnimInUse *p_stNode = p_stEngineObject->h_3dData->stSubAnimInUse.hFirstElement;
    tdstSubAnimInUse *p_stNext = p_stNode != NULL ? p_stNode->hNextBrother : NULL;

    while (p_stNode != NULL) {
        if (p_stNode->hNextBrother != NULL)
            p_stNode->hNextBrother->hPrevBrother = p_stNode->hPrevBrother;
        if (p_stNode->hPrevBrother != NULL)
            p_stNode->hPrevBrother->hNextBrother = p_stNode->hNextBrother;
        if (p_stNode->hFather != NULL) {
            p_stNode->hFather->lNumberOfElements--;
            if (p_stNode->hFather->hFirstElement == p_stNode)
                p_stNode->hFather->hFirstElement = p_stNode->hNextBrother;
            if (p_stNode->hFather->hLastElement == p_stNode)
                p_stNode->hFather->hLastElement = p_stNode->hPrevBrother;
        }
        p_stNode->hNextBrother = NULL;
        p_stNode->hPrevBrother = NULL;
        p_stNode->hFather = NULL;
        HMU_fn_vFree((void **)&p_stNode, 1);
        p_stNode = p_stNext;
        p_stNext = p_stNext != NULL ? p_stNext->hNextBrother : NULL;
    }
}

/* ---- Données 3D ---- | EN: ---- 3D data ---- */

/* 0x17e180 — nouvelles données 3D, initialisées | EN: new 3D data, initialized */
tdst3dData *fn_h_3dDataRealAlloc(void)
{
    tdst3dData *p_st3dData = HMU_fn_p_vMalloc(sizeof(tdst3dData), 0);

    MAT_fn_vSetIdentity(&p_st3dData->stGLIObjectMatrix);
    p_st3dData->ucFlagEndState = 0;
    p_st3dData->ucFlagEndOfAnim = 0;
    p_st3dData->ucFlagModifState = 0;
    p_st3dData->xForcedFrame = 0.0f;
    p_st3dData->p_stArrayOfElts3d = NULL;
    p_st3dData->wSizeOfArrayOfElts3d = 0;
    p_st3dData->hMorphChannelList = NULL;
    p_st3dData->h_StateInLastFrame = NULL;
    p_st3dData->h_WantedState = NULL;
    p_st3dData->h_CurrentState = NULL;
    p_st3dData->h_CurrentObjectsTable = NULL;
    p_st3dData->h_InitialObjectsTable = NULL;
    p_st3dData->ulStartTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
    p_st3dData->bSkipCurrentFrame = 0;
    p_st3dData->ulTimeDelay = 0;
    p_st3dData->xLastFrame = -1.0f;
    p_st3dData->bStateJustModified = 0;
    p_st3dData->uwNbEngineFrameSinceLastMechEvent = 0xffff;
    p_st3dData->ucFrameRate = 0;
    p_st3dData->lDrawMask = -1;
    p_st3dData->lDrawMaskInit = -1;
    p_st3dData->xShadowScaleX = AI_C_xDefaultShadowScale;
    p_st3dData->xShadowScaleY = AI_C_xDefaultShadowScale;
    p_st3dData->xShadowQuality = 2;
    p_st3dData->ucIsShadowClosed = 0;
    p_st3dData->stLightDirForDynamicShadow.xX = 0.0f;
    p_st3dData->stLightDirForDynamicShadow.xY = 0.0f;
    p_st3dData->stLightDirForDynamicShadow.xZ = -1.0f;
    p_st3dData->ucShadowRecLevel = AI_C_ucDefaultShadowRecLevel;
    p_st3dData->p_stShadowTexture = NULL;
    p_st3dData->p_stShadowVisualMaterial = NULL;
    p_st3dData->stSHWDeformationVector.xX = 0.0f;
    p_st3dData->stSHWDeformationVector.xY = 0.0f;
    p_st3dData->stSHWDeformationVector.xZ = 0.0f;
    p_st3dData->xSHWHeight = AI_C_xDefaultSHWHeight;
    fn_v3dDataSetBrainComputationFrequency(p_st3dData, 1);
    p_st3dData->cBrainCounter = -1;
    p_st3dData->uwBrainMainCounter = (ubiU16)RND_fn_lGetLongRandomValue(0, 1, 17);
    fn_v3dDataSetLightComputationFrequency(p_st3dData, 1);
    p_st3dData->cLightCounter = -1;
    p_st3dData->ucTransparency = 255;
    p_st3dData->bDiscreetSpeed = 0;
    p_st3dData->xDistNoInterpol = AI_C_xDefaultDistNoInterpol;
    p_st3dData->xDistNoDEnv = AI_C_xDefaultDistNoDEnv;
    p_st3dData->xDistNoMorphing = AI_C_xDefaultDistNoMorphing;
    p_st3dData->stSubAnimInUse.hFirstElement = NULL;
    p_st3dData->stSubAnimInUse.hLastElement = NULL;
    p_st3dData->stSubAnimInUse.lNumberOfElements = 0;
    p_st3dData->ulNbSkinMaterials = 0;
    p_st3dData->d_ucEventActivation = NULL;
    return p_st3dData;
}

/* 0x17e350 — alloue les données 3D de l'objet (erreurs si l'objet est nul ou les a déjà)
 * EN: allocates the object's 3D data (errors if the object is null or already has them) */
void fn_v3dDataAlloc(tdstEngineObject *p_stEngineObject)
{
    if (p_stEngineObject == NULL)
        fn_vGameError(GAM_C_uwErmNullEngineObject);
    if (p_stEngineObject->h_3dData != NULL)
        fn_vGameError(GAM_C_uwErmAlreadyAllocated);
    p_stEngineObject->h_3dData = fn_h_3dDataRealAlloc();
}

/* 0x17d8c0 — désinitialise les données 3D (enfants et morphing pour une réinitialisation de la carte) et libère
 * les animations secondaires en cours
 * EN: deinitializes the 3D data (children and morphing for a map reinitialization) and frees the running
 * secondary animations */
void fn_v3dDataDesinit(tdstEngineObject *p_stEngineObject, ubiU32 eObjectInit)
{
    if (p_stEngineObject == NULL)
        fn_vGameError(GAM_C_uwErmNullEngineObject);
    if (p_stEngineObject->h_3dData == NULL)
        fn_vGameError(GAM_C_uwErmNotAllocated);
    if ((ubiS32)eObjectInit == OTI_C_eReinitTheMap) {
        PLA_fn_vDesInitAllChildOfCharacter(fn_h_StandardGameGetSuperObject(p_stEngineObject->h_StandardGame),
                                           p_stEngineObject);
        fn_vFreeMorphList(&p_stEngineObject->h_3dData->hMorphChannelList);
    }
    fn_vFreeAllSubAnimInUse(p_stEngineObject);
}

/* 0x17df90 — libère le contenu des données 3D | EN: frees the content of the 3D data */
void fn_v3dDataFree(tdstEngineObject *p_stEngineObject)
{
    if (p_stEngineObject == NULL)
        fn_vGameError(GAM_C_uwErmNullEngineObject);
    if (p_stEngineObject->h_3dData == NULL)
        fn_vGameError(GAM_C_uwErmNotAllocated);
    SAI_fn_bRemoveValueFromTable(&p_stEngineObject->h_3dData->stGLIObjectMatrix, AI_C_uwSAIFlagsObjectMatrix);
    PLA_fn_vDesInitAllChildOfCharacter(NULL, p_stEngineObject);
    fn_vFreeMorphList(&p_stEngineObject->h_3dData->hMorphChannelList);
    fn_vFreeAllSubAnimInUse(p_stEngineObject);
}

/* ---- Cerveau ---- | EN: ---- Brain ---- */

#ifdef R3_NATIVE /* fonction native seulement (table GAM_g_a_stEngineObjectBlockFunctions : « pas en C »)
                  * EN: native function only (table GAM_g_a_stEngineObjectBlockFunctions: "not in C") */
/* 0x17e820 — libération du cerveau : rien (l'original est vide)
 * EN: freeing the brain: nothing (the original is empty) */
void fn_vBrainFree(tdstEngineObject *p_stEngineObject)
{
    (void)p_stEngineObject;
}
#endif

/* 0x17e860 — alloue le cerveau de l'objet et son esprit vide | EN: allocates the object's brain and its empty mind */
void fn_vBrainAlloc(tdstEngineObject *p_stEngineObject)
{
    tdstBrain *p_stBrain;

    if (p_stEngineObject == NULL)
        fn_vGameError(GAM_C_uwErmNullEngineObject);
    if (p_stEngineObject->h_Brain != NULL)
        fn_vGameError(GAM_C_uwErmAlreadyAllocated);
    p_stBrain = HMU_fn_p_vMalloc(sizeof(tdstBrain), 0);
    p_stBrain->p_stMind = fn_pstAllocMind();
    p_stBrain->hLastCollidedGoThroughMaterial = (void *)AI_C_ulUninitialized;
    p_stBrain->bWarnMechanicsFlag = 0;
    p_stEngineObject->h_Brain = p_stBrain;
}

/* 0x17e530 — ne fait que vérifier l'objet et son cerveau | EN: only checks the object and its brain */
void fn_vBrainDesinit(tdstEngineObject *p_stEngineObject, ubiU32 eObjectInit)
{
    if (p_stEngineObject == NULL)
        fn_vGameError(GAM_C_uwErmNullEngineObject);
    if (p_stEngineObject->h_Brain == NULL)
        fn_vGameError(GAM_C_uwErmNotAllocated);
}

/* 0x17e4b0 — esprits de deux objets (clone) : fn_vSimulateMindAllocationFromAnotherMind(esprit du second,
 * esprit du premier)
 * EN: minds of two objects (clone): fn_vSimulateMindAllocationFromAnotherMind(mind of the second, mind of the
 * first) */
void fn_vBrainCopyClone(tdstEngineObject *p_stEngineObject1, tdstEngineObject *p_stEngineObject2)
{
    fn_vSimulateMindAllocationFromAnotherMind(p_stEngineObject2->h_Brain->p_stMind,
                                              p_stEngineObject1->h_Brain->p_stMind);
}
