/*
 * m2d.c — module M2D (menus 2D) : environnement de « revisite » et blocage de la sortie du menu.
 * Globales : src/m2d/globals.tsv.
 * EN: m2d.c — M2D module (2D menus): "revisit" environment and blocking of the menu exit.
 * Globals: src/m2d/globals.tsv.
 */
#include "../platform/r3_base.h"

extern ubiS32 M2D_g_bInRevisitMode;            /* supposé : non nul en mode « revisite »
                                                * EN: assumed: non-zero in "revisit" mode */
extern ubiU32 M2D_g_ulRevisitEnvironmentNumber;
extern ubiU32 M2D_g_bForbidExitFromMenu;

/* 0x1c39c0 : numéro de l'environnement de revisite (0 hors du mode revisite)
 * EN: number of the revisit environment (0 outside revisit mode) */
ubiU32 M2D_fn_ulGetRevisitEnvironmentNumber(void)
{
    if (M2D_g_bInRevisitMode == 0)
        return 0;
    return M2D_g_ulRevisitEnvironmentNumber;
}

/* 0x1c3a20 */
void M2D_fn_vForbidExitFromMenu(void)
{
    M2D_g_bForbidExitFromMenu = 1;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU32 M2D_g_bForbidExitFromMenu;   /* données+0x257294 */
ubiS32 M2D_g_bInRevisitMode;   /* données+0x2572b8 */
ubiU32 M2D_g_ulRevisitEnvironmentNumber;   /* données+0x2572a4 */
#endif /* R3_NATIVE */
