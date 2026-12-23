/*
 * port/r3_cnt.c — archives de textures découpées des données PC, vues comme une seule.
 *
 * Le jeu Mac ouvre « tex16.cnt » ou « tex32.cnt » (GLI_DRV_vOpenBigFileTextures, src/gli/gli_dx8.c) ; la version PC
 * range ses textures en une archive par CD, « tex16_1.cnt » et « tex16_2.cnt » (idem en 32 bits), qui se recouvrent
 * (630 fichiers en double, identiques : docs/donnees_jeu.md). Quand une archive « X.cnt » manque pour une lecture et
 * que « X_1.cnt » et « X_2.cnt » existent à côté, R3_fopen (port/win32_files.c) rend à la place un fichier virtuel
 * (R3SYS_FileOpenParts) : une table fusionnée construite ici, suivie des deux archives telles quelles ; les positions
 * des fichiers de la table pointent dans l'une ou l'autre. Rien n'est recopié sur le disque.
 *
 * Format (tools/donnees/cnt.py, lu par FIL_fn_vOpenConcatFile, src/fil/fil.c), tout en petit-boutiste :
 *   u32 nombre de chemins, u32 nombre de fichiers, u8 noms chiffrés, u8 somme de contrôle, u8 clé ;
 *   chemins : u32 longueur, octets (chacun XOR la clé si chiffrés) ; u8 somme des octets en clair des chemins ;
 *   fichiers : i32 indice du chemin (-1 : aucun), u32 longueur, nom (chiffré comme les chemins), 4 octets de clé
 *   des données, u32 somme, u32 position, u32 taille.
 * La table fusionnée prend les chemins des deux archives (une fois chacun, sans tenir compte de la casse), tous les
 * fichiers de la première, puis ceux de la seconde qui n'y sont pas (même chemin et même nom, casse ignorée).
 *
 * EN: port/r3_cnt.c — split texture archives of the PC data, seen as a single one.
 *
 * The Mac game opens "tex16.cnt" or "tex32.cnt" (GLI_DRV_vOpenBigFileTextures, src/gli/gli_dx8.c); the PC
 * version puts its textures in one archive per CD, "tex16_1.cnt" and "tex16_2.cnt" (same in 32-bit), which
 * overlap (630 duplicate files, identical: docs/donnees_jeu.md). When an archive "X.cnt" is missing for a read
 * and "X_1.cnt" and "X_2.cnt" exist beside it, R3_fopen (port/win32_files.c) returns instead a virtual file
 * (R3SYS_FileOpenParts): a merged table built here, followed by the two archives as is; the positions of the
 * table's files point into one or the other. Nothing is copied to disk.
 *
 * Format (tools/donnees/cnt.py, read by FIL_fn_vOpenConcatFile, src/fil/fil.c), all little-endian:
 *   u32 number of paths, u32 number of files, u8 encrypted names, u8 checksum, u8 key;
 *   paths: u32 length, bytes (each XOR the key if encrypted); u8 sum of the plaintext bytes of the paths;
 *   files: i32 path index (-1: none), u32 length, name (encrypted like the paths), 4 bytes of data key, u32 sum,
 *   u32 position, u32 size.
 * The merged table takes the paths of both archives (each once, case-insensitively), all the files of the first,
 * then those of the second that are not in it (same path and same name, case ignored).
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "sys/r3_sys.h"

#define R3CNT_C_lMaxName 1024

typedef struct r3cnt_tdstEntry {
    int32_t lPath;                             /* indice dans la table fusionnée, -1 : aucun
                                                * EN: index in the merged table, -1: none */
    char szName[R3CNT_C_lMaxName];
    uint8_t a4_ucKey[4];
    uint32_t ulChecksum, ulPos, ulSize;
    int iArchive;                              /* archive d'origine (0 : « _1 », 1 : « _2 »)
                                                * EN: source archive (0: "_1", 1: "_2") */
} r3cnt_tdstEntry;

typedef struct r3cnt_tdstArchive {
    int64_t llSize;
    uint32_t ulNbPaths, ulNbEntries;
    uint8_t bXor, bChecksum, ucKey;
    char (*a_szPaths)[R3CNT_C_lMaxName];
    r3cnt_tdstEntry *a_stEntries;
} r3cnt_tdstArchive;

static int r3cnt_bReadU32(R3SYS_File *f, uint32_t *p_ulValue)
{
    uint8_t a4[4];
    if (R3SYS_FileRead(f, a4, 4) != 4)
        return 0;
    *p_ulValue = (uint32_t)a4[0] | (uint32_t)a4[1] << 8 | (uint32_t)a4[2] << 16 | (uint32_t)a4[3] << 24;
    return 1;
}

/* Nom chiffré : longueur, octets ; rendu en clair | EN: Encrypted name: length, bytes; returned in plaintext */
static int r3cnt_bReadName(R3SYS_File *f, const r3cnt_tdstArchive *a, char *szName)
{
    uint32_t ulLength;
    if (!r3cnt_bReadU32(f, &ulLength) || ulLength >= R3CNT_C_lMaxName ||
        R3SYS_FileRead(f, szName, ulLength) != ulLength)
        return 0;
    for (uint32_t i = 0; i < ulLength; i++)
        if (a->bXor)
            szName[i] = (char)(szName[i] ^ a->ucKey);
    szName[ulLength] = '\0';
    return 1;
}

static void r3cnt_vFree(r3cnt_tdstArchive *a)
{
    free(a->a_szPaths);
    free(a->a_stEntries);
    memset(a, 0, sizeof *a);
}

/* Lit la table d'une archive (chemins et fichiers, indices de chemin encore locaux)
 * EN: Reads the table of an archive (paths and files, path indices still local) */
static int r3cnt_bReadArchive(const char *szHost, r3cnt_tdstArchive *a)
{
    R3SYS_File *f = R3SYS_FileOpen(szHost, "rb");
    uint8_t a3_uc[3], ucSum;
    int bOk = 0;
    memset(a, 0, sizeof *a);
    if (f == NULL)
        return 0;
    if (!r3cnt_bReadU32(f, &a->ulNbPaths) || !r3cnt_bReadU32(f, &a->ulNbEntries) || R3SYS_FileRead(f, a3_uc, 3) != 3 ||
        a->ulNbPaths > 4096 || a->ulNbEntries > 1000000)
        goto fin;
    a->bXor = a3_uc[0];
    a->bChecksum = a3_uc[1];
    a->ucKey = a3_uc[2];
    a->a_szPaths = calloc(a->ulNbPaths ? a->ulNbPaths : 1, sizeof *a->a_szPaths);
    a->a_stEntries = calloc(a->ulNbEntries ? a->ulNbEntries : 1, sizeof *a->a_stEntries);
    for (uint32_t i = 0; i < a->ulNbPaths; i++)
        if (!r3cnt_bReadName(f, a, a->a_szPaths[i]))
            goto fin;
    if (R3SYS_FileRead(f, &ucSum, 1) != 1)
        goto fin;
    for (uint32_t i = 0; i < a->ulNbEntries; i++) {
        r3cnt_tdstEntry *e = &a->a_stEntries[i];
        uint32_t ulPath;
        if (!r3cnt_bReadU32(f, &ulPath) || !r3cnt_bReadName(f, a, e->szName) ||
            R3SYS_FileRead(f, e->a4_ucKey, 4) != 4 || !r3cnt_bReadU32(f, &e->ulChecksum) ||
            !r3cnt_bReadU32(f, &e->ulPos) || !r3cnt_bReadU32(f, &e->ulSize))
            goto fin;
        e->lPath = (int32_t)ulPath;
        if (e->lPath >= (int32_t)a->ulNbPaths)
            goto fin;
    }
    R3SYS_FileSeek(f, 0, 2);
    a->llSize = R3SYS_FileTell(f);
    bOk = a->llSize > 0;
fin:
    R3SYS_FileClose(f);
    if (!bOk)
        r3cnt_vFree(a);
    return bOk;
}

/* ---- Écriture de la table fusionnée ---- | EN: ---- Writing the merged table ---- */
typedef struct r3cnt_tdstOut {
    uint8_t *p_ucData;
    size_t ulSize, ulCapacity;
} r3cnt_tdstOut;

static void r3cnt_vPut(r3cnt_tdstOut *o, const void *p_vSrc, size_t ulBytes)
{
    if (o->ulSize + ulBytes > o->ulCapacity) {
        o->ulCapacity = (o->ulSize + ulBytes) * 2 + 4096;
        o->p_ucData = realloc(o->p_ucData, o->ulCapacity);
    }
    memcpy(o->p_ucData + o->ulSize, p_vSrc, ulBytes);
    o->ulSize += ulBytes;
}

static void r3cnt_vPutU32(r3cnt_tdstOut *o, uint32_t ulValue)
{
    uint8_t a4[4] = {(uint8_t)ulValue, (uint8_t)(ulValue >> 8), (uint8_t)(ulValue >> 16), (uint8_t)(ulValue >> 24)};
    r3cnt_vPut(o, a4, 4);
}

static void r3cnt_vPutName(r3cnt_tdstOut *o, const char *szName, uint8_t bXor, uint8_t ucKey, uint8_t *p_ucSum)
{
    size_t n = strlen(szName);
    r3cnt_vPutU32(o, (uint32_t)n);
    for (size_t i = 0; i < n; i++) {
        uint8_t c = (uint8_t)szName[i];
        if (p_ucSum != NULL)
            *p_ucSum = (uint8_t)(*p_ucSum + c);
        if (bXor)
            c ^= ucKey;
        r3cnt_vPut(o, &c, 1);
    }
}

/* Chemin fusionné de chemin local : ajouté s'il manque | EN: Merged path of a local path: added if missing */
static int32_t r3cnt_lMergedPath(char (*a_szPaths)[R3CNT_C_lMaxName], uint32_t *p_ulNb, const char *szPath)
{
    for (uint32_t i = 0; i < *p_ulNb; i++)
        if (strcasecmp(a_szPaths[i], szPath) == 0)
            return (int32_t)i;
    strcpy(a_szPaths[*p_ulNb], szPath);
    return (int32_t)(*p_ulNb)++;
}

/* « …\X.cnt » (chemin de l'hôte) → « …\X_k.cnt » | EN: "…\X.cnt" (host path) → "…\X_k.cnt" */
static int r3cnt_bPartPath(const char *szHost, int k, char *szOut, size_t ulOut)
{
    size_t n = strlen(szHost);
    if (n < 4 || strcasecmp(szHost + n - 4, ".cnt") != 0 || n + 3 > ulOut)
        return 0;
    snprintf(szOut, ulOut, "%.*s_%d%s", (int)(n - 4), szHost, k, szHost + n - 4);
    return 1;
}

R3SYS_File *R3_p_stOpenSplitConcatFile(const char *szHost)
{
    char a2_szPart[2][1024];
    r3cnt_tdstArchive a2_stArchive[2];
    char (*a_szPaths)[R3CNT_C_lMaxName];
    r3cnt_tdstEntry *a_stMerged;
    uint32_t ulNbPaths = 0, ulNbMerged = 0, ulPos;
    r3cnt_tdstOut stOut = {0};
    R3SYS_FilePart a3_stParts[3];
    R3SYS_File *f = NULL;
    uint8_t ucSum = 0, a3_uc[3];
    int64_t llHeader, a2_llBase[2];

    for (int k = 0; k < 2; k++)
        if (!r3cnt_bPartPath(szHost, k + 1, a2_szPart[k], sizeof a2_szPart[k]))
            return NULL;
    if (!r3cnt_bReadArchive(a2_szPart[0], &a2_stArchive[0]))
        return NULL;
    if (!r3cnt_bReadArchive(a2_szPart[1], &a2_stArchive[1])) {
        r3cnt_vFree(&a2_stArchive[0]);
        return NULL;
    }
    a_szPaths = calloc(a2_stArchive[0].ulNbPaths + a2_stArchive[1].ulNbPaths + 1, sizeof *a_szPaths);
    a_stMerged = calloc(a2_stArchive[0].ulNbEntries + a2_stArchive[1].ulNbEntries + 1, sizeof *a_stMerged);

    /* fichiers : tous ceux de la première archive, puis ceux de la seconde absents de la première
     * EN: files: all those of the first archive, then those of the second absent from the first */
    for (int k = 0; k < 2; k++) {
        const r3cnt_tdstArchive *a = &a2_stArchive[k];
        for (uint32_t i = 0; i < a->ulNbEntries; i++) {
            r3cnt_tdstEntry e = a->a_stEntries[i];
            int bDouble = 0;
            e.lPath = e.lPath < 0 ? -1 : r3cnt_lMergedPath(a_szPaths, &ulNbPaths, a->a_szPaths[e.lPath]);
            if (k == 1)
                for (uint32_t j = 0; j < ulNbMerged && !bDouble; j++)
                    bDouble = a_stMerged[j].lPath == e.lPath && strcasecmp(a_stMerged[j].szName, e.szName) == 0;
            if (bDouble)
                continue;
            e.iArchive = k;
            a_stMerged[ulNbMerged++] = e;
        }
    }

    /* table fusionnée (avec les réglages de chiffrement de la première archive), puis les deux archives entières
     * EN: merged table (with the encryption settings of the first archive), then the two whole archives */
    r3cnt_vPutU32(&stOut, ulNbPaths);
    r3cnt_vPutU32(&stOut, ulNbMerged);
    a3_uc[0] = a2_stArchive[0].bXor;
    a3_uc[1] = a2_stArchive[0].bChecksum;
    a3_uc[2] = a2_stArchive[0].ucKey;
    r3cnt_vPut(&stOut, a3_uc, 3);
    for (uint32_t i = 0; i < ulNbPaths; i++)
        r3cnt_vPutName(&stOut, a_szPaths[i], a3_uc[0], a3_uc[2], &ucSum);
    r3cnt_vPut(&stOut, &ucSum, 1);
    llHeader = (int64_t)stOut.ulSize;
    for (uint32_t i = 0; i < ulNbMerged; i++)
        llHeader += 4 + 4 + (int64_t)strlen(a_stMerged[i].szName) + 4 + 4 + 4 + 4;
    a2_llBase[0] = llHeader;
    a2_llBase[1] = llHeader + a2_stArchive[0].llSize;
    if (a2_llBase[1] + a2_stArchive[1].llSize > (int64_t)UINT32_MAX)
        goto fin;                              /* positions sur 32 bits | EN: 32-bit positions */
    for (uint32_t i = 0; i < ulNbMerged; i++) {
        const r3cnt_tdstEntry *e = &a_stMerged[i];
        int k = e->iArchive;
        r3cnt_vPutU32(&stOut, (uint32_t)e->lPath);
        r3cnt_vPutName(&stOut, e->szName, a3_uc[0], a3_uc[2], NULL);
        r3cnt_vPut(&stOut, e->a4_ucKey, 4);
        r3cnt_vPutU32(&stOut, e->ulChecksum);
        ulPos = (uint32_t)((int64_t)e->ulPos + a2_llBase[k]);
        r3cnt_vPutU32(&stOut, ulPos);
        r3cnt_vPutU32(&stOut, e->ulSize);
    }
    if ((int64_t)stOut.ulSize != llHeader)
        goto fin;

    a3_stParts[0] = (R3SYS_FilePart){NULL, stOut.p_ucData, 0, (int64_t)stOut.ulSize};
    a3_stParts[1] = (R3SYS_FilePart){a2_szPart[0], NULL, 0, a2_stArchive[0].llSize};
    a3_stParts[2] = (R3SYS_FilePart){a2_szPart[1], NULL, 0, a2_stArchive[1].llSize};
    f = R3SYS_FileOpenParts(a3_stParts, 3);
    fprintf(stderr, "[données PC] %s : %u + %u fichiers fusionnés en %u (%u chemins)\n", szHost,
            a2_stArchive[0].ulNbEntries, a2_stArchive[1].ulNbEntries, ulNbMerged, ulNbPaths);
fin:
    free(stOut.p_ucData);
    free(a_szPaths);
    free(a_stMerged);
    r3cnt_vFree(&a2_stArchive[0]);
    r3cnt_vFree(&a2_stArchive[1]);
    return f;
}
