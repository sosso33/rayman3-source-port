/*
 * demo.c — module DEMO : état du lecteur de démos, recherche d'un état d'acteur par son rang.
 * Globales : src/demo/globals.tsv.
 */
#include "demo.h"

extern char DEMO_g_szDemoFileName[];
extern ubiU8 DEMO_g_ucDemoBufferState;
extern ubiS32 DEMO_g_lTestInputDuringDemo;
extern ubiU16 DEMO_g_uwLoadDemoRequested;
extern ubiU16 DEMO_g_uwFirstInitDone;
extern ubiS32 DEMO_g_lGameInitialized;
extern void *DEMO_g_p_vDemoBuffer;

#define DEMO_C_ulDemoBufferSize 0x1f4000
#define DEMO_C_ucMemoryBlockDemo 1      /* bloc mémoire de HMU (supposé) */

/* 0x198270 */
void DEMO_fn_vDesInitGame(void)
{
    DEMO_g_lGameInitialized = 0;
}

/* 0x19b2c0 : état de rang lIndex dans la famille de l'acteur (NULL hors de la liste ; rang <= 0 : premier) */
tdstState *DEMO_fn_hGetSOStateFromIndex(HIE_tdstSuperObject *hSO, ubiS32 lIndex)
{
    tdstEngineObject *p_stEngine = (tdstEngineObject *)hSO->hLinkedObject;
    tdstFamilyList *p_stFamily = p_stEngine->h_3dData->h_Family;
    tdstState *hState;
    ubiS32 i;

    if (lIndex >= p_stFamily->lNbStates)
        return NULL;
    hState = p_stFamily->hFirstState;
    for (i = 0; i < lIndex; i++)
        hState = hState->hNextBrother;
    return hState;
}

/* 0x19b410 */
void DEMO_fn_vSetTestInputDuringDemo(ubiS32 lTest)
{
    DEMO_g_lTestInputDuringDemo = lTest;
}

/* 0x19b460 */
void DEMO_fn_vLoadDemoIfNeeded(void)
{
    if (DEMO_g_uwLoadDemoRequested == 0)
        return;
    DEMO_fn_vLoadFromFile(DEMO_g_szDemoFileName);
    DEMO_g_uwLoadDemoRequested = 0;
}

/* 0x19b730 */
void DEMO_fn_vCloseFirstInit(void)
{
    DEMO_g_uwFirstInitDone = 0;
}

/* 0x19b830 */
void DEMO_fn_vAllocateMemory(void)
{
    DEMO_g_p_vDemoBuffer = HMU_fn_p_vMalloc(DEMO_C_ulDemoBufferSize, DEMO_C_ucMemoryBlockDemo);
    DEMO_g_ucDemoBufferState = 0;
}

/* ===================================================================================================== *
 * Demande de démo, niveau de fin de démo, préparation de la lecture (lot jeu)
 * ===================================================================================================== */
#include "../platform/r3_port.h"

extern tdstEngineStructure GAM_g_stEngineStructure;
extern ubiU16 CAM_g_uwEngineMode;           /* mode des démos (nom donné par src/cam ; 2 : lecture) */
extern ubiS32 DEMO_g_lReadMode;
extern ubiU32 DEMO_g_ulReadPosition;
extern void *DEMO_g_p_vReadPointer;
extern ubiU32 DEMO_g_ulFrameCounter;
extern ubiU32 DEMO_g_ulStartTime;

#define DEMO_C_uwModeRead 2
#define DEMO_C_ulMapNameSize 20

/* 0x19b4e0 */
void DEMO_fn_vAskToLoadDemo(char *szName)
{
    strcpy(DEMO_g_szDemoFileName, szName);
    DEMO_g_uwLoadDemoRequested = 1;
}

/* 0x19b380 — niveau à charger à la fin de la démo (20 caractères au plus ; la globale de cette adresse porte le
 * nom DEMO_g_ucDemoBufferState, à revoir) */
void DEMO_fn_vSetMapToLoadWhenDemoFinished(char *szName)
{
    char *szMap = (char *)&DEMO_g_ucDemoBufferState;

    strncpy(szMap, szName, DEMO_C_ulMapNameSize);
    szMap[DEMO_C_ulMapNameSize - 1] = '\0';
}

/* 0x19b770 — passe en lecture ; lMode nul : relecture depuis le début du tampon (position, horloge) */
void DEMO_fn_vPrepareForRead(ubiS32 lMode)
{
    CAM_g_uwEngineMode = DEMO_C_uwModeRead;
    if (lMode != 0) {
        DEMO_g_lReadMode = lMode;
        return;
    }
    DEMO_g_ulReadPosition = 0;
    DEMO_g_p_vReadPointer = DEMO_g_p_vDemoBuffer;
    OutputDebugStringA("PLAY DEMO\n");
    DEMO_g_ulFrameCounter = 0;
    DEMO_g_ulStartTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
}

/* ===================================================================================================== *
 * Chargement d'une démo, persos « always » activés ou détruits pendant la lecture (lot jeu, vague 5)
 * ===================================================================================================== */
#include "../mat/mat.h"
#include "../mc/mc.h"

#define DEMO_C_ulPathSize 256
#define DEMO_C_ulMessageBoxStyle 0x40035   /* MB_RETRYCANCEL | MB_ICONEXCLAMATION | MB_TOPMOST (supposé) */
#define DEMO_C_iMessageBoxCancel 2
#define DEMO_C_uwFlagActivate 0x100
#define DEMO_C_uwFlagDesactivate 0x200
#define DEMO_C_ucMiscFlagDemoAlways 0x02    /* tdstStandardGame.ucMiscFlags : perso créé par la démo (supposé) */
#define DEMO_C_lMatrixTypeIdentity 1
#define DEMO_C_lMatrixTypeTranslation 2

extern ubiU32 DEMO_g_ulDemoHeader;
extern char GAM_g_szRootDirectory[];   /* répertoire racine du jeu ou du CD (chaîne ; supposé) */
extern HIE_tdstSuperObject *GAM_g_hDynamicWorld;

ubiS32 fn_lGetSubMapNumber(void);
char *fn_p_szGetLevelName(void);
ubiS32 Erm_fn_iMessageBox(char *szText, char *szTitle, ubiU32 ulStyle);
HIE_tdstSuperObject *MC_fn_hGetCharacterInMainCharacterNode(tdstNodeMainCharacter *p_stNode);
HIE_tdstSuperObject *fn_p_stDemoAllocateAlways(ubiS32 lModel, HIE_tdstSuperObject *hFather,
                                              HIE_tdstSuperObject *hGenerator, ubiU16 uwAction,
                                              MAT_tdstTransformation *p_stMatrix, ubiS16 wDemoIndex);
void fn_vKillEngineObjectOrAlwaysByPointer(tdstEngineObject *p_stObject);
void MAT_fn_vSetIdentity(MAT_tdstTransformation *p_stT);

/* 0x19b550 — charge le fichier de démo du niveau (et du sous-niveau) dans le tampon des démos ; sinon dans le
 * répertoire du jeu, en demandant le CD tant qu'il manque */
void DEMO_fn_vLoadFromFile(char *szFileName)
{
    char szPath[DEMO_C_ulPathSize];
    char szSave[DEMO_C_ulPathSize];
    ubiU32 ulSubMap = ((ubiU32)fn_lGetSubMapNumber() >> 16) & 0xffff;
    R3_FILE *p_stFile;
    ubiU32 ulSize;

    if (ulSubMap == 0)
        sprintf(szPath, "Demos\\%s\\", fn_p_szGetLevelName());
    else
        sprintf(szPath, "Demos\\%s\\%02d\\", fn_p_szGetLevelName(), ulSubMap);
    strlen(szPath);
    strcat(szPath, szFileName);
    p_stFile = fopen(szPath, "rb");
    if (p_stFile == NULL) {
        strcpy(szSave, szPath);
        sprintf(szPath, "%s\\%s", GAM_g_szRootDirectory, szSave);
        p_stFile = fopen(szPath, "rb");
        while (p_stFile == NULL) {
            if (Erm_fn_iMessageBox("Please insert the CD", "Please insert the CD", DEMO_C_ulMessageBoxStyle) ==
                DEMO_C_iMessageBoxCancel)
                exit(-1);
            p_stFile = fopen(szPath, "rb");
        }
        strcpy(szPath, szSave);
    }
    if (p_stFile == NULL)
        return;
    fread(&DEMO_g_ulDemoHeader, 4, 1, p_stFile);
    fread(&ulSize, 4, 1, p_stFile);
    fread(DEMO_g_p_vDemoBuffer, ulSize, 1, p_stFile);
    fclose(p_stFile);
}

/* 0x199300 — lit dans la démo les drapeaux d'activation du perso « always » hSO : création d'un perso (modèle et
 * position lus dans la démo) ou destruction */
void DEMO_fn_vReadAlwaysActivationDesactivation(HIE_tdstSuperObject *hSO)
{
    ubiU16 uwFlags = 0;
    ubiU16 uwAction = 0;
    ubiU16 uwDemoIndex;
    ubiS32 lModel;
    MTH3D_tdstVector stPosition;
    MAT_tdstTransformation stMatrix;
    ubiU16 *p_uwRead;
    ubiU8 *p_ucRead;
    HIE_tdstSuperObject *hMainChar;

    MAT_fn_vSetIdentity(&stMatrix);
    printf("DEMO_fn_vReadAlwaysActivationDesactivation(0x%08x)\n", hSO);
    if (CAM_g_uwEngineMode != DEMO_C_uwModeRead)
        return;
    p_uwRead = (ubiU16 *)DEMO_g_p_vReadPointer;
    uwFlags = p_uwRead[0];
    DEMO_g_p_vReadPointer = p_uwRead + 1;
    uwAction = p_uwRead[1];
    DEMO_g_p_vReadPointer = p_uwRead + 2;
    uwDemoIndex = p_uwRead[2];
    DEMO_g_p_vReadPointer = p_uwRead + 3;
    (void)uwAction;
    if (uwFlags & DEMO_C_uwFlagActivate) {
        OutputDebugStringA("DEMO_FLAG_ACTIVATE\n");
        p_ucRead = (ubiU8 *)DEMO_g_p_vReadPointer;
        lModel = *(ubiS32 *)p_ucRead;
        DEMO_g_p_vReadPointer = p_ucRead + 4;
        R3_MemMove(&stPosition, p_ucRead + 4, sizeof(stPosition));
        DEMO_g_p_vReadPointer = (ubiU8 *)DEMO_g_p_vReadPointer + sizeof(stPosition);
        printf("activate\n");
        if (stMatrix.eType == DEMO_C_lMatrixTypeIdentity)
            stMatrix.eType = DEMO_C_lMatrixTypeTranslation;
        R3_CopyWord(&stMatrix.stTransformMatrix.stCol_3.xX, &stPosition.xX);
        R3_CopyWord(&stMatrix.stTransformMatrix.stCol_3.xY, &stPosition.xY);
        R3_CopyWord(&stMatrix.stTransformMatrix.stCol_3.xZ, &stPosition.xZ);
        stMatrix.stTransformMatrix.stCol_3.xW = 1.0f;
        hMainChar = MC_fn_hGetCharacterInMainCharacterNode(MC_fn_hGetFirstMainCharNode());
        fn_p_stDemoAllocateAlways(lModel, GAM_g_hDynamicWorld, hMainChar, 0, &stMatrix, (ubiS16)uwDemoIndex);
        M_hStdGame(hSO)->ucMiscFlags |= DEMO_C_ucMiscFlagDemoAlways;
    }
    if (uwFlags & DEMO_C_uwFlagDesactivate) {
        OutputDebugStringA("DEMO_FLAG_DESACTIVATE\n");
        printf("desactivate\n");
        fn_vKillEngineObjectOrAlwaysByPointer(M_hEngineObject(hSO));
    }
}
