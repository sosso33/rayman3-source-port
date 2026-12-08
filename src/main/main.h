/*
 * main.h — module MAIN / EngMain (application : fenêtre, activation, messages, taille du périphérique).
 *
 * EngMain_tdstMainInfo : informations de l'application (EngMain_g_stMainInfo). src/ai_interp/misc.c en a encore
 * une vue locale (même disposition, moins de champs) : à remplacer par cet en-tête.
 */
#ifndef R3_MAIN_H
#define R3_MAIN_H

#include "../platform/r3_base.h"
#include "../platform/r3_port.h"

typedef struct EngMain_tdstMainInfo {
    ubiU8 aUnknown000[0x08];
    ubiS32 lFocusParam;                    /* +0x008 passé à fn_b_MFCWinCm_GainFocus (supposé) */
    ubiU8 aUnknown00c[0x10 - 0x0c];
    ubiS32 bAppliActive;                   /* +0x010 fenêtre active pour le système (supposé) */
    ubiS32 bAppliReady;                    /* +0x014 le jeu a le focus (remis à 0 à la perte du focus) */
    ubiS32 bExitRequested;                 /* +0x018 sortie demandée : fin de la boucle principale (supposé) */
    void *hDrawSemaphore;                  /* +0x01c */
    ubiU8 aUnknown020[0x420 - 0x20];
    void *hApplicationInstance;            /* +0x420 */
    void *hApplicationWindow;              /* +0x424 */
    void *hMainThread;                     /* +0x428 */
    ubiU32 ulDeviceWidth;                  /* +0x42c */
    ubiU32 ulDeviceHeight;                 /* +0x430 */
    ubiS16 wGLDDevice;                     /* +0x434 */
    ubiU8 aUnknown436[0x440 - 0x436];
    char szCommandLine[1];                 /* +0x440 */
} EngMain_tdstMainInfo;
R3_CHECK_OFFSET(EngMain_tdstMainInfo, bAppliReady, 0x14);
R3_CHECK_OFFSET(EngMain_tdstMainInfo, ulDeviceWidth, 0x42c);
R3_CHECK_OFFSET(EngMain_tdstMainInfo, wGLDDevice, 0x434);
R3_CHECK_OFFSET(EngMain_tdstMainInfo, szCommandLine, 0x440);

extern EngMain_tdstMainInfo EngMain_g_stMainInfo;

ACP_tdxBool MAIN_fn_bIsAppliActiveAndReady(void);
ubiU32 MAIN_fn_ulGetDeviceWidth(void);
ubiU32 MAIN_fn_ulGetDeviceHeight(void);
void MAIN_fn_vSetDeviceWidthAndHeight(ubiU32 ulWidth, ubiU32 ulHeight);
void MAIN_fn_vCheckForEvent(void);
void MAIN_fn_vTreatWindowsMessages(void);

/* --- fonctions d'autres modules --- */
void fn_vSetEngineInPaused(void);
void fn_vResetEngineFromPaused(void);
ubiS32 fn_b_MFCWinCm_LooseFocus(ubiS32 lParam);
ubiS32 fn_b_MFCWinCm_GainFocus(ubiS32 lParam);
void GAMITF_fn_vReleaseCursorFromWindow(void);
void GLI_fn_vNonOptimizedWindowedMode(void);
void GLI_fn_vOptimizedWindowedMode(void);
void fn_vChooseTheGoodInit(void);
void fn_vChooseTheGoodDesInit(void);
void fn_vOneTrame(void);
ubiU8 fn_bEndOfOneStep(void);
ubiU8 fn_bEndOfGame(void);
void fn_vChangeEngineMode(ubiU8 ucMode);
ubiU8 Erm_fn_ucInitErrMsg(void);
void Mmg_fn_vFirstInitMmgModule(ubiU8 ucMaxChannels);
void GMT_fn_vInitFor3DOS(void);
void fn_vInitEngineWhenInitApplication(void);

#endif
