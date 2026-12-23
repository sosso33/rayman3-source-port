/*
 * r3_loader_int.h — interne au chargeur natif : format des tables générées (r3_loader_tables_<cible>.c,
 * tools/loader/gen_loader.py), état d'une zone, fonctions du moteur offertes aux règles écrites à la main
 * (r3_loader_rules.c).
 *
 * EN: r3_loader_int.h — internal to the native loader: format of the generated tables
 * (r3_loader_tables_<cible>.c, tools/loader/gen_loader.py), state of a zone, engine functions offered to the
 * hand-written rules (r3_loader_rules.c).
 */
#ifndef R3_LOADER_INT_H
#define R3_LOADER_INT_H

#include <stdint.h>
#include <stddef.h>
#include "r3_loader.h"
#include "r3_loader_tables.h"

/* ---- tables générées -------------------------------------------------------------------------------------------
 * EN: ---- generated tables
 * ------------------------------------------------------------------------------------------ */
enum { R3L_VOID = 0, R3L_SC, R3L_PTR, R3L_REC, R3L_ARR };
#define R3L_TF_SIGNED     0x01   /* scalaire signé (élargi avec son signe) | EN: signed scalar (sign-extended) */
#define R3L_TF_TYPED      0x02   /* pointeur suivi par le parcours (cible ni void ni fonction)
                                  * EN: pointer followed by the walk (target neither void nor function) */
#define R3L_TF_PP         0x04   /* pointeur vers un pointeur (T ** : tableau de mots relogés)
                                  * EN: pointer to a pointer (T **: array of relocated words) */
#define R3L_TF_PREC_UNK   0x08   /* pointeur vers une structure sans disposition
                                  * EN: pointer to a structure without a layout */
#define R3L_TF_UNION      0x10
#define R3L_TF_FNTYPE     0x20   /* type fonction (« (*)(…) ») | EN: function type ("(*)(…)") */
#define R3L_TF_SLOTROOT   0x40   /* pointeur dont la cible donne une racine (walk.fix_slot_roots)
                                  * EN: pointer whose target gives a root (walk.fix_slot_roots) */

typedef struct r3l_type {
    uint32_t name;          /* dans r3l_strings | EN: in r3l_strings */
    uint8_t kind;           /* R3L_SC, R3L_PTR, R3L_REC, R3L_ARR, R3L_VOID */
    uint8_t flags;          /* R3L_TF_* */
    uint16_t ref;           /* PTR : type visé (0 : fonction) ; ARR : élément ; REC : enregistrement
                             * EN: PTR: targeted type (0: function); ARR: element; REC: record */
    uint32_t count;         /* ARR : nombre d'éléments | EN: ARR: number of elements */
    uint32_t size32, sizeN; /* tailles dans le fichier (32 bits) et natives | EN: file (32-bit) and native sizes */
    uint16_t alignN;
} r3l_type;

#define R3L_RF_INL   0x01   /* disposition 32 bits connue (visitée) | EN: 32-bit layout known (visited) */
#define R3L_RF_INN   0x02   /* disposition native connue | EN: native layout known */
#define R3L_RF_NEED  0x04   /* dispositions différentes : instance recopiée dans l'arène
                             * EN: different layouts: instance copied into the arena */
#define R3L_RF_UNION 0x08
typedef struct r3l_rec {
    uint32_t name;
    uint16_t type;          /* type « struct X » | EN: type "struct X" */
    uint8_t flags;
    uint32_t size32, sizeN;
    uint16_t alignN;
    uint32_t first, nfields;
    uint32_t vlen;          /* contrôle de forme : l'instance doit tenir dans la zone jusqu'ici
                             * EN: shape check: the instance must fit in the zone up to here */
} r3l_rec;

#define R3L_FF_BITFIELD 0x01
#define R3L_FF_UNKNAME  0x02   /* nom de champ inconnu (aUnknown, aPad…) | EN: unknown field name (aUnknown, aPad…) */
#define R3L_FF_UNKBYTES 0x04   /* champ inconnu d'octets : recopié et retourné par mot de 4
                                * EN: unknown byte field: copied and byte-swapped by 4-byte words */
#define R3L_FF_GEOLIST  0x08   /* GEO_tdstGeometricObject.d_stListOfElements (walk.visit) */
typedef struct r3l_field {
    uint32_t name;
    uint16_t rec;
    uint32_t o32, oN;
    uint16_t t32, tN;
    uint16_t flags;
    int16_t ann;            /* annotation du schéma (r3l_anns), -1 : aucune
                             * EN: schema annotation (r3l_anns), -1: none */
    int16_t sent;           /* sentinelles admises (r3l_sentinels), 0 : aucune
                             * EN: allowed sentinels (r3l_sentinels), 0: none */
    int32_t cf_off;         /* compte voisin (heuristique de walk.countfield), -1 : aucun
                             * EN: neighboring count (heuristic of walk.countfield), -1: none */
    uint8_t cf_size;
} r3l_field;

enum { R3L_ANN_TYPE = 1, R3L_ANN_ARR, R3L_ANN_FN, R3L_ANN_DNM };
enum { R3L_CNT_CONST = 1, R3L_CNT_FIELDS, R3L_CNT_FN };
typedef struct r3l_count {
    uint8_t kind;
    uint8_t signbits;       /* lecture signée sur 8, 16 ou 32 bits (0 : non signée)
                             * EN: signed read on 8, 16 or 32 bits (0: unsigned) */
    int32_t off[2];         /* champs lus (décalage dans l'instance, -1 : aucun) ; la longueur est leur somme
                             * EN: fields read (offset in the instance, -1: none); the length is their sum */
    uint8_t size[2];
    uint8_t clamp;          /* max(0, …) */
    int32_t factor;         /* multiplicateur ; CONST : la longueur | EN: multiplier; CONST: the length */
    int16_t fn;             /* CNT_FN : règle | EN: CNT_FN: rule */
} r3l_count;
typedef struct r3l_ann {
    uint8_t kind;
    uint16_t type;          /* TYPE : type réel ; ARR : type des éléments ; DNM : type déclaré du champ
                             * EN: TYPE: actual type; ARR: type of the elements; DNM: declared type of the field */
    int16_t fn;             /* FN : règle | EN: FN: rule */
    int32_t param;          /* FN : paramètre ; DNM : fin du bloc | EN: FN: parameter; DNM: end of the block */
    r3l_count cnt;          /* ARR */
} r3l_ann;

extern const char r3l_strings[];
extern const r3l_type r3l_types[R3L_NTYPES];
extern const r3l_rec r3l_recs[R3L_NRECS];
extern const r3l_field r3l_fields[R3L_NFIELDS];
extern const r3l_ann r3l_anns[R3L_NANNS];
extern const uint32_t r3l_sentinels[][2];
extern const uint16_t r3l_node_param[64], r3l_dsg_ptr[64], r3l_geo_elt[16], r3l_a3d_slot[13], r3l_a3d_slot_p[13];
extern const uint32_t r3l_sai_array_size[];
extern const uint16_t r3l_sai_array_type[];
extern const int r3l_nsai_array;
extern const uint8_t r3l_ipt_action_kw[256];

#define R3L_TNAME(t) (r3l_strings + r3l_types[t].name)

/* ---- contexte d'un champ (chaîne « ctx » de walk.py, gardée sous forme compacte) -------------------------------
 * EN: ---- context of a field ("ctx" string of walk.py, kept in compact form) -------------------------------------- */
/* key : 0 « racine » ; 1..R3L_NFIELDS : champ (Type.nom) ; au-delà : étiquettes des sous-champs
 * EN: key: 0 "root"; 1..R3L_NFIELDS: field (Type.name); beyond: sub-field labels */
enum { R3L_CTX_RACINE = 0, R3L_CTX_DSG_DEF = R3L_NFIELDS + 1, R3L_CTX_DSG_BUF, R3L_CTX_DSG_BUFINIT, R3L_CTX_IPT_ACTION };
#define R3L_PRE_NIVEAU 1   /* « niveau: » (racine d'une transition donnée par son niveau)
                            * EN: "niveau:" (root of a transition given by its level) */
#define R3L_PRE_FIXEXT 2   /* « fixe(externe): » (racine donnée par un pointeur externe écrit dans le fixe)
                            * EN: "fixe(externe):" (root given by an external pointer written into the fix) */
typedef struct r3l_ctx { uint32_t key; uint8_t pre, br, st; } r3l_ctx;   /* br : « [] » ; st : nombre de « * »
                                                                          * EN: br: "[]"; st: number of "*" */

/* ---- tables de hachage ------------------------------------------------------------------------------------------
 * EN: ---- hash tables
 * ------------------------------------------------------------------------------------------------ */
typedef struct r3l_map { uint64_t *k, *v; uint32_t cap, n; } r3l_map;

/* ---- état -------------------------------------------------------------------------------------------------------
 * EN: ---- state
 * ------------------------------------------------------------------------------------------------------ */
typedef struct r3l_vec { void *p; size_t n, cap, es; } r3l_vec;

typedef struct r3l_root { uint32_t off; uint16_t type; int64_t count; } r3l_root;    /* count -1 : type seul
                                                                                      * EN: count -1: type only */
typedef struct r3l_xroot { uint32_t off; uint16_t type; r3l_ctx ctx; } r3l_xroot;
typedef struct r3l_extroot { uint8_t zone; uint32_t v; uint16_t type; int64_t n; r3l_ctx ctx; } r3l_extroot;  /* n -1 : T** */
typedef struct r3l_slotrec { uint32_t off; uint16_t type; r3l_ctx ctx; } r3l_slotrec;
typedef struct r3l_dsgvar { uint32_t off, tid; } r3l_dsgvar;
typedef struct r3l_dsgbuf { uint32_t buf; uint32_t nvars; r3l_dsgvar *vars; } r3l_dsgbuf;
typedef struct r3l_unit { uint32_t st, en, unat; uint16_t type; int32_t dsg; } r3l_unit;
/* disposition native d'une description de variables de conception (tdstDsgVar)
 * EN: native layout of a design variable description (tdstDsgVar) */
typedef struct r3l_dsgvarN { uint32_t off32, size32, offN, sizeN, tid, nel; } r3l_dsgvarN;
typedef struct r3l_dsglayout { uint8_t zone; uint32_t desc; uint32_t size32, sizeN, nvars; r3l_dsgvarN *v; } r3l_dsglayout;
/* tampon réagencé : (début, description) | EN: rearranged buffer: (start, description) */
typedef struct r3l_dsgunit { uint32_t buf; int32_t layout; uint8_t lzone; } r3l_dsgunit;

typedef struct r3l_view { const uint8_t *a; uint32_t n; int be; } r3l_view;   /* octets d'une zone, ordre du fichier
                                                                               * EN: bytes of a zone, file order */

struct r3l_zone {
    r3l_world *w;
    int id;
    int be;                       /* fichier gros-boutiste | EN: big-endian file */
    uint32_t n;                   /* taille de la zone | EN: size of the zone */
    uint8_t *buf;                 /* tampon : octets du fichier pendant le chargement, vrac natif ensuite
                                   * EN: buffer: file bytes during loading, native bulk afterwards */
    uint8_t *src;                 /* copie des octets du fichier gardée (fixe : lue par les règles des niveaux)
                                   * EN: kept copy of the file bytes (fix: read by the level rules) */
    uint8_t *pz;                  /* par mot : zone cible du pointeur relogé, 0xff : aucun
                                   * EN: per word: target zone of the relocated pointer, 0xff: none */
    uint8_t *claim;               /* par mot relogé : 1 réclamé, 2 typé, 4 contexte « racine »
                                   * EN: per relocated word: 1 claimed, 2 typed, 4 "root" context */
    uint32_t npt;
    uint32_t (*ext)[4];           /* pointeurs externes : décalage, zone du mot, décalage cible, zone cible
                                   * EN: external pointers: offset, zone of the word, target offset, target zone */
    uint32_t next;
    /* parcours | EN: walk */
    int pass;
    r3l_map inst, pw, un;
    r3l_vec stack, roots, xroots, extroots, slotrecs, dsgbufs, scarr;
    r3l_map dsgidx;
    uint8_t *sc;                  /* taille du scalaire qui commence à chaque octet (0xff : aucun)
                                   * EN: size of the scalar that starts at each byte (0xff: none) */
    uint32_t dirend;
    uint32_t banks[4][3]; int nbanks;
    int64_t named_levelmisc;      /* décalage de la racine PLD_tdstLevelMisc, -1
                                   * EN: offset of the PLD_tdstLevelMisc root, -1 */
    uint32_t snd_root;            /* fixe : mot du répertoire qui désigne PLD_g_d_ulFixSoundEventOffsets (0 : aucun)
                                   * EN: fix: directory word that designates PLD_g_d_ulFixSoundEventOffsets (0: none) */
    int has_transition;
    /* image */
    r3l_unit *units; uint32_t nunits;
    uint8_t *arena; size_t arena_size;
    uint8_t *inunit;              /* bitmap par octet | EN: per-byte bitmap */
    r3l_vec pslots;               /* décalages des pointeurs écrits dans l'arène
                                   * EN: offsets of the pointers written in the arena */
    r3l_vec inslots;            /* cible 32 bits : mots du tampon réécrits en place (décalages ; banc ldrtest)
                                 * EN: 32-bit target: buffer words rewritten in place (offsets; ldrtest bench) */
    uint32_t *dir_off; void **dir_addr; uint32_t ndir;
    r3l_sound_event *snd; uint32_t nsnd;
    r3l_vec dsglayouts, dsgunits;
    r3l_stats st;
    char *err; size_t errsz; int failed;
    uint16_t list_scratch[32768];
};

struct r3l_world {
    int be;
    uint32_t level_path;
    int dsg;                      /* tampons de variables de conception réagencés (défaut ; R3L_SANS_DSG=1 : non)
                                   * EN: design variable buffers rearranged (default; R3L_SANS_DSG=1: no) */
    r3l_zone *z[R3L_NZONES];
    /* pointeurs externes écrits | EN: external pointers written */
    int ext_applied;
    r3l_zone *retired_transit;   /* zone de transition du niveau déchargé, libérée au déchargement suivant
                                  * EN: transition zone of the unloaded level, freed at the next unload */
    void **ext_slot; uint8_t *ext_size; uint64_t *ext_old; uint32_t next;
};

/* ---- moteur, pour les règles ------------------------------------------------------------------------------------
 * EN: ---- engine, for the rules
 * -------------------------------------------------------------------------------------- */
uint32_t r3l_w(const r3l_zone *z, uint32_t o);        /* mot du fichier (0 hors zone, comme int.from_bytes)
                                                       * EN: word of the file (0 outside the zone, like
                                                       * int.from_bytes) */
uint32_t r3l_u16(const r3l_zone *z, uint32_t o);
int32_t r3l_h16(const r3l_zone *z, uint32_t o);
uint32_t r3l_b(const r3l_zone *z, uint32_t o);
uint32_t r3l_vw(const r3l_view *v, uint32_t o);
uint32_t r3l_vb(const r3l_view *v, uint32_t o);
int r3l_inptr(const r3l_zone *z, uint32_t o);          /* mot relogé (toute zone cible)
                                                        * EN: relocated word (any target zone) */
int r3l_ptrzone(const r3l_zone *z, uint32_t o);        /* zone cible, -1 | EN: target zone, -1 */
int r3l_zone_de(const r3l_zone *z, uint32_t o, r3l_view *out);   /* schema/ia._zone_de */
void r3l_walk_field(r3l_zone *z, uint32_t off, uint16_t t, r3l_ctx ctx, int rec, uint32_t base);
void r3l_field_arr(r3l_zone *z, uint32_t off, uint16_t et, int64_t n, r3l_ctx ctx);
void r3l_dsgbuf_set(r3l_zone *z, uint32_t buf, const r3l_dsgvar *vars, uint32_t n);
const r3l_vec *r3l_dsgbufs_of(const r3l_zone *z);
uint32_t r3l_fld(const r3l_zone *z, uint32_t base, uint32_t fidx);   /* walk.Ctx.field */
void r3l_claim_root(r3l_zone *z, uint32_t o);
void r3l_ext_root(r3l_zone *z, int zone, uint32_t v, uint16_t t, int64_t n, r3l_ctx ctx);
uint32_t r3l_ptrrun(const r3l_zone *z, uint32_t v);
void *r3l_vec_push(r3l_vec *v);
void r3l_fail(r3l_zone *z, const char *fmt, ...);
size_t r3l_ctx_str(r3l_ctx c, char *s, size_t n);      /* chaîne « ctx » de walk.py | EN: "ctx" string of walk.py */
static inline r3l_ctx r3l_ctxk(uint32_t key) { r3l_ctx c = {key, 0, 0, 0}; return c; }

/* ---- règles (r3_loader_rules.c) --------------------------------------------------------------------------------
 * EN: ---- rules (r3_loader_rules.c)
 * --------------------------------------------------------------------------------- */
enum { R3L_RES_NONE = 0, R3L_RES_TYPE, R3L_RES_ARR, R3L_RES_LIST };
typedef struct r3l_res { int kind; uint16_t type; int64_t n; const uint16_t *list; int nlist; } r3l_res;
typedef struct r3l_rctx { r3l_zone *z; uint32_t base; int rec; uint32_t fo; int param; } r3l_rctx;
typedef void (*r3l_rule_fn)(const r3l_rctx *c, r3l_res *r);
typedef int64_t (*r3l_count_fn)(const r3l_rctx *c);
extern const r3l_rule_fn r3l_rules[R3L_NFNS];
extern const r3l_count_fn r3l_count_rules[R3L_NFNS];
/* racines (miroir de walk.fix_roots / level_roots / transit_roots)
 * EN: roots (mirror of walk.fix_roots / level_roots / transit_roots) */
void r3l_roots_fix(r3l_zone *z);
void r3l_roots_level(r3l_zone *z, const r3l_zone *fix);
void r3l_roots_transit(r3l_zone *z, const r3l_zone *level, const r3l_zone *fix);
void r3l_fix_slot_roots(r3l_zone *z, const r3l_zone *src_level, const r3l_zone *fix, int target_zone);

#endif
