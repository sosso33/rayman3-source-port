/*
 * gamitf.c — module GAMITF (interface du jeu avec la fenêtre : confinement du curseur).
 */
#include "../platform/r3_base.h"
#include "../platform/r3_port.h"

extern ubiU8 GAMITF_g_bClipCursorAsked;

void GAMITF_fn_vAskToClipCursorInWindow(void);
void GAMITF_fn_vReleaseCursorFromWindow(void);
void GAMITF_fn_vClipCursorInWindowIfNeeded(void);
void *fn_hGetApplicationWindow(void);

#define GAMITF_C_ulIdcArrow 32512                /* IDC_ARROW : flèche standard */
#define GAMITF_C_lClipMargin 5                   /* marge du confinement, en pixels */

/* 0x17ab30 — libère le curseur : flèche standard, plus de confinement, curseur visible */
void GAMITF_fn_vReleaseCursorFromWindow(void)
{
    R3_MacDoze_SetCursor(LoadCursorA(NULL, GAMITF_C_ulIdcArrow));
    ClipCursor(NULL);
    R3_MacDoze_ShowCursor(1);
}

/* 0x17abc0 — si demandé (GAMITF_fn_vAskToClipCursorInWindow), confine le curseur à la zone cliente de la fenêtre
 * (moins une marge de 5 pixels à gauche, à droite et en bas ; le haut de la zone cliente est déduit de la hauteur
 * de la fenêtre) et le cache. La demande reste posée. */
void GAMITF_fn_vClipCursorInWindowIfNeeded(void)
{
    ubiS32 a4_lWindowRect[4];
    R3_RECT stClientRect;
    R3_RECT stClipRect;

    if (GAMITF_g_bClipCursorAsked == 0)
        return;
    GetWindowRect(fn_hGetApplicationWindow(), a4_lWindowRect);
    GetClientRect(fn_hGetApplicationWindow(), &stClientRect);
    stClipRect.lLeft = a4_lWindowRect[0] + GAMITF_C_lClipMargin;
    stClipRect.lTop = a4_lWindowRect[3] - stClientRect.lBottom;
    stClipRect.lRight = stClipRect.lLeft + (stClientRect.lRight - GAMITF_C_lClipMargin);
    stClipRect.lBottom = stClipRect.lTop + (stClientRect.lBottom - GAMITF_C_lClipMargin);
    ClipCursor(&stClipRect);
    R3_MacDoze_ShowCursor(0);
}

/* 0x17aca0 — demande que le curseur soit confiné à la fenêtre (fait par GAMITF_fn_vClipCursorInWindowIfNeeded) */
void GAMITF_fn_vAskToClipCursorInWindow(void)
{
    GAMITF_g_bClipCursorAsked = 1;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU8 GAMITF_g_bClipCursorAsked;   /* données+0x20a864 */
#endif /* R3_NATIVE */
