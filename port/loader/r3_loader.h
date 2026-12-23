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
 *
 * EN: r3_loader.h — native loader of the Rayman 3 zones (fix, level, transition): load-time translation of the
 * 32-bit dumps (.lvl / .ptr) to the native layout (64-bit), hybrid strategy (b) of docs/portage_natif.md
 * ("Chargeur natif : étude"):
 *
 *   - the zone buffer (bulk: vertices, indices, keys…) keeps the offset of each byte; its scalars are
 *     byte-swapped according to their type when the file byte order is not that of the host;
 *   - each typed instance whose native layout differs (any structure carrying a pointer), each isolated pointer
 *     word and each design variable buffer is copied, field by field, into an arena; its bytes in the buffer are
 *     zeroed;
 *   - all relocated pointers (.ptr) are retargeted through the "file offset → native address" table: start or
 *     inside of a copied unit (native offset of the same field), otherwise buffer + offset.
 *
 * Typing comes from the schema (tools/loader/walk.py and schema/(*.py)), compiled into tables by
 * tools/loader/gen_loader.py (r3_loader_tables*.c); the computed annotations are in r3_loader_rules.c.
 * Reference: tools/loader/translate.py (same image, compared byte by byte by tools/loader/ldrtest).
 *
 * Standard C library only. A zone is only usable after loading those it designates: fix first, then level and
 * transition together (the transition is typed by the level pointers).
 */
#ifndef R3_LOADER_H
#define R3_LOADER_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Zones de MNC (MNC_g_a_pvAreaBegin) | EN: MNC zones (MNC_g_a_pvAreaBegin) */
enum { R3L_ZONE_FIX = 0, R3L_ZONE_LEVEL = 1, R3L_ZONE_TRANSIT = 2, R3L_NZONES = 3 };

/* Ordre des octets des fichiers : Mac (PowerPC) gros-boutiste, PC petit-boutiste
 * EN: Byte order of the files: Mac (PowerPC) big-endian, PC little-endian */
typedef enum { R3L_FILE_BIG_ENDIAN = 0, R3L_FILE_LITTLE_ENDIAN = 1 } r3l_byte_order;

/* Fichiers d'une zone, lus en entier par l'appelant. Le chargeur en fait sa copie : l'appelant peut les libérer
 * dès le retour. Un .lvl de 4 octets sans .ptr (transition vide) donne une zone vide.
 * EN: Files of a zone, read in full by the caller. The loader makes its own copy: the caller may free them as soon
 * as it returns. A 4-byte .lvl without a .ptr (empty transition) gives an empty zone. */
typedef struct r3l_file {
    const uint8_t *lvl;      /* .lvl : nombre de pointeurs externes (mot), puis la zone
                              * EN: .lvl: number of external pointers (word), then the zone */
    size_t lvl_size;
    const uint8_t *ptr;      /* .ptr : nombre de pointeurs internes, (zone cible, décalage) × n, puis les pointeurs
                                externes (décalage, zone du mot, décalage cible, zone cible) ; NULL si absent
                                EN: .ptr: number of internal pointers, (target zone, offset) × n, then the external
                                pointers (offset, zone of the
                                word, target offset, target zone); NULL if absent */
    size_t ptr_size;
} r3l_file;

typedef struct r3l_world r3l_world;    /* zones chargées (au plus une par identifiant)
                                        * EN: loaded zones (at most one per identifier) */
typedef struct r3l_zone r3l_zone;      /* image native d'une zone | EN: native image of a zone */

/* Événement sonore à poser après le chargement des banques de sons (PLD_g_d_ulFixSoundEventOffsets,
 * PLD_tdstLevelMisc.d_ulSoundEventOffsets) : le champ contient l'identifiant (u32 du fichier, dans ses 4 premiers
 * octets en mémoire) ; l'appelant y écrit SND_fn_pstGetBlockEventFromId(id). slot_size vaut sizeof(void *) quand le
 * champ est un pointeur natif (membre pointeur de l'union d'un nœud, d'une description d'événement…), 4 sinon
 * (mot du vrac : pas de place pour une adresse 64 bits, voir r3l_stats.sound_vrac).
 *
 * EN: Sound event to set after loading the sound banks (PLD_g_d_ulFixSoundEventOffsets,
 * PLD_tdstLevelMisc.d_ulSoundEventOffsets): the field contains the identifier (u32 of the file, in its first 4
 * bytes in memory); the caller writes SND_fn_pstGetBlockEventFromId(id) there. slot_size is sizeof(void *) when
 * the field is a native pointer (pointer member of the union of a node, of an event description…), 4 otherwise
 * (bulk word: no room for a 64-bit address, see r3l_stats.sound_vrac). */
typedef struct r3l_sound_event {
    void *slot;
    uint32_t id;
    uint8_t zone;            /* zone du champ (les premiers événements d'un niveau sont dans sa transition)
                              * EN: zone of the field (the first events of a level are in its transition) */
    uint8_t slot_size;
    uint32_t file_off;       /* décalage du champ dans le fichier de sa zone
                              * EN: offset of the field in the file of its zone */
} r3l_sound_event;

/* Mesures d'une zone chargée | EN: Measurements of a loaded zone */
typedef struct r3l_stats {
    uint32_t file_size;      /* octets de la zone (sans le mot d'en-tête)
                              * EN: bytes of the zone (without the header word) */
    uint32_t pointers;       /* pointeurs internes (.ptr) | EN: internal pointers (.ptr) */
    uint32_t externals;      /* pointeurs externes (MNC_tdstPtrExternal) de cette zone
                              * EN: external pointers (MNC_tdstPtrExternal) of this zone */
    size_t arena_size;       /* octets natifs de l'arène | EN: native bytes of the arena */
    uint32_t units;          /* unités recopiées (instances, mots pointeurs, tampons de variables de conception)
                              * EN: copied units (instances, pointer words, design variable buffers) */
    uint32_t instances;      /* instances typées (parcours) | EN: typed instances (walk) */
    uint32_t dsg_buffers;    /* tampons de variables de conception réagencés | EN: design variable buffers rearranged */
    uint32_t dsg_nel_mismatch; /* tableaux dont ucNbElements dépasse les mots réservés (écart des décalages)
                                * EN: arrays whose ucNbElements exceeds the reserved words (gap of the offsets) */
    uint32_t dir_pointers;   /* pointeurs du répertoire (lus au curseur)
                              * EN: directory pointers (read at the cursor) */
    uint32_t orphans;        /* mots relogés hors unité et hors répertoire (non traduits)
                              * EN: relocated words outside units and outside the directory (not translated) */
    uint32_t cdcd;           /* 0xcdcdcdcd dans un champ pointeur → NULL | EN: in a pointer field → NULL */
    uint32_t unreloc;        /* valeur non relogée non nulle dans un champ pointeur (sentinelles), étendue par zéros
                              * EN: non-zero non-relocated value in a pointer field (sentinels), zero-extended */
    uint32_t inplace;        /* cible 32 bits : mots relogés réécrits en place dans le tampon (adresse native)
                              * EN: 32-bit target: relocated words rewritten in place in the buffer (native address) */
    uint32_t reloc_in_scalar;/* mots relogés dans un champ scalaire ou inconnu (non traduits)
                              * EN: relocated words in a scalar or unknown field (not translated) */
    uint32_t sound_events, sound_vrac;
    uint32_t walk_rejects;   /* instances rejetées par le contrôle de forme
                              * EN: instances rejected by the shape check */
    double ms_walk, ms_units, ms_translate, ms_bulk;   /* temps (ms) | EN: time (ms) */
} r3l_stats;

/* Monde : ordre des octets des fichiers (le même pour toutes les zones) et taille du chemin de vignette de
 * l'en-tête de niveau (zone + 0x48 : 1024 sur Mac, 260 sur PC ; 0 : d'après l'ordre des octets, gros-boutiste → Mac).
 * NULL si mémoire insuffisante.
 * EN: World: byte order of the files (the same for all zones) and size of the thumbnail path of the level header
 * (zone + 0x48: 1024 on Mac, 260 on PC; 0: from the byte order, big-endian → Mac). NULL if out of memory. */
r3l_world *r3l_world_new(r3l_byte_order order, uint32_t level_path_size);
void r3l_world_free(r3l_world *w);                 /* libère toutes les zones | EN: frees all zones */

/* Charge le fixe (zone 0). Rend 0, ou -1 avec un message dans err.
 * EN: Loads the fix (zone 0). Returns 0, or -1 with a message in err. */
int r3l_load_fix(r3l_world *w, const r3l_file *fix, char *err, size_t errsz);

/* Charge un niveau (zone 1) et sa transition (zone 2 ; transit NULL ou .lvl de 4 octets : pas de mémoire de
 * transition, fn_bLevelHasTransitionMemory = 0). Le fixe doit être chargé. Les pointeurs externes du niveau sont
 * écrits ensuite par r3l_apply_externals (port/glue/r3_zones.c). Rend 0, ou -1 avec un message dans err.
 * EN: Loads a level (zone 1) and its transition (zone 2; transit NULL or 4-byte .lvl: no transition memory,
 * fn_bLevelHasTransitionMemory = 0). The fix must be loaded. The level's external pointers are then written by
 * r3l_apply_externals (port/glue/r3_zones.c). Returns 0, or -1 with a message in err. */
int r3l_load_level(r3l_world *w, const r3l_file *level, const r3l_file *transit, char *err, size_t errsz);

/* Pointeurs externes du niveau (MNC_tdstPtrExternal) : écrit dans le fixe et la transition l'adresse native de
 * leur cible dans le niveau, en gardant l'ancienne valeur ; r3l_restore_externals la remet (déchargement).
 * Rend le nombre de mots écrits sur 4 octets seulement (champ hors unité recopiée : adresse tronquée), 0 si tout
 * va bien.
 * EN: External pointers of the level (MNC_tdstPtrExternal): writes into the fix and the transition the native
 * address of their target in the level, keeping the old value; r3l_restore_externals puts it back (unload).
 * Returns the number of words written on 4 bytes only (field outside a copied unit: truncated address), 0 if all
 * is well. */
int r3l_apply_externals(r3l_world *w);
void r3l_restore_externals(r3l_world *w);

/* Décharge le niveau et sa transition (restaure d'abord les pointeurs externes s'ils sont écrits).
 * EN: Unloads the level and its transition (first restores the external pointers if they are written). */
void r3l_unload_level(r3l_world *w);

/* Zone chargée (NULL sinon) | EN: Loaded zone (NULL otherwise) */
r3l_zone *r3l_zone_get(const r3l_world *w, int id);

/* Image native : tampon (vrac, size = taille du fichier) et arène (unités recopiées)
 * EN: Native image: buffer (bulk, size = file size) and arena (copied units) */
uint8_t *r3l_zone_buffer(const r3l_zone *z, size_t *size);
uint8_t *r3l_zone_arena(const r3l_zone *z, size_t *size);
const r3l_stats *r3l_zone_stats(const r3l_zone *z);

/* Adresse native de la traduction du décalage file_off de la zone (début ou intérieur d'une unité : décalage natif
 * du champ ; sinon tampon + file_off). NULL si hors de la zone.
 * EN: Native address of the translation of offset file_off of the zone (start or inside of a unit: native offset of
 * the field; otherwise buffer + file_off). NULL if outside the zone. */
void *r3l_addr(const r3l_zone *z, uint32_t file_off);

/* Lecteurs au curseur (PLD_fn_pvReadPointer et compagnie) : valeur native du mot pointeur situé au décalage
 * file_off du fichier (pointeur relogé → adresse native de sa cible, toutes zones ; 0 et 0xcdcdcdcd → NULL ;
 * autre valeur non relogée → étendue par zéros).
 * EN: Cursor readers (PLD_fn_pvReadPointer and company): native value of the pointer word located at offset
 * file_off of the file (relocated pointer → native address of its target, all zones; 0 and 0xcdcdcdcd → NULL;
 * other non-relocated value → zero-extended). */
void *r3l_read_pointer(const r3l_zone *z, uint32_t file_off);

/* Vrai si p désigne le tampon ou l'arène de la zone (test de plage du déchargement de MNC)
 * EN: True if p points into the buffer or the arena of the zone (range test of the MNC unload) */
int r3l_zone_contains(const r3l_zone *z, const void *p);

/* Événements sonores de la zone (fixe : PLD_g_d_ulFixSoundEventOffsets ; niveau : d_ulSoundEventOffsets, ceux de
 * la transition compris)
 * EN: Sound events of the zone (fix: PLD_g_d_ulFixSoundEventOffsets; level: d_ulSoundEventOffsets, those of the
 * transition included) */
size_t r3l_sound_events(const r3l_zone *z, const r3l_sound_event **out);

/* ---- mise au point (outil de test) ----------------------------------------------------------------------------
 * EN: ---- debugging (test tool)
 * ------------------------------------------------------------------------------------ */
/* Unité recopiée i : début et fin dans le fichier, décalage dans l'arène, nom du type (ou « dsg » : tampon de
 * variables de conception). Rend 0 si i est hors limites.
 * EN: Copied unit i: start and end in the file, offset in the arena, type name (or "dsg": design variable buffer).
 * Returns 0 if i is out of bounds. */
int r3l_debug_unit(const r3l_zone *z, uint32_t i, uint32_t *st, uint32_t *en, uint32_t *unat, const char **type);
/* Emplacements (décalages dans l'arène) des pointeurs écrits
 * EN: Slots (offsets in the arena) of the pointers written */
size_t r3l_debug_pointer_slots(const r3l_zone *z, const uint32_t **slots);
/* cible 32 bits : mots du tampon réécrits en place par l'adresse native (décalages)
 * EN: 32-bit target: buffer words rewritten in place with the native address (offsets) */
size_t r3l_debug_inplace_slots(const r3l_zone *z, const uint32_t **slots);
/* Pointeurs du répertoire : décalage du fichier et adresse native
 * EN: Directory pointers: file offset and native address */
size_t r3l_debug_dir(const r3l_zone *z, const uint32_t **offs, void *const **addrs);
/* Pointeurs externes du niveau : (zone du mot, décalage, zone cible, décalage cible) ; adresse native du mot et
 * taille écrite (8 : champ pointeur d'une unité ; 4 : vrac)
 * EN: External pointers of the level: (zone of the word, offset, target zone, target offset); native address of the
 * word and size written (8: pointer field of a unit; 4: bulk) */
size_t r3l_debug_externals(const r3l_world *w, const uint32_t (**ext)[4], void *const **slots, const uint8_t **sizes);

#ifdef __cplusplus
}
#endif
#endif
