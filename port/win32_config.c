/*
 * port/win32_config.c — configuration Win32 vue par le jeu : fichiers .ini (GetPrivateProfile…), registre, lancement
 * d'un lien (ShellExecuteA) et d'un programme (WinExec).
 *
 * .ini : lecture et écriture à la Windows (sections « [Nom] », lignes « clé=valeur », noms sans casse). Le fichier
 * est désigné par un chemin du jeu, traduit par port/r3_path.c (un .ini hors du dossier du jeu va dans le dossier
 * de l'utilisateur). Registre : le jeu ne le lit que pour retrouver le navigateur quand ShellExecuteA échoue ;
 * aucune clé n'existe ici (ShellExecuteA réussit par la couche système).
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "r3_path.h"
#include "sys/r3_sys.h"

#define R3_C_ulMaxIni (64 * 1024)

/* Lit tout le fichier (texte) ; NULL s'il n'existe pas. */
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

/* Cherche la clé ; rend 1 et la valeur (copiée, tronquée à ulSize - 1) si trouvée. */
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

uint32_t GetPrivateProfileStringA(const char *szSection, const char *szKey, const char *szDefault, char *szResult,
                                  uint32_t ulSize, const char *szFileName)
{
    char szHost[R3_C_ulMaxPath];
    char *szText = r3_szReadAll(szFileName, szHost, sizeof szHost);
    int bFound = szText && szSection && szKey && r3_bIniFind(szText, szSection, szKey, szResult, ulSize);
    free(szText);
    if (!bFound && ulSize) {
        /* szDefault peut être szResult lui-même (src/gam/gam_load.c) */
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
    char *szText = r3_szReadAll(szFileName, szHost, sizeof szHost);
    int bFound = szText && r3_bIniFind(szText, szSection, szKey, szValue, sizeof szValue);
    free(szText);
    return bFound ? (uint32_t)strtol(szValue, NULL, 10) : (uint32_t)lDefault;
}

/* Écriture : réécrit le fichier en remplaçant (ou ajoutant) la clé dans sa section. */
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

    while (*p) {
        const char *szEol = strchr(p, '\n');
        size_t n = szEol ? (size_t)(szEol - p + 1) : strlen(p);
        char *s = (char *)p, *e = (char *)p + n - (szEol ? 1 : 0);
        int bSkip = 0;
        r3_vTrim(&s, &e);
        if (s < e && *s == '[') {
            if (bInSection && !bDone && szKey && szValue) {      /* fin de la section : clé ajoutée */
                o += sprintf(o, "%s=%s\r\n", szKey, szValue);
                bDone = 1;
            }
            char *c = memchr(s, ']', (size_t)(e - s));
            bInSection = c && (size_t)(c - s - 1) == strlen(szSection) && strncasecmp(s + 1, szSection, (size_t)(c - s - 1)) == 0;
            bSectionSeen |= bInSection;
            bSkip = bInSection && szKey == NULL;                 /* clé NULL : section supprimée */
        } else if (bInSection) {
            char *q = memchr(s, '=', (size_t)(e - s));
            if (szKey == NULL)
                bSkip = 1;
            else if (q) {
                char *ks = s, *ke = q;
                r3_vTrim(&ks, &ke);
                if ((size_t)(ke - ks) == strlen(szKey) && strncasecmp(ks, szKey, (size_t)(ke - ks)) == 0) {
                    bSkip = 1;                                   /* ancienne valeur */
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
        /* dossier absent (premier lancement : « \Preferences » du dossier de l'utilisateur) : créé, puis 2e essai */
        char *szSep = strrchr(szHost, '/');
        if (szSep && szSep != szHost) {
            *szSep = '\0';
            for (char *q = szHost + 1; *q; q++)
                if (*q == '/') {
                    *q = '\0';
                    R3SYS_PathMakeDir(szHost);
                    *q = '/';
                }
            R3SYS_PathMakeDir(szHost);
            *szSep = '/';
            f = R3SYS_FileOpen(szHost, "wb");
        }
    }
    if (f) {
        R3SYS_FileWrite(f, szOut, (size_t)(o - szOut));
        R3SYS_FileClose(f);
    }
    free(szOut);
    free(szText);
    return f != NULL;
}

/* ---- Registre : aucune clé ---- */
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

/* ---- Lancements ---- */
/* ShellExecuteA : seul usage, ouvrir le site du jeu (verbe « open », adresse sans « http:// » : on l'ajoute). Rend une
 * valeur > 32 si lancé, comme Windows. */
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
 * vide ; refusé. */
uint32_t WinExec(const char *szCmdLine, uint32_t ulShowCmd)
{
    (void)szCmdLine; (void)ulShowCmd;
    return 2;   /* ERROR_FILE_NOT_FOUND */
}
