/* Colle côté jeu : sources et destinations de la libjpeg de l'hôte sur un fichier du jeu (FIL_tdstFileFormat_ :
 * fichier ou tampon en mémoire). Équivalents de jpeg_stdio_src / jpeg_stdio_dest de l'original (0xb62a0, 0xb5f30),
 * qui lisaient et écrivaient par FIL_fn_xReadFile / FIL_fn_xWriteFile avec un tampon de 4 096 octets.
 * EN: Game-side glue: sources and destinations of the host's libjpeg on a game file (FIL_tdstFileFormat_: file or
 * memory buffer). Equivalents of the original's jpeg_stdio_src / jpeg_stdio_dest (0xb62a0, 0xb5f30), which read
 * and wrote through FIL_fn_xReadFile / FIL_fn_xWriteFile with a 4096-byte buffer. */
#include "../../src/fil/fil.h"
#include <jerror.h>

#define R3_JPEG_BUFFER_SIZE 4096

typedef struct {
    struct jpeg_source_mgr stPub;
    FIL_tdstFileFormat_ *p_stFile;
    JOCTET a_ucBuffer[R3_JPEG_BUFFER_SIZE];
    int bStartOfFile;
} r3_tdstJpegSource;

static void r3_init_source(j_decompress_ptr p_stInfo)
{
    ((r3_tdstJpegSource *)p_stInfo->src)->bStartOfFile = 1;
}

/* Comme la libjpeg : fichier vide → erreur ; fin prématurée → avertissement et marqueur de fin inséré
 * EN: Like libjpeg: empty file → error; premature end → warning and end marker inserted */
static boolean r3_fill_input_buffer(j_decompress_ptr p_stInfo)
{
    r3_tdstJpegSource *p_stSrc = (r3_tdstJpegSource *)p_stInfo->src;
    size_t n = FIL_fn_xReadFile(p_stSrc->a_ucBuffer, 1, R3_JPEG_BUFFER_SIZE, p_stSrc->p_stFile);

    if (n == 0) {
        if (p_stSrc->bStartOfFile)
            ERREXIT(p_stInfo, JERR_INPUT_EMPTY);
        WARNMS(p_stInfo, JWRN_JPEG_EOF);
        p_stSrc->a_ucBuffer[0] = 0xff;
        p_stSrc->a_ucBuffer[1] = JPEG_EOI;
        n = 2;
    }
    p_stSrc->stPub.next_input_byte = p_stSrc->a_ucBuffer;
    p_stSrc->stPub.bytes_in_buffer = n;
    p_stSrc->bStartOfFile = 0;
    return TRUE;
}

static void r3_skip_input_data(j_decompress_ptr p_stInfo, long lNbBytes)
{
    struct jpeg_source_mgr *p_stSrc = p_stInfo->src;

    if (lNbBytes <= 0)
        return;
    while (lNbBytes > (long)p_stSrc->bytes_in_buffer) {
        lNbBytes -= (long)p_stSrc->bytes_in_buffer;
        r3_fill_input_buffer(p_stInfo);
    }
    p_stSrc->next_input_byte += lNbBytes;
    p_stSrc->bytes_in_buffer -= (size_t)lNbBytes;
}

static void r3_term_source(j_decompress_ptr p_stInfo) { (void)p_stInfo; }

void R3_jpeg_file_src(jpeg_decompress_struct *p_stInfo, FIL_tdstFileFormat_ *p_stFile)
{
    r3_tdstJpegSource *p_stSrc;

    if (p_stInfo->src == NULL)
        p_stInfo->src = (struct jpeg_source_mgr *)p_stInfo->mem->alloc_small((j_common_ptr)p_stInfo, JPOOL_PERMANENT,
                                                                             sizeof(r3_tdstJpegSource));
    p_stSrc = (r3_tdstJpegSource *)p_stInfo->src;
    p_stSrc->stPub.init_source = r3_init_source;
    p_stSrc->stPub.fill_input_buffer = r3_fill_input_buffer;
    p_stSrc->stPub.skip_input_data = r3_skip_input_data;
    p_stSrc->stPub.resync_to_restart = jpeg_resync_to_restart;
    p_stSrc->stPub.term_source = r3_term_source;
    p_stSrc->stPub.bytes_in_buffer = 0;
    p_stSrc->stPub.next_input_byte = NULL;
    p_stSrc->p_stFile = p_stFile;
}

typedef struct {
    struct jpeg_destination_mgr stPub;
    FIL_tdstFileFormat_ *p_stFile;
    JOCTET a_ucBuffer[R3_JPEG_BUFFER_SIZE];
} r3_tdstJpegDest;

static void r3_init_destination(j_compress_ptr p_stInfo)
{
    r3_tdstJpegDest *p_stDst = (r3_tdstJpegDest *)p_stInfo->dest;
    p_stDst->stPub.next_output_byte = p_stDst->a_ucBuffer;
    p_stDst->stPub.free_in_buffer = R3_JPEG_BUFFER_SIZE;
}

static boolean r3_empty_output_buffer(j_compress_ptr p_stInfo)
{
    r3_tdstJpegDest *p_stDst = (r3_tdstJpegDest *)p_stInfo->dest;
    if (FIL_fn_xWriteFile(p_stDst->a_ucBuffer, 1, R3_JPEG_BUFFER_SIZE, p_stDst->p_stFile) != R3_JPEG_BUFFER_SIZE)
        ERREXIT(p_stInfo, JERR_FILE_WRITE);
    r3_init_destination(p_stInfo);
    return TRUE;
}

static void r3_term_destination(j_compress_ptr p_stInfo)
{
    r3_tdstJpegDest *p_stDst = (r3_tdstJpegDest *)p_stInfo->dest;
    ubiU32 n = (ubiU32)(R3_JPEG_BUFFER_SIZE - p_stDst->stPub.free_in_buffer);
    if (n != 0 && FIL_fn_xWriteFile(p_stDst->a_ucBuffer, 1, n, p_stDst->p_stFile) != n)
        ERREXIT(p_stInfo, JERR_FILE_WRITE);
}

void R3_jpeg_file_dest(jpeg_compress_struct *p_stInfo, FIL_tdstFileFormat_ *p_stFile)
{
    r3_tdstJpegDest *p_stDst;

    if (p_stInfo->dest == NULL)
        p_stInfo->dest = (struct jpeg_destination_mgr *)p_stInfo->mem->alloc_small((j_common_ptr)p_stInfo,
                                                                                   JPOOL_PERMANENT, sizeof(r3_tdstJpegDest));
    p_stDst = (r3_tdstJpegDest *)p_stInfo->dest;
    p_stDst->stPub.init_destination = r3_init_destination;
    p_stDst->stPub.empty_output_buffer = r3_empty_output_buffer;
    p_stDst->stPub.term_destination = r3_term_destination;
    p_stDst->p_stFile = p_stFile;
}
