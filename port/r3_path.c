/*
 * port/r3_path.c — chemins du jeu → chemins de l'hôte.
 *
 * Le jeu manipule des chemins à la Windows, parfois mêlés de « / » (« %s\%s/(étoile) ») :
 *   - lecteur facultatif (« C: »), séparateurs « \ » ou « / », chemins relatifs au dossier courant ;
 *   - le dossier courant est VIRTUEL (chdir, getcwd, SetCurrentDirectoryA) : le jeu ne change jamais celui de l'hôte ;
 *   - chemins Mac (« Volume:Dossier:Fichier ») : le portage Mac tire le dossier du jeu de GetModuleFileNameA en
 *     coupant au dernier « : » ; l'exécutable virtuel est donc « Rayman3:Rayman 3 », et le volume « Rayman3 » (seul,
 *     ou en tête d'un chemin à « : ») désigne le dossier virtuel du jeu (R3_C_szVirtualRoot).
 *
 * Correspondance (chemin virtuel normalisé, sans lecteur, composants séparés par « \ ») :
 *   \Rayman3\SaveGame\…, \Rayman3\Options\…  → dossier de l'utilisateur (R3SYS_UserDir) : écritures du jeu ;
 *   \Rayman3\GameData\SaveGame\…           → <dossier de l'utilisateur>\SaveGame\… (sauvegardes ; le Mac les met
 *                                             dans ~/Library/Preferences/UbiSoft/Rayman 3/Saved) ;
 *   \Rayman3\…                                → dossier des données (R3SYS_DataDir) ;
 *   autres chemins absolus : racine du CD (GAM_g_szRootDirectory, « \GAMEDATABIN\… ») → dossier des données ;
 *   sauf les dossiers d'écriture \SaveGame, \Options, \Preferences, \UbiSoft, \Temp, \Windows → dossier de
 *   l'utilisateur.
 * La casse est résolue composant par composant (systèmes de fichiers sensibles à la casse) : un composant absent
 * sous ce nom exact prend le nom d'une entrée qui ne diffère que par la casse ; sinon il est gardé tel quel (fichier
 * à créer).
 *
 * EN: port/r3_path.c — game paths → host paths.
 *
 * The game handles Windows-style paths, sometimes mixed with "/" ("%s\%s/(étoile)"):
 *   - optional drive ("C:"), "\" or "/" separators, paths relative to the current directory;
 *   - the current directory is VIRTUAL (chdir, getcwd, SetCurrentDirectoryA): the game never changes the host's;
 *   - Mac paths ("Volume:Folder:File"): the Mac port derives the game directory from GetModuleFileNameA by
 *     cutting at the last ":"; the virtual executable is therefore "Rayman3:Rayman 3", and the volume "Rayman3"
 *     (alone, or at the head of a ":" path) designates the virtual game directory (R3_C_szVirtualRoot).
 *
 * Mapping (normalized virtual path, without drive, components separated by "\"):
 *   \Rayman3\SaveGame\…, \Rayman3\Options\…  → user directory (R3SYS_UserDir): the game's writes;
 *   \Rayman3\GameData\SaveGame\…           → <user directory>\SaveGame\… (saves; the Mac puts them in
 *                                             ~/Library/Preferences/UbiSoft/Rayman 3/Saved);
 *   \Rayman3\…                                → data directory (R3SYS_DataDir);
 *   other absolute paths: CD root (GAM_g_szRootDirectory, "\GAMEDATABIN\…") → data directory;
 *   except the write directories \SaveGame, \Options, \Preferences, \UbiSoft, \Temp, \Windows → user directory.
 * Case is resolved component by component (case-sensitive file systems): a component absent under this exact
 * name takes the name of an entry that differs only by case; otherwise it is kept as is (file to be created).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "r3_path.h"
#include "sys/r3_sys.h"

static char r3_szCwd[R3_C_ulMaxPath] = "C:" R3_C_szVirtualRoot;

/* Chemin virtuel absolu normalisé (« \a\b », sans lecteur, sans « . » ni « .. »).
 * EN: Normalized absolute virtual path ("\a\b", without drive, without "." or ".."). */
static void r3_vNormalize(const char *szGamePath, char *szOut, size_t ulOut)
{
    char szAll[2 * R3_C_ulMaxPath];
    const char *p = szGamePath;
    char *a_szParts[128];
    int n = 0;
    size_t k = 0;

    char szMac[R3_C_ulMaxPath];
    const char *pColon = strchr(p, ':');
    if (strcmp(p, R3_C_szVolume) == 0 || (pColon && pColon - p > 1)) {
        /* chemin Mac : volume (le dossier du jeu) puis dossiers séparés par « : »
         * EN: Mac path: volume (the game directory) then folders separated by ":" */
        size_t i, j = 0;
        j += (size_t)snprintf(szMac, sizeof szMac, "%s", R3_C_szVirtualRoot);
        for (i = pColon ? (size_t)(pColon - p) : strlen(p); p[i] && j + 1 < sizeof szMac; i++)
            szMac[j++] = p[i] == ':' ? '\\' : p[i];
        szMac[j] = '\0';
        p = szMac;
    }
    if (((p[0] >= 'A' && p[0] <= 'Z') || (p[0] >= 'a' && p[0] <= 'z')) && p[1] == ':')
        p += 2;                                          /* lecteur : un seul volume virtuel
                                                          * EN: drive: a single virtual volume */
    if (*p == '\\' || *p == '/')
        snprintf(szAll, sizeof szAll, "%s", p);
    else {
        const char *c = r3_szCwd;
        if (c[0] && c[1] == ':')
            c += 2;
        snprintf(szAll, sizeof szAll, "%s\\%s", c, p);
    }
    char *szSave = NULL;
    for (char *s = strtok_r(szAll, "\\/", &szSave); s; s = strtok_r(NULL, "\\/", &szSave)) {
        if (strcmp(s, ".") == 0 || *s == '\0')
            continue;
        if (strcmp(s, "..") == 0) {
            if (n)
                n--;
            continue;
        }
        if (n < 128)
            a_szParts[n++] = s;
    }
    szOut[0] = '\0';
    for (int i = 0; i < n && k + 1 < ulOut; i++)
        k += (size_t)snprintf(szOut + k, ulOut - k, "\\%s", a_szParts[i]);
    if (n == 0)
        snprintf(szOut, ulOut, "\\");
}

/* Ajoute le composant szPart à szHost en résolvant la casse.
 * EN: Appends component szPart to szHost, resolving case. */
static void r3_vAppendResolved(char *szHost, size_t ulHost, const char *szPart)
{
    char szTry[R3_C_ulMaxPath];
    R3SYS_Stat st;
    snprintf(szTry, sizeof szTry, "%s%c%s", szHost, R3SYS_PathSeparator(), szPart);
    R3SYS_PathStat(szTry, &st);
    if (!st.bExists) {
        R3SYS_Dir *d = R3SYS_DirOpen(szHost);
        if (d) {
            const char *e;
            while ((e = R3SYS_DirNext(d, NULL)) != NULL)
                if (strcasecmp(e, szPart) == 0) {
                    snprintf(szTry, sizeof szTry, "%s%c%s", szHost, R3SYS_PathSeparator(), e);
                    break;
                }
            R3SYS_DirClose(d);
        }
    }
    snprintf(szHost, ulHost, "%s", szTry);
}

int R3_bHostPath(const char *szGamePath, char *szHost, size_t ulHost)
{
    char szVirt[R3_C_ulMaxPath], szRoot[] = R3_C_szVirtualRoot;
    const char *szRest;
    const char *szBase;
    size_t ulRoot = strlen(szRoot);

    if (szGamePath == NULL || ulHost == 0)
        return 0;
    /* chemin déjà traduit (dans le dossier des données ou de l'utilisateur de l'hôte) : gardé tel quel. Sur la Vita,
     * « ux0:data/… » serait sinon pris pour un chemin Mac (volume « ux0 ») et redoublé.
     * EN: path already translated (in the host's data or user directory): kept as is. On the Vita, "ux0:data/…"
     * would
     * otherwise be taken for a Mac path (volume "ux0") and duplicated. */
    {
        const char *a2_szBase[2] = {R3SYS_DataDir(), R3SYS_UserDir()};
        for (int i = 0; i < 2; i++) {
            size_t n = strlen(a2_szBase[i]);
            if (n > 1 && strncmp(szGamePath, a2_szBase[i], n) == 0 && (szGamePath[n] == '/' || szGamePath[n] == '\0')) {
                snprintf(szHost, ulHost, "%s", szGamePath);
                return 1;
            }
        }
    }
    r3_vNormalize(szGamePath, szVirt, sizeof szVirt);
    if (strncasecmp(szVirt, szRoot, ulRoot) == 0 && (szVirt[ulRoot] == '\\' || szVirt[ulRoot] == '\0')) {
        szRest = szVirt + ulRoot;
        if (strncasecmp(szRest, "\\GameData\\SaveGame", 18) == 0 && (szRest[18] == '\\' || szRest[18] == '\0')) {
            /* dossier des sauvegardes du jeu (fn_vSetDataPathsInBinaryMode : « GAMEDATA\SaveGame ») ; le portage
             * Mac le détourne vers ~/Library/Preferences/UbiSoft/Rayman 3/Saved (CRayman3Game::
             * GetDirectoryMappings : « GameData:SaveGame » → « Saved ») : ici, <dossier de l'utilisateur>/SaveGame
             * EN: directory of the game's saves (fn_vSetDataPathsInBinaryMode: "GAMEDATA\SaveGame"); the Mac port
             * redirects it
             * to ~/Library/Preferences/UbiSoft/Rayman 3/Saved (CRayman3Game::
             * GetDirectoryMappings: "GameData:SaveGame" → "Saved"): here, <user directory>/SaveGame */
            szRest += 9;
            szBase = R3SYS_UserDir();
        } else if (strncasecmp(szRest, "\\SaveGame", 9) == 0 || strncasecmp(szRest, "\\Options", 8) == 0)
            szBase = R3SYS_UserDir();
        else
            szBase = R3SYS_DataDir();
    } else {
        static const char *const a_szUserDirs[] = {"\\SaveGame", "\\Options", "\\Preferences", "\\UbiSoft",
                                                   "\\Temp", "\\Windows"};
        szRest = szVirt;
        szBase = R3SYS_DataDir();                        /* racine du CD | EN: CD root */
        for (size_t i = 0; i < sizeof a_szUserDirs / sizeof a_szUserDirs[0]; i++) {
            size_t n = strlen(a_szUserDirs[i]);
            if (strncasecmp(szVirt, a_szUserDirs[i], n) == 0 && (szVirt[n] == '\\' || szVirt[n] == '\0'))
                szBase = R3SYS_UserDir();
        }
    }
    snprintf(szHost, ulHost, "%s", szBase);
    {
        char szParts[R3_C_ulMaxPath];
        snprintf(szParts, sizeof szParts, "%s", szRest);
        char *szSave = NULL;
        for (char *s = strtok_r(szParts, "\\", &szSave); s; s = strtok_r(NULL, "\\", &szSave))
            r3_vAppendResolved(szHost, ulHost, s);
    }
    return 1;
}

void R3_vSetCwd(const char *szGamePath)
{
    char szVirt[R3_C_ulMaxPath];
    r3_vNormalize(szGamePath, szVirt, sizeof szVirt);
    snprintf(r3_szCwd, sizeof r3_szCwd, "C:%s", szVirt);
}

const char *R3_szGetCwd(void) { return r3_szCwd; }
