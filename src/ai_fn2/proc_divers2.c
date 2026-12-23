/*
 * proc_divers2.c — procédures de l'IA diverses (suite) : vidéos, tri d'un tableau de variables de conception.
 * EN: proc_divers2.c — miscellaneous AI procedures (continued): videos, sorting a design variable array.
 */
#include "ai_fn2.h"
#include "../platform/r3_port.h"

/* ---- Vidéos ---- | EN: ---- Videos ---- */

#define AI_C_eProcVideoNextAfterLevel 701     /* vidéo (nom, deux octets) jouée après le niveau
                                               * EN: video (name, two bytes) played after the level */
#define AI_C_eProcVideoPlayNow 702
#define AI_C_eProcVideoPlayAfterLevel 703
#define AI_C_eProcVideoQuality 704
#define AI_C_ucVideoQualityParam 32           /* premier argument de VID_fn_vSetVideoQuality (supposé)
                                               * EN: first argument of VID_fn_vSetVideoQuality (assumed) */

void VID_fn_vNextVideoToPlay(char *szName, ubiU8 ucA, ubiU8 ucB);
void VID_fn_vPlayVideoAfterLevel(void);
void VID_fn_vPlayVideoNow(void);
void VID_fn_vSetVideoQuality(ubiU8 ucParam, ubiU8 ucQuality);

/* 0x4fbe0 — procédures des vidéos | EN: video procedures */
tdstNodeInterpret *fn_p_stVideoProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stArg = {0};          /* non initialisé dans l'original (voir fn_p_stCode4LitCentreZDx)
                                           * EN: uninitialized in the original (see fn_p_stCode4LitCentreZDx) */
    char *szName;
    ubiS8 cA;

    switch (p_stNode[-1].lParam) {
    case AI_C_eProcVideoNextAfterLevel:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        szName = fn_szGetStringFromTextOrStringParam(&stArg);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        cA = (ubiS8)AI_fn_lGetIntegerParam(&stArg);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        VID_fn_vNextVideoToPlay(szName, (ubiU8)cA, (ubiU8)AI_fn_lGetIntegerParam(&stArg));
        VID_fn_vPlayVideoAfterLevel();
        break;
    case AI_C_eProcVideoPlayNow:
        VID_fn_vPlayVideoNow();
        break;
    case AI_C_eProcVideoPlayAfterLevel:
        VID_fn_vPlayVideoAfterLevel();
        break;
    case AI_C_eProcVideoQuality:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        VID_fn_vSetVideoQuality(AI_C_ucVideoQualityParam, (ubiU8)AI_fn_lGetIntegerParam(&stArg));
        break;
    }
    return p_stNode;
}

/* ---- Tri d'un tableau ---- | EN: ---- Sorting an array ---- */

#define AI_C_eArrayElementInteger 5           /* types d'éléments triés (supposés : entier, réel)
                                               * EN: sorted element types (assumed: integer, float) */
#define AI_C_eArrayElementReal 7

int fni_CompareIntegerLess(const void *p_vA, const void *p_vB);
int fni_CompareIntegerGreater(const void *p_vA, const void *p_vB);
int fni_CompareFloatLess(const void *p_vA, const void *p_vB);
int fni_CompareFloatGreater(const void *p_vA, const void *p_vB);

/* 0x58820 — trie les n premiers éléments (argument 2, au plus la taille) du tableau de variables de conception
 * nommé par le premier nœud, en ordre décroissant si l'argument 3 est non nul ; tableaux d'entiers et de réels
 * seulement
 * EN: sorts the first n elements (argument 2, at most the size) of the design variable array named by the
 * first node, in descending order if argument 3 is non-zero; integer and float arrays only */
tdstNodeInterpret *fn_p_stSortArray(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstDsgMem *p_stDsgMem = AI_fn_p_stGetDsgMem(hSO);
    AI_tdstDsgVarArray *p_stArray = (AI_tdstDsgVarArray *)(p_stDsgMem->p_cDsgMemBuffer +
                                                     (*p_stDsgMem->p_p_stDsgVar)
                                                         ->p_stDsgVarInfo[(ubiU8)p_stNode->lParam]
                                                         .ulOffsetInDsgMem);
    tdstGetSetParam stArg = {0};          /* non initialisé dans l'original (voir fn_p_stCode4LitCentreZDx)
                                           * EN: uninitialized in the original (see fn_p_stCode4LitCentreZDx) */
    ubiS32 lCount;
    int (*p_fnCompare)(const void *, const void *);

    p_stNode = fn_p_stEvalTree(hSO, p_stNode + 1, &stArg);
    lCount = stArg.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    if (lCount > (ubiS32)p_stArray->ucNbElements)
        lCount = p_stArray->ucNbElements;
    switch (p_stArray->eElementType) {
    case AI_C_eArrayElementInteger:
        p_fnCompare = stArg.uParam.lValue != 0 ? fni_CompareIntegerGreater : fni_CompareIntegerLess;
        break;
    case AI_C_eArrayElementReal:
        p_fnCompare = stArg.uParam.lValue != 0 ? fni_CompareFloatGreater : fni_CompareFloatLess;
        break;
    default:
        return p_stNode;
    }
    qsort(p_stArray->a_ulData, (R3_size_t)lCount, sizeof(p_stArray->a_ulData[0]), p_fnCompare);
    return p_stNode;
}

/* ---- Procédures diverses (n° 96 à 105, 332, 334, 412) ----
 * EN: ---- Miscellaneous procedures (no. 96 to 105, 332, 334, 412) ---- */

#define AI_C_eProcSetMainCharacter 96
#define AI_C_eProcForceActive 97
#define AI_C_eProcDesactive 98
#define AI_C_eProcChangeLevel 99              /* 99 : changement de niveau avec mode 1 ; 100, 101 : mode 0
                                               * EN: 99: level change with mode 1; 100, 101: mode 0 */
#define AI_C_eProcChangeLevelLast 101
#define AI_C_eProcSetActionResultFlags 102
#define AI_C_eProcInvalidateHierarchy 105
#define AI_C_eProcSetPlatformType 332
#define AI_C_eProcFreezeEngineClock 334
#define AI_C_eProcGlobalAccelerationFactor 412
#define AI_C_lIdCardTypeBase 1                /* carte d'identité de mécanique « de base » (supposé)
                                               * EN: "basic" mechanics identity card (assumed) */
#define AI_C_ucSaveInitScore 1                /* AI_g_ucR3Value854 : sauvegarde des scores au changement de niveau
                                               * EN: AI_g_ucR3Value854: saving of the scores on level change */

extern char GAM_g_szSaveLevelName[];
extern char M2D_g_szPlayerGameName[];
extern ubiU8 AI_g_ucR3Value854;
extern ubiU8 AI_g_ucActionResultFlags;
extern ubiU8 AI_g_bActionFromTable;

void HIE_fn_vInvalidateHierarchy(HIE_tdstSuperObject *hSO);
void HIE_fn_vChangeFather(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hNewFather, ubiU8 ucAsFirstChild);
void *MC_fn_hGetFirstMainCharNode(void);
void MC_fn_vSetNewMainCharacter(void *p_stNode, HIE_tdstSuperObject *hCharacter);
void fn_vSaveEngineClock(void);
void fn_vLoadEngineClock(void);
void fn_vForceActiveAnObject(tdstEngineObject *p_stObject);
void fn_vDesactiveAnObject(tdstEngineObject *p_stObject);
void GAM_fn_vAskToChangeLevel(char *szLevel, ubiU8 ucMode);
void fn_vR3ReInitScore(void);
void fn_vR3StoreInitScore(void);
void fn_vRequestSaveAllOnDisk(char *szGameName);
void fn_v3dDataSetGlobalAccelerationFactor(MTH_tdxReal xFactor);

/* Change le type de plate-forme du perso : ses fils acteurs quittent leur lien de plate-forme (mécanique de base)
 * et retournent dans le monde, puis le perso est réinséré sous son père
 * EN: Changes the character's platform type: its actor children leave their platform link (basic mechanics)
 * and go back into the world, then the character is reinserted under its parent */
static void AI_fn_vSetPlatformType(HIE_tdstSuperObject *hSO, ubiU8 ucType)
{
    tdstStandardGame *p_stStdGame = M_hStdGame(hSO);
    HIE_tdstSuperObject *hChild;
    DNM_stDynamics *p_stDynamics;
    ubiU8 bBaseCard;

    if (p_stStdGame->ucPlatFormType == ucType)
        return;
    if (p_stStdGame->ucPlatFormType != 0) {
        for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
            if (hChild->ulTypeOfLinkedObject != HIE_C_ulActor)
                continue;
            if (M_hEngineObject(hChild)->h_Dynam != NULL &&
                (p_stDynamics = fn_p_stDynamGetDynamics(M_hEngineObject(hChild)->h_Dynam)) != NULL) {
                bBaseCard = 0;
                if (p_stDynamics->m_pCurrentIdCard != NULL &&
                    DNM_fn_eIdentityCardGetType(p_stDynamics->m_pCurrentIdCard) == AI_C_lIdCardTypeBase)
                    bBaseCard = 1;
                if (bBaseCard)
                    MEC_fn_vFreePlatformLink(p_stDynamics, hChild);
            }
            fn_vReputCharacterSuperObjectAtTheWorld(hChild);
        }
    }
    p_stStdGame->ucPlatFormType = ucType;
    HIE_fn_vChangeFather(hSO, hSO->hFather, ucType);
}

/* 0x68790 — procédures diverses : perso principal (96), activation forcée (97) ou désactivation (98) d'un perso,
 * changement de niveau (99 à 101 : « menumap » revient au menu, « staff » mène à « endgame »), drapeaux du
 * résultat de l'action (102), hiérarchie à recalculer (105), type de plate-forme (332), horloge du moteur gelée
 * (334), facteur d'accélération global des animations (412)
 * EN: miscellaneous procedures: main character (96), forced activation (97) or deactivation (98) of a
 * character, level change (99 to 101: "menumap" returns to the menu, "staff" leads to "endgame"), action
 * result flags (102), hierarchy to recompute (105), platform type (332), engine clock frozen (334), global
 * animation speed-up factor (412) */
tdstNodeInterpret *fn_p_stMiscProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstGetSetParam stArg = {0};          /* non initialisé dans l'original (voir fn_p_stCode4LitCentreZDx)
                                           * EN: uninitialized in the original (see fn_p_stCode4LitCentreZDx) */
    tdstEngineObject *p_stPerso;
    char *szLevel;
    ubiU8 ucValue;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    p_stPerso = (tdstEngineObject *)stArg.uParam.pValue;
    switch (eProcId) {
    case AI_C_eProcInvalidateHierarchy:
        if (GAM_g_stEngineStructure.ulTrameNumber != p_stPerso->h_StandardGame->ulLastTrame) {
            p_stPerso->h_StandardGame->ulLastTrame = GAM_g_stEngineStructure.ulTrameNumber - 1;
            HIE_fn_vInvalidateHierarchy(fn_h_StandardGameGetSuperObject(p_stPerso->h_StandardGame));
        }
        break;
    case AI_C_eProcFreezeEngineClock:
        ucValue = (ubiU8)stArg.uParam.lValue;
        if (ucValue != 0)
            fn_vSaveEngineClock();
        else if (GAM_g_stEngineStructure.bEngineFrozen != 0)
            fn_vLoadEngineClock();
        GAM_g_stEngineStructure.bEngineFrozen = ucValue;
        break;
    case AI_C_eProcSetPlatformType:
        AI_fn_vSetPlatformType(hSO, (ubiU8)stArg.uParam.lValue);
        break;
    case AI_C_eProcSetMainCharacter:
        MC_fn_vSetNewMainCharacter(MC_fn_hGetFirstMainCharNode(),
                                   fn_h_StandardGameGetSuperObject(p_stPerso->h_StandardGame));
        break;
    case AI_C_eProcForceActive:
        fn_vForceActiveAnObject(p_stPerso);
        break;
    case AI_C_eProcDesactive:
        fn_vDesactiveAnObject(p_stPerso);
        break;
    case AI_C_eProcChangeLevel:
    case AI_C_eProcChangeLevel + 1:
    case AI_C_eProcChangeLevelLast:
        szLevel = fn_szGetStringFromTextOrStringParam(&stArg);
        if (stricmp(szLevel, "menumap") == 0) {
            GAM_fn_vAskToChangeLevel(GAM_g_szSaveLevelName, 0);
            fn_vR3ReInitScore();
            break;
        }
        GAM_fn_vAskToChangeLevel(szLevel, eProcId == AI_C_eProcChangeLevel);
        if (stricmp(szLevel, "staff") == 0)
            strcpy(GAM_g_szSaveLevelName, "endgame");
        else
            strcpy(GAM_g_szSaveLevelName, szLevel);
        if (AI_g_ucR3Value854 == AI_C_ucSaveInitScore) {
            fn_vR3StoreInitScore();
            fn_vRequestSaveAllOnDisk(M2D_g_szPlayerGameName);
        }
        break;
    case AI_C_eProcSetActionResultFlags:
        AI_g_ucActionResultFlags = (ubiU8)stArg.uParam.lValue;
        AI_g_bActionFromTable = 1;
        break;
    case AI_C_eProcGlobalAccelerationFactor:
        fn_v3dDataSetGlobalAccelerationFactor(stArg.uParam.xValue);
        break;
    }
    return p_stNode;
}

/* ---- Lecture d'une démo ---- | EN: ---- Playing a demo ---- */

#define AI_C_cCurrentMarker '*'               /* « * » : niveau ou sous-carte courants
                                               * EN: "*": current level or submap */
#define AI_C_cSubMapSeparator '$'             /* « niveau$nn » : sous-carte nn | EN: "level$nn": submap nn */
#define AI_C_lDemoNameSize 40
#define AI_C_lDemoReadMode 2

ubiS32 fn_lGetSubMapNumber(void);
void DEMO_fn_vAllocateMemory(void);
void DEMO_fn_vLoadFromFile(char *szFile);

/* 0x58110 — joue une démo : niveau de la démo (argument 1, « * » : niveau courant, « $nn » : sous-carte), nom du
 * fichier (argument 2), test des entrées pendant la démo (argument 3), niveau à charger à la fin (argument 4) ;
 * change de niveau si besoin et prépare la lecture de « Demos\niveau[\nn]\nom »
 * EN: plays a demo: level of the demo (argument 1, "*": current level, "$nn": submap), file name (argument 2),
 * input test during the demo (argument 3), level to load at the end (argument 4); changes level if needed
 * and prepares the reading of "Demos\level[\nn]\name" */
tdstNodeInterpret *fn_p_stPlayDemo(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stArg = {0};          /* non initialisé dans l'original (voir fn_p_stCode4LitCentreZDx)
                                           * EN: uninitialized in the original (see fn_p_stCode4LitCentreZDx) */
    char a_cLevel[AI_C_lDemoNameSize];
    char a_cAfter[AI_C_lDemoNameSize];
    char a_cFile[AI_C_lDemoNameSize];
    char a_cMap[AI_C_lDemoNameSize];
    char *szLevel, *szDemo, *szAfter, *p_cMarker;
    ubiS32 lSubMap, lMap, bTestInput;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    szLevel = fn_szGetStringFromTextOrStringParam(&stArg);
    lSubMap = fn_lGetSubMapNumber();
    if (szLevel[0] == AI_C_cCurrentMarker) {
        strcpy(a_cLevel, fn_p_szGetLevelName());
        p_cMarker = strchr(szLevel, AI_C_cSubMapSeparator);
        if (p_cMarker == NULL || p_cMarker[1] == AI_C_cCurrentMarker)
            lMap = lSubMap;
        else
            lMap = (ubiS32)atol(p_cMarker + 1);
    } else {
        strcpy(a_cLevel, szLevel);
        p_cMarker = strchr(a_cLevel, AI_C_cSubMapSeparator);
        if (p_cMarker == NULL) {
            lMap = 0;
        } else {
            *p_cMarker = '\0';
            if (p_cMarker[1] == AI_C_cCurrentMarker)
                lMap = lSubMap;
            else
                lMap = (ubiS32)atol(p_cMarker + 1);
        }
    }
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    szDemo = fn_szGetStringFromTextOrStringParam(&stArg);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    bTestInput = stArg.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    szAfter = fn_szGetStringFromTextOrStringParam(&stArg);
    if (szAfter[0] == AI_C_cCurrentMarker) {
        p_cMarker = strchr(szAfter, AI_C_cSubMapSeparator);
        if (p_cMarker != NULL && p_cMarker[1] != AI_C_cCurrentMarker)
            sprintf(a_cAfter, "%s%s", fn_p_szGetLevelName(), p_cMarker);
        else if (lSubMap != 0)
            sprintf(a_cAfter, "%s$%02d", fn_p_szGetLevelName(), lSubMap);
        else
            strcpy(a_cAfter, fn_p_szGetLevelName());
    } else {
        strcpy(a_cAfter, szAfter);
        p_cMarker = strchr(a_cAfter, AI_C_cSubMapSeparator);
        if (p_cMarker != NULL && p_cMarker[1] == AI_C_cCurrentMarker) {
            if (lSubMap != 0)
                sprintf(p_cMarker + 1, "%02d", lSubMap);
            else
                *p_cMarker = '\0';
        }
    }
    if (stricmp(a_cLevel, fn_p_szGetLevelName()) != 0 || lMap != lSubMap) {
        if (lMap != 0)
            sprintf(a_cMap, "%s$%02d", a_cLevel, lMap);
        else
            strcpy(a_cMap, a_cLevel);
        GAM_fn_vAskToChangeLevel(a_cMap, 1);
    }
    if (lMap == 0)
        sprintf(a_cFile, "Demos\\%s\\%s", a_cLevel, szDemo);
    else
        sprintf(a_cFile, "Demos\\%s\\%02d\\%s", a_cLevel, lMap, szDemo);
    DEMO_fn_vAllocateMemory();
    DEMO_fn_vLoadFromFile(a_cFile);
    DEMO_fn_vSetTestInputDuringDemo(bTestInput);
    DEMO_fn_vSetMapToLoadWhenDemoFinished(a_cAfter);
    DEMO_fn_vPrepareForRead(AI_C_lDemoReadMode);
    return p_stNode;
}

/* ---- Brouillard imposé ---- | EN: ---- Forced fog ---- */

#define AI_C_eProcFogForced 44                /* brouillard imposé partout (booléen)
                                               * EN: fog forced everywhere (boolean) */
#define AI_C_eProcFogColor 45
#define AI_C_eProcFogDistances 46             /* proche, lointain, infini | EN: near, far, infinite */
#define AI_C_eProcFogBlends 47                /* fondus proche et lointain | EN: near and far blends */
#define AI_C_eProcFogRestore 48               /* reprend les paramètres sauvés | EN: restores the saved parameters */
#define AI_C_eProcFogSave 49

/* Paramètres sauvés par la procédure 49 | EN: Parameters saved by procedure 49 */
typedef struct AI_tdstSavedFog {
    MTH_tdxReal xNear;                    /* +0x00 */
    MTH_tdxReal xFar;                     /* +0x04 */
    MTH_tdxReal xInfinite;                /* +0x08 */
    MTH_tdxReal xBlendNear;               /* +0x0c */
    MTH_tdxReal xBlendFar;                /* +0x10 */
    GEO_tdstColor stColor;                /* +0x14 */
} AI_tdstSavedFog;

extern GEO_tdstColor SECT_g_stForcedFogColor;
extern MTH_tdxReal SECT_g_xForcedFogBlendFar;
extern MTH_tdxReal SECT_g_xForcedFogBlendNear;
extern MTH_tdxReal SECT_g_xForcedFogInfinite;
extern MTH_tdxReal SECT_g_xForcedFogFar;
extern MTH_tdxReal SECT_g_xForcedFogNear;
extern ubiS8 SECT_g_cFogForced;
extern ubiU8 AI_g_bFogSaved;
extern AI_tdstSavedFog AI_g_stSavedFog;
extern ubiS8 AI_g_cSavedFogForced;

/* 0x667a0 — brouillard imposé par l'IA : marche/arrêt (44), couleur (45), distances (46, 47), restauration (48) et
 * sauvegarde (49) des paramètres
 * EN: fog forced by the AI: on/off (44), color (45), distances (46, 47), restore (48) and save (49) of the
 * parameters */
tdstNodeInterpret *fn_p_stFogProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stArg = {0};          /* non initialisé dans l'original (voir fn_p_stCode4LitCentreZDx)
                                           * EN: uninitialized in the original (see fn_p_stCode4LitCentreZDx) */
    GEO_tdstColor stColor;
    AI_tdstSavedFog stFog;
    ubiS8 cForced;

    switch (p_stNode[-1].lParam) {
    case AI_C_eProcFogForced:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        SECT_g_cFogForced = (ubiU8)AI_fn_lGetIntegerParam(&stArg) != 0;
        break;
    case AI_C_eProcFogColor:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        fn_vConvertParamToColor(&stArg, &stColor);
        R3_MemMove(&SECT_g_stForcedFogColor, &stColor, sizeof(GEO_tdstColor));
        break;
    case AI_C_eProcFogDistances:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        SECT_g_xForcedFogNear = AI_fn_xGetRealParam(&stArg);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        SECT_g_xForcedFogFar = AI_fn_xGetRealParam(&stArg);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        SECT_g_xForcedFogInfinite = AI_fn_xGetRealParam(&stArg);
        break;
    case AI_C_eProcFogBlends:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        SECT_g_xForcedFogBlendNear = AI_fn_xGetRealParam(&stArg);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
        SECT_g_xForcedFogBlendFar = AI_fn_xGetRealParam(&stArg);
        break;
    case AI_C_eProcFogRestore:
        if (AI_g_bFogSaved == 0)
            break;
        R3_MemMove(&SECT_g_stForcedFogColor, &AI_g_stSavedFog.stColor, sizeof(GEO_tdstColor));
        stFog = AI_g_stSavedFog;
        cForced = AI_g_cSavedFogForced;
        SECT_g_xForcedFogNear = stFog.xNear;
        SECT_g_xForcedFogFar = stFog.xFar;
        SECT_g_xForcedFogInfinite = stFog.xInfinite;
        SECT_g_xForcedFogBlendNear = stFog.xBlendNear;
        SECT_g_xForcedFogBlendFar = stFog.xBlendFar;
        AI_g_bFogSaved = 0;
        SECT_g_cFogForced = cForced;
        break;
    case AI_C_eProcFogSave:
        if (AI_g_bFogSaved != 0)
            break;
        R3_MemMove(&AI_g_stSavedFog.stColor, &SECT_g_stForcedFogColor, sizeof(GEO_tdstColor));
        stFog.xNear = SECT_g_xForcedFogNear;
        stFog.xFar = SECT_g_xForcedFogFar;
        stFog.xInfinite = SECT_g_xForcedFogInfinite;
        stFog.xBlendNear = SECT_g_xForcedFogBlendNear;
        stFog.xBlendFar = SECT_g_xForcedFogBlendFar;
        cForced = SECT_g_cFogForced;
        AI_g_stSavedFog.xNear = stFog.xNear;
        AI_g_stSavedFog.xFar = stFog.xFar;
        AI_g_stSavedFog.xInfinite = stFog.xInfinite;
        AI_g_stSavedFog.xBlendNear = stFog.xBlendNear;
        AI_g_stSavedFog.xBlendFar = stFog.xBlendFar;
        AI_g_bFogSaved = 1;
        AI_g_cSavedFogForced = cForced;
        break;
    }
    return p_stNode;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU8 AI_g_bFogSaved;   /* données+0x19b1e5 */
ubiS8 AI_g_cSavedFogForced;   /* données+0x4454 */
AI_tdstSavedFog AI_g_stSavedFog;   /* données+0x19b1e8 */
ubiU8 AI_g_ucR3Value854 = 0x1u;   /* données+0xea58 */
char GAM_g_szSaveLevelName[20];   /* données+0x24c4e4 */
GEO_tdstColor SECT_g_stForcedFogColor;   /* données+0x19b1c0 */
MTH_tdxReal SECT_g_xForcedFogBlendFar;   /* données+0x19b1d0 */
MTH_tdxReal SECT_g_xForcedFogBlendNear;   /* données+0x19b1d4 */
MTH_tdxReal SECT_g_xForcedFogFar;   /* données+0x19b1dc */
MTH_tdxReal SECT_g_xForcedFogInfinite;   /* données+0x19b1d8 */
MTH_tdxReal SECT_g_xForcedFogNear;   /* données+0x19b1e0 */
#endif /* R3_NATIVE */
