/*
 * gamitf.c — module GAMITF (interface du jeu avec la fenêtre : confinement du curseur).
 *
 * Non écrites : GAMITF_fn_vReleaseCursorFromWindow et GAMITF_fn_vClipCursorInWindowIfNeeded (appellent
 * SetCursor et ShowCursor de MacDoze, dont les noms d'import sont décorés en C++).
 */
#include "../platform/r3_base.h"

extern ubiU8 GAMITF_g_bClipCursorAsked;

void GAMITF_fn_vAskToClipCursorInWindow(void);

/* 0x17aca0 — demande que le curseur soit confiné à la fenêtre (fait par GAMITF_fn_vClipCursorInWindowIfNeeded) */
void GAMITF_fn_vAskToClipCursorInWindow(void)
{
    GAMITF_g_bClipCursorAsked = 1;
}
