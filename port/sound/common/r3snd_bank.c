/*
 * port/sound/common/r3snd_bank.c — lecteur des banques .hxc (voir r3snd_bank.h, docs/son_banques.md §2).
 * Bibliothèque C standard seulement.
 * EN: port/sound/common/r3snd_bank.c — reader of the .hxc banks (see r3snd_bank.h, docs/son_banques.md §2).
 * Standard C library only.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "r3snd_bank.h"

#define R3SB_C_ulPath 1024
#define R3SB_C_ulNbBuckets 4096u
#define R3SB_C_ulNbGroups 8
#define R3SB_C_ulGroupName 64
#define R3SB_C_ulNbDirs 16
#define R3SB_C_ulNbFiles 16
#define R3SB_C_ulArenaChunk 65536u

/* ---------------------------------------------------------------------------------------------------------- *
 * Mémoire d'une banque : allocations par blocs, libérées d'un coup
 * ----------------------------------------------------------------------------------------------------------
 * EN: ---------------------------------------------------------------------------------------------------------- *
 * Memory of a bank: block allocations, freed all at once
 * ---------------------------------------------------------------------------------------------------------- */
typedef struct r3sb_tdstChunk {
    struct r3sb_tdstChunk *p_stNext;
    size_t ulUsed, ulSize;
    /* données à la suite | EN: data follows */
} r3sb_tdstChunk;

typedef struct R3SB_Bank {
    char szPath[R3SB_C_ulPath];          /* chemin de l'hôte (identité) | EN: host path (identity) */
    char szDir[R3SB_C_ulPath];           /* son dossier (fichiers externes relatifs)
                                          * EN: its directory (relative external files) */
    uint8_t *p_ucData;
    size_t ulSize;
    R3SB_Object *a_stObjects;
    uint32_t ulNbObjects;
    r3sb_tdstChunk *p_stArena;
    char a_szGroups[R3SB_C_ulNbGroups][R3SB_C_ulGroupName];
    uint32_t ulNbGroups;
    uint8_t bPending;                    /* en attente du prochain FinishLoad | EN: waiting for the next FinishLoad */
    struct R3SB_Bank *p_stNext;
} R3SB_Bank;

static void *r3sb_p_vAlloc(R3SB_Bank *p_stBank, size_t ulSize)
{
    r3sb_tdstChunk *p_stChunk = p_stBank->p_stArena;
    void *p_vOut;

    ulSize = (ulSize + 7u) & ~(size_t)7u;
    if (p_stChunk == NULL || p_stChunk->ulUsed + ulSize > p_stChunk->ulSize) {
        size_t ulChunk = ulSize > R3SB_C_ulArenaChunk ? ulSize : R3SB_C_ulArenaChunk;

        p_stChunk = malloc(sizeof *p_stChunk + ulChunk);
        if (p_stChunk == NULL)
            return NULL;
        p_stChunk->ulUsed = 0;
        p_stChunk->ulSize = ulChunk;
        p_stChunk->p_stNext = p_stBank->p_stArena;
        p_stBank->p_stArena = p_stChunk;
    }
    p_vOut = (uint8_t *)(p_stChunk + 1) + p_stChunk->ulUsed;
    p_stChunk->ulUsed += ulSize;
    memset(p_vOut, 0, ulSize);
    return p_vOut;
}

/* ---------------------------------------------------------------------------------------------------------- *
 * État global
 * ----------------------------------------------------------------------------------------------------------
 * EN: ---------------------------------------------------------------------------------------------------------- *
 * Global state
 * ---------------------------------------------------------------------------------------------------------- */
static R3SB_Bank *r3sb_p_stFirstBank;
static R3SB_Object *r3sb_a_p_stBuckets[R3SB_C_ulNbBuckets];
static char r3sb_a_szDirs[R3SB_C_ulNbDirs][R3SB_C_ulPath];
static uint32_t r3sb_ulNbDirs;
static R3SB_tdfnResolve r3sb_p_fnResolve;

typedef struct r3sb_tdstFile {
    char szPath[R3SB_C_ulPath];
    FILE *p_stFile;
} r3sb_tdstFile;
static r3sb_tdstFile r3sb_a_stFiles[R3SB_C_ulNbFiles];
static uint32_t r3sb_ulNbFiles;

/* ---------------------------------------------------------------------------------------------------------- *
 * Chemins sans casse
 * ----------------------------------------------------------------------------------------------------------
 * EN: ---------------------------------------------------------------------------------------------------------- *
 * Case-insensitive paths
 * ---------------------------------------------------------------------------------------------------------- */
void R3SB_vSetResolver(R3SB_tdfnResolve p_fnResolve)
{
    r3sb_p_fnResolve = p_fnResolve;
}

static int r3sb_bFileExists(const char *szPath)
{
    FILE *p_stFile = fopen(szPath, "rb");

    if (p_stFile == NULL)
        return 0;
    fclose(p_stFile);
    return 1;
}

/* Variante de casse k d'un composant : 0 tel quel, 1 majuscules, 2 minuscules, 3 initiale majuscule
 * EN: Case variant k of a component: 0 as is, 1 uppercase, 2 lowercase, 3 capitalized */
static void r3sb_vCase(const char *szIn, char *szOut, size_t ulOut, int k)
{
    size_t i;

    for (i = 0; szIn[i] != '\0' && i + 1 < ulOut; i++) {
        int c = (unsigned char)szIn[i];

        if (k == 1 || (k == 3 && i == 0))
            c = toupper(c);
        else if (k == 2 || k == 3)
            c = tolower(c);
        szOut[i] = (char)c;
    }
    szOut[i] = '\0';
}

/* Repli en C standard : essais des 4 casses composant par composant (au plus 4 composants)
 * EN: Standard C fallback: trials of the 4 cases component by component (at most 4 components) */
static int r3sb_bTryCases(const char *szBase, char a_szParts[][256], int iNbParts, int iPart, char *szOut,
                          size_t ulOut)
{
    int k;

    if (iPart == iNbParts) {
        if (!r3sb_bFileExists(szBase))
            return 0;
        snprintf(szOut, ulOut, "%s", szBase);
        return 1;
    }
    for (k = 0; k < 4; k++) {
        char szComp[256], szPrev[256], szNext[R3SB_C_ulPath];
        int j, bSeen = 0;

        r3sb_vCase(a_szParts[iPart], szComp, sizeof szComp, k);
        for (j = 0; j < k && !bSeen; j++) {
            r3sb_vCase(a_szParts[iPart], szPrev, sizeof szPrev, j);
            bSeen = strcmp(szPrev, szComp) == 0;
        }
        if (bSeen)
            continue;
        snprintf(szNext, sizeof szNext, "%s/%s", szBase, szComp);
        if (r3sb_bTryCases(szNext, a_szParts, iNbParts, iPart + 1, szOut, ulOut))
            return 1;
        if (iNbParts - iPart > 4)
            break;
    }
    return 0;
}

int R3SB_bResolve(const char *szDir, const char *szRel, char *szOut, size_t ulOut)
{
    char szBase[R3SB_C_ulPath], a_szParts[16][256];
    const char *p = szRel;
    int iNbParts = 0;
    size_t ulLen;

    if (r3sb_p_fnResolve != NULL)
        return r3sb_p_fnResolve(szDir, szRel, szOut, ulOut);
    snprintf(szBase, sizeof szBase, "%s", szDir);
    ulLen = strlen(szBase);
    while (ulLen > 1 && (szBase[ulLen - 1] == '/' || szBase[ulLen - 1] == '\\'))
        szBase[--ulLen] = '\0';
    while (*p != '\0') {
        size_t n = strcspn(p, "\\/");

        if (n == 2 && p[0] == '.' && p[1] == '.') {
            if (iNbParts > 0)
                iNbParts--;
            else {
                char *s = strrchr(szBase, '/');

                if (s != NULL && s != szBase)
                    *s = '\0';
            }
        } else if (n > 0 && !(n == 1 && p[0] == '.') && iNbParts < 16 && n < 256) {
            memcpy(a_szParts[iNbParts], p, n);
            a_szParts[iNbParts++][n] = '\0';
        }
        p += n;
        if (*p != '\0')
            p++;
    }
    return r3sb_bTryCases(szBase, a_szParts, iNbParts, 0, szOut, ulOut);
}

void R3SB_vAddDirectory(const char *szHostDir)
{
    uint32_t i;

    if (szHostDir == NULL || r3sb_ulNbDirs >= R3SB_C_ulNbDirs)
        return;
    for (i = 0; i < r3sb_ulNbDirs; i++)
        if (strcmp(r3sb_a_szDirs[i], szHostDir) == 0)
            return;
    snprintf(r3sb_a_szDirs[r3sb_ulNbDirs++], R3SB_C_ulPath, "%s", szHostDir);
}

void R3SB_vClearDirectories(void)
{
    r3sb_ulNbDirs = 0;
}

int R3SB_bDirectory(uint32_t ulIndex, char *szOut, size_t ulOut)
{
    if (ulIndex >= r3sb_ulNbDirs)
        return 0;
    snprintf(szOut, ulOut, "%s", r3sb_a_szDirs[ulIndex]);
    return 1;
}

/* ---------------------------------------------------------------------------------------------------------- *
 * Table des objets
 * ----------------------------------------------------------------------------------------------------------
 * EN: ---------------------------------------------------------------------------------------------------------- *
 * Object table
 * ---------------------------------------------------------------------------------------------------------- */
static uint32_t r3sb_ulHash(uint32_t ulHi, uint32_t ulLo)
{
    uint32_t h = ulHi * 0x9E3779B1u ^ (ulLo * 0x85EBCA77u);

    h ^= h >> 15;
    return h & (R3SB_C_ulNbBuckets - 1u);
}

const R3SB_Object *R3SB_p_stFindId(R3SB_UUID stId)
{
    R3SB_Object *p_stObj;

    for (p_stObj = r3sb_a_p_stBuckets[r3sb_ulHash(stId.ulHi, stId.ulLo)]; p_stObj != NULL;
         p_stObj = p_stObj->p_stNextHash)
        if (p_stObj->stId.ulHi == stId.ulHi && p_stObj->stId.ulLo == stId.ulLo)
            return p_stObj;
    return NULL;
}

const R3SB_Object *R3SB_p_stFind(uint32_t ulHi, uint32_t ulLo)
{
    R3SB_UUID stId;

    stId.ulHi = ulHi;
    stId.ulLo = ulLo;
    return R3SB_p_stFindId(stId);
}

/* ---------------------------------------------------------------------------------------------------------- *
 * Lecture petit-boutiste bornée
 * ----------------------------------------------------------------------------------------------------------
 * EN: ---------------------------------------------------------------------------------------------------------- *
 * Bounded little-endian reading
 * ---------------------------------------------------------------------------------------------------------- */
typedef struct r3sb_tdstCursor {
    const uint8_t *p_ucData;
    size_t ulSize, ulPos;
    int bError;
} r3sb_tdstCursor;

static int r3sb_bNeed(r3sb_tdstCursor *p_stCur, size_t n)
{
    if (p_stCur->bError || p_stCur->ulPos + n > p_stCur->ulSize || p_stCur->ulPos + n < p_stCur->ulPos) {
        p_stCur->bError = 1;
        return 0;
    }
    return 1;
}

static uint32_t r3sb_ulLe32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint8_t r3sb_ucU8(r3sb_tdstCursor *c)
{
    return r3sb_bNeed(c, 1) ? c->p_ucData[c->ulPos++] : 0;
}

static uint32_t r3sb_ulU32(r3sb_tdstCursor *c)
{
    uint32_t v;

    if (!r3sb_bNeed(c, 4))
        return 0;
    v = r3sb_ulLe32(c->p_ucData + c->ulPos);
    c->ulPos += 4;
    return v;
}

static float r3sb_xF32(r3sb_tdstCursor *c)
{
    uint32_t v = r3sb_ulU32(c);
    float x;

    memcpy(&x, &v, sizeof x);
    return x;
}

static R3SB_UUID r3sb_stUuid(r3sb_tdstCursor *c)
{
    R3SB_UUID u;

    u.ulHi = r3sb_ulU32(c);
    u.ulLo = r3sb_ulU32(c);
    return u;
}

/* chaîne : u32 longueur + octets (sans zéro) → copie terminée dans la mémoire de la banque
 * EN: string: u32 length + bytes (no zero) → terminated copy in the bank's memory */
static const char *r3sb_szStr(r3sb_tdstCursor *c, R3SB_Bank *p_stBank)
{
    uint32_t n = r3sb_ulU32(c);
    char *s;

    if (!r3sb_bNeed(c, n))
        return "";
    s = r3sb_p_vAlloc(p_stBank, n + 1u);
    if (s == NULL) {
        c->bError = 1;
        return "";
    }
    memcpy(s, c->p_ucData + c->ulPos, n);
    s[n] = '\0';
    c->ulPos += n;
    return s;
}

/* langue : 4 octets retournés (« \0\0rf » → « fr »), espaces et zéros ôtés
 * EN: language: 4 bytes reversed ("\0\0rf" → "fr"), spaces and zeros removed */
static void r3sb_vFourCC(r3sb_tdstCursor *c, char *szOut)
{
    int i, k = 0;

    if (!r3sb_bNeed(c, 4)) {
        szOut[0] = '\0';
        return;
    }
    for (i = 3; i >= 0; i--) {
        char ch = (char)c->p_ucData[c->ulPos + (size_t)i];

        if (ch != ' ' && ch != '\0' && k < 3)
            szOut[k++] = ch;
    }
    szOut[k] = '\0';
    c->ulPos += 4;
}

/* ---------------------------------------------------------------------------------------------------------- *
 * Fichiers externes (Data.hos, Data.hst)
 * ----------------------------------------------------------------------------------------------------------
 * EN: ---------------------------------------------------------------------------------------------------------- *
 * External files (Data.hos, Data.hst)
 * ---------------------------------------------------------------------------------------------------------- */
static int32_t r3sb_lExternalFile(const R3SB_Bank *p_stBank, const char *szName)
{
    char szPath[R3SB_C_ulPath];
    const char *szLast;
    uint32_t i;
    int bFound = R3SB_bResolve(p_stBank->szDir, szName, szPath, sizeof szPath);

    /* repli : dernier composant dans les dossiers de recherche
     * EN: fallback: last component in the search directories */
    szLast = szName + strlen(szName);
    while (szLast > szName && szLast[-1] != '\\' && szLast[-1] != '/')
        szLast--;
    for (i = 0; !bFound && i < r3sb_ulNbDirs; i++)
        bFound = R3SB_bResolve(r3sb_a_szDirs[i], szLast, szPath, sizeof szPath);
    if (!bFound)
        return -1;
    for (i = 0; i < r3sb_ulNbFiles; i++)
        if (strcmp(r3sb_a_stFiles[i].szPath, szPath) == 0)
            return (int32_t)i;
    if (r3sb_ulNbFiles >= R3SB_C_ulNbFiles)
        return -1;
    snprintf(r3sb_a_stFiles[r3sb_ulNbFiles].szPath, R3SB_C_ulPath, "%s", szPath);
    r3sb_a_stFiles[r3sb_ulNbFiles].p_stFile = NULL;
    return (int32_t)r3sb_ulNbFiles++;
}

/* ---------------------------------------------------------------------------------------------------------- *
 * Objets
 * ----------------------------------------------------------------------------------------------------------
 * EN: ---------------------------------------------------------------------------------------------------------- *
 * Objects
 * ---------------------------------------------------------------------------------------------------------- */
static void r3sb_vParseEvent(r3sb_tdstCursor *c, R3SB_Bank *b, R3SB_Event *o)
{
    uint32_t ulVersion = r3sb_ulU32(c);

    o->szName = ulVersion > 1 ? r3sb_szStr(c, b) : "";
    o->ulType = r3sb_ulU32(c);
    o->stRes = r3sb_stUuid(c);
    o->xRandom = r3sb_xF32(c);
    o->xSemaphore = r3sb_xF32(c);
    o->xF20 = r3sb_xF32(c);
    o->xF24 = r3sb_xF32(c);
}

static void r3sb_vParseWavRes(r3sb_tdstCursor *c, R3SB_Bank *b, R3SB_WavRes *o)
{
    uint32_t ulVersion = r3sb_ulU32(c), i;

    o->szName = ulVersion > 1 ? r3sb_szStr(c, b) : "";
    o->xVolumeDb = r3sb_xF32(c);
    o->xF38 = r3sb_xF32(c);
    o->xF1c = r3sb_xF32(c);
    o->ucFlags = r3sb_ucU8(c);
    o->stWave = r3sb_stUuid(c);
    if (o->ucFlags & R3SB_WAVRES_MULTILANG) {
        o->ulNbLangs = r3sb_ulU32(c);
        if (o->ulNbLangs > 64 || !r3sb_bNeed(c, (size_t)o->ulNbLangs * 12u)) {
            c->bError = 1;
            o->ulNbLangs = 0;
            return;
        }
        o->a_stLangs = r3sb_p_vAlloc(b, o->ulNbLangs * sizeof *o->a_stLangs);
        for (i = 0; o->a_stLangs != NULL && i < o->ulNbLangs; i++) {
            r3sb_vFourCC(c, o->a_stLangs[i].szCode);
            o->a_stLangs[i].stWave = r3sb_stUuid(c);
        }
    }
}

static R3SB_Item *r3sb_a_stItems(r3sb_tdstCursor *c, R3SB_Bank *b, uint32_t n, int bSwitch)
{
    R3SB_Item *a_stItems;
    uint32_t i;

    if (n > 4096 || !r3sb_bNeed(c, (size_t)n * 12u)) {
        c->bError = 1;
        return NULL;
    }
    a_stItems = r3sb_p_vAlloc(b, (n ? n : 1u) * sizeof *a_stItems);
    for (i = 0; a_stItems != NULL && i < n; i++) {
        if (bSwitch)
            a_stItems[i].ulValue = r3sb_ulU32(c);
        else
            a_stItems[i].xWeight = r3sb_xF32(c);
        a_stItems[i].stRes = r3sb_stUuid(c);
    }
    return a_stItems;
}

static void r3sb_vParseRandom(r3sb_tdstCursor *c, R3SB_Bank *b, R3SB_Random *o)
{
    (void)r3sb_ulU32(c);                 /* version */
    o->xF04 = r3sb_xF32(c);
    o->xNone = r3sb_xF32(c);
    o->ulNbItems = r3sb_ulU32(c);
    o->a_stItems = r3sb_a_stItems(c, b, o->ulNbItems, 0);
    if (o->a_stItems == NULL)
        o->ulNbItems = 0;
}

static void r3sb_vParseSwitch(r3sb_tdstCursor *c, R3SB_Bank *b, R3SB_Switch *o)
{
    (void)r3sb_ulU32(c);                 /* version */
    (void)r3sb_ulU32(c);                 /* 0 */
    o->ulSwitch = r3sb_ulU32(c);
    o->ulDefault = r3sb_ulU32(c);
    o->ulNbItems = r3sb_ulU32(c);
    o->a_stItems = r3sb_a_stItems(c, b, o->ulNbItems, 1);
    if (o->a_stItems == NULL)
        o->ulNbItems = 0;
}

/* Repères : « cue » (id, position, …, décalage en échantillons) et étiquettes « labl » de LIST/adtl
 * EN: Markers: "cue" (id, position, …, offset in samples) and "labl" labels of LIST/adtl */
static void r3sb_vParseMarkers(R3SB_Bank *b, R3SB_WaveFile *o, const uint8_t *p_ucCue, uint32_t ulCue,
                               const uint8_t *p_ucList, uint32_t ulList)
{
    uint32_t n, i;

    if (p_ucCue == NULL || ulCue < 4)
        return;
    n = r3sb_ulLe32(p_ucCue);
    if (n == 0 || n > 4096 || 4u + 24u * n > ulCue)
        return;
    o->a_stMarkers = r3sb_p_vAlloc(b, n * sizeof *o->a_stMarkers);
    if (o->a_stMarkers == NULL)
        return;
    o->ulNbMarkers = n;
    for (i = 0; i < n; i++) {
        const uint8_t *e = p_ucCue + 4 + 24 * i;
        uint32_t ulId = r3sb_ulLe32(e);
        R3SB_Marker *m = &o->a_stMarkers[i];

        m->ulSample = r3sb_ulLe32(e + 20);
        m->szLabel[0] = '\0';
        if (p_ucList != NULL && ulList >= 4 && memcmp(p_ucList, "adtl", 4) == 0) {
            uint32_t p = 4;

            while (p + 8 <= ulList) {
                uint32_t sl = r3sb_ulLe32(p_ucList + p + 4);

                if (p + 8 + sl > ulList)
                    break;
                if (memcmp(p_ucList + p, "labl", 4) == 0 && sl >= 4 && r3sb_ulLe32(p_ucList + p + 8) == ulId) {
                    uint32_t k, ulLen = sl - 4;

                    for (k = 0; k < ulLen && k + 1 < sizeof m->szLabel && p_ucList[p + 12 + k] != 0; k++)
                        m->szLabel[k] = (char)p_ucList[p + 12 + k];
                    m->szLabel[k] = '\0';
                    break;
                }
                p += 8 + sl + (sl & 1u);
            }
        }
    }
    /* ordre croissant des positions (pour la lecture) | EN: increasing order of positions (for playback) */
    for (i = 1; i < n; i++) {
        R3SB_Marker t = o->a_stMarkers[i];
        uint32_t j = i;

        while (j > 0 && o->a_stMarkers[j - 1].ulSample > t.ulSample) {
            o->a_stMarkers[j] = o->a_stMarkers[j - 1];
            j--;
        }
        o->a_stMarkers[j] = t;
    }
}

static void r3sb_vParseWaveFile(r3sb_tdstCursor *c, R3SB_Bank *b, R3SB_WaveFile *o)
{
    const char *szFile = NULL;
    const uint8_t *p, *p_ucCue = NULL, *p_ucList = NULL;
    uint32_t ulRiff, q, ulCue = 0, ulList = 0, bHaveData = 0, bHaveFmt = 0;
    size_t ulRiffStart;

    (void)r3sb_ulU32(c);                 /* version */
    o->xVolumeDb = r3sb_xF32(c);
    o->ucFlags = r3sb_ucU8(c);
    if (o->ucFlags & 1)
        szFile = r3sb_szStr(c, b);
    o->lFile = -1;
    if (!r3sb_bNeed(c, 12))
        return;
    ulRiffStart = c->ulPos;
    p = c->p_ucData + ulRiffStart;
    if (memcmp(p, "RIFF", 4) != 0 || memcmp(p + 8, "WAVE", 4) != 0) {
        c->bError = 1;
        return;
    }
    ulRiff = r3sb_ulLe32(p + 4);
    q = 12;
    while ((size_t)q + 8 <= c->ulSize - ulRiffStart && q + 8 <= 8u + ulRiff) {
        uint32_t cl = r3sb_ulLe32(p + q + 4);
        const uint8_t *d = p + q + 8;
        size_t ulAvail = c->ulSize - ulRiffStart - q - 8;
        uint32_t ulLen = cl <= ulAvail ? cl : (uint32_t)ulAvail;

        if (memcmp(p + q, "fmt ", 4) == 0 && ulLen >= 16) {
            o->uwCodec = (uint16_t)(d[0] | (d[1] << 8));
            o->uwChannels = (uint16_t)(d[2] | (d[3] << 8));
            o->ulRate = r3sb_ulLe32(d + 4);
            bHaveFmt = 1;
        } else if (memcmp(p + q, "datx", 4) == 0 && ulLen >= 8) {
            o->ulSize = r3sb_ulLe32(d);
            o->ulOffset = r3sb_ulLe32(d + 4);
            bHaveData = 1;
        } else if (memcmp(p + q, "ump3", 4) == 0 && ulLen >= 8) {
            o->ulFrames = r3sb_ulLe32(d + 4);
        } else if (memcmp(p + q, "cue ", 4) == 0) {
            p_ucCue = d;
            ulCue = ulLen;
        } else if (memcmp(p + q, "LIST", 4) == 0) {
            p_ucList = d;
            ulList = ulLen;
        } else if (memcmp(p + q, "data", 4) == 0 && !bHaveData) {
            o->ulOffset = (uint32_t)((size_t)(d - b->p_ucData));
            o->ulSize = ulLen;
        }
        q += 8 + cl + (cl & 1u);
    }
    c->ulPos = c->ulSize;                /* le RIFF va jusqu'à la fin de l'objet
                                          * EN: the RIFF runs to the end of the object */
    if (!bHaveFmt) {
        c->bError = 1;
        return;
    }
    if (szFile != NULL && bHaveData)
        o->lFile = r3sb_lExternalFile(b, szFile);
    if (o->ulFrames == 0 && o->uwCodec == R3SB_CODEC_PCM && o->uwChannels != 0)
        o->ulFrames = o->ulSize / (2u * o->uwChannels);
    r3sb_vParseMarkers(b, o, p_ucCue, ulCue, p_ucList, ulList);
}

static void r3sb_vParseProgram(r3sb_tdstCursor *c, R3SB_Program *o)
{
    static const char a_cTheme[] = "OnIsTheme";
    size_t i, n = sizeof a_cTheme;      /* avec le zéro final | EN: with the final zero */

    o->p_ucCode = c->p_ucData + c->ulPos;
    o->ulSize = (uint32_t)(c->ulSize - c->ulPos);
    for (i = 0; i + n <= o->ulSize; i++)
        if (memcmp(o->p_ucCode + i, a_cTheme, n) == 0) {
            o->bIsTheme = 1;
            break;
        }
    c->ulPos = c->ulSize;
}

static int32_t r3sb_lClass(const char *szClass)
{
    static const struct {
        const char *szName;
        int32_t lClass;
    } a_stClasses[] = {
        {"CEventResData", R3SB_CLS_EVENT},     {"CPCWavResData", R3SB_CLS_WAVRES},
        {"CRandomResData", R3SB_CLS_RANDOM},   {"CSwitchResData", R3SB_CLS_SWITCH},
        {"CPCWaveFileIdObj", R3SB_CLS_WAVEFILE}, {"CProgramResData", R3SB_CLS_PROGRAM},
        {"CActorResData", R3SB_CLS_ACTOR},
    };
    size_t i;

    for (i = 0; i < sizeof a_stClasses / sizeof a_stClasses[0]; i++)
        if (strcmp(szClass, a_stClasses[i].szName) == 0)
            return a_stClasses[i].lClass;
    return R3SB_CLS_UNKNOWN;
}

/* ---------------------------------------------------------------------------------------------------------- *
 * Banques
 * ----------------------------------------------------------------------------------------------------------
 * EN: ---------------------------------------------------------------------------------------------------------- *
 * Banks
 * ---------------------------------------------------------------------------------------------------------- */
static void r3sb_vFreeBank(R3SB_Bank *p_stBank)
{
    while (p_stBank->p_stArena != NULL) {
        r3sb_tdstChunk *p_stNext = p_stBank->p_stArena->p_stNext;

        free(p_stBank->p_stArena);
        p_stBank->p_stArena = p_stNext;
    }
    free(p_stBank->a_stObjects);
    free(p_stBank->p_ucData);
    free(p_stBank);
}

/* index en fin de fichier, puis objets ; 0 si mal formé | EN: index at end of file, then objects; 0 if malformed */
static int r3sb_bParseBank(R3SB_Bank *b)
{
    r3sb_tdstCursor c;
    uint32_t ulIndex, ulVersion, n, i, k;

    memset(&c, 0, sizeof c);
    c.p_ucData = b->p_ucData;
    c.ulSize = b->ulSize;
    ulIndex = r3sb_ulU32(&c);
    if (c.bError || (size_t)ulIndex + 12 > b->ulSize || memcmp(b->p_ucData + ulIndex, "INDX", 4) != 0)
        return 0;
    c.ulPos = (size_t)ulIndex + 4;
    ulVersion = r3sb_ulU32(&c);
    n = r3sb_ulU32(&c);
    if (ulVersion != 2 || n > 1000000u)
        return 0;
    b->a_stObjects = calloc(n ? n : 1u, sizeof *b->a_stObjects);
    if (b->a_stObjects == NULL)
        return 0;
    b->ulNbObjects = n;
    for (i = 0; i < n && !c.bError; i++) {
        R3SB_Object *o = &b->a_stObjects[i];
        uint32_t ulOff, ulSize, ulNbLangs, j;
        const char *szClass = r3sb_szStr(&c, b);
        r3sb_tdstCursor oc;

        o->p_stBank = b;
        o->stId = r3sb_stUuid(&c);
        ulOff = r3sb_ulU32(&c);
        ulSize = r3sb_ulU32(&c);
        (void)r3sb_ulU32(&c);            /* réservé | EN: reserved */
        o->ulNbLinks = r3sb_ulU32(&c);
        if (o->ulNbLinks > 100000u || !r3sb_bNeed(&c, (size_t)o->ulNbLinks * 8u))
            return 0;
        o->a_stLinks = r3sb_p_vAlloc(b, (o->ulNbLinks ? o->ulNbLinks : 1u) * sizeof *o->a_stLinks);
        if (o->a_stLinks == NULL)
            return 0;
        for (j = 0; j < o->ulNbLinks; j++)
            o->a_stLinks[j] = r3sb_stUuid(&c);
        ulNbLangs = r3sb_ulU32(&c);
        for (j = 0; j < ulNbLangs && !c.bError; j++) {
            char szCode[4];

            r3sb_vFourCC(&c, szCode);
            k = r3sb_ulU32(&c);
            if (!r3sb_bNeed(&c, (size_t)k * 8u))
                return 0;
            c.ulPos += (size_t)k * 8u;   /* liens par langue : déjà dans l'objet son
                                          * EN: links by language: already in the sound object */
        }
        o->lClass = r3sb_lClass(szClass);
        if ((size_t)ulOff + ulSize > ulIndex || ulOff < 4)
            return 0;
        /* objet : « str classe », uuid (répètent l'index), puis les champs de la classe
         * EN: object: "str class", uuid (they repeat the index), then the fields of the class */
        memset(&oc, 0, sizeof oc);
        oc.p_ucData = b->p_ucData;
        oc.ulPos = ulOff;
        oc.ulSize = (size_t)ulOff + ulSize;
        {
            uint32_t ulLen = r3sb_ulU32(&oc);
            R3SB_UUID stId;

            if (!r3sb_bNeed(&oc, ulLen) || ulLen != strlen(szClass)
                || memcmp(b->p_ucData + oc.ulPos, szClass, ulLen) != 0)
                return 0;
            oc.ulPos += ulLen;
            stId = r3sb_stUuid(&oc);
            if (stId.ulHi != o->stId.ulHi || stId.ulLo != o->stId.ulLo)
                return 0;
        }
        switch (o->lClass) {
        case R3SB_CLS_EVENT: r3sb_vParseEvent(&oc, b, &o->u.stEvent); break;
        case R3SB_CLS_WAVRES: r3sb_vParseWavRes(&oc, b, &o->u.stWavRes); break;
        case R3SB_CLS_RANDOM: r3sb_vParseRandom(&oc, b, &o->u.stRandom); break;
        case R3SB_CLS_SWITCH: r3sb_vParseSwitch(&oc, b, &o->u.stSwitch); break;
        case R3SB_CLS_WAVEFILE: r3sb_vParseWaveFile(&oc, b, &o->u.stWave); break;
        case R3SB_CLS_PROGRAM: r3sb_vParseProgram(&oc, &o->u.stProgram); break;
        default: break;                  /* acteur, inconnu : découpé seulement | EN: actor, unknown: only split out */
        }
        if (oc.bError)
            return 0;
    }
    return !c.bError && c.ulPos == b->ulSize;
}

static R3SB_Bank *r3sb_p_stFindBank(const char *szPath)
{
    R3SB_Bank *p_stBank;

    for (p_stBank = r3sb_p_stFirstBank; p_stBank != NULL; p_stBank = p_stBank->p_stNext)
        if (strcmp(p_stBank->szPath, szPath) == 0)
            return p_stBank;
    return NULL;
}

int R3SB_lLoadBankFile(const char *szHostPath)
{
    R3SB_Bank *b = r3sb_p_stFindBank(szHostPath);
    FILE *p_stFile;
    long lSize;
    uint32_t i;
    char *s;

    if (b != NULL) {
        b->bPending = 1;                 /* rangée aussi dans le prochain groupe | EN: also stored in the next group */
        return 1;
    }
    p_stFile = fopen(szHostPath, "rb");
    if (p_stFile == NULL)
        return 0;
    b = calloc(1, sizeof *b);
    if (b == NULL || fseek(p_stFile, 0, SEEK_END) != 0 || (lSize = ftell(p_stFile)) < 16
        || fseek(p_stFile, 0, SEEK_SET) != 0 || (b->p_ucData = malloc((size_t)lSize)) == NULL
        || fread(b->p_ucData, 1, (size_t)lSize, p_stFile) != (size_t)lSize) {
        fclose(p_stFile);
        if (b != NULL)
            r3sb_vFreeBank(b);
        fprintf(stderr, "[son] banque illisible : %s\n", szHostPath);
        return -1;
    }
    fclose(p_stFile);
    b->ulSize = (size_t)lSize;
    snprintf(b->szPath, sizeof b->szPath, "%s", szHostPath);
    snprintf(b->szDir, sizeof b->szDir, "%s", szHostPath);
    s = strrchr(b->szDir, '/');
    if (s != NULL)
        *s = '\0';
    else
        snprintf(b->szDir, sizeof b->szDir, ".");
    if (!r3sb_bParseBank(b)) {
        fprintf(stderr, "[son] banque mal formée : %s\n", szHostPath);
        r3sb_vFreeBank(b);
        return -1;
    }
    for (i = 0; i < b->ulNbObjects; i++) {
        R3SB_Object *o = &b->a_stObjects[i];
        uint32_t h = r3sb_ulHash(o->stId.ulHi, o->stId.ulLo);

        o->p_stNextHash = r3sb_a_p_stBuckets[h];
        r3sb_a_p_stBuckets[h] = o;
    }
    b->bPending = 1;
    b->p_stNext = r3sb_p_stFirstBank;
    r3sb_p_stFirstBank = b;
    return 1;
}

int R3SB_lLoadBank(const char *szName)
{
    char szRel[R3SB_C_ulPath], szPath[R3SB_C_ulPath];
    size_t n;
    uint32_t i;

    if (szName == NULL || *szName == '\0')
        return 0;
    n = strlen(szName);
    if (n > 4 && (szName[n - 4] == '.') && tolower((unsigned char)szName[n - 3]) == 'h'
        && tolower((unsigned char)szName[n - 2]) == 'x' && tolower((unsigned char)szName[n - 1]) == 'c')
        snprintf(szRel, sizeof szRel, "%s", szName);
    else
        snprintf(szRel, sizeof szRel, "%s.hxc", szName);
    for (i = 0; i < r3sb_ulNbDirs; i++)
        if (R3SB_bResolve(r3sb_a_szDirs[i], szRel, szPath, sizeof szPath))
            return R3SB_lLoadBankFile(szPath);
    return 0;                            /* « Can't find the bank » : sans effet
                                          * EN: "Can't find the bank": no effect */
}

void R3SB_vFinishLoad(const char *szGroup)
{
    R3SB_Bank *b;

    for (b = r3sb_p_stFirstBank; b != NULL; b = b->p_stNext) {
        uint32_t i;

        if (!b->bPending)
            continue;
        b->bPending = 0;
        for (i = 0; i < b->ulNbGroups; i++)
            if (strcmp(b->a_szGroups[i], szGroup) == 0)
                break;
        if (i == b->ulNbGroups && b->ulNbGroups < R3SB_C_ulNbGroups)
            snprintf(b->a_szGroups[b->ulNbGroups++], R3SB_C_ulGroupName, "%s", szGroup ? szGroup : "");
    }
}

static void r3sb_vUnlink(R3SB_Bank *p_stBank)
{
    R3SB_Bank **p_pstBank;
    uint32_t h;

    for (h = 0; h < R3SB_C_ulNbBuckets; h++) {
        R3SB_Object **p_pstObj = &r3sb_a_p_stBuckets[h];

        while (*p_pstObj != NULL)
            if ((*p_pstObj)->p_stBank == p_stBank)
                *p_pstObj = (*p_pstObj)->p_stNextHash;
            else
                p_pstObj = &(*p_pstObj)->p_stNextHash;
    }
    for (p_pstBank = &r3sb_p_stFirstBank; *p_pstBank != NULL; p_pstBank = &(*p_pstBank)->p_stNext)
        if (*p_pstBank == p_stBank) {
            *p_pstBank = p_stBank->p_stNext;
            break;
        }
}

int R3SB_bUnloadGroup(const char *szGroup)
{
    R3SB_Bank *b = r3sb_p_stFirstBank;
    int bFound = 0;

    while (b != NULL) {
        R3SB_Bank *p_stNext = b->p_stNext;
        uint32_t i;

        for (i = 0; i < b->ulNbGroups; i++)
            if (strcmp(b->a_szGroups[i], szGroup) == 0) {
                bFound = 1;
                memmove(b->a_szGroups[i], b->a_szGroups[i + 1], (b->ulNbGroups - i - 1) * R3SB_C_ulGroupName);
                b->ulNbGroups--;
                if (b->ulNbGroups == 0 && !b->bPending) {
                    r3sb_vUnlink(b);
                    r3sb_vFreeBank(b);
                }
                break;
            }
        b = p_stNext;
    }
    return bFound;
}

/* ---------------------------------------------------------------------------------------------------------- *
 * Cache des données de sons
 * ----------------------------------------------------------------------------------------------------------
 * EN: ---------------------------------------------------------------------------------------------------------- *
 * Sound data cache
 * ---------------------------------------------------------------------------------------------------------- */
typedef struct r3sb_tdstCache {
    int32_t lFile;
    uint32_t ulOffset, ulSize;
    uint8_t *p_ucData;
    uint32_t ulRefs;
    uint64_t ullLastUse;
    struct r3sb_tdstCache *p_stNext;
} r3sb_tdstCache;

static r3sb_tdstCache *r3sb_p_stCache;
static size_t r3sb_ulCacheBytes, r3sb_ulCacheLimit = 64u << 20;
static uint64_t r3sb_ullUseClock;

void R3SB_vSetCacheLimit(size_t ulBytes)
{
    r3sb_ulCacheLimit = ulBytes;
}

/* libère les données inutilisées les plus anciennes au-delà de la limite (ou toutes si bAll)
 * EN: frees the oldest unused data beyond the limit (or all of it if bAll) */
static void r3sb_vTrimCache(int bAll)
{
    for (;;) {
        r3sb_tdstCache **p_pstOld = NULL, **p_pst;

        if (!bAll && r3sb_ulCacheBytes <= r3sb_ulCacheLimit)
            return;
        for (p_pst = &r3sb_p_stCache; *p_pst != NULL; p_pst = &(*p_pst)->p_stNext)
            if ((*p_pst)->ulRefs == 0 && (p_pstOld == NULL || (*p_pst)->ullLastUse < (*p_pstOld)->ullLastUse))
                p_pstOld = p_pst;
        if (p_pstOld == NULL)
            return;
        {
            r3sb_tdstCache *e = *p_pstOld;

            *p_pstOld = e->p_stNext;
            r3sb_ulCacheBytes -= e->ulSize;
            free(e->p_ucData);
            free(e);
        }
    }
}

const uint8_t *R3SB_p_ucAcquireWave(const R3SB_Object *p_stObj, uint32_t *p_ulSize)
{
    const R3SB_WaveFile *w;
    r3sb_tdstCache *e;
    r3sb_tdstFile *f;

    if (p_stObj == NULL || p_stObj->lClass != R3SB_CLS_WAVEFILE)
        return NULL;
    w = &p_stObj->u.stWave;
    if (w->lFile < 0) {
        /* données dans la banque (aucun cas dans le jeu) : valables tant que la banque est chargée
         * EN: data inside the bank (no case in the game): valid as long as the bank is loaded */
        if (!(w->ucFlags & 1) && w->ulSize != 0 && (size_t)w->ulOffset + w->ulSize <= p_stObj->p_stBank->ulSize) {
            *p_ulSize = w->ulSize;
            return p_stObj->p_stBank->p_ucData + w->ulOffset;
        }
        return NULL;
    }
    for (e = r3sb_p_stCache; e != NULL; e = e->p_stNext)
        if (e->lFile == w->lFile && e->ulOffset == w->ulOffset && e->ulSize == w->ulSize) {
            e->ulRefs++;
            e->ullLastUse = ++r3sb_ullUseClock;
            *p_ulSize = e->ulSize;
            return e->p_ucData;
        }
    f = &r3sb_a_stFiles[w->lFile];
    if (f->p_stFile == NULL && (f->p_stFile = fopen(f->szPath, "rb")) == NULL)
        return NULL;
    e = calloc(1, sizeof *e);
    if (e == NULL)
        return NULL;
    e->p_ucData = malloc(w->ulSize ? w->ulSize : 1u);
    if (e->p_ucData == NULL || fseek(f->p_stFile, (long)w->ulOffset, SEEK_SET) != 0
        || fread(e->p_ucData, 1, w->ulSize, f->p_stFile) != w->ulSize) {
        free(e->p_ucData);
        free(e);
        return NULL;
    }
    e->lFile = w->lFile;
    e->ulOffset = w->ulOffset;
    e->ulSize = w->ulSize;
    e->ulRefs = 1;
    e->ullLastUse = ++r3sb_ullUseClock;
    e->p_stNext = r3sb_p_stCache;
    r3sb_p_stCache = e;
    r3sb_ulCacheBytes += w->ulSize;
    r3sb_vTrimCache(0);
    *p_ulSize = e->ulSize;
    return e->p_ucData;
}

void R3SB_vReleaseWave(const uint8_t *p_ucData)
{
    r3sb_tdstCache *e;

    for (e = r3sb_p_stCache; e != NULL; e = e->p_stNext)
        if (e->p_ucData == p_ucData) {
            if (e->ulRefs > 0)
                e->ulRefs--;
            break;
        }
    r3sb_vTrimCache(0);
}

void R3SB_vUnloadAll(void)
{
    uint32_t i;

    while (r3sb_p_stFirstBank != NULL) {
        R3SB_Bank *b = r3sb_p_stFirstBank;

        r3sb_vUnlink(b);
        r3sb_vFreeBank(b);
    }
    r3sb_vTrimCache(1);
    for (i = 0; i < r3sb_ulNbFiles; i++)
        if (r3sb_a_stFiles[i].p_stFile != NULL) {
            fclose(r3sb_a_stFiles[i].p_stFile);
            r3sb_a_stFiles[i].p_stFile = NULL;
        }
}

void R3SB_vStats(uint32_t *p_ulBanks, uint32_t *p_ulObjects, size_t *p_ulCacheBytes)
{
    R3SB_Bank *b;
    uint32_t ulBanks = 0, ulObjects = 0;

    for (b = r3sb_p_stFirstBank; b != NULL; b = b->p_stNext) {
        ulBanks++;
        ulObjects += b->ulNbObjects;
    }
    if (p_ulBanks)
        *p_ulBanks = ulBanks;
    if (p_ulObjects)
        *p_ulObjects = ulObjects;
    if (p_ulCacheBytes)
        *p_ulCacheBytes = r3sb_ulCacheBytes;
}
