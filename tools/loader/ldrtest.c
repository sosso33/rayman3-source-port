/*
 * ldrtest.c — banc du chargeur natif (port/loader) : charge le fixe, puis un niveau et sa transition, comme le
 * jeu, et écrit l'image native dans le format de `translate.py --dump` (adresses rendues relatives : zone z à
 * (z + 1) << 36, tampon puis arène alignée sur 16), pour une comparaison octet par octet.
 *
 *   ldrtest [-pc] DOSSIER_GAMEDATABIN [NIVEAU] [-o image.bin] [-q]
 *   (NIVEAU : nom du dossier, ex. intro_15 ; sans NIVEAU : le fixe seul)
 *
 * Construction : tools/loader/build_ldrtest.sh (AddressSanitizer) ; pour la Vita (ARMv7, Vita3K ou console) :
 * tools/loader/build_ldrtest_vita.sh. Sur la Vita, sans ligne de commande : chaque ligne de ux0:data/r3/ldrtest.txt
 * est une invocation (mêmes arguments), la sortie va dans ux0:data/r3/ldrtest.log. Adresses simulées : zone z à
 * (z + 1) << 36 en 64 bits, << 27 en 32 bits (comme translate.py --cible=armv7).
 *
 * EN: ldrtest.c — test bench of the native loader (port/loader): loads the fix, then a level and its transition,
 * like the game, and writes the native image in the format of `translate.py --dump` (addresses made relative:
 * area z at (z + 1) << 36, buffer then arena aligned on 16), for a byte-by-byte comparison.
 *
 *   ldrtest [-pc] GAMEDATABIN_DIR [LEVEL] [-o image.bin] [-q]
 *   (LEVEL: folder name, e.g. intro_15; without LEVEL: the fix alone)
 *
 * Build: tools/loader/build_ldrtest.sh (AddressSanitizer); for the Vita (ARMv7, Vita3K or console):
 * tools/loader/build_ldrtest_vita.sh. On the Vita, without a command line: each line of ux0:data/r3/ldrtest.txt
 * is an invocation (same arguments), the output goes to ux0:data/r3/ldrtest.log. Simulated addresses: area z at
 * (z + 1) << 36 in 64 bits, << 27 in 32 bits (like translate.py --cible=armv7).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <dirent.h>
#include <strings.h>
#include "r3_loader.h"

#define LDR_ZSHIFT (sizeof(void *) == 4 ? 27 : 36)
#ifdef __vita__
static FILE *g_log;                                /* sortie de la Vita (pas de console)
                                                    * EN: output of the Vita (no console) */
#define printf(...) (fprintf(g_log, __VA_ARGS__), fflush(g_log))
#define LDR_ERR g_log
#else
#define LDR_ERR stderr
#endif

static uint8_t *slurp(const char *p, size_t *n)
{
    FILE *f = fopen(p, "rb"); uint8_t *b; long s;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); s = ftell(f); fseek(f, 0, SEEK_SET);
    b = malloc(s ? (size_t)s : 1);
    if (fread(b, 1, (size_t)s, f) != (size_t)s) { fclose(f); free(b); return NULL; }
    fclose(f); *n = (size_t)s; return b;
}

/* chemin d'un fichier sans tenir compte de la casse (données PC : BonusTXT, Transit.lvl…)
 * EN: path of a file ignoring case (PC data: BonusTXT, Transit.lvl…) */
static int find_ci(const char *dir, const char *name, char *out, size_t outsz)
{
    DIR *d = opendir(dir); struct dirent *e;
    if (!d) return 0;
    while ((e = readdir(d))) if (!strcasecmp(e->d_name, name)) { snprintf(out, outsz, "%s/%s", dir, e->d_name); closedir(d); return 1; }
    closedir(d); return 0;
}

static int load_file(const char *dir, const char *base, r3l_file *f)
{
    char p[2048], n[256];
    memset(f, 0, sizeof *f);
    snprintf(n, sizeof n, "%s.lvl", base);
    if (!find_ci(dir, n, p, sizeof p) || !(f->lvl = slurp(p, &f->lvl_size))) return 0;
    snprintf(n, sizeof n, "%s.ptr", base);
    if (find_ci(dir, n, p, sizeof p)) f->ptr = slurp(p, &f->ptr_size);
    return 1;
}

static r3l_world *W;
static uint64_t sim(const void *a)
{
    int z;
    if (!a) return 0;
    for (z = 0; z < R3L_NZONES; z++) {
        r3l_zone *Z = r3l_zone_get(W, z); size_t n, an; uint8_t *b, *ar;
        if (!Z) continue;
        b = r3l_zone_buffer(Z, &n); ar = r3l_zone_arena(Z, &an);
        if (an && (const uint8_t *)a >= ar && (const uint8_t *)a < ar + an)
            return ((uint64_t)(z + 1) << LDR_ZSHIFT) + ((n + 15) & ~(size_t)15) + (uint64_t)((const uint8_t *)a - ar);
        if ((const uint8_t *)a >= b && (const uint8_t *)a <= b + n) return ((uint64_t)(z + 1) << LDR_ZSHIFT) + (uint64_t)((const uint8_t *)a - b);
    }
    return (uint64_t)(uintptr_t)a;    /* valeur non relogée (sentinelle) | EN: non-relocated value (sentinel) */
}

static void u32(FILE *f, uint32_t v) { fwrite(&v, 4, 1, f); }
static void u64(FILE *f, uint64_t v) { fwrite(&v, 8, 1, f); }

static void dump_zone(FILE *f, r3l_zone *Z, int id)
{
    size_t n, an, k; uint8_t *b = r3l_zone_buffer(Z, &n), *ar = r3l_zone_arena(Z, &an), *cp;
    const uint32_t *ps; size_t nps = r3l_debug_pointer_slots(Z, &ps);
    uint32_t i, st, en, unat; const char *tn;
    const uint32_t *doff; void *const *dad; size_t nd;
    const r3l_sound_event *se; size_t ns;
    u32(f, (uint32_t)id); u32(f, (uint32_t)n); u32(f, (uint32_t)an);
    {   /* cible 32 bits : mots réécrits en place dans le tampon (adresses natives → simulées)
         * EN: 32-bit target: words rewritten in place in the buffer (native addresses → simulated) */
        const uint32_t *is; size_t nis = r3l_debug_inplace_slots(Z, &is);
        uint8_t *bc = malloc(n ? n : 1);
        memcpy(bc, b, n);
        for (k = 0; k < nis; k++) {
            uint32_t a, s; memcpy(&a, bc + is[k], 4); s = (uint32_t)sim((void *)(uintptr_t)a); memcpy(bc + is[k], &s, 4);
        }
        fwrite(bc, 1, n, f); free(bc);
    }
    cp = malloc(an ? an : 1); memcpy(cp, ar, an);
    for (k = 0; k < nps; k++) {                    /* emplacements de pointeurs natifs : sizeof(void *) octets
                                                    * EN: native pointer slots: sizeof(void *) bytes */
        uintptr_t a, s; memcpy(&a, cp + ps[k], sizeof a); s = (uintptr_t)sim((void *)a); memcpy(cp + ps[k], &s, sizeof s);
    }
    fwrite(cp, 1, an, f); free(cp);
    for (i = 0; r3l_debug_unit(Z, i, &st, &en, &unat, &tn); i++) {}
    u32(f, i);
    for (i = 0; r3l_debug_unit(Z, i, &st, &en, &unat, &tn); i++) {
        uint16_t l = (uint16_t)strlen(tn); u32(f, st); u32(f, en); u32(f, unat); fwrite(&l, 2, 1, f); fwrite(tn, 1, l, f);
    }
    nd = r3l_debug_dir(Z, &doff, &dad);
    u32(f, (uint32_t)nd);
    for (k = 0; k < nd; k++) { u32(f, doff[k]); u64(f, sim(dad[k])); }
    ns = r3l_sound_events(Z, &se);
    u32(f, (uint32_t)ns);
    for (k = 0; k < ns; k++) { u32(f, se[k].zone); u32(f, se[k].file_off); u32(f, se[k].id); u32(f, se[k].slot_size); u64(f, sim(se[k].slot)); }
}

static double ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }

static void pr_stats(const char *nom, r3l_zone *Z)
{
    const r3l_stats *s = r3l_zone_stats(Z);
    printf("%s : %u octets, %u pointeurs, arène %zu (+%.1f %%), unités %u, instances %u, tampons dsg %u (tableaux trop courts %u), "
           "répertoire %u, orphelins %u, 0xcdcdcdcd %u, non relogés %u, relogés dans un scalaire %u, sons %u (vrac %u), rejets %u ; "
           "ms : parcours %.1f, unités %.1f, recopie %.1f, vrac %.1f\n",
           nom, s->file_size, s->pointers, s->arena_size, s->file_size ? 100.0 * s->arena_size / s->file_size : 0.0,
           s->units, s->instances, s->dsg_buffers, s->dsg_nel_mismatch, s->dir_pointers, s->orphans, s->cdcd, s->unreloc, s->reloc_in_scalar,
           s->sound_events, s->sound_vrac, s->walk_rejects, s->ms_walk, s->ms_units, s->ms_translate, s->ms_bulk);
}

static int run(int argc, char **argv)
{
    const char *dir = NULL, *lvl = NULL, *out = NULL; int pc = 0, quiet = 0, i;
    r3l_file ffix, flv, ftr; char err[512], d[2048], p[2048]; double t0, t1, t2;
    int has_tr = 0;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-pc")) pc = 1;
        else if (!strcmp(argv[i], "-q")) quiet = 1;
        else if (!strcmp(argv[i], "-o") && i + 1 < argc) out = argv[++i];
        else if (!dir) dir = argv[i];
        else lvl = argv[i];
    }
    if (!dir) { fprintf(LDR_ERR, "usage : ldrtest [-pc] GAMEDATABIN [NIVEAU] [-o image.bin] [-q]\n"); return 2; }
    W = r3l_world_new(pc ? R3L_FILE_LITTLE_ENDIAN : R3L_FILE_BIG_ENDIAN, 0);
    if (!load_file(dir, "fix", &ffix)) { fprintf(LDR_ERR, "fix.lvl introuvable dans %s\n", dir); return 1; }
    t0 = ms();
    if (r3l_load_fix(W, &ffix, err, sizeof err)) { fprintf(LDR_ERR, "fixe : %s\n", err); return 1; }
    t1 = ms();
    if (!quiet) printf("fixe chargé en %.1f ms\n", t1 - t0);
    if (!quiet) pr_stats("fix", r3l_zone_get(W, 0));
    if (lvl) {
        if (!find_ci(dir, lvl, d, sizeof d)) { fprintf(LDR_ERR, "niveau %s introuvable\n", lvl); return 1; }
        if (!load_file(d, lvl, &flv)) { fprintf(LDR_ERR, "%s.lvl introuvable\n", lvl); return 1; }
        has_tr = load_file(d, "transit", &ftr);
        t1 = ms();
        if (r3l_load_level(W, &flv, has_tr ? &ftr : NULL, err, sizeof err)) { fprintf(LDR_ERR, "%s : %s\n", lvl, err); return 1; }
        t2 = ms();
        if (!quiet) printf("niveau %s chargé en %.1f ms\n", lvl, t2 - t1);
        if (!quiet && r3l_zone_get(W, 2)) pr_stats("transit", r3l_zone_get(W, 2));
        if (!quiet) pr_stats(lvl, r3l_zone_get(W, 1));
        (void)p;
    }
    if (out) {
        FILE *f = fopen(out, "wb"); int nz = 0, order[3] = {0, 2, 1}, k;
        const uint32_t (*ext)[4]; void *const *slots; const uint8_t *sizes; size_t ne;
        for (k = 0; k < 3; k++) if (r3l_zone_get(W, order[k])) nz++;
        fwrite("R3LD", 1, 4, f); u32(f, (uint32_t)nz);
        for (k = 0; k < 3; k++) if (r3l_zone_get(W, order[k])) dump_zone(f, r3l_zone_get(W, order[k]), order[k]);
        ne = r3l_debug_externals(W, &ext, &slots, &sizes);
        u32(f, (uint32_t)ne);
        for (i = 0; i < (int)ne; i++) {
            r3l_zone *Zt = r3l_zone_get(W, (int)ext[i][3]);
            u32(f, ext[i][1]); u32(f, ext[i][0]); u32(f, ext[i][3]); u32(f, ext[i][2]);
            u64(f, sim(slots[i])); u32(f, sizes[i]); u64(f, Zt ? sim(r3l_addr(Zt, ext[i][2])) : 0);
        }
        fclose(f);
    }
    if (lvl) {
        int bad = r3l_apply_externals(W);
        if (!quiet) printf("pointeurs externes écrits ; tronqués (vrac) : %d\n", bad);
        r3l_unload_level(W);
    }
    r3l_world_free(W);
    /* le chargeur recopie chaque fichier : les tampons lus sont à l'appelant (sur la Vita, les invocations
     * s'enchaînent dans un même processus)
     * EN: the loader copies each file: the buffers read belong to the caller (on the Vita, invocations run one after
     * another in a same process) */
    free((void *)ffix.lvl); free((void *)ffix.ptr);
    if (lvl) { free((void *)flv.lvl); free((void *)flv.ptr); if (has_tr) { free((void *)ftr.lvl); free((void *)ftr.ptr); } }
    return 0;
}

#ifdef __vita__
#include <psp2/kernel/processmgr.h>
int _newlib_heap_size_user = 192 * 1024 * 1024;
int main(void)
{
    char line[1024]; FILE *f;
    g_log = fopen("ux0:data/r3/ldrtest.log", "w");
    f = fopen("ux0:data/r3/ldrtest.txt", "r");
    if (!g_log || !f) { if (g_log) fprintf(g_log, "ux0:data/r3/ldrtest.txt introuvable\n"); sceKernelExitProcess(1); return 1; }
    while (fgets(line, sizeof line, f)) {
        char *av[16]; int ac = 1, r; char *t = strtok(line, " \t\r\n");
        av[0] = "ldrtest";
        while (t && ac < 15) { av[ac++] = t; t = strtok(NULL, " \t\r\n"); }
        if (ac == 1) continue;
        fprintf(g_log, "== %s%s%s\n", av[1], ac > 2 ? " " : "", ac > 2 ? av[2] : ""); fflush(g_log);
        r = run(ac, av);
        fprintf(g_log, "fin : %d\n", r); fflush(g_log);
    }
    fprintf(g_log, "TERMINÉ\n"); fclose(g_log); fclose(f);
    sceKernelExitProcess(0);
    return 0;
}
#else
int main(int argc, char **argv) { return run(argc, argv); }
#endif
