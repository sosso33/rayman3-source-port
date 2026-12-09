/*
 * port/r3_services.c — services R3_… du portage natif (déclarés dans src/platform/r3_port.h).
 *
 * Le code de référence (src/) appelle ces services là où l'original passait par une bibliothèque du portage Mac
 * (opérateurs C++ de CodeWarrior, BlockMoveData, CByteSwap de ZonicLib, MacDoze). Ce fichier n'est compilé qu'en
 * natif (tools/native/build.sh) ; au banc, ils sont servis par l'original ou par tools/platform_handlers.py.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef size_t R3_size_t;

/* ---- Opérateurs C++ : new de CodeWarrior rend un bloc non nul même pour une taille nulle ---- */
void *R3_New(R3_size_t ulSize) { return malloc(ulSize ? ulSize : 1); }
void *R3_NewArray(R3_size_t ulSize) { return malloc(ulSize ? ulSize : 1); }
void R3_Delete(void *p_vBlock) { free(p_vBlock); }
void R3_DeleteArray(void *p_vBlock) { free(p_vBlock); }

/* ---- BlockMoveData (ordre des arguments remis en ordre C : destination, source) ---- */
void R3_MemMove(void *p_vDst, const void *p_vSrc, R3_size_t ulSize) { memmove(p_vDst, p_vSrc, ulSize); }

/* ---- rand de la MSL (CodeWarrior) : générateur linéaire, graine initiale 1. Le jeu dépend de la suite exacte
 * (particules, IA) : la bibliothèque C de l'hôte ne doit pas la fournir. Même définition que le banc
 * (tools/platform_handlers.py). ---- */
static uint32_t r3_ulRandSeed = 1;
int rand(void)
{
    r3_ulRandSeed = r3_ulRandSeed * 1103515245u + 12345u;
    return (int)((r3_ulRandSeed >> 16) & 0x7FFF);
}
void srand(unsigned int uiSeed) { r3_ulRandSeed = uiSeed; }

/* ---- CByteSwap (ZonicLib) : entre l'ordre de l'hôte et le PETIT-BOUTISTE des fichiers du PC (sauvegardes, .cnt,
 * images). Sur un hôte petit-boutiste, rien à faire. ---- */
static int r3_bHostIsBigEndian(void)
{
    const uint16_t uwProbe = 1;
    return *(const uint8_t *)&uwProbe == 0;
}

static void r3_vSwap(uint8_t *p_ucData, int lSize)
{
    for (int i = 0; i < lSize / 2; i++) {
        uint8_t c = p_ucData[i];
        p_ucData[i] = p_ucData[lSize - 1 - i];
        p_ucData[lSize - 1 - i] = c;
    }
}

void R3_ByteSwapDataBlock(void *p_vData, int32_t lSize, int32_t lCount)
{
    if (!r3_bHostIsBigEndian() || (lSize != 2 && lSize != 3 && lSize != 4 && lSize != 8))
        return;
    for (int32_t i = 0; i < lCount; i++)
        r3_vSwap((uint8_t *)p_vData + (size_t)i * (size_t)lSize, lSize);
}

void R3_ByteSwapApplyTemplate(void *p_vData, const int32_t *p_lTemplate, int32_t lCount, int32_t lDepth)
{
    (void)p_vData; (void)p_lTemplate; (void)lCount; (void)lDepth;
    if (r3_bHostIsBigEndian()) {
        /* À faire pour un hôte gros-boutiste : interpréter le gabarit (format : tools/templates.py). */
        fprintf(stderr, "R3_ByteSwapApplyTemplate : non écrit pour un hôte gros-boutiste\n");
        abort();
    }
}

/* fichier du jeu (port/win32_files.c : flux de la couche système), pas un FILE de l'hôte */
size_t R3_fread(void *p_vDst, size_t ulSize, size_t ulCount, void *p_stFile);

R3_size_t R3_ByteSwapFread(void *p_vDst, R3_size_t ulSize, R3_size_t ulCount, void *p_stFile)
{
    R3_size_t ulRead = R3_fread(p_vDst, ulSize, ulCount, p_stFile);
    R3_ByteSwapDataBlock(p_vDst, (int32_t)ulSize, (int32_t)ulCount);
    return ulRead;
}

/* ---- libpng : png_check_sig a disparu des versions récentes (remplacée par png_sig_cmp) ---- */
int png_sig_cmp(const unsigned char *p_ucSig, size_t ulStart, size_t ulCount);
int png_check_sig(const unsigned char *p_ucSig, int iCount) { return png_sig_cmp(p_ucSig, 0, (size_t)iCount) == 0; }
