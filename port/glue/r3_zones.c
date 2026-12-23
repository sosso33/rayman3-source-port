/*
 * port/glue/r3_zones.c — colle entre MNC / PLD (src/mnc, src/pld, sous R3_NATIVE) et le chargeur natif des zones
 * (port/loader/r3_loader.h). Compilé avec les en-têtes du jeu.
 *
 *   - un seul monde (r3l_world) : ordre des octets détecté sur fix.lvl / fix.ptr, chemin de l'en-tête de niveau
 *     d'après lui (1 024 octets Mac, 260 PC) ;
 *   - zones du chargeur : 0 fixe, 1 niveau, 2 transition (zones 2 et 3 de MNC) ;
 *   - lecteurs au curseur de PLD : le curseur est une adresse du tampon d'une zone (décalage du fichier) ;
 *   - événements sonores : champs traduits par le chargeur (r3l_sound_events), adresse écrite après les banques.
 *
 * Variables : R3_LOADER_VERBOSE=1 (mesures de chaque zone), R3_LOADER_CHECK=1 (contrôles après le fixe).
 *
 * EN: port/glue/r3_zones.c — glue between MNC / PLD (src/mnc, src/pld, under R3_NATIVE) and the native zone loader
 * (port/loader/r3_loader.h). Compiled with the game headers.
 *
 *   - a single world (r3l_world): byte order detected on fix.lvl / fix.ptr, level header path derived from it
 *     (1024 bytes Mac, 260 PC);
 *   - loader zones: 0 fix, 1 level, 2 transition (zones 2 and 3 of MNC);
 *   - PLD cursor readers: the cursor is an address in a zone's buffer (file offset);
 *   - sound events: fields translated by the loader (r3l_sound_events), address written after the banks.
 *
 * Variables: R3_LOADER_VERBOSE=1 (measurements of each zone), R3_LOADER_CHECK=1 (checks after the fix).
 */
#include "../../src/platform/r3_base.h"
#include "../../src/platform/r3_port.h"
#include "../loader/r3_loader.h"
#include "../../src/tex/tex.h"
#include <stdint.h>
char *getenv(const char *szName);

void *SND_fn_pstGetBlockEventFromId(ubiU32 ulId);

static r3l_world *r3n_g_pWorld;
/* Monde du chargeur (mise au point : port/glue/r3_objdiag.c) | EN: Loader world (debugging: port/glue/r3_objdiag.c) */
r3l_world *R3N_fn_pWorld(void) { return r3n_g_pWorld; }
static int r3n_g_bBigEndian = -1;

/* Ordre des octets des données chargées (1 : gros-boutistes, Mac) : pour les octets que le chargeur laisse tels quels
 * (ex. tête des listes de faces des octrees, src/col/col.h)
 * EN: Byte order of the loaded data (1: big-endian, Mac): for the bytes the loader leaves as is (e.g. head of the
 * octree face lists, src/col/col.h) */
int R3GLUE_bDataBigEndian(void) { return r3n_g_bBigEndian == 1; }
static ubiU32 r3n_g_a_ulChecksum[R3L_NZONES];

static int r3n_bVerbose(void)
{
    const char *s = getenv("R3_LOADER_VERBOSE");
    return s != NULL && *s != 0 && *s != '0';
}

static uint32_t r3n_ulWord(const uint8_t *p, int bBig)
{
    return bBig ? ((uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3])
                : ((uint32_t)p[3] << 24 | (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0]);
}

/* Ordre des octets d'après le .ptr : nombre n de pointeurs internes en tête, 4 + 8 n <= taille ; à défaut, la
 * classe de données de l'en-tête du fixe (zone + 0x0c = 2)
 * EN: Byte order from the .ptr: number n of internal pointers at the head, 4 + 8 n <= size; failing that, the data
 * class of the fix header (zone + 0x0c = 2) */
static int r3n_bDetectBigEndian(const uint8_t *p_ucLvl, uint32_t ulLvl, const uint8_t *p_ucPtr, uint32_t ulPtr)
{
    if (p_ucPtr != NULL && ulPtr >= 4) {
        uint64_t be = r3n_ulWord(p_ucPtr, 1), le = r3n_ulWord(p_ucPtr, 0);
        int okb = 4 + 8 * be <= ulPtr, okl = 4 + 8 * le <= ulPtr;
        if (okb != okl)
            return okb;
    }
    if (ulLvl >= 4 + 0x10)
        return r3n_ulWord(p_ucLvl + 4 + 0x0c, 1) == 2;
    return 1;
}

/* Somme de contrôle de MNC : mots dans l'ordre du fichier, puis octets restants
 * EN: MNC checksum: words in file order, then remaining bytes */
static uint32_t r3n_ulChecksum(const uint8_t *p, uint32_t n, int bBig)
{
    uint32_t s = 0, i;
    for (i = 0; i + 4 <= n; i += 4)
        s += r3n_ulWord(p + i, bBig);
    for (; i < n; i++)
        s += p[i];
    return s;
}

static void r3n_vPrintStats(const char *szName, const r3l_zone *z)
{
    const r3l_stats *st;
    if (z == NULL || !r3n_bVerbose())
        return;
    st = r3l_zone_stats(z);
    printf("[chargeur] %s : %u octets, %u pointeurs, %u externes, arène %lu, %u unités, %u répertoire, "
           "%u orphelins, %u événements sonores (%u dans le vrac), %u rejets, %.0f ms ; pointeurs 0xcdcdcdcd %u, "
           "non relogés %u, relogés dans un scalaire %u, réécrits en place %u\n",
           szName, st->file_size, st->pointers, st->externals, (unsigned long)st->arena_size, st->units,
           st->dir_pointers, st->orphans, st->sound_events, st->sound_vrac, st->walk_rejects,
           st->ms_walk + st->ms_units + st->ms_translate + st->ms_bulk, st->cdcd, st->unreloc, st->reloc_in_scalar,
           st->inplace);
}

void R3N_fn_vCheckFix(void);

char *R3N_fn_pcLoadFixArea(const void *p_vLvl, ubiU32 ulLvlSize, const void *p_vPtr, ubiU32 ulPtrSize,
                           ubiU32 *p_ulSize, ubiU32 *p_ulChecksum)
{
    char szErr[256];
    r3l_file f;
    size_t n;
    char *p_cBuf;

    if (r3n_g_pWorld == NULL) {
        r3n_g_bBigEndian = r3n_bDetectBigEndian(p_vLvl, ulLvlSize, p_vPtr, ulPtrSize);
        r3n_g_pWorld = r3l_world_new(r3n_g_bBigEndian ? R3L_FILE_BIG_ENDIAN : R3L_FILE_LITTLE_ENDIAN, 0);
        if (r3n_g_pWorld == NULL)
            return NULL;
        printf("[chargeur] données %s (ordre des octets détecté sur fix)\n",
               r3n_g_bBigEndian ? "gros-boutistes (Mac)" : "petit-boutistes (PC)");
    }
    f.lvl = p_vLvl; f.lvl_size = ulLvlSize; f.ptr = p_vPtr; f.ptr_size = ulPtrSize;
    szErr[0] = 0;
    if (r3l_load_fix(r3n_g_pWorld, &f, szErr, sizeof szErr) != 0) {
        printf("[chargeur] fixe : échec (%s)\n", szErr);
        return NULL;
    }
    r3n_g_a_ulChecksum[R3L_ZONE_FIX] = r3n_ulChecksum((const uint8_t *)p_vLvl + 4, ulLvlSize - 4, r3n_g_bBigEndian);
    r3n_vPrintStats("fixe", r3l_zone_get(r3n_g_pWorld, R3L_ZONE_FIX));
    p_cBuf = (char *)r3l_zone_buffer(r3l_zone_get(r3n_g_pWorld, R3L_ZONE_FIX), &n);
    *p_ulSize = (ubiU32)n;
    *p_ulChecksum = r3n_g_a_ulChecksum[R3L_ZONE_FIX];
    return p_cBuf;
}

ubiU8 R3N_fn_bLoadLevelAreas(const void *p_vLvl, ubiU32 ulLvlSize, const void *p_vPtr, ubiU32 ulPtrSize,
                             const void *p_vTrLvl, ubiU32 ulTrLvlSize, const void *p_vTrPtr, ubiU32 ulTrPtrSize)
{
    char szErr[256];
    r3l_file lv, tr;
    int bad;

    if (r3n_g_pWorld == NULL)
        return 0;
    lv.lvl = p_vLvl; lv.lvl_size = ulLvlSize; lv.ptr = p_vPtr; lv.ptr_size = ulPtrSize;
    tr.lvl = p_vTrLvl; tr.lvl_size = ulTrLvlSize; tr.ptr = p_vTrPtr; tr.ptr_size = ulTrPtrSize;
    szErr[0] = 0;
    if (r3l_load_level(r3n_g_pWorld, &lv, (p_vTrLvl != NULL && ulTrLvlSize > 4) ? &tr : NULL, szErr,
                       sizeof szErr) != 0) {
        printf("[chargeur] niveau : échec (%s)\n", szErr);
        return 0;
    }
    bad = r3l_apply_externals(r3n_g_pWorld);
    if (bad != 0)
        printf("[chargeur] niveau : %d pointeur(s) externe(s) écrit(s) sur 4 octets (vrac)\n", bad);
    r3n_g_a_ulChecksum[R3L_ZONE_LEVEL] =
        r3n_ulChecksum((const uint8_t *)p_vLvl + 4, ulLvlSize - 4, r3n_g_bBigEndian);
    if (p_vTrLvl != NULL && ulTrLvlSize > 4)
        r3n_g_a_ulChecksum[R3L_ZONE_TRANSIT] =
            r3n_ulChecksum((const uint8_t *)p_vTrLvl + 4, ulTrLvlSize - 4, r3n_g_bBigEndian);
    r3n_vPrintStats("niveau", r3l_zone_get(r3n_g_pWorld, R3L_ZONE_LEVEL));
    r3n_vPrintStats("transition", r3l_zone_get(r3n_g_pWorld, R3L_ZONE_TRANSIT));
    return 1;
}

char *R3N_fn_pcAreaBuffer(ubiU32 ulZone, ubiU32 *p_ulSize, ubiU32 *p_ulChecksum)
{
    r3l_zone *z = r3n_g_pWorld != NULL ? r3l_zone_get(r3n_g_pWorld, (int)ulZone) : NULL;
    size_t n = 0;
    char *p;

    if (z == NULL) {
        *p_ulSize = 0;
        return NULL;
    }
    p = (char *)r3l_zone_buffer(z, &n);
    *p_ulSize = (ubiU32)n;
    *p_ulChecksum = r3n_g_a_ulChecksum[ulZone];
    if (ulZone == R3L_ZONE_FIX && getenv("R3_LOADER_CHECK") != NULL)
        R3N_fn_vCheckFix();
    return p;
}

void R3N_fn_vUnLoadLevelAreas(void)
{
    if (r3n_g_pWorld != NULL)
        r3l_unload_level(r3n_g_pWorld);
}

/* Le fixe reste en mémoire jusqu'au prochain r3l_load_fix (qui le remplace) : le jeu le recharge aussitôt
 * EN: The fix stays in memory until the next r3l_load_fix (which replaces it): the game reloads it right away */
void R3N_fn_vUnLoadFixArea(void)
{
    if (r3n_g_pWorld != NULL)
        r3l_unload_level(r3n_g_pWorld);
}

ubiU32 R3N_fn_ulLevelPathSize(void)
{
    return r3n_g_bBigEndian == 0 ? 260 : 1024;
}

/* Zone dont le tampon contient p (curseur de PLD) ; *p_ulOff : décalage dans le fichier
 * EN: Zone whose buffer contains p (PLD cursor); *p_ulOff: offset in the file */
static r3l_zone *r3n_pFindZone(const char *p, uint32_t *p_ulOff)
{
    int i;
    if (r3n_g_pWorld == NULL)
        return NULL;
    for (i = 0; i < R3L_NZONES; i++) {
        r3l_zone *z = r3l_zone_get(r3n_g_pWorld, i);
        size_t n;
        const char *b;
        if (z == NULL)
            continue;
        b = (const char *)r3l_zone_buffer(z, &n);
        if (p >= b && p < b + n) {
            *p_ulOff = (uint32_t)(p - b);
            return z;
        }
    }
    return NULL;
}

void *R3N_fn_pvReadPointerAt(const char *p_cCursor)
{
    uint32_t off;
    r3l_zone *z = r3n_pFindZone(p_cCursor, &off);
    if (z == NULL) {
        printf("[chargeur] lecture d'un pointeur hors des zones (%p)\n", (const void *)p_cCursor);
        return NULL;
    }
    return r3l_read_pointer(z, off);
}

void *R3N_fn_pvAddrAt(const char *p_cCursor)
{
    uint32_t off;
    r3l_zone *z = r3n_pFindZone(p_cCursor, &off);
    if (z == NULL)
        return (void *)p_cCursor;
    return r3l_addr(z, off);
}

void R3N_fn_vCheckFixReads(void);

/* Mise au point (R3_DUMP_TABLES=1) : tables lues en place dans les zones, à comparer entre cibles (arm64, ARMv7) :
 * textes (FON_g_stGeneral) après le fixe, listes des types d'objets (GAM_g_stObjectTypes) après le niveau
 * EN: Debugging (R3_DUMP_TABLES=1): tables read in place in the zones, to compare between targets (arm64, ARMv7):
 * texts (FON_g_stGeneral) after the fix, object type lists (GAM_g_stObjectTypes) after the level */
#include "../../src/fon/fon.h"
#include "../../src/gam/gam_engine_struct.h"
extern FON_tdstGeneral FON_g_stGeneral;
extern char GAM_g_stObjectTypes[];
typedef struct R3N_tdstTypeElement {          /* tdstObjectTypeElement (src/ai_engine/objects.c) */
    struct R3N_tdstTypeElement *hNext;
    void *hPrev, *hFather;
    char *szName;
    ubiU8 ucPriority, ucPermanentId;
} R3N_tdstTypeElement;
typedef struct { R3N_tdstTypeElement *hFirst, *hLast; ubiS32 lNumber; } R3N_tdstTypeList;
void R3N_fn_vDumpTables(ubiU32 ulArea)
{
    if (ulArea == 0) {
        const FON_tdstGeneral *g = &FON_g_stGeneral;
        printf("[textes] %u langues, table %p, divers %p, langue courante %u\n", (unsigned)g->uwNbLanguages,
               (void *)g->d_stLanguages, (void *)g->p_stMiscTexts, (unsigned)GAM_g_stEngineStructure.ucCurrentLanguage);
        {   /* objets du fixe (PLD_g_stLevelObjectList : fn_bIsInFix)
             * EN: objects of the fix (PLD_g_stLevelObjectList: fn_bIsInFix) */
            extern struct { ubiU32 ulNumber; void *a_hObject[20]; } PLD_g_stLevelObjectList;
            printf("[fixe] %u objets :", (unsigned)PLD_g_stLevelObjectList.ulNumber);
            for (unsigned i = 0; i < PLD_g_stLevelObjectList.ulNumber && i < 20; i++) {
                void **p = PLD_g_stLevelObjectList.a_hObject[i];
                ubiS32 *p_l = p ? (ubiS32 *)p[1] : NULL;   /* h_StandardGame (+4 en 32 bits, +8 en 64)
                                                            * EN: h_StandardGame (+4 in 32-bit, +8 in 64) */
                p_l = p ? *(ubiS32 **)((char *)p + sizeof(void *)) : NULL;
                printf(" %p(perso %d)", (void *)p, p_l ? (int)p_l[2] : -9);
            }
            printf("\n");
        }
        for (unsigned i = 0; g->d_stLanguages != NULL && i < g->uwNbLanguages && i < 3; i++) {
            const FON_tdstLanguageTexts *l = &g->d_stLanguages[i];
            printf("[textes]   langue %u : %u textes, texte 0 « %.30s »\n", i, (unsigned)l->uwNbTexts,
                   l->d_szTexts && l->d_szTexts[0] ? l->d_szTexts[0] : "");
        }
        return;
    }
    static const char *const a3_szList[3] = {"familles", "modèles", "personnages"};
    const R3N_tdstTypeList *a3 = (const R3N_tdstTypeList *)GAM_g_stObjectTypes;
    for (int k = 0; k < 3; k++) {
        const R3N_tdstTypeElement *e = a3[k].hFirst;
        int n = 0;
        printf("[types] %s : %d annoncés, premier %p", a3_szList[k], (int)a3[k].lNumber, (const void *)e);
        while (e != NULL && n < 5000) {
            if (n < 3)
                printf(" « %.24s »/%u", e->szName ? e->szName : "?", (unsigned)e->ucPermanentId);
            e = e->hNext;
            n++;
        }
        printf(" ; %d parcourus\n", n);
    }
}

/* Événements sonores d'une zone de MNC (0 : fixe ; 1 : niveau, transition comprise)
 * EN: Sound events of an MNC zone (0: fix; 1: level, transition included) */
void R3N_fn_vResolveSoundEvents(ubiU32 ulArea)
{
    const r3l_sound_event *e;
    size_t n, i, nNull = 0, nVrac = 0;
    r3l_zone *z = r3n_g_pWorld != NULL ? r3l_zone_get(r3n_g_pWorld, ulArea == 0 ? R3L_ZONE_FIX : R3L_ZONE_LEVEL)
                                       : NULL;
    if (z == NULL)
        return;
    n = r3l_sound_events(z, &e);
    for (i = 0; i < n; i++) {
        void *p_vEvent = SND_fn_pstGetBlockEventFromId(e[i].id);
        if (p_vEvent == NULL)
            nNull++;
        if (e[i].slot_size >= sizeof(void *)) {
            memcpy(e[i].slot, &p_vEvent, sizeof p_vEvent);
        } else {
            /* mot du vrac : pas de place pour une adresse native ; l'identifiant reste (non résolu)
             * EN: bulk word: no room for a native address; the identifier stays (unresolved) */
            nVrac++;
        }
    }
    if (ulArea == 0 && getenv("R3_LOADER_CHECK") != NULL)
        R3N_fn_vCheckFixReads();
    if (getenv("R3_DUMP_TABLES") != NULL)
        R3N_fn_vDumpTables(ulArea);
    if (r3n_bVerbose() || nVrac != 0)
        printf("[chargeur] événements sonores (%s) : %lu, %lu sans bloc, %lu non posés (champ de 4 octets)\n",
               ulArea == 0 ? "fixe" : "niveau", (unsigned long)n, (unsigned long)nNull, (unsigned long)nVrac);
}

/* Contrôles après le chargement du fixe (R3_LOADER_CHECK=1) : quelques valeurs lues au curseur
 * EN: Checks after loading the fix (R3_LOADER_CHECK=1): a few values read at the cursor */
void R3N_fn_vCheckFix(void)
{
    r3l_zone *z = r3l_zone_get(r3n_g_pWorld, R3L_ZONE_FIX);
    size_t n;
    const uint8_t *b = r3l_zone_buffer(z, &n);
    printf("[contrôle] fixe : classe %u, date « %.20s », tampon %p (%lu octets)\n", r3n_ulWord(b + 0x0c, 0) == 2 ? 2u :
           (unsigned)r3n_ulWord(b + 0x0c, 1), (const char *)b + 0x10, (const void *)b, (unsigned long)n);
}

/* Contrôles des lectures au curseur du fixe (R3_LOADER_CHECK=1), appelés après les sons du fixe
 * EN: Checks of cursor reads of the fix (R3_LOADER_CHECK=1), called after the fix sounds */
extern void *GLI_g_a_p_stTextures[];
extern ubiU32 GLI_g_a_ulTextureChannel[];
void R3N_fn_vCheckFixReads(void)
{
    int i, nNull = 0, nTex = 0;
    for (i = 0; i < 1024; i++) {
        if (GLI_g_a_p_stTextures[i] != NULL)
            nTex++;
        else if (GLI_g_a_ulTextureChannel[i] != 0 && nNull++ < 8)
            printf("[contrôle] texture %d nulle, canal %u\n", i, (unsigned)GLI_g_a_ulTextureChannel[i]);
    }
    printf("[contrôle] textures du fixe : %d non nulles\n", nTex);
    for (i = 0; i < 6; i++) {
        const uint8_t *t = GLI_g_a_p_stTextures[i];
        uint32_t off = 0;
        r3l_zone *z = t ? r3n_pFindZone((const char *)t, &off) : NULL;
        printf("[contrôle] texture %d : %p (%s), canal %u", i, (const void *)t, z ? "tampon" : "arène/autre",
               (unsigned)GLI_g_a_ulTextureChannel[i]);
        if (t)
            printf(", format %08x dispo %u spec %p nom « %.40s »", ((const GLI_tdstTexture *)t)->ulLoadedTextureFormat,
                   ((const GLI_tdstTexture *)t)->bIsAvailable, ((const GLI_tdstTexture *)t)->p_stSpecParam,
                   ((const GLI_tdstTexture *)t)->a128_cFileName);
        printf("\n");
    }
}

/* Entrée nulle d'une table de l'IA (fonction du jeu non écrite) : signalée une fois par (genre, identifiant)
 * EN: Null entry of an AI table (game function not written): reported once per (kind, identifier) */
void *R3N_fn_pvMissingAIEntry(const char *szKind, ubiS32 lId)
{
    static uint32_t a_ulSeen[6][64];   /* identifiants 0..2047 (les emplacements AGO3 vont jusqu'à 2047)
                                        * EN: identifiers 0..2047 (AGO3 slots go up to 2047) */
    int k = szKind[0] == 'c' ? 0 : szKind[0] == 'o' ? (szKind[1] == 'b' ? 5 : 1) : szKind[0] == 'f' ? 2 : szKind[0] == 'p' ? 3 : 4;
    if (lId >= 0 && lId < 2048) {
        if (a_ulSeen[k][lId >> 5] & (1u << (lId & 31)))
            return NULL;
        a_ulSeen[k][lId >> 5] |= 1u << (lId & 31);
    }
    printf("[ia] %s %d : non écrite (table nulle), arguments sautés\n", szKind, (int)lId);
    return NULL;
}

/* Mise au point (port/glue/r3_camtrace.c) : zone et décalage Mac (repère de walk.py et de build/hd/noms_<zone>.json)
 * de l'adresse native p, d'après l'unité recopiée qui la contient (exact au début d'une unité). Rend 0 si p n'est
 * dans aucune unité.
 * EN: Debugging (port/glue/r3_camtrace.c): zone and Mac offset (reference of walk.py and build/hd/noms_<zone>.json)
 * of native address p, from the copied unit that contains it (exact at the start of a unit). Returns 0 if p is
 * in no unit. */
int R3N_fn_bMacOffsetOf(const void *p, int *p_iZone, uint32_t *p_ulOff)
{
    int iZone;
    if (r3n_g_pWorld == NULL)
        return 0;
    for (iZone = 0; iZone < R3L_NZONES; iZone++) {
        r3l_zone *z = r3l_zone_get(r3n_g_pWorld, iZone);
        uint8_t *a;
        size_t n;
        uint32_t i, st, en, unat;
        const char *szType;
        if (z == NULL)
            continue;
        a = r3l_zone_arena(z, &n);
        if ((const uint8_t *)p < a || (const uint8_t *)p >= a + n)
            continue;
        for (i = 0; r3l_debug_unit(z, i, &st, &en, &unat, &szType); i++) {
            uint32_t u = (uint32_t)((const uint8_t *)p - a);
            if (u >= unat && u < unat + (en - st) * 2 + 8 && (u == unat || u - unat < en - st)) {
                *p_iZone = iZone;
                *p_ulOff = st + (u - unat);
                return 1;
            }
        }
    }
    return 0;
}
