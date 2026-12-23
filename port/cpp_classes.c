/*
 * port/cpp_classes.c — classes C++ des bibliothèques du portage Mac (ZonicLib, MacDoze, IndirectX, MSL C++) que le
 * jeu appelle, réécrites en C pour le portage natif. Déclarations côté jeu : src/platform/r3_port.h (noms lisibles
 * en natif, noms d'import décorés au banc).
 *
 * Les dispositions suivent celles que le jeu lit lui-même (src/platform/r3_port.h, src/main/cstring_v11.h) :
 *   - CString : représentation std::wstring (taille, ?, références, caractères), que le jeu libère en ligne avec
 *     R3_Delete ; le tampon 8 bits (GetNarrow, GetISO_8859_1) est rangé dans les 8 derniers octets de l'objet et
 *     rendu par ReleaseBuffer ;
 *   - CMacGame : une table de méthodes dont le jeu n'appelle que les entrées 15 et 16 (options d'affichage).
 * Les données et fonctions que le jeu lit par une entrée du TOC (imports de bibliothèques) sont définies ici sous
 * le nom R3_IMP_<import> (tools/native/gen_globals.py).
 *
 * EN: port/cpp_classes.c — C++ classes of the Mac port's libraries (ZonicLib, MacDoze, IndirectX, MSL C++) that
 * the game calls, rewritten in C for the native port. Game-side declarations: src/platform/r3_port.h (readable
 * names in native builds, decorated import names on the test bench).
 *
 * The layouts follow those the game itself reads (src/platform/r3_port.h, src/main/cstring_v11.h):
 *   - CString: std::wstring representation (size, ?, references, characters), which the game frees inline with
 *     R3_Delete; the 8-bit buffer (GetNarrow, GetISO_8859_1) is stored in the last 8 bytes of the object and
 *     released by ReleaseBuffer;
 *   - CMacGame: a method table of which the game only calls entries 15 and 16 (display options).
 * The data and functions that the game reads through a TOC entry (library imports) are defined here under the
 * name R3_IMP_<import> (tools/native/gen_globals.py).
 */
#include "host/r3_host.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sys/r3_sys.h"

void *R3_New(size_t ulSize);
void R3_Delete(void *p_vBlock);
uint32_t GetPrivateProfileStringA(const char *, const char *, const char *, char *, uint32_t, const char *);
uint32_t GetPrivateProfileIntA(const char *, const char *, int32_t, const char *);
int32_t WritePrivateProfileStringA(const char *, const char *, const char *, const char *);

/* Réglages du portage (équivalent des « Rayman 3 Preferences » du Mac) : fichier .ini hors du dossier du jeu, donc
 * dans le dossier de l'utilisateur (port/r3_path.c).
 * EN: Port settings (equivalent of the Mac's "Rayman 3 Preferences"): .ini file outside the game directory, thus
 * in the user's directory (port/r3_path.c). */
#define R3_C_szPrefsFile "\\Preferences\\Rayman3Port.ini"
#define R3_C_szPrefsSection "Rayman3"

/* ---- CString ---- */
typedef struct r3_tdstWStringRep {   /* = R3_tdstWStringRep */
    uint32_t ulSize;
    uint32_t ulUnknown04;
    uint32_t ulRefCount;
    const uint16_t *p_wData;
} r3_tdstWStringRep;

typedef struct r3_tdstCString {      /* = R3_CString (natif : pointeurs de 8 octets)
                                      * EN: = R3_CString (native: 8-byte pointers) */
    r3_tdstWStringRep *p_stRep;
    const void *p_vVTable;
    char *szNarrow;                  /* aUnknown08 : tampon 8 bits de GetNarrow / GetISO_8859_1
                                      * EN: aUnknown08: 8-bit buffer of GetNarrow / GetISO_8859_1 */
} r3_tdstCString;

/* Table de méthodes de la classe : celle du jeu (R3_g_stCStringVTable, globale des données du jeu).
 * EN: Method table of the class: the game's (R3_g_stCStringVTable, a global of the game data). */
extern const void *const R3_g_stCStringVTable[2];

/* Texte 8 bits du jeu : Mac Roman (codage par défaut de CString sur Mac). Les caractères ≥ 0x80 utiles au jeu
 * (accents des langues européennes) sont convertis par cette table vers Unicode.
 * EN: 8-bit game text: Mac Roman (default CString encoding on Mac). The characters ≥ 0x80 useful to the game
 * (accents of European languages) are converted to Unicode by this table. */
static const uint16_t r3_a_uwMacRoman[128] = {
    0x00C4, 0x00C5, 0x00C7, 0x00C9, 0x00D1, 0x00D6, 0x00DC, 0x00E1, 0x00E0, 0x00E2, 0x00E4, 0x00E3, 0x00E5, 0x00E7,
    0x00E9, 0x00E8, 0x00EA, 0x00EB, 0x00ED, 0x00EC, 0x00EE, 0x00EF, 0x00F1, 0x00F3, 0x00F2, 0x00F4, 0x00F6, 0x00F5,
    0x00FA, 0x00F9, 0x00FB, 0x00FC, 0x2020, 0x00B0, 0x00A2, 0x00A3, 0x00A7, 0x2022, 0x00B6, 0x00DF, 0x00AE, 0x00A9,
    0x2122, 0x00B4, 0x00A8, 0x2260, 0x00C6, 0x00D8, 0x221E, 0x00B1, 0x2264, 0x2265, 0x00A5, 0x00B5, 0x2202, 0x2211,
    0x220F, 0x03C0, 0x222B, 0x00AA, 0x00BA, 0x03A9, 0x00E6, 0x00F8, 0x00BF, 0x00A1, 0x00AC, 0x221A, 0x0192, 0x2248,
    0x2206, 0x00AB, 0x00BB, 0x2026, 0x00A0, 0x00C0, 0x00C3, 0x00D5, 0x0152, 0x0153, 0x2013, 0x2014, 0x201C, 0x201D,
    0x2018, 0x2019, 0x00F7, 0x25CA, 0x00FF, 0x0178, 0x2044, 0x20AC, 0x2039, 0x203A, 0xFB01, 0xFB02, 0x2021, 0x00B7,
    0x201A, 0x201E, 0x2030, 0x00C2, 0x00CA, 0x00C1, 0x00CB, 0x00C8, 0x00CD, 0x00CE, 0x00CF, 0x00CC, 0x00D3, 0x00D4,
    0xF8FF, 0x00D2, 0x00DA, 0x00DB, 0x00D9, 0x0131, 0x02C6, 0x02DC, 0x00AF, 0x02D8, 0x02D9, 0x02DA, 0x00B8, 0x02DD,
    0x02DB, 0x02C7,
};

void R3_vCStringSetText(r3_tdstCString *p_stThis, const char *szText, int32_t lLength)
{
    size_t n = szText ? (lLength < 0 ? strlen(szText) : (size_t)lLength) : 0;
    r3_tdstWStringRep *p_stRep = R3_New(sizeof *p_stRep);
    uint16_t *p_wData = R3_New((n + 1) * sizeof(uint16_t));
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)szText[i];
        p_wData[i] = c < 0x80 ? c : r3_a_uwMacRoman[c - 0x80];
    }
    p_wData[n] = 0;
    p_stRep->ulSize = (uint32_t)n;
    p_stRep->ulUnknown04 = (uint32_t)n;
    p_stRep->ulRefCount = 1;
    p_stRep->p_wData = p_wData;
    p_stThis->p_stRep = p_stRep;
    p_stThis->p_vVTable = R3_g_stCStringVTable;
    p_stThis->szNarrow = NULL;
}

void R3_CString_Construct(r3_tdstCString *p_stThis, const char *szText, int32_t lLength, uint32_t ulEncoding)
{
    (void)ulEncoding;
    R3_vCStringSetText(p_stThis, szText, lLength);
}

void R3_CString_ReleaseBuffer(r3_tdstCString *p_stThis)
{
    free(p_stThis->szNarrow);
    p_stThis->szNarrow = NULL;
}

/* Texte 8 bits (Mac Roman pour GetNarrow, ISO 8859-1 pour GetISO_8859_1 : les caractères non représentables
 * deviennent « ? ») ; tampon gardé dans l'objet jusqu'à ReleaseBuffer
 * EN: 8-bit text (Mac Roman for GetNarrow, ISO 8859-1 for GetISO_8859_1: unrepresentable characters become "?");
 * buffer kept in the object until ReleaseBuffer */
static const char *r3_szNarrow(const r3_tdstCString *p_stThis, int bLatin1)
{
    r3_tdstCString *p_stMutable = (r3_tdstCString *)p_stThis;
    uint32_t n = p_stThis->p_stRep ? p_stThis->p_stRep->ulSize : 0;
    char *s = malloc(n + 1);
    for (uint32_t i = 0; i < n; i++) {
        uint16_t w = p_stThis->p_stRep->p_wData[i];
        char c = '?';
        if (w < 0x80 || (bLatin1 && w < 0x100))
            c = (char)w;
        else if (!bLatin1)
            for (int k = 0; k < 128; k++)
                if (r3_a_uwMacRoman[k] == w) {
                    c = (char)(0x80 + k);
                    break;
                }
        s[i] = c;
    }
    s[n] = '\0';
    free(p_stMutable->szNarrow);
    p_stMutable->szNarrow = s;
    return s;
}

const char *R3_CString_GetNarrow(const r3_tdstCString *p_stThis, uint32_t ulEncoding)
{
    (void)ulEncoding;
    return r3_szNarrow(p_stThis, 0);
}
const char *R3_CString_GetISO_8859_1(const r3_tdstCString *p_stThis) { return r3_szNarrow(p_stThis, 1); }

/* std::wstring::compare(pos, n1, s, n2) (fragment 0x163cb0, nom tronqué « CFUlUlPCwUl »)
 * EN: std::wstring::compare(pos, n1, s, n2) (fragment 0x163cb0, truncated name "CFUlUlPCwUl") */
int32_t R3_WString_Compare(const r3_tdstCString *p_stThis, uint32_t ulPos, uint32_t ulCount, const uint16_t *p_wText,
                           uint32_t ulTextCount)
{
    uint32_t ulSize = p_stThis->p_stRep->ulSize, n, i;
    const uint16_t *p_wData = p_stThis->p_stRep->p_wData + (ulPos < ulSize ? ulPos : ulSize);
    if (ulPos > ulSize)
        ulPos = ulSize;
    if (ulCount > ulSize - ulPos)
        ulCount = ulSize - ulPos;
    n = ulCount < ulTextCount ? ulCount : ulTextCount;
    for (i = 0; i < n; i++)
        if (p_wData[i] != p_wText[i])
            return p_wData[i] < p_wText[i] ? -1 : 1;
    return ulCount < ulTextCount ? -1 : (ulCount > ulTextCount ? 1 : 0);
}

/* Destructeur de CString lu par le jeu par une entrée du TOC (objets statiques inscrits par
 * __register_global_object)
 * EN: CString destructor read by the game through a TOC entry (static objects registered by
 * __register_global_object) */
static void r3_vCStringDestroy(void *p_vThis, int16_t wFlags)
{
    r3_tdstCString *p_stThis = p_vThis;
    (void)wFlags;
    R3_CString_ReleaseBuffer(p_stThis);
    if (p_stThis->p_stRep && --p_stThis->p_stRep->ulRefCount == 0) {
        R3_Delete((void *)p_stThis->p_stRep->p_wData);
        R3_Delete(p_stThis->p_stRep);
    }
    p_stThis->p_stRep = NULL;
}

/* ---- CMacGame ---- */
typedef struct r3_tdstVideoOptions {   /* = R3_tdstVideoOptions */
    uint32_t ulUnknown00, ulWidth, ulHeight, ulBitDepth, ulUnknown10, ulUnknown14;
} r3_tdstVideoOptions;

typedef struct r3_tdstCMacGame r3_tdstCMacGame;
typedef struct r3_tdstCMacGameVTable r3_tdstCMacGameVTable;
struct r3_tdstCMacGameVTable {
    void *a_pvUnknown[12];
    const char *(*p_fnGetFolderPath)(r3_tdstCMacGame *p_stThis, uint32_t ulType);   /* +0x30 (vague 14)
                                                                                     * EN: +0x30 (wave 14) */
    void *a_pvUnknown34[2];
    void (*p_fnLoadDisplayOptions)(r3_tdstCMacGame *p_stThis, r3_tdstVideoOptions *p_stOptions);
    void (*p_fnSaveDisplayOptions)(r3_tdstCMacGame *p_stThis, r3_tdstVideoOptions *p_stOptions);
};
struct r3_tdstCMacGame {
    const r3_tdstCMacGameVTable *p_stVTable;
};

static void r3_vLoadDisplayOptions(r3_tdstCMacGame *p_stThis, r3_tdstVideoOptions *p_stOptions)
{
    (void)p_stThis;
    memset(p_stOptions, 0, sizeof *p_stOptions);
    p_stOptions->ulWidth = GetPrivateProfileIntA(R3_C_szPrefsSection, "Width", 1024, R3_C_szPrefsFile);
    p_stOptions->ulHeight = GetPrivateProfileIntA(R3_C_szPrefsSection, "Height", 768, R3_C_szPrefsFile);
    p_stOptions->ulBitDepth = GetPrivateProfileIntA(R3_C_szPrefsSection, "BitDepth", 32, R3_C_szPrefsFile);
    p_stOptions->ulUnknown14 = GetPrivateProfileIntA(R3_C_szPrefsSection, "VideoOption0", 0, R3_C_szPrefsFile);
}

static void r3_vSaveDisplayOptions(r3_tdstCMacGame *p_stThis, r3_tdstVideoOptions *p_stOptions)
{
    char sz[16];
    (void)p_stThis;
    snprintf(sz, sizeof sz, "%u", p_stOptions->ulWidth);
    WritePrivateProfileStringA(R3_C_szPrefsSection, "Width", sz, R3_C_szPrefsFile);
    snprintf(sz, sizeof sz, "%u", p_stOptions->ulHeight);
    WritePrivateProfileStringA(R3_C_szPrefsSection, "Height", sz, R3_C_szPrefsFile);
    snprintf(sz, sizeof sz, "%u", p_stOptions->ulBitDepth);
    WritePrivateProfileStringA(R3_C_szPrefsSection, "BitDepth", sz, R3_C_szPrefsFile);
    snprintf(sz, sizeof sz, "%u", p_stOptions->ulUnknown14);
    WritePrivateProfileStringA(R3_C_szPrefsSection, "VideoOption0", sz, R3_C_szPrefsFile);
}

/* Dossiers de l'application (type Mac à quatre lettres) : 'cdpt' = dossier du jeu, vu par le jeu en chemin à la
 * Windows (port/r3_path.c : C:\Rayman3)
 * EN: Application directories (four-letter Mac type): 'cdpt' = game directory, seen by the game as a Windows-style
 * path (port/r3_path.c: C:\Rayman3) */
static const char *r3_szGetFolderPath(r3_tdstCMacGame *p_stThis, uint32_t ulType)
{
    (void)p_stThis; (void)ulType;
    return "C:\\Rayman3";
}

static const r3_tdstCMacGameVTable r3_stMacGameVTable = {{0}, r3_szGetFolderPath, {0}, r3_vLoadDisplayOptions,
                                                         r3_vSaveDisplayOptions};
static r3_tdstCMacGame r3_stMacGame = {&r3_stMacGameVTable};

r3_tdstCMacGame *R3_GetMacGame(void) { return &r3_stMacGame; }

/* Réglages lus par le jeu : « FrameRateLimit » (images par seconde au plus ; 0 évité : fn_vOneTrame divise par
 * cette valeur), « TextWorkaround ».
 * EN: Settings read by the game: "FrameRateLimit" (maximum frames per second; 0 avoided: fn_vOneTrame divides by
 * this value), "TextWorkaround". */
int32_t R3_GetGameFlag(const r3_tdstCString *p_stName)
{
    const char *szName = R3_CString_GetNarrow(p_stName, 0);
    int32_t lDefault = strcmp(szName, "FrameRateLimit") == 0 ? 60 : 0;
    return (int32_t)GetPrivateProfileIntA(R3_C_szPrefsSection, szName, lDefault, R3_C_szPrefsFile);
}

/* Code de la langue : « 00 » anglais, « 01 » français… (réglage « LanguageCode »)
 * EN: Language code: "00" English, "01" French… ("LanguageCode" setting) */
void R3_GetLanguageCode(r3_tdstCString *p_stResult, const r3_tdstCMacGame *p_stThis)
{
    char sz[8];
    (void)p_stThis;
    GetPrivateProfileStringA(R3_C_szPrefsSection, "LanguageCode", "00", sz, sizeof sz, R3_C_szPrefsFile);
    R3_vCStringSetText(p_stResult, sz, -1);
}

/* Même réglage, en texte C (pour la colle du son : langue des voix)
 * EN: Same setting, as C text (for the sound glue: voice language) */
const char *R3_szLanguageCode(void)
{
    static char sz[8];
    GetPrivateProfileStringA(R3_C_szPrefsSection, "LanguageCode", "00", sz, sizeof sz, R3_C_szPrefsFile);
    return sz;
}

void R3_GetGameVersion(r3_tdstCString *p_stResult) { R3_vCStringSetText(p_stResult, "1.0.2", -1); }

/* CTextUtilities::GetLocalisedIndString : chaînes de la ressource STR# du portage Mac (rang à partir de 1). Seule
 * la table 1004 est demandée par le jeu (src/m2d/m2d_v12.c) ; le portage Mac 1.0.2 n'a que l'anglais.
 * EN: CTextUtilities::GetLocalisedIndString: strings of the Mac port's STR# resource (index starting at 1). Only
 * table 1004 is requested by the game (src/m2d/m2d_v12.c); the Mac port 1.0.2 only has English. */
#include "mac_str1004.h"
void R3_GetLocalisedIndString(r3_tdstCString *p_stResult, int16_t wTable, int16_t wIndex)
{
    const char *sz = "";
    if (wTable == 1004 && wIndex >= 1 && wIndex <= (int16_t)(sizeof r3_a_szMacStr1004 / sizeof r3_a_szMacStr1004[0]))
        sz = r3_a_szMacStr1004[wIndex - 1];
    R3_vCStringSetText(p_stResult, sz, -1);
}

/* ---- CDisplayManager : résolutions proposées : modes plein écran de l'écran principal (hôte), sinon une liste par
 * défaut (sans écran) ----
 * EN: ---- CDisplayManager: offered resolutions: full-screen modes of the main screen (host), otherwise a default
 * list (no screen) ---- */
typedef struct r3_tdstResInfo {        /* = R3_tdstResInfo : +0x04 hauteur, +0x08 largeur (lu par le jeu)
                                        * EN: = R3_tdstResInfo: +0x04 height, +0x08 width (read by the game) */
    uint32_t ulUnknown00, ulHeight, ulWidth;
    uint8_t aUnknown0c[72 - 0x0c];
} r3_tdstResInfo;

static const uint32_t r3_a2_ulResolutions[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 960}, {1600, 1200}};
#define R3_C_lNbResolutions ((int32_t)(sizeof r3_a2_ulResolutions / sizeof r3_a2_ulResolutions[0]))

int32_t R3_GetResolutionCount(void)
{
    int n = R3HOST_DisplayModeCount();
    return n > 0 ? n : R3_C_lNbResolutions;
}

uint8_t R3_GetResolution(uint32_t ulIndex, r3_tdstResInfo *p_stResInfo)
{
    int w, h, hz;

    if (ulIndex >= (uint32_t)R3_GetResolutionCount())
        return 0;
    memset(p_stResInfo, 0, sizeof *p_stResInfo);
    if (R3HOST_DisplayModeCount() > 0) {
        R3HOST_DisplayMode((int)ulIndex, &w, &h, &hz);
        p_stResInfo->ulWidth = (uint32_t)w;
        p_stResInfo->ulHeight = (uint32_t)h;
    } else {
        p_stResInfo->ulWidth = r3_a2_ulResolutions[ulIndex][0];
        p_stResInfo->ulHeight = r3_a2_ulResolutions[ulIndex][1];
    }
    return 1;
}

/* ---- IndirectX::IdxSystem : modes du système d'affichage (masque de bits) ----
 * EN: ---- IndirectX::IdxSystem: display system modes (bit mask) ---- */
static uint32_t r3_ulIdxModes;
void R3_IdxSetMode(uint32_t eModeToSet, uint32_t eModeToClear) { r3_ulIdxModes = (r3_ulIdxModes & ~eModeToClear) | eModeToSet; }
uint8_t R3_IdxIsInMode(uint32_t eMode) { return (r3_ulIdxModes & eMode) != 0; }

/* ---- CTimeUtilities ---- */
unsigned long long R3_GetTimeInUS(void) { return R3SYS_TimeMonotonicUs(); }

/* ---- CMemBuffer (natif : pointeur, taille, pas d'agrandissement ; voir src/platform/r3_port.h) ----
 * EN: ---- CMemBuffer (native: pointer, size, growth step; see src/platform/r3_port.h) ---- */
typedef struct r3_tdstCMemBuffer {
    uint8_t *p_ucData;
    uint32_t ulSize, ulGrowBy;
} r3_tdstCMemBuffer;

void R3_CMemBuffer_Construct(r3_tdstCMemBuffer *p_stThis, uint32_t ulSize, uint32_t ulGrowBy)
{
    p_stThis->p_ucData = ulSize ? calloc(1, ulSize) : NULL;
    p_stThis->ulSize = p_stThis->p_ucData ? ulSize : 0;
    p_stThis->ulGrowBy = ulGrowBy;
}

uint8_t R3_CMemBuffer_GrowBufferToSize(r3_tdstCMemBuffer *p_stThis, uint32_t ulSize, uint8_t bKeepData)
{
    uint8_t *p;
    if (ulSize <= p_stThis->ulSize)
        return 1;
    if (p_stThis->ulGrowBy && ulSize % p_stThis->ulGrowBy)
        ulSize += p_stThis->ulGrowBy - ulSize % p_stThis->ulGrowBy;
    p = bKeepData ? realloc(p_stThis->p_ucData, ulSize) : malloc(ulSize);
    if (p == NULL)
        return 0;
    if (!bKeepData)
        free(p_stThis->p_ucData);
    p_stThis->p_ucData = p;
    p_stThis->ulSize = ulSize;
    return 1;
}

void *R3_CMemBuffer_GetBufferData(const r3_tdstCMemBuffer *p_stThis, uint32_t ulOffset)
{
    return p_stThis->p_ucData ? p_stThis->p_ucData + ulOffset : NULL;
}

static void r3_vCMemBufferDestroy(void *p_vThis, int16_t wFlags)
{
    r3_tdstCMemBuffer *p_stThis = p_vThis;
    (void)wFlags;
    free(p_stThis->p_ucData);
    p_stThis->p_ucData = NULL;
    p_stThis->ulSize = 0;
}

/* ---- Exécution C++ de CodeWarrior : objets statiques, tableaux d'objets ----
 * EN: ---- CodeWarrior C++ runtime: static objects, object arrays ---- */
typedef void (*r3_tdfnDestructor)(void *p_vThis, int16_t wFlags);
typedef void *(*r3_tdfnConstructor)(void *p_vThis);

typedef struct r3_tdstGlobalObject {
    void *p_vObject;
    r3_tdfnDestructor p_fnDestructor;
    struct r3_tdstGlobalObject *p_stNext;
} r3_tdstGlobalObject;
static r3_tdstGlobalObject *r3_p_stGlobalObjects;

static void r3_vDestroyGlobalObjects(void)
{
    while (r3_p_stGlobalObjects) {             /* ordre inverse de l'inscription, comme la MSL
                                                * EN: reverse order of registration, like MSL */
        r3_tdstGlobalObject *p = r3_p_stGlobalObjects;
        r3_p_stGlobalObjects = p->p_stNext;
        if (p->p_fnDestructor)
            p->p_fnDestructor(p->p_vObject, -1);
    }
}

/* __register_global_object(objet, destructeur, enregistrement fourni par l'appelant : non utilisé ici)
 * EN: __register_global_object(object, destructor, record supplied by the caller: not used here) */
void R3_RegisterGlobalObject(void *p_vObject, void *p_fnDestructor, void *p_vRecord)
{
    r3_tdstGlobalObject *p = malloc(sizeof *p);
    (void)p_vRecord;
    if (r3_p_stGlobalObjects == NULL)
        atexit(r3_vDestroyGlobalObjects);
    p->p_vObject = p_vObject;
    p->p_fnDestructor = (r3_tdfnDestructor)p_fnDestructor;
    p->p_stNext = r3_p_stGlobalObjects;
    r3_p_stGlobalObjects = p;
}

void R3_ConstructArray(void *p_vArray, void *p_fnConstruct, void *p_fnDestruct, size_t ulSize, size_t ulCount)
{
    (void)p_fnDestruct;                        /* nettoyage d'une exception : sans objet
                                                * EN: exception cleanup: not applicable */
    if (p_fnConstruct)
        for (size_t i = 0; i < ulCount; i++)
            ((r3_tdfnConstructor)p_fnConstruct)((uint8_t *)p_vArray + i * ulSize);
}

void R3_DestroyArray(void *p_vArray, void *p_fnDestruct, size_t ulSize, size_t ulCount)
{
    if (p_fnDestruct)
        for (size_t i = ulCount; i-- > 0;)
            ((r3_tdfnDestructor)p_fnDestruct)((uint8_t *)p_vArray + i * ulSize, 0);
}

/* ---- Imports lus par une entrée du TOC (tools/native/gen_globals.py : R3_IMP_<nom>) ----
 * EN: ---- Imports read through a TOC entry (tools/native/gen_globals.py: R3_IMP_<name>) ---- */
uint32_t R3_IMP__ftype = 0x54455854u;          /* 'TEXT' : type des fichiers créés (MSL Mac ; sans effet ici)
                                                * EN: 'TEXT': type of created files (MSL Mac; no effect here) */
uint32_t R3_IMP__fcreator = 0x3F3F3F3Fu;       /* '????' */
uint32_t R3_IMP_smDefaultTextEncoding__7CString = 0;   /* Mac Roman */
void R3_IMP___dt__10CMemBufferFv(void *p_vThis, int16_t wFlags) { r3_vCMemBufferDestroy(p_vThis, wFlags); }
void R3_IMP___dt__7CStringFv(void *p_vThis, int16_t wFlags) { r3_vCStringDestroy(p_vThis, wFlags); }

/* _current_locale de la MSL : le jeu développe toupper/tolower en ligne par la table de casse des paramètres
 * régionaux courants (src/ai_interp/msl_locale.h). Paramètres « C » : seules les lettres ASCII changent de casse.
 * EN: MSL's _current_locale: the game inlines toupper/tolower through the case table of the current locale
 * (src/ai_interp/msl_locale.h). "C" locale: only ASCII letters change case. */
typedef struct r3_tdstCtypeComponent {   /* = MSL_tdstCtypeComponent */
    char a8_cName[8];
    const uint16_t *p_uwCtypeMap;
    const uint8_t *p_ucUpperMap;
    const uint8_t *p_ucLowerMap;
} r3_tdstCtypeComponent;
typedef struct r3_tdstLocale {           /* = MSL_tdstLocale */
    void *p_stNextLocale;
    char a48_cName[48];
    void *p_stCollateComponent;
    const r3_tdstCtypeComponent *p_stCtypeComponent;
} r3_tdstLocale;

static uint8_t r3_a256_ucUpper[256], r3_a256_ucLower[256];
static r3_tdstCtypeComponent r3_stCtypeC = {"C", NULL, r3_a256_ucUpper, r3_a256_ucLower};
r3_tdstLocale R3_IMP__current_locale = {NULL, "C", NULL, &r3_stCtypeC};

__attribute__((constructor)) static void r3_vInitCaseMaps(void)
{
    for (int i = 0; i < 256; i++) {
        r3_a256_ucUpper[i] = (uint8_t)((i >= 'a' && i <= 'z') ? i - 32 : i);
        r3_a256_ucLower[i] = (uint8_t)((i >= 'A' && i <= 'Z') ? i + 32 : i);
    }
}
