/*
 * port/win32_config.c — configuration Win32 vue par le jeu : fichiers .ini (GetPrivateProfile…), registre, lancement
 * d'un lien (ShellExecuteA) et d'un programme (WinExec).
 *
 * .ini : lecture et écriture à la Windows (sections « [Nom] », lignes « clé=valeur », noms sans casse). Le fichier
 * est désigné par un chemin du jeu, traduit par port/r3_path.c (un .ini hors du dossier du jeu va dans le dossier
 * de l'utilisateur). Registre : le jeu ne le lit que pour retrouver le navigateur quand ShellExecuteA échoue ;
 * aucune clé n'existe ici (ShellExecuteA réussit par la couche système).
 *
 * Réglages du portage (\Preferences\Rayman3Port.ini, section [Rayman3]) : créés au premier lancement avec les
 * valeurs par défaut (R3_vIniCreateDefaults), et remplaçables pour un lancement par « --set Clé=Valeur »
 * (R3_bIniOverride, appelé par port/glue/r3_glue.c) : la valeur donnée est rendue à la lecture à la place de celle du
 * fichier, qui n'est pas modifié ; si le jeu écrit lui-même la clé pendant la partie (menu des options, plein
 * écran), son écriture l'emporte.
 *
 * Réglages d'un pack (reglages_pack.ini, section [Rayman3], à la racine des données, R3SYS_DataDir) : une clé absente
 * du fichier de l'utilisateur y est cherchée avant la valeur par défaut, et le fichier créé au premier lancement en
 * reprend les valeurs. Le pack active ainsi ses améliorations sans jamais écraser un choix de l'utilisateur.
 *
 * EN: port/win32_config.c — Win32 configuration seen by the game: .ini files (GetPrivateProfile…), registry, opening
 * a link (ShellExecuteA) and a program (WinExec).
 *
 * .ini: Windows-style reading and writing ("[Name]" sections, "key=value" lines, case-insensitive names). The
 * file is designated by a game path, translated by port/r3_path.c (an .ini outside the game folder goes into the
 * user folder). Registry: the game only reads it to find the browser when ShellExecuteA fails;
 * no key exists here (ShellExecuteA succeeds through the system layer).
 *
 * Port settings (\Preferences\Rayman3Port.ini, [Rayman3] section): created at first launch with the
 * default values (R3_vIniCreateDefaults), and overridable for one launch with "--set Key=Value"
 * (R3_bIniOverride, called by port/glue/r3_glue.c): the given value is returned on reads instead of that of the
 * file, which is not modified; if the game itself writes the key during the session (options menu,
 * full screen), its write wins.
 *
 * Pack settings (reglages_pack.ini, [Rayman3] section, at the data root, R3SYS_DataDir): a key missing
 * from the user's file is looked up there before the default value, and the file created at first launch takes
 * its values. The pack thus enables its enhancements without ever overwriting a user's choice.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "r3_lang.h"
#include "r3_path.h"
#include "sys/r3_sys.h"

#define R3_C_ulMaxIni (64 * 1024)
#define R3_C_szPortIni "Rayman3Port.ini"
#define R3_C_szPortIniPath "\\Preferences\\Rayman3Port.ini"
#define R3_C_szPortSection "Rayman3"
#define R3_C_szPackIni "reglages_pack.ini"

/* ---- Remplacements de la ligne de commande (--set Clé=Valeur) ----
 * EN: ---- Command-line overrides (--set Key=Value) ---- */
#define R3_C_lMaxOverrides 32
typedef struct r3_tdstOverride {
    char szKey[64], szValue[512];
    int bUsed;
} r3_tdstOverride;
static r3_tdstOverride r3_a_stOverrides[R3_C_lMaxOverrides];

/* Réglages du portage et leur valeur par défaut, dans l'ordre du fichier créé
 * EN: Port settings and their default values, in the order of the created file */
typedef struct r3_tdstSetting {
    const char *szKey, *szDefault, *szCommentFr, *szCommentEn;
} r3_tdstSetting;
/* PS Vita : l'écran (960 × 544) et les textures 16 bits (budget mémoire, docs/portage_natif.md)
 * EN: PS Vita: the screen (960 × 544) and 16-bit textures (memory budget, docs/portage_natif.md) */
#if defined(__vita__)
#define R3_C_szDefaultWidth "960"
#define R3_C_szDefaultHeight "544"
#define R3_C_szDefaultDepth "16"
#define R3_C_szDefaultFullScreen "1"
#define R3_C_szDefaultAlpha32 "1"
#else
#define R3_C_szDefaultWidth "1024"
#define R3_C_szDefaultHeight "768"
#define R3_C_szDefaultDepth "32"
#define R3_C_szDefaultFullScreen "0"
#define R3_C_szDefaultAlpha32 "0"
#endif
static const r3_tdstSetting r3_a_stSettings[] = {
    {"Width", R3_C_szDefaultWidth, "résolution en points et profondeur des couleurs (16 ou 32 : textures tex16 ou tex32) ;\r\n"
                      "; aussi réglables dans le menu des options du jeu",
     "resolution in pixels and color depth (16 or 32: tex16 or tex32 textures);\r\n"
     "; also set in the options menu of the game"},
    {"Height", R3_C_szDefaultHeight, NULL, NULL},
    {"BitDepth", R3_C_szDefaultDepth, NULL, NULL},
    {"VideoOption0", "0", "option d'affichage rangée par le menu du jeu (rôle inconnu)",
     "display option stored by the game menu (role unknown)"},
    {"FullScreen", R3_C_szDefaultFullScreen, "plein écran (1) ou fenêtre (0) ; aussi Option+Entrée ou Cmd+Ctrl+F en jeu",
     "full screen (1) or window (0); also Option+Enter or Cmd+Ctrl+F in game"},
    {"MaxFPS", "60", "limite du portage, images par seconde (0 : aucune ; le jeu garde FrameRateLimit, ci-dessous)",
     "limit of the port, frames per second (0: none; the game keeps FrameRateLimit, below)"},
    {"ShowFPS", "0", "compteur d'images par seconde dans le titre de la fenêtre (1)",
     "frame rate counter in the window title (1)"},
    {"Stretch2D", "0", "2D (compteurs, menus, textes) étirée sur écran large comme à l'origine (1) ; 0 : gardée en\r\n"
                       "; 4:3 au centre (la 3D, elle, voit plus large dans tous les cas)",
     "2D (counters, menus, texts) stretched on wide screens as in the original (1); 0: kept in 4:3\r\n"
     "; at the center (3D always shows a wider view)"},
    {"AdaptiveSync", "0", "synchronisation adaptative du jeu d'origine (1) : après une image lente, bride à 36 images/s\r\n"
                          "; pendant ~1,6 s ; 0 : cadence tenue par MaxFPS et la synchronisation verticale",
     "adaptive sync of the original game (1): after a slow frame, holds 36 fps for about 1.6 s;\r\n"
     "; 0: rate kept by MaxFPS and vertical sync"},
    {"FrameRateLimit", "60", "limiteur de cadence du jeu lui-même (0 : aucun ; avec MaxFPS=0 : sans limite, pour des\r\n"
                              "; mesures seulement)",
     "frame limiter of the game itself (0: none; with MaxFPS=0: no limit, for measurements only)"},
    {"LanguageCode", "00", "langue des textes (00 anglais, 01 français...)",
     "language of the game texts (00 English, 01 French...)"},
    {"PCVideosDir", "", "dossier des films .bik de la version PC, préférés aux films du Mac (vide : aucun ;\r\n"
                        "; avec une installation PC, son dossier « videos » est trouvé sans ce réglage)",
     "folder of the .bik movies of the PC version, preferred to the Mac movies (empty: none;\r\n"
     "; with a PC installation, its \"videos\" folder is found without this setting)"},
    {"FilmsDir", "", "dossier de films HD ou convertis (.mp4, .bik, .xmv), préférés à ceux du PC et du Mac (vide : le\r\n"
                     "; dossier « films » des données, s'il existe)",
     "folder of HD or converted movies (.mp4, .bik, .xmv), preferred to those of the PC and Mac (empty: the\r\n"
     "; \"films\" folder of the data, if it exists)"},
    {"VideoSource", "", "« mac » : garder les films du Mac même si des .bik sont là",
     "\"mac\": keep the Mac movies even if .bik files are there"},
    {"XboxGrading", "0", "« restauré » : étalonnage de l'éclairage précalculé de la version Xbox de 2003 (1) ;\r\n"
                         "; avec les .spc de la Xbox (XboxDataDir ou pack), teinte propre à chaque niveau en plus",
     "\"restored\": grading of the precomputed lighting of the 2003 Xbox version (1);\r\n"
     "; with the Xbox .spc files (XboxDataDir or pack), also a tint for each level"},
    {"XboxGlow", "0", "« restauré » : halo des objets lumineux de la version Xbox de 2003 (1) ; demande\r\n"
                      "; les .spc de la Xbox (XboxDataDir ou pack), qui listent les textures : sans eux, aucun effet",
     "\"restored\": halo of bright objects of the 2003 Xbox version (1); needs the\r\n"
     "; Xbox .spc files (XboxDataDir or pack), which list the textures: no effect without them"},
    {"XboxScreenFx", "0", "« restauré » : effets d'écran lancés par les scripts de la version Xbox (contours à la\r\n"
                          "; libération des cages…) (1)",
     "\"restored\": screen effects started by the scripts of the Xbox version (outlines when cages are\r\n"
     "; freed...) (1)"},
    {"XboxLensDrops", "0", "« restauré » : gouttes d'eau sur l'objectif sous la pluie, effet coupé de la version Xbox (1)",
     "\"restored\": water drops on the lens in the rain, an effect cut from the Xbox version (1)"},
    {"XboxMirrorBlur", "0", "« restauré » : reflets des miroirs et de l'eau rendus à part puis recopiés légèrement flous,\r\n"
                            "; comme sur la version Xbox de 2003 (1)",
     "\"restored\": reflections in mirrors and water drawn apart then copied back slightly blurred,\r\n"
     "; as on the 2003 Xbox version (1)"},
    {"XboxDataDir", "", "dossier d'une extraction de la version Xbox (celui qui contient gamedatabin) : lu, jamais copié ;\r\n"
                        "; vide : les .spc rangés dans les données du jeu par un pack",
     "folder of an extracted Xbox version (the one that contains gamedatabin): read, never copied;\r\n"
     "; empty: the .spc files placed in the game data by a pack"},
    {"TexturesAlpha32", R3_C_szDefaultAlpha32, "en 16 bits : textures à dégradé de transparence (brumes, fumées, ombres)\r\n"
                       "; lues dans tex32.cnt (1), l'alpha 4 bits de tex16 marquant leurs bords ; 0 : comme à l'origine",
     "in 16-bit color: textures with a transparency gradient (mists, smoke, shadows) read in tex32.cnt (1),\r\n"
     "; since the 4-bit alpha of tex16 shows their edges; 0: as in the original"},
    {"TexturePack", "1", "textures remplaçantes d'un pack (dossier « remplacements » des données) : 1 si présentes",
     "replacement textures of a pack (\"remplacements\" folder of the data): 1 if present"},
};

static int r3_bIsPortIni(const char *szFileName)
{
    size_t n = szFileName ? strlen(szFileName) : 0, k = strlen(R3_C_szPortIni);
    return n >= k && strcasecmp(szFileName + n - k, R3_C_szPortIni) == 0;
}

static r3_tdstOverride *r3_p_stOverride(const char *szSection, const char *szKey, const char *szFileName)
{
    if (szSection == NULL || szKey == NULL || strcasecmp(szSection, R3_C_szPortSection) != 0 ||
        !r3_bIsPortIni(szFileName))
        return NULL;
    for (int i = 0; i < R3_C_lMaxOverrides; i++)
        if (r3_a_stOverrides[i].bUsed && strcasecmp(r3_a_stOverrides[i].szKey, szKey) == 0)
            return &r3_a_stOverrides[i];
    return NULL;
}

int R3_bIniOverride(const char *szSpec)
{
    const char *szEq = strchr(szSpec, '=');
    size_t n = szEq ? (size_t)(szEq - szSpec) : 0;
    int iFree = -1, bKnown = 0;
    if (n == 0 || n >= sizeof r3_a_stOverrides[0].szKey || strlen(szEq + 1) >= sizeof r3_a_stOverrides[0].szValue)
        return 0;
    for (int i = R3_C_lMaxOverrides - 1; i >= 0; i--)
        if (!r3_a_stOverrides[i].bUsed ||
            (strlen(r3_a_stOverrides[i].szKey) == n && strncasecmp(r3_a_stOverrides[i].szKey, szSpec, n) == 0))
            iFree = i;
    if (iFree < 0)
        return 0;
    memcpy(r3_a_stOverrides[iFree].szKey, szSpec, n);
    r3_a_stOverrides[iFree].szKey[n] = '\0';
    snprintf(r3_a_stOverrides[iFree].szValue, sizeof r3_a_stOverrides[iFree].szValue, "%s", szEq + 1);
    r3_a_stOverrides[iFree].bUsed = 1;
    for (size_t i = 0; i < sizeof r3_a_stSettings / sizeof r3_a_stSettings[0]; i++)
        bKnown |= strcasecmp(r3_a_stSettings[i].szKey, r3_a_stOverrides[iFree].szKey) == 0;
    fprintf(stderr, R3_TR("[réglages] %s=%s pour ce lancement%s\n", "[settings] %s=%s for this launch%s\n"), r3_a_stOverrides[iFree].szKey,
            r3_a_stOverrides[iFree].szValue, bKnown ? "" : R3_TR(" (clé inconnue du portage : appliquée telle quelle)",
                                                                     " (key unknown to the port: applied as is)"));
    return 1;
}

/* Lit tout le fichier (texte) ; NULL s'il n'existe pas.
 * EN: Reads the whole file (text); NULL if it does not exist. */
static char *r3_szReadAll(const char *szGameFile, char *szHost, size_t ulHost)
{
    R3SYS_File *f;
    char *szText;
    size_t n;
    if (!R3_bHostPath(szGameFile, szHost, ulHost))
        return NULL;
    f = R3SYS_FileOpen(szHost, "rb");
    if (f == NULL)
        return NULL;
    szText = malloc(R3_C_ulMaxIni + 1);
    n = R3SYS_FileRead(f, szText, R3_C_ulMaxIni);
    szText[n] = '\0';
    R3SYS_FileClose(f);
    return szText;
}

static void r3_vTrim(char **p_szStart, char **p_szEnd)
{
    while (*p_szStart < *p_szEnd && (**p_szStart == ' ' || **p_szStart == '\t'))
        (*p_szStart)++;
    while (*p_szEnd > *p_szStart && ((*p_szEnd)[-1] == ' ' || (*p_szEnd)[-1] == '\t' || (*p_szEnd)[-1] == '\r'))
        (*p_szEnd)--;
}

/* Cherche la clé ; rend 1 et la valeur (copiée, tronquée à ulSize - 1) si trouvée.
 * EN: Looks for the key; returns 1 and the value (copied, truncated to ulSize - 1) if found. */
static int r3_bIniFind(const char *szText, const char *szSection, const char *szKey, char *szValue, size_t ulSize)
{
    int bInSection = 0;
    const char *p = szText;
    while (p && *p) {
        const char *szEol = strchr(p, '\n');
        char *s = (char *)p, *e = (char *)(szEol ? szEol : p + strlen(p));
        r3_vTrim(&s, &e);
        if (s < e && *s == '[') {
            char *c = memchr(s, ']', (size_t)(e - s));
            bInSection = c && (size_t)(c - s - 1) == strlen(szSection) && strncasecmp(s + 1, szSection, (size_t)(c - s - 1)) == 0;
        } else if (bInSection && s < e && *s != ';') {
            char *q = memchr(s, '=', (size_t)(e - s));
            if (q) {
                char *ks = s, *ke = q, *vs = q + 1, *ve = e;
                r3_vTrim(&ks, &ke);
                r3_vTrim(&vs, &ve);
                if ((size_t)(ke - ks) == strlen(szKey) && strncasecmp(ks, szKey, (size_t)(ke - ks)) == 0) {
                    size_t n = (size_t)(ve - vs);
                    if (ulSize) {
                        if (n > ulSize - 1)
                            n = ulSize - 1;
                        memcpy(szValue, vs, n);
                        szValue[n] = '\0';
                    }
                    return 1;
                }
            }
        }
        p = szEol ? szEol + 1 : NULL;
    }
    return 0;
}

/* Valeur de szKey dans les réglages du pack (reglages_pack.ini des données) ; 1 si trouvée. Seulement pour le
 * fichier des réglages du portage, section [Rayman3].
 * EN: Value of szKey in the pack settings (reglages_pack.ini of the data); 1 if found. Only for the
 * port settings file, [Rayman3] section. */
static int r3_bPackFind(const char *szSection, const char *szKey, const char *szFileName, char *szValue, size_t ulSize)
{
    static char *s_szPack;
    static int s_bRead;
    if (szSection == NULL || szKey == NULL || strcasecmp(szSection, R3_C_szPortSection) != 0 ||
        !r3_bIsPortIni(szFileName))
        return 0;
    if (!s_bRead) {
        char szHost[R3_C_ulMaxPath];
        R3SYS_File *f;
        s_bRead = 1;
        snprintf(szHost, sizeof szHost, "%s%c%s", R3SYS_DataDir(), R3SYS_PathSeparator(), R3_C_szPackIni);
        f = R3SYS_FileOpen(szHost, "rb");
        if (f != NULL) {
            size_t n;
            s_szPack = malloc(R3_C_ulMaxIni + 1);
            n = R3SYS_FileRead(f, s_szPack, R3_C_ulMaxIni);
            s_szPack[n] = '\0';
            R3SYS_FileClose(f);
            fprintf(stderr, "[settings] pack settings: %s\n", szHost);
        }
    }
    return s_szPack != NULL && r3_bIniFind(s_szPack, R3_C_szPortSection, szKey, szValue, ulSize);
}

uint32_t GetPrivateProfileStringA(const char *szSection, const char *szKey, const char *szDefault, char *szResult,
                                  uint32_t ulSize, const char *szFileName)
{
    char szHost[R3_C_ulMaxPath];
    r3_tdstOverride *p_stOver = r3_p_stOverride(szSection, szKey, szFileName);
    char *szText;
    int bFound;
    if (p_stOver != NULL) {
        if (ulSize)
            snprintf(szResult, ulSize, "%s", p_stOver->szValue);
        return ulSize ? (uint32_t)strlen(szResult) : 0;
    }
    szText = r3_szReadAll(szFileName, szHost, sizeof szHost);
    bFound = szText && szSection && szKey && r3_bIniFind(szText, szSection, szKey, szResult, ulSize);
    free(szText);
    if (!bFound && ulSize)
        bFound = r3_bPackFind(szSection, szKey, szFileName, szResult, ulSize);
    if (!bFound && ulSize) {
        /* szDefault peut être szResult lui-même (src/gam/gam_load.c)
         * EN: szDefault may be szResult itself (src/gam/gam_load.c) */
        if (szDefault == NULL)
            szResult[0] = '\0';
        else if (szDefault != szResult)
            snprintf(szResult, ulSize, "%s", szDefault);
    }
    return ulSize ? (uint32_t)strlen(szResult) : 0;
}

uint32_t GetPrivateProfileIntA(const char *szSection, const char *szKey, int32_t lDefault, const char *szFileName)
{
    char szValue[64];
    char szHost[R3_C_ulMaxPath];
    r3_tdstOverride *p_stOver = r3_p_stOverride(szSection, szKey, szFileName);
    char *szText;
    int bFound;
    if (p_stOver != NULL)
        return (uint32_t)strtol(p_stOver->szValue, NULL, 10);
    szText = r3_szReadAll(szFileName, szHost, sizeof szHost);
    bFound = szText && r3_bIniFind(szText, szSection, szKey, szValue, sizeof szValue);
    free(szText);
    if (!bFound)
        bFound = r3_bPackFind(szSection, szKey, szFileName, szValue, sizeof szValue);
    return bFound ? (uint32_t)strtol(szValue, NULL, 10) : (uint32_t)lDefault;
}

/* Crée les dossiers qui mènent au fichier szHost (chemin de l'hôte)
 * EN: Creates the folders leading to the file szHost (host path) */
static void r3_vMakeParents(char *szHost)
{
    char *szSep = strrchr(szHost, '/');
    if (szSep == NULL || szSep == szHost)
        return;
    *szSep = '\0';
    for (char *q = szHost + 1; *q; q++)
        if (*q == '/') {
            *q = '\0';
            R3SYS_PathMakeDir(szHost);
            *q = '/';
        }
    R3SYS_PathMakeDir(szHost);
    *szSep = '/';
}

/* Écriture : réécrit le fichier en remplaçant (ou ajoutant) la clé dans sa section.
 * EN: Write: rewrites the file, replacing (or adding) the key in its section. */
int32_t WritePrivateProfileStringA(const char *szSection, const char *szKey, const char *szValue,
                                   const char *szFileName)
{
    char szHost[R3_C_ulMaxPath];
    char *szText = r3_szReadAll(szFileName, szHost, sizeof szHost);
    size_t ulCap = (szText ? strlen(szText) : 0) + strlen(szSection) + (szKey ? strlen(szKey) : 0) +
                   (szValue ? strlen(szValue) : 0) + 16;
    char *szOut = malloc(ulCap), *o = szOut;
    const char *p = szText ? szText : "";
    int bInSection = 0, bDone = 0, bSectionSeen = 0;
    R3SYS_File *f;
    r3_tdstOverride *p_stOver = r3_p_stOverride(szSection, szKey, szFileName);

    if (p_stOver != NULL)
        p_stOver->bUsed = 0;                   /* le jeu écrit la clé : son écriture l'emporte sur --set
                                                * EN: the game writes the key: its write wins over --set */

    while (*p) {
        const char *szEol = strchr(p, '\n');
        size_t n = szEol ? (size_t)(szEol - p + 1) : strlen(p);
        char *s = (char *)p, *e = (char *)p + n - (szEol ? 1 : 0);
        int bSkip = 0;
        r3_vTrim(&s, &e);
        if (s < e && *s == '[') {
            if (bInSection && !bDone && szKey && szValue) {      /* fin de la section : clé ajoutée
                                                                  * EN: end of section: key added */
                o += sprintf(o, "%s=%s\r\n", szKey, szValue);
                bDone = 1;
            }
            char *c = memchr(s, ']', (size_t)(e - s));
            bInSection = c && (size_t)(c - s - 1) == strlen(szSection) && strncasecmp(s + 1, szSection, (size_t)(c - s - 1)) == 0;
            bSectionSeen |= bInSection;
            bSkip = bInSection && szKey == NULL;                 /* clé NULL : section supprimée
                                                                  * EN: NULL key: section removed */
        } else if (bInSection) {
            char *q = memchr(s, '=', (size_t)(e - s));
            if (szKey == NULL)
                bSkip = 1;
            else if (q) {
                char *ks = s, *ke = q;
                r3_vTrim(&ks, &ke);
                if ((size_t)(ke - ks) == strlen(szKey) && strncasecmp(ks, szKey, (size_t)(ke - ks)) == 0) {
                    bSkip = 1;                                   /* ancienne valeur | EN: old value */
                    if (szValue && !bDone) {
                        o += sprintf(o, "%s=%s\r\n", szKey, szValue);
                        bDone = 1;
                    }
                }
            }
        }
        if (!bSkip) {
            memcpy(o, p, n);
            o += n;
        }
        p += n;
    }
    if (!bDone && szKey && szValue) {
        if (!bSectionSeen)
            o += sprintf(o, "[%s]\r\n", szSection);
        o += sprintf(o, "%s=%s\r\n", szKey, szValue);
    }
    f = R3SYS_FileOpen(szHost, "wb");
    if (f == NULL) {
        /* dossier absent (premier lancement : « \Preferences » du dossier de l'utilisateur) : créé, puis 2e essai
         * EN: missing folder (first launch: "\Preferences" of the user folder): created, then second try */
        r3_vMakeParents(szHost);
        f = R3SYS_FileOpen(szHost, "wb");
    }
    if (f) {
        R3SYS_FileWrite(f, szOut, (size_t)(o - szOut));
        R3SYS_FileClose(f);
    }
    free(szOut);
    free(szText);
    return f != NULL;
}

/* Crée \Preferences\Rayman3Port.ini avec les valeurs par défaut s'il n'existe pas (jamais modifié sinon)
 * EN: Creates \Preferences\Rayman3Port.ini with the default values if it does not exist (never modified otherwise) */
void R3_vIniCreateDefaults(void)
{
    char szHost[R3_C_ulMaxPath];
    char *szText;
    szHost[0] = '\0';
    szText = r3_szReadAll(R3_C_szPortIniPath, szHost, sizeof szHost);
    if (szText != NULL || szHost[0] == '\0') {
        free(szText);
        return;
    }
    r3_vMakeParents(szHost);
    {
        size_t ulCap = 8192, n = 0;
        char *szOut = malloc(ulCap);
        R3SYS_File *f;
        n += (size_t)snprintf(szOut + n, ulCap - n,
                              "%s[%s]\r\n",
                              R3_TR("; Rayman 3 (rayman3-source-port) : réglages, créés au premier lancement avec les "
                                    "valeurs par défaut.\r\n; Le jeu y écrit aussi (menu des options, plein écran). "
                                    "Une valeur peut être remplacée pour un\r\n; seul lancement : r3 --set "
                                    "Clé=Valeur (r3 --help).\r\n",
                                    "; Rayman 3 (rayman3-source-port): settings, created on first launch with the "
                                    "default values.\r\n; The game also writes here (options menu, full screen). "
                                    "A value can be overridden for a\r\n; single launch: r3 --set Key=Value "
                                    "(r3 --help).\r\n"),
                              R3_C_szPortSection);
        for (size_t i = 0; i < sizeof r3_a_stSettings / sizeof r3_a_stSettings[0]; i++) {
            char szPack[512];
            int bPack = r3_bPackFind(R3_C_szPortSection, r3_a_stSettings[i].szKey, R3_C_szPortIniPath, szPack,
                                     sizeof szPack);
            const char *szComment = R3_TR(r3_a_stSettings[i].szCommentFr, r3_a_stSettings[i].szCommentEn);
            if (szComment != NULL)
                n += (size_t)snprintf(szOut + n, ulCap - n, "; %s\r\n", szComment);
            n += (size_t)snprintf(szOut + n, ulCap - n, "%s=%s\r\n", r3_a_stSettings[i].szKey,
                                  bPack ? szPack : r3_a_stSettings[i].szDefault);
        }
        f = R3SYS_FileOpen(szHost, "wb");
        if (f != NULL) {
            R3SYS_FileWrite(f, szOut, n);
            R3SYS_FileClose(f);
            fprintf(stderr, "[settings] %s created with the default values\n", szHost);
        }
        free(szOut);
    }
}

/* ---- Registre : aucune clé ---- | EN: ---- Registry: no key ---- */
#define R3_ERROR_FILE_NOT_FOUND 2
int32_t RegOpenKeyExA(void *hKey, const char *szSubKey, uint32_t ulOptions, uint32_t ulSam, void **p_hResult)
{
    (void)hKey; (void)szSubKey; (void)ulOptions; (void)ulSam;
    if (p_hResult)
        *p_hResult = NULL;
    return R3_ERROR_FILE_NOT_FOUND;
}
int32_t RegQueryValueA(void *hKey, const char *szSubKey, char *szValue, int32_t *p_lSize)
{
    (void)hKey; (void)szSubKey;
    if (szValue && p_lSize && *p_lSize > 0)
        szValue[0] = '\0';
    return R3_ERROR_FILE_NOT_FOUND;
}
int32_t RegCloseKey(void *hKey) { (void)hKey; return 0; }

/* ---- Lancements ---- | EN: ---- Launches ---- */
/* ShellExecuteA : seul usage, ouvrir le site du jeu (verbe « open », adresse sans « http:// » : on l'ajoute). Rend une
 * valeur > 32 si lancé, comme Windows.
 * EN: ShellExecuteA: only use, open the game's website ("open" verb, address without "http://": we add it). Returns
 * a
 * value > 32 if launched, like Windows. */
void *ShellExecuteA(void *hWnd, const char *szOperation, const char *szFile, const char *szParameters,
                    const char *szDirectory, int32_t lShowCmd)
{
    char szUrl[512];
    (void)hWnd; (void)szOperation; (void)szParameters; (void)szDirectory; (void)lShowCmd;
    if (szFile == NULL)
        return (void *)(intptr_t)2;
    if (strstr(szFile, "://") == NULL && strncasecmp(szFile, "www.", 4) == 0)
        snprintf(szUrl, sizeof szUrl, "https://%s", szFile);
    else
        snprintf(szUrl, sizeof szUrl, "%s", szFile);
    return (void *)(intptr_t)(R3SYS_OpenUrl(szUrl) ? 42 : 2);
}

/* WinExec : lancement d'un programme (navigateur retrouvé par le registre) : jamais atteint, le registre étant
 * vide ; refusé.
 * EN: WinExec: launching a program (browser found through the registry): never reached, the registry being
 * empty; refused. */
uint32_t WinExec(const char *szCmdLine, uint32_t ulShowCmd)
{
    (void)szCmdLine; (void)ulShowCmd;
    return 2;   /* ERROR_FILE_NOT_FOUND */
}
