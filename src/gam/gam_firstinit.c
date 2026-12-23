/*
 * gam_firstinit.c — module GAM (vague 7) : première initialisation du moteur (fn_vFirstInitEngine).
 * Globales : src/gam/globals.tsv.
 * EN: gam_firstinit.c — GAM module (wave 7): first initialization of the engine (fn_vFirstInitEngine).
 * Globals: src/gam/globals.tsv.
 */
#include "gam.h"
#include "../platform/r3_port.h"
#include "../mat/mat.h"

#define GAM_C_lNbBlockChecks 6                /* mots attendus 1 à 6 après la table des blocs (contrôle)
                                               * EN: expected words 1 to 6 after the block table (check) */
#define GAM_C_uwErmBadBlockTable 21           /* (supposé) */
#define GAM_C_uwErmCallerEngine 48
#define GAM_C_ucShowRegistration 1            /* GAM_g_stRegistration.ucShowBanner */
#define GAM_C_ucRegistrationXorKey 0xE1       /* chiffrement des textes de l'enregistrement
                                               * EN: encryption of the registration texts */
#define GAM_C_lRegistrationTextSize 64
#define GAM_C_ulBannerColor 255               /* rouge (COLORREF) | EN: red (COLORREF) */
#define GAM_C_ulDrawTextCenter 1              /* DT_CENTER */
#define GAM_C_lVideoParam 16384               /* paramètre de VID_fn_vPlayVideoDirect (supposé)
                                               * EN: parameter of VID_fn_vPlayVideoDirect (assumed) */
#define GAM_C_lNbAnimStacks 13
#define GAM_C_ulFontMaterialType 0x4DDC47F6u  /* type du matériau des polices (bits GLI)
                                               * EN: type of the font material (GLI bits) */
#define GAM_C_ulFadeOutFrames 4

/* Enregistrement de la copie (utilisateur, société, date ; textes chiffrés), affiché en surimpression
 * EN: Registration of the copy (user, company, date; encrypted texts), displayed as an overlay */
typedef struct GAM_tdstRegistration {
    ubiU8 aUnknown00[7];
    ubiU8 ucShowBanner;                       /* +0x07 1 : texte affiché au démarrage
                                               * EN: +0x07 1: text displayed at startup */
    ubiU8 a_ucUserName[GAM_C_lRegistrationTextSize]; /* +0x08 */
    ubiU8 a_ucCompany[GAM_C_lRegistrationTextSize];  /* +0x48 */
    ubiU8 a_ucDate[GAM_C_lRegistrationTextSize];     /* +0x88 */
} GAM_tdstRegistration;


extern tdstEngineStructure GAM_g_stEngineStructure;
extern R3_SYSTEMTIME GAM_g_stStartTime;          /* suivie de GAM_g_stLocalTime | EN: followed by GAM_g_stLocalTime */
extern ubiU32 GAM_g_ulNbLevelsLoaded;
extern GAM_tdstRegistration GAM_g_stRegistration;
extern ubiU32 GAM_g_a_ulBlockTableCheck[GAM_C_lNbBlockChecks];
extern ubiU8 COL_g_bNoCollisionForCameras;
extern ubiS8 GAM_g_cMapNumberToShow;
extern ubiU8 GAM_g_bFirstLevelFromCommandLine;
extern void *TXT_g_p_stFontMaterial;
extern ubiU8 GAM_g_ucModuleId;

void GAMITF_fn_vAskToClipCursorInWindow(void);
void GAMITF_fn_vClipCursorInWindowIfNeeded(void);
void fn_vBbInit(void);
void fn_vInitDefaultValuesForSoundVolumes(void);
void GLI_fn_vInitDynamicShadows(void);
void fn_vInitEngineStruct(void);
void MTH_fn_vInit(void);
void fn_vFirstInitEngineClock(void);
void Erm_fn_ClearLastError(ubiU32 ulChannel);
void Erm_fn_v_UpdateLastError(ubiU16 uwErrType, ubiU8 ucModuleId, ubiU32 ulErrNumber, ubiU16 uwMessage,
                              ubiS32 lDebugInfo, ubiU8 ucChannel, ubiU8 ucMessageType, char *p_szText);
void fn_vInitFrameLenght(void);
void GAM_fn_vCreateGameDeviceAndViewPorts(void);
void VIG_fn_vInitDeviceVignette(ubiS16 hDevice, ubiS16 hViewport, void *p_vParam);
void VIG_fn_vInitVignette(void);
void FON_fn_vInitFonts(void);
void DEMO_fn_vAllocateMemory(void);
void VID_fn_vPlayVideoDirect(char *szName, ubiU8 ucParam1, ubiU8 ucParam2, ubiU8 ucParam3, ubiS32 lParam4,
                             ubiS32 bParam5);
void fn_vResetAllAnimStacks(void);
void fn_vSetDataPathsInBinaryMode(void);
void VIG_fn_vFreeVignette(void);
void VIG_fn_vLoadVignetteInStructure(char *szName);
void VIG_fn_vDisplayVignette(ubiU8 bValue);
void *fn_hGetBaseFrameWnd(void);
void *fn_hGetApplicationInstance(void);
ubiS32 GLI_fn_lDisplayModeWidth(void);
ubiS32 GLI_fn_lDisplayModeHeight(void);
void fn_vSetStackSize(ubiU32 ulBank, ubiU16 uwSlot, ubiU32 ulSize);
void fn_v_InitInterpol(void);
char *fn_szGetEngineDLLPath(void);
void SND_fn_vSetSoftDirectory(const char *szPath);
void fn_vInitSoundStruct(void *p_stInit);
ubiS32 SND_fn_iInitSound(const void *p_stInit);
void SND_fn_vSetDopplerFactorSound(ubiS32 lFactor);
ubiU8 SND_fn_bInitDataLoadSnd(const char *szName);
char *fn_szGetExeCommandLine(void);
void fn_vSetFirstLevelName(char *szName);
ubiU8 GAM_fn_bInitSoundTypes(void);
void fn_vInitMicrosFunction(void);
void GAM_fn_vCreateListOfLevel(void);
void fn_vFirstInitObjectTypeStructure(void);
void PLD_fn_vLoadFix(void);
void IPT_fn_vInitDevices(void *hInstance, void *hWnd, ubiS16 wParam);
void GLI_vComputeTexturesInChannel(ubiU8 ucChannel);
void PLA_fn_vCreateAndInitHeaps(void);
void fn_vFirstTimeInitCollisionGeometricObject(void);
void MAT_fn_vSetIdentity(MAT_tdstTransformation *p_stT);
void fn_vInitWaterStreakEffect(void);
void HIE_fn_vCreateMatrixStack(void);
void fn_vInitInGameMenu2D(void);
void fn_vInitTextForLocalization(void);
void GEO_fn_vInitBoundingVolumeMaterial(void);
void TFMT_vSetDefaultValuesCharacter(MTH_tdxReal xA, MTH_tdxReal xB, MTH_tdxReal xC);
void PLA_fn_vFirstInit(void);
void GLI_xCreateMaterial(void **p_hMaterial);
void GLI_xSetMaterialType(void *p_stMaterial, ubiU32 ulType);
void GLI_fn_vDoCompleteFadeOut(ubiU32 ulFrames);

#define M_stEngine GAM_g_stEngineStructure

/* Tailles des piles d'animation (fn_vSetStackSize, banque 0)
 * EN: Sizes of the animation stacks (fn_vSetStackSize, bank 0) */
static const ubiU32 GAM_c_a_ulAnimStackSizes[GAM_C_lNbAnimStacks] = {
    1500, 65534, 60000, 5000, 40000, 30000, 30000, 52000, 230000, 70000, 10000, 30000, 3000,
};

/* Recopie szText en p_cDst (sans le zéro final) ; rend la fin
 * EN: Copies szText into p_cDst (without the final zero); returns the end */
static char *GAM_fn_p_cAppendText(char *p_cDst, const char *szText)
{
    while (*szText != 0)
        *p_cDst++ = *szText++;
    return p_cDst;
}

/* Déchiffre un texte de l'enregistrement en p_cDst (64 caractères au plus) ; rend la position du zéro final
 * (écrit), ou la fin s'il n'y en a pas
 * EN: Decrypts a registration text into p_cDst (64 characters at most); returns the position of the final zero
 * (written), or the end if there is none */
static char *GAM_fn_p_cAppendDecoded(char *p_cDst, const ubiU8 *p_ucSrc)
{
    ubiS32 lI;

    for (lI = 0; lI < GAM_C_lRegistrationTextSize; lI++) {
        *p_cDst = (char)(p_ucSrc[lI] ^ GAM_C_ucRegistrationXorKey);
        if (*p_cDst == 0)
            return p_cDst;
        p_cDst++;
    }
    return p_cDst;
}

/* 0x1a33f0 — première initialisation : horloge, structure moteur, fenêtres, vidéos d'introduction, texte de
 * l'enregistrement, piles d'animation, son, premier niveau imposé par « -level: », partie fixe, entrées,
 * textures, tas, matériau des polices
 * EN: first initialization: clock, engine structure, viewports, intro videos, registration text, animation
 * stacks, sound, first level forced by "-level:", fix, inputs, textures, heaps, font material */
void fn_vFirstInitEngine(void)
{
    char szBanner[512];
    char szLevelName[40];
#ifndef R3_NATIVE
    ubiU8 a_ucSoundInit[16];
#else
    void *a_ucSoundInit[4];   /* natif : AI_tdstSoundInitStruct (misc.c) a deux pointeurs de 8 octets (24 octets)
                               * EN: native: AI_tdstSoundInitStruct (misc.c) has two 8-byte pointers (24 bytes) */
#endif
    R3_RECT stRect;
    void *hWnd;
    void *hDC;
    char *p_cText;
    ubiS32 lI;

    GetLocalTime(&GAM_g_stStartTime);
    GAM_g_ulNbLevelsLoaded = 0;
    GAMITF_fn_vAskToClipCursorInWindow();
    GAMITF_fn_vClipCursorInWindowIfNeeded();
    fn_vBbInit();
    fn_vInitDefaultValuesForSoundVolumes();
    GLI_fn_vInitDynamicShadows();
    fn_vInitEngineStruct();
    MTH_fn_vInit();
    COL_g_bNoCollisionForCameras = 0;
    fn_vFirstInitEngineClock();
    /* contrôle de la table qui suit celle des blocs de l'objet moteur
     * EN: check of the table that follows that of the engine object blocks */
    for (lI = 0; lI < GAM_C_lNbBlockChecks; lI++) {
        if (GAM_g_a_ulBlockTableCheck[lI] != (ubiU32)(lI + 1)) {
            Erm_fn_ClearLastError(0);
            Erm_fn_v_UpdateLastError(GAM_C_uwErmCallerEngine, GAM_g_ucModuleId, 0, GAM_C_uwErmBadBlockTable, -1, 255,
                                     255, NULL);
            break;
        }
    }
    GAMITF_fn_vAskToClipCursorInWindow();
    GAMITF_fn_vClipCursorInWindowIfNeeded();
    fn_vInitFrameLenght();
    GAM_fn_vCreateGameDeviceAndViewPorts();
    VIG_fn_vInitDeviceVignette(M_stEngine.swDisplayDevice, (ubiS16)(M_stEngine.a_swFixViewport[0] - 1),
                               M_stEngine.hDrawSemaphore);
    VIG_fn_vInitVignette();
    FON_fn_vInitFonts();
    DEMO_fn_vAllocateMemory();
    VID_fn_vPlayVideoDirect("Ubi.bik", 0, 0, 0, GAM_C_lVideoParam, 1);
    VID_fn_vPlayVideoDirect("feral.mov", 0, 0, 0, GAM_C_lVideoParam, 1);
    VID_fn_vPlayVideoDirect("zonic.mov", 0, 0, 0, GAM_C_lVideoParam, 0);
    fn_vResetAllAnimStacks();
    fn_vSetDataPathsInBinaryMode();
    VIG_fn_vFreeVignette();
    VIG_fn_vLoadVignetteInStructure("UbiSoft.bmp");
    VIG_fn_vDisplayVignette(1);

    /* texte de l'enregistrement (utilisateur, société, date) en rouge sur la fenêtre
     * EN: registration text (user, company, date) in red on the window */
    hWnd = fn_hGetBaseFrameWnd();
    hDC = GetDC(hWnd);
    stRect.lLeft = 0;
    stRect.lRight = GLI_fn_lDisplayModeWidth();
    stRect.lTop = 0;
    stRect.lBottom = GLI_fn_lDisplayModeHeight();
    if (GAM_g_stRegistration.ucShowBanner == GAM_C_ucShowRegistration) {
        p_cText = GAM_fn_p_cAppendText(szBanner, "User Name : ");
        p_cText = GAM_fn_p_cAppendDecoded(p_cText, GAM_g_stRegistration.a_ucUserName);
        p_cText = GAM_fn_p_cAppendText(p_cText, "\nUser Company : ");
        p_cText = GAM_fn_p_cAppendDecoded(p_cText, GAM_g_stRegistration.a_ucCompany);
        p_cText = GAM_fn_p_cAppendText(p_cText, "\nDate : ");
        /* sic : sans zéro dans les 64 caractères de la date, le texte n'est pas terminé
         * EN: sic: without a zero in the 64 characters of the date, the text is not terminated */
        GAM_fn_p_cAppendDecoded(p_cText, GAM_g_stRegistration.a_ucDate);
        SetTextColor(hDC, GAM_C_ulBannerColor);
        DrawTextA(hDC, szBanner, -1, &stRect, GAM_C_ulDrawTextCenter);
    }
    ReleaseDC(hWnd, hDC);

    GAM_g_cMapNumberToShow = -1;
    for (lI = 0; lI < GAM_C_lNbAnimStacks; lI++)
        fn_vSetStackSize(0, (ubiU16)lI, GAM_c_a_ulAnimStackSizes[lI]);
    GAMITF_fn_vAskToClipCursorInWindow();
    GAMITF_fn_vClipCursorInWindowIfNeeded();
    fn_v_InitInterpol();
    SND_fn_vSetSoftDirectory(fn_szGetEngineDLLPath());
    fn_vInitSoundStruct(a_ucSoundInit);
    SND_fn_iInitSound(a_ucSoundInit);
    SND_fn_vSetDopplerFactorSound(0);
    SND_fn_bInitDataLoadSnd("Rayman3");
    if (strstr(fn_szGetExeCommandLine(), "-level:") != NULL) {
        /* tampon initialisé à « " " » puis des zéros | EN: buffer initialized to " " then zeros */
        for (lI = 0; lI < (ubiS32)sizeof(szLevelName); lI++)
            szLevelName[lI] = 0;
        szLevelName[0] = ' ';
        sscanf(strstr(fn_szGetExeCommandLine(), "-level:") + 7, "%s", szLevelName);
        fn_vSetFirstLevelName(szLevelName);
        GAM_g_bFirstLevelFromCommandLine = 1;
    }
    GAM_fn_bInitSoundTypes();
    fn_vInitMicrosFunction();
    GAM_fn_vCreateListOfLevel();
    fn_vFirstInitObjectTypeStructure();
    PLD_fn_vLoadFix();
    hWnd = fn_hGetBaseFrameWnd();
    IPT_fn_vInitDevices(fn_hGetApplicationInstance(), hWnd, 0);
    GLI_vComputeTexturesInChannel((ubiU8)(HMU_fn_ucGetFixNormalMemoryBlock() + 1));
    GLI_vComputeTexturesInChannel(HMU_fn_ucGetFixNormalMemoryBlock());
    PLA_fn_vCreateAndInitHeaps();
    fn_vFirstTimeInitCollisionGeometricObject();
    MAT_fn_vSetIdentity(&M_stEngine.stMatrix620);
    MAT_fn_vSetIdentity(&M_stEngine.stMatrix674);
    M_stEngine.bRestoreSavedMatrices = 0;
    fn_vInitWaterStreakEffect();
    HIE_fn_vCreateMatrixStack();
    fn_vInitInGameMenu2D();
    fn_vInitTextForLocalization();
    GEO_fn_vInitBoundingVolumeMaterial();
    TFMT_vSetDefaultValuesCharacter(1.0f, 2.0f, 0.0f);
    PLA_fn_vFirstInit();
    GLI_xCreateMaterial(&TXT_g_p_stFontMaterial);
    GLI_xSetMaterialType(TXT_g_p_stFontMaterial, GAM_C_ulFontMaterialType);
    GLI_fn_vDoCompleteFadeOut(GAM_C_ulFadeOutFrames);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU32 GAM_g_a_ulBlockTableCheck[GAM_C_lNbBlockChecks] = {0x1u, 0x2u, 0x3u, 0x4u, 0x5u, 0x6u};   /* données+0x12c88 */
ubiU8 GAM_g_bFirstLevelFromCommandLine;   /* données+0x275555 */
GAM_tdstRegistration GAM_g_stRegistration = {{99, 112, 104, 124, 112, 127, 2}};   /* données+0x11ff8 */
R3_SYSTEMTIME GAM_g_stStartTime;   /* données+0x24b678 */
ubiU32 GAM_g_ulNbLevelsLoaded;   /* données+0x24b698 */
#endif /* R3_NATIVE */
