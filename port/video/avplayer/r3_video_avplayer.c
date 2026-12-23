/*
 * port/video/avplayer/r3_video_avplayer.c — décodeur de films de la PS Vita (port/video/r3_video.h).
 *
 * Image : SceAvPlayer (décodeur matériel H.264 ; films « <nom>.mp4 » de tools/video/convert_films.sh). Les images
 * sortent en NV12 (plan Y, puis U et V entrelacés), à la cadence de l'horloge du lecteur ; lues telles quelles par
 * le GPU (R3VID_NextFrameNative, R3REN_FMT_NV12), ou converties ici en B8G8R8A8 (BT.601, plage réduite ; R3_AVP_CPU=1,
 * R3_AVP_VU=1 : V puis U) pour le lecteur commun (r3_movie.c).
 * Son : fichier à part (« <nom>_<langue>.ogg ») décodé par stb_vorbis (port/third_party, domaine public) ; sans
 * fichier à part, le son du .mp4 rendu par SceAvPlayer (16 bits entrelacés).
 * R3VID_NextFrame attend l'image suivante (au plus une demi-seconde par appel) ; 0 quand le lecteur a fini.
 *
 * EN: port/video/avplayer/r3_video_avplayer.c — PS Vita movie decoder (port/video/r3_video.h).
 *
 * Video: SceAvPlayer (H.264 hardware decoder; "<name>.mp4" movies from tools/video/convert_films.sh). Frames
 * come out in NV12 (Y plane, then interleaved U and V), paced by the player's clock; read as they are by
 * the GPU (R3VID_NextFrameNative, R3REN_FMT_NV12), or converted here to B8G8R8A8 (BT.601, limited range;
 * R3_AVP_CPU=1, R3_AVP_VU=1: V then U) for the common player (r3_movie.c).
 * Sound: separate file ("<name>_<language>.ogg") decoded by stb_vorbis (port/third_party, public domain); without
 * a separate file, the .mp4 sound returned by SceAvPlayer (interleaved 16-bit).
 * R3VID_NextFrame waits for the next frame (at most half a second per call); 0 when the player has finished.
 */
#include "../r3_video.h"

#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <psp2/avplayer.h>
#include <psp2/gxm.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/sysmodule.h>

#define STB_VORBIS_NO_PUSHDATA_API
#include "../../third_party/stb_vorbis.c"

#define R3AVP_C_ulFirstFrameWaitUs 5000000u
#define R3AVP_C_ulFrameWaitUs 500000u

struct R3VID_Movie {
    SceAvPlayerHandle hPlayer;
    stb_vorbis *p_stOgg;
    R3VID_Info stInfo;
    uint8_t *p_ucPixels;                    /* image convertie (B8G8R8A8) | EN: converted frame (B8G8R8A8) */
    uint32_t ulPitch;
    SceAvPlayerFrameInfo stFirst;           /* première image, gardée par R3VID_Open pour la taille
                                             * EN: first frame, kept by R3VID_Open for the size */
    int bHasFirst;
    int16_t *a_wAvAudio;                    /* son de SceAvPlayer en attente | EN: SceAvPlayer sound pending */
    uint32_t ulAvAudioFrames, ulAvAudioPos;
};

static int r3avp_bModule;

/* ---- Mémoire demandée par SceAvPlayer ---- | EN: ---- Memory requested by SceAvPlayer ---- */
static void *r3avp_p_vAlloc(void *p_vArg, uint32_t ulAlign, uint32_t ulSize)
{
    (void)p_vArg;
    return memalign(ulAlign < 8 ? 8 : ulAlign, ulSize);
}
static void r3avp_vFree(void *p_vArg, void *p) { (void)p_vArg; free(p); }

/* Images décodées : un bloc CDRAM par demande, aligné PAR LE NOYAU (SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_HAS_ALIGNMENT,
 * au moins 256 Ko) et déclaré à GXM. Sur la console, le décodeur ne démarre pas autrement (bloc ordinaire, mémoire
 * principale contiguë : lecteur inactif sans aucune image), alors que Vita3K accepte tout ; constat du portage de
 * The Nomad Soul (omikron-tns-omk-engine, backends/vita/avmovie.cpp). Il demande ~14 Mo puis ~1,5 Mo pour du
 * 960×544 : la CDRAM laissée par le rendu (réserve de 64 Mo, tampons d'affichage, tampon de paramètres) suffit si
 * chaque film rend les siens.
 *
 * EN: Decoded frames: one CDRAM block per request, aligned BY THE KERNEL
 * (SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_HAS_ALIGNMENT, at least 256 KB) and declared to GXM. On the console, the
 * decoder does not start otherwise (ordinary block, contiguous main memory: player inactive without any frame),
 * whereas Vita3K accepts anything; finding from the port of The Nomad Soul (omikron-tns-omk-engine,
 * backends/vita/avmovie.cpp). It asks for ~14 MB then ~1.5 MB for 960×544: the CDRAM left by the renderer (64 MB
 * reserve, display buffers, parameter buffer) is enough if each movie returns its own. */
#define R3AVP_C_lMaxFrameBlocks 64
typedef struct r3avp_tdstFrameBlock { void *p_vBase; SceUID uid; uint32_t ulSize; } r3avp_tdstFrameBlock;
static r3avp_tdstFrameBlock r3avp_a_stFrames[R3AVP_C_lMaxFrameBlocks];
static uint32_t r3avp_ulFrameAllocs, r3avp_ulFrameFails, r3avp_ulFrameBytes;

static void *r3avp_p_vAllocFrame(void *p_vArg, uint32_t ulAlign, uint32_t ulSize)
{
    void *p = NULL;
    SceUID uid;
    SceKernelAllocMemBlockOpt stOpt;
    uint32_t ulBlock = (ulSize + 0x3FFFFu) & ~0x3FFFFu;
    (void)p_vArg;
    if (ulAlign < 0x40000u)
        ulAlign = 0x40000u;
    memset(&stOpt, 0, sizeof stOpt);
    stOpt.size = sizeof stOpt;
    stOpt.attr = SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_HAS_ALIGNMENT;
    stOpt.alignment = ulAlign;
    r3avp_ulFrameAllocs++;
    uid = sceKernelAllocMemBlock("r3film", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, ulBlock, &stOpt);
    if (uid < 0) {
        r3avp_ulFrameFails++;
        fprintf(stderr, "[vidéo] bloc d'images de %u Ko (alignement %u Ko) refusé : 0x%08x\n", (unsigned)(ulBlock >> 10),
                (unsigned)(ulAlign >> 10), (unsigned)uid);
        return NULL;
    }
    sceKernelGetMemBlockBase(uid, &p);
    if (sceGxmMapMemory(p, ulBlock, SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE) < 0)
        fprintf(stderr, "[vidéo] bloc d'images non déclaré à GXM\n");
    for (int i = 0; i < R3AVP_C_lMaxFrameBlocks; i++)
        if (r3avp_a_stFrames[i].p_vBase == NULL) {
            r3avp_a_stFrames[i].p_vBase = p;
            r3avp_a_stFrames[i].uid = uid;
            r3avp_a_stFrames[i].ulSize = ulBlock;
            r3avp_ulFrameBytes += ulBlock;
            return p;
        }
    r3avp_ulFrameFails++;
    sceGxmUnmapMemory(p);
    sceKernelFreeMemBlock(uid);
    return NULL;
}
static void r3avp_vFreeFrame(void *p_vArg, void *p)
{
    (void)p_vArg;
    for (int i = 0; i < R3AVP_C_lMaxFrameBlocks; i++)
        if (r3avp_a_stFrames[i].p_vBase == p) {
            sceGxmUnmapMemory(p);
            sceKernelFreeMemBlock(r3avp_a_stFrames[i].uid);
            r3avp_ulFrameBytes -= r3avp_a_stFrames[i].ulSize;
            r3avp_a_stFrames[i].p_vBase = NULL;
            return;
        }
}

/* Événements du lecteur (R3_TRACE_VIDEO) : un film qui « finit » sans image n'en dit pas plus
 * EN: Player events (R3_TRACE_VIDEO): a movie that "ends" without a frame says nothing more */
static void r3avp_vEvent(void *p_vArg, int32_t lId, int32_t lSource, void *p_vData)
{
    (void)p_vArg; (void)p_vData;
    if (getenv("R3_TRACE_VIDEO"))
        fprintf(stderr, "[vidéo] SceAvPlayer : événement 0x%02x (source %d)\n", (unsigned)lId, (int)lSource);
}

/* ---- Conversion NV12 → B8G8R8A8 (BT.601, plage réduite) ----
 * EN: ---- NV12 → B8G8R8A8 conversion (BT.601, limited range) ---- */
static uint8_t r3avp_ucClamp(int v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }

static void r3avp_vConvert(R3VID_Movie *m, const uint8_t *p_ucY)
{
    static int iVU = -1;
    uint32_t w = m->stInfo.ulWidth, h = m->stInfo.ulHeight;
    const uint8_t *p_ucUV = p_ucY + (size_t)w * h;
    int iU, iV;
    if (iVU < 0)
        iVU = getenv("R3_AVP_VU") != NULL && getenv("R3_AVP_VU")[0] == '1';
    iU = iVU ? 1 : 0;
    iV = 1 - iU;
    for (uint32_t y = 0; y < h; y++) {
        const uint8_t *s = p_ucY + (size_t)y * w, *c = p_ucUV + (size_t)(y / 2) * w;
        uint8_t *d = m->p_ucPixels + (size_t)y * m->ulPitch;
        for (uint32_t x = 0; x < w; x++) {
            int Y = 298 * (s[x] - 16), U = c[(x & ~1u) + iU] - 128, V = c[(x & ~1u) + iV] - 128;
            d[4 * x] = r3avp_ucClamp((Y + 516 * U + 128) >> 8);
            d[4 * x + 1] = r3avp_ucClamp((Y - 100 * U - 208 * V + 128) >> 8);
            d[4 * x + 2] = r3avp_ucClamp((Y + 409 * V + 128) >> 8);
            d[4 * x + 3] = 255;
        }
    }
}

/* ---- Interface ---- */
R3VID_Movie *R3VID_Open(const char *szVideoPath, const char *szAudioPath, int32_t lAudioTrack)
{
    R3VID_Movie *m;
    SceAvPlayerInitData stInit;
    uint32_t ulWaited = 0;
    int iErr = 0;
    (void)lAudioTrack;                      /* une langue par fichier .ogg ; le .mp4 n'a qu'une piste
                                             * EN: one language per .ogg file; the .mp4 has only one track */
    if (!r3avp_bModule) {
        if (sceSysmoduleLoadModule(SCE_SYSMODULE_AVPLAYER) < 0) {
            fprintf(stderr, "[vidéo] module SceAvPlayer non chargé\n");
            return NULL;
        }
        r3avp_bModule = 1;
    }
    if ((m = calloc(1, sizeof *m)) == NULL)
        return NULL;
    memset(&stInit, 0, sizeof stInit);
    stInit.memoryReplacement.allocate = r3avp_p_vAlloc;
    stInit.memoryReplacement.deallocate = r3avp_vFree;
    stInit.memoryReplacement.allocateTexture = r3avp_p_vAllocFrame;
    stInit.memoryReplacement.deallocateTexture = r3avp_vFreeFrame;
    stInit.eventReplacement.eventCallback = r3avp_vEvent;
    stInit.basePriority = 0xA0;
    /* images de sortie : lues par le GPU sur place (R3VID_NextFrameNative) jusqu'à trois images d'affichage plus tard
     * EN: output frames: read by the GPU in place (R3VID_NextFrameNative) until up to three display frames later */
    stInit.numOutputVideoFrameBuffers = 4;
    stInit.autoStart = SCE_TRUE;
    stInit.debugLevel = 0;
    m->hPlayer = sceAvPlayerInit(&stInit);
    /* la poignée est une adresse (souvent au-dessus de 0x80000000) : 0 seul signale l'échec
     * EN: the handle is an address (often above 0x80000000): only 0 signals failure */
    if (m->hPlayer == 0 || (iErr = sceAvPlayerAddSource(m->hPlayer, szVideoPath)) < 0) {
        fprintf(stderr, "[vidéo] SceAvPlayer : %s non ouvert (init 0x%08x, source 0x%08x)\n", szVideoPath,
                (unsigned)m->hPlayer, (unsigned)iErr);
        if (m->hPlayer != 0)
            sceAvPlayerClose(m->hPlayer);
        free(m);
        return NULL;
    }
    /* première image : sa taille fixe celle de la texture du lecteur commun
     * EN: first frame: its size sets that of the common player's texture */
    while (ulWaited < R3AVP_C_ulFirstFrameWaitUs) {
        if (sceAvPlayerGetVideoData(m->hPlayer, &m->stFirst)) {
            m->bHasFirst = 1;
            break;
        }
        sceKernelDelayThread(2000);
        ulWaited += 2000;
    }
    if (!m->bHasFirst) {
        SceKernelFreeMemorySizeInfo stFree;
        stFree.size = sizeof stFree;
        sceKernelGetFreeMemorySize(&stFree);
        fprintf(stderr, "[vidéo] SceAvPlayer : aucune image de %s en %u ms (actif %d, temps %llu ms) ; blocs d'images : "
                        "%u demandés, %u refusés, %u Ko tenus ; libre : cdram %d Ko, principale %d Ko\n",
                szVideoPath, (unsigned)(ulWaited / 1000), (int)sceAvPlayerIsActive(m->hPlayer),
                (unsigned long long)sceAvPlayerCurrentTime(m->hPlayer), (unsigned)r3avp_ulFrameAllocs,
                (unsigned)r3avp_ulFrameFails, (unsigned)(r3avp_ulFrameBytes >> 10), stFree.size_cdram >> 10,
                stFree.size_user >> 10);
        R3VID_Close(m);
        return NULL;
    }
    if (getenv("R3_TRACE_VIDEO"))
        fprintf(stderr, "[vidéo] SceAvPlayer : première image en %u ms, %ux%u, forme %.4f ; blocs d'images : %u demandés, "
                        "%u Ko tenus\n", (unsigned)(ulWaited / 1000), (unsigned)m->stFirst.details.video.width,
                (unsigned)m->stFirst.details.video.height, (double)m->stFirst.details.video.aspectRatio,
                (unsigned)r3avp_ulFrameAllocs, (unsigned)(r3avp_ulFrameBytes >> 10));
    m->stInfo.ulWidth = m->stFirst.details.video.width;
    m->stInfo.ulHeight = m->stFirst.details.video.height;
    /* aspectRatio de SceAvPlayer : forme d'UN POINT (136:135 → 1,0074 pour 960×544 noté 16:9), pas de l'image
     * EN: SceAvPlayer's aspectRatio: shape of ONE PIXEL (136:135 → 1.0074 for 960×544 marked 16:9), not of the frame */
    m->stInfo.dAspect = (m->stFirst.details.video.aspectRatio > 0.1f ? m->stFirst.details.video.aspectRatio : 1.0) *
                        (double)m->stInfo.ulWidth / (double)m->stInfo.ulHeight;
    m->stInfo.dFrameRate = 30.0;
    m->stInfo.bNativeNV12 = getenv("R3_AVP_CPU") == NULL;   /* R3_AVP_CPU=1 : conversion sur le processeur
                                                             * EN: R3_AVP_CPU=1: conversion on the CPU */
    {
        SceAvPlayerStreamInfo stStream;
        for (uint32_t i = 0; i < 4; i++)
            if (sceAvPlayerGetStreamInfo(m->hPlayer, i, &stStream) == 0 && stStream.duration > 0) {
                double d = (double)stStream.duration / 1000.0;
                if (d > m->stInfo.dDuration)
                    m->stInfo.dDuration = d;
            }
    }
    m->ulPitch = m->stInfo.ulWidth * 4;
    m->p_ucPixels = malloc((size_t)m->ulPitch * m->stInfo.ulHeight);
    if (m->p_ucPixels == NULL) {
        R3VID_Close(m);
        return NULL;
    }
    /* son | EN: sound */
    if (szAudioPath != NULL) {
        iErr = 0;
        m->p_stOgg = stb_vorbis_open_filename(szAudioPath, &iErr, NULL);
        if (m->p_stOgg != NULL) {
            stb_vorbis_info stVi = stb_vorbis_get_info(m->p_stOgg);
            m->stInfo.ulSampleRate = stVi.sample_rate;
            m->stInfo.ulChannels = stVi.channels >= 2 ? 2 : 1;
            m->stInfo.ulNbAudioTracks = 1;
        } else
            fprintf(stderr, "[vidéo] %s : son illisible (stb_vorbis %d)\n", szAudioPath, iErr);
    } else {
        /* son du .mp4 : la première trame dit le format | EN: .mp4 sound: the first frame tells the format */
        SceAvPlayerFrameInfo stAudio;
        uint32_t ulTries = 0;
        while (ulTries++ < 100 && !sceAvPlayerGetAudioData(m->hPlayer, &stAudio))
            sceKernelDelayThread(1000);
        if (ulTries <= 100 && stAudio.pData != NULL && stAudio.details.audio.sampleRate) {
            uint32_t ulCh = stAudio.details.audio.channelCount;
            m->stInfo.ulSampleRate = stAudio.details.audio.sampleRate;
            m->stInfo.ulChannels = ulCh >= 2 ? 2 : 1;
            m->stInfo.ulNbAudioTracks = 1;
            m->ulAvAudioFrames = stAudio.details.audio.size / (2u * (ulCh ? ulCh : 1u));
            m->a_wAvAudio = malloc((size_t)m->ulAvAudioFrames * 2 * sizeof(int16_t));
            if (m->a_wAvAudio != NULL)
                for (uint32_t i = 0; i < m->ulAvAudioFrames; i++) {
                    const int16_t *s = (const int16_t *)stAudio.pData + (size_t)i * (ulCh ? ulCh : 1u);
                    m->a_wAvAudio[2 * i] = s[0];
                    m->a_wAvAudio[2 * i + 1] = ulCh >= 2 ? s[1] : s[0];
                }
            else
                m->ulAvAudioFrames = 0;
        }
    }
    return m;
}

void R3VID_GetInfo(const R3VID_Movie *p_stMovie, R3VID_Info *p_stInfo)
{
    *p_stInfo = p_stMovie->stInfo;
}

/* Image suivante du lecteur (attendue au plus R3AVP_C_ulFrameWaitUs) ; 0 à la fin
 * EN: Player's next frame (waited for at most R3AVP_C_ulFrameWaitUs); 0 at the end */
static int r3avp_bNext(R3VID_Movie *m, SceAvPlayerFrameInfo *p_stFrame)
{
    uint32_t ulWaited = 0;
    if (m->bHasFirst) {
        *p_stFrame = m->stFirst;
        m->bHasFirst = 0;
    } else
        for (;;) {
            if (sceAvPlayerGetVideoData(m->hPlayer, p_stFrame))
                break;
            if (!sceAvPlayerIsActive(m->hPlayer) || ulWaited >= R3AVP_C_ulFrameWaitUs)
                return 0;
            sceKernelDelayThread(1000);
            ulWaited += 1000;
        }
    return p_stFrame->pData != NULL;
}

int R3VID_NextFrame(R3VID_Movie *m, const uint8_t **pp_ucPixels, uint32_t *p_ulPitch, double *p_dTime)
{
    SceAvPlayerFrameInfo stFrame;
    if (!r3avp_bNext(m, &stFrame))
        return 0;
    r3avp_vConvert(m, stFrame.pData);       /* lent : la CDRAM n'est pas en cache pour le processeur
                                             * EN: slow: CDRAM is not cached for the CPU */
    *pp_ucPixels = m->p_ucPixels;
    *p_ulPitch = m->ulPitch;
    *p_dTime = (double)stFrame.timeStamp / 1000.0;
    return 1;
}

int R3VID_NextFrameNative(R3VID_Movie *m, const void **pp_vData, double *p_dTime)
{
    SceAvPlayerFrameInfo stFrame;
    if (!r3avp_bNext(m, &stFrame))
        return 0;
    *pp_vData = stFrame.pData;
    *p_dTime = (double)stFrame.timeStamp / 1000.0;
    return 1;
}

uint32_t R3VID_ReadAudio(R3VID_Movie *m, int16_t *a_wOut, uint32_t ulMaxFrames)
{
    uint32_t ulCh = m->stInfo.ulChannels ? m->stInfo.ulChannels : 1, n = 0;
    if (m->p_stOgg != NULL)
        return (uint32_t)stb_vorbis_get_samples_short_interleaved(m->p_stOgg, (int)ulCh, a_wOut, (int)(ulMaxFrames * ulCh));
    while (n < ulMaxFrames && m->stInfo.ulSampleRate != 0) {
        if (m->ulAvAudioPos >= m->ulAvAudioFrames) {
            SceAvPlayerFrameInfo stAudio;
            uint32_t ulSrcCh, ulWaited = 0;
            while (!sceAvPlayerGetAudioData(m->hPlayer, &stAudio)) {
                if (!sceAvPlayerIsActive(m->hPlayer) || ulWaited >= R3AVP_C_ulFrameWaitUs || n > 0)
                    return n;
                sceKernelDelayThread(1000);
                ulWaited += 1000;
            }
            ulSrcCh = stAudio.details.audio.channelCount ? stAudio.details.audio.channelCount : 1u;
            m->ulAvAudioFrames = stAudio.details.audio.size / (2u * ulSrcCh);
            free(m->a_wAvAudio);
            m->a_wAvAudio = malloc((size_t)m->ulAvAudioFrames * 2 * sizeof(int16_t));
            if (m->a_wAvAudio == NULL)
                return n;
            for (uint32_t i = 0; i < m->ulAvAudioFrames; i++) {
                const int16_t *s = (const int16_t *)stAudio.pData + (size_t)i * ulSrcCh;
                m->a_wAvAudio[2 * i] = s[0];
                m->a_wAvAudio[2 * i + 1] = ulSrcCh >= 2 ? s[1] : s[0];
            }
            m->ulAvAudioPos = 0;
        }
        for (; n < ulMaxFrames && m->ulAvAudioPos < m->ulAvAudioFrames; n++, m->ulAvAudioPos++) {
            a_wOut[n * ulCh] = m->a_wAvAudio[2 * m->ulAvAudioPos];
            if (ulCh == 2)
                a_wOut[n * ulCh + 1] = m->a_wAvAudio[2 * m->ulAvAudioPos + 1];
        }
    }
    return n;
}

void R3VID_Close(R3VID_Movie *m)
{
    if (m == NULL)
        return;
    if (m->hPlayer != 0) {
        sceAvPlayerStop(m->hPlayer);
        sceAvPlayerClose(m->hPlayer);
    }
    /* blocs d'images que le lecteur n'a pas rendus (constaté sur la console après un échec)
     * EN: frame blocks the player did not release (seen on the console after a failure) */
    for (int i = 0; i < R3AVP_C_lMaxFrameBlocks; i++)
        if (r3avp_a_stFrames[i].p_vBase != NULL)
            r3avp_vFreeFrame(NULL, r3avp_a_stFrames[i].p_vBase);
    if (m->p_stOgg != NULL)
        stb_vorbis_close(m->p_stOgg);
    free(m->a_wAvAudio);
    free(m->p_ucPixels);
    free(m);
}
