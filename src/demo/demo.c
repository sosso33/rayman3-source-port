/*
 * demo.c — module DEMO : état du lecteur de démos, recherche d'un état d'acteur par son rang.
 * Globales : src/demo/globals.tsv.
 * EN: demo.c — DEMO module: state of the demo player, search of an actor state by its rank.
 * Globals: src/demo/globals.tsv.
 */
#include "demo.h"

extern char DEMO_g_szDemoFileName[];
extern char DEMO_g_szMapToLoad[];
extern ubiS32 DEMO_g_lTestInputDuringDemo;
extern ubiU16 DEMO_g_uwLoadDemoRequested;
extern ubiU16 DEMO_g_uwFirstInitDone;
extern struct DEMO_tdstSOList *DEMO_g_p_stSOList;
extern void *DEMO_g_p_vDemoBuffer;

#define DEMO_C_ulDemoBufferSize 0x1f4000
#define DEMO_C_ucMemoryBlockDemo 1      /* bloc mémoire de HMU (supposé) | EN: HMU memory block (assumed) */

/* 0x198270 */
void DEMO_fn_vDesInitGame(void)
{
    DEMO_g_p_stSOList = NULL;
}

/* 0x19b2c0 : état de rang lIndex dans la famille de l'acteur (NULL hors de la liste ; rang <= 0 : premier)
 * EN: state of rank lIndex in the actor's family (NULL outside the list; rank <= 0: first) */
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
    DEMO_g_szMapToLoad[0] = '\0';
}

/* ===================================================================================================== *
 * Demande de démo, niveau de fin de démo, préparation de la lecture (lot jeu)
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Demo request, demo end level, playback preparation (game batch)
 * ===================================================================================================== */
#include "../platform/r3_port.h"

extern tdstEngineStructure GAM_g_stEngineStructure;
extern ubiU16 CAM_g_uwEngineMode;           /* mode des démos (nom donné par src/cam ; 2 : lecture)
                                             * EN: demo mode (name given by src/cam; 2: playback) */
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

/* 0x19b380 — niveau à charger à la fin de la démo (20 caractères au plus)
 * EN: level to load at the end of the demo (20 characters at most) */
void DEMO_fn_vSetMapToLoadWhenDemoFinished(char *szName)
{
    strncpy(DEMO_g_szMapToLoad, szName, DEMO_C_ulMapNameSize);
    DEMO_g_szMapToLoad[DEMO_C_ulMapNameSize - 1] = '\0';
}

/* 0x19b770 — passe en lecture ; lMode nul : relecture depuis le début du tampon (position, horloge)
 * EN: switches to playback; lMode zero: replay from the start of the buffer (position, clock) */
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
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Loading a demo, "always" characters activated or destroyed during playback (game batch, wave 5)
 * ===================================================================================================== */
#include "../mat/mat.h"
#include "../mc/mc.h"

#define DEMO_C_ulPathSize 256
#define DEMO_C_ulMessageBoxStyle 0x40035   /* MB_RETRYCANCEL | MB_ICONEXCLAMATION | MB_TOPMOST (supposé)
                                            * EN: MB_RETRYCANCEL | MB_ICONEXCLAMATION | MB_TOPMOST (assumed) */
#define DEMO_C_iMessageBoxCancel 2
#define DEMO_C_uwFlagActivate 0x100
#define DEMO_C_uwFlagDesactivate 0x200
#define DEMO_C_ucMiscFlagDemoAlways 0x02    /* tdstStandardGame.ucMiscFlags : perso créé par la démo (supposé)
                                             * EN: tdstStandardGame.ucMiscFlags: character created by the demo
                                             * (assumed) */
#define DEMO_C_lMatrixTypeIdentity 1
#define DEMO_C_lMatrixTypeTranslation 2

extern ubiU32 DEMO_g_ulDemoHeader;
extern char GAM_g_szRootDirectory[];   /* répertoire racine du jeu ou du CD (chaîne ; supposé)
                                        * EN: root directory of the game or CD (string; assumed) */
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
 * répertoire du jeu, en demandant le CD tant qu'il manque
 * EN: loads the demo file of the level (and sublevel) into the demo buffer; otherwise into the game directory,
 * asking for the CD as long as it is missing */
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
#ifdef R3_NATIVE
        /* portage : pas de CD à réclamer ; message, puis fin | EN: port: no CD to ask for; message, then end */
        if (p_stFile == NULL)
            R3_vFatalMissingDataFile(szPath);
#endif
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
 * position lus dans la démo) ou destruction
 * EN: reads from the demo the activation flags of "always" character hSO: creation of a character (model and
 * position read from the demo) or destruction */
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

/* ===================================================================================================== *
 * Vague 7 (lot fx) : drapeaux d'activation des persos et des canaux lus dans la démo
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Wave 7 (fx batch): activation flags of characters and channels read from the demo
 * ===================================================================================================== */
#include "../pla/pla.h"

#define DEMO_C_uwFlagActivateChannel 0x400
#define DEMO_C_uwFlagDesactivateChannel 0x800
#define DEMO_C_ucMiscFlagDemoActive 0x04      /* tdstStandardGame.ucMiscFlags : perso activé par la démo (supposé)
                                               * EN: tdstStandardGame.ucMiscFlags: character activated by the demo
                                               * (assumed) */
#define DEMO_C_ulChannelSOFlags 0x83          /* HIE_tdstSuperObject.ulFlags : bits du super-objet d'un canal
                                                 (supposé : non affiché, non collisionnable…)
                                                 EN: HIE_tdstSuperObject.ulFlags: bits of a channel's superobject
                                                 (assumed: not displayed, not collidable…) */

/* Super-objet du canal ucChannel du perso (NULL sans tableau de canaux)
 * EN: Superobject of channel ucChannel of the character (NULL without a channel array) */
static HIE_tdstSuperObject *DEMO_fn_hGetChannelSuperObject(HIE_tdstSuperObject *hSO, ubiU8 ucChannel)
{
    tdstAChannel *hChannels = M_hEngineObject(hSO)->h_3dData->hArrayOfChannels;

    return hChannels != NULL ? hChannels[ucChannel].hSuperObject : NULL;
}

/* 0x199520 — lit dans la démo (en lecture seulement) les drapeaux du perso hSO : activation (animation forcée),
 * désactivation (fils désinitialisés), activation ou désactivation d'un canal (numéro lu à la suite).
 * Lectures dans l'ordre des octets de l'hôte (comme l'original).
 * EN: reads from the demo (in playback only) the flags of character hSO: activation (forced animation),
 * deactivation (children deinitialized), activation or deactivation of a channel (number read next).
 * Reads in host byte order (like the original). */
void DEMO_fn_vReadAndChangeActivationDesactivation(HIE_tdstSuperObject *hSO)
{
    ubiU16 uwFlags = 0;
    ubiU16 uwUnused = 0;
    ubiU16 *p_uwRead;
    ubiU8 *p_ucRead;
    ubiU8 ucChannel;
    tdstEngineObject *p_stEngine;
    HIE_tdstSuperObject *hChannelSO;

    if (CAM_g_uwEngineMode != DEMO_C_uwModeRead)
        return;
    p_uwRead = (ubiU16 *)DEMO_g_p_vReadPointer;
    uwFlags = p_uwRead[0];
    DEMO_g_p_vReadPointer = p_uwRead + 1;
    uwUnused = p_uwRead[1];
    DEMO_g_p_vReadPointer = p_uwRead + 2;
    (void)uwUnused;
    p_stEngine = M_hEngineObject(hSO);

    if (uwFlags & DEMO_C_uwFlagActivate) {
        OutputDebugStringA("DEMO_FLAG_ACTIVATE\n");
        p_stEngine->h_StandardGame->ucMiscFlags |= DEMO_C_ucMiscFlagDemoActive;
        PLA_fn_bDoAnimPlayerForCharacter(hSO, 0, 0);
    }
    if (uwFlags & DEMO_C_uwFlagDesactivate) {
        OutputDebugStringA("DEMO_FLAG_DESACTIVATE\n");
        p_stEngine->h_StandardGame->ucMiscFlags &= (ubiU8)~DEMO_C_ucMiscFlagDemoActive;
        PLA_fn_vDesInitAllChildOfCharacter(hSO, p_stEngine);
    }
    if (uwFlags & DEMO_C_uwFlagActivateChannel) {
        OutputDebugStringA("DEMO_FLAG_ACTIVATE_CANAL\n");
        p_ucRead = (ubiU8 *)DEMO_g_p_vReadPointer;
        ucChannel = p_ucRead[0];
        DEMO_g_p_vReadPointer = p_ucRead + 1;
        hChannelSO = DEMO_fn_hGetChannelSuperObject(hSO, ucChannel);
        if (hChannelSO != NULL)
            hChannelSO->ulFlags &= ~DEMO_C_ulChannelSOFlags;
    }
    if (uwFlags & DEMO_C_uwFlagDesactivateChannel) {
        OutputDebugStringA("DEMO_FLAG_DESACTIVATE_CANAL\n");
        p_ucRead = (ubiU8 *)DEMO_g_p_vReadPointer;
        ucChannel = p_ucRead[0];
        DEMO_g_p_vReadPointer = p_ucRead + 1;
        hChannelSO = DEMO_fn_hGetChannelSuperObject(hSO, ucChannel);
        if (hChannelSO != NULL)
            hChannelSO->ulFlags |= DEMO_C_ulChannelSOFlags;
    }
}

/* ===================================================================================================== *
 * Vague 7 (lot fx) : transformations compressées (demi-flottants) des démos
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Wave 7 (fx batch): compressed transformations (half floats) of the demos
 * ===================================================================================================== */

#define DEMO_C_wHalfOne 0x3c00                /* 1,0 en demi-flottant | EN: 1.0 as a half float */
#define DEMO_C_ulHalfExpBias 112              /* 127 - 15 */
#define DEMO_C_lHalfMinExp (-15)
#define DEMO_C_lHalfMaxExp 16
#define DEMO_C_ulDebugSize 80

/* Types de transformation compressée | EN: Compressed transformation types */
#define DEMO_C_uwCTIdentity 1
#define DEMO_C_uwCTTranslation 2
#define DEMO_C_uwCTZoom 3
#define DEMO_C_uwCTScale 4
#define DEMO_C_uwCTRotation 5
#define DEMO_C_uwCTRotationZoom 6
#define DEMO_C_uwCTRaw1 7
#define DEMO_C_uwCTRaw2 8
#define DEMO_C_uwCTLastType 9

/* Demi-flottant -> flottant (bits recomposés ; exposant nul : mantisse gardée telle quelle)
 * EN: Half float -> float (bits reassembled; zero exponent: mantissa kept as is) */
static MTH_tdxReal DEMO_fn_xHalfToFloat(ubiS16 wHalf)
{
    ubiU32 ulExp = ((ubiU32)wHalf >> 10) & 0x1f;
    ubiU32 ulBits = ((ubiU32)(wHalf & 0x8000) << 16) | ((ubiU32)(wHalf & 0x3ff) << 13);
    MTH_tdxReal xValue;

    if (ulExp != 0)
        ulBits |= (ulExp + DEMO_C_ulHalfExpBias) << 23;
    R3_CopyWord(&xValue, &ulBits);
    return xValue;
}

/* Quatre demi-flottants -> vecteur (les quatre lus avant d'écrire : la destination peut recouvrir la source)
 * EN: Four half floats -> vector (all four read before writing: the destination may overlap the source) */
static void DEMO_fn_vHalfToVector(MTH4D_tdstVector *p_stDst, ubiS16 *a4_wHalf)
{
    MTH_tdxReal xW = DEMO_fn_xHalfToFloat(a4_wHalf[3]);
    MTH_tdxReal xZ = DEMO_fn_xHalfToFloat(a4_wHalf[2]);
    MTH_tdxReal xY = DEMO_fn_xHalfToFloat(a4_wHalf[1]);
    MTH_tdxReal xX = DEMO_fn_xHalfToFloat(a4_wHalf[0]);

    p_stDst->xX = xX;
    p_stDst->xY = xY;
    p_stDst->xZ = xZ;
    p_stDst->xW = xW;
}

/* 0x19ca70 — décompresse une transformation de démo (p_stT peut être p_stCT : ordre des lectures conservé)
 * EN: decompresses a demo transformation (p_stT may be p_stCT: order of reads preserved) */
void fn_vDecompressTransform(MAT_tdstTransformation *p_stT, tdstDemoCompressedTransform *p_stCT)
{
    p_stT->eType = p_stCT->uwType;
    DEMO_fn_vHalfToVector(&p_stT->stTransformMatrix.stCol_0, p_stCT->a4_a4_wMatrix[0]);
    DEMO_fn_vHalfToVector(&p_stT->stTransformMatrix.stCol_1, p_stCT->a4_a4_wMatrix[1]);
    DEMO_fn_vHalfToVector(&p_stT->stTransformMatrix.stCol_2, p_stCT->a4_a4_wMatrix[2]);
    DEMO_fn_vHalfToVector(&p_stT->stTransformMatrix.stCol_3, p_stCT->a4_a4_wMatrix[3]);
    DEMO_fn_vHalfToVector(&p_stT->stScaleVector, p_stCT->a4_wScale);
}

/* Flottant -> demi-flottant. Trop petit : message, et le plafond (exposant 16) donne une mantisse nulle : les
 * mantisses de repli (1 et 1023) sont décalées comme une mantisse de flottant (sic : 1023 voulu tel quel)
 * EN: Float -> half float. Too small: message, and the ceiling (exponent 16) gives a zero mantissa: the fallback
 * mantissas (1 and 1023) are shifted like a float mantissa (sic: 1023 intended as is) */
static ubiS16 DEMO_fn_wFloatToHalf(MTH_tdxReal xValue)
{
    ubiU32 ulBits;
    ubiS32 lExp;
    ubiU32 ulMantissa, ulHalfExp = 0;

    R3_CopyWord(&ulBits, &xValue);
    lExp = (ubiS32)((ulBits >> 23) & 0xff);
    ulMantissa = ulBits & 0x7fffff;
    if (lExp != 0) {
        lExp -= 127;
        if (lExp < DEMO_C_lHalfMinExp) {
            char szDebug[DEMO_C_ulDebugSize];

            sprintf(szDebug, "float abs val too small to be compressed %f -> 0\n", (double)xValue);
            OutputDebugStringA(szDebug);
            lExp = DEMO_C_lHalfMinExp;
            ulMantissa = 1;
        }
        if (lExp > DEMO_C_lHalfMaxExp) {
            lExp = DEMO_C_lHalfMaxExp;
            ulMantissa = 1023;
        }
        ulHalfExp = (ubiU32)(lExp + 15) << 10;
    }
    return (ubiS16)(((ulBits & 0x80000000u) >> 16) | ulHalfExp | (ulMantissa >> 13));
}

/* Avance du pointeur de lecture de la démo | EN: Advance of the demo read pointer */
static void DEMO_fn_vSkip(ubiU32 ulSize)
{
    DEMO_g_p_vReadPointer = (ubiU8 *)DEMO_g_p_vReadPointer + ulSize;
}

/* Copie de la démo : quatre demi-flottants (copiés par 8 octets d'un coup dans l'original)
 * EN: Demo copy: four half floats (copied 8 bytes at once in the original) */
static void DEMO_fn_vReadQuaternion(tdstDemoCompressedTransform *p_stCT)
{
    ubiS16 *p_wRead = (ubiS16 *)DEMO_g_p_vReadPointer;
    ubiU32 i;

    for (i = 0; i < 4; i++)
        p_stCT->a4_a4_wMatrix[0][i] = p_wRead[i];
    DEMO_fn_vSkip(4 * sizeof(ubiS16));
}

/* Compresse les colonnes 0 à 2 (W compris) de la matrice | EN: Compresses columns 0 to 2 (W included) of the matrix */
static void DEMO_fn_vCompressRotation(tdstDemoCompressedTransform *p_stCT, MTH4D_tdstMatrix *p_stM)
{
    MTH4D_tdstVector *a3_stCol[3];
    ubiU32 i;

    a3_stCol[0] = &p_stM->stCol_0;
    a3_stCol[1] = &p_stM->stCol_1;
    a3_stCol[2] = &p_stM->stCol_2;
    for (i = 0; i < 3; i++) {
        p_stCT->a4_a4_wMatrix[i][0] = DEMO_fn_wFloatToHalf(a3_stCol[i]->xX);
        p_stCT->a4_a4_wMatrix[i][1] = DEMO_fn_wFloatToHalf(a3_stCol[i]->xY);
        p_stCT->a4_a4_wMatrix[i][2] = DEMO_fn_wFloatToHalf(a3_stCol[i]->xZ);
        p_stCT->a4_a4_wMatrix[i][3] = DEMO_fn_wFloatToHalf(a3_stCol[i]->xW);
    }
}

/* Unités de la diagonale (colonnes 0 à 3) et de l'échelle
 * EN: Ones of the diagonal (columns 0 to 3) and of the scale */
static void DEMO_fn_vSetIdentityHalves(tdstDemoCompressedTransform *p_stCT)
{
    p_stCT->a4_wScale[3] = DEMO_C_wHalfOne;
    p_stCT->a4_wScale[2] = DEMO_C_wHalfOne;
    p_stCT->a4_wScale[1] = DEMO_C_wHalfOne;
    p_stCT->a4_wScale[0] = DEMO_C_wHalfOne;
    p_stCT->a4_a4_wMatrix[3][3] = DEMO_C_wHalfOne;
    p_stCT->a4_a4_wMatrix[2][2] = DEMO_C_wHalfOne;
    p_stCT->a4_a4_wMatrix[1][1] = DEMO_C_wHalfOne;
    p_stCT->a4_a4_wMatrix[0][0] = DEMO_C_wHalfOne;
}

/* Translation (3 demi-flottants) lue dans la colonne 3, W = 1
 * EN: Translation (3 half floats) read into column 3, W = 1 */
static void DEMO_fn_vReadTranslation(tdstDemoCompressedTransform *p_stCT)
{
    R3_MemMove(p_stCT->a4_a4_wMatrix[3], DEMO_g_p_vReadPointer, 3 * sizeof(ubiS16));
    DEMO_fn_vSkip(3 * sizeof(ubiS16));
    p_stCT->a4_a4_wMatrix[3][3] = DEMO_C_wHalfOne;
}

/* 0x19b8a0 — lit dans la démo une transformation, stockée selon son type (identité, translation, zoom, échelle,
 * rotation en quaternion, rotation et zoom, ou brute), et la remet sous forme compressée complète.
 * Lectures dans l'ordre des octets de l'hôte (comme l'original).
 * EN: reads from the demo a transformation, stored according to its type (identity, translation, zoom, scale,
 * quaternion rotation, rotation and zoom, or raw), and restores it to the full compressed form.
 * Reads in host byte order (like the original). */
void fn_vDemoReadCompressedTransform(tdstDemoCompressedTransform *p_stCT)
{
    MTH4D_tdstMatrix stMatrix;
    ubiS16 wZoom;

    memset(p_stCT, 0, sizeof(tdstDemoCompressedTransform));
    p_stCT->uwType = *(ubiU16 *)DEMO_g_p_vReadPointer;
    DEMO_fn_vSkip(sizeof(ubiU16));
    if (p_stCT->uwType > DEMO_C_uwCTLastType)
        return;
    switch (p_stCT->uwType) {
    case DEMO_C_uwCTIdentity:
        DEMO_fn_vSetIdentityHalves(p_stCT);
        break;
    case DEMO_C_uwCTTranslation:
        DEMO_fn_vSetIdentityHalves(p_stCT);
        R3_MemMove(p_stCT->a4_a4_wMatrix[3], DEMO_g_p_vReadPointer, 3 * sizeof(ubiS16));
        DEMO_fn_vSkip(3 * sizeof(ubiS16));
        break;
    case DEMO_C_uwCTZoom:
        DEMO_fn_vReadTranslation(p_stCT);
        p_stCT->a4_a4_wMatrix[0][0] = *(ubiS16 *)DEMO_g_p_vReadPointer;
        DEMO_fn_vSkip(sizeof(ubiS16));
        wZoom = p_stCT->a4_a4_wMatrix[0][0];
        p_stCT->a4_wScale[3] = wZoom;
        p_stCT->a4_wScale[2] = wZoom;
        p_stCT->a4_wScale[1] = wZoom;
        p_stCT->a4_wScale[0] = wZoom;
        p_stCT->a4_a4_wMatrix[3][3] = wZoom;  /* W de la translation = zoom (écrase le 1 posé avant)
                                               * EN: W of the translation = zoom (overwrites the 1 set before) */
        p_stCT->a4_a4_wMatrix[2][2] = wZoom;
        p_stCT->a4_a4_wMatrix[1][1] = wZoom;
        break;
    case DEMO_C_uwCTScale:
        DEMO_fn_vReadTranslation(p_stCT);
        R3_MemMove(p_stCT->a4_wScale, DEMO_g_p_vReadPointer, 3 * sizeof(ubiS16));
        DEMO_fn_vSkip(3 * sizeof(ubiS16));
        p_stCT->a4_a4_wMatrix[0][0] = p_stCT->a4_wScale[0];
        p_stCT->a4_a4_wMatrix[1][1] = p_stCT->a4_wScale[1];
        p_stCT->a4_a4_wMatrix[2][2] = p_stCT->a4_wScale[2];
        break;
    case DEMO_C_uwCTRotation:
        DEMO_fn_vReadTranslation(p_stCT);
        DEMO_fn_vReadQuaternion(p_stCT);
        MAT_fn_vQuatToMatrix(&stMatrix, DEMO_fn_xHalfToFloat(p_stCT->a4_a4_wMatrix[0][0]),
                             DEMO_fn_xHalfToFloat(p_stCT->a4_a4_wMatrix[0][1]),
                             DEMO_fn_xHalfToFloat(p_stCT->a4_a4_wMatrix[0][2]),
                             DEMO_fn_xHalfToFloat(p_stCT->a4_a4_wMatrix[0][3]));
        DEMO_fn_vCompressRotation(p_stCT, &stMatrix);
        p_stCT->a4_wScale[3] = DEMO_C_wHalfOne;
        p_stCT->a4_wScale[2] = DEMO_C_wHalfOne;
        p_stCT->a4_wScale[1] = DEMO_C_wHalfOne;
        p_stCT->a4_wScale[0] = DEMO_C_wHalfOne;
        break;
    case DEMO_C_uwCTRotationZoom: {
        MTH_tdxReal xZoom;

        DEMO_fn_vReadTranslation(p_stCT);
        p_stCT->a4_wScale[0] = *(ubiS16 *)DEMO_g_p_vReadPointer;
        DEMO_fn_vSkip(sizeof(ubiS16));
        DEMO_fn_vReadQuaternion(p_stCT);
        MAT_fn_vQuatToMatrix(&stMatrix, DEMO_fn_xHalfToFloat(p_stCT->a4_a4_wMatrix[0][0]),
                             DEMO_fn_xHalfToFloat(p_stCT->a4_a4_wMatrix[0][1]),
                             DEMO_fn_xHalfToFloat(p_stCT->a4_a4_wMatrix[0][2]),
                             DEMO_fn_xHalfToFloat(p_stCT->a4_a4_wMatrix[0][3]));
        xZoom = DEMO_fn_xHalfToFloat(p_stCT->a4_wScale[0]);
        stMatrix.stCol_0.xX = stMatrix.stCol_0.xX * xZoom;
        stMatrix.stCol_0.xY = stMatrix.stCol_0.xY * xZoom;
        stMatrix.stCol_0.xZ = stMatrix.stCol_0.xZ * xZoom;
        stMatrix.stCol_0.xW = 0.0f;
        stMatrix.stCol_1.xX = stMatrix.stCol_1.xX * xZoom;
        stMatrix.stCol_1.xY = stMatrix.stCol_1.xY * xZoom;
        stMatrix.stCol_1.xZ = stMatrix.stCol_1.xZ * xZoom;
        stMatrix.stCol_1.xW = 0.0f;
        stMatrix.stCol_2.xX = stMatrix.stCol_2.xX * xZoom;
        stMatrix.stCol_2.xY = stMatrix.stCol_2.xY * xZoom;
        stMatrix.stCol_2.xZ = stMatrix.stCol_2.xZ * xZoom;
        stMatrix.stCol_2.xW = 0.0f;
        DEMO_fn_vCompressRotation(p_stCT, &stMatrix);
        p_stCT->a4_wScale[2] = p_stCT->a4_wScale[0];
        p_stCT->a4_wScale[1] = p_stCT->a4_wScale[0];
        p_stCT->a4_wScale[3] = DEMO_C_wHalfOne;
        break;
    }
    case DEMO_C_uwCTRaw1:
    case DEMO_C_uwCTRaw2:
        R3_MemMove(p_stCT, DEMO_g_p_vReadPointer, sizeof(tdstDemoCompressedTransform));
        DEMO_fn_vSkip(sizeof(tdstDemoCompressedTransform));
        break;
    default:
        break;
    }
}

/* ===================================================================================================== *
 * Vague 7 (lot fx) : lecture d'une trame de démo
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Wave 7 (fx batch): reading of a demo frame
 * ===================================================================================================== */
#include "../hie/hie.h"

extern ubiS32 DEMO_g_lNbDeferredReads;
extern void *DEMO_g_a_p_vDeferredReads[];
extern ubiU32 DEMO_g_bNoTimeSync;
extern ubiU16 GAM_g_uwNoEventSound;

ubiS16 TMR_fn_wWait(ubiU32 ulDelay);
void SND_fn_vSynchroSound(void);
void GAM_fn_vAskToChangeLevel(char *szLevel, ubiU8 ucMode);
void fn_vChangeEngineMode(ubiU8 ucMode);
void fn_vReinitTheMap(void);
void fn_vTreatCharactersInSector(HIE_tdstSuperObject *hSO);
void AGO_vClearUnwanted110AGOsForDemos(void);
void DEMO_fn_vReadAndTreatAllExtendedFlag(ubiU16 uwFlags);

#define DEMO_C_uwFlagExtended 0x8000
#define DEMO_C_uwFlagCompressActorNumber 0x2000
#define DEMO_C_uwFlagIsAnAlways 0x1000
#define DEMO_C_uwFlagNewEngineFrame 0x0001    /* avec DEMO_C_uwFlagExtended : fin de la trame du moteur
                                               * EN: with DEMO_C_uwFlagExtended: end of the engine frame */
#define DEMO_C_uwActorSuperimposed 0x4000     /* rang + 0x4000 : perso superposé
                                               * EN: rank + 0x4000: superimposed character */
#define DEMO_C_ulTestInputMinPosition 60      /* la démo ne s'interrompt pas avant cette position
                                               * EN: the demo is not interrupted before this position */
#define DEMO_C_ucMiscFlagDemoTreated 0x04     /* tdstStandardGame.ucMiscFlags (même bit que DEMO_C_ucMiscFlagDemoActive)
                                               * EN: tdstStandardGame.ucMiscFlags (same bit as
                                               * DEMO_C_ucMiscFlagDemoActive) */
#define DEMO_C_uwChannelTranslation 8         /* types d'une relecture de canal | EN: types of a channel replay */
#define DEMO_C_uwChannelNoMatrix 9
#define DEMO_C_uwChannelCompressed 26
#define DEMO_C_uwChannelTypeMask 0x7fff
#define DEMO_C_ucEngineModeAfterDemo 2

/* Perso de rang uwIndex dans la liste de la démo | EN: Character of rank uwIndex in the demo list */
static DEMO_tdstSONode *DEMO_fn_p_stGetNode(ubiU16 uwIndex)
{
    DEMO_tdstSONode *p_stNode = DEMO_g_p_stSOList->p_stFirst;
    ubiS32 i;

    for (i = 0; i < (ubiS32)uwIndex; i++)
        p_stNode = p_stNode->p_stNext;
    return p_stNode;
}

/* 0x1982b0 — lit une trame de la démo : drapeaux de chaque perso jusqu'au marqueur de fin de trame (les trames en
 * retard sur l'horloge sont enchaînées), puis les canaux à relire. Fin de la démo (ou touche pressée si les entrées
 * sont testées) : retour au jeu normal, rend 0. Lectures dans l'ordre des octets de l'hôte (comme l'original).
 * EN: reads a demo frame: flags of each character up to the end-of-frame marker (frames behind the clock are
 * chained), then the channels to replay. End of the demo (or key pressed if inputs are tested): return to
 * normal game, returns 0. Reads in host byte order (like the original). */
ubiU32 DEMO_fn_bUpdateDynamicHierarchy(void)
{
    ubiU16 uwFlags = 0;
    ubiU32 ulElapsed;
    MTH3D_tdstVector stPosition;
    tdstDemoCompressedTransform stCompressed;
    void *p_vSavedRead;
    ubiS32 i;

    if (DEMO_g_lReadMode != 0) {
        DEMO_g_lReadMode = DEMO_g_lReadMode - 1;
        if (DEMO_g_lReadMode == 0) {
            DEMO_g_ulReadPosition = 0;
            DEMO_g_p_vReadPointer = DEMO_g_p_vDemoBuffer;
            OutputDebugStringA("PLAY DEMO\n");
            DEMO_g_ulFrameCounter = 0;
            DEMO_g_ulStartTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
        }
        return 1;
    }
    if (DEMO_g_ulReadPosition >= DEMO_g_ulDemoHeader ||
        (DEMO_g_lTestInputDuringDemo != 0 && DEMO_g_ulReadPosition > DEMO_C_ulTestInputMinPosition)) {
        CAM_g_uwEngineMode = 0;
        OutputDebugStringA("DEMO STOP    NORMAL PLAY\n");
        if (GAM_g_uwNoEventSound == 1) {
            GAM_g_uwNoEventSound = 0;
            fn_vChangeEngineMode(DEMO_C_ucEngineModeAfterDemo);
        }
        fn_vReinitTheMap();
        if (DEMO_g_szMapToLoad[0] != '\0') {
            GAM_fn_vAskToChangeLevel(DEMO_g_szMapToLoad, 0);
            DEMO_g_szMapToLoad[0] = '\0';
        }
        return 0;
    }

    ulElapsed = GAM_g_stEngineStructure.ulCurrentTimerCount - DEMO_g_ulStartTime;
    if (DEMO_g_bNoTimeSync == 0 && DEMO_g_ulFrameCounter > ulElapsed)
        TMR_fn_wWait(DEMO_g_ulFrameCounter - ulElapsed);

    for (;;) {
        ubiU8 *p_ucRead = (ubiU8 *)DEMO_g_p_vReadPointer;
        ubiU8 bEndOfFrame = 0, bLate, bStop;

        uwFlags = *(ubiU16 *)p_ucRead;
        if ((uwFlags & DEMO_C_uwFlagExtended) == DEMO_C_uwFlagExtended) {
            OutputDebugStringA("DEMO_FLAG_EXTENDED\n");
            DEMO_fn_vReadAndTreatAllExtendedFlag(uwFlags);
        } else {
            ubiU16 uwIndex;
            ubiU8 bSuperimposed = 0;
            DEMO_tdstSONode *p_stNode;

            if ((uwFlags & DEMO_C_uwFlagCompressActorNumber) == DEMO_C_uwFlagCompressActorNumber) {
                OutputDebugStringA("DEMO_FLAG_COMPRESS_ACTOR_NUMBER\n");
                uwIndex = p_ucRead[2];
            } else {
                uwIndex = *(ubiU16 *)(p_ucRead + 2);
            }
            if (uwIndex >= DEMO_C_uwActorSuperimposed) {
                uwIndex = (ubiU16)(uwIndex - DEMO_C_uwActorSuperimposed);
                bSuperimposed = 1;
            }
            p_stNode = DEMO_fn_p_stGetNode(uwIndex);
            if (bSuperimposed)
                HIE_fn_SO_vSetSuperimposedFlag(p_stNode->hSO);

            if ((uwFlags & DEMO_C_uwFlagActivate) == DEMO_C_uwFlagActivate)
                OutputDebugStringA("DEMO_FLAG_ACTIVATE\n");
            else if ((uwFlags & DEMO_C_uwFlagDesactivate) == DEMO_C_uwFlagDesactivate)
                OutputDebugStringA("DEMO_FLAG_DESACTIVATE\n");
            else if ((uwFlags & DEMO_C_uwFlagActivateChannel) == DEMO_C_uwFlagActivateChannel)
                OutputDebugStringA("DEMO_FLAG_ACTIVATE_CANAL\n");
            else if ((uwFlags & DEMO_C_uwFlagDesactivateChannel) == DEMO_C_uwFlagDesactivateChannel)
                OutputDebugStringA("DEMO_FLAG_DESACTIVATE_CANAL\n");
            else
                goto l_NoActivation;
            if ((uwFlags & DEMO_C_uwFlagIsAnAlways) == DEMO_C_uwFlagIsAnAlways) {
                OutputDebugStringA("DEMO_FLAG_IS_AN_ALWAYS\n");
                DEMO_fn_vReadAlwaysActivationDesactivation(p_stNode->hSO);
            } else {
                DEMO_fn_vReadAndChangeActivationDesactivation(p_stNode->hSO);
            }
            goto l_Next;
        l_NoActivation:
            if (p_stNode->hSO->ulTypeOfLinkedObject == 2) {
                tdstEngineObject *p_stEngine = M_hEngineObject(p_stNode->hSO);

                p_stEngine->h_StandardGame->ucMiscFlags |= DEMO_C_ucMiscFlagDemoTreated;
                p_stEngine->h_StandardGame->ulLastTrame = GAM_g_stEngineStructure.ulTrameNumber - 1;
                fn_vTreatCharactersInSector(p_stNode->hSO);
            }
        }
    l_Next:
        if (DEMO_g_ulReadPosition >= DEMO_g_ulDemoHeader)
            break;
        if ((uwFlags & DEMO_C_uwFlagExtended) == DEMO_C_uwFlagExtended) {
            OutputDebugStringA("DEMO_FLAG_EXTENDED\n");
            if ((uwFlags & DEMO_C_uwFlagNewEngineFrame) == DEMO_C_uwFlagNewEngineFrame) {
                OutputDebugStringA("DEMO_FLAG_NEW_ENGINE_FRAME\n");
                bEndOfFrame = 1;
            }
        }
        bLate = DEMO_g_bNoTimeSync == 0 && DEMO_g_ulFrameCounter < ulElapsed;
        bStop = bEndOfFrame && !bLate;
        if (bEndOfFrame && bStop) {
            AGO_vClearUnwanted110AGOsForDemos();
            SND_fn_vSynchroSound();
            DEMO_g_lNbDeferredReads = 0;
        }
        if (bStop)
            break;
    }

    /* canaux à relire | EN: channels to replay */
    memset(&stPosition, 0, sizeof(stPosition));
    p_vSavedRead = DEMO_g_p_vReadPointer;
    for (i = 0; i < DEMO_g_lNbDeferredReads; i++) {
        ubiU8 *p_ucRead = (ubiU8 *)DEMO_g_a_p_vDeferredReads[i];
        ubiU16 uwType, uwActor;
        ubiU8 ucChannel;
        DEMO_tdstSONode *p_stNode;
        tdstAChannel *hChannels;
        HIE_tdstSuperObject *hChannelSO;
        HIE_tdstSuperObject *hChild;
        MAT_tdstTransformation *p_stMatrix;

        DEMO_g_p_vReadPointer = p_ucRead;
        DEMO_g_p_vReadPointer = p_ucRead + 2;
        uwType = (ubiU16)(*(ubiU16 *)p_ucRead & DEMO_C_uwChannelTypeMask);
        uwActor = *(ubiU16 *)(p_ucRead + 2);
        DEMO_g_p_vReadPointer = p_ucRead + 4;
        ucChannel = p_ucRead[4];
        DEMO_g_p_vReadPointer = p_ucRead + 5;
        if (uwType == DEMO_C_uwChannelTranslation) {
            R3_MemMove(&stPosition, p_ucRead + 5, sizeof(stPosition));
            DEMO_g_p_vReadPointer = (ubiU8 *)DEMO_g_p_vReadPointer + sizeof(stPosition);
        } else if (uwType == DEMO_C_uwChannelCompressed) {
            fn_vDemoReadCompressedTransform(&stCompressed);
        }
        p_stNode = DEMO_fn_p_stGetNode(uwActor);
        hChannels = M_hEngineObject(p_stNode->hSO)->h_3dData->hArrayOfChannels;
        if (hChannels == NULL)
            continue;
        hChannelSO = hChannels[ucChannel].hSuperObject;
        if (hChannelSO == NULL)
            continue;
        p_stMatrix = (MAT_tdstTransformation *)hChannelSO->hLocalMatrix;
        if (uwType == DEMO_C_uwChannelNoMatrix) {
        } else if (uwType == DEMO_C_uwChannelCompressed) {
            fn_vDecompressTransform(p_stMatrix, &stCompressed);
        } else {
            if (p_stMatrix->eType == DEMO_C_lMatrixTypeIdentity)
                p_stMatrix->eType = DEMO_C_lMatrixTypeTranslation;
            R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xX, &stPosition.xX);
            R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xY, &stPosition.xY);
            R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xZ, &stPosition.xZ);
            p_stMatrix->stTransformMatrix.stCol_3.xW = 1.0f;
        }
        HIE_fn_vInvalidateOneGlobalMatrix(hChannelSO);
        for (hChild = p_stNode->hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
            HIE_fn_vInvalidateHierarchy(hChild);
        HIE_fn_vRefreshHierarchy(p_stNode->hSO);
    }
    DEMO_g_p_vReadPointer = p_vSavedRead;
    DEMO_g_lNbDeferredReads = 0;
    OutputDebugStringA("------------\n");
    return 1;
}

/* ===================================================================================================== *
 * Vague 7 (lot fx) : position complète d'un perso lue dans la démo
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Wave 7 (fx batch): full position of a character read from the demo
 * ===================================================================================================== */
#include "../cam/cam_types.h"

extern tdstState *DEMO_g_a_hIntermStates[];

ACP_tdxBool CAM_fn_bSuperObjectIsACamera(HIE_tdstSuperObject *hSO);
ubiU32 PLA_fn_bSetNewState(HIE_tdstSuperObject *hSO, tdstState *p_stState, ubiU8 ucA, ubiU8 ucB, ubiU8 ucC,
                           ubiU32 ulD, MTH_tdxReal xE, ubiU8 ucF);

#define DEMO_C_uwFlagStateChange 0x0002
#define DEMO_C_uwFlagFrameChange 0x0004
#define DEMO_C_uwFlagTransparencyChange 0x0008
#define DEMO_C_uwFlagTranslationComplete 0x0010
#define DEMO_C_uwFlagTranslationDelta 0x0020
#define DEMO_C_uwFlag4DXFormComplete 0x0040
#define DEMO_C_uwFlag4DXFormDelta 0x0080
#define DEMO_C_xTranslationDeltaUnit 0.0078125f   /* 1/128 */
#define DEMO_C_wCurrentState 32767
#define DEMO_C_ucOpaque 255
#define DEMO_C_lDrawMaskNoTransparency 8      /* HIE_tdstSuperObject.lDrawModeMask (supposé)
                                               * EN: HIE_tdstSuperObject.lDrawModeMask (assumed) */
#define DEMO_C_ulDebugLineSize 16

/* Translation (W = 1) d'une matrice qui n'est plus l'identité
 * EN: Translation (W = 1) of a matrix that is no longer the identity */
static void DEMO_fn_vSetTranslation(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stV)
{
    if (p_stT->eType == DEMO_C_lMatrixTypeIdentity)
        p_stT->eType = DEMO_C_lMatrixTypeTranslation;
    R3_CopyWord(&p_stT->stTransformMatrix.stCol_3.xX, &p_stV->xX);
    R3_CopyWord(&p_stT->stTransformMatrix.stCol_3.xY, &p_stV->xY);
    R3_CopyWord(&p_stT->stTransformMatrix.stCol_3.xZ, &p_stV->xZ);
    p_stT->stTransformMatrix.stCol_3.xW = 1.0f;
}

static void DEMO_fn_vCopyVector(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc)
{
    R3_CopyWord(&p_stDst->xX, &p_stSrc->xX);
    R3_CopyWord(&p_stDst->xY, &p_stSrc->xY);
    R3_CopyWord(&p_stDst->xZ, &p_stSrc->xZ);
}

/* 0x198990 — lit dans la démo (en lecture seulement) la position complète du perso hSO : nouvelle trame,
 * translation (complète ou par écarts de 1/128), transformation compressée (complète ou relative), matrice
 * orthonormée pour une caméra, état et image d'animation, transparence. Lectures dans l'ordre des octets de
 * l'hôte (comme l'original).
 * EN: reads from the demo (in playback only) the full position of character hSO: new frame, translation (full or
 * by deltas of 1/128), compressed transformation (full or relative), orthonormalized matrix for a camera,
 * animation state and frame, transparency. Reads in host byte order (like the original). */
void DEMO_fn_vGetACompleteCharacterPosition(HIE_tdstSuperObject *hSO)
{
    ubiS16 wState = 0;
    ubiU16 uwIndex = 0, uwFlags = 0, uwFrame;
    tdst3dData *p_st3dData = M_hEngineObject(hSO)->h_3dData;
    DEMO_tdstSONode *p_stNode;
    MAT_tdstTransformation *p_stLocal;
    ACP_tdxBool bCamera;
    tdstDemoCompressedTransform stCompressed;
    MTH3D_tdstVector stPosition;
    char szDebug[DEMO_C_ulDebugLineSize];
    ubiU8 *p_ucRead;

    if (CAM_g_uwEngineMode != DEMO_C_uwModeRead)
        return;
    if (DEMO_g_lReadMode != 0)
        return;
    for (p_stNode = DEMO_g_p_stSOList->p_stFirst; p_stNode != NULL; p_stNode = p_stNode->p_stNext)
        if (p_stNode->hSO == hSO)
            break;
    p_stLocal = (MAT_tdstTransformation *)hSO->hLocalMatrix;
    bCamera = CAM_fn_bSuperObjectIsACamera(hSO);

    p_ucRead = (ubiU8 *)DEMO_g_p_vReadPointer;
    uwFlags = *(ubiU16 *)p_ucRead;
    DEMO_g_p_vReadPointer = p_ucRead + 2;
    if ((uwFlags & DEMO_C_uwFlagCompressActorNumber) == DEMO_C_uwFlagCompressActorNumber) {
        OutputDebugStringA("DEMO_FLAG_COMPRESS_ACTOR_NUMBER\n");
        p_ucRead = (ubiU8 *)DEMO_g_p_vReadPointer;
        uwIndex = p_ucRead[0];
        DEMO_g_p_vReadPointer = p_ucRead + 1;
    } else {
        p_ucRead = (ubiU8 *)DEMO_g_p_vReadPointer;
        uwIndex = *(ubiU16 *)p_ucRead;
        DEMO_g_p_vReadPointer = p_ucRead + 2;
    }
    (void)uwIndex;
    if ((uwFlags & DEMO_C_uwFlagNewEngineFrame) == DEMO_C_uwFlagNewEngineFrame) {
        ubiU16 uwDelay;

        OutputDebugStringA("DEMO_FLAG_NEW_ENGINE_FRAME\n");
        p_ucRead = (ubiU8 *)DEMO_g_p_vReadPointer;
        uwDelay = *(ubiU16 *)p_ucRead;
        DEMO_g_p_vReadPointer = p_ucRead + 2;
        DEMO_g_ulFrameCounter = DEMO_g_ulFrameCounter + uwDelay;
        DEMO_g_ulReadPosition = DEMO_g_ulReadPosition + 1;
        sprintf(szDebug, "CF:%4d\n", DEMO_g_ulReadPosition);
        OutputDebugStringA(szDebug);
    }
    if ((uwFlags & DEMO_C_uwFlagTranslationComplete) == DEMO_C_uwFlagTranslationComplete) {
        OutputDebugStringA("DEMO_FLAG_TRANSLATION_COMPLETE\n");
        R3_MemMove(&p_stNode->stPosition, DEMO_g_p_vReadPointer, sizeof(MTH3D_tdstVector));
        DEMO_fn_vSkip(sizeof(MTH3D_tdstVector));
        DEMO_fn_vSetTranslation(p_stLocal, &p_stNode->stPosition);
    }
    if ((uwFlags & DEMO_C_uwFlagTranslationDelta) == DEMO_C_uwFlagTranslationDelta) {
        ubiS8 a3_cDelta[3];

        OutputDebugStringA("DEMO_FLAG_TRANSLATION_DELTA\n");
        R3_MemMove(a3_cDelta, DEMO_g_p_vReadPointer, 3);
        DEMO_fn_vSkip(3);
        p_stNode->stPosition.xX = R3_FMA((MTH_tdxReal)a3_cDelta[0], DEMO_C_xTranslationDeltaUnit,
                                         p_stNode->stPosition.xX);
        p_stNode->stPosition.xY = R3_FMA((MTH_tdxReal)a3_cDelta[1], DEMO_C_xTranslationDeltaUnit,
                                         p_stNode->stPosition.xY);
        p_stNode->stPosition.xZ = R3_FMA((MTH_tdxReal)a3_cDelta[2], DEMO_C_xTranslationDeltaUnit,
                                         p_stNode->stPosition.xZ);
        DEMO_fn_vSetTranslation(p_stLocal, &p_stNode->stPosition);
    }
    if ((uwFlags & DEMO_C_uwFlag4DXFormComplete) == DEMO_C_uwFlag4DXFormComplete) {
        OutputDebugStringA("DEMO_FLAG_4DXFORM_COMPLETE\n");
        R3_MemMove(&stPosition, DEMO_g_p_vReadPointer, sizeof(MTH3D_tdstVector));
        DEMO_fn_vSkip(sizeof(MTH3D_tdstVector));
        fn_vDemoReadCompressedTransform(&stCompressed);
        R3_MemMove(&p_stNode->stTransform, &stCompressed, sizeof(tdstDemoCompressedTransform));
        fn_vDecompressTransform(p_stLocal, &stCompressed);
        DEMO_fn_vSetTranslation(p_stLocal, &stPosition);
        DEMO_fn_vCopyVector(&p_stNode->stPosition, &stPosition);
    }
    if ((uwFlags & DEMO_C_uwFlag4DXFormDelta) == DEMO_C_uwFlag4DXFormDelta) {
        OutputDebugStringA("DEMO_FLAG_4DXFORM_DELTA\n");
        fn_vDemoReadCompressedTransform(&stCompressed);
        R3_MemMove(&p_stNode->stTransform, &stCompressed, sizeof(tdstDemoCompressedTransform));
        fn_vDecompressTransform(p_stLocal, &stCompressed);
        MAT_fn_vTranslate(p_stLocal, &p_stNode->stPosition);
        DEMO_fn_vCopyVector(&p_stNode->stPosition, (MTH3D_tdstVector *)&p_stLocal->stTransformMatrix.stCol_3);
    }
    if (bCamera) {
        /* caméra : colonne 0 normée, colonne 2 = 0 ^ (1 normée), colonne 1 = 2 ^ 0
         * EN: camera: column 0 normalized, column 2 = 0 ^ (1 normalized), column 1 = 2 ^ 0 */
        MTH4D_tdstVector *p_stC0 = &p_stLocal->stTransformMatrix.stCol_0;
        MTH4D_tdstVector *p_stC1 = &p_stLocal->stTransformMatrix.stCol_1;
        MTH4D_tdstVector *p_stC2 = &p_stLocal->stTransformMatrix.stCol_2;
        MTH_tdxReal xInv, xC1X, xC1Y, xC1Z, xC2X, xC2Y, xC2Z;

        xInv = 1.0f / (MTH_tdxReal)sqrt((double)(p_stC0->xZ * p_stC0->xZ +
                                                 (p_stC0->xX * p_stC0->xX + p_stC0->xY * p_stC0->xY)));
        p_stC0->xX = p_stC0->xX * xInv;
        p_stC0->xY = p_stC0->xY * xInv;
        p_stC0->xZ = p_stC0->xZ * xInv;
        p_stC0->xW = 1.0f;
        xInv = 1.0f / (MTH_tdxReal)sqrt((double)(p_stC1->xZ * p_stC1->xZ +
                                                 (p_stC1->xX * p_stC1->xX + p_stC1->xY * p_stC1->xY)));
        xC1Y = p_stC1->xY * xInv;
        xC1Z = p_stC1->xZ * xInv;
        xC1X = p_stC1->xX * xInv;
        xC2X = R3_FMS(p_stC0->xY, xC1Z, p_stC0->xZ * xC1Y);
        p_stC2->xX = xC2X;
        xC2Y = R3_FMS(p_stC0->xZ, xC1X, p_stC0->xX * xC1Z);
        p_stC2->xY = xC2Y;
        xC2Z = R3_FMS(p_stC0->xX, xC1Y, p_stC0->xY * xC1X);
        p_stC2->xZ = xC2Z;
        p_stC2->xW = 1.0f;
        p_stC1->xX = R3_FMS(xC2Y, p_stC0->xZ, xC2Z * p_stC0->xY);
        p_stC1->xY = R3_FMS(xC2Z, p_stC0->xX, xC2X * p_stC0->xZ);
        p_stC1->xZ = R3_FMS(xC2X, p_stC0->xY, xC2Y * p_stC0->xX);
        p_stC1->xW = 1.0f;
    }
    if ((uwFlags & DEMO_C_uwFlagStateChange) == DEMO_C_uwFlagStateChange) {
        OutputDebugStringA("DEMO_FLAG_STATE_CHANGE\n");
        p_ucRead = (ubiU8 *)DEMO_g_p_vReadPointer;
        wState = *(ubiS16 *)p_ucRead;
        DEMO_g_p_vReadPointer = p_ucRead + 2;
        p_stNode->wState = wState;
    } else {
        wState = p_stNode->wState;
    }
    if ((uwFlags & DEMO_C_uwFlagFrameChange) == DEMO_C_uwFlagFrameChange) {
        OutputDebugStringA("DEMO_FLAG_FRAME_CHANGE\n");
        p_ucRead = (ubiU8 *)DEMO_g_p_vReadPointer;
        uwFrame = *(ubiU16 *)p_ucRead;
        DEMO_g_p_vReadPointer = p_ucRead + 2;
        sprintf(szDebug, "%4d\n", uwFrame);
        OutputDebugStringA(szDebug);
        p_stNode->uwFrame = uwFrame;
    } else {
        uwFrame = p_stNode->uwFrame;
    }
    R3_MemMove(hSO->hGlobalMatrix, hSO->hLocalMatrix, sizeof(MAT_tdstTransformation));

    if ((uwFlags & DEMO_C_uwFlagFrameChange) == DEMO_C_uwFlagFrameChange) {
        OutputDebugStringA("DEMO_FLAG_FRAME_CHANGE\n");
    } else if ((uwFlags & DEMO_C_uwFlagStateChange) == DEMO_C_uwFlagStateChange) {
        OutputDebugStringA("DEMO_FLAG_STATE_CHANGE\n");
    } else {
        goto l_Transparency;
    }
    {
        tdstState *hState;
        ubiU8 ucForce = 0;

        if (wState == DEMO_C_wCurrentState) {
            hState = p_st3dData->h_CurrentState;
        } else if (wState >= 0) {
            ubiS32 i;

            hState = p_st3dData->h_Family->hFirstState;
            for (i = 0; i < wState; i++)
                hState = hState->hNextBrother;
        } else {
            wState = (ubiS16)(-1 - wState);
            printf("switch to interm state # %d\n", wState);
            hState = DEMO_g_a_hIntermStates[wState];
            if (hState == NULL) {
                printf("interm state is null : ignore it !\n");
                hState = p_st3dData->h_CurrentState;
            }
        }
        if (hState != p_st3dData->h_CurrentState || uwFrame == 0) {
            PLA_fn_bSetNewState(hSO, hState, 1, 0, 1, 0, 0.0f, 0);
            if (M_hEngineObject(hSO)->h_Micro == NULL)
                PLA_fn_vSetCurrFrame(hSO, (ubiS16)uwFrame);
        } else {
            ubiS32 lSavedFrameByFrame;
            tdstAnim3d *p_stAnim = p_st3dData->h_CurrentState->p_stAnim;

            lSavedFrameByFrame = PLA_g_lFrameByFrame;
            if (p_stAnim != NULL && uwFrame > p_stAnim->uwNumberOfFrames) {
                uwFrame = 1;
                printf("forcing to %d\n", 1);
                ucForce = 1;
            }
            p_st3dData->xCurrentFrame = (MTH_tdxReal)(ubiU16)(uwFrame - 1);
            PLA_g_lFrameByFrame = 1;
            PLA_fn_bDoAnimPlayerForCharacter(hSO, ucForce, 0);
            PLA_g_lFrameByFrame = lSavedFrameByFrame;
        }
    }
l_Transparency:
    if ((uwFlags & DEMO_C_uwFlagTransparencyChange) == DEMO_C_uwFlagTransparencyChange) {
        OutputDebugStringA("DEMO_FLAG_TRANSPARENCY_CHANGE\n");
        p_ucRead = (ubiU8 *)DEMO_g_p_vReadPointer;
        p_stNode->ucTransparency = p_ucRead[0];
        DEMO_g_p_vReadPointer = (ubiU8 *)DEMO_g_p_vReadPointer + 1;
        hSO->fTransparenceLevel = (MTH_tdxReal)p_stNode->ucTransparency;
        if (p_stNode->ucTransparency == DEMO_C_ucOpaque) {
            hSO->lDrawModeMask |= DEMO_C_lDrawMaskNoTransparency;
        } else {
            hSO->lDrawModeMask &= ~DEMO_C_lDrawMaskNoTransparency;
            PLA_fn_vUpdateTransparencyForModules(hSO);
        }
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
tdstState *DEMO_g_a_hIntermStates[32];   /* données+0x24c2d0 */
void *DEMO_g_a_p_vDeferredReads[20];   /* données+0x24c390 */
ubiU32 DEMO_g_bNoTimeSync;   /* données+0x24c3fc */
ubiS32 DEMO_g_lNbDeferredReads;   /* données+0x24c38c */
ubiS32 DEMO_g_lReadMode;   /* données+0x24c384 */
ubiS32 DEMO_g_lTestInputDuringDemo;   /* données+0x24c378 */
struct DEMO_tdstSOList *DEMO_g_p_stSOList;   /* données+0x24c3e0 */
void *DEMO_g_p_vDemoBuffer;   /* données+0x24c3f8 */
void *DEMO_g_p_vReadPointer;   /* données+0x24c3f4 */
char DEMO_g_szDemoFileName[20];   /* données+0x24c350 */
char DEMO_g_szMapToLoad[20];   /* données+0x24c364 */
ubiU32 DEMO_g_ulDemoHeader;   /* données+0x24c3f0 */
ubiU32 DEMO_g_ulFrameCounter;   /* données+0x24c3e8 */
ubiU32 DEMO_g_ulReadPosition;   /* données+0x24c3ec */
ubiU32 DEMO_g_ulStartTime;   /* données+0x24c3e4 */
ubiU16 DEMO_g_uwFirstInitDone;   /* données+0x24c380 */
ubiU16 DEMO_g_uwLoadDemoRequested;   /* données+0x24c37c */
#endif /* R3_NATIVE */
