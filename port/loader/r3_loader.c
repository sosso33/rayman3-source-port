/*
 * r3_loader.c — moteur du chargeur natif (voir r3_loader.h). Bibliothèque C standard seulement.
 *
 * Passes d'un chargement (miroir de tools/loader/walk.py et translate.py, la référence) :
 *   1. lecture du .lvl et du .ptr (ordre des octets du fichier) ;
 *   2. parcours typé depuis les racines (r3_loader_rules.c), deux fois comme translate.py : le premier parcours
 *      remplit les tampons de variables de conception connus (lus par les règles SAI), les racines données à la
 *      transition et, pour le fixe, les champs des mots que les niveaux écriront (pointeurs externes) ; le second
 *      relève le type de chaque scalaire, mot pointeur et union rencontrés ;
 *   3. unités recopiées (instances à disposition native différente, mots pointeurs, tampons de variables de
 *      conception), arène (ordre du fichier, alignements natifs) ;
 *   4. recopie champ par champ dans l'arène, pointeurs reciblés par la table décalage → adresse native, 0xcdcdcdcd
 *      → NULL ; répertoire (pointeurs lus au curseur) ; événements sonores ;
 *   5. vrac : retournement des scalaires selon leur type (mots inconnus par 4) si l'ordre du fichier n'est pas
 *      celui de l'hôte ; octets des unités recopiées mis à zéro ; variables de conception (décalages natifs).
 *
 * EN: r3_loader.c — engine of the native loader (see r3_loader.h). Standard C library only.
 *
 * Passes of a load (mirror of tools/loader/walk.py and translate.py, the reference):
 *   1. reading of the .lvl and the .ptr (file byte order);
 *   2. typed walk from the roots (r3_loader_rules.c), twice like translate.py: the first walk fills the known
 *      design variable buffers (read by the SAI rules), the roots given to the transition and, for the fix, the
 *      fields of the words that the levels will write (external pointers); the second records the type of each
 *      scalar, pointer word and union encountered;
 *   3. copied units (instances with a different native layout, pointer words, design variable buffers), arena
 *      (file order, native alignments);
 *   4. field-by-field copy into the arena, pointers retargeted through the offset → native address table,
 *      0xcdcdcdcd → NULL; directory (pointers read at the cursor); sound events;
 *   5. bulk: byte-swapping of the scalars according to their type (unknown words by 4) if the file order is not
 *      that of the host; bytes of the copied units zeroed; design variables (native offsets).
 */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <time.h>
#include "r3_loader_int.h"

#define CDCD 0xcdcdcdcdu

static double now_ms(void) { return (double)clock() * 1000.0 / CLOCKS_PER_SEC; }

static int host_be(void) { const uint16_t x = 1; return *(const uint8_t *)&x == 0; }

void r3l_fail(r3l_zone *z, const char *fmt, ...)
{
    va_list ap;
    if (z->failed) return;
    z->failed = 1;
    if (z->err && z->errsz) { va_start(ap, fmt); vsnprintf(z->err, z->errsz, fmt, ap); va_end(ap); }
}

/* ---- vecteurs, tables de hachage ------------------------------------------------------------------------------
 * EN: ---- vectors, hash tables ------------------------------------------------------------------------------------ */
void *r3l_vec_push(r3l_vec *v)
{
    if (v->n == v->cap) {
        size_t c = v->cap ? v->cap * 2 : 64;
        void *p = realloc(v->p, c * v->es);
        if (!p) abort();
        v->p = p; v->cap = c;
    }
    return (char *)v->p + v->es * v->n++;
}
static void vec_init(r3l_vec *v, size_t es) { memset(v, 0, sizeof *v); v->es = es; }
static void vec_free(r3l_vec *v) { free(v->p); v->p = NULL; v->n = v->cap = 0; }
#define VEC_AT(v, T, i) (((T *)(v).p)[i])

static uint64_t hmix(uint64_t x)
{
    x ^= x >> 33; x *= 0xff51afd7ed558ccdULL; x ^= x >> 33; x *= 0xc4ceb9fe1a85ec53ULL; x ^= x >> 33;
    return x;
}
static void map_init(r3l_map *m, uint32_t cap)
{
    m->cap = cap; m->n = 0;
    m->k = calloc(cap, 8); m->v = malloc((size_t)cap * 8);
    if (!m->k || !m->v) abort();
}
static void map_free(r3l_map *m) { free(m->k); free(m->v); memset(m, 0, sizeof *m); }
static void map_clear(r3l_map *m) { memset(m->k, 0, (size_t)m->cap * 8); m->n = 0; }
static uint64_t *map_slot(r3l_map *m, uint64_t key, int *found)
{
    uint64_t k = key + 1; uint32_t i = (uint32_t)hmix(k) & (m->cap - 1);
    while (m->k[i] && m->k[i] != k) i = (i + 1) & (m->cap - 1);
    *found = m->k[i] == k;
    if (!*found) {
        if ((m->n + 1) * 4 > m->cap * 3) {            /* agrandir | EN: grow */
            r3l_map o = *m; uint32_t j;
            map_init(m, o.cap * 2);
            for (j = 0; j < o.cap; j++)
                if (o.k[j]) { int f; uint64_t *s = map_slot(m, o.k[j] - 1, &f); *s = o.v[j]; }
            map_free(&o);
            return map_slot(m, key, found);
        }
        m->k[i] = k; m->n++;
    }
    return &m->v[i];
}
static int map_get(const r3l_map *m, uint64_t key, uint64_t *v)
{
    uint64_t k = key + 1; uint32_t i = (uint32_t)hmix(k) & (m->cap - 1);
    while (m->k[i]) { if (m->k[i] == k) { if (v) *v = m->v[i]; return 1; } i = (i + 1) & (m->cap - 1); }
    return 0;
}

/* ---- lecture du fichier ----------------------------------------------------------------------------------------
 * EN: ---- reading the file
 * ------------------------------------------------------------------------------------------ */
static uint32_t rdn(const uint8_t *a, uint32_t n, uint32_t o, int sz, int be)
{
    /* int.from_bytes(a[o:o+sz]) : tronqué en fin de zone | EN: int.from_bytes(a[o:o+sz]): truncated at end of zone */
    uint32_t v = 0; int i;
    if (o >= n) return 0;
    if (o + (uint32_t)sz > n) sz = (int)(n - o);
    for (i = 0; i < sz; i++) { if (be) v = (v << 8) | a[o + i]; else v |= (uint32_t)a[o + i] << (8 * i); }
    return v;
}
static uint64_t rdn64(const uint8_t *a, uint32_t n, uint32_t o, int sz, int be)
{
    uint64_t v = 0; int i;
    if (o >= n) return 0;
    if (o + (uint32_t)sz > n) sz = (int)(n - o);
    for (i = 0; i < sz; i++) { if (be) v = (v << 8) | a[o + i]; else v |= (uint64_t)a[o + i] << (8 * i); }
    return v;
}
uint32_t r3l_w(const r3l_zone *z, uint32_t o) { return rdn(z->buf, z->n, o, 4, z->be); }
uint32_t r3l_u16(const r3l_zone *z, uint32_t o) { return rdn(z->buf, z->n, o, 2, z->be); }
int32_t r3l_h16(const r3l_zone *z, uint32_t o) { return (int16_t)rdn(z->buf, z->n, o, 2, z->be); }
uint32_t r3l_b(const r3l_zone *z, uint32_t o) { return o < z->n ? z->buf[o] : 0; }
uint32_t r3l_vw(const r3l_view *v, uint32_t o) { return rdn(v->a, v->n, o, 4, v->be); }
uint32_t r3l_vb(const r3l_view *v, uint32_t o) { return o < v->n ? v->a[o] : 0; }
int r3l_ptrzone(const r3l_zone *z, uint32_t o)
{
    if ((o & 3) || o / 4 >= (z->n + 3) / 4 || !z->pz) return -1;
    return z->pz[o / 4] == 0xff ? -1 : z->pz[o / 4];
}
int r3l_inptr(const r3l_zone *z, uint32_t o) { return r3l_ptrzone(z, o) >= 0; }

int r3l_zone_de(const r3l_zone *z, uint32_t o, r3l_view *out)
{
    int t = r3l_ptrzone(z, o);
    if (t < 0) return 0;
    if (t == z->id) { out->a = z->buf; out->n = z->n; out->be = z->be; return 1; }
    if (t == R3L_ZONE_FIX && z->w->z[R3L_ZONE_FIX] && z->w->z[R3L_ZONE_FIX]->src) {
        const r3l_zone *f = z->w->z[R3L_ZONE_FIX];
        out->a = f->src; out->n = f->n; out->be = f->be; return 1;
    }
    return 0;
}

uint32_t r3l_fld(const r3l_zone *z, uint32_t base, uint32_t fidx)
{
    const r3l_field *F = &r3l_fields[fidx];
    uint32_t s = r3l_types[F->t32].size32, o = base + F->o32;
    return s == 1 ? r3l_b(z, o) : s == 2 ? r3l_u16(z, o) : r3l_w(z, o);
}

/* ---- contexte ----------------------------------------------------------------------------------------------------
 * EN: ---- context
 * ----------------------------------------------------------------------------------------------------- */
static int ctx_racine(r3l_ctx c) { return c.key == R3L_CTX_RACINE && !c.pre && !c.br && !c.st; }
static int ctx_unk(r3l_ctx c) { return c.key >= 1 && c.key <= R3L_NFIELDS && (r3l_fields[c.key - 1].flags & R3L_FF_UNKNAME); }
size_t r3l_ctx_str(r3l_ctx c, char *s, size_t n)
{
    size_t k = 0; int i;
#define PUT(str) do { const char *p_ = (str); while (*p_ && k + 1 < n) s[k++] = *p_++; } while (0)
    if (c.pre & R3L_PRE_NIVEAU) PUT("niveau:");
    if (c.pre & R3L_PRE_FIXEXT) PUT("fixe(externe):");
    if (c.key == R3L_CTX_RACINE) PUT("racine");
    else if (c.key <= R3L_NFIELDS) {
        const r3l_field *F = &r3l_fields[c.key - 1];
        const char *rn = r3l_strings + r3l_recs[F->rec].name, *sp = strchr(rn, ' ');
        PUT(sp ? sp + 1 : rn); PUT("."); PUT(r3l_strings + F->name);
    } else if (c.key == R3L_CTX_DSG_DEF) PUT("tdstDsgVar.p_cDsgMemDefaultInit[var]");
    else if (c.key == R3L_CTX_DSG_BUF) PUT("tdstDsgMem.p_cDsgMemBuffer[var]");
    else if (c.key == R3L_CTX_DSG_BUFINIT) PUT("tdstDsgMem.p_cDsgMemBufferInit[var]");
    else if (c.key == R3L_CTX_IPT_ACTION) PUT("IPT_tdstKeyWordElement.uParam[action]");
    if (c.br) PUT("[]");
    for (i = 0; i < c.st; i++) PUT("*");
#undef PUT
    s[k] = 0;
    return k;
}

/* ---- parcours (walk.py) -----------------------------------------------------------------------------------------
 * EN: ---- walk (walk.py)
 * --------------------------------------------------------------------------------------------- */
#define CL_CLAIMED 1
#define CL_TYPED 2
#define CL_RACINE 4

static void claim_set(r3l_zone *z, uint32_t o, int typed, r3l_ctx ctx)
{
    z->claim[o / 4] = CL_CLAIMED | (typed ? CL_TYPED : 0) | (ctx_racine(ctx) ? CL_RACINE : 0);
}
void r3l_claim_root(r3l_zone *z, uint32_t o) { z->claim[o / 4] = CL_CLAIMED | CL_TYPED | CL_RACINE; }

static void push(r3l_zone *z, uint32_t off, uint16_t t)
{
    int f;
    if (off >= z->n) return;
    map_slot(&z->inst, ((uint64_t)off << 16) | t, &f);
    if (f) return;
    *(uint64_t *)r3l_vec_push(&z->stack) = ((uint64_t)off << 16) | t;
}

static void scalar(r3l_zone *z, uint32_t off, uint64_t n, r3l_ctx ctx)
{
    uint64_t o;
    for (o = off & ~3u; o < off + n; o += 4)
        if (r3l_inptr(z, (uint32_t)o) && !(z->claim[o / 4] & CL_CLAIMED)) claim_set(z, (uint32_t)o, 0, ctx);
}

uint32_t r3l_ptrrun(const r3l_zone *z, uint32_t v)
{
    uint32_t k = 0;
    while ((uint64_t)v + 4 * k + 4 <= z->n && r3l_inptr(z, v + 4 * k)) k++;
    return k ? k : 1;
}

void r3l_ext_root(r3l_zone *z, int zone, uint32_t v, uint16_t t, int64_t n, r3l_ctx ctx)
{
    r3l_extroot *e;
    if (z->pass != 1 || zone != R3L_ZONE_TRANSIT) return;
    e = r3l_vec_push(&z->extroots);
    e->zone = (uint8_t)zone; e->v = v; e->type = t; e->n = n; e->ctx = ctx;
}

static void slot_record(r3l_zone *z, uint32_t off, uint16_t t, r3l_ctx ctx)
{
    r3l_slotrec *s;
    if (z->pass != 1 || z->id != R3L_ZONE_FIX || !(r3l_types[t].flags & R3L_TF_SLOTROOT)) return;
    if (off + 4 > z->n || r3l_w(z, off) != 0 || r3l_inptr(z, off)) return;   /* mots nuls du fichier, non relogés
                                                                              * EN: null words of the file, not relocated */
    s = r3l_vec_push(&z->slotrecs); s->off = off; s->type = t; s->ctx = ctx;
}

void r3l_field_arr(r3l_zone *z, uint32_t off, uint16_t et, int64_t n, r3l_ctx ctx)
{
    const r3l_type *E = &r3l_types[et];
    uint32_t es = E->size32; int64_t i;
    if (!es) return;
    if (E->kind == R3L_SC) {
        if (z->pass == 2) {      /* éléments typés (translate.run_walk.wfield, tableau scalaire)
                                  * EN: typed elements (translate.run_walk.wfield, scalar array) */
            uint32_t s = es;
            if (s == 1 && ctx_unk(ctx)) s = 0;
            for (i = 0; s && i < n; i++) {
                uint64_t o = (uint64_t)off + (uint64_t)i * s;
                if (o >= z->n) break;
                z->sc[o] = (uint8_t)s;
            }
        }
        scalar(z, off, (uint64_t)es * (uint64_t)n, ctx);
        return;
    }
    for (i = 0; i < n; i++) r3l_walk_field(z, (uint32_t)(off + i * es), et, ctx, -1, 0);
}

static uint32_t rd_cnt(const r3l_zone *z, uint32_t o, int sz)
{
    return sz == 1 ? r3l_b(z, o) : sz == 2 ? r3l_u16(z, o) : r3l_w(z, o);
}

void r3l_walk_field(r3l_zone *z, uint32_t off, uint16_t t, r3l_ctx ctx, int rec, uint32_t base)
{
    const r3l_type *T = &r3l_types[t];
    if (z->pass == 2 && off < z->n) {                 /* translate.run_walk.wfield */
        int f;
        if (T->kind == R3L_SC) {
            uint32_t s = T->size32;
            if (s == 1 && ctx_unk(ctx)) s = 0;
            z->sc[off] = (uint8_t)s;
        } else if (T->kind == R3L_PTR) {
            uint64_t *v = map_slot(&z->pw, off, &f);
            if (!f) *v = t | (ctx_racine(ctx) ? 0x10000u : 0);
            /* chaîne désignée par un char * : octets typés jusqu'au NUL compris (translate.run_walk.wfield)
             * EN: string designated by a char *: bytes typed up to the NUL included (translate.run_walk.wfield) */
            if (T->ref == R3LT_char && (uint64_t)off + 4 <= z->n && r3l_ptrzone(z, off) == z->id) {
                uint32_t s0 = r3l_w(z, off), i;
                for (i = 0; i < 4096 && (uint64_t)s0 + i < z->n; i++) {
                    if (z->sc[s0 + i] == 0xff) z->sc[s0 + i] = 1;
                    if (z->buf[s0 + i] == 0) break;
                }
            }
        } else if (T->kind == R3L_REC && (T->flags & R3L_TF_UNION)) {
            uint64_t *v = map_slot(&z->un, off, &f);
            if (!f) *v = t;
        }
    }
    switch (T->kind) {
    case R3L_ARR:
        r3l_field_arr(z, off, T->ref, T->count, ctx);
        return;
    case R3L_REC:
        if (T->flags & R3L_TF_UNION) { scalar(z, off, T->size32, ctx); return; }   /* mots réclamés, union non visitée
                                                                                    * EN: words claimed, union not visited */
        push(z, off, t);
        return;
    case R3L_PTR: {
        uint32_t v, es; int tz, typed; int64_t n = 1, i; int tstar = 0; r3l_ctx c2;
        if ((uint64_t)off + 4 > z->n) return;
        slot_record(z, off, t, ctx);
        tz = r3l_ptrzone(z, off);
        if (tz < 0) return;
        v = r3l_w(z, off);
        typed = (T->flags & R3L_TF_TYPED) != 0;
        if (!(z->claim[off / 4] & CL_CLAIMED) || !(z->claim[off / 4] & CL_TYPED)) claim_set(z, off, typed, ctx);
        if (tz != z->id && !typed) return;
        if (!typed) return;
        if (T->flags & R3L_TF_PP) tstar = 1;
        else if (rec >= 0 && ctx.key >= 1 && ctx.key <= R3L_NFIELDS && r3l_fields[ctx.key - 1].cf_off >= 0) {
            const r3l_field *F = &r3l_fields[ctx.key - 1];
            int64_t c = rd_cnt(z, base + (uint32_t)F->cf_off, F->cf_size);
            if (F->cf_size == 2 && c >= 0x8000) c -= 0x10000;
            if (c > 1 && c < 100000) n = c;
        }
        if (tz != z->id) { r3l_ext_root(z, tz, v, T->ref, tstar ? -1 : n, ctx); return; }
        if (tstar) n = r3l_ptrrun(z, v);
        if (T->flags & R3L_TF_PREC_UNK) return;
        es = r3l_types[T->ref].size32;
        c2 = ctx; if (c2.st < 255) c2.st++;
        for (i = 0; i < n; i++) {
            if (es == 0 && i > 0) break;
            r3l_walk_field(z, (uint32_t)(v + i * es), T->ref, c2, -1, 0);
        }
        return;
    }
    case R3L_SC:
        scalar(z, off, T->size32, ctx);
        return;
    default:
        scalar(z, off, 0, ctx);
        return;
    }
}

static int valid(const r3l_zone *z, uint32_t off, const r3l_rec *R)
{
    uint32_t i;
    if ((uint64_t)off + R->vlen > z->n) return 0;
    for (i = 0; i < R->nfields; i++) {
        const r3l_field *F = &r3l_fields[R->first + i];
        const r3l_type *T; uint32_t o = off + F->o32;
        if (F->flags & R3L_FF_BITFIELD) continue;
        T = &r3l_types[F->t32];
        if (T->kind == R3L_PTR) {
            uint32_t v;
            if (o & 3) continue;
            v = r3l_w(z, o);
            if (v != 0 && v != CDCD && !r3l_inptr(z, o) && !(F->sent && r3l_sentinels[F->sent][0] && v == r3l_sentinels[F->sent][1]))
                return 0;
        } else if (T->kind == R3L_SC && T->size32 == 4 && !(o & 3)) {
            if (r3l_inptr(z, o)) return 0;
        }
    }
    return 1;
}

static int64_t eval_count(const r3l_count *C, const r3l_rctx *rc)
{
    int64_t s = 0; int k;
    switch (C->kind) {
    case R3L_CNT_CONST: return C->factor;
    case R3L_CNT_FN: return r3l_count_rules[C->fn](rc);
    case R3L_CNT_FIELDS:
        for (k = 0; k < 2; k++) {
            int64_t v;
            if (C->off[k] < 0) continue;
            v = rd_cnt(rc->z, rc->base + (uint32_t)C->off[k], C->size[k]);
            if (C->signbits && v >= ((int64_t)1 << (C->signbits - 1))) v -= (int64_t)1 << C->signbits;
            s += v;
        }
        s *= C->factor;
        if (C->clamp && s < 0) s = 0;
        return s;
    }
    return 0;
}

static int64_t clampn(int64_t n) { return n < 0 ? 0 : n > (1 << 20) ? (1 << 20) : n; }

static void do_tuple(r3l_zone *z, uint32_t po, uint16_t et, int64_t n, r3l_ctx key)
{
    r3l_ctx kb = key; int tz; uint32_t v, es; int64_t i, m;
    kb.br = 1;
    tz = r3l_ptrzone(z, po);
    if (tz < 0) return;
    claim_set(z, po, 1, key);
    m = clampn(n);
    if (tz != z->id) { r3l_ext_root(z, tz, r3l_w(z, po), et, m, kb); return; }
    es = r3l_types[et].size32; v = r3l_w(z, po);
    for (i = 0; i < m; i++) {
        if (es == 0 || (uint64_t)v + (uint64_t)i * es >= z->n) break;
        r3l_walk_field(z, (uint32_t)(v + i * es), et, kb, -1, 0);
    }
}

static void do_list(r3l_zone *z, uint32_t po, const uint16_t *list, int nl, r3l_ctx key)
{
    r3l_ctx kb = key; int tz, i; uint32_t v;
    kb.br = 1;
    tz = r3l_ptrzone(z, po);
    if (tz < 0) return;
    claim_set(z, po, 1, key);
    v = r3l_w(z, po);
    if (tz != z->id) {
        for (i = 0; i < nl; i++) if (list[i]) r3l_ext_root(z, tz, v + 4 * i, list[i], 1, kb);
        return;
    }
    for (i = 0; i < nl; i++)
        if (list[i] && (uint64_t)v + 4 * i + 4 <= z->n) r3l_walk_field(z, v + 4 * i, list[i], kb, -1, 0);
}

static void visit(r3l_zone *z, uint32_t off, uint16_t t)
{
    const r3l_rec *R; uint32_t i; int rec = r3l_types[t].ref;
    if (r3l_types[t].kind != R3L_REC) return;
    R = &r3l_recs[rec];
    if (!(R->flags & R3L_RF_INL)) return;
    if (!valid(z, off, R)) { z->st.walk_rejects++; return; }
    for (i = 0; i < R->nfields; i++) {
        uint32_t fidx = R->first + i;
        const r3l_field *F = &r3l_fields[fidx];
        r3l_ctx key = r3l_ctxk(fidx + 1);
        uint16_t ft = F->t32;
        uint32_t po = off + F->o32;
        if (F->flags & R3L_FF_BITFIELD) continue;
        if (z->pass == 1 && z->id == R3L_ZONE_FIX)
            slot_record(z, po, (F->ann >= 0 && r3l_anns[F->ann].kind == R3L_ANN_TYPE) ? r3l_anns[F->ann].type : F->t32, key);
        if (F->ann >= 0) {
            const r3l_ann *A = &r3l_anns[F->ann];
            r3l_rctx rc; rc.z = z; rc.base = off; rc.rec = rec; rc.fo = F->o32; rc.param = A->param;
            if (A->kind == R3L_ANN_TYPE) { if (A->type) ft = A->type; }
            else if (A->kind == R3L_ANN_ARR) { do_tuple(z, po, A->type, eval_count(&A->cnt, &rc), key); continue; }
            else if (A->kind == R3L_ANN_DNM) {
                uint32_t fl = r3l_fld(z, off, R3LF_DNM_stDynamics__ulEndFlags);
                uint32_t taille = (fl & 4) ? 0x328 : (fl & 2) ? 0x1d4 : 0x14c;
                if ((uint32_t)A->param > taille) continue;
                ft = A->type;
            } else if (A->kind == R3L_ANN_FN) {
                r3l_res r; memset(&r, 0, sizeof r);
                r3l_rules[A->fn](&rc, &r);
                if (z->failed) return;
                if (r.kind == R3L_RES_NONE) continue;
                if (r.kind == R3L_RES_ARR) { do_tuple(z, po, r.type, r.n, key); continue; }
                if (r.kind == R3L_RES_LIST) { do_list(z, po, r.list, r.nlist, key); continue; }
                if (r.type) ft = r.type;
            }
        }
        if ((F->flags & R3L_FF_GEOLIST) && r3l_inptr(z, po) && r3l_inptr(z, off + 16)) {
            int64_t n, k; uint32_t tl, el; r3l_ctx kb = key; kb.br = 1;
            claim_set(z, po, 1, key);
            if (r3l_ptrzone(z, po) != z->id || r3l_ptrzone(z, off + 16) != z->id) continue;
            n = r3l_h16(z, off + 38); tl = r3l_w(z, off + 16); el = r3l_w(z, po);
            if (n > 4096) n = 4096;
            for (k = 0; k < n; k++) {
                int32_t ty; uint16_t et;
                if ((uint64_t)tl + 2 * k + 2 > z->n || (uint64_t)el + 4 * k + 4 > z->n) break;
                ty = r3l_h16(z, (uint32_t)(tl + 2 * k));
                et = (ty >= 0 && ty < 16) ? r3l_geo_elt[ty] : 0;
                if (et) r3l_walk_field(z, (uint32_t)(el + 4 * k), et, kb, -1, 0);
            }
            continue;
        }
        r3l_walk_field(z, po, ft, key, rec, off);
    }
}

static void walk_pass(r3l_zone *z, int pass)
{
    size_t i;
    z->pass = pass;
    map_clear(&z->inst); z->stack.n = 0;
    for (i = 0; i < z->roots.n; i++) {
        r3l_root *r = &VEC_AT(z->roots, r3l_root, i);
        if (r->count < 0) r3l_walk_field(z, r->off, r->type, r3l_ctxk(R3L_CTX_RACINE), -1, 0);
        else r3l_field_arr(z, r->off, r->type, r->count, r3l_ctxk(R3L_CTX_RACINE));
    }
    for (i = 0; i < z->xroots.n; i++) {
        r3l_xroot *r = &VEC_AT(z->xroots, r3l_xroot, i);
        r3l_walk_field(z, r->off, r->type, r->ctx, -1, 0);
    }
    while (z->stack.n && !z->failed) {
        uint64_t e = VEC_AT(z->stack, uint64_t, --z->stack.n);
        visit(z, (uint32_t)(e >> 16), (uint16_t)(e & 0xffff));
    }
}

/* ---- tampons de variables de conception -------------------------------------------------------------------------
 * EN: ---- design variable buffers
 * ------------------------------------------------------------------------------------ */
void r3l_dsgbuf_set(r3l_zone *z, uint32_t buf, const r3l_dsgvar *vars, uint32_t n)
{
    uint64_t idx; r3l_dsgbuf *b;
    if (map_get(&z->dsgidx, buf, &idx)) { b = &VEC_AT(z->dsgbufs, r3l_dsgbuf, idx); free(b->vars); }
    else {
        int f; *map_slot(&z->dsgidx, buf, &f) = z->dsgbufs.n;
        b = r3l_vec_push(&z->dsgbufs); b->buf = buf;
    }
    b->vars = malloc((n ? n : 1) * sizeof *vars); b->nvars = n;
    if (n) memcpy(b->vars, vars, n * sizeof *vars);
}
const r3l_vec *r3l_dsgbufs_of(const r3l_zone *z) { return &z->dsgbufs; }

/* ---- zone ------------------------------------------------------------------------------------------------------- */
static void zone_free(r3l_zone *z)
{
    size_t i;
    if (!z) return;
    free(z->buf); free(z->src); free(z->pz); free(z->claim); free(z->ext); free(z->sc); free(z->inunit);
    map_free(&z->inst); map_free(&z->pw); map_free(&z->un); map_free(&z->dsgidx);
    vec_free(&z->stack); vec_free(&z->roots); vec_free(&z->xroots); vec_free(&z->extroots); vec_free(&z->slotrecs);
    vec_free(&z->scarr);
    for (i = 0; i < z->dsgbufs.n; i++) free(VEC_AT(z->dsgbufs, r3l_dsgbuf, i).vars);
    vec_free(&z->dsgbufs);
    for (i = 0; i < z->dsglayouts.n; i++) free(VEC_AT(z->dsglayouts, r3l_dsglayout, i).v);
    vec_free(&z->dsglayouts); vec_free(&z->dsgunits);
    free(z->units); free(z->arena); vec_free(&z->pslots); vec_free(&z->inslots);
    free(z->dir_off); free(z->dir_addr); free(z->snd);
    free(z);
}

/* Lecture du .lvl et du .ptr ; zone vide (transition de 4 octets) acceptée.
 * EN: Reading of the .lvl and the .ptr; empty zone (4-byte transition) accepted. */
static r3l_zone *zone_open(r3l_world *w, int id, const r3l_file *f, char *err, size_t errsz)
{
    r3l_zone *z = calloc(1, sizeof *z);
    uint32_t nbext, n, i;
    if (!z) return NULL;
    z->w = w; z->id = id; z->be = w->be; z->err = err; z->errsz = errsz; z->named_levelmisc = -1;
    vec_init(&z->stack, 8); vec_init(&z->roots, sizeof(r3l_root)); vec_init(&z->xroots, sizeof(r3l_xroot));
    vec_init(&z->extroots, sizeof(r3l_extroot)); vec_init(&z->slotrecs, sizeof(r3l_slotrec));
    vec_init(&z->dsgbufs, sizeof(r3l_dsgbuf)); vec_init(&z->pslots, 4); vec_init(&z->scarr, 8);
    vec_init(&z->dsglayouts, sizeof(r3l_dsglayout)); vec_init(&z->dsgunits, sizeof(r3l_dsgunit));
    vec_init(&z->inslots, 4);
    map_init(&z->inst, 1 << 16); map_init(&z->pw, 1 << 12); map_init(&z->un, 1 << 12); map_init(&z->dsgidx, 64);
    if (!f->lvl || f->lvl_size < 4) { r3l_fail(z, "zone %d : .lvl absent ou trop court", id); return z; }
    nbext = rdn(f->lvl, 4, 0, 4, z->be);
    z->n = (uint32_t)(f->lvl_size - 4);
    z->buf = malloc(z->n + 8);
    if (!z->buf) { r3l_fail(z, "mémoire"); return z; }
    memcpy(z->buf, f->lvl + 4, z->n); memset(z->buf + z->n, 0, 8);
    z->pz = malloc(z->n / 4 + 2); z->claim = calloc(z->n / 4 + 2, 1);
    memset(z->pz, 0xff, z->n / 4 + 2);
    if (!f->ptr) {
        if (z->n) r3l_fail(z, "zone %d : .ptr absent pour une zone non vide", id);
        return z;
    }
    n = rdn(f->ptr, (uint32_t)f->ptr_size, 0, 4, z->be);
    if ((uint64_t)4 + 8ull * n + 16ull * nbext != f->ptr_size) {
        r3l_fail(z, "zone %d : taille du .ptr incohérente (%u internes, %u externes, %zu octets)", id, n, nbext, f->ptr_size);
        return z;
    }
    for (i = 0; i < n; i++) {
        uint32_t t = rdn(f->ptr, (uint32_t)f->ptr_size, 4 + 8 * i, 4, z->be);
        uint32_t o = rdn(f->ptr, (uint32_t)f->ptr_size, 8 + 8 * i, 4, z->be);
        if ((o & 3) || o + 4 > z->n || t >= R3L_NZONES) { r3l_fail(z, "zone %d : pointeur relogé invalide %#x (zone %u)", id, o, t); return z; }
        if (z->pz[o / 4] == 0xff) z->npt++;
        z->pz[o / 4] = (uint8_t)t;
    }
    z->next = nbext;
    z->ext = malloc((nbext ? nbext : 1) * sizeof *z->ext);
    for (i = 0; i < nbext; i++) {
        int k;
        for (k = 0; k < 4; k++) z->ext[i][k] = rdn(f->ptr, (uint32_t)f->ptr_size, 4 + 8 * n + 16 * i + 4 * k, 4, z->be);
    }
    z->st.file_size = z->n; z->st.pointers = z->npt; z->st.externals = nbext;
    return z;
}

/* ---- unités -----------------------------------------------------------------------------------------------------
 * EN: ---- units
 * ------------------------------------------------------------------------------------------------------ */
typedef struct cand { uint32_t st, en; uint8_t cat; uint16_t type; int32_t dsg; } cand;
static int cand_cmp(const void *a, const void *b)
{
    const cand *x = a, *y = b;
    uint64_t lx = (uint64_t)x->en - x->st, ly = (uint64_t)y->en - y->st;
    if (x->st != y->st) return x->st < y->st ? -1 : 1;
    if (lx != ly) return lx > ly ? -1 : 1;
    if (x->cat != y->cat) return x->cat < y->cat ? -1 : 1;
    if (x->type != y->type) return x->type < y->type ? -1 : 1;
    return 0;
}

static uint32_t size32_inst(const r3l_zone *z, uint16_t t, uint32_t off)
{
    if (t == R3LT_DNM_stDynamics) {
        uint32_t fo = r3l_fields[R3LF_DNM_stDynamics__ulEndFlags].o32;
        uint32_t fl = off + fo + 4 <= z->n ? r3l_w(z, off + fo) : 0;
        return (fl & 4) ? 0x328 : (fl & 2) ? 0x1d4 : 0x14c;
    }
    return r3l_types[t].size32;
}

static int rec_need(uint16_t t)
{
    return r3l_types[t].kind == R3L_REC && (r3l_recs[r3l_types[t].ref].flags & R3L_RF_NEED);
}

static void dsg_prepare(r3l_zone *z);
static uint32_t dsg_sizeN(const r3l_zone *z, int32_t du);
static uint32_t dsg_size32(const r3l_zone *z, int32_t du);

static void build_units(r3l_zone *z)
{
    r3l_vec cv; uint32_t i; size_t k; uint64_t cur = 0;
    vec_init(&cv, sizeof(cand));
    for (k = 0; k < z->dsgunits.n; k++) {
        cand *c = r3l_vec_push(&cv); r3l_dsgunit *d = &VEC_AT(z->dsgunits, r3l_dsgunit, k);
        c->st = d->buf; c->en = d->buf + dsg_size32(z, (int32_t)k); c->cat = 0; c->type = 0; c->dsg = (int32_t)k;
    }
    for (i = 0; i < z->inst.cap; i++) {
        uint64_t key; uint16_t t; uint32_t off;
        if (!z->inst.k[i]) continue;
        key = z->inst.k[i] - 1; t = (uint16_t)(key & 0xffff); off = (uint32_t)(key >> 16);
        if (rec_need(t)) { cand *c = r3l_vec_push(&cv); c->st = off; c->en = off + size32_inst(z, t, off); c->cat = 1; c->type = t; c->dsg = -1; }
    }
    for (i = 0; i < z->un.cap; i++) {
        uint16_t t; uint32_t off;
        if (!z->un.k[i]) continue;
        off = (uint32_t)(z->un.k[i] - 1); t = (uint16_t)z->un.v[i];
        if (rec_need(t)) { cand *c = r3l_vec_push(&cv); c->st = off; c->en = off + r3l_types[t].size32; c->cat = 2; c->type = t; c->dsg = -1; }
    }
    for (i = 0; i < z->pw.cap; i++) {
        uint32_t off; uint64_t v;
        if (!z->pw.k[i]) continue;
        off = (uint32_t)(z->pw.k[i] - 1); v = z->pw.v[i];
        if (off < z->dirend && (v & 0x10000)) continue;          /* pointeur du répertoire : lu au curseur
                                                                  * EN: directory pointer: read at the cursor */
        { cand *c = r3l_vec_push(&cv); c->st = off; c->en = off + 4; c->cat = 3; c->type = (uint16_t)v; c->dsg = -1; }
    }
    z->st.instances = z->inst.n;
    qsort(cv.p, cv.n, sizeof(cand), cand_cmp);
    z->units = malloc((cv.n ? cv.n : 1) * sizeof(r3l_unit)); z->nunits = 0;
    for (k = 0; k < cv.n; k++) {
        cand *c = &VEC_AT(cv, cand, k);
        if (z->nunits && c->st < z->units[z->nunits - 1].en) {
            r3l_unit *u = &z->units[z->nunits - 1];
            if (c->en <= u->en) continue;                         /* imbriquée | EN: nested */
            u->en = c->st;                                       /* recouvrement partiel : tronquée
                                                                  * EN: partial overlap: truncated */
        }
        z->units[z->nunits].st = c->st; z->units[z->nunits].en = c->en;
        z->units[z->nunits].type = c->type; z->units[z->nunits].dsg = c->dsg; z->units[z->nunits].unat = 0;
        z->nunits++;
    }
    vec_free(&cv);
    for (i = 0; i < z->nunits; i++) {
        r3l_unit *u = &z->units[i];
        uint32_t a = u->dsg >= 0 ? 8 : r3l_types[u->type].alignN, s = u->dsg >= 0 ? dsg_sizeN(z, u->dsg) : r3l_types[u->type].sizeN;
        if (a < 1) a = 1;
        cur = (cur + a - 1) / a * a;
        u->unat = (uint32_t)cur; cur += s;
    }
    z->arena_size = (size_t)cur;
    z->arena = calloc(cur ? cur : 1, 1);
    z->inunit = calloc(z->n + 1, 1);
    for (i = 0; i < z->nunits; i++) {
        uint32_t e = z->units[i].en < z->n ? z->units[i].en : z->n;
        if (z->units[i].st < e) memset(z->inunit + z->units[i].st, 1, e - z->units[i].st);
    }
    z->st.units = z->nunits; z->st.arena_size = z->arena_size;
}

static int unit_of(const r3l_zone *z, uint32_t off)
{
    uint32_t lo = 0, hi = z->nunits;
    while (lo < hi) { uint32_t m = (lo + hi) / 2; if (z->units[m].st <= off) lo = m + 1; else hi = m; }
    if (lo == 0) return -1;
    lo--;
    return off < z->units[lo].en ? (int)lo : -1;
}

/* Membre préféré d'une union sans mot relogé : un tableau de pointeurs frère du premier membre quand celui-ci est
 * un tableau de scalaires de 4 octets de même longueur (identifiants d'événements sonores remplacés par des
 * adresses : CINE_tdstCineActor_.a_lBeginSoundEvent / a_hBeginSoundEvent). Le pas natif est celui des pointeurs.
 * EN: Preferred member of a union without a relocated word: a pointer array sibling of the first member when the
 * latter is an array of 4-byte scalars of the same length (sound event identifiers replaced by addresses:
 * CINE_tdstCineActor_.a_lBeginSoundEvent / a_hBeginSoundEvent). The native stride is that of pointers. */
static const r3l_field *union_pref(const r3l_rec *R)
{
    const r3l_field *F0 = &r3l_fields[R->first]; const r3l_type *A = &r3l_types[F0->t32]; uint32_t i;
    if (A->kind != R3L_ARR || A->count < 2 || r3l_types[A->ref].kind != R3L_SC || r3l_types[A->ref].size32 != 4) return NULL;
    for (i = 1; i < R->nfields; i++) {
        const r3l_type *B = &r3l_types[r3l_fields[R->first + i].t32];
        if (B->kind == R3L_ARR && B->count == A->count && r3l_types[B->ref].kind == R3L_PTR) return &r3l_fields[R->first + i];
    }
    return NULL;
}

/* décalage intérieur 32 → natif (translate.Zone.mapN) ; *ft : type du champ visé (0 : aucun), *viau : passe par
 * une union
 * EN: inner offset 32 → native (translate.Zone.mapN); *ft: type of the targeted field (0: none), *viau: goes through
 * a union */
static uint32_t mapN(uint16_t t, uint32_t r, int want, int *ok, uint16_t *ft, int *viau)
{
    const r3l_type *T = &r3l_types[t];
    if (T->kind == R3L_ARR) {
        uint32_t es = r3l_types[T->ref].size32, sub;
        if (!es) { *ok = 0; *ft = 0; return r; }
        sub = mapN(T->ref, r % es, want, ok, ft, viau);
        return r / es * r3l_types[T->ref].sizeN + sub;
    }
    if (T->kind == R3L_REC) {
        const r3l_rec *R = &r3l_recs[T->ref];
        if ((R->flags & (R3L_RF_INL | R3L_RF_INN)) == (R3L_RF_INL | R3L_RF_INN)) {
            const r3l_field *best = NULL; uint32_t i;
            if (r == 0 && !want) { *ok = 1; *ft = t; return 0; }
            if (R->flags & R3L_RF_UNION) {
                *viau = 1;
                best = union_pref(R);
                if (best && r3l_types[best->t32].size32 <= r) best = NULL;
                for (i = 0; !best && i < R->nfields; i++)
                    if (r3l_types[r3l_fields[R->first + i].t32].size32 > r) { best = &r3l_fields[R->first + i]; break; }
                if (!best) best = &r3l_fields[R->first];
                return best->oN + mapN(best->t32, r, want, ok, ft, viau);
            }
            for (i = 0; i < R->nfields; i++) {
                const r3l_field *F = &r3l_fields[R->first + i]; uint32_t s;
                if (F->flags & R3L_FF_BITFIELD) continue;
                s = r3l_types[F->t32].size32; if (s < 1) s = 1;
                if (F->o32 <= r && r < F->o32 + s) best = F;
            }
            if (!best) { *ok = 0; *ft = 0; return r; }
            return best->oN + mapN(best->t32, r - best->o32, want, ok, ft, viau);
        }
    }
    *ok = r == 0; *ft = t;
    return r;
}

static uint32_t dsg_mapN(const r3l_zone *z, int32_t du, uint32_t r, uint16_t *ft, int *isptr);

/* adresse native de la traduction du décalage off | EN: native address of the translation of offset off */
void *r3l_addr(const r3l_zone *z, uint32_t off)
{
    int i, ok, vu = 0; uint16_t ft; const r3l_unit *u;
    if (!z || off > z->n) return NULL;
    i = unit_of(z, off);
    if (i < 0) return z->buf + off;
    u = &z->units[i];
    if (off == u->st) return z->arena + u->unat;
    if (u->dsg >= 0) { int ip; return z->arena + u->unat + dsg_mapN(z, u->dsg, off - u->st, &ft, &ip); }
    return z->arena + u->unat + mapN(u->type, off - u->st, 0, &ok, &ft, &vu);
}

/* taille utilisable du champ natif au décalage off : 8 (pointeur, union, variable pointeur), 4 sinon
 * EN: usable size of the native field at offset off: 8 (pointer, union, pointer variable), 4 otherwise */
static int slot_size(const r3l_zone *z, uint32_t off)
{
    int i = unit_of(z, off), ok, vu = 0; uint16_t ft;
    if (i < 0) return 4;
    if (z->units[i].dsg >= 0) { int ip; dsg_mapN(z, z->units[i].dsg, off - z->units[i].st, &ft, &ip); return ip ? (int)sizeof(void *) : 4; }
    mapN(z->units[i].type, off - z->units[i].st, 1, &ok, &ft, &vu);
    return (ft && r3l_types[ft].kind == R3L_PTR) || vu ? (int)sizeof(void *) : 4;
}

/* ---- recopie dans l'arène (translate.Zone.tr) ------------------------------------------------------------------
 * EN: ---- copy into the arena (translate.Zone.tr)
 * ------------------------------------------------------------------- */
static uint64_t ptrval(r3l_zone *z, uint32_t fo)
{
    uint32_t v = r3l_w(z, fo); int tz = r3l_ptrzone(z, fo);
    if (tz >= 0) {
        const r3l_zone *Zt = z->w->z[tz];
        if (!Zt) return 0;
        return (uint64_t)(uintptr_t)r3l_addr(Zt, v);
    }
    if (v == 0) return 0;
    if (v == CDCD) { z->st.cdcd++; return 0; }
    z->st.unreloc++;
    return v;
}

static void put_ptr(r3l_zone *z, uint32_t no, uint64_t v)
{
    uintptr_t p = (uintptr_t)v;
    memcpy(z->arena + no, &p, sizeof p);
    *(uint32_t *)r3l_vec_push(&z->pslots) = no;
}

static void put_uint(uint8_t *dst, uint64_t v, int n)
{
    if (n == 1) { *dst = (uint8_t)v; return; }
    if (n == 2) { uint16_t x = (uint16_t)v; memcpy(dst, &x, 2); return; }
    if (n == 4) { uint32_t x = (uint32_t)v; memcpy(dst, &x, 4); return; }
    if (n == 8) { memcpy(dst, &v, 8); return; }
    { int i; int hb = host_be(); for (i = 0; i < n; i++) dst[hb ? n - 1 - i : i] = (uint8_t)(i < 8 ? v >> (8 * i) : 0); }
}

static int swap_needed(const r3l_zone *z) { return z->be != host_be(); }

static void tr_unknown(r3l_zone *z, uint32_t f, uint32_t n, uint32_t no)
{
    uint32_t k, m = n;
    if (f >= z->n) return;
    if (f + m > z->n) m = z->n - f;
    memcpy(z->arena + no, z->buf + f, m);
    for (k = 0; k + 4 <= n; k++) {
        if ((f + k) % 4) continue;
        if (r3l_inptr(z, f + k)) z->st.reloc_in_scalar++;
        if (swap_needed(z) && k + 4 <= m) {
            uint8_t *p = z->arena + no + k, x;
            x = p[0]; p[0] = p[3]; p[3] = x; x = p[1]; p[1] = p[2]; p[2] = x;
        }
    }
}

static void tr(r3l_zone *z, uint16_t t32, uint16_t tN, uint32_t fo, uint32_t no, uint32_t lim);

static const r3l_field *union_member(r3l_zone *z, const r3l_rec *R, uint32_t fo)
{
    uint32_t k, i; uint32_t reloc[64]; int nr = 0;
    for (k = 0; k < R->size32 && nr < 64; k += 4) if (r3l_inptr(z, fo + k)) reloc[nr++] = k;
    if (nr) {
        for (i = 0; i < R->nfields; i++) {
            const r3l_field *F = &r3l_fields[R->first + i];
            uint32_t s = r3l_types[F->t32].size32; int all = 1, any = 0, j;
            for (j = 0; j < nr; j++) {
                int ok, vu = 0; uint16_t ft;
                if (reloc[j] >= s) continue;
                any = 1;
                mapN(F->t32, reloc[j], 1, &ok, &ft, &vu);
                if (!ft || r3l_types[ft].kind != R3L_PTR) { all = 0; break; }
            }
            if (all && any) return F;
        }
    }
    { const r3l_field *P = union_pref(R); if (P) return P; }
    return &r3l_fields[R->first];
}

static void tr(r3l_zone *z, uint16_t t32, uint16_t tN, uint32_t fo, uint32_t no, uint32_t lim)
{
    const r3l_type *T = &r3l_types[t32];
    switch (T->kind) {
    case R3L_ARR: {
        uint16_t e32 = T->ref, eN = r3l_types[tN].kind == R3L_ARR ? r3l_types[tN].ref : tN;
        uint32_t s32 = r3l_types[e32].size32, sN = r3l_types[eN].sizeN, i;
        for (i = 0; i < T->count; i++) tr(z, e32, eN, fo + i * s32, no + i * sN, lim);
        return;
    }
    case R3L_REC: {
        const r3l_rec *R = &r3l_recs[T->ref]; uint32_t i;
        if ((R->flags & (R3L_RF_INL | R3L_RF_INN)) != (R3L_RF_INL | R3L_RF_INN)) return;
        if (R->flags & R3L_RF_UNION) {
            const r3l_field *F = union_member(z, R, fo);
            uint32_t m32 = r3l_types[F->t32].size32;
            tr(z, F->t32, F->tN, fo, no + F->oN, lim);
            if (m32 < R->size32) tr_unknown(z, fo + m32, R->size32 - m32, no + F->oN + r3l_types[F->tN].sizeN);
            return;
        }
        for (i = 0; i < R->nfields; i++) {
            const r3l_field *F = &r3l_fields[R->first + i];
            uint32_t f = fo + F->o32;
            if (F->flags & R3L_FF_BITFIELD) continue;
            if (f >= lim) continue;
            if (F->flags & R3L_FF_UNKBYTES) tr_unknown(z, f, r3l_types[F->t32].size32, no + F->oN);
            else tr(z, F->t32, F->tN, f, no + F->oN, lim);
            /* GEO_tdstElementIndexedTriangles.aPad1c : octets dans geo.h, mais son premier mot est un pointeur
             * (d_xListOfFacesEdges, vue GLI_tdstIndexedTrianglesView ; cible typée par la règle apad1c) : traduit en
             * pointeur natif, qui occupe les 8 octets du champ (le second mot est nul dans les données)
             * EN: GEO_tdstElementIndexedTriangles.aPad1c: bytes in geo.h, but its first word is a pointer
             * (d_xListOfFacesEdges, view GLI_tdstIndexedTrianglesView; target typed by the apad1c rule): translated
             * into a
             * native pointer, which occupies the 8 bytes of the field (the second word is null in the data) */
            if (F->ann >= 0 && r3l_anns[F->ann].kind == R3L_ANN_FN && r3l_anns[F->ann].fn == R3L_FN_apad1c
                && r3l_types[F->tN].sizeN >= sizeof(void *) && (uint64_t)f + 4 <= z->n
                && (r3l_inptr(z, f) || r3l_w(z, f) == 0))
                put_ptr(z, no + F->oN, ptrval(z, f));
        }
        return;
    }
    case R3L_PTR:
        put_ptr(z, no, ptrval(z, fo));
        return;
    case R3L_SC: {
        uint32_t s32 = T->size32, sN = r3l_types[tN].sizeN; uint64_t v;
        if (s32 == 4 && r3l_inptr(z, fo)) z->st.reloc_in_scalar++;
        if ((uint64_t)fo + s32 > z->n) return;
        if (s32 == 1) { z->arena[no] = z->buf[fo]; return; }
        v = rdn64(z->buf, z->n, fo, (int)s32, z->be);
        if (sN > s32) {
            if ((T->flags & R3L_TF_SIGNED) && s32 < 8 && (v >> (8 * s32 - 1)) & 1) v |= ~(uint64_t)0 << (8 * s32);
            put_uint(z->arena + no, v, (int)sN);
        } else put_uint(z->arena + no, v, (int)s32);
        return;
    }
    default:
        return;
    }
}

/* ---- variables de conception : disposition native -------------------------------------------------------------
 * EN: ---- design variables: native layout ------------------------------------------------------------------------ */
/* Taille native d'une variable (fn_ulSizeOfDsgVar, src/ai_interp/dsgvar.c, en natif) ; nel : éléments d'un tableau
 * EN: Native size of a variable (fn_ulSizeOfDsgVar, src/ai_interp/dsgvar.c, in native); nel: elements of an array */
static uint32_t dsgvar_sizeN(uint32_t tid, uint32_t nel)
{
    switch (tid) {
    case 0: case 1: case 2: return 1;
    case 3: case 4: return 2;
    case 8: return 12;
    case 9: return r3l_types[R3LT_tdstList].sizeN;
    case 5: case 6: case 7: case 12: case 21: return 4;
    case 10: case 11: case 13: case 14: case 15: case 16: case 17: case 18: case 19: case 20: case 22: case 23:
        return sizeof(void *);
    case 26: return nel * 3 * (uint32_t)sizeof(uintptr_t) + 8;
    case 24: case 25: case 27: case 28: case 29: case 30: case 31: case 32: case 33: case 34:
        return nel * (uint32_t)sizeof(uintptr_t) + 8;
    default: return 0;
    }
}
static int dsg_is_array(uint32_t tid) { return tid >= 24 && tid <= 34; }
/* Décalage natif du mot k des éléments d'un tableau (après l'en-tête de 8 octets). Un mot par AI_tdxDsgVarWord ;
 * pour un tableau de vecteurs (26), les 3 réels d'un élément restent contigus au début de ses 3 mots, comme les lit
 * et les écrit le jeu (fn_p_vDsgVarArrayElement → &a_ulData[3 i], puis fn_ucGetDsgVarVector : 3 réels qui se
 * suivent)
 * EN: Native offset of word k of the elements of an array (after the 8-byte header). One word per AI_tdxDsgVarWord;
 * for an array of vectors (26), the 3 floats of an element stay contiguous at the start of its 3 words, as the
 * game reads and writes them (fn_p_vDsgVarArrayElement → &a_ulData[3 i], then fn_ucGetDsgVarVector: 3
 * consecutive floats) */
static uint32_t dsg_word_offN(uint32_t tid, uint32_t k)
{
    if (tid == 26) return (k / 3) * 3 * (uint32_t)sizeof(uintptr_t) + (k % 3) * 4;
    return k * (uint32_t)sizeof(uintptr_t);
}

/* disposition d'une description (zone zd, tdstDsgVar à desc) : variables dans l'ordre de leur décalage 32 bits,
 * chacune alignée sur 8 en natif ; nombre d'éléments d'un tableau : écart au décalage suivant (ou à ulSize)
 * EN: layout of a description (zone zd, tdstDsgVar at desc): variables in the order of their 32-bit offset, each
 * aligned to 8 in native; number of elements of an array: gap to the next offset (or to ulSize) */
static int32_t dsg_layout(r3l_zone *owner, const r3l_view *zd, uint8_t zid, uint32_t desc)
{
    size_t k; r3l_dsglayout *L; uint32_t info, nv, i, cur = 0;
    for (k = 0; k < owner->dsglayouts.n; k++) {
        L = &VEC_AT(owner->dsglayouts, r3l_dsglayout, k);
        if (L->zone == zid && L->desc == desc) return (int32_t)k;
    }
    info = r3l_vw(zd, desc + 4); nv = r3l_vb(zd, desc + 12);
    L = r3l_vec_push(&owner->dsglayouts);
    L->zone = zid; L->desc = desc; L->size32 = r3l_vw(zd, desc + 8); L->nvars = 0;
    L->v = calloc(nv ? nv : 1, sizeof(r3l_dsgvarN));
    for (i = 0; i < nv && (uint64_t)info + 16 * i + 8 <= zd->n; i++) {
        r3l_dsgvarN *v = &L->v[L->nvars++];
        v->off32 = r3l_vw(zd, info + 16 * i); v->tid = r3l_vw(zd, info + 16 * i + 4);
    }
    /* tri par décalage (insertion : peu de variables) | EN: sort by offset (insertion: few variables) */
    for (i = 1; i < L->nvars; i++) {
        r3l_dsgvarN x = L->v[i]; uint32_t j = i;
        while (j > 0 && L->v[j - 1].off32 > x.off32) { L->v[j] = L->v[j - 1]; j--; }
        L->v[j] = x;
    }
    for (i = 0; i < L->nvars; i++) {
        r3l_dsgvarN *v = &L->v[i];
        uint32_t next = i + 1 < L->nvars ? L->v[i + 1].off32 : L->size32;
        v->size32 = next > v->off32 ? next - v->off32 : 0;
        v->nel = 0;
        if (v->tid == 26) v->nel = v->size32 >= 8 ? (v->size32 - 8) / 12 : 0;
        else if (dsg_is_array(v->tid)) v->nel = v->size32 >= 8 ? (v->size32 - 8) / 4 : 0;
        cur = (cur + 7) & ~7u;
        v->offN = cur; v->sizeN = dsgvar_sizeN(v->tid, v->nel);
        cur += v->sizeN;
    }
    L->sizeN = (cur + 7) & ~7u;
    return (int32_t)(owner->dsglayouts.n - 1);
}

static const r3l_dsglayout *dsg_L(const r3l_zone *z, int32_t du)
{
    const r3l_dsgunit *d = &VEC_AT(z->dsgunits, r3l_dsgunit, du);
    const r3l_zone *o = z->w->z[d->lzone];
    if (d->lzone == z->id) o = z;
    return &VEC_AT(o->dsglayouts, r3l_dsglayout, d->layout);
}
static uint32_t dsg_sizeN(const r3l_zone *z, int32_t du) { return dsg_L(z, du)->sizeN; }
static uint32_t dsg_size32(const r3l_zone *z, int32_t du) { return dsg_L(z, du)->size32; }

static uint32_t dsg_mapN(const r3l_zone *z, int32_t du, uint32_t r, uint16_t *ft, int *isptr)
{
    const r3l_dsglayout *L = dsg_L(z, du); uint32_t i;
    *ft = 0; *isptr = 0;
    for (i = 0; i < L->nvars; i++) {
        const r3l_dsgvarN *v = &L->v[i]; uint32_t q;
        if (r < v->off32 || r >= v->off32 + (v->size32 ? v->size32 : 1)) continue;
        q = r - v->off32;
        if (v->tid < 64 && r3l_dsg_ptr[v->tid] && q == 0) *isptr = 1;
        if (v->tid == 9) { int ok, vu = 0; return v->offN + mapN(R3LT_tdstList, q, 0, &ok, ft, &vu); }
        if (dsg_is_array(v->tid) && q >= 8) {
            uint32_t k = (q - 8) / 4;
            if (q % 4 == 0 && v->tid != 26) *isptr = 1;   /* élément : mot natif (peut porter un pointeur)
                                                           * EN: element: native word (may carry a pointer) */
            return v->offN + 8 + dsg_word_offN(v->tid, k) + (q - 8) % 4;
        }
        return v->offN + q;
    }
    return r;     /* hors variable : même décalage (ne devrait pas arriver)
                   * EN: outside a variable: same offset (should not happen) */
}

/* recopie d'un tampon de variables de conception, variable par variable
 * EN: copy of a design variable buffer, variable by variable */
static void tr_dsg(r3l_zone *z, int32_t du, uint32_t st, uint32_t no)
{
    const r3l_dsglayout *L = dsg_L(z, du); uint32_t i, k;
    for (i = 0; i < L->nvars; i++) {
        const r3l_dsgvarN *v = &L->v[i];
        uint32_t f = st + v->off32, o = no + v->offN;
        if (f >= z->n || v->sizeN == 0) continue;
        switch (v->tid) {
        case 0: case 1: case 2: z->arena[o] = z->buf[f]; break;
        case 3: case 4: put_uint(z->arena + o, rdn(z->buf, z->n, f, 2, z->be), 2); break;
        case 5: case 6: case 7: case 12: case 21: put_uint(z->arena + o, r3l_w(z, f), 4); break;
        case 8: for (k = 0; k < 3; k++) put_uint(z->arena + o + 4 * k, r3l_w(z, f + 4 * k), 4); break;
        case 9: tr(z, R3LT_tdstList, R3LT_tdstList, f, o, z->n); break;
        default:
            if (v->tid < 64 && r3l_dsg_ptr[v->tid]) { put_ptr(z, o, ptrval(z, f)); break; }
            if (dsg_is_array(v->tid)) {
                uint32_t et = r3l_w(z, f), nw = v->tid == 26 ? 3 * v->nel : v->nel;
                put_uint(z->arena + o, et, 4);
                memcpy(z->arena + o + 4, z->buf + f + 4, 4);         /* nombre (octet) et remplissage
                                                                      * EN: count (byte) and padding */
                for (k = 0; k < nw; k++) {
                    uint32_t fe = f + 8 + 4 * k, oe = o + 8 + dsg_word_offN(v->tid, k);
                    if (fe + 4 > z->n) break;
                    if (v->tid != 26 && et < 64 && r3l_dsg_ptr[et]) put_ptr(z, oe, ptrval(z, fe));
                    else put_uint(z->arena + oe, r3l_w(z, fe), 4);
                }
            }
            break;
        }
    }
}

/* tampons des tdstDsgVar (valeurs par défaut) et tdstDsgMem (valeurs initiales et courantes) de la zone, avec la
 * description qui les dispose (même logique que schema/ia.py : dsg_default, _dsgmem_buf)
 * EN: buffers of the tdstDsgVar (default values) and tdstDsgMem (initial and current values) of the zone, with the
 * description that lays them out (same logic as schema/ia.py: dsg_default, _dsgmem_buf) */
static void dsg_add(r3l_zone *z, uint32_t buf, const r3l_view *zd, uint8_t zid, uint32_t desc)
{
    r3l_zone *owner = zid == z->id ? z : z->w->z[zid];
    size_t k; r3l_dsgunit *d; int32_t li;
    if (!owner) return;
    for (k = 0; k < z->dsgunits.n; k++) if (VEC_AT(z->dsgunits, r3l_dsgunit, k).buf == buf) return;
    li = dsg_layout(owner, zd, zid, desc);
    if (VEC_AT(owner->dsglayouts, r3l_dsglayout, li).size32 == 0) return;
    d = r3l_vec_push(&z->dsgunits); d->buf = buf; d->layout = li; d->lzone = zid;
    {   /* contrôle : les mots réservés (écart des décalages) couvrent ucNbElements éléments (3 mots par vecteur,
         * fn_p_vDsgVarArrayElement) ; l'écart est souvent plus grand (capacité)
         * EN: check: the reserved words (gap of the offsets) cover ucNbElements elements (3 words per vector,
         * fn_p_vDsgVarArrayElement); the gap is often larger (capacity) */
        const r3l_dsglayout *L = &VEC_AT(owner->dsglayouts, r3l_dsglayout, li); uint32_t i;
        for (i = 0; i < L->nvars; i++) {
            const r3l_dsgvarN *v = &L->v[i];
            uint32_t words, need;
            if (!dsg_is_array(v->tid)) continue;
            words = v->tid == 26 ? 3 * v->nel : v->nel;
            need = r3l_b(z, buf + v->off32 + 4) * (r3l_w(z, buf + v->off32) == 8 ? 3u : 1u);
            if (need > words) {
                z->st.dsg_nel_mismatch++;
                if (getenv("R3L_DIAG")) fprintf(stderr, "dsg zone %d tampon %#x var %#x type %u : %u mots réservés, %u nécessaires\n",
                                                z->id, buf, v->off32, v->tid, words, need);
            }
        }
    }
}

static void dsg_prepare(r3l_zone *z)
{
    uint32_t i;
    uint32_t fDef = r3l_fields[R3LF_tdstDsgVar__p_cDsgMemDefaultInit].o32;
    uint32_t fPP = r3l_fields[R3LF_tdstDsgMem__p_p_stDsgVar].o32;
    uint32_t fBI = r3l_fields[R3LF_tdstDsgMem__p_cDsgMemBufferInit].o32;
    uint32_t fB = r3l_fields[R3LF_tdstDsgMem__p_cDsgMemBuffer].o32;
    /* ordre déterministe : décalages croissants | EN: deterministic order: increasing offsets */
    r3l_vec ins; vec_init(&ins, 8);
    for (i = 0; i < z->inst.cap; i++) {
        uint64_t key; uint16_t t;
        if (!z->inst.k[i]) continue;
        key = z->inst.k[i] - 1; t = (uint16_t)(key & 0xffff);
        if (t == R3LT_tdstDsgVar || t == R3LT_tdstDsgMem) *(uint64_t *)r3l_vec_push(&ins) = key;
    }
    {   /* tri | EN: sort */
        size_t a, b;
        for (a = 1; a < ins.n; a++) {
            uint64_t x = VEC_AT(ins, uint64_t, a); b = a;
            while (b > 0 && VEC_AT(ins, uint64_t, b - 1) > x) { VEC_AT(ins, uint64_t, b) = VEC_AT(ins, uint64_t, b - 1); b--; }
            VEC_AT(ins, uint64_t, b) = x;
        }
    }
    for (i = 0; i < ins.n; i++) {
        uint64_t key = VEC_AT(ins, uint64_t, i); uint32_t o = (uint32_t)(key >> 16); uint16_t t = (uint16_t)(key & 0xffff);
        r3l_view cur = {z->buf, z->n, z->be};
        if (t == R3LT_tdstDsgVar) {
            dsg_layout(z, &cur, (uint8_t)z->id, o);         /* toutes les descriptions de la zone (dsg_fix_descs)
                                                             * EN: all the descriptions of the zone (dsg_fix_descs) */
            if (r3l_ptrzone(z, o + fDef) == z->id) dsg_add(z, r3l_w(z, o + fDef), &cur, (uint8_t)z->id, o);
        } else {
            r3l_view z1, z2; uint32_t pp; int zid2;
            if (!r3l_zone_de(z, o + fPP, &z1)) continue;
            pp = r3l_w(z, o + fPP);
            if (z1.a == z->buf) {
                if (!r3l_zone_de(z, pp, &z2)) continue;
                zid2 = r3l_ptrzone(z, pp);
            } else { z2 = z1; zid2 = R3L_ZONE_FIX; }
            {
                uint32_t desc = r3l_vw(&z1, pp);
                if (r3l_ptrzone(z, o + fBI) == z->id) dsg_add(z, r3l_w(z, o + fBI), &z2, (uint8_t)zid2, desc);
                if (r3l_ptrzone(z, o + fB) == z->id) dsg_add(z, r3l_w(z, o + fB), &z2, (uint8_t)zid2, desc);
            }
        }
    }
    vec_free(&ins);
}

/* après le vrac : décalages natifs dans les tdstDsgVarInfo (vrac, ordre de l'hôte) et taille native dans les
 * tdstDsgVar (unités) des descriptions de cette zone
 * EN: after the bulk: native offsets in the tdstDsgVarInfo (bulk, host order) and native size in the tdstDsgVar
 * (units) of the descriptions of this zone */
static void dsg_fix_descs(r3l_zone *z)
{
    size_t k; uint32_t j, m;
    for (k = 0; k < z->dsglayouts.n; k++) {
        r3l_dsglayout *L = &VEC_AT(z->dsglayouts, r3l_dsglayout, k);
        uint8_t *p, *infoN; uintptr_t a;
        if (L->zone != z->id) continue;
        p = r3l_addr(z, L->desc + r3l_fields[R3LF_tdstDsgVar__ulSize].o32);
        if (p) put_uint(p, L->sizeN, 4);
        p = r3l_addr(z, L->desc + r3l_fields[R3LF_tdstDsgVar__p_stDsgVarInfo].o32);
        if (!p) continue;
        memcpy(&a, p, sizeof a); infoN = (uint8_t *)a;      /* pointeur natif de la copie du tdstDsgVar
                                                             * EN: native pointer of the copy of the tdstDsgVar */
        if (!infoN || !r3l_zone_contains(z, infoN)) continue;
        for (j = 0; j < L->nvars; j++) {                   /* tdstDsgVarInfo dans leur ordre ; même nombre
                                                            * EN: tdstDsgVarInfo in their order; same number */
            uint32_t off32;
            memcpy(&off32, infoN + 16 * j, 4);
            for (m = 0; m < L->nvars; m++)
                if (L->v[m].off32 == off32) { put_uint(infoN + 16 * j, L->v[m].offN, 4); break; }
        }
    }
}

/* ---- étapes du chargement -------------------------------------------------------------------------------------
 * EN: ---- loading steps
 * -------------------------------------------------------------------------------------------- */
/* tableaux scalaires lus au curseur, ajoutés au vrac typé (translate.run_walk : banques, décalages sonores)
 * EN: scalar arrays read at the cursor, added to the typed bulk (translate.run_walk: banks, sound offsets) */
static void addarr(r3l_zone *z, uint32_t v, uint16_t et, uint32_t cnt)
{
    uint32_t es = r3l_types[et].size32, i;
    if ((uint64_t)v + (uint64_t)es * cnt > z->n || cnt > (1u << 22)) return;
    for (i = 0; i < cnt; i++) if (z->sc[v + i * es] == 0xff) z->sc[v + i * es] = (uint8_t)es;
}

static void walk_extras(r3l_zone *z)
{
    int b; size_t k;
    uint8_t *bankw = calloc(z->n / 4 + 2, 1);
    for (b = 0; b < z->nbanks; b++) {
        uint32_t ab = z->banks[b][0], cnt = z->banks[b][2], v, o, i;
        if (!r3l_inptr(z, ab)) continue;
        v = r3l_w(z, ab); o = v + 20 * 13 * cnt;
        for (i = 0; i < 13 * cnt; i++) {
            if (r3l_w(z, v + 20 * i + 8) != 0) {
                uint16_t et = r3l_a3d_slot[i % 13];
                if (o / 4 < z->n / 4 + 2 && !(o & 3)) bankw[o / 4] = 1;
                if (r3l_types[et].kind == R3L_SC && r3l_ptrzone(z, o) == z->id)
                    addarr(z, r3l_w(z, o), et, r3l_w(z, v + 20 * i + 4));
                o += 4;
            }
        }
    }
    /* walk._arr d'un type scalaire hors banques (fixe : PLD_g_d_ulFixSoundEventOffsets), compte au mot précédent
     * EN: walk._arr of a scalar type outside banks (fix: PLD_g_d_ulFixSoundEventOffsets), count in the previous word */
    for (k = 0; k < z->scarr.n; k++) {
        uint64_t e = VEC_AT(z->scarr, uint64_t, k); uint32_t o = (uint32_t)(e >> 16); uint16_t et = (uint16_t)e;
        if (bankw[o / 4] || o < 4) continue;
        if ((z->claim[o / 4] & (CL_TYPED | CL_RACINE)) != (CL_TYPED | CL_RACINE)) continue;
        if (r3l_ptrzone(z, o) != z->id) continue;
        addarr(z, r3l_w(z, o), et, r3l_w(z, o - 4));
    }
    free(bankw);
}

static int walk_alloc(r3l_zone *z)
{
    z->sc = malloc(z->n + 1);
    if (!z->sc) { r3l_fail(z, "mémoire"); return -1; }
    memset(z->sc, 0xff, z->n + 1);
    return 0;
}

/* phase A : recopie dans l'arène, répertoire, événements sonores (lit les octets du fichier)
 * EN: phase A: copy into the arena, directory, sound events (reads the bytes of the file) */
static void translate_units(r3l_zone *z)
{
    uint32_t i, o, nd = 0; double t0 = now_ms();
    for (i = 0; i < z->nunits; i++) {
        r3l_unit *u = &z->units[i];
        uint32_t lim = u->en < z->n ? u->en : z->n;
        if (u->dsg >= 0) tr_dsg(z, u->dsg, u->st, u->unat);
        else tr(z, u->type, u->type, u->st, u->unat, lim);
    }
    for (o = 0; o + 4 <= z->n; o += 4) if (r3l_inptr(z, o) && !z->inunit[o]) nd++;
    z->dir_off = malloc((nd ? nd : 1) * 4); z->dir_addr = malloc((nd ? nd : 1) * sizeof(void *));
    for (o = 0; o + 4 <= z->n; o += 4) {
        if (!r3l_inptr(z, o) || z->inunit[o]) continue;
        if (o < z->dirend || (z->claim[o / 4] & CL_RACINE)) {
            z->dir_off[z->ndir] = o; z->dir_addr[z->ndir] = (void *)(uintptr_t)ptrval(z, o); z->ndir++;
        } else z->st.orphans++;
    }
    z->st.dir_pointers = z->ndir; z->st.dsg_buffers = (uint32_t)z->dsgunits.n;
    z->st.ms_translate = now_ms() - t0;
}

static void sound_events(r3l_zone *z)
{
    uint32_t nl = 0, nt = 0, d = 0, i, total;
    if (z->id == R3L_ZONE_FIX) {
        if (!z->snd_root) return;
        d = r3l_w(z, z->snd_root); nl = r3l_w(z, z->snd_root - 4);
    } else if (z->id == R3L_ZONE_LEVEL && z->named_levelmisc >= 0) {
        uint32_t m = (uint32_t)z->named_levelmisc;
        nl = r3l_w(z, m + r3l_fields[R3LF_PLD_tdstLevelMisc__ulNbLevelSoundEvents].o32);
        nt = r3l_w(z, m + r3l_fields[R3LF_PLD_tdstLevelMisc__ulNbTransitionSoundEvents].o32);
        d = r3l_w(z, m + r3l_fields[R3LF_PLD_tdstLevelMisc__d_ulSoundEventOffsets].o32);
    } else return;
    total = nl + nt;
    if (total > (1u << 20)) { r3l_fail(z, "événements sonores : nombre invalide %u", total); return; }
    z->snd = calloc(total ? total : 1, sizeof *z->snd);
    for (i = 0; i < total; i++) {
        r3l_zone *Z = (z->id == R3L_ZONE_LEVEL && i < nt) ? z->w->z[R3L_ZONE_TRANSIT] : z;
        uint32_t off = r3l_w(z, d + 4 * i);
        r3l_sound_event *e;
        if (!Z || !Z->n || off + 4 > Z->n) continue;
        e = &z->snd[z->nsnd++];
        e->zone = (uint8_t)Z->id; e->file_off = off; e->id = r3l_w(Z, off);
        e->slot = r3l_addr(Z, off); e->slot_size = (uint8_t)slot_size(Z, off);
        if (e->slot_size < sizeof(void *)) z->st.sound_vrac++;
    }
    z->st.sound_events = z->nsnd;
}

/* phase B : vrac retourné selon les types, unités mises à zéro dans le tampon
 * EN: phase B: bulk byte-swapped according to the types, units zeroed in the buffer */
static void bulk(r3l_zone *z)
{
    uint32_t i, off; double t0 = now_ms();
    if (swap_needed(z)) {
        uint8_t *cov = calloc(z->n + 4, 1);
        if (cov == NULL) {                         /* mémoire épuisée (Vita : tas de 192 Mo)
                                                    * EN: out of memory (Vita: 192 MB heap) */
            r3l_fail(z, "zone %d : mémoire insuffisante pour l'ordre des octets du vrac (%u octets)", z->id, z->n + 4);
            return;
        }
        for (off = 0; off < z->n; off++) {
            uint32_t s = z->sc[off], k, any = 0;
            if (s == 0xff || s == 0 || z->inunit[off] || off + s > z->n) continue;
            for (k = 0; k < s; k++) any |= cov[off + k];
            if (any) continue;
            memset(cov + off, 1, s);
            for (k = 0; k < s / 2; k++) { uint8_t x = z->buf[off + k]; z->buf[off + k] = z->buf[off + s - 1 - k]; z->buf[off + s - 1 - k] = x; }
        }
        for (off = 0; off + 3 < z->n; off += 4) {
            if (cov[off] | cov[off + 1] | cov[off + 2] | cov[off + 3] |
                z->inunit[off] | z->inunit[off + 1] | z->inunit[off + 2] | z->inunit[off + 3]) continue;
            { uint8_t *p = z->buf + off, x; x = p[0]; p[0] = p[3]; p[3] = x; x = p[1]; p[1] = p[2]; p[2] = x; }
        }
        free(cov);
    }
    for (i = 0; i < z->nunits; i++) {
        uint32_t e = z->units[i].en < z->n ? z->units[i].en : z->n;
        if (z->units[i].st < e) memset(z->buf + z->units[i].st, 0, e - z->units[i].st);
    }
    /* Cible 32 bits (ARMv7, PS Vita) : une structure dont la disposition native est celle du fichier n'est pas
     * recopiée, le jeu la lit en place dans le tampon (PLD_M_vReadStruct, R3N_fn_pvAddrAt) ; ses mots pointeurs y
     * gardaient leur valeur du fichier (ou zéro, s'ils étaient devenus des unités de 4 octets) : FON_g_stGeneral
     * avait une table des langues à 0x520c. Comme le relogement de l'original, chaque mot relogé (.ptr) hors des
     * unités, ou qui est à lui seul une unité, reçoit en place son adresse native. En 64 bits, toute structure à
     * pointeurs est recopiée et le tampon n'est pas lu pour eux.
     *
     * EN: 32-bit target (ARMv7, PS Vita): a structure whose native layout is that of the file is not copied, the
     * game
     * reads it in place in the buffer (PLD_M_vReadStruct, R3N_fn_pvAddrAt); its pointer words kept there their file
     * value (or zero, if they had become 4-byte units): FON_g_stGeneral had a language table at 0x520c. Like the
     * original's relocation, each relocated word (.ptr) outside the units, or which is a unit by itself, receives
     * its native address in place. In 64-bit, every structure with pointers is copied and the buffer is not read for
     * them. */
    if (sizeof(void *) == 4 && z->pz) {
        for (off = 0; off + 3 < z->n; off += 4) {
            int tz = r3l_ptrzone(z, off), u = unit_of(z, off);
            uint32_t v;
            uintptr_t a;
            if (tz < 0)
                continue;
            if (u >= 0) {
                if (z->units[u].st != off || z->units[u].en != off + 4 || z->units[u].dsg >= 0)
                    continue;                              /* dans une instance recopiée : lue dans l'arène
                                                            * EN: in a copied instance: read from the arena */
                memcpy(&a, z->arena + z->units[u].unat, sizeof a);
            } else {
                const r3l_zone *Zt = z->w->z[tz];
                memcpy(&v, z->buf + off, 4);               /* ordre de l'hôte (retourné plus haut)
                                                            * EN: host order (swapped above) */
                a = Zt ? (uintptr_t)r3l_addr(Zt, v) : 0;
            }
            memcpy(z->buf + off, &a, 4);
            *(uint32_t *)r3l_vec_push(&z->inslots) = off;
            z->st.inplace++;
        }
    }
    z->st.ms_bulk = now_ms() - t0;
}

/* libère l'état du parcours, garde ce dont les zones suivantes ont besoin (fixe : octets du fichier, tampons de
 * variables de conception, champs des mots écrits par les niveaux)
 * EN: frees the walk state, keeps what the following zones need (fix: file bytes, design variable buffers, fields of
 * the words written by the levels) */
static void walk_release(r3l_zone *z)
{
    free(z->sc); z->sc = NULL; free(z->inunit); z->inunit = NULL;
    map_free(&z->pw); map_free(&z->un);
    map_free(&z->inst); map_init(&z->inst, 16);
    vec_free(&z->stack); vec_free(&z->roots); vec_free(&z->xroots); vec_free(&z->extroots); vec_free(&z->scarr);
    if (z->id != R3L_ZONE_FIX) { vec_free(&z->slotrecs); free(z->claim); z->claim = NULL; }
}

static int slotrec_cmp(const void *a, const void *b)
{
    const r3l_slotrec *x = a, *y = b;
    return x->off < y->off ? -1 : x->off > y->off;
}

static void zone_walk(r3l_zone *z, int passes)
{
    double t0 = now_ms();
    if (passes & 1) walk_pass(z, 1);
    if (passes & 2) walk_pass(z, 2);
    z->st.ms_walk += now_ms() - t0;
}

static void zone_layout(r3l_zone *z)
{
    double t0 = now_ms();
    walk_extras(z);
    if (z->w->dsg) dsg_prepare(z);
    build_units(z);
    z->st.ms_units = now_ms() - t0;
}

/* ---- interface -------------------------------------------------------------------------------------------------- */
r3l_world *r3l_world_new(r3l_byte_order order, uint32_t level_path_size)
{
    r3l_world *w = calloc(1, sizeof *w);
    if (!w) return NULL;
    w->be = order == R3L_FILE_BIG_ENDIAN;
    w->level_path = level_path_size ? level_path_size : (w->be ? 1024 : 260);
    w->dsg = getenv("R3L_SANS_DSG") ? 0 : 1;
    return w;
}

void r3l_unload_level(r3l_world *w)
{
    if (w->ext_applied) r3l_restore_externals(w);
    zone_free(w->z[R3L_ZONE_LEVEL]); w->z[R3L_ZONE_LEVEL] = NULL;
    /* La zone de transition n'est pas libérée tout de suite : le jeu tue ensuite les textures de son canal de
     * mémoire (PLD_fn_vUnLoadTransition → GLI_TEX_vKillMemoryChannel) en relisant ses textures. Elle est gardée
     * jusqu'au déchargement suivant.
     * EN: The transition zone is not freed right away: the game then kills the textures of its memory channel
     * (PLD_fn_vUnLoadTransition → GLI_TEX_vKillMemoryChannel) by rereading its textures. It is kept until the next
     * unload. */
    zone_free(w->retired_transit);
    w->retired_transit = w->z[R3L_ZONE_TRANSIT]; w->z[R3L_ZONE_TRANSIT] = NULL;
    free(w->ext_slot); free(w->ext_size); free(w->ext_old); w->ext_slot = NULL; w->ext_size = NULL; w->ext_old = NULL;
    w->next = 0;
}

void r3l_world_free(r3l_world *w)
{
    if (!w) return;
    r3l_unload_level(w);
    zone_free(w->retired_transit);
    zone_free(w->z[R3L_ZONE_FIX]);
    free(w);
}

int r3l_load_fix(r3l_world *w, const r3l_file *fix, char *err, size_t errsz)
{
    r3l_zone *z;
    if (w->z[R3L_ZONE_FIX]) { r3l_unload_level(w); zone_free(w->z[R3L_ZONE_FIX]); w->z[R3L_ZONE_FIX] = NULL; }
    z = zone_open(w, R3L_ZONE_FIX, fix, err, errsz);
    if (!z) return -1;
    if (z->failed || walk_alloc(z)) { zone_free(z); return -1; }
    w->z[R3L_ZONE_FIX] = z;
    z->src = malloc(z->n + 8);
    if (!z->src) { r3l_fail(z, "mémoire"); goto ko; }
    memcpy(z->src, z->buf, z->n + 8);
    r3l_roots_fix(z);
    if (z->failed) goto ko;
    zone_walk(z, 3);
    if (z->failed) goto ko;
    qsort(z->slotrecs.p, z->slotrecs.n, sizeof(r3l_slotrec), slotrec_cmp);
    zone_layout(z);
    translate_units(z); sound_events(z);
    bulk(z); dsg_fix_descs(z);
    walk_release(z);
    return z->failed ? -1 : 0;
ko:
    w->z[R3L_ZONE_FIX] = NULL; zone_free(z);
    return -1;
}

int r3l_load_level(r3l_world *w, const r3l_file *level, const r3l_file *transit, char *err, size_t errsz)
{
    r3l_zone *lv, *tr_ = NULL, *fix = w->z[R3L_ZONE_FIX];
    if (!fix) { if (err && errsz) snprintf(err, errsz, "fixe non chargé"); return -1; }
    r3l_unload_level(w);
    lv = zone_open(w, R3L_ZONE_LEVEL, level, err, errsz);
    if (!lv) return -1;
    if (lv->failed || walk_alloc(lv)) { zone_free(lv); return -1; }
    if (transit && transit->lvl_size > 4) {
        tr_ = zone_open(w, R3L_ZONE_TRANSIT, transit, err, errsz);
        if (!tr_ || tr_->failed || walk_alloc(tr_)) { zone_free(lv); zone_free(tr_); return -1; }
    }
    w->z[R3L_ZONE_LEVEL] = lv; w->z[R3L_ZONE_TRANSIT] = tr_;
    lv->has_transition = tr_ != NULL;
    /* niveau, premier parcours : racines de la transition (pointeurs typés du niveau vers elle)
     * EN: level, first walk: roots of the transition (typed pointers from the level to it) */
    r3l_roots_level(lv, fix);
    if (lv->failed) goto ko;
    zone_walk(lv, 1);
    if (tr_) {
        r3l_roots_transit(tr_, lv, fix);
        if (tr_->failed) goto ko;
        zone_walk(tr_, 3);
        if (tr_->failed) goto ko;
    }
    zone_walk(lv, 2);
    if (lv->failed) goto ko;
    if (tr_) zone_layout(tr_);
    zone_layout(lv);
    if (tr_) { translate_units(tr_); }
    translate_units(lv); sound_events(lv);
    if (tr_) { bulk(tr_); dsg_fix_descs(tr_); walk_release(tr_); }
    bulk(lv); dsg_fix_descs(lv); walk_release(lv);
    if (lv->failed || (tr_ && tr_->failed)) goto ko;
    {   /* pointeurs externes : emplacements (écrits par r3l_apply_externals)
         * EN: external pointers: slots (written by r3l_apply_externals) */
        uint32_t i;
        w->next = lv->next;
        w->ext_slot = calloc(lv->next ? lv->next : 1, sizeof(void *));
        w->ext_size = calloc(lv->next ? lv->next : 1, 1);
        w->ext_old = calloc(lv->next ? lv->next : 1, 8);
        for (i = 0; i < lv->next; i++) {
            r3l_zone *Za = lv->ext[i][1] < R3L_NZONES ? w->z[lv->ext[i][1]] : NULL;
            if (!Za) continue;
            w->ext_slot[i] = r3l_addr(Za, lv->ext[i][0]);
            w->ext_size[i] = (uint8_t)(Za->units ? slot_size(Za, lv->ext[i][0]) : 4);
        }
    }
    return 0;
ko:
    w->z[R3L_ZONE_LEVEL] = NULL; w->z[R3L_ZONE_TRANSIT] = NULL;
    zone_free(lv); zone_free(tr_);
    return -1;
}

int r3l_apply_externals(r3l_world *w)
{
    uint32_t i; int bad = 0; r3l_zone *lv = w->z[R3L_ZONE_LEVEL];
    if (!lv || w->ext_applied) return 0;
    for (i = 0; i < w->next; i++) {
        r3l_zone *Zt = lv->ext[i][3] < R3L_NZONES ? w->z[lv->ext[i][3]] : NULL;
        uintptr_t a;
        if (!w->ext_slot[i] || !Zt) continue;
        a = (uintptr_t)r3l_addr(Zt, lv->ext[i][2]);
        memcpy(&w->ext_old[i], w->ext_slot[i], w->ext_size[i]);
        if (w->ext_size[i] >= sizeof(void *)) memcpy(w->ext_slot[i], &a, sizeof a);
        else { uint32_t x = (uint32_t)a; memcpy(w->ext_slot[i], &x, 4); bad++; }
    }
    w->ext_applied = 1;
    return bad;
}

void r3l_restore_externals(r3l_world *w)
{
    uint32_t i;
    if (!w->ext_applied) return;
    for (i = w->next; i-- > 0;)
        if (w->ext_slot[i]) memcpy(w->ext_slot[i], &w->ext_old[i], w->ext_size[i]);
    w->ext_applied = 0;
}

r3l_zone *r3l_zone_get(const r3l_world *w, int id) { return id >= 0 && id < R3L_NZONES ? w->z[id] : NULL; }
uint8_t *r3l_zone_buffer(const r3l_zone *z, size_t *size) { if (size) *size = z->n; return z->buf; }
uint8_t *r3l_zone_arena(const r3l_zone *z, size_t *size) { if (size) *size = z->arena_size; return z->arena; }
const r3l_stats *r3l_zone_stats(const r3l_zone *z) { return &z->st; }

int r3l_zone_contains(const r3l_zone *z, const void *p)
{
    const uint8_t *q = p;
    return (q >= z->buf && q < z->buf + z->n) || (z->arena_size && q >= z->arena && q < z->arena + z->arena_size);
}

void *r3l_read_pointer(const r3l_zone *z, uint32_t off)
{
    uint32_t lo = 0, hi = z->ndir; int i; uintptr_t a;
    while (lo < hi) { uint32_t m = (lo + hi) / 2; if (z->dir_off[m] < off) lo = m + 1; else hi = m; }
    if (lo < z->ndir && z->dir_off[lo] == off) return z->dir_addr[lo];
    i = unit_of(z, off);
    if (i >= 0) {           /* champ pointeur d'une unité recopiée : valeur native déjà traduite
                             * EN: pointer field of a copied unit: native value already translated */
        uint8_t *p = r3l_addr(z, off);
        if (slot_size(z, off) < (int)sizeof(void *)) return NULL;
        memcpy(&a, p, sizeof a); return (void *)a;
    }
    {   /* vrac : mot non relogé (0, 0xcdcdcdcd, sentinelle) dans l'ordre de l'hôte
         * EN: bulk: non-relocated word (0, 0xcdcdcdcd, sentinel) in host order */
        uint32_t v; if (off + 4 > z->n) return NULL;
        memcpy(&v, z->buf + off, 4);
        return v == CDCD ? NULL : (void *)(uintptr_t)v;
    }
}

size_t r3l_sound_events(const r3l_zone *z, const r3l_sound_event **out) { *out = z->snd; return z->nsnd; }

int r3l_debug_unit(const r3l_zone *z, uint32_t i, uint32_t *st, uint32_t *en, uint32_t *unat, const char **type)
{
    if (i >= z->nunits) return 0;
    *st = z->units[i].st; *en = z->units[i].en; *unat = z->units[i].unat;
    *type = z->units[i].dsg >= 0 ? "dsg" : R3L_TNAME(z->units[i].type);
    return 1;
}
size_t r3l_debug_pointer_slots(const r3l_zone *z, const uint32_t **slots) { *slots = z->pslots.p; return z->pslots.n; }
size_t r3l_debug_inplace_slots(const r3l_zone *z, const uint32_t **slots) { *slots = z->inslots.p; return z->inslots.n; }
size_t r3l_debug_dir(const r3l_zone *z, const uint32_t **offs, void *const **addrs) { *offs = z->dir_off; *addrs = z->dir_addr; return z->ndir; }
size_t r3l_debug_externals(const r3l_world *w, const uint32_t (**ext)[4], void *const **slots, const uint8_t **sizes)
{
    const r3l_zone *lv = w->z[R3L_ZONE_LEVEL];
    if (!lv) return 0;
    *ext = (const uint32_t (*)[4])lv->ext; *slots = w->ext_slot; *sizes = w->ext_size;
    return w->next;
}
