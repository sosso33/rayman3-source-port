/*
 * misc.c — aides diverses rangées avec l'interprète : chemins de données, gestionnaire d'erreurs Erm (parties sans
 * appel aux boîtes de message), mémoire Mmg, informations de l'application, polices, secteurs, angles,
 * chargement. Globales : src/ai_interp/globals.tsv.
 *
 * EN: misc.c — miscellaneous helpers kept with the interpreter: data paths, Erm error manager (parts without
 * message box calls), Mmg memory, application information, fonts, sectors, angles, loading.
 * Globals: src/ai_interp/globals.tsv.
 */
#include "ai_interp.h"
#include "../geo/geo.h"
#include "../sai/sai.h"
#include "../ipo/ipo.h"

/* ---- Chemins de données (module DPT) ---- | EN: ---- Data paths (DPT module) ---- */

/* Chemins rangés dans un même tampon, à des décalages fixes | EN: Paths stored in one buffer, at fixed offsets */
#define DPT_C_lGameDataPath 0
#define DPT_C_lEngineDLLPath 1024
#define DPT_C_lLevelsDataPath 4096
#define DPT_C_lVignettesDataPath 8192

extern char DPT_g_a_cDataPaths[];

/* 0x9fe50 */
char *fn_szGetGameDataPath(void)
{
    return &DPT_g_a_cDataPaths[DPT_C_lGameDataPath];
}

/* 0x9ff00 */
char *fn_szGetEngineDLLPath(void)
{
    return &DPT_g_a_cDataPaths[DPT_C_lEngineDLLPath];
}

/* 0x9fbc0 */
char *fn_szGetLevelsDataPath(void)
{
    return &DPT_g_a_cDataPaths[DPT_C_lLevelsDataPath];
}

/* 0x9fac0 */
char *fn_szGetVignettesDataPath(void)
{
    return &DPT_g_a_cDataPaths[DPT_C_lVignettesDataPath];
}

/* ---- Gestionnaire d'erreurs (Erm) ---- | EN: ---- Error manager (Erm) ---- */

#define Erm_C_ucNbLastErrors 3

/* Dernière erreur d'un module (8 octets) | EN: Last error of a module (8 bytes) */
typedef struct Erm_tdstLastError {
    ubiU16 uwErrorNumber;                  /* +0x00 */
    ubiU8 ucModuleId;                      /* +0x02 (supposé) | EN: +0x02 (assumed) */
    ubiU8 ucPad03;
    ubiU32 ulChannel;                      /* +0x04 canal (fil d'exécution, supposé)
                                            * EN: +0x04 channel (thread, assumed) */
} Erm_tdstLastError;

extern void *Erm_g_hWndHdl4Request;
extern void (*Erm_g_p_fnCallBackForExit)(void);
extern Erm_tdstLastError Erm_g_a_stLastError[Erm_C_ucNbLastErrors];
extern ubiU8 Erm_g_ucNbModules;

/* 0xa00e0 — fenêtre à laquelle rattacher les messages d'erreur | EN: window to which error messages are attached */
void Erm_fn_vSetWndHdl4Request(void *hWnd)
{
    Erm_g_hWndHdl4Request = hWnd;
}

/* 0xa0790 — fonction appelée avant de quitter sur une erreur | EN: function called before quitting on an error */
void Erm_fn_vSetCallBackForExit(void (*p_fnCallBack)(void))
{
    Erm_g_p_fnCallBackForExit = p_fnCallBack;
}

/* 0xa0720 — inscrit un module auprès du gestionnaire d'erreurs (le premier vide la table des dernières erreurs) ;
 * rend son identifiant
 * EN: registers a module with the error manager (the first one empties the table of last errors); returns its
 * identifier */
ubiU8 Erm_fn_ucInitErrMsg(void)
{
    ubiU8 ucModuleId;

    if (Erm_g_ucNbModules == 0) {
        Erm_g_a_stLastError[0].uwErrorNumber = 0;
        Erm_g_a_stLastError[0].ulChannel = 0;
        Erm_g_a_stLastError[1].uwErrorNumber = 0;
        Erm_g_a_stLastError[1].ulChannel = 0;
        Erm_g_a_stLastError[2].uwErrorNumber = 0;
        Erm_g_a_stLastError[2].ulChannel = 0;
    }
    ucModuleId = Erm_g_ucNbModules;
    Erm_g_ucNbModules = (ubiU8)(ucModuleId + 1);
    return ucModuleId;
}

/* ---- Mémoire (Mmg) ---- | EN: ---- Memory (Mmg) ---- */

/* Bloc mémoire d'un module (16 octets) | EN: Memory block of a module (16 bytes) */
typedef struct Mmg_tdstBlockInfo {
    char *p_cBeginBlock;                   /* +0x00 (0xffffffff : bloc absent) | EN: +0x00 (0xffffffff: absent block) */
    char *p_cEndBlock;                     /* +0x04 */
    char *p_cFirstFree;                    /* +0x08 (vue de tdstBlockInfoPriv, src/mmg/mmg.h : même taille en natif)
                                            * EN: +0x08 (view of tdstBlockInfoPriv, src/mmg/mmg.h: same size in
                                            * native) */
    char *p_cMaxMem;                       /* +0x0c */
} Mmg_tdstBlockInfo;
R3_CHECK_OFFSET(Mmg_tdstBlockInfo, p_cMaxMem, 0x0c);

/* Mode d'allocation (8 octets) | EN: Allocation mode (8 bytes) */
typedef struct Mmg_tdstModeInfo {
    ubiU8 ucUnknown00;
    ubiU8 ucBlockId;                       /* +0x01 bloc statique, 255 : allocation dynamique (supposé)
                                            * EN: +0x01 static block, 255: dynamic allocation (assumed) */
    ubiU8 aPad02[2];
    void *p_stBlock;                       /* +0x04 (vue de Mmg_tdstCurrentMode, src/mmg/mmg.h)
                                            * EN: +0x04 (view of Mmg_tdstCurrentMode, src/mmg/mmg.h) */
} Mmg_tdstModeInfo;
R3_CHECK_OFFSET(Mmg_tdstModeInfo, p_stBlock, 0x04);

#define Mmg_C_uwNoBlock 0xffff
#define Mmg_C_ucDynamicBlock 255
#define Mmg_M_uwBlockId(ucModule, ucBlock) ((ubiU16)(((ucModule) << 8) | (ucBlock)))

extern ubiU8 Mmg_g_bAllocationErrorEnabled;
extern Mmg_tdstBlockInfo *MMG_g_a_p_stBlockInfoPriv[];
extern ubiU8 Mmg_g_a_ucNbBlocksOfModule[];
extern Mmg_tdstModeInfo *Mmg_g_p_stCurrentModeInfo;
extern ubiU8 Mmg_g_ucLastModule;
extern ubiU8 Mmg_g_ucLastBlock;

void *fn_p_vStaAlloc(ubiU32 ulSize, ubiU8 ucMode);
void *fn_p_vDynAlloc(ubiU32 ulSize, ubiU8 ucMode);
void *fn_p_vStaRealloc(void *p_vBlock, ubiU32 ulSize, ubiU8 ucMode);
void *fn_p_vDynRealloc(void *p_vBlock, ubiU32 ulSize, ubiU8 ucMode);

/* 0x15b8d0 */
void Mmg_fn_vEnableAllocationError(void)
{
    Mmg_g_bAllocationErrorEnabled = 1;
}

/* 0x15b920 */
void Mmg_fn_vDisableAllocationError(void)
{
    Mmg_g_bAllocationErrorEnabled = 0;
}

/* 0x15bd60 — début du bloc d'identifiant uwBlockId (module × 256 + bloc)
 * EN: start of the block with identifier uwBlockId (module × 256 + block) */
char *Mmg_fn_p_vGiveTheBeginingAddress(ubiU16 uwBlockId)
{
    return MMG_g_a_p_stBlockInfoPriv[(uwBlockId >> 8) & 0xff][uwBlockId & 0xff].p_cBeginBlock;
}

/* Le bloc existe-t-il et contient-il p_vAddress ? | EN: Does the block exist and contain p_vAddress? */
static ubiU8 fn_bBlockContains(Mmg_tdstBlockInfo *p_stBlock, void *p_vAddress)
{
    char *p_cBegin = p_stBlock->p_cBeginBlock;

    return p_cBegin != (char *)0xffffffff && !((char *)p_vAddress < p_cBegin)
           && !((char *)p_vAddress > p_stBlock->p_cEndBlock);
}

/* 0x15bdb0 — bloc qui contient l'adresse (essaie d'abord le dernier trouvé) : identifiant et début du bloc ;
 * Mmg_C_uwNoBlock si aucun
 * EN: block that contains the address (tries the last one found first): identifier and start of the block;
 * Mmg_C_uwNoBlock if none */
void Mmg_fn_vWhereIs(void *p_vAddress, ubiU16 *p_uwBlockId, void **p_p_vBegin)
{
    ubiU8 ucModule = Mmg_g_ucLastModule;
    Mmg_tdstBlockInfo *p_stBlocks = MMG_g_a_p_stBlockInfoPriv[ucModule];
    ubiU8 ucNbModules, i, j;

    if (p_stBlocks != NULL) {
        ubiU8 ucBlock = Mmg_g_ucLastBlock;
        if (ucBlock < Mmg_g_a_ucNbBlocksOfModule[ucModule]) {
            Mmg_tdstBlockInfo *p_stBlock = &p_stBlocks[ucBlock];
            if (fn_bBlockContains(p_stBlock, p_vAddress)) {
                *p_uwBlockId = Mmg_M_uwBlockId(ucModule, ucBlock);
                *p_p_vBegin = p_stBlock->p_cBeginBlock;
                return;
            }
        }
    }

    *p_uwBlockId = Mmg_C_uwNoBlock;
    ucNbModules = Erm_g_ucNbModules;
    for (i = 0; i < ucNbModules && *p_uwBlockId == Mmg_C_uwNoBlock; i++) {
        Mmg_tdstBlockInfo *p_stBlock = MMG_g_a_p_stBlockInfoPriv[i];
        if (p_stBlock == NULL)
            continue;
        for (j = 0; j < Mmg_g_a_ucNbBlocksOfModule[i] && *p_uwBlockId == Mmg_C_uwNoBlock; j++, p_stBlock++) {
            if (p_stBlock != NULL && fn_bBlockContains(p_stBlock, p_vAddress)) {
                *p_uwBlockId = Mmg_M_uwBlockId(i, j);
                *p_p_vBegin = p_stBlock->p_cBeginBlock;
                Mmg_g_ucLastModule = i;
                Mmg_g_ucLastBlock = j;
            }
        }
    }
}

/* 0x15c050 — allocation selon le mode : dans un bloc statique ou dynamique
 * EN: allocation according to the mode: in a static or dynamic block */
void *fn_p_vGenAlloc(ubiU32 ulSize, ubiU8 ucMode)
{
    if (Mmg_g_p_stCurrentModeInfo[ucMode].ucBlockId != Mmg_C_ucDynamicBlock)
        return fn_p_vStaAlloc(ulSize, ucMode);
    return fn_p_vDynAlloc(ulSize, ucMode);
}

/* 0x15bf30 */
void *fn_p_vGenRealloc(void *p_vBlock, ubiU32 ulSize, ubiU8 ucMode)
{
    if (Mmg_g_p_stCurrentModeInfo[ucMode].ucBlockId != Mmg_C_ucDynamicBlock)
        return fn_p_vStaRealloc(p_vBlock, ulSize, ucMode);
    return fn_p_vDynRealloc(p_vBlock, ulSize, ucMode);
}

/* ---- Application (module EngMain) ---- | EN: ---- Application (EngMain module) ---- */

/* Informations de l'application (vue partielle). Natif : la structure complète de src/main/main.h (la vue,
 * aux décalages 32 bits figés, placerait mal les pointeurs, et la globale définie ici serait trop petite)
 * EN: Application information (partial view). Native: the complete structure of src/main/main.h (the view, with
 * frozen 32-bit offsets, would misplace the pointers, and the global defined here would be too small) */
#ifdef R3_NATIVE
#include "../main/main.h"
#else
typedef struct EngMain_tdstMainInfo {
    ubiU8 aUnknown000[0x1c];
    void *hDrawSemaphore;                  /* +0x01c */
    ubiU8 aUnknown020[0x420 - 0x20];
    void *hApplicationInstance;            /* +0x420 */
    void *hApplicationWindow;              /* +0x424 */
    void *hMainThread;                     /* +0x428 */
    ubiU8 aUnknown42c[0x434 - 0x42c];
    ubiS16 wGLDDevice;                     /* +0x434 */
    ubiU8 aUnknown436[0x440 - 0x436];
    char szCommandLine[1];                 /* +0x440 */
} EngMain_tdstMainInfo;
R3_CHECK_OFFSET(EngMain_tdstMainInfo, wGLDDevice, 0x434);
R3_CHECK_OFFSET(EngMain_tdstMainInfo, szCommandLine, 0x440);
#endif

/* Paramètres passés au son | EN: Parameters passed to the sound */
typedef struct AI_tdstSoundInitStruct {
    void *hInstance;                       /* +0x00 */
    void *hWnd;                            /* +0x04 */
    ubiU32 ulUnknown08;                    /* +0x08 */
} AI_tdstSoundInitStruct;

extern EngMain_tdstMainInfo EngMain_g_stMainInfo;

/* 0x17af00 — périphérique d'affichage (un seul : l'argument est ignoré)
 * EN: display device (only one: the argument is ignored) */
ubiS32 fn_hGetGLDDevice(ubiU32 ulDevice)
{
    return EngMain_g_stMainInfo.wGLDDevice;
}

/* 0x17b040 */
void *fn_hGetDrawSemaphore(void)
{
    return EngMain_g_stMainInfo.hDrawSemaphore;
}

/* 0x17afc0 */
void *fn_hGetApplicationWindow(void)
{
    return EngMain_g_stMainInfo.hApplicationWindow;
}

/* 0x17acf0 */
void *fn_hGetBaseFrameWnd(void)
{
    return fn_hGetApplicationWindow();
}

/* 0x17ae80 */
char *fn_szGetExeCommandLine(void)
{
    return EngMain_g_stMainInfo.szCommandLine;
}

/* 0x17aec0 */
void *fn_hGetMainThreadHandle(void)
{
    return EngMain_g_stMainInfo.hMainThread;
}

/* 0x17b000 */
void *fn_hGetApplicationInstance(void)
{
    return EngMain_g_stMainInfo.hApplicationInstance;
}

/* 0x17b080 */
void fn_vInitSoundStruct(void *p_vSoundStruct)
{
    AI_tdstSoundInitStruct *p_stSound = p_vSoundStruct;

    p_stSound->hInstance = EngMain_g_stMainInfo.hApplicationInstance;
    p_stSound->hWnd = EngMain_g_stMainInfo.hApplicationWindow;
    p_stSound->ulUnknown08 = 0;
}

/* ---- Moteur : mode et langue ---- | EN: ---- Engine: mode and language ---- */

/* Modes du moteur (eEngineMode, octet +0 de la structure moteur)
 * EN: Engine modes (eEngineMode, byte +0 of the engine structure) */
#define AI_C_ucEngineModeStopProgram 2
#define AI_C_ucEngineModeChangeLevel 5
#define AI_C_ucEngineModeEndLevel 6
#define AI_C_ucEngineModeDeadLoop 7
#define AI_C_ucEngineModeEndDeadLoop 8


extern ubiU8 GAM_g_ucModuleId;

void fn_vDesInitLevelLoop(void);
void PLD_fn_vUnLoadFix(void);
void fn_vLastDesinitEngine(void);
char *fn_p_szGetNextLevelName(void);
void fn_vSetLevelName(char *szName);
void fn_vChangeEngineMode(ubiU8 eMode);
void fn_vDesInitDeadLoop(void);
void Erm_fn_ClearLastError(ubiU32 ulChannel);

/* 0x15ec80 — désinitialisation adaptée au mode du moteur (fin du programme, fin du niveau, fin de la mort)
 * EN: deinitialization suited to the engine mode (end of program, end of level, end of death) */
void fn_vChooseTheGoodDesInit(void)
{
    switch (GAM_g_stEngineStructure.eEngineMode) {
    case AI_C_ucEngineModeStopProgram:
        fn_vDesInitLevelLoop();
        PLD_fn_vUnLoadFix();
        fn_vLastDesinitEngine();
        break;
    case AI_C_ucEngineModeEndLevel:
        fn_vDesInitLevelLoop();
        fn_vSetLevelName(fn_p_szGetNextLevelName());
        fn_vChangeEngineMode(AI_C_ucEngineModeChangeLevel);
        break;
    case AI_C_ucEngineModeEndDeadLoop:
        fn_vDesInitDeadLoop();
        fn_vChangeEngineMode(AI_C_ucEngineModeDeadLoop);
        break;
    default:
        Erm_fn_ClearLastError(0);
        Erm_fn_v_UpdateLastError(48, GAM_g_ucModuleId, 0, 18, -1, 255, 255, NULL);
        break;
    }
}

/* 0x15efe0 */
ubiU32 fn_dwGetCurrentLanguage(void)
{
    return GAM_g_stEngineStructure.ucCurrentLanguage;
}

/* 0x15f020 — fin d'une étape (programme, niveau ou mort) ? | EN: end of a stage (program, level or death)? */
ubiU8 fn_bEndOfOneStep(void)
{
    ubiU8 eMode = GAM_g_stEngineStructure.eEngineMode;

    return eMode == AI_C_ucEngineModeStopProgram || eMode == AI_C_ucEngineModeEndLevel
           || eMode == AI_C_ucEngineModeEndDeadLoop;
}

/* 0x15f080 */
ubiU8 fn_bEndOfGame(void)
{
    return GAM_g_stEngineStructure.eEngineMode == AI_C_ucEngineModeStopProgram;
}

/* ---- Divers ---- | EN: ---- Miscellaneous ---- */

/* Table de sauvegarde SAI : src/sai/sai.h | EN: SAI save table: src/sai/sai.h */

/* 0x165450 — élément de la table SAI pour cette donnée et ce type
 * EN: element of the SAI table for this data and this type */
SAI_tdstListEntry *fn_hSearchAnElementInList(SAI_tdstInternalStructure *p_stTable, void *p_vData, ubiU16 uwType)
{
    SAI_tdstListEntry *hElement;

    for (hElement = p_stTable->p_stFirst; hElement != NULL; hElement = hElement->p_stNext)
        if (hElement->p_vData == p_vData && (hElement->uwFlags & 0x3ff) == uwType)
            return hElement;
    return NULL;
}

/* 0x1698f0 — toujours 0 (sur cette version) | EN: always 0 (on this version) */
ubiU32 fn_ulTimerEventTickPerSecond(ubiS16 wTimer)
{
    return 0;
}

extern ubiU8 TXT_g_ucFontLoaded;
extern ubiU8 TXT_g_ucFontState;
void TXT_ChangeDefaultColor(MTH_tdxReal xR, MTH_tdxReal xG, MTH_tdxReal xB);
void TXT_vInit(void);

/* 0x16f4d0 */
void fn_vInitFont(void)
{
    TXT_g_ucFontLoaded = 0;
    TXT_g_ucFontState = 0;
    TXT_ChangeDefaultColor(1.0f, 1.0f, 1.0f);
    TXT_vInit();
}

/* Objet physique instancié : src/ipo/ipo.h | EN: Instantiated physical object: src/ipo/ipo.h */

/* 0x176860 0x186760 0x1a6ed0 */
void *fn_hGetPortalCamera(IPO_tdstInstanciatedPhysicalObject *hIPO)
{
    return hIPO->hPortalCamera;
}

/* Secteur (vue partielle) | EN: Sector (partial view) */
#ifdef R3_NATIVE
#include "../sect/sect.h"
#endif
typedef struct AI_tdstSectorView {
#ifndef R3_NATIVE
    ubiU8 aUnknown00[0x78];
#else
    /* natif : jusqu'à SECT_tdstSector.xZFar, au décalage natif (les ancres de listes qui précèdent contiennent des
     * pointeurs de 8 octets ; à +0x78 on lisait la moitié basse d'un pointeur de stActivityInteractions)
     * EN: native: up to SECT_tdstSector.xZFar, at the native offset (the list anchors that precede contain 8-byte
     * pointers; at +0x78 we read the low half of a pointer of stActivityInteractions) */
    ubiU8 aUnknown00[__builtin_offsetof(SECT_tdstSector, xZFar)];
#endif
    MTH_tdxReal xZFar;                     /* +0x78 */
    ubiU8 aUnknown7c;
    char cCameraType;                      /* +0x7d */
} AI_tdstSectorView;
R3_CHECK_OFFSET(AI_tdstSectorView, cCameraType, 0x7d);
#ifdef R3_NATIVE
_Static_assert(__builtin_offsetof(AI_tdstSectorView, xZFar) == __builtin_offsetof(SECT_tdstSector, xZFar)
               && __builtin_offsetof(AI_tdstSectorView, cCameraType) == __builtin_offsetof(SECT_tdstSector, cCameraType),
               "AI_tdstSectorView : décalages natifs de SECT_tdstSector");
#endif

/* 0x178dc0 */
MTH_tdxReal fn_xGetSectorZFar(HIE_tdstSuperObject *hSector)
{
    return ((AI_tdstSectorView *)hSector->hLinkedObject)->xZFar;
}

/* 0x1791c0 */
char fn_cGetSectorCameraType(HIE_tdstSuperObject *hSector)
{
    return ((AI_tdstSectorView *)hSector->hLinkedObject)->cCameraType;
}

#define AI_C_xPi 3.1415927410125732f
#define AI_C_x2Pi 6.2831854820251465f

/* 0x73920 — xValue ramené dans [xOrigin, xOrigin + xModulo[ par pas de xModulo (boucle sans fin sur un NaN)
 * EN: xValue brought into [xOrigin, xOrigin + xModulo[ by steps of xModulo (endless loop on a NaN) */
MTH_tdxReal fn_xRealModuloAround(MTH_tdxReal xOrigin, MTH_tdxReal xModulo, MTH_tdxReal xValue)
{
    MTH_tdxReal xOffset = xValue - xOrigin;

    while (xOffset < 0.0f)
        xOffset += xModulo;
    while (!(xOffset < xModulo))
        xOffset -= xModulo;
    return xOffset + xOrigin;
}

/* 0x73a20 — écart d'angle de xFrom à xTo ramené dans [-π, π] (une seule correction de 2π)
 * EN: angle difference from xFrom to xTo brought into [-π, π] (a single 2π correction) */
MTH_tdxReal fn_xComputeBestEcartDirectionAngle(MTH_tdxReal xFrom, MTH_tdxReal xTo)
{
    MTH_tdxReal xDelta = xTo - xFrom;

    if (xDelta > 0.0f) {
        if (!(xDelta > AI_C_xPi))
            return xDelta;
        return xDelta - AI_C_x2Pi;
    }
    if (!(xDelta < -AI_C_xPi))
        return xDelta;
    return xDelta + AI_C_x2Pi;
}

/* 0x73f40 — centre du volume de collision dans le repère global (à défaut : position du perso)
 * EN: center of the collision volume in the global frame (failing that: position of the character) */
void fn_vGetCenterOfBoundingVolume(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stCenter)
{
    MAT_tdstTransformation *p_stGlobal = hSO->hGlobalMatrix;

    if (hSO->hCollideBoundingVolume != NULL) {
        MAT_fn_vApplyOnVertex(p_stCenter, p_stGlobal, hSO->hCollideBoundingVolume);
        return;
    }
    p_stGlobal = hSO->hGlobalMatrix;
    R3_CopyWord(&p_stCenter->xX, &p_stGlobal->stTransformMatrix.stCol_3.xX);
    R3_CopyWord(&p_stCenter->xY, &p_stGlobal->stTransformMatrix.stCol_3.xY);
    R3_CopyWord(&p_stCenter->xZ, &p_stGlobal->stTransformMatrix.stCol_3.xZ);
}

/* ---- Chargement ---- | EN: ---- Loading ---- */

/* Gestionnaire de chargement (64 octets) | EN: Load manager (64 bytes) */
typedef struct tdstLoaderHandler {
    ubiU32 ulUnknown00;
    void (*p_fnCrash)(void);               /* +0x04 appelé en cas d'erreur fatale (supposé)
                                            * EN: +0x04 called in case of fatal error (assumed) */
    ubiU32 a_ulUnknown08[4];
    char *(*p_fnStrChr)(char *, int);      /* +0x18 */
    ubiU32 a_ulUnknown1c[9];
} tdstLoaderHandler;
R3_CHECK_OFFSET(tdstLoaderHandler, p_fnStrChr, 0x18);

void fn_vCrashTheGame(void);
char *mac_strchr(char *szString, int cChar);

/* 0x71420 */
void fn_vInitLoaderHandler(tdstLoaderHandler *p_stHandler)
{
    int i;

    p_stHandler->p_fnStrChr = mac_strchr;
    p_stHandler->ulUnknown00 = 0;
    for (i = 0; i < 4; i++)
        p_stHandler->a_ulUnknown08[i] = 0;
    for (i = 0; i < 9; i++)
        p_stHandler->a_ulUnknown1c[i] = 0;
    p_stHandler->p_fnCrash = fn_vCrashTheGame;
}

/* ---- Textures ---- */

void GLI_vGetVisualSetLOD(void *p_stVisualSet, ubiS32 lLod, MTH_tdxReal *p_xThreshold,
                          GEO_tdstGeometricObject **p_p_stObject);
void fn_RemoveTextureFromMaterial(void *hMaterial);

/* Élément d'un objet géométrique : son matériau est en tête (supposé)
 * EN: Element of a geometric object: its material is at the head (assumed) */
typedef struct AI_tdstElementHead {
    void *hMaterial;                       /* +0x00 */
} AI_tdstElementHead;

/* 0x176d10 — libère les textures des matériaux de l'objet affiché par le perso (premier niveau de détail)
 * EN: frees the textures of the materials of the object displayed by the character (first level of detail) */
void fn_vSetUnusedTextures(tdstEngineObject *p_stEngineObject)
{
    /* table d'objets courante (+0x10 des données 3D) → ses entrées (+4) → objet physique de la première
     * entrée (+4) → jeu de visuels (+0) (supposé)
     * EN: current object table (+0x10 of the 3D data) → its entries (+4) → physical object of the first entry (+4)
     * → visual set (+0) (assumed) */
    tdstObjectsTablesList *hObjectsTable = p_stEngineObject->h_3dData->h_CurrentObjectsTable;
    tdstObjectsTableElement *d_stEntries = hObjectsTable->d_stObjectsTable;
    void *p_vEntry = d_stEntries[0].h_Target;
    GEO_tdstGeometricObject *p_stObject;
    MTH_tdxReal xThreshold;
    ubiU32 i;

    if (p_vEntry == NULL)
        return;
    GLI_vGetVisualSetLOD(*(void **)p_vEntry, 0, &xThreshold, &p_stObject);
    for (i = 0; i < (ubiU32)(ubiS32)p_stObject->xNbElements; i++)
        fn_RemoveTextureFromMaterial(((AI_tdstElementHead *)p_stObject->d_stListOfElements[i])->hMaterial);
}

/* ---- Fichiers concaténés ---- | EN: ---- Concatenated files ---- */

/* Entrée de la table des fichiers d'un fichier concaténé (24 octets ; le nom est en tête, supposé)
 * EN: Entry of the file table of a concatenated file (24 bytes; the name is at the head, assumed) */
typedef struct FIL_tdstConcatEntry {
    char *szName;                          /* +0x00 */
    ubiU8 aUnknown04[20];
} FIL_tdstConcatEntry;

/* Fichier concaténé (vue partielle) | EN: Concatenated file (partial view) */
typedef struct FIL_tdstConcatFile {
#ifndef R3_NATIVE
    ubiU32 ulUnknown00;
#else
    void *p_vUnknown00;                    /* +0x00 FILE* (FIL_tdstConcatFile_.p_stFile, src/fil/fil.h) */
#endif
    ubiU32 ulNbPaths;                      /* +0x04 */
    ubiU32 ulNbEntries;                    /* +0x08 */
    ubiU32 ulUnknown0c;
    char **d_szPaths;                      /* +0x10 */
    FIL_tdstConcatEntry *d_stEntries;      /* +0x14 */
} FIL_tdstConcatFile;

/* 0xa20a0 — libère un fichier concaténé, ses tables et leurs chaînes
 * EN: frees a concatenated file, its tables and their strings */
void fn_vDestroyConcatFileHandle(FIL_tdstConcatFile *p_stFile)
{
    ubiU32 i;

    if (p_stFile->d_szPaths != NULL) {
        for (i = 0; i < p_stFile->ulNbPaths; i++)
            HMU_fn_vFree((void **)&p_stFile->d_szPaths[i], 1);
        HMU_fn_vFree((void **)&p_stFile->d_szPaths, 1);
    }
    if (p_stFile->d_stEntries != NULL) {
        for (i = 0; i < p_stFile->ulNbEntries; i++)
            HMU_fn_vFree((void **)&p_stFile->d_stEntries[i].szName, 1);
        HMU_fn_vFree((void **)&p_stFile->d_stEntries, 1);
    }
    HMU_fn_vFree((void **)&p_stFile, 1);
}

/* ---- Boucle principale ---- | EN: ---- Main loop ---- */

#define GLD_C_eSynchroDefault 255           /* (supposé) */

ubiU8 GLD_bClearDevice(ubiS16 wDevice);
ubiU8 GLD_bFlipDeviceWithSynchro(ubiS16 wDevice, ubiU32 eSynchro);
void GAMITF_fn_vClipCursorInWindowIfNeeded(void);

/* 0x17a8f0 — après la création de la fenêtre : deux images vides affichées, curseur retenu dans la fenêtre
 * EN: after the window is created: two empty frames displayed, cursor kept inside the window */
void fn_v_EngMain_GlobalInitAfterCreateFrame(void)
{
    GLD_bClearDevice(EngMain_g_stMainInfo.wGLDDevice);
    GLD_bFlipDeviceWithSynchro(EngMain_g_stMainInfo.wGLDDevice, GLD_C_eSynchroDefault);
    GLD_bClearDevice(EngMain_g_stMainInfo.wGLDDevice);
    GLD_bFlipDeviceWithSynchro(EngMain_g_stMainInfo.wGLDDevice, GLD_C_eSynchroDefault);
    GAMITF_fn_vClipCursorInWindowIfNeeded();
}

/* ---- Arêtes de collision ---- | EN: ---- Collision edges ---- */

#define COL_C_xEdgeEpsilon 0.001f

void COL_fn_vGetCollidedEgde(int lIndex, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, int *p_lInfo);

/* |xA − xB| < ε, valeur absolue par le bit de signe | EN: |xA − xB| < ε, absolute value through the sign bit */
static ubiU8 fn_bNearReal(MTH_tdxReal xA, MTH_tdxReal xB)
{
    return R3_BitsFloat(R3_FloatBits(xA - xB) & 0x7fffffffu) < COL_C_xEdgeEpsilon;
}

/* Les deux points sont-ils confondus (à ε près, composante par composante) ?
 * EN: Do the two points coincide (within ε, component by component)? */
static ubiU8 fn_bNearPoints(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB)
{
    return fn_bNearReal(p_stA->xX, p_stB->xX) && fn_bNearReal(p_stA->xY, p_stB->xY)
           && fn_bNearReal(p_stA->xZ, p_stB->xZ);
}

/* 0x15a990 — les arêtes de collision lIndex1 et lIndex2 ont-elles une extrémité commune ?
 * EN: do collision edges lIndex1 and lIndex2 have a common end? */
ubiU8 fn_bIsOneEdgeInCommon(int lIndex1, int lIndex2)
{
    MTH3D_tdstVector stA1, stB1, stA2, stB2;
    int lInfo;

    COL_fn_vGetCollidedEgde(lIndex1, &stA1, &stB1, &lInfo);
    COL_fn_vGetCollidedEgde(lIndex2, &stA2, &stB2, &lInfo);
    return fn_bNearPoints(&stA1, &stA2) || fn_bNearPoints(&stA1, &stB2) || fn_bNearPoints(&stB1, &stA2)
           || fn_bNearPoints(&stB1, &stB2);
}

/* 0x15ac10 — l'arête de collision lIndex est-elle [p_stA, p_stB] (dans un sens ou dans l'autre) ?
 * EN: is collision edge lIndex [p_stA, p_stB] (in one direction or the other)? */
ubiU8 fn_bIsTheSameCollidedEdge(int lIndex, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, int *p_lInfo)
{
    MTH3D_tdstVector stEdgeA, stEdgeB;

    COL_fn_vGetCollidedEgde(lIndex, &stEdgeA, &stEdgeB, p_lInfo);
    return (fn_bNearPoints(p_stA, &stEdgeA) && fn_bNearPoints(p_stB, &stEdgeB))
           || (fn_bNearPoints(p_stB, &stEdgeA) && fn_bNearPoints(p_stA, &stEdgeB));
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
char DPT_g_a_cDataPaths[14336];   /* données+0x1861d8 */
EngMain_tdstMainInfo EngMain_g_stMainInfo;   /* données+0x20a9b8 */
Erm_tdstLastError Erm_g_a_stLastError[Erm_C_ucNbLastErrors];   /* données+0x275038 */
void *Erm_g_hWndHdl4Request;   /* données+0x189a70 */
void (*Erm_g_p_fnCallBackForExit)(void);   /* données+0x189a8c */
ubiU8 Erm_g_ucNbModules;   /* données+0x278d4c */
ubiU8 Mmg_g_a_ucNbBlocksOfModule[256];   /* données+0x274b3c */
ubiU8 Mmg_g_bAllocationErrorEnabled = 0x1u;   /* données+0x10e9d */
Mmg_tdstModeInfo *Mmg_g_p_stCurrentModeInfo;   /* données+0x274b38 */
ubiU8 Mmg_g_ucLastBlock;   /* données+0x44d1 */
ubiU8 Mmg_g_ucLastModule;   /* données+0x44d2 */
ubiU8 TXT_g_ucFontLoaded;   /* données+0x206bb8 */
ubiU8 TXT_g_ucFontState;   /* données+0x1fb0c0 */
#endif /* R3_NATIVE */
