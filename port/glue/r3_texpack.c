/*
 * port/glue/r3_texpack.c — textures remplaçantes d'un pack (docs/packs.md, plan_ameliorations.md §4.1).
 *
 * Un pack est un dossier de données (R3_DATA_DIR) qui peut contenir « remplacements/tex32/<dossier>/<nom>.gf » :
 * images GF au format du jeu, même dessin que la texture d'origine, plus grandes, avec leurs réductions. Le jeu
 * charge toujours la texture d'origine (tailles gardées dans ses structures) ; à l'envoi au pilote, l'image du pack
 * la remplace (GLI_fn_vReplaceFromPack, src/gli/gli_tex.c, sous R3_NATIVE).
 *
 * Réglage : TexturePack (Rayman3Port.ini, défaut 1 : actif si le dossier existe) ; R3_TEXPACK=0 le coupe.
 * Bilan : une ligne par lot de textures envoyé, et R3_TEXPACK_TRACE=1 : une ligne par texture.
 *
 * EN: port/glue/r3_texpack.c — replacement textures of a pack (docs/packs.md, plan_ameliorations.md §4.1).
 *
 * A pack is a data directory (R3_DATA_DIR) that may contain "remplacements/tex32/<directory>/<name>.gf":
 * GF images in the game's format, same artwork as the original texture, larger, with their mipmaps. The game
 * always loads the original texture (sizes kept in its structures); when it is sent to the driver, the pack's
 * image replaces it (GLI_fn_vReplaceFromPack, src/gli/gli_tex.c, under R3_NATIVE).
 *
 * Setting: TexturePack (Rayman3Port.ini, default 1: active if the directory exists); R3_TEXPACK=0 turns it off.
 * Summary: one line per batch of textures sent, and R3_TEXPACK_TRACE=1: one line per texture.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../r3_path.h"
#include "../sys/r3_sys.h"

uint32_t GetPrivateProfileStringA(const char *szSection, const char *szKey, const char *szDefault, char *szResult,
                                  uint32_t ulSize, const char *szFileName);

static int r3tp_iEnabled = -1, r3tp_bTrace;
static unsigned long r3tp_ulReplaced, r3tp_ulSkipped;
static unsigned long long r3tp_ullBytes;

int R3TEX_bPackEnabled(void)
{
    if (r3tp_iEnabled < 0) {
        char szValue[16] = "1", szHost[1024];
        const char *s = getenv("R3_TEXPACK");
        R3SYS_Dir *p_stDir;

        if (s != NULL)
            snprintf(szValue, sizeof szValue, "%s", s);
        else
            GetPrivateProfileStringA("Rayman3", "TexturePack", "1", szValue, sizeof szValue, "Rayman3Port.ini");
        r3tp_iEnabled = 0;
        if (atoi(szValue) != 0 && R3_bHostPath("remplacements\\tex32", szHost, sizeof szHost)
            && (p_stDir = R3SYS_DirOpen(szHost)) != NULL) {
            R3SYS_DirClose(p_stDir);
            r3tp_iEnabled = 1;
        }
        s = getenv("R3_TEXPACK_TRACE");
        r3tp_bTrace = s != NULL && s[0] == '1';
        fprintf(stderr, "[pack] textures remplaçantes : %s\n",
                r3tp_iEnabled ? "actives (remplacements/tex32)" : "aucune");
    }
    return r3tp_iEnabled;
}

void R3TEX_vCount(const char *szName, uint32_t ulOldW, uint32_t ulOldH, uint32_t ulNewW, uint32_t ulNewH,
                  uint32_t ulBytes, const char *szSkipped)
{
    if (szSkipped != NULL) {
        r3tp_ulSkipped++;
        fprintf(stderr, "[pack] %s gardée (%s : %ux%u, pack %ux%u)\n", szName, szSkipped, (unsigned)ulOldW,
                (unsigned)ulOldH, (unsigned)ulNewW, (unsigned)ulNewH);
        return;
    }
    r3tp_ulReplaced++;
    r3tp_ullBytes += ulBytes;
    if (r3tp_bTrace)
        fprintf(stderr, "[pack] %s : %ux%u -> %ux%u\n", szName, (unsigned)ulOldW, (unsigned)ulOldH, (unsigned)ulNewW,
                (unsigned)ulNewH);
}

/* TexturesAlpha32 (R3_TEX_ALPHA32) : en 16 bits, textures à dégradé de transparence lues dans tex32.cnt
 * (GLI_fn_vAlpha32, src/gli/gli_tex.c)
 * EN: TexturesAlpha32 (R3_TEX_ALPHA32): in 16-bit, textures with a transparency gradient read from tex32.cnt
 * (GLI_fn_vAlpha32, src/gli/gli_tex.c) */
static int r3tp_iAlpha32 = -1;
static unsigned long r3tp_ulAlpha32;
static unsigned long long r3tp_ullAlpha32Bytes;

int R3TEX_bAlpha32Enabled(void)
{
    if (r3tp_iAlpha32 < 0) {
        char szValue[16] = "0";
        const char *s = getenv("R3_TEX_ALPHA32");
#if defined(__vita__)
        const char *szDefault = "1";
#else
        const char *szDefault = "0";
#endif
        if (s != NULL)
            snprintf(szValue, sizeof szValue, "%s", s);
        else
            GetPrivateProfileStringA("Rayman3", "TexturesAlpha32", szDefault, szValue, sizeof szValue,
                                     "Rayman3Port.ini");
        r3tp_iAlpha32 = atoi(szValue) != 0;
        if (getenv("R3_TEXPACK_TRACE") != NULL && getenv("R3_TEXPACK_TRACE")[0] == '1')
            r3tp_bTrace = 1;
    }
    return r3tp_iAlpha32;
}

void R3TEX_vCountAlpha32(const char *szName, uint32_t ulW, uint32_t ulH, uint32_t ulBytes)
{
    r3tp_ulAlpha32++;
    r3tp_ullAlpha32Bytes += ulBytes;
    if (r3tp_bTrace)
        fprintf(stderr, "[tex] %s : %ux%u lue en 32 bits (dégradé de transparence)\n", szName, (unsigned)ulW,
                (unsigned)ulH);
}

/* Bilan cumulé (appelé à la fin de chaque envoi de textures)
 * EN: Cumulative summary (called at the end of each texture upload) */
void R3TEX_vReport(void)
{
    static unsigned long ulLast = (unsigned long)-1, ulLastAlpha32 = (unsigned long)-1;

    if (r3tp_ulAlpha32 != ulLastAlpha32 && r3tp_ulAlpha32 != 0) {
        ulLastAlpha32 = r3tp_ulAlpha32;
        fprintf(stderr, "[tex] %lu textures à dégradé de transparence lues en 32 bits (%.1f Mo d'images)\n",
                r3tp_ulAlpha32, (double)r3tp_ullAlpha32Bytes / (1024.0 * 1024.0));
    }
    if (r3tp_iEnabled <= 0 || r3tp_ulReplaced == ulLast)
        return;
    ulLast = r3tp_ulReplaced;
    fprintf(stderr, "[pack] %lu textures remplacées (%.1f Mo d'images), %lu gardées\n", r3tp_ulReplaced,
            (double)r3tp_ullBytes / (1024.0 * 1024.0), r3tp_ulSkipped);
}
