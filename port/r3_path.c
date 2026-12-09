/*
 * port/r3_path.c — chemins du jeu → chemins de l'hôte.
 *
 * Le jeu manipule des chemins à la Windows, parfois mêlés de « / » (« %s\%s/(étoile) ») :
 *   - lecteur facultatif (« C: »), séparateurs « \ » ou « / », chemins relatifs au dossier courant ;
 *   - le dossier courant est VIRTUEL (chdir, getcwd, SetCurrentDirectoryA) : le jeu ne change jamais celui de l'hôte ;
 *   - GetModuleFileNameA rend un exécutable virtuel dans R3_C_szVirtualRoot ; le dossier du jeu y correspond.
 *
 * Correspondance (chemin virtuel normalisé, sans lecteur, composants séparés par « \ ») :
 *   \Rayman3\SaveGame\…, \Rayman3\Options\…  → dossier de l'utilisateur (R3SYS_UserDir) : écritures du jeu ;
 *   \Rayman3\…                                → dossier des données (R3SYS_DataDir) ;
 *   tout autre chemin absolu (préférences du portage Mac « /UbiSoft/Ubi.ini »…) → dossier de l'utilisateur.
 * La casse est résolue composant par composant (systèmes de fichiers sensibles à la casse) : un composant absent
 * sous ce nom exact prend le nom d'une entrée qui ne diffère que par la casse ; sinon il est gardé tel quel (fichier
 * à créer).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "r3_path.h"
#include "sys/r3_sys.h"

static char r3_szCwd[R3_C_ulMaxPath] = "C:" R3_C_szVirtualRoot;

/* Chemin virtuel absolu normalisé (« \a\b », sans lecteur, sans « . » ni « .. »). */
static void r3_vNormalize(const char *szGamePath, char *szOut, size_t ulOut)
{
    char szAll[2 * R3_C_ulMaxPath];
    const char *p = szGamePath;
    char *a_szParts[128];
    int n = 0;
    size_t k = 0;

    if (((p[0] >= 'A' && p[0] <= 'Z') || (p[0] >= 'a' && p[0] <= 'z')) && p[1] == ':')
        p += 2;                                          /* lecteur : un seul volume virtuel */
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

/* Ajoute le composant szPart à szHost en résolvant la casse. */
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
    r3_vNormalize(szGamePath, szVirt, sizeof szVirt);
    if (strncasecmp(szVirt, szRoot, ulRoot) == 0 && (szVirt[ulRoot] == '\\' || szVirt[ulRoot] == '\0')) {
        szRest = szVirt + ulRoot;
        if (strncasecmp(szRest, "\\SaveGame", 9) == 0 || strncasecmp(szRest, "\\Options", 8) == 0)
            szBase = R3SYS_UserDir();
        else
            szBase = R3SYS_DataDir();
    } else {
        szRest = szVirt;
        szBase = R3SYS_UserDir();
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
