/* port/render/common/r3_png.c — écriture d'une image en PNG (captures de rendu), avec zlib seulement.
 * EN: port/render/common/r3_png.c — writing an image as PNG (render captures), with zlib only. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#include "../r3_render.h"

static void r3png_vU32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

static int r3png_bChunk(FILE *f, const char *szType, const uint8_t *p_ucData, uint32_t ulSize)
{
    uint8_t a4[4];
    uLong ulCrc = crc32(0L, (const Bytef *)szType, 4);
    if (ulSize)
        ulCrc = crc32(ulCrc, p_ucData, ulSize);
    r3png_vU32(a4, ulSize);
    if (fwrite(a4, 1, 4, f) != 4 || fwrite(szType, 1, 4, f) != 4 || (ulSize && fwrite(p_ucData, 1, ulSize, f) != ulSize))
        return 0;
    r3png_vU32(a4, (uint32_t)ulCrc);
    return fwrite(a4, 1, 4, f) == 4;
}

int R3REN_WritePNG(const char *szPath, const void *p_vPixels, uint32_t ulWidth, uint32_t ulHeight, uint32_t ulPitch)
{
    static const uint8_t a8_ucSig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    size_t ulRaw = (size_t)ulHeight * (1 + (size_t)ulWidth * 4);
    uLongf ulZ = compressBound((uLong)ulRaw);
    uint8_t *p_ucRaw = malloc(ulRaw), *p_ucZ = malloc(ulZ), a13_ucHdr[13];
    FILE *f = NULL;
    int bOk = 0;
    if (p_ucRaw == NULL || p_ucZ == NULL)
        goto end;
    for (uint32_t y = 0; y < ulHeight; y++) {
        const uint8_t *s = (const uint8_t *)p_vPixels + (size_t)y * ulPitch;
        uint8_t *d = p_ucRaw + (size_t)y * (1 + (size_t)ulWidth * 4);
        *d++ = 0;                                   /* filtre : aucun | EN: filter: none */
        for (uint32_t x = 0; x < ulWidth; x++, s += 4, d += 4) {
            d[0] = s[2]; d[1] = s[1]; d[2] = s[0]; d[3] = s[3];
        }
    }
    if (compress2(p_ucZ, &ulZ, p_ucRaw, (uLong)ulRaw, 6) != Z_OK)
        goto end;
    f = fopen(szPath, "wb");
    if (f == NULL)
        goto end;
    r3png_vU32(a13_ucHdr, ulWidth);
    r3png_vU32(a13_ucHdr + 4, ulHeight);
    a13_ucHdr[8] = 8;                               /* 8 bits */
    a13_ucHdr[9] = 6;                               /* RGBA */
    a13_ucHdr[10] = a13_ucHdr[11] = a13_ucHdr[12] = 0;
    bOk = fwrite(a8_ucSig, 1, 8, f) == 8 && r3png_bChunk(f, "IHDR", a13_ucHdr, 13) &&
          r3png_bChunk(f, "IDAT", p_ucZ, (uint32_t)ulZ) && r3png_bChunk(f, "IEND", NULL, 0);
end:
    if (f)
        fclose(f);
    free(p_ucRaw);
    free(p_ucZ);
    return bOk;
}

/* Sans fil de rendu (r3_render_mt.c), tout appel est déjà exécuté au retour
 * EN: Without a render thread (r3_render_mt.c), every call is already executed on return */
__attribute__((weak)) void R3REN_Finish(void) {}
