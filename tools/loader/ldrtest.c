/*
 * ldrtest.c — banc du chargeur natif (port/loader) : charge le fixe, puis un niveau et sa transition, comme le
 * jeu, et écrit l'image native dans le format de `translate.py --dump` (adresses rendues relatives : zone z à
 * (z + 1) << 36, tampon puis arène alignée sur 16), pour une comparaison octet par octet.
 *
 *   ldrtest [-pc] DOSSIER_GAMEDATABIN [NIVEAU] [-o image.bin] [-q]
 *   (NIVEAU : nom du dossier, ex. intro_15 ; sans NIVEAU : le fixe seul)
 *
 * Construction : tools/loader/build_ldrtest.sh (AddressSanitizer).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <dirent.h>
#include <strings.h>
#include "r3_loader.h"

static uint8_t *slurp(const char *p, size_t *n)
{
    FILE *f = fopen(p, "rb"); uint8_t *b; long s;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); s = ftell(f); fseek(f, 0, SEEK_SET);
    b = malloc(s ? (size_t)s : 1);
    if (fread(b, 1, (size_t)s, f) != (size_t)s) { fclose(f); free(b); return NULL; }
    fclose(f); *n = (size_t)s; return b;
}

/* chemin d'un fichier sans tenir compte de la casse (données PC : BonusTXT, Transit.lvl…) */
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
            return ((uint64_t)(z + 1) << 36) + ((n + 15) & ~(size_t)15) + (uint64_t)((const uint8_t *)a - ar);
        if ((const uint8_t *)a >= b && (const uint8_t *)a <= b + n) return ((uint64_t)(z + 1) << 36) + (uint64_t)((const uint8_t *)a - b);
    }
    return (uint64_t)(uintptr_t)a;    /* valeur non relogée (sentinelle) */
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
    fwrite(b, 1, n, f);
    cp = malloc(an ? an : 1); memcpy(cp, ar, an);
    for (k = 0; k < nps; k++) { uintptr_t a; memcpy(&a, cp + ps[k], sizeof a); { uint64_t s = sim((void *)a); memcpy(cp + ps[k], &s, 8); } }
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

int main(int argc, char **argv)
{
    const char *dir = NULL, *lvl = NULL, *out = NULL; int pc = 0, quiet = 0, i;
    r3l_file ffix, flv, ftr; char err[512], d[2048], p[2048]; double t0, t1, t2;
    int has_tr;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-pc")) pc = 1;
        else if (!strcmp(argv[i], "-q")) quiet = 1;
        else if (!strcmp(argv[i], "-o") && i + 1 < argc) out = argv[++i];
        else if (!dir) dir = argv[i];
        else lvl = argv[i];
    }
    if (!dir) { fprintf(stderr, "usage : ldrtest [-pc] GAMEDATABIN [NIVEAU] [-o image.bin] [-q]\n"); return 2; }
    W = r3l_world_new(pc ? R3L_FILE_LITTLE_ENDIAN : R3L_FILE_BIG_ENDIAN, 0);
    if (!load_file(dir, "fix", &ffix)) { fprintf(stderr, "fix.lvl introuvable dans %s\n", dir); return 1; }
    t0 = ms();
    if (r3l_load_fix(W, &ffix, err, sizeof err)) { fprintf(stderr, "fixe : %s\n", err); return 1; }
    t1 = ms();
    if (!quiet) printf("fixe chargé en %.1f ms\n", t1 - t0);
    if (!quiet) pr_stats("fix", r3l_zone_get(W, 0));
    if (lvl) {
        if (!find_ci(dir, lvl, d, sizeof d)) { fprintf(stderr, "niveau %s introuvable\n", lvl); return 1; }
        if (!load_file(d, lvl, &flv)) { fprintf(stderr, "%s.lvl introuvable\n", lvl); return 1; }
        has_tr = load_file(d, "transit", &ftr);
        t1 = ms();
        if (r3l_load_level(W, &flv, has_tr ? &ftr : NULL, err, sizeof err)) { fprintf(stderr, "%s : %s\n", lvl, err); return 1; }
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
    return 0;
}
