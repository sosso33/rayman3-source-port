/*
 * r3_ago3.c : diagnostic du portage pour les objets AGO3 (classes C++ du jeu, méthodes appelées par leur table).
 *
 * Les tables des classes AGO3 sont générées (tools/native/gen_globals.py) : une méthode pas encore écrite en C y vaut
 * NULL. AGO3_vProcessAll, AGO3_vDisplayAll et la destruction (src/ago/ago2.c) sautent alors l'appel et le signalent
 * ici : une ligne par couple (classe, méthode) à la première rencontre, avec le nom de la table (symbole
 * AGO3_g_stVtbl…) ; le nombre d'appels sautés est donné à la fin du programme.
 *
 * EN: r3_ago3.c: port diagnostics for AGO3 objects (C++ classes of the game, methods called through their table).
 *
 * The AGO3 class tables are generated (tools/native/gen_globals.py): a method not yet written in C is NULL
 * there. AGO3_vProcessAll, AGO3_vDisplayAll and destruction (src/ago/ago2.c) then skip the call and report it
 * here: one line per (class, method) pair at first encounter, with the table name (symbol AGO3_g_stVtbl…); the
 * number of skipped calls is given at the end of the program.
 */
#include "r3_dladdr.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define R3N_C_lMaxMissing 128

static struct {
    const void *p_vVTable;
    int lSlot;
    unsigned long ulCalls;
    char szName[64];
} R3N_g_a_stMissing[R3N_C_lMaxMissing];
static int R3N_g_lNbMissing;

static const char *const R3N_g_a_szSlotNames[] = {"?", "?", "DesInit", "Kill_Enabled", "Process", "Display"};

static void R3N_fn_vPrintMissingAGO3(void)
{
    int i;
    for (i = 0; i < R3N_g_lNbMissing; i++)
        printf("[ago3] bilan : %s.%s sautée %lu fois\n", R3N_g_a_stMissing[i].szName,
               R3N_g_a_szSlotNames[R3N_g_a_stMissing[i].lSlot], R3N_g_a_stMissing[i].ulCalls);
    fflush(stdout);
}

/* lSlot : rang de la méthode dans la table (2 DesInit, 3 Kill_Enabled, 4 Process, 5 Display) ; lPart : emplacement
 * EN: lSlot: index of the method in the table (2 DesInit, 3 Kill_Enabled, 4 Process, 5 Display); lPart: slot */
void R3N_fn_vMissingAGO3Method(const void *p_vVTable, int lSlot, int lPart)
{
    Dl_info stInfo;
    int i;

    for (i = 0; i < R3N_g_lNbMissing; i++) {
        if (R3N_g_a_stMissing[i].p_vVTable == p_vVTable && R3N_g_a_stMissing[i].lSlot == lSlot) {
            R3N_g_a_stMissing[i].ulCalls++;
            return;
        }
    }
    if (R3N_g_lNbMissing >= R3N_C_lMaxMissing)
        return;
    if (R3N_g_lNbMissing == 0)
        atexit(R3N_fn_vPrintMissingAGO3);
    i = R3N_g_lNbMissing++;
    R3N_g_a_stMissing[i].p_vVTable = p_vVTable;
    R3N_g_a_stMissing[i].lSlot = lSlot;
    R3N_g_a_stMissing[i].ulCalls = 1;
    if (dladdr(p_vVTable, &stInfo) && stInfo.dli_sname != NULL)
        snprintf(R3N_g_a_stMissing[i].szName, sizeof(R3N_g_a_stMissing[i].szName), "%s%s",
                 stInfo.dli_sname[0] == '_' ? stInfo.dli_sname + 1 : stInfo.dli_sname,
                 (const char *)p_vVTable == (const char *)stInfo.dli_saddr ? "" : "+?");
    else
        snprintf(R3N_g_a_stMissing[i].szName, sizeof(R3N_g_a_stMissing[i].szName), "%p", p_vVTable);
    if (lSlot < 0 || lSlot > 5)
        lSlot = 0;
    printf("[ago3] méthode non écrite : %s.%s (emplacement %d)\n", R3N_g_a_stMissing[i].szName,
           R3N_g_a_szSlotNames[lSlot], lPart);
    fflush(stdout);
}
