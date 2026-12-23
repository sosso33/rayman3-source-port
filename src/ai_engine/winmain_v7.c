/*
 * winmain_v7.c — procédure de la fenêtre principale (couche Win32 imitée par le portage Mac).
 * EN: winmain_v7.c — main window procedure (Win32 layer imitated by the Mac port).
 */
#include "../main/main.h"

/* Messages Win32 traités | EN: Win32 messages handled */
#define C_uiWM_CLOSE 0x0010
#define C_uiWM_QUIT 0x0012
#define C_uiWM_ACTIVATEAPP 0x001c
#define C_uiWM_SETCURSOR 0x0020
#define C_uiWM_NCHITTEST 0x0084
#define C_uiWM_SYSCOMMAND 0x0112
/* Commandes système (wParam de WM_SYSCOMMAND) laissées au traitement par défaut si le jeu a le focus
 * EN: System commands (wParam of WM_SYSCOMMAND) left to default processing if the game has focus */
#define C_ulSC_SIZE 0xf000
#define C_ulSC_MOVE 0xf010
#define C_ulSC_MAXIMIZE 0xf030
#define C_ulSC_KEYMENU 0xf100
#define C_ulSC_MONITORPOWER 0xf170
#define C_ucEngineModeQuit 2                  /* mode du moteur après WM_QUIT (supposé : fin)
                                               * EN: engine mode after WM_QUIT (assumed: end) */

void GAMITF_fn_vClipCursorInWindowIfNeeded(void);

/* 0x17b4e0 — procédure de la fenêtre : curseur gardé dans la fenêtre, commandes système et test de position
 * absorbés quand le jeu a le focus (rend 1), fermeture (sortie demandée, sémaphore de dessin fermé ; rend 0) ;
 * tout le reste passe au traitement par défaut (WM_QUIT arrête aussi le moteur)
 * EN: window procedure: cursor kept inside the window, system commands and hit test
 * absorbed when the game has focus (returns 1), close (exit requested, drawing semaphore closed; returns 0);
 * everything else goes to default processing (WM_QUIT also stops the engine) */
ubiS32 fn_l_WinMain_WndProc(void *hWnd, ubiU32 uiMessage, ubiU32 wParam, ubiS32 lParam)
{
    EngMain_tdstMainInfo *p_stInfo = &EngMain_g_stMainInfo;
    ubiS32 lResult = -1;
    ACP_tdxBool bHandled = 0;

    switch ((ubiS32)uiMessage) {
    case C_uiWM_SETCURSOR:
        if (p_stInfo->bAppliActive != 0 && p_stInfo->bAppliReady != 0 && p_stInfo->lFocusParam != 0) {
            GAMITF_fn_vClipCursorInWindowIfNeeded();
            bHandled = 1;
            lResult = 1;
        }
        break;
    case C_uiWM_SYSCOMMAND:
        switch ((ubiS32)wParam) {
        case C_ulSC_SIZE:
        case C_ulSC_MOVE:
        case C_ulSC_MAXIMIZE:
        case C_ulSC_KEYMENU:
        case C_ulSC_MONITORPOWER:
            if (p_stInfo->lFocusParam != 0) {
                lResult = 1;
                bHandled = 1;
            }
            break;
        }
        break;
    case C_uiWM_NCHITTEST:
        if (p_stInfo->lFocusParam != 0) {
            lResult = 1;
            bHandled = 1;
        }
        break;
    case C_uiWM_QUIT:
        fn_vChangeEngineMode(C_ucEngineModeQuit);
        break;
    case C_uiWM_ACTIVATEAPP:
        break;
    case C_uiWM_CLOSE:
        GAMITF_fn_vReleaseCursorFromWindow();
        p_stInfo->bExitRequested = 1;
        if (p_stInfo->hDrawSemaphore != NULL)
            CloseHandle(p_stInfo->hDrawSemaphore);
        p_stInfo->hDrawSemaphore = NULL;
        PostQuitMessage(0);
        lResult = 0;
        bHandled = 1;
        break;
    }
    if (!bHandled)
        lResult = DefWindowProcA(hWnd, uiMessage, wParam, lParam);
    return lResult;
}
