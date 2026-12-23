/* port/glue/r3_xbox_grading.c — « restauré » (natif seulement) : étalonnage de l'éclairage précalculé de la version
 * Xbox de 2003 (docs/shaders_hd.md § 6).
 *
 * La Xbox (et Rayman 3 HD, mêmes constantes) retouche les couleurs précalculées des sommets (RLI) quand elle
 * construit la géométrie : passage en teinte, saturation, luminosité (TSL), luminosité ramenée à
 * 0,85 · L + 10/255, saturation × 1,4 (bornée à 1), puis une courbe par canal, 255 · (i/255)^(1/g), avec les trois
 * valeurs g de la section [Gamma] du fichier <niveau>.spc du niveau. Sans fichier, la courbe est neutre et seule la
 * retouche TSL reste (cas de la HD). Le PC et le Mac n'ont ni l'une ni l'autre.
 *
 * Ici la retouche s'applique aux couleurs déjà converties par le code du Mac (ISI_ColISIToRGB et voisines), au même
 * moment (création des tampons de sommets, gli_v7.c et gli_v12.c). La Xbox partait d'une conversion légèrement
 * différente (composantes au carré × atténuation) : ce n'est pas reproduit, le rendu du Mac reste la base.
 *
 * Réglages (Rayman3Port.ini, section [Rayman3], ou variables d'environnement) :
 *   XboxGrading=0|1      (R3_XBOX_GRADING)   0 par défaut : rien ne change
 *   XboxDataDir=DOSSIER  (R3_XBOX_DATA_DIR)  extraction de la version Xbox : le dossier qui contient « gamedatabin »,
 *                                            ou ce dossier lui-même ; les .spc y sont lus, jamais copiés ; vide :
 *                                            les données du jeu (pack qui contient les .spc)
 * R3_XBOX_GRADING_TRACE=1 : niveau, fichier trouvé et valeurs, sur la sortie d'erreur.
 *
 * EN: port/glue/r3_xbox_grading.c — "restored" (native only): grading of the baked lighting of the 2003 Xbox
 * version (docs/shaders_hd.md § 6).
 *
 * The Xbox (and Rayman 3 HD, same constants) adjusts the baked vertex colors (RLI) when it builds the geometry:
 * conversion to hue, saturation, lightness (HSL), lightness brought to 0.85 · L + 10/255, saturation × 1.4
 * (clamped to 1), then a per-channel curve, 255 · (i/255)^(1/g), with the three values g of the [Gamma] section
 * of the level's <level>.spc file. Without a file, the curve is neutral and only the HSL adjustment remains
 * (case of the HD version). The PC and the Mac have neither.
 *
 * Here the adjustment applies to the colors already converted by the Mac code (ISI_ColISIToRGB and neighbors), at
 * the same moment (creation of the vertex buffers, gli_v7.c and gli_v12.c). The Xbox started from a slightly
 * different conversion (components squared × attenuation): this is not reproduced, the Mac rendering remains
 * the basis.
 *
 * Settings (Rayman3Port.ini, [Rayman3] section, or environment variables):
 *   XboxGrading=0|1      (R3_XBOX_GRADING)   0 by default: nothing changes
 *   XboxDataDir=DIR      (R3_XBOX_DATA_DIR)  extraction of the Xbox version: the directory that contains
 *   "gamedatabin",
 *                                            or that directory itself; the .spc are read there, never copied; empty:
 *                                            the game data (pack that contains the .spc)
 * R3_XBOX_GRADING_TRACE=1: level, file found and values, on standard error. */
/* sans les en-têtes du jeu : r3_port.h redirige fopen vers ses archives, ici on lit un fichier de l'hôte
 * EN: without the game headers: r3_port.h redirects fopen to its archives, here we read a host file */
#include "../sys/r3_sys.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <math.h>

typedef uint32_t ubiU32;

#define R3XG_C_lPath 1024
#define R3XG_C_szPrefs "\\Preferences\\Rayman3Port.ini"

uint32_t GetPrivateProfileStringA(const char *szSection, const char *szKey, const char *szDefault, char *szResult,
                                  uint32_t ulSize, const char *szFileName);
char *fn_p_szGetLevelName(void);

static int r3xg_iEnabled = -1;              /* -1 : réglages pas encore lus | EN: -1: settings not yet read */
static int r3xg_bTrace;
static char r3xg_szDataDir[R3XG_C_lPath];
static char r3xg_szLevel[64] = "\1";        /* niveau des tables en place (valeur impossible au départ)
                                             * EN: level of the tables in place (impossible value at the start) */
static unsigned char r3xg_a3_256_ucCurve[3][256];

static void r3xg_vSetting(const char *szEnv, const char *szKey, char *szOut, uint32_t ulSize)
{
    const char *s = getenv(szEnv);
    szOut[0] = '\0';
    if (s != NULL)
        snprintf(szOut, ulSize, "%s", s);
    else
        GetPrivateProfileStringA("Rayman3", szKey, "", szOut, ulSize, R3XG_C_szPrefs);
}

/* Dossier des .spc : XboxDataDir, sinon les données du jeu (un pack y range les .spc, GAMEDATABIN/<niveau>/)
 * EN: .spc directory: XboxDataDir, otherwise the game data (a pack puts the .spc there, GAMEDATABIN/<level>/) */
static void r3xg_vDataDir(void)
{
    r3xg_vSetting("R3_XBOX_DATA_DIR", "XboxDataDir", r3xg_szDataDir, sizeof r3xg_szDataDir);
    if (r3xg_szDataDir[0] == '\0')
        snprintf(r3xg_szDataDir, sizeof r3xg_szDataDir, "%s", R3SYS_DataDir());
}

/* Entrée szName de szDir, casse ignorée (fichier ou dossier selon bWantDir) ; 1 et le chemin dans szOut si trouvée
 * EN: Entry szName of szDir, case ignored (file or directory depending on bWantDir); 1 and the path in szOut if
 * found */
static int r3xg_bFindNoCase(const char *szDir, const char *szName, int bWantDir, char *szOut)
{
    R3SYS_Dir *p_stDir = szDir[0] ? R3SYS_DirOpen(szDir) : NULL;
    const char *szEntry;
    int bIsDir, bFound = 0;
    if (p_stDir == NULL)
        return 0;
    while (!bFound && (szEntry = R3SYS_DirNext(p_stDir, &bIsDir)) != NULL)
        if ((bIsDir != 0) == (bWantDir != 0) && strcasecmp(szEntry, szName) == 0) {
            snprintf(szOut, R3XG_C_lPath, "%s/%s", szDir, szEntry);
            bFound = 1;
        }
    R3SYS_DirClose(p_stDir);
    return bFound;
}

/* Chemin du .spc de szLevel : <dir>/[gamedatabin/]<niveau>/<niveau>.spc, casse ignorée partout
 * EN: Path of the .spc of szLevel: <dir>/[gamedatabin/]<level>/<level>.spc, case ignored everywhere */
static int r3xg_bFindSpc(const char *szLevel, char *szOut)
{
    char szBin[R3XG_C_lPath], szLevelDir[R3XG_C_lPath], szFile[96];
    const char *szRoot = r3xg_bFindNoCase(r3xg_szDataDir, "gamedatabin", 1, szBin) ? szBin : r3xg_szDataDir;
    snprintf(szFile, sizeof szFile, "%s.spc", szLevel);
    return r3xg_bFindNoCase(szRoot, szLevel, 1, szLevelDir) && r3xg_bFindNoCase(szLevelDir, szFile, 0, szOut);
}

/* Section [Gamma] d'un .spc (« SPC v2 », puis « [Gamma] » et trois réels) ; 1 si lue
 * EN: [Gamma] section of a .spc ("SPC v2", then "[Gamma]" and three floats); 1 if read */
static int r3xg_bReadGamma(const char *szPath, float a3_xGamma[3])
{
    FILE *p_stFile = fopen(szPath, "rb");
    char szLine[256];
    int bInGamma = 0, bRead = 0;
    if (p_stFile == NULL)
        return 0;
    while (!bRead && fgets(szLine, sizeof szLine, p_stFile) != NULL) {
        if (strncmp(szLine, "[Gamma]", 7) == 0)
            bInGamma = 1;
        else if (bInGamma)
            bRead = sscanf(szLine, "%f %f %f", &a3_xGamma[0], &a3_xGamma[1], &a3_xGamma[2]) == 3;
    }
    fclose(p_stFile);
    return bRead && a3_xGamma[0] > 0.0f && a3_xGamma[1] > 0.0f && a3_xGamma[2] > 0.0f;
}

/* Courbes du niveau en cours : 255 · (i/255)^(1/g) par canal, tronquées comme l'original ; neutres sans .spc ou
 * avec g = 1 partout
 * EN: Curves of the current level: 255 · (i/255)^(1/g) per channel, truncated like the original; neutral without a
 * .spc or with g = 1 everywhere */
static void r3xg_vLoadLevel(const char *szLevel)
{
    char szPath[R3XG_C_lPath];
    float a3_xGamma[3] = {1.0f, 1.0f, 1.0f};
    int bFound = r3xg_bFindSpc(szLevel, szPath) && r3xg_bReadGamma(szPath, a3_xGamma);
    int c, i;
    for (c = 0; c < 3; c++)
        for (i = 0; i < 256; i++)
            r3xg_a3_256_ucCurve[c][i] =
                a3_xGamma[c] == 1.0f ? (unsigned char)i
                                     : (unsigned char)(int)(255.0 * pow((double)i / 255.0, 1.0 / (double)a3_xGamma[c]));
    snprintf(r3xg_szLevel, sizeof r3xg_szLevel, "%s", szLevel);
    if (r3xg_bTrace)
        fprintf(stderr, "[xbox_grading] niveau %s : %s, gamma %.3g %.3g %.3g\n", szLevel,
                bFound ? szPath : "pas de .spc (retouche TSL seule)", a3_xGamma[0], a3_xGamma[1], a3_xGamma[2]);
}

/* Composante d'une couleur TSL (m1, m2, teinte en degrés) | EN: Component of an HSL color (m1, m2, hue in degrees) */
static float r3xg_xHueToComponent(float xM1, float xM2, float xHue)
{
    if (xHue > 360.0f)
        xHue -= 360.0f;
    else if (xHue < 0.0f)
        xHue += 360.0f;
    if (xHue < 60.0f)
        return xM1 + (xM2 - xM1) * xHue / 60.0f;
    if (xHue < 180.0f)
        return xM2;
    if (xHue < 240.0f)
        return xM1 + (xM2 - xM1) * (240.0f - xHue) / 60.0f;
    return xM1;
}

/* Retouche TSL de la Xbox sur (r, g, b) dans [0, 1] : L' = borne(0,85 L + 10/255), S' = min(1,4 S, 1)
 * EN: Xbox HSL adjustment on (r, g, b) in [0, 1]: L' = clamp(0.85 L + 10/255), S' = min(1.4 S, 1) */
static void r3xg_vAdjustHSL(float *p_xR, float *p_xG, float *p_xB)
{
    float xR = *p_xR, xG = *p_xG, xB = *p_xB;
    float xMax = xR > xG ? (xR > xB ? xR : xB) : (xG > xB ? xG : xB);
    float xMin = xR < xG ? (xR < xB ? xR : xB) : (xG < xB ? xG : xB);
    float xL = (xMax + xMin) * 0.5f, xS = 0.0f, xH = 0.0f, xM1, xM2;
    if (xMax != xMin) {
        float xDelta = xMax - xMin;
        xS = xL <= 0.5f ? xDelta / (xMax + xMin) : xDelta / (2.0f - xMax - xMin);
        if (xR == xMax)
            xH = 60.0f * (xG - xB) / xDelta;
        else if (xG == xMax)
            xH = 120.0f + 60.0f * (xB - xR) / xDelta;
        else
            xH = 240.0f + 60.0f * (xR - xG) / xDelta;
    }
    xL = xL * 0.85f + 10.0f / 255.0f;
    xL = xL < 0.0f ? 0.0f : (xL > 1.0f ? 1.0f : xL);
    xS = xS * 1.4f;
    if (xS > 1.0f)
        xS = 1.0f;
    if (xS == 0.0f) {
        *p_xR = *p_xG = *p_xB = xL;
        return;
    }
    xM2 = xL <= 0.5f ? xL * (1.0f + xS) : xL + xS - xL * xS;
    xM1 = 2.0f * xL - xM2;
    *p_xR = r3xg_xHueToComponent(xM1, xM2, xH + 120.0f);
    *p_xG = r3xg_xHueToComponent(xM1, xM2, xH);
    *p_xB = r3xg_xHueToComponent(xM1, xM2, xH - 120.0f);
}

static int r3xg_lComponent(float x)
{
    int l = (int)(x * 255.0f);
    return l < 0 ? 0 : (l > 255 ? 255 : l);
}

/* Couleurs ARGB 32 bits (A<<24 | R<<16 | G<<8 | B) des RLI d'un élément, retouchées sur place ; alpha inchangé
 * EN: 32-bit ARGB colors (A<<24 | R<<16 | G<<8 | B) of an element's RLI, adjusted in place; alpha unchanged */
void R3N_fn_vXboxGradeRLI(ubiU32 *d_ulColors, ubiU32 ulNb)
{
    const char *szLevel;
    ubiU32 i;
    if (r3xg_iEnabled < 0) {
        char szValue[16];
        const char *szTrace = getenv("R3_XBOX_GRADING_TRACE");
        r3xg_vSetting("R3_XBOX_GRADING", "XboxGrading", szValue, sizeof szValue);
        r3xg_iEnabled = atoi(szValue) != 0;
        r3xg_vDataDir();
        r3xg_bTrace = szTrace != NULL && szTrace[0] == '1';
    }
    if (!r3xg_iEnabled || d_ulColors == NULL)
        return;
    szLevel = fn_p_szGetLevelName();
    if (szLevel == NULL)
        szLevel = "";
    if (strcasecmp(szLevel, r3xg_szLevel) != 0)
        r3xg_vLoadLevel(szLevel);
    if (r3xg_bTrace) {
        static unsigned long r3xg_ulCalls, r3xg_ulColors;
        r3xg_ulCalls++;
        r3xg_ulColors += ulNb;
        if ((r3xg_ulCalls & (r3xg_ulCalls - 1)) == 0)
            fprintf(stderr, "[xbox_grading] %lu éléments, %lu couleurs retouchées\n", r3xg_ulCalls, r3xg_ulColors);
    }
    for (i = 0; i < ulNb; i++) {
        ubiU32 ul = d_ulColors[i];
        float xR = (float)((ul >> 16) & 0xff) / 255.0f, xG = (float)((ul >> 8) & 0xff) / 255.0f,
              xB = (float)(ul & 0xff) / 255.0f;
        r3xg_vAdjustHSL(&xR, &xG, &xB);
        d_ulColors[i] = (ul & 0xff000000u) | (ubiU32)r3xg_a3_256_ucCurve[0][r3xg_lComponent(xR)] << 16 |
                        (ubiU32)r3xg_a3_256_ucCurve[1][r3xg_lComponent(xG)] << 8 |
                        (ubiU32)r3xg_a3_256_ucCurve[2][r3xg_lComponent(xB)];
    }
}

/* ==== Glow de la Xbox (docs/xbox_rendu.md §3) ==========================================================
 * Réglage XboxGlow=0|1 (R3_XBOX_GLOW), avec XboxDataDir : section [Glow] du .spc du niveau (intensité, amplitude du
 * scintillement ; 0 0 coupe l'effet), puis un nombre et autant de noms de textures (« dossier\nom.tga ») qui
 * brillent ; une ligne qui commence par « ; » est ignorée (comme la Xbox). Sans .spc : 0,3 et 0,12 (défauts de la
 * Xbox), sans texture. Le niveau est relu à son changement ; R3XG_ulGlowGeneration change alors.
 *
 * EN: ==== Xbox glow (docs/xbox_rendu.md §3) ==========================================================
 * Setting XboxGlow=0|1 (R3_XBOX_GLOW), with XboxDataDir: [Glow] section of the level's .spc (intensity,
 * flicker amplitude; 0 0 turns the effect off), then a count and as many names of textures ("folder\name.tga")
 * that glow; a line starting with ";" is ignored (like the Xbox). Without a .spc: 0.3 and 0.12 (Xbox
 * defaults), without textures. The level is reread when it changes; R3XG_ulGlowGeneration then changes. */
#define R3XG_C_lMaxGlowTextures 128
static int r3xg_iGlow = -1;
static char r3xg_szGlowLevel[64] = "\1";
static float r3xg_xGlowA = 0.3f, r3xg_xGlowB = 0.12f;
static char r3xg_a_szGlowTex[R3XG_C_lMaxGlowTextures][96];
static int r3xg_lNbGlowTex;
static ubiU32 r3xg_ulGlowGen = 1;

static void r3xg_vLoadGlow(const char *szLevel)
{
    char szPath[R3XG_C_lPath], szLine[256];
    FILE *p_stFile = NULL;
    int iStep = 0;                            /* 0 avant [Glow], 1 valeurs, 2 nombre, 3 noms
                                               * EN: 0 before [Glow], 1 values, 2 count, 3 names */
    long lLeft = 0;

    r3xg_xGlowA = 0.3f;
    r3xg_xGlowB = 0.12f;
    r3xg_lNbGlowTex = 0;
    if (r3xg_szDataDir[0] && r3xg_bFindSpc(szLevel, szPath))
        p_stFile = fopen(szPath, "rb");
    while (p_stFile != NULL && fgets(szLine, sizeof szLine, p_stFile) != NULL) {
        char *p = szLine + strlen(szLine);
        while (p > szLine && (p[-1] == '\n' || p[-1] == '\r' || p[-1] == ' ' || p[-1] == '\t'))
            *--p = '\0';
        if (iStep == 0) {
            if (strncmp(szLine, "[Glow]", 6) == 0)
                iStep = 1;
        } else if (iStep == 1) {
            if (sscanf(szLine, "%f %f", &r3xg_xGlowA, &r3xg_xGlowB) == 2)
                iStep = 2;
        } else if (iStep == 2) {
            lLeft = atol(szLine);
            iStep = 3;
        } else if (lLeft-- > 0 && szLine[0] != '\0' && szLine[0] != ';'
                   && r3xg_lNbGlowTex < R3XG_C_lMaxGlowTextures) {
            snprintf(r3xg_a_szGlowTex[r3xg_lNbGlowTex++], sizeof r3xg_a_szGlowTex[0], "%s", szLine);
        }
    }
    if (p_stFile != NULL)
        fclose(p_stFile);
    snprintf(r3xg_szGlowLevel, sizeof r3xg_szGlowLevel, "%s", szLevel);
    r3xg_ulGlowGen++;
    if (r3xg_bTrace || getenv("R3_XBOX_GLOW_TRACE"))
        fprintf(stderr, "[xbox_glow] niveau %s : %s, intensité %.3g ± %.3g, %d textures\n", szLevel,
                p_stFile ? szPath : "pas de .spc (défauts)", r3xg_xGlowA, r3xg_xGlowB, r3xg_lNbGlowTex);
}

/* 1 si le glow est réglé ; *p_xA, *p_xB : intensité et amplitude du niveau en cours (relu s'il a changé)
 * EN: 1 if glow is enabled; *p_xA, *p_xB: intensity and amplitude of the current level (reread if it changed) */
int R3XG_bGlowParams(float *p_xA, float *p_xB, ubiU32 *p_ulGen)
{
    const char *szLevel;
    if (r3xg_iGlow < 0) {
        char szValue[16];
        r3xg_vSetting("R3_XBOX_GLOW", "XboxGlow", szValue, sizeof szValue);
        r3xg_iGlow = atoi(szValue) != 0;
        if (r3xg_szDataDir[0] == '\0')
            r3xg_vDataDir();
    }
    if (!r3xg_iGlow)
        return 0;
    szLevel = fn_p_szGetLevelName();
    if (szLevel == NULL)
        szLevel = "";
    if (strcasecmp(szLevel, r3xg_szGlowLevel) != 0)
        r3xg_vLoadGlow(szLevel);
    *p_xA = r3xg_xGlowA;
    *p_xB = r3xg_xGlowB;
    *p_ulGen = r3xg_ulGlowGen;
    return 1;
}

/* La texture szName (« dossier\nom.tga », casse ignorée) brille-t-elle dans le niveau en cours ?
 * EN: Does texture szName ("folder\name.tga", case ignored) glow in the current level? */
int R3XG_bIsGlowTexture(const char *szName)
{
    const char *szForce = getenv("R3_XBOX_GLOW_FORCE");   /* mise au point : textures dont le nom contient ce texte
                                                           * EN: debugging: textures whose name contains this text */
    if (szForce != NULL && szForce[0] != '\0') {
        size_t n = strlen(szForce);
        for (const char *p = szName; *p; p++)
            if (strncasecmp(p, szForce, n) == 0)
                return 1;
    }
    for (int i = 0; i < r3xg_lNbGlowTex; i++)
        if (strcasecmp(r3xg_a_szGlowTex[i], szName) == 0)
            return 1;
    return 0;
}

/* Reflets flous de la Xbox : XboxMirrorBlur=0|1 (R3_XBOX_MIRROR) ; sans fichier de la Xbox
 * EN: Xbox blurred reflections: XboxMirrorBlur=0|1 (R3_XBOX_MIRROR); without any Xbox file */
int R3XG_bMirrorBlur(void)
{
    static int iMirror = -1;
    if (iMirror < 0) {
        char szValue[16];
        r3xg_vSetting("R3_XBOX_MIRROR", "XboxMirrorBlur", szValue, sizeof szValue);
        iMirror = atoi(szValue) != 0;
    }
    return iMirror;
}

/* Gouttes sur l'objectif de la Xbox : XboxLensDrops=0|1 (R3_XBOX_DROPS) ; sans fichier de la Xbox
 * EN: Xbox lens drops: XboxLensDrops=0|1 (R3_XBOX_DROPS); without any Xbox file */
int R3XG_bLensDrops(void)
{
    static int iDrops = -1;
    if (iDrops < 0) {
        char szValue[16];
        r3xg_vSetting("R3_XBOX_DROPS", "XboxLensDrops", szValue, sizeof szValue);
        iDrops = atoi(szValue) != 0;
    }
    return iDrops;
}

/* Effets d'écran de la Xbox lancés par les scripts (filtres) : XboxScreenFx=0|1 (R3_XBOX_SCREENFX)
 * EN: Xbox screen effects triggered by scripts (filters): XboxScreenFx=0|1 (R3_XBOX_SCREENFX) */
int R3XG_bScreenFx(void)
{
    static int iFx = -1;
    if (iFx < 0) {
        char szValue[16];
        r3xg_vSetting("R3_XBOX_SCREENFX", "XboxScreenFx", szValue, sizeof szValue);
        iFx = atoi(szValue) != 0;
    }
    return iFx;
}
