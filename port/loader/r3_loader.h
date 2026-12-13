/*
 * r3_loader.h — chargeur natif des zones de Rayman 3 (fixe, niveau, transition) : traduction au chargement des
 * vidages 32 bits (.lvl / .ptr) vers la disposition native (64 bits), stratégie hybride (b) de
 * docs/portage_natif.md (« Chargeur natif : étude ») :
 *
 *   - le tampon de la zone (vrac : sommets, index, clés…) garde le décalage de chaque octet ; ses scalaires sont
 *     retournés selon leur type quand l'ordre des octets du fichier n'est pas celui de l'hôte ;
 *   - chaque instance typée dont la disposition native diffère (toute structure qui porte un pointeur), chaque mot
 *     pointeur isolé et chaque tampon de variables de conception est recopié, champ par champ, dans une arène ;
 *     ses octets dans le tampon sont mis à zéro ;
 *   - tous les pointeurs relogés (.ptr) sont reciblés par la table « décalage du fichier → adresse native » :
 *     début ou intérieur d'une unité recopiée (décalage natif du même champ), sinon tampon + décalage.
 *
 * Le typage vient du schéma (tools/loader/walk.py et schema/(*.py)), compilé en tables par
 * tools/loader/gen_loader.py (r3_loader_tables*.c) ; les annotations calculées sont dans r3_loader_rules.c.
 * Référence : tools/loader/translate.py (même image, comparée octet par octet par tools/loader/ldrtest).
 *
 * Bibliothèque C standard seulement. Une zone n'est utilisable qu'après le chargement de celles qu'elle désigne :
 * fixe d'abord, puis niveau et transition ensemble (la transition est typée par les pointeurs du niveau).
 */
#ifndef R3_LOADER_H
#define R3_LOADER_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Zones de MNC (MNC_g_a_pvAreaBegin) */
enum { R3L_ZONE_FIX = 0, R3L_ZONE_LEVEL = 1, R3L_ZONE_TRANSIT = 2, R3L_NZONES = 3 };

/* Ordre des octets des fichiers : Mac (PowerPC) gros-boutiste, PC petit-boutiste */
typedef enum { R3L_FILE_BIG_ENDIAN = 0, R3L_FILE_LITTLE_ENDIAN = 1 } r3l_byte_order;

/* Fichiers d'une zone, lus en entier par l'appelant. Le chargeur en fait sa copie : l'appelant peut les libérer
 * dès le retour. Un .lvl de 4 octets sans .ptr (transition vide) donne une zone vide. */
typedef struct r3l_file {
    const uint8_t *lvl;      /* .lvl : nombre de pointeurs externes (mot), puis la zone */
    size_t lvl_size;
    const uint8_t *ptr;      /* .ptr : nombre de pointeurs internes, (zone cible, décalage) × n, puis les pointeurs
                                externes (décalage, zone du mot, décalage cible, zone cible) ; NULL si absent */
    size_t ptr_size;
} r3l_file;

typedef struct r3l_world r3l_world;    /* zones chargées (au plus une par identifiant) */
typedef struct r3l_zone r3l_zone;      /* image native d'une zone */

/* Événement sonore à poser après le chargement des banques de sons (PLD_g_d_ulFixSoundEventOffsets,
 * PLD_tdstLevelMisc.d_ulSoundEventOffsets) : le champ contient l'identifiant (u32 du fichier, dans ses 4 premiers
 * octets en mémoire) ; l'appelant y écrit SND_fn_pstGetBlockEventFromId(id). slot_size vaut sizeof(void *) quand le
 * champ est un pointeur natif (membre pointeur de l'union d'un nœud, d'une description d'événement…), 4 sinon
 * (mot du vrac : pas de place pour une adresse 64 bits, voir r3l_stats.sound_vrac). */
typedef struct r3l_sound_event {
    void *slot;
    uint32_t id;
    uint8_t zone;            /* zone du champ (les premiers événements d'un niveau sont dans sa transition) */
    uint8_t slot_size;
    uint32_t file_off;       /* décalage du champ dans le fichier de sa zone */
} r3l_sound_event;

/* Mesures d'une zone chargée */
typedef struct r3l_stats {
    uint32_t file_size;      /* octets de la zone (sans le mot d'en-tête) */
    uint32_t pointers;       /* pointeurs internes (.ptr) */
    uint32_t externals;      /* pointeurs externes (MNC_tdstPtrExternal) de cette zone */
    size_t arena_size;       /* octets natifs de l'arène */
    uint32_t units;          /* unités recopiées (instances, mots pointeurs, tampons de variables de conception) */
    uint32_t instances;      /* instances typées (parcours) */
    uint32_t dsg_buffers;    /* tampons de variables de conception réagencés */
    uint32_t dsg_nel_mismatch; /* tableaux dont ucNbElements dépasse les mots réservés (écart des décalages) */
    uint32_t dir_pointers;   /* pointeurs du répertoire (lus au curseur) */
    uint32_t orphans;        /* mots relogés hors unité et hors répertoire (non traduits) */
    uint32_t cdcd;           /* 0xcdcdcdcd dans un champ pointeur → NULL */
    uint32_t unreloc;        /* valeur non relogée non nulle dans un champ pointeur (sentinelles), étendue par zéros */
    uint32_t inplace;        /* cible 32 bits : mots relogés réécrits en place dans le tampon (adresse native) */
    uint32_t reloc_in_scalar;/* mots relogés dans un champ scalaire ou inconnu (non traduits) */
    uint32_t sound_events, sound_vrac;
    uint32_t walk_rejects;   /* instances rejetées par le contrôle de forme */
    double ms_walk, ms_units, ms_translate, ms_bulk;   /* temps (ms) */
} r3l_stats;

/* Monde : ordre des octets des fichiers (le même pour toutes les zones) et taille du chemin de vignette de
 * l'en-tête de niveau (zone + 0x48 : 1024 sur Mac, 260 sur PC ; 0 : d'après l'ordre des octets, gros-boutiste → Mac).
 * NULL si mémoire insuffisante. */
r3l_world *r3l_world_new(r3l_byte_order order, uint32_t level_path_size);
void r3l_world_free(r3l_world *w);                 /* libère toutes les zones */

/* Charge le fixe (zone 0). Rend 0, ou -1 avec un message dans err. */
int r3l_load_fix(r3l_world *w, const r3l_file *fix, char *err, size_t errsz);

/* Charge un niveau (zone 1) et sa transition (zone 2 ; transit NULL ou .lvl de 4 octets : pas de mémoire de
 * transition, fn_bLevelHasTransitionMemory = 0). Le fixe doit être chargé. Les pointeurs externes du niveau sont
 * écrits ensuite par r3l_apply_externals (port/glue/r3_zones.c). Rend 0, ou -1 avec un message dans err. */
int r3l_load_level(r3l_world *w, const r3l_file *level, const r3l_file *transit, char *err, size_t errsz);

/* Pointeurs externes du niveau (MNC_tdstPtrExternal) : écrit dans le fixe et la transition l'adresse native de
 * leur cible dans le niveau, en gardant l'ancienne valeur ; r3l_restore_externals la remet (déchargement).
 * Rend le nombre de mots écrits sur 4 octets seulement (champ hors unité recopiée : adresse tronquée), 0 si tout
 * va bien. */
int r3l_apply_externals(r3l_world *w);
void r3l_restore_externals(r3l_world *w);

/* Décharge le niveau et sa transition (restaure d'abord les pointeurs externes s'ils sont écrits). */
void r3l_unload_level(r3l_world *w);

/* Zone chargée (NULL sinon) */
r3l_zone *r3l_zone_get(const r3l_world *w, int id);

/* Image native : tampon (vrac, size = taille du fichier) et arène (unités recopiées) */
uint8_t *r3l_zone_buffer(const r3l_zone *z, size_t *size);
uint8_t *r3l_zone_arena(const r3l_zone *z, size_t *size);
const r3l_stats *r3l_zone_stats(const r3l_zone *z);

/* Adresse native de la traduction du décalage file_off de la zone (début ou intérieur d'une unité : décalage natif
 * du champ ; sinon tampon + file_off). NULL si hors de la zone. */
void *r3l_addr(const r3l_zone *z, uint32_t file_off);

/* Lecteurs au curseur (PLD_fn_pvReadPointer et compagnie) : valeur native du mot pointeur situé au décalage
 * file_off du fichier (pointeur relogé → adresse native de sa cible, toutes zones ; 0 et 0xcdcdcdcd → NULL ;
 * autre valeur non relogée → étendue par zéros). */
void *r3l_read_pointer(const r3l_zone *z, uint32_t file_off);

/* Vrai si p désigne le tampon ou l'arène de la zone (test de plage du déchargement de MNC) */
int r3l_zone_contains(const r3l_zone *z, const void *p);

/* Événements sonores de la zone (fixe : PLD_g_d_ulFixSoundEventOffsets ; niveau : d_ulSoundEventOffsets, ceux de
 * la transition compris) */
size_t r3l_sound_events(const r3l_zone *z, const r3l_sound_event **out);

/* ---- mise au point (outil de test) ---------------------------------------------------------------------------- */
/* Unité recopiée i : début et fin dans le fichier, décalage dans l'arène, nom du type (ou « dsg » : tampon de
 * variables de conception). Rend 0 si i est hors limites. */
int r3l_debug_unit(const r3l_zone *z, uint32_t i, uint32_t *st, uint32_t *en, uint32_t *unat, const char **type);
/* Emplacements (décalages dans l'arène) des pointeurs écrits */
size_t r3l_debug_pointer_slots(const r3l_zone *z, const uint32_t **slots);
/* cible 32 bits : mots du tampon réécrits en place par l'adresse native (décalages) */
size_t r3l_debug_inplace_slots(const r3l_zone *z, const uint32_t **slots);
/* Pointeurs du répertoire : décalage du fichier et adresse native */
size_t r3l_debug_dir(const r3l_zone *z, const uint32_t **offs, void *const **addrs);
/* Pointeurs externes du niveau : (zone du mot, décalage, zone cible, décalage cible) ; adresse native du mot et
 * taille écrite (8 : champ pointeur d'une unité ; 4 : vrac) */
size_t r3l_debug_externals(const r3l_world *w, const uint32_t (**ext)[4], void *const **slots, const uint8_t **sizes);

#ifdef __cplusplus
}
#endif
#endif
