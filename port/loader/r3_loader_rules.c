/*
 * r3_loader_rules.c — règles du chargeur natif écrites à la main : annotations calculées du schéma (fonctions
 * Python de tools/loader/schema/(*.py), une fonction C chacune, appelée par indice R3L_FN_*) et racines (lectures
 * au curseur de PLD : fix_roots, level_roots, transit_roots de tools/loader/walk.py). Chaque fonction cite celle
 * qu'elle reproduit ; tools/loader/gen_loader.py vérifie par empreinte que le schéma n'a pas changé depuis.
 *
 * EN: r3_loader_rules.c — hand-written rules of the native loader: computed annotations of the schema (Python
 * functions of tools/loader/schema/(*.py), one C function each, called by index R3L_FN_*) and roots (PLD cursor
 * reads: fix_roots, level_roots, transit_roots of tools/loader/walk.py). Each function cites the one it
 * reproduces; tools/loader/gen_loader.py checks by hash that the schema has not changed since.
 */
#include <stdlib.h>
#include <string.h>
#include "r3_loader_int.h"

#define RES_TYPE(r, t) do { (r)->kind = R3L_RES_TYPE; (r)->type = (uint16_t)(t); } while (0)
#define RES_ARR(r, t, nn) do { (r)->kind = R3L_RES_ARR; (r)->type = (uint16_t)(t); (r)->n = (nn); } while (0)
static int64_t max0(int64_t x) { return x < 0 ? 0 : x; }

/* ---- schema/base.py ------------------------------------------------------------------------------------------- */
static void linked_object(const r3l_rctx *c, r3l_res *r)
{
    switch (r3l_w(c->z, c->base)) {
    case 2: RES_TYPE(r, R3LT_tdstEngineObject_P); break;
    case 8: case 0x10: RES_TYPE(r, R3LT_PO_tdstPhysicalObject_P); break;
    case 0x20: case 0x40: RES_TYPE(r, R3LT_IPO_tdstInstanciatedPhysicalObject_P); break;
    case 4: RES_TYPE(r, R3LT_SECT_tdstSector_P); break;
    case 0x400: RES_TYPE(r, R3LT_GEO_tdstGeometricObject_P); break;
    }
}
static void objects_table_target(const r3l_rctx *c, r3l_res *r)
{
    switch (r3l_u16(c->z, c->base + 0x0c)) {
    case 0: case 4: RES_TYPE(r, R3LT_PO_tdstPhysicalObject_P); break;
    case 5: RES_TYPE(r, R3LT_tdstEventDescription_P); break;
    }
}

/* ---- schema/objets.py ----------------------------------------------------------------------------------------- */
static void visualset_lods(const r3l_rctx *c, r3l_res *r)
{
    int64_t n = max0(r3l_h16(c->z, c->base + 4));
    if (r3l_h16(c->z, c->base + 6) == 0) RES_ARR(r, R3LT_GEO_tdstGeometricObject_P, n);
    else RES_ARR(r, R3LT_tdstPlayanimLodPatch_P, n);
}
static void cine_actor_union(const r3l_rctx *c, r3l_res *r)
{
    switch (c->fo) {
    case 0x114: RES_TYPE(r, R3LT_tdstState_P); break;
    case 0x138: RES_TYPE(r, R3LT_tdstComport_P); break;
    case 0x150: case 0x164: RES_TYPE(r, R3LT_int_A4); break;
    }
}

/* ---- schema/geometrie.py -------------------------------------------------------------------------------------- */
static uint32_t ptrs_jusqua_cible(r3l_zone *z, uint32_t o, uint32_t nmax)    /* _ptrs_jusqua_cible */
{
    uint32_t a = r3l_w(z, o), k = 0, cibles[16], nc = 0, i;
    while (k < nmax) {
        uint32_t m = a + 4 * k; int vu = 0;
        for (i = 0; i < nc; i++) if (cibles[i] == m) vu = 1;
        if (vu) break;
        if (r3l_inptr(z, m)) { if (nc < 16) cibles[nc++] = r3l_w(z, m); }
        else if (r3l_w(z, m) != 0) break;
        k++;
    }
    return k;
}
static void vertex_transparency(const r3l_rctx *c, r3l_res *r)
{
    uint32_t n = ptrs_jusqua_cible(c->z, c->base + 8, 8);   /* 8 listes dans les données (4 lues)
                                                             * EN: 8 lists in the data (4 read) */
    if (n) RES_ARR(r, R3LT_float_P, n);
}
static void radiosity_tables(const r3l_rctx *c, r3l_res *r)
{
    if (r3l_inptr(c->z, c->base + 8)) RES_ARR(r, R3LT_ISI_tdstISI_P, ptrs_jusqua_cible(c->z, c->base + 8, 10));
}
static void uv_tripled(const r3l_rctx *c, r3l_res *r)
{
    RES_ARR(r, R3LT_GEO_tdstTripledIndex, max0(r3l_h16(c->z, c->base + 4)) * max0(r3l_h16(c->z, c->base + 8)));
}
static void apad1c(const r3l_rctx *c, r3l_res *r)
{
    int64_t x = r3l_fld(c->z, c->base, R3LF_GEO_tdstElementIndexedTriangles__xNbFaces);
    RES_ARR(r, R3LT_short, 3 * max0(x - (x >= 0x8000 ? 0x10000 : 0)));
}
static void strip_uvs(const r3l_rctx *c, r3l_res *r)
{
    RES_ARR(r, R3LT_short, max0(r3l_h16(c->z, c->base + 0x32)) * max0(r3l_h16(c->z, c->base + 8)));
}
static void col_elements(const r3l_rctx *c, r3l_res *r)
{
    int32_t n = r3l_h16(c->z, c->base + 2), i, t0 = 0, same = 1;
    uint32_t tl;
    if (n <= 0 || !r3l_inptr(c->z, c->base + 0x0c)) return;
    tl = r3l_w(c->z, c->base + 0x0c);
    for (i = 0; i < n; i++) {
        int32_t t = r3l_h16(c->z, tl + 2 * i);
        uint16_t ty = t == 1 ? R3LT_COL_tdstElementIndexedTriangles_P : t == 7 ? R3LT_COL_tdstElementSpheres_P
                    : t == 8 ? R3LT_COL_tdstElementAlignedBoxes_P : 0;
        if (i == 0) t0 = t; else if (t != t0) same = 0;
        c->z->list_scratch[i] = ty;
    }
    if (same && c->z->list_scratch[0]) { RES_ARR(r, c->z->list_scratch[0], n); return; }
    r->kind = R3L_RES_LIST; r->list = c->z->list_scratch; r->nlist = n;
}
static int64_t col_nb_edges(const r3l_rctx *c)
{
    int32_t nf = r3l_h16(c->z, c->base + 0x0c), i, m = 0; uint32_t a;
    if (nf <= 0 || !r3l_inptr(c->z, c->base + 0x14)) return 0;
    a = r3l_w(c->z, c->base + 0x14);
    for (i = 0; i < 3 * nf; i++) { int32_t v = r3l_h16(c->z, a + 2 * i); if (i == 0 || v > m) m = v; }
    return (int64_t)m + 1;
}
static void col_edges(const r3l_rctx *c, r3l_res *r)
{
    RES_ARR(r, c->param ? R3LT_float : R3LT_MTH3D_tdstVector, col_nb_edges(c));
}
static uint32_t octree_list_len(r3l_zone *z, uint32_t a)    /* _octree_list_len */
{
    uint32_t n = r3l_u16(z, a), k = 2, i;
    for (i = 0; i < 2 * n; i++) k += r3l_b(z, a + k) < 128 ? 1 : 2;
    return k;
}
static void octree_faces(const r3l_rctx *c, r3l_res *r)
{
    if (r3l_inptr(c->z, c->base + 0x1c)) RES_ARR(r, R3LT_unsigned_char, octree_list_len(c->z, r3l_w(c->z, c->base + 0x1c)));
}
static void octree_bases(const r3l_rctx *c, r3l_res *r)    /* _octree_bases : parcours des nœuds depuis la racine
                                                            * EN: _octree_bases: walk of the nodes from the root */
{
    uint32_t *pile, *vus, np = 0, nv = 0, cap = 1024, i, j;
    int32_t m = -1;
    if (!r3l_inptr(c->z, c->base + 8) || !r3l_inptr(c->z, c->base)) return;
    pile = malloc(cap * 4); vus = malloc(cap * 4);
    pile[np++] = r3l_w(c->z, c->base);
    while (np) {
        uint32_t nd = pile[--np], dup = 0;
        for (j = 0; j < nv; j++) if (vus[j] == nd) { dup = 1; break; }
        if (dup || nv > 100000) continue;
        if (nv + 1 > cap || np + 8 > cap) { cap *= 2; pile = realloc(pile, cap * 4); vus = realloc(vus, cap * 4); }
        vus[nv++] = nd;
        if (r3l_inptr(c->z, nd + 0x18)) {
            uint32_t cl = r3l_w(c->z, nd + 0x18);
            for (i = 0; i < 8; i++) if (r3l_inptr(c->z, cl + 4 * i)) pile[np++] = r3l_w(c->z, cl + 4 * i);
        }
        if (r3l_inptr(c->z, nd + 0x1c)) {
            uint32_t a = r3l_w(c->z, nd + 0x1c), n = r3l_u16(c->z, a), k = 2, f;
            for (f = 0; f < 2 * n; f++) {
                int32_t v = (int32_t)r3l_b(c->z, a + k);
                if (v < 128) k += 1;
                else { v = ((v << 8) | (int32_t)r3l_b(c->z, a + k + 1)) & 0x7fff; k += 2; }
                if (f % 2 == 0 && v > m) m = v;
            }
        }
    }
    free(pile); free(vus);
    if (m >= 0) RES_ARR(r, R3LT_unsigned_short, (int64_t)m + 1);
}
static void union_secteur(const r3l_rctx *c, r3l_res *r)   /* _union_secteur : union anonyme selon son décalage
                                                            * EN: _union_secteur: anonymous union according to its
                                                            * offset */
{
    switch (c->fo) {
    case 0x30: case 0x3c: RES_TYPE(r, R3LT_SECT_tdstAnchorOfSectorInteractions); break;
    case 0x48: RES_TYPE(r, R3LT_SECT_tdstAnchorOfSoundInteractions); break;
    case 0x54: RES_TYPE(r, R3LT_SECT_tdstAnchorOfSoundEvents); break;
    }                                     /* +0xa0 (lMusicEvent / hMusicEvent) : aucune annotation
                                           * EN: +0xa0 (lMusicEvent / hMusicEvent): no annotation */
}

/* ---- schema/ia.py --------------------------------------------------------------------------------------------- */
static int64_t nb_nodes(const r3l_rctx *c)
{
    uint32_t v = r3l_w(c->z, c->base); int64_t n = 0;
    while ((uint64_t)v + 8 * n + 8 <= c->z->n && n < 100000) {
        n++;
        if (r3l_b(c->z, (uint32_t)(v + 8 * (n - 1) + 7)) == 8) return n;
    }
    return 1;
}
static void node_param(const r3l_rctx *c, r3l_res *r)
{
    uint32_t t = r3l_b(c->z, c->base + 7);
    if (t < 64 && r3l_node_param[t]) RES_TYPE(r, r3l_node_param[t]);
}

typedef struct champ { uint32_t o; uint16_t t; } champ;
static int dv_cmp(const void *a, const void *b)
{
    const r3l_dsgvar *x = a, *y = b;
    if (x->off != y->off) return x->off < y->off ? -1 : 1;
    return x->tid < y->tid ? -1 : x->tid > y->tid;
}
/* _champs_dsg puis _sous_champs : variables pointeurs d'un tampon (zone courante) d'après le tdstDsgVar (zone zd)
 * EN: _champs_dsg then _sous_champs: pointer variables of a buffer (current zone) from the tdstDsgVar (zone zd) */
static void champs_dsg(r3l_zone *z, uint32_t buf, const r3l_view *zd, uint32_t dsgvar, uint32_t label)
{
    uint32_t info = r3l_vw(zd, dsgvar + 4), n = r3l_vb(zd, dsgvar + 12), i, nv = 0, nc = 0, k;
    r3l_dsgvar *vars = malloc((n ? n : 1) * sizeof *vars);
    champ *ch; size_t cap = 64;
    for (i = 0; i < n; i++)
        if ((uint64_t)info + 16 * i + 8 <= zd->n) { vars[nv].off = r3l_vw(zd, info + 16 * i); vars[nv].tid = r3l_vw(zd, info + 16 * i + 4); nv++; }
    qsort(vars, nv, sizeof *vars, dv_cmp);
    r3l_dsgbuf_set(z, buf, vars, nv);
    free(vars);
    ch = malloc(cap * sizeof *ch);
    for (i = 0; i < n; i++) {
        uint32_t off, tid;
        if ((uint64_t)info + 16 * i + 8 > zd->n) break;
        off = r3l_vw(zd, info + 16 * i); tid = r3l_vw(zd, info + 16 * i + 4);
        if ((uint64_t)buf + off + 8 > z->n) continue;
        if (nc + 260 > cap) { cap *= 2; ch = realloc(ch, cap * sizeof *ch); }
        if (tid < 64 && r3l_dsg_ptr[tid]) { ch[nc].o = off; ch[nc].t = r3l_dsg_ptr[tid]; nc++; }
        else if (tid == 9) { ch[nc].o = off; ch[nc].t = R3LT_tdstList; nc++; }
        else if (tid >= 24 && tid <= 34) {
            uint32_t et = r3l_w(z, buf + off), ne = r3l_b(z, buf + off + 4);
            if (et < 64 && r3l_dsg_ptr[et])
                for (k = 0; k < ne; k++) { ch[nc].o = off + 8 + 4 * k; ch[nc].t = r3l_dsg_ptr[et]; nc++; }
        }
    }
    for (i = 0; i < nc; i++)
        if ((uint64_t)buf + ch[i].o + 4 <= z->n) r3l_walk_field(z, buf + ch[i].o, ch[i].t, r3l_ctxk(label), -1, 0);
    free(ch);
}
static void dsg_default(const r3l_rctx *c, r3l_res *r)
{
    r3l_zone *z = c->z;
    if (r3l_ptrzone(z, c->base) == z->id) {
        r3l_view cur = {z->buf, z->n, z->be};
        champs_dsg(z, r3l_w(z, c->base), &cur, c->base, R3L_CTX_DSG_DEF);
    }
    RES_TYPE(r, R3LT_char_P);
}
static void dsgmem_buf(const r3l_rctx *c, r3l_res *r)      /* param 1 : p_cDsgMemBuffer, 0 : p_cDsgMemBufferInit
                                                            * EN: param 1: p_cDsgMemBuffer, 0: p_cDsgMemBufferInit */
{
    r3l_zone *z = c->z; uint32_t o = c->base + (c->param ? 8 : 4); r3l_view z1, z2;
    RES_TYPE(r, R3LT_char_P);
    if (!r3l_zone_de(z, c->base, &z1) || r3l_ptrzone(z, o) != z->id) return;
    {
        uint32_t pp = r3l_w(z, c->base);
        if (z1.a == z->buf) { if (!r3l_zone_de(z, pp, &z2)) return; }
        else z2 = z1;
        champs_dsg(z, r3l_w(z, o), &z2, r3l_vw(&z1, pp), c->param ? R3L_CTX_DSG_BUF : R3L_CTX_DSG_BUFINIT);
    }
}
static void ipt_keywords(const r3l_rctx *c, r3l_res *r)
{
    r3l_zone *z = c->z;
    uint32_t n = r3l_fld(z, c->base, R3LF_IPT_tdstEntryElement__ulNumberOfKeyWordElement), i;
    if (r3l_ptrzone(z, c->base + 4) == z->id && n > 0 && n < 4096) {
        uint32_t v = r3l_w(z, c->base + 4);
        for (i = 0; i + 1 < n; i++) {
            uint32_t code = r3l_u16(z, v + 12 * i);
            if ((code & 0xff00) == 0xf000 && r3l_ipt_action_kw[code & 0xff]) {
                uint32_t a = v + 12 * (i + 1);
                if ((uint64_t)a + 4 <= z->n) r3l_walk_field(z, a, R3LT_IPT_tdstEntryElement_P, r3l_ctxk(R3L_CTX_IPT_ACTION), -1, 0);
                if ((uint64_t)a + 8 <= z->n) r3l_walk_field(z, a + 4, R3LT_IPT_tdstEntryElement_P, r3l_ctxk(R3L_CTX_IPT_ACTION), -1, 0);
            }
        }
    }
    RES_ARR(r, R3LT_IPT_tdstKeyWordElement, n);
}
/* _ipt_keywords appelle _sous_champs après avoir parcouru tous les mots-clés : même ordre ci-dessus (un champ
 * après l'autre, dans l'ordre des mots-clés).
 * EN: _ipt_keywords calls _sous_champs after walking all the keywords: same order above (one field after the other,
 * in keyword order). */

static int64_t dsgvar_at(r3l_zone *z, uint32_t o)        /* _dsgvar_at : -1 si inconnu
                                                          * EN: _dsgvar_at: -1 if unknown */
{
    int tz = r3l_ptrzone(z, o), have; uint32_t v; r3l_view zv; const r3l_vec *bufs; size_t b; uint32_t i;
    if (tz < 0) return -1;
    v = r3l_w(z, o); have = r3l_zone_de(z, o, &zv);
    if (tz == z->id) bufs = r3l_dsgbufs_of(z);
    else if (tz == R3L_ZONE_FIX && z->w->z[R3L_ZONE_FIX]) bufs = r3l_dsgbufs_of(z->w->z[R3L_ZONE_FIX]);
    else return -1;
    for (b = 0; b < bufs->n; b++) {
        const r3l_dsgbuf *B = &((const r3l_dsgbuf *)bufs->p)[b];
        for (i = 0; i < B->nvars; i++) {
            uint64_t s = (uint64_t)B->buf + B->vars[i].off;
            uint32_t tid = B->vars[i].tid;
            if (s == v) return tid;
            if (tid >= 24 && tid <= 34 && have && s + 8 <= v && (v - s - 8) % 4 == 0
                && v < s + 8 + 4 * (uint64_t)r3l_vb(&zv, (uint32_t)s + 4))
                return r3l_vw(&zv, (uint32_t)s);
        }
    }
    return -1;
}
static int sai_array(const r3l_rctx *c, r3l_res *r)
{
    uint32_t n = r3l_w(c->z, c->base + 12); int i; int64_t tid;
    for (i = 0; i < r3l_nsai_array; i++) if (r3l_sai_array_size[i] == n) { RES_ARR(r, r3l_sai_array_type[i], 1); return 1; }
    tid = dsgvar_at(c->z, c->base + 4);
    if (tid < 0) return 0;
    if (tid < 64 && r3l_dsg_ptr[tid]) { if (n == 4) { RES_ARR(r, r3l_dsg_ptr[tid], 1); return 1; } return 0; }
    if (tid == 8 && n == 12) { RES_ARR(r, R3LT_MTH3D_tdstVector, 1); return 1; }
    if (n == 1) { RES_ARR(r, R3LT_unsigned_char, 1); return 1; }
    if (n == 2) { RES_ARR(r, R3LT_unsigned_short, 1); return 1; }
    if (n == 4) { RES_ARR(r, R3LT_unsigned_int, 1); return 1; }
    return 0;
}
static void sai_data(const r3l_rctx *c, r3l_res *r)
{
    uint32_t t = r3l_u16(c->z, c->base + 16) & 0xfc00;
    switch (t) {
    case 0x5000: if (!sai_array(c, r)) RES_TYPE(r, R3LT_void_P); break;
    case 0x1000: case 0x8000: RES_TYPE(r, R3LT_unsigned_char_P); break;
    case 0x2000: RES_TYPE(r, R3LT_unsigned_short_P); break;
    case 0x3000: RES_TYPE(r, R3LT_float_P); break;
    case 0x4000: RES_ARR(r, R3LT_unsigned_int, 2); break;
    case 0x7000: RES_ARR(r, R3LT_void_P, 1); break;
    default: RES_TYPE(r, R3LT_void_P); break;
    }
}
static void sai_value(const r3l_rctx *c, r3l_res *r)
{
    uint32_t t = r3l_u16(c->z, c->base + 16) & 0xfc00;
    if (t == 0x5000) { if (!sai_array(c, r)) RES_TYPE(r, R3LT_void_P); }
    else if (t == 0x7000) RES_TYPE(r, R3LT_void_P);
}
static uint16_t idcard(r3l_zone *z, uint32_t o)
{
    r3l_view v;
    if (r3l_zone_de(z, o, &v) && r3l_vw(&v, r3l_w(z, o)) == 1) return R3LT_DNM_tdstMecBaseIdCard_P;
    return R3LT_void_P;
}
static void idcard_dnm(const r3l_rctx *c, r3l_res *r)
{
    if (r3l_ptrzone(c->z, c->base + 4) == c->z->id) RES_TYPE(r, idcard(c->z, c->base + 4));
}
static void idcard_state(const r3l_rctx *c, r3l_res *r)
{
    if (r3l_inptr(c->z, c->base + 36)) RES_TYPE(r, idcard(c->z, c->base + 36));
}

const r3l_rule_fn r3l_rules[R3L_NFNS] = {
    [R3L_FN_linked_object] = linked_object, [R3L_FN_objects_table_target] = objects_table_target,
    [R3L_FN_radiosity_tables] = radiosity_tables, [R3L_FN_vertex_transparency] = vertex_transparency,
    [R3L_FN_uv_tripled] = uv_tripled, [R3L_FN_apad1c] = apad1c, [R3L_FN_strip_uvs] = strip_uvs,
    [R3L_FN_col_elements] = col_elements, [R3L_FN_col_edges] = col_edges, [R3L_FN_union_secteur] = union_secteur,
    [R3L_FN_node_param] = node_param, [R3L_FN_dsg_default] = dsg_default, [R3L_FN_dsgmem_buf] = dsgmem_buf,
    [R3L_FN_idcard_dnm] = idcard_dnm, [R3L_FN_idcard_state] = idcard_state, [R3L_FN_ipt_keywords] = ipt_keywords,
    [R3L_FN_sai_data] = sai_data, [R3L_FN_sai_value] = sai_value, [R3L_FN_cine_actor_union] = cine_actor_union,
    [R3L_FN_visualset_lods] = visualset_lods, [R3L_FN_octree_faces] = octree_faces, [R3L_FN_octree_bases] = octree_bases,
};
const r3l_count_fn r3l_count_rules[R3L_NFNS] = { [R3L_FN_nb_nodes] = nb_nodes };

/* ---- racines : lectures au curseur (walk.py) ------------------------------------------------------------------
 * EN: ---- roots: cursor reads (walk.py)
 * ---------------------------------------------------------------------------- */
/* tailles de PLD_g_stBinaryInfo (valeurs Mac, relevées dans l'instantané ; identiques sur PC d'après walk.py)
 * EN: sizes of PLD_g_stBinaryInfo (Mac values, read in the snapshot; identical on PC according to walk.py) */
#define BI_FON 20
#define BI_IPT 6876
#define BI_DEBUG 256
#define BI_RND 220
#define BI_FONT 4786
#define BI_VID 24
#define BI_CHAR 1
#define BI_SLOT 20
#define BI_ALWAYS 28
#define BI_OBJTYPE 36
#define BI_ANCHOR 12
#define BI_SAI 8
#define BI_MATRIX 84

static void root(r3l_zone *z, uint32_t off, uint16_t t, int64_t count)
{
    r3l_root *r = r3l_vec_push(&z->roots); r->off = off; r->type = t; r->count = count;
}
static uint32_t sc_(r3l_zone *z, uint32_t c, uint16_t t, int64_t n)      /* walk._sc ; n < -1 : sans compte
                                                                          * EN: walk._sc; n < -1: without a count */
{
    if (n == -1) { root(z, c, t, -1); return r3l_types[t].size32; }
    if (n <= 0) return 0;
    root(z, c, t, n); return (uint32_t)(r3l_types[t].size32 * n);
}
#define SC1(z, c, t) sc_(z, c, t, -1)
static void arr_(r3l_zone *z, uint32_t c, uint16_t et, int64_t n)       /* walk._arr */
{
    uint32_t v, es; int64_t i;
    if (!r3l_inptr(z, c)) return;
    r3l_claim_root(z, c);
    if (r3l_types[et].kind == R3L_SC) *(uint64_t *)r3l_vec_push(&z->scarr) = ((uint64_t)c << 16) | et;
    if (r3l_ptrzone(z, c) != z->id) return;
    v = r3l_w(z, c); es = r3l_types[et].size32;
    if (r3l_types[et].kind == R3L_SC) { if (n > 0) root(z, v, et, n); return; }
    for (i = 0; i < n; i++) root(z, (uint32_t)(v + i * es), et, -1);
}

static void banks(r3l_zone *z)
{
    int b;
    for (b = 0; b < z->nbanks; b++) {
        uint32_t ab = z->banks[b][0], cnt = z->banks[b][2], v, o, i;
        if (!r3l_inptr(z, ab)) continue;
        v = r3l_w(z, ab); o = v + BI_SLOT * 13 * cnt;
        for (i = 0; i < 13 * cnt; i++) {
            root(z, v + 20 * i, R3LT_PLD_tdstAnimSlot, -1);
            if (r3l_w(z, v + 20 * i + 8) != 0) {
                uint32_t n = r3l_w(z, v + 20 * i + 4);
                if (i % 13 == 10) root(z, o, r3l_a3d_slot_p[10], -1);
                else arr_(z, o, r3l_a3d_slot[i % 13], n);
                o += 4;
            }
        }
    }
}

void r3l_roots_fix(r3l_zone *z)
{
    uint32_t c, nlev, ndemo, nlang, nt, nk = 0, nobj, nsnd, fs, nf, nm, i, ab;
    root(z, 0x44, R3LT_MAT_tdstTransformation_P, -1);
    sc_(z, 0, R3LT_unsigned_int, 4); sc_(z, 0x10, R3LT_char, 44); sc_(z, 0x3c, R3LT_unsigned_int, 2);
    c = 0x48;
    root(z, c, R3LT_FON_tdstGeneral, -1); c += BI_FON;
    nlev = r3l_w(z, c); ndemo = r3l_w(z, c + 4); c += sc_(z, c, R3LT_unsigned_int, 2);
    c += sc_(z, c, R3LT_char, (int64_t)BI_CHAR * (2 * (int64_t)ndemo * 12 + (int64_t)nlev * 30 + 3 * 30));
    c += sc_(z, c, R3LT_unsigned_char, 4 - (c & 3));
    nlang = r3l_w(z, c); c += SC1(z, c, R3LT_unsigned_int);
    arr_(z, c, R3LT_GAM_tdstLanguage, nlang); c += 4;
    nt = r3l_w(z, c); c += SC1(z, c, R3LT_unsigned_int);
    for (i = 0; i < nt; i++) { root(z, c, R3LT_GLI_tdstTexture__P, -1); c += 4; }
    c += sc_(z, c, R3LT_unsigned_int, nt);
    root(z, c, R3LT_IPT_tdstInput, -1); c += BI_IPT;
    if (r3l_ptrzone(z, c) == z->id)                      /* IPT_g_d_stKeyNames : fin uwKey = 0xFFFF, comprise
                                                          * EN: IPT_g_d_stKeyNames: end uwKey = 0xFFFF, included */
        while (r3l_u16(z, r3l_w(z, c) + 12 * nk) != 0xFFFF && r3l_w(z, c) + 12 * nk < z->n) nk++;
    arr_(z, c, R3LT_IPT_tdstKeyName, nk + 1); c += 4;
    for (i = 0; i < BI_DEBUG / 4; i++) { root(z, c, R3LT_IPT_tdstEntryElement_P, -1); c += 4; }
    nobj = r3l_w(z, c); c += SC1(z, c, R3LT_unsigned_int);
    for (i = 0; i < nobj; i++) { root(z, c, R3LT_ROOT_ENGINE_OBJECT_P, -1); c += 4; }
    root(z, c, R3LT_RND_tdstRandomStructure, -1); c += BI_RND;
    nsnd = r3l_w(z, c); c += SC1(z, c, R3LT_unsigned_int);
    z->snd_root = c;
    arr_(z, c, R3LT_unsigned_int, nsnd); c += 4;              /* PLD_g_d_ulFixSoundEventOffsets */
    fs = r3l_b(z, c); nf = r3l_b(z, c + 1); c += sc_(z, c, R3LT_unsigned_char, 2);
    for (i = 0; i < nf; i++) { root(z, c, R3LT_TXT_tdstFont, -1); c += BI_FONT; }
    if (c & 3) c += sc_(z, c, R3LT_unsigned_char, 4 - (c & 3));
    for (i = 0; i < fs; i++) { root(z, c, R3LT_GLI_tdstTexture__P, -1); c += 4; }
    root(z, c, R3LT_VID_tdstVideoList, -1); c += BI_VID;
    nm = r3l_w(z, c); c += SC1(z, c, R3LT_unsigned_int);
    for (i = 0; i < nm; i++) { root(z, c, R3LT_AI_tdstMusicMarkerSlot, -1); c += 40; }
    c += sc_(z, c, R3LT_int, 131);
    for (i = 0; i < 4 + 35; i++) { root(z, c, R3LT_GLI_tdstMaterial__P, -1); c += 4; }
    ab = c; root(z, c, R3LT_PLD_tdstAnimSlot_P, -1); c += 4;
    z->dirend = c;
    z->banks[0][0] = ab; z->banks[0][1] = 0; z->banks[0][2] = 1; z->nbanks = 1;
    banks(z);
}

void r3l_roots_level(r3l_zone *z, const r3l_zone *fix)
{
    uint32_t c, n, i, nm, nfc, ab; int has = z->has_transition;
    c = SC1(z, 0, R3LT_PLD_tdstLevelHeader);
    c += sc_(z, c, R3LT_char, (int64_t)BI_CHAR * z->w->level_path);
    c += SC1(z, c, R3LT_unsigned_int);
    n = r3l_w(z, c); c += SC1(z, c, R3LT_unsigned_int);
    for (i = 0; (int64_t)i < 1024 - (int64_t)n; i++) { root(z, c, R3LT_GLI_tdstTexture__P, -1); c += 4; }
    c += sc_(z, c, R3LT_unsigned_int, 1024 - (int64_t)n);
    if (!has) { root(z, c, R3LT_GLI_tdstTexture__P, -1); c += 4; root(z, c, R3LT_GLI_tdstTexture__P, -1); c += 4; }
    root(z, c, R3LT_PLD_tdstLevelWorlds, -1); c += 20;
    root(z, c, R3LT_GAM_tdstSubMapPosition_P, -1); c += 4;
    root(z, c, R3LT_tdstAlways, -1); c += BI_ALWAYS;
    root(z, c, R3LT_tdstObjectType, -1); c += BI_OBJTYPE;
    root(z, c, R3LT_PLD_tdstLevelCharacters, -1); c += 16;
    if (!has) { arr_(z, c, R3LT_tdstViewportManagement, 5); c += 4; }
    root(z, c, R3LT_tdstNodeCameraList, -1); c += BI_ANCHOR;
    root(z, c, R3LT_tdstAnchorToFamilyList, -1); c += BI_ANCHOR;
    root(z, c, R3LT_tdstAnchorToAlwaysActiveCharacter, -1); c += BI_ANCHOR;
    if (!has) { root(z, c, R3LT_tdstAnchorToNodeMainCharacter, -1); c += BI_ANCHOR; }
    root(z, c, R3LT_HIE_tdstSuperObject_P, -1); c += 4;
    z->named_levelmisc = c;
    root(z, c, R3LT_PLD_tdstLevelMisc, -1); c += 52;
    root(z, c, R3LT_SAI_tdstInternalStructure, -1); c += BI_SAI;
    if (!has) { root(z, c, R3LT_PLD_tdstLevelTransitionObjects, -1); c += 16; }
    nm = r3l_w(z, c); c += SC1(z, c, R3LT_unsigned_int);
    arr_(z, c, R3LT_GLI_tdstMaterial__P, nm); c += 4;
    root(z, c, R3LT_DEMO_tdstSOList_P, -1); c += 4;
    nfc = r3l_w(z, c); c += SC1(z, c, R3LT_unsigned_int);
    for (i = 0; i < nfc; i++) {
        root(z, c, R3LT_HIE_tdstSuperObject_P, -1); c += 4;
        root(z, c, R3LT_MAT_tdstTransformation, -1); c += BI_MATRIX;
        root(z, c, R3LT_PLD_tdstFixCharacterTail, -1); c += 8;
    }
    ab = c; root(z, c, R3LT_PLD_tdstAnimSlot_P, -1); c += 4;
    r3l_fix_slot_roots(z, z, fix, R3L_ZONE_LEVEL);
    z->dirend = c;
    z->banks[0][0] = ab; z->banks[0][1] = 1; z->banks[0][2] = 4; z->nbanks = 1;
    banks(z);
}

void r3l_roots_transit(r3l_zone *z, const r3l_zone *level, const r3l_zone *fix)
{
    uint32_t c = 0; size_t k;
    arr_(z, c, R3LT_tdstViewportManagement, 5); c += 4;
    root(z, c, R3LT_tdstAnchorToNodeMainCharacter, -1); c += BI_ANCHOR;
    root(z, c, R3LT_PLD_tdstTransitionWorlds, -1); c += 24;
    root(z, c, R3LT_PLD_tdstTransitionObjects, -1); c += 16;
    r3l_fix_slot_roots(z, level, fix, R3L_ZONE_TRANSIT);
    for (k = 0; k < level->extroots.n; k++) {                  /* _ext_in(v, t, n, 'niveau:' + ctx) */
        const r3l_extroot *e = &((const r3l_extroot *)level->extroots.p)[k];
        int64_t n = e->n < 0 ? r3l_ptrrun(z, e->v) : e->n, i;
        uint32_t es = r3l_types[e->type].size32;
        r3l_ctx cx = e->ctx; cx.pre |= R3L_PRE_NIVEAU;
        for (i = 0; i < (es ? n : 1); i++)
            if ((uint64_t)e->v + i * es < z->n) {
                r3l_xroot *x = r3l_vec_push(&z->xroots);
                x->off = (uint32_t)(e->v + i * es); x->type = e->type; x->ctx = cx;
            }
    }
    z->dirend = c; z->nbanks = 0;
}

/* walk.fix_slot_roots : racines de la zone `target` données par les pointeurs externes du niveau écrits dans le
 * FIXE ; type de la cible = type du champ pointeur du fixe qui reçoit le mot (relevés pendant le parcours du fixe),
 * dans l'ordre des couples (contexte, type) triés comme des chaînes.
 * EN: walk.fix_slot_roots: roots of zone `target` given by the level's external pointers written into the FIX; type
 * of the target = type of the pointer field of the fix that receives the word (recorded during the walk of the
 * fix), in the order of the (context, type) pairs sorted as strings. */
typedef struct sr { char k[256]; const char *t; uint16_t ty; r3l_ctx ctx; } sr;
static int sr_cmp(const void *a, const void *b)
{
    const sr *x = a, *y = b; int c = strcmp(x->k, y->k);
    return c ? c : strcmp(x->t, y->t);
}
void r3l_fix_slot_roots(r3l_zone *z, const r3l_zone *src, const r3l_zone *fix, int target)
{
    uint32_t i;
    const r3l_slotrec *recs = fix->slotrecs.p; size_t nr = fix->slotrecs.n;
    for (i = 0; i < src->next; i++) {
        uint32_t o = src->ext[i][0], to = src->ext[i][2];
        size_t lo = 0, hi = nr, a, m = 0, j;
        sr *l;
        if (src->ext[i][1] != 0 || src->ext[i][3] != (uint32_t)target) continue;
        while (lo < hi) { size_t md = (lo + hi) / 2; if (recs[md].off < o) lo = md + 1; else hi = md; }
        for (a = lo; a < nr && recs[a].off == o; a++) m++;
        if (!m) continue;
        l = malloc(m * sizeof *l);
        for (j = 0; j < m; j++) {
            r3l_ctx_str(recs[lo + j].ctx, l[j].k, sizeof l[j].k);
            l[j].ty = recs[lo + j].type; l[j].t = R3L_TNAME(l[j].ty); l[j].ctx = recs[lo + j].ctx;
        }
        qsort(l, m, sizeof *l, sr_cmp);
        for (j = 0; j < m; j++) {
            r3l_xroot *x;
            if (j && !sr_cmp(&l[j], &l[j - 1])) continue;        /* ensemble | EN: set */
            x = r3l_vec_push(&z->xroots);
            x->off = to; x->type = r3l_types[l[j].ty].ref; x->ctx = l[j].ctx; x->ctx.pre |= R3L_PRE_FIXEXT;
        }
        free(l);
    }
}
