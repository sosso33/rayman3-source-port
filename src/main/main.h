/*
 * main.h — module MAIN / EngMain (application : fenêtre, activation, messages, taille du périphérique).
 *
 * EngMain_tdstMainInfo : informations de l'application (EngMain_g_stMainInfo). src/ai_interp/misc.c en a encore
 * une vue locale (même disposition, moins de champs) : à remplacer par cet en-tête.
 *
 * EN: main.h — MAIN / EngMain module (application: window, activation, messages, device size).
 *
 * EngMain_tdstMainInfo: application information (EngMain_g_stMainInfo). src/ai_interp/misc.c still has a
 * local view of it (same layout, fewer fields): to be replaced with this header.
 */
#ifndef R3_MAIN_H
#define R3_MAIN_H

#include "../platform/r3_base.h"
#include "../platform/r3_port.h"
#include "../gld/gld.h"

typedef struct EngMain_tdstMainInfo {
    ubiU32 ulUnknown000;
    ubiS32 lUnknown004;                    /* +0x004 mis à 1 par fn_b_WinMain_CreateMainWindow (début et fin)
                                            * EN: +0x004 set to 1 by fn_b_WinMain_CreateMainWindow (start and end) */
    ubiS32 lFocusParam;                    /* +0x008 passé à fn_b_MFCWinCm_GainFocus (supposé) ; WinMain le passe
                                            * aussi à fn_b_WinMain_CreateMainWindow (non nul : WS_EX_TOPMOST)
                                            * EN: +0x008 passed to fn_b_MFCWinCm_GainFocus (assumed); WinMain also
                                            * passes it
                                            * to fn_b_WinMain_CreateMainWindow (non-zero: WS_EX_TOPMOST) */
    ubiS32 lSavedFocusParam;               /* +0x00c copie de lFocusParam à la perte du focus (supposé)
                                            * EN: +0x00c copy of lFocusParam at focus loss (assumed) */
    ubiS32 bAppliActive;                   /* +0x010 fenêtre active pour le système (supposé)
                                            * EN: +0x010 window active for the system (assumed) */
    ubiS32 bAppliReady;                    /* +0x014 le jeu a le focus (remis à 0 à la perte du focus)
                                            * EN: +0x014 the game has focus (reset to 0 at focus loss) */
    ubiS32 bExitRequested;                 /* +0x018 sortie demandée : fin de la boucle principale (supposé)
                                            * EN: +0x018 exit requested: end of the main loop (assumed) */
    void *hDrawSemaphore;                  /* +0x01c */
    char szMutexName[0x100];               /* +0x020 nom du mutex d'instance unique (« Rayman3 », WinMain)
                                            * EN: +0x020 name of the single instance mutex ("Rayman3", WinMain) */
    char szWindowTitle[0x100];             /* +0x120 titre de la fenêtre en jeu (reprise du focus)
                                            * EN: +0x120 window title in game (focus recovery) */
    char szWindowTitlePaused[0x100];       /* +0x220 titre quand le jeu perd le focus (supposé)
                                            * EN: +0x220 title when the game loses focus (assumed) */
    char szWindowTitleRestoring[0x100];    /* +0x320 titre pendant le rechargement des données à la reprise
                                            * EN: +0x320 title during data reload on recovery */
    void *hApplicationInstance;            /* +0x420 */
    void *hApplicationWindow;              /* +0x424 */
    void *hMainThread;                     /* +0x428 */
    ubiU32 ulDeviceWidth;                  /* +0x42c */
    ubiU32 ulDeviceHeight;                 /* +0x430 */
    ubiS16 wGLDDevice;                     /* +0x434 */
    ubiS16 wGLDViewport;                   /* +0x436 fenêtre de rendu créée par fn_b_WinMain_CreateEngineView
                                            * EN: +0x436 render window created by fn_b_WinMain_CreateEngineView */
    GLD_tdstSpecificAttributes stViewportSpecific; /* +0x438 partie propre au pilote de cette fenêtre
                                                    * EN: +0x438 driver-specific part of this window */
    char szCommandLine[0x100];             /* +0x440 ligne de commande (fin du global : 0x540 octets)
                                            * EN: +0x440 command line (end of the global: 0x540 bytes) */
} EngMain_tdstMainInfo;
R3_CHECK_OFFSET(EngMain_tdstMainInfo, bAppliReady, 0x14);
R3_CHECK_OFFSET(EngMain_tdstMainInfo, szMutexName, 0x20);
R3_CHECK_OFFSET(EngMain_tdstMainInfo, ulDeviceWidth, 0x42c);
R3_CHECK_OFFSET(EngMain_tdstMainInfo, wGLDDevice, 0x434);
R3_CHECK_OFFSET(EngMain_tdstMainInfo, szWindowTitle, 0x120);
R3_CHECK_OFFSET(EngMain_tdstMainInfo, szWindowTitleRestoring, 0x320);
R3_CHECK_OFFSET(EngMain_tdstMainInfo, stViewportSpecific, 0x438);
R3_CHECK_OFFSET(EngMain_tdstMainInfo, szCommandLine, 0x440);

extern EngMain_tdstMainInfo EngMain_g_stMainInfo;

ACP_tdxBool MAIN_fn_bIsAppliActiveAndReady(void);
ubiU32 MAIN_fn_ulGetDeviceWidth(void);
ubiU32 MAIN_fn_ulGetDeviceHeight(void);
void MAIN_fn_vSetDeviceWidthAndHeight(ubiU32 ulWidth, ubiU32 ulHeight);
void MAIN_fn_vCheckForEvent(void);
void MAIN_fn_vTreatWindowsMessages(void);

/* --- fonctions d'autres modules --- | EN: --- functions of other modules --- */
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
